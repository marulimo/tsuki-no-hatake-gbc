#pragma bank 255

#include "scene.h"
#include "text.h"
#include "gen/scene_data.h"

typedef struct {
    const uint8_t *speaker, *lines[3];
    uint8_t art[3];
} ScenePage;

#include "gen/scene_text.h"

typedef struct { const ScenePage *pages; uint8_t count; } Story;
#define PAGES(name) { pages_##name, sizeof(pages_##name) / sizeof(ScenePage) }
static const Story stories[] = {
    PAGES(opening), PAGES(intro), PAGES(robot), PAGES(day2), PAGES(day3), PAGES(day4),
    PAGES(day5), PAGES(day6), PAGES(day7), PAGES(ending), PAGES(ship), PAGES(credits),
    PAGES(over), PAGES(over_long), PAGES(howto)
};
static const uint8_t dark_art[] = {
    ART_INTRO_SPROUT, ART_INTRO_SPROUT, ART_DAY2, ART_DAY3, ART_DAY4, ART_DAY5, ART_DAY6, ART_DAY7
};
static const uint8_t arrow[] = { GL_DOWN, 0 };

uint8_t scene_id, scene_page;
static uint8_t scene_day, scene_age, scene_art, phase;

static void draw_art(void) {
    const ScenePage *page = &stories[scene_id].pages[scene_page];
    bool dark = scene_id == SC_OVER || scene_id == SC_OVER_LONG;
    uint8_t art = dark ? dark_art[scene_day <= 7 ? scene_day : 7] : page->art[phase];
    if (art && art != scene_art) {
        video_picture(art, dark);
        scene_art = art;
    }
}

static void draw_page(void) {
    const Story *story = &stories[scene_id];
    const ScenePage *page = &story->pages[scene_page];
    uint8_t i;
    scene_age = phase = 0;
    video_begin();
    draw_art();
    for (i = 11; i < 18; ++i) text_row(0, i, 20, UI_TEXT, 0);
    text_row(1, 11, 18, UI_TEXT, page->speaker);
    for (i = 0; i < 3; ++i) text_row(1, 12u + i * 2u, 18, UI_TEXT, page->lines[i]);
    if (scene_page < story->count - 1u) text_row(18, 17, 1, UI_TEXT, arrow);
    text_row(1, 17, 7, UI_TEXT, msg_fwd);
    if (scene_id == SC_HOWTO) text_row(10, 17, 8, UI_TEXT, msg_back);
    else text_row(8, 17, 10, UI_TEXT, msg_skip_scene);
    video_end(false);
}

void scene_enter(Scene next, uint8_t day) BANKED {
    scene_id = next;
    scene_day = day;
    scene_page = scene_art = 0;
    video_begin();
    video_ui_font();
    draw_page();
}

bool scene_frame(uint8_t key) BANKED {
    const ScenePage *page = &stories[scene_id].pages[scene_page];
    if (key == J_START || (key == J_B && scene_id == SC_HOWTO)) return true;
    if (key == J_A) {
        if (scene_page + 1u >= stories[scene_id].count) return true;
        ++scene_page;
        draw_page();
    } else if (phase < 2 && page->art[phase + 1u] && ++scene_age == 27) {
        scene_age = 0;
        ++phase;
        video_begin();
        draw_art();
        video_end(false);
    }
    return false;
}
