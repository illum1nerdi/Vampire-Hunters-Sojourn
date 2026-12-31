/* What moves in the painted scenes: water, grass and ivy in the wind, clouds, fog, candles, waterfalls, drips, bubbles, falling
 * leaves and dust. All of it follows from the room and the time alone, so any part of the picture can be drawn by itself. */
#pragma once
#include "scenery.h"

/* Draws the part of the scene that starts at left, top. Steps are the 60ths of a second that the scene has moved. */
void weather_draw(const Scenery *s, uint32_t steps, bool moves, int left, int top, Picture *out);

/* Draws the fog over all that is in the scene by then, the people too, with so many of 8 parts of its light. */
void weather_draw_fog(const Scenery *s, uint32_t steps, int eighths, int left, int top, Picture *out);
