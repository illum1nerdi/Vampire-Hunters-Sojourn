#include "diskfile.h"

#include <stdio.h>
#include <string.h>

#include "platform/zip.h"

enum { ROOM = 16 + SIDE_SIZE * MOST_SIDES + 1 };

static size_t read_file(const char *path, uint8_t *to, size_t room) {
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    const size_t size = fread(to, 1, room, file);
    fclose(file);
    return size;
}

/* The first .fds file in the zip. */
static size_t unzip(const uint8_t *data, size_t size, uint8_t *to) {
    Zip zip;
    ZipFile file;
    if (!zip_open(&zip, data, size)) return 0;
    while (zip_next(&zip, &file)) {
        const char *end = file.name + file.name_length - 4;
        if (file.name_length < 4 || (memcmp(end, ".fds", 4) != 0 && memcmp(end, ".FDS", 4) != 0) || file.size > ROOM) continue;
        return zip_unpack(&zip, &file, to) == ZIP_OK ? file.size : 0;
    }
    return 0;
}

bool diskfile_load(Disk *disk, const char *image, const char *bios, const char **error) {
    static uint8_t data[ROOM], inside[ROOM], start[BIOS_SIZE + 1];
    size_t size = read_file(image, data, sizeof data);
    const size_t start_size = read_file(bios, start, sizeof start);
    const bool zipped = size > 4 && memcmp(data, "PK\3\4", 4) == 0;
    if (zipped) size = unzip(data, size, inside);
    *error = !size ? "There is no disk image at this path." : start_size != BIOS_SIZE ? "The Disk System's start program should be a file of 8192 bytes." : NULL;
    if (*error) return false;
    if (disk_make(disk, zipped ? inside : data, size, start, start_size)) return true;
    *error = "This is no image of a Famicom disk.";
    return false;
}
