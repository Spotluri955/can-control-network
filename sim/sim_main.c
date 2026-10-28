/*
 * sim_main.c
 * Fault scenarios from TESTS.md, run against the real node/master code on
 * the simulated bus. Writes sim/RESULTS.md. Everything it reports is
 * SIMULATED -- the bench numbers go in TESTS.md's "measured" column.
 *
 * usage: ./sim/can_sim [RESULTS.md]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "can_bus.h"

static FILE *out;

#define P(...) do { printf(__VA_ARGS__); fprintf(out, __VA_ARGS__); } while (0)

/* ---------- helpers ---------- */

static int all_run_seen(sim_t *s, uint32_t since_ms)
{
    int n;
    for (n = 1; n <= NUM_NODES; n++) {
        node_status_t *st = &s->master.nodes[n];
        if (s->node[n].state != NODE_RUN || st->state != NODE_RUN || st->last_seen_ms < since_ms)
            return 0;
    }
    return 1;
}

/* run 1 ms at a time until cond or limit; returns ms waited or -1 */
static int wait_until(sim_t *s, int (*cond)(sim_t *, uint32_t), uint32_t since, uint32_t limit_ms)
{
    uint32_t t0 = sim_now_ms(s), waited;
    for (waited = 0; waited <= limit_ms; waited++) {
        if (cond(s, since))
            return (int)(sim_now_ms(s) - t0);
        sim_run_ms(s, 1);
    }
    return -1;
}

static uint32_t rng_state = 12345;
static uint32_t rnd(uint32_t n)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (rng_state >> 8) % n;
}

/* ---------- A: normal traffic ---------- */

typedef struct {
    uint64_t sync_bit;
    double lat_max[NUM_CTRL], lat_sum[NUM_CTRL];
    uint32_t lat_n[NUM_CTRL];
} lat_t;

static void on_frame(void *user, const can_msg_t *m, uint64_t bit)
{
    lat_t *l = user;
    if (m->type == MSG_SYNC) {
        l->sync_bit = bit;
    } else if (m->type == MSG_TELEMETRY && l->sync_bit) {
        double us = (double)(bit - l->sync_bit) * BIT_US;
        if (us > l->lat_max[m->src]) l->lat_max[m->src] = us;
        l->lat_sum[m->src] += us;
        l->lat_n[m->src]++;
    }
}

static void scenario_normal(void)
{
    sim_t s;
    lat_t lat;
    uint64_t busy0, bit0;
    uint32_t tel0[NUM_CTRL];
    int n;
    can_msg_t sync = { MSG_SYNC, 0, NODE_BROADCAST, 0, 0, 0, 0, NODE_RUN };
    can_msg_t tel = { MSG_TELEMETRY, 1, 0, TEL_STATUS, 0, 1234, 0, NODE_RUN };

    memset(&lat, 0, sizeof(lat));
    sim_init(&s, 40.0);
    sim_run_ms(&s, 200);
    s.on_frame = on_frame;
    s.user = &lat;
    busy0 = s.busy_bits;
    bit0 = s.bit;
    for (n = 1; n <= NUM_NODES; n++) tel0[n] = s.master.nodes[n].telemetry;
    sim_run_ms(&s, 2000);

    P("## A. Normal traffic (2 s, after 200 ms warm-up)\n\n");
    P("- one 8-byte frame on the wire: %d bits (SYNC example) / %d bits (telemetry example), incl. stuffing, + 3 bit IFS\n",
      frame_bits(&sync), frame_bits(&tel));
    P("- bus load: **%.1f %%**\n", 100.0 * (double)(s.busy_bits - busy0) / (double)(s.bit - bit0));
    P("- error frames: %u\n\n", s.frames_err);
    P("| node | telemetry received (expect 200) | seq gaps | SYNC -> telemetry latency avg / max (us) |\n|---|---|---|---|\n");
    for (n = 1; n <= NUM_NODES; n++)
        P("| %d | %u | %u | %.0f / %.0f |\n", n, s.master.nodes[n].telemetry - tel0[n],
          s.master.nodes[n].dropped, lat.lat_sum[n] / (lat.lat_n[n] ? lat.lat_n[n] : 1), lat.lat_max[n]);
    P("\n");
}

/* ---------- B: CANH-CANL short ---------- */

static int bus_short_trial(uint32_t warm_ms, uint32_t len_ms, int *went_safe_ms, uint32_t *busoff_events)
{
    sim_t s;
    uint32_t t0, t_clear;
    int n, rec;

    sim_init(&s, 40.0);
    sim_run_ms(&s, warm_ms);
    t0 = sim_now_ms(&s);
    s.fault_short = 1;
    for (n = 1; n <= NUM_NODES; n++) went_safe_ms[n] = -1;
    while (sim_now_ms(&s) - t0 < len_ms) {
        sim_run_ms(&s, 1);
        for (n = 1; n <= NUM_NODES; n++)
            if (went_safe_ms[n] < 0 && s.node[n].state == NODE_SAFE)
                went_safe_ms[n] = (int)(sim_now_ms(&s) - t0);
    }
    s.fault_short = 0;
    t_clear = sim_now_ms(&s);
    rec = wait_until(&s, all_run_seen, t_clear, 3000);
    *busoff_events = 0;
    for (n = 0; n < NUM_CTRL; n++) *busoff_events += s.port[n].bus_off_events;
    return rec;
}

static void scenario_short(void)
{
    static const uint32_t lens[] = { 100, 500, 1000, 2000 };
    int safe[NUM_CTRL], i, rec, worst = 0, fails = 0;
    double sum = 0;
    uint32_t bo;

    P("## B. CANH-CANL short, then released\n\n");
    P("Recovery = from release until every node is in RUN **and** the master has received RUN telemetry from it.\n\n");
    P("| short length (ms) | node 1/2/3 entered SAFE after (ms) | bus-off events (all ctrls) | recovery after release (ms) |\n|---|---|---|---|\n");
    for (i = 0; i < 4; i++) {
        rec = bus_short_trial(500, lens[i], safe, &bo);
        P("| %u | %d / %d / %d | %u | %d |\n", lens[i], safe[1], safe[2], safe[3], bo, rec);
    }
    for (i = 0; i < 50; i++) {
        rec = bus_short_trial(300 + rnd(200), 50 + rnd(1950), safe, &bo);
        if (rec < 0) fails++;
        else {
            sum += rec;
            if (rec > worst) worst = rec;
        }
    }
    P("\n50 more trials, random short length 50-2000 ms and random phase: "
      "recovery mean **%.1f ms**, worst **%d ms**, %d failed to recover within 3 s.\n\n",
      sum / (50 - fails), worst, fails);
}

/* ---------- C: master power loss ---------- */

static void scenario_master_loss(void)
{
    sim_t s;
    uint32_t t0, t_on;
    int safe[NUM_CTRL], n, rec;

    sim_init(&s, 40.0);
    sim_run_ms(&s, 500);
    t0 = sim_now_ms(&s);
    sim_power(&s, NODE_MASTER, 0);
    for (n = 1; n <= NUM_NODES; n++) safe[n] = -1;
    while (sim_now_ms(&s) - t0 < 1000) {
        sim_run_ms(&s, 1);
        for (n = 1; n <= NUM_NODES; n++)
            if (safe[n] < 0 && s.node[n].state == NODE_SAFE)
                safe[n] = (int)(sim_now_ms(&s) - t0);
    }
    sim_power(&s, NODE_MASTER, 1);
    t_on = sim_now_ms(&s);
    rec = wait_until(&s, all_run_seen, t_on, 3000);

    P("## C. Master power loss for 1 s\n\n");
    P("- nodes 1/2/3 entered SAFE after %d / %d / %d ms (timeout is %d ms)\n",
      safe[1], safe[2], safe[3], HEARTBEAT_TIMEOUT_MS);
    P("- master power-on -> all nodes RUN and reporting: **%d ms** (includes %d ms boot)\n\n", rec, BOOT_MS);
}

/* ---------- D: node firmware hang -> IWDG ---------- */

static int node2_back(sim_t *s, uint32_t since)
{
    node_status_t *st = &s->master.nodes[2];
    return s->port[2].wdg_resets > 0 && st->state == NODE_RUN &&
           (st->flags & FLAG_WDG_RESET) && st->last_seen_ms >= since;
}

static void scenario_hang(void)
{
    static const double lsi[] = { 30.0, 40.0, 60.0 };
    int i;

    P("## D. Node 2 firmware hang (CMD_HANG) -> watchdog reset\n\n");
    P("| LSI | IWDG timeout (calc) | hang -> reset (ms) | hang -> master sees node 2 RUN again (ms) |\n|---|---|---|---|\n");
    for (i = 0; i < 3; i++) {
        sim_t s;
        uint32_t t_hang = 0, t_reset = 0;
        int back;

        sim_init(&s, lsi[i]);
        sim_run_ms(&s, 500);
        master_command(&s.master, 2, CMD_HANG, 0);
        while (!s.port[2].hung) sim_run_ms(&s, 1);
        t_hang = sim_now_ms(&s);
        while (s.port[2].wdg_resets == 0) sim_run_ms(&s, 1);
        t_reset = sim_now_ms(&s);
        back = wait_until(&s, node2_back, t_reset, 3000);
        P("| %.0f kHz | %.0f ms | %u | %d |\n", lsi[i], 32.0 * 500.0 / lsi[i],
          t_reset - t_hang, back < 0 ? -1 : (int)(t_reset - t_hang) + back);
    }
    P("\n");
}

/* ---------- E: node power cycle ---------- */

static int node3_back(sim_t *s, uint32_t since)
{
    node_status_t *st = &s->master.nodes[3];
    return s->node[3].state == NODE_RUN && st->state == NODE_RUN && st->last_seen_ms >= since;
}

static void scenario_power_cycle(void)
{
    sim_t s;
    uint32_t t_on;
    int back, others_ok = 1, n;

    sim_init(&s, 40.0);
    sim_run_ms(&s, 500);
    sim_power(&s, 3, 0);
    for (n = 0; n < 1000; n++) {
        sim_run_ms(&s, 1);
        if (s.node[1].state != NODE_RUN || s.node[2].state != NODE_RUN)
            others_ok = 0;
    }
    sim_power(&s, 3, 1);
    t_on = sim_now_ms(&s);
    back = wait_until(&s, node3_back, t_on, 3000);

    P("## E. Node 3 powered off for 1 s\n\n");
    P("- nodes 1 and 2 stayed in RUN the whole time: %s\n", others_ok ? "yes" : "NO");
    P("- node 3 power-on -> master sees it in RUN: **%d ms** (includes %d ms boot)\n\n", back, BOOT_MS);
}

/* ---------- F: E-STOP ---------- */

static int all_safe_off(sim_t *s, uint32_t since)
{
    int n;
    (void)since;
    for (n = 1; n <= NUM_NODES; n++)
        if (s->node[n].state != NODE_SAFE || s->port[n].output != 0)
            return 0;
    return 1;
}

static void scenario_estop(void)
{
    sim_t s;
    int stop_us, back, n;
    uint64_t b0;
    uint32_t t_res;

    sim_init(&s, 40.0);
    sim_run_ms(&s, 300);
    for (n = 1; n <= NUM_NODES; n++)
        master_command(&s.master, (uint8_t)n, CMD_SET_OUTPUT, 50);
    sim_run_ms(&s, 50);
    b0 = s.bit;
    master_estop(&s.master);
    while (!all_safe_off(&s, 0))
        sim_run_ms(&s, 1);
    stop_us = (int)((s.bit - b0) * BIT_US);
    for (n = 1; n <= NUM_NODES; n++)
        master_command(&s.master, (uint8_t)n, CMD_RESUME, 0);
    t_res = sim_now_ms(&s);
    back = wait_until(&s, all_run_seen, t_res, 3000);

    P("## F. E-STOP broadcast (outputs at 50 %%)\n\n");
    P("- E-STOP sent -> all outputs 0 and all nodes SAFE: within **%d ms** (checked at 1 ms steps)\n", stop_us / 1000);
    P("- CMD_RESUME to each node -> all RUN and reporting: **%d ms** (rejoins on the next SYNC from the master)\n\n", back);
}

int main(int argc, char *argv[])
{
    const char *path = argc > 1 ? argv[1] : "sim/RESULTS.md";
    out = fopen(path, "w");
    if (!out) {
        perror(path);
        return 1;
    }
    P("# Simulated fault tests\n\n");
    P("**Simulated, not measured.** Output of `make sim` (sim/can_sim): the real app/node.c, "
      "app/master.c and app/can_proto.c running on a bit-level model of a 500 kbps bus "
      "(sim/can_bus.c). Model assumptions: %d ms boot after reset, main loop every 100 us, "
      "bxCAN-style TEC/REC and ABOM. Bench results go in TESTS.md.\n\n", BOOT_MS);
    scenario_normal();
    scenario_short();
    scenario_master_loss();
    scenario_hang();
    scenario_power_cycle();
    scenario_estop();
    fclose(out);
    return 0;
}
