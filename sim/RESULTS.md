# Simulated fault tests

**Simulated, not measured.** Output of `make sim` (sim/can_sim): the real app/node.c, app/master.c and app/can_proto.c running on a bit-level model of a 500 kbps bus (sim/can_bus.c). Model assumptions: 30 ms boot after reset, main loop every 100 us, bxCAN-style TEC/REC and ABOM. Bench results go in TESTS.md.

## A. Normal traffic (2 s, after 200 ms warm-up)

- one 8-byte frame on the wire: 121 bits (SYNC example) / 121 bits (telemetry example), incl. stuffing, + 3 bit IFS
- bus load: **9.8 %**
- error frames: 0

| node | telemetry received (expect 200) | seq gaps | SYNC -> telemetry latency avg / max (us) |
|---|---|---|---|
| 1 | 200 | 0 | 1001 / 1006 |
| 2 | 200 | 0 | 1999 / 2004 |
| 3 | 200 | 0 | 2999 / 3006 |

## B. CANH-CANL short, then released

Recovery = from release until every node is in RUN **and** the master has received RUN telemetry from it.

| short length (ms) | node 1/2/3 entered SAFE after (ms) | bus-off events (all ctrls) | recovery after release (ms) |
|---|---|---|---|
| 100 | -1 / -1 / -1 | 25 | 5 |
| 500 | 292 / 292 / 292 | 125 | 4 |
| 1000 | 292 / 292 / 292 | 251 | 6 |
| 2000 | 292 / 292 / 292 | 501 | 5 |

50 more trials, random short length 50-2000 ms and random phase: recovery mean **6.9 ms**, worst **14 ms**, 0 failed to recover within 3 s.

## C. Master power loss for 1 s

- nodes 1/2/3 entered SAFE after 292 / 292 / 292 ms (timeout is 300 ms)
- master power-on -> all nodes RUN and reporting: **34 ms** (includes 30 ms boot)

## D. Node 2 firmware hang (CMD_HANG) -> watchdog reset

| LSI | IWDG timeout (calc) | hang -> reset (ms) | hang -> master sees node 2 RUN again (ms) |
|---|---|---|---|
| 30 kHz | 533 ms | 533 | 572 |
| 40 kHz | 400 ms | 400 | 442 |
| 60 kHz | 267 ms | 267 | 302 |

## E. Node 3 powered off for 1 s

- nodes 1 and 2 stayed in RUN the whole time: yes
- node 3 power-on -> master sees it in RUN: **34 ms** (includes 30 ms boot)

## F. E-STOP broadcast (outputs at 50 %)

- E-STOP sent -> all outputs 0 and all nodes SAFE: within **1 ms** (checked at 1 ms steps)
- CMD_RESUME to each node -> all RUN and reporting: **13 ms** (rejoins on the next SYNC from the master)

