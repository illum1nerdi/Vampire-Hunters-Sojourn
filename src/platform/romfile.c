#include "romfile.h"

#include <SDL3/SDL.h>

#include "folder.h"
#include "zip.h"

#define MEMORY "rom.txt"    /* holds the path of the chosen file */
#define COPY "rom/game.nes" /* or this holds the file itself, where a path does not last */

static const char *only;

void romfile_at(const char *folder) { only = folder; }

/* The bytes that are not read yet, after those that are. To be freed; NULL if it is too long. */
static uint8_t *read_rest(SDL_IOStream *file, const uint8_t *start, size_t *size) {
    enum { MOST = 64 << 20 };
    size_t room = *size * 2;
    uint8_t *data = SDL_malloc(room);
    if (data) SDL_memcpy(data, start, *size);
    for (size_t got; data && (got = SDL_ReadIO(file, data + *size, room - *size)) > 0;) {
        *size += got;
        if (*size < room) continue;
        uint8_t *more = room < MOST ? SDL_realloc(data, room *= 2) : NULL;
        if (!more) SDL_free(data);
        data = more;
    }
    return data;
}

static bool ends_in(const ZipFile *file, const char *ending) {
    return file->name_length >= 4 && SDL_strncasecmp(file->name + file->name_length - 4, ending, 4) == 0;
}

/* The first right one in it, whatever its name and folder. */
static bool try_zip(Rom *rom, const uint8_t *data, size_t size, const char **error) {
    static uint8_t image[ROM_IMAGE_SIZE];
    static const char *const problems[] = {
        [ZIP_LOCKED] = "This zip file needs a password. Unpack it, then choose the .nes file that was inside.",
        [ZIP_UNKNOWN_METHOD] = "This zip file is packed in a way the game can't read. Unpack it, then choose the .nes file that was inside.",
        [ZIP_DAMAGED] = "This zip file is damaged.",
    };
    Zip zip;
    ZipFile file;
    if (!zip_open(&zip, data, size)) {
        *error = problems[ZIP_DAMAGED];
        return false;
    }
    const char *problem = NULL;
    bool any = false, disk = false;
    while (zip_next(&zip, &file)) {
        any |= ends_in(&file, ".nes");
        disk |= ends_in(&file, ".fds");
        if (file.size != sizeof image) continue;
        const ZipResult result = zip_unpack(&zip, &file, image);
        const char *unused;
        if (result == ZIP_OK && rom_load(rom, image, sizeof image, &unused)) return true;
        if (result != ZIP_OK) problem = problems[result];
    }
    *error = problem ? problem : any ? "The .nes file in this zip is not the USA or European release of Castlevania II: Simon's Quest, or it was changed."
                             : disk ? "This is the Japanese disk version. The game can't play that one yet: it needs the USA or European cartridge."
                                     : "There is no .nes file in this zip.";
    return false;
}

static bool try_file(Rom *rom, const char *path, const char **error) {
    /* A byte more than the right file has, so that a longer one shows without being read whole. */
    static uint8_t image[ROM_IMAGE_SIZE + 1];
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    if (!file) {
        *error = "The file could not be opened.";
        return false;
    }
    size_t size = 0;
    for (size_t got; size < sizeof image && (got = SDL_ReadIO(file, image + size, sizeof image - size)) > 0;) size += got;
    const bool zipped = size >= 4 && (SDL_memcmp(image, "PK\3\4", 4) == 0 || SDL_memcmp(image, "PK\5\6", 4) == 0);
    uint8_t *zip = zipped ? read_rest(file, image, &size) : NULL;
    const bool broken = SDL_GetIOStatus(file) == SDL_IO_STATUS_ERROR;
    SDL_CloseIO(file);
    bool ok = false;
    if (broken) *error = "The file could not be read.";
    else if (zipped && !zip) *error = "This zip file is too big. Unpack it, then choose the .nes file that was inside.";
    else ok = zipped ? try_zip(rom, zip, size, error) : rom_load(rom, image, size, error);
    SDL_free(zip);
    return ok;
}

/* The USA release if there is one, else the European. */
static bool try_folder(Rom *rom, const char *folder, const char **error) {
    static const char *const patterns[] = { "*.nes", "*.zip" };
    bool ok = false;
    char *second = NULL;
    for (size_t p = 0; p < SDL_arraysize(patterns) && !ok; p++) {
        int count = 0;
        char **names = SDL_GlobDirectory(folder, patterns[p], SDL_GLOB_CASEINSENSITIVE, &count);
        for (int i = 0; names && i < count && !ok; i++) {
            char *path = NULL;
            if (SDL_asprintf(&path, "%s/%s", folder, names[i]) < 0) continue;
            ok = try_file(rom, path, error);
            if (ok && rom->pal) {
                ok = false;
                if (!second) second = SDL_strdup(path);
            }
            SDL_free(path);
        }
        SDL_free(names);
    }
    if (!ok && second) ok = try_file(rom, second, error);
    SDL_free(second);
    return ok;
}

/* The start is a folder with its slash, or empty. */
static bool try_below(Rom *rom, const char *start, const char **error) {
    /* Case matters to most systems but Windows, though not to people. */
    static const char *const names[] = { "rom", "Rom", "ROM", "roms", "game-data" };
    for (size_t i = 0; start && i < SDL_arraysize(names); i++) {
        char *folder = NULL;
        if (SDL_asprintf(&folder, "%s%s", start, names[i]) < 0) continue;
        const bool ok = try_folder(rom, folder, error);
        SDL_free(folder);
        if (ok) return true;
    }
    return false;
}

/* A place in the player's own folder. To be freed; NULL if there is none. */
static char *own_place(const char *name) {
    char *path = NULL;
    if (only) return SDL_asprintf(&path, "%s/%s", only, name) < 0 ? NULL : path;
    char *folder = data_folder();
    if (folder && SDL_asprintf(&path, "%s%s", folder, name) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

char *romfile_folder(void) { return own_place("rom"); }

static bool try_remembered(Rom *rom, const char **error) {
    char *memory = own_place(MEMORY);
    char *path = memory ? SDL_LoadFile(memory, NULL) : NULL;
    SDL_free(memory);
    bool ok = false;
    if (path && *path) {
        ok = try_file(rom, path, error);
        if (!ok && !SDL_GetPathInfo(path, NULL)) *error = "The ROM file you chose before is no longer there.";
    }
    SDL_free(path);
    return ok;
}

bool romfile_find(Rom *rom, const char *path, const char **error) {
    *error = NULL;
    if (path) return try_file(rom, path, error);
    if (try_remembered(rom, error)) return true;
    char *own = own_place("");
    bool ok = try_below(rom, own, error);
    SDL_free(own);
    if (ok || only) return ok;
    if (try_below(rom, "", error)) return true;
    const char *base = SDL_GetBasePath();
    if (!base) return false;
    if (try_below(rom, base, error)) return true;
    char *up = NULL;
    ok = SDL_asprintf(&up, "%s../", base) >= 0 && try_below(rom, up, error);
    SDL_free(up);
    return ok;
}

static bool store(const char *name, const void *data, size_t size) {
    char *path = own_place(name);
    const bool ok = path && replace_file(path, data, size);
    SDL_free(path);
    return ok;
}

/* Android's addresses stop working when the game ends, so there the file itself is kept. */
static bool store_copy(const Rom *rom) {
    static uint8_t image[ROM_IMAGE_SIZE] = { 'N', 'E', 'S', 0x1A, ROM_PRG_SIZE / 0x4000, ROM_CHR_SIZE / 0x2000, 0x10 };
    SDL_memcpy(image + ROM_HEADER, rom->prg, ROM_PRG_SIZE);
    SDL_memcpy(image + ROM_HEADER + ROM_PRG_SIZE, rom->chr, ROM_CHR_SIZE);
    char *folder = romfile_folder();
    const bool ok = folder && SDL_CreateDirectory(folder) && store(COPY, image, sizeof image);
    SDL_free(folder);
    return ok;
}

bool romfile_choose(Rom *rom, const char *path, const char **error) {
    *error = NULL;
    if (!try_file(rom, path, error)) return false;
    const bool kept = SDL_strncmp(path, "content:", 8) == 0 ? store_copy(rom) : store(MEMORY, path, SDL_strlen(path));
    if (!kept) SDL_Log("The ROM file could not be remembered: %s", SDL_GetError());
    return true;
}
