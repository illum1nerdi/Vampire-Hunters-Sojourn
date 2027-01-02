/* The game in a window. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "game/looks.h"
#include "game/render.h"
#include "platform/askrom.h"
#include "platform/input.h"
#include "platform/romfile.h"
#include "platform/saves.h"
#include "platform/settings.h"
#include "platform/speaker.h"
#include "platform/tube.h"
#include "platform/update.h"

#define TITLE "Vampire Hunter's Sojourn"
#ifdef SDL_PLATFORM_ANDROID
enum { PHONE = true }; /* the game always has the whole screen */
#else
enum { PHONE = false };
#endif
/* On a television the console's dots are 8/7 as wide as they are tall. */
static float shape(bool wide) { return wide ? 16.0f / 9 : (float)VIEW_W * 8 / 7 / VIEW_H; }

static Rom rom;
static Game game;
static WidePicture picture;
static Tube tube;
static Settings settings;
/* Between two signs of a text, as the original has it. */
enum { ORIGINAL_WAIT = 5 };
/* The window lost the player or the controller. Any button goes on. */
static bool held_up;
/* The box about a new version goes on by itself, also while he does something else or Android asks him. */
static bool can_wait(void) { return game.mode == MODE_PLAY && !game.news.page; }
static bool window_wide; /* the shape it was given */

typedef struct {
    const char *rom_path, *shot, *settings, *saves;
    bool full, hidden, original, mute, no_crt, no_wide;
    int signal; /* -1: the kept one */
    int look;  /* of the enemies; -1: the kept one */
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
        else if (SDL_strcmp(what, "--no-wide") == 0) o->no_wide = true;
        else if (SDL_strcmp(what, "--signal") == 0 && value) {
            if ((o->signal = signal_named(value)) < 0) return false;
            i++;
        } else if (SDL_strcmp(what, "--options") == 0 && value) o->settings = value, i++;
        else if (SDL_strcmp(what, "--saves") == 0 && value) o->saves = value, i++;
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

/* A window takes the picture's shape and keeps its height. One that fills the screen does so when it no longer does. */
static void fit_window(SDL_Window *window, bool wide) {
    int w, h;
    if (window_wide == wide) return;
    if (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED) || !SDL_GetWindowSize(window, &w, &h)) return;
    SDL_SetWindowSize(window, (int)((float)h * shape(wide) + 0.5f), h);
    window_wide = wide;
}

/* With a file name, saves what the window shows. */
static void draw(SDL_Renderer *renderer, SignalQuality quality, unsigned tick, const char *shot) {
    render_wide(&game, &rom, &picture);
    tube_draw(&tube, &picture, change_on(&game, CHANGE_CRT), quality, tick, held_up ? 0.43f : 1);
    if (shot) {
        SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
        if (!surface || !SDL_SaveBMP(surface, shot)) SDL_Log("No picture saved: %s", SDL_GetError());
        SDL_DestroySurface(surface);
    }
    SDL_RenderPresent(renderer);
}

/* The window's title tells what a key chose. */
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

/* Without the modern rules up and the whip's button always throw. */
static void set_up(void) { change_set(&game, CHANGE_UP, change_on(&game, CHANGE_THROW) && !settings.up); }

/* The new game as the player chose it, or the original's way in all. */
static void set_changes(bool on) {
    game.enemy_look = on ? settings.enemies : LOOK_ORIGINAL;
    change_set_group(&game, GROUP_GRAPHICS, on && settings.art);
    change_set_group(&game, GROUP_MUSIC, on && settings.music);
    change_set_group(&game, GROUP_GAMEPLAY, on && settings.play);
    set_up();
    change_set(&game, CHANGE_MENUS, on);
}

/* The painted picture, or the original's; the rules stay. Like F1 it doesn't change what he chose in the options. */
static void switch_art(void) {
    const bool on = !change_on(&game, CHANGE_PEOPLE);
    change_set_group(&game, GROUP_GRAPHICS, on);
    game.enemy_look = on ? settings.enemies : LOOK_ORIGINAL;
}

static bool is_full(SDL_Window *window) { return SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN; }

/* The pages of the menu show what is so now, whether an option, a key or the command line chose it. */
static void tell_options(SDL_Window *window, SignalQuality quality) {
    game.option[OPTION_CRT] = change_on(&game, CHANGE_CRT) ? OPTION_ON : OPTION_OFF;
    game.option[OPTION_SIGNAL] = (uint8_t)quality;
    game.option[OPTION_DISPLAY] = is_full(window) ? DISPLAY_FULLSCREEN : DISPLAY_WINDOW;
    game.option[OPTION_WIDE] = change_on(&game, CHANGE_WIDE) ? OPTION_ON : OPTION_OFF;
    game.option[OPTION_ART] = change_on(&game, CHANGE_PEOPLE) ? OPTION_ON : OPTION_OFF;
    game.option[OPTION_ENEMIES] = game.enemy_look;
    game.option[OPTION_MUSIC] = change_on(&game, CHANGE_MUSIC) ? OPTION_ON : OPTION_OFF;
    game.option[OPTION_PLAY] = change_on(&game, CHANGE_OWNED) ? OPTION_ON : OPTION_OFF;
    game.option[OPTION_UP] = change_on(&game, CHANGE_UP) ? OPTION_OFF : OPTION_ON;
    game.option[OPTION_TEXT] = settings.text;
    game.option[OPTION_PAD] = settings.pad;
}

static void take_option(SDL_Window *window, SignalQuality *quality) {
    const uint8_t value = game.option[game.menu.option];
    const bool on = value == OPTION_ON;
    switch (game.menu.option) {
    case OPTION_CRT: change_set(&game, CHANGE_CRT, settings.crt = on); break;
    case OPTION_SIGNAL: *quality = settings.signal = (SignalQuality)value; break;
    case OPTION_DISPLAY: SDL_SetWindowFullscreen(window, settings.full = PHONE || value == DISPLAY_FULLSCREEN); break;
    case OPTION_WIDE: change_set(&game, CHANGE_WIDE, settings.wide = on); break;
    case OPTION_ART: change_set_group(&game, GROUP_GRAPHICS, settings.art = on); break;
    case OPTION_ENEMIES: game.enemy_look = settings.enemies = value; break;
    case OPTION_MUSIC: change_set_group(&game, GROUP_MUSIC, settings.music = on); break;
    case OPTION_PLAY: change_set_group(&game, GROUP_GAMEPLAY, settings.play = on), set_up(); break;
    case OPTION_UP: settings.up = on, set_up(); break;
    case OPTION_TEXT: settings.text = value; break;
    case OPTION_PAD: settings.pad = value; break;
    default: return;
    }
    settings_store(&settings);
}

static uint8_t whip_button(void) {
    static const uint8_t WRITTEN[PAD_COUNT] = { [PAD_XBOX] = 'X', [PAD_PLAYSTATION] = BUTTON_SQUARE, [PAD_SWITCH] = 'Y' };
    return settings.pad == PAD_AUTO ? input_whip_button() : WRITTEN[settings.pad];
}

/* ---- a newer version ---- */

/* Opens the box's pages in the main menu. The game offers a new version by itself once. */
static void follow_update(void) {
    enum { READABLE = 45 }; /* steps in which he sees that it looks */
    static bool offered;
    News *n = &game.news;
    const UpdateState now = update_now();
    if (!front_chooses(&game) || !change_on(&game, CHANGE_MENUS)) return;
    if (now == UPDATE_FOUND) SDL_strlcpy(n->fresh, update_version(), sizeof n->fresh);
    switch (n->page) {
    case NEWS_SHUT:
        if (now != UPDATE_FOUND || offered || !update_possible()) return;
        offered = true;
        news_open(&game, NEWS_ASKS);
        break;
    case NEWS_CHECKS:
        offered = true;
        if (n->clock < READABLE) return;
        if (now == UPDATE_FOUND) news_open(&game, update_possible() ? NEWS_ASKS : NEWS_ELSEWHERE);
        if (now == UPDATE_NOTHING) update_look(); /* the download he stopped was still ending */
        if (now == UPDATE_NEWEST) news_open(&game, NEWS_NEWEST);
        if (now == UPDATE_OFFLINE) news_open(&game, NEWS_OFFLINE);
        break;
    case NEWS_LOADS: case NEWS_CONFIRMS:
        n->percent = (uint8_t)update_percent();
        n->problem = update_problem();
        if (now == UPDATE_READY) update_install();
        if (now == UPDATE_CONFIRM && n->page != NEWS_CONFIRMS) news_open(&game, NEWS_CONFIRMS);
        if (now == UPDATE_FAILED) news_open(&game, NEWS_FAILED);
        if (now == UPDATE_NOTHING) news_open(&game, NEWS_SHUT); /* he said no to Android */
        break;
    default: break;
    }
}

#ifdef UPDATE_SOURCE /* only in the builds for tests/compare_update.py: goes to the menu and answers */
static uint8_t answer_for_test(void) {
    const char *answer = SDL_getenv("UPDATE_ANSWER");
    if (!answer || game.clock % 2) return 0;
    if (game.front.part == FRONT_TITLE) return BUTTON_START;
    if (game.news.page != NEWS_ASKS || game.news.clock < 60) return 0;
    return SDL_strcmp(answer, "yes") == 0 ? BUTTON_START : BUTTON_JUMP;
}
enum { LOOKS_HIDDEN = true };
#else
static uint8_t answer_for_test(void) { return 0; }
enum { LOOKS_HIDDEN = false };
#endif

int main(int argc, char **argv) {
    /* A version that was just downloaded is asked this before it replaces the one that asks. */
    if (argc == 3 && SDL_strcmp(argv[1], "--is-version") == 0) return SDL_strcmp(argv[2], GAME_VERSION) != 0;
    Options options = { .signal = -1, .look = -1 };
    const char *error = NULL;
    if (!read_options(argc, argv, &options))
        return complain(NULL, true, "usage: VampireHuntersSojourn [ROM] [--original] [--fullscreen] [--look N] [--no-crt] [--no-wide] [--signal RF|RCA|SVHS|RGB] [--options FILE] [--saves FOLDER] [--mute] [--hidden] [--steps N] [--shot FILE.bmp]");
    SDL_SetAppMetadata(TITLE, GAME_VERSION, "VampireHuntersSojourn"); /* the last ties the window to its icon on Linux */
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return complain(NULL, options.hidden, SDL_GetError());

    /* Tests leave the player's own options alone. */
    if (options.settings || options.hidden) settings_at(options.settings);
    if (options.saves || options.hidden) saves_at(options.saves);
    settings = settings_load();
    const bool wide = window_wide = settings.wide && !options.no_wide && !options.original;

    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | (options.hidden ? SDL_WINDOW_HIDDEN : 0) | (options.full || PHONE ? SDL_WINDOW_FULLSCREEN : 0);
    if (!SDL_CreateWindowAndRenderer(TITLE, (int)(VIEW_H * 3 * shape(wide) + 0.5f), VIEW_H * 3, flags, &window, &renderer)) return complain(NULL, options.hidden, SDL_GetError());
    if (!tube_open(&tube, renderer)) return complain(window, options.hidden, SDL_GetError());
    if (settings.full && !options.hidden) SDL_SetWindowFullscreen(window, true);

    SignalQuality quality = options.signal < 0 ? settings.signal : (SignalQuality)options.signal;
    if (!romfile_find(&rom, options.rom_path, &error)) {
        if (options.hidden) return complain(window, true, error ? error : "no ROM file");
        if (!askrom_run(window, &tube, wide ? WIDE_W : VIEW_W, settings.crt && !options.no_crt, quality, &rom, error)) {
            SDL_Quit();
            return 0;
        }
    }
    bool modern = !options.original;
    set_changes(modern);
    if (options.look >= 0) game.enemy_look = (uint8_t)options.look;
    change_set(&game, CHANGE_CRT, settings.crt && !options.no_crt);
    change_set(&game, CHANGE_WIDE, wide);
    saves_look(&game);
    SDL_strlcpy(game.news.now, GAME_VERSION, sizeof game.news.now);
    if (LOOKS_HIDDEN || !(options.hidden || options.steps || options.original)) update_begin();
    game_title(&game);
    speaker_start(&rom, options.mute || options.hidden);

    /* The original steps once per picture of its console. */
    const Uint64 step = (Uint64)(SDL_NS_PER_SECOND / (rom.pal ? 50.0070 : 60.0988));
    Uint64 next = SDL_GetTicksNS();
    bool quit = false;
    uint8_t held = 0;
    for (int steps = 1; !quit; steps++) {
        SDL_Event event;
        input_use_for(&game);
        while (SDL_PollEvent(&event)) {
            input_event(&event);
            if (event.type == SDL_EVENT_QUIT) quit = true;
            if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST && !options.hidden && can_wait()) held_up = true;
            if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK) switch_art();
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) continue;
            const SDL_Scancode key = event.key.scancode;
            if (key == SDL_SCANCODE_ESCAPE) quit = true;
            if (key == SDL_SCANCODE_F1) {
                set_changes(modern = !modern);
                SDL_SetWindowTitle(window, TITLE);
            }
            if (key == SDL_SCANCODE_F2) {
                game.enemy_look = settings.enemies = (uint8_t)((game.enemy_look + 1) % LOOK_COUNT);
                settings_store(&settings);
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
                settings.full = PHONE || !is_full(window), SDL_SetWindowFullscreen(window, settings.full), settings_store(&settings);
        }
        if (input_lost() && can_wait()) held_up = true;
        const bool boxes = game.front.part == FRONT_MENU || game.front.part == FRONT_LOADS;
        input_back_as(boxes ? BUTTON_JUMP : BUTTON_START);
        const uint8_t buttons = input_take() | answer_for_test();
        game.whip_button = whip_button();
        game.text_wait = settings.text == TEXT_FAST ? TEXT_AT_ONCE : settings.text == TEXT_SLOW ? ORIGINAL_WAIT : 0;
        game.turn = input_turn();
        game.throws = input_throws();
        game.checks = input_checks();
        tell_options(window, quality);
        fit_window(window, change_on(&game, CHANGE_WIDE));
        if (held_up) {
            held_up = !(buttons & (uint8_t)~held);
            game.held = buttons; /* the button that goes on does nothing else */
            speaker_step(&rom, NULL, 0, change_on(&game, CHANGE_MUSIC));
        } else {
            game.random = (uint8_t)SDL_rand(256);
            game_step(&game, &rom, buttons);
            if (game.wish == WISH_OPTION) take_option(window, &quality);
            if (game.wish == WISH_SAVE) saves_write(&game);
            if (game.wish == WISH_LOAD) saves_read(&game);
            if (game.wish == WISH_QUIT) quit = true;
            if (game.wish == WISH_CHECK) update_look();
            if (game.wish == WISH_UPDATE) update_load();
            if (game.wish == WISH_NO_NEWS) update_cancel();
            follow_update();
            if (update_now() == UPDATE_INSTALLED) quit = true;
            speaker_step(&rom, game.sounds, game.sound_count, change_on(&game, CHANGE_MUSIC));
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
    update_end();
    tube_close(&tube);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    update_restart(argc, argv);
    SDL_Quit();
    return 0;
}
