/* The two masters of mansions, what they throw and leave, and Dracula. */
#include "enemies.h"

enum { CIRCLE = 0x3F };

/* Carmilla's mask comes from below. Then it stands and weeps blood, or flies in circles. */
void boss_carmilla(Game *g, const Rom *rom, Actor *a) {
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
            actor_move(g, a);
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
                Actor *tear = actor_free(g);
                if (tear) {
                    tear->type = ACTOR_TEAR;
                    tear->x = (uint8_t)(a->x + ASIDE);
                    tear->y = a->y;
                    /* As with the bone's thrower, the turn goes on after the new one. */
                    g->acting = (uint8_t)(tear - g->actors);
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
        actor_move(g, a);
        break;
    }
}

/* A tear falls, and bursts into five fireballs on the floor. */
void boss_tear(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0xDF, DOWN = 0x200, FLOOR = 0x0A, ANGLES = 0x9E16, BANK = 1, COUNT = 5 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->figure = FIGURE;
        return;
    }
    a->speed_y = (int16_t)(DOWN | (a->speed_y & 0xFF));
    if (!actor_blocked(g, a, 0, FLOOR)) {
        actor_move(g, a);
        return;
    }
    game_sound(g, SOUND_TEAR);
    for (unsigned i = COUNT; i-- > 0;) actor_shoot(g, rom, a, ACTOR_FIREBALL, rom_byte(rom, BANK, ANGLES + i));
    actor_remove(a);
}

/* Death flies about, off the walls, and throws scythes at him. */
void boss_death(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0x44, THROWING = 0x45, THROWS_AFTER = 0x30, EACH = 0x40, SPEED = 0x40, FLY_FOR = 0x30, ANY_SPEED = 2, CORNERS = 4 };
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
    } else if (a->shoot == THROWS_AFTER) {
        actor_face(g, a);
        a->figure = THROWING;
        actor_shoot_at_simon(g, rom, a, ACTOR_SCYTHE);
        game_sound(g, SOUND_SCYTHE);
        return;
    }
    if (!(g->clock & 15)) {
        a->speed_y = a->y >= g->simon.y ? -SPEED : SPEED;
        actor_go_to_simon(g, a, SPEED);
    } else if (++a->step == FLY_FOR) {
        a->step = 0;
        actor_fly(a, rom, g->random & CIRCLE, ANY_SPEED);
    }
    actor_move(g, a);
    for (int i = CORNERS - 1; i >= 0; i--)
        if (actor_blocked(g, a, beside[i], lower[i])) a->speed_y = (int16_t)-a->speed_y;
    for (int i = CORNERS - 1; i >= 0; i--)
        if (actor_blocked(g, a, wide[i], lower[i])) a->speed_x = (int16_t)-a->speed_x;
}

void boss_scythe(const Game *g, Actor *a, const Rom *rom) {
    enum { MOTION = 0x3C, HEALTH = 5 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->health = HEALTH;
        actor_set_motion(a, rom, MOTION);
        return;
    }
    motion_run(&a->motion, rom, &a->figure);
    actor_move(g, a);
}

/* Its health is the text about it. */
void boss_prize(Game *g, Actor *a) {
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
    if (actor_blocked(g, a, 0, FLOOR)) a->step = 1;
    actor_move(g, a);
}

/* ---- Dracula ---- */

enum { FIRST_EMBER = 1, LAST_EMBER = 5, PYRE = 1, MIDDLE_X = 0x80 };

static void next_figure(Actor *a, uint8_t first, uint8_t end) {
    if (++a->figure >= end) a->figure = first;
}

/* One after the other they rise to the middle. When the last is there, they wait, and sink into one. */
void boss_ember(Game *g, Actor *a) {
    enum { FIGURE = 0xE8, WAIT = 0x80, FLOOR = 0x9D };
    Actor *last = &g->actors[LAST_EMBER];
    if (a->count) {
        a->count--;
        return;
    }
    a->figure = FIGURE;
    if (a->x != MIDDLE_X) {
        if (g->clock & 1) return;
        a->y--;
        if (g->clock & 3) return;
        a->x++;
        if (a == last) a->count3 = WAIT;
        return;
    }
    if (last->x != MIDDLE_X) return;
    if (!(g->clock & 3)) a->blink = (a->blink + 1) & 3;
    if (last->count3) {
        if (a == last) a->count3--;
        return;
    }
    if (a->y < FLOOR) {
        a->y++;
        return;
    }
    a->type = a->figure = a->state = 0;
}

void boss_pyre(const Game *g, Actor *a) {
    enum { FIRST_FIGURE = 0xD3, END_FIGURE = 0xD7 };
    if (!(g->clock & 7)) next_figure(a, FIRST_FIGURE, END_FIGURE);
}

/* What happens before the fight, while the buttons do nothing: he goes in, and Dracula comes. */
void dracula_comes(Game *g) {
    enum { STARTS, HE_COMES, EMBERS, THEY_RISE, PYRE_NEXT, BURNS, DONE };
    enum { WAIT = 0x80, JUMP_AT = 0x30, STOP_AT = 0x60, EMBER_X = 0x60, EMBER_Y = 0xAD, LONGEST = 0xF0, SOONER = 0x30, THEN = 0x40, SOON = 0x20 };
    enum { PYRE_FIGURE = 0xD3, PYRE_Y = 0x94, SOUND_PYRE = 0x32, STATE_THERE = 0x82 };
    uint8_t buttons = 0;
    if (!g->castle.on) return;
    switch (g->castle.at) {
    case STARTS:
        g->garlic = 0;
        g->castle.wait = WAIT;
        g->castle.at = HE_COMES;
        break;
    case HE_COMES:
        if (g->castle.wait && --g->castle.wait) break;
        game_shut_door(g);
        if (g->simon.x == JUMP_AT) buttons = BUTTON_RIGHT | BUTTON_JUMP;
        else if (g->simon.x < STOP_AT) buttons = BUTTON_RIGHT;
        else g->castle.at = EMBERS;
        break;
    case EMBERS:
        for (int i = FIRST_EMBER; i <= LAST_EMBER; i++) {
            Actor *a = &g->actors[i];
            a->type = ACTOR_EMBER;
            a->state = STATE_THERE;
            a->x = EMBER_X;
            a->y = EMBER_Y;
            a->figure = 0;
            a->right = false;
            a->count = (uint8_t)(LONGEST - SOONER * (LAST_EMBER - i));
        }
        g->castle.wait = THEN;
        g->castle.at = THEY_RISE;
        break;
    case THEY_RISE:
        if (g->castle.wait) g->castle.wait--;
        else if (!g->actors[LAST_EMBER].type) {
            g->castle.wait = SOON;
            g->castle.at = PYRE_NEXT;
        }
        break;
    case PYRE_NEXT:
        if (--g->castle.wait) break;
        g->actors[PYRE].type = ACTOR_PYRE;
        g->actors[PYRE].figure = PYRE_FIGURE;
        g->actors[PYRE].state = STATE_THERE;
        g->actors[PYRE].x = MIDDLE_X;
        g->actors[PYRE].y = PYRE_Y;
        g->actors[PYRE].right = false;
        g->castle.wait = WAIT;
        game_sound(g, SOUND_STOP);
        game_sound(g, SOUND_PYRE);
        g->castle.at = BURNS;
        break;
    case BURNS:
        if (--g->castle.wait) break;
        g->castle.at = DONE;
        g->castle.on = false;
        g->actors[PYRE].type = g->actors[PYRE].figure = g->actors[PYRE].state = 0;
        g->actors[0].state = 0;
        g->actors[0].type = ACTOR_DRACULA;
        g->actors[0].x = g->actors[0].y = MIDDLE_X;
        break;
    }
    g->held = g->pressed = buttons;
}

/* He appears, and then jumps from place to place, and shoots now and then. */
void boss_dracula(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0x33, APPEARS_FOR = 0xC0, MUSIC_AT = 0xA0, HEALTH = 0xF0, JUMPS = 0x33, JUMPS_NEXT = 0x3D, STANDS_FOR = 0x28 };
    enum { PLACES = 0xB6D9, PLACES_LAST = 0x1F, BANK = 1 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->blink = a->figure = 0;
        a->count = 0;
        a->count2 = a->count3 = JUMPS;
        a->count4 = APPEARS_FOR;
        a->health = HEALTH;
        return;
    }
    if (a->count4) {
        if (g->clock & 1) return;
        a->count4--;
        if (a->count4 > MUSIC_AT) return;
        if (a->count4 == MUSIC_AT) game_sound(g, MUSIC_DRACULA);
        if (a->count4 < 0x20) a->figure = FIGURE;
        else if (!(a->count4 & (a->count4 >= 0x80 ? 0 : a->count4 >= 0x60 ? 1 : a->count4 >= 0x40 ? 3 : 7))) a->figure = a->figure ? 0 : FIGURE;
        return;
    }
    if (a->count2) {
        if (--a->count2 & 15) return;
    } else if (!(g->clock & 0xFF)) {
        a->count2 = STANDS_FOR;
        a->figure++;
    } else {
        a->figure = FIGURE;
        if (g->clock & 1) return;
        a->count = (a->count + 1) & PLACES_LAST;
        a->x = rom_byte(rom, BANK, PLACES + a->count * 2u);
        a->y = rom_byte(rom, BANK, PLACES + a->count * 2u + 1);
        if (--a->count3) return;
        a->count3 = JUMPS_NEXT;
    }
    actor_shoot_at_simon(g, rom, a, ACTOR_DRACULA_SHOT);
}

void boss_shot(const Game *g, Actor *a) {
    enum { FIRST_FIGURE = 0x7A, END_FIGURE = 0x7E, TOP = 0x11, BOTTOM = 0xE0 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->health = 1;
        a->figure = FIRST_FIGURE;
        actor_face(g, a);
        return;
    }
    if (!(g->clock & 3)) next_figure(a, FIRST_FIGURE, END_FIGURE);
    actor_move(g, a);
    if (a->y < TOP || a->y >= BOTTOM) actor_remove(a);
}

void boss_burns(Game *g, Actor *a) {
    enum { FIRST_FIGURE = 0xE9, END_FIGURE = 0xED, BURNS_FOR = 0x80 };
    if (!a->state) {
        a->figure = FIRST_FIGURE;
        a->count = BURNS_FOR;
        a->state = STATE_WALKS;
        return;
    }
    if (!--a->count) {
        a->type = a->figure = 0;
        front_won(g);
        return;
    }
    if (!(g->clock & 3)) next_figure(a, FIRST_FIGURE, END_FIGURE);
}
