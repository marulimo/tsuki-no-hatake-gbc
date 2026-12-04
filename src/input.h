#ifndef INPUT_H
#define INPUT_H
#include <stdbool.h>
#include <stdint.h>
void input_init(void);
bool input_pending(uint8_t button);
uint16_t input_frame(void);
uint8_t input_next(void);
void input_discard(void);
void input_discard_button(uint8_t button);
#endif
