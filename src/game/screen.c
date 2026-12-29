#include "screen.h"

enum { BANK = 4, PAGES = 0x2000, COLORS = 0x3F00, PAGE = 0x400, BLOCKS = 32 * 30 };

void screen_put(Screen *s, unsigned address, uint8_t v) {
    if (address >= COLORS) s->color[address % 32] = v;
    else s->page[address / PAGE % 2][address % PAGE] = v;
}

void screen_picture(Screen *s, const Rom *rom, int picture) {
    enum { PICTURES = 0xC729, END = 0xFF, NEXT_PLACE = 0x7F, SINGLE = 0x80 };
    unsigned at = rom_word(rom, FIXED_BANK, PICTURES + (unsigned)picture * 2), to = rom_word(rom, BANK, at);
    at += 2;
    for (;;) {
        const uint8_t what = rom_byte(rom, BANK, at++);
        if (what == END) return;
        if (what == NEXT_PLACE) {
            to = rom_word(rom, BANK, at);
            at += 2;
        } else if (what & SINGLE) {
            for (int i = what & 0x7F; i; i--) screen_put(s, to++, rom_byte(rom, BANK, at++));
        } else {
            const uint8_t tile = rom_byte(rom, BANK, at++);
            for (int i = what; i; i--) screen_put(s, to++, tile);
        }
    }
}

void screen_text(Screen *s, const Rom *rom, uint8_t text) {
    enum { TEXTS = 0xC895, NEXT_PLACE = 0xFD };
    unsigned at = rom_word(rom, FIXED_BANK, TEXTS + text * 2u);
    uint8_t sign;
    do {
        unsigned to = (unsigned)rom_byte(rom, BANK, at) << 8 | rom_byte(rom, BANK, at + 1);
        at += 2;
        while ((sign = rom_byte(rom, BANK, at++)) < NEXT_PLACE) screen_put(s, to++, sign);
    } while (sign == NEXT_PLACE); /* after any other there is no more */
}

Tiles screen_tiles(const Screen *s, const Rom *rom) {
    enum { SIZE = 0x1000 };
    return (Tiles){ rom->chr + s->tiles * SIZE, rom->chr + s->sprites * SIZE };
}

void screen_draw(const Screen *s, const Rom *rom, int x, Picture *out) {
    static const Flip none;
    const Tiles tiles = screen_tiles(s, rom);
    picture_clear(out, s->color[0]);
    for (int row = 0; row < 30; row++) {
        for (int i = 0; i <= 32; i++) {
            const int col = (x / 8 + i) % 64;
            const uint8_t *page = s->page[col / 32];
            const int palette = page[BLOCKS + row / 4 * 8 + col % 32 / 4] >> (row / 2 % 2 * 4 + col / 2 % 2 * 2) & 3;
            picture_tile(out, tiles.scene + page[row * 32 + col % 32] * 16, s->color + palette * 4, none, i * 8 - x % 8, row * 8);
        }
    }
}
