#include "askrom.h"

#include "game/game.h"
#include "input.h"
#include "romfile.h"

enum { LETTER = 8, LINE = 11, COLUMNS = 38, EDGE = 10, WIDTH = COLUMNS * LETTER + EDGE * 2, BUTTON_H = 24, GAP = 8 };

typedef struct { Uint8 r, g, b; } Color;
static const Color WHITE = { 235, 235, 235 }, GREY = { 165, 165, 180 }, GOLD = { 250, 190, 60 }, ORANGE = { 255, 140, 80 };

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

/* Draws if there is a renderer. Returns the height, in letters' dots. */
static float put_wrapped(SDL_Renderer *r, float x, float y, Color color, const char *text) {
    const float top = y;
    while (*text) {
        size_t count = SDL_strlen(text);
        if (count > COLUMNS) {
            for (count = COLUMNS; count > 1 && text[count] != ' '; count--) {}
            if (count == 1) count = COLUMNS; /* a long path */
        }
        char line[COLUMNS + 1];
        SDL_strlcpy(line, text, count + 1);
        if (r) {
            SDL_SetRenderDrawColor(r, color.r, color.g, color.b, 255);
            SDL_RenderDebugText(r, x, y, line);
        }
        text += count;
        if (*text == ' ') text++;
        y += LINE;
    }
    return y - top;
}

/* Everything on the panel from its top left corner; the button's place goes to button. */
static float draw_panel(SDL_Renderer *r, float x, float y, const char *error, SDL_FRect *button) {
    static const char label[] = "Choose the file";
    const float top = y;
    y += EDGE;
    y += put_wrapped(r, x + EDGE, y, GOLD, "Where is your Simon's Quest ROM?") + GAP;
    y += put_wrapped(r, x + EDGE, y, WHITE, "The game takes its rooms and figures from the original, so it needs your own copy: the .nes file of the USA or European release of Castlevania II, or a .zip with it. It remembers which one you choose.") + GAP;
    if (error) y += put_wrapped(r, x + EDGE, y, ORANGE, error) + GAP;
    *button = (SDL_FRect){ x + EDGE, y, WIDTH - EDGE * 2, BUTTON_H };
    if (r) {
        SDL_SetRenderDrawColor(r, 60, 60, 120, 255);
        SDL_RenderFillRect(r, button);
        SDL_SetRenderDrawColor(r, GOLD.r, GOLD.g, GOLD.b, 255);
        SDL_RenderRect(r, button);
        SDL_RenderDebugText(r, x + (WIDTH - (float)(sizeof label - 1) * LETTER) / 2, y + (BUTTON_H - LETTER) / 2, label);
    }
    y += BUTTON_H + GAP;
#if !defined(SDL_PLATFORM_ANDROID)
    y += put_wrapped(r, x + EDGE, y, GREY, "Or drop the file on this window. Escape quits.") + GAP;
#endif
    return y - top + EDGE - GAP;
}

/* Returns where the button is, in the window's pixels. */
static SDL_FRect draw(SDL_Window *window, SDL_Renderer *r, const char *error) {
    int w = 0, h = 0, window_w = 0, window_h = 0;
    SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    /* Clear of a phone's camera and rounded corners. */
    SDL_FRect safe = { 0, 0, (float)w, (float)h };
    SDL_Rect area;
    if (SDL_GetWindowSize(window, &window_w, &window_h) && window_w > 0 && window_h > 0 && SDL_GetWindowSafeArea(window, &area)) {
        const float sx = (float)w / (float)window_w, sy = (float)h / (float)window_h;
        safe = (SDL_FRect){ (float)area.x * sx, (float)area.y * sy, (float)area.w * sx, (float)area.h * sy };
    }
    SDL_FRect button;
    const float height = draw_panel(NULL, 0, 0, error, &button);
    float scale = SDL_min(safe.w / WIDTH, safe.h / height);
    if (scale > 1) scale = SDL_floorf(SDL_max(1, scale * 0.95f)); /* whole dots, with some picture around */
    const float x = SDL_floorf((safe.x + (safe.w - WIDTH * scale) / 2) / scale), y = SDL_floorf((safe.y + (safe.h - height * scale) / 2) / scale);
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 8, 8, 24, 225);
    SDL_RenderFillRect(r, &(SDL_FRect){ x, y, WIDTH, height });
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    draw_panel(r, x, y, error, &button);
    SDL_SetRenderScale(r, 1, 1);
    return (SDL_FRect){ button.x * scale, button.y * scale, button.w * scale, button.h * scale };
}

/* Whether a click or a tap landed on the button. */
static bool pressed(SDL_Renderer *r, const SDL_Event *event, const SDL_FRect *button) {
    SDL_Event e = *event;
    SDL_ConvertEventToRenderCoordinates(r, &e);
    if (e.type == SDL_EVENT_FINGER_DOWN) { /* a thumb may miss it by a little */
        const float more = button->h / 2;
        const SDL_FRect around = { button->x - more, button->y - more, button->w + more * 2, button->h + more * 2 };
        return SDL_PointInRectFloat(&(SDL_FPoint){ e.tfinger.x, e.tfinger.y }, &around);
    }
    return e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID
        && SDL_PointInRectFloat(&(SDL_FPoint){ e.button.x, e.button.y }, button);
}

bool askrom_run(SDL_Window *window, SDL_Renderer *renderer, Rom *rom, const char *error) {
    static char no_selector[1200];
    SDL_FRect button = { 0 };
    uint8_t before = 0xFF;
    bool found = false, quit = false;
    while (!found && !quit) {
        bool open = false;
        SDL_Event event;
        while (!found && SDL_PollEvent(&event)) {
            input_event(&event);
            if (event.type == SDL_EVENT_QUIT) quit = true;
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE) quit = true;
            if (event.type == SDL_EVENT_DROP_FILE && event.drop.data) found = romfile_choose(rom, event.drop.data, &error);
            open |= pressed(renderer, &event, &button);
        }
        const uint8_t buttons = input_take();
        if (buttons & (uint8_t)~before & (BUTTON_JUMP | BUTTON_START)) open = true;
        before = buttons;
        switch (SDL_GetAtomicInt(&answer)) {
        case CHOSEN:
            if (!found) found = romfile_choose(rom, chosen, &error);
            SDL_free(chosen);
            chosen = NULL;
            SDL_SetAtomicInt(&answer, IDLE);
            break;
        case FAILED: {
            char *folder = romfile_folder();
            if (folder) SDL_CreateDirectory(folder);
            SDL_snprintf(no_selector, sizeof no_selector, "No file selector could be opened here. Put the file in this folder and start the game again: %s", folder ? folder : "rom");
            SDL_free(folder);
            error = no_selector;
            SDL_SetAtomicInt(&answer, IDLE);
            break;
        }
        case CANCELED: SDL_SetAtomicInt(&answer, IDLE); break;
        default: break;
        }
        if (open && !found && !quit) open_selector(window);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        button = draw(window, renderer, error);
        SDL_RenderPresent(renderer);
        SDL_Delay(10);
    }
    return found;
}
