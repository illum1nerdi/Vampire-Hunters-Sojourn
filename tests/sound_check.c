/* Plays the original's music and effects with the new game's code and with the original's own, and
 * compares what they write to the sound chip, write for write. Then the same for the two
 * imitations of the chip, by their waves. It opens no sound card.
 *
 * usage: sound_check ROM           checks all; tells what differs and returns 1
 *        sound_check ROM ID STEPS  writes the sound to standard output: 32-bit floats, 48000 a second */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/chip.h"
#include "game/sound.h"
#include "nes/nes.h"
#include "platform/romfile.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static Rom rom;
static Nes nes;
static Sound sound;
static Chip chip;
static SoundWrite heard[4096];
static int heard_count;

/* The build puts this in the place of apu_write. */
void __real_apu_write(Apu *apu, int reg, uint8_t value);
void __wrap_apu_write(Apu *apu, int reg, uint8_t value);
void __wrap_apu_write(Apu *apu, int reg, uint8_t value) {
    if (heard_count < 4096) heard[heard_count++] = (SoundWrite){ (uint8_t)reg, value };
    __real_apu_write(apu, reg, value);
}

/* Calls the original's code, from a made-up place in RAM. */
static void call(unsigned at, uint8_t a) {
    enum { FROM = 0x7F0, LONGEST = 200000 };
    nes.ram[FROM] = 0x20;
    nes.ram[FROM + 1] = (uint8_t)at;
    nes.ram[FROM + 2] = (uint8_t)(at >> 8);
    nes.cpu.pc = FROM;
    nes.cpu.a = nes.cpu.z = nes.cpu.n = a; /* the game has just loaded it */
    nes.cpu.s = 0xE0;
    for (int i = 0; nes.cpu.pc != FROM + 3; i++) {
        interpret(&nes);
        if (i == LONGEST) {
            fprintf(stderr, "the original's code is stuck at %04X\n", nes.cpu.pc);
            exit(2);
        }
    }
}

static void begin(void) {
    nes_start(&nes, &rom);
    nes.code = NULL;
    nes.cpu.i = 1;
    nes.prg[0] = rom.prg;
    nes.prg[1] = rom.prg + FIXED_BANK * 0x4000;
    nes.bank[0] = 0;
    nes.bank[1] = FIXED_BANK;
    heard_count = 0;
    nes_write(&nes, 0x4015, 0x0F, nes.cpu.cycles);
    nes_write(&nes, 0x4017, 0xC0, nes.cpu.cycles);
    call(0xA2AF, 0);
    sound_start(&sound);
}

static bool same(void) {
    return heard_count == sound.count && memcmp(heard, sound.writes, (size_t)heard_count * sizeof *heard) == 0;
}

static void show(const char *what, int id, int step) {
    printf("%s %02X differs in step %d\n  original:", what, id, step);
    for (int i = 0; i < heard_count; i++) printf(" %02X=%02X", heard[i].reg, heard[i].value);
    printf("\n  new game:");
    for (int i = 0; i < sound.count; i++) printf(" %02X=%02X", sound.writes[i].reg, sound.writes[i].value);
    printf("\n");
}

/* One step of both. */
static bool step(const uint8_t *asked, int count) {
    enum { A_STEP = 29780, FADE = 0xAA };
    const uint64_t start = nes.cpu.cycles;
    heard_count = 0;
    for (int i = 0; i < count; i++) {
        if (asked[i] == SOUND_FADE) nes.ram[FADE] = 1;
        else call(0xA29B, asked[i]);
    }
    /* The original asks the chip whether a sample still plays. */
    apu_run(&nes.apu, nes.cpu.cycles, nes.prg[1]);
    const bool plays = nes.apu.sample.left > 0;
    call(0x967D, 0);
    sound_step(&sound, &rom, asked, count, plays);
    nes.cpu.cycles = start + A_STEP;
    apu_run(&nes.apu, nes.cpu.cycles, nes.prg[1]);
    nes.apu.made = 0;
    return same();
}

/* The two chips with the same writes at the same cycles; how much of the wave differs. */
static double chips_differ(const uint8_t *asked, int steps) {
    static Apu apu;
    static float ours[CHIP_ROOM], theirs[APU_ROOM];
    double wave = 0, off = 0, due = 0;
    uint64_t cycles = 0;
    apu_start(&apu, rom.pal);
    chip_start(&chip, rom.pal);
    sound_start(&sound);
    for (int i = 0; i < steps; i++) {
        if (i) sound_step(&sound, &rom, asked + i, asked[i] != 0, chip_sample_plays(&chip));
        for (int k = 0; k < sound.count; k++) {
            __real_apu_write(&apu, sound.writes[k].reg, sound.writes[k].value);
            chip_write(&chip, sound.writes[k].reg, sound.writes[k].value);
        }
        const int made = chip_step(&chip, &rom, ours);
        due += rom.pal ? 33247.5 : 29780.5;
        const uint64_t now = (uint64_t)due;
        cycles += now;
        due -= (double)now;
        apu_run(&apu, cycles, rom.prg + FIXED_BANK * 0x4000);
        const size_t other = apu_take(&apu, theirs);
        if ((size_t)made != other) return 1;
        for (int k = 0; k < made; k++) {
            wave += theirs[k] * theirs[k];
            off += (theirs[k] - ours[k]) * (theirs[k] - ours[k]);
        }
    }
    return wave > 0 ? sqrt(off / wave) : 1;
}

static int write_out(int id, int steps) {
    static float out[CHIP_ROOM];
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    const uint8_t asked = (uint8_t)id;
    chip_start(&chip, rom.pal);
    sound_start(&sound);
    for (int i = 0; i < steps; i++) {
        if (i) sound_step(&sound, &rom, &asked, i == 1, chip_sample_plays(&chip));
        for (int k = 0; k < sound.count; k++) chip_write(&chip, sound.writes[k].reg, sound.writes[k].value);
        fwrite(out, sizeof *out, (size_t)chip_step(&chip, &rom, out), stdout);
    }
    return 0;
}

int main(int argc, char **argv) {
    enum { LAST = 0x61, SHORT = 700, STEPS = 6000, TRIES = 60, TRY_STEPS = 1500, CHIP_STEPS = 8000 };
    const char *error = NULL;
    if ((argc != 2 && argc != 4) || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: sound_check ROM [ID STEPS]");
        return 2;
    }
    if (argc == 4) return write_out((int)strtol(argv[2], NULL, 16), atoi(argv[3]));

    int bad = 0;
    long steps = 0, writes = 0;
    for (int id = 0; id <= LAST; id++) {
        begin();
        if (!same()) show("the start before", id, 0), bad++;
        const uint8_t asked = (uint8_t)id;
        const int most = id >= MUSIC_TOWN_DAY && id <= MUSIC_ENDING && (id - MUSIC_TOWN_DAY) % 4 == 0 ? STEPS : SHORT;
        for (int i = 0; i < most; i++) {
            const bool ok = step(&asked, i == 0);
            steps++, writes += heard_count;
            if (ok) continue;
            show("sound", id, i);
            bad++;
            break;
        }
    }
    /* Effects over music, over each other, stops and fades, by chance. */
    for (int try = 0; try < TRIES; try++) {
        srand((unsigned)try);
        begin();
        for (int i = 0; i < TRY_STEPS; i++) {
            static const uint8_t MUSIC[] = { 0x39, 0x3D, 0x41, 0x45, 0x49, 0x4D, 0x51, 0x55, 0x59 };
            uint8_t asked[3];
            int count = 0;
            if (i == 0 || rand() % 400 == 0) asked[count++] = MUSIC[rand() % (int)sizeof MUSIC];
            if (rand() % 20 == 0) asked[count++] = (uint8_t)(1 + rand() % 0x38);
            if (rand() % 100 == 0) asked[count++] = (uint8_t)(rand() % 4 ? 0x5D + rand() % 4 : rand() % 2 ? SOUND_FADE : SOUND_STOP);
            const bool ok = step(asked, count);
            steps++, writes += heard_count;
            if (ok) continue;
            show("try", try, i);
            bad++;
            break;
        }
    }
    printf("%s: %ld steps with %ld writes, %d differences\n", rom.release, steps, writes, bad);

    static uint8_t asked[CHIP_STEPS];
    srand(1);
    for (int i = 1; i < CHIP_STEPS; i++) asked[i] = i % 1500 == 1 ? (uint8_t)(0x39 + rand() % 8 * 4) : rand() % 30 ? 0 : (uint8_t)(1 + rand() % 0x5F);
    const double off = chips_differ(asked, CHIP_STEPS);
    printf("%s: the chips' waves differ by %.4f%%\n", rom.release, off * 100);
    return bad || off > 0.001;
}
