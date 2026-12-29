/* Day and night. */
#pragma once
#include "rom.h"

struct Game;

/* One step of the clock. True if night falls or the day breaks: then play stops for it. */
bool clock_step(struct Game *game);

/* A step while play stops: the text, then the colors fade, and come back as the others. */
void clock_change_step(struct Game *game, const Rom *rom);

uint8_t clock_darker(const struct Game *game, uint8_t color);

/* Darkens colors as far as the fading is. */
void clock_fade(const struct Game *game, uint8_t colors[32]);
