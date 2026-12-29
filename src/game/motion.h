/* Moves in pictures: the ROM has rows of them, for Simon and for all others. */
#pragma once
#include "rom.h"

enum { MOTION_FROZEN = 0x80 }; /* in wait: it goes on when something else says so */

/* Which row, the next picture in it, and how long the present one still shows. */
typedef struct { uint8_t row, at, wait; } Motion;

static inline Motion motion_of(uint8_t row) { return (Motion){ row, 0, 0 }; }

/* One step. Changes figure when it is time. */
void motion_run(Motion *motion, const Rom *rom, uint8_t *figure);
