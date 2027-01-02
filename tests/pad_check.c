/* Checks with virtual controllers which button does what: in play, in menus and boxes, and where he types a password; that
 * a button held while that changes does nothing; and that a Retroid's letters end up in their places.
 *
 * usage: pad_check ROM     which is only read */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "game/game.h"
#include "game/letters.h"
#include "platform/input.h"
#include "platform/romfile.h"

static int bad;
static Rom rom;
static Game game;

static void check(bool ok, const char *pad, const char *what) {
    printf("%s %s: %s\n", ok ? "ok " : "BAD", pad, what);
    bad += !ok;
}

typedef struct { SDL_JoystickID id; SDL_Joystick *stick; } Pad;

static void events(void) {
    SDL_Event e;
    SDL_UpdateJoysticks();
    while (SDL_PollEvent(&e)) input_event(&e);
}

static Pad plug(const char *name, Uint16 vendor, Uint16 product) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = name;
    desc.vendor_id = vendor;
    desc.product_id = product;
    Pad pad = { .id = SDL_AttachVirtualJoystick(&desc) };
    pad.stick = SDL_OpenJoystick(pad.id);
    events();
    return pad;
}

static void unplug(Pad pad) {
    SDL_CloseJoystick(pad.stick);
    SDL_DetachVirtualJoystick(pad.id);
    events();
    input_lost();
}

static uint8_t hold(Pad pad, int raw, bool down) {
    SDL_SetJoystickVirtualButton(pad.stick, raw, down);
    events();
    return input_take();
}

static uint8_t tap(Pad pad, int raw) {
    const uint8_t was = hold(pad, raw, true);
    hold(pad, raw, false);
    return was;
}

/* raw: the numbers the system gives the lower, right, left and upper button. */
static void check_pad(const char *name, Pad pad, const int raw[4], uint8_t whip) {
    const int low = raw[0], right = raw[1], left = raw[2], up = raw[3];
    input_use(INPUT_PLAY);
    input_throws(), input_checks();
    check(tap(pad, low) == BUTTON_JUMP && tap(pad, left) == BUTTON_WHIP && !tap(pad, right), name, "the lower one jumps, the left one whips, the right one does nothing");
    check(!input_throws() && !tap(pad, up) && input_throws() && input_checks(), name, "the upper one throws");
    input_use(INPUT_CHOOSE);
    check(tap(pad, low) == BUTTON_WHIP && tap(pad, right) == BUTTON_JUMP && !tap(pad, left), name, "in menus the lower one chooses, the right one takes back, the left one does nothing");
    check(!input_checks() && !tap(pad, up) && input_checks(), name, "and the upper one still looks for updates");
    input_use(INPUT_TYPE);
    check(tap(pad, low) == BUTTON_JUMP && tap(pad, right) == BUTTON_WHIP && !tap(pad, left), name, "the lower one types a password's sign, the right one takes it back");
    input_use(INPUT_ASK);
    check(tap(pad, low) == BUTTON_WHIP && !tap(pad, right) && !tap(pad, left), name, "the first start only has a choice");
    check(input_whip_button() == whip, name, "the left one's sign");
    input_use(INPUT_PLAY);
    check(hold(pad, low, true) == BUTTON_JUMP, name, "he jumps");
    input_use(INPUT_CHOOSE);
    check(!input_take() && !input_take() && !hold(pad, low, false), name, "a box opens, and the button he holds doesn't answer");
    check(hold(pad, low, true) == BUTTON_WHIP, name, "pressed again it does");
    input_use(INPUT_PLAY);
    check(!input_take() && !hold(pad, low, false) && tap(pad, low) == BUTTON_JUMP, name, "the box shuts, and he jumps only when it is pressed again");
    check(tap(pad, SDL_GAMEPAD_BUTTON_START) == BUTTON_START && tap(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) == BUTTON_LEFT, name, "Start and the D-pad");
}

/* One step as in src/main.c. */
static void step(Pad pad, int raw) {
    input_use_for(&game);
    if (raw >= 0) SDL_SetJoystickVirtualButton(pad.stick, raw, true);
    events();
    game_step(&game, &rom, input_take());
    game.checks = input_checks();
}

static void press(Pad pad, int raw) {
    step(pad, raw);
    SDL_SetJoystickVirtualButton(pad.stick, raw, false);
    step(pad, -1);
}

static void check_game(Pad pad) {
    enum { LOW = SDL_GAMEPAD_BUTTON_SOUTH, RIGHT = SDL_GAMEPAD_BUTTON_EAST, LEFT = SDL_GAMEPAD_BUTTON_WEST, START = SDL_GAMEPAD_BUTTON_START };
    static const char name[] = "in the game";
    game.changes = ~0ull;
    game_title(&game);
    for (int i = 0; i < 30; i++) step(pad, -1);
    press(pad, START);
    for (int i = 0; i < 30; i++) step(pad, -1);
    check(front_chooses(&game), name, "the main menu is there");
    press(pad, LEFT);
    check(front_chooses(&game) && game.front.part == FRONT_MENU, name, "the left one doesn't choose there");
    press(pad, LOW);
    check(game.front.part != FRONT_MENU, name, "the lower one does");
    for (int i = 0; i < 2000 && (game.front.part || game.mode != MODE_PLAY || game.dark); i++) step(pad, -1);
    for (int i = 0; i < 60; i++) step(pad, -1);
    check(!game.front.part && game.mode == MODE_PLAY, name, "and a new game starts");
    press(pad, START);
    check(game.mode == MODE_MENU, name, "Start opens the menus");
    const int floor = game.simon.y;
    step(pad, RIGHT);
    check(game.mode == MODE_PLAY, name, "the right one leaves them");
    bool stays = true;
    for (int i = 0; i < 20; i++) step(pad, -1), stays &= game.simon.y == floor;
    SDL_SetJoystickVirtualButton(pad.stick, RIGHT, false);
    check(stays, name, "and he stays on the ground");
    step(pad, LOW);
    for (int i = 0; i < 8; i++) step(pad, -1);
    check(game.simon.y < floor, name, "the lower one jumps");
}

int main(int argc, char **argv) {
    static const int PLACES[4] = { SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH };
    /* Android's numbers for B, A, Y and X, which are written on a Retroid's buttons in this order. */
    static const int LETTERS[4] = { SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_WEST };
    static const struct { const char *name; Uint16 vendor, product; uint8_t whip; } PADS[] = {
        { "Xbox One Controller", 0x045E, 0x02EA, 'X' }, { "PS5 Controller", 0x054C, 0x0CE6, BUTTON_SQUARE }, { "Nintendo Switch Pro Controller", 0x057E, 0x2009, 'Y' },
        { "Xbox Wireless Controller", 0x2022, 0x3002, 'X' }, /* a Retroid in its Xbox style */
    };
    const char *error;
    if (argc != 2) return fprintf(stderr, "usage: pad_check ROM\n"), 2;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return printf("%s\n", SDL_GetError()), 1;
    if (!romfile_find(&rom, argv[1], &error)) return printf("no ROM: %s\n", error ? error : "none"), 1;
    for (int android = 0; android < 2; android++) {
        input_letters(android);
        for (size_t i = 0; i < SDL_arraysize(PADS); i++) {
            const Pad pad = plug(PADS[i].name, PADS[i].vendor, PADS[i].product);
            check_pad(PADS[i].name, pad, PLACES, PADS[i].whip);
            unplug(pad);
        }
    }
    for (int again = 0; again < 2; again++) {
        const Pad retro = plug("Retroid Pocket Controller", 0x2022, 0x3001);
        check_pad("Retroid Pocket Controller", retro, LETTERS, 'Y');
        unplug(retro);
    }
    check(lower_button('Y') == 'B' && right_button('Y') == 'A' && lower_button('X') == 'A' && right_button('X') == 'B' && lower_button(BUTTON_SQUARE) == BUTTON_CROSS
        && right_button(BUTTON_SQUARE) == BUTTON_CIRCLE && !lower_button(0) && right_button(0) == BUTTON_KEY_X, "signs", "each maker's");
    input_letters(false);
    const Pad pad = plug("Xbox One Controller", 0x045E, 0x02EA);
    check_game(pad);
    unplug(pad);
    printf(bad ? "%d BAD\n" : "all good\n", bad);
    SDL_Quit();
    return bad != 0;
}
