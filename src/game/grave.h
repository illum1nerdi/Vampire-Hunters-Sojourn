/* How the new game's endings look, by the switch "story": dots of the original's scene and figures with other colors.
 * After the slowest ending it is a moonlit night, and after the next Simon turns to ash. */
#pragma once
#include "picture.h"

/* From the bright day's scene. */
void grave_night(Picture *scene);
/* The evening's earth before the grave is brown, not red: Simon doesn't hide it for long. */
void grave_earth(Picture *scene);

/* Simon alone, on dots of GRAVE_NOTHING, as he is at each stage: 0 himself, then paler, then gray, then less of him each
 * time, until at the last there is nothing. */
enum { GRAVE_NOTHING = 0xFF, ASH_PALE = 1, ASH_GRAY, ASH_FALLS, ASH_LAST = 14 };
void grave_ash(Picture *out, const Picture *simon, int stage);
/* The same with his dots as shown has them, and the drifting ones in two colors. */
void grave_ash_of(Picture *out, const Picture *simon, const Picture *shown, Dot young, Dot old, int stage);
/* The hand and the open earth around it, alone as well. */
void grave_hand(Picture *out, const Picture *hand);
