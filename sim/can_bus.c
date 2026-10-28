/*
 * can_bus.c
 * See can_bus.h. One call to bus_bit() = one bit period on the wire.
 */
#include <string.h>
#include "can_bus.h"

/* ---------------- frame length ---------------- */

static uint16_t crc15_bit(uint16_t crc, int bit)
{
    int nxt = bit ^ ((crc >> 14) & 1);
    crc = (uint16_t)((crc << 1) & 0x7FFF);
    if (nxt)
        crc ^= 0x4599;
    return crc;
}

int frame_bits(const can_msg_t *m)
{
    uint8_t bits[128];
    uint8_t data[8];
    uint16_t id, crc = 0;
    int n = 0, i, b, stuffed = 0, run = 0, last = -1;

    proto_pack(m, &id, data);
    bits[n++] = 0;                                  /* SOF */
    for (i = 10; i >= 0; i--) bits[n++] = (id >> i) & 1;
    bits[n++] = 0;                                  /* RTR */
    bits[n++] = 0;                                  /* IDE */
    bits[n++] = 0;                                  /* r0 */
    for (i = 3; i >= 0; i--) bits[n++] = (8 >> i) & 1;   /* DLC = 8 */
    for (b = 0; b < 8; b++)
        for (i = 7; i >= 0; i--) bits[n++] = (data[b] >> i) & 1;
    for (i = 0; i < n; i++) crc = crc15_bit(crc, bits[i]);
    for (i = 14; i >= 0; i--) bits[n++] = (crc >> i) & 1;

    /* stuff bit after every 5 identical bits, SOF through CRC */
    for (i = 0; i < n; i++) {
        if (bits[i] == last) {
            run++;
        } else {
            last = bits[i];
            run = 1;
        }
        if (run == 5) {
            stuffed++;
            last = !last;       /* the stuff bit starts a new run */
            run = 1;
        }
    }
    return n + stuffed + 1 /* CRC delim */ + 2 /* ACK slot+delim */ + 7 /* EOF */;
}

/* ---------------- can_ops_t for the simulated controller ---------------- */

static int op_send(void *p, const can_msg_t *m)
{
    sim_port_t *port = p;
    int i;
    for (i = 0; i < TX_MAILBOXES; i++) {
        if (!port->tx_used[i]) {
            port->tx[i] = *m;
            port->tx_used[i] = 1;
            return 0;
        }
    }
    return -1;
}

static int op_recv(void *p, can_msg_t *m)
{
    sim_port_t *port = p;
    if (port->rx_tail == port->rx_head)
        return -1;
    *m = port->rx[port->rx_tail];
    port->rx_tail = (port->rx_tail + 1) % RX_DEPTH;
    return 0;
}

static uint8_t op_tec(void *p) { sim_port_t *port = p; return (uint8_t)(port->tec > 255 ? 255 : port->tec); }
static uint8_t op_rec(void *p) { sim_port_t *port = p; return (uint8_t)(port->rec > 255 ? 255 : port->rec); }
static int op_bus_off(void *p) { return ((sim_port_t *)p)->bus_off; }

const can_ops_t sim_can_ops = { op_send, op_recv, op_tec, op_rec, op_bus_off };

/* ---------------- board ---------------- */

static void hw_set_output(void *hw, uint8_t duty) { ((sim_port_t *)hw)->output = duty; }
static uint32_t hw_read_sensor(void *hw) { return ++((sim_port_t *)hw)->sensor; }
static const node_hw_t sim_hw = { hw_set_output, hw_read_sensor };

uint32_t sim_now_ms(const sim_t *s) { return (uint32_t)(s->bit / BITS_PER_MS); }

static void reset_ctrl(sim_t *s, int id, int wdg)
{
    sim_port_t *p = &s->port[id];
    memset(p->tx_used, 0, sizeof(p->tx_used));
    p->rx_head = p->rx_tail = 0;
    p->tec = p->rec = 0;
    p->bus_off = 0;
    p->recessive_run = p->recovery_count = 0;
    p->hung = 0;
    p->boot_until = s->bit + (uint64_t)BOOT_MS * BITS_PER_MS;
    p->last_kick = p->boot_until;
    if (wdg)
        p->wdg_resets++;
    if (s->busy_left && s->busy_owner == id)
        s->busy_left = 1;              /* frame in flight gets cut off */

    if (id == NODE_MASTER)
        master_init(&s->master, &sim_can_ops, p, NULL);
    else
        node_init(&s->node[id], (uint8_t)id, &sim_can_ops, p, &sim_hw, p, wdg);
}

void sim_power(sim_t *s, int id, int on)
{
    s->port[id].powered = on;
    if (on)
        reset_ctrl(s, id, 0);
}

void sim_init(sim_t *s, double lsi_khz)
{
    int i;
    memset(s, 0, sizeof(*s));
    /* IWDG: /32 prescaler, reload 499 -> 16000 LSI ticks */
    s->iwdg_bits = (uint64_t)(32.0 * 500.0 / (lsi_khz * 1000.0) * 1e6 / BIT_US);
    for (i = 0; i < NUM_CTRL; i++) {
        s->port[i].id = i;
        sim_power(s, i, 1);
    }
}

/* ---------------- bus ---------------- */

static void tx_error(sim_port_t *p)
{
    p->tec += 8;
    if (p->tec > 255 && !p->bus_off) {
        p->bus_off = 1;
        p->bus_off_events++;
        p->recessive_run = p->recovery_count = 0;
    }
}

static int pick_winner(sim_t *s, int *mailbox)
{
    int best = -1, best_mb = -1, i, k;
    uint16_t best_id = 0xFFFF;
    for (i = 0; i < NUM_CTRL; i++) {
        sim_port_t *p = &s->port[i];
        if (!p->powered || p->bus_off || s->bit < p->boot_until)
            continue;
        for (k = 0; k < TX_MAILBOXES; k++) {
            uint16_t id;
            uint8_t d[8];
            if (!p->tx_used[k])
                continue;
            proto_pack(&p->tx[k], &id, d);
            if (id < best_id) {
                best_id = id;
                best = i;
                best_mb = k;
            }
        }
    }
    *mailbox = best_mb;
    return best;
}

static int listeners(sim_t *s, int sender)
{
    int i, n = 0;
    for (i = 0; i < NUM_CTRL; i++)
        if (i != sender && s->port[i].powered && !s->port[i].bus_off && s->bit >= s->port[i].boot_until)
            n++;
    return n;
}

static void finish_frame(sim_t *s)
{
    sim_port_t *tx = &s->port[s->busy_owner];
    can_msg_t m = tx->tx[s->busy_mailbox];
    uint16_t id;
    uint8_t d[8];
    int i;

    if (s->busy_is_error)
        return;                         /* error already counted, frame stays queued */

    tx->tx_used[s->busy_mailbox] = 0;
    if (tx->tec > 0)
        tx->tec--;
    s->frames_ok++;

    proto_pack(&m, &id, d);
    for (i = 0; i < NUM_CTRL; i++) {
        sim_port_t *rx = &s->port[i];
        int next;
        if (i == s->busy_owner || !rx->powered || rx->bus_off || s->bit < rx->boot_until)
            continue;
        if (rx->rec > 0)
            rx->rec--;
        if (!proto_accepts((uint8_t)i, id))
            continue;
        next = (rx->rx_head + 1) % RX_DEPTH;
        if (next == rx->rx_tail) {
            rx->rx_dropped++;
            continue;
        }
        rx->rx[rx->rx_head] = m;
        rx->rx_head = next;
    }
    if (s->on_frame)
        s->on_frame(s->user, &m, s->bit);
}

static void bus_bit(sim_t *s)
{
    int recessive, i;

    if (s->busy_left > 0) {
        s->busy_bits++;
        recessive = s->fault_short || s->busy_is_error;
        if (--s->busy_left == 0) {
            finish_frame(s);
            s->ifs_left = 3;
        }
    } else if (s->ifs_left > 0) {
        s->ifs_left--;
        recessive = 1;
    } else {
        int mb, w = pick_winner(s, &mb);
        recessive = 1;
        if (w >= 0) {
            s->busy_owner = w;
            s->busy_mailbox = mb;
            if (s->fault_short) {
                /* SOF reads back recessive -> bit error, then error flag + delimiter */
                tx_error(&s->port[w]);
                s->busy_is_error = 1;
                s->busy_left = 1 + 6 + 8;
                s->frames_err++;
            } else if (listeners(s, w) == 0) {
                /* nobody to ACK: ACK error. Error-passive nodes stop climbing. */
                if (s->port[w].tec < 128)
                    tx_error(&s->port[w]);
                s->busy_is_error = 1;
                s->busy_left = frame_bits(&s->port[w].tx[mb]) - 9 + 8;
                s->frames_err++;
            } else {
                s->busy_is_error = 0;
                s->busy_left = frame_bits(&s->port[w].tx[mb]);
                recessive = 0;
            }
        }
    }

    /* ABOM: a bus-off controller rejoins after 128 runs of 11 recessive bits */
    for (i = 0; i < NUM_CTRL; i++) {
        sim_port_t *p = &s->port[i];
        if (!p->powered || !p->bus_off)
            continue;
        if (!recessive) {
            p->recessive_run = 0;
            continue;
        }
        if (++p->recessive_run == 11) {
            p->recessive_run = 0;
            if (++p->recovery_count == 128) {
                p->bus_off = 0;
                p->tec = p->rec = 0;
                p->recovery_count = 0;
            }
        }
    }
}

static void poll_all(sim_t *s)
{
    int i;
    uint32_t now = sim_now_ms(s);
    for (i = 0; i < NUM_CTRL; i++) {
        sim_port_t *p = &s->port[i];
        if (!p->powered || s->bit < p->boot_until)
            continue;
        if (p->hung) {
            if (s->bit - p->last_kick >= s->iwdg_bits)
                reset_ctrl(s, i, 1);
            continue;
        }
        if (i == NODE_MASTER) {
            master_poll(&s->master, now);
        } else {
            node_poll(&s->node[i], now);
            if (s->node[i].hang_requested) {
                p->hung = 1;               /* stop kicking from here on */
                continue;
            }
        }
        p->last_kick = s->bit;
    }
}

void sim_run_ms(sim_t *s, uint32_t ms)
{
    uint64_t end = s->bit + (uint64_t)ms * BITS_PER_MS;
    while (s->bit < end) {
        if (s->bit % POLL_EVERY_BITS == 0)
            poll_all(s);
        bus_bit(s);
        s->bit++;
    }
}
