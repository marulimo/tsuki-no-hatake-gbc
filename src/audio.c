#include "audio.h"
#include "gen/audio_data.h"

typedef struct {
    const uint8_t *start, *next;
    uint8_t ticks;
} Voice;

static Voice voices[3];
static const uint8_t *const scores[] = { music_melody, music_chords, music_bass };
static const uint8_t wave[] = {
    0x89, 0xbd, 0xee, 0xfe, 0xee, 0xdc, 0xb9, 0x87,
    0x65, 0x43, 0x32, 0x21, 0x12, 0x23, 0x45, 0x67
};
static const uint16_t scale[] = { 1046, 1156, 1254, 1299, 1381, 1454, 1519, 1547 };
static const uint8_t pitches[] = { 4, 2, 1, 4, 0, 2, 0, 6, 7 };
static const uint8_t lengths[] = { 2, 5, 7, 5, 7, 5, 5, 9, 3 };
static const uint8_t segments[] = { 1, 1, 1, 3, 4, 2, 2, 3, 1 };
static const uint8_t sweeps[] = { 0, 0, 0, 1, 2, 3, 7, 7, 0 };
static Music music;
static bool mute, quiet;
static uint8_t tempo, effect_left, effect_ticks, effect_id, effect_note, effect_rank;
static uint16_t wave_pitch;

static void silence(void) {
    NR52_REG = 0;
    effect_left = effect_ticks = effect_rank = 0;
}

static void power_on(void) {
    uint8_t i;
    NR52_REG = 0x80;
    NR50_REG = 0x44;
    NR51_REG = 0x77;
    NR10_REG = 0;
    NR30_REG = 0;
    for (i = 0; i < sizeof(wave); ++i) ((volatile uint8_t *)0xff30)[i] = wave[i];
    NR30_REG = 0x80;
}

static void rewind(void) {
    uint8_t i;
    for (i = 0; i < 3; ++i) {
        voices[i].start = voices[i].next = scores[i];
        voices[i].ticks = 0;
    }
    tempo = 0;
}

void audio_init(bool muted) {
    silence();
    mute = muted;
    rewind();
}

void audio_mute(bool muted) {
    CRITICAL {
        mute = muted;
        if (mute) silence();
        else if (music != MUSIC_OFF) {
            power_on();
            rewind();
        }
    }
}

void audio_music(Music next) {
    CRITICAL {
        if (next != MUSIC_STORY && music != next) {
            if (next == MUSIC_OFF) silence();
            else {
                if (!mute) {
                    silence();
                    power_on();
                }
                rewind();
            }
            music = next;
        }
        quiet = next == MUSIC_STORY;
        if (!mute && music != MUSIC_OFF) NR50_REG = quiet ? 0x11 : 0x44;
    }
}

static void square2(uint16_t pitch, uint8_t volume, uint8_t duty) {
    NR21_REG = duty;
    NR22_REG = volume;
    __asm
        .globl _audio_ch2_frequency
        _audio_ch2_frequency = .
    __endasm;
    NR23_REG = (uint8_t)pitch;
    NR24_REG = 0x80u | (pitch >> 8);
}

static void next_effect(void) {
    uint8_t note = effect_note & 7u;
    square2(effect_id == SFX_WAVE ? wave_pitch : scale[note], 0xa2, 0x40);
    effect_note += sweeps[effect_id];
    effect_ticks = lengths[effect_id];
    --effect_left;
}

void audio_effect(Effect effect, uint8_t strength) {
    uint8_t rank = effect == SFX_EMPTY || effect == SFX_CLEAR ? 3
        : effect == SFX_CHAIN || effect == SFX_WAVE ? 2 : 1;
    CRITICAL {
        if (!mute && rank >= effect_rank) {
            if (!(NR52_REG & 0x80)) power_on();
            effect_rank = rank;
            effect_id = effect;
            effect_left = segments[effect];
            if (effect == SFX_CHAIN) effect_left += (strength >= 10) + (strength >= 20);
            effect_note = pitches[effect];
            if (effect == SFX_WAVE) wave_pitch = 1254u + 15u * strength;
            next_effect();
        }
    }
}

static void play_note(uint8_t channel, uint16_t pitch) {
    switch (channel) {
        case 0:
            NR11_REG = music == MUSIC_TITLE ? 0x40 : 0x80;
            NR12_REG = pitch ? (music == MUSIC_ENDING ? 0x42 : 0x63) : 0;
            __asm
                .globl _audio_ch1_frequency
                _audio_ch1_frequency = .
            __endasm;
            NR13_REG = (uint8_t)pitch;
            NR14_REG = 0x80u | (pitch >> 8);
            break;
        case 1:
            if (!effect_ticks) square2(pitch, pitch ? 0x42 : 0, music == MUSIC_TITLE ? 0x80 : 0x40);
            break;
        case 2:
            NR32_REG = pitch ? (music == MUSIC_ENDING ? 0x40 : 0x60) : 0;
            __asm
                .globl _audio_ch3_frequency
                _audio_ch3_frequency = .
            __endasm;
            NR33_REG = (uint8_t)pitch;
            NR34_REG = 0x80u | (pitch >> 8);
            break;
    }
}

void audio_tick(void) {
    uint8_t i;
    Voice *voice;
    const uint8_t *event;
    if (mute) return;
    if (effect_ticks && !--effect_ticks) {
        if (effect_left) next_effect();
        else {
            NR22_REG = 0;
            effect_rank = 0;
            if (music == MUSIC_OFF) silence();
        }
    }
    if (music == MUSIC_OFF) return;
    // Field and store share the original tempo. The other arrangements reuse the notes.
    tempo += music == MUSIC_ENDING ? 6 : music == MUSIC_TITLE ? 9 : 8;
    while (tempo >= 8) {
        tempo -= 8;
        for (i = 0, voice = voices; i < 3; ++i, ++voice) {
            if (voice->ticks && --voice->ticks) continue;
            event = voice->next;
            if (!event[0]) event = voice->start;
            voice->ticks = event[0];
            voice->next = event + 3;
            play_note(i, event[1] | (uint16_t)event[2] << 8);
        }
    }
}
