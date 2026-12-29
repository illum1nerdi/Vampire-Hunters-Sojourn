/* Plays the game's sound on the sound card. */
#pragma once
#include "game/rom.h"

/* Muted, it never opens the sound card, but all else runs as usual. Without a card there is
 * just no sound. */
void speaker_start(const Rom *rom, bool mute);

/* After each step of the game: what its rules asked for in it. Arranged music is that of
 * tunes.h, else it is the original's; it can change at any step. */
void speaker_step(const Rom *rom, const uint8_t *asked, int count, bool arranged);

void speaker_stop(void);
