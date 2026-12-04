#include <gb/cgb.h>
#include <string.h>
#include "audio.h"
#include "field.h"
#include "input.h"
#include "scene.h"
#include "shop.h"
#include "ui.h"

typedef enum {
    TITLE, SCENE, FIELD, STORE, PAUSE, INVENTORY, RECORDS, RECAP, LOSS, CONFIRM, HUNDRED_END
} Screen;

Run game_run;
uint8_t screen, selected, recap_day;
static Screen paused_from, help_from;
static Scene story;
static uint8_t menu[7], menu_count, pending, inventory_page, inventory_pages;
static uint32_t seed_pool = 20261203UL;

#ifdef FIELD_TEST
#ifndef TEST_DAY
#define TEST_DAY 1
#endif
static void test_field(void) {
    rules_new(&game_run, TEST_DAY == 1 ? 20261203UL : 7919UL, false, TEST_DAY == 1);
    if (TEST_DAY != 1) {
        game_run.day = TEST_DAY;
        game_run.ura = 1;
        game_run.up[ITEM_TANK] = 3;
        game_run.up[ITEM_SILO] = 2;
        rules_start_day(&game_run);
    }
    field_enter(&game_run);
    screen = FIELD;
    audio_music(MUSIC_FIELD);
}
#endif

static void checkpoint(void) {
    storage.active = game_run;
    storage.has_active = 1;
    save_write();
}

static void show_title(void) {
    audio_music(MUSIC_TITLE);
    screen = TITLE;
    menu_count = 0;
    menu[menu_count++] = MENU_START;
    if (storage.has_active) menu[menu_count++] = MENU_CONTINUE;
    if (storage.wins) menu[menu_count++] = MENU_HARD;
    if (storage.has_completed) menu[menu_count++] = MENU_HUNDRED;
    menu[menu_count++] = MENU_RECORDS;
    menu[menu_count++] = MENU_HOWTO;
    menu[menu_count++] = MENU_SOUND;
    if (selected >= menu_count) selected = 0;
    ui_menu(true, menu, menu_count, selected, 0, storage.muted);
}

static void open_title(void) {
    selected = 0;
    show_title();
}

static void show_pause(void) {
    screen = PAUSE;
    menu[0] = MENU_RESUME;
    menu[1] = MENU_INVENTORY;
    menu[2] = MENU_HOWTO;
    menu[3] = MENU_TITLE;
    menu_count = 4;
    ui_menu(false, menu, menu_count, selected, msg_pause, storage.muted);
}

static void open_pause(void) {
    paused_from = screen;
    selected = 0;
    show_pause();
}

static void open_scene(Scene scene) {
    input_discard();
    story = scene;
    screen = SCENE;
    if (scene == SC_OVER || scene == SC_OVER_LONG) audio_music(MUSIC_OFF);
    else if (scene == SC_ENDING || scene == SC_SHIP || scene == SC_CREDITS) audio_music(MUSIC_ENDING);
    else audio_music(MUSIC_STORY);
    scene_enter(scene, game_run.day);
}

static void show_field(void) {
    screen = FIELD;
    field_enter(&game_run);
    audio_music(MUSIC_FIELD);
}

static void show_shop(bool returning) {
    audio_music(MUSIC_FIELD);
    screen = STORE;
    shop_enter(&game_run, returning);
}

static void day_start(void) {
    storage.morning = game_run;
    checkpoint();
    input_discard();
    show_field();
}

static void hundred_record(void) {
    bool won = game_run.phase == WON;
    if (won > storage.hundred_won || (won == storage.hundred_won &&
        (game_run.day > storage.hundred_day ||
         (game_run.day == storage.hundred_day && game_run.total > storage.hundred_score)))) {
        storage.hundred_won = won;
        storage.hundred_day = game_run.day;
        storage.hundred_score = game_run.total;
    }
}

static void next_day(void) {
    Harvest event;
    rules_apply(&game_run, OP_LEAVE, &event);
    if (game_run.ura) day_start();
    else {
        open_scene(SC_DAY2 + game_run.day - 2u);
    }
}

static void draw_loss(void) {
    uint8_t line[12], bonus = HELP_MAX - game_run.help;
    ui_menu(false, menu, menu_count, selected, msg_fail, storage.muted);
    if (!game_run.ura && selected == 0) {
        text_number(text_append(line, msg_retry_bonus), bonus < HELP_STEP ? bonus : HELP_STEP);
        text_row(2, 4, 16, UI_ACTIVE, line);
    }
}

static void show_loss(void) {
    screen = LOSS;
    selected = 0;
    menu[0] = game_run.ura ? MENU_TITLE : MENU_RETRY;
    menu[1] = MENU_TITLE;
    menu_count = game_run.ura ? 1 : 2;
    draw_loss();
}

static void save_day_end(void) {
    uint32_t *best;
    if (game_run.ura) hundred_record();
    if (game_run.phase == SHOP) {
        if (!game_run.ura) storage.recap[game_run.day - 1u] = game_run.field.score;
        storage.morning.day = 0;
        checkpoint();
        return;
    }
    storage.has_active = 0;
    if (!game_run.ura) {
        best = game_run.hard ? &storage.hard_best : &storage.normal_best;
        if (game_run.total > *best) *best = game_run.total;
        if (game_run.phase == OVER) {
            rules_retry(&storage.active, &storage.morning);
            storage.morning = storage.active;
            storage.has_active = 1;
        } else {
            storage.recap[game_run.day - 1u] = game_run.field.score;
            ++storage.wins;
            storage.completed = game_run;
            storage.has_completed = 1;
        }
    }
    if (!storage.has_active) storage.morning.day = 0;
    save_write();
}

static void finish_field(void) {
    if (game_run.phase == OVER) {
        open_scene(game_run.ura ? SC_OVER_LONG : SC_OVER);
    } else if (game_run.phase == SHOP) {
        if (game_run.day == 1) open_scene(SC_ROBOT);
        else show_shop(false);
    } else if (game_run.ura) {
        screen = HUNDRED_END;
        ui_prompt(msg_hundred_clear, 0, msg_fwd);
    } else open_scene(SC_ENDING);
}

static void start_selected(uint8_t choice) {
    bool first;
    Harvest event;
    if (choice == MENU_HUNDRED) {
        game_run = storage.completed;
        rules_apply(&game_run, OP_URA, &event);
        storage.morning.day = 0;
        checkpoint();
        show_shop(false);
        return;
    }
    first = choice == MENU_START && !storage.learned;
    rules_new(&game_run, first ? 20261203UL : seed_pool, choice == MENU_HARD, first);
    memset(storage.recap, 0, sizeof(storage.recap));
    open_scene(storage.seen_opening ? SC_INTRO : SC_OPENING);
}

static void resume(void) {
    game_run = storage.active;
    if (game_run.phase == SHOP) show_shop(false);
    else {
        // Version 1 only saved the current state. If no morning survived,
        // rebuild the field and discard the day's known score and counters.
        if (!storage.morning.day) {
            storage.morning = game_run;
            storage.morning.total -= game_run.field.score;
            storage.morning.pops -= game_run.field.pops;
            storage.morning.taps -= game_run.field.taps;
            rules_start_day(&storage.morning);
        }
        if (game_run.phase == OVER) {
            save_day_end();
            game_run = storage.active;
        }
        show_field();
    }
}

static void start_help(void) {
    help_from = screen;
    open_scene(SC_HOWTO);
}

static void open_inventory(void) {
    uint8_t i, n = 0;
    for (i = 0; i < ITEM_COUNT; ++i) {
        n += (i == ITEM_RAIN ? game_run.rain : game_run.up[i]) != 0;
    }
    inventory_pages = (n + 6u) / 7u;
    inventory_page = 0;
    screen = INVENTORY;
    ui_inventory(&game_run, 0);
}

static void menu_press(void) {
    switch (menu[selected]) {
        case MENU_START: case MENU_HARD: case MENU_HUNDRED:
            pending = menu[selected];
            if (storage.has_active) {
                screen = CONFIRM;
                ui_prompt(msg_replace, 0, msg_a_start);
            } else start_selected(pending);
            break;
        case MENU_CONTINUE: resume(); break;
        case MENU_RECORDS: screen = RECORDS; ui_records(&storage); break;
        case MENU_HOWTO: start_help(); break;
        case MENU_SOUND:
            storage.muted ^= 1u;
            audio_mute(storage.muted);
            save_write();
            show_title();
            break;
        case MENU_RESUME:
            if (paused_from == STORE) show_shop(true);
            else show_field();
            break;
        case MENU_INVENTORY: open_inventory(); break;
        case MENU_TITLE:
            if (screen == PAUSE) checkpoint();
            open_title();
            break;
        case MENU_RETRY:
            resume();
            break;
    }
}

static void menu_frame(uint8_t key) {
    if (key == J_UP || key == J_DOWN) {
        if (screen != LOSS) audio_effect(SFX_CURSOR, 0);
        selected = key == J_DOWN ? (selected + 1u) % menu_count
            : (selected ? selected - 1u : menu_count - 1u);
        if (screen == TITLE) show_title();
        else if (screen == PAUSE) show_pause();
        else draw_loss();
    } else if (key == J_A) {
        menu_press();
    } else if (screen == LOSS && key == J_B) {
        open_title();
    } else if (screen == PAUSE && (key == J_B || key == J_START)) {
        if (paused_from == STORE) show_shop(true);
        else show_field();
    }
}

static void scene_done(void) {
    switch (story) {
        case SC_OPENING:
            storage.seen_opening = 1;
            open_scene(SC_INTRO);
            break;
        case SC_ROBOT: show_shop(false); break;
        case SC_OVER: case SC_OVER_LONG: show_loss(); break;
        case SC_HOWTO:
            if (help_from == PAUSE) show_pause();
            else show_title();
            break;
        case SC_ENDING:
            screen = RECAP;
            recap_day = 0;
            ui_recap(storage.recap, recap_day);
            break;
        case SC_SHIP: open_scene(SC_CREDITS); break;
        case SC_CREDITS: open_title(); break;
        default: day_start(); break;
    }
}

static void frame(void) {
    uint8_t key, result, phase;
    if (screen == FIELD) {
        phase = game_run.phase;
        result = field_frame();
        if (game_run.best > storage.chain_best) storage.chain_best = game_run.best;
        if (game_run.first && game_run.day == 1 && game_run.field.best >= 4) storage.learned = 1;
        if (phase == DAY && game_run.phase != DAY) save_day_end();
        if (result == FIELD_PAUSE) open_pause();
        if (result == FIELD_FINISHED) finish_field();
        return;
    }
    key = input_next();
    switch (screen) {
        case SCENE:
            if (scene_frame(key)) scene_done();
            break;
        case STORE:
            result = shop_frame(key);
            if (result == SHOP_PAUSE) open_pause();
            if (result == SHOP_CHANGED) checkpoint();
            if (result == SHOP_NEXT) next_day();
            break;
        case TITLE: case PAUSE: case LOSS: menu_frame(key); break;
        case INVENTORY:
            if (key == J_B || key == J_START) show_pause();
            else if ((key == J_A || key == J_RIGHT) && inventory_page + 1u < inventory_pages)
                ui_inventory(&game_run, ++inventory_page);
            else if (key == J_LEFT && inventory_page) ui_inventory(&game_run, --inventory_page);
            break;
        case RECORDS:
            if (key == J_A || key == J_B || key == J_START) show_title();
            break;
        case RECAP:
            if (key == J_START || (key == J_A && recap_day + 1 == NORMAL_DAYS)) open_scene(SC_SHIP);
            else if ((key == J_A || key == J_DOWN) && recap_day + 1u < NORMAL_DAYS)
                ui_recap(storage.recap, ++recap_day);
            else if (key == J_UP && recap_day) ui_recap(storage.recap, --recap_day);
            break;
        case CONFIRM:
            if (key == J_A) start_selected(pending);
            if (key == J_B) show_title();
            break;
        case HUNDRED_END:
            if (key == J_A || key == J_B || key == J_START) open_title();
            break;
        default: break;
    }
}

void main(void) {
    if (_cpu != CGB_TYPE) {
        video_begin();
        video_load_font(false);
        fill_bkg_rect(0, 0, SCREEN_COLS, SCREEN_ROWS, 0);
        BGP_REG = 0xe4;
        set_bkg_tiles(6, 8, sizeof(msg_color_only) - 1u, 1, msg_color_only);
        video_end(false);
        for (;;) vsync();
    }

    cpu_fast();
    video_begin();
    video_load_font(true);
    save_load();
    audio_init(storage.muted);
    input_init();
#ifdef FIELD_TEST
    test_field();
#else
    open_title();
#endif
    for (;;) {
        vsync();
        seed_pool = seed_pool * 1664525UL + 1013904223UL + DIV_REG;
        frame();
    }
}
