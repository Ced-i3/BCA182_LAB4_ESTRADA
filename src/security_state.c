#include "security_state.h"
#include "edge_model.h"

void security_init(security_control_t *control) {
    control->state = SECURITY_DISARMED;
    control->healthy = 0;
    control->diagnostics = 0;
}
void security_button(security_control_t *control, security_button_t button) {
    switch (button) {
    case SECURITY_DOWN:
        control->state = SECURITY_DISARMED;
        break;
    case SECURITY_UP:
        if (control->state == SECURITY_DISARMED && control->healthy)
            control->state = SECURITY_ARMED;
        break;
    case SECURITY_RIGHT:
        /* Acknowledging an alarm disarms; it does not immediately re-arm. */
        if (control->state == SECURITY_ALARM) control->state = SECURITY_DISARMED;
        break;
    case SECURITY_LEFT:
        control->diagnostics ^= 1U;
        break;
    }
}
void security_fault(security_control_t *control) {
    control->healthy = 0;
    /* Do not silence an already latched alarm on sensor failure. */
    if (control->state != SECURITY_ALARM) control->state = SECURITY_FAULT;
}
void security_prediction(security_control_t *control, uint8_t prediction) {
    if (prediction > EDGE_SIGNIFICANT) { security_fault(control); return; }
    control->healthy = 1;
    if (control->state == SECURITY_ARMED && prediction == EDGE_SIGNIFICANT)
        control->state = SECURITY_ALARM;
}
