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

static const char *const SWITCH[] = { "off", "on", NULL }, *const TEXTS[] = { "fast", "normal", "slow", NULL }, *const PADS[] = { "auto", "xbox", "playstation", "switch", NULL };
static const char *const LOOKS[] = { "original", "true", "darker", "snes", NULL }, *const SCREENS[] = { "window", "fullscreen", NULL };
_Static_assert(SDL_arraysize(LOOKS) == LOOK_COUNT + 1 && SDL_arraysize(TEXTS) == TEXT_SPEEDS + 1 && SDL_arraysize(PADS) == PAD_COUNT + 1, "a word for each");

/* The value's place among the words, or what it was. */
static int one_of(const char *const *words, const char *value, int was) {
    for (int i = 0; words[i]; i++)
        if (SDL_strcasecmp(value, words[i]) == 0) return i;
    return was;
}

static void read_line(Settings *s, const char *name, const char *value) {
    if (SDL_strcasecmp(name, "crt") == 0) s->crt = one_of(SWITCH, value, s->crt);
    if (SDL_strcasecmp(name, "signal") == 0)
        for (int i = 0; i < SIGNAL_COUNT; i++)
            if (SDL_strcasecmp(value, signal_name[i]) == 0) s->signal = (SignalQuality)i;
    if (SDL_strcasecmp(name, "display") == 0) s->full = one_of(SCREENS, value, s->full);
    if (SDL_strcasecmp(name, "widescreen") == 0) s->wide = one_of(SWITCH, value, s->wide);
    if (SDL_strcasecmp(name, "modern art") == 0) s->art = one_of(SWITCH, value, s->art);
    if (SDL_strcasecmp(name, "modern music") == 0) s->music = one_of(SWITCH, value, s->music);
    if (SDL_strcasecmp(name, "modern play") == 0) s->play = one_of(SWITCH, value, s->play);
    if (SDL_strcasecmp(name, "up and whip throws") == 0) s->up = one_of(SWITCH, value, s->up);
    if (SDL_strcasecmp(name, "enemies") == 0) s->enemies = (uint8_t)one_of(LOOKS, value, s->enemies);
    if (SDL_strcasecmp(name, "text") == 0) s->text = (uint8_t)one_of(TEXTS, value, s->text);
    if (SDL_strcasecmp(name, "controller") == 0) s->pad = (uint8_t)one_of(PADS, value, s->pad);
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
    char text[400], *path = file_path();
    if (!path) return;
    SDL_snprintf(text, sizeof text, "crt=%s\nsignal=%s\ndisplay=%s\nwidescreen=%s\nmodern art=%s\nmodern music=%s\nmodern play=%s\nup and whip throws=%s\nenemies=%s\ntext=%s\ncontroller=%s\n",
                 SWITCH[s->crt], signal_name[s->signal], SCREENS[s->full], SWITCH[s->wide], SWITCH[s->art], SWITCH[s->music], SWITCH[s->play], SWITCH[s->up], LOOKS[s->enemies], TEXTS[s->text], PADS[s->pad]);
    if (!replace_file(path, text, SDL_strlen(text))) SDL_Log("The options could not be kept: %s", SDL_GetError());
    SDL_free(path);
}
