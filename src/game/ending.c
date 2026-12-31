#include "ending.h"

#include <string.h>

#include "game.h"
#include "grave.h"
#include "meadow.h"
#include "tale.h"

enum { BANK = 4 };

/* In the European release all of this stands a little earlier. */
static unsigned place(const Rom *rom, unsigned usa) {
    enum { EARLIER = 0x0E };
    return rom->pal ? usa - EARLIER : usa;
}

/* The figures: Simon, what comes out of the grave, and the fire over it. */
enum { SIMON = 0, HAND = 2, FIRE = 3 };
enum { KNEELS, WRITES, DARKENS, BURNS_NEXT, BURNS, OPENS_NEXT, OPENS, STAYS, OVER };

void ending_begin(Game *g, const Rom *rom) {
    enum { GOOD_BEFORE = 8, FAIR_BEFORE = 15, TILES = 0x0D, COLORS = 0x4D, X = 0x92, Y = 0xD8, STANDS = 0x4B };
    Ending *e = &g->front.ending;
    Screen *s = &g->front.screen;
    memset(e, 0, sizeof *e);
    s->tiles = TILES;
    s->sprites = TILES + 1;
    screen_picture(s, rom, SCREEN_GRAVE);
    e->which = g->day >= FAIR_BEFORE ? 0 : g->day >= GOOD_BEFORE ? 1 : 2;
    e->anew = change_on(g, CHANGE_STORY);
    /* The new game has the bright day for the best ending and the evening for the next. The night is made of the day. */
    screen_text(s, rom, (uint8_t)(COLORS + (!e->anew ? e->which : e->which == 1 ? 2 : 1)));
    /* Nobody tells the figures where to look: they still look where Simon, his whip and his weapon
     * did. The hand isn't even seen if the end of the whip was beside the view. */
    e->figure[SIMON].right = g->simon.right;
    e->figure[HAND].right = g->whipped_right;
    e->figure[FIRE].right = g->thrown[0].right;
    if (e->anew)
        for (int i = 0; i < ENDING_FIGURES; i++) e->figure[i].right = false;
    if (e->which) {
        e->figure[SIMON].figure = STANDS;
        e->figure[SIMON].x = X;
        e->figure[SIMON].y = Y;
    }
    game_sound(g, MUSIC_ENDING);
}

/* ---- the text: three times four pages of four lines ---- */

enum { TEXT_AT = 0x20B0, SPACE = 1 };

static void clear_text(Screen *s) {
    enum { LINES = 4, LINE = 0x40, WIDE = 15 };
    for (int i = 0; i < LINES; i++)
        for (int j = 0; j < WIDE; j++) screen_put(s, TEXT_AT + (unsigned)(i * LINE + j), SPACE);
}

/* The new game's fifth line stands before branches, so the scene's own tiles come back. */
static void clear_tale(Screen *s, const Rom *rom) {
    enum { LINE = 0x40, PAGE = 0x400 };
    static Screen scene;
    screen_picture(&scene, rom, SCREEN_GRAVE);
    for (unsigned i = 0; i < TALE_LINES; i++)
        for (unsigned j = 0; j < TALE_WIDE; j++) screen_put(s, TEXT_AT + i * LINE + j, scene.page[0][(TEXT_AT + i * LINE + j) % PAGE]);
}

/* The new words, at the original's pace. */
static void write_tale(Ending *e, const Rom *rom, Screen *s) {
    enum { LINE = 0x40, SIGN_FOR = 0x11, LINE_FOR = 0x35, PAGE_FOR = 0x40, ENDS_FOR = 0xFF, NIGHT_FOR = 0x90 };
    if (e->hold) {
        e->hold--;
        return;
    }
    if (e->pages == TALE_PAGES) {
        if (e->which) {
            e->wait = 0xA0;
            e->scene = STAYS;
        } else { /* as long as the original's evening falls */
            clear_tale(s, rom);
            e->wait = NIGHT_FOR;
            e->scene = DARKENS;
        }
        return;
    }
    if (e->writes) {
        clear_tale(s, rom);
        e->writes = e->line = 0;
        return;
    }
    const char sign = tale_line(e->which, e->pages, e->line)[e->col];
    if (sign) {
        if (sign != ' ') screen_put(s, TEXT_AT + e->line * (unsigned)LINE + e->col, tale_sign(sign));
        e->col++;
        e->hold = SIGN_FOR;
        return;
    }
    if (e->which == 1 && e->pages == 1 && !e->line) e->ash = ASH_PALE;
    e->col = 0;
    e->hold = LINE_FOR;
    if (++e->line < TALE_LINES && *tale_line(e->which, e->pages, e->line)) return;
    e->writes = 1; /* the page is full */
    e->hold = ++e->pages < TALE_PAGES ? LINE_FOR + PAGE_FOR : ENDS_FOR;
}

/* While the words go on, Simon turns gray and then to ash. */
static void turn_to_ash(Ending *e) {
    enum { PALE_FOR = 36, GRAY_FOR = 66, FALLS_FOR = 26 };
    if (!e->ash || !e->figure[SIMON].figure) return;
    if (++e->ash_wait < (e->ash == ASH_PALE ? PALE_FOR : e->ash == ASH_GRAY ? GRAY_FOR : FALLS_FOR)) return;
    e->ash_wait = 0;
    if (++e->ash == ASH_LAST) e->figure[SIMON].figure = 0;
}

static void write_text(Game *g, const Rom *rom) {
    enum { PAGE, LINE, SIGN, ENDS };
    enum { LINES_AT = 0xA45A, FIRST_LINES = 0xA309, PAGES = 4, PAGE_FOR = 0x40, SIGN_FOR = 0x11, LINE_FOR = 0x35, ENDS_FOR = 0xFF, DIGITS = 0xE0 };
    enum { END_OF_LINE = 2, END_OF_PAGE, END_OF_TEXT, TENS, ONES };
    Ending *e = &g->front.ending;
    Screen *s = &g->front.screen;
    if (e->hold) {
        e->hold--;
        return;
    }
    switch (e->writes) {
    case PAGE:
        e->line = rom_byte(rom, BANK, place(rom, FIRST_LINES) + e->which);
        e->pages = PAGES;
        e->writes = LINE;
        return;
    case LINE:
        e->col = 2; /* after the line's place */
        e->page_for = PAGE_FOR;
        e->writes = SIGN;
        return;
    case ENDS:
        if (e->which == 2) {
            clear_text(s);
            e->scene = DARKENS;
        } else {
            e->wait = e->which ? 0xA0 : 0xF0;
            e->scene = STAYS;
        }
        return;
    }
    const unsigned line = rom_word(rom, BANK, place(rom, LINES_AT) + e->line * 2u);
    uint8_t sign = rom_byte(rom, BANK, line + e->col);
    switch (sign) {
    case END_OF_LINE:
        e->line++;
        e->hold = LINE_FOR;
        e->writes = LINE;
        return;
    case END_OF_PAGE:
        if (--e->page_for) return;
        clear_text(s);
        e->line++;
        e->pages--;
        e->writes = e->pages ? LINE : PAGE;
        return;
    case END_OF_TEXT:
        e->writes = ENDS;
        e->hold = ENDS_FOR;
        return;
    case TENS: sign = (uint8_t)(g->day >= 10 ? DIGITS + g->day / 10 : SPACE); break;
    case ONES: sign = (uint8_t)(DIGITS + g->day % 10); break;
    }
    screen_put(s, ((unsigned)rom_byte(rom, BANK, line) << 8 | rom_byte(rom, BANK, line + 1)) + e->col, sign);
    e->col++;
    e->hold = SIGN_FOR;
}

/* ---- the scenes ---- */

/* The colors of the hand come with those of the original's night. The scene keeps its own. */
static void burn_colors(Screen *s, const Rom *rom) {
    enum { TEXT_NIGHT = 0x55, HALF = 16 };
    uint8_t scene[HALF];
    memcpy(scene, s->color, HALF);
    screen_text(s, rom, TEXT_NIGHT);
    memcpy(s->color, scene, HALF);
}

bool ending_step(Game *g, const Rom *rom) {
    enum { KNEELING = 0x4E, KNEELS_EVERY = 0x30, THEN = 0x40, SHADES = 0xA225, SHADE_FOR = 0x10, SIMON_GOES = 5, SHADES_END = 9 };
    enum { GRAVE_X = 0x90, GRAVE_Y = 0xAF, FIRE_FIGURE = 0xDD, FIRE_LOW = 0xAE, HAND_FIRST = 0xD7, HAND_LAST = 0xDC, HAND_SOON = 8, HAND_EVERY = 0x10, SOUND_GRAVE = 6 };
    Ending *e = &g->front.ending;
    turn_to_ash(e);
    switch (e->scene) {
    case KNEELS:
        if (e->which) {
            if (--e->figure[SIMON].wait) return true;
            e->figure[SIMON].wait = KNEELS_EVERY;
            if (++e->figure[SIMON].figure != KNEELING) return true;
        }
        e->wait = THEN;
        e->scene = WRITES;
        return true;
    case WRITES:
        if (e->anew) write_tale(e, rom, &g->front.screen);
        else write_text(g, rom);
        return true;
    case DARKENS:
        if (e->wait) {
            e->wait--;
            return true;
        }
        if (e->anew) {
            /* No fire: the earth opens, and there is the hand. */
            burn_colors(&g->front.screen, rom);
            e->figure[HAND].x = e->figure[FIRE].x = GRAVE_X;
            e->figure[HAND].y = e->figure[FIRE].y = GRAVE_Y;
            e->figure[HAND].figure = HAND_FIRST;
            e->figure[FIRE].figure = FIRE_LOW;
            e->figure[HAND].wait = HAND_EVERY;
            e->scene = OPENS;
            return true;
        }
        screen_text(&g->front.screen, rom, rom_byte(rom, BANK, place(rom, SHADES) + e->shade));
        e->wait = SHADE_FOR;
        e->shade++;
        if (e->shade == SIMON_GOES || e->shade == SHADES_END) e->figure[SIMON].figure = 0;
        if (e->shade == SHADES_END) e->scene = BURNS_NEXT;
        return true;
    case BURNS_NEXT:
        e->figure[HAND].x = e->figure[FIRE].x = GRAVE_X;
        e->figure[HAND].y = e->figure[FIRE].y = GRAVE_Y;
        e->figure[HAND].figure = HAND_FIRST;
        e->figure[HAND].hidden = g->whipped_aside;
        e->figure[FIRE].figure = FIRE_FIGURE;
        e->wait = 0;
        e->scene = BURNS;
        game_sound(g, SOUND_GRAVE);
        return true;
    case BURNS:
        if (g->clock & 1 && (g->random & 3) != 3) e->figure[FIRE].x = (uint8_t)(GRAVE_X + (g->random & 3) - 1);
        if (!--e->wait) e->scene = OPENS_NEXT;
        return true;
    case OPENS_NEXT:
        e->figure[FIRE].figure = FIRE_LOW;
        e->figure[FIRE].x = GRAVE_X;
        e->figure[HAND].wait = HAND_SOON;
        e->scene = OPENS;
        return true;
    case OPENS:
        if (--e->figure[HAND].wait) return true;
        e->figure[HAND].wait = HAND_EVERY;
        if (++e->figure[HAND].figure != HAND_LAST) return true;
        e->wait = THEN;
        e->scene = STAYS;
        return true;
    case STAYS:
        if (!(g->clock & 3) && !--e->wait) e->scene = OVER;
        return true;
    default: return false;
    }
}

static void draw_figures(const Front *f, const Rom *rom, int from, int to, Picture *out) {
    const Tiles tiles = screen_tiles(&f->screen, rom);
    for (int i = to; i >= from; i--)
        if (f->ending.figure[i].figure && !f->ending.figure[i].hidden) picture_figure(out, rom, tiles, f->screen.color, f->ending.figure[i].figure, f->ending.figure[i].right, 0, f->ending.figure[i].x, f->ending.figure[i].y);
}

void ending_draw(const Game *g, const Rom *rom, Picture *out) {
    static Picture alone;
    const Front *f = &g->front;
    if (!f->ending.anew) {
        screen_draw(&f->screen, rom, 0, out);
        draw_figures(f, rom, 0, ENDING_FIGURES - 1, out);
        return;
    }
    picture_clear(&alone, GRAVE_NOTHING);
    draw_figures(f, rom, 0, ENDING_FIGURES - 1, &alone);
    if (change_on(g, CHANGE_TITLE)) {
        meadow_draw(&f->screen, rom, f->ending.which, &alone, f->ending.ash, out);
        return;
    }
    screen_draw(&f->screen, rom, 0, out);
    if (f->ending.which) {
        if (f->ending.which == 1) grave_earth(out);
        grave_ash(out, &alone, f->ending.ash);
    } else {
        grave_night(out);
        grave_hand(out, &alone);
    }
}
