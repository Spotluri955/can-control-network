/*
 * app_main.c
 * Called from CubeMX main() after the HAL init calls.
 */
#include "main.h"
#include "node.h"
#include "can_drv.h"
#include "watchdog.h"

void master_poll(uint32_t now_ms);

static uint8_t read_node_id(void)
{
    /* jumpers pull to GND = 1 */
    uint8_t id = 0;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_12) == GPIO_PIN_RESET) id |= 1;
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_13) == GPIO_PIN_RESET) id |= 2;
    return id;
}

void app_main(void)
{
    uint8_t id = read_node_id();
    reset_reason_t why = watchdog_reset_reason();

    can_drv_init(id);
    node_init(id);
    watchdog_init();
    /* TODO: report `why` (telemetry flag or UART on master) */
    (void)why;

    while (1) {
        uint32_t now = HAL_GetTick();
        if (id == NODE_MASTER)
            master_poll(now);
        else
            node_poll(now);
    }
}
