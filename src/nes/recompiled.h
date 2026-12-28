/* The translated code of each release that was there when the game was built. */
#pragma once
#include "nes.h"

typedef struct {
    const char *release; /* NULL after the last */
    BankCode bank[8];
} Recompiled;

extern const Recompiled recompiled_games[];
