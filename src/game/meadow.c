#include "meadow.h"

#include <math.h>
#include <string.h>

#include "easel.h"
#include "grave.h"

/* Color numbers of the original's day. */
enum { STONE_DARK = 0x00, DEEP_NES = 0x01, STONE_NES = 0x10, LAKE_NES = 0x11, HILL_NES = 0x18, GRASS_NES = 0x1A, WHITE_NES = 0x20, HILL_LIGHT = 0x28, SKY_NES = 0x2C };
/* And of the figures. */
enum { GLOW = 0x03, GLOW_LIGHT = 0x13, RED_NES = 0x15, HAIR_NES = 0x27, SKIN_NES = 0x36 };

enum { NIGHT, EVENING, DAY, TIMES };
typedef struct {
    Ramp sky;
    uint32_t snow, rock, rock_dark, slate;
    Ramp hill, deep, lake, grass, mound, stone;
    uint32_t bark, mist;
} Time;
static const Time TIME[TIMES] = {
    [NIGHT] = { { 5, { 0x00203C, 0x002C58, 0x003C76, 0x0C5088, 0x286C9C } }, 0xF0F8FF, 0xA0B4CC, 0x50688C, 0x142840,
        { 6, { 0x04101C, 0x0C2840, 0x1C4460, 0x40647C, 0x688898, 0x98B0B8 } }, { 2, { 0x000814, 0x001428 } }, { 4, { 0x002C58, 0x003C70, 0x0C5080, 0x28688C } },
        { 5, { 0x0C1418, 0x24302C, 0x40504C, 0x606C68, 0xA4ACA8 } }, { 5, { 0x0A0C10, 0x24282C, 0x44484C, 0x6C7074, 0x9CA4A8 } },
        { 7, { 0x141A26, 0x343C4C, 0x586070, 0x848C9C, 0xA8B0BC, 0xD4DCE8, 0xFFFFFF } }, 0x1C3450, 0x081C30 },
    [EVENING] = { { 5, { 0x701018, 0xA01C0C, 0xC72E00, 0xE85A10, 0xFC9C38 } }, 0xFFF0D8, 0xE8A890, 0x905868, 0x482838,
        { 6, { 0x3C0C10, 0x781808, 0xB02C08, 0xD04C28, 0xF87850, 0xFFAC80 } }, { 2, { 0x3C1C08, 0x5C3008 } }, { 4, { 0xD06C00, 0xF08C00, 0xFAB020, 0xFFDC70 } },
        { 5, { 0x1C2400, 0x384800, 0x587000, 0x748814, 0xA8A83C } }, { 5, { 0x1C0C02, 0x402004, 0x643408, 0x94541C, 0xBC7C3C } },
        { 7, { 0x28201E, 0x4E4240, 0x746664, 0x9C8E88, 0xBCAEA4, 0xE4D4C0, 0xFFF4DC } }, 0x54221A, 0x38141A },
    [DAY] = { { 5, { 0x0888C8, 0x18B0E8, 0x2CD5F6, 0x70E4FA, 0xB8F4FC } }, 0xFFFFFF, 0xC4D4E4, 0x7890A8, 0x28405C,
        { 6, { 0x26340A, 0x4A6408, 0x6C8408, 0x98A408, 0xC4CC18, 0xE0E468 } }, { 2, { 0x0A2A90, 0x0C3CB8 } }, { 4, { 0x0C48D8, 0x0D57FF, 0x3C88FF, 0x78B8FF } },
        { 5, { 0x002C08, 0x005C10, 0x008C08, 0x10A810, 0x58CC38 } }, { 5, { 0x1C1406, 0x443808, 0x6C6808, 0x98940C, 0xC4C02C } },
        { 7, { 0x26262C, 0x4C4C54, 0x707078, 0x9A9AA0, 0xB8B8BC, 0xE0E0E0, 0xFFFFFF } }, 0x4A3424, 0x16303C },
};

/* The palettes, worked out once from the approved paintings. */
static const Palettes COLORS[TIMES] = {
    [NIGHT] = {
        { 0x8000, 0x8864, 0x8443, 0x9593, 0xE77C, 0xCE96, 0xC654, 0x8421, 0xF3BD, 0xEF9D, 0xB9F2, 0xD6F8, 0xFBDD, 0xFFFE, 0x8886, 0xDF3A },
        { 0x8000, 0xA128, 0x8C84, 0x8442, 0x8C83, 0x8863, 0x94C6, 0x8421, 0xC653, 0x90A5, 0x80ED, 0xA98C, 0x8CA4, 0xD6D8, 0xCE95, 0xB9F0 },
        { 0x8000, 0xEB5C, 0x80ED, 0x80EE, 0x80CC, 0xF39D, 0xFFFF, 0xFBDE, 0x80CB, 0xD2B8, 0x80CD, 0x84CC, 0x88ED, 0xDF1A, 0x84CB, 0x810F },
        { 0x8000, 0x8D71, 0x9192, 0x8D92, 0xBA34, 0x88A7, 0xF7DF, 0x8865, 0x9172, 0x8421, 0x8D51, 0x8443, 0xEFBE, 0x91B3, 0x8D50, 0xE75B },
        { 0x8000, 0xA9B0, 0x8530, 0x8886, 0xEB9D, 0x8444, 0xBA14, 0xB1F2, 0xCE94, 0xE33B, 0x8421, 0x8466, 0x8465, 0x850F, 0x8CA7, 0x910B },
        { 0x8000, 0x80AB, 0x80A9, 0xFFFF, 0x80AA, 0xF39D, 0xD2B8, 0x8864, 0x80CB, 0xCADA, 0xFBDE, 0x8089, 0x8421, 0xEB5C, 0x8886, 0xDF1A },
        { 0x8000, 0x88EB, 0x8444, 0x8951, 0x8D71, 0x9191, 0x8022, 0x8530, 0xA18F, 0xE77C, 0x8D70, 0x88A7, 0x8465, 0x8550, 0xADF1, 0xDB1A },
        { 0x8000, 0x80EE, 0x850E, 0xF39D, 0xFFFF, 0xD2B8, 0x852F, 0x94C6, 0x8421, 0x810F, 0x8D2F, 0x8530, 0x8864, 0xE33B, 0x850F, 0xA128 },
    },
    [EVENING] = {
        { 0x8000, 0x8420, 0xD287, 0x8840, 0x9D20, 0xA980, 0xB1C1, 0xF620, 0xBA02, 0x94E0, 0xC645, 0xFF08, 0x8C80, 0xFA82, 0xF2A6, 0x94C0 },
        { 0x8000, 0xF162, 0xFBDE, 0xF142, 0xED41, 0xE901, 0x9441, 0xD2B8, 0xDF1A, 0x8820, 0x9842, 0xA062, 0xFFFF, 0xF39D, 0xED21, 0xEB5C },
        { 0x8000, 0xF162, 0x8C21, 0xA061, 0x8401, 0xDA93, 0xF5E5, 0xF5C4, 0xC5EF, 0xA560, 0xF5A3, 0xCE51, 0x9442, 0xCD64, 0xA8A1, 0x8820 },
        { 0x8000, 0xC862, 0x8820, 0xA062, 0xC462, 0xD0A1, 0x9842, 0xCC62, 0xD061, 0xC481, 0x9441, 0xC062, 0x8C21, 0x8801, 0xCC81, 0xD081 },
        { 0x8000, 0xA081, 0x9C43, 0xDA04, 0xB0E2, 0x9022, 0xA062, 0xF6A4, 0x9C61, 0x9443, 0xFF08, 0xE644, 0xFF4B, 0xEEA8, 0xFAC5, 0xC583 },
        { 0x8000, 0x8C22, 0xCE30, 0xFFBA, 0xB0C1, 0xEAF5, 0xFA05, 0x9463, 0xD9EE, 0x8401, 0xF5E5, 0xF757, 0xB9AC, 0xDA93, 0xA086, 0xCDAD },
        { 0x8000, 0xDCA1, 0xD081, 0xFFFF, 0xDF1A, 0xD481, 0x9843, 0xD881, 0xBC61, 0x9421, 0xF39D, 0xEB5C, 0xD2B8, 0x8820, 0xFBDE, 0xD061 },
        { 0x8000, 0xE0C0, 0xF9EA, 0xDCA0, 0xE4E1, 0xE946, 0xD6D9, 0xA062, 0xEF7C, 0x8C21, 0xE901, 0xE4C0, 0xF1A8, 0xFFFF, 0xC481, 0x9843 },
    },
    [DAY] = {
        { 0x8000, 0xAA7F, 0x8162, 0x9AC4, 0x99FF, 0x897F, 0x9B5E, 0xAF27, 0x81E1, 0x975E, 0xBB9E, 0x8661, 0x8102, 0x8421, 0x91BF, 0x9CA3 },
        { 0x8000, 0x8122, 0x8061, 0x80C1, 0x8443, 0xD3BF, 0x8181, 0x9283, 0x8CA7, 0x8601, 0x8020, 0x8864, 0xCE96, 0xB5AE, 0xFBDE, 0xF7BD },
        { 0x8000, 0xC79E, 0xCA97, 0x9062, 0xCBBF, 0x8443, 0x88A6, 0xD6D7, 0xEB5B, 0x94EB, 0xFBDF, 0xC255, 0xF3BD, 0x8884, 0x8CC7, 0x8421 },
        { 0x8000, 0x8421, 0xBF9E, 0x9062, 0xBDF0, 0x9484, 0xFFFF, 0xB5AE, 0x8EDD, 0xD295, 0xCA53, 0xC79E, 0x8C41, 0xD6B6, 0xE318, 0x9CA3 },
        { 0x8000, 0x8A7A, 0x8A5A, 0xDEF8, 0xB5E1, 0xA961, 0x8A9B, 0xDAE3, 0xC632, 0x8CA6, 0xE319, 0xD6B6, 0xCA61, 0x8441, 0xD294, 0x90A2 },
        { 0x8000, 0x8A9B, 0x8EBC, 0x8421, 0x975E, 0xD2B8, 0xF39D, 0x92FD, 0xDF1A, 0x973E, 0x971D, 0x8EDC, 0xEB5C, 0xFFFF, 0x9483, 0x9062 },
        { 0x8000, 0xA23F, 0x84B1, 0x8D16, 0xAA7F, 0xAE9F, 0x84D3, 0x88F4, 0x99BA, 0xA65F, 0xA1FB, 0x99FC, 0x8D36, 0xB6BF, 0x9178, 0x88F3 },
        { 0x8000, 0xA77E, 0x9483, 0xDF1A, 0x9CA3, 0xFFFF, 0x8421, 0xEB5C, 0x9062, 0xA35E, 0xB79E, 0xD2B8, 0xF39D, 0xAB7E, 0x9B5E, 0xB37E },
    },
};

/* Where the dice for each pattern begin. */
static const Dice BENDS = { 0x692416B3311EC79C, 0x2A21EB1BC4F483CC, 0x5BAE0A5743882BA5, 0xD1AD0F9F2CB8DBEF, false, 0 };
static const Dice BARK = { 0x76339B92F88FF6F3, 0x4F69F00C3A703764, 0xD1596989777D52AC, 0xA8EDB0F4250CAC59, false, 0 };
static const Dice EARTH = { 0x5C825305A7161047, 0x0134C9550AD417CF, 0x23D92C8736DB4358, 0x0EEBF9808748D9DB, false, 0 };
static const Dice STONES = { 0xE500C1D129CE9183, 0xD973B921E554EFEE, 0xAF6F7B8C936AB4A4, 0x4F020B7B2D10234D, false, 0 };
static const Dice TUFTS = { 0xD8883E496D47DFAC, 0x6CC161E471A4E179, 0x6A860436549D7887, 0x43AA67DD1E6EB5AB, false, 0 };
static const Dice OPEN_EARTH = { 0xF38B68FDD16B0F8D, 0xA7F7267AEF605897, 0xA7043C160277735A, 0x2ED88B8BC66ABE1F, false, 0 };

#define MASK(name, test) EACH_PLACE(y, x) name.at[y][x] = (test)
#define IS(color) (nes.dot[y][x] == (color))

/* What is painted, and the original's dots under it: those of the day, without words. */
static Canvas art;
static Picture nes;

/* ---- what is what in the scene ---- */

static Mask black, grave, cross, sides, peaks, hills, mound, water, land;
/* Where the scene begins in each row, right of the trunk. */
static int first[VIEW_H];

static void find_things(void) {
    enum { LEFT = 128, RIGHT = 160 };
    static Mask m;
    static Parts parts;
    static bool of_grave[PARTS_MOST + 1];
    for (int y = 0; y < VIEW_H; y++) {
        first[y] = -1;
        for (int x = VIEW_W - 1; x >= 0; x--)
            if (!IS(BLACK)) first[y] = x;
        if (y >= 145 && y < 176) first[y] = 48;
        if (y >= 16 && y < 20) first[y] = 70;
    }
    MASK(black, IS(BLACK));
    MASK(water, IS(LAKE_NES) || IS(DEEP_NES));
    MASK(mound, (IS(HILL_NES) || IS(HILL_LIGHT)) && y > 180);
    MASK(hills, (IS(HILL_NES) || IS(HILL_LIGHT)) && y <= 180);

#define STONY (IS(STONE_DARK) || IS(STONE_NES) || IS(WHITE_NES))
    MASK(m, STONY && y >= 127);
    mask_parts(&m, &parts);
    memset(of_grave, 0, sizeof of_grave);
    for (int y = 152; y < 200; y++)
        for (int x = LEFT; x <= RIGHT; x++) of_grave[parts.number[y][x]] = true;
    of_grave[0] = false;
    MASK(cross, STONY && ((x >= 142 && x <= 145 && y >= 129 && y <= 144) || (x >= 137 && x <= 150 && y >= 132 && y <= 135)));
    MASK(sides, STONY && y >= 159 && y <= 168 && ((x > 120 && x < LEFT) || (x >= RIGHT && x < 168)));
    MASK(grave, !sides.at[y][x] && (cross.at[y][x] || (of_grave[parts.number[y][x]] && x >= LEFT && x <= RIGHT && y >= 143)));
    MASK(peaks, STONY && y >= 126 && y < 150 && !grave.at[y][x]);
}

static void soften(const Mask *m, double by, Plane *out) {
    plane_of(m, out);
    plane_blur(out, by);
}

/* ---- from the sky to the lake ---- */

static void lighten(Hue *hue, Hue least) { *hue = (Hue){ fmax(hue->r, least.r), fmax(hue->g, least.g), fmax(hue->b, least.b) }; }

static void paint_sky(const Time *t, bool night) {
    enum { MOON_X = 92, MOON_Y = 43, STEPS = 22 };
    EACH_PLACE(y, x) { /* lighter toward the mountains, in steps as everywhere */
        if (!IS(SKY_NES)) continue;
        Hue hue = ramp_at(&t->sky, .10 + .86 * floor(easel_clip((y - 16) / 118., 0, 1) * STEPS) / STEPS);
        if (night) {
            const double far = hypot(x - MOON_X, y - MOON_Y), glow = exp(-fmax(far - 13, 0) / 13) * .30;
            hue = (Hue){ hue.r + glow * .62, hue.g + glow * .82, hue.b + glow };
        }
        art.at[y][x] = hue;
    }
}

static void paint_far(const Time *t) {
    static Mask m;
    static Plane near;
    soften(&peaks, 1.4, &near);
    MASK(m, grave.at[y][x] || sides.at[y][x]);
    static Plane by_grave, by_hill;
    soften(&m, .8, &by_grave);
    soften(&hills, 1.2, &by_hill);
    MASK(land, black.at[y][x] && y > 126 && y < 176 && x > first[y] && by_grave.at[y][x] <= .10);
    EACH_PLACE(y, x) {
        if (peaks.at[y][x]) { /* lit on the left, with their feet lost in the dark */
            const double foot = easel_clip((y - 128) / 24., 0, 1);
            const Rim rim = mask_rim(&peaks, y, x, 1);
            const Hue hue = IS(WHITE_NES) ? easel_mix(easel_hue(t->snow), easel_hue(t->rock), .62 * foot) : easel_mix(easel_hue(t->rock), easel_hue(t->rock_dark), .25 + .75 * foot);
            art.at[y][x] = easel_dim(hue, 1 + .05 * rim.light - .13 * rim.shade);
        }
        if (land.at[y][x]) {
            if (y < 152) art.at[y][x] = easel_dim(easel_hue(t->slate), easel_smooth(near.at[y][x], .05, .62) * .95);
            const double mist = rint(easel_smooth(y, 136, 158) * (1 - easel_smooth(y, 160, 175)) * 5) / 5;
            lighten(&art.at[y][x], easel_dim(easel_hue(t->mist), mist));
        }
        if (hills.at[y][x]) {
            const Rim rim = mask_rim(&hills, y, x, 1);
            art.at[y][x] = ramp_at(&t->hill, (IS(HILL_LIGHT) ? .74 : .42) + .16 * rim.light - .18 * rim.shade - .12 * easel_clip((y - 160) / 15., 0, 1));
        }
        if (land.at[y][x] && y >= 158 && by_hill.at[y][x] > .12) lighten(&art.at[y][x], easel_dim(easel_hue(t->hill.rgb[0]), easel_smooth(by_hill.at[y][x], .1, .7)));
    }
}

/* Light at the far shore, and the hills upside down in it. */
static void paint_lake(const Time *t, bool night) {
    static const struct { uint8_t y, from, to; } GLINT[] = { { 178, 72, 81 }, { 180, 181, 196 }, { 181, 100, 112 }, { 183, 74, 90 }, { 184, 206, 222 }, { 186, 102, 118 }, { 187, 178, 190 }, { 189, 60, 70 }, { 188, 236, 250 } };
    static Mask m;
    static Plane deep, all;
    MASK(m, IS(DEEP_NES));
    soften(&m, .9, &deep);
    soften(&water, .9, &all);
    EACH_PLACE(y, x) {
        if (!water.at[y][x]) continue;
        const double down = (y - 176) / 20.;
        const Hue lit = ramp_at(&t->lake, .92 - .75 * easel_clip(down, 0, 1) + .05 * sin(y * 1.9 + sin(x * .09) * 1.2));
        art.at[y][x] = easel_mix(lit, ramp_at(&t->deep, easel_clip(down * 1.6, 0, 1)), deep.at[y][x] / fmax(all.at[y][x], 1e-6));
    }
    for (unsigned i = 0; i < sizeof GLINT / sizeof *GLINT && !night; i++)
        for (int y = GLINT[i].y, x = GLINT[i].from; x < GLINT[i].to; x++) {
            if (!water.at[y][x]) continue;
            const double much = .55 * (.6 + .4 * sin(3.14159265358979 * (x - GLINT[i].from + .5) / (GLINT[i].to - GLINT[i].from)));
            const Hue was = easel_dim(art.at[y][x], .55), lit = easel_dim(ramp_at(&t->lake, 1), much);
            art.at[y][x] = (Hue){ was.r + lit.r, was.g + lit.g, was.b + lit.b };
        }
}

/* ---- the meadow ---- */

static double level(double light) { return rint(easel_clip(light, 0, 1.2) * 7) / 7; }
/* The last rows end in the dark. */
static double level_at(int y) { return level(1.2 * easel_smooth(223 - y, 0, 11)); }
static Hue blade(const Ramp *grass, double tone, double light) { return easel_dim(ramp_at(grass, tone * (.45 + .55 * fmin(light, 1))), fmin(light * 1.25, 1)); }

/* Tufts, as SNES games have them: hard dots of a few greens, upright or leaning a little, bright at the tip and dark
 * where they meet the ground. From the back to the front, and larger there. A blade has the light of the place it
 * grows from, so shadows end in blades. */
static void paint_meadow(const Time *t, bool night) {
    enum { TOP = 188, END = 231, BLADES = 5, HIDDEN_LEFT = 118, HIDDEN_RIGHT = 172 };
    static const int ORDER[BLADES] = { 0, 4, 1, 3, 2 };
    static Mask m, lawn, taken;
    static Plane light, ramp;
    double top[VIEW_W], slope[VIEW_W];
    MASK(m, IS(GRASS_NES));
    soften(&m, 2.4, &light);
#define BY_GRAVE(until) (x >= 127 && x <= 161 && y < (until))
    MASK(lawn, IS(GRASS_NES) || (light.at[y][x] > .06 && y >= TOP && !water.at[y][x] && !grave.at[y][x] && !mound.at[y][x] && !sides.at[y][x] && !BY_GRAVE(206) && x >= first[y]));
    MASK(taken, grave.at[y][x] || sides.at[y][x] || mound.at[y][x] || BY_GRAVE(204));
    for (int x = 0; x < VIEW_W; x++) {
        top[x] = VIEW_H;
        for (int y = VIEW_H - 1; y >= 0; y--)
            if (lawn.at[y][x]) top[x] = y;
    }
    for (int x = HIDDEN_LEFT + 1; x < HIDDEN_RIGHT; x++) top[x] = top[HIDDEN_LEFT] + (top[HIDDEN_RIGHT] - top[HIDDEN_LEFT]) * (x - HIDDEN_LEFT) / (HIDDEN_RIGHT - HIDDEN_LEFT);
    EACH_PLACE(y, x) ramp.at[y][x] = top[x];
    plane_blur(&ramp, 1.6);
    for (int x = 0; x < VIEW_W; x++) {
        const int left = x ? x - 1 : 0, right = x < VIEW_W - 1 ? x + 1 : x;
        slope[x] = (ramp.at[0][right] - ramp.at[0][left]) / (right - left);
    }
    EACH_PLACE(y, x) {
        double l = easel_smooth(light.at[y][x], .04, .27) * (1 - .50 * easel_smooth(y, 206, 228));
        if (night) { /* the moon lights a strip, narrower as it comes nearer */
            const int down = y - TOP - 2, off = 100 * (x - 100) - 60 * down;
            l *= .62 + .62 * (y < 227 ? easel_smooth(1 - fabs((double)off) / (2600 - 35 * down), 0, .40) : 0);
        }
        light.at[y][x] = l;
        if (lawn.at[y][x]) art.at[y][x] = blade(&t->grass, .24, fmin(level(l), level_at(y)));
    }
    Dice dice = TUFTS;
    double y = TOP;
    while (y < END) {
        const double near = fmin((y - TOP) / 38, 1), wide = 7.5 + 6.5 * near;
        const int row = (int)fmin(y, 221);
        double x = first[row] - dice_roll(&dice) * wide;
        while (x < VIEW_W + 2) {
            const double tall = 5.2 + 4.6 * near + dice_roll(&dice) * 1.5, tone = .08 * (dice_of_three(&dice) - 1);
            const int foot_y = (int)rint(y + (dice_of_three(&dice) - 1));
            for (int i = 0; i < BLADES; i++) {
                const double side = (ORDER[i] - 2) / 2.; /* the left ones have more light */
                const double root = x + side * (wide * (.30 + .02 * near)), high = tall * (1 - .38 * fabs(side)) + dice_between(&dice, -.4, .9);
                const double lean = side * (2 + 1.2 * near) + .4;
                const int foot_x = (int)rint(root), dots = (int)rint(high);
                if (foot_x < 0 || foot_x >= VIEW_W || foot_y >= VIEW_H || taken.at[foot_y][foot_x]) continue;
                const int middle = (int)easel_clip(foot_y - rint(dots * .6 * near), 0, VIEW_H - 1);
                const double lit = level(light.at[middle][foot_x]);
                if (!lawn.at[middle][foot_x] || lit <= 0) continue;
                const double crown = .16 * exp(-fmax(foot_y - top[foot_x], 0) / 5) * (1 - 1.6 * easel_clip(slope[foot_x], -.3, .3));
                for (int j = 0; j < dots; j++) {
                    const double up = (double)j / (dots > 1 ? dots - 1 : 1);
                    const int to_x = (int)rint(root + lean * up * up), to_y = foot_y - j;
                    if (to_x < 0 || to_x >= VIEW_W || to_y < 0 || to_x < first[to_y] || to_y < top[to_x] - 2 || taken.at[to_y][to_x]) continue;
                    if (!lawn.at[to_y][to_x] && !water.at[to_y][to_x] && nes.dot[to_y][to_x] != SKY_NES && !black.at[to_y][to_x]) continue;
                    const double tip = j == dots - 1 ? .30 : j == dots - 2 ? .20 : j == dots - 3 ? .10 * near : 0;
                    const double bright = .08 + .44 * fmin(up * 1.35, 1) + tip * (side > .3 ? .45 : 1) - .14 * side + tone + crown * .8;
                    const double least = level_at(to_y);
                    if (least > 0) art.at[to_y][to_x] = blade(&t->grass, rint(easel_clip(bright, .05, 1) * 7) / 7, fmin(lit, least));
                }
            }
            x += wide * dice_between(&dice, .70, .98);
        }
        y += 3.2 + 2.8 * near;
    }
}

/* ---- the grave ---- */

static double stone_value(int y, int x) { return IS(STONE_DARK) ? .38 : IS(STONE_NES) ? .62 : IS(WHITE_NES) ? .92 : 0; }

static void paint_grave(const Time *t) {
    static Mask figure;
    static Plane near, all, rough;
    soften(&grave, .75, &all);
    EACH_PLACE(y, x) near.at[y][x] = grave.at[y][x] ? stone_value(y, x) : 0;
    plane_blur(&near, .75);
    EACH_PLACE(y, x) near.at[y][x] /= fmax(all.at[y][x], 1e-6);
    plane_noise(&rough, STONES, 1.1);
#define CUT(y, x) (black.at[y][x] && (x) >= 132 && (x) <= 157 && (y) >= 183 && (y) <= 196)
#define NICHE (x >= 136 && x <= 151 && y >= 156 && y <= 178)
    EACH_PLACE(y, x) {
        if (!grave.at[y][x]) continue;
        const Rim rim = mask_rim(&grave, y, x, .8);
        double light = IS(WHITE_NES) ? .93 : stone_value(y, x) * .45 + near.at[y][x] * .55;
        light += -.0045 * (x - 143) - .0022 * (y - 170) + .05 * (rough.at[y][x] - .5) + (IS(STONE_DARK) ? 0 : .05 * rim.light) - .11 * rim.shade;
        if (cross.at[y][x]) light = (IS(WHITE_NES) ? .95 : .64) - .10 * rim.shade;
        art.at[y][x] = ramp_at(&t->stone, light);
        /* The lower right edge of each cut letter catches the light. */
        if (y > 183 && y < 199 && IS(STONE_NES) && (CUT(y - 1, x - 1) || CUT(y - 1, x))) {
            const Hue lit = easel_dim(art.at[y][x], 1.17);
            art.at[y][x] = (Hue){ fmin(lit.r, 1), fmin(lit.g, 1), fmin(lit.b, 1) };
        }
    }
    MASK(figure, NICHE && grave.at[y][x] && x <= 147 && y < 177);
    EACH_PLACE(y, x) {
        if (CUT(y, x)) art.at[y][x] = easel_dim(ramp_at(&t->stone, .05), .6);
        if (NICHE && black.at[y][x]) art.at[y][x] = easel_dim(ramp_at(&t->stone, .05), .25 + .55 * easel_smooth(x - y * .3, 86, 102));
        if (figure.at[y][x]) {
            const Rim rim = mask_rim(&figure, y, x, 1);
            art.at[y][x] = ramp_at(&t->stone, (IS(STONE_NES) ? .66 : .36) * .6 + .4 * near.at[y][x] + .18 * rim.light - .14 * rim.shade);
        }
        if (sides.at[y][x]) art.at[y][x] = ramp_at(&t->stone, (IS(STONE_DARK) ? .34 : IS(STONE_NES) ? .6 : .95) - ((y - 159) % 4 == 1 ? .10 : 0));
    }
}

static void paint_mound(const Time *t) {
    static Plane rough, near;
    plane_noise(&rough, EARTH, .8);
    soften(&mound, 1.1, &near);
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&mound, y, x, 1.2);
        if (mound.at[y][x]) art.at[y][x] = ramp_at(&t->mound, (IS(HILL_LIGHT) ? .78 : .48) + .14 * rim.light - .16 * rim.shade - .22 * easel_clip((y - 198) / 9., 0, 1) + .12 * (rough.at[y][x] - .5));
        else if (black.at[y][x] && near.at[y][x] > .12 && y > 196) art.at[y][x] = easel_dim(easel_hue(t->mound.rgb[0]), easel_smooth(near.at[y][x], .1, .6));
    }
}

/* ---- the tree ---- */

/* It stays black, with a hint of bark in long uneven streaks, and a little light on its upper edges. */
static void paint_tree(const Time *t) {
    enum { THICK = 12, EDGE = 9, TOP = 16 };
    static Mask wood;
    static Plane streaks, bends;
    plane_streaks(&bends, BENDS, 9, 26);
    plane_streaks(&streaks, BARK, 1.1, 17);
    EACH_PLACE(y, x) {
        const bool trunk = x < first[y];
        const bool branch = y < 136 && !(land.at[y][x] && y >= 128) && !(y >= 126 && x >= 46);
        wood.at[y][x] = black.at[y][x] && y >= TOP && (branch || trunk) && (x < 124 || y < 124);
    }
    EACH_PLACE(y, x) {
        if (!wood.at[y][x]) continue;
        const int above = mask_run(&wood, y, x, -1, 0, THICK), below = mask_run(&wood, y, x, 1, 0, THICK);
        const double thick = fmin(above + below, THICK) / THICK, bend = x + 3.2 * (bends.at[y][x] - .5) * 2 + .03 * y;
        const double streak = .6 * streaks.at[y][x] + .4 * (.5 + .5 * sin(bend * .95));
        const double inside = y > TOP + 1 ? easel_clip((fmin(first[y], 52) - 6 - x) / 26, 0, 1) : 0;
        const double bark = (.05 + .55 * easel_smooth(streak, .52, .85)) * inside * (.55 + .45 * easel_clip(1 - x / 60., 0, 1)) * easel_smooth(y, 16, 30) * (1 - easel_smooth(y, 200, 236));
        const double edge = y > TOP + 1 ? .50 * exp(-((above < EDGE ? above : EDGE) - 1) / .8) * (.55 + .45 * thick) : 0;
        art.at[y][x] = easel_dim(easel_hue(t->bark), rint(easel_clip(fmax(bark, edge) * 1.5, 0, .9) / .15) * .15);
    }
}

/* ---- the moon, its light in the lake, and stars ---- */

static void paint_moon(void) {
    enum { MOON_X = 92, MOON_Y = 43, ROUND = 173 };
    static const Ramp MOON = { 5, { 0x5C7898, 0x90A4BC, 0xC0CCD8, 0xE8ECE8, 0xFFFFF4 } }, SHINE = { 3, { 0x28688C, 0x98B8CC, 0xE0ECF4 } };
    static const struct { int x, y, r; } SPOT[] = { { -4, -3, 10 }, { 3, 1, 5 }, { -2, 6, 5 }, { 5, -6, 2 } };
    static const struct { uint8_t y, from, to; } GLINT[] = { { 177, 86, 99 }, { 179, 89, 95 }, { 179, 101, 104 }, { 181, 83, 92 }, { 183, 90, 101 }, { 185, 87, 91 }, { 185, 96, 99 }, { 187, 92, 96 } };
    static const struct { uint8_t x, y; } STAR[] = { { 58, 70 }, { 110, 28 }, { 72, 31 }, { 122, 92 }, { 236, 34 }, { 52, 82 }, { 150, 29 }, { 246, 92 }, { 119, 60 } };
    EACH_PLACE(y, x) {
        const int right = x - MOON_X, down = y - MOON_Y, far = right * right + down * down;
        if (!IS(SKY_NES) || far > ROUND) continue;
        const double lit = easel_clip(-.42 * right / 13.2 - .36 * down / 13.2 + .83 * sqrt(easel_clip(1 - far / 176., 0, 1)), 0, 1);
        double spot = 0;
        for (unsigned i = 0; i < sizeof SPOT / sizeof *SPOT; i++) {
            const double size = sqrt(SPOT[i].r);
            spot = fmax(spot, 1 - easel_smooth(hypot(right - SPOT[i].x, down - SPOT[i].y), size - .9, size + .9));
        }
        art.at[y][x] = ramp_at(&MOON, .40 + .62 * lit - .27 * spot);
    }
    for (unsigned i = 0; i < sizeof GLINT / sizeof *GLINT; i++)
        for (int y = GLINT[i].y, x = GLINT[i].from; x < GLINT[i].to; x++)
            if (water.at[y][x]) art.at[y][x] = ramp_at(&SHINE, .45 + .55 * sin(3.14159265358979 * (x - GLINT[i].from + .5) / (GLINT[i].to - GLINT[i].from)));
    for (unsigned i = 0; i < sizeof STAR / sizeof *STAR; i++)
        if (nes.dot[STAR[i].y][STAR[i].x] == SKY_NES) art.at[STAR[i].y][STAR[i].x] = easel_hue(i % 3 ? 0xD8ECFF : 0x90B4D8);
}

static void paint_scene(int which) {
    const Time *t = &TIME[which];
    const bool night = which == NIGHT;
    memset(&art, 0, sizeof art);
    find_things();
    paint_sky(t, night);
    paint_far(t);
    paint_lake(t, night);
    paint_meadow(t, night);
    paint_grave(t);
    paint_mound(t);
    paint_tree(t);
    if (night) paint_moon();
}

/* ---- the figures ---- */

typedef struct { uint8_t color; Hue shade[5]; double from[4]; } Stuff;
#define HUE(rgb) { ((rgb) >> 16 & 255) / 255., ((rgb) >> 8 & 255) / 255., ((rgb) & 255) / 255. }
static const Stuff STUFF[] = {
    { RED_NES, { HUE(0x30060A), HUE(0x5E0C08), HUE(0x961C04), HUE(0xC83000), HUE(0xE8603C) }, { .08, .27, .48, .86 } },
    { WHITE_NES, { HUE(0x504848), HUE(0x807870), HUE(0xB0A8A0), HUE(0xD8D0C8), HUE(0xF8F8F8) }, { .07, .18, .36, .62 } },
    { HAIR_NES, { HUE(0x5C2C04), HUE(0x985408), HUE(0xCC8010), HUE(0xF4A020), HUE(0xFCD070) }, { .10, .30, .56, .84 } },
    { SKIN_NES, { HUE(0x58242C), HUE(0x985058), HUE(0xD08C88), HUE(0xF4BCB0), HUE(0xFFE8DC) }, { .08, .24, .50, .80 } },
};
static const Hue DARK[4] = { HUE(0x000000), HUE(0x181010), HUE(0x282020), HUE(0x403838) };

/* As if it were something round, with light from the front and above; softened so many times. */
static void round_light(const Mask *m, int softer, Plane *out) {
    static Plane was;
    EACH_PLACE(y, x) {
        out->at[y][x] = 0;
        if (!m->at[y][x]) continue;
        const int left = mask_run(m, y, x, 0, -1, 64) - 1, up = mask_run(m, y, x, -1, 0, 64) - 1;
        const double w = left + mask_run(m, y, x, 0, 1, 64), h = up + mask_run(m, y, x, 1, 0, 64);
        const double across = (2 * (left + .5) / w - 1) * easel_clip(w / 4, .25, .95), down = (2 * (up + .5) / h - 1) * easel_clip(h / 9, .15, .6);
        out->at[y][x] = easel_clip(-.50 * across - .42 * down + .757 * sqrt(easel_clip(1 - across * across - down * down, .05, 1)), 0, 1);
    }
    while (softer--) {
        was = *out;
        EACH_PLACE(y, x) {
            if (!m->at[y][x]) continue;
            static const int NEXT[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
            double sum = 2 * was.at[y][x];
            int n = 2;
            for (int i = 0; i < 4; i++)
                if (mask_at(m, y + NEXT[i][0], x + NEXT[i][1])) sum += was.at[y + NEXT[i][0]][x + NEXT[i][1]], n++;
            out->at[y][x] = sum / n;
        }
    }
}

static int crowd(const Mask *m, int y, int x) {
    int n = 0;
    for (int i = 0; i < 9; i++) n += mask_at(m, y + i / 3 - 1, x + i % 3 - 1);
    return n;
}

static int shade_of(double light, const double *from, int n) {
    int shade = 0;
    while (shade < n && light >= from[shade]) shade++;
    return shade;
}

/* Simon as the rest of him in the game is painted; his hair keeps its dark strands as shade. */
static void paint_simon(const Picture *figure, Canvas *out) {
    enum { FEW = 3 };
#define HAS(color) (figure->dot[y][x] == (color))
    static Mask all, edge, hair, done, m, part;
    static Plane whole, lit, strands;
    static Parts parts;
    static const double FROM[3] = { .12, .4, .72 };
    memset(out, 0, sizeof *out);
    MASK(all, !HAS(GRAVE_NOTHING));
    MASK(edge, all.at[y][x] && !(mask_at(&all, y - 1, x) && mask_at(&all, y + 1, x) && mask_at(&all, y, x - 1) && mask_at(&all, y, x + 1)));
    round_light(&all, 2, &whole);
    int top = VIEW_H, last = 0;
    EACH_PLACE(y, x) {
        m.at[y][x] = HAS(HAIR_NES);
        if (m.at[y][x]) top = y < top ? y : top, last = y;
    }
    MASK(hair, m.at[y][x] || (HAS(BLACK) && crowd(&m, y, x) >= 4 && !edge.at[y][x] && y >= top && y <= last));
    MASK(m, hair.at[y][x] && HAS(BLACK));
    soften(&m, .7, &strands);
    memset(&done, 0, sizeof done);
    for (unsigned s = 0; s < sizeof STUFF / sizeof *STUFF; s++) {
        const Stuff *stuff = &STUFF[s];
        MASK(m, !done.at[y][x] && (stuff->color == HAIR_NES ? hair.at[y][x] : HAS(stuff->color) || (stuff->color == WHITE_NES && HAS(STONE_NES))));
        mask_parts(&m, &parts);
        for (int p = 1; p <= parts.n; p++) {
            MASK(part, parts.number[y][x] == p);
            round_light(&part, 1, &lit);
            EACH_PLACE(y, x) {
                if (!part.at[y][x]) continue;
                double light = (.66 * lit.at[y][x] + .34 * whole.at[y][x] - .36) / .54 - .1;
                if (stuff->color == WHITE_NES) light = HAS(STONE_NES) ? fmin(light * .75, .40) : fmax(light, .40);
                if (stuff->color == HAIR_NES) light += .06 * sin(x * 2.1) - .22 * strands.at[y][x];
                out->at[y][x] = stuff->shade[parts.size[p] <= FEW ? 3 + HAS(WHITE_NES) : shade_of(light, stuff->from, 4)];
                done.at[y][x] = true;
            }
        }
    }
    MASK(m, HAS(BLACK) && !done.at[y][x]);
    MASK(part, m.at[y][x] && !edge.at[y][x] && crowd(&m, y, x) >= 5);
    round_light(&part, 1, &lit);
    EACH_PLACE(y, x)
        if (part.at[y][x]) out->at[y][x] = DARK[shade_of((.6 * lit.at[y][x] + .4 * whole.at[y][x] - .52) / .38 - .05, FROM, 3)];
}

/* His colors on the way to ash, for grave_ash. */
static Hue paler(Hue hue, bool is_black, int stage) {
    const double gray = (hue.r * .299 + hue.g * .587 + hue.b * .114) * 1.12;
    const Hue ash = { gray * 1.03 + .02, gray + .02, gray * .96 + .02 };
    if (!stage) return hue;
    if (stage == ASH_PALE) return (Hue){ hue.r * .45 + ash.r * .55 * 1.05, hue.g * .45 + ash.g * .55 * .97, hue.b * .45 + ash.b * .55 * .95 };
    return is_black ? hue : (Hue){ ash.r + .06, ash.g + .06, ash.b + .06 };
}

static void draw_simon(const Picture *figure, int ash, Picture *out) {
    static Canvas simon;
    static Picture made, shown;
    static bool used;
    if (!used || memcmp(made.dot, figure->dot, sizeof made.dot)) {
        paint_simon(figure, &simon);
        memcpy(made.dot, figure->dot, sizeof made.dot);
        used = true;
    }
    EACH_PLACE(y, x) shown.dot[y][x] = HAS(GRAVE_NOTHING) ? GRAVE_NOTHING : easel_dot(paler(simon.at[y][x], HAS(BLACK), ash));
    grave_ash_of(out, figure, &shown, easel_dot(easel_hue(0xB0A8A0)), easel_dot(easel_hue(0x686460)), ash);
}

static void draw_hand(const Picture *figure, Picture *out) {
    enum { EARTH_TOP = 185 };
    static const Ramp SKIN = { 5, { 0x40283C, 0x80586C, 0xB88C98, 0xE8C0BC, 0xFFE8E0 } };
    static Plane rough;
    static Mask skin;
    static bool used;
    if (!used) plane_noise(&rough, OPEN_EARTH, .7), used = true;
    MASK(skin, HAS(SKIN_NES));
    EACH_PLACE(y, x) {
        if (y < EARTH_TOP || HAS(GRAVE_NOTHING)) continue;
        Hue hue = { 0, 0, 0 };
        if (skin.at[y][x]) {
            const Rim rim = mask_rim(&skin, y, x, .9);
            hue = ramp_at(&SKIN, .72 + .26 * rim.light - .34 * rim.shade);
        } else if (HAS(RED_NES)) hue = easel_hue(0xA01838);
        else if (!HAS(BLACK)) hue = ramp_at(&TIME[NIGHT].mound, HAS(GLOW_LIGHT) ? .62 : HAS(GLOW) ? .22 + .08 * (rough.at[y][x] - .5) : 0);
        out->dot[y][x] = easel_dot(hue);
    }
}

/* ---- all of it ---- */

/* The white letters go from white to a light gray, on black edges. */
static void write_words(const Picture *page, int row, int col, Canvas *out) {
    enum { SIZE = 8, FIRST = 39, APART = 16, HIGH = 7 };
    static const Ramp WHITE = { 4, { 0xA8B0C4, 0xDCE0EC, 0xFFFFFF, 0xFFFFFF } };
    for (int y = row * SIZE; y < (row + 1) * SIZE; y++)
        for (int x = col * SIZE; x < (col + 1) * SIZE; x++) {
            const int line = (y - FIRST + APART) % APART;
            if (page->dot[y][x] == WHITE_NES) out->at[y][x] = ramp_at(&WHITE, 1 - (line < HIGH ? line : HIGH) / (double)HIGH);
            else if (page->dot[y][x] == BLACK) out->at[y][x] = (Hue){ 0, 0, 0 };
        }
}

void meadow_draw(const Screen *s, const Rom *rom, int which, const Picture *figures, int ash, Picture *out) {
    enum { COLORS_OF_DAY = 0x4E, ROWS = VIEW_H / 8, COLS = VIEW_W / 8, WORDS_END = 15 };
    static Screen blank, page;
    static Picture scene, written;
    static Canvas words;
    static const uint8_t *made_from;
    static int made = -1;
    if (made != which || made_from != rom->chr) {
        blank = *s;
        screen_picture(&blank, rom, SCREEN_GRAVE);
        screen_text(&blank, rom, COLORS_OF_DAY);
        screen_draw(&blank, rom, 0, &nes);
        paint_scene(which);
        for (int row = 0; row < ROWS; row++)
            for (int col = 0; col < COLS; col++) easel_tile(&art, COLORS[which], row, col, &scene);
        words = art;
        made = which;
        made_from = rom->chr;
    }
    memcpy(out->dot, scene.dot, sizeof scene.dot);
    page = *s;
    memcpy(page.color, blank.color, sizeof page.color);
    screen_draw(&page, rom, 0, &written);
    for (int row = 0; row < WORDS_END; row++)
        for (int col = 0; col < COLS; col++) {
            if (s->page[0][row * COLS + col] == blank.page[0][row * COLS + col]) continue;
            for (int y = row * 8; y < row * 8 + 8; y++) memcpy(&words.at[y][col * 8], &art.at[y][col * 8], 8 * sizeof(Hue));
            write_words(&written, row, col, &words);
            easel_tile(&words, COLORS[which], row, col, out);
        }
    if (which == NIGHT) draw_hand(figures, out);
    else draw_simon(figures, ash, out);
}
