/*
 * can_drv.c
 * bxCAN: init with ABOM, filters, RX FIFO0 interrupt into a ring buffer,
 * error/bus-off callback just sets flags (no work in the ISR).
 */
#include "main.h"
#include "can_drv.h"

extern CAN_HandleTypeDef hcan;

#define RX_RING_SIZE 16

static can_msg_t rx_ring[RX_RING_SIZE];
static volatile uint8_t rx_head, rx_tail;
static volatile uint8_t busoff_flag;

void can_drv_init(uint8_t my_id)
{
    /* TODO: make sure hcan.Init.AutoBusOff = ENABLE (ABOM)
     * TODO: HAL_CAN_ConfigFilter: accept dst == my_id or dst == 0xF
     *       (mask mode on ID[3:0] -- work out the mask bits, the filter
     *        registers hold the ID shifted left by 5 for standard IDs)
     * TODO: HAL_CAN_Start
     * TODO: HAL_CAN_ActivateNotification(RX_FIFO0_MSG_PENDING | BUSOFF | ERROR | LAST_ERROR_CODE)
     */
}

int can_drv_send(const can_msg_t *m)
{
    /* TODO: proto_pack, check HAL_CAN_GetTxMailboxesFreeLevel, HAL_CAN_AddTxMessage */
    return -1;
}

int can_drv_recv(can_msg_t *m)
{
    /* TODO: pop from rx_ring (disable IRQ around head/tail if needed) */
    return -1;
}

uint8_t can_drv_tec(void) { return (uint8_t)((hcan.Instance->ESR >> 16) & 0xFF); }
uint8_t can_drv_rec(void) { return (uint8_t)((hcan.Instance->ESR >> 24) & 0xFF); }
int can_drv_bus_off(void) { return (hcan.Instance->ESR & CAN_ESR_BOFF) != 0; }

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *h)
{
    /* TODO: HAL_CAN_GetRxMessage, proto_unpack, push into rx_ring (drop if full, count drops) */
}

void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *h)
{
    /* TODO: set busoff_flag if HAL_CAN_ERROR_BOF, count errors */
}
