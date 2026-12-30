/* Checks the 16:9 picture: what is seen beside the original's view, and that the rules there are fair.
 *
 * usage: wide_check ROM */
#include <stdio.h>
#include <string.h>

#include "game/render.h"
#include "platform/romfile.h"

static Rom rom;
static Game game;
static int bad;

static void check(bool good, const char *what) {
    if (good || bad++ >= 20) return;
    printf("BAD: %s in %d.%d.%d, view %d, he at %d\n", what, game.kind, game.area, game.section & 0x7F, game.view_x, game.simon.x);
}

/* From one end to the other it stays in the room, always as wide, and holds all of the original's view. */
static void sight(void) {
    const int all = game.room.width * SCREEN_WIDTH;
    int before = -WIDE_SIDE * 2;
    for (int x = 0; x <= all - SCREEN_WIDTH; x++) {
        const Sight s = game_sight(&game, x);
        const bool narrow = all == SCREEN_WIDTH;
        check(s.to - s.from == (narrow ? SCREEN_WIDTH : WIDE_WIDTH), "the wrong width");
        check(s.from <= 0 && s.to >= SCREEN_WIDTH, "part of the view is missing");
        check(x + s.from >= 0 && x + s.to <= all, "it shows more than the room");
        check(narrow || x + s.from >= before, "it moves back");
        before = x + s.from;
    }
    change_set(&game, CHANGE_WIDE, false);
    const Sight s = game_sight(&game, 0);
    check(s.from == 0 && s.to == SCREEN_WIDTH, "it is wide without the change");
    change_set(&game, CHANGE_WIDE, true);
}

/* The middle of what shows is the original's picture. Its life bar stands at the left; figures at the view's sides are cut there. */
static void same_view(void) {
    enum { BAR = 48, SIDE = 40 };
    static WidePicture wide;
    static Picture narrow;
    render_wide(&game, &rom, &wide);
    render_game(&game, &rom, &narrow);
    check(wide.w == WIDE_W, "the picture isn't wide");
    if (game.mode != MODE_PLAY || game.dark) return;
    const Sight s = game_sight(&game, game.view_x);
    const int at = s.to - s.from == SCREEN_WIDTH ? WIDE_SIDE : -s.from;
    bool same = true;
    for (int y = 0; y < VIEW_H; y++) same &= !memcmp(wide.dot[y] + at + BAR, narrow.dot[y] + BAR, (VIEW_W - BAR - SIDE) * sizeof(Dot));
    check(same, "the view looks different");
}

static unsigned seed = 1;
static unsigned chance(unsigned n) { return seed = seed * 1103515245u + 12345u, (seed >> 16) % n; }

static long steps, came, beside, flew;

/* The title and what follows it stand in the middle, as they are. */
static void pages(void) {
    static WidePicture wide;
    static Picture narrow;
    game_start(&game, &rom);
    change_set(&game, CHANGE_WIDE, true);
    game_title(&game);
    bool same = true;
    for (int i = 0; i < 2000 && game.front.part; i++) {
        game_step(&game, &rom, i % 400 == 399 ? BUTTON_START : 0);
        if (!game.front.part) break;
        render_wide(&game, &rom, &wide);
        render_game(&game, &rom, &narrow);
        for (int y = 0; y < VIEW_H; y++) same &= !memcmp(wide.dot[y] + WIDE_SIDE, narrow.dot[y], sizeof narrow.dot[y]) && wide.dot[y][0] == BLACK && wide.dot[y][WIDE_W - 1] == BLACK;
    }
    check(same, "the title looks different");
}

/* He runs to and fro, jumps and throws knives. */
static void play(void) {
    enum { STEPS = 1500, LEAP = 24, EDGE = 24, REACH = 16 };
    const uint8_t kind = game.kind, area = game.area, section = game.section & 0x7F;
    uint8_t way = BUTTON_RIGHT, held = 0;
    for (int i = 0; i < STEPS; i++) {
        if (chance(300) == 0) way ^= BUTTON_RIGHT | BUTTON_LEFT;
        if (chance(12) == 0) {
            const unsigned what = chance(8);
            held = what == 0 ? way | BUTTON_JUMP : what == 1 ? BUTTON_UP | BUTTON_WHIP : what == 2 ? BUTTON_WHIP : way;
        }
        game.random = (uint8_t)chance(256);
        game.health = game.health_most;
        game.hearts = 99;
        game.weapon = WEAPON_GOLDEN_KNIFE;
        uint8_t was[ACTORS], type[ACTORS];
        int at[ACTORS];
        for (int k = 0; k < ACTORS; k++) {
            type[k] = game.actors[k].type;
            was[k] = type[k] ? game.actors[k].place : 0;
            at[k] = actor_x(&game.actors[k]);
        }
        const bool at_once = game.who_at_once;
        const int moved = game.view_y;
        game_step(&game, &rom, held);
        if (game.mode != MODE_PLAY || game.dark || game.dying || game.kind != kind || game.area != area || (game.section & 0x7F) != section) return;
        steps++;
        const Sight s = game_sight(&game, game.view_x);
        for (int k = 0; k < ACTORS; k++) {
            const Actor *a = &game.actors[k];
            if (!a->type || a->type & 0x80) continue;
            const int x = actor_x(a);
            beside += x < 0 || x >= SCREEN_WIDTH;
            const int far = x - at[k];
            check(!was[k] || a->type != type[k] || a->place != was[k] || game.simon.state == SIMON_CARRIED || (far >= -LEAP && far <= LEAP), "somebody jumps to another place");
            if (a->place && a->place != was[k] && !at_once && game.view_y == moved && game.room.width > 1) {
                came++;
                check(x <= s.from + EDGE || x >= s.to - EDGE, "somebody appears in sight");
            }
        }
        for (int k = 0; k < THROWN; k++) {
            const Actor *a = &game.thrown[k];
            if (!a->type) continue;
            flew++;
            check(actor_x(a) >= -REACH && actor_x(a) < SCREEN_WIDTH + REACH, "a weapon flies farther than it did");
        }
        if (i % 50 == 0) same_view();
    }
}

int main(int argc, char **argv) {
    static const uint8_t AREAS[KIND_CASTLE + 1] = { 24, 11, 10, 5, 4, 1 };
    enum { HEALTH = 0x60 };
    const char *error = NULL;
    if (argc != 2 || !romfile_find(&rom, argv[1], &error)) return fprintf(stderr, "%s\n", error ? error : "usage: wide_check ROM"), 2;
    pages();
    int places = 0, narrow = 0;
    for (int kind = 0; kind <= KIND_CASTLE; kind++)
        for (int area = kind == KIND_MANSION ? 6 : 0; area < AREAS[kind]; area++) {
            const int last = world_last_section(&rom, world_area(&rom, kind, area));
            for (int section = 0; section <= last; section++)
                for (int night = 0; night < 2; night++) {
                    game_start(&game, &rom);
                    change_set(&game, CHANGE_WIDE, true);
                    game_enter(&game, kind, area, section);
                    game.night = night;
                    game.hour = night ? 20 : 12;
                    game.health = game.health_most = HEALTH;
                    for (int i = 0; i < 300 && (i < 2 || game.dark || game.mode != MODE_PLAY); i++) game_step(&game, &rom, 0);
                    if (game.mode != MODE_PLAY) continue;
                    places++;
                    narrow += game.room.width == 1;
                    sight();
                    same_view();
                    play();
                }
        }
    printf("%d places, %d of one screen; %ld steps, %ld came in, %ld times one was beside the view, %ld times a weapon flew\n", places, narrow, steps, came, beside, flew);
    check(came && beside && flew, "nothing was tried");
    printf("%d bad\n", bad);
    return bad > 0;
}
