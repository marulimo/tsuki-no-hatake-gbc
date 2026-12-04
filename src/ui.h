#ifndef UI_H
#define UI_H
#include "save.h"
#include "text.h"

enum {
    MENU_START, MENU_CONTINUE, MENU_HARD, MENU_HUNDRED, MENU_RECORDS, MENU_HOWTO,
    MENU_SOUND, MENU_RESUME, MENU_INVENTORY, MENU_TITLE, MENU_RETRY
};
void ui_menu(bool title, const uint8_t *items, uint8_t count, uint8_t selected,
             const uint8_t *header, bool muted) BANKED;
void ui_records(const Save *save) BANKED;
void ui_recap(const uint32_t *scores, uint8_t day) BANKED;
void ui_inventory(const Run *run, uint8_t page) BANKED;
void ui_prompt(const uint8_t *message, const uint8_t *detail, const uint8_t *action) BANKED;
#endif
