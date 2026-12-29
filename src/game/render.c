#include "render.h"

#include <string.h>

#include "clock.h"
#include "dialog.h"
#include "hud.h"
#include "looks.h"
#include "people.h"

/* The scene starts so many lines down, and goes on above and below as far as the room has
 * something there. At the top of a room those lines are black. The original has bits of other rows
 * and colors in them, where a television of its time showed nothing. */
enum { TOP = SCENE_TOP };

static void draw_scene(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], int view_x, int view_y, Picture *out) {
    static const Flip none;
    picture_clear(out, colors[0]);
    const int left = view_x & 7, top = (view_y - TOP) & 7, first_row = (view_y - TOP - top) / 8;
    for (int i = 0; i <= VIEW_H / 8; i++) {
        const int row = first_row + i;
        if (row < 0) {
            for (int y = 0; y < TOP - view_y; y++)
                for (int x = 0; x < VIEW_W; x++) out->dot[y][x] = BLACK;
            continue;
        }
        for (int j = 0; j <= VIEW_W / 8; j++) {
            const int col = view_x / 8 + j;
            int palette;
            if (col >= g->room.width * SCREEN_COLS) break;
            const uint8_t tile = world_tile(rom, &g->room, col, row, &palette);
            picture_tile(out, tiles.scene + tile * 16, colors + palette * 4, none, j * 8 - left, i * 8 - top);
        }
    }
}

static bool fades(const Game *g) { return g->mode == MODE_FADES || g->mode == MODE_BRIGHTENS; }

void render_life_bar(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Picture *out) {
    enum { PARTS = 0xC693, FULL = 0x61, LEFT = 0x10, STEP = 0x10, EMPTY = 4 };
    for (int i = 0; i < g->health_most / STEP; i++) {
        const int left = g->health - i * STEP;
        /* The part that is not full is one of five, by its rest. */
        const int part = left <= 0 ? 0 : left < 5 ? 1 : left < 9 ? 2 : left < 13 ? 3 : EMPTY;
        const unsigned at = PARTS + (unsigned)part * 2;
        const bool full = left >= STEP;
        picture_sprite(out, tiles, colors, full ? FULL : rom_byte(rom, FIXED_BANK, at), full ? 0 : rom_byte(rom, FIXED_BANK, at + 1), LEFT, STEP * (i + 1) + 1);
    }
}

typedef struct { uint8_t figure, blink; bool right; int x, y; } Shown;

/* Enemies in their look; Simon, the people and his weapons with their shading if that is on. */
static void draw_look(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Shown s, Look look, Picture *out) {
    const Place place = { g->kind, g->area, g->section & 0x7F, g->night };
    if (change_on(g, CHANGE_PEOPLE) && people_figure(out, rom, tiles, s.figure, s.right, s.blink, s.x, s.y)) return;
    look_figure(out, rom, tiles, colors, place, look, s.figure, s.right, s.blink, s.x, s.y);
}

/* The looks are made for a place's full colors, so while those fade, the figures are drawn in full
 * and their dots darkened after. */
static void draw_figure(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Shown s, Look look, Picture *out) {
    enum { NOTHING = 0xFF };
    static Picture alone;
    if (!fades(g) || (!look && !change_on(g, CHANGE_PEOPLE))) {
        draw_look(g, rom, tiles, colors, s, look, out);
        return;
    }
    uint8_t full[32];
    world_colors(rom, g->kind, g->area, g->section & 0x7F, g->night, full);
    picture_clear(&alone, NOTHING);
    draw_look(g, rom, tiles, full, s, look, &alone);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (alone.dot[y][x] != NOTHING) out->dot[y][x] = clock_darker(g, alone.dot[y][x]);
}

/* The new way of night and day: play stops in full sight. */
static bool turns_in_sight(const Game *g) { return g->mode == MODE_CUT || (g->mode == MODE_TEXT && g->box.modern); }

/* What sinks into a swamp is behind it: some lines show only Simon. The original forgets that while all stand still. */
static void draw_actors(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Picture *out) {
    enum { BOG_LINES = 16 };
    const int none = VIEW_H;
    int bog = none;
    for (int i = 0; i < ACTORS && (g->mode == MODE_PLAY || g->mode == MODE_SHAKES || turns_in_sight(g)); i++)
        if (g->actors[i].type == ACTOR_BOG && g->actors[i].state & STATE_NO_TOUCH && !(g->actors[i].away & (AWAY_Y | AWAY_LOW))) bog = g->actors[i].y + 1;
    static uint8_t scene[BOG_LINES][VIEW_W];
    const int lines = bog >= none ? 0 : none - bog < BOG_LINES ? none - bog : BOG_LINES;
    if (lines) memcpy(scene, out->dot[bog], (size_t)lines * VIEW_W);
    for (int i = ACTORS - 1; i >= 0; i--) {
        const Actor *a = &g->actors[i];
        if (a->type && !a->away) draw_figure(g, rom, tiles, colors, (Shown){ a->figure, a->blink, a->right, a->x, a->y }, (Look)g->enemy_look, out);
    }
    for (int i = THROWN - 1; i >= 0; i--) {
        const Actor *a = &g->thrown[i];
        if (a->type && !a->away) draw_figure(g, rom, tiles, colors, (Shown){ a->figure, a->blink, a->right, a->x, a->y }, LOOK_ORIGINAL, out);
    }
    for (int i = 1; i >= 0; i--) {
        const WhipMove *w = &g->whip_move;
        if (w->out && !w->part[i].aside) draw_figure(g, rom, tiles, colors, (Shown){ w->part[i].figure, w->blink, w->right, w->part[i].x, w->part[i].y }, LOOK_ORIGINAL, out);
    }
    if (lines) memcpy(out->dot[bog], scene, (size_t)lines * VIEW_W);
}

static bool seen(const Game *g) {
    switch (g->mode) {
    case MODE_PLAY: case MODE_TEXT: case MODE_FADES: case MODE_BRIGHTENS: case MODE_LEVEL: case MODE_TALK: case MODE_SHAKES: case MODE_STATUS: case MODE_PAUSE: case MODE_CUT: case MODE_MENU: return !g->dark;
    default: return false;
    }
}

void render_game(const Game *g, const Rom *rom, Picture *out) {
    enum { FLASH_COLOR = 0x15 };
    if (g->front.part && g->front.part != FRONT_WON) {
        front_draw(g, rom, out);
        return;
    }
    if (g->mode == MODE_WAIT) {
        front_draw_lives(g, rom, out);
        return;
    }
    if (!seen(g)) {
        picture_clear(out, BLACK);
        return;
    }
    uint8_t colors[32];
    const Tiles tiles = world_tiles(rom, g->kind, g->area);
    world_colors(rom, g->kind, g->area, g->section & 0x7F, g->night, colors);
    if (g->flash_shows)
        for (int i = 1; i < 16; i += 4) colors[i] = FLASH_COLOR;
    if (fades(g)) clock_fade(g, colors);
    /* When play stops while he runs, the original's scene stays one step behind. */
    const bool stops = g->mode != MODE_PLAY && g->mode != MODE_SHAKES && !turns_in_sight(g);
    const int view_x = stops ? g->last_view_x : g->view_x, view_y = stops ? g->last_view_y : g->view_y;
    draw_scene(g, rom, tiles, colors, view_x + (g->mode == MODE_SHAKES && g->mode_wait < SHAKES_FOR ? g->clock % 2 * 2 : 0), view_y, out);
    const bool only_text = g->mode == MODE_TEXT && !g->box.modern;
    if (only_text || ((g->mode == MODE_TALK || g->mode == MODE_STATUS) && g->box.hides)) {
        box_draw(g, rom, tiles, colors, view_x, view_y, out);
        if (only_text) return;
    } else {
        draw_actors(g, rom, tiles, colors, out);
        draw_figure(g, rom, tiles, colors, (Shown){ g->simon.figure, g->simon.blink, g->simon.right, g->simon.x, g->simon.y }, LOOK_ORIGINAL, out);
    }
    if (change_on(g, CHANGE_BOX) && g->mode == MODE_PLAY && g->near_someone && !g->box.at_once) dialog_draw_hint(g, rom, tiles, out);
    if (g->mode == MODE_PLAY && g->clue_shows) dialog_draw_clue(rom, tiles, out);
    if (g->mode == MODE_TALK && g->box.modern) dialog_draw(g, rom, tiles, view_x & 7, (view_y - TOP) & 7, out);
    if (g->mode == MODE_TEXT) box_draw(g, rom, tiles, colors, view_x, view_y, out);
    if (g->mode == MODE_MENU) {
        menu_draw(g, rom, out);
        return;
    }
    if (fades(g)) return;
    if (g->front.part == FRONT_WON) return; /* Dracula is slain */
    if (change_on(g, CHANGE_SKY)) hud_draw_sky(rom, &(Sky){ g->day, g->hour, g->minute, g->night }, out->dot[0], VIEW_W);
    if (change_on(g, CHANGE_HUD)) {
        const HudState hud = { g->health, g->health_most, g->hearts, g->weapon, g->weapon == WEAPON_LAURELS ? g->laurels : g->garlic, g->clock };
        hud_draw(rom, &hud, out->dot[0], VIEW_W);
    } else if (g->mode != MODE_SHAKES) render_life_bar(g, rom, tiles, colors, out); /* the original forgets it then */
}
