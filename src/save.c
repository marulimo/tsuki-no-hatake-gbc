#pragma bank 255

#include <string.h>
#include <stddef.h>
#include "save.h"

#define SLOT_SIZE 0x1000u
#define SAVE_VERSION 2u
#define V1_SIZE offsetof(Save, hundred_won)
#define COMMITTED 0xa7u

typedef struct {
    uint8_t valid, magic[3], version;
    uint16_t generation, checksum;
    Save state;
} Slot;

_Static_assert(sizeof(Slot) <= SLOT_SIZE, "save slot exceeds 4 KiB");

Save storage;
uint16_t save_generation;
static uint8_t active_slot;

static volatile Slot *slot_at(uint8_t index) {
    return (volatile Slot *)(0xa000u + index * SLOT_SIZE);
}

static uint16_t checksum(const volatile uint8_t *bytes, uint16_t serial, uint16_t size) {
    // CRC-16/CCITT includes both serial bytes, so a damaged serial cannot select an old slot.
    static const uint16_t nibble[] = {
        0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50a5, 0x60c6, 0x70e7,
        0x8108, 0x9129, 0xa14a, 0xb16b, 0xc18c, 0xd1ad, 0xe1ce, 0xf1ef
    };
    uint16_t crc = 0xffffu, i;
    uint8_t value;
    for (i = 0; i < size + 2u; ++i) {
        if (i == 0) value = serial;
        else if (i == 1) value = serial >> 8;
        else value = *bytes++;
        crc ^= (uint16_t)value << 8;
        crc = (crc << 4) ^ nibble[crc >> 12];
        crc = (crc << 4) ^ nibble[crc >> 12];
    }
    return crc;
}

static bool valid_run(const volatile Run *run) {
    uint8_t i, side;
    if (!run->day || run->day > URA_DAYS || (run->day > NORMAL_DAYS && !run->ura)
        || run->phase > OVER || run->offer_count > OFFER_MAX) return false;
    side = field_side[run->day];
    if (run->field.side != side || run->field.n != side * side) return false;
    for (i = 0; i < ITEM_COUNT; ++i) {
        if (run->up[i] > item_rules[i].max) return false;
    }
    for (i = 0; i < run->field.n; ++i) {
        const volatile Crop *c = &run->field.crop[i];
        if (!c->kind || c->kind > 4 || !c->need || c->need > 5 || c->fill >= c->need) return false;
    }
    for (i = 0; i < run->offer_count; ++i) {
        if (run->offers[i].id >= ITEM_COUNT) return false;
    }
    return true;
}

static bool valid(const volatile Slot *slot) {
    const volatile Save *s = &slot->state;
    bool legacy = slot->version == 1;
    return slot->valid == COMMITTED && slot->magic[0] == 'T' && slot->magic[1] == 'H'
        && slot->magic[2] == 'K' && (legacy || slot->version == SAVE_VERSION)
        && slot->checksum == checksum((const volatile uint8_t *)s, slot->generation,
            legacy ? V1_SIZE : sizeof(Save))
        && (!s->has_active || valid_run(&s->active))
        && (legacy || !s->morning.day || (valid_run(&s->morning) && s->morning.phase == DAY))
        && (!s->has_completed || (valid_run(&s->completed) && s->completed.day == NORMAL_DAYS
            && s->completed.phase == WON && !s->completed.ura));
}

void save_load(void) BANKED {
    volatile Slot *a = slot_at(0), *b = slot_at(1), *selected;
    bool a_ok, b_ok;
    uint16_t i, size;
    uint8_t *dest = (uint8_t *)&storage;
    const volatile uint8_t *source;
    memset(&storage, 0, sizeof(storage));
    save_generation = 0;
    active_slot = 1;
    ENABLE_RAM;
    SWITCH_RAM(0);
    a_ok = valid(a);
    b_ok = valid(b);
    if (a_ok || b_ok) {
        active_slot = b_ok && (!a_ok || (int16_t)(b->generation - a->generation) > 0);
        selected = slot_at(active_slot);
        save_generation = selected->generation;
        source = (const volatile uint8_t *)&selected->state;
        size = selected->version == 1 ? V1_SIZE : sizeof(storage);
        for (i = 0; i < size; ++i) dest[i] = source[i];
        // A legacy pause save may have the same morning in the previous slot.
        if (selected->version == 1 && storage.has_active && storage.active.phase != SHOP
            && (active_slot ? a_ok : b_ok)) {
            selected = active_slot ? a : b;
            if (selected->state.has_active && selected->state.active.seed == storage.active.seed
                && selected->state.active.day == storage.active.day
                && selected->state.active.phase == DAY && !selected->state.active.field.taps
                && !selected->state.active.field.chains && selected->state.active.help == storage.active.help) {
                source = (const volatile uint8_t *)&selected->state.active;
                dest = (uint8_t *)&storage.morning;
                for (i = 0; i < sizeof(Run); ++i) dest[i] = source[i];
                rules_start_day(&storage.morning);
                // A fan can change fills without a tap or a harvest.
                for (i = 0; i < sizeof(Field); ++i) {
                    if (dest[i] != source[i]) {
                        storage.morning.day = 0;
                        break;
                    }
                }
            }
        }
    }
    DISABLE_RAM;
}

void save_write(void) BANKED {
    volatile Slot *slot = slot_at(active_slot ^ 1u);
    volatile uint8_t *dest = (volatile uint8_t *)&slot->state;
    const uint8_t *source = (const uint8_t *)&storage;
    uint16_t i, serial = save_generation + 1u;
    uint16_t crc = checksum(source, serial, sizeof(Save));
    ENABLE_RAM;
    SWITCH_RAM(0);
    slot->valid = 0;
    slot->magic[0] = 'T';
    slot->magic[1] = 'H';
    slot->magic[2] = 'K';
    slot->version = SAVE_VERSION;
    slot->generation = serial;
    for (i = 0; i < sizeof(storage); ++i) dest[i] = source[i];
    slot->checksum = crc;
    slot->valid = COMMITTED;
    if (valid(slot)) {
        active_slot ^= 1u;
        save_generation = serial;
    }
    DISABLE_RAM;
}
