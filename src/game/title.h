/* The title, the opening's words beside it and the start menu in the SNES's colors, by the switch "title". They are
 * painted from the original's dots, once, when they are first seen. */
#pragma once
#include "screen.h"

/* x is how far the view has gone from the title to the opening. */
void title_draw(const Screen *screen, const Rom *rom, int x, Picture *out);
void title_draw_menu(const Screen *screen, const Rom *rom, Picture *out);

/* Dots of the NES's white and red, alone on dots of TITLE_NOTHING: words, whose first line is at top, and the cursor. */
enum { TITLE_NOTHING = 0xFF };
void title_draw_words(const Picture *words, int top, Picture *out);
void title_draw_cursor(const Picture *cursor, Picture *out);
