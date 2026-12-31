#include "palettes.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TILE = 8, DOTS = TILE * TILE, ALL_COLORS = 1 << 15, SORTS = 40, FRAMES_MOST = 4 };

/* The eye sees green best and blue least. */
static const float EYE[3] = { 1, 1.35f, .8f };

typedef float Point[3];
typedef struct { uint16_t color; uint16_t count; } Use; /* a color, by its place in the list, and how many of the tile's dots have it */
typedef struct { int first, count, dots; } Tile;

/* Points in three lines, so that the machine can take several at once. */
typedef struct { float x[ALL_COLORS], y[ALL_COLORS], z[ALL_COLORS]; } Points;

struct PaletteFit {
    int colors, tiles, frames, cols, step;
    Dot *frame[FRAMES_MOST];
    uint16_t raw[ALL_COLORS], place[ALL_COLORS];
    Points at;
    float many[ALL_COLORS], weight[ALL_COLORS];
    uint8_t sort[ALL_COLORS];
    float off[PALETTES][ALL_COLORS];
    Point c[PALETTES][PALETTE_COLORS];
    bool has[PALETTES];
    /* Those that weigh something, while colors are looked for. */
    Points now;
    float heavy[ALL_COLORS], far[ALL_COLORS];
    int32_t best[ALL_COLORS];
    int count;
    Tile *tile;
    Use *use;
    float (*mix)[SORTS]; /* how much of each sort of color a tile has */
    uint8_t *group;
};
typedef struct PaletteFit Work;

/* Finds the nearest of k colors for each point, and how far it is. */
static void nearest(const Points *restrict p, int n, const Point *c, int k, float *restrict far, int32_t *restrict best) {
    for (int i = 0; i < n; i++) far[i] = FLT_MAX, best[i] = 0;
    for (int j = 0; j < k; j++) {
        const float cx = c[j][0], cy = c[j][1], cz = c[j][2];
        for (int i = 0; i < n; i++) {
            const float x = p->x[i] - cx, y = p->y[i] - cy, z = p->z[i] - cz, d = x * x + y * y + z * z;
            const int32_t closer = -(d < far[i]);
            best[i] = (j & closer) | (best[i] & ~closer);
            far[i] = d < far[i] ? d : far[i];
        }
    }
}

/* The point that costs most as things are. */
static int worst(const Work *w) {
    int at = 0;
    float most = -1;
    for (int i = 0; i < w->count; i++) {
        const float cost = w->far[i] * w->heavy[i];
        if (cost > most) most = cost, at = i;
    }
    return at;
}

static void take(const Work *w, int i, Point c) { c[0] = w->now.x[i], c[1] = w->now.y[i], c[2] = w->now.z[i]; }

/* Finds k colors that stand for all by their weights. They start from what c has, or each from the worst point so far. */
static void gather(Work *w, Point *c, int k, int rounds, bool goes_on) {
    static float weight[ALL_COLORS];
    int n = 0;
    for (int i = 0; i < w->colors; i++) {
        if (w->weight[i] <= 0) continue;
        w->now.x[n] = w->at.x[i], w->now.y[n] = w->at.y[i], w->now.z[n] = w->at.z[i];
        weight[n] = w->weight[i], w->heavy[n] = sqrtf(w->weight[i]), n++;
    }
    w->count = n;
    if (!goes_on) {
        for (int i = 0; i < n; i++) w->far[i] = 1;
        for (int j = 0; j < k; j++) {
            take(w, worst(w), c[j]);
            for (int i = 0; i < n; i++) {
                const float x = w->now.x[i] - c[j][0], y = w->now.y[i] - c[j][1], z = w->now.z[i] - c[j][2], d = x * x + y * y + z * z;
                w->far[i] = !j || d < w->far[i] ? d : w->far[i];
            }
        }
    }
    while (rounds--) {
        Point sum[SORTS] = { { 0 } };
        float all[SORTS] = { 0 };
        nearest(&w->now, n, (const Point *)c, k, w->far, w->best);
        for (int i = 0; i < n; i++) {
            const int j = w->best[i];
            sum[j][0] += w->now.x[i] * weight[i], sum[j][1] += w->now.y[i] * weight[i], sum[j][2] += w->now.z[i] * weight[i];
            all[j] += weight[i];
        }
        for (int j = 0; j < k; j++) {
            if (all[j] > 0) {
                for (int a = 0; a < 3; a++) c[j][a] = sum[j][a] / all[j];
                continue;
            }
            const int i = worst(w);
            take(w, i, c[j]);
            w->far[i] = 0;
        }
    }
}

/* Lists each tile's colors. */
static void read_tiles(Work *w) {
    Dot *const *frame = w->frame;
    const int frames = w->frames, cols = w->cols;
    static int last[ALL_COLORS]; /* where each color was used last, counted from 1 */
    int uses = 0;
    memset(last, 0, sizeof last);
    for (int t = 0; t < w->tiles; t++) {
        Tile *tile = &w->tile[t];
        *tile = (Tile){ uses, 0, 0 };
        const size_t left = (size_t)(t / cols) * TILE * (size_t)cols * TILE + (size_t)(t % cols) * TILE;
        for (int f = 0; f < frames; f++) {
            bool same = f > 0;
            for (int y = 0; same && y < TILE; y++) same = !memcmp(frame[f] + left + y * cols * TILE, frame[0] + left + y * cols * TILE, TILE * sizeof(Dot));
            if (same) continue;
            for (int i = 0; i < DOTS; i++) {
                const uint16_t raw = frame[f][left + i / TILE * cols * TILE + i % TILE] & (ALL_COLORS - 1);
                int id = w->place[raw];
                if (!id) {
                    id = w->place[raw] = (uint16_t)++w->colors;
                    w->raw[id - 1] = raw;
                    w->at.x[id - 1] = (float)(raw >> 10) * EYE[0], w->at.y[id - 1] = (float)(raw >> 5 & 31) * EYE[1], w->at.z[id - 1] = (float)(raw & 31) * EYE[2];
                }
                id--;
                w->many[id]++, tile->dots++;
                if (last[id] > tile->first) {
                    w->use[last[id] - 1].count++;
                    continue;
                }
                w->use[uses++] = (Use){ (uint16_t)id, 1 };
                last[id] = uses;
            }
        }
        tile->count = uses - tile->first;
    }
}

/* Puts tiles with much the same colors together, to start with. */
static void group_tiles(Work *w) {
    static Point sort[SORTS];
    float middle[PALETTES][SORTS];
    memcpy(w->weight, w->many, sizeof w->weight);
    gather(w, sort, SORTS, 8, false);
    nearest(&w->at, w->colors, (const Point *)sort, SORTS, w->far, w->best);
    for (int i = 0; i < w->colors; i++) w->sort[i] = (uint8_t)w->best[i];
    memset(w->mix, 0, (size_t)w->tiles * sizeof *w->mix);
    for (int t = 0; t < w->tiles; t++) {
        const Tile *tile = &w->tile[t];
        for (int u = 0; u < tile->count; u++) w->mix[t][w->sort[w->use[tile->first + u].color]] += (float)w->use[tile->first + u].count / (float)tile->dots;
        for (int j = 0; j < SORTS; j++) w->mix[t][j] = sqrtf(w->mix[t][j]);
    }
    int seed = 0;
    float *far = w->far; /* there are fewer tiles than colors could be */
    for (int g = 0; g < PALETTES; g++) {
        memcpy(middle[g], w->mix[seed], sizeof middle[g]);
        float most = -1;
        for (int t = 0; t < w->tiles; t++) {
            float d = 0;
            for (int j = 0; j < SORTS; j++) d += (w->mix[t][j] - middle[g][j]) * (w->mix[t][j] - middle[g][j]);
            if (!g || d < far[t]) far[t] = d;
            if (far[t] > most) most = far[t], seed = t;
        }
    }
    for (int round = 0; round < 8; round++) {
        static float sum[PALETTES][SORTS];
        int count[PALETTES] = { 0 };
        memset(sum, 0, sizeof sum);
        for (int t = 0; t < w->tiles; t++) {
            float least = FLT_MAX;
            for (int g = 0; g < PALETTES; g++) {
                float d = 0;
                for (int j = 0; j < SORTS; j++) d += (w->mix[t][j] - middle[g][j]) * (w->mix[t][j] - middle[g][j]);
                if (d < least) least = d, w->group[t] = (uint8_t)g;
            }
            count[w->group[t]]++;
            for (int j = 0; j < SORTS; j++) sum[w->group[t]][j] += w->mix[t][j];
        }
        for (int g = 0; g < PALETTES; g++)
            for (int j = 0; count[g] && j < SORTS; j++) middle[g][j] = sum[g][j] / (float)count[g];
    }
}

static int rounded(float v) { return v < 0 ? 0 : v > 31 ? 31 : (int)(v + .5f); }

/* The palette as the SNES can hold it, and how far each color is from it. */
static void round_palette(Work *w, int g, const Point *c, Dot out[PALETTE_COLORS]) {
    static Point real[PALETTE_COLORS + 1];
    for (int j = 0; j < PALETTE_COLORS; j++) {
        int part[3];
        for (int a = 0; a < 3; a++) part[a] = rounded(c[j][a] / EYE[a]), real[j][a] = (float)part[a] * EYE[a];
        out[j] = (Dot)(SNES_COLOR | part[0] << 10 | part[1] << 5 | part[2]);
    }
    nearest(&w->at, w->colors, (const Point *)real, PALETTE_COLORS + 1, w->off[g], w->best);
}

/* Every tile goes to the palette that suits it best. True if one goes elsewhere. */
static bool choose_palettes(Work *w, double *off) {
    bool moved = false;
    *off = 0;
    for (int t = 0; t < w->tiles; t++) {
        const Tile *tile = &w->tile[t];
        float least = FLT_MAX;
        int best = 0;
        for (int g = 0; g < PALETTES; g++) {
            float sum = 0;
            for (int u = 0; u < tile->count; u++) sum += w->off[g][w->use[tile->first + u].color] * (float)w->use[tile->first + u].count;
            if (sum < least) least = sum, best = g;
        }
        moved |= w->group[t] != best;
        w->group[t] = (uint8_t)best;
        *off += least;
    }
    return moved;
}

/* Better palettes for the tiles that share one, and then a better one for each tile. False if nothing moved. */
static bool improve(Work *w, Dot palette[PALETTES][PALETTE_COLORS], double *off) {
    const float black = 1.2f;
    for (int g = 0; g < PALETTES; g++) {
        memset(w->weight, 0, (size_t)w->colors * sizeof *w->weight);
        bool any = false;
        for (int t = 0; t < w->tiles; t++) {
            if (w->group[t] != g) continue;
            for (int u = w->tile[t].first; u < w->tile[t].first + w->tile[t].count; u++) w->weight[w->use[u].color] += w->use[u].count;
        }
        for (int i = 0; i < w->colors; i++) {
            if (w->at.x[i] + w->at.y[i] + w->at.z[i] <= black) w->weight[i] = 0;
            any |= w->weight[i] > 0;
        }
        if (any) gather(w, w->c[g], PALETTE_COLORS, 6, w->has[g]), w->has[g] = true;
        round_palette(w, g, (const Point *)w->c[g], palette[g]);
    }
    return choose_palettes(w, off);
}

/* The palettes' colors for each of the tiles' own. */
static void write_tiles(Work *w, Dot palette[PALETTES][PALETTE_COLORS]) {
    static Dot now[PALETTES][ALL_COLORS];
    for (int g = 0; g < PALETTES; g++) {
        Point real[PALETTE_COLORS + 1] = { { 0 } };
        for (int j = 0; j < PALETTE_COLORS; j++)
            for (int a = 0; a < 3; a++) real[j][a] = (float)(palette[g][j] >> (10 - 5 * a) & 31) * EYE[a];
        nearest(&w->at, w->colors, (const Point *)real, PALETTE_COLORS + 1, w->far, w->best);
        for (int i = 0; i < w->colors; i++) now[g][i] = w->best[i] < PALETTE_COLORS ? palette[g][w->best[i]] : SNES_COLOR;
    }
    const int cols = w->cols;
    for (int f = 0; f < w->frames; f++)
        for (int y = 0; y < w->tiles / cols * TILE; y++)
            for (int x = 0; x < cols; x++) {
                const Dot *own = now[w->group[y / TILE * cols + x]];
                Dot *dot = &w->frame[f][(y * cols + x) * TILE];
                for (int i = 0; i < TILE; i++) dot[i] = own[w->place[dot[i] & (ALL_COLORS - 1)] - 1];
            }
}

PaletteFit *palettes_begin(Dot *const *frame, int frames, int cols, int rows) {
    const size_t tiles = (size_t)cols * (size_t)rows;
    Work *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->tiles = (int)tiles, w->frames = frames, w->cols = cols;
    for (int f = 0; f < frames; f++) w->frame[f] = frame[f];
    w->tile = malloc(tiles * sizeof *w->tile);
    w->use = malloc(tiles * DOTS * (size_t)frames * sizeof *w->use);
    w->mix = malloc(tiles * sizeof *w->mix);
    w->group = calloc(tiles, 1);
    if (w->tile && w->use && w->mix && w->group) return w;
    palettes_drop(w);
    return NULL;
}

void palettes_drop(PaletteFit *w) {
    if (w) free(w->tile), free(w->use), free(w->mix), free(w->group), free(w);
}

bool palettes_step(PaletteFit *w, Dot palette[PALETTES][PALETTE_COLORS], double *off) {
    enum { READS, GROUPS, IMPROVES, ROUNDS = 9 };
    const int step = w->step++;
    if (step == READS) read_tiles(w);
    else if (step == GROUPS) group_tiles(w);
    else if (!improve(w, palette, off) || step == IMPROVES + ROUNDS - 1) {
        double dots = 0;
        for (int t = 0; t < w->tiles; t++) dots += w->tile[t].dots;
        *off = sqrt(*off / dots);
        write_tiles(w, palette);
        return false;
    }
    return true;
}

void palettes_match(Dot *const *tile, int frames, int wide, Dot palette[PALETTES][PALETTE_COLORS]) {
    static Dot found[PALETTES][FRAMES_MOST * DOTS];
    float least = FLT_MAX;
    int best = 0;
    for (int g = 0; g < PALETTES; g++) {
        float sum = 0;
        for (int i = 0; i < frames * DOTS; i++) {
            const Dot own = tile[i / DOTS][i % DOTS / TILE * wide + i % TILE];
            float far = FLT_MAX;
            for (int j = 0; j <= PALETTE_COLORS; j++) {
                const Dot dot = j < PALETTE_COLORS ? palette[g][j] : SNES_COLOR;
                float d = 0;
                for (int a = 0; a < 3; a++) {
                    const float part = (float)((own >> (10 - 5 * a) & 31) - (dot >> (10 - 5 * a) & 31)) * EYE[a];
                    d += part * part;
                }
                if (d < far) far = d, found[g][i] = dot;
            }
            sum += far;
        }
        if (sum < least) least = sum, best = g;
    }
    for (int i = 0; i < frames * DOTS; i++) tile[i / DOTS][i % DOTS / TILE * wide + i % TILE] = found[best][i];
}
