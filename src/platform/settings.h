/* What the player chose, kept in options.txt in the game's folder. */
#pragma once
#include "signal.h"

typedef struct {
    bool crt;
    SignalQuality signal;
} Settings;

#define SETTINGS_USUAL ((Settings){ .crt = true, .signal = SIGNAL_RCA })

/* Another file in place of the usual one. NULL: nothing is read or kept, as in tests. */
void settings_at(const char *path);

/* The usual ones for whatever the file doesn't say. */
Settings settings_load(void);
void settings_store(const Settings *settings);
