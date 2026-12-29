/* Plays the game's sound on the sound card. */
#pragma once
#include "game/rom.h"

/* Muted, it never opens the sound card, but all else runs as usual. Without a card there is
 * just no sound. */
void speaker_start(bool pal, bool mute);

/* After each step of the game: what its rules asked for in it. */
void speaker_step(const Rom *rom, const uint8_t *asked, int count);

void speaker_stop(void);
