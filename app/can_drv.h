/*
 * can_drv.h
 * Thin layer over the HAL bxCAN driver.
 */
#ifndef CAN_DRV_H
#define CAN_DRV_H

#include "can_proto.h"

void can_drv_init(uint8_t my_id);
int  can_drv_send(const can_msg_t *m);       /* 0 = queued */
int  can_drv_recv(can_msg_t *m);             /* 0 = got one, from the rx ring buffer */
uint8_t can_drv_tec(void);
uint8_t can_drv_rec(void);
int  can_drv_bus_off(void);

#endif
