#!/usr/bin/env python3
"""The level of the ground in the city beyond the two bends of the 'L' (tools/view_ground.py), where the route's wide grid has none: data/far_ground.json.

That grid is stored from 1,200 m west of the line to 1,200 m east of it, row by row, and carries each row's end value on beyond (src/route.h, grid_at). West of the bends the end of some rows lies
in the river, 5 m below the streets: a trench as wide as the river ran on to the horizon there. Here the land's own level takes the place of what was carried on, on a net of 100 m, which is enough
for ground that rises 3 m in 3 km. It is read at the middles of today's streets (OpenStreetMap; no bridge, no slip road, no expressway) on the state survey's lidar surface of 2022, the one the
buildings' heights are measured on (tools/roof_heights.py): what stands on a street, a car or a tree over it, is higher than the street, so of the readings about each node a low one is taken.

  python3 tools/far_ground.py          data/far_ground.json (from build/heights/lidar and build/scene)
"""
import glob, json, math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import roof_heights as H, view_ground
from scipy.spatial import cKDTree
ROOT = H.ROOT; STEP = 100.0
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
def streets(lo, hi):
    """places every 8 m along the middles of today's streets in a box"""
    out = []; seen = set()
    for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))):
        if not any(k in os.path.basename(f) for k in ('_T_', '_U_', '_west_')) or 'buildings' in f: continue
        for w in json.load(open(f))['elements']:
            t = w.get('tags', {})
            if w['id'] in seen or t.get('highway') not in ('primary', 'secondary', 'tertiary', 'residential', 'unclassified') or t.get('bridge', 'no') != 'no' or t.get('tunnel', 'no') != 'no' or 'geometry' not in w: continue
            seen.add(w['id']); p = np.array([H.proj(g['lat'], g['lon']) for g in w['geometry']])
            if (p.max(0) < lo).any() or (p.min(0) > hi).any(): continue
            out += [a + (b - a) * t_ for a, b in zip(p[:-1], p[1:]) for t_ in np.arange(0, 1, 8.0 / max(np.hypot(*(b - a)), 8.0))]
    return np.array(out)
def main():
    s, w, n, e = view_ground.box(600.0); x0, z1 = H.proj(s, w); x1, z0 = H.proj(n, e); x0, z0 = math.floor(x0 / STEP) * STEP, math.floor(z0 / STEP) * STEP; nx, nz = int((x1 - x0) / STEP) + 2, int((z1 - z0) / STEP) + 2
    p = streets((x0 - 300, z0 - 300), (x0 + nx * STEP + 300, z0 + nz * STEP + 300)); h = surface()(p); ok = ~np.isnan(h); p, h = p[ok], h[ok]; T = cKDTree(p); g = np.full((nz, nx), np.nan)
    for j in range(nz):
        for i in range(nx):
            k = T.query_ball_point((x0 + i * STEP, z0 + j * STEP), 110.0)
            if len(k) >= 8: g[j, i] = np.percentile(h[k], 25)
    print('%d readings along the streets; %d of %d nodes with eight and more within 110 m' % (len(p), (~np.isnan(g)).sum(), g.size))
    # what lies between (the river, a yard) from the nodes about it; then each evened with its neighbours, a street under a railroad's bridge being a dip of its own
    jj, ii = np.nonzero(~np.isnan(g)); K = cKDTree(np.stack([ii, jj], 1)); v = g[jj, ii]
    for j, i in zip(*np.nonzero(np.isnan(g))): d, k = K.query((i, j), 6); g[j, i] = (v[k] / d).sum() / (1 / d).sum()
    q = np.pad(g, 1, mode='edge'); g = np.median(np.stack([q[1 + a:1 + a + nz, 1 + b:1 + b + nx] for a in (-1, 0, 1) for b in (-1, 0, 1)]), 0); q = np.pad(g, 1, mode='edge'); g = sum(q[1 + a:1 + a + nz, 1 + b:1 + b + nx] * (4 if a == b == 0 else 2 if a == 0 or b == 0 else 1) for a in (-1, 0, 1) for b in (-1, 0, 1)) / 16
    json.dump({'note': "The level of the ground beyond the two bends of the 'L' at North Avenue and Halsted Street, metres over the sea, on a net of %d m from x0, z0 (metres east and south of the route's origin), row by row southward, west to east: read along today's streets on the state survey's lidar surface of 2022 (Illinois State Geological Survey, IL_Cook_DSM_2022). Made by tools/far_ground.py; used where the route's wide grid has no value of its own." % STEP,
               'x0': x0, 'z0': z0, 'step': STEP, 'nx': nx, 'nz': nz, 'level': [round(float(v), 1) for v in g.ravel()]}, open(os.path.join(ROOT, 'data/far_ground.json'), 'w'))
    print('x %.0f to %.0f, z %.0f to %.0f: %d by %d; %.1f to %.1f m' % (x0, x0 + (nx - 1) * STEP, z0, z0 + (nz - 1) * STEP, nx, nz, g.min(), g.max())); return x0, z0, g
if __name__ == '__main__': main()
