/*
 * can_if.h
 * What node.c / master.c need from a CAN controller. The STM32 build fills
 * this in with bxCAN (can_drv.c); the PC simulator fills it in with a
 * simulated bus (sim/can_bus.c). Same node logic runs on both.
 */
#ifndef CAN_IF_H
#define CAN_IF_H

#include <stdint.h>
#include "can_proto.h"

typedef struct {
    int     (*send)(void *port, const can_msg_t *m);   /* 0 = queued, -1 = mailboxes full */
    int     (*recv)(void *port, can_msg_t *m);         /* 0 = got one */
    uint8_t (*tec)(void *port);
    uint8_t (*rec)(void *port);
    int     (*bus_off)(void *port);
} can_ops_t;

/* board-level hooks */
typedef struct {
    void     (*set_output)(void *hw, uint8_t duty);    /* 0 = safe value */
    uint32_t (*read_sensor)(void *hw);
} node_hw_t;

#endif
