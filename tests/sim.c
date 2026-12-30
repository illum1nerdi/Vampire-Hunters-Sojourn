/* Plays the new game without a window, from a list of button presses, and writes down what it
 * does. For the checks; tests/compare.py puts it beside the original.
 *
 * usage: sim ROM [BANK ADDRESS VALUE]... < steps > log       changes bytes of the ROM, all in hexadecimal
 *        sim --known      prints the types of enemies the game has
 * Each step in is 29 bytes: the buttons, the original's clock, its random number, and 1 to
 * go to the place of the next three: kind, area and section, 2 to go in by its door, or 3 for the title. Then his whip, the relic in
 * use, and with a new place the time: 1 at night, hour, minute, his level, his
 * experience in two bytes, his hearts, relics, other things and health. The last one is the
 * clock of the original's sound after the step: it stands still while the console is behind. After it, for the new place, his weapons, laurels, garlic, the weapon in use and lives.
 * The next two put him at a place in the view, unless both are 0. Then what is left of Dracula's health, or 0,
 * and with a new place the day, or 0. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/enemies.h"
#include "game/render.h"
#include "platform/romfile.h"
#include "numbers.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { BY_DOOR = 2, TITLE = 3, FRONT_AT = 360 };

static void put(uint8_t **at, int value, int bytes) {
    for (int i = 0; i < bytes; i++) *(*at)++ = (uint8_t)(value >> i * 8);
}

int main(int argc, char **argv) {
    static Rom rom;
    static Game game;
    static Picture picture;
    static Sound sound;
    uint8_t asked[64];
    unsigned asked_count = 0, steps = 0;
    const char *error = NULL;
    uint8_t in[29];
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc == 2 && strcmp(argv[1], "--known") == 0) {
        for (int i = 0; i < 256; i++)
            if (enemy_known((uint8_t)i)) printf("%d\n", i);
        return 0;
    }
    if (argc < 2 || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: sim ROM");
        return 2;
    }
    for (int i = 2; i + 2 < argc; i += 3)
        rom.prg[strtoul(argv[i], NULL, 16) * 0x4000 + (strtoul(argv[i + 1], NULL, 16) & 0x3FFF)] = (uint8_t)strtoul(argv[i + 2], NULL, 16);
    game_start(&game, &rom);
    sound_start(&sound);
    bool started = false;
    while (fread(in, 1, sizeof in, stdin) == sizeof in) {
        if (in[3] == TITLE) game_title(&game);
        else if (in[3]) {
            if (in[3] == BY_DOOR) {
                /* As if he had come in from a place in the first town, or before the mansion. */
                game.kind = in[4];
                game.area = in[5];
                game.section = 0;
                const bool mansion = in[4] == KIND_MANSION;
                game.door.view_x = 0;
                game.door.view_y = mansion ? 0 : SCREEN_HEIGHT + 18;
                game.door.x = 0x40;
                game.door.y = mansion ? 189 : 171;
                game.door.area = (uint8_t)(mansion ? in[5] - 6 : 0);
                game.mode = MODE_DOOR;
            } else game_enter(&game, in[4], in[5], in[6]);
            game.night = in[9];
            game.hour = in[10];
            game.minute = in[11];
            game.level = in[12];
            game.hearts = in[15];
            game.relics = in[16];
            game.things = in[17];
            game.health = in[18];
            game.weapons = in[20];
            game.laurels = in[21];
            game.garlic = in[22];
            game.weapon = in[23];
            game.lives = in[24];
            game.experience = (uint16_t)(in[13] | in[14] << 8);
        }
        game.clock = in[1] - 1u;
        game.random = in[2];
        if (in[3] != TITLE && (in[3] || !started)) {
            game.whip = in[7];
            game.relic = in[8];
        }
        started |= in[3];
        if (in[25] || in[26]) {
            game.simon.x = in[25];
            game.simon.y = in[26];
        }
        if (in[3] && in[28]) game.day = in[28];
        if (in[3] && in[4] == KIND_CASTLE) game.view_y = 0; /* as he comes there */
        if (in[27] && game.actors[0].type == ACTOR_DRACULA) game.actors[0].health = in[27];
        game_step(&game, &rom, in[0]);
        for (int i = 0; i < game.sound_count && asked_count < sizeof asked; i++) asked[asked_count++] = game.sounds[i];
        if (steps++ == 0) sound.clock = (uint8_t)(in[19] - 1);
        while (sound.clock != in[19]) {
            sound_step(&sound, &rom, asked, asked_count, false);
            asked_count = 0;
        }
        render_game(&game, &rom, &picture);
        uint8_t out[384] = { 0 }, *at = out;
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
        put(&at, game.safe, 1), put(&at, s->blink, 1), put(&at, game.box.at, 1);
        put(&at, game.laurels, 1), put(&at, game.garlic, 1), put(&at, game.weapons, 1), put(&at, game.relics, 1), put(&at, game.things, 1);
        put(&at, game.whip, 1);
        for (int i = 0; i < SOUND_CHANNELS; i++) put(&at, sound.voice[i].id, 1);
        put(&at, game.weapon, 1), put(&at, game.relic, 1), put(&at, game.in_weapons, 1), put(&at, game.room.broken_count, 1);
        at = out + 64;
        for (int i = 0; i < ACTORS + THROWN; i++) {
            const Actor *a = i < ACTORS ? &game.actors[i] : &game.thrown[i - ACTORS];
            put(&at, a->type, 1), put(&at, a->place, 1), put(&at, a->state, 1), put(&at, a->away, 1);
            put(&at, a->x, 1), put(&at, a->x_part, 1), put(&at, a->y, 1), put(&at, a->y_part, 1);
            put(&at, a->speed_x, 2), put(&at, a->speed_y, 2), put(&at, a->right, 1), put(&at, a->figure, 1);
            put(&at, a->blink, 1), put(&at, i < ACTORS ? a->health : a->count, 1), put(&at, a->hurt, 1), put(&at, a->step, 1);
        }
        const Front *f = &game.front;
        at = out + FRONT_AT;
        put(&at, f->part, 1), put(&at, f->at, 1), put(&at, f->chosen, 1), put(&at, f->x, 2), put(&at, f->place, 1), put(&at, f->sign, 1), put(&at, f->wait, 1);
        memcpy(at, f->typed, sizeof f->typed);
        fwrite(out, 1, sizeof out, stdout);
        fwrite(picture_numbers(&picture), 1, NUMBERS, stdout);
    }
    return 0;
}
