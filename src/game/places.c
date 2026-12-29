#include "places.h"

#include "enemies.h"
#include "goods.h"

enum { FIRST = 6 }; /* the original's number of the first actor */
enum { STARTS, WAITS, GOES };

/* ---- ways that show only for the crystal ---- */

static bool holds_crystal(const Game *g, uint8_t color) { return g->relic == RELIC_CRYSTAL && (g->relics & HAS_CRYSTAL) >= color; }

void places_enter(Game *g) {
    enum { LAKE_AREA = 5, LAKE = 1, CLIFF_AREA = 3, CLIFF = 3 };
    const int section = g->section & 0x7F;
    g->way_here = (g->kind == KIND_WOODS && g->area == LAKE_AREA && section == LAKE) || (g->kind == KIND_MARSH && g->area == CLIFF_AREA && section == CLIFF);
    if (g->way_here && g->view_y < SCREEN_HEIGHT) g->view_locked = true;
    g->kneel_left = 0;
    g->castle.on = g->kind == KIND_CASTLE && section;
    g->castle.shut = false;
    g->castle.at = 0;
}

/* He kneels for 256 steps. Then the view sinks to the way. */
static void show_way(Game *g) {
    g->way_shut = g->way_here && !g->view_y;
    if (!g->way_shut || !holds_crystal(g, BLUE_CRYSTAL) || g->simon.state != SIMON_KNEELS || --g->kneel_left) return;
    g->view_y = 1;
    g->way_shut = g->view_locked = false;
    game_sound(g, g->kind == KIND_WOODS ? SOUND_LAKE : SOUND_CLIFF);
}

static void call_whirlwind(Game *g) {
    enum { AREA = 1, SECTION = 1, NEAR_END = 0x50, X = 0xF0, Y = 0x80, FIGURE = 0x9C };
    const Simon *s = &g->simon;
    if (s->state == SIMON_CARRIED) return;
    if (g->area != AREA || (g->section & 0x7F) != SECTION || g->view_x || s->x >= NEAR_END || !holds_crystal(g, RED_CRYSTAL) || s->state != SIMON_KNEELS) {
        g->kneel_left = 0;
        return;
    }
    if (--g->kneel_left) return;
    g->simon.state = SIMON_CARRIED;
    g->actors[ACTORS - 1] = (Actor){ .type = ACTOR_WHIRLWIND, .state = STATE_NO_TOUCH, .x = X, .y = Y, .figure = FIGURE };
    game_sound(g, SOUND_STOP);
    game_sound(g, SOUND_WHIRLWIND);
}

void places_step(Game *g) {
    enum { FIRST_WITH_LAKES = 2, FIRST_WITHOUT = 6 };
    g->way_shut = false;
    if (g->kind == KIND_CASTLE) dracula_comes(g);
    else if (g->kind == KIND_LATER_WOODS) call_whirlwind(g);
    else if (g->kind == KIND_MARSH || (g->kind == KIND_WOODS && g->area >= FIRST_WITH_LAKES && g->area < FIRST_WITHOUT)) show_way(g);
}

/* The original means closer than 16 dots, but takes the distance with the wrong sign. */
static bool meets(uint8_t a, uint8_t b) {
    enum { NEAR = 0x10 };
    return (uint8_t)(a < b ? a - b : b - a) < NEAR;
}

/* Comes to him, and carries him away in circles. */
void whirlwind(Game *g, const Rom *rom, Actor *a) {
    enum { SPEED = 0xC0, UP = -0x40, CIRCLE_SPEED = 4, LEFTWARDS = 0x100, TURN = 0xC0, CIRCLE = 0x3F };
    Simon *s = &g->simon;
    a->right = g->clock & 2;
    if (a->step) {
        actor_fly(a, rom, a->count, CIRCLE_SPEED);
        a->speed_x -= LEFTWARDS;
        s->speed_x = a->speed_x;
        actor_move(a);
        s->x = a->x;
        s->y = a->y;
        const int turn = a->step + TURN;
        a->step = (uint8_t)turn;
        a->count = (uint8_t)((a->count + (turn >> 8)) & CIRCLE);
        return;
    }
    if (meets(s->x, a->x) && meets(s->y, a->y)) {
        s->figure = 0;
        s->motion.wait = MOTION_FROZEN;
        a->step = 1;
        game_sound(g, SOUND_CARRIES);
        return;
    }
    actor_go_to_simon(g, a, SPEED);
    a->right = g->clock & 2;
    a->speed_y = a->y >= s->y ? UP : SPEED;
    actor_move(a);
}

void places_take_whirlwind(Game *g) {
    enum { X = 0xEA };
    if (g->simon.state != SIMON_CARRIED) return;
    for (int i = 0; i < ACTORS; i++)
        if (g->actors[i].type == ACTOR_WHIRLWIND) {
            g->actors[i].away = 0;
            g->actors[i].x = X;
            return;
        }
}

/* ---- the hermit ---- */

/* He is hidden until there is garlic. */
void hermit(Game *g, const Rom *rom, Actor *a) {
    enum { HIDES, APPEARS, STANDS, MOTION = 0x0B, FOR = 0x20 };
    if (!a->state) {
        a->state = STATE_TALKS;
        a->away = AWAY_HIDDEN;
        actor_set_motion(a, rom, MOTION);
        return;
    }
    switch (a->step) {
    case HIDES:
        for (int i = 0; i < THROWN; i++)
            if (g->thrown[i].type == WEAPON_GARLIC) {
                a->step = APPEARS;
                a->away &= (uint8_t)~AWAY_HIDDEN;
                a->count = FOR;
                break;
            }
        break;
    case APPEARS:
        if (--a->count) a->blink = g->clock & 3;
        else {
            a->step = STANDS;
            a->blink = 0;
        }
        break;
    default: actor_face(g, a); break;
    }
}

/* ---- the ferry ---- */

/* He stands on it, 20 dots behind its middle. It turns where the lake ends. */
void ferryman(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0x7F, HIGHER = 6, AHEAD = 0x14, LOWER = 0x10, SPEED = 0x100, BOW = 0x10, STERN = 0x18, WATER = 0x14 };
    if (!a->state) {
        a->state = STATE_TALKS;
        a->figure = FIGURE;
        a->right = a->says;
        a->y -= HIGHER;
        return;
    }
    if (a->step == STARTS) {
        Actor *boat = actor_free(g);
        if (!boat) return;
        const int x = a->x + (a->right ? -AHEAD : AHEAD);
        boat->type = ACTOR_FERRY;
        boat->y = (uint8_t)(a->y + LOWER);
        boat->right = a->right;
        boat->x = (uint8_t)x;
        if (x < 0 || x > 0xFF) boat->away = AWAY_X;
        boat->count = (uint8_t)(a - g->actors + FIRST);
        a->step = WAITS;
        actor_go(a, SPEED);
    } else if (a->step == GOES) {
        if (actor_blocked(g, rom, a, a->right ? BOW : -BOW, WATER) || actor_blocked(g, rom, a, a->right ? -STERN : STERN, WATER)) a->speed_x = (int16_t)-a->speed_x;
        actor_move(a);
    }
}

void ferry(Game *g, Actor *a) {
    enum { FIGURE = 0x80 };
    if (a->wait) a->wait--;
    if (!a->state) {
        a->state = STATE_NO_TOUCH;
        a->figure = FIGURE;
        return;
    }
    if (a->step != WAITS) return;
    const Actor *man = &g->actors[a->count - FIRST];
    if (!man->type) {
        actor_remove(a);
        return;
    }
    a->speed_x = man->speed_x;
    actor_move(a);
}

void places_ferry_goes(Game *g) {
    for (int i = 0; i < ACTORS; i++) {
        Actor *a = &g->actors[i];
        if (a->type == ACTOR_FERRYMAN) a->step = GOES;
        if (a->type == ACTOR_FERRY) a->step = WAITS;
    }
    g->ferry_goes = true;
}

bool places_take_ferry(Game *g) {
    enum { FROM_LEFT = 0x10, FROM_RIGHT = 0xF0, MANSION_AREA = 6 };
    if (!actors_carry_him(g)) return false;
    for (int i = 0; i < ACTORS; i++) {
        Actor *a = &g->actors[i];
        if (a->type != ACTOR_FERRYMAN && a->type != ACTOR_FERRY) continue;
        const int page = !(a->away & AWAY_X) ? 0 : a->x < 0x80 ? 0x100 : -0x100;
        const int x = (g->section & 0x80 ? FROM_RIGHT : FROM_LEFT) - (g->simon.x - (a->x + page));
        a->x = (uint8_t)x;
        a->away = x >> 8 & AWAY_X;
    }
    if (!g->ferry_turns) return false;
    g->ferry_turns = false;
    g->area = MANSION_AREA;
    game_sound(g, SOUND_CARRIES);
    return true;
}
