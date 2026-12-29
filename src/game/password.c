#include "password.h"

#include "game.h"

/* Ten bytes, cut into 16 parts of 5 bits. The first 14 parts are mixed with one of 16 rows of
 * numbers from the ROM, and then something is added to them. The last byte says both. */
enum { LEVEL, DAY, HERBS, RELICS, THINGS, WEAPONS, WHIP, SUM_HIGH, SUM_LOW, MIXED_BY, BYTES };
enum { MIXED = 14, HERBS_MOST = 8 };

static uint8_t mix(const Rom *rom, int row, int i) {
    enum { BANK = 4, ROWS = 0xB228, ROWS_EUROPE = 0xB21A };
    return rom_byte(rom, BANK, rom_word(rom, BANK, (rom->pal ? ROWS_EUROPE : ROWS) + (unsigned)row * 2) + (unsigned)i);
}

static unsigned sum(const uint8_t b[BYTES]) {
    unsigned all = 0;
    for (int i = 0; i < SUM_HIGH; i++) all += b[i];
    return all;
}

/* The day is written in decimal digits, as in the original. */
static uint8_t digits(int v) { return (uint8_t)(v / 10 % 10 << 4 | v % 10); }

void password_make(const Game *g, const Rom *rom, uint8_t signs[PASSWORD_SIGNS]) {
    static const uint8_t added[8] = { 0, 1, 2, 3, 4, 1, 2, 3 };
    const int laurels = g->laurels < HERBS_MOST ? g->laurels : HERBS_MOST, garlic = g->garlic < HERBS_MOST ? g->garlic : HERBS_MOST;
    const int row = g->clock & 15, add = added[g->clock & 7];
    uint8_t b[BYTES] = { g->level, digits(g->day), (uint8_t)(garlic << 4 | laurels), g->relics, g->things, g->weapons, g->whip };
    b[SUM_HIGH] = (uint8_t)(sum(b) >> 8);
    b[SUM_LOW] = (uint8_t)sum(b);
    b[MIXED_BY] = (uint8_t)(add << 4 | row);
    for (int i = 0; i < PASSWORD_SIGNS; i++) {
        const int bit = i * 5, two = b[bit / 8] << 8 | (bit / 8 + 1 < BYTES ? b[bit / 8 + 1] : 0);
        signs[i] = (uint8_t)(two >> (11 - bit % 8) & 31);
        if (i < MIXED) signs[i] = (uint8_t)((signs[i] ^ mix(rom, row, i)) + add);
    }
}

bool password_read(Game *g, const Rom *rom, const uint8_t signs[PASSWORD_SIGNS]) {
    enum { LEVELS = 7, RELICS_END = 0x80, THINGS_END = 0x10, WEAPONS_END = 0x80, WHIPS = 5 };
    const uint8_t by = (uint8_t)(signs[14] << 5 | (signs[15] & 31));
    uint8_t b[BYTES] = { 0 };
    for (int i = 0; i < PASSWORD_SIGNS; i++) {
        const uint8_t part = (i < MIXED ? (uint8_t)(signs[i] - (by >> 4)) ^ mix(rom, by & 15, i) : signs[i]) & 31;
        const int bit = i * 5, two = part << (11 - bit % 8);
        b[bit / 8] |= (uint8_t)(two >> 8);
        if (bit / 8 + 1 < BYTES) b[bit / 8 + 1] |= (uint8_t)two;
    }
    const uint8_t laurels = b[HERBS] & 15, garlic = b[HERBS] >> 4;
    if ((unsigned)(b[SUM_HIGH] << 8 | b[SUM_LOW]) != sum(b) || b[LEVEL] >= LEVELS || b[RELICS] >= RELICS_END || b[THINGS] >= THINGS_END || b[WEAPONS] >= WEAPONS_END
        || b[WHIP] >= WHIPS || (b[DAY] & 15) > 9 || b[DAY] >> 4 > 9 || laurels > HERBS_MOST || garlic > HERBS_MOST) return false;
    g->level = b[LEVEL];
    g->day = (uint8_t)((b[DAY] >> 4) * 10 + (b[DAY] & 15));
    g->laurels = laurels;
    g->garlic = garlic;
    g->relics = b[RELICS];
    g->things = b[THINGS];
    g->weapons = b[WEAPONS];
    g->whip = b[WHIP];
    return true;
}
