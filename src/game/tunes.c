#include "tunes.h"

#include "sound.h"

#define COUNT(list) (int)(sizeof(list) / sizeof *(list))

/* The original's two squares go on as they were, on the console's own squares. */
#define SQUARES_STAY { PART_ORIGINAL, .line = 0 }, { PART_ORIGINAL, .line = 1 }
#define ECHO(v) { PART_ECHO, .line = 1, .volume = v }
#define HARP(v) { PART_HARP, .volume = v }
#define HELD(v, middle, n) { PART_HELD, .volume = v, .center = middle, .which = n }
#define HARMONY(v) { PART_HARMONY, .line = 1, .volume = v, .minds_other = true }
#define COUNTER(v, from, to) { PART_COUNTER, .line = 1, .volume = v, .low = from, .high = to, .minds_other = true }

/* ---- Towns by day. */

#define TOWN_VERSE "Gm:6 Gdim:3 C/G:3 Gm:4 Dsus:3 D:6 D7:7 "
static const char TOWN_CHORDS[] =
    "Gm:3 Gsus7:11 C/G:5 Gm:9 Bb:1 F/A:1 Bb:1 C:1 Gm:3 Gsus7:9 Gm:2 C/G:5 Gm:9 Bb:1 F/A:1 Bb:1 C:1 "
    TOWN_VERSE TOWN_VERSE
    "D7/Gb:8 Gm:8 F/A:8 Eb/Bb:4 Bb:4 G/B:8 F/C:4 Cm:4 Dbdim:8 D7:8 "
    "Gm:3 F/A:3 Bb:10 C5:3 D:3 Gm:10 Gm:3 F/A:3 Bb:10 Cm:3 D:3 Gm:6 D:4";
static const Section TOWN[] = {
    { 0, 0, 512, { SQUARES_STAY, ECHO(3), HELD(4, 60, 1) }, .hats = "h.h." },
    { 0, 512, 1024, { SQUARES_STAY, ECHO(4), HARP(5) }, .hats = "h.h." },
    { 0, 1024, 1536, { SQUARES_STAY, ECHO(4), HARP(5) }, .hats = "h.h.", .fill = true },
    { 0, 1536, 2048, { SQUARES_STAY, HARMONY(6), HELD(5, 60, 1) }, .hats = "h.h." },
    { 1, 512, 1024, { SQUARES_STAY, COUNTER(6, 57, 70), HARP(5) }, .hats = "h.h." },
    { 1, 1024, 1536, { SQUARES_STAY, ECHO(4), HARP(5) }, .hats = "h.h.", .fill = true },
    { 1, 1536, 2048, { SQUARES_STAY, HARMONY(6), HELD(5, 60, 1) }, .hats = "h.h." },
};

/* ---- Woods, marshes and graveyards by day. */

#define ROAD_VERSE "Bbm:16 Fm:16 "
#define ROAD_BRIDGE "Ab/Bb:3 Bbm:13 Ab:3 Fm/Ab:3 Db/Ab:6 Ab:4 Ab/Gb:3 Gb:13 "
#define ROAD_RIFF "Ab/Bb:3 Bbm:5 Ab:3 Bbm/Ab:5 Ab/Gb:3 Gb:5 "
static const char ROAD_CHORDS[] =
    ROAD_VERSE ROAD_VERSE ROAD_BRIDGE "Fm:8 Bbm/F:8 " ROAD_BRIDGE "Fm:8 F7:8 " ROAD_RIFF "Ab:8 " ROAD_RIFF "Ab:5 Db/Ab:3";
static const Section ROAD[] = {
    { 0, 0, 448, { SQUARES_STAY, HELD(4, 58, 0), HELD(5, 65, 2) }, .hats = "h...h..." },
    { 0, 448, 896, { SQUARES_STAY, ECHO(4), HARP(5) }, .hats = "h." },
    { 0, 896, 1344, { SQUARES_STAY, HARMONY(6), HARP(5) }, .hats = "h.", .fill = true },
    { 0, 1344, 1792, { SQUARES_STAY, ECHO(4), HELD(5, 60, 1) }, .hats = "h.", .fill = true },
    { 1, 0, 448, { SQUARES_STAY, HELD(5, 58, 0), HELD(5, 65, 2) }, .hats = "h.h.h.h." },
    { 1, 448, 896, { SQUARES_STAY, ECHO(4), HARP(5) }, .hats = "h." },
    { 1, 896, 1344, { SQUARES_STAY, HARMONY(6), HARP(5) }, .hats = "h.", .fill = true },
    { 1, 1344, 1792, { SQUARES_STAY, { PART_STABS, .volume = 7, .center = 60, .which = 1 }, HARP(6) }, .hats = "h.", .fill = true },
};

/* ---- Everywhere outside at night. */

#define NIGHT_START "E5:5 C/E:2 Edim7:1 Bbdim7:8 "
#define NIGHT_VERSE "Em6:8 A7/E:8 B:12 B7:4 "
static const char NIGHT_CHORDS[] =
    NIGHT_START NIGHT_START NIGHT_VERSE NIGHT_VERSE
    "Am:8 B:8 Fdim7:8 Am:8 G:8 F:8 B:4 C/B:3 D/B:3 Em/B:4 D/B:1 C/B:2 B:3 C/B:3 B7:9";
static const Section NIGHT[] = {
    { 0, 0, 256, { SQUARES_STAY, ECHO(4), HELD(5, 58, 1) }, .hats = "h.h." },
    { 0, 256, 768, { SQUARES_STAY, HELD(4, 56, 0), HELD(4, 64, 2) }, .hats = "hhhh", .fill = true },
    { 0, 768, 1152, { SQUARES_STAY, HARMONY(6), HARP(5) }, .hats = "h.h.", .fill = true },
    { 0, 1152, 1408, { SQUARES_STAY, ECHO(4), HELD(6, 57, 1) }, .hats = "hhhh" },
    { 1, 0, 256, { SQUARES_STAY, ECHO(4), HELD(5, 58, 1) }, .hats = "h.h." },
    { 1, 256, 768, { SQUARES_STAY, COUNTER(6, 64, 76), HELD(5, 56, 0) }, .hats = "hhhh", .fill = true },
    { 1, 768, 1152, { SQUARES_STAY, HARMONY(6), HARP(5) }, .hats = "h.h.", .fill = true },
    { 1, 1152, 1408, { SQUARES_STAY, ECHO(4), HELD(6, 57, 1) }, .hats = "hhhh", .fill = true },
};

/* ---- Inside the mansions. */

#define MANSION_VERSE "Dm:7 Edim/D:5 Dm:9 A7:3 Bb:21 A7:3 "
static const char MANSION_CHORDS[] =
    "Dm:21 Dm/C:3 Bb:21 Dm/A:3 A7/G:6 Edim7/G:12 A7:6 " MANSION_VERSE MANSION_VERSE
    "Edim7/A:6 Dm/F:6 Edim7:6 Dm:6 Gm7:6 Dm/F:6 E7:6 A7:6";
static const Section MANSION[] = {
    { 0, 0, 336, { SQUARES_STAY, ECHO(4), HELD(5, 57, 1) }, .hats = "hhh" },
    { 0, 336, 504, { SQUARES_STAY, HELD(5, 57, 0), HELD(5, 64, 2) }, .hats = "hhh", .fill = true },
    { 0, 504, 1176, { SQUARES_STAY, ECHO(4), HARP(5) }, .hats = "hhh" },
    { 0, 1176, 1512, { SQUARES_STAY, COUNTER(6, 53, 66), HELD(5, 60, 1) }, .hats = "h.h" },
    { 1, 0, 336, { SQUARES_STAY, ECHO(4), HELD(5, 57, 1) }, .hats = "hhh" },
    { 1, 336, 504, { SQUARES_STAY, HELD(5, 57, 0), HELD(5, 64, 2) }, .hats = "hhh", .fill = true },
    { 1, 504, 1176, { SQUARES_STAY, HARMONY(6), HARP(5) }, .hats = "hhh" },
    { 1, 1176, 1512, { SQUARES_STAY, COUNTER(6, 53, 66), HELD(5, 60, 1) }, .hats = "h.h", .fill = true },
};

/* ---- Dracula's castle. The original has no tune here, only running chords and their echo, so it
 * gets a slow one of ours above them. */

static const char CASTLE_CHORDS[] =
    "Dm:6 Dm/A:6 Bbm:6 Bbm/Db:3 Eb:3 Dm:6 Dm/A:6 Bbm:6 Bbm/Db:3 Eb:3 Fm:12 Dbm:9 Gb:3 Fm:12 Dbm:9 Gb:3";
static const char CASTLE_TUNE[] =
    "F4:6 E4:3 D4:3 Db4:6 C4:3 Bb3:3 A4:6 G4:3 F4:3 F4:6 Eb4:3 G4:3 "
    "Ab4:6 G4:3 F4:3 E4:6 Eb4:3 Db4:3 C5:6 Bb4:3 Ab4:3 Ab4:6 B4:3 Bb4:3";
#define CHORDS_RUN(v) { PART_PLUCKED, .line = 1, .volume = v, .wave = WAVE_QUARTER }
#define THEIR_ECHO { PART_PLUCKED, .line = 0, .volume = 5, .wave = WAVE_EIGHTH }
#define OWN_TUNE(v, w) { PART_TUNE, .line = LINE_OWN, .volume = v, .wave = w }
#define UNDER_IT(v) { PART_HARMONY, .line = LINE_OWN, .volume = v }
static const Section CASTLE[] = {
    { 0, 0, 576, { CHORDS_RUN(7), OWN_TUNE(10, WAVE_QUARTER), THEIR_ECHO, HELD(5, 57, 0) }, .drums = "k..h..h..h..", .bass = "B.....B....." },
    { 0, 576, 1152, { CHORDS_RUN(7), OWN_TUNE(11, WAVE_TUNE), THEIR_ECHO, HELD(5, 57, 0) }, .drums = "k.hh.hs.hh.h", .bass = "B..B..B..B..", .fill = true },
    { 1, 0, 576, { UNDER_IT(8), OWN_TUNE(12, WAVE_TUNE), CHORDS_RUN(7), THEIR_ECHO }, .drums = "k.hh.hs.hh.h", .bass = "B..B..B..B.." },
    { 1, 576, 1152, { UNDER_IT(9), OWN_TUNE(12, WAVE_TUNE), CHORDS_RUN(8), THEIR_ECHO }, .drums = "k.hh.hs.hh.h", .bass = "B..B..B..B..", .fill = true },
};

/* ---- Dracula himself. */

static const char DRACULA_CHORDS[] = "Em:8 Ebdim:8 G:8 Abdim:8 Am:8 Gb/Bb:8 B:8 B7:4 Em:2 B7:2";
#define UNDER_DRACULA { PART_HARMONY, .line = 1, .volume = 6, .low = 50, .high = 60 }
static const Section DRACULA[] = {
    { 0, 0, 512, { SQUARES_STAY, ECHO(4), HELD(5, 58, 1) }, .hats = "hhhh" },
    { 1, 0, 512, { SQUARES_STAY, UNDER_DRACULA, HELD(5, 58, 1) }, .hats = "hhhh", .fill = true },
    { 2, 0, 512, { SQUARES_STAY, ECHO(4), HELD(5, 58, 1) }, .hats = "hhhh" },
    { 3, 0, 512, { SQUARES_STAY, UNDER_DRACULA, HELD(5, 58, 1) }, .hats = "hhhh", .fill = true },
};

/* ---- The end of the game. */

static const char OVER_CHORDS[] = "Em:112 Em:32 Am:40 Em:120";
static const Section OVER[] = {
    { 0, 0, 304, { SQUARES_STAY, { PART_ECHO, .line = 1, .volume = 4, .wait = 7 }, { PART_HELD, .volume = 5, .center = 59, .which = 1, .all_through = true } }, .hats = NULL },
};

/* ---- Entering a name. */

static const char NAME_CHORDS[] = "C5:12 Db5:12 C5:12 Db5:12 C5:12 Ab7:12 C5:12 Ab7:12";
static const Section NAME[] = {
    { 0, 0, 960, { SQUARES_STAY, HELD(4, 55, 0), HELD(5, 62, 1) }, .hats = "h.." },
    { 1, 0, 960, { SQUARES_STAY, HELD(4, 55, 0), HELD(5, 62, 1) }, .hats = "h.." },
};

/* ---- The ending. Its upper line is the first one. */

#define ENDING_VERSE "C5:32 Gsus:12 G:20 G:16 Bdim7/G:16 Csus:12 C:20 C/E:32 Fm:32 Bb/D:32 Bb7/Eb:8 Eb:24 Ab:32 Db/F:32 Gsus7:32 "
#define ENDING_HIGHER "Eb5:32 Bbsus:12 Bb:20 Bb:16 Ddim7/Bb:16 Ebsus:12 Eb:20 Eb/G:32 Abm:32 Db/F:32 Db7/Gb:8 Gb:24 B:32 E/Ab:32 Bbsus7:32 "
#define ENDING_WALK "Cm:16 Bb:16 Ab:16 Bb:16 "
static const char ENDING_CHORDS[] =
    ENDING_VERSE "G7:20 Bb7:12 " ENDING_HIGHER "Bb7:20 G7:12 " ENDING_VERSE "G7:32 " ENDING_WALK ENDING_WALK "Fm/C:18 G/C:20 C:48";
#define LATE_ECHO(v) { PART_ECHO, .line = 0, .volume = v, .wait = 32 }
#define UNDER_ENDING(n) { PART_COUNTER, .line = n, .volume = 6, .low = 57, .high = 70, .minds_other = true }
#define ENDING_HARP(v) { PART_HARP, .volume = v, .center = 62 }
static const Section ENDING[] = {
    { 0, 0, 1024, { SQUARES_STAY, { PART_NONE }, HELD(4, 57, 1) }, .hats = NULL },
    { 0, 1024, 1536, { SQUARES_STAY, LATE_ECHO(3), HELD(4, 57, 1) }, .hats = NULL },
    { 0, 1536, 2560, { SQUARES_STAY, LATE_ECHO(4), HELD(5, 57, 1) }, .hats = NULL },
    { 0, 2560, 3072, { SQUARES_STAY, UNDER_ENDING(0), HELD(5, 57, 1) }, .hats = NULL },
    { 0, 3072, 4096, { SQUARES_STAY, LATE_ECHO(4), ENDING_HARP(4) }, .hats = "h." },
    { 0, 4096, 4608, { SQUARES_STAY, UNDER_ENDING(0), ENDING_HARP(5) }, .hats = "h." },
    { 0, 4608, 5120, { SQUARES_STAY, UNDER_ENDING(1), ENDING_HARP(5) }, .hats = "h." },
    { 0, 5120, 5464, { SQUARES_STAY, { PART_NONE }, HELD(5, 57, 1) }, .hats = NULL },
};

/* In the order of the original's numbers. The town's drums are the strong ones, as there the
 * original's are easy to hear. */
const Tune tunes[TUNES] = {
    { MUSIC_TOWN_DAY, .rounds = 2, .loop = 512, .chord_unit = 8, .beat = 8, .voice_beat = 16, .strong_drums = true,
      .chords = TOWN_CHORDS, .sections = TOWN, .section_count = COUNT(TOWN) },
    { MUSIC_ROAD_DAY, .rounds = 2, .chord_unit = 7, .beat = 7, .voice_beat = 14,
      .chords = ROAD_CHORDS, .sections = ROAD, .section_count = COUNT(ROAD) },
    { MUSIC_NIGHT, .rounds = 2, .chord_unit = 8, .beat = 8, .voice_beat = 16,
      .chords = NIGHT_CHORDS, .sections = NIGHT, .section_count = COUNT(NIGHT) },
    { MUSIC_MANSION, .rounds = 2, .chord_unit = 7, .beat = 7, .voice_beat = 21,
      .chords = MANSION_CHORDS, .sections = MANSION, .section_count = COUNT(MANSION) },
    { MUSIC_CASTLE, .rounds = 2, .chord_unit = 12, .beat = 12, .voice_beat = 36,
      .chords = CASTLE_CHORDS, .own = CASTLE_TUNE, .sections = CASTLE, .section_count = COUNT(CASTLE) },
    { MUSIC_DRACULA, .rounds = 4, .chord_unit = 8, .beat = 8, .voice_beat = 16,
      .chords = DRACULA_CHORDS, .sections = DRACULA, .section_count = COUNT(DRACULA) },
    { MUSIC_GAME_OVER, .rounds = 1, .once = true, .chord_unit = 1, .beat = 7, .voice_beat = 14,
      .chords = OVER_CHORDS, .sections = OVER, .section_count = COUNT(OVER) },
    { MUSIC_NAME, .rounds = 2, .chord_unit = 10, .beat = 10, .voice_beat = 60,
      .chords = NAME_CHORDS, .sections = NAME, .section_count = COUNT(NAME) },
    { MUSIC_ENDING, .rounds = 1, .once = true, .chord_unit = 4, .beat = 16, .voice_beat = 32,
      .chords = ENDING_CHORDS, .sections = ENDING, .section_count = COUNT(ENDING) },
};
