/* Draws the game. */
#pragma once
#include "game.h"
#include "picture.h"

void render_game(const Game *game, const Rom *rom, Picture *out);

/* The original's life bar, at the left. */
void render_life_bar(const Game *game, const Rom *rom, Tiles tiles, const uint8_t colors[32], Picture *out);
