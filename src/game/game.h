/* The rules: plain C, whole numbers, no platform code. One step is one picture of the NES. */
#pragma once
#include "changes.h"
#include "rom.h"
#include "world.h"

enum { BUTTON_RIGHT = 1, BUTTON_LEFT = 2, BUTTON_DOWN = 4, BUTTON_UP = 8, BUTTON_START = 16, BUTTON_SELECT = 32, BUTTON_WHIP = 64, BUTTON_JUMP = 128 };

/* The original's numbers, as are those of the weapons and whips. */
typedef enum {
    SIMON_STANDS, SIMON_WALKS, SIMON_JUMPS, SIMON_KNEELS, SIMON_WHIPS, SIMON_FALLS,
    SIMON_TO_STAIRS = 7, /* he walks to where they begin */
    SIMON_MOUNTS, SIMON_ON_STAIRS, SIMON_CLIMBS
} SimonState;

typedef enum {
    WEAPON_NONE, WEAPON_DAGGER, WEAPON_SILVER_KNIFE, WEAPON_GOLDEN_KNIFE, WEAPON_HOLY_WATER, WEAPON_DIAMOND,
    WEAPON_SACRED_FLAME, WEAPON_OAK_STAKE, WEAPON_LAURELS, WEAPON_GARLIC, WEAPON_COUNT
} Weapon;

typedef enum { WHIP_LEATHER, WHIP_THORN, WHIP_CHAIN, WHIP_MORNING_STAR, WHIP_FLAME, WHIP_COUNT } Whip;

/* A speed is in 256ths of a dot a step. Places have a whole part, which counts in what is
 * drawn and touched, and 256ths. */
typedef struct {
    uint8_t x, y; /* in the view; y of his middle. They wrap around as the original's do. */
    uint8_t x_part, y_part;
    int16_t speed_x, speed_y;
    uint8_t state;  /* SimonState */
    uint8_t before; /* the state in which he raised the whip */
    bool right;     /* where he looks */
    bool jumping;   /* until he falls fast; the view doesn't follow him then */
    uint8_t motion, motion_at, motion_wait; /* which row of pictures, the next one, and until when */
    uint8_t figure;
    uint8_t blink;
    /* Stairs. */
    uint8_t steps, wait; /* to go to them, or to the next stair */
    bool walk_left;      /* to them */
    bool goes_up;        /* he came to their lower end */
    bool rise_right;     /* they go up to the right */
    uint8_t climb_at;    /* which picture of climbing */
} Simon;

/* The whip while it is out: its handle, and the rest once it is long. */
typedef struct {
    bool out;
    uint8_t at, wait; /* how far the move is */
    struct { uint8_t figure, x, y; bool aside; } part[2]; /* aside: beside the view */
    bool right;
    uint8_t blink;
} WhipMove;

typedef enum {
    MODE_PLAY,
    MODE_SECTION, /* he left the section to a side */
    MODE_AREA,    /* the way led to another area */
    MODE_LOAD,    /* the picture is dark while the original puts the room together */
    MODE_WAIT,    /* before the first room, and after a death */
    MODE_DEAD
} Mode;

/* Where he comes back after a death: the last ground he stood on. */
typedef struct { uint16_t view_x, view_y; uint8_t x, y, kind, area, section; } Checkpoint;

typedef struct Game {
    uint64_t changes; /* a bit for each Change that is on */
    uint32_t clock;   /* counts the steps */
    uint8_t held, pressed; /* buttons */

    uint8_t mode; /* Mode */
    uint8_t mode_wait;
    uint8_t dark; /* steps until the picture shows */
    bool paused;

    /* Where he is. A section seen from the right has bit 7 set, as in the original. */
    uint8_t kind, area, section;
    int8_t drop;  /* how many screens lower the next section is */
    bool drop_turns; /* he came from the right, so it is to be taken from the new area */
    unsigned record; /* the area in the ROM */
    Room room;

    /* The view's corner in the room, in dots, and the camera's 256ths. */
    uint16_t view_x, view_y;
    uint8_t view_x_part, view_y_part;

    Simon simon;
    WhipMove whip_move;
    uint8_t dying, dying_wait; /* 0: alive */
    bool place_on_ground;      /* after a death */
    Checkpoint back;

    uint8_t flash;            /* steps until the scene has its own colors again; in a swamp it flashes */
    bool flash_shows;

    uint8_t health, health_most;
    uint8_t lives;
    uint16_t hearts;
    uint8_t weapon;           /* Weapon, the one in use */
    uint8_t laurels, garlic;  /* how many */
    uint8_t whip;             /* Whip */
    bool shield;              /* he holds the rib */
} Game;

/* A new game, before the first town. The changes stay as they are. */
void game_start(Game *game, const Rom *rom);

void game_step(Game *game, const Rom *rom, uint8_t buttons);

/* Sends him to a section, as if he walked there: from its left side, or with bit 7 set from
 * its right one. For tests. */
void game_enter(Game *game, int kind, int area, int section);

/* The tile at a place in the view, off from it by some dots. */
TileClass game_tile(const Game *game, const Rom *rom, int x, int y);

/* Whether he can be in it: air, or a swamp. */
static inline bool tile_open(TileClass tile) { return tile == TILE_AIR || tile == TILE_SWAMP; }
