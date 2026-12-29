/* The scene with more light and depth: the original's drawing in nearly its own colors, lit from above, with
 * round lamplight in the towns at night. All of it is worked out from the player's ROM while the game
 * runs, and stays within four palettes of three colors and black for a room, one for each tile. */
#pragma once
#include "picture.h"

typedef struct {
    int w, h;                      /* in dots; h goes a row of tiles below the room, as the original's scene does */
    const uint8_t *dots;           /* row by row: a color in bits 0-5, and in bits 6-7 which of its tile's colors the original has there */
    const uint8_t (*palettes)[3];  /* the room's four, each with black */
} Scenery;

/* The room painted. It is kept until another is asked for, or the room, the time or its broken blocks change.
 * False for places that nobody can go to: they have no paint. */
bool scenery_paint(const Rom *rom, const Room *room, int kind, int area, int section, bool night, Scenery *out);
