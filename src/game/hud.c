#include "hud.h"

#include <math.h>
#include <string.h>

#include "game.h"

enum { RING_AT = 4, RING = 22, SKY_RING = 26, ITEM = 16 };
enum { BAR_X = RING_AT + RING, BAR_Y = RING / 2, BAR_H = 8, HEARTS_X = BAR_X + 1, HEARTS_Y = BAR_Y + 12, NUMBER_X = BAR_X + 11 };
enum { SKY_AT = 226, DAY_END = 223, DAY_Y = 9 };
enum { DIGIT_TILES = 111 * 32, LETTER_TILES = DIGIT_TILES - 26, BLINK = 16 };

/* A color of the SNES by its usual six digits. */
#define FIFTH(v) (((v) * 31 + 127) / 255)
#define RGB(c) (SNES_COLOR | FIFTH((c) >> 16) << 10 | FIFTH((c) >> 8 & 255) << 5 | FIFTH((c) & 255))
enum { NONE = RGB(0), SHADES = 9 };
/* From dark to light. The light comes from the upper left. */
static const Dot GOLD[SHADES] = { NONE, RGB(0x3A1C00), RGB(0x6B3600), RGB(0x9D5400), RGB(0xB87224), RGB(0xD29A52), RGB(0xEBBC78), RGB(0xFFD59A), RGB(0xFFF0D2) };
static const Dot RED[SHADES] = { NONE, RGB(0x2E0400), RGB(0x500700), RGB(0x730B00), RGB(0x9C1A00), RGB(0xC72E00), RGB(0xE2502C), RGB(0xFF7757), RGB(0xFFB8A4) };

typedef struct { Dot *at; int pitch; } Sheet;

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
/* What the original's pause box has three colors for, nearer to the thing itself, and the color of its light. */
static const struct { int color[3], shine; } ICON_COLORS[WEAPON_COUNT] = {
    [WEAPON_DAGGER] = { { 0x0D57FF, 0xFFFFFF, 0x53AEFF }, 0xFFFFFF }, [WEAPON_SILVER_KNIFE] = { { 0x0D57FF, 0xFFFFFF, 0xABABAB }, 0xFFFFFF },
    [WEAPON_GOLDEN_KNIFE] = { { 0x9D5400, 0xFA9E00, 0xFA9E00 }, 0xFFE070 }, [WEAPON_HOLY_WATER] = { { 0xFF7757, 0xFFFFFF, 0xC72E00 }, 0xFFFFFF },
    [WEAPON_DIAMOND] = { { 0x0D57FF, 0xFFFFFF, 0x53AEFF }, 0xFFFFFF }, [WEAPON_OAK_STAKE] = { { 0x522800, 0xFFD59A, 0x9D5400 }, 0xFFE8B0 },
    [WEAPON_LAURELS] = { { 0x00A300, 0x43F611, 0xC72E00 }, 0xFFFFFF }, [WEAPON_GARLIC] = { { 0xABABAB, 0xFFFFFF, 0xC72E00 }, 0xFFFFFF },
};
/* A shade for each dot, 0 to 8. */
static const char *const HEART[7] = { ".76.65.", "7876554", "6765544", "5655443", ".55443.", "..443..", "...3..." };
/* The bar's pointed end. */
static const char *const TIP[14] = { "000.....", "7650....", "43650...", "000340..", "0800330.", "76500320", "54300320", "0300320.", "000320..", "00320...", "0320....", "4320....", "210.....", "00......" };
static const char *const TINY[10] = { "222"  "2.2"  "2.2"  "2.2"  "222", ".2."  "22."  ".2."  ".2."  "222", "22."  "..2"  ".2."  "2.."  "222", "22."  "..2"  ".2."  "..2"  "22.", "2.2"  "2.2"  "222"  "..2"  "..2",
                                      "222"  "2.."  "22."  "..2"  "22.", ".22"  "2.."  "222"  "2.2"  "222", "222"  "..2"  ".2."  ".2."  ".2.", "222"  "2.2"  "222"  "2.2"  "222", "222"  "2.2"  "222"  "..2"  "22." };

static void dot(Sheet s, int x, int y, int color) { s.at[y * s.pitch + x] = (Dot)color; }

static void box(Sheet s, int x, int y, int w, int h, int color) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) dot(s, x + i, y + j, color);
}

/* A medallion that starts at x and is so wide: its black edge and a beveled ring of two dots, or what is inside of the ring. */
typedef enum { WHEEL_EDGE, WHEEL_RING, WHEEL_INSIDE } WheelPart;
static double far_from(int wide, int i, int j) { return hypot(i - wide / 2.0 + 0.5, j - wide / 2.0 + 0.5); }
static bool in_wheel(int wide, int i, int j, WheelPart part) {
    const double far = far_from(wide, i, j), half = wide / 2.0;
    return part == WHEEL_EDGE ? far < half + 0.2 : part == WHEEL_RING ? far < half - 0.6 && far >= half - 2.6 : far < half - 2.6;
}

static void ring(Sheet s, int x, int wide) {
    for (int j = 0; j < wide; j++)
        for (int i = 0; i < wide; i++) {
            if (!in_wheel(wide, i, j, WHEEL_RING)) continue;
            const double half = wide / 2.0, far = far_from(wide, i, j), lit = -((i - half + 0.5) * 0.6 + (j - half + 0.5) * 0.8) / far;
            const bool outer = far >= half - 1.7;
            dot(s, x + i, RING_AT + j, GOLD[(int)floor((outer ? 4.5 + 3.5 * lit : 3.5 - 2.5 * lit) + 0.5)]);
        }
}

static void wheel_edge(Sheet s, int x, int wide) {
    for (int j = 0; j < wide; j++)
        for (int i = 0; i < wide; i++)
            if (in_wheel(wide, i, j, WHEEL_EDGE)) dot(s, x + i, RING_AT + j, NONE);
}

/* A letter or digit of the ROM, or its black edge. shades: one for each of its lines. */
static void sign(Sheet s, const Rom *rom, int number, int at_x, int at_y, bool edge, const char shades[9]) {
    const uint8_t *tile = rom->chr + number * 16;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            if (!((tile[y + 8] & ~tile[y]) >> (7 - x) & 1)) continue;
            if (edge) box(s, at_x + x - 1, at_y + y - 1, 3, 3, NONE);
            else dot(s, at_x + x, at_y + y, GOLD[shades[y] - '0']);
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
                if (edge) box(s, HEARTS_X + x - 1, HEARTS_Y + y - 1, 3, 3, NONE);
                else dot(s, HEARTS_X + x, HEARTS_Y + y, RED[HEART[y][x] - '0']);
            }
        for (int d = 0; d < n; d++) sign(s, rom, DIGIT_TILES + digits[d], NUMBER_X + d * 8, HEARTS_Y, edge, "87765433");
    }
}

/* Two golden rods with rivets, and between them a tube, whose lines are from the top down. */
static void bar(Sheet s, int health, int most, bool dark) {
    enum { LINES = 6, RIVETS = 16 };
    static const Dot FULL[LINES] = { RGB(0xB0140A), RGB(0xD8382A), RGB(0xC01A0E), RGB(0xA01008), RGB(0x780A06), RGB(0x4C0404) };
    static const Dot FULL_END[LINES] = { RGB(0x7B0808), RGB(0x942921), RGB(0x841008), RGB(0x6B0808), RGB(0x520808), RGB(0x310000) };
    static const Dot LOW[LINES] = { RGB(0x5C0806), RGB(0x8C1410), RGB(0x700A08), RGB(0x580806), RGB(0x400404), RGB(0x280202) };
    static const Dot EMPTY[LINES] = { NONE, NONE, RGB(0x1C0202), RGB(0x240202), RGB(0x2E0303), RGB(0x400404) };
    const int from = RING_AT + RING / 2, end = BAR_X + most; /* it starts behind the medallion, so that the two are joined */
    box(s, from, BAR_Y - 3, end - from, BAR_H + 6, NONE);
    box(s, from, BAR_Y - 2, end - from, 1, GOLD[7]);
    box(s, from, BAR_Y - 1, end - from, 1, GOLD[3]);
    box(s, from, BAR_Y + 8, end - from, 1, GOLD[5]);
    box(s, from, BAR_Y + 9, end - from, 1, GOLD[2]);
    for (int x = BAR_X + RIVETS - 1; x < end; x += RIVETS) {
        dot(s, x, BAR_Y - 2, GOLD[1]), dot(s, x + 1, BAR_Y - 2, GOLD[8]), dot(s, x, BAR_Y - 1, GOLD[1]);
        dot(s, x, BAR_Y + 8, GOLD[2]), dot(s, x, BAR_Y + 9, GOLD[1]), dot(s, x + 1, BAR_Y + 9, GOLD[4]);
    }
    for (int j = 0; j < LINES; j++)
        for (int i = 0; i < most; i++) dot(s, BAR_X + i, BAR_Y + 1 + j, i >= health ? EMPTY[j] : dark ? LOW[j] : i == 0 || i == health - 1 ? FULL_END[j] : FULL[j]);
    for (int j = 0; j < 14; j++)
        for (int i = 0; TIP[j][i]; i++)
            if (TIP[j][i] != '.') dot(s, end + i, BAR_Y - 3 + j, GOLD[TIP[j][i] - '0']);
}

void hud_item(Dot *picture, int pitch, int weapon, const uint8_t color[3], int at_x, int at_y) {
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

static Dot mixed(int from, int to, double part) {
    int c[3];
    for (int i = 0; i < 3; i++) c[i] = (int)floor((from >> (16 - i * 8) & 255) * (1 - part) + (to >> (16 - i * 8) & 255) * part + 0.5);
    return dot_rgb(c[0], c[1], c[2]);
}

enum { ICON = 8 };
typedef uint8_t IconDots[ICON][ICON]; /* 1 to 3 for the colors */

/* It glows from its middle. */
static Dot flame_color(IconDots in, int x, int y) {
    enum { MIDDLE = 2 };
    if (in[y][x] == MIDDLE) return y > 3 ? RGB(0xFFF8D8) : RGB(0xFFE070);
    int near = ICON * ICON * 2;
    for (int j = 0; j < ICON; j++)
        for (int i = 0; i < ICON; i++) {
            const int far = (i - x) * (i - x) + (j - y) * (j - y);
            if (in[j][i] == MIDDLE && far < near) near = far;
        }
    return near <= 1 ? RGB(0xFFA800) : near <= 4 ? RGB(0xF06000) : RGB(0xB82000);
}

/* Lighter where a color begins at the upper left and to that side of the whole, darker at the other. */
static Dot icon_color(IconDots in, int weapon, int x, int y) {
    enum { EDGE = 112, SLOPE = 25, DARKNESS = 0x180820 };
    const uint8_t own = in[y][x];
    const int color = ICON_COLORS[weapon].color[own - 1], shine = ICON_COLORS[weapon].shine;
    const int lit = (!x || in[y][x - 1] != own) + (!y || in[y - 1][x] != own), shaded = (x == ICON - 1 || in[y][x + 1] != own) + (y == ICON - 1 || in[y + 1][x] != own);
    const int light = EDGE * (lit - shaded) + SLOPE * (ICON - 1 - x - y);
    return light > 192 ? mixed(color, shine, 0.5) : light > 52 ? mixed(color, shine, 0.2) : light > -88 ? mixed(color, color, 0) : light > -210 ? mixed(color, DARKNESS, 0.28) : mixed(color, DARKNESS, 0.5);
}

/* Laurels and garlic are counted and cost no hearts, so their number stands beside them. */
static void icon(Sheet s, const Rom *rom, int weapon, int count) {
    enum { MIDDLE = RING_AT + RING / 2, COUNT_W = 3, COUNT_H = 5 };
    static const Dot COUNT[COUNT_H] = { RGB(0xFFFFFF), RGB(0xFFFFFF), RGB(0xF0F0F4), RGB(0xD8D8E0), RGB(0xC0C0CC) };
    if (weapon == WEAPON_NONE) return;
    const bool counted = weapon == WEAPON_LAURELS || weapon == WEAPON_GARLIC;
    const uint8_t *tile = rom->chr + icon_tile(rom, weapon) * 16;
    IconDots in;
    for (int y = 0; y < ICON; y++)
        for (int x = 0; x < ICON; x++) in[y][x] = (uint8_t)((tile[y] >> (7 - x) & 1) | (tile[y + 8] >> (7 - x) & 1) << 1);
    for (int y = 0; y < ICON; y++)
        for (int x = 0; x < ICON; x++)
            if (in[y][x]) dot(s, MIDDLE - (counted ? 6 : 4) + x, MIDDLE - 4 + y, weapon == WEAPON_SACRED_FLAME ? flame_color(in, x, y) : icon_color(in, weapon, x, y));
    const char *small = TINY[count < 0 ? 0 : count > 9 ? 9 : count];
    for (int i = 0; i < COUNT_W * COUNT_H && counted; i++)
        if (small[i] == '2') dot(s, MIDDLE + 3 + i % COUNT_W, MIDDLE - 1 + i / COUNT_W, COUNT[i / COUNT_W]);
}

/* The inside of the weapon's medallion is a dark bowl, so its lower right gets the light. */
static void bowl(Sheet s) {
    for (int j = 0; j < RING; j++)
        for (int i = 0; i < RING; i++) {
            const int slope = i + j - (RING - 1); /* of 22 */
            if (in_wheel(RING, i, j, WHEEL_INSIDE)) dot(s, RING_AT + i, RING_AT + j, slope > 6 ? RGB(0x211210) : slope > 2 ? RGB(0x180C0A) : slope > -3 ? RGB(0x100808) : NONE);
        }
}

static int within(int value, int least, int most) { return value < least ? least : value > most ? most : value; }

void hud_draw(const Rom *rom, const HudState *state, Dot *picture, int pitch) {
    const Sheet s = { picture, pitch };
    const int most = within(state->max_health, 0, 96), health = within(state->health, 0, most);
    wheel_edge(s, RING_AT, RING);
    hearts(s, rom, within(state->hearts, 0, 9999));
    bar(s, health, most, health * 4 <= most && state->clock / BLINK % 2);
    bowl(s);
    ring(s, RING_AT, RING);
    icon(s, rom, within(state->weapon, 0, WEAPON_COUNT - 1), state->count);
}

static const char *const SUN[7] = { "..8.7..", ".88876.", "8887766", ".87766.", "7776655", ".76655.", "..6.5.." };
static const char *const MOON[7] = { "..887..", ".887...", "887....", "877....", "776....", ".665...", "..554.." };
/* The row where the roofs of the town start by day, and by night the hills, column by column. */
static const uint8_t ROOFS[SKY_RING] = { 17, 17, 16, 15, 14, 15, 16, 17, 18, 18, 14, 14, 14, 18, 18, 17, 16, 15, 16, 17, 18, 18, 17, 17, 18, 18 };
static const uint8_t STARS[][2] = { { 5, 10 }, { 19, 8 }, { 13, 3 }, { 21, 13 }, { 8, 5 } };

/* All light, because brown gets lost on walls in lamplight. */
static void day(Sheet s, const Rom *rom, int number) {
    int tiles[6], n = 0;
    for (const char *c = "DAY"; *c; c++) tiles[n++] = LETTER_TILES + *c - 'A';
    if (number > 9) tiles[n++] = DIGIT_TILES + number / 10;
    tiles[n++] = DIGIT_TILES + number % 10;
    for (int edge = 1; edge >= 0; edge--)
        for (int i = 0; i < n; i++) sign(s, rom, tiles[i], DAY_END - 8 * (n - i + (i < 3)), DAY_Y, edge, "88777665");
}

void hud_draw_sky(const Rom *rom, const Sky *sky, Dot *picture, int pitch) {
    enum { HALF_DAY = 720, MORNING = 360, LOW_FOR = 72, MIDDLE = SKY_RING / 2, WAY = 6 };
    const Sheet s = { picture, pitch };
    int since = (sky->hour * 60 + sky->minute + 2 * HALF_DAY - MORNING) % (2 * HALF_DAY); /* the sun rose, or the moon */
    if (sky->night) since -= HALF_DAY;
    if (since < 0 || since >= HALF_DAY) since = HALF_DAY - 1; /* the text about it is still there */
    const bool low = !sky->night && (since < LOW_FOR || since > HALF_DAY - LOW_FOR);
    const double turn = 3.14159265358979 * since / HALF_DAY;
    const int x = (int)floor(SKY_AT + MIDDLE - WAY * cos(turn)) - 3, y = (int)floor(RING_AT + MIDDLE + 0.5 - WAY * sin(turn)) - 3;
    enum { BANDS = 7 };
    static const Dot BACK[3][BANDS] = {
        { RGB(0x5C2C00), RGB(0x6B3600), RGB(0x7C4000), RGB(0x8C4A00), RGB(0x9D5400), RGB(0xB06818), RGB(0xC48034) },
        { RGB(0x2E0410), RGB(0x420814), RGB(0x580C14), RGB(0x701410), RGB(0x8C200C), RGB(0xA83408), RGB(0xC44C10) },
        { RGB(0x000008), RGB(0x040414), RGB(0x080820), RGB(0x0C0C2C), RGB(0x101038), RGB(0x161646), RGB(0x1C1C50) },
    };
    const Dot *back = BACK[sky->night ? 2 : low];
    wheel_edge(s, SKY_AT, SKY_RING);
    for (int j = 0; j < SKY_RING; j++)
        for (int i = 0; i < SKY_RING; i++)
            if (in_wheel(SKY_RING, i, j, WHEEL_INSIDE)) dot(s, SKY_AT + i, RING_AT + j, back[within((j - 2) * 5 / 12, 0, BANDS - 1)]);
    for (size_t i = 0; i < sizeof STARS / sizeof *STARS && sky->night; i++) dot(s, SKY_AT + STARS[i][0], RING_AT + STARS[i][1], GOLD[(STARS[i][0] + STARS[i][1]) % 2 ? 7 : 5]);
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++) {
            const char c = (sky->night ? MOON : SUN)[j][i];
            if (c != '.') dot(s, x + i, y + j, (low ? RED : GOLD)[c - '0']);
        }
    /* A step up in the roofs or hills has a little light at its left. */
    for (int j = 0; j < SKY_RING; j++)
        for (int i = 0; i < SKY_RING; i++) {
            const bool top = j == ROOFS[i], step = top && i && ROOFS[i - 1] > j;
            if (j >= ROOFS[i] && in_wheel(SKY_RING, i, j, WHEEL_INSIDE)) dot(s, SKY_AT + i, RING_AT + j, top && sky->night ? GOLD[step ? 4 : 2] : step ? GOLD[2] : NONE);
        }
    day(s, rom, within(sky->day, 0, 99));
    ring(s, SKY_AT, SKY_RING);
}
