#ifdef SMARTGUARD_INFERENCE
#include "edge_runtime.h"
#include "edge_model.h"
#include "sensors.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>
#ifdef SMARTGUARD_PRODUCT
#include "product_control.h"
#include "product_lcd.h"
#include "product_diagnostics.h"
#endif

#define SAMPLE_PERIOD pdMS_TO_TICKS(20)
#define SAMPLE_QUEUE_LENGTH 64U
#define RESULT_QUEUE_LENGTH 8U
typedef struct { uint32_t seq, start_tick; int16_t ax, az; uint8_t valid; } edge_sample_t;
typedef struct {
    uint32_t window_seq, valid_count, invalid_windows, dropped_windows, sample_drops, result_drops;
    uint32_t gap_events, missed_slots, duration_cycles, sample_latency_us, last_sample_tick;
    int32_t range_ug, std_ug;
    uint8_t prediction;
} edge_result_t;
static QueueHandle_t samples, results;
static TaskHandle_t acquisition_handle, inference_handle, logger_handle;
static UART_HandleTypeDef *serial;
static volatile uint32_t sample_drops, missed_slots, result_drops;
#ifdef SMARTGUARD_PRODUCT
static volatile uint32_t imu_diag_phase, imu_diag_status;
#endif
static void halt(void) { __disable_irq(); for (;;) {} }
static int near_limit(int32_t v, int32_t limit) { return v <= -limit || v >= limit; }
static void acquire(void *arg) {
    (void)arg; uint32_t seq = 0; uint8_t who; TickType_t previous_tick = 0; int have_previous_tick = 0;
    uint32_t recovery_epoch = sensor_recovery_stats().successes;
    sensor_status_t init;
    do {
        init = imu_init(&who);
#ifdef SMARTGUARD_PRODUCT
        imu_diag_phase = 1; imu_diag_status = (uint32_t)init;
#endif
        if (init != SENSOR_OK) {
            edge_sample_t fault = {0}; fault.seq = seq++; fault.start_tick = xTaskGetTickCount();
            if (xQueueSend(samples, &fault, 0) != pdPASS) ++sample_drops;
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    } while (init != SENSOR_OK);
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        TickType_t now = xTaskGetTickCount();
        int32_t late = (int32_t)(now - wake);
        if (late >= (int32_t)SAMPLE_PERIOD) {
            uint32_t skip = (uint32_t)late / SAMPLE_PERIOD;
            missed_slots += skip; seq += skip; wake += skip * SAMPLE_PERIOD;
            late -= (int32_t)(skip * SAMPLE_PERIOD);
        }
        edge_sample_t item = {0}; imu_sample_t raw;
        item.seq = seq++; item.start_tick = (uint32_t)now;
        sensor_status_t status = imu_read_fresh(&raw);
        uint32_t current_recovery_epoch = sensor_recovery_stats().successes;
#ifdef SMARTGUARD_PRODUCT
        imu_diag_phase = 2; imu_diag_status = (uint32_t)status;
#endif
        if (status == SENSOR_OK) {
            TickType_t interval = now - previous_tick;
            item.valid = (late <= (int32_t)pdMS_TO_TICKS(2) && (!have_previous_tick || (interval >= pdMS_TO_TICKS(18) && interval <= pdMS_TO_TICKS(22))));
            for (unsigned i = 0; i < 3; ++i) {
                if (near_limit(imu_accel_mg(raw.accel[i]), 3920) || near_limit(imu_gyro_mdps(raw.gyro[i]), 980000)) item.valid = 0;
            }
            item.ax = (int16_t)imu_accel_mg(raw.accel[0]); item.az = (int16_t)imu_accel_mg(raw.accel[2]);
        }
        if ((xTaskGetTickCount() - now) >= SAMPLE_PERIOD) item.valid = 0;
        if (current_recovery_epoch != recovery_epoch) item.valid = 0;
        recovery_epoch = current_recovery_epoch;
        previous_tick = now; have_previous_tick = 1;
        if (xQueueSend(samples, &item, 0) != pdPASS) ++sample_drops;
        if (status != SENSOR_OK && status != SENSOR_NOT_READY) {
            do { vTaskDelay(pdMS_TO_TICKS(2000)); init = imu_init(&who);
#ifdef SMARTGUARD_PRODUCT
                imu_diag_phase = 1; imu_diag_status = (uint32_t)init;
#endif
            } while (init != SENSOR_OK);
            /* A discontinuity is observable even though the periodic schedule restarts. */
            ++seq; have_previous_tick = 0; wake = xTaskGetTickCount(); continue;
        }
        vTaskDelayUntil(&wake, SAMPLE_PERIOD);
    }
}
static void publish(edge_result_t *r) {
#ifdef SMARTGUARD_PRODUCT
    product_control_publish(r->prediction);
#endif
    r->sample_drops = sample_drops; r->missed_slots = missed_slots; r->result_drops = result_drops;
    if (xQueueSend(results, r, 0) != pdPASS) ++result_drops;
}
static void infer(void *arg) {
    (void)arg; edge_sample_t item; edge_window_t window = {0};
    uint32_t previous = 0, have_previous = 0, window_seq = 0;
    uint32_t invalid_windows = 0, dropped_windows = 0, gaps = 0;
    for (;;) {
        if (xQueueReceive(samples, &item, portMAX_DELAY) != pdPASS) continue;
        if (have_previous && item.seq != previous + 1U) {
            ++gaps; if (window.count) { ++dropped_windows; edge_window_reset(&window); }
            edge_result_t event = {0}; event.window_seq = window_seq++; event.prediction = EDGE_INVALID;
            event.invalid_windows = invalid_windows; event.dropped_windows = dropped_windows; event.gap_events = gaps; publish(&event);
        }
        previous = item.seq; have_previous = 1;
        uint32_t partial = window.count;
        int state = edge_window_push(&window, item.valid, item.ax, item.az);
        if (state < 0) {
            ++invalid_windows;
            edge_result_t event = {0}; event.window_seq = window_seq++; event.prediction = EDGE_INVALID;
            event.valid_count = partial;
            event.invalid_windows = invalid_windows; event.dropped_windows = dropped_windows; event.gap_events = gaps; publish(&event);
            continue;
        }
        if (state == 1) {
            edge_result_t out = {0}; float range, stddev;
            uint32_t start = DWT->CYCCNT;
            int valid = edge_features(window.ax, window.az, window.count, &range, &stddev);
            out.prediction = valid ? (uint8_t)edge_predict(range, stddev) : EDGE_INVALID;
            out.duration_cycles = DWT->CYCCNT - start;
            out.sample_latency_us = (uint32_t)(xTaskGetTickCount() - item.start_tick) * 1000U;
            out.last_sample_tick = item.start_tick;
            out.window_seq = window_seq++; out.valid_count = window.count;
            if (out.prediction == EDGE_INVALID) ++invalid_windows;
            else { out.range_ug = (int32_t)(range * 1000000.0f); out.std_ug = (int32_t)(stddev * 1000000.0f); }
            out.invalid_windows = invalid_windows; out.dropped_windows = dropped_windows; out.gap_events = gaps;
            publish(&out); edge_window_reset(&window);
        }
    }
}
static void logger(void *arg) {
    (void)arg; edge_result_t r; char line[256]; uint32_t uart_errors = 0;
    for (;;) {
        if (xQueueReceive(results, &r, portMAX_DELAY) != pdPASS) continue;
        int n = snprintf(line, sizeof line, "I,%lu,%u,%lu,%ld,%ld,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
            (unsigned long)r.window_seq, (unsigned)r.prediction, (unsigned long)r.valid_count,
            (long)r.range_ug, (long)r.std_ug, (unsigned long)r.invalid_windows, (unsigned long)r.dropped_windows,
            (unsigned long)r.sample_drops, (unsigned long)r.result_drops, (unsigned long)r.gap_events, (unsigned long)r.missed_slots,
            (unsigned long)r.duration_cycles, (unsigned long)r.sample_latency_us, (unsigned long)uart_errors,
            (unsigned long)xPortGetFreeHeapSize(), (unsigned long)xPortGetMinimumEverFreeHeapSize(),
            (unsigned long)uxTaskGetStackHighWaterMark(acquisition_handle), (unsigned long)uxTaskGetStackHighWaterMark(inference_handle), (unsigned long)uxTaskGetStackHighWaterMark(logger_handle));
        if (n <= 0 || n >= (int)sizeof line || HAL_UART_Transmit(serial, (const uint8_t *)line, (uint16_t)n, 100) != HAL_OK) ++uart_errors;
        else if (r.prediction != EDGE_INVALID) {
            /* Time through the end of the I-record transmit, quantized to one RTOS tick. */
            uint32_t feedback_us = (uint32_t)(xTaskGetTickCount() - r.last_sample_tick) * 1000U;
            n = snprintf(line, sizeof line, "T,%lu,%lu\r\n", (unsigned long)r.window_seq, (unsigned long)feedback_us);
            if (n <= 0 || n >= (int)sizeof line || HAL_UART_Transmit(serial, (const uint8_t *)line, (uint16_t)n, 100) != HAL_OK) ++uart_errors;
        }
#ifdef SMARTGUARD_PRODUCT
        n = snprintf(line, sizeof line, "D,%lu,%lu,%lu,%lu\r\n", (unsigned long)imu_diag_phase, (unsigned long)imu_diag_status, (unsigned long)product_diagnostics_error(), (unsigned long)product_output_fault());
        if (n <= 0 || n >= (int)sizeof line || HAL_UART_Transmit(serial, (const uint8_t *)line, (uint16_t)n, 100) != HAL_OK) ++uart_errors;
        sensor_recovery_stats_t recovery = sensor_recovery_stats();
        n = snprintf(line, sizeof line, "R,%lu,%lu,%lu,%u,%u\r\n", (unsigned long)recovery.attempts, (unsigned long)recovery.successes, (unsigned long)recovery.failures, (unsigned)recovery.sda, (unsigned)recovery.scl);
        if (n <= 0 || n >= (int)sizeof line || HAL_UART_Transmit(serial, (const uint8_t *)line, (uint16_t)n, 100) != HAL_OK) ++uart_errors;
        uint32_t status = product_control_snapshot();
        product_ap_snapshot_t ap = product_diagnostics_snapshot();
        n = snprintf(line, sizeof line, "P,%lu,%lu,%u,%u,%u,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
            (unsigned long)(status & 0xffU), (unsigned long)((status >> 8) & 0xffU),
            (unsigned)((status >> 16) & 1U), (unsigned)(status >> 24), (unsigned)ap.status,
            (unsigned long)ap.light_raw, (unsigned long)ap.proximity_raw,
            (unsigned long)product_control_stack_words(), (unsigned long)product_lcd_stack_words(),
            (unsigned long)product_diagnostics_stack_words(), (unsigned long)xPortGetMinimumEverFreeHeapSize());
        if (n <= 0 || n >= (int)sizeof line || HAL_UART_Transmit(serial, (const uint8_t *)line, (uint16_t)n, 100) != HAL_OK) ++uart_errors;
        if (status & (1UL << 16)) {
            n = snprintf(line, sizeof line, "S,%lu,%lu\r\n", (unsigned long)(status & 0xffU), (unsigned long)((status >> 8) & 0xffU));
            if (n <= 0 || n >= (int)sizeof line || HAL_UART_Transmit(serial, (const uint8_t *)line, (uint16_t)n, 100) != HAL_OK) ++uart_errors;
        }
#endif
    }
}
void edge_runtime_start(UART_HandleTypeDef *uart) {
    serial = uart;
    samples = xQueueCreate(SAMPLE_QUEUE_LENGTH, sizeof(edge_sample_t));
    results = xQueueCreate(RESULT_QUEUE_LENGTH, sizeof(edge_result_t));
    if (!samples || !results || xTaskCreate(acquire, "acquire", 512, NULL, 3, &acquisition_handle) != pdPASS ||
        xTaskCreate(infer, "infer", 768, NULL, 2, &inference_handle) != pdPASS ||
        xTaskCreate(logger, "report", 512, NULL, 1, &logger_handle) != pdPASS) halt();
}
#endif
