/* Checks the painted scenes: eight palettes of 15 colors and black for a room and one of them for each tile in all
 * of the water's pictures, the original's colors marked for what flashes, only the unused mansion without paint, and
 * the painting is the approved one, by its average colors. Then what moves in them: every part of the picture is the
 * same however the view lies, nothing moves while the time stands still, and each kind of place moves or doesn't.
 * At last how it is painted: ahead in small steps, it is ready before the next room shows, and when a block breaks
 * only what is around it changes, to much the same as if all were painted anew.
 *
 * usage: scenery_check ROM [FILE]     writes every room: six numbers (kind, area, section, night, width, height), dots */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game/weather.h"
#include "platform/romfile.h"

enum { TILE = 8, UNUSED = 5 };
/* The average red, green and blue by day and by night, in 32 steps, as they were when 21 places matched the mockups. */
static const double APPROVED[2][3] = { { 5.824, 5.400, 7.286 }, { 3.409, 3.368, 7.458 } }, NEAR_ENOUGH = .05;

static Rom rom;
static int bad;

static void check(bool good, const char *what, const Scenery *s) {
    if (!good && bad++ < 10) printf("BAD: %s (kind %d, area %d, section %d, night %d)\n", what, s->kind, s->area, s->section, s->night);
}

static bool one_palette(const Scenery *s, int left, int top) {
    for (int p = 0; p < PALETTES; p++) {
        bool fits = true;
        for (int i = 0; fits && i < WATER_FRAMES * TILE * TILE; i++) {
            const Dot dot = s->frame[i / (TILE * TILE)][(top + i / TILE % TILE) * s->w + left + i % TILE];
            fits = dot == SNES_COLOR;
            for (int c = 0; !fits && c < PALETTE_COLORS; c++) fits = dot == s->palettes[p][c];
        }
        if (fits) return true;
    }
    return false;
}

static void check_paint(const Scenery *s, const Room *room, double sum[3]) {
    check(s->w == room->width * SCREEN_WIDTH && s->h == room->height * SCREEN_HEIGHT + TILE, "another size", s);
    const Tiles tiles = world_tiles(&rom, s->kind, s->area);
    for (int y = 0; y < s->h; y += TILE)
        for (int x = 0; x < s->w; x += TILE) {
            check(one_palette(s, x, y), "a tile with more than one palette", s);
            int slot;
            const uint8_t *tile = tiles.scene + world_tile(&rom, room, x / TILE, y / TILE, &slot) * 16;
            for (int i = 0; i < TILE * TILE; i++) {
                const int bit = 7 - i % TILE, value = (tile[i / TILE] >> bit & 1) | (tile[i / TILE + 8] >> bit & 1) << 1;
                check(s->value[(y + i / TILE) * s->w + x + i % TILE] == value, "marked wrongly for flashes", s);
            }
        }
    for (int i = 0; i < s->w * s->h; i++)
        for (int c = 0; c < 3; c++) sum[c] += s->frame[0][i] >> (10 - 5 * c) & 31;
}

/* All that moves, the fog last. */
static void draw_weather(const Scenery *s, uint32_t steps, int left, int top, Picture *out) {
    weather_draw(s, steps, true, left, top, out);
    weather_draw_fog(s, steps, 8, left, top, out);
}

/* Returns how many dots of the views changed in the time. */
static int check_weather(const Scenery *s, double *longest) {
    enum { STEPS = 5000, LATER = 40, ASIDE = 91, UP = 6 };
    static Picture still, first, again, later, aside;
    int moved = 0;
    for (int top = -13; top < s->h - SCREEN_HEIGHT / 2; top += SCREEN_HEIGHT)
        for (int left = 0; left < s->w; left += SCREEN_WIDTH) {
            Picture *const all[5] = { &still, &first, &again, &later, &aside };
            for (int i = 0; i < 5; i++) picture_clear(all[i], BLACK);
            weather_draw(s, STEPS, false, left, top, &still);
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < VIEW_W; x++)
                    if (top + y >= 0 && top + y < s->h && left + x < s->w) check(still.dot[y][x] == s->frame[0][(top + y) * s->w + left + x], "moves though it should not", s);
            const clock_t from = clock();
            draw_weather(s, STEPS, left, top, &first);
            const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
            if (took > *longest) *longest = took;
            draw_weather(s, STEPS, left, top, &again);
            check(!memcmp(&first, &again, sizeof first), "moves while the time stands still", s);
            draw_weather(s, STEPS + LATER, left, top, &later);
            draw_weather(s, STEPS, left - ASIDE, top - UP, &aside);
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < VIEW_W; x++) {
                    moved += first.dot[y][x] != later.dot[y][x];
                    if (y + UP < VIEW_H && x + ASIDE < VIEW_W) check(aside.dot[y + UP][x + ASIDE] == first.dot[y][x], "looks different in another view", s);
                }
        }
    return moved;
}

/* Rooms in mansions, the church and daylight in the towns are still, but for water. Fog drifts at the five mansions' gates. */
static bool stands_still(const Scenery *s) {
    for (int i = 0; i < s->rows * s->cols; i++)
        if (s->is[i] & IS_WATER) return false;
    return (s->kind == KIND_MANSION && (s->area >= 5 || s->section)) || (s->kind == KIND_TOWN && !s->lamps) || (s->kind == KIND_CASTLE && s->section) || (s->kind == KIND_LATER_WOODS && s->area == 1 && !s->section);
}

/* Paints a place in steps, as while the picture is black. Returns how many it took. */
static int check_ahead(const Room *room, int kind, int area, int section, bool night, double *longest) {
    enum { BLACK_STEPS = 32 };
    int steps = 0;
    for (; steps < BLACK_STEPS * 2; steps++) {
        const clock_t from = clock();
        scenery_ahead(&rom, room, kind, area, section, night);
        const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
        if (took > *longest) *longest = took;
        if (scenery_waits(&rom, room, kind, area, section, night)) break;
    }
    if (steps >= BLACK_STEPS) printf("BAD: not ready in time (kind %d, area %d, section %d, night %d)\n", kind, area, section, night), bad++;
    return steps + 1;
}

static double apart(Dot a, Dot b) {
    int sum = 0;
    for (int i = 0; i < 15; i += 5) sum += abs((a >> i & 31) - (b >> i & 31));
    return sum / 3.;
}

/* Breaks a block in the middle of the room and compares what is mended with a painting of the broken room. */
static void check_mending(const Room *room, int kind, int area, int section) {
    enum { FAR = 64 };
    static Dot before[1024 * 912], mended[1024 * 912];
    const Scenery *s = scenery_paint(&rom, room, kind, area, section, false);
    int col = -1, row = -1;
    for (int i = s->rows / 2 & ~1; col < 0 && i < s->rows - 2; i += 2)
        for (int j = s->cols / 2 & ~1; col < 0 && j < s->cols; j += 2)
            if (s->is[i * s->cols + j] & IS_BLOCK) col = j, row = i;
    if (col < 0) return;
    const size_t size = (size_t)(s->w * s->h) * sizeof(Dot);
    memcpy(before, s->frame[0], size);
    Room broken = *room;
    world_break(&broken, col, row);
    s = scenery_paint(&rom, &broken, kind, area, section, false);
    memcpy(mended, s->frame[0], size);
    int changed = 0;
    for (int y = 0; y < s->h; y += TILE)
        for (int x = 0; x < s->w; x += TILE) check(one_palette(s, x, y), "a mended tile with more than one palette", s);
    for (int i = 0; i < s->w * s->h; i++) {
        const int x = i % s->w - col * TILE, y = i / s->w - row * TILE;
        const bool differs = before[i] != mended[i];
        changed += differs;
        check(!differs || (x > -FAR && x < FAR && y > -FAR && y < FAR), "a broken block changes what is far away", s);
    }
    check(changed > 0, "a broken block changes nothing", s);
    /* Two other paintings, so that this one is forgotten. */
    const Room other = world_room(&rom, KIND_TOWN, world_area(&rom, KIND_TOWN, 0), 0);
    scenery_paint(&rom, &other, KIND_TOWN, 0, 0, false), scenery_paint(&rom, &other, KIND_TOWN, 0, 0, true);
    s = scenery_paint(&rom, &broken, kind, area, section, false);
    double off = 0;
    for (int i = 0; i < s->w * s->h; i++) off += apart(s->frame[0][i], mended[i]);
    check(off / (s->w * s->h) < .5, "a mended room looks different", s);
}

int main(int argc, char **argv) {
    static const uint8_t AREAS[KIND_CASTLE + 1] = { 24, 11, 10, 5, 4, 1 };
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    FILE *file = argc > 2 ? fopen(argv[2], "wb") : NULL;
    double sum[2][3] = { { 0 } }, dots[2] = { 0 }, longest = 0, longest_view = 0, off = 0;
    int painted = 0, most_steps = 0;
    double longest_step = 0;
    for (int kind = 0; kind <= KIND_CASTLE; kind++)
        for (int area = 0; area < AREAS[kind]; area++) {
            const unsigned record = world_area(&rom, kind, area);
            const bool unused = kind == KIND_MANSION && area == UNUSED;
            for (int section = 0; section <= (unused ? 0 : world_last_section(&rom, record)); section++)
                for (int night = 0; night < 2; night++) {
                    const Room room = world_room(&rom, kind, record, section);
                    if (!unused) {
                        const int steps = check_ahead(&room, kind, area, section, night, &longest_step);
                        if (steps > most_steps) most_steps = steps;
                    }
                    const clock_t from = clock();
                    const Scenery *s = scenery_paint(&rom, &room, kind, area, section, night);
                    const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
                    if (took > longest) longest = took;
                    if (!s != unused) printf("BAD: wrongly painted or left out (kind %d, area %d, section %d, night %d)\n", kind, area, section, night), bad++;
                    if (!s) continue;
                    painted++, dots[night] += s->w * s->h;
                    if (s->off > off) off = s->off;
                    check(s->off >= 0 && s->off < 1.5, "too far from what was painted", s);
                    check_paint(s, &room, sum[night]);
                    const int moved = check_weather(s, &longest_view);
                    check(stands_still(s) ? !moved : moved > 0, moved ? "moves" : "nothing moves", s);
                    if (!night) check_mending(&room, kind, area, section);
                    if (file) {
                        s = scenery_paint(&rom, &room, kind, area, section, night);
                        const int32_t head[6] = { kind, area, section, night, s->w, s->h };
                        fwrite(head, 1, sizeof head, file);
                        fwrite(s->frame[0], sizeof(Dot), (size_t)(s->w * s->h), file);
                    }
                }
        }
    if (file) fclose(file);
    for (int night = 0; night < 2; night++) {
        bool same = true;
        for (int c = 0; c < 3; c++) sum[night][c] /= dots[night], same &= fabs(sum[night][c] - APPROVED[night][c]) < NEAR_ENOUGH;
        if (!same) printf("BAD: the painting by %s is not the approved one: %.3f, %.3f, %.3f\n", night ? "night" : "day", sum[night][0], sum[night][1], sum[night][2]), bad++;
    }
    printf("%d rooms painted in %d steps at most, %.0f ms for the longest, then %.0f ms at most to show it, %.2f of 32 steps off for the palettes; %.1f ms at most for a view; %d bad\n", painted, most_steps, longest_step * 1000, longest * 1000, off, longest_view * 1000, bad);
    return bad > 0;
}
