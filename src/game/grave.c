#include "grave.h"

/* Colors of the scenes. */
enum { SKY = 0x2C, SNOW = 0x20, STONE = 0x10, SHADE = 0x00, HILL = 0x18, HILL_LIGHT = 0x28, LAKE = 0x11, LAKE_DARK = 0x01, GRASS = 0x1A, NIGHT = 0x0C };

static bool within(int x, int y, int r) { return x * x + y * y <= r; }

static uint8_t moon(int x, int y) {
    static const struct { int8_t x, y, r; } SPOT[] = { { -4, -3, 10 }, { 3, 1, 5 }, { -2, 6, 5 }, { 5, -6, 2 } };
    enum { ROUND = 173, LIT = 289 };
    if (!within(x, y, ROUND)) return NIGHT;
    if (!within(x + 5, y + 4, LIT)) return STONE;
    for (unsigned i = 0; i < sizeof SPOT / sizeof *SPOT; i++)
        if (within(x - SPOT[i].x, y - SPOT[i].y, SPOT[i].r)) return STONE;
    return SNOW;
}

void grave_night(Picture *p) {
    enum { MOON_X = 92, MOON_Y = 43, LEFT = 124, RIGHT = 163, TOP = 127, MEADOW = 188, MEADOW_END = 225 };
    static const struct { uint8_t y, from, to; } GLINT[] = { { 177, 86, 99 }, { 179, 89, 95 }, { 179, 101, 104 }, { 181, 83, 92 }, { 183, 90, 101 }, { 185, 87, 91 }, { 185, 96, 99 }, { 187, 92, 96 } };
    static const struct { uint8_t x, y; } STAR[] = { { 58, 70 }, { 110, 28 }, { 72, 31 }, { 122, 92 }, { 236, 34 }, { 52, 82 }, { 150, 29 }, { 246, 92 }, { 119, 60 } };
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const bool grave = x >= LEFT && x <= RIGHT && y >= TOP;
            Dot *dot = &p->dot[y][x];
            switch (*dot) {
            case SKY: *dot = moon(x - MOON_X, y - MOON_Y); break;
            case HILL: *dot = grave ? SHADE : NIGHT; break;
            case HILL_LIGHT: *dot = grave ? STONE : SHADE; break;
            case LAKE: *dot = NIGHT; break;
            case LAKE_DARK: *dot = BLACK; break;
            /* The moon lights a strip of the meadow, narrower as it comes nearer. */
            case GRASS: {
                const int down = y - MEADOW - 2, off = 100 * (x - 100) - 60 * down, half = 2600 - 35 * down;
                *dot = y >= MEADOW && y < MEADOW_END && off < half && -off < half ? STONE : SHADE;
                break;
            }
            }
        }
    for (unsigned i = 0; i < sizeof GLINT / sizeof *GLINT; i++)
        for (int x = GLINT[i].from; x < GLINT[i].to; x++)
            if (p->dot[GLINT[i].y][x] == NIGHT) p->dot[GLINT[i].y][x] = STONE;
    for (unsigned i = 0; i < sizeof STAR / sizeof *STAR; i++)
        if (p->dot[STAR[i].y][STAR[i].x] == NIGHT) p->dot[STAR[i].y][STAR[i].x] = STONE;
}

void grave_earth(Picture *p) {
    enum { LEFT = 120, RIGHT = 168, TOP = 180, BOTTOM = 215, RED = 0x16, RED_LIGHT = 0x26, BROWN = 0x07, BROWN_LIGHT = 0x17 };
    for (int y = TOP; y < BOTTOM; y++)
        for (int x = LEFT; x < RIGHT; x++) {
            Dot *dot = &p->dot[y][x];
            if (*dot == RED) *dot = BROWN;
            else if (*dot == RED_LIGHT) *dot = BROWN_LIGHT;
        }
}

/* ---- ash ---- */

/* The same number for a dot each time, 0 to 255. */
static unsigned chance(int x, int y) {
    unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    n = (n ^ n >> 13) * 1274126177u;
    return (n ^ n >> 16) & 0xFF;
}

static Dot paler(Dot color, int stage) {
    enum { TUNIC = 0x15, TUNIC_DARK = 0x05, HAIR = 0x27, HAIR_PALE = 0x37 };
    if (!stage || color == BLACK || color == SNOW) return color;
    if (stage == ASH_PALE) return color == TUNIC ? TUNIC_DARK : color == HAIR ? HAIR_PALE : color;
    return color == TUNIC ? SHADE : STONE;
}

/* In which of eight steps a dot goes, from 1; the upper ones a little sooner. */
static int goes_at(int x, int y) {
    enum { STEPS = 8, TOP = 180, HIGH = 48 };
    const int down = y < TOP ? 0 : y - TOP >= HIGH ? HIGH - 1 : y - TOP;
    return 1 + ((int)chance(x, y) + down) * STEPS / (256 + HIGH);
}

void grave_ash_of(Picture *out, const Picture *simon, const Picture *shown, Dot young, Dot old, int stage) {
    enum { DRIFTS = 4, ONE_IN = 12 };
    const int step = stage < ASH_FALLS ? 0 : stage - ASH_GRAY;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (simon->dot[y][x] != GRAVE_NOTHING && step < goes_at(x, y)) out->dot[y][x] = shown->dot[y][x];
    /* A few dots drift up before they are gone. */
    for (int y = 0; y < VIEW_H && step; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const int age = step - goes_at(x, y);
            const unsigned way = chance(y, x);
            if (simon->dot[y][x] == GRAVE_NOTHING || simon->dot[y][x] == BLACK || age < 0 || age >= DRIFTS || way % ONE_IN) continue;
            const int to_x = x + (age + 1) * (way & 16 ? 2 : 1), to_y = y - (age + 1) * (3 + (int)(way >> 5) % 3);
            if (to_x < VIEW_W && to_y >= 0) out->dot[to_y][to_x] = age < DRIFTS / 2 ? young : old;
        }
}

void grave_ash(Picture *out, const Picture *simon, int stage) {
    static Picture shown;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) shown.dot[y][x] = paler(simon->dot[y][x], stage);
    grave_ash_of(out, simon, &shown, STONE, SHADE, stage);
}

void grave_hand(Picture *out, const Picture *hand) {
    enum { EARTH = 185, GLOW = 0x03, GLOW_LIGHT = 0x13 };
    for (int y = EARTH; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const Dot color = hand->dot[y][x];
            if (color != GRAVE_NOTHING) out->dot[y][x] = color == GLOW ? BLACK : color == GLOW_LIGHT ? SHADE : color;
        }
}
