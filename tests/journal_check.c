/* Checks the journal: that each of its notes is said by the one and at the place it names, that every text fits
 * the page, and that notes come once, by subject, and only with the switch on.
 *
 * usage: journal_check ROM [FOLDER]     writes a picture there; with "list" for it, prints all notes */
#include <stdio.h>
#include <string.h>

#include "game/dialog.h"
#include "game/render.h"
#include "platform/romfile.h"
#include "numbers.h"

static Rom rom;
static Game game;
static Picture frame;
static int bad;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%02X)\n", what, (unsigned)number);
}

/* The lists of who is in each section are in the ROM: across, up, type and text. */
static bool is_there(JournalSource s) {
    enum { BANK = 1, HIDDEN = 0x80, LAST = 0xFF, MOST = 60 };
    const int sections = world_last_section(&rom, world_area(&rom, s.kind, s.area));
    for (int section = 0; section <= sections; section++) {
        game_start(&game, &rom);
        game_enter(&game, s.kind, s.area, section);
        for (int i = 0; i < 300 && (game.mode != MODE_PLAY || game.dark); i++) game_step(&game, &rom, 0);
        unsigned at = game.who;
        for (int i = 0; i < MOST && rom_byte(&rom, BANK, at) != LAST; i++, at += 4)
            if ((rom_byte(&rom, BANK, at + 2) & ~HIDDEN) == s.who && rom_byte(&rom, BANK, at + 3) == s.text) return true;
    }
    return false;
}

static bool fits(const char *text) {
    enum { WIDE = 24, LINES = 4 };
    int lines = 1, col = 0;
    while (*text) {
        const int length = (int)strcspn(text, " ");
        if (length > WIDE) return false;
        if (col && col + 1 + length > WIDE) lines++, col = 0;
        col += length + !!col;
        text += length + !!text[length];
    }
    return lines <= LINES;
}

static void begin(bool on) {
    game_start(&game, &rom);
    for (int i = 0; i < 600 && (game.mode != MODE_PLAY || game.dark); i++) game_step(&game, &rom, 0);
    change_set(&game, CHANGE_BOX, true);
    change_set(&game, CHANGE_JOURNAL, on);
    change_set(&game, CHANGE_WORDS, true);
}

static void hear(uint8_t text, uint8_t who) {
    game_step(&game, &rom, 0);
    box_open(&game.box, BOX_TALK, text, 0);
    game.box.who = who;
    game.near_someone = 2;
    game_step(&game, &rom, BUTTON_WHIP);
    game_step(&game, &rom, 0);
    game_step(&game, &rom, BUTTON_JUMP);
    check(game.mode == MODE_PLAY, "the talk doesn't end", text);
}

int main(int argc, char **argv) {
    const char *error = NULL, *folder = argc > 2 ? argv[2] : NULL;
    const bool list = folder && !strcmp(folder, "list");
    JournalSource s;
    int count = 0, notes = 0;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    for (; journal_source(count, &s); count++) {
        check(is_there(s), "nobody says this there", s.text);
        for (int i = 0; i < count; i++) {
            JournalSource other;
            journal_source(i, &other);
            check(other.text != s.text, "a text is there twice", s.text);
        }
    }
    begin(false);
    hear(0x38, ACTOR_ELDER);
    check(!journal_count(&game) && !game.clue_shows, "it notes something though it is off", 0);
    begin(true);
    hear(0x47, ACTOR_ELDER);
    check(!journal_count(&game), "chatter is noted", 0x47);
    for (int i = 0; journal_source(i, &s); i++) {
        hear(s.text, s.who);
        check(game.clue_shows, "no sign for a new clue", s.text);
        if (!i && folder && !list) {
            char path[512];
            snprintf(path, sizeof path, "%s/clue.bin", folder);
            render_game(&game, &rom, &frame);
            FILE *file = fopen(path, "wb");
            if (file) fwrite(picture_numbers(&frame), 1, NUMBERS, file), fclose(file);
        }
        const Journal before = game.journal;
        game.clue_shows = 0;
        hear(s.text, s.who);
        check(!game.clue_shows && !memcmp(&before, &game.journal, sizeof before), "a clue is noted twice", s.text);
    }
    for (int i = 0; i < journal_count(&game); i++) {
        const JournalEntry e = journal_entry(&game, i);
        check(strlen(e.subject) <= 16, "a subject is too long", i);
        check(!e.done, "a new player is done with it", i);
        if (list) printf("%s%s\n", e.subject, e.clash ? " (they disagree)" : "");
        for (int n = 0; n < e.notes; n++, notes++) {
            const JournalNote note = journal_note(&game, &rom, i, n);
            check(note.book == (n >= e.notes - e.books), "books aren't last", i);
            check(*note.who && strlen(note.who) <= 20 && *note.text && fits(note.text), "a note doesn't fit", i);
            if (list) printf("    %s: %s\n", note.who, note.text);
        }
        check(e.notes, "a subject is empty", i);
    }
    check(notes == count, "notes are missing", count - notes);
    /* The notes from before some of them moved to another subject. */
    const Journal all = game.journal;
    journal_mend(&game);
    check(!memcmp(&all, &game.journal, sizeof all), "a good journal is changed", 0);
    game.journal.count -= 2;
    game.journal.subject[0] = JOURNAL_SUBJECTS - 1;
    journal_mend(&game);
    int mended = 0;
    for (int i = 0; i < journal_count(&game); i++) mended += journal_entry(&game, i).notes;
    check(journal_count(&game) == all.count && mended == count, "an old journal loses notes", mended);
    const Journal before = game.journal;
    game_continue(&game);
    check(!memcmp(&before, &game.journal, sizeof before), "it is empty after a new start from the last place", 0);
    game_title(&game);
    check(!journal_count(&game), "a new game knows the old one's clues", 0);
    printf("%d notes on the journal's subjects, %d bad\n", notes, bad);
    return bad != 0;
}
