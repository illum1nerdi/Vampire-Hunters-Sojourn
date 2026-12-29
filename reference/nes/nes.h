/* The console the original game runs on: everything it does, without a window, a sound card or a
 * controller. The game's code is translated to C (tools/recomp.py); this does what the code asks
 * of the hardware. Plain C with no platform code. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apu.h"
#include "disk.h"
#include "ppu.h"
#include "game/rom.h"

enum { NES_RIGHT = 0x01, NES_LEFT = 0x02, NES_DOWN = 0x04, NES_UP = 0x08, NES_START = 0x10, NES_SELECT = 0x20, NES_B = 0x40, NES_A = 0x80 };

typedef struct {
    uint8_t a, x, y, s;
    uint8_t n, z;       /* the last result: negative if bit 7 of n is set, zero if z is 0 */
    uint8_t c, v, i, d; /* 0 or 1 */
    uint16_t pc;
    uint64_t cycles;
    uint64_t event;     /* when the hardware wants attention; 0 for at once */
} Cpu;

/* The chip in the cartridge that switches banks: an MMC1. */
typedef struct {
    uint8_t shift, count, control, chr[2], prg;
    uint64_t written; /* it misses the second of two writes in a row */
} Mapper;

typedef struct Nes Nes;
typedef void (*BankCode)(Nes *);

/* No pointers but to the ROM and code, which the same game always has, so a copy is a saved state.
 * With a disk that needs a copy of the disk as well, and nes_use_disk to join the two. */
struct Nes {
    Cpu cpu;
    uint8_t ram[0x800];
    Ppu ppu;
    Apu apu;
    Mapper mapper;
    const Rom *rom;         /* NULL with a disk */
    Disk *disk;             /* NULL with a cartridge */
    const uint8_t *prg[2];  /* the banks at $8000 and $C000 */
    int bank[2];
    const BankCode *code;   /* translated, one function a bank; NULL if there is none for this ROM */
    uint8_t buttons, pad_shift, pad_strobe;
    uint8_t bus;            /* what was last on it, which is what reads of nothing give */
    uint64_t interpreted;   /* instructions that were not translated */
    bool jammed;            /* on an instruction that stops the processor */
};

/* Turns it on with a cartridge in. */
void nes_start(Nes *nes, const Rom *rom);

/* Turns it on with the Famicom Disk System. The disk's code changes all the time, so it is interpreted. */
void nes_start_disk(Nes *nes, Disk *disk);
void nes_use_disk(Nes *nes, Disk *disk);

/* The reset button. */
void nes_reset(Nes *nes);

/* Runs until the next picture is complete. It is then in nes->ppu.picture, and the sound of that
 * time waits in the sound chip for apu_take. */
void nes_frame(Nes *nes, uint8_t buttons);

/* Pictures a second: about 60.1, or 50.0 in Europe. */
double nes_rate(const Nes *nes);

/* For the processor: reads and writes of anything but RAM. When is the cycle it happens. */
uint8_t nes_read(Nes *nes, uint16_t address, uint64_t when);
void nes_write(Nes *nes, uint16_t address, uint8_t value, uint64_t when);

/* Runs one instruction the slow way, from the ROM. */
void interpret(Nes *nes);

/* For finding what the translation missed: called with each instruction it interprets. */
extern void (*nes_missed)(int bank, uint16_t address);
