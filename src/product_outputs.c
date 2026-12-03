#ifdef SMARTGUARD_PRODUCT
#include "product_outputs.h"
#include "matrix_pattern.h"
#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"

/* DMA buffer is in normal SRAM; the control task alone updates it while idle. */
#define LEDS 19U
#define FRAME_WORDS MATRIX_FRAME_WORDS
static uint16_t frame[FRAME_WORDS];
static TIM_HandleTypeDef matrix_timer, buzzer_timer;
static DMA_HandleTypeDef matrix_dma;
static volatile uint8_t dma_done, dma_failed;
static uint8_t busy, buzzer_on;
static TickType_t started;
static int last_color = -1;
static int last_step = -1;
static unsigned output_error;
#ifdef SMARTGUARD_MATRIX_CLEAR_TEST
static TickType_t clear_test_last;
#endif
unsigned product_outputs_error(void) { return output_error; }

void DMA1_Stream5_IRQHandler(void) { HAL_DMA_IRQHandler(&matrix_dma); }
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim) {
    if (htim == &matrix_timer) { __HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_2, 0); dma_done = 1; }
}
void HAL_TIM_ErrorCallback(TIM_HandleTypeDef *htim) { if (htim == &matrix_timer) dma_failed = 1; }

int product_outputs_init(void) {
    GPIO_InitTypeDef g = {0}; TIM_OC_InitTypeDef oc = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE(); __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_TIM3_CLK_ENABLE(); __HAL_RCC_TIM1_CLK_ENABLE(); __HAL_RCC_DMA1_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_2, GPIO_PIN_SET);
    g.Pin = GPIO_PIN_2; g.Mode = GPIO_MODE_OUTPUT_PP; g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW; HAL_GPIO_Init(GPIOF, &g);
    g.Pin = GPIO_PIN_7; g.Mode = GPIO_MODE_AF_PP; g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_VERY_HIGH; g.Alternate = GPIO_AF2_TIM3; HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_0; g.Alternate = GPIO_AF1_TIM1; HAL_GPIO_Init(GPIOB, &g);
    matrix_timer.Instance = TIM3; matrix_timer.Init.Prescaler = 0;
    matrix_timer.Init.CounterMode = TIM_COUNTERMODE_UP; matrix_timer.Init.Period = 104;
    matrix_timer.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    if (HAL_TIM_PWM_Init(&matrix_timer) != HAL_OK) return 0;
    oc.OCMode = TIM_OCMODE_PWM1; oc.Pulse = 0; oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&matrix_timer, &oc, TIM_CHANNEL_2) != HAL_OK) return 0;
    matrix_dma.Instance = DMA1_Stream5; matrix_dma.Init.Channel = DMA_CHANNEL_5;
    matrix_dma.Init.Direction = DMA_MEMORY_TO_PERIPH; matrix_dma.Init.PeriphInc = DMA_PINC_DISABLE;
    matrix_dma.Init.MemInc = DMA_MINC_ENABLE; matrix_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    matrix_dma.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD; matrix_dma.Init.Mode = DMA_NORMAL;
    matrix_dma.Init.Priority = DMA_PRIORITY_HIGH; matrix_dma.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&matrix_dma) != HAL_OK) return 0;
    __HAL_LINKDMA(&matrix_timer, hdma[TIM_DMA_ID_CC2], matrix_dma);
    HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 6, 0); HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
    buzzer_timer.Instance = TIM1; buzzer_timer.Init.Prescaler = 167;
    buzzer_timer.Init.CounterMode = TIM_COUNTERMODE_UP; buzzer_timer.Init.Period = 499;
    buzzer_timer.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    if (HAL_TIM_PWM_Init(&buzzer_timer) != HAL_OK) return 0;
    oc.Pulse = 250; oc.OCNPolarity = TIM_OCNPOLARITY_HIGH;
    oc.OCIdleState = TIM_OCIDLESTATE_RESET; oc.OCNIdleState = TIM_OCNIDLESTATE_RESET;
    if (HAL_TIM_PWM_ConfigChannel(&buzzer_timer, &oc, TIM_CHANNEL_2) != HAL_OK) return 0;
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_2, GPIO_PIN_RESET);
    return 1;
}

int product_outputs_update(security_state_t state, uint8_t prediction, unsigned phase) {
    if (busy && (dma_done || dma_failed || (xTaskGetTickCount() - started) > pdMS_TO_TICKS(100))) {
        int ok = dma_done && !dma_failed;
        int failed = dma_failed;
        HAL_TIM_PWM_Stop_DMA(&matrix_timer, TIM_CHANNEL_2);
        __HAL_TIM_SET_COMPARE(&matrix_timer, TIM_CHANNEL_2, 0);
        busy = 0; dma_done = dma_failed = 0;
        if (!ok) { output_error = failed ? 2U : 1U; return 0; }
    }
    int alarm = state == SECURITY_ALARM;
    if (alarm && !buzzer_on) {
        if (HAL_TIMEx_PWMN_Start(&buzzer_timer, TIM_CHANNEL_2) != HAL_OK) { output_error = 3; return 0; }
        buzzer_on = 1;
    } else if (!alarm && buzzer_on) {
        if (HAL_TIMEx_PWMN_Stop(&buzzer_timer, TIM_CHANNEL_2) != HAL_OK) { output_error = 4; return 0; }
        buzzer_on = 0;
    }
    /* Steady red distinguishes a fault from a disarmed, unlit unit. */
    int color = (int)matrix_pattern_select(state, prediction, phase);
    int step = color == MATRIX_AMBER ? (int)((xTaskGetTickCount() / pdMS_TO_TICKS(120)) % LEDS) : -1;
#ifdef SMARTGUARD_MATRIX_CLEAR_TEST
    /* Diagnostic build intentionally suppresses all matrix security patterns. */
    color = MATRIX_OFF; step = -1;
    if (!busy && (xTaskGetTickCount() - clear_test_last) >= pdMS_TO_TICKS(1000)) {
        last_color = -1;
        clear_test_last = xTaskGetTickCount();
    }
#endif
    if (matrix_needs_update(busy, last_color, last_step, color, step)) {
        matrix_encode_frame(frame, (unsigned)color, (unsigned)(step < 0 ? 0 : step));
        if (HAL_TIM_PWM_Start_DMA(&matrix_timer, TIM_CHANNEL_2, (uint32_t *)frame, FRAME_WORDS) != HAL_OK) { output_error = 5; return 0; }
        busy = 1; started = xTaskGetTickCount(); last_color = color; last_step = step;
    }
    return 1;
}
#endif
