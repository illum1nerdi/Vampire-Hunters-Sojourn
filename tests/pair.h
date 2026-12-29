/* The original and the new game side by side, with the same buttons and the same chance. After
 * each step what both did is compared. It has no pointers but the reference's to the ROM and its
 * code, so a copy is a saved state of both. */
#pragma once
#include "game/render.h"
#include "nes/nes.h"

enum { PAIR_KEEPS = 8, PAIR_FRAMES = 16 };

/* The title and the like, from the original's memory. What doesn't count is 0. */
typedef struct {
    uint8_t part, at, chosen, place, sign, typed_count;
    uint16_t x;
    uint8_t typed[PASSWORD_SIGNS];
} PairFront;

typedef struct {
    long frame;   /* the original's picture in which the step was played */
    uint8_t mode, in_mode, dark, box, kind, area, section, state;
    bool flash;
    int broken;
    uint8_t ram[0x800]; /* the original's, when it was done */
    PairFront front;
    Picture picture;
} PairStep;

typedef struct {
    long frame;
    uint8_t ram[0x800], oam[256], palette[32];
    uint8_t picture[PICTURE_H][PICTURE_W];
} PairFrame;

typedef struct {
    Nes nes;
    Game game;
    Sound sound;
    bool draws;           /* compare the pictures as well; that is slower */
    bool on, heard;       /* the first step was played, and its sound */
    long frame, steps;    /* so many of the original's pictures, and steps of both */
    uint8_t done[0x800];  /* the original's memory after its last picture */
    uint8_t asked[64];
    unsigned asked_count;
    uint8_t last_mode, in_mode;
    int apart[SOUND_CHANNELS]; /* for how many steps a channel plays something else */
    /* Pictures: so many were compared; the others are parts of these. */
    long pictures, by_sprites, crowded, left_out, wrong, unheard;
    int most;             /* dots that differ in the worst one */
    char worst[160];
    int beyond; /* tiles that the original took from beyond the ROM */
    char different[1024]; /* what differs in the first step that does */
    PairStep step[PAIR_KEEPS];
    PairFrame seen[PAIR_FRAMES];
    uint8_t worst_picture[2][PICTURE_H][PICTURE_W];
} Pair;

void pair_start(Pair *pair, const Rom *rom, bool draws);

/* One step of both. The buttons are held for as many pictures as the original needs for it.
 * False if the step before was not the same in both. */
bool pair_step(Pair *pair, const Rom *rom, uint8_t buttons);

/* The console is turned off and on again, and both are at the title. */
void pair_restart(Pair *pair, const Rom *rom);
