"""Simple STEP models for the parts KiCad's 3D library does not cover.

Each model is a set of coloured boxes sized from the footprint and the
part's published outline. They are for board previews and enclosure
checks, not manufacturer-exact geometry.

Coordinates: mm, origin at the footprint origin, x to the right, y up
(the opposite of the footprint's y), z up from the board surface.
"""
import os

GREY, WHITE, BLACK, METAL, GREEN = (0.35, 0.35, 0.35), (0.92, 0.92, 0.88), (0.1, 0.1, 0.1), (0.78, 0.78, 0.8), (0.15, 0.3, 0.2)


class Step:
    def __init__(self, name):
        self.name = name
        self.lines = []
        self.n = 0
        self.solids = []

    def add(self, text):
        self.n += 1
        self.lines.append('#%d=%s;' % (self.n, text))
        return self.n

    def pt(self, p):
        return self.add("CARTESIAN_POINT('',(%.5f,%.5f,%.5f))" % p)

    def dirn(self, d):
        return self.add("DIRECTION('',(%.1f,%.1f,%.1f))" % d)

    def box(self, x1, x2, y1, y2, z1, z2, colour):
        xs, ys, zs = (min(x1, x2), max(x1, x2)), (min(y1, y2), max(y1, y2)), (min(z1, z2), max(z1, z2))
        V = {}
        P = {}
        for i in (0, 1):
            for j in (0, 1):
                for k in (0, 1):
                    P[(i, j, k)] = (xs[i], ys[j], zs[k])
                    V[(i, j, k)] = self.add("VERTEX_POINT('',#%d)" % self.pt(P[(i, j, k)]))
        E = {}

        def edge(a, b, d):
            line = self.add("LINE('',#%d,#%d)" % (self.pt(P[a]), self.add("VECTOR('',#%d,1.0)" % self.dirn(d))))
            return self.add("EDGE_CURVE('',#%d,#%d,#%d,.T.)" % (V[a], V[b], line))
        for j in (0, 1):
            for k in (0, 1):
                E[('x', j, k)] = edge((0, j, k), (1, j, k), (1, 0, 0))
        for i in (0, 1):
            for k in (0, 1):
                E[('y', i, k)] = edge((i, 0, k), (i, 1, k), (0, 1, 0))
        for i in (0, 1):
            for j in (0, 1):
                E[('z', i, j)] = edge((i, j, 0), (i, j, 1), (0, 0, 1))
        faces = [
            ((0, 0, 1), (0, 0, zs[1]), (1, 0, 0), [(('x', 0, 1), 1), (('y', 1, 1), 1), (('x', 1, 1), 0), (('y', 0, 1), 0)]),
            ((0, 0, -1), (0, 0, zs[0]), (1, 0, 0), [(('y', 0, 0), 1), (('x', 1, 0), 1), (('y', 1, 0), 0), (('x', 0, 0), 0)]),
            ((1, 0, 0), (xs[1], 0, 0), (0, 1, 0), [(('y', 1, 0), 1), (('z', 1, 1), 1), (('y', 1, 1), 0), (('z', 1, 0), 0)]),
            ((-1, 0, 0), (xs[0], 0, 0), (0, 1, 0), [(('z', 0, 0), 1), (('y', 0, 1), 1), (('z', 0, 1), 0), (('y', 0, 0), 0)]),
            ((0, 1, 0), (0, ys[1], 0), (1, 0, 0), [(('z', 0, 1), 1), (('x', 1, 1), 1), (('z', 1, 1), 0), (('x', 1, 0), 0)]),
            ((0, -1, 0), (0, ys[0], 0), (1, 0, 0), [(('x', 0, 0), 1), (('z', 1, 0), 1), (('x', 0, 1), 0), (('z', 0, 0), 0)]),
        ]
        fids = []
        for normal, origin, ref, loop in faces:
            oes = [self.add("ORIENTED_EDGE('',*,*,#%d,%s)" % (E[e], '.T.' if s else '.F.')) for e, s in loop]
            el = self.add("EDGE_LOOP('',(%s))" % ','.join('#%d' % o for o in oes))
            fb = self.add("FACE_OUTER_BOUND('',#%d,.T.)" % el)
            ax = self.add("AXIS2_PLACEMENT_3D('',#%d,#%d,#%d)" % (self.pt(tuple(float(v) for v in origin)),
                                                               self.dirn(tuple(float(v) for v in normal)),
                                                               self.dirn(tuple(float(v) for v in ref))))
            pl = self.add("PLANE('',#%d)" % ax)
            fids.append(self.add("ADVANCED_FACE('',(#%d),#%d,.T.)" % (fb, pl)))
        sh = self.add("CLOSED_SHELL('',(%s))" % ','.join('#%d' % f for f in fids))
        solid = self.add("MANIFOLD_SOLID_BREP('',#%d)" % sh)
        self.solids.append((solid, colour))

    def write(self, path):
        a = self.add
        ctx_app = a("APPLICATION_CONTEXT('automotive design')")
        a("APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,#%d)" % ctx_app)
        pc = a("PRODUCT_CONTEXT('',#%d,'mechanical')" % ctx_app)
        prod = a("PRODUCT('%s','%s','',(#%d))" % (self.name, self.name, pc))
        pdf = a("PRODUCT_DEFINITION_FORMATION('','',#%d)" % prod)
        pdc = a("PRODUCT_DEFINITION_CONTEXT('part definition',#%d,'design')" % ctx_app)
        pd = a("PRODUCT_DEFINITION('design','',#%d,#%d)" % (pdf, pdc))
        pds = a("PRODUCT_DEFINITION_SHAPE('','',#%d)" % pd)
        lu = a("(LENGTH_UNIT()NAMED_UNIT(*)SI_UNIT(.MILLI.,.METRE.))")
        au = a("(NAMED_UNIT(*)PLANE_ANGLE_UNIT()SI_UNIT($,.RADIAN.))")
        su = a("(NAMED_UNIT(*)SI_UNIT($,.STERADIAN.)SOLID_ANGLE_UNIT())")
        unc = a("UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-06),#%d,'distance_accuracy_value','')" % lu)
        ctx = a("(GEOMETRIC_REPRESENTATION_CONTEXT(3)GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((#%d))"
                "GLOBAL_UNIT_ASSIGNED_CONTEXT((#%d,#%d,#%d))REPRESENTATION_CONTEXT('',''))" % (unc, lu, au, su))
        ax = a("AXIS2_PLACEMENT_3D('',#%d,#%d,#%d)" % (self.pt((0., 0., 0.)), self.dirn((0., 0., 1.)), self.dirn((1., 0., 0.))))
        rep = a("ADVANCED_BREP_SHAPE_REPRESENTATION('',(#%d,%s),#%d)" % (ax, ','.join('#%d' % s for s, _ in self.solids), ctx))
        a("SHAPE_DEFINITION_REPRESENTATION(#%d,#%d)" % (pds, rep))
        styled = []
        for solid, c in self.solids:
            col = a("COLOUR_RGB('',%.3f,%.3f,%.3f)" % c)
            fa = a("FILL_AREA_STYLE_COLOUR('',#%d)" % col)
            fs = a("FILL_AREA_STYLE('',(#%d))" % fa)
            ssf = a("SURFACE_STYLE_FILL_AREA(#%d)" % fs)
            sss = a("SURFACE_SIDE_STYLE('',(#%d))" % ssf)
            ssu = a("SURFACE_STYLE_USAGE(.BOTH.,#%d)" % sss)
            psa = a("PRESENTATION_STYLE_ASSIGNMENT((#%d))" % ssu)
            styled.append(a("STYLED_ITEM('',(#%d),#%d)" % (psa, solid)))
        a("MECHANICAL_DESIGN_GEOMETRIC_PRESENTATION_REPRESENTATION('',(%s),#%d)" % (','.join('#%d' % s for s in styled), ctx))
        head = ("ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('led_matrix_driver simple outline model'),'2;1');\n"
                "FILE_NAME('%s.step','2026-11-28T00:00:00',(''),(''),'led_matrix_driver tools','','');\n"
                "FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\nENDSEC;\nDATA;\n" % self.name)
        open(path, 'w').write(head + '\n'.join(self.lines) + '\nENDSEC;\nEND-ISO-10303-21;\n')


def build(outdir):
    os.makedirs(outdir, exist_ok=True)
    made = {}
    # --- F1: 2920 PTC fuse, 7.3 x 5.1 x 1.5 mm, terminals at both ends
    s = Step('Fuse_2920_PTC')
    s.box(-2.9, 2.9, -2.55, 2.55, 0.05, 1.5, GREEN)
    for sx in (-1, 1):
        s.box(sx * 2.9, sx * 3.65, -2.55, 2.55, 0.0, 1.5, METAL)
    made['Fuse_2920_7451Metric'] = 'Fuse_2920_PTC.step'; s.write(os.path.join(outdir, made['Fuse_2920_7451Metric']))
    # --- J2: JST B4P-VH, origin at pin 1, pins along +x at 3.96 mm.
    # Footprint body: x -1.95..13.83, y -2.0..+4.8 (footprint y is down, so model y = -4.8..+2.0)
    s = Step('JST_B4P-VH')
    # The locking wall is the strip at footprint y -2.0..-3.7 (model y +2.0..+3.7), 2 mm from the pins; the open
    # side of the base is the 4.8 mm side. JLCPCB's footprint and 3D model for C160317 show the same.
    s.box(-1.95, 13.83, -4.8, 2.0, 0.0, 3.3, WHITE)             # base
    s.box(-0.75, 12.63, 2.0, 3.7, 0.0, 9.4, WHITE)              # locking wall
    for i in range(4):
        x = 3.96 * i
        s.box(x - 0.57, x + 0.57, -0.57, 0.57, -3.4, 8.5, METAL)
    made['JST_VH_B4P-VH_1x04_P3.96mm_Vertical'] = 'JST_B4P-VH.step'; s.write(os.path.join(outdir, 'JST_B4P-VH.step'))
    # --- J4: HRO TYPE-C-31-M-12, shell 8.94 wide, 7.35 deep, 3.26 high; opening toward footprint +y (model -y)
    s = Step('USB_C_HRO_TYPE-C-31-M-12')
    s.box(-4.47, 4.47, -4.2, 3.15, 0.0, 0.3, METAL)             # floor
    s.box(-4.47, 4.47, -4.2, 3.15, 2.96, 3.26, METAL)           # roof
    s.box(-4.47, -4.17, -4.2, 3.15, 0.3, 2.96, METAL)           # side walls
    s.box(4.17, 4.47, -4.2, 3.15, 0.3, 2.96, METAL)
    s.box(-4.17, 4.17, 2.6, 3.15, 0.3, 2.96, BLACK)             # back
    s.box(-3.35, 3.35, -3.6, 2.6, 1.28, 1.98, BLACK)            # tongue
    made['USB_C_Receptacle_HRO_TYPE-C-31-M-12'] = 'USB_C_HRO_TYPE-C-31-M-12.step'
    s.write(os.path.join(outdir, made['USB_C_Receptacle_HRO_TYPE-C-31-M-12']))
    # --- SW1-3: XKB TS-1187A, 5.1 x 5.1 mm body, 1.5 mm high, four gull leads
    s = Step('SW_XKB_TS-1187A')
    s.box(-2.55, 2.55, -2.55, 2.55, 0.0, 1.0, BLACK)
    s.box(-2.55, 2.55, -2.55, 2.55, 1.0, 1.15, METAL)
    s.box(-1.4, 1.4, -1.4, 1.4, 1.15, 1.5, GREY)                # button (square stand-in for the round cap)
    for sx in (-1, 1):
        for sy in (-1, 1):
            s.box(sx * 2.55, sx * 3.45, sy * 1.85 - 0.3, sy * 1.85 + 0.3, 0.0, 0.25, METAL)
    made['SW_Push_1P1T_XKB_TS-1187A'] = 'SW_XKB_TS-1187A.step'; s.write(os.path.join(outdir, made['SW_Push_1P1T_XKB_TS-1187A']))
    return made


if __name__ == '__main__':
    import sys
    print(build(sys.argv[1] if len(sys.argv) > 1 else 'led_matrix_driver.3dshapes'))
