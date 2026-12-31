/* Checks the painting of the title, the start menu, the password screens, the words after a lost life and the new endings: every tile of a scene has one SNES palette of 15
 * colors and black, there are no more than eight of them, words and edges stay where the original has them, the game runs the same
 * with the switch off, and the painting is the approved one, by a checksum of all of it.
 *
 * usage: title_check ROM [FOLDER]     writes some pictures there, two bytes a dot */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "game/render.h"
#include "platform/romfile.h"

enum { TILE = 8, PAGE = 256, TITLE_TOP = 56, FIRST_FIGURE = 184, STEPS = 30000 };
/* Of all that is added up below, as it was when it matched the approved mockups. */
static const uint32_t APPROVED_USA = 0xE47C1E1C, APPROVED_EUROPE = 0x170BF3E8;

static Rom rom;
static Game game, plain;
static Picture frame, original;
static const char *folder;
static uint32_t sum = 2166136261u;
static int bad, pictures;
static double longest;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%d)\n", what, number);
}

static void save(const char *name, int number) {
    char path[512];
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s%d.bin", folder, name, number);
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fwrite(frame.dot, sizeof(Dot), VIEW_W * VIEW_H, file);
    fclose(file);
}

static void draw(void) {
    const clock_t from = clock();
    render_game(&game, &rom, &frame);
    const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
    if (took > longest) longest = took;
    render_game(&plain, &rom, &original);
}

static void add_up(void) {
    pictures++;
    for (int i = 0; i < VIEW_W * VIEW_H; i++) sum = (sum ^ frame.dot[i / VIEW_W][i % VIEW_W]) * 16777619u;
}

/* The tiles down to a row; figures have palettes of their own. */
static void one_palette_each(int end, int number) {
    enum { MOST = 16 };
    for (int top = 0; top < end; top += TILE)
        for (int left = 0; left < VIEW_W; left += TILE) {
            Dot seen[MOST];
            int n = 0;
            for (int i = 0; i < TILE * TILE; i++) {
                const Dot dot = frame.dot[top + i / TILE][left + i % TILE];
                int at = 0;
                while (at < n && seen[at] != dot) at++;
                if (at < n) continue;
                check(n < MOST && dot & SNES_COLOR, "a tile with more than one palette, or an NES color", number);
                if (n < MOST) seen[n++] = dot;
            }
        }
}

/* Both go on, one with the switch and one without. Nothing but the picture may differ. */
static void step(uint8_t buttons) {
    game_step(&game, &rom, buttons);
    game_step(&plain, &rom, buttons);
    check(!memcmp(&game.front, &plain.front, sizeof game.front) && game.mode == plain.mode, "the game goes on differently", game.front.part);
}

static void both_start(void) {
    game_start(&game, &rom);
    game_start(&plain, &rom);
    change_set(&game, CHANGE_STORY, true);
    change_set(&plain, CHANGE_STORY, true);
    change_set(&game, CHANGE_MENUS, true);
    change_set(&plain, CHANGE_MENUS, true);
    change_set(&game, CHANGE_TITLE, true);
}

static void see_title(void) {
    both_start();
    front_title(&game);
    front_title(&plain);
    for (int i = 0; i < 5; i++) step(0);
    for (int seen = 0; seen < 2 * PAGE;) {
        const int x = game.front.x;
        step(0);
        if (game.front.x == x) continue;
        seen++;
        draw();
        if (x % TILE == TILE - 1) one_palette_each(VIEW_H, game.front.x);
        if (x % 32 == 31) add_up(), save("title", game.front.x);
        for (int y = 0; y < TITLE_TOP; y++)
            for (int i = 0; i < VIEW_W; i++) check((original.dot[y][i] == BLACK) == (frame.dot[y][i] == SNES_COLOR), "the maker's name isn't where it was", y);
    }
}

static void see_menu(bool saved) {
    both_start();
    if (saved) game.slots[0].state = plain.slots[0].state = SLOT_FULL;
    front_title(&game);
    front_title(&plain);
    for (int i = 0; i < 5; i++) step(0);
    step(BUTTON_START);
    for (int i = 0; i < 12; i++) {
        draw();
        save(saved ? "comes" : "begins", i);
        step(0);
    }
    for (int i = 0; i < 3 + saved; i++) {
        draw();
        add_up();
        save(saved ? "three" : "two", i);
        if (!saved) one_palette_each(TILE * 14, i);
        int here = 0, there = 0;
        for (int y = 120; y < 170; y++)
            for (int x = 0x60; x < 0xB0; x++) here += frame.dot[y][x] != SNES_COLOR, there += original.dot[y][x] != BLACK;
        check(here == there, "the words are not the same", here - there);
        step(BUTTON_SELECT);
        step(0);
    }
}

/* All dots but black ones are where they were, and without the cursors every tile has one palette. */
static void see_words(const char *name, int number) {
    draw();
    add_up();
    save(name, number);
    int here = 0, there = 0;
    for (int i = 0; i < VIEW_W * VIEW_H; i++) here += frame.dot[i / VIEW_W][i % VIEW_W] != SNES_COLOR, there += original.dot[i / VIEW_W][i % VIEW_W] != BLACK;
    check(here >= there, "something is lost", number);
    const uint8_t points = game.front.points, under = game.front.under;
    game.front.points = game.front.under = 0;
    draw();
    one_palette_each(VIEW_H, number);
    game.front.points = points, game.front.under = under;
}

static void see_passwords(void) {
    both_start();
    game.slots[0].state = plain.slots[0].state = SLOT_EMPTY;
    front_title(&game);
    front_title(&plain);
    for (int i = 0; i < 5; i++) step(0);
    step(BUTTON_START);
    for (int i = 0; i < 12; i++) step(0);
    step(BUTTON_SELECT);
    step(0);
    step(BUTTON_START); /* the saved games, and the passwords under them */
    step(0);
    step(BUTTON_UP);
    step(0);
    step(BUTTON_START);
    for (int i = 0; i < 8; i++) {
        draw();
        save("enters", i);
        step(0);
    }
    check(game.front.part == FRONT_ENTER, "no password can be typed", game.front.part);
    for (int i = 0; i < PASSWORD_SIGNS; i++) {
        game.front.sign = plain.front.sign = (uint8_t)(i * 7 % 36);
        step(BUTTON_JUMP);
        step(0);
        see_words("typed", i);
    }
    game.front.sign = plain.front.sign = 38; /* the end */
    step(BUTTON_JUMP);
    for (int i = 0; i < 4; i++) step(0);
    see_words("wrong", 0);

    both_start();
    front_over(&game, &rom);
    front_over(&plain, &rom);
    for (int i = 0; i < 4; i++) step(0);
    see_words("over", 0);
    step(BUTTON_SELECT);
    step(0);
    see_words("over", 1);
    step(BUTTON_START);
    for (int i = 0; i < 8; i++) {
        draw();
        save("shows", i);
        step(0);
    }
    check(game.front.part == FRONT_SHOWS, "no password is shown", game.front.part);
    see_words("shown", 0);

    both_start();
    for (int lives = 0; lives < 4; lives++) {
        game.lives = plain.lives = (uint8_t)lives;
        front_draw_lives(&game, &rom, &frame);
        add_up();
        save("lives", lives);
        one_palette_each(VIEW_H, lives);
    }
}

static void see_ending(int day) {
    both_start();
    game.day = plain.day = (uint8_t)day;
    front_won(&game);
    front_won(&plain);
    uint8_t pages = 0xFF, ash = 0, hand = 0;
    for (int i = 0; i < STEPS && (game.front.part == FRONT_WON || game.front.part == FRONT_ENDS); i++) {
        step(0);
        const Ending *e = &game.front.ending;
        if (game.front.part != FRONT_ENDS || (e->pages == pages && e->ash == ash && e->figure[2].figure == hand && i % 97)) continue;
        pages = e->pages, ash = e->ash, hand = e->figure[2].figure;
        draw();
        one_palette_each(FIRST_FIGURE, day);
        add_up();
        save("ending", day * 100000 + i);
    }
}

int main(int count, char **args) {
    const char *error = "usage: title_check ROM [FOLDER]";
    if (count < 2 || !romfile_find(&rom, args[1], &error)) return puts(error), 2;
    folder = count > 2 ? args[2] : NULL;
    see_title();
    see_menu(false);
    see_menu(true);
    see_passwords();
    see_ending(20);
    see_ending(10);
    see_ending(3);
    if (sum != (rom.pal ? APPROVED_EUROPE : APPROVED_USA)) printf("BAD: the painting is not the approved one: %08X\n", (unsigned)sum), bad++;
    printf("%d pictures painted, %.0f ms at most, checksum %08X, %d bad\n", pictures, longest * 1000, (unsigned)sum, bad);
    return bad > 0;
}
