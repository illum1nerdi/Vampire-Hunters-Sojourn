#include "apu.h"

#include "disk.h"

#include <math.h>
#include <string.h>

enum { CLOCK = 1789773, CLOCK_PAL = 1662607, FINER = 4, FINE_RATE = APU_RATE * FINER, TRIANGLE = 2, NOISE = 3 };

static const uint8_t LENGTHS[32] = {
    10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30,
};
static const uint16_t NOISE_PERIODS[2][16] = {
    { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 },
    { 4, 8, 14, 30, 60, 88, 118, 148, 188, 236, 354, 472, 708, 944, 1890, 3778 },
};
static const uint16_t SAMPLE_PERIODS[2][16] = {
    { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 },
    { 398, 354, 316, 298, 276, 236, 210, 198, 176, 148, 132, 118, 98, 78, 66, 50 },
};
/* When the quarters of its frame end; the fifth is that of the longer frame. */
static const uint16_t QUARTERS[2][5] = { { 7457, 14913, 22371, 29829, 37281 }, { 8313, 16627, 24939, 33253, 41565 } };
static const uint8_t DUTY[4] = { 0x02, 0x06, 0x1E, 0xF9 }; /* one bit for each eighth */

void apu_start(Apu *a, bool pal) {
    memset(a, 0, sizeof *a);
    a->pal = pal;
    a->clock = pal ? CLOCK_PAL : CLOCK;
    a->voice[NOISE].shift = 1;
    a->voice[NOISE].period = NOISE_PERIODS[pal][0];
    a->sample.silent = true;
    a->sample.bits = 8;
    a->sample.timer = SAMPLE_PERIODS[pal][0];
    for (int i = 1; i < 31; i++) a->square_mix[i] = 95.52f / (8128.0f / (float)i + 100);
    for (int i = 1; i < 203; i++) a->other_mix[i] = 163.67f / (24329.0f / (float)i + 100);
    /* Takes off what lies above 14 kHz before three of four samples are dropped. */
    const double pi = 3.14159265358979, cut = 14000.0 / FINE_RATE;
    double sum = 0;
    for (int i = 0; i < APU_TAPS; i++) {
        const double x = i - (APU_TAPS - 1) / 2.0;
        const double window = 0.42 - 0.5 * cos(2 * pi * (i + 0.5) / APU_TAPS) + 0.08 * cos(4 * pi * (i + 0.5) / APU_TAPS);
        a->taps[i] = (float)(sin(2 * pi * cut * x) / (pi * x) * window);
        sum += a->taps[i];
    }
    for (int i = 0; i < APU_TAPS; i++) a->taps[i] /= (float)sum;
}

static int swept(const ApuVoice *v, int which) {
    const int change = v->period >> (v->reg[1] & 7);
    return v->reg[1] & 8 ? v->period - change - (which == 0) : v->period + change;
}

static void quarter(Apu *a) {
    for (int i = 0; i < 4; i++) {
        ApuVoice *v = &a->voice[i];
        if (i == TRIANGLE) {
            if (v->envelope_starts) v->linear = v->reg[0] & 0x7F;
            else if (v->linear) v->linear--;
            if (!(v->reg[0] & 0x80)) v->envelope_starts = false;
        } else if (v->envelope_starts) {
            v->envelope_starts = false;
            v->decay = 15;
            v->divider = v->reg[0] & 15;
        } else if (v->divider) {
            v->divider--;
        } else {
            v->divider = v->reg[0] & 15;
            if (v->decay) v->decay--;
            else if (v->reg[0] & 0x20) v->decay = 15;
        }
    }
}

static void half(Apu *a) {
    for (int i = 0; i < 4; i++) {
        ApuVoice *v = &a->voice[i];
        if (v->length && !(v->reg[0] & (i == TRIANGLE ? 0x80 : 0x20))) v->length--;
        if (i >= TRIANGLE) continue;
        const int target = swept(v, i);
        if (!v->sweep && v->reg[1] & 0x80 && v->reg[1] & 7 && v->period >= 8 && target < 0x800) v->period = (uint16_t)target;
        if (!v->sweep || v->sweep_reloads) {
            v->sweep = v->reg[1] >> 4 & 7;
            v->sweep_reloads = false;
        } else {
            v->sweep--;
        }
    }
}

static void start_sample(Apu *a) {
    a->sample.at = (uint16_t)(0xC000 | a->sample.reg[2] << 6);
    a->sample.left = (uint16_t)(a->sample.reg[3] << 4 | 1);
}

void apu_write(Apu *a, int reg, uint8_t value) {
    if (reg < 16) {
        const int which = reg >> 2 & 3;
        ApuVoice *v = &a->voice[which];
        v->reg[reg & 3] = value;
        switch (reg & 3) {
        case 1: v->sweep_reloads = true; break;
        case 2: v->period = which == NOISE ? NOISE_PERIODS[a->pal][value & 15] : (uint16_t)((v->period & 0x700) | value); break;
        case 3:
            if (which != NOISE) v->period = (uint16_t)((v->period & 0xFF) | (value & 7) << 8);
            if (which < TRIANGLE) v->phase = 0;
            if (v->on) v->length = LENGTHS[value >> 3];
            v->envelope_starts = true;
            break;
        default: break;
        }
    } else if (reg < 20) {
        a->sample.reg[reg & 3] = value;
        if (reg == 16 && !(value & 0x80)) a->sample.irq = false;
        if (reg == 17) a->sample.level = value & 0x7F;
    } else if (reg == 0x15) {
        for (int i = 0; i < 4; i++) {
            a->voice[i].on = value >> i & 1;
            if (!a->voice[i].on) a->voice[i].length = 0;
        }
        a->sample.irq = false;
        if (!(value & 0x10)) a->sample.left = 0;
        else if (!a->sample.left) start_sample(a);
    } else if (reg == 0x17) {
        a->five = value & 0x80;
        a->no_irq = value & 0x40;
        if (a->no_irq) a->irq = false;
        a->frame_cycle = 0;
        if (a->five) {
            quarter(a);
            half(a);
        }
    }
}

uint8_t apu_read_status(Apu *a) {
    uint8_t status = (uint8_t)((a->sample.left > 0) << 4 | a->irq << 6 | a->sample.irq << 7);
    for (int i = 0; i < 4; i++) status |= (uint8_t)((a->voice[i].length > 0) << i);
    a->irq = false;
    return status;
}

static int volume(const ApuVoice *v) {
    return !v->length ? 0 : v->reg[0] & 0x10 ? v->reg[0] & 15 : v->decay;
}

static void sample_cycle(Apu *a, const uint8_t *bank) {
    if (!a->sample.full && a->sample.left) {
        a->sample.buffer = a->sample.at >= 0xC000 ? bank[a->sample.at & 0x3FFF] : 0;
        a->sample.at = a->sample.at == 0xFFFF ? 0x8000 : (uint16_t)(a->sample.at + 1);
        a->sample.full = true;
        a->stall += 4;
        if (--a->sample.left == 0) {
            if (a->sample.reg[0] & 0x40) start_sample(a);
            else if (a->sample.reg[0] & 0x80) a->sample.irq = true;
        }
    }
    if (--a->sample.timer) return;
    a->sample.timer = SAMPLE_PERIODS[a->pal][a->sample.reg[0] & 15];
    if (!a->sample.silent) {
        if (a->sample.shift & 1) a->sample.level += a->sample.level <= 125 ? 2 : 0;
        else a->sample.level -= a->sample.level >= 2 ? 2 : 0;
    }
    a->sample.shift >>= 1;
    if (--a->sample.bits) return;
    a->sample.bits = 8;
    a->sample.silent = !a->sample.full;
    a->sample.shift = a->sample.buffer;
    a->sample.full = false;
}

static void frame_cycle(Apu *a) {
    const uint16_t *ends = QUARTERS[a->pal];
    const unsigned at = ++a->frame_cycle, last = a->five ? ends[4] : ends[3];
    if (at == ends[0] || at == ends[1] || at == ends[2] || at == last) quarter(a);
    if (at == ends[1] || at == last) half(a);
    if (at < last) return;
    if (!a->five && !a->no_irq) a->irq = true;
    if (at > last) a->frame_cycle = 0;
}

static float cycle(Apu *a, const uint8_t *bank) {
    sample_cycle(a, bank);
    frame_cycle(a);
    a->cycles++;
    int squares = 0;
    for (int i = 0; i < 2; i++) {
        ApuVoice *v = &a->voice[i];
        if (a->cycles & 1) {
            if (v->timer) v->timer--;
            else v->timer = v->period, v->phase = (v->phase + 1) & 7;
        }
        if (v->period >= 8 && (v->reg[1] & 8 || swept(v, i) < 0x800) && DUTY[v->reg[0] >> 6] >> v->phase & 1) squares += volume(v);
    }
    ApuVoice *t = &a->voice[TRIANGLE], *n = &a->voice[NOISE];
    if (t->timer) t->timer--;
    else {
        t->timer = t->period;
        if (t->length && t->linear && t->period >= 2) t->phase = (t->phase + 1) & 31; /* higher than can be heard */
    }
    if (n->timer) n->timer--;
    else {
        n->timer = n->period - 1;
        const int bit = (n->shift ^ n->shift >> (n->reg[2] & 0x80 ? 6 : 1)) & 1;
        n->shift = (uint16_t)(n->shift >> 1 | bit << 14);
    }
    const int triangle = t->phase < 16 ? 15 - t->phase : t->phase - 16, noise = n->shift & 1 ? 0 : volume(n);
    return a->square_mix[squares] + a->other_mix[3 * triangle + 2 * noise + a->sample.level] + (a->disk ? disk_sound(a->disk) : 0);
}

/* Takes off the slow part of the wave, as the console's output does. */
static float high_pass(Apu *a, int which, float in, float keep) {
    a->high_out[which] = keep * (a->high_out[which] + in - a->high_in[which]);
    a->high_in[which] = in;
    return a->high_out[which];
}

void apu_run(Apu *a, uint64_t cycles, const uint8_t *bank) {
    while (a->cycles < cycles) {
        a->slot += cycle(a, bank);
        a->slot_cycles++;
        a->fraction += FINE_RATE;
        if (a->fraction < a->clock) continue;
        a->fraction -= a->clock;
        a->history[a->at] = a->slot / (float)a->slot_cycles;
        a->at = (a->at + 1) % APU_TAPS;
        a->slot = 0;
        a->slot_cycles = 0;
        if (++a->slots % FINER) continue;
        float sum = 0;
        for (unsigned i = 0; i < APU_TAPS; i++) sum += a->taps[i] * a->history[(a->at + i) % APU_TAPS];
        /* The console's own filters, at 90, 440 and 14000 Hz. */
        a->low += 0.76f * (high_pass(a, 1, high_pass(a, 0, sum, 0.98836f), 0.94555f) - a->low);
        if (a->made < APU_ROOM) a->out[a->made++] = a->low;
    }
}

uint64_t apu_next_event(const Apu *a) {
    uint64_t next = UINT64_MAX;
    if (!a->five && !a->no_irq) {
        const unsigned end = QUARTERS[a->pal][3];
        next = a->cycles + (a->frame_cycle < end ? end - a->frame_cycle : 1);
    }
    if (a->sample.left) {
        const uint64_t read = a->cycles + (a->sample.full ? a->sample.timer + (a->sample.bits - 1u) * 50u : 0) + 1;
        if (read < next) next = read;
    }
    return next;
}

size_t apu_take(Apu *a, float *out) {
    const size_t made = a->made;
    memcpy(out, a->out, made * sizeof *out);
    a->made = 0;
    return made;
}
