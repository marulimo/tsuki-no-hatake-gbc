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
#define GL_DIAMOND 57
#define GL_BANG 40
#define GL_DOWN 58
#define GL_SLASH 56

static const uint8_t msg_color_only[] = { 152, 214, 45, 1, 85, 141, 130, 64, 0 };
static const uint8_t msg_day[] = { 101, 91, 123, 0 };
static const uint8_t msg_score[] = { 96, 141, 0 };
static const uint8_t msg_goal[] = { 124, 73, 108, 129, 64, 0 };
static const uint8_t msg_tank[] = { 73, 64, 71, 0 };
static const uint8_t msg_bank[] = { 201, 224, 198, 0 };
static const uint8_t msg_unit_oku[] = { 68, 73, 0 };
static const uint8_t msg_unit_chou[] = { 91, 129, 64, 0 };
static const uint8_t msg_unit_kei[] = { 75, 62, 0 };
static const uint8_t msg_fan[] = { 87, 64, 111, 64, 71, 0 };
static const uint8_t msg_fan_confirm_1[] = { 87, 64, 111, 64, 71, 140, 1, 120, 137, 83, 41, 0 };
static const uint8_t msg_fan_confirm_2[] = { 12, 97, 1, 120, 137, 83, 39, 13, 97, 1, 124, 99, 133, 0 };
static const uint8_t msg_left[] = { 60, 98, 0 };
static const uint8_t msg_lettuce[] = { 217, 172, 166, 0 };
static const uint8_t msg_turnip[] = { 152, 195, 0 };
static const uint8_t msg_tomato[] = { 181, 203, 181, 0 };
static const uint8_t msg_pumpkin[] = { 69, 118, 91, 125, 0 };
static const uint8_t msg_gold[] = { 71, 141, 62, 135, 104, 0 };
static const uint8_t msg_dots[] = { 120, 133, 0 };
static const uint8_t msg_plants[] = { 69, 112, 0 };
static const uint8_t msg_harvested[] = { 69, 112, 1, 62, 91, 99, 101, 1, 121, 104, 93, 89, 0 };
static const uint8_t msg_chain[] = { 134, 141, 79, 0 };
static const uint8_t msg_clear[] = { 124, 73, 108, 129, 64, 101, 1, 98, 99, 62, 89, 40, 0 };
static const uint8_t msg_goal_hit[] = { 124, 73, 108, 129, 64, 1, 89, 93, 85, 62, 40, 0 };
static const uint8_t msg_transfer[] = { 104, 77, 132, 0 };
static const uint8_t msg_bank_in[] = { 140, 1, 201, 224, 198, 114, 0 };
static const uint8_t msg_guide_wrong[] = { 126, 82, 133, 81, 104, 1, 203, 166, 114, 0 };
static const uint8_t msg_over[] = { 73, 64, 71, 70, 1, 100, 73, 100, 93, 89, 38, 0 };
static const uint8_t msg_guide1_1[] = { 82, 127, 64, 82, 97, 1, 64, 78, 69, 83, 38, 0 };
static const uint8_t msg_guide1_2[] = { 126, 82, 133, 81, 104, 1, 203, 166, 114, 38, 0 };
static const uint8_t msg_guide1_3[] = { 12, 97, 1, 73, 64, 71, 140, 1, 3, 94, 1, 87, 87, 74, 38, 0 };
static const uint8_t msg_guide2_1[] = { 124, 64, 1, 3, 69, 62, 1, 12, 140, 1, 68, 83, 38, 0 };
static const uint8_t msg_guide2_2[] = { 120, 133, 70, 1, 86, 141, 112, 1, 64, 120, 133, 98, 0 };
static const uint8_t msg_guide2_3[] = { 217, 172, 166, 70, 1, 121, 104, 133, 38, 0 };
static const uint8_t msg_guide3_1[] = { 121, 72, 98, 1, 81, 89, 101, 124, 0 };
static const uint8_t msg_guide3_2[] = { 60, 98, 1, 3, 94, 97, 1, 121, 104, 133, 1, 69, 112, 70, 0 };
static const uint8_t msg_guide3_3[] = { 60, 133, 38, 0 };
static const uint8_t msg_guide3_next_1[] = { 121, 104, 133, 98, 1, 82, 129, 64, 76, 79, 128, 64, 114, 0 };
static const uint8_t msg_guide3_next_2[] = { 73, 64, 71, 140, 1, 105, 73, 38, 0 };
static const uint8_t msg_guide3_next_3[] = { 126, 82, 133, 81, 104, 1, 203, 166, 114, 1, 12, 97, 1, 87, 87, 74, 38, 0 };
static const uint8_t msg_guide4_1[] = { 77, 77, 69, 131, 105, 1, 82, 128, 64, 101, 38, 0 };
static const uint8_t msg_guide4_2[] = { 60, 98, 1, 3, 94, 97, 1, 121, 104, 133, 1, 69, 112, 140, 0 };
static const uint8_t msg_guide4_3[] = { 98, 100, 132, 99, 64, 81, 101, 1, 87, 90, 96, 133, 38, 0 };
static const uint8_t msg_guide4_end[] = { 87, 87, 74, 98, 1, 120, 98, 123, 96, 1, 121, 104, 133, 38, 0 };
static const uint8_t msg_guide_frame_1[] = { 60, 69, 133, 62, 1, 137, 73, 105, 39, 0 };
static const uint8_t msg_guide_frame_2[] = { 60, 98, 1, 3, 94, 97, 1, 121, 104, 133, 1, 81, 133, 81, 38, 0 };
static const uint8_t msg_controls[] = { 12, 1, 87, 87, 74, 1, 13, 1, 85, 94, 123, 62, 0 };
static const uint8_t msg_title[] = { 94, 71, 104, 1, 105, 89, 75, 0 };
static const uint8_t msg_start[] = { 105, 82, 123, 133, 0 };
static const uint8_t msg_continue[] = { 94, 95, 71, 69, 131, 0 };
static const uint8_t msg_hard[] = { 122, 84, 69, 81, 62, 0 };
static const uint8_t msg_hundred[] = { 94, 71, 97, 1, 108, 125, 73, 101, 91, 0 };
static const uint8_t msg_records[] = { 71, 135, 73, 0 };
static const uint8_t msg_howto[] = { 60, 87, 109, 69, 89, 0 };
static const uint8_t msg_audio_on[] = { 68, 98, 1, 60, 132, 0 };
static const uint8_t msg_audio_off[] = { 68, 98, 1, 100, 81, 0 };
static const uint8_t msg_fwd[] = { 12, 1, 94, 72, 114, 0 };
static const uint8_t msg_skip_scene[] = { 30, 31, 12, 29, 31, 1, 98, 106, 83, 0 };
static const uint8_t msg_back[] = { 13, 1, 124, 99, 133, 0 };
static const uint8_t msg_pause[] = { 62, 91, 82, 1, 96, 62, 81, 0 };
static const uint8_t msg_resume[] = { 60, 87, 109, 101, 1, 124, 99, 133, 0 };
static const uint8_t msg_inventory[] = { 124, 91, 124, 104, 0 };
static const uint8_t msg_to_title[] = { 172, 145, 181, 216, 114, 0 };
static const uint8_t msg_empty[] = { 71, 135, 73, 100, 81, 0 };
static const uint8_t msg_none_item[] = { 124, 91, 124, 104, 105, 1, 60, 132, 120, 85, 141, 0 };
static const uint8_t msg_score_normal[] = { 9, 101, 91, 104, 1, 79, 62, 77, 64, 96, 141, 0 };
static const uint8_t msg_score_hard[] = { 122, 84, 69, 81, 62, 1, 79, 62, 77, 64, 96, 141, 0 };
static const uint8_t msg_reached[] = { 89, 99, 132, 94, 62, 89, 1, 108, 0 };
static const uint8_t msg_max_chain[] = { 62, 91, 99, 101, 1, 121, 104, 93, 89, 1, 69, 84, 0 };
static const uint8_t msg_wins[] = { 126, 132, 71, 93, 89, 1, 69, 62, 83, 64, 0 };
static const uint8_t msg_recap_title[] = { 9, 101, 91, 69, 141, 104, 1, 111, 132, 69, 66, 132, 0 };
static const uint8_t msg_shop[] = { 160, 218, 104, 1, 121, 85, 0 };
static const uint8_t msg_reroll[] = { 62, 134, 69, 66, 0 };
static const uint8_t msg_next_day[] = { 94, 72, 104, 108, 114, 0 };
static const uint8_t msg_sold[] = { 64, 132, 71, 134, 0 };
static const uint8_t msg_level[] = { 62, 120, 0 };
static const uint8_t msg_short_bank[] = { 201, 224, 198, 70, 1, 89, 132, 100, 62, 0 };
static const uint8_t msg_unavailable[] = { 62, 120, 105, 1, 69, 66, 120, 85, 141, 0 };
static const uint8_t msg_retry[] = { 71, 129, 64, 140, 1, 126, 132, 100, 68, 83, 0 };
static const uint8_t msg_fail[] = { 73, 64, 71, 70, 1, 100, 73, 100, 93, 89, 0 };
static const uint8_t msg_retry_bonus[] = { 73, 64, 71, 1, 47, 0 };
static const uint8_t msg_hundred_clear[] = { 3, 2, 2, 101, 91, 1, 126, 132, 71, 93, 89, 40, 0 };
static const uint8_t msg_hard_help[] = { 124, 73, 108, 129, 64, 105, 1, 3, 53, 7, 106, 62, 0 };
static const uint8_t msg_replace[] = { 98, 91, 127, 64, 104, 1, 71, 135, 73, 140, 1, 75, 83, 41, 0 };
static const uint8_t msg_a_start[] = { 12, 1, 105, 82, 123, 133, 0 };
static const uint8_t msg_a_shop[] = { 12, 1, 121, 85, 114, 0 };
static const uint8_t msg_a_story[] = { 12, 1, 124, 104, 70, 89, 132, 114, 0 };
static const uint8_t msg_a_next[] = { 12, 1, 94, 72, 114, 0 };
static const uint8_t msg_carry[] = { 124, 91, 124, 104, 105, 1, 87, 104, 120, 120, 0 };
static const uint8_t msg_first_recap[] = { 96, 141, 140, 1, 111, 132, 69, 66, 133, 0 };
static const uint8_t msg_shop_more[] = { 13, 1, 85, 94, 123, 62, 104, 1, 94, 95, 71, 0 };
static const uint8_t msg_shop_more_short[] = { 13, 1, 94, 95, 71, 0 };
static const uint8_t msg_shop_buy[] = { 12, 1, 69, 64, 0 };
static const uint8_t msg_shop_mix[] = { 12, 1, 62, 134, 69, 66, 0 };
static const uint8_t msg_speaker_hero[] = { 137, 89, 81, 0 };
static const uint8_t msg_speaker_robot[] = { 160, 218, 0 };
static const uint8_t msg_speaker_radio[] = { 94, 64, 81, 141, 71, 0 };
static const uint8_t msg_day_note1_1[] = { 60, 98, 1, 3, 94, 97, 1, 121, 104, 133, 1, 69, 112, 140, 0 };
static const uint8_t msg_day_note1_2[] = { 98, 100, 132, 99, 64, 81, 101, 1, 87, 90, 96, 96, 0 };
static const uint8_t msg_day_note1_3[] = { 87, 87, 74, 98, 1, 62, 93, 81, 129, 101, 1, 121, 104, 133, 38, 0 };
static const uint8_t msg_day_note3[] = { 143, 224, 179, 183, 104, 1, 105, 81, 131, 140, 1, 89, 96, 133, 1, 108, 0 };
static const uint8_t msg_day_note5_1[] = { 83, 100, 118, 77, 132, 38, 1, 68, 68, 71, 100, 1, 79, 73, 124, 94, 70, 0 };
static const uint8_t msg_day_note5_2[] = { 111, 66, 133, 0 };
static const uint8_t msg_day_note7_1[] = { 105, 89, 75, 140, 1, 83, 120, 85, 89, 131, 39, 1, 91, 71, 127, 64, 140, 0 };
static const uint8_t msg_day_note7_2[] = { 130, 112, 0 };
static const uint8_t msg_recap1[] = { 105, 82, 123, 96, 104, 1, 123, 70, 1, 97, 89, 0 };
static const uint8_t msg_recap2[] = { 160, 218, 98, 1, 111, 89, 132, 101, 1, 100, 93, 89, 0 };
static const uint8_t msg_recap3[] = { 94, 64, 81, 141, 71, 70, 1, 163, 45, 176, 98, 1, 100, 93, 89, 0 };
static const uint8_t msg_recap4[] = { 143, 224, 179, 183, 140, 1, 91, 71, 127, 64, 114, 1, 122, 75, 89, 0 };
static const uint8_t msg_recap5[] = { 83, 100, 118, 77, 132, 140, 1, 81, 104, 62, 90, 0 };
static const uint8_t msg_recap6[] = { 79, 131, 140, 1, 94, 75, 96, 39, 1, 130, 141, 90, 0 };
static const uint8_t msg_recap7[] = { 91, 71, 127, 64, 98, 1, 94, 100, 70, 93, 89, 0 };
#endif
