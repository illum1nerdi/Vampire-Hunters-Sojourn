#include "folder.h"

#include <SDL3/SDL.h>

#define FOLDER "Vampire Hunters Sojourn"

char *data_folder(void) {
    const char *given = SDL_getenv("RECOMPLAUNCHER_DATA");
    if (!given || !*given) return SDL_GetPrefPath(NULL, FOLDER);
    char *folder = NULL;
    if (!SDL_CreateDirectory(given) || SDL_asprintf(&folder, "%s/", given) < 0) return NULL;
    return folder;
}

bool replace_file(const char *path, const void *data, size_t size) {
    char *fresh = NULL;
    if (SDL_asprintf(&fresh, "%s.new", path) < 0) return false;
    SDL_IOStream *file = SDL_IOFromFile(fresh, "wb");
    bool ok = file && SDL_WriteIO(file, data, size) == size && SDL_FlushIO(file);
    if (file && !SDL_CloseIO(file)) ok = false;
    ok = ok && SDL_RenamePath(fresh, path);
    SDL_free(fresh);
    return ok;
}
