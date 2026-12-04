#ifndef SAVE_H
#define SAVE_H
#include "rules.h"

typedef struct {
    Run active, completed;
    uint32_t recap[NORMAL_DAYS];
    uint32_t normal_best, hard_best, hundred_score, wins;
    uint8_t hundred_day, chain_best;
    uint8_t has_active, has_completed, seen_opening, learned, muted;
    uint8_t hundred_won;
    Run morning;
} Save;

extern Save storage;
void save_load(void) BANKED;
void save_write(void) BANKED;
#endif
