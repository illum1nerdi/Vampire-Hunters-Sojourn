/* Checks the new game's box for people and merchants: every text can be read to its end, all stands still
 * meanwhile, each trade costs what it should and only when it goes through, and the switches for it work.
 *
 * usage: dialog_check ROM [FOLDER]     writes some pictures there, one color number a dot */
#include <stdio.h>
#include <string.h>

#include "game/goods.h"
#include "game/render.h"
#include "game/words.h"
#include "platform/romfile.h"
#include "numbers.h"

static Rom rom;
static Game game;
static Picture frame;
static const char *folder;
static int bad;

static void check(bool good, const char *what, int number) {
    if (!good && bad++ < 20) printf("BAD: %s (%d)\n", what, number);
}

static void save(const char *name) {
    char path[512];
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fwrite(picture_numbers(&frame), 1, NUMBERS, file);
    fclose(file);
}

static void step(uint8_t buttons) {
    game_step(&game, &rom, buttons);
    render_game(&game, &rom, &frame);
}

/* In a house or a town, with nobody near yet and all changes on. */
static void begin(int area) {
    game_start(&game, &rom);
    if (area) game_enter(&game, KIND_TOWN, area, 0);
    for (int i = 0; i < 600 && (game.mode != MODE_PLAY || game.dark); i++) game_step(&game, &rom, 0);
    for (int i = 0; i < GROUP_COUNT; i++) change_set_group(&game, (ChangeGroup)i, true);
    check(game.mode == MODE_PLAY && !game.dark, "the game doesn't start", area);
}

static void speak(BoxKind kind, uint8_t who, uint8_t text, uint8_t goods) {
    step(0); /* the button is up */
    box_open(&game.box, kind, text, goods);
    game.box.who = who;
    game.near_someone = 2;
    step(BUTTON_WHIP);
    check(game.mode == MODE_TALK && game.box.modern, "the box doesn't open", text);
    step(0);
}

static int frames_until_shut(void) {
    int i = 0;
    for (; i < 5000 && game.mode == MODE_TALK; i++) step(i % 40 == 39 ? BUTTON_WHIP : 0);
    return i;
}

/* With the new words and without. */
static void texts(bool new) {
    enum { TEXTS = 0x79 };
    begin(0);
    change_set(&game, CHANGE_WORDS, new);
    for (int text = 0; text < TEXTS; text++) {
        speak(BOX_TALK, ACTOR_WOMAN, (uint8_t)text, 0);
        const Game before = game;
        int signs = 0, letters = 0, pages = 0;
        for (int i = 0; i < 5000 && game.mode == MODE_TALK; i++) {
            const int was = game.box.signs, page = game.box.page;
            step(i % 200 == 199 ? BUTTON_WHIP : 0);
            if (game.mode == MODE_TALK && game.box.page != page) pages++;
            if (game.box.page == page && game.box.signs > was) signs += game.box.signs - was;
        }
        uint8_t out[TEXT_MOST];
        int count = box_text(&rom, (uint8_t)text, out);
        const char *words = new ? words_new((uint8_t)text) : NULL;
        if (words) {
            count = (int)strlen(words);
            for (int i = 0; i < count; i++) letters += words[i] != ' ' && words[i] != '|';
            check(!before.box.page && !pages, "new words need a second page", text);
        } else
            for (int i = 0; i < count; i++) letters += out[i] != TEXT_LINE && out[i] != 0;
        check(game.mode == MODE_PLAY, "the box doesn't shut", text);
        /* Spaces come and go with the lines, and up to two dashes. The first sign may show before the count starts. */
        check(signs + 3 >= letters && signs <= count + 2, "signs are missing", text);
        check(!memcmp(before.actors, game.actors, sizeof game.actors) && before.simon.x == game.simon.x && before.minute == game.minute && before.minute_wait == game.minute_wait, "someone moves, or the time", text);
    }
    if (new) {
        static const uint8_t SHOWN[] = { 0x24, 0x3A, 0x57, 0x18 };
        for (size_t i = 0; i < sizeof SHOWN; i++) {
            char name[32];
            speak(BOX_TALK, SHOWN[i] == 0x3A ? ACTOR_SIGN : ACTOR_ELDER, SHOWN[i], 0);
            step(BUTTON_WHIP);
            snprintf(name, sizeof name, "words-%02X", SHOWN[i]);
            save(name);
            step(0), step(BUTTON_JUMP);
        }
        return;
    }
    speak(BOX_TALK, ACTOR_ELDER, 0x24, 0);
    step(BUTTON_WHIP);
    save("talk-first");
    step(0), step(BUTTON_WHIP), step(0), step(BUTTON_WHIP), step(0);
    save("talk-last");
    frames_until_shut();
    speak(BOX_TALK, ACTOR_ELDER, 0x24, 0);
    step(BUTTON_JUMP);
    check(game.mode == MODE_PLAY, "the jump button doesn't leave", 0);
}

static void others(void) {
    begin(0);
    game.health = 5;
    speak(BOX_HEAL, ACTOR_PRIEST, 0x31, 0);
    step(0);
    save("heal");
    frames_until_shut();
    check(game.health == game.health_most, "the priest doesn't heal him", game.health);
    game.laurels = 0;
    speak(BOX_GIFT, ACTOR_GIVER, 0, 1);
    check(game.laurels == 4 && game.things & HAS_LAURELS, "no gift", game.laurels);
    bool heard = false;
    for (int i = 0; i < 5000 && game.mode == MODE_TALK; i++) {
        step(i % 40 == 39 ? BUTTON_WHIP : 0);
        for (int j = 0; j < game.sound_count; j++) heard |= game.sounds[j] == SOUND_FOUND;
    }
    check(heard, "the gift has no sound", 0);
    speak(BOX_FERRY, ACTOR_FERRYMAN, 0x0B, 0);
    frames_until_shut();
    check(game.ferry_goes, "the ferry doesn't go", 0);
}

/* Presses yes. Returns whether it was sold. */
static bool buys(uint8_t goods) {
    const int before = game.hearts, price = goods_price(&rom, goods);
    speak(BOX_SHOP, ACTOR_MERCHANT, goods_text(&rom, goods), goods);
    check(!game.box.yes, "yes is chosen at first", goods);
    step(BUTTON_LEFT), step(0), step(BUTTON_WHIP), step(0);
    const bool sold = game.box.sold;
    check(game.hearts == before - (sold ? price : 0), "wrong price", goods);
    step(BUTTON_JUMP), step(0);
    check(game.mode == MODE_PLAY, "the shop doesn't shut", goods);
    return sold;
}

static void trades(void) {
    static const uint8_t ALL[] = { SOLD_LAURELS, SOLD_GARLIC, SOLD_HOLY_WATER, SOLD_DAGGER, SOLD_STAKE, SOLD_CRYSTAL, SOLD_WHIPS, SOLD_WHIPS + 1, SOLD_WHIPS + 2 };
    begin(12);
    for (size_t i = 0; i < sizeof ALL; i++) {
        const uint8_t goods = ALL[i];
        const bool many = goods == SOLD_LAURELS || goods == SOLD_GARLIC;
        char name[32];
        game.weapons = game.relics = game.things = game.laurels = game.garlic = game.whip = 0;
        game.hearts = 20;
        check(!buys(goods), "sold for too few hearts", goods);
        game.hearts = 250;
        speak(BOX_SHOP, ACTOR_MERCHANT, 0, goods);
        snprintf(name, sizeof name, "shop-%d", goods);
        save(name);
        step(BUTTON_JUMP), step(0);
        check(buys(goods), "not sold", goods);
        game.hearts = 250;
        change_set(&game, CHANGE_OWNED, false);
        const Game kept = game;
        check(buys(goods), "the original would sell it again", goods);
        game = kept;
        change_set(&game, CHANGE_OWNED, true);
        check(buys(goods) == many, many ? "no two more" : "sold twice", goods);
    }
    for (int own = WHIP_LEATHER; own < WHIP_COUNT; own++)
        for (int sold = WHIP_THORN; sold <= WHIP_MORNING_STAR; sold++)
            for (int on = 0; on < 2; on++) {
                game.whip = (uint8_t)own;
                game.hearts = 250;
                change_set(&game, CHANGE_WHIPS, on);
                const bool did = buys((uint8_t)(SOLD_WHIPS + sold - WHIP_THORN)), should = sold > own || (sold < own && !on);
                check(did == should, "wrong about a whip", own * 100 + sold * 10 + on);
                check(game.whip == (did ? sold : own), "the wrong whip", own * 100 + sold * 10 + on);
            }
    game.whip = WHIP_CHAIN;
    game.relics = BLUE_CRYSTAL;
    game.hearts = 250;
    check(!buys(SOLD_CRYSTAL) && (game.relics & HAS_CRYSTAL) == BLUE_CRYSTAL, "a better crystal is gone", 0);
    speak(BOX_SHOP, ACTOR_MERCHANT, 0, SOLD_WHIPS);
    save("shop-worse");
    step(BUTTON_JUMP), step(0);
    game.hearts = 20;
    speak(BOX_SHOP, ACTOR_MERCHANT, 0, SOLD_WHIPS + 2);
    save("shop-poor");
    step(BUTTON_JUMP), step(0);
    game.hearts = 250;
    speak(BOX_SHOP, ACTOR_MERCHANT, 0, SOLD_WHIPS + 2);
    step(BUTTON_LEFT), step(0), step(BUTTON_WHIP), step(0);
    save("shop-sold");
}

/* He walks to the merchant himself. */
static void visit(void) {
    begin(12);
    const Actor *merchant = NULL;
    for (int i = 0; i < 400 && !game.near_someone; i++) {
        for (int j = 0; j < ACTORS; j++)
            if (game.actors[j].type == ACTOR_MERCHANT) merchant = &game.actors[j];
        step(!merchant ? 0 : merchant->x > game.simon.x ? BUTTON_RIGHT : BUTTON_LEFT);
    }
    check(game.near_someone, "he doesn't get to the merchant", game.simon.x);
    for (int i = 0; i < 8; i++) {
        step(0);
        check(game.near_someone, "the sign flickers", i);
    }
    save("near");
    step(BUTTON_WHIP), step(0);
    check(game.mode == MODE_TALK && game.box.kind == BOX_SHOP, "no trade", 0);
    save("trade");
    step(BUTTON_JUMP), step(0);
    change_set(&game, CHANGE_BOX, false);
    for (int i = 0; i < 4; i++) step(0);
    step(BUTTON_WHIP);
    check(game.mode == MODE_TALK && !game.box.modern, "the switch does nothing", 0);
}

int main(int argc, char **argv) {
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    if (argc > 2) folder = argv[2];
    texts(false);
    texts(true);
    others();
    trades();
    visit();
    printf(bad ? "%d things are wrong\n" : "the box for people and merchants is right\n", bad);
    return bad != 0;
}
