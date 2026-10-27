/*
 * node.h
 * Node state machine.
 *   INIT -> RUN   once the first SYNC/heartbeat from master arrives
 *   RUN  -> SAFE  master heartbeat missing for HEARTBEAT_TIMEOUT_MS, or bus-off
 *   SAFE -> RUN   heartbeats resume (decide: immediately, or after N in a row?)
 */
#ifndef NODE_H
#define NODE_H

#include <stdint.h>

#define HEARTBEAT_PERIOD_MS   100
#define HEARTBEAT_TIMEOUT_MS  300
#define SYNC_PERIOD_MS        10

typedef enum { NODE_INIT, NODE_RUN, NODE_SAFE } node_state_t;

void node_init(uint8_t id);
void node_poll(uint32_t now_ms);     /* called from the main loop */
void node_enter_safe(void);          /* outputs to known-safe values */
node_state_t node_state(void);

#endif
