"""Wall thickness check on mech/stand.stl: from sample points on every triangle,
shoot a ray into the material and measure how far it travels before leaving."""
import struct, sys, numpy as np
def load(p):
    d = open(p, 'rb').read(); n = struct.unpack('<I', d[80:84])[0]
    t = np.frombuffer(d[84:], dtype=np.dtype([('n', '<3f4'), ('v', '<9f4'), ('a', '<u2')]), count=n)
    return t['v'].reshape(-1, 3, 3).astype(float)
def thickness(T, limit=0.8):
    A, B, C = T[:, 0], T[:, 1], T[:, 2]
    N = np.cross(B - A, C - A); area = np.linalg.norm(N, axis=1); N /= area[:, None]
    e1, e2 = B - A, C - A
    out = []
    ws = [(1/3, 1/3, 1/3), (.8, .1, .1), (.1, .8, .1), (.1, .1, .8), (.45, .45, .1), (.45, .1, .45), (.1, .45, .45)]
    for i in range(len(T)):
        for w in ws:
            o = w[0] * A[i] + w[1] * B[i] + w[2] * C[i]; d = -N[i]
            o = o + d * 1e-4
            h = np.cross(d, e2); det = (e1 * h).sum(1); ok = np.abs(det) > 1e-9
            f = np.where(ok, 1 / np.where(ok, det, 1), 0); s = o - A
            u = f * (s * h).sum(1); q = np.cross(s, e1); v = f * (q @ d); t = f * (e2 * q).sum(1)
            m = ok & (u >= -1e-9) & (v >= -1e-9) & (u + v <= 1 + 1e-9) & (t > 1e-6)
            if m.any():
                tt = t[m].min()
                if tt < limit: out.append((tt, o, N[i], area[i] / 2))
    return out
if __name__ == '__main__':
    T = load(sys.argv[1] if len(sys.argv) > 1 else 'mech/stand.stl')
    r = thickness(T, float(sys.argv[2]) if len(sys.argv) > 2 else 0.8)
    print('thin samples:', len(r))
    seen = set()
    for t, o, n, a in sorted(r, key=lambda x: x[0]):
        k = (round(t, 1), tuple(np.round(o / 4).astype(int)))
        if k in seen: continue
        seen.add(k)
        print('t=%.2f at (%.1f, %.1f, %.1f) normal (%.2f, %.2f, %.2f)' % (t, *o, *n))
