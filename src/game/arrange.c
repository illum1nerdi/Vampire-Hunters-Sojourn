#include "arrange.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "sound.h"

enum { MOST_NOTES = 2048, NOBODY = -1, SEMITONES = 12, KEYS = 128, LINES = 3, BASS_LINE = 2, MOST_HITS = 1024 };
#define CLOCK 1789773.0
#define TAU 6.283185307179586

typedef struct { int at, key, length, before; } Note; /* before: a key that is touched first, or NOBODY */
typedef struct { Note note[MOST_NOTES]; int count; } Line;
typedef struct { uint8_t root, bass; uint16_t keys; } Chord; /* keys: a bit for each of the twelve */
typedef struct { int at; char what; uint8_t softer; } Hit;

/* One step of a square, before it is a register. */
typedef struct { uint8_t wave, volume; uint16_t period; bool starts, anew; } SquareStep;

/* Which samples a tune has, and where. The basses are named by their key; five serve for the
 * lower ones too, slower. */
enum { SNARE, TOM, KICK, FIRST_BASS, SAMPLES = FIRST_BASS + 7 };
static const uint8_t BASS_KEYS[7] = { 2, 1, 4, 3, 5, 7, 6 };

typedef struct {
    const Rom *rom;
    const Tune *tune;
    int length, steps;     /* of the original's piece, and of all rounds */
    Line line[LINES], bass;
    Hit drum[MOST_HITS];
    int drum_count;
    Chord *chord;          /* of each step of the original */
    int8_t *grid[LINES + 1]; /* the key of each line in each step, or NOBODY; the last is the bass */
    uint16_t *near_keys;   /* the keys around each step */
    SquareStep *original[2], *square[SQUARES];
    int8_t *triangle;
    uint8_t *noise, *noise_period, *hit, *plays, *rate; /* plays: a sample, and 1 more */
} Work;

static int least(int a, int b) { return a < b ? a : b; }
static int most(int a, int b) { return a > b ? a : b; }
static int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
static int whole(double v) { return (int)rint(v); }
static double hertz(double key) { return 440 * pow(2, (key - 69) / SEMITONES); }
static int key_of(int period, int cycles) { return whole(69 + SEMITONES * log2(CLOCK / (cycles * (period + 1)) / 440)); }

/* ---- What is written down as text. */

static const char *spaces(const char *text) {
    while (*text == ' ') text++;
    return text;
}

/* A key's letter, with a b if it is flat. */
static int read_key(const char **text) {
    static const uint8_t WHITE[7] = { 9, 11, 0, 2, 4, 5, 7 };
    int key = WHITE[(*text)[0] - 'A'];
    if (*++*text == 'b') key--, ++*text;
    return (key + SEMITONES) % SEMITONES;
}

static int read_length(const char **text) {
    if (**text == ':') ++*text;
    return (int)strtol(*text, (char **)text, 10);
}

static Chord read_chord(const char **text) {
    static const struct { const char *name; uint16_t keys; } KINDS[] = {
        { "", 0x091 }, { "m", 0x089 }, { "dim", 0x049 }, { "dim7", 0x249 }, { "5", 0x081 }, { "7", 0x411 },
        { "m7", 0x409 }, { "m6", 0x289 }, { "sus", 0x0A1 }, { "sus7", 0x421 },
    };
    Chord chord;
    chord.root = chord.bass = (uint8_t)read_key(text);
    const size_t length = strcspn(*text, "/:");
    uint16_t keys = 0;
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++)
        if (strlen(KINDS[i].name) == length && strncmp(*text, KINDS[i].name, length) == 0) keys = KINDS[i].keys;
    *text += length;
    if (**text == '/') ++*text, chord.bass = (uint8_t)read_key(text);
    chord.keys = 0;
    for (int i = 0; i < SEMITONES; i++)
        if (keys >> i & 1) chord.keys |= (uint16_t)(1 << (chord.root + i) % SEMITONES);
    return chord;
}

static int chords_length(const Tune *tune) {
    int length = 0;
    for (const char *at = spaces(tune->chords); *at; at = spaces(at)) {
        read_chord(&at);
        length += read_length(&at) * tune->chord_unit;
    }
    return length;
}

static void read_chords(Work *w) {
    int step = 0;
    for (const char *at = spaces(w->tune->chords); *at; at = spaces(at)) {
        const Chord chord = read_chord(&at);
        for (int i = read_length(&at) * w->tune->chord_unit; i; i--) w->chord[step++] = chord;
    }
}

static void read_own(Work *w) {
    Line *line = &w->line[LINE_OWN];
    int step = 0;
    if (!w->tune->own) return;
    for (const char *at = spaces(w->tune->own); *at; at = spaces(at)) {
        const int key = read_key(&at), octave = *at++ - '0', length = read_length(&at) * w->tune->chord_unit;
        line->note[line->count++] = (Note){ step, (octave + 1) * SEMITONES + key, length, NOBODY };
        step += length;
    }
}

/* ---- What the original plays. */

static void add_note(Line *line, int at, int key, int length) {
    if (line->count < MOST_NOTES) line->note[line->count++] = (Note){ at, key, length, NOBODY };
}

/* A note of one step right before another is the original's way to pluck that one. */
static void tidy(Line *line) {
    int kept = 0;
    Note first = { NOBODY, 0, 0, 0 };
    for (int i = 0; i < line->count; i++) {
        Note n = line->note[i];
        if (n.length == 1 && first.at < 0) {
            first = n;
            continue;
        }
        if (first.at >= 0 && first.at + 1 == n.at) n = (Note){ first.at, n.key, n.length + 1, first.key };
        line->note[kept++] = n;
        first.at = NOBODY;
    }
    line->count = kept;
}

/* Plays the piece with the original's rules and writes down its notes, and what they do to the squares. */
static bool listen(Work *w) {
    enum { REST = 12, SNARE_NOTE = 10, KICK_NOTE = 11, SOFTEST = 4, HELD = 0x80 };
    Sound *sound = malloc(sizeof *sound);
    if (!sound) return false;
    uint8_t reg[8] = { 0 };
    sound_start(sound);
    for (int t = 0; t < w->steps; t++) {
        bool starts[SOUND_CHANNELS];
        for (int i = 0; i < SOUND_CHANNELS; i++) starts[i] = t == 0 || (sound->voice[i].id && sound->voice[i].left == 1);
        sound_step(sound, w->rom, &w->tune->id, t == 0, false);
        bool anew[2] = { false, false };
        uint8_t gate = 0;
        for (int i = 0; i < sound->count; i++) {
            const SoundWrite *put = &sound->writes[i];
            if (put->reg < 8) reg[put->reg] = put->value;
            if (put->reg < 8 && (put->reg & 3) == 3) anew[put->reg >> 2] = true;
            if (put->reg == 8) gate = put->value;
        }
        for (int i = 0; i < 2; i++) {
            const uint8_t *r = reg + i * 4;
            w->original[i][t] = (SquareStep){ r[0] >> 6, r[0] & 15, (uint16_t)(r[2] | (r[3] & 7) << 8), false, anew[i] };
        }
        if (t >= w->length) continue;
        for (int i = 0; i < SOUND_CHANNELS; i++) {
            const SoundVoice *v = &sound->voice[i];
            if (!starts[i] || !v->id || i == CHANNEL_EFFECT || i == CHANNEL_NOISE) continue;
            if (i == CHANNEL_DRUMS) {
                const uint8_t what = rom_byte(w->rom, 0, v->at - 1u) >> 4;
                if (what == REST || w->drum_count == MOST_HITS) continue;
                w->drum[w->drum_count++] = (Hit){ t, what == SNARE_NOTE ? 's' : what == KICK_NOTE ? 'k' : what < SOFTEST ? 'h' : 'H', 0 };
            } else if (!v->rests && i == CHANNEL_TRIANGLE) {
                add_note(&w->bass, t, key_of(v->period & 0x7FF, 32), gate < HELD ? least(v->left, most(1, (gate + 3) / 4)) : v->left);
            } else if (!v->rests) {
                add_note(&w->line[i], t, key_of(v->period & 0x7FF, 16), v->left);
            }
        }
    }
    free(sound);
    tidy(&w->line[0]);
    tidy(&w->line[1]);
    return true;
}

static void lay_out(const Work *w, const Line *line, int8_t *grid) {
    memset(grid, NOBODY, (size_t)w->length);
    for (int i = 0; i < line->count; i++) {
        const Note *n = &line->note[i];
        for (int t = n->at; t < least(w->length, n->at + n->length); t++) grid[t] = (int8_t)n->key;
    }
}

static void look_around(Work *w) {
    enum { EVERY = 4 };
    static const uint8_t HEARD[3] = { 0, 1, LINES };
    const int far = w->tune->voice_beat;
    for (int t = 0; t < w->length; t++)
        for (int i = 0; i < 3; i++)
            for (int k = most(0, t - far); k < least(w->length, t + far); k += EVERY) {
                const int key = w->grid[HEARD[i]][k];
                if (key >= 0) w->near_keys[t] |= (uint16_t)(1 << key % SEMITONES);
            }
}

/* ---- How a note is played. */

typedef enum { TOUCH_LEAD, TOUCH_SOFT_LEAD, TOUCH_PLUCK, TOUCH_SWELL } Touch;

typedef struct {
    Touch touch;
    double volume, falls; /* falls: how fast a plucked note does */
    PartWave wave;
    double vibrato; /* in hundredths of a semitone */
    int vibrato_from, slide, detune, gap; /* gap: silent steps at the end */
} Playing;

static int volume_at(const Playing *p, int i, int length) {
    double v = p->volume;
    if (p->touch == TOUCH_PLUCK) {
        v *= exp(-i * p->falls);
    } else if (p->touch == TOUCH_SWELL) {
        v *= .5 + .5 * sin(TAU / 2 * fmin(1, (double)(i + 4) / length));
    } else {
        const double stays = p->touch == TOUCH_LEAD ? .72 : .62;
        v *= i == 0 ? .75 : i < 4 ? 1 : fmax(stays, 1 - (i - 4) * .03);
        if (length > 30) v *= 1 - .35 * fmax(0, (i - length * .55) / (length * .45));
        v *= fmin(1, (length - i) / 6. + .35);
    }
    return within(whole(v), 0, 15);
}

static void play(Work *w, SquareStep *square, const Playing *p, int at, int key, int length, int before) {
    static const uint8_t WAVES[][3] = {
        [WAVE_EIGHTH] = { 0, 0, 0 }, [WAVE_HARP] = { 0, 0, 1 }, [WAVE_QUARTER] = { 1, 1, 1 }, [WAVE_TUNE] = { 2, 2, 1 }, [WAVE_HALF] = { 2, 2, 2 },
    };
    enum { LOWEST = 2047, HIGHEST = 8 };
    for (int i = 0; i < length && at + i < w->steps; i++) {
        double cents = 0;
        if (p->vibrato && i > p->vibrato_from) cents = p->vibrato * fmin(1, (i - p->vibrato_from) / 12.) * sin(TAU * (i - p->vibrato_from) / 10);
        if (p->slide && i < 3 && length > 12) cents -= p->slide * (3 - i) / 3.;
        const int sounds = before >= 0 && i == 0 && length > 3 ? before : key;
        SquareStep *s = &square[at + i];
        s->period = (uint16_t)within(whole(CLOCK / (16 * hertz(sounds + cents / 100))) - 1 + p->detune, HIGHEST, LOWEST);
        s->wave = WAVES[p->wave][least(i, 2)];
        s->volume = i >= length - p->gap ? 0 : (uint8_t)volume_at(p, i, length);
        s->starts = i == 0 || (before >= 0 && i == 1);
        s->anew = false;
    }
}

/* ---- New voices. */

/* How much two keys rub against each other: under the tune, and beside another voice. */
static double rubs_tune(int apart) {
    static const double BAD[SEMITONES] = { 2, 6, 2.5, 0, 0, 0, 2.5, 0, 0, 0, 1.6, 5 };
    return BAD[abs(apart) % SEMITONES];
}
static double rubs_voice(int apart) {
    static const double BAD[SEMITONES] = { 2.2, 6, 3, 0, 0, 0, 0, 0, 0, 0, 1.2, 5 };
    return BAD[abs(apart) % SEMITONES];
}
static bool has(uint16_t keys, int key) { return keys >> key % SEMITONES & 1; }
static int up_from(int from, int to) { return ((to - from) % SEMITONES + SEMITONES) % SEMITONES; }

typedef struct { double cost; int8_t from; } Choice;

/* How badly a key fits the steps from a to b: chord notes where it counts, no clashes. */
static double misfit(const Work *w, const int8_t *tune, const int8_t *other, int key, int a, int b, bool harmony, bool strong, int middle2) {
    const bool in_chord = has(w->chord[a].keys, key);
    double cost = in_chord ? 0 : strong || harmony ? 4 : 1.5;
    if (!has(w->chord[(a + b) / 2].keys, key)) cost += 1.5;
    if ((a + b) / 2 != b - 1 && !has(w->chord[b - 1].keys, key)) cost += 1.5;
    cost += fabs(key - middle2 / 2.) * .06;
    int count[KEYS] = { 0 }, others[KEYS] = { 0 };
    for (int t = a; t < b; t++) {
        if (tune[t] >= 0) count[tune[t]]++;
        if (other && other[t] >= 0) others[other[t]]++;
    }
    for (int m = 0; m < KEYS; m++) {
        if (!count[m]) continue;
        const double weight = (double)count[m] / (b - a) * (m == tune[a] ? 1.6 : 1);
        const int apart = m - key;
        if (apart < 0) cost += 3 * weight;
        if (0 <= apart && apart < 3) cost += 4 * weight;
        cost += weight * rubs_tune(apart);
        if (harmony && apart > 0) cost += weight * (apart == 3 || apart == 4 || apart == 8 || apart == 9 ? 0 : 1.2 + (apart > SEMITONES ? 2 : 0));
    }
    for (int m = 0; m < KEYS; m++) {
        if (!others[m]) continue;
        const double weight = (double)others[m] / (b - a);
        cost += weight * rubs_voice(m - key) + (m == key ? 3 * weight : 0);
    }
    return cost;
}

/* How badly it goes from one key to the next while the tune goes from last to first. */
static double strain(int from, int to, int last, int first, bool harmony) {
    const int by = abs(to - from);
    double cost = by == 0 ? harmony ? .2 : 1.1 : by < 3 ? 0 : by < 5 ? .7 : by < 8 ? 1.6 : 5;
    if (first < 0 || last < 0) return cost;
    const int tune_by = first - last, apart = up_from(to, first);
    if (by && tune_by && (tune_by > 0) == (to > from) && (apart == 0 || apart == 7) && up_from(from, last) == apart) cost += 3;
    if (!harmony && by && tune_by * (to - from) < 0) cost -= .6;
    return cost;
}

/* Finds the best line of all under the tune; the times are notes without a key yet. */
static bool compose(const Work *w, Note *times, int count, const int8_t *tune, const int8_t *other, int low, int high, bool harmony) {
    Choice(*best)[KEYS] = malloc((size_t)count * sizeof *best);
    if (!best) return false;
    for (int i = 0; i < count; i++) {
        const int a = times[i].at, b = a + times[i].length;
        int last = NOBODY;
        if (i)
            for (int t = times[i - 1].at; t < times[i - 1].at + times[i - 1].length; t++)
                if (tune[t] >= 0) last = tune[t];
        for (int key = 0; key < KEYS; key++) {
            Choice *c = &best[i][key];
            *c = (Choice){ INFINITY, NOBODY }; /* not this one */
            if (key < low || key > high || !(has(w->chord[a].keys, key) || has(w->near_keys[a], key))) continue;
            const double cost = misfit(w, tune, other, key, a, b, harmony, i % 2 == 0, low + high);
            if (!i) {
                c->cost = cost;
                continue;
            }
            for (int from = low; from <= high; from++) {
                if (isinf(best[i - 1][from].cost)) continue;
                const double sum = best[i - 1][from].cost + cost + strain(from, key, last, tune[a], harmony);
                if (sum < c->cost) *c = (Choice){ sum, (int8_t)from };
            }
        }
    }
    int key = NOBODY;
    for (int k = low; k <= high; k++)
        if (!isinf(best[count - 1][k].cost) && (key < 0 || best[count - 1][k].cost < best[count - 1][key].cost)) key = k;
    for (int i = count - 1; i >= 0; i--) {
        times[i].key = key;
        key = key < 0 ? NOBODY : best[i][key].from;
    }
    free(best);
    return true;
}

/* A voice under a line, in one stretch. */
static bool voice_under(const Work *w, const Part *part, int a, int b, Line *out) {
    const bool harmony = part->kind == PART_HARMONY;
    const Line *line = &w->line[part->line];
    const int beat = w->tune->voice_beat;
    int top = 0;
    out->count = 0;
    for (int i = 0; i < line->count; i++) {
        const Note *n = &line->note[i];
        if (n->at < a || n->at >= b) continue;
        top = most(top, n->key);
        if (harmony) add_note(out, n->at, NOBODY, least(n->length, b - n->at));
    }
    for (int t = a; !harmony && t < b; t += beat) add_note(out, t, NOBODY, least(beat, b - t));
    if (!out->count) return true;
    const int high = part->high ? part->high : most(least(76, top - 3), 58), low = part->low ? part->low : most(50, high - 16);
    if (!compose(w, out->note, out->count, w->grid[part->line], part->minds_other ? w->grid[1 - part->line] : NULL, low, high, harmony)) return false;
    if (harmony) return true;
    int kept = 0;
    for (int i = 0; i < out->count; i++) { /* what stays on a key is one note, for four beats at most */
        const Note n = out->note[i];
        Note *last = kept ? &out->note[kept - 1] : NULL;
        if (last && last->key == n.key && last->at + last->length == n.at && (n.at - a) % (beat * 4)) last->length += n.length;
        else out->note[kept++] = n;
    }
    out->count = kept;
    return true;
}

/* The chord's notes near a key, from the lowest. */
static int voicing(const Chord *chord, int center, int *out) {
    enum { REACH = 9 };
    int count = 0;
    for (int key = center - REACH; key <= center + REACH; key++) {
        if (!has(chord->keys, key)) continue;
        bool nearest = true;
        for (int same = key - SEMITONES; same <= key + SEMITONES; same += 2 * SEMITONES) {
            if (same < center - REACH || same > center + REACH) continue;
            const int by = abs(same - center) - abs(key - center);
            if (by < 0 || (by == 0 && same < key)) nearest = false;
        }
        if (nearest) out[count++] = key;
    }
    return count;
}

/* ---- The parts. */

static void play_line(Work *w, SquareStep *square, const Line *line, const Playing *p, int at, int a, int b, int wait) {
    for (int i = 0; i < line->count; i++) {
        const Note *n = &line->note[i];
        if (n->at < a || n->at >= b) continue;
        if (wait) play(w, square, p, at + n->at + wait, n->key, n->length, NOBODY);
        else play(w, square, p, at + n->at, n->key, least(n->length, b - n->at), n->before);
    }
}

static void play_original(Work *w, SquareStep *square, const Part *part, int at, int a, int b) {
    /* It is very soft, as nothing else plays but a triangle. */
    const double louder = part->line ? 2.2 : 1.9;
    for (int t = at + a; t < at + b; t++) {
        square[t] = w->original[part->line][t];
        square[t].volume = (uint8_t)least(15, whole(square[t].volume * louder));
    }
    const Line *line = &w->line[part->line];
    for (int i = 0; i < line->count; i++)
        if (line->note[i].at >= a && line->note[i].at < b) square[at + line->note[i].at].starts = true;
}

static void play_harp(Work *w, SquareStep *square, const Part *part, int at, int a, int b) {
    enum { CENTER = 61, LOWEST = 48, MOST = 9 };
    const int beat = w->tune->beat;
    for (int i = 0, t = a; t < b; i++, t += beat) {
        int key[MOST], count = voicing(&w->chord[t], part->center ? part->center : CENTER, key + 1);
        key[0] = key[1] - SEMITONES >= LOWEST ? key[1] - SEMITONES : key[1];
        key[count + 1] = key[1] + SEMITONES;
        count += 2;
        int k = i % (2 * count - 2);
        if (k >= count) k = 2 * count - 2 - k;
        const Playing p = { TOUCH_PLUCK, part->volume * (i % 2 ? .8 : 1), .13, WAVE_HARP, 0, 0, 0, 0, 0 };
        play(w, square, &p, at + t, key[k], least(beat, b - t), NOBODY);
    }
}

/* Three short chords and a rest. */
static void play_stabs(Work *w, SquareStep *square, const Part *part, int at, int a, int b) {
    enum { CENTER = 64, EVERY = 8, STABS = 3 };
    const int beat = w->tune->beat;
    const Playing p = { TOUCH_PLUCK, part->volume, .16, WAVE_QUARTER, 0, 0, 0, 0, 0 };
    for (int i = 0, t = a; t < b; i++, t += beat) {
        int key[9];
        if (i % EVERY >= STABS) continue;
        const int count = voicing(&w->chord[t], part->center ? part->center : CENTER, key);
        play(w, square, &p, at + t, key[least(part->which, count - 1)], least(beat * 2 - 1, b - t), NOBODY);
    }
}

static bool same_chord(const Chord *a, const Chord *b) { return a->root == b->root && a->bass == b->bass && a->keys == b->keys; }

static void play_held(Work *w, SquareStep *square, const Part *part, int at, int a, int b) {
    enum { CENTER = 62, LONGEST = 16 };
    const int longest = part->all_through ? 200 : w->tune->beat * LONGEST;
    const Playing p = { TOUCH_SWELL, part->volume, 0, WAVE_HALF, 8, 10, 0, 0, 1 };
    for (int t = a, end; t < b; t = end) {
        for (end = t + 1; end < b && same_chord(&w->chord[end], &w->chord[t]) && end - t < longest;) end++;
        int key[9];
        const int count = voicing(&w->chord[t], part->center ? part->center : CENTER, key);
        play(w, square, &p, at + t, key[least(part->which, count - 1)], end - t, NOBODY);
    }
}

static bool play_part(Work *w, int channel, const Part *part, int at, int a, int b) {
    SquareStep *square = w->square[channel];
    const Line *line = &w->line[part->line];
    const PartWave wave = part->wave;
    switch (part->kind) {
    case PART_NONE: break;
    case PART_ORIGINAL: play_original(w, square, part, at, a, b); break;
    case PART_TUNE: {
        const Playing p = { TOUCH_LEAD, part->volume, 0, wave ? wave : WAVE_TUNE, 20, 16, 20, 0, 1 };
        play_line(w, square, line, &p, at, a, b, 0);
        break;
    }
    case PART_PLUCKED: {
        const Playing p = { TOUCH_PLUCK, part->volume, .05, wave ? wave : WAVE_QUARTER, 0, 0, 0, 0, 0 };
        play_line(w, square, line, &p, at, a, b, 0);
        break;
    }
    case PART_ECHO: {
        const Playing p = { TOUCH_PLUCK, part->volume, .035, WAVE_EIGHTH, 0, 0, 0, 1, 2 };
        play_line(w, square, line, &p, at, a, b, part->wait ? part->wait : 3 * w->tune->beat);
        break;
    }
    case PART_HARMONY:
    case PART_COUNTER: {
        const Playing p = { TOUCH_SOFT_LEAD, part->volume, 0, WAVE_QUARTER, 10, 20, 0, 0, 1 };
        Line *voice = malloc(sizeof *voice);
        const bool made = voice && voice_under(w, part, a, b, voice);
        if (made) play_line(w, square, voice, &p, at, a, b, 0);
        free(voice);
        return made;
    }
    case PART_HARP: play_harp(w, square, part, at, a, b); break;
    case PART_STABS: play_stabs(w, square, part, at, a, b); break;
    case PART_HELD: play_held(w, square, part, at, a, b); break;
    }
    return true;
}

/* ---- Drums and bass. */

static void put_noise(Work *w, int at, int volume, int period) {
    if (at >= w->steps) return;
    w->noise[at] = (uint8_t)volume;
    w->noise_period[at] = (uint8_t)period;
}

/* A burst that dies away, and the silence after it. */
static void burst(Work *w, int at, int length, double volume, double falls, int first, int then) {
    for (int i = 0; i < length; i++) put_noise(w, at + i, most(1, whole(volume * exp(-i * falls))), i < 2 ? first : then);
    put_noise(w, at + length, 0, then);
}

static void put_sample(Work *w, int at, int sample, int rate) {
    if (at >= w->steps) return;
    w->plays[at] = (uint8_t)(sample + 1);
    w->rate[at] = (uint8_t)rate;
}

/* k: kick, s: snare, r: a tick, h and H: hats, t: a tom. */
static void put_hit(Work *w, int at, const Hit *hit) {
    static const uint8_t KICK_KEYS[3] = { 67, 57, 47 };
    const int beat = w->tune->beat;
    const bool strong = w->tune->strong_drums;
    enum { FAST = 15 };
    if (strong && (hit->what == 'k' || hit->what == 's') && at < w->steps) w->hit[at] = 1;
    switch (hit->what) {
    case 'k':
        if (strong) put_sample(w, at, KICK, FAST);
        for (int i = 0; !strong && i < within(beat / 2, 2, 3); i++)
            if (at + i < w->steps) w->triangle[at + i] = (int8_t)KICK_KEYS[i];
        put_noise(w, at, strong ? 12 : 11, strong ? 8 : 9);
        put_noise(w, at + 1, strong ? 6 : 5, strong ? 11 : 12);
        if (strong) put_noise(w, at + 2, 2, 12);
        put_noise(w, at + 2 + strong, 0, 12);
        break;
    case 's':
        put_sample(w, at, SNARE, FAST);
        if (strong) burst(w, at, least(8, beat), 12, .33, 6, 4);
        else burst(w, at, least(7, beat), 9, .35, 5, 4);
        break;
    case 'r': burst(w, at, least(4, beat - 1), 5, .4, 5, 5); break;
    case 'h':
    case 'H': {
        const int length = hit->what == 'h' ? 2 : least(7, beat - 1), period = hit->what == 'h' ? 1 : 2;
        for (int i = 0; i < length; i++) put_noise(w, at + i, most(1, whole((hit->what == 'h' ? 3 : 4) * (1 - (double)i / (length + 1)))), period);
        put_noise(w, at + length, 0, 1);
        break;
    }
    case 't':
        put_sample(w, at, TOM, FAST - hit->softer);
        for (int i = 0; i < 3; i++) put_noise(w, at + i, 7 - 2 * i, 8);
        put_noise(w, at + 3, 0, 8);
        break;
    default: break;
    }
}

static void put_bass(Work *w, int at, int key) {
    enum { CLEAR = 2, FAST = 15, SLOW = 14, LOWER = 5 }; /* the slower rate is a fourth lower */
    if (at >= w->steps) return;
    for (int i = -CLEAR; i <= CLEAR; i++)
        if (at + i >= 0 && at + i < w->steps && w->plays[at + i]) return;
    for (int slow = 0; slow < 2; slow++)
        for (int i = 0; i < (slow ? 5 : 7); i++)
            if (BASS_KEYS[i] == (key + slow * LOWER) % SEMITONES) {
                put_sample(w, at, FIRST_BASS + i, slow ? SLOW : FAST);
                return;
            }
}

static void play_low(Work *w, const Section *s, int at) {
    enum { FILL = 4, AFTER_DRUM = 7 };
    const int a = s->from, b = s->to, beat = w->tune->beat;
    const bool strong = w->tune->strong_drums;
    Hit hit[MOST_HITS];
    int count = 0;
    for (int i = 0; i < w->bass.count; i++) {
        const Note *n = &w->bass.note[i];
        for (int t = n->at; n->at >= a && t < least(b, n->at + n->length); t++) w->triangle[at + t] = (int8_t)n->key;
    }
    const int room = MOST_HITS - FILL;
    if (s->drums) {
        const size_t letters = strlen(s->drums);
        for (int i = 0, t = a; letters && t < b && count < room; i++, t += beat)
            if (s->drums[(size_t)i % letters] != '.') hit[count++] = (Hit){ t, s->drums[(size_t)i % letters], 0 };
    } else {
        for (int i = 0; i < w->drum_count && count < room; i++)
            if (w->drum[i].at >= a && w->drum[i].at < b) hit[count++] = w->drum[i];
        const size_t letters = s->hats ? strlen(s->hats) : 0;
        for (int i = 0, t = a; letters && t < b && count < room; i++, t += beat) {
            bool clear = s->hats[(size_t)i % letters] != '.';
            for (int k = 0; k < count; k++) clear = clear && abs(t - hit[k].at) >= beat * .6;
            if (clear) hit[count++] = (Hit){ t, s->hats[(size_t)i % letters], 0 };
        }
    }
    if (s->fill) {
        int kept = 0;
        for (int i = 0; i < count; i++)
            if (hit[i].at < b - FILL * beat) hit[kept++] = hit[i];
        count = kept;
        for (int i = 0; i < FILL; i++) hit[count++] = (Hit){ b - (FILL - i) * beat, 't', (uint8_t)i };
    }
    for (int i = 0; i < count; i++) put_hit(w, at + hit[i].at, &hit[i]);
    if (s->bass) {
        const size_t letters = strlen(s->bass);
        for (int i = 0, t = a; letters && t < b; i++, t += beat)
            if (s->bass[(size_t)i % letters] != '.') put_bass(w, at + t, w->chord[t].bass);
        return;
    }
    for (int i = 0; i < w->bass.count; i++) {
        const Note *n = &w->bass.note[i];
        if (n->at < a || n->at >= b || n->length <= 3) continue;
        char with = 0;
        for (int k = 0; k < count; k++)
            if (hit[k].at == n->at) with = hit[k].what;
        const bool drum = with == 's' || with == 't';
        if (strong) put_bass(w, at + n->at + (drum || with == 'k' ? AFTER_DRUM : 0), n->key % SEMITONES);
        else if (!drum) put_bass(w, at + n->at, n->key % SEMITONES);
    }
}

/* ---- Samples: sums of waves and noise, all our own. */

enum { MOST_WAVE = 16384, BLOCK = 64, SILENCE = 56 }; /* silence: the level at which they begin and end */

static double hiss(uint32_t *seed) {
    double sum = 0; /* near enough to a bell curve */
    for (int i = 0; i < 12; i++) {
        *seed = *seed * 1664525u + 1013904223u;
        sum += (*seed >> 8) / 16777216.;
    }
    return sum - 6;
}

static int make_wave(double *x, int sample, bool strong, double rate, double seconds, double tuned) {
    const int n = least(MOST_WAVE, (int)(seconds * rate));
    uint32_t seed = 5 + (uint32_t)sample;
    double before = 0, last = 0, loudest = 0;
    if (sample >= FIRST_BASS) {
        const double turn = TAU * hertz(36 + BASS_KEYS[sample - FIRST_BASS]) * tuned / rate;
        for (int i = 0; i < n; i++) x[i] = 0;
        for (int k = 1; k < 15; k++) {
            const double loud = fabs(sin(TAU / 2 * k * .21)) / pow(k, .35), dies = exp(-(1.2 + k * .9) / rate);
            double now = loud;
            for (int i = 0; i < n; i++, now *= dies) x[i] += sin(k * turn * i + k * .4) * now;
        }
    }
    for (int i = 0; i < n; i++) {
        const double t = i / rate;
        if (sample == SNARE && strong)
            x[i] = sin(TAU * (165 * t + 260 * (1 - exp(-t * 45)) / 45)) * exp(-t * 11) + .4 * sin(TAU * 331 * t) * exp(-t * 16) + .55 * hiss(&seed) * exp(-t * 20);
        if (sample == SNARE && !strong) {
            const double next = hiss(&seed); /* a little duller */
            x[i] = .9 * sin(TAU * (185 * t + 14 * (1 - exp(-t * 45)) / 45 * 10)) * exp(-t * 24) + .8 * (before + last + next) / 3 * exp(-t * 20);
            before = last, last = next;
        }
        if (sample == TOM) x[i] = sin(TAU * (120 * t + 96 * (1 - exp(-t * 25)) / 25)) * exp(-t * 11) + .15 * hiss(&seed) * exp(-t * 90);
        if (sample == KICK) x[i] = sin(TAU * (62 * t + 190 * (1 - exp(-t * 38)) / 38)) * exp(-t * 9) + .35 * hiss(&seed) * exp(-t * 160);
        loudest = fmax(loudest, fabs(x[i]));
    }
    const double loud = sample == SNARE && strong ? 80 : sample == TOM ? 52 : sample >= FIRST_BASS && strong ? 54 * .62 : 54;
    const double fades = sample == SNARE ? .02 : sample >= FIRST_BASS ? .05 : .03;
    for (int i = 0; i < n; i++) x[i] *= loud / loudest * fmin(1, (seconds - i / rate) / fades);
    return n;
}

/* The chip's samples have one bit for a step up or down. They are 16 bytes and 1, or 32 and 1, and so on. */
static int packed_size(int length) { return (length + 127) / 128 * 16 + 1; }

static void pack(const double *x, int length, uint8_t *out) {
    int level = SILENCE;
    for (int i = 0; i < packed_size(length) * 8; i++) {
        const bool up = SILENCE + (i < length ? x[i] : 0) > level;
        if (up && level <= 125) level += 2;
        else if (!up && level >= 2) level -= 2;
        if (up) out[i / 8] |= (uint8_t)(1 << i % 8);
    }
}

/* The basses get as long as the room allows. */
static bool make_samples(const Work *w, Arrangement *a, int *at, int *size) {
    static const double SECONDS[2][3] = { { .16, .18, 0 }, { .15, .18, .15 } };
    const bool strong = w->tune->strong_drums;
    const double rate = w->rom->pal ? 1662607 / 50. : CLOCK / 54;
    /* The European console's notes are lower, all but the samples. */
    const double tuned = w->rom->pal ? 1662607 / CLOCK : 1;
    bool used[SAMPLES] = { [SNARE] = true, [TOM] = true, [KICK] = strong };
    for (int t = 0; t < w->steps; t++)
        if (w->plays[t]) used[w->plays[t] - 1] = true;
    double bass = .40;
    for (;; bass -= .01) {
        int end = 0;
        for (int i = 0; i < SAMPLES; i++) {
            if (!used[i]) continue;
            at[i] = (end + BLOCK - 1) / BLOCK;
            size[i] = packed_size((int)((i < FIRST_BASS ? SECONDS[strong][i] : bass) * rate));
            end = at[i] * BLOCK + size[i];
        }
        if (end <= SAMPLE_ROOM) break;
    }
    double *wave = malloc(MOST_WAVE * sizeof *wave);
    if (!wave) return false;
    memset(a->samples, 0, sizeof a->samples);
    for (int i = 0; i < SAMPLES; i++) {
        if (!used[i]) continue;
        const int length = make_wave(wave, i, strong, rate, i < FIRST_BASS ? SECONDS[strong][i] : bass, tuned);
        pack(wave, length, a->samples + at[i] * BLOCK);
    }
    free(wave);
    return true;
}

/* ---- All of it, as registers. */

/* Everything steps back for a moment when a strong drum hits; the tune the least. */
static void step_back(Work *w) {
    static const uint8_t TUNE_BY[6] = { 3, 3, 2, 1 }, BY[6] = { 5, 4, 4, 3, 2, 1 };
    for (int t = 0; t < w->steps; t++)
        for (int c = 0; w->hit[t] && c < SQUARES; c++)
            for (int i = 0; i < 6 && t + i < w->steps; i++) {
                SquareStep *s = &w->square[c][t + i];
                if (s->volume) s->volume = (uint8_t)most(1, s->volume - (c == 1 ? TUNE_BY[i] : BY[i]));
            }
}

static void write_square(const Work *w, Arrangement *a, int c) {
    const SquareStep *square = w->square[c];
    int high = NOBODY;
    for (int t = 0; t < w->steps; t++) {
        const SquareStep *s = &square[t];
        int period = s->period;
        /* A new high part starts the wave again, which clicks: within a note it stays. */
        if (t && period >> 8 != high && s->volume && !s->starts && !s->anew && square[t - 1].volume)
            period = high << 8 | (period >> 8 > high ? 0xFF : 0);
        high = period >> 8;
        ArrangedStep *out = &a->step[t];
        out->tone[c] = (uint8_t)(s->wave << 6 | 0x30 | s->volume);
        out->period[c] = (uint16_t)period;
        if (s->anew) out->anew |= (uint8_t)(1 << c);
    }
}

static bool write_all(const Work *w, Arrangement *a) {
    int at[SAMPLES] = { 0 }, size[SAMPLES] = { 0 };
    if (!make_samples(w, a, at, size)) return false;
    for (int c = 0; c < SQUARES; c++) write_square(w, a, c);
    for (int t = 0, held = 0; t < w->steps; t++) {
        ArrangedStep *out = &a->step[t];
        const int key = w->triangle[t];
        held = t && key == w->triangle[t - 1] ? held + 1 : 0;
        if (key >= 0) out->triangle = (uint16_t)(whole(CLOCK / (32 * hertz(key + (held > 20 ? .08 * sin(held * .63) : 0)))) - 1);
        out->noise = 0x30 | w->noise[t];
        out->noise_period = w->noise_period[t];
        if (!w->plays[t]) continue;
        const int sample = w->plays[t] - 1;
        out->sample = (uint8_t)at[sample];
        out->sample_size = (uint8_t)(size[sample] >> 4);
        out->sample_rate = w->rate[t];
    }
    return true;
}

static bool make(Work *w, Arrangement *a) {
    read_chords(w);
    read_own(w);
    if (!listen(w)) return false;
    for (int i = 0; i < LINES; i++) lay_out(w, &w->line[i], w->grid[i]);
    lay_out(w, &w->bass, w->grid[LINES]);
    look_around(w);
    for (int i = 0; i < w->tune->section_count; i++) {
        const Section *s = &w->tune->sections[i];
        const int at = s->round * (w->length - w->tune->loop);
        for (int c = 0; c < SQUARES; c++)
            if (!play_part(w, c, &s->part[c], at, s->from, s->to)) return false;
        play_low(w, s, at);
    }
    step_back(w);
    return write_all(w, a);
}

bool arrange(Arrangement *a, const Tune *tune, const Rom *rom) {
    Work *w = calloc(1, sizeof *w);
    if (!w) return false;
    w->rom = rom;
    w->tune = tune;
    w->length = chords_length(tune);
    w->steps = w->length + (tune->rounds - 1) * (w->length - tune->loop);
    a->steps = w->steps;
    a->loop = tune->once ? NOBODY : tune->loop;
    const size_t length = (size_t)w->length, steps = (size_t)w->steps;
    bool made = (a->step = calloc(steps, sizeof *a->step)) != NULL;
    made = made && (w->chord = calloc(length, sizeof *w->chord)) && (w->near_keys = calloc(length, sizeof *w->near_keys));
    for (int i = 0; i <= LINES; i++) made = made && (w->grid[i] = malloc(length));
    for (int i = 0; i < 2; i++) made = made && (w->original[i] = calloc(steps, sizeof **w->original));
    for (int i = 0; i < SQUARES; i++) made = made && (w->square[i] = calloc(steps, sizeof **w->square));
    made = made && (w->triangle = malloc(steps)) && (w->noise = calloc(steps, 1)) && (w->noise_period = calloc(steps, 1));
    made = made && (w->hit = calloc(steps, 1)) && (w->plays = calloc(steps, 1)) && (w->rate = calloc(steps, 1));
    if (made) {
        memset(w->triangle, NOBODY, steps);
        for (int c = 0; c < SQUARES; c++)
            for (int t = 0; t < w->steps; t++) w->square[c][t] = (SquareStep){ 2, 0, 200, false, false };
        made = make(w, a);
    }
    free(w->chord);
    free(w->near_keys);
    for (int i = 0; i <= LINES; i++) free(w->grid[i]);
    for (int i = 0; i < 2; i++) free(w->original[i]);
    for (int i = 0; i < SQUARES; i++) free(w->square[i]);
    free(w->triangle);
    free(w->noise);
    free(w->noise_period);
    free(w->hit);
    free(w->plays);
    free(w->rate);
    free(w);
    if (!made) arrange_free(a);
    return made;
}

void arrange_free(Arrangement *a) {
    free(a->step);
    a->step = NULL;
}
