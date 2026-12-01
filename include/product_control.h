#ifndef SMARTGUARD_PRODUCT_CONTROL_H
#define SMARTGUARD_PRODUCT_CONTROL_H
#include <stdint.h>
/* Product control owns its state. Publishing never blocks the inference task. */
void product_control_start(void);
void product_control_publish(uint8_t prediction);
/* Packed state snapshot is read atomically for diagnostics. */
uint32_t product_control_snapshot(void);
uint32_t product_control_stack_words(void);
uint32_t product_output_fault(void);
#endif
