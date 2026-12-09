# Firmware

Bare-metal firmware for the led_matrix_driver board: no vendor libraries,
built with a plain Makefile.

It shows photos stored in the board's flash chip on the 64x64 panel, as a
slideshow with a short fade between photos. Photos are uploaded over USB
with `tools/ledmatrix.py`.

| File | What it does |
|---|---|
| `main.c` | Clock set-up, photo store, slideshow, commands from the computer |
| `display.c` | HUB75 scan, 8 bits per colour, gamma correction |
| `usb.c` | USB serial port (CDC-ACM) on the STM32's own USB core |
| `flash.c` | W25Q128 SPI flash driver |
| `hw.h`, `startup.c`, `stm32f411ce.ld` | Register addresses, reset code, memory map |
| `test_pattern/` | The first, stand-alone test pattern firmware |

## Tools

Installed with Homebrew: `arm-none-eabi-gcc`, `arm-none-eabi-binutils`,
`stlink`, `open-ocd`, `dfu-util`. The upload tool needs `pyserial` and
`Pillow`, which are installed in `tools/.venv`.

## Build and flash

    make            # builds build/ledmatrix.bin
    make update     # over the board's own USB port; no buttons, no Nucleo
    make dfu        # the same, after putting the board in loader mode by hand
    make flash      # through the Nucleo's ST-LINK on P1

`make update` asks the running firmware to restart into the STM32's
built-in USB loader, then programs it with dfu-util. Photos and settings
are kept. If the firmware is not running, put the board in loader mode by
hand (hold BOOT, press RESET once, release BOOT) and use `make dfu`.

For `make flash`, quit STM32CubeProgrammer first: it holds the ST-LINK.
The cable from the Nucleo goes to P1 by pin number, not by the labels on
the Adafruit breakout: SWCLK to pin 2, SWDIO to pin 4, NRST to pin 1,
ground to pin 5, 3.3 V to pin 8. Do not leave the Nucleo connected to P1
while its USB is unplugged: it holds the MCU in reset.

## Using it

The board shows up on the Mac as a serial port once the 5 V supply is on
and the USB-C cable is plugged in. USB does not power the board. A
USB-A to USB-C cable works; a USB-C to USB-C cable did not get 5 V from
the Mac when tried (cause not yet found).

    tools/.venv/bin/python tools/ledmatrix.py upload photo1.jpg photo2.png
    tools/.venv/bin/python tools/ledmatrix.py info
    tools/.venv/bin/python tools/ledmatrix.py interval 30
    tools/.venv/bin/python tools/ledmatrix.py brightness 40
    tools/.venv/bin/python tools/ledmatrix.py flip none|x|y|xy

Or use the drag-and-drop app: run `tools/make_app.sh` once to build
`LED Matrix.app` in the project folder, then drop photos or a folder onto
its icon. Double-clicking it offers the other actions (brightness, time
per photo, removing photos). The app is a thin wrapper round
`ledmatrix.py`; rebuild it if the project folder moves.

HEIC photos from an iPhone are converted with macOS's `sips`. Files that
are not pictures are skipped and named at the end.

Run the tool with no arguments for the full list. Photos are cropped to a
centred square and shrunk to 64x64 on the Mac.

- **USER button:** next photo.
- **STAT LED:** slow blink while running, fast blink while talking to the Mac.
- With no photos stored it shows a test pattern: colour bars, a grey ramp,
  red, green and blue ramps, and a red block in the top-left corner.

## How the display is driven

Each photo is split into 8 bit planes. For every row pair and plane the
firmware clocks 64 pixels into the panel, latches them, and lights the row
for a time that doubles with each plane. TIM2 starts each slot; TIM3
makes the OE pulse on PB1, so the short pulses are exact. The lowest
plane is lit for 0.5 us at full brightness. One full refresh takes about
6.4 ms (about 155 per second). Brightness scales the OE pulses.

## Storage

W25Q128, 16 MB. Sector 0 holds the settings. Each photo has a 16 KiB slot
starting at 0x4000: a 4-byte marker, then 12,288 bytes of RGB from offset
0x100. Room for 250 photos. The marker is written last, so a photo cut
off by a power loss is never shown.

## USB protocol

Request: `L M cmd arg(2) len(2) sum(2) payload`. Reply: `l m status len(2)
payload`. Numbers are little-endian; `sum` is the 16-bit sum of the
payload bytes. Commands are listed at the top of `main.c`.

The USB id is 1209:0001, the pid.codes id reserved for private testing.
