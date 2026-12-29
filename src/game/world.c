#include "world.h"

#include <string.h>

/* Most of it is in bank 2, or in the bank that is always there; the blocks are in bank 4. */
enum { BANK_ROOMS = 2, BANK_BLOCKS = 4 };

/* Tables by kind of area. */
enum { AREAS = 0xF7AB, COLORS = 0xF7C5, LOOKS = 0xF7D1, ROOMS = 0xF7FB, TILES = 0xCCE9 };
/* The lists of colors, by number, and the one that all areas have in the middle. */
enum { COLOR_LISTS = 0xC895, COLORS_EVERYWHERE = 0x0A, END_LISTS = 0xFE };

static uint8_t byte_at(const Rom *rom, unsigned address) { return rom_byte(rom, BANK_ROOMS, address); }
static unsigned word_at(const Rom *rom, unsigned address) { return rom_word(rom, BANK_ROOMS, address); }

unsigned world_area(const Rom *rom, int kind, int area) {
    return word_at(rom, word_at(rom, rom_place(rom, AREAS) + (unsigned)kind * 2) + (unsigned)area * 2);
}

uint8_t world_last_section(const Rom *rom, unsigned area) { return byte_at(rom, area + 2); }

uint8_t world_drop(const Rom *rom, unsigned area, int section) { return byte_at(rom, word_at(rom, area) + (section & 0xFFu)); }

uint8_t world_section_byte(const Rom *rom, unsigned area, int section, int at) {
    return byte_at(rom, word_at(rom, area + 9 + (unsigned)section * 2) + (unsigned)at);
}

Room world_room(const Rom *rom, int kind, unsigned area, int section) {
    Room room = { 0 };
    uint8_t number = world_section_byte(rom, area, section, 0);
    if (number == 0xFD || number == 0xFE) {
        room.branch = number;
        number = world_section_byte(rom, area, section, 1);
    }
    const unsigned at = word_at(rom, rom_place(rom, ROOMS) + (unsigned)kind * 2) + (number * 4u & 0xFF);
    const unsigned looks = rom_place(rom, LOOKS) + (unsigned)kind * 4, screens = word_at(rom, at);
    room.width = byte_at(rom, screens);
    room.height = byte_at(rom, screens + 1);
    room.screens = (uint16_t)(screens + 2);
    room.stairs = (uint16_t)word_at(rom, at + 2);
    room.blocks = (uint16_t)word_at(rom, looks);
    room.solids = (uint16_t)word_at(rom, looks + 2);
    return room;
}

void world_break(Room *room, int col, int row) {
    if (room->broken_count == BROKEN_MOST) return;
    room->broken[room->broken_count].col = (uint8_t)(col / 2);
    room->broken[room->broken_count++].row = (uint8_t)(row / 2);
}

uint8_t world_tile(const Rom *rom, const Room *room, int col, int row, int *palette) {
    const int screen = row / SCREEN_ROWS * room->width + col / SCREEN_COLS;
    const int in_col = col % SCREEN_COLS, in_row = row % SCREEN_ROWS;
    const unsigned blocks = word_at(rom, room->screens + (unsigned)screen * 2);
    const uint8_t block = byte_at(rom, blocks + (unsigned)(in_row / 4 * 8 + in_col / 4));
    if (palette) *palette = rom_byte(rom, BANK_BLOCKS, room->blocks + block + 1u) >> ((in_row & 2) * 2 + (in_col & 2)) & 3;
    for (int i = 0; i < room->broken_count; i++)
        if (room->broken[i].col == col / 2 && room->broken[i].row == row / 2) return 0;
    const unsigned tiles = room->blocks + rom_byte(rom, BANK_BLOCKS, room->blocks);
    return rom_byte(rom, BANK_BLOCKS, tiles + block * 16u + (unsigned)((in_row & 3) * 4 + (in_col & 3)));
}

TileClass world_class(const Rom *rom, const Room *room, int col, int row) {
    const uint8_t tile = world_tile(rom, room, col, row, NULL);
    if (tile < byte_at(rom, room->solids)) return TILE_AIR;
    if (tile < byte_at(rom, room->solids + 1u)) return TILE_SWAMP;
    if (tile < byte_at(rom, room->solids + 2u)) return TILE_SOLID_TOO;
    return TILE_SOLID;
}

/* Returns how many colors there are now. */
static int add_colors(const Rom *rom, int number, uint8_t out[32], int count) {
    for (unsigned at = word_at(rom, COLOR_LISTS + (unsigned)number * 2); count < 32; at++) {
        const uint8_t color = rom_byte(rom, BANK_BLOCKS, at);
        if (color >= END_LISTS) break;
        out[count++] = color & 0x3F;
    }
    return count;
}

void world_colors(const Rom *rom, int kind, int area, int section, bool night, uint8_t out[32]) {
    const unsigned areas = word_at(rom, rom_place(rom, COLORS) + (unsigned)kind * 2);
    const unsigned pair = word_at(rom, areas + (unsigned)area * 4 + (night ? 2 : 0)) + (unsigned)section * 2;
    memset(out, 0x0F, 32);
    int count = add_colors(rom, byte_at(rom, pair), out, 0);
    count = add_colors(rom, COLORS_EVERYWHERE, out, count);
    add_colors(rom, byte_at(rom, pair + 1), out, count);
}

Tiles world_tiles(const Rom *rom, int kind, int area) {
    enum { INSIDE_MANSIONS = 6, TILES_INSIDE = 0x0A, SIZE = 0x1000 };
    const unsigned at = rom_place(rom, TILES) + (unsigned)kind * 2;
    const int sprites = kind == KIND_MANSION && area == INSIDE_MANSIONS ? TILES_INSIDE : byte_at(rom, at + 1);
    return (Tiles){ rom->chr + byte_at(rom, at) * SIZE, rom->chr + sprites * SIZE };
}
