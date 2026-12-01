#ifndef SMARTGUARD_MATRIX_PATTERN_H
#define SMARTGUARD_MATRIX_PATTERN_H
#include <stdint.h>
#include "security_state.h"
typedef struct { uint8_t r, g, b; } matrix_rgb_t;
enum { MATRIX_OFF, MATRIX_GREEN, MATRIX_RED, MATRIX_WHITE, MATRIX_AMBER };
unsigned matrix_pattern_select(security_state_t state, uint8_t prediction, unsigned phase);
matrix_rgb_t matrix_pattern_pixel(unsigned pattern, unsigned step, unsigned index);
int matrix_needs_update(int busy, int last_pattern, int last_step, int pattern, int step);
void matrix_encode_frame(uint16_t *frame, unsigned pattern, unsigned step);
#define MATRIX_RESET_WORDS 64U
#define MATRIX_LED_COUNT 19U
#define MATRIX_FRAME_WORDS (MATRIX_RESET_WORDS + MATRIX_LED_COUNT * 24U + MATRIX_RESET_WORDS)
#endif
