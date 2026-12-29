/* Reads a disk's image, a .fds file or a zip with one in it, and the Disk System's start program. */
#pragma once
#include "nes/disk.h"

/* False if a file isn't there or isn't what it should be; the error then says so. Both files are only read. */
bool diskfile_load(Disk *disk, const char *image, const char *bios, const char **error);
