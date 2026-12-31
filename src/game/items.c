#include "items.h"

#include <math.h>
#include <string.h>

#include "snes.h"
#include "weapons.h"

/* ---- in the game ---- */

/* How light falls: on something flat, on a ball, on one of glass, on stone, and on wind. */
typedef enum { FLAT, BALL, GLASS, STONE, WIND } Way;
static const struct { uint8_t figure; Way way; } ITEMS[] = {
    { 0x8B, BALL }, { 0x8C, BALL }, { 0x8D, BALL }, /* hearts */
    { 0x30, FLAT }, { 0x3B, GLASS }, { 0xA1, BALL }, { 0xDE, FLAT }, /* a book, the orb, a part of Dracula, the silver cross */
    { 0x1B, STONE }, { 0x43, STONE }, { 0x51, STONE }, { 0x9C, WIND }, { 0x9F, FLAT }, /* moving blocks, the whirlwind, an arrow */
};
enum { ITEM_COUNT = sizeof ITEMS / sizeof *ITEMS };

#define RGB(rgb) (Dot)(SNES_COLOR | (((rgb) >> 16) * 31 + 127) / 255 << 10 | (((rgb) >> 8 & 255) * 31 + 127) / 255 << 5 | (((rgb) & 255) * 31 + 127) / 255)
enum { WHITE = 0x20, OTHER_WHITE = 0x30, RED = 0x16 };
static const Dot WHITES[SNES_RAMP] = { RGB(0x504848), RGB(0x807870), RGB(0xB0A8A0), RGB(0xD8D0C8), RGB(0xF8F8F8) };
static const Dot REDS[SNES_RAMP] = { RGB(0x30060A), RGB(0x5E0C08), RGB(0x961C04), RGB(0xC83000), RGB(0xE8603C) };
static const Dot DARKS[SNES_RAMP] = { RGB(0x000000), RGB(0x180808), RGB(0x2C1210), RGB(0x4C2420), RGB(0x805048) };
static const Dot AIR[SNES_RAMP] = { RGB(0x586078), RGB(0x7880A0), RGB(0xA0A8C0), RGB(0xC8D0E0), RGB(0xF8F8F8) };
/* How much light each shade after the first needs. */
static const double OF_COLOR[SNES_RAMP - 1] = { -.80, -.42, -.10, .62 }, OF_WHITE[SNES_RAMP - 1] = { -.95, -.62, -.28, .08 }, OF_DARK[SNES_RAMP - 1] = { -.12, .28, .62, .86 };

/* The figure's dots, 1 to 3 as in its palette, with a rim of nothing around them. */
enum { MOST = 48, SIDE = MOST + 2 };
typedef struct { int w, h; uint8_t at[SIDE][SIDE]; } Shape;
typedef struct { int up, left, down, right; } Runs;

static bool in(const Shape *s, int x, int y, int c) { return c ? s->at[y][x] == c : s->at[y][x] != 0; }

/* How many dots of the same color, or of the figure for 0, follow in each direction. */
static Runs runs(const Shape *s, int x, int y, int c) {
    Runs r = { 0 };
    while (in(s, x, y - r.up - 1, c)) r.up++;
    while (in(s, x - r.left - 1, y, c)) r.left++;
    while (in(s, x, y + r.down + 1, c)) r.down++;
    while (in(s, x + r.right + 1, y, c)) r.right++;
    return r;
}

/* More light at the edges toward it, less at those away from it. */
static double edge(int toward, int away) { return toward + away ? !toward - !away : 0; }
static double beside_edge(int toward, int away) { return toward + away > 4 ? (toward == 1) * .35 - (away == 1) * .45 : 0; }
static double rims(Runs r) { return .55 * edge(r.up, r.down) + .40 * edge(r.left, r.right) + .55 * beside_edge(r.up, r.down) + .40 * beside_edge(r.left, r.right); }

static double on_ball(const Shape *s, int x, int y) {
    const double nx = (x - 1 - (s->w - 1) / 2.) / (s->w / 2.), ny = (y - 1 - (s->h - 1) / 2.) / (s->h / 2.);
    return (-.56 * nx - .60 * ny + .57 * sqrt(fmin(fmax(1 - nx * nx - ny * ny, .02), 1))) * 1.55 - .62;
}

/* A flat face. The original's cracks are cut into it: their side toward the light is dark, the other one catches it. */
static double on_stone(const Shape *s, int x, int y) {
    enum { FACE = 1, CRACK = 3, BLOCK = 16 };
    const int col = x - 1, row = (y - 1) % BLOCK;
    if (s->at[y][x] != FACE) return .75 - .05 * (col % BLOCK) - .06 * row;
    const bool up = s->at[y - 1][x] == CRACK, left = s->at[y][x - 1] == CRACK, down = s->at[y + 1][x] == CRACK, right = s->at[y][x + 1] == CRACK;
    double light = .30 - .018 * (col % (BLOCK - 1)) - .030 * row;
    if (up && left) light += .45;
    if (up != left && !down && !right) light += .40;
    if ((down || right) && !up && !left) light -= .22;
    return light - (s->at[y + 1][x] ? 0 : .60) - (s->at[y][x + 1] ? 0 : .40);
}

/* Each ring from its left to its right. */
static double on_wind(const Shape *s, int x, int y) {
    int from = 1, to = s->w;
    while (!s->at[y][from]) from++;
    while (!s->at[y][to]) to--;
    const double light = from < to ? .75 - 1.6 * (x - from) / (to - from) : .3;
    const int below = y < s->h ? y + 1 : 1;
    return light - (s->at[y - 1][x] && !s->at[below][x] ? .35 : 0);
}

static Dot shade_of(const Dot ramp[SNES_RAMP], const double from[SNES_RAMP - 1], double light) {
    int shade = 0;
    while (shade < SNES_RAMP - 1 && light >= from[shade]) shade++;
    return ramp[shade];
}

static void paint(const Shape *s, const uint8_t colors[4], Way way, Dot out[SIDE][SIDE]) {
    Dot ramp[4][SNES_RAMP];
    for (int c = 1; c < 4; c++) {
        const uint8_t color = colors[c] & 63;
        if (way == WIND) memcpy(ramp[c], AIR, sizeof AIR);
        else if (color == WHITE || color == OTHER_WHITE) memcpy(ramp[c], WHITES, sizeof WHITES);
        else if (color == RED) memcpy(ramp[c], REDS, sizeof REDS);
        else snes_ramp(color, ramp[c]);
    }
    for (int y = 1; y <= s->h; y++)
        for (int x = 1; x <= s->w; x++) {
            const int c = s->at[y][x];
            if (!c) continue;
            const uint8_t color = colors[c] & 63;
            if (color == BLACK) { /* the outline stays black */
                const Runs r = runs(s, x, y, 0);
                out[y][x] = way == GLASS && r.up && r.left && r.down && r.right ? shade_of(DARKS, OF_DARK, on_ball(s, x, y)) : DARKS[0];
                continue;
            }
            const double rim = rims(runs(s, x, y, c)), slope = -((x - 1 - (s->w - 1) / 2.) / s->w + (y - 1 - (s->h - 1) / 2.) / s->h);
            const double light = way == STONE ? on_stone(s, x, y) : way == WIND ? on_wind(s, x, y) : way == FLAT ? .8 * rim + .28 * slope : .8 * on_ball(s, x, y) + .35 * rim;
            out[y][x] = shade_of(ramp[c], way == WIND || color == WHITE || color == OTHER_WHITE ? OF_WHITE : OF_COLOR, light);
        }
}

bool items_has(uint8_t figure) {
    for (int i = 0; i < ITEM_COUNT; i++)
        if (ITEMS[i].figure == figure) return true;
    return false;
}

/* The figures painted last. Turned ones are painted anew, because the light stays where it is. */
typedef struct { Tiles tiles; uint8_t figure, colors[4]; bool right, used; int left, top; Dot dot[SIDE][SIDE]; } Painted;

static const Painted *painted(const Rom *rom, Tiles tiles, const uint8_t colors[4], uint8_t figure, bool right) {
    enum { KEPT = 32, FAR = 127 };
    static Painted kept[KEPT];
    static int next;
    for (int i = 0; i < KEPT; i++) {
        const Painted *p = &kept[i];
        if (p->used && p->tiles.scene == tiles.scene && p->tiles.sprites == tiles.sprites && p->figure == figure && p->right == right && !memcmp(p->colors + 1, colors + 1, 3)) return p;
    }
    static const Picture open = { .open = true };
    FigurePart part[FIGURE_MOST];
    const int parts = figure_parts(rom, figure, 0, part);
    int left = FAR, top = FAR, last = -FAR, low = -FAR;
    for (int pass = 0; pass < 2; pass++) {
        static Shape shape;
        if (pass) {
            if (last - left >= MOST || low - top >= MOST) return NULL;
            memset(&shape, 0, sizeof shape);
            shape.w = last - left + 1, shape.h = low - top + 1;
        }
        for (int i = parts - 1; i >= 0; i--) {
            const FigurePart at = figure_part_at(&open, part[i], right, 0, 0);
            for (int row = 0; row < 16; row++)
                for (int col = 0; col < 8; col++) {
                    const int c = picture_sprite_dot(tiles, at, col, row), x = at.x + col, y = (int8_t)at.y + row;
                    if (!c) continue;
                    if (pass) shape.at[y - top + 1][x - left + 1] = (uint8_t)c;
                    else left = x < left ? x : left, last = x > last ? x : last, top = y < top ? y : top, low = y > low ? y : low;
                }
        }
        if (!pass) continue;
        Way way = FLAT;
        for (int i = 0; i < ITEM_COUNT; i++)
            if (ITEMS[i].figure == figure) way = ITEMS[i].way;
        Painted *p = &kept[next++ % KEPT];
        *p = (Painted){ .tiles = tiles, .figure = figure, .right = right, .used = true, .left = left, .top = top };
        memcpy(p->colors, colors, sizeof p->colors);
        paint(&shape, colors, way, p->dot);
        return p;
    }
    return NULL;
}

bool items_figure(Picture *out, const Rom *rom, Tiles tiles, const uint8_t colors[32], uint8_t figure, bool right, int blink, int x, int y) {
    if (!items_has(figure)) return false;
    FigurePart part[FIGURE_MOST];
    const int parts = figure_parts(rom, figure, blink, part);
    const Painted *p = painted(rom, tiles, colors + 16 + (part[0].flags & 3) * 4, figure, right);
    if (!p) return false;
    /* Sprite by sprite, because each one wraps around at the picture's edge by itself. */
    static const Picture open = { .open = true };
    for (int i = parts - 1; i >= 0; i--) {
        const FigurePart at = figure_part_at(out, part[i], right, x, y), from = figure_part_at(&open, part[i], right, 0, 0);
        for (int row = 0; row < 16 && at.y + 1 + row < VIEW_H; row++)
            for (int col = 0; col < 8 && at.x + col < VIEW_W; col++)
                if (at.x + col >= 0 && picture_sprite_dot(tiles, at, col, row)) out->dot[at.y + 1 + row][at.x + col] = p->dot[(int8_t)from.y - p->top + row + 1][from.x - p->left + col + 1];
    }
    return true;
}

/* ---- the small pictures ---- */

/* What the original's box has three colors for, nearer to the thing itself, and the color of its light. */
typedef struct { int color[3], shine; } Look;
enum { RELICS = 5, WEAPONS = 7, CRYSTALS = 3, FLAME = RELICS + WEAPON_SACRED_FLAME - 1 };
/* In the order of the original's lists: Dracula's parts and the weapons, then the crystals. */
static const Look LISTED[RELICS + WEAPONS + CRYSTALS] = {
    { { 0x9C7C58, 0xF0E4CC, 0xD0B890 }, 0xFFFFFF }, { { 0x64083C, 0xF8D8D8, 0xD01030 }, 0xFFB0A0 }, { { 0x0D57FF, 0xF0F0F8, 0xC72E00 }, 0xFFFFFF },
    { { 0x0D57FF, 0xF0F0F8, 0xC72E00 }, 0xB8D8FF }, { { 0x5C0C08, 0xFFD060, 0xD01830 }, 0xFFFFFF },
    [RELICS + WEAPON_DAGGER - 1] = { { 0x0D57FF, 0xFFFFFF, 0x53AEFF }, 0xFFFFFF }, [RELICS + WEAPON_SILVER_KNIFE - 1] = { { 0x0D57FF, 0xFFFFFF, 0xABABAB }, 0xFFFFFF },
    [RELICS + WEAPON_GOLDEN_KNIFE - 1] = { { 0x9D5400, 0xFA9E00, 0xFA9E00 }, 0xFFE070 }, [RELICS + WEAPON_HOLY_WATER - 1] = { { 0xFF7757, 0xFFFFFF, 0xC72E00 }, 0xFFFFFF },
    [RELICS + WEAPON_DIAMOND - 1] = { { 0x0D57FF, 0xFFFFFF, 0x53AEFF }, 0xFFFFFF }, [RELICS + WEAPON_OAK_STAKE - 1] = { { 0x522800, 0xFFD59A, 0x9D5400 }, 0xFFE8B0 },
    { { 0xB8C4D8, 0xFFFFFF, 0xE0E8F4 }, 0xFFFFFF }, { { 0x0D57FF, 0xFFFFFF, 0x53AEFF }, 0xFFFFFF }, { { 0xC72E00, 0xFFFFFF, 0xD01830 }, 0xFFC0B0 },
};
static const struct { uint8_t tile; Look look; } OTHERS[] = {
    { 0x58, { { 0x00A300, 0x43F611, 0xC72E00 }, 0xFFFFFF } }, { 0x6D, { { 0xABABAB, 0xFFFFFF, 0xC72E00 }, 0xFFFFFF } }, /* laurels, garlic */
    { 0x5C, { { 0x8890B0, 0xE8E8F0, 0xC72E00 }, 0xFFFFFF } }, { 0x5A, { { 0x2C68D8, 0xF0F4FF, 0xC72E00 }, 0xFFFFFF } }, /* the silk bag, the magic cross */
    { 0x61, { { 0x64083C, 0xF8D8D8, 0xD01030 }, 0xFFB0A0 } }, /* his hearts */
};
enum { WHIP = 0x5B };
static const Look LEATHER = { { 0x7C4818, 0xE0A868, 0xB07038 }, 0xFFE8C0 }, METAL = { { 0x707888, 0xF0F4FF, 0xB0B8C8 }, 0xFFFFFF };

typedef uint8_t Marks[ICON][ICON];

static Dot mixed(int from, int to, double part) {
    int c[3];
    for (int i = 0; i < 3; i++) c[i] = (int)floor((from >> (16 - i * 8) & 255) * (1 - part) + (to >> (16 - i * 8) & 255) * part + 0.5);
    return dot_rgb(c[0], c[1], c[2]);
}

/* Hottest in the middle of its foot. */
static Dot flame_color(const Marks in, int x, int y) {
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
static Dot icon_color(const Marks in, const Look *look, int x, int y) {
    enum { EDGE = 112, SLOPE = 25, DARKNESS = 0x180820 };
    const uint8_t own = in[y][x];
    const int color = look->color[own - 1];
    const int lit = (!x || in[y][x - 1] != own) + (!y || in[y - 1][x] != own), shaded = (x == ICON - 1 || in[y][x + 1] != own) + (y == ICON - 1 || in[y + 1][x] != own);
    const int light = EDGE * (lit - shaded) + SLOPE * (ICON - 1 - x - y);
    return light > 192 ? mixed(color, look->shine, 0.5) : light > 52 ? mixed(color, look->shine, 0.2) : light > -88 ? mixed(color, color, 0) : light > -210 ? mixed(color, DARKNESS, 0.28) : mixed(color, DARKNESS, 0.5);
}

static const Look *look_of(const Rom *rom, uint8_t tile, bool metal, bool *flame) {
    enum { LIST = 0xF033 };
    if (tile == WHIP) return metal ? &METAL : &LEATHER;
    for (unsigned i = 0; i < sizeof LISTED / sizeof *LISTED; i++)
        if (rom_byte(rom, FIXED_BANK, rom_place(rom, LIST) + i) == tile) {
            *flame = i == FLAME;
            return &LISTED[i];
        }
    for (unsigned i = 0; i < sizeof OTHERS / sizeof *OTHERS; i++)
        if (OTHERS[i].tile == tile) return &OTHERS[i].look;
    return NULL;
}

bool items_icon(const Rom *rom, uint8_t tile, bool metal, IconDots out) {
    bool flame = false;
    const Look *look = look_of(rom, tile, metal, &flame);
    if (!look) return false;
    const uint8_t *from = rom->chr + tile * 16;
    Marks in;
    for (int y = 0; y < ICON; y++)
        for (int x = 0; x < ICON; x++) in[y][x] = (uint8_t)((from[y] >> (7 - x) & 1) | (from[y + 8] >> (7 - x) & 1) << 1);
    for (int y = 0; y < ICON; y++)
        for (int x = 0; x < ICON; x++) out[y][x] = !in[y][x] ? 0 : flame ? flame_color(in, x, y) : icon_color(in, look, x, y);
    return true;
}

void items_put_icon(Picture *out, const Rom *rom, uint8_t tile, bool metal, bool painted, int x, int y) {
    static const uint8_t BOX[4] = { BLACK, 0x11, 0x20, 0x15 };
    IconDots icon;
    if (!painted || !items_icon(rom, tile, metal, icon)) {
        picture_tile(out, rom->chr + tile * 16, BOX, (Flip){ false, false }, x, y);
        return;
    }
    for (int j = 0; j < ICON; j++)
        for (int i = 0; i < ICON; i++)
            if (icon[j][i] && y + j >= 0 && y + j < VIEW_H && x + i >= 0 && x + i < VIEW_W) out->dot[y + j][x + i] = icon[j][i];
}
