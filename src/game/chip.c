#include "chip.h"

#include <math.h>
#include <string.h>

enum { SQUARE_1, SQUARE_2, TRIANGLE, NOISE };
enum { TONE, SWEEP, LOW, HIGH };
enum { TAPS = 64, FINER = 4 };
enum { HOLD = 0x20, HOLD_TRIANGLE = 0x80, STEADY = 0x10, SHORT_NOISE = 0x80 };

static const uint8_t LENGTHS[32] = {
    10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30,
};
static const uint8_t WAVES[4][8] = {
    { 0, 1, 0, 0, 0, 0, 0, 0 }, { 0, 1, 1, 0, 0, 0, 0, 0 }, { 0, 1, 1, 1, 1, 0, 0, 0 }, { 1, 0, 0, 1, 1, 1, 1, 1 },
};

/* What differs between the consoles of America and of Europe. */
typedef struct {
    double clock, step; /* cycles a second and a step */
    uint16_t quarter[5], noise[16], sample[16];
} Console;
static const Console CONSOLES[2] = {
    { 1789773, 29780.5, { 7457, 14913, 22371, 29829, 37281 },
      { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 },
      { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 } },
    { 1662607, 33247.5, { 8313, 16627, 24939, 33253, 41565 },
      { 4, 8, 14, 30, 60, 88, 118, 148, 188, 236, 354, 472, 708, 944, 1890, 3778 },
      { 398, 354, 316, 298, 276, 236, 210, 198, 176, 148, 132, 118, 98, 78, 66, 50 } },
};

void chip_start(Chip *c, bool pal) {
    memset(c, 0, sizeof *c);
    c->pal = pal;
    c->noise = 1;
    c->voice[NOISE].period = CONSOLES[pal].noise[0];
    c->sample.timer = CONSOLES[pal].sample[0];
    c->sample.bits = 8;
    c->sample.silent = true;
    /* The console's mixer isn't even: the louder it is, the less a voice adds. */
    for (int i = 1; i < 31; i++) c->square_mix[i] = 95.52f / (8128.0f / (float)i + 100);
    for (int i = 1; i < 203; i++) c->other_mix[i] = 163.67f / (24329.0f / (float)i + 100);
    /* Lets through what is below 14 kHz. */
    const double pi = 3.14159265358979, cut = 2.0 * 14000 / (CHIP_RATE * FINER);
    double sum = 0;
    for (int i = 0; i < TAPS; i++) {
        const double off = i - (TAPS - 1) / 2.0, turn = 2 * pi * (i + 0.5) / TAPS;
        c->filter[i] = (float)(sin(pi * cut * off) / (pi * off) * (0.42 - 0.5 * cos(turn) + 0.08 * cos(2 * turn)));
        sum += c->filter[i];
    }
    for (int i = 0; i < TAPS; i++) c->filter[i] /= (float)sum;
}

/* Where the sweep leads next. */
static int sweep_to(const ChipVoice *v, int which) {
    const int by = v->period >> (v->reg[SWEEP] & 7);
    if (!(v->reg[SWEEP] & 8)) return v->period + by;
    return v->period - by - (which == SQUARE_1 ? 1 : 0); /* the first square's goes one further */
}

static void quarter_step(Chip *c) {
    for (int i = 0; i < 4; i++) {
        ChipVoice *v = &c->voice[i];
        const uint8_t tone = v->reg[TONE];
        if (i == TRIANGLE) {
            if (v->anew) v->linear = tone & 0x7F;
            else if (v->linear) v->linear--;
            if (!(tone & HOLD_TRIANGLE)) v->anew = false;
            continue;
        }
        if (v->anew) {
            v->anew = false;
            v->level = 15;
        } else if (v->level_wait) {
            v->level_wait--;
            continue;
        } else if (v->level) {
            v->level--;
        } else if (tone & HOLD) {
            v->level = 15;
        }
        v->level_wait = tone & 15;
    }
}

static void half_step(Chip *c) {
    for (int i = 0; i < 4; i++) {
        ChipVoice *v = &c->voice[i];
        if (v->length && !(v->reg[TONE] & (i == TRIANGLE ? HOLD_TRIANGLE : HOLD))) v->length--;
        if (i > SQUARE_2) continue;
        const int to = sweep_to(v, i);
        const bool sweeps = v->reg[SWEEP] & 0x80 && v->reg[SWEEP] & 7 && v->period >= 8 && to < 0x800;
        if (!v->sweep_wait && sweeps) v->period = (uint16_t)to;
        if (v->sweep_wait && !v->sweep_anew) {
            v->sweep_wait--;
        } else {
            v->sweep_wait = v->reg[SWEEP] >> 4 & 7;
            v->sweep_anew = false;
        }
    }
}

static void sample_start(Chip *c) {
    c->sample.at = (uint16_t)(0xC000 + c->sample.reg[2] * 64);
    c->sample.left = (uint16_t)(c->sample.reg[3] * 16 + 1);
}

static void write_voice(Chip *c, int which, int reg, uint8_t value) {
    ChipVoice *v = &c->voice[which];
    v->reg[reg] = value;
    if (reg == SWEEP) v->sweep_anew = true;
    if (reg == LOW) v->period = which == NOISE ? CONSOLES[c->pal].noise[value & 15] : (uint16_t)((v->period & 0x700) | value);
    if (reg != HIGH) return;
    if (which != NOISE) v->period = (uint16_t)((v->period & 0xFF) | (value & 7) << 8);
    if (which <= SQUARE_2) v->phase = 0;
    if (c->on >> which & 1) v->length = LENGTHS[value >> 3];
    v->anew = true;
}

void chip_samples(Chip *c, const uint8_t *samples) { c->samples = samples; }

static void write_more(ChipVoice *v, int reg, uint8_t value) {
    v->reg[reg] = value;
    if (reg == LOW) v->period = (uint16_t)((v->period & 0x700) | value);
    if (reg != HIGH) return;
    v->period = (uint16_t)((v->period & 0xFF) | (value & 7) << 8);
    v->phase = 0;
}

void chip_write(Chip *c, int reg, uint8_t value) {
    enum { SAMPLE = 0x10, SAMPLE_LEVEL, SWITCHES = 0x15, FRAMES = 0x17 };
    if (reg >= 0 && reg < SAMPLE) {
        write_voice(c, reg >> 2, reg & 3, value);
    } else if (reg >= SAMPLE && reg < SAMPLE + 4) {
        c->sample.reg[reg - SAMPLE] = value;
        if (reg == SAMPLE_LEVEL) c->sample.level = value & 0x7F;
    } else if (reg == SWITCHES) {
        c->on = value & 0x1F;
        for (int i = 0; i < 4; i++)
            if (!(value >> i & 1)) c->voice[i].length = 0;
        if (!(value & 0x10)) c->sample.left = 0;
        else if (!c->sample.left) sample_start(c);
    } else if (reg == FRAMES) {
        c->five = value & 0x80;
        c->frame = 0;
        if (!c->five) return;
        quarter_step(c);
        half_step(c);
    } else if (reg >= CHIP_MORE && reg < CHIP_MORE + 8) {
        write_more(&c->more[(reg - CHIP_MORE) >> 2], reg & 3, value);
    }
}

bool chip_sample_plays(const Chip *c) { return c->sample.left > 0; }

static void sample_cycle(Chip *c, const Rom *rom) {
    if (!c->sample.full && c->sample.left) {
        enum { BANK = 0x2000 };
        c->sample.next = c->samples ? c->samples[c->sample.at % BANK] : rom_byte(rom, FIXED_BANK, c->sample.at);
        c->sample.at = c->sample.at == 0xFFFF ? 0x8000 : (uint16_t)(c->sample.at + 1);
        c->sample.full = true;
        if (!--c->sample.left && c->sample.reg[0] & 0x40) sample_start(c);
    }
    if (--c->sample.timer) return;
    c->sample.timer = CONSOLES[c->pal].sample[c->sample.reg[0] & 15];
    if (!c->sample.silent) {
        if (c->sample.byte & 1 && c->sample.level < 126) c->sample.level += 2;
        else if (!(c->sample.byte & 1) && c->sample.level > 1) c->sample.level -= 2;
    }
    c->sample.byte >>= 1;
    if (--c->sample.bits) return;
    c->sample.bits = 8;
    c->sample.byte = c->sample.next;
    c->sample.silent = !c->sample.full;
    c->sample.full = false;
}

static void frame_cycle(Chip *c) {
    const uint16_t *quarter = CONSOLES[c->pal].quarter;
    const unsigned last = quarter[c->five ? 4 : 3], at = ++c->frame;
    if (at == quarter[0] || at == quarter[1] || at == quarter[2] || at == last) quarter_step(c);
    if (at == quarter[1] || at == last) half_step(c);
    if (at > last) c->frame = 0;
}

static int level(const ChipVoice *v) { return !v->length ? 0 : v->reg[TONE] & STEADY ? v->reg[TONE] & 15 : v->level; }

/* They run at half the speed. */
static void square_cycle(const Chip *c, ChipVoice *v) {
    if (!c->odd) return;
    if (v->timer) v->timer--;
    else v->timer = v->period, v->phase = (v->phase + 1) & 7;
}

static float cycle(Chip *c, const Rom *rom) {
    sample_cycle(c, rom);
    frame_cycle(c);
    c->odd = !c->odd;
    int squares = 0;
    for (int i = SQUARE_1; i <= SQUARE_2; i++) {
        ChipVoice *v = &c->voice[i];
        square_cycle(c, v);
        if (WAVES[v->reg[TONE] >> 6][v->phase] && v->period >= 8 && (v->reg[SWEEP] & 8 || sweep_to(v, i) < 0x800)) squares += level(v);
    }
    int more = 0;
    for (int i = 0; i < 2; i++) {
        ChipVoice *v = &c->more[i];
        square_cycle(c, v);
        if (WAVES[v->reg[TONE] >> 6][v->phase]) more += v->reg[TONE] & 15;
    }
    ChipVoice *t = &c->voice[TRIANGLE], *n = &c->voice[NOISE];
    if (t->timer) {
        t->timer--;
    } else {
        t->timer = t->period;
        if (t->length && t->linear && t->period > 1) t->phase = (t->phase + 1) & 31; /* shorter ones can't be heard */
    }
    if (n->timer) {
        n->timer--;
    } else {
        n->timer = n->period - 1;
        const int bit = (c->noise ^ c->noise >> (n->reg[LOW] & SHORT_NOISE ? 6 : 1)) & 1;
        c->noise = (uint16_t)(c->noise >> 1 | bit << 14);
    }
    const int triangle = t->phase < 16 ? 15 - t->phase : t->phase - 16;
    /* The MMC5's come out upside down. */
    return c->square_mix[squares] - c->square_mix[more] + c->other_mix[3 * triangle + (c->noise & 1 ? 0 : 2 * level(n)) + c->sample.level];
}

/* The console's output lets no steady level through. */
static float high_pass(Chip *c, int which, float in, float keep) {
    const float out = keep * (c->high_out[which] + in - c->high_in[which]);
    c->high_in[which] = in;
    return c->high_out[which] = out;
}

static float filtered(Chip *c) {
    float sum = 0;
    for (unsigned i = 0; i < TAPS; i++) sum += c->filter[i] * c->past[(c->past_at + i) % TAPS];
    /* The console's own filters, at 90, 440 and 14000 Hz. */
    return c->low += 0.76f * (high_pass(c, 1, high_pass(c, 0, sum, 0.98836f), 0.94555f) - c->low);
}

int chip_step(Chip *c, const Rom *rom, float *out) {
    const unsigned clock = (unsigned)CONSOLES[c->pal].clock;
    int made = 0;
    for (c->due += CONSOLES[c->pal].step; c->due >= 1; c->due--) {
        c->sum += cycle(c, rom);
        c->sum_count++;
        c->part += CHIP_RATE * FINER;
        if (c->part < clock) continue;
        c->part -= clock;
        c->past[c->past_at] = c->sum / (float)c->sum_count;
        c->past_at = (c->past_at + 1) % TAPS;
        c->sum = 0;
        c->sum_count = 0;
        if (++c->past_count % FINER == 0 && made < CHIP_ROOM) out[made++] = filtered(c);
    }
    return made;
}
