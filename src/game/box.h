/* The original's text box, over the scene. */
#pragma once
#include "picture.h"
#include "rom.h"

/* The numbers of the texts in the ROM. */
enum { TEXT_NIGHTFALL = 0, TEXT_DAYBREAK = 1 };

typedef enum { BOX_CLOSED, BOX_STARTS, BOX_OPENS, BOX_CLEARS, BOX_BEGINS, BOX_WRITES, BOX_STAYS, BOX_SHUTS, BOX_CLOSES, BOX_ENDS } BoxState;

typedef struct {
    uint8_t state; /* BoxState */
    uint8_t text;
    uint8_t rows;  /* so many are drawn, or while it closes, are gone again */
    uint8_t signs; /* so many of the text show */
    uint8_t wait;
    uint16_t col, row; /* its corner in the room, in tiles */
} Box;

void box_open(Box *box, uint8_t text);

/* False once it is gone. view_x and view_y are the view's corner in the room. */
bool box_step(Box *box, const Rom *rom, int view_x, int view_y);

void box_draw(const Box *box, const Rom *rom, Tiles tiles, const uint8_t colors[32], int view_x, int view_y, Picture *out);
