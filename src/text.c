#include <string.h>
#include "text.h"
#include "bank.h"

uint8_t *text_append(uint8_t *out, const uint8_t *str) NONBANKED {
    while (*str) *out++ = *str++;
    *out = 0;
    return out;
}

uint8_t *text_number(uint8_t *out, uint32_t value) NONBANKED {
    uint8_t reversed[10], n = 0;
    do {
        reversed[n++] = GL_ZERO + (uint8_t)(value % 10UL);
        value /= 10UL;
    } while (value);
    while (n) *out++ = reversed[--n];
    *out = 0;
    return out;
}

uint8_t *text_balance(uint8_t *out, uint64_t value) NONBANKED {
    uint8_t reversed[20], n = 0, digit;
    if (value <= 0xffffffffUL) return text_number(out, (uint32_t)value);
    do {
        value = bank_divide10(value, &digit);
        reversed[n++] = GL_ZERO + digit;
    } while (value);
    while (n) *out++ = reversed[--n];
    *out = 0;
    return out;
}

void text_row(uint8_t x, uint8_t y, uint8_t width, uint8_t palette, const uint8_t *str) NONBANKED {
    uint8_t tiles[SCREEN_COLS], attributes[SCREEN_COLS], n = 0;
    memset(attributes, TEXT_BANK | palette, width);
    while (n < width && str[n]) {
        tiles[n] = str[n];
        ++n;
    }
    memset(tiles + n, 0, width - n);
    video_map(x, y, width, 1, tiles, attributes);
}
