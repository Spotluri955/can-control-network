/*
 * node.c
 * Slave node logic. Called from the main loop only; the CAN ISR just
 * queues received frames.
 */
#include "node.h"

static void enter_safe(node_ctx_t *n)
{
    n->state = NODE_SAFE;
    n->output = 0;
    n->hw->set_output(n->hw_ctx, 0);
}

static void enter_run(node_ctx_t *n)
{
    n->state = NODE_RUN;
    n->hw->set_output(n->hw_ctx, n->output);
}

static uint8_t current_flags(node_ctx_t *n)
{
    uint8_t f = n->flags;
    if (n->state == NODE_SAFE)
        f |= FLAG_SAFE;
    if (n->ops->tec(n->port) > 127 || n->ops->rec(n->port) > 127)
        f |= FLAG_ERR_PASSIVE;
    if (n->estop)
        f |= FLAG_ESTOP;
    return f;
}

static void send(node_ctx_t *n, uint8_t type, uint8_t code, uint8_t seq, uint32_t data)
{
    can_msg_t m;
    m.type = type;
    m.src = n->id;
    m.dst = NODE_MASTER;
    m.code = code;
    m.seq = seq;
    m.data = data;
    m.flags = current_flags(n);
    m.state = (uint8_t)n->state;
    if (n->ops->send(n->port, &m) != 0)
        n->tx_dropped++;
}

static void handle_command(node_ctx_t *n, const can_msg_t *m)
{
    uint32_t result = ACK_OK;

    switch (m->code) {
    case CMD_PING:
        break;
    case CMD_SET_OUTPUT:
        if (n->state != NODE_RUN) {
            result = ACK_REJECTED;
            break;
        }
        n->output = (uint8_t)(m->data > 100 ? 100 : m->data);
        n->hw->set_output(n->hw_ctx, n->output);
        break;
    case CMD_RESUME:
        n->estop = 0;
        break;
    case CMD_HANG:
        n->hang_requested = 1;
        break;
    default:
        result = ACK_UNKNOWN;
        break;
    }
    send(n, MSG_ACK, m->code, m->seq, result);
}

void node_init(node_ctx_t *n, uint8_t id, const can_ops_t *ops, void *port,
               const node_hw_t *hw, void *hw_ctx, int wdg_reset)
{
    n->id = id;
    n->ops = ops;
    n->port = port;
    n->hw = hw;
    n->hw_ctx = hw_ctx;
    n->last_master_ms = 0;
    n->sync_ms = 0;
    n->tel_pending = 0;
    n->tel_seq = 0;
    n->ack_seq = 0;
    n->flags = wdg_reset ? FLAG_WDG_RESET : 0;
    n->estop = 0;
    n->output = 0;
    n->hang_requested = 0;
    n->tx_dropped = 0;
    n->state = NODE_INIT;
    hw->set_output(hw_ctx, 0);
}

void node_poll(node_ctx_t *n, uint32_t now_ms)
{
    can_msg_t m;
    int heard_master = 0;

    while (n->ops->recv(n->port, &m) == 0) {
        if (m.src != NODE_MASTER)
            continue;
        switch (m.type) {
        case MSG_ESTOP:
            n->estop = 1;
            enter_safe(n);
            break;
        case MSG_SYNC:
            n->sync_ms = now_ms;
            n->tel_pending = 1;
            heard_master = 1;
            break;
        case MSG_HEARTBEAT:
            heard_master = 1;
            break;
        case MSG_COMMAND:
            handle_command(n, &m);
            break;
        default:
            break;
        }
    }

    if (heard_master)
        n->last_master_ms = now_ms;

    if (n->ops->bus_off(n->port))
        n->flags |= FLAG_BUSOFF_SEEN;

    switch (n->state) {
    case NODE_INIT:
        if (heard_master)
            enter_run(n);
        break;
    case NODE_RUN:
        if (n->ops->bus_off(n->port) || now_ms - n->last_master_ms > HEARTBEAT_TIMEOUT_MS)
            enter_safe(n);
        break;
    case NODE_SAFE:
        if (heard_master && !n->estop && !n->ops->bus_off(n->port))
            enter_run(n);
        break;
    }

    /* telemetry in my slot after the last SYNC */
    if (n->tel_pending && now_ms - n->sync_ms >= (uint32_t)n->id * SLOT_MS) {
        n->tel_pending = 0;
        send(n, MSG_TELEMETRY, TEL_STATUS, n->tel_seq++, n->hw->read_sensor(n->hw_ctx));
    }
}
