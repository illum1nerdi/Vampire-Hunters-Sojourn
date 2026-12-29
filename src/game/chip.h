/* An imitation of the NES's sound chip: two square waves, a triangle, noise and samples. And of
 * the two more squares in the MMC5, a chip in some of the last cartridges. Plain C with no
 * platform code. */
#pragma once
#include "rom.h"

enum { CHIP_RATE = 48000, CHIP_ROOM = 1024 }; /* sounds a second; the most that one step makes */

/* One of the first four voices; not all of it is used by each. */
typedef struct {
    uint8_t reg[4];
    uint16_t period, timer;
    uint8_t phase;
    uint8_t length;          /* half quarters until it falls silent */
    uint8_t level, level_wait; /* of a volume that falls by itself */
    uint8_t sweep_wait;
    uint8_t linear;          /* the triangle's shorter clock */
    bool anew, sweep_anew;
} ChipVoice;

typedef struct {
    ChipVoice voice[4];
    ChipVoice more[2];       /* the MMC5's */
    const uint8_t *samples;  /* see chip_samples */
    uint8_t on;              /* a bit for each voice */
    uint16_t noise;
    struct {
        uint8_t reg[4], level, byte, next, bits;
        bool full, silent;
        uint16_t timer, at, left;
    } sample;
    bool pal, five;          /* five: the frame has a fifth, empty quarter */
    unsigned frame;          /* cycles since its first quarter began */
    bool odd;
    double due;              /* cycles that belong to the next step */
    /* From its cycles to 48000 a second: means of a few cycles, then a filter. */
    float square_mix[31], other_mix[203];
    float filter[64], past[64];
    unsigned past_at, past_count, part, sum_count;
    float sum;
    float high_in[2], high_out[2], low;
} Chip;

void chip_start(Chip *chip, bool pal);

/* Registers from here on are the MMC5's, $5000 to $5007. Only a steady volume works there. */
enum { CHIP_MORE = 0x20 };

/* Other samples than the ROM's: 8192 bytes that the cartridge puts at $C000 and again at $E000.
 * NULL: the ROM's. */
void chip_samples(Chip *chip, const uint8_t *samples);

/* A register, by the low byte of its address ($4000 to $4017). */
void chip_write(Chip *chip, int reg, uint8_t value);

bool chip_sample_plays(const Chip *chip);

/* The sound of one step of the game, -1 to 1; returns how much. Out has CHIP_ROOM. */
int chip_step(Chip *chip, const Rom *rom, float *out);
