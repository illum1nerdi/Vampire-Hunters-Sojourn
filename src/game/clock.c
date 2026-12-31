#include "clock.h"

#include "game.h"

enum { MINUTE = 15, DAY_BREAKS = 6, NIGHT_FALLS = 18 };
enum { LOOK_AROUND = 36 }; /* steps after the cut */
enum { FADE_STEPS = 16, DARK_STEPS = 60, BRIGHTEST = 3 };

bool clock_step(Game *g) {
    enum { DAYS_MOST = 99 };
    if (g->kind == KIND_CASTLE || g->simon.state == SIMON_CARRIED || g->dying || game_inside(g)) return false;
    if (++g->minute_wait < MINUTE) return false;
    g->minute_wait = 0;
    if (++g->minute < 60) return false;
    g->minute = 0;
    if (++g->hour == 24) {
        g->hour = 0;
        if (g->day < DAYS_MOST) g->day++;
    }
    if (g->hour != DAY_BREAKS && g->hour != NIGHT_FALLS) return false;
    game_sound(g, SOUND_FADE);
    g->mode = MODE_TEXT;
    box_open(&g->box, BOX_NIGHT, g->night ? TEXT_DAYBREAK : TEXT_NIGHTFALL, 0);
    g->box.modern = change_on(g, CHANGE_CUT);
    return true;
}

static void cut(Game *g, const Rom *rom) {
    g->night = !g->night;
    actors_swap(g, rom);
    g->music_due = MUSIC_BY_PLACE;
    game_music(g, rom);
    g->mode = MODE_CUT;
    g->mode_wait = LOOK_AROUND;
}

static void start_fade(Game *g, uint8_t mode, uint8_t level) {
    g->mode = mode;
    g->fade_next = level;
}

void clock_change_step(Game *g, const Rom *rom) {
    switch (g->mode) {
    case MODE_TEXT:
        if (g->box.on) {
            box_step(g, rom);
            break;
        }
        if (g->box.modern) {
            cut(g, rom);
            break;
        }
        start_fade(g, MODE_FADES, BRIGHTEST);
        g->fade = BRIGHTEST;
        g->mode_wait = FADE_STEPS;
        break;
    case MODE_CUT:
        if (!--g->mode_wait) g->mode = MODE_PLAY;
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
            g->music_due = MUSIC_BY_PLACE;
            game_music(g, rom);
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

int clock_light(const Game *g) {
    static const uint8_t LEFT[BRIGHTEST + 1] = { 3, 5, 7, 8 };
    return LEFT[g->fade > BRIGHTEST ? BRIGHTEST : g->fade];
}

Dot clock_darker_dot(const Game *g, Dot dot) {
    return dot & SNES_COLOR ? dot_dim(dot, clock_light(g)) : clock_darker(g, (uint8_t)dot);
}

void clock_fade(const Game *g, uint8_t colors[32]) {
    for (int i = 0; i < 32; i++)
        if (i % 4) colors[i] = clock_darker(g, colors[i]);
}
