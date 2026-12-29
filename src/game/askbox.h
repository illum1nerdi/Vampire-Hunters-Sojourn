/* The box that asks for the player's ROM, over a picture of our own. No ROM is there yet, so it
 * has its own letters, too. */
#pragma once
#include "picture.h"

typedef enum {
    ASK_ASKS,
    ASK_REFUSES, /* the words say why, and he can choose again */
    ASK_HOLDS,   /* a file is held over the window */
    ASK_LOOKS,   /* it looks at the file */
    ASK_KNOWS    /* the words say what it is */
} AskPart;

typedef struct {
    uint8_t part;       /* AskPart */
    const char *words;  /* for ASK_REFUSES and ASK_KNOWS; small letters become big ones */
    uint8_t button;     /* what is written on the one that chooses; see Game.whip_button */
    bool lit;           /* the line around the choice is bright; it blinks */
    float done;         /* for ASK_LOOKS, 0 to 1 */
} AskBox;

void askbox_draw(const AskBox *box, Picture *out);

/* How many lines the words take, and how many there is room for. */
int askbox_lines(const char *words);
enum { ASKBOX_LINES = 8 };
