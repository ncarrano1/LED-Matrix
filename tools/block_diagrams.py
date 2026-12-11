#!/usr/bin/env python3
"""Draw the hardware and firmware block diagrams as SVG.

    python3 tools/block_diagrams.py

writes docs/img/hardware_block.svg and docs/img/firmware_block.svg. Standard library only.

The part references and pins are those of docs/bom.md and docs/pinmap.md, and the firmware blocks are the
files in firmware/. If either changes, change it here and run this again.
"""
import colorsys
import os
import sys
from xml.sax.saxutils import escape

FONT = 'Helvetica, Arial, sans-serif'
INK, MUTED = '#1f2328', '#59636e'
RED, ORANGE, BLUE, GREY, GREEN, AMBER = '#cf222e', '#bc4c00', '#0969da', '#6e7781', '#1a7f37', '#9a6700'
STYLE = {                       # fill, outline
    'part':   ('#ffffff', '#8c959f'),
    'power':  ('#ffebe9', RED),
    'reg':    ('#fff1e5', ORANGE),
    'logic':  ('#ddf4ff', BLUE),
    'ext':    ('#eaeef2', GREY),
    'app':    ('#ddf4ff', BLUE),
    'fx':     ('#dafbe1', GREEN),
    'driver': ('#fff8c5', AMBER),
    'note':   ('#ffffff', '#afb8c1'),
    'dark':   ('#24292f', '#24292f'),
}


def tw(s, size, bold=False):
    """Roughly how wide a string is in Helvetica, to catch text that will not fit its box."""
    w = 0.0
    for ch in s:
        if ch in " .,:;'|!ijl": w += 0.28
        elif ch in 'ftrI()-/[]': w += 0.34
        elif ch in 'mwMW': w += 0.86
        elif ch.isupper() or ch in '&%': w += 0.68
        else: w += 0.556
    return w * size * (1.05 if bold else 1.0)


class Svg:
    def __init__(self, w, h, title):
        self.w, self.h, self.out, self.tight = w, h, [], []
        self.rect(0.75, 0.75, w - 1.5, h - 1.5, '#ffffff', '#d0d7de', rx=10, sw=1.5)
        self.text(20, 31, title, 16, bold=True, anchor='start')

    def rect(self, x, y, w, h, fill, stroke, rx=7, sw=1.3, dash=None):
        d = f' stroke-dasharray="{dash}"' if dash else ''
        self.out.append(f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" rx="{rx:g}" fill="{fill}" stroke="{stroke}" stroke-width="{sw:g}"{d}/>')

    def text(self, x, y, t, size=12.5, bold=False, fill=INK, anchor='middle'):
        """`t` is a string, or a list of (string, bold, colour) runs set one after another."""
        runs = [(t, bold, fill)] if isinstance(t, str) else t
        body = ''.join(f'<tspan font-weight="{700 if b else 400}" fill="{c}">{escape(s)}</tspan>' for s, b, c in runs)
        self.out.append(f'<text x="{x:g}" y="{y:g}" font-size="{size:g}" text-anchor="{anchor}" xml:space="preserve">{body}</text>')

    def box(self, x0, y0, x1, y1, style, title=None, lines=(), sub=None, tsize=14, lsize=12, ink=INK, sw=1.3, dash=None):
        fill, stroke = STYLE[style]
        self.rect(x0, y0, x1 - x0, y1 - y0, fill, stroke, sw=sw, dash=dash)
        rows = ([(title, tsize, True, ink)] if title else []) + ([(sub, 11, False, MUTED)] if sub else []) + [(l, lsize, False, ink) for l in lines]
        y = (y0 + y1) / 2 - sum(r[1] * 1.36 for r in rows) / 2
        for s, size, bold, colour in rows:
            if tw(s, size, bold) > x1 - x0 - 10: self.tight.append(s)
            self.text((x0 + x1) / 2, y + size * 1.36 / 2 + size * 0.35, s, size, bold, colour)
            y += size * 1.36

    def arrow(self, pts, colour, width=1.8, head=True, tail=False, dash=None):
        pts = [list(p) for p in pts]
        hl, hw = 5.5 + 2.2 * width, 2.6 + 1.3 * width
        heads = []

        def cut(a, b):          # put an arrowhead at b, pointing away from a, and end the line inside it
            dx, dy = b[0] - a[0], b[1] - a[1]
            n = (dx * dx + dy * dy) ** 0.5
            ux, uy = dx / n, dy / n
            bx, by = b[0] - ux * hl, b[1] - uy * hl
            heads.append(f'{b[0]:.1f},{b[1]:.1f} {bx - uy * hw:.1f},{by + ux * hw:.1f} {bx + uy * hw:.1f},{by - ux * hw:.1f}')
            b[0], b[1] = b[0] - ux * hl * 0.9, b[1] - uy * hl * 0.9

        if head: cut(pts[-2], pts[-1])
        if tail: cut(pts[1], pts[0])
        d = f' stroke-dasharray="{dash}"' if dash else ''
        p = ' '.join(f'{x:.1f},{y:.1f}' for x, y in pts)
        self.out.append(f'<polyline points="{p}" fill="none" stroke="{colour}" stroke-width="{width:g}" stroke-linejoin="round"{d}/>')
        for h in heads: self.out.append(f'<polygon points="{h}" fill="{colour}"/>')

    def save(self, path):
        with open(path, 'w') as f:
            f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" width="{self.w}" height="{self.h}" font-family="{FONT}">\n')
            f.write('\n'.join(self.out) + '\n</svg>\n')
        for s in self.tight: print(f'{os.path.basename(path)}: text may not fit its box: {s!r}', file=sys.stderr)


def hardware():
    d = Svg(1200, 770, 'LED matrix driver: hardware block diagram')
    P, R3, BUS, SIG = 3.5, 2.5, 3.0, 1.8            # line widths: 5 V, 3.3 V, the 14 panel signals, other signals

    d.rect(165, 50, 850, 665, '#f6f8fa', '#afb8c1', rx=12, sw=1.5)
    d.text(182, 74, [('Driver board, rev 0.1', True, INK), ('   90 × 60 mm, 2 layers, assembled by JLCPCB', False, MUTED)], 13, anchor='start')

    # ---- outside the board, on the left
    d.box(15, 85, 150, 155, 'ext', '5 V DC supply', ['4 A, center positive'], lsize=11.5)
    d.box(15, 315, 150, 375, 'ext', 'Mac', ['uploads and', 'firmware updates'], lsize=11.5)
    d.box(15, 495, 150, 555, 'ext', 'ST-LINK', ['SWD debugger,', 'optional'], lsize=11.5)

    # ---- power: jack, fuse, reverse-polarity MOSFET, the 5 V rail, and out to the panel
    d.box(185, 90, 275, 150, 'power', 'J1', ['DC jack'])
    d.box(300, 90, 400, 150, 'power', 'F1', ['PTC fuse, 5 A'])
    d.box(425, 90, 545, 150, 'power', 'Q1', ['P-MOSFET against', 'reverse polarity'], lsize=11.5)
    d.box(580, 90, 850, 150, 'power', '+5 V rail', ['bulk: 2 × 470 µF + 2 × 22 µF (C1 to C4)'])
    d.box(910, 90, 1000, 150, 'power', 'J2', ['JST VH, 4P'])
    for a, b in ((150, 185), (275, 300), (400, 425), (545, 580), (850, 910), (1000, 1045)):
        d.arrow([(a, 120), (b, 120)], RED, P)
    d.box(540, 200, 700, 255, 'reg', 'U5 AMS1117-3.3', ['regulator: 5 V to 3.3 V'], lsize=11.5)
    d.arrow([(620, 150), (620, 200)], RED, R3)
    d.arrow([(620, 255), (620, 305)], ORANGE, R3)
    d.text(630, 285, '3.3 V: MCU, flash', 11.5, fill=ORANGE, anchor='start')
    d.arrow([(790, 150), (790, 320)], RED, R3)
    d.text(800, 242, '5 V', 11.5, fill=RED, anchor='start')

    # ---- the microcontroller
    d.rect(450, 305, 240, 250, *STYLE['logic'], sw=2.2)
    for y, s in ((442, 'U1'), (462, 'STM32F411CEU6')): d.text(575, y, s, 15, bold=True)
    d.text(575, 482, 'Cortex-M4F at 96 MHz')
    d.text(575, 499, '512 KB flash, 128 KB RAM')
    for y, s in ((349, 'USB FS'), (414, 'PA9'), (529, 'SWD')): d.text(459, y, s, 11, fill=MUTED, anchor='start')
    d.text(681, 366, 'GPIO, TIM1,', 11, fill=MUTED, anchor='end')
    d.text(681, 380, 'TIM3, DMA2', 11, fill=MUTED, anchor='end')

    # ---- USB: data through the ESD part; VBUS only looked at
    d.box(185, 315, 275, 435, 'part', 'J4', ['USB-C', '', 'CC: 2 × 5.1 kΩ'], lsize=11)
    d.box(300, 320, 400, 370, 'part', 'U6', ['ESD: USBLC6-2'], lsize=11.5)
    d.box(300, 385, 400, 435, 'part', 'R21, R23', ['divider to 3 V'], tsize=13, lsize=11.5)
    d.arrow([(150, 345), (185, 345)], BLUE, SIG, tail=True)
    d.arrow([(275, 345), (300, 345)], BLUE, SIG, head=False)
    d.arrow([(400, 345), (450, 345)], BLUE, SIG, tail=True)
    d.text(425, 337, 'D+ D−', 11, fill=BLUE)
    d.arrow([(275, 410), (300, 410)], GREY, 1.5, head=False, dash='4 3')
    d.arrow([(400, 410), (450, 410)], GREY, 1.5, dash='4 3')
    d.text(425, 402, 'VBUS', 11, fill=GREY)
    d.text(185, 455, 'VBUS is only sensed: USB never', 11.5, fill=MUTED, anchor='start')
    d.text(185, 470, 'powers or feeds the 5 V rail.', 11.5, fill=MUTED, anchor='start')

    # ---- debug
    d.box(185, 495, 275, 555, 'part', 'P1', ['SWD header', '1.27 mm'], lsize=11.5)
    d.arrow([(150, 525), (185, 525)], BLUE, SIG, tail=True)
    d.arrow([(275, 525), (450, 525)], BLUE, SIG, tail=True)
    d.text(362, 517, 'SWCLK, SWDIO, NRST', 11, fill=BLUE)

    # ---- to the panel: 14 signals through two 5 V buffers and series resistors
    d.box(735, 320, 845, 420, 'logic', 'U3, U4', ['2 × 74AHCT245', 'level shifters:', '3.3 V in, 5 V out'], lsize=11.5)
    d.box(860, 320, 928, 420, 'part', 'R1–R14', ['33 Ω', 'in series'], tsize=13, lsize=11.5)
    d.box(942, 320, 1000, 420, 'part', 'J3', ['HUB75', 'header', '2 × 8'], lsize=11.5)
    d.arrow([(690, 370), (735, 370)], BLUE, BUS)
    d.text(710, 360, '14', 11, fill=BLUE)
    d.arrow([(845, 370), (860, 370)], BLUE, BUS, head=False)
    d.arrow([(928, 370), (942, 370)], BLUE, BUS, head=False)
    d.arrow([(1000, 370), (1045, 370)], BLUE, BUS)
    d.rect(735, 438, 265, 122, '#ffffff', '#afb8c1', dash='4 3')
    d.text(746, 458, 'The 14 panel signals', 12, bold=True, anchor='start')
    for y, name, pins in ((477, 'R1 G1 B1 R2 G2 B2', 'PA5 … PA0'), (494, 'CLK', 'PA7 (TIM1)'), (511, 'LAT', 'PB0'),
                          (528, 'OE', 'PB1 (TIM3)'), (545, 'A B C D E', 'PB7 PB6 PB5 PB4 PB8')):
        d.text(746, y, name, 11.5, bold=True, anchor='start')
        d.text(872, y, pins, 11.5, fill=MUTED, anchor='start')

    # ---- round the microcontroller
    d.box(330, 610, 430, 680, 'part', 'Y1', ['8 MHz crystal'], lsize=11.5)
    d.box(450, 610, 580, 680, 'part', 'U2 W25Q128', ['16 MB flash', 'SPI2: PB12 to PB15'], lsize=11.5)
    d.box(600, 610, 740, 680, 'part', 'SW1 to SW3', ['RESET, BOOT0,', 'USER (PA15)'], lsize=11.5)
    d.box(760, 610, 880, 680, 'part', 'D1, D2', ['power (green),', 'status (PB3)'], lsize=11.5)
    d.arrow([(380, 610), (380, 582), (475, 582), (475, 555)], BLUE, SIG)
    d.arrow([(515, 610), (515, 555)], BLUE, SIG, tail=True)
    d.arrow([(630, 610), (630, 555)], BLUE, SIG)
    d.arrow([(675, 555), (675, 582), (820, 582), (820, 610)], BLUE, SIG)

    # ---- the panel
    d.rect(1045, 70, 140, 520, *STYLE['dark'], rx=9)
    d.text(1056, 124, '5 V in', 11.5, fill='#ffffff', anchor='start')
    d.text(1056, 374, 'HUB75 in', 11.5, fill='#ffffff', anchor='start')
    d.text(1115, 202, '64 × 64', 20, bold=True, fill='#ffffff')
    d.text(1115, 224, 'RGB LED panel', 13, bold=True, fill='#ffffff')
    d.text(1115, 246, 'Waveshare P2', 11.5, fill='#d0d7de')
    d.text(1115, 262, 'HUB75, 1/32 scan', 11.5, fill='#d0d7de')
    for i in range(8):
        for j in range(8):
            r, g, b = colorsys.hsv_to_rgb(((i + j) / 16.0 + 0.02) % 1.0, 0.85, 1.0)
            d.out.append(f'<circle cx="{1066 + i * 14}" cy="{440 + j * 14}" r="4" fill="#{int(r * 255):02x}{int(g * 255):02x}{int(b * 255):02x}"/>')

    # ---- what the lines mean
    x = 20
    for colour, width, dash, label in ((RED, P, None, '5 V power'), (ORANGE, R3, None, '3.3 V'), (BLUE, BUS, None, 'signals'), (GREY, 1.5, '4 3', 'sensed only')):
        d.arrow([(x, 742), (x + 38, 742)], colour, width, head=False, dash=dash)
        d.text(x + 46, 746, label, 12, fill=MUTED, anchor='start')
        x += 60 + tw(label, 12) + 26
    d.text(1180, 746, 'Part numbers as in docs/bom.md; pins as in docs/pinmap.md', 11.5, fill=MUTED, anchor='end')
    return d


def boxc(d, col, y0, y1, *a, **k): d.box(col[0], y0, col[1], y1, *a, **k)


def firmware():
    d = Svg(1200, 880, 'LED matrix driver: firmware block diagram')
    A, B, C, D = (35, 295), (335, 595), (635, 895), (935, 1165)     # the columns: USB, storage, display, animations
    ax, bx, cx = 165, 465, 765                                       # their center lines
    SIG = 2.0

    d.rect(15, 48, 1170, 362, '#f6f8fa', '#afb8c1', rx=12, sw=1.5)
    d.text(32, 70, [('Firmware on the STM32F411', True, INK), ('   bare-metal C, no vendor libraries, plain Makefile (firmware/)', False, MUTED)], 13, anchor='start')
    d.text(32, 87, 'Also: startup.c (vector table, FPU, jump to the ROM USB loader), hw.h (registers), gamma_table.h, stm32f411ce.ld', 11.5, fill=MUTED, anchor='start')

    # ---- the application, all in main.c
    boxc(d, A, 126, 226, 'app', 'Command handler', ['upload, delete, list, show, live,', 'settings, diagnostics, update'], sub='main.c')
    boxc(d, B, 126, 226, 'app', 'Store', ['250 slots: photo, clip or animation;', 'settings; clip frames'], sub='main.c')
    boxc(d, C, 126, 226, 'app', 'Player', ['slideshow, clips, animations;', "frames timed to the panel's refresh"], sub='main.c')
    d.arrow([(A[1], 176), (B[0], 176)], BLUE, SIG)
    d.arrow([(B[1], 176), (C[0], 176)], BLUE, SIG)
    d.arrow([(ax + 40, 126), (ax + 40, 111), (cx - 40, 111), (cx - 40, 126)], BLUE, SIG)
    d.text(bx, 106, 'live frames, "show this slot"', 11, fill=BLUE)

    # ---- animations
    d.rect(D[0], 126, D[1] - D[0], 264, *STYLE['fx'])
    d.text((D[0] + D[1]) / 2, 147, 'Animations', 14, bold=True)
    for i, (name, what) in enumerate((('effects.c', 'fire, particles, life; dispatch'), ('effects_xmas.c', 'eight Christmas scenes'),
                                      ('effects_carol.c', '3D city: Scrooge, Santa'), ('effects_train.c', 'toy train under the tree'),
                                      ('effects_winter.c', 'five winter scenes'), ('effects_ski.c', "a skier's-eye run"),
                                      ('effects_antics.c', 'four bits of slapstick'), ('effects_scenes.c', 'workshop, Nativity, sax'),
                                      ('effects_draw.h, _figures.h, _fur.h', 'shared drawing helpers'))):
        y = 155 + i * 26
        d.rect(D[0] + 10, y, D[1] - D[0] - 20, 22, '#ffffff', GREEN, rx=5, sw=1)
        if len(name) > 20:
            d.text((D[0] + D[1]) / 2, y + 10, name, 9.5, bold=True)
            d.text((D[0] + D[1]) / 2, y + 19, what, 8.5, fill=MUTED)
        else:
            d.text((D[0] + D[1]) / 2, y + 15, [(name, True, INK), ('  ' + what, False, MUTED)], 10)
    d.arrow([(C[1], 176), (D[0], 176)], GREEN, SIG, tail=True)

    # ---- drivers
    boxc(d, A, 300, 390, 'driver', 'usb.c', ['USB device stack, serial port', '(CDC-ACM); 4 KB receive ring'])
    boxc(d, B, 300, 390, 'driver', 'flash.c', ['W25Q128 driver:', 'read, program, erase'])
    boxc(d, C, 300, 390, 'driver', 'display.c', ['10-bit color from bit planes;', 'scan-out by interrupt and DMA'])
    d.arrow([(ax, 226), (ax, 300)], BLUE, SIG, tail=True)
    d.text(ax + 9, 267, 'commands, replies', 11, fill=MUTED, anchor='start')
    d.arrow([(bx, 226), (bx, 300)], BLUE, SIG, tail=True)
    d.text(bx + 9, 267, 'pictures, settings', 11, fill=MUTED, anchor='start')
    d.arrow([(cx, 226), (cx, 300)], BLUE, SIG)
    d.text(cx + 9, 267, '64 × 64 RGB frame', 11, fill=MUTED, anchor='start')

    # ---- the chip's peripherals, and what is outside the chip
    d.text(35, 441, 'MCU peripherals', 11, fill=MUTED, anchor='start')
    boxc(d, A, 450, 500, 'ext', 'USB OTG FS', tsize=13)
    boxc(d, B, 450, 500, 'ext', 'SPI2', tsize=13)
    boxc(d, C, 450, 500, 'ext', 'TIM2, TIM1 + DMA2, TIM3, GPIO', tsize=13)
    d.text(35, 541, 'Outside the chip', 11, fill=MUTED, anchor='start')
    boxc(d, A, 550, 615, 'part', 'Mac', ['LED Matrix app, tools/ledmatrix.py:', 'crop, scale to 64 × 64, upload'], lsize=11.5)
    boxc(d, B, 550, 615, 'part', 'W25Q128 flash', ['16 MB: slots and clip frames'], lsize=11.5)
    d.rect(C[0], 550, C[1] - C[0], 65, *STYLE['dark'])
    d.text(cx, 579, '64 × 64 LED panel', 14, bold=True, fill='#ffffff')
    d.text(cx, 597, 'HUB75, 14 signals', 11.5, fill='#d0d7de')
    for x, both in ((ax, True), (bx, True), (cx, False)):
        d.arrow([(x, 390), (x, 450)], GREY, SIG, tail=both)
        d.arrow([(x, 500), (x, 550)], GREY, SIG, tail=both)
    d.text(ax + 9, 529, 'USB cable', 11, fill=MUTED, anchor='start')

    d.rect(D[0], 450, D[1] - D[0], 165, '#ffffff', '#afb8c1', dash='4 3')
    d.text(D[0] + 12, 472, 'What runs when', 12, bold=True, anchor='start')
    rows = (('Interrupts, most urgent first', None), ('TIM2', 'each slot of the panel scan'), ('SysTick', '1 ms clock'), ('USB', 'bytes in and out'),
            ('Main loop', None), ('', 'commands, player, animations'))
    y = 492
    for name, what in rows:
        if what is None: d.text(D[0] + 12, y, name, 11.5, fill=MUTED, anchor='start')
        else:
            d.text(D[0] + 12, y, name, 11.5, bold=True, anchor='start')
            d.text(D[0] + (66 if name else 12), y, what, 11.5, anchor='start')
        y += 19

    # ---- how one picture gets to the LEDs
    d.text(20, 662, 'The path of one picture', 14, bold=True, anchor='start')
    steps = ((20, 215, 'ext', 'Where it comes from', ['photo or clip frame: flash', 'live frame: USB', 'animation frame: drawn']),
             (245, 395, 'app', 'Frame', ['64 × 64 pixels,', '3 bytes each (sRGB)']),
             (425, 675, 'driver', 'display_prepare()', ['table: sRGB to 10-bit linear light,', 'with brightness and color balance;', 'packed as 10 bit planes, back buffer']),
             (705, 895, 'driver', 'display_present()', ['buffers swap at the start', 'of a chosen refresh']),
             (925, 1180, 'driver', 'TIM2 interrupt, every slot', ['latch, row address, OE pulse (TIM3);', 'TIM1 + DMA2 clock in the next', '64 pixels meanwhile']))
    for x0, x1, style, title, lines in steps: d.box(x0, 676, x1, 786, style, title, lines, tsize=13, lsize=11.5)
    for (_, x1, *_), (x0, *_) in zip(steps, steps[1:]): d.arrow([(x1, 731), (x0, 731)], BLUE, SIG)
    d.text(20, 812, 'Scan: 32 row pairs × 9 slots in each refresh, 144 refreshes a second. Slots 1 to 8 light bits 2 to 9 for 0.5 to 64 µs; slot 0 shares the two lowest bits over four refreshes.',
           11.5, fill=MUTED, anchor='start')
    d.text(20, 830, 'Animations: each frame is drawn in the main loop and held for 5 refreshes (28.8 frames a second); if a frame is late, the pace eases off by one refresh until it is calm again.',
           11.5, fill=MUTED, anchor='start')

    x = 20
    for style, label in (('app', 'application'), ('fx', 'animations'), ('driver', 'drivers'), ('ext', 'MCU peripherals'), ('part', 'outside the chip')):
        d.rect(x, 852, 16, 12, *STYLE[style], rx=3, sw=1)
        d.text(x + 22, 863, label, 12, fill=MUTED, anchor='start')
        x += 22 + tw(label, 12) + 24
    return d


if __name__ == '__main__':
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'img')
    hardware().save(os.path.join(out, 'hardware_block.svg'))
    firmware().save(os.path.join(out, 'firmware_block.svg'))
