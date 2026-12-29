/* Everyone but Simon: enemies, what they throw and what they leave. */
#pragma once
#include "motion.h"
#include "rom.h"

enum { ACTORS = 12, THROWN = 3 };

/* The original's numbers. The rooms' lists in the ROM have these. */
typedef enum {
    ACTOR_NONE,
    ACTOR_RAVEN = 0x01, ACTOR_LEECH, ACTOR_SKELETON, ACTOR_FISHMAN,
    ACTOR_KNIGHT, ACTOR_LIZARD, ACTOR_DROP,
    ACTOR_HEAD, ACTOR_WAVE_HEAD, ACTOR_WISP,
    ACTOR_BONE = 0x0C, ACTOR_BONE_THROWER, ACTOR_EYEBALL, ACTOR_GARGOYLE,
    ACTOR_FLY, ACTOR_DIVER,
    ACTOR_WOLF = 0x12, ACTOR_WEREWOLF,
    ACTOR_GHOUL = 0x15, ACTOR_DASHER,
    ACTOR_ZOMBIE = 0x17, ACTOR_SPITTER,
    ACTOR_RIDDEN, ACTOR_TRAIL,       /* under a rider, and behind an eyeball */
    ACTOR_HARPY, ACTOR_WHIRLWIND, ACTOR_FIRE_WALKER,
    ACTOR_HERMIT,                    /* comes for garlic; one of the people */
    ACTOR_SPIDER = 0x1F, ACTOR_FLOATER,
    ACTOR_BLOCK = 0x21, ACTOR_LEDGE, /* they move, and he can stand on them */
    ACTOR_ORB = 0x25,               /* with a part of Dracula in it */
    ACTOR_FIND = 0x26, ACTOR_BOOK,   /* hidden, both */
    /* People. In the lists they have bit 7 set as well. */
    ACTOR_SIGN = 0x24, /* or a place that tells something */
    ACTOR_FOLLOWER = 0x28, ACTOR_WOMAN, ACTOR_WALKER, ACTOR_YOUTH, ACTOR_SITTER, ACTOR_PRIEST, ACTOR_MERCHANT, ACTOR_GIVER,
    ACTOR_FIREBALL = 0x30, ACTOR_FIREBALL_TOO, ACTOR_FLAME, ACTOR_BUBBLE,
    ACTOR_THIN_BLOCK = 0x34,
    ACTOR_ELDER = 0x35,
    ACTOR_SLAIN = 0x36, ACTOR_LEFT, /* the flame of one that is dead, and the hearts in it */
    ACTOR_HOVERER = 0x38, ACTOR_SWINGER, ACTOR_STROLLER, ACTOR_SWOOPER,
    ACTOR_FERRYMAN, ACTOR_FERRY,
    ACTOR_LEAPER, ACTOR_STATUE, ACTOR_JUMPER, ACTOR_HOPPER,
    ACTOR_CARMILLA, /* her mask, the master of a mansion */
    ACTOR_BOG,   /* hides what is low in a swamp */
    ACTOR_DEATH, ACTOR_TEAR, ACTOR_SCYTHE, /* the other master, and what she and he throw */
    ACTOR_DRACULA, ACTOR_DRACULA_SHOT,
    ACTOR_PRIZE, /* what a master leaves */
    ACTOR_RIDER,
    ACTOR_EMBER, ACTOR_PYRE, ACTOR_DRACULA_BURNS /* five that rise and become one fire, from which Dracula comes; and his end */
} ActorType;

/* Bits of state. A new one has none of the first eight but STATE_NEW. */
enum {
    STATE_WALKS = 1,
    STATE_SHOT = 2,   /* is gone as soon as it leaves the view */
    STATE_ITEM = 4,
    STATE_NEW = 8,    /* the view's move of this step doesn't count yet */
    STATE_TALKS = 0x40,
    STATE_NO_TOUCH = 0x80
};

/* Bits of away: why one is not seen. Its place is a byte, so these say which way it ran over. */
enum { AWAY_X = 1, AWAY_Y = 2, AWAY_BOX = 4, AWAY_SECRET = 8, AWAY_WAITS = 0x10, AWAY_HIDDEN = 0x20, AWAY_LOW = 0x40, AWAY_SIDE = 0x80 };

typedef struct {
    uint8_t type;  /* ActorType */
    uint8_t place; /* its number in the room's list, from 1; 0 for shots */
    uint8_t state, away;
    uint8_t x, y, x_part, y_part; /* in the view, as Simon's */
    int16_t speed_x, speed_y;
    bool right;
    Motion motion;
    uint8_t figure, blink;
    uint8_t health;
    uint8_t hurt;                /* steps until it moves again after a hit */
    uint8_t step, count, count2, count3, count4; /* each type has its own use for them */
    uint8_t says;                /* a person's text, or the number of what they sell or give */
    uint8_t shoot;               /* until the next shot */
    bool carries;                /* a block with him on it */
    uint8_t wait;                /* steps until he can stand on it again */
} Actor;

/* Where it is in the view, or beside it: from -128 to 383. */
static inline int actor_x(const Actor *a) { return !(a->away & AWAY_X) ? a->x : a->x < 0x80 ? a->x + 256 : a->x - 256; }

struct Game;

/* A new section: nobody is there, and those in the view come at once. */
void actors_enter(struct Game *game, const Rom *rom);
bool actors_carry_him(const struct Game *game);
void actors_clear(struct Game *game);

/* Night or day begins. With swap, in a town those of the other time are there at once. */
void actors_turn(struct Game *game);
void actors_swap(struct Game *game, const Rom *rom);

/* Lets in those whose places the view has reached. */
void actors_arrive(struct Game *game, const Rom *rom);

/* Moves them. The view moved by so many dots in this step. */
void actors_step(struct Game *game, const Rom *rom, int view_dx, int view_dy);

/* Who touches Simon, and whom the whip and the weapons hit. */
void actors_touch(struct Game *game, const Rom *rom);

/* Three drops fly up at a place. */
void actors_splash(struct Game *game, const Rom *rom, uint8_t x, uint8_t y);
