#include <stdbool.h>
#include "bank.h"

uint64_t bank_round(uint64_t integer) NONBANKED {
    uint64_t significand = integer;
    uint8_t shift = 0;
    uint16_t half, remainder;
    while (significand > 0x1fffffffffffffULL) {
        significand >>= 1;
        ++shift;
    }
    if (!shift) return integer;
    half = 1u << (shift - 1u);
    remainder = (uint16_t)integer & ((half << 1) - 1u);
    if (remainder > half || (remainder == half && (significand & 1u))) ++significand;
    return significand << shift;
}

static uint64_t divide_digit(uint64_t value, uint8_t divisor, uint8_t *remainder) {
    uint64_t quotient = 0;
    uint16_t digit = 0;
    uint8_t i;
    if (value <= 0xffffffffUL) {
        *remainder = (uint32_t)value % divisor;
        return (uint32_t)value / divisor;
    }
    // The SM83 library supplies 32-bit division. Carry the remainder one byte at a time.
    for (i = 0; i < 8; ++i) {
        digit = (digit << 8) | (uint8_t)(value >> 56);
        quotient = (quotient << 8) | (digit / divisor);
        digit %= divisor;
        value <<= 8;
    }
    *remainder = digit;
    return quotient;
}

uint64_t bank_divide10(uint64_t balance, uint8_t *remainder) NONBANKED {
    return divide_digit(balance, 10, remainder);
}

uint64_t bank_interest(uint64_t balance, uint8_t level) NONBANKED {
    uint64_t quotient, units, exponent_probe, remainder;
    uint8_t fifths, exponent = 49, fractional = 0, bias_shift, unit_shift = 0;
    uint16_t unit = 1, scaled, denominator, twice;
    bool round_up;

    if (!level) return 0;
    quotient = divide_digit(balance, 5, &fifths);
    if (quotient < (1ULL << 49)) {
        // Here binary64 rounding cannot push a non-integer across an integer.
        units = (quotient << (level - 1u)) + (fifths * level) / 5u;
        return units < 2 ? 2 : units;
    }

    // JS rounds balance * 0.2 to binary64 before multiplying by level.
    // The binary64 value 0.2 is (1 + 2^-54) / 5. Work in units of one ULP
    // of the product, round to nearest even, then multiply by 1 or 2 and floor.
    for (exponent_probe = quotient >> 49; exponent_probe > 1; exponent_probe >>= 1) ++exponent;
    if (exponent < 52) fractional = 52u - exponent;
    else unit_shift = exponent - 52u;
    unit <<= unit_shift;

    bias_shift = 54u - fractional;
    denominator = 5u * unit;
    units = (quotient >> unit_shift) << fractional;
    scaled = ((5u * ((uint16_t)quotient & (unit - 1u)) + fifths) << fractional)
        + (uint16_t)(balance >> bias_shift);
    remainder = balance & ((1ULL << bias_shift) - 1u);
    units += scaled / denominator;
    twice = 2u * (scaled % denominator);

    round_up = twice > denominator;
    if (twice == denominator) round_up = remainder || (units & 1u);
    if (twice + 1u == denominator) {
        uint64_t halfway = 1ULL << (bias_shift - 1u);
        round_up = remainder > halfway || (remainder == halfway && (units & 1u));
    }
    if (round_up) ++units;
    return (units << (unit_shift + level - 1u)) >> fractional;
}
