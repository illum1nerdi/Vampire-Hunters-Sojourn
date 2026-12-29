/* What the new game's opening and its endings say, by the switch "story". The original's endings contradict their
 * pictures: the slowest is gray and without Simon, but tells of peace, and after the fastest a hand rises from the grave.
 * Here it ends the worse the longer he took. The words are our own. */
#pragma once
#include "screen.h"

enum { TALE_PAGES = 4, TALE_LINES = 5, TALE_WIDE = 15 };

/* Over the original's opening, on the second page of the title. */
void tale_open(Screen *screen);

/* A line of an ending's text, or "" after a page's last; which is 0 to 2, the last for the fewest days. */
const char *tale_line(int which, int page, int line);
/* The tile of a letter there. */
uint8_t tale_sign(char letter);
