/*
 * master.c
 * Master node logic. Same structure as node.c: main loop only.
 */
#include <stdio.h>
#include "master.h"

static int send(master_ctx_t *mc, uint8_t type, uint8_t dst, uint8_t code, uint8_t seq, uint32_t data)
{
    can_msg_t m;
    m.type = type;
    m.src = NODE_MASTER;
    m.dst = dst;
    m.code = code;
    m.seq = seq;
    m.data = data;
    m.flags = 0;
    m.state = NODE_RUN;
    if (mc->ops->send(mc->port, &m) != 0) {
        mc->tx_dropped++;
        return -1;
    }
    return 0;
}

void master_init(master_ctx_t *mc, const can_ops_t *ops, void *port, void (*print)(const char *))
{
    int i;
    mc->ops = ops;
    mc->port = port;
    mc->print = print;
    mc->last_sync_ms = 0;
    mc->last_hb_ms = 0;
    mc->sync_seq = mc->hb_seq = mc->cmd_seq = 0;
    mc->was_bus_off = 0;
    mc->tx_dropped = 0;
    for (i = 0; i <= NUM_NODES; i++) {
        node_status_t *s = &mc->nodes[i];
        s->seen = 0;
        s->state = NODE_INIT;
        s->flags = 0;
        s->last_seq = 0;
        s->data = 0;
        s->last_seen_ms = 0;
        s->telemetry = 0;
        s->dropped = 0;
    }
}

int master_command(master_ctx_t *mc, uint8_t node, uint8_t code, uint32_t data)
{
    return send(mc, MSG_COMMAND, node, code, mc->cmd_seq++, data);
}

void master_estop(master_ctx_t *mc)
{
    send(mc, MSG_ESTOP, NODE_BROADCAST, 0, 0, 0);
}

int master_node_online(const master_ctx_t *mc, uint8_t node, uint32_t now_ms)
{
    const node_status_t *s = &mc->nodes[node];
    return s->seen && now_ms - s->last_seen_ms <= NODE_OFFLINE_MS;
}

static void handle_telemetry(master_ctx_t *mc, const can_msg_t *m, uint32_t now_ms)
{
    node_status_t *s = &mc->nodes[m->src];
    char line[96];

    if (s->seen && (uint8_t)(s->last_seq + 1) != m->seq)
        s->dropped += (uint8_t)(m->seq - s->last_seq - 1);
    s->seen = 1;
    s->last_seq = m->seq;
    s->state = m->state;
    s->flags = m->flags;
    s->data = m->data;
    s->last_seen_ms = now_ms;
    s->telemetry++;

    if (mc->print) {
        snprintf(line, sizeof(line), "%lu,%u,%u,%02x,%u,%u,%lu",
                 (unsigned long)now_ms, m->src, m->state, m->flags,
                 mc->ops->tec(mc->port), mc->ops->rec(mc->port), (unsigned long)m->data);
        mc->print(line);
    }
}

void master_poll(master_ctx_t *mc, uint32_t now_ms)
{
    can_msg_t m;
    int bus_off = mc->ops->bus_off(mc->port);

    while (mc->ops->recv(mc->port, &m) == 0) {
        if (m.src == NODE_MASTER || m.src > NUM_NODES)
            continue;
        if (m.type == MSG_TELEMETRY)
            handle_telemetry(mc, &m, now_ms);
        /* ACKs: nothing to do beyond the UART log for now */
    }

    if (bus_off) {
        mc->was_bus_off = 1;
        return;
    }

    /* just came back from bus-off: tell the nodes right away instead of
     * waiting up to a full heartbeat period */
    if (mc->was_bus_off) {
        mc->was_bus_off = 0;
        mc->last_hb_ms = now_ms - HEARTBEAT_PERIOD_MS;
    }

    if (now_ms - mc->last_sync_ms >= SYNC_PERIOD_MS) {
        if (send(mc, MSG_SYNC, NODE_BROADCAST, 0, mc->sync_seq, 0) == 0)
            mc->sync_seq++;
        mc->last_sync_ms = now_ms;
    }
    if (now_ms - mc->last_hb_ms >= HEARTBEAT_PERIOD_MS) {
        if (send(mc, MSG_HEARTBEAT, NODE_BROADCAST, 0, mc->hb_seq, 0) == 0)
            mc->hb_seq++;
        mc->last_hb_ms = now_ms;
    }
}
