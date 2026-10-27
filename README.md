# Fault-Tolerant Distributed Control Network

4 STM32 nodes on a 500 kbps CAN bus. One master sends commands and
collects telemetry, three nodes act on commands and report back. Every
node recovers on its own from bus faults (bus-off) and resets
(watchdog), and falls into a safe state when it stops hearing the master.

## Hardware (per node)
| Part | Notes |
|------|-------|
| STM32F103C8T6 "Blue Pill" | bxCAN peripheral, 72 MHz |
| SN65HVD230 CAN transceiver | 3.3 V part, so no level shifting needed |
| 120 ohm resistor | **only at the two physical ends of the bus** |
| ST-Link V2 | SWD flashing/debug |
| USB-UART (master only) | telemetry to PC |

### Wiring
| STM32 | SN65HVD230 |
|-------|------------|
| PA11 (CAN_RX) | CRX (R) |
| PA12 (CAN_TX) | CTX (D) |
| 3.3 V / GND | VCC / GND |
- Rs pin -> GND for high-speed mode.
- Bus: twisted pair CANH/CANL, shared ground, 120 ohm at each end.
  Check with a multimeter, power off: CANH-CANL should read ~60 ohm.
- **F103 gotcha:** CAN and USB share the same 512-byte SRAM, so you
  can't use both at once. Master telemetry goes out USART1 (PA9/PA10).
- Node ID: 2 jumper pins (PB12, PB13, pulled up) read at boot, so all
  4 boards run the same binary.

## Bit timing (RM0008, section 24.7.7)
APB1 = 36 MHz.  bit rate = APB1 / (BRP * (1 + BS1 + BS2))
| BRP | BS1 | BS2 | SJW | tq/bit | rate | sample point |
|-----|-----|-----|-----|--------|------|-------------|
| 4 | 15 | 2 | 1 | 18 | 500 kbps | 88.9 % |
| 4 | 13 | 4 | 1 | 18 | 500 kbps | 77.8 % |
Pick one, put it in every node, and be able to explain the sample-point choice.
HAL: `hcan.Init.Prescaler = 4; TimeSeg1 = CAN_BS1_15TQ; TimeSeg2 = CAN_BS2_2TQ;`

## Fault handling
| Fault | Mechanism | Notes |
|-------|-----------|-------|
| Bus errors | TEC/REC in CAN_ESR | error-active -> error-passive (>127) -> bus-off (TEC>255) |
| Bus-off | `ABOM = 1` (auto bus-off management) | HW rejoins after 128 x 11 recessive bits = ~2.8 ms at 500 kbps |
| Firmware hang | IWDG | LSI is 30-60 kHz on F1 (40 nominal), size the timeout for the worst case |
| Lost master | heartbeat timeout | node goes to SAFE (outputs off) until heartbeats resume |
| Power glitch | IWDG + brown-out reset | check `RCC_CSR` at boot to log the reset reason |

IWDG example: prescaler /32, reload 500 -> 400 ms nominal
(267 ms at 60 kHz LSI, 533 ms at 30 kHz). Must be < 1 s even at 30 kHz.

## Frame protocol (11-bit standard ID, 8-byte payload) -- proposal, it's your design
```
ID[10:8]  message type (lower = higher priority in arbitration)
            0 = EMERGENCY_STOP  1 = SYNC  2 = COMMAND
            3 = ACK             4 = TELEMETRY  5 = HEARTBEAT
ID[7:4]   source node
ID[3:0]   destination node (0xF = broadcast)

byte 0    command / telemetry code
byte 1    sequence number (dup / drop detection)
byte 2-5  data (little-endian)
byte 6    flags: [0] node in SAFE, [1] error-passive, [2] recovered from bus-off ...
byte 7    ???  -- CAN already has a 15-bit CRC; decide whether you need your own
```
Deterministic scheduling idea: master broadcasts SYNC every 10 ms, node N
transmits telemetry in slot N (N x 1 ms after SYNC). Write down the
worst-case bus load: one 8-byte standard frame is up to ~130 bits with
stuffing = ~0.26 ms at 500 kbps.

## Layout
```
app/          your code -- drop into a CubeIDE project's Core/ (see below)
  can_proto.h/.c   frame layout, pack/unpack
  can_drv.h/.c     bxCAN init, filters, tx/rx, error callbacks
  node.h/.c        node state machine (INIT / RUN / SAFE)
  master.c         master-only: SYNC, commands, UART telemetry
  watchdog.h/.c    IWDG setup + kick, reset reason
tools/can_monitor.py   reads master UART, prints table of nodes
tests/test_proto.c     host-side unit test of pack/unpack (gcc, no HW)
```

## CubeMX setup
1. New project, STM32F103C8Tx. RCC: HSE crystal. Clock: 72 MHz SYSCLK, APB1 36 MHz.
2. CAN: activated, timing above, enable `CAN1 RX0` + `CAN1 SCE` interrupts.
3. IWDG: activated (configure in code so you can explain the numbers).
4. USART1 async 115200 (master telemetry).
5. PB12/PB13 GPIO input pull-up (node ID).
6. Generate, add `app/` to include path + sources, call `app_main()` from `main()`.

## Tests to run (for the resume numbers)
- Short CANH-CANL for 1 s, release: time until every node is back in RUN.
- Pull power on one node: others go/stay correct, node rejoins on power-up.
- `while(1);` injected via a debug command: watchdog reset time.
Log results in TESTS.md.
