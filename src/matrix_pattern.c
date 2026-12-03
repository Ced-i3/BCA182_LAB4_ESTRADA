#include "matrix_pattern.h"
#include "edge_model.h"
/* Provisional wire order: replace with front-view counterclockwise perimeter map
 * after identifying physical indices. Direction is not yet verified. */
static const uint8_t path[19] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18};
unsigned matrix_pattern_select(security_state_t state, uint8_t prediction, unsigned phase) {
    if (state == SECURITY_ALARM) return phase ? MATRIX_RED : MATRIX_WHITE;
    if (state == SECURITY_FAULT) return MATRIX_RED;
    if (state != SECURITY_ARMED) return MATRIX_OFF;
    return prediction == EDGE_MINOR ? MATRIX_AMBER : prediction == EDGE_STATIONARY ? MATRIX_GREEN : MATRIX_OFF;
}
matrix_rgb_t matrix_pattern_pixel(unsigned pattern, unsigned step, unsigned index) {
    matrix_rgb_t c = {0,0,0};
    if (pattern == MATRIX_GREEN) c.g = 16;
    else if (pattern == MATRIX_RED) c.r = 16;
    else if (pattern == MATRIX_WHITE) c.r = c.g = c.b = 16;
    else if (pattern == MATRIX_AMBER) {
        static const uint8_t strength[4] = {16, 8, 4, 2};
        for (unsigned n = 0; n < 4; ++n) {
            if (index == path[(step + 19U - n) % 19U]) { c.r = strength[n]; c.g = (uint8_t)(strength[n] / 2U); break; }
        }
    }
    return c;
}
int matrix_needs_update(int busy, int last_pattern, int last_step, int pattern, int step) {
    return !busy && (last_pattern != pattern || last_step != step);
}
void matrix_encode_frame(uint16_t *frame, unsigned pattern, unsigned step) {
    for (unsigned i = 0; i < MATRIX_RESET_WORDS; ++i) frame[i] = 0;
    for (unsigned i = 0; i < MATRIX_LED_COUNT * 24U; ++i) {
        matrix_rgb_t p = matrix_pattern_pixel(pattern, step, i / 24U);
        uint32_t grb = ((uint32_t)p.g << 16) | ((uint32_t)p.r << 8) | p.b;
        /* 84 MHz timer: approximately 702 ns high for 1, 357 ns for 0. */
        frame[MATRIX_RESET_WORDS + i] = (grb & (1UL << (23U - i % 24U))) ? 59U : 30U;
    }
    for (unsigned i = MATRIX_RESET_WORDS + MATRIX_LED_COUNT * 24U; i < MATRIX_FRAME_WORDS; ++i) frame[i] = 0;
}
