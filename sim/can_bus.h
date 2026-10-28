/*
 * can_bus.h
 * Bit-level model of a 500 kbps CAN bus with 4 controllers, for running the
 * real node.c / master.c on a PC. Models:
 *   - arbitration (lowest ID wins), real frame length incl. CRC-15 and bit stuffing
 *   - 3 TX mailboxes and a 16-deep RX ring per controller, acceptance filter
 *   - TEC/REC: +8 per TX error, -1 per good TX/RX, error-passive at 128,
 *     bus-off above 255, ABOM recovery after 128 x 11 recessive bits
 *   - ACK error when nobody else is on the bus
 *   - CANH-CANL short (bus stuck recessive: every transmission fails)
 *   - node power off/on, firmware hang + IWDG reset, boot time
 */
#ifndef CAN_BUS_H
#define CAN_BUS_H

#include <stdint.h>
#include "../app/can_if.h"
#include "../app/master.h"
#include "../app/node.h"

#define BIT_US          2           /* 500 kbps */
#define BITS_PER_MS     (1000 / BIT_US)
#define NUM_CTRL        (NUM_NODES + 1)
#define TX_MAILBOXES    3
#define RX_DEPTH        16
#define POLL_EVERY_BITS 50          /* main loop runs every 100 us */
#define BOOT_MS         30          /* reset -> first main loop pass (clock + HAL init) */

typedef struct {
    int id;
    /* controller */
    can_msg_t tx[TX_MAILBOXES];
    int tx_used[TX_MAILBOXES];
    can_msg_t rx[RX_DEPTH];
    int rx_head, rx_tail;
    uint32_t rx_dropped;
    int tec, rec, bus_off;
    int recessive_run, recovery_count;
    uint32_t bus_off_events;
    /* board */
    int powered, hung;
    uint64_t boot_until, last_kick;
    uint32_t wdg_resets;
    uint8_t output;
    uint32_t sensor;
} sim_port_t;

typedef struct {
    sim_port_t port[NUM_CTRL];
    node_ctx_t node[NUM_CTRL];     /* index 1..NUM_NODES */
    master_ctx_t master;
    uint64_t bit;                  /* current time in bit periods */
    uint64_t iwdg_bits;            /* IWDG timeout */

    /* bus */
    int busy_left, busy_owner, busy_mailbox, busy_is_error, ifs_left;
    int fault_short;

    /* stats */
    uint64_t busy_bits;
    uint32_t frames_ok, frames_err;
    void (*on_frame)(void *user, const can_msg_t *m, uint64_t bit);
    void *user;
} sim_t;

extern const can_ops_t sim_can_ops;

void     sim_init(sim_t *s, double lsi_khz);
void     sim_run_ms(sim_t *s, uint32_t ms);
uint32_t sim_now_ms(const sim_t *s);
void     sim_power(sim_t *s, int id, int on);
int      frame_bits(const can_msg_t *m);      /* SOF..EOF incl. stuffing, excl. IFS */

#endif
