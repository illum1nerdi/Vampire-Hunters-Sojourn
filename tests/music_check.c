/* Checks the arranged music. Each tune must be as long as the original's piece and go on at the
 * same place, so that both keep the same time. Then it plays them with effects, fades and switches
 * back and forth, and listens to what comes out. It opens no sound card.
 *
 * usage: music_check ROM           checks all; tells what is wrong and returns 1
 *        music_check ROM ID STEPS [ASKED EVERY] [original]
 *                                  writes the sound to standard output: 32-bit floats, 48000 a
 *                                  second; with an effect every so many steps, or only the original's music */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/band.h"
#include "game/chip.h"
#include "platform/romfile.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static Rom rom;
static Sound sound;
static Chip chip;
static Band band;
static int bad;

static void complain(const char *what, int id, int step) {
    printf("music %02X, step %d: %s\n", id, step, what);
    bad++;
}

static void to_chip(void) {
    for (int i = 0; i < sound.count; i++) chip_write(&chip, sound.writes[i].reg, sound.writes[i].value);
}

static void begin(bool arranged) {
    chip_start(&chip, rom.pal);
    sound_start(&sound);
    to_chip();
    band.playing = NULL;
    band.level = 0;
    sound.arranged = sound.was_arranged = arranged;
}

/* Returns how loud the step was. */
static double step(const uint8_t *asked, int count, float *out, int *made) {
    static float own[CHIP_ROOM];
    float *to = out ? out : own;
    double sum = 0;
    sound_step(&sound, &rom, asked, count, chip_sample_plays(&chip));
    band_step(&band, &sound);
    chip_samples(&chip, band_samples(&band, &sound));
    to_chip();
    const int n = chip_step(&chip, &rom, to);
    if (made) *made = n;
    for (int i = 0; i < n; i++) sum += to[i] * to[i];
    return sqrt(sum / n);
}

/* The original's place in its piece: where its voices read, and how long until they go on. */
typedef struct { uint16_t at, back; uint8_t left, times; } Place;
static Place place(int voice) {
    const SoundVoice *v = &sound.voice[voice];
    Place p = { 0 };
    if (v->id) p = (Place){ v->at, v->called ? v->back : 0, v->left, v->times };
    return p;
}

/* Where the tune starts over, the original's piece must be where it was at the same step before.
 * Its drums may open in another way the first time, so they are compared a round later. */
static void check_length(const Tune *tune, const Arrangement *a) {
    enum { VOICES = 4 };
    static const uint8_t VOICE[VOICES] = { CHANNEL_SQUARE_1, CHANNEL_SQUARE_2, CHANNEL_TRIANGLE, CHANNEL_DRUMS };
    const int span = a->steps - a->loop;
    begin(true);
    if (a->loop < 0) {
        for (int i = 0; i < a->steps; i++) step(&tune->id, i == 0, NULL, NULL);
        if (!sound.voice[CHANNEL_SQUARE_2].id) complain("the original's ended before", tune->id, a->steps);
        step(NULL, 0, NULL, NULL);
        if (sound.voice[CHANNEL_SQUARE_2].id) complain("the original's goes on", tune->id, a->steps);
        return;
    }
    Place first[VOICES] = { 0 };
    for (int i = 0; i <= a->steps + span; i++) {
        step(&tune->id, i == 0, NULL, NULL);
        for (int k = 0; k < VOICES; k++) {
            const int from = VOICE[k] == CHANNEL_DRUMS ? a->steps : a->loop;
            const Place now = place(VOICE[k]);
            if (i == from) first[k] = now;
            if (i == from + span && memcmp(&first[k], &now, sizeof now) != 0) complain("the original's is elsewhere", tune->id, i);
        }
    }
}

/* The chip as it is after a while, but for what only the wave's place tells. */
static bool same_registers(const Chip *a, const Chip *b) {
    for (int i = 0; i < 4; i++)
        if (memcmp(a->voice[i].reg, b->voice[i].reg, 4) != 0) return false;
    return memcmp(a->more[0].reg, b->more[0].reg, 4) == 0 && memcmp(a->more[1].reg, b->more[1].reg, 4) == 0;
}

/* After an effect, or a turn with the original's music, all must be as if nothing had been. */
static void check_return(const Tune *tune, uint8_t asked, bool toggles) {
    enum { BEFORE = 200, AFTER = 420, END = 700 };
    static Chip plain[END];
    for (int round = 0; round < 2; round++) {
        begin(true);
        for (int i = 0; i < END; i++) {
            const uint8_t both[1] = { i == 0 ? tune->id : asked };
            sound.arranged = !(round && toggles && i >= BEFORE && i < AFTER);
            step(both, i == 0 || (round && !toggles && i == BEFORE), NULL, NULL);
            if (sound.count > 80) complain("too many writes", tune->id, i);
            if (round && !sound.arranged && (chip.more[0].reg[0] & 15 || chip.more[1].reg[0] & 15)) complain("the MMC5 plays in the original's music", tune->id, i);
            if (!round) plain[i] = chip;
        }
        /* Sweep registers are the effect's; everything else is back. */
        if (round && band.playing && !same_registers(&plain[END - 1], &chip)) complain(toggles ? "a switch leaves its traces" : "an effect leaves its traces", tune->id, asked);
    }
}

static void check_fade(const Tune *tune, uint8_t asked) {
    enum { BEFORE = 150, LONGEST = 64 * 4 + 2, SETTLES = 20 };
    begin(true);
    for (int i = 0; i < BEFORE; i++) step(&tune->id, i == 0, NULL, NULL);
    for (int i = 0; i < LONGEST; i++) step(&asked, i == 0, NULL, NULL);
    for (int i = 0; i < SETTLES; i++) step(NULL, 0, NULL, NULL);
    if (step(NULL, 0, NULL, NULL) > 0.0005 || chip_sample_plays(&chip)) complain("it still sounds after its end", tune->id, asked);
}

static int write_out(int argc, char **argv) {
    static float out[CHIP_ROOM];
    const uint8_t id = (uint8_t)strtol(argv[2], NULL, 16), asked = argc > 5 ? (uint8_t)strtol(argv[4], NULL, 16) : 0;
    const int steps = atoi(argv[3]), every = argc > 5 ? atoi(argv[5]) : 0;
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    enum { RISE = 60 };
    begin(strcmp(argv[argc - 1], "original") != 0);
    for (int i = 0; i < RISE; i++) step(NULL, 0, NULL, NULL);
    for (int i = 0; i < steps; i++) {
        int made;
        const uint8_t both = i == 0 ? id : asked;
        step(&both, i == 0 || (every && i % every == 0), out, &made);
        fwrite(out, sizeof *out, (size_t)made, stdout);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *error = NULL;
    if (argc < 2 || argc == 3 || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: music_check ROM [ID STEPS [ASKED EVERY] [original]]");
        return 2;
    }
    if (!band_open(&band, &rom)) return 2;
    if (argc > 3) return write_out(argc, argv);
    for (int i = 0; i < TUNES; i++) {
        check_length(&tunes[i], &band.tune[i]);
        check_return(&tunes[i], SOUND_WHIP, false);
        check_return(&tunes[i], SOUND_SLAIN, false);
        check_return(&tunes[i], SOUND_HURT, false);
        check_return(&tunes[i], 0, true);
        check_fade(&tunes[i], SOUND_FADE);
        check_fade(&tunes[i], SOUND_STOP);
    }
    band_close(&band);
    printf("%d tunes, %d wrong\n", TUNES, bad);
    return bad != 0;
}
