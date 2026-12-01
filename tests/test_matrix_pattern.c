#include "matrix_pattern.h"
#include "edge_model.h"
#include <assert.h>
int main(void) {
    assert(matrix_pattern_select(SECURITY_DISARMED, EDGE_MINOR, 0) == MATRIX_OFF);
    assert(matrix_pattern_select(SECURITY_ARMED, EDGE_STATIONARY, 0) == MATRIX_OFF);
    assert(matrix_pattern_select(SECURITY_ARMED, EDGE_MINOR, 0) == MATRIX_AMBER);
    assert(matrix_pattern_select(SECURITY_ALARM, EDGE_MINOR, 1) == MATRIX_RED);
    assert(matrix_pattern_select(SECURITY_ALARM, EDGE_MINOR, 0) == MATRIX_WHITE);
    assert(matrix_pattern_select(SECURITY_FAULT, EDGE_MINOR, 0) == MATRIX_RED);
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
