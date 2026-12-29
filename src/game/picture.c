#include "picture.h"

#include <string.h>

void picture_clear(Picture *p, uint8_t color) { memset(p->dot, color, sizeof p->dot); }

void picture_tile(Picture *p, const uint8_t tile[16], const uint8_t colors[4], Flip flip, int x, int y) {
    for (int row = 0; row < 8; row++) {
        const int from = flip.flip_y ? 7 - row : row, py = y + row;
        if (py < 0 || py >= VIEW_H) continue;
        for (int col = 0; col < 8; col++) {
            const int bit = flip.flip_x ? col : 7 - col, px = x + col;
            const int color = (tile[from] >> bit & 1) | (tile[from + 8] >> bit & 1) << 1;
            if (color && px >= 0 && px < VIEW_W) p->dot[py][px] = colors[color];
        }
    }
}

void picture_sprite(Picture *p, Tiles tiles, const uint8_t colors[32], uint8_t number, uint8_t flags, int x, int y) {
    const uint8_t *tile = (number & 1 ? tiles.sprites : tiles.scene) + (number & 0xFE) * 16;
    const Flip flip = { flags & 0x40, flags & 0x80 };
    for (int half = 0; half < 2; half++)
        picture_tile(p, tile + 16 * (flip.flip_y ? 1 - half : half), colors + 16 + (flags & 3) * 4, flip, x, y + half * 8);
}

/* In bank 0 there is a list for each figure: how many sprites, then for each one its y, its
 * tile, its flags and its x. Bit 0 of y says that the flags are the last one's and are left
 * out. A count with bit 7 set has the places of another figure behind it, for these tiles. */
void picture_figure(Picture *p, const Rom *rom, Tiles tiles, const uint8_t colors[32], uint8_t figure, bool right, int blink, int x, int y) {
    enum { BANK = 0, FIGURES = 0xAC30, MOST = 64 };
    struct { uint8_t number, flags, x, y; } sprite[MOST];
    unsigned at = rom_word(rom, BANK, FIGURES + figure * 2u);
    uint8_t count = rom_byte(rom, BANK, at++), flags = 0;
    const bool shared = count & 0x80;
    unsigned places = at;
    count &= 0x7F;
    if (shared) {
        places = rom_word(rom, BANK, at) + 1;
        at += 2;
    }
    for (int i = 0; i < count && i < MOST; i++) {
        const uint8_t down = rom_byte(rom, BANK, places++);
        const uint8_t number = rom_byte(rom, BANK, places++);
        sprite[i].number = shared ? rom_byte(rom, BANK, at++) : number;
        if (!(down & 1)) {
            flags = rom_byte(rom, BANK, places++);
            if (blink & 3) flags = (uint8_t)((flags & 0xDC) | blink);
            if (right) flags ^= 0x40;
        }
        const uint8_t across = rom_byte(rom, BANK, places++);
        sprite[i].flags = flags;
        sprite[i].y = (uint8_t)(y + ((down >> 1) | (down & 0x80)));
        sprite[i].x = (uint8_t)(x + (right ? -(across + 8) : across));
    }
    /* The first is in front. The console shows sprites a line lower than it is told. */
    for (int i = (count < MOST ? count : MOST) - 1; i >= 0; i--)
        picture_sprite(p, tiles, colors, sprite[i].number, sprite[i].flags, sprite[i].x, sprite[i].y + 1);
}
