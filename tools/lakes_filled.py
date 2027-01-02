#!/usr/bin/env python3
"""The ground where a later time has dug: the lakes and basins that were not there about 1950 (data/streams_1950.json, 'not_in_1950' and 'dug_since') are filled in the main line's wide grid (src/gen/route_howard_dempster.cpp),
level from rim to rim (2 January 2027: eight lakes dug for gravel or for the floods, the Botanic Garden's, and a basin 12 m deep at Deerfield lay in the fields of 1950). Within the outline and 20 m about it each corner takes the
mean of its neighbours', from the land outside. To be run again after the route has been built anew, before tools/one_ground.py, tools/shore_land.py and the scene; a second time it changes nothing.

  python3 tools/lakes_filled.py [check]"""
import json, os, re, sys
import numpy as np
from scipy.sparse import lil_matrix
from scipy.sparse.linalg import spsolve
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); FILE = os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp'); ABOUT = 20.0


def main(check):
    t = open(FILE).read(); num = lambda n: re.search(n + r'\[\]\s*=\s*\{(.*?)\}', t, re.S); m = num('short grid'); body = m.group(1); at = [q.span() for q in re.finditer(r'-?\d+', body)]; v = np.array([int(body[a:b]) for a, b in at]); was = v.copy()
    g0, gn = (np.array([int(k) for k in re.findall(r'-?\d+', num(n).group(1))]) for n in ('grow0', 'grown')); off = np.r_[0, np.cumsum(gn)]; x0, z0, step, nx, nz, base = (float(q) for q in re.search(r'\n  (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d+), ([\d.]+), grid', t[t.rindex('const RouteData route_'):]).groups())
    d = json.load(open(os.path.join(ROOT, 'data/streams_1950.json'))); R = d['not_in_1950'] + d['dug_since']; of = {}
    for r in range(len(R)):                                     # the corners in each outline or near it, by row and column
        p = np.array(R[r]['ring'], float); i, j = np.meshgrid(np.arange(int((p[:, 0].min() - x0) / step) - 2, int((p[:, 0].max() - x0) / step) + 4), np.arange(int((p[:, 1].min() - z0) / step) - 2, int((p[:, 1].max() - z0) / step) + 4)); i, j = i.ravel(), j.ravel(); q = np.column_stack([x0 + i * step, z0 + j * step])
        a, b = p, np.roll(p, -1, 0); e = b - a; u = np.clip(((q[:, None] - a) * e).sum(2) / np.maximum((e * e).sum(1), 1e-9), 0, 1); hole = np.zeros(len(q), bool)
        for (xa, za), (xb, zb) in zip(a, b):
            if za != zb: hole ^= ((za > q[:, 1]) != (zb > q[:, 1])) & (q[:, 0] < xa + (q[:, 1] - za) * (xb - xa) / (zb - za))
        hole |= np.hypot(*np.moveaxis(a + e * u[..., None] - q[:, None], 2, 0)).min(1) < ABOUT
        for ii, jj in zip(i[hole], j[hole]): of.setdefault((int(jj), int(ii)), r)
    place = lambda jj, ii: int(off[jj] + ii - g0[jj]) if 0 <= jj < nz and g0[jj] <= ii < g0[jj] + gn[jj] else -1
    keys = [k for k in of if place(*k) >= 0]; no = {k: c for c, k in enumerate(keys)}; A = lil_matrix((len(keys), len(keys))); y = np.zeros(len(keys))
    for c, (jj, ii) in enumerate(keys):                         # all of them at once: each the mean of those about it
        for k in ((jj, ii + 1), (jj, ii - 1), (jj + 1, ii), (jj - 1, ii)):
            if place(*k) < 0: continue
            A[c, c] += 1
            if k in no: A[c, no[k]] -= 1
            else: y[c] += v[place(*k)] * 0.1 + base
    h = spsolve(A.tocsr(), y); at_ = np.array([place(*k) for k in keys]); rise = h - (v[at_] * 0.1 + base); own = np.array([of[k] for k in keys])
    for r in range(len(R)):
        k = own == r; print('%-62s %s' % (R[r]['where'], '%4d corners, raised by %.1f m in the middle of them, at most %.1f; lowered by at most %.1f' % (k.sum(), np.median(rise[k]), rise[k].max(), max(0, -rise[k].min())) if k.any() else 'no corner of the grid'))
    v[at_] = np.round((h - base) * 10).astype(int)
    n = int((v != was).sum()); print(n, 'corners changed')
    if check or not n: return 1 if check and n else 0
    b, out, k = body, [], 0
    for (s, e), q, w in zip(at, v, was):
        if q != w: out.append(b[k:s]); out.append(str(q)); k = e
    open(FILE, 'w').write(t[:m.start(1)] + ''.join(out) + b[k:] + t[m.end(1):]); return 0


if __name__ == '__main__': sys.exit(main('check' in sys.argv[1:]))
