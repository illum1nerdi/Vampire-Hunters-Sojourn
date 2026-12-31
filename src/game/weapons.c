#include "weapons.h"

#include "enemies.h"
#include "goods.h"

/* In a thrown one, count is how far its course is, and count2 a time. */
enum { GRAVITY = 0x20, SPENT = 0x80 };

/* Rows of the table of motions. */
enum { MOTION_FIRE = 0x20, MOTION_BURNS, MOTION_BURNS_OUT, MOTION_DIAMOND = 0x30, MOTION_STAKE, MOTION_KNIFE, MOTION_BOTTLE, MOTION_GARLIC };

/* ---- blocks that break ---- */

/* The lower part of the address that a tile's number has in the console's picture memory. */
static unsigned picture_address(int col, int row) {
    enum { ROWS = 30, PAGE = 0x400 };
    return (unsigned)((col / SCREEN_COLS & 1) * PAGE + row % ROWS * SCREEN_COLS + col % SCREEN_COLS);
}

/* Books show themselves when a block breaks near them, or where holy water breaks one. */
static void show_books(Game *g, const Actor *bottle, int col, int row) {
    enum { UNDER = 8, TOP = 13, NEAR = 0x10, COLS = 5, ROWS = 0x50, ROW = 0x40, SHOWS = 0xFF };
    const unsigned block = picture_address(col, row) + ROW;
    unsigned at = block;
    for (int i = 0; i < ACTORS; i++) {
        Actor *a = &g->actors[i];
        if (a->type != ACTOR_FIND && a->type != ACTOR_BOOK) continue;
        if (change_on(g, CHANGE_WIDE) && a->away & AWAY_X) continue; /* no block breaks out there */
        if (bottle) {
            const int dx = a->x - bottle->x, dy = a->y - bottle->y;
            if (dx <= -NEAR || dx >= NEAR || dy <= -NEAR || dy >= NEAR) continue;
        } else {
            const int y = (uint8_t)(a->y + UNDER);
            if (y >= TOP) at = picture_address((g->view_x + a->x) / 8, (g->view_y + y - TOP) / 8);
            const int cols = (int)(block & 15) - (int)(at & 15), rows = (int)(block & 0xF0) - (int)(at & 0xF0);
            if (cols <= -COLS || cols >= COLS || rows <= -ROWS || rows >= ROWS || block >> 8 != at >> 8) continue;
        }
        a->away = 0;
        a->step = SHOWS;
    }
}

/* Blocks are two tiles wide and high. On the bridge to Dracula's castle they break only for one
 * who has all his parts and the cross. */
static void break_block(Game *g, int x, int y, const Actor *bottle) {
    enum { BRIDGE = 3, ALL_PARTS = 0x7F };
    if (g->kind == KIND_LATER_WOODS && g->area == BRIDGE && (g->relics != ALL_PARTS || !(g->things & HAS_SILVER_CROSS))) return;
    const int col = (g->view_x + x) / 8 & ~1, row = (g->view_y + y - SCENE_TOP) / 8 & ~1;
    game_sound(g, SOUND_BREAKS);
    game_break_block(g, col, row);
    show_books(g, bottle, col, row);
}

void whip_breaks(Game *g) {
    enum { LONG = 3, REACH = 0x10, HIGHER = 2 };
    const WhipMove *w = &g->whip_move;
    if (g->relic != RELIC_NAIL || !w->out || w->at != LONG) return;
    const int most = g->whip == WHIP_LEATHER ? 1 : g->whip < WHIP_MORNING_STAR ? 2 : 3;
    for (int i = 1; i <= most; i++) {
        const uint8_t x = (uint8_t)(g->simon.x + (g->simon.right ? i : -i) * REACH), y = (uint8_t)(g->simon.y - HIGHER);
        if (game_tile(g, x, y) != TILE_SOLID) continue;
        break_block(g, x, y, NULL);
        return;
    }
}

/* ---- which one ---- */

bool weapon_owned(const Game *g, int weapon) {
    if (weapon == WEAPON_LAURELS) return g->things & HAS_LAURELS;
    if (weapon == WEAPON_GARLIC) return g->things & HAS_GARLIC;
    return weapon != WEAPON_NONE && g->weapons >> (weapon - 1) & 1;
}

bool weapon_left(const Game *g, int weapon) {
    return weapon_owned(g, weapon) && (weapon != WEAPON_LAURELS || g->laurels) && (weapon != WEAPON_GARLIC || g->garlic);
}

void weapon_swap(Game *g, int way) {
    enum { ALL = WEAPON_COUNT - 1 };
    int weapon = g->weapon ? g->weapon : way > 0 ? ALL : 1;
    for (int i = 0; i < ALL; i++) {
        weapon = (weapon - 1 + way + ALL) % ALL + 1;
        if (!weapon_left(g, weapon)) continue;
        g->swap_way = (int8_t)(weapon == g->weapon ? 0 : way);
        g->weapon = (uint8_t)weapon;
        g->swap_shows = SWAP_SHOWS;
        return;
    }
}

/* ---- throwing ---- */

static bool pay(Game *g, int hearts) {
    if (g->hearts < hearts) return false;
    g->hearts = (uint16_t)(g->hearts - hearts);
    return true;
}

static void set_motion(Actor *a, uint8_t row) {
    a->blink = 0;
    a->motion = motion_of(row);
}

static void throw(Game *g, Actor *a, int speed_x, int speed_y, uint8_t motion, uint8_t sound) {
    const Simon *s = &g->simon;
    a->type = g->weapon;
    a->count = a->away = 0;
    a->state = STATE_NO_TOUCH | STATE_SHOT;
    a->right = s->right;
    a->x = s->x;
    a->y = s->y;
    a->speed_x = (int16_t)(s->right ? speed_x : -speed_x);
    a->speed_y = (int16_t)speed_y;
    set_motion(a, motion);
    game_sound(g, sound);
}

Throw weapon_throw(Game *g) {
    enum { FLIES = 0x200, SILVER_FLIES = 0x240, DIAMOND_FALLS = 0x100, LOBBED = 0x180, RISES = -0x100, DAGGER_FOR = 0x20, SAFE_FOR = 0xB4 };
    int slot = 0;
    while (slot < THROWN && g->thrown[slot].type) slot++;
    if (slot == THROWN) return THROW_WAITS;
    Actor *a = &g->thrown[slot];
    switch (g->weapon) {
    case WEAPON_DAGGER:
        if (slot) return THROW_WAITS;
        throw(g, a, FLIES, 0, MOTION_KNIFE, SOUND_THROWS);
        a->count2 = DAGGER_FOR;
        return THROW_FLIES;
    case WEAPON_SILVER_KNIFE:
        if (!pay(g, 1)) return THROW_REFUSED;
        throw(g, a, SILVER_FLIES, 0, MOTION_KNIFE, SOUND_THROWS);
        return THROW_FLIES;
    case WEAPON_GOLDEN_KNIFE:
        if (!pay(g, 2)) return THROW_REFUSED;
        throw(g, a, FLIES, 0, MOTION_KNIFE, SOUND_THROWS_GOLD);
        return THROW_FLIES;
    case WEAPON_HOLY_WATER:
        if (slot) return THROW_WAITS;
        throw(g, a, LOBBED, RISES, MOTION_BOTTLE, SOUND_THROWS);
        return THROW_FLIES;
    case WEAPON_DIAMOND:
        if (!pay(g, 1)) return THROW_REFUSED;
        throw(g, a, FLIES, DIAMOND_FALLS, MOTION_DIAMOND, SOUND_THROWS);
        return THROW_FLIES;
    case WEAPON_SACRED_FLAME:
        if (!pay(g, 1)) return THROW_REFUSED;
        throw(g, a, LOBBED, RISES, MOTION_FIRE, SOUND_THROWS);
        return THROW_FLIES;
    case WEAPON_OAK_STAKE:
        if (g->kind != KIND_MANSION) return THROW_REFUSED;
        throw(g, a, LOBBED, 0, MOTION_STAKE, SOUND_THROWS);
        g->weapons &= (uint8_t)~HAS_STAKE;
        if (change_on(g, CHANGE_SWAP)) weapon_swap(g, 1);
        if (g->weapon == WEAPON_OAK_STAKE) g->weapon = WEAPON_NONE;
        return THROW_FLIES;
    case WEAPON_LAURELS:
        if (!g->laurels) return THROW_REFUSED;
        g->laurels--;
        g->laurel_for = SAFE_FOR;
        game_sound(g, SOUND_LAURELS);
        return THROW_USED;
    case WEAPON_GARLIC:
        if (!g->garlic) return THROW_REFUSED;
        g->garlic--;
        throw(g, a, 0, 0, MOTION_GARLIC, SOUND_THROWS);
        return THROW_FLIES;
    default: return THROW_REFUSED;
    }
}

/* ---- each one's way ---- */

static TileClass tile_by(const Game *g, const Actor *a, int dx, int dy) { return game_tile(g, (uint8_t)(a->x + dx), (uint8_t)(a->y + dy)); }

static void stop(Actor *a) { a->speed_x = a->speed_y = 0; }

static void golden_knife(Game *g, Actor *a) {
    enum { FLIES, HIT, WAITS, BURNS, WAIT = 4, BURN = 0x3C };
    a->blink = g->clock & 3;
    switch (a->count) {
    case FLIES: break;
    case HIT:
        a->count2 = WAIT;
        a->count = WAITS;
        break;
    case WAITS:
        if (--a->count2) break;
        set_motion(a, MOTION_FIRE);
        a->count2 = BURN;
        a->count = BURNS;
        stop(a);
        break;
    default:
        if (!--a->count2) a->type = SPENT;
        break;
    }
}

static void holy_water(Game *g, Actor *a) {
    a->speed_y += GRAVITY;
    const TileClass tile = tile_by(g, a, 0, 0);
    if (tile == TILE_AIR) return;
    if (tile == TILE_SOLID) {
        break_block(g, a->x, a->y, a);
        return;
    }
    game_sound(g, SOUND_SHATTERS);
    a->type = SPENT;
}

static void diamond(Game *g, Actor *a) {
    const int way = g->clock & 1 ? 8 : -8;
    if (tile_by(g, a, 0, way) != TILE_AIR) a->speed_y = (int16_t)-a->speed_y;
    else if (tile_by(g, a, way, 0) != TILE_AIR) a->speed_x = (int16_t)-a->speed_x;
    else return;
    game_sound(g, SOUND_BOUNCES);
}

/* On the ground it burns high, and then low. False if the view has left it. */
static bool flame(Game *g, Actor *a, int view_dy) {
    enum { FLIES, BURNS, LOW, UNDER = 8, PICTURES = 5, TOP = 8, BOTTOM = 0xF0 };
    static const uint8_t higher[] = { 0, 0, 4, 8, 12, 16, 16, 16, 12, 8, 4, 0 };
    if (a->count == FLIES) {
        a->speed_y += GRAVITY;
        if (tile_by(g, a, 0, UNDER) == TILE_AIR) return true;
        set_motion(a, MOTION_BURNS);
        game_sound(g, SOUND_BURNS);
        stop(a);
        a->step = a->y;
        a->count = BURNS;
        return true;
    }
    int height = a->motion.at;
    if (a->count == BURNS && height == PICTURES && !a->motion.wait) {
        set_motion(a, MOTION_BURNS_OUT);
        a->count = LOW;
        return true;
    }
    if (a->count == LOW) {
        if (height == PICTURES && a->motion.wait == 1) {
            a->type = SPENT;
            return true;
        }
        height = height == PICTURES ? 0 : height + PICTURES + 1;
    }
    a->step = (uint8_t)(a->step + view_dy);
    if (a->step < TOP || a->step >= BOTTOM) return false;
    a->y = (uint8_t)(a->step - higher[height]);
    return true;
}

void weapons_step(Game *g, const Rom *rom) {
    enum { UNDER = 8 };
    for (int i = 0; i < THROWN; i++) {
        Actor *a = &g->thrown[i];
        if (!a->type) continue;
        if (a->type & SPENT) {
            actor_remove(a);
            return; /* the original looks no further */
        }
        actor_follow_view(g, a, g->moved_x, g->moved_y);
        switch (a->type) {
        case WEAPON_DAGGER:
            if (!--a->count2) a->type = SPENT;
            break;
        case WEAPON_SILVER_KNIFE: a->blink = 1; break;
        case WEAPON_GOLDEN_KNIFE: golden_knife(g, a); break;
        case WEAPON_HOLY_WATER: holy_water(g, a); break;
        case WEAPON_DIAMOND: diamond(g, a); break;
        case WEAPON_SACRED_FLAME:
            if (flame(g, a, g->moved_y)) break;
            actor_remove(a);
            return;
        case WEAPON_OAK_STAKE: a->blink = g->clock & 3; break;
        case WEAPON_GARLIC:
            if (a->count) break;
            a->speed_y += GRAVITY;
            if (tile_by(g, a, 0, UNDER) == TILE_AIR) break;
            stop(a);
            a->count++;
            break;
        default: continue; /* the view left it */
        }
        motion_run(&a->motion, rom, &a->figure);
        actor_move(g, a);
    }
}
