#include "save.h"

#include <string.h>

#include "game.h"

/* Four letters, the version, all that is in it, and a sum over the rest. */
enum { MARK = 4, HEAD = MARK + 1, SUM = 4, VERSION = 1 };
static const uint8_t NAME[MARK] = { 'V', 'H', 'S', 'J' };

/* The same list serves to write and to read, so that the two can't differ. */
typedef struct { uint8_t *at; bool reads; } Stream;

static void bytes(Stream *s, void *what, size_t size) {
    if (s->reads) memcpy(what, s->at, size);
    else memcpy(s->at, what, size);
    s->at += size;
}

static void byte(Stream *s, uint8_t *v) { bytes(s, v, 1); }

static void flag(Stream *s, bool *v) {
    uint8_t b = *v;
    byte(s, &b);
    *v = b;
}

static void word(Stream *s, uint16_t *v) {
    uint8_t low = (uint8_t)*v, high = (uint8_t)(*v >> 8);
    byte(s, &low), byte(s, &high);
    *v = (uint16_t)(high << 8 | low);
}

/* In another version this list may change; then the older files need a list of their own. */
static void all(Stream *s, Game *g) {
    byte(s, &g->back.kind), byte(s, &g->back.area), byte(s, &g->back.section);
    word(s, &g->back.view_x), word(s, &g->back.view_y), byte(s, &g->back.x), byte(s, &g->back.y);
    word(s, &g->door.view_x), word(s, &g->door.view_y), byte(s, &g->door.x), byte(s, &g->door.y), byte(s, &g->door.area);
    byte(s, &g->day), byte(s, &g->hour), byte(s, &g->minute), byte(s, &g->minute_wait), flag(s, &g->night);
    byte(s, &g->level), word(s, &g->experience), byte(s, &g->health), byte(s, &g->health_most), byte(s, &g->lives), word(s, &g->hearts);
    byte(s, &g->whip), byte(s, &g->weapon), byte(s, &g->relic), byte(s, &g->laurels), byte(s, &g->garlic);
    byte(s, &g->weapons), byte(s, &g->relics), byte(s, &g->things);
    bytes(s, &g->seen, sizeof g->seen);
    bytes(s, &g->journal, sizeof g->journal);
}

static uint32_t sum(const uint8_t *data, size_t size) {
    uint32_t v = 2166136261u;
    for (size_t i = 0; i < size; i++) v = (v ^ data[i]) * 16777619u;
    return v;
}

size_t save_write(const Game *g, uint8_t out[SAVE_MOST]) {
    Game copy = *g;
    Stream s = { out + HEAD, false };
    memcpy(out, NAME, MARK);
    out[MARK] = VERSION;
    all(&s, &copy);
    const size_t size = (size_t)(s.at - out);
    const uint32_t v = sum(out, size);
    for (int i = 0; i < SUM; i++) out[size + (size_t)i] = (uint8_t)(v >> i * 8);
    return size + SUM;
}

static bool sensible(const Game *g) {
    enum { AREAS = 32, LEVELS = 7, HEALTH_MOST = 96 };
    return g->back.kind <= KIND_CASTLE && g->back.area < AREAS && g->level < LEVELS && g->whip < WHIP_COUNT && g->weapon < WEAPON_COUNT && g->relic < RELIC_COUNT
        && g->hour < 24 && g->minute < 60 && g->lives && g->health && g->health <= g->health_most && g->health_most <= HEALTH_MOST;
}

static bool unpack(Game *g, const uint8_t *data, size_t size) {
    uint8_t right[SAVE_MOST];
    const size_t whole = save_write(g, right); /* they are all equally long */
    if (size != whole || memcmp(data, NAME, MARK) || data[MARK] != VERSION) return false;
    memcpy(right, data, size);
    uint32_t v = 0;
    for (int i = 0; i < SUM; i++) v |= (uint32_t)data[size - SUM + (size_t)i] << i * 8;
    if (v != sum(data, size - SUM)) return false;
    Stream s = { right + HEAD, true };
    all(&s, g);
    return sensible(g);
}

bool save_read(Game *g, const uint8_t *data, size_t size) {
    Game new = *g;
    game_start_anew(&new);
    if (!unpack(&new, data, size)) return false;
    journal_mend(&new);
    game_resume(&new);
    game_sound(&new, SOUND_STOP);
    *g = new;
    return true;
}

Slot save_slot(const uint8_t *data, size_t size) {
    enum { FIRST_HOUSE = 7 };
    static Game g;
    if (!size) return (Slot){ .state = SLOT_EMPTY };
    if (!unpack(&g, data, size)) return (Slot){ .state = SLOT_BROKEN };
    const bool house = g.back.kind == KIND_TOWN && g.back.area >= FIRST_HOUSE;
    return (Slot){ SLOT_FULL, g.back.kind, house ? g.door.area : g.back.area, house ? 0 : g.back.section & 0x7F, g.level, g.day, g.hour, g.minute, g.relics };
}
