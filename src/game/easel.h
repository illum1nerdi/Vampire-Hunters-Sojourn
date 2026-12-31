/* What the title, the start menu and the endings are painted with in the SNES's colors: masks of the original's dots,
 * soft light on them, ramps of colors, and the SNES's palettes in the end. Light always comes from the upper left. */
#pragma once
#include "picture.h"

typedef struct { bool at[VIEW_H][VIEW_W]; } Mask;
typedef struct { double at[VIEW_H][VIEW_W]; } Plane;
typedef struct { double r, g, b; } Hue;
typedef struct { Hue at[VIEW_H][VIEW_W]; } Canvas;

#define EACH_PLACE(y, x) for (int y = 0; y < VIEW_H; y++) for (int x = 0; x < VIEW_W; x++)

double easel_clip(double v, double least, double most);
/* From 0 at a to 1 at b, softly. */
double easel_smooth(double v, double a, double b);
Hue easel_hue(uint32_t rgb);
Hue easel_mix(Hue a, Hue b, double of_b);
Hue easel_dim(Hue hue, double by);

/* Colors from dark to light. */
enum { RAMP_MOST = 8 };
typedef struct { int n; uint32_t rgb[RAMP_MOST]; } Ramp;
Hue ramp_at(const Ramp *ramp, double light);

/* False outside of the picture. */
bool mask_at(const Mask *m, int y, int x);
/* One of the four dots beside it is in m, or of all eight. */
bool mask_beside(const Mask *m, int y, int x);
bool mask_around(const Mask *m, int y, int x);
/* How many dots of m follow each other from a dot on, itself too, up to most. */
int mask_run(const Mask *m, int y, int x, int dy, int dx, int most);
/* The parts that hang together, corners too: number is 0 outside, size is how many dots the dot's part has. */
enum { PARTS_MOST = VIEW_H * VIEW_W / 4 };
typedef struct { uint16_t number[VIEW_H][VIEW_W]; int size[PARTS_MOST + 1], n; } Parts;
void mask_parts(const Mask *m, Parts *out);

/* A dot of m gets light if it is near the upper left edge, and shade near the lower right one. The face between is flat. */
typedef struct { double light, shade; } Rim;
Rim mask_rim(const Mask *m, int y, int x, double wide);

void plane_of(const Mask *m, Plane *out);
void plane_blur(Plane *p, double by);

/* The same numbers from 0 to 1 every time. */
typedef struct { uint64_t high, low, add_high, add_low; bool half; uint32_t kept; } Dice;
double dice_roll(Dice *d);
double dice_between(Dice *d, double least, double most);
int dice_of_three(Dice *d);
/* Clouds, or streaks where both widths differ. */
void plane_noise(Plane *out, Dice dice, double by);
void plane_streaks(Plane *out, Dice dice, double wide, double high);

/* The SNES's nearest color. */
Dot easel_dot(Hue hue);
/* Eight palettes of 15 colors and black, as the console has for a scene. Each tile takes the one that suits it best. */
enum { PALETTES = 8, IN_PALETTE = 16 };
typedef Dot Palettes[PALETTES][IN_PALETTE];
void easel_tile(const Canvas *from, const Palettes palettes, int row, int col, Picture *out);
