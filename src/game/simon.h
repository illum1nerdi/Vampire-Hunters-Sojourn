/* How Simon walks, jumps, climbs and whips. */
#pragma once
#include "game.h"

/* One step of him and of the view that follows him. */
void simon_step(Game *game, const Rom *rom);

/* The whip, after he has moved. */
void whip_step(Game *game, const Rom *rom);

/* Down to the ground where he is, and beside it if there is none. */
void simon_to_ground(Game *game, const Rom *rom);

/* Health lost; it ends at 0. */
/* Something threw him back. */
void simon_knock(Game *game, bool to_left);

void simon_hurt(Game *game, int by);
