/* What he throws, and the blocks that break. */
#pragma once
#include "game.h"

/* Throws the weapon in use, or uses it up. False if he can't, or if the whip comes as well. */
bool weapon_throw(Game *game);

/* Moves what he threw. */
void weapons_step(Game *game, const Rom *rom);

/* With the nail his whip breaks blocks. */
void whip_breaks(Game *game, const Rom *rom);
