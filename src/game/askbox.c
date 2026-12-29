#include "askbox.h"

#include <string.h>

#include "letters.h"
#include "road.h"

/* The menus' colors. */
enum { BLUE = 0x11, DEEP = 0x01, RED = 0x15, WHITE = 0x20, GRAY = 0x10, WARNS = 0x26 };
enum { BOX_X = 16, BOX_Y = 100, BOX_W = 224, BOX_H = 128, LEFT = 28, COLS = 25, HEAD_Y = 107, RULE_Y = 118, WORDS_Y = 126, CHOICE_Y = 208, SIGN = 8 };

/* Seven rows of a sign, six or seven dots wide. A sign that isn't here shows as a question mark. */
typedef struct { char sign; uint8_t row[7]; } Letter;
static const Letter LETTERS[] = {
    { '?', { 0x1E, 0x33, 0x03, 0x06, 0x0C, 0x00, 0x0C } },
    { 'A', { 0x1E, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33 } }, { 'B', { 0x3E, 0x33, 0x33, 0x3E, 0x33, 0x33, 0x3E } },
    { 'C', { 0x1E, 0x33, 0x30, 0x30, 0x30, 0x33, 0x1E } }, { 'D', { 0x3C, 0x36, 0x33, 0x33, 0x33, 0x36, 0x3C } },
    { 'E', { 0x3F, 0x30, 0x30, 0x3E, 0x30, 0x30, 0x3F } }, { 'F', { 0x3F, 0x30, 0x30, 0x3E, 0x30, 0x30, 0x30 } },
    { 'G', { 0x1E, 0x33, 0x30, 0x37, 0x33, 0x33, 0x1F } }, { 'H', { 0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33 } },
    { 'I', { 0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E } }, { 'J', { 0x0F, 0x06, 0x06, 0x06, 0x36, 0x36, 0x1C } },
    { 'K', { 0x33, 0x36, 0x3C, 0x38, 0x3C, 0x36, 0x33 } }, { 'L', { 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3F } },
    { 'M', { 0x63, 0x77, 0x7F, 0x6B, 0x63, 0x63, 0x63 } }, { 'N', { 0x33, 0x3B, 0x3B, 0x3F, 0x37, 0x37, 0x33 } },
    { 'O', { 0x1E, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1E } }, { 'P', { 0x3E, 0x33, 0x33, 0x3E, 0x30, 0x30, 0x30 } },
    { 'Q', { 0x1E, 0x33, 0x33, 0x33, 0x37, 0x36, 0x1D } }, { 'R', { 0x3E, 0x33, 0x33, 0x3E, 0x3C, 0x36, 0x33 } },
    { 'S', { 0x1E, 0x33, 0x30, 0x1E, 0x03, 0x33, 0x1E } }, { 'T', { 0x3F, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C } },
    { 'U', { 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1E } }, { 'V', { 0x33, 0x33, 0x33, 0x33, 0x33, 0x1E, 0x0C } },
    { 'W', { 0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63 } }, { 'X', { 0x33, 0x33, 0x1E, 0x0C, 0x1E, 0x33, 0x33 } },
    { 'Y', { 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x0C, 0x0C } }, { 'Z', { 0x3F, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x3F } },
    { '0', { 0x1E, 0x33, 0x37, 0x3F, 0x3B, 0x33, 0x1E } }, { '1', { 0x0C, 0x1C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E } },
    { '2', { 0x1E, 0x33, 0x03, 0x0E, 0x18, 0x30, 0x3F } }, { '3', { 0x1E, 0x33, 0x03, 0x0E, 0x03, 0x33, 0x1E } },
    { '4', { 0x06, 0x0E, 0x1E, 0x36, 0x3F, 0x06, 0x06 } }, { '5', { 0x3F, 0x30, 0x3E, 0x03, 0x03, 0x33, 0x1E } },
    { '6', { 0x0E, 0x18, 0x30, 0x3E, 0x33, 0x33, 0x1E } }, { '7', { 0x3F, 0x03, 0x06, 0x0C, 0x18, 0x18, 0x18 } },
    { '8', { 0x1E, 0x33, 0x33, 0x1E, 0x33, 0x33, 0x1E } }, { '9', { 0x1E, 0x33, 0x33, 0x1F, 0x03, 0x06, 0x1C } },
    { '.', { 0, 0, 0, 0, 0, 0x0C, 0x0C } }, { ',', { 0, 0, 0, 0, 0x0C, 0x0C, 0x18 } }, { '\'', { 0x0C, 0x0C, 0x18, 0, 0, 0, 0 } },
    { ':', { 0, 0x0C, 0x0C, 0, 0x0C, 0x0C, 0 } }, { '-', { 0, 0, 0, 0x1E, 0, 0, 0 } }, { '!', { 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0, 0x0C } },
    { '/', { 0x03, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x30 } }, { '\\', { 0x30, 0x30, 0x18, 0x0C, 0x06, 0x03, 0x03 } },
    { '_', { 0, 0, 0, 0, 0, 0, 0x3F } }, { '(', { 0x06, 0x0C, 0x18, 0x18, 0x18, 0x0C, 0x06 } }, { ')', { 0x18, 0x0C, 0x06, 0x06, 0x06, 0x0C, 0x18 } },
};

static void put_letter(Picture *out, char c, int x, int y, uint8_t color) {
    if (c == ' ') return;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    const Letter *l = LETTERS;
    for (size_t i = 0; i < sizeof LETTERS / sizeof *LETTERS; i++)
        if (LETTERS[i].sign == c) l = &LETTERS[i];
    for (int row = 0; row < 7; row++)
        for (int col = 0; col < SIGN; col++)
            if (l->row[row] >> (7 - col) & 1) put_dot(out, x + col, y + row, color);
}

static void put_words(Picture *out, const char *words, int x, int y, uint8_t color) {
    for (; *words; words++, x += SIGN) put_letter(out, *words, x, y, color);
}

/* Lines break at spaces, and long paths where they must. Draws if there is a picture. */
static int put_wrapped(Picture *out, const char *words, int y, int apart, uint8_t color) {
    int lines = 0;
    for (; *words; lines++) {
        size_t count = strlen(words);
        if (count > COLS) {
            for (count = COLS; count && words[count] != ' '; count--) {}
            if (!count) count = COLS;
        }
        for (size_t i = 0; out && lines < ASKBOX_LINES && i < count; i++) put_letter(out, words[i], LEFT + (int)i * SIGN, y + lines * apart, color);
        words += count;
        while (*words == ' ') words++;
    }
    return lines;
}

int askbox_lines(const char *words) { return put_wrapped(NULL, words, 0, 0, 0); }

/* As thick as the frame of the menus, and with corners as round. */
static void put_box(Picture *out) {
    enum { IN = 3, THICK = 2, RIGHT = BOX_X + BOX_W - IN - THICK, LOW = BOX_Y + BOX_H - IN - THICK };
    put_fill(out, BOX_X, BOX_Y, BOX_W, BOX_H, BLACK);
    put_fill(out, BOX_X + IN, BOX_Y + IN, BOX_W - IN * 2, BOX_H - IN * 2, BLUE);
    put_fill(out, BOX_X + IN + THICK, BOX_Y + IN + THICK, BOX_W - (IN + THICK) * 2, BOX_H - (IN + THICK) * 2, BLACK);
    for (int i = 0; i < 4; i++) {
        const bool right = i & 1, low = i >> 1;
        put_dot(out, right ? RIGHT + 1 : BOX_X + IN, low ? LOW + 1 : BOX_Y + IN, BLACK);
        put_dot(out, right ? RIGHT - 1 : BOX_X + IN + THICK, low ? LOW - 1 : BOX_Y + IN + THICK, BLUE);
    }
    put_fill(out, BOX_X + IN + THICK, RULE_Y, BOX_W - (IN + THICK) * 2, THICK, BLUE);
    put_words(out, "FIRST START", 32, HEAD_Y, RED);
}

static void put_choice(const AskBox *b, Picture *out) {
    enum { X = 48, W = 160, H = 15, Y = CHOICE_Y - 4 };
    const uint8_t line = b->lit ? BLUE : DEEP;
    put_fill(out, X + 1, Y, W - 2, 1, line);
    put_fill(out, X + 1, Y + H - 1, W - 2, 1, line);
    put_fill(out, X, Y + 1, 1, H - 2, line);
    put_fill(out, X + W - 1, Y + 1, 1, H - 2, line);
    const Sheet s = { .out = out }; /* a button has no art from the ROM */
    put_button(&s, b->button, X + 12, CHOICE_Y);
    put_words(out, "CHOOSE THE FILE", X + 28, CHOICE_Y, WHITE);
}

static void put_road(Picture *out) {
    uint8_t *dot = out->dot[0];
    for (size_t i = 0; i < road_size; i += 2) {
        memset(dot, road_runs[i + 1], road_runs[i]);
        dot += road_runs[i];
    }
}

void askbox_draw(const AskBox *b, Picture *out) {
    enum { APART = 11, CLOSE = 9, ROOMY = 6, BAR_X = 32, BAR_Y = 170, BAR_W = 192, BAR_H = 8 };
    static const char *const ASKS_FOR[] = { "WHERE IS YOUR COPY", "OF CASTLEVANIA II?" };
    static const char *const SAYS[] = { "THE GAME TAKES ITS ROOMS,", "ART AND MUSIC FROM A .NES", "OR .ZIP, USA OR EUROPE.", "DROP IT HERE, OR CHOOSE:" };
    put_road(out);
    put_box(out);
    switch (b->part) {
    case ASK_ASKS:
        for (int i = 0; i < 2; i++) put_words(out, ASKS_FOR[i], LEFT, WORDS_Y + i * APART, WHITE);
        for (int i = 0; i < 4; i++) put_words(out, SAYS[i], LEFT, WORDS_Y + 5 + (i + 2) * APART, GRAY);
        put_choice(b, out);
        break;
    case ASK_REFUSES:
        put_wrapped(out, b->words, WORDS_Y, askbox_lines(b->words) > ROOMY ? CLOSE : APART, WARNS);
        put_choice(b, out);
        break;
    case ASK_HOLDS: put_wrapped(out, "LET GO, AND THE GAME LOOKS AT IT.", WORDS_Y + ROOMY, APART, WHITE); break;
    case ASK_LOOKS:
        put_wrapped(out, "LOOKING AT THE FILE...", WORDS_Y + ROOMY, APART, WHITE);
        put_fill(out, BAR_X, BAR_Y, BAR_W, BAR_H, DEEP);
        put_fill(out, BAR_X, BAR_Y, (int)((b->done < 0 ? 0 : b->done > 1 ? 1 : b->done) * BAR_W), BAR_H, BLUE);
        break;
    case ASK_KNOWS: put_wrapped(out, b->words, WORDS_Y + ROOMY, APART, WHITE); break;
    }
}
