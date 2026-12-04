#include <string.h>
#include "video.h"
#include "gen/font_data.h"
#include "gen/crop_data.h"

void video_begin(void) NONBANKED {
    DISPLAY_OFF;
    HIDE_WIN;
    HIDE_SPRITES;
    SCX_REG = SCY_REG = 0;
    VBK_REG = VBK_BANK_0;
}

void video_end(bool sprites) NONBANKED {
    SHOW_BKG;
    if (sprites) SHOW_SPRITES;
    DISPLAY_ON;
}

void video_map(uint8_t x, uint8_t y, uint8_t width, uint8_t height,
               const uint8_t *tiles, const uint8_t *attributes) NONBANKED {
    set_bkg_tiles(x, y, width, height, tiles);
    if (attributes) set_bkg_attributes(x, y, width, height, attributes);
}

void video_load_font(bool color) NONBANKED {
    uint8_t saved = CURRENT_BANK;
    SWITCH_ROM(BANK(font_data));
    if (color) VBK_REG = VBK_BANK_1;
    set_bkg_data(0, FONT_COUNT, font_tiles);
    VBK_REG = VBK_BANK_0;
    SWITCH_ROM(saved);
}

void video_copy_crop(uint8_t *out, uint8_t tile_index) NONBANKED {
    uint8_t saved = CURRENT_BANK;
    SWITCH_ROM(BANK(crop_data));
    memcpy(out, crop_tiles[tile_index], sizeof(crop_tiles[0]));
    SWITCH_ROM(saved);
}
