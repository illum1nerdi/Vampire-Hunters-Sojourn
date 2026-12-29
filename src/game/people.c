#include "people.h"

#include <string.h>

/* Fire, holy water, the golden knife, the chain whip and the morning star stay as they are. */
enum { KNIFE = 0xAD, SILVER = 1 /* the knife's blink then */ };
static const uint8_t FIGURES[] = {
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x2A, 0x2B, 0x2C, 0x2D, /* Simon walks, kneels, whips */
    0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0x73, 0x74, 0xA2, 0xA3, /* on stairs, hurt, dead, with the rib */
    0x52, 0x53, 0x54, 0x55, 0x68, KNIFE, 0xB8, 0xB9, 0xBA, 0xBB, 0x3A,      /* the first whips, knives, the diamond, garlic */
    0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0xE6, 0xE7, /* the people of the towns */
    0x7F, 0x80, /* the ferryman and his boat */
};

/* A color, and what it is in shadow and in the deepest shadow. Dark grey gets light instead. */
typedef struct { uint8_t color, shadow, deep; } Steps;
enum { BROWN = 0x17, GREY = 0x00, WHITE = 0x20, SOFT = 0x10 };
static const Steps STEPS[] = { { 0x16, 0x06, 0x06 }, { WHITE, SOFT, GREY }, { BROWN, 0x07, 0x07 }, { GREY, SOFT, SOFT } };
/* The sprites' colors in the towns by day. At the river the original's ferryman is blue; here he is grey, so
 * that he needs only Simon's palettes. */
static const uint8_t COLORS[16] = { 0, BLACK, 0x16, WHITE, 0, 0x27, WHITE, 0x16, 0, BROWN, WHITE, BLACK, 0, GREY, WHITE, BLACK };
/* What the silver knife has instead of the colors of fire. */
static const uint8_t SILVERS[4] = { 0, BLACK, SOFT, WHITE };

/* The figure's dots with a rim of nothing around them. */
enum { MOST = 64, WIDE = MOST + 2, SIZE = WIDE * WIDE, NOTHING = 0xFF };

bool people_has(uint8_t figure) { return figure && memchr(FIGURES, figure, sizeof FIGURES); }

/* How many dots of the area follow in a direction. */
static int run(const bool *in, int at, int way) {
    int n = 0;
    while (in[at += way]) n++;
    return n;
}

/* Marks the area that dot from belongs to, corners too, and says how large it is. */
static int gather(const bool *in, bool *seen, int from, int *list) {
    static const int NEXT[8] = { -WIDE - 1, -WIDE, -WIDE + 1, -1, 1, WIDE - 1, WIDE, WIDE + 1 };
    int n = 1;
    list[0] = from;
    seen[from] = true;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < 8; j++) {
            const int at = list[i] + NEXT[j];
            if (in[at] && !seen[at]) seen[at] = true, list[n++] = at;
        }
    return n;
}

/* The shadow is a band along the right and lower edge of each area, as wide as the area allows. Light
 * is one along the left and upper edge. */
static void shade(const bool *in, Steps steps, uint8_t *out) {
    enum { SMALL = 5 }; /* eyes, buttons and edges of cloth stay as they are */
    static bool seen[SIZE], band[SIZE], deep[SIZE];
    static int list[SIZE];
    const bool light = steps.color == GREY;
    memset(seen, 0, sizeof seen);
    memset(band, 0, sizeof band);
    memset(deep, 0, sizeof deep);
    for (int i = 0; i < SIZE; i++) {
        if (!in[i] || seen[i]) continue;
        const int n = gather(in, seen, i, list);
        for (int j = 0; n >= SMALL && j < n; j++) {
            const int at = list[j], left = run(in, at, -1), right = run(in, at, 1), up = run(in, at, -WIDE), down = run(in, at, WIDE);
            const int w = left + right + 1, h = up + down + 1;
            const int side = light ? left : right, end = light ? up : down, before = light ? right : left;
            const int wide = w >= 9 ? 4 : w >= 6 ? 3 : w >= 3 ? 2 : w >= 2 ? 1 : 0, tall = h >= 12 ? 3 : h >= 7 ? 2 : h >= 3 ? 1 : 0;
            band[at] = (h >= 2 && side < wide) || (w >= 3 && end < tall && before > 0);
            deep[at] = band[at] && ((w >= 3 && h >= 3 && side < (w >= 8 ? 2 : 1)) || (!end && h >= 5 && w >= 4 && before > 1));
        }
    }
    for (int i = 0; i < SIZE; i++) {
        if (!band[i]) continue;
        const bool alone = !(band[i - 1] || band[i + 1] || band[i - WIDE - 1] || band[i - WIDE] || band[i - WIDE + 1] || band[i + WIDE - 1] || band[i + WIDE] || band[i + WIDE + 1]);
        if (!alone) out[i] = deep[i] ? steps.deep : steps.shadow;
    }
}

bool people_figure(Picture *out, const Rom *rom, Tiles tiles, uint8_t figure, bool right, int blink, int x, int y) {
    static uint8_t dot[SIZE], shaded[SIZE];
    static bool in[SIZE];
    const bool silver = figure == KNIFE && blink == SILVER;
    if (!people_has(figure) || (blink & 3 && !silver)) return false;
    FigurePart part[FIGURE_MOST];
    const int parts = figure_parts(rom, figure, blink, part);
    int left = 127, top = 127;
    for (int i = 0; i < parts; i++) {
        left = (int8_t)part[i].x < left ? (int8_t)part[i].x : left;
        top = (int8_t)part[i].y < top ? (int8_t)part[i].y : top;
    }
    memset(dot, NOTHING, sizeof dot);
    for (int i = parts - 1; i >= 0; i--) {
        const int px = (int8_t)part[i].x - left, py = (int8_t)part[i].y - top;
        if (px + 8 > MOST || py + 16 > MOST) return false;
        for (int row = 0; row < 16; row++)
            for (int col = 0; col < 8; col++) {
                const int c = picture_sprite_dot(tiles, part[i], col, row);
                if (c) dot[(py + row + 1) * WIDE + px + col + 1] = silver ? SILVERS[c] : COLORS[(part[i].flags & 3) * 4 + c];
            }
    }
    memcpy(shaded, dot, sizeof shaded);
    /* Dark grey on a figure with brown would need a third palette. */
    const bool brown = memchr(dot, BROWN, sizeof dot);
    for (size_t s = 0; s < sizeof STEPS / sizeof *STEPS && !silver; s++) {
        Steps steps = STEPS[s];
        if (steps.color == WHITE && brown) steps.deep = steps.shadow;
        for (int i = 0; i < SIZE; i++) in[i] = dot[i] == steps.color;
        shade(in, steps, shaded);
    }
    /* Sprite by sprite, because each one wraps around at the picture's edge by itself. */
    for (int i = parts - 1; i >= 0; i--) {
        const FigurePart at = figure_part_at(out, part[i], right, x, y);
        const uint8_t *from = shaded + ((int8_t)part[i].y - top + 1) * WIDE + (int8_t)part[i].x - left + 1;
        for (int row = 0; row < 16 && at.y + 1 + row < VIEW_H; row++)
            for (int col = 0; col < 8 && at.x + col < VIEW_W; col++) {
                const int c = right ? 7 - col : col;
                if (at.x + col >= 0 && picture_sprite_dot(tiles, part[i], c, row)) out->dot[at.y + 1 + row][at.x + col] = from[row * WIDE + c];
            }
    }
    return true;
}
