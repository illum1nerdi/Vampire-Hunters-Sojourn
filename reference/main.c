/* The original game, translated to C, in a window. For comparing with the new game, not for release. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "diskfile.h"
#include "nes/nes.h"
#include "platform/colors.h"
#include "platform/romfile.h"

/* On a television the console's dots are 8/7 as wide as they are tall. */
#define SHAPE ((float)PICTURE_W * 8 / 7 / PICTURE_H)
/* The console's own level is low; its loudest moments stay within bounds at this. */
#define LOUDNESS 2.0f
enum { MOST_PADS = 8, STICK = 16000, WAITING = APU_RATE / 20, TOO_MUCH = APU_RATE / 6, TURNING_OVER = 60 };

static const struct { SDL_Scancode key; uint8_t button; } KEYS[] = {
    { SDL_SCANCODE_UP, NES_UP }, { SDL_SCANCODE_DOWN, NES_DOWN }, { SDL_SCANCODE_LEFT, NES_LEFT }, { SDL_SCANCODE_RIGHT, NES_RIGHT },
    { SDL_SCANCODE_W, NES_UP }, { SDL_SCANCODE_S, NES_DOWN }, { SDL_SCANCODE_A, NES_LEFT }, { SDL_SCANCODE_D, NES_RIGHT },
    { SDL_SCANCODE_Z, NES_B }, { SDL_SCANCODE_X, NES_A }, { SDL_SCANCODE_SPACE, NES_A },
    { SDL_SCANCODE_RETURN, NES_START }, { SDL_SCANCODE_BACKSPACE, NES_SELECT }, { SDL_SCANCODE_RSHIFT, NES_SELECT },
};
/* By place, so it is the same on every controller: whip on the left button, jump on the lower one. */
static const struct { SDL_GamepadButton button; uint8_t as; } BUTTONS[] = {
    { SDL_GAMEPAD_BUTTON_DPAD_UP, NES_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, NES_DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, NES_LEFT },
    { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, NES_RIGHT }, { SDL_GAMEPAD_BUTTON_WEST, NES_B }, { SDL_GAMEPAD_BUTTON_SOUTH, NES_A },
    { SDL_GAMEPAD_BUTTON_START, NES_START }, { SDL_GAMEPAD_BUTTON_BACK, NES_SELECT },
};

static SDL_Gamepad *pads[MOST_PADS];

static void pad_event(const SDL_Event *event) {
    for (int i = 0; i < MOST_PADS; i++) {
        if (event->type == SDL_EVENT_GAMEPAD_ADDED && !pads[i]) {
            pads[i] = SDL_OpenGamepad(event->gdevice.which);
            return;
        }
        if (event->type == SDL_EVENT_GAMEPAD_REMOVED && pads[i] && SDL_GetGamepadID(pads[i]) == event->gdevice.which) {
            SDL_CloseGamepad(pads[i]);
            pads[i] = NULL;
            return;
        }
    }
}

/* Everything that is held now, and what went down and up again since the last picture. */
static uint8_t buttons_held(uint8_t tapped) {
    uint8_t held = tapped;
    const bool *keys = SDL_GetKeyboardState(NULL);
    if (!(SDL_GetModState() & SDL_KMOD_ALT))
        for (size_t i = 0; i < SDL_arraysize(KEYS); i++)
            if (keys[KEYS[i].key]) held |= KEYS[i].button;
    for (int p = 0; p < MOST_PADS; p++) {
        if (!pads[p]) continue;
        for (size_t i = 0; i < SDL_arraysize(BUTTONS); i++)
            if (SDL_GetGamepadButton(pads[p], BUTTONS[i].button)) held |= BUTTONS[i].as;
        const int x = SDL_GetGamepadAxis(pads[p], SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(pads[p], SDL_GAMEPAD_AXIS_LEFTY);
        held |= (uint8_t)((x > STICK ? NES_RIGHT : x < -STICK ? NES_LEFT : 0) | (y > STICK ? NES_DOWN : y < -STICK ? NES_UP : 0));
    }
    /* The console's pad can't press both ways at once, and the game is not made for it. */
    if ((held & (NES_LEFT | NES_RIGHT)) == (NES_LEFT | NES_RIGHT)) held &= (uint8_t)~(NES_LEFT | NES_RIGHT);
    if ((held & (NES_UP | NES_DOWN)) == (NES_UP | NES_DOWN)) held &= (uint8_t)~(NES_UP | NES_DOWN);
    return held;
}

static uint8_t tapped_by(const SDL_Event *event) {
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat && !(event->key.mod & SDL_KMOD_ALT))
        for (size_t i = 0; i < SDL_arraysize(KEYS); i++)
            if (KEYS[i].key == event->key.scancode) return KEYS[i].button;
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        for (size_t i = 0; i < SDL_arraysize(BUTTONS); i++)
            if (BUTTONS[i].button == event->gbutton.button) return BUTTONS[i].as;
    return 0;
}

/* With a file name, saves what the window shows. */
static void draw(SDL_Renderer *renderer, SDL_Texture *texture, const Ppu *ppu, const char *shot) {
    void *data;
    int pitch, w = 0, h = 0;
    if (SDL_LockTexture(texture, NULL, &data, &pitch)) {
        for (int y = 0; y < PICTURE_H; y++) {
            uint32_t *row = (uint32_t *)((uint8_t *)data + y * pitch);
            for (int x = 0; x < PICTURE_W; x++) row[x] = 0xFF000000u | nes_color[ppu->picture[y][x]];
        }
        SDL_UnlockTexture(texture);
    }
    SDL_GetRenderOutputSize(renderer, &w, &h);
    const float tall = SDL_min((float)h, (float)w / SHAPE), wide = tall * SHAPE;
    const SDL_FRect area = { ((float)w - wide) / 2, ((float)h - tall) / 2, wide, tall };
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, &area);
    if (shot) {
        SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
        if (!surface || !SDL_SaveBMP(surface, shot)) SDL_Log("No picture saved: %s", SDL_GetError());
        SDL_DestroySurface(surface);
    }
    SDL_RenderPresent(renderer);
}

static SDL_AudioStream *open_sound(void) {
    const SDL_AudioSpec spec = { SDL_AUDIO_F32, 1, APU_RATE };
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return NULL;
    SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!stream) return NULL;
    static const float silence[WAITING];
    SDL_PutAudioStreamData(stream, silence, sizeof silence);
    SDL_SetAudioStreamGain(stream, LOUDNESS);
    SDL_ResumeAudioStreamDevice(stream);
    return stream;
}

static void play_sound(SDL_AudioStream *stream, Apu *apu) {
    static float samples[APU_ROOM];
    const size_t made = apu_take(apu, samples);
    if (!stream) return;
    /* The sound card's clock and the game's differ a little, so the speed gives way a little. */
    const int waiting = SDL_GetAudioStreamQueued(stream) / (int)sizeof(float);
    if (waiting > TOO_MUCH) return;
    const float off = (float)(waiting - WAITING) / WAITING;
    SDL_SetAudioStreamFrequencyRatio(stream, 1 + 0.005f * SDL_clamp(off, -1.0f, 1.0f));
    SDL_PutAudioStreamData(stream, samples, (int)(made * sizeof *samples));
}

static int complain(SDL_Window *window, const char *what) {
    SDL_Log("%s", what);
    if (window && !(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Simon's Quest reference", what, window);
    SDL_Quit();
    return 1;
}

int main(int argc, char **argv) {
    static Rom rom;
    static Nes nes;
    static Disk disk;
    const char *bios = NULL, *path = NULL, *error = NULL;
    bool mute = false, full = false, hidden = false;
    const char *shot = NULL;
    int frames = 0;
    SDL_SetMainReady();
    for (int i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--mute") == 0) mute = true;
        else if (SDL_strcmp(argv[i], "--fullscreen") == 0) full = true;
        else if (SDL_strcmp(argv[i], "--hidden") == 0) hidden = true;
        else if (SDL_strcmp(argv[i], "--frames") == 0 && i + 1 < argc) frames = SDL_atoi(argv[++i]);
        else if (SDL_strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot = argv[++i];
        else if (SDL_strcmp(argv[i], "--bios") == 0 && i + 1 < argc) bios = argv[++i];
        else if (argv[i][0] != '-') path = argv[i];
        else return complain(NULL, "usage: SimonsQuestReference [ROM | DISK --bios FILE] [--mute] [--fullscreen] [--hidden] [--frames N] [--shot FILE.bmp]");
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return complain(NULL, SDL_GetError());
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | (hidden ? SDL_WINDOW_HIDDEN : 0) | (full ? SDL_WINDOW_FULLSCREEN : 0);
    if (!SDL_CreateWindowAndRenderer("Simon's Quest reference", (int)(PICTURE_H * 3 * SHAPE + 0.5f), PICTURE_H * 3, flags, &window, &renderer)) return complain(NULL, SDL_GetError());
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, PICTURE_W, PICTURE_H);
    if (!texture) return complain(window, SDL_GetError());
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_PIXELART);
    if (bios && !diskfile_load(&disk, path ? path : "", bios, &error)) return complain(window, error);
    if (!bios && !romfile_find(&rom, path, &error)) return complain(window, error ? error : "Put your .nes file, or a .zip with it, in the folder game-data, or give its path.");

    SDL_AudioStream *sound = mute || hidden ? NULL : open_sound();
    if (bios) nes_start_disk(&nes, &disk);
    else nes_start(&nes, &rom);
    if (!nes.code && !bios) SDL_Log("This program was built without the %s ROM, so the interpreter runs it.", rom.release);
    const Uint64 step = (Uint64)(SDL_NS_PER_SECOND / nes_rate(&nes));
    Uint64 next = SDL_GetTicksNS();
    bool paused = false;
    int side = 0, turning = 0;
    for (int frame = 0; !frames || frame < frames; frame++) {
        uint8_t tapped = 0;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            pad_event(&event);
            tapped |= tapped_by(&event);
            if (event.type == SDL_EVENT_QUIT) frames = frame + 1, paused = false;
            if (event.type == SDL_EVENT_DROP_FILE && romfile_find(&rom, event.drop.data, &error)) nes_start(&nes, &rom);
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) continue;
            const SDL_Scancode key = event.key.scancode;
            if (key == SDL_SCANCODE_ESCAPE) frames = frame + 1, paused = false;
            if (key == SDL_SCANCODE_P) paused = !paused;
            if (key == SDL_SCANCODE_F5 && nes.disk) nes_start_disk(&nes, &disk);
            else if (key == SDL_SCANCODE_F5) nes_start(&nes, &rom);
            if (key == SDL_SCANCODE_F6 && nes.disk && !turning && disk.sides > 1) disk.side = -1, turning = TURNING_OVER;
            if (key == SDL_SCANCODE_F11 || (key == SDL_SCANCODE_RETURN && event.key.mod & SDL_KMOD_ALT))
                SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        }
        if (!paused) {
            if (turning && !--turning) disk.side = side = 1 - side; /* the game wants to see the drive empty first */
            nes_frame(&nes, buttons_held(tapped));
            play_sound(sound, &nes.apu);
        }
        draw(renderer, texture, &nes.ppu, frames && frame == frames - 1 ? shot : NULL);
        next += step;
        const Uint64 now = SDL_GetTicksNS();
        if (next > now) SDL_DelayPrecise(next - now);
        else if (now - next > SDL_NS_PER_SECOND / 10) next = now; /* it was held up; don't hurry after */
    }
    SDL_DestroyAudioStream(sound);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
