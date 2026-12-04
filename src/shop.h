#ifndef SHOP_H
#define SHOP_H
#include "rules.h"

enum { SHOP_STAY, SHOP_CHANGED, SHOP_NEXT, SHOP_PAUSE };
void shop_enter(Run *run, bool returning) BANKED;
uint8_t shop_frame(uint8_t key) BANKED;
#endif
