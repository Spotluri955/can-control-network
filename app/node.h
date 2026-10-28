/*
 * node.h
 * Slave node state machine.
 *   INIT -> RUN   first SYNC or HEARTBEAT from the master
 *   RUN  -> SAFE  nothing from the master (SYNC or heartbeat) for HEARTBEAT_TIMEOUT_MS,
 *                 bus-off, or E-STOP
 *   SAFE -> RUN   a SYNC or heartbeat arrives after the cause is gone
 *                 (E-STOP stays latched until CMD_RESUME)
 * In SAFE the output is forced to 0 and commands are rejected, but the node
 * keeps sending telemetry so the master can see it.
 */
#ifndef NODE_H
#define NODE_H

#include <stdint.h>
#include "can_if.h"

#define HEARTBEAT_PERIOD_MS   100
#define HEARTBEAT_TIMEOUT_MS  300
#define SYNC_PERIOD_MS        10
#define SLOT_MS               1     /* node N transmits N slots after SYNC */

typedef struct {
    uint8_t id;
    node_state_t state;
    const can_ops_t *ops;
    void *port;
    const node_hw_t *hw;
    void *hw_ctx;

    uint32_t last_master_ms;
    uint32_t sync_ms;
    int      tel_pending;
    uint8_t  tel_seq, ack_seq;
    uint8_t  flags;              /* sticky FLAG_BUSOFF_SEEN / FLAG_WDG_RESET */
    int      estop;
    uint8_t  output;
    int      hang_requested;     /* CMD_HANG: caller stops kicking the watchdog */
    uint32_t tx_dropped;
} node_ctx_t;

void node_init(node_ctx_t *n, uint8_t id, const can_ops_t *ops, void *port,
               const node_hw_t *hw, void *hw_ctx, int wdg_reset);
void node_poll(node_ctx_t *n, uint32_t now_ms);

#endif
