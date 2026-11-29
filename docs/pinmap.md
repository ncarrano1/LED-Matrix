# led_matrix_driver: MCU pin map

MCU: STM32F411CEU6, UFQFPN-48, LCSC C60420.

How this was checked: every row was compared with ST datasheet DS10314
Rev 8. Pin numbers and I/O structures are from Table 8 (pin definitions,
UFQFPN48 column) and alternate-function numbers are from Table 9. KiCad's
`MCU_ST_STM32F4:STM32F411CEUx` symbol agrees with both. No disagreements
were found. Points from the datasheet that affect the design:

- All used pins are FT (5 V tolerant) except PA0 and PB5, which are TC
  (3.6 V). Both only ever see 3.3 V logic here.
- FT and TC pins are rated to VDD + 4.0 V (Table 11), so no pin may see 5 V
  while VDD is at 0 V. This is why the OE pull-up goes to 3.3 V and VBUS is
  divided down.
- PC13 to PC15 can only sink 3 mA and must not source an LED (Table 8,
  note 2). They are left unused.
- VCAP_1 needs 4.7 uF with ESR below 1 ohm (Table 16).
- HSE range is 4 to 26 MHz (Table 37); 8 MHz is used.
- When the OTG VBUS sensing block is enabled, PA9 draws about 200 uA
  (section 6.3.20 note). That would upset a resistor divider, so firmware
  must leave the sensing block disabled and read PA9 as a plain GPIO input.

## 1. Full pin assignment

| Pin | Name | Net | Function | Notes |
|---|---|---|---|---|
| 1 | VBAT | +3V3 | supply | No backup battery |
| 2 | PC13 | NC | unused | |
| 3 | PC14 | NC | unused | No 32 kHz crystal |
| 4 | PC15 | NC | unused | |
| 5 | PH0 | HSE_IN | RCC_OSC_IN | 8 MHz crystal |
| 6 | PH1 | HSE_OUT | RCC_OSC_OUT | 8 MHz crystal |
| 7 | NRST | NRST | reset | Button, 100 nF, SWD pin 1 |
| 8 | VSSA | GND | supply | |
| 9 | VDDA | +3V3A | supply | Filtered from +3V3 |
| 10 | PA0 | HUB_R1 | GPIO out, port A bit 0 | DMA data bus |
| 11 | PA1 | HUB_G1 | GPIO out, bit 1 | DMA data bus |
| 12 | PA2 | HUB_B1 | GPIO out, bit 2 | DMA data bus |
| 13 | PA3 | HUB_R2 | GPIO out, bit 3 | DMA data bus |
| 14 | PA4 | HUB_G2 | GPIO out, bit 4 | DMA data bus |
| 15 | PA5 | HUB_B2 | GPIO out, bit 5 | DMA data bus |
| 16 | PA6 | HUB_LAT | GPIO out, bit 6 (or TIM3_CH1, AF2) | Can be driven from the same DMA stream |
| 17 | PA7 | NC | unused, bit 7 | Left free so 8-bit writes to port A are harmless |
| 18 | PB0 | HUB_OE | TIM3_CH3 (AF2) or TIM1_CH2N (AF1) | 10 k pull-up to +3V3: display off in reset |
| 19 | PB1 | NC | spare (TIM3_CH4) | |
| 20 | PB2 | BOOT1 | strap | 10 k to GND |
| 21 | PB10 | USER_BTN | GPIO in | Button to GND, internal pull-up |
| 22 | VCAP1 | VCAP | regulator cap | 4.7 uF ceramic to GND |
| 23 | VSS | GND | supply | |
| 24 | VDD | +3V3 | supply | |
| 25 | PB12 | FLASH_CS | GPIO out (SPI2_NSS available) | 10 k pull-up |
| 26 | PB13 | FLASH_SCK | SPI2_SCK (AF5) | |
| 27 | PB14 | FLASH_MISO | SPI2_MISO (AF5) | |
| 28 | PB15 | FLASH_MOSI | SPI2_MOSI (AF5) | |
| 29 | PA8 | HUB_CLK | TIM1_CH1 (AF1) | Pixel clock |
| 30 | PA9 | VBUS_SENSE | GPIO in (not OTG_FS_VBUS) | VBUS through a 10 k / 15 k divider, about 3.0 V. OTG VBUS sensing block stays disabled |
| 31 | PA10 | NC | spare (USB_OTG_FS_ID, TIM1_CH3) | |
| 32 | PA11 | USB_DM | USB_OTG_FS_DM (AF10) | |
| 33 | PA12 | USB_DP | USB_OTG_FS_DP (AF10) | |
| 34 | PA13 | SWDIO | SYS_JTMS-SWDIO (AF0) | P1 pin 4 |
| 35 | VSS | GND | supply | |
| 36 | VDD | +3V3 | supply | |
| 37 | PA14 | SWCLK | SYS_JTCK-SWCLK (AF0) | P1 pin 2 |
| 38 | PA15 | NC | spare (USART1_TX, AF7) | |
| 39 | PB3 | NC | spare (SWO, or USART1_RX, AF7) | |
| 40 | PB4 | HUB_A | GPIO out | Row address bit 0 |
| 41 | PB5 | HUB_B | GPIO out | Row address bit 1 |
| 42 | PB6 | HUB_C | GPIO out | Row address bit 2 |
| 43 | PB7 | HUB_D | GPIO out | Row address bit 3 |
| 44 | BOOT0 | BOOT0 | strap | 10 k to GND, button to +3V3 |
| 45 | PB8 | HUB_E | GPIO out | Row address bit 4 |
| 46 | PB9 | STATUS_LED | GPIO out or TIM4_CH4 (AF2) | LED to GND through a resistor, active high |
| 47 | VSS | GND | supply | |
| 48 | VDD | +3V3 | supply | |
| 49 | EP | GND | exposed pad | |

## 2. How the pin map supports the display firmware

- **RGB data: PA0 to PA5**, six consecutive bits of GPIOA in HUB75 order
  (R1 G1 B1 R2 G2 B2). One byte per pixel column.
- **Pixel clock: PA8 = TIM1_CH1** in PWM mode. TIM1's update (or CH1
  compare) DMA request copies the next byte from a frame buffer to GPIOA
  on each clock period, so data changes on the falling edge and the panel
  samples on the rising edge. TIM1 requests are on DMA2.
- **Port A side effects.** An 8-bit DMA write to GPIOA->ODR also writes
  bits 6 and 7. Bit 6 is LAT, which can therefore be pulsed from the same
  buffer at the end of a row. Bit 7 (PA7) is left unconnected. Bits 8 to 15
  are not touched by a byte write, so CLK, USB and SWD are safe. A 32-bit
  write to BSRR is the alternative and has no side effects at all.
- **OE: PB0 = TIM3_CH3**, so a timer in one-pulse mode can set the on-time
  for each bit plane (binary-coded modulation). PB0 is also TIM1_CH2N if
  OE needs to be tied to the pixel-clock timer instead.
- **Row address: PB4 to PB8** = A to E on five consecutive bits of GPIOB,
  written once per row with a single masked write.
- **Buffer allocation.** U_A: R1 G1 B1 R2 G2 B2 CLK LAT. U_B: A B C D E OE,
  two channels spare with inputs tied to GND. This keeps the eight fast
  signals in one package next to port A.

## 3. Reserved pins, kept clear of HUB75

| Function | Pins |
|---|---|
| USB FS | PA11, PA12 (PA9 for VBUS sense) |
| SWD | PA13, PA14, NRST |
| SPI flash | PB12 to PB15 (SPI2) |
| Crystal | PH0, PH1 |
| Boot straps | BOOT0, PB2 |

## 4. Spare pins

PA7, PA10, PA15, PB1, PB3, PC13, PC14, PC15. PA15 and PB3 form USART1
TX/RX and could go to test pads for a debug console if wanted. Not in the
spec, so not included unless asked.
