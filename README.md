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
| 10k potentiometer (per node) | the "sensor" on PA0 |
| LED + resistor or small motor driver (per node) | the PWM output on PA8 |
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

## Frame protocol -- `app/can_proto.h`
```
ID[10:8]  message type (lower = higher priority in arbitration)
            0 = EMERGENCY_STOP  1 = SYNC  2 = COMMAND
            3 = ACK             4 = TELEMETRY  5 = HEARTBEAT
ID[7:4]   source node (0 = master, 1-3)
ID[3:0]   destination node (0xF = broadcast)

byte 0    code (command / telemetry / ack code)
byte 1    sequence number (master counts gaps = dropped frames)
byte 2-5  data, little-endian
byte 6    flags: SAFE, ERR_PASSIVE, BUSOFF_SEEN, WDG_RESET, ESTOP
byte 7    sender state (INIT / RUN / SAFE)
```
There's no extra checksum byte. CAN already puts a CRC-15 on every frame and
the controller drops frames that fail it, so byte 7 carries state instead.

**Deterministic schedule:** the master sends SYNC every 10 ms. Node N sends its
telemetry N ms after SYNC, so there's no contention in normal operation and
every node reports at a fixed rate. Heartbeat every 100 ms. Bus load is about 10%.

## Node behavior -- `app/node.c`
```
INIT -> RUN   first SYNC or heartbeat from the master
RUN  -> SAFE  nothing from the master for 300 ms, bus-off, or E-STOP
SAFE -> RUN   master heard again and the cause is gone (E-STOP needs CMD_RESUME)
```
In SAFE the output is forced to 0 and commands get ACK_REJECTED, but telemetry
keeps going so the master can see the node. When the master comes back from
bus-off, it sends a heartbeat right away instead of waiting up to 100 ms.

## Layout
```
app/                 firmware sources (drop into a CubeIDE project, see below)
  can_proto.[ch]     frame layout, pack/unpack, acceptance rule -- pure C
  can_if.h           CAN + board interface the logic is written against
  node.[ch]          node state machine -- pure C, no HAL
  master.[ch]        master logic -- pure C, no HAL
  can_drv.[ch]       bxCAN implementation of can_if (filters, RX ring, ESR)
  watchdog.[ch]      IWDG setup/kick, reset reason from RCC_CSR
  app_main.c         board glue: node ID jumpers, LED, PWM output, ADC sensor, UART
board/               clock + peripheral init, MSP, IRQ handlers, syscalls, linker script
sim/                 PC simulation running the same node.c / master.c
  can_bus.[ch]       bit-level 500 kbps bus: arbitration, CRC-15 + stuffing,
                     TEC/REC, bus-off + ABOM, shorts, power, IWDG
  sim_main.c         fault scenarios -> sim/RESULTS.md
tests/test_proto.c   frame layout + filter unit test
tools/can_monitor.py live node table from the master's UART
TESTS.md             expected vs simulated vs measured
```

```
make test   # protocol unit tests
make sim    # fault scenarios on the simulated bus -> sim/RESULTS.md
```

## Simulated results (`sim/RESULTS.md`)
| scenario | simulated |
|---|---|
| bus load | 9.8 % |
| CANH-CANL short 0.1-2 s, then release -> all nodes RUN + reporting | worst 14 ms over 54 trials |
| master unplugged -> nodes SAFE | 292 ms |
| firmware hang -> watchdog reset -> reporting again | 302-572 ms (LSI 60-30 kHz) |
| node power cycle -> reporting | 34 ms (30 ms boot assumed) |
| E-STOP -> all outputs off | < 1 ms |

These come from a model. Confirm them on the bench (TESTS.md).

## Building the firmware
No CubeMX project needed. `board/` has the clock/peripheral init, MSP, interrupt
handlers, syscall stubs and linker script, written in the same shape CubeMX generates.
```
scripts/fetch_hal.sh     # clones ST's HAL + CMSIS at pinned commits into third_party/
make firmware            # -> build/can_node.elf / .bin, one image for all 4 boards
```
Current size: about 13.6 KB flash (of 64 KB) and 2.7 KB RAM (of 20 KB). The build checks
that the CAN RX0 / SCE / SysTick vector entries point at our handlers.

Flash with an ST-Link: `st-flash write build/can_node.bin 0x08000000`
(or STM32CubeProgrammer). Set the PB12/PB13 jumpers for the node ID before power-up.

Settings in `board/main.c`:
- **Clock:** 72 MHz SYSCLK (8 MHz HSE x 9), APB1 36 MHz.
- **CAN:** prescaler 4, BS1 15 tq, BS2 2 tq, SJW 1 tq (500 kbps, 88.9 %), **ABOM on**, auto-retransmit on.
- **TIM1 CH1 (PA8):** PWM, PSC 71 / ARR 999 = 1 kHz. MOE is set via the break/dead-time config,
  which TIM1 needs as an advanced timer.
- **ADC1 IN0 (PA0):** 12 MHz ADC clock, 55.5-cycle sampling, calibrated at boot.
- **USART1:** 115200 on PA9/PA10. GPIO: PC13 LED, PB12/PB13 inputs with pull-up.
- **IWDG:** configured in `app/watchdog.c`, so the timeout math is in the code.

Two fixes to ST's template linker script (`board/STM32F103C8_FLASH.ld`):
- **Stack alignment:** `_estack` was 0x20004FFF, which left the stack only 4-byte aligned
  (AAPCS wants 8). It's now the end of RAM.
- **Flash size:** 128K changed to 64K, which is what an F103C8 guarantees.

Not done yet: flashing it onto real boards.

## Bench tests
See TESTS.md. Fill in the measured column as you go.

## Sources checked
- **ST STM32CubeF1 HAL + CMSIS device headers** ([stm32f1xx_hal_driver](https://github.com/STMicroelectronics/stm32f1xx_hal_driver),
  [cmsis_device_f1](https://github.com/STMicroelectronics/cmsis_device_f1)):
  CAN_ESR TEC at bit 16, REC at bit 24, BOFF at bit 2. The standard ID sits at bit 21 of the
  filter/mailbox register (hence `id << 5` in the high half). IDE is bit 2 and RTR is bit 1
  (hence mask-low `0x0006`). RCC_CSR reset flags. `app/` compiles cleanly against these headers.
- **CRC-15/CAN:** `tests/test_crc.c` checks the simulator's CRC against the catalogue
  check value (`"123456789"` -> `0x059E`, poly 0x4599, init 0), and checks that frame lengths stay
  inside the 108-132 bit bound for an 8-byte standard frame.
- **STM32F103x8/xB datasheet, LSI table:** 30 / 40 / 60 kHz min/typ/max ("based on
  characterization, not tested in production"), which gives the 267-533 ms IWDG window.
