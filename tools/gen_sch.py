#!/usr/bin/env python3
"""Generate the led_matrix_driver schematic (root + 4 sheets).

Run:  python3 tools/gen_sch.py      (from the project directory)
Every connection is an explicit wire. The result is checked against
tools/intended_nets.txt by tools/netcheck.py.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import Q, dump
from schlib import Sch, uid, num, effects, PROJECT
from parts import PARTS, LIB
import customlib

OUT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT_UUID = uid('sheetfile', PROJECT + '.kicad_sch')
SHEETS = [('power', 'Power', 2), ('mcu', 'MCU', 3), ('usb_storage', 'USB and Flash', 4), ('hub75', 'HUB75 Interface', 5)]
SHEET_UUID = {k: uid('sheetsym', k) for k, _, _ in SHEETS}
CUSTOM = customlib.embedded(LIB)


def new(key, title, page):
    path = '/' + ROOT_UUID if key == 'root' else '/%s/%s' % (ROOT_UUID, SHEET_UUID[key])
    fname = PROJECT + '.kicad_sch' if key == 'root' else key + '.kicad_sch'
    s = Sch(fname, title, page, path, PARTS)
    s.extra_libs = CUSTOM
    return s


# ---------------------------------------------------------------- power
def power():
    s = new('power', 'Power input, protection and 3.3 V regulator', 2)
    Y, GY = 71.12, 88.9
    s.text('5 V INPUT, FUSE AND REVERSE-POLARITY PROTECTION', 25.4, 50.8, 2.0, True)
    s.text('J1: 5.5 x 2.0 mm jack, centre positive, 5 A.  F1: resettable, 5 A hold / 10 A trip.', 25.4, 54.61)
    s.text('Q1 conducts only when the input polarity is correct (gate at GND, source positive).', 25.4, 57.15)
    j1 = s.sym('J1', 27.94, 73.66)
    s.w(j1.n(1), (43.18, Y))
    s.label('VIN', (36.83, Y))
    e = s.two('F1', (43.18, Y), 'R')
    q1 = s.sym('Q1', 66.04, 73.66, rot=90, ref_at=(66.04, 64.77, None), val_at=(66.04, 67.31, None), field_angle=90)
    s.w(e, q1.n(5))
    s.label('VIN_F', (52.07, Y))
    e = s.two('R22', q1.n(4), 'D')
    s.w(e, (66.04, GY)); s.gnd((66.04, GY))
    s.w(j1.n(3), (38.1, 73.66), (38.1, 76.2))
    s.w(j1.n(2), (38.1, 76.2), (38.1, GY)); s.gnd((38.1, GY))

    def shunt(ref, x, y=Y, gy=GY):
        s.w((x, y), (x, y + 5.08))
        e = s.two(ref, (x, y + 5.08), 'D')
        s.w(e, (x, gy)); s.gnd((x, gy))

    u5 = s.sym('U5', 170.18, Y)
    s.w(q1.n(1), u5.p('VI'))
    s.flag((78.74, Y))
    shunt('C1', 86.36); shunt('C3', 99.06); shunt('C23', 111.76)
    s.w((121.92, Y), (121.92, 66.04)); s.pwr('+5V', (121.92, 66.04))
    s.w((129.54, Y), (129.54, 66.04)); s.sym('TP1', 129.54, 66.04)
    s.w((139.7, Y), (139.7, 73.66))
    e = s.two('R26', (139.7, 73.66), 'D')
    e = s.two('D1', e, 'D', start='2')
    s.gnd(e)
    shunt('C5', 152.4)
    s.w(u5.p('GND'), (170.18, GY)); s.gnd((170.18, GY))
    s.w(u5.p('VO'), (208.28, Y), (208.28, 66.04)); s.sym('TP2', 208.28, 66.04)
    shunt('C8', 187.96)
    s.w((198.12, Y), (198.12, 66.04)); s.pwr('+3V3', (198.12, 66.04))
    s.text('3.3 V REGULATOR (MCU and flash only)', 149.86, 50.8, 2.0, True)
    s.text('Load is under 100 mA; dissipation about 0.2 W.', 149.86, 54.61)

    # panel output
    Y2, G2 = 129.54, 147.32
    s.text('PANEL POWER OUTPUT', 25.4, 106.68, 2.0, True)
    s.text('5 V rail to the panel through J2 (JST VH 3.96 mm, 4 pin, 10 A per pin). Wide copper on the PCB.', 25.4, 110.49)
    s.text('USB VBUS is never connected to this rail (see sheet 4).', 25.4, 113.03)
    s.text('J2 pins 1, 2 = +5V and 3, 4 = GND: same order as the panel header (GND GND 5V 5V seen from its other end).', 25.4, 115.57)
    j2 = s.sym('J2', 142.24, 129.54)
    s.w((81.28, 124.46), (81.28, Y2), j2.n(2)); s.pwr('+5V', (81.28, 124.46))
    s.w(j2.n(1), (134.62, 127.0), (134.62, Y2))
    shunt('C2', 91.44, Y2, G2); shunt('C4', 104.14, Y2, G2)
    s.w(j2.n(3), (134.62, 132.08), (134.62, 134.62), j2.n(4))
    s.w((134.62, 134.62), (134.62, G2)); s.gnd((134.62, G2))
    s.sym('TP3', 114.3, 139.7); s.w((114.3, 139.7), (114.3, G2)); s.gnd((114.3, G2))
    s.flag((121.92, 139.7)); s.w((121.92, 139.7), (121.92, G2)); s.gnd((121.92, G2))
    return s


# ---------------------------------------------------------------- mcu
def mcu():
    s = new('mcu', 'MCU, clock, reset, boot, SWD, buttons and LED', 3)
    u = s.sym('U1', 147.32, 101.6)
    s.text('STM32F411CEU6: pin functions checked against DS10314 Rev 8 (see docs/pinmap.md)', 25.4, 22.86, 2.0, True)
    # 3V3 and decoupling
    RY = 48.26
    s.w((71.12, RY), (149.86, RY)); s.pwr('+3V3', (71.12, RY))
    for n in (1, 24, 36, 48):
        s.w(u.n(n), (u.n(n)[0], RY))
    for ref, x in (('C10', 78.74), ('C12', 91.44), ('C13', 104.14), ('C14', 116.84), ('C15', 129.54)):
        s.gnd(s.two(ref, (x, RY), 'D'))
    # VDDA
    AY = 45.72
    s.w(u.n(9), (152.4, AY), (180.34, AY))
    s.flag((154.94, AY))
    s.label('VDDA', (162.56, AY))
    for ref, x in (('C16', 160.02), ('C11', 172.72)):
        s.gnd(s.two(ref, (x, AY), 'D'))
    e = s.two('FB1', (180.34, AY), 'R')
    s.w(e, (193.04, AY)); s.pwr('+3V3', (193.04, AY))
    # ground
    s.w(u.n(23), (147.32, 147.32)); s.w(u.n(8), (149.86, 144.78), (147.32, 144.78)); s.gnd((147.32, 147.32))
    # port A side
    HX = 180.34
    for pin, name, shape in (('PA0', 'HUB_B2', 'output'), ('PA1', 'HUB_G2', 'output'), ('PA2', 'HUB_R2', 'output'),
                             ('PA3', 'HUB_B1', 'output'), ('PA4', 'HUB_G1', 'output'), ('PA5', 'HUB_R1', 'output'),
                             ('PA7', 'HUB_CLK', 'output'), ('PA9', 'VBUS_SENSE', 'input'),
                             ('PA11', 'USB_DM', 'bidirectional'), ('PA12', 'USB_DP', 'bidirectional')):
        p = u.p(pin)
        s.w(p, (HX, p[1])); s.hl(name, (HX, p[1]), shape, 'R')
    for pin in ('PA6', 'PA8', 'PA10', 'PB10', 'PC13', 'PC14', 'PC15', 'PB9'):
        s.nc(u.p(pin))
    # SWD header
    p1 = s.sym('P1', 223.52, 104.14)
    s.w(u.p('PA13'), p1.n(4)); s.label('SWDIO', (185.42, 99.06))
    s.w(u.p('PA14'), p1.n(2)); s.label('SWCLK', (185.42, 101.6))
    s.w(p1.n(7), (210.82, 106.68), (210.82, 109.22), p1.n(8))
    s.w((210.82, 106.68), (208.28, 106.68)); s.pwr('+3V3', (208.28, 106.68), 'L')
    s.w(p1.n(5), (210.82, 114.3), (210.82, 116.84), p1.n(6))
    s.w((210.82, 116.84), (210.82, 121.92)); s.gnd((210.82, 121.92))
    s.text('P1 pinout matches the existing programming cable:', 198.12, 137.16)
    s.text('1 NRST  2 SWCLK  3 NC  4 SWDIO  5 GND', 198.12, 139.7)
    s.text('6 GND  7 3V3  8 3V3  9 NC  10 NC', 198.12, 142.24)
    # NRST
    s.w(u.p('NRST'), (124.46, 66.04), (124.46, 60.96), (30.48, 60.96), (30.48, 35.56), (208.28, 35.56),
        (208.28, 96.52), p1.n(1))
    s.label('NRST', (63.5, 60.96)); s.label('NRST', (190.5, 35.56))
    s.gnd(s.two('SW1', (38.1, 60.96), 'D', style='left'))
    s.gnd(s.two('C17', (48.26, 60.96), 'D'))
    # BOOT0
    s.w(u.p('BOOT0'), (76.2, 71.12)); s.label('BOOT0', (96.52, 71.12))
    s.gnd(s.two('R16', (81.28, 71.12), 'D'))
    e = s.two('SW2', (76.2, 71.12), 'L')
    s.w(e, (63.5, 71.12), (63.5, 68.58)); s.pwr('+3V3', (63.5, 68.58))
    # crystal
    s.w(u.p('PH0'), (101.6, 76.2))
    s.two('Y1', (109.22, 76.2), 'D')
    s.w(u.p('PH1'), (124.46, 78.74), (124.46, 83.82), (101.6, 83.82))
    e1 = s.two('C24', (101.6, 76.2), 'L', style='inline')
    e2 = s.two('C25', (101.6, 83.82), 'L', style='inline')
    s.w(e1, (93.98, 86.36)); s.gnd((93.98, 86.36))
    # port B side
    LX = 119.38
    for pin, name, shape in (('PB0', 'HUB_LAT', 'output'), ('PB1', 'HUB_OE', 'output'), ('PB4', 'HUB_D', 'output'),
                             ('PB5', 'HUB_C', 'output'), ('PB6', 'HUB_B', 'output'), ('PB7', 'HUB_A', 'output'),
                             ('PB8', 'HUB_E', 'output'), ('PB12', 'FLASH_CS', 'output'),
                             ('PB13', 'FLASH_SCK', 'output'), ('PB14', 'FLASH_MISO', 'input'),
                             ('PB15', 'FLASH_MOSI', 'output')):
        p = u.p(pin)
        s.w(p, (LX, p[1])); s.hl(name, (LX, p[1]), shape, 'L')
    # BOOT1
    s.w(u.p('PB2'), (101.6, 99.06))
    e = s.two('R17', (101.6, 99.06), 'L', style='inline')
    s.w(e, (91.44, 99.06)); s.gnd((91.44, 99.06), 'L')
    s.text('BOOT1 low', 76.2, 99.695, 1.27)
    # status LED
    s.w(u.p('PB3'), (104.14, 101.6), (104.14, 116.84), (96.52, 116.84))
    e = s.two('R27', (96.52, 116.84), 'L')
    e = s.two('D2', e, 'L', start='2')
    s.w(e, (76.2, 116.84), (76.2, 119.38)); s.gnd((76.2, 119.38))
    # user button
    s.w(u.p('PA15'), (172.72, 104.14), (172.72, 121.92), (182.88, 121.92))
    s.gnd(s.two('C22', (177.8, 121.92), 'D'))
    e = s.two('SW3', (182.88, 121.92), 'R')
    s.w(e, (198.12, 121.92), (198.12, 124.46)); s.gnd((198.12, 124.46))
    # VCAP
    s.w(u.p('VCAP1'), (121.92, 134.62))
    s.gnd(s.two('C9', (121.92, 134.62), 'D'))
    s.text('PA0-PA5: RGB data, one byte per pixel by TIM1 + DMA2.  PA7: TIM1_CH1N pixel clock.', 25.4, 165.1)
    s.text('PB0: LAT (TIM3_CH3).  PB1: OE (TIM3_CH4).  PB4-PB8: row address D C B A E.  PB3: status LED.  PA15: user button.', 25.4, 167.64)
    s.text('SW2 held at reset starts the USB DFU bootloader.', 25.4, 170.18)
    return s


# ---------------------------------------------------------------- usb + flash
def usb():
    s = new('usb_storage', 'USB-C device port and SPI flash', 4)
    s.text('USB-C FULL-SPEED DEVICE PORT (data only)', 25.4, 43.18, 2.0, True)
    s.text('VBUS feeds only the sense divider and the ESD clamp. It does not power the board.', 25.4, 46.99)
    j = s.sym('J4', 45.72, 81.28)
    VY = 66.04
    u6 = s.sym('U6', 106.68, 83.82)
    # ground and shield
    s.w(j.p('SHIELD'), (38.1, 106.68), (45.72, 106.68))
    s.w(j.p('GND'), (45.72, 109.22)); s.gnd((45.72, 109.22))
    s.nc(j.p('SBU1')); s.nc(j.p('SBU2'))
    # CC pull-downs
    e1 = s.two('R24', (68.58, 71.12), 'R', style='inline')
    e2 = s.two('R25', (68.58, 73.66), 'R', style='inline')
    s.w(j.p('CC1'), (68.58, 71.12)); s.w(j.p('CC2'), (68.58, 73.66))
    s.w(e1, (86.36, 71.12), (86.36, 73.66), e2)
    s.w((86.36, 73.66), (88.9, 73.66)); s.gnd((88.9, 73.66), 'R')
    # data pairs: both sides of the connector tied, then through U6
    s.w(j.n('A7'), (66.04, 78.74), (66.04, 81.28), j.n('B7'))
    s.w((66.04, 81.28), (96.52, 81.28), (96.52, 83.82), u6.n(1))
    s.w(j.n('A6'), (66.04, 83.82), (66.04, 86.36), j.n('B6'))
    s.w((66.04, 86.36), u6.n(3))
    s.label('D-', (76.2, 81.28)); s.label('D+', (76.2, 86.36))
    s.w(u6.n(6), (139.7, 83.82)); s.hl('USB_DM', (139.7, 83.82), 'bidirectional', 'R')
    s.w(u6.n(4), (139.7, 86.36)); s.hl('USB_DP', (139.7, 86.36), 'bidirectional', 'R')
    s.w(u6.n(2), (106.68, 93.98)); s.gnd((106.68, 93.98))
    # VBUS
    s.w(j.p('VBUS'), (165.1, VY))
    s.label('VBUS', (71.12, VY))
    s.w(u6.n(5), (106.68, VY))
    s.gnd(s.two('C21', (116.84, VY), 'D'))
    e = s.two('R21', (165.1, VY), 'D')
    s.w(e, (165.1, 78.74))
    e = s.two('R23', (165.1, 78.74), 'D')
    s.w(e, (165.1, 88.9)); s.gnd((165.1, 88.9))
    s.w((165.1, 76.2), (180.34, 76.2)); s.hl('VBUS_SENSE', (180.34, 76.2), 'output', 'R')
    s.text('3.0 V at 5 V VBUS. Read as a plain GPIO input.', 149.86, 96.52, 1.27)
    # flash
    s.text('SPI FLASH, 128 Mbit (photo storage) on SPI2', 139.7, 109.22, 2.0, True)
    u2 = s.sym('U2', 203.2, 137.16)
    FX = 152.4
    for num_, name, shape in ((1, 'FLASH_CS', 'input'), (6, 'FLASH_SCK', 'input'), (5, 'FLASH_MOSI', 'input'),
                              (2, 'FLASH_MISO', 'output')):
        p = u2.n(num_)
        s.w((FX, p[1]), p); s.hl(name, (FX, p[1]), shape, 'L')
    e = s.two('R18', (170.18, 129.54), 'U')
    s.pwr('+3V3', e)
    e1 = s.two('R19', (187.96, 139.7), 'L', style='inline')
    e2 = s.two('R20', (187.96, 142.24), 'L', style='inline')
    s.w(u2.n(3), (187.96, 139.7)); s.w(u2.n(7), (187.96, 142.24))
    s.w(e1, (175.26, 139.7), (175.26, 142.24), e2)
    s.w((175.26, 139.7), (172.72, 139.7)); s.pwr('+3V3', (172.72, 139.7), 'L')
    s.w(u2.n(8), (203.2, 119.38)); s.pwr('+3V3', (203.2, 119.38))
    s.w((203.2, 121.92), (220.98, 121.92))
    s.gnd(s.two('C18', (220.98, 121.92), 'D'))
    s.w(u2.n(4), (203.2, 152.4)); s.gnd((203.2, 152.4))
    return s


# ---------------------------------------------------------------- hub75
def hub75():
    s = new('hub75', 'HUB75 level shifters and panel header', 5)
    s.text('3.3 V TO 5 V LEVEL SHIFTERS, DIRECTION FIXED A TO B', 25.4, 22.86, 2.0, True)
    s.text('R15 holds OE high while the MCU is in reset, so the panel stays dark.', 25.4, 26.67)
    s.text('Signals are in the order they reach the header on the PCB, so the bundle needs no crossings.', 25.4, 29.21)
    IX, RX = 71.12, 134.62
    u4 = s.sym('U4', 106.68, 66.04)
    u3 = s.sym('U3', 106.68, 132.08)
    j3 = s.sym('J3', 223.52, 73.66)
    top = [('HUB_OE', 'OE', 15, 'R9'), ('HUB_LAT', 'LAT', 14, 'R10'), ('HUB_CLK', 'CLK', 13, 'R11'),
           ('HUB_R1', 'R1', 1, 'R12'), ('HUB_G1', 'G1', 2, 'R13'), ('HUB_B1', 'B1', 3, 'R14')]
    bot = [('HUB_R2', 'R2', 5, 'R1'), ('HUB_G2', 'G2', 6, 'R2'), ('HUB_B2', 'B2', 7, 'R3'), ('HUB_E', 'E', 8, 'R4'),
           ('HUB_A', 'A', 9, 'R5'), ('HUB_B', 'B', 10, 'R6'), ('HUB_C', 'C', 11, 'R7'), ('HUB_D', 'D', 12, 'R8')]
    for i, (net, sig, jpin, rref) in enumerate(top):
        a = u4.p('A%d' % (i + 1)); b = u4.p('B%d' % (i + 1))
        s.w((IX, a[1]), a); s.hl(net, (IX, a[1]), 'input', 'L')
        s.w(b, (RX, b[1]))
        e = s.two(rref, (RX, b[1]), 'R', style='inline')
        s.w(e, j3.n(jpin))
        s.label(sig + '_5V', (149.86, b[1]))
    for i, (net, sig, jpin, rref) in enumerate(bot):
        a = u3.p('A%d' % (i + 1)); b = u3.p('B%d' % (i + 1))
        s.w((IX, a[1]), a); s.hl(net, (IX, a[1]), 'input', 'L')
        s.w(b, (RX, b[1]))
        e = s.two(rref, (RX, b[1]), 'R', style='inline')
        d = j3.n(jpin)
        x = 172.72 + 2.54 * i
        s.w(e, (x, b[1]), (x, d[1]), d)
        s.label(sig + '_5V', (149.86, b[1]))
    # OE pull-up
    oe = u4.p('A1')
    e = s.two('R15', (83.82, oe[1]), 'U', style='left')
    s.pwr('+3V3', e)
    # spare channels of U4
    a7, a8 = u4.p('A7'), u4.p('A8')
    s.w(a7, (88.9, a7[1]), (88.9, a8[1]), a8)
    s.w((88.9, a8[1]), (86.36, a8[1])); s.gnd((86.36, a8[1]), 'L')
    s.nc(u4.p('B7')); s.nc(u4.p('B8'))
    for u, vy in ((u4, 38.1), (u3, 104.14)):
        d = u.p('DIR'); o = u.p('~{OE}')
        s.w(d, (88.9, d[1])); s.pwr('+5V', (88.9, d[1]), 'L')
        s.w(o, (88.9, o[1])); s.gnd((88.9, o[1]), 'L')
        v = u.p('VCC'); gp = u.p('GND')
        s.w(v, (106.68, vy), (132.08, vy)); s.pwr('+5V', (106.68, vy))
        s.w(gp, (106.68, gp[1] + 2.54)); s.gnd((106.68, gp[1] + 2.54))
    for ref, x, vy in (('C19', 119.38, 38.1), ('C6', 132.08, 38.1), ('C20', 119.38, 104.14), ('C7', 132.08, 104.14)):
        s.gnd(s.two(ref, (x, vy), 'D'))
    # header grounds
    g4, g16 = j3.n(4), j3.n(16)
    s.w(g4, (213.36, g4[1]), (213.36, g16[1]), g16)
    s.w((213.36, g16[1]), (213.36, 99.06)); s.gnd((213.36, 99.06))
    s.text('J3 physical pinout (2x8, 2.54 mm, shrouded):', 198.12, 114.3)
    s.text(' 1 R1    2 G1      3 B1    4 GND', 198.12, 116.84)
    s.text(' 5 R2    6 G2      7 B2    8 E', 198.12, 119.38)
    s.text(' 9 A    10 B      11 C    12 D', 198.12, 121.92)
    s.text('13 CLK  14 LAT    15 OE   16 GND', 198.12, 124.46)
    s.text('Verified against Waveshare RGB-Matrix-P2-64x64.', 198.12, 128.27)
    s.text('U4 channels 7 and 8 are spare: inputs grounded.', 25.4, 86.36)
    return s


# ---------------------------------------------------------------- root
IFACE_R = [('HUB_OE', 'output'), ('HUB_LAT', 'output'), ('HUB_CLK', 'output'), ('HUB_R1', 'output'),
           ('HUB_G1', 'output'), ('HUB_B1', 'output'), ('HUB_R2', 'output'), ('HUB_G2', 'output'),
           ('HUB_B2', 'output'), ('HUB_E', 'output'), ('HUB_A', 'output'), ('HUB_B', 'output'),
           ('HUB_C', 'output'), ('HUB_D', 'output')]
IFACE_L = [('USB_DP', 'bidirectional'), ('USB_DM', 'bidirectional'), ('VBUS_SENSE', 'input'),
           ('FLASH_CS', 'output'), ('FLASH_SCK', 'output'), ('FLASH_MOSI', 'output'), ('FLASH_MISO', 'input')]
FLIP = {'input': 'output', 'output': 'input', 'bidirectional': 'bidirectional'}


def sheet_sym(key, name, page, x, y, w, h, pins):
    t = ['sheet', ['at', num(x), num(y)], ['size', num(w), num(h)], ['exclude_from_sim', 'no'], ['in_bom', 'yes'],
         ['on_board', 'yes'], ['dnp', 'no'],
         ['stroke', ['width', '0.1524'], ['type', 'solid']], ['fill', ['color', '0', '0', '0', '0.0']],
         ['uuid', SHEET_UUID[key]],
         ['property', Q('Sheetname'), Q(name), ['at', num(x), num(y - 0.7), '0'], effects(justify='left bottom')],
         ['property', Q('Sheetfile'), Q(key + '.kicad_sch'), ['at', num(x), num(y + h + 0.6), '0'],
          effects(justify='left top')]]
    for pname, shape, px, py, side in pins:
        t.append(['pin', Q(pname), shape, ['at', num(px), num(py), '0' if side == 'R' else '180'],
                  ['uuid', uid('sheetpin', key, pname)], effects(justify='right' if side == 'R' else 'left')])
    t.append(['instances', ['project', Q(PROJECT), ['path', Q('/' + ROOT_UUID), ['page', Q(str(page))]]]])
    return t


def root():
    s = new('root', 'led_matrix_driver: top level', 1)
    s.text('led_matrix_driver', 25.4, 27.94, 4.0, True)
    s.text('STM32F411 driver for one 64x64 P2 HUB75 RGB LED panel. Photos are uploaded over USB and kept in SPI flash.',
           25.4, 34.29)
    s.text('Power is distributed by the +5V, +3V3 and GND symbols on every sheet.', 25.4, 38.1)
    MX, MY, MW = 119.38, 60.96, 50.8
    HY0 = 68.58
    pins_m, pins_h, pins_u = [], [], []
    for i, (n, shape) in enumerate(IFACE_R):
        y = HY0 + 2.54 * i
        pins_m.append((n, shape, MX + MW, y, 'R'))
        pins_h.append((n, FLIP[shape], 208.28, y, 'L'))
        s.w((MX + MW, y), (208.28, y))
    for i, (n, shape) in enumerate(IFACE_L):
        y = HY0 + 2.54 * i
        pins_m.append((n, shape, MX, y, 'L'))
        pins_u.append((n, FLIP[shape], 81.28, y, 'R'))
        s.w((81.28, y), (MX, y))
    s.items.append(sheet_sym('mcu', 'MCU', 3, MX, MY, MW, 48.26, pins_m))
    s.items.append(sheet_sym('hub75', 'HUB75 Interface', 5, 208.28, MY, 45.72, 48.26, pins_h))
    s.items.append(sheet_sym('usb_storage', 'USB and Flash', 4, 35.56, MY, 45.72, 30.48, pins_u))
    s.items.append(sheet_sym('power', 'Power', 2, 35.56, 119.38, 45.72, 20.32, []))
    s.text('5 V jack in, fuse, reverse protection,', 38.1, 127.0, 1.27)
    s.text('3.3 V regulator, panel power out.', 38.1, 129.54, 1.27)
    s.text('MOUNTING HOLES (M3, not plated to a net)', 119.38, 121.92, 1.5, True)
    for i in range(4):
        s.sym('H%d' % (i + 1), 124.46 + 15.24 * i, 132.08)
    return s


def main():
    customlib.write_library(os.path.join(OUT, PROJECT + '.kicad_sym'))
    open(os.path.join(OUT, 'sym-lib-table'), 'w').write(
        '(sym_lib_table\n  (version 7)\n  (lib (name "%s")(type "KiCad")(uri "${KIPRJMOD}/%s.kicad_sym")'
        '(options "")(descr "Project symbols"))\n)\n' % (LIB, PROJECT))
    sheets = {'power': power(), 'mcu': mcu(), 'usb_storage': usb(), 'hub75': hub75()}
    for k, s in sheets.items():
        s.save(OUT)
    r = root()
    inst = ['sheet_instances', ['path', Q('/'), ['page', Q('1')]]]
    r.save(OUT, inst)
    used = set()
    for s in list(sheets.values()) + [r]:
        used |= {k for k in s.comps if not k.startswith('#')}
    missing = sorted(set(PARTS) - used)
    print('placed', len(used), 'parts; missing:', missing)


if __name__ == '__main__':
    main()
