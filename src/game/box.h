/* The original's text box, over the scene: for the night, for people, and to buy something. */
#pragma once
#include "picture.h"
#include "rom.h"

struct Game;

/* The numbers of the texts in the ROM. */
enum { TEXT_NIGHTFALL = 0, TEXT_DAYBREAK = 1, TEXT_NOTHING = 0x6B };

typedef enum {
    BOX_NIGHT,
    BOX_TALK,  /* stays until he presses the whip's button */
    BOX_SHOP,  /* asks if he buys it */
    BOX_HEAL,  /* and then all his health comes back */
    BOX_GIFT,  /* he gets something, and the text is about that */
    BOX_FERRY, /* the ferryman takes him along */
    BOX_STATUS /* what he has, and what of it he uses */
} BoxKind;

typedef struct {
    bool on;
    bool at_once;  /* it comes without the whip's button */
    uint8_t kind;  /* BoxKind */
    uint8_t at;    /* the part of its course */
    uint8_t text;
    uint8_t goods; /* what is sold or given */
    uint8_t who;   /* the ActorType he speaks to or found */
    uint8_t rows;  /* so many of its rows are drawn */
    uint8_t full;  /* and so many of those have what he owns in them */
    bool hides;    /* nobody else is drawn */
    uint8_t gone;  /* and so many are gone again */
    uint8_t signs; /* so many of the text show */
    uint8_t wait;
    bool price, cursor; /* they show */
    bool over_relic, over_weapon; /* the status box shows which is in use; the one he can change blinks */
    bool yes;           /* where the cursor is */
    uint16_t col, row;  /* its corner in the room, in tiles */
    /* In the new game's way: dialog.h has the box for people, and the one for the night hides nobody. */
    bool modern;
    bool sold, rang;    /* he bought it; the sound of a gift was heard */
    uint8_t page;
} Box;

/* A text's signs: tiles of the scene, or TEXT_LINE for a new line. Returns how many. A text can have
 * another one in it. */
enum { TEXT_MOST = 255, TEXT_LINE = 0xFE };
int box_text(const Rom *rom, uint8_t number, uint8_t out[TEXT_MOST]);

void box_open(Box *box, BoxKind kind, uint8_t text, uint8_t goods);

/* One step of the game's box. It is no longer on when it is gone. */
void box_step(struct Game *game, const Rom *rom);

/* view_x and view_y are the view's corner in the room. */
void box_draw(const struct Game *game, const Rom *rom, Tiles tiles, const uint8_t colors[32], int view_x, int view_y, Picture *out);
