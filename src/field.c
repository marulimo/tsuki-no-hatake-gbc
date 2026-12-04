#pragma bank 255

#include <gb/cgb.h>
#include <string.h>
#include "audio.h"
#include "field.h"
#include "input.h"
#include "text.h"

#ifdef FIELD_TEST
#ifndef TEST_DAY
#define TEST_DAY 1
#endif
void field_test_init(Run *run) BANKED {
    rules_new(run, TEST_DAY == 1 ? 20261203UL : 7919UL, false, TEST_DAY == 1);
    if (TEST_DAY != 1) {
        run->day = TEST_DAY;
        run->ura = 1;
        run->up[ITEM_TANK] = 3;
        run->up[ITEM_SILO] = 2;
        rules_start_day(run);
    }
    field_enter(run);
    audio_music(MUSIC_FIELD);
}
#endif

#define BOARD_TILES 12
#define MESSAGE_TOP 13
#define PANEL_LEFT 12
#define PARTICLES 6
#define FLASH_FRAMES 4
#define PUFF_FRAMES 4
#define PAINT_BATCH 6
#define ANIMATION_FRAME_LIMIT 300

enum { SOIL = 144, LINE, BAR_EMPTY, BAR_FULL, BIG_TEXT };
enum { INK = 0, LEAF, TOMATO, PUMPKIN, GOLD, AIR, FLASH, SLATE };
enum { IDLE, FLASHING, PUFFING, SYNCING, FAN_START, PUFF_PAINT, SETTLED };
enum { NORMAL, DETAILS, FAN_CONFIRM, WRONG_CELL };

#define DARK RGB8(16, 24, 40)
#define CREAM RGB8(255, 239, 172)
#define EARTH RGB8(64, 45, 39)
static const palette_color_t bg_colors[] = {
    DARK, RGB8(45, 59, 88), RGB8(123, 198, 252), CREAM,
    EARTH, RGB8(61, 115, 53), RGB8(151, 221, 88), RGB8(255, 250, 220),
    EARTH, RGB8(90, 162, 65), RGB8(246, 67, 64), CREAM,
    EARTH, RGB8(99, 156, 65), RGB8(255, 154, 42), CREAM,
    EARTH, RGB8(153, 97, 40), RGB8(255, 184, 51), CREAM,
    RGB8(54, 39, 34), RGB8(79, 112, 145), RGB8(106, 220, 255), CREAM,
    RGB8(50, 68, 91), RGB8(108, 158, 207), RGB8(170, 220, 254), RGB8(255, 255, 255),
    DARK, RGB8(47, 65, 96), RGB8(147, 174, 203), CREAM
};
static const palette_color_t sprite_colors[] = {
    DARK, RGB8(28, 81, 145), RGB8(65, 222, 255), RGB8(238, 255, 255),
    DARK, RGB8(40, 105, 157), RGB8(121, 198, 255), RGB8(255, 255, 255),
    DARK, RGB8(108, 69, 29), RGB8(224, 151, 59), CREAM
};
static const uint8_t decoration[] = {
    // Soil tile, divider line, and progress bar in two states (2bpp, plane 0 first).
    0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0,
    0,0, 0,0, 0,0, 0xff,0, 0xff,0, 0,0, 0,0, 0,0,
    0,0, 0xff,0, 0x81,0, 0x81,0, 0x81,0, 0x81,0, 0xff,0, 0,0,
    0,0, 0xff,0, 0x81,0x7e, 0x81,0x7e, 0x81,0x7e, 0x81,0x7e, 0xff,0, 0,0
};
static const uint8_t sprites[] = {
    // One corner, one moving air particle, and the tutorial's down arrow.
    0,0, 0x7e,0, 0x40,0x3e, 0x40,0x30, 0x40,0x30, 0x40,0x30, 0x40,0x30, 0,0,
    0,0, 0,0, 0x18,0x18, 0x18,0x3c, 0x08,0x3c, 0,0x18, 0,0, 0,0,
    0x18,0x3c, 0x18,0x3c, 0x18,0x3c, 0x7e,0xff, 0x3c,0x7e, 0x18,0x3c, 0,0x18, 0,0
};
static const uint8_t crop_palette[] = { INK, LEAF, LEAF, TOMATO, PUMPKIN };
static const uint8_t *const crop_name[] = {
    msg_left, msg_lettuce, msg_turnip, msg_tomato, msg_pumpkin
};
static const uint8_t next_prompt[] = { GL_A, GL_DOWN, 0 };
static const uint8_t flash[] = { FLASH, FLASH, FLASH, FLASH, FLASH, FLASH, FLASH, FLASH, FLASH };

static Run *current;
static Crop shown[CELL_MAX];
static Harvest harvest;
static uint8_t x_at[CELL_MAX], y_at[CELL_MAX];
static uint8_t tile_buffer[9 * 16], tile_index[9], tile_attribute[9];
static uint8_t marked[CELL_MAX], cell_wave[CELL_MAX], dirty[CELL_MAX];
static uint8_t puff_from[PARTICLES], puff_to[PARTICLES], puffs;
static uint8_t size, wave, age, clock, guide, message_mode, result, paint_at;
uint8_t field_anim_stage, field_cursor, guide_page;
static uint16_t animation_start;

static uint8_t side(void) { return current->field.side; }
static uint8_t width(void) { return size << 3; }
static bool animating(void) { return field_anim_stage != IDLE; }
static uint8_t guide_cell(void) { return guide == 1 ? 5 : 10; }

static void frame(void) {
    uint8_t column, at, y, right = (size - 1u) << 4, bottom = (size * (size - 1u)) << 4;
    for (column = 0; column < size; ++column) {
        at = column << 4;
        tile_buffer[at] = tile_buffer[at + 1u] = 0xff;
        tile_buffer[bottom + at + 12u] = tile_buffer[bottom + at + 13u] = 0xff;
    }
    for (at = 0; at <= bottom; at += (size << 4)) {
        for (y = 0; y < 16; ++y) {
            tile_buffer[at + y] |= 0x80;
            tile_buffer[at + right + y] |= 2;
        }
    }
}
static void paint(uint8_t at, bool attributes) {
    const Crop *c = &shown[at];
    uint8_t j, stage, left, count = size * size;
    uint8_t first = at * count, palette = AIR;
    memset(tile_buffer, 0, count << 4);
    if (c->kind) {
        left = c->fill < c->need ? c->need - c->fill : 0;
        stage = left <= 1 ? 2 : (c->fill ? 1 : 0);
        palette = c->gold ? GOLD : stage == 2 ? crop_palette[c->kind] : LEAF;
        video_copy_crop(tile_buffer, (c->kind - 1u) * 3u + stage, size == 2);
        video_copy_dots(tile_buffer, c->need, c->fill, size == 2);
        if (left <= 1) frame();
    }
    // The last pixel of each tile row/column belongs to the soil divider.
    for (j = size - 1u; j < count; j += size) {
        uint8_t row;
        for (row = 0; row < 16; row += 2) {
            tile_buffer[j * 16u + row] |= 1;
            tile_buffer[j * 16u + row + 1u] &= 0xfe;
        }
    }
    for (j = count - size; j < count; ++j) {
        tile_buffer[j * 16u + 14u] = 0xff;
        tile_buffer[j * 16u + 15u] = 0;
    }
    for (j = 0; j < count; ++j) {
        tile_index[j] = first + j;
        tile_attribute[j] = marked[at] ? FLASH : (j >= count - size ? AIR : palette);
    }
    set_bkg_data(first, count, tile_buffer);
    if (attributes) {
        video_map(x_at[at], y_at[at], size, size, tile_index, tile_attribute);
    } else {
        set_bkg_attributes(x_at[at], y_at[at], size, size, tile_attribute);
    }
}

static bool sync_field(void) {
    const Field *s = &current->field;
    uint8_t at, painted = 0;
    while (paint_at < s->n && painted < PAINT_BATCH) {
        at = paint_at++;
        const Crop *c = &s->crop[at];
        Crop *v = &shown[at];
        if (marked[at] || v->kind != c->kind || v->need != c->need || v->fill != c->fill || v->gold != c->gold) {
            *v = *c;
            marked[at] = 0;
            paint(at, false);
            ++painted;
        }
    }
    return paint_at == s->n;
}

static void bg_row(uint8_t x, uint8_t y, uint8_t width_tiles, uint8_t tile, uint8_t palette) {
    uint8_t ids[SCREEN_COLS + 1], attrs[SCREEN_COLS + 1];
    memset(ids, tile, width_tiles);
    memset(attrs, palette, width_tiles);
    video_map(x, y, width_tiles, 1, ids, attrs);
}

static void hud_labels(void) {
    uint8_t line[21];
    text_append(text_number(line, current->day), msg_day);
    text_row(PANEL_LEFT, 0, 8, INK, line);
    text_row(PANEL_LEFT, 1, 8, SLATE, msg_score);
    text_row(PANEL_LEFT, 3, 8, SLATE, msg_goal);
    text_right(PANEL_LEFT, 4, 8, INK, rules_goal(current));
    text_row(PANEL_LEFT, 6, 8, SLATE, msg_tank);
    text_row(PANEL_LEFT, 8, 8, SLATE, msg_bank);
}

static void hud_tank(uint8_t tank) {
    text_right(PANEL_LEFT, 7, 8, INK, tank);
}

static void hud_bank(void) {
    uint8_t digits[21], line[9], n, integer, decimals, scale;
    const uint8_t *unit;
    uint8_t *p = line;
    if (current->bank < 100000000UL) {
        text_right(PANEL_LEFT, 9, 8, INK, current->bank);
        return;
    }
    n = text_balance(digits, current->bank) - digits;
    if (n > 16) {
        scale = 16;
        unit = msg_unit_kei;
    } else if (n > 12) {
        scale = 12;
        unit = msg_unit_chou;
    } else {
        scale = 8;
        unit = msg_unit_oku;
    }
    integer = n - scale;
    decimals = 7u - integer - strlen((const char *)unit);
    if (decimals > 2) decimals = 2;
    memcpy(p, digits, integer);
    p += integer;
    if (decimals) {
        *p++ = GL_DOT;
        memcpy(p, digits + integer, decimals);
        p += decimals;
    }
    n = text_append(p, unit) - line;
    if (n < 8) text_row(PANEL_LEFT, 9, 8u - n, INK, NULL);
    text_row(SCREEN_COLS - n, 9, n, INK, line);
}

static void hud_values(void) {
    uint8_t line[4], ids[8], attrs[8], i, progress;
    uint32_t goal = rules_goal(current), score = current->field.score;
    text_right(PANEL_LEFT, 2, 8, INK, score);
    progress = score >= goal ? 8 : (uint8_t)(score * 8UL / goal);
    for (i = 0; i != 8; ++i) {
        ids[i] = i < progress ? BAR_FULL : BAR_EMPTY;
        attrs[i] = i < progress ? AIR : SLATE;
    }
    video_map(PANEL_LEFT, 5, 8, 1, ids, attrs);
    hud_tank(current->field.tank);
    hud_bank();
    line[0] = 0;
    text_row(PANEL_LEFT, 10, 8, SLATE, current->rain ? msg_fan : line);
    if (current->rain) {
        line[0] = GL_TIMES;
        text_number(line + 1, current->rain);
    }
    text_row(18, 11, 2, INK, line);
}

static void message_row(uint8_t row, uint8_t palette, const uint8_t *line) {
    text_row(1, MESSAGE_TOP + row, 18, palette, line);
}

static void clear_message(void) {
    uint8_t i;
    for (i = 0; i < 5; ++i) message_row(i, INK, (const uint8_t *)"");
}

static void describe(void) {
    const Crop *c = &shown[field_cursor];
    uint8_t line[19], *p = line;
    if (c->gold && message_mode == DETAILS) p = text_glyph(text_append(p, msg_gold), GL_SPACE);
    p = text_glyph(text_append(p, crop_name[c->kind]), GL_SPACE);
    p = text_glyph(text_append(p, msg_left), GL_SPACE);
    text_number(p, c->need - c->fill);
    message_row(4, INK, line);
}

static void show_result(void) {
    uint8_t line[28], gain[16], *p, row = 1;
    if (harvest.clear) {
        message_row(0, FLASH, NULL);
        message_row(1, FLASH, NULL);
        video_tall_text(4, MESSAGE_TOP, BIG_TEXT, FLASH, msg_goal_hit);
        row = 2;
    } else if (harvest.count >= 5) {
        p = text_append(text_number(line, harvest.count), msg_plants);
        text_glyph(text_glyph(p, GL_BANG), GL_BANG);
        message_row(0, FLASH, NULL);
        message_row(1, FLASH, NULL);
        video_tall_text(1, MESSAGE_TOP, BIG_TEXT, FLASH, line);
        row = 2;
    } else {
        text_append(text_number(line, harvest.count), msg_harvested);
        message_row(0, FLASH, line);
    }
    p = text_number(text_append(line, msg_dots), harvest.base);
    p = text_glyph(p, GL_TIMES);
    p = text_append(text_number(p, harvest.count), msg_plants);
    p = text_number(text_glyph(p, GL_TIMES), POINTS_PER_DOT);
    if (harvest.bonus2 != 2) {
        p = text_number(text_glyph(p, GL_TIMES), harvest.bonus2 >> 1);
        if (harvest.bonus2 & 1u) p = text_number(text_glyph(p, GL_DOT), 5);
    }
    gain[0] = GL_SPACE;
    gain[1] = GL_EQUALS;
    gain[2] = GL_SPACE;
    gain[3] = GL_PLUS;
    text_number(gain + 4, harvest.gain);
    if (p - line + strlen((const char *)gain) > 18) {
        message_row(row++, INK, line);
        p = line;
    }
    text_append(p, gain);
    message_row(row, INK, line);
    if (harvest.clear) {
        p = text_number(text_glyph(text_append(line, msg_transfer), GL_SPACE), harvest.saved);
        text_append(text_glyph(p, GL_SPACE), msg_bank_in);
        message_row(4, INK, line);
        text_row(17, 17, 2, INK, next_prompt);
        return;
    }
    p = text_glyph(text_append(line, msg_bank), GL_SPACE);
    text_number(text_glyph(p, GL_PLUS), (uint16_t)harvest.over + harvest.stone);
    message_row(row + 1u, INK, line);
}

static void message(void) {
    clear_message();
    if (message_mode == FAN_CONFIRM) {
        message_row(0, FLASH, msg_fan_confirm_1);
        message_row(1, INK, msg_fan_confirm_2);
        return;
    }
    if (result) {
        show_result();
        if (harvest.clear) return;
        if (current->phase == DAY && harvest.count < 5) describe();
        else if (current->phase != DAY) {
            message_row(4, FLASH, current->phase == OVER ? msg_over : msg_clear);
            text_row(17, 17, 2, FLASH, next_prompt);
        }
        return;
    }
    if (current->phase != DAY) {
        message_row(0, FLASH, current->phase == OVER ? msg_over : msg_clear);
        text_row(17, 17, 2, INK, next_prompt);
        return;
    } else if (message_mode == DETAILS) {
        message_row(0, SLATE, msg_controls);
    } else if (guide == 1) {
        if (shown[5].fill == 0) {
            message_row(0, FLASH, msg_guide1_1);
            message_row(1, INK, msg_guide1_2);
            message_row(2, INK, msg_guide1_3);
        } else {
            message_row(0, FLASH, msg_guide2_1);
            message_row(1, INK, msg_guide2_2);
            message_row(2, INK, msg_guide2_3);
            message_row(3, INK, msg_guide_frame_1);
            message_row(4, INK, msg_guide_frame_2);
            if (message_mode != WRONG_CELL) return;
        }
    } else if (guide == 2) {
        if (guide_page == 1) {
            message_row(0, INK, msg_guide3_1);
            message_row(1, INK, msg_guide3_2);
            message_row(2, INK, msg_guide3_3);
            message_row(3, FLASH, msg_fwd);
        } else {
            message_row(0, INK, msg_guide3_next_1);
            message_row(1, INK, msg_guide3_next_2);
            message_row(2, FLASH, msg_guide3_next_3);
        }
    } else if (guide == 3) {
        message_row(0, INK, msg_guide4_1);
        message_row(1, INK, msg_guide4_2);
        message_row(2, INK, msg_guide4_3);
        message_row(3, INK, msg_guide4_end);
    } else {
        uint8_t day = current->day;
        message_row(0, SLATE, msg_controls);
        if (day == 1) {
            message_row(1, INK, msg_day_note1_1);
            message_row(2, INK, msg_day_note1_2);
            message_row(3, INK, msg_day_note1_3);
        }
        if (day == 3) message_row(1, INK, msg_day_note3);
        if (day == 5) {
            message_row(1, INK, msg_day_note5_1);
            message_row(2, INK, msg_day_note5_2);
        }
        if (day == 7) {
            message_row(1, INK, msg_day_note7_1);
            message_row(2, INK, msg_day_note7_2);
        }
    }
    if (message_mode == WRONG_CELL) message_row(3, FLASH, msg_guide_wrong);
    describe();
}

static void cursor_sprites(void) {
    uint8_t i, x = (x_at[field_cursor] << 3) + 8u, y = (y_at[field_cursor] << 3) + 16u;
    uint8_t edge = width() - 8u, prop;
    for (i = 0; i < 4; ++i) {
        prop = (clock & 32u ? 1u : 0u) | (i & 1u ? S_FLIPX : 0u) | (i & 2u ? S_FLIPY : 0u);
        set_sprite_prop(i, prop);
        move_sprite(i, x + (i & 1u ? edge : 0u), y + (i & 2u ? edge : 0u));
    }
    if (guide && guide < 3 && !(clock & 16u) && !animating() && current->phase == DAY) {
        i = guide_cell();
        move_sprite(4, (x_at[i] << 3) + 16u, (y_at[i] << 3) + 18u);
    } else hide_sprite(4);
}

static void draw_puffs(void) {
    uint8_t i, from, to;
    int8_t dx, dy;
    for (i = 0; i < puffs; ++i) {
        from = puff_from[i];
        to = puff_to[i];
        dx = ((int8_t)x_at[to] - (int8_t)x_at[from]) * (8 / PUFF_FRAMES);
        dy = ((int8_t)y_at[to] - (int8_t)y_at[from]) * (8 / PUFF_FRAMES);
        move_sprite(5u + i,
            (x_at[from] << 3) + 4u + width() / 2u + dx * (age + 1u),
            (y_at[from] << 3) + 12u + width() / 2u + dy * (age + 1u));
    }
}

static void hide_puffs(void) {
    uint8_t i;
    for (i = 0; i < puffs; ++i) hide_sprite(5u + i);
    puffs = 0;
}

static uint8_t wave_begin(void) { return wave ? harvest.wave_end[wave - 1u] : 0; }

static void wave_number(void) {
    uint8_t line[12], *p;
    bool last = harvest.wave_end[wave] == harvest.count;
    p = text_append(text_number(line, harvest.wave_end[wave]), msg_plants);
    if (last && harvest.count >= 2) p = text_glyph(p, GL_BANG);
    if (last && harvest.count >= 5) text_glyph(p, GL_BANG);
    message_row(1, last && harvest.count >= 5 ? FLASH : INK, line);
}

static void flash_wave(void) {
    audio_effect(SFX_WAVE, wave);
    paint_at = wave_begin();
    if (wave) wave_number();
    age = 0;
    field_anim_stage = FLASHING;
}

static void puff_wave(void) {
    uint8_t i, j, at, to, n, adj[8];
    memset(dirty, 0, sizeof(dirty));
    for (i = wave_begin(); i < harvest.wave_end[wave]; ++i) {
        at = harvest.cells[i];
        n = rules_neighbors(side(), at, current->up[ITEM_ROOT1 + shown[at].kind - 1u] != 0, adj);
        shown[at].kind = 0;
        marked[at] = 0;
        dirty[at] = 1;
        for (j = 0; j < n; ++j) {
            to = adj[j];
            if (cell_wave[to] <= wave) continue;
            ++shown[to].fill;
            dirty[to] = 1;
            if (puffs < PARTICLES) {
                puff_from[puffs] = at;
                puff_to[puffs++] = to;
            }
        }
    }
    paint_at = 0;
    field_anim_stage = PUFF_PAINT;
}

static void start_sync(void) {
    hide_puffs();
    SCX_REG = 0;
    paint_at = 0;
    field_anim_stage = SYNCING;
}

static void finish_harvest(void) {
    hud_values();
    result = harvest.count && guide != 2;
    if (harvest.clear) audio_effect(SFX_CLEAR, 0);
    else if (harvest.lost || harvest.spare) audio_effect(SFX_EMPTY, 0);
    else if (harvest.count >= 5) audio_effect(SFX_CHAIN, harvest.count);
    if (guide == 2) field_cursor = guide_cell();
    message();
    field_anim_stage = IDLE;
}

static void animate(void) {
    uint8_t at, end, painted = 0;
    if (field_anim_stage == FLASHING) {
        end = harvest.wave_end[wave];
        while (paint_at < end && painted++ < PAINT_BATCH) {
            at = harvest.cells[paint_at++];
            marked[at] = 1;
            shown[at].fill = shown[at].need;
            paint(at, false);
        }
        if (paint_at == end && ++age >= FLASH_FRAMES) puff_wave();
        if (harvest.count >= 5) SCX_REG = (clock & 1u) ? 2 : 0;
    } else if (field_anim_stage == PUFF_PAINT) {
        while (paint_at < current->field.n && painted < PAINT_BATCH) {
            at = paint_at++;
            if (dirty[at]) {
                paint(at, false);
                ++painted;
            }
        }
        if (paint_at == current->field.n) {
            age = 0;
            field_anim_stage = PUFFING;
            draw_puffs();
        }
    } else if (field_anim_stage == PUFFING) {
        if (++age < PUFF_FRAMES) {
            draw_puffs();
            return;
        }
        hide_puffs();
        if (++wave < harvest.waves) flash_wave();
        else start_sync();
    }
}

static void pour(uint8_t op) {
    uint8_t i, j, at, tank_before = current->field.tank;
    const Crop *picked = &shown[field_cursor];
    bool redraw = result || message_mode != NORMAL || guide == 1 || guide == 3;
    if (op != OP_RAIN && picked->fill + 1u >= picked->need) {
        // Light the poured cell before calculating the rest of the cascade.
        set_bkg_attributes(x_at[field_cursor], y_at[field_cursor], size, size, flash);
    }
    if (!rules_apply(current, op, &harvest)) return;
    if (op != OP_RAIN) audio_effect(SFX_POUR, 0);
    message_mode = NORMAL;
    result = 0;
    if (guide == 1 && harvest.count && op == 5) {
        guide = 2;
        guide_page = 1;
    } else if (guide == 2 && harvest.count >= 2 && op == 10) {
        guide = 3;
        guide_page = 0;
    }
    else if (guide == 3) guide = 0;
    if (!harvest.count) {
        if (op == OP_RAIN) {
            start_sync();
        } else {
            shown[field_cursor] = current->field.crop[field_cursor];
            paint(field_cursor, false);
            hud_tank(current->field.tank);
            if (harvest.lost || harvest.spare) audio_effect(SFX_EMPTY, 0);
            if (current->phase != DAY) field_anim_stage = SETTLED;
            else if (redraw) message();
            else describe();
        }
        return;
    }
    if (op == OP_RAIN) {
        for (at = 0; at < current->field.n; ++at) ++shown[at].fill;
    } else {
        ++shown[field_cursor].fill;
    }
    wave = 0;
    animation_start = input_frame();
    if (op != OP_RAIN) hud_tank(tank_before - 1u);
    memset(cell_wave, 255, sizeof(cell_wave));
    for (i = 0, j = 0; i < harvest.waves; ++i) {
        for (; j < harvest.wave_end[i]; ++j) cell_wave[harvest.cells[j]] = i;
    }
    clear_message();
    message_row(0, FLASH, msg_chain);
    flash_wave();
    wave_number();
}

static void move_cursor(uint8_t key) {
    uint8_t old = field_cursor, s = side();
    if (key == J_LEFT && field_cursor % s) --field_cursor;
    if (key == J_RIGHT && field_cursor % s < s - 1u) ++field_cursor;
    if (key == J_UP && field_cursor >= s) field_cursor -= s;
    if (key == J_DOWN && field_cursor < current->field.n - s) field_cursor += s;
    if (old != field_cursor && current->phase == DAY) {
        audio_effect(SFX_CURSOR, 0);
        if ((result && guide >= 2) || message_mode == WRONG_CELL) {
            result = 0;
            message_mode = NORMAL;
            message();
        } else describe();
    }
}

void field_enter(Run *run) BANKED {
    uint8_t i, offset;
    current = run;
    field_cursor = wave = age = clock = puffs = message_mode = result = field_anim_stage = 0;
    guide = run->day == 1 && run->first && run->field.best < 4
        ? (run->field.pops ? 2 : 1) : 0;
    guide_page = guide == 2 ? 1 : 0;
    if (guide && run->phase == DAY) field_cursor = guide_cell();
    size = side() == 4 ? 3 : 2;
    offset = (BOARD_TILES - side() * size) / 2u;
    memcpy(shown, run->field.crop, sizeof(shown));
    memset(marked, 0, sizeof(marked));

    video_begin();
    set_bkg_palette(0, 8, bg_colors);
    set_sprite_palette(0, 3, sprite_colors);
    SPRITES_8x8;
    set_sprite_data(0, 3, sprites);
    set_bkg_data(SOIL, sizeof(decoration) / 16, decoration);
    // SCX shake exposes the next map column. Fill it so the edge stays dark.
    for (i = 0; i < SCREEN_ROWS; ++i) bg_row(0, i, SCREEN_COLS + 1, SOIL, INK);
    bg_row(0, 12, SCREEN_COLS, LINE, SLATE);
    for (i = 0; i < run->field.n; ++i) {
        x_at[i] = offset + (i % side()) * size;
        y_at[i] = offset + (i / side()) * size;
        paint(i, true);
    }
    for (i = 0; i < 4; ++i) set_sprite_tile(i, 0);
    set_sprite_tile(4, 2);
    set_sprite_prop(4, 2);
    for (i = 0; i < PARTICLES; ++i) {
        set_sprite_tile(5u + i, 1);
        set_sprite_prop(5u + i, 1);
        hide_sprite(5u + i);
    }
    hud_labels();
    hud_values();
    message();
    cursor_sprites();
    video_end(true);
}

uint8_t field_frame(void) BANKED {
    uint8_t key;
    ++clock;
    if (field_anim_stage == FAN_START) {
        pour(OP_RAIN);
    } else if (field_anim_stage == SETTLED) {
        message();
        field_anim_stage = IDLE;
    } else if (field_anim_stage == SYNCING) {
        if (sync_field()) finish_harvest();
    } else if (animating()) {
        if (input_pending(J_A) || (uint16_t)(input_frame() - animation_start) >= ANIMATION_FRAME_LIMIT) {
            // Keep any skip press queued for the field.
            start_sync();
        } else {
            animate();
        }
    } else {
        key = input_next();
        if (current->phase != DAY) {
            if (key == J_A || key == J_START) return FIELD_FINISHED;
        } else if (key == J_START) {
            return FIELD_PAUSE;
        } else if (message_mode == FAN_CONFIRM) {
            if (key == J_A) {
                audio_effect(SFX_POUR, 0);
                set_bkg_attributes(x_at[field_cursor], y_at[field_cursor], size, size, flash);
                marked[field_cursor] = 1;
                message_row(0, FLASH, msg_fan);
                message_row(1, INK, NULL);
                field_anim_stage = FAN_START;
            }
            else if (key == J_B || key == J_SELECT) {
                message_mode = NORMAL;
                message();
            }
        } else if (key == J_A) {
            if (guide == 2 && guide_page == 1) {
                guide_page = 2;
                message();
            } else if (guide && guide < 3 && field_cursor != guide_cell()) {
                message_mode = WRONG_CELL;
                result = 0;
                audio_effect(SFX_DENIED, 0);
                message();
            } else pour(field_cursor < 16 ? field_cursor : OP_TAP_HI + field_cursor);
        } else if (key == J_B) {
            message_mode = DETAILS;
            result = 0;
            message();
        } else if (key == J_SELECT && current->rain) {
            message_mode = FAN_CONFIRM;
            message();
            // Let the prompt reach the LCD before accepting a new A edge.
            // Other buffered field input stays in order.
            vsync();
            input_discard_button(J_A);
        } else {
            move_cursor(key);
        }
    }
    cursor_sprites();
    return FIELD_STAY;
}
