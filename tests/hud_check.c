/* Checks the HUD: it stays in its corner, shows the right health and number, blinks only when health is low,
 * and gives way to the original's life bar when its switch is off.
 *
 * usage: hud_check ROM [OFF ON]     writes the game's picture without and with it, two bytes a dot */
#include <stdio.h>
#include <string.h>

#include "game/hud.h"
#include "game/render.h"
#include "platform/romfile.h"

enum { W = 256, H = 240, UNTOUCHED = 0xFF };

static Rom rom;
static Dot picture[H][W], other[H][W], none[H][W];
static int bad;

static void check(bool good, const char *what, const HudState *s) {
    if (good) return;
    if (bad++ < 10) printf("BAD: %s (health %d of %d, hearts %d, weapon %d, clock %u)\n", what, s->health, s->max_health, s->hearts, s->weapon, s->clock);
}

static void draw(Dot to[H][W], const HudState *s) {
    for (int i = 0; i < W * H; i++) to[i / W][i % W] = UNTOUCHED;
    hud_draw(&rom, s, to[0], W);
}

/* How many digits the number has: they are 8 dots wide, right of the heart. */
static int digits(Dot from[H][W]) {
    int n = 0;
    for (int d = 0; d < 5; d++) {
        bool drawn = false;
        for (int y = 23; y < 31; y++)
            for (int x = 0; x < 8; x++) drawn |= from[y][37 + d * 8 + x] != UNTOUCHED && from[y][37 + d * 8 + x] != SNES_COLOR; /* its edge is black */
        n += drawn;
    }
    return n;
}

int main(int argc, char **argv) {
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    int states = 0;
    for (int weapon = 0; weapon < 10; weapon++)
        for (int most = 48; most <= 96; most += 16)
            for (int health = 0; health <= most; health++, states++) {
                HudState s = { health, most, health * 104, weapon, weapon, 0, 0 };
                draw(picture, &s);
                bool out = false, wrong = false;
                for (int y = 0; y < H; y++)
                    for (int x = 0; x < W; x++) {
                        out |= picture[y][x] != UNTOUCHED && (x >= HUD_W || y >= HUD_H);
                        wrong |= picture[y][x] != UNTOUCHED && !(picture[y][x] & SNES_COLOR);
                    }
                check(!out, "it draws outside its corner", &s);
                check(!wrong, "not a color of the SNES", &s);
                int full = 0;
                draw(none, &(HudState){ 0, most, s.hearts, weapon, weapon, 0, 0 });
                while (picture[13][26 + full] != none[13][26 + full]) full++;
                check(full == health, "the bar shows another health", &s);
                s.clock = 16;
                draw(other, &s);
                check((memcmp(picture, other, sizeof picture) != 0) == (health > 0 && health * 4 <= most), "wrong time to blink", &s);
            }
    HudState s = { 48, 48, 0, 0, 0, 0, 0 };
    for (s.hearts = 0; s.hearts <= 9999; s.hearts++) {
        draw(picture, &s);
        check(digits(picture) == 1 + (s.hearts > 9) + (s.hearts > 99) + (s.hearts > 999), "wrong number of digits", &s);
    }
    /* Numbers it should never get must not break it. */
    const HudState wild[] = { { -5, 48, -1, -1, -1, 0, -99 }, { 300, 500, 70000, 99, 200, 16, 99 }, { 10, 0, 5, 8, 12, 0, 5 } };
    for (size_t i = 0; i < sizeof wild / sizeof *wild; i++) {
        draw(picture, &wild[i]);
        check(picture[HUD_H][0] == UNTOUCHED && picture[0][HUD_W] == UNTOUCHED, "it draws outside its corner", &wild[i]);
    }
    /* In the game, by its switch. */
    static Game game;
    static Picture frame;
    game_start(&game, &rom);
    for (int i = 0; i < 600 && (game.mode != MODE_PLAY || game.dark); i++) game_step(&game, &rom, 0);
    const HudState now = { game.health, game.health_most, game.hearts, game.weapon, game.garlic, game.clock, 0 };
    draw(picture, &now);
    for (int on = 0; on < 2; on++) {
        change_set(&game, CHANGE_HUD, on);
        render_game(&game, &rom, &frame);
        bool same = true;
        for (int y = 0; y < HUD_H; y++)
            for (int x = 0; x < HUD_W; x++) same &= picture[y][x] == UNTOUCHED || picture[y][x] == frame.dot[y][x];
        check(same == on, on ? "the game doesn't show it" : "the game shows it with the switch off", &now);
        if (argc > 2 + on) {
            FILE *file = fopen(argv[2 + on], "wb");
            if (file) fwrite(frame.dot, 1, sizeof frame.dot, file), fclose(file);
        }
    }
    printf("%d states and 10000 numbers, %d bad\n", states, bad);
    return bad > 0;
}
