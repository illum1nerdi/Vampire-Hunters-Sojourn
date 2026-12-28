/* Where the game keeps what it writes: the save, and anything else it remembers. */
#pragma once
#include <stdbool.h>
#include <stddef.h>

/* With its last slash; to be freed with SDL_free. NULL if there is no place for it.
 * RecompLauncher names a folder of its own, which it backs up and moves with the game;
 * without it, the player's usual folder. */
char *data_folder(void);

/* Writes the file beside the old one, waits until the disk has it, and only then puts it in
 * the old one's place. So there is always a whole file, even if the power fails at once. */
bool replace_file(const char *path, const void *data, size_t size);
