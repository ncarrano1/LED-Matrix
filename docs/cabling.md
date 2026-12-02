# Cabling

![cabling](cabling.svg)

## Cables

| From | To | Cable | Notes |
|---|---|---|---|
| 5 V supply | J1 | 5.5 x 2.1 mm barrel plug, center positive | 5 V only, 4 A or more. The panel is rated 3 A. There is no overvoltage protection. |
| J2 | Panel JP1 (power) | JST VH 3.96 mm, 4-way, socket housing at both ends (VHR-4N), wired straight through, 18 to 20 AWG | Not supplied with the panel as far as Waveshare's listing shows; it lists a "power supply terminal adapter". Two wires carry +5 V and two carry ground. |
| J3 | Panel "Data input" (HUB75) | 16-way 2.54 mm IDC ribbon, keyed sockets at both ends | Supplied with the panel (about 30 cm). Plug into the panel's input header, not its output. |
| Computer | J4 | Any USB-C data cable | Data only. USB does not power the board, so the 5 V supply must be on for the board to appear. |
| SWD programmer | P1 | Your existing 2x5 1.27 mm cable | Pin 1 is by the dot and the "1" on the silkscreen. P1 is not keyed. |

## Checks made

- **HUB75 ribbon.** The board's J3 has its key notch on the pin-1 column
  side, with pin 1 (R1) at the top. Waveshare's drawing of the panel input
  shows the same: notch on the R1 column side, R1 at the top. A keyed
  ribbon therefore joins pin 1 to pin 1, R1 to R1, and so on for all 16.
- **Power cable.** Waveshare's photo of the panel shows JP1 labelled GND at
  one end and +5V at the other, with the pins near one long edge of the
  header, on the side of the locking wall. Seen with the locking wall at
  the top, the panel reads 5V, 5V, GND, GND from the left, and so does
  J2 (its wall faces the board's north edge). A straight-through cable is correct.
- **Current.** J2 and the VH housings are rated 10 A per contact; the
  current is shared by two contacts each way.

## Before first power-up

1. Check the J2 cable with a multimeter: the pins marked +5V at J2 must
   reach the panel pins marked 5V. Ready-made VH cables are sold both
   straight and crossed, and a crossed one would reverse the panel supply.
2. Confirm the 5 V supply is center positive.
3. Connect the ribbon to the panel's input header. The panel has an
   identical output header next to it.
