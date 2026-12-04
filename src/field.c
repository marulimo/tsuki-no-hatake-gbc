#pragma bank 255

#include <gb/cgb.h>
#include <string.h>
#include "field.h"
#include "input.h"
#include "text.h"

#define BOARD_TILES 12
#define MESSAGE_TOP 13
#define PANEL_LEFT 12
#define PARTICLES 6
#define FLASH_FRAMES 4
#define PUFF_FRAMES 4
#define ANIMATION_FRAME_LIMIT 300

enum { SOIL = 144, LINE, BAR_EMPTY, BAR_FULL };
enum { INK = 0, LEAF, TOMATO, PUMPKIN, GOLD, AIR, FLASH, SLATE };
enum { IDLE, FLASHING, PUFFING };
enum { NORMAL, DETAILS, FAN_CONFIRM };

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
    // One corner, one moving air particle, and the tutorial diamond.
    0,0, 0x7e,0, 0x40,0x3e, 0x40,0x30, 0x40,0x30, 0x40,0x30, 0x40,0x30, 0,0,
    0,0, 0,0, 0x18,0x18, 0x18,0x3c, 0x08,0x3c, 0,0x18, 0,0, 0,0,
    0,0, 0,0x10, 0x10,0x38, 0x38,0x7c, 0x7c,0x7c, 0x38,0x38, 0x10,0x10, 0,0
};
static const uint8_t crop_palette[] = { INK, LEAF, LEAF, TOMATO, PUMPKIN };
static const uint8_t *const crop_name[] = {
    msg_left, msg_lettuce, msg_turnip, msg_tomato, msg_pumpkin
};
static const uint8_t next_prompt[] = { GL_A, GL_DOWN, 0 };

static Run *current;
static Crop shown[CELL_MAX];
static Harvest harvest;
static uint8_t x_at[CELL_MAX], y_at[CELL_MAX];
static uint8_t tile_buffer[9 * 16], tile_index[9], tile_attribute[9];
static uint8_t marked[CELL_MAX], cell_wave[CELL_MAX];
static uint8_t puff_from[PARTICLES], puff_to[PARTICLES], puffs;
static uint8_t cursor, size, wave, age, clock, guide, message_mode, result;
uint8_t field_anim_stage;
static uint16_t animation_start;

static uint8_t side(void) { return current->field.side; }
static uint8_t width(void) { return size << 3; }
static bool animating(void) { return field_anim_stage != IDLE; }

static void pixel(uint8_t x, uint8_t y, uint8_t color) {
    uint8_t mask = (uint8_t)(0x80u >> (x & 7u));
    uint8_t at = (((y >> 3) * size + (x >> 3)) << 4) + ((y & 7u) << 1);
    tile_buffer[at] &= ~mask;
    tile_buffer[at + 1u] &= ~mask;
    if (color & 1u) tile_buffer[at] |= mask;
    if (color & 2u) tile_buffer[at + 1u] |= mask;
}

static void frame(uint8_t extent) {
    uint8_t i, edge = extent - 2u;
    for (i = 0; i <= edge; ++i) {
        pixel(i, 0, 3);
        pixel(i, edge, 3);
    }
    for (i = 1; i < edge; ++i) {
        pixel(0, i, 3);
        pixel(edge, i, 3);
    }
}

static void air_dots(const Crop *crop) {
    uint8_t dot, x, y, a, b, color;
    if (size == 3) {
        uint8_t step = crop->need == 5 ? 4 : 5;
        x = (23u - (crop->need - 1u) * step) / 2u;
        for (dot = 0; dot < crop->need; ++dot, x += step) {
            color = dot < crop->fill ? 2 : 1;
            y = 17u + (step == 4 && (dot & 1u));
            for (b = 0; b < 5; ++b) {
                for (a = 0; a < 5; ++a) {
                    if ((a == 0 || a == 4) && (b == 0 || b == 4)) continue;
                    if (color == 1 && a > 0 && a < 4 && b > 0 && b < 4) continue;
                    pixel(x - 2u + a, y + b, color);
                }
            }
        }
    } else {
        x = (16u - crop->need * 3u) / 2u;
        if (!x) x = 1;
        for (dot = 0; dot < crop->need; ++dot, x += 3) {
            color = dot < crop->fill ? 2 : 1;
            for (b = 0; b < 3; ++b) {
                for (a = 0; a < 3; ++a) {
                    if (color == 2 || a != 1 || b != 1) pixel(x + a, 11u + b, color);
                }
            }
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
        air_dots(c);
        if (left <= 1) frame(width());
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

static void sync_field(void) {
    const Field *s = &current->field;
    uint8_t at;
    for (at = 0; at < s->n; ++at) {
        const Crop *c = &s->crop[at];
        Crop *v = &shown[at];
        if (marked[at] || v->kind != c->kind || v->need != c->need || v->fill != c->fill || v->gold != c->gold) {
            *v = *c;
            marked[at] = 0;
            paint(at, false);
        }
    }
}

static void bg_row(uint8_t x, uint8_t y, uint8_t width_tiles, uint8_t tile, uint8_t palette) {
    uint8_t ids[SCREEN_COLS], attrs[SCREEN_COLS];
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
    text_right(PANEL_LEFT, 9, 8, INK, current->bank);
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
    const Crop *c = &shown[cursor];
    uint8_t line[19], *p = line;
    if (c->gold && message_mode == DETAILS) p = text_glyph(text_append(p, msg_gold), GL_SPACE);
    p = text_glyph(text_append(p, crop_name[c->kind]), GL_SPACE);
    p = text_glyph(text_append(p, msg_left), GL_SPACE);
    text_number(p, c->need - c->fill);
    message_row(4, INK, line);
}

static void show_result(void) {
    uint8_t line[28], gain[16], *p, row = 1;
    text_append(text_number(line, harvest.count), msg_harvested);
    message_row(0, GOLD, line);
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
        message_row(1, INK, line);
        p = line;
        row = 2;
    }
    text_append(p, gain);
    message_row(row, INK, line);
    p = text_glyph(text_append(line, msg_bank), GL_SPACE);
    text_balance(text_glyph(p, GL_PLUS), (uint16_t)harvest.over + harvest.stone + harvest.saved + (harvest.clear ? current->interest : 0ULL));
    message_row(3, AIR, line);
}

static void message(void) {
    clear_message();
    if (message_mode == FAN_CONFIRM) {
        message_row(0, GOLD, msg_fan_confirm_1);
        message_row(1, INK, msg_fan_confirm_2);
        return;
    }
    if (result) {
        show_result();
        if (current->phase == DAY) describe();
        else {
            message_row(4, GOLD, current->phase == OVER ? msg_over : msg_clear);
            text_row(17, 17, 2, AIR, next_prompt);
        }
        return;
    }
    if (current->phase != DAY) {
        message_row(0, GOLD, current->phase == OVER ? msg_over : msg_clear);
        text_row(17, 17, 2, AIR, next_prompt);
        return;
    } else if (message_mode == DETAILS) {
        message_row(0, SLATE, msg_controls);
    } else if (guide == 1) {
        if (shown[5].fill == 0) {
            message_row(0, GOLD, msg_guide1_1);
            message_row(1, INK, msg_guide1_2);
        } else {
            message_row(0, GOLD, msg_guide2_1);
            message_row(1, INK, msg_guide2_2);
        }
    } else if (guide == 2) {
        message_row(0, GOLD, msg_guide3_1);
        message_row(1, INK, msg_guide3_2);
        message_row(2, INK, msg_guide3_3);
    } else if (guide == 3) {
        message_row(0, GOLD, msg_guide4_1);
        message_row(1, INK, msg_guide4_2);
        message_row(2, INK, msg_guide4_3);
    } else {
        uint8_t day = current->day;
        message_row(0, SLATE, msg_controls);
        if (day == 1) {
            message_row(1, INK, msg_day_note1_1);
            message_row(2, INK, msg_day_note1_2);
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
    describe();
}

static void cursor_sprites(void) {
    uint8_t i, x = (x_at[cursor] << 3) + 8u, y = (y_at[cursor] << 3) + 16u;
    uint8_t edge = width() - 8u, prop;
    for (i = 0; i < 4; ++i) {
        prop = (clock & 32u ? 1u : 0u) | (i & 1u ? S_FLIPX : 0u) | (i & 2u ? S_FLIPY : 0u);
        set_sprite_prop(i, prop);
        move_sprite(i, x + (i & 1u ? edge : 0u), y + (i & 2u ? edge : 0u));
    }
    if (guide && guide < 3 && !animating() && current->phase == DAY) {
        i = guide == 1 ? 5 : 10;
        move_sprite(4, (x_at[i] << 3) + 16u, (y_at[i] << 3) + 23u);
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

static void flash_wave(void) {
    uint8_t i, at, line[12], *p;
    p = text_append(text_number(line, harvest.wave_end[wave]), msg_plants);
    if (harvest.wave_end[wave] == harvest.count && harvest.count >= 2) text_glyph(p, GL_BANG);
    message_row(1, GOLD, line);
    for (i = wave_begin(); i < harvest.wave_end[wave]; ++i) {
        at = harvest.cells[i];
        marked[at] = 1;
        shown[at].fill = shown[at].need;
        paint(at, false);
    }
    age = 0;
    field_anim_stage = FLASHING;
}

static void puff_wave(void) {
    uint8_t i, j, at, to, n, adj[8], changed[CELL_MAX] = {0};
    for (i = wave_begin(); i < harvest.wave_end[wave]; ++i) {
        at = harvest.cells[i];
        n = rules_neighbors(side(), at, current->up[ITEM_ROOT1 + shown[at].kind - 1u] != 0, adj);
        shown[at].kind = 0;
        marked[at] = 0;
        paint(at, false);
        for (j = 0; j < n; ++j) {
            to = adj[j];
            if (cell_wave[to] <= wave) continue;
            ++shown[to].fill;
            changed[to] = 1;
            if (puffs < PARTICLES) {
                puff_from[puffs] = at;
                puff_to[puffs++] = to;
            }
        }
    }
    for (i = 0; i < current->field.n; ++i) {
        if (changed[i]) paint(i, false);
    }
    age = 0;
    field_anim_stage = PUFFING;
    draw_puffs();
}

static void finish_harvest(void) {
    hide_puffs();
    SCX_REG = 0;
    sync_field();
    hud_values();
    result = 1;
    message();
    field_anim_stage = IDLE;
}

static void animate(void) {
    if (field_anim_stage == FLASHING) {
        if (++age >= FLASH_FRAMES) puff_wave();
        if (harvest.count >= 5) SCX_REG = age & 1u;
    } else if (field_anim_stage == PUFFING) {
        if (++age < PUFF_FRAMES) {
            draw_puffs();
            return;
        }
        hide_puffs();
        if (++wave < harvest.waves) flash_wave();
        else finish_harvest();
    }
}

static void pour(uint8_t op) {
    uint8_t i, j, at, tank_before = current->field.tank;
    bool redraw = result || message_mode != NORMAL || guide == 1 || guide == 3;
    if (!rules_apply(current, op, &harvest)) return;
    message_mode = NORMAL;
    result = 0;
    if (guide == 1 && harvest.count && op == 5) guide = 2;
    else if (guide == 2 && harvest.count >= 2 && op == 10) guide = 3;
    else if (guide == 3) guide = 0;
    if (!harvest.count) {
        if (op == OP_RAIN) sync_field();
        else {
            shown[cursor] = current->field.crop[cursor];
            paint(cursor, false);
        }
        if (op == OP_RAIN) hud_values();
        else hud_tank(current->field.tank);
        if (redraw || current->phase != DAY) message();
        else describe();
        return;
    }
    if (op == OP_RAIN) {
        for (at = 0; at < current->field.n; ++at) ++shown[at].fill;
    } else {
        ++shown[cursor].fill;
        hud_tank(tank_before - 1u);
    }
    memset(cell_wave, 255, sizeof(cell_wave));
    for (i = 0, j = 0; i < harvest.waves; ++i) {
        for (; j < harvest.wave_end[i]; ++j) cell_wave[harvest.cells[j]] = i;
    }
    clear_message();
    message_row(0, GOLD, msg_chain);
    wave = 0;
    animation_start = input_frame();
    flash_wave();
}

static void move_cursor(uint8_t key) {
    uint8_t old = cursor, s = side();
    if (key == J_LEFT && cursor % s) --cursor;
    if (key == J_RIGHT && cursor % s < s - 1u) ++cursor;
    if (key == J_UP && cursor >= s) cursor -= s;
    if (key == J_DOWN && cursor < current->field.n - s) cursor += s;
    if (old != cursor && current->phase == DAY) {
        if (result && guide == 3) {
            result = 0;
            message();
        } else describe();
    }
}

void field_enter(Run *run) BANKED {
    uint8_t i, offset;
    current = run;
    cursor = wave = age = clock = puffs = message_mode = result = field_anim_stage = 0;
    guide = run->day == 1 && run->first && run->field.best < 4
        ? (run->field.pops ? 2 : 1) : 0;
    size = side() == 4 ? 3 : 2;
    offset = (BOARD_TILES - side() * size) / 2u;
    memcpy(shown, run->field.crop, sizeof(shown));
    memset(marked, 0, sizeof(marked));

    video_begin();
    video_load_font(true);
    set_bkg_palette(0, 8, bg_colors);
    set_sprite_palette(0, 3, sprite_colors);
    SPRITES_8x8;
    set_sprite_data(0, 3, sprites);
    set_bkg_data(SOIL, sizeof(decoration) / 16, decoration);
    // SCX shake exposes the next map column. Fill it so the edge stays dark.
    fill_bkg_rect(0, 0, 21, SCREEN_ROWS, SOIL);
    for (i = 0; i < SCREEN_ROWS; ++i) bg_row(0, i, SCREEN_COLS, SOIL, INK);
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
    if (animating()) {
        if (input_pending(J_A) || (uint16_t)(input_frame() - animation_start) >= ANIMATION_FRAME_LIMIT) {
            // Keep any skip press queued for the field.
            finish_harvest();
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
            if (key == J_A) pour(OP_RAIN);
            else if (key == J_B || key == J_SELECT) {
                message_mode = NORMAL;
                message();
            }
        } else if (key == J_A) {
            pour(cursor < 16 ? cursor : OP_TAP_HI + cursor);
        } else if (key == J_B) {
            message_mode = DETAILS;
            result = 0;
            message();
        } else if (key == J_SELECT && current->rain) {
            message_mode = FAN_CONFIRM;
            message();
        } else {
            move_cursor(key);
        }
    }
    cursor_sprites();
    return FIELD_STAY;
}
