# G413 Carbon USB DFU bootloader. Flash once over SWD with "make flash-swd".
TOP     = ../../../..
CMSIS   = $(TOP)/lib/chibios/os/common/ext
CC      = arm-none-eabi-gcc
CFLAGS  = -mcpu=cortex-m3 -mthumb -Os -g -std=gnu11 -Wall -Wextra -Werror \
          -ffunction-sections -fdata-sections -ffreestanding -fno-tree-loop-distribute-patterns \
          -DSTM32L100xBA -isystem $(CMSIS)/ST/STM32L1xx -isystem $(CMSIS)/ARM/CMSIS/Core/Include
LDFLAGS = -nostartfiles -Wl,--gc-sections -T g413_carbon-bootloader.ld --specs=nano.specs
OUT     = $(TOP)/.build/g413_carbon-bootloader

all: $(OUT).bin

$(OUT).elf: main.c g413_carbon-bootloader.ld Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(LDFLAGS) main.c -o $@
	arm-none-eabi-size $@

$(OUT).bin: $(OUT).elf
	arm-none-eabi-objcopy -O binary $< $@

flash-swd: $(OUT).bin
	openocd -f interface/stlink.cfg -f target/stm32l1.cfg -c "program $(OUT).bin 0x08000000 verify reset exit"

.PHONY: all flash-swd
