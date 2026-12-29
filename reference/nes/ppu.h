/* The NES's picture chip, a dot at a time. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { PICTURE_W = 256, PICTURE_H = 240 };

typedef struct {
    uint8_t control, mask, status, oam_at;
    uint8_t oam[256], names[0x800], palette[32];
    uint16_t v, t;           /* where in the scene it reads, and where the next picture starts */
    uint8_t fine_x, latch;   /* latch: the second of two writes comes next */
    uint8_t read_buffer, bus;
    int line, dot;
    uint64_t dots;           /* since it was turned on */
    uint64_t pictures;
    bool odd, pal;
    bool nmi;                /* wants to interrupt the processor */
    uint8_t mirroring;       /* the MMC1's: 0 and 1 for one screen, 2 for side by side, 3 for stacked */
    const uint8_t *chr[2];   /* two halves of its patterns */
    uint8_t *patterns;       /* where those can be written, with a disk; else NULL */
    /* The background's shift registers, and the tile that goes in next. */
    uint16_t low, high, color_low, color_high;
    uint8_t next_name, next_color, next_low, next_high;
    /* The sprites of the line. */
    int sprites;
    struct { uint8_t x, low, high, look; bool first; } sprite[8];
    uint8_t picture[PICTURE_H][PICTURE_W]; /* color numbers, 0 to 63 */
} Ppu;

void ppu_start(Ppu *ppu, bool pal);

/* Goes on until this many dots since the start. */
void ppu_run(Ppu *ppu, uint64_t dots);

/* A dot at or before the next one where a picture is complete. */
uint64_t ppu_next_picture(const Ppu *ppu);

/* The eight registers, by the low bits of their address. */
uint8_t ppu_read(Ppu *ppu, int reg);
void ppu_write(Ppu *ppu, int reg, uint8_t value);
