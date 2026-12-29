/* Runs the game without a window, from a list of button presses, for the checks and for looking.
 *
 * usage: play ROM [options]
 *        play DISK --bios FILE [options]   the Japanese release; FILE is the Disk System's start program
 *   --input FILE      lines of "FRAME BUTTONS", such as "300 START" or "310 -"; held until the next
 *   --frames N        how many pictures (600)
 *   --side N SIDE     from picture N on this side of the disk is in the drive: 0, 1, or - for none.
 *                     It starts with 0
 *   --memory FILE     writes the disk's memory, $6000 to $DFFF, and its patterns after the last picture
 *   --shot N FILE     saves picture N as a .bmp; may be given again
 *   --ram FILE        writes the 2 KB of RAM after each picture
 *   --log FILE        writes RAM, sprites, the scene's tiles, colors and the picture, each picture
 *   --sound FILE      writes the sound: 32-bit floats, 48000 a second
 *   --missed FILE     adds the code that was not translated, for seeds/
 *   --poke A B AT V   holds the byte of RAM at hexadecimal AT at hexadecimal V from picture A to B
 *   --patch FILE      changes the ROM first: lines of "BANK ADDRESS VALUE", all hexadecimal
 *   --interpret       runs from the ROM instead of the translated code
 *   --against         runs both ways side by side, and stops where they differ
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diskfile.h"
#include "nes/nes.h"
#include "platform/colors.h"
#include "platform/romfile.h"

enum { MOST_SHOTS = 256, MOST_SIDE_CHANGES = 16, MOST_POKES = 32, MOST_LINES = 65536 };

static uint8_t missed[8][0x4000];

static void note_missed(int bank, uint16_t address) { missed[bank][address & 0x3FFF] = address >= 0xC000 ? 2 : 1; }

static void put32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> i * 8);
}

static void save_picture(const char *path, const Ppu *ppu) {
    uint8_t head[54] = { 'B', 'M' };
    put32(head + 2, sizeof head + PICTURE_W * PICTURE_H * 4);
    put32(head + 10, sizeof head);
    put32(head + 14, 40);
    put32(head + 18, PICTURE_W);
    put32(head + 22, (uint32_t)-PICTURE_H); /* from the top */
    head[26] = 1, head[28] = 32;
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fwrite(head, 1, sizeof head, file);
    for (int i = 0; i < PICTURE_W * PICTURE_H; i++) {
        uint8_t dot[4];
        put32(dot, nes_color[ppu->picture[i / PICTURE_W][i % PICTURE_W]]);
        fwrite(dot, 1, 4, file);
    }
    fclose(file);
}

static uint8_t read_buttons(const char *text) {
    static const char *const names[] = { "RIGHT", "LEFT", "DOWN", "UP", "START", "SELECT", "B", "A" };
    uint8_t buttons = 0;
    char copy[64];
    snprintf(copy, sizeof copy, "%s", text);
    for (char *name = strtok(copy, "+"); name; name = strtok(NULL, "+"))
        for (int i = 0; i < 8; i++)
            if (strcmp(name, names[i]) == 0) buttons |= (uint8_t)(1 << i);
    return buttons;
}

static bool patch_rom(Rom *rom, const char *path) {
    FILE *file = fopen(path, "r");
    unsigned bank, at, value;
    if (!file) return false;
    while (fscanf(file, "%x %x %x", &bank, &at, &value) == 3) rom->prg[(bank & 7) * 0x4000 + (at & 0x3FFF)] = (uint8_t)value;
    fclose(file);
    return true;
}

static bool same(const Nes *a, const Nes *b) {
    return a->cpu.cycles == b->cpu.cycles && a->cpu.pc == b->cpu.pc && a->cpu.a == b->cpu.a && a->cpu.x == b->cpu.x && a->cpu.y == b->cpu.y
        && a->cpu.s == b->cpu.s && (a->cpu.n & 0x80) == (b->cpu.n & 0x80) && !a->cpu.z == !b->cpu.z && a->cpu.c == b->cpu.c && a->cpu.v == b->cpu.v
        && memcmp(a->ram, b->ram, sizeof a->ram) == 0 && memcmp(a->bank, b->bank, sizeof a->bank) == 0 && memcmp(a->ppu.names, b->ppu.names, sizeof a->ppu.names) == 0
        && memcmp(a->ppu.oam, b->ppu.oam, sizeof a->ppu.oam) == 0 && memcmp(a->ppu.picture, b->ppu.picture, sizeof a->ppu.picture) == 0
        && a->apu.made == b->apu.made && memcmp(a->apu.out, b->apu.out, a->apu.made * sizeof(float)) == 0;
}

int main(int argc, char **argv) {
    static Rom rom;
    static Nes nes, other;
    static struct { int frame; uint8_t buttons; } input[MOST_LINES];
    struct { int frame; const char *path; } shot[MOST_SHOTS];
    struct { int from, to; unsigned at, value; } poke[MOST_POKES];
    int lines = 0, shots = 0, pokes = 0, frames = 600;
    bool interpret_all = false, against = false;
    const char *missed_path = NULL, *error = NULL;
    FILE *ram = NULL, *sound = NULL, *log = NULL;
    static Disk disk, other_disk;
    struct { int frame, side; } turn[MOST_SIDE_CHANGES];
    const char *bios = NULL, *memory_path = NULL;
    int turns = 0;
    for (int i = 2; i + 1 < argc; i++)
        if (strcmp(argv[i], "--bios") == 0) bios = argv[i + 1];
    if (argc < 2 || !(bios ? diskfile_load(&disk, argv[1], bios, &error) : romfile_find(&rom, argv[1], &error))) {
        fprintf(stderr, "%s\n", error ? error : "usage: play ROM [options]");
        return 2;
    }
    for (int i = 2; i < argc; i++) {
        const char *what = argv[i], *value = i + 1 < argc ? argv[i + 1] : "";
        if (strcmp(what, "--interpret") == 0) interpret_all = true;
        else if (strcmp(what, "--against") == 0) against = true;
        else if (strcmp(what, "--bios") == 0) i++;
        else if (strcmp(what, "--memory") == 0) memory_path = value, i++;
        else if (strcmp(what, "--side") == 0 && i + 2 < argc && turns < MOST_SIDE_CHANGES) {
            turn[turns].frame = atoi(value), turn[turns++].side = argv[i + 2][0] == '-' ? -1 : argv[i + 2][0] & 1;
            i += 2;
        } else if (strcmp(what, "--frames") == 0) frames = atoi(value), i++;
        else if (strcmp(what, "--ram") == 0) ram = fopen(value, "wb"), i++;
        else if (strcmp(what, "--log") == 0) log = fopen(value, "wb"), i++;
        else if (strcmp(what, "--sound") == 0) sound = fopen(value, "wb"), i++;
        else if (strcmp(what, "--missed") == 0) missed_path = value, i++;
        else if (strcmp(what, "--shot") == 0 && i + 2 < argc && shots < MOST_SHOTS) shot[shots].frame = atoi(value), shot[shots++].path = argv[i + 2], i += 2;
        else if (strcmp(what, "--poke") == 0 && i + 4 < argc && pokes < MOST_POKES) {
            poke[pokes].from = atoi(value), poke[pokes].to = atoi(argv[i + 2]);
            poke[pokes].at = strtoul(argv[i + 3], NULL, 16) & 0x7FF, poke[pokes++].value = strtoul(argv[i + 4], NULL, 16);
            i += 4;
        } else if (strcmp(what, "--patch") == 0) {
            if (!patch_rom(&rom, value)) return fprintf(stderr, "no file %s\n", value), 2;
            i++;
        } else if (strcmp(what, "--input") == 0) {
            FILE *file = fopen(value, "r");
            char buttons[64];
            while (file && lines < MOST_LINES && fscanf(file, "%d %63s", &input[lines].frame, buttons) == 2) input[lines++].buttons = read_buttons(buttons);
            if (!file) return fprintf(stderr, "no file %s\n", value), 2;
            fclose(file);
            i++;
        } else return fprintf(stderr, "what is %s?\n", what), 2;
    }
    nes_missed = note_missed;
    if (bios) nes_start_disk(&nes, &disk);
    else nes_start(&nes, &rom);
    if (interpret_all) nes.code = NULL;
    if (against && bios) {
        other_disk = disk;
        nes_start_disk(&other, &other_disk);
    } else if (against) {
        nes_start(&other, &rom);
        other.code = NULL;
    }
    uint8_t held = 0;
    for (int f = 0, line = 0; f < frames; f++) {
        while (line < lines && input[line].frame <= f) held = input[line++].buttons;
        for (int i = 0; i < pokes; i++)
            if (f >= poke[i].from && f <= poke[i].to) nes.ram[poke[i].at] = other.ram[poke[i].at] = (uint8_t)poke[i].value;
        for (int i = 0; i < turns; i++)
            if (turn[i].frame == f) disk.side = other_disk.side = turn[i].side;
        nes_frame(&nes, held);
        if (against) {
            nes_frame(&other, held);
            if (!same(&nes, &other)) {
                printf("DIFFERENT at picture %d: pc %04X, interpreted %04X\n", f, nes.cpu.pc, other.cpu.pc);
                return 1;
            }
        }
        if (nes.jammed) {
            printf("JAMMED at picture %d: pc %04X, bank %d\n", f, nes.cpu.pc, nes.bank[0]);
            return 1;
        }
        for (int i = 0; i < shots; i++)
            if (shot[i].frame == f) save_picture(shot[i].path, &nes.ppu);
        if (ram) fwrite(nes.ram, 1, sizeof nes.ram, ram);
        if (log) {
            fwrite(nes.ram, 1, sizeof nes.ram, log);
            fwrite(nes.ppu.oam, 1, sizeof nes.ppu.oam, log);
            fwrite(nes.ppu.names, 1, sizeof nes.ppu.names, log);
            fwrite(nes.ppu.palette, 1, sizeof nes.ppu.palette, log);
            fwrite(nes.ppu.picture, 1, sizeof nes.ppu.picture, log);
        }
        static float samples[APU_ROOM];
        const size_t made = apu_take(&nes.apu, samples);
        if (against) other.apu.made = 0;
        if (sound) fwrite(samples, sizeof *samples, made, sound);
    }
    printf("%s: %d pictures, %llu cycles, %llu instructions not translated%s\n", bios ? "japan" : rom.release, frames, (unsigned long long)nes.cpu.cycles,
           (unsigned long long)nes.interpreted, against ? ", same both ways" : "");
    FILE *memory = memory_path ? fopen(memory_path, "wb") : NULL;
    if (memory) {
        fwrite(disk.memory + 0x6000, 1, 0x8000, memory);
        fwrite(disk.patterns, 1, sizeof disk.patterns, memory);
        fclose(memory);
    }
    if (ram) fclose(ram);
    if (sound) fclose(sound);
    if (log) fclose(log);
    if (missed_path) {
        FILE *file = fopen(missed_path, "a");
        for (int b = 0; file && b < 8; b++)
            for (int a = 0; a < 0x4000; a++)
                if (missed[b][a]) fprintf(file, "%d:%04X\n", b, a | (missed[b][a] == 2 ? 0xC000 : 0x8000));
        if (file) fclose(file);
    }
    return 0;
}
