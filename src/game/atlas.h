/* The Map menu: the overworld as one map, and each mansion on its own. Both show only the screens in which
 * he has stood. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "rom.h"

struct Game;
struct Sheet; /* see letters.h */

enum { SEEN_BYTES = 41 };
/* A bit for each screen, in the order of the list in atlas.c. Saved games have them, so new places go to its end. */
typedef struct { uint8_t bits[SEEN_BYTES]; } Seen;

/* He is there now. */
void atlas_see(struct Game *game);

/* What the place is called; in a house, the town. */
const char *atlas_name(int kind, int area, int section);

/* The map's cursor goes to where he is, or on to the next place that he knows. False if there is none that way. */
void atlas_open(struct Game *game);
bool atlas_move(struct Game *game, int right, int down);

/* Fills the menu's page; the sheet's corner is the picture's. True if there are places to look at, not only one mansion. */
bool atlas_draw(const struct Sheet *sheet, const struct Game *game);

/* For the checks. Whether each screen of the list is in the ROM's room, and he can be drawn where he is. */
bool atlas_fits(const Rom *rom);
bool atlas_knows(const struct Game *game);
