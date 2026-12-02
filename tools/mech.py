#!/usr/bin/env python3
"""Desk stand and assembly model for led_matrix_driver.

  python3 tools/mech.py

Writes into ./mech:
  stand.step            the printable stand on its own
  assembly.step         stand + panel + driver board + cables
  assembly_front.png, assembly_rear.png, assembly_side.png

Geometry is built from flat-faced solids only (boxes and extruded
profiles), written as STEP AP214. World axes: X = depth (front of the
display at low X), Y = width, Z = up. Units are millimetres.
"""
import math, os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), 'mech')

# ---------------------------------------------------------------- vectors
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, k): return (a[0] * k, a[1] * k, a[2] * k)
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a):
    l = math.sqrt(a[0] ** 2 + a[1] ** 2 + a[2] ** 2)
    return (a[0] / l, a[1] / l, a[2] / l)


class Solid:
    def __init__(self, name, colour):
        self.name, self.colour, self.faces = name, colour, []     # face = (outer loop, [hole loops]) of 3D points


def prism(name, colour, origin, ex, ey, ez, outer, height, holes=()):
    """Extrude a 2D profile (CCW in the ex-ey plane; ex x ey must equal ez) by `height` along ez."""
    c = cross(ex, ey)
    assert abs(c[0] - ez[0]) + abs(c[1] - ez[1]) + abs(c[2] - ez[2]) < 1e-6, 'frame of %s is not right-handed' % name
    area = sum(outer[i][0] * outer[(i + 1) % len(outer)][1] - outer[(i + 1) % len(outer)][0] * outer[i][1] for i in range(len(outer)))
    assert area > 0, 'profile of %s is not counter-clockwise' % name
    P = lambda p, h: add(add(add(origin, mul(ex, p[0])), mul(ey, p[1])), mul(ez, h))
    s = Solid(name, colour)
    s.spec = (origin, ex, ey, ez, list(outer), [list(h) for h in holes], height)     # kept for the mesh union in mech_fuse.py
    s.faces.append(([P(p, height) for p in outer], [[P(p, height) for p in reversed(h)] for h in holes]))
    s.faces.append(([P(p, 0) for p in reversed(outer)], [[P(p, 0) for p in h] for h in holes]))
    n = len(outer)
    for i in range(n):
        a, b = outer[i], outer[(i + 1) % n]
        s.faces.append(([P(a, 0), P(b, 0), P(b, height), P(a, height)], []))
    for h in holes:
        for i in range(len(h)):
            a, b = h[i], h[(i + 1) % len(h)]
            s.faces.append(([P(b, 0), P(a, 0), P(a, height), P(b, height)], []))
    return s


def box(name, colour, origin, ex, ey, ez, lx, ly, lz):
    return prism(name, colour, origin, ex, ey, ez, [(0, 0), (lx, 0), (lx, ly), (0, ly)], lz)


CIRCLE_SEGMENTS = 16


def circle(cx, cy, r, n=None):
    n = n or CIRCLE_SEGMENTS
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


# ---------------------------------------------------------------- STEP writer
def write_step(path, name, solids):
    L = []
    def a(t):
        L.append(t); return len(L)
    def pt(p): return a("CARTESIAN_POINT('',(%.5f,%.5f,%.5f))" % p)
    def dr(d): return a("DIRECTION('',(%.8f,%.8f,%.8f))" % d)
    items = []
    for s in solids:
        V, E = {}, {}
        def vert(p):
            k = (round(p[0], 4), round(p[1], 4), round(p[2], 4))
            if k not in V:
                V[k] = (a("VERTEX_POINT('',#%d)" % pt(p)), p)
            return k
        def oedge(p, q):
            kp, kq = vert(p), vert(q)
            key = (kp, kq) if kp <= kq else (kq, kp)
            if key not in E:
                pa, pb = V[key[0]][1], V[key[1]][1]
                line = a("LINE('',#%d,#%d)" % (pt(pa), a("VECTOR('',#%d,1.0)" % dr(norm(sub(pb, pa))))))
                E[key] = a("EDGE_CURVE('',#%d,#%d,#%d,.T.)" % (V[key[0]][0], V[key[1]][0], line))
            return a("ORIENTED_EDGE('',*,*,#%d,%s)" % (E[key], '.T.' if key[0] == kp else '.F.'))
        fids = []
        for outer, holes in s.faces:
            nrm = (0.0, 0.0, 0.0)
            for i in range(len(outer)):
                p, q = outer[i], outer[(i + 1) % len(outer)]
                nrm = add(nrm, ((p[1] - q[1]) * (p[2] + q[2]), (p[2] - q[2]) * (p[0] + q[0]), (p[0] - q[0]) * (p[1] + q[1])))
            nrm = norm(nrm)
            ref = norm(sub(outer[1], outer[0]))
            bounds = []
            for k, loop in enumerate([outer] + list(holes)):
                el = a("EDGE_LOOP('',(%s))" % ','.join('#%d' % oedge(loop[i], loop[(i + 1) % len(loop)]) for i in range(len(loop))))
                bounds.append(a("%s('',#%d,.T.)" % ('FACE_OUTER_BOUND' if k == 0 else 'FACE_BOUND', el)))
            pl = a("PLANE('',#%d)" % a("AXIS2_PLACEMENT_3D('',#%d,#%d,#%d)" % (pt(outer[0]), dr(nrm), dr(ref))))
            fids.append(a("ADVANCED_FACE('',(%s),#%d,.T.)" % (','.join('#%d' % b for b in bounds), pl)))
        sh = a("CLOSED_SHELL('',(%s))" % ','.join('#%d' % f for f in fids))
        items.append((a("MANIFOLD_SOLID_BREP('%s',#%d)" % (s.name, sh)), s.colour))
    ca = a("APPLICATION_CONTEXT('automotive design')")
    a("APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,#%d)" % ca)
    prod = a("PRODUCT('%s','%s','',(#%d))" % (name, name, a("PRODUCT_CONTEXT('',#%d,'mechanical')" % ca)))
    pd = a("PRODUCT_DEFINITION('design','',#%d,#%d)" % (a("PRODUCT_DEFINITION_FORMATION('','',#%d)" % prod),
                                                      a("PRODUCT_DEFINITION_CONTEXT('part definition',#%d,'design')" % ca)))
    pds = a("PRODUCT_DEFINITION_SHAPE('','',#%d)" % pd)
    lu = a("(LENGTH_UNIT()NAMED_UNIT(*)SI_UNIT(.MILLI.,.METRE.))")
    au = a("(NAMED_UNIT(*)PLANE_ANGLE_UNIT()SI_UNIT($,.RADIAN.))")
    su = a("(NAMED_UNIT(*)SI_UNIT($,.STERADIAN.)SOLID_ANGLE_UNIT())")
    unc = a("UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-06),#%d,'distance_accuracy_value','')" % lu)
    ctx = a("(GEOMETRIC_REPRESENTATION_CONTEXT(3)GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((#%d))"
            "GLOBAL_UNIT_ASSIGNED_CONTEXT((#%d,#%d,#%d))REPRESENTATION_CONTEXT('',''))" % (unc, lu, au, su))
    ax = a("AXIS2_PLACEMENT_3D('',#%d,#%d,#%d)" % (pt((0., 0., 0.)), dr((0., 0., 1.)), dr((1., 0., 0.))))
    rep = a("ADVANCED_BREP_SHAPE_REPRESENTATION('',(#%d,%s),#%d)" % (ax, ','.join('#%d' % i for i, _ in items), ctx))
    a("SHAPE_DEFINITION_REPRESENTATION(#%d,#%d)" % (pds, rep))
    st = []
    for i, c in items:
        col = a("COLOUR_RGB('',%.3f,%.3f,%.3f)" % c)
        ssu = a("SURFACE_STYLE_USAGE(.BOTH.,#%d)" % a("SURFACE_SIDE_STYLE('',(#%d))" % a(
            "SURFACE_STYLE_FILL_AREA(#%d)" % a("FILL_AREA_STYLE('',(#%d))" % a("FILL_AREA_STYLE_COLOUR('',#%d)" % col)))))
        st.append(a("STYLED_ITEM('',(#%d),#%d)" % (a("PRESENTATION_STYLE_ASSIGNMENT((#%d))" % ssu), i)))
    a("MECHANICAL_DESIGN_GEOMETRIC_PRESENTATION_REPRESENTATION('',(%s),#%d)" % (','.join('#%d' % x for x in st), ctx))
    head = ("ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('led_matrix_driver mechanical model'),'2;1');\n"
            "FILE_NAME('%s','2026-11-29T00:00:00',(''),(''),'led_matrix_driver tools','','');\n"
            "FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\nENDSEC;\nDATA;\n" % os.path.basename(path))
    open(path, 'w').write(head + '\n'.join('#%d=%s;' % (i + 1, t) for i, t in enumerate(L)) + '\nENDSEC;\nEND-ISO-10303-21;\n')


# ---------------------------------------------------------------- design
TILT = 60.0                                   # screen angle from the ground, degrees
PANEL_W, PANEL_H, PANEL_T = 128.0, 128.0, 14.5
STAND_W = 126.0                               # every part of the stand has this width, so it prints on its side
BOARD_T0 = (STAND_W - 90.0) / 2               # board is centred on the back plate
WALL = 4.0
BASE_DEPTH = 165.0
BASE_W = 126.0
PAD = 3.0                                     # stand-off pads between the panel and the panel plate
PLATE_T = 5.0                                 # panel plate thickness
# M3 threaded holes on the panel's back, from Waveshare's drawing RGB-Matrix-P2-64x64-2D.dwg,
# measured from the panel centre: (0, +-56.85) and (+-56.85, +-44.0). The four side holes are used.
PANEL_M3 = [(-56.85, -44.0), (56.85, -44.0), (-56.85, 44.0), (56.85, 44.0)]
PANEL_PIN = [(-56.0, -29.0), (56.0, -29.0), (-56.0, 29.0), (56.0, 29.0)]   # 3 mm features on the drawing: cleared with 5 mm holes
STANDOFF = 6.0
ACCESS_R = 3.5                                # tool passage for the upper panel screws (screw head is 5.5 mm)
BOARD_W, BOARD_H, PCB_T = 90.0, 60.0, 1.6

t = math.radians(TILT)
U2, B2 = (math.cos(t), math.sin(t)), (math.sin(t), -math.cos(t))     # up the screen, and out of the panel's back (side view)
X, Y, Z = (1., 0., 0.), (0., 1., 0.), (0., 0., 1.)
U = (U2[0], 0., U2[1]); Bk = (B2[0], 0., B2[1])
B0 = (30.0, 10.0)                              # back-bottom corner of the panel (side view x, z)
F0 = (B0[0] - PANEL_T * B2[0], B0[1] - PANEL_T * B2[1])
A = (150.0, WALL)                              # foot of the back plate, front face (side view)
D2 = norm((-0.45, 0., 0.893))                  # up the back plate
Dv = D2
NR = cross(Dv, (0., -1., 0.))                  # rear-facing normal of the back plate
NR = norm(NR)
PLATE_L = 110.0
BOARD_S0 = 45.0                                # distance up the plate to the board's lower (north) edge

GREY, DARK, BLACK, GREEN, WHITE, METAL, RED, RIBBON, BLUE = ((0.82, 0.82, 0.80), (0.16, 0.16, 0.17), (0.05, 0.05, 0.05),
                                                           (0.10, 0.32, 0.20), (0.93, 0.93, 0.90), (0.75, 0.75, 0.78),
                                                           (0.75, 0.12, 0.10), (0.62, 0.62, 0.66), (0.15, 0.3, 0.6))


def side(p):                                   # side-view (x, z) -> world, on the stand's +Y face
    return (p[0], STAND_W / 2, p[1])


def stand():
    out = []
    frame = ((0., BASE_W / 2, 0.), X, Z, (0., -1., 0.))
    out.append(prism('stand_base', GREY, frame[0], frame[1], frame[2], frame[3],
                     [(0, 0), (BASE_DEPTH, 0), (BASE_DEPTH, WALL), (0, WALL)], BASE_W))
    f100 = ((0., STAND_W / 2, 0.), X, Z, (0., -1., 0.))
    out.append(prism('stand_gusset', GREY, f100[0], f100[1], f100[2], f100[3],
                     [(A[0] - 20, WALL), (A[0], WALL), (A[0] + 22 * Dv[0], A[1] + 22 * Dv[2])], STAND_W))
    # panel plate: a frame parallel to the panel's back, screwed to four of its M3 holes
    S_LO = -6.0                                 # starts inside the base
    S_LEN = 122.0
    po = add(add((B0[0], BASE_W / 2, B0[1]), mul(Bk, PAD)), mul(U, S_LO))
    hole = lambda yc, hc, r: circle(hc + PANEL_H / 2 - S_LO, BASE_W / 2 - yc, r)
    # C-shaped: a rail along the bottom and one along the top, joined down the -Y side only.
    # The open +Y side leaves the panel's connectors clear and means nothing bridges when printed on its side.
    s1, s2, tw = 28 - S_LO, 100 - S_LO, BASE_W - 15   # 15 mm joining rail: 3 mm spare beside the panel's connectors whichever way round they are
    outline = [(0, 0), (s1, 0), (s1, tw), (s2, tw), (s2, 0), (S_LEN, 0), (S_LEN, BASE_W), (0, BASE_W)]
    holes = [hole(y, h, 1.7) for y, h in PANEL_M3] + [hole(y, h, 2.5) for y, h in PANEL_PIN if y < 0]
    out.append(prism('stand_panel_plate', GREY, po, U, (0., -1., 0.), Bk, outline, PLATE_T, holes))
    pf = add((B0[0], 0., B0[1]), mul(Bk, PAD))  # plate front face, at the panel's bottom edge, centre line
    for y, h in PANEL_M3:
        c = (h + PANEL_H / 2, y)
        out.append(prism('stand_panel_pad', GREY, pf, U, Y, mul(Bk, -1), circle(c[0], c[1], 4.5), PAD, [circle(c[0], c[1], 1.7)]))
    # short toe under the plate so its foot is well bonded to the base
    q = lambda h, off: (B0[0] + off * B2[0] + h * U2[0], B0[1] + off * B2[1] + h * U2[1])
    out.append(prism('stand_plate_foot', GREY, frame[0], frame[1], frame[2], frame[3],
                     [(q(-7, PAD + PLATE_T)[0], WALL), (q(-7, PAD + PLATE_T)[0] + 16, WALL), q(14, PAD + PLATE_T)], BASE_W))
    # back plate: carries the driver board
    o = (A[0] - 4 * Dv[0], STAND_W / 2, A[1] - 4 * Dv[2])
    bholes = [circle(4 + BOARD_S0 + by, BOARD_T0 + bx, 1.7) for bx, by in ((4, 4), (86, 4), (4, 56), (86, 56))]
    # access slots: the upper panel screws sit only 18 mm in front of this plate, too close for a hex key from the
    # side, so the key (and the screw on its tip) goes straight through the plate along the screw's axis.
    # The axis meets the plate at a slant, so a 7 mm round passage is a long slot in the plate.
    dotp = lambda a_, b_: a_[0] * b_[0] + a_[1] * b_[1] + a_[2] * b_[2]
    pr = add((B0[0], 0., B0[1]), mul(Bk, PAD + PLATE_T))
    cosang = abs(dotp(Bk, NR)); tanang = math.sqrt(1 - cosang ** 2) / cosang
    for y, h in PANEL_M3:
        if h < 0:
            continue                            # the lower screws have 38 mm behind them
        c = add(add(pr, mul(U, h + PANEL_H / 2)), (0., y, 0.))
        lam = (WALL / 2 - dotp(sub(c, o), NR)) / dotp(Bk, NR)
        hit = sub(add(c, mul(Bk, lam)), o)
        sc, tc = dotp(hit, Dv), dotp(hit, (0., -1., 0.))
        ra, rb = ACCESS_R / cosang + WALL / 2 * tanang, ACCESS_R
        assert ra + 2 < sc < PLATE_L + 4 - ra - 2 and tc - rb >= 2.5 and STAND_W - tc - rb >= 2.5, 'access slot leaves the plate'
        n = CIRCLE_SEGMENTS
        bholes.append([(sc + ra * math.cos(2 * math.pi * i / n), tc + rb * math.sin(2 * math.pi * i / n)) for i in range(n)])
    out.append(prism('stand_back_plate', GREY, o, Dv, (0., -1., 0.), NR, [(0, 0), (PLATE_L + 4, 0), (PLATE_L + 4, STAND_W), (0, STAND_W)],
                     WALL, bholes))
    for bx, by in ((4, 4), (86, 4), (4, 56), (86, 56)):
        c = (4 + BOARD_S0 + by, BOARD_T0 + bx)
        out.append(prism('stand_boss', GREY, add(o, mul(NR, WALL)), Dv, (0., -1., 0.), NR, circle(c[0], c[1], 4.0), STANDOFF,
                         [circle(c[0], c[1], 1.7)]))
    # top link: joins the back plate to the top rail of the panel plate, closing the triangle
    def onplate(p_):
        den = B2[0] * Dv[2] - B2[1] * Dv[0]
        lam = ((A[0] - p_[0]) * Dv[2] - (A[1] - p_[1]) * Dv[0]) / den
        assert lam > 0, 'back plate cuts into the panel plate'
        return (p_[0] + lam * B2[0], p_[1] + lam * B2[1])
    q1, q2 = q(102, PAD + PLATE_T), q(114, PAD + PLATE_T)
    # narrower than the stand: the two upper panel screws (56.85 mm off centre) must stay reachable from the sides,
    # and the two upper board screws (41 mm off centre) come through the back plate here and need room for a nut
    LINK_W = 70.0
    assert LINK_W / 2 + 0.3 + 3.5 + 1.0 <= 41.0, 'top link covers the nuts of the upper board screws'
    out.append(prism('stand_top_link', GREY, (0., LINK_W / 2, 0.), X, Z, (0., -1., 0.), [q1, onplate(q1), onplate(q2), q2], LINK_W))
    return out


def screws():
    """M3 screws through the panel plate into the panel (heads on the rear of the plate)."""
    out = []
    pr = add((B0[0], 0., B0[1]), mul(Bk, PAD + PLATE_T))
    for y, h in PANEL_M3:
        c = (h + PANEL_H / 2, y)
        out.append(prism('m3_screw_head', METAL, pr, U, (0., -1., 0.), Bk, circle(c[0], -c[1], 2.75), 3.0))
    return out


def panel():
    o = (F0[0], -PANEL_W / 2, F0[1])
    out = [box('panel_body', DARK, o, Y, U, Bk, PANEL_W, PANEL_H, PANEL_T),
           box('panel_screen', BLACK, add(o, mul(Bk, -0.4)), Y, U, Bk, PANEL_W, PANEL_H, 0.4)]
    P = lambda xp, yp, zp: add(add(add(o, mul(Y, xp)), mul(U, yp)), mul(Bk, zp))
    # connector positions measured from Waveshare's photo of the back: approximate
    out.append(box('panel_hub75_input', BLACK, P(30.3, 45.0, PANEL_T), Y, U, Bk, 9, 30, 4))
    out.append(box('panel_hub75_output', BLACK, P(100.5, 45.0, PANEL_T), Y, U, Bk, 9, 30, 4))
    out.append(box('panel_power_JP1', WHITE, P(71.9, 38.4, PANEL_T), Y, U, Bk, 7, 16, 4))
    return out, P


def board():
    """Driver board on the bosses, components facing the rear, north edge (jack, J2) downward."""
    o = add(add(add((A[0] - 4 * Dv[0], STAND_W / 2, A[1] - 4 * Dv[2]), mul(Dv, 4 + BOARD_S0)), mul((0., -1., 0.), BOARD_T0)), mul(NR, WALL + STANDOFF))
    E, S = (0., -1., 0.), Dv
    Bp = lambda bx, by, bz: add(add(add(o, mul(E, bx)), mul(S, by)), mul(NR, bz))
    def part(name, col, x1, x2, y1, y2, z1, z2):
        return box(name, col, Bp(x1, y1, z1), S, E, NR, y2 - y1, x2 - x1, z2 - z1)
    T = PCB_T
    out = [part('board_pcb', GREEN, 0, BOARD_W, 0, BOARD_H, 0, T),
           part('board_J1_jack', BLACK, 12.5, 21.5, 0, 14.4, T, T + 11),
           part('board_J2_vh', WHITE, 66.05, 81.83, 1.3, 9.8, T, T + 9.4),
           part('board_J3_hub75', BLACK, 80.4, 89.2, 16.9, 44.9, T, T + 9.0),
           part('board_J4_usb', METAL, 0, 7.35, 35.5, 44.5, T, T + 3.26),
           part('board_C1', METAL, 45.4, 53.6, 3.4, 11.6, T, T + 10), part('board_C2', METAL, 56.4, 64.6, 3.4, 11.6, T, T + 10),
           part('board_U1_mcu', DARK, 38.5, 45.5, 26.5, 33.5, T, T + 0.9),
           part('board_U3', DARK, 64.3, 68.7, 26.7, 33.3, T, T + 1.2), part('board_U4', DARK, 64.3, 68.7, 16.7, 23.3, T, T + 1.2),
           part('board_F1', GREEN, 24.8, 32.2, 5.9, 11.1, T, T + 1.5), part('board_P1_swd', BLACK, 17.0, 23.0, 51.8, 58.2, T, T + 5),
           part('board_SW1', DARK, 53.4, 58.6, 51.9, 57.1, T, T + 1.5), part('board_SW2', DARK, 43.4, 48.6, 51.9, 57.1, T, T + 1.5),
           part('board_SW3', DARK, 28.4, 33.6, 51.9, 57.1, T, T + 1.5)]
    return out, Bp


def cable(name, col, pts, width_dir, w, th):
    """Chain of rectangular segments through pts; width_dir is roughly the flat direction."""
    out = []
    for i in range(len(pts) - 1):
        a_, b_ = pts[i], pts[i + 1]
        d = norm(sub(b_, a_)); L = math.sqrt(sum((b_[k] - a_[k]) ** 2 for k in range(3)))
        wd = width_dir[i] if isinstance(width_dir, list) else width_dir
        wd = norm(sub(wd, mul(d, sum(wd[k] * d[k] for k in range(3)))))
        tn = cross(d, wd)
        o = sub(sub(a_, mul(wd, w / 2)), mul(tn, th / 2))
        o = sub(o, mul(d, th / 2)); L += th
        out.append(box('%s_%d' % (name, i + 1), col, o, d, wd, tn, L, w, th))
    return out


def assembly():
    st = stand()
    pn, P = panel()
    bd, Bp = board()
    cb = []
    # HUB75 ribbon: J3 -> round the -Y edge of the back plate -> panel data input
    cb.append(box('ribbon_plug_board', BLACK, Bp(80.0, 16.4, PCB_T + 9.0), Dv, (0., -1., 0.), NR, 29.0, 9.6, 6.0))
    cb += cable('hub75_ribbon', RIBBON, [Bp(89.0, 30.9, 13.5), Bp(113.0, 30.9, 13.5), Bp(113.0, 30.9, -16.0), P(34.8, 60.0, 26.0),
                                         P(34.8, 60.0, 20.0)], Dv, 20.3, 1.0)
    cb.append(box('ribbon_plug_panel', BLACK, P(30.0, 45.5, PANEL_T + 4), Y, U, Bk, 9.6, 29.0, 6.0))
    # panel power: J2 -> same edge -> panel JP1
    cb.append(box('vh_plug_board', WHITE, Bp(66.5, 3.0, PCB_T + 3.5), Dv, (0., -1., 0.), NR, 6.8, 15.0, 9.0))
    cb += cable('panel_power_cable', RED, [Bp(74.0, 6.4, 17.0), Bp(74.0, -9.0, 17.0), Bp(113.0, -9.0, 17.0), Bp(113.0, -9.0, -16.0),
                                           P(75.4, 46.4, 27.0), P(75.4, 46.4, 21.0)], NR, 6.0, 1.6)
    cb.append(box('vh_plug_panel', WHITE, P(71.4, 38.9, PANEL_T + 4), Y, U, Bk, 8.0, 15.0, 7.0))
    # 5 V supply: barrel plug into J1 (pointing down the plate), cable off the back of the base
    cb.append(box('dc_plug', BLACK, Bp(12.0, -32.0, PCB_T + 1.5), Dv, (0., -1., 0.), NR, 32.0, 10.0, 9.0))
    p0 = Bp(17.0, -32.0, PCB_T + 6.0)
    cb += cable('dc_supply_cable', BLACK, [p0, (p0[0] + 14, p0[1], 7.0), (BASE_DEPTH + 40, p0[1], 7.0)], Y, 3.5, 3.5)
    # USB-C to the computer, out of the +Y side
    cb.append(box('usb_plug', DARK, Bp(-24.0, 35.0, PCB_T + 0.2), Dv, (0., -1., 0.), NR, 10.0, 24.0, 6.5))
    q0 = Bp(-24.0, 40.0, PCB_T + 3.4)
    cb += cable('usb_cable', DARK, [q0, (q0[0], q0[1] + 30, q0[2]), (q0[0] + 40, q0[1] + 45, 6.0), (BASE_DEPTH + 40, q0[1] + 45, 6.0)], Z, 3.5, 3.5)
    return st, pn + screws(), bd, cb


def render(solids, path, eye, title, labels=(), zoom=1.0):
    """Orthographic view from direction `eye` (pointing from the model toward the viewer).
    Faces are culled if they face away, split into small tiles, and painted far to near."""
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.patches import Polygon
    w = norm(eye)
    r = norm(cross((0., 0., 1.), w)) if abs(w[2]) < 0.99 else (1., 0., 0.)
    up = cross(w, r)
    dot = lambda a_, b_: a_[0] * b_[0] + a_[1] * b_[1] + a_[2] * b_[2]
    proj = lambda p: (dot(p, r), dot(p, up))
    light = norm(add(add(mul(w, 0.6), mul(up, 0.7)), mul(r, -0.35)))
    tiles = []
    for s_ in solids:
        for outer, holes in s_.faces:
            n = (0., 0., 0.)
            for i in range(len(outer)):
                p_, q_ = outer[i], outer[(i + 1) % len(outer)]
                n = add(n, ((p_[1] - q_[1]) * (p_[2] + q_[2]), (p_[2] - q_[2]) * (p_[0] + q_[0]), (p_[0] - q_[0]) * (p_[1] + q_[1])))
            n = norm(n)
            if dot(n, w) <= 1e-6:
                continue
            k = 0.5 + 0.5 * max(0.0, dot(n, light))
            col = tuple(min(1.0, c * k + 0.04) for c in s_.colour)
            def inside(poly2, px, py):
                r_ = False
                for i in range(len(poly2)):
                    (x1, y1), (x2, y2) = poly2[i], poly2[(i + 1) % len(poly2)]
                    if (y1 > py) != (y2 > py) and px < (x2 - x1) * (py - y1) / (y2 - y1) + x1:
                        r_ = not r_
                return r_
            e1v = norm(sub(outer[1], outer[0])); e2v = cross(n, e1v)
            to2 = lambda v: (dot(sub(v, outer[0]), e1v), dot(sub(v, outer[0]), e2v))
            to3 = lambda x, y: add(add(outer[0], mul(e1v, x)), mul(e2v, y))
            o2 = [to2(v) for v in outer]; h2 = [[to2(v) for v in hl] for hl in holes]
            x0, x1 = min(p_[0] for p_ in o2), max(p_[0] for p_ in o2)
            y0, y1 = min(p_[1] for p_ in o2), max(p_[1] for p_ in o2)
            simple = len(outer) == 4 and not holes
            cell = 12.0 if simple else 2.5
            small = (x1 - x0) * (y1 - y0) < 150 and not holes
            polys = []
            if small:
                polys = [outer]
            else:
                nx, ny = max(1, int(round((x1 - x0) / cell))), max(1, int(round((y1 - y0) / cell)))
                dx_, dy_ = (x1 - x0) / nx, (y1 - y0) / ny
                for i in range(nx):
                    for j in range(ny):
                        cx_, cy_ = x0 + (i + 0.5) * dx_, y0 + (j + 0.5) * dy_
                        if not simple and (not inside(o2, cx_, cy_) or any(inside(h_, cx_, cy_) for h_ in h2)):
                            continue
                        polys.append([to3(x0 + i * dx_, y0 + j * dy_), to3(x0 + (i + 1) * dx_, y0 + j * dy_),
                                      to3(x0 + (i + 1) * dx_, y0 + (j + 1) * dy_), to3(x0 + i * dx_, y0 + (j + 1) * dy_)])
            for pl in polys:
                c = tuple(sum(v[k_] for v in pl) / len(pl) for k_ in range(3))
                tiles.append((dot(c, w), [proj(v) for v in pl], col, small))
    tiles.sort(key=lambda t_: t_[0])
    fig, ax = plt.subplots(figsize=(10, 7.5), dpi=140)
    for _, pts, col, edged in tiles:
        ax.add_patch(Polygon(pts, closed=True, facecolor=col, edgecolor=(0, 0, 0, 0.35) if edged else col, linewidth=0.4))
    xs = [x for t_ in tiles for x, _ in t_[1]]; ys = [y for t_ in tiles for _, y in t_[1]]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    half = max(max(xs) - min(xs), (max(ys) - min(ys)) * 1.33) / 2 * 1.25 / zoom
    ax.set_xlim(cx - half, cx + half); ax.set_ylim(cy - half * 0.75, cy + half * 0.75)
    for text, at3, off in labels:
        x, y = proj(at3)
        ax.annotate(text, (x, y), xytext=(x + off[0], y + off[1]), fontsize=9, ha='center', va='center',
                    arrowprops=dict(arrowstyle='-', lw=0.7, color='0.25'), bbox=dict(boxstyle='round,pad=0.25', fc='white', ec='0.6', lw=0.6))
    ax.set_aspect('equal'); ax.axis('off'); ax.set_title(title, fontsize=12)
    fig.subplots_adjust(left=0.01, right=0.99, bottom=0.01, top=0.94)
    fig.savefig(path); plt.close(fig)


def main():
    os.makedirs(OUT, exist_ok=True)
    st, pn, bd, cb = assembly()
    write_step(os.path.join(OUT, 'stand.step'), 'led_matrix_stand', st)
    write_step(os.path.join(OUT, 'assembly.step'), 'led_matrix_assembly', st + pn + bd + cb)
    allp = st + pn + bd + cb
    _, P = panel(); _, Bp = board()
    rear_labels = [('Driver board', Bp(40, 22, 2), (95, 78)), ('5 V supply in (J1)', Bp(17, -22, 10), (70, -34)),
                   ('Panel power (J2 to JP1)', Bp(100, -9, 17), (-62, -40)), ('HUB75 ribbon (J3 to data input)', Bp(104, 31, 14), (-62, 30)),
                   ('USB-C to computer', Bp(-20, 40, 6), (58, 34)), ('Buttons and SWD', Bp(45, 55, 3), (60, 60)),
                   ('LED panel', P(110, 124, PANEL_T), (-52, 30)), ('M3 screws into the panel', P(64 - 56.85, 108, PANEL_T + PAD + PLATE_T + 3), (-70, 62))]
    render(allp, os.path.join(OUT, 'assembly_front.png'), (-0.8, -0.55, 0.35), 'Front: screen at %g degrees from the desk' % TILT,
           [('LED panel 128 x 128 mm', P(30, 110, -0.4), (-70, 45)), ('Stand', (6, -63, 2), (-50, -25))], zoom=0.85)
    render(allp, os.path.join(OUT, 'assembly_rear.png'), (0.75, -0.6, 0.45), 'Rear: driver board, power and cabling', rear_labels, zoom=0.8)
    render(allp, os.path.join(OUT, 'assembly_side.png'), (0., -1., 0.0), 'Side: screen %g degrees from the desk' % TILT,
           [('%g deg' % TILT, (F0[0] + 6, -63, F0[1] + 2), (-45, 12)),
            ('Panel plate, 4x M3 into the panel', (B0[0] + 60 * U2[0] + 6, -63, B0[1] + 60 * U2[1] - 3), (-10, -95)),
            ('Top link', (B0[0] + 108 * U2[0] + 12, -44, B0[1] + 108 * U2[1] - 5), (10, 45)),
            ('Back plate', (A[0] + 30 * Dv[0], -63, A[1] + 30 * Dv[2]), (48, -4)), ('Driver board', Bp(102, 30, 1), (62, 40))], zoom=0.8)
    render(st + screws(), os.path.join(OUT, 'stand_front.png'), (-0.75, -0.55, 0.45), 'Stand from the front: panel plate with its four M3 holes')
    render(st, os.path.join(OUT, 'stand_only.png'), (0.7, -0.6, 0.5), 'Stand on its own (printed part)')
    # numbers for the notes
    top = (F0[0] + PANEL_H * U2[0], F0[1] + PANEL_H * U2[1])
    com = (F0[0] + 64 * U2[0] + 7.25 * B2[0], F0[1] + 64 * U2[1] + 7.25 * B2[1])
    print('solids: stand %d, panel %d, board %d, cables %d' % (len(st), len(pn), len(bd), len(cb)))
    print('panel top edge at x=%.1f z=%.1f; panel centre of mass at x=%.1f (base spans 0..%.0f)' % (top[0], top[1], com[0], BASE_DEPTH))
    print('back plate angle from the desk: %.1f deg' % math.degrees(math.atan2(Dv[2], -Dv[0])))


if __name__ == '__main__':
    main()
