/* A picture of the NES's size, in its color numbers, and what draws into one. */
#pragma once
#include "rom.h"
#include "world.h"

enum { VIEW_W = 256, VIEW_H = 240, BLACK = 0x0F };

/* Color numbers from 0 to 63; platform/colors.h has what they look like. */
typedef struct { uint8_t dot[VIEW_H][VIEW_W]; } Picture;

void picture_clear(Picture *picture, uint8_t color);

/* One tile of 8 by 8 dots, 16 bytes as in the ROM. Color 0 is see-through. What lies outside
 * the picture is left out, here and below. */
typedef struct { bool flip_x, flip_y; } Flip;
void picture_tile(Picture *picture, const uint8_t tile[16], const uint8_t colors[4], Flip flip, int x, int y);

/* One of the console's sprites, 8 by 16 dots. The number and the flags are the console's:
 * bits 0-1 palette, 6 and 7 flipped. colors has all 32. */
void picture_sprite(Picture *picture, Tiles tiles, const uint8_t colors[32], uint8_t number, uint8_t flags, int x, int y);

/* What a figure is made of: the console's sprites, the first in front. x and y are from the
 * figure's own place and wrap around, as the original's do. */
enum { FIGURE_MOST = 64 };
typedef struct { uint8_t number, flags, x, y; } FigurePart;
int figure_parts(const Rom *rom, uint8_t figure, int blink, FigurePart out[FIGURE_MOST]);
/* Which of its palette's colors a dot of the sprite has, 0 to 3; 0 is see-through. */
int picture_sprite_dot(Tiles tiles, FigurePart part, int x, int y);
/* The same sprite in the view, for a figure at x, y. */
FigurePart figure_part_at(FigurePart part, bool right, int x, int y);

/* One of the original's figures, by its number, made of several sprites. x is its middle.
 * right: it looks to the right. blink is added to its palettes, 0 for none. */
void picture_figure(Picture *picture, const Rom *rom, Tiles tiles, const uint8_t colors[32], uint8_t figure, bool right, int blink, int x, int y);
