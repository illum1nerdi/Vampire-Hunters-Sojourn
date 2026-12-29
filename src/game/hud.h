/* The gold medallion in the top left corner: sub weapon, life bar and hearts. The original shows only
 * health, as an upright bar. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "rom.h"

enum { HUD_W = 134, HUD_H = 33 }; /* the most it ever covers */

typedef struct {
    int health, max_health; /* max_health is 48 to 96, by level */
    int hearts;             /* 0 to 9999 */
    int weapon;             /* a Weapon */
    int count;              /* laurels or garlic left */
    unsigned clock;         /* one more each picture; the bar blinks when health is low */
} HudState;

/* Draws over a finished picture of NES color numbers, one byte a dot, with pitch bytes a row. The digits come from the ROM. */
void hud_draw(const Rom *rom, const HudState *state, uint8_t *picture, int pitch);
