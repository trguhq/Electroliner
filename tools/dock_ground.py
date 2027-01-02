#!/usr/bin/env python3
"""The ground by dock walls (2 January 2027; the project owner, of Milwaukee's canals: "major jaggies under bridge in milwaukee"). The survey has the water's height in a canal and the land's beside it, and a net of 25 m runs from the one
to the other in a slope; but there the land lay level up to a wall. So every height that the main line's ground (src/gen/route_howard_dempster.cpp) has in the water between docks, or within 7 m of it (16 m, where it is the water's) and lower than the land about it, becomes
the land's own, carried over from bank to bank: the wide grid's corners, and the surveyed columns beside our track. The water itself is cut out of that ground when it is drawn (src/world.cpp, DOCKS, dock_walls).
The waters are the outlines of 1951 in data/valley_1951.json. To be run again after the route has been built anew, after tools/lakes_filled.py and before the scene; a second time it changes nothing to speak of.

  python3 tools/dock_ground.py [check]"""
import json, math, os, re, sys
import numpy as np
from scipy.sparse import lil_matrix
from scipy.sparse.linalg import spsolve
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); FILE = os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp'); NEAR, WATER = 7.0, 176.95      # (WATER: no land in the survey stands lower there; its rivers do, at 176.4 to 176.9)


def signed(P, q):
    """how far each place lies from an outline, less than 0 inside it"""
    a, b = P, np.roll(P, -1, 0); e = b - a; u = np.clip(((q[:, None] - a) * e).sum(2) / np.maximum((e * e).sum(1), 1e-9), 0, 1); d = np.hypot(*np.moveaxis(a + e * u[..., None] - q[:, None], 2, 0)).min(1); ins = np.zeros(len(q), bool)
    for (xa, za), (xb, zb) in zip(a, b):
        if za != zb: ins ^= ((za > q[:, 1]) != (zb > q[:, 1])) & (q[:, 0] < xa + (q[:, 1] - za) * (xb - xa) / (zb - za))
    return np.where(ins, -d, d)


def fill(h, off, near):
    """heights h at places in a net (near: each one's neighbours), off: how far each lies from the water; those in it, and those close by that stand lower than the land about them, by the mean of their neighbours'"""
    free = (off < NEAR) | ((off < 16) & (h < WATER)); sea = ~free & (h < WATER)      # (sea: water beyond the outlines, as the harbor's: it has no say)
    for _ in range(3):
        k = np.flatnonzero(free); no = -np.ones(len(h), int); no[k] = np.arange(len(k)); A = lil_matrix((len(k), len(k))); y = np.zeros(len(k))
        for c, i in enumerate(k):
            for j in near[i]:
                if sea[j]: continue
                A[c, c] += 1
                if no[j] >= 0: A[c, no[j]] -= 1
                else: y[c] += h[j]
            if not A[c, c]: A[c, c] = 1; y[c] = h[i]
        out = h.copy(); out[k] = spsolve(A.tocsr(), y); keep = free & (off >= 0) & (h >= out - 0.05)      # (a bank that stands as high already stays as it is)
        if not keep.any(): break
        free &= ~keep
    return out


def main(check):
    t = open(FILE).read(); meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(meta['lat0']))
    proj = lambda la, lo: (math.radians(lo - meta['lon0']) * meta['RN'] * cl, -math.radians(la - meta['lat0']) * meta['RM'])
    W = [np.array([proj(*p) for p in w['poly']]) for w in json.load(open(os.path.join(ROOT, 'data/valley_1951.json')))['water']]
    lo, hi = np.min([w.min(0) for w in W], 0) - 120, np.max([w.max(0) for w in W], 0) + 120; off = lambda q: np.min([signed(w, q) for w in W], 0)
    body = lambda n, pat: (lambda m: (m.start(1), [(m.start(1) + k.start(), m.start(1) + k.end()) for k in re.finditer(pat, m.group(1))]))(re.search(n + r'\[\]\s*=\s*\{(.*?)\}', t, re.S)); edits = []
    # the wide grid
    _, at = body('short grid', r'-?\d+'); num = lambda n: np.array([int(t[a:b]) for a, b in body(n, r'-?\d+')[1]]); g0, gn = num('grow0'), num('grown'); o = np.r_[0, np.cumsum(gn)]
    x0, z0, step, nx, nz, base = (float(q) for q in re.search(r'\n  (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d+), ([\d.]+)', t).groups())
    I = np.arange(int((lo[0] - x0) / step), int((hi[0] - x0) / step) + 2); J = np.arange(int((lo[1] - z0) / step), int((hi[1] - z0) / step) + 2);
    J = J[(J >= 0) & (J < nz)]; I = I[(I >= g0[J].max()) & (I < (g0 + gn)[J].min())]; q = np.array([(x0 + i * step, z0 + j * step) for j in J for i in I]); place = np.array([o[j] + i - g0[j] for j in J for i in I]); h = np.array([int(t[slice(*at[k])]) for k in place]) * 0.1 + base; n, d = len(I), off(q)
    near = [[k + s for s, ok in ((1, k % n < n - 1), (-1, k % n > 0), (n, k + n < len(h)), (-n, k >= n)) if ok] for k in range(len(h))]
    new = fill(h, d, near); k = np.abs(new - h) > 0.05; print('wide grid: %d corners of %d by the canals, raised by %.1f m in the middle of them, at most %.1f; lowered by at most %.1f' % (k.sum(), (d < NEAR).sum(), np.median((new - h)[k]) if k.any() else 0, (new - h).max(), max(0, (h - new).max())))
    edits += [(at[place[i]], str(int(round((new[i] - base) * 10)))) for i in np.flatnonzero(k)]
    # the surveyed columns beside our track: rows of 5 m, eight columns
    L = np.load(os.path.join(ROOT, 'build/route_line.npy'))[:, :2]; offs = [float(v) for v in re.search(r'short offs\[\]\s*=\s*\{(.*?)\}|float offs\[\]\s*=\s*\{(.*?)\}', t, re.S).group(0).split('{')[1].rstrip('}').split(',')]; nc = len(offs)
    _, ag = body('float ground', r'-?\d+(?:\.\d+)?'); rows = np.flatnonzero((L > lo).all(1) & (L < hi).all(1)); rows = np.arange(rows.min(), rows.max() + 1); T = np.gradient(L, axis=0); T /= np.hypot(*T.T)[:, None]; R = np.c_[-T[:, 1], T[:, 0]]      # (to the right of the way north)
    q = np.array([L[i] + R[i] * v for i in rows for v in offs]); h = np.array([float(t[slice(*ag[i * nc + c])]) for i in rows for c in range(nc)]); d = off(q)
    near = [[k + s for s, ok in ((1, k % nc < nc - 1), (-1, k % nc > 0), (nc, k + nc < len(h)), (-nc, k >= nc)) if ok] for k in range(len(h))]
    new = fill(h, d, near); k = np.abs(new - h) > 0.02; print('beside our track: %d heights of %d, raised by %.1f m in the middle of them, at most %.1f' % (k.sum(), (d < NEAR).sum(), np.median((new - h)[k]) if k.any() else 0, (new - h).max()))
    edits += [(ag[rows[i // nc] * nc + i % nc], '%.2f' % new[i]) for i in np.flatnonzero(k)]
    if check or not edits: return 1 if check and edits else 0
    out, k = [], 0
    for (a, b), v in sorted(edits): out.append(t[k:a]); out.append(v); k = b
    open(FILE, 'w').write(''.join(out) + t[k:]); return 0


if __name__ == '__main__': sys.exit(main('check' in sys.argv[1:]))
