# Fabrication files (CP5)

Everything JLCPCB needs is in [fab/](../fab). Regenerate with
`tools/fab.py` (run with KiCad's Python).

| File | Use |
|---|---|
| `fab/led_matrix_driver_gerbers.zip` | Upload as the Gerber file (13 files, also unzipped in `fab/gerbers/`) |
| `fab/bom_jlcpcb.csv` | Upload as the BOM: Comment, Designator, Footprint, LCSC Part # (30 lines) |
| `fab/cpl_jlcpcb.csv` | Upload as the CPL: Designator, Val, Package, Mid X, Mid Y, Rotation, Layer (72 parts) |
| `fab/cpl_check.txt` | Rotation used for each polarised or multi-pin part, and the check result |
| `docs/led_matrix_driver_board.step` | 3D model of the assembled board, for enclosure work (not needed by JLCPCB) |

Board: 90 x 60 mm, 2 layers, 1.6 mm, 1 oz. All parts on the top side.
Final DRC: 0 violations, 0 unconnected, 0 schematic-parity issues
([drc_report.txt](drc_report.txt)). ERC: 0 errors, 0 warnings.

## Gerber and drill set

Top and bottom copper, mask, paste and silkscreen, board outline
(`Edge_Cuts.gm1`), plated drill (`PTH.drl`), non-plated drill (`NPTH.drl`)
and two drill maps. Protel file extensions, no X2 attributes, soldermask
subtracted from silkscreen, millimetres, absolute origin.

| Drill | Count | What |
|---|---|---|
| 0.30 mm plated | 66 | vias |
| 0.60 mm plated slots | 4 | USB-C shield legs |
| 1.00 mm plated | 19 | HUB75 header pins (16) and the three barrel-jack slots |
| 1.70 mm plated | 4 | J2 pins |
| 0.65 mm non-plated | 2 | USB-C locating pegs |
| 3.20 mm non-plated | 4 | M3 mounting holes |

The barrel jack and USB-C shield holes are slots (oval). JLCPCB makes
slots, but they are worth a look in the preview.

## CPL rotation check

KiCad and JLCPCB draw several packages at different angles, so the CPL
rotation is KiCad's angle plus an offset per package. Each offset was
derived by comparing pad positions with JLCPCB's own footprint for the
LCSC part (source: JLCEDA/EasyEDA Official Library, https://easyeda.com,
https://lceda.cn/). `tools/fab.py` then proves the result: it takes
JLCPCB's position for one reference pad, rotates it by the CPL angle, adds
the CPL position and checks that it lands on the real pad on the board.

| Ref | Part | KiCad angle | Offset | CPL rotation | Reference pad lands within |
|---|---|---|---|---|---|
| U1 | STM32F411CEU6 | 180 | 270 | 90 | 0.01 mm (pin 1) |
| U2 | W25Q128JVSIQ | 0 | 270 | 270 | 0.06 mm (pin 1) |
| U3, U4 | SN74AHCT245PWR | 0 | 270 | 270 | 0.01 mm (pin 1) |
| U5 | AMS1117-3.3 | 270 | 180 | 90 | 0.18 mm (pin 1) |
| U6 | USBLC6-2SC6 | 0 | 270 | 270 | 0.01 mm (pin 1) |
| Q1 | AO4407C | 180 | 270 | 90 | 0.21 mm (pin 1) |
| C1, C2 | 470 uF electrolytic | 270 | 180 | 90 | 0.04 mm (positive pad) |
| C8 | 100 uF tantalum | 180 | 0 | 180 | 0.32 mm (positive pad) |
| D1 | green LED | 180 | 0 | 180 | 0.11 mm (cathode) |
| D2 | yellow LED | 0 | 0 | 0 | 0.11 mm (cathode) |
| J1 | barrel jack | 270 | 0 | 270 | 0.62 mm (pin 1) |
| J2 | JST B4P-VH | 0 | 0 | 0 | 0.00 mm (pin 1) |
| J3 | HUB75 box header | 0 | 270 | 270 | 0.00 mm (pin 1) |
| J4 | USB-C | 270 | 0 | 270 | 0.13 mm (pin A1) |
| P1 | SWD header | 0 | 270 | 270 | 0.10 mm (pin 1) |
| SW1 to SW3 | tactile switch | 0 | 0 | 0 | 0.03 mm (pin 1) |
| F1, Y1 | fuse, crystal | 0 | 0 | 0 | not polarised |

Limits of this check:

- It proves the files agree with JLCPCB's footprint drawings. It does not
  prove how the parts sit in JLCPCB's reels; their preview and their
  engineers' review are the final word.
- D2's footprint data was not fetched; it is assumed to match D1's
  (same maker and package family).
- For C1, C2 the positive side was identified from the chamfered corners
  in JLCPCB's outline, and for C8 from its polarity bar.
- J1's 0.62 mm is a centre offset from the lengthened pads, not a rotation
  error (a wrong rotation would be several millimetres out).

## Checklist for JLCPCB's order preview

Before paying, confirm each of these on JLCPCB's site.

**Board**
1. Size reads 90 x 60 mm, 2 layers. Choose 1.6 mm, 1 oz, any colour.
2. The Gerber viewer shows four corner holes, the jack slots on the north
   edge and the USB-C slots on the west edge.
3. "Remove order number" or "Specify a location": the board has no
   order-number marker, so choose "Remove" if you do not want JLCPCB's
   number printed on it (there may be a small fee).

**Assembly options**
4. Assemble top side. Through-hole parts J1, J2, J3 are included, so
   pick the assembly type that offers through-hole soldering; all three
   list as available for Economic and Standard.
5. All 30 BOM lines match a part and show stock. Stock was last read on
   2026-11-28: U1 2,516; U3/U4 3,239; J1 10,847; J2 15,037. If the
   SN74AHCT245PWR (C10910) is short, stop: do not accept an automatic
   substitute without checking it is an AHCT part in TSSOP-20.
6. Nothing is marked "not placed" except by your choice. TP1 to TP3 and
   H1 to H4 are bare pads and holes and are correctly absent from the BOM.

**Placement preview (the important one)**
7. U1: the pin-1 dot is at the bottom-right corner of the chip as drawn
   (the MCU is rotated 180 degrees on this board).
8. U3, U4, U2: pin-1 dot at top-left. Q1: pin-1 dot at bottom-right.
   U6: pin 1 at top-left.
9. U5 (SOT-223): the big tab faces south, toward the flash chip.
10. C1, C2: the positive mark (chamfered corners, and the "+" on the
    silkscreen) is toward the north edge. C8: polarity bar toward U5.
11. D1, D2: cathode marks match the silkscreen.
12. J1: opening on the north edge. J4: opening on the west edge.
13. J2: pin 1 (triangle on the silkscreen) is the pin nearest C2; the
    latch wall is toward the north edge.
14. J3: the notch of the shroud faces west (toward the resistors), pin 1
    at the top.
15. P1: sits square on its ten pads; pin 1 is top-left, by the dot.

**Before first power-up (not a JLCPCB step)**
16. J2 to panel cable: J2's pin order matches the panel's power header
    for a straight-through VH cable (see routing.md). Cables are also
    sold crossed, so check with a multimeter that the pins marked +5V at
    J2 reach the panel pins marked 5V before connecting the panel.
17. J1: confirm your 5 V supply is centre positive. The jack's rear pin
    being the centre contact was not read from the maker's drawing.
18. Use a 5 V supply only. There is no overvoltage protection.

## 3D models

Every part now has a 3D model. KiCad's library supplied most. It has no
model for five footprints, so:

- U1 uses KiCad's `QFN-48-1EP_7x7mm_P0.5mm_EP5.15x5.15mm` model (same body
  and pins; only the hidden centre pad differs).
- F1, J2, J4 and SW1 to SW3 use simple box models generated by
  [tools/step_models.py](../tools/step_models.py) into
  `led_matrix_driver.3dshapes/`. They have the right outline, height and
  pin positions but are not manufacturer geometry (the switch cap is drawn
  square, the USB-C shell is plain).
