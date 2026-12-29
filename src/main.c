/* The game in a window. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "game/looks.h"
#include "game/render.h"
#include "platform/askrom.h"
#include "platform/input.h"
#include "platform/romfile.h"
#include "platform/settings.h"
#include "platform/speaker.h"
#include "platform/tube.h"

#define TITLE "Vampire Hunter's Sojourn"
/* On a television the console's dots are 8/7 as wide as they are tall. */
#define SHAPE ((float)VIEW_W * 8 / 7 / VIEW_H)

static Rom rom;
static Game game;
static Picture picture;
static Tube tube;
static Settings settings;
/* The window lost the player or the controller. Any button goes on. */
static bool held_up;

typedef struct {
    const char *rom_path, *shot, *settings;
    bool full, hidden, original, mute, no_crt;
    int signal; /* -1: the kept one */
    int look;  /* of the enemies */
    int steps; /* 0: until he quits */
} Options;

static int signal_named(const char *name) {
    for (int i = 0; i < SIGNAL_COUNT; i++)
        if (SDL_strcasecmp(name, signal_name[i]) == 0) return i;
    return -1;
}

static bool read_options(int argc, char **argv, Options *o) {
    for (int i = 1; i < argc; i++) {
        const char *what = argv[i], *value = i + 1 < argc ? argv[i + 1] : NULL;
        if (SDL_strcmp(what, "--mute") == 0) o->mute = true;
        else if (SDL_strcmp(what, "--fullscreen") == 0) o->full = true;
        else if (SDL_strcmp(what, "--hidden") == 0) o->hidden = true;
        else if (SDL_strcmp(what, "--original") == 0) o->original = true;
        else if (SDL_strcmp(what, "--no-crt") == 0) o->no_crt = true;
        else if (SDL_strcmp(what, "--signal") == 0 && value) {
            if ((o->signal = signal_named(value)) < 0) return false;
            i++;
        } else if (SDL_strcmp(what, "--options") == 0 && value) o->settings = value, i++;
        else if (SDL_strcmp(what, "--look") == 0 && value) o->look = SDL_atoi(value) % LOOK_COUNT, i++;
        else if (SDL_strcmp(what, "--steps") == 0 && value) o->steps = SDL_atoi(value), i++;
        else if (SDL_strcmp(what, "--shot") == 0 && value) o->shot = value, i++;
        else if (what[0] != '-' && !o->rom_path) o->rom_path = what;
        else return false;
    }
    return true;
}

static int complain(SDL_Window *window, bool quiet, const char *what) {
    SDL_Log("%s", what);
    if (!quiet) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, what, window);
    SDL_Quit();
    return 1;
}

/* With a file name, saves what the window shows. */
static void draw(SDL_Renderer *renderer, SignalQuality quality, unsigned tick, const char *shot) {
    render_game(&game, &rom, &picture);
    tube_draw(&tube, &picture, change_on(&game, CHANGE_CRT), quality, tick, held_up ? 0.43f : 1);
    if (shot) {
        SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
        if (!surface || !SDL_SaveBMP(surface, shot)) SDL_Log("No picture saved: %s", SDL_GetError());
        SDL_DestroySurface(surface);
    }
    SDL_RenderPresent(renderer);
}

/* The window's title tells the enemies' look until there is a menu. */
static const char *look_title(int look) {
    static char title[64];
    SDL_snprintf(title, sizeof title, TITLE " - enemies: %s", look_name[look]);
    return title;
}

static const char *signal_title(SignalQuality quality) {
    static char title[64];
    SDL_snprintf(title, sizeof title, TITLE " - signal: %s", signal_name[quality]);
    return title;
}

static void set_changes(bool on) {
    if (!on) game.enemy_look = LOOK_ORIGINAL;
    for (int i = 0; i < GROUP_COUNT; i++) change_set_group(&game, (ChangeGroup)i, on);
}

int main(int argc, char **argv) {
    Options options = { .signal = -1 };
    const char *error = NULL;
    if (!read_options(argc, argv, &options))
        return complain(NULL, true, "usage: VampireHuntersSojourn [ROM] [--original] [--fullscreen] [--look N] [--no-crt] [--signal RF|RCA|SVHS|RGB] [--options FILE] [--mute] [--hidden] [--steps N] [--shot FILE.bmp]");
    SDL_SetAppMetadata(TITLE, NULL, NULL);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return complain(NULL, options.hidden, SDL_GetError());

    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | (options.hidden ? SDL_WINDOW_HIDDEN : 0) | (options.full ? SDL_WINDOW_FULLSCREEN : 0);
    if (!SDL_CreateWindowAndRenderer(TITLE, (int)(VIEW_H * 3 * SHAPE + 0.5f), VIEW_H * 3, flags, &window, &renderer)) return complain(NULL, options.hidden, SDL_GetError());
    if (!tube_open(&tube, renderer)) return complain(window, options.hidden, SDL_GetError());
    /* Tests leave the player's own options alone. */
    if (options.settings || options.hidden) settings_at(options.settings);
    settings = settings_load();

    if (!romfile_find(&rom, options.rom_path, &error)) {
        if (options.hidden) return complain(window, true, error ? error : "no ROM file");
        if (!askrom_run(window, renderer, &rom, error)) {
            SDL_Quit();
            return 0;
        }
    }
    bool modern = !options.original;
    set_changes(modern);
    game.enemy_look = (uint8_t)options.look;
    change_set(&game, CHANGE_CRT, settings.crt && !options.no_crt);
    SignalQuality quality = options.signal < 0 ? settings.signal : (SignalQuality)options.signal;
    game_title(&game);
    speaker_start(rom.pal, options.mute || options.hidden);

    /* The original steps once per picture of its console. */
    const Uint64 step = (Uint64)(SDL_NS_PER_SECOND / (rom.pal ? 50.0070 : 60.0988));
    Uint64 next = SDL_GetTicksNS();
    bool quit = false;
    uint8_t held = 0;
    for (int steps = 1; !quit; steps++) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            input_event(&event);
            if (event.type == SDL_EVENT_QUIT) quit = true;
            if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST && !options.hidden && game.mode == MODE_PLAY) held_up = true;
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) continue;
            const SDL_Scancode key = event.key.scancode;
            if (key == SDL_SCANCODE_ESCAPE) quit = true;
            if (key == SDL_SCANCODE_F1) {
                set_changes(modern = !modern);
                SDL_SetWindowTitle(window, TITLE);
            }
            if (key == SDL_SCANCODE_F2) {
                game.enemy_look = (uint8_t)((game.enemy_look + 1) % LOOK_COUNT);
                SDL_SetWindowTitle(window, look_title(game.enemy_look));
            }
            if (key == SDL_SCANCODE_F10) {
                settings.crt = !change_on(&game, CHANGE_CRT);
                change_set(&game, CHANGE_CRT, settings.crt);
                settings_store(&settings);
            }
            if (key == SDL_SCANCODE_F9 && change_on(&game, CHANGE_CRT)) {
                settings.signal = quality = (SignalQuality)((quality + 1) % SIGNAL_COUNT);
                settings_store(&settings);
                SDL_SetWindowTitle(window, signal_title(quality));
            }
            if (key == SDL_SCANCODE_F5) game_title(&game);
            if (key == SDL_SCANCODE_F11 || (key == SDL_SCANCODE_RETURN && event.key.mod & SDL_KMOD_ALT))
                SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        }
        if (input_lost() && game.mode == MODE_PLAY) held_up = true;
        const uint8_t buttons = input_take();
        game.whip_button = input_whip_button();
        if (held_up) {
            held_up = !(buttons & (uint8_t)~held);
            game.held = buttons; /* the button that goes on does nothing else */
            speaker_step(&rom, NULL, 0);
        } else {
            game.random = (uint8_t)SDL_rand(256);
            game_step(&game, &rom, buttons);
            speaker_step(&rom, game.sounds, game.sound_count);
        }
        held = buttons;
        if (options.steps && steps >= options.steps) quit = true;
        draw(renderer, quality, (unsigned)steps, quit ? options.shot : NULL);
        next += step;
        const Uint64 now = SDL_GetTicksNS();
        if (next > now) SDL_DelayPrecise(next - now);
        else if (now - next > SDL_NS_PER_SECOND / 10) next = now; /* it was held up; don't hurry after */
    }
    speaker_stop();
    tube_close(&tube);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
