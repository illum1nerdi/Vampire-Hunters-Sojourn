#include "render.h"

#include "hud.h"

/* The scene starts so many lines down, and goes on above and below as far as the room has
 * something there. At the top of a room those lines are black. The original has bits of other rows
 * and colors in them, where a television of its time showed nothing. */
enum { TOP = 13 };

static void draw_scene(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Picture *out) {
    static const Flip none;
    picture_clear(out, colors[0]);
    const int left = g->view_x & 7, top = (g->view_y - TOP) & 7, first_row = (g->view_y - TOP - top) / 8;
    for (int i = 0; i <= VIEW_H / 8; i++) {
        const int row = first_row + i;
        if (row < 0) {
            for (int y = 0; y < TOP - g->view_y; y++)
                for (int x = 0; x < VIEW_W; x++) out->dot[y][x] = BLACK;
            continue;
        }
        for (int j = 0; j <= VIEW_W / 8; j++) {
            const int col = g->view_x / 8 + j;
            int palette;
            if (col >= g->room.width * SCREEN_COLS) break;
            const uint8_t tile = world_tile(rom, &g->room, col, row, &palette);
            picture_tile(out, tiles.scene + tile * 16, colors + palette * 4, none, j * 8 - left, i * 8 - top);
        }
    }
}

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

void render_game(const Game *g, const Rom *rom, Picture *out) {
    enum { FLASH_COLOR = 0x15 };
    if (g->mode != MODE_PLAY || g->dark) {
        picture_clear(out, BLACK);
        return;
    }
    uint8_t colors[32];
    const Tiles tiles = world_tiles(rom, g->kind, g->area);
    world_colors(rom, g->kind, g->area, g->section & 0x7F, false, colors);
    if (g->flash_shows)
        for (int i = 1; i < 16; i += 4) colors[i] = FLASH_COLOR;
    draw_scene(g, rom, tiles, colors, out);
    for (int i = 1; i >= 0; i--) {
        const WhipMove *w = &g->whip_move;
        if (w->out && !w->part[i].aside) picture_figure(out, rom, tiles, colors, w->part[i].figure, w->right, w->blink, w->part[i].x, w->part[i].y);
    }
    picture_figure(out, rom, tiles, colors, g->simon.figure, g->simon.right, g->simon.blink, g->simon.x, g->simon.y);
    if (change_on(g, CHANGE_HUD)) {
        const HudState hud = { g->health, g->health_most, g->hearts, g->weapon, g->weapon == WEAPON_LAURELS ? g->laurels : g->garlic, g->clock };
        hud_draw(rom, &hud, out->dot[0], VIEW_W);
    } else render_life_bar(g, rom, tiles, colors, out);
}
