#ifdef SMARTGUARD_PRODUCT
#include "product_diagnostics.h"
#include "sensors.h"
#include "FreeRTOS.h"
#include "task.h"

/* Sensor data and status published as a consistent task-level snapshot. */
static volatile product_ap_snapshot_t ap_snapshot;
static volatile uint32_t ap_error;
static TaskHandle_t diagnostics_handle;
static void diagnostics_task(void *arg) {
    (void)arg;
    sensor_status_t init = optical_init();
    for (;;) {
        optical_sample_t s = {0};
        sensor_status_t status = init == SENSOR_OK ? optical_read(&s) : init;
        ap_error = (uint32_t)status;
        uint32_t code = status == SENSOR_OK ? 1U : status == SENSOR_OVERFLOW ? 3U : 2U;
        taskENTER_CRITICAL();
        ap_snapshot.light_raw = s.light_raw;
        ap_snapshot.proximity_raw = s.proximity_raw;
        ap_snapshot.status = (uint8_t)code;
        taskEXIT_CRITICAL();
        if (status != SENSOR_OK && status != SENSOR_OVERFLOW) init = optical_init();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
void product_diagnostics_start(void) {
    if (xTaskCreate(diagnostics_task, "ap_diag", 384, NULL, 1, &diagnostics_handle) != pdPASS) {
        __disable_irq(); for (;;) {}
    }
}
uint32_t product_diagnostics_stack_words(void) { return diagnostics_handle ? uxTaskGetStackHighWaterMark(diagnostics_handle) : 0U; }
uint32_t product_diagnostics_error(void) { return ap_error; }
product_ap_snapshot_t product_diagnostics_snapshot(void) {
    product_ap_snapshot_t copy;
    taskENTER_CRITICAL();
    copy.light_raw = ap_snapshot.light_raw;
    copy.proximity_raw = ap_snapshot.proximity_raw;
    copy.status = ap_snapshot.status;
    taskEXIT_CRITICAL();
    return copy;
}
#endif
