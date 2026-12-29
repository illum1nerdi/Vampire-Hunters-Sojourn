/* The new game's box for people and merchants, by the switch "box": it has a name, writes faster, goes
 * on when he says so, and shows what is for sale and what it costs. Everyone stands still and stays in sight. */
#pragma once
#include <stddef.h>

#include "picture.h"
#include "rom.h"

struct Game;

/* One step of the game's box, once it is a new one. It is no longer on when it is gone. */
void dialog_step(struct Game *game, const Rom *rom);

/* left and top say by how many dots the scene's tiles are off the picture's, as the box is made of tiles too. */
void dialog_draw(const struct Game *game, const Rom *rom, Tiles tiles, int left, int top, Picture *out);

/* What he is called in the box; NULL if he has no name. kind is the place's. */
const char *dialog_name(int kind, uint8_t who);

/* A text as the box shows it, on one line. */
void dialog_words(const struct Game *game, const Rom *rom, uint8_t number, char *out, size_t size);

/* Says for a moment that the journal has a new note. */
void dialog_draw_clue(const Rom *rom, Tiles tiles, Picture *out);

/* Over Simon, while he can speak to someone: the button for it. */
void dialog_draw_hint(const struct Game *game, const Rom *rom, Tiles tiles, Picture *out);
