#ifndef SMARTGUARD_PRODUCT_OUTPUTS_H
#define SMARTGUARD_PRODUCT_OUTPUTS_H
#include "security_state.h"
int product_outputs_init(void);
int product_outputs_update(security_state_t state, uint8_t prediction, unsigned phase);
unsigned product_outputs_error(void);
#endif
