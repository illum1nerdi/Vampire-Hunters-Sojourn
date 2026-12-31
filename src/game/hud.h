/* The gold medallion in the top left corner: sub weapon, life bar and hearts. The original shows only
 * health, as an upright bar. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "picture.h"

enum { HUD_W = 130, HUD_H = 31 }; /* the most it ever covers */

enum { WEAPONS_MOST = 10 };

typedef struct {
    int health, max_health; /* max_health is 48 to 96, by level */
    int hearts;             /* 0 to 9999 */
    int weapon;             /* a Weapon */
    int count;              /* laurels or garlic left */
    unsigned clock;         /* one more each picture; the bar blinks when health is low */
    int slide;              /* dots that the weapon's picture still has to go to its place */
} HudState;

/* Draws over a finished picture, with pitch dots a row. The digits and the weapon come from the ROM. */
void hud_draw(const Rom *rom, const HudState *state, Dot *picture, int pitch);

/* Under it, for a while after a swap: all he can swap to, with the one in use marked, and its name. x is its left edge. */
typedef struct {
    int weapon;
    bool left[WEAPONS_MOST]; /* by Weapon */
    int laurels, garlic;
    const char *name;
} SwapRow;
enum { ROW_W = 145, ROW_H = 62 }; /* from x on, and down from the picture's top */
void hud_draw_row(const Rom *rom, const SwapRow *row, int x, Dot *picture, int pitch);

/* At the top right: a window with the sun or the moon on its way over the roofs, and the day in letters.
 * While night does not show it the sun stays low, and the moon until day does, whatever the time says. */
enum { SKY_X = 174, SKY_H = 31 }; /* the most it ever covers: from there to the right */
typedef struct {
    int day; /* 0 to 99 */
    int hour, minute;
    bool night;
} Sky;
void hud_draw_sky(const Rom *rom, const Sky *sky, Dot *picture, int pitch);
