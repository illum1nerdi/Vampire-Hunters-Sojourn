/* The gold medallion in the top left corner: sub weapon, life bar and hearts. The original shows only
 * health, as an upright bar. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "rom.h"

enum { HUD_W = 130, HUD_H = 31 }; /* the most it ever covers */

typedef struct {
    int health, max_health; /* max_health is 48 to 96, by level */
    int hearts;             /* 0 to 9999 */
    int weapon;             /* a Weapon */
    int count;              /* laurels or garlic left */
    unsigned clock;         /* one more each picture; the bar blinks when health is low */
} HudState;

/* Draws over a finished picture of NES color numbers, one byte a dot, with pitch bytes a row. The digits and the weapon come from the ROM. */
void hud_draw(const Rom *rom, const HudState *state, uint8_t *picture, int pitch);

/* At the top right: a window with the sun or the moon on its way over the roofs, and the day in letters.
 * While night does not show it the sun stays low, and the moon until day does, whatever the time says. */
enum { SKY_X = 174, SKY_H = 31 }; /* the most it ever covers: from there to the right */
typedef struct {
    int day; /* 0 to 99 */
    int hour, minute;
    bool night;
} Sky;
void hud_draw_sky(const Rom *rom, const Sky *sky, uint8_t *picture, int pitch);

/* The picture of a weapon that merchants sell, 16 by 16 dots on black. All of it has to be inside. */
void hud_item(uint8_t *picture, int pitch, int weapon, const uint8_t color[3], int x, int y);
