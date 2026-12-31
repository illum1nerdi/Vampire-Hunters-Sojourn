/* Checks the five menus: all stands still behind them, only what he has can be chosen, things work as they say,
 * the map knows every place, and a saved game comes back as it was, while a broken one is refused.
 *
 * usage: menu_check ROM FOLDER     saves games there, and some pictures, one color number a dot */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "game/goods.h"
#include "game/render.h"
#include "game/save.h"
#include "platform/romfile.h"
#include "platform/saves.h"
#include "numbers.h"

static Rom rom;
static Game game;
static Picture frame;
static const char *folder;
static int bad;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%d)\n", what, number);
}

static void picture(const char *name) {
    char path[512];
    render_game(&game, &rom, &frame);
    snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    SDL_SaveFile(path, picture_numbers(&frame), NUMBERS);
}

/* The button goes down and up again. */
static void press(uint8_t buttons) {
    game_step(&game, &rom, buttons);
    if (game.wish == WISH_SAVE) saves_write(&game);
    if (game.wish == WISH_LOAD) saves_read(&game);
    render_game(&game, &rom, &frame);
    game_step(&game, &rom, 0);
}

static void wait_for_play(void) {
    for (int i = 0; i < 1000 && (game.front.part || game.mode != MODE_PLAY || game.dark); i++) game_step(&game, &rom, 0);
    check(game.mode == MODE_PLAY && !game.dark, "the game doesn't start", game.mode);
}

static void begin(int kind, int area, int section) {
    const Game had = game;
    memset(&game, 0, sizeof game);
    memcpy(game.slots, had.slots, sizeof game.slots);
    game_start(&game, &rom);
    game_enter(&game, kind, area, section);
    wait_for_play();
    for (int i = 0; i < GROUP_COUNT; i++) change_set_group(&game, (ChangeGroup)i, true);
    change_set(&game, CHANGE_MENUS, true);
    for (int i = 0; i < 30; i++) game_step(&game, &rom, 0); /* he lands */
}

static void open_page(MenuPage page) {
    if (game.mode != MODE_MENU) press(BUTTON_START);
    check(game.mode == MODE_MENU, "the menu doesn't open", page);
    for (int i = 0; i < PAGE_COUNT && game.menu.page != page; i++) {
        game.turn = 1;
        game_step(&game, &rom, 0);
        game.turn = 0;
        press(0);
    }
    check(game.menu.page == page, "the page doesn't come", page);
}

static void own_all(void) {
    game.weapons = 0x7F;
    game.relics = 0x1F | RED_CRYSTAL;
    game.things = 0x0F;
    game.laurels = 5, game.garlic = 7;
    game.whip = WHIP_FLAME;
    game.hearts = 248, game.experience = 120, game.level = 3, game.day = 5;
}

/* What an SNES color can still have of each light behind the box: 3 parts of 8. */
static bool dimmed(Dot dot) {
    enum { MOST = 31 * 3 / 8 };
    return (dot >> 10 & 31) <= MOST && (dot >> 5 & 31) <= MOST && (dot & 31) <= MOST;
}

/* The pictures behind keep 13 of the NES's colors at most, all of the darkest row, and dim ones of the SNES's. The box has its own,
 * and its small pictures the SNES's. */
static void colors_fit(int number) {
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const Dot c = frame.dot[y][x];
            const bool inside = x >= 16 && x < 240 && y >= 16 && y < 224;
            if (inside ? c & SNES_COLOR || c == BLACK || c == 0x11 || c == 0x15 || c == 0x20 || c == 0x10 || c == 0x00 || c == 0x16 : c & SNES_COLOR ? dimmed(c) : c < 0x10) continue;
            check(false, inside ? "a color that the box hasn't" : "a bright color behind it", number << 8 | c);
            return;
        }
}

static void pages(void) {
    static const char *const NAMES[PAGE_COUNT] = { "inventory", "journal", "map", "options", "save" };
    begin(KIND_TOWN, 0, 0);
    own_all();
    JournalSource source;
    for (int i = 0; journal_source(i, &source); i++) journal_hear(&game, source.text);
    const Game before = game;
    for (int page = 0; page < PAGE_COUNT; page++) {
        open_page((MenuPage)page);
        picture(NAMES[page]);
        colors_fit(page);
        for (int i = 0; i < 200; i++) game_step(&game, &rom, 0);
    }
    game.turn = 1;
    game_step(&game, &rom, 0);
    check(game.menu.page == PAGE_INVENTORY, "the next page isn't the first again", game.menu.page);
    game.turn = -1;
    game_step(&game, &rom, 0);
    check(game.menu.page == PAGE_SAVE, "the page before isn't the last", game.menu.page);
    game.turn = 0;
    open_page(PAGE_JOURNAL);
    for (int i = 0; i < journal_count(&game); i++) {
        for (int n = 0; n < journal_entry(&game, i).notes; n++) {
            check(game.menu.clue == i && game.menu.note == n, "the journal is elsewhere", i);
            colors_fit(100 + i);
            if (i == 12 && !n) picture("journal-later");
            press(BUTTON_WHIP);
        }
        check(game.menu.note == 0, "the notes don't go around", i);
        press(BUTTON_DOWN);
    }
    press(BUTTON_JUMP);
    check(game.mode == MODE_PLAY, "the menu doesn't shut", 0);
    check(!memcmp(before.actors, game.actors, sizeof game.actors) == !memcmp(&before.simon, &game.simon, sizeof game.simon) && before.minute == game.minute && before.hour == game.hour, "someone moves, or the time", 0);
    check(game.simon.state == SIMON_STANDS && !game.whip_move.out, "the button that shuts it does more", game.simon.state);
    begin(KIND_TOWN, 0, 0);
    open_page(PAGE_JOURNAL);
    picture("journal-empty");
    begin(KIND_TOWN, 0, 0);
    change_set(&game, CHANGE_MENUS, false);
    press(BUTTON_START);
    check(game.mode == MODE_STATUS, "without the switch it isn't the original's box", game.mode);
}

static void things(void) {
    begin(KIND_TOWN, 0, 0);
    game.weapons = HAS_HOLY_WATER, game.relics = 0, game.things = 0;
    open_page(PAGE_INVENTORY);
    press(BUTTON_RIGHT);
    check(game.menu.item == 0, "he can choose what he hasn't", game.menu.item);
    press(BUTTON_DOWN);
    press(BUTTON_WHIP);
    check(game.weapon == WEAPON_HOLY_WATER, "holy water isn't taken", game.weapon);
    press(BUTTON_WHIP);
    check(game.weapon == WEAPON_NONE, "holy water isn't put away", game.weapon);
    press(BUTTON_START);
    own_all();
    open_page(PAGE_INVENTORY);
    /* Every thing can be reached, by going through each row. */
    uint32_t reached = 0;
    for (int row = 0; row < 4; row++) {
        for (int i = 0; i < 8; i++) {
            char name[24];
            reached |= 1u << game.menu.item;
            snprintf(name, sizeof name, "item-%d", game.menu.item);
            picture(name);
            press(BUTTON_RIGHT);
        }
        press(BUTTON_DOWN);
    }
    check(reached == (1u << 18) - 1, "some things can't be reached", (int)reached);
    for (int herb = WEAPON_LAURELS; herb <= WEAPON_GARLIC; herb++) {
        uint8_t *count = herb == WEAPON_LAURELS ? &game.laurels : &game.garlic;
        const int had = *count;
        game.weapon = (uint8_t)herb;
        if (game.mode == MODE_MENU) press(BUTTON_START);
        open_page(PAGE_INVENTORY);
        press(BUTTON_WHIP);
        check(*count == had - 1 && game.mode == MODE_PLAY, "it isn't used", herb);
        check(herb == WEAPON_LAURELS ? game.laurel_for : game.thrown[0].type == WEAPON_GARLIC, "it doesn't work", herb);
        *count = 0;
        open_page(PAGE_INVENTORY);
        press(BUTTON_WHIP);
        check(!*count && game.mode == MODE_MENU, "he uses what he hasn't", herb);
    }
}

static void options(void) {
    static const uint8_t COUNT[OPTION_COUNT] = { 2, 4, 2, 2, 2, 4, 2, 2, 2, 3, 4, 1 };
    begin(KIND_TOWN, 0, 0);
    open_page(PAGE_OPTIONS);
    for (int o = 0; o < OPTION_COUNT; o++) {
        char name[24];
        snprintf(name, sizeof name, "option-%d", o);
        picture(name);
        check(game.menu.option == o, "another option", o);
        for (int i = 1; i <= COUNT[o]; i++) {
            game_step(&game, &rom, BUTTON_RIGHT);
            check(game.option[o] == i % COUNT[o] && (game.wish == WISH_OPTION) == (o != OPTION_QUIT), "it doesn't change", o);
            game_step(&game, &rom, 0);
        }
        press(BUTTON_DOWN);
    }
    game.option[OPTION_CRT] = OPTION_OFF;
    press(BUTTON_DOWN), press(BUTTON_RIGHT);
    check(game.option[OPTION_SIGNAL] == 0, "the signal changes without a CRT", 0);
    game.option[OPTION_PLAY] = OPTION_OFF;
    for (int i = OPTION_SIGNAL; i < OPTION_UP; i++) press(BUTTON_DOWN);
    press(BUTTON_RIGHT);
    check(game.menu.option == OPTION_UP && game.option[OPTION_UP] == 0, "up and whip changes without Modern Play", game.menu.option);
    picture("option-up-idle");
    while (game.menu.option != OPTION_QUIT) press(BUTTON_DOWN);
    press(BUTTON_WHIP), press(BUTTON_JUMP);
    check(game.mode == MODE_MENU && !game.front.part && !game.menu.sure, "no isn't no", 0);
    press(BUTTON_WHIP), press(BUTTON_WHIP);
    check(game.front.part != FRONT_NONE, "he can't quit", 0);
    for (int i = 0; i < 8; i++) {
        game_step(&game, &rom, 0);
        check(game.front.part == FRONT_MENU, "quitting doesn't lead to the main menu", i);
    }
}

/* In a place's middle, as if he had walked there. */
static void stand(int kind, int area, int section, int x, int y) {
    game.kind = (uint8_t)kind, game.area = (uint8_t)area, game.section = (uint8_t)section;
    game.view_x = (uint16_t)(x * SCREEN_WIDTH), game.view_y = (uint16_t)(y * SCREEN_HEIGHT);
    game.simon.x = game.simon.y = 0x80;
    atlas_see(&game);
}

static int walk_all(int kind, int from, int to) {
    int places = 0;
    for (int area = from; area <= to; area++) {
        const unsigned record = world_area(&rom, kind, area);
        for (int s = 0; s <= world_last_section(&rom, record); s++) {
            const Room room = world_room(&rom, kind, record, s);
            for (int y = 0; y < room.height; y++)
                for (int x = 0; x < room.width; x++) {
                    stand(kind, area, s, x, y);
                    places += atlas_knows(&game);
                }
        }
    }
    return places;
}

static void maps(void) {
    static const uint8_t LAST[6] = { 6, 4, 9, 4, 3, 0 };
    check(atlas_fits(&rom), "the map isn't as the ROM has it", 0);
    begin(KIND_WOODS, 0, 2);
    open_page(PAGE_MAP);
    picture("map-start");
    press(BUTTON_START);
    const Seen seen = game.seen;
    for (int area = 6; area <= 10; area++) {
        char name[24];
        walk_all(KIND_MANSION, area, area);
        stand(KIND_MANSION, area, 0, 0, 1);
        open_page(PAGE_MAP);
        snprintf(name, sizeof name, "mansion-%d", area);
        picture(name);
        press(BUTTON_START);
    }
    game.seen = seen;
    int places = 0;
    for (int kind = 0; kind < 6; kind++) places += walk_all(kind, 0, LAST[kind]);
    check(places > 200, "places are missing", places);
    for (int door = 0; door <= LAST[KIND_MANSION]; door++) {
        char name[24];
        stand(KIND_MANSION, door, 0, 0, 0);
        open_page(PAGE_MAP);
        snprintf(name, sizeof name, "door-%d", door);
        picture(name);
        press(BUTTON_START);
    }
    stand(KIND_WOODS, 0, 0, 0, 0);
    open_page(PAGE_MAP);
    /* From end to end, and to every place in between. */
    int steps = 0;
    while (steps < 200 && atlas_move(&game, -1, 0)) steps++;
    picture("map-left");
    uint8_t been[80] = { 0 };
    unsigned chance = 1;
    for (int i = 0; i < 20000; i++) {
        been[game.menu.place] = 1;
        static const int8_t WAYS[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
        const int way = (int)((chance = chance * 1103515245u + 12345u) >> 16 & 3);
        atlas_move(&game, WAYS[way][0], WAYS[way][1]);
        if (i % 500 == 0) {
            char name[24];
            snprintf(name, sizeof name, "map-%d", i / 500);
            if (i < 5000) picture(name);
        }
    }
    int count = 0;
    for (size_t i = 0; i < sizeof been; i++) count += been[i];
    check(count > 50, "the cursor can't reach all places", count);
    while (steps < 400 && atlas_move(&game, 1, 0)) steps++;
    picture("map-right");
    render_game(&game, &rom, &frame);
    colors_fit(0);
}

static bool same(const Game *a, const Game *b) {
    return a->back.kind == b->back.kind && a->back.area == b->back.area && a->back.section == b->back.section && a->day == b->day && a->hour == b->hour && a->minute == b->minute && a->night == b->night
        && a->level == b->level && a->experience == b->experience && a->health == b->health && a->health_most == b->health_most && a->lives == b->lives && a->hearts == b->hearts
        && a->whip == b->whip && a->weapon == b->weapon && a->relic == b->relic && a->laurels == b->laurels && a->garlic == b->garlic && a->weapons == b->weapons && a->relics == b->relics
        && a->things == b->things && !memcmp(&a->seen, &b->seen, sizeof a->seen) && !memcmp(&a->journal, &b->journal, sizeof a->journal);
}

static void saving(void) {
    uint8_t data[SAVE_MOST], broken[SAVE_MOST];
    begin(KIND_WOODS, 2, 0);
    memset(game.slots, 0, sizeof game.slots);
    for (int i = 0; i < SLOTS; i++) {
        char path[512];
        snprintf(path, sizeof path, "%s/save%d.dat", folder, i + 1);
        SDL_RemovePath(path);
    }
    saves_at(folder);
    saves_look(&game);
    check(!menu_has_saved(&game), "there is a game before one is saved", 0);
    own_all();
    game.night = true, game.hour = 20, game.minute = 33, game.health = 21, game.health_most = 64, game.lives = 2, game.weapon = WEAPON_DIAMOND, game.relic = RELIC_EYE;
    journal_hear(&game, 0x38);
    const Game was = game;
    open_page(PAGE_SAVE);
    press(BUTTON_WHIP);
    check(game.menu.said == 1 && game.slots[0].state == SLOT_FULL && game.slots[0].level == 3 && game.slots[0].hour == 20, "it isn't saved", game.menu.said);
    picture("saved");
    press(BUTTON_WHIP);
    check(game.menu.sure && game.menu.said == 0, "it doesn't ask before it replaces a game", 0);
    picture("save-asks");
    press(BUTTON_JUMP);
    check(!game.menu.sure && game.mode == MODE_MENU, "no isn't no", 1);
    /* Back at the title. */
    const uint64_t changes = game.changes;
    game_title(&game);
    game.changes = changes;
    for (int i = 0; i < 5; i++) press(0);
    press(BUTTON_START);
    for (int i = 0; i < 10; i++) press(0);
    picture("title-menu");
    check(front_chooses(&game) && game.front.offers && game.front.chosen == LINE_CONTINUE, "the title doesn't offer to continue", game.front.part);
    press(BUTTON_UP);
    press(0);
    picture("title-quit");
    press(BUTTON_JUMP);
    check(game.front.chosen == LINE_QUIT && game.wish != WISH_QUIT, "the last line isn't the end", game.front.chosen);
    game_step(&game, &rom, BUTTON_START);
    check(game.wish == WISH_QUIT, "he can't end the game", game.wish);
    game_step(&game, &rom, 0);
    press(BUTTON_UP), press(BUTTON_START);
    check(game.front.part == FRONT_LOADS, "the saved games don't come", game.front.part);
    picture("title-loads");
    press(BUTTON_JUMP);
    check(game.front.part == FRONT_MENU, "he can't leave them", game.front.part);
    for (int i = 0; i < 10; i++) press(0);
    press(BUTTON_DOWN), press(BUTTON_DOWN), press(BUTTON_WHIP), press(BUTTON_UP);
    picture("title-password");
    press(BUTTON_WHIP);
    check(game.front.part == FRONT_ENTER && game.menu.slot == 0, "no way to the passwords", game.front.part);
    game_title(&game);
    for (int i = 0; i < 5; i++) press(0);
    press(BUTTON_START);
    for (int i = 0; i < 10; i++) press(0);
    /* Continue takes the one saved last, not the first. */
    game.slots[2] = game.slots[0], game.last_slot = 2;
    game_step(&game, &rom, BUTTON_START);
    check(game.wish == WISH_LOAD && game.menu.slot == 2, "it's another game that goes on", game.menu.slot);
    game.slots[2].state = SLOT_EMPTY;
    game_step(&game, &rom, 0);
    press(BUTTON_WHIP);
    check(!game.front.part, "the game doesn't go on", game.front.part);
    wait_for_play();
    Game now = game;
    now.minute = was.minute; /* it goes on */
    check(same(&was, &now), "something is lost", 0);
    check(game.kind == KIND_WOODS && game.area == 2 && game.simon.x == was.back.x && game.view_x == was.back.view_x, "he is elsewhere", game.area);
    /* A broken file never gets in, and changes nothing. */
    const size_t size = save_write(&was, data);
    for (size_t i = 0; i < size; i++) {
        memcpy(broken, data, size);
        broken[i] ^= (uint8_t)(1 << i % 8);
        const Game before = game;
        check(!save_read(&game, broken, size) && !memcmp(&before, &game, sizeof game) && save_slot(broken, size).state == SLOT_BROKEN, "a broken game is taken", (int)i);
        check(!save_read(&game, data, i) && !memcmp(&before, &game, sizeof game), "half a game is taken", (int)i);
    }
    check(save_read(&game, data, size), "a whole one isn't", 0);
    /* A house has its town's name, and he comes back into it. */
    begin(KIND_TOWN, 0, 0);
    game.mode = MODE_DOOR;
    game.area = 12;
    game.section = 0;
    game.door.view_x = 100, game.door.view_y = SCREEN_HEIGHT, game.door.x = 0x40, game.door.y = 171;
    wait_for_play();
    for (int i = 0; i < 30; i++) game_step(&game, &rom, 0);
    const size_t house = save_write(&game, data);
    check(save_slot(data, house).area == 0 && save_read(&game, data, house) && game.area == 12, "the house isn't saved", game.area);
    /* A folder that isn't there. */
    wait_for_play();
    saves_at("no/such/folder");
    open_page(PAGE_SAVE);
    press(BUTTON_WHIP), press(BUTTON_WHIP);
    check(game.menu.said == 2, "it doesn't say that it failed", game.menu.said);
    saves_at(NULL);
}

/* Select shows the map at once, from play and from any page, and shuts it again. Without the menus it stops all. */
static void map_button(void) {
    begin(KIND_TOWN, 0, 0);
    press(BUTTON_SELECT);
    check(game.mode == MODE_MENU && game.menu.page == PAGE_MAP, "Select doesn't show the map", game.menu.page);
    press(BUTTON_SELECT);
    check(game.mode == MODE_PLAY, "Select doesn't shut the map", game.mode);
    for (int page = 0; page < PAGE_COUNT; page++) {
        if (page == PAGE_MAP) continue;
        press(BUTTON_START);
        check(game.menu.page == PAGE_INVENTORY, "Start doesn't show his things first", game.menu.page);
        open_page((MenuPage)page);
        press(BUTTON_SELECT);
        check(game.mode == MODE_MENU && game.menu.page == PAGE_MAP, "Select doesn't lead to the map from page", page);
        press(BUTTON_SELECT);
        check(game.mode == MODE_PLAY, "the map stays after page", page);
    }
    change_set(&game, CHANGE_MENUS, false);
    press(BUTTON_SELECT);
    check(game.mode == MODE_PAUSE, "Select doesn't stop all in the original's way", game.mode);
    press(BUTTON_SELECT);
    check(game.mode == MODE_PLAY, "the pause doesn't end", game.mode);
}

int main(int argc, char **argv) {
    const char *error = NULL;
    if (argc != 3 || !romfile_find(&rom, argv[1], &error)) {
        fprintf(stderr, "%s\n", error ? error : "usage: menu_check ROM FOLDER");
        return 2;
    }
    folder = argv[2];
    pages();
    things();
    options();
    maps();
    map_button();
    saving();
    if (!bad) printf("the menus are right\n");
    return bad > 0;
}
