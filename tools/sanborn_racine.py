#!/usr/bin/env python3
"""Buildings of Racine from the Sanborn fire-insurance map of 1933 -> data/sanborn_racine_1933.json.

The City of Racine serves the 1933 Sanborn sheets as one rectified mosaic (tools/air_photos.py
fetches it as 'racine1933'). Sanborn coloured every building by what it was built of: yellow for
frame, pink for brick, blue for stone or concrete. This reads those patches of colour within the
scene's reach of the line and writes each as a building: its outline (the smallest rectangle about
the patch, shrunk to the patch's area), its material and its size. They are the buildings that
stood in 1933, drawn by surveyors, not stand-ins; how tall each was the sheets say in figures this
tool does not read, so storeys are guessed from kind and size in tools/build_scene.py."""
import os, sys, json, math, glob
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import air_photos as A
from scipy.ndimage import label, binary_opening, binary_closing, find_objects
from scipy.spatial import ConvexHull, cKDTree
ROOT = A.ROOT; N = A.N; SRC = 'racine1933'; PAD = 60
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy')); cos = math.cos(math.radians(meta['lat0']))
def proj(ll): ll = np.asarray(ll, float).reshape(-1, 2); return np.column_stack([np.radians(ll[:, 1] - meta['lon0']) * meta['RN'] * cos, -np.radians(ll[:, 0] - meta['lat0']) * meta['RM']])
ltree = cKDTree(line)
def padded(i, j):
    t = A.tile_rgb(SRC, i, j)
    if t is None: return None
    out = np.zeros((N + 2 * PAD, N + 2 * PAD, 3), np.uint8); out[PAD:PAD + N, PAD:PAD + N] = t
    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            if di == 0 and dj == 0: continue
            n = A.tile_rgb(SRC, i + di, j + dj)
            if n is None: continue
            xs = slice(0, PAD) if di < 0 else slice(PAD, PAD + N) if di == 0 else slice(PAD + N, PAD + N + PAD); ys = slice(0, PAD) if dj > 0 else slice(PAD, PAD + N) if dj == 0 else slice(PAD + N, PAD + N + PAD)
            nx = slice(N - PAD, N) if di < 0 else slice(0, N) if di == 0 else slice(0, PAD); ny = slice(N - PAD, N) if dj > 0 else slice(0, N) if dj == 0 else slice(0, PAD)
            out[ys, xs] = n[ny, nx]
    return out
def min_rect(pts):
    """The smallest rectangle about a set of points: centre, the two half-sizes, its direction."""
    if len(pts) < 3: return None
    try: h = pts[ConvexHull(pts).vertices]
    except Exception: return None
    best = None
    for a, b in zip(h, np.roll(h, -1, axis=0)):
        e = b - a; L = np.linalg.norm(e)
        if L < 1e-6: continue
        u = e / L; n = np.array([-u[1], u[0]]); pu = h @ u; pn = h @ n; w, d = pu.max() - pu.min(), pn.max() - pn.min()
        if best is None or w * d < best[0]: best = (w * d, (pu.max() + pu.min()) / 2 * u + (pn.max() + pn.min()) / 2 * n, w / 2, d / 2, u, n)
    return best
out = []; raw = []; mpp = A.T / N * math.cos(math.radians(42.72))           # metres of ground to the pixel
for f in sorted(glob.glob(os.path.join(A.AIR, SRC, '*.jpg'))):
    i, j = map(int, os.path.basename(f)[:-4].rsplit('_', 1)); img = padded(i, j)
    if img is None: continue
    r, g, b = [img[..., k].astype(np.float32) for k in range(3)]; mx = np.maximum(np.maximum(r, g), b); mn = np.minimum(np.minimum(r, g), b); sat = (mx - mn) / (mx + 1)
    frame = (sat > 0.45) & (r > 150) & (g > 120) & (b < 0.6 * g)                    # yellow
    brick = (sat > 0.35) & (r > 150) & (b > 110) & (g < 0.72 * np.minimum(r, b))    # pink
    stone = (sat > 0.45) & (b > 140) & (r < 0.55 * b) & (g < 0.8 * b)               # blue
    for name, m in (('frame', frame), ('brick', brick), ('stone', stone)):
        m = binary_closing(binary_opening(m, iterations=1), iterations=2); lab, n = label(m)
        for k, sl in enumerate(find_objects(lab), 1):
            yy, xx = np.nonzero(lab[sl] == k); area = len(yy) * mpp * mpp
            if area < 18 or area > 9000: continue
            cy, cx = yy.mean() + sl[0].start, xx.mean() + sl[1].start
            if not (PAD <= cx < PAD + N and PAD <= cy < PAD + N): continue           # its middle lies in a neighbouring tile: counted there
            pts = np.column_stack([xx + sl[1].start, yy + sl[0].start]).astype(float); mr = min_rect(pts)
            if mr is None: continue
            _, c, hw, hd, u, nn = mr; fill = len(yy) / max(1.0, 4 * hw * hd)
            if fill < 0.45 or min(hw, hd) * 2 * mpp < 2.5: continue                 # lettering, lines, stains
            raw.append((i, j, name, area, pts, c, hw, hd, u, max(hw, hd) / max(1e-6, min(hw, hd)), len(yy)))
# A small or squarish patch does not say which way it lies; it is set square to the nearest long one.
longs = [r for r in raw if r[9] >= 1.4 and r[3] >= 50]
def gpix(r): return np.array([r[0] * N + r[5][0], -(r[1] + 1) * N + r[5][1]])
ltr = cKDTree(np.array([gpix(r) for r in longs])) if longs else None
for r in raw:
    i, j, name, area, pts, c, hw, hd, u, asp, npx = r
    if (asp < 1.4 or area < 50) and ltr is not None:
        dq, iq = ltr.query(gpix(r))
        if dq < 250:
            u = longs[iq][8]; nn = np.array([-u[1], u[0]]); pu = pts @ u; pn = pts @ nn
            c = (pu.max() + pu.min()) / 2 * u + (pn.max() + pn.min()) / 2 * nn; hw, hd = (pu.max() - pu.min()) / 2 + 0.5, (pn.max() - pn.min()) / 2 + 0.5
    nn = np.array([-u[1], u[0]]); fill = npx / max(1.0, 4 * hw * hd)
    if True:
        if True:
            k_ = math.sqrt(min(1.0, fill * 1.05)); hw, hd = hw * k_, hd * k_           # the rectangle shrunk to the patch's area
            corners = np.array([c + u * sx * hw + nn * sz * hd for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            gx = i * N + (corners[:, 0] - PAD); gy = -(j + 1) * N + (corners[:, 1] - PAD)
            la, lo = A.unmerc(gx / N * A.T, -gy / N * A.T); ll = np.column_stack([la, lo]); d, kk = ltree.query(proj(ll).mean(0))
            if d > 840.0: continue
            out.append({'material': name, 'area': round(float(area), 1), 'poly': [[round(float(v), 6) for v in p] for p in ll]})
import collections
print('Sanborn 1933, Racine: %d buildings within reach of the line' % len(out), dict(collections.Counter(b['material'] for b in out)), 'median area %.0f m2' % np.median([b['area'] for b in out]) if out else '')
json.dump({'note': 'Made by tools/sanborn_racine.py from the Sanborn fire-insurance map of Racine, 1933 (City of Racine GIS image service Sanborn/Sanborn_1933): every coloured building within reach of the line. See the tool and docs/PHOTO_SURVEY.md.',
           'buildings': out}, open(os.path.join(ROOT, 'data/sanborn_racine_1933.json'), 'w'), separators=(',', ':'))
