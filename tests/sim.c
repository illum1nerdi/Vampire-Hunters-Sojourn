/* Plays the new game without a window, from a list of button presses, and writes down what it
 * does. For the checks; tests/compare.py puts it beside the original.
 *
 * usage: sim ROM < steps > log
 * Each step in is eight bytes: the buttons, the original's clock, and 1 to go to the
 * place of the next three: kind, area and section. Then his whip, and 1 if he holds the shield. */
#include <stdio.h>
#include <string.h>

#include "game/render.h"
#include "platform/romfile.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static void put(uint8_t **at, int value, int bytes) {
    for (int i = 0; i < bytes; i++) *(*at)++ = (uint8_t)(value >> i * 8);
}

int main(int argc, char **argv) {
    static Rom rom;
    static Game game;
    static Picture picture;
    const char *error = NULL;
    uint8_t in[8];
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc != 2 || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: sim ROM");
        return 2;
    }
    game_start(&game, &rom);
    while (fread(in, 1, sizeof in, stdin) == sizeof in) {
        if (in[2]) game_enter(&game, in[3], in[4], in[5]);
        game.clock = in[1] - 1u;
        game.whip = in[6];
        game.shield = in[7];
        game_step(&game, &rom, in[0]);
        render_game(&game, &rom, &picture);
        uint8_t out[40] = { 0 }, *at = out;
        const Simon *s = &game.simon;
        put(&at, game.mode, 1), put(&at, game.dark, 1), put(&at, game.dying, 1);
        put(&at, game.kind, 1), put(&at, game.area, 1), put(&at, game.section, 1);
        put(&at, game.view_x, 2), put(&at, game.view_x_part, 1), put(&at, game.view_y, 2), put(&at, game.view_y_part, 1);
        put(&at, s->x, 1), put(&at, s->x_part, 1), put(&at, s->y, 1), put(&at, s->y_part, 1);
        put(&at, s->speed_x, 2), put(&at, s->speed_y, 2), put(&at, s->state, 1), put(&at, s->figure, 1), put(&at, s->right, 1);
        for (int i = 0; i < 2; i++) put(&at, game.whip_move.part[i].figure, 1), put(&at, game.whip_move.part[i].x, 1), put(&at, game.whip_move.part[i].y, 1);
        put(&at, game.health, 1), put(&at, game.lives, 1), put(&at, game.flash_shows, 1);
        fwrite(out, 1, sizeof out, stdout);
        fwrite(picture.dot, 1, sizeof picture.dot, stdout);
    }
    return 0;
}
