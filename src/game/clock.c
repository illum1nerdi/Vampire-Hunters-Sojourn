#include "clock.h"

#include "game.h"

enum { MINUTE = 15, DAY_BREAKS = 6, NIGHT_FALLS = 18 };
enum { FADE_STEPS = 16, DARK_STEPS = 60, BRIGHTEST = 3 };

bool clock_step(Game *g) {
    enum { DAYS_MOST = 99 };
    if (g->kind == KIND_CASTLE || g->dying) return false;
    if (++g->minute_wait < MINUTE) return false;
    g->minute_wait = 0;
    if (++g->minute < 60) return false;
    g->minute = 0;
    if (++g->hour == 24) {
        g->hour = 0;
        if (g->day < DAYS_MOST) g->day++;
    }
    if (g->hour != DAY_BREAKS && g->hour != NIGHT_FALLS) return false;
    g->mode = MODE_TEXT;
    box_open(&g->box, g->night ? TEXT_DAYBREAK : TEXT_NIGHTFALL);
    return true;
}

static void start_fade(Game *g, uint8_t mode, uint8_t level) {
    g->mode = mode;
    g->fade_next = level;
}

void clock_change_step(Game *g, const Rom *rom) {
    switch (g->mode) {
    case MODE_TEXT:
        if (g->box.state != BOX_CLOSED) {
            /* The original hides everyone behind the text and then forgets to show the last one again. */
            if (g->box.state == BOX_STARTS) g->actors[ACTORS - 1].away |= AWAY_BOX;
            box_step(&g->box, rom, g->view_x, g->view_y);
            break;
        }
        start_fade(g, MODE_FADES, BRIGHTEST);
        g->fade = BRIGHTEST;
        g->mode_wait = FADE_STEPS;
        break;
    case MODE_FADES:
        if (g->mode_wait) {
            g->mode_wait--;
            break;
        }
        if (g->fade_next == FADED) {
            g->mode = MODE_TURNS;
            g->mode_wait = DARK_STEPS;
            break;
        }
        g->fade = g->fade_next--;
        g->mode_wait = FADE_STEPS;
        break;
    case MODE_TURNS:
        if (--g->mode_wait) break;
        g->night = !g->night;
        actors_turn(g);
        start_fade(g, MODE_BRIGHTENS, 0);
        break;
    case MODE_BRIGHTENS:
        if (g->mode_wait) {
            g->mode_wait--;
            break;
        }
        if (g->fade_next == BRIGHTEST) {
            g->fade = BRIGHTEST;
            g->mode = MODE_PLAY;
            break;
        }
        g->fade = g->fade_next++;
        g->mode_wait = FADE_STEPS;
        break;
    }
}

uint8_t clock_darker(const Game *g, uint8_t color) {
    const uint8_t darker = (uint8_t)((color & 0x0F) | g->fade << 4);
    return darker < color ? darker : color;
}

void clock_fade(const Game *g, uint8_t colors[32]) {
    for (int i = 0; i < 32; i++)
        if (i % 4) colors[i] = clock_darker(g, colors[i]);
}
