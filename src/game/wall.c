#include "wall.h"

#include <math.h>
#include <string.h>

#include "easel.h"
#include "title.h"

/* Color numbers of the NES. */
enum { STONE_DARK = 0x00, VIOLET = 0x03, GOLD_DARK = 0x08, PINE_NES = 0x09, STONE_NES = 0x10, PURPLE_NES = 0x13, GOLD_NES = 0x18, MOSS_NES = 0x1B, WHITE_NES = 0x20, PINK_NES = 0x23, GOLD_LIGHT = 0x28 };

static const Ramp STONE = { 7, { 0x14181C, 0x34383C, 0x5C6060, 0x848888, 0xA8ACAA, 0xD0D4CC, 0xF4F6EC } };
static const Ramp MOSS = { 6, { 0x001C10, 0x003C20, 0x006434, 0x009048, 0x30B468, 0x80D89C } };
static const Ramp TWIST = { 6, { 0x0A2016, 0x263C34, 0x545F5E, 0x868C8C, 0xB4B8BA, 0xF0F4F4 } };
static const Ramp LEAD = { 5, { 0x1C2024, 0x40444A, 0x666A70, 0x90949A, 0xC4C8CC } };
static const Ramp DUSK = { 7, { 0x24046C, 0x3C0090, 0x5800B4, 0x8428D0, 0xB048EC, 0xD868FF, 0xFFA8FF } };
static const Ramp PINE = { 5, { 0x000800, 0x001C00, 0x003400, 0x005008, 0x2C7420 } };
static const Ramp ROCK = { 5, { 0x181428, 0x3C3454, 0x6C6488, 0xA49CBC, 0xDCD4F0 } };
static const Ramp CLOTH = { 6, { 0x202400, 0x3C4800, 0x5C7000, 0x7C8C00, 0xA8B410, 0xD8DC40 } };
static const Ramp GOLD = { 7, { 0x1C1C00, 0x2C3000, 0x5C6400, 0x8C9400, 0xBDC700, 0xDCE440, 0xF4F8A0 } };
static const Ramp WHITE = { 5, { 0x707888, 0xA8B0C4, 0xD8DCE8, 0xFFFFFF, 0xFFFFFF } };
static const Ramp SILVER = { 5, { 0x404448, 0x686C70, 0x90949A, 0xB4B8BC, 0xE0E4E8 } };
static const Ramp PINK = { 5, { 0x5C1C80, 0x9438C0, 0xC858F0, 0xE880FF, 0xFFC8FF } };
static const Ramp PURPLE = { 5, { 0x280878, 0x4C10B8, 0x7420F4, 0x9450FF, 0xC098FF } };
static const Ramp RED = { 6, { 0x3C0808, 0x701008, 0xA01C04, 0xC72E00, 0xE85424, 0xFF9468 } };

/* The palettes, worked out once from the approved paintings. */
static const Palettes ENTRY_COLORS = {
    { 0x8000, 0xCE94, 0x81A7, 0x8186, 0xB9EF, 0xCA73, 0x81E7, 0xEB5A, 0xEB7B, 0xA54A, 0xD6D6, 0xC632, 0xEF9C, 0xDF18, 0xADAD, 0xD6B5 },
    { 0x8000, 0xC95F, 0xFADF, 0xEF9D, 0xF144, 0xF7BE, 0xC0FE, 0xE57D, 0xE0C1, 0xF63F, 0xEDFF, 0xFFFF, 0xD61F, 0xB89D, 0xFBDE, 0xF9E8 },
    { 0x8000, 0xC0B9, 0xBC99, 0xD51C, 0xC8DB, 0xB878, 0xC8DB, 0xC8DB, 0xD51C, 0xC4DA, 0xBC99, 0xCCFB, 0xC4DA, 0xD51C, 0xBC99, 0xD51C },
    { 0x8000, 0xB1AE, 0xFFFF, 0xB5CF, 0xC652, 0xD6B6, 0xA94B, 0xBE11, 0xB18D, 0xC211, 0xB9EF, 0x8166, 0xC231, 0xC232, 0xA529, 0xA54A },
    { 0x8000, 0x8100, 0x8060, 0xE59E, 0xDD5D, 0xD93D, 0x80C0, 0xD698, 0xC1F3, 0xE2FA, 0x8D83, 0xCE56, 0x8121, 0x80A0, 0x8040, 0x8562 },
    { 0x8000, 0x8186, 0xE738, 0xB1AD, 0xD6B5, 0x81E8, 0xC210, 0xEF7A, 0xB9CE, 0x9CE8, 0xCE93, 0x8E8B, 0xDAD6, 0xA94B, 0x8229, 0xDF17 },
    { 0x8000, 0x980F, 0x940F, 0xA413, 0xA012, 0x9C12, 0xB036, 0xA414, 0xB457, 0xAC16, 0x8C46, 0xB878, 0x940E, 0x9C11, 0xA815, 0x8C46 },
    { 0x8000, 0x81A7, 0x8186, 0x8208, 0xB5AD, 0xAD8C, 0x864A, 0x9CE8, 0xC631, 0xBDEF, 0xA52A, 0xA96B, 0xB5CE, 0x81E7, 0x8E8B, 0x8166 },
};
static const Palettes SHOWN_COLORS = {
    { 0x8000, 0xDF05, 0xCD7F, 0xE326, 0xEB68, 0xC53F, 0xC0FE, 0xDA3F, 0xBCBE, 0xB49C, 0xD1DF, 0xFFFF, 0xF7BE, 0xEF9D, 0xFBDE, 0x9D00 },
    { 0x8000, 0xEB7B, 0xCA52, 0x8166, 0xA14A, 0xD6B6, 0xB5CE, 0xB1AD, 0xA98B, 0x81C7, 0xA54A, 0xCE74, 0x8186, 0xBE10, 0xB1CD, 0xDF18 },
    { 0x8000, 0xBA00, 0xC661, 0xCEA1, 0xD2A2, 0xB5E0, 0xBE20, 0xA120, 0x98E0, 0xBA20, 0x94C0, 0xC240, 0xCA81, 0xDF25, 0xA560, 0xA540 },
    { 0x8000, 0xE317, 0xBE10, 0x81A7, 0xDAF6, 0x81E7, 0xAD8C, 0x8146, 0xD294, 0x8249, 0x81E8, 0xA129, 0xB5CE, 0x8A6A, 0x9D08, 0xE759 },
    { 0x8000, 0x9080, 0x94C0, 0x8C60, 0xC220, 0xA100, 0x90A0, 0xB1C0, 0xEF89, 0xAD80, 0xA960, 0xE322, 0xA540, 0xB5E0, 0x94A0, 0xCE80 },
    { 0x8000, 0x8229, 0x81A7, 0x81E8, 0xEB7A, 0xDF17, 0xA96B, 0x8228, 0x8A6A, 0x8145, 0xD6B5, 0xB5AD, 0xE338, 0xBDEF, 0xDAD6, 0x8E8B },
    { 0x8000, 0xAD8C, 0xC210, 0x864A, 0x8166, 0xCA52, 0xEB59, 0xC231, 0x92AC, 0xE738, 0xDAF6, 0x8208, 0xEF9B, 0xDF17, 0xB9EF, 0x81C7 },
    { 0x8000, 0xB5CE, 0xC231, 0xAD6B, 0xDAF6, 0x8649, 0xD6B5, 0x8166, 0xD294, 0x81C7, 0x81A6, 0xCA73, 0x9CE7, 0x8125, 0xE318, 0x8208 },
};

/* Where the dice for each pattern begin. */
static const Dice TONES = { 0xF38B68FDD16B0F8D, 0xA7F7267AEF605897, 0xA7043C160277735A, 0x2ED88B8BC66ABE1F, false, 0 };
static const Dice SPOTS = { 0x76339B92F88FF6F3, 0x4F69F00C3A703764, 0xD1596989777D52AC, 0xA8EDB0F4250CAC59, false, 0 };

/* What is painted, and the original's dots under it. */
static Canvas art;
static Picture nes;

#define MASK(name, test) EACH_PLACE(y, x) name.at[y][x] = (test)
#define IS(color) (nes.dot[y][x] == (color))
#define WITHIN(left, top, right, bottom) (x >= (left) && x <= (right) && y >= (top) && y <= (bottom))

/* How bright each of two or three of the original's colors is, and the same softened with what lies around it. */
typedef struct { uint8_t color; double light; } Tone;
typedef struct { Mask on; Plane own, near; } Relief;

static void raise(const Mask *on, const Tone *tones, int n, double soft, Relief *out) {
    static Plane all;
    EACH_PLACE(y, x) {
        out->on.at[y][x] = false;
        out->own.at[y][x] = 0;
        for (int i = 0; i < n; i++)
            if (on->at[y][x] && IS(tones[i].color)) out->on.at[y][x] = true, out->own.at[y][x] = tones[i].light;
    }
    out->near = out->own;
    plane_of(&out->on, &all);
    plane_blur(&all, soft);
    plane_blur(&out->near, soft);
    EACH_PLACE(y, x) out->near.at[y][x] /= fmax(all.at[y][x], 1e-6);
}

/* light is that much of the dot's own and the rest of what is near. */
typedef struct { double own, rim_light, rim_shade, wide; } Finish;
static double light_of(const Relief *r, Finish f, int y, int x) {
    const Rim rim = mask_rim(&r->on, y, x, f.wide);
    return f.own * r->own.at[y][x] + (1 - f.own) * r->near.at[y][x] + f.rim_light * rim.light - f.rim_shade * rim.shade;
}

/* Each stone is lit along its top and left. Moss lies on it and has a light of its own. No two are quite the same. */
static void paint_stones(const Mask *where, double more) {
    static const Tone TONE[] = { { STONE_DARK, .42 }, { STONE_NES, .72 } };
    static Mask all, moss;
    static Parts parts;
    static Relief stone;
    static Plane spots;
    static double tone[PARTS_MOST + 1];
    MASK(all, where->at[y][x] && (IS(STONE_DARK) || IS(STONE_NES) || IS(MOSS_NES)));
    MASK(moss, all.at[y][x] && IS(MOSS_NES));
    mask_parts(&all, &parts);
    Dice dice = TONES;
    for (int i = 1; i <= parts.n; i++) tone[i] = dice_between(&dice, -.06, .06);
    raise(&all, TONE, 2, .6, &stone);
    plane_noise(&spots, SPOTS, 1);
    EACH_PLACE(y, x) {
        if (!all.at[y][x]) continue;
        const double its = tone[parts.number[y][x]] + more - .05 * (x / 255.);
        if (moss.at[y][x]) {
            const Rim rim = mask_rim(&moss, y, x, .7);
            art.at[y][x] = ramp_at(&MOSS, .60 + .14 * rim.light - .26 * rim.shade + its + .10 * (spots.at[y][x] - .5));
        } else {
            const Rim rim = mask_rim(&all, y, x, .8);
            art.at[y][x] = ramp_at(&STONE, .55 * stone.own.at[y][x] + .45 * stone.near.at[y][x] + .16 * rim.light - .20 * rim.shade + its);
        }
    }
}

/* The frame of twisted silver, with some moss in it. */
static void paint_twist(const Mask *where) {
    static const Tone TONE[] = { { STONE_NES, .78 }, { STONE_DARK, .44 }, { MOSS_NES, .16 } };
    static Relief r;
    raise(where, TONE, 3, .6, &r);
    EACH_PLACE(y, x) {
        if (!r.on.at[y][x]) continue;
        const Rim rim = mask_rim(&r.on, y, x, .7);
        art.at[y][x] = IS(MOSS_NES) ? ramp_at(&MOSS, .44 + .10 * rim.light - .10 * rim.shade) : ramp_at(&TWIST, light_of(&r, (Finish){ .6, .16, .14, .7 }, y, x));
    }
}

/* A letter gets darker from its first line to its seventh. */
static Hue letter(const Ramp *colors, int y, double first, double last) { return ramp_at(colors, first - (first - last) * easel_clip(y % 8 - 1, 0, 6) / 6); }

static void paint_words(const Mask *where) {
    EACH_PLACE(y, x) {
        if (!where->at[y][x]) continue;
        if (IS(WHITE_NES)) art.at[y][x] = letter(&WHITE, y, 1, .55);
        else if (IS(STONE_NES)) art.at[y][x] = letter(&SILVER, y, .95, .45);
        else if (IS(PINK_NES)) art.at[y][x] = letter(&PINK, y, .95, .45);
        else if (IS(PURPLE_NES)) art.at[y][x] = letter(&PURPLE, y, .95, .45);
    }
}

/* ---- where he types ---- */

/* The evening sky has steps where the original has stripes. The hills lose their feet in the dark. */
static void paint_windows(const Mask *where) {
    enum { STEPS = 26, HILLS = 76 };
    static const Tone TONE[] = { { STONE_DARK, .42 }, { STONE_NES, .80 } };
    static Mask sky, pines, land;
    static Plane near_land, near_pines;
    static Relief rock;
    MASK(sky, where->at[y][x] && (IS(VIOLET) || IS(PINK_NES)));
    MASK(pines, where->at[y][x] && IS(PINE_NES));
    MASK(land, where->at[y][x] && y > HILLS && (IS(STONE_DARK) || IS(PINE_NES) || IS(STONE_NES) || IS(WHITE_NES)));
    plane_of(&land, &near_land);
    plane_blur(&near_land, 1.2);
    plane_of(&pines, &near_pines);
    plane_blur(&near_pines, .9);
    MASK(land, where->at[y][x] && y > HILLS);
    raise(&land, TONE, 2, .7, &rock);
    EACH_PLACE(y, x) {
        if (!where->at[y][x]) continue;
        const double foot = easel_clip((y - 92) / 22., 0, 1);
        if (sky.at[y][x]) art.at[y][x] = ramp_at(&DUSK, .04 + .86 * pow(floor(easel_clip((y - 30) / 64., 0, 1) * STEPS) / STEPS, 1.15));
        else if (rock.on.at[y][x]) art.at[y][x] = ramp_at(&ROCK, light_of(&rock, (Finish){ .5, .12, .16, .9 }, y, x) - .25 * foot);
        else if (pines.at[y][x]) {
            const Rim rim = mask_rim(&pines, y, x, .9);
            art.at[y][x] = ramp_at(&PINE, .70 + .22 * rim.light - .22 * rim.shade - .52 * foot);
        } else if (y > HILLS + 2 && near_land.at[y][x] > .22) art.at[y][x] = ramp_at(&PINE, .62 * near_pines.at[y][x] / .8 - .40 * foot + .05);
        /* Some of the evening on the black bars of the gate. */
        else if (IS(BLACK) && y < 62 && (mask_at(&sky, y, x - 1) || mask_at(&sky, y - 1, x))) art.at[y][x] = easel_hue(0x1C1030);
    }
}

static void paint_entry(void) {
    enum { EDGE = 3, LOWER = 128 };
    static const Tone TONE[] = { { STONE_DARK, .40 }, { STONE_NES, .74 } };
    static Mask frames, boxes, cross, windows, signs, twist, m;
    static Parts parts;
    static Relief r;
    memset(&art, 0, sizeof art);
#define BOX(by) (WITHIN(88 + (by), 42 + (by), 178 - (by), 79 - (by)) || WITHIN(88 + (by), 90 + (by), 178 - (by), 127 - (by)))
    MASK(boxes, BOX(EDGE));
    MASK(frames, BOX(0) && !boxes.at[y][x]);
    MASK(m, WITHIN(122, 12, 140, 37) && (IS(STONE_DARK) || IS(STONE_NES)));
    mask_parts(&m, &parts);
    int largest = 0; /* the others are stones */
    for (int i = 1; i <= parts.n; i++)
        if (parts.size[i] > parts.size[largest]) largest = i;
    MASK(cross, largest && parts.number[y][x] == largest);
    MASK(windows, y >= 28 && y < LOWER && ((x >= 32 && x < 80) || (x >= 192 && x < 240)));
    MASK(signs, WITHIN(50, 148, 215, 212));
    MASK(twist, WITHIN(33, 136, 231, 223) && !signs.at[y][x]);

    MASK(m, y < LOWER && !frames.at[y][x] && !boxes.at[y][x] && !windows.at[y][x] && !cross.at[y][x]);
    paint_stones(&m, .02);
    MASK(m, windows.at[y][x] && y < LOWER - 2);
    paint_windows(&m);
    raise(&cross, TONE, 2, .6, &r);
    MASK(m, frames.at[y][x] && IS(STONE_DARK));
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&m, y, x, .5);
        if (m.at[y][x]) art.at[y][x] = ramp_at(&LEAD, .50 + .34 * rim.light - .34 * rim.shade);
        if (r.on.at[y][x]) art.at[y][x] = ramp_at(&STONE, light_of(&r, (Finish){ .5, .24, .18, .7 }, y, x));
    }
    paint_words(&boxes);
    MASK(m, y >= LOWER && !twist.at[y][x] && !signs.at[y][x]);
    paint_stones(&m, 0);
    paint_twist(&twist);
    paint_words(&signs);
}

/* ---- where he is shown his own ---- */

static void paint_shown(void) {
    static const Tone TONE[] = { { GOLD_DARK, .12 }, { GOLD_NES, .40 }, { GOLD_LIGHT, .74 } };
    static Mask wall, words, twist, cloth, gold;
    static Relief r;
    memset(&art, 0, sizeof art);
    MASK(wall, x < 40 || x >= 216 || y < 18 || y >= 224);
    paint_stones(&wall, 0);
    MASK(words, WITHIN(80, 164, 175, 196));
    MASK(twist, WITHIN(60, 150, 196, 210) && !words.at[y][x]);
    paint_twist(&twist);
    MASK(words, words.at[y][x] || (y >= 120 && y < 144 && !wall.at[y][x]));
    paint_words(&words);

#define GOLDEN (!wall.at[y][x] && (IS(GOLD_DARK) || IS(GOLD_NES) || IS(GOLD_LIGHT)))
    /* The banner is cloth that bends toward us, with the light from the left. Its ends lie behind it. */
    MASK(cloth, GOLDEN && y < 70);
    for (int x = 0; x < VIEW_W; x++) {
        int top = -1;
        for (int y = 0; y < VIEW_H; y++) {
            if (!cloth.at[y][x]) continue;
            if (top < 0) top = y;
            const Rim rim = mask_rim(&cloth, y, x, 1);
            const double beside = (x - 108) / 22., fold = .09 * exp(-(beside * beside)) - .06 * (x - 128) / 64;
            art.at[y][x] = ramp_at(&CLOTH, (IS(GOLD_LIGHT) ? .80 : IS(GOLD_NES) ? .56 : .20) - .12 * easel_clip((y - top) / 20., 0, 1) + fold + .12 * rim.light - .10 * rim.shade);
        }
    }
    MASK(gold, GOLDEN && y < 120 && (y >= 70 || WITHIN(120, 58, 136, 69)));
    raise(&gold, TONE, 3, .6, &r);
    EACH_PLACE(y, x)
        if (r.on.at[y][x]) art.at[y][x] = ramp_at(&GOLD, light_of(&r, (Finish){ .55, .20, .16, .7 }, y, x));
}

/* ---- all of it ---- */

typedef struct { const uint8_t *chr; Screen screen; Picture picture; bool used; } Made;

static void draw(Made *made, void (*paint)(void), const Palettes palettes, const Screen *s, const Rom *rom, Picture *out) {
    if (!made->used || made->chr != rom->chr || memcmp(&made->screen, s, sizeof *s)) {
        screen_draw(s, rom, 0, &nes);
        paint();
        for (int row = 0; row < VIEW_H / 8; row++)
            for (int col = 0; col < VIEW_W / 8; col++) easel_tile(&art, palettes, row, col, &made->picture);
        made->chr = rom->chr;
        made->screen = *s;
        made->used = true;
    }
    memcpy(out->dot, made->picture.dot, sizeof made->picture.dot);
}

void wall_draw_entry(const Screen *s, const Rom *rom, Picture *out) {
    static Made made;
    draw(&made, paint_entry, ENTRY_COLORS, s, rom, out);
}

void wall_draw_shown(const Screen *s, const Rom *rom, Picture *out) {
    static Made made;
    draw(&made, paint_shown, SHOWN_COLORS, s, rom, out);
}

void wall_words(Picture *words) {
    EACH_PLACE(y, x) {
        Dot *dot = &words->dot[y][x];
        if (*dot == WHITE_NES) *dot = easel_dot(letter(&WHITE, y, 1, .55));
        else if (*dot == BLACK) *dot = SNES_COLOR;
    }
}

void wall_draw_heart(const Picture *heart, Picture *out) {
    static Mask all;
    EACH_PLACE(y, x) all.at[y][x] = heart->dot[y][x] != TITLE_NOTHING && heart->dot[y][x] != BLACK;
    EACH_PLACE(y, x) {
        const Rim rim = mask_rim(&all, y, x, .9);
        if (all.at[y][x]) out->dot[y][x] = easel_dot(heart->dot[y][x] == WHITE_NES ? easel_hue(0xFFD8C8) : ramp_at(&RED, .62 + .26 * rim.light - .34 * rim.shade));
        else if (heart->dot[y][x] == BLACK) out->dot[y][x] = SNES_COLOR;
    }
}
