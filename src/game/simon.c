#include "simon.h"

#include <string.h>

#include "weapons.h"

/* The pictures of his moves are in the ROM; so is how long each one shows. */
enum { BANK_SIMON = 3, POSES = 0xD3CF, CLIMB_FIGURES = 0x8B76, WHIPS = 0xDCD9, WHIP_FIGURES = 0xDCE3 };

/* Rows of the table of motions. */
enum { MOTION_WALK = 0, MOTION_HURT = 0x1F, MOTION_DIES = 0x36 };
enum { POSE_STANDS, POSE_LOW }; /* low: he kneels, jumps or falls */

enum { STEP = 0x100, WALK = 0x100, JUMP = -0x400, GRAVITY = 0x38, FALL_MOST = 0x300, FALL_FAST = 0x200, CLIMB = 0x80 };
enum { FEET = 0x10, FEET_KNEELING = 0x0C, HALF_WIDTH = 6, TOP = SCENE_TOP };

/* While he dies. */
enum { ALIVE, DYING, SINKS, LIES, GONE };

/* ---- pictures ---- */

static void set_motion(Simon *s, uint8_t row) { s->motion = motion_of(row); }

static void set_pose(Game *g, const Rom *rom, int pose) {
    set_motion(&g->simon, rom_byte(rom, FIXED_BANK, rom_place(rom, POSES) + (unsigned)pose * 2 + (g->relic == RELIC_RIB)));
}

/* ---- where he is ---- */

/* His row in the room, in dots; 0 above the view. */
static int row_of(const Game *g) { return g->simon.y < TOP ? 0 : g->view_y + g->simon.y - TOP; }

/* Onto the tile's edge. */
static void snap(Game *g) { g->simon.y = (uint8_t)((row_of(g) & ~7) - (g->view_y - TOP)); }

static bool on_last_row(const Game *g) { return g->view_y / SCREEN_HEIGHT == g->room.height - 1; }

static TileClass tile_by(const Game *g, int x, int y) { return game_tile(g, g->simon.x + x, g->simon.y + y); }

/* The state that counts: raising the whip hides it. */
static uint8_t true_state(const Simon *s) { return s->state == SIMON_WHIPS ? s->before : s->state; }
static bool in_air(uint8_t state) { return state == SIMON_JUMPS || state == SIMON_FALLS || state == SIMON_HURT; }

static void stop_fall(Game *g);
static void lower_whip(Game *g, const Rom *rom);
static void fall(Game *g, const Rom *rom);

static bool in_wilds(const Game *g) { return g->kind >= KIND_WOODS || game_inside(g); }

/* ---- blocks that move ---- */

static bool is_block(const Actor *a) { return a->type == ACTOR_BLOCK || a->type == ACTOR_LEDGE || a->type == ACTOR_THIN_BLOCK || a->type == ACTOR_FERRY; }

static Actor *carrier(Game *g) {
    for (int i = 0; i < ACTORS; i++)
        if (is_block(&g->actors[i]) && g->actors[i].carries) return &g->actors[i];
    return NULL;
}

static void leave_block(Game *g) {
    Actor *a = carrier(g);
    if (a) a->carries = false;
}

static bool above_block(const Game *g, const Actor *a) {
    enum { WIDE = 0x0E, LEDGE_WIDE = 0x16, FERRY_WIDE = 0x1C, FERRY_AHEAD = 0x0C };
    const int ahead = a->type != ACTOR_FERRY ? 0 : a->right ? FERRY_AHEAD : -FERRY_AHEAD;
    const int middle = actor_x(a) + ahead, dx = middle - g->simon.x;
    /* Left of the picture it doesn't hold him, however near it is. */
    return middle >= 0 && (dx < 0 ? -dx : dx) < (a->type == ACTOR_LEDGE ? LEDGE_WIDE : a->type == ACTOR_FERRY ? FERRY_WIDE : WIDE);
}

/* One comes from the side. */
static void push_aside(Game *g) {
    enum { FROM = 0x0D, TO = 0x10, LOWER = 0x10, TALL = 0x18 };
    Simon *s = &g->simon;
    for (int i = 0; i < ACTORS; i++) {
        const Actor *a = &g->actors[i];
        if (a->type != ACTOR_BLOCK || a->away) continue;
        const int dx = a->x - s->x, far = dx < 0 ? -dx : dx, y = (uint8_t)(a->y + LOWER), dy = y < s->y ? s->y - y : y - s->y;
        if (far < FROM || far >= TO || dy >= TALL) continue;
        s->x = (uint8_t)(a->x + (dx < 0 ? TO : -TO));
        return;
    }
}

/* True if a block holds him, or did until now. */
static bool on_block(Game *g, const Rom *rom) {
    enum { HEIGHT = 0x10, LET_GO = 8 };
    Simon *s = &g->simon;
    if (in_air(true_state(s))) {
        if (s->speed_y < 0) return false;
        for (int i = 0; i < ACTORS; i++) {
            Actor *a = &g->actors[i];
            if (!is_block(a) || a->wait || !above_block(g, a) || a->y < s->y || a->y - s->y >= HEIGHT) continue;
            s->y = (uint8_t)(a->y - HEIGHT);
            a->carries = true;
            stop_fall(g);
            return true;
        }
        return false;
    }
    Actor *a = carrier(g);
    if (!a) return false;
    if (above_block(g, a)) {
        s->speed_x = (int16_t)(s->speed_x + a->speed_x);
        s->speed_y = a->speed_y;
    } else {
        a->carries = false;
        a->wait = LET_GO;
        fall(g, rom);
    }
    return true;
}

/* ---- health ---- */

void simon_hurt(Game *g, int by) { g->health = (uint8_t)(g->health > by ? g->health - by : 0); }

void simon_knock(Game *g, bool to_left) {
    enum { UP = -0x280, HURT_FOR = 0x20 };
    Simon *s = &g->simon;
    s->right = to_left;
    s->speed_x = to_left ? -WALK : WALK;
    s->speed_y = UP;
    set_motion(s, MOTION_HURT);
    memset(&g->whip_move, 0, sizeof g->whip_move);
    s->state = SIMON_HURT;
    s->hurt_for = HURT_FOR;
    game_sound(g, SOUND_HURT);
    leave_block(g);
}

/* In a swamp, or on a mansion's spikes. */
static void wade(Game *g) {
    enum { SLOWER = 0x40, FLASH = 4, SPIKES = 16, SAFE = 0x40, OFTEN = 32 };
    Simon *s = &g->simon;
    if (g->laurel_for || !in_wilds(g) || tile_by(g, 0, 8) != TILE_SWAMP) return;
    if (g->kind == KIND_MANSION) {
        simon_hurt(g, SPIKES);
        g->safe = SAFE;
        simon_knock(g, !s->right);
        return;
    }
    g->flash = FLASH;
    if (g->clock % OFTEN == 0) game_sound(g, SOUND_WADES);
    if (s->speed_x) s->speed_x = (int16_t)(s->speed_x + (s->speed_x < 0 ? SLOWER : -SLOWER));
    if (g->clock % 16 == 0) simon_hurt(g, 1);
}

static void out_of_sight(Game *g, uint8_t wait) {
    enum { BELOW = 0xF8 };
    g->dying = GONE;
    g->dying_wait = wait;
    g->simon.y = BELOW;
}

/* True if he fell into a pit. */
static bool fall_out(Game *g, const Rom *rom) {
    enum { DEEP = 0xD0, WAIT = 0x88 };
    if (!(g->over_pit || g->way_shut) || true_state(&g->simon) == SIMON_KNEELS || g->simon.y < DEEP) return false;
    actors_splash(g, rom, g->simon.x, g->simon.y);
    out_of_sight(g, WAIT);
    g->no_pause = true;
    game_sound(g, SOUND_STOP);
    game_sound(g, SOUND_DIES);
    return true;
}

static void fall_by(Simon *s) {
    const unsigned y = s->y * 256u + s->y_part + (unsigned)s->speed_y;
    s->y = (uint8_t)(y >> 8);
    s->y_part = (uint8_t)y;
}

static void die(Game *g, const Rom *rom) {
    enum { DEAD_GRAVITY = 0x28, LIES_FOR = 0x78, WAIT = 0x18, BOTTOM = 0xE0, DARK = 5 };
    Simon *s = &g->simon;
    switch (g->dying) {
    case DYING:
        g->no_pause = true;
        game_sound(g, SOUND_STOP);
        game_sound(g, SOUND_DIES);
        memset(&g->whip_move, 0, sizeof g->whip_move);
        g->dying = SINKS;
        break;
    case SINKS:
        s->speed_y += DEAD_GRAVITY;
        fall_by(s);
        if (tile_by(g, HALF_WIDTH, 8) != TILE_AIR) {
            set_motion(s, MOTION_DIES);
            g->dying_wait = LIES_FOR;
            g->dying = LIES;
        }
        if (s->y >= BOTTOM) out_of_sight(g, WAIT);
        break;
    case LIES:
        if (!--g->dying_wait) {
            g->dying = GONE;
            g->dying_wait = 1;
        }
        break;
    case GONE:
        if (!--g->dying_wait) {
            g->mode = MODE_DEAD;
            g->dark = DARK;
        }
        return;
    }
    motion_run(&s->motion, rom, &s->figure);
}

/* ---- the ground ---- */

static void stop_fall(Game *g) {
    Simon *s = &g->simon;
    if (!s->jumping) game_sound(g, SOUND_LANDS);
    s->jumping = false;
    s->speed_x = s->speed_y = 0;
    if (s->state == SIMON_WHIPS) s->before = SIMON_STANDS;
    else s->state = SIMON_STANDS;
}

static void land(Game *g) {
    snap(g);
    stop_fall(g);
}

static void fall(Game *g, const Rom *rom) {
    set_pose(g, rom, POSE_LOW);
    g->simon.speed_x = 0;
    g->simon.state = SIMON_FALLS;
}

static bool holds(TileClass tile) { return tile == TILE_SOLID || tile == TILE_SOLID_TOO; }

static void feel_ground(Game *g, const Rom *rom) {
    Simon *s = &g->simon;
    const uint8_t state = true_state(s);
    if (state >= SIMON_TO_STAIRS || on_block(g, rom)) return;
    const bool wading = in_wilds(g) && tile_by(g, HALF_WIDTH, 0) == TILE_SWAMP;
    if (in_air(state)) {
        if (s->speed_y < 0) return;
        if (wading) land(g);
        if (holds(tile_by(g, -HALF_WIDTH, FEET)) || holds(tile_by(g, HALF_WIDTH, FEET))) land(g);
        return;
    }
    if (wading) return;
    const int feet = state == SIMON_KNEELS ? FEET_KNEELING : FEET;
    if (holds(tile_by(g, -HALF_WIDTH, feet)) || holds(tile_by(g, HALF_WIDTH, feet))) {
        g->ferry_goes = false;
        g->back = (Checkpoint){ g->view_x, g->view_y, s->x, s->y, g->kind, g->area, g->section };
        return;
    }
    fall(g, rom);
}

void simon_to_ground(Game *g) {
    static const int8_t aside[] = { -8, 16 };
    for (int i = 0; tile_open(tile_by(g, 0, FEET)) && i < 2; i++) g->simon.x = (uint8_t)(g->simon.x + aside[i]);
    snap(g);
}

/* ---- the view follows him ---- */

static void move_view_down(Game *g, int by) {
    const int last = (g->room.height - 1) * SCREEN_HEIGHT, y = g->view_y * 256 + g->view_y_part + by;
    if (y < 0 || (by > 0 && y >= last * 256)) g->view_y = (uint16_t)(y < 0 ? 0 : last), g->view_y_part = 0;
    else g->view_y = (uint16_t)(y >> 8), g->view_y_part = (uint8_t)y;
}

/* He rises and falls in the middle of the picture, and the view moves. In a jump, and where
 * the room ends, he moves and the view stays. */
static void move_up_and_down(Game *g) {
    enum { CEILING = 0x10, HIGH = 0x70, ABOVE_MIDDLE = 0x81, MIDDLE = 0x80, LOW = 0x90, VIEW_FALLS = 2, UNDER_FLOOR = 0xC4 };
    Simon *s = &g->simon;
    const bool top = !g->view_y && !g->view_y_part, up = s->speed_y < 0, down = s->speed_y > 0;
    bool stays = s->jumping;
    int settle = 0; /* the view moves a dot by itself, so that he comes to the middle */
    if (up) stays |= s->y >= ABOVE_MIDDLE || top;
    else if (down) stays |= s->y < MIDDLE || on_last_row(g);
    else if (!stays && s->y < HIGH && !top) settle = -1;
    else if (!stays && s->y >= LOW && !on_last_row(g)) settle = 1;

    stays |= g->view_locked;
    g->ground.goes_y = (uint8_t)((down || settle > 0 ? GOES_ON : up || settle < 0 ? GOES_BACK : 0) | (stays ? GOES_ALONE : 0));
    if (stays) settle = 0;
    if (s->y < CEILING) {
        s->y = CEILING + 1;
        s->speed_y = 0;
    }
    if (s->y >= UNDER_FLOOR && !g->way_shut) g->view_locked = false;
    if (settle) {
        s->y = (uint8_t)(s->y - settle);
        move_view_down(g, settle * STEP);
    } else if (up || down) {
        if (stays) fall_by(s);
        else if (s->speed_y >= FALL_FAST) {
            fall_by(s);
            s->y -= VIEW_FALLS;
            move_view_down(g, VIEW_FALLS * STEP);
        } else move_view_down(g, s->speed_y);
    }
}

static bool wall(const Game *g, int side) {
    /* From the feet up. A kneeling one is lower, and one that falls has his feet looked at too. */
    static const int8_t height[] = { 0x10, 0x08, -0x10, 0 };
    enum { PLACES = 4, FALLING = 0, USUAL = 1, KNEELING = 2, BESIDE = 8 };
    const Simon *s = &g->simon;
    if (s->state >= SIMON_TO_STAIRS) return false;
    int i = s->state == SIMON_KNEELS ? KNEELING : in_air(s->state) && s->state != SIMON_HURT && s->speed_y >= 0 ? FALLING : USUAL;
    for (; i < PLACES; i++)
        if (!tile_open(tile_by(g, side * BESIDE, height[i]))) return true;
    return false;
}

static void leave_section(Game *g) {
    enum { LEFT_END = 0x10, RIGHT_END = 0xF0, FROM_RIGHT = 0x80, FLOOR = 0xBD };
    const int number = g->section & 0x7F;
    if (g->simon.x >= RIGHT_END) g->section = (uint8_t)(number + 1);
    else if (g->simon.x < LEFT_END) {
        g->section = (uint8_t)((number - 1) | FROM_RIGHT);
        if (g->kind == KIND_CASTLE) { /* out of there on the floor */
            g->view_jumped = (uint8_t)(g->view_y % SCREEN_HEIGHT);
            g->view_y -= g->view_jumped;
            g->simon.y = FLOOR;
            g->simon.state = SIMON_STANDS;
            g->simon.speed_y = 0;
        }
    } else return;
    g->mode = game_inside(g) && g->section == 0xFF ? MODE_DOOR : MODE_SECTION;
}

/* He walks in the middle and the view moves, but for the room's ends. */
static void move_sideways(Game *g) {
    enum { MIDDLE = 0x80 };
    Simon *s = &g->simon;
    const int last = (g->room.width - 1) * SCREEN_WIDTH;
    g->ground.goes_x = 0;
    if (!s->speed_x) return;
    const bool right = s->speed_x > 0;
    const bool stays = right ? s->x < MIDDLE || g->view_x >= last : s->x > MIDDLE || (!g->view_x && !g->view_x_part);
    g->ground.goes_x = (uint8_t)((right ? GOES_ON : GOES_BACK) | (stays ? GOES_ALONE : 0));
    if (wall(g, right ? 1 : -1)) return;
    if (stays) {
        const unsigned x = s->x * 256u + s->x_part + (unsigned)s->speed_x;
        s->x = (uint8_t)(x >> 8);
        s->x_part = (uint8_t)x;
        leave_section(g);
        return;
    }
    const int x = g->view_x * 256 + g->view_x_part + s->speed_x;
    if (x < 0 || (right && x >= last * 256)) g->view_x = (uint16_t)(x < 0 ? 0 : last), g->view_x_part = 0;
    else g->view_x = (uint16_t)(x >> 8), g->view_x_part = (uint8_t)x;
}

/* ---- stairs ---- */

/* Goes to stairs that lead up, or down, if he stands near their end. */
static bool find_stairs(Game *g, const Rom *rom, bool up) {
    enum { BANK = 2, NEAR = 0x0C, LEVEL = 4, END = 0xFF, MOST = 128 };
    Simon *s = &g->simon;
    for (unsigned at = g->room.stairs, i = 0; i < MOST; i++, at += 2) {
        const uint8_t col = rom_byte(rom, BANK, at), row = rom_byte(rom, BANK, at + 1);
        if (col == END) break;
        if ((col >> 7) != up) continue;
        const int x = (col & 0x7F) * 8 - (g->view_x + s->x), y = (row & 0x7F) * 8 - row_of(g);
        if ((x < 0 ? -x : x) >= NEAR || y >= LEVEL || y < -LEVEL) continue;
        s->goes_up = up;
        s->rise_right = row >> 7;
        s->walk_left = x < 0;
        s->steps = (uint8_t)(x < 0 ? -x : x);
        s->right = !s->walk_left;
        set_motion(s, MOTION_WALK);
        s->state = SIMON_TO_STAIRS;
        return true;
    }
    return false;
}

static void climb(Simon *s, bool up, bool right) {
    enum { STEPS = 15, UP_FIGURES = 3 };
    s->right = right;
    s->climb_at = up ? UP_FIGURES : 0;
    s->speed_x = right ? CLIMB : -CLIMB;
    s->speed_y = up ? -CLIMB : CLIMB;
    s->wait = 0;
    s->steps = STEPS;
    s->state = SIMON_CLIMBS;
}

static void climb_on(Game *g, const Rom *rom) {
    enum { DOWN_A_LITTLE = 2, ABOVE = 0x0A, UNDER = 0x12, FURTHER = 0x1A };
    Simon *s = &g->simon;
    if (s->steps) {
        s->steps--;
        if (s->wait) {
            s->wait--;
            return;
        }
        const unsigned at = CLIMB_FIGURES + s->climb_at * 2u;
        s->figure = rom_byte(rom, BANK_SIMON, at);
        s->wait = rom_byte(rom, BANK_SIMON, at + 1);
        s->climb_at++;
        return;
    }
    s->y += DOWN_A_LITTLE;
    snap(g);
    s->x_part = s->y_part = 0;
    /* At their end there is ground under him: a thick one going down, a thin one going up. */
    const bool arrived = !tile_open(tile_by(g, 0, UNDER))
        && (s->speed_y < 0 ? tile_open(tile_by(g, 0, ABOVE)) : !tile_open(tile_by(g, 0, FURTHER)));
    if (arrived) set_pose(g, rom, POSE_STANDS);
    s->state = arrived ? SIMON_STANDS : SIMON_ON_STAIRS;
    s->speed_x = s->speed_y = 0;
}

/* ---- what the buttons do ---- */

static void raise_arm(Simon *s) {
    if (s->state != SIMON_WHIPS) s->before = s->state;
    s->state = SIMON_WHIPS;
}

static void move_arm(Simon *s) {
    enum { MOTION_THROWS = 4, MOTION_THROWS_LOW = 0x10, MOTION_THROWS_DOWN = 0x2D, MOTION_THROWS_UP = 0x2E };
    set_motion(s, s->before == SIMON_KNEELS ? MOTION_THROWS_LOW : s->before != SIMON_ON_STAIRS ? MOTION_THROWS
        : s->right == s->rise_right ? MOTION_THROWS_UP : MOTION_THROWS_DOWN);
}

/* The sub weapon's own button. False if his arm stays down, so that he goes on with what he does. */
static bool throws(Game *g) {
    if (!g->throws || !change_on(g, CHANGE_THROW)) return false;
    const Throw thrown = weapon_throw(g);
    if (thrown == THROW_REFUSED) game_sound(g, SOUND_REFUSED);
    if (thrown != THROW_FLIES) return false;
    raise_arm(&g->simon);
    move_arm(&g->simon);
    return true;
}

/* With up held he throws a weapon instead, if he can. */
static void raise_whip(Game *g) {
    Simon *s = &g->simon;
    raise_arm(s);
    if (g->held & BUTTON_UP && !change_on(g, CHANGE_UP) && weapon_throw(g) == THROW_FLIES) {
        move_arm(s);
        return;
    }
    s->motion.wait = MOTION_FROZEN;
    g->whip_move.out = true;
    game_sound(g, g->whip <= WHIP_THORN ? SOUND_WHIP : g->whip == WHIP_FLAME ? SOUND_FLAME : SOUND_CHAIN);
}

static void jump(Game *g, const Rom *rom) {
    enum { FROM_BLOCK = 0x20 };
    Simon *s = &g->simon;
    const Actor *block = carrier(g);
    s->speed_y = (int16_t)(block ? block->speed_y + JUMP + FROM_BLOCK : JUMP);
    leave_block(g);
    set_pose(g, rom, POSE_LOW);
    s->jumping = true;
    if (g->held & BUTTON_RIGHT) s->speed_x = WALK, s->right = true;
    else if (g->held & BUTTON_LEFT) s->speed_x = -WALK, s->right = false;
    s->state = SIMON_JUMPS;
}

/* The doors of mansions, and those of houses, which are shut at night. */
static void open_door(Game *g, const Rom *rom) {
    enum { HOUSES = 0x881F, SCREENS = 4, OPENS_AT = 6, SHUTS_AT = 18, LOWER = 4, MANSIONS = 6 };
    const Simon *s = &g->simon;
    if (g->kind > KIND_MANSION || game_inside(g) || tile_by(g, 0, LOWER) != TILE_SWAMP) return;
    if (g->kind == KIND_TOWN && (g->hour < OPENS_AT || g->hour >= SHUTS_AT)) return;
    g->door.view_x = g->view_x;
    g->door.view_y = g->view_y;
    g->door.x = s->x;
    g->door.y = s->y;
    g->door.area = g->area;
    if (g->kind == KIND_MANSION) g->area += MANSIONS;
    else g->area = rom_byte(rom, BANK_SIMON, HOUSES + g->area * (unsigned)SCREENS + (unsigned)(g->view_x + s->x) / SCREEN_WIDTH);
    g->section = 0;
    g->mode = MODE_DOOR;
}

static void on_ground(Game *g, const Rom *rom) {
    enum { LOWER = 4 };
    Simon *s = &g->simon;
    if (g->pressed & BUTTON_WHIP) {
        s->speed_x = 0;
        raise_whip(g);
    } else if (throws(g)) {
        s->speed_x = 0;
    } else if (g->pressed & BUTTON_JUMP) {
        jump(g, rom);
    } else if (g->held & (BUTTON_RIGHT | BUTTON_LEFT)) {
        s->right = g->held & BUTTON_RIGHT;
        s->speed_x = s->right ? WALK : -WALK;
        if (s->state != SIMON_WALKS) set_motion(s, MOTION_WALK);
        s->state = SIMON_WALKS;
    } else if (g->held & BUTTON_DOWN) {
        if (find_stairs(g, rom, false)) return;
        s->y += LOWER;
        set_pose(g, rom, POSE_LOW);
        s->speed_x = 0;
        s->state = SIMON_KNEELS;
    } else {
        if (g->held & BUTTON_UP) {
            if (find_stairs(g, rom, true)) return;
            open_door(g, rom);
        }
        set_pose(g, rom, POSE_STANDS);
        s->speed_x = 0;
        s->state = SIMON_STANDS;
    }
}

static void kneeling(Game *g) {
    enum { HIGHER = 4 };
    Simon *s = &g->simon;
    s->speed_x = 0;
    if (!(g->held & BUTTON_DOWN)) {
        s->y -= HIGHER;
        s->state = SIMON_STANDS;
    } else if (g->pressed & BUTTON_WHIP) raise_whip(g);
    else if (throws(g)) return;
    else if (g->held & BUTTON_RIGHT) s->right = true;
    else if (g->held & BUTTON_LEFT) s->right = false;
}

static void flying(Game *g) {
    enum { HEAD = -0x10 };
    Simon *s = &g->simon;
    if (s->speed_y < 0 && (tile_by(g, -HALF_WIDTH, HEAD) != TILE_AIR || tile_by(g, HALF_WIDTH, HEAD) != TILE_AIR)) s->speed_y = 0;
    s->speed_y += GRAVITY;
    if (s->speed_y >= FALL_MOST) s->speed_y = FALL_MOST;
    else if (s->speed_y >= FALL_FAST) s->jumping = false;
}

static void on_stairs(Game *g) {
    Simon *s = &g->simon;
    if (g->held & BUTTON_WHIP) {
        s->speed_x = 0;
        raise_whip(g);
    } else if (throws(g)) {
        s->speed_x = 0;
    } else if (g->held & BUTTON_RIGHT) climb(s, s->rise_right, true);
    else if (g->held & BUTTON_LEFT) climb(s, !s->rise_right, false);
    else if (g->held & BUTTON_DOWN) climb(s, false, !s->rise_right);
    else if (g->held & BUTTON_UP) climb(s, true, s->rise_right);
}

static void act(Game *g, const Rom *rom) {
    enum { THROW_PICTURES = 4 };
    Simon *s = &g->simon;
    switch (s->state) {
    case SIMON_STANDS: case SIMON_WALKS: on_ground(g, rom); break;
    case SIMON_KNEELS: kneeling(g); break;
    case SIMON_WHIPS:
        if (!g->whip_move.out && s->motion.at == THROW_PICTURES && !s->motion.wait) lower_whip(g, rom);
        if (in_air(s->before)) flying(g);
        else s->speed_x = 0;
        break;
    case SIMON_JUMPS: case SIMON_FALLS:
        if (g->pressed & BUTTON_WHIP) raise_whip(g);
        else if (!throws(g)) flying(g);
        break;
    case SIMON_HURT:
        s->jumping = true;
        if (--s->hurt_for) {
            flying(g);
            break;
        }
        s->jumping = false;
        s->state = SIMON_JUMPS;
        break;
    case SIMON_TO_STAIRS:
        if (s->steps) {
            s->steps--;
            s->speed_x = s->walk_left ? -WALK : WALK;
            break;
        }
        s->speed_x = 0;
        set_pose(g, rom, POSE_STANDS);
        s->state = SIMON_MOUNTS;
        break;
    case SIMON_MOUNTS: climb(s, s->goes_up, s->rise_right == s->goes_up); break;
    case SIMON_ON_STAIRS: on_stairs(g); break;
    case SIMON_CLIMBS: climb_on(g, rom); break;
    }
}

void simon_step(Game *g, const Rom *rom) {
    enum { MOTION_SHIELD = 0x2B, MOTION_SHIELD_LOW = 0x2C };
    Simon *s = &g->simon;
    if (g->flash && !--g->flash) g->flash_shows = false;
    if (g->flash && g->clock % 4 == 0) g->flash_shows = g->clock & 8;
    g->over_pit = on_last_row(g);
    if (g->dying) {
        die(g, rom);
        return;
    }
    if (!g->health) {
        g->dying = DYING;
        return;
    }
    g->shield_up = s->state < SIMON_TO_STAIRS && (s->motion.row == MOTION_SHIELD || s->motion.row == MOTION_SHIELD_LOW);
    s->blink = g->laurel_for ? g->clock & 3 : 0;
    if (g->laurel_for && g->clock & 1) g->laurel_for--;
    if (fall_out(g, rom)) return;
    wade(g);
    push_aside(g);
    feel_ground(g, rom);
    move_up_and_down(g);
    move_sideways(g);
    act(g, rom);
    motion_run(&g->simon.motion, rom, &g->simon.figure);
}

/* ---- the whip ---- */

/* The whip is back: he goes on with what he did. */
static void lower_whip(Game *g, const Rom *rom) {
    enum { MOTION_STAIRS_DOWN = 2, MOTION_STAIRS_UP = 3 };
    Simon *s = &g->simon;
    s->state = s->before;
    /* The original keeps both in one place, so if he is dying he starts over with that. */
    if (g->dying) g->dying = s->state == SIMON_STANDS ? DYING : s->state == SIMON_WALKS ? SINKS : LIES;
    if (s->state == SIMON_WALKS) set_motion(s, MOTION_WALK);
    else if (in_air(s->state)) set_pose(g, rom, POSE_STANDS);
    else if (s->state == SIMON_KNEELS) set_pose(g, rom, POSE_LOW);
    else if (s->state == SIMON_ON_STAIRS) set_motion(s, s->right == s->rise_right ? MOTION_STAIRS_UP : MOTION_STAIRS_DOWN);
    memset(&g->whip_move, 0, sizeof g->whip_move);
}

/* Puts a part beside him, by a byte of the whip's list. */
static void place_part(Game *g, const Rom *rom, int part, unsigned at) {
    enum { KNEELING = 4 };
    const Simon *s = &g->simon;
    const int off = (int8_t)rom_byte(rom, FIXED_BANK, at), x = s->x + (s->right ? -off : off);
    g->whip_move.part[part].x = (uint8_t)x;
    g->whip_move.part[part].aside = x < 0 || x > 0xFF;
    if (part) g->whipped_aside = g->whip_move.part[part].aside;
    g->whip_move.part[part].y = (uint8_t)(s->y + (s->before == SIMON_KNEELS ? KNEELING : 0));
}

/* For each whip the ROM has a list of its three pictures, each with where it is, its number and
 * how long it lasts, and where and what the long end of the last one is. */
void whip_step(Game *g, const Rom *rom) {
    enum { MOVES = 3, ENTRY = 3, LONG_END = 9 };
    enum { WHIPS_STANDING = 0, WHIPS_KNEELING = 1, WHIPS_STAIRS_UP = 2, WHIPS_STAIRS_DOWN = 3 };
    Simon *s = &g->simon;
    WhipMove *w = &g->whip_move;
    if (!w->out) return;
    w->blink = g->whip == WHIP_CHAIN || g->whip == WHIP_MORNING_STAR ? g->clock & 3 : 0;
    w->right = g->whipped_right = s->right;
    const unsigned list = rom_word(rom, FIXED_BANK, rom_place(rom, WHIPS) + g->whip * 2u);
    if (w->wait) w->wait--;
    else if (w->at >= MOVES) {
        lower_whip(g, rom);
        return;
    } else {
        const unsigned entry = list + w->at * (unsigned)ENTRY;
        const unsigned pose = s->before == SIMON_KNEELS ? WHIPS_KNEELING : s->before != SIMON_ON_STAIRS ? WHIPS_STANDING
            : s->right == s->rise_right ? WHIPS_STAIRS_UP : WHIPS_STAIRS_DOWN;
        w->part[0].figure = rom_byte(rom, FIXED_BANK, entry + 1);
        w->wait = rom_byte(rom, FIXED_BANK, entry + 2);
        if (w->at == MOVES - 1) w->part[1].figure = rom_byte(rom, FIXED_BANK, list + LONG_END + 1);
        s->figure = rom_byte(rom, FIXED_BANK, rom_place(rom, WHIP_FIGURES) + pose * 4 + w->at);
        w->at++;
    }
    if (w->at == MOVES) place_part(g, rom, 1, list + LONG_END);
    place_part(g, rom, 0, list + (w->at ? w->at - 1u : 0u) * ENTRY);
}
