"""Routing for led_matrix_driver. Run with KiCad's Python after pcb_build.py.

  pcb_route.py prep        zones, GND vias, power branches, bottom-layer links
  pcb_route.py auto [N]    autoroute the rest on the top layer only (Freerouting)
  pcb_route.py fill        refill zones and report unrouted count

The bottom layer is a ground plane. Only the short links listed in
BOTTOM_LINKS use it.
"""
import os, sys, re, subprocess, math
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pcbnew
from pcbnew import VECTOR2I, FromMM, ToMM
import placement as P

PRJ = os.path.dirname(HERE)
PCB = os.path.join(PRJ, 'led_matrix_driver.kicad_pcb')
OX, OY = P.ORIGIN
F, B = pcbnew.F_Cu, pcbnew.B_Cu
W = {'Power5V': 0.4, 'Power3V3': 0.3, 'USB': 0.2, 'Default': 0.2}


def klass(name):
    n = name.split('/')[-1]
    if n in ('+5V', 'VIN', 'VIN_F'):
        return 'Power5V'
    if n in ('+3V3', 'VDDA'):
        return 'Power3V3'
    if n in ('D+', 'D-', 'USB_DP', 'USB_DM', 'VBUS'):
        return 'USB'
    return 'Default'


class R:
    def __init__(self):
        self.b = pcbnew.LoadBoard(PCB)
        self.nets = {}
        for name, ni in self.b.GetNetsByName().items():
            self.nets[str(name)] = ni

    def net(self, short):
        if short in self.nets:
            return self.nets[short]
        m = [k for k in self.nets if k.split('/')[-1] == short]
        assert len(m) == 1, (short, m)
        return self.nets[m[0]]

    def pt(self, x, y):
        return VECTOR2I(FromMM(OX + x), FromMM(OY + y))

    def pad(self, ref, num, idx=0):
        fp = self.b.FindFootprintByReference(ref)
        ps = [p for p in fp.Pads() if p.GetNumber() == str(num)]
        p = ps[idx]
        return (round(ToMM(p.GetPosition().x) - OX, 4), round(ToMM(p.GetPosition().y) - OY, 4))

    def track(self, net, pts, width=None, layer=F):
        ni = self.net(net) if isinstance(net, str) else net
        w = width or W[klass(str(ni.GetNetname()))]
        for a, c in zip(pts, pts[1:]):
            if a == c:
                continue
            t = pcbnew.PCB_TRACK(self.b)
            t.SetStart(self.pt(*a)); t.SetEnd(self.pt(*c)); t.SetWidth(FromMM(w)); t.SetLayer(layer); t.SetNet(ni)
            self.b.Add(t)

    def path(self, net, pts, ch=0.35, width=None, layer=F):
        """Track through pts with 45-degree chamfers at right-angle corners."""
        out = [pts[0]]
        for i in range(1, len(pts) - 1):
            a, b_, c = pts[i - 1], pts[i], pts[i + 1]
            d1 = (b_[0] - a[0], b_[1] - a[1]); d2 = (c[0] - b_[0], c[1] - b_[1])
            l1, l2 = math.hypot(*d1), math.hypot(*d2)
            if l1 > 2 * ch and l2 > 2 * ch and abs(d1[0] * d2[0] + d1[1] * d2[1]) < 1e-6:
                out.append((b_[0] - d1[0] / l1 * ch, b_[1] - d1[1] / l1 * ch))
                out.append((b_[0] + d2[0] / l2 * ch, b_[1] + d2[1] / l2 * ch))
            else:
                out.append(b_)
        out.append(pts[-1])
        self.track(net, out, width, layer)

    def via(self, net, x, y, dia=0.6, drill=0.3):
        ni = self.net(net) if isinstance(net, str) else net
        v = pcbnew.PCB_VIA(self.b)
        v.SetPosition(self.pt(x, y))
        try:
            v.SetWidth(pcbnew.F_Cu, FromMM(dia))
        except TypeError:
            v.SetWidth(FromMM(dia))
        v.SetDrill(FromMM(drill)); v.SetLayerPair(F, B); v.SetNet(ni)
        self.b.Add(v)
        return (x, y)

    def zone(self, net, layer, poly, clearance=0.3, prio=0, name=''):
        z = pcbnew.ZONE(self.b)
        z.SetLayer(layer); z.SetNet(self.net(net))
        o = z.Outline(); o.NewOutline()
        for x, y in poly:
            o.Append(FromMM(OX + x), FromMM(OY + y))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)       # solid, no thermal reliefs
        z.SetLocalClearance(FromMM(clearance)); z.SetMinThickness(FromMM(0.25))
        z.SetAssignedPriority(prio); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        z.SetZoneName(name)
        self.b.Add(z)
        return z

    def fill(self):
        pcbnew.ZONE_FILLER(self.b).Fill(self.b.Zones())

    def save(self):
        pcbnew.SaveBoard(PCB, self.b)

    def unrouted(self):
        self.b.BuildConnectivity()
        return self.b.GetConnectivity().GetUnconnectedCount(True)


# ---------------------------------------------------------------- prep
def zones(r):
    w, h = P.BOARD_W, P.BOARD_H
    r.zone('GND', B, [(0, 0), (w, 0), (w, h), (0, h)], clearance=0.25, name='GND plane')
    # 5 V input strip on the top layer
    r.zone('VIN', F, [(14.3, 11.9), (20.5, 11.9), (20.5, 5.7), (26.1, 5.7), (26.1, 11.6), (23.0, 14.7),
                      (21.5, 14.7), (21.5, 15.2), (14.3, 15.2)], prio=2, name='VIN')
    r.zone('VIN_F', F, [(30.9, 5.7), (37.6, 5.7), (37.6, 10.3), (33.0, 11.3), (30.9, 11.3)], prio=2, name='VIN_F')
    r.zone('+5V', F, [(40.4, 6.8), (43.0, 6.8), (43.0, 1.2), (73.4, 1.2), (73.4, 7.7), (64.9, 7.7), (64.9, 6.1),
                      (47.6, 6.1), (47.6, 8.6), (45.2, 8.6), (45.2, 10.6), (40.4, 10.6)], prio=2, name='+5V rail')


def gnd_vias(r, done):
    """One via beside every top-side GND pad that is not already tied to the plane."""
    b = r.b
    mm = ToMM
    obstacles = []      # (x1,y1,x2,y2) of every pad
    for fp in b.GetFootprints():
        for p in fp.Pads():
            bb = p.GetBoundingBox()
            obstacles.append((mm(bb.GetLeft()) - OX, mm(bb.GetTop()) - OY, mm(bb.GetRight()) - OX, mm(bb.GetBottom()) - OY, p))
    vias = [(mm(t.GetPosition().x) - OX, mm(t.GetPosition().y) - OY) for t in b.GetTracks() if t.GetClass() == 'PCB_VIA']
    segs = [((mm(t.GetStart().x) - OX, mm(t.GetStart().y) - OY), (mm(t.GetEnd().x) - OX, mm(t.GetEnd().y) - OY),
             mm(t.GetWidth()), t.GetNetname()) for t in b.GetTracks() if t.GetClass() == 'PCB_TRACK']

    def seg_dist(px, py, a, c):
        vx, vy = c[0] - a[0], c[1] - a[1]
        L2 = vx * vx + vy * vy
        u = 0 if L2 == 0 else max(0, min(1, ((px - a[0]) * vx + (py - a[1]) * vy) / L2))
        return math.hypot(px - a[0] - u * vx, py - a[1] - u * vy)
    keep = list(KEEPOUT)
    placed = 0
    failed = []
    for fp in sorted(b.GetFootprints(), key=lambda f: f.GetReference()):
        ref = fp.GetReference()
        c = fp.GetPosition(); cx, cy = mm(c.x) - OX, mm(c.y) - OY
        for p in fp.Pads():
            if p.GetNetname().split('/')[-1] != 'GND' or p.GetDrillSize().x > 0:
                continue
            if (ref, p.GetNumber()) in done or (ref, '*') in done:
                continue
            bb = p.GetBoundingBox()
            l, t, rt, bt = mm(bb.GetLeft()) - OX, mm(bb.GetTop()) - OY, mm(bb.GetRight()) - OX, mm(bb.GetBottom()) - OY
            px, py = (l + rt) / 2, (t + bt) / 2
            hw, hh = (rt - l) / 2, (bt - t) / 2
            dx, dy = px - cx, py - cy
            if abs(dx) >= abs(dy):
                dirs = [(math.copysign(1, dx) if dx else 1, 0), (0, 1), (0, -1), (-math.copysign(1, dx) if dx else -1, 0)]
            else:
                dirs = [(0, math.copysign(1, dy)), (1, 0), (-1, 0), (0, -math.copysign(1, dy))]
            ok = None
            for extra in (0.0, 0.4, 0.8):
                for ux, uy in dirs:
                    d = (hw if ux else hh) + 0.55 + extra
                    vx, vy = px + ux * d, py + uy * d
                    if not (1.0 < vx < P.BOARD_W - 1.0 and 1.0 < vy < P.BOARD_H - 1.0):
                        continue
                    if any(k[0] < vx < k[2] and k[1] < vy < k[3] for k in keep):
                        continue
                    bad = False
                    for o in obstacles:
                        if o[4] is p:
                            continue
                        same = o[4].GetNetname() == p.GetNetname()
                        m = 0.3 + (0.05 if same else 0.25)
                        if o[0] - m < vx < o[2] + m and o[1] - m < vy < o[3] + m:
                            bad = True; break
                    if bad or any(math.hypot(vx - a, vy - c2) < 0.9 for a, c2 in vias):
                        continue
                    if any(sg[3] != p.GetNetname() and seg_dist(vx, vy, sg[0], sg[1]) < 0.3 + sg[2] / 2 + 0.25 for sg in segs):
                        continue
                    ok = (vx, vy); break
                if ok:
                    break
            if ok:
                r.via('GND', ok[0], ok[1]); r.track('GND', [(px, py), ok], 0.3)
                vias.append(ok); placed += 1
            else:
                failed.append('%s.%s' % (ref, p.GetNumber()))
    print('GND vias placed automatically:', placed, 'failed:', failed)


# regions where automatic GND vias must not go (planned signal corridors)
KEEPOUT = [(76.9, 15.5, 89.5, 41.0),      # resistor column to header, and round the header
           (43.0, 41.3, 61.0, 43.9),      # address bundle corridor
           (45.6, 17.0, 63.0, 28.9),      # RGB / control bundle corridor
           (58.5, 28.5, 62.9, 44.5)]      # address risers into U3
BOTTOM_LINKS = []


def bottom_link(r, net, pts, note):
    w = W[klass(net)]
    r.track(net, pts, w, B)
    r.via(net, *pts[0]); r.via(net, *pts[-1])
    length = sum(math.hypot(c[0] - a[0], c[1] - a[1]) for a, c in zip(pts, pts[1:]))
    BOTTOM_LINKS.append((net, round(length, 1), note))


def prep():
    r = R()
    done = set()
    # ---- MCU: exposed pad vias and VSS pins tied into it
    ux, uy = r.pad('U1', 49)
    for dx, dy in ((-1.4, -1.4), (1.4, -1.4), (-1.4, 1.4), (1.4, 1.4), (0, 0)):
        r.via('GND', ux + dx, uy + dy)
    for n in (8, 23, 35, 47):
        px, py = r.pad('U1', n)
        if abs(px - ux) > abs(py - uy):      # pin on the east or west side: straight in
            r.track('GND', [(px, py), (px - math.copysign(1.3, px - ux), py)], 0.2)
        else:
            r.track('GND', [(px, py), (px, py - math.copysign(1.3, py - uy))], 0.2)
    done |= {('U1', '*')}
    # ---- level shifters: 5 V spine under the packages, GND vias under the bodies
    for u, caps in (('U4', ('C19', 'C6')), ('U3', ('C20', 'C7'))):
        p1, p20 = r.pad(u, 1), r.pad(u, 20)
        xs = (p1[0] + p20[0]) / 2
        ybar = p1[1] - 0.8
        r.track('+5V', [(p1[0], p1[1]), (p1[0], ybar), (p20[0], ybar), (p20[0], p20[1])])
        ca, cb = r.pad(caps[0], 1), r.pad(caps[1], 1)
        r.track('+5V', [ca, (xs, ca[1]), cb])
        r.track('+5V', [(xs, ca[1]), (xs, ybar)])
        p19 = r.pad(u, 19)
        r.via('GND', p19[0] - 1.6, p19[1]); r.track('GND', [p19, (p19[0] - 1.6, p19[1])], 0.2)
        done.add((u, '19'))
        p10 = r.pad(u, 10)
        r.via('GND', p10[0] + 1.6, p10[1]); r.track('GND', [p10, (p10[0] + 1.6, p10[1])], 0.2)
        done.add((u, '10'))
    for n, dy in ((8, -0.3), (9, -0.15)):       # U4 spare inputs A7, A8: grounded, one via each
        p = r.pad('U4', n)
        r.track('GND', [p, r.pad('U4', 10)], 0.2)
        r.via('GND', p[0] + 1.6, p[1] + dy); r.track('GND', [p, (p[0] + 1.6, p[1] + dy)], 0.2)
        done.add(('U4', str(n)))
    # spine: from the 5 V rail down to U4, under U4 to U3, under U3 to the 5 V test pad
    xs = (r.pad('U4', 1)[0] + r.pad('U4', 20)[0]) / 2
    y4 = r.pad('C19', 1)[1]; y3 = r.pad('C20', 1)[1]
    c4 = r.pad('C4', 1)
    r.track('+5V', [(c4[0], 7.2), c4, (67.7, c4[1]), (67.7, y4)])
    r.track('+5V', [(xs, r.pad('U4', 1)[1] - 0.8), (xs, y3)])
    tp = r.pad('TP1', 1)
    r.track('+5V', [(xs, r.pad('U3', 1)[1] - 0.8), (xs, 36.5), (xs, 50.0), tp])
    # power LED feed
    r26 = r.pad('R26', 1)
    r.track('+5V', [(67.7, 12.2), (r26[0], 12.2), r26])
    # regulator feed from the rail
    vi = r.pad('U5', 3); c5 = r.pad('C5', 1)
    r.track('+5V', [(42.6, 10.2), (42.6, 12.4), (42.2, 12.8), (vi[0], 12.8), vi])
    r.track('+5V', [(vi[0], 13.9), (c5[0], 13.9), c5])
    # ---- USB connector: GND pins to the shield legs, VBUS link on the bottom
    for padname, idx in (('A1', 0), ('A12', 0)):
        g = r.pad('J4', padname)
        sh = min((r.pad('J4', 'SH', i) for i in range(4)), key=lambda s: math.hypot(s[0] - g[0], s[1] - g[1]))
        r.track('GND', [g, (g[0], sh[1] + (0.45 if g[1] > sh[1] else -0.45)), (sh[0] + 0.3, sh[1])], 0.3)
    done |= {('J4', 'A1'), ('J4', 'A12'), ('J4', 'B1'), ('J4', 'B12')}
    u62 = r.pad('U6', 2)
    r.via('GND', u62[0] - 1.25, u62[1]); r.track('GND', [u62, (u62[0] - 1.25, u62[1])], 0.2)
    done.add(('U6', '2'))
    vs = r.pad('J4', 'A9'); vn = r.pad('J4', 'A4'); u65 = r.pad('U6', 5)
    r.track('VBUS', [vs, (vs[0] + 1.75, vs[1])])
    r.track('VBUS', [u65, (u65[0] + 1.3, u65[1])])
    r.track('VBUS', [vn, (vn[0] + 1.3, vn[1]), (vn[0] + 2.0, vn[1] - 0.7), (u65[0] + 1.3, vn[1] - 0.7)])
    bottom_link(r, 'VBUS', [(vs[0] + 1.75, vs[1]), (u65[0] + 1.3, vs[1]), (u65[0] + 1.3, vn[1] - 0.7)],
                'joins both pairs of USB-C VBUS pins and the ESD part')
    r.via('VBUS', u65[0] + 1.3, u65[1])
    # ---- SWD header grounds
    for n, dx in ((5, -1.75), (6, 1.75)):
        p = r.pad('P1', n)
        r.via('GND', p[0] + dx, p[1]); r.track('GND', [p, (p[0] + dx, p[1])], 0.3)
        done.add(('P1', str(n)))
    # ---- bottom-layer links that the top layer cannot make
    bottom_link(r, '+3V3', [(35.2, 26.0), (35.2, 42.6)],
                '3.3 V down the west flank of the MCU (pin 36 and the south edge parts)')
    r.via('+3V3', 35.2, 33.0)
    bottom_link(r, '+3V3', [(46.0, 40.4), (46.0, 44.6)], '3.3 V into the group east of the MCU (VBAT, VDD, VDDA)')
    bottom_link(r, 'NRST', [(57.1, 40.2), (57.1, 45.8)], 'NRST from the MCU to the reset button and SWD header')
    bottom_link(r, 'BOOT0', [(43.05, 40.6), (43.05, 44.6)], 'BOOT0 from the MCU to its button')
    p44 = r.pad('U1', 44)
    r.track('BOOT0', [p44, (p44[0], 34.5), (43.05, 34.8), (43.05, 40.6)])
    # ---- SWD pair to P1: SWCLK to the outer end of pad 2, SWDIO down the middle of the header to pad 4
    sck, sio = r.pad('U1', 37), r.pad('U1', 34)
    q2, q4 = r.pad('P1', 2), r.pad('P1', 4)
    r.track('SWCLK', [sck, (sck[0], 37.2), (25.6, 37.2 + sck[0] - 25.6), (25.6, q2[1] - 0.6), (25.0, q2[1]), q2])
    xc = (r.pad('P1', 1)[0] + q2[0]) / 2
    r.track('SWDIO', [sio, (33.8, sio[1]), (xc, sio[1] + 33.8 - xc), (xc, q4[1]), q4])
    # ---- row address bundle: MCU south side, round the supply group, into U3
    lanes = [('HUB_E', 45, 5, 43.95), ('HUB_A', 43, 6, None), ('HUB_B', 42, 7, None), ('HUB_C', 41, 8, None),
             ('HUB_D', 40, 9, None)]
    for i, (net, mpin, upin, xdown) in enumerate(lanes):
        a, c = r.pad('U1', mpin), r.pad('U3', upin)
        yrun, xup = 41.7 + 0.4 * i, 58.9 + 0.4 * i
        start = [a, (a[0], 34.2), (xdown, 34.2 + (xdown - a[0]))] if xdown else [a]
        x0 = xdown or a[0]
        r.path(net, start + [(x0, yrun), (xup, yrun), (xup, c[1]), c])
    # ---- 3.3 V test pad: along the south of the address bundle, then round the 5 V test pad
    tp2 = r.pad('TP2', 1)
    r.path('+3V3', [(46.0, 44.6), (61.0, 44.6), (61.0, 58.3), (tp2[0], 58.3), tp2], ch=0.5)
    # ---- south edge: 3.3 V lane (inner) and NRST lane (outer) below the buttons
    L3, LN = 57.5, 58.55
    q7, q8, q1 = r.pad('P1', 7), r.pad('P1', 8), r.pad('P1', 1)
    s2a, s2b = r.pad('SW2', 2, 0), r.pad('SW2', 2, 1)
    xa, xb = min(s2a[0], s2b[0]), max(s2a[0], s2b[0])
    r.track('+3V3', [(35.2, 42.6), (27.0, 50.8), (27.0, L3)])
    r.track('+3V3', [q7, q8, (24.2, q8[1]), (24.2 + L3 - q8[1], L3), (xb, L3), (xb, s2a[1])])
    r.track('+3V3', [(xa, L3), (xa, s2a[1])])
    r.track('+3V3', [(50.2, 44.6), (50.2, s2a[1]), (xb, s2a[1])])
    s1a, s1b = r.pad('SW1', 1, 0), r.pad('SW1', 1, 1)
    xl, xr = min(s1a[0], s1b[0]), max(s1a[0], s1b[0])
    r.track('NRST', [(57.1, 45.8), (57.1, s1a[1] - 1.9), (xr, s1a[1])])
    r.track('NRST', [(xr, s1a[1]), (xl, s1a[1])])
    r.path('NRST', [(xl, s1a[1]), (51.3, s1a[1]), (51.3, LN), (15.4, LN), (15.4, q1[1]), q1], ch=0.5)
    # ---- the group east of the MCU, routed by hand
    c15, c12, fb = r.pad('C15', 1), r.pad('C12', 1), r.pad('FB1', 2)
    p48, p1 = r.pad('U1', 48), r.pad('U1', 1)
    YB = 41.2                                               # 3.3 V runs below the crystal capacitors
    r.track('+3V3', [(46.0, 40.4), (46.0, c15[1]), c15]); r.track('+3V3', [(46.0, c12[1]), c12])
    r.track('+3V3', [p48, (p48[0], c15[1] - 0.3), c15])
    r.track('+3V3', [p1, (46.5, p1[1]), (c12[0], p1[1] + 0.5), c12])
    r.track('+3V3', [(46.0, 40.4), (46.0, YB), (58.2, YB), (58.2, fb[1]), fb])
    # analogue supply: bus above the row, a stub down to each part
    p9 = r.pad('U1', 9)
    c16, c11, fb1 = r.pad('C16', 1), r.pad('C11', 1), r.pad('FB1', 1)
    r.track('VDDA', [p9, (fb1[0], p9[1]), fb1])
    r.track('VDDA', [(c16[0], p9[1]), c16]); r.track('VDDA', [(c11[0], p9[1]), c11])
    for cref in ('C16', 'C11'):
        g = r.pad(cref, 2)
        r.via('GND', g[0], g[1] + 1.15); r.track('GND', [g, (g[0], g[1] + 1.15)], 0.3)
        done.add((cref, '2'))
    # reset and crystal lanes
    p7, p6, p5 = r.pad('U1', 7), r.pad('U1', 6), r.pad('U1', 5)
    c17 = r.pad('C17', 1); y1a, y1b = r.pad('Y1', 1), r.pad('Y1', 2)
    r.track('NRST', [p7, (46.6, p7[1]), (46.6 + 31.45 - p7[1], 31.45), (c17[0] - 0.3, 31.45), c17, (57.1, 31.8), (57.1, 40.2)])
    r.track('Net-(U1-PH1)', [p6, (46.1, p6[1]), (46.1 + 31.85 - p6[1], 31.85), (y1b[0], 31.85), y1b])
    r.track('Net-(U1-PH0)', [p5, (45.95, p5[1]), (45.95 + 32.25 - p5[1], 32.25), (y1a[0], 32.25), y1a])
    # ---- R2, G2, B2 straight from the MCU to U3 (kept clear of the analogue supply parts)
    for mpin, upin, xturn in ((12, 2, 61.6), (11, 3, 61.2), (10, 4, 60.8)):
        a, c = r.pad('U1', mpin), r.pad('U3', upin)
        net = {12: 'HUB_R2', 11: 'HUB_G2', 10: 'HUB_B2'}[mpin]
        r.track(net, [a, (xturn, a[1]), (xturn + (c[1] - a[1]), c[1]), c])
    gnd_vias(r, done)
    zones(r)
    r.fill()
    r.save()
    print('bottom-layer links:')
    for n, l, note in BOTTOM_LINKS:
        print('  %-6s %5.1f mm  %s' % (n, l, note))
    print('unrouted after prep:', r.unrouted())


# ---------------------------------------------------------------- autoroute
def parse_ses(path):
    t = open(path).read()
    toks = re.findall(r'\(|\)|"[^"]*"|[^\s()]+', t)

    def parse(i):
        out = []
        while i < len(toks):
            if toks[i] == '(':
                sub, i = parse(i + 1); out.append(sub)
            elif toks[i] == ')':
                return out, i + 1
            else:
                out.append(toks[i].strip('"')); i += 1
        return out, i
    return parse(0)[0][0]


def auto(passes='60'):
    r = R()
    b = r.b
    dsn, ses = os.path.join(HERE, '_route.dsn'), os.path.join(HERE, '_route.ses')
    for f in (dsn, ses):
        if os.path.exists(f):
            os.remove(f)
    # top copper zones are removed for the router and put back afterwards
    for z in list(b.Zones()):
        if z.GetLayer() == F:
            b.Remove(z)
    print('dsn export', pcbnew.ExportSpecctraDSN(b, dsn))
    d = open(dsn).read()
    i = d.index('(layer B.Cu'); k = d.index('(type signal)', i)
    d = d[:k] + '(type power)' + d[k + len('(type signal)'):]          # bottom is a plane: no signal routing
    open(dsn, 'w').write(d)
    jar = os.path.expanduser('~/.kicad-mcp/freerouting.jar')
    res = subprocess.run(['java', '-Djava.awt.headless=true', '-jar', jar, '-de', dsn, '-do', ses, '-mp', passes],
                         capture_output=True, text=True, timeout=1500)
    out = res.stdout + res.stderr
    print(re.findall(r'final score: [^,]*\([^)]*\)', out)[-1:])
    if not os.path.exists(ses):
        print(out[-1500:]); print('router wrote no session file')


def import_ses(name='routed.ses'):
    """Add the autorouter's tracks. tools/routed.ses is the accepted result, kept in git."""
    ses = os.path.join(HERE, name)
    r = R(); b = r.b
    r3 = lambda v: round(ToMM(v), 2)
    fixed = set()
    for t in b.GetTracks():
        if t.GetClass() == 'PCB_VIA':
            fixed.add(('v', r3(t.GetPosition().x), r3(t.GetPosition().y)))
        else:
            a, c = (r3(t.GetStart().x), r3(t.GetStart().y)), (r3(t.GetEnd().x), r3(t.GetEnd().y))
            fixed.add(('t', t.GetLayer()) + min(a, c) + max(a, c))
    tree = parse_ses(ses)
    find = lambda node, name: [c for c in node if isinstance(c, list) and c and c[0] == name]
    routes = find(tree, 'routes')[0]
    resn = find(routes, 'resolution')[0]
    scale = float(resn[2]) * (1000.0 if resn[1] == 'um' else 1.0)
    nw = nv = 0
    for netb in find(find(routes, 'network_out')[0], 'net'):
        ni = b.FindNet(netb[1])
        width = W[klass(netb[1])]
        for wire in find(netb, 'wire'):
            p = find(wire, 'path')[0]
            layer = b.GetLayerID(p[1])
            xy = [float(v) / scale for v in p[3:]]
            pts = list(zip(xy[0::2], xy[1::2]))
            short = netb[1].split('/')[-1]
            for a, c in zip(pts[:-1], pts[1:]):
                ka, kc = (round(a[0], 2), round(-a[1], 2)), (round(c[0], 2), round(-c[1], 2))
                # the power strip is copper pour: drop the router's thin duplicates there
                if short in ('VIN', 'VIN_F'):
                    continue
                if short == '+5V' and max(-a[1], -c[1]) - OY < 11.0 and max(a[0], c[0]) - OX < 74.0:
                    continue
                if ('t', layer) + min(ka, kc) + max(ka, kc) in fixed:
                    continue
                tr = pcbnew.PCB_TRACK(b)
                tr.SetStart(VECTOR2I(FromMM(a[0]), FromMM(-a[1]))); tr.SetEnd(VECTOR2I(FromMM(c[0]), FromMM(-c[1])))
                tr.SetWidth(FromMM(width)); tr.SetLayer(layer); tr.SetNet(ni); b.Add(tr); nw += 1
        for v in find(netb, 'via'):
            x, y = float(v[2]) / scale, -float(v[3]) / scale
            if any(k[0] == 'v' and abs(k[1] - x) < 0.1 and abs(k[2] - y) < 0.1 for k in fixed):
                continue
            r.via(ni, x - OX, y - OY); nv += 1; fixed.add(('v', round(x, 2), round(y, 2)))
    print('imported', nw, 'segments', nv, 'vias')
    silk(r)
    check_gnd(r)
    r.fill(); r.save()
    report(r)


def silk(r):
    """Board labels on the front silkscreen."""
    b = r.b

    def text(s_, x, y, h=1.0, th=None, angle=0):
        t = pcbnew.PCB_TEXT(b)
        t.SetText(s_); t.SetLayer(pcbnew.F_SilkS); t.SetPosition(r.pt(x, y))
        t.SetTextSize(VECTOR2I(FromMM(h), FromMM(h))); t.SetTextThickness(FromMM(th or max(0.12, h * 0.15)))
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER); t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        t.SetKeepUpright(False)
        t.SetTextAngleDegrees(angle)
        b.Add(t)
    text('LED MATRIX DRIVER', 5.3, 22.6, 1.4, angle=270)           # reads downward along the west edge
    text('HUB75 64x64   rev 0.1', 2.9, 22.6, 1.0, angle=270)
    text('5V IN', 6.0, 9.0, 1.0); text('4A  + CENTER', 6.0, 10.6, 0.8)
    text('PANEL 5V OUT', 57.6, 13.6, 0.9)
    j2 = [r.pad('J2', n) for n in (1, 2, 3, 4)]
    text('+5V', (j2[0][0] + j2[1][0]) / 2 + 0.6, 11.2, 0.9); text('GND', (j2[2][0] + j2[3][0]) / 2 - 1.8, 11.2, 0.8)
    text('PWR', r.pad('D1', 1)[0] + 0.9, 11.4, 0.8)
    text('HUB75', 84.8, 46.7, 1.2)
    text('USB', 4.7, 46.5, 1.0)
    p1 = r.pad('P1', 1)
    text('SWD', (p1[0] + r.pad('P1', 2)[0]) / 2, p1[1] - 3.1, 1.0)
    text('1', p1[0] - 2.6, p1[1], 1.0)
    c = pcbnew.PCB_SHAPE(b); c.SetShape(pcbnew.SHAPE_T_CIRCLE); c.SetLayer(pcbnew.F_SilkS)
    c.SetCenter(r.pt(p1[0] - 1.75, p1[1])); c.SetEnd(r.pt(p1[0] - 1.45, p1[1])); c.SetWidth(FromMM(0.3)); c.SetFilled(True)
    b.Add(c)
    for ref, name in (('SW3', 'USER'), ('SW2', 'BOOT'), ('SW1', 'RESET')):
        fp = b.FindFootprintByReference(ref)
        text(name, ToMM(fp.GetPosition().x) - OX, 58.95, 0.9)
    text('STAT', r.pad('D2', 1)[0] + 0.9, 58.3, 0.8)
    for ref, name in (('TP1', '5V'), ('TP2', '3V3'), ('TP3', 'GND')):
        p = r.pad(ref, 1); text(name, p[0], 58.4, 0.9)


def check_gnd(r):
    """Every top-side GND pad must have a plated hole on GND close to it."""
    b = r.b
    holes = [(ToMM(t.GetPosition().x), ToMM(t.GetPosition().y)) for t in b.GetTracks()
             if t.GetClass() == 'PCB_VIA' and t.GetNetname().split('/')[-1] == 'GND']
    far = []
    n = 0
    for fp in b.GetFootprints():
        for p in fp.Pads():
            if p.GetNetname().split('/')[-1] != 'GND':
                continue
            if p.GetDrillSize().x > 0:
                continue
            n += 1
            x, y = ToMM(p.GetPosition().x), ToMM(p.GetPosition().y)
            d = min(math.hypot(x - a, y - c) for a, c in holes)
            if d > 2.3:
                far.append('%s.%s (%.1f mm)' % (fp.GetReference(), p.GetNumber(), d))
    print('top-side GND pads:', n, ' GND vias:', len(holes), ' pads with no via within 2.3 mm:', far)


def zones_top(r):
    w, h = P.BOARD_W, P.BOARD_H
    r.zone('VIN', F, [(14.3, 11.9), (20.5, 11.9), (20.5, 5.7), (26.1, 5.7), (26.1, 11.6), (23.0, 14.7),
                      (21.5, 14.7), (21.5, 15.2), (14.3, 15.2)], prio=2, name='VIN')
    r.zone('VIN_F', F, [(30.9, 5.7), (37.6, 5.7), (37.6, 10.3), (33.0, 11.3), (30.9, 11.3)], prio=2, name='VIN_F')
    r.zone('+5V', F, [(40.4, 6.8), (43.0, 6.8), (43.0, 1.2), (73.4, 1.2), (73.4, 7.7), (64.9, 7.7), (64.9, 6.1),
                      (47.6, 6.1), (47.6, 8.6), (45.2, 8.6), (45.2, 10.6), (40.4, 10.6)], prio=2, name='+5V rail')


def report(r):
    b = r.b
    bot = [t for t in b.GetTracks() if t.GetClass() == 'PCB_TRACK' and t.GetLayer() == B]
    top = [t for t in b.GetTracks() if t.GetClass() == 'PCB_TRACK' and t.GetLayer() == F]
    print('top mm %.0f  bottom mm %.1f  vias %d  unrouted %d' % (
        ToMM(sum(t.GetLength() for t in top)), ToMM(sum(t.GetLength() for t in bot)),
        sum(1 for t in b.GetTracks() if t.GetClass() == 'PCB_VIA'), r.unrouted()))


if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'prep':
        prep()
    elif cmd == 'auto':
        auto(sys.argv[2] if len(sys.argv) > 2 else '60')
    elif cmd == 'import':
        import_ses(sys.argv[2] if len(sys.argv) > 2 else 'routed.ses')
    elif cmd == 'fill':
        r = R(); r.fill(); r.save(); report(r)
