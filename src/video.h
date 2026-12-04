#ifndef VIDEO_H
#define VIDEO_H
#include <gb/gb.h>
#include <stdbool.h>
#include <stdint.h>

#define SCREEN_COLS 20
#define SCREEN_ROWS 18
#define TEXT_BANK 8
enum { UI_TEXT, UI_ACTIVE, UI_DIM };

void video_begin(void) NONBANKED;
void video_end(bool sprites) NONBANKED;
void video_map(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
               const uint8_t *tiles, const uint8_t *attributes) NONBANKED;
void video_load_font(bool color) NONBANKED;
void video_copy_crop(uint8_t *out, uint8_t tile_index, bool compact) NONBANKED;
void video_copy_dots(uint8_t *out, uint8_t need, uint8_t fill, bool compact) NONBANKED;
void video_tall_text(uint8_t x, uint8_t y, uint8_t first, uint8_t palette, const uint8_t *str) NONBANKED;
void video_picture(uint8_t id, bool dark) NONBANKED;
void video_ui_font(void) NONBANKED;
void video_panel(void) NONBANKED;
void video_icon_colors(void) NONBANKED;
void video_icon(uint8_t id, uint8_t x, uint8_t y, uint8_t first) NONBANKED;

#endif
