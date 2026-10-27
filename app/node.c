/*
 * node.c
 * Slave node logic. Main loop only -- the ISRs just queue messages.
 */
#include "main.h"
#include "node.h"
#include "can_drv.h"
#include "watchdog.h"

static node_state_t state = NODE_INIT;
static uint8_t my_id;
static uint32_t last_master_ms;
static uint8_t tx_seq;

void node_init(uint8_t id)
{
    my_id = id;
    node_enter_safe();
}

void node_enter_safe(void)
{
    /* TODO: drive outputs (LED/PWM/relay) to safe values */
    state = NODE_SAFE;
}

node_state_t node_state(void) { return state; }

void node_poll(uint32_t now_ms)
{
    /* TODO: drain can_drv_recv: SYNC -> schedule my telemetry slot,
     *       COMMAND -> act + ACK, HEARTBEAT -> last_master_ms = now
     * TODO: heartbeat timeout / bus-off -> node_enter_safe()
     * TODO: send telemetry in my slot after SYNC
     * TODO: watchdog_kick() -- only if the loop is actually healthy
     */
}
