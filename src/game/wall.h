/* The password screens in the SNES's colors, by the switch "title": the wall with its windows, and the banner with the
 * cross. And the words on black when he has lost a life or all of them. All are painted from the original's dots. */
#pragma once
#include "screen.h"

/* Where he types a password, and where he is shown his own. */
void wall_draw_entry(const Screen *screen, const Rom *rom, Picture *out);
void wall_draw_shown(const Screen *screen, const Rom *rom, Picture *out);

/* White words on black, already drawn as the original has them. */
void wall_words(Picture *words);
/* The heart beside them, alone on dots of TITLE_NOTHING. */
void wall_draw_heart(const Picture *heart, Picture *out);
