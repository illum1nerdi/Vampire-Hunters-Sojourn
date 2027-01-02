#include "letters.h"

#include <string.h>

#include "game.h"

uint8_t sign_of(char c) {
    if (c >= 'A' && c <= 'Z') return (uint8_t)(c - 'A' + 1);
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0' + DIGIT);
    switch (c) {
    case '.': return POINT;
    case '\'': return QUOTE;
    case ',': return COMMA;
    case '-': return DASH;
    case '!': return BANG;
    case '?': return ASKS;
    case ':': return COLON;
    default: return SPACE;
    }
}

void put_dot(Picture *out, int x, int y, uint8_t color) {
    if (x >= 0 && x < VIEW_W && y >= 0 && y < VIEW_H) out->dot[y][x] = color;
}

void put_fill(Picture *out, int x, int y, int w, int h, uint8_t color) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) put_dot(out, x + i, y + j, color);
}

/* The dots of one row of a sign. The numbers are the HUD's: the slanted 1 of the original's boxes looks like a 7. */
static uint8_t sign_row(const Sheet *s, uint8_t sign, int row) {
    enum { UPRIGHT = 111 * 32 };
    if (sign >= DIGIT && sign < DIGIT + 10) {
        const uint8_t *tile = s->rom->chr + (UPRIGHT + sign - DIGIT) * 16;
        return tile[row + 8] & (uint8_t)~tile[row];
    }
    const uint8_t *tile = s->tiles.scene + sign * 16;
    return tile[row] | tile[row + 8];
}

void put_sign(const Sheet *s, uint8_t sign, int x, int y, uint8_t color) {
    if (sign == SPACE) return;
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++)
            if (sign_row(s, sign, row) >> (7 - col) & 1) put_dot(s->out, s->x + x + col, s->y + y + row, color);
}

void put_text(const Sheet *s, const char *text, int x, int y, uint8_t color) {
    for (; *text; text++, x += 8) put_sign(s, sign_of(*text), x, y, color);
}

void put_art(const Sheet *s, const char *const *art, int rows, int x, int y, const uint8_t colors[4]) {
    for (int j = 0; j < rows; j++)
        for (int i = 0; art[j][i]; i++)
            if (art[j][i] != '.') put_dot(s->out, s->x + x + i, s->y + y + j, colors[art[j][i] - '1']);
}

void put_line(const Sheet *s, int y, int w) {
    enum { ACROSS = 0x48 };
    for (int x = 8; x < w - 8; x += 8) picture_tile(s->out, s->tiles.scene + ACROSS * 16, s->frame, (Flip){ false, false }, s->x + x, s->y + y);
}

void put_frame(const Sheet *s, int w, int h, const char *name) {
    enum { TOP_LEFT = 0x47, TOP_RIGHT = 0x49, UPRIGHT = 0x4A, LOW_LEFT = 0x4B, LOW_RIGHT = 0x4C, NAME = 24 };
    static const Flip none;
    const int right = s->x + w - 8, low = s->y + h - 8;
    put_fill(s->out, s->x, s->y, w, h, BLACK);
    put_line(s, 0, w);
    put_line(s, h - 8, w);
    for (int y = s->y + 8; y < low; y += 8) {
        picture_tile(s->out, s->tiles.scene + UPRIGHT * 16, s->frame, none, s->x, y);
        picture_tile(s->out, s->tiles.scene + UPRIGHT * 16, s->frame, none, right, y);
    }
    picture_tile(s->out, s->tiles.scene + TOP_LEFT * 16, s->frame, none, s->x, s->y);
    picture_tile(s->out, s->tiles.scene + TOP_RIGHT * 16, s->frame, none, right, s->y);
    picture_tile(s->out, s->tiles.scene + LOW_LEFT * 16, s->frame, none, s->x, low);
    picture_tile(s->out, s->tiles.scene + LOW_RIGHT * 16, s->frame, none, right, low);
    if (!name) return;
    put_fill(s->out, s->x + NAME - 8, s->y, (int)strlen(name) * 8 + 16, 8, BLACK);
    put_text(s, name, NAME, 0, s->frame[3]);
}

uint8_t lower_button(uint8_t whip) { return !whip ? 0 : whip == BUTTON_SQUARE ? BUTTON_CROSS : whip == 'Y' ? 'B' : 'A'; }
uint8_t right_button(uint8_t whip) { return !whip ? BUTTON_KEY_X : whip == BUTTON_SQUARE ? BUTTON_CIRCLE : whip == 'Y' ? 'A' : whip == 'B' ? 'X' : 'B'; }
uint8_t upper_button(uint8_t whip) { return whip == BUTTON_SQUARE ? BUTTON_TRIANGLE : whip == 'Y' ? 'X' : 'Y'; }

void put_button(const Sheet *s, uint8_t name, int x, int y) {
    static const struct { uint8_t name; const char *row[5]; } FACES[] = {
        { 0, { ".111.", "...1.", "..1..", ".1...", ".111." } },
        { BUTTON_KEY_X, { ".1.1.", ".1.1.", "..1..", ".1.1.", ".1.1." } },
        { 'X', { ".1.1.", ".1.1.", "..1..", ".1.1.", ".1.1." } },
        { 'Y', { ".1.1.", ".1.1.", "..1..", "..1..", "..1.." } },
        { 'A', { "..1..", ".1.1.", ".111.", ".1.1.", ".1.1." } },
        { 'B', { ".11..", ".1.1.", ".11..", ".1.1.", ".11.." } },
        { BUTTON_TRIANGLE, { "..1..", ".1.1.", ".1.1.", "1...1", "11111" } },
        { BUTTON_CROSS, { "1...1", ".1.1.", "..1..", ".1.1.", "1...1" } },
        { BUTTON_CIRCLE, { ".111.", "1...1", "1...1", "1...1", ".111." } },
        { BUTTON_SQUARE, { "11111", "1...1", "1...1", "1...1", "11111" } },
    };
    static const uint8_t white[4] = { 0x20, 0x20, 0x20, 0x20 };
    size_t at = 0;
    for (size_t i = 0; i < sizeof FACES / sizeof *FACES; i++)
        if (FACES[i].name == name) at = i;
    put_fill(s->out, s->x + x, s->y + y, 8, 8, 0x16);
    if (at > 1) /* a key has corners */
        for (int i = 0; i < 4; i++) put_dot(s->out, s->x + x + (i & 1) * 7, s->y + y + (i >> 1) * 7, BLACK);
    put_art(s, FACES[at].row, 5, x + 1, y + 1, white);
}
