#include "news.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "letters.h"
#include "title.h"

enum { BLUE = 0x11, DEEP = 0x01, RED = 0x15, WHITE = 0x20, GRAY = 0x10 };
static const uint8_t FRAME[4] = { BLACK, BLUE, WHITE, RED };
enum { BOX_X = 24, BOX_Y = 97, BOX_W = 208, BOX_H = 88, LEFT = 40, COLS = 22, HEAD_Y = BOX_Y + 9, RULE_Y = BOX_Y + 16, WORDS_Y = BOX_Y + 28, APART = 10, ANSWER_Y = BOX_Y + 69 };

void news_open(Game *g, NewsPage page) {
    g->news.page = (uint8_t)page;
    g->news.no = false;
    g->news.clock = g->news.percent = 0;
}

void news_step(Game *g) {
    /* A button he was about to press on the page before must not answer. */
    enum { DEAF = 20, YES = BUTTON_WHIP | BUTTON_START, WAYS = BUTTON_LEFT | BUTTON_RIGHT | BUTTON_UP | BUTTON_DOWN | BUTTON_SELECT };
    News *n = &g->news;
    if (++n->clock <= DEAF) return;
    const bool asks = n->page == NEWS_ASKS;
    if (asks && g->pressed & YES && !n->no) {
        game_sound(g, SOUND_BOUGHT);
        news_open(g, NEWS_LOADS);
        g->wish = WISH_UPDATE;
    } else if (g->pressed & (YES | BUTTON_JUMP)) {
        game_sound(g, SOUND_CHOOSES);
        news_open(g, NEWS_SHUT);
        g->wish = WISH_NO_NEWS;
    } else if (asks && g->pressed & WAYS) {
        game_sound(g, SOUND_CHOOSES);
        n->no = !n->no;
    }
}

/* ---- the picture ---- */

static void put_answer(const Sheet *s, const Game *g, const char *text, int x, bool here) {
    static const char *const ARROW[7] = { "...11...", "...111..", "1111111.", "11111111", "1111111.", "...111..", "...11..." };
    static const uint8_t red[4] = { RED, RED, RED, RED };
    enum { BEFORE = 13 };
    if (here && (g->clock >> 3) % 4 < 3) put_art(s, ARROW, 7, x - BEFORE, ANSWER_Y, red);
    put_text(s, text, x, ANSWER_Y, here ? WHITE : GRAY);
}

/* Breaks lines between words. Returns where the next line is. */
static int put_lines(const Sheet *s, const char *text, int y, uint8_t color) {
    char line[COLS + 1];
    for (; *text; y += APART) {
        size_t count = strlen(text);
        if (count > COLS) {
            for (count = COLS; count && text[count] != ' '; count--) {}
            if (!count) count = COLS;
        }
        for (size_t i = 0; i < count; i++) line[i] = (char)toupper((unsigned char)text[i]);
        line[count] = 0;
        put_text(s, line, LEFT, y, color);
        text += count;
        while (*text == ' ') text++;
    }
    return y;
}

void news_draw(const Game *g, const Rom *rom, Picture *out) {
    enum { FIRST = LEFT + 13, SECOND = LEFT + 80, ASK_Y = WORDS_Y + 24, BAR_Y = BOX_Y + 48, BAR_W = 176, BAR_H = 8, DOTS = 4 };
    static const char *const HEADS[NEWS_PAGES] = {
        [NEWS_CHECKS] = "UPDATES", [NEWS_ASKS] = "NEW VERSION", [NEWS_CONFIRMS] = "ONE MORE STEP", [NEWS_NEWEST] = "UPDATES",
        [NEWS_OFFLINE] = "UPDATES", [NEWS_ELSEWHERE] = "NEW VERSION", [NEWS_FAILED] = "UPDATE FAILED",
    };
    const News *n = &g->news;
    char text[64];
    menu_darken(out);
    const Sheet box = { rom, { rom->chr, rom->chr }, BOX_X, BOX_Y, out, FRAME };
    put_frame(&box, BOX_W, BOX_H, NULL);
    const Sheet rule = { rom, box.tiles, BOX_X, RULE_Y, out, FRAME }, s = { rom, box.tiles, 0, 0, out, FRAME };
    put_line(&rule, 0, BOX_W);
    snprintf(text, sizeof text, "GETTING V%s", n->fresh);
    put_text(&s, n->page == NEWS_LOADS ? text : HEADS[n->page], LEFT, HEAD_Y, RED);
    switch (n->page) {
    case NEWS_CHECKS:
        snprintf(text, sizeof text, "CHECKING FOR UPDATES%.*s", (int)(n->clock / 16 % DOTS), "...");
        put_text(&s, text, LEFT, WORDS_Y + 6, WHITE);
        break;
    case NEWS_ASKS:
        snprintf(text, sizeof text, "V%s IS OUT.", n->fresh);
        put_text(&s, text, LEFT, WORDS_Y, WHITE);
        snprintf(text, sizeof text, "YOU HAVE V%s.", n->now);
        put_text(&s, text, LEFT, WORDS_Y + APART, GRAY);
        put_text(&s, "UPDATE NOW?", LEFT, ASK_Y, WHITE);
        put_answer(&s, g, "YES", FIRST, !n->no);
        put_answer(&s, g, "NOT NOW", SECOND, n->no);
        return;
    case NEWS_LOADS:
        snprintf(text, sizeof text, "%d PERCENT", n->percent);
        put_text(&s, n->percent < 100 ? text : "CHECKING THE FILE", LEFT, WORDS_Y + 2, WHITE);
        put_fill(out, LEFT, BAR_Y, BAR_W, BAR_H, DEEP);
        put_fill(out, LEFT, BAR_Y, BAR_W * n->percent / 100, BAR_H, BLUE);
        break;
    case NEWS_CONFIRMS: put_lines(&s, "ANDROID ASKS TOO. SAY YES, THEN OPEN THE GAME AGAIN.", WORDS_Y, WHITE); break;
    case NEWS_NEWEST:
        snprintf(text, sizeof text, "NEWEST VERSION, V%s.", n->now);
        put_lines(&s, text, put_lines(&s, "YOU HAVE THE", WORDS_Y, WHITE), WHITE);
        break;
    case NEWS_OFFLINE: put_lines(&s, "ARE YOU ONLINE?", put_lines(&s, "COULD NOT CHECK.", WORDS_Y, WHITE), WHITE); break;
    case NEWS_ELSEWHERE:
        snprintf(text, sizeof text, "V%s IS OUT. THIS COPY CAN'T UPDATE ITSELF.", n->fresh);
        put_lines(&s, text, WORDS_Y, WHITE);
        break;
    default:
        snprintf(text, sizeof text, "YOU STILL HAVE V%s.", n->now);
        put_lines(&s, text, put_lines(&s, n->problem ? n->problem : "NOTHING HAS CHANGED.", WORDS_Y, WHITE), WHITE);
        break;
    }
    put_answer(&s, g, n->page == NEWS_CHECKS || n->page == NEWS_LOADS ? "STOP" : "OK", FIRST, true);
}

/* The upper one of the four buttons, by what is written on the whip's, which is the left one. */
static uint8_t upper_button(const Game *g) { return g->whip_button == BUTTON_SQUARE ? BUTTON_TRIANGLE : g->whip_button == 'Y' ? 'X' : 'Y'; }

void news_draw_version(const Game *g, const Rom *rom, bool painted, Picture *out) {
    enum { Y = 221, RIGHT = 240, SIGN = 8, GAP = 6 };
    static Picture alone;
    char text[16];
    if (!*g->news.now) return;
    snprintf(text, sizeof text, "V%s", g->news.now);
    Sheet s = { rom, { rom->chr, rom->chr }, 0, 0, painted ? &alone : out, FRAME };
    if (painted) picture_clear(&alone, TITLE_NOTHING);
    put_text(&s, text, RIGHT - SIGN - GAP - (int)strlen(text) * SIGN, Y, WHITE);
    if (painted) title_draw_words(&alone, Y, out);
    s.out = out;
    put_button(&s, upper_button(g), RIGHT - SIGN, Y);
}
