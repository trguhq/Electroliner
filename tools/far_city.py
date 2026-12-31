"""The city beyond the two bends of the 'L' (tools/view_ground.py has the ground): what is its own in the scene's build, and its table.

What stands there is chosen by the scene builder as everything else is. At the end it is set apart: it belongs to no section of the line. A section's own mesh would have had to reach three
kilometres from the track, and five of them would have held the lot, to be drawn whole wherever one of them came into the picture, miles before the bends and after. So it goes by the
tiles of the wide ground, 400 m square, each with its own buildings, streets and trees; the simulator builds a tile's as the train comes near the bends and draws those that are in the picture
(src/world.cpp, "the city beyond the bends"). src/gen/far_city.cpp is the table, the same for both lines, which run as one there. No garage or shed is in it: they stand under three metres
high, and not one of them shows from the line. (What the table has as one, of four storeys and more, is a gas holder.) Nor any parking lot, for the same reason. The railroads are strips of cinders,
with no track.

Used by tools/build_scene.py; on its own it writes nothing.
"""
import json, math, os, re
import numpy as np
TILE = 16                                                         # nodes of the wide grid to a tile (src/world.h, TILE_CELLS)
RIM = 3.0                                                         # metres beyond the old reach that count to it still: an outline's middle is not the same to a metre before and after its corners are thinned out
TREES_KEPT = 0.4                                                  # the share of the street and yard trees that is kept there

def _unlike(a, b): return {k: v for k, v in a.items() if k not in b}
def streets_on_the_ground(ways, roads, in_ground, away, reach, say=print):
    """A street of today's map that is a bridge there, more than `reach` from the line, and not over water, crosses the expressway of 1960 (or was raised for it): in 1950 it lay on the ground,
    under the railroads' banks. ways: the map's, by id, changed in place (tags anew)."""
    from scipy.spatial import cKDTree
    B = [w for w in ways.values() if w['tags'].get('highway') in roads and w['tags'].get('bridge') not in (None, 'no') and len(w['xz']) >= 2 and in_ground(w['xz'].mean(0))[0] and away(w['xz']).min() > reach]
    if not B: return []
    def dense(p, step=2.0): return np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / step) + 1))[:-1, None] for a, b in zip(p[:-1], p[1:])] + [p[-1:]])
    L = [dense(w['xz'], 4.0) for w in ways.values() if w['tags'].get('waterway') in ('river', 'canal') and len(w['xz']) >= 2 and in_ground(w['xz']).any()]; T = cKDTree(np.vstack(L)) if L else None; out = []
    for w in B:
        if T is not None and T.query(dense(w['xz']))[0].min() < 14.0: continue
        w['tags'] = _unlike(w['tags'], ('bridge', 'layer', 'bridge:structure')); out.append(w['tags'].get('name') or str(w['id']))
    say('beyond the bends: %d pieces of street that are bridges today and over no water laid on the ground: %s' % (len(out), ', '.join(sorted(set(out))))); return out

def _thin(p, tol, closed):
    """a line's points, or an outline's corners, less those that stand no more than tol from the line drawn without them"""
    p = np.asarray(p, float)
    if closed:
        a = int(np.argmax(np.hypot(*(p - p.mean(0)).T))); q = np.vstack([p[a:], p[:a]]); b = int(np.argmax(np.hypot(*(q - q[0]).T)))
        if b < 1: return p
        r = np.vstack([_thin(q[:b + 1], tol, False)[:-1], _thin(np.vstack([q[b:], q[:1]]), tol, False)[:-1]]); return r if len(r) >= 3 else p
    if len(p) < 3: return p
    d = p[-1] - p[0]; l = np.hypot(*d); h = np.abs((p[1:-1] - p[0]) @ np.array([-d[1], d[0]])) / l if l > 1e-6 else np.hypot(*(p[1:-1] - p[0]).T); k = int(h.argmax()) + 1
    return np.vstack([p[0], p[-1]]) if h[k - 1] <= tol else np.vstack([_thin(p[:k + 1], tol, False)[:-1], _thin(p[k:], tol, False)])

def split(blds, roads, trees, in_ground, far, away, reach, was_road=()):
    """the scene's lists less what is the city beyond the bends, and that: (blds, roads, trees), (blds, roads, trees). in_ground(points): do they lie in the tongues; far(c, rim): is a place there
    farther off than anything stands elsewhere; away(points): metres from the line; reach: how far the scene's streets go elsewhere; was_road: ids of the points' arrays of the streets' pieces that
    would not have been taken but for the tongues. (A street taken for one of the strips of the Loop, beyond the usual reach as well, stays with its section.)"""
    c = np.array([np.asarray(b[7], float).mean(0) for b in blds]).reshape(-1, 2); ib = {int(i) for i in np.flatnonzero(in_ground(c)) if far(c[i], RIM)}
    c = np.array([np.asarray(r[4], float).mean(0) for r in roads]).reshape(-1, 2); w = in_ground(c); d = away(c); ir = {i for i, r in enumerate(roads) if r[1] <= 3 and (id(r[4]) in was_road or w[i] and d[i] > reach + 100)}
    c = np.array([(t[1], t[2]) for t in trees], float).reshape(-1, 2); it = {int(i) for i in np.flatnonzero(in_ground(c)) if far(c[i], 0.0)}
    part = lambda L, k: ([v for i, v in enumerate(L) if i not in k], [v for i, v in enumerate(L) if i in k])
    (b0, b1), (r0, r1), (t0, t1) = part(blds, ib), part(roads, ir), part(trees, it); return (b0, r0, t0), (b1, r1, t1)

RAILROAD = 6                                                      # the kind of a strip that is a railroad's ground (src/far_city.h, FAR_RAILROAD)
def rails(L, far):
    """the railroads' ground as strips like the streets, where it lies in the tongues and farther off than anything stands elsewhere (far(points): a yes or no for each). L: (points, width); a yard is
    laid as several side by side, none wider than 30 m, that each may lie on its own ground"""
    out = []; S = []
    for p, w in L:
        p = np.asarray(p, float); m = int(math.ceil(w / 30.0)); d = np.gradient(p, axis=0); d /= np.hypot(*d.T)[:, None]; n = np.column_stack([-d[:, 1], d[:, 0]])
        S += [(p + n * w * ((k + 0.5) / m - 0.5), w / m + (0.4 if m > 1 else 0.0)) for k in range(m)]
    for p, w in S:
        d = np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / 10) + 1))[:-1, None] for a, b in zip(p[:-1], p[1:])] + [p[-1:]]); ok = np.asarray(far(d), bool); i = 0
        while i < len(d):
            j = i
            while j < len(d) and ok[j] and np.hypot(*np.diff(d[i:j + 1], axis=0).T).sum() < 400: j += 1      # (no piece much longer than a tile is wide)
            if j - i >= 2: out.append((0, RAILROAD, 0, w, d[i:j + 1] if j < len(d) and ok[j] else d[i:j]))
            i = j if j > i and j < len(d) and ok[j] else j + 1
    return out

def grid(root):
    """the wide grid's corner and step, as the route's table has them"""
    m = re.search(r'(-?\d+\.\d+), (-?\d+\.\d+), (\d+\.\d+), \d+, \d+, -?\d+\.\d+, grid', open(os.path.join(root, 'src/gen/route_howard_dempster.cpp')).read()); return tuple(float(v) for v in m.groups())

def ground(root):
    """the level of that ground where the route's wide grid has none of its own (data/far_ground.json: tools/far_ground.py)"""
    f = os.path.join(root, 'data/far_ground.json'); return json.load(open(f)) if os.path.exists(f) else None

BENDS = dict(name='FAR_BENDS', by='tools/build_scene.py (tools/far_city.py)', what="The city beyond the two bends of the 'L' at North Avenue and at Halsted Street: buildings, streets and trees by the tiles of the wide ground.",
             seen=14050.0, about=2300.0, plain=True, sides=False)      # (seen from midway between the two bends; nothing of it held or drawn but while the train is within 2,300 m of there, s 11,160 to 16,570: from farther off the houses about the line hide it)
def table(root, B, R, T, say=print, area=BENDS, G=None):
    """the text of one area's table (src/gen/far_city.cpp; tools/lakefront.py has the other). B: (section, type, levels, material, confidence, year, seed, outline, tags); R: (section, kind, flags, width, points[, a pair of
    numbers more, or more, for a deck: src/far_city.h]); T: (section, x, z, size, seed). G: the ground (none given: data/far_ground.json)"""
    gx, gz, gs = grid(root); side = gs * TILE; cell = lambda q: (int(math.floor((q[1] - gz) / side)), int(math.floor((q[0] - gx) / side)))
    def quarter(q): j, i = cell(q); return (1 if q[0] - gx - i * side >= side / 2 else 0) + (2 if q[1] - gz - j * side >= side / 2 else 0)
    b_ = [(cell(p.mean(0)), quarter(p.mean(0)), b, p) for b in B if b[1] != 5 or b[2] >= 4 for p in [_thin(np.asarray(b[7], float), 0.7, True)]]; b_.sort(key=lambda v: (v[0], v[1], tuple(v[3][0])))
    r_ = [(cell(p.mean(0)), r, p) for r in R for p in [np.asarray(r[4], float) if len(r) > 5 and r[2] & 4 else _thin(np.asarray(r[4], float), 0.4, False)]]; r_.sort(key=lambda v: (v[0], v[1][1], tuple(v[2][0]))); t_ = sorted((cell((t[1], t[2])), t) for t in T); cells = sorted({v[0] for v in b_} | {v[0] for v in r_} | {v[0] for v in t_})
    out = ['// GENERATED by %s - do not edit.\n// %s\n' % (area['by'], area['what']) +
           '// Roads and footprints: (c) OpenStreetMap contributors, ODbL 1.0.\n// Years built and building classes: Cook County Assessor\'s Office open data.\n#include "../far_city.h"\n\nstatic const float bpts[] = {\n']
    n = 0; rec = []
    for _, _, b, p in b_: out.append(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in p) + ',\n'); rec.append((n, len(p), b[1], b[2], b[3], b[4], b[5], b[6], b[8])); n += len(p)
    out.append(' 0};\nstatic const SceneBuilding blds[] = {\n' + ''.join(' {%d,%d,%d,%d,%d,%d,%d,%d,%d},\n' % r for r in rec) + ' {0,0,0,0,0,0,0,0,0}};\nstatic const float rpts[] = {\n')
    n = 0; rec = []
    for _, r, p in r_: q = list(p) + [v for h in r[5:6] for v in np.asarray(h, float).reshape(-1, 2)]; out.append(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in q) + ',\n'); rec.append((n, len(p), r[3], r[1], r[2] & 1 if r[1] <= RAILROAD else r[2])); n += len(q)
    out.append(' 0};\nstatic const SceneRoad roads[] = {\n' + ''.join(' {%d,%d,%.1ff,%d,%d},\n' % r for r in rec) + ' {0,0,0,0,0}};\nstatic const SceneTree trees[] = {\n')
    for k in range(0, len(t_), 6): out.append(' ' + ''.join('{%.1ff,%.1ff,%d,%d},' % tuple(t[1:5]) for _, t in t_[k:k + 6]) + '\n')
    out.append(' {0,0,0,0}};\nstatic const FarCell cells[] = {\n')
    nb = nr = nt = 0
    for c in cells:
        q = [sum(1 for v in b_ if v[0] == c and v[1] == k) for k in range(4)]; r = sum(1 for v in r_ if v[0] == c); t = sum(1 for v in t_ if v[0] == c)
        out.append(' {%d,%d,%d,{%d,%d,%d,%d},%d,%d,%d,%d},\n' % (c[1], c[0], nb, *q, nr, r, nt, t)); nb += sum(q); nr += r; nt += t
    G = G or ground(root); net = '{0, 0, 0, 0, 0, nullptr, nullptr, false}'; out.append(' {0,0,0,{0,0,0,0},0,0,0,0}};\n')
    if G:
        out.append('static const short level[] = {' + ','.join('%d' % round(v * 10) for v in G['level']) + '};\n'); net = '{%.1f, %.1f, %.1f, %d, %d, level, %s, %s}' % (G['x0'], G['z0'], G['step'], G['nx'], G['nz'], 'cover' if 'cover' in G else 'nullptr', 'true' if G.get('over') else 'false')
        if 'cover' in G: out.append('static const unsigned char cover[] = {' + ','.join('%d' % v for v in G['cover']) + '};\n')
    if G and G.get('over'): out.append('const double FAR_EAST[3] = {%.1f, %.1f, %.1f};\n' % (G['x0'], G['z0'], G['z0'] + G['step'] * (G['nz'] - 1)))
    out.append('const FarCity %s = {%d, cells, blds, bpts, roads, rpts, trees, %s, %.1f, %.1f, %s, %s};\n' % (area['name'], len(cells), net, area['seen'], area['about'], 'true' if area['plain'] else 'false', 'true' if area['sides'] else 'false')); say(area.get('say', 'the city beyond the bends') + ': %d buildings, %d pieces of street (%.1f km), %d trees, in %d tiles of 400 m' % (len(b_), len(r_), sum(np.hypot(*np.diff(p, axis=0).T).sum() for _, _, p in r_) / 1000, len(t_), len(cells)))
    return ''.join(out)
