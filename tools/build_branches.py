#!/usr/bin/env python3
"""Other tracks that joined the route in 1950, as scenery (and later as paths for other trains).

Reads the same OpenStreetMap extracts and elevation rasters as tools/build_route.py and writes
src/gen/branches.cpp: points 7.62 m apart along each track, each naming the next.

  - every track in the extracts that is not one of the route's own and is not in tunnel, the
    steam railroads and lines since abandoned included (that each was there in 1950 is ASSUMED): the Ravenswood branch from the junction north of Belmont, the Evanston
    line north of Howard, the incline to the State Street subway (1943) north of Armitage, and
    the like, out to REACH from the route;
  - the outer pair of the four tracks from Armitage to Chicago Avenue. Today's map has two
    tracks there: the middle pair, with the island platforms at Sedgwick outside them. The outer
    pair is drawn TRACK_GAP either side of them, level with them. ASSUMED positions.

Heights: steel structure (the map's bridge tag) stands 6.4 m over street level as on the route;
other track lies on the ground the elevation data shows (which includes surviving embankments).
Where a track leaves the route it starts at the route's rail height and eases to its own over 150 m.
"""
import os, json, math, csv
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIRS = ['build/south', 'build/south2', 'build/south3', 'build/south4']
DEMS = [('build/south/dem_south.tif', (-87.690, 41.955, -87.640, 42.027)),
        ('build/south2/dem_south2.tif', (-87.685, 41.928, -87.635, 41.957)),
        ('build/south3/dem_south3.tif', (-87.672, 41.8885, -87.622, 41.934)),
        ('build/south4/dem_south4.tif', (-87.650, 41.860, -87.610, 41.889))]
NORTH_BBOX = (-87.780, 42.004, -87.650, 42.076)
REACH = 1500.0; PITCH = 7.62; SECTION = 200.0; TRACK_GAP = 3.9
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
line = np.load(os.path.join(ROOT, 'build/route_line.npy')); STEP = meta['step']
tracks = np.load(os.path.join(ROOT, 'build/route_tracks.npy'))
prof = list(csv.DictReader(open(os.path.join(ROOT, 'build/route_profile.csv'))))
rail_y = np.array([float(r['rail']) for r in prof])
NSEC = int((len(line) - 1) * STEP / SECTION) + 1
tleft = np.minimum(tracks[:, 3], np.where(tracks[:, :3] < 900, tracks[:, :3], 0).min(1))
tan_ = np.gradient(line, axis=0); tan_ /= np.linalg.norm(tan_, axis=1)[:, None]
right_ = np.stack([-tan_[:, 1], tan_[:, 0]], axis=1)                    # x east, z south
coslat = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
def locate(pts):
    pts = np.asarray(pts, float).reshape(-1, 2); k = np.empty(len(pts), int); d = np.empty(len(pts))
    for a in range(0, len(pts), 1000):
        q = pts[a:a + 1000]; dd = ((q[:, None, :] - line[None, :, :]) ** 2).sum(-1)
        k[a:a + 1000] = dd.argmin(1); d[a:a + 1000] = np.sqrt(dd.min(1))
    return k, d
def on_route(pts, margin):
    k, d = locate(pts); rel = pts - line[k]
    lat = (rel * right_[k]).sum(1)
    return (lat > tleft[k] - margin) & (lat < margin) & (np.abs((rel * tan_[k]).sum(1)) < 12)
dems = [(np.array(Image.open(os.path.join(ROOT, p))).astype(float), box) for p, box in DEMS]
north = np.hstack([np.array(Image.open(os.path.join(ROOT, 'build/dem2_%d.tif' % k))) for k in (0, 1)]).astype(float)
def sample(d, box, lon, lat):
    H_, W_ = d.shape
    fx = (lon - box[0]) / (box[2] - box[0]) * W_ - 0.5; fy = (box[3] - lat) / (box[3] - box[1]) * H_ - 0.5
    x0 = np.clip(np.floor(fx).astype(int), 0, W_ - 2); y0 = np.clip(np.floor(fy).astype(int), 0, H_ - 2)
    u = np.clip(fx - x0, 0, 1); v = np.clip(fy - y0, 0, 1)
    return d[y0, x0] * (1 - u) * (1 - v) + d[y0, x0 + 1] * u * (1 - v) + d[y0 + 1, x0] * (1 - u) * v + d[y0 + 1, x0 + 1] * u * v
def ground(pts):
    lat = meta['lat0'] + np.degrees(-pts[:, 1] / meta['RM']); lon = meta['lon0'] + np.degrees(pts[:, 0] / (meta['RN'] * coslat))
    out = np.full(len(pts), np.nan)
    for d, box in reversed(dems):
        ins = (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2]); out = np.where(ins, sample(d, box, lon, lat), out)
    ins = (lat >= NORTH_BBOX[1]) & (lon >= NORTH_BBOX[0]) & (lon <= NORTH_BBOX[2]) & (lat <= NORTH_BBOX[3])
    return np.where(ins, sample(north, NORTH_BBOX, lon, lat), out)

ways = {}
for fn in [os.path.join(d, 'osm_rail.json') for d in DIRS] + ['build/scene/osm_%s.json' % k for k in 'ACN']:
    for e in json.load(open(os.path.join(ROOT, fn)))['elements']:
        t = e.get('tags', {})
        # 'L' tracks, yards and sidings among them; the steam railroads; and lines since abandoned
        if e['type'] != 'way' or t.get('railway') not in ('subway', 'rail', 'abandoned', 'razed', 'disused') or t.get('tunnel') not in (None, 'no') or len(e.get('geometry', [])) < 2: continue
        if t.get('service') in ('parking_aisle',) or 'highway' in t: continue
        e['nodes'] = [(round(g['lat'], 7), round(g['lon'], 7)) for g in e['geometry']]      # nodes by where they are: not every extract names them
        if e['id'] not in ways or len(e['geometry']) > len(ways[e['id']]['geometry']): ways[e['id']] = e
# join ways end to end where exactly two meet (a third way at a node is a junction: the chains stop there)
ends = {}
for w in ways.values():
    for n in (w['nodes'][0], w['nodes'][-1]): ends.setdefault(n, []).append(w['id'])
used = set(); chains = []
def is_l(w):       # 2 on the 'L' structure, 0 a steam railroad (it crosses the route on its own bridge), 1 anything else
    t = w['tags']
    if t.get('service') == 'crossover': return 5 if t.get('bridge') not in (None, 'no') else 4      # the switches between running tracks: kept even among the route's own tracks
    if t.get('service') in ('yard', 'siding', 'spur'): return 3      # a yard track, siding or spur lies on the ground as the ground is (Howard yard stood on fill)
    if t.get('railway') == 'subway' and t.get('bridge') not in (None, 'no'): return 2
    return 0 if t.get('railway') == 'rail' else 1
for wid in sorted(ways):
    if wid in used: continue
    used.add(wid); w = ways[wid]
    ids = list(w['nodes']); geo = [(g['lat'], g['lon']) for g in w['geometry']]; br = [is_l(w)] * len(ids)
    for head in (False, True):
        while True:
            n = ids[0] if head else ids[-1]
            nxt = [i for i in ends.get(n, []) if i not in used]
            if len(ends.get(n, [])) != 2 or not nxt: break
            v = ways[nxt[0]]; used.add(v['id'])
            vi = list(v['nodes']); vg = [(g['lat'], g['lon']) for g in v['geometry']]; vb = [is_l(v)] * len(vi)
            if head:
                if vi[-1] != n: vi, vg = vi[::-1], vg[::-1]
                ids = vi[:-1] + ids; geo = vg[:-1] + geo; br = vb[:-1] + br
            else:
                if vi[0] != n: vi, vg = vi[::-1], vg[::-1]
                ids += vi[1:]; geo += vg[1:]; br += vb[1:]
    chains.append((np.array([proj(*g) for g in geo]), np.array(br, int)))

def resample(p, flags):
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    n = max(2, int(s[-1] / PITCH) + 1); t = np.linspace(0, s[-1], n)
    idx = np.clip(np.searchsorted(s, t, side='right') - 1, 0, len(p) - 2)
    return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1), flags[idx]
def roll(v, half, q):
    return np.array([np.percentile(v[max(0, i - half):i + half + 1], q) for i in range(len(v))])
def smooth(v, sigma):
    h = int(3 * sigma); k = np.exp(-0.5 * (np.arange(-h, h + 1) / sigma) ** 2); k /= k.sum()
    return np.convolve(np.concatenate([np.full(h, v[0]), v, np.full(h, v[-1])]), k, 'valid')
runs = []       # (points, y, steel)
for p, br in chains:
    if len(p) < 2: continue
    q, b = resample(p, br)
    k, d = locate(q)
    keep = (~(on_route(q, 1.2) & (b > 0)) | (b >= 4)) & (d < REACH)
    i = 0
    while i < len(q):
        if not keep[i]: i += 1; continue
        j = i
        while j < len(q) and keep[j]: j += 1
        if j - i >= 2:      # short connecting pieces between switches are kept: without them tracks do not join
            a0, a1 = max(i - 1, 0), min(j + 1, len(q))        # one point back onto the route's track, so the turnout closes
            pts = q[a0:a1]; code = b[a0:a1]; g = ground(pts)
            if np.isnan(g).any(): ok = ~np.isnan(g); pts, code, g = pts[ok], code[ok], g[ok]
            steel = (code == 2) | (code == 5)
            if len(pts) >= 4:
                # a structure follows the level of the street, not the ground under each bent
                lvl = roll(roll(g, 10, 25), 40, 50) + 6.4 - 0.55      # as the route's own rule: rail 0.55 m below the 6.4 m line
                y = np.where(steel, lvl, roll(g, 6, 75) + 0.45)
                kx, dx = locate(pts); xo = (code >= 4) & (dx < 30)                # a crossover lies in the route's own track bed, at its rail height
                y = np.where(xo, rail_y[kx], y)       # on the ground: the upper quartile over 90 m carries it across the streets it bridges
                kk, dd = locate(pts)
                for end in (0, -1):                               # leaving the route: start at its rail height
                    if dd[end] < 30 and code[end] > 0:
                        dist = np.arange(len(pts)) * PITCH if end == 0 else np.arange(len(pts))[::-1] * PITCH
                        wgt = np.clip(1 - dist / 150.0, 0, 1); wgt = wgt * wgt * (3 - 2 * wgt)
                        y = y * (1 - wgt) + rail_y[kk[end]] * wgt
                y = smooth(y, 3.0)
                # beside the route a track stands at the route's own rail height (a yard on the same fill, the
                # tracks of a junction): full weight within 6 m of the route's tracks, none beyond 56 m.
                # Not for a steam railroad, nor for an old line that only passes by.
                rel = pts - line[kk]; latr = (rel * right_[kk]).sum(1)
                db = np.maximum(0, np.maximum(tleft[kk] - latr, latr)) + np.maximum(0, np.abs((rel * tan_[kk]).sum(1)) - 6)
                wj = np.clip(1 - (db - 6) / 50.0, 0, 1); wj = wj * wj * (3 - 2 * wj)
                if code.max() == 0 or (code.max() == 1 and min(dd[0], dd[-1]) > 30): wj = wj * 0
                y = y * (1 - wj) + rail_y[kk] * wj
                runs.append([pts, y, (steel | ((y - g > 2.5) & (code != 3) & (code != 4))).astype(int) + 4 * (code == 3), wj])
        i = j
# the outer pair from Chicago Avenue to the subway portal
has_mid = tracks[:, 0] < 900
portal = int(np.argmax(has_mid)) if has_mid.any() else 0
chi = int(dict((n_, s_) for n_, s_ in meta['l_stations']).get('Chicago', 0) / STEP) + 30      # four tracks began at the tower north of Chicago Avenue: two south of it
if False and portal > chi + 40:      # left out for now: with them the stations between need the Electroliner on the outer track, a rebuild of that stretch
    n_ = portal - 4; ar = np.arange(chi, n_)
    taper = np.clip(np.minimum(n_ - ar, ar - chi) * STEP / 60.0, 0, 1); taper = taper * taper * (3 - 2 * taper)
    for off in (TRACK_GAP * taper, tracks[chi:n_, 3] - TRACK_GAP * taper):
        p = line[chi:n_] + right_[chi:n_] * np.asarray(off)[:, None]
        q, _ = resample(p, np.ones(len(p), int))
        kk, _ = locate(q)
        runs.append([q, rail_y[kk], np.ones(len(q), int), np.ones(len(q))])
# where tracks meet end to end they meet at one height: each end eases to the junction's over 60 m
junc = {}
for r_ in runs:
    for end in (0, -1): junc.setdefault((round(r_[0][end, 0]), round(r_[0][end, 1])), []).append((r_, end))
for key, mem in junc.items():
    if len(mem) < 2: continue
    hard = [(r_, e) for r_, e in mem if not (r_[2][e] & 4) or r_[3][e] > 0.5]      # members whose height here is their own, not the ground's
    if not hard: continue                                                        # yard track to yard track: both lie on the ground
    Y = float(np.mean([r_[1][e] for r_, e in hard]))
    for r_, e in mem:
        n_ = len(r_[0]); dist = (np.arange(n_) if e == 0 else np.arange(n_)[::-1]) * PITCH
        u = np.clip(1 - dist / 60.0, 0, 1); u = u * u * (3 - 2 * u)
        r_[1] = r_[1] * (1 - u) + Y * u
        if r_[2][e] & 4: r_[3] = np.maximum(r_[3], u)
rows = []
for pts, y, steel, wj in runs:
    kk, _ = locate(pts)
    for i in range(len(pts)):
        rows.append((pts[i, 0], pts[i, 1], y[i], len(rows) + 1 if i + 1 < len(pts) else -1, int(min(kk[i] * STEP / SECTION, NSEC - 1)), int(steel[i]) | (2 if i % 2 == 0 else 0) | (int(round(wj[i] * 15)) << 3)))
with open(os.path.join(ROOT, 'src/gen/branches.cpp'), 'w') as f:
    f.write('// Generated by tools/build_branches.py: other tracks that joined the route. Do not edit.\n#include "../scene.h"\n')
    f.write('extern const SceneRail BRANCH_RAILS[] = {\n' + ''.join('  {%.2ff, %.2ff, %.2ff, %d, %d, %d},\n' % r for r in rows) + '  {0, 0, 0, -1, -1, 0}\n};\nextern const int NBRANCH_RAILS = %d;\n' % len(rows))
print('%d tracks, %.1f km, %d points' % (len(runs), sum(len(r[0]) for r in runs) * PITCH / 1000, len(rows)))
for pts, y, steel, wj in sorted(runs, key=lambda r: locate(r[0][:1])[0][0]):
    kk, dd = locate(pts)
    print('  from s=%5.0f (%4.0f m off) to s=%5.0f (%4.0f m off): %5.0f m, steel %3d%%, rail %.1f..%.1f' % (kk[0] * STEP, dd[0], kk[-1] * STEP, dd[-1], len(pts) * PITCH, 100 * (steel & 1).mean(), y.min(), y.max()))
