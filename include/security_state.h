#ifndef SMARTGUARD_SECURITY_STATE_H
#define SMARTGUARD_SECURITY_STATE_H

#include <stdint.h>

typedef enum { SECURITY_DISARMED, SECURITY_ARMED, SECURITY_ALARM, SECURITY_FAULT } security_state_t;
typedef enum { SECURITY_UP, SECURITY_DOWN, SECURITY_RIGHT, SECURITY_LEFT } security_button_t;
typedef struct {
    security_state_t state;
    uint8_t healthy;
    uint8_t diagnostics;
} security_control_t;

void security_init(security_control_t *control);
void security_button(security_control_t *control, security_button_t button);
void security_prediction(security_control_t *control, uint8_t prediction);
void security_fault(security_control_t *control);

#endif
