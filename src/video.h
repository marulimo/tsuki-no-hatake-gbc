#ifndef VIDEO_H
#define VIDEO_H
#include <gb/gb.h>
#include <stdbool.h>
#include <stdint.h>

#define SCREEN_COLS 20
#define SCREEN_ROWS 18
#define TEXT_BANK 8

void video_begin(void) NONBANKED;
void video_end(bool sprites) NONBANKED;
void video_map(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
               const uint8_t *tiles, const uint8_t *attributes) NONBANKED;
void video_load_font(bool color) NONBANKED;
void video_copy_crop(uint8_t *out, uint8_t tile_index) NONBANKED;

#endif
