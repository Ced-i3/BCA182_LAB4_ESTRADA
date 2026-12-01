#ifdef SMARTGUARD_PRODUCT
#include "product_control.h"
#include "security_state.h"
#include "edge_model.h"
#include "product_outputs.h"
#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#define CONTROL_PERIOD_MS 20U
#define PREDICTION_TIMEOUT_MS 3000U
static QueueHandle_t predictions;
static volatile uint8_t prediction_overflow;
static volatile uint32_t snapshot;
static volatile uint32_t output_fault;
static TaskHandle_t control_handle;

static void control_task(void *arg) {
    (void)arg;
    security_control_t control;
    security_init(&control);
    int outputs_ok = product_outputs_init();
    if (!outputs_ok) output_fault = 1;
    if (!outputs_ok) security_fault(&control);
    TickType_t last_valid = xTaskGetTickCount(), wake = last_valid;
    uint8_t last_raw = 0, stable = 0, last_stable = 0, stable_count = 0, last_prediction = EDGE_INVALID;
    for (;;) {
        uint8_t prediction;
        if (prediction_overflow) {
            taskENTER_CRITICAL(); prediction_overflow = 0; taskEXIT_CRITICAL();
            last_prediction = EDGE_INVALID;
            security_fault(&control);
        }
        while (xQueueReceive(predictions, &prediction, 0) == pdPASS) {
            last_prediction = prediction;
            security_prediction(&control, prediction);
            if (prediction <= EDGE_SIGNIFICANT) last_valid = xTaskGetTickCount();
        }
        if ((TickType_t)(xTaskGetTickCount() - last_valid) > pdMS_TO_TICKS(PREDICTION_TIMEOUT_MS)) {
            last_prediction = EDGE_INVALID;
            security_fault(&control);
        }
        uint32_t pins = GPIOC->IDR;
        uint8_t raw = (uint8_t)(((pins & GPIO_PIN_5) ? 0U : 1U) |
                                ((pins & GPIO_PIN_1) ? 0U : 2U) |
                                ((pins & GPIO_PIN_0) ? 0U : 4U) |
                                ((pins & GPIO_PIN_4) ? 0U : 8U));
        if (raw == last_raw) { if (stable_count < 3) ++stable_count; }
        else { last_raw = raw; stable_count = 0; }
        if (stable_count == 3) stable = raw;
        uint8_t pressed = stable & (uint8_t)~last_stable;
        last_stable = stable;
        /* Down wins when several buttons are pressed together. */
        if (pressed & 2U) security_button(&control, SECURITY_DOWN);
        else {
            if (pressed & 1U) security_button(&control, SECURITY_UP);
            if (pressed & 8U) security_button(&control, SECURITY_RIGHT);
        }
        if (pressed & 4U) security_button(&control, SECURITY_LEFT);
        if (outputs_ok && !product_outputs_update(control.state, last_prediction, (unsigned)((xTaskGetTickCount() / pdMS_TO_TICKS(500)) & 1U)))
            { outputs_ok = 0; output_fault = 10U + product_outputs_error(); }
        if (!outputs_ok) security_fault(&control);
        snapshot = (uint32_t)control.state | ((uint32_t)control.healthy << 8) | ((uint32_t)control.diagnostics << 16) | ((uint32_t)last_prediction << 24);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(CONTROL_PERIOD_MS));
    }
}
void product_control_start(void) {
    predictions = xQueueCreate(8, sizeof(uint8_t));
    if (!predictions || xTaskCreate(control_task, "security", 384, NULL, 2, &control_handle) != pdPASS) {
        __disable_irq(); for (;;) {}
    }
}
void product_control_publish(uint8_t prediction) {
    if (xQueueSend(predictions, &prediction, 0) != pdPASS) prediction_overflow = 1;
}
uint32_t product_control_snapshot(void) { return snapshot; }
uint32_t product_control_stack_words(void) { return control_handle ? uxTaskGetStackHighWaterMark(control_handle) : 0U; }
uint32_t product_output_fault(void) { return output_fault; }
#endif
