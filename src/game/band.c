#include "band.h"

#include <string.h>

#include "chip.h"

enum { TONE, SWEEP, LOW, HIGH };
enum { TRIANGLE = 0x08, NOISE = 0x0C, SAMPLE = 0x10, SAMPLE_LEVEL, SAMPLE_AT, SAMPLE_SIZE, SWITCHES = 0x15 };
enum { NOISE_CHANNEL = SQUARES, TRIANGLE_CHANNEL, ALL_STALE = 0x3F };
enum { SILENT = 0x30, NO_SWEEP = 0x7F, LONG = 0x08, WITHOUT_SAMPLES = 0x0F, WITH_SAMPLES = 0x1F, MIDDLE = 56 };
static const uint8_t FIRST_REGISTER[SQUARES] = { 0x00, 0x04, CHIP_MORE, CHIP_MORE + 4 };

bool band_open(Band *b, const Rom *rom) {
    memset(b, 0, sizeof *b);
    for (int i = 0; i < TUNES; i++) {
        if (arrange(&b->tune[i], &tunes[i], rom)) continue;
        band_close(b);
        return false;
    }
    return true;
}

void band_close(Band *b) {
    for (int i = 0; i < TUNES; i++) arrange_free(&b->tune[i]);
    b->playing = NULL;
}

/* The tune that plays now, if it hasn't ended, and its step. */
static const Arrangement *now(const Band *b, const Sound *s, int *step) {
    if (!s->arranged || !s->music || s->music_step < 0) return NULL;
    for (int i = 0; i < TUNES; i++) {
        const Arrangement *a = &b->tune[i];
        if (tunes[i].id != s->music) continue;
        *step = s->music_step;
        if (*step < a->steps) return a;
        if (a->loop < 0) return NULL;
        *step = a->loop + (*step - a->loop) % (a->steps - a->loop);
        return a;
    }
    return NULL;
}

static void put(Band *b, Sound *s, int reg, uint8_t value) {
    b->told[reg] = value;
    sound_put(s, reg, value);
}
static void put_new(Band *b, Sound *s, int reg, uint8_t value, bool stale) {
    if (stale || b->told[reg] != value) put(b, s, reg, value);
}

/* An effect has the channel, or a jingle. */
static bool taken(const Sound *s, int channel) {
    if (channel == 0) return s->voice[CHANNEL_EFFECT].id;
    if (channel == 1) return s->voice[CHANNEL_SQUARE_2].id && !sound_is_music(s->voice[CHANNEL_SQUARE_2].id);
    return channel == NOISE_CHANNEL && s->voice[CHANNEL_NOISE].id;
}

static bool take_stale(Band *b, int channel) {
    const bool stale = b->stale >> channel & 1;
    b->stale &= (uint8_t)~(1 << channel);
    return stale;
}

/* The fuller music would drown the effects, so it steps back while one sounds: the tune, which
 * is on the second square, a little and the others more. */
static int steps_back(const Sound *s, int c) {
    enum { TUNE_BY = 2, BY = 3 };
    if (!s->voice[CHANNEL_EFFECT].id && !s->voice[CHANNEL_NOISE].id && !s->sample) return 0;
    return c == 1 ? TUNE_BY : BY;
}

/* As the original: a sound gets no softer than 1. */
static uint8_t softer(uint8_t tone, int by) {
    const int volume = tone & 15, left = volume - by;
    return (uint8_t)((tone & 0xF0) | (!volume ? 0 : left > 0 ? left : 1));
}

static void play_square(Band *b, Sound *s, const ArrangedStep *step, int c) {
    const int first = FIRST_REGISTER[c];
    if (taken(s, c)) {
        b->stale |= (uint8_t)(1 << c);
        return;
    }
    const bool stale = take_stale(b, c);
    if (stale && c < 2) put(b, s, first + SWEEP, NO_SWEEP);
    put_new(b, s, first + TONE, softer(step->tone[c], s->fade + steps_back(s, c)), stale);
    put_new(b, s, first + LOW, (uint8_t)step->period[c], stale);
    /* This one starts the wave anew. */
    put_new(b, s, first + HIGH, (uint8_t)(step->period[c] >> 8 | LONG), stale || step->anew >> c & 1);
}

static void play_triangle(Band *b, Sound *s, uint16_t period) {
    enum { ON = 0xFF, OFF = 0x80 };
    const bool was_off = take_stale(b, TRIANGLE_CHANNEL) || b->told[TRIANGLE] != ON;
    if (!period) {
        put_new(b, s, TRIANGLE, OFF, was_off && b->told[TRIANGLE] != OFF);
        return;
    }
    put_new(b, s, TRIANGLE, ON, was_off);
    put_new(b, s, TRIANGLE + LOW, (uint8_t)period, was_off);
    put_new(b, s, TRIANGLE + HIGH, (uint8_t)(period >> 8 | LONG), was_off);
}

static void play_noise(Band *b, Sound *s, uint8_t tone, uint8_t period) {
    if (taken(s, NOISE_CHANNEL)) {
        b->stale |= 1 << NOISE_CHANNEL;
        return;
    }
    const bool stale = take_stale(b, NOISE_CHANNEL);
    put_new(b, s, NOISE + TONE, tone, stale);
    put_new(b, s, NOISE + LOW, period, stale);
    if (stale) put(b, s, NOISE + HIGH, LONG);
}

static void play_sample(Band *b, Sound *s, const ArrangedStep *step) {
    if (!step->sample_size || s->sample) return;
    put(b, s, SWITCHES, WITHOUT_SAMPLES);
    put(b, s, SAMPLE, step->sample_rate);
    put(b, s, SAMPLE_AT, step->sample);
    put(b, s, SAMPLE_SIZE, step->sample_size);
    put(b, s, SAMPLE_LEVEL, b->level = MIDDLE);
    put(b, s, SWITCHES, WITH_SAMPLES);
}

/* Silences what it played and nobody else has taken over. */
static void stop(Band *b, Sound *s) {
    for (int c = 0; c < SQUARES; c++)
        if (c > 1 || (s->arranged && !taken(s, c))) put(b, s, FIRST_REGISTER[c] + TONE, SILENT);
    if (s->arranged) put(b, s, TRIANGLE, 0);
    if (!taken(s, NOISE_CHANNEL)) put(b, s, NOISE, SILENT);
    if (!s->sample) put(b, s, SWITCHES, WITHOUT_SAMPLES);
}

void band_step(Band *b, Sound *s) {
    enum { LOW_ENDS = 2, NOISE_ENDS = 3 }; /* how far the fade is then */
    int at = 0;
    const Arrangement *a = now(b, s, &at);
    if (a != b->playing || (a && s->music_step == 0)) {
        if (b->playing) stop(b, s);
        b->stale = ALL_STALE;
        b->playing = a;
    }
    /* The samples' middle level would click if it came at once. */
    if (s->arranged && !s->sample && b->level < MIDDLE) put(b, s, SAMPLE_LEVEL, ++b->level);
    if (!a) return;
    const ArrangedStep *step = &a->step[at];
    for (int c = 0; c < SQUARES; c++) play_square(b, s, step, c);
    play_triangle(b, s, s->fade < LOW_ENDS ? step->triangle : 0);
    play_noise(b, s, s->fade < NOISE_ENDS ? step->noise : SILENT, step->noise_period);
    if (s->fade < LOW_ENDS) play_sample(b, s, step);
}

const uint8_t *band_samples(const Band *b, const Sound *s) { return b->playing && !s->sample ? b->playing->samples : NULL; }
