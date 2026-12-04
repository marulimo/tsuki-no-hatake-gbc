#ifndef FIELD_H
#define FIELD_H
#include "rules.h"

void field_enter(Run *run) BANKED;
enum { FIELD_STAY, FIELD_PAUSE, FIELD_FINISHED };
uint8_t field_frame(void) BANKED;

#ifdef FIELD_TEST
void field_test_init(Run *run) BANKED;
#endif

#endif
