#include "signal.h"

#include <SDL3/SDL.h>

/* The console emits 8 samples per pixel and 12 per turn of the color wave. */
enum { PER_PIXEL = 8, PER_TURN = 12, MARGIN = 48, LINE_MOST = WIDE_W * PER_PIXEL, PER_OUT = PER_PIXEL / SIGNAL_DOTS };

const char *const signal_name[SIGNAL_COUNT] = { "RF", "RCA", "SVHS", "RGB" };

/* Filter widths in samples. A luma width of one full turn cancels the color wave
 * in flat areas, and lets it leak through at edges. */
static const struct { int luma, chroma; } FILTERS[SIGNAL_COUNT] = {
    [SIGNAL_RF] = { PER_TURN + 4, PER_TURN * 4 },
    [SIGNAL_RCA] = { PER_TURN, PER_TURN * 2 },
    [SIGNAL_SVHS] = { PER_PIXEL / 2, PER_TURN * 2 }, /* brightness on its own wire */
};

/* The antenna plug: snow, a second picture that comes a little late, and lines that waver. */
static const float SNOW = 0.28f, ECHO = 0.09f;
enum { ECHO_LATE = 20 };

/* Where the television places zero hue, in samples, and its color control. */
static const float TINT = 3.8f, SATURATION = 1.0f;

static float wave[64][PER_TURN], carrier_i[PER_TURN], carrier_q[PER_TURN];

static void prepare(void) {
    /* Measured voltages of the two halves of the wave, by brightness row. */
    static const float low[4] = { 0.350f, 0.518f, 0.962f, 1.550f }, high[4] = { 1.094f, 1.506f, 1.962f, 1.962f };
    const float black = 0.518f, white = 1.962f;
    for (int color = 0; color < 64; color++) {
        const int hue = color & 15, row = hue > 13 ? 1 : color >> 4;
        const float lo = hue == 0 ? high[row] : low[row], hi = hue >= 13 ? low[row] : high[row];
        for (int p = 0; p < PER_TURN; p++) wave[color][p] = (((hue + p) % PER_TURN < 6 ? hi : lo) - black) / (white - black);
    }
    for (int p = 0; p < PER_TURN; p++) {
        carrier_i[p] = SDL_cosf(((float)p + TINT) * SDL_PI_F / 6);
        carrier_q[p] = SDL_sinf(((float)p + TINT) * SDL_PI_F / 6);
    }
}

/* Each color as it is with nothing beside it: brightness, and the two parts of its hue. */
static float flat[64][3];

static void prepare_flat(void) {
    for (int color = 0; color < 64; color++)
        for (int p = 0; p < PER_TURN; p++) {
            flat[color][0] += wave[color][p] / PER_TURN;
            flat[color][1] += wave[color][p] * carrier_i[p] * 2 * SATURATION / PER_TURN;
            flat[color][2] += wave[color][p] * carrier_q[p] * 2 * SATURATION / PER_TURN;
        }
}

static uint32_t channel(float v) {
    return v <= 0 ? 0 : v >= 1 ? 255 : (uint32_t)(v * 255 + 0.5f);
}

static uint32_t mix(float l, float i, float q) {
    return 0xFF000000u | channel(l + 0.9469f * i + 0.6236f * q) << 16 | channel(l - 0.2748f * i - 0.6357f * q) << 8 | channel(l - 1.1085f * i + 1.7090f * q);
}

/* Red, green and blue each have a wire, so nothing is lost. */
static void decode_rgb(const WidePicture *picture, uint32_t *out, int pitch) {
    uint32_t color[64];
    for (int i = 0; i < 64; i++) color[i] = mix(flat[i][0], flat[i][1], flat[i][2]);
    for (int y = 0; y < VIEW_H; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)out + y * pitch);
        for (int x = 0; x < picture->w * SIGNAL_DOTS; x++) row[x] = color[picture->dot[y][x / SIGNAL_DOTS] & 63];
    }
}

static float noise(uint32_t *seed) { /* -1 to 1 */
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return (float)(int32_t)*seed / 2147483648.0f;
}

void signal_decode(const WidePicture *picture, SignalQuality quality, unsigned tick, uint32_t *out, int pitch) {
    if (carrier_i[0] == 0) {
        prepare();
        prepare_flat();
    }
    if (quality == SIGNAL_RGB) {
        decode_rgb(picture, out, pitch);
        return;
    }
    const bool antenna = quality == SIGNAL_RF, apart = quality == SIGNAL_SVHS;
    uint32_t seed = (tick + 1) * 2654435761u | 1;
    const int luma = FILTERS[quality].luma / 2, chroma = FILTERS[quality].chroma / 2;
    const float luma_scale = 0.5f / (float)luma, chroma_scale = SATURATION / (float)chroma;

    for (int y = 0; y < VIEW_H; y++) {
        /* Running totals, so that any filter width costs two lookups. */
        static float sum_y[LINE_MOST + MARGIN * 2 + 1], sum_i[LINE_MOST + MARGIN * 2 + 1], sum_q[LINE_MOST + MARGIN * 2 + 1];
        const uint8_t *line = picture->dot[y];
        float total_y = 0, total_i = 0, total_q = 0;
        int phase = (int)((unsigned)y * 4 + (tick & 1) * 4) % PER_TURN;
        const int waver = antenna ? (int)(noise(&seed) * 3) : 0;
        for (int s = 0; s < picture->w * PER_PIXEL + MARGIN * 2; s++) {
            const int x = SDL_clamp((s + waver - MARGIN) >> 3, 0, picture->w - 1);
            if (apart) {
                const float *c = flat[line[x] & 63];
                sum_y[s] = total_y;
                sum_i[s] = total_i;
                sum_q[s] = total_q;
                total_y += c[0];
                total_i += c[1] / 2; /* the filter below doubles it, as it has to for a wave */
                total_q += c[2] / 2;
                continue;
            }
            float v = wave[line[x] & 63][phase];
            if (antenna) {
                const int late = SDL_clamp((s + waver - MARGIN - ECHO_LATE) >> 3, 0, picture->w - 1);
                v = v * (1 - ECHO) + wave[line[late] & 63][phase] * ECHO + noise(&seed) * SNOW;
            }
            sum_y[s] = total_y;
            sum_i[s] = total_i;
            sum_q[s] = total_q;
            total_y += v;
            total_i += v * carrier_i[phase];
            total_q += v * carrier_q[phase];
            if (++phase == PER_TURN) phase = 0;
        }
        uint32_t *row = (uint32_t *)((uint8_t *)out + y * pitch);
        for (int x = 0; x < picture->w * SIGNAL_DOTS; x++) {
            const int s = MARGIN + x * PER_OUT + PER_OUT / 2;
            const float l = (sum_y[s + luma] - sum_y[s - luma]) * luma_scale;
            const float i = (sum_i[s + chroma] - sum_i[s - chroma]) * chroma_scale;
            const float q = (sum_q[s + chroma] - sum_q[s - chroma]) * chroma_scale;
            row[x] = mix(l, i, q);
        }
    }
}
