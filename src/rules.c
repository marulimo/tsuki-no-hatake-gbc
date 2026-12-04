#pragma bank 255

#include <string.h>
#include "rules.h"
#include "bank.h"

typedef struct { uint32_t value; } Rng;

static uint32_t next_random(Rng *rng) {
    uint32_t a = (rng->value += 0x6D2B79F5UL);
    uint32_t t = (a ^ (a >> 15)) * (1UL | a);
    t = (t + (t ^ (t >> 7)) * (61UL | t)) ^ t;
    return t ^ (t >> 14);
}

// High word of a 32-bit value times an 8-bit range, with both carries retained.
static uint8_t scale_random(uint32_t u, uint8_t range) {
    uint32_t low = (uint32_t)(uint16_t)u * range;
    uint32_t high = (u >> 16) * range;
    return (uint8_t)((high + (low >> 16)) >> 16);
}

static uint8_t tank_start(const Run *r) {
    return BASE_TANK + 3u * r->up[ITEM_TANK] + 5u * r->up[ITEM_SILO] + r->help;
}

static uint8_t need_of(const Run *r, uint8_t kind) {
    return crop_need[kind] - r->up[ITEM_FERT1 + kind - 1u];
}

static void plant(Run *r, uint8_t at) {
    Field *s = &r->field;
    const uint8_t *mix;
    uint32_t stage = s->pops / MIX_STEP + ((r->day ? r->day - 1u : 0u) >> 1);
    uint8_t x, k;
    Rng rng = {
        ((r->seed + 1UL) * 2654435761UL) ^
        (((uint32_t)s->drawn + 1UL) * 40503UL) ^
        ((uint32_t)r->day * 374761393UL)
    };
    next_random(&rng);
    ++s->drawn;
    if (stage >= MIX_COUNT) stage = MIX_COUNT - 1u;
    mix = crop_mix[stage];
    x = scale_random(next_random(&rng), mix[4]);
    for (k = 0; k < 3 && x >= mix[k]; ++k) x -= mix[k];
    s->crop[at].kind = ++k;
    s->crop[at].need = need_of(r, k);
    s->crop[at].fill = 0;
    s->crop[at].gold = next_random(&rng) < gold_limit[r->up[ITEM_GOLD]];
}

void rules_start_day(Run *r) BANKED {
    Field *s = &r->field;
    uint8_t i;
    memset(s, 0, sizeof(*s));
    s->side = field_side[r->day];
    s->n = s->side * s->side;
    s->tank = tank_start(r);
    for (i = 0; i < s->n; ++i) plant(r, i);
    if (r->first && r->day <= 1) {
        for (i = 0; i < FIRST_COUNT; ++i) {
            s->crop[i].kind = first_kind[i];
            s->crop[i].need = need_of(r, first_kind[i]);
            s->crop[i].fill = first_fill[i];
            s->crop[i].gold = 0;
        }
    }
    if (r->up[ITEM_DEW]) {
        for (i = 0; i < s->n; ++i) s->crop[i].fill = s->crop[i].need > 1;
    }
    r->phase = DAY;
    r->offer_count = 0;
}

void rules_new(Run *r, uint32_t seed, bool hard, bool first) BANKED {
    memset(r, 0, sizeof(*r));
    r->seed = seed;
    r->day = 1;
    r->hard = hard;
    r->first = first;
    rules_start_day(r);
}

void rules_retry(Run *r, const Run *morning) BANKED {
    uint8_t help = morning->help + HELP_STEP;
    if (help > HELP_MAX) help = HELP_MAX;
    if (r != morning) *r = *morning;
    r->field.tank += help - r->help;
    r->help = help;
}

uint32_t rules_goal(const Run *r) BANKED {
    return (r->hard ? hard_goal : normal_goal)[r->day];
}

static uint8_t neighbors(uint8_t side, uint8_t cell, bool diag, uint8_t *out) {
    int8_t x = cell % side, y = cell / side, dx, dy, nx, ny;
    uint8_t count = 0;
    for (dy = -1; dy <= 1; ++dy) {
        ny = y + dy;
        if (ny < 0 || ny >= (int8_t)side) continue;
        for (dx = -1; dx <= 1; ++dx) {
            nx = x + dx;
            if (nx < 0 || nx >= (int8_t)side || (!dx && !dy) || (dx && dy && !diag)) continue;
            out[count++] = ny * side + nx;
        }
    }
    return count;
}

uint8_t rules_neighbors(uint8_t side, uint8_t cell, bool diag, uint8_t *out) BANKED {
    return neighbors(side, cell, diag, out);
}

static void resolve(Run *r, Harvest *ev) {
    Field *s = &r->field;
    // 0: unaffected, 1: queued for a wave, 2: already harvested.
    uint8_t mark[CELL_MAX] = {0};
    uint8_t at, begin = 0, end = ev->count, i, j, n, cell, adj[8];
    uint8_t dots, amount, room;
    Crop *c;
    if (!end) return;
    for (i = 0; i < end; ++i) mark[ev->cells[i]] = 1;
    do {
        ev->wave_end[ev->waves++] = end;
        for (i = begin; i < end; ++i) mark[ev->cells[i]] = 2;
        for (i = begin; i < end; ++i) {
            cell = ev->cells[i];
            c = &s->crop[cell];
            dots = c->need;
            if (c->gold) {
                ++ev->golds;
                dots *= 2u + r->up[ITEM_LENS];
            }
            if (r->up[ITEM_CROW] &&
                (cell == 0 || cell == s->side - 1u || cell == s->n - s->side || cell == s->n - 1u))
                dots *= 2u;
            ev->base += dots;
            n = neighbors(s->side, cell, r->up[ITEM_ROOT1 + c->kind - 1u] != 0, adj);
            for (j = 0; j < n; ++j) {
                at = adj[j];
                if (mark[at] == 2) continue;
                c = &s->crop[at];
                ++c->fill;
                if (c->fill >= c->need && !mark[at]) {
                    mark[at] = 1;
                    ev->cells[ev->count++] = at;
                }
            }
        }
        begin = end;
        end = ev->count;
    } while (begin < end);

    if (end >= 5) ev->bonus2 += r->up[ITEM_BASKET];
    if (end >= 10) ev->bonus2 *= 1u + r->up[ITEM_CART];
    ev->gain = (uint32_t)(POINTS_PER_DOT / 2u) * ev->base * end * ev->bonus2;
    s->score += ev->gain;
    // Every day stops at its goal plus at most one harvest. Failed days are
    // rolled back. Even hard + hundred days is bounded by 942089250 points
    // (tools/rules_cases.js checks the goals, board sizes and multipliers).
    if (r->total > UINT32_MAX - ev->gain) r->total = UINT32_MAX;
    else r->total += ev->gain;
    s->pops += end;
    r->pops += end;
    ++s->chains;
    if (end > s->best) s->best = end;
    if (end > r->best) r->best = end;
    if (end >= 2) ev->over = 2u * end - 3u;
    amount = end >= 3 ? r->up[ITEM_PUMP] : 0;
    if (end >= 6 && s->pump2 < 3u * r->up[ITEM_PUMP2]) {
        ++s->pump2;
        amount += 2;
    }
    room = tank_start(r) - s->tank;
    ev->refund = room < amount ? room : amount;
    s->tank += ev->refund;
    ev->stone = ev->golds * r->up[ITEM_STONE];
    r->bank = bank_round(r->bank + ev->over + ev->stone);

    for (i = 0; i < s->n; ++i) if (mark[i]) plant(r, i);
    if (end >= 3 && s->bee < 5u * r->up[ITEM_BEE]) {
        ++s->bee;
        amount = 255;
        for (i = 0; i < s->n; ++i) {
            c = &s->crop[i];
            dots = c->need - c->fill;
            if (dots >= 2 && dots < amount) {
                ev->bee = i;
                amount = dots;
            }
        }
        if (ev->bee != NO_CELL) ++s->crop[ev->bee].fill;
    }
}

static uint8_t group_max(const Run *r, uint8_t group) {
    return group == 1 ? 2u + r->up[ITEM_LOAM] : 1u + r->up[ITEM_NET];
}

uint8_t rules_group_max(const Run *r, uint8_t group) BANKED {
    return group_max(r, group);
}

static bool is_open(const Run *r, uint8_t id) {
    const ItemRule *it = &item_rules[id];
    uint8_t i, owned = 0, max;
    if (r->up[id] >= it->max || (it->ura && !r->ura)) return false;
    if (it->needs != NO_ITEM && !r->up[it->needs]) return false;
    if (!it->group || r->up[id]) return true;
    max = group_max(r, it->group);
    for (i = 0; i < ITEM_COUNT; ++i) if (item_rules[i].group == it->group && r->up[i]) ++owned;
    return owned < max;
}

static uint16_t price(const Run *r, uint8_t id) {
    uint8_t i;
    uint16_t value = item_rules[id].price[r->up[id]];
    if (id == ITEM_RAIN) return value;
    for (i = 0; i < ITEM_COUNT; ++i) value += 2u * r->up[i];
    return value;
}

uint16_t rules_price(const Run *r, uint8_t id) BANKED {
    return price(r, id);
}

static bool can_stock(const Run *r, uint8_t at) {
    uint8_t id;
    if (r->phase != SHOP || at >= r->offer_count || r->offers[at].sold) return false;
    id = r->offers[at].id;
    return id == ITEM_RAIN ? r->rain < item_rules[ITEM_RAIN].max + r->up[ITEM_VANE] : is_open(r, id);
}

bool rules_can_stock(const Run *r, uint8_t at) BANKED {
    return can_stock(r, at);
}

static bool can_buy(const Run *r, uint8_t at) {
    return can_stock(r, at) && r->bank >= price(r, r->offers[at].id);
}

bool rules_can_buy(const Run *r, uint8_t at) BANKED {
    return can_buy(r, at);
}

static void shown_items(const Run *r, uint8_t *shown) {
    uint8_t i;
    memset(shown, 0, ITEM_COUNT);
    for (i = 0; i < r->offer_count; ++i) {
        if (!r->offers[i].sold) shown[r->offers[i].id] = 1;
    }
}

static void make_offers(Run *r, const uint8_t *avoid) {
    uint8_t all[ITEM_COUNT], shown[ITEM_COUNT] = {0}, pool[ITEM_COUNT];
    uint8_t groups = 0, tier, i, n, id;
    Rng rng = {
        ((r->seed + 7UL) * 2246822519UL) ^
        (((uint32_t)r->day + 1UL) * 3266489917UL) ^
        (((uint32_t)r->rerolls + 1UL) * 668265263UL)
    };
    r->offer_count = 0;
    for (i = 0; i < ITEM_COUNT; ++i) all[i] = i != ITEM_RAIN && is_open(r, i);
    for (tier = 0; tier < 3 && r->offer_count < SHOP_ITEMS; ++tier) {
        while (r->offer_count < SHOP_ITEMS) {
            n = 0;
            for (i = 0; i < ITEM_COUNT; ++i) {
                if (!all[i] || shown[i]) continue;
                if (tier < 2 && avoid && avoid[i]) continue;
                if (!tier && (groups & (1u << item_rules[i].group)) && item_rules[i].group) continue;
                pool[n++] = i;
            }
            if (!n) break;
            id = pool[scale_random(next_random(&rng), n)];
            shown[id] = 1;
            groups |= 1u << item_rules[id].group;
            r->offers[r->offer_count].id = id;
            r->offers[r->offer_count++].sold = 0;
        }
    }
    r->offers[r->offer_count].id = ITEM_RAIN;
    r->offers[r->offer_count++].sold = 0;
}

static uint32_t reroll_price(const Run *r) {
    if (r->rerolls >= REROLL_MAX) return UINT32_MAX;
    return 3UL + 2UL * r->rerolls;
}

uint32_t rules_reroll_price(const Run *r) BANKED {
    return reroll_price(r);
}

static bool unshown_available(const Run *r, const uint8_t *shown) {
    uint8_t i;
    for (i = 0; i < ITEM_COUNT; ++i) {
        if (i != ITEM_RAIN && !shown[i] && is_open(r, i)) return true;
    }
    return false;
}

bool rules_can_reroll(const Run *r) BANKED {
    uint8_t shown[ITEM_COUNT];
    if (r->phase != SHOP || r->rerolls >= REROLL_MAX) return false;
    shown_items(r, shown);
    return unshown_available(r, shown);
}

static void enter_shop(Run *r) {
    r->interest = bank_interest(r->bank, r->up[ITEM_JAR]);
    r->bank = bank_round(r->bank + r->interest);
    r->phase = SHOP;
    r->rerolls = 0;
    make_offers(r, NULL);
}

static void close_day(Run *r, Harvest *ev) {
    Field *s = &r->field;
    if (s->score >= rules_goal(r)) {
        ev->clear = 1;
        ev->saved = s->tank;
        r->bank = bank_round(r->bank + s->tank);
        if (r->day >= (r->ura ? URA_DAYS : NORMAL_DAYS)) r->phase = WON;
        else enter_shop(r);
    } else if (!s->tank) {
        if (!s->spared && r->up[ITEM_SPARE]) {
            s->spared = 1;
            ev->spare = s->tank = 5u * r->up[ITEM_SPARE];
        } else {
            r->phase = OVER;
            ev->lost = 1;
        }
    }
}

static bool pour(Run *r, uint8_t at, Harvest *ev) {
    Field *s = &r->field;
    Crop *c;
    uint8_t i;
    if (r->phase != DAY) return false;
    if (at == NO_CELL) {
        if (!r->rain) return false;
        --r->rain;
        for (i = 0; i < s->n; ++i) {
            c = &s->crop[i];
            if (++c->fill >= c->need) ev->cells[ev->count++] = i;
        }
    } else {
        if (at >= s->n || !s->tank) return false;
        --s->tank;
        ++s->taps;
        ++r->taps;
        c = &s->crop[at];
        if (++c->fill >= c->need) ev->cells[ev->count++] = at;
    }
    ++r->ops;
    resolve(r, ev);
    close_day(r, ev);
    return true;
}

bool rules_apply(Run *r, uint8_t op, Harvest *ev) BANKED {
    uint8_t at, id, shown[ITEM_COUNT];
    memset(ev, 0, sizeof(*ev));
    ev->bonus2 = 2;
    ev->bee = NO_CELL;
    if (op < 16) return pour(r, op, ev);
    if (op >= OP_TAP_HI + 16) return pour(r, op - OP_TAP_HI, ev);
    if (op == OP_RAIN) return pour(r, NO_CELL, ev);

    if (op >= OP_BUY && op < OP_BUY + 8) {
        at = op - OP_BUY;
        if (!can_buy(r, at)) return false;
        id = r->offers[at].id;
        r->bank = bank_round(r->bank - price(r, id));
        ++r->ops;
        if (id == ITEM_RAIN) ++r->rain;
        else {
            ++r->up[id];
            r->offers[at].sold = 1;
        }
        return true;
    }
    if (op == OP_REROLL) {
        if (r->phase != SHOP || r->rerolls >= REROLL_MAX || r->bank < reroll_price(r)) return false;
        shown_items(r, shown);
        if (!unshown_available(r, shown)) return false;
        r->bank = bank_round(r->bank - reroll_price(r));
        ++r->rerolls;
        ++r->ops;
        make_offers(r, shown);
        return true;
    }
    if (op == OP_LEAVE) {
        if (r->phase != SHOP) return false;
        ++r->day;
        ++r->ops;
        r->help = 0;
        rules_start_day(r);
        return true;
    }
    if (op == OP_URA && !r->ura && r->phase == WON && r->day == NORMAL_DAYS) {
        r->ura = 1;
        ++r->ops;
        enter_shop(r);
        return true;
    }
    return false;
}
