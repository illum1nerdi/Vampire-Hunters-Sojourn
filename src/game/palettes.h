/* Fits a picture into the SNES's background palettes. */
#pragma once
#include "picture.h"

enum { PALETTES = 8, PALETTE_COLORS = 15 /* and black */ };

/* Takes tiles of 8 by 8 dots, row by row, of any SNES colors, in up to four pictures, and gives each tile the best of
 * eight palettes that it finds for them. A tile has the same palette in all pictures. It is done in short steps, a
 * dozen at most. NULL if there is no memory for it. */
typedef struct PaletteFit PaletteFit;
PaletteFit *palettes_begin(Dot *const *frame, int frames, int cols, int rows);
/* False once all is done; off is then how far a dot is off on average, in the SNES's 32 steps. */
bool palettes_step(PaletteFit *fit, Dot palette[PALETTES][PALETTE_COLORS], double *off);
void palettes_drop(PaletteFit *fit);

/* Gives a single tile the best of palettes that are there already. The next line of dots starts wide dots on. */
void palettes_match(Dot *const *tile, int frames, int wide, Dot palette[PALETTES][PALETTE_COLORS]);
