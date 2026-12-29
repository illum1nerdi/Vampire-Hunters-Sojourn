/* The original's passwords: 16 signs, each a number from 0 to 35 for A to Z and 0 to 9. They hold
 * his level, the day, his laurels and garlic, and what he owns. */
#pragma once
#include "rom.h"

struct Game;
enum { PASSWORD_SIGNS = 16 };

/* There are 80 passwords for the same things; the clock chooses one. */
void password_make(const struct Game *game, const Rom *rom, uint8_t signs[PASSWORD_SIGNS]);

/* Gives him what is in it. False if it is wrong; then nothing changes. */
bool password_read(struct Game *game, const Rom *rom, const uint8_t signs[PASSWORD_SIGNS]);
