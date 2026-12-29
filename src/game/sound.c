#include "sound.h"

#include <string.h>

enum { SONGS = 0x8137, PERIODS = 0x9C05, VOLUME_CURVES = 0x8B3A, BEND_CURVES = 0x8CD0, SAMPLES_AT = 0xA3D7 }; /* the last is where the original's code names its table */
enum { TONE = 0, SWEEP = 1, LOW = 2, HIGH = 3, SWITCHES = 0x15, FRAMES = 0x17 };
enum { STEADY = 0x30, STEADY_BIT = 0x10, NO_SWEEP = 0x7F };
enum { FIRST_SAMPLE = 0x5D, LAST_SAMPLE = 0x5F, STOP_TOO = 0x61, INTO_MANSION = 0x2F };
/* When the attack's tone counts, or the volume doesn't. */
enum { TONE_AT_START = 1, TONE_AT_RELEASE = 2, SOFT_RELEASE = 4 };
enum { COMMANDS = 0xD0, SETTINGS = 0xE0, SOFTER = 0xF0, LOOP_HERE = 0xFB, LOOP_HERE_TOO, CALL, REPEAT, END };

static const uint8_t FIRST_REGISTER[SOUND_CHANNELS] = { 0x00, 0x04, 0x08, 0x00, 0x0C, 0x0C };

static uint8_t peek(const Rom *rom, unsigned at) { return rom_byte(rom, 0, at); }

void sound_put(Sound *s, int reg, uint8_t value) {
    if (s->count < SOUND_WRITES) s->writes[s->count++] = (SoundWrite){ (uint8_t)reg, value };
}

/* The voice's part of the music is played by others. */
static bool elsewhere(const Sound *s, int channel) { return s->arranged && sound_is_music(s->voice[channel].id); }

/* An effect on the first square keeps the music off it. */
static bool taken(const Sound *s, int channel) { return channel == CHANNEL_SQUARE_1 && s->voice[CHANNEL_EFFECT].id; }

static void put_voice(Sound *s, int channel, int reg, uint8_t value) {
    if (!taken(s, channel) && !elsewhere(s, channel)) sound_put(s, FIRST_REGISTER[channel] + reg, value);
}

static void stop_all(Sound *s) {
    for (int i = 0; i < SOUND_CHANNELS; i++) {
        SoundVoice *v = &s->voice[i];
        v->id = v->high = 0;
        v->called = v->effect = v->rests = v->bends = false;
    }
    s->fade = s->music = 0;
    sound_put(s, 0x00, STEADY);
    sound_put(s, 0x04, STEADY);
    sound_put(s, 0x0C, STEADY);
    sound_put(s, 0x08, 0);
    s->voice[CHANNEL_TRIANGLE].high = 0xFF;
    sound_put(s, 0x0B, 0xFF);
}

/* A later one in the ROM's list goes before those that play. */
static void start_sample(Sound *s, const Rom *rom, uint8_t id) {
    if (id < s->sample) return;
    s->sample = id;
    s->sample_starts = true;
    const unsigned at = rom_word(rom, 0, SAMPLES_AT) + (id - FIRST_SAMPLE) * 4u;
    sound_put(s, SWITCHES, 0x0F);
    for (int i = 3; i >= 0; i--) sound_put(s, 0x10 + i, peek(rom, at + (unsigned)i));
    sound_put(s, SWITCHES, 0x1F);
}

static void start(Sound *s, const Rom *rom, uint8_t id) {
    if (!id || id == STOP_TOO) {
        stop_all(s);
        return;
    }
    if (id >= FIRST_SAMPLE && id <= LAST_SAMPLE) {
        start_sample(s, rom, id);
        return;
    }
    unsigned entry = SONGS + id * 3u;
    for (int more = peek(rom, entry) >> 6; more >= 0; more--, entry += 3) {
        const int channel = peek(rom, entry) & 0x1F;
        if (channel >= SOUND_CHANNELS) return;
        SoundVoice *v = &s->voice[channel];
        if (id < v->id) return; /* the higher number stays */
        v->id = 0;
        if (channel <= CHANNEL_TRIANGLE) v->transpose = 0;
        if (channel < CHANNEL_TRIANGLE) v->attack_tone = v->bend_depth = 0;
        if (channel != CHANNEL_TRIANGLE) v->high = 0;
        v->at = v->loop = (uint16_t)rom_word(rom, 0, entry + 1);
        v->left = 1;
        v->times = 0;
        v->called = v->rests = v->bends = false;
        v->effect = channel == CHANNEL_NOISE || peek(rom, v->at) < 0x10;
        put_voice(s, channel, TONE, channel == CHANNEL_TRIANGLE ? 0 : STEADY);
        put_voice(s, channel, channel == CHANNEL_TRIANGLE ? HIGH : SWEEP, channel == CHANNEL_TRIANGLE ? 0 : NO_SWEEP);
        v->id = id;
    }
    if (sound_is_music(id)) s->music = id, s->music_step = -1;
}

/* The next number of a curve: how long it holds, and what it is. */
static uint8_t curve_next(const Rom *rom, unsigned curves, uint8_t which, SoundCurve *c) {
    const unsigned curve = rom_word(rom, 0, curves + (uint8_t)(which * 2));
    for (;;) {
        const uint8_t value = peek(rom, curve + c->at);
        if (value < LOOP_HERE) return value;
        if (value == END) {
            c->at--; /* it stays at the last */
        } else if (value != REPEAT) {
            c->from = ++c->at;
        } else if (peek(rom, curve + (uint8_t)(c->at + 1)) == c->times) {
            c->at += 2;
        } else {
            c->times++;
            c->at = c->from;
        }
    }
}

static void next_volume(const Rom *rom, SoundVoice *v) {
    const uint8_t value = curve_next(rom, VOLUME_CURVES, v->curve, &v->volume_at);
    v->volume = value & 15;
    v->volume_wait = value >> 4;
}

/* How far the note is bent now. */
static int next_bend(const Rom *rom, SoundVoice *v) {
    const uint8_t value = curve_next(rom, BEND_CURVES, v->bend_curve, &v->bend_at);
    v->bend_wait = value >> 4;
    const int by = value & 8 ? (value & 15) - 16 : value & 15;
    return (int8_t)(by * v->bend_depth);
}

static uint8_t volume(const Sound *s, const SoundVoice *v) {
    if (!v->volume) return 0;
    const int left = v->volume - v->softer - v->faded - s->fade;
    return left > 0 ? (uint8_t)left : 1;
}

static uint8_t volume_now(const Sound *s, const SoundVoice *v) {
    return v->attack_tone & SOFT_RELEASE && v->left < v->release ? 2 : volume(s, v);
}

/* The high part starts the wave anew, so it is only written when it changes. */
static void put_period(Sound *s, int channel, int bend) {
    SoundVoice *v = &s->voice[channel];
    const uint16_t period = (uint16_t)(v->period + bend);
    const uint8_t high = (uint8_t)(period >> 8);
    const bool same = high == v->high && channel != CHANNEL_TRIANGLE;
    if (channel != CHANNEL_TRIANGLE) v->high = high;
    if (!same || !(v->tone & STEADY_BIT) || v->bends) put_voice(s, channel, HIGH, high);
    v->low = (uint8_t)period;
    put_voice(s, channel, LOW, v->low);
}

static void drum(Sound *s, const Rom *rom, uint8_t which) {
    static const uint8_t PLAYS[12] = { 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, FIRST_SAMPLE, FIRST_SAMPLE + 1 };
    enum { SNARE = 10, REST = 12, SNARE_NOISE = 3 };
    if (which >= REST || elsewhere(s, CHANNEL_DRUMS)) return;
    if (which == SNARE) start(s, rom, SNARE_NOISE);
    start(s, rom, PLAYS[which]);
}

static void play_note(Sound *s, const Rom *rom, int channel, uint8_t note) {
    SoundVoice *v = &s->voice[channel];
    enum { REST = 12, HELD = 0x81 };
    v->left = (uint8_t)(v->unit * ((note & 15) + 1));
    if (channel == CHANNEL_DRUMS) {
        drum(s, rom, note >> 4);
        return;
    }
    v->rests = note >> 4 == REST;
    if (channel == CHANNEL_TRIANGLE) {
        if (v->rests) {
            put_voice(s, channel, TONE, 0);
            v->high = 0xFF;
            put_voice(s, channel, HIGH, 0xFF);
            return;
        }
        /* How long it sounds, in quarters of a step. */
        uint8_t sounds = v->volume;
        if (sounds < HELD && note & 15) {
            for (int i = note & 15; i; i--) {
                sounds += v->volume;
                if (sounds >= HELD) break;
            }
            sounds += note & 15;
        }
        put_voice(s, channel, TONE, sounds);
    } else {
        if (v->rests) {
            put_voice(s, channel, TONE, STEADY | v->tone);
            return;
        }
        v->release = (uint8_t)((v->decay & 15) * v->left >> 4);
        v->faded = 0;
        v->volume_at = v->bend_at = (SoundCurve){ 0 };
        v->bend_wait = v->bend_delay;
        v->volume_wait = 1;
        if (v->curve & 0x80) v->volume_at.at = v->curve & 15;
        else next_volume(rom, v);
        const uint8_t tone = v->attack_tone & TONE_AT_START ? v->attack_tone & 0xF0 : v->tone;
        put_voice(s, channel, TONE, tone | volume_now(s, v));
    }
    enum { FIRST = 12 };
    const int up = v->transpose & 0x80 ? -(v->transpose & 15) : v->transpose;
    v->period = (uint16_t)rom_word(rom, 0, PERIODS + (uint8_t)(((note >> 4) + up + FIRST) * 2));
    v->period = (uint16_t)(v->period >> (5 - v->octave) | 0x800);
    put_period(s, channel, channel != CHANNEL_TRIANGLE && !v->bend_wait ? next_bend(rom, v) : 0);
}

/* An effect's note is the chip's own numbers. */
static void play_effect_note(Sound *s, const Rom *rom, int channel) {
    SoundVoice *v = &s->voice[channel];
    const uint8_t first = peek(rom, v->at);
    v->left = v->unit;
    put_voice(s, channel, TONE, first >> 4 | v->tone);
    if (channel == CHANNEL_NOISE) {
        v->period = 0x800 | (first & 15);
        v->at++;
    } else {
        v->period = (uint16_t)((first & 7) << 8 | 0x800 | peek(rom, v->at + 1u));
        v->at += 2;
    }
    put_period(s, channel, 0);
}

/* True if a note comes at once. */
static bool set_effect(Sound *s, const Rom *rom, int channel) {
    SoundVoice *v = &s->voice[channel];
    const uint8_t unit = peek(rom, v->at++);
    if (!unit && channel != CHANNEL_TRIANGLE) return true;
    v->unit = unit;
    if (channel == CHANNEL_NOISE) {
        v->tone = STEADY;
        return false;
    }
    if (channel != CHANNEL_TRIANGLE) {
        v->tone = peek(rom, v->at++) & 0xF0;
        const uint8_t sweep = peek(rom, v->at);
        v->bends = sweep != 0 && sweep != 0x88;
    }
    put_voice(s, channel, SWEEP, peek(rom, v->at++));
    return false;
}

static void set_decay(SoundVoice *v, uint8_t value) {
    v->decay = value & 0xF0 ? value : value | 0x10;
    v->decay_wait = v->decay >> 4;
}

static void set_attack(SoundVoice *v, uint8_t value) {
    if (value && !(value & 15)) v->tone = value;
    else v->attack_tone = value;
}

static void set_bend(const Rom *rom, SoundVoice *v) {
    const uint8_t value = peek(rom, v->at++);
    v->bend_depth = value & 15;
    v->bend_delay = value >> 4;
    v->bend_curve = peek(rom, v->at++);
}

/* The length and tone of what follows; the command is read already. */
static void set_tone(const Rom *rom, SoundVoice *v, int channel, uint8_t command) {
    v->unit = command & 15;
    if (channel == CHANNEL_DRUMS) return;
    const uint8_t value = peek(rom, v->at++);
    v->volume = value;
    if (channel == CHANNEL_TRIANGLE) return;
    v->tone = value & 0xF0;
    v->volume = v->softer = value & 15;
    v->curve = peek(rom, v->at++);
    if (v->curve & 0x80) v->volume_at.at = v->curve & 15;
    set_decay(v, peek(rom, v->at++));
}

static void set(const Rom *rom, SoundVoice *v, int channel) {
    const uint8_t command = peek(rom, v->at++);
    if (command < SETTINGS) {
        set_tone(rom, v, channel, command);
        return;
    }
    if (command >= SOFTER) {
        v->softer = command & 15;
        return;
    }
    switch (command & 15) {
    case 6:
        v->unit = peek(rom, v->at++);
        if (v->unit) break;
        v->curve = peek(rom, v->at++); /* the original runs on into the next */
        break;
    case 7: v->curve = peek(rom, v->at++); break;
    case 8: set_decay(v, peek(rom, v->at++)); break;
    case 9: set_attack(v, peek(rom, v->at++)); break;
    case 10: v->transpose = peek(rom, v->at++); break;
    case 11: set_bend(rom, v); break;
    case 12: case 13: case 14: case 15:
        set_attack(v, peek(rom, v->at++));
        set_bend(rom, v);
        set_tone(rom, v, channel, peek(rom, v->at++));
        break;
    default: v->octave = command & 15; break;
    }
}

/* The effect is over: the music gets its square back in the middle of a note. */
static void give_back(Sound *s, int channel) {
    const SoundVoice *v = &s->voice[channel];
    put_voice(s, channel, SWEEP, NO_SWEEP);
    put_voice(s, channel, LOW, v->low);
    put_voice(s, channel, HIGH, v->high);
    put_voice(s, channel, TONE, v->tone | (v->rests ? 0 : volume(s, v)));
}

/* The music changes hands in the middle of a piece. */
static void hand_over(Sound *s) {
    s->was_arranged = s->arranged;
    if (!s->music) return;
    sound_put(s, 0x08, 0); /* the triangle waits for its next note */
    for (int i = CHANNEL_SQUARE_1; i <= CHANNEL_SQUARE_2; i++)
        if (s->voice[i].id) give_back(s, i);
}

static void end(Sound *s, const Rom *rom, int channel) {
    SoundVoice *v = &s->voice[channel];
    const uint8_t id = v->id;
    const bool heard = !elsewhere(s, channel);
    v->id = v->high = 0;
    v->effect = v->rests = v->bends = false;
    if (id == INTO_MANSION) {
        stop_all(s);
        start(s, rom, MUSIC_MANSION);
    } else if (channel == CHANNEL_EFFECT && s->voice[CHANNEL_SQUARE_1].id) {
        give_back(s, CHANNEL_SQUARE_1);
    } else if (channel != CHANNEL_DRUMS && heard) {
        put_voice(s, channel, TONE, channel == CHANNEL_TRIANGLE ? 0 : STEADY);
    }
}

/* Reads on until a note, a rest or the end. */
static void read_on(Sound *s, const Rom *rom, int channel) {
    SoundVoice *v = &s->voice[channel];
    for (;;) {
        const uint8_t next = peek(rom, v->at);
        if (next == LOOP_HERE || next == LOOP_HERE_TOO) {
            v->loop = ++v->at;
        } else if (next == CALL) {
            v->called = true;
            v->back = v->at + 3;
            v->at = (uint16_t)rom_word(rom, 0, v->at + 1u);
        } else if (next == REPEAT) {
            const uint8_t times = peek(rom, v->at + 1u);
            if (times == 0xFF) {
                v->at = (uint16_t)rom_word(rom, 0, v->at + 2u);
            } else if (++v->times == times) {
                v->times = 0;
                v->at += 2;
            } else {
                v->at = v->loop;
            }
        } else if (next == END) {
            if (!v->called) {
                end(s, rom, channel);
                return;
            }
            v->called = false;
            v->at = v->back;
        } else if (v->effect) {
            if (next >= 0x10 || set_effect(s, rom, channel)) {
                play_effect_note(s, rom, channel);
                return;
            }
        } else if (next < COMMANDS) {
            v->at++;
            play_note(s, rom, channel, next);
            return;
        } else {
            set(rom, v, channel);
        }
    }
}

static void step_voice(Sound *s, const Rom *rom, int channel) {
    SoundVoice *v = &s->voice[channel];
    if (!--v->left) {
        read_on(s, rom, channel);
        return;
    }
    if (channel == CHANNEL_TRIANGLE || channel >= CHANNEL_NOISE || v->effect || v->rests) return;
    if (!--v->bend_wait) {
        v->bend_at.at++;
        put_period(s, channel, next_bend(rom, v));
    }
    if (v->curve & 0x80) { /* a plain decay, for so many steps */
        if (v->volume_at.at) v->volume_at.at--, v->faded++;
    } else if (!--v->volume_wait) {
        v->volume_at.at++;
        next_volume(rom, v);
    }
    uint8_t tone = v->tone;
    if (v->left < v->release) {
        if (!--v->decay_wait) {
            v->decay_wait = v->decay >> 4;
            v->faded++;
        }
        if (v->attack_tone & TONE_AT_RELEASE) tone = v->attack_tone & 0xF0;
    }
    put_voice(s, channel, TONE, tone | volume_now(s, v));
}

/* The drums go first, then the triangle, then the rest. */
static void step_fade(Sound *s) {
    enum { OFTEN = 0x3F };
    if (!s->fade || s->clock & OFTEN) return;
    if (++s->fade == 4) {
        stop_all(s);
    } else if (s->fade == 3) {
        s->voice[CHANNEL_DRUMS].id = 0;
    } else if (s->fade == 2) {
        s->voice[CHANNEL_TRIANGLE].id = 0;
        sound_put(s, 0x08, 0);
    }
}

void sound_start(Sound *s) {
    memset(s, 0, sizeof *s);
    sound_put(s, SWITCHES, 0x0F);
    sound_put(s, FRAMES, 0xC0);
    stop_all(s);
}

void sound_step(Sound *s, const Rom *rom, const uint8_t *asked, int count, bool sample_plays) {
    s->count = 0;
    s->sample_starts = false;
    for (int i = 0; i < count; i++) {
        if (asked[i] == SOUND_FADE) s->fade = 1;
        else start(s, rom, asked[i]);
    }
    if (!sample_plays && !s->sample_starts) s->sample = 0;
    s->clock++;
    step_fade(s);
    if (s->arranged != s->was_arranged) hand_over(s);
    if (s->music) s->music_step++;
    for (int i = 0; i < SOUND_CHANNELS; i++)
        if (s->voice[i].id) step_voice(s, rom, i);
}
