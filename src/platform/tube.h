/* Puts the game's picture on the window, as a CRT television or as plain pixels. */
#pragma once
#include <SDL3/SDL.h>

#include "signal.h"

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *plain, *signal, *glow, *glass;
    int glass_w, glass_h;
    int w; /* the picture's */
} Tube;

bool tube_open(Tube *tube, SDL_Renderer *renderer);
void tube_close(Tube *tube);

/* Draws the picture, in the window's middle, with black around it where the window has another shape; showing it is left to the caller. The tick picks
 * the color wave's phase, which shifts from one picture to the next. Brightness runs from 0 to 1. */
void tube_draw(Tube *tube, const WidePicture *picture, bool crt, SignalQuality quality, unsigned tick, float brightness);
