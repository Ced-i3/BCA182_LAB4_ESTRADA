#ifdef SMARTGUARD_COLLECTION
#include "collection.h"
#include "sensors.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>
#include <string.h>

#define PERIOD_TICKS pdMS_TO_TICKS(20)
#define QUEUE_CAPACITY 64
/* Sampling owns the sensor bus. Logging owns UART and cannot block sampling. */
typedef struct {
    uint32_t seq, start_ms, read_ms, late_ms, missed, dropped;
    int32_t accel_mg[3], gyro_mdps[3];
    uint8_t status, who;
} record_t;
static QueueHandle_t samples;
static UART_HandleTypeDef *serial;
static void halt(void) { __disable_irq(); for (;;) {} }
static void sample_task(void *unused) {
    (void)unused;
    TickType_t wake = xTaskGetTickCount();
    uint32_t seq = 0, missed = 0, dropped = 0;
    unsigned retry = 0; uint8_t who = 0; int ready = 0;
    for (;;) {
        TickType_t now = xTaskGetTickCount();
        int32_t late = (int32_t)(now - wake);
        if (late >= (int32_t)PERIOD_TICKS) {
            uint32_t skipped = (uint32_t)late / PERIOD_TICKS;
            missed += skipped; seq += skipped; wake += skipped * PERIOD_TICKS;
            late = (int32_t)(now - wake);
        }
        record_t rec = {0}; imu_sample_t sample;
        rec.seq = seq++; rec.start_ms = (uint32_t)now * portTICK_PERIOD_MS;
        rec.late_ms = late > 0 ? (uint32_t)late * portTICK_PERIOD_MS : 0;
        rec.missed = missed; rec.dropped = dropped;
        sensor_status_t status = SENSOR_CONFIG;
        if (!ready && retry == 0) { status = imu_init(&who); ready = status == SENSOR_OK; retry = 100; }
        else if (!ready) { --retry; status = SENSOR_CONFIG; }
        if (ready) {
            status = imu_read(&sample);
            if (status == SENSOR_OK) {
                for (unsigned i=0; i<3; ++i) {
                    rec.accel_mg[i] = (int32_t)sample.accel[i] * 1000 / 16384;
                    rec.gyro_mdps[i] = (int32_t)sample.gyro[i] * 1000 / 131;
                }
            } else { ready = 0; retry = 100; }
        }
        rec.status = (uint8_t)status; rec.who = who;
        rec.read_ms = (uint32_t)(xTaskGetTickCount()-now) * portTICK_PERIOD_MS;
        if (xQueueSend(samples, &rec, 0) != pdPASS) ++dropped;
        vTaskDelayUntil(&wake, PERIOD_TICKS);
    }
}
static void log_task(void *unused) {
    (void)unused; record_t r; char line[180];
    static const char header[] = "#SMARTGUARD,1,50,accel_mg,gyro_mdps\r\n";
    (void)HAL_UART_Transmit(serial, (const uint8_t *)header, sizeof header-1, 100);
    for (;;) {
        if (xQueueReceive(samples, &r, portMAX_DELAY) != pdPASS) continue;
        int n = snprintf(line, sizeof line, "S,%lu,%lu,%lu,%lu,%lu,%lu,%u,%u,%ld,%ld,%ld,%ld,%ld,%ld\r\n",
            (unsigned long)r.seq,(unsigned long)r.start_ms,(unsigned long)r.read_ms,(unsigned long)r.late_ms,
            (unsigned long)r.missed,(unsigned long)r.dropped,(unsigned)r.status,(unsigned)r.who,
            (long)r.accel_mg[0],(long)r.accel_mg[1],(long)r.accel_mg[2],
            (long)r.gyro_mdps[0],(long)r.gyro_mdps[1],(long)r.gyro_mdps[2]);
        if (n > 0 && n < (int)sizeof line) (void)HAL_UART_Transmit(serial,(uint8_t *)line,(uint16_t)n,100);
    }
}
void collection_start(UART_HandleTypeDef *uart) {
    serial = uart;
    samples = xQueueCreate(QUEUE_CAPACITY, sizeof(record_t));
    if (!samples || xTaskCreate(sample_task,"acquire",512,NULL,2,NULL) != pdPASS ||
        xTaskCreate(log_task,"csv",512,NULL,1,NULL) != pdPASS) halt();
}
#endif
