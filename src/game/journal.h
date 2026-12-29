/* The clues he heard and the hidden books he found, by subject; by the switch "journal". The menu shows them. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "rom.h"

struct Game;

/* Only bytes, as it is saved like this. There is room for more notes and subjects. */
enum { JOURNAL_NOTES = 64, JOURNAL_SUBJECTS = 32, JOURNAL_SIZE = JOURNAL_NOTES / 8 + JOURNAL_SUBJECTS + 1 };
typedef struct {
    uint8_t heard[JOURNAL_NOTES / 8];  /* a bit for each note */
    uint8_t subject[JOURNAL_SUBJECTS]; /* in the order in which he learned of them */
    uint8_t count;
} Journal;

typedef struct {
    const char *subject;   /* 16 signs at most */
    uint8_t notes, books;  /* how many notes he has on it, and how many of those are from books */
    bool done;             /* he has what it is about */
    bool clash;            /* a false one and a true one are among them */
} JournalEntry;

/* Capitals and single spaces, for 4 lines of 24. */
typedef struct {
    char who[24], text[160];
    bool book;
} JournalNote;

/* Someone or something begins to say this text. */
void journal_hear(struct Game *game, uint8_t text);

/* For a saved game: a note may have been about another subject when it was written. */
void journal_mend(struct Game *game);

/* The subjects are from 0 to journal_count() - 1, a subject's notes from 0 to its notes - 1, books last. */
int journal_count(const struct Game *game);
JournalEntry journal_entry(const struct Game *game, int subject);
JournalNote journal_note(const struct Game *game, const Rom *rom, int subject, int note);

/* For tests: the note with this text, and who has it and where. False after the last one. */
typedef struct { uint8_t text, kind, area, who; } JournalSource;
bool journal_source(int i, JournalSource *out);
