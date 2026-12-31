#include "atlas.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "letters.h"

enum { FIRST_HOUSE = 7, FIRST_MANSION = 6, CELL = 8 };
enum { BLUE = 0x11, RED = 0x15, WHITE = 0x20, GRAY = 0x10 };
typedef enum { MAP_WORLD, MAP_MANSION } Map;

/* A section of the original's. Its place on the map is in screens, from the first town's corner or the mansion's own.
 * Edges are those of each screen, row by row: left, right, up and down. A space is open, | is a wall and o a gap in one.
 * Points are for screens where nobody can be. Veros and Dabi's path touch in the original but not here (see WAYS), and
 * the far shore, which has no place of its own, lies under the ferry. */
typedef struct {
    uint8_t kind, area, section, map;
    int8_t x, y;
    uint8_t w, h;
    const char *name, *edges;
} Section;
static const Section SECTIONS[] = {
    { 0, 0, 0, MAP_WORLD, 0, 0, 4, 2, "JOVA", "o |o  ||  || o|o| o|  ||  || |o|" },
    { 0, 1, 0, MAP_WORLD, 16, 1, 4, 1, "VEROS", "o ||  ||  || o||" },
    { 0, 2, 0, MAP_WORLD, 34, -1, 4, 2, "ALJIBA", "| ||  ||  || o|oo ||  ||  || |o|" },
    { 0, 3, 0, MAP_WORLD, -12, -2, 4, 3, "ALDRA", "o ||  ||  || ||o| |o  ||  || |oo| o|  ||  || oo|" },
    { 0, 4, 0, MAP_WORLD, -22, -4, 4, 3, "ONDOL", "o ||  ||  || ||o| |o  ||  || |oo| o|  ||  || oo|" },
    { 0, 5, 0, MAP_WORLD, 66, -2, 4, 1, "DOINA", "o ||  ||  || o||" },
    { 0, 6, 0, MAP_WORLD, 78, -1, 4, 1, "YOMI", "o ||  ||  || o||" },
    { 1, 0, 0, MAP_WORLD, 46, -1, 1, 1, "LARUBA'S MANSION", "oo||" },
    { 1, 1, 0, MAP_WORLD, 18, 0, 1, 1, "BERKELEY MANSION", "oo||" },
    { 1, 2, 0, MAP_WORLD, 37, 2, 1, 1, "ROVER MANSION", "o|||" },
    { 1, 3, 0, MAP_WORLD, -8, 3, 1, 1, "BRAHM'S MANSION", "oo||" },
    { 1, 4, 0, MAP_WORLD, 61, -2, 1, 1, "BATHORY MANSION", "oo||" },
    { 2, 0, 0, MAP_WORLD, 4, 0, 4, 1, "JOVA WOODS", "o ||  ||  || o||" },
    { 2, 0, 1, MAP_WORLD, 8, 0, 4, 1, "SOUTH BRIDGE", "o ||  ||  || o||" },
    { 2, 0, 2, MAP_WORLD, 12, 0, 2, 1, "VEROS WOODS", "o || o||" },
    { 2, 0, 3, MAP_WORLD, 14, 0, 2, 2, "VEROS WOODS", "o |o o||| o| o||" },
    { 2, 1, 0, MAP_WORLD, 16, 0, 2, 1, "VEROS WOODS", "o || o||" },
    { 2, 2, 0, MAP_WORLD, 32, 0, 2, 1, "ALJIBA WOODS", "o || o||" },
    { 2, 3, 0, MAP_WORLD, 24, 0, 2, 2, "DABI'S PATH", "o |o o||o o| |||" },
    { 2, 3, 1, MAP_WORLD, 26, 0, 2, 1, "DABI'S PATH", "o || o||" },
    { 2, 3, 2, MAP_WORLD, 28, 0, 2, 1, "ALJIBA WOODS", "o || o||" },
    { 2, 3, 3, MAP_WORLD, 30, 0, 2, 2, "ALJIBA WOODS", "o |o o||| o| o||" },
    { 2, 4, 0, MAP_WORLD, 19, 0, 3, 1, "DENIS WOODS", "o ||  || o||" },
    { 2, 4, 1, MAP_WORLD, 22, 0, 2, 1, "DENIS WOODS", "o || o||" },
    { 2, 5, 0, MAP_WORLD, 32, 1, 4, 1, "YUBA LAKE", "o ||  ||  || o||" },
    { 2, 5, 1, MAP_WORLD, 36, 1, 1, 2, "YUBA LAKE", "o||o|oo|" },
    { 2, 6, 0, MAP_WORLD, -7, 3, 2, 1, "FAR SHORE", "o || |||" },
    { 2, 7, 0, MAP_WORLD, -8, 0, 2, 1, "DEAD RIVER", "o || o||" },
    { 2, 7, 1, MAP_WORLD, -6, 0, 2, 1, "DEAD RIVER", "o || o||" },
    { 2, 7, 2, MAP_WORLD, -4, 0, 4, 1, "BELASCO MARSH", "o ||  ||  || o||" },
    { 2, 8, 0, MAP_WORLD, 70, -2, 4, 1, "NORTH BRIDGE", "o ||  ||  || o||" },
    { 2, 8, 1, MAP_WORLD, 74, -2, 2, 1, "DORA WOODS", "o || o||" },
    { 2, 8, 2, MAP_WORLD, 76, -2, 2, 2, "DORA WOODS", "o |o o||| o| o||" },
    { 2, 9, 0, MAP_WORLD, 78, -2, 2, 1, "DORA WOODS", "o || o||" },
    { 2, 9, 1, MAP_WORLD, 80, -2, 4, 1, "EAST BRIDGE", "o ||  ||  || o||" },
    { 2, 9, 2, MAP_WORLD, 84, -2, 4, 1, "DORA WOODS", "o ||  ||  || |||" },
    { 3, 0, 0, MAP_WORLD, 38, -1, 4, 1, "CAMILLA CEMETERY", "o ||  ||  || o||" },
    { 3, 0, 1, MAP_WORLD, 42, -1, 4, 1, "JOMA MARSH", "o ||  ||  || o||" },
    { 3, 1, 0, MAP_WORLD, -20, -1, 4, 1, "STRIGOI GRAVEYARD", "| ||  ||  || o||" },
    { 3, 2, 0, MAP_WORLD, -16, -2, 2, 2, "SADAM WOODS", "o || o|oo || |o|" },
    { 3, 2, 1, MAP_WORLD, -14, -2, 2, 1, "SADAM WOODS", "o || o||" },
    { 3, 3, 0, MAP_WORLD, 47, -1, 4, 1, "JOMA MARSH", "o ||  ||  || o||" },
    { 3, 3, 1, MAP_WORLD, 51, -1, 4, 1, "DEBIOUS WOODS", "o ||  ||  || o||" },
    { 3, 3, 2, MAP_WORLD, 55, -3, 4, 3, "UTA LOWER ROAD", "| |o  |o  |o ||o| oo  oo  oo oo|o o|  o|  o| o||" },
    { 3, 3, 3, MAP_WORLD, 59, -2, 1, 2, "UTA LAKE", "oo|oo|o|" },
    { 3, 3, 4, MAP_WORLD, 60, -2, 1, 1, "UTA LAKE", "oo||" },
    { 3, 4, 0, MAP_WORLD, -18, -2, 2, 1, "SADAM WOODS", "o || o||" },
    { 4, 0, 0, MAP_WORLD, -16, 3, 4, 1, "FAR SHORE", "| ||  ||  || o||" },
    { 4, 0, 1, MAP_WORLD, -12, 3, 4, 1, "FAR SHORE", "o ||  ||  || o||" },
    { 4, 1, 1, MAP_WORLD, -26, -4, 4, 1, "DEBORAH CLIFF", "| ||  ||  || o||" },
    { 4, 2, 0, MAP_WORLD, 62, -2, 4, 1, "WICKED DITCH", "o ||  ||  || o||" },
    { 4, 3, 0, MAP_WORLD, 82, -1, 4, 1, "VRAD GRAVEYARD", "o ||  ||  || o||" },
    { 4, 3, 1, MAP_WORLD, 86, -1, 4, 1, "WEST BRIDGE", "o ||  ||  || o||" },
    { 5, 0, 0, MAP_WORLD, 90, -1, 4, 4, "CASTLEVANIA", "o ||  ||  || ||o............||oo........| |o |o|........| o| o||" },
    { 5, 0, 1, MAP_WORLD, 94, 2, 1, 1, "CASTLEVANIA", "o|||" },
    { 1, 6, 0, MAP_MANSION, 0, 1, 4, 2, "LARUBA'S MANSION", "| |o  ||  |   |oo o|  ||   | |o|" },
    { 1, 6, 1, MAP_MANSION, 4, 0, 3, 4, "LARUBA'S MANSION", "| |o  || ||o |o ....||o ||  ....||  |  |  || o |" },
    { 1, 6, 2, MAP_MANSION, 7, 3, 1, 1, "LARUBA'S MANSION", "oo||" },
    { 1, 6, 3, MAP_MANSION, 8, 3, 1, 1, "LARUBA'S MANSION", "o|||" },
    { 1, 7, 0, MAP_MANSION, 0, 0, 4, 3, "BERKELEY MANSION", "| |o  ||  ||  ||| o   |  || ....o  |   |   |  ||" },
    { 1, 7, 1, MAP_MANSION, 4, 0, 4, 3, "BERKELEY MANSION", "  ||  |o |||........| oo o| o|||  ||  o|   | |||" },
    { 1, 8, 0, MAP_MANSION, 0, 0, 3, 3, "ROVER MANSION", "o |   |  || |  o     |  o o|   |   |" },
    { 1, 8, 1, MAP_MANSION, 3, 0, 4, 3, "ROVER MANSION", "........| |o o||....| |o oo|o|||  ||  o|  || |||" },
    { 1, 9, 0, MAP_MANSION, 0, 0, 3, 4, "BRAHM'S MANSION", "|o|oo || o| |oo o|| |o  |o oo| o||  o o| |o||o |" },
    { 1, 9, 1, MAP_MANSION, 3, 0, 1, 4, "BRAHM'S MANSION", "o||oo|o|....oo||" },
    { 1, 9, 2, MAP_MANSION, 4, 3, 1, 1, "BRAHM'S MANSION", "oo||" },
    { 1, 9, 3, MAP_MANSION, 5, 3, 1, 1, "BRAHM'S MANSION", "o|||" },
    { 1, 10, 0, MAP_MANSION, 0, 0, 4, 3, "BATHORY MANSION", "| ||  ||  || o||....|||o........o || oo|o ||  ||" },
    { 1, 10, 1, MAP_MANSION, 4, 0, 4, 4, "BATHORY MANSION", "o||o............| o| o||o || ||o ||o........||o|| o| o||o|||...." },
};
enum { SECTION_COUNT = sizeof SECTIONS / sizeof *SECTIONS };

typedef struct { uint8_t kind, area, section; int x, y; } Spot; /* where he is; x and y are screens of the room */

static int within(int value, int least, int most) { return value < least ? least : value > most ? most : value; }

static Spot spot_of(const Game *g) {
    enum { ROW = SCREEN_HEIGHT };
    /* From a house he sees the town, at its door. */
    if (g->kind == KIND_TOWN && g->area >= FIRST_HOUSE) return (Spot){ KIND_TOWN, g->door.area, 0, (g->door.view_x + g->door.x) / SCREEN_WIDTH, (g->door.view_y + within(g->door.y - SCENE_TOP, 0, ROW - 1)) / ROW };
    return (Spot){ g->kind, g->area, g->section & 0x7F, (g->view_x + g->simon.x) / SCREEN_WIDTH, (g->view_y + within(g->simon.y - SCENE_TOP, 0, ROW - 1)) / ROW };
}

static int find(int kind, int area, int section) {
    for (int i = 0; i < SECTION_COUNT; i++)
        if (SECTIONS[i].kind == kind && SECTIONS[i].area == area && SECTIONS[i].section == section) return i;
    return -1;
}

static int bit_of(int number, int x, int y) {
    int bit = y * SECTIONS[number].w + x;
    for (int i = 0; i < number; i++) bit += SECTIONS[i].w * SECTIONS[i].h;
    return bit;
}

/* -1: nowhere on a map. */
static int here(const Game *g, Spot *spot) {
    *spot = spot_of(g);
    const int number = find(spot->kind, spot->area, spot->section);
    if (number < 0) return -1;
    spot->x = within(spot->x, 0, SECTIONS[number].w - 1);
    spot->y = within(spot->y, 0, SECTIONS[number].h - 1);
    return number;
}

void atlas_see(Game *g) {
    Spot spot;
    const int number = here(g, &spot);
    if (number < 0) return;
    const int bit = bit_of(number, spot.x, spot.y);
    g->seen.bits[bit / 8] |= (uint8_t)(1 << bit % 8);
}

static const char *edges_of(const Section *s, int x, int y) { return s->edges + (y * s->w + x) * 4; }

static bool seen(const Game *g, int number, int x, int y) {
    const int bit = bit_of(number, x, y);
    return *edges_of(&SECTIONS[number], x, y) != '.' && g->seen.bits[bit / 8] >> bit % 8 & 1;
}

static bool known(const Game *g, int number) {
    for (int y = 0; y < SECTIONS[number].h; y++)
        for (int x = 0; x < SECTIONS[number].w; x++)
            if (seen(g, number, x, y)) return true;
    return false;
}

const char *atlas_name(int kind, int area, int section) {
    const int number = find(kind, area, section);
    return number < 0 ? "" : SECTIONS[number].name;
}

/* ---- the cursor ---- */

static bool in_world(const Game *g, int number) { return SECTIONS[number].map == MAP_WORLD && known(g, number); }

void atlas_open(Game *g) {
    Spot spot;
    const int number = here(g, &spot);
    g->menu.place = (uint8_t)(number < 0 ? 0 : number);
}

bool atlas_move(Game *g, int right, int down) {
    const Section *from = &SECTIONS[g->menu.place];
    int best = -1, least = 0;
    if (from->map != MAP_WORLD) return false;
    for (int i = 0; i < SECTION_COUNT; i++) {
        const Section *s = &SECTIONS[i];
        if (i == g->menu.place || !in_world(g, i)) continue;
        /* From middle to middle, in halves of a screen. What lies aside counts double. */
        const int dx = 2 * (s->x - from->x) + s->w - from->w, dy = 2 * (s->y - from->y) + s->h - from->h;
        const int on = dx * right + dy * down, aside = abs(right ? dy : dx);
        if (on <= 0 || aside > on * 2 || (best >= 0 && on + aside * 2 >= least)) continue;
        best = i;
        least = on + aside * 2;
    }
    if (best >= 0) g->menu.place = (uint8_t)best;
    return best >= 0;
}

/* ---- the picture ---- */

typedef struct { const Sheet *sheet; int left, cols, x, y; } View; /* a part of the map, and where it is in the picture */
enum { TOP_ROW = -5, SPAN = 26, VIEW_X = 24, VIEW_Y = 64 };

static bool in_view(const View *v, int x) { return x >= v->left && x < v->left + v->cols; }

static void put(const View *v, int x, int y, uint8_t color) {
    x -= v->left * CELL;
    if (x >= 0 && x < v->cols * CELL) put_dot(v->sheet->out, v->x + x, v->y + y, color);
}

static void draw_cell(const View *v, int x, int y, const char *edges, uint8_t color) {
    x *= CELL, y *= CELL;
    for (int j = 0; j < CELL; j++)
        for (int i = 0; i < CELL; i++) {
            const char edge[4] = { i == 0 ? edges[0] : ' ', i == CELL - 1 ? edges[1] : ' ', j == 0 ? edges[2] : ' ', j == CELL - 1 ? edges[3] : ' ' };
            bool wall = false;
            for (int e = 0; e < 4; e++) {
                const int along = e < 2 ? j : i;
                wall |= edge[e] == '|' || (edge[e] == 'o' && along != CELL / 2 - 1 && along != CELL / 2);
            }
            put(v, x + i, y + j, wall ? WHITE : color);
        }
}

static bool blinks(const Game *g) { return (g->clock >> 3) % 4 < 3; }

static void draw_section(const View *v, const Game *g, int number) {
    const Section *s = &SECTIONS[number];
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++)
            if (seen(g, number, x, y)) draw_cell(v, s->x + x, s->y + y, edges_of(s, x, y), s->kind == KIND_TOWN ? RED : BLUE);
}

static void draw_him(const View *v, const Game *g, int number, Spot spot) {
    if (number < 0 || !blinks(g)) return;
    for (int j = 2; j < 6; j++)
        for (int i = 2; i < 6; i++) put(v, (SECTIONS[number].x + spot.x) * CELL + i, (SECTIONS[number].y + spot.y) * CELL + j, WHITE);
}

/* In dots. */
typedef struct { int16_t x, y; } Point;
typedef struct { uint8_t from[3], to[3]; Point point[2]; } Way;
/* Dotted: Veros leads straight to Dabi's path, but the way above is longer. Then the ferry, and the whirlwind, whose
 * two ends are too far from each other for a line: each has a piece of it, and a name. */
static const Way WAYS[] = {
    { { KIND_TOWN, 1, 0 }, { KIND_WOODS, 3, 0 }, { { 160, 12 }, { 192, 12 } } },
    { { KIND_WOODS, 7, 1 }, { KIND_WOODS, 6, 0 }, { { -44, 8 }, { -44, 24 } } },
    { { KIND_LATER_WOODS, 1, 1 }, { KIND_MANSION, 4, 0 }, { { -204, -24 }, { -204, -8 } } },
    { { KIND_LATER_WOODS, 1, 1 }, { KIND_MANSION, 4, 0 }, { { 492, -8 }, { 492, 8 } } },
};
enum { TO_THE_MANSION = 2, TO_X = -27, TO_Y = -1, FROM_X = 61, FROM_Y = 1 };

static bool way_known(const Game *g, const Way *w) { return known(g, find(w->from[0], w->from[1], w->from[2])) && known(g, find(w->to[0], w->to[1], w->to[2])); }

static void draw_way(const View *v, const Way *w) {
    for (int y = w->point[0].y; y <= w->point[1].y; y++)
        for (int x = w->point[0].x; x <= w->point[1].x; x++) {
            const bool end = w->point[0].x == w->point[1].x ? y == w->point[1].y : x == w->point[1].x;
            if (!end && !((x + y) & 2)) put(v, x, y, WHITE);
        }
}

/* In the middle over column x. */
static void draw_words(const View *v, const char *words, int x, int y) {
    const int length = (int)strlen(words);
    for (int i = 0; i < length; i++) {
        const int at = x - length / 2 + i;
        if (in_view(v, at)) put_sign(v->sheet, sign_of(words[i]), v->x + (at - v->left) * CELL, v->y + y * CELL, WHITE);
    }
}

/* At a mansion's door: an arrow, and where it leads. Over the door, or under it where something is above. */
static void draw_label(const View *v, const Section *s) {
    static const char *const UP[7] = { "...11...", "..1111..", ".111111.", "11111111", "...11...", "...11...", "...11..." };
    static const char MANSION[] = " MANSION";
    enum { ROVER = 2, BRAHM = 3 };
    const bool under = s->area == ROVER || s->area == BRAHM;
    char to[24];
    snprintf(to, sizeof to, "TO %.*s", (int)(strlen(s->name) - strlen(MANSION)), s->name);
    draw_words(v, to, s->x, under ? s->y + 2 : s->y - 3);
    draw_words(v, MANSION + 1, s->x, under ? s->y + 3 : s->y - 2);
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < CELL; i++)
            if (UP[j][i] == '1') put(v, s->x * CELL + i, (under ? s->y + 1 : s->y - 1) * CELL + j, WHITE);
}

static bool is_door(const Section *s) { return s->map == MAP_WORLD && s->kind == KIND_MANSION; }

/* Around the place at the cursor. */
static void draw_corners(const View *v, const Section *s) {
    const int x = s->x * CELL - 2, y = s->y * CELL - 2, w = s->w * CELL + 3, h = s->h * CELL + 3;
    for (int k = 0; k < 3; k++)
        for (int c = 0; c < 4; c++) {
            const int cx = c & 1 ? x + w : x, cy = c & 2 ? y + h : y, dx = c & 1 ? -k : k, dy = c & 2 ? -k : k;
            put(v, cx + dx, cy, WHITE);
            put(v, cx, cy + dy, WHITE);
        }
}

/* So that the place at the cursor is in the middle, but no more than a column of nothing shows. */
static View world_view(const Sheet *sheet, const Game *g, bool *more_left, bool *more_right) {
    enum { LABEL = 5 };
    const Section *at = &SECTIONS[g->menu.place];
    int low = at->x, high = at->x;
    for (int i = 0; i < SECTION_COUNT; i++) {
        const Section *s = &SECTIONS[i];
        if (!in_world(g, i)) continue;
        const int from = is_door(s) ? s->x - LABEL : s->x, to = is_door(s) ? s->x + LABEL : s->x + s->w - 1;
        if (from < low) low = from;
        if (to > high) high = to;
    }
    if (way_known(g, &WAYS[TO_THE_MANSION]) && TO_X - LABEL < low) low = TO_X - LABEL;
    low--, high++;
    const int all = high - low + 1;
    int left = low - (SPAN - all) / 2;
    if (all > SPAN) left = within(at->x + at->w / 2 - SPAN / 2, low, high + 1 - SPAN);
    *more_left = all > SPAN && left > low;
    *more_right = all > SPAN && left + SPAN <= high;
    return (View){ sheet, left, SPAN, VIEW_X, VIEW_Y - TOP_ROW * CELL };
}

static void draw_world(const Sheet *s, const Game *g) {
    static const char *const RIGHT[7] = { "1.......", "11......", "111.....", "1111....", "111.....", "11......", "1......." };
    static const char *const LEFT[7] = { "...1....", "..11....", ".111....", "1111....", ".111....", "..11....", "...1...." };
    static const uint8_t red[4] = { RED, RED, RED, RED };
    enum { ARROW_Y = 104, KEY_Y = 184 };
    bool more_left, more_right;
    Spot spot;
    const int number = here(g, &spot);
    const View v = world_view(s, g, &more_left, &more_right);
    for (size_t i = 0; i < sizeof WAYS / sizeof *WAYS; i++)
        if (way_known(g, &WAYS[i])) draw_way(&v, &WAYS[i]);
    if (way_known(g, &WAYS[TO_THE_MANSION])) {
        draw_words(&v, "TO BATHORY", TO_X, TO_Y);
        draw_words(&v, "MANSION", TO_X, TO_Y + 1);
        draw_words(&v, "FROM DEBORAH", FROM_X, FROM_Y);
        draw_words(&v, "CLIFF", FROM_X, FROM_Y + 1);
    }
    for (int i = 0; i < SECTION_COUNT; i++)
        if (in_world(g, i)) draw_section(&v, g, i);
    for (int i = 0; i < SECTION_COUNT; i++)
        if (in_world(g, i) && is_door(&SECTIONS[i])) draw_label(&v, &SECTIONS[i]);
    draw_him(&v, g, number, spot);
    draw_corners(&v, &SECTIONS[g->menu.place]);
    if (more_right && blinks(g)) put_art(s, RIGHT, 7, 234, ARROW_Y, red);
    if (more_left && blinks(g)) put_art(s, LEFT, 7, 18, ARROW_Y, red);
    const View key = { s, 0, SPAN, 0, 0 };
    draw_cell(&key, 4, KEY_Y / CELL, "||||", RED);
    put_text(s, "TOWN", 48, KEY_Y, GRAY);
    for (int i = 0; i < 24; i++)
        if (i % 4 < 2) put_dot(s->out, 104 + i, KEY_Y + 3, WHITE);
    put_text(s, "CONNECTED", 136, KEY_Y, GRAY);
}

static void draw_mansion(const Sheet *s, const Game *g, int area) {
    enum { MIDDLE_X = 128, MIDDLE_Y = 120 };
    int w = 0, h = 0;
    Spot spot;
    for (int i = 0; i < SECTION_COUNT; i++) {
        const Section *part = &SECTIONS[i];
        if (part->map != MAP_MANSION || part->area != area) continue;
        if (part->x + part->w > w) w = part->x + part->w;
        if (part->y + part->h > h) h = part->y + part->h;
    }
    const View v = { s, 0, w, MIDDLE_X - w / 2 * CELL, MIDDLE_Y - h / 2 * CELL };
    for (int i = 0; i < SECTION_COUNT; i++)
        if (SECTIONS[i].map == MAP_MANSION && SECTIONS[i].area == area) draw_section(&v, g, i);
    const int number = here(g, &spot);
    draw_him(&v, g, number, spot);
}

bool atlas_draw(const Sheet *s, const Game *g) {
    enum { NAME_X = 32, NAME_Y = 40 };
    const Section *at = &SECTIONS[g->menu.place];
    put_text(s, at->name, NAME_X, NAME_Y, WHITE);
    if (at->map == MAP_MANSION) draw_mansion(s, g, at->area);
    else draw_world(s, g);
    return at->map == MAP_WORLD;
}

/* ---- for the checks ---- */

bool atlas_fits(const Rom *rom) {
    int bits = 0;
    for (int i = 0; i < SECTION_COUNT; i++) {
        const Section *s = &SECTIONS[i];
        const unsigned area = world_area(rom, s->kind, s->area);
        const Room room = world_room(rom, s->kind, area, s->section);
        if (s->section > world_last_section(rom, area) || room.width != s->w || room.height != s->h || strlen(s->edges) != (size_t)(s->w * s->h * 4)) return false;
        bits += s->w * s->h;
    }
    return bits <= SEEN_BYTES * 8;
}

bool atlas_knows(const Game *g) {
    Spot spot;
    const int number = here(g, &spot);
    return number >= 0 && *edges_of(&SECTIONS[number], spot.x, spot.y) != '.';
}
