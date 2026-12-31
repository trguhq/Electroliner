#!/usr/bin/env python3
"""How the scene's ordinary buildings stand to one another (0.3.47): none in another, and no parapet in the plane of a neighbour's wall.

1. None in another (`doubled`; tools/build_scene.py asks it once its buildings are chosen). They come from several sources, today's map, the photographs, the old maps, the stand-ins for what is gone, and
here and there two of them had the same building, or a stand-in lay inside a larger one: two fronts in one plane take turns from frame to frame. Of two that share more than HALF of the smaller's ground:
  much the same building (the shared ground is over SAME of the larger's as well): the less sure goes: a stand-in, then one of today's without a year, then one traced, then one a record dates; of two as
             sure the smaller
  a small one inside a larger: the small one goes, but where it is no stand-in and stands TALLER or more over the other's roof (a tower on a lower building)

2. Party walls (`party`, a table in the finished scene file). Row buildings share the line their walls stand on. Under the roofs that wall is never seen; but the parapet of the lower building, one sheet
carried up over its roof, lay in the very plane of the taller one's wall, and of two buildings of one height each parapet lay in the other. So those edges are listed, and src/buildings.cpp draws the parapet
along them PARTY_IN (0.2 m) inside its own wall: in front of the neighbour's, as a party wall's own parapet stands. Of two of one height only the second in the list steps in.
  near       the two walls turned against one another, parallel to 2 in 100, and no more than NEAR apart along at least OVERLAP
  as high    the neighbour's roof no lower than this one's by more than LOWER, by storeys (the ground under neighbours is much the same)

The second works on a generated scene (src/gen/scene_*.cpp), in place, as tools/road_walks.py does: it writes the table `party` ({a building's first point, its edges as bits}, src/scene.h) and its length,
and changes nothing else. tools/build_scene.py runs it on the scene it has just written; alone it does the same:
    python3 tools/neighbours.py howard_dempster | evanston | both     (-n: only say what it would do, and which buildings stand in one another)
"""
import os, re, sys
import numpy as np
from scipy.spatial import cKDTree
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
HOUSE, FLAT, APARTMENT, STORE, WORKS, GARAGE, CIVIC = range(7)                   # src/scene.h
NEAR, OVERLAP, LOWER, EDGES = 0.13, 1.0, 0.8, 32
HALF, SAME, TALLER = 0.5, 0.35, 4.0; STAND_IN, TRACED, DATED = 0x8000, 0x0400, 0x0001       # (src/scene.h, SRC_INVENTED, SRC_OUTLINE_AIR, SRC_RECORD)

def _table(s, name):
    m = re.search(r'static const \w+ %s\[\] = \{' % name, s); return m.end(), s.index('};', m.end())
def read(which):
    path = os.path.join(ROOT, 'src/gen/scene_%s.cpp' % which); s = open(path).read()
    a, b = _table(s, 'bpts'); P = np.array([float(v) for v in re.findall(r'-?\d+(?:\.\d+)?', s[a:b])]).reshape(-1, 2)
    a, b = _table(s, 'blds'); B = np.array([[int(v) for v in m.split(',')] for m in re.findall(r'\{([-\d,]+)\}', s[a:b])]); return path, s, P, B
def roof(B):
    """a building's roof over the ground, as src/buildings.cpp lays it: its floor, and its storeys"""
    t = B[:, 2]; return np.where(t <= APARTMENT, 0.9, np.where(t == GARAGE, 0.05, 0.25)) + B[:, 3] * np.where(t == WORKS, 5.5, np.where(t == GARAGE, 2.5, 3.1))
def edges(P, B, first):
    """every edge of a metre and more: from, to, its building, its number in the building's list, its direction and length with the building on its right"""
    A, Q, O, E = [], [], [], []
    for i, b in enumerate(B):
        q = P[b[0]:b[0] + b[1]]; n = len(q); r = np.roll(q, -1, axis=0); k = np.arange(n)
        if (q[:, 0] * r[:, 1] - r[:, 0] * q[:, 1]).sum() < 0: q, r = r, q                                   # (each edge turned about: the numbers stay the table's)
        A.append(q); Q.append(r); O.append(np.full(n, i + first)); E.append(k)
    A, Q, O, E = np.vstack(A), np.vstack(Q), np.concatenate(O), np.concatenate(E); d = Q - A; l = np.hypot(*d.T); k = l >= OVERLAP
    return A[k], Q[k], O[k], E[k], d[k] / l[k][:, None], l[k]
def party(P, B, others=None):
    """{a building's place in B: its edges, as bits}. others: (P, B) of buildings round about that have a table of their own"""
    n = len(B); H = roof(B); parts = [edges(P, B, 0)]
    if others is not None and len(others[1]): parts.append(edges(*others, n)); H = np.concatenate([H, roof(others[1])])
    A, Q, O, E, d, l = (np.concatenate(c) for c in zip(*parts)); M = (A + Q) / 2; T = cKDTree(M); out = {}
    for i, js in enumerate(T.query_ball_point(M, l / 2 + 15.0, workers=-1)):
        if O[i] >= n or E[i] >= EDGES: continue
        js = np.array(js); js = js[(O[js] != O[i]) & (H[O[js]] > H[O[i]] - LOWER)]
        if not len(js): continue
        js = js[(np.abs(d[i, 0] * d[js, 1] - d[i, 1] * d[js, 0]) < 0.02) & (d[js] @ d[i] < 0)]                 # turned against one another
        for j in js:
            v = np.stack([A[j], Q[j]]) - A[i]; u = v @ d[i]; lo, hi = max(u.min(), 0.0), min(u.max(), l[i])
            if hi - lo < OVERLAP: continue
            off = v[:, 0] * d[i, 1] - v[:, 1] * d[i, 0]; at = np.interp([lo, hi], np.sort(u), off[np.argsort(u)])
            if np.abs(at).min() > NEAR: continue
            if abs(H[O[j]] - H[O[i]]) <= LOWER and O[j] > O[i]: continue                                     # of one height: the second steps in
            out[int(O[i])] = out.get(int(O[i]), 0) | 1 << int(E[i]); break
    return out
def _in(poly, pts):
    x, y = pts[:, 0], pts[:, 1]; r = np.zeros(len(pts), bool); a, b = poly, np.roll(poly, 1, axis=0)
    for (ax, ay), (bx, by) in zip(a, b):
        if ay == by: continue
        k = (ay > y) != (by > y); r ^= k & (x < (bx - ax) * (y - ay) / (by - ay) + ax)
    return r
def _area(p): q = np.roll(p, -1, axis=0); return abs((p[:, 0] * q[:, 1] - q[:, 0] * p[:, 1]).sum()) / 2
def doubled(polys, kinds, levels, tags, grid=16):
    """which of these buildings stand in another and go: {its place in the list: (the other's, why)}"""
    polys = [np.asarray(p, float) for p in polys]; n = len(polys); lo = np.array([p.min(0) for p in polys]); hi = np.array([p.max(0) for p in polys]); mid, r = (lo + hi) / 2, np.hypot(*(hi - lo).T) / 2
    H = roof(np.column_stack([np.zeros(n), np.zeros(n), kinds, levels]).astype(int)); sure = [0 if t & STAND_IN else 3 if t & DATED else 2 if t & TRACED else 1 for t in tags]; gone = {}; T = cKDTree(mid)
    near = T.query_ball_point(mid, r + 45.0, workers=-1); wide = np.flatnonzero(r > 45.0); far = {}                      # (45 m: no smaller building reaches further from its middle)
    for w in wide.tolist():
        for j in T.query_ball_point(mid[w], r[w] + r.max()): far.setdefault(j, []).append(w)
    for i in range(n):
        for j in set(near[i]) | set(far.get(i, ())):
            if j == i or (lo[i] >= hi[j]).any() or (lo[j] >= hi[i]).any(): continue
            ai, aj = _area(polys[i]), _area(polys[j])
            if (ai, i) > (aj, j) or i in gone or j in gone: continue                                         # (i: the smaller; each pair once)
            g = np.stack(np.meshgrid(*[np.linspace(lo[i][k], hi[i][k], 2 * grid + 1)[1::2] for k in (0, 1)]), -1).reshape(-1, 2); g = g[_in(polys[i], g)]
            if not len(g): continue
            part = _in(polys[j], g).mean()
            if part <= HALF: continue
            if part * ai > SAME * aj: k = min((i, j), key=lambda q: (sure[q], _area(polys[q]))); gone[k] = (j if k == i else i, 'the same building twice')
            elif sure[i] and H[i] > H[j] + TALLER: continue
            else: gone[i] = (j, 'inside a larger one')
    return gone
def flag_scene(which, write=True):
    path, s, P, B = read(which); others = None
    if which != 'howard_dempster': _, _, P2, B2 = read('howard_dempster'); others = (P2, B2)
    got = party(P, B, others); rows = sorted((int(B[i][0]), m) for i, m in got.items())
    text = 'static const ScenePartyWall party[] = {%s{0,0}};' % ''.join('{%d,%d},' % r for r in rows)
    print('walls that lie in a neighbour\'s: %d of %d buildings, %d edges, %.0f kB of source' % (len(rows), len(B), sum(bin(m).count('1') for _, m in rows), len(text) / 1024))
    if not write:
        gone = doubled([P[b[0]:b[0] + b[1]] for b in B], B[:, 2], B[:, 3], B[:, 8]); print('buildings that stand in another: %d' % len(gone))
        for i, (j, why) in sorted(gone.items(), key=lambda t: -_area(P[B[t[0]][0]:B[t[0]][0] + B[t[0]][1]]))[:12]: print('  ', why, B[i][2:4].tolist(), round(_area(P[B[i][0]:B[i][0] + B[i][1]])), 'm2, in', B[j][2:4].tolist(), 'at', P[B[i][0]].tolist())
    if write:
        if 'ScenePartyWall party[]' in s: s = re.sub(r'static const ScenePartyWall party\[\] = \{.*?\}\};', lambda m: text, s, count=1, flags=re.S); s, k = re.subn(r',\n  \d+, party\n\};', ',\n  %d, party\n};' % len(rows), s); assert k == 1
        else:                                                                                                 # (a scene written before there was such a table)
            i = s.index('\nextern const SceneData '); s = s[:i] + text + '\n' + s[i:]; s, k = re.subn(r'yards, ypts\n\};', 'yards, ypts,\n  %d, party\n};' % len(rows), s); assert k == 1
        open(path, 'w').write(s)
    return got
if __name__ == '__main__':
    for which in (('howard_dempster', 'evanston') if 'both' in sys.argv else [a for a in sys.argv[1:] if not a.startswith('-')]): print(which); flag_scene(which, '-n' not in sys.argv)
