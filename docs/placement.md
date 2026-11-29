# Placement (CP3)

Board: 90 x 60 mm, 3 mm corner radius, 2 layers. Four M3 holes 4 mm in
from each corner. Coordinates are in [tools/placement.py](../tools/placement.py).

![placement](img/cp3_placement.png)

## Power path

Everything that carries panel current sits in one strip along the north
edge, left to right in the order the current flows:

J1 (jack, opening on the north edge) -> F1 (PTC) -> Q1 (reverse-polarity
MOSFET) -> C1 -> C2 (bulk) -> J2 (panel power header, JST VH 4-pin, top entry,
latch side toward the north edge).

- The 5 V rail will be one copper pour about 5 mm wide along y = 1 to 6 mm,
  from Q1 to J2. The path from jack to terminal is about 60 mm.
- C1 and C2 stand with their positive pads in that pour and their negative
  pads on the far side, each dropping straight to the ground plane.
- The 3.3 V regulator U5 is just below the strip, fed by a branch from Q1.
- The level shifters take 5 V from a short branch that runs down from J2
  and passes under U4 to reach U3.
- USB (J4) is on the opposite side of the board. VBUS has no copper path to
  the 5 V rail.

## HUB75 signals

The MCU is rotated 180 degrees so that its HUB75 pins face the header.
Reading down the board, the 14 signals leave the MCU, pass through U4 or
U3, through one resistor each, and arrive at J3 in this order:

OE, LAT, CLK, R1, G1, B1 (through U4), then R2, G2, B2, E, A, B, C, D
(through U3).

- R1 to D land on the header pins from the west side, in pin order 1 to 12.
- CLK, LAT and OE pass round the pin-1 end of the header and come in from
  the east side to pins 13, 14 and 15.
- No HUB75 trace has to cross another, so all 14 stay on the top layer over
  unbroken ground.
- R1 to R14 are in a single column next to the header, in the same order.

## Other groups

- **MCU supply and clock**: the crystal, its two capacitors, and the
  capacitors for VBAT, VDD and VDDA sit immediately east of the MCU.
- **Flash U2** is west of the MCU, next to its four SPI pins.
- **USB**: J4 on the west edge, U6 directly behind it.
- **South edge**: P1 (SWD), SW3 (USER), D2 (status), SW2 (BOOT0),
  SW1 (RESET), then the three test pads.

## Known consequences for routing (CP4)

The bottom layer stays a ground plane, but a few short links will have to
use it, because the MCU's supply pins and three control nets are enclosed
by top-layer signals:

- 3.3 V to the supply pins on the east and south-west of the MCU,
- NRST and BOOT0 from the MCU to their buttons,
- VBUS to the second pair of USB-C pins and to U6.

Each is expected to be a few millimetres long and to cross only slow
signals. None crosses under the RGB or clock traces.

Small moves of the passives around the MCU may be needed during routing.
