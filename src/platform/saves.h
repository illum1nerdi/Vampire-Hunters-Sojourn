/* The saved games' files, one for each slot of the menu, in the game's folder. */
#pragma once
#include "game/game.h"

/* Another folder in place of the usual one. NULL: nothing is read or kept, as in tests. */
void saves_at(const char *folder);

/* What is in each slot, for the menu. */
void saves_look(Game *game);

/* Does what the menu asks for, with the slot at its cursor. */
void saves_write(Game *game);
void saves_read(Game *game);
