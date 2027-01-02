/* The keyboard and every controller, as the buttons the rules know. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

struct Game;

/* What is on the screen, and with it what the lower, the right and the left one of a controller's four buttons do: in play the
 * lower one jumps and the left one whips; elsewhere the lower one chooses and the right one takes back. One that
 * is held while that changes does nothing until he lets go. Keys stay as they are. */
typedef enum {
    INPUT_PLAY,
    INPUT_CHOOSE, /* menus and boxes: BUTTON_WHIP chooses, BUTTON_JUMP takes back */
    INPUT_TYPE,   /* a password: BUTTON_JUMP types, BUTTON_WHIP takes back */
    INPUT_ASK,    /* there is nothing to take back */
    INPUT_USES
} InputUse;
void input_use(InputUse use);
void input_use_for(const struct Game *game); /* call it before the step's events */

/* Whether the system says the letter on a button and not its place. Only Android does; for the checks. */
void input_letters(bool by_letter);

/* Give it every event. */
void input_event(const SDL_Event *event);

/* What is held now, and what went down and up again since the last time. */
uint8_t input_take(void);

/* The buttons for the menus' pages and for swapping the sub weapon, Q and E or the two at the shoulders: 1 if the next one went down since the last
 * time, -1 for the one before. */
int8_t input_turn(void);

/* Whether the sub weapon's button, C, L or the upper one of the four, went down since the last time. */
bool input_throws(void);

/* Whether the button that looks for a newer version, Y or the upper one of the four, went down since the last time. */
bool input_checks(void);

/* What a phone's Back does from now on. */
void input_back_as(uint8_t button);

/* What is written on the whip's button of what he used last; see Game.whip_button. */
uint8_t input_whip_button(void);

/* Whether the last controller was unplugged since the last time. */
bool input_lost(void);
