/* Plays a long script of buttons in both games at once and compares every step, every picture
 * and every sound. It opens no window and no sound card, and touches no saves or options.
 *
 * usage: whole ROM SCRIPT [--steps-only]   tells what differs and returns 1
 *
 * The script is text. Each word is a number of steps and the buttons held in them: r l d u for the
 * directions, w for the whip, j to jump, s for Start and e for Select, or . for none. A ! turns
 * the console off and on. What follows a # up to the line's end is a remark; it is shown when the
 * game comes there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pair.h"
#include "platform/romfile.h"

static Rom rom;
static Pair pair;

static void tell_place(const char *what) {
    const Game *g = &pair.game;
    printf("step %7ld, day %d %02d:%02d, %d.%d.%d, health %d of %d, %d hearts, %d lives: %s\n", pair.steps, g->day, g->hour, g->minute,
        g->kind, g->area, g->section & 0x7F, g->health, g->health_most, g->hearts, g->lives, what);
    fflush(stdout);
}

static uint8_t buttons_of(const char *letters) {
    static const char NAMES[] = "rldues";
    static const uint8_t BUTTONS[] = { BUTTON_RIGHT, BUTTON_LEFT, BUTTON_DOWN, BUTTON_UP, BUTTON_SELECT, BUTTON_START };
    uint8_t held = 0;
    for (; *letters; letters++) {
        const char *at = strchr(NAMES, *letters);
        if (*letters == 'w') held |= BUTTON_WHIP;
        else if (*letters == 'j') held |= BUTTON_JUMP;
        else if (at) held |= BUTTONS[at - NAMES];
        else if (*letters != '.') {
            fprintf(stderr, "no such button: %c\n", *letters);
            exit(2);
        }
    }
    return held;
}

/* False at the first difference. */
static bool play(FILE *script) {
    char word[200];
    while (fscanf(script, "%199s", word) == 1) {
        if (word[0] == '#') {
            if (!fgets(word, sizeof word, script)) break;
            word[strcspn(word, "\r\n")] = 0;
            tell_place(word + strspn(word, " "));
            continue;
        }
        if (word[0] == '!') {
            pair_restart(&pair, &rom);
            continue;
        }
        char *letters;
        const long count = strtol(word, &letters, 10);
        const uint8_t held = buttons_of(letters);
        for (long i = 0; i < count; i++)
            if (!pair_step(&pair, &rom, held)) return false;
    }
    return true;
}

int main(int argc, char **argv) {
    const char *error = NULL;
    const bool draws = argc < 4 || strcmp(argv[3], "--steps-only");
    if (argc < 3 || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: whole ROM SCRIPT [--steps-only]");
        return 2;
    }
    FILE *script = fopen(argv[2], "r");
    if (!script) {
        fprintf(stderr, "can't open %s\n", argv[2]);
        return 2;
    }
    pair_start(&pair, &rom, draws);
    const bool same = play(script);
    fclose(script);
    tell_place(same ? "the end of the script" : pair.different);
    printf("%ld steps, %ld pictures of the original: %s\n", pair.steps, pair.frame, same ? "all steps the same" : "they part here");
    printf("%d tiles that the original took from beyond the ROM\n", pair.beyond);
    printf("%ld times a sound was off for six steps or more\n", pair.unheard);
    if (draws) {
        printf("%ld pictures compared: %ld differ, %ld only where sprites overlap or are too many on a line, %ld where the original had none left; %ld left out\n",
            pair.pictures, pair.wrong, pair.by_sprites, pair.crowded, pair.left_out);
        if (pair.wrong) printf("the worst: %s\n", pair.worst);
    }
    return !same;
}
