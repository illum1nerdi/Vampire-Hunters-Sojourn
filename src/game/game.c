#include "game.h"

#include <string.h>

#include "clock.h"
#include "dialog.h"
#include "enemies.h"
#include "places.h"
#include "simon.h"
#include "weapons.h"

enum { LOAD_STEPS = 32, DARK_STEPS = 3, WAIT_STEPS = 61, START_HEALTH = 48, START_HEARTS = 50, START_LIVES = 3, START_HOUR = 12 };
enum { FROM_RIGHT = 0x80, LEFT_OF_FIRST = 0xFF };

Sight game_sight(const Game *g, int view_x) {
    const int all = g->room.width * SCREEN_WIDTH;
    if (!change_on(g, CHANGE_WIDE) || all < WIDE_WIDTH) return (Sight){ 0, SCREEN_WIDTH };
    int left = view_x - (WIDE_WIDTH - SCREEN_WIDTH) / 2;
    if (left > all - WIDE_WIDTH) left = all - WIDE_WIDTH;
    if (left < 0) left = 0;
    return (Sight){ left - view_x, left - view_x + WIDE_WIDTH };
}

/* ---- what can be stood on, near the view ---- */

/* The original keeps 64 columns and 30 rows of the room in memory, by their class. It fills them
 * as the view moves: a row at once, a column in parts, a few rows in each step. What it has not
 * filled yet is still what was there before, and after a death also from where he died. */
enum { MEMORY_ROWS = 30, MEMORY_BLOCKS = 16, PAGE_BLOCKS = 8, BLOCK_COLS = 4, COLS_LEFT = 0x80, COLS_RIGHT = 0x160, ROWS_ABOVE = 8 };

static int first_block(const Game *g) { return (g->view_x - COLS_LEFT) >> 5; }
static int last_block(const Game *g) { return (g->view_x + COLS_RIGHT) >> 5; }
static int first_row(const Game *g) { return g->view_y < ROWS_ABOVE ? -1 : (g->view_y - ROWS_ABOVE) / 8; }
static int last_row(const Game *g) { return (g->view_y + SCREEN_HEIGHT) / 8; }

/* Beyond the room is whatever comes next in the ROM. */
static void remember(Game *g, const Rom *rom, int block, int row, int place) {
    uint8_t cells = 0;
    for (int i = 0; i < BLOCK_COLS; i++) cells = (uint8_t)(cells << 2 | world_class(rom, &g->room, block * BLOCK_COLS + i, row));
    g->ground.cells[place / PAGE_BLOCKS][row % MEMORY_ROWS][place % PAGE_BLOCKS] = cells;
}

static void columns_from_the_top(Game *g) {
    int row = 0;
    while (row < first_row(g)) row += MEMORY_ROWS;
    g->ground.next_row[0] = g->ground.next_row[1] = (int8_t)row;
}

static void remember_all(Game *g, const Rom *rom) {
    const int from = first_block(g), top = first_row(g);
    if (!g->place_on_ground) memset(g->ground.cells, 0, sizeof g->ground.cells);
    for (int block = from < 0 ? 0 : from; block < from + MEMORY_BLOCKS; block++)
        for (int row = top < 0 ? 0 : top; row <= last_row(g); row++) remember(g, rom, block, row, block % MEMORY_BLOCKS);
    g->ground.last_from = 0;
    g->ground.goes_x = g->ground.goes_y = 0;
    columns_from_the_top(g);
}

/* True if there was one to fill. */
static bool remember_row(Game *g, const Rom *rom) {
    const int top = first_row(g), from = first_block(g), to = last_block(g), goes = g->ground.goes_y & GOES_WHERE;
    if (top == g->ground.last_top) return false;
    g->ground.last_top = (int8_t)top;
    const int row = goes == GOES_BACK ? top : last_row(g);
    if (!goes || row < 0) return false;
    for (int block = from < 0 ? 0 : from; block <= to; block++) remember(g, rom, block, row, block % MEMORY_BLOCKS);
    return true;
}

/* Goes on until a fourth row is full, or the last one of the memory. */
static void remember_column(Game *g, const Rom *rom, bool right) {
    const int block = right ? last_block(g) : first_block(g), top = first_row(g);
    if (block < 0) return;
    int row = g->ground.next_row[right];
    for (;;) {
        if (row < 0) {
            row = 0;
            break;
        }
        int end, count = 0;
        bool wraps;
        do {
            remember(g, rom, block, row, block % MEMORY_BLOCKS);
            end = row++ % MEMORY_ROWS + 1;
            count++;
            wraps = row > last_row(g);
        } while (!wraps && end % 2);
        if (wraps) row = top;
        if ((!wraps || count > 1) && (end % 4 == 0 || end == MEMORY_ROWS)) break;
    }
    g->ground.next_row[right] = (int8_t)row;
}

/* Goes by where the view goes, even if a wall stops him. */
static void remember_more(Game *g, const Rom *rom) {
    const uint8_t x = g->ground.goes_x, y = g->ground.goes_y;
    if (remember_row(g, rom)) return;
    if (g->ground.last_from != first_block(g)) {
        g->ground.last_from = (int8_t)first_block(g);
        columns_from_the_top(g);
    }
    if (x == GOES_ON || x == GOES_BACK) remember_column(g, rom, x == GOES_ON);
    else if (y && !(y & GOES_ALONE)) columns_from_the_top(g);
}

void game_shut_door(Game *g) {
    enum { TOP = 16, BOTTOM = 24, WALL = TILE_SOLID_TOO << 6 | TILE_SOLID_TOO << 4 };
    for (int row = TOP; row < BOTTOM; row++) g->ground.cells[0][row][0] = (uint8_t)((g->ground.cells[0][row][0] & 0x0F) | WALL);
}

void game_break_block(Game *g, int col, int row) {
    world_break(&g->room, col, row);
    for (int i = 0; i < 2; i++) {
        uint8_t *cells = &g->ground.cells[col / 32 % 2][(row + i) % MEMORY_ROWS][col / BLOCK_COLS % PAGE_BLOCKS];
        *cells &= col % BLOCK_COLS < 2 ? 0x0F : 0xF0;
    }
}

TileClass game_tile_wide(const Game *g, int x, int y) {
    y = (uint8_t)y;
    if (y < SCENE_TOP) return TILE_AIR;
    const unsigned col = (unsigned)(g->view_x + x) / 8u;
    const int row = (g->view_y + y - SCENE_TOP) / 8 % MEMORY_ROWS;
    const uint8_t cells = g->ground.cells[col / 32 % 2][row][col / BLOCK_COLS % PAGE_BLOCKS];
    return (TileClass)(cells >> (6 - col % BLOCK_COLS * 2) & 3);
}

TileClass game_tile(const Game *g, int x, int y) { return game_tile_wide(g, (uint8_t)x, y); }

void game_music(Game *g, const Rom *rom) {
    enum { PIECES = 0xCCF5 };
    const bool in_mansion = g->kind == KIND_MANSION && game_inside(g);
    uint8_t piece = MUSIC_MANSION;
    const bool stays = g->music_due == MUSIC_STAYS;
    if (!in_mansion && g->music_due == MUSIC_BY_PLACE) piece = rom_byte(rom, FIXED_BANK, rom_place(rom, PIECES) + g->kind * 2u + g->night);
    const bool again = in_mansion || g->music_due == MUSIC_AT_THE_DOOR;
    g->music_due = MUSIC_STAYS;
    if (stays || (!again && piece == g->music)) return;
    game_sound(g, SOUND_STOP);
    game_sound(g, piece);
    g->music = piece;
}

static int section_number(const Game *g) { return g->section & 0x7F; }

/* The new section's room is lower or higher by what the area's list says. */
static void read_drop(Game *g, const Rom *rom) {
    if (g->section & FROM_RIGHT) g->drop = (int8_t)-world_drop(rom, g->record, section_number(g));
    else g->drop = (int8_t)world_drop(rom, g->record, g->section - 1);
}

/* To the first section of an area, or the last one when he comes from the right. */
static void first_section(Game *g, const Rom *rom) {
    g->record = world_area(rom, g->kind, g->area);
    g->section = g->section & FROM_RIGHT ? world_last_section(rom, g->record) | FROM_RIGHT : 0;
}

static void load_room(Game *g, const Rom *rom) {
    g->record = world_area(rom, g->kind, g->area);
    g->room = world_room(rom, g->kind, g->record, section_number(g));
}

/* Another kind of area takes one more step. */
static void leave_kind(Game *g) {
    g->room.branch = 0;
    g->mode = MODE_AREA;
}

/* An exit of three bytes. False if it leads to another kind of area. */
static bool take_exit(Game *g, const Rom *rom, unsigned at) {
    const uint8_t what = rom_byte(rom, 2, at), one = rom_byte(rom, 2, at + 1), two = rom_byte(rom, 2, at + 2);
    switch (what) {
    case 0xFF:
    case 0xFC:
        g->kind = one;
        g->area = two;
        if (what == 0xFC) g->drop = 1;
        g->drop_turns = what == 0xFF && g->section & FROM_RIGHT;
        leave_kind(g);
        return false;
    case 0xFB:
        g->area = one;
        g->section = two;
        g->record = world_area(rom, g->kind, g->area);
        return true;
    case 0xFA:
        g->area = two;
        first_section(g, rom);
        g->drop = 1;
        return true;
    default:
        g->area = two;
        first_section(g, rom);
        if (g->section & FROM_RIGHT) read_drop(g, rom);
        return true;
    }
}

/* Some rooms lead elsewhere from their lower screens. True if he takes that way. */
static bool take_branch(Game *g, const Rom *rom, bool *stays) {
    const bool to_right = !(g->section & FROM_RIGHT);
    if (!g->room.branch || to_right != (g->room.branch == 0xFE) || g->view_y < SCREEN_HEIGHT) return false;
    const int left = (to_right ? g->section - 1 : g->section + 1) & 0x7F; /* the section he left */
    g->drop = -1;
    *stays = world_section_byte(rom, g->record, left, 2) != 0xFF;
    if (*stays) {
        g->area = world_section_byte(rom, g->record, left, 4);
        first_section(g, rom);
        g->drop = -1;
        return true;
    }
    const int area = world_section_byte(rom, g->record, left, 4);
    g->kind = world_section_byte(rom, g->record, left, 3);
    g->area = (uint8_t)area;
    g->drop_turns = false;
    leave_kind(g);
    return true;
}

/* False if the area is of another kind, and there is more to do. */
static bool find_section(Game *g, const Rom *rom) {
    enum { LEFT_EXIT = 3, RIGHT_EXIT = 6 };
    bool stays = true;
    g->record = world_area(rom, g->kind, g->area);
    read_drop(g, rom);
    if (take_branch(g, rom, &stays)) {
        if (!stays) return false;
    } else if (g->section == LEFT_OF_FIRST) {
        if (!take_exit(g, rom, g->record + LEFT_EXIT)) return false;
    }
    while (section_number(g) > world_last_section(rom, g->record))
        if (!take_exit(g, rom, g->record + RIGHT_EXIT)) return false;
    load_room(g, rom);
    return true;
}

static void start_loading(Game *g, const Rom *rom) {
    remember_all(g, rom);
    g->mode = MODE_LOAD;
    g->mode_wait = LOAD_STEPS;
}

/* Puts him and the view at the side where he comes in. */
static void come_in(Game *g, const Rom *rom) {
    enum { SCREENS_MOST = 4, AT_LEFT = 0x10, AT_RIGHT = 0xE9, FLOOR = 0xBD };
    const bool from_right = g->section & FROM_RIGHT;
    const unsigned down = (uint8_t)(g->view_y / SCREEN_HEIGHT + g->drop);
    g->view_x = (uint16_t)(from_right ? (g->room.width - 1) * SCREEN_WIDTH : 0);
    g->view_y = (uint16_t)(g->view_y % SCREEN_HEIGHT + (down < SCREENS_MOST ? down : 0) * SCREEN_HEIGHT);
    g->simon.x = from_right ? AT_RIGHT : AT_LEFT;
    g->simon.right = !from_right;
    places_take_whirlwind(g);
    if (g->way_here) g->view_y -= g->view_y % SCREEN_HEIGHT;
    if (g->way_here || (!from_right && g->kind == KIND_CASTLE)) {
        g->simon.y = FLOOR;
        g->simon.state = SIMON_STANDS;
        g->simon.speed_y = 0;
    }
    start_loading(g, rom);
}

static void to_next_section(Game *g, const Rom *rom) {
    if (places_take_ferry(g)) {
        load_room(g, rom);
        come_in(g, rom);
        return;
    }
    /* One place that the original sends elsewhere. */
    if (g->kind == KIND_WOODS && g->area == 6 && g->section == 1) g->area = 7;
    if (find_section(g, rom)) come_in(g, rom);
}

static void to_next_area(Game *g, const Rom *rom) {
    enum { FLOOR = 0xBD };
    if (g->kind == KIND_MANSION) {
        g->view_y -= g->view_y % SCREEN_HEIGHT;
        g->simon.y = FLOOR;
        g->simon.state = SIMON_STANDS;
        g->simon.speed_y = 0;
    }
    g->music_due = MUSIC_BY_PLACE;
    first_section(g, rom);
    if (g->section & FROM_RIGHT && g->drop_turns) read_drop(g, rom);
    load_room(g, rom);
    actor_remove(&g->actors[ACTORS - 1]); /* the whirlwind lets go of him */
    come_in(g, rom);
}

void game_resume(Game *g) {
    enum { SAFE_AGAIN = 120, GATE_X = 0x80, GATE_Y = 0xBD };
    const Checkpoint *back = &g->back;
    g->view_x = back->view_x;
    g->view_y = back->view_y;
    g->simon.x = back->x;
    g->simon.y = back->y;
    g->kind = back->kind;
    g->area = back->area;
    g->section = back->section;
    if (g->kind == KIND_CASTLE) { /* there he starts at its gate */
        g->view_x = g->view_y = 0;
        g->simon.x = GATE_X;
        g->simon.y = GATE_Y;
        g->area = g->section = 0;
    }
    g->dying = 0;
    g->no_pause = false;
    g->whip_move.out = false;
    g->whip_move.part[0].figure = g->whip_move.part[1].figure = 0;
    g->simon.x_part = g->simon.y_part = 0;
    g->simon.speed_y = 0;
    g->simon.figure = g->simon.blink = 0;
    g->simon.state = g->simon.before = SIMON_STANDS;
    g->simon.jumping = false;
    g->place_on_ground = true;
    g->music_due = MUSIC_BY_PLACE;
    actors_clear(g);
    g->safe = SAFE_AGAIN;
    g->mode = MODE_WAIT;
    g->mode_wait = WAIT_STEPS;
}

static void back_to_life(Game *g) {
    game_resume(g);
    g->health = g->health_most;
    if (g->kind == KIND_CASTLE) g->hearts = START_HEARTS;
}

/* All as it is before he does anything, but for the options, the saved games and the buttons. */
static void start_over(Game *g) {
    Game new = { 0 };
    new.changes = g->changes;
    new.enemy_look = g->enemy_look;
    new.text_wait = g->text_wait;
    memcpy(new.option, g->option, sizeof new.option);
    memcpy(new.slots, g->slots, sizeof new.slots);
    new.last_slot = g->last_slot;
    new.news = g->news;
    new.held = g->held;
    new.held_before = g->held_before;
    new.pressed = g->pressed;
    new.clock = g->clock;
    new.laurel_for = g->laurel_for; /* the original forgets to end it */
    new.health = new.health_most = START_HEALTH;
    new.hearts = START_HEARTS;
    new.lives = START_LIVES;
    new.hour = START_HOUR;
    new.fade = 3;
    new.simon.x = 0x80;
    new.simon.y = 0xBD;
    *g = new;
}

/* The next step says how many lives he has left. */
static void say_lives(Game *g) {
    g->mode = MODE_WAIT;
    g->mode_wait = WAIT_STEPS + 1;
}

void game_start(Game *g, const Rom *rom) {
    start_over(g);
    load_room(g, rom);
    start_loading(g, rom);
}

void game_title(Game *g) {
    start_over(g);
    front_title(g);
}

void game_start_anew(Game *g) {
    start_over(g);
    say_lives(g);
}

void game_start_with_password(Game *g) {
    enum { STEP = 0x10 };
    const Game had = *g;
    start_over(g);
    g->hearts = 0;
    g->level = had.level;
    g->day = had.day;
    g->laurels = had.laurels;
    g->garlic = had.garlic;
    g->relics = had.relics;
    g->things = had.things;
    g->weapons = had.weapons;
    g->whip = had.whip;
    g->health_most = (uint8_t)(START_HEALTH + g->level / 2 * STEP); /* his health is not full then */
    say_lives(g);
}

void game_continue(Game *g) {
    g->front.part = FRONT_NONE;
    g->lives = START_LIVES;
    g->hearts = 0;
    g->experience = 0;
    back_to_life(g);
}

void game_enter(Game *g, int kind, int area, int section) {
    g->kind = (uint8_t)kind;
    g->area = (uint8_t)area;
    g->section = (uint8_t)section;
    g->mode = MODE_SECTION;
}

void game_level_up(Game *g) {
    enum { BLINKS = 60 };
    g->mode = MODE_LEVEL;
    g->level_step = 0;
    g->level_wait = BLINKS;
}

static void level_step(Game *g) {
    enum { STARTS, BLINKS, HEALS, ENDS };
    switch (g->level_step) {
    case STARTS:
        game_sound(g, SOUND_LEVEL);
        g->level_step = BLINKS;
        break;
    case BLINKS:
        g->simon.blink = g->clock & 3;
        if (--g->level_wait) break;
        g->simon.blink = 0;
        g->level_step = HEALS;
        break;
    case HEALS:
        if (g->clock & 3) break;
        game_sound(g, SOUND_HEALS);
        if (++g->health < g->health_most) break;
        g->health = g->health_most;
        g->level_step = ENDS;
        break;
    case ENDS: g->mode = MODE_PLAY; break;
    }
}

static void through_door(Game *g, const Rom *rom) {
    enum { LEFT = 0x10, FLOOR = 0xBD, START_SCREENS = 0xF7A6, FIRST_MANSION = 6 };
    g->simon.right = true;
    if (g->kind == KIND_MANSION) {
        const bool goes_in = !(g->section & FROM_RIGHT);
        find_section(g, rom);
        g->view_x = goes_in ? 0 : g->door.view_x;
        g->view_y = goes_in ? (uint16_t)(rom_byte(rom, FIXED_BANK, rom_place(rom, START_SCREENS) + g->area - FIRST_MANSION) * SCREEN_HEIGHT) : g->door.view_y;
        g->simon.x = goes_in ? LEFT : g->door.x;
        g->music_due = goes_in ? MUSIC_AT_THE_DOOR : MUSIC_BY_PLACE;
        if (!goes_in) g->simon.y = g->door.y;
        start_loading(g, rom);
        return;
    }
    if (game_inside(g) && !(g->section & FROM_RIGHT)) {
        load_room(g, rom);
        g->view_x = g->view_y = 0;
        g->simon.x = LEFT;
        g->simon.y = FLOOR;
    } else {
        g->area = g->door.area;
        g->section = 0;
        load_room(g, rom);
        g->view_x = g->door.view_x;
        g->view_y = g->door.view_y;
        g->simon.x = g->door.x;
        g->simon.y = g->door.y;
    }
    start_loading(g, rom);
}

static void play(Game *g, const Rom *rom) {
    if (g->clue_shows) g->clue_shows--;
    if (g->near_someone) {
        if (g->pressed & BUTTON_WHIP || g->box.at_once) {
            g->near_someone = 0;
            g->mode = MODE_TALK;
            g->box.modern = change_on(g, CHANGE_BOX);
            journal_hear(g, g->box.text);
            return;
        }
        g->near_someone--;
    }
    if (g->swap_shows) g->swap_shows--;
    if (g->turn && change_on(g, CHANGE_SWAP) && !g->dying && !g->castle.on) weapon_swap(g, g->turn);
    if (clock_step(g)) return;
    places_step(g);
    const int x = g->last_view_x = g->view_x, y = g->last_view_y = g->view_y;
    const bool was_dying = g->dying;
    simon_step(g, rom);
    if (g->mode == MODE_PLAY) remember_more(g, rom);
    /* In the very step in which he dies, the original moves them as in the step before. */
    if (was_dying || !g->dying) g->moved_x = (int8_t)(x - g->view_x), g->moved_y = (int8_t)(y - g->view_y - g->view_jumped);
    g->view_jumped = 0;
    whip_step(g, rom);
    weapons_step(g, rom);
    whip_breaks(g);
    if (g->moved_x || g->moved_y || g->who_at_once) actors_arrive(g, rom);
    actors_step(g, rom, g->moved_x, g->moved_y);
    actors_touch(g, rom);
}

/* Start opens the status box or the menus, and Select the menus at the map; without them it only stops all. Where a pause ends he plays on in the same step. */
static bool pauses(Game *g, const Rom *rom) {
    switch (g->mode) {
    case MODE_PLAY:
        if (g->no_pause || g->dark || g->simon.state == SIMON_CARRIED || g->castle.on || !(g->pressed & (BUTTON_START | BUTTON_SELECT))) return false;
        game_sound(g, SOUND_PAUSE);
        if (change_on(g, CHANGE_MENUS)) {
            g->mode = MODE_MENU;
            menu_open(g, g->pressed & BUTTON_START ? PAGE_INVENTORY : PAGE_MAP);
        } else if (g->pressed & BUTTON_START) {
            g->mode = MODE_STATUS;
            box_open(&g->box, BOX_STATUS, 0, 0);
        } else g->mode = MODE_PAUSE;
        return true;
    case MODE_STATUS:
        box_step(g, rom);
        if (!g->box.on) g->mode = MODE_PLAY;
        break;
    case MODE_MENU: /* the button that shuts it does nothing else */
        if (!menu_step(g, rom)) g->mode = MODE_PLAY;
        return true;
    case MODE_PAUSE:
        if (g->pressed & BUTTON_SELECT) g->mode = MODE_PLAY;
        break;
    default: return false;
    }
    return g->mode != MODE_PLAY;
}

void game_step(Game *g, const Rom *rom, uint8_t buttons) {
    g->pressed = buttons & (uint8_t)~g->held_before;
    g->held = g->held_before = buttons;
    g->sound_count = 0;
    g->wish = WISH_NOTHING;
    g->clock++;
    if (g->front.part) {
        front_step(g, rom);
        return;
    }
    if (pauses(g, rom)) return; /* not before the dark is over */
    if (g->dark) g->dark--;
    if (g->mode == MODE_PLAY || g->mode == MODE_SHAKES) g->scene_steps++;
    switch (g->mode) {
    case MODE_PLAY:
        play(g, rom);
        if (g->mode == MODE_PLAY) atlas_see(g);
        break;
    case MODE_TEXT: case MODE_FADES: case MODE_TURNS: case MODE_BRIGHTENS: case MODE_CUT: clock_change_step(g, rom); break;
    case MODE_LEVEL: level_step(g); break;
    case MODE_TALK:
        if (g->box.modern) dialog_step(g, rom);
        else box_step(g, rom);
        if (!g->box.on) g->mode = MODE_PLAY;
        break;
    case MODE_DOOR: through_door(g, rom); break;
    case MODE_SECTION: to_next_section(g, rom); break;
    case MODE_AREA: to_next_area(g, rom); break;
    case MODE_LOAD:
        if (--g->mode_wait) break;
        if (g->place_on_ground) simon_to_ground(g);
        g->place_on_ground = false;
        actors_enter(g, rom);
        game_music(g, rom);
        g->near_someone = 0;
        g->view_locked = g->kind == KIND_TOWN && game_inside(g) && !g->section;
        places_enter(g);
        g->mode = MODE_PLAY;
        g->dark = DARK_STEPS + 1;
        break;
    case MODE_WAIT:
        if (--g->mode_wait) break;
        load_room(g, rom);
        start_loading(g, rom);
        break;
    case MODE_DEAD:
        game_sound(g, SOUND_STOP);
        if (--g->lives) back_to_life(g);
        else front_over(g, rom);
        break;
    case MODE_SHAKES:
        if (g->mode_wait) g->mode_wait--;
        else g->mode = MODE_PLAY;
        break;
    case MODE_STATUS: case MODE_PAUSE: case MODE_MENU: break; /* see pauses */
    }
}
