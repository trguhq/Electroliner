#!/usr/bin/env python3
"""The side tracks as a line of its own sees them (src/line.h: LineData::rails).

    python3 tools/line_rails.py ravenswood          -> src/gen/rails_ravenswood.cpp

Every side track of the world stands once, in src/gen/branches.cpp (tools/build_branches.py), laid for the main line and the Evanston
line; that file is not touched here. This writes for another line what is different on it:

  - which of those tracks, beyond the place where it leaves the main line, lie within its reach, and the section of it that draws each point (short
    of that place they are the main line's, by its sections). Left out: what lies in the line's own bed, the map's copy of its two tracks and the
    crossovers of our own day between them, and the crossovers at the junction that its own way across takes the place of;
  - the tracks it needs besides: the main line's own running on from the junction, which are side tracks here; another railroad's beside it where the
    list, made for the main line's reach, stops short; and the yard at its terminal.

The simulator puts the two together when the line is chosen (src/line.cpp). Run after tools/build_line.py for the line, and again after tools/build_branches.py.
"""
import csv, glob, json, math, os, re, sys
import numpy as np
from scipy.spatial import cKDTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); LINE = sys.argv[1]; U = LINE.upper()
REACH, PITCH, SECTION, STEP, NOSEC = 1500.0, 7.62, 200.0, 5.0, -1000
STEEL, BENT, YARD, FULL, POST, ALONE, SPAN, GRADED, LEVELLED, OWN_MAIN = 1, 2, 4, 15 << 3, 128, 256, 512, 8388608, 16777216, 524288      # a point's kind (src/world.cpp); FULL: its height is as given
C = {'ravenswood': {
    'main': [('ours', None), ('track 3', 0), ('track 2', 1), ('track 1', 3)],          # the main line's tracks running on from the junction, by their column in build/route_tracks.npy
    'maps': ['build/south/osm_rail.json', 'build/south2/osm_rail.json', 'build/ravenswood/osm_api.json'],
    'railroad': ('UP Kenosha Subdivision', 7730.0, 9950.0),                              # the Chicago & North Western, south of where the world's list has it (z from, to): three tracks, the third since taken up
    # The terminal's yard. Of June 1950 (data/ravenswood_1950.json, terminal): fifteen tracks, stub ends at Lawrence Avenue, which are today's to 2 m, so the map's ways are taken; not those of our own day,
    # the yard's sixteenth track, the crossovers in the throat, and what lies by the shop now.
    'yard': [1328459091, 1328459089, 1328459090, 1328459087, 1328459088, 112757006, 112757020, 112757023, 112757007, 112757003, 112757012, 112757017,
             112756999, 112757021, 112757011, 112757019, 112757000, 112757001, 112757008, 860211788, 112757018, 1328459093, 112757015, 112757002],
    'shop': 5813.0,                                                                      # its two tracks run into the shop, as far as this z
    'by_shop': ((-3252.2, 5870.2), -3250.4, 3.7, 3, -0.0215, 5725.5),                   # the three beside it leave the ladder from its end here on; the first one's x abreast of the shop (its wall is at -3252.9), how far apart, how many, how much to the west a metre north, and where they end
    'lead': (-3108.0, 4.0)}}[LINE]                                                       # the yard's lead leaves the outbound track here (x), and runs on beside it, this far off, as the terminal's third track

def load(d): return (np.load(os.path.join(ROOT, d, 'route_line.npy')), np.load(os.path.join(ROOT, d, 'route_tracks.npy')), np.array([float(r['rail']) for r in csv.DictReader(open(os.path.join(ROOT, d, 'route_profile.csv')))]))
def frame(L): t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; return t, np.stack([-t[:, 1], t[:, 0]], axis=1)
meta = json.load(open(os.path.join(ROOT, 'build/line_%s/route_meta.json' % LINE))); S0, K0 = meta['s0'], int(round((meta['s0'] + meta['keep']) / STEP))
ML, MT, MR = load('build'); L, T, R = load('build/line_' + LINE); mt, mr = frame(ML); lt, lr = frame(L); tree = cKDTree(L); NSEC = int((len(L) - 1) * STEP / SECTION) + 1
coslat = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
def locate(p): d, k = tree.query(np.asarray(p, float).reshape(-1, 2)); return k, d
def section(p): k, d = locate(p); return np.where(d < REACH, np.minimum(k * STEP / SECTION, NSEC - 1).astype(int), NOSEC)
def own_bed(p, y):
    """is a place on one of the line's own two tracks beyond the junction (within 1.3 m of its middle, at its level)?"""
    k, _ = locate(p); rel = p - L[k]; lat = (rel * lr[k]).sum(1); along = np.abs((rel * lt[k]).sum(1)); return (k > K0 + 1) & (along < 6) & (np.abs(y - R[k]) < 2.5) & (np.minimum(np.abs(lat), np.abs(lat - T[k, 3])) < 1.3)

# ---- the world's list ----
src = open(os.path.join(ROOT, 'src/gen/branches.cpp')).read()
W = np.array([tuple(float(x) for x in g) for g in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\}', src)]); nxt = W[:, 3].astype(int); msec = W[:, 4].astype(int)
start = [0] + [i + 1 for i in range(len(W) - 1) if nxt[i] != i + 1] + [len(W)]; KA = int(round(S0 / SECTION)); runs, dropped = [], []
for a, b in zip(start[:-1], start[1:]):
    q, y = W[a:b, :2], W[a:b, 2]; far = (msec[a:b] >= KA) | (msec[a:b] == NOSEC)      # (points before the junction's section are drawn as on the main line)
    if not far.any() or b - a < 2: continue
    sec = np.where(far, section(q), msec[a:b])
    if not (sec[far] != NOSEC).any(): continue
    if own_bed(q, y).any(): dropped.append((a, b, float(np.hypot(*np.diff(q, axis=0).T).sum()), tuple(q[0].round()), tuple(q[-1].round()))); continue
    runs.append((a, b, sec))
print("of the world's side tracks beyond s = %.0f, %d lie within %d m of the line (%d points)" % (S0, len(runs), REACH, sum((s_ != NOSEC).sum() for _, _, s_ in runs)))
for d_ in dropped: print("  left out, in the line's own bed: point %d, %.0f m from (%.0f, %.0f) to (%.0f, %.0f)" % (d_[0], d_[2], *d_[3], *d_[4]))
cut_ = [(a, b) for a, b in zip(start[:-1], start[1:]) if b - a >= 2 and (msec[a:b] < KA).any() and (msec[a:b] >= KA).any() and any(a == d_[0] for d_ in dropped)]
assert not cut_, "tracks that run from before the junction into the line's own bed: %s" % cut_

# ---- tracks of the line's own list ----
new = []          # (points (n, 2), rail heights, kinds)
def resample(p, *v):
    d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))]); n = max(2, int(round(d[-1] / PITCH)) + 1); t = np.linspace(0, d[-1], n)
    return [np.stack([np.interp(t, d, p[:, 0]), np.interp(t, d, p[:, 1])], axis=1)] + [np.interp(t, d, v_) for v_ in v]
def add(p, y, kind): kind = np.broadcast_to(kind, len(p)).astype(int); new.append((p, y, kind | np.where(np.arange(len(p)) % 2 == 0, BENT, 0) | FULL))
for nm, c in C['main']:          # on the main line's own geometry
    q = ML[K0:] if c is None else ML[K0:] + mr[K0:] * MT[K0:, c][:, None]; y = MR[K0:]; n = int(2000 / STEP)          # (2 km: beyond that the city hides it)
    p, h = resample(q[:n], y[:n]); k, d = locate(p); near = (np.abs(((p - L[k]) * lr[k]).sum(1)) < 14) & (k > K0)      # (where it runs through the line's own bed: carried by that structure)
    if nm in ('track 3', 'track 1'):          # it is the line's own track for a way: only what lies beside it
        on = own_bed(p, h); i = int(np.nonzero(on)[0][-1]) if on.any() else -1
        if nm == 'track 3': j = int(np.nonzero(on)[0][0]); add(p[:j + 2], h[:j + 2], STEEL | SPAN | OWN_MAIN)      # up to where the line comes over to it
        p, h, near = p[max(i, 0):], h[max(i, 0):], near[max(i, 0):]
    add(p, h, STEEL | OWN_MAIN | np.where(near, SPAN, 0)); print('%s runs on as a side track: %.0f m' % (nm, np.hypot(*np.diff(p, axis=0).T).sum()))

ways = {}
for f in C['maps']:
    for e in json.load(open(os.path.join(ROOT, f)))['elements']:
        if e['type'] == 'way' and 'geometry' in e and 'railway' in e.get('tags', {}) and (e['id'] not in ways or len(e['geometry']) > len(ways[e['id']]['geometry'])): ways[e['id']] = e
def chains(sel):
    """ways joined end to end where exactly two meet"""
    P = {i: [tuple(np.round(proj(g['lat'], g['lon']), 2)) for g in ways[i]['geometry']] for i in sel}; at = {}
    for i, p in P.items():
        for q in (p[0], p[-1]): at.setdefault(q, []).append(i)
    inner = {q for p in P.values() for q in p[1:-1]}; left = set(P); out = []
    while left:
        i = min(left); left.discard(i); p = list(P[i])
        for end in (0, 1):
            while True:
                q = p[-1] if end else p[0]; o = [j for j in at[q] if j in left]
                if len(at[q]) != 2 or not o or q in inner: break
                left.discard(o[0]); r = P[o[0]]; r = r if (r[0] == q) == bool(end) else r[::-1]; p = p + r[1:] if end else r[:-1] + p
        out.append(np.array(p))
    return out

# ---- the railroad beside the line ----
sys.path.insert(0, os.path.join(ROOT, 'tools')); from PIL import Image
D = [(np.array(Image.open(os.path.join(ROOT, f)), float), b) for f, b in (('build/south2/dem_south2.tif', (-87.685, 41.928, -87.635, 41.957)), ('build/ravenswood/dem_west.tif', (-87.745, 41.926, -87.675, 41.986)))]
def ground(p):
    out = np.full(len(p), np.nan); la = meta['lat0'] + np.degrees(-p[:, 1] / meta['RM']); lo = meta['lon0'] + np.degrees(p[:, 0] / (meta['RN'] * coslat))
    for d, b in reversed(D):
        ok = (la > b[1]) & (la < b[3]) & (lo > b[0]) & (lo < b[2]); x = (lo - b[0]) / (b[2] - b[0]) * d.shape[1] - 0.5; z = (b[3] - la) / (b[3] - b[1]) * d.shape[0] - 0.5
        i, j = np.clip(x.astype(int), 0, d.shape[1] - 1), np.clip(z.astype(int), 0, d.shape[0] - 1); out = np.where(ok, d[j, i], out)
    return out
nm, z0, z1 = C['railroad']
for p in chains([i for i, e in ways.items() if e['tags'].get('name') == nm]):
    p = p if p[0, 1] > p[-1, 1] else p[::-1]          # from the south
    p = np.vstack([a + (b - a) * u for a, b in zip(p[:-1], p[1:]) for u in np.arange(0, 1, 2.0 / max(np.hypot(*(b - a)), 2.0))[:, None]] + [p[-1:]]); p = p[(p[:, 1] > z0) & (p[:, 1] < z1)]
    if len(p) < 20: continue
    # its bank's top as the data has it, bridged over the streets (the data shows them as gaps in the bank), an even grade
    n_ = np.gradient(p, axis=0); n_ /= np.hypot(*n_.T)[:, None]; n_ = np.stack([-n_[:, 1], n_[:, 0]], 1); g = np.nanmax([ground(p + n_ * o) for o in (-1.5, 0, 1.5)], axis=0); w = 40; top = np.array([np.nanpercentile(g[max(0, i - w):i + w + 1], 75) for i in range(len(g))])
    br = np.convolve(g < top - 1.8, np.ones(5), 'same') > 0; ker = np.exp(-0.5 * (np.arange(-60, 61) * 2.0 / 40.0) ** 2); ker /= ker.sum(); y = np.convolve(np.pad(np.where(br, top, np.maximum(g, top - 1.0)), 60, mode='edge'), ker, 'valid') + 0.55
    # its north end comes to the end of the world's own track there
    e_ = min(((i, float(np.hypot(*(W[i, :2] - p[-1])))) for i in np.nonzero((np.abs(W[:, 1] - p[-1, 1]) < 60) & (np.abs(W[:, 0] - p[-1, 0]) < 8))[0] if i in start[:-1] or nxt[i] < 0), key=lambda v: v[1], default=None)
    if e_ is not None:
        i = e_[0]; u = np.clip(1 - np.hypot(*(p - p[-1]).T) / 120.0, 0, 1); u = u * u * (3 - 2 * u); keep = p[:, 1] > W[i, 1] + 0.5; p = p + (W[i, :2] - p[keep][-1]) * u[:, None] * [1, 0]; y = y * (1 - u) + W[i, 2] * u; p, y, br = p[keep], y[keep], br[keep]
        p = np.vstack([p, W[i:i + 1, :2]]); y = np.append(y, W[i, 2]); br = np.append(br, False)
    q, h, b_ = resample(p, y, br.astype(float)); add(q, h, np.where(b_ > 0.4, STEEL, 0)); new[-1] = (q, h, (new[-1][2] & ~BENT))
    print('%s: %.0f m from (%.0f, %.0f) to (%.0f, %.0f), rails %.1f to %.1f m, %d bridges%s' % (nm, np.hypot(*np.diff(q, axis=0).T).sum(), *q[0], *q[-1], h.min(), h.max(), (np.diff((b_ > 0.4).astype(int)) == 1).sum(), '' if e_ is None else ', on to the track of the world\'s list'))

# ---- the line's own switches of 1950 (data/ravenswood_1950.json) ----
R50 = json.load(open(os.path.join(ROOT, 'data/ravenswood_1950.json')))
def at_lat(k, lat): return L[k] + lr[k] * np.asarray(lat, float)[..., None]
def s_near(p): k, _ = locate(p); return int(k[0])
def ease(u): return u * u * (3 - 2 * u)
def crossover(k0, k1, lat0, lat1, kind):          # between two tracks beside the line, from station k0 to k1: lat0, lat1 their distances from ours, at each station
    k = np.arange(k0, k1 + 1); u = ease((k - k0) / max(k1 - k0, 1)); q, y = resample(at_lat(k, lat0(k) * (1 - u) + lat1(k) * u), R[k]); add(q, y, kind); new[-1] = (q, y, new[-1][2] & ~BENT)
ours, inb, mid = (lambda k: np.zeros(len(k))), (lambda k: T[k, 3]), (lambda k: T[k, 3] / 2)
n0 = len(new); w = R50['tracks']['middle_track']; a, b = s_near(proj(*w['from'])), s_near(proj(*w['to'])); k = np.arange(a, b + 1); q, y = resample(at_lat(k, mid(k)), R[k])      # the storage track between the two at Western
add(q, y, STEEL | SPAN); new[-1][2][[0, -1]] |= ALONE | POST; new[-1] = (q, y, new[-1][2] & ~BENT)
for x_ in R50['tracks']['crossovers']:
    k = s_near(proj(*x_['at']))
    if 'middle one' in x_['near']: crossover(k - 4, k + 3, ours, mid, STEEL | SPAN); crossover(k - 4, k + 3, inb, mid, STEEL | SPAN)
    else: crossover(k - 4, k + 4, inb, ours, STEEL | SPAN)          # (a trailing one, as such crossovers were: its hand is ASSUMED)
E_ = len(L) - 1; zk = lambda z: int(np.argmin(np.abs(L[-90:, 1] - z))) + len(L) - 90          # the terminal: a station by its z
FLAT = YARD | GRADED | LEVELLED; xl, off = C['lead']; third = lambda k: np.full(len(k), off)
crossover(zk(5903), zk(5853), ours, inb, 0); crossover(zk(5903), zk(5853), inb, ours, 0); crossover(zk(5848), zk(5815), ours, third, 0)
kl = int(np.argmin(np.abs(L[:, 0] - xl) + 1e3 * (L[:, 1] > 6000))); k = np.arange(kl, E_ - 1); u = ease(np.clip((k - kl) * STEP / 40.0, 0, 1)); lead, y = resample(at_lat(k, off * u), R[k]); add(lead, y, FLAT); new[-1][2][-1] |= ALONE | POST; new[-1] = (lead, y, new[-1][2] & ~BENT)
print("the line's own switches: the middle track at Western, %.0f m; %d crossovers; the terminal's lead and third track, %.0f m" % ((b - a) * STEP, len(new) - n0 - 2, np.hypot(*np.diff(lead, axis=0).T).sum()))

# ---- the terminal's yard ----
def cubic(p0, t0, p1, t1, u): m = np.linalg.norm(p1 - p0); u = np.asarray(u)[:, None]; return p0 * (2 * u**3 - 3 * u**2 + 1) + t0 * m * (u**3 - 2 * u**2 + u) + p1 * (-2 * u**3 + 3 * u**2) + t1 * m * (u**3 - u**2)
def dense(p, st=1.0): return np.vstack([a + (b - a) * u for a, b in zip(p[:-1], p[1:]) for u in np.arange(0, 1, st / max(np.hypot(*(b - a)), st))[:, None]] + [p[-1:]])
YD = chains(C['yard']); G_, x0_, by_, n_, tilt, z1_ = C['by_shop']; up_ = np.array([tilt, -1.0]) / math.hypot(tilt, 1)
for i, p in enumerate(list(YD)):
    p = p if p[0, 1] > p[-1, 1] else p[::-1]          # (northward)
    if 5830 < p[-1, 1] < 5860 and p[-1, 0] < -3258: d_ = p[-1] - p[-2]; p = np.vstack([p, p[-1] + d_ * (C['shop'] - p[-1, 1]) / d_[1]])          # into the shop
    if np.hypot(*(p[-1] - G_)) < 1.0:
        d_ = (p[-1] - p[-2]) / np.hypot(*(p[-1] - p[-2])); g_ = p[-1]; by = []
        for j in range(n_):          # from the ladder, carried straight on, each round to its own line and up to Lawrence Avenue
            a_ = g_ + d_ * 13.5 * j; at_ = lambda z: np.array([x0_ + by_ * j + tilt * (5824 - z), z]); q_ = at_(a_[1] - 22.0)
            by.append(np.vstack([cubic(a_, d_, q_, up_, np.linspace(0, 1, 9)), at_(z1_)]))
        p = np.vstack([p, by[-1]]); YD += by[:-1]          # (the last of them is the ladder's own end)
    YD[i] = p
YD = [dense(p) for p in YD]; host_ = [dense(lead)] + YD
for i, p in enumerate(YD):          # each end that lies on another track, the lead or one of the yard's, leaves along it
    for end in (0, -1):
        best = None
        for j, q in enumerate(host_):
            if j == i + 1: continue
            dd = np.hypot(*(q - p[end]).T); m = int(dd.argmin())
            if dd[m] < (2.5 if j == 0 else 0.7) and 0 < m < len(q) - 1 and (best is None or dd[m] < best[0]): t = q[m + 1] - q[m - 1]; best = (dd[m], q[m], t / np.hypot(*t))
        if best is None: continue
        q = p if end == 0 else p[::-1]; n = max(4, min(len(q) - 3, int(min(24.0, len(q) * 0.45)))); t = q[min(n + 2, len(q) - 1)] - q[n - 2]; t /= np.hypot(*t); h = best[2] if best[2] @ t > 0 else -best[2]
        q = np.vstack([cubic(best[1], h, q[n], t, np.linspace(0, 1, n + 1)), q[n + 1:]]); YD[i] = p = q if end == 0 else q[::-1]; host_[i + 1] = p
for p in YD:
    q, = resample(p); k, _ = locate(q); fl = np.full(len(q), FLAT)
    for e in (0, -1):
        if min(np.hypot(*(o - q[e]).T).min() for o in host_ if o is not p) > 2.0: fl[e] |= ALONE | POST
    add(q, R[k], fl); new[-1] = (q, R[k], new[-1][2] & ~BENT)
print("the terminal's yard: %d tracks, %.0f m" % (len(YD), sum(np.hypot(*np.diff(p, axis=0).T).sum() for p in YD)))

# ---- write ----
rows, n0 = [], 0
for p, y, kind in new:
    sec = section(p); ok = sec != NOSEC; i = 0
    while i < len(p):
        j = i
        while j < len(p) and ok[j]: j += 1
        if j - i >= 2: rows += [(p[k][0], p[k][1], y[k], len(rows) + (k - i) + 1 if k + 1 < j else -1, sec[k], kind[k]) for k in range(i, j)]
        i = max(j, i + 1)
secs, table = [], []
for a, b, sec in runs: table.append((a, b - a, len(secs))); secs += [int(v) for v in sec]
with open(os.path.join(ROOT, 'src/gen/rails_%s.cpp' % LINE), 'w') as f:
    f.write("// GENERATED by tools/line_rails.py %s - do not edit. The side tracks as this line has them (src/line.h).\n// Tracks: (c) OpenStreetMap contributors, ODbL 1.0. Heights: USGS 3D Elevation Program, public domain.\n#include \"../scene.h\"\n" % LINE)
    f.write("// the lengths of the world's list (src/gen/branches.cpp, %d points) that this line has beyond the junction's section: first point, how many, where their sections begin in the next list\n" % len(W))
    f.write('extern const int LINE_RAILS_OF_%s = %d;\nextern const int LINE_RAIL_RUNS_%s[][3] = {%s {0, 0, 0}};\nextern const int NLINE_RAIL_RUNS_%s = %d;\n' % (U, len(W), U, ' '.join('{%d, %d, %d},' % r for r in table), U, len(table)))
    f.write('extern const short LINE_RAIL_SECS_%s[] = {\n%s 0};\n' % (U, ''.join('  ' + ', '.join('%d' % v for v in secs[i:i + 30]) + ',\n' for i in range(0, len(secs), 30))))
    f.write("// and the line's own: x, z, top of rail, the next point of its track, the section that draws it, its kind\nextern const SceneRail LINE_RAILS_%s[] = {\n%s  {0, 0, 0, -1, -1, 0}\n};\nextern const int NLINE_RAILS_%s = %d;\n" % (U, ''.join('  {%.2ff, %.2ff, %.2ff, %d, %d, %d},\n' % r for r in rows), U, len(rows)))
print('wrote src/gen/rails_%s.cpp: %d points of the world\'s list in %d lengths, %d points of the line\'s own' % (LINE, len(secs), len(table), len(rows)))
