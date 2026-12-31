#include "title.h"

#include <math.h>
#include <string.h>

#include "easel.h"

/* Color numbers of the NES. */
enum { SILVER_DARK = 0x00, GREEN_NES = 0x0A, BLUE_NES = 0x0C, SILVER_NES = 0x10, RED_NES = 0x16, GOLD_DARK = 0x18, WHITE_NES = 0x20, GOLD_NES = 0x28 };

static const Ramp BLUE = { 7, { 0x001224, 0x00203E, 0x002E5A, 0x003C76, 0x0C4E8C, 0x2464A4, 0x4C88C0 } };
static const Ramp GOLD = { 6, { 0x2C3000, 0x5C6400, 0x8C9400, 0xBDC700, 0xDCE440, 0xF4F8A0 } };
static const Ramp GREEN = { 6, { 0x001C00, 0x003000, 0x004600, 0x005C00, 0x0C7410, 0x2C9028 } };
static const Ramp FIELD = { 8, { 0x000000, 0x001400, 0x001C00, 0x003000, 0x004600, 0x005C00, 0x0C7410, 0x2C9028 } };
static const Ramp RED = { 6, { 0x3C0808, 0x701008, 0xA01C04, 0xC72E00, 0xE85424, 0xFF9468 } };
static const Ramp GRAY = { 6, { 0x30343C, 0x5C606C, 0x888C94, 0xABABAB, 0xD0D0D4, 0xF8F8FC } };
static const Ramp FILL = { 6, { 0x000008, 0x000C20, 0x001C40, 0x003C76, 0x1C60A0, 0x5494CC } };
static const Ramp IRON = { 5, { 0x000000, 0x060A12, 0x18243C, 0x3C5880, 0x7CA4CC } };
static const Ramp SILVER = { 6, { 0x0C1C34, 0x283C58, 0x5C6470, 0x8C9098, 0xB8BCC4, 0xF0F4FC } };
static const Ramp WHITE = { 5, { 0x707888, 0xA8B0C4, 0xD8DCE8, 0xFFFFFF, 0xFFFFFF } };

/* The palettes, worked out once from the approved paintings. */
static const Palettes TITLE_COLORS = {
    { 0x8000, 0xCE73, 0xF3AC, 0x810F, 0xC652, 0x8022, 0xD6B6, 0xD6C0, 0xBDF0, 0xE318, 0xEB5B, 0xD294, 0xE744, 0xF7BD, 0xB180, 0xB18E },
    { 0x8000, 0x8530, 0x8C87, 0xF5A8, 0xDCA0, 0xF124, 0xE4E1, 0xAA59, 0x810F, 0x850F, 0x8088, 0x9193, 0x8510, 0x8422, 0xA637, 0xC861 },
    { 0x8000, 0xC861, 0x8530, 0xF9C9, 0x80CC, 0xED23, 0x80ED, 0xF565, 0x8087, 0xE0C0, 0xDCA0, 0xB441, 0xE8E2, 0x80AA, 0x8066, 0xD480 },
    { 0x8000, 0x80CC, 0x8065, 0xA637, 0xC220, 0xC200, 0x80CB, 0xD2A0, 0xE744, 0x8088, 0xDCA0, 0x80AB, 0x8066, 0x80AA, 0x80CD, 0x9194 },
    { 0x8000, 0x8088, 0x810F, 0x8530, 0xDAE0, 0xE8E1, 0xAA59, 0x80EE, 0xEB66, 0xA637, 0xC640, 0x8531, 0xE0A0, 0x9193, 0xF144, 0xF9E9 },
    { 0x8000, 0x8181, 0xEF88, 0xEF8B, 0x80E1, 0xEB65, 0x85A1, 0x8160, 0x80A0, 0xC640, 0x8066, 0x8022, 0xAD80, 0x810F, 0x8023, 0xDF22 },
    { 0x8000, 0x80ED, 0x8080, 0xA540, 0xDAE0, 0xE322, 0x80E0, 0x810F, 0x91B4, 0x8088, 0x8140, 0xE744, 0xC220, 0x8952, 0xF7AF, 0xD2A0 },
    { 0x8000, 0x8088, 0x8021, 0x80AA, 0xC200, 0xF3AE, 0x8044, 0xE744, 0x80AB, 0xA637, 0x80ED, 0x8065, 0x80A9, 0x8866, 0xA540, 0x80CB },
};
static const Palettes MENU_COLORS = {
    { 0x8000, 0x80EF, 0x80CD, 0x8088, 0x80ED, 0x80EE, 0x8066, 0x80CB, 0x8044, 0x8022, 0x80AA, 0x80CC, 0x8089, 0x8087, 0x810F, 0x8045 },
    { 0x8000, 0x80CB, 0xB5CF, 0xCE95, 0x8088, 0xA637, 0xDF19, 0xAD8D, 0x950B, 0xC653, 0x90CA, 0xA14C, 0xD6B6, 0xEB7C, 0xBDF1, 0xD6D7 },
    { 0x8000, 0x8531, 0x8510, 0x8088, 0xC640, 0xE322, 0xD2A0, 0xE744, 0xB5C0, 0x8530, 0xEB67, 0xDAE0, 0xF7B0, 0xC220, 0x8951, 0xA637 },
    { 0x8000, 0xFFFF, 0xE4C1, 0xF586, 0x8040, 0xE744, 0xFBDE, 0x8020, 0x8060, 0xEB68, 0xE8E2, 0xFBD8, 0xF7BE, 0xEF9D, 0xD480, 0xE902 },
    { 0x8000, 0x850F, 0xD2A0, 0xC640, 0xAD80, 0x810F, 0xEF88, 0xA637, 0x80AB, 0x80EF, 0xDF01, 0xF3AE, 0xE765, 0x8060, 0xB9E0, 0x8088 },
    { 0x8000, 0x80CB, 0x8044, 0x80AA, 0xE321, 0x8088, 0xA637, 0xC220, 0xCE80, 0x8060, 0xF3AE, 0xDF00, 0xEB65, 0x80EE, 0x80A9, 0xB9E0 },
    { 0x8000, 0x9193, 0x810F, 0x8530, 0xEB67, 0x8510, 0xDF00, 0x8140, 0x850F, 0x80CB, 0x80A0, 0x8060, 0xCA60, 0x8088, 0xA637, 0xAA59 },
    { 0x8000, 0xFFFB, 0x8060, 0x8140, 0xC220, 0xF7B2, 0x8100, 0x8510, 0x8080, 0x8180, 0xEB67, 0x8521, 0xDF01, 0x80A0, 0xF3AD, 0x8020 },
};

/* What is painted, and the original's dots under it. */
static Canvas art;
static Picture nes;

/* ---- the strip of film ---- */

typedef struct { int top, end; } Strip;

static bool on_strip(Strip s, int y) { return y >= s.top && y < s.end; }

/* It is glossy, and brighter at the upper left. Across the second page the light comes back softly, so that the two
 * fit together at both ends. The holes are cut, so their lower right edge is lit. */
static void paint_film(Strip s, const Mask *holes, bool second) {
    EACH_PLACE(y, x) {
        if (!on_strip(s, y)) continue;
        const double across = second ? 255 * (1 - easel_smooth(x, 0, 255)) : x, down = (y - s.top - 20 - across * .12) / 16;
        Hue hue = ramp_at(&BLUE, .66 - .34 * ((double)(y - s.top) / (s.end - s.top)) - .10 * (across / 255) + .05 * exp(-(down * down)));
        if (y == s.top) hue = easel_hue(0x5494CC);
        else if (y == s.top + 1) hue = ramp_at(&BLUE, .80);
        else if (y == s.end - 1) hue = easel_hue(BLUE.rgb[0]);
        else if (y == s.end - 2) hue = easel_hue(BLUE.rgb[1]);
        if (holes->at[y][x]) hue = (Hue){ 0, 0, 0 };
        else if (mask_at(holes, y - 1, x) || mask_at(holes, y, x - 1)) hue = easel_hue(0x4C88C0);
        else if (mask_at(holes, y + 1, x) || mask_at(holes, y, x + 1)) hue = easel_hue(BLUE.rgb[1]);
        art.at[y][x] = hue;
    }
}

/* m throws a shadow on what lies under it, to the lower right. */
static void cast(const Mask *m, const Mask *on, int far, double much) {
    EACH_PLACE(y, x) {
        if (!on->at[y][x]) continue;
        for (int i = 1; i <= far; i++)
            if (mask_at(m, y - i, x - i)) {
                art.at[y][x] = easel_dim(art.at[y][x], 1 - much * (1 - (i - 1) / (far + .5)));
                break;
            }
    }
}

typedef struct { double middle, light, shade, wide, falls; } Metal;

static void paint_metal(const Mask *m, const Ramp *colors, Metal is) {
    int top = VIEW_H, last = 0;
    EACH_PLACE(y, x)
        if (m->at[y][x]) {
            if (top == VIEW_H) top = y;
            last = y;
        }
    const int high = last > top ? last - top : 1;
    EACH_PLACE(y, x) {
        if (!m->at[y][x]) continue;
        const Rim rim = mask_rim(m, y, x, is.wide);
        art.at[y][x] = ramp_at(colors, is.middle + is.light * rim.light - is.shade * rim.shade - is.falls * (y - top) / high);
    }
}

/* A letter's dots get darker from its first line to its seventh. */
static Hue letter(const Ramp *colors, int line, double first, double last) { return ramp_at(colors, first - (first - last) * line / 6); }

/* All places that can be reached from one at the left edge without crossing gold. */
static void flood(Strip s, const Mask *gold, int from, Mask *out) {
    static uint16_t list[VIEW_H * VIEW_W];
    int n = 1;
    memset(out, 0, sizeof *out);
    list[0] = (uint16_t)(from * VIEW_W);
    out->at[from][0] = true;
    for (int i = 0; i < n; i++) {
        static const int NEXT[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int j = 0; j < 4; j++) {
            const int y = list[i] / VIEW_W + NEXT[j][0], x = list[i] % VIEW_W + NEXT[j][1];
            if (!on_strip(s, y) || x < 0 || x >= VIEW_W || gold->at[y][x] || out->at[y][x]) continue;
            out->at[y][x] = true;
            list[n++] = (uint16_t)(y * VIEW_W + x);
        }
    }
}

/* The sign's frame has gaps, so what lies between its first and its last line of gold is inside as well. */
static void keep_out(const Mask *gold, int from, int to, Mask *around) {
    for (int x = from; x < to; x++) {
        int top = VIEW_H, last = -1;
        for (int y = 0; y < VIEW_H; y++)
            if (gold->at[y][x]) {
                if (top == VIEW_H) top = y;
                last = y;
            }
        for (int y = top; y <= last; y++) around->at[y][x] = false;
    }
}

static void quantize(const Palettes palettes, Picture *out) {
    for (int row = 0; row < VIEW_H / 8; row++)
        for (int col = 0; col < VIEW_W / 8; col++) easel_tile(&art, palettes, row, col, out);
}

/* ---- the title ---- */

#define MASK(name, test) EACH_PLACE(y, x) name.at[y][x] = (test)
#define IS(color) (nes.dot[y][x] == (color))

static void paint_maker(void) {
    enum { UNDER = 50, SIGN_END = 108 };
    static Mask m;
    MASK(m, IS(SILVER_NES) && y < UNDER);
    paint_metal(&m, &GRAY, (Metal){ .72, .22, .20, .7, .30 });
    MASK(m, IS(GOLD_NES) && y < UNDER && x < SIGN_END);
    paint_metal(&m, &GOLD, (Metal){ .66, .24, .26, .8, .12 });
    MASK(m, IS(RED_NES) && y < UNDER && x < SIGN_END);
    paint_metal(&m, &RED, (Metal){ .66, .24, .28, .8, .12 });
}

/* The second page has only words. */
static void paint_title(bool second) {
    enum { SIGN_LEFT = 41, SIGN_RIGHT = 212, HOLE = 30, SPECK = 4, SMALL = 14, WORDS = 108, NUMBER = 100 };
    static const Strip STRIP = { 56, 224 };
    static Mask holes, ink, gold, green, around, inside, frame, line, black, fill, m, on;
    static Parts parts;
    memset(&art, 0, sizeof art);
    if (!second) paint_maker();

    MASK(m, IS(BLACK) && ((y >= 60 && y < 76) || (y >= 204 && y < 220)));
    mask_parts(&m, &parts);
    MASK(holes, m.at[y][x] && parts.size[parts.number[y][x]] >= HOLE); /* and no point of the name */
    paint_film(STRIP, &holes, second);
    MASK(ink, IS(BLACK) && on_strip(STRIP, y) && !holes.at[y][x]);
    MASK(gold, IS(GOLD_NES) && on_strip(STRIP, y));
    MASK(green, IS(GREEN_NES));

    /* The sign: its frame has the strip around it, and its letters have thin lines of the same gold. */
    flood(STRIP, &gold, 60, &around);
    keep_out(&gold, SIGN_LEFT, SIGN_RIGHT, &around);
    MASK(m, on_strip(STRIP, y) && !around.at[y][x] && !gold.at[y][x] && IS(BLUE_NES));
    mask_parts(&m, &parts);
    EACH_PLACE(y, x)
        if (m.at[y][x] && parts.size[parts.number[y][x]] < SPECK && (x < SIGN_LEFT || x >= SIGN_RIGHT)) around.at[y][x] = true;
    MASK(inside, on_strip(STRIP, y) && !around.at[y][x] && !gold.at[y][x]);
    MASK(m, gold.at[y][x] && mask_around(&around, y, x));
    MASK(frame, m.at[y][x] || (gold.at[y][x] && mask_beside(&m, y, x)));
    MASK(line, gold.at[y][x] && !frame.at[y][x]);
    MASK(fill, inside.at[y][x] && !green.at[y][x]);
    MASK(black, frame.at[y][x] || (inside.at[y][x] && IS(BLACK) && y < 118 && !fill.at[y][x]));

    MASK(m, gold.at[y][x] || green.at[y][x] || fill.at[y][x]);
    MASK(on, around.at[y][x] && !holes.at[y][x] && !ink.at[y][x]);
    cast(&m, &on, 4, .60);
    MASK(m, (ink.at[y][x] || IS(RED_NES)) && around.at[y][x]);
    MASK(on, on.at[y][x] && IS(BLUE_NES));
    cast(&m, &on, 1, .45);

    EACH_PLACE(y, x)
        if (green.at[y][x]) art.at[y][x] = ramp_at(&GREEN, .92 - .62 * (y - 108) / 38 - .10 * (x - 18) / 220);
    cast(&black, &green, 3, .55);
    MASK(m, line.at[y][x] || fill.at[y][x]);
    cast(&m, &green, 2, .55);

    /* Its letters go from black to the strip's blue, without the original's pattern of dots. */
    mask_parts(&fill, &parts);
    EACH_PLACE(y, x) {
        if (!fill.at[y][x]) continue;
        const double down = easel_clip((y - 119) / 27., 0, 1);
        const Rim rim = mask_rim(&fill, y, x, .6);
        const Hue hue = parts.size[parts.number[y][x]] < SMALL ? easel_hue(0x002850) : ramp_at(&FILL, .02 + .84 * easel_smooth(y, 110, 148));
        const double light = rim.light * .10 * (down * .8 + .2), shade = rim.shade * .05 * down;
        art.at[y][x] = (Hue){ easel_clip(hue.r + light * .7 - shade, 0, 1), easel_clip(hue.g + light * .9 - shade, 0, 1), easel_clip(hue.b + light * 1.1 - shade, 0, 1) };
    }
    paint_metal(&frame, &GOLD, (Metal){ .60, .36, .42, .7, .06 });
    EACH_PLACE(y, x) {
        if (line.at[y][x]) art.at[y][x] = ramp_at(&GOLD, .86 - .42 * easel_smooth(y, 108, 150));
        const bool rim = inside.at[y][x] && IS(BLACK) && mask_beside(&green, y, x) && !mask_beside(&line, y, x);
        const bool mark = IS(BLACK) && inside.at[y][x] && x > 210 && y > 124 && y < 132;
        if (rim || mark || (ink.at[y][x] && around.at[y][x])) art.at[y][x] = (Hue){ 0, 0, 0 };
    }

    /* The words. */
    MASK(m, IS(RED_NES) && on_strip(STRIP, y) && !second && y < WORDS);
    EACH_PLACE(y, x) {
        if (m.at[y][x]) {
            const Rim rim = mask_rim(&m, y, x, .55);
            art.at[y][x] = ramp_at(&RED, .80 - .46 * easel_smooth(y, 76, 104) + .20 * rim.light - .20 * rim.shade);
        } else if (IS(RED_NES) && on_strip(STRIP, y) && y % 8 < 7) art.at[y][x] = letter(&RED, y % 8, .90, .46);
    }
    if (second) return;
    MASK(m, ink.at[y][x] && x >= 148 && x <= 164 && y >= 78 && y < 106);
    mask_parts(&m, &parts);
    MASK(m, m.at[y][x] && parts.size[parts.number[y][x]] > NUMBER);
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&m, y, x, .6);
        if (m.at[y][x]) art.at[y][x] = ramp_at(&IRON, .20 + .62 * rim.light - .10 * rim.shade - .10 * (y - 80) / 24);
    }
}

/* ---- the start menu ---- */

static void paint_menu(void) {
    enum { UNDER = 96, LEAF_LEFT = 66, LEAF_RIGHT = 190, SIGN_LEFT = 79, SIGN_RIGHT = 177 };
    static const Strip STRIP = { 24, 216 }, SIGN = { 24, 96 };
    static Mask holes, ink, box, core, logo, leaf, field, gold, around, frame, m, on;
    static Plane soft, near, all;
    memset(&art, 0, sizeof art);
    MASK(holes, IS(BLACK) && ((y >= 28 && y < 44) || (y >= 196 && y < 212)));
    paint_film(STRIP, &holes, false);
    MASK(ink, IS(BLACK) && on_strip(STRIP, y) && !holes.at[y][x]);

    /* The box has a soft edge where the original has a pattern of dots. */
    MASK(box, x >= 38 && x < 220 && y >= UNDER && y < 194);
    MASK(core, x >= 47 && x < 210 && y >= 104 && y < 182);
    MASK(m, box.at[y][x] && !IS(BLUE_NES));
    plane_of(&m, &soft);
    plane_blur(&soft, 1.7);
    MASK(logo, !box.at[y][x] && on_strip(STRIP, y) && !holes.at[y][x]);
    EACH_PLACE(y, x) {
        if (box.at[y][x]) art.at[y][x] = easel_dim(art.at[y][x], 1 - easel_smooth(soft.at[y][x], .04, .90));
        if (core.at[y][x] || (ink.at[y][x] && logo.at[y][x])) art.at[y][x] = (Hue){ 0, 0, 0 };
    }
    MASK(m, logo.at[y][x] && (ink.at[y][x] || IS(GOLD_NES) || IS(GOLD_DARK) || IS(GREEN_NES) || IS(WHITE_NES)));
    MASK(on, logo.at[y][x] && IS(BLUE_NES));
    cast(&m, &on, 3, .5);

    MASK(leaf, logo.at[y][x] && (x < LEAF_LEFT || x > LEAF_RIGHT) && (IS(GOLD_NES) || IS(GOLD_DARK)));
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&leaf, y, x, .7);
        if (leaf.at[y][x]) art.at[y][x] = ramp_at(&GOLD, (IS(GOLD_NES) ? .70 : .36) + .20 * rim.light - .16 * rim.shade);
    }

#define ON_SIGN (logo.at[y][x] && x >= LEAF_LEFT && x <= LEAF_RIGHT && y < UNDER)
    MASK(gold, ON_SIGN && (IS(GOLD_NES) || IS(WHITE_NES)));
    flood(SIGN, &gold, 50, &around);
    keep_out(&gold, SIGN_LEFT, SIGN_RIGHT, &around);
    MASK(m, IS(GREEN_NES));
    plane_of(&m, &soft);
    plane_blur(&soft, 1);
    MASK(field, ON_SIGN && !gold.at[y][x] && (!around.at[y][x] || (!IS(BLUE_NES) && soft.at[y][x] > .08)));
    EACH_PLACE(y, x)
        if (field.at[y][x]) art.at[y][x] = ramp_at(&FIELD, .86 - .86 * easel_smooth(y, 58, 80));
    cast(&gold, &field, 2, .6);
    MASK(frame, gold.at[y][x] && mask_around(&around, y, x));
    paint_metal(&frame, &GOLD, (Metal){ .62, .34, .36, .7, 0 });
    EACH_PLACE(y, x) { /* a white shine runs across its letters */
        if (!gold.at[y][x] || frame.at[y][x]) continue;
        const double down = (y - 70) / 3.4, shine = exp(-(down * down));
        art.at[y][x] = easel_mix(ramp_at(&GOLD, .80 - .36 * easel_smooth(y, 72, 84)), (Hue){ 1, 1, .97 }, shine);
    }

    /* The silver frame, and the words in it. */
    MASK(m, core.at[y][x] && (IS(SILVER_DARK) || IS(BLUE_NES) || IS(SILVER_NES)));
    EACH_PLACE(y, x) {
        all.at[y][x] = m.at[y][x];
        near.at[y][x] = !m.at[y][x] ? 0 : IS(SILVER_NES) ? .74 : IS(SILVER_DARK) ? .40 : .20;
    }
    plane_blur(&all, .6);
    plane_blur(&near, .6);
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&m, y, x, .7);
        const double own = IS(SILVER_NES) ? .80 : IS(SILVER_DARK) ? .44 : .20;
        if (m.at[y][x]) art.at[y][x] = ramp_at(&SILVER, .6 * own + .4 * (near.at[y][x] / fmax(all.at[y][x], 1e-6)) + .16 * rim.light - .14 * rim.shade);
        else if (core.at[y][x] && IS(WHITE_NES) && ((y >= 129 && y < 136) || (y >= 153 && y < 160))) art.at[y][x] = letter(&WHITE, y % 8 - 1, 1, .55);
    }
}

/* ---- all of it ---- */

/* What a picture was painted from. */
typedef struct { const uint8_t *chr; Screen screen; bool used; } Made;

static bool made_from(Made *made, const Screen *s, const Rom *rom) {
    if (made->used && made->chr == rom->chr && !memcmp(&made->screen, s, sizeof *s)) return true;
    *made = (Made){ rom->chr, *s, true };
    return false;
}

void title_draw(const Screen *s, const Rom *rom, int x, Picture *out) {
    static Picture page[2];
    static Made made;
    if (!made_from(&made, s, rom))
        for (int i = 0; i < 2; i++) {
            screen_draw(s, rom, i * VIEW_W, &nes);
            paint_title(i);
            quantize(TITLE_COLORS, &page[i]);
        }
    EACH_PLACE(y, i) {
        const int at = (x + i) % (2 * VIEW_W);
        out->dot[y][i] = page[at / VIEW_W].dot[y][at % VIEW_W];
    }
}

void title_draw_menu(const Screen *s, const Rom *rom, Picture *out) {
    static Picture page;
    static Made made;
    if (!made_from(&made, s, rom)) {
        screen_draw(s, rom, 0, &nes);
        paint_menu();
        quantize(MENU_COLORS, &page);
    }
    memcpy(out->dot, page.dot, sizeof page.dot);
}

void title_draw_words(const Picture *words, int top, Picture *out) {
    enum { LINES = 7 };
    for (int line = 0; line < LINES; line++)
        for (int x = 0; x < VIEW_W; x++)
            if (words->dot[top + line][x] != TITLE_NOTHING) out->dot[top + line][x] = easel_dot(letter(&WHITE, line, 1, .55));
}

void title_draw_cursor(const Picture *cursor, Picture *out) {
    static Mask m;
    EACH_PLACE(y, x) m.at[y][x] = cursor->dot[y][x] == RED_NES;
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&m, y, x, .8);
        if (m.at[y][x]) out->dot[y][x] = easel_dot(ramp_at(&RED, .66 + .24 * rim.light - .26 * rim.shade));
        else if (cursor->dot[y][x] != TITLE_NOTHING) out->dot[y][x] = cursor->dot[y][x] == BLACK ? SNES_COLOR : easel_dot((Hue){ 1, 1, 1 });
    }
}
