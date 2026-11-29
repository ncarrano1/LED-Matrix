# led_matrix_driver: requirements

STM32 board that drives one 64x64 P2 HUB75 RGB LED panel (Waveshare
RGB-Matrix-P2-64x64) and shows photos uploaded over USB. Fully assembled by
JLCPCB; no hand soldering. Firmware is out of scope, but the pin map must
support it (see [pinmap.md](pinmap.md)).

Status: CP0 (plan). Items marked **OPEN** need a decision before CP1.

## 1. Target panel (from Waveshare documentation, read 2026-11-28)

| Item | Value | Source |
|---|---|---|
| Resolution / pitch | 64x64, 2 mm | Waveshare wiki, Parameters |
| Size | 128 x 128 mm | same |
| Scan | 1/32, so address lines A to E are all used | same |
| Supply | 5 V, 3 A, 15 W max, on a VH4 header | same |
| Data input | HUB75, 2x8 2.54 mm | same |
| Input logic levels | not stated by Waveshare | same |
| Driver ICs | not stated by Waveshare | same |

Because the input thresholds are not documented, all signals are shifted to
5 V CMOS levels with 74AHCT245 buffers, as the spec asks.

## 2. HUB75 header pinout (verified)

Header J_HUB75: 2x8, 2.54 mm, shrouded, key notch on the odd-pin side.

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | R1 | 2 | G1 |
| 3 | B1 | 4 | GND |
| 5 | R2 | 6 | G2 |
| 7 | B2 | 8 | E |
| 9 | A | 10 | B |
| 11 | C | 12 | D |
| 13 | CLK | 14 | LAT |
| 15 | OE | 16 | GND |

Verification against Waveshare's "HUB75 INPUT" drawing
(wiki file `16PIN-Cable-definition.jpg`):

- The physical arrangement matches. Looking into the panel's input header
  with the notch on the left, the left column top to bottom is
  R1, B1, R2, B2, A, C, CLK, OE and the right column is
  G1, GND, G2, E, B, D, LAT, GND. That is the table above.
- The pin *numbers* differ. Waveshare numbers the ribbon wires the other way
  round (their 16 = R1, 15 = G1 ... 2 = OE, 1 = GND), so Waveshare pin n is
  pin 17 - n here. This is a labelling difference only. With a standard
  keyed IDC cable, pin 1 of this board (R1) lands on the panel's R1.
- The panel's OE is active low (standard HUB75; Waveshare only calls it
  "Output enable"). Display off means OE high.

## 3. System requirements

| Block | Requirement |
|---|---|
| MCU | STM32F411CEU6, UFQFPN-48 (LCSC C60420). HSE crystal for USB, native USB FS device, SWD. |
| USB | USB-C receptacle, data only. 5.1 k pull-downs on CC1 and CC2, ESD protection on D+/D-. VBUS goes only to a sense divider (and the ESD part's clamp pin). No path from VBUS to the 5 V rail in either direction. |
| Storage | W25Q128, SOIC-8 (208 mil), on SPI2. |
| Panel data | 2x8 shrouded HUB75 header, pinout in section 2. |
| Level shifting | 2x 74AHCT245 on 5 V. DIR tied for A to B, /OE tied low. All 13 signals buffered, 33 ohm series resistor on each output. Unused buffer inputs tied to GND. |
| OE default | 10 k pull-up to 3.3 V on the MCU side of the OE buffer. With the MCU in reset (pins floating) the panel sees OE high, so the display is off. |
| Power in | 5 V DC, 4 A or more, fuse, reverse-polarity protection (P-channel MOSFET, low drop), bulk capacitance. |
| Panel power out | 2-way screw terminal, 5 A or more, fed from the 5 V rail through wide copper. |
| 3.3 V | LDO from the 5 V rail. Feeds the MCU and flash only. |
| SWD header P1 | 2x5, 1.27 mm. 1 NRST, 2 SWCLK, 3 NC, 4 SWDIO, 5 GND, 6 GND, 7 3.3V, 8 3.3V, 9 NC, 10 NC. Pin 1 marked on silkscreen. This is NOT the ARM Cortex-10 pinout; it follows the existing cable. |
| Controls | Reset button, BOOT0 button (USB DFU), one user button. |
| Indicators | Status LED (MCU driven), power LED (3.3 V). |
| Test points | 5 V, 3.3 V, GND. |
| Board | 2 layers, 1 oz, at most 100 x 100 mm, four M3 mounting holes. |

### Decisions taken in this plan

- **OE pull-up goes to 3.3 V, not 5 V.** A 5 V pull-up would hold the panel
  off slightly earlier at power-up, but it would put 5 V on an MCU pin while
  VDD is still at 0 V, which is outside the pin's rating (VDD + 4 V). The
  3.3 V rail follows 5 V within milliseconds.
- **Flash on SPI2 (PB12 to PB15).** SPI1's default pins (PA5 to PA7) sit in
  the low byte of port A, which is reserved for the RGB data bus.
- **BOOT1 (PB2)** tied low through 10 k so BOOT0 alone selects the system
  bootloader.
- **VBUS sense** through a resistor divider to PA9, about 3.0 V at 5 V VBUS.
- **No 32 kHz crystal.** Not needed; PC14 and PC15 stay unused.

## 4. JLCPCB rules

- Every part, through-hole included, carries an LCSC number that is in stock
  in JLCPCB's assembly library. Basic parts preferred; every extended part
  is listed with its reason at CP1.
- LCSC number stored in an `LCSC` field on every symbol.
- DRC uses JLCPCB's standard 2-layer rules (values to be confirmed against
  JLCPCB's capability page at CP3): 0.127 mm track and gap minimum, 0.3 mm
  via drill and 0.6 mm via pad as the working minimum, 0.2 mm hole-to-track,
  0.3 mm copper to board edge.

## 5. Schematic and layout preferences

- `Device:R_US` resistors. All connections drawn with wires.
- Bottom layer is a solid GND plane. Every top-side GND pad gets its own via.
- Pours use solid pad connections, no thermal reliefs.
- Net classes: Power (5 V input path), Power3V3, Signal, USB. One width per
  trace end to end unless physically impossible.
- Connectors on board edges, aligned parts, consistent silkscreen.

## 6. Tools (checked 2026-11-28)

| Tool | State |
|---|---|
| KiCad 10.0.6 | Installed. `kicad-cli` is not on PATH; used by full path `/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli`. |
| KiCad MCP server | Working (SWIG backend, no live link to the KiCad GUI). It currently has `vocal_mic` loaded with unsaved in-memory changes. |
| JLCPCB parts data | Local snapshot, 598,391 in-stock parts. No live API credentials, so stock figures are from the snapshot and will be re-checked on jlcpcb.com at CP1. |
| git 2.54 | Working. |

## 7. Open items

1. **OPEN: 5 V input connector.** The spec asks for 4 A or more. Common
   5.5 x 2.1 mm barrel jacks are rated 2 to 3 A. Options: (a) screw terminal,
   same part as the panel output; (b) a barrel jack rated 5 A if one is in
   stock at JLCPCB.
2. **OPEN: fuse type.** A one-time SMD fuse needs soldering to replace. A
   resettable PTC (about 5 A hold) needs none but trips slowly and adds
   roughly 50 to 100 mV drop.
3. **Not verified:** ST's datasheet PDF could not be fetched (st.com refused
   the connection). Pin functions were checked against KiCad's
   STM32F411CEUx symbol, which is generated from ST's pin data. The AF
   numbers in pinmap.md are from memory of DS10314 Table 9 and are marked
   as such.
