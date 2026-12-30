#include "picture.h"

#include <string.h>

static int fifth(int v) { return (v * 31 + 127) / 255; }
Dot dot_rgb(int r, int g, int b) { return (Dot)(SNES_COLOR | fifth(r) << 10 | fifth(g) << 5 | fifth(b)); }

Dot dot_dim(Dot dot, int eighths) {
    const int r = (dot >> 10 & 31) * eighths / 8, g = (dot >> 5 & 31) * eighths / 8, b = (dot & 31) * eighths / 8;
    return (Dot)(SNES_COLOR | r << 10 | g << 5 | b);
}

static void fill(Dot *dot, size_t n, uint8_t color) {
    while (n--) *dot++ = color;
}

void picture_clear(Picture *p, uint8_t color) { fill(p->dot[0], VIEW_H * VIEW_W, color); }

void wide_take(const WidePicture *w, int left, Picture *out) {
    for (int y = 0; y < VIEW_H; y++) memcpy(out->dot[y], w->dot[y] + left, sizeof out->dot[y]);
}

void wide_put(WidePicture *w, int left, const Picture *piece) {
    for (int y = 0; y < VIEW_H; y++) memcpy(w->dot[y] + left, piece->dot[y], sizeof piece->dot[y]);
}

void wide_center(WidePicture *out, int w, const Picture *piece) {
    out->w = w;
    if (w > VIEW_W) fill(out->dot[0], VIEW_H * WIDE_W, BLACK);
    wide_put(out, (w - VIEW_W) / 2, piece);
}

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
int figure_parts(const Rom *rom, uint8_t figure, int blink, FigurePart out[FIGURE_MOST]) {
    enum { BANK = 0, FIGURES = 0xAC30 };
    unsigned at = rom_word(rom, BANK, FIGURES + figure * 2u);
    uint8_t count = rom_byte(rom, BANK, at++), flags = 0;
    const bool shared = count & 0x80;
    unsigned places = at;
    count &= 0x7F;
    if (count > FIGURE_MOST) count = FIGURE_MOST;
    if (shared) {
        places = rom_word(rom, BANK, at) + 1;
        at += 2;
    }
    for (int i = 0; i < count; i++) {
        const uint8_t down = rom_byte(rom, BANK, places++);
        const uint8_t number = rom_byte(rom, BANK, places++);
        out[i].number = shared ? rom_byte(rom, BANK, at++) : number;
        if (!(down & 1)) {
            flags = rom_byte(rom, BANK, places++);
            if (blink & 3) flags = (uint8_t)((flags & 0xDC) | blink);
        }
        out[i].flags = flags;
        out[i].y = (uint8_t)((down >> 1) | (down & 0x80));
        out[i].x = rom_byte(rom, BANK, places++);
    }
    return count;
}

int picture_sprite_dot(Tiles tiles, FigurePart part, int x, int y) {
    const uint8_t *tile = (part.number & 1 ? tiles.sprites : tiles.scene) + (part.number & 0xFE) * 16;
    const int row = part.flags & 0x80 ? 15 - y : y, bit = part.flags & 0x40 ? x : 7 - x;
    tile += (row & 8) * 2 + (row & 7);
    return (tile[0] >> bit & 1) | (tile[8] >> bit & 1) << 1;
}

FigurePart figure_part_at(const Picture *p, FigurePart part, bool right, int x, int y) {
    if (right) {
        part.flags ^= 0x40;
        part.x = (uint8_t)-(part.x + 8);
    }
    /* The console shows sprites a line lower than it is told. */
    return (FigurePart){ part.number, part.flags, (int16_t)(p->open ? x + (int8_t)part.x : (uint8_t)(x + part.x)), (uint8_t)(y + part.y) };
}

void picture_figure(Picture *p, const Rom *rom, Tiles tiles, const uint8_t colors[32], uint8_t figure, bool right, int blink, int x, int y) {
    FigurePart part[FIGURE_MOST];
    for (int i = figure_parts(rom, figure, blink, part) - 1; i >= 0; i--) { /* the first is in front */
        const FigurePart q = figure_part_at(p, part[i], right, x, y);
        picture_sprite(p, tiles, colors, q.number, q.flags, q.x, q.y + 1);
    }
}
