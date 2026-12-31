#!/usr/bin/env python3
"""The lakefront of June 1950 between the 'L' and the lake, from North Avenue to the river's mouth: src/gen/lakefront.cpp, out of data/lakefront_1950.json.

usage: python3 tools/lakefront.py            writes the table (a second; it needs nothing but the two files and the route's grid, no download and no build of the scene)

It is an area of its own of the city beyond the line's reach (src/far_city.h), in the form of the one beyond the two bends (tools/far_city.py): the tall buildings, the streets that the scene leaves off in a field, the outer
Drive and its bridge, the sea wall, the piers, and a net of 25 m, the wide grid's own nodes, with the ground's level and what lies on it. East of 4,225 m the route's grid holds nothing there but the last value of each row
carried on (its elevation raster ended at the shore): the land and the lake are laid out here instead, by the shore as it is traced. Where the grid has the ground, the net leaves it alone.

`over(outlines)` says which of the scene's own buildings stand where one of these does: tools/build_scene.py leaves those out (five of the tall ones it has already, too low or without their towers)."""
import json, math, os, sys, zlib
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import far_city
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); M = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); CL = math.cos(math.radians(M['lat0']))
def proj(p): p = np.asarray(p, float).reshape(-1, 2); return np.stack([np.radians(p[:, 1] - M['lon0']) * M['RN'] * CL, -np.radians(p[:, 0] - M['lat0']) * M['RM']], 1)
def load(): return json.load(open(os.path.join(ROOT, 'data/lakefront_1950.json')))
LAKE = 175.2; SURFACE = 175.45           # the lake as the elevation data has it, and its surface as it is drawn (src/world.h, LAKE_SURFACE)
STEP, X0, X1, Z0, Z1 = 25.0, 3325.0, 5325.0, 11525.0, 14775.0      # the net: on the wide grid's nodes; its last column lies in the lake from north to south
OWN = 4225.0                             # up to here the wide grid's levels are the ground's own
AREA = dict(name='LAKEFRONT', by='tools/lakefront.py', what="The lakefront between the 'L' and the lake, from North Avenue to the river's mouth, June 1950 (data/lakefront_1950.json).", plain=False, sides=True, say='the lakefront')
QUAY, DECK = 7, 8                        # (src/far_city.h)
SAND, LAWN = 101, 102

def inside(poly, pts):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool); q = np.asarray(poly, float)
    for (xa, za), (xb, zb) in zip(q, np.roll(q, -1, 0)):
        if za != zb: out ^= ((za > pts[:, 1]) != (zb > pts[:, 1])) & (pts[:, 0] < xa + (pts[:, 1] - za) * (xb - xa) / (zb - za))
    return out
def off(line, pts):
    """metres from each place to a line"""
    pts = np.asarray(pts, float).reshape(-1, 2); best = np.full(len(pts), 1e9); q = np.asarray(line, float)
    for a, b in zip(q[:-1], q[1:]): d = b - a; t = np.clip(((pts - a) @ d) / max(float(d @ d), 1e-9), 0, 1); best = np.minimum(best, np.hypot(*(a + d * t[:, None] - pts).T))
    return best
def beside(line, by):
    """a line moved `by` metres to its right"""
    q = np.asarray(line, float); d = np.diff(q, axis=0); d /= np.hypot(*d.T)[:, None]; n = np.stack([-d[:, 1], d[:, 0]], 1); out = [q[0] + n[0] * by]
    for i in range(1, len(q) - 1): m = n[i - 1] + n[i]; m /= np.hypot(*m); out.append(q[i] + m * by / max(float(m @ n[i]), 0.4))
    return np.array(out + [q[-1] + n[-1] * by])
def pieces(p, most=330.0):
    """a line in pieces no longer than a tile is wide"""
    p = np.asarray(p, float); out = [[p[0]]]; run = 0.0
    for a, b in zip(p[:-1], p[1:]):
        l = float(np.hypot(*(b - a))); n = max(1, int(math.ceil(l / most)))
        for k in range(n):
            c = a + (b - a) * (k + 1) / n; s = l / n
            if run + s > most and len(out[-1]) > 1: out.append([out[-1][-1]]); run = 0.0
            out[-1].append(c); run += s
    return [np.array(q) for q in out if len(q) > 1]
def hash2(a, b): h = (a * 374761393 + b * 668265263) & 0xffffffff; h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff; return ((h ^ (h >> 16)) & 0xffffff) / 16777215.0      # (src/base.h)
# a building's wall by its colour: the material and which of its shades (src/buildings.cpp, BRICK and STUCCO), taken by a seed that picks it
COLOUR = dict(red=(0, 6, (0,)), dark_red=(0, 6, (1,)), tan=(0, 6, (2,)), buff=(0, 6, (3,)), brown=(0, 6, (4,)), stone=(2, 2, (1,)))
def seed(name, colour):
    m, n, want = COLOUR[colour]; s = zlib.crc32(name.encode()) & 0xffff
    while int(hash2(s, 1) * n * 0.999) not in want: s = (s + 1) & 0xffff
    return m, s
def buildings(d):
    out = []
    for b in d['buildings']:
        m, s = seed(b['name'], b['colour']); t, foot = (2, 1.65) if b['type'] == 'apartment' else (6, 1.0)      # (its floor over the street and its parapet: src/buildings.cpp)
        src, conf = (0x0105, 3) if b.get('city') else (0x2030, 1) if b['height_by'] == 'ASSUMED' else (0x0414, 2)
        for q in b['parts']: out.append((0, t, max(1, int(round((q['height_m'] - foot) / 3.1))), m, conf, b['year'], s, proj(q['poly']), src))
    return out
def over(outlines, d=None):
    """which of these outlines (arrays of x, z) stand for the most part where a building of the lakefront's does"""
    P = [proj(q['poly']) for b in (d or load())['buildings'] for q in b['parts']]; lo = np.min([p.min(0) for p in P], 0) - 1; hi = np.max([p.max(0) for p in P], 0) + 1; out = []
    for i, q in enumerate(outlines):
        q = np.asarray(q, float); c = q.mean(0)
        if (c < lo).any() or (c > hi).any(): continue
        g = np.stack(np.meshgrid(np.linspace(*[f(q[:, 0]) for f in (np.min, np.max)], 14)[1:-1], np.linspace(*[f(q[:, 1]) for f in (np.min, np.max)], 14)[1:-1]), -1).reshape(-1, 2); g = g[inside(q, g)]; near = [p for p in P if (p.min(0) < q.max(0)).all() and (p.max(0) > q.min(0)).all()]
        if len(g) and near and np.any([inside(p, g) for p in near], 0).mean() > 0.4: out.append(i)
    return out
def streets(d):
    R = [(0, s['kind'], 0, float(s['width']), q) for s in d['streets'] for q in pieces(proj(s['pts']))]
    for w in d['shore']['walls']: R += [(0, QUAY, int(round(w['top_m'] * 10)), float(w['width']), q) for q in pieces(beside(proj(w['pts']), w['width'] / 2))]
    for w in d['shore']['piers']: R += [(0, QUAY, int(round(w['top_m'] * 10)), float(w['width']), q) for q in pieces(proj(w['pts']))]
    for s in d['decks']:
        p = proj(s['pts']); L = float(np.hypot(*np.diff(p, axis=0).T).sum()); at = 0.0
        for q in pieces(p): l = float(np.hypot(*np.diff(q, axis=0).T).sum()); y = [s['from_m'] + (s['to_m'] - s['from_m']) * t / L - SURFACE for t in (at, at + l)]; R.append((0, DECK, int(s['open']), float(s['width']), q, np.array(y))); at += l
    return R
def stored():
    """a function: the wide grid's own level at (x, z), metres; and whether the grid's row reaches that far east"""
    import re
    t = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read(); arr = lambda n: np.array([int(v) for v in re.findall(r'-?\d+', t[t.index(n + '[] = {') + len(n) + 6:t.index('};', t.index(n + '[] = {'))])]); g0, gn, go, G = (arr(n) for n in (' grow0', ' grown', ' growoff', ' grid'))
    gx, gz, st, base = [float(v) for v in re.search(r'(-?\d+\.\d+), (-?\d+\.\d+), (\d+\.\d+), \d+, \d+, (-?\d+\.\d+), grid', t).groups()]
    def at(x, z): j = int(round((z - gz) / st)); i = min(max(int(round((x - gx) / st)) - g0[j], 0), gn[j] - 1); return G[go[j] + i] * 0.1 + base
    return at
def waters():
    """the river and its slips as the scene has them mapped (src/gen/scene_howard_dempster.cpp): there the water is the scene's own"""
    import re
    t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); cut = lambda n: t[t.index('{', t.index(n)) + 1:t.index('};\n', t.index(n))]; p = np.array(re.findall(r'-?\d+\.?\d*', cut('static const float apts[] = {')), float); out = []
    for r in re.findall(r'\{([^{}]+)\}', cut('static const SceneArea areas[] = {')):
        v = [float(q.rstrip('f')) for q in r.split(',')]
        if v[2] == 2 and v[1] > 2: q = p[int(v[0]) * 2:int(v[0] + v[1]) * 2].reshape(-1, 2); out += [q] if q[:, 0].max() > X0 and q[:, 0].min() < X1 and q[:, 1].max() > Z0 and q[:, 1].min() < Z1 else []
    return out
def ground(d):
    s = d['shore']; nx, nz = int((X1 - X0) / STEP) + 1, int((Z1 - Z0) / STEP) + 1; X, Z = np.meshgrid(X0 + np.arange(nx) * STEP, Z0 + np.arange(nz) * STEP); P = np.stack([X.ravel(), Z.ravel()], 1); at = stored(); H = np.zeros(len(P)); x, z = P.T
    land, water, back = inside(proj(s['land']), P), proj(s['beach']['water']), proj(s['beach']['land']); wall = [proj(w['pts']) for w in s['walls']]; sands = [np.vstack([water, back[::-1]])] + [proj(q['poly']) for q in s['sand']]; mapped = np.any([inside(q, P) for q in waters()], 0)
    dw = np.min([off(w, P) for w in wall], 0); strand = np.minimum(off(water, P), off(proj(s['sand'][0]['poly'])[:5], P)); sand = np.any([inside(q, P) for q in sands], 0); ohio = inside(sands[1], P); mine = ((z >= 12925) & (z <= 13100) & (x >= 4100)) | ((z > 13100) & (z <= 14612.5) & (x > OWN))
    for k in np.flatnonzero(mine):
        if mapped[k]: H[k] = LAKE; continue
        if not land[k] or (dw[k] < 10.0 and strand[k] > dw[k]): H[k] = LAKE; continue      # (a node hard behind a wall counts with the water: the ground's slope ends in it within 3 m of the wall, or behind it, under the walk)
        in_ = at(OWN, z[k]); h = in_ + (180.4 - in_) * min(max(x[k] - OWN, 0) / 175.0, 1.0)
        if sand[k] or ohio[k]: H[k] = max(176.5, min(h, 175.5 + strand[k] / 16.0)); continue
        H[k] = min(h, 178.5 + max(0.0, dw[k] - 32.0) * 0.06)
    H[((z > 14612.5) & (x >= 5125))] = LAKE
    for q in s['lake']: H[inside(proj(q['poly']), P)] = LAKE
    G = H.reshape(nz, nx); G[:, -1] = np.where(G[:, -1] > 0, LAKE, 0)
    C = np.zeros(len(P), int)
    for q in d['cover']:
        k = inside(proj(q['poly']), P)
        if q['kind'] == 'city': C[k] = np.round(np.clip(40 + (q['share'] - 40) * np.minimum((x[k] - 3340) / 260.0, (z[k] - 12590) / 110.0), 40, q['share'])).astype(int)
        else: C[k] = LAWN
    C[sand] = SAND; C[(off(water, P) < 30) & (H == LAKE)] = SAND; C[(off(sands[1], P) < 30) & (H == LAKE) & ~(dw < 12)] = SAND
    return dict(x0=X0, z0=Z0, step=STEP, nx=nx, nz=nz, level=G.ravel().tolist(), cover=C.tolist(), over=True)
def main():
    d = load(); t = far_city.table(ROOT, buildings(d), streets(d), [], area=dict(AREA, seen=d['seen_m'], about=d['about_m']), G=ground(d))
    with open(os.path.join(ROOT, 'src/gen/lakefront.cpp'), 'w') as f: f.write(t)
if __name__ == '__main__': main()
