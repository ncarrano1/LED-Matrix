#!/usr/bin/env python3
"""Compare the schematic's real netlist (from kicad-cli) with intended_nets.txt."""
import os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import parse, find, first
HERE = os.path.dirname(os.path.abspath(__file__))
PRJ = os.path.dirname(HERE)
CLI = '/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli'
NONPOLAR = re.compile(r'^(R\d+|C(?!1$|2$|8$)\d+|FB\d+|F\d+|SW\d+|Y\d+|TP\d+)$')

def norm(ref, pin):
    return ref if NONPOLAR.match(ref) else '%s.%s' % (ref, pin)

def actual():
    out = os.path.join(HERE, '_check.net')
    subprocess.run([CLI, 'sch', 'export', 'netlist', '--format', 'kicadsexpr', '-o', out,
                    os.path.join(PRJ, 'led_matrix_driver.kicad_sch')], check=True, capture_output=True)
    t = parse(open(out).read())
    nets = {}
    for n in find(first(t, 'nets'), 'net'):
        name = str(first(n, 'name')[1])
        nodes = sorted(norm(str(first(x, 'ref')[1]), str(first(x, 'pin')[1])) for x in find(n, 'node'))
        nets[name] = nodes
    comps = {str(first(c, 'ref')[1]) for c in find(first(t, 'components'), 'comp')}
    return nets, comps

def intended():
    nets = {}
    for line in open(os.path.join(HERE, 'intended_nets.txt')):
        line = line.split('#')[0].strip()
        if line:
            k, v = line.split(':')
            nets[k.strip()] = sorted(v.split())
    return nets

def main():
    act, comps = actual()
    want = intended()
    nc = set(want.pop('NC'))
    ok = True
    a_sets = {frozenset(v): k for k, v in act.items() if len(v) > 1}
    singles = {v[0]: k for k, v in act.items() if len(v) == 1}
    for name, nodes in want.items():
        fs = frozenset(nodes)
        if len(set(nodes)) != len(nodes) and False:
            pass
        if fs in a_sets:
            del a_sets[fs]
        else:
            ok = False
            best = max(act.items(), key=lambda kv: len(set(kv[1]) & fs))
            print('MISMATCH %-14s closest actual net %s' % (name, best[0]))
            print('    missing from schematic:', sorted(fs - set(best[1])))
            print('    extra in schematic:   ', sorted(set(best[1]) - fs))
    for fs, k in a_sets.items():
        ok = False
        print('UNEXPECTED net', k, sorted(fs))
    if set(singles) != nc:
        ok = False
        print('single-pin nets not in NC list:', sorted(set(singles) - nc))
        print('NC pins that are connected:    ', sorted(nc - set(singles)))
    print('components in netlist:', len(comps))
    print('NETLIST MATCHES INTENT' if ok else 'NETLIST DIFFERS')
    return 0 if ok else 1

if __name__ == '__main__':
    sys.exit(main())
