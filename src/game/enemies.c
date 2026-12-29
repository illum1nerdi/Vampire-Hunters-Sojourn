#include "enemies.h"

enum { UNDER = 0x10 };
enum { ANGLE_RIGHT = 0, ANGLE_LEFT = 0x20 };

static void start(Actor *a, const Rom *rom, uint8_t state, uint8_t motion) {
    a->state = state;
    actor_set_motion(a, rom, motion);
}

static void animate(Actor *a, const Rom *rom) { motion_run(&a->motion, rom, &a->figure); }

static int far_from_simon(const Game *g, const Actor *a) { return a->x < g->simon.x ? g->simon.x - a->x : a->x - g->simon.x; }

/* Back and forth between walls and edges. */
static void patrol(const Game *g, const Rom *rom, Actor *a) {
    actor_turn_at_wall(g, rom, a);
    actor_turn_at_edge(g, rom, a);
    actor_move(a);
}

/* Onto the ground after a jump. */
static void land(const Game *g, Actor *a) {
    enum { LOWER = 3 };
    actor_snap(g, a);
    a->y += LOWER;
}

/* Comes from above, swoops down, up again and away over his head. */
static void raven(Game *g, const Rom *rom, Actor *a) {
    enum { WAITS, DIVES, RISES, FLIES, MOTION = 8, HIGH = 5, NEAR = 0x70, ACROSS = 0x40, DOWN = 0x300, SLOWER = 6, TOP = 0x10, AWAY = 0x300 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        a->y = HIGH;
    }
    switch (a->step) {
    case WAITS:
        if (far_from_simon(g, a) >= NEAR) return;
        a->step = DIVES;
        actor_go_to_simon(g, a, ACROSS);
        a->speed_y = DOWN;
        break;
    case DIVES:
        actor_move(a);
        animate(a, rom);
        a->speed_y -= SLOWER;
        if (a->speed_y >> 8 == -3) {
            a->step = RISES;
            actor_go_to_simon(g, a, ACROSS);
            a->speed_y = (int16_t)(-DOWN | (a->speed_y & 0xFF));
        } else if (a->speed_y >= 0 && a->y >= g->simon.y) a->speed_y &= 0xFF;
        break;
    case RISES:
        actor_move(a);
        animate(a, rom);
        a->speed_y += SLOWER;
        if (a->speed_y < 0) {
            if (a->y < TOP) a->speed_y &= 0xFF;
        } else if (g->simon.y < a->y) {
            a->step = FLIES;
            actor_go_to_simon(g, a, AWAY);
            a->speed_y = 0;
        }
        break;
    default:
        animate(a, rom);
        actor_move(a);
        break;
    }
}

/* Leaps out of the swamp when he is near. */
static void leech(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x1C, NEAR = 0x50, LEAP = -0x600, ACROSS = 0x40, GRAVITY = 0x40 };
    if (!a->state) {
        start(a, rom, STATE_NO_TOUCH, MOTION);
        return;
    }
    animate(a, rom);
    if (a->step) {
        a->speed_y += GRAVITY;
        actor_move(a);
    } else if (far_from_simon(g, a) < NEAR) {
        game_sound(g, SOUND_SPLASH);
        a->speed_y = LEAP;
        a->state = STATE_SHOT;
        a->step++;
        actor_go_to_simon(g, a, ACROSS);
    }
}

static void skeleton(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 5, SPEED = 0x80 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        actor_go_to_simon(g, a, SPEED);
        return;
    }
    animate(a, rom);
    patrol(g, rom, a);
}

/* Jumps out of the water, walks and spits, and jumps back. */
static void fishman(Game *g, const Rom *rom, Actor *a) {
    enum { WAITS, RISES, FALLS, WALKS, SINKS };
    enum { MOTION = 6, SPITS = 0x67, WAIT = 0x40, LEAP = -0x380, SLOWER = 0x10, GRAVITY = 0x20, SPEED = 0x80, WALK_FOR = 0xFF, SPIT_AFTER = 0x60, HOP = -0x100, WATER = 0xC8 };
    if (!a->state) {
        a->state = STATE_WALKS;
        return;
    }
    switch (a->step) {
    case WAITS:
        a->count++;
        if (a->count != WAIT) {
            a->state |= STATE_NO_TOUCH;
            break;
        }
        a->state &= (uint8_t)~STATE_NO_TOUCH;
        if (!a->away) actors_splash(g, rom, a->x, a->y);
        a->step = RISES;
        a->speed_y = LEAP;
        a->count = 0;
        actor_set_motion(a, rom, MOTION);
        break;
    case RISES:
        animate(a, rom);
        actor_move(a);
        a->speed_y += SLOWER;
        if (a->speed_y >= 0) a->step = FALLS;
        break;
    case FALLS:
        animate(a, rom);
        actor_move(a);
        a->speed_y += GRAVITY;
        if (!actor_blocked(g, rom, a, 0, UNDER)) break;
        actor_snap(g, a);
        a->step = WALKS;
        a->speed_y = 0;
        actor_go_to_simon(g, a, SPEED);
        break;
    case WALKS:
        animate(a, rom);
        if (++a->count == WALK_FOR) {
            a->step = SINKS;
            a->count = 0;
            actor_stop(a);
            a->speed_y = HOP;
            break;
        }
        if (a->shoot == SPIT_AFTER) {
            a->shoot = 0;
            if (!a->away) {
                actor_go_to_simon(g, a, SPEED);
                a->figure = SPITS;
                actor_shoot_at_simon(g, rom, a, ACTOR_FIREBALL);
                break;
            }
        }
        a->shoot++;
        patrol(g, rom, a);
        break;
    case SINKS:
        animate(a, rom);
        actor_move(a);
        a->speed_y += GRAVITY;
        if (a->y < WATER) break;
        if (!a->away) actors_splash(g, rom, a->x, a->y);
        actor_remove(a);
        break;
    }
}

/* Walks quickly and spits straight ahead. */
static void lizard(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x1A, SPEED = 0xF0, SPIT_AFTER = 0x40 };
    if (!a->state) {
        a->state = STATE_WALKS;
        actor_go_to_simon(g, a, SPEED);
        actor_set_motion(a, rom, MOTION);
        return;
    }
    animate(a, rom);
    if (a->shoot == SPIT_AFTER) {
        a->shoot = 0;
        if (!a->away) {
            actor_go_to_simon(g, a, SPEED);
            actor_shoot(g, rom, a, ACTOR_FIREBALL, a->right ? ANGLE_RIGHT : ANGLE_LEFT);
            return;
        }
    }
    a->shoot++;
    patrol(g, rom, a);
}

static void drop_of_water(Actor *a) {
    enum { FIGURE = 0x5C, GRAVITY = 0x18 };
    if (!a->state) {
        a->state = STATE_NO_TOUCH | STATE_SHOT;
        a->figure = FIGURE;
        return;
    }
    a->speed_y += GRAVITY;
    actor_move(a);
}

/* Runs, and leaps over gaps. */
static void wolf(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x1D, SPEED = 0x200, LEAP = -0x200, GRAVITY = 0x20, AHEAD = 0x10, LANDS_AHEAD = 0x14 };
    if (!a->state) {
        a->state = STATE_WALKS;
        actor_go_to_simon(g, a, SPEED);
        actor_set_motion(a, rom, MOTION);
        return;
    }
    const int side = a->right ? 1 : -1;
    if (a->step) a->speed_y += GRAVITY;
    if (actor_blocked(g, rom, a, side * AHEAD, 0)) actor_turn(a);
    if (a->step) {
        if (!actor_blocked(g, rom, a, a->right ? LANDS_AHEAD : -LANDS_AHEAD, UNDER)) {
            actor_move(a);
            return;
        }
        land(g, a);
        a->speed_y = 0;
        a->step = 0;
        return;
    }
    if (actor_over_edge(g, rom, a, a->right ? AHEAD : -AHEAD, UNDER)) {
        a->step = 1;
        a->speed_y = LEAP;
        return;
    }
    animate(a, rom);
    actor_move(a);
}

/* Runs at him and jumps when he is near. */
static void werewolf(Game *g, const Rom *rom, Actor *a) {
    enum { TURNS, RUNS, JUMPS, MOTION = 0x1E, RUN = 0x60, NEAR = 0x20, LEAP = -0x300, ACROSS = 0x80, GRAVITY = 0x20 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    animate(a, rom);
    switch (a->step) {
    case TURNS:
        a->step = RUNS;
        actor_go_to_simon(g, a, RUN);
        break;
    case RUNS:
        if (far_from_simon(g, a) >= NEAR) {
            actor_move(a);
            actor_turn_at_wall(g, rom, a);
            actor_turn_at_edge(g, rom, a);
            break;
        }
        a->step = JUMPS;
        a->speed_y = LEAP;
        actor_go_to_simon(g, a, ACROSS);
        break;
    case JUMPS:
        a->speed_y += GRAVITY;
        actor_move(a);
        actor_turn_at_wall(g, rom, a);
        if (!actor_blocked(g, rom, a, 0, UNDER)) break;
        a->step = TURNS;
        a->speed_y = 0;
        land(g, a);
        break;
    }
}

/* Rises from the swamp, spits once and sinks again. */
static void ghoul(Game *g, const Rom *rom, Actor *a) {
    enum { RISES, SPITS, SINKS, FIGURES = 0xA3E4, BANK = 1, COUNT = 4, STAYS = 0x30 };
    if (!a->state) {
        a->state = STATE_WALKS;
        return;
    }
    switch (a->step) {
    case RISES:
        a->state = STATE_NO_TOUCH;
        if (g->clock & 7) break;
        a->figure = rom_byte(rom, BANK, FIGURES + a->count);
        if (++a->count < COUNT) break;
        a->count--;
        a->step = SPITS;
        a->state = STATE_WALKS;
        break;
    case SPITS:
        actor_face(g, a);
        if (!a->away) actor_shoot(g, rom, a, ACTOR_FIREBALL, a->right ? ANGLE_RIGHT : ANGLE_LEFT);
        a->step = SINKS;
        break;
    case SINKS:
        if (a->count2 != STAYS) {
            a->count2++;
            break;
        }
        if (g->clock & 7) break;
        a->figure = rom_byte(rom, BANK, FIGURES + a->count);
        if (a->count--) break;
        a->step = a->count = a->count2 = 0;
        break;
    }
}

static void zombie(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x37, SPEED = 0xC0 };
    if (!a->state) {
        a->state = STATE_WALKS;
        actor_go_to_simon(g, a, SPEED);
        actor_set_motion(a, rom, MOTION);
    }
    animate(a, rom);
    actor_move(a);
    actor_turn_at_wall(g, rom, a);
    actor_turn_at_edge(g, rom, a);
}

/* ---- people ---- */

enum { STROLL = 0x80, TIRED = 0x50 };

static void stroll(const Game *g, const Rom *rom, Actor *a) {
    actor_turn_at_wall(g, rom, a);
    actor_turn_at_edge(g, rom, a);
    actor_move(a);
}

static void passer_by(Game *g, const Rom *rom, Actor *a) {
    if (!a->state) {
        a->state = STATE_TALKS;
        actor_go_to_simon(g, a, STROLL);
        actor_set_motion(a, rom, a->type == ACTOR_ELDER ? 0x0E : a->type == ACTOR_WOMAN ? 0x0A : 0x0F);
        return;
    }
    animate(a, rom);
    stroll(g, rom, a);
}

/* Turns to him now and then. */
static void follower(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x0D };
    if (!a->state) {
        start(a, rom, STATE_TALKS, MOTION);
        return;
    }
    animate(a, rom);
    if (a->step == TIRED) {
        a->step = 0;
        actor_go_to_simon(g, a, STROLL);
    }
    a->step++;
    stroll(g, rom, a);
}

/* Walks a while, stands and looks around. */
static void walker(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x0D, RESTS = 0x40 };
    if (!a->state) {
        a->state = STATE_TALKS;
        actor_go_to_simon(g, a, STROLL);
        actor_set_motion(a, rom, MOTION);
        return;
    }
    if (a->count) {
        if (++a->step == RESTS) a->step = a->count = 0;
        else if (!(g->clock & 15)) actor_turn(a);
        return;
    }
    if (++a->step == TIRED) {
        a->step = 0;
        a->count = 1;
    }
    animate(a, rom);
    stroll(g, rom, a);
}

static void sitter(const Game *g, Actor *a) {
    enum { FIGURE = 0x28 };
    if (!a->state) {
        a->state = STATE_TALKS;
        a->figure = FIGURE;
    } else actor_face(g, a);
}

/* Priests, merchants and those who give something. */
static void trader(Game *g, const Rom *rom, Actor *a) {
    enum { MOTIONS = 0x83F3, BANK = 1, ROBE = 0x0F, OTHER_CLOTHES = 0x0B };
    if (!a->state) {
        const uint8_t motion = rom_byte(rom, BANK, MOTIONS + (unsigned)(a->type - ACTOR_PRIEST));
        start(a, rom, STATE_TALKS, motion == ROBE && g->kind != KIND_TOWN ? OTHER_CLOTHES : motion);
        return;
    }
    animate(a, rom);
    if (a->step == TIRED) {
        a->step = 0;
        actor_go_to_simon(g, a, STROLL);
    }
    stroll(g, rom, a);
    a->step++;
}

/* ---- what enemies throw and leave ---- */

static void fireball(const Game *g, Actor *a) {
    enum { FIGURE = 0x29 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->figure = FIGURE;
        actor_face(g, a);
    } else actor_move(a);
}

/* Hearts, by what it was. More come at night. */
static void leave_hearts(const Game *g, const Rom *rom, Actor *a) {
    enum { BY_DAY = 0x82E9, BY_NIGHT = 0x830F, BANK = 1, HEARTS = 0x80, STAY = 0xF0 };
    a->state = STATE_ITEM;
    if (!(g->random & 1)) {
        actor_remove(a);
        return;
    }
    const uint8_t both = rom_byte(rom, BANK, (g->kind == KIND_MANSION || g->night ? BY_NIGHT : BY_DAY) + a->count / 2u);
    a->figure = HEARTS | (a->count & 1 ? both & 15 : both >> 4);
    a->step = STAY;
    a->right = false;
}

static void slain(const Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x20, BURNS = 0x18 };
    if (!a->state) {
        start(a, rom, STATE_NO_TOUCH, MOTION);
        return;
    }
    animate(a, rom);
    if (a->step++ != BURNS) return;
    actor_stop(a);
    a->type = ACTOR_LEFT;
    leave_hearts(g, rom, a);
}

static void left(const Game *g, const Rom *rom, Actor *a) {
    if (!a->state) leave_hearts(g, rom, a);
    else if (!a->step) actor_remove(a);
    else a->step--;
}

static void bog(Actor *a) {
    if (!a->state) a->state = STATE_NO_TOUCH | STATE_SHOT;
}

/* ---- in mansions ---- */

/* Goes at him and steps back, by chance. */
static void knight(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x13, GOES_FOR = 0x20, FORWARD = 0xE0, BACK = -0x40, BESIDE = 6, FLOOR = 0x13 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    animate(a, rom);
    actor_face(g, a);
    if (++a->step == GOES_FOR) {
        a->step = 0;
        actor_go(a, g->random & 1 ? BACK : FORWARD);
    }
    if (actor_blocked(g, rom, a, a->speed_x < 0 ? -BESIDE : BESIDE, 0)) a->speed_x = (int16_t)-a->speed_x;
    if (actor_over_edge(g, rom, a, a->speed_x < 0 ? -BESIDE : BESIDE, FLOOR)) a->speed_x = (int16_t)-a->speed_x;
    actor_move(a);
}

/* Flies up, falls and breaks. */
static void bone(Game *g, const Rom *rom, Actor *a) {
    enum { RISES, FALLS, BREAKS, MOTION = 0x14, BROKEN = 0x20, UP = -0x400, ACROSS = 0x80, GRAVITY = 0x20, LOWER = 4, HIGHER = 8, LASTS = 0x30 };
    if (!a->state) {
        start(a, rom, STATE_SHOT, MOTION);
        a->speed_y = UP;
        a->health = 1;
        return;
    }
    animate(a, rom);
    switch (a->step) {
    case RISES:
        a->speed_x = (int8_t)(g->simon.x - a->x) < 0 ? -ACROSS : ACROSS;
        a->step = FALLS;
        break;
    case FALLS:
        a->speed_y += GRAVITY;
        if (a->speed_y >= 0 && actor_blocked(g, rom, a, 0, LOWER)) {
            land(g, a);
            a->step = BREAKS;
        }
        actor_move(a);
        break;
    case BREAKS:
        if (!a->count) {
            a->motion = motion_of(BROKEN);
            a->y -= HIGHER;
        }
        if (++a->count == LASTS) actor_remove(a);
        break;
    }
}

/* Comes, throws bones, and leaps back when he is near. */
static void bone_thrower(Game *g, const Rom *rom, Actor *a) {
    enum { STARTS, WALKS, LEAPS, MOTION = 5, THROWS_AFTER = 0x40, SPEED = 0xC0, NEAR = 0x28, BACK = -0x100, UP = -0x200, GRAVITY = 0x10, BESIDE = 6 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    if (++a->shoot == THROWS_AFTER) {
        Actor *bone_of_it = actor_free(g);
        a->shoot = 0;
        if (!a->away && bone_of_it) {
            bone_of_it->type = ACTOR_BONE;
            bone_of_it->x = a->x;
            bone_of_it->y = a->y;
            /* The original goes on after the bone's place, so some may get two turns, or none. */
            g->acting = (uint8_t)(bone_of_it - g->actors);
            return;
        }
    }
    animate(a, rom);
    switch (a->step) {
    case STARTS:
        actor_go_to_simon(g, a, SPEED);
        a->speed_y = 0;
        a->step = WALKS;
        break;
    case WALKS:
        actor_move(a);
        if (far_from_simon(g, a) >= NEAR) {
            actor_turn_at_wall(g, rom, a);
            actor_turn_at_edge(g, rom, a);
            break;
        }
        actor_go_to_simon(g, a, BACK);
        a->speed_y = UP;
        a->step = LEAPS;
        break;
    case LEAPS:
        a->speed_y += GRAVITY;
        if (actor_blocked(g, rom, a, a->speed_x < 0 ? -BESIDE : BESIDE, 0)) a->speed_x = (int16_t)-a->speed_x;
        if (a->speed_y < 0 || !actor_blocked(g, rom, a, 0, UNDER)) {
            actor_move(a);
            break;
        }
        land(g, a);
        a->step = a->count = 0;
        actor_stop(a);
        break;
    }
}

/* Walks and jumps by chance, and spits two at once. */
static void gargoyle(Game *g, const Rom *rom, Actor *a) {
    enum { CHOOSES, JUMPS, WALKS, MOTION = 0x12, JUMPING = 0x31, SPITS_AFTER = 0x80, SPEED = 0xC0, UP = -0x300, DOWN = 0x100, GRAVITY = 0x20 };
    enum { WIDE = 0x0C, HEAD = -0x10, FLOOR = 0x13, WALK_FOR = 0x40 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    if (++a->shoot == SPITS_AFTER && !a->away) {
        a->shoot = 0;
        actor_shoot(g, rom, a, ACTOR_FIREBALL, a->right ? 0x02 : 0x1E);
        actor_shoot(g, rom, a, ACTOR_FIREBALL, a->right ? 0x3E : 0x22);
        return;
    }
    animate(a, rom);
    actor_move(a);
    if (a->step == CHOOSES) {
        if (g->random & 1) {
            a->count = WALK_FOR;
            a->step = WALKS;
        } else {
            a->speed_y = UP;
            a->step = JUMPS;
        }
        actor_go_to_simon(g, a, SPEED);
        return;
    }
    bool falls = false;
    if (a->step == JUMPS) {
        a->figure = JUMPING;
        a->speed_y += GRAVITY;
        falls = a->speed_y >= 0;
        if (!falls && (actor_blocked(g, rom, a, -WIDE, HEAD) || actor_blocked(g, rom, a, WIDE, HEAD))) a->speed_y = DOWN;
    }
    if (actor_blocked(g, rom, a, WIDE, 0)) actor_turn(a);
    if (actor_blocked(g, rom, a, -WIDE, 0)) actor_turn(a);
    if (a->step == JUMPS) {
        if (!falls || !(actor_blocked(g, rom, a, -WIDE, UNDER) || actor_blocked(g, rom, a, WIDE, UNDER))) return;
        land(g, a);
        a->step = a->count = a->count2 = 0;
        actor_stop(a);
        return;
    }
    if (actor_over_edge(g, rom, a, a->right ? WIDE : -WIDE, FLOOR)) actor_turn(a);
    if (a->count) a->count--;
    else a->step = CHOOSES;
}

/* On the floor or under the ceiling. It jumps up and down there, or over to the other one. */
static void spider(Game *g, const Rom *rom, Actor *a) {
    enum { CHOOSES, SITS, HOPS, HANGS_HOPS, DROPS, LEAPS };
    enum { SITTING = 0x3C, SITTING_LOW = 0x3D, LEAPING = 0x3E, HANGING = 0x88, DROPPING = 0x89, HOPPING = 0x8A, HANGS = 0x80 };
    enum { ACROSS = 0x140, HOP_FOR = 8, HOP_PULL = 0x10, BESIDE = 6, CEILING = -8, DROP = 4, LEAP = -3 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->figure = SITTING;
        return;
    }
    const bool hangs = a->figure & HANGS;
    bool floor = false, ceiling = false;
    switch (a->step) {
    case CHOOSES:
        a->step = SITS;
        a->count2 = (uint8_t)((g->random & 31) + 3);
        break;
    case SITS:
        if (a->count != a->count2) {
            if (++a->count & 3) break;
            if (a->figure == HANGING || a->figure == SITTING_LOW) a->figure--;
            else a->figure++;
            break;
        }
        a->count = a->count2 = 0;
        if (g->random & 0x80) {
            a->step = hangs ? DROPS : LEAPS;
            a->figure = hangs ? DROPPING : LEAPING;
            a->speed_y = (int16_t)((hangs ? DROP : LEAP) * 256 + (a->speed_y & 0xFF));
            a->shoot = (uint8_t)((g->random & 31) + 0x30);
            actor_go_to_simon(g, a, ACROSS);
            break;
        }
        a->step = hangs ? HOPS : HANGS_HOPS;
        a->figure = HOPPING;
        /* fall through */
    case HOPS: case HANGS_HOPS:
        actor_move(a);
        a->count++;
        a->speed_y += a->step == HOPS ? HOP_PULL : -HOP_PULL;
        if (a->count < HOP_FOR) break;
        if (a->step == HOPS) floor = true;
        else ceiling = true;
        break;
    case LEAPS:
        actor_move(a);
        a->speed_y += a->shoot;
        actor_turn_at_wall(g, rom, a);
        floor = a->speed_y >= 0;
        break;
    case DROPS:
        actor_move(a);
        a->speed_y -= a->shoot;
        actor_turn_at_wall(g, rom, a);
        ceiling = a->speed_y < 0;
        break;
    }
    if (floor && actor_blocked(g, rom, a, a->right ? BESIDE : -BESIDE, 0)) a->figure = SITTING;
    else if (ceiling && actor_blocked(g, rom, a, a->step == DROPS && !a->right ? -BESIDE : BESIDE, CEILING)) a->figure = HANGING;
    else return;
    game_sound(g, SOUND_SPIDER);
    actor_snap(g, a);
    a->step = a->count = a->count2 = 0;
    actor_stop(a);
}

/* A book, or something else to find, in a wall. The eye shows it, and so does what breaks the wall. */
/* It blinks where it is until the stake breaks it, and then it is the part of Dracula. */
static void orb(const Game *g, Actor *a) {
    enum { ORB = 0x3B, PART = 0xA1, BROKEN = 1 };
    if (!a->state) {
        a->state = STATE_NO_TOUCH | STATE_ITEM;
        a->figure = ORB;
        return;
    }
    if (a->step == BROKEN) {
        a->state = STATE_ITEM;
        a->figure = PART;
    }
    if (a->step <= BROKEN) a->blink = g->clock & 3;
}

static void find(Game *g, const Rom *rom, Actor *a) {
    enum { OPEN = 1, BOOK = 0x3B, OTHER = 0x20 };
    if (!a->state) {
        start(a, rom, STATE_ITEM, a->type == ACTOR_BOOK ? BOOK : OTHER);
        a->away = AWAY_SECRET;
        return;
    }
    if (!a->step) a->away = (uint8_t)(g->relic == RELIC_EYE ? a->away & ~AWAY_SECRET : a->away | AWAY_SECRET);
    animate(a, rom);
}

/* ---- blocks that move ---- */

/* How far each goes and how is in what the list has for its health. */
static void block(Game *g, const Rom *rom, Actor *a) {
    enum { DOWN, DOWN_TOO, LEFT, RIGHT, HIDDEN_DOWN, FAST_LEFT, FAST_RIGHT };
    enum { SLOW = 0x80, FAST = 0x100, BESIDE = 0x0D };
    const int way = a->health & 15;
    if (a->wait) a->wait--;
    if (!a->state) {
        a->state = STATE_NO_TOUCH;
        a->figure = a->type == ACTOR_LEDGE ? 0x43 : a->type == ACTOR_THIN_BLOCK ? 0x1B : 0x51;
        if (way == RIGHT || way == LEFT) a->speed_x = way == RIGHT ? SLOW : -SLOW;
        else if (way == FAST_RIGHT || way == FAST_LEFT) a->speed_x = way == FAST_RIGHT ? FAST : -FAST;
        else a->speed_y = SLOW;
        return;
    }
    /* Some show only by the crystal. */
    if (way >= LEFT && way <= HIDDEN_DOWN) a->away = (uint8_t)(g->relic == RELIC_CRYSTAL ? a->away & ~AWAY_HIDDEN : a->away | AWAY_HIDDEN);
    if (way == RIGHT || way == LEFT) {
        if (actor_blocked(g, rom, a, a->speed_x < 0 ? -BESIDE : BESIDE, 0)) a->speed_x = (int16_t)-a->speed_x;
    } else if (a->count) a->count--;
    else {
        a->count = a->health & 0xF0;
        if (way < FAST_LEFT) {
            a->speed_y = (int16_t)-a->speed_y;
            return;
        }
        a->speed_x = (int16_t)-a->speed_x;
        a->count--;
    }
    actor_move(a);
}

bool enemy_known(uint8_t type) {
    enum { PERSON = 0x80 };
    switch (type) {
    case PERSON | ACTOR_SIGN: case PERSON | ACTOR_FOLLOWER: case PERSON | ACTOR_WOMAN: case PERSON | ACTOR_WALKER: case PERSON | ACTOR_YOUTH:
    case PERSON | ACTOR_SITTER: case PERSON | ACTOR_PRIEST: case PERSON | ACTOR_MERCHANT: case PERSON | ACTOR_GIVER: case PERSON | ACTOR_ELDER:
    case ACTOR_RAVEN: case ACTOR_LEECH: case ACTOR_SKELETON: case ACTOR_FISHMAN: case ACTOR_LIZARD: case ACTOR_WOLF:
    case ACTOR_WEREWOLF: case ACTOR_GHOUL: case ACTOR_ZOMBIE: case ACTOR_BOG:
    case ACTOR_BLOCK: case ACTOR_LEDGE: case ACTOR_THIN_BLOCK:
    case ACTOR_KNIGHT: case ACTOR_BONE_THROWER: case ACTOR_GARGOYLE: case ACTOR_SPIDER: case ACTOR_ORB: case ACTOR_FIND: case ACTOR_BOOK: return true;
    default: return false;
    }
}

void enemy_step(Game *g, const Rom *rom, Actor *a) {
    switch (a->type) {
    case ACTOR_RAVEN: raven(g, rom, a); break;
    case ACTOR_LEECH: leech(g, rom, a); break;
    case ACTOR_SKELETON: skeleton(g, rom, a); break;
    case ACTOR_FISHMAN: fishman(g, rom, a); break;
    case ACTOR_LIZARD: lizard(g, rom, a); break;
    case ACTOR_DROP: drop_of_water(a); break;
    case ACTOR_WOLF: wolf(g, rom, a); break;
    case ACTOR_WEREWOLF: werewolf(g, rom, a); break;
    case ACTOR_GHOUL: ghoul(g, rom, a); break;
    case ACTOR_ZOMBIE: zombie(g, rom, a); break;
    case ACTOR_SIGN: a->state = STATE_TALKS; break;
    case ACTOR_FOLLOWER: follower(g, rom, a); break;
    case ACTOR_WALKER: walker(g, rom, a); break;
    case ACTOR_WOMAN: case ACTOR_YOUTH: case ACTOR_ELDER: passer_by(g, rom, a); break;
    case ACTOR_SITTER: sitter(g, a); break;
    case ACTOR_PRIEST: case ACTOR_MERCHANT: case ACTOR_GIVER: trader(g, rom, a); break;
    case ACTOR_FIREBALL: fireball(g, a); break;
    case ACTOR_SLAIN: slain(g, rom, a); break;
    case ACTOR_LEFT: left(g, rom, a); break;
    case ACTOR_BOG: bog(a); break;
    case ACTOR_BLOCK: case ACTOR_LEDGE: case ACTOR_THIN_BLOCK: block(g, rom, a); break;
    case ACTOR_KNIGHT: knight(g, rom, a); break;
    case ACTOR_BONE: bone(g, rom, a); break;
    case ACTOR_BONE_THROWER: bone_thrower(g, rom, a); break;
    case ACTOR_GARGOYLE: gargoyle(g, rom, a); break;
    case ACTOR_SPIDER: spider(g, rom, a); break;
    case ACTOR_ORB: orb(g, a); break;
    case ACTOR_FIND: case ACTOR_BOOK: find(g, rom, a); break;
    }
}
