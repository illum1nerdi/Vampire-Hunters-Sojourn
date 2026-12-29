#include "speaker.h"

#include <SDL3/SDL.h>

#include "game/band.h"
#include "game/chip.h"
#include "game/sound.h"

/* How much waits for the card, in sounds: enough that a late step isn't heard. */
enum { WAITS = CHIP_RATE / 20, TOO_MUCH = CHIP_RATE / 4 };
#define LOUDNESS 2.0f

static Sound sound;
static Chip chip;
static Band band;
static bool has_band;
static SDL_AudioStream *stream;

static void to_chip(void) {
    for (int i = 0; i < sound.count; i++) chip_write(&chip, sound.writes[i].reg, sound.writes[i].value);
}

static void fill(void) {
    static const float silence[WAITS];
    SDL_PutAudioStreamData(stream, silence, sizeof silence);
}

void speaker_start(const Rom *rom, bool mute) {
    const SDL_AudioSpec spec = { SDL_AUDIO_F32, 1, CHIP_RATE };
    chip_start(&chip, rom->pal);
    has_band = band_open(&band, rom);
    sound_start(&sound);
    to_chip();
    if (mute) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!stream) {
        SDL_Log("No sound: %s", SDL_GetError());
        return;
    }
    fill();
    SDL_SetAudioStreamGain(stream, LOUDNESS);
    SDL_ResumeAudioStreamDevice(stream);
}

void speaker_step(const Rom *rom, const uint8_t *asked, int count, bool arranged) {
    static float made[CHIP_ROOM];
    sound.arranged = arranged && has_band;
    sound_step(&sound, rom, asked, count, chip_sample_plays(&chip));
    if (has_band) {
        band_step(&band, &sound);
        chip_samples(&chip, band_samples(&band, &sound));
    }
    to_chip();
    const int size = chip_step(&chip, rom, made) * (int)sizeof *made;
    if (!stream) return;
    const int waiting = SDL_GetAudioStreamQueued(stream) / (int)sizeof *made;
    if (waiting > TOO_MUCH) SDL_ClearAudioStream(stream); /* the card stood still */
    if (waiting == 0 || waiting > TOO_MUCH) fill();
    /* The card's clock and the game's differ a little, so the speed gives way a little. */
    const float off = (float)(waiting - WAITS) / WAITS;
    SDL_SetAudioStreamFrequencyRatio(stream, 1 + 0.005f * SDL_clamp(off, -1.0f, 1.0f));
    SDL_PutAudioStreamData(stream, made, size);
}

void speaker_stop(void) {
    SDL_DestroyAudioStream(stream);
    stream = NULL;
    if (has_band) band_close(&band);
    has_band = false;
}
