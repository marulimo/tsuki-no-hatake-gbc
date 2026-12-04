#ifndef SCENE_H
#define SCENE_H
#include "video.h"

typedef enum {
    SC_OPENING, SC_INTRO, SC_ROBOT, SC_DAY2, SC_DAY3, SC_DAY4, SC_DAY5, SC_DAY6,
    SC_DAY7, SC_ENDING, SC_SHIP, SC_CREDITS, SC_OVER, SC_OVER_LONG, SC_HOWTO
} Scene;

void scene_enter(Scene scene, uint8_t day) BANKED;
bool scene_frame(uint8_t key) BANKED;
#endif
