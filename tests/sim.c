/* Plays the new game without a window, from a list of button presses, and writes down what it
 * does. For the checks; tests/compare.py puts it beside the original.
 *
 * usage: sim ROM < steps > log
 *        sim --known      prints the types of enemies the game has
 * Each step in is sixteen bytes: the buttons, the original's clock, its random number, and 1 to
 * go to the place of the next three: kind, area and section. Then his whip, 1 if he holds the
 * shield, and with a new place the time: 1 at night, hour, minute, his level, and his
 * experience in two bytes. */
#include <stdio.h>
#include <string.h>

#include "game/enemies.h"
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
    uint8_t in[16];
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc == 2 && strcmp(argv[1], "--known") == 0) {
        for (int i = 0; i < 256; i++)
            if (enemy_known((uint8_t)i)) printf("%d\n", i);
        return 0;
    }
    if (argc != 2 || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: sim ROM");
        return 2;
    }
    game_start(&game, &rom);
    while (fread(in, 1, sizeof in, stdin) == sizeof in) {
        if (in[3]) {
            game_enter(&game, in[4], in[5], in[6]);
            game.night = in[9];
            game.hour = in[10];
            game.minute = in[11];
            game.level = in[12];
            game.experience = (uint16_t)(in[13] | in[14] << 8);
        }
        game.clock = in[1] - 1u;
        game.random = in[2];
        game.whip = in[7];
        game.shield = in[8];
        game_step(&game, &rom, in[0]);
        render_game(&game, &rom, &picture);
        uint8_t out[320] = { 0 }, *at = out;
        const Simon *s = &game.simon;
        put(&at, game.mode, 1), put(&at, game.dark, 1), put(&at, game.dying, 1);
        put(&at, game.kind, 1), put(&at, game.area, 1), put(&at, game.section, 1);
        put(&at, game.view_x, 2), put(&at, game.view_x_part, 1), put(&at, game.view_y, 2), put(&at, game.view_y_part, 1);
        put(&at, s->x, 1), put(&at, s->x_part, 1), put(&at, s->y, 1), put(&at, s->y_part, 1);
        put(&at, s->speed_x, 2), put(&at, s->speed_y, 2), put(&at, s->state, 1), put(&at, s->figure, 1), put(&at, s->right, 1);
        for (int i = 0; i < 2; i++) put(&at, game.whip_move.part[i].figure, 1), put(&at, game.whip_move.part[i].x, 1), put(&at, game.whip_move.part[i].y, 1);
        put(&at, game.health, 1), put(&at, game.lives, 1), put(&at, game.flash_shows, 1);
        put(&at, game.health_most, 1), put(&at, game.hearts, 2), put(&at, game.level, 1), put(&at, game.experience, 2);
        put(&at, game.night, 1), put(&at, game.day, 1), put(&at, game.hour, 1), put(&at, game.minute, 1), put(&at, game.minute_wait, 1);
        put(&at, game.safe, 1), put(&at, s->blink, 1), put(&at, game.box.state, 1);
        at = out + 64;
        for (int i = 0; i < ACTORS; i++) {
            const Actor *a = &game.actors[i];
            put(&at, a->type, 1), put(&at, a->place, 1), put(&at, a->state, 1), put(&at, a->away, 1);
            put(&at, a->x, 1), put(&at, a->x_part, 1), put(&at, a->y, 1), put(&at, a->y_part, 1);
            put(&at, a->speed_x, 2), put(&at, a->speed_y, 2), put(&at, a->right, 1), put(&at, a->figure, 1);
            put(&at, a->blink, 1), put(&at, a->health, 1), put(&at, a->hurt, 1), put(&at, a->step, 1);
        }
        fwrite(out, 1, sizeof out, stdout);
        fwrite(picture.dot, 1, sizeof picture.dot, stdout);
    }
    return 0;
}
