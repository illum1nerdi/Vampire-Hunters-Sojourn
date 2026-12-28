/* Reads zip files that are in memory, whatever is wrong with them. Written for this game,
 * from the published formats (PKWARE's APPNOTE and RFC 1951). */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *data;
    size_t size, at;  /* the next entry of its list */
    size_t before;    /* bytes that someone put in front of the zip */
    unsigned left;
} Zip;

typedef struct {
    const char *name; /* not ended by a zero */
    size_t name_length;
    uint32_t size, packed_size, crc, place;
    uint16_t method;
    bool locked;      /* needs a password */
} ZipFile;

typedef enum { ZIP_OK, ZIP_LOCKED, ZIP_UNKNOWN_METHOD, ZIP_DAMAGED } ZipResult;

/* False if this is no zip file, or its end is missing. */
bool zip_open(Zip *zip, const uint8_t *data, size_t size);

/* The next file in it, false after the last. */
bool zip_next(Zip *zip, ZipFile *file);

/* Fills out with file->size bytes, and checks them. */
ZipResult zip_unpack(const Zip *zip, const ZipFile *file, uint8_t *out);
