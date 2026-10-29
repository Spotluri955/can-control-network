# Bill of materials (4 nodes)

Approximate US prices from memory. Check before ordering.

| part | qty | why | approx $ |
|------|-----|-----|----------|
| STM32F103C8T6 "Blue Pill" | 4 (+1 spare) | bxCAN, cheap. Some clones carry CKS32/CH32 chips; buy from a seller who states a genuine ST part | 4-5 each |
| SN65HVD230 CAN transceiver module | 4 | 3.3 V transceiver, no level shifting | 2-3 each |
| ST-Link V2 clone | 1 | SWD flash/debug | 5 |
| USB-UART (CP2102/CH340) | 1 | master telemetry to the PC | 3 |
| 120 ohm resistors | 2 | termination at the two bus ends (many modules have one on board: remove the extras) | <1 |
| twisted pair (old Ethernet cable works) | ~1 m | CANH/CANL | 0 |
| 10k pots, LEDs, resistors | 3 | sensor/output per node | 2 |
| breadboards + jumpers | | | 8 |
| **total** | | | **~45-50** |

Optional: a USB logic analyzer clone (~$10, 24 MHz, sigrok/PulseView has a CAN
decoder). Worth it for checking bit timing, frame lengths and bus load.
