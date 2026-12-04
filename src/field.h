#ifndef FIELD_H
#define FIELD_H
#include "rules.h"

void field_enter(Run *run) BANKED;
// Returns true when the stage-one size chord requests another test field.
bool field_frame(void) BANKED;

#endif
