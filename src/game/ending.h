/* What follows when Dracula is slain: his grave, and one of three endings. The fewer days it
 * took, the better it is for Simon. */
#pragma once
#include "screen.h"

struct Game;

enum { ENDING_FIGURES = 4 };
typedef struct {
    uint8_t scene, wait;
    bool anew;                              /* the new game's endings, by the switch "story" */
    uint8_t which;                          /* 0 to 2, the last for the fewest days */
    uint8_t writes, line, col, hold, page_for, pages; /* the text, sign by sign */
    uint8_t ash, ash_wait;                  /* how far Simon is to ash, in the new game */
    uint8_t shade;                          /* how far the evening is */
    struct { uint8_t figure, x, y, wait; bool right, hidden; } figure[ENDING_FIGURES];
} Ending;

/* The first step. */
void ending_begin(struct Game *game, const Rom *rom);
/* False once it is over. */
bool ending_step(struct Game *game, const Rom *rom);
void ending_draw(const struct Game *game, const Rom *rom, Picture *out);
