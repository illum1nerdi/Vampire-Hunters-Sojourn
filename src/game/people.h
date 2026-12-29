/* Simon, the people and his weapons with more depth: their own colors, each with darker or lighter
 * steps, lit from the front and above. Every outline and pose stays. The shading is worked out from
 * the player's ROM while the game runs. */
#pragma once
#include "picture.h"

/* Whether the figure is one of those. */
bool people_has(uint8_t figure);

/* Draws a figure like picture_figure, shaded and in the same colors everywhere. False, and nothing
 * is drawn, for all others, and while the figure flashes through the palettes. */
bool people_figure(Picture *out, const Rom *rom, Tiles tiles, uint8_t figure, bool right, int blink, int x, int y);
