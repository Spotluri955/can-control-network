/*
 * can_drv.h
 * bxCAN implementation of can_ops_t (can_if.h) for the STM32F103.
 */
#ifndef CAN_DRV_H
#define CAN_DRV_H

#include "can_if.h"

extern const can_ops_t can_drv_ops;

void can_drv_init(uint8_t my_id);
uint32_t can_drv_rx_dropped(void);

#endif
