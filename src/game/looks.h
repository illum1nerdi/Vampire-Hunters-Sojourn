/* The enemies' four looks: the original's, its colors with more shades, a darker one, and one in the SNES's
 * colors. Every outline and pose stays. Only the shading is ours: it is worked out from the player's ROM while
 * the game runs. */
#pragma once
#include "picture.h"

typedef enum { LOOK_ORIGINAL, LOOK_TRUE, LOOK_DARK, LOOK_SNES, LOOK_COUNT } Look;
extern const char *const look_name[LOOK_COUNT];

/* section is without bit 7. */
typedef struct { uint8_t kind, area, section; bool night; } Place;

/* Draws a figure like picture_figure, in a look. Those that have no other look, such as people and
 * items, are drawn as picture_figure does it. colors are the place's, from world_colors. */
void look_figure(Picture *out, const Rom *rom, Tiles tiles, const uint8_t colors[32], Place place, Look look, uint8_t figure, bool right, int blink, int x, int y);

/* The sprites' 16 colors in a look of NES colors: 0 and 1 are shared with Simon and the people, 2 and 3 are the
 * enemies', apart from 2 where people are. False if a color of the place has no shades. */
bool look_colors(const uint8_t colors[32], Place place, Look look, uint8_t out[16]);

/* Whether the figure has other looks. */
bool look_has(uint8_t figure);
