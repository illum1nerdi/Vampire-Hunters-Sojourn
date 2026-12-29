/* A saved game as a row of bytes: what he has, where he last stood, the time, and what his map and journal know. */
#pragma once
#include <stddef.h>

#include "menu.h"

struct Game;

enum { SAVE_MOST = 512 };

/* Returns how many bytes it takes. */
size_t save_write(const struct Game *game, uint8_t out[SAVE_MOST]);

/* Goes on from there. False if it is broken or from a newer game; then nothing changes. */
bool save_read(struct Game *game, const uint8_t *data, size_t size);

/* What the menu shows of it. With no bytes the slot is empty. */
Slot save_slot(const uint8_t *data, size_t size);
