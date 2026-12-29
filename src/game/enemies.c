#include "enemies.h"

enum { UNDER = 0x10 };
enum { ANGLE_RIGHT = 0, ANGLE_LEFT = 0x20 };

static void start(Actor *a, const Rom *rom, uint8_t state, uint8_t motion) {
    a->state = state;
    actor_set_motion(a, rom, motion);
}

static void animate(Actor *a, const Rom *rom) { motion_run(&a->motion, rom, &a->figure); }

/* The original looks at the byte only. In a wide picture one can be so far aside that it would seem near. */
static int far_from_simon(const Game *g, const Actor *a) {
    const int x = change_on(g, CHANGE_WIDE) ? actor_x(a) : a->x;
    return x < g->simon.x ? g->simon.x - x : x - g->simon.x;
}

/* Back and forth between walls and edges. */
static void patrol(const Game *g, Actor *a) {
    actor_turn_at_wall(g, a);
    actor_turn_at_edge(g, a);
    actor_move(g, a);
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
        actor_move(g, a);
        animate(a, rom);
        a->speed_y -= SLOWER;
        if (a->speed_y >> 8 == -3) {
            a->step = RISES;
            actor_go_to_simon(g, a, ACROSS);
            a->speed_y = (int16_t)(-DOWN | (a->speed_y & 0xFF));
        } else if (a->speed_y >= 0 && a->y >= g->simon.y) a->speed_y &= 0xFF;
        break;
    case RISES:
        actor_move(g, a);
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
        actor_move(g, a);
        break;
    }
}

/* Leaps out of the swamp, or from below, when he is near. */
static void leech(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x1C, JUMPER_MOTION = 0x38, NEAR = 0x50, LEAP = -0x600, ACROSS = 0x40, GRAVITY = 0x40 };
    const bool jumper = a->type == ACTOR_JUMPER;
    if (!a->state) {
        start(a, rom, STATE_NO_TOUCH, jumper ? JUMPER_MOTION : MOTION);
        if (!jumper) return;
    }
    animate(a, rom);
    if (a->step) {
        a->speed_y += jumper ? GRAVITY / 2 : GRAVITY;
        actor_move(g, a);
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
    patrol(g, a);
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
        actor_move(g, a);
        a->speed_y += SLOWER;
        if (a->speed_y >= 0) a->step = FALLS;
        break;
    case FALLS:
        animate(a, rom);
        actor_move(g, a);
        a->speed_y += GRAVITY;
        if (!actor_blocked(g, a, 0, UNDER)) break;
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
        patrol(g, a);
        break;
    case SINKS:
        animate(a, rom);
        actor_move(g, a);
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
    patrol(g, a);
}

static void drop_of_water(const Game *g, Actor *a) {
    enum { FIGURE = 0x5C, GRAVITY = 0x18 };
    if (!a->state) {
        a->state = STATE_NO_TOUCH | STATE_SHOT;
        a->figure = FIGURE;
        return;
    }
    a->speed_y += GRAVITY;
    actor_move(g, a);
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
    if (actor_blocked(g, a, side * AHEAD, 0)) actor_turn(a);
    if (a->step) {
        if (!actor_blocked(g, a, a->right ? LANDS_AHEAD : -LANDS_AHEAD, UNDER)) {
            actor_move(g, a);
            return;
        }
        land(g, a);
        a->speed_y = 0;
        a->step = 0;
        return;
    }
    if (actor_over_edge(g, a, a->right ? AHEAD : -AHEAD, UNDER)) {
        a->step = 1;
        a->speed_y = LEAP;
        return;
    }
    animate(a, rom);
    actor_move(g, a);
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
            actor_move(g, a);
            actor_turn_at_wall(g, a);
            actor_turn_at_edge(g, a);
            break;
        }
        a->step = JUMPS;
        a->speed_y = LEAP;
        actor_go_to_simon(g, a, ACROSS);
        break;
    case JUMPS:
        a->speed_y += GRAVITY;
        actor_move(g, a);
        actor_turn_at_wall(g, a);
        if (!actor_blocked(g, a, 0, UNDER)) break;
        a->step = TURNS;
        a->speed_y = 0;
        land(g, a);
        break;
    }
}

/* Rises from the swamp or the floor, spits once and sinks again. */
static void ghoul(Game *g, const Rom *rom, Actor *a) {
    const unsigned FIGURES = a->type == ACTOR_SPITTER ? 0xAF12 : 0xA3E4;
    enum { RISES, SPITS, SINKS, BANK = 1, COUNT = 4, STAYS = 0x30 };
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
    actor_move(g, a);
    actor_turn_at_wall(g, a);
    actor_turn_at_edge(g, a);
}

/* ---- people ---- */

enum { STROLL = 0x80, TIRED = 0x50 };

static void stroll(const Game *g, Actor *a) {
    actor_turn_at_wall(g, a);
    actor_turn_at_edge(g, a);
    actor_move(g, a);
}

static void passer_by(Game *g, const Rom *rom, Actor *a) {
    if (!a->state) {
        a->state = STATE_TALKS;
        actor_go_to_simon(g, a, STROLL);
        actor_set_motion(a, rom, a->type == ACTOR_ELDER ? 0x0E : a->type == ACTOR_WOMAN ? 0x0A : 0x0F);
        return;
    }
    animate(a, rom);
    stroll(g, a);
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
    stroll(g, a);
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
    stroll(g, a);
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
    stroll(g, a);
    a->step++;
}

/* ---- what enemies throw and leave ---- */

static void fireball(const Game *g, Actor *a) {
    enum { FIGURE = 0x29, BUBBLE = 0x48 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->figure = a->type == ACTOR_BUBBLE ? BUBBLE : FIGURE;
        if (a->type == ACTOR_BUBBLE) a->health = 1;
        actor_face(g, a);
    } else actor_move(g, a);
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
    if (actor_blocked(g, a, a->speed_x < 0 ? -BESIDE : BESIDE, 0)) a->speed_x = (int16_t)-a->speed_x;
    if (actor_over_edge(g, a, a->speed_x < 0 ? -BESIDE : BESIDE, FLOOR)) a->speed_x = (int16_t)-a->speed_x;
    actor_move(g, a);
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
        if (a->speed_y >= 0 && actor_blocked(g, a, 0, LOWER)) {
            land(g, a);
            a->step = BREAKS;
        }
        actor_move(g, a);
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
        actor_move(g, a);
        if (far_from_simon(g, a) >= NEAR) {
            actor_turn_at_wall(g, a);
            actor_turn_at_edge(g, a);
            break;
        }
        actor_go_to_simon(g, a, BACK);
        a->speed_y = UP;
        a->step = LEAPS;
        break;
    case LEAPS:
        a->speed_y += GRAVITY;
        if (actor_blocked(g, a, a->speed_x < 0 ? -BESIDE : BESIDE, 0)) a->speed_x = (int16_t)-a->speed_x;
        if (a->speed_y < 0 || !actor_blocked(g, a, 0, UNDER)) {
            actor_move(g, a);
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
    actor_move(g, a);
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
        if (!falls && (actor_blocked(g, a, -WIDE, HEAD) || actor_blocked(g, a, WIDE, HEAD))) a->speed_y = DOWN;
    }
    if (actor_blocked(g, a, WIDE, 0)) actor_turn(a);
    if (actor_blocked(g, a, -WIDE, 0)) actor_turn(a);
    if (a->step == JUMPS) {
        if (!falls || !(actor_blocked(g, a, -WIDE, UNDER) || actor_blocked(g, a, WIDE, UNDER))) return;
        land(g, a);
        a->step = a->count = a->count2 = 0;
        actor_stop(a);
        return;
    }
    if (actor_over_edge(g, a, a->right ? WIDE : -WIDE, FLOOR)) actor_turn(a);
    if (a->count) a->count--;
    else a->step = CHOOSES;
}

/* On the floor or under the ceiling. It jumps up and down there, or over to the other one. */
static void spider(Game *g, Actor *a) {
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
        actor_move(g, a);
        a->count++;
        a->speed_y += a->step == HOPS ? HOP_PULL : -HOP_PULL;
        if (a->count < HOP_FOR) break;
        if (a->step == HOPS) floor = true;
        else ceiling = true;
        break;
    case LEAPS:
        actor_move(g, a);
        a->speed_y += a->shoot;
        actor_turn_at_wall(g, a);
        floor = a->speed_y >= 0;
        break;
    case DROPS:
        actor_move(g, a);
        a->speed_y -= a->shoot;
        actor_turn_at_wall(g, a);
        ceiling = a->speed_y < 0;
        break;
    }
    if (floor && actor_blocked(g, a, a->right ? BESIDE : -BESIDE, 0)) a->figure = SITTING;
    else if (ceiling && actor_blocked(g, a, a->step == DROPS && !a->right ? -BESIDE : BESIDE, CEILING)) a->figure = HANGING;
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
        a->away = (uint8_t)((a->away & AWAY_X) | AWAY_SECRET);
        return;
    }
    if (!a->step) a->away = (uint8_t)(g->relic == RELIC_EYE ? a->away & ~AWAY_SECRET : a->away | AWAY_SECRET);
    animate(a, rom);
}

/* ---- those that fly ---- */

static int16_t whole_speed(int16_t speed, int whole) { return (int16_t)(whole * 256 + (speed & 0xFF)); }

/* Straight at him, all the time. */
static void head(Game *g, const Rom *rom, Actor *a) {
    enum { HEAD = 0x39, WISP = 0x18, FLY = 0x16, SLOW = 0x80, FAST = 0xC0 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, a->type == ACTOR_HEAD ? HEAD : a->type == ACTOR_WISP ? WISP : FLY);
        return;
    }
    const int speed = a->type == ACTOR_WISP ? FAST : SLOW;
    animate(a, rom);
    actor_go_to_simon(g, a, speed);
    a->speed_y = (int16_t)(a->y >= g->simon.y ? -speed : speed);
    actor_move(g, a);
}

/* In waves: up for so many steps, and down again. */
static void waves(Game *g, const Rom *rom, Actor *a) {
    enum { FOR = 0x20, HEAD = 0x3A, SWINGER = 0x3F, HOVERER = 0x17 };
    uint8_t *left_of_it = a->type == ACTOR_SWINGER ? &a->count : &a->step;
    if (!a->state) {
        const bool head_too = a->type == ACTOR_WAVE_HEAD, swings = a->type == ACTOR_SWINGER;
        a->state = STATE_WALKS;
        *left_of_it = FOR;
        a->speed_y = head_too ? -0x180 : swings ? 0xF0 : 0x30;
        if (head_too || swings) actor_go_to_simon(g, a, head_too ? 0xC0 : 0x80);
        if (head_too) a->y = g->simon.y;
        actor_set_motion(a, rom, head_too ? HEAD : swings ? SWINGER : HOVERER);
        return;
    }
    animate(a, rom);
    if (a->type == ACTOR_HOVERER) actor_face(g, a);
    if (!--*left_of_it) {
        *left_of_it = FOR;
        a->speed_y = (int16_t)-a->speed_y;
        if (a->type != ACTOR_SWINGER) return;
    }
    actor_move(g, a);
}

/* Goes along and leaves an eye behind now and then, which bursts after a while. */
static void eyeball(Game *g, const Rom *rom, Actor *a) {
    enum { STARTS, GOES, LEAVES_ONE, HOPS, MOTION = 0x23, SHOOTS_AFTER = 0x80, SPEED = 0xC0, GO_FOR = 0x30, HOP_FOR = 0x40, FIRST = 6 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    animate(a, rom);
    if (a->shoot == SHOOTS_AFTER) {
        a->shoot = 0;
        if (!a->away) {
            game_sound(g, SOUND_EYEBALL);
            actor_shoot_at_simon(g, rom, a, ACTOR_BUBBLE);
            return;
        }
    }
    a->shoot++;
    switch (a->step) {
    case STARTS:
        actor_go_to_simon(g, a, SPEED);
        a->step = GOES;
        break;
    case GOES:
        if (++a->count == GO_FOR) {
            a->step = LEAVES_ONE;
            break;
        }
        if (g->kind == KIND_MANSION) {
            actor_turn_at_wall(g, a);
            actor_turn_at_edge(g, a);
        }
        actor_move(g, a);
        break;
    case LEAVES_ONE: {
        Actor *trail = actor_free(g);
        a->count = 0;
        a->speed_x = 0;
        if (!trail || a->away) {
            a->step = STARTS;
            break;
        }
        trail->type = ACTOR_TRAIL;
        trail->x = a->x;
        trail->y = a->y;
        trail->step = (uint8_t)(a - g->actors + FIRST);
        a->speed_y = whole_speed(a->speed_y, 1);
        a->count4 = (uint8_t)(trail - g->actors + FIRST);
        a->step = HOPS;
        break;
    }
    case HOPS:
        if (++a->count2 == HOP_FOR) {
            if (++a->count3 == 2) {
                a->step = a->count = a->count2 = a->count3 = a->count4 = 0;
                a->speed_y = whole_speed(a->speed_y, 0);
                a->y++;
                break;
            }
            a->count2 = 0;
            a->speed_y = whole_speed(a->speed_y, -1);
        }
        actor_move(g, a);
        break;
    }
}

/* Its step is the number of the one that left it. */
static void trail(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0x75, FIGURES = 0x8543, BANK = 1, EACH = 0x10, COUNT = 8, FIRST = 6 };
    if (!a->state) {
        a->state = STATE_NO_TOUCH;
        a->figure = FIGURE;
        return;
    }
    const Actor *of = a->step >= FIRST ? &g->actors[a->step - FIRST] : NULL;
    if (!of || !of->type || of->type == ACTOR_SLAIN) {
        actor_remove(a);
        return;
    }
    /* In a wide picture one may be beside the view and the other in it. */
    const uint8_t own = change_on(g, CHANGE_WIDE) ? AWAY_X | AWAY_SIDE : 0;
    a->away = (uint8_t)((a->away & own) | (of->away & ~own));
    a->hurt = of->hurt;
    if (++a->count2 != EACH) return;
    a->count2 = 0;
    a->figure = rom_byte(rom, BANK, FIGURES + a->count);
    if (++a->count == COUNT) {
        a->step = a->count = a->count2 = a->count3 = a->count4 = 0;
        actor_stop(a);
    }
}

/* Sinks to him, then goes at him and anywhere in turns until it finds the ground. */
static void diver(Game *g, const Rom *rom, Actor *a) {
    enum { SITS, DROPS, FLIES, MOTION = 7, SITTING = 0x14, SIT_FOR = 0x50, DROP = 0x80, DROP_FOR = 0x30, CHOOSES_AFTER = 0x18, SPEED = 0xC0, TURNS = 3 };
    enum { LOOKS_AFTER = 0x60, ASIDE = -6, HIGHER = -0x10, CIRCLE = 0x3F, ANY_SPEED = 2 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    actor_face(g, a);
    if (a->step == SITS) {
        if (++a->count == SIT_FOR) {
            a->step = DROPS;
            a->count = 0;
            a->speed_y = (int16_t)((a->speed_y & ~0xFF) | DROP);
        }
        a->figure = SITTING;
        return;
    }
    animate(a, rom);
    if (a->step == DROPS) {
        if (++a->count == DROP_FOR) {
            a->step = FLIES;
            a->speed_y &= ~0xFF;
            a->count = 0;
        } else actor_move(g, a);
        return;
    }
    if (++a->count == CHOOSES_AFTER) {
        a->count = 0;
        if (a->count4) {
            actor_fly(a, rom, g->random & CIRCLE, ANY_SPEED);
            if (++a->count4 == TURNS) a->count4 = 0;
        } else {
            actor_go_to_simon(g, a, SPEED);
            a->speed_y = a->y >= g->simon.y ? -SPEED : SPEED;
            a->count4++;
        }
    }
    if (!a->count3) {
        if (++a->count2 == LOOKS_AFTER) a->count3 = 1;
    } else if (actor_blocked(g, a, ASIDE, HIGHER)) {
        a->step = a->count = a->count2 = a->count3 = 0;
        actor_stop(a);
        return;
    }
    actor_move(g, a);
}

/* Shows when he is near, and leaves upwards or downwards. */
static void floater(Game *g, Actor *a) {
    enum { WAITS, SHOWS, LEAVES, FIGURE = 0x9F, NEAR = 0x20, SHOW_FOR = 0x20, UP = -0x180, DOWN = 0x280 };
    if (!a->state) {
        a->state = STATE_NO_TOUCH | STATE_SHOT;
        a->figure = FIGURE;
        a->away = (uint8_t)((a->away & AWAY_X) | AWAY_WAITS);
        return;
    }
    if (a->step == WAITS) {
        if (far_from_simon(g, a) >= NEAR) return;
        a->step = SHOWS;
        a->away &= (uint8_t)~AWAY_WAITS;
        a->state &= (uint8_t)~STATE_NO_TOUCH;
        return;
    }
    if (a->step == SHOWS && a->count == SHOW_FOR) {
        a->step = LEAVES;
        a->speed_y = a->health ? DOWN : UP;
        return;
    }
    if (a->step == SHOWS) a->count++;
    a->blink = g->clock & 3;
    actor_move(g, a);
}

/* Comes in above, leaps at him, once near and once far, and flies away. */
static void harpy(Game *g, const Rom *rom, Actor *a) {
    enum { COMES, HOVERS, AIMS, LEAPS, LEAPS_FAR, LEAVES, MOTION = 0x24, HIGH = 0x30, SPEED = 0x40, UP = -0x80, FOR = 0x20, NEAR = 0x40, AIM_FOR = 0x50 };
    enum { LEAPING = 0x91, SPEED_NEAR = 0x200, DOWN_NEAR = 0x580, SLOWER_NEAR = 0x20, HIGHER = 0x30, FAST = 0x300, SLOWER = 0x15 };
    if (!a->state) start(a, rom, STATE_WALKS, MOTION);
    switch (a->step) {
    case COMES:
        a->y = HIGH;
        a->step = HOVERS;
        actor_go_to_simon(g, a, SPEED);
        a->speed_y = UP;
        a->count = FOR;
        return;
    case HOVERS:
        if (!--a->count) {
            a->speed_y = (int16_t)-a->speed_y;
            a->count = FOR;
            return;
        }
        if (a->count & 3) animate(a, rom);
        actor_move(g, a);
        if (far_from_simon(g, a) >= NEAR) return;
        break;
    case AIMS:
        if (++a->count != AIM_FOR) {
            if (a->count & 3) animate(a, rom);
            actor_face(g, a);
            return;
        }
        actor_go_to_simon(g, a, a->count2 ? FAST : SPEED_NEAR);
        a->speed_y = a->count2 ? FAST : DOWN_NEAR;
        a->step = a->count2 ? LEAPS_FAR : LEAPS;
        a->figure = LEAPING;
        if (a->step == LEAPS_FAR) goto leaps_far;
        /* fall through */
    case LEAPS:
        a->speed_y -= SLOWER_NEAR;
        if (a->speed_y >> 8 && (uint8_t)(g->simon.y - HIGHER) >= a->y) {
            actor_move(g, a);
            return;
        }
        a->count2 = 1;
        break;
    case LEAPS_FAR: leaps_far:
        a->speed_y -= SLOWER;
        if (a->speed_y >> 8 && g->simon.y >= a->y) {
            actor_move(g, a);
            return;
        }
        actor_go_to_simon(g, a, FAST);
        a->speed_y = 0;
        a->step = LEAVES;
        /* fall through */
    default:
        animate(a, rom);
        actor_move(g, a);
        return;
    }
    a->step = AIMS;
    actor_stop(a);
    a->count = 0;
}

/* Flies along, comes down when he is near, walks, and flies up again by chance. */
static void swooper(Game *g, const Rom *rom, Actor *a) {
    enum { COMES, FLIES, SWOOPS, WALKS, LEAVES, FLYING = 0x27, WALKING = 0x28, HIGH = 0x30, SPEED = 0x80, NEAR = 0x40, SWOOP = 0x40, DOWN = 3, SLOWER = 8 };
    enum { BESIDE = 6, WALK = 0xC0, CHANCE = 0x3F, AWAY_SPEED = 0x180, UP = -2, TOP = 0x20, LEFTWARDS = 0x20 };
    if (!a->state) {
        a->state = STATE_WALKS;
        return;
    }
    animate(a, rom);
    switch (a->step) {
    case COMES:
        a->step = FLIES;
        a->motion = motion_of(FLYING);
        a->blink = 0;
        a->y = HIGH;
        actor_go_to_simon(g, a, SPEED);
        break;
    case FLIES:
        actor_move(g, a);
        if (far_from_simon(g, a) > NEAR) break;
        a->step = SWOOPS;
        actor_go_to_simon(g, a, SWOOP);
        a->speed_y = whole_speed(a->speed_y, DOWN);
        break;
    case SWOOPS:
        actor_move(g, a);
        a->speed_y -= SLOWER;
        actor_turn_at_wall(g, a);
        if (actor_blocked(g, a, BESIDE, UNDER)) {
            land(g, a);
            a->motion = motion_of(WALKING);
            a->blink = 0;
            a->step = WALKS;
            actor_stop(a);
            actor_go_to_simon(g, a, WALK);
        } else if (actor_blocked(g, a, a->right ? BESIDE : -BESIDE, UNDER)) actor_turn(a);
        break;
    case WALKS:
        if (g->random & CHANCE) {
            patrol(g, a);
            break;
        }
        a->count4 = a->x < g->simon.x ? 0 : LEFTWARDS;
        if (!a->away) actor_shoot(g, rom, a, ACTOR_FIREBALL_TOO, a->count4);
        a->count3 = LEAVES;
        actor_go_to_simon(g, a, AWAY_SPEED);
        a->speed_y = whole_speed(a->speed_y, UP);
        a->step = LEAVES;
        a->motion = motion_of(FLYING);
        a->blink = 0;
        /* fall through */
    case LEAVES:
        if (a->y < TOP) actor_remove(a);
        else actor_move(g, a);
        break;
    }
}

/* ---- in the other mansions and near the castle ---- */

/* Walks, and runs at him when he is near. */
static void dasher(Game *g, const Rom *rom, Actor *a) {
    enum { STARTS, WALKS, RUNS, WALKING = 0x25, RUNNING = 0x26, WALK_FOR = 0x40, WALK = 0xC0, NEAR = 0x25, RUN_FOR = 0x30, RUN = 0xF0, BESIDE = 8 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, WALKING);
        return;
    }
    animate(a, rom);
    if (a->step == STARTS) {
        a->step = WALKS;
        a->count = WALK_FOR;
        actor_go_to_simon(g, a, WALK);
        return;
    }
    actor_move(g, a);
    actor_turn_at_wall(g, a);
    if (a->step == WALKS) {
        actor_turn_at_edge(g, a);
        if (a->count) a->count--;
        else if (far_from_simon(g, a) < NEAR) {
            a->count = RUN_FOR;
            a->step = RUNS;
            actor_set_motion(a, rom, RUNNING);
            actor_go_to_simon(g, a, RUN);
        }
        return;
    }
    if (actor_over_edge(g, a, a->right ? BESIDE : -BESIDE, UNDER)) actor_turn(a);
    if (--a->count) return;
    a->step = STARTS;
    actor_set_motion(a, rom, WALKING);
}

/* Lays fire that hops along the floor. */
static void fire_walker(Game *g, const Rom *rom, Actor *a) {
    enum { STARTS, WALKS, THROWS, RESTS, MOTION = 0x29, WALK_FOR = 0x50, SPEED = 0x80, HIGHER = 2, REST = 0x30 };
    if (!a->state) {
        start(a, rom, STATE_WALKS, MOTION);
        return;
    }
    animate(a, rom);
    actor_move(g, a);
    switch (a->step) {
    case STARTS:
        a->step = WALKS;
        a->count = WALK_FOR;
        actor_go_to_simon(g, a, SPEED);
        return;
    case WALKS:
        if (--a->count) {
            actor_turn_at_wall(g, a);
            actor_turn_at_edge(g, a);
        } else {
            a->step = THROWS;
            actor_stop(a);
        }
        return;
    case THROWS: {
        actor_face(g, a);
        Actor *fire = a->away ? NULL : actor_free(g);
        if (!fire) break;
        fire->type = ACTOR_FLAME;
        fire->x = a->x;
        fire->y = (uint8_t)(a->y - HIGHER);
        a->step = RESTS;
        a->count = REST;
        return;
    }
    default:
        if (--a->count) return;
        break;
    }
    a->step = a->count = 0;
}

static void flame(Game *g, Actor *a) {
    enum { STARTS, FLIES, SLIDES, FIGURE = 0x29, UP = -0x300, SPEED = 0xE0, GRAVITY = 0x20, FLOOR = 8, BESIDE = 6, HOP = -0x80 };
    if (!a->state) {
        a->state = STATE_SHOT;
        a->figure = FIGURE;
        actor_face(g, a);
        return;
    }
    actor_move(g, a);
    switch (a->step) {
    case STARTS:
        a->step = FLIES;
        a->speed_y = UP;
        actor_go_to_simon(g, a, SPEED);
        break;
    case FLIES:
        a->speed_y += GRAVITY;
        if (!actor_blocked(g, a, 0, FLOOR)) break;
        a->step = SLIDES;
        actor_snap(g, a);
        a->speed_y = 0;
        break;
    case SLIDES:
        if (actor_blocked(g, a, 0, 0)) actor_remove(a);
        else if (actor_over_edge(g, a, a->right ? BESIDE : -BESIDE, FLOOR)) {
            a->step = FLIES;
            a->speed_y = HOP;
        }
        break;
    }
}

/* Walks, stands, and by chance turns and runs. */
static void stroller(Game *g, const Rom *rom, Actor *a) {
    enum { STARTS, STANDS, TURNED, RUNS, MOTION = 0x35, SPEED = 0x60, FOR = 0x30, RUN = 0xF0 };
    if (!a->state) {
        actor_go_to_simon(g, a, SPEED);
        start(a, rom, STATE_WALKS, MOTION);
    }
    animate(a, rom);
    patrol(g, a);
    switch (a->step) {
    case STARTS:
        a->step = STANDS;
        actor_go_to_simon(g, a, SPEED);
        a->count = FOR;
        return;
    case STANDS:
        if (a->count) {
            a->count--;
            return;
        }
        if (!(g->random & 1)) break;
        a->step = TURNED;
        a->count = FOR;
        actor_turn(a);
        /* fall through */
    case TURNED:
        if (a->count) {
            a->count--;
            return;
        }
        a->step = RUNS;
        a->count2 = FOR;
        actor_go_to_simon(g, a, RUN);
        /* fall through */
    case RUNS:
        animate(a, rom);
        if (a->count2) {
            a->count2--;
            return;
        }
        break;
    }
    a->step = a->count = a->count2 = a->count3 = a->count4 = 0;
    actor_stop(a);
}

/* Drops on him and hops along. */
static void leaper(Game *g, const Rom *rom, Actor *a) {
    enum { WAITS, DROPS, HOPS, MOTION = 0x2F, TOP = 0x10, NEAR = 0x10, UP = -0x100, GRAVITY = 0x20, FLOOR = 8, SPEED = 0x80, LOOKS_AFTER = 0x38 };
    if (!a->state) {
        a->y = TOP;
        start(a, rom, STATE_NO_TOUCH, MOTION);
        return;
    }
    actor_move(g, a);
    if (a->step == WAITS) {
        if (far_from_simon(g, a) >= NEAR) return;
        a->step = DROPS;
        a->state = STATE_WALKS;
        a->speed_y = UP;
        return;
    }
    animate(a, rom);
    a->speed_y += GRAVITY;
    if (a->step == HOPS) {
        if (a->count4++ == LOOKS_AFTER) actor_turn_at_edge(g, a);
        return;
    }
    if (actor_over_edge(g, a, 0, FLOOR)) return;
    a->step = HOPS;
    a->speed_y = UP;
    a->count4 = 0;
    actor_go_to_simon(g, a, SPEED);
}

/* Opens its mouth and spits when he is near. */
static void statue(Game *g, const Rom *rom, Actor *a) {
    enum { WAITS, SPITS, RESTS, SHUT = 0xBE, OPEN = 0xBF, NEAR = 0x40, REST = 0x40 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->figure = SHUT;
        return;
    }
    actor_face(g, a);
    switch (a->step) {
    case WAITS:
        if (far_from_simon(g, a) >= NEAR || a->away) break;
        a->figure = OPEN;
        a->step = SPITS;
        break;
    case SPITS:
        actor_shoot(g, rom, a, ACTOR_FIREBALL, a->right ? ANGLE_RIGHT : ANGLE_LEFT);
        a->step = RESTS;
        a->count = REST;
        break;
    case RESTS:
        if (--a->count) break;
        a->step = WAITS;
        a->figure = SHUT;
        break;
    }
}

/* Sits for a while and jumps at him, higher or lower by chance. */
static void hopper(Game *g, Actor *a) {
    enum { CHOOSES, SITS, JUMPS, LOW = 0xC3, HIGH = 0xC4, JUMPING = 0xC5, UP = -3, SPEED = 0x140, FLOOR = 6 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->figure = LOW;
        return;
    }
    switch (a->step) {
    case CHOOSES:
        a->step = SITS;
        a->count2 = (uint8_t)((g->random & 31) + 3);
        break;
    case SITS:
        if (a->count != a->count2) {
            if (++a->count & 3) break;
            if (a->figure == HIGH) a->figure--;
            else a->figure++;
            break;
        }
        a->count2 = 0;
        a->step = JUMPS;
        a->figure = JUMPING;
        a->speed_y = whole_speed(a->speed_y, UP);
        a->count = (uint8_t)((g->random & 0x3F) + 0x10);
        actor_go_to_simon(g, a, SPEED);
        break;
    case JUMPS:
        a->speed_y += a->count;
        actor_turn_at_wall(g, a);
        if (a->speed_y < 0 || !actor_blocked(g, a, 0, FLOOR)) {
            actor_move(g, a);
            break;
        }
        a->figure = LOW;
        land(g, a);
        game_sound(g, SOUND_SPIDER);
        a->step = a->count = 0;
        a->speed_y = 0;
        break;
    }
}

/* It floats back and forth and spits; what it sits on is one of its own, 16 dots lower. */
static void rider(Game *g, const Rom *rom, Actor *a) {
    enum { FIGURE = 0x56, FOR = 0x30, SPEED = 0x20, LOWER = 0x10, SPITS_AFTER = 0x60, FIRST = 6 };
    if (!a->state) {
        a->state = STATE_WALKS;
        a->figure = FIGURE;
        a->count = FOR;
        actor_go_to_simon(g, a, SPEED);
        Actor *under = actor_free(g);
        if (!under) return;
        under->type = ACTOR_RIDDEN;
        under->x = a->x;
        under->y = (uint8_t)(a->y + LOWER);
        under->away = a->away;
        under->step = (uint8_t)(a - g->actors + FIRST);
        return;
    }
    actor_face(g, a);
    if (++a->shoot == SPITS_AFTER) {
        a->shoot = 0;
        if (!a->away) {
            actor_shoot(g, rom, a, ACTOR_FIREBALL, a->right ? ANGLE_RIGHT : ANGLE_LEFT);
            return;
        }
    }
    if (--a->count) actor_move(g, a);
    else {
        a->count = FOR;
        a->speed_x = (int16_t)-a->speed_x;
    }
}

static void ridden(Game *g, const Rom *rom, Actor *a) {
    enum { MOTION = 0x3E, FIRST = 6 };
    if (!a->state) {
        start(a, rom, STATE_NO_TOUCH, MOTION);
        return;
    }
    if (a->step >= FIRST && g->actors[a->step - FIRST].type == ACTOR_SLAIN) {
        actor_remove(a);
        return;
    }
    actor_face(g, a);
    animate(a, rom);
}

/* ---- blocks that move ---- */

/* How far each goes and how is in what the list has for its health. */
static void block(Game *g, Actor *a) {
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
        if (actor_blocked(g, a, a->speed_x < 0 ? -BESIDE : BESIDE, 0)) a->speed_x = (int16_t)-a->speed_x;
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
    actor_move(g, a);
}

bool enemy_known(uint8_t type) {
    enum { PERSON = 0x80 };
    switch (type) {
    case PERSON | ACTOR_SIGN: case PERSON | ACTOR_FOLLOWER: case PERSON | ACTOR_WOMAN: case PERSON | ACTOR_WALKER: case PERSON | ACTOR_YOUTH:
    case PERSON | ACTOR_SITTER: case PERSON | ACTOR_PRIEST: case PERSON | ACTOR_MERCHANT: case PERSON | ACTOR_GIVER: case PERSON | ACTOR_ELDER:
    case ACTOR_RAVEN: case ACTOR_LEECH: case ACTOR_SKELETON: case ACTOR_FISHMAN: case ACTOR_LIZARD: case ACTOR_WOLF:
    case ACTOR_WEREWOLF: case ACTOR_GHOUL: case ACTOR_ZOMBIE: case ACTOR_BOG:
    case ACTOR_BLOCK: case ACTOR_LEDGE: case ACTOR_THIN_BLOCK:
    case ACTOR_KNIGHT: case ACTOR_BONE_THROWER: case ACTOR_GARGOYLE: case ACTOR_SPIDER: case ACTOR_ORB: case ACTOR_FIND: case ACTOR_BOOK:
    case ACTOR_HEAD: case ACTOR_WAVE_HEAD: case ACTOR_WISP: case ACTOR_EYEBALL: case ACTOR_FLY: case ACTOR_DIVER: case ACTOR_DASHER: case ACTOR_SPITTER:
    case ACTOR_HARPY: case ACTOR_FIRE_WALKER: case ACTOR_FLOATER: case ACTOR_HOVERER: case ACTOR_SWINGER: case ACTOR_STROLLER: case ACTOR_SWOOPER:
    case ACTOR_LEAPER: case ACTOR_STATUE: case ACTOR_JUMPER: case ACTOR_HOPPER: case ACTOR_RIDDEN: case ACTOR_RIDER: case ACTOR_CARMILLA: case ACTOR_DEATH:
    case PERSON | ACTOR_HERMIT: case PERSON | ACTOR_FERRYMAN: return true;
    default: return false;
    }
}

void enemy_step(Game *g, const Rom *rom, Actor *a) {
    switch (a->type) {
    case ACTOR_RAVEN: raven(g, rom, a); break;
    case ACTOR_LEECH: case ACTOR_JUMPER: leech(g, rom, a); break;
    case ACTOR_SKELETON: skeleton(g, rom, a); break;
    case ACTOR_FISHMAN: fishman(g, rom, a); break;
    case ACTOR_LIZARD: lizard(g, rom, a); break;
    case ACTOR_DROP: drop_of_water(g, a); break;
    case ACTOR_WOLF: wolf(g, rom, a); break;
    case ACTOR_WEREWOLF: werewolf(g, rom, a); break;
    case ACTOR_GHOUL: case ACTOR_SPITTER: ghoul(g, rom, a); break;
    case ACTOR_ZOMBIE: zombie(g, rom, a); break;
    case ACTOR_SIGN: a->state = STATE_TALKS; break;
    case ACTOR_FOLLOWER: follower(g, rom, a); break;
    case ACTOR_WALKER: walker(g, rom, a); break;
    case ACTOR_WOMAN: case ACTOR_YOUTH: case ACTOR_ELDER: passer_by(g, rom, a); break;
    case ACTOR_SITTER: sitter(g, a); break;
    case ACTOR_PRIEST: case ACTOR_MERCHANT: case ACTOR_GIVER: trader(g, rom, a); break;
    case ACTOR_FIREBALL: case ACTOR_FIREBALL_TOO: case ACTOR_BUBBLE: fireball(g, a); break;
    case ACTOR_SLAIN: slain(g, rom, a); break;
    case ACTOR_LEFT: left(g, rom, a); break;
    case ACTOR_BOG: bog(a); break;
    case ACTOR_BLOCK: case ACTOR_LEDGE: case ACTOR_THIN_BLOCK: block(g, a); break;
    case ACTOR_KNIGHT: knight(g, rom, a); break;
    case ACTOR_BONE: bone(g, rom, a); break;
    case ACTOR_BONE_THROWER: bone_thrower(g, rom, a); break;
    case ACTOR_GARGOYLE: gargoyle(g, rom, a); break;
    case ACTOR_SPIDER: spider(g, a); break;
    case ACTOR_ORB: orb(g, a); break;
    case ACTOR_FIND: case ACTOR_BOOK: find(g, rom, a); break;
    case ACTOR_HEAD: case ACTOR_WISP: case ACTOR_FLY: head(g, rom, a); break;
    case ACTOR_WAVE_HEAD: case ACTOR_SWINGER: case ACTOR_HOVERER: waves(g, rom, a); break;
    case ACTOR_EYEBALL: eyeball(g, rom, a); break;
    case ACTOR_TRAIL: trail(g, rom, a); break;
    case ACTOR_DIVER: diver(g, rom, a); break;
    case ACTOR_FLOATER: floater(g, a); break;
    case ACTOR_HARPY: harpy(g, rom, a); break;
    case ACTOR_SWOOPER: swooper(g, rom, a); break;
    case ACTOR_DASHER: dasher(g, rom, a); break;
    case ACTOR_FIRE_WALKER: fire_walker(g, rom, a); break;
    case ACTOR_FLAME: flame(g, a); break;
    case ACTOR_STROLLER: stroller(g, rom, a); break;
    case ACTOR_LEAPER: leaper(g, rom, a); break;
    case ACTOR_STATUE: statue(g, rom, a); break;
    case ACTOR_HOPPER: hopper(g, a); break;
    case ACTOR_RIDER: rider(g, rom, a); break;
    case ACTOR_RIDDEN: ridden(g, rom, a); break;
    case ACTOR_HERMIT: hermit(g, rom, a); break;
    case ACTOR_WHIRLWIND: whirlwind(g, rom, a); break;
    case ACTOR_FERRYMAN: ferryman(g, a); break;
    case ACTOR_FERRY: ferry(g, a); break;
    case ACTOR_CARMILLA: boss_carmilla(g, rom, a); break;
    case ACTOR_TEAR: boss_tear(g, rom, a); break;
    case ACTOR_DEATH: boss_death(g, rom, a); break;
    case ACTOR_SCYTHE: boss_scythe(g, a, rom); break;
    case ACTOR_PRIZE: boss_prize(g, a); break;
    case ACTOR_EMBER: boss_ember(g, a); break;
    case ACTOR_PYRE: boss_pyre(g, a); break;
    case ACTOR_DRACULA: boss_dracula(g, rom, a); break;
    case ACTOR_DRACULA_SHOT: boss_shot(g, a); break;
    case ACTOR_DRACULA_BURNS: boss_burns(g, a); break;
    }
}
