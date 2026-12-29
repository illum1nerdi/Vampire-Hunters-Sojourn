/* What people, signs and books say in the new game, by the switch "words". The original's English is a poor
 * translation: some clues are wrong and some are lost. These lines are our own, after what the Japanese game says. */
#pragma once
#include <stdint.h>

/* By the number of the original's text; NULL if that one stays, like the two for nightfall and daybreak.
 * Signs of the box only, for one page of 3 lines of 24. A | begins a new line. */
const char *words_new(uint8_t text);
