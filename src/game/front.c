#include "front.h"

#include <string.h>

#include "game.h"
#include "letters.h"
#include "news.h"
#include "tale.h"
#include "title.h"
#include "wall.h"

/* The numbers of the texts in the ROM. Those of colors are texts there, too. */
enum {
    TEXT_TITLE = 0x00, TEXT_TITLE_COLORS = 0x06, TEXT_OVER = 0x07, TEXT_STORY = 0x09, TEXT_LIVES = 0x0B, TEXT_PLAIN_COLORS = 0x1E, TEXT_PUSH_START = 0x56,
    TEXT_WRONG = 0x59, TEXT_RIGHT, TEXT_ENTER, TEXT_ENTER_COLORS, TEXT_SHOWN_COLORS, TEXT_MENU
};
/* Which tiles the ROM has for them. */
enum { TILES_PLAIN = 0, TILES_MENU = 0x12, TILES_TITLE = 0x0F, TILES_PASSWORD = 0x10 };
enum { FADES_FOR = 0xC0, SIGN_BLANK = 0 };

static void go_to(Front *f, FrontPart part) {
    f->part = (uint8_t)part;
    f->at = 0;
}

static void picture(Front *f, const Rom *rom, int number, uint8_t text) {
    screen_picture(&f->screen, rom, number);
    screen_text(&f->screen, rom, text);
}

/* ---- the title ---- */

enum { TITLE_FOR = 0xB4 };

static void title_again(Game *g, const Rom *rom) {
    Front *f = &g->front;
    screen_text(&f->screen, rom, TEXT_PUSH_START); /* and the opening's second half */
    if (change_on(g, CHANGE_STORY)) tale_open(&f->screen);
    f->x = 0;
    f->wait = TITLE_FOR;
    go_to(f, FRONT_TITLE);
}

void front_title(Game *g) {
    memset(&g->front, 0, sizeof g->front);
    g->front.part = FRONT_COMES;
}

static void title(Front *f) {
    enum { STAYS, GOES };
    if (f->at == STAYS) {
        if (!--f->wait) f->at = GOES;
        return;
    }
    f->x = (uint16_t)((f->x + 1) % (2 * SCREEN_WIDTH));
    if (f->x % SCREEN_WIDTH) return;
    f->wait = TITLE_FOR;
    f->at = STAYS;
}

/* ---- start, or a password ---- */

enum { MENU_CHOOSES = 4 };

bool front_chooses(const Game *g) { return g->front.part == FRONT_MENU && g->front.at >= MENU_CHOOSES; }

static void start_game(Game *g) {
    game_sound(g, SOUND_FADE);
    g->front.wait = FADES_FOR;
    go_to(&g->front, FRONT_STARTS);
}

/* The new game's lines are drawn over the box, as it has no room for four in the original's rows; see draw_words. */
static void clear_lines(Front *f) {
    enum { ROW_OF_START = 0x220C, ROW_OF_PASSWORD = 0x226C, WIDTH = 10 };
    for (unsigned i = 0; i < WIDTH; i++) screen_put(&f->screen, ROW_OF_START + i, SPACE), screen_put(&f->screen, ROW_OF_PASSWORD + i, SPACE);
}

/* The one he saved last, if it is still there. */
static uint8_t latest_slot(const Game *g) {
    uint8_t slot = g->last_slot;
    for (int i = 0; i < SLOTS && g->slots[slot].state != SLOT_FULL; i++) slot = (uint8_t)i;
    return slot;
}

static void choose_line(Game *g) {
    enum { YES = BUTTON_START | BUTTON_WHIP, ON = BUTTON_DOWN | BUTTON_SELECT };
    Front *f = &g->front;
    const int first = menu_has_saved(g) ? LINE_CONTINUE : LINE_NEW, count = FRONT_LINES - first;
    if (!f->offers) clear_lines(f);
    if (!f->offers || f->chosen < first) f->chosen = (uint8_t)first;
    f->offers = true;
    f->beside = f->chosen;
    if (g->news.page) news_step(g);
    else if (g->pressed & YES) {
        switch (f->chosen) {
        case LINE_CONTINUE:
            g->menu.slot = latest_slot(g);
            g->wish = WISH_LOAD;
            break;
        case LINE_NEW: start_game(g); break;
        case LINE_LOAD: go_to(f, FRONT_LOADS); break;
        default: g->wish = WISH_QUIT; break;
        }
    } else if (g->pressed & (ON | BUTTON_UP)) {
        game_sound(g, SOUND_SIGN);
        f->chosen = (uint8_t)(first + (f->chosen - first + (g->pressed & BUTTON_UP ? count - 1 : 1)) % count);
    } else if (g->checks && *g->news.now) {
        game_sound(g, SOUND_CHOOSES);
        news_open(g, NEWS_CHECKS);
        g->wish = WISH_CHECK;
    }
}

static void menu(Game *g, const Rom *rom) {
    enum { CLEARS, WRITES, DRAWS, PLAYS_ON };
    Front *f = &g->front;
    switch (f->at) {
    case CLEARS:
        f->x = 0;
        screen_picture(&f->screen, rom, SCREEN_EMPTY);
        break;
    case WRITES:
        f->screen.tiles = TILES_MENU;
        screen_text(&f->screen, rom, TEXT_MENU);
        break;
    case DRAWS:
        screen_picture(&f->screen, rom, SCREEN_MENU);
        if (change_on(g, CHANGE_MENUS)) clear_lines(f);
        break;
    case PLAYS_ON:
        game_sound(g, MUSIC_NAME);
        f->chosen = 0;
        break;
    default:
        f->points = 0xF1;
        if (change_on(g, CHANGE_MENUS)) {
            choose_line(g);
            return;
        }
        if (f->offers) { /* the switch was just turned off */
            f->offers = false;
            f->points = f->at = 0;
            news_open(g, NEWS_SHUT);
            return;
        }
        f->beside = f->chosen;
        if (g->pressed & BUTTON_START) {
            if (f->chosen) go_to(f, FRONT_ENTER);
            else start_game(g);
        } else if (g->pressed & BUTTON_SELECT) {
            game_sound(g, SOUND_SIGN);
            f->chosen ^= 1;
        }
        return;
    }
    f->at++;
}

/* ---- the saved games ---- */

static void load(Game *g) {
    const LoadStep step = menu_load_step(g);
    if (step == LOAD_STAYS) return;
    g->front.offers = false;
    go_to(&g->front, step == LOAD_TYPES ? FRONT_ENTER : FRONT_MENU);
}

/* ---- passwords ---- */

enum { ROW = 8, COLS = 10, LAST_ROW = 3, LAST_COLS = 9 };

/* The console's address of a sign's place: two rows of eight, with a gap in the middle. */
static unsigned sign_address(unsigned row, int gap, int place) {
    enum { NEXT = 0x40 };
    return row + (unsigned)(place / ROW * NEXT + place % ROW + place % ROW / 4 * gap);
}

static void write_sign(Front *f, uint8_t sign) {
    enum { TYPED = 0x218C };
    screen_put(&f->screen, sign_address(TYPED, 1, f->place), sign);
    f->typed[f->place] = sign;
}

static void move_to(Game *g, int place) {
    game_sound(g, SOUND_HEALS);
    g->front.place = (uint8_t)(place < 0 || place >= PASSWORD_SIGNS ? 0 : place);
}

/* The last row is one short: it ends with two arrows and the end, which is as wide as two. */
static void move_cursor(Game *g) {
    Front *f = &g->front;
    game_sound(g, SOUND_SIGN);
    if (g->held & (BUTTON_LEFT | BUTTON_RIGHT)) {
        const int cols = f->row == LAST_ROW ? LAST_COLS : COLS;
        f->col = (uint8_t)((f->col + (g->held & BUTTON_RIGHT ? 1 : cols - 1)) % cols);
    } else {
        const int rows = f->col == LAST_COLS ? LAST_ROW : LAST_ROW + 1;
        f->row = (uint8_t)((f->row + (g->held & BUTTON_UP ? rows - 1 : 1)) % rows);
    }
    f->sign = (uint8_t)(f->row * COLS + f->col);
}

static void type_sign(Game *g) {
    enum { SIGNS = 36, BACK = SIGNS, FORTH, EVERY = 8, LINE = 0xEF, POINTER = 0xF0, BUTTONS = BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT };
    Front *f = &g->front;
    if (g->pressed & BUTTON_JUMP) {
        if (f->sign < SIGNS) {
            write_sign(f, (uint8_t)(f->sign + 1));
            move_to(g, f->place + 1);
        } else if (f->sign == BACK) move_to(g, f->place - 1);
        else if (f->sign == FORTH) move_to(g, f->place + 1);
        else f->at++;
    } else if (g->pressed & BUTTON_WHIP) {
        game_sound(g, SOUND_HEALS);
        write_sign(f, SIGN_BLANK);
        move_to(g, f->place - 1);
    } else if (g->clock % EVERY == 0) {
        f->under ^= LINE;
        if (g->held & BUTTONS) move_cursor(g);
    }
    f->points = POINTER;
}

static bool right_password(Game *g, const Rom *rom) {
    const Front *f = &g->front;
    uint8_t signs[PASSWORD_SIGNS];
    for (int i = 0; i < PASSWORD_SIGNS; i++) {
        if (!f->typed[i]) return false;
        signs[i] = (uint8_t)(f->typed[i] - 1);
    }
    return password_read(g, rom, signs);
}

static void enter_password(Game *g, const Rom *rom) {
    enum { COLORS, DRAWS, TYPES, CHECKS, WRONG, RIGHT, LINE = 0xEF, POINTER = 0xF0, WRONG_FOR = 0x80 };
    Front *f = &g->front;
    switch (f->at) {
    case COLORS:
        f->screen.tiles = TILES_PASSWORD;
        f->screen.sprites = TILES_PASSWORD + 1;
        f->points = f->under = 0;
        screen_text(&f->screen, rom, TEXT_ENTER_COLORS);
        f->at++;
        break;
    case DRAWS:
        screen_picture(&f->screen, rom, SCREEN_ENTER);
        memset(f->typed, 0, sizeof f->typed);
        f->place = f->row = f->col = 0;
        f->under = LINE;
        f->points = POINTER;
        f->at++;
        break;
    case TYPES: type_sign(g); break;
    case CHECKS:
        if (right_password(g, rom)) {
            screen_text(&f->screen, rom, TEXT_RIGHT);
            game_sound(g, SOUND_FADE);
            game_sound(g, SOUND_BOUGHT);
            f->wait = FADES_FOR;
            f->at = RIGHT;
        } else {
            screen_text(&f->screen, rom, TEXT_WRONG);
            game_sound(g, SOUND_REFUSED);
            f->wait = WRONG_FOR;
            f->at = WRONG;
        }
        break;
    case WRONG:
        if (--f->wait) break;
        screen_text(&f->screen, rom, TEXT_ENTER);
        f->at = TYPES;
        break;
    default:
        if (!--f->wait) game_start_with_password(g);
        break;
    }
}

/* Start, and with the new menus also the button that chooses there. */
static bool goes_on(const Game *g) { return g->pressed & (BUTTON_START | (change_on(g, CHANGE_MENUS) ? BUTTON_WHIP : 0)); }

static void show_password(Game *g, const Rom *rom) {
    enum { TILES, MAKES, DRAWS, WRITES, STAYS, FADES, ENDS, SHOWN = 0x22AB };
    Front *f = &g->front;
    switch (f->at) {
    case TILES:
        f->screen.tiles = TILES_PASSWORD;
        f->screen.sprites = TILES_PASSWORD + 1;
        break;
    case MAKES:
        password_make(g, rom, f->typed);
        screen_text(&f->screen, rom, TEXT_SHOWN_COLORS);
        break;
    case DRAWS:
        f->points = f->under = 0;
        screen_picture(&f->screen, rom, SCREEN_SHOWN);
        break;
    case WRITES:
        game_sound(g, MUSIC_NAME);
        for (int i = 0; i < PASSWORD_SIGNS; i++) screen_put(&f->screen, sign_address(SHOWN, 2, i), (uint8_t)(f->typed[i] + 1));
        break;
    case STAYS:
        if (!goes_on(g)) return;
        game_sound(g, SOUND_FADE);
        f->wait = FADES_FOR;
        break;
    case FADES:
        if (--f->wait) return;
        break;
    case ENDS:
        f->screen.tiles = TILES_PLAIN;
        f->screen.sprites = TILES_PLAIN + 1;
        picture(f, rom, SCREEN_EMPTY, TEXT_OVER);
        f->chosen = 0;
        go_to(f, FRONT_OVER);
        return;
    }
    f->at++;
}

/* ---- the end of a game ---- */

void front_over(Game *g, const Rom *rom) {
    Front *f = &g->front;
    memset(f, 0, sizeof *f);
    world_colors(rom, g->kind, g->area, g->section & 0x7F, g->night, f->screen.color); /* the heart keeps the place's */
    f->screen.tiles = TILES_PLAIN;
    f->screen.sprites = TILES_PLAIN + 1;
    picture(f, rom, SCREEN_EMPTY, TEXT_PLAIN_COLORS);
    screen_text(&f->screen, rom, TEXT_OVER);
    game_sound(g, MUSIC_GAME_OVER);
    f->part = FRONT_OVER;
}

static void over(Game *g, const Rom *rom) {
    enum { COLORS, POINTER = 0x8B, DEAF = 30 };
    Front *f = &g->front;
    if (f->at == COLORS) {
        screen_text(&f->screen, rom, TEXT_PLAIN_COLORS);
        f->at++;
        return;
    }
    f->points = POINTER;
    f->beside = f->chosen;
    /* He may still be fighting for his life when this comes. */
    if (f->wait < DEAF) f->wait++;
    if (g->pressed & BUTTON_START || (f->wait == DEAF && goes_on(g))) {
        f->points = f->wait = 0;
        if (f->chosen) go_to(f, FRONT_SHOWS);
        else game_continue(g);
    } else if (g->pressed & BUTTON_SELECT) f->chosen ^= 1;
}

/* ---- Dracula is slain ---- */

void front_won(Game *g) {
    enum { STAYS_FOR = 0xC0 };
    memset(&g->front, 0, sizeof g->front);
    g->front.part = FRONT_WON;
    g->front.wait = STAYS_FOR;
}

static void won(Game *g, const Rom *rom) {
    enum { STAYS, CLEARS, BEGINS };
    Front *f = &g->front;
    if (f->at == STAYS && --f->wait) return;
    if (f->at++ < BEGINS) return;
    ending_begin(g, rom);
    go_to(f, FRONT_ENDS);
}

/* ---- all of it ---- */

void front_step(Game *g, const Rom *rom) {
    Front *f = &g->front;
    if (f->part == FRONT_TITLE && g->pressed & (BUTTON_START | BUTTON_SELECT)) {
        if (g->pressed & BUTTON_START && !f->x) go_to(f, FRONT_MENU);
        else title_again(g, rom);
    }
    if (f->part == FRONT_ENDS) {
        if (ending_step(g, rom)) f->at = f->ending.scene;
        else front_title(g); /* which comes at once */
    }
    switch (f->part) {
    case FRONT_COMES:
        game_sound(g, SOUND_STOP);
        f->screen.tiles = TILES_TITLE;
        picture(f, rom, SCREEN_TITLE, TEXT_TITLE_COLORS);
        screen_text(&f->screen, rom, TEXT_STORY);
        screen_text(&f->screen, rom, TEXT_TITLE);
        title_again(g, rom);
        if (!f->at_once) break;
        f->at_once = false;
        go_to(f, FRONT_MENU);
        menu(g, rom);
        break;
    case FRONT_TITLE: title(f); break;
    case FRONT_MENU: menu(g, rom); break;
    case FRONT_LOADS: load(g); break;
    case FRONT_ENTER: enter_password(g, rom); break;
    case FRONT_STARTS:
        if (f->wait) f->wait--;
        else game_start_anew(g);
        break;
    case FRONT_OVER: over(g, rom); break;
    case FRONT_SHOWS: show_password(g, rom); break;
    case FRONT_WON: won(g, rom); break;
    default: break;
    }
}

/* Here the console's sprites are single tiles. */
static void draw_cursor(const Game *g, const Rom *rom, uint8_t figure, int x, int y, Picture *out) {
    const Front *f = &g->front;
    const Tiles tiles = screen_tiles(&f->screen, rom);
    if (f->part != FRONT_ENTER) {
        /* After an ending it still looks where the whip did, if that was out. */
        picture_figure(out, rom, tiles, f->screen.color, figure, g->whip_move.out && g->whip_move.right, 0, x, y);
        return;
    }
    FigurePart part[FIGURE_MOST];
    for (int i = figure_parts(rom, figure, 0, part) - 1; i >= 0; i--) {
        const FigurePart q = figure_part_at(out, part[i], false, x, y);
        picture_tile(out, tiles.sprites + q.number * 16, f->screen.color + 16 + (q.flags & 3) * 4, (Flip){ q.flags & 0x40, q.flags & 0x80 }, q.x, q.y + 1);
    }
}

/* The new game's lines. Four stand closer. */
typedef struct { int first, top, apart; } Rows;
static Rows rows_of(const Game *g) { return menu_has_saved(g) ? (Rows){ LINE_CONTINUE, 0x79, 12 } : (Rows){ LINE_NEW, 0x7C, 15 }; }

static void draw_words(const Game *g, const Rom *rom, bool painted, Picture *out) {
    enum { LEFT = 0x60, WHITE = 0x20, TOP = 1 };
    static Picture alone;
    static const char *const WORDS[FRONT_LINES] = { "CONTINUE", "NEW GAME", "LOAD GAME", "QUIT GAME" };
    const Rows r = rows_of(g);
    const Sheet s = { rom, screen_tiles(&g->front.screen, rom), 0, 0, painted ? &alone : out, NULL };
    if (painted) picture_clear(&alone, TITLE_NOTHING);
    for (int i = r.first; i < FRONT_LINES; i++) put_text(&s, WORDS[i], LEFT, r.top + (i - r.first) * r.apart, WHITE);
    for (int i = r.first; i < FRONT_LINES && painted; i++) title_draw_words(&alone, r.top + (i - r.first) * r.apart + TOP, out);
}

enum { ENTRY_THERE = 2, PASSWORD_THERE = 3 };
/* For a step or two the original has new tiles under the old picture. */
static bool half_there(const Front *f) { return (f->part == FRONT_ENTER && f->at < ENTRY_THERE) || (f->part == FRONT_SHOWS && f->at && f->at < PASSWORD_THERE); }

/* All of these in the SNES's colors, once a picture is there. */
static bool draw_painted(const Game *g, const Rom *rom, Picture *out) {
    enum { MENU_THERE = 3 };
    const Front *f = &g->front;
    if (!change_on(g, CHANGE_TITLE)) return false;
    if (f->part == FRONT_TITLE) title_draw(&f->screen, rom, f->x, out);
    else if (f->part == FRONT_STARTS || (f->part == FRONT_MENU && f->at >= MENU_THERE)) title_draw_menu(&f->screen, rom, out);
    else if (f->part == FRONT_ENTER) wall_draw_entry(&f->screen, rom, out);
    else if (f->part == FRONT_SHOWS && f->at >= PASSWORD_THERE) wall_draw_shown(&f->screen, rom, out);
    else if (f->part == FRONT_OVER || f->part == FRONT_SHOWS) {
        screen_draw(&f->screen, rom, 0, out);
        wall_words(out);
    } else return false;
    return true;
}

void front_draw(const Game *g, const Rom *rom, Picture *out) {
    const Front *f = &g->front;
    if (f->part == FRONT_ENDS) {
        ending_draw(g, rom, out);
        return;
    }
    if (f->part == FRONT_LOADS) {
        menu_load_draw(g, rom, out);
        return;
    }
    if (change_on(g, CHANGE_TITLE) && half_there(f)) {
        picture_clear(out, BLACK);
        return;
    }
    const bool painted = draw_painted(g, rom, out);
    if (!painted) screen_draw(&f->screen, rom, f->x, out);
    static Picture alone;
    if (painted) picture_clear(&alone, TITLE_NOTHING);
    Picture *cursors = painted ? &alone : out;
    if (f->part == FRONT_ENTER) {
        static const uint8_t place_x[ROW] = { 0x60, 0x68, 0x70, 0x78, 0x88, 0x90, 0x98, 0xA0 };
        if (f->points) draw_cursor(g, rom, f->points, 0x30 + f->col * 16, 0x97 + f->row * 16, cursors);
        if (f->under) draw_cursor(g, rom, f->under, place_x[f->place % ROW], 0x67 + f->place / ROW * 16, cursors);
        if (painted) title_draw_cursor(&alone, out);
    } else if (f->points) {
        const bool over = f->part == FRONT_OVER;
        const Rows r = rows_of(g);
        if (f->offers) draw_words(g, rom, painted, out);
        draw_cursor(g, rom, f->points, over ? 0x60 : 0x58, over ? (f->beside ? 0xA0 : 0x88) : f->offers ? r.top + (f->beside - r.first) * r.apart : (f->beside ? 0x98 : 0x80), cursors);
        if (painted && over) wall_draw_heart(&alone, out);
        else if (painted) title_draw_cursor(&alone, out);
    }
    if (f->part != FRONT_MENU || !f->offers) return;
    news_draw_version(g, rom, painted, out);
    if (g->news.page) news_draw(g, rom, out);
}

void front_draw_lives(const Game *g, const Rom *rom, Picture *out) {
    enum { DIGITS = 0x36, PLACE = 0x2232 };
    static Screen s;
    memset(&s, 0, sizeof s);
    s.sprites = TILES_PLAIN + 1;
    screen_text(&s, rom, TEXT_PLAIN_COLORS);
    screen_text(&s, rom, TEXT_LIVES);
    screen_put(&s, PLACE, (uint8_t)(DIGITS + g->lives));
    screen_draw(&s, rom, 0, out);
    if (change_on(g, CHANGE_TITLE)) wall_words(out);
}
