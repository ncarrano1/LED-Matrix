"""Small engine for writing KiCad 10 schematics with explicit wires.

All coordinates are in mm on a 1.27 mm grid. Pins are looked up from the
real library symbols, so wires always land on pin ends.
"""
import math, uuid, os
from sexp import parse, dump, find, first, Q
import symlib

PROJECT = 'led_matrix_driver'
NS = uuid.UUID('6f1d1c7e-3c53-4e59-9d0b-0a64c6f0e001')
FS = 1.27


def uid(*parts):
    return Q(str(uuid.uuid5(NS, '/'.join(str(p) for p in parts))))


def g(v):
    r = round(v / 1.27)
    assert abs(r * 1.27 - v) < 1e-6, 'off grid: %r' % v
    return round(r * 1.27, 4)


def num(v):
    s = ('%.4f' % v).rstrip('0').rstrip('.')
    return s if s not in ('-0', '') else '0'


def xform(px, py, rot):
    """Library point (y up) -> sheet offset (y down) for a symbol rotation."""
    xs, ys = px, -py
    t = math.radians(rot)
    c, s = round(math.cos(t)), round(math.sin(t))
    return (xs * c + ys * s, -xs * s + ys * c)


DIRS = {'R': (1, 0), 'L': (-1, 0), 'U': (0, -1), 'D': (0, 1)}


def effects(size=FS, justify=None, hide=False, bold=False):
    font = ['font', ['size', num(size), num(size)]]
    if bold:
        font.append(['bold', 'yes'])
    e = ['effects', font]
    if justify:
        e.append(['justify'] + justify.split())
    if hide:
        e.append(['hide', 'yes'])
    return e


class Comp:
    def __init__(self, ref, lib_id, x, y, rot, pins):
        self.ref, self.lib_id, self.x, self.y, self.rot = ref, lib_id, x, y, rot
        self.pins = pins

    def _pt(self, p):
        dx, dy = xform(p['x'], p['y'], self.rot)
        return (g(self.x + dx), g(self.y + dy))

    def n(self, number):
        for p in self.pins:
            if p['number'] == str(number):
                return self._pt(p)
        raise KeyError('%s has no pin number %s' % (self.ref, number))

    def p(self, name):
        m = [p for p in self.pins if p['name'] == name]
        pts = {self._pt(p) for p in m}
        if len(pts) != 1:
            raise KeyError('%s pin name %s matches %d positions' % (self.ref, name, len(pts)))
        return pts.pop()


class Sch:
    def __init__(self, fname, title, page, path, parts, paper='A4', rev='0.1', date='2026-11-28'):
        self.fname, self.title, self.page, self.path = fname, title, page, path
        self.parts = parts
        self.paper, self.rev, self.date = paper, rev, date
        self.libsyms = {}
        self.items = []
        self.wires = []
        self.pinpts = []
        self.comps = {}
        self.npwr = 0
        self.uuid = uid('sheetfile', fname)
        self.extra_libs = {}

    # ---- library
    def _lib(self, lib_id):
        if lib_id not in self.libsyms:
            if lib_id in self.extra_libs:
                self.libsyms[lib_id] = self.extra_libs[lib_id]
            else:
                self.libsyms[lib_id] = symlib.load(lib_id)
        return self.libsyms[lib_id]

    # ---- symbols
    def place(self, lib_id, ref, value, x, y, rot=0, footprint='', fields=None, ref_at=None, val_at=None,
              hide_ref=False, hide_val=False, in_bom=True, on_board=True, field_angle=0):
        x, y = g(x), g(y)
        lib = self._lib(lib_id)
        pins = symlib.pins(lib)
        c = Comp(ref, lib_id, x, y, rot, pins)
        lp = {p[1]: p for p in find(lib, 'property')}

        def libpos(name, default):
            p = lp.get(name)
            if p is None:
                return default
            at = first(p, 'at')
            return (x + float(at[1]), y - float(at[2]), None)

        def prop(name, val, pos, hide=False, just=None, angle=0):
            px, py = pos[0], pos[1]
            return ['property', Q(name), Q(val), ['at', num(px), num(py), num(angle)],
                    effects(justify=just, hide=hide)]

        rpos = ref_at or libpos('Reference', (x, y - 2.54, None))
        vpos = val_at or libpos('Value', (x, y + 2.54, None))
        rj = rpos[2] if len(rpos) > 2 else None
        vj = vpos[2] if len(vpos) > 2 else None
        if ref_at is None and rot == 0:
            j = first(first(lp['Reference'], 'effects'), 'justify') if 'Reference' in lp else None
            rj = ' '.join(j[1:]) if j else None
        if val_at is None and rot == 0:
            j = first(first(lp['Value'], 'effects'), 'justify') if 'Value' in lp else None
            vj = ' '.join(j[1:]) if j else None
        if rot in (90, 180):
            # KiCad mirrors horizontal justification for symbols rotated 90 or 180
            flip = {'left': 'right', 'right': 'left', None: None}
            rj, vj = flip.get(rj, rj), flip.get(vj, vj)
        s = ['symbol', ['lib_id', Q(lib_id)], ['at', num(x), num(y), num(rot)], ['unit', '1'],
             ['exclude_from_sim', 'no'], ['in_bom', 'yes' if in_bom else 'no'],
             ['on_board', 'yes' if on_board else 'no'], ['dnp', 'no'],
             ['uuid', uid(self.fname, 'sym', ref)],
             prop('Reference', ref, rpos, hide_ref, rj, field_angle),
             prop('Value', value, vpos, hide_val, vj, field_angle),
             prop('Footprint', footprint, (x, y), True),
             prop('Datasheet', '', (x, y), True),
             prop('Description', str(first(lp['Description'], 'at') and lp['Description'][2]) if 'Description' in lp else '', (x, y), True)]
        for k, v in (fields or {}).items():
            s.append(prop(k, v, (x, y), True))
        seen = set()
        for p in pins:
            if p['number'] in seen:
                continue
            seen.add(p['number'])
            s.append(['pin', Q(p['number']), ['uuid', uid(self.fname, 'pin', ref, p['number'])]])
        s.append(['instances', ['project', Q(PROJECT), ['path', Q(self.path), ['reference', Q(ref)], ['unit', '1']]]])
        self.items.append(s)
        for p in pins:
            self.pinpts.append(c._pt(p))
        self.comps[ref] = c
        return c

    def sym(self, ref, x, y, rot=0, **kw):
        """Place a BOM part defined in the parts table."""
        d = self.parts[ref]
        fields = {'LCSC': d.get('lcsc', ''), 'MPN': d.get('mpn', '')}
        return self.place(d['lib'], ref, d['value'], x, y, rot, d.get('fp', ''), fields,
                          in_bom=d.get('bom', True), **kw)

    def two(self, ref, p, d, start=None, style=None, span=None):
        """Place a 2-pin part with one pin at p, body running in direction d.
        Returns the point of the far pin."""
        part = self.parts[ref]
        lib = self._lib(part['lib'])
        pins = symlib.pins(lib)
        nums = sorted({q['number'] for q in pins})
        assert len(nums) == 2, ref
        a = start or nums[0]
        b = [q for q in nums if q != a][0]
        pa = [q for q in pins if q['number'] == a][0]
        pb = [q for q in pins if q['number'] == b][0]
        dx, dy = DIRS[d]
        for rot in (0, 90, 180, 270):
            ax, ay = xform(pa['x'], pa['y'], rot)
            bx, by = xform(pb['x'], pb['y'], rot)
            vx, vy = bx - ax, by - ay
            L = abs(vx) + abs(vy)
            if abs(vx - dx * L) < 1e-6 and abs(vy - dy * L) < 1e-6:
                break
        else:
            raise ValueError(ref)
        x, y = p[0] - ax, p[1] - ay
        cx, cy = p[0] + dx * L / 2, p[1] + dy * L / 2
        fa = 0
        if d in 'UD':
            off = 3.6 if 'LED' in part['lib'] or 'SW' in part['lib'] else 2.8
            if style == 'left':
                ra, va = (cx - off, cy - 1.1, 'right'), (cx - off, cy + 1.1, 'right')
            else:
                ra, va = (cx + off, cy - 1.1, 'left'), (cx + off, cy + 1.1, 'left')
        else:
            if style == 'inline':
                ra, va = (cx - 2.9, cy - 1.2, 'right'), (cx + 2.9, cy - 1.2, 'left')
            else:
                o = 3.3 if 'SW' in part['lib'] else (3.5 if 'LED' in part['lib'] else 2.6)
                ra, va = (cx, cy - o, None), (cx, cy + o, None)
        self.sym(ref, x, y, rot, ref_at=ra, val_at=va, field_angle=self.FA.get(rot, 0))
        return (g(p[0] + dx * L), g(p[1] + dy * L))

    FA = {0: 0, 90: 90, 180: 0, 270: 90}

    # ---- power symbols
    def pwr(self, name, p, d='U', hide=False):
        """Power symbol with its pin at p. d is the direction the symbol points."""
        self.npwr += 1
        ref = '#PWR%02d%02d' % (self.page, self.npwr)
        natural = 'D' if name.startswith('GND') else 'U'
        order = ['U', 'L', 'D', 'R']
        rot = ((order.index(d) - order.index(natural)) % 4) * 90
        off = {'U': (0, -4.3, None), 'D': (0, 4.3, None), 'L': (-4.0, 0, 'right'), 'R': (4.0, 0, 'left')}[d]
        self.place('power:' + name, ref, name, p[0], p[1], rot, hide_ref=True, hide_val=hide,
                   ref_at=(p[0], p[1], None), val_at=(p[0] + off[0], p[1] + off[1], off[2]),
                   field_angle=self.FA.get(rot, 0))
        return p

    def gnd(self, p, d='D'):
        return self.pwr('GND', p, d, hide=True)

    def flag(self, p, d='U'):
        self.npwr += 1
        ref = '#FLG%02d%02d' % (self.page, self.npwr)
        rot = {'U': 0, 'L': 90, 'D': 180, 'R': 270}[d]
        off = {'U': (0, -4.6, None), 'D': (0, 4.6, None), 'L': (-3.4, 0, 'right'), 'R': (3.4, 0, 'left')}[d]
        self.place('power:PWR_FLAG', ref, 'PWR_FLAG', p[0], p[1], rot, hide_ref=True,
                   ref_at=(p[0], p[1], None), val_at=(p[0] + off[0], p[1] + off[1], off[2]),
                   field_angle=self.FA.get(rot, 0))

    # ---- wiring
    def w(self, *pts):
        pts = [(g(x), g(y)) for x, y in pts]
        for a, b in zip(pts, pts[1:]):
            assert a[0] == b[0] or a[1] == b[1], 'diagonal wire %r %r' % (a, b)
            if a != b:
                self.wires.append((a, b))
        return pts[-1]

    def nc(self, p):
        self.items.append(['no_connect', ['at', num(p[0]), num(p[1])], ['uuid', uid(self.fname, 'nc', p)]])

    def label(self, name, p, rot=0):
        just = 'left bottom' if rot in (0, 90) else 'right bottom'
        self.items.append(['label', Q(name), ['at', num(g(p[0])), num(g(p[1])), num(rot)],
                           effects(justify=just), ['uuid', uid(self.fname, 'label', name, p)]])

    def hl(self, name, p, shape, side):
        """Hierarchical label at p. side='L': text extends left of p."""
        rot, just = (180, 'right') if side == 'L' else (0, 'left')
        self.items.append(['hierarchical_label', Q(name), ['shape', shape],
                           ['at', num(g(p[0])), num(g(p[1])), num(rot)],
                           effects(justify=just), ['uuid', uid(self.fname, 'hl', name)]])
        self.pinpts.append((g(p[0]), g(p[1])))

    def text(self, s, x, y, size=1.5, bold=False):
        self.items.append(['text', Q(s), ['exclude_from_sim', 'no'], ['at', num(x), num(y), '0'],
                           effects(size=size, justify='left bottom', bold=bold),
                           ['uuid', uid(self.fname, 'text', s, x, y)]])

    def box(self, x1, y1, x2, y2):
        self.items.append(['rectangle', ['start', num(x1), num(y1)], ['end', num(x2), num(y2)],
                           ['stroke', ['width', '0.15'], ['type', 'dash']], ['fill', ['type', 'none']],
                           ['uuid', uid(self.fname, 'box', x1, y1, x2, y2)]])

    # ---- output
    def _junctions(self):
        ends = {}
        for a, b in self.wires:
            ends[a] = ends.get(a, 0) + 1
            ends[b] = ends.get(b, 0) + 1
        pinset = set(self.pinpts)
        js = set()

        def interior(p):
            for a, b in self.wires:
                if a[0] == b[0] == p[0] and min(a[1], b[1]) < p[1] < max(a[1], b[1]):
                    return True
                if a[1] == b[1] == p[1] and min(a[0], b[0]) < p[0] < max(a[0], b[0]):
                    return True
            return False
        for p, n in ends.items():
            if n >= 3 or (n >= 2 and p in pinset) or interior(p):
                js.add(p)
        for p in pinset:
            if interior(p):
                js.add(p)
        return sorted(js)

    def tree(self):
        t = ['kicad_sch', ['version', '20260101'], ['generator', Q('eeschema')], ['generator_version', Q('10.0')],
             ['uuid', self.uuid], ['paper', Q(self.paper)],
             ['title_block', ['title', Q(self.title)], ['date', Q(self.date)], ['rev', Q(self.rev)],
              ['comment', '1', Q('led_matrix_driver: STM32F411 HUB75 64x64 LED panel driver')]],
             ['lib_symbols'] + [self.libsyms[k] for k in sorted(self.libsyms)]]
        for p in self._junctions():
            t.append(['junction', ['at', num(p[0]), num(p[1])], ['diameter', '0'], ['color', '0', '0', '0', '0'],
                      ['uuid', uid(self.fname, 'j', p)]])
        for i, (a, b) in enumerate(self.wires):
            t.append(['wire', ['pts', ['xy', num(a[0]), num(a[1])], ['xy', num(b[0]), num(b[1])]],
                      ['stroke', ['width', '0'], ['type', 'default']], ['uuid', uid(self.fname, 'w', a, b, i)]])
        t += self.items
        return t

    def save(self, outdir, sheet_instances=None):
        t = self.tree()
        if sheet_instances:
            t.append(sheet_instances)
        open(os.path.join(outdir, self.fname), 'w').write(dump(t) + '\n')
