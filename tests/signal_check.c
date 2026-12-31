/* Checks the CRT's signal and the options file. Needs no ROM and no window.
 *
 * usage: signal_check FILE     (a new one, where it writes options and deletes them again) */
#include <SDL3/SDL.h>
#include <stdio.h>

#include "platform/colors.h"
#include "platform/settings.h"

static uint32_t out[SIGNAL_COUNT][2][VIEW_H][VIEW_W * SIGNAL_DOTS];
static int bad;

static void check(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok " : "BAD", what);
    bad += !ok;
}

/* The most that one of the three colors differs. */
static int apart(uint32_t a, uint32_t b) {
    int most = 0;
    for (int shift = 0; shift < 24; shift += 8) most = SDL_max(most, SDL_abs((int)(a >> shift & 255) - (int)(b >> shift & 255)));
    return most;
}

static int row_apart(SignalQuality a, int tick_a, SignalQuality b, int tick_b, int from, int to) {
    int most = 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = from; x < to; x++) most = SDL_max(most, apart(out[a][tick_a][y][x], out[b][tick_b][y][x]));
    return most;
}

static bool keeps(Settings s) {
    settings_store(&s);
    const Settings now = settings_load();
    return now.crt == s.crt && now.signal == s.signal && now.full == s.full && now.wide == s.wide && now.art == s.art && now.music == s.music && now.play == s.play && now.up == s.up && now.enemies == s.enemies && now.text == s.text && now.pad == s.pad;
}

int main(int argc, char **argv) {
    static WidePicture picture = { .w = VIEW_W };
    if (argc != 2) return fprintf(stderr, "usage: signal_check FILE\n"), 2;
    if (SDL_GetPathInfo(argv[1], NULL)) return fprintf(stderr, "%s is there already. This check would overwrite and delete it, so give it a new name.\n", argv[1]), 2;
    /* Red beside blue: flat but for the edge in the middle. */
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) picture.dot[y][x] = x < VIEW_W / 2 ? 0x16 : 0x12;
    for (int q = 0; q < SIGNAL_COUNT; q++)
        for (int t = 0; t < 2; t++) signal_decode(&picture, (SignalQuality)q, (unsigned)t, out[q][t][0], sizeof out[q][t][0]);
    const int edge = VIEW_W * SIGNAL_DOTS / 2, end = VIEW_W * SIGNAL_DOTS;
    const uint32_t red = out[SIGNAL_RGB][0][0][0], blue = out[SIGNAL_RGB][0][0][end - 1];
    check((red >> 16 & 255) > (red & 255) + 60 && (blue & 255) > (blue >> 16 & 255) + 60, "red is red and blue is blue");
    check(row_apart(SIGNAL_RCA, 0, SIGNAL_RGB, 0, 8, edge - 16) <= 1 && row_apart(SIGNAL_RCA, 0, SIGNAL_RGB, 0, edge + 16, end - 8) <= 1, "RCA leaves flat colors as they are");
    check(row_apart(SIGNAL_RCA, 0, SIGNAL_RGB, 0, edge - 8, edge + 8) > 30, "RCA has fringes at an edge");
    check(row_apart(SIGNAL_RCA, 0, SIGNAL_RCA, 1, edge - 8, edge + 8) > 5, "RCA's fringes move from one picture to the next");
    check(row_apart(SIGNAL_SVHS, 0, SIGNAL_SVHS, 1, 0, end) == 0, "SVHS stands still");
    check(row_apart(SIGNAL_RGB, 0, SIGNAL_RGB, 0, 0, end) == 0 && out[SIGNAL_RGB][0][0][edge - 1] == red && out[SIGNAL_RGB][0][0][edge] == blue, "RGB's edge is sharp");
    check(row_apart(SIGNAL_RF, 0, SIGNAL_RGB, 0, 8, edge - 16) > 10 && row_apart(SIGNAL_RF, 0, SIGNAL_RF, 1, 8, edge - 16) > 10, "RF snows");

    /* The same with the SNES's colors: a flat one comes out as it is, by every cable but the antenna. */
    const Dot orange = dot_rgb(200, 96, 24), slate = dot_rgb(40, 56, 88);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) picture.dot[y][x] = x < VIEW_W / 2 ? orange : slate;
    for (int q = 0; q < SIGNAL_COUNT; q++) signal_decode(&picture, (SignalQuality)q, 0, out[q][0][0], sizeof out[q][0][0]);
    check(out[SIGNAL_RGB][0][0][0] == (0xFF000000u | dot_color(orange)) && out[SIGNAL_RGB][0][0][end - 1] == (0xFF000000u | dot_color(slate)), "RGB shows the SNES's colors");
    for (int q = SIGNAL_RCA; q < SIGNAL_RGB; q++)
        check(row_apart((SignalQuality)q, 0, SIGNAL_RGB, 0, 8, edge - 24) <= 1 && row_apart((SignalQuality)q, 0, SIGNAL_RGB, 0, edge + 24, end - 8) <= 1, "a cable changes the SNES's colors");

    static uint32_t whole[VIEW_H][WIDE_W * SIGNAL_DOTS];
    picture.w = WIDE_W;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < WIDE_W; x++) picture.dot[y][x] = x < WIDE_W - 1 ? 0x16 : 0x12;
    signal_decode(&picture, SIGNAL_RGB, 0, whole[0], sizeof whole[0]);
    check(whole[VIEW_H - 1][0] == red && whole[VIEW_H - 1][WIDE_W * SIGNAL_DOTS - 1] == blue, "a wide picture is there to its last dot");

    settings_at(argv[1]);
    SDL_RemovePath(argv[1]);
    Settings s = settings_load();
    check(s.crt && s.signal == SIGNAL_RCA && !s.up && s.enemies == LOOK_SNES, "without a file: the CRT with RCA, and enemies in the SNES's colors");
    bool all = true;
    for (int i = 0; i < SIGNAL_COUNT * 2; i++) all = keeps((Settings){ .crt = i & 1, .signal = (SignalQuality)(i / 2) }) && all;
    for (int i = 0; i < 48; i++)
        all = keeps((Settings){ .full = i & 1, .wide = i & 16, .art = i & 2, .music = i & 8, .play = i & 4, .up = i & 32, .enemies = (uint8_t)(i % LOOK_COUNT), .text = (uint8_t)(i % TEXT_SPEEDS), .pad = (uint8_t)(i % PAD_COUNT) }) && all;
    check(all, "every choice is kept");
    static const char nonsense[] = "crt\n=\nsignal=blue\ncrt=perhaps\ntext=\nenemies=blue\n\nother=1";
    SDL_SaveFile(argv[1], nonsense, sizeof nonsense - 1);
    s = settings_load();
    check(s.crt && s.signal == SIGNAL_RCA && s.text == TEXT_NORMAL && s.wide && s.enemies == LOOK_SNES && s.art, "nonsense is passed over");
    SDL_RemovePath(argv[1]);
    settings_at(NULL);
    s = (Settings){ .crt = false, .signal = SIGNAL_RF };
    settings_store(&s);
    s = settings_load();
    check(s.crt && s.signal == SIGNAL_RCA, "tests keep nothing");
    printf("%d bad\n", bad);
    return bad > 0;
}
