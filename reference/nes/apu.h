/* The NES's sound chip: two square waves, a triangle, noise and samples, mixed the way the
 * console mixes them. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { APU_RATE = 48000, APU_TAPS = 64, APU_ROOM = 4096 };

typedef struct {
    uint8_t reg[4];
    uint16_t timer, period;
    uint8_t phase, length, decay, divider, sweep;
    bool on, envelope_starts, sweep_reloads;
    uint8_t linear; /* the triangle's own counter */
    uint16_t shift; /* the noise's */
} ApuVoice;

typedef struct {
    ApuVoice voice[4];
    struct {
        uint8_t reg[4], level, shift, bits, buffer;
        bool full, silent, irq;
        uint16_t timer, at, left;
    } sample;
    uint64_t cycles;       /* since it was turned on */
    bool pal, five, no_irq, irq;
    unsigned frame_cycle;  /* of the clock for envelopes and lengths */
    unsigned stall;        /* cycles that reading samples took from the processor; whoever adds them clears it */
    /* From the chip's speed to the sound card's. */
    unsigned clock, slot_cycles, fraction, at, slots;
    float slot, square_mix[31], other_mix[203], taps[APU_TAPS], history[APU_TAPS], high_in[2], high_out[2], low;
    float out[APU_ROOM];
    unsigned made;
    struct Disk *disk; /* has one more voice; else NULL */
} Apu;

void apu_start(Apu *apu, bool pal);

/* Goes on until this cycle. The samples are read from the bank at $C000. */
void apu_run(Apu *apu, uint64_t cycles, const uint8_t *high_bank);

/* A cycle at or before the next one where it interrupts the processor or reads a sample. */
uint64_t apu_next_event(const Apu *apu);

/* Registers $4000 to $4017, by the low bits of their address. */
void apu_write(Apu *apu, int reg, uint8_t value);
uint8_t apu_read_status(Apu *apu);

/* Moves the sound made so far to out, which has room for APU_ROOM; returns how much there was. */
size_t apu_take(Apu *apu, float *out);
