#ifndef MESSAGES_H
#define MESSAGES_H
#include <stdint.h>
#define GL_SPACE 1
#define GL_ZERO 2
#define GL_A 12
#define GL_PLUS 51
#define GL_DOT 53
#define GL_TIMES 49
#define GL_EQUALS 54
#define GL_DIAMOND 56

static const uint8_t msg_color_only[] = { 151, 213, 45, 1, 84, 140, 129, 63, 0 };
static const uint8_t msg_day[] = { 100, 90, 122, 0 };
static const uint8_t msg_score[] = { 95, 140, 0 };
static const uint8_t msg_goal[] = { 123, 72, 107, 128, 63, 0 };
static const uint8_t msg_tank[] = { 72, 63, 70, 0 };
static const uint8_t msg_bank[] = { 200, 223, 197, 0 };
static const uint8_t msg_fan[] = { 86, 63, 110, 63, 70, 0 };
static const uint8_t msg_fan_confirm_1[] = { 86, 63, 110, 63, 70, 139, 1, 119, 136, 82, 41, 1, 12, 1, 96, 0 };
static const uint8_t msg_fan_confirm_2[] = { 119, 136, 82, 39, 13, 1, 96, 1, 123, 98, 132, 0 };
static const uint8_t msg_left[] = { 59, 97, 0 };
static const uint8_t msg_lettuce[] = { 216, 171, 165, 0 };
static const uint8_t msg_turnip[] = { 151, 194, 0 };
static const uint8_t msg_tomato[] = { 180, 202, 180, 0 };
static const uint8_t msg_pumpkin[] = { 68, 117, 90, 124, 0 };
static const uint8_t msg_gold[] = { 70, 140, 61, 134, 103, 0 };
static const uint8_t msg_dots[] = { 119, 132, 0 };
static const uint8_t msg_plants[] = { 68, 111, 0 };
static const uint8_t msg_harvested[] = { 68, 111, 1, 61, 90, 98, 100, 1, 120, 103, 92, 88, 0 };
static const uint8_t msg_chain[] = { 133, 140, 78, 0 };
static const uint8_t msg_clear[] = { 123, 72, 107, 128, 63, 100, 1, 97, 98, 61, 88, 40, 0 };
static const uint8_t msg_over[] = { 72, 63, 70, 69, 1, 99, 72, 99, 92, 88, 38, 0 };
static const uint8_t msg_guide1_1[] = { 56, 103, 1, 216, 171, 165, 100, 1, 12, 38, 1, 171, 223, 155, 103, 0 };
static const uint8_t msg_guide1_2[] = { 72, 63, 70, 139, 1, 3, 93, 1, 86, 86, 73, 38, 0 };
static const uint8_t msg_guide2_1[] = { 67, 99, 81, 1, 216, 171, 165, 100, 1, 123, 63, 3, 68, 61, 38, 0 };
static const uint8_t msg_guide2_2[] = { 119, 132, 69, 1, 85, 140, 111, 1, 63, 119, 132, 97, 1, 120, 103, 132, 38, 0 };
static const uint8_t msg_guide3_1[] = { 56, 103, 1, 216, 171, 165, 100, 1, 12, 38, 1, 120, 71, 97, 0 };
static const uint8_t msg_guide3_2[] = { 80, 88, 100, 123, 39, 1, 59, 97, 3, 103, 1, 216, 171, 165, 38, 0 };
static const uint8_t msg_guide3_3[] = { 72, 63, 70, 96, 1, 97, 99, 131, 123, 1, 120, 103, 132, 38, 0 };
static const uint8_t msg_guide4_1[] = { 76, 76, 68, 130, 104, 1, 81, 127, 63, 100, 38, 1, 59, 97, 3, 139, 0 };
static const uint8_t msg_guide4_2[] = { 97, 99, 131, 98, 63, 80, 100, 1, 93, 72, 132, 97, 39, 1, 119, 97, 122, 95, 0 };
static const uint8_t msg_guide4_3[] = { 120, 103, 132, 38, 0 };
static const uint8_t msg_controls[] = { 12, 1, 86, 86, 73, 1, 13, 1, 84, 93, 122, 61, 0 };
#endif
