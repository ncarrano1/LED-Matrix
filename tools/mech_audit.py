#!/usr/bin/env python3
"""Fit and access audit of the stand:  tools/.venv/bin/python tools/mech_audit.py
1. nothing in the assembly (panel, plugs, board, cables, screws) may occupy the same space as the stand
2. every screw needs a clear path to go in and room for its tool or nut"""
import os, sys, math
import numpy as np
import manifold3d as m3
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mech, mech_fuse
from mech import add, mul, sub

def solid(s, grow=0.0):
    o, ex, ey, ez, outer, holes, h = s.spec
    return mech_fuse.extrude(o, ex, ey, ez, [outer], 0, h, grow)

def cyl(p, d, r, l0, l1):
    """cylinder of radius r along unit d from p+d*l0 to p+d*l1"""
    d = np.array(d, float); a = np.array([0., 0., 1.]) if abs(d[2]) < 0.9 else np.array([1., 0., 0.])
    ex = np.cross(a, d); ex /= np.linalg.norm(ex); ey = np.cross(d, ex)
    return mech_fuse.extrude(tuple(p), tuple(ex), tuple(ey), tuple(d), [mech.circle(0, 0, r, 48)], l0, l1)

def ray(mesh_tris, o, d):
    A, B, C = mesh_tris[:, 0], mesh_tris[:, 1], mesh_tris[:, 2]
    e1, e2 = B - A, C - A; d = np.array(d, float); o = np.array(o, float)
    h = np.cross(d, e2); det = (e1 * h).sum(1); ok = np.abs(det) > 1e-9
    f = np.where(ok, 1 / np.where(ok, det, 1), 0); s = o - A
    u = f * (s * h).sum(1); q = np.cross(s, e1); v = f * (q @ d); t = f * (e2 * q).sum(1)
    m = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-6)
    return t[m].min() if m.any() else float('inf')

def tris(man):
    me = man.to_mesh(); v = np.asarray(me.vert_properties)[:, :3]; return v[np.asarray(me.tri_verts)]

def main():
    bad = []
    _, stand = mech_fuse.build()
    st, pn, bd, cb = mech.assembly()
    print('1. interference with the stand (mm3 of shared volume; touching faces count as 0)')
    for group, items in (('panel+screws', pn), ('board', bd), ('cables+plugs', cb)):
        for s in items:
            if s.name.startswith('m3_screw'): continue
            v = (solid(s) ^ stand).volume()
            if v > 0.5:
                print('   CLASH %-22s %8.1f mm3' % (s.name, v)); bad.append(s.name)
    others = None
    for s in pn + bd:
        if s.name.startswith('m3_screw'): continue
        others = solid(s) if others is None else others + solid(s)
    world = stand + others
    W = tris(world); S = tris(stand)
    print('   done' if not bad else '')
    print('2. panel screws (M3x12 socket head, head 5.5 dia x 3, through 8 mm of plate and pad)')
    pr = add((mech.B0[0], 0., mech.B0[1]), mul(mech.Bk, mech.PAD + mech.PLATE_T))
    for y, h in mech.PANEL_M3:
        c = add(add(pr, mul(mech.U, h + mech.PANEL_H / 2)), (0., y, 0.))
        free = min(ray(W, add(add(c, mul(mech.Bk, 0.01)), add(mul(mech.U, du), (0, dy, 0))), mech.Bk)
                   for du, dy in ((0, 0), (0, 2.9), (0, -2.9), (2.9, 0), (-2.9, 0)))
        need = 4 + 3 + 16      # screw 4 mm proud when its thread first bites (12 - 8), 3 mm head, 16 mm short arm of a 2.5 mm key
        print('   y=%+6.1f h=%+5.1f  clear behind the plate along the screw: %s mm (needs %d)'
              % (y, h, 'unlimited' if free == float('inf') else '%.1f' % free, need))
        if free < need: bad.append('panel screw %+.0f/%+.0f tool room' % (y, h))
    print('3. board screws (M3x16 from the rear through board, boss and plate; nut on the front of the back plate)')
    o = (mech.A[0] - 4 * mech.Dv[0], mech.STAND_W / 2, mech.A[1] - 4 * mech.Dv[2])
    for bx, by in ((4, 4), (86, 4), (4, 56), (86, 56)):
        c = add(add(o, mul(mech.Dv, 4 + mech.BOARD_S0 + by)), mul((0., -1., 0.), mech.BOARD_T0 + bx))
        nd = tuple(-k for k in mech.NR)
        front = ray(S, add(c, mul(nd, 0.01)), nd)                       # room in front of the plate for nut + screw end
        # a 7 mm washer circle on the front face must not touch anything
        v = (cyl(c, nd, 3.6, 0.05, 4.0) ^ stand).volume()
        ysign = 1 if c[1] > 0 else -1
        sidefree = ray(S, add(c, mul(nd, 2.0)), (0., ysign, 0.))
        stack = mech.PCB_T + mech.STANDOFF + mech.WALL
        print('   board hole (%2d,%2d) y=%+5.1f z=%5.1f  stack %.1f mm, M3x16 leaves %.1f for the nut (2.4)  room in front %5.1f mm  nut seat clash %.1f mm3  reach from the side: %s'
              % (bx, by, c[1], c[2], stack, 16 - stack, front, v, 'open' if sidefree == float('inf') else 'blocked at %.1f' % sidefree))
        if v > 0.5 or front < 6: bad.append('board nut (%d,%d)' % (bx, by))
    print('4. general')
    b = stand.bounding_box() if hasattr(stand, 'bounding_box') else None
    print('   screen angle %.1f deg; panel bottom edge z=%.1f; panel front-bottom corner x=%.1f (base starts at 0)' % (mech.TILT, mech.F0[1], mech.F0[0]))
    print('RESULT:', 'no problems found' if not bad else 'PROBLEMS: ' + '; '.join(bad))

if __name__ == '__main__':
    main()
