/* The NES video signal: colors travel as a wave on top of the brightness, and
 * the television has to pull the two apart again. Doing it imperfectly gives the
 * soft edges, color fringes and dot patterns of the real cable. */
#pragma once
#include "game/picture.h"

/* The cable, from worst to best: the antenna plug, composite, S-Video, and a wire for each color. */
typedef enum { SIGNAL_RF, SIGNAL_RCA, SIGNAL_SVHS, SIGNAL_RGB, SIGNAL_COUNT } SignalQuality;
extern const char *const signal_name[SIGNAL_COUNT];

/* Dots of the signal for each of the picture's. */
enum { SIGNAL_DOTS = 2 };

/* Fills VIEW_H rows of the picture's width * SIGNAL_DOTS dots, as 0xAARRGGBB, pitch bytes apart. */
void signal_decode(const WidePicture *picture, SignalQuality quality, unsigned tick, uint32_t *out, int pitch);
