#include "tale.h"

void tale_open(Screen *s) {
    enum { FIRST = 0x25A2, ROW = 0x20, APART = 2 * ROW, WIDE = 28, SPACE = 0xC1, PERIOD = 0x1D, HIGH = 0x1E, COLON = 0xEC };
    static const char LINES[][WIDE + 1] = {
        "ENTER THE SHADOWS OF THE", "HOUSE OF THE DAMNED.", "YOU HAVE COME BACK TO", "TRANSYLVANIA FOR ONE REASON:", "TO END COUNT DRACULA'S CURSE", "FOREVER.",
    };
    enum { COUNT = sizeof LINES / sizeof *LINES };
    for (unsigned i = 0; i < COUNT * APART - ROW; i++)
        if (i % ROW < WIDE) screen_put(s, FIRST + i, SPACE);
    for (unsigned line = 0; line < COUNT; line++)
        for (unsigned i = 0; i < WIDE && LINES[line][i]; i++) {
            const char c = LINES[line][i];
            const unsigned at = FIRST + line * APART + i;
            if (c >= 'A' && c <= 'Z') screen_put(s, at, (uint8_t)(c - 'A' + 1));
            else if (c == '.') screen_put(s, at, PERIOD);
            else if (c == ':') screen_put(s, at, COLON);
            else if (c == '\'') screen_put(s, at - ROW, HIGH); /* it hangs in the row above */
        }
}

const char *tale_line(int which, int page, int line) {
    static const char *const LINES[3][TALE_PAGES][TALE_LINES] = {
        { { "THE BATTLE IS", "OVER. BUT SIMON", "CAME TOO LATE.", "" },
          { "THE CURSE HAD", "GROWN TOO", "STRONG, AND IT", "TOOK HIS LIFE." },
          { "REMEMBER HIS", "NAME WELL. IT", "WAS SIMON", "BELMONT." },
          { "FOR IN THE DARK", "BELOW, DRACULA", "IS STIRRING", "AGAIN." } },
        { { "THE BATTLE IS", "OVER. DRACULA", "WILL NOT RISE", "AGAIN." },
          { "BUT SIMON'S", "WOUNDS WERE TOO", "DEEP. HERE HE", "KNELT AND DIED." },
          { "TRANSYLVANIA", "WILL NOT FORGET", "HIM. ITS PEOPLE", "WILL PRAY" },
          { "THAT ONE AS", "BRAVE WILL COME", "WHEN EVIL DOES.", "" } },
        { { "THE BATTLE IS", "OVER. DRACULA'S", "LEGEND IS AT AN", "END." },
          { "SIMON'S WOUND", "HAS HEALED, AND", "THE CURSE IS", "GONE FOREVER." },
          { "WHERE HIS BLOOD", "AND SWEAT FELL", "ON THE SOIL OF", "TRANSYLVANIA," },
          { "FLOWERS OF JOY", "WILL BLOOM WHEN", "SPRING COMES.", "" } },
    };
    return LINES[which][page][line];
}

uint8_t tale_sign(char c) {
    enum { SPACE = 1, FIRST = 0xC6, PERIOD = 0xEB, COMMA = 0xEC, HIGH = 0xEE };
    return c >= 'A' && c <= 'Z' ? (uint8_t)(FIRST + c - 'A') : c == '.' ? PERIOD : c == ',' ? COMMA : c == '\'' ? HIGH : SPACE;
}
