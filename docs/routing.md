# Routing (CP4)

Result: 0 DRC violations (errors and warnings), 0 unrouted connections,
0 schematic-parity issues. Report: [drc_report.txt](drc_report.txt).

![top](img/cp4_top.png)
![bottom](img/cp4_bottom.png)

## 5 V path

Jack J1 -> F1 -> Q1 -> rail -> J2 (JST VH header), all in copper pours on the top layer with
solid pad connections. Ground returns through the bottom plane between the
through-hole ground pins of J1 and J2. J2 carries the current on two pins
each way (pins 1, 2 = +5 V in the pour; pins 3, 4 = GND in the plane).

| Section | Copper | Narrowest width |
|---|---|---|
| J1 pin to F1 (VIN) | pour, 66 mm2 | 3.3 mm, beside the jack pin |
| F1 to Q1 (VIN_F) | pour, 35 mm2 | 4.6 mm |
| Q1 to the rail | pour | 4.6 mm |
| Rail past C1 and C2 to J2 (+5V) | pour, 188 mm2 | 4.9 mm |

Estimated capacity, IPC-2221 external layer, 1 oz copper, 10 C rise:
3.3 mm carries about 5.7 A and 4.9 mm about 7.6 A. The requirement is 4 A
and the panel is rated 3 A.

Estimated voltage drop at 4 A: copper about 30 mV (roughly 65 mm long,
4.5 mm average width, about 7 milliohm), PTC fuse 20 to 125 mV, MOSFET
about 60 mV. Total roughly 0.1 to 0.2 V. These are calculations, not
measurements.

Branches off the rail are 0.4 mm tracks: to the regulator (under 100 mA),
to the two level shifters (it runs underneath U4 to reach U3, then on to
the 5 V test pad) and to the power LED.

## Layer use

- **Top**: every signal, every supply track and the 5 V pours.
- **Bottom**: one solid GND pour over the whole board, solid pad
  connections, no thermal reliefs. Five short links cross it:

| Net | Length | Why it cannot be on the top layer | What it crosses under |
|---|---|---|---|
| +3V3 | 16.6 mm | MCU supply pin 36 and the south-edge parts are walled off by the flash, USB and SWD traces | flash SPI, VBUS sense, USB pair, SWDIO, SWCLK |
| +3V3 | 4.2 mm | VBAT, VDD pin 48 and VDDA sit between the two HUB75 bundles | row address A to E |
| NRST | 5.6 mm | same enclosure | row address A to E |
| BOOT0 | 4.0 mm | BOOT0 pin sits between address pins A and E | row address A to D |
| VBUS | 12.5 mm | joins the two VBUS pin pairs of the USB-C connector and the ESD part, which the D+/D- pair separates | USB pair at the connector, CC2 |

Total 42.9 mm. Nothing crosses under the RGB data, clock, latch or OE
traces: those run over unbroken ground from the MCU to the header.

## Ground vias

54 GND vias. Every top-side GND pad has its own via within about 1 mm,
with two exceptions:

- The four VSS pins of the MCU run straight into the exposed pad, which
  has five vias.
- The USB-C connector's GND pins are tied to its shield legs, which are
  plated through holes into the plane.

Through-hole GND pins (J1, J2, J3, J4 shield) connect directly to the plane.

## Net classes and widths

| Class | Nets | Track | Clearance |
|---|---|---|---|
| Default (signal) | everything else | 0.2 mm | 0.2 mm |
| Power3V3 | +3V3, VDDA | 0.3 mm | 0.2 mm |
| Power5V | +5V, VIN, VIN_F | 0.4 mm branches, pours for the main path | 0.25 mm |
| USB | D+, D-, VBUS | 0.2 mm | 0.2 mm |

Every track keeps one width from end to end. The only net with two widths
is GND: via stubs are 0.3 mm, except at the MCU and the TSSOP and SOT-23
pins, where the pad pitch only allows 0.2 mm. Vias are 0.6 mm with a
0.3 mm hole.

## HUB75 trace lengths

MCU to buffer: R2 G2 B2 about 18.5 mm; R1 G1 B1 21 to 23 mm; CLK 24 mm;
LAT 25 mm; OE 29 mm; address 40 to 43 mm.
Resistor to header: data and address 7 to 11 mm; CLK, LAT and OE 29 to
35 mm, because they pass round the end of the header. The clock therefore
arrives about 0.15 ns after the data it latches.

## How it was routed

- By hand (scripted in [tools/pcb_route.py](../tools/pcb_route.py)): the
  pours, all GND vias, the five bottom links, R2/G2/B2, the row address
  bundle, crystal, reset, analogue supply, SWD pair, the 3.3 V and NRST
  lanes along the south edge, and the 5 V branches.
- By autorouter (Freerouting, top layer only): the rest, including the
  RGB1/CLK/LAT/OE bundle into U4 and the buffer-to-resistor-to-header
  fan-out. The accepted result is stored in `tools/routed.ses`, so
  `tools/route.sh` rebuilds the same board every time.

## Parts moved since CP3

All within their groups: C16, C11, FB1 (0.7 mm down and spread out),
Y1, C24, C25, C17 (about 2 mm down), C8 (moved to the west side of U5),
C23 and C4 (1.5 mm), and several capacitors and resistors turned 180
degrees so the correct pad faces its pin. No connector, IC, button, LED or
mounting hole moved, except P1, which went 3.5 mm closer to the south edge.

## Design rules

Board rules are set a little above JLCPCB's published 2-layer limits:
0.15 mm minimum track and clearance, 0.6 / 0.3 mm vias, 0.15 mm annular
ring, 0.5 mm hole to hole, 0.3 mm copper to edge. The design itself uses
0.2 mm tracks and 0.2 mm clearance throughout. The limits are from memory
of JLCPCB's capability page; the page could not be read in full today.

## Changes at the CP4 review

- J2 is now a JST VH 3.96 mm 4-pin header instead of a screw terminal.
  C4 moved from beside the old terminal to just below the new header.
- The `JLCJLCJLCJLC` order-number marker was removed from the silkscreen.
- Pin order of J2, settled from Waveshare's own images of the panel
  (wiki file `RGB-Matrix-P2-64x6403.png`):
  - The panel's power header JP1 is labelled GND at one end and +5V at the
    other; the drawing beside it lists GND, GND, 5V, 5V.
  - Waveshare's diagram draws the header with its locking wall on the
    left and lists GND, GND, 5V, 5V from top to bottom. In the photo the
    four pins sit near that same left edge, as they do on a real B4P-VH
    (pins 2 mm from the wall side, 4.8 mm from the open side).
  - Turned so the locking wall is at the top, the panel header reads
    5V, 5V, GND, GND from left to right.
  - J2 on this board has its locking wall toward the north edge and reads
    +5V, +5V, GND, GND from pin 1, left to right. KiCad's footprint and
    JLCPCB's footprint for the JST B4P-VH agree on where pin 1 and the
    wall are, and JLCPCB's placement preview (2026-12-02) shows the wall
    on the north side.
  - An earlier version of this note, and the project's 3D model of J2,
    had the wall on the wrong side of the pins on both headers. The two
    slips cancelled, so the conclusion did not change.
  - So a cable wired straight through (position 1 to position 1) connects
    +5V to 5V and GND to GND. The wiring of J2 did not need to change.
  - What this cannot cover is the cable itself: ready-made VH to VH cables
    exist in both straight and crossed versions. Check the cable with a
    multimeter before the panel is connected.
