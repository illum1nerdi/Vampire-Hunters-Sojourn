#include "render.h"

#include <string.h>

#include "clock.h"
#include "dialog.h"
#include "hud.h"
#include "items.h"
#include "looks.h"
#include "people.h"
#include "weather.h"
#include "weapons.h"

/* The scene starts so many lines down, and goes on above and below as far as the room has
 * something there. At the top of a room those lines are black. The original has bits of other rows
 * and colors in them, where a television of its time showed nothing. */
enum { TOP = SCENE_TOP };

enum { FLASH_COLOR = 0x15 };

static bool fades(const Game *g) { return g->mode == MODE_FADES || g->mode == MODE_BRIGHTENS; }

/* The scene painted anew. False if the place has no paint. */
static bool draw_scenery(const Game *g, const Rom *rom, int view_x, int view_y, Picture *out) {
    const Scenery *s = scenery_paint(rom, &g->room, g->kind, g->area, g->section & 0x7F, g->night);
    if (!s) return false;
    weather_draw(s, g->scene_steps, change_on(g, CHANGE_WEATHER), view_x, view_y - TOP, out);
    if (!g->flash_shows && !fades(g)) return true;
    for (int y = 0; y < VIEW_H; y++) {
        const int from = view_y - TOP + y;
        if (from < 0 || from >= s->h) continue;
        for (int x = view_x < 0 ? -view_x : 0; x < VIEW_W && view_x + x < s->w; x++) {
            Dot *dot = &out->dot[y][x];
            *dot = g->flash_shows && s->value[from * s->w + view_x + x] == 1 ? FLASH_COLOR : fades(g) ? clock_darker_dot(g, *dot) : *dot;
        }
    }
    return true;
}

/* The fog lies in front of everyone. */
static void draw_fog(const Game *g, const Rom *rom, int view_x, int view_y, Picture *out) {
    if (!change_on(g, CHANGE_SCENERY) || !change_on(g, CHANGE_WEATHER)) return;
    const Scenery *s = scenery_paint(rom, &g->room, g->kind, g->area, g->section & 0x7F, g->night);
    if (s) weather_draw_fog(s, g->scene_steps, fades(g) ? clock_light(g) : 8, view_x, view_y - TOP, out);
}

static void draw_scene(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], int view_x, int view_y, Picture *out) {
    static const Flip none;
    picture_clear(out, colors[0]);
    if (change_on(g, CHANGE_SCENERY) && draw_scenery(g, rom, view_x, view_y, out)) return;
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

typedef struct { uint8_t figure, blink; bool right; int x, y; uint8_t weapon; /* Simon's own, or 0 */ } Shown;

enum { WHIPS = 0xFF };

/* Simon, the people and his weapons, if their painting is on. A knife that is nobody's yet is the golden one. */
static bool draw_people(const Game *g, const Rom *rom, Tiles tiles, Shown s, Picture *out) {
    enum { KNIFE = 0xAD };
    if (!change_on(g, CHANGE_PEOPLE) || (!s.weapon && people_has_weapon(s.figure))) return false;
    const int knife = s.figure != KNIFE || s.weapon == WEAPON_DAGGER ? 0 : s.weapon == WEAPON_SILVER_KNIFE ? PEOPLE_SILVER : PEOPLE_GOLD;
    return people_figure(out, rom, tiles, s.figure, s.right, s.blink | knife, s.x, s.y);
}

/* Enemies in their look, all others as painted. */
static void draw_look(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Shown s, Look look, Picture *out) {
    const Place place = { g->kind, g->area, g->section & 0x7F, g->night };
    if (draw_people(g, rom, tiles, s, out)) return;
    if (!s.weapon && change_on(g, CHANGE_ITEMS) && items_figure(out, rom, tiles, colors, s.figure, s.right, s.blink, s.x, s.y)) return;
    look_figure(out, rom, tiles, colors, place, look, s.figure, s.right, s.blink, s.x, s.y);
}

/* The looks are made for a place's full colors, so while those fade, the figures are drawn in full
 * and their dots darkened after. */
static void draw_figure(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], Shown s, Look look, Picture *out) {
    enum { NOTHING = 0xFF };
    static Picture alone;
    alone.open = out->open;
    if (!fades(g) || (!look && !change_on(g, CHANGE_PEOPLE) && !change_on(g, CHANGE_ITEMS))) {
        draw_look(g, rom, tiles, colors, s, look, out);
        return;
    }
    uint8_t full[32];
    world_colors(rom, g->kind, g->area, g->section & 0x7F, g->night, full);
    picture_clear(&alone, NOTHING);
    draw_look(g, rom, tiles, full, s, look, &alone);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (alone.dot[y][x] != NOTHING) out->dot[y][x] = clock_darker_dot(g, alone.dot[y][x]);
}

/* The new way of night and day: play stops in full sight. */
static bool turns_in_sight(const Game *g) { return g->mode == MODE_CUT || (g->mode == MODE_TEXT && g->box.modern); }

/* While he is safe after a hit, or back to life, he and his whip come and go. When all stands still he stays. */
static bool flashes_out(const Game *g) {
    enum { OFTEN = 4 };
    return change_on(g, CHANGE_SAFE) && g->mode == MODE_PLAY && !g->dying && g->safe / OFTEN % 2;
}

/* What sinks into a swamp is behind it: some lines show only Simon. The original forgets that while all stand still. */
static void draw_actors(const Game *g, const Rom *rom, Tiles tiles, const uint8_t colors[32], int from, Picture *out) {
    enum { BOG_LINES = 16 };
    const int none = VIEW_H;
    int bog = none;
    for (int i = 0; i < ACTORS && (g->mode == MODE_PLAY || g->mode == MODE_SHAKES || turns_in_sight(g)); i++)
        if (g->actors[i].type == ACTOR_BOG && g->actors[i].state & STATE_NO_TOUCH && !(g->actors[i].away & (AWAY_Y | AWAY_LOW))) bog = g->actors[i].y + 1;
    static Dot scene[BOG_LINES][VIEW_W];
    const int lines = bog >= none ? 0 : none - bog < BOG_LINES ? none - bog : BOG_LINES;
    if (lines) memcpy(scene, out->dot[bog], (size_t)lines * sizeof *scene);
    for (int i = ACTORS - 1; i >= 0; i--) {
        const Actor *a = &g->actors[i];
        const uint8_t hidden = out->open ? a->away & (uint8_t)~(AWAY_X | AWAY_SIDE) : a->away;
        if (a->type && !hidden) draw_figure(g, rom, tiles, colors, (Shown){ a->figure, a->blink, a->right, actor_x(a) - from, a->y, 0 }, (Look)g->enemy_look, out);
    }
    for (int i = THROWN - 1; i >= 0; i--) {
        const Actor *a = &g->thrown[i];
        if (a->type && !a->away) draw_figure(g, rom, tiles, colors, (Shown){ a->figure, a->blink, a->right, a->x - from, a->y, a->type }, LOOK_ORIGINAL, out);
    }
    for (int i = 1; i >= 0 && !flashes_out(g); i--) {
        const WhipMove *w = &g->whip_move;
        if (w->out && !w->part[i].aside) draw_figure(g, rom, tiles, colors, (Shown){ w->part[i].figure, w->blink, w->right, w->part[i].x - from, w->part[i].y, WHIPS }, LOOK_ORIGINAL, out);
    }
    if (lines) memcpy(out->dot[bog], scene, (size_t)lines * sizeof *scene);
}

static bool seen(const Game *g) {
    switch (g->mode) {
    case MODE_PLAY: case MODE_TEXT: case MODE_FADES: case MODE_BRIGHTENS: case MODE_LEVEL: case MODE_TALK: case MODE_SHAKES: case MODE_STATUS: case MODE_PAUSE: case MODE_CUT: case MODE_MENU: return !g->dark;
    default: return false;
    }
}

/* While the picture is black between two places, and while the text about the night or the day shows, the next scene is
 * painted bit by bit, so that nobody has to wait for it. */
static void paint_ahead(const Game *g, const Rom *rom) {
    if (g->front.part || !change_on(g, CHANGE_SCENERY)) return;
    const bool turns = g->mode == MODE_TEXT || g->mode == MODE_FADES || g->mode == MODE_TURNS;
    if (turns || g->mode == MODE_LOAD || g->dark) scenery_ahead(rom, &g->room, g->kind, g->area, g->section & 0x7F, turns ? !g->night : g->night);
}

/* What has no scene. False if there is one. */
static bool draw_page(const Game *g, const Rom *rom, Picture *out) {
    if (g->front.part && g->front.part != FRONT_WON) front_draw(g, rom, out);
    else if (g->mode == MODE_WAIT) front_draw_lives(g, rom, out);
    else if (!seen(g)) picture_clear(out, BLACK);
    else return false;
    return true;
}

typedef struct {
    Tiles tiles;
    uint8_t colors[32];
    int x, y;
    bool only_text; /* the original hides all but the text */
} View;

static View view_of(const Game *g, const Rom *rom) {
    View v = { .tiles = world_tiles(rom, g->kind, g->area), .only_text = g->mode == MODE_TEXT && !g->box.modern };
    world_colors(rom, g->kind, g->area, g->section & 0x7F, g->night, v.colors);
    if (g->flash_shows)
        for (int i = 1; i < 16; i += 4) v.colors[i] = FLASH_COLOR;
    if (fades(g)) clock_fade(g, v.colors);
    /* When play stops while he runs, the original's scene stays one step behind. */
    const bool stops = g->mode != MODE_PLAY && g->mode != MODE_SHAKES && !turns_in_sight(g);
    v.x = stops ? g->last_view_x : g->view_x, v.y = stops ? g->last_view_y : g->view_y;
    return v;
}

static bool box_hides(const Game *g, const View *v) { return v->only_text || ((g->mode == MODE_TALK || g->mode == MODE_STATUS) && g->box.hides); }

/* The scene and all in it, from so many dots beside the view on. */
static void draw_world(const Game *g, const Rom *rom, const View *v, int from, Picture *out) {
    const int left = v->x + from + (g->mode == MODE_SHAKES && g->mode_wait < SHAKES_FOR ? g->clock % 2 * 2 : 0);
    draw_scene(g, rom, v->tiles, v->colors, left, v->y, out);
    if (!box_hides(g, v)) {
        draw_actors(g, rom, v->tiles, v->colors, from, out);
        if (!flashes_out(g)) draw_figure(g, rom, v->tiles, v->colors, (Shown){ g->simon.figure, g->simon.blink, g->simon.right, g->simon.x - from, g->simon.y, 0 }, LOOK_ORIGINAL, out);
    }
    draw_fog(g, rom, left, v->y, out);
}

/* What stands at a place in the original's view. */
static void draw_over_view(const Game *g, const Rom *rom, const View *v, Picture *out) {
    if (box_hides(g, v)) box_draw(g, rom, v->tiles, v->colors, v->x, v->y, out);
    if (change_on(g, CHANGE_BOX) && g->mode == MODE_PLAY && g->near_someone && !g->box.at_once) dialog_draw_hint(g, rom, v->tiles, out);
}

/* What stands in the picture's middle; the scene's place under its left edge is x. */
static void draw_over_middle(const Game *g, const Rom *rom, const View *v, int x, Picture *out) {
    if (g->mode == MODE_PLAY && g->clue_shows) dialog_draw_clue(rom, v->tiles, out);
    if (g->mode == MODE_TALK && g->box.modern) dialog_draw(g, rom, v->tiles, x & 7, (v->y - TOP) & 7, out);
    if (g->mode == MODE_TEXT && !v->only_text) box_draw(g, rom, v->tiles, v->colors, x, v->y, out);
    if (g->mode == MODE_MENU) menu_draw(g, rom, out);
}

/* What stands in the upper corners. Not with the menus, and not when Dracula is slain. */
static bool has_corners(const Game *g, const View *v) { return !v->only_text && g->mode != MODE_MENU && !fades(g) && g->front.part != FRONT_WON; }

static void draw_right_corner(const Game *g, const Rom *rom, Picture *out) {
    if (change_on(g, CHANGE_SKY)) hud_draw_sky(rom, &(Sky){ g->day, g->hour, g->minute, g->night }, out->dot[0], VIEW_W);
}

/* The weapon comes into the medallion from the side to which he swaps. */
static int swap_slide(const Game *g) {
    const int left = g->swap_shows - (SWAP_SHOWS - ICON);
    return left > 0 ? left * g->swap_way : 0;
}

static void draw_row(const Game *g, const Rom *rom, int x, Picture *out) {
    SwapRow row = { .weapon = g->weapon, .laurels = g->laurels, .garlic = g->garlic, .name = menu_weapon_name(g->weapon) };
    for (int w = 0; w < WEAPON_COUNT; w++) row.left[w] = weapon_left(g, w);
    hud_draw_row(rom, &row, x, out->dot[0], VIEW_W);
}

static void draw_left_corner(const Game *g, const Rom *rom, const View *v, Picture *out) {
    enum { UNDER_HEARTS = 8, BESIDE_BAR = 32 };
    if (change_on(g, CHANGE_HUD)) {
        const HudState hud = { g->health, g->health_most, g->hearts, g->weapon, g->weapon == WEAPON_LAURELS ? g->laurels : g->garlic, g->clock, swap_slide(g) };
        hud_draw(rom, &hud, out->dot[0], VIEW_W);
    } else if (g->mode != MODE_SHAKES) render_life_bar(g, rom, v->tiles, v->colors, out); /* the original forgets it then */
    if (g->swap_shows && g->mode == MODE_PLAY) draw_row(g, rom, change_on(g, CHANGE_HUD) ? UNDER_HEARTS : BESIDE_BAR, out);
}

void render_game(const Game *g, const Rom *rom, Picture *out) {
    paint_ahead(g, rom);
    if (draw_page(g, rom, out)) return;
    const View v = view_of(g, rom);
    draw_world(g, rom, &v, 0, out);
    draw_over_view(g, rom, &v, out);
    draw_over_middle(g, rom, &v, v.x, out);
    if (!has_corners(g, &v)) return;
    draw_right_corner(g, rom, out);
    draw_left_corner(g, rom, &v, out);
}

/* The wide picture is drawn in pieces of the NES's size. */
void render_wide(const Game *g, const Rom *rom, WidePicture *out) {
    enum { RIGHT = WIDE_W - VIEW_W };
    static Picture piece;
    if (!change_on(g, CHANGE_WIDE)) {
        piece.open = false;
        render_game(g, rom, &piece);
        wide_center(out, VIEW_W, &piece);
        return;
    }
    paint_ahead(g, rom);
    piece.open = false;
    if (draw_page(g, rom, &piece)) {
        wide_center(out, WIDE_W, &piece);
        return;
    }
    piece.open = true;
    const View v = view_of(g, rom);
    const Sight sight = game_sight(g, v.x);
    const bool narrow = sight.to - sight.from == VIEW_W;
    const int view_at = narrow ? WIDE_SIDE : -sight.from; /* the view's left edge in the picture */
    if (narrow) {
        draw_world(g, rom, &v, 0, &piece);
        wide_center(out, WIDE_W, &piece);
    } else {
        out->w = WIDE_W;
        draw_world(g, rom, &v, sight.from, &piece);
        wide_put(out, 0, &piece);
        draw_world(g, rom, &v, sight.to - VIEW_W, &piece);
        wide_put(out, RIGHT, &piece);
    }
    wide_take(out, view_at, &piece);
    draw_over_view(g, rom, &v, &piece);
    wide_put(out, view_at, &piece);
    static Picture middle;
    middle.open = true;
    wide_take(out, WIDE_SIDE, &middle);
    draw_over_middle(g, rom, &v, v.x - view_at + WIDE_SIDE, &middle);
    if (g->mode == MODE_MENU) {
        static Picture left, right;
        wide_take(out, 0, &left), wide_take(out, RIGHT, &right);
        menu_darken(&left), menu_darken(&right);
        wide_put(out, 0, &left), wide_put(out, RIGHT, &right);
    }
    wide_put(out, WIDE_SIDE, &middle);
    if (!has_corners(g, &v)) return;
    wide_take(out, RIGHT, &piece);
    draw_right_corner(g, rom, &piece);
    wide_put(out, RIGHT, &piece);
    wide_take(out, 0, &piece);
    draw_left_corner(g, rom, &v, &piece);
    wide_put(out, 0, &piece);
}
