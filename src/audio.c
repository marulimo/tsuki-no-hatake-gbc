#include "audio.h"
#include <gb/isr.h>
#include "gen/audio_data.h"
#include "gen/song.h"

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
static bool mute;
static uint8_t tempo, effect_left, effect_ticks, effect_id, effect_note, effect_rank;
static uint16_t wave_pitch;
static uint8_t song_bank;
static uint8_t song_period;
static const uint8_t *song_block;

static void song_wave(void) NONBANKED __naked {
    __asm
        ld a, (_song_block)
        ld l, a
        ld a, (_song_block + 1)
        ld h, a
        // Align the copy to TIMA even if VBlank or a short critical section
        // interrupted the CPU at the overflow. Each TIMA count is 32 dots.
        ld a, (_song_period)
        add a, a
        add a, #12
        ld c, a
    1$:
        ldh a, (0x05)
        cp c
        jr c, 1$
        xor a
        ldh (0x1a), a
        // Wave RAM is accessible at its actual addresses only while inactive.
        ld a, (hl+)
        ld d, a
        ldh (0x30), a
        ld a, (hl+)
        ldh (0x31), a
        ld a, (hl+)
        ldh (0x32), a
        ld a, (hl+)
        ldh (0x33), a
        ld a, (hl+)
        ldh (0x34), a
        ld a, (hl+)
        ldh (0x35), a
        ld a, (hl+)
        ldh (0x36), a
        ld a, (hl+)
        ldh (0x37), a
        ld a, (hl+)
        ldh (0x38), a
        ld a, (hl+)
        ldh (0x39), a
        ld a, (hl+)
        ldh (0x3a), a
        ld a, (hl+)
        ldh (0x3b), a
        ld a, (hl+)
        ldh (0x3c), a
        ld a, (hl+)
        ldh (0x3d), a
        ld a, (hl+)
        ldh (0x3e), a
        ld a, (hl+)
        ldh (0x3f), a
        ld a, #0x80
        ldh (0x1a), a
        // Trigger with a 32-dot first period, then use the block's period.
        ld a, #0xf0
        ldh (0x1d), a
        ld a, #0x87
        .globl _audio_song_trigger
        _audio_song_trigger = .
        ldh (0x1e), a
        ld a, (_song_period)
        ldh (0x1d), a
        // The next Timer IRQ reloads TMA automatically. For a sample period
        // of n dots CH3 needs NR33=256-n/2, and TMA needs 256-n.
        ld a, d
        swap a
        and a, #0x0f
        add a, a
        ld d, a
        ld a, #(256 - SONG_MIN_TICKS / 2)
        sub d
        ld (_song_period), a
        add a, a
        ldh (0x06), a
        ret
    __endasm;
}

static void song_stop(void) {
    TAC_REG = 0;
    IE_REG &= (uint8_t)~TIM_IFLAG;
    IF_REG &= (uint8_t)~TIM_IFLAG;
    NR30_REG = 0;
    ENABLE_OAM_DMA;
}

static void song_timer(void) NONBANKED __critical __interrupt {
    uint8_t saved;
    if (song_bank == SONG_END_BANK && song_block == (const uint8_t *)SONG_END_ADDR) {
        song_stop();
        return;
    }
    saved = CURRENT_BANK;
    // The interrupted program's bank tracker is untouched by this temporary mapping.
    rROMB0 = song_bank;
    song_wave();
    rROMB0 = saved;
    song_block += 16;
    if (song_block == (const uint8_t *)0x8000) {
        song_block = (const uint8_t *)0x4000;
        ++song_bank;
    }
}
ISR_VECTOR(VECTOR_TIMER, song_timer)

static void song_start(void) {
    NR52_REG = 0x80;
    NR51_REG = 0x66; // CH3 recording and CH2 page effects on both sides.
    NR50_REG = 0x44;
    NR32_REG = 0x20;
    song_bank = SONG_FIRST_BANK;
    song_period = SONG_FIRST_PERIOD;
    song_block = (const uint8_t *)0x4000;
    DISABLE_OAM_DMA; // These scenes have no sprites. DMA would delay Timer IRQs.
    TMA_REG = (uint8_t)(2u * SONG_FIRST_PERIOD);
    TIMA_REG = 255;
    IF_REG &= (uint8_t)~TIM_IFLAG;
    IE_REG |= TIM_IFLAG;
    TAC_REG = 0x06;
}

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
    __asm
        .globl _audio_base_wave_ready
        _audio_base_wave_ready = .
    __endasm;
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
        if (mute) {
            if (music == MUSIC_SONG) song_stop();
            silence();
        } else if (music == MUSIC_SONG) song_start();
        else if (music != MUSIC_OFF) {
            power_on();
            rewind();
        }
    }
}

void audio_music(Music next) {
    CRITICAL {
        if (next != MUSIC_STORY && music != next) {
            if (music == MUSIC_SONG) song_stop();
            silence();
            if (next == MUSIC_SONG) {
                if (!mute) song_start();
            } else if (next != MUSIC_OFF) {
                if (!mute) power_on();
                rewind();
            }
            music = next;
        }
        if (!mute && music != MUSIC_OFF && music != MUSIC_SONG)
            NR50_REG = next == MUSIC_STORY ? 0x11 : 0x44;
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
            NR12_REG = pitch ? 0x63 : 0;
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
            NR32_REG = pitch ? 0x60 : 0;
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
    if (music == MUSIC_OFF || music == MUSIC_SONG) return;
    tempo += music == MUSIC_TITLE ? 9 : 8;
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
