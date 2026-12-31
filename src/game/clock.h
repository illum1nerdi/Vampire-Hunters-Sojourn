/* Day and night. */
#pragma once
#include "picture.h"

struct Game;

/* One step of the clock. True if night falls or the day breaks: then play stops for it. */
bool clock_step(struct Game *game);

/* A step while play stops: the text, then the colors fade, and come back as the others. Or all changes
 * at once after the text, if that switch was on as it began. */
void clock_change_step(struct Game *game, const Rom *rom);

uint8_t clock_darker(const struct Game *game, uint8_t color);
/* How many of 8 parts of their light the SNES's colors have left while they fade. */
int clock_light(const struct Game *game);
/* The same for a dot of a finished picture. */
Dot clock_darker_dot(const struct Game *game, Dot dot);

/* Darkens colors as far as the fading is. */
void clock_fade(const struct Game *game, uint8_t colors[32]);
