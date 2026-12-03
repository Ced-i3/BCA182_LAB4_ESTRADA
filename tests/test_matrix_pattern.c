#include "matrix_pattern.h"
#include "edge_model.h"
#include <assert.h>
int main(void) {
    for (unsigned prediction = 0; prediction < 256; ++prediction)
        assert(matrix_pattern_select(SECURITY_DISARMED, (uint8_t)prediction, 0) == MATRIX_OFF);
    assert(matrix_pattern_select(SECURITY_DISARMED, EDGE_MINOR, 0) == MATRIX_OFF);
    assert(matrix_pattern_select(SECURITY_ARMED, EDGE_STATIONARY, 0) == MATRIX_GREEN);
    assert(matrix_pattern_select(SECURITY_ARMED, EDGE_INVALID, 0) == MATRIX_OFF);
    assert(matrix_pattern_select(SECURITY_ARMED, EDGE_MINOR, 0) == MATRIX_AMBER);
    assert(matrix_pattern_select(SECURITY_ALARM, EDGE_MINOR, 1) == MATRIX_RED);
    assert(matrix_pattern_select(SECURITY_ALARM, EDGE_MINOR, 0) == MATRIX_WHITE);
    assert(matrix_pattern_select(SECURITY_FAULT, EDGE_MINOR, 0) == MATRIX_RED);
    assert(matrix_needs_update(0, -1, -1, MATRIX_OFF, -1)); /* boot */
    assert(!matrix_needs_update(0, MATRIX_OFF, -1, MATRIX_OFF, -1));
    assert(!matrix_needs_update(1, MATRIX_AMBER, 3, MATRIX_OFF, -1));
    assert(matrix_needs_update(0, MATRIX_AMBER, 3, MATRIX_OFF, -1));
    assert(matrix_needs_update(0, MATRIX_RED, -1, MATRIX_OFF, -1));
    /* While a transfer owns the buffer, changes are deferred; on completion the
       latest state, rather than an intermediate request, is selected. */
    int cached = MATRIX_AMBER, cached_step = 3;
    assert(!matrix_needs_update(1, cached, cached_step, MATRIX_RED, -1));
    assert(!matrix_needs_update(1, cached, cached_step, MATRIX_OFF, -1));
    assert(matrix_needs_update(0, cached, cached_step, MATRIX_OFF, -1));
    uint16_t frame[MATRIX_FRAME_WORDS]; matrix_encode_frame(frame, MATRIX_OFF, 0);
    for (unsigned i=0; i<MATRIX_FRAME_WORDS; ++i) {
        unsigned data = i >= MATRIX_RESET_WORDS && i < MATRIX_RESET_WORDS + 19U*24U;
        assert(frame[i] == (data ? 30 : 0));
    }
    matrix_encode_frame(frame, MATRIX_WHITE, 0);
    unsigned ones = 0;
    for (unsigned i=MATRIX_RESET_WORDS; i<MATRIX_RESET_WORDS + 19U*24U; ++i) {
        assert(frame[i] == 30 || frame[i] == 59);
        if (frame[i] == 59) ++ones;
    }
    assert(ones == 19U * 3U);
    matrix_rgb_t lead = matrix_pattern_pixel(MATRIX_AMBER, 0, 0);
    matrix_rgb_t trail = matrix_pattern_pixel(MATRIX_AMBER, 0, 18);
    matrix_rgb_t next = matrix_pattern_pixel(MATRIX_AMBER, 1, 1);
    for (unsigned i = 0; i < 19; ++i) {
        matrix_rgb_t off = matrix_pattern_pixel(MATRIX_OFF, 0, i);
        assert(off.r == 0 && off.g == 0 && off.b == 0);
    }
    assert(lead.r == 16 && lead.g == 8 && lead.b == 0);
    assert(trail.r == 8 && next.r == 16);
    for (unsigned s=0; s<19; ++s) for (unsigned i=0; i<19; ++i) {
        matrix_rgb_t p=matrix_pattern_pixel(MATRIX_AMBER,s,i);
        assert(p.r<=16 && p.g<=16 && p.b<=16);
    }
    return 0;
}
