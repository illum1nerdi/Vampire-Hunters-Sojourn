/* The original game's ROM image, from the player's own file. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ROM_PRG_SIZE = 0x20000, ROM_CHR_SIZE = 0x20000, ROM_HEADER = 16, ROM_IMAGE_SIZE = ROM_HEADER + ROM_PRG_SIZE + ROM_CHR_SIZE };

typedef struct {
    const char *release; /* "usa" or "europe" */
    bool pal;            /* made for the slower consoles of Europe */
    uint8_t prg[ROM_PRG_SIZE], chr[ROM_CHR_SIZE];
} Rom;

/* Takes an image with its 16-byte header. False if it is no release we know; the error then says why. */
bool rom_load(Rom *rom, const uint8_t *image, size_t size, const char **error);

/* Bank 7 is always there from C000 on; the others are at 8000 to BFFF. */
enum { FIXED_BANK = 7 };

/* A byte or little-endian word at an address of the original's. Below 8000 is no ROM: 0. */
uint8_t rom_byte(const Rom *rom, int bank, unsigned address);
unsigned rom_word(const Rom *rom, int bank, unsigned address);

/* Where this release has what the USA release has at an address. Only for addresses written in
 * our code; those read from the ROM are right already. */
unsigned rom_place(const Rom *rom, unsigned usa);
