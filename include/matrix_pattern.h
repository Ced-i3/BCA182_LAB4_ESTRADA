#ifndef SMARTGUARD_MATRIX_PATTERN_H
#define SMARTGUARD_MATRIX_PATTERN_H
#include <stdint.h>
#include "security_state.h"
typedef struct { uint8_t r, g, b; } matrix_rgb_t;
enum { MATRIX_OFF, MATRIX_GREEN, MATRIX_RED, MATRIX_WHITE, MATRIX_AMBER };
unsigned matrix_pattern_select(security_state_t state, uint8_t prediction, unsigned phase);
matrix_rgb_t matrix_pattern_pixel(unsigned pattern, unsigned step, unsigned index);
#endif
