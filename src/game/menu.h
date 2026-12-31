/* The new game's five menus, by the switch "menus": what he has, his journal, the map, the options and the saved
 * games. The original has one box for his things, and passwords. */
#pragma once
#include "picture.h"
#include "rom.h"

struct Game;

typedef enum { PAGE_INVENTORY, PAGE_JOURNAL, PAGE_MAP, PAGE_OPTIONS, PAGE_SAVE, PAGE_COUNT } MenuPage;

/* The options, and what they can be. The player's choices are Game.option; whoever runs the game carries
 * them out, as the rules know no screen and no files. */
typedef enum { OPTION_CRT, OPTION_SIGNAL, OPTION_DISPLAY, OPTION_WIDE, OPTION_ART, OPTION_ENEMIES, OPTION_MUSIC, OPTION_PLAY, OPTION_UP, OPTION_TEXT, OPTION_PAD, OPTION_QUIT, OPTION_COUNT } Option;
enum { OPTION_ON, OPTION_OFF };
enum { DISPLAY_FULLSCREEN, DISPLAY_WINDOW };
enum { TEXT_FAST, TEXT_NORMAL, TEXT_SLOW, TEXT_SPEEDS };
enum { PAD_AUTO, PAD_XBOX, PAD_PLAYSTATION, PAD_SWITCH, PAD_COUNT };

/* What a saved game's file says about it. */
enum { SLOTS = 3 };
typedef enum { SLOT_EMPTY, SLOT_FULL, SLOT_BROKEN } SlotState;
typedef struct { uint8_t state, kind, area, section, level, day, hour, minute, relics; } Slot;

/* What the game asks of whoever runs it, in Game.wish: an option changed, or the slot Menu.slot is to be written
 * or read. After a write it calls menu_saved. WISH_QUIT ends the program. The last three are about a newer version: look
 * for it, get it, and he has shut the box; see news.h. */
typedef enum { WISH_NOTHING, WISH_OPTION, WISH_SAVE, WISH_LOAD, WISH_QUIT, WISH_CHECK, WISH_UPDATE, WISH_NO_NEWS } Wish;

typedef struct {
    uint8_t page;       /* MenuPage */
    uint8_t item;       /* in the inventory */
    uint8_t clue, note; /* in the journal: the subject, and which of its notes */
    uint8_t place;      /* on the map; see atlas.h */
    uint8_t option;
    uint8_t slot;
    uint8_t said;       /* about the last save: 0 nothing, 1 it is done, 2 it failed */
    bool sure;          /* it asks whether he is */
} Menu;

void menu_open(struct Game *game, MenuPage page);
/* False once he leaves. */
bool menu_step(struct Game *game, const Rom *rom);
/* The menus are over what is in the picture, which gets dark. */
void menu_darken(Picture *out); /* what is behind the box; menu_draw does it, too */
void menu_draw(const struct Game *game, const Rom *rom, Picture *out);

/* What a sub weapon is called. */
const char *menu_weapon_name(int weapon);

/* The saved games and the way to the passwords, at the title. */
bool menu_has_saved(const struct Game *game);
typedef enum { LOAD_STAYS, LOAD_LEAVES, LOAD_TYPES /* a password */ } LoadStep;
LoadStep menu_load_step(struct Game *game);
void menu_load_draw(const struct Game *game, const Rom *rom, Picture *out);

/* The slot was written or not; now is what is in it. */
void menu_saved(struct Game *game, bool done, Slot now);
