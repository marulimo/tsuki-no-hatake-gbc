#ifndef AUDIO_H
#define AUDIO_H
#include <gb/gb.h>
#include <stdbool.h>

typedef enum { MUSIC_OFF, MUSIC_TITLE, MUSIC_FIELD, MUSIC_STORY, MUSIC_ENDING } Music;
typedef enum { SFX_CURSOR, SFX_POUR, SFX_WAVE, SFX_CHAIN, SFX_CLEAR,
    SFX_BUY, SFX_DENIED, SFX_EMPTY, SFX_PAGE } Effect;

void audio_init(bool muted);
void audio_mute(bool muted);
void audio_music(Music next);
void audio_effect(Effect effect, uint8_t strength);
void audio_tick(void);
#endif
