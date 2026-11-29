"""Load symbols from KiCad's libraries, flattening 'extends'."""
import os, copy
from sexp import parse, find, first, Q
SYMDIR = '/Applications/KiCad/KiCad.app/Contents/SharedSupport/symbols'
_cache = {}
def _lib(lib):
    if lib not in _cache:
        tree = parse(open(os.path.join(SYMDIR, lib + '.kicad_sym')).read())
        _cache[lib] = {s[1]: s for s in find(tree, 'symbol')}
    return _cache[lib]
def load(lib_id):
    lib, name = lib_id.split(':')
    sym = copy.deepcopy(_lib(lib)[name])
    ext = first(sym, 'extends')
    if ext:
        parent = copy.deepcopy(_lib(lib)[ext[1]])
        props = {p[1]: p for p in find(sym, 'property')}
        out = [parent[0], Q(name)]
        for x in parent[2:]:
            if isinstance(x, list) and x[0] == 'property' and x[1] in props:
                out.append(props.pop(x[1]))
            elif isinstance(x, list) and x[0] == 'symbol':
                x[1] = Q(name + x[1][len(ext[1]):]); out.append(x)
            else:
                out.append(x)
        sym = out
    sym[1] = Q(lib_id)
    return sym
def pins(sym):
    """-> list of dict(name, number, x, y, angle, type, unit)"""
    res = []
    for sub in find(sym, 'symbol'):
        unit = int(sub[1].rsplit('_', 2)[1])
        for p in find(sub, 'pin'):
            at = first(p, 'at')
            res.append(dict(name=str(first(p, 'name')[1]), number=str(first(p, 'number')[1]),
                            x=float(at[1]), y=float(at[2]), angle=int(float(at[3])) if len(at) > 3 else 0,
                            type=p[1], unit=unit, hide=bool(first(p,'hide'))))
    return res
if __name__ == '__main__':
    import sys
    for lid in sys.argv[1:]:
        s = load(lid); ps = pins(s)
        print('==', lid, 'pins', len(ps), 'units', sorted({p['unit'] for p in ps}))
        for p in sorted(ps, key=lambda p: (p['unit'], p['angle'], -p['y'], p['x'])):
            print('  u%d %-4s %-22s (%7.2f,%7.2f) a%-3d %s%s' % (p['unit'], p['number'], p['name'], p['x'], p['y'], p['angle'], p['type'], ' HID' if p['hide'] else ''))
