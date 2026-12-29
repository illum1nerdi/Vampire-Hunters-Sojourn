/* The pictures of the title, the passwords and between the places: tiles and colors that come
 * packed from the ROM, and texts over them. */
#pragma once
#include "picture.h"

typedef struct {
    uint8_t page[2][32 * 32]; /* 30 rows of tiles, and then the palettes for blocks of them, as the console has them */
    uint8_t color[32];
    uint8_t tiles, sprites;   /* which 4 KB of the ROM's tiles */
} Screen;

/* The numbers of the pictures in the ROM. */
enum { SCREEN_EMPTY, SCREEN_TITLE, SCREEN_GRAVE, SCREEN_ENTER, SCREEN_SHOWN, SCREEN_MENU };

void screen_picture(Screen *screen, const Rom *rom, int picture);

/* Texts have their place, and may have colors as well. */
void screen_text(Screen *screen, const Rom *rom, uint8_t text);

/* One tile, by the console's address of it. */
void screen_put(Screen *screen, unsigned address, uint8_t tile);

/* x is how far the view has gone from the first page to the second. */
void screen_draw(const Screen *screen, const Rom *rom, int x, Picture *out);
Tiles screen_tiles(const Screen *screen, const Rom *rom);
