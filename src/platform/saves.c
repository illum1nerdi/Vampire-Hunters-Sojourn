#include "saves.h"

#include <SDL3/SDL.h>

#include "folder.h"
#include "game/save.h"

static const char *chosen;
static bool given;

void saves_at(const char *folder) { chosen = folder, given = true; }

/* To be freed. */
static char *file_path(int slot) {
    char *path = NULL, *folder = given ? NULL : data_folder();
    if (given ? !chosen : !folder) return NULL;
    if (SDL_asprintf(&path, "%s%ssave%d.dat", given ? chosen : folder, given ? "/" : "", slot + 1) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

/* To be freed. NULL if there is none. */
static uint8_t *load(int slot, size_t *size) {
    char *path = file_path(slot);
    uint8_t *data = path ? SDL_LoadFile(path, size) : NULL;
    /* An empty file is a broken one, and a file that is there but can't be opened as well. */
    if (path && !data && SDL_GetPathInfo(path, NULL)) data = SDL_calloc(1, 1), *size = 1;
    if (data && !*size) *size = 1;
    SDL_free(path);
    return data;
}

static Slot look(int slot) {
    size_t size = 0;
    uint8_t *data = load(slot, &size);
    const Slot s = save_slot(data, data ? size : 0);
    SDL_free(data);
    return s;
}

void saves_look(Game *g) {
    SDL_Time last = 0;
    g->last_slot = 0;
    for (int i = 0; i < SLOTS; i++) {
        SDL_PathInfo file;
        char *path = file_path(i);
        g->slots[i] = look(i);
        if (g->slots[i].state == SLOT_FULL && SDL_GetPathInfo(path, &file) && (g->slots[g->last_slot].state != SLOT_FULL || file.modify_time > last)) g->last_slot = (uint8_t)i, last = file.modify_time;
        SDL_free(path);
    }
}

void saves_write(Game *g) {
    uint8_t data[SAVE_MOST];
    const size_t size = save_write(g, data);
    char *path = file_path(g->menu.slot);
    const bool done = path && replace_file(path, data, size);
    if (!done) SDL_Log("The game could not be saved: %s", path ? SDL_GetError() : "there is no folder for it");
    SDL_free(path);
    menu_saved(g, done, look(g->menu.slot));
}

void saves_read(Game *g) {
    size_t size = 0;
    uint8_t *data = load(g->menu.slot, &size);
    if (!data || !save_read(g, data, size)) {
        game_sound(g, SOUND_REFUSED);
        g->slots[g->menu.slot] = save_slot(data, data ? size : 0);
    }
    SDL_free(data);
}
