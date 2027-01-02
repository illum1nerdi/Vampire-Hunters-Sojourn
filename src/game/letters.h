/* What the new game's boxes are drawn with: the original's letters and frame, and buttons. */
#pragma once
#include "picture.h"

/* Signs of the original's texts: tiles of every place's scene. */
enum { SPACE = 0x00, POINT = 0x1B, QUOTE = 0x1C, COMMA = 0x1E, DIGIT = 0x36, BANG = 0x40, DASH = 0x46, COLON = 0x71, ASKS = 0x5D };
uint8_t sign_of(char c);

typedef struct Sheet {
    const Rom *rom;
    Tiles tiles;
    int x, y; /* the box's corner; all places are from there but for put_dot and put_fill */
    Picture *out;
    const uint8_t *frame; /* its four colors: black, then those of the frame's tiles. The last one is a name's, too */
} Sheet;

/* What lies outside the picture is left out. */
void put_dot(Picture *out, int x, int y, uint8_t color);
void put_fill(Picture *out, int x, int y, int w, int h, uint8_t color);

void put_sign(const Sheet *sheet, uint8_t sign, int x, int y, uint8_t color);
void put_text(const Sheet *sheet, const char *text, int x, int y, uint8_t color);

/* Rows of signs: 1 to 4 for a color, and a point for none. */
void put_art(const Sheet *sheet, const char *const *art, int rows, int x, int y, const uint8_t colors[4]);

/* Across the box. */
void put_line(const Sheet *sheet, int y, int w);

/* The box itself, black inside. A name stands in its upper edge; it can be NULL. */
void put_frame(const Sheet *sheet, int w, int h, const char *name);

/* A button, by what is written on it; see Game.whip_button. */
void put_button(const Sheet *sheet, uint8_t name, int x, int y);

/* What is written on the others, by what is on the whip's, the left one: the lower one chooses, the right one takes back.
 * The keyboard's are the whip's and the jump's keys. */
uint8_t lower_button(uint8_t whip);
uint8_t right_button(uint8_t whip);
uint8_t upper_button(uint8_t whip);
