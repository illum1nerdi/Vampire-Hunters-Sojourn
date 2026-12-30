/* Simon, the people and his weapons in the SNES's colors: up to 15 for each figure, between the
 * original's own, lit from the front and above. Every outline and pose stays. The shading is worked
 * out from the player's ROM while the game runs. */
#pragma once
#include "picture.h"

/* Whether the figure is one of Simon, the people, and his plain weapons. */
bool people_has(uint8_t figure);
/* Whether it is fire, holy water or a whip that flashes. Enemies burn with some of the same figures. */
bool people_has_weapon(uint8_t figure);

/* With blink, for the knife. */
enum { PEOPLE_SILVER = 4, PEOPLE_GOLD = 8 };

/* Draws a figure of either kind like picture_figure, painted and in the same colors everywhere. While
 * it flashes, blink runs through the original's palettes of a town. False, and nothing is drawn, for all others. */
bool people_figure(Picture *out, const Rom *rom, Tiles tiles, uint8_t figure, bool right, int blink, int x, int y);
