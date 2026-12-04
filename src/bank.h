#ifndef BANK_H
#define BANK_H
#include <gb/gb.h>
#include <stdint.h>

// Web balances are integers represented by binary64 Numbers.
uint64_t bank_round(uint64_t integer) NONBANKED;
uint64_t bank_interest(uint64_t balance, uint8_t level) NONBANKED;

uint64_t bank_divide10(uint64_t balance, uint8_t *remainder) NONBANKED;

#endif
