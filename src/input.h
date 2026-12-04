#ifndef INPUT_H
#define INPUT_H
#include <stdbool.h>
#include <stdint.h>
void input_init(void);
uint8_t input_peek(void);
bool input_pending(uint8_t button);
uint16_t input_frame(void);
uint8_t input_next(void);
void input_discard(void);
#endif
