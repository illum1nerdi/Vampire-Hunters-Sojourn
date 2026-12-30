/* A picture of the NES's size, in its color numbers or the SNES's colors, and what draws into one. */
#pragma once
#include "rom.h"
#include "world.h"

enum { VIEW_W = 256, VIEW_H = 240, BLACK = 0x0F };

/* A color number of the NES, from 0 to 63 (platform/colors.h has what they look like), or with SNES_COLOR any
 * color of the SNES: 5 bits each for red, green and blue, red the highest. */
typedef uint16_t Dot;
enum { SNES_COLOR = 0x8000 };
/* The SNES's nearest color to red, green and blue of 0 to 255. */
Dot dot_rgb(int r, int g, int b);
/* An SNES color with so many of 8 parts of its light left. */
Dot dot_dim(Dot dot, int eighths);

typedef struct {
    Dot dot[VIEW_H][VIEW_W];
    bool open; /* a part of a wide picture: figures go on beyond its sides. In the console's they come in again at the other one */
} Picture;

/* What the window shows: as wide as the NES's, or 16:9. A piece of it can be taken out, drawn on and put back. */
enum { WIDE_W = WIDE_WIDTH, WIDE_SIDE = (WIDE_W - VIEW_W) / 2 };
typedef struct { Dot dot[VIEW_H][WIDE_W]; int w; } WidePicture;
void wide_take(const WidePicture *wide, int left, Picture *out);
void wide_put(WidePicture *wide, int left, const Picture *piece);
/* Black, with a picture of the NES's size in the middle. */
void wide_center(WidePicture *wide, int w, const Picture *piece);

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
typedef struct { uint8_t number, flags; int16_t x; uint8_t y; } FigurePart;
int figure_parts(const Rom *rom, uint8_t figure, int blink, FigurePart out[FIGURE_MOST]);
/* Which of its palette's colors a dot of the sprite has, 0 to 3; 0 is see-through. */
int picture_sprite_dot(Tiles tiles, FigurePart part, int x, int y);
/* The same sprite in the picture, for a figure at x, y. */
FigurePart figure_part_at(const Picture *picture, FigurePart part, bool right, int x, int y);

/* One of the original's figures, by its number, made of several sprites. x is its middle.
 * right: it looks to the right. blink is added to its palettes, 0 for none. */
void picture_figure(Picture *picture, const Rom *rom, Tiles tiles, const uint8_t colors[32], uint8_t figure, bool right, int blink, int x, int y);
