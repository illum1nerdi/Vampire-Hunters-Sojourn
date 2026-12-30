#include "people.h"

#include <math.h>
#include <string.h>

enum { KNIFE = 0xAD, BOTTLE = 0x41 };
static const uint8_t FIGURES[] = {
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x2A, 0x2B, 0x2C, 0x2D, /* Simon walks, kneels, whips */
    0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0x73, 0x74, 0xA2, 0xA3, /* on stairs, hurt, dead, with the rib */
    0x52, 0x53, 0x54, 0x55, 0x68, KNIFE, 0xB8, 0xB9, 0xBA, 0xBB, 0x3A,      /* the first whips, knives, the diamond, garlic */
    0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0xE6, 0xE7, /* the people of the towns */
    0x7F, 0x80, /* the ferryman and his boat */
};
/* Fire, holy water, the chain whip and the morning star. Enemies burn with the same figures. */
static const uint8_t FIRES[] = { 0x71, 0x72, 0x78, 0x79, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, BOTTLE };
static const uint8_t FLASHING[] = { 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70 };

/* The sprites' colors in the towns by day, in the original; everywhere here. */
enum { RED = 0x16, WHITE = 0x20, BROWN = 0x17, GREY = 0x00, FIRE = 0x27, SOFT = 0x10 };
static const uint8_t COLORS[16] = { 0, BLACK, RED, WHITE, 0, FIRE, WHITE, RED, 0, BROWN, WHITE, BLACK, 0, GREY, WHITE, BLACK };
static const uint8_t SILVERS[4] = { 0, BLACK, SOFT, WHITE }, GOLDS[4] = { 0, BLACK, FIRE, WHITE };

/* What is made of each of those colors: its shades from dark to light, and how much light each one after the
 * first needs. The original's own color is among them. */
#define RGB(rgb) (Dot)(SNES_COLOR | ((rgb) >> 19 & 31) << 10 | ((rgb) >> 11 & 31) << 5 | ((rgb) >> 3 & 31))
enum { SHADES = 5 };
typedef struct { uint8_t color; Dot shade[SHADES]; double from[SHADES - 1]; int small; } Stuff;
static const Stuff STUFF[] = {
    { RED, { RGB(0x30060A), RGB(0x5E0C08), RGB(0x961C04), RGB(0xC83000), RGB(0xE8603C) }, { .08, .27, .48, .86 }, 3 },
    { WHITE, { RGB(0x504848), RGB(0x807870), RGB(0xB0A8A0), RGB(0xD8D0C8), RGB(0xF8F8F8) }, { .07, .18, .36, .62 }, 4 },
    { BROWN, { RGB(0x2A1404), RGB(0x5C3202), RGB(0x985800), RGB(0xBC7C28), RGB(0xD8A458) }, { .12, .36, .72, .92 }, 2 },
    { GREY, { RGB(0x181818), RGB(0x383838), RGB(0x606060), RGB(0x909090), RGB(0xB8B8B8) }, { .12, .34, .68, .9 }, 2 },
};
/* The ferryman's grey is purple, as the original's river makes it. */
static const Stuff PURPLE = { GREY, { RGB(0x301048), RGB(0x682090), RGB(0xA040D0), RGB(0xD060F8), RGB(0xE8A8F8) }, { .08, .27, .48, .86 }, 4 };
static const Dot DARK[4] = { RGB(0x000000), RGB(0x181010), RGB(0x282020), RGB(0x403838) };
static const Dot BLAZE[8] = { RGB(0x5C0C08), RGB(0x961C04), RGB(0xC83000), RGB(0xE06410), RGB(0xF09828), RGB(0xF8C860), RGB(0xFCECB0), RGB(0xFCFCFC) };

/* The figure's dots with a rim of nothing around them. */
enum { MOST = 64, WIDE = MOST + 2, SIZE = WIDE * WIDE, NOTHING = 0xFF };
static const int NEXT[8] = { -WIDE - 1, -WIDE, -WIDE + 1, -1, 1, WIDE - 1, WIDE, WIDE + 1 };
typedef struct { bool in[SIZE]; } Area;
typedef struct { double at[SIZE]; } Light;

bool people_has(uint8_t figure) { return figure && memchr(FIGURES, figure, sizeof FIGURES); }
bool people_has_weapon(uint8_t figure) { return memchr(FIRES, figure, sizeof FIRES) || memchr(FLASHING, figure, sizeof FLASHING); }

/* How many dots of the area follow in a direction. */
static int run(const bool *in, int at, int way) {
    int n = 0;
    while (in[at += way]) n++;
    return n;
}

/* The dots of the part that dot from belongs to, corners too. */
static int gather(const Area *area, bool *seen, int from, int *list) {
    int n = 1;
    list[0] = from;
    seen[from] = true;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < 8; j++) {
            const int at = list[i] + NEXT[j];
            if (area->in[at] && !seen[at]) seen[at] = true, list[n++] = at;
        }
    return n;
}

static double within(double value, double least, double most) { return value < least ? least : value > most ? most : value; }

/* How much light each dot gets if the area is something round, lit from the front and above. Then softened. */
static void light(const Area *area, int soften, Light *out) {
    static Light last;
    memset(out, 0, sizeof *out);
    for (int i = 0; i < SIZE; i++) {
        if (!area->in[i]) continue;
        const int left = run(area->in, i, -1), up = run(area->in, i, -WIDE);
        const double w = left + run(area->in, i, 1) + 1, h = up + run(area->in, i, WIDE) + 1;
        const double x = (2 * (left + .5) / w - 1) * within(w / 4, .25, .95), y = (2 * (up + .5) / h - 1) * within(h / 9, .15, .6);
        out->at[i] = within(-.50 * x - .42 * y + .757 * sqrt(within(1 - x * x - y * y, .05, 1)), 0, 1);
    }
    while (soften--) {
        last = *out;
        for (int i = 0; i < SIZE; i++)
            if (area->in[i])
                out->at[i] = (2 * last.at[i] + last.at[i - WIDE] + last.at[i + WIDE] + last.at[i - 1] + last.at[i + 1]) /
                             (2 + area->in[i - WIDE] + area->in[i + WIDE] + area->in[i - 1] + area->in[i + 1]);
    }
}

static int shade_of(double light, const double *from, int n) {
    int shade = 0;
    while (shade < n && light >= from[shade]) shade++;
    return shade;
}

/* No dot has a shade that none of its neighbors has. */
static void no_lone_dots(const Area *area, uint8_t *shade) {
    static const int BESIDE[4] = { -WIDE, WIDE, -1, 1 };
    for (int i = 0; i < SIZE; i++) {
        if (!area->in[i]) continue;
        uint8_t near[4];
        int n = 0;
        bool alone = true;
        for (int j = 0; j < 4; j++) {
            if (!area->in[i + BESIDE[j]]) continue;
            const uint8_t other = shade[i + BESIDE[j]];
            int at = n++;
            for (; at && near[at - 1] > other; at--) near[at] = near[at - 1];
            near[at] = other;
            alone &= other != shade[i];
        }
        if (n >= 2 && alone) shade[i] = near[n / 2];
    }
}

enum { DARKER = 10 }; /* hundredths less light than the shades were first made for */

static void paint_stuff(const uint8_t *color, const Stuff *stuff, const Light *whole, bool big, Dot *out) {
    enum { SMALL = 3 }; /* eyes, buttons and hems stay as they are */
    static Area all, part;
    static Light lit;
    static bool seen[SIZE];
    static uint8_t shade[SIZE];
    static int list[SIZE];
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < SIZE; i++) all.in[i] = color[i] == stuff->color;
    for (int i = 0; i < SIZE; i++) {
        if (!all.in[i] || seen[i]) continue;
        const int n = gather(&all, seen, i, list);
        memset(&part, 0, sizeof part);
        for (int j = 0; j < n; j++) part.in[list[j]] = true;
        light(&part, 1, &lit);
        for (int j = 0; j < n; j++) {
            const int at = list[j];
            const double l = big ? .66 * lit.at[at] + .34 * whole->at[at] : lit.at[at];
            shade[at] = (uint8_t)(n <= SMALL ? stuff->small : shade_of((l - .36) / .54 - DARKER / 100., stuff->from, SHADES - 1));
        }
    }
    no_lone_dots(&all, shade);
    no_lone_dots(&all, shade);
    for (int i = 0; i < SIZE; i++)
        if (all.in[i]) out[i] = stuff->shade[shade[i]];
}

/* Black hair and cloth catch a little light. The outline does not. */
static void paint_black(const uint8_t *color, const Area *figure, const Light *whole, Dot *out) {
    enum { FEW = 4, INSIDE = 5 };
    static const double FROM[3] = { .12, .4, .72 };
    static Area deep;
    static Light lit;
    static bool seen[SIZE];
    static int list[SIZE];
    memset(&deep, 0, sizeof deep);
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < SIZE; i++) {
        if (color[i] != BLACK) continue;
        out[i] = DARK[0];
        int black = 0;
        for (int j = 0; j < 8; j++) black += color[i + NEXT[j]] == BLACK;
        deep.in[i] = black >= INSIDE && figure->in[i - 1] && figure->in[i + 1] && figure->in[i - WIDE] && figure->in[i + WIDE];
    }
    light(&deep, 1, &lit);
    for (int i = 0; i < SIZE; i++) {
        if (!deep.in[i] || seen[i]) continue;
        const int n = gather(&deep, seen, i, list);
        for (int j = 0; n >= FEW && j < n; j++)
            out[list[j]] = DARK[shade_of((.6 * lit.at[list[j]] + .4 * whole->at[list[j]] - .52) / .38 - DARKER / 100., FROM, 3)];
    }
}

/* Fire and gold are light themselves: each color gets brighter from its rim to its middle. */
static void paint_fire(const uint8_t *color, uint8_t figure, Dot *out) {
    enum { DEEPEST = 3 };
    static Area in, less;
    static uint8_t depth[SIZE];
    const bool burns = memchr(FIRES, figure, sizeof FIRES);
    const struct { uint8_t color; int from, to; } HEAT[] = { { RED, 1, 2 }, { FIRE, burns ? 3 : 4, 5 }, { WHITE, 6, 7 } };
    for (int i = 0; i < SIZE; i++)
        if (color[i] == BLACK) out[i] = DARK[0];
    for (int h = 0; h < 3; h++) {
        for (int i = 0; i < SIZE; i++) {
            in.in[i] = false;
            for (int hotter = h; hotter < 3; hotter++) in.in[i] |= color[i] == HEAT[hotter].color;
        }
        memset(depth, 0, sizeof depth);
        for (int k = 0; k < DEEPEST; k++) {
            less = in;
            for (int i = 0; i < SIZE; i++)
                if (less.in[i]) depth[i] += in.in[i] = less.in[i - 1] && less.in[i + 1] && less.in[i - WIDE] && less.in[i + WIDE];
        }
        for (int i = 0; i < SIZE; i++) {
            if (color[i] != HEAT[h].color) continue;
            const int heat = HEAT[h].from + depth[i];
            out[i] = figure == BOTTLE && color[i] == WHITE ? STUFF[1].shade[SHADES - 1] : BLAZE[heat < HEAT[h].to ? heat : HEAT[h].to];
        }
    }
}

static void paint(uint8_t *color, uint8_t figure, Dot *out) {
    enum { BIG = 120, FERRYMAN = 0x7F, BOAT = 0x80 };
    static Area all;
    static Light whole;
    if (memchr(color, FIRE, SIZE)) {
        paint_fire(color, figure, out);
        return;
    }
    int dots = 0;
    for (int i = 0; i < SIZE; i++) {
        dots += all.in[i] = color[i] != NOTHING;
        if (color[i] == SOFT) color[i] = WHITE;
    }
    light(&all, 2, &whole);
    for (size_t s = 0; s < sizeof STUFF / sizeof *STUFF; s++) {
        const bool purple = STUFF[s].color == GREY && (figure == FERRYMAN || figure == BOAT);
        paint_stuff(color, purple ? &PURPLE : &STUFF[s], &whole, dots >= BIG, out);
    }
    paint_black(color, &all, &whole, out);
}

/* The figures painted last, because most are on the picture for many steps. */
typedef struct { Tiles tiles; uint8_t figure, blink; bool used; Dot dot[SIZE]; } Painted;

bool people_figure(Picture *out, const Rom *rom, Tiles tiles, uint8_t figure, bool right, int blink, int x, int y) {
    enum { KEPT = 32 };
    static Painted kept[KEPT];
    static int next;
    if (!people_has(figure) && !people_has_weapon(figure)) return false;
    FigurePart part[FIGURE_MOST];
    const int parts = figure_parts(rom, figure, blink & 3, part);
    int left = 127, top = 127;
    for (int i = 0; i < parts; i++) {
        left = (int8_t)part[i].x < left ? (int8_t)part[i].x : left;
        top = (int8_t)part[i].y < top ? (int8_t)part[i].y : top;
    }
    for (int i = 0; i < parts; i++)
        if ((int8_t)part[i].x - left + 8 > MOST || (int8_t)part[i].y - top + 16 > MOST) return false;
    const Painted *painted = NULL;
    for (int i = 0; i < KEPT && !painted; i++)
        if (kept[i].used && kept[i].tiles.scene == tiles.scene && kept[i].tiles.sprites == tiles.sprites && kept[i].figure == figure && kept[i].blink == blink) painted = &kept[i];
    if (!painted) {
        static uint8_t color[SIZE];
        Painted *p = &kept[next++ % KEPT];
        const uint8_t *knife = blink & PEOPLE_SILVER ? SILVERS : blink & PEOPLE_GOLD && !(blink & 1) ? GOLDS : NULL;
        memset(color, NOTHING, sizeof color);
        for (int i = parts - 1; i >= 0; i--)
            for (int row = 0; row < 16; row++)
                for (int col = 0; col < 8; col++) {
                    const int c = picture_sprite_dot(tiles, part[i], col, row);
                    if (c) color[((int8_t)part[i].y - top + row + 1) * WIDE + (int8_t)part[i].x - left + col + 1] = knife ? knife[c] : COLORS[(part[i].flags & 3) * 4 + c];
                }
        *p = (Painted){ .tiles = tiles, .figure = figure, .blink = (uint8_t)blink, .used = true };
        paint(color, figure, p->dot);
        painted = p;
    }
    /* Sprite by sprite, because each one wraps around at the picture's edge by itself. */
    for (int i = parts - 1; i >= 0; i--) {
        const FigurePart at = figure_part_at(out, part[i], right, x, y);
        const Dot *from = painted->dot + ((int8_t)part[i].y - top + 1) * WIDE + (int8_t)part[i].x - left + 1;
        for (int row = 0; row < 16 && at.y + 1 + row < VIEW_H; row++)
            for (int col = 0; col < 8 && at.x + col < VIEW_W; col++) {
                const int c = right ? 7 - col : col;
                if (at.x + col >= 0 && picture_sprite_dot(tiles, part[i], c, row)) out->dot[at.y + 1 + row][at.x + col] = from[row * WIDE + c];
            }
    }
    return true;
}
