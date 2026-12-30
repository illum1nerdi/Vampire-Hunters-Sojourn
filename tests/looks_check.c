/* Checks the enemies' looks: outlines stay, only the look's own colors show, every place's colors have shades,
 * the original look is the original's, and the painting is the approved one, by a checksum of all of it.
 *
 * usage: looks_check ROM [FILE]     writes every painted figure: figure, blink, look, place, palettes, then its picture, 16 bits a dot */
#include <stdio.h>
#include <string.h>

#include "game/looks.h"
#include "platform/romfile.h"

enum { X = 128, Y = 120, NUMBERS = VIEW_W * VIEW_H };
/* Of all that is added up below, as it was when it matched the approved mockups. */
static const uint32_t APPROVED = 0x9EF2C935, APPROVED_SNES = 0x1706119D;

static Rom rom;
static int bad;

static void check(bool good, const char *what, Place at, int figure, int look) {
    if (!good && bad++ < 10) printf("BAD: %s (kind %d, area %d, section %d, figure %02X, look %d)\n", what, at.kind, at.area, at.section, figure, look);
}

static uint32_t sum = 2166136261u, snes_sum = 2166136261u;
static void add(const Picture *p, int look) {
    uint32_t *to = look == LOOK_SNES ? &snes_sum : &sum;
    for (int i = 0; i < NUMBERS; i++) *to = (*to ^ p->dot[i / VIEW_W][i % VIEW_W]) * 16777619u;
}

/* The SNES's sprites have 15 colors for each palette, and here as many palettes as the original gives the figure. */
static bool fits_snes(const Picture *p, uint8_t figure, int blink) {
    static Dot seen[NUMBERS];
    FigurePart part[FIGURE_MOST];
    bool palette[4] = { false };
    int most = 0, n = 0;
    for (int i = figure_parts(&rom, figure, blink, part) - 1; i >= 0; i--) palette[part[i].flags & 3] = true;
    for (int i = 0; i < 4; i++) most += palette[i] * 15;
    for (int i = 0; i < NUMBERS; i++) {
        const Dot dot = p->dot[i / VIEW_W][i % VIEW_W];
        int j = 0;
        while (j < n && seen[j] != dot) j++;
        if (dot == 0xFF || j < n) continue;
        if (!(dot & SNES_COLOR)) return false;
        seen[n++] = dot;
    }
    return n <= most;
}

int main(int argc, char **argv) {
    static const uint8_t AREAS[KIND_CASTLE + 1] = { 24, 11, 10, 5, 4, 1 };
    static uint8_t seen_colors[256][33];
    static Picture before, after, turned;
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    FILE *file = argc > 2 ? fopen(argv[2], "wb") : NULL;
    int palettes = 0, painted = 0;
    for (int kind = 0; kind <= KIND_CASTLE; kind++)
        for (int area = kind == KIND_MANSION ? 6 : 0; area < AREAS[kind]; area++) {
            const int last = world_last_section(&rom, world_area(&rom, kind, area));
            for (int night = 0; night < 2; night++)
                for (int section = 0; section <= last; section++) {
                    const Place at = { (uint8_t)kind, (uint8_t)area, (uint8_t)section, night };
                    const Tiles tiles = world_tiles(&rom, kind, area);
                    uint8_t colors[32], key[33];
                    world_colors(&rom, kind, area, section, night, colors);
                    /* The same colors and tiles give the same pictures. */
                    memcpy(key, colors + 16, 16);
                    memcpy(key + 16, &tiles, sizeof tiles);
                    key[32] = kind == KIND_TOWN || (kind == KIND_WOODS && (area == 6 || area == 7) && section < 2);
                    if (kind == KIND_MANSION && area == 9 && section == 2) key[32] = 2; /* Death's */
                    bool known = false;
                    for (int i = 0; i < palettes; i++) known |= !memcmp(seen_colors[i], key, sizeof key);
                    if (known) continue;
                    if (palettes < 256) memcpy(seen_colors[palettes++], key, sizeof key);
                    for (int figure = 1; figure < 256; figure++) {
                        if (!look_has((uint8_t)figure)) continue;
                        for (int blink = 0; blink < 4; blink++) {
                            picture_clear(&before, 0xFF);
                            picture_figure(&before, &rom, tiles, colors, (uint8_t)figure, false, blink, X, Y);
                            picture_clear(&after, 0xFF);
                            look_figure(&after, &rom, tiles, colors, at, LOOK_ORIGINAL, (uint8_t)figure, false, blink, X, Y);
                            check(!memcmp(&before, &after, sizeof before), "the original look isn't the original's", at, figure, 0);
                            for (int look = LOOK_TRUE; look < LOOK_COUNT; look++, painted++) {
                                uint8_t own[16] = { 0 };
                                check(look == LOOK_SNES || look_colors(colors, at, look, own), "a color without shades", at, figure, look);
                                picture_clear(&after, 0xFF);
                                picture_clear(&turned, 0xFF);
                                look_figure(&after, &rom, tiles, colors, at, look, (uint8_t)figure, false, blink, X, Y);
                                look_figure(&turned, &rom, tiles, colors, at, look, (uint8_t)figure, true, blink, X, Y);
                                bool outline = true, mirror = true, allowed = true;
                                for (int y = 0; y < VIEW_H; y++)
                                    for (int x = 0; x < VIEW_W; x++) {
                                        const Dot dot = after.dot[y][x];
                                        outline &= (dot == 0xFF) == (before.dot[y][x] == 0xFF);
                                        mirror &= dot == turned.dot[y][VIEW_W - 1 - x];
                                        bool in = dot == 0xFF || look == LOOK_SNES;
                                        for (int i = 1; i < 16; i++) in |= i % 4 && own[i] == dot;
                                        allowed &= in;
                                    }
                                check(outline, "another outline", at, figure, look);
                                check(mirror, "not the same when it turns", at, figure, look);
                                check(allowed && (look != LOOK_SNES || fits_snes(&after, (uint8_t)figure, blink)), "a color that the look doesn't have", at, figure, look);
                                add(&after, look);
                                if (file) {
                                    const uint8_t head[8] = { (uint8_t)figure, (uint8_t)blink, (uint8_t)look, at.kind, at.area, at.section, at.night, 0 };
                                    fwrite(head, 1, sizeof head, file);
                                    fwrite(colors + 16, 1, 16, file);
                                    for (int y = Y - 64; y < Y + 64; y++) fwrite(after.dot[y] + X - 64, sizeof(Dot), 128, file);
                                }
                                /* At every edge it must wrap as the original does. */
                                for (int edge = 0; edge < 4 && !blink; edge++) {
                                    const int x = edge == 0 ? 3 : edge == 1 ? 250 : X, y = edge == 2 ? 4 : edge == 3 ? 236 : Y;
                                    picture_clear(&after, 0xFF);
                                    picture_clear(&turned, 0xFF);
                                    picture_figure(&after, &rom, tiles, colors, (uint8_t)figure, edge & 1, 0, x, y);
                                    look_figure(&turned, &rom, tiles, colors, at, look, (uint8_t)figure, edge & 1, 0, x, y);
                                    bool same = true;
                                    for (int i = 0; i < VIEW_W * VIEW_H; i++) same &= (after.dot[i / VIEW_W][i % VIEW_W] == 0xFF) == (turned.dot[i / VIEW_W][i % VIEW_W] == 0xFF);
                                    check(same, "another outline at the edge", at, figure, look);
                                }
                            }
                        }
                    }
                }
        }
    if (file) fclose(file);
    if (sum != APPROVED) printf("BAD: the painting is not the approved one: %08X\n", (unsigned)sum), bad++;
    if (snes_sum != APPROVED_SNES) printf("BAD: the painting in the SNES's colors is not the approved one: %08X\n", (unsigned)snes_sum), bad++;
    printf("%d figures painted in %d sets of colors, checksums %08X and %08X, %d bad\n", painted, palettes, (unsigned)sum, (unsigned)snes_sum, bad);
    return bad > 0;
}
