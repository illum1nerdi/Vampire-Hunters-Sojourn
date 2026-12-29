#include "scenery.h"

#include <math.h>
#include <string.h>

#include "platform/colors.h"

enum { TILE = 8, COLS_MOST = 4 * SCREEN_COLS, ROWS_MOST = 4 * SCREEN_ROWS + 1, W_MOST = COLS_MOST * TILE, H_MOST = ROWS_MOST * TILE };

/* Three colors from dark to light, and which of them a dot has: 1, 2 or 3, or 0 for black. Light and shadow go
 * a step up and down, and never to black. */
typedef struct { uint8_t color[3], at; } Ramp;
typedef uint8_t Three[3];

typedef enum { VOID_BLACK, VOID_BRICKS, VOID_ROCK } Void; /* what shows faintly in the black behind it all */
enum { SKY_STEPS = 8 };

typedef struct {
    Three palette[4];
    Ramp ramp[4][3]; /* for the original's four palettes, and the three colors in each */
    Three water;     /* the water, its lines and its light */
    bool has_sky, has_stars, has_lamps, bands;
    uint8_t sky[SKY_STEPS]; /* from the top down */
    uint8_t seen, star;     /* sky between the peaks; bright stars */
    uint8_t frame;          /* the frames of the towns' windows */
    Void behind;
    uint8_t open_rows; /* so many rows at the top are out in the open: nothing shows in the black there */
} Paint;

/* The room as it is painted. */
static struct {
    int cols, rows, w, h, kind;
    uint8_t tile[ROWS_MOST][COLS_MOST], slot[ROWS_MOST][COLS_MOST];
    uint8_t value[H_MOST][W_MOST];      /* which of its tile's colors the original has */
    int8_t light[H_MOST][W_MOST];       /* steps up or down */
    uint8_t dot[H_MOST][W_MOST];
    uint8_t packed[H_MOST * W_MOST];
} r;

/* ---- What each place is painted with ---- */

#define ONE(c) { { c, c, c }, 1 }
#define GREYS(at) { { 0x0C, 0x00, 0x10 }, at }
#define PLAIN { GREYS(1), GREYS(2), GREYS(3) }
#define STONE(dark, middle, light) { { { dark, middle, light }, 2 }, { { dark, middle, light }, 3 }, { { dark, middle, light }, 1 } }
#define WATER_COLORS { 0x11, 0x21, 0x30 }

enum { TOWNS = 7, CHURCH = 7, FRONTS = 5, UNUSED_MANSION = 5, FIRST_MANSION = 6 };

/* The towns by day: stone, then bricks and their light. */
static const struct { Three stone, brick; uint8_t bright; } TOWN[TOWNS] = {
    { { 0x0C, 0x00, 0x10 }, { 0x06, 0x07, 0x17 }, 0x27 },
    { { 0x0C, 0x00, 0x10 }, { 0x04, 0x08, 0x18 }, 0x28 },
    { { 0x0C, 0x00, 0x10 }, { 0x08, 0x0C, 0x1C }, 0x2C },
    { { 0x0C, 0x00, 0x10 }, { 0x04, 0x04, 0x14 }, 0x24 },
    { { 0x01, 0x00, 0x10 }, { 0x01, 0x07, 0x17 }, 0x27 },
    { { 0x01, 0x00, 0x10 }, { 0x07, 0x07, 0x17 }, 0x27 },
    { { 0x0C, 0x00, 0x20 }, { 0x00, 0x00, 0x10 }, 0x20 },
};

static void set(uint8_t *to, uint8_t a, uint8_t b, uint8_t c) { to[0] = a, to[1] = b, to[2] = c; }
static Ramp ramp(const uint8_t c[3], int at) { return (Ramp){ { c[0], c[1], c[2] }, (uint8_t)at }; }

static Paint town_by_day(int area) {
    Paint p = {
        .palette = { { 0 }, { 0 }, { 0 }, { 0x0C, 0x04, 0x14 } },
        .water = { 0x0C, 0x04, 0x14 }, .has_sky = true, .sky = { 0x0C, 0x0C, 0x0C, 0x0C, 0x04, 0x04, 0x04, 0x04 },
    };
    const uint8_t *stone = TOWN[area].stone, *brick = TOWN[area].brick;
    memcpy(p.palette[0], stone, 3);
    memcpy(p.palette[1], brick, 3);
    set(p.palette[2], brick[1], brick[2], TOWN[area].bright);
    static const uint8_t STONE_AT[3] = { 2, 3, 1 }, BRICK_AT[2] = { 1, 3 };
    for (int i = 0; i < 3; i++) {
        p.ramp[0][i] = ramp(stone, STONE_AT[i]);
        p.ramp[1][i] = i < 2 ? ramp(brick, BRICK_AT[i]) : ramp(stone, 2);
        p.ramp[2][i] = p.ramp[3][i] = ramp(stone, i + 1);
    }
    p.frame = stone[0];
    return p;
}

/* The last palette is for the lamplight's edge: warm inside and blue outside in one tile. */
static const Paint TOWN_NIGHT = {
    .palette = { { 0x0C, 0x00, 0x10 }, { 0x0C, 0x02, 0x04 }, { 0x07, 0x17, 0x27 }, { 0x0C, 0x07, 0x17 } },
    .ramp = {
        { GREYS(1), GREYS(2), GREYS(0) },
        { { { 0x0C, 0x02, 0x04 }, 1 }, { { 0x0C, 0x02, 0x04 }, 2 }, GREYS(2) },
        { GREYS(1), GREYS(2), GREYS(2) },
        { ONE(0x0C), ONE(0x02), ONE(0x02) },
    },
    .water = { 0x0C, 0x02, 0x02 }, .has_sky = true, .has_stars = true, .has_lamps = true,
    .sky = { BLACK, BLACK, BLACK, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C }, .star = 0x10, .frame = 0x0C,
};

static const Paint IN_CHURCH = {
    .palette = { { 0x01, 0x00, 0x10 }, { 0x02, 0x12, 0x20 }, { 0x00, 0x10, 0x20 }, { 0x0C, 0x00, 0x10 } },
    .ramp = {
        STONE(0x01, 0x00, 0x10),
        { { { 0x02, 0x12, 0x20 }, 1 }, { { 0x02, 0x12, 0x12 }, 2 }, { { 0x02, 0x12, 0x20 }, 3 } },
        { { { 0x00, 0x10, 0x20 }, 1 }, { { 0x00, 0x10, 0x20 }, 2 }, { { 0x00, 0x10, 0x20 }, 3 } },
        PLAIN,
    },
    .behind = VOID_BRICKS,
};

static const Paint IN_HOUSE = {
    .palette = { { 0x0C, 0x00, 0x3C }, { 0x03, 0x13, 0x33 }, { 0x00, 0x21, 0x20 }, { 0x0C, 0x00, 0x10 } },
    .ramp = {
        STONE(0x0C, 0x00, 0x3C),
        { { { 0x03, 0x13, 0x33 }, 1 }, { { 0x03, 0x13, 0x13 }, 2 }, { { 0x03, 0x13, 0x33 }, 3 } },
        { { { 0x00, 0x21, 0x20 }, 1 }, { { 0x00, 0x21, 0x20 }, 3 }, { { 0x00, 0x21, 0x20 }, 2 } },
        PLAIN,
    },
    .behind = VOID_BRICKS,
};

/* The mansions: the wall's two colors and its light, then the frames; before the gate a third palette. */
static const struct { uint8_t stone; Three wall, frame, gate; bool bands; } MANSION[] = {
    { 0x05, { 0x01, 0x16, 0x27 }, { 0x08, 0x18, 0x27 }, { 0x06, 0x16, 0x36 }, true },
    { 0x0B, { 0x0A, 0x17, 0x27 }, { 0x0C, 0x00, 0x10 }, { 0x06, 0x09, 0x37 }, true },
    { 0x0C, { 0x0C, 0x06, 0x17 }, { 0x07, 0x17, 0x27 }, { 0x05, 0x0B, 0x34 }, false },
    { 0x09, { 0x02, 0x18, 0x28 }, { 0x0A, 0x1A, 0x2A }, { 0x05, 0x00, 0x34 }, true },
    { 0x01, { 0x0C, 0x00, 0x10 }, { 0x00, 0x10, 0x20 }, { 0x05, 0x00, 0x10 }, true },
};

static Paint mansion(int number, bool front) {
    Paint p = {
        .palette = { { 0 }, { 0 }, { 0 }, { 0x0C, 0x00, 0x10 } }, .ramp = { { { { 0 }, 0 } }, { { { 0 }, 0 } }, PLAIN, { ONE(0x11), ONE(0x21), ONE(0x30) } },
        .water = WATER_COLORS, .behind = front ? VOID_BLACK : VOID_BRICKS, .bands = !front && MANSION[number].bands,
    };
    const uint8_t stone[3] = { MANSION[number].stone, 0x00, 0x10 }, *wall = MANSION[number].wall, *frame = MANSION[number].frame, *gate = MANSION[number].gate;
    memcpy(p.palette[0], stone, 3);
    memcpy(p.palette[1], wall, 3);
    memcpy(p.palette[2], front ? gate : frame, 3);
    if (front) memcpy(p.palette[3], frame, 3);
    p.ramp[0][0] = ramp(stone, 2), p.ramp[0][1] = ramp(stone, 3), p.ramp[0][2] = ramp(stone, 1);
    p.ramp[1][0] = (Ramp)ONE(wall[0]);
    p.ramp[1][1] = ramp(wall, 2);
    p.ramp[1][2] = ramp(frame, 2);
    if (!front) return p;
    for (int i = 0; i < 3; i++) p.ramp[2][i] = (Ramp)ONE(gate[i]);
    /* The first gate's three reds go together. */
    if (!number) p.ramp[2][0] = ramp(gate, 1), p.ramp[2][1] = (Ramp){ { gate[0], gate[1], gate[1] }, 2 }, p.ramp[2][2] = ramp(gate, 3);
    return p;
}

static const Paint FRONT_NIGHT = {
    .palette = { { 0x03, 0x0C, 0x1C }, { 0x01, 0x11, 0x21 }, { 0x01, 0x11, 0x13 }, { 0x03, 0x13, 0x23 } },
    .ramp = {
        STONE(0x03, 0x0C, 0x1C),
        { { { 0x01, 0x11, 0x21 }, 1 }, { { 0x01, 0x11, 0x21 }, 2 }, { { 0x03, 0x13, 0x23 }, 2 } },
        { { { 0x01, 0x11, 0x11 }, 1 }, { { 0x01, 0x11, 0x11 }, 2 }, ONE(0x13) },
        PLAIN,
    },
};

static const Paint IN_CAVE = {
    .palette = { { 0x03, 0x00, 0x23 }, { 0x0C, 0x1C, 0x2C }, { 0x01, 0x11, 0x05 }, { 0x01, 0x11, 0x21 } },
    .ramp = {
        STONE(0x03, 0x00, 0x23),
        { { { 0x0C, 0x1C, 0x2C }, 2 }, ONE(0x0C), ONE(0x0C) },
        { ONE(0x01), { { 0x01, 0x11, 0x11 }, 2 }, ONE(0x05) },
        PLAIN,
    },
    .water = { 0x01, 0x11, 0x21 }, .behind = VOID_ROCK,
};

static const Paint IN_RUINS = { /* the halls below the marsh */
    .palette = { { 0x05, 0x00, 0x10 }, { 0x0C, 0x1C, 0x0A }, { 0x01, 0x11, 0x21 }, WATER_COLORS },
    .ramp = {
        STONE(0x05, 0x00, 0x10),
        { { { 0x0C, 0x1C, 0x1C }, 2 }, ONE(0x0A), ONE(0x0C) },
        { ONE(0x01), { { 0x01, 0x11, 0x21 }, 2 }, ONE(0x30) }, /* the last are the waterfalls */
        { ONE(0x11), ONE(0x30), ONE(0x21) },
    },
    .water = WATER_COLORS,
};

static const Paint IN_CASTLE = {
    .palette = { { 0x13, 0x00, 0x10 }, { 0x00, 0x10, 0x20 }, { 0x00, 0x09, 0x22 }, { 0x0C, 0x00, 0x10 } },
    .ramp = {
        { { { 0x00, 0x00, 0x10 }, 2 }, { { 0x00, 0x00, 0x10 }, 3 }, { { 0x13, 0x00, 0x10 }, 1 } }, /* purple only where the original has it */
        { { { 0x00, 0x10, 0x20 }, 1 }, { { 0x00, 0x10, 0x20 }, 2 }, ONE(0x22) },
        { ONE(0x00), ONE(0x09), ONE(0x22) },
        PLAIN,
    },
    .behind = VOID_BRICKS, .open_rows = SCREEN_ROWS,
};

/* Under the sky or in the woods: the place's own colors, in their order from dark to light. */
static Paint outdoors(const uint8_t own[16], bool night, bool has_sky, bool has_swamp, bool has_water) {
    enum { WHITE = 0x20, PALE = 0x30, DARKER = 0x10, DUSK = 0x04 };
    Paint p = { .palette = { { own[3], own[1], own[2] }, { own[7], own[5], own[6] }, { own[9], own[10], own[11] } }, .has_sky = has_sky };
    p.ramp[0][0] = ramp(p.palette[0], 2), p.ramp[0][1] = ramp(p.palette[0], 3), p.ramp[0][2] = ramp(p.palette[0], 1);
    p.ramp[1][0] = (Ramp){ { own[7], own[5], own[5] }, 2 };
    for (int i = 1; i < 3; i++) p.ramp[1][i] = (Ramp)ONE(own[5 + i]);
    for (int i = 0; i < 3; i++) p.ramp[2][i] = (Ramp)ONE(own[9 + i]), p.ramp[3][i] = (Ramp)GREYS((uint8_t)(i + 1));
    uint8_t *last = p.palette[3];
    if (night) {
        if (has_swamp) set(last, 0x05, 0x15, 0x31);
        else set(last, 0x01, 0x11, 0x31);
    } else if (has_swamp) set(last, 0x04, 0x14, 0x24);
    else set(last, 0x11, 0x21, 0x30);
    if (has_sky && !night) {
        /* Low in the sky it has the original's color, or a darker one where that is nearly white. */
        const bool pale = own[9] >= PALE;
        const uint8_t low = pale ? DUSK + DARKER : own[9], high = low - DARKER;
        p.palette[2][0] = p.seen = low;
        p.ramp[2][0] = (Ramp)ONE(low);
        if (!has_swamp) set(last, 0x11, high, low);
        for (int i = 0; i < SKY_STEPS; i++) p.sky[i] = i < 5 ? high : low;
    } else if (has_sky) {
        static const uint8_t NIGHT[SKY_STEPS] = { BLACK, BLACK, BLACK, 0x0C, 0x0C, 0x02, 0x02, 0x02 };
        memcpy(p.sky, NIGHT, sizeof NIGHT);
        p.seen = own[9], p.star = 0x31, p.has_stars = true;
    } else if (own[10] != WHITE && (night || own[9] >= WHITE)) {
        /* The woods: leaves with shadows, and by night a little light on the bark. */
        const uint8_t leaf = night ? own[10] : own[6], shade = leaf & 0x0F;
        if (night) {
            set(p.palette[1], own[7], own[5], own[5] + DARKER);
            p.ramp[1][0] = p.ramp[1][1] = ramp(p.palette[1], 2);
            set(p.palette[2], own[9], own[10], own[11]);
            p.ramp[2][1] = (Ramp){ { 0x0B, leaf, leaf }, 2 };
            p.ramp[2][2] = (Ramp){ { own[11], own[11], own[5] }, 1 };
            if (!has_water && !has_swamp) set(last, 0x0C, 0x0B, leaf);
        } else {
            p.palette[2][0] = own[9] - DARKER;
            p.ramp[2][0] = (Ramp)ONE(p.palette[2][0]);
            p.ramp[1][1] = (Ramp){ { shade, leaf, leaf }, 2 };
            if (own[11] == leaf) p.ramp[2][2] = p.ramp[1][1];
            if (!has_water && !has_swamp) set(last, 0x08, shade, leaf);
        }
    }
    memcpy(p.water, last, 3);
    return p;
}

/* ---- Tiles that are something ---- */

static bool among(uint8_t tile, const uint8_t *list, size_t count) { return memchr(list, tile, count) != NULL; }
#define AMONG(tile, ...) among(tile, (const uint8_t[]){ __VA_ARGS__ }, sizeof((const uint8_t[]){ __VA_ARGS__ }))

static bool is_sky(int row, int col) {
    const uint8_t t = r.tile[row][col];
    return r.slot[row][col] == 2 && (r.kind == KIND_TOWN ? t == 0xA0 : r.kind != KIND_MANSION && r.kind != KIND_CASTLE && AMONG(t, 0x95, 0x89, 0x8A, 0x8B));
}

static bool is_swamp(int row, int col) {
    const uint8_t t = r.tile[row][col];
    return r.slot[row][col] == 3 && ((r.kind == KIND_WOODS && t >= 0xDA && t <= 0xDC) || (r.kind == KIND_MARSH && t >= 0xE0 && t <= 0xE2));
}

static bool is_water(int row, int col) {
    const uint8_t t = r.tile[row][col];
    if (r.slot[row][col] != 3 || r.kind == KIND_CASTLE) return false;
    if (r.kind == KIND_TOWN) return t == 0xDA || t == 0xDB;
    if (r.kind == KIND_MANSION) return t >= 0xDD && t <= 0xE0;
    return (t >= 0x96 && t <= 0x99) || is_swamp(row, col);
}

static bool is_block(int row, int col) {
    const uint8_t t = r.tile[row][col];
    if (r.slot[row][col]) return false;
    return (t >= 0xF6 && t <= 0xF9) || (r.kind == KIND_MANSION && ((t >= 0xD9 && t <= 0xDC) || (t >= 0xFB && t <= 0xFE)));
}

/* Behind a mansion's window it stays black: its frame is on both sides. */
static bool is_opening(int row, int col) {
    if (r.kind != KIND_MANSION) return false;
    for (int left = col - 2; left < col; left++) {
        if (left < 0 || left + 3 >= r.cols) continue;
        const uint8_t *t = r.tile[row] + left;
        if ((t[0] == 0x94 || t[0] == 0xA3) && !t[1] && !t[2] && (t[3] == 0x94 || t[3] == 0xC1)) return true;
    }
    return false;
}

static bool is_window(uint8_t t) {
    return (t >= 0x83 && t <= 0x8D) || AMONG(t, 0x80, 0xCA, 0xCB, 0xDC, 0xDD, 0xD5, 0x94, 0x9A, 0xC7, 0x97, 0xD4, 0x9B, 0x9D, 0xD8, 0xD9, 0xCE, 0xAD);
}

static bool is_town_frame(uint8_t t) {
    return (t >= 0x83 && t <= 0x8D) || (t >= 0xB4 && t <= 0xB9) || AMONG(t, 0x80, 0xBD, 0xBE, 0xCA, 0xCB, 0xDC, 0xDD);
}

/* ---- Painting ---- */

static void read_room(const Rom *rom, const Room *room, int kind, Tiles tiles) {
    r.kind = kind;
    r.cols = room->width * SCREEN_COLS, r.rows = room->height * SCREEN_ROWS + 1;
    r.w = r.cols * TILE, r.h = r.rows * TILE;
    for (int row = 0; row < r.rows; row++)
        for (int col = 0; col < r.cols; col++) {
            int slot;
            r.tile[row][col] = world_tile(rom, room, col, row, &slot);
            r.slot[row][col] = (uint8_t)slot;
            const uint8_t *from = tiles.scene + r.tile[row][col] * 16;
            for (int i = 0; i < TILE * TILE; i++) {
                const int bit = 7 - i % TILE;
                r.value[row * TILE + i / TILE][col * TILE + i % TILE] = (uint8_t)((from[i / TILE] >> bit & 1) | (from[i / TILE + 8] >> bit & 1) << 1);
            }
        }
}

/* Dots and fine lattice are the original's shading: no edges are lit in there. */
static bool is_noisy(int row, int col) {
    enum { CHANGES = 22 };
    int changes = 0;
    for (int y = row * TILE; y < (row + 1) * TILE; y++)
        for (int x = col * TILE; x < (col + 1) * TILE; x++) changes += (x && r.value[y][x - 1]) != (r.value[y][x] != 0);
    return changes >= CHANGES;
}

/* Edges that look up are lit, those that look down are in shadow, and so is what is under a ledge. */
static void find_light(const Paint *p) {
    enum { SHADOW = 10 };
    static uint8_t below[W_MOST]; /* dots since the last ledge */
    memset(below, SHADOW, sizeof below);
    for (int row = 0; row < r.rows; row++)
        for (int col = 0; col < r.cols; col++) {
            const bool noisy = is_noisy(row, col), block = is_block(row, col);
            const int slot = r.slot[row][col];
            const bool darkens = slot && !(slot == 2 && r.kind > KIND_MANSION);
            const bool column = p->bands && !slot && r.tile[row][col] >= 0xB0 && r.tile[row][col] <= 0xB3;
            for (int y = row * TILE; y < (row + 1) * TILE; y++)
                for (int x = col * TILE; x < (col + 1) * TILE; x++) {
                    const bool here = r.value[y][x], up = y && r.value[y - 1][x], down = y + 1 < r.h && r.value[y + 1][x];
                    int light = noisy || !here ? 0 : !up ? 1 : !down ? -1 : 0;
                    if (block) below[x] = 0;
                    else if (below[x] < SHADOW) below[x]++, light -= darkens;
                    if (column && light < 0) light = 0;
                    if (p->bands && slot == 1 && y % 16 > 10) light--;
                    r.light[y][x] = (int8_t)light;
                }
        }
}

static uint8_t tone(const Ramp *ramp, int light) {
    const int least = ramp->at ? 1 : 0;
    int at = ramp->at + light;
    at = at < least ? least : at > 3 ? 3 : at;
    return at ? ramp->color[at - 1] : BLACK;
}

static void color_dots(const Paint *p) {
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            const uint8_t value = r.value[y][x], slot = r.slot[y / TILE][x / TILE], tile = r.tile[y / TILE][x / TILE];
            uint8_t color = value ? tone(&p->ramp[slot][value - 1], r.light[y][x]) : BLACK;
            if (p->frame && slot == 1 && value == 1 && is_town_frame(tile)) color = p->frame;
            r.dot[y][x] = color;
        }
}

static void color_water(const Paint *p) {
    enum { DEEP = 16 };
    for (int col = 0; col < r.cols; col++) {
        int depth = DEEP;
        for (int row = 0; row < r.rows; row++) {
            if (!is_water(row, col)) continue;
            if (!row || !is_water(row - 1, col)) depth = 0;
            for (int y = row * TILE; y < (row + 1) * TILE; y++, depth += depth < DEEP)
                for (int x = col * TILE; x < (col + 1) * TILE; x++) {
                    const int wave = (x + y / 4 * 11) % 32, reach = depth < DEEP ? 19 - depth / 2 : -30;
                    r.dot[y][x] = !depth ? p->water[2] : y % 4 == 1 && wave < reach ? p->water[1] : y % 8 == 5 && wave > 24 && depth < 9 ? p->water[2] : p->water[0];
                }
        }
    }
}

/* From one color to the next in more and more whole lines: a checkerboard would flicker on a television. */
static void color_sky(const Paint *p) {
    enum { SKY_HEIGHT = 112, PEAKS = 88, FIRST_PEAK = 0x76, LAST_PEAK = 0x8F };
    const bool town = r.kind == KIND_TOWN;
    const int height = town ? SCREEN_HEIGHT : SKY_HEIGHT;
    for (int y = 0; y < r.h; y++) {
        const int line = town ? y % SCREEN_HEIGHT : y;
        const double at = (double)line / height * (SKY_STEPS - 1);
        const int step = at > SKY_STEPS - 1 ? SKY_STEPS - 1 : (int)at;
        const double part = at - step;
        const bool next = (part > .3 && line % 8 == 0) || (part > .45 && line % 4 == 0) || (part > .6 && line % 2 == 0) || (part > .78 && line % 4 != 3) || part > .92;
        const uint8_t color = !town && y >= PEAKS ? p->seen : p->sky[step + next < SKY_STEPS ? step + next : SKY_STEPS - 1];
        for (int x = 0; x < r.w; x++) {
            const int row = y / TILE, col = x / TILE;
            const uint8_t tile = r.tile[row][col];
            if (is_sky(row, col)) {
                if (!town || r.value[y][x] == 3) r.dot[y][x] = color;
            } else if (!town && r.slot[row][col] == 2 && tile >= FIRST_PEAK && tile <= LAST_PEAK && r.value[y][x] == 1) r.dot[y][x] = p->seen;
        }
    }
}

static void color_stars(const Paint *p) {
    enum { ROOM_FOR_ONE = 2600 };
    uint32_t random = 4;
    const int h = r.h - TILE, reach = r.kind == KIND_TOWN ? h : h * 2 / 5;
    for (int i = 0; i < r.w * h / ROOM_FOR_ONE; i++) {
        uint32_t n[3];
        for (int j = 0; j < 3; j++) n[j] = (random = random * 1664525u + 1013904223u) >> 12;
        const int x = (int)(n[0] % (unsigned)r.w), y = (int)(n[1] % (unsigned)reach);
        if (is_sky(y / TILE, x / TILE) && r.dot[y][x] == BLACK) r.dot[y][x] = n[2] % 5 < 2 ? p->star : 0x0C;
    }
}

enum { LAMP = 0xD6, LAMP_FOOT = 0xD7 };

/* By day the lamps are cold iron. */
static void color_cold_lamps(const Paint *p) {
    const uint8_t iron[4] = { BLACK, p->palette[0][1], p->palette[0][0], p->palette[0][2] };
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            const uint8_t tile = r.tile[y / TILE][x / TILE];
            if ((tile == LAMP || tile == LAMP_FOOT) && r.slot[y / TILE][x / TILE] == 1) r.dot[y][x] = iron[r.value[y][x]];
        }
}

/* Round light on the walls and the windows' frames; the glass stays dark. */
static void color_lamplight(void) {
    enum { REACH = 60 };
    static const Three WARM = { 0x07, 0x17, 0x27 };
    enum { OUTSIDE, LIT };
    static uint8_t lit[H_MOST][W_MOST];
    static float glow[H_MOST][W_MOST];
    static bool lamp[ROWS_MOST][COLS_MOST];
    memset(lit, OUTSIDE, sizeof lit);
    memset(glow, 0, sizeof glow);
    memset(lamp, 0, sizeof lamp);
    for (int row = 0; row + 2 < r.rows; row++)
        for (int col = 0; col + 1 < r.cols; col++) {
            if (r.tile[row][col] != LAMP || r.tile[row][col + 1] != LAMP || r.tile[row + 1][col] != LAMP_FOOT) continue;
            lamp[row][col] = true;
            const int cx = (col + 1) * TILE, cy = (row + 1) * TILE;
            for (int y = cy > REACH ? cy - REACH : 0; y < r.h && y < cy + REACH; y++)
                for (int x = cx > REACH ? cx - REACH : 0; x < r.w && x < cx + REACH; x++) {
                    const float dx = (float)(x - cx), dy = (float)(y - cy) * 1.15f, g = 1 - sqrtf(dx * dx + dy * dy) / REACH;
                    if (g > glow[y][x]) glow[y][x] = g;
                }
        }
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            const float g = glow[y][x];
            const uint8_t value = r.value[y][x];
            if (g <= .12f || !value || r.slot[y / TILE][x / TILE] != 1) continue;
            const bool near = g > .42f;
            if (!near && y % 2 && g <= .24f && !is_window(r.tile[y / TILE][x / TILE])) continue;
            int step = (value == 2 ? 1 : value == 3 ? 2 : 0) + (r.light[y][x] < 0 ? r.light[y][x] : 0);
            if (step < 0) step = 0;
            r.dot[y][x] = WARM[near ? step : step == 2];
            lit[y][x] = LIT;
        }
    /* Where the edge runs through a tile it is warm inside and plain blue outside, so that it stays round. */
    for (int row = 0; row < r.rows; row++)
        for (int col = 0; col < r.cols; col++) {
            bool warm = false, cold = false;
            for (int i = 0; i < TILE * TILE; i++) {
                const int y = row * TILE + i / TILE, x = col * TILE + i % TILE;
                if (lit[y][x]) warm = true;
                else if (r.dot[y][x] != BLACK) cold = true;
            }
            for (int i = 0; warm && cold && i < TILE * TILE; i++) {
                const int y = row * TILE + i / TILE, x = col * TILE + i % TILE;
                if (!lit[y][x] && r.dot[y][x] != BLACK) r.dot[y][x] = 0x0C;
                if (lit[y][x] && r.dot[y][x] == WARM[2]) r.dot[y][x] = WARM[1];
            }
        }
    for (int row = 0; row < r.rows; row++)
        for (int col = 0; col < r.cols; col++) {
            if (!lamp[row][col]) continue;
            const int cx = (col + 1) * TILE, cy = (row + 1) * TILE;
            for (int y = cy - 2; y < cy + 3; y++)
                r.dot[y][cx - 5] = r.dot[y][cx - 4] = r.dot[y][cx + 3] = r.dot[y][cx + 4] = WARM[2]; /* the flames */
        }
}

static bool brick_line(int x, int y) {
    const int row = y / 8, along = x + row % 2 * 8, brick = along / 16;
    const bool there = (brick * 5 + row * 3) % 11 < 4 || (brick / 2 + row / 2) % 4 == 0;
    return there && (y % 8 == 7 || along % 16 == 15);
}

/* Cracks that repeat every 128 dots. */
static bool rock_line(int x, int y) {
    enum { SIZE = 128 };
    static bool made, line[SIZE][SIZE];
    for (int i = 0; !made && i < SIZE * SIZE; i++) {
        const double q = 3.14159265358979323846 / 64, a = i % SIZE * q, b = i / SIZE * q;
        const double z = sin(a * 2 + 1.7 * sin(b * 2)) + sin(b * 4 + 1.3 * sin(a * 4)) + .6 * sin((i % SIZE + i / SIZE) * q * 6);
        line[i / SIZE][i % SIZE] = fabs(z - .35) < .05 || fabs(z + .9) < .05;
    }
    made = true;
    return line[y % SIZE][x % SIZE];
}

static void color_behind(Void behind, int first_row) {
    enum { FAINT = 0x0C };
    for (int row = first_row; row < r.rows; row++)
        for (int col = 0; col < r.cols; col++) {
            if ((r.kind == KIND_TOWN && r.slot[row][col] == 1) || is_opening(row, col)) continue;
            bool empty = true;
            for (int i = 0; empty && i < TILE * TILE; i++) empty = !r.value[row * TILE + i / TILE][col * TILE + i % TILE];
            for (int i = 0; empty && i < TILE * TILE; i++) {
                const int y = row * TILE + i / TILE, x = col * TILE + i % TILE;
                if (behind == VOID_ROCK ? rock_line(x, y) : brick_line(x, y)) r.dot[y][x] = FAINT;
            }
        }
}

/* How different two colors look: the eye sees green best and blue least. */
static int32_t distance(uint8_t a, uint8_t b) {
    const uint32_t p = nes_color[a], q = nes_color[b];
    const int32_t red = 60 * ((int32_t)(p >> 16) - (int32_t)(q >> 16)), green = 80 * ((int32_t)(p >> 8 & 0xFF) - (int32_t)(q >> 8 & 0xFF)), blue = 45 * ((int32_t)(p & 0xFF) - (int32_t)(q & 0xFF));
    return (red * red + green * green + blue * blue) / 25;
}

/* Every tile gets the palette that fits it best, and the nearest of its colors. */
static void fit_palettes(const Paint *p) {
    static uint8_t nearest[4][64];
    static int32_t off[4][64];
    for (int i = 0; i < 4; i++)
        for (int c = 0; c < 64; c++) {
            nearest[i][c] = BLACK, off[i][c] = distance((uint8_t)c, BLACK);
            for (int j = 0; j < 3; j++) {
                const int32_t d = distance((uint8_t)c, p->palette[i][j]);
                if (d < off[i][c]) off[i][c] = d, nearest[i][c] = p->palette[i][j];
            }
        }
    for (int row = 0; row < r.rows; row++)
        for (int col = 0; col < r.cols; col++) {
            int best = 0;
            int64_t least = INT64_MAX;
            for (int i = 0; i < 4; i++) {
                int64_t sum = 0;
                for (int j = 0; j < TILE * TILE; j++) sum += off[i][r.dot[row * TILE + j / TILE][col * TILE + j % TILE]];
                if (sum < least) least = sum, best = i;
            }
            for (int j = 0; j < TILE * TILE; j++) {
                const int y = row * TILE + j / TILE, x = col * TILE + j % TILE;
                r.packed[y * r.w + x] = (uint8_t)(nearest[best][r.dot[y][x]] | r.value[y][x] << 6);
            }
        }
}

static bool choose(const Rom *rom, int kind, int area, int section, bool night, Paint *p) {
    enum { CAVES = 3, LAST_CAVE = 1, LONG_CAVE = 5, RUINS_AREA = 3, RUINS_SECTION = 2 };
    if (kind == KIND_TOWN) *p = area > CHURCH ? IN_HOUSE : area == CHURCH ? IN_CHURCH : night ? TOWN_NIGHT : town_by_day(area);
    else if (kind == KIND_MANSION) {
        if (area == UNUSED_MANSION) return false;
        *p = area >= FIRST_MANSION ? mansion(area - FIRST_MANSION, false) : night ? FRONT_NIGHT : mansion(area, true);
        bool wet = false;
        for (int row = 0; row < r.rows; row++)
            for (int col = 0; col < r.cols; col++) wet |= is_water(row, col);
        if (wet) set(p->palette[3], p->water[0], p->water[1], p->water[2]);
    } else if (kind == KIND_CASTLE) {
        *p = IN_CASTLE;
        if (section) p->open_rows = 0; /* Dracula's hall */
    }
    else if (kind == KIND_WOODS && ((area == CAVES && section <= LAST_CAVE) || (area == LONG_CAVE && !section))) *p = IN_CAVE;
    else if (kind == KIND_MARSH && area == RUINS_AREA && section == RUINS_SECTION) *p = IN_RUINS;
    else {
        uint8_t own[32];
        world_colors(rom, kind, area, section, night, own);
        bool sky = false, swamp = false, water = false;
        for (int row = 0; row < r.rows; row++)
            for (int col = 0; col < r.cols; col++) sky |= is_sky(row, col), swamp |= is_swamp(row, col), water |= is_water(row, col);
        *p = outdoors(own, night, sky, swamp, water);
    }
    return true;
}

bool scenery_paint(const Rom *rom, const Room *room, int kind, int area, int section, bool night, Scenery *out) {
    static struct { const Rom *rom; int kind, area, section; bool night; Room room; } kept;
    static Paint paint;
    static bool painted;
    if (room->width * SCREEN_COLS > COLS_MOST || room->height * SCREEN_ROWS >= ROWS_MOST) return false;
    if (kept.rom != rom || kept.kind != kind || kept.area != area || kept.section != section || kept.night != night || memcmp(&kept.room, room, sizeof *room)) {
        kept.rom = rom, kept.kind = kind, kept.area = area, kept.section = section, kept.night = night;
        memcpy(&kept.room, room, sizeof *room);
        read_room(rom, room, kind, world_tiles(rom, kind, area));
        painted = choose(rom, kind, area, section, night, &paint);
        if (painted) {
            find_light(&paint);
            color_dots(&paint);
            color_water(&paint);
            if (paint.has_sky) color_sky(&paint);
            if (paint.has_stars) color_stars(&paint);
            if (kind == KIND_TOWN && area < TOWNS && !night) color_cold_lamps(&paint);
            if (paint.has_lamps) color_lamplight();
            if (paint.behind) color_behind(paint.behind, paint.open_rows);
            fit_palettes(&paint);
        }
    }
    *out = (Scenery){ r.w, r.h, r.packed, (const uint8_t (*)[3])paint.palette };
    return painted;
}
