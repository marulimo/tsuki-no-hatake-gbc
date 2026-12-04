#ifdef RULES_TEST
#include <gb/cgb.h>
#include "rules.h"
#include "bank.h"

// WRAM mailbox. Send parameters first, then a command; zero acknowledges it.
volatile uint8_t test_command, test_op, test_flags, test_result, test_ready;
volatile uint32_t test_seed;
Run test_run;
Harvest test_event;
uint16_t test_prices[OFFER_MAX];
uint32_t test_reroll_price;
uint8_t test_available[OFFER_MAX];

volatile uint64_t test_balance, test_jar, test_rounded;

static void read_shop(void) {
    uint8_t i;
    for (i = 0; i < test_run.offer_count; ++i) {
        test_prices[i] = rules_price(&test_run, test_run.offers[i].id);
        test_available[i] = rules_can_buy(&test_run, i);
    }
    test_reroll_price = test_run.phase == SHOP ? rules_reroll_price(&test_run) : 0;
}

void main(void) {
    cpu_fast();
    DISPLAY_OFF;
    test_ready = 1;
    for (;;) {
        if (test_command) {
            if (test_command == 1) {
                rules_new(&test_run, test_seed, test_flags & 1u, (test_flags >> 1) & 1u);
                test_result = 1;
                read_shop();
            } else if (test_command == 2) {
                test_result = rules_apply(&test_run, test_op, &test_event);
                read_shop();
            } else if (test_command == 3) {
                test_jar = bank_interest(bank_round(test_balance), test_flags);
                test_rounded = bank_round(test_balance);
            }
            test_command = 0;
        }
    }
}
#endif
