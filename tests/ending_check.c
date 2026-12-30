/* Checks the new game's opening and its three endings: each is told in full and is over in time, the slower ones end
 * worse, only the slowest has the hand, and with the switch off all are the original's.
 *
 * usage: ending_check ROM [FOLDER]     writes some pictures there, one color number a dot */
#include <stdio.h>
#include <string.h>

#include "game/render.h"
#include "game/tale.h"
#include "platform/romfile.h"
#include "numbers.h"

enum { TEXT_AT = 0xB0, ROW = 0x40, HAND = 2, HAND_LAST = 0xDC, SIMON = 0 };
static Rom rom;
static Game game;
static Picture frame;
static const char *folder;
static int bad;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%d)\n", what, number);
}

static void save(const char *name, int number) {
    char path[512];
    if (!folder) return;
    render_game(&game, &rom, &frame);
    snprintf(path, sizeof path, "%s/%s%d.bin", folder, name, number);
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fwrite(picture_numbers(&frame), 1, NUMBERS, file);
    fclose(file);
}

static bool shows(int which, int page) {
    for (int line = 0; line < TALE_LINES; line++) {
        const char *text = tale_line(which, page, line);
        for (int i = 0, n = (int)strlen(text); i < TALE_WIDE; i++)
            {
            enum { FIRST_LETTER = 0xC6 };
            const uint8_t is = game.front.screen.page[0][TEXT_AT + line * ROW + i];
            if (i < n && text[i] != ' ' ? is != tale_sign(text[i]) : is >= FIRST_LETTER) return false;
        }
    }
    return true;
}

static void ends(int day, bool new) {
    const int which = day >= 15 ? 0 : day >= 8 ? 1 : 2, hand = new ? 0 : 2;
    game_start(&game, &rom);
    change_set(&game, CHANGE_STORY, new);
    game.day = (uint8_t)day;
    game.whipped_aside = new; /* it must not hide the new game's hand */
    front_won(&game);
    int page = 0, steps = 0, ash = 0;
    bool rose = false;
    for (; steps < 30000 && (game.front.part == FRONT_WON || game.front.part == FRONT_ENDS); steps++) {
        game_step(&game, &rom, 0);
        if (game.front.part != FRONT_ENDS) continue;
        const Ending *e = &game.front.ending;
        check(e->which == which && e->anew == new, "the wrong ending", day);
        if (page < TALE_PAGES && shows(which, page)) {
            save(new ? "ending" : "old", which * 10 + page);
            page++;
        }
        if (e->figure[HAND].figure == HAND_LAST) {
            if (!rose) save(new ? "ending" : "old", which * 10 + 9);
            rose = true;
            check(!new || !e->figure[HAND].hidden, "the hand is hidden", day);
        }
        check(!new || !which || e->figure[SIMON].figure || (which == 1 && page > 1), "Simon is gone too soon", day);
        check(!new || which != 1 || page < 3 || !e->figure[SIMON].figure, "Simon isn't ash", day);
        if (new && e->ash != ash) save("ash", ash = e->ash);
        check(which || !e->figure[SIMON].figure, "Simon is there", day);
    }
    check(game.front.part == FRONT_COMES || game.front.part == FRONT_TITLE, "it doesn't end", day);
    check(page == (new ? TALE_PAGES : 0), "pages are missing, or new where they shouldn't be", page);
    check(rose == (which == hand), "the hand", day);
    printf("day %d, %s: %d steps\n", day, new ? "new" : "original", steps);
}

static void opens(bool new) {
    static Screen original;
    game_start(&game, &rom);
    change_set(&game, CHANGE_STORY, new);
    front_title(&game);
    for (int i = 0; i < 5; i++) game_step(&game, &rom, 0);
    if (!new) original = game.front.screen;
    game.front.x = 256;
    save("opening", new);
    if (!new) return;
    opens(false);
    game_start(&game, &rom);
    change_set(&game, CHANGE_STORY, true);
    front_title(&game);
    for (int i = 0; i < 5; i++) game_step(&game, &rom, 0);
    int apart = 0, outside = 0;
    for (int i = 0; i < 32 * 32; i++) {
        const bool differs = original.page[1][i] != game.front.screen.page[1][i];
        apart += differs;
        outside += differs && (i < 0x1A0 || i >= 0x320);
    }
    check(apart > 50 && !outside, "the opening isn't new, or more than it is", apart);
    check(!memcmp(original.page[0], game.front.screen.page[0], sizeof original.page[0]), "the title differs", 0);
}

int main(int count, char **args) {
    const char *error = "usage: ending_check ROM [FOLDER]";
    if (count < 2 || !romfile_find(&rom, args[1], &error)) {
        puts(error);
        return 2;
    }
    folder = count > 2 ? args[2] : NULL;
    for (int which = 0; which < 3; which++)
        for (int page = 0; page < TALE_PAGES; page++)
            for (int line = 0; line < TALE_LINES; line++) check(strlen(tale_line(which, page, line)) <= TALE_WIDE, "a line is too long", which * 100 + page * 10 + line);
    static const int DAYS[] = { 1, 7, 8, 14, 15, 40 };
    for (size_t i = 0; i < sizeof DAYS / sizeof *DAYS; i++) ends(DAYS[i], true), ends(DAYS[i], false);
    opens(true);
    puts(bad ? "The endings are not right." : "The opening and the endings are right.");
    return bad != 0;
}
