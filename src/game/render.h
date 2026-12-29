/* Draws the game. */
#pragma once
#include "game.h"
#include "picture.h"

void render_game(const Game *game, const Rom *rom, Picture *out);

/* For the window: the same, or with the change on 16:9. More of the scene shows at the sides, the HUD stands in
 * the new corners, and rooms of one screen, boxes and pages stand in the middle. */
void render_wide(const Game *game, const Rom *rom, WidePicture *out);

/* The original's life bar, at the left. */
void render_life_bar(const Game *game, const Rom *rom, Tiles tiles, const uint8_t colors[32], Picture *out);
