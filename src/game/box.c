#include "box.h"

#include "goods.h"
#include "game.h"

enum { BOX_ROWS = 12, ROWS_CLOSING = 18, SIGNS_MOST = 255 };

/* What a box does, one part after the other. */
typedef enum { STARTS, OPENS, RESTS, BEGINS, WRITES, STAYS, SHUTS, CLOSES, ENDS, ASKS, OFFERS, CHOOSES, BLINKS, HEALS, GIVES } Part;
static const uint8_t COURSE[][12] = {
    [BOX_NIGHT] = { STARTS, OPENS, RESTS, BEGINS, WRITES, STAYS, SHUTS, CLOSES, ENDS },
    [BOX_TALK] = { STARTS, OPENS, RESTS, BEGINS, WRITES, ASKS, CLOSES, RESTS, ENDS },
    [BOX_SHOP] = { STARTS, OPENS, RESTS, BEGINS, WRITES, OFFERS, CHOOSES, BLINKS, SHUTS, CLOSES, RESTS, ENDS },
    [BOX_HEAL] = { STARTS, OPENS, BEGINS, WRITES, HEALS, SHUTS, CLOSES, ENDS },
    [BOX_GIFT] = { GIVES, STARTS, OPENS, RESTS, BEGINS, WRITES, RESTS, ASKS, CLOSES, RESTS, ENDS },
};

/* ---- the text ---- */

enum { TEXT_BANK = 3, TEXTS = 0x8B82, TEXT_LINE = 0xFE };

/* A text can have another one in it. Returns how many signs and new lines it has. */
static int read_text(const Rom *rom, uint8_t number, uint8_t out[SIGNS_MOST]) {
    enum { END = 0xFF, OTHER = 0xFC, BACK = 0xFB };
    unsigned at = rom_word(rom, TEXT_BANK, TEXTS + number * 2u), back = at;
    int count = 0;
    for (int i = 0; i < 2 * SIGNS_MOST && count < SIGNS_MOST; i++) {
        const uint8_t sign = rom_byte(rom, TEXT_BANK, at++);
        if (sign == END) break;
        if (sign == OTHER) {
            back = at + 1;
            at = rom_word(rom, TEXT_BANK, TEXTS + rom_byte(rom, TEXT_BANK, at) * 2u);
        } else if (sign == BACK) at = back;
        else out[count++] = sign;
    }
    return count;
}

/* ---- each step ---- */

void box_open(Box *b, BoxKind kind, uint8_t text, uint8_t goods) { *b = (Box){ .on = true, .kind = (uint8_t)kind, .text = text, .goods = goods }; }

static void place(Box *b, int view_x, int view_y) {
    enum { RIGHT = 32, DOWN = 3 };
    b->col = (uint16_t)((view_x + RIGHT) / 8 & ~1);
    b->row = (uint16_t)((view_y / 8 + DOWN) & ~1);
}

static void choose(Game *g, const Rom *rom) {
    enum { BLINK_FOR = 48 };
    Box *b = &g->box;
    const bool turns = g->pressed & (BUTTON_RIGHT | BUTTON_LEFT);
    if (turns) b->yes = !b->yes;
    if (turns || !(g->pressed & BUTTON_WHIP)) b->cursor = true;
    else if (!b->yes || goods_buy(g, rom, b->goods)) {
        if (b->yes) game_sound(g, SOUND_BOUGHT);
        b->wait = BLINK_FOR;
        b->at++;
    } else game_sound(g, SOUND_REFUSED);
}

void box_step(Game *g, const Rom *rom) {
    enum { SIGN = 5, STAY = 60 };
    Box *b = &g->box;
    uint8_t text[SIGNS_MOST];
    const Part part = (Part)COURSE[b->kind][b->at];
    switch (part) {
    case GIVES:
        b->text = goods_give(g, rom, b->goods);
        b->at++;
        break;
    case STARTS:
        /* The original hides everyone behind the box and then forgets to show the last one again. */
        g->actors[ACTORS - 1].away |= AWAY_BOX;
        place(b, g->view_x, g->view_y);
        b->hides = true;
        b->at++;
        break;
    case OPENS:
        if (b->rows < BOX_ROWS) b->rows += 2;
        else b->at++;
        break;
    case RESTS:
        if (b->kind == BOX_GIFT && b->signs && !b->gone && b->text != TEXT_NOTHING) game_sound(g, SOUND_FOUND);
        b->at++;
        break;
    case BEGINS:
        b->signs = b->wait = 0;
        b->at++;
        break;
    case WRITES:
        if (b->kind == BOX_TALK && g->pressed & BUTTON_WHIP) {
            b->at += 2;
            break;
        }
        if (b->wait) {
            b->wait--;
            break;
        }
        b->wait = SIGN;
        if (b->signs == read_text(rom, b->text, text)) {
            b->wait = STAY;
            b->at++;
        } else {
            if (text[b->signs] && text[b->signs] != TEXT_LINE) game_sound(g, SOUND_SIGN);
            b->signs++;
        }
        break;
    case STAYS:
        if (!--b->wait) b->at++;
        break;
    case ASKS:
        if (g->pressed & BUTTON_WHIP) b->at++;
        break;
    case OFFERS:
        b->price = true;
        b->at++;
        break;
    case CHOOSES: choose(g, rom); break;
    case BLINKS:
        if (!--b->wait) b->at++;
        else b->cursor = g->clock & 4;
        break;
    case HEALS:
        if (g->clock & 3) break;
        game_sound(g, SOUND_HEALS);
        if (++g->health < g->health_most) break;
        g->health = g->health_most;
        b->at++;
        break;
    case SHUTS: b->at++; break;
    case CLOSES:
        b->gone += 2;
        if (b->gone >= ROWS_CLOSING) b->at++;
        break;
    case ENDS: b->on = false; break;
    }
}

/* ---- the picture ---- */

typedef struct {
    const Box *box;
    const Rom *rom;
    Tiles tiles;
    const uint8_t *colors;
    int x, y;
    Picture *out;
} Sheet;

/* Over whatever is there: color 0 as well. */
static void put(const Sheet *s, uint8_t tile, int col, int row) {
    if (row < s->box->gone || row >= s->box->rows) return;
    const int x = s->x + col * 8, y = s->y + row * 8;
    for (int py = y; py < y + 8; py++)
        for (int px = x; px < x + 8; px++)
            if (px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) s->out->dot[py][px] = s->colors[0];
    picture_tile(s->out, s->tiles.scene + tile * 16, s->colors, (Flip){ false, false }, x, y);
}

/* The ROM has a list for each row of a box: a number of tiles, all of the next byte, or with
 * bit 7 set each with its own. */
static void draw_row(const Sheet *s, int row) {
    enum { BOXES = 0xF639, TEXT_BOX = 1, SHOP_BOX = 2, MOST = 32, END = 0xFF };
    const unsigned box = rom_place(s->rom, BOXES) + (s->box->kind == BOX_SHOP ? SHOP_BOX : TEXT_BOX) * 2;
    unsigned at = rom_word(s->rom, FIXED_BANK, rom_word(s->rom, FIXED_BANK, box) + (unsigned)row * 2);
    for (int col = 0; col < MOST;) {
        const uint8_t what = rom_byte(s->rom, FIXED_BANK, at++);
        if (what == END) break;
        for (int i = 0; i < (what & 0x7F); i++) {
            put(s, rom_byte(s->rom, FIXED_BANK, at), col++, row);
            if (what & 0x80) at++;
        }
        if (!(what & 0x80)) at++;
    }
}

static void draw_goods(const Sheet *s) {
    enum { ROW = 6, ICON = 3, PRICE = 10, DIGITS = 4, ZERO = 0x36, CURSOR = 0x53, CURSOR_ROW = 8, YES = 4, NO = 10 };
    const Box *b = s->box;
    if (b->price) {
        int price = goods_price(s->rom, b->goods);
        put(s, goods_icon(s->rom, b->goods), ICON, ROW);
        for (int i = DIGITS - 1; i >= 0; i--, price /= 10) put(s, (uint8_t)(ZERO + price % 10), PRICE + i, ROW);
    }
    if (b->cursor) put(s, CURSOR, b->yes ? YES : NO, CURSOR_ROW);
}

void box_draw(const Box *b, const Rom *rom, Tiles tiles, const uint8_t colors[32], int view_x, int view_y, Picture *out) {
    enum { INDENT = 2, PALETTE = 3 };
    if (!b->on || !b->rows) return;
    const Sheet s = { b, rom, tiles, colors + PALETTE * 4, b->col * 8 - view_x, b->row * 8 - view_y + SCENE_TOP, out };
    for (int row = b->gone; row < b->rows; row++) draw_row(&s, row);
    uint8_t text[SIGNS_MOST];
    const int count = read_text(rom, b->text, text);
    for (int i = 0, col = INDENT, row = INDENT; i < b->signs && i < count; i++) {
        if (text[i] == TEXT_LINE) {
            col = INDENT;
            row += 2;
        } else put(&s, text[i], col++, row);
    }
    draw_goods(&s);
}
