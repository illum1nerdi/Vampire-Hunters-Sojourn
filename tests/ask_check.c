/* Checks the first start: the box and its words fit, its colors keep to the console's limits, and the screen
 * takes a file dropped on it, refuses a wrong one, says why, and remembers the right one.
 *
 * usage: ask_check ROM FOLDER     the folder is empty; ROM is only read. Some pictures go there, one color number a dot */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "game/askbox.h"
#include "platform/askrom.h"
#include "platform/romfile.h"

static int bad;
static const char *folder;

static void check(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok " : "BAD", what);
    bad += !ok;
}

/* Three colors and black in each tile outside the box; inside it, too, but for the red button, a sprite or two. */
static bool colors_fit(const Picture *p) {
    for (int ty = 0; ty < VIEW_H; ty += 8)
        for (int tx = 0; tx < VIEW_W; tx += 8) {
            uint64_t seen = 0;
            for (int i = 0; i < 64; i++) {
                const int x = tx + i % 8, y = ty + i / 8, c = p->dot[y][x];
                const bool button = x >= 60 && x < 68 && y >= 208 && y < 216, hunter = x >= 40 && x < 80 && y >= 160 && y < 230;
                if (c != BLACK && !button && !hunter) seen |= 1ull << c;
            }
            int count = 0;
            for (; seen; seen &= seen - 1) count++;
            if (count > 3) return printf("%d colors at %d,%d\n", count, tx, ty), false;
        }
    return true;
}

static void part(AskPart which, const char *words, const char *name) {
    static Picture p;
    memset(&p, 0xFF, sizeof p);
    askbox_draw(&(AskBox){ .part = (uint8_t)which, .words = words, .lit = true, .done = 0.6f }, &p);
    bool whole = true;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) whole &= p.dot[y][x] < 64;
    check(whole, "the picture is whole");
    check(colors_fit(&p), name);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    SDL_SaveFile(path, p.dot, sizeof p.dot);
}

typedef struct { const char *path; } Drop;
static Drop plan[2];
static Uint32 SDLCALL drop(void *which, SDL_TimerID id, Uint32 interval) {
    (void)id, (void)interval;
    SDL_Event e = { .type = SDL_EVENT_DROP_BEGIN };
    SDL_PushEvent(&e);
    e = (SDL_Event){ .drop = { .type = SDL_EVENT_DROP_FILE, .data = ((Drop *)which)->path } };
    SDL_PushEvent(&e);
    e = (SDL_Event){ .type = SDL_EVENT_DROP_COMPLETE };
    SDL_PushEvent(&e);
    return 0;
}

static Uint32 SDLCALL quits(void *unused, SDL_TimerID id, Uint32 interval) {
    (void)unused, (void)id, (void)interval;
    SDL_PushEvent(&(SDL_Event){ .type = SDL_EVENT_QUIT });
    return 0;
}

int main(int argc, char **argv) {
    static Rom rom;
    static Tube tube;
    static const char *const REASONS[] = {
        "This zip file needs a password. Unpack it, then choose the .nes file that was inside.",
        "This zip file is packed in a way the game can't read. Unpack it, then choose the .nes file that was inside.",
        "This zip file is damaged.", "There is no .nes file in this zip.", "The file could not be opened.", "The file could not be read.", "This is not a .nes file.",
        "The .nes file in this zip is not the USA or European release of Castlevania II: Simon's Quest, or it was changed.",
        "This is the Japanese disk version. The game can't play that one yet: it needs the USA or European cartridge.",
        "This zip file is too big. Unpack it, then choose the .nes file that was inside.",
        "The ROM file you chose before is no longer there.",
        "This is not the USA or European release of Castlevania II: Simon's Quest, or it was changed.",
        "No file selector opens here. Put the file in this folder and start again: C:\\Users\\Somebody\\AppData\\Roaming\\Vampire Hunter's Sojourn\\rom",
    };
    if (argc != 3) return fprintf(stderr, "usage: ask_check ROM FOLDER\n"), 2;
    folder = argv[2];
    part(ASK_ASKS, NULL, "asks");
    part(ASK_HOLDS, NULL, "holds");
    part(ASK_LOOKS, NULL, "looks");
    part(ASK_KNOWS, "THE EUROPEAN CARTRIDGE. YOU WON'T BE ASKED AGAIN.", "knows");
    int most = 0;
    for (size_t i = 0; i < SDL_arraysize(REASONS); i++) most = SDL_max(most, askbox_lines(REASONS[i]));
    printf("the longest reason has %d lines\n", most);
    check(most <= ASKBOX_LINES, "every reason fits");
    part(ASK_REFUSES, REASONS[12], "refuses-long");
    part(ASK_REFUSES, REASONS[11], "refuses");

    SDL_Window *window;
    SDL_Renderer *renderer;
    if (!SDL_Init(SDL_INIT_VIDEO) || !SDL_CreateWindowAndRenderer("ask_check", 878, 720, SDL_WINDOW_HIDDEN, &window, &renderer) || !tube_open(&tube, renderer)) return printf("no window: %s\n", SDL_GetError()), 1;
    romfile_at(folder);
    const char *error;
    check(!romfile_find(&rom, NULL, &error), "the folder has no ROM yet");
    char wrong[512];
    snprintf(wrong, sizeof wrong, "%s/wrong.nes", folder);
    SDL_SaveFile(wrong, "not a game", 10);

    SDL_AddTimer(300, quits, NULL);
    check(!askrom_run(window, &tube, VIEW_W, true, SIGNAL_RCA, &rom, NULL), "he can leave");
    plan[0].path = wrong, plan[1].path = argv[1];
    SDL_AddTimer(100, drop, &plan[0]);
    SDL_AddTimer(3000, quits, NULL);
    check(!askrom_run(window, &tube, VIEW_W, true, SIGNAL_RCA, &rom, NULL), "a wrong file doesn't start the game");
    check(!romfile_find(&rom, NULL, &error) || !error, "and isn't remembered");
    const Uint64 start = SDL_GetTicks();
    SDL_AddTimer(100, drop, &plan[0]);
    SDL_AddTimer(1500, drop, &plan[1]);
    check(askrom_run(window, &tube, WIDE_W, false, SIGNAL_RCA, &rom, NULL), "after a wrong file the right one starts it");
    printf("that took %d ms\n", (int)(SDL_GetTicks() - start));
    memset(&rom, 0, sizeof rom);
    SDL_RemovePath(wrong);
    check(romfile_find(&rom, NULL, &error), "and it is found by itself from then on");
    tube_close(&tube);
    SDL_Quit();
    printf(bad ? "%d BAD\n" : "all good\n", bad);
    return bad != 0;
}
