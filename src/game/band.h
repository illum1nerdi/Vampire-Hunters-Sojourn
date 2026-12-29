/* Plays the arranged music in place of the original's, step for step beside it: the original's
 * sound code keeps the time and plays the effects, and this fills the channels they leave. */
#pragma once
#include "sound.h"
#include "tunes.h"

typedef struct {
    Arrangement tune[TUNES];
    const Arrangement *playing;
    uint8_t told[48];  /* the registers as last written */
    uint8_t stale;     /* a bit for each channel that must be written anew: squares, noise, triangle */
    uint8_t level;     /* of the samples, as it rises from nothing at the start */
} Band;

/* Makes all the tunes, in a fifth of a second. False without memory: then nothing may be asked of it. */
bool band_open(Band *band, const Rom *rom);
void band_close(Band *band);

/* After sound_step: adds the music's writes to the sound's. */
void band_step(Band *band, Sound *sound);

/* For chip_samples, before the writes go to the chip. */
const uint8_t *band_samples(const Band *band, const Sound *sound);
