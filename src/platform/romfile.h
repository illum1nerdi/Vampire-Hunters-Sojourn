/* Finds the player's own ROM file, which the game comes without, and remembers it. Wherever
 * it says .nes file, a zip file with one in it will do. */
#pragma once
#include "game/rom.h"

/* For tests: looks in this folder alone, and remembers there. NULL for the usual places. */
void romfile_at(const char *folder);

/* The given path and nothing else. If that is NULL: the file chosen before, else a .nes file
 * in a folder named rom: here, beside the program, one folder up from it, or in the player's
 * own folder. False if there is none. The error then says what is wrong with the file that
 * is there, or is NULL if nothing is. */
bool romfile_find(Rom *rom, const char *path, const char **error);

/* The file the player chose: a path, or an address that Android hands out. If it is the right
 * one, romfile_find finds it from now on. */
bool romfile_choose(Rom *rom, const char *path, const char **error);

/* Where a player can put the file by hand. To be freed; NULL if there is no such place. */
char *romfile_folder(void);
