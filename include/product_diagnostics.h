#ifndef SMARTGUARD_PRODUCT_DIAGNOSTICS_H
#define SMARTGUARD_PRODUCT_DIAGNOSTICS_H
#include <stdint.h>
typedef struct { uint16_t light_raw, proximity_raw; uint8_t status; } product_ap_snapshot_t;
void product_diagnostics_start(void);
product_ap_snapshot_t product_diagnostics_snapshot(void);
uint32_t product_diagnostics_stack_words(void);
uint32_t product_diagnostics_error(void);
#endif
