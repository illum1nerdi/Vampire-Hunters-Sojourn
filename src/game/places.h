/* Places with rules of their own: ways that show only for the crystal, the ferry and the whirlwind. */
#pragma once
#include "game.h"

/* In a new section, and in each step before Simon's. */
void places_enter(Game *game);
void places_step(Game *game);

/* He spoke to the ferryman. */
void places_ferry_goes(Game *game);

/* They come along to the next section. True if the ferry brought him to the mansion's shore. */
bool places_take_ferry(Game *game);
void places_take_whirlwind(Game *game);
