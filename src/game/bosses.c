/* The two masters of mansions, and what they throw and leave. */
#include "enemies.h"

enum { CIRCLE = 0x3F };

/* Comes from below. Then it stands and drops scythes, or flies in circles. */
void boss_death(Game *g, const Rom *rom, Actor *a) {
    enum { STARTS, RISES, CHOOSES, THROWS, CIRCLES };
    enum { FIGURE = 0xCA, X = 0x80, Y = 0xA0, MIDDLE = 0x64, RISE_FOR = 0x78, UP = -0x80, THROW_FOR = 0xC0, FIRST_AFTER = 0x20, EACH = 0x20, ASIDE = 4, SPEED = 3, ROUNDS = 2 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->figure = FIGURE;
        a->x = X;
        a->y = Y;
        return;
    }
    switch (a->step) {
    case STARTS:
        a->count = RISE_FOR;
        a->step = RISES;
        a->speed_y = UP;
        break;
    case RISES:
        if (a->count) {
            a->count--;
            actor_move(a);
            break;
        }
        a->count = a->count2 = 0;
        a->step = CHOOSES;
        actor_stop(a);
        break;
    case CHOOSES:
        if (g->random & 1) a->step = THROWS;
        else {
            a->step = CIRCLES;
            a->count = a->count2 = 0;
        }
        break;
    case THROWS:
        if (++a->count == THROW_FOR) {
            a->step = CHOOSES;
            a->count = a->shoot = 0;
        } else if (a->shoot != FIRST_AFTER) a->shoot++;
        else {
            if (a->count2 == EACH) {
                a->count2 = a->shoot = 0;
                Actor *scythe = actor_free(g);
                if (scythe) {
                    scythe->type = ACTOR_SCYTHE;
                    scythe->x = (uint8_t)(a->x + ASIDE);
                    scythe->y = a->y;
                    /* As with the bone's thrower, the turn goes on after the new one. */
                    g->acting = (uint8_t)(scythe - g->actors);
                    break;
                }
            }
            a->count2++;
            a->blink = g->clock & 3;
        }
        break;
    case CIRCLES:
        actor_fly(a, rom, a->count, SPEED);
        if (!(g->clock & 1)) {
            if (++a->count == CIRCLE + 1) {
                a->count = 0;
                a->count2++;
            }
            if (a->count2 == ROUNDS) {
                a->x = X;
                a->y = MIDDLE;
                a->count = a->count2 = 0;
                a->step = CHOOSES;
                actor_stop(a);
                break;
            }
        }
        actor_move(a);
        break;
    }
}

/* Falls, and bursts into five fireballs on the floor. */
void boss_scythe(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0xDF, DOWN = 0x200, FLOOR = 0x0A, ANGLES = 0x9E16, BANK = 1, COUNT = 5 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->figure = FIGURE;
        return;
    }
    a->speed_y = (int16_t)(DOWN | (a->speed_y & 0xFF));
    if (!actor_blocked(g, rom, a, 0, FLOOR)) {
        actor_move(a);
        return;
    }
    game_sound(g, SOUND_SCYTHE);
    for (unsigned i = COUNT; i-- > 0;) actor_shoot(g, rom, a, ACTOR_FIREBALL, rom_byte(rom, BANK, ANGLES + i));
    actor_remove(a);
}

/* A mask that flies about, off the walls, and weeps blood at him. */
void boss_carmilla(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0x44, WEEPING = 0x45, WEEPS_AFTER = 0x30, EACH = 0x40, SPEED = 0x40, FLY_FOR = 0x30, ANY_SPEED = 2, CORNERS = 4 };
    static const int8_t beside[CORNERS] = { -16, -16, 16, 16 }, wide[CORNERS] = { -20, -20, 20, 20 }, lower[CORNERS] = { 16, -16, 16, -16 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->figure = FIGURE;
        return;
    }
    if (++a->shoot == EACH) {
        a->shoot = 0;
        if (!a->away) {
            a->figure = FIGURE;
            return;
        }
    } else if (a->shoot == WEEPS_AFTER) {
        actor_face(g, a);
        a->figure = WEEPING;
        actor_shoot_at_simon(g, rom, a, ACTOR_TEAR);
        game_sound(g, SOUND_TEAR);
        return;
    }
    if (!(g->clock & 15)) {
        a->speed_y = a->y >= g->simon.y ? -SPEED : SPEED;
        actor_go_to_simon(g, a, SPEED);
    } else if (++a->step == FLY_FOR) {
        a->step = 0;
        actor_fly(a, rom, g->random & CIRCLE, ANY_SPEED);
    }
    actor_move(a);
    for (int i = CORNERS - 1; i >= 0; i--)
        if (actor_blocked(g, rom, a, beside[i], lower[i])) a->speed_y = (int16_t)-a->speed_y;
    for (int i = CORNERS - 1; i >= 0; i--)
        if (actor_blocked(g, rom, a, wide[i], lower[i])) a->speed_x = (int16_t)-a->speed_x;
}

void boss_tear(Actor *a, const Rom *rom) {
    enum { MOTION = 0x3C, HEALTH = 5 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->health = HEALTH;
        actor_set_motion(a, rom, MOTION);
        return;
    }
    motion_run(&a->motion, rom, &a->figure);
    actor_move(a);
}

/* Its health is the text about it. */
void boss_prize(Game *g, const Rom *rom, Actor *a) {
    enum { CROSS_AREA = 6, CROSS = 0xDE, KNIFE = 0xAD, CROSS_TEXT = 0x26, KNIFE_TEXT = 0x77, MIDDLE = 0x80, DOWN = 0x100, FLOOR = 0x10 };
    if (!a->state) {
        const bool cross = g->area == CROSS_AREA;
        a->state = STATE_ITEM;
        a->figure = cross ? CROSS : KNIFE;
        a->health = cross ? CROSS_TEXT : KNIFE_TEXT;
        a->speed_y = DOWN;
        a->x = a->y = MIDDLE;
        return;
    }
    a->blink = g->clock & 3;
    if (a->step) return;
    if (actor_blocked(g, rom, a, 0, FLOOR)) a->step = 1;
    actor_move(a);
}
