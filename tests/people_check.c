/* Checks the painting of Simon, the people, his weapons and what lies around: outlines stay, nobody needs more than the 15 colors of
 * an SNES palette, all others are left alone, and the painting is the approved one, by a checksum of all of it.
 *
 * usage: people_check ROM [FILE]     writes every figure of the first town and the river: figure, blink, place, then its picture
 * of 128 by 128 dots, two bytes each */
#include <stdio.h>
#include <string.h>

#include "game/items.h"
#include "game/people.h"
#include "platform/romfile.h"

enum { X = 128, Y = 120, NOTHING = 0xFF, KNIFE = 0xAD, RIVER = 6 };
/* Of all that is added up below, as it was when it matched the approved mockups. */
static const uint32_t APPROVED = 0x44979EA9, APPROVED_ITEMS = 0x8A8ED585;

static Rom rom;
static int bad;

static void check(bool good, const char *what, int kind, int area, int figure, int blink) {
    if (!good && bad++ < 10) printf("BAD: %s (kind %d, area %d, figure %02X, blink %d)\n", what, kind, area, figure, blink);
}

static bool same_outline(const Picture *a, const Picture *b) {
    for (int i = 0; i < VIEW_W * VIEW_H; i++)
        if ((a->dot[i / VIEW_W][i % VIEW_W] == NOTHING) != (b->dot[i / VIEW_W][i % VIEW_W] == NOTHING)) return false;
    return true;
}

/* An SNES palette has 15 colors besides the see-through one. No NES color may be left. */
static bool one_palette(const Picture *p) {
    enum { MOST = 15 };
    Dot seen[MOST];
    int n = 0;
    for (int i = 0; i < VIEW_W * VIEW_H; i++) {
        const Dot dot = p->dot[i / VIEW_W][i % VIEW_W];
        if (dot == NOTHING) continue;
        int at = 0;
        while (at < n && seen[at] != dot) at++;
        if (at < n) continue;
        if (n == MOST || !(dot & SNES_COLOR)) return false;
        seen[n++] = dot;
    }
    return true;
}

/* The same for hearts, blocks and the like, whose colors are the place's. The light stays when they turn. */
static int items(uint32_t *sum) {
    static const uint8_t AREAS[KIND_CASTLE + 1] = { 24, 11, 10, 5, 4, 1 };
    static Picture before, after;
    int painted = 0;
    for (int kind = 0; kind <= KIND_CASTLE; kind++)
        for (int area = kind == KIND_MANSION ? 6 : 0; area < AREAS[kind]; area++)
            for (int each = 0; each < 256 * 4 * 2 * 5; each++) {
                const int figure = each & 255, blink = each >> 8 & 3, edge = each / (256 * 4 * 2);
                const bool right = each >> 10 & 1;
                if (people_has((uint8_t)figure) || people_has_weapon((uint8_t)figure)) continue;
                const Tiles tiles = world_tiles(&rom, kind, area);
                uint8_t colors[32];
                world_colors(&rom, kind, area, 0, false, colors);
                const int x = edge == 1 ? 3 : edge == 2 ? 250 : X, y = edge == 3 ? 4 : edge == 4 ? 236 : Y;
                picture_clear(&after, NOTHING);
                const bool drawn = items_figure(&after, &rom, tiles, colors, (uint8_t)figure, right, blink, x, y);
                check(drawn == items_has((uint8_t)figure), "an item wrongly drawn or left out", kind, area, figure, blink);
                if (!drawn) continue;
                painted++;
                picture_clear(&before, NOTHING);
                picture_figure(&before, &rom, tiles, colors, (uint8_t)figure, right, blink, x, y);
                check(same_outline(&before, &after), "an item has another outline", kind, area, figure, blink);
                check(one_palette(&after), "an item has more than one palette", kind, area, figure, blink);
                for (int i = 0; i < VIEW_W * VIEW_H; i++) *sum = (*sum ^ after.dot[i / VIEW_W][i % VIEW_W]) * 16777619u;
            }
    return painted;
}

int main(int argc, char **argv) {
    static const uint8_t AREAS[KIND_CASTLE + 1] = { 24, 11, 10, 5, 4, 1 };
    static Picture before, after, turned;
    const char *error = NULL;
    if (!romfile_find(&rom, argc > 1 ? argv[1] : NULL, &error)) return printf("%s\n", error ? error : "no ROM found"), 2;
    FILE *file = argc > 2 ? fopen(argv[2], "wb") : NULL;
    uint32_t sum = 2166136261u;
    int painted = 0;
    for (int kind = 0; kind <= KIND_CASTLE; kind++)
        for (int area = kind == KIND_MANSION ? 6 : 0; area < AREAS[kind]; area++)
            for (int night = 0; night < 2; night++) {
                const Tiles tiles = world_tiles(&rom, kind, area);
                uint8_t colors[32];
                world_colors(&rom, kind, area, 0, night, colors);
                for (int figure = 0; figure < 256; figure++)
                    for (int blink = 0; blink < 12; blink++) {
                        const bool weapon = people_has_weapon((uint8_t)figure);
                        if (blink > 3 && (figure != KNIFE || (blink < PEOPLE_GOLD && blink != (PEOPLE_SILVER | 1)))) continue;
                        picture_clear(&after, NOTHING);
                        const bool drawn = people_figure(&after, &rom, tiles, (uint8_t)figure, false, blink, X, Y);
                        check(drawn == (people_has((uint8_t)figure) || weapon), "wrongly drawn or left out", kind, area, figure, blink);
                        if (!drawn) continue;
                        painted++;
                        picture_clear(&before, NOTHING);
                        picture_figure(&before, &rom, tiles, colors, (uint8_t)figure, false, blink & 3, X, Y);
                        check(same_outline(&before, &after), "another outline", kind, area, figure, blink);
                        check(one_palette(&after), "more than one palette", kind, area, figure, blink);
                        for (int i = 0; i < VIEW_W * VIEW_H; i++) sum = (sum ^ after.dot[i / VIEW_W][i % VIEW_W]) * 16777619u;
                        picture_clear(&turned, NOTHING);
                        people_figure(&turned, &rom, tiles, (uint8_t)figure, true, blink, X, Y);
                        bool mirror = true;
                        for (int y = 0; y < VIEW_H; y++)
                            for (int x = 0; x < VIEW_W; x++) mirror &= after.dot[y][x] == turned.dot[y][VIEW_W - 1 - x];
                        check(mirror, "not the same when it turns", kind, area, figure, blink);
                        if (file && !night && ((kind == KIND_TOWN && !area) || (kind == KIND_WOODS && area == RIVER))) {
                            const uint8_t head[4] = { (uint8_t)figure, (uint8_t)blink, (uint8_t)kind, (uint8_t)area };
                            fwrite(head, 1, sizeof head, file);
                            for (int y = Y - 64; y < Y + 64; y++) fwrite(after.dot[y] + X - 64, sizeof(Dot), 128, file);
                        }
                        /* At every edge it must wrap as the original does. */
                        for (int edge = 0; edge < 4; edge++) {
                            const int x = edge == 0 ? 3 : edge == 1 ? 250 : X, y = edge == 2 ? 4 : edge == 3 ? 236 : Y;
                            picture_clear(&before, NOTHING);
                            picture_clear(&turned, NOTHING);
                            picture_figure(&before, &rom, tiles, colors, (uint8_t)figure, edge & 1, blink & 3, x, y);
                            people_figure(&turned, &rom, tiles, (uint8_t)figure, edge & 1, blink, x, y);
                            check(same_outline(&before, &turned), "another outline at the edge", kind, area, figure, blink);
                        }
                    }
            }
    if (file) fclose(file);
    if (sum != APPROVED) printf("BAD: the painting is not the approved one: %08X\n", (unsigned)sum), bad++;
    uint32_t sum_items = 2166136261u;
    const int count = items(&sum_items);
    if (sum_items != APPROVED_ITEMS) printf("BAD: the items are not the approved ones: %08X\n", (unsigned)sum_items), bad++;
    printf("%d figures painted, checksum %08X, and %d items, %08X, %d bad\n", painted, (unsigned)sum, count, (unsigned)sum_items, bad);
    return bad > 0;
}
