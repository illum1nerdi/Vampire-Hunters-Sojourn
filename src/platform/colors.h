/* What the 64 NES color numbers look like, as RRGGBB, without the CRT. */
#pragma once

#include "game/picture.h"

extern const uint32_t nes_color[64];
/* The same for any dot of a picture. */
uint32_t dot_color(Dot dot);
