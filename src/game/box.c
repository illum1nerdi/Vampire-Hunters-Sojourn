#include "box.h"

enum { BOX_ROWS = 12, ROWS_CLOSING = 18, TEXT_BANK = 3, TEXTS = 0x8B82, TEXT_END = 0xFF, TEXT_LINE = 0xFE, PALETTE = 3 };

void box_open(Box *b, uint8_t text) { *b = (Box){ .state = BOX_STARTS, .text = text }; }

static unsigned text_of(const Box *b, const Rom *rom) { return rom_word(rom, TEXT_BANK, TEXTS + b->text * 2u); }

static void place(Box *b, int view_x, int view_y) {
    enum { RIGHT = 32, DOWN = 3 };
    b->col = (uint16_t)((view_x + RIGHT) / 8 & ~1);
    b->row = (uint16_t)((view_y / 8 + DOWN) & ~1);
    b->rows = 0;
}

bool box_step(Box *b, const Rom *rom, int view_x, int view_y) {
    enum { SIGN = 5, STAY = 60 };
    switch (b->state) {
    case BOX_STARTS:
        place(b, view_x, view_y);
        b->state = BOX_OPENS;
        break;
    case BOX_OPENS:
        if (b->rows < BOX_ROWS) b->rows += 2;
        else b->state = BOX_CLEARS;
        break;
    case BOX_CLEARS: b->state = BOX_BEGINS; break;
    case BOX_BEGINS:
        b->signs = b->wait = 0;
        b->state = BOX_WRITES;
        break;
    case BOX_WRITES:
        if (b->wait) {
            b->wait--;
            break;
        }
        b->wait = SIGN;
        if (rom_byte(rom, TEXT_BANK, text_of(b, rom) + b->signs) == TEXT_END) {
            b->wait = STAY;
            b->state = BOX_STAYS;
        } else b->signs++;
        break;
    case BOX_STAYS:
        if (!--b->wait) b->state = BOX_SHUTS;
        break;
    case BOX_SHUTS:
        place(b, view_x, view_y);
        b->state = BOX_CLOSES;
        break;
    case BOX_CLOSES:
        b->rows += 2;
        if (b->rows >= ROWS_CLOSING) b->state = BOX_ENDS;
        break;
    case BOX_ENDS: b->state = BOX_CLOSED; return false;
    }
    return true;
}

/* Over whatever is there: color 0 as well. */
static void put(Picture *out, const uint8_t *tile, const uint8_t colors[4], int x, int y) {
    for (int py = y; py < y + 8; py++)
        for (int px = x; px < x + 8; px++)
            if (px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) out->dot[py][px] = colors[0];
    picture_tile(out, tile, colors, (Flip){ false, false }, x, y);
}

/* The ROM has a list for each row of the box: a number of tiles, all of the next byte, or with
 * bit 7 set each with its own. */
static void draw_row(const Rom *rom, Tiles tiles, const uint8_t *colors, int row, int x, int y, Picture *out) {
    enum { BOXES = 0xF639, TEXT_BOX = 1, MOST = 32 };
    unsigned at = rom_word(rom, FIXED_BANK, rom_word(rom, FIXED_BANK, rom_place(rom, BOXES) + TEXT_BOX * 2) + (unsigned)row * 2);
    for (int col = 0; col < MOST;) {
        const uint8_t what = rom_byte(rom, FIXED_BANK, at++);
        if (what == TEXT_END) break;
        for (int i = 0; i < (what & 0x7F); i++) {
            put(out, tiles.scene + rom_byte(rom, FIXED_BANK, at) * 16, colors, x + col++ * 8, y);
            if (what & 0x80) at++;
        }
        if (!(what & 0x80)) at++;
    }
}

void box_draw(const Box *b, const Rom *rom, Tiles tiles, const uint8_t colors[32], int view_x, int view_y, Picture *out) {
    enum { INDENT = 2 };
    const uint8_t *own = colors + PALETTE * 4;
    if (b->state <= BOX_STARTS || b->state >= BOX_ENDS) return;
    const int x = b->col * 8 - view_x, y = b->row * 8 - view_y + SCENE_TOP;
    const int first = b->state == BOX_CLOSES ? b->rows : 0, end = b->state == BOX_OPENS ? b->rows : BOX_ROWS;
    for (int row = first; row < end; row++) draw_row(rom, tiles, own, row, x, y + row * 8, out);
    if (b->state < BOX_WRITES) return;
    const unsigned text = text_of(b, rom);
    for (int i = 0, col = INDENT, row = INDENT; i < b->signs; i++) {
        const uint8_t sign = rom_byte(rom, TEXT_BANK, text + (unsigned)i);
        if (sign == TEXT_LINE) {
            col = INDENT;
            row += 2;
            continue;
        }
        if (row >= first) put(out, tiles.scene + sign * 16, own, x + col * 8, y + row * 8);
        col++;
    }
}
