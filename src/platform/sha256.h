/* The SHA-256 checksum of a file (FIPS 180-4), which GitHub names for each file of a release. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SHA256_SIZE = 32 };

typedef struct {
    uint32_t state[8];
    uint64_t size;
    uint8_t block[64];
} Sha256;

void sha256_begin(Sha256 *sum);
void sha256_add(Sha256 *sum, const void *data, size_t size);
void sha256_end(Sha256 *sum, uint8_t out[SHA256_SIZE]);
