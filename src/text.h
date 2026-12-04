#ifndef TEXT_H
#define TEXT_H
#include "video.h"
#include "gen/messages.h"

uint8_t *text_append(uint8_t *out, const uint8_t *str) NONBANKED;
uint8_t *text_glyph(uint8_t *out, uint8_t glyph) NONBANKED;
uint8_t *text_number(uint8_t *out, uint32_t value) NONBANKED;
uint8_t *text_balance(uint8_t *out, uint64_t value) NONBANKED;
void text_row(uint8_t x, uint8_t y, uint8_t width, uint8_t palette, const uint8_t *str) NONBANKED;
void text_right(uint8_t x, uint8_t y, uint8_t width, uint8_t palette, uint64_t value) NONBANKED;

#endif
