#include "looks.h"

#include "snes.h"

#include <math.h>
#include <string.h>

const char *const look_name[LOOK_COUNT] = { "Original", "True colors", "Darker", "SNES colors" };

/* The letters of the recipes, by their number in the sprites' 16 colors: black, red and white; dark
 * red and two greys, both shared with Simon and the people; then the enemies' two ramps, from dark
 * to light. */
static const char LETTERS[] = ".kRW.rgG.bBP.cCQ";
enum { BLACK_CODE = 1, RAMP = 9, RAMP_2 = 13 };

/* What becomes of one color of the original's, 1 to 3 and 4 for each palette: the letters from dark
 * to light, and how much brighter or darker it is taken. */
typedef struct { uint8_t from; const char *to; double lift; } Tone;
enum { TONES = 6 };
/* whole: how much the light on the whole figure counts beside that on each part, 0 for a half.
 * ink: what black lines inside it turn into where the light is over ink_from. */
typedef struct { Tone tone[TONES]; double whole; char ink; double ink_from; void (*after)(const Figure *f, uint8_t *out); } Recipe;
/* after: what is set by hand at the end, for figures that have only their usual palette.
 * A second recipe without tones is the same as the first. */
typedef struct { uint8_t figure[8]; Recipe look[2]; } Enemy;

static void light_dracula(const Figure *f, uint8_t *out), finish_death(const Figure *f, uint8_t *out), polish_sickle(const Figure *f, uint8_t *out);

static const Enemy ENEMIES[] = {
    /* dracula: silver with red eyes, the same in both looks */
    { { 0x33, 0x34 },
      { { .tone = { { 13, "C", 0 }, { 14, "W", 0 }, { 15, "c", 0 } }, .after = light_dracula },
        { .whole = 0 } } },
    /* death: a black cloak, the same in both looks */
    { { 0x44, 0x45 },
      { { .tone = { { 13, "ccb", 0 }, { 14, "B", 0 }, { 15, "c", 0 } }, .whole = 0.45, .after = finish_death },
        { .whole = 0 } } },
    /* his sickle */
    { { 0xCF, 0xD0, 0xD1, 0xD2 },
      { { .tone = { { 9, "C", 0 }, { 10, "Q", 0 }, { 11, "c", 0 } }, .after = polish_sickle },
        { .whole = 0 } } },
    /* what dracula throws */
    { { 0x7A, 0x7B, 0x7C, 0x7D },
      { { .tone = { { 1, "k", 0 }, { 2, "R", 0 }, { 3, "W", 0 } } },
        { .whole = 0 } } },
    /* the ball he comes from */
    { { 0xE8 },
      { { .tone = { { 1, "k", 0 }, { 2, "R", 0 }, { 3, "W", 0 }, { 5, "R", 0 }, { 6, "W", 0 }, { 7, "R", 0 } } },
        { .whole = 0 } } },
    /* carmilla's mask */
    { { 0xCA },
      { { .tone = { { 13, "ccCC", -0.03 }, { 14, "QW", 0.3 }, { 15, "kkc", -0.12 } }, .whole = 0.8 },
        { .tone = { { 13, "CCQ", -0.03 }, { 14, "QW", 0.3 }, { 15, "c", 0 } }, .whole = 0.8 } } },
    /* tear */
    { { 0xDF },
      { { .tone = { { 2, "R", 0 }, { 3, "W", 0 } } },
        { .whole = 0 } } },
    /* skeleton */
    { { 0x0E, 0x0F },
      { { .tone = { { 13, "cC", 0.05 }, { 14, "CQQ", 0.18 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.55 },
        { .tone = { { 13, "C", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* bubbles */
    { { 0x5C },
      { { .tone = { { 13, "cC", 0 }, { 14, "Q", 0 }, { 15, "k", 0 } } },
        { .tone = { { 13, "C", -0.02 }, { 14, "Q", 0 }, { 15, "c", 0 } } } } },
    /* bone */
    { { 0x37, 0x38, 0x39 },
      { { .tone = { { 13, "cC", 0 }, { 14, "Q", 0.2 }, { 15, "k", 0 } } },
        { .tone = { { 13, "Q", -0.02 }, { 14, "W", 0 }, { 15, "c", 0 } } } } },
    /* knight */
    { { 0x35, 0x36 },
      { { .tone = { { 13, "cCC", -0.02 }, { 14, "CQQ", 0.2 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.58 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* gargoyle */
    { { 0x31, 0x32 },
      { { .tone = { { 9, "bbBB", 0 }, { 10, "BP", 0.3 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.6 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* spider */
    { { 0x2E, 0x2F },
      { { .tone = { { 9, "bBP", 0.05 }, { 10, "CQQ", 0.2 }, { 11, "k", 0 } }, .ink = 'c', .ink_from = 0.6 },
        { .tone = { { 9, "BP", 0 }, { 10, "CQQ", 0.15 }, { 11, "c", 0 } } } } },
    /* web */
    { { 0x48, 0x75, 0x76, 0x77, 0x85 },
      { { .tone = { { 14, "CQ", 0.2 } } },
        { .tone = { { 14, "CQ", 0.2 } } } } },
    /* bat */
    { { 0x12, 0x13, 0x14 },
      { { .tone = { { 1, "k", 0 }, { 2, "R", 0 } } },
        { .whole = 0 } } },
    /* blob */
    { { 0x3C, 0x3D, 0x3E, 0x87, 0x88, 0x89, 0x8A },
      { { .tone = { { 9, "bBB", 0.05 }, { 10, "P", 0.3 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.4 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* rolling rock */
    { { 0x81, 0x82 },
      { { .tone = { { 13, "cCC", 0.05 }, { 14, "QW", 0.2 }, { 15, "kkc", -0.12 } } },
        { .tone = { { 13, "CCQ", -0.02 }, { 14, "QW", 0 }, { 15, "c", 0 } } } } },
    /* fish man */
    { { 0x10, 0x11, 0x67 },
      { { .tone = { { 9, "bBB", 0 }, { 10, "BPP", 0.2 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.56 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* lizard man */
    { { 0x5D, 0x5E },
      { { .tone = { { 9, "bBB", 0 }, { 10, "BPP", 0.2 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.56 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* eyeball */
    { { 0xC6, 0xC7 },
      { { .tone = { { 1, "k", 0 }, { 2, "R", 0 }, { 3, "CQQ", 0.15 } } },
        { .tone = { { 1, "k", 0 }, { 2, "R", 0 }, { 3, "QQW", 0.15 } } } } },
    /* cave bat */
    { { 0xC8, 0xC9 },
      { { .tone = { { 1, "k", 0 }, { 2, "bRR", 0.05 } } },
        { .tone = { { 1, "k", 0 }, { 2, "BRR", 0.05 } } } } },
    /* wolf */
    { { 0x63, 0x64 },
      { { .tone = { { 13, "ccCC", 0.08 }, { 14, "CQ", 0.4 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* werewolf */
    { { 0x65, 0x66 },
      { { .tone = { { 13, "ccCC", 0.05 }, { 14, "CQ", 0.35 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* swamp ghoul */
    { { 0x59, 0x5A, 0x5B },
      { { .tone = { { 13, "ccCC", 0.05 }, { 14, "CQ", 0.35 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* marsh leech */
    { { 0x61, 0x62 },
      { { .tone = { { 1, "k", 0 }, { 2, "rRR", 0 }, { 3, "W", 0 } } },
        { .tone = { { 1, "k", 0 }, { 2, "BRR", 0 }, { 3, "W", 0 } } } } },
    /* bog zombie */
    { { 0x93, 0x94, 0x95, 0x96 },
      { { .tone = { { 13, "cCC", 0.05 }, { 14, "CQ", 0.3 }, { 15, "kkkc", -0.05 } }, .ink = 'c', .ink_from = 0.45 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* skull */
    { { 0x49, 0x4A },
      { { .tone = { { 13, "cC", 0.05 }, { 14, "CQQQ", 0.2 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "C", 0 }, { 14, "QWW", 0.1 }, { 15, "c", 0 } } } } },
    /* mud man */
    { { 0xC0, 0xC1, 0xC2 },
      { { .tone = { { 13, "ccCC", 0.06 }, { 14, "CQ", 0.35 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* flame man */
    { { 0x9D, 0x9E },
      { { .tone = { { 5, "rRR", 0.15 }, { 6, "RWW", 0.3 }, { 7, "r", 0 } } },
        { .whole = 0 } } },
    /* bog leech */
    { { 0x46, 0x47 },
      { { .tone = { { 1, "k", 0 }, { 2, "rRR", 0 }, { 3, "W", 0 } } },
        { .tone = { { 1, "k", 0 }, { 2, "CRR", 0 }, { 3, "W", 0 } } } } },
    /* hand */
    { { 0x8E, 0x8F },
      { { .tone = { { 9, "bBB", 0 }, { 10, "P", 0.3 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.5 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* slime */
    { { 0xC3, 0xC4, 0xC5 },
      { { .tone = { { 9, "bBB", 0.05 }, { 10, "P", 0.3 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.4 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* bone dragon */
    { { 0x56, 0x57 },
      { { .tone = { { 13, "cCC", 0.02 }, { 14, "CQW", 0.2 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* bone dragon's neck */
    { { 0xE2, 0xE3, 0xE4, 0xE5 },
      { { .tone = { { 13, "cC", 0 }, { 14, "CQQ", 0.15 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "C", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* flea man */
    { { 0x4F, 0x50 },
      { { .tone = { { 13, "cC", 0.05 }, { 14, "CQ", 0.3 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.5 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* hunched leaper */
    { { 0x90, 0x91, 0x92 },
      { { .tone = { { 13, "cCC", 0.05 }, { 14, "CQQ", 0.15 }, { 15, "kkkkkc", 0 } }, .ink = 'c', .ink_from = 0.6 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* burning ghost */
    { { 0xE6, 0xE7 },
      { { .tone = { { 9, "bBB", 0.05 }, { 10, "RWPP", 0.12 }, { 11, "kkb", 0 } } },
        { .tone = { { 9, "BP", -0.1 }, { 10, "RW", 0.1 }, { 11, "b", 0 } } } } },
    /* mummy */
    { { 0xBC, 0xBD },
      { { .tone = { { 13, "cC", 0.05 }, { 14, "CQQ", 0.1 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.55 },
        { .tone = { { 13, "C", 0 }, { 14, "QQW", 0.1 }, { 15, "c", 0 } } } } },
    /* winged demon */
    { { 0x97, 0x98, 0x99, 0x9A, 0xED, 0xEE },
      { { .tone = { { 13, "ccCC", 0.02 }, { 14, "CQ", 0.3 }, { 15, "k", 0 } }, .ink = 'c', .ink_from = 0.6 },
        { .tone = { { 13, "CQ", -0.02 }, { 14, "QQW", 0 }, { 15, "c", 0 } } } } },
    /* man-eating plant */
    { { 0xBE, 0xBF },
      { { .tone = { { 1, "k", 0 }, { 2, "rR", 0.1 }, { 3, "W", 0 }, { 9, "bB", 0.1 }, { 10, "BBP", 0.12 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.55 },
        { .tone = { { 1, "k", 0 }, { 2, "rR", 0.1 }, { 3, "W", 0 }, { 9, "B", 0 }, { 10, "BPP", 0.05 }, { 11, "b", 0 } } } } },
    /* night zombie */
    { { 0x3F, 0x40 },
      { { .tone = { { 9, "bbBB", 0.02 }, { 10, "BP", 0.35 }, { 11, "k", 0 } }, .ink = 'b', .ink_from = 0.6 },
        { .tone = { { 9, "BP", -0.02 }, { 10, "PPW", 0 }, { 11, "b", 0 } } } } },
    /* raven */
    { { 0x15, 0x16, 0x17, 0x18 },
      { { .tone = { { 13, "g", 0 }, { 14, "G", 0 }, { 15, "k", 0 } } },
        { .whole = 0 } } },
    /* fireball */
    { { 0x29 },
      { { .tone = { { 5, "R", 0 }, { 6, "W", 0 }, { 7, "r", 0 } } },
        { .whole = 0 } } },
    /* dracula's end */
    { { 0xE9, 0xEA, 0xEB, 0xEC },
      { { .tone = { { 5, "R", 0 }, { 6, "W", 0 }, { 7, "r", 0 } } },
        { .whole = 0 } } },
    /* flash of the slain */
    { { 0x78, 0x79, 0xD3, 0xD4, 0xD5, 0xD6 },
      { { .tone = { { 5, "R", 0 }, { 6, "W", 0 }, { 7, "r", 0 } } },
        { .whole = 0 } } },
};

/* The shades for the main color of an area's palette. Dracula's castle has its own. */
typedef struct { uint8_t main, shade[2][3]; } Ramp;
static const Ramp RAMPS[] = {
    { 0x00, { { 0x00, 0x10, 0x20 }, { 0x0F, 0x00, 0x10 } } }, { 0x03, { { 0x03, 0x10, 0x20 }, { 0x0F, 0x03, 0x10 } } },
    { 0x11, { { 0x01, 0x11, 0x31 }, { 0x0F, 0x01, 0x10 } } }, { 0x12, { { 0x01, 0x12, 0x22 }, { 0x0F, 0x02, 0x12 } } },
    { 0x13, { { 0x03, 0x13, 0x33 }, { 0x0F, 0x03, 0x13 } } }, { 0x14, { { 0x04, 0x14, 0x34 }, { 0x0F, 0x04, 0x14 } } },
    { 0x15, { { 0x05, 0x15, 0x26 }, { 0x0F, 0x05, 0x15 } } }, { 0x16, { { 0x06, 0x16, 0x26 }, { 0x0F, 0x06, 0x16 } } },
    { 0x17, { { 0x07, 0x17, 0x37 }, { 0x0F, 0x07, 0x17 } } }, { 0x18, { { 0x08, 0x18, 0x38 }, { 0x0F, 0x08, 0x18 } } },
    { 0x1A, { { 0x0A, 0x1A, 0x2A }, { 0x0F, 0x0B, 0x1A } } }, { 0x1C, { { 0x0C, 0x1C, 0x2C }, { 0x0F, 0x0C, 0x1C } } },
    { 0x21, { { 0x0C, 0x1C, 0x31 }, { 0x0F, 0x0C, 0x10 } } }, { 0x23, { { 0x03, 0x13, 0x33 }, { 0x0F, 0x03, 0x10 } } },
    { 0x26, { { 0x07, 0x26, 0x36 }, { 0x0F, 0x07, 0x26 } } }, { 0x2A, { { 0x0B, 0x1A, 0x3A }, { 0x0F, 0x0B, 0x19 } } },
    { 0x31, { { 0x0C, 0x1C, 0x31 }, { 0x0F, 0x0C, 0x10 } } }, { 0x33, { { 0x03, 0x13, 0x33 }, { 0x0F, 0x03, 0x10 } } },
};

/* For parts that have another palette than usual, as when it is hit. */
static const Tone OTHERWISE[16] = {
    [1] = { 1, "k", 0 }, [2] = { 2, "R", 0 }, [3] = { 3, "W", 0 }, [5] = { 5, "R", 0 }, [6] = { 6, "W", 0 }, [7] = { 7, "r", 0 },
    [9] = { 9, "B", 0 }, [10] = { 10, "P", 0 }, [11] = { 11, "k", 0 }, [13] = { 13, "C", 0 }, [14] = { 14, "Q", 0 }, [15] = { 15, "k", 0 },
};

static const Enemy *find(uint8_t figure) {
    for (size_t i = 0; figure && i < sizeof ENEMIES / sizeof *ENEMIES; i++)
        for (size_t j = 0; j < sizeof ENEMIES->figure; j++)
            if (ENEMIES[i].figure[j] == figure) return &ENEMIES[i];
    return NULL;
}

bool look_has(uint8_t figure) { return find(figure) != NULL; }

/* The towns and the ferryman's river, where palette 2 belongs to the people. */
static bool has_people(Place at) { return at.kind == KIND_TOWN || (at.kind == KIND_WOODS && (at.area == 6 || at.area == 7) && at.section < 2); }

/* The room where Death waits. Nobody else is in it. */
static bool is_deaths(Place at) { return at.kind == KIND_MANSION && at.area == 9 && at.section == 2; }

static const uint8_t *shades(uint8_t main, Look look) {
    for (size_t i = 0; i < sizeof RAMPS / sizeof *RAMPS; i++)
        if (RAMPS[i].main == main) return RAMPS[i].shade[look - LOOK_TRUE];
    return NULL;
}

bool look_colors(const uint8_t colors[32], Place place, Look look, uint8_t out[16]) {
    static const uint8_t SHARED[8] = { 0, 0x0F, 0x16, 0x20, 0, 0x06, 0x00, 0x10 }, PEOPLE[3] = { 0x07, 0x17, 0x10 }, PALE[2][3] = { { 0x04, 0x10, 0x20 }, { 0x0F, 0x00, 0x10 } };
    memcpy(out, colors + 16, 16);
    if (look != LOOK_TRUE && look != LOOK_DARK) return true;
    memcpy(out, SHARED, sizeof SHARED);
    out[8] = out[12] = 0;
    if (place.kind == KIND_CASTLE) {
        memcpy(out + RAMP, SHARED + 1, 3);
        memcpy(out + RAMP_2, PALE[1], 3);
        return true;
    }
    if (is_deaths(place)) {
        static const uint8_t COLD[3] = { 0x0C, 0x00, 0x10 };
        memcpy(out + RAMP, COLD, 3);
        memcpy(out + RAMP_2, SHARED + 1, 3);
        return true;
    }
    const uint8_t first_main = colors[16 + RAMP] & 0x3F, second_main = colors[16 + RAMP_2] & 0x3F;
    const uint8_t *first = shades(first_main, look), *second = shades(second_main, look);
    if (!first || !second) {
        memcpy(out, colors + 16, 16);
        return false;
    }
    /* One mansion has the same color twice. */
    if (first_main == 0x14 && second_main == 0x14) second = PALE[look - LOOK_TRUE];
    memcpy(out + RAMP, has_people(place) ? PEOPLE : first, 3);
    memcpy(out + RAMP_2, has_people(place) ? first : second, 3);
    return true;
}

static int code(char letter) { return (int)(strchr(LETTERS, letter) - LETTERS); }
/* The original's black in each palette; palette 1 has none. */
static bool is_black(int color) { return color == 1 || color == 11 || color == 15; }
static bool is_highlight(int color) { return (color & 3) == 2; }

/* Which of the tone's letters each dot of its color gets. */
static void shade(const Figure *f, const Tone *tone, const bool *in, const bool *dark, const double *lit, uint8_t *out) {
    static uint8_t step[SIZE], before[SIZE];
    static bool seen[SIZE];
    static int list[SIZE];
    const int last = (int)strlen(tone->to) - 1;
    const bool black = is_black(tone->from);
    if (!last) {
        EACH_DOT(f, i) if (in[i]) out[i] = (uint8_t)code(tone->to[0]);
        return;
    }
    memset(step, 0, sizeof step);
    EACH_DOT(f, i) if (in[i]) {
        double l = lit[i] + tone->lift;
        if (!black) {
            const uint8_t left = f->dot[i - 1], above = f->dot[i - WIDE];
            const bool shines = (is_highlight(left) && left != tone->from) || (is_highlight(above) && above != tone->from);
            l = l + .10 * shines - .12 * (dark[i + 1] || !f->dot[i + 1] || dark[i + WIDE] || !f->dot[i + WIDE]);
        }
        const int s = (int)(l * 1.15 * (last + 1));
        step[i] = (uint8_t)(s < 0 ? 0 : s > last ? last : s);
    }
    /* Specks get one shade. */
    memset(seen, 0, sizeof seen);
    EACH_DOT(f, i) if (in[i] && !seen[i]) {
        const int n = gather(in, seen, i, list);
        if (n > 3) continue;
        int low = last, high = 0, sum = 0;
        for (int j = 0; j < n; j++) {
            const int s = step[list[j]];
            sum += s, low = s < low ? s : low, high = s > high ? s : high;
        }
        const int middle = n == 3 ? sum - low - high : sum / n;
        for (int j = 0; j < n; j++) step[list[j]] = (uint8_t)(black ? 0 : is_highlight(tone->from) ? last : middle);
    }
    /* No dot stays alone in its shade: it takes the middle of those beside it. */
    for (int t = 0; t < 2 * (last + 1); t++) {
        const int s = t % (last + 1);
        memcpy(before, step, sizeof step);
        EACH_DOT(f, i) if (in[i] && before[i] == s) {
            int n = 0, same = 0, sum = 0;
            for (int j = 0; j < SIDES; j++) {
                const int at = i + NEXT[j];
                if (in[at]) n++, sum += before[at], same += before[at] == s;
            }
            if (same || n < 2) continue;
            const int whole = sum / n, rest = 2 * (sum % n) - n;
            step[i] = (uint8_t)(whole + (rest > 0 || (rest == 0 && whole & 1))); /* a half goes to the even one */
        }
    }
    EACH_DOT(f, i) if (in[i]) out[i] = (uint8_t)code(tone->to[step[i]]);
}

/* Light on Dracula from the right: on his shoulder, his chest and the edge of his cloak, with folds
 * in the black below. x counts from the left of his narrow figure; the other one has 8 dots more on
 * each side. */
static void light_dracula(const Figure *f, uint8_t *out) {
    static const struct { int top, bottom, from, to, bow; } FOLDS[] = { { 29, 31, 52, 86, 2 }, { 34, 33, 56, 80, 1 }, { 22, 21, 60, 88, 0 } };
    enum { NARROW = 48, GREY = 13, BLACK = 15 };
    EACH_DOT(f, i) {
        const int x = i % WIDE - 1 - (f->w - NARROW) / 2, y = i / WIDE - 1;
        if (f->dot[i] == GREY) {
            const bool chest = y >= 22 && y < 43 && x >= 24 && x < 36 && x + y / 3 >= 36;
            const bool shoulder = y < 20 && x > 32 && !f->dot[i - WIDE];
            const bool edge = y > 44 && x > 24 && !f->dot[i + 1];
            if (chest || shoulder || edge) out[i] = (uint8_t)code('Q');
        }
        if (f->dot[i] != BLACK) continue;
        if ((y == 13 && (x == 21 || x == 22)) || (y == 12 && x == 22)) out[i] = (uint8_t)code('R'); /* his eyes */
        bool deep = true;
        for (int j = 0; j < AROUND; j++) deep &= f->dot[i + NEXT[j]] == BLACK;
        for (size_t j = 0; deep && j < sizeof FOLDS / sizeof *FOLDS; j++) {
            if (y < FOLDS[j].from || y >= FOLDS[j].to) continue;
            const double down = (double)(y - FOLDS[j].from) / (FOLDS[j].to - FOLDS[j].from);
            if (x == (int)nearbyint(FOLDS[j].top + (FOLDS[j].bottom - FOLDS[j].top) * down + FOLDS[j].bow * sin(down * 3.14159265358979323846))) out[i] = (uint8_t)code('C');
        }
    }
}

/* The steel of Death's sickle in his hands, its red pole, his skull and his eye. */
static void finish_death(const Figure *f, uint8_t *out) {
    enum { DARK = 13, LIGHT = 14 };
    EACH_DOT(f, i) {
        const DeathPart p = death_part(f, i);
        const bool light = f->dot[i] == LIGHT, dark = f->dot[i] == DARK;
        if ((p.skull || p.blade) && light) out[i] = (uint8_t)code('Q');
        if (p.pole && light) out[i] = (uint8_t)code('P');
        if (p.eye || ((p.blade || p.pole) && dark)) out[i] = (uint8_t)code('C');
    }
}

/* The blade of the sickle he throws keeps its white, with light grey along the red edge. The thin
 * parts are its handle, in dark grey. */
static void polish_sickle(const Figure *f, uint8_t *out) {
    enum { RED = 9, WHITE = 10 };
    static bool white[SIZE], red[SIZE], wide[SIZE];
    memset(white, 0, sizeof white);
    memset(red, 0, sizeof red);
    memset(wide, 0, sizeof wide);
    EACH_DOT(f, i) white[i] = f->dot[i] == WHITE, red[i] = f->dot[i] == RED;
    EACH_DOT(f, i) wide[i] = white[i] && ((white[i - 1] && white[i + 1]) || (white[i - WIDE] && white[i + WIDE]) || count_beside(white, i, AROUND) >= 4);
    EACH_DOT(f, i) {
        if (!white[i]) continue;
        const bool blade = wide[i] || count_beside(wide, i, SIDES);
        if (!blade) out[i] = (uint8_t)code('B');
        else if (count_beside(red, i, SIDES)) out[i] = (uint8_t)code('P');
    }
}

static void paint(const Figure *f, const Recipe *usual, uint8_t *out) {
    static bool all[SIZE], dark[SIZE], body[SIZE], in[16][SIZE];
    static double whole[SIZE], inner[SIZE], own[SIZE], lit[SIZE], part[SIZE];
    Recipe recipe = *usual;
    bool here[16] = { false }, known = true;
    memset(in, 0, sizeof in);
    memset(all, 0, sizeof all);
    memset(dark, 0, sizeof dark);
    memset(body, 0, sizeof body);
    memset(own, 0, sizeof own);
    EACH_DOT(f, i) if (f->dot[i]) here[f->dot[i]] = all[i] = in[f->dot[i]][i] = true;
    Tone tone[16];
    for (int c = 1; c < 16; c++) {
        tone[c] = OTHERWISE[c];
        bool found = false;
        for (int i = 0; i < TONES; i++)
            if (recipe.tone[i].to && recipe.tone[i].from == c) tone[c] = recipe.tone[i], found = true;
        known &= found || !here[c];
    }
    if (!known) recipe.whole = 0, recipe.ink = 0;
    const double share = recipe.whole > 0 ? recipe.whole : .5;
    EACH_DOT(f, i) if (all[i]) {
        const int c = f->dot[i];
        dark[i] = is_black(c) || strspn(tone[c].to, "k") == strlen(tone[c].to);
        body[i] = !dark[i];
    }
    light_shape(f, all, whole);
    light_shape(f, body, inner);
    for (int c = 1; c < 16; c++) {
        if (!here[c]) continue;
        light_shape(f, in[c], part);
        EACH_DOT(f, i) if (in[c][i]) own[i] = part[i];
    }
    EACH_DOT(f, i) lit[i] = share * whole[i] + (1 - share) * (.5 * own[i] + .5 * (body[i] ? inner[i] : own[i]));
    for (int c = 1; c < 16; c++)
        if (here[c]) shade(f, &tone[c], in[c], dark, lit, out);
    if (recipe.after && known) recipe.after(f, out);
    if (!recipe.ink) return;
    EACH_DOT(f, i)
        if (dark[i] && out[i] == BLACK_CODE && lit[i] > recipe.ink_from && count_beside(all, i, AROUND) == AROUND && count_beside(body, i, SIDES) >= 2) out[i] = (uint8_t)code(recipe.ink);
}

static SnesWay snes_way(uint8_t figure) {
    switch (figure) {
    case 0x33: case 0x34: return SNES_DRACULA;
    case 0x44: case 0x45: return SNES_DEATH;
    case 0xCF: case 0xD0: case 0xD1: case 0xD2: return SNES_SCYTHE;
    case 0x7A: case 0x7B: case 0x7C: case 0x7D: return SNES_SICKLE; /* what Dracula throws */
    case 0x9D: case 0x9E: case 0x29: case 0xE9: case 0xEA: case 0xEB: case 0xEC: case 0x78: case 0x79: case 0xD3: case 0xD4: case 0xD5: case 0xD6: return SNES_FIRE;
    case 0xBC: case 0xBD: return SNES_MUMMY;
    default: return SNES_PLAIN;
    }
}

/* What the hand has set, for the SNES's colors. */
static void find_made(const Figure *f, const Enemy *enemy, SnesWay way, uint8_t *out) {
    static uint8_t letter[SIZE];
    paint(f, &enemy->look[0], letter);
    EACH_DOT(f, i) switch (LETTERS[f->dot[i] ? letter[i] : 0]) {
    case 'c': out[i] = MADE_DARK; break;
    case 'R': out[i] = MADE_RED; break;
    case 'C': out[i] = way == SNES_DRACULA ? MADE_GREY : MADE_RED; break;
    case 'B': out[i] = MADE_GREY; break;
    case 'P': out[i] = MADE_LIGHT; break;
    case 'Q': out[i] = way == SNES_DRACULA ? MADE_LIGHT : MADE_WHITE; break;
    case 'W': out[i] = MADE_WHITE; break;
    default: out[i] = MADE_NOTHING;
    }
}

/* Painting takes a moment, so the last ones are kept. The dots are letters of the recipes, or the SNES's colors. */
typedef struct { Tiles tiles; uint8_t figure, blink, look; bool used; uint8_t left, top; uint8_t colors[16]; Dot dot[SIZE]; } Painted;
enum { KEPT = 96 };

/* NULL if it is too large. */
static const Painted *painted(Tiles tiles, const uint8_t colors[32], const Enemy *enemy, uint8_t figure, uint8_t blink, Look look, const FigurePart *part, int parts) {
    static Painted kept[KEPT];
    static int next;
    static Figure f;
    for (int i = 0; i < KEPT; i++) {
        const Painted *k = &kept[i];
        if (k->used && k->figure == figure && k->blink == blink && k->look == look && k->tiles.scene == tiles.scene && k->tiles.sprites == tiles.sprites && (look != LOOK_SNES || !memcmp(k->colors, colors + 16, sizeof k->colors))) return k;
    }
    int left = 127, top = 127, right = -128, bottom = -128;
    for (int i = 0; i < parts; i++) {
        const int x = (int8_t)part[i].x, y = (int8_t)part[i].y;
        left = x < left ? x : left, top = y < top ? y : top;
        right = x + 8 > right ? x + 8 : right, bottom = y + 16 > bottom ? y + 16 : bottom;
    }
    if (!parts || right - left > MOST_W || bottom - top > MOST_H) return NULL;
    f = (Figure){ .w = right - left, .h = bottom - top };
    for (int i = parts - 1; i >= 0; i--)
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 8; x++) {
                const int c = picture_sprite_dot(tiles, part[i], x, y);
                if (c) f.dot[((int8_t)part[i].y - top + y + 1) * WIDE + (int8_t)part[i].x - left + x + 1] = (uint8_t)(c + (part[i].flags & 3) * 4);
            }
    Painted *k = &kept[next];
    next = (next + 1) % KEPT;
    *k = (Painted){ .tiles = tiles, .figure = figure, .blink = blink, .look = (uint8_t)look, .used = true, .left = (uint8_t)left, .top = (uint8_t)top };
    static uint8_t set[SIZE];
    if (look == LOOK_SNES) {
        memcpy(k->colors, colors + 16, sizeof k->colors);
        const SnesWay way = snes_way(figure);
        if (way == SNES_DRACULA || way == SNES_SCYTHE) find_made(&f, enemy, way, set);
        snes_paint(&f, way, k->colors, set, k->dot);
        return k;
    }
    const Recipe *own = &enemy->look[look - LOOK_TRUE];
    paint(&f, own->tone[0].to ? own : &enemy->look[0], set);
    EACH_DOT(&f, i) k->dot[i] = set[i];
    return k;
}

void look_figure(Picture *out, const Rom *rom, Tiles tiles, const uint8_t colors[32], Place place, Look look, uint8_t figure, bool right, int blink, int x, int y) {
    FigurePart part[FIGURE_MOST];
    uint8_t mine[16];
    const Enemy *enemy = look > LOOK_ORIGINAL && look < LOOK_COUNT ? find(figure) : NULL;
    const Painted *k = NULL;
    int parts = 0;
    if (enemy && (look == LOOK_SNES || look_colors(colors, place, look, mine))) {
        parts = figure_parts(rom, figure, blink, part);
        k = painted(tiles, colors, enemy, figure, blink & 3, look, part, parts);
    }
    if (!k) {
        picture_figure(out, rom, tiles, colors, figure, right, blink, x, y);
        return;
    }
    /* Where palette 2 is the people's, the first ramp is in 3 and the greys everyone shares stand in
     * for the second. */
    if (look != LOOK_SNES && has_people(place)) {
        static const uint8_t GREYS[3] = { 0x00, 0x10, 0x10 };
        memcpy(mine + RAMP, mine + RAMP_2, 3);
        memcpy(mine + RAMP_2, GREYS, 3);
    }
    /* Sprite by sprite, because each one wraps around at the picture's edge by itself. */
    for (int i = parts - 1; i >= 0; i--) {
        const FigurePart at = figure_part_at(out, part[i], right, x, y);
        const Dot *from = k->dot + ((uint8_t)(part[i].y - k->top) + 1) * WIDE + (uint8_t)(part[i].x - k->left) + 1;
        for (int row = 0; row < 16 && at.y + 1 + row < VIEW_H; row++)
            for (int col = 0; col < 8 && at.x + col < VIEW_W; col++) {
                const int in = right ? 7 - col : col;
                if (at.x + col >= 0 && picture_sprite_dot(tiles, part[i], in, row)) out->dot[at.y + 1 + row][at.x + col] = look == LOOK_SNES ? from[row * WIDE + in] : mine[from[row * WIDE + in]];
            }
    }
}
