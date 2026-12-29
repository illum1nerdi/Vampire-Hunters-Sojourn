#include "hud.h"

#include <math.h>
#include <string.h>

#include "game.h"

enum { CREAM = 0x37, BRASS = 0x17, PINK = 0x26, RED = 0x16, WINE = 0x06, WHITE = 0x30 };
enum { RING_AT = 4, RING = 22, SKY_RING = 26, ITEM = 16 };
enum { BAR_X = RING_AT + RING, BAR_Y = RING / 2, BAR_H = 8, HEARTS_X = BAR_X + 1, HEARTS_Y = BAR_Y + 12, NUMBER_X = BAR_X + 11 };
enum { SKY_AT = 226, DAY_END = 223, DAY_Y = 9 };
enum { DIGIT_TILES = 111 * 32, LETTER_TILES = DIGIT_TILES - 26, BLINK = 16 };

typedef struct { uint8_t *at; int pitch; } Sheet;

/* The pictures of the merchants' weapons, 1 to 3 for their colors. */
static const char *const WARES[WEAPON_COUNT][ITEM] = {
    [WEAPON_DAGGER] =
      { "................", "................", "................", "................", "..........22....", ".........221....", ".....3..221.....", ".....33221......",
        "......331.......", ".....3333.......", "....333.33......", "...333..........", "..113...........", "...1............", "................", "................" },
    [WEAPON_HOLY_WATER] =
      { "......2222......", "......1331......", ".......22.......", "......2..2......", "......2..2......", ".....2....2.....", "....2......2....", "...2........2...",
        "..2.33333333.2..", "..2331113333.2..", "..2321111111.2..", "..2321111111.2..", "..2311111111.2..", "...21111111.2...", "....22222222....", "................" },
    [WEAPON_OAK_STAKE] =
      { "..............2.", ".............21.", "............213.", "...........2113.", "..........21133.", ".........21133..", "........21133...", ".......21133....",
        "......21133.....", ".....21133......", "...221133.......", "..2211133.......", ".22211133.......", ".1221133........", "..11133.........", "...33..........." },
    [WEAPON_LAURELS] =
      { "...33......33...", "..331......133..", "..31.33..33.13..", ".33.331..133.33.", ".331.1....1.133.", "..31.3....3.13..", ".33.331..133.33.", ".331.1....1.133.",
        "..31.33..33.13..", "..333.1..1.333..", "...331.33.133...", "....331331133...", "......3333......", ".....33..33.....", "................", "................" },
    [WEAPON_GARLIC] =
      { ".......33.......", ".......33.......", "......33........", "......223.......", ".....2221.......", "....222211......", "...22212211.....", "..2221222121....",
        "..2221222121....", "..2212222211....", "..2212222211....", "..2221222121....", "...22122211.....", "....111111......", ".....3.3........", "................" },
};
/* What the original's pause box has three colors for, nearer to the thing itself. */
static const uint8_t ICON_COLORS[WEAPON_COUNT][3] = {
    [WEAPON_DAGGER] = { 0x11, 0x20, 0x21 }, [WEAPON_SILVER_KNIFE] = { 0x11, 0x20, 0x10 }, [WEAPON_GOLDEN_KNIFE] = { 0x17, 0x37, 0x27 },
    [WEAPON_HOLY_WATER] = { 0x26, 0x20, 0x16 }, [WEAPON_DIAMOND] = { 0x11, 0x20, 0x21 }, [WEAPON_SACRED_FLAME] = { 0x27, 0x20, 0x16 },
    [WEAPON_OAK_STAKE] = { 0x07, 0x37, 0x17 }, [WEAPON_LAURELS] = { 0x1A, 0x2A, 0x16 }, [WEAPON_GARLIC] = { 0x10, 0x20, 0x16 },
};
static const char *const HEART[7] = { ".11.11.", "1211111", "1211111", "1111111", ".11111.", "..111..", "...1..." };
/* The bar's pointed end. */
static const char *const TIP[14] = { "KKK.....", "GGGK....", "DDDGK...", "KKKDGK..", "KGKKDGK.", "GGGKKDGK", "GDGKKDDK", "KDKKDDK.", "KKKDDK..", "KKDDK...", "KDDK....", "DDDK....", "DDK.....", "KK......" };
static const char *const TINY[10] = { "222"  "2.2"  "2.2"  "2.2"  "222", ".2."  "22."  ".2."  ".2."  "222", "22."  "..2"  ".2."  "2.."  "222", "22."  "..2"  ".2."  "..2"  "22.", "2.2"  "2.2"  "222"  "..2"  "..2",
                                      "222"  "2.."  "22."  "..2"  "22.", ".22"  "2.."  "222"  "2.2"  "222", "222"  "..2"  ".2."  ".2."  ".2.", "222"  "2.2"  "222"  "2.2"  "222", "222"  "2.2"  "222"  "..2"  "22." };

static void dot(Sheet s, int x, int y, int color) { s.at[y * s.pitch + x] = (uint8_t)color; }

static void box(Sheet s, int x, int y, int w, int h, int color) {
    for (int j = 0; j < h; j++) memset(s.at + (y + j) * s.pitch + x, color, (size_t)w);
}

/* The dots of a medallion that starts at x and is so wide, from one distance from its middle to another, both in half dots and squared. */
static void ring(Sheet s, int x, int wide, int from, int to, int upper, int lower) {
    for (int j = 0; j < wide; j++)
        for (int i = 0; i < wide; i++) {
            const int across = 2 * i - (wide - 1), down = 2 * j - (wide - 1), far = across * across + down * down;
            if (far >= from && far < to) dot(s, x + i, RING_AT + j, i + j < wide ? upper : lower);
        }
}

/* A letter or digit of the ROM, or its black edge. */
static void sign(Sheet s, const Rom *rom, int number, int at_x, int at_y, bool edge, int lower) {
    const uint8_t *tile = rom->chr + number * 16;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            if (!((tile[y + 8] & ~tile[y]) >> (7 - x) & 1)) continue;
            if (edge) box(s, at_x + x - 1, at_y + y - 1, 3, 3, BLACK);
            else dot(s, at_x + x, at_y + y, y < 4 ? CREAM : lower);
        }
}

/* The heart and the number. First their black edge and then themselves, so that they can be read on any scene. */
static void hearts(Sheet s, const Rom *rom, int count) {
    char digits[5];
    int n = 0;
    for (int unit = 1000; unit; unit /= 10)
        if (count >= unit || n || unit == 1) digits[n++] = (char)(count / unit % 10);
    for (int edge = 1; edge >= 0; edge--) {
        for (int y = 0; y < 7; y++)
            for (int x = 0; x < 7; x++) {
                if (HEART[y][x] == '.') continue;
                if (edge) box(s, HEARTS_X + x - 1, HEARTS_Y + y - 1, 3, 3, BLACK);
                else dot(s, HEARTS_X + x, HEARTS_Y + y, HEART[y][x] == '2' ? PINK : RED);
            }
        for (int d = 0; d < n; d++) sign(s, rom, DIGIT_TILES + digits[d], NUMBER_X + d * 8, HEARTS_Y, edge, BRASS);
    }
}

static void bar(Sheet s, int health, int most, bool dark) {
    static const struct { int8_t y; uint8_t color; } EDGE[] = { { -3, BLACK }, { -2, CREAM }, { -1, BRASS }, { 8, BRASS }, { 9, BRASS }, { 10, BLACK } };
    const int from = RING_AT + RING / 2, end = BAR_X + most; /* it starts behind the medallion, so that the two are joined */
    for (size_t i = 0; i < sizeof EDGE / sizeof *EDGE; i++) box(s, from, BAR_Y + EDGE[i].y, end - from, 1, EDGE[i].color);
    for (int x = BAR_X + 15; x < end; x += 16) dot(s, x, BAR_Y - 2, BLACK), dot(s, x, BAR_Y + 9, BLACK);
    box(s, from, BAR_Y, end - from, BAR_H, BLACK);
    box(s, BAR_X, BAR_Y + 6, most, 1, WINE);
    if (health > 0) {
        box(s, BAR_X, BAR_Y + 1, health, 4, dark ? WINE : RED);
        box(s, BAR_X, BAR_Y + 2, health, 1, dark ? RED : PINK);
        box(s, BAR_X, BAR_Y + 5, health, 2, WINE);
    }
    for (int j = 0; j < 14; j++)
        for (int i = 0; i < 8; i++)
            if (TIP[j][i] != '.') dot(s, end + i, BAR_Y - 3 + j, TIP[j][i] == 'K' ? BLACK : TIP[j][i] == 'G' ? CREAM : BRASS);
}

void hud_item(uint8_t *picture, int pitch, int weapon, const uint8_t color[3], int at_x, int at_y) {
    for (int y = 0; y < ITEM; y++)
        for (int x = 0; x < ITEM; x++) {
            const char *row = WARES[weapon][y];
            dot((Sheet){ picture, pitch }, at_x + x, at_y + y, row && row[x] != '.' ? color[row[x] - '1'] : BLACK);
        }
}

/* The tile of a weapon's picture in the original's pause box, which has a list of them. */
static uint8_t icon_tile(const Rom *rom, int weapon) {
    enum { ICONS = 0xF033, LAURELS = 0x58, GARLIC = 0x6D };
    if (weapon == WEAPON_LAURELS) return LAURELS;
    if (weapon == WEAPON_GARLIC) return GARLIC;
    return rom_byte(rom, FIXED_BANK, rom_place(rom, ICONS) + RELIC_RING + (unsigned)weapon - 1);
}

/* Laurels and garlic are counted and cost no hearts, so their number stands beside them. */
static void icon(Sheet s, const Rom *rom, int weapon, int count) {
    enum { MIDDLE = RING_AT + RING / 2, SIZE = 8, COUNT_W = 3, COUNT_H = 5 };
    if (weapon == WEAPON_NONE) return;
    const bool counted = weapon == WEAPON_LAURELS || weapon == WEAPON_GARLIC;
    const uint8_t *tile = rom->chr + icon_tile(rom, weapon) * 16;
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            const int color = (tile[y] >> (7 - x) & 1) | (tile[y + 8] >> (7 - x) & 1) << 1;
            if (color) dot(s, MIDDLE - (counted ? 6 : 4) + x, MIDDLE - 4 + y, ICON_COLORS[weapon][color - 1]);
        }
    const char *small = TINY[count < 0 ? 0 : count > 9 ? 9 : count];
    for (int i = 0; i < COUNT_W * COUNT_H && counted; i++)
        if (small[i] == '2') dot(s, MIDDLE + 3 + i % COUNT_W, MIDDLE - 1 + i / COUNT_W, WHITE);
}

static int within(int value, int least, int most) { return value < least ? least : value > most ? most : value; }

void hud_draw(const Rom *rom, const HudState *state, uint8_t *picture, int pitch) {
    const Sheet s = { picture, pitch };
    const int most = within(state->max_health, 0, 96), health = within(state->health, 0, most);
    ring(s, RING_AT, RING, 0, 502, BLACK, BLACK);
    hearts(s, rom, within(state->hearts, 0, 9999));
    bar(s, health, most, health * 4 <= most && state->clock / BLINK % 2);
    ring(s, RING_AT, RING, 0, 346, BLACK, BLACK);
    ring(s, RING_AT, RING, 346, 433, CREAM, BRASS);
    icon(s, rom, within(state->weapon, 0, WEAPON_COUNT - 1), state->count);
}

static const char *const SUN[7] = { "..1.1..", ".12221.", "1222221", ".22222.", "1222221", ".12221.", "..1.1.." };
static const char *const MOON[7] = { "..222..", ".222...", "222....", "222....", "222....", ".222...", "..222.." };
/* The row where the roofs of the town start by day, and by night the hills, column by column. */
static const uint8_t ROOFS[SKY_RING] = { 17, 17, 16, 15, 14, 15, 16, 17, 18, 18, 14, 14, 14, 18, 18, 17, 16, 15, 16, 17, 18, 18, 17, 17, 18, 18 };
static const uint8_t STARS[][2] = { { 5, 10 }, { 19, 8 }, { 13, 3 }, { 21, 13 }, { 8, 5 } };

/* All cream, because brown gets lost on walls in lamplight. */
static void day(Sheet s, const Rom *rom, int number) {
    int tiles[6], n = 0;
    for (const char *c = "DAY"; *c; c++) tiles[n++] = LETTER_TILES + *c - 'A';
    if (number > 9) tiles[n++] = DIGIT_TILES + number / 10;
    tiles[n++] = DIGIT_TILES + number % 10;
    for (int edge = 1; edge >= 0; edge--)
        for (int i = 0; i < n; i++) sign(s, rom, tiles[i], DAY_END - 8 * (n - i + (i < 3)), DAY_Y, edge, CREAM);
}

void hud_draw_sky(const Rom *rom, const Sky *sky, uint8_t *picture, int pitch) {
    enum { HALF_DAY = 720, MORNING = 360, LOW_FOR = 72, MIDDLE = SKY_RING / 2, WAY = 6 };
    const Sheet s = { picture, pitch };
    int since = (sky->hour * 60 + sky->minute + 2 * HALF_DAY - MORNING) % (2 * HALF_DAY); /* the sun rose, or the moon */
    if (sky->night) since -= HALF_DAY;
    if (since < 0 || since >= HALF_DAY) since = HALF_DAY - 1; /* the text about it is still there */
    const bool low = !sky->night && (since < LOW_FOR || since > HALF_DAY - LOW_FOR);
    const double turn = 3.14159265358979 * since / HALF_DAY;
    const int x = (int)floor(SKY_AT + MIDDLE - WAY * cos(turn)) - 3, y = (int)floor(RING_AT + MIDDLE + 0.5 - WAY * sin(turn)) - 3;
    const int back = sky->night ? BLACK : low ? WINE : BRASS;
    ring(s, SKY_AT, SKY_RING, 0, 697, BLACK, BLACK);
    ring(s, SKY_AT, SKY_RING, 0, 511, back, back);
    for (size_t i = 0; i < sizeof STARS / sizeof *STARS && sky->night; i++) dot(s, SKY_AT + STARS[i][0], RING_AT + STARS[i][1], CREAM);
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++) {
            const char c = (sky->night ? MOON : SUN)[j][i];
            if (c != '.') dot(s, x + i, y + j, !low ? CREAM : c == '1' ? RED : PINK);
        }
    for (int j = 0; j < SKY_RING; j++)
        for (int i = 0; i < SKY_RING; i++) {
            const int across = 2 * i - (SKY_RING - 1), down = 2 * j - (SKY_RING - 1);
            if (j >= ROOFS[i] && across * across + down * down < 511) dot(s, SKY_AT + i, RING_AT + j, j == ROOFS[i] && sky->night ? BRASS : BLACK);
        }
    day(s, rom, within(sky->day, 0, 99));
    ring(s, SKY_AT, SKY_RING, 511, 616, CREAM, BRASS);
}
