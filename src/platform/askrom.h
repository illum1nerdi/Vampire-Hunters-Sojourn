/* The screen that asks the player for the ROM file, before there is a game to show. */
#pragma once
#include <SDL3/SDL.h>

#include "game/rom.h"
#include "tube.h"

/* Shows until the right file is chosen, by the system's file selector or dropped on the
 * window. The error, or NULL, is what romfile_find said. The picture is w dots wide, with the box in the middle. crt and quality are as for tube_draw.
 * False if the player quits. */
bool askrom_run(SDL_Window *window, Tube *tube, int w, bool crt, SignalQuality quality, Rom *rom, const char *error);
