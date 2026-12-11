# led_matrix_driver firmware (the plain test pattern is in test_pattern/)
#   make          build build/ledmatrix.elf and .bin
#   make flash    program the board through an ST-LINK (the Nucleo) with st-flash
#   make flash-openocd   the same with OpenOCD, if st-flash gives trouble
#   make dfu      program over the board's own USB port (hold BOOT, tap RESET, release BOOT first)
#   make update   the same, without touching the buttons, once this firmware is on the board
#   make probe    show whether the ST-LINK and the MCU are seen
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
CFLAGS  = -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -O2 -g -std=gnu11 -ffreestanding -fno-builtin \
          -Wall -Wextra -Werror -ffunction-sections -fdata-sections
LDFLAGS = -nostdlib -nostartfiles -T stm32f411ce.ld -Wl,--gc-sections -Wl,-Map=build/ledmatrix.map
SRC     = startup.c main.c display.c flash.c usb.c effects.c effects_xmas.c
HDR     = hw.h display.h flash.h usb.h gamma_table.h effects.h
OUT     = build/ledmatrix

all: $(OUT).bin
# The 3D animations are the heavy arithmetic, so those files alone are built for speed above all
HEAVY   = build/effects_carol.o build/effects_train.o build/effects_winter.o build/effects_ski.o build/effects_antics.o build/effects_scenes.o
# ... except the figure scenes, which have time to spare and are a third of the size when built small
SPEED   = -O3
build/effects_antics.o build/effects_scenes.o: SPEED = -Os
build/effects_ski.o: SPEED = -O2
build/effects_%.o: effects_%.c effects.h effects_draw.h effects_figures.h effects_fur.h Makefile
	@mkdir -p build
	$(CC) $(CFLAGS) $(SPEED) -ffast-math -c $< -o $@
$(OUT).elf: $(SRC) $(HDR) $(HEAVY) stm32f411ce.ld Makefile
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRC) $(HEAVY) $(LDFLAGS) -lgcc -o $@
	$(SIZE) $@
$(OUT).bin: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
flash: $(OUT).bin
	st-flash --reset write $(OUT).bin 0x08000000
flash-openocd: $(OUT).elf
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program $(OUT).elf verify reset exit"
dfu: $(OUT).bin
	dfu-util -a 0 -s 0x08000000:leave -D $(OUT).bin
update: $(OUT).bin
	../tools/.venv/bin/python ../tools/ledmatrix.py dfu
	sleep 3
	dfu-util -a 0 -s 0x08000000:leave -D $(OUT).bin
probe:
	st-info --probe
clean:
	rm -rf build
.PHONY: all dfu update flash flash-openocd probe clean
