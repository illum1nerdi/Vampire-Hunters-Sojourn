#include "journal.h"

#include <stdio.h>
#include <string.h>

#include "dialog.h"
#include "game.h"
#include "goods.h"

typedef enum { CLIFF, WHITE, FERRY, GARLIC, BAG, MARSH, TRADER, WHIP, CROSS, FLAME, RIB, EYEBALL, NAIL, DIAMOND, LAKE, WALL, STAKE, RIDDLE, CURSE, CAMILLA, FRIENDS, CHURCH } Subject;
static const char *const SUBJECTS[] = {
    [CLIFF] = "DEBORAH CLIFF", [WHITE] = "WHITE CRYSTAL", [FERRY] = "THE DEAD RIVER", [GARLIC] = "GARLIC", [BAG] = "THE SILK BAG",
    [MARSH] = "THE MARSH", [TRADER] = "HIDDEN TRADERS", [WHIP] = "THE WHIP", [CROSS] = "THE CROSS", [FLAME] = "THE FLAME",
    [RIB] = "DRACULA'S RIB", [EYEBALL] = "THE EYEBALL", [NAIL] = "DRACULA'S NAIL", [DIAMOND] = "THE DIAMOND", [LAKE] = "THE LAKE",
    [WALL] = "HOLY WATER", [STAKE] = "THE STAKE", [RIDDLE] = "THE RIDDLE", [CURSE] = "THE CURSE", [CAMILLA] = "DEATH'S KNIFE",
    [FRIENDS] = "TWO FRIENDS", [CHURCH] = "THE CHURCH",
};
/* No note is about the curse any more, but it keeps its place for the saved games. */
enum { SUBJECT_COUNT = sizeof SUBJECTS / sizeof *SUBJECTS };

/* Where a note is from: a town by its area, or a mansion. */
enum { JOVA, VEROS, ALJIBA, ALDRA, ONDOL, DOINA, HOUSE = 11, LAST_HOUSE = 13, LARUBA = 6, BERKELEY, ROVER, BRAHM, BODLEY };
static const char *const TOWNS[] = { "JOVA", "VEROS", "ALJIBA", "ALDRA", "ONDOL", "DOINA" };
static const char *const MANSIONS[] = { "LARUBA", "BERKELEY", "ROVER", "BRAHM", "BODLEY" };

/* A saved game knows a note and a subject by their places here, so new ones go to the end.
 * People come before books. */
typedef struct { uint8_t text, subject, kind, area, who; bool lie; } Note;
static const Note NOTES[] = {
    { 0x5D, CLIFF, KIND_TOWN, ALDRA, ACTOR_WOMAN, true },
    { 0x38, WHITE, KIND_TOWN, JOVA, ACTOR_ELDER, false },
    { 0x44, FERRY, KIND_TOWN, JOVA, ACTOR_WALKER, true },
    { 0x60, GARLIC, KIND_TOWN, ALJIBA, ACTOR_WALKER, false },
    { 0x66, BAG, KIND_TOWN, ALDRA, ACTOR_WOMAN, false },
    { 0x5B, MARSH, KIND_TOWN, ALJIBA, ACTOR_ELDER, false },
    { 0x4C, TRADER, KIND_TOWN, JOVA, ACTOR_ELDER, false },
    { 0x3F, WHIP, KIND_TOWN, ONDOL, ACTOR_ELDER, false },
    { 0x6A, CROSS, KIND_TOWN, DOINA, ACTOR_ELDER, false },
    { 0x4D, FLAME, KIND_TOWN, JOVA, ACTOR_WALKER, true },
    { 0x40, RIB, KIND_TOWN, VEROS, ACTOR_WALKER, false },
    { 0x45, DIAMOND, KIND_TOWN, ONDOL, ACTOR_WALKER, true },
    { 0x41, WALL, KIND_TOWN, JOVA, ACTOR_ELDER, false },
    { 0x3E, RIDDLE, KIND_TOWN, JOVA, ACTOR_ELDER, false },
    { 0x4E, RIDDLE, KIND_TOWN, JOVA, ACTOR_FOLLOWER, false },
    { 0x4F, RIDDLE, KIND_TOWN, VEROS, ACTOR_WOMAN, false },
    { 0x50, RIDDLE, KIND_TOWN, VEROS, ACTOR_ELDER, false },
    { 0x67, RIDDLE, KIND_TOWN, ALJIBA, ACTOR_WALKER, false },
    { 0x69, RIDDLE, KIND_TOWN, ALJIBA, ACTOR_ELDER, false },
    { 0x68, RIDDLE, KIND_TOWN, ALDRA, ACTOR_WOMAN, false },
    { 0x58, FERRY, KIND_TOWN, ALJIBA, ACTOR_WOMAN, false },
    { 0x39, FRIENDS, KIND_TOWN, VEROS, ACTOR_ELDER, false },
    { 0x3D, FRIENDS, KIND_TOWN, JOVA, ACTOR_ELDER, false },
    { 0x57, CHURCH, KIND_TOWN, ALJIBA, ACTOR_WALKER, true },
    { 0x48, CHURCH, KIND_TOWN, VEROS, ACTOR_WALKER, false },
    { 0x59, EYEBALL, KIND_TOWN, LAST_HOUSE, ACTOR_SITTER, false },
    { 0x42, WHITE, KIND_TOWN, HOUSE, ACTOR_BOOK, false },
    { 0x5C, DIAMOND, KIND_TOWN, LAST_HOUSE, ACTOR_BOOK, false },
    { 0x1E, STAKE, KIND_MANSION, BERKELEY, ACTOR_BOOK, false },
    { 0x1F, FERRY, KIND_MANSION, BERKELEY, ACTOR_BOOK, false },
    { 0x20, FLAME, KIND_MANSION, BERKELEY, ACTOR_BOOK, false },
    { 0x21, GARLIC, KIND_MANSION, ROVER, ACTOR_BOOK, false },
    { 0x22, FERRY, KIND_MANSION, ROVER, ACTOR_BOOK, false },
    { 0x23, BAG, KIND_MANSION, BRAHM, ACTOR_BOOK, false },
    { 0x24, CLIFF, KIND_MANSION, BRAHM, ACTOR_BOOK, false },
    { 0x25, MARSH, KIND_MANSION, BODLEY, ACTOR_BOOK, false },
    { 0x0D, LAKE, KIND_WOODS, 3, ACTOR_BOOK, false },
    { 0x11, CAMILLA, KIND_MARSH, 3, ACTOR_BOOK, false },
    { 0x14, NAIL, KIND_LATER_WOODS, 1, ACTOR_BOOK, false },
};
enum { NOTE_COUNT = sizeof NOTES / sizeof *NOTES };
_Static_assert((int)NOTE_COUNT <= (int)JOURNAL_NOTES && (int)SUBJECT_COUNT <= (int)JOURNAL_SUBJECTS, "the journal is too small");
_Static_assert(sizeof(Journal) == JOURNAL_SIZE, "it is saved as it is");

static bool heard(const Journal *j, int note) { return j->heard[note / 8] >> note % 8 & 1; }

void journal_hear(Game *g, uint8_t text) {
    enum { SHOWS_FOR = 120 };
    Journal *j = &g->journal;
    if (!change_on(g, CHANGE_JOURNAL)) return;
    for (int i = 0; i < NOTE_COUNT; i++) {
        if (NOTES[i].text != text || heard(j, i)) continue;
        j->heard[i / 8] |= (uint8_t)(1 << i % 8);
        g->clue_shows = SHOWS_FOR;
        for (int k = 0; k < j->count; k++)
            if (j->subject[k] == NOTES[i].subject) return;
        j->subject[j->count++] = NOTES[i].subject;
        return;
    }
}

void journal_mend(Game *g) {
    Journal *j = &g->journal;
    uint8_t old[JOURNAL_SUBJECTS], count = j->count < JOURNAL_SUBJECTS ? j->count : JOURNAL_SUBJECTS;
    bool has_note[SUBJECT_COUNT] = { false };
    for (int i = 0; i < NOTE_COUNT; i++) has_note[NOTES[i].subject] |= heard(j, i);
    memcpy(old, j->subject, sizeof old);
    memset(j->subject, 0, sizeof j->subject);
    j->count = 0;
    /* First those that it has, in their order, then what is missing. */
    for (int i = 0; i < count + SUBJECT_COUNT; i++) {
        const int subject = i < count ? old[i] : i - count;
        if (subject >= SUBJECT_COUNT || !has_note[subject]) continue;
        has_note[subject] = false;
        j->subject[j->count++] = (uint8_t)subject;
    }
}

int journal_count(const Game *g) { return g->journal.count; }

static bool has(const Game *g, Relic part) { return g->relics >> (part - 1) & 1; }

static bool is_done(const Game *g, int subject) {
    switch (subject) {
    case CLIFF: case NAIL: return has(g, RELIC_NAIL); /* the whirlwind goes to the nail's mansion */
    case WHITE: return g->relics & HAS_CRYSTAL;
    case FERRY: case EYEBALL: return has(g, RELIC_EYE); /* and the ferry to the eyeball's */
    case LAKE: return has(g, RELIC_HEART);
    case RIB: return has(g, RELIC_RIB);
    case GARLIC: return g->weapons & HAS_SILVER_KNIFE;
    case BAG: return g->things & HAS_SILK_BAG;
    case WHIP: return g->whip == WHIP_FLAME;
    case CROSS: return g->things & HAS_SILVER_CROSS;
    case CAMILLA: return g->weapons & HAS_GOLDEN_KNIFE;
    case FLAME: return g->weapons & HAS_FLAME;
    case DIAMOND: return g->weapons & HAS_DIAMOND;
    case WALL: return g->weapons & HAS_HOLY_WATER;
    default: return false;
    }
}

JournalEntry journal_entry(const Game *g, int at) {
    const int subject = g->journal.subject[at];
    JournalEntry e = { .subject = SUBJECTS[subject], .done = is_done(g, subject) };
    bool lie = false, truth = false;
    for (int i = 0; i < NOTE_COUNT; i++) {
        if (NOTES[i].subject != subject || !heard(&g->journal, i)) continue;
        e.notes++;
        e.books += NOTES[i].who == ACTOR_BOOK;
        lie |= NOTES[i].lie;
        truth |= !NOTES[i].lie;
    }
    e.clash = lie && truth;
    return e;
}

static const char *place_of(const Note *n) {
    if (n->kind == KIND_TOWN) return n->area < sizeof TOWNS / sizeof *TOWNS ? TOWNS[n->area] : NULL;
    return n->kind == KIND_MANSION ? MANSIONS[n->area - LARUBA] : NULL;
}

JournalNote journal_note(const Game *g, const Rom *rom, int at, int note) {
    JournalNote out = { .book = false };
    for (int i = 0; i < NOTE_COUNT; i++) {
        const Note *n = &NOTES[i];
        if (n->subject != g->journal.subject[at] || !heard(&g->journal, i) || note--) continue;
        const char *place = place_of(n);
        snprintf(out.who, sizeof out.who, "%s%s%s", dialog_name(n->kind, n->who), place ? ", " : "", place ? place : "");
        dialog_words(g, rom, n->text, out.text, sizeof out.text);
        out.book = n->who == ACTOR_BOOK;
        break;
    }
    return out;
}

bool journal_source(int i, JournalSource *out) {
    if (i >= NOTE_COUNT) return false;
    *out = (JournalSource){ NOTES[i].text, NOTES[i].kind, NOTES[i].area, NOTES[i].who };
    return true;
}
