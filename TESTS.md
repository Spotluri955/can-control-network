# Fault tests

- **Expected:** worked out from the datasheet and reference manual numbers in the README.
- **Simulated:** from `make sim` (sim/RESULTS.md): the real node/master code on the bit-level bus model.
- **Measured:** only what you see on the bench or a logic analyzer. Fill this in.

| test | how (bench) | expected | simulated | measured | notes |
|------|-------------|----------|-----------|----------|-------|
| bit rate | logic analyzer on CANH, measure 1 bit | 2.00 us | 2.00 us (model input) | | |
| sample point | | 88.9 % (BS1=15, BS2=2) | not modeled | | |
| one 8-byte frame on the wire | analyzer | 108 bits + stuffing (up to ~130) | 121 bits (incl. 13 stuff bits) | | |
| bus load, 1 SYNC + 3 telemetry / 10 ms + 1 HB / 100 ms | analyzer, busy time / total | ~10 % | 9.8 % | | |
| SYNC -> node N telemetry | analyzer, frame end to frame end | ~N ms (slot) | 1.0 / 2.0 / 3.0 ms, max +6 us | | |
| CANH-CANL short, release -> all nodes RUN and reporting | short with a wire for 0.1-2 s | < 1 s budget | 4-6 ms (fixed lengths), worst 14 ms over 50 random trials | | nodes go SAFE at ~292 ms into the short |
| bus-off auto recovery (ABOM) | | 128 x 11 bits = 2.8 ms | modeled exactly | | |
| master power loss -> nodes SAFE | unplug master | 300 ms timeout | 292 ms | | SYNC also counts as "heard master" |
| master back -> all RUN | replug | boot + next SYNC | 34 ms (30 ms boot assumed) | | |
| IWDG reset after hang | `CMD_HANG` from the PC | 400 ms nominal, 267-533 ms | 267 / 400 / 533 ms at 60 / 40 / 30 kHz LSI | | |
| hang -> node back and reporting | | timeout + boot + SYNC | 302-572 ms | | |
| node power cycle -> RUN | cut node power 1 s | boot + next SYNC | 34 ms, other nodes unaffected | | |
| E-STOP -> outputs 0 | `MSG_ESTOP` broadcast | < 1 frame + loop time | < 1 ms | | |
