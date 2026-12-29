/* Music for a richer cartridge: the original's tunes, read from the ROM, with new parts around
 * them. It makes them once, when the game starts. The original's console had room for two
 * squares, a triangle, noise and samples; the MMC5, a chip in some of the last cartridges, adds
 * two squares. tunes.h says what each tune gets. */
#pragma once
#include "rom.h"

enum { SQUARES = 4, SAMPLE_ROOM = 8192 }; /* two of the squares are the MMC5's; it can switch in so many bytes of samples */

/* What all channels do in one step, as the chip's registers have it. */
typedef struct {
    uint8_t tone[SQUARES];     /* wave and volume */
    uint16_t period[SQUARES];
    uint8_t anew;              /* a bit for each square that starts its wave again */
    uint8_t noise, noise_period;
    uint16_t triangle;         /* its period; 0: silent */
    uint8_t sample, sample_rate, sample_size; /* sample counts blocks of 64 bytes; no size: none starts */
} ArrangedStep;

typedef struct {
    ArrangedStep *step;
    int steps, loop;           /* loop: where it goes on after the last; -1: nowhere */
    uint8_t samples[SAMPLE_ROOM];
} Arrangement;

/* What a part does. The original's own squares are lines 0 and 1. */
typedef enum {
    PART_NONE,
    PART_ORIGINAL,  /* that line just as the original plays it, but louder */
    PART_TUNE,      /* that line, played anew */
    PART_PLUCKED,
    PART_ECHO,      /* that line again, softly, a little later */
    PART_HARMONY,   /* a voice under that line, note for note */
    PART_COUNTER,   /* a voice under it that goes its own way */
    PART_HARP,      /* the chords, up and down */
    PART_STABS,     /* one note of the chords, three short ones in eight beats */
    PART_HELD       /* one note of each chord */
} PartKind;

enum { LINE_OWN = 2 }; /* a line that isn't in the original */

/* How much of a square wave is up. The harp and the tune change it after a note begins. */
typedef enum { WAVE_USUAL, WAVE_EIGHTH, WAVE_HARP, WAVE_QUARTER, WAVE_TUNE, WAVE_HALF } PartWave;

typedef struct {
    PartKind kind;
    uint8_t line, volume;
    uint8_t wait;     /* of an echo, in steps; 0: three beats */
    uint8_t center;   /* of the chords; 0: the usual */
    uint8_t which;    /* of the chord's notes, for a held one */
    uint8_t low, high; /* of a voice; 0: by the tune */
    bool minds_other; /* the voice keeps clear of the other line */
    bool all_through; /* a held note lasts as long as its chord */
    PartWave wave;
} Part;

/* A stretch of the tune. The first two parts are for the console's squares, where the second is
 * the one that effects leave alone. */
typedef struct {
    uint8_t round;      /* 0: the first time through */
    uint16_t from, to;  /* steps of the original */
    Part part[SQUARES];
    const char *drums;  /* a letter a beat, over and over; NULL: the original's */
    const char *hats;   /* where the original's leave room */
    const char *bass;   /* the beats of the sampled bass; NULL: with the original's */
    bool fill;          /* four toms lead on */
} Section;

typedef struct {
    uint8_t id;         /* of the original's piece */
    uint8_t rounds;
    uint16_t loop;      /* where the original goes on after its end */
    bool once;
    uint8_t chord_unit, beat, voice_beat; /* in steps */
    bool strong_drums;  /* the drums are samples, and all else steps back for them */
    const char *chords; /* name and length in units; it is as long as the original's piece */
    const char *own;    /* a line of our own: note and length in units */
    const Section *sections;
    int section_count;
} Tune;

/* False without memory. */
bool arrange(Arrangement *arrangement, const Tune *tune, const Rom *rom);
void arrange_free(Arrangement *arrangement);
