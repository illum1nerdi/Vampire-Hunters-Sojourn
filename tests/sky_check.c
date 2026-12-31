/* Checks the sky window and the cut between night and day: the window stays in its corner, the sun and the moon
 * go from left to right, play stops in full sight for the text, and in a town the others are there at once.
 * With both switches off the original's way is left.
 *
 * usage: sky_check ROM [FOLDER]     writes some pictures there, one color number a dot */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/enemies.h"
#include "game/hud.h"
#include "game/render.h"
#include "platform/romfile.h"
#include "numbers.h"

enum { UNTOUCHED = 0xFF, NEAR = 64, NEAR_UP = 48, GOES_ON_FOR = 240 };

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
    snprintf(path, sizeof path, "%s/%s%d.bin", folder, name, number);
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fwrite(picture_numbers(&frame), 1, NUMBERS, file);
    fclose(file);
}

static void step(uint8_t buttons) {
    game_step(&game, &rom, buttons);
    render_game(&game, &rom, &frame);
}

static void window(void) {
    for (int day = 0; day <= 99; day++)
        for (int m = 0; m < 1440; m++) {
            const bool night = m < 360 || m >= 1080;
            if (day % 33 && m % 60) continue;
            picture_clear(&frame, UNTOUCHED);
            hud_draw_sky(&rom, &(Sky){ day, m / 60, m % 60, night }, frame.dot[0], VIEW_W);
            bool out = false;
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < VIEW_W; x++) out |= frame.dot[y][x] != UNTOUCHED && (x < SKY_X || y >= SKY_H || !(frame.dot[y][x] & SNES_COLOR));
            check(!out, "the window leaves its corner", m);
        }
    /* While the text about it is there, it is not night or day yet. */
    static Picture other;
    for (int night = 0; night < 2; night++) {
        picture_clear(&frame, UNTOUCHED);
        picture_clear(&other, UNTOUCHED);
        hud_draw_sky(&rom, &(Sky){ 3, night ? 6 : 18, 0, night }, frame.dot[0], VIEW_W);
        hud_draw_sky(&rom, &(Sky){ 3, night ? 5 : 17, 59, night }, other.dot[0], VIEW_W);
        check(!memcmp(&frame, &other, sizeof frame), "the window is ahead of the scene", night);
    }
}

/* Plays until the first town or a road can be seen, just before night falls or the day breaks. */
static void begin(int kind, bool night, bool modern, int walk) {
    game_start(&game, &rom);
    game.night = night;
    if (kind != KIND_TOWN) game_enter(&game, kind, 0, 0);
    for (int i = 0; i < 900 && (i < 60 || game.mode != MODE_PLAY || game.dark); i++) game_step(&game, &rom, 0);
    for (int i = 0; i < GROUP_COUNT; i++) change_set_group(&game, (ChangeGroup)i, modern);
    for (int i = 0; i < walk; i++) {
        game.health = game.health_most;
        step(BUTTON_RIGHT);
    }
    for (int i = 0; i < 200 && game.mode != MODE_PLAY; i++) step(0);
    game.hour = night ? 5 : 17;
    game.minute = 59;
    game.minute_wait = 0;
    game.day = 2;
}

static int monsters(void) {
    int n = 0;
    for (int i = 0; i < ACTORS; i++) n += game.actors[i].type && game.actors[i].type != ACTOR_SIGN;
    return n;
}

static void turn(int kind, bool night, int walk) {
    const int number = walk * 10 + kind * 2 + night;
    begin(kind, night, true, walk);
    for (int i = 0; i < 40 && game.mode == MODE_PLAY; i++) step(0);
    check(game.mode == MODE_TEXT, "play doesn't stop", number);
    const Simon simon = game.simon;
    static Actor before[ACTORS];
    memcpy(before, game.actors, sizeof before);
    int text = 0, look = 0;
    for (; game.mode == MODE_TEXT && text < 2000; text++) {
        check(game.night == night, "it turns during the text", number);
        check(!memcmp(before, game.actors, sizeof before) && !memcmp(&simon, &game.simon, sizeof simon), "someone moves during the text", number);
        if (text == 250) save("text", number);
        step(BUTTON_RIGHT);
    }
    check(game.mode == MODE_CUT && game.night == !night, "no cut after the text", number);
    save("cut", number);
    const int there = monsters();
    for (int i = 0; i < ACTORS && !night && kind == KIND_TOWN; i++) {
        const Actor *a = &game.actors[i];
        check(!a->type || a->type == ACTOR_SIGN || abs(a->x - simon.x) >= NEAR - 2 || abs(a->y - simon.y) >= NEAR_UP - 2, "a monster beside him", number);
    }
    if (kind != KIND_TOWN) check(!memcmp(before, game.actors, 2 * sizeof *before), "the road's monsters change", number);
    for (; game.mode == MODE_CUT && look < 200; look++) step(0);
    check(game.mode == MODE_PLAY, "play doesn't go on", number);
    check(game.fade == 3, "the colors stay dark", number);
    for (int i = 0; i < GOES_ON_FOR; i++) step(0);
    printf("kind %d, %s, walked %d: text %d, then %d steps; %d there at once\n", kind, night ? "dawn" : "dusk", walk, text, look, there);
}

static void original(bool night) {
    begin(KIND_TOWN, night, false, 100);
    int stop = 0;
    bool faded = false;
    for (int i = 0; i < 40 && game.mode == MODE_PLAY; i++) step(0);
    for (; game.mode != MODE_PLAY && stop < 2000; stop++) {
        check(game.mode != MODE_CUT, "a cut with the switch off", night);
        faded |= game.mode == MODE_FADES;
        step(0);
    }
    check(faded && stop == (night ? 580 : 508), "not the original's stop", stop);
}

int main(int argc, char **argv) {
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    folder = argc > 2 ? argv[2] : NULL;
    window();
    for (int night = 0; night < 2; night++) {
        for (int walk = 0; walk <= 600; walk += 100) turn(KIND_TOWN, night, walk);
        turn(KIND_WOODS, night, 60);
        original(night);
    }
    printf("%d bad\n", bad);
    return bad > 0;
}
