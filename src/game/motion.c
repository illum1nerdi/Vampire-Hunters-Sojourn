#include "motion.h"

void motion_run(Motion *m, const Rom *rom, uint8_t *figure) {
    enum { MOTIONS = 0xDDA2 };
    const unsigned row = rom_place(rom, MOTIONS) + m->row * 3u;
    if (m->wait & MOTION_FROZEN) return;
    if (m->wait) {
        m->wait--;
        return;
    }
    if (m->at > rom_byte(rom, FIXED_BANK, row)) m->at = 0;
    *figure = (uint8_t)(rom_byte(rom, FIXED_BANK, row + 1) + m->at);
    m->wait = rom_byte(rom, FIXED_BANK, row + 2);
    m->at++;
}
