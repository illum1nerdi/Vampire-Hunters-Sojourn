#include "disk.h"

#include <string.h>

/* The drive reads a byte in about 149 cycles, and needs a while to go back to the start. */
enum { BYTE_TIME = 149, REWIND_TIME = 50000 };
enum { FIRST_GAP = 28300 / 8, GAP = 976 / 8, MARK = 0x80 };
enum { TURNS = 0x01, GOES_BACK = 0x02, READS = 0x04, ACROSS = 0x08, SUM = 0x10, READY = 0x40, TELLS = 0x80 };

/* ---- the disk ---- */

/* The image holds only what is in the blocks: without gaps, the marks after them, and the sums. */
static int lay_out(uint8_t *track, const uint8_t *side) {
    int to = FIRST_GAP, from = 0;
    size_t file = 0;
    memset(track, 0, TRACK_ROOM);
    while (from < SIDE_SIZE) {
        size_t size;
        switch (side[from]) {
        case 1: size = 56; break;
        case 2: size = 2; break;
        case 3: size = 16; file = side[from + 13] | (size_t)side[from + 14] << 8; break;
        case 4: size = 1 + file; break;
        default: size = 0; break;
        }
        if (!size || from + size > SIDE_SIZE || to + size + 3 + GAP > TRACK_ROOM) break;
        track[to++] = MARK;
        memcpy(track + to, side + from, size);
        to += (int)size + 2 + GAP; /* nobody checks the sums here */
        from += (int)size;
    }
    return to < SIDE_SIZE ? SIDE_SIZE : to;
}

bool disk_make(Disk *d, const uint8_t *image, size_t size, const uint8_t *bios, size_t bios_size) {
    memset(d, 0, sizeof *d);
    if (size >= 16 && memcmp(image, "FDS\x1A", 4) == 0) image += 16, size -= 16;
    d->sides = (int)(size / SIDE_SIZE);
    if (bios_size != BIOS_SIZE || d->sides < 1 || d->sides > MOST_SIDES || size % SIDE_SIZE) return false;
    for (int i = 0; i < d->sides; i++) {
        if (memcmp(image + i * SIDE_SIZE, "\1*NINTENDO-HVC*", 15) != 0) return false;
        d->length[i] = lay_out(d->track[i], image + i * SIDE_SIZE);
    }
    memcpy(d->memory + 0xE000, bios, BIOS_SIZE);
    disk_reset(d);
    return true;
}

void disk_reset(Disk *d) {
    d->control = READS | GOES_BACK;
    d->clock_on = d->clock_irq = d->irq = d->done = d->turning = d->scanning = false;
    d->at_end = true;
    d->voice = (DiskVoice){ .still = true, .bend_still = true, .envelope_speed = 0xE8 };
}

/* One more byte passes the head. */
static void pass(Disk *d) {
    uint8_t *track = d->track[d->side];
    const bool ready = d->control & READY;
    bool tells = d->control & TELLS;
    d->scanning = true;
    if (d->control & READS) {
        const uint8_t value = track[d->head];
        if (!ready) d->gap_over = false;
        else if (value && !d->gap_over) d->gap_over = true, tells = false; /* the mark itself is not told */
        if (d->gap_over) {
            d->done = true;
            d->was_read = value;
            if (tells) d->irq = true;
        }
    } else {
        uint8_t value = 0;
        if (!(d->control & SUM)) {
            d->done = true;
            value = ready ? d->to_write : 0;
            if (tells) d->irq = true;
        }
        track[d->head] = value;
        d->gap_over = false;
    }
    if (++d->head < d->length[d->side]) {
        d->wait = BYTE_TIME;
        return;
    }
    d->turning = false;
    d->at_end = true;
    if (d->control & TELLS) d->irq = true;
}

static void run_drive(Disk *d) {
    if (d->side < 0 || !d->turning) {
        d->at_end = true;
        d->scanning = false;
        return;
    }
    if (d->control & GOES_BACK && !d->scanning) return;
    if (d->at_end) {
        d->wait = REWIND_TIME;
        d->at_end = d->gap_over = false;
        d->head = 0;
    } else if (d->wait) d->wait--;
    else pass(d);
}

static void run_clock(Disk *d) {
    if (!d->clock_on) return;
    if (d->clock) {
        d->clock--;
        return;
    }
    d->clock_irq = true;
    d->clock = d->clock_from;
    if (!d->clock_again) d->clock_on = false;
}

void disk_run(Disk *d, uint64_t cycles) {
    for (; d->cycles < cycles; d->cycles++) {
        run_clock(d);
        run_drive(d);
    }
}

uint64_t disk_next_event(const Disk *d) {
    uint64_t next = UINT64_MAX;
    if (d->clock_on) next = d->cycles + d->clock + 1u;
    if (d->side >= 0 && d->turning) {
        const uint64_t byte = d->cycles + (d->at_end ? 1u : (unsigned)d->wait + 1u);
        if (byte < next) next = byte;
    }
    return next;
}

/* ---- the voice ---- */

static void run_envelope(DiskVoice *v, uint8_t reg, uint8_t *gain, uint32_t *wait) {
    if (reg & 0x80) return;
    if (*wait > 1) {
        --*wait;
        return;
    }
    *wait = 8u * ((reg & 63u) + 1) * v->envelope_speed;
    if (reg & 0x40) *gain += *gain < 32;
    else *gain -= *gain > 0;
}

/* What the second wave makes of the pitch; the chip rounds in its own way. */
static int bent_pitch(const DiskVoice *v) {
    int by = v->bent * v->bend.gain;
    const int rest = by & 15;
    by >>= 4;
    if (rest && !(by & 0x80)) by += v->bent < 0 ? -1 : 2;
    if (by >= 192) by -= 256;
    else if (by < -64) by += 256;
    by *= v->pitch;
    const int more = by & 63;
    by = (by >> 6) + (more >= 32);
    return v->pitch + by;
}

float disk_sound(Disk *d) {
    static const float LOUD[] = { 1.0f, 2 / 3.0f, 2 / 4.0f, 2 / 5.0f };
    static const int8_t BY[] = { 0, 1, 2, 4, 0, -4, -2, -1 };
    enum { BACK = 4 };
    DiskVoice *v = &d->voice;
    if (!v->still && !v->no_envelopes && v->envelope_speed) {
        run_envelope(v, v->loud.reg, &v->loud.gain, &v->loud.wait);
        run_envelope(v, v->bend.reg, &v->bend.gain, &v->bend.wait);
    }
    if (!v->bend_still) {
        const uint32_t at = (uint32_t)v->bend_at + v->bend_pitch;
        v->bend_at = (uint16_t)at;
        if (at >> 16) {
            const uint8_t how = v->bends[v->bend_step];
            v->bent = how == BACK ? 0 : ((v->bent + BY[how] + 64) & 127) - 64;
            v->bend_step = (v->bend_step + 1) & 63;
        }
    }
    if (!v->still) {
        const int pitch = bent_pitch(v);
        if (pitch > 0) {
            const uint32_t at = (uint32_t)v->at + (uint32_t)pitch;
            v->at = (uint16_t)at;
            v->step = (v->step + (at >> 16)) & 63;
        }
        if (!v->drawing) v->held = v->wave[v->step];
    }
    /* At its loudest it has 2.4 times what a square wave has. Its own filter is at about 2000 Hz. */
    const int gain = v->loud.gain < 32 ? v->loud.gain : 32;
    const float level = (float)(v->held * gain) / (63 * 32) * LOUD[v->master] * 0.149f * 2.4f;
    v->low += 0.007f * (level - v->low);
    return v->low;
}

static void voice_write(DiskVoice *v, uint16_t address, uint8_t value) {
    if (address < 0x4080) {
        if (v->drawing) v->wave[address & 63] = value & 63;
        return;
    }
    switch (address) {
    case 0x4080:
        v->loud.reg = value;
        v->loud.wait = 8u * ((value & 63u) + 1) * v->envelope_speed;
        if (value & 0x80) v->loud.gain = value & 63;
        break;
    case 0x4082: v->pitch = (uint16_t)((v->pitch & 0xF00) | value); break;
    case 0x4083:
        v->pitch = (uint16_t)((v->pitch & 0xFF) | (value & 15) << 8);
        v->still = value & 0x80;
        v->no_envelopes = value & 0x40;
        if (v->still) v->step = 0, v->at = 0;
        break;
    case 0x4084:
        v->bend.reg = value;
        v->bend.wait = 8u * ((value & 63u) + 1) * v->envelope_speed;
        if (value & 0x80) v->bend.gain = value & 63;
        break;
    case 0x4085: v->bent = ((value & 127) ^ 64) - 64; break;
    case 0x4086: v->bend_pitch = (uint16_t)((v->bend_pitch & 0xF00) | value); break;
    case 0x4087:
        v->bend_pitch = (uint16_t)((v->bend_pitch & 0xFF) | (value & 15) << 8);
        v->bend_still = value & 0x80;
        if (v->bend_still) v->bend_at = 0;
        break;
    case 0x4088: /* each one counts for two steps */
        if (!v->bend_still) break;
        v->bends[v->bend_step] = v->bends[(v->bend_step + 1) & 63] = value & 7;
        v->bend_step = (v->bend_step + 2) & 63;
        break;
    case 0x4089: v->drawing = value & 0x80; v->master = value & 3; break;
    case 0x408A: v->envelope_speed = value; break;
    default: break;
    }
}

/* ---- what the game reaches ---- */

uint8_t disk_read(Disk *d, uint16_t address, uint8_t bus) {
    if (address >= 0x6000) return d->memory[address];
    if (d->voice_on && address >= 0x4040 && address < 0x4080) return (uint8_t)((bus & 0xC0) | d->voice.wave[address & 63]);
    uint8_t value = bus;
    switch (address) {
    case 0x4030:
        value = (uint8_t)(d->clock_irq | d->done << 1 | (d->control & ACROSS) | d->at_end << 6);
        d->clock_irq = d->done = d->irq = false;
        break;
    case 0x4031:
        value = d->was_read;
        d->done = d->irq = false;
        break;
    case 0x4032: value = (uint8_t)(0x40 | (d->side < 0 ? 5 : 0) | (d->side < 0 || !d->scanning) << 1); break;
    case 0x4033: value = 0x80 | d->outside; break; /* its batteries are good */
    case 0x4090: value = (uint8_t)(0x40 | d->voice.loud.gain); break;
    case 0x4092: value = (uint8_t)(0x40 | d->voice.bend.gain); break;
    default: break;
    }
    return value;
}

void disk_write(Disk *d, uint16_t address, uint8_t value) {
    if (address >= 0x6000) {
        if (address < 0xE000) d->memory[address] = value;
        return;
    }
    if (address >= 0x4040) {
        if (d->voice_on && address < 0x408B) voice_write(&d->voice, address, value);
        return;
    }
    switch (address) {
    case 0x4020: d->clock_from = (uint16_t)((d->clock_from & 0xFF00) | value); break;
    case 0x4021: d->clock_from = (uint16_t)((d->clock_from & 0xFF) | value << 8); break;
    case 0x4022:
        d->clock_again = value & 1;
        d->clock_on = value & 2 && d->drive_on;
        if (d->clock_on) d->clock = d->clock_from;
        else d->clock_irq = false;
        break;
    case 0x4023:
        d->drive_on = value & 1;
        d->voice_on = value & 2;
        if (!d->drive_on) d->clock_on = d->clock_irq = d->irq = false;
        break;
    case 0x4024:
        d->to_write = value;
        d->done = d->irq = false;
        break;
    case 0x4025:
        d->control = value;
        d->turning = value & TURNS;
        d->irq = false;
        break;
    case 0x4026: d->outside = value & 0x7F; break;
    default: break;
    }
}
