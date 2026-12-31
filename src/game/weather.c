#include "weather.h"

#include <math.h>
#include <string.h>

#include "platform/colors.h"

enum { TILE = 8, SCREEN_H = 224, DRIPS_MOST = 64, BUBBLES_MOST = 64, SHAFTS_MOST = 16, FALLS_MOST = 16, FALL_W = 16, COLS_MOST = 4 * SCREEN_COLS, LAMP_FAR = 76 };

typedef struct { float r, g, b; } Paint; /* 0 to 255 each */

/* What moves in the room, found once for each painting. */
static struct {
    unsigned number;
    bool grass, ivy, clouds, fog, graves, veil, leaves;
    Paint leaf[2];               /* the light and the middle shade of the trees' leaves */
    int horizon;                 /* the first line of the mountains */
    int ground[COLS_MOST];       /* the first line of blocks or water under the open air */
    int drips, bubbles, shafts, falls;
    struct { int x, from, to; bool wet; } drip[DRIPS_MOST];
    struct { int from, to, y; } bubble[BUBBLES_MOST];
    struct { int x, top; } shaft[SHAFTS_MOST];
    struct { int x, top, foot; } fall[FALLS_MOST];
} plan;

/* The part of the room that is being drawn. */
static struct { const Scenery *s; Picture *out; int left, top; double t; int tick; } now;

/* ---- Chance and smoothness ---- */

static float chance(int a, int b) {
    uint32_t h = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)(h ^ h >> 16) / 4294967296.f;
}
static float ease(float x) { return x * x * (3 - 2 * x); }
static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }
static int wrapped(int v, int n) { return (v % n + n) % n; }

/* Smooth noise that repeats after n steps across. */
static float noise(double x, float y, int n) {
    const int i = (int)floor(x), j = (int)floorf(y), a = wrapped(i, n), b = wrapped(i + 1, n);
    const float u = ease((float)(x - i)), v = ease(y - (float)j);
    return (chance(a, j) * (1 - u) + chance(b, j) * u) * (1 - v) + (chance(a, j + 1) * (1 - u) + chance(b, j + 1) * u) * v;
}

/* ---- Dots ---- */

static Paint paint_of(Dot dot) {
    if (!(dot & SNES_COLOR)) {
        const uint32_t c = nes_color[dot & 63];
        return (Paint){ (float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255) };
    }
    return (Paint){ (float)(dot >> 10 & 31) * 255 / 31, (float)(dot >> 5 & 31) * 255 / 31, (float)(dot & 31) * 255 / 31 };
}
static int part_of(float v) { return v <= 0 ? 0 : v >= 255 ? 31 : (int)(v * 31 / 255 + .5f); }
static Dot dot_of(Paint p) { return (Dot)(SNES_COLOR | part_of(p.r) << 10 | part_of(p.g) << 5 | part_of(p.b)); }

/* The picture's dot for one of the room, or NULL. */
static Dot *dot_at(int x, int y) {
    if (x < 0 || y < 0 || x >= now.s->w || y >= now.s->h) return NULL;
    x -= now.left, y -= now.top;
    return x < 0 || y < 0 || x >= VIEW_W || y >= VIEW_H ? NULL : &now.out->dot[y][x];
}
static bool in_picture(int x, int y, int reach) {
    return x + reach >= now.left && x - reach < now.left + VIEW_W && y + reach >= now.top && y - reach < now.top + VIEW_H;
}
static void lay(int x, int y, Paint p, float part) {
    Dot *dot = dot_at(x, y);
    if (!dot) return;
    const Paint is = paint_of(*dot);
    *dot = dot_of((Paint){ is.r + (p.r - is.r) * part, is.g + (p.g - is.g) * part, is.b + (p.b - is.b) * part });
}
static Paint dimmed(Paint p, float light) { return (Paint){ p.r * light, p.g * light, p.b * light }; }
static int nearest(float v) { return (int)floorf(v + .5f); }

/* ---- The plan ---- */

static uint8_t is_at(const Scenery *s, int x, int y) { return s->is[y / TILE * s->cols + x / TILE]; }
static bool lit(const Scenery *s, int x, int y) { return s->value[y * s->w + x] != 0; }

static bool in_caves(const Scenery *s) { return s->kind == KIND_WOODS && ((s->area == 3 && s->section < 2) || (s->area == 5 && !s->section)); }
static bool in_ruins(const Scenery *s) { return s->kind == KIND_MARSH && s->area == 3 && s->section == 2; }
/* The five mansions' first areas are the walls with their gates. The areas after them are the rooms inside. */
static bool before_mansion(const Scenery *s) { return s->kind == KIND_MANSION && s->area < 5 && !s->section; }
static bool in_graveyard(const Scenery *s) { return !s->section && ((s->kind == KIND_MARSH && s->area < 2) || (s->kind == KIND_LATER_WOODS && s->area == 3)); }
static bool under_hanging_moss(const Scenery *s) { return s->kind == KIND_WOODS && s->area == 9 && s->section == 2; }

/* Drops hang where stone or moss ends in a tip with a deep fall under it. */
static bool is_tip(const Scenery *s, int x, int y) {
    const int at = y / TILE * s->cols + x / TILE;
    if (!lit(s, x, y) || s->slot[at] != 2 || s->is[at] & IS_WATER) return false;
    if (!in_ruins(s) && !memchr("\xB7\xB8\xB9\xA6\xC6\xC8\xC9", s->tile[at], 7)) return false;
    for (int j = y + 1; j < y + 4; j++)
        for (int i = x - 1; i < x + 2; i++)
            if (lit(s, i, j)) return false;
    return true;
}

static void plan_drips(const Scenery *s) {
    enum { TIPS_MOST = 4096, DEEP = 26, DOTS_FOR_ONE = 11000, APART = 18, ABOVE = 60 };
    static struct { int16_t x, y, to; } tip[TIPS_MOST];
    int tips = 0;
    for (int y = TILE; y < s->h - 40; y++)
        for (int x = 6; x < s->w - 6 && tips < TIPS_MOST; x++) {
            if (!is_tip(s, x, y)) continue;
            int to = y + 1;
            while (to < s->h - 1 && !lit(s, x, to)) to++;
            if (to - y < DEEP || !(is_at(s, x, to) & (IS_BLOCK | IS_WATER))) continue;
            tip[tips].x = (int16_t)x, tip[tips].y = (int16_t)y, tip[tips++].to = (int16_t)to;
        }
    const int wanted = s->w * s->h / DOTS_FOR_ONE;
    for (int n = 0; tips && n < wanted * 12 && plan.drips < wanted && plan.drips < DRIPS_MOST; n++) {
        const int i = (int)(chance(n, 77) * (float)tips) % tips;
        bool free = true;
        for (int j = 0; free && j < plan.drips; j++) {
            const int across = tip[i].x - plan.drip[j].x, down = tip[i].y - plan.drip[j].from;
            free = across >= APART || across <= -APART || down >= ABOVE || down <= -ABOVE;
        }
        if (!free) continue;
        plan.drip[plan.drips].x = tip[i].x, plan.drip[plan.drips].from = tip[i].y, plan.drip[plan.drips].to = tip[i].to;
        plan.drip[plan.drips++].wet = is_at(s, tip[i].x, tip[i].to) & IS_WATER;
    }
}

static void plan_bubbles(const Scenery *s) {
    enum { DOTS_FOR_ONE = 32 };
    for (int row = 1; row < s->rows; row++)
        for (int col = 0, to; col < s->cols; col = to + 1) {
            const uint8_t *is = s->is + row * s->cols;
            for (to = col; to < s->cols && is[to] & IS_SWAMP && !(is[to - s->cols] & IS_SWAMP); to++) {}
            const int wide = (to - col) * TILE;
            for (int n = 0; n < (wide + DOTS_FOR_ONE / 2) / DOTS_FOR_ONE && plan.bubbles < BUBBLES_MOST; n++) {
                plan.bubble[plan.bubbles].from = col * TILE + 6, plan.bubble[plan.bubbles].to = to * TILE - 6;
                plan.bubble[plan.bubbles++].y = row * TILE;
            }
        }
}

/* The broken columns under the open sky crumble. */
static void plan_dust(const Scenery *s) {
    enum { FOOT_ROW = 19 };
    const uint8_t *is = s->is + FOOT_ROW * s->cols;
    for (int col = 0; col + 3 < s->cols && plan.shafts < SHAFTS_MOST; col++) {
        if (!(is[col] & IS_SHAFT) || (col && is[col - 1] & IS_SHAFT)) continue;
        int row = FOOT_ROW;
        while (row && s->is[(row - 1) * s->cols + col + 1] & IS_SHAFT) row--;
        plan.shaft[plan.shafts].x = col * TILE + 16, plan.shaft[plan.shafts++].top = row * TILE;
    }
}

/* Falling water, two tiles wide, from its first line to the water under it. */
static bool falls_at(const Scenery *s, int row, int col) {
    const int at = row * s->cols + col;
    return row < s->rows && s->slot[at] == 2 && s->tile[at] >= 0xB8 && s->tile[at] <= 0xBB;
}
static void plan_falls(const Scenery *s) {
    for (int col = 0; col + 1 < s->cols; col += 2)
        for (int row = 0; row < s->rows; row++) {
            const int top = row;
            while (falls_at(s, row, col)) row++;
            if (row > top && plan.falls < FALLS_MOST) plan.fall[plan.falls].x = col * TILE, plan.fall[plan.falls].top = top * TILE, plan.fall[plan.falls++].foot = row * TILE;
        }
}

/* Leaves fall in the colors that the trees above them are painted in. */
static void plan_leaves(const Scenery *s) {
    enum { TREETOPS = 6 /* rows */, LIGHTS = 256 };
    int wide[4] = { 0 }, slot = 0, count[LIGHTS] = { 0 }, all = 0;
    Paint sum[LIGHTS] = { { 0 } };
    /* What goes on for most of the way up there are the leaves. A wall of rock can be as tall, but not as long. */
    for (int col = 0; col < s->cols; col++) {
        bool has[4] = { false };
        for (int i = 0; i < TREETOPS * TILE * TILE; i++) {
            const int x = col * TILE + i % TILE, y = i / TILE;
            if (lit(s, x, y) && !(is_at(s, x, y) & IS_BLOCK)) has[s->slot[y / TILE * s->cols + col]] = true;
        }
        for (int i = 0; i < 4; i++) wide[i] += has[i];
    }
    for (int i = 1; i < 4; i++)
        if (wide[i] > wide[slot]) slot = i;
    for (int y = 0; y < TREETOPS * TILE; y++)
        for (int x = 0; x < s->w; x++) {
            if (s->slot[y / TILE * s->cols + x / TILE] != slot || !lit(s, x, y) || is_at(s, x, y) & IS_BLOCK) continue;
            const Paint is = paint_of(s->frame[0][y * s->w + x]);
            const int light = (int)(is.r * .299f + is.g * .587f + is.b * .114f);
            sum[light].r += is.r, sum[light].g += is.g, sum[light].b += is.b;
            count[light]++, all++;
        }
    /* The lightest eighth, and the half under it. */
    for (int i = 0, light = LIGHTS - 1; i < 2; i++) {
        const int wanted = i ? all / 2 : all / 8;
        Paint is = { 0 };
        int n = 0;
        for (; light >= 0 && n <= wanted; light--) is.r += sum[light].r, is.g += sum[light].g, is.b += sum[light].b, n += count[light];
        if (n) plan.leaf[i] = (Paint){ is.r / (float)n, is.g / (float)n, is.b / (float)n };
    }
}

static void make_plan(const Scenery *s) {
    enum { AIR = 5 /* rows */ };
    memset(&plan, 0, sizeof plan);
    plan.number = s->number;
    const bool open = s->kind == KIND_WOODS || s->kind == KIND_MARSH || s->kind == KIND_LATER_WOODS;
    plan.horizon = s->h;
    bool sky = false;
    for (int at = 0; at < s->rows * s->cols; at++) {
        sky |= open && s->is[at] & IS_SKY;
        if (s->is[at] & IS_PEAK && at / s->cols * TILE < plan.horizon) plan.horizon = at / s->cols * TILE;
    }
    for (int col = 0; col < s->cols; col++) {
        int row = AIR;
        while (row < SCREEN_ROWS && !(s->is[row * s->cols + col] & (IS_BLOCK | IS_WATER))) row++;
        plan.ground[col] = row * TILE;
    }
    const bool lake = (s->kind == KIND_MARSH && s->area == 3 && s->section > 2) || (s->kind == KIND_LATER_WOODS && s->section == 1 && s->area != 1);
    plan.clouds = sky;
    plan.fog = sky && s->kind != KIND_WOODS && !lake;
    plan.graves = in_graveyard(s);
    plan.veil = before_mansion(s);
    plan.grass = open && !in_caves(s) && !in_ruins(s);
    plan.leaves = s->kind == KIND_WOODS && !sky && !in_caves(s);
    if (in_ruins(s)) plan_falls(s);
    plan.ivy = s->kind == KIND_CASTLE && !s->section;
    if (in_caves(s) || in_ruins(s) || under_hanging_moss(s)) plan_drips(s);
    if (plan.ivy) plan_dust(s);
    if (plan.leaves) plan_leaves(s);
    plan_bubbles(s);
}

/* ---- The scene itself, with what moves in place ---- */

/* How far a dot sways, and when. */
static float sway(const Scenery *s, int x, int y, float *late) {
    enum { IVY_TOP = 33, IVY_LONG = 56 };
    const int at = y / TILE * s->cols + x / TILE;
    const uint8_t tile = s->tile[at];
    if (s->is[at] & (IS_PEAK | IS_SKY | IS_BLOCK | IS_WATER)) return 0;
    if (plan.grass && s->slot[at] && (tile == 0x76 || tile == 0x78)) return *late = (float)(x / TILE) * .55f, 1.15f * (1 - (float)(y % TILE) / 9);
    if (plan.ivy && s->slot[at] == 2 && tile >= 0x7E && tile <= 0x82 && y > IVY_TOP) return *late = (float)(x / 32) * .9f, 1.35f * powf(least((float)(y - IVY_TOP) / IVY_LONG, 1), 1.6f);
    return 0;
}

static void draw_scene(const Scenery *s, bool moves) {
    const Dot *from = s->frame[moves ? now.tick / 3 % WATER_FRAMES : 0];
    const float gust = .62f + .38f * (float)sin(now.t * .045);
    for (int y = 0; y < VIEW_H; y++) {
        const int room_y = now.top + y;
        if (room_y < 0 || room_y >= s->h) continue;
        for (int x = now.left < 0 ? -now.left : 0; x < VIEW_W && now.left + x < s->w; x++) now.out->dot[y][x] = from[room_y * s->w + now.left + x];
        if (!moves || !(plan.grass || plan.ivy) || room_y >= SCREEN_H) continue;
        for (int x = now.left < 0 ? -now.left : 0; x < VIEW_W && now.left + x < s->w; x++) {
            float late = 0;
            const float far = sway(s, now.left + x, room_y, &late);
            if (far < .5f) continue;
            const int by = nearest(far * gust * ((float)sin(now.t * .15 - late) + .3f * (float)sin(now.t * .33 - late * 1.7)));
            const int room_x = now.left + x - by;
            if (by && room_x >= 0 && room_x < s->w) now.out->dot[y][x] = from[room_y * s->w + room_x];
        }
    }
}

/* ---- What lies over it ---- */

static void draw_clouds(const Scenery *s) {
    enum { FIRST = 37, BELOW = 26, LINES_ABOVE = 13 /* of the picture, over the room */ };
    const Paint color = s->night ? (Paint){ 96, 88, 220 } : (Paint){ 255, 250, 255 };
    for (int y = FIRST > now.top ? FIRST : now.top; y < plan.horizon + BELOW && y < now.top + VIEW_H; y++) {
        const float edge = least(1, (float)(y - FIRST) / 10), line = (float)(y + LINES_ABOVE);
        for (int x = now.left < 0 ? 0 : now.left; x < now.left + VIEW_W && x < s->w; x++) {
            const uint8_t is = is_at(s, x, y);
            if (!(is & IS_SKY) && !(is & IS_PEAK && s->value[y * s->w + x] == 1)) continue;
            const float n = noise((x + now.tick * .22) / 46, line / 6.5f, 16) * .62f + noise((x + now.tick * .36) / 19, line / 3.5f, 40) * .38f;
            const float thick = floorf(most(0, n - .52f) * 13) / 4 * edge;
            if (thick > 0) lay(x, y, color, least(.62f, thick * .5f));
        }
    }
}

/* Fog on the ground. Over the graves it is thick: it rises to the trees and hides some of what is behind it. */
static void draw_fog(const Scenery *s, float light) {
    enum { MIDDLE = 184, GROUND = 192, LINES_ABOVE = 13 };
    static const struct Level { int first; float adds, tall, clear, hides, steps; } THIN = { 137, 1, 19, .25f, 0, 8 }, THICK = { 59, 1.95f, 48, .04f, .42f, 32 };
    const struct Level *level = plan.graves ? &THICK : &THIN;
    const Paint color = s->night ? dimmed((Paint){ 62, 74, 168 }, .62f * light) : dimmed((Paint){ 128, 138, 164 }, .72f * light);
    for (int y = level->first > now.top ? level->first : now.top; y < GROUND && y < now.top + VIEW_H; y++) {
        const float line = (float)(y + LINES_ABOVE), off = (float)(y - MIDDLE) / level->tall;
        const float height = (plan.graves && y > MIDDLE ? 1 : expf(-off * off)) * least(1, (float)(GROUND - y) / 3);
        for (int x = now.left < 0 ? 0 : now.left; x < now.left + VIEW_W && x < s->w; x++) {
            if (y >= plan.ground[x / TILE]) continue;
            const float n = noise((x + now.tick * .30) / 52, line / 15, 14) * .6f + noise((x - now.tick * .17) / 27, line / 8 + 9, 27) * .4f;
            const float thick = floorf(most(0, n - level->clear) * height * 1.375f * level->adds * level->steps) / level->steps;
            Dot *dot = thick > 0 ? dot_at(x, y) : NULL;
            if (!dot) continue;
            const Paint is = dimmed(paint_of(*dot), 1 - least(.6f, thick * level->hides));
            *dot = dot_of((Paint){ is.r + color.r * thick, is.g + color.g * thick, is.b + color.b * thick });
        }
    }
}

/* Fog in front of the mansions, over the whole picture. It hides what is behind it, and drifts in three layers. */
static void draw_veil(const Scenery *s, float light) {
    enum { STEPS = 32, LINES_ABOVE = 13 };
    const float cover = .54f, drift = .42f, denser_below = .16f;
    const Paint dim = dimmed(s->night ? (Paint){ 30, 37, 92 } : (Paint){ 84, 92, 112 }, light), pale = dimmed(s->night ? (Paint){ 84, 98, 184 } : (Paint){ 176, 184, 202 }, light);
    for (int y = now.top < 0 ? 0 : now.top; y < s->h && y < now.top + VIEW_H; y++) {
        const float line = (float)(y + LINES_ABOVE);
        for (int x = now.left < 0 ? 0 : now.left; x < now.left + VIEW_W && x < s->w; x++) {
            const float n = noise((x + now.tick * .30) / 84, line / 22, 12) * .45f + noise((x - now.tick * .17) / 43, line / 12 + 9, 24) * .33f + noise((x + now.tick * .48) / 19, line / 6 + 31, 54) * .22f;
            const float hides = floorf(most(0, least(.94f, cover + (n - .5f) * drift + (float)(y - SCREEN_H / 2) / SCREEN_H * denser_below)) * STEPS) / STEPS;
            const float part = most(0, least(1, (n - .12f) * 1.15f));
            lay(x, y, (Paint){ dim.r + (pale.r - dim.r) * part, dim.g + (pale.g - dim.g) * part, dim.b + (pale.b - dim.b) * part }, hides);
        }
    }
}

/* Fire burns unevenly: slow swells with quick dips. */
static float wobble(int n, int slow) {
    const int a = now.tick / slow;
    const float u = ease((float)(now.tick % slow) / (float)slow);
    return chance(a, n) * (1 - u) + chance(a + 1, n) * u - .5f;
}

static void draw_candle(int n, int x, int y, int reach) {
    static uint8_t near[LAMP_FAR * 2][LAMP_FAR * 2]; /* how much of the light is there, of 255 */
    static int made_for;
    if (made_for != reach) {
        made_for = reach;
        for (int j = 0; j < reach * 2; j++)
            for (int i = 0; i < reach * 2; i++) {
                const float g = 1 - hypotf((float)(i - reach) + .5f, ((float)(j - reach) + .5f) * 1.1f) / (float)reach;
                near[j][i] = g > 0 ? (uint8_t)(255 * least(1, g * sqrtf(g) * 1.25f)) : 0;
            }
    }
    const float fire = .22f * (float)sin(now.tick * .11 + n * 2.3) + wobble(n * 31, 3) * .5f + least(0, wobble(n * 17, 8) + .2f) * .9f;
    for (int j = 0; j < reach * 2; j++)
        for (int i = 0; i < reach * 2; i++) {
            Dot *dot = near[j][i] ? dot_at(x - reach + i, y - reach + j) : NULL;
            if (!dot || !(*dot & 0x7FFF)) continue;
            const Paint is = paint_of(*dot);
            const float a = 1 + fire * .66f * (float)near[j][i] / 255;
            *dot = dot_of((Paint){ is.r * a, is.g * a * (1 + fire * .10f), is.b * a });
        }
    for (int e = -4; e <= 3; e += 7) {
        const float high = chance(now.tick / 2, n * 7 + e);
        const int lean = chance(now.tick / 3, n * 5 + e) > .5f;
        for (int j = -7; j <= -4; j++)
            for (int i = -1; i < 3; i++) lay(x + e + i, y + j, (Paint){ 14, 8, 4 }, 1);
        for (int i = 0; i < 2; i++) lay(x + e + i, y - 4, high > .3f ? (Paint){ 255, 224, 120 } : (Paint){ 255, 150, 40 }, 1);
        lay(x + e + lean, y - 5, (Paint){ 255, 178, 50 }, 1);
        if (high > .45f) lay(x + e + lean, y - 6, (Paint){ 250, 118, 24 }, 1);
        if (high > .82f) lay(x + e + lean, y - 7, (Paint){ 196, 64, 12 }, 1);
    }
}

/* Things that come again and again, each in its own time: how far it is, and which time this is. */
static float since(int n, int from, int more, int seed, int *turn) {
    const int lasts = from + (int)(chance(n, seed) * (float)more);
    const double at = now.t + floor(chance(n, seed + 100) * (float)lasts);
    *turn = (int)(at / lasts);
    return (float)(at - (double)*turn * lasts);
}

static void draw_drip(int n) {
    enum { GROWS = 26 };
    const float falls = .22f;
    const Paint blue = { 150, 200, 240 }, pale = { 205, 232, 255 };
    const int x = plan.drip[n].x, from = plan.drip[n].from, to = plan.drip[n].to;
    int turn;
    const float u = since(n, 62, 58, 3, &turn), lands = sqrtf((float)(to - from - 2) / falls);
    if (x < now.left - 16 || x > now.left + VIEW_W + 16) return;
    if (u < GROWS) {
        lay(x, from + 1, blue, .35f + .6f * u / GROWS);
        if (u > 14) lay(x, from + 2, (Paint){ 205, 236, 255 }, .9f);
        if (u > 22) lay(x, from + 3, blue, .8f);
    } else if (u - GROWS < lands) {
        const float q = u - GROWS;
        const int y = nearest((float)(from + 3) + falls * q * q);
        if (y >= to) return;
        lay(x, y - 1, pale, 1), lay(x, y, (Paint){ 240, 250, 255 }, 1);
        if (q > 4) lay(x, y - 2, blue, .8f);
        if (q > 8) lay(x, y - 3, blue, .45f);
    } else {
        static const int UP[4] = { 0, 1, 1, 0 }, HIGH[3] = { 1, 2, 1 };
        const int q = (int)((u - GROWS - lands) / 2);
        if (plan.drip[n].wet) {
            for (int e = -1; q < 5 && e <= 1; e += 2) {
                lay(x + e * (1 + q * 2), to + 1, (Paint){ 220, 236, 255 }, .85f - (float)q * .15f);
                lay(x + e * q * 2, to + 1, (Paint){ 200, 224, 255 }, .6f - (float)q * .12f);
            }
            if (q < 2) lay(x, to - 1 - q, (Paint){ 235, 246, 255 }, 1);
        } else if (q < 4) {
            for (int e = -1; e <= 1; e += 2) lay(x + e * (1 + q), to - 1 - UP[q], pale, .95f - (float)q * .18f);
            if (q < 1) lay(x, to - 1, (Paint){ 235, 248, 255 }, 1);
            if (q < 3) lay(x + (n % 2 ? 1 : -1) * (q + 2), to - 2 - HIGH[q], pale, .8f);
        }
    }
}

/* A smooth line of chance. */
static float along(int n, double y) {
    const int j = (int)floor(y);
    const float u = ease((float)(y - j));
    return chance(n, j) * (1 - u) + chance(n, j + 1) * u;
}

/* Long strands of falling water, thin ones over broad ones and faster, then the foam, the short waves and the drops where it lands. */
static void draw_fall(int n) {
    static const Paint SHADE[7] = { { 8, 33, 107 }, { 24, 57, 173 }, { 57, 90, 222 }, { 107, 132, 239 }, { 173, 189, 247 }, { 222, 231, 255 }, { 255, 255, 255 } };
    enum { WIDER = 24 /* how far the drops fly */ };
    const int left = plan.fall[n].x, top = plan.fall[n].top, foot = plan.fall[n].foot, seed = left / FALL_W;
    const float middle = (float)left + 7.5f;
    const double flow = now.t * 3.2;
    if (left + FALL_W + WIDER < now.left || left - WIDER >= now.left + VIEW_W) return;
    for (int y = top > now.top ? top : now.top; y < foot && y < now.top + VIEW_H; y++)
        for (int x = 0; x < FALL_W; x++) {
            const float broad = along(seed * 97 + x / 2 + 500, (y - flow) / 13), thin = along(seed * 131 + x, (y - flow * 1.3) / 8);
            float light = .5f * broad + .5f * thin + .10f - (float)x * .014f;
            if (foot - y < 7) light += (float)(7 - foot + y) * .05f;
            if (y - top < 2) light += .18f;
            const int shade = (int)floorf((light - .14f) * 8.6f);
            lay(left + x, y, SHADE[shade < 0 ? 0 : shade > 6 ? 6 : shade], 1);
        }
    for (int x = -6; x < FALL_W + 6; x++)
        for (int y = 0; y < 4; y++) {
            const float foam = along(seed * 53 + (x + 6) / 2 + 900, now.t * .42 + y * 1.7) * (1 - fabsf((float)x - 7.5f) / 14) * 1.5f - (float)y * .17f;
            if (foam > .38f) lay(left + x, foot + y, foam > .62f ? SHADE[6] : (Paint){ 190, 206, 250 }, .9f);
        }
    for (int k = 0; k < 4; k++) {
        const float u = (float)fmod(now.t + k * 11 + seed * 5, 22), way = k % 2 ? 1 : -1;
        for (int i = 0; i < 4; i++) lay(nearest(middle + way * (10 + u * .7f + (float)i)), foot + 3 + k / 2 * 2, (Paint){ 200, 214, 252 }, .75f * (1 - u / 22));
    }
    for (int k = 0; k < 8; k++) {
        int turn;
        const float u = since(seed * 17 + k, 11, 8, 1, &turn), way = chance(k * 7 + seed, turn) * 2 - 1;
        const float y = (float)(foot - 1) - u * (.9f + chance(k * 11 + seed, turn) * .6f) + .085f * u * u;
        if (y < (float)foot) lay(nearest(middle + way * (6 + u * .62f)), nearest(y), k % 3 ? SHADE[5] : SHADE[6], .95f);
    }
}

/* The swamp is purple by day and blue at night, and so are its bubbles. */
static void slime(int x, int y, float r, float g, float b, float part) {
    lay(x, y, now.s->night ? (Paint){ r * .42f, g * .95f, b } : (Paint){ r, g, b }, part);
}

static void draw_bubble(int n) {
    int turn;
    const float u = since(n, 46, 50, 2, &turn);
    const int x = plan.bubble[n].from + (int)(chance(n * 13 + 1, turn) * (float)(plan.bubble[n].to - plan.bubble[n].from)), y = plan.bubble[n].y + 3 + (int)(chance(n * 7 + 2, turn) * 13);
    if (!in_picture(x, y, 8)) return;
    if (u < 6) slime(x, y, 214, 96, 206, .7f);
    else if (u < 13) {
        for (int i = -1; i < 2; i++) slime(x + i, y, 206, 84, 196, .85f);
        slime(x, y - 1, 236, 140, 226, 1);
    } else if (u < 30) {
        for (int i = -2; i < 3; i++) slime(x + i, y, 120, 20, 132, 1);
        for (int i = -2; i < 3; i += 4) slime(x + i, y - 1, 206, 84, 196, 1);
        for (int i = -1; i < 2; i++) slime(x + i, y - 2, 226, 116, 214, 1), slime(x + i, y - 1, 158, 40, 160, 1);
        slime(x - 1, y - 2, 255, 206, 250, 1);
    } else if (u < 34) {
        for (int e = -1; e <= 1; e += 2) slime(x + e * 3, y - 1, 240, 160, 232, .9f), slime(x + e * 2, y - 3, 240, 160, 232, .9f);
    } else if (u < 42) {
        for (int e = -1; e <= 1; e += 2)
            for (int i = 0; i < 2; i++) slime(x + e * (2 + (int)(u - 34) / 2 + i), y, 206, 84, 196, .6f);
    }
}

static void draw_leaf(const Scenery *s, int n) {
    enum { FROM = 39, LAST = 190 };
    int turn;
    const float u = since(n, 190, 90, 4, &turn);
    const int x = nearest(8 + chance(n * 3 + 5, turn) * (float)(s->w - 16) + (float)sin(u * .085 + n) * 9 + u * .10f), y = nearest(FROM + u * .72f);
    if (!in_picture(x, y, 4) || x < 0 || x >= s->w || y > LAST || y >= plan.ground[x / TILE]) return;
    const Paint c = plan.leaf[n % 3 == 0];
    lay(x, y, c, 1);
    switch ((int)(u / 5 + (float)n) % 4) {
    case 0: lay(x + 1, y, c, 1), lay(x + 2, y - 1, c, .8f); break;
    case 1: lay(x + 1, y, c, .9f); break;
    case 2: lay(x + 1, y + 1, c, 1), lay(x - 1, y, c, .8f); break;
    default: lay(x, y + 1, c, .8f);
    }
}

static void draw_mote(int n) {
    enum { ROOF = 85, FLOOR = 191 };
    int turn;
    const float u = since(n, 120, 120, 4, &turn);
    const int k = (int)(chance(n, 9) * (float)plan.shafts) % plan.shafts;
    const bool crumbles = n % 2;
    const float x = (float)plan.shaft[k].x + (chance(n * 3 + 5, turn) - .5f) * (crumbles ? 34 : 120) + (float)sin(u * .05 + n) * 3;
    const float y = (float)(crumbles ? plan.shaft[k].top + 7 : ROOF) + u * (.35f + chance(n, 1) * .35f);
    if (y > FLOOR) return;
    const float part = least(1, u / 12) * least(1, (FLOOR - y) / 20) * (crumbles ? .95f : .7f);
    lay(nearest(x), nearest(y), (Paint){ 184, 176, 164 }, part);
    if (n % 5 == 0) lay(nearest(x) + 1, nearest(y), (Paint){ 150, 142, 134 }, part * .8f);
}

static void look_at(const Scenery *s, uint32_t steps, int left, int top, Picture *out) {
    if (plan.number != s->number) make_plan(s);
    now.s = s, now.out = out, now.left = left, now.top = top;
    now.t = steps * 2. / 9, now.tick = (int)now.t;
}

void weather_draw_fog(const Scenery *s, uint32_t steps, int eighths, int left, int top, Picture *out) {
    look_at(s, steps, left, top, out);
    if (plan.fog) draw_fog(s, (float)eighths / 8);
    if (plan.veil) draw_veil(s, (float)eighths / 8);
}

void weather_draw(const Scenery *s, uint32_t steps, bool moves, int left, int top, Picture *out) {
    enum { DOTS_FOR_LEAF = 53, MOTES_FOR_SHAFT = 9 };
    look_at(s, steps, left, top, out);
    draw_scene(s, moves);
    if (!moves) return;
    if (plan.clouds) draw_clouds(s);
    const int reach = s->area < 7 ? LAMP_FAR : 48;
    for (int n = 0; n < s->lamps; n++)
        if (in_picture(s->lamp[n].x, s->lamp[n].y, reach)) draw_candle(n, s->lamp[n].x, s->lamp[n].y, reach);
    for (int n = 0; n < plan.falls; n++) draw_fall(n);
    for (int n = 0; n < plan.drips; n++) draw_drip(n);
    for (int n = 0; n < plan.bubbles; n++) draw_bubble(n);
    for (int n = 0; plan.leaves && n < s->w / DOTS_FOR_LEAF; n++) draw_leaf(s, n);
    for (int n = 0; n < plan.shafts * MOTES_FOR_SHAFT; n++) draw_mote(n);
}
