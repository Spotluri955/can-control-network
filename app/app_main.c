/*
 * app_main.c
 * Called from CubeMX main() after the HAL init calls.
 *   PB12/PB13  node ID jumpers (to GND = 1), all boards run the same binary
 *   PC13       on-board LED (active low): on = RUN
 *   PA8        TIM1_CH1 PWM = the node's output (duty 0-100 %)
 *   PA0        ADC1_IN0, e.g. a potentiometer = the node's "sensor"
 *   USART1     master only: telemetry lines to the PC (tools/can_monitor.py)
 */
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "can_drv.h"
#include "master.h"
#include "node.h"
#include "watchdog.h"

extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim1;
extern UART_HandleTypeDef huart1;

static node_ctx_t node;
static master_ctx_t master;

static uint8_t read_node_id(void)
{
    uint8_t id = 0;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_12) == GPIO_PIN_RESET) id |= 1;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_13) == GPIO_PIN_RESET) id |= 2;
    return id;
}

static void hw_set_output(void *hw, uint8_t duty)
{
    (void)hw;
    /* ARR is 999 in CubeMX -> CCR = duty * 10 */
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, (uint32_t)duty * 10u);
}

static uint32_t hw_read_sensor(void *hw)
{
    uint32_t v = 0;
    (void)hw;
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 1) == HAL_OK)
        v = HAL_ADC_GetValue(&hadc1);       /* 12-bit raw */
    HAL_ADC_Stop(&hadc1);
    return v;
}

static const node_hw_t board_hw = { hw_set_output, hw_read_sensor };

static void uart_print(const char *line)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)strlen(line), 5);
    HAL_UART_Transmit(&huart1, (uint8_t *)"\r\n", 2, 5);
}

void app_main(void)
{
    uint8_t id = read_node_id();
    reset_reason_t why = watchdog_reset_reason();

    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    can_drv_init(id);

    if (id == NODE_MASTER) {
        master_init(&master, &can_drv_ops, NULL, uart_print);
        uart_print(why == RESET_IWDG ? "# master boot (watchdog reset)" : "# master boot");
    } else {
        node_init(&node, id, &can_drv_ops, NULL, &board_hw, NULL, why == RESET_IWDG);
    }
    watchdog_init();

    while (1) {
        uint32_t now = HAL_GetTick();

        if (id == NODE_MASTER) {
            master_poll(&master, now);
        } else {
            node_poll(&node, now);
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13,
                              node.state == NODE_RUN ? GPIO_PIN_RESET : GPIO_PIN_SET);
            if (node.hang_requested)
                while (1)               /* simulated firmware hang: IWDG resets us */
                    ;
        }
        watchdog_kick();
    }
}
