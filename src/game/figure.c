#include "figure.h"

#include <math.h>
#include <string.h>

const int NEXT[AROUND] = { 1, -1, WIDE, -WIDE, 1 + WIDE, 1 - WIDE, WIDE - 1, -1 - WIDE };

int count_beside(const bool *in, int at, int ways) {
    int n = 0;
    for (int i = 0; i < ways; i++) n += in[at + NEXT[i]];
    return n;
}

void light_shape(const Figure *f, const bool *in, double *out) {
    static double height[2][SIZE], cushion[SIZE];
    const int longer = f->w > f->h ? f->w : f->h, times = longer * 3 > 60 ? longer * 3 : 60;
    memset(height, 0, sizeof height);
    for (int t = 0; t < times; t++) {
        const double *from = height[t & 1];
        double *to = height[~t & 1];
        EACH_DOT(f, i) if (in[i]) to[i] = (from[i - WIDE] + from[i + WIDE] + from[i - 1] + from[i + 1]) / 4 + .25;
    }
    memset(cushion, 0, sizeof cushion);
    EACH_DOT(f, i) cushion[i] = sqrt(height[times & 1][i] * 2);
    EACH_DOT(f, i) {
        const double gx = (cushion[i + 1] - cushion[i - 1]) / 2, gy = (cushion[i + WIDE] - cushion[i - WIDE]) / 2;
        out[i] = ((gx * .55 + gy * .62) + .56) / sqrt(gx * gx + gy * gy + 1);
    }
}

int gather(const bool *in, bool *seen, int from, int *list) {
    int n = 1;
    list[0] = from;
    seen[from] = true;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < AROUND; j++) {
            const int at = list[i] + NEXT[j];
            if (in[at] && !seen[at]) seen[at] = true, list[n++] = at;
        }
    return n;
}
