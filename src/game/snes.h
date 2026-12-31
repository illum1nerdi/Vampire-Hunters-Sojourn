/* The enemies in the SNES's colors: each color of the original becomes a ramp of up to five around itself, at most 15 for
 * each of its palettes. */
#pragma once
#include "figure.h"
#include "picture.h"

/* Some are shaded by hand. */
typedef enum { SNES_PLAIN, SNES_DRACULA, SNES_DEATH, SNES_SCYTHE, SNES_SICKLE, SNES_FIRE, SNES_MUMMY } SnesWay;

/* Where Death's sickle, skull and eye are. */
typedef struct { bool blade, pole, skull, eye; } DeathPart;
DeathPart death_part(const Figure *f, int at);

/* What a dot of Dracula and of Death's thrown sickle is made of. */
typedef enum { MADE_NOTHING, MADE_DARK, MADE_RED, MADE_GREY, MADE_LIGHT, MADE_WHITE } Made;

/* An NES color with its shades from dark to light. The fourth is the color itself. */
enum { SNES_RAMP = 5 };
void snes_ramp(uint8_t color, Dot out[SNES_RAMP]);

/* colors are the sprites' 16, as the place has them. made is only needed for SNES_DRACULA and SNES_SCYTHE. */
void snes_paint(const Figure *f, SnesWay way, const uint8_t colors[16], const uint8_t *made, Dot *out);
