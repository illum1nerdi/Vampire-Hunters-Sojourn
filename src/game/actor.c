#include "actor.h"

#include <stdlib.h>
#include <string.h>

#include "enemies.h"
#include "goods.h"
#include "game.h"
#include "simon.h"

enum { BANK = 1 };

/* ---- helpers for each type's rules ---- */

void actor_face(const Game *g, Actor *a) {
    if (change_on(g, CHANGE_WIDE)) a->right = actor_x(a) < g->simon.x;
    else a->right = (a->x < g->simon.x) == !(a->away & AWAY_X);
}

void actor_go(Actor *a, int speed) { a->speed_x = (int16_t)(a->right ? speed : -speed); }

void actor_go_to_simon(const Game *g, Actor *a, int speed) {
    actor_face(g, a);
    actor_go(a, speed);
}

void actor_turn(Actor *a) {
    a->right = !a->right;
    a->speed_x = (int16_t)-a->speed_x;
}

void actor_stop(Actor *a) { a->speed_x = a->speed_y = 0; }

void actor_set_motion(Actor *a, const Rom *rom, uint8_t row) {
    a->blink = 0;
    a->motion = motion_of(row);
    motion_run(&a->motion, rom, &a->figure);
}

void actor_remove(Actor *a) { *a = (Actor){ .motion = { a->motion.row, 0, a->motion.wait } }; }

bool actor_open(const Game *g, const Actor *a, int dx, int dy) {
    enum { SHORE = 0x10, NEAR = -0x80 };
    const int x = actor_x(a) + dx;
    /* The ferry leaves the lake where it begins. */
    if (a->type == ACTOR_FERRYMAN && x < 0 && x >= NEAR && g->view_x + x < SHORE) return true;
    const TileClass tile = game_tile_wide(g, x, a->y + dy);
    return tile == TILE_AIR || tile == TILE_SWAMP;
}

/* The original looks at the ground in every other step only. */
static bool looks(const Game *g) { return !(g->clock & 1); }

bool actor_blocked(const Game *g, const Actor *a, int dx, int dy) { return looks(g) && !actor_open(g, a, dx, dy); }
bool actor_over_edge(const Game *g, const Actor *a, int dx, int dy) { return looks(g) && actor_open(g, a, dx, dy); }

enum { BESIDE = 6, UNDER = 0x10 };
void actor_turn_at_wall(const Game *g, Actor *a) {
    if (actor_blocked(g, a, a->right ? BESIDE : -BESIDE, 0)) actor_turn(a);
}
void actor_turn_at_edge(const Game *g, Actor *a) {
    if (actor_over_edge(g, a, a->right ? BESIDE : -BESIDE, UNDER)) actor_turn(a);
}

void actor_snap(const Game *g, Actor *a) {
    const int row = a->y < SCENE_TOP ? 0 : g->view_y + a->y - SCENE_TOP;
    a->y = (uint8_t)((row & ~7) - (g->view_y - SCENE_TOP));
}

Actor *actor_free(Game *g) {
    for (int i = 0; i < ACTORS; i++)
        if (!g->actors[i].type) return &g->actors[i];
    return NULL;
}

/* ---- shots ---- */

/* A quarter circle in 16 steps, times one of six speeds. Sets a speed of 256ths. */
static int part_of_speed(const Rom *rom, uint8_t angle, int speed) {
    enum { COSINES = 0x8D65 };
    const int quarter = angle >> 4, in = angle & 15;
    const int full = rom_byte(rom, BANK, COSINES + (unsigned)(quarter & 1 ? 16 - in : in));
    int v = full;
    switch (speed) {
    case 1: v = full >> 2; break;
    case 2: v = full >> 1; break;
    case 3: v = full + (full >> 1) + (full & 1); break;
    case 4: v = full * 2; break;
    case 5: v = full * 4; break;
    default: break;
    }
    return quarter == 0 || quarter == 3 ? v : -v;
}

/* In the original's tables two areas share a byte. */
static int half_byte(const Rom *rom, int bank, unsigned table, unsigned index) {
    const uint8_t both = rom_byte(rom, bank, table + index / 2);
    return index & 1 ? both & 15 : both >> 4;
}

void actor_fly(Actor *a, const Rom *rom, uint8_t angle, int speed) {
    enum { QUARTER = 0x10, CIRCLE = 0x3F };
    a->speed_x = (int16_t)part_of_speed(rom, angle, speed);
    a->speed_y = (int16_t)part_of_speed(rom, (angle - QUARTER) & CIRCLE, speed);
}

void actor_shoot(Game *g, const Rom *rom, const Actor *from, ActorType type, uint8_t angle) {
    enum { SPEEDS = 0x8E8A, HIGHER = 8 };
    Actor *shot = actor_free(g);
    if (!shot) return;
    const int speed = half_byte(rom, BANK, rom_word(rom, BANK, SPEEDS + g->kind * 2u), g->area);
    shot->type = (uint8_t)type;
    shot->x = from->x;
    shot->y = (uint8_t)(from->y - HIGHER);
    actor_fly(shot, rom, angle, speed);
}

void actor_shoot_at_simon(Game *g, const Rom *rom, const Actor *from, ActorType type) {
    enum { ANGLES = 0x8DAA, QUARTERS = 0x8DEA, LOWER = 8, CIRCLE = 0x3F };
    const Simon *s = &g->simon;
    const bool left = from->x >= s->x, up = from->y >= s->y;
    uint8_t across = (uint8_t)(left ? from->x - s->x : s->x - from->x);
    uint8_t down = (uint8_t)(up ? from->y - s->y : s->y + LOWER - from->y);
    const unsigned quarter = (unsigned)left + (up ? 2 : 0);
    if (quarter == 1 || quarter == 2) {
        const uint8_t swap = across;
        across = down;
        down = swap;
    }
    const uint8_t angle = rom_byte(rom, BANK, ANGLES + (uint8_t)((down >> 2 & 0xF8) + (across >> 5)));
    actor_shoot(g, rom, from, type, (angle + rom_byte(rom, BANK, QUARTERS + quarter)) & CIRCLE);
}

void actors_splash(Game *g, const Rom *rom, uint8_t x, uint8_t y) {
    enum { SPEEDS = 0xE355, DROPS = 3 };
    game_sound(g, SOUND_SPLASH);
    int drop = 0;
    for (int i = ACTORS - 1; i >= ACTORS - DROPS; i--) {
        Actor *a = &g->actors[i];
        if (a->type) continue;
        const unsigned at = rom_place(rom, SPEEDS) + (unsigned)drop++ * 4;
        a->type = ACTOR_DROP;
        a->x = x;
        a->y = y;
        a->speed_y = (int16_t)(rom_byte(rom, FIXED_BANK, at) << 8 | rom_byte(rom, FIXED_BANK, at + 1));
        a->speed_x = (int16_t)(rom_byte(rom, FIXED_BANK, at + 2) << 8 | rom_byte(rom, FIXED_BANK, at + 3));
        a->right = a->speed_x >= 0;
    }
}

/* ---- in and out of the view ---- */

/* Beyond the view one is kept for a while, half a view away, and then it is gone. */
enum { NEAR_LEFT = 8, NEAR_RIGHT = 0xF8, GONE_RIGHT = 0x40, GONE_LEFT = 0xC0, LOW = 0xE0, GONE_LOW = 0x20 };

static void set_away(Actor *a, uint8_t bit, bool on) { a->away = (uint8_t)(on ? a->away | bit : a->away & ~bit); }

static void see_x(Actor *a) {
    if (!(a->away & AWAY_X)) set_away(a, AWAY_SIDE, a->x >= NEAR_RIGHT || a->x < NEAR_LEFT);
}
static void see_y(Actor *a, uint8_t high) {
    if (!(a->away & AWAY_Y)) set_away(a, AWAY_LOW, a->y >= LOW || a->y < high);
}

/* More is seen than the original's view. His own weapons keep the original's reach. */
static bool sees_more(const Game *g, const Actor *a) {
    const Sight sight = game_sight(g, g->view_x);
    return sight.to - sight.from > SCREEN_WIDTH && !(a >= g->thrown && a < g->thrown + THROWN);
}

/* In a wide picture a shot flies on to its edge, but beyond the original's view it hits nobody. */
enum { SHOT_RIGHT = 0xFC, SHOT_LEFT = 0x0C, BESIDE_SIGHT = 8 };
static void settle_shot(const Game *g, Actor *a, bool over) {
    if (over) a->away ^= AWAY_X;
    const Sight sight = game_sight(g, g->view_x);
    const int x = actor_x(a);
    if (x < sight.from - BESIDE_SIGHT || x >= sight.to + BESIDE_SIGHT) actor_remove(a);
    else set_away(a, AWAY_SIDE, x < SHOT_LEFT || x >= SHOT_RIGHT);
}

/* After x changed; over: it ran over the byte's end. False if the actor is gone. In a wide picture one is
 * kept for as far as its place can be told. */
static bool settle_x(const Game *g, Actor *a, bool over) {
    enum { FAR_RIGHT = 0x7E, FAR_LEFT = 0x82 };
    const bool more = sees_more(g, a);
    if (over) a->away ^= AWAY_X;
    else if (a->away & AWAY_X && a->x >= (more ? FAR_RIGHT : GONE_RIGHT) && a->x < (more ? FAR_LEFT : GONE_LEFT)) {
        actor_remove(a);
        return false;
    }
    see_x(a);
    return true;
}
static bool settle_y(Actor *a, bool over, uint8_t high) {
    if (over) a->away ^= AWAY_Y;
    else if (a->away & AWAY_Y && a->y >= GONE_LOW && a->y < LOW) {
        actor_remove(a);
        return false;
    }
    see_y(a, high);
    return true;
}

/* The view moved, so everyone moves the other way in it. */
void actor_follow_view(const Game *g, Actor *a, int dx, int dy) {
    enum { HIGH = 0x10 };
    if (a->state & STATE_NEW) {
        a->state &= (uint8_t)~STATE_NEW;
        return;
    }
    if (dx) {
        const int x = a->x + dx;
        const bool over = x < 0 || x > 0xFF;
        a->x = (uint8_t)x;
        if (!(a->state & STATE_SHOT)) settle_x(g, a, over);
        else if (sees_more(g, a)) settle_shot(g, a, over);
        else if (over) actor_remove(a);
    }
    if (dy) {
        const int y = a->y + dy;
        const bool over = y < 0 || y > 0xFF;
        a->y = (uint8_t)y;
        if (!(a->state & STATE_SHOT)) settle_y(a, over, HIGH);
        else if (over) actor_remove(a);
    }
}

void actor_move(const Game *g, Actor *a) {
    enum { HIGH = 8 };
    const bool shot = a->state & STATE_SHOT;
    const int y = a->y * 256 + a->y_part + a->speed_y;
    a->y = (uint8_t)(y >> 8);
    a->y_part = (uint8_t)y;
    if (shot) {
        if (a->y >= LOW || a->y < GONE_LOW) {
            actor_remove(a);
            return;
        }
    } else if (!settle_y(a, y < 0 || y > 0xFFFF, HIGH)) return;
    const int x = a->x * 256 + a->x_part + a->speed_x;
    a->x = (uint8_t)(x >> 8);
    a->x_part = (uint8_t)x;
    if (!shot) settle_x(g, a, x < 0 || x > 0xFFFF);
    else if (sees_more(g, a)) settle_shot(g, a, x < 0 || x > 0xFFFF);
    else if (a->x >= SHOT_RIGHT || a->x < SHOT_LEFT) actor_remove(a);
}

/* ---- the room's list ---- */

bool actors_carry_him(const Game *g) {
    for (int i = 0; i < ACTORS; i++)
        if (g->actors[i].type && g->actors[i].carries) return true;
    return false;
}

/* What he travels with stays. */
void actors_clear(Game *g) {
    const bool on_ferry = actors_carry_him(g);
    for (int i = 0; i < ACTORS; i++) {
        const uint8_t type = g->actors[i].type;
        if (type != ACTOR_WHIRLWIND && !(on_ferry && (type == ACTOR_FERRYMAN || type == ACTOR_FERRY))) actor_remove(&g->actors[i]);
    }
    for (int i = 0; i < THROWN; i++) actor_remove(&g->thrown[i]);
}

static void read_list(Game *g, const Rom *rom) {
    enum { LISTS = 0x8192 };
    const unsigned areas = rom_word(rom, BANK, LISTS + g->kind * 2u), sections = rom_word(rom, BANK, areas + g->area * 2u);
    g->who = (uint16_t)rom_word(rom, BANK, sections + (g->section & 0x7Fu) * 2);
}

/* The original forgets the numbers of all but two, so those who stay may come once more. */
static void forget_places(Game *g) {
    for (int i = 2; i < ACTORS; i++) g->actors[i].place = 0;
}

void actors_enter(Game *g, const Rom *rom) {
    actors_clear(g);
    forget_places(g);
    read_list(g, rom);
    g->who_at_once = true;
}

void actors_turn(Game *g) {
    if (g->kind == KIND_TOWN) actors_clear(g);
    forget_places(g);
}

static uint8_t health_at_night(const Game *g, uint8_t type, uint8_t health) {
    const bool same = type == 0x21 || type == 0x22 || (type >= 0x25 && type < 0x28) || (type >= 0x2D && type < 0x30) || type == 0x34;
    return (uint8_t)(!g->night || g->kind == KIND_MANSION || same ? health : health * 2);
}

enum { PERSON = 0x80 };

static bool has_ferry(const Game *g) {
    for (int i = 0; i < ACTORS; i++)
        if (g->actors[i].type == ACTOR_FERRYMAN && g->actors[i].step) return true;
    return false;
}

static void arrive(Game *g, uint8_t place, uint8_t type, uint8_t what, int x, uint8_t y) {
    Actor *a = NULL;
    for (int i = ACTORS - 1; i >= 0; i--) {
        Actor *one = &g->actors[i];
        if (!one->type) a = one;
        else if (one->place == place) return; /* it is here already */
    }
    if (!a) return;
    if (type == (PERSON | ACTOR_FERRYMAN) && has_ferry(g)) return;
    /* In a town the people are out by day and the others at night. Signs stay. */
    if (g->kind == KIND_TOWN && type != (PERSON | ACTOR_SIGN) && !(type & PERSON) != g->night) return;
    actor_remove(a);
    a->type = type & 0x7F;
    a->place = place;
    if (type & PERSON) a->says = what;
    else a->health = health_at_night(g, type, what);
    a->x = (uint8_t)x;
    if (x < 0 || x > 0xFF) a->away = AWAY_X;
    a->y = y;
    a->state = STATE_NEW;
}

/* In a wide picture they come at its edges, just out of sight. */
static void arrive_wide(Game *g, const Rom *rom) {
    enum { ENTRY = 4, END = 0xFF, EDGE = 4, MOST = 64 };
    const Sight sight = game_sight(g, g->view_x);
    const int from = sight.from - BESIDE_SIGHT, to = sight.to + BESIDE_SIGHT;
    for (int i = 0; i < MOST; i++) {
        const unsigned at = g->who + (unsigned)i * ENTRY;
        const uint8_t col = rom_byte(rom, BANK, at), type = rom_byte(rom, BANK, at + 2);
        if (col == END) break;
        const int x = col * 16 - g->view_x, y = rom_byte(rom, BANK, at + 1) * 16 - g->view_y;
        if (!enemy_known(type) || x < from || x > to || y < 0 || y > 0xFF) continue;
        const bool edge = x < from + EDGE || x > to - EDGE || y < EDGE || y > 0xFF - EDGE;
        if (edge || g->who_at_once) arrive(g, (uint8_t)(i + 1), type, rom_byte(rom, BANK, at + 3), x, (uint8_t)y);
    }
    g->who_at_once = false;
}

/* Each entry has x and y in blocks of 16 dots, the type and its health. They are in the order
 * of x. Without at_once, only those at the view's edge come. */
void actors_arrive(Game *g, const Rom *rom) {
    enum { ENTRY = 4, END = 0xFF, NOWHERE = 0xFE, EDGE = 4, MOST = 64 };
    const Sight sight = game_sight(g, g->view_x);
    if (sight.to - sight.from > SCREEN_WIDTH) {
        arrive_wide(g, rom);
        return;
    }
    bool started = false;
    for (int i = 0; i < MOST; i++) {
        const unsigned at = g->who + (unsigned)i * ENTRY;
        const uint8_t col = rom_byte(rom, BANK, at), type = rom_byte(rom, BANK, at + 2);
        uint8_t row = rom_byte(rom, BANK, at + 1);
        if (col == END) break;
        if (!enemy_known(type)) row = NOWHERE;
        if (!started && (col < (uint8_t)(g->view_x / 16) || row < (uint8_t)(g->view_y / 16))) continue;
        started = true;
        const int x = col * 16 - g->view_x, y = row * 16 - g->view_y;
        if (x > 0xFF) break;
        if (x < 0 || y < 0 || y > 0xFF) continue;
        const bool edge = x < EDGE || x > 0xFF - EDGE || y < EDGE || y > 0xFF - EDGE;
        if (edge || g->who_at_once) arrive(g, (uint8_t)(i + 1), type, rom_byte(rom, BANK, at + 3), x, (uint8_t)y);
    }
    g->who_at_once = false;
}

/* No monster appears right beside him. It goes further off, on the side where it is or else the other,
 * if the ground there is the same. If not, it isn't there. */
static void keep_off(const Game *g, Actor *a) {
    enum { ASIDE = 64, ABOVE = 48, EDGE = 8, FROM = -8, TO = 32, ROW = 8 };
    if (a->away & AWAY_X || abs(a->x - g->simon.x) >= ASIDE || abs(a->y - g->simon.y) >= ABOVE) return;
    for (int i = 0; i < 2; i++) {
        const int x = g->simon.x + ((a->x < g->simon.x) == !i ? -ASIDE : ASIDE);
        bool same = x >= EDGE && x < SCREEN_WIDTH - EDGE;
        for (int y = FROM; y <= TO && same; y += ROW) same = game_tile(g, x, a->y + y) == game_tile(g, a->x, a->y + y);
        if (!same) continue;
        a->x = (uint8_t)x;
        return;
    }
    actor_remove(a);
}

void actors_swap(Game *g, const Rom *rom) {
    actors_turn(g);
    if (g->kind != KIND_TOWN) return;
    g->near_someone = 0;
    g->who_at_once = true;
    actors_arrive(g, rom);
    for (int i = 0; i < ACTORS && g->night; i++)
        if (g->actors[i].type && g->actors[i].type != ACTOR_SIGN) keep_off(g, &g->actors[i]);
    actors_step(g, rom, 0, 0); /* so that they can be seen */
}

/* ---- hits ---- */

/* How big one is: its middle is lower by down, and it reaches so far up, down and aside. */
typedef struct { uint8_t down, tall, wide; } Size;
static Size size_of(const Rom *rom, const Actor *a) {
    enum { LISTS = 0x8AC0, SIZES = 0x8B7E };
    const unsigned list = rom_word(rom, BANK, LISTS + a->type * 2u);
    const unsigned at = SIZES + rom_byte(rom, BANK, list + (a->motion.at ? a->motion.at - 1u : 0u)) * 3u;
    return (Size){ rom_byte(rom, BANK, at), rom_byte(rom, BANK, at + 1), rom_byte(rom, BANK, at + 2) };
}

/* The shorter way round, as places are bytes. */
static int distance(uint8_t a, uint8_t b) {
    const uint8_t d = (uint8_t)(a - b);
    return d & 0x80 ? (uint8_t)-d : d;
}

/* The original's comparisons in bytes: true if a - b - c is below 0 as a signed byte. */
static bool within(int far, int one, int two) { return (int8_t)(far - one - two) < 0; }

static void gain_experience(Game *g, const Rom *rom, int by) {
    enum { LIMITS = 0xD5A9, LEVELS = 0xD597, ENTRY = 3, LEVEL_LAST = 6, MORE_HEALTH = 16 };
    const int limit = half_byte(rom, FIXED_BANK, rom_word(rom, FIXED_BANK, rom_place(rom, LIMITS) + g->kind * 2u), g->area);
    if (g->level >= limit) return;
    g->experience = (uint16_t)(g->experience + by);
    if (g->level >= LEVEL_LAST) {
        g->experience = 0;
        return;
    }
    const unsigned at = rom_place(rom, LEVELS) + g->level * (unsigned)ENTRY;
    const uint8_t low = rom_byte(rom, FIXED_BANK, at), high = rom_byte(rom, FIXED_BANK, at + 1);
    const int needed = ((high >> 4) * 10 + (high & 15)) * 100 + (low >> 4) * 10 + (low & 15);
    if (g->experience < needed) return;
    g->experience = (uint16_t)(g->experience - needed);
    if (rom_byte(rom, FIXED_BANK, at + 2)) g->health_most += MORE_HEALTH;
    g->level++;
    game_level_up(g);
}

static void take_hearts(Game *g, const Rom *rom, int hearts) {
    enum { MOST = 256 };
    g->hearts = (uint16_t)(g->hearts + hearts);
    if (g->hearts >= MOST && g->hearts % 100 >= MOST % 100) g->hearts = (uint16_t)(g->hearts / 100 * 100 + MOST % 100);
    gain_experience(g, rom, hearts - 1);
}

/* The box waits for the whip's button. */
static void meet(Game *g, const Rom *rom, const Actor *a) {
    enum { STEPS = 2, FERRY = 0x0B, LAST_AREA = 7 };
    if (g->ferry_goes && actors_carry_him(g)) return;
    g->near_someone = STEPS;
    switch (a->type) {
    case ACTOR_MERCHANT: box_open(&g->box, BOX_SHOP, goods_text(rom, a->says), a->says); break;
    case ACTOR_GIVER: case ACTOR_HERMIT: box_open(&g->box, BOX_GIFT, 0, a->says); break;
    case ACTOR_PRIEST: box_open(&g->box, BOX_HEAL, a->says, 0); break;
    case ACTOR_FERRYMAN: /* with the heart he goes to the mansion */
        g->ferry_turns = g->relic == RELIC_HEART && g->area == LAST_AREA && g->section & 1;
        box_open(&g->box, BOX_FERRY, FERRY + g->ferry_turns, 0);
        break;
    default: box_open(&g->box, BOX_TALK, a->says, 0); break;
    }
    g->box.who = a->type;
}

static void touch(Game *g, const Rom *rom, Actor *a) {
    enum { SMALL_HEART = 0x8B, HALF_HEART, BIG_HEART, SAFE = 0x40, FIRST_PART = 8, CROSS = 0x26, DAMAGES = 0x8BB7, LEVELS = 0x8BF1 };
    if (a->state & STATE_NO_TOUCH) return;
    if (a->state & STATE_TALKS) {
        meet(g, rom, a);
        return;
    }
    if (a->state & STATE_ITEM && (a->type == ACTOR_FIND || a->type == ACTOR_BOOK || a->type == ACTOR_ORB || a->type == ACTOR_PRIZE)) {
        if (a->type == ACTOR_FIND) g->weapons |= HAS_FLAME;
        if (a->type == ACTOR_ORB) g->relics |= (uint8_t)(1 << ((a->health & 15) - FIRST_PART));
        if (a->type == ACTOR_PRIZE) {
            if (a->health == CROSS) g->things |= HAS_SILVER_CROSS;
            else g->weapons |= HAS_GOLDEN_KNIFE;
        }
        game_sound(g, SOUND_FOUND);
        box_open(&g->box, BOX_TALK, a->health, 0);
        g->box.at_once = true;
        g->box.who = a->type;
        g->near_someone = 1;
        actor_remove(a);
        return;
    }
    if (a->state & STATE_ITEM) {
        const int hearts = a->figure == SMALL_HEART ? 2 : a->figure == HALF_HEART ? 4 : a->figure == BIG_HEART ? 6 : 0;
        if (hearts) take_hearts(g, rom, hearts);
        game_sound(g, SOUND_HEART);
        actor_remove(a);
        return;
    }
    if (g->shield_up && a->state & STATE_SHOT && (a->type == ACTOR_FIREBALL || a->type == ACTOR_FIREBALL + 1) && a->right != g->simon.right) {
        game_sound(g, SOUND_SHIELD);
        a->state |= STATE_NO_TOUCH;
        a->speed_x = (int16_t)-a->speed_x;
        return;
    }
    if (g->safe || g->laurel_for) return;
    const unsigned level = rom_word(rom, BANK, LEVELS + g->level * 2u);
    simon_hurt(g, rom_byte(rom, BANK, level + (unsigned)half_byte(rom, BANK, DAMAGES, a->type)));
    g->safe = SAFE;
    simon_knock(g, a->x >= g->simon.x);
}

/* Half of them in one step, the other half in the next. */
static void touch_simon(Game *g, const Rom *rom) {
    enum { SIMON_WIDE = 6, SIMON_TALL = 10, LOWER = 3 };
    if (g->dying) return;
    if (g->safe) g->safe--;
    for (int i = g->clock & 1 ? 1 : 0; i < ACTORS; i += 2) {
        Actor *a = &g->actors[i];
        if (!a->type || a->type & 0x80 || a->away) continue;
        const Size size = size_of(rom, a);
        if (!within(distance(g->simon.x, a->x), size.wide, SIMON_WIDE)) continue;
        if (!within(distance((uint8_t)(g->simon.y + LOWER), (uint8_t)(a->y + size.down)), size.tall, SIMON_TALL)) continue;
        touch(g, rom, a);
        return;
    }
}

static void slay(Game *g, Actor *a, bool by_whip) {
    if (a->type == ACTOR_DRACULA) {
        game_sound(g, SOUND_STOP);
        game_sound(g, SOUND_MASTER);
        a->type = ACTOR_DRACULA_BURNS;
        a->state = a->health = 0;
        return;
    }
    if (a->type == ACTOR_CARMILLA || a->type == ACTOR_DEATH) {
        actor_remove(a);
        a->type = ACTOR_PRIZE;
        game_sound(g, SOUND_MASTER);
        return;
    }
    game_sound(g, SOUND_SLAIN);
    if (by_whip && a->state & STATE_SHOT) {
        actor_remove(a);
        return;
    }
    a->count = a->type;
    actor_stop(a);
    a->state = 0;
    a->step = 0;
    a->type = ACTOR_SLAIN;
}

static void whip_hits(Game *g, const Rom *rom) {
    enum { LONG = 3, REACHES = 0x8BDD, FORCES = 0x8BE2, FAR_OFF = 0x16, HIGHER = 4, WHIP_TALL = 4, HURT = 0x10 };
    if (!g->whip_move.out || g->whip_move.at != LONG) return;
    const uint8_t x = (uint8_t)(g->simon.x + (g->simon.right ? FAR_OFF : -FAR_OFF)), y = (uint8_t)(g->simon.y - HIGHER);
    const uint8_t reach = rom_byte(rom, BANK, REACHES + g->whip), force = rom_byte(rom, BANK, FORCES + g->whip);
    for (int i = 0; i < ACTORS; i++) {
        Actor *a = &g->actors[i];
        if (!a->type || a->type & 0x80 || a->hurt || a->type == ACTOR_SLAIN || a->type == ACTOR_LEFT) continue;
        if (a->state & (STATE_NO_TOUCH | STATE_TALKS | STATE_ITEM) || a->away) continue;
        const Size size = size_of(rom, a);
        if (!within(distance(x, a->x), size.wide, reach)) continue;
        if (!within(distance(y, (uint8_t)(a->y + size.down)), size.tall, WHIP_TALL)) continue;
        if (!a->health) return;
        const bool dead = a->health <= force;
        a->health = (uint8_t)(a->health - force);
        if (dead) slay(g, a, true);
        else {
            game_sound(g, SOUND_HIT);
            a->hurt = HURT;
        }
        return; /* one at a time */
    }
}

/* The stake is for the orb. */
static void break_orb(Game *g, Actor *orb) {
    orb->step = orb->blink = 1;
    game_sound(g, SOUND_STOP);
    game_sound(g, SOUND_ORB);
    g->mode = MODE_SHAKES;
    g->mode_wait = SHAKES_FOR;
}

static void weapons_hit(Game *g, const Rom *rom) {
    enum { BY_WHIP = 0x8BE2, BY_WEAPON = 0x8BE7, SMALL = 4, HURT = 0x20 };
    for (int i = 0; i < THROWN; i++) {
        Actor *one = &g->thrown[i];
        if (!one->type || one->away) continue;
        const bool as_whip = one->type == WEAPON_SILVER_KNIFE || one->type == WEAPON_GOLDEN_KNIFE || one->type == WEAPON_DIAMOND || one->type == WEAPON_SACRED_FLAME;
        uint8_t force = rom_byte(rom, BANK, as_whip ? BY_WHIP + g->whip : BY_WEAPON + one->type);
        if (as_whip && one->type != WEAPON_GOLDEN_KNIFE) force /= 2;
        for (int j = 0; j < ACTORS; j++) {
            Actor *a = &g->actors[j];
            if (!a->type || a->type == ACTOR_SLAIN || a->type == ACTOR_LEFT || a->hurt) continue;
            if (a->type != ACTOR_ORB && (a->away || a->state & (STATE_NO_TOUCH | STATE_TALKS | STATE_SHOT))) continue;
            const Size size = size_of(rom, a);
            if (!within(distance(one->x, a->x), size.wide, SMALL)) continue;
            if ((int8_t)(distance(one->y, (uint8_t)(a->y + size.down)) - size.tall - SMALL) > 0) continue;
            if (one->type == WEAPON_OAK_STAKE) {
                if (a->type != ACTOR_ORB) return;
                actor_remove(one);
                break_orb(g, a);
                return;
            }
            if (a->state & STATE_ITEM) continue;
            if (a->type == ACTOR_CARMILLA && one->type != WEAPON_GOLDEN_KNIFE) continue;
            if (one->type == WEAPON_GOLDEN_KNIFE && !one->count) one->count++;
            if (!a->health) continue;
            const bool dead = a->health <= force;
            a->health = (uint8_t)(a->health - force);
            if (dead) slay(g, a, false);
            else {
                game_sound(g, SOUND_HIT);
                a->hurt = HURT;
            }
            return;
        }
    }
}

void actors_touch(Game *g, const Rom *rom) {
    weapons_hit(g, rom);
    touch_simon(g, rom);
    whip_hits(g, rom);
}

/* ---- each step ---- */

void actors_step(Game *g, const Rom *rom, int view_dx, int view_dy) {
    for (g->acting = 0; g->acting < ACTORS; g->acting++) {
        Actor *a = &g->actors[g->acting];
        if (!a->type || a->type & 0x80) continue;
        actor_follow_view(g, a, view_dx, view_dy);
        if (!a->type || a->away & (AWAY_Y | AWAY_LOW)) continue;
        if (a->hurt) {
            a->hurt--;
            a->blink = g->clock & 3;
            continue;
        }
        a->blink = 0;
        enemy_step(g, rom, a);
    }
}
