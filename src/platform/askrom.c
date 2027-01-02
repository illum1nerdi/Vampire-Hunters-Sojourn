#include "askrom.h"

#include "game/askbox.h"
#include "game/game.h"
#include "game/letters.h"
#include "input.h"
#include "romfile.h"

/* The selector may answer from another thread, even after this screen is gone. */
typedef enum { IDLE, OPEN, CHOSEN, CANCELED, FAILED } Answer;
static SDL_AtomicInt answer;
static char *chosen;

static void SDLCALL selector_done(void *unused, const char *const *files, int filter) {
    (void)unused, (void)filter;
    if (!files) SDL_Log("No file selector: %s", SDL_GetError());
    chosen = files && files[0] ? SDL_strdup(files[0]) : NULL;
    SDL_SetAtomicInt(&answer, !files ? FAILED : chosen ? CHOSEN : CANCELED);
}

static void open_selector(SDL_Window *window) {
    if (!SDL_CompareAndSwapAtomicInt(&answer, IDLE, OPEN)) return;
#ifdef SDL_PLATFORM_ANDROID /* it knows no type for .nes, and a filter would hide the file */
    SDL_ShowOpenFileDialog(selector_done, NULL, window, NULL, 0, NULL, false);
#else
    static const SDL_DialogFileFilter filters[] = { { "NES games", "nes;zip" }, { "All files", "*" } };
    SDL_ShowOpenFileDialog(selector_done, NULL, window, filters, SDL_arraysize(filters), NULL, false);
#endif
}

/* The window's own box as well, because only there a path can be read as it is written. */
static const char *no_selector(SDL_Window *window) {
    static char text[1200];
    char *folder = romfile_folder();
    if (folder) SDL_CreateDirectory(folder);
    SDL_snprintf(text, sizeof text, "No file selector opens here. Put the file in this folder and start again: %s", folder ? folder : "rom");
    SDL_free(folder);
    SDL_Log("%s", text);
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, SDL_GetWindowTitle(window), text, window);
    return text;
}

/* A file is read at once, but he should see that it was. */
enum { LOOKS_FOR = 700, KNOWS_FOR = 1800 };

typedef struct {
    AskBox box;
    Uint64 since;
    const char *error;
    bool found;
} Ask;

static void go_to(Ask *a, AskPart part) {
    a->box.part = (uint8_t)part;
    a->since = SDL_GetTicks();
}

static void asks_again(Ask *a) {
    a->box.words = a->error;
    go_to(a, a->error ? ASK_REFUSES : ASK_ASKS);
}

static void take(Ask *a, Rom *rom, const char *path) {
    a->found = romfile_choose(rom, path, &a->error);
    go_to(a, ASK_LOOKS);
}

static bool waits(const Ask *a) { return a->box.part == ASK_ASKS || a->box.part == ASK_REFUSES || a->box.part == ASK_HOLDS; }

/* False when all is done and the game can start. */
static bool step(Ask *a, const Rom *rom, bool pressed) {
    const Uint64 now = SDL_GetTicks() - a->since;
    if (a->box.part == ASK_LOOKS) {
        a->box.done = (float)now / LOOKS_FOR;
        if (now < LOOKS_FOR) return true;
        if (!a->found) asks_again(a);
        else {
            a->box.words = rom->pal ? "THE EUROPEAN CARTRIDGE. YOU WON'T BE ASKED AGAIN." : "THE USA CARTRIDGE. YOU WON'T BE ASKED AGAIN.";
            go_to(a, ASK_KNOWS);
        }
    } else if (a->box.part == ASK_KNOWS) return now < KNOWS_FOR && !pressed;
    return true;
}

bool askrom_run(SDL_Window *window, Tube *tube, int w, bool crt, SignalQuality quality, Rom *rom, const char *error) {
    enum { BLINK = 1200, LIT = 800, PICTURE = 16 };
    static Picture picture;
    static WidePicture wide;
    Ask a = { .error = error };
    uint8_t before = 0xFF;
    asks_again(&a);
    input_use(INPUT_ASK);
    for (unsigned tick = 0;; tick++) {
        bool open = false, press = false;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            input_event(&event);
            switch (event.type) {
            case SDL_EVENT_QUIT: return false;
            case SDL_EVENT_KEY_DOWN:
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) return false;
                break;
            case SDL_EVENT_DROP_BEGIN:
            case SDL_EVENT_DROP_POSITION:
                if (waits(&a) && a.box.part != ASK_HOLDS) go_to(&a, ASK_HOLDS);
                break;
            case SDL_EVENT_DROP_FILE:
                if (waits(&a) && event.drop.data) take(&a, rom, event.drop.data);
                break;
            case SDL_EVENT_DROP_COMPLETE: /* it was no file, or he took it away again */
                if (a.box.part == ASK_HOLDS) asks_again(&a);
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN: press |= event.button.button == SDL_BUTTON_LEFT; break; /* a tap comes as one, too */
            default: break;
            }
        }
        const uint8_t buttons = input_take();
        press |= buttons & (uint8_t)~before & (BUTTON_WHIP | BUTTON_JUMP | BUTTON_START);
        before = buttons;
        open = press && waits(&a);
        switch (SDL_GetAtomicInt(&answer)) {
        case CHOSEN:
            if (waits(&a)) take(&a, rom, chosen);
            SDL_free(chosen);
            chosen = NULL;
            SDL_SetAtomicInt(&answer, IDLE);
            break;
        case FAILED:
            a.error = no_selector(window);
            asks_again(&a);
            SDL_SetAtomicInt(&answer, IDLE);
            break;
        case CANCELED: SDL_SetAtomicInt(&answer, IDLE); break;
        default: break;
        }
        if (!step(&a, rom, press)) return true;
        if (open && waits(&a)) open_selector(window);
        a.box.button = lower_button(input_whip_button());
        a.box.lit = SDL_GetTicks() % BLINK < LIT;
        askbox_draw(&a.box, &picture);
        wide_center(&wide, w, &picture);
        tube_draw(tube, &wide, crt, quality, tick, 1);
        SDL_RenderPresent(tube->renderer);
        SDL_Delay(PICTURE);
    }
}
