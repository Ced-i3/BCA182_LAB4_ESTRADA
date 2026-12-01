#ifdef SMARTGUARD_PRODUCT
#include "product_lcd.h"
#include "product_control.h"
#include "product_diagnostics.h"
#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

/* Provisional Spark-1 ST7789 8080 bus: bank 3, A18 command/data.
 * The exact fitted LCD and timing still require board verification. */
#define LCD_COMMAND (*(volatile uint8_t *)0x68000000UL)
#define LCD_DATA (*(volatile uint8_t *)0x68040000UL)
static void cmd(uint8_t value) { LCD_COMMAND = value; }
static void data(uint8_t value) { LCD_DATA = value; }
static void command_data(uint8_t command, uint8_t value) { cmd(command); data(value); }
static void area(unsigned x0, unsigned y0, unsigned x1, unsigned y1) {
    cmd(0x2a); data(x0 >> 8); data(x0); data(x1 >> 8); data(x1);
    cmd(0x2b); data(y0 >> 8); data(y0); data(y1 >> 8); data(y1);
    cmd(0x2c);
}
static void pixel(uint16_t rgb) { data(rgb >> 8); data(rgb); }
/* Five column bitmap glyphs, least-significant bit is the top row. */
static const uint8_t alphabet[26][5] = {
 {0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},
 {0x3e,0x41,0x41,0x41,0x22},{0x7f,0x41,0x41,0x22,0x1c},
 {0x7f,0x49,0x49,0x49,0x41},{0x7f,0x09,0x09,0x09,0x01},
 {0x3e,0x41,0x49,0x49,0x7a},{0x7f,0x08,0x08,0x08,0x7f},
 {0x00,0x41,0x7f,0x41,0x00},{0x20,0x40,0x41,0x3f,0x01},
 {0x7f,0x08,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},
 {0x7f,0x02,0x0c,0x02,0x7f},{0x7f,0x04,0x08,0x10,0x7f},
 {0x3e,0x41,0x41,0x41,0x3e},{0x7f,0x09,0x09,0x09,0x06},
 {0x3e,0x41,0x51,0x21,0x5e},{0x7f,0x09,0x19,0x29,0x46},
 {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7f,0x01,0x01},
 {0x3f,0x40,0x40,0x40,0x3f},{0x1f,0x20,0x40,0x20,0x1f},
 {0x3f,0x40,0x38,0x40,0x3f},{0x63,0x14,0x08,0x14,0x63},
 {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43}
};
static TaskHandle_t lcd_handle;
static void text(unsigned y, const char *s, uint16_t color) {
    /* Clear only the text strip. Every display write is preemptible. */
    area(8, y, 231, y + 15);
    for (unsigned i = 0; i < 224U * 16U; ++i) pixel(0);
    for (unsigned n = 0; s[n] && n < 18; ++n) {
        if (s[n] < 'A' || s[n] > 'Z') continue;
        area(8 + n * 12, y, 17 + n * 12, y + 13);
        for (unsigned row = 0; row < 14; ++row)
            for (unsigned col = 0; col < 10; ++col)
                pixel((alphabet[s[n]-'A'][col/2] & (1U << (row/2))) ? color : 0);
    }
}
static void lcd_init(void) {
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOD_CLK_ENABLE(); __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE(); __HAL_RCC_GPIOG_CLK_ENABLE(); __HAL_RCC_FSMC_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_3, GPIO_PIN_RESET);
    g.Mode = GPIO_MODE_OUTPUT_PP; g.Pull = GPIO_NOPULL; g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Pin = GPIO_PIN_9; HAL_GPIO_Init(GPIOF, &g);
    g.Pin = GPIO_PIN_3; HAL_GPIO_Init(GPIOD, &g);
    g.Mode = GPIO_MODE_AF_PP; g.Alternate = GPIO_AF12_FSMC; g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    g.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15; HAL_GPIO_Init(GPIOD, &g);
    g.Pin = GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10; HAL_GPIO_Init(GPIOE, &g);
    g.Pin = GPIO_PIN_10; HAL_GPIO_Init(GPIOG, &g);
    vTaskDelay(pdMS_TO_TICKS(20)); HAL_GPIO_WritePin(GPIOD, GPIO_PIN_3, GPIO_PIN_SET);
    vTaskDelay(pdMS_TO_TICKS(120));
    FSMC_Bank1->BTCR[4] = (1U << 12) | (1U << 14);
    FSMC_Bank1->BTCR[5] = 15U | (60U << 8);
    FSMC_Bank1E->BWTR[4] = 3U | (3U << 8);
    FSMC_Bank1->BTCR[4] |= 1U;
    cmd(0x01); vTaskDelay(pdMS_TO_TICKS(150));
    command_data(0x36, 0x00); command_data(0x3a, 0x55);
    cmd(0xb2); data(0x0c); data(0x0c); data(0x00); data(0x33); data(0x33);
    command_data(0xb7, 0x35); command_data(0xbb, 0x37);
    command_data(0xc0, 0x2c); command_data(0xc2, 0x01);
    command_data(0xc3, 0x12); command_data(0xc4, 0x20); command_data(0xc6, 0x0f);
    cmd(0xd0); data(0xa4); data(0xa1);
    static const uint8_t gamma_pos[] = {0xd0,0x04,0x0d,0x11,0x13,0x2b,0x3f,0x54,0x4c,0x18,0x0d,0x0b,0x1f,0x23};
    static const uint8_t gamma_neg[] = {0xd0,0x04,0x0c,0x11,0x13,0x2c,0x3f,0x44,0x51,0x2f,0x1f,0x1f,0x20,0x23};
    cmd(0xe0); for (unsigned i = 0; i < sizeof gamma_pos; ++i) data(gamma_pos[i]);
    cmd(0xe1); for (unsigned i = 0; i < sizeof gamma_neg; ++i) data(gamma_neg[i]);
    cmd(0x21); cmd(0x11); vTaskDelay(pdMS_TO_TICKS(120));
    cmd(0x29); vTaskDelay(pdMS_TO_TICKS(20));
    area(0,0,239,239); for (unsigned i = 0; i < 240U*240U; ++i) pixel(0);
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_SET);
}
static void lcd_task(void *arg) {
    (void)arg; lcd_init(); uint32_t previous = 0xffffffffUL;
    product_ap_snapshot_t previous_ap = {0xffffU, 0xffffU, 0xffU};
    static const char *states[] = {"DISARMED", "ARMED", "ALARM", "FAULT"};
    for (;;) {
        uint32_t snapshot = product_control_snapshot();
        if (snapshot != previous) {
            unsigned state = snapshot & 0xffU;
            text(16, "SMARTGUARD", 0xffff);
            text(48, state < 4 ? states[state] : "FAULT", state == 1 ? 0x07e0 : state >= 2 ? 0xf800 : 0xffff);
            text(80, (snapshot & 0x100U) ? "SENSOR READY" : "SENSOR FAULT", 0xffff);
            unsigned prediction = snapshot >> 24;
            text(112, prediction == 0 ? "STATIONARY" : prediction == 1 ? "MINOR DISTURBANCE" : prediction == 2 ? "MOVEMENT ALERT" : "NO VALID DATA", 0xffff);
        }
        if (snapshot & 0x10000U) {
            product_ap_snapshot_t ap = product_diagnostics_snapshot();
            if (ap.status != previous_ap.status || ap.light_raw != previous_ap.light_raw || ap.proximity_raw != previous_ap.proximity_raw) {
                text(144, ap.status == 1 ? "LIGHT PROX READY" : ap.status == 3 ? "PROX OVERFLOW" : "LIGHT PROX FAULT", ap.status == 1 ? 0x07e0 : 0xf800);
                char values[19];
                /* Decimal-free bounded display fields, avoids float formatting. */
                (void)snprintf(values, sizeof values, "L%05u P%04u", ap.light_raw, ap.proximity_raw);
                text(176, values, 0xffff);
                previous_ap = ap;
            }
        } else if (previous_ap.status != 0xffU) {
            text(144, "PRESS LEFT DIAG", 0xffff);
            text(176, "                ", 0xffff);
            previous_ap.status = 0xffU;
        }
        previous = snapshot;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
void product_lcd_start(void) {
    if (xTaskCreate(lcd_task, "lcd", 384, NULL, 1, &lcd_handle) != pdPASS) {
        __disable_irq(); for (;;) {}
    }
}
uint32_t product_lcd_stack_words(void) { return lcd_handle ? uxTaskGetStackHighWaterMark(lcd_handle) : 0U; }
#endif
