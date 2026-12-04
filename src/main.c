#include <gb/cgb.h>
#include <string.h>
#include "field.h"
#include "input.h"
#include "text.h"

typedef enum { SCREEN_COLOR_ONLY, SCREEN_FIELD } Screen;
Run game_run;
static Screen screen;
static uint8_t demo_index;

// Day-start states from a seed 7919 replay using the Web simulator and stock goals.
// They retain the upgrades purchased before day 8 and day 15.
static const struct {
    uint8_t day, bank, rain;
    uint8_t up[ITEM_COUNT];
} demo[] = {
    { 8, 23, 0, {
        [ITEM_TANK] = 2, [ITEM_PUMP] = 2, [ITEM_GOLD] = 3, [ITEM_FERT1] = 1,
        [ITEM_FERT2] = 1, [ITEM_ROOT4] = 1, [ITEM_DEW] = 1, [ITEM_BEE] = 1,
        [ITEM_CROW] = 1
    } },
    { 15, 68, 2, {
        [ITEM_TANK] = 3, [ITEM_PUMP] = 2, [ITEM_GOLD] = 3, [ITEM_FERT1] = 1,
        [ITEM_FERT2] = 1, [ITEM_ROOT4] = 1, [ITEM_SPARE] = 2, [ITEM_DEW] = 1,
        [ITEM_BASKET] = 2, [ITEM_JAR] = 2, [ITEM_LENS] = 1, [ITEM_SILO] = 2,
        [ITEM_PUMP2] = 2, [ITEM_BEE] = 2, [ITEM_CROW] = 1, [ITEM_CART] = 2,
        [ITEM_VANE] = 1, [ITEM_STONE] = 2
    } }
};

static void demo_start(void) {
    if (!demo_index) {
        rules_new(&game_run, 20261203UL, false, true);
    } else {
        uint8_t i = demo_index - 1u;
        memset(&game_run, 0, sizeof(game_run));
        game_run.seed = 7919;
        game_run.ura = 1;
        game_run.day = demo[i].day;
        game_run.bank = demo[i].bank;
        game_run.rain = demo[i].rain;
        memcpy(game_run.up, demo[i].up, ITEM_COUNT);
        rules_start_day(&game_run);
    }
}

static void screen_enter(Screen next) {
    screen = next;
    if (screen == SCREEN_FIELD) {
        field_enter(&game_run);
    } else {
        video_begin();
        video_load_font(false);
        fill_bkg_rect(0, 0, SCREEN_COLS, SCREEN_ROWS, 0);
        BGP_REG = 0xe4;
        set_bkg_tiles(6, 8, sizeof(msg_color_only) - 1u, 1, msg_color_only);
        video_end(false);
    }
}

void main(void) {
    if (_cpu != CGB_TYPE) {
        screen_enter(SCREEN_COLOR_ONLY);
        for (;;) vsync();
    }

    cpu_fast();
    NR52_REG = 0;
    demo_start();
    screen_enter(SCREEN_FIELD);
    input_init();
    for (;;) {
        vsync();
        if (screen == SCREEN_FIELD && field_frame()) {
            if (++demo_index == 3) demo_index = 0;
            demo_start();
            screen_enter(SCREEN_FIELD);
        }
    }
}
