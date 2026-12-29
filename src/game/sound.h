/* Music and sound effects as the original plays them, read from the ROM. Plain C, whole numbers,
 * no platform code: a step gives what to write to the NES's sound chip (chip.h). With arranged
 * set, it keeps the music's time and leaves it to band.h to be heard. */
#pragma once
#include "rom.h"

/* Everything the rules can ask for is a number of the original's, but for these. The pieces are
 * the first of four numbers each, one for each channel. */
enum {
    SOUND_STOP = 0,
    MUSIC_TOWN_DAY = 0x39, MUSIC_ROAD_DAY = 0x3D, MUSIC_NIGHT = 0x41, MUSIC_MANSION = 0x45, MUSIC_CASTLE = 0x49,
    MUSIC_DRACULA = 0x4D, MUSIC_GAME_OVER = 0x51, MUSIC_NAME = 0x55, MUSIC_ENDING = 0x59,
    SOUND_FADE = 0xFF /* the original sets $AA instead: all grows softer and ends in two to three seconds */
};

/* The effects that the rules ask for. */
enum {
    SOUND_SIGN = 0x05, SOUND_LANDS = 0x07, SOUND_TEAR = 0x08, SOUND_SCYTHE = 0x09, SOUND_THROWS = 0x11, SOUND_BOUNCES = 0x12, SOUND_THROWS_GOLD = 0x13, SOUND_WHIP = 0x0A, SOUND_SPIDER = 0x0B, SOUND_WADES = 0x0D, SOUND_CHAIN = 0x0E, SOUND_FLAME = 0x0F,
    SOUND_SHIELD = 0x14, SOUND_BURNS = 0x15, SOUND_SHATTERS = 0x16, SOUND_HIT = 0x18, SOUND_SLAIN = 0x1A, SOUND_SPLASH = 0x1D, SOUND_EYEBALL = 0x1C, SOUND_BREAKS = 0x1E, SOUND_HEART = 0x1F, SOUND_LAURELS = 0x20, SOUND_MASTER = 0x21, SOUND_FOUND = 0x22,
    SOUND_REFUSED = 0x24, SOUND_BOUGHT = 0x25, SOUND_HEALS = 0x26, SOUND_LEVEL = 0x27, SOUND_WHIRLWIND = 0x28, SOUND_LAKE = 0x29, SOUND_CLIFF = 0x2B, SOUND_CARRIES = 0x2D, SOUND_ORB = 0x2F, SOUND_CHOOSES = 0x31, SOUND_DIES = 0x34,
    SOUND_HURT = 0x5F, SOUND_PAUSE = 0x60
};

static inline bool sound_is_music(int id) { return id >= MUSIC_TOWN_DAY && id < MUSIC_ENDING + 4; }

enum { SOUND_WRITES = 256, SOUND_CHANNELS = 6 };

/* The first three channels carry the music. The others are effects on the first square and on the
 * noise, and the music's drums, which play effects themselves. */
typedef enum { CHANNEL_SQUARE_1, CHANNEL_SQUARE_2, CHANNEL_TRIANGLE, CHANNEL_EFFECT, CHANNEL_NOISE, CHANNEL_DRUMS } SoundChannel;

/* A place in a list of numbers in the ROM that can repeat itself. */
typedef struct { uint8_t at, from, times; } SoundCurve;

typedef struct {
    uint8_t id;            /* what plays; 0: nothing */
    uint8_t left;          /* steps until the next note */
    uint8_t unit;          /* steps in the shortest note */
    uint16_t at, loop, back; /* in bank 0; back is where a called part returns to */
    uint8_t times;
    bool called, effect, rests, bends;
    uint8_t tone, attack_tone; /* as the chip's first register; the second also has when it counts */
    uint8_t octave, transpose;
    uint16_t period;       /* before the vibrato */
    uint8_t low, high;     /* as last written */
    uint8_t volume, softer, faded, curve;
    uint8_t decay, decay_wait, release; /* it decays when fewer steps than release are left */
    uint8_t volume_wait, bend_wait;
    uint8_t bend_depth, bend_delay, bend_curve;
    SoundCurve volume_at, bend_at;
} SoundVoice;

typedef struct { uint8_t reg, value; } SoundWrite; /* reg is the low byte of $4000 to $4017 */

typedef struct {
    SoundVoice voice[SOUND_CHANNELS];
    uint8_t clock, fade, sample;
    bool sample_starts;
    bool arranged, was_arranged; /* the first is the caller's to set, before a step */
    uint8_t music;               /* the piece that plays; 0: none */
    int music_step;              /* steps since its first; -1: it starts in the next */
    SoundWrite writes[SOUND_WRITES];
    int count;
} Sound;

/* Silence, and what the original writes to the chip when it is turned on. */
void sound_start(Sound *sound);

/* One step of the game, with what its rules asked for in it, in order. Sample_plays is
 * chip_sample_plays(). The writes are those of this step only. */
void sound_step(Sound *sound, const Rom *rom, const uint8_t *asked, int count, bool sample_plays);

/* One more write in this step. */
void sound_put(Sound *sound, int reg, uint8_t value);
