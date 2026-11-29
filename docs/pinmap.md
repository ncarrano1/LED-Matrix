# led_matrix_driver: MCU pin map

MCU: STM32F411CEU6, UFQFPN-48, LCSC C60420.

Revision 3 (CP3). The HUB75 pins were re-ordered after CP0; section 5 says
what changed and why.

How this was checked: every row was compared with ST datasheet DS10314
Rev 8. Pin numbers and I/O structures are from Table 8 (pin definitions,
UFQFPN48 column) and alternate-function numbers are from Table 9. KiCad's
`MCU_ST_STM32F4:STM32F411CEUx` symbol agrees with both. Points from the
datasheet that affect the design:

- All used pins are FT (5 V tolerant) except PA0 and PB5, which are TC
  (3.6 V). Both only ever see 3.3 V logic here.
- FT and TC pins are rated to VDD + 4.0 V (Table 11), so no pin may see 5 V
  while VDD is at 0 V. This is why the OE pull-up goes to 3.3 V and VBUS is
  divided down.
- PC13 to PC15 can only sink 3 mA and must not source an LED (Table 8,
  note 2). They are left unused.
- VCAP_1 needs 4.7 uF with ESR below 1 ohm (Table 16).
- HSE range is 4 to 26 MHz and the crystal's critical gm must be below
  1 mA/V (Table 37). The chosen 8 MHz, 20 pF, 80 ohm crystal works out to
  about 0.5 to 0.6 mA/V.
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
| 9 | VDDA | VDDA | supply | +3V3 through a ferrite bead |
| 10 | PA0 | HUB_B2 | GPIO out, port A bit 0 | DMA data bus |
| 11 | PA1 | HUB_G2 | GPIO out, bit 1 | DMA data bus |
| 12 | PA2 | HUB_R2 | GPIO out, bit 2 | DMA data bus |
| 13 | PA3 | HUB_B1 | GPIO out, bit 3 | DMA data bus |
| 14 | PA4 | HUB_G1 | GPIO out, bit 4 | DMA data bus |
| 15 | PA5 | HUB_R1 | GPIO out, bit 5 | DMA data bus |
| 16 | PA6 | NC | spare (TIM3_CH1, AF2) | Bit 6 of the DMA byte, unused |
| 17 | PA7 | HUB_CLK | TIM1_CH1N (AF1) | Pixel clock. In AF mode, so DMA writes to bit 7 are ignored |
| 18 | PB0 | HUB_LAT | GPIO out, or TIM3_CH3 (AF2) | |
| 19 | PB1 | HUB_OE | TIM3_CH4 (AF2) | 10 k pull-up to +3V3: display off in reset |
| 20 | PB2 | BOOT1 | strap | 10 k to GND |
| 21 | PB10 | NC | spare (TIM2_CH3, SPI2_SCK) | |
| 22 | VCAP1 | VCAP | regulator cap | 4.7 uF ceramic to GND |
| 23 | VSS | GND | supply | |
| 24 | VDD | +3V3 | supply | |
| 25 | PB12 | FLASH_CS | GPIO out (SPI2_NSS available) | 10 k pull-up |
| 26 | PB13 | FLASH_SCK | SPI2_SCK (AF5) | |
| 27 | PB14 | FLASH_MISO | SPI2_MISO (AF5) | |
| 28 | PB15 | FLASH_MOSI | SPI2_MOSI (AF5) | |
| 29 | PA8 | NC | spare (TIM1_CH1, AF1) | |
| 30 | PA9 | VBUS_SENSE | GPIO in (not OTG_FS_VBUS) | VBUS through a 10 k / 15 k divider, about 3.0 V |
| 31 | PA10 | NC | spare (TIM1_CH3, USART1_RX) | |
| 32 | PA11 | USB_DM | USB_OTG_FS_DM (AF10) | |
| 33 | PA12 | USB_DP | USB_OTG_FS_DP (AF10) | |
| 34 | PA13 | SWDIO | SYS_JTMS-SWDIO (AF0) | P1 pin 4 |
| 35 | VSS | GND | supply | |
| 36 | VDD | +3V3 | supply | |
| 37 | PA14 | SWCLK | SYS_JTCK-SWCLK (AF0) | P1 pin 2 |
| 38 | PA15 | USER_BTN | GPIO in | Button to GND, 100 nF. PA15 has a pull-up from reset (JTDI) |
| 39 | PB3 | STATUS_LED | GPIO out or TIM2_CH2 (AF1) | LED to GND through 1 k, active high |
| 40 | PB4 | HUB_D | GPIO out | Row address bit 3 |
| 41 | PB5 | HUB_C | GPIO out | Row address bit 2 |
| 42 | PB6 | HUB_B | GPIO out | Row address bit 1 |
| 43 | PB7 | HUB_A | GPIO out | Row address bit 0 |
| 44 | BOOT0 | BOOT0 | strap | 10 k to GND, button to +3V3 |
| 45 | PB8 | HUB_E | GPIO out | Row address bit 4 |
| 46 | PB9 | NC | spare (TIM4_CH4) | |
| 47 | VSS | GND | supply | |
| 48 | VDD | +3V3 | supply | |
| 49 | EP | GND | exposed pad | |

## 2. How the pin map supports the display firmware

- **RGB data: PA0 to PA5**, six consecutive bits of GPIOA. The bit order is
  B2 G2 R2 B1 G1 R1 (bit 0 to bit 5). One byte per pixel column.
- **Pixel clock: PA7 = TIM1_CH1N.** TIM1 runs in PWM mode with the
  complementary output enabled (CC1NE and MOE set; CC1NP picks the
  polarity). TIM1's update or compare DMA request copies the next byte from
  the frame buffer to GPIOA->ODR, so data and clock come from the same
  timer.
- **Why TIM1.** On the F4 only DMA2 can write to GPIO registers: DMA1's
  peripheral port reaches APB1 only. TIM1 is the only timer on this part
  whose requests are served by DMA2, so the clock must be a TIM1 channel.
- **Port A side effects.** An 8-bit DMA write to GPIOA->ODR touches bits 0
  to 7 only. Bit 6 (PA6) is unconnected and bit 7 (PA7) is in alternate
  function mode, where ODR is ignored. USB and SWD on PA11 to PA14 are never
  touched.
- **OE: PB1 = TIM3_CH4**, on a different timer from the clock, so a
  one-pulse timer can set the on-time for each bit plane while the next row
  is already being shifted in.
- **LAT: PB0**, plain GPIO or TIM3_CH3, so the same timer can produce the
  latch pulse and the OE window.
- **Row address: PB4 to PB8**, five consecutive bits of GPIOB written once
  per row with one masked BSRR write. The order is D C B A E (bit 4 to
  bit 8), so firmware uses a 32-entry lookup table rather than a shift.

## 3. Buffer and header allocation

The signals are listed in the order they run across the PCB.

| MCU pin | Signal | Buffer channel | Series R | J3 pin |
|---|---|---|---|---|
| PB1 | OE | U4 A1/B1 | R9 | 15 |
| PB0 | LAT | U4 A2/B2 | R10 | 14 |
| PA7 | CLK | U4 A3/B3 | R11 | 13 |
| PA5 | R1 | U4 A4/B4 | R12 | 1 |
| PA4 | G1 | U4 A5/B5 | R13 | 2 |
| PA3 | B1 | U4 A6/B6 | R14 | 3 |
| (none) | spare | U4 A7, A8 grounded | | |
| PA2 | R2 | U3 A1/B1 | R1 | 5 |
| PA1 | G2 | U3 A2/B2 | R2 | 6 |
| PA0 | B2 | U3 A3/B3 | R3 | 7 |
| PB8 | E | U3 A4/B4 | R4 | 8 |
| PB7 | A | U3 A5/B5 | R5 | 9 |
| PB6 | B | U3 A6/B6 | R6 | 10 |
| PB5 | C | U3 A7/B7 | R7 | 11 |
| PB4 | D | U3 A8/B8 | R8 | 12 |

## 4. Reserved and spare pins

| Function | Pins |
|---|---|
| USB FS | PA11, PA12 (PA9 for VBUS sense) |
| SWD | PA13, PA14, NRST |
| SPI flash | PB12 to PB15 (SPI2) |
| Crystal | PH0, PH1 |
| Boot straps | BOOT0, PB2 |
| Spare | PA6, PA8, PA10, PB9, PB10, PC13, PC14, PC15 |


## 5. Changes since the CP0 pin map

| Signal | CP0 | Now |
|---|---|---|
| R1 G1 B1 R2 G2 B2 | PA0 to PA5 in that order | Same six pins, order reversed (B2 on PA0, R1 on PA5) |
| CLK | PA8, TIM1_CH1 | PA7, TIM1_CH1N |
| LAT | PA6 | PB0 |
| OE | PB0, TIM3_CH3 | PB1, TIM3_CH4 |
| A B C D E | PB4 PB5 PB6 PB7 PB8 | PB7 PB6 PB5 PB4 PB8 |

Reason: the bottom copper layer has to stay a ground plane, so the 14
HUB75 traces must reach the buffers and the header without crossing each
other. Going anticlockwise round the MCU package, the new assignment gives
D C B A E, B2 G2 R2 B1 G1 R1, CLK LAT OE. That is exactly the order of the
header pins 12 down to 1 along one side, with 13, 14, 15 reached round the
end. The CP0 order would have needed five or more signals to hop to the
bottom layer. Every CP0 rule still holds: RGB on consecutive bits of one
port, CLK and OE on timer channels, USB, SWD, SPI and crystal pins
untouched.

### Changed at CP3 (placement)

| Signal | CP2 | Now | Why |
|---|---|---|---|
| Status LED | PB9 | PB3 (TIM2_CH2) | PB9 sits between the two HUB75 trace bundles; PB3 faces the south edge where the LED is |
| User button | PB10 | PA15 | Same reason: PA15 faces the south edge where the buttons are |
