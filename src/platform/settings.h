/* What the player chose, kept in options.txt in the game's folder. */
#pragma once
#include "game/looks.h"
#include "game/menu.h"
#include "signal.h"

typedef struct {
    bool crt;
    SignalQuality signal;
    bool full;          /* the whole screen */
    bool wide;          /* 16:9 */
    bool art, music, play; /* the modern ones */
    bool up;            /* up and the whip's button throw */
    uint8_t enemies;    /* Look */
    uint8_t text, pad;  /* as the menu has them: TEXT_NORMAL, PAD_AUTO */
} Settings;

#define SETTINGS_USUAL ((Settings){ .crt = true, .signal = SIGNAL_RCA, .wide = true, .art = true, .music = true, .play = true, .enemies = LOOK_SNES, .text = TEXT_NORMAL })

/* Another file in place of the usual one. NULL: nothing is read or kept, as in tests. */
void settings_at(const char *path);

/* The usual ones for whatever the file doesn't say. */
Settings settings_load(void);
void settings_store(const Settings *settings);
