/* Checks the sub weapon's own button and the two that swap: what flies, what it costs, when he may not, what is
 * skipped, and that without their switches the buttons do nothing.
 *
 * usage: weapon_check ROM [FOLDER]     writes some pictures there */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "game/goods.h"
#include "game/hud.h"
#include "game/render.h"
#include "game/weapons.h"
#include "platform/colors.h"
#include "platform/romfile.h"

static Rom rom;
static Game game;
static const char *folder;
static int bad;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%d)\n", what, number);
}

static void picture(const char *name) {
    static WidePicture wide;
    if (!folder) return;
    char path[512];
    render_wide(&game, &rom, &wide);
    SDL_Surface *s = SDL_CreateSurface(WIDE_W, VIEW_H, SDL_PIXELFORMAT_XRGB8888);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < WIDE_W; x++) ((uint32_t *)((uint8_t *)s->pixels + y * s->pitch))[x] = dot_color(wide.dot[y][x]);
    snprintf(path, sizeof path, "%s/%s.bmp", folder, name);
    SDL_SaveBMP(s, path);
    SDL_DestroySurface(s);
}

static void step(uint8_t buttons) {
    memset(game.actors, 0, sizeof game.actors); /* nobody disturbs him */
    game_step(&game, &rom, buttons);
    game.throws = false, game.turn = 0;
}
static void steps(int n, uint8_t buttons) { while (n--) step(buttons); }
static void use(uint8_t buttons) { game.throws = true, step(buttons); }
static void swap(int way) { game.turn = (int8_t)way, step(0); }

static bool heard(uint8_t sound) {
    for (int i = 0; i < game.sound_count; i++)
        if (game.sounds[i] == sound) return true;
    return false;
}

/* He stands in the woods with all there is. */
static void begin(int weapon) {
    memset(&game, 0, sizeof game);
    game_start(&game, &rom);
    game_enter(&game, KIND_WOODS, 0, 0);
    for (int i = 0; i < 1000 && (game.mode != MODE_PLAY || game.dark); i++) step(0);
    for (int i = 0; i < (int)CHANGE_COUNT; i++) change_set(&game, (Change)i, i != CHANGE_CRT);
    steps(30, 0);
    game.weapons = 0x7F, game.things = 0x0F, game.laurels = 4, game.garlic = 2, game.hearts = 50;
    game.weapon = (uint8_t)weapon;
    check(game.mode == MODE_PLAY && game.simon.state == SIMON_STANDS, "he doesn't stand there", game.simon.state);
}

static void throwing(void) {
    static const int COST[WEAPON_COUNT] = { [WEAPON_SILVER_KNIFE] = 1, [WEAPON_GOLDEN_KNIFE] = 2, [WEAPON_DIAMOND] = 1, [WEAPON_SACRED_FLAME] = 1 };
    for (int w = WEAPON_DAGGER; w < WEAPON_COUNT; w++) {
        begin(w);
        use(0);
        const bool stays = w == WEAPON_OAK_STAKE || w == WEAPON_LAURELS;
        check((game.thrown[0].type == w) == !stays, "it doesn't fly, or it should not", w);
        check(game.hearts == 50 - COST[w], "wrong price", w);
        check(!game.whip_move.out, "the whip comes too", w);
        check((game.simon.state == SIMON_WHIPS) == !stays, "his arm", w);
        check(heard(SOUND_REFUSED) == (w == WEAPON_OAK_STAKE), "the refusal's sound", w);
        check(game.laurels == 4 - (w == WEAPON_LAURELS) && game.garlic == 2 - (w == WEAPON_GARLIC), "the count", w);
        steps(30, 0);
        check(game.simon.state == SIMON_STANDS, "his arm stays up", game.simon.state);
    }
    begin(WEAPON_GOLDEN_KNIFE);
    game.hearts = 1;
    use(0);
    check(!game.thrown[0].type && game.hearts == 1 && heard(SOUND_REFUSED), "he throws without hearts", game.hearts);
    begin(WEAPON_DAGGER);
    use(0), steps(14, 0), use(0);
    check(!game.thrown[1].type && !heard(SOUND_REFUSED), "two daggers, or a refusal for the second", 0);
    begin(WEAPON_NONE);
    use(0);
    check(!game.thrown[0].type && heard(SOUND_REFUSED), "nothing in his hand", 0);
}

static void postures(void) {
    begin(WEAPON_SILVER_KNIFE);
    const int high = game.simon.y;
    steps(5, BUTTON_DOWN);
    use(BUTTON_DOWN);
    check(game.thrown[0].type && game.thrown[0].y == high + 4, "it doesn't fly low", game.thrown[0].y - high);
    steps(5, BUTTON_DOWN);
    picture("kneels");
    steps(30, BUTTON_DOWN);
    check(game.simon.state == SIMON_KNEELS && game.simon.y == high + 4, "he doesn't kneel on", game.simon.state);
    steps(5, 0);
    check(game.simon.state == SIMON_STANDS && game.simon.y == high, "he doesn't stand up", game.simon.y - high);
    begin(WEAPON_SILVER_KNIFE);
    step(BUTTON_JUMP), steps(10, 0), use(0);
    check(game.thrown[0].type && game.simon.state == SIMON_WHIPS && game.simon.y < high, "not in a jump", game.simon.state);
    steps(80, 0);
    check(game.simon.state == SIMON_STANDS && game.simon.y == high, "he doesn't land", game.simon.y - high);
    begin(WEAPON_SILVER_KNIFE);
    steps(10, BUTTON_RIGHT), use(BUTTON_RIGHT);
    check(game.thrown[0].type && !game.simon.speed_x, "not while he walks", 0);
    begin(WEAPON_LAURELS);
    steps(10, BUTTON_RIGHT), use(BUTTON_RIGHT);
    check(game.laurel_for && game.simon.state == SIMON_WALKS, "laurels stop him", game.simon.state);
}

static void up(void) {
    for (int on = 0; on < 2; on++) {
        begin(WEAPON_SILVER_KNIFE);
        change_set(&game, CHANGE_UP, on);
        step(BUTTON_UP | BUTTON_WHIP);
        check(game.whip_move.out == on && (game.thrown[0].type != 0) == !on, "up and whip", on);
    }
}

static void swapping(void) {
    begin(WEAPON_DAGGER);
    for (int i = 0; i < 18; i++) {
        check(game.weapon == i % 9 + 1, "another weapon comes", game.weapon);
        swap(1);
        check(game.swap_shows == SWAP_SHOWS - 1 || game.swap_shows == SWAP_SHOWS, "the row doesn't show", game.swap_shows);
    }
    for (int i = 0; i < 9; i++) swap(-1), check(game.weapon == 9 - i, "back, another weapon comes", game.weapon);
    game.laurels = game.garlic = 0;
    swap(-1);
    check(game.weapon == WEAPON_OAK_STAKE, "empty ones aren't skipped", game.weapon);
    game.weapons = HAS_HOLY_WATER, game.weapon = WEAPON_NONE;
    swap(1);
    check(game.weapon == WEAPON_HOLY_WATER, "nothing comes into an empty hand", game.weapon);
    swap(1);
    check(game.weapon == WEAPON_HOLY_WATER, "the only one goes away", game.weapon);
    game.weapons = 0, game.weapon = WEAPON_NONE, game.swap_shows = 0;
    swap(1);
    check(game.weapon == WEAPON_NONE && !game.swap_shows, "something out of nothing", game.weapon);
    begin(WEAPON_HOLY_WATER);
    swap(1);
    steps(3, 0), picture("slides"), steps(12, 0), picture("row");
    change_set(&game, CHANGE_HUD, false), picture("row-old-bar"), change_set(&game, CHANGE_HUD, true);
    steps(SWAP_SHOWS, 0);
    check(!game.swap_shows, "the row stays", game.swap_shows);
    /* In the menus the same buttons turn pages. */
    step(BUTTON_START), step(0);
    const int weapon = game.weapon, page = game.menu.page;
    swap(1);
    check(game.weapon == weapon && game.menu.page != page, "it swaps in the menu", game.weapon);
    /* The stake, as in a mansion. */
    for (int more = 0; more < 2; more++) {
        begin(WEAPON_OAK_STAKE);
        game.kind = KIND_MANSION;
        if (!more) game.weapons = HAS_STAKE, game.things = 0;
        check(weapon_throw(&game) == THROW_FLIES && game.thrown[0].type == WEAPON_OAK_STAKE && !(game.weapons & HAS_STAKE), "the stake", more);
        check(game.weapon == (more ? WEAPON_LAURELS : WEAPON_NONE), "what is in his hand after the stake", game.weapon);
    }
}

static void without(void) {
    begin(WEAPON_SILVER_KNIFE);
    for (int i = 0; i < (int)CHANGE_COUNT; i++) change_set(&game, (Change)i, false);
    use(0), swap(1);
    check(!game.thrown[0].type && game.weapon == WEAPON_SILVER_KNIFE && !game.swap_shows && game.simon.state == SIMON_STANDS, "without the switches they do something", game.weapon);
}

int main(int argc, char **argv) {
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    folder = argc > 2 ? argv[2] : NULL;
    throwing();
    postures();
    up();
    swapping();
    without();
    /* The row stays where it says. */
    static Dot dots[VIEW_H][VIEW_W];
    memset(dots, 0xFF, sizeof dots);
    SwapRow row = { .weapon = WEAPON_GARLIC, .laurels = 8, .garlic = 8, .name = "GOLDEN KNIFE" };
    memset(row.left, true, sizeof row.left);
    hud_draw_row(&rom, &row, 8, dots[0], VIEW_W);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (dots[y][x] != 0xFFFF && (x >= 8 + ROW_W || y >= ROW_H || y < HUD_H)) check(false, "the row leaves its place", y << 8 | x);
    printf("%d bad\n", bad);
    return bad > 0;
}
