# Fault tests

"Expected" is worked out from the datasheet/reference manual numbers in
the README. "Measured" is only what you see on the bench / logic analyzer.

| test | how | expected | measured | notes |
|------|-----|----------|----------|-------|
| bit rate | logic analyzer on CANH, measure 1 bit | 2.00 us | | |
| sample point | | 88.9 % (BS1=15, BS2=2) | | |
| one 8-byte frame on the wire | analyzer | 111 bits min, ~130 with stuffing -> 0.22-0.26 ms | | |
| bus load @ 1 SYNC + 3 telemetry per 10 ms + 1 HB/100 ms | calc + analyzer | ~4 frames x 0.26 ms / 10 ms ~ 10-11 % | | |
| bus-off auto recovery (ABOM) | short CANH-CANL 1 s, release | rejoin ~2.8 ms after bus is clean (128 x 11 bits) | | |
| heartbeat loss -> SAFE | unplug master | 300 ms (HEARTBEAT_TIMEOUT_MS) | | |
| SAFE -> RUN | replug master | <= 100 ms (next heartbeat) | | |
| IWDG reset | inject `while(1);` | 400 ms nominal, 267-533 ms (LSI 60-30 kHz) | | |
| all nodes back after power glitch | cut node power 1 s | boot + first heartbeat < 1 s | | |
