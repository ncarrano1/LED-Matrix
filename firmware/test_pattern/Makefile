# led_matrix_driver test pattern firmware
#   make          build build/test_pattern.elf and .bin
#   make flash    program the board through an ST-LINK (the Nucleo) with st-flash
#   make flash-openocd   the same with OpenOCD, if st-flash gives trouble
#   make probe    show whether the ST-LINK and the MCU are seen
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
CFLAGS  = -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -O2 -g -std=gnu11 -ffreestanding -fno-builtin \
          -Wall -Wextra -Werror -ffunction-sections -fdata-sections
LDFLAGS = -nostdlib -nostartfiles -T stm32f411ce.ld -Wl,--gc-sections -Wl,-Map=build/test_pattern.map
SRC     = startup.c main.c
OUT     = build/test_pattern

all: $(OUT).bin
$(OUT).elf: $(SRC) stm32f411ce.ld Makefile
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRC) $(LDFLAGS) -lgcc -o $@
	$(SIZE) $@
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
flash: $(OUT).bin
	st-flash --reset write $(OUT).bin 0x08000000
flash-openocd: $(OUT).elf
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program $(OUT).elf verify reset exit"
probe:
	st-info --probe
clean:
	rm -rf build
.PHONY: all flash flash-openocd probe clean
