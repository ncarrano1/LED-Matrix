# Footprint checks

Pad positions for the mechanical and non-standard parts were compared with
the footprint JLCPCB itself publishes for each LCSC part number.

Source of the comparison data: **JLCEDA/EasyEDA Official Library**
(https://easyeda.com, https://lceda.cn/). Only pad coordinates were read
for comparison; the board uses KiCad's footprints.

| Ref | LCSC | KiCad footprint | Result |
|---|---|---|---|
| J1 | C381116 | Project copy of `BarrelJack_Horizontal` | Pad positions identical (pins 6.0 mm apart on the axis, side pin 4.7 mm off). JLCPCB's slots are longer (3.5 and 3.3 mm against KiCad's 3.0), so the project copy uses the longer slots. Body 14.0 x 9.0 mm, opening 13.6 mm in front of pin 1: matches. |
| J2 | C160317 | `JST_VH_B4P-VH_1x04_P3.96mm_Vertical` | KiCad footprint drawn for this exact JST part (3.96 mm pitch, 1.7 mm holes). Not compared pad by pad. |
| J3 | C492443 | `IDC-Header_2x08_P2.54mm_Vertical` | Pin grid and odd/even arrangement match. JLCPCB drills 1.1 mm, KiCad 1.0 mm for a 0.64 mm square pin: acceptable. Body 28.5 x 9.0 mm fits the 29.1 x 10.0 courtyard. |
| P1 | C2935458 | `PinHeader_2x05_P1.27mm_Vertical_SMD` | Same pin arrangement. Pads overlap JLCPCB's (2.4 mm long at 1.95 mm against 2.8 mm long at 1.85 mm). |
| F1 | C910846 | `Fuse_2920_7451Metric` | Pads within 0.1 mm. |
| C1, C2 | C164069 | `CP_Elec_8x10` | Pad centres within 0.05 mm; KiCad pads are wider. JLCPCB numbers the positive pad on the opposite side, so the CPL rotation needs checking at CP5. |
| SW1-SW3 | C318884 | `SW_Push_1P1T_XKB_TS-1187A` | Pads identical. |

Not compared (standard JEDEC packages or a KiCad footprint made for the
exact part): U1 QFN-48, U2 SOIC-8 208 mil, U3/U4 TSSOP-20, U5 SOT-223,
U6 SOT-23-6, Q1 SOIC-8, J4 HRO TYPE-C-31-M-12, Y1 5032, C8 3528, passives.

Still to confirm from the DC-005-5A-2.0 datasheet: that pin 1 (the rear
pin) is the centre contact. This is how DC-005 jacks are built, but it was
not read from the manufacturer's drawing.
