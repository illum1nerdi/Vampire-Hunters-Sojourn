#include "menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "goods.h"
#include "items.h"
#include "letters.h"
#include "weapons.h"

/* The colors of the original's status box. */
enum { BLUE = 0x11, RED = 0x15, WHITE = 0x20, GRAY = 0x10, DARK = 0x00 };
static const uint8_t FRAME[4] = { BLACK, BLUE, WHITE, RED };
enum { BOX_AT = 16, BOX_W = 224, BOX_H = 208, LEFT = 32, RIGHT = 224, COLS = 24, HEAD_Y = 24, HELP_Y = 208 };

/* ---- what he can have ---- */

typedef enum { WORN_WHIP, WORN_BAG, WORN_CROSS, IS_RELIC, IS_WEAPON } ItemKind;
enum { ROWS = 4 };
typedef struct { uint8_t kind, number, row, x; const char *name, *about; } Item;
/* In the original's order. What is said about them is what the original's rules do. */
static const Item ITEMS[] = {
    { WORN_WHIP, 0, 0, 40, NULL, NULL },
    { WORN_BAG, 0, 0, 176, "SILK BAG", "ROOM FOR 8 LAURELS INSTEAD OF 4." },
    { WORN_CROSS, 0, 0, 200, "MAGIC CROSS", "THE CASTLE OPENS FOR IT, THE FIVE PARTS AND THE RED CRYSTAL." },
    { IS_RELIC, RELIC_RIB, 1, 40, "DRACULA'S RIB", "A SHIELD. IT TURNS BACK FIREBALLS FROM THE FRONT." },
    { IS_RELIC, RELIC_HEART, 1, 64, "DRACULA'S HEART", "SHOW IT TO THE FERRYMAN TO BE TAKEN TO BRAHM'S MANSION." },
    { IS_RELIC, RELIC_EYE, 1, 88, "DRACULA'S EYE", "SHOWS YOU WHERE BOOKS AND OTHER THINGS ARE HIDDEN." },
    { IS_RELIC, RELIC_NAIL, 1, 112, "DRACULA'S NAIL", "YOUR WHIP BREAKS THE BLOCKS THAT HOLY WATER BREAKS." },
    { IS_RELIC, RELIC_RING, 1, 136, "DRACULA'S RING", "OF NO USE BY ITSELF, BUT THE CASTLE OPENS ONLY FOR ALL FIVE PARTS." },
    { IS_RELIC, RELIC_CRYSTAL, 1, 160, NULL, NULL },
    { IS_WEAPON, WEAPON_DAGGER, 2, 40, "DAGGER", "FLIES A SHORT WAY. IT COSTS NOTHING TO THROW." },
    { IS_WEAPON, WEAPON_SILVER_KNIFE, 2, 64, "SILVER KNIFE", "HITS HALF AS HARD AS YOUR WHIP. A THROW COSTS 1 HEART." },
    { IS_WEAPON, WEAPON_GOLDEN_KNIFE, 2, 88, "GOLDEN KNIFE", "HITS AS HARD AS YOUR WHIP, AND BURNS. A THROW COSTS 2 HEARTS." },
    { IS_WEAPON, WEAPON_HOLY_WATER, 2, 112, "HOLY WATER", "BREAKS FALSE FLOORS AND WALLS. IT COSTS NOTHING." },
    { IS_WEAPON, WEAPON_DIAMOND, 2, 136, "DIAMOND", "BOUNCES OFF WALLS. A THROW COSTS 1 HEART." },
    { IS_WEAPON, WEAPON_SACRED_FLAME, 2, 160, "SACRED FLAME", "BURNS ON THE GROUND FOR A WHILE. A THROW COSTS 1 HEART." },
    { IS_WEAPON, WEAPON_OAK_STAKE, 2, 184, "OAK STAKE", "THROW IT AT THE ORB IN A MANSION. IT IS GOOD ONCE." },
    { IS_WEAPON, WEAPON_LAURELS, 3, 40, "LAURELS", "FOR ABOUT SIX SECONDS NOTHING CAN HURT YOU." },
    { IS_WEAPON, WEAPON_GARLIC, 3, 128, "GARLIC", "LEAVE IT IN A GRAVEYARD TO CALL A STRANGER." },
};
enum { ITEM_COUNT = sizeof ITEMS / sizeof *ITEMS };
static const uint8_t ROW_Y[ROWS] = { 72, 96, 120, 144 };
typedef struct { const char *name, *about; } About;
static const About WHIPS[WHIP_COUNT] = {
    { "LEATHER WHIP", "THE ONE YOU SET OUT WITH." },
    { "THORN WHIP", "HITS TWICE AS HARD AS THE LEATHER WHIP." },
    { "CHAIN WHIP", "HITS TWICE AS HARD AS THE THORN WHIP." },
    { "MORNING STAR", "HITS TWICE AS HARD AS THE CHAIN WHIP." },
    { "FLAME WHIP", "THE MORNING STAR ON FIRE. NO WHIP IS BETTER." },
};
static const About CRYSTALS[] = {
    { "WHITE CRYSTAL", "HOLD IT TO SEE FLOORS THAT ARE HIDDEN." },
    { "BLUE CRYSTAL", "KNEEL WITH IT WHERE A LAKE ENDS THE WAY, AND WAIT." },
    { "RED CRYSTAL", "KNEEL WITH IT AT DEBORAH CLIFF, AND WAIT FOR THE WIND." },
};

static bool has(const Game *g, int item) {
    const Item *i = &ITEMS[item];
    switch (i->kind) {
    case WORN_WHIP: return true;
    case WORN_BAG: return g->things & HAS_SILK_BAG;
    case WORN_CROSS: return g->things & HAS_SILVER_CROSS;
    case IS_RELIC: return i->number == RELIC_CRYSTAL ? g->relics & HAS_CRYSTAL : g->relics >> (i->number - 1) & 1;
    default: return weapon_owned(g, i->number);
    }
}

static About about(const Game *g, int item) {
    if (ITEMS[item].kind == WORN_WHIP) return WHIPS[g->whip];
    if (ITEMS[item].kind == IS_RELIC && ITEMS[item].number == RELIC_CRYSTAL) return CRYSTALS[(g->relics & HAS_CRYSTAL) / WHITE_CRYSTAL - 1];
    return (About){ ITEMS[item].name, ITEMS[item].about };
}

const char *menu_weapon_name(int weapon) {
    for (int i = 0; i < ITEM_COUNT; i++)
        if (ITEMS[i].kind == IS_WEAPON && ITEMS[i].number == weapon) return ITEMS[i].name;
    return "";
}

static bool worn(int item) { return ITEMS[item].kind < IS_RELIC; }
static bool in_use(const Game *g, int item) { return !worn(item) && ITEMS[item].number == (ITEMS[item].kind == IS_RELIC ? g->relic : g->weapon); }
static bool eaten(int item) { return ITEMS[item].kind == IS_WEAPON && ITEMS[item].number >= WEAPON_LAURELS; }

/* ---- the options ---- */

enum { VALUES_MOST = 4 };
typedef struct { const char *name, *value[VALUES_MOST], *about[VALUES_MOST]; } OptionRow;
static const OptionRow OPTIONS[OPTION_COUNT] = {
    [OPTION_CRT] = { "CRT FILTER", { "ON", "OFF" }, { "THE GLASS AND LINES OF AN OLD TELEVISION.", "PLAIN SQUARE DOTS." } },
    [OPTION_SIGNAL] = { "SIGNAL", { "RF", "RCA", "SVHS", "RGB" }, { "THE ANTENNA PLUG. SNOW, BLUR AND WRONG COLORS.", "THE YELLOW PLUG. SOFT, WITH COLORED EDGES.", "COLORS ON THEIR OWN WIRE. SHARP, NO FRINGES.", "EACH COLOR ON ITS OWN WIRE. THE CLEAREST." } },
    [OPTION_DISPLAY] = { "DISPLAY", { "FULLSCREEN", "WINDOW" }, { "THE WHOLE SCREEN.", "A WINDOW ON YOUR DESKTOP." } },
    [OPTION_WIDE] = { "WIDESCREEN", { "ON", "OFF" }, { "SHOWS MORE OF THE WORLD AT THE SIDES.", "THE SHAPE OF THE ORIGINAL'S PICTURE." } },
    [OPTION_ART] = { "MODERN ART", { "ON", "OFF" }, { "SHADED PEOPLE, A NEW LIFE BAR AND THE BLUE BOX FOR TALKING.", "THE ORIGINAL'S PEOPLE, LIFE BAR AND TEXT BOX." } },
    [OPTION_ENEMIES] = { "ENEMIES", { "ORIGINAL", "TRUE COLORS", "DARKER", "SNES COLORS" }, { "THE ORIGINAL'S SPRITES.", "REPAINTED, CLOSE TO THE ORIGINAL COLORS.", "REPAINTED IN DARKER, MOODIER COLORS.", "REPAINTED WITH THE SNES'S FINER SHADES." } },
    [OPTION_MUSIC] = { "MODERN MUSIC", { "ON", "OFF" }, { "THE ORIGINAL'S TUNES WITH A FULLER BAND.", "THE ORIGINAL'S MUSIC." } },
    [OPTION_PLAY] = { "MODERN PLAY", { "ON", "OFF" }, { "NEW RULES AND FIXES.", "THE ORIGINAL'S RULES." } },
    [OPTION_UP] = { "UP AND WHIP THROWS", { "ON", "OFF" }, { "UP AND THE WHIP'S BUTTON THROW THE SUB WEAPON TOO, AS IN THE ORIGINAL.", "ONLY THE SUB WEAPON'S OWN BUTTON THROWS IT." } },
    [OPTION_TEXT] = { "TEXT SPEED", { "FAST", "NORMAL", "SLOW" }, { "PEOPLE FINISH TALKING AT ONCE.", "THREE TIMES THE ORIGINAL'S PACE.", "THE ORIGINAL'S PACE." } },
    [OPTION_PAD] = { "CONTROLLER", { "AUTO", "XBOX", "PLAYSTATION", "SWITCH" }, { "THE GAME FINDS OUT WHICH CONTROLLER YOU HAVE.", "SHOWS THE SIGNS OF AN XBOX CONTROLLER.", "SHOWS THE SIGNS OF A PLAYSTATION CONTROLLER.", "SHOWS THE SIGNS OF A SWITCH CONTROLLER." } },
    [OPTION_QUIT] = { "QUIT GAME", { NULL }, { "BACK TO THE MAIN MENU. SAVE YOUR GAME FIRST." } },
};

static int value_count(int option) {
    int count = 0;
    while (count < VALUES_MOST && OPTIONS[option].value[count]) count++;
    return count;
}

/* What an option can't do without another one that is off, or NULL. */
static const char *lacks(const Game *g, int option) {
    if (option == OPTION_SIGNAL && g->option[OPTION_CRT] == OPTION_OFF) return "NEEDS THE CRT FILTER.";
    if (option == OPTION_UP && g->option[OPTION_PLAY] == OPTION_OFF) return "ALWAYS SO WITHOUT MODERN PLAY.";
    return NULL;
}

/* ---- each step ---- */

typedef struct { int right, down; bool yes, no; } Keys;

static Keys keys_of(const Game *g) {
    const uint8_t p = g->pressed;
    return (Keys){ !!(p & BUTTON_RIGHT) - !!(p & BUTTON_LEFT), !!(p & BUTTON_DOWN) - !!(p & BUTTON_UP), p & BUTTON_WHIP, p & BUTTON_JUMP };
}

static int around(int value, int by, int count) { return (value + by + count) % count; }

void menu_open(Game *g, MenuPage page) {
    Menu *m = &g->menu;
    *m = (Menu){ .page = (uint8_t)page, .slot = m->slot };
    for (int i = 0; i < ITEM_COUNT; i++)
        if (has(g, i) && in_use(g, i)) m->item = (uint8_t)i;
    atlas_open(g);
}

void menu_saved(Game *g, bool done, Slot now) {
    g->slots[g->menu.slot] = now;
    if (done) g->last_slot = g->menu.slot;
    g->menu.said = done ? 1 : 2;
    game_sound(g, done ? SOUND_BOUGHT : SOUND_REFUSED);
}

/* In a row to the next thing he has; up or down to the nearest one of the next row that has any. */
static bool move_item(Game *g, int right, int down) {
    const Item *from = &ITEMS[g->menu.item];
    int best = -1;
    if (right) {
        for (int i = around(g->menu.item, right, ITEM_COUNT); i != g->menu.item; i = around(i, right, ITEM_COUNT))
            if (ITEMS[i].row == from->row && has(g, i)) {
                best = i;
                break;
            }
    }
    for (int row = around(from->row, down, ROWS); down && best < 0 && row != from->row; row = around(row, down, ROWS))
        for (int i = 0; i < ITEM_COUNT; i++)
            if (ITEMS[i].row == row && has(g, i) && (best < 0 || abs(ITEMS[i].x - from->x) < abs(ITEMS[best].x - from->x))) best = i;
    if (best < 0) return false;
    g->menu.item = (uint8_t)best;
    return true;
}

/* False if it ends the menus: laurels and garlic work at once, and those need the game to go on. */
static bool inventory_step(Game *g, Keys k) {
    if ((k.right || k.down) && move_item(g, k.right, k.down)) game_sound(g, SOUND_CHOOSES);
    const int item = g->menu.item;
    if (!k.yes || worn(item)) return true;
    uint8_t *used = ITEMS[item].kind == IS_RELIC ? &g->relic : &g->weapon;
    if (!in_use(g, item)) *used = ITEMS[item].number;
    else if (!eaten(item)) *used = 0;
    else if (ITEMS[item].number == WEAPON_LAURELS ? g->laurels : g->garlic) {
        weapon_throw(g);
        return false;
    } else {
        game_sound(g, SOUND_REFUSED);
        return true;
    }
    game_sound(g, SOUND_CHOOSES);
    return true;
}

static void journal_step(Game *g, Keys k) {
    Menu *m = &g->menu;
    const int count = journal_count(g);
    if (!count) return;
    if (k.down) {
        m->clue = (uint8_t)around(m->clue, k.down, count);
        m->note = 0;
        game_sound(g, SOUND_CHOOSES);
    }
    const int notes = journal_entry(g, m->clue).notes, turn = k.yes ? 1 : k.right;
    if (!turn || notes < 2) return;
    m->note = (uint8_t)around(m->note, turn, notes);
    game_sound(g, SOUND_CHOOSES);
}

/* False if he quits. */
static bool options_step(Game *g, Keys k) {
    Menu *m = &g->menu;
    if (k.down) {
        m->option = (uint8_t)around(m->option, k.down, OPTION_COUNT);
        m->sure = false;
        game_sound(g, SOUND_CHOOSES);
        return true;
    }
    if (m->option == OPTION_QUIT) {
        if (!k.yes) return true;
        if (m->sure) return false;
        m->sure = true;
        game_sound(g, SOUND_CHOOSES);
        return true;
    }
    if (!k.right || lacks(g, m->option)) return true;
    uint8_t *value = &g->option[m->option];
    *value = (uint8_t)around(*value, k.right, value_count(m->option));
    g->wish = WISH_OPTION;
    game_sound(g, SOUND_CHOOSES);
    return true;
}

static bool slot_moves(Game *g, Keys k, int count) {
    Menu *m = &g->menu;
    if (!k.down) return false;
    m->slot = (uint8_t)around(m->slot, k.down, count);
    m->said = 0;
    m->sure = false;
    game_sound(g, SOUND_CHOOSES);
    return true;
}

static void save_step(Game *g, Keys k) {
    Menu *m = &g->menu;
    if (slot_moves(g, k, SLOTS) || !k.yes) return;
    if (g->slots[m->slot].state != SLOT_EMPTY && !m->sure) {
        m->sure = true;
        m->said = 0;
        game_sound(g, SOUND_CHOOSES);
        return;
    }
    m->sure = false;
    g->wish = WISH_SAVE;
}

bool menu_step(Game *g, const Rom *rom) {
    (void)rom;
    Menu *m = &g->menu;
    const Keys k = keys_of(g);
    const bool to_map = g->pressed & BUTTON_SELECT;
    if (g->pressed & BUTTON_START || (to_map && m->page == PAGE_MAP)) return false;
    if (to_map || g->turn) {
        m->page = (uint8_t)(to_map ? PAGE_MAP : around(m->page, g->turn, PAGE_COUNT));
        m->said = 0;
        m->sure = false;
        game_sound(g, SOUND_CHOOSES);
        return true;
    }
    if (k.no) {
        const bool stays = m->sure;
        m->sure = false;
        return stays;
    }
    switch (m->page) {
    case PAGE_INVENTORY: return inventory_step(g, k);
    case PAGE_JOURNAL: journal_step(g, k); break;
    case PAGE_MAP:
        if ((k.right || k.down) && atlas_move(g, k.right, k.right ? 0 : k.down)) game_sound(g, SOUND_CHOOSES);
        break;
    case PAGE_OPTIONS:
        if (options_step(g, k)) break;
        game_title(g);
        g->front.at_once = true;
        return true;
    default: save_step(g, k); break;
    }
    return true;
}

bool menu_has_saved(const Game *g) {
    for (int i = 0; i < SLOTS; i++)
        if (g->slots[i].state == SLOT_FULL) return true;
    return false;
}

LoadStep menu_load_step(Game *g) {
    enum { PASSWORD = SLOTS };
    Menu *m = &g->menu;
    const Keys k = keys_of(g);
    if (!k.no && (slot_moves(g, k, SLOTS + 1) || !(k.yes || g->pressed & BUTTON_START))) return LOAD_STAYS;
    if (k.no || m->slot == PASSWORD) {
        m->slot = 0; /* the page that saves has no fourth */
        return k.no ? LOAD_LEAVES : LOAD_TYPES;
    }
    if (g->slots[m->slot].state == SLOT_FULL) g->wish = WISH_LOAD;
    else game_sound(g, SOUND_REFUSED);
    return LOAD_STAYS;
}

/* ---- the picture ---- */

static Sheet sheet_at(const Rom *rom, int x, int y, Picture *out) { return (Sheet){ rom, { rom->chr, rom->chr }, x, y, out, FRAME }; }

/* One of the original's small pictures, in the box's colors. */
static void put_tile(const Sheet *s, uint8_t tile, int x, int y) { picture_tile(s->out, s->tiles.scene + tile * 16, FRAME, (Flip){ false, false }, x, y); }
static void put_icon(const Sheet *s, const Game *g, uint8_t tile, int x, int y) { items_put_icon(s->out, s->rom, tile, false, change_on(g, CHANGE_ITEMS), x, y); }

/* The original's own slanted numbers, as in its status box. A colon stands for itself, and - for the dash. */
static void put_numbers(const Sheet *s, const char *text, int x, int y) {
    static const uint8_t white[4] = { WHITE, WHITE, WHITE, WHITE };
    for (; *text; text++, x += 8)
        if (*text != ' ') picture_tile(s->out, s->tiles.scene + sign_of(*text) * 16, white, (Flip){ false, false }, x, y);
}

static void put_right(const Sheet *s, const char *text, int y, uint8_t color) { put_text(s, text, RIGHT - (int)strlen(text) * 8, y, color); }

/* Breaks lines between words. Returns how many there were. */
static int put_words(const Sheet *s, const char *text, int y, uint8_t color) {
    enum { APART = 10 };
    int lines = 0;
    while (*text) {
        int length = 0;
        for (int i = 0; i <= COLS; i++) {
            if (text[i] && text[i] != ' ') continue;
            length = i;
            if (!text[i]) break;
        }
        if (!length) length = COLS; /* a word longer than a line */
        for (int i = 0; i < length && text[i]; i++) put_sign(s, sign_of(text[i]), LEFT + i * 8, y + lines * APART, color);
        lines++;
        text += strnlen(text, (size_t)length);
        while (*text == ' ') text++;
    }
    return lines;
}

static bool blinks(const Game *g) { return (g->clock >> 3) % 4 < 3; }

static void put_pointer(const Sheet *s, const Game *g, int x, int y) {
    static const char *const ARROW[7] = { "...11...", "...111..", "1111111.", "11111111", "1111111.", "...111..", "...11..." };
    static const uint8_t red[4] = { RED, RED, RED, RED };
    if (blinks(g)) put_art(s, ARROW, 7, x, y, red);
}

static void put_rule(const Sheet *s, int y) {
    const Sheet box = { s->rom, s->tiles, BOX_AT, 0, s->out, FRAME };
    put_line(&box, y, BOX_W);
}

/* The corners of a mark around something. */
static void put_corners(const Sheet *s, int x, int y, int w, int h, uint8_t color) {
    enum { AROUND = 3, LONG = 3 };
    x -= AROUND, y -= AROUND, w += 2 * AROUND - 1, h += 2 * AROUND - 1;
    for (int k = 0; k < LONG; k++)
        for (int c = 0; c < 4; c++) {
            const int cx = c & 1 ? x + w : x, cy = c & 2 ? y + h : y;
            put_dot(s->out, cx + (c & 1 ? -k : k), cy, color);
            put_dot(s->out, cx, cy + (c & 2 ? -k : k), color);
        }
}

/* The line at the bottom says what the buttons do. */
typedef struct { const Sheet *sheet; const Game *game; int x; } Help;

static uint8_t button_no(const Game *g) {
    switch (g->whip_button) {
    case 0: return BUTTON_KEY_X;
    case BUTTON_SQUARE: return BUTTON_CROSS;
    case 'Y': return 'B';
    default: return 'A';
    }
}

static void help_word(Help *h, const char *word) {
    put_text(h->sheet, word, h->x, HELP_Y, GRAY);
    h->x += (int)strlen(word) * 8 + 8;
}

static void help_button(Help *h, uint8_t button, const char *does) {
    put_button(h->sheet, button, h->x, HELP_Y);
    h->x += 16;
    help_word(h, does);
    h->x += 8;
}

static void help_yes(Help *h, const char *does) { help_button(h, h->game->whip_button, does); }
static void help_no(Help *h, const char *does) { help_button(h, button_no(h->game), does); }

/* w is white, r red, b blue, k black. R and P are the book's cover and pages, which is the original's hidden book. */
enum { HEAD_H = 12, HEAD_X = 32, HEAD_APART = 22, HEAD_TOP = 22 };
static const char *const HEADS[PAGE_COUNT][HEAD_H] = {
    { "..wwwwwwwwww..", ".wrrrrrrrrrrw.", "wrrrrrrrrrrrrw", "wrrrrrrrrrrrrw", "wwwwwwwwwwwwww", "wrrrrwbbwrrrrw", "wrrrrwbbwrrrrw", "wrrrrrwwrrrrrw", "wrrrrrrrrrrrrw", "wrrrrrrrrrrrrw", "wwwwwwwwwwwwww", "" },
    { ".kRRRRRRRRRRkk", ".kRRkRkkkkRRkk", ".kRRRRRRRRRRkk", ".kRRkkRkRkRRkk", ".kRRRRRRRRRRkk", ".kRRRRRRRRRRkk", ".kRRRRRRRRRRkk", ".kRRRRRRRRRRkk", ".kkkkkkkkkkkkk", ".kRPPPPPPPPPkk", "..kPPPPPPPPPRk", ".kRPPPPPPPPPkk" },
    { "wwwwk....kwwww", "wwwwkwwwwkwwww", "wbbwkwwwwkrwrw", "wwbbkwwwwkwrww", "wwwbkbwwwkrwrw", "wwwwkbbwwkwwww", "wwwwkwbbwkwwww", "wwrwkwwbbkbwww", "wwwwkwwwwkbbww", "wwwwkwwwwkwbww", "....kwwwwk....", "" },
    { ".....wwww.....", "..ww.wwww.ww..", "..wwwwwwwwww..", "...wwwwwwww...", ".wwwwwkkwwwww.", ".wwwwkkkkwwww.", ".wwwwwkkwwwww.", "...wwwwwwww...", "..wwwwwwwwww..", "..ww.wwww.ww..", ".....wwww.....", "" },
    { ".wwwwwwwwwwww.", ".wbbwwwwkwbbw.", ".wbbwwwwkwbbw.", ".wbbwwwwwwbbw.", ".wbbbbbbbbbbw.", ".wbrrrrrrrrbw.", ".wbrwwwwwwrbw.", ".wbrrrrrrrrbw.", ".wbrwwwwwwrbw.", ".wbrrrrrrrrbw.", ".wwwwwwwwwwww.", "" },
};

static void draw_heads(const Sheet *s, int page) {
    static const char *const NAMES[PAGE_COUNT] = { "INVENTORY", "JOURNAL", "MAP", "OPTIONS", "SAVE" };
    static const char *const BEFORE[5] = { "..1", ".11", "111", ".11", "..1" }, *const AFTER[5] = { "1..", "11.", "111", "11.", "1.." };
    static const uint8_t red[4] = { RED, RED, RED, RED };
    static const char PARTS[] = "wrbkRP";
    static const uint8_t OPEN[] = { WHITE, RED, BLUE, BLACK, RED, WHITE }, SHUT[] = { GRAY, DARK, DARK, BLACK, GRAY, DARK };
    for (int p = 0; p < PAGE_COUNT; p++)
        for (int j = 0; j < HEAD_H; j++)
            for (int i = 0; HEADS[p][j][i]; i++) {
                const char *part = strchr(PARTS, HEADS[p][j][i]);
                if (part) put_dot(s->out, HEAD_X + p * HEAD_APART + i, HEAD_TOP + j, (p == page ? OPEN : SHUT)[part - PARTS]);
            }
    put_art(s, BEFORE, 5, HEAD_X - 6, HEAD_TOP + 3, red);
    put_art(s, AFTER, 5, HEAD_X + PAGE_COUNT * HEAD_APART - 4, HEAD_TOP + 3, red);
    put_right(s, NAMES[page], HEAD_Y, WHITE);
}

/* The original has a list of its things' tiles, and one of the crystals'. */
static uint8_t icon_of(const Game *g, const Rom *rom, int item) {
    enum { ICONS = 0xF033, CRYSTAL_ICONS = 0xF03F, BAG = 0x5C, CROSS = 0x5A, LAURELS = 0x58, GARLIC = 0x6D };
    const unsigned icons = rom_place(rom, ICONS), number = ITEMS[item].number;
    switch (ITEMS[item].kind) {
    case WORN_BAG: return BAG;
    case WORN_CROSS: return CROSS;
    case IS_RELIC: return number == RELIC_CRYSTAL ? rom_byte(rom, FIXED_BANK, rom_place(rom, CRYSTAL_ICONS) + (g->relics >> 5 & 3u) - 1) : rom_byte(rom, FIXED_BANK, icons + number - 1);
    default: return number == WEAPON_LAURELS ? LAURELS : number == WEAPON_GARLIC ? GARLIC : rom_byte(rom, FIXED_BANK, icons + RELIC_RING + number - 1);
    }
}

enum { TILE_TIME = 99, TILE_EXPERIENCE = 98, TILE_LEVEL = 100, TILE_HEART = 97 };

static void put_stat(const Sheet *s, const Game *g, uint8_t tile, int x, int y, int to, const char *numbers) {
    put_icon(s, g, tile, x, y);
    put_numbers(s, "-", x + 8, y);
    put_numbers(s, numbers, to, y);
}

static void draw_inventory(const Sheet *s, const Game *g) {
    enum { NAME_Y = 160, ABOUT_Y = 176, WHIP_W = 56, WIDE = 8, WHIP_NAMES = 0xF1F8, WHIP_SIGNS = 10, END = 0xFF };
    char numbers[24];
    snprintf(numbers, sizeof numbers, "%02d:%02d:%02d", g->day, g->hour, g->minute);
    put_stat(s, g, TILE_TIME, 40, 40, 64, numbers);
    snprintf(numbers, sizeof numbers, "%02d", g->level);
    put_stat(s, g, TILE_LEVEL, 160, 40, 184, numbers);
    snprintf(numbers, sizeof numbers, "%04d", g->experience);
    put_stat(s, g, TILE_EXPERIENCE, 40, 56, 56, numbers);
    snprintf(numbers, sizeof numbers, "%04d", g->hearts);
    put_stat(s, g, TILE_HEART, 160, 56, 176, numbers);
    put_rule(s, 64), put_rule(s, 80), put_rule(s, 104), put_rule(s, 152);
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (!has(g, i)) continue;
        const int x = ITEMS[i].x, y = ROW_Y[ITEMS[i].row];
        int w = WIDE;
        if (ITEMS[i].kind == WORN_WHIP) { /* its name, as the original's box has it */
            unsigned at = rom_word(s->rom, FIXED_BANK, rom_place(s->rom, WHIP_NAMES) + g->whip * 2u);
            w = 0;
            for (int n = 0; n < WHIP_SIGNS; n++) {
                const uint8_t tile = rom_byte(s->rom, FIXED_BANK, at++);
                if (tile == END) break;
                put_tile(s, tile, x + n * 8, y);
                if (tile) w = n * 8 + 8;
            }
            if (!w) w = WHIP_W;
        } else put_icon(s, g, icon_of(g, s->rom, i), x, y);
        if (eaten(i)) {
            snprintf(numbers, sizeof numbers, "%02d", ITEMS[i].number == WEAPON_LAURELS ? g->laurels : g->garlic);
            put_numbers(s, "-", x + 8, y);
            put_numbers(s, numbers, x + 24, y);
        }
        if (in_use(g, i)) put_corners(s, x, y, w, WIDE, RED);
        if (i == g->menu.item && blinks(g)) put_corners(s, x, y, w, WIDE, WHITE);
    }
    const int item = g->menu.item;
    const About a = about(g, item);
    put_text(s, a.name, LEFT, NAME_Y, WHITE);
    if (in_use(g, item)) put_right(s, "IN USE", NAME_Y, RED);
    put_words(s, a.about, ABOUT_Y, WHITE);
    Help h = { s, g, LEFT };
    if (worn(item)) help_word(&h, "ALWAYS WITH YOU");
    else help_yes(&h, !in_use(g, item) ? "EQUIP" : eaten(item) ? "USE" : "PUT AWAY");
    help_no(&h, "LEAVE");
}

/* Rows that don't all fit: the first one to show, so that the cursor's is among them. */
static int first_row(int at, int count, int most) {
    const int first = at - most / 2;
    return first < 0 || count <= most ? 0 : first > count - most ? count - most : first;
}

/* The original's arrow for more, at the first or last row's end. */
static void put_more(const Sheet *s, bool above, int above_y, bool below, int below_y) {
    enum { MORE = 29, X = 224 };
    if (above) picture_tile(s->out, s->tiles.scene + MORE * 16, FRAME, (Flip){ false, true }, X, above_y);
    if (below) picture_tile(s->out, s->tiles.scene + MORE * 16, FRAME, (Flip){ false, false }, X, below_y);
}

static void draw_journal(const Sheet *s, const Game *g) {
    enum { COUNT_Y = 40, TOP = 56, APART = 14, MOST = 6, NAME_X = 48, BOOK_X = 188, DONE_X = 208, RULE = 138, WHO_Y = 148, TEXT_Y = 160, LINE = 10 };
    static const char *const BOOKLET[8] = { ".111111.", "1111111.", "11...11.", "1111111.", "11...11.", "1111111.", "1.......", ".111111." };
    static const char *const TICK[7] = { ".......1", "......11", ".....11.", "1...11..", "11.11...", ".111....", "..1....." };
    static const uint8_t red[4] = { RED, RED, RED, RED }, gray[4] = { GRAY, GRAY, GRAY, GRAY }, dark[4] = { DARK, DARK, DARK, DARK };
    const Menu *m = &g->menu;
    const int count = journal_count(g), first = first_row(m->clue, count, MOST);
    Help h = { s, g, LEFT };
    char number[24];
    if (!count) {
        put_words(s, "NOTHING YET. WHAT PEOPLE AND BOOKS TELL YOU IS KEPT HERE.", TOP, WHITE);
        put_rule(s, RULE);
        help_no(&h, "LEAVE");
        return;
    }
    int heard = 0, read = 0;
    for (int i = 0; i < count; i++) {
        const JournalEntry e = journal_entry(g, i);
        heard += e.notes - e.books;
        read += e.books;
    }
    snprintf(number, sizeof number, "%d HEARD", heard);
    put_text(s, number, LEFT, COUNT_Y, GRAY);
    snprintf(number, sizeof number, "%d READ", read);
    put_right(s, number, COUNT_Y, GRAY);
    for (int i = first; i < count && i < first + MOST; i++) {
        const JournalEntry e = journal_entry(g, i);
        const int y = TOP + (i - first) * APART;
        const bool on = i == m->clue;
        put_text(s, e.subject, NAME_X, y, e.done && !on ? GRAY : WHITE);
        if (on) put_pointer(s, g, 34, y);
        if (e.books) put_art(s, BOOKLET, 8, BOOK_X, y, on ? gray : dark);
        if (e.done) put_art(s, TICK, 7, DONE_X, y, red);
    }
    put_more(s, first > 0, TOP, first + MOST < count, TOP + (MOST - 1) * APART);
    put_rule(s, RULE);
    const JournalEntry e = journal_entry(g, m->clue);
    const JournalNote n = journal_note(g, s->rom, m->clue, m->note);
    put_text(s, n.who, LEFT, WHO_Y, GRAY);
    const int lines = put_words(s, n.text, TEXT_Y, WHITE);
    if (e.clash && lines < 4) put_text(s, "THESE TWO DISAGREE.", LEFT, TEXT_Y + lines * LINE, RED);
    if (e.notes > 1) {
        help_yes(&h, "NEXT");
        snprintf(number, sizeof number, "%d OF %d", m->note + 1, e.notes);
        put_right(s, number, HELP_Y, GRAY);
    }
    help_no(&h, "LEAVE");
}

static void draw_map(const Sheet *s, const Game *g) {
    enum { UPPER = 168, LOWER = 200 };
    Help h = { s, g, LEFT };
    const bool world = atlas_draw(s, g);
    if (world) put_rule(s, UPPER);
    put_rule(s, LOWER);
    if (world) help_word(&h, "ARROWS"), help_word(&h, "LOOK");
    help_no(&h, "LEAVE");
}

static void draw_options(const Sheet *s, const Game *g) {
    enum { TOP = 40, APART = 16, MOST = 8, NAME_X = 40, RULE = 168, ABOUT_Y = 176 };
    const Menu *m = &g->menu;
    const int first = first_row(m->option, OPTION_COUNT, MOST), value = g->option[m->option];
    for (int i = first; i < first + MOST; i++) {
        const int y = TOP + (i - first) * APART;
        const bool on = i == m->option, off = lacks(g, i);
        if (on) put_pointer(s, g, 29, y);
        put_text(s, OPTIONS[i].name, NAME_X, y, off && !on ? GRAY : WHITE);
        if (value_count(i)) put_right(s, OPTIONS[i].value[g->option[i]], y, on && !off ? WHITE : GRAY);
    }
    put_more(s, first > 0, TOP, first + MOST < OPTION_COUNT, TOP + (MOST - 1) * APART);
    put_rule(s, RULE);
    const bool quits = m->option == OPTION_QUIT;
    put_words(s, quits && m->sure ? "WHAT YOU DID SINCE YOU LAST SAVED IS LOST. QUIT?" : lacks(g, m->option) ? lacks(g, m->option) : OPTIONS[m->option].about[quits ? 0 : value], ABOUT_Y, WHITE);
    Help h = { s, g, LEFT };
    if (quits) help_yes(&h, m->sure ? "YES" : "QUIT");
    else help_word(&h, "ARROWS"), help_word(&h, "CHANGE IT");
    help_no(&h, m->sure ? "NO" : "LEAVE");
}

static void draw_slots(const Sheet *s, const Game *g) {
    enum { TOP = 40, APART = 40, NAME_X = 56, RELIC_X = 208 };
    for (int i = 0; i < SLOTS; i++) {
        const Slot *slot = &g->slots[i];
        const int y = TOP + i * APART;
        const bool on = i == g->menu.slot;
        char numbers[24];
        if (on) put_pointer(s, g, 31, y + 8);
        put_rule(s, y + 32);
        if (slot->state != SLOT_FULL) {
            put_text(s, slot->state == SLOT_EMPTY ? "EMPTY" : "CAN'T BE READ", NAME_X, y + 8, on ? WHITE : GRAY);
            continue;
        }
        put_text(s, atlas_name(slot->kind, slot->area, slot->section), NAME_X, y + 4, WHITE);
        put_tile(s, TILE_LEVEL, NAME_X, y + 20);
        snprintf(numbers, sizeof numbers, "-%02d", slot->level);
        put_numbers(s, numbers, NAME_X + 8, y + 20);
        put_tile(s, TILE_TIME, 96, y + 20);
        snprintf(numbers, sizeof numbers, "-%02d:%02d", slot->day, slot->hour);
        put_numbers(s, numbers, 104, y + 20);
        for (int relic = RELIC_RIB, x = RELIC_X; relic < RELIC_CRYSTAL; relic++) {
            enum { ICONS = 0xF033 };
            if (!(slot->relics >> (relic - 1) & 1)) continue;
            put_icon(s, g, rom_byte(s->rom, FIXED_BANK, rom_place(s->rom, ICONS) + (unsigned)relic - 1), x, y + 20);
            x -= 12;
        }
    }
}

static void draw_save(const Sheet *s, const Game *g) {
    enum { ABOUT_Y = 168 };
    static const char *const SAID[] = { "", "YOUR GAME IS SAVED.", "IT COULD NOT BE SAVED. IS THE DISK FULL?" };
    const Menu *m = &g->menu;
    draw_slots(s, g);
    put_words(s, m->sure ? "REPLACE THE GAME HERE?" : m->said ? SAID[m->said] : g->slots[m->slot].state == SLOT_EMPTY ? "SAVES YOUR GAME IN THIS EMPTY SLOT." : "SAVES OVER THIS GAME. IT ASKS FIRST.", ABOUT_Y, WHITE);
    Help h = { s, g, LEFT };
    help_yes(&h, m->sure ? "YES" : "SAVE");
    help_no(&h, m->sure ? "NO" : "LEAVE");
}

/* What is behind the box keeps only its darkest colors. Blue, the sky's, is still too bright then. */
void menu_darken(Picture *out) {
    enum { FIRST_BLUE = 1, LAST_BLUE = 3, LAST = 11 };
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            Dot *dot = &out->dot[y][x];
            if (*dot & SNES_COLOR) {
                *dot = dot_dim(*dot, 3);
                continue;
            }
            const int hue = *dot & 15;
            *dot = *dot < 0x10 || (hue >= FIRST_BLUE && hue <= LAST_BLUE) || hue > LAST ? BLACK : (uint8_t)hue;
        }
}

static void put_box(const Rom *rom, Picture *out) {
    enum { RULE = 32 };
    const Sheet box = sheet_at(rom, BOX_AT, BOX_AT, out);
    put_frame(&box, BOX_W, BOX_H, NULL);
    put_line(&box, RULE - BOX_AT, BOX_W);
}

void menu_draw(const Game *g, const Rom *rom, Picture *out) {
    static void (*const DRAW[PAGE_COUNT])(const Sheet *, const Game *) = { draw_inventory, draw_journal, draw_map, draw_options, draw_save };
    const Sheet s = sheet_at(rom, 0, 0, out);
    menu_darken(out);
    put_box(rom, out);
    draw_heads(&s, g->menu.page);
    DRAW[g->menu.page](&s, g);
}

void menu_load_draw(const Game *g, const Rom *rom, Picture *out) {
    enum { WORD_X = 56, WORD_Y = 166, RULE = 180, ABOUT_Y = 191 };
    const Sheet s = sheet_at(rom, 0, 0, out);
    const int slot = g->menu.slot;
    const bool types = slot == SLOTS, full = !types && g->slots[slot].state == SLOT_FULL;
    picture_clear(out, BLACK);
    put_box(rom, out);
    put_text(&s, "LOAD GAME", LEFT, HEAD_Y, WHITE);
    draw_slots(&s, g);
    if (types) put_pointer(&s, g, 31, WORD_Y);
    put_text(&s, "PASSWORD", WORD_X, WORD_Y, types ? WHITE : GRAY);
    put_rule(&s, RULE);
    put_words(&s, types ? "TYPE A PASSWORD." : full ? "GOES ON WHERE YOU LAST STOOD." : "THERE IS NO GAME HERE.", ABOUT_Y, WHITE);
    Help h = { &s, g, LEFT };
    if (types || full) help_yes(&h, types ? "TYPE" : "PLAY");
    help_no(&h, "LEAVE");
}
