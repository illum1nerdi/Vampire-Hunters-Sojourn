/* Checks that he flashes for as long as nothing can hurt him, only then, and only with the switch on; and that he
 * stays in sight while play stands still.
 *
 * usage: safe_check ROM */
#include <stdio.h>
#include <string.h>

#include "game/render.h"
#include "game/simon.h"
#include "platform/romfile.h"

static Rom rom;
static Game game;
static int bad;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%d)\n", what, number);
}

/* Is he, or only the scene, in the picture? */
static bool in_sight(void) {
    static Picture with, without;
    Game nobody = game;
    nobody.simon.figure = 0;
    nobody.whip_move.out = false;
    render_game(&game, &rom, &with);
    render_game(&nobody, &rom, &without);
    return memcmp(with.dot, without.dot, sizeof with.dot) != 0;
}

static void step(uint8_t buttons) {
    memset(game.actors, 0, sizeof game.actors); /* nobody disturbs him */
    game_step(&game, &rom, buttons);
}

static void begin(bool on) {
    memset(&game, 0, sizeof game);
    game_start(&game, &rom);
    game_enter(&game, KIND_WOODS, 0, 0);
    for (int i = 0; i < (int)CHANGE_COUNT; i++) change_set(&game, (Change)i, i != CHANGE_CRT);
    change_set(&game, CHANGE_SAFE, on);
    for (int i = 0; i < 1000 && (game.mode != MODE_PLAY || game.dark); i++) step(0);
    for (int i = 0; i < 30; i++) step(0);
    check(game.mode == MODE_PLAY && !game.safe && in_sight(), "he doesn't stand there", game.mode);
}

/* Counts the steps out of sight until he can be hurt again, and a while after. He uses the whip meanwhile. */
static void flashes(bool on, const char *what) {
    enum { LONGEST = 400, AFTER = 40 };
    int safe = 0, out = 0, turns = 0;
    bool before = true;
    for (int i = 0; i < LONGEST && (game.safe || game.mode != MODE_PLAY || game.dark); i++) {
        step(i % 20 == 0 ? BUTTON_WHIP : 0);
        if (game.mode != MODE_PLAY || game.dark || !game.safe) continue;
        const bool now = in_sight();
        safe++, out += !now, turns += now != before;
        before = now;
    }
    check(safe > 30, what, safe);
    check(on ? out > safe / 3 && out < safe * 2 / 3 && turns >= safe / 6 : !out, what, out);
    for (int i = 0; i < AFTER; i++) {
        step(0);
        check(in_sight(), "he flashes after it is over", i);
    }
}

int main(int argc, char **argv) {
    enum { SAFE = 0x40, HIDDEN_AT = 0x3C };
    const char *error = NULL;
    if (argc != 2 || !romfile_find(&rom, argv[1], &error)) return printf("%s\n", error ? error : "usage: safe_check ROM"), 2;
    for (int on = 0; on < 2; on++) {
        begin(on);
        game.safe = SAFE;
        simon_knock(&game, true);
        flashes(on, "after a hit");
        begin(on);
        game_resume(&game);
        flashes(on, "back to life");
    }
    begin(true);
    game.safe = HIDDEN_AT;
    check(!in_sight(), "he should be out of sight", game.safe);
    change_set(&game, CHANGE_MENUS, false);
    game_step(&game, &rom, BUTTON_SELECT);
    check(game.mode == MODE_PAUSE && in_sight(), "he is gone in the pause", game.mode);
    printf("%d bad\n", bad);
    return bad > 0;
}
