/*
 * main.h
 * Board header. Same name CubeMX uses, so app/ builds either way.
 */
#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

void Error_Handler(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *h);
void app_main(void);

#endif
