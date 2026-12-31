#include "release.h"

#include <SDL3/SDL.h>

enum { PARTS = 3, DEEPEST = 32, LARGEST = 200 * 1024 * 1024 };

static bool version_read(const char *text, int part[PARTS]) {
    if (*text == 'v') text++;
    for (int i = 0; i < PARTS; i++) {
        part[i] = 0;
        if (i && !*text) continue;
        if (i && *text++ != '.') return false;
        int digits = 0;
        for (; *text >= '0' && *text <= '9' && digits < 6; text++, digits++) part[i] = part[i] * 10 + *text - '0';
        if (!digits) return false;
    }
    return !*text;
}

bool version_compare(const char *a, const char *b, int *order) {
    int x[PARTS], y[PARTS];
    if (SDL_strlen(a) > 23 || SDL_strlen(b) > 23 || !version_read(a, x) || !version_read(b, y)) return false;
    *order = 0;
    for (int i = 0; i < PARTS && !*order; i++) *order = x[i] - y[i];
    return true;
}

/* ---- JSON ---- */

/* At the zero after anything that makes no sense. */
typedef struct { const char *at; } Json;

static void give_up(Json *j) { j->at = ""; }

static char look(Json *j) {
    while (*j->at == ' ' || *j->at == '\t' || *j->at == '\r' || *j->at == '\n') j->at++;
    return *j->at;
}

static bool take(Json *j, char c) {
    if (look(j) != c) return false;
    j->at++;
    return true;
}

/* Leaves out empty if it doesn't fit. Escaped signs, which nothing we look for has, are question marks. */
static void read_text(Json *j, char *out, size_t room) {
    size_t n = 0;
    out[0] = 0;
    if (!take(j, '"')) {
        give_up(j);
        return;
    }
    for (; *j->at && *j->at != '"'; j->at++, n++) {
        const bool escaped = *j->at == '\\';
        if (escaped && !*++j->at) return;
        if (n < room) out[n] = escaped ? '?' : *j->at;
    }
    out[n < room ? n : 0] = 0;
    if (*j->at) j->at++;
}

static void skip(Json *j, int depth) {
    char ignored[2];
    const char c = look(j), end = c == '{' ? '}' : ']';
    if (c == '"') {
        read_text(j, ignored, sizeof ignored);
    } else if (c == '{' || c == '[') {
        j->at++;
        if (take(j, end)) return;
        do {
            if (depth == DEEPEST) give_up(j);
            if (c == '{') {
                read_text(j, ignored, sizeof ignored);
                if (!take(j, ':')) give_up(j);
            }
            skip(j, depth + 1);
        } while (take(j, ','));
        if (!take(j, end)) give_up(j);
    } else {
        const char *start = j->at;
        while (SDL_isalnum((unsigned char)*j->at) || *j->at == '-' || *j->at == '+' || *j->at == '.') j->at++;
        if (j->at == start) give_up(j);
    }
}

/* The value of a text; anything else is skipped. */
static void read_value(Json *j, char *out, size_t room) {
    out[0] = 0;
    if (look(j) == '"') read_text(j, out, room);
    else skip(j, 0);
}

static bool ends_with(const char *text, const char *end) {
    const size_t n = SDL_strlen(text), m = SDL_strlen(end);
    return n >= m && SDL_strcmp(text + n - m, end) == 0;
}

static bool read_sum(const char *text, uint8_t sum[SHA256_SIZE]) {
    static const char start[] = "sha256:", digits[] = "0123456789abcdef";
    if (SDL_strncmp(text, start, sizeof start - 1) != 0) return false;
    text += sizeof start - 1;
    if (SDL_strlen(text) != SHA256_SIZE * 2) return false;
    for (int i = 0; i < SHA256_SIZE * 2; i++) {
        const char *digit = SDL_strchr(digits, SDL_tolower((unsigned char)text[i]));
        if (!digit) return false;
        sum[i / 2] = (uint8_t)(sum[i / 2] << 4 | (digit - digits));
    }
    return true;
}

/* One of the release's files. True if it is the one. */
static bool read_file(Json *j, const char *name_end, const char *url_start, Release *r) {
    char key[40], name[200], state[20], digest[100];
    Uint64 size = 0;
    name[0] = state[0] = digest[0] = r->url[0] = 0;
    if (!take(j, '{')) {
        give_up(j);
        return false;
    }
    do {
        read_text(j, key, sizeof key);
        if (!take(j, ':')) give_up(j);
        if (SDL_strcmp(key, "name") == 0) read_value(j, name, sizeof name);
        else if (SDL_strcmp(key, "state") == 0) read_value(j, state, sizeof state);
        else if (SDL_strcmp(key, "digest") == 0) read_value(j, digest, sizeof digest);
        else if (SDL_strcmp(key, "browser_download_url") == 0) read_value(j, r->url, sizeof r->url);
        else {
            if (SDL_strcmp(key, "size") == 0 && look(j) >= '0' && *j->at <= '9') size = SDL_strtoull(j->at, NULL, 10);
            skip(j, 0);
        }
    } while (take(j, ','));
    if (!take(j, '}')) give_up(j);
    r->size = size <= LARGEST ? (uint32_t)size : 0;
    return ends_with(name, name_end) && SDL_strcmp(state, "uploaded") == 0 && r->size
        && SDL_strncmp(r->url, url_start, SDL_strlen(url_start)) == 0 && read_sum(digest, r->sha256);
}

bool release_read(const char *json, const char *name_end, const char *url_start, Release *release) {
    Json j = { json };
    char key[40], tag[24] = "";
    bool found = false;
    if (!take(&j, '{')) return false;
    do {
        read_text(&j, key, sizeof key);
        if (!take(&j, ':')) give_up(&j);
        if (SDL_strcmp(key, "tag_name") == 0) {
            read_value(&j, tag, sizeof tag);
        } else if (SDL_strcmp(key, "assets") == 0 && take(&j, '[')) {
            if (take(&j, ']')) continue;
            do {
                Release r = { 0 };
                if (!read_file(&j, name_end, url_start, &r) || found) continue;
                *release = r;
                found = true;
            } while (take(&j, ','));
            if (!take(&j, ']')) give_up(&j);
        } else {
            skip(&j, 0);
        }
    } while (take(&j, ','));
    int order;
    if (!take(&j, '}') || !found || !version_compare(tag, tag, &order)) return false;
    SDL_strlcpy(release->version, tag + (tag[0] == 'v'), sizeof release->version);
    return true;
}
