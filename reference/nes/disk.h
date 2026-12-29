/* The Famicom Disk System, which the Japanese release runs on: memory in place of a cartridge, a
 * disk drive, a clock and one more voice. The console's own start program (the BIOS) and the disk
 * are the player's files. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { BIOS_SIZE = 0x2000, SIDE_SIZE = 65500, MOST_SIDES = 2, TRACK_ROOM = 80000 };

/* The voice: a wave of 64 steps that the game draws, bent by a second one. */
typedef struct {
    uint8_t wave[64], bends[64], master;
    bool drawing, still, no_envelopes, bend_still;
    struct { uint8_t reg, gain; uint32_t wait; } loud, bend; /* the two envelopes */
    uint8_t envelope_speed, held; /* the level it last put out */
    uint16_t pitch, bend_pitch, at, bend_at;
    uint8_t step, bend_step;
    int bent; /* -64 to 63 */
    float low;
} DiskVoice;

typedef struct Disk {
    uint8_t memory[0x10000];   /* $6000 to $DFFF is memory; the start program is at $E000 */
    uint8_t patterns[0x2000];
    uint8_t track[MOST_SIDES][TRACK_ROOM]; /* each side as it passes the head, with its gaps */
    int length[MOST_SIDES], sides;
    int side;                  /* the one in the drive, or -1 */
    uint64_t cycles;           /* it has run until this one */
    bool drive_on, voice_on;   /* whether the game may reach them */
    uint16_t clock_from, clock;
    bool clock_on, clock_again, clock_irq;
    uint8_t control, to_write, was_read, outside;
    bool turning, scanning, at_end, gap_over, done, irq, sum_before;
    int head, wait;
    DiskVoice voice;
} Disk;

/* Two sides or fewer, with the 16-byte header or without. False if one of the two is something else. */
bool disk_make(Disk *disk, const uint8_t *image, size_t size, const uint8_t *bios, size_t bios_size);

void disk_reset(Disk *disk);

/* Goes on until this cycle. */
void disk_run(Disk *disk, uint64_t cycles);
/* A cycle at or before the next one where it may interrupt the processor. */
uint64_t disk_next_event(const Disk *disk);

/* Everything from $4020 to $7FFF, and writes above that. */
uint8_t disk_read(Disk *disk, uint16_t address, uint8_t bus);
void disk_write(Disk *disk, uint16_t address, uint8_t value);

/* One cycle of the voice: how much it adds to the console's sound. */
float disk_sound(Disk *disk);
