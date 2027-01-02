#include "input.h"

#include "game/game.h"

enum { MOST_PADS = 8, STICK = 16000 };

static const struct { SDL_Scancode key; uint8_t button; } KEYS[] = {
    { SDL_SCANCODE_UP, BUTTON_UP }, { SDL_SCANCODE_DOWN, BUTTON_DOWN }, { SDL_SCANCODE_LEFT, BUTTON_LEFT }, { SDL_SCANCODE_RIGHT, BUTTON_RIGHT },
    { SDL_SCANCODE_W, BUTTON_UP }, { SDL_SCANCODE_S, BUTTON_DOWN }, { SDL_SCANCODE_A, BUTTON_LEFT }, { SDL_SCANCODE_D, BUTTON_RIGHT },
    { SDL_SCANCODE_Z, BUTTON_WHIP }, { SDL_SCANCODE_J, BUTTON_WHIP }, { SDL_SCANCODE_X, BUTTON_JUMP }, { SDL_SCANCODE_K, BUTTON_JUMP }, { SDL_SCANCODE_SPACE, BUTTON_JUMP },
    { SDL_SCANCODE_RETURN, BUTTON_START }, { SDL_SCANCODE_BACKSPACE, BUTTON_SELECT },
};
/* By place, so it is the same on every controller. The sub weapon is on the upper one of the four. */
static const struct { SDL_GamepadButton button; uint8_t as; } BUTTONS[] = {
    { SDL_GAMEPAD_BUTTON_DPAD_UP, BUTTON_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, BUTTON_DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, BUTTON_LEFT },
    { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, BUTTON_RIGHT },
    { SDL_GAMEPAD_BUTTON_START, BUTTON_START }, { SDL_GAMEPAD_BUTTON_BACK, BUTTON_SELECT },
};

/* The other three: what they do depends on what is on the screen. In menus and boxes the rules know the whip's button as the one
 * that chooses and the jump's as the one that takes back; where he types a password it is the other way around. */
enum { LOWER, RIGHT_ONE, LEFT_ONE, FACES };
static const SDL_GamepadButton FACE[FACES] = { SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST };
static const uint8_t DOES[INPUT_USES][FACES] = {
    [INPUT_PLAY] = { BUTTON_JUMP, 0, BUTTON_WHIP },
    [INPUT_CHOOSE] = { BUTTON_WHIP, BUTTON_JUMP, 0 },
    [INPUT_TYPE] = { BUTTON_JUMP, BUTTON_WHIP, 0 },
    [INPUT_ASK] = { BUTTON_WHIP, 0, 0 },
};

static SDL_Gamepad *pads[MOST_PADS];
static bool spent[MOST_PADS][FACES]; /* held since it did something else, so it does nothing until he lets go */
static InputUse use;
#ifdef SDL_PLATFORM_ANDROID
static bool letters = true;
#else
static bool letters;
#endif
static uint8_t tapped, whip_button;
static int8_t turn;
static bool lost, throws, checks;
static uint8_t back = BUTTON_START; /* a phone's Back opens and closes the menus */

/* The left one of the four, whose letter differs from maker to maker. */
static uint8_t written_on(SDL_JoystickID pad) {
    switch (SDL_GetGamepadButtonLabel(SDL_GetGamepadFromID(pad), SDL_GAMEPAD_BUTTON_WEST)) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return 'A';
    case SDL_GAMEPAD_BUTTON_LABEL_B: return 'B';
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return 'Y';
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return BUTTON_SQUARE;
    default: return 'X';
    }
}

/* Android says which letter was pressed, and SDL takes that for its place on an Xbox controller. A Retroid in its
 * Retro style, the usual one, has Nintendo's letters: A is on the right and X at the top. In its Xbox style it has
 * another name, and the places are right. Those that SDL knows to be Nintendo's it gets right by itself. */
static void put_right_letters(SDL_JoystickID id) {
    const char *name = SDL_GetJoystickNameForID(id);
    if (!letters || !name || SDL_strcmp(name, "Retroid Pocket Controller") != 0) return;
    char *was = SDL_GetGamepadMappingForID(id);
    if (was && !SDL_strstr(was, ",face:")) {
        const size_t size = SDL_strlen(was) + sizeof ",face:bayx,";
        char *now = SDL_malloc(size);
        if (now) {
            static const char FROM[] = "abxy", TO[] = "bayx";
            SDL_strlcpy(now, was, size);
            for (char *c = now; *c; c++) {
                const char *which = c[0] == ',' && c[1] && c[2] == ':' ? SDL_strchr(FROM, c[1]) : NULL;
                if (which) c[1] = TO[which - FROM];
            }
            SDL_strlcat(now, now[SDL_strlen(now) - 1] == ',' ? "face:bayx," : ",face:bayx,", size);
            if (!SDL_SetGamepadMapping(id, now)) SDL_Log("The letters stay: %s", SDL_GetError());
        }
        SDL_free(now);
    }
    SDL_free(was);
}

void input_event(const SDL_Event *event) {
    switch (event->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        put_right_letters(event->gdevice.which);
        for (int i = 0; i < MOST_PADS; i++) {
            if (pads[i]) continue;
            pads[i] = SDL_OpenGamepad(event->gdevice.which);
            SDL_zeroa(spent[i]);
            break;
        }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (int i = 0; i < MOST_PADS; i++) {
            if (!pads[i] || SDL_GetGamepadID(pads[i]) != event->gdevice.which) continue;
            SDL_CloseGamepad(pads[i]);
            pads[i] = NULL;
            lost = true;
        }
        for (int i = 0; i < MOST_PADS; i++)
            if (pads[i]) lost = false;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (event->key.repeat || event->key.mod & SDL_KMOD_ALT) break;
        whip_button = 0;
        for (size_t i = 0; i < SDL_arraysize(KEYS); i++)
            if (KEYS[i].key == event->key.scancode) tapped |= KEYS[i].button;
        if (event->key.scancode == SDL_SCANCODE_C || event->key.scancode == SDL_SCANCODE_L) throws = true;
        if (event->key.scancode == SDL_SCANCODE_Y) checks = true;
        if (event->key.scancode == SDL_SCANCODE_AC_BACK) tapped |= back;
        if (event->key.scancode == SDL_SCANCODE_Q) turn = -1;
        if (event->key.scancode == SDL_SCANCODE_E) turn = 1;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        whip_button = written_on(event->gbutton.which);
        for (size_t i = 0; i < SDL_arraysize(BUTTONS); i++)
            if (BUTTONS[i].button == event->gbutton.button) tapped |= BUTTONS[i].as;
        for (int face = 0; face < FACES; face++) {
            if (FACE[face] != event->gbutton.button) continue;
            tapped |= DOES[use][face];
            for (int i = 0; i < MOST_PADS; i++)
                if (pads[i] && SDL_GetGamepadID(pads[i]) == event->gbutton.which) spent[i][face] = false;
        }
        if (event->gbutton.button == SDL_GAMEPAD_BUTTON_NORTH) throws = checks = true;
        if (event->gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) turn = -1;
        if (event->gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) turn = 1;
        break;
    default: break;
    }
}

void input_use(InputUse now) {
    if (now == use) return;
    for (int p = 0; p < MOST_PADS; p++)
        for (int face = 0; pads[p] && face < FACES; face++)
            if (DOES[use][face] != DOES[now][face] && SDL_GetGamepadButton(pads[p], FACE[face])) spent[p][face] = true;
    use = now;
}

void input_use_for(const Game *g) {
    const int part = g->front.part;
    input_use(part == FRONT_ENTER ? INPUT_TYPE : part || g->mode == MODE_MENU || g->mode == MODE_TALK ? INPUT_CHOOSE : INPUT_PLAY);
}

void input_letters(bool by_letter) { letters = by_letter; }

uint8_t input_take(void) {
    uint8_t held = tapped;
    const bool *keys = SDL_GetKeyboardState(NULL);
    tapped = 0;
    if (!(SDL_GetModState() & SDL_KMOD_ALT))
        for (size_t i = 0; i < SDL_arraysize(KEYS); i++)
            if (keys[KEYS[i].key]) held |= KEYS[i].button;
    for (int p = 0; p < MOST_PADS; p++) {
        if (!pads[p]) continue;
        for (size_t i = 0; i < SDL_arraysize(BUTTONS); i++)
            if (SDL_GetGamepadButton(pads[p], BUTTONS[i].button)) held |= BUTTONS[i].as;
        for (int face = 0; face < FACES; face++) {
            if (!SDL_GetGamepadButton(pads[p], FACE[face])) spent[p][face] = false;
            else if (!spent[p][face]) held |= DOES[use][face];
        }
        const int x = SDL_GetGamepadAxis(pads[p], SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(pads[p], SDL_GAMEPAD_AXIS_LEFTY);
        held |= (uint8_t)((x > STICK ? BUTTON_RIGHT : x < -STICK ? BUTTON_LEFT : 0) | (y > STICK ? BUTTON_DOWN : y < -STICK ? BUTTON_UP : 0));
    }
    /* The console's pad can't press both ways at once, and the rules are not made for it. */
    if ((held & (BUTTON_LEFT | BUTTON_RIGHT)) == (BUTTON_LEFT | BUTTON_RIGHT)) held &= (uint8_t)~(BUTTON_LEFT | BUTTON_RIGHT);
    if ((held & (BUTTON_UP | BUTTON_DOWN)) == (BUTTON_UP | BUTTON_DOWN)) held &= (uint8_t)~(BUTTON_UP | BUTTON_DOWN);
    return held;
}

int8_t input_turn(void) {
    const int8_t was = turn;
    turn = 0;
    return was;
}

bool input_throws(void) {
    const bool was = throws;
    throws = false;
    return was;
}

bool input_checks(void) {
    const bool was = checks;
    checks = false;
    return was;
}

void input_back_as(uint8_t button) { back = button; }

uint8_t input_whip_button(void) { return whip_button; }

bool input_lost(void) {
    const bool was = lost;
    lost = false;
    return was;
}
