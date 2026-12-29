/* What the original has around its game: the title, the choice to start or to type a password,
 * the end of a game, where he can go on or see his password, and what follows on Dracula. */
#pragma once
#include "ending.h"
#include "password.h"
#include "screen.h"

struct Game;

typedef enum {
    FRONT_NONE, /* he plays */
    FRONT_COMES,
    FRONT_TITLE,
    FRONT_MENU,
    FRONT_ENTER,  /* he types a password */
    FRONT_STARTS, /* the music fades, and a new game starts */
    FRONT_OVER,
    FRONT_SHOWS,  /* his password */
    FRONT_WON,    /* Dracula is slain, and the scene stands still for a while */
    FRONT_ENDS,
    FRONT_LOADS   /* the new game: he chooses a saved one */
} FrontPart;

typedef struct {
    uint8_t part;  /* FrontPart */
    uint8_t at;    /* how far it is in it */
    uint8_t wait;
    uint8_t chosen; /* 0 or 1, or 2 for the saved games */
    uint8_t beside; /* and where its cursor is; it follows a step later */
    bool offers;    /* the saved games as well */
    uint16_t x;    /* the view goes from the title to the story, and around to the title */
    uint8_t place, row, col, sign; /* the password's next sign; and where the cursor is, and on what */
    uint8_t typed[PASSWORD_SIGNS]; /* a sign's number and 1, or 0 */
    uint8_t under, points;         /* the figures of both cursors; 0 when they don't show */
    Screen screen;
    Ending ending;
} Front;

/* Go to the title, or to the end of a game. */
void front_title(struct Game *game);
void front_over(struct Game *game, const Rom *rom);
void front_won(struct Game *game);

void front_step(struct Game *game, const Rom *rom);
void front_draw(const struct Game *game, const Rom *rom, Picture *out);

/* Between the places: how many lives he has left. */
void front_draw_lives(const struct Game *game, const Rom *rom, Picture *out);
