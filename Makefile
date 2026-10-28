# Host targets: `make test`, `make sim`.
# Firmware:     `scripts/fetch_hal.sh` once, then `make firmware` -> build/can_node.elf/.bin
# (one binary for every node -- the PB12/PB13 jumpers pick the node ID at boot)

HAL   = third_party/stm32f1xx_hal_driver
CMSIS = third_party/cmsis_device_f1
CORE  = third_party/cmsis_core/CMSIS/Core/Include

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

MCU     = -mcpu=cortex-m3 -mthumb
DEFS    = -DSTM32F103xB -DUSE_HAL_DRIVER
INCS    = -Iboard -Iapp -I$(HAL)/Inc -I$(CMSIS)/Include -I$(CORE)
FWFLAGS = $(MCU) $(DEFS) $(INCS) -std=c99 -Os -g -Wall -Wextra -ffunction-sections -fdata-sections
LDFLAGS = $(MCU) -Tboard/STM32F103C8_FLASH.ld \
          -Wl,--gc-sections -Wl,-Map=build/can_node.map --specs=nano.specs -Wl,--no-warn-rwx-segments

APP_SRC   = app/app_main.c app/can_drv.c app/can_proto.c app/master.c app/node.c app/watchdog.c
BOARD_SRC = board/main.c board/stm32f1xx_hal_msp.c board/stm32f1xx_it.c board/syscalls.c \
            $(CMSIS)/Source/Templates/system_stm32f1xx.c
HAL_SRC   = $(addprefix $(HAL)/Src/stm32f1xx_hal, .c _cortex.c _rcc.c _rcc_ex.c _gpio.c _gpio_ex.c \
            _can.c _tim.c _tim_ex.c _adc.c _adc_ex.c _uart.c _dma.c _flash.c _flash_ex.c _pwr.c)
STARTUP   = $(CMSIS)/Source/Templates/gcc/startup_stm32f103xb.s

APP_OBJ = $(patsubst %.c,build/%.o,$(APP_SRC) $(BOARD_SRC))
HAL_OBJ = $(patsubst %.c,build/%.o,$(HAL_SRC))

test:
	$(MAKE) -C tests clean all

sim:
	$(MAKE) -C sim
	./sim/can_sim sim/RESULTS.md

firmware: build/can_node.bin
	$(SIZE) build/can_node.elf

build/can_node.elf: $(APP_OBJ) $(HAL_OBJ) $(STARTUP)
	$(CC) $(LDFLAGS) -o $@ $^

build/can_node.bin: build/can_node.elf
	$(OBJCOPY) -O binary $< $@

# ST's HAL gets -w: its warnings aren't ours to fix
build/$(HAL)/%.o: $(HAL)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(FWFLAGS) -w -c $< -o $@

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(FWFLAGS) -c $< -o $@

clean:
	$(MAKE) -C tests clean
	$(MAKE) -C sim clean
	rm -rf build

.PHONY: test sim firmware clean
