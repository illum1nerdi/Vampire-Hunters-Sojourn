/* What lies around in the SNES's colors: hearts, books, the orb and the part in it, the silver cross, moving blocks,
 * the whirlwind, arrows, and the small pictures of all he can have. Every shape is the original's, from the player's
 * ROM, lit from the upper left. */
#pragma once
#include "picture.h"

/* Draws a figure like picture_figure, painted. colors are the place's: each one is the middle of its shades. False, and
 * nothing is drawn, for all that is no item. */
bool items_figure(Picture *out, const Rom *rom, Tiles tiles, const uint8_t colors[32], uint8_t figure, bool right, int blink, int x, int y);
bool items_has(uint8_t figure);

/* One of the original's small pictures, by its tile, for the HUD, the menus and the shops. 0 is see-through. False if it
 * isn't one. The original has one picture for all whips: metal is for those that are. */
enum { ICON = 8 };
typedef Dot IconDots[ICON][ICON];
bool items_icon(const Rom *rom, uint8_t tile, bool metal, IconDots out);
/* The same in a picture, or as it is in the ROM, in the colors of the original's status box. */
void items_put_icon(Picture *out, const Rom *rom, uint8_t tile, bool metal, bool painted, int x, int y);
