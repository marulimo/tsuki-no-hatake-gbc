#ifndef RULES_H
#define RULES_H

#include <gb/gb.h>
#include <stdbool.h>
#include <stdint.h>
#include "gen/rule_tables.h"

#define CELL_MAX 36
#define OFFER_MAX 5
#define NO_CELL 255
#define NO_ITEM 255
// A shop can fund fewer than 2100000000 rerolls (tools/rules_cases.js).
// Also guard injected or legacy balances at the last representable quote.
#define REROLL_MAX 2147483646UL

typedef enum { DAY, SHOP, WON, OVER } Phase;

typedef struct {
    uint8_t kind, need, fill, gold;
} Crop;

typedef struct {
    uint8_t id, sold;
} Offer;

typedef struct {
    Crop crop[CELL_MAX];
    uint32_t score;
    uint32_t drawn, pops, taps, chains;
    uint8_t side, n, tank, best, pump2, bee, spared;
} Field;

typedef struct {
    Field field;
    uint32_t seed, total;
    uint64_t bank, interest;
    uint32_t pops, taps, ops, rerolls;
    uint8_t day, phase, hard, first, ura, help, rain, best;
    uint8_t up[ITEM_COUNT];
    Offer offers[OFFER_MAX];
    uint8_t offer_count;
} Run;

typedef struct {
    // Cells are stored in discovery order. Each entry marks the end of one wave.
    uint8_t cells[CELL_MAX], wave_end[CELL_MAX];
    uint8_t waves, count, golds, bonus2, refund, over, stone;
    uint8_t saved, spare, clear, lost, bee;
    uint16_t base;
    uint32_t gain;
} Harvest;

void rules_new(Run *run, uint32_t seed, bool hard, bool first) BANKED;
void rules_start_day(Run *run) BANKED;
void rules_retry(Run *run, const Run *morning) BANKED;
bool rules_apply(Run *run, uint8_t op, Harvest *event) BANKED;
uint32_t rules_goal(const Run *run) BANKED;
uint16_t rules_price(const Run *run, uint8_t id) BANKED;
uint32_t rules_reroll_price(const Run *run) BANKED;
bool rules_can_buy(const Run *run, uint8_t at) BANKED;
bool rules_can_stock(const Run *run, uint8_t at) BANKED;
uint8_t rules_group_max(const Run *run, uint8_t group) BANKED;
bool rules_can_reroll(const Run *run) BANKED;
uint8_t rules_neighbors(uint8_t side, uint8_t cell, bool diag, uint8_t *out) BANKED;

#endif
