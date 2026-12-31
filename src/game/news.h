/* The box over the main menu that looks for a newer version, offers it, and tells how getting it goes. It knows nothing
 * of the internet: it asks through Game.wish, and whoever runs the game opens its pages. */
#pragma once
#include "picture.h"
#include "rom.h"

struct Game;

typedef enum {
    NEWS_SHUT,
    NEWS_CHECKS,
    NEWS_ASKS,      /* whether to update */
    NEWS_LOADS,
    NEWS_CONFIRMS,  /* the system asks him as well */
    NEWS_NEWEST,    /* he has it */
    NEWS_OFFLINE,   /* there was no answer */
    NEWS_ELSEWHERE, /* there is one, but this copy can't replace itself */
    NEWS_FAILED,
    NEWS_PAGES
} NewsPage;

typedef struct {
    uint8_t page;
    bool no;             /* the pointer is at the second answer */
    uint8_t percent;     /* of the download; at 100 it is being checked */
    uint32_t clock;      /* the steps on this page */
    char now[12], fresh[12]; /* the versions, without the v. Without one of its own the game doesn't look for others */
    const char *problem; /* what failed */
} News;

void news_open(struct Game *game, NewsPage page);
void news_step(struct Game *game);
void news_draw(const struct Game *game, const Rom *rom, Picture *out);

/* The version and the button that looks for another, in the lower right corner. */
void news_draw_version(const struct Game *game, const Rom *rom, bool painted, Picture *out);
