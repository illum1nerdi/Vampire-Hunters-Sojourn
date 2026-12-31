/* Fits a picture into the SNES's background palettes. */
#pragma once
#include "picture.h"

enum { PALETTES = 8, PALETTE_COLORS = 15 /* and black */ };

/* Takes tiles of 8 by 8 dots, row by row, of any SNES colors, and gives each tile the best of eight palettes that it
 * finds for them. A tile has the same palette in all frames. Returns how far a dot is off on average, in the SNES's 32
 * steps, or -1 if there was no memory for it; then all is as it was. */
double palettes_fit(Dot *const *frame, int frames, int cols, int rows, Dot palette[PALETTES][PALETTE_COLORS]);
