"""Board outline and component placement, in mm from the board's top-left
corner (x to the right, y down). Rotation in degrees, counter-clockwise.

Floor plan
  north edge : J1 jack -> F1 fuse -> Q1 -> C1, C2 bulk -> J2 panel power header (5 V strip)
  east edge  : J3 HUB75 header, with R1-R14 and the two level shifters beside it
  centre     : U1 MCU (rotated 180), crystal and analogue supply parts to its east
  west       : J4 USB-C on the edge, U6 ESD, U2 flash, U5 regulator
  south edge : P1 SWD, buttons, status LED, test pads
"""
BOARD_W, BOARD_H, CORNER_R = 90.0, 60.0, 3.0
ORIGIN = (100.0, 60.0)          # where the board corner sits on the KiCad page

PLACE = {
    # mounting holes
    'H1': (4, 4, 0), 'H2': (86, 4, 0), 'H3': (4, 56, 0), 'H4': (86, 56, 0),
    # 5 V input strip
    'J1': (17, 13.5, 270), 'F1': (28.5, 8.5, 0), 'Q1': (39, 8, 180), 'R22': (41.5, 3.4, 90),
    'C1': (49.5, 7.5, 270), 'C2': (60.5, 7.5, 270), 'C3': (44.0, 10.6, 270), 'C23': (55.0, 6.6, 270),
    'C4': (66.3, 12.1, 270), 'J2': (68.0, 5.0, 0), 'R26': (78.5, 13.0, 0), 'D1': (82.2, 13.0, 180),
    # 3.3 V regulator
    'U5': (30, 18.5, 270), 'C5': (24.3, 15.4, 180), 'C8': (23.4, 21.6, 180),
    # MCU and its close parts
    'U1': (42, 30, 180),
    'C9': (40.25, 24.3, 90), 'C13': (38.75, 24.3, 90), 'C10': (36.6, 24.3, 90), 'R17': (39.2, 22.0, 180),
    'R15': (41.75, 20.5, 90), 'C14': (36.3, 34.2, 0),
    'Y1': (51.2, 34.4, 0), 'C24': (49.35, 38.1, 270), 'C25': (53.05, 38.1, 270),
    'C16': (48.6, 29.6, 0), 'C11': (51.7, 29.6, 0), 'FB1': (54.8, 29.6, 0),
    'C12': (47.0, 36.2, 270), 'C15': (45.0, 36.2, 270), 'C17': (55.6, 32.6, 270),
    # flash
    'U2': (27, 27.2, 0), 'C18': (33.3, 24.0, 0), 'R20': (33.2, 26.3, 0), 'R18': (20.8, 25.3, 180),
    'R19': (20.8, 27.83, 180),
    # USB
    'J4': (4.2, 40, 270), 'U6': (14.5, 40, 0), 'R24': (12.6, 36.0, 0), 'R25': (12.6, 44.0, 0),
    'C21': (18.6, 36.4, 0), 'R21': (22.6, 33.4, 0), 'R23': (26.2, 33.4, 0),
    # south edge
    'P1': (20, 55, 0), 'SW3': (31, 54.5, 0), 'C22': (31, 50.4, 0), 'R27': (38.2, 51.6, 0),
    'D2': (38.2, 55.8, 0), 'SW2': (46, 54.5, 0), 'R16': (46, 50.4, 0), 'SW1': (56, 54.5, 0),
    'TP1': (66, 56, 0), 'TP2': (71, 56, 0), 'TP3': (76, 56, 0),
    # level shifters and header
    'U4': (66.5, 20, 0), 'U3': (66.5, 30, 0),
    'C19': (64.3, 14.9, 180), 'C6': (68.9, 14.9, 0), 'C20': (64.2, 25.0, 180), 'C7': (69.0, 25.0, 0),
    'J3': (83.5, 22, 0),
}
# series resistors in one column, in the order the signals reach the header
_col = ['R9', 'R10', 'R11', 'R12', 'R13', 'R14', 'R1', 'R2', 'R3', 'R4', 'R5', 'R6', 'R7', 'R8']
for _i, _r in enumerate(_col):
    PLACE[_r] = (75.5, 17.0 + 1.6 * _i, 0)
