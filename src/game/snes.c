#include "snes.h"

#include <math.h>
#include <string.h>

#include "platform/colors.h"

enum { MOST_SHADES = 8, MOST_THRESHOLDS = MOST_SHADES - 1 };

/* ---- colors ---- */

/* Oklab: how light, how red or green, how yellow or blue. Steps in it look even. */
typedef struct { double l, a, b; } Lab;

static double to_light(double v) { return v <= .04045 ? v / 12.92 : pow((v + .055) / 1.055, 2.4); }
static double from_light(double v) { return v <= .0031308 ? v * 12.92 : 1.055 * pow(v, 1 / 2.4) - .055; }

static Lab lab_of(uint32_t rgb) {
    const double r = to_light((rgb >> 16) / 255.), g = to_light((rgb >> 8 & 255) / 255.), b = to_light((rgb & 255) / 255.);
    const double x = cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b);
    const double y = cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b);
    const double z = cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
    return (Lab){ .2104542553 * x + .7936177850 * y - .0040720468 * z, 1.9779984951 * x - 2.4285922050 * y + .4505937099 * z, .0259040371 * x + .7827717662 * y - .8086757660 * z };
}

/* What doesn't fit loses color, not light. */
static Dot dot_of(Lab c) {
    double v[3] = { 0 };
    for (int i = 0; i <= 20; i++) {
        const double k = 1 - i * .05, a = c.a * k, b = c.b * k;
        const double x = pow(.9999999984505196 * c.l + .39633779217376774 * a + .2158037580607588 * b, 3);
        const double y = pow(1.0000000088817607 * c.l - .10556134232365633 * a - .0638541747717059 * b, 3);
        const double z = pow(1.0000000546724108 * c.l - .08948418209496574 * a - 1.2914855378640917 * b, 3);
        v[0] = 4.076741661347994 * x - 3.3077115904081933 * y + .23096992872942793 * z;
        v[1] = -1.2684380040921763 * x + 2.6097574006633715 * y - .3413193963102196 * z;
        v[2] = -.004196086541837079 * x - .7034186144594495 * y + 1.7076147009309446 * z;
        if (fmin(fmin(v[0], v[1]), v[2]) >= -.002 && fmax(fmax(v[0], v[1]), v[2]) <= 1.002) break;
    }
    Dot out = SNES_COLOR;
    for (int i = 0; i < 3; i++) out |= (Dot)((int)nearbyint(from_light(fmin(fmax(v[i], 0), 1)) * 31) << (10 - 5 * i));
    return out;
}

static double strength(Lab c) { return hypot(c.a, c.b); }
static Lab mix(Lab a, Lab b, double t) { return (Lab){ a.l * (1 - t) + b.l * t, a.a * (1 - t) + b.a * t, a.b * (1 - t) + b.b * t }; }
/* Shadows turn a very little to blue violet. */
static Lab at_night(Lab c, double much) { return (Lab){ c.l, c.a + .004 * much, c.b - .014 * much }; }

static Lab dimmed(Lab c, double k) {
    const double rest = pow(k, .55);
    return at_night((Lab){ c.l * k, c.a * rest, c.b * rest }, (1 - k) * fmin(1, .35 + 4 * strength(c)));
}

/* Lighter without washing out: warm colors turn to yellow, never to pink. */
static Lab raised(Lab c, double much) {
    const double strong = strength(c), hue = atan2(c.b, c.a), off = (hue - .75) / .6;
    const double turned = hue + (strong > .03 ? .22 * exp(-(off * off)) : 0);
    return (Lab){ fmin(.99, c.l + much), strong * cos(turned), strong * sin(turned) };
}

void snes_ramp(uint8_t color, Dot out[SNES_RAMP]) {
    static const double LEFT[SNES_RAMP - 1] = { .46, .64, .83, 1 };
    const Lab c = lab_of(nes_color[color & 63]);
    for (int i = 0; i < SNES_RAMP - 1; i++) {
        const double rest = pow(LEFT[i], .55);
        out[i] = dot_of((Lab){ c.l * LEFT[i], c.a * rest, c.b * rest });
    }
    out[SNES_RAMP - 1] = dot_of((Lab){ fmin(.99, c.l + .11), c.a * .9, c.b * .95 + (c.a > .05 ? .012 : 0) });
}

typedef struct { int n; Dot shade[MOST_SHADES]; } Ramp; /* from dark to light */

static Ramp main_ramp(Lab c) { return (Ramp){ 5, { dot_of(dimmed(c, .46)), dot_of(dimmed(c, .65)), dot_of(dimmed(c, .84)), dot_of(c), dot_of(raised(c, .10)) } }; }

/* Shades of the light color itself, with a breath of the main color in the shadows. Over red and brown they
 * stay without it, or they would be pink and beige. */
static Lab light_shade(Lab light, Lab body, double k, double breath) {
    const double hue = atan2(body.b, body.a);
    const Lab c = { light.l * k, light.a, light.b };
    if (body.l > 0 && strength(body) > .06 && hue > .1 && hue < 1.6) return at_night(c, (1 - k) * .6);
    return at_night(mix(c, (Lab){ light.l * k, body.a, body.b }, breath), (1 - k) * .5);
}
static Ramp light_ramp(Lab light, Lab body) { return (Ramp){ 4, { dot_of(light_shade(light, body, .70, .5)), dot_of(light_shade(light, body, .83, .35)), dot_of(light_shade(light, body, .93, .2)), dot_of(light) } }; }

/* Black where it is deep, and a dark tint of the body where light falls on it. */
static Ramp black_ramp(Lab c, Lab tint) {
    const Lab black = { 0 };
    return (Ramp){ 3, { dot_of(c.l > .05 ? c : black), dot_of(mix(black, dimmed(tint, .40), .62)), dot_of(dimmed(tint, .42)) } };
}

/* ---- light ---- */

/* The light on each dot, and room to work. */
static double T[SIZE], calm[SIZE];
static uint8_t step[SIZE];

static double calmed(const double *from, const bool *in, int i) {
    double sum = 0;
    int n = 2;
    for (int j = 0; j < SIDES; j++)
        if (in[i + NEXT[j]]) sum += from[i + NEXT[j]], n++;
    return (2 * from[i] + sum) / n;
}

static void sort(double *v, int n) {
    for (int gap = n / 2; gap; gap /= 2)
        for (int i = gap; i < n; i++) {
            const double x = v[i];
            int j = i;
            for (; j >= gap && v[j - gap] > x; j -= gap) v[j] = v[j - gap];
            v[j] = x;
        }
}

/* The value that such a share of the sorted ones is below. */
static double share_of(const double *sorted, int n, double share) {
    const double at = share * (n - 1);
    const int i = (int)at;
    if (i >= n - 1) return sorted[n - 1];
    const double t = at - i, wide = sorted[i + 1] - sorted[i];
    return t >= .5 ? sorted[i + 1] - wide * (1 - t) : sorted[i] + wide * t;
}

/* Splits a part into shades by its light, for the most by share, so that each shade gets its use. */
static void split(const Figure *f, const bool *in, const double *lit, const double *share, int shades) {
    static double sorted[SIZE];
    double from[MOST_THRESHOLDS], sum = 0;
    int n = 0;
    EACH_DOT(f, i) if (in[i]) sorted[n++] = lit[i];
    sort(sorted, n);
    for (int s = 0; s < shades - 1; s++) {
        sum += share[s];
        const double own = n > 12 ? share_of(sorted, n, sum) : .35 + (s + 1) * ((.9 - .35) / shades);
        from[s] = .7 * own + .3 * (.42 + (s + 1) * ((.92 - .42) / shades));
    }
    EACH_DOT(f, i) if (in[i]) {
        int s = 0;
        while (s < shades - 1 && from[s] <= lit[i]) s++;
        step[i] = (uint8_t)s;
    }
}

/* No dot stays alone in its shade: it takes the middle of those beside it. */
static void tidy(const Figure *f, const bool *in, int shades) {
    static uint8_t before[SIZE];
    for (int t = 0; t < 3 * shades; t++) {
        const int s = t % shades;
        memcpy(before, step, sizeof step);
        EACH_DOT(f, i) if (in[i] && before[i] == s) {
            int n = 0, same = 0, sum = 0;
            for (int j = 0; j < SIDES; j++) {
                const int at = i + NEXT[j];
                if (in[at]) n++, sum += before[at], same += before[at] == s;
            }
            if (!same && n > 1) step[i] = (uint8_t)nearbyint((double)sum / n);
        }
    }
}

/* ---- shading ---- */

typedef enum { ROLE_NONE, ROLE_MAIN, ROLE_LIGHT, ROLE_BLACK, ROLE_FLAT } Role;
/* One of a figure's colors. A ramp of no shades is made from the color. */
typedef struct { Role role; Lab color; Ramp ramp; } Material;
enum { MATERIALS = 16 };

static const double SHARES_5[] = { .09, .17, .27, .31, .16 }, SHARES_4[] = { .12, .20, .28, .40 }, SHARES_3[] = { 1 / 3., 1 / 3., 1 / 3. };

static void put_ramp(const Figure *f, const bool *in, const Ramp *ramp, Dot *out) {
    EACH_DOT(f, i) if (in[i]) out[i] = ramp->shade[step[i] < ramp->n ? step[i] : ramp->n - 1];
}

static void find_light(const Figure *f, const Material *m, const bool *all, const bool *body, const bool *black) {
    static double whole[SIZE], inner[SIZE], own[SIZE], part[SIZE];
    static bool in[SIZE];
    bool any = false;
    EACH_DOT(f, i) any |= body[i];
    light_shape(f, all, whole);
    light_shape(f, any ? body : all, inner);
    for (int c = 1; c < MATERIALS; c++) {
        bool here = false;
        memset(in, 0, sizeof in);
        EACH_DOT(f, i) here |= in[i] = f->dot[i] == c;
        if (!here || !m[c].role) continue;
        light_shape(f, in, part);
        EACH_DOT(f, i) if (in[i]) own[i] = part[i];
    }

    EACH_DOT(f, i) if (all[i]) {
        T[i] = .40 * whole[i] + .35 * (body[i] ? inner[i] : whole[i]) + .25 * own[i];
        T[i] = T[i] + .10 * (!all[i - 1] || !all[i - WIDE]) - .11 * (!all[i + 1] || !all[i + WIDE]) - .07 * (black[i + 1] || black[i + WIDE]) + .05 * (black[i - 1] || black[i - WIDE]);
    }
}

static void shade_black(const Figure *f, const bool *in, const bool *all, const bool *body, const Ramp *ramp, Dot *out) {
    enum { LARGE = 90, ENOUGH = 20 };
    static bool seen[SIZE];
    static int list[SIZE];
    static double sorted[SIZE];
    EACH_DOT(f, i) if (in[i]) {
        const int n = count_beside(body, i, AROUND);
        const bool inside = count_beside(all, i, AROUND) == AROUND;
        step[i] = inside && n >= 5 && T[i] > .66 ? 2 : inside && n >= 3 && T[i] > .50 ? 1 : 0;
    }
    /* A large black part gets a faint sheen. */
    memset(seen, 0, sizeof seen);
    EACH_DOT(f, i) if (in[i] && !seen[i]) {
        const int n = gather(in, seen, i, list);
        if (n <= LARGE) continue;
        int deep = 0;
        for (int j = 0; j < n; j++)
            if (count_beside(all, list[j], AROUND) == AROUND && !count_beside(body, list[j], AROUND)) sorted[deep++] = calmed(T, in, list[j]);
        if (deep <= ENOUGH) continue;
        sort(sorted, deep);
        const double from = share_of(sorted, deep, .80);
        for (int j = 0; j < n; j++)
            if (count_beside(all, list[j], AROUND) == AROUND && !count_beside(body, list[j], AROUND) && calmed(T, in, list[j]) > from) step[list[j]] = 1;
    }
    tidy(f, in, 3);
    put_ramp(f, in, ramp, out);
}

/* Specks get one shade. */
static void calm_specks(const Figure *f, const bool *in, int fixed) {
    static bool seen[SIZE];
    static int list[SIZE];
    memset(seen, 0, sizeof seen);
    EACH_DOT(f, i) if (in[i] && !seen[i]) {
        const int n = gather(in, seen, i, list);
        if (n > 3) continue;
        int low = MOST_SHADES, high = 0, sum = 0;
        for (int j = 0; j < n; j++) {
            const int s = step[list[j]];
            sum += s, low = s < low ? s : low, high = s > high ? s : high;
        }
        const int middle = n == 3 ? sum - low - high : sum / n;
        for (int j = 0; j < n; j++) step[list[j]] = (uint8_t)(fixed >= 0 ? fixed : middle);
    }
}

/* The dots of f are numbers of materials here. */
static void shade(const Figure *f, const Material m[MATERIALS], Dot *out) {
    static bool all[SIZE], black[SIZE], body[SIZE], lights[SIZE], in[SIZE];
    static double lit[SIZE];
    bool here[MATERIALS] = { false };
    memset(all, 0, sizeof all);
    memset(black, 0, sizeof black);
    memset(body, 0, sizeof body);
    memset(lights, 0, sizeof lights);
    EACH_DOT(f, i) if (f->dot[i]) {
        const Role role = m[f->dot[i]].role;
        here[f->dot[i]] = all[i] = true;
        black[i] = role == ROLE_BLACK, body[i] = !black[i], lights[i] = role == ROLE_LIGHT;
    }
    find_light(f, m, all, body, black);
    int tint = 0, last = 0;
    for (int c = 1; c < MATERIALS; c++) {
        if (!here[c]) continue;
        last = c;
        if (!tint && m[c].role == ROLE_MAIN) tint = c;
    }
    if (!tint) tint = last;
    for (int c = 1; c < MATERIALS; c++) {
        if (!here[c]) continue;
        memset(in, 0, sizeof in);
        EACH_DOT(f, i) in[i] = f->dot[i] == c;
        memset(step, 0, sizeof step);
        Ramp ramp = m[c].ramp;
        const Role role = m[c].role;
        if (role == ROLE_FLAT) {
            put_ramp(f, in, &ramp, out);
            continue;
        }
        if (role == ROLE_BLACK) {
            if (!ramp.n) ramp = black_ramp(m[c].color, m[tint].color);
            shade_black(f, in, all, body, &ramp, out);
            continue;
        }
        if (!ramp.n && role == ROLE_MAIN) ramp = main_ramp(m[c].color);
        if (!ramp.n) {
            int darkest = 0;
            for (int o = 1; o < MATERIALS; o++)
                if (o != c && here[o] && (m[o].role == ROLE_MAIN || m[o].role == ROLE_LIGHT) && (!darkest || m[o].color.l < m[darkest].color.l)) darkest = o;
            ramp = light_ramp(m[c].color, darkest && m[darkest].color.l < m[c].color.l ? m[darkest].color : dimmed(m[c].color, .6));
        }
        EACH_DOT(f, i) if (in[i]) lit[i] = T[i] + (role == ROLE_MAIN && (lights[i - 1] || lights[i - WIDE]) ? .05 : 0);
        EACH_DOT(f, i) if (in[i]) calm[i] = calmed(lit, in, i);
        split(f, in, calm, ramp.n == 5 ? SHARES_5 : ramp.n == 4 ? SHARES_4 : SHARES_3, ramp.n);
        calm_specks(f, in, role == ROLE_LIGHT ? ramp.n - 2 : -1);
        tidy(f, in, ramp.n);
        put_ramp(f, in, &ramp, out);
    }
}

/* ---- by hand ---- */

#define BLOOD { 4, { 0xA401, 0xC001, 0xDC02, 0xF0A5 } }
#define STEEL { 4, { 0xBA12, 0xD6D8, 0xEB7C, 0xFFFF } }
enum { SNES_BLACK = SNES_COLOR };
static const uint32_t SOOT = 0x606068, IRON = 0x6E6E78, WHITE_RGB = 0xFFFFFF, RED_RGB = 0xB41414;

/* Silver, lit from the right, with red eyes and soft folds in the black of his cloak. */
static void paint_dracula(const Figure *f, const uint8_t *made, Dot *out) {
    enum { SILVER = 1, BRIGHT, CLOAK, EYES, BLACK_COLOR = 15 };
    enum { DEEP = 0x8421, SOFT = 0x8C63, FOLD = 0xA108, EYE_GLOW = 0xA001 };
    Material m[MATERIALS] = {
        [SILVER] = { ROLE_MAIN, lab_of(SOOT), { 5, { 0x9084, 0x9CE7, 0xAD6B, 0xBDEF, 0xD294 } } },
        [BRIGHT] = { ROLE_LIGHT, lab_of(WHITE_RGB), { 4, { 0xC210, 0xDAD6, 0xEF7B, 0xFFFF } } },
        [CLOAK] = { ROLE_FLAT, { 0 }, { 1, { SNES_BLACK } } },
        [EYES] = { ROLE_FLAT, { 0 }, { 1, { 0xF885 } } },
    };
    static Figure turned;
    static Dot dots[SIZE];
    static bool fold[SIZE], cloak[SIZE], one[SIZE], eye[SIZE];
    turned = (Figure){ .w = f->w, .h = f->h };
    memset(fold, 0, sizeof fold);
    memset(cloak, 0, sizeof cloak);
    memset(one, 0, sizeof one);
    memset(eye, 0, sizeof eye);
#define MIRRORED(i) ((i) / WIDE * WIDE + f->w + 1 - (i) % WIDE)
    EACH_DOT(f, i) if (f->dot[i]) {
        fold[i] = made[i] == MADE_GREY && f->dot[i] == BLACK_COLOR;
        const int c = (made[i] == MADE_GREY && !fold[i]) || made[i] == MADE_LIGHT ? SILVER : made[i] == MADE_WHITE ? BRIGHT : made[i] == MADE_RED ? EYES : CLOAK;
        eye[i] = c == EYES;
        turned.dot[MIRRORED(i)] = (uint8_t)c;
    }
    shade(&turned, m, dots);
    EACH_DOT(f, i) if (f->dot[i]) out[i] = dots[MIRRORED(i)];
    /* The figure's edge has nothing beside it that counts as open. */
    EACH_DOT(f, i) {
        cloak[i] = f->dot[i] && turned.dot[MIRRORED(i)] == CLOAK;
        for (int j = 0; j < AROUND; j++) {
            const int x = (i + NEXT[j]) % WIDE, y = (i + NEXT[j]) / WIDE;
            if (x >= 1 && x <= f->w && y >= 1 && y <= f->h && !f->dot[i + NEXT[j]]) cloak[i] = false;
        }
    }
    EACH_DOT(f, i) one[i] = cloak[i] && (fold[i + 1] || fold[i - 1]);
    EACH_DOT(f, i) {
        if (cloak[i] && !one[i] && ((one[i + 1] && fold[i + 2]) || (one[i - 1] && fold[i - 2]))) out[i] = DEEP;
        if (one[i]) out[i] = SOFT;
        if (cloak[i] && fold[i]) out[i] = FOLD;
        if (f->dot[i] && turned.dot[MIRRORED(i)] == CLOAK && (eye[i + 1] || eye[i - 1] || eye[i - WIDE])) out[i] = EYE_GLOW;
    }
#undef MIRRORED
}

DeathPart death_part(const Figure *f, int at) {
    enum { LIGHT = 14 };
    const int x = at % WIDE - 1, y = at / WIDE - 1;
    /* His two figures hold it in different places: in one the blade is over his head. */
    if (f->dot[WIDE + 1 + 22] == LIGHT)
        return (DeathPart){
            .blade = (y < 5 && x >= 17 && !(x < 23 && y > 0)) || (y < 6 && x < 10),
            .pole = y > 13 && y < 22 && x < 13 && x + y < 33 && !(x > 9 && y > 17),
            .skull = y > 5 && y < 13 && x > 11 && x < 18,
            .eye = y == 8 && x == 14,
        };
    return (DeathPart){
        .blade = y > 16 && y < 32 && x >= 24,
        .pole = y > 14 && y < 18 && x < 3,
        .skull = y > 5 && y < 13 && x > 5 && x < 12,
        .eye = y == 8 && x == 8,
    };
}

/* A black cloak with a hint of blue, grey folds, a skull of bone, and a bloody blade. */
static void paint_death(const Figure *f, Dot *out) {
    enum { CLOAK = 1, FOLDS, BLACK_PART, SKULL, BLADE, STAINED, EYE, BODY_COLOR = 13, LIGHT_COLOR };
    Material m[MATERIALS] = {
        [CLOAK] = { ROLE_MAIN, lab_of(0x141E32), { 5, { 0x8001, 0x8443, 0x8C86, 0x94C9, 0x9D2C } } },
        [FOLDS] = { ROLE_LIGHT, lab_of(0x6E7382), { 3, { 0x9CE7, 0xAD6B, 0xC210 } } },
        [BLACK_PART] = { ROLE_BLACK, { 0 }, { 3, { SNES_BLACK, 0x8001, 0x8443 } } },
        [SKULL] = { ROLE_LIGHT, lab_of(0xE6E6E1), { 4, { 0xC210, 0xD6D8, 0xEB7C, 0xFFFF } } },
        [BLADE] = { ROLE_LIGHT, lab_of(WHITE_RGB), { 4, { 0xC210, 0xD6D8, 0xEB7C, 0xFFFF } } },
        [STAINED] = { ROLE_MAIN, lab_of(RED_RGB), { 3, { 0xC001, 0xDC02, 0xF885 } } },
        [EYE] = { ROLE_FLAT, { 0 }, { 1, { 0xF885 } } },
    };
    static Figure g;
    g = (Figure){ .w = f->w, .h = f->h };
    EACH_DOT(f, i) {
        const DeathPart p = death_part(f, i);
        const bool light = f->dot[i] == LIGHT_COLOR, dark = f->dot[i] == BODY_COLOR;
        g.dot[i] = (uint8_t)(p.eye ? EYE : light ? (p.pole ? FOLDS : p.blade ? BLADE : p.skull ? SKULL : FOLDS) : dark ? (p.blade || p.pole ? STAINED : CLOAK) : f->dot[i] ? BLACK_PART : 0);
    }
    shade(&g, m, out);
}

static void paint_scythe(const Figure *f, const uint8_t *made, Dot *out) {
    enum { BLADE = 1, STAINED, EDGE, HANDLE };
    static const uint8_t OF[] = { [MADE_DARK] = EDGE, [MADE_RED] = STAINED, [MADE_GREY] = HANDLE, [MADE_LIGHT] = BLADE, [MADE_WHITE] = BLADE };
    Material m[MATERIALS] = {
        [BLADE] = { ROLE_LIGHT, lab_of(WHITE_RGB), STEEL },
        [STAINED] = { ROLE_MAIN, lab_of(RED_RGB), BLOOD },
        [EDGE] = { ROLE_BLACK, { 0 }, { 1, { SNES_BLACK } } },
        [HANDLE] = { ROLE_MAIN, lab_of(IRON), { 3, { 0x98C6, 0xA529, 0xB9CE } } },
    };
    static Figure g;
    g = (Figure){ .w = f->w, .h = f->h };
    EACH_DOT(f, i) g.dot[i] = f->dot[i] ? OF[made[i]] : 0;
    shade(&g, m, out);
}

static void paint_sickle(const Figure *f, Dot *out) {
    Material m[MATERIALS] = {
        [1] = { ROLE_BLACK, { 0 }, { 1, { SNES_BLACK } } },
        [2] = { ROLE_MAIN, lab_of(RED_RGB), BLOOD },
        [3] = { ROLE_LIGHT, lab_of(WHITE_RGB), STEEL },
    };
    shade(f, m, out);
}

/* It gives its own light: hot in the middle, red at the edge. */
static void paint_fire(const Figure *f, const bool here[16], const uint8_t colors[16], Dot *out) {
    enum { SHADES = 8, FIRST = 5, LAST = 7, TIMES = 80 };
    static const Ramp FLAME = { SHADES, { 0xB422, 0xCC41, 0xE4A3, 0xF563, 0xFE45, 0xFF0B, 0xFFB6, 0xFFFF } };
    static double heat[2][SIZE];
    static bool all[SIZE];
    double rank[16] = { 0 }, most = 0;
    int kinds = 0;
    for (int c = FIRST; c <= LAST; c++) kinds += here[c];
    for (int c = FIRST; c <= LAST; c++)
        for (int o = FIRST; here[c] && o <= LAST; o++) {
            const double mine = lab_of(nes_color[colors[c] & 63]).l, its = lab_of(nes_color[colors[o] & 63]).l;
            if (here[o] && (its < mine || (its == mine && o < c))) rank[c] += 1. / (kinds > 1 ? kinds - 1 : 1);
        }
    memset(heat, 0, sizeof heat);
    memset(all, 0, sizeof all);
    memset(step, 0, sizeof step);
    EACH_DOT(f, i) all[i] = f->dot[i] != 0;
    for (int t = 0; t < TIMES; t++) {
        const double *from = heat[t & 1];
        double *to = heat[~t & 1];
        EACH_DOT(f, i) if (all[i]) to[i] = (from[i - WIDE] + from[i + WIDE] + from[i - 1] + from[i + 1]) / 4 + .25;
    }
    EACH_DOT(f, i) most = fmax(most, sqrt(heat[0][i]));
    EACH_DOT(f, i) if (all[i]) {
        const int s = (int)((.70 * rank[f->dot[i]] + .30 * (sqrt(heat[0][i]) / most)) * 8.2);
        step[i] = (uint8_t)(s < SHADES ? s : SHADES - 1);
    }
    tidy(f, all, SHADES);
    put_ramp(f, all, &FLAME, out);
}

/* ---- all others ---- */

static const double BLACK_BELOW = .12, WHITE_ABOVE = .93;

/* The lightest of a palette's colors shines, black stays, and the rest is the body. */
static void paint_plain(const Figure *f, const bool here[16], const uint8_t colors[16], Dot *out) {
    Material m[MATERIALS] = { { 0 } };
    for (int c = 1; c < MATERIALS; c++)
        if (here[c]) m[c].color = lab_of(nes_color[colors[c] & 63]);
    for (int palette = 0; palette < MATERIALS; palette += 4) {
        double lightest = 0;
        int lit = 0;
        for (int c = palette; c < palette + 4; c++)
            if (here[c] && m[c].color.l > BLACK_BELOW) lightest = fmax(lightest, m[c].color.l), lit++;
        for (int c = palette; c < palette + 4; c++) {
            if (!here[c]) continue;
            const double l = m[c].color.l;
            m[c].role = l <= BLACK_BELOW ? ROLE_BLACK : (lit > 1 && l == lightest) || l > WHITE_ABOVE ? ROLE_LIGHT : ROLE_MAIN;
        }
    }
    shade(f, m, out);
}

/* The original weaves the wraps as brown dots into the white cloth. Each stays where it is, and both follow one
 * light over the whole limb. */
static void paint_mummy(const Figure *f, const bool here[16], const uint8_t colors[16], Dot *out) {
    static const double SHARES[] = { .14, .22, .30, .34 };
    static bool all[SIZE], body[SIZE];
    static double whole[SIZE], limb[SIZE], once[SIZE];
    int wrap = 0, cloth = 0, lit = 0;
    paint_plain(f, here, colors, out);
    for (int c = 1; c < 16; c++) {
        const double l = here[c] ? lab_of(nes_color[colors[c] & 63]).l : 0;
        if (l <= BLACK_BELOW) continue;
        lit++;
        if (!cloth || l > lab_of(nes_color[colors[cloth] & 63]).l) wrap = cloth, cloth = c;
        else wrap = c;
    }
    if (lit != 2 || lab_of(nes_color[colors[cloth] & 63]).l <= WHITE_ABOVE) return;
    memset(all, 0, sizeof all);
    memset(body, 0, sizeof body);
    EACH_DOT(f, i) all[i] = f->dot[i] != 0, body[i] = f->dot[i] == wrap || f->dot[i] == cloth;
    light_shape(f, all, whole);
    light_shape(f, body, limb);
    EACH_DOT(f, i) if (body[i]) T[i] = .35 * whole[i] + .65 * limb[i] + .10 * (!all[i - 1] || !all[i - WIDE]) - .12 * (!body[i + 1] || !body[i + WIDE]) + .04 * !body[i - WIDE];
    EACH_DOT(f, i) if (body[i]) once[i] = calmed(T, body, i);
    EACH_DOT(f, i) if (body[i]) calm[i] = calmed(once, body, i);
    memset(step, 0, sizeof step);
    split(f, body, calm, SHARES, 4);
    tidy(f, body, 4);
    const Lab brown = lab_of(nes_color[colors[wrap] & 63]);
    const Dot WRAP[] = { dot_of(dimmed(brown, .52)), dot_of(dimmed(brown, .68)), dot_of(dimmed(brown, .86)), dot_of(brown) };
    static const Dot CLOTH[] = { 0xC632, 0xDAD7, 0xEF7C, 0xFFFF };
    EACH_DOT(f, i) if (body[i]) out[i] = f->dot[i] == wrap ? WRAP[step[i]] : CLOTH[step[i]];
}

void snes_paint(const Figure *f, SnesWay way, const uint8_t colors[16], const uint8_t *made, Dot *out) {
    /* The palette that each way is for. With another one, as when it is hit, it is painted like all others. */
    static const uint8_t FIRST[] = { [SNES_DRACULA] = 13, [SNES_DEATH] = 13, [SNES_SCYTHE] = 9, [SNES_SICKLE] = 1, [SNES_FIRE] = 5 };
    bool here[16] = { false };
    EACH_DOT(f, i) here[f->dot[i]] = true;
    here[0] = false;
    for (int c = 1; c < 16; c++)
        if (way != SNES_PLAIN && way != SNES_MUMMY && here[c] && (c < FIRST[way] || c > FIRST[way] + 2)) way = SNES_PLAIN;
    switch (way) {
    case SNES_DRACULA: paint_dracula(f, made, out); break;
    case SNES_DEATH: paint_death(f, out); break;
    case SNES_SCYTHE: paint_scythe(f, made, out); break;
    case SNES_SICKLE: paint_sickle(f, out); break;
    case SNES_FIRE: paint_fire(f, here, colors, out); break;
    case SNES_MUMMY: paint_mummy(f, here, colors, out); break;
    default: paint_plain(f, here, colors, out);
    }
}
