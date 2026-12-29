/* Checks the painted scenes: four palettes of three colors and black for a room and one of them for each
 * tile, the original's colors marked for what flashes, only the unused mansion without paint, and the
 * painting is the approved one, by a checksum of all of it.
 *
 * usage: scenery_check ROM [FILE]     writes every room: six numbers (kind, area, section, night, width, height), palettes, dots */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "game/scenery.h"
#include "platform/romfile.h"

enum { TILE = 8, UNUSED = 5 };
/* Of all that is added up below, as it was when the ten places of the mockups matched them. */
static const uint32_t APPROVED = 0x1E7C97A4;

static Rom rom;
static int bad;

static void check(bool good, const char *what, int kind, int area, int section, int night) {
    if (!good && bad++ < 10) printf("BAD: %s (kind %d, area %d, section %d, night %d)\n", what, kind, area, section, night);
}

static bool one_palette(const Scenery *s, int left, int top) {
    for (int p = 0; p < 4; p++) {
        bool fits = true;
        for (int i = 0; fits && i < TILE * TILE; i++) {
            const uint8_t color = s->dots[(top + i / TILE) * s->w + left + i % TILE] & 0x3F;
            fits = color == BLACK || memchr(s->palettes[p], color, 3);
        }
        if (fits) return true;
    }
    return false;
}

int main(int argc, char **argv) {
    static const uint8_t AREAS[KIND_CASTLE + 1] = { 24, 11, 10, 5, 4, 1 };
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    FILE *file = argc > 2 ? fopen(argv[2], "wb") : NULL;
    uint32_t sum = 2166136261u;
    int painted = 0;
    double longest = 0;
    for (int kind = 0; kind <= KIND_CASTLE; kind++)
        for (int area = 0; area < AREAS[kind]; area++) {
            const unsigned record = world_area(&rom, kind, area);
            const bool unused = kind == KIND_MANSION && area == UNUSED;
            for (int section = 0; section <= (unused ? 0 : world_last_section(&rom, record)); section++)
                for (int night = 0; night < 2; night++) {
                    const Room room = world_room(&rom, kind, record, section);
                    Scenery s;
                    const clock_t from = clock();
                    const bool has = scenery_paint(&rom, &room, kind, area, section, night, &s);
                    const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
                    if (took > longest) longest = took;
                    check(has != unused, "wrongly painted or left out", kind, area, section, night);
                    if (!has) continue;
                    painted++;
                    check(s.w == room.width * SCREEN_WIDTH && s.h == room.height * SCREEN_HEIGHT + TILE, "another size", kind, area, section, night);
                    const Tiles tiles = world_tiles(&rom, kind, area);
                    for (int y = 0; y < s.h; y += TILE)
                        for (int x = 0; x < s.w; x += TILE) {
                            check(one_palette(&s, x, y), "a tile with more than one palette", kind, area, section, night);
                            int slot;
                            const uint8_t *tile = tiles.scene + world_tile(&rom, &room, x / TILE, y / TILE, &slot) * 16;
                            for (int i = 0; i < TILE * TILE; i++) {
                                const int bit = 7 - i % TILE, value = (tile[i / TILE] >> bit & 1) | (tile[i / TILE + 8] >> bit & 1) << 1;
                                check(s.dots[(y + i / TILE) * s.w + x + i % TILE] >> 6 == value, "marked wrongly for flashes", kind, area, section, night);
                            }
                        }
                    for (int i = 0; i < s.w * s.h; i++) sum = (sum ^ s.dots[i]) * 16777619u;
                    if (file) {
                        const int32_t head[6] = { kind, area, section, night, s.w, s.h };
                        fwrite(head, 1, sizeof head, file);
                        fwrite(s.palettes, 1, 12, file);
                        fwrite(s.dots, 1, (size_t)(s.w * s.h), file);
                    }
                }
        }
    if (file) fclose(file);
    if (sum != APPROVED) printf("BAD: the painting is not the approved one: %08X\n", (unsigned)sum), bad++;
    printf("%d rooms painted, %.0f ms at most, checksum %08X, %d bad\n", painted, longest * 1000, (unsigned)sum, bad);
    return bad > 0;
}
