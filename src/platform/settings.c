#include "settings.h"

#include <SDL3/SDL.h>

#include "folder.h"

static const char *chosen;
static bool given;

void settings_at(const char *path) { chosen = path, given = true; }

/* To be freed. */
static char *file_path(void) {
    if (given) return chosen ? SDL_strdup(chosen) : NULL;
    char *path = NULL, *folder = data_folder();
    if (folder && SDL_asprintf(&path, "%soptions.txt", folder) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

static void read_line(Settings *s, const char *name, const char *value) {
    if (SDL_strcasecmp(name, "crt") == 0) {
        if (SDL_strcasecmp(value, "on") == 0) s->crt = true;
        if (SDL_strcasecmp(value, "off") == 0) s->crt = false;
    }
    if (SDL_strcasecmp(name, "signal") == 0)
        for (int i = 0; i < SIGNAL_COUNT; i++)
            if (SDL_strcasecmp(value, signal_name[i]) == 0) s->signal = (SignalQuality)i;
}

Settings settings_load(void) {
    Settings s = SETTINGS_USUAL;
    char *path = file_path(), *text = path ? SDL_LoadFile(path, NULL) : NULL, *rest = NULL;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &rest) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        char *value = SDL_strchr(line, '=');
        if (!value) continue;
        *value++ = 0;
        read_line(&s, line, value);
    }
    SDL_free(text);
    SDL_free(path);
    return s;
}

void settings_store(const Settings *s) {
    char text[100], *path = file_path();
    if (!path) return;
    SDL_snprintf(text, sizeof text, "crt=%s\nsignal=%s\n", s->crt ? "on" : "off", signal_name[s->signal]);
    if (!replace_file(path, text, SDL_strlen(text))) SDL_Log("The options could not be kept: %s", SDL_GetError());
    SDL_free(path);
}
