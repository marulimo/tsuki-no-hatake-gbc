#pragma bank 255

#include "ui.h"
#include "gen/scene_data.h"
#include "gen/shop_text.h"

static const uint8_t *const menu_labels[] = {
    msg_start, msg_continue, msg_hard, msg_hundred, msg_records, msg_howto, msg_audio_on,
    msg_resume, msg_inventory, msg_to_title, msg_retry
};
static const uint8_t *const recap_names[] = {
    msg_recap1, msg_recap2, msg_recap3, msg_recap4, msg_recap5, msg_recap6, msg_recap7
};
static const uint8_t pointer[] = { GL_DIAMOND, 0 };

void ui_menu(bool title, const uint8_t *items, uint8_t count, uint8_t selected,
             const uint8_t *header, bool muted) BANKED {
    uint8_t i, start, palette, item;
    const uint8_t *label;
    if (title) {
        video_begin();
        video_ui_font();
        video_picture(ART_TITLE, false);
        start = 11;
    } else {
        video_panel();
        text_row(2, 2, 17, UI_ACTIVE, header);
        start = 6;
    }
    for (i = 0; i < 18 - start; ++i) {
        palette = title ? UI_TEXT : i == selected ? UI_ACTIVE : UI_TEXT;
        text_row(0, start + i, 2, palette, i == selected ? pointer : 0);
        item = i < count ? items[i] : MENU_START;
        label = item == MENU_SOUND && muted ? msg_audio_off : menu_labels[item];
        text_row(2, start + i, 18, palette, i < count ? label : 0);
    }
    if (!title) text_row(2, 16, 16, UI_DIM, msg_back);
    video_end(false);
}

void ui_records(const Save *save) BANKED {
    video_panel();
    text_row(1, 0, 18, UI_ACTIVE, msg_records);
    text_row(1, 2, 18, UI_TEXT, msg_score_normal);
    text_right(10, 3, 9, UI_ACTIVE, save->normal_best);
    text_row(1, 4, 18, UI_TEXT, msg_score_hard);
    text_right(10, 5, 9, UI_ACTIVE, save->hard_best);
    text_row(1, 6, 18, UI_TEXT, msg_hundred);
    text_row(1, 7, 13, UI_DIM, msg_reached);
    text_right(16, 7, 3, UI_ACTIVE, save->hundred_day);
    text_row(1, 8, 8, UI_DIM, msg_score);
    text_right(10, 8, 9, UI_ACTIVE, save->hundred_score);
    if (save->hundred_won) text_row(1, 9, 18, UI_ACTIVE, msg_hundred_clear);
    text_row(1, 10, 18, UI_TEXT, msg_max_chain);
    text_right(16, 11, 3, UI_ACTIVE, save->chain_best);
    text_row(1, 12, 18, UI_TEXT, msg_wins);
    text_right(10, 13, 9, UI_ACTIVE, save->wins);
    if (!save->chain_best && !save->normal_best && !save->hard_best && !save->hundred_day)
        text_row(1, 15, 18, UI_DIM, msg_empty);
    text_row(1, 17, 18, UI_ACTIVE, msg_back);
    video_end(false);
}

void ui_recap(const uint32_t *scores, uint8_t day) BANKED {
    uint8_t i, line[12];
    video_panel();
    text_row(1, 0, 18, UI_ACTIVE, msg_recap_title);
    for (i = 0; i < NORMAL_DAYS; ++i) {
        text_row(1, 2u + i * 2u, 18, i == day ? UI_ACTIVE : UI_TEXT, recap_names[i]);
        text_append(text_number(line, i + 1u), msg_day);
        text_row(1, 3u + i * 2u, 8, UI_DIM, line);
        text_right(10, 3u + i * 2u, 9, i == day ? UI_ACTIVE : UI_TEXT, scores[i]);
    }
    text_row(1, 17, 18, UI_ACTIVE, msg_fwd);
    video_end(false);
}

void ui_inventory(const Run *run, uint8_t page) BANKED {
    uint8_t id, owned, index = 0, first = page * 7u, y = 3;
    video_panel();
    text_row(1, 0, 18, UI_ACTIVE, msg_inventory);
    text_row(16, 0, 3, UI_TEXT, msg_bank);
    text_right(0, 1, 20, UI_TEXT, run->bank);
    for (id = 0; id < ITEM_COUNT; ++id) {
        owned = id == ITEM_RAIN ? run->rain : run->up[id];
        if (!owned || index++ < first) continue;
        if (y >= 17) break;
        text_row(1, y, 15, UI_TEXT, item_names[id]);
        text_right(16, y, 3, UI_ACTIVE, owned);
        y += 2;
    }
    if (!index) text_row(1, 4, 18, UI_TEXT, msg_none_item);
    if (index > first + 7u) text_row(9, 17, 10, UI_ACTIVE, msg_fwd);
    text_row(1, 17, 8, UI_ACTIVE, msg_back);
    video_end(false);
}

void ui_prompt(const uint8_t *message, const uint8_t *detail, const uint8_t *action) BANKED {
    video_panel();
    text_row(1, 5, 18, UI_ACTIVE, message);
    text_row(1, 8, 18, UI_TEXT, detail);
    text_row(1, 13, 18, UI_ACTIVE, action);
    text_row(1, 16, 18, UI_DIM, msg_back);
    video_end(false);
}
