#!/usr/bin/env python3
"""Fuse the stand's bodies into one watertight solid for 3D printing.

  tools/.venv/bin/python tools/mech_fuse.py

Needs manifold3d (installed in tools/.venv). Writes mech/stand.stl and
prints the checks a print service cares about.
"""
import os, sys, struct
import numpy as np
import manifold3d as m3
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mech

mech.CIRCLE_SEGMENTS = 64                      # smooth holes, bosses and pads in the printed part


def extrude(origin, ex, ey, ez, polys, z0, z1, grow=0.0):
    cs = m3.CrossSection(polys, m3.FillRule.EvenOdd)
    if grow:
        cs = cs.offset(grow, m3.JoinType.Miter, 4.0)
    body = m3.Manifold.extrude(cs, z1 - z0)
    o = (origin[0] + ez[0] * z0, origin[1] + ez[1] * z0, origin[2] + ez[2] * z0)
    mat = np.array([[ex[0], ey[0], ez[0], o[0]], [ex[1], ey[1], ez[1], o[1]], [ex[2], ey[2], ez[2], o[2]]], dtype=float)
    return body.transform(mat)


def build():
    """Union of the solid shapes, then every screw hole drilled through the result.
    Pads and bosses are sunk 0.3 mm into their plates so no two bodies merely touch."""
    solids, cutters = [], []
    for s in mech.stand():
        origin, ex, ey, ez, outer, holes, height = s.spec
        sink = 0.3 if ('pad' in s.name or 'boss' in s.name) else 0.0
        # the gusset, foot and top link are drawn exactly touching the plates; grow them 0.3 mm so they
        # bite into their neighbours instead (exactly coincident faces leave hairline seams in the mesh)
        grow = 0.3 if any(k in s.name for k in ('gusset', 'foot', 'top_link')) else 0.0
        solids.append(extrude(origin, ex, ey, ez, [outer], -sink, height, grow))
        for h in holes:
            cutters.append(extrude(origin, ex, ey, ez, [h], -12.0, height + 12.0))
    fused = solids[0]
    for p in solids[1:]:
        fused = fused + p
    drill = cutters[0]
    for c in cutters[1:]:
        drill = drill + c
    return solids, fused - drill


def write_stl(path, mesh):
    v = np.asarray(mesh.vert_properties, dtype=np.float64)[:, :3]
    t = np.asarray(mesh.tri_verts, dtype=np.int64)
    with open(path, 'wb') as f:
        f.write(b'led_matrix_driver stand, mm'.ljust(80, b' '))
        f.write(struct.pack('<I', len(t)))
        for a, b, c in t:
            n = np.cross(v[b] - v[a], v[c] - v[a]); l = np.linalg.norm(n)
            n = n / l if l else n
            f.write(struct.pack('<12fH', *n, *v[a], *v[b], *v[c], 0))
    return len(t)


def main():
    parts, fused = build()
    total_separate = sum(p.volume() for p in parts)
    pieces = fused.decompose()
    mesh = fused.to_mesh()
    out = os.path.join(mech.OUT, 'stand.stl')
    ntri = write_stl(out, mesh)
    bb = fused.bounding_box()
    print('bodies before fusing: %d   after fusing: %d' % (len(parts), len(pieces)))
    print('status:', fused.status(), '  genus:', fused.genus(), '  triangles:', ntri)
    print('volume: %.1f cm3 (sum of the separate bodies was %.1f cm3)' % (fused.volume() / 1000, total_separate / 1000))
    print('surface area: %.0f cm2' % (fused.surface_area() / 100))
    print('bounding box: %.1f x %.1f x %.1f mm' % (bb[3] - bb[0], bb[4] - bb[1], bb[5] - bb[2]))
    v = np.asarray(mesh.vert_properties)[:, :3]
    dup = len(v) - len(np.unique(np.round(v, 4), axis=0))
    print('points that coincide with another point (seams): %d' % dup)
    assert dup == 0, 'the mesh has coincident points: two surfaces touch without being joined'
    assert len(pieces) == 1, 'the stand did not fuse into one body'
    return 0


if __name__ == '__main__':
    sys.exit(main())
