#pragma bank 255

#include <string.h>
#include "audio.h"
#include "shop.h"
#include "text.h"
#include "gen/shop_text.h"
#include "gen/scene_data.h"

static const uint8_t icons[ITEM_COUNT] = {
    ICON_TANK, ICON_PUMP, ICON_GOLD, ICON_FAN,
    ICON_FERT, ICON_FERT, ICON_FERT, ICON_FERT, ICON_ROOT, ICON_ROOT, ICON_ROOT, ICON_ROOT,
    ICON_SPARE, ICON_DEW, ICON_BASKET, ICON_JAR, ICON_LENS, ICON_SILO, ICON_PUMP2,
    ICON_BEE, ICON_CROW, ICON_CART, ICON_VANE, ICON_LOAM, ICON_NET, ICON_STONE
};
static const uint8_t pointer[] = { GL_DIAMOND, 0 };
static const uint8_t bottle[] = {
    0,0, 0x18,0x18, 0x18,0x18, 0x3c,0x3c, 0x34,0x34, 0x34,0x34, 0x3c,0x3c, 0,0
};
static Run *current;
uint8_t shop_choice;
static uint8_t info_page, greeting_row, greeting_age, denied;

static uint8_t offer_row(uint8_t i) { return 2u + i * 2u; }
static uint8_t choice_row(uint8_t i) {
    if (i == current->offer_count) return 12;
    if (i > current->offer_count) return 13;
    return offer_row(i);
}

static bool can_mix(void) {
    return rules_can_reroll(current) && current->bank >= rules_reroll_price(current);
}

static void draw_greeting(void) {
    uint8_t day = current->day <= 6 ? current->day : 0;
    text_row(1, 1, 18, UI_DIM, shop_say[day][greeting_row]);
}

static void description(void) {
    uint8_t i, id, group, line[19], *p;
    const uint8_t *row;
    for (i = 14; i < 18; ++i) text_row(1, i, 18, UI_TEXT, 0);
    if (shop_choice < current->offer_count) {
        id = current->offers[shop_choice].id;
        group = item_rules[id].group;
        for (i = 0; i < 3; ++i) {
            row = item_info[id][info_page][i];
            if (group && row) {
                text_append(line, row);
                for (p = line; *p; ++p) {
                    if (*p == GL_ZERO) *p += rules_group_max(current, group);
                }
                row = line;
            }
            text_row(1, 14 + i, 18, UI_TEXT, row);
        }
        if (item_info[id][1][0]) text_row(1, 17, 18, UI_ACTIVE, msg_shop_more);
        if (rules_can_buy(current, shop_choice)) text_row(14, 17, 5, UI_ACTIVE, msg_shop_buy);
        else if (rules_can_stock(current, shop_choice)) {
            text_row(1, 17, 18, UI_ACTIVE, msg_short_bank);
            if (item_info[id][1][0]) text_row(13, 17, 6, UI_ACTIVE, msg_shop_more_short);
        }
    } else if (shop_choice == current->offer_count + 1u) {
        p = text_append(text_number(line, current->day + 1u), msg_day);
        text_append(text_glyph(p, GL_SPACE), msg_goal);
        text_row(1, 14, 18, UI_TEXT, line);
        text_right(10, 15, 9, UI_ACTIVE,
            (current->hard ? hard_goal : normal_goal)[current->day + 1u]);
        if (current->day == NORMAL_DAYS) text_row(1, 17, 18, UI_DIM, msg_carry);
        text_row(12, 17, 7, UI_ACTIVE, msg_fwd);
    } else if (can_mix()) {
        text_row(1, 17, 18, UI_ACTIVE, msg_shop_mix);
    } else if (rules_can_reroll(current)) {
        text_row(1, 17, 18, UI_ACTIVE, msg_short_bank);
    }
    if (denied == 2) text_row(1, 17, 18, UI_ACTIVE, msg_unavailable);
}

static void draw_selection(void) {
    text_row(0, choice_row(shop_choice), 1, UI_ACTIVE, pointer);
    description();
}

static void draw_price(uint8_t y, uint8_t palette, uint32_t price) {
    uint8_t digits[11], start, tile = 20;
    text_number(digits, price);
    start = 20u - strlen((const char *)digits);
    video_map(start - 1u, y, 1, 1, &tile, &palette);
    text_row(start, y, 20u - start, palette, digits);
}

static void draw_shop(void) {
    uint8_t i, id, y, palette, level, max, line[12], goal[11], balance[21], *p;
    video_panel();
    video_icon_colors();
    set_bkg_data(20, 1, bottle);
    i = text_balance(balance, current->bank) - balance;
    if (i <= 12) text_row(0, 0, 7, UI_ACTIVE, msg_shop);
    if (i <= 9) text_row(7, 0, 3, UI_TEXT, msg_bank);
    else if (i > 12 && i <= 17) text_row(0, 0, 3, UI_TEXT, msg_bank);
    text_row(20u - i, 0, i, UI_TEXT, balance);
    draw_greeting();
    for (i = 0; i < current->offer_count; ++i) {
        id = current->offers[i].id;
        y = offer_row(i);
        palette = rules_can_buy(current, i) ? UI_TEXT : UI_DIM;
        video_icon(icons[id], 1, y, i * 4u);
        text_row(3, y, 17, palette, item_names[id]);
        level = id == ITEM_RAIN ? current->rain : current->up[id];
        max = item_rules[id].max + (id == ITEM_RAIN ? current->up[ITEM_VANE] : 0);
        if (current->offers[i].sold || level >= max) {
            text_row(3, y + 1u, 8, UI_DIM, msg_sold);
        } else if (max > 1) {
            p = text_number(text_glyph(text_append(line, msg_level), GL_SPACE), level);
            text_number(text_glyph(p, GL_SLASH), max);
            text_row(3, y + 1u, 8, palette, line);
        }
        if (!current->offers[i].sold && level < max)
            draw_price(y, palette, rules_price(current, id));
    }
    palette = can_mix() ? UI_TEXT : UI_DIM;
    text_row(3, 12, 16, palette, msg_reroll);
    draw_price(12, palette, rules_reroll_price(current));
    text_row(3, 13, 5, UI_TEXT, msg_next_day);
    i = 20u - (text_number(goal, (current->hard ? hard_goal : normal_goal)[current->day + 1u]) - goal);
    p = text_number(line, current->day + 1u);
    y = i - 8u - (p - line);
    if (y >= 2) {
        text_append(p, msg_day);
        if (y == 2) p[2] = 0;
    }
    y = y > 3 ? 9 : 8;
    text_row(y, 13, i - y, UI_TEXT, line);
    text_row(i, 13, 20u - i, UI_ACTIVE, goal);
    draw_selection();
    video_end(false);
}

void shop_enter(Run *run, bool returning) BANKED {
    current = run;
    if (!returning) shop_choice = info_page = greeting_row = greeting_age = denied = 0;
    draw_shop();
}

uint8_t shop_frame(uint8_t key) BANKED {
    Harvest event;
    uint8_t max = current->offer_count + 1u, day, id;
    if (key == J_UP || key == J_DOWN) {
        audio_effect(SFX_CURSOR, 0);
        text_row(0, choice_row(shop_choice), 1, UI_ACTIVE, 0);
        shop_choice = key == J_DOWN ? (shop_choice == max ? 0 : shop_choice + 1u)
            : (shop_choice ? shop_choice - 1u : max);
        info_page = denied = 0;
        draw_selection();
    } else if (key == J_START) {
        return SHOP_PAUSE;
    } else if (key == J_B && shop_choice < current->offer_count) {
        if (item_info[current->offers[shop_choice].id][1][0]) {
            info_page ^= 1u;
            denied = 0;
            description();
        }
    } else if (key == J_A) {
        if (shop_choice == max) return SHOP_NEXT;
        if (rules_apply(current, shop_choice == current->offer_count ? OP_REROLL : OP_BUY + shop_choice, &event)) {
            audio_effect(SFX_BUY, 0);
            if (shop_choice >= current->offer_count) shop_choice = current->offer_count;
            info_page = denied = 0;
            draw_shop();
            return SHOP_CHANGED;
        }
        id = shop_choice < current->offer_count ? current->offers[shop_choice].id : NO_ITEM;
        audio_effect(SFX_DENIED, 0);
        denied = (id == NO_ITEM ? rules_can_reroll(current) : rules_can_stock(current, shop_choice)) ? 1 : 2;
        description();
    }
    if (++greeting_age >= 220) {
        day = current->day <= 6 ? current->day : 0;
        greeting_age = 0;
        if (greeting_row == 2 || !shop_say[day][greeting_row + 1u]) greeting_row = 0;
        else ++greeting_row;
        draw_greeting();
    }
    return SHOP_STAY;
}
