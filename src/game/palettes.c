#include "palettes.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TILE = 8, DOTS = TILE * TILE, ALL_COLORS = 1 << 15, SORTS = 40 };

/* The eye sees green best and blue least. */
static const float EYE[3] = { 1, 1.35f, .8f };

typedef float Point[3];
typedef struct { uint16_t color; uint16_t count; } Use; /* a color, by its place in the list, and how many of the tile's dots have it */
typedef struct { int first, count, dots; } Tile;

typedef struct {
    int colors, tiles;
    uint16_t raw[ALL_COLORS], place[ALL_COLORS];
    Point at[ALL_COLORS];
    float many[ALL_COLORS], weight[ALL_COLORS], far[ALL_COLORS];
    uint8_t sort[ALL_COLORS];
    float off[PALETTES][ALL_COLORS];
    Tile *tile;
    Use *use;
    float (*mix)[SORTS]; /* how much of each sort of color a tile has */
    uint8_t *group;
} Work;

static float apart(const Point a, const Point b) {
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}

static int nearest(const Point p, const Point *c, int k, float *how_far) {
    int best = 0;
    float least = FLT_MAX;
    for (int i = 0; i < k; i++) {
        const float d = apart(p, c[i]);
        if (d < least) least = d, best = i;
    }
    *how_far = least;
    return best;
}

/* The point that costs most as things are. */
static int worst(const Work *w) {
    int at = 0;
    float most = -1;
    for (int i = 0; i < w->colors; i++)
        if (w->weight[i] > 0 && w->far[i] * sqrtf(w->weight[i]) > most) most = w->far[i] * sqrtf(w->weight[i]), at = i;
    return at;
}

/* Finds k colors that stand for all by their weights. They start from what c has, or each from the worst point so far. */
static void gather(Work *w, Point *c, int k, int rounds, bool goes_on) {
    if (!goes_on) {
        for (int i = 0; i < w->colors; i++) w->far[i] = 1;
        for (int j = 0; j < k; j++) {
            memcpy(c[j], w->at[worst(w)], sizeof *c);
            for (int i = 0; i < w->colors; i++) {
                const float d = apart(w->at[i], c[j]);
                if (!j || d < w->far[i]) w->far[i] = d;
            }
        }
    }
    while (rounds--) {
        Point sum[SORTS] = { { 0 } };
        float all[SORTS] = { 0 };
        for (int i = 0; i < w->colors; i++) {
            const float weight = w->weight[i];
            if (weight <= 0) continue;
            const int j = nearest(w->at[i], (const Point *)c, k, &w->far[i]);
            for (int a = 0; a < 3; a++) sum[j][a] += w->at[i][a] * weight;
            all[j] += weight;
        }
        for (int j = 0; j < k; j++) {
            if (all[j] > 0) {
                for (int a = 0; a < 3; a++) c[j][a] = sum[j][a] / all[j];
                continue;
            }
            const int i = worst(w);
            memcpy(c[j], w->at[i], sizeof *c);
            w->far[i] = 0;
        }
    }
}

/* Lists each tile's colors. */
static void read_tiles(Work *w, Dot *const *frame, int frames, int cols) {
    int uses = 0;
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
                    for (int a = 0; a < 3; a++) w->at[id - 1][a] = (float)(raw >> (10 - 5 * a) & 31) * EYE[a];
                }
                id--;
                w->many[id]++, tile->dots++;
                int u = tile->first;
                while (u < uses && w->use[u].color != id) u++;
                if (u < uses) w->use[u].count++;
                else w->use[uses++] = (Use){ (uint16_t)id, 1 };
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
    for (int i = 0; i < w->colors; i++) w->sort[i] = (uint8_t)nearest(w->at[i], (const Point *)sort, SORTS, &w->far[i]);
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
    for (int i = 0; i < w->colors; i++) nearest(w->at[i], (const Point *)real, PALETTE_COLORS + 1, &w->off[g][i]);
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

static double fit(Work *w, Dot palette[PALETTES][PALETTE_COLORS]) {
    enum { ROUNDS = 9 };
    static Point c[PALETTES][PALETTE_COLORS];
    static bool has[PALETTES];
    const float black = 1.2f;
    double off = 0;
    memset(has, 0, sizeof has);
    group_tiles(w);
    for (int round = 0; round < ROUNDS; round++) {
        for (int g = 0; g < PALETTES; g++) {
            memset(w->weight, 0, (size_t)w->colors * sizeof *w->weight);
            bool any = false;
            for (int t = 0; t < w->tiles; t++) {
                if (w->group[t] != g) continue;
                for (int u = w->tile[t].first; u < w->tile[t].first + w->tile[t].count; u++) w->weight[w->use[u].color] += w->use[u].count;
            }
            for (int i = 0; i < w->colors; i++) {
                if (w->at[i][0] + w->at[i][1] + w->at[i][2] <= black) w->weight[i] = 0;
                any |= w->weight[i] > 0;
            }
            if (any) gather(w, c[g], PALETTE_COLORS, 6, has[g]), has[g] = true;
            round_palette(w, g, (const Point *)c[g], palette[g]);
        }
        if (!choose_palettes(w, &off)) break;
    }
    double dots = 0;
    for (int t = 0; t < w->tiles; t++) dots += w->tile[t].dots;
    return sqrt(off / dots);
}

static void write_tiles(const Work *w, Dot *const *frame, int frames, int cols, Dot palette[PALETTES][PALETTE_COLORS]) {
    static Dot now[PALETTES][ALL_COLORS];
    for (int g = 0; g < PALETTES; g++) {
        Point real[PALETTE_COLORS + 1] = { { 0 } };
        for (int j = 0; j < PALETTE_COLORS; j++)
            for (int a = 0; a < 3; a++) real[j][a] = (float)(palette[g][j] >> (10 - 5 * a) & 31) * EYE[a];
        for (int i = 0; i < w->colors; i++) {
            float far;
            const int j = nearest(w->at[i], (const Point *)real, PALETTE_COLORS + 1, &far);
            now[g][i] = j < PALETTE_COLORS ? palette[g][j] : SNES_COLOR;
        }
    }
    for (int f = 0; f < frames; f++)
        for (int y = 0; y < w->tiles / cols * TILE; y++)
            for (int x = 0; x < cols * TILE; x++) {
                Dot *dot = &frame[f][y * cols * TILE + x];
                *dot = now[w->group[y / TILE * cols + x / TILE]][w->place[*dot & (ALL_COLORS - 1)] - 1];
            }
}

double palettes_fit(Dot *const *frame, int frames, int cols, int rows, Dot palette[PALETTES][PALETTE_COLORS]) {
    const size_t tiles = (size_t)cols * (size_t)rows;
    Work *w = calloc(1, sizeof *w);
    double off = -1;
    if (!w) return off;
    w->tiles = (int)tiles;
    w->tile = malloc(tiles * sizeof *w->tile);
    w->use = malloc(tiles * DOTS * (size_t)frames * sizeof *w->use);
    w->mix = malloc(tiles * sizeof *w->mix);
    w->group = calloc(tiles, 1);
    if (w->tile && w->use && w->mix && w->group) {
        read_tiles(w, frame, frames, cols);
        off = fit(w, palette);
        write_tiles(w, frame, frames, cols, palette);
    }
    free(w->tile), free(w->use), free(w->mix), free(w->group), free(w);
    return off;
}
