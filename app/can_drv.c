/*
 * can_drv.c
 * bxCAN on the F103: filters, RX FIFO0 interrupt into a ring buffer, error
 * counters straight from CAN_ESR. Bus-off recovery is done by hardware
 * (ABOM = 1, set in CubeMX as "Automatic Bus-Off Management").
 *
 * The `port` argument from can_ops_t is unused here -- there's one CAN.
 */
#include "main.h"
#include "can_drv.h"

extern CAN_HandleTypeDef hcan;

#define RX_RING_SIZE 16     /* power of 2 */

static can_msg_t rx_ring[RX_RING_SIZE];
static volatile uint8_t rx_head, rx_tail;
static volatile uint32_t rx_dropped;

/* 32-bit mask-mode filter for one standard ID pattern.
 * Register layout (RM0008 24.7.4): [31:21] STID, [20:3] EXID, [2] IDE, [1] RTR.
 * Masking IDE and RTR to 0 means only standard data frames get through. */
static void set_filter(uint32_t bank, uint16_t id, uint16_t mask)
{
    CAN_FilterTypeDef f;
    f.FilterBank = bank;
    f.FilterMode = CAN_FILTERMODE_IDMASK;
    f.FilterScale = CAN_FILTERSCALE_32BIT;
    f.FilterIdHigh = (uint32_t)id << 5;
    f.FilterIdLow = 0x0000;
    f.FilterMaskIdHigh = (uint32_t)mask << 5;
    f.FilterMaskIdLow = 0x0006;          /* IDE and RTR must match (0) */
    f.FilterFIFOAssignment = CAN_RX_FIFO0;
    f.FilterActivation = ENABLE;
    f.SlaveStartFilterBank = 14;
    HAL_CAN_ConfigFilter(&hcan, &f);
}

void can_drv_init(uint8_t my_id)
{
    if (my_id == NODE_MASTER) {
        set_filter(0, 0x000, 0x000);                 /* master hears everything */
    } else {
        set_filter(0, my_id, 0x00F);                 /* dst == me */
        set_filter(1, NODE_BROADCAST, 0x00F);        /* dst == broadcast */
    }
    HAL_CAN_Start(&hcan);
    HAL_CAN_ActivateNotification(&hcan, CAN_IT_RX_FIFO0_MSG_PENDING |
                                        CAN_IT_ERROR_WARNING | CAN_IT_ERROR_PASSIVE |
                                        CAN_IT_BUSOFF | CAN_IT_LAST_ERROR_CODE | CAN_IT_ERROR);
}

static int drv_send(void *port, const can_msg_t *m)
{
    CAN_TxHeaderTypeDef hdr;
    uint8_t data[8];
    uint16_t id;
    uint32_t mailbox;
    (void)port;

    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0)
        return -1;
    proto_pack(m, &id, data);
    hdr.StdId = id;
    hdr.ExtId = 0;
    hdr.IDE = CAN_ID_STD;
    hdr.RTR = CAN_RTR_DATA;
    hdr.DLC = 8;
    hdr.TransmitGlobalTime = DISABLE;
    return HAL_CAN_AddTxMessage(&hcan, &hdr, data, &mailbox) == HAL_OK ? 0 : -1;
}

static int drv_recv(void *port, can_msg_t *m)
{
    (void)port;
    if (rx_tail == rx_head)
        return -1;
    *m = rx_ring[rx_tail];
    rx_tail = (rx_tail + 1) & (RX_RING_SIZE - 1);
    return 0;
}

static uint8_t drv_tec(void *port) { (void)port; return (uint8_t)((hcan.Instance->ESR >> 16) & 0xFF); }
static uint8_t drv_rec(void *port) { (void)port; return (uint8_t)((hcan.Instance->ESR >> 24) & 0xFF); }
static int drv_bus_off(void *port) { (void)port; return (hcan.Instance->ESR & CAN_ESR_BOFF) != 0; }

const can_ops_t can_drv_ops = { drv_send, drv_recv, drv_tec, drv_rec, drv_bus_off };

uint32_t can_drv_rx_dropped(void) { return rx_dropped; }

/* ISR context: copy out, unpack, push. Single producer (ISR), single
 * consumer (main loop), so head/tail need no lock. */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *h)
{
    CAN_RxHeaderTypeDef rxh;
    uint8_t data[8];
    can_msg_t m;
    uint8_t next;

    while (HAL_CAN_GetRxFifoFillLevel(h, CAN_RX_FIFO0) > 0) {
        if (HAL_CAN_GetRxMessage(h, CAN_RX_FIFO0, &rxh, data) != HAL_OK)
            return;
        if (rxh.IDE != CAN_ID_STD || rxh.DLC != 8 || proto_unpack((uint16_t)rxh.StdId, data, &m) != 0)
            continue;
        next = (rx_head + 1) & (RX_RING_SIZE - 1);
        if (next == rx_tail) {
            rx_dropped++;
            continue;
        }
        rx_ring[rx_head] = m;
        rx_head = next;
    }
}

void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *h)
{
    /* Nothing to do: TEC/REC/BOFF are read from ESR in the main loop, and
     * ABOM brings the controller back after 128 x 11 recessive bits.
     * Clear the error code so HAL doesn't keep re-entering. */
    HAL_CAN_ResetError(h);
}
