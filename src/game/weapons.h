/* What he throws, and the blocks that break. */
#pragma once
#include "game.h"

/* Throws the weapon in use, or uses it up. */
typedef enum {
    THROW_REFUSED, /* he hasn't got what it takes, or it is of no use here */
    THROW_WAITS,   /* enough of them are on their way */
    THROW_USED,    /* laurels: nothing flies */
    THROW_FLIES
} Throw;
Throw weapon_throw(Game *game);

/* Whether it is his; and if so, whether there is any left. */
bool weapon_owned(const Game *game, int weapon);
bool weapon_left(const Game *game, int weapon);

/* Takes the next of those that are left, or with -1 the one before, and shows them all for a while. */
enum { SWAP_SHOWS = 78 };
void weapon_swap(Game *game, int way);

/* Moves what he threw. */
void weapons_step(Game *game, const Rom *rom);

/* With the nail his whip breaks blocks. */
void whip_breaks(Game *game);
