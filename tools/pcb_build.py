"""Create the PCB from the schematic netlist and tools/placement.py.

Run with KiCad's Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 tools/pcb_build.py
It writes led_matrix_driver.kicad_pcb with outline, footprints, nets and
placement, and no routing.
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pcbnew
from pcbnew import VECTOR2I, FromMM, ToMM
from sexp import parse, find, first
import placement as P
import step_models
MODELS = {}

PRJ = os.path.dirname(HERE)
FPDIR = '/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints'
LOCAL = os.path.join(PRJ, 'led_matrix_driver.pretty')
OX, OY = P.ORIGIN


def pt(x, y):
    return VECTOR2I(FromMM(OX + x), FromMM(OY + y))


def load_netlist():
    t = parse(open(os.path.join(HERE, '_check.net')).read())
    comps = {}
    for c in find(first(t, 'components'), 'comp'):
        ref = str(first(c, 'ref')[1])
        fields = {str(f[1][1]): (str(f[2]) if len(f) > 2 else '') for f in find(first(c, 'fields') or ['fields'], 'field')}
        sp = first(c, 'sheetpath')
        comps[ref] = dict(value=str(first(c, 'value')[1]), fp=str(first(c, 'footprint')[1]),
                          fields=fields, sheet=str(first(sp, 'tstamps')[1]), sheetname=str(first(sp, 'names')[1]),
                          uuid=str(first(c, 'tstamps')[1]),
                          desc=str(first(c, 'description')[1]) if first(c, 'description') else '')
    nets = {}
    for n in find(first(t, 'nets'), 'net'):
        name = str(first(n, 'name')[1])
        for x in find(n, 'node'):
            nets[(str(first(x, 'ref')[1]), str(first(x, 'pin')[1]))] = name
    return comps, nets


def make_local_footprints():
    """Barrel jack with the slot sizes of JLCPCB's own footprint for C381116
    (source: JLCEDA/EasyEDA Official Library, https://easyeda.com, https://lceda.cn/).
    KiCad's silkscreen is replaced by two side lines that stay clear of the longer pads
    and of the board edge."""
    from sexp import dump, Q
    os.makedirs(LOCAL, exist_ok=True)
    t = parse(open(FPDIR + '/Connector_BarrelJack.pretty/BarrelJack_Horizontal.kicad_mod').read())
    t[1] = Q('BarrelJack_XKB_DC-005-5A-2.0')
    spec = {'1': ((2.2, 4.7), (1.0, 3.5)), '2': ((2.2, 4.5), (1.0, 3.3)), '3': ((4.5, 2.2), (3.3, 1.0))}
    out = []
    for e in t:
        if isinstance(e, list) and e and e[0] in ('fp_line', 'fp_rect', 'fp_poly', 'fp_circle', 'fp_arc'):
            lay = first(e, 'layer')
            if lay and str(lay[1]) == 'F.SilkS':
                continue
        if isinstance(e, list) and e and e[0] == 'pad':
            size, drill = spec[str(e[1])]
            first(e, 'size')[1:] = [str(size[0]), str(size[1])]
            first(e, 'drill')[1:] = ['oval', str(drill[0]), str(drill[1])]
        out.append(e)
    for (x1, y1, x2, y2) in ((-12.6, -4.6, 0.6, -4.6), (-12.6, 4.6, -5.8, 4.6)):
        out.append(['fp_line', ['start', str(x1), str(y1)], ['end', str(x2), str(y2)],
                    ['stroke', ['width', '0.12'], ['type', 'solid']], ['layer', Q('F.SilkS')]])
    open(os.path.join(LOCAL, 'BarrelJack_XKB_DC-005-5A-2.0.kicad_mod'), 'w').write(dump(out) + '\n')
    open(os.path.join(PRJ, 'fp-lib-table'), 'w').write(
        '(fp_lib_table\n  (version 7)\n  (lib (name "led_matrix_driver")(type "KiCad")'
        '(uri "${KIPRJMOD}/led_matrix_driver.pretty")(options "")(descr "Project footprints"))\n)\n')


OVERRIDE = {'Connector_BarrelJack:BarrelJack_Horizontal': 'led_matrix_driver:BarrelJack_XKB_DC-005-5A-2.0'}


def outline(board):
    w, h, r = P.BOARD_W, P.BOARD_H, P.CORNER_R

    def seg(a, b):
        s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pt(*a)); s.SetEnd(pt(*b)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.1)); board.Add(s)

    def arc(c, start, mid, end):
        s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_ARC)
        s.SetArcGeometry(pt(*start), pt(*mid), pt(*end)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.1)); board.Add(s)
    k = r * (1 - 0.70710678)
    seg((r, 0), (w - r, 0)); seg((w, r), (w, h - r)); seg((w - r, h), (r, h)); seg((0, h - r), (0, r))
    arc(None, (0, r), (k, k), (r, 0)); arc(None, (w - r, 0), (w - k, k), (w, r))
    arc(None, (w, h - r), (w - k, h - k), (w - r, h)); arc(None, (r, h), (k, h - k), (0, h - r))


def place_refs(board):
    """Put each reference designator on the silkscreen beside its part, horizontal,
    0.8 mm high, where it does not touch another part, pad, text or the board edge."""
    H, TH = 0.8, 0.12
    mm = ToMM

    def box(bb):
        return (mm(bb.GetLeft()) - OX, mm(bb.GetTop()) - OY, mm(bb.GetRight()) - OX, mm(bb.GetBottom()) - OY)

    def hit(a, b, gap=0.1):
        return a[0] < b[2] + gap and b[0] < a[2] + gap and a[1] < b[3] + gap and b[1] < a[3] + gap
    fps = list(board.GetFootprints())
    court = {}
    for fp in fps:
        cy = fp.GetCourtyard(pcbnew.F_CrtYd)
        court[fp.GetReference()] = box(cy.BBox()) if cy.OutlineCount() else box(fp.GetBoundingBox(False))
    taken = []
    order = sorted(fps, key=lambda f: -(court[f.GetReference()][2] - court[f.GetReference()][0]) * (court[f.GetReference()][3] - court[f.GetReference()][1]))
    hidden = []
    for fp in order:
        ref = fp.GetReference()
        t = fp.Reference()
        t.SetTextSize(VECTOR2I(FromMM(H), FromMM(H))); t.SetTextThickness(FromMM(TH))
        t.SetTextAngleDegrees(0); t.SetKeepUpright(True)
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER); t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        if ref.startswith('H'):
            t.SetVisible(False); continue
        l, tp, r, b = court[ref]
        w = 0.85 * H * len(ref) + 0.3
        cx, cy_ = (l + r) / 2, (tp + b) / 2
        g = 0.15 + H / 2
        cands = [(cx, tp - g), (cx, b + g), (l - w / 2 - 0.15, cy_), (r + w / 2 + 0.15, cy_),
                 (l + w / 2, tp - g), (r - w / 2, tp - g), (l + w / 2, b + g), (r - w / 2, b + g),
                 (l - w / 2 - 0.15, tp + H / 2), (r + w / 2 + 0.15, tp + H / 2),
                 (l - w / 2 - 0.15, b - H / 2), (r + w / 2 + 0.15, b - H / 2)]
        for x, y in cands:
            tb = (x - w / 2, y - H / 2, x + w / 2, y + H / 2)
            if tb[0] < 0.6 or tb[1] < 0.6 or tb[2] > P.BOARD_W - 0.6 or tb[3] > P.BOARD_H - 0.6:
                continue
            if any(hit(tb, c, 0.0) for k, c in court.items()) or any(hit(tb, o, 0.3) for o in taken):
                continue
            t.SetPosition(pt(x, y)); taken.append(tb); break
        else:
            t.SetVisible(False); hidden.append(ref)
    if hidden:
        print('references hidden for lack of room:', hidden)


def build():
    comps, nets = load_netlist()
    make_local_footprints()
    global MODELS
    MODELS = step_models.build(os.path.join(PRJ, 'led_matrix_driver.3dshapes'))
    path = os.path.join(PRJ, 'led_matrix_driver.kicad_pcb')
    board = pcbnew.NewBoard(path)
    board.GetDesignSettings().SetBoardThickness(FromMM(1.6))
    netinfo = {}
    for name in sorted(set(nets.values())):
        ni = pcbnew.NETINFO_ITEM(board, name); board.Add(ni); netinfo[name] = ni
    outline(board)
    missing = []
    for ref in sorted(comps):
        c = comps[ref]
        fpid = OVERRIDE.get(c['fp'], c['fp'])
        lib, name = fpid.split(':')
        libdir = LOCAL if lib == 'led_matrix_driver' else '%s/%s.pretty' % (FPDIR, lib)
        fp = pcbnew.FootprintLoad(libdir, name)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        # 3D models: project models where KiCad's library has none, and the matching 7x7 QFN-48 for the MCU
        newmodel = None
        if name in MODELS:
            newmodel = '${KIPRJMOD}/led_matrix_driver.3dshapes/' + MODELS[name]
        elif name == 'QFN-48-1EP_7x7mm_P0.5mm_EP5.6x5.6mm':
            newmodel = '${KICAD10_3DMODEL_DIR}/Package_DFN_QFN.3dshapes/QFN-48-1EP_7x7mm_P0.5mm_EP5.15x5.15mm.step'
        if newmodel:
            fp.Models().clear()
            m = pcbnew.FP_3DMODEL(); m.m_Filename = newmodel
            fp.Models().push_back(m)
        fp.SetReference(ref); fp.SetValue(c['value'])
        fp.SetPath(pcbnew.KIID_PATH(c['sheet'] + c['uuid']))
        fp.SetSheetname(c['sheetname']);
        for k in ('LCSC', 'MPN', 'Description'):
            v = c['fields'].get(k, '') if k != 'Description' else c['desc']
            fp.SetField(k, v)
            for f in fp.GetFields():
                if f.GetName() == k:
                    f.SetVisible(False)
        if ref.startswith(('TP', 'H')):
            fp.SetAttributes(fp.GetAttributes() | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
        board.Add(fp)
        for pad in fp.Pads():
            n = nets.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(netinfo[n])
        if ref in P.PLACE:
            x, y, rot = P.PLACE[ref]
            fp.SetPosition(pt(x, y)); fp.SetOrientationDegrees(rot)
        else:
            missing.append(ref)
            fp.SetPosition(pt(-20, 5 * len(missing)))
    place_refs(board)
    pcbnew.SaveBoard(path, board)
    print('footprints:', len(comps), 'nets:', len(netinfo), 'unplaced:', missing)


if __name__ == '__main__':
    build()
