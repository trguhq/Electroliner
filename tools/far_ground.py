#!/usr/bin/env python3
"""The level of the ground in the city beyond the two bends of the 'L' (tools/view_ground.py), where the route's wide grid has none: data/far_ground.json.

That grid is stored from 1,200 m west of the line to 1,200 m east of it, row by row, and carries each row's end value on beyond (src/route.h, grid_at). West of the bends the end of some rows lies
in the river, 5 m below the streets: a trench as wide as the river ran on to the horizon there. Here the land's own level takes the place of what was carried on, on a net of 100 m, which is enough
for ground that rises 3 m in 3 km. It is read at the middles of today's streets (OpenStreetMap; no bridge, no slip road, no expressway) on the state survey's lidar surface of 2022, the one the
buildings' heights are measured on (tools/roof_heights.py): what stands on a street, a car or a tree over it, is higher than the street, so of the readings about each node a low one is taken.

  python3 tools/far_ground.py               data/far_ground.json (from build/heights/lidar and build/scene)
  python3 tools/far_ground.py ravenswood    data/far_ground_ravenswood.json (and from build/ravenswood): the same for the ground along the Ravenswood 'L' and the land between it and Riverview Park, in one piece.
                                            Where the two nets lie over one another this one has the other's levels. About Riverview it lies UNDER metres below the park's own ground (data/landmark_ground.csv), which
                                            comes down to it all round (src/riverview.cpp): a doubled ground, or a step, would show otherwise. It says too what the ground is made of: a city's within `town`, the outline
                                            of what is built there, and beyond that the great plain's (cover), but for what stands about the main line and beyond the bends
"""
import csv, glob, json, math, os, re, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import roof_heights as H, view_ground
from scipy.spatial import cKDTree
ROOT = H.ROOT; STEP = 100.0; UNDER = 0.7; PLAIN = 103      # (PLAIN: src/far_city.h, FAR_PLAIN_LAND)
def surface():
    """a function: the lidar surface at places (x, z), metres over the sea; nan where there is none"""
    from PIL import Image
    kept = {}
    def at(p):
        p = np.asarray(p, float).reshape(-1, 2); out = np.full(len(p), np.nan); c = np.floor(p / H.Q).astype(int)
        for i, j in set(map(tuple, c.tolist())):
            if (i, j) not in kept:
                f = os.path.join(H.RAW, 'lidar/%d_%d.tif' % (i, j)); v = None
                if os.path.exists(f): v = np.array(Image.open(f), np.float32); v[(v < -1000) | (v > 100000)] = np.nan; v *= 0.3048006096
                kept[i, j] = (v, H.merc(*H.unproj(i * H.Q - H.RIM, (j + 1) * H.Q + H.RIM)), H.merc(*H.unproj((i + 1) * H.Q + H.RIM, j * H.Q - H.RIM)))
            v, a, b = kept[i, j]; k = np.nonzero((c == (i, j)).all(1))[0]
            if v is None: continue
            m = np.array([H.merc(*H.unproj(*q)) for q in p[k]]); x = np.clip(((m[:, 0] - a[0]) * H.N / (b[0] - a[0])).astype(int), 0, H.N - 1); y = np.clip(((b[1] - m[:, 1]) * H.N / (b[1] - a[1])).astype(int), 0, H.N - 1); out[k] = v[y, x]
        return out
    return at
def streets(lo, hi, raven=False):
    """places every 8 m along the middles of today's streets in a box"""
    out = []; seen = set()
    for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))) + (sorted(glob.glob(os.path.join(ROOT, 'build/ravenswood/osm_*.json'))) if raven else []):
        if not raven and not any(k in os.path.basename(f) for k in ('_T_', '_U_', '_west_')) or 'buildings' in f: continue
        for w in json.load(open(f))['elements']:
            t = w.get('tags', {})
            if w['id'] in seen or t.get('highway') not in ('primary', 'secondary', 'tertiary', 'residential', 'unclassified') or t.get('bridge', 'no') != 'no' or t.get('tunnel', 'no') != 'no' or 'geometry' not in w: continue
            seen.add(w['id']); p = np.array([H.proj(g['lat'], g['lon']) for g in w['geometry']])
            if (p.max(0) < lo).any() or (p.min(0) > hi).any(): continue
            out += [a + (b - a) * t_ for a, b in zip(p[:-1], p[1:]) for t_ in np.arange(0, 1, 8.0 / max(np.hypot(*(b - a)), 8.0))]
    return np.array(out)
def park():
    """Riverview Park's own ground as src/riverview.cpp draws it, x and z: from the far bank of the river to Western Avenue and from Addison Street to Belmont Avenue; and its level"""
    t = open(os.path.join(ROOT, 'src/riverview.cpp')).read(); bank = lambda n: np.array([[float(v) for v in q] for q in re.findall(r'\{(-?[\d.]+), (-?[\d.]+)\}', re.search(r'const P2 %s\[\] = \{(.*?)\};' % n, t).group(1))]) + [-1000.0, 8000.0]
    w, e = bank('BANK_W'), bank('BANK_E'); g = {r['name']: r for r in csv.DictReader(open(os.path.join(ROOT, 'data/landmark_ground.csv'), encoding='utf-8'))}['Riverview Park']; assert g['over'] == '1', 'the park has to keep its own level (data/landmark_ground.csv, over)'
    north, south = w[0, 1] - 24.5, 8000.0 + 898.5 + 24.5; return np.vstack([[w[0, 0] - 12.5, north], [-1240.0 + 33.0, north], [-1221.0 + 33.0, south], [e[-1, 0] + 12.5, south], e[-1] + [12.5, 0], w[::-1] - [12.5, 0]]), float(g['ground_m'])
def off(poly, pts):
    """how far each place lies outside an outline (0: in it)"""
    out = np.full(len(pts), 1e9)
    for a, b in zip(poly, np.roll(poly, -1, 0)): d = b - a; t = np.clip(((pts - a) @ d) / (d @ d), 0, 1); out = np.minimum(out, np.hypot(*(pts - (a + t[:, None] * d)).T))
    return np.where(H.inside(poly, pts[:, 0], pts[:, 1]), 0.0, out)
def main(raven=False):
    if raven: s, w, n, e = view_ground.box(500.0, 'ravenswood')
    else: s, w, n, e = view_ground.box(600.0, 'bends')
    x0, z1 = H.proj(s, w); x1, z0 = H.proj(n, e); x0, z0 = math.floor(x0 / STEP) * STEP, math.floor(z0 / STEP) * STEP; nx, nz = int((x1 - x0) / STEP) + 2, int((z1 - z0) / STEP) + 2
    p = streets((x0 - 300, z0 - 300), (x0 + nx * STEP + 300, z0 + nz * STEP + 300), raven); h = surface()(p); ok = ~np.isnan(h); p, h = p[ok], h[ok]; T = cKDTree(p); g = np.full((nz, nx), np.nan)
    for j in range(nz):
        for i in range(nx):
            k = T.query_ball_point((x0 + i * STEP, z0 + j * STEP), 110.0)
            if len(k) >= 8: g[j, i] = np.percentile(h[k], 25)
    print('%d readings along the streets; %d of %d nodes with eight and more within 110 m' % (len(p), (~np.isnan(g)).sum(), g.size))
    # what lies between (the river, a yard) from the nodes about it; then each evened with its neighbours, a street under a railroad's bridge being a dip of its own
    jj, ii = np.nonzero(~np.isnan(g)); K = cKDTree(np.stack([ii, jj], 1)); v = g[jj, ii]
    for j, i in zip(*np.nonzero(np.isnan(g))): d, k = K.query((i, j), 6); g[j, i] = (v[k] / d).sum() / (1 / d).sum()
    q = np.pad(g, 1, mode='edge'); g = np.median(np.stack([q[1 + a:1 + a + nz, 1 + b:1 + b + nx] for a in (-1, 0, 1) for b in (-1, 0, 1)]), 0); q = np.pad(g, 1, mode='edge'); g = sum(q[1 + a:1 + a + nz, 1 + b:1 + b + nx] * (4 if a == b == 0 else 2 if a == 0 or b == 0 else 1) for a in (-1, 0, 1) for b in (-1, 0, 1)) / 16
    note = "The level of the ground %s, metres over the sea, on a net of %d m from x0, z0 (metres east and south of the route's origin), row by row southward, west to east: read along today's streets on the state survey's lidar surface of 2022 (Illinois State Geological Survey, IL_Cook_DSM_2022). Made by tools/far_ground.py; used where the route's wide grid has no value of its own."
    out = {'x0': x0, 'z0': z0, 'step': STEP, 'nx': nx, 'nz': nz}; name = 'far_ground.json'; where = "beyond the two bends of the 'L' at North Avenue and Halsted Street"
    if raven:
        B = json.load(open(os.path.join(ROOT, 'data/far_ground.json'))); N = np.stack(np.meshgrid(x0 + np.arange(nx) * STEP, z0 + np.arange(nz) * STEP), -1).reshape(-1, 2); assert B['step'] == STEP and not (B['x0'] - x0) % STEP and not (B['z0'] - z0) % STEP
        i, j = ((N - [B['x0'], B['z0']]) / STEP).round().astype(int).T; same = (i >= 0) & (j >= 0) & (i < B['nx']) & (j < B['nz']); had = np.array(B['level']); lv = g.ravel().copy(); print('where the two nets lie over one another they were %.2f m apart on the mean, %.2f at most' % (np.abs(lv[same] - had[j[same] * B['nx'] + i[same]]).mean(), np.abs(lv[same] - had[j[same] * B['nx'] + i[same]]).max())); lv[same] = had[j[same] * B['nx'] + i[same]]
        P, L = park(); d = off(P, N); f = np.clip((d - 145.0) / 200.0, 0, 1); f = f * f * (3 - 2 * f); print("the ground's true level about Riverview's own: %.1f to %.1f m; the park's %.1f" % (lv[d < 150].min(), lv[d < 150].max(), L)); lv = lv * f + (L - UNDER) * (1 - f); g = lv.reshape(nz, nx)
        m = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); far = cKDTree(np.load(os.path.join(ROOT, 'build/route_line.npy'))[:, :2]).query(N)[0]; bends = view_ground.tester(H.proj, 'bends'); ring = [N + [a, b] for a in (-300, 0, 300) for b in (-300, 0, 300)]
        out['cover'] = np.where((far > 1000.0) & ~np.any([bends(r) for r in ring], 0), PLAIN, 0).tolist(); out['town'] = [[round(float(v), 1) for v in H.proj(*q)] for q in view_ground.RAVEN['outline']]; t = np.vstack([np.array(out['town']), P, np.array([H.proj(*q) for q in view_ground.RAVEN['land']])]); out['park'] = [math.floor((P[:, 0].min() - 350) / STEP) * STEP, math.floor((P[:, 1].min() - 350) / STEP) * STEP, math.ceil((P[:, 0].max() + 350) / STEP) * STEP, math.ceil((P[:, 1].max() + 350) / STEP) * STEP]
        out['tiles'] = [float(v) for v in np.hstack([P.min(0) - 130, P.max(0) + 130])]; t = np.vstack([t, np.array(out['tiles']).reshape(2, 2)]); out['box'] = [float(v) for v in np.hstack([t.min(0), t.max(0)])]
        name = 'far_ground_ravenswood.json'; where = "along the Ravenswood 'L' and between it and Riverview Park"; note += " cover: what the ground is made of, by the nearest node, outside `town` (%d the great plain's, 0 as along the line there). park: where it goes before a line's own grid, about Riverview Park. tiles, box: where the tiles of the wide ground are drawn for it, beside the town and the land; and the box about all of it." % PLAIN
    json.dump({'note': note % (where, STEP), **out, 'level': [round(float(v), 1) for v in g.ravel()]}, open(os.path.join(ROOT, 'data', name), 'w'))
    print('x %.0f to %.0f, z %.0f to %.0f: %d by %d; %.1f to %.1f m' % (x0, x0 + (nx - 1) * STEP, z0, z0 + (nz - 1) * STEP, nx, nz, g.min(), g.max())); return x0, z0, g
if __name__ == '__main__': main('ravenswood' in sys.argv[1:])
