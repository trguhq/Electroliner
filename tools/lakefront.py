#!/usr/bin/env python3
"""The lakefront of June 1950 between the 'L' and the lake, from North Avenue to the river's mouth: src/gen/lakefront.cpp, out of data/lakefront_1950.json.

usage: python3 tools/lakefront.py            writes the table (a second; it needs nothing but the two files and the route's grid, no download and no build of the scene)

It is an area of its own of the city beyond the line's reach (src/far_city.h), in the form of the one beyond the two bends (tools/far_city.py): the tall buildings, the streets that the scene leaves off in a field, the outer
Drive and its bridge, the sea wall, the piers, and a net of 25 m, the wide grid's own nodes, with the ground's level and what lies on it. East of 4,225 m the route's grid holds nothing there but the last value of each row
carried on (its elevation raster ended at the shore): the land and the lake are laid out here instead, by the shore as it is traced. Where the grid has the ground, 90 m and more behind the shore, the net leaves it alone.

`over(outlines)` says which of the scene's own buildings stand where one of these does (it has some of them already, too low or without their towers), or are today's: tools/build_scene.py leaves those out."""
import json, math, os, sys, zlib
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import far_city
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); M = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); CL = math.cos(math.radians(M['lat0']))
def proj(p): p = np.asarray(p, float).reshape(-1, 2); return np.stack([np.radians(p[:, 1] - M['lon0']) * M['RN'] * CL, -np.radians(p[:, 0] - M['lat0']) * M['RM']], 1)
def load(): return json.load(open(os.path.join(ROOT, 'data/lakefront_1950.json')))
SURFACE = 175.45; BED = 173.9            # the lake's surface as it is drawn (src/world.h, LAKE_SURFACE), and its bed
STEP, X0, X1, Z0, Z1 = 25.0, 3325.0, 5325.0, 11425.0, 14775.0      # the net: on the wide grid's nodes; its last column lies in the lake from north to south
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
    """which of these outlines (arrays of x, z) stand for the most part where a building of the lakefront's does, or on ground whose houses are today's (not_there)"""
    d = d or load(); P = [proj(q['poly']) for b in d['buildings'] for q in b['parts']]; N = [proj(q['poly']) for q in d['not_there']]; lo = np.min([p.min(0) for p in P], 0) - 1; hi = np.max([p.max(0) for p in P], 0) + 1; out = []
    for i, q in enumerate(outlines):
        q = np.asarray(q, float); c = q.mean(0)
        if (c < lo).any() or (c > hi).any(): continue
        if any(inside(p, [c])[0] for p in N): out.append(i); continue
        g = np.stack(np.meshgrid(np.linspace(*[f(q[:, 0]) for f in (np.min, np.max)], 14)[1:-1], np.linspace(*[f(q[:, 1]) for f in (np.min, np.max)], 14)[1:-1]), -1).reshape(-1, 2); g = g[inside(q, g)]; near = [p for p in P if (p.min(0) < q.max(0)).all() and (p.max(0) > q.min(0)).all()]
        if len(g) and near and np.any([inside(p, g) for p in near], 0).mean() > 0.4: out.append(i)
    return out
def level_road(s, high, step=50.0):
    """a wide roadway as a deck (without parapets): level across, from one place to the next every `step` metres, each as high as the highest ground about it: laid on a slope as a street is, its upper side lies under the ground"""
    q = np.vstack(pieces(proj(s['pts']), step)); q = q[np.r_[True, np.hypot(*np.diff(q, axis=0).T) > 0.01]]; r = s['width'] / 2 + 6; o = np.array([(u, v) for u in np.arange(-r, r + 1, 5.0) for v in np.arange(-r, r + 1, 5.0) if u * u + v * v <= r * r + 1]); y = [max(high(*(p + e)) for e in o) + 0.15 - SURFACE for p in q]
    return [(0, DECK, 2 + 4, float(s['width']), q[k:k + 8], np.array(y[k:k + 8] + [0.0] * (len(y[k:k + 8]) % 2))) for k in range(0, len(q) - 1, 7)]
def streets(d):
    R = [(0, s['kind'], 0, float(s['width']), q) for s in d['streets'] if not s.get('level') for q in pieces(proj(s['pts']))]; G = ground(d); at = stored()
    def node(i, j): k = j * G['nx'] + i; v = G['level'][k] if 0 <= i < G['nx'] and 0 <= j < G['nz'] else 0; return v or at(X0 + i * STEP, Z0 + j * STEP)
    def high(x, z): fx, fz = (x - X0) / STEP, (z - Z0) / STEP; i, j = math.floor(fx), math.floor(fz); u, v = fx - i, fz - j; return (node(i, j) * (1 - u) + node(i + 1, j) * u) * (1 - v) + (node(i, j + 1) * (1 - u) + node(i + 1, j + 1) * u) * v
    for s in d['streets']: R += level_road(s, high) if s.get('level') else []
    for w in d['shore']['walks']: R += [(0, QUAY, int(round(w['top_m'] * 10)), float(w['width']), q) for q in pieces(beside(proj(w['pts']), w['width'] / 2))]
    for w in d['shore']['piers']: R += [(0, QUAY, int(round(w['top_m'] * 10)), float(w['width']), q) for q in pieces(proj(w['pts']))]
    for s in d['decks']:
        p = proj(s['pts']); L = float(np.hypot(*np.diff(p, axis=0).T).sum()); at = 0.0
        for q in pieces(p): l = float(np.hypot(*np.diff(q, axis=0).T).sum()); y = [s['from_m'] + (s['to_m'] - s['from_m']) * t / L - SURFACE for t in (at, at + l)]; R.append((0, DECK, int(s['open']) + 2 * (not s['parapet']), float(s['width']), q, np.array(y))); at += l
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
def between_docks(P):
    """which of these places lie in the Chicago River between its dock walls (districts_1950.docks), and by which of its sides: 0 none of them, 1 by a wall, 2 by the side where it goes on into the harbor (MOUTH)"""
    import districts_1950, dock_ground
    out = np.zeros(len(P), int)
    for w in (proj(w) for g in districts_1950.docks(ROOT) for w in g):
        if (w.max(0) < [X0, Z0]).any() or (w.min(0) > [X1, Z1]).any(): continue
        k = np.flatnonzero(dock_ground.signed(w, P) < 0); e = np.roll(w, -1, 0) - w; m = (w + np.roll(w, -1, 0)) / 2; sea = np.hypot(*(m - MOUTH).T).argmin(); sea = sea if np.hypot(*(m[sea] - MOUTH)) < 4 else -1
        if len(k): u = np.clip(((P[k][:, None] - w) * e).sum(2) / (e * e).sum(1), 0, 1); out[k] = np.where(np.hypot(*np.moveaxis(w + e * u[..., None] - P[k][:, None], 2, 0)).argmin(1) == sea, 2, 1)
    return out
MOUTH = np.array([5060.75, 14551.25])      # (the middle of that side: DOCK_ENDS, src/world.cpp)
def ground(d):
    """the net: its levels, and what lies on the ground. The shore is one line from north to south with the land to its right: a node by it lies as high over the lake, or as deep under it, as it is far from the line (`run` metres
    to a metre), so that the water's edge as it is drawn is that line, and not a stair of the net's squares; behind a wall up to `top_m` and level as far as `to_m`, under its walk and the Drive; then on to the ground's own level.
    The river between its docks is the wide grid's, which has the land's level carried over it (tools/dock_ground.py), but for the places by its mouth; and south of that the harbor's shore goes on as it is traced in data/shore_1950.json, the
    land behind it the wide grid's."""
    s = d['shore']; nx, nz = int((X1 - X0) / STEP) + 1, int((Z1 - Z0) / STEP) + 1; X, Z = np.meshgrid(X0 + np.arange(nx) * STEP, Z0 + np.arange(nz) * STEP); P = np.stack([X.ravel(), Z.ravel()], 1); at = stored(); x, z = P.T
    edge = [(e, proj(e['pts'])) for e in s['edge']]; land = inside(np.vstack([q for _, q in edge] + [proj(s['inland'])]), P); far = np.array([off(q, P) for _, q in edge]); near = far.argmin(0); away = far.min(0); mapped = np.any([inside(q, P) for q in waters()], 0); H = np.zeros(len(P))
    dock = between_docks(P); south = np.array(json.load(open(os.path.join(ROOT, 'data/shore_1950.json')))['shore_south'][:6], float); by = off(south, P); east = x > np.interp(z, south[:, 1], south[:, 0]); rows = Z[:, 0]; river = between_docks(np.stack([np.full(nz, OWN), rows], 1)) > 0; last = np.maximum.accumulate(np.where(river, 0, rows))      # (last: to each row the last one before it whose place at OWN is no river's)
    for k in range(len(P)):
        e = edge[near[k]][0]; r = away[k]
        if dock[k]: H[k] = BED if dock[k] == 2 else 0; continue
        if not land[k]: H[k] = max(BED if e['kind'] == 'beach' or r > 60 else BED - 1.9, SURFACE - 0.05 - r / e['run']); continue
        if mapped[k]: H[k] = BED if x[k] > OWN and z[k] > 13100 else 0; continue
        if x[k] <= OWN and r > 90: continue
        own = at(min(x[k], OWN), z[k] if x[k] <= OWN else last[k // nx]); own = own + (180.4 - own) * min(max(x[k] - OWN, 0) / 175.0, 1.0); up = min(r / e['run'], e['top_m']) + max(0.0, r - e['to_m']) * (0.12 if e['kind'] == 'beach' else 0.06); H[k] = max(SURFACE + 0.05, min(own, SURFACE - 0.05 + up) if own > 176.6 else SURFACE - 0.05 + up)
    k = (z > 14612.5) & (x < 5125) & (dock != 2); H[k] = np.where(east, np.maximum(BED, SURFACE - 0.05 - by / 4), np.where(by < 14, SURFACE + 0.05 + by / 4, 0))[k]
    for q in s['lake']: H[inside(proj(q['poly']), P)] = BED
    G = H.reshape(nz, nx); G[:, -1] = np.where(G[:, -1] > 0, BED, 0); C = np.zeros(len(P), int)
    for q in d['cover']:
        k = inside(proj(q['poly']), P)
        if q['kind'] == 'city': C[k] = np.round(np.clip(40 + (q['share'] - 40) * np.minimum((x[k] - 3340) / 260.0, (z[k] - 12590) / 110.0), 40, q['share'])).astype(int)
        else: C[k & land] = LAWN
    C[np.any([inside(proj(q['poly']), P) for q in s['sand']], 0) & land] = SAND; C[~land & (away < 45) & np.array([edge[n][0]['kind'] == 'beach' for n in near])] = SAND
    return dict(x0=X0, z0=Z0, step=STEP, nx=nx, nz=nz, level=G.ravel().tolist(), cover=C.tolist(), over=True)
def main():
    d = load(); t = far_city.table(ROOT, buildings(d), streets(d), [], area=dict(AREA, seen=d['seen_m'], about=d['about_m']), G=ground(d))
    with open(os.path.join(ROOT, 'src/gen/lakefront.cpp'), 'w') as f: f.write(t)
if __name__ == '__main__': main()
