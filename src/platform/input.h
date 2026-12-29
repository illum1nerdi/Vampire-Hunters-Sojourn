/* The keyboard and every controller, as the buttons the rules know. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

/* Give it every event. */
void input_event(const SDL_Event *event);

/* What is held now, and what went down and up again since the last time. */
uint8_t input_take(void);

/* What is written on the whip's button of what he used last; see Game.whip_button. */
uint8_t input_whip_button(void);

/* Whether the last controller was unplugged since the last time. */
bool input_lost(void);
