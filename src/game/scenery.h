/* The scene in the SNES's colors: the original's drawing with shades between its own, lit from the upper left, with
 * round candlelight in the towns at night and in their houses. All of it is worked out from the player's ROM while
 * the game runs, and stays within eight palettes of 15 colors and black for a room, one for each tile. */
#pragma once
#include "palettes.h"

/* What a tile is, as far as paint and weather care. */
enum { IS_SKY = 1, IS_PEAK = 2, IS_WATER = 4, IS_SWAMP = 8 /* and water */, IS_BLOCK = 16, IS_OPEN = 32, IS_SHAFT = 64, IS_EMPTY = 128 };

enum { WATER_FRAMES = 4, LAMPS_MOST = 64 };

typedef struct {
    int kind, area, section, cols, rows;
    int w, h;                    /* in dots; h goes a row of tiles below the room, as the original's scene does */
    bool night;
    const Dot *frame[WATER_FRAMES]; /* row by row; they differ only in the water */
    const uint8_t *value;        /* which of its tile's colors the original has at each dot, 0 to 3 */
    const uint8_t *tile, *slot, *is; /* of each tile: the original's number, its palette, and what it is */
    int lamps;                   /* pairs of burning candles */
    struct { int x, y; } lamp[LAMPS_MOST];
    const Dot (*palettes)[PALETTE_COLORS];
    double off;                  /* how far a dot is from what was painted before it had to fit the palettes, in 32 steps */
    unsigned number;             /* another one for each painting */
} Scenery;

/* The room painted. The last two are kept. When a block breaks, only what is around it is painted anew.
 * NULL for places that nobody can go to: they have no paint. */
const Scenery *scenery_paint(const Rom *rom, const Room *room, int kind, int area, int section, bool night);

/* Paints a little of a place that will be shown soon, beside the one that is shown now. The largest room is ready
 * after some thirty calls; scenery_paint does what is left. */
void scenery_ahead(const Rom *rom, const Room *room, int kind, int area, int section, bool night);
/* True if nothing is left to do for it. */
bool scenery_waits(const Rom *rom, const Room *room, int kind, int area, int section, bool night);
