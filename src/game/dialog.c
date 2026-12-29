#include "dialog.h"

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "goods.h"
#include "hud.h"
#include "places.h"

/* The box has three colors of its own, and the pictures in it use two more sets, for sprites. */
enum { BLUE = 0x01, GRAY = 0x00, PALE = 0x10, RED = 0x16, DARK_RED = 0x06, WHITE = 0x20 };
enum { COLS = 24, LINES = 3, LINES_MOST = 16, BOX_W = 224, TALK_H = 72, SHOP_H = 112 };

/* ---- the text ---- */

enum { SPACE = 0x00, POINT = 0x1B, QUOTE = 0x1C, COMMA = 0x1E, DIGIT = 0x36, BANG = 0x40, DASH = 0x46, ASKS = 0x5D };

static uint8_t sign_of(char c) {
    if (c >= 'A' && c <= 'Z') return (uint8_t)(c - 'A' + 1);
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0' + DIGIT);
    switch (c) {
    case '.': return POINT;
    case '\'': return QUOTE;
    case ',': return COMMA;
    case '-': return DASH;
    case '!': return BANG;
    case '?': return ASKS;
    default: return SPACE;
    }
}

typedef struct { uint8_t sign[LINES_MOST][COLS], length[LINES_MOST]; int count; } Lines;

static void add_word(Lines *l, const uint8_t *word, int length) {
    if (!length) return;
    if (length > COLS) length = COLS;
    if (!l->count || l->length[l->count - 1] + 1 + length > COLS) {
        if (l->count == LINES_MOST) return;
        l->length[l->count++] = 0;
    }
    const int line = l->count - 1;
    if (l->length[line]) l->sign[line][l->length[line]++] = SPACE;
    memcpy(l->sign[line] + l->length[line], word, (size_t)length);
    l->length[line] = (uint8_t)(l->length[line] + length);
}

/* The original's lines are short, and it parts words at their ends and sets some commas wrong. */
static Lines lines_of_text(const Rom *rom, uint8_t number) {
    uint8_t text[TEXT_MOST], word[TEXT_MOST];
    Lines l = { .count = 0 };
    const int count = box_text(rom, number, text);
    int length = 0;
    for (int i = 0; i < count; i++) {
        const bool ends = text[i] == SPACE || text[i] == TEXT_LINE;
        if (text[i] == TEXT_LINE && length > 1 && word[length - 1] == DASH) {
            length--;
            continue;
        }
        if (!ends) word[length++] = text[i];
        int next = i + 1;
        while (next < count && (text[next] == SPACE || text[next] == TEXT_LINE)) next++;
        if ((ends && !(next < count && text[next] == COMMA)) || text[i] == COMMA) {
            add_word(&l, word, length);
            length = 0;
        }
    }
    add_word(&l, word, length);
    return l;
}

static Lines lines_of(const char *words) {
    uint8_t word[COLS];
    Lines l = { .count = 0 };
    int length = 0;
    for (;; words++) {
        if (*words && *words != ' ') {
            if (length < COLS) word[length++] = sign_of(*words);
            continue;
        }
        add_word(&l, word, length);
        length = 0;
        if (!*words) return l;
    }
}

static int signs_on_page(const Lines *l, int page) {
    int signs = 0;
    for (int i = page * LINES; i < l->count && i < (page + 1) * LINES; i++) signs += l->length[i];
    return signs;
}

/* ---- each step ---- */

static void ring(Game *g) {
    Box *b = &g->box;
    if (b->kind == BOX_GIFT && !b->rang && b->text != TEXT_NOTHING) game_sound(g, SOUND_FOUND);
    b->rang = true;
}

static void shut(Game *g) {
    if (g->box.kind == BOX_HEAL) g->health = g->health_most;
    if (g->box.kind == BOX_FERRY) places_ferry_goes(g);
    ring(g);
    g->box.on = false;
}

static void sell(Game *g, const Rom *rom) {
    enum { FLICKER = 24 };
    Box *b = &g->box;
    if (b->wait) b->wait--;
    if (g->pressed & BUTTON_JUMP) shut(g);
    else if (b->sold) {
        if (g->pressed & BUTTON_WHIP) shut(g);
    } else if (g->pressed & BUTTON_LEFT) b->yes = true;
    else if (g->pressed & BUTTON_RIGHT) b->yes = false;
    else if (g->pressed & BUTTON_WHIP) {
        if (!b->yes) shut(g);
        else if (goods_buy(g, rom, b->goods)) {
            b->sold = true;
            game_sound(g, SOUND_BOUGHT);
        } else {
            b->wait = FLICKER;
            game_sound(g, SOUND_REFUSED);
        }
    }
}

static void speak(Game *g, const Rom *rom) {
    enum { SOUND_EVERY = 3 }; /* the original's pace, though the signs come faster */
    Box *b = &g->box;
    const Lines l = lines_of_text(rom, b->text);
    const int all = signs_on_page(&l, b->page);
    const bool last = (b->page + 1) * LINES >= l.count;
    if (g->pressed & BUTTON_JUMP) shut(g);
    else if (b->signs < all) {
        if (g->pressed & BUTTON_WHIP) b->signs = (uint8_t)all;
        else if (b->wait) b->wait--;
        else {
            b->wait = 1;
            if (b->signs++ % SOUND_EVERY == 0) game_sound(g, SOUND_SIGN);
        }
        if (b->signs >= all && last) ring(g);
    } else if (g->pressed & BUTTON_WHIP) {
        if (last) shut(g);
        else {
            b->page++;
            b->signs = b->wait = 0;
        }
    }
}

void dialog_step(Game *g, const Rom *rom) {
    Box *b = &g->box;
    if (!b->at) {
        b->at++;
        if (b->kind == BOX_GIFT) b->text = goods_give(g, rom, b->goods);
    }
    if (b->kind == BOX_HEAL && g->health < g->health_most && !(g->clock & 3)) {
        g->health++;
        game_sound(g, SOUND_HEALS);
    }
    if (b->kind == BOX_SHOP) sell(g, rom);
    else speak(g, rom);
}

/* ---- the picture ---- */

typedef struct {
    const Rom *rom;
    Tiles tiles;
    int x, y; /* the box's corner */
    Picture *out;
} Sheet;

static void dot(Picture *out, int x, int y, uint8_t color) {
    if (x >= 0 && x < VIEW_W && y >= 0 && y < VIEW_H) out->dot[y][x] = color;
}

static void fill(Picture *out, int x, int y, int w, int h, uint8_t color) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) dot(out, x + i, y + j, color);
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

static void put_sign(const Sheet *s, uint8_t sign, int x, int y, uint8_t color) {
    if (sign == SPACE) return;
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++)
            if (sign_row(s, sign, row) >> (7 - col) & 1) dot(s->out, s->x + x + col, s->y + y + row, color);
}

/* Places are from the box's corner, here and below. */
static void put_text(const Sheet *s, const char *text, int x, int y, uint8_t color) {
    for (; *text; text++, x += 8) put_sign(s, sign_of(*text), x, y, color);
}

static void put_lines(const Sheet *s, const Lines *l, int first, int signs, int x, int y, uint8_t color) {
    for (int i = first; i < l->count && i < first + LINES; i++, y += 16)
        for (int col = 0; col < l->length[i] && signs > 0; col++, signs--) put_sign(s, l->sign[i][col], x + col * 8, y, color);
}

static void put_art(const Sheet *s, const char *const *art, int rows, int x, int y, const uint8_t colors[4]) {
    for (int j = 0; j < rows; j++)
        for (int i = 0; art[j][i]; i++)
            if (art[j][i] != '.') dot(s->out, s->x + x + i, s->y + y + j, colors[art[j][i] - '1']);
}

static void put_line(const Sheet *s, int y) {
    enum { ACROSS = 0x48 };
    static const uint8_t colors[4] = { BLACK, BLUE, PALE, GRAY };
    for (int x = 8; x < BOX_W - 8; x += 8) picture_tile(s->out, s->tiles.scene + ACROSS * 16, colors, (Flip){ false, false }, s->x + x, s->y + y);
}

/* From the original's pieces. A name stands in its upper edge. */
static void put_frame(const Sheet *s, int h, const char *name) {
    enum { TOP_LEFT = 0x47, TOP_RIGHT = 0x49, UPRIGHT = 0x4A, LOW_LEFT = 0x4B, LOW_RIGHT = 0x4C, NAME = 24 };
    static const uint8_t colors[4] = { BLACK, BLUE, PALE, GRAY };
    static const Flip none;
    const int right = s->x + BOX_W - 8, low = s->y + h - 8;
    fill(s->out, s->x, s->y, BOX_W, h, BLACK);
    put_line(s, 0);
    put_line(s, h - 8);
    for (int y = s->y + 8; y < low; y += 8) {
        picture_tile(s->out, s->tiles.scene + UPRIGHT * 16, colors, none, s->x, y);
        picture_tile(s->out, s->tiles.scene + UPRIGHT * 16, colors, none, right, y);
    }
    picture_tile(s->out, s->tiles.scene + TOP_LEFT * 16, colors, none, s->x, s->y);
    picture_tile(s->out, s->tiles.scene + TOP_RIGHT * 16, colors, none, right, s->y);
    picture_tile(s->out, s->tiles.scene + LOW_LEFT * 16, colors, none, s->x, low);
    picture_tile(s->out, s->tiles.scene + LOW_RIGHT * 16, colors, none, right, low);
    if (!name) return;
    fill(s->out, s->x + NAME - 8, s->y, (int)strlen(name) * 8 + 16, 8, BLACK);
    put_text(s, name, NAME, 0, GRAY);
}

static bool shows(const Game *g) { return (g->clock >> 4) % 3 < 2; }

/* The button of the whip, as the keyboard or the controller in his hands names it. */
static void put_button(const Sheet *s, const Game *g, int x, int y) {
    static const struct { char name; const char *row[5]; } FACES[] = {
        { 'Z', { ".111.", "...1.", "..1..", ".1...", ".111." } },
        { 'X', { ".1.1.", ".1.1.", "..1..", ".1.1.", ".1.1." } },
        { 'Y', { ".1.1.", ".1.1.", "..1..", "..1..", "..1.." } },
        { 'A', { "..1..", ".1.1.", ".111.", ".1.1.", ".1.1." } },
        { 'B', { ".11..", ".1.1.", ".11..", ".1.1.", ".11.." } },
        { BUTTON_SQUARE, { "11111", "1...1", "1...1", "1...1", "11111" } },
    };
    static const uint8_t white[4] = { WHITE, WHITE, WHITE, WHITE };
    size_t at = 0;
    for (size_t i = 0; i < sizeof FACES / sizeof *FACES; i++)
        if (FACES[i].name == g->whip_button) at = i;
    fill(s->out, s->x + x, s->y + y, 8, 8, RED);
    if (at) /* a key has corners */
        for (int i = 0; i < 4; i++) dot(s->out, s->x + x + (i & 1) * 7, s->y + y + (i >> 1) * 7, BLACK);
    put_art(s, FACES[at].row, 5, x + 1, y + 1, white);
}

static const char *name_of(const Game *g) {
    switch (g->box.who) {
    case ACTOR_WOMAN: return "WOMAN";
    case ACTOR_ELDER: return "OLD MAN";
    case ACTOR_SITTER: return "OLD WOMAN";
    case ACTOR_YOUTH: return "VILLAGER";
    case ACTOR_FOLLOWER: case ACTOR_WALKER: return "TOWNSMAN";
    case ACTOR_PRIEST: return "PRIEST";
    case ACTOR_MERCHANT: return "MERCHANT";
    case ACTOR_GIVER: return g->kind == KIND_TOWN ? "VILLAGER" : "STRANGER";
    case ACTOR_HERMIT: return "STRANGER";
    case ACTOR_FERRYMAN: return "FERRYMAN";
    case ACTOR_SIGN: return "SIGN";
    case ACTOR_BOOK: return "OLD BOOK";
    default: return NULL;
    }
}

/* ---- the shop ---- */

static const char *const HEART[7] = { ".1.1...", "1111111", "1111111", "1111111", ".11111.", "..111..", "...1..." };
static const char *const ARROW[7] = { "...11...", "...111..", "1111111.", "11111111", "1111111.", "...111..", "...11..." };
static const char *const CRYSTAL[16] = {
    "................", ".....KKKKKK.....", "...KK111112KK...", "..K1111111112K..", "..K1111111112K..", ".K111111111122K.", ".K111111111122K.", ".K111111111122K.",
    ".K111111111222K.", ".K111111111222K.", ".K111111111222K.", "..K1111111222K..", "..K2211112222K..", "...KK222222KK...", ".....KKKKKK.....", "................" };
static const char *const WHIP[16] = {
    "................", "....21111112....", "..2112...2112...", "..12..222..211..", ".21..211112..12.", ".12.21...12.21..", ".12.12...21.21..", ".12.1221.12.12..",
    ".21..211112.21..", "..12..22..212...", "..21122221112...", "....2111112.....", "...........333..", "..........3133..", "...........333..", "................" };

typedef struct { const char *name, *about; uint8_t weapon, color[3]; } Ware;
static const Ware WARES[] = {
    [SOLD_LAURELS] = { "2 LAURELS", "NOTHING CAN HURT YOU FOR A SHORT TIME.", WEAPON_LAURELS, { GRAY, WHITE, PALE } },
    [SOLD_GARLIC] = { "2 GARLICS", "LAY IT IN A GRAVEYARD TO CALL A STRANGER.", WEAPON_GARLIC, { GRAY, PALE, DARK_RED } },
    [SOLD_HOLY_WATER] = { "HOLY WATER", "BURNS ON THE GROUND. BREAKS FALSE FLOORS.", WEAPON_HOLY_WATER, { RED, WHITE, RED } },
    [SOLD_DAGGER] = { "DAGGER", "A KNIFE TO THROW. THROWS COST NOTHING.", WEAPON_DAGGER, { GRAY, PALE, DARK_RED } },
    [SOLD_STAKE] = { "OAK STAKE", "THROW IT AT THE ORB IN A MANSION. GOOD ONCE.", WEAPON_OAK_STAKE, { GRAY, PALE, DARK_RED } },
    [SOLD_CRYSTAL] = { "WHITE CRYSTAL", "HOLD IT TO SEE WHAT IS HIDDEN.", 0, { PALE, GRAY, DARK_RED } },
    [SOLD_WHIPS] = { "THORN WHIP", "HITS HARDER THAN THE LEATHER WHIP.", 0, { PALE, GRAY, DARK_RED } },
    [SOLD_WHIPS + 1] = { "CHAIN WHIP", "HITS HARDER THAN THE THORN WHIP.", 0, { PALE, GRAY, DARK_RED } },
    [SOLD_WHIPS + 2] = { "MORNING STAR", "THE BEST WHIP THAT IS FOR SALE.", 0, { PALE, GRAY, DARK_RED } },
};

static void put_hearts(const Sheet *s, int hearts, int x, int y) {
    static const uint8_t red[4] = { RED, RED, RED, RED };
    char number[12];
    snprintf(number, sizeof number, "%d", hearts);
    put_art(s, HEART, 7, x, y, red);
    put_text(s, number, x + 10, y, PALE);
}

static void put_ware(const Sheet *s, uint8_t goods, const Ware *w, int x, int y) {
    if (w->weapon) {
        hud_item(s->out->dot[0], VIEW_W, w->weapon, w->color, s->x + x, s->y + y);
        return;
    }
    const char *const *art = goods == SOLD_CRYSTAL ? CRYSTAL : WHIP;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++)
            if (art[j][i] >= '1' && art[j][i] <= '3') dot(s->out, s->x + x + i, s->y + y + j, w->color[art[j][i] - '1']);
}

static void draw_shop(const Sheet *s, const Game *g) {
    enum { LEFT = 16, NAME = 40, RIGHT = 208, HEAD = 16, ABOUT = 40, LINE = 72, PURSE = 80, SOLD = 88, ASK = 96, YES = 88, NO = 144 };
    static const uint8_t red[4] = { RED, RED, RED, RED };
    const Box *b = &g->box;
    put_frame(s, SHOP_H, name_of(g));
    if (b->goods >= sizeof WARES / sizeof *WARES || !WARES[b->goods].name) return;
    const Ware *w = &WARES[b->goods];
    const int price = goods_price(s->rom, b->goods);
    const Lines about = lines_of(w->about);
    put_ware(s, b->goods, w, LEFT, HEAD);
    put_text(s, w->name, NAME, HEAD, PALE);
    put_hearts(s, price, RIGHT - 10 - 8 * (price < 100 ? 2 : 3), HEAD);
    put_lines(s, &about, 0, TEXT_MOST, LEFT, ABOUT, PALE);
    put_line(s, LINE);
    if (b->sold) {
        put_text(s, "SOLD. YOU HAVE", LEFT, SOLD, PALE);
        put_hearts(s, g->hearts, 136, SOLD);
        return;
    }
    char why[COLS + 8] = "";
    switch (goods_refusal(g, s->rom, b->goods)) {
    case REFUSAL_NONE: break;
    case REFUSAL_HEARTS: snprintf(why, sizeof why, "NEED %d MORE HEARTS.", price - g->hearts); break;
    case REFUSAL_FULL: {
        const int count = b->goods == SOLD_LAURELS ? g->laurels : g->garlic;
        snprintf(why, sizeof why, "YOU CARRY %d OF %d.", count, count);
        break;
    }
    case REFUSAL_OWNED: snprintf(why, sizeof why, "YOU HAVE IT."); break;
    case REFUSAL_WORSE: snprintf(why, sizeof why, "YOURS IS BETTER."); break;
    }
    if (*why) put_text(s, why, LEFT, PURSE, b->wait & 4 ? GRAY : PALE);
    else {
        put_text(s, "YOU HAVE", LEFT, PURSE, GRAY);
        put_hearts(s, g->hearts, 88, PURSE);
        put_text(s, "LEFT", 136, PURSE, GRAY);
        put_hearts(s, g->hearts - price, 176, PURSE);
    }
    put_text(s, "BUY?", LEFT, ASK, *why ? GRAY : PALE);
    put_text(s, "YES", YES, ASK, *why || !b->yes ? GRAY : PALE);
    put_text(s, "NO", NO, ASK, b->yes ? GRAY : PALE);
    if (shows(g)) put_art(s, ARROW, 7, (b->yes ? YES : NO) - 12, ASK, red);
}

/* At the top, under the HUD, or lower if Simon is up there. */
static int height_for(const Game *g, int h, int top) {
    enum { UNDER_HUD = 40, LOW_EDGE = 232, HEAD = 20, FEET = 20 };
    const int high = UNDER_HUD + (8 - top) % 8, low = LOW_EDGE - h - top;
    if (g->simon.y - HEAD >= high + h) return high;
    if (g->simon.y + FEET <= low) return low;
    return g->simon.y > VIEW_H / 2 ? high : low;
}

void dialog_draw(const Game *g, const Rom *rom, Tiles tiles, int left, int top, Picture *out) {
    enum { MARGIN = 16, BESIDE_LIFE_BAR = 32, TEXT = 16, MORE_X = 200, MORE_Y = 56 };
    const Box *b = &g->box;
    const int h = b->kind == BOX_SHOP ? SHOP_H : TALK_H;
    const Sheet s = { rom, tiles, (change_on(g, CHANGE_HUD) ? MARGIN : BESIDE_LIFE_BAR) - left, height_for(g, h, top), out };
    if (b->kind == BOX_SHOP) {
        draw_shop(&s, g);
        return;
    }
    put_frame(&s, h, name_of(g));
    if (!b->at) return; /* what a gift says is not known yet */
    const Lines l = lines_of_text(rom, b->text);
    put_lines(&s, &l, b->page * LINES, b->signs, TEXT, TEXT, PALE);
    if (b->signs >= signs_on_page(&l, b->page) && shows(g)) put_button(&s, g, MORE_X, MORE_Y);
}

void dialog_draw_hint(const Game *g, const Rom *rom, Tiles tiles, Picture *out) {
    enum { OVER = 34, LETTERS = 12 };
    const char *what = g->box.who == ACTOR_MERCHANT ? "TRADE" : g->box.who == ACTOR_SIGN ? "READ" : "TALK";
    const int w = LETTERS + (int)strlen(what) * 8, least = HUD_H + 2;
    int x = g->simon.x - w / 2, y = g->simon.y - OVER;
    if (x < 2) x = 2;
    if (x > VIEW_W - 2 - w) x = VIEW_W - 2 - w;
    if (y < least) y = least;
    const Sheet s = { rom, tiles, x, y, out };
    fill(out, x - 1, y - 1, 10, 10, BLACK);
    put_button(&s, g, 0, 0);
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) put_text(&s, what, LETTERS + i, j, BLACK);
    put_text(&s, what, LETTERS, 0, WHITE);
}
