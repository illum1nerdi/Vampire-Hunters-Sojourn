#include "scenery.h"

#include <math.h>
#include <string.h>

#include "platform/colors.h"

enum { TILE = 8, COLS_MOST = 4 * SCREEN_COLS, ROWS_MOST = 4 * SCREEN_ROWS + 1, W_MOST = COLS_MOST * TILE, H_MOST = ROWS_MOST * TILE };
enum { TOWNS = 7, FIRST_HOUSE = 8, FRONTS = 5, UNUSED_MANSION = 5 };

#define TAU 6.28318530718f

typedef struct { float r, g, b; } Color;

/* What a painting is of. */
typedef struct { const Rom *rom; int kind, area, section; bool night; Room room; } Place;

/* The room, and what has to be known of all of it before a part can be painted. */
typedef struct {
    Place place;
    int done;                    /* so many steps of the painting */
    bool ready;
    PaletteFit *fit;
    Scenery made;
    int cols, rows, w, h, kind, area, section;
    bool night, indoors, has_sky, has_swamp, has_rock;
    uint8_t tile[ROWS_MOST * COLS_MOST], slot[ROWS_MOST * COLS_MOST], is[ROWS_MOST * COLS_MOST];
    uint8_t value[H_MOST * W_MOST];
    Dot dot[WATER_FRAMES][H_MOST * W_MOST];
    Color own[16];               /* the original's colors here */
    uint8_t number[16];
    Color sky[H_MOST];           /* each line's */
    uint8_t depth[H_MOST][W_MOST]; /* water above */
    uint8_t wet[ROWS_MOST * COLS_MOST]; /* water, also where the original has a waterfall's foot in it */
    float foam[W_MOST];
    int peak_top, peak_end, woods_end; /* lines of the mountains, and the end of the trees and grass under them */
    float shaft_ring[4], shaft_groove[32];
    int shaft_from, shaft_to;
    Dot palette[PALETTES][PALETTE_COLORS];
} Canvas;

/* One is shown, and on the other the next place is painted meanwhile. */
static Canvas canvas[2], *shown = canvas, *r = canvas;

/* ---- Tiles that are something ---- */

#define AMONG(tile, ...) (memchr((const uint8_t[]){ __VA_ARGS__ }, tile, sizeof((const uint8_t[]){ __VA_ARGS__ })) != NULL)

static bool between(uint8_t tile, uint8_t first, uint8_t last) { return tile >= first && tile <= last; }
static bool in_the_open(void) { return r->kind == KIND_WOODS || r->kind == KIND_MARSH || r->kind == KIND_LATER_WOODS; }

/* Behind a mansion's window it stays black: its frame is on both sides. */
static bool is_opening(int row, int col) {
    for (int left = col - 2; left < col; left++) {
        if (left < 0 || left + 3 >= r->cols) continue;
        const uint8_t *t = r->tile + row * r->cols + left;
        if ((t[0] == 0x94 || t[0] == 0xA3) && !t[1] && !t[2] && (t[3] == 0x94 || t[3] == 0xC1)) return true;
    }
    return false;
}

static uint8_t what_is(int row, int col) {
    const uint8_t t = r->tile[row * r->cols + col];
    const int slot = r->slot[row * r->cols + col];
    uint8_t is = 0;
    if (slot == 0 && (between(t, 0xF6, 0xF9) || (r->kind == KIND_MANSION && (between(t, 0xD9, 0xDC) || between(t, 0xFB, 0xFE))))) is |= IS_BLOCK;
    if (slot == 0 && (r->kind == KIND_CASTLE ? between(t, 0xB0, 0xBD) : r->kind == KIND_MANSION && r->area >= FRONTS && between(t, 0xB0, 0xB3))) is |= IS_SHAFT;
    if (slot == 2 && (r->kind == KIND_TOWN ? t == 0xA0 : in_the_open() && AMONG(t, 0x95, 0x89, 0x8A, 0x8B))) is |= IS_SKY;
    if (slot == 3) {
        if ((r->kind == KIND_WOODS && between(t, 0xDA, 0xDC)) || (r->kind == KIND_MARSH && between(t, 0xE0, 0xE2))) is |= IS_SWAMP | IS_WATER;
        else if (r->kind == KIND_TOWN ? between(t, 0xDA, 0xDB) : r->kind == KIND_MANSION ? between(t, 0xDD, 0xE0) : r->kind != KIND_CASTLE && between(t, 0x96, 0x99)) is |= IS_WATER;
    }
    if (r->kind == KIND_MANSION && is_opening(row, col)) is |= IS_OPEN;
    return is;
}

static void read_room(const Rom *rom, const Room *room, Tiles tiles) {
    r->cols = room->width * SCREEN_COLS, r->rows = room->height * SCREEN_ROWS + 1;
    r->w = r->cols * TILE, r->h = r->rows * TILE;
    r->has_sky = r->has_swamp = r->has_rock = false;
    for (int row = 0; row < r->rows; row++)
        for (int col = 0; col < r->cols; col++) {
            int slot;
            const uint8_t tile = world_tile(rom, room, col, row, &slot);
            r->tile[row * r->cols + col] = tile, r->slot[row * r->cols + col] = (uint8_t)slot;
            const uint8_t *from = tiles.scene + tile * 16;
            for (int i = 0; i < TILE * TILE; i++) {
                const int bit = 7 - i % TILE;
                r->value[(row * TILE + i / TILE) * r->w + col * TILE + i % TILE] = (uint8_t)((from[i / TILE] >> bit & 1) | (from[i / TILE + 8] >> bit & 1) << 1);
            }
        }
    for (int row = 0; row < r->rows; row++)
        for (int col = 0; col < r->cols; col++) {
            const int at = row * r->cols + col;
            r->is[at] = what_is(row, col);
            r->has_sky |= r->is[at] & IS_SKY, r->has_swamp |= r->is[at] & IS_SWAMP;
            r->has_rock |= r->slot[at] == 2 && ((r->kind == KIND_WOODS && between(r->tile[at], 0xB7, 0xB9)) || (r->kind == KIND_MARSH && between(r->tile[at], 0xB8, 0xBB)));
            bool empty = !(r->is[at] & (IS_SKY | IS_OPEN));
            for (int i = 0; empty && i < TILE * TILE; i++) empty = !r->value[(row * TILE + i / TILE) * r->w + col * TILE + i % TILE];
            if (empty) r->is[at] |= IS_EMPTY;
        }
    for (int i = 0; in_the_open() && r->has_sky && i < r->rows * r->cols; i++)
        if (r->slot[i] == 2 && between(r->tile[i], 0x7A, 0x88)) r->is[i] |= IS_PEAK;
}

/* ---- Colors ---- */

static Color color_of(uint8_t number) {
    const uint32_t c = nes_color[number & 0x3F];
    return (Color){ (float)(c >> 16) / 255, (float)(c >> 8 & 255) / 255, (float)(c & 255) / 255 };
}
static float light_of(Color c) { return .299f * c.r + .587f * c.g + .114f * c.b; }
static Color scaled(Color c, float k) { return (Color){ c.r * k, c.g * k, c.b * k }; }
static Color sum(Color a, Color b) { return (Color){ a.r + b.r, a.g + b.g, a.b + b.b }; }
static Color times(Color a, Color b) { return (Color){ a.r * b.r, a.g * b.g, a.b * b.b }; }
static Color mix(Color a, Color b, float part) { return sum(scaled(a, 1 - part), scaled(b, part)); }
static float clip(float v, float least, float most) { return v < least ? least : v > most ? most : v; }
static float rise(float v, float from, float to) {
    const float t = clip((v - from) / (to - from), 0, 1);
    return t * t * (3 - 2 * t);
}
/* 1 and turned a little to another color: white with so much of it. */
static Color turned(Color to, float part) { return (Color){ 1 + (to.r - 1) * part, 1 + (to.g - 1) * part, 1 + (to.b - 1) * part }; }

/* ---- What all of the room tells ---- */

/* From the sky's upper color to its lower one the original goes in stripes. They stay, each a step on the way. */
static void plan_sky(void) {
    int number[H_MOST], upper = -1, first_other = -1, last_upper = 0, last = 0;
    const Color base = r->own[9];
    if (!r->has_sky || r->kind == KIND_TOWN) return;
    for (int y = 0; y < r->h; y++) {
        int count[4] = { 0 }, best = 0;
        bool any = false;
        for (int x = 0; x < r->w; x++) {
            const uint8_t is = r->is[y / TILE * r->cols + x / TILE], value = r->value[y * r->w + x];
            if (is & IS_SKY) count[value]++, any = true;
            if (is & IS_SKY || (is & IS_PEAK && value == 1)) last = y;
        }
        for (int i = 1; i < 4; i++)
            if (count[i] > count[best]) best = i;
        number[y] = any ? r->number[8 + best] : -1;
        if (number[y] >= 0 && upper < 0) upper = number[y];
        if (number[y] >= 0 && number[y] == upper) last_upper = y + 1;
        if (number[y] >= 0 && number[y] != upper && first_other < 0) first_other = y;
    }
    if (first_other < 0) first_other = last_upper;
    const Color top = color_of((uint8_t)upper);
    const Color deep = r->night ? sum(base, (Color){ .03f, .05f, .12f }) : times(base, (Color){ .80f, .76f, .90f });
    for (int y = 0; y < r->h; y++) {
        Color c = top;
        if (y >= first_other) {
            const float left = 1 - powf(clip((float)(y - first_other) / (float)(last_upper - first_other + 26), 0, 1), .8f);
            c = mix(base, top, left * .30f);
        }
        c = mix(c, deep, clip((float)(y - last_upper - 10) / (float)(last - last_upper - 10 > 0 ? last - last_upper - 10 : 1), 0, 1));
        if (number[y] == upper && y >= first_other) c = mix(top, c, .3f * (float)(y - first_other) / (float)(last_upper - first_other));
        r->sky[y] = c;
    }
}

static void plan_mountains(void) {
    r->peak_top = r->h, r->peak_end = r->woods_end = 0;
    for (int row = 0; row < r->rows; row++)
        for (int col = 0; col < r->cols; col++) {
            const int at = row * r->cols + col;
            if (r->is[at] & IS_PEAK) {
                if (row * TILE < r->peak_top) r->peak_top = row * TILE;
                r->peak_end = (row + 1) * TILE;
            }
            if (in_the_open() && row < SCREEN_ROWS && r->slot[at] == 2 && between(r->tile[at], 0x76, 0x8F)) r->woods_end = (row + 1) * TILE;
        }
}

/* A column's part across, in fours of tiles, and where the original has its grooves and rings. */
static int shaft_across(uint8_t tile, int x) {
    static const uint8_t PART[14] = { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 1, 2, 3 };
    return PART[tile - 0xB0] * TILE + x % TILE;
}

static void plan_shafts(void) {
    float lit[32] = { 0 }, ring[4] = { 0 };
    int seen[32] = { 0 }, ringed[4] = { 0 };
    for (int at = 0; at < r->rows * r->cols; at++) {
        if (!(r->is[at] & IS_SHAFT) || r->tile[at] > 0xB3) continue;
        for (int i = 0; i < TILE * TILE; i++) {
            const int y = at / r->cols * TILE + i / TILE, x = at % r->cols * TILE + i % TILE, across = shaft_across(r->tile[at], x);
            const uint8_t value = r->value[y * r->w + x];
            seen[across]++, lit[across] += value != 0;
            ringed[y % 4]++, ring[y % 4] += value ? light_of(r->own[value]) : 0;
        }
    }
    r->shaft_from = 32, r->shaft_to = 0;
    for (int i = 0; i < 32; i++) {
        const bool on = seen[i] && lit[i] / (float)seen[i] > .02f;
        r->shaft_groove[i] = on ? 1 : .72f;
        if (on && i < r->shaft_from) r->shaft_from = i;
        if (on) r->shaft_to = i + 1;
    }
    float least = 1e9f, most = 0;
    for (int i = 0; i < 4; i++) {
        if (ringed[i]) ring[i] /= (float)ringed[i];
        if (ring[i] < least) least = ring[i];
        if (ring[i] > most) most = ring[i];
    }
    for (int i = 0; i < 4; i++) r->shaft_ring[i] = most - least > 1e-6f ? .55f + .33f * (ring[i] - least) / (most - least) : 1;
}

enum { LAMP = 0xD6, LAMP_FOOT = 0xD7 };

/* The candles in the houses always burn, those outside only at night. */
static void find_lamps(void) {
    r->made.lamps = 0;
    if (r->kind != KIND_TOWN || !(r->area >= FIRST_HOUSE || (r->area < TOWNS && r->night))) return;
    for (int row = 0; row + 1 < r->rows; row++)
        for (int col = 0; col + 1 < r->cols; col++) {
            const uint8_t *t = r->tile + row * r->cols + col;
            if (t[0] != LAMP || t[1] != LAMP || t[r->cols] != LAMP_FOOT || r->made.lamps == LAMPS_MOST) continue;
            r->made.lamp[r->made.lamps].x = (col + 1) * TILE, r->made.lamp[r->made.lamps++].y = (row + 1) * TILE;
        }
}

enum { DEEPEST = 60 };

static void plan_water(void) {
    enum { FOOT = 0xC0, SPREADS = 9 };
    static uint8_t foot[COLS_MOST];
    uint8_t run[W_MOST] = { 0 };
    memset(foot, 0, sizeof foot);
    for (int at = 0; at < r->rows * r->cols; at++) {
        const bool falls = r->kind == KIND_MARSH && !r->has_swamp && r->slot[at] == 3 && r->tile[at] == FOOT;
        r->wet[at] = falls || r->is[at] & IS_WATER;
        foot[at % r->cols] |= falls;
    }
    for (int y = 0; y < r->h; y++) {
        memcpy(r->depth[y], run, (size_t)r->w);
        for (int x = 0; x < r->w; x++) run[x] = !r->wet[y / TILE * r->cols + x / TILE] ? 0 : run[x] < DEEPEST ? run[x] + 1 : DEEPEST;
        /* A pool is as deep everywhere as at its deepest. */
        for (int from = 0, to; from < r->w; from = to + 1) {
            uint8_t most = 0;
            for (to = from; to < r->w && run[to]; to++)
                if (run[to] > most) most = run[to];
            memset(run + from, most, (size_t)(to - from));
        }
    }
    float all = 0;
    for (int i = -SPREADS; i <= SPREADS; i++) all += expf(-(float)(i * i) / 12.5f);
    for (int x = 0; x < r->w; x++) {
        r->foam[x] = 0;
        for (int i = -SPREADS; i <= SPREADS; i++) {
            const int from = x + i < 0 ? 0 : x + i >= r->w ? r->w - 1 : x + i;
            if (foot[from / TILE]) r->foam[x] += expf(-(float)(i * i) / 12.5f) / all;
        }
    }
}

/* ---- Painting ---- */

/* The room is painted in parts, each with so much around it as its edges need. */
enum { EDGE = 24, PART_W = SCREEN_WIDTH, PART_H = SCREEN_HEIGHT + TILE, ACROSS = PART_W + 2 * EDGE, DOWN = PART_H + 2 * EDGE, DOTS = ACROSS * DOWN };
typedef float Plane[DOTS];
typedef struct { Plane r, g, b; } Planes;

static Color get(const Planes *p, int i) { return (Color){ p->r[i], p->g[i], p->b[i] }; }
static void put(Planes *p, int i, Color c) { p->r[i] = c.r, p->g[i] = c.g, p->b[i] = c.b; }

static void blur(const float *restrict from, float *restrict to, float spread) {
    enum { MOST = 12 };
    static float half[DOTS];
    float k[MOST + 1], all = 0;
    const int n = (int)(spread * 3.5f + 1);
    for (int i = 0; i <= n; i++) k[i] = expf(-(float)(i * i) / (2 * spread * spread)), all += i ? 2 * k[i] : k[i];
    for (int i = 0; i <= n; i++) k[i] /= all;
    for (int y = 0; y < DOWN; y++) {
        float *restrict out = half + y * ACROSS;
        const float *restrict in = from + y * ACROSS;
        for (int x = 0; x < ACROSS; x++) out[x] = in[x] * k[0];
        for (int i = 1; i <= n; i++) {
            const float *up = from + (y - i < 0 ? 0 : y - i) * ACROSS, *down = from + (y + i >= DOWN ? DOWN - 1 : y + i) * ACROSS;
            for (int x = 0; x < ACROSS; x++) out[x] += (up[x] + down[x]) * k[i];
        }
    }
    for (int y = 0; y < DOWN; y++) {
        float line[ACROSS + 2 * MOST];
        const float *in = half + y * ACROSS;
        float *restrict out = to + y * ACROSS;
        memcpy(line + n, in, ACROSS * sizeof *in);
        for (int i = 0; i < n; i++) line[i] = in[0], line[n + ACROSS + i] = in[ACROSS - 1];
        for (int x = 0; x < ACROSS; x++) out[x] = line[n + x] * k[0];
        for (int i = 1; i <= n; i++)
            for (int x = 0; x < ACROSS; x++) out[x] += (line[n + x - i] + line[n + x + i]) * k[i];
    }
}

static void blur_all(const Planes *from, Planes *to, float spread) {
    blur(from->r, to->r, spread), blur(from->g, to->g, spread), blur(from->b, to->b, spread);
}

/* How many dots in a row are solid from here on in one direction, nine at most. */
enum { REACH = 9 };
static void count_solid(const bool *solid, uint8_t *out, int dx, int dy) {
    const int next = dy * ACROSS + dx;
    const bool back = next > 0;
    for (int n = 0; n < DOTS; n++) {
        const int i = back ? DOTS - 1 - n : n, x = i % ACROSS + dx, y = i / ACROSS + dy;
        const int beyond = x < 0 || x >= ACROSS || y < 0 || y >= DOWN ? 0 : out[i + next];
        out[i] = (uint8_t)(!solid[i] ? 0 : beyond < REACH ? beyond + 1 : REACH);
    }
}

/* The part's own planes. */
static struct {
    uint8_t value[DOTS], number[DOTS], is[DOTS], tile[DOTS];
    bool lit[DOTS], solid[DOTS], filled[DOTS];
    uint8_t up[DOTS], down[DOTS], left[DOTS], right[DOTS];
    Planes own, lit_own, soft, near, color, out;
    Plane lone, dots, cover, light, near_part, shade, ledge, pool, glow, work;
} p;

typedef struct { int x, y; } Spot; /* the room's dot at the part's corner */

static int inside(int v, int size) { return v < 0 ? 0 : v >= size ? size - 1 : v; }

static void read_part(Spot at) {
    for (int y = 0; y < DOWN; y++) {
        const int from_y = inside(at.y + y, r->h);
        for (int x = 0; x < ACROSS; x++) {
            const int from_x = inside(at.x + x, r->w), i = y * ACROSS + x, tile = from_y / TILE * r->cols + from_x / TILE;
            const uint8_t value = r->value[from_y * r->w + from_x], color = (uint8_t)(r->slot[tile] * 4 + value);
            p.value[i] = value, p.is[i] = r->is[tile], p.tile[i] = r->tile[tile];
            p.number[i] = value ? r->number[color] : BLACK;
            put(&p.own, i, value ? r->own[color] : (Color){ 0 });
            p.lit[i] = value && !(p.is[i] & IS_SKY);
            put(&p.lit_own, i, p.lit[i] ? get(&p.own, i) : (Color){ 0 });
        }
    }
}

/* The original's dots and lattices stood for shades between its colors: here they become those shades. Only a real
 * checkerboard counts; ragged bricks and leaves keep their edges. */
static void mix_dots(void) {
    const int kin_for_one = r->kind == KIND_WOODS || r->kind == KIND_MARSH ? 2 : 3;
    static Plane lit, soft_lit, near_lit;
    for (int i = 0; i < DOTS; i++) {
        const int x = i % ACROSS, y = i / ACROSS, l = x ? -1 : 0, rt = x + 1 < ACROSS, u = y ? -ACROSS : 0, d = y + 1 < DOWN ? ACROSS : 0;
        const uint8_t n = p.value[i] ? p.number[i] : 0;
#define SAME(at) ((p.value[at] ? p.number[at] : 0) == n)
        const int lone = !SAME(i + l) + !SAME(i + rt) + !SAME(i + u) + !SAME(i + d);
        const int kin = SAME(i + u + l) + SAME(i + u + rt) + SAME(i + d + l) + SAME(i + d + rt);
#undef SAME
        p.lone[i] = (float)lone;
        p.work[i] = lone >= 3 && kin >= kin_for_one;
        lit[i] = p.lit[i];
    }
    blur(p.work, p.dots, 1.6f);
    blur_all(&p.lit_own, &p.soft, 1.25f);
    blur(lit, soft_lit, 1.25f);
    blur_all(&p.lit_own, &p.near, .8f);
    blur(lit, near_lit, .8f);
    for (int i = 0; i < DOTS; i++) {
        const bool sky = p.is[i] & IS_SKY;
        float dots = sky ? 0 : rise(p.dots[i], .12f, .38f);
        if (p.lone[i] >= 4 && p.lit[i] && dots < .45f) dots = .45f;
        const float cover = lit[i] * (1 - dots) + soft_lit[i] * dots;
        const Color soft = scaled(get(&p.soft, i), dots);
        Color c = sum(scaled(get(&p.own, i), 1 - dots), soft);
        /* A little of what is beside it, so that two colors side by side turn into a ramp. */
        if (p.lit[i]) c = sum(scaled(c, .60f), scaled(get(&p.near, i), .40f * fmaxf(cover, .9f) / fmaxf(near_lit[i], 1e-3f)));
        p.filled[i] = !p.lit[i] && dots > .05f && !sky && !(p.is[i] & IS_OPEN);
        if (p.filled[i]) c = soft;
        put(&p.color, i, c);
        p.solid[i] = cover > .45f && !sky;
        p.work[i] = light_of(c);
    }
}

static float edge_light(int count, float soft) { return expf(-(float)((count > 1 ? count : 1) - 1) / soft); }

/* Shadows under ledges, over the whole height of what throws them. */
static void find_ledges(Spot at) {
    enum { SEEN_ABOVE = 40, FAR = 99, N = 6 };
    int since[ACROSS];
    float under[FAR + 1], k[N + 1], all = 0;
    for (int i = 0; i <= FAR; i++) under[i] = !i || i >= SEEN_ABOVE ? 1 : 1 - .52f * expf(-(float)i / 9);
    for (int i = 0; i <= N; i++) k[i] = expf(-(float)(i * i) / 4.5f), all += i ? 2 * k[i] : k[i];
    for (int i = 0; i <= N; i++) k[i] /= all;
    for (int x = 0; x < ACROSS; x++) since[x] = FAR;
    for (int y = -SEEN_ABOVE; y < DOWN; y++) {
        float line[ACROSS + 2 * N];
        const int room_y = at.y + y;
        for (int x = 0; x < ACROSS; x++) {
            const bool block = room_y >= 0 && r->is[inside(room_y, r->h) / TILE * r->cols + inside(at.x + x, r->w) / TILE] & IS_BLOCK;
            since[x] = block ? 0 : since[x] < FAR ? since[x] + 1 : FAR;
        }
        if (y < 0) continue;
        for (int x = 0; x < ACROSS + 2 * N; x++) line[x] = under[since[inside(x - N, ACROSS)]];
        float *restrict out = p.ledge + y * ACROSS;
        for (int x = 0; x < ACROSS; x++) out[x] = line[N + x] * k[0];
        for (int i = 1; i <= N; i++)
            for (int x = 0; x < ACROSS; x++) out[x] += (line[N + x - i] + line[N + x + i]) * k[i];
    }
}

/* Large pools of light and dark. */
static void find_pools(Spot at) {
    float a[ACROSS], b[ACROSS], c[ACROSS], d[ACROSS];
    const float q = TAU / 256;
    for (int x = 0; x < ACROSS; x++) {
        const float along = (float)(at.x + x) * q;
        a[x] = sinf(along * 3), b[x] = cosf(along * 3), c[x] = sinf(sinf(along * 2)), d[x] = cosf(sinf(along * 2));
    }
    for (int y = 0; y < DOWN; y++) {
        const float down = (float)(at.y + y) * q, bend = 1.3f * sinf(down * 2), lean = down * 3 + .8f;
        const float s = sinf(bend), k = cosf(bend), s2 = sinf(lean), k2 = cosf(lean);
        for (int x = 0; x < ACROSS; x++) p.pool[y * ACROSS + x] = (a[x] * k + b[x] * s) * (s2 * d[x] + k2 * c[x]);
    }
}

/* Everything is lit from the upper left: a bright rim up and left, a dark one down and right, and flat between. */
static void find_shade(Spot at) {
    float top[REACH + 1], bottom[REACH + 1];
    for (int i = 0; i <= REACH; i++) top[i] = edge_light(i, .9f), bottom[i] = edge_light(i, 1.5f);
    blur(p.work, p.light, .7f);
    count_solid(p.solid, p.up, 0, -1), count_solid(p.solid, p.down, 0, 1), count_solid(p.solid, p.left, -1, 0), count_solid(p.solid, p.right, 1, 0);
    find_ledges(at);
    find_pools(at);
    const float pools = .13f * (r->kind < KIND_WOODS || r->kind == KIND_CASTLE ? 1 : .5f);
    for (int i = 0; i < DOTS; i++) {
        const int x = i % ACROSS, y = i / ACROSS;
        const float across = (p.light[x + 1 < ACROSS ? i + 1 : i] - p.light[x ? i - 1 : i]) / 2, along = (p.light[y + 1 < DOWN ? i + ACROSS : i] - p.light[y ? i - ACROSS : i]) / 2;
        const float grain = clip((along * .85f + across * .5f) * 1.5f, -.35f, .35f);
        const float up = p.up[i], down = p.down[i], left = p.left[i], right = p.right[i];
        const float tilt = ((down - up) / (down + up + 1e-6f) * .6f + (right - left) / (right + left + 1e-6f) * .4f) * .10f;
        float shade = 1 + .27f * (top[p.up[i]] + .55f * top[p.left[i]]) - .27f * (bottom[p.down[i]] + .65f * bottom[p.right[i]]) + grain * .8f + tilt;
        shade = fmaxf(shade, .42f) * p.ledge[i] * (1 + pools * p.pool[i]);
        if (p.is[i] & IS_PEAK) {
            /* Mountains are planes: snow in the light on the left, slopes in shadow, darker toward the foot. */
            const float foot = clip((float)(at.y + y - r->peak_top) / (float)(r->peak_end - r->peak_top), 0, 1);
            const bool snow = r->night ? p.value[i] == 3 : light_of(get(&p.own, i)) > .6f;
            shade = snow ? 1.04f - .0375f * fminf(left, 8) : 1.14f - .48f * foot + .16f * top[p.up[i]] + .08f * top[p.left[i]] - .20f * edge_light(p.down[i], 1.2f) - .12f * edge_light(p.right[i], 1.2f);
            put(&p.color, i, get(&p.own, i));
        }
        if (p.is[i] & IS_BLOCK) {
            const float in_x = (float)((at.x + x) & 15) / 15, in_y = (float)((at.y + y) & 15) / 15;
            shade = fminf(shade, 1.5f) * (.92f - .30f * (in_x * .45f + in_y * .75f)) * (r->night ? 1.1f : 1);
        } else shade = fminf(shade, 1.55f);
        p.shade[i] = shade;
    }
}

/* Shadows turn cool, light turns warm. */
static void light_up(void) {
    const Color cool = { .86f, .93f, 1.13f }, warm = r->night ? (Color){ .98f, 1.02f, 1.05f } : (Color){ 1.06f, 1.01f, .90f };
    for (int i = 0; i < DOTS; i++) {
        const float s = clip(p.shade[i], .12f, 1.9f), bright = clip((s - 1) * 1.4f, 0, 1);
        const Color c = get(&p.color, i);
        Color out = times(times(scaled(c, s), turned(cool, clip((1 - s) * 1.5f, 0, 1))), turned(warm, bright));
        const float more = bright * .05f * fmaxf(c.r, fmaxf(c.g, c.b));
        out = sum(out, (Color){ more, more, more });
        const float grey = light_of(out);
        put(&p.out, i, scaled(mix((Color){ grey, grey, grey }, out, .93f), .97f));
    }
}

/* Columns: one round shaft across their whole width. */
static void light_shafts(Spot at) {
    const bool castle = r->kind == KIND_CASTLE;
    const Color stone = color_of(0x10);
    Color tone = r->own[1];
    for (int i = 2; i < 4; i++)
        if (light_of(r->own[i]) > light_of(tone)) tone = r->own[i];
    if (castle && !r->night) tone = stone;
    for (int i = 0; i < DOTS; i++) {
        if (!(p.is[i] & IS_SHAFT)) continue;
        const uint8_t tile = p.tile[i];
        const int across = shaft_across(tile, at.x + EDGE * TILE + i % ACROSS), y = at.y + i / ACROSS;
        const float side = clip(2 * ((float)across + .5f - (float)r->shaft_from) / (float)(r->shaft_to - r->shaft_from) - 1, -1, 1);
        const float arc = .13f + .87f * powf(clip(-.60f * side + .80f * sqrtf(1 - side * side), 0, 1), 1.15f);
        const Color body = times(scaled(tone, arc * 1.10f), turned((Color){ .90f, .95f, 1.12f }, clip(1.1f - arc * 1.6f, 0, 1)));
        const bool within = tile <= 0xB3 && across >= r->shaft_from && across < r->shaft_to;
        Color out = { 0 };
        if (!castle) {
            if (within) out = scaled(body, r->shaft_ring[y & 3] * r->shaft_groove[across] * (.75f + .25f * p.ledge[i]));
        } else {
            const bool here = within || p.lit[i] || p.lone[i] >= 3;
            const int above = i >= ACROSS ? i - ACROSS : i;
            const bool here_too = p.is[above] & IS_SHAFT && (p.lit[above] || p.lone[above] >= 3 || p.tile[above] <= 0xB3);
            float part = between(tile, 0xB4, 0xB7) ? clip(light_of(get(&p.own, i)) / light_of(stone), .45f, 1) : 1;
            if (tile >= 0xB8 && !here_too) part *= 1.3f;
            if (here) out = scaled(body, part);
            p.filled[i] = true;
        }
        put(&p.out, i, out);
    }
}

/* The original's black stays, but thin cracks take a hint of the stone. */
static void fill_cracks(void) {
    static Planes hint;
    static Plane ring;
    for (int i = 0; i < DOTS; i++) {
        const Color c = get(&p.out, i);
        put(&p.near, i, p.lit[i] ? (Color){ clip(c.r, 0, 1), clip(c.g, 0, 1), clip(c.b, 0, 1) } : (Color){ 0 });
        p.work[i] = p.lit[i];
    }
    blur(p.work, ring, .9f);
    blur_all(&p.near, &hint, .9f);
    for (int i = 0; i < DOTS; i++)
        if (!p.lit[i] && !p.filled[i] && !(p.is[i] & (IS_SKY | IS_OPEN))) put(&p.out, i, scaled(get(&hint, i), .42f * rise(ring[i], .25f, .8f)));
}

static Color faint(int first, float own, Color rest) {
    Color c = scaled(sum(sum(r->own[first], r->own[first + 1]), r->own[first + 2]), 1 / 3.f);
    const float most = fmaxf(fmaxf(c.r, fmaxf(c.g, c.b)), 1e-3f);
    return sum(scaled(c, own / most), scaled(rest, 1 - own));
}

static bool in_front(void) { return r->kind == KIND_MANSION && r->area < FRONTS; }

/* Boulders, lit from above. They repeat after so many dots. */
enum { ROCK = 64 };
static float boulder[ROCK][ROCK];

static void make_boulders(void) {
    const float q = TAU / ROCK;
    for (int y = 0; y < ROCK; y++)
        for (int x = 0; x < ROCK; x++) {
            const float a = (float)x * q, b = (float)y * q, u = a + 1.7f * sinf(b), v = b * 2 + 1.3f * sinf(a * 2);
            const float down = q * (1.7f * cosf(b) * cosf(u) + 2 * cosf(v)), over = q * (cosf(u) + 2.6f * cosf(a * 2) * cosf(v));
            boulder[y][x] = clip(.075f + .025f * (sinf(u) + sinf(v)) + (down + over * .6f) * .45f, 0, .2f);
        }
}

/* The dark behind it all: faint bricks indoors, faint rock in caves, and haze under the mountains. */
static void paint_behind(Spot at) {
    const bool town = r->kind == KIND_TOWN && r->area < TOWNS;
    const bool bricks = r->indoors && !in_front(), rock = in_the_open() && (r->has_rock || r->rows > SCREEN_ROWS + 1);
    /* Out in the open it starts only under the ground. */
    const float from = r->kind == KIND_CASTLE && !r->section ? 222 : rock && !r->has_rock ? 230 : -1;
    for (int i = 0; i < DOTS; i++) p.work[i] = p.is[i] & IS_EMPTY && !town;
    if (bricks || rock) blur(p.work, p.light, 3);
    const Color wall = faint(5, .55f, (Color){ .38f, .42f, .6f }), stone = faint(9, .5f, (Color){ .35f, .45f, .62f });
    Color haze = sum(scaled(r->own[9], .13f), (Color){ .02f, .035f, .09f });
    if (r->night) haze = sum(scaled(haze, .6f), (Color){ 0, .01f, .05f });
    if (rock && !boulder[0][0]) make_boulders();
    for (int y = 0; y < DOWN; y++) {
        const int Y = at.y + y, row = (Y + TILE * EDGE) / TILE - EDGE;
        const float deep = from < 0 ? 1 : rise((float)Y, from, from + 78);
        const float lies = r->has_sky && in_the_open() ? rise((float)Y, (float)r->woods_end - 34, (float)r->woods_end + 2) * (1 - rise((float)Y, (float)r->woods_end + 4, (float)r->woods_end + 62)) : 0;
        for (int x = 0; x < ACROSS; x++) {
            const int i = y * ACROSS + x, X = at.x + x;
            Color out = get(&p.out, i);
            if (lies > 0 && !p.lit[i] && !(p.is[i] & IS_SKY)) {
                const Color h = scaled(haze, lies);
                out = (Color){ fmaxf(out.r, h.r), fmaxf(out.g, h.g), fmaxf(out.b, h.b) };
            }
            if ((bricks || rock) && p.work[i] > 0 && deep > 0) {
                float light;
                if (bricks) {
                    const int along = X + (row & 1) * 8 + 16 * EDGE, brick = along / 16 - EDGE;
                    const bool joint = (Y & 7) == 7 || along % 16 == 15, edge = (Y & 7) == 0 || along % 16 == 0;
                    light = joint ? .02f : .115f + .05f * (float)((((brick * 37 + row * 61) % 17) + 17) % 17) / 17 + .045f * (float)edge;
                    light *= (.75f + .25f * p.pool[i]) * 1.15f;
                } else {
                    light = boulder[Y & (ROCK - 1)][X & (ROCK - 1)];
                }
                out = scaled(bricks ? wall : stone, light * p.ledge[i] * deep * rise(p.light[i], .3f, .95f));
            }
            put(&p.out, i, out);
        }
    }
}

static void paint_sky(Spot at) {
    if (!r->has_sky) return;
    for (int i = 0; i < DOTS; i++) {
        const int y = inside(at.y + i / ACROSS, r->h);
        if (!(p.is[i] & IS_SKY) && !(p.is[i] & IS_PEAK && p.value[i] == 1)) continue;
        if (r->kind != KIND_TOWN) put(&p.out, i, r->sky[y]);
        else if (r->night) put(&p.out, i, scaled(get(&p.own, i), .9f));
        else {
            const float down = (float)(y % SCREEN_HEIGHT) / (SCREEN_HEIGHT - 1);
            put(&p.out, i, sum(scaled(r->own[11], .80f + .13f * down), (Color){ .07f * down, .07f * down, .07f * down }));
        }
    }
}

/* Round light on the walls, orange and then ember red; the glass stays dark. */
static void light_lamps(Spot at) {
    const float reach = r->area < TOWNS ? 72 : 46;
    memset(p.glow, 0, sizeof p.glow);
    for (int n = 0; n < r->made.lamps; n++) {
        const int cx = r->made.lamp[n].x - at.x, cy = r->made.lamp[n].y - at.y, far = (int)reach;
        for (int y = cy - far < 0 ? 0 : cy - far; y < DOWN && y < cy + far; y++)
            for (int x = cx - far < 0 ? 0 : cx - far; x < ACROSS && x < cx + far; x++) {
                const float dx = (float)(x - cx) + .5f, dy = ((float)(y - cy) + .5f) * 1.1f, g = 1 - sqrtf(dx * dx + dy * dy) / reach;
                if (g > p.glow[y * ACROSS + x]) p.glow[y * ACROSS + x] = g;
            }
    }
    for (int i = 0; i < DOTS; i++) {
        const float near = p.glow[i];
        if (near <= 0 || (r->area >= FIRST_HOUSE && p.is[i] & IS_EMPTY)) continue;
        const float g = near * sqrtf(near), own = clip(g * 2.4f, 0, 1);
        Color out = times(get(&p.out, i), (Color){ 1 - .80f * own, 1 - .80f * own, 1 - .93f * own });
        if (p.lit[i] || p.filled[i]) {
            const float wall = .10f + .80f * powf(clip(p.shade[i], 0, 1.6f), 1.3f) * (.35f + light_of(get(&p.own, i)) * 1.6f);
            out = sum(out, scaled(mix((Color){ .78f, .20f, .05f }, (Color){ 1, .52f, .13f }, rise(near, .12f, .85f)), wall * clip(g * 1.75f, 0, 1.2f) * .92f));
        }
        put(&p.out, i, out);
    }
    for (int n = 0; n < r->made.lamps; n++)
        for (int y = -3; y <= 3; y++)
            for (int x = -7; x < 7; x++) {
                const float off = fabsf(fabsf((float)x + .5f) - 4);
                const int px = r->made.lamp[n].x - at.x + x, py = r->made.lamp[n].y - at.y + y;
                if (off >= 2.1f || px < 0 || py < 0 || px >= ACROSS || py >= DOWN) continue;
                put(&p.out, py * ACROSS + px, off < 1.1f && y > -3 && y < 3 ? (Color){ 1, .95f, .66f } : (Color){ 1, .62f, .16f });
            }
}

typedef struct { Color low, middle, high; } WaterColors;

static WaterColors water_colors(void) {
    Color c[3] = { r->own[13], r->own[14], r->own[15] };
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2 - i; j++)
            if (light_of(c[j]) > light_of(c[j + 1])) { const Color swap = c[j]; c[j] = c[j + 1], c[j + 1] = swap; }
    if (!r->has_swamp) return (WaterColors){ scaled(c[0], .62f), light_of(c[0]) > .001f ? mix(c[0], c[1], .25f) : c[1], c[2] };
    if (r->night) return (WaterColors){ c[0], mix(c[0], c[1], .5f), c[2] };
    return (WaterColors){
        sum(scaled(color_of(0x05), .45f), sum(scaled(color_of(0x02), .45f), scaled(color_of(0x04), .25f))),
        mix(color_of(0x15), color_of(0x11), .38f), mix(color_of(0x15), color_of(0x25), .55f),
    };
}

/* What the depth alone tells: how light the water is, and how much of the waves and the foam is left. */
enum { WAVE = 64 };
static float water_light[DEEPEST + 1], water_waves[DEEPEST + 1], water_foam[DEEPEST + 1];

static void make_depths(void) {
    for (int i = 0; i <= DEEPEST; i++) {
        const float d = (float)i;
        water_light[i] = powf(clip(1 - d / 17, 0, 1), 1.15f), water_waves[i] = .13f * expf(-d / 14), water_foam[i] = expf(-d / 5);
    }
}

/* The slow waves of a line. They repeat after so many dots. */
static void make_waves(int y, int frame, float wave[WAVE]) {
    const float ph = (float)frame * TAU / 4, Y = (float)y;
    for (int x = 0; x < WAVE; x++) wave[x] = .5f * sinf((float)x * TAU / 32 + Y * .55f + ph) + .5f * sinf((float)x * TAU / 64 - Y * .9f - ph);
}

/* Darker with the depth, with a few glints. */
static Color water_at(const WaterColors *w, int x, int y, int depth, int frame, float wave) {
    static const struct { int x, line, length, phase; } GLINT[3] = { { 2, 3, 7, 0 }, { 27, 7, 6, 3 }, { 17, 11, 10, 0 } };
    static const int GROWS[4] = { 0, 2, 4, 2 };
    const float d = (float)depth, v = water_light[depth] + wave * water_waves[depth];
    Color c = v > .62f ? mix(w->middle, w->high, .55f * (v - .62f) / .38f) : mix(w->low, w->middle, v / .62f);
    for (int i = 0; i < 3; i++) {
        const int length = GLINT[i].length + GROWS[(frame + GLINT[i].phase) % 4], at = (x - GLINT[i].x + length / 2 + 64) % 32;
        if (depth % 16 == GLINT[i].line && at < length && depth < 22) c = mix(c, w->high, (at < 1 || at >= length - 1 ? .45f : .95f) * (1 - d / 34));
        if (depth % 16 == (GLINT[i].line + 1) % 16 && (at + 1) % 32 < length + 2) c = scaled(c, .78f);
    }
    if (!depth) c = w->high;
    if (depth == 1) c = mix(w->high, w->middle, .5f);
    if (r->foam[x] <= 0) return c;
    const float foam = .8f * clip(r->foam[x] * water_foam[depth] * (.75f + .25f * sinf((float)x * 1.9f + (float)y * 1.1f + (float)frame * TAU / 4)), 0, 1);
    return mix(c, (Color){ 1, 1, 1 }, foam);
}

static Dot dot_of(Color c) {
    return (Dot)(SNES_COLOR | (int)(clip(c.r, 0, 1) * 31 + .5f) << 10 | (int)(clip(c.g, 0, 1) * 31 + .5f) << 5 | (int)(clip(c.b, 0, 1) * 31 + .5f));
}

/* Paints the dots from left, top to right, bottom, no more than a part. */
static void paint_part(int left, int top, int right, int bottom) {
    const Spot at = { left - EDGE, top - EDGE };
    read_part(at);
    mix_dots();
    find_shade(at);
    light_up();
    light_shafts(at);
    fill_cracks();
    paint_behind(at);
    paint_sky(at);
    if (r->made.lamps) light_lamps(at);
    const WaterColors water = water_colors();
    if (!water_light[0]) make_depths();
    for (int y = top; y < bottom && y < r->h; y++) {
        float wave[WATER_FRAMES][WAVE];
        bool waves = false;
        for (int x = left; x < right && x < r->w; x++) {
            const bool wet = r->wet[y / TILE * r->cols + x / TILE];
            const Dot dry = wet ? 0 : dot_of(get(&p.out, (y - at.y) * ACROSS + x - at.x));
            for (int f = 0; wet && !waves && f < WATER_FRAMES; f++) make_waves(y, f, wave[f]);
            waves |= wet;
            for (int f = 0; f < WATER_FRAMES; f++) r->dot[f][y * r->w + x] = wet ? dot_of(water_at(&water, x, y, r->depth[y][x], f, wave[f][x % WAVE])) : dry;
        }
    }
}

/* All that has to be known before the first part. */
static void plan_room(void) {
    static unsigned number;
    const Place *q = &r->place;
    uint8_t own[32];
    r->kind = q->kind, r->area = q->area, r->section = q->section, r->night = q->night;
    r->indoors = r->kind == KIND_MANSION || r->kind == KIND_CASTLE || (r->kind == KIND_TOWN && r->area >= TOWNS);
    world_colors(q->rom, r->kind, r->area, r->section, r->night, own);
    for (int i = 0; i < 16; i++) r->number[i] = own[i] & 0x3F, r->own[i] = color_of(own[i]);
    read_room(q->rom, &q->room, world_tiles(q->rom, r->kind, r->area));
    plan_sky();
    plan_mountains();
    plan_shafts();
    plan_water();
    find_lamps();
    Scenery *made = &r->made;
    made->kind = r->kind, made->area = r->area, made->section = r->section, made->night = r->night;
    made->cols = r->cols, made->rows = r->rows, made->w = r->w, made->h = r->h;
    for (int i = 0; i < WATER_FRAMES; i++) made->frame[i] = r->dot[i];
    made->value = r->value, made->tile = r->tile, made->slot = r->slot, made->is = r->is;
    made->palettes = (const Dot (*)[PALETTE_COLORS])r->palette;
    made->number = ++number;
}

/* One step of the painting: the plan, a part, or something for the palettes. Each takes a few thousandths of a second. */
static void go_on(Canvas *c) {
    r = c;
    const int step = r->done++;
    if (!step) {
        plan_room();
        return;
    }
    const int across = (r->w + PART_W - 1) / PART_W, parts = across * ((r->h + PART_H - 1) / PART_H);
    if (step <= parts) {
        const int left = (step - 1) % across * PART_W, top = (step - 1) / across * PART_H;
        paint_part(left, top, left + PART_W, top + PART_H);
        return;
    }
    if (!r->fit) {
        Dot *const frame[WATER_FRAMES] = { r->dot[0], r->dot[1], r->dot[2], r->dot[3] };
        r->made.off = -1;
        r->fit = palettes_begin(frame, WATER_FRAMES, r->cols, r->rows);
    }
    if (r->fit && palettes_step(r->fit, r->palette, &r->made.off)) return;
    palettes_drop(r->fit);
    r->fit = NULL;
    r->ready = true;
}

/* ---- What is painted when ---- */

static bool same_place(const Place *a, const Place *b) {
    return a->rom == b->rom && a->kind == b->kind && a->area == b->area && a->section == b->section && a->night == b->night
        && a->room.screens == b->room.screens && a->room.width == b->room.width && a->room.height == b->room.height;
}
static bool same_blocks(const Room *a, const Room *b) {
    return a->broken_count == b->broken_count && !memcmp(a->broken, b->broken, a->broken_count * sizeof *a->broken);
}

static bool can_paint(const Place *q) {
    return q->room.width * SCREEN_COLS <= COLS_MOST && q->room.height * SCREEN_ROWS < ROWS_MOST && !(q->kind == KIND_MANSION && q->area == UNUSED_MANSION);
}

static bool is_of(const Canvas *c, const Place *q) { return c->done && same_place(&c->place, q) && same_blocks(&c->place.room, &q->room); }

static void begin(Canvas *c, const Place *q) {
    palettes_drop(c->fit);
    c->fit = NULL;
    c->place = *q;
    c->done = 0;
    c->ready = false;
}

/* A block broke, or came back: only what is around it is painted anew, with the palettes that are there. */
static void mend(Canvas *c, const Place *q) {
    enum { BLOCK = 2 * TILE, AROUND = EDGE, BELOW = 48 };
    static uint8_t before[ROWS_MOST * COLS_MOST], was[ROWS_MOST * COLS_MOST];
    r = c;
    memcpy(before, r->tile, sizeof before), memcpy(was, r->slot, sizeof was);
    r->place = *q;
    plan_room();
    for (int row = 0; row < r->rows; row += 2)
        for (int col = 0; col < r->cols; col += 2) {
            bool same = true;
            for (int i = 0; same && i < 4; i++) {
                const int at = (row + i / 2 < r->rows ? row + i / 2 : row) * r->cols + col + i % 2;
                same = before[at] == r->tile[at] && was[at] == r->slot[at];
            }
            if (same) continue;
            const int left = inside(col * TILE - AROUND, r->w), top = inside(row * TILE - AROUND, r->h);
            const int right = inside(col * TILE + BLOCK + AROUND - 1, r->w) + 1, bottom = inside(row * TILE + BLOCK + BELOW - 1, r->h) + 1;
            paint_part(left, top, right, bottom);
            for (int y = top; y < bottom; y += TILE)
                for (int x = left; x < right; x += TILE) {
                    Dot *tile[WATER_FRAMES];
                    for (int f = 0; f < WATER_FRAMES; f++) tile[f] = r->dot[f] + y * r->w + x;
                    palettes_match(tile, WATER_FRAMES, r->w, r->palette);
                }
        }
}

void scenery_ahead(const Rom *rom, const Room *room, int kind, int area, int section, bool night) {
    const Place place = { rom, kind, area, section, night, *room };
    Canvas *next = &canvas[shown == canvas];
    if (!can_paint(&place) || (shown->ready && is_of(shown, &place))) return;
    if (!is_of(next, &place)) begin(next, &place);
    if (!next->ready) go_on(next);
}

bool scenery_waits(const Rom *rom, const Room *room, int kind, int area, int section, bool night) {
    const Place place = { rom, kind, area, section, night, *room };
    return (canvas[0].ready && is_of(&canvas[0], &place)) || (canvas[1].ready && is_of(&canvas[1], &place));
}

const Scenery *scenery_paint(const Rom *rom, const Room *room, int kind, int area, int section, bool night) {
    const Place place = { rom, kind, area, section, night, *room };
    if (!can_paint(&place)) return NULL;
    if (shown->ready && is_of(shown, &place)) return &shown->made;
    if (shown->ready && same_place(&shown->place, &place)) {
        mend(shown, &place);
        return &shown->made;
    }
    Canvas *next = &canvas[shown == canvas];
    if (!is_of(next, &place)) begin(next, &place);
    while (!next->ready) go_on(next);
    shown = next;
    return &shown->made;
}
