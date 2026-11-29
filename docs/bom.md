# led_matrix_driver: bill of materials (CP1)

Stock and prices were read live from jlcpcb.com part pages on 2026-11-28
(the "In Stock" figure and the 1+ unit price). The local parts snapshot was
not trusted: it showed 4,281 of the first-choice 74AHCT245 where the live
page shows 0.

| Ref | Qty | Value | Package | LCSC | Type | Stock | Unit $ |
|---|---|---|---|---|---|---|---|
| U1 | 1 | STM32F411CEU6 | UFQFPN-48 7x7 | C60420 | Extended | 2,516 | 5.3263 |
| U2 | 1 | W25Q128JVSIQ | SOIC-8 208 mil | C97521 | Basic | 61,014 | 2.1489 |
| U3, U4 | 2 | SN74AHCT245PWR (TI) | TSSOP-20 | C10910 | Extended | 3,239 | 0.6611 |
| U5 | 1 | AMS1117-3.3 | SOT-223 | C6186 | Basic | 1,152,146 | 0.2018 |
| U6 | 1 | USBLC6-2SC6 (ST) | SOT-23-6 | C7519 | Extended | 47,184 | 0.1524 |
| Q1 | 1 | AO4407C P-MOSFET 30 V 14 A | SOIC-8 | C469397 | Extended | 55,686 | 0.1433 |
| F1 | 1 | BSMD2920-500-16V PTC, 5 A hold, 10 A trip | 2920 | C910846 | Extended | 23,957 | 0.2072 |
| Y1 | 1 | 8 MHz crystal, 20 pF, X50328MSB2GI | SMD5032-2P | C115962 | Basic | 523,690 | 0.2428 |
| FB1 | 1 | Ferrite 600 ohm, GZ1608D601TF | 0603 | C1002 | Basic | 1,232,954 | 0.0106 |
| J1 | 1 | DC jack 5.5 x 2.0 mm, 5 A, DC-005-5A-2.0 | THT right angle | C381116 | Extended | 10,847 | 0.2274 |
| J2 | 1 | JST VH header 4P 3.96 mm, 10 A per pin, B4P-VH(LF)(SN) | THT vertical | C160317 | Extended | 15,037 | 0.1229 |
| J3 | 1 | Box header 2x8 2.54 mm, BH254V-16P | THT vertical | C492443 | Extended | 182,666 | 0.1508 |
| J4 | 1 | USB-C 16-pin, TYPE-C-31-M-12 | SMD | C165948 | Extended | 390,860 | 0.1874 |
| P1 | 1 | Pin header 2x5 1.27 mm, PZ127VS-12-10-H10-A38 | SMD vertical | C2935458 | Extended | 71,689 | 0.1554 |
| SW1, SW2, SW3 | 3 | Tactile switch TS-1187A-B-A-B | SMD 5.1x5.1 | C318884 | Basic | 617,857 | 0.0197 |
| D1 | 1 | LED green (power), KT-0805G | 0805 | C2297 | Basic | 2,814,353 | 0.0165 |
| D2 | 1 | LED yellow (status), KT-0805Y | 0805 | C2296 | Basic | 387,453 | 0.0149 |
| C1, C2 | 2 | 470 uF 16 V electrolytic, VZH471M1CTR-0810 | SMD 8x10 | C164069 | Extended | 26,947 | 0.1232 |
| C3, C4 | 2 | 22 uF 25 V X5R | 0805 | C45783 | Basic | 4,300,599 | 0.0890 |
| C5, C6, C7 | 3 | 10 uF 25 V X5R | 0805 | C15850 | Basic | 9,207,758 | 0.0306 |
| C8 | 1 | 100 uF 6.3 V tantalum, TAJB107K006RNJ | Case B 3528 | C16133 | Basic | 268,196 | 0.2522 |
| C9, C10 | 2 | 4.7 uF 16 V X5R | 0603 | C19666 | Basic | 2,784,403 | 0.0169 |
| C11 | 1 | 1 uF 50 V X5R | 0603 | C15849 | Basic | 16,867,487 | 0.0136 |
| C12 to C23 | 12 | 100 nF 50 V X7R | 0603 | C14663 | Basic | 43,506,678 | 0.0048 |
| C24, C25 | 2 | 30 pF 50 V C0G | 0603 | C1658 | Basic | 507,357 | 0.0049 |
| R1 to R14 | 14 | 33 ohm 1% | 0603 | C23140 | Basic | 3,108,714 | 0.0019 |
| R15 to R22 | 8 | 10 k 1% | 0603 | C25804 | Basic | 38,802,534 | 0.0017 |
| R23 | 1 | 15 k 1% | 0603 | C22809 | Basic | 2,640,681 | 0.0029 |
| R24, R25 | 2 | 5.1 k 1% | 0603 | C23186 | Basic | 17,200,359 | 0.0015 |
| R26, R27 | 2 | 1 k 1% | 0603 | C21190 | Basic | 36,008,092 | 0.0015 |
| TP1, TP2, TP3 | 3 | Test pad (5 V, 3.3 V, GND) | bare 2 mm pad | none | not a part | - | - |
| H1 to H4 | 4 | M3 mounting hole | 3.2 mm hole | none | not a part | - | - |

72 placed components, 30 BOM lines: 19 basic, 11 extended.
Parts cost is about 11.63 USD per board (unchanged by the J2 swap to within a cent).

## Where each passive goes

- R1 to R14: series resistors on the 14 HUB75 buffer outputs (the spec
  said 13; with E there are 14 signals).
- R15 to R22 (10 k): R15 OE pull-up, R16 BOOT0 pull-down, R17 BOOT1
  pull-down, R18 flash CS pull-up, R19 flash WP pull-up, R20 flash HOLD
  pull-up, R21 VBUS divider top, R22 Q1 gate to GND.
- R23 (15 k): VBUS divider bottom. R24, R25: CC1 and CC2. R26: power LED.
  R27: status LED.
- C1, C2, C3, C4: 5 V bulk at the input and the panel output.
- C5: LDO input. C6: U4. C7: U3. C8: LDO output.
- C9: VCAP_1. C10: MCU VDD bulk. C11: VDDA.
- C12 to C15: MCU VBAT and VDD x3. C16: VDDA. C17: NRST. C18: flash.
  C19: U4. C20: U3. C21: USB VBUS. C22: user button. C23: 5 V rail.
- C24, C25: crystal load, 2 x (20 pF - about 5 pF stray) = 30 pF.

## Extended parts and why

| Part | LCSC | Why it is needed |
|---|---|---|
| STM32F411CEU6 | C60420 | The MCU. No STM32F411 is a basic part. |
| SN74AHCT245PWR | C10910 | Level shifter named in the spec. No AHCT245 is basic. Nexperia 74AHCT245PW,118 (C173388) was the first choice but live stock is 0. |
| USBLC6-2SC6 | C7519 | USB ESD protection. No low-capacitance USB ESD array is basic. |
| TYPE-C-31-M-12 | C165948 | USB-C receptacle. No USB-C connector is basic. KiCad has a matching footprint. |
| AO4407C | C469397 | Reverse-polarity MOSFET. The basic P-FETs are SOT-23 parts of about 50 milliohm, which would dissipate about 0.8 W at 4 A. |
| BSMD2920-500-16V | C910846 | Resettable fuse. No PTC fuse is basic. |
| VZH471M1CTR-0810 | C164069 | Bulk capacitance. No aluminium electrolytic is basic. The cheaper 6.3 mm part (C2977552) is "Standard PCBA only". |
| DC-005-5A-2.0 | C381116 | Barrel jack rated 5 A. No connector is basic. |
| B4P-VH(LF)(SN) | C160317 | Panel power header. Same connector family as the panel's own 4-pin power input. Replaced the screw terminal at the CP4 review. |
| BH254V-16P | C492443 | Shrouded HUB75 header. |
| PZ127VS-12-10-H10-A38 | C2935458 | SWD header, 1.27 mm. |

## Estimated cost for 5 boards

Component prices are live. JLCPCB's fee schedule below is from memory and
was not re-read today, so treat the fees as approximate. The order page
gives the real figure.

| Item | USD |
|---|---|
| Components, 5 x 11.63 | 58 |
| Extended part fees, 11 x 3.00 | 33 |
| Assembly setup and stencil (Economic PCBA) | about 10 |
| SMT joints, about 270 per board | about 2 |
| Through-hole hand soldering, 3 parts and 21 joints per board | about 5 |
| Bare PCBs, 5 pcs, 2 layer, under 100 x 100 mm | about 4 |
| Low-quantity attrition on cheap parts | about 3 |
| **Total before shipping and tax** | **about 115** |

## Notes on specific parts

- **J1 barrel jack.** 5.5 mm barrel, 2.0 mm centre pin, rated 5 A at 24 V.
  A 2.0 mm pin fits the common 5.5 x 2.1 mm plug. Centre positive is
  assumed. A 5.5 x 2.5 mm plug will fit loosely and should not be used.
- **F1 PTC.** Holds 5 A at 25 C. Hold current falls with temperature, to
  roughly 3.5 to 4 A at 60 C. The panel is specified at 3 A maximum.
  Resistance is 5 to 31 milliohm, so up to about 90 mV drop at 3 A.
- **Q1.** Listed as 11.5 milliohm at 10 V gate drive. Gate drive here is
  5 V, so expect somewhat more; the figure at 4.5 V will be read from the
  datasheet at CP2. Dissipation at 4 A stays well under 0.5 W.
- **C8.** The AMS1117 datasheet asks for a 22 uF tantalum-type output
  capacitor. 100 uF 6.3 V tantalum on a 3.3 V rail is the basic part that
  meets it.
- **Test points** are bare pads, not parts. The only loop-type test point
  with a usable footprint (Keystone 5001, C238122) has 270 in stock and
  cannot be pre-ordered.
- **No overvoltage protection.** The spec does not ask for it. A 5 V TVS
  would not save the board from a 12 V adapter, so none is fitted. Barrel
  jacks make it easy to plug in the wrong supply.
- **Footprints not yet checked against datasheets:** J1, J2, J3, P1, F1,
  C1/C2. Footprints are assigned in the schematic by package family; the
  pad-by-pad check against each part's datasheet is the first job of CP3.
