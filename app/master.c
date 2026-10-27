/*
 * master.c
 * Master node: SYNC every SYNC_PERIOD_MS, heartbeat, commands from UART,
 * and forwards node telemetry out USART1 as one line per message.
 */
#include "main.h"
#include "node.h"
#include "can_drv.h"

#define NUM_NODES 3

typedef struct {
    uint8_t  state;
    uint8_t  flags;
    uint8_t  last_seq;
    uint32_t last_seen_ms;
    uint32_t dropped;        /* seq gaps */
} node_status_t;

static node_status_t nodes[NUM_NODES + 1];

void master_poll(uint32_t now_ms)
{
    /* TODO: SYNC + heartbeat timers
     * TODO: drain rx, update nodes[], detect seq gaps
     * TODO: print "t,node,state,flags,tec,rec,data" over UART
     * TODO: parse simple UART commands ("cmd <node> <code> <data>")
     */
}
