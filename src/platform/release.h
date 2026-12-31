/* What GitHub says about the latest release: its version, and the file for this system. */
#pragma once
#include "sha256.h"

typedef struct {
    char version[24]; /* without the v */
    char url[512];
    uint32_t size;
    uint8_t sha256[SHA256_SIZE];
} Release;

/* Below, at or above zero as a is older than b, the same or newer; parts that are not there are
 * zero, so 0.2 is newer than 0.1.1. False if one of them is no version. */
bool version_compare(const char *a, const char *b, int *order);

/* Reads GitHub's answer, which ends with a zero. Takes the file whose name ends in the given
 * way, if it lies below the given address and is whole. False if anything is missing or odd. */
bool release_read(const char *json, const char *name_end, const char *url_start, Release *release);
