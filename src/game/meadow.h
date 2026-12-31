/* The new endings in the SNES's colors, by the switch "title": the grave at the lake by day, in the evening and in a moonlit
 * night, with Simon, his ash and the hand. The scene is painted from the original's dots, once, when an ending begins. */
#pragma once
#include "screen.h"

/* which is as in Ending; the screen has the words written so far. figures stand alone on dots of GRAVE_NOTHING, and ash
 * is how far Simon is to it; see grave.h. */
void meadow_draw(const Screen *screen, const Rom *rom, int which, const Picture *figures, int ash, Picture *out);
