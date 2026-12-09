# Test pattern firmware

Bare-metal firmware for the led_matrix_driver board. It drives the 64x64
HUB75 panel with fixed test patterns by plain GPIO writes. It uses the
MCU's internal 16 MHz oscillator and no vendor libraries.

## Tools

Installed with Homebrew: `arm-none-eabi-gcc`, `arm-none-eabi-binutils`,
`stlink` (for `st-flash`) and `open-ocd`.

## Build and flash

Quit STM32CubeProgrammer first: it holds the ST-LINK and nothing else can
use it while it is open.

    make            # builds build/test_pattern.bin
    make probe      # should list one ST-LINK and an STM32F411 chip
    make flash      # programs the board and resets it

`make flash-openocd` does the same with OpenOCD if `st-flash` fails.

## What it does

The STAT LED blinks about once a second. The USER button steps through:

| # | Pattern | What it checks |
|---|---|---|
| 0 | Eight vertical bars: white, yellow, cyan, green, magenta, red, blue, black | All six colour lines and the clock |
| 1 to 4 | Solid red, green, blue, white | Dead pixels; each colour on both halves |
| 5 | 8-pixel checkerboard | Row addressing |
| 6 | White border, red block top-left, green top-right, blue bottom-left | Orientation and mirroring |
| 7 | Two yellow diagonals | Every row address and column used once |

Brightness is set by `ON_TIME` in `main.c`. It is deliberately low.

At start-up the firmware sends the register set-up that FM6126A-type
panel driver chips need. Panels with ordinary shift-register drivers
ignore it.
