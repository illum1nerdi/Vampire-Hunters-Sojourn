#include "rom.h"

#include <string.h>

/* CRC-32 of everything after the header. */
static const struct { uint32_t crc; const char *release; bool pal; } RELEASES[] = {
    { 0xC471E42D, "usa", false },
    { 0xD6F7383E, "europe", true },
};

static uint32_t crc32(const uint8_t *data, size_t size) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}

bool rom_load(Rom *rom, const uint8_t *image, size_t size, const char **error) {
    if (size >= 4 && memcmp(image, "\1*NI", 4) == 0) {
        *error = "This is the Japanese disk version. The game can't play that one yet: it needs the USA or European cartridge.";
        return false;
    }
    if (size < ROM_HEADER || memcmp(image, "NES\x1a", 4) != 0) {
        *error = "This is not a .nes file.";
        return false;
    }
    if (size == ROM_IMAGE_SIZE) {
        const uint32_t crc = crc32(image + ROM_HEADER, size - ROM_HEADER);
        for (size_t i = 0; i < sizeof RELEASES / sizeof *RELEASES; i++) {
            if (RELEASES[i].crc != crc) continue;
            rom->release = RELEASES[i].release;
            rom->pal = RELEASES[i].pal;
            memcpy(rom->prg, image + ROM_HEADER, ROM_PRG_SIZE);
            memcpy(rom->chr, image + ROM_HEADER + ROM_PRG_SIZE, ROM_CHR_SIZE);
            return true;
        }
    }
    *error = "This is not the USA or European release of Castlevania II: Simon's Quest, or it was changed.";
    return false;
}

uint8_t rom_byte(const Rom *rom, int bank, unsigned address) {
    address &= 0xFFFF;
    if (address < 0x8000) return 0;
    return rom->prg[(address >= 0xC000 ? FIXED_BANK : bank) * 0x4000 + (address & 0x3FFF)];
}

unsigned rom_word(const Rom *rom, int bank, unsigned address) {
    return rom_byte(rom, bank, address) | (unsigned)rom_byte(rom, bank, address + 1) << 8;
}

unsigned rom_place(const Rom *rom, unsigned usa) {
    /* The European release leaves something out of bank 7, and all behind it moves up. */
    enum { LEFT_OUT = 0xCA60, SHORTER = 0x4D };
    return rom->pal && usa >= LEFT_OUT ? usa - SHORTER : usa;
}
