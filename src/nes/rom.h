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
