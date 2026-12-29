/* The rooms, read from the ROM as they are needed. */
#pragma once
#include "rom.h"

/* A screen is 32 by 28 tiles of 8 by 8 dots. The scene starts some lines down in the picture. */
enum { SCREEN_ROWS = 28, SCREEN_COLS = 32, SCREEN_WIDTH = 256, SCREEN_HEIGHT = 224, SCENE_TOP = 13 };
/* So many dots across make 16:9, as each is 8/7 as wide as tall. */
enum { WIDE_WIDTH = 372 };

enum { KIND_TOWN, KIND_MANSION, KIND_WOODS, KIND_MARSH, KIND_LATER_WOODS, KIND_CASTLE };

enum { BROKEN_MOST = 10 };

/* Where a room's parts are in the ROM. */
typedef struct {
    uint8_t width, height; /* in screens */
    uint8_t branch;        /* 0, or the kind of way up or down it has, as in the ROM */
    uint16_t screens, stairs, blocks, solids;
    struct { uint8_t col, row; } broken[BROKEN_MOST]; /* blocks of two by two tiles that are gone; counted in blocks */
    uint8_t broken_count;
} Room;

/* Breaks the block at a tile. The original forgets it when the room is loaded again. */
void world_break(Room *room, int col, int row);

/* What is at a place, as the original tells tiles apart. A swamp is a door in a town. */
typedef enum { TILE_AIR, TILE_SOLID, TILE_SOLID_TOO, TILE_SWAMP } TileClass;

/* An area's record in the ROM: its exits and sections. */
unsigned world_area(const Rom *rom, int kind, int area);
uint8_t world_last_section(const Rom *rom, unsigned area);

/* How many screens further down the next section's picture is. */
uint8_t world_drop(const Rom *rom, unsigned area, int section);

/* What the original has for a section: a byte of its record. */
uint8_t world_section_byte(const Rom *rom, unsigned area, int section, int at);

Room world_room(const Rom *rom, int kind, unsigned area, int section);

/* The tile at a place in the room, and which of the scene's four palettes it uses. The rows
 * go on below the room, as they do in the original, where they show a little. */
uint8_t world_tile(const Rom *rom, const Room *room, int col, int row, int *palette);
TileClass world_class(const Rom *rom, const Room *room, int col, int row);

/* The scene's colors, then those of the sprites, by day or by night. */
void world_colors(const Rom *rom, int kind, int area, int section, bool night, uint8_t out[32]);

/* The 4 KB of tiles for the scene, and for the sprites. */
typedef struct { const uint8_t *scene, *sprites; } Tiles;
Tiles world_tiles(const Rom *rom, int kind, int area);
