/*
 * master.h
 * Master node: SYNC every SYNC_PERIOD_MS, heartbeat every HEARTBEAT_PERIOD_MS
 * (and right away after recovering from bus-off), forwards commands, and
 * keeps a status table of the nodes from their telemetry.
 */
#ifndef MASTER_H
#define MASTER_H

#include <stdint.h>
#include "can_if.h"
#include "node.h"

#define NUM_NODES        3
#define NODE_OFFLINE_MS  50     /* 5 missed SYNC slots */

typedef struct {
    int      seen;
    uint8_t  state;
    uint8_t  flags;
    uint8_t  last_seq;
    uint32_t data;
    uint32_t last_seen_ms;
    uint32_t telemetry;
    uint32_t dropped;           /* sequence gaps */
} node_status_t;

typedef struct {
    const can_ops_t *ops;
    void *port;
    uint32_t last_sync_ms, last_hb_ms;
    uint8_t  sync_seq, hb_seq, cmd_seq;
    int      was_bus_off;
    node_status_t nodes[NUM_NODES + 1];
    void (*print)(const char *line);   /* UART on the board, stdout in sim, may be NULL */
    uint32_t tx_dropped;
} master_ctx_t;

void master_init(master_ctx_t *mc, const can_ops_t *ops, void *port, void (*print)(const char *));
void master_poll(master_ctx_t *mc, uint32_t now_ms);
int  master_command(master_ctx_t *mc, uint8_t node, uint8_t code, uint32_t data);
void master_estop(master_ctx_t *mc);
int  master_node_online(const master_ctx_t *mc, uint8_t node, uint32_t now_ms);

#endif
