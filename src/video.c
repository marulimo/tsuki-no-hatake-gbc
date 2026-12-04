#include <string.h>
#include "video.h"
#include "gen/font_data.h"
#include "gen/crop_data.h"
#include "gen/scene_data.h"

#define UI_BG RGB8(16, 24, 40)
static const palette_color_t ui_colors[] = {
    UI_BG, RGB8(61, 79, 107), RGB8(120, 176, 200), RGB8(255, 239, 192),
    UI_BG, RGB8(53, 82, 114), RGB8(111, 159, 205), RGB8(120, 235, 253),
    UI_BG, RGB8(45, 54, 73), RGB8(83, 96, 114), RGB8(150, 160, 179)
};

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

void video_copy_crop(uint8_t *out, uint8_t tile_index, bool compact) NONBANKED {
    uint8_t saved = CURRENT_BANK;
    SWITCH_ROM(BANK(crop_data));
    if (compact) memcpy(out, crop_compact[tile_index], sizeof(crop_compact[0]));
    else memcpy(out, crop_wide[tile_index], sizeof(crop_wide[0]));
    SWITCH_ROM(saved);
}

void video_copy_dots(uint8_t *out, uint8_t need, uint8_t fill, bool compact) NONBANKED {
    static const uint8_t offset[] = { 0, 0, 2, 5, 9, 14 };
    uint8_t saved = CURRENT_BANK, i, index = offset[need] + (fill < need ? fill : need);
    SWITCH_ROM(BANK(crop_data));
    if (compact) {
        for (i = 0; i < sizeof(dots_compact[0]); ++i) out[32u + i] |= dots_compact[index][i];
    } else memcpy(out + 96, dots_wide[index], sizeof(dots_wide[0]));
    SWITCH_ROM(saved);
}

void video_tall_text(uint8_t x, uint8_t y, uint8_t first, uint8_t palette, const uint8_t *str) NONBANKED {
    uint8_t data[12 * 32], tiles[24], attrs[24], letters[12], count = 0, at, row, saved = CURRENT_BANK;
    const uint8_t *glyph;
    while (count < 12 && str[count]) {
        letters[count] = str[count];
        ++count;
    }
    SWITCH_ROM(BANK(font_data));
    for (at = 0; at < count; ++at) {
        glyph = font_tiles + (uint16_t)letters[at] * 16u;
        for (row = 0; row < 8; ++row)
            memset(data + (uint16_t)at * 32u + row * 4u, glyph[row * 2u], 4);
        tiles[at] = first + at * 2u;
        tiles[count + at] = tiles[at] + 1u;
    }
    SWITCH_ROM(saved);
    memset(attrs, palette, count * 2u);
    set_bkg_data(first, count * 2u, data);
    video_map(x, y, count, 2, tiles, attrs);
}

void video_ui_font(void) NONBANKED {
    set_bkg_palette(0, 3, ui_colors);
}

void video_panel(void) NONBANKED {
    video_begin();
    video_ui_font();
    fill_bkg_rect(0, 0, SCREEN_COLS, SCREEN_ROWS, 0);
    VBK_REG = VBK_BANK_1;
    fill_bkg_rect(0, 0, SCREEN_COLS, SCREEN_ROWS, TEXT_BANK | UI_TEXT);
    VBK_REG = VBK_BANK_0;
}

void video_picture(uint8_t id, bool dark) NONBANKED {
    const Picture *pic = &pictures[id];
    palette_color_t palette[28], c;
    uint8_t i, saved = CURRENT_BANK;
    SWITCH_ROM(pic->bank);
    if (dark) {
        for (i = 0; i < 28; ++i) {
            c = pic->palette[i];
            palette[i] = RGB((c & 31u) * 5u / 8u,
                ((c >> 5) & 31u) * 5u / 8u, (c >> 10) * 6u / 8u);
        }
        set_bkg_palette(1, 7, palette);
    } else {
        set_bkg_palette(1, 7, pic->palette);
    }
    set_bkg_data(0, pic->count, pic->data);
    video_map(0, 0, SCREEN_COLS, pic->rows, pic->map, pic->attrs);
    SWITCH_ROM(saved);
}

void video_icon_colors(void) NONBANKED {
    uint8_t saved = CURRENT_BANK;
    SWITCH_ROM(BANK(icon_data));
    set_bkg_palette(3, 5, icon_colors);
    SWITCH_ROM(saved);
}

void video_icon(uint8_t id, uint8_t x, uint8_t y, uint8_t first) NONBANKED {
    uint8_t tiles[4], attrs[4], i, saved = CURRENT_BANK;
    SWITCH_ROM(BANK(icon_data));
    set_bkg_data(first, 4, icon_tiles + (uint16_t)id * 64u);
    for (i = 0; i < 4; ++i) {
        tiles[i] = first + i;
        attrs[i] = icon_palettes[id];
    }
    SWITCH_ROM(saved);
    video_map(x, y, 2, 2, tiles, attrs);
}
