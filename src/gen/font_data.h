#ifndef FONT_DATA_H
#define FONT_DATA_H
#include <gb/gb.h>
#define FONT_COUNT 225
BANKREF_EXTERN(font_data)
extern const uint8_t font_tiles[FONT_COUNT * 16];
#endif
