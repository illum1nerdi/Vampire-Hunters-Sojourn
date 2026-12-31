#include "easel.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

double easel_clip(double v, double least, double most) { return v < least ? least : v > most ? most : v; }

double easel_smooth(double v, double a, double b) {
    const double t = easel_clip((v - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}

Hue easel_hue(uint32_t rgb) { return (Hue){ (rgb >> 16 & 255) / 255., (rgb >> 8 & 255) / 255., (rgb & 255) / 255. }; }
Hue easel_mix(Hue a, Hue b, double k) { return (Hue){ a.r * (1 - k) + b.r * k, a.g * (1 - k) + b.g * k, a.b * (1 - k) + b.b * k }; }
Hue easel_dim(Hue a, double k) { return (Hue){ a.r * k, a.g * k, a.b * k }; }

Hue ramp_at(const Ramp *ramp, double light) {
    const double t = easel_clip(light, 0, 1) * (ramp->n - 1);
    const int i = (int)t < ramp->n - 2 ? (int)t : ramp->n - 2;
    return easel_mix(easel_hue(ramp->rgb[i]), easel_hue(ramp->rgb[i + 1]), t - i);
}

/* ---- masks ---- */

bool mask_at(const Mask *m, int y, int x) { return y >= 0 && y < VIEW_H && x >= 0 && x < VIEW_W && m->at[y][x]; }
bool mask_beside(const Mask *m, int y, int x) { return mask_at(m, y - 1, x) || mask_at(m, y + 1, x) || mask_at(m, y, x - 1) || mask_at(m, y, x + 1); }
bool mask_around(const Mask *m, int y, int x) {
    return mask_beside(m, y, x) || mask_at(m, y - 1, x - 1) || mask_at(m, y - 1, x + 1) || mask_at(m, y + 1, x - 1) || mask_at(m, y + 1, x + 1);
}

int mask_run(const Mask *m, int y, int x, int dy, int dx, int most) {
    int n = 0;
    for (; n < most && mask_at(m, y, x); y += dy, x += dx) n++;
    return n;
}

void mask_parts(const Mask *m, Parts *out) {
    static uint16_t list[VIEW_H * VIEW_W];
    memset(out, 0, sizeof *out);
    EACH_PLACE(y, x) {
        if (!m->at[y][x] || out->number[y][x] || out->n == PARTS_MOST) continue;
        const uint16_t number = (uint16_t)++out->n;
        int n = 1;
        list[0] = (uint16_t)(y * VIEW_W + x);
        out->number[y][x] = number;
        for (int i = 0; i < n; i++)
            for (int j = 0; j < 9; j++) {
                const int to_y = list[i] / VIEW_W + j / 3 - 1, to_x = list[i] % VIEW_W + j % 3 - 1;
                if (!mask_at(m, to_y, to_x) || out->number[to_y][to_x]) continue;
                out->number[to_y][to_x] = number;
                list[n++] = (uint16_t)(to_y * VIEW_W + to_x);
            }
        out->size[number] = n;
    }
}

static double near_edge(int dots, double wide) { return exp(-((dots < 1 ? 1 : dots) - 1) / wide); }

Rim mask_rim(const Mask *m, int y, int x, double wide) {
    enum { MOST = 9 };
    if (!m->at[y][x]) return (Rim){ 0, 0 };
    return (Rim){ .6 * near_edge(mask_run(m, y, x, -1, 0, MOST), wide) + .5 * near_edge(mask_run(m, y, x, 0, -1, MOST), wide),
                  .6 * near_edge(mask_run(m, y, x, 1, 0, MOST), wide) + .5 * near_edge(mask_run(m, y, x, 0, 1, MOST), wide) };
}

/* ---- planes ---- */

void plane_of(const Mask *m, Plane *out) { EACH_PLACE(y, x) out->at[y][x] = m->at[y][x]; }

/* Along one line of n values, so many apart. Beyond its ends it goes on with the last one, or around. */
static void blur_line(double *v, int n, int apart, double by, bool around) {
    enum { REACH = 128, LONGEST = 256 };
    double weight[REACH + 1], was[LONGEST], all = 0;
    const int reach = (int)(3 * by + 1);
    for (int i = 0; i <= reach; i++) all += (i ? 2 : 1) * (weight[i] = exp(-.5 * (i / by) * (i / by)));
    for (int i = 0; i < n; i++) was[i] = v[i * apart];
    for (int i = 0; i < n; i++) {
        double sum = 0;
        for (int j = -reach; j <= reach; j++) {
            const int from = around ? (i + j + n) % n : i + j < 0 ? 0 : i + j >= n ? n - 1 : i + j;
            sum += was[from] * weight[abs(j)];
        }
        v[i * apart] = sum / all;
    }
}

static void blur(Plane *p, double across, double down, bool around) {
    for (int y = 0; y < VIEW_H; y++) blur_line(p->at[y], VIEW_W, 1, across, around);
    for (int x = 0; x < VIEW_W; x++) blur_line(&p->at[0][x], VIEW_H, VIEW_W, down, around);
}

void plane_blur(Plane *p, double by) { blur(p, by, by, false); }

static void noise(Plane *out, Dice dice, double across, double down, bool around) {
    double least = 1, most = 0;
    EACH_PLACE(y, x) out->at[y][x] = dice_roll(&dice);
    blur(out, across, down, around);
    EACH_PLACE(y, x) {
        least = fmin(least, out->at[y][x]);
        most = fmax(most, out->at[y][x]);
    }
    EACH_PLACE(y, x) out->at[y][x] = (out->at[y][x] - least) / (most - least);
}
void plane_noise(Plane *out, Dice dice, double by) { noise(out, dice, by, by, false); }
void plane_streaks(Plane *out, Dice dice, double wide, double high) { noise(out, dice, wide, high, true); }

/* ---- dice: the PCG64 generator, by which the mockups were made ---- */

static uint64_t times(uint64_t a, uint64_t b, uint64_t *high) {
    const uint64_t a0 = (uint32_t)a, a1 = a >> 32, b0 = (uint32_t)b, b1 = b >> 32;
    const uint64_t mid = a1 * b0 + (a0 * b0 >> 32), other = a0 * b1 + (uint32_t)mid;
    *high = a1 * b1 + (mid >> 32) + (other >> 32);
    return a * b;
}

static uint64_t next(Dice *d) {
    const uint64_t BY_HIGH = 0x2360ED051FC65DA4u, BY_LOW = 0x4385DF649FCCF645u;
    uint64_t high;
    const uint64_t low = times(d->low, BY_LOW, &high);
    high += d->high * BY_LOW + d->low * BY_HIGH;
    d->low = low + d->add_low;
    d->high = high + d->add_high + (d->low < low);
    const unsigned turn = (unsigned)(d->high >> 58);
    const uint64_t mixed = d->high ^ d->low;
    return mixed >> turn | mixed << (-turn & 63);
}

double dice_roll(Dice *d) { return (double)(next(d) >> 11) / 9007199254740992.; }
double dice_between(Dice *d, double least, double most) { return least + (most - least) * dice_roll(d); }

int dice_of_three(Dice *d) {
    for (;;) {
        uint32_t half = d->kept;
        if (!d->half) {
            const uint64_t both = next(d);
            half = (uint32_t)both;
            d->kept = (uint32_t)(both >> 32);
        }
        d->half = !d->half;
        const uint64_t three = (uint64_t)half * 3;
        if ((uint32_t)three) return (int)(three >> 32); /* so that all are as likely */
    }
}

/* ---- the SNES's colors ---- */

static int fifth(double v) { return (int)rint(easel_clip(v, 0, 1) * 31); }
Dot easel_dot(Hue hue) { return (Dot)(SNES_COLOR | fifth(hue.r) << 10 | fifth(hue.g) << 5 | fifth(hue.b)); }

/* How much two colors differ, in hundredths; green counts most. */
static int apart(Dot a, Dot b) {
    const int r = 20 * ((a >> 10 & 31) - (b >> 10 & 31)), g = 27 * ((a >> 5 & 31) - (b >> 5 & 31)), blue = 16 * ((a & 31) - (b & 31));
    return r * r + g * g + blue * blue;
}

void easel_tile(const Canvas *from, const Palettes palettes, int row, int col, Picture *out) {
    enum { SIZE = 8, DOTS = SIZE * SIZE };
    Dot wanted[DOTS], best[DOTS], now[DOTS];
    long least = -1;
    for (int i = 0; i < DOTS; i++) wanted[i] = easel_dot(from->at[row * SIZE + i / SIZE][col * SIZE + i % SIZE]);
    for (int p = 0; p < PALETTES; p++) {
        long all = 0;
        for (int i = 0; i < DOTS && (least < 0 || all < least); i++) {
            int nearest = apart(wanted[i], now[i] = palettes[p][0]);
            for (int c = 1; c < IN_PALETTE; c++) {
                const int differs = apart(wanted[i], palettes[p][c]);
                if (differs < nearest) nearest = differs, now[i] = palettes[p][c];
            }
            all += nearest;
        }
        if (least >= 0 && all >= least) continue;
        least = all;
        memcpy(best, now, sizeof best);
    }
    for (int i = 0; i < DOTS; i++) out->dot[row * SIZE + i / SIZE][col * SIZE + i % SIZE] = best[i];
}
