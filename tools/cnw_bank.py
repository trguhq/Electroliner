#!/usr/bin/env python3
"""The Chicago & North Western's old main line through the city, from Howard Street to Clybourn, and its line to the north-west there, each as one railroad on its bank.

    python3 tools/cnw_bank.py          -> src/gen/cnw_bank.cpp, and those railroads' tracks in src/gen/branches.cpp

The line by Ravenswood Avenue was raised on a bank under the City's ordinances of 30 March 1896 (Diversey to Balmoral Avenue), 29 December 1897 (south of Diversey, and the lines by Clybourn)
and 23 March 1903 (Balmoral on), and every street that passes under it was dug down for headroom. Bank and streets still are as they were made, so both are measured:

  - the bank's top, the land at its foot and the level of each street under it and out from it are read off the county's lidar surface of 2022 (build/south*,
    build/ravenswood: metres), the bridges' ends and the headroom posted at them off OpenStreetMap. Where none is posted the floor is FLOOR deep;
  - the main line has three tracks, 4.1 m apart, as the photograph of 1938-39 shows them. Two still lie; the third is on today's map as razed north of Grace Street (north of Balmoral
    Avenue it lay west of the two), and beside the two that are left south of it, where the bank has its room: west of them to Wrightwood Avenue, east of them from the river on.
    The line to the north-west has the three that lie there today.

What it writes. src/gen/cnw_bank.cpp (src/cnw_bank.h): the banks' middle lines with the land either side, the streets' dips, the bridges and their columns: what the world
is drawn by, the same for every line. In src/gen/branches.cpp, the world's one list of side tracks, the tracks that are there already keep their place in the list and the number of
their points; the points are only moved along the track, so that one stands at each abutment, and flagged where a bridge carries them. What the list, which ends 1,500 m from the
line driven, has not is added at its end: the three tracks on from Grace Street to the river, the third one on to Clybourn, and those of the line to the north-west as far as the ground
there is laid. What of them lies on no section of the main line or of the Evanston line (RAIL_NOSEC) is drawn there as another line's railway is (src/line.cpp); tools/line_rails.py
gives them the Ravenswood's sections as far as it reaches.

It may be run over a list it has been at before. tools/build_branches.py calls it at its end; after it run tools/line_rails.py ravenswood and tools/build_cnw_paths.py.
"""
import glob, json, math, os, re, warnings
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial import cKDTree
warnings.filterwarnings('ignore', category=RuntimeWarning)          # (medians of places with no data: nan, as wanted)
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAP, PITCH, NOSEC, REACH = 4.1, 7.62, -1000, 1500.0
STEEL, BENT, YARD, FULL, SPAN, ALONE, POST, GONE, BRIDGED, BANKED = 1, 2, 4, 15 << 3, 512, 256, 128, 8192, 33554432, 67108864      # a point's kind (src/world.cpp); FULL: its height as given; GONE: not drawn; BRIDGED: over a street on one of these bridges; BANKED: on one of these banks
BED = 0.47                                         # the rails over the bed as the lidar has it (the ties' tops), as tools/build_branches.py lays every track
FLOOR, FLOOR_LONG = 0.90, 1.50                     # from the rail to the underside of a floor where no headroom is posted; of a bridge over two streets at once
DEMS = [('build/south/dem_south.tif', (-87.690, 41.955, -87.640, 42.027)), ('build/south2/dem_south2.tif', (-87.685, 41.928, -87.635, 41.957)),
        ('build/south3/dem_south3.tif', (-87.672, 41.8885, -87.622, 41.934)), ('build/ravenswood/dem_west.tif', (-87.745, 41.926, -87.675, 41.986))]
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); COS = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * COS, -math.radians(lat - meta['lat0']) * meta['RM'])
def line_of(e): return np.array([proj(g['lat'], g['lon']) for g in e['geometry']])
def dense(p, st=1.0): return np.vstack([a + (b - a) * u for a, b in zip(p[:-1], p[1:]) for u in np.arange(0, 1, st / max(np.hypot(*(b - a)), st))[:, None]] + [p[-1:]])
def arcs(p): return np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
def smooth(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)

NORTH_DEMS = [('build/dem2_0.tif', (-87.780, 42.004, -87.715, 42.076)), ('build/dem2_1.tif', (-87.715, 42.004, -87.650, 42.076))]          # (the same north of Howard Street, as tools/build_branches.py reads it)
_dem = {}
def ground(p, dems=DEMS):
    """the lidar surface at places (n, 2), metres above the sea; nan where none is on disk"""
    p = np.asarray(p, float).reshape(-1, 2); out = np.full(len(p), np.nan); la = meta['lat0'] + np.degrees(-p[:, 1] / meta['RM']); lo = meta['lon0'] + np.degrees(p[:, 0] / (meta['RN'] * COS))
    for f, b in dems:
        if f not in _dem:
            from PIL import Image
            _dem[f] = np.array(Image.open(os.path.join(ROOT, f)), float)
        d = _dem[f]
        x = (lo - b[0]) / (b[2] - b[0]) * d.shape[1] - 0.5; z = (b[3] - la) / (b[3] - b[1]) * d.shape[0] - 0.5; ok = (la > b[1]) & (la < b[3]) & (lo > b[0]) & (lo < b[2]) & np.isnan(out)
        i, j = np.clip(x.astype(int), 0, d.shape[1] - 2), np.clip(z.astype(int), 0, d.shape[0] - 2); u, v = np.clip(x - i, 0, 1), np.clip(z - j, 0, 1)
        out = np.where(ok, d[j, i] * (1 - u) * (1 - v) + d[j, i + 1] * u * (1 - v) + d[j + 1, i] * (1 - u) * v + d[j + 1, i + 1] * u * v, out)
    return out

def osm(files, key):
    out = {}
    for f in files:
        f = os.path.join(ROOT, f)
        if not os.path.exists(f): continue
        for e in json.load(open(f))['elements']:
            if e['type'] == 'way' and 'geometry' in e and len(e['geometry']) > 1 and key in e.get('tags', {}) and (e['id'] not in out or len(e['geometry']) > len(out[e['id']]['geometry'])): out[e['id']] = e
    return out
RAILS = ['build/south/osm_rail.json', 'build/south2/osm_rail.json', 'build/south3/osm_rail.json']

# ---- the lines ----
def right(p): t = np.gradient(p, axis=0); t /= np.hypot(*t.T)[:, None]; return np.stack([t[:, 1], -t[:, 0]], 1)      # (the lines run southward: to the east)
class Line:
    """a line in plan with what is asked of it: a place's distance along it and to its right as one looks along the page, eastward"""
    def __init__(s, p): s.p = dense(p, 1.0); s.a = arcs(s.p); s.t = np.gradient(s.p, axis=0); s.t /= np.hypot(*s.t.T)[:, None]; s.r = right(s.p); s.tree = cKDTree(s.p)
    def at(s, q): q = np.asarray(q, float).reshape(-1, 2); d, k = s.tree.query(q); v = q - s.p[k]; return s.a[k] + (v * s.t[k]).sum(1), (v * s.r[k]).sum(1)
    def point(s, a, lat=0.0): a = np.asarray(a, float); f = lambda c: np.interp(a, s.a, c); return np.stack([f(s.p[:, 0]) + f(s.r[:, 0]) * lat, f(s.p[:, 1]) + f(s.r[:, 1]) * lat], -1)
def today(name, z0, z1, n):
    """the tracks of a line that lie today, their x at every 10 m of z: (z, x of each of the n, west to east)"""
    p = np.vstack([dense(line_of(e)) for e in osm(RAILS, 'railway').values() if e['tags'].get('name') == name and e['tags']['railway'] == 'rail']); out = []
    for z in np.arange(z0, z1, 10.0):
        x = np.sort(p[np.abs(p[:, 1] - z) < 1.6, 0]); g = np.split(x, np.nonzero(np.diff(x) > 2.0)[0] + 1) if len(x) else []
        if len(g) == n: out.append([z] + [float(v.mean()) for v in g])
    return np.array(out)
def middle():
    """the middle of the main line's three tracks every 5 m: half way between today's two, and from there to where the third lay"""
    m = today(MAIN['name'], MAIN['z'][0] - 60, MAIN['z'][1] + 45, 2); z = np.arange(m[0, 0], m[-1, 0], 5.0); x = gaussian_filter1d(np.interp(z, m[:, 0], (m[:, 1] + m[:, 2]) / 2), 5.0)
    off = np.interp(z, [7683, 8039, 10250, 10650], [GAP / 2, -GAP / 2, -GAP / 2, GAP / 2])           # (east of the two as far as Grace Street, west of them to the river's approach, east again)
    q = np.stack([x, z], 1); return q + right(q) * off[:, None]
def middle_nw():
    """the middle one of the three tracks to the north-west"""
    m = today(NORTHWEST['name'], NORTHWEST['z'][0] - 4, NORTHWEST['z'][1] + 20, 3); z = np.arange(m[0, 0], m[-1, 0], 5.0); return np.stack([gaussian_filter1d(np.interp(z, m[:, 0], m[:, 2]), 2.0), z], 1)
# name: on today's map; z: from, to, from just south of Howard Street, or from where the ground laid ends, to Clybourn's throat; tracks: how far each lies from the middle one; lat: between what they lie; bed: where today's oldest bed is, for the rails' height
MAIN = dict(what='the main line', name='UP Kenosha Subdivision', z=(150.0, 11640.0), middle=middle, tracks=(-GAP, 0.0, GAP, -8.1), lat=(-9.8, 7.0), bed=((7860, -GAP / 2), (10450, GAP / 2), (1e9, -GAP / 2)))
NORTHWEST = dict(what='the line to the north-west', name='UP Harvard Subdivision', z=(10924.0, 11540.0), middle=middle_nw, tracks=(-5.4, 0.0, 4.2), lat=(-8.6, 5.4), bed=((1e9, 0.0),))
BANKS = (MAIN, NORTHWEST)

# ---- the streets under it ----
class Street: pass
_drawn = None
def drawn_streets():
    """the streets as the game draws them near the railroad: (points, width, kind) out of the scenes' tables"""
    out = []
    for f in ('scene_ravenswood', 'far_ravenswood', 'far_city', 'scene_howard_dempster'):
        t = open(os.path.join(ROOT, 'src/gen/%s.cpp' % f)).read(); i = t.index('rpts[] = {'); v = [float(v) for v in re.findall(r'-?\d+\.?\d*', t[i + 10:t.index('};', i)])]; p = np.array(v[:len(v) // 2 * 2]).reshape(-1, 2)
        i = t.index('SceneRoad roads[] = {')
        for a, n, w, k, fl in re.findall(r'\{(\d+), ?(\d+), ?([\d.]+)f?, ?(\d+), ?(\d+)\}', t[i:t.index('};', i)]):
            a, n = int(a), int(n)
            if n < 2 or int(k) > 3: continue
            q = p[a:a + n]
            if q[:, 0].max() < -700 or q[:, 0].min() > 800 or q[:, 1].max() < MAIN['z'][0] - 200 or q[:, 1].min() > MAIN['z'][1] + 200: continue
            out.append((q, float(w), int(k)))
    return out
def cross(p, q):
    """where the line p crosses the line q: (place, the way q runs there, eastward) or None"""
    for a, b in zip(q[:-1], q[1:]):
        r = p[1:] - p[:-1]; s = b - a; den = r[:, 0] * s[1] - r[:, 1] * s[0]; v = a - p[:-1]
        with np.errstate(all='ignore'): t = (v[:, 0] * s[1] - v[:, 1] * s[0]) / den; u = (v[:, 0] * r[:, 1] - v[:, 1] * r[:, 0]) / den
        k = np.nonzero((np.abs(den) > 1e-9) & (t >= 0) & (t < 1) & (u >= 0) & (u <= 1))[0]
        if len(k): d = s / np.hypot(*s); return p[k[0]] + r[k[0]] * t[k[0]], d if d[0] > 0 else -d
    return None

RANK = ('primary', 'secondary', 'tertiary', 'unclassified', 'residential')
def bridges(K, mid):
    """the bridges, each with its streets: from the map's bridges on this line"""
    H = osm(['build/south/osm_roads.json', 'build/south2/osm_roads.json', 'build/south3/osm_roads.json', 'build/ravenswood/osm_api.json'], 'highway')
    H = [(line_of(e), e['tags']) for e in H.values() if e['tags']['highway'] not in ('footway', 'path', 'steps', 'cycleway', 'platform', 'corridor', 'elevator', 'pedestrian')]; E = []
    for e in osm(RAILS, 'railway').values():
        if e['tags'].get('name') == K['name'] and e['tags'].get('bridge') == 'yes':
            p = line_of(e)[[0, -1]]
            if p[:, 1].min() > K['z'][0] and p[:, 1].max() < K['z'][1]: a, _ = mid.at(p); E.append((min(a), max(a)))
    out = []
    for a, b in sorted(E):          # (the map has a bridge to each track: one of them all, where they lie abreast)
        if out and a < out[-1][1] - 2: out[-1][1] = max(out[-1][1], b); out[-1][2].append((a, b))
        else: out.append([a, b, [(a, b)]])
    global _drawn
    if _drawn is None: _drawn = drawn_streets()
    drawn = _drawn; B = []
    for _, _, ab in out:
        b = Street(); b.a0, b.a1 = float(np.median([v[0] for v in ab])), float(np.median([v[1] for v in ab])); c = mid.point((b.a0 + b.a1) / 2); b.streets = []
        seg = mid.point(np.arange(b.a0 - 3, b.a1 + 3, 1.0))
        near = lambda q, d: not (q[:, 0].max() < c[0] - d or q[:, 0].min() > c[0] + d or q[:, 1].max() < c[1] - d or q[:, 1].min() > c[1] + d)
        for q, tags in H:
            x = cross(seg, q) if near(q, 60) else None
            if x is None: continue
            s = Street(); s.at, s.u = x; s.name = tags.get('name', '?'); s.rank = RANK.index(tags['highway']) if tags['highway'] in RANK else 9
            h = re.match(r"(\d+)'(?:(\d+)\")?", tags.get('maxheight', '') or ''); s.clear = (int(h.group(1)) + int(h.group(2) or 0) / 12) * 0.3048 if h else None
            old = [o for o in b.streets if o.name == s.name]
            if old: old[0].parts.append(s.at); old[0].at = np.mean(old[0].parts, axis=0); continue          # (two roadways of one street: its middle between them)
            s.parts = [s.at]; s.way = tags['highway']; b.streets.append(s)
        if any(s.way != 'service' for s in b.streets): b.streets = [s for s in b.streets if s.way != 'service']          # (a drive only where nothing else passes: the gate of Rosehill Cemetery)
        for s in b.streets:          # as wide as the game draws it, and where
            best = None
            for q, w, k in drawn:
                x = cross(seg, q) if near(q, 40) else None
                if x is None or abs(x[1] @ s.u) < 0.94 or np.hypot(*(x[0] - s.at)) > 8: continue
                if best is None or w > best[0]: best = (w, x)
            s.width = best[0] if best else 11.0 if s.rank < 3 else 9.0; s.drawn = best is not None
            if best and len(s.parts) == 1: s.at, s.u = best[1]
        b.streets.sort(key=lambda s: s.rank); B.append(b)
    return B

def measure(s):
    """a street's level under the bridge and where it comes up to the land either side"""
    n = np.array([-s.u[1], s.u[0]]); a = np.arange(-130, 131, 2.5); g = np.nanmedian([ground(s.at + s.u * a[:, None] + n * o) for o in (-2, 0, 2)], axis=0)
    s.floor = float(np.nanpercentile(g[np.abs(a) <= 9], 30)); s.ramp = []
    for sd in (-1, 1):
        m = (a * sd >= 0) & np.isfinite(g); x, y = a[m] * sd, g[m]; far = y[(x > 75) & (x < 125)]; land = float(np.median(far)) if len(far) > 5 else s.floor + 1.2; best = None
        for A in np.arange(6, 34, 2.0):
            for b in np.arange(A + 14, 92, 4.0):
                k = 1 - smooth((x - A) / (b - A)); e = float(np.abs(land - (land - s.floor) * k - y)[x < 95].mean())
                if best is None or e < best[0]: best = (e, A, b)
        s.ramp.append((best[1], best[2], land - s.floor, best[0]))


# ---- the rails' height and the land at the bank's foot ----
STEP = 25.0; BASE = 170.0; WET = -32768
def heights(K, mid, B, others):
    """along the middle line, metre by metre: the rails, an even grade over the bed (carried across the bridges, where the lidar shows the street); every STEP metres the land either side (nan: a river)"""
    a = mid.a; z = mid.p[:, 1]; bed = np.select([z < v[0] for v in K['bed']], [v[1] for v in K['bed']])          # (the oldest bed, not laid anew: the western of the two tracks has been raised north of Grace Street)
    g = np.nanmin([np.nanmedian([ground(mid.p + mid.r * (bed + o + d)[:, None]) for d in (-0.6, 0.6)], axis=0) for o in ((-GAP / 2, GAP / 2) if K is MAIN else (0.0,))], axis=0); keep = np.isfinite(g)
    for b in B: keep &= (a < b.a0 - 4) | (a > b.a1 + 4)
    top = np.interp(a, a[::20], [np.nanpercentile(g[max(0, i - 150):i + 151], 75) for i in range(0, len(a), 20)]); keep &= np.nan_to_num(g, nan=0.0) > top - 1.0          # (where the lidar has a bridge taken off for longer than the map's, as at the river)
    y = np.interp(a, a[keep], g[keep]); y = np.array([np.median(y[max(0, i - 12):i + 13]) for i in range(len(y))]); rail = gaussian_filter1d(y, 40.0) + BED
    s = np.arange(0, a[-1], STEP); land = []; w_, e_ = min(K['tracks'][:3]), max(K['tracks'][:3])
    for side, o0 in ((-1, w_), (1, e_)):
        v = []
        for o in np.arange(15, 34, 3.0):
            q = mid.point(s, o0 + side * o); u = ground(q)
            for m in others: _, la = m.at(q); d, _ = m.tree.query(q); u[d < 14.0] = np.nan          # (not the other line's bank)
            v.append(u)
        v = np.array(v); w = np.nanmin(v, axis=0); v = np.nanmedian(v, axis=0); wet = w < 177.0; v[wet] = np.nan
        up = np.array([np.nanpercentile(v[max(0, i - 3):i + 4], 70) if np.isfinite(v[max(0, i - 3):i + 4]).any() else np.nan for i in range(len(v))])          # (the land as it lies between the streets, whose dips are taken out of it below)
        ok = np.isfinite(up); up = gaussian_filter1d(np.interp(s, s[ok], up[ok]), 1.5); land.append(np.where(wet, np.nan, up))
    return rail, s, np.array(land)

# ---- the list of side tracks ----
ROW = re.compile(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\}')
def read_list():
    t = open(os.path.join(ROOT, 'src/gen/branches.cpp')).read(); i = t.index('BRANCH_RAILS_MAIN[] = {'); j = t.index('{0, 0, 0, -1, -1, 0}', i); k = t.index('BRANCH_SEC_EVANSTON[] = {')
    rows = [[float(m[0]), float(m[1]), float(m[2]), int(m[3]), int(m[4]), int(m[5])] for m in ROW.findall(t[i:j])]; ev = [int(v) for v in re.findall(r'-?\d+', t[k + 25:t.index('};', k)])][:-1]
    assert len(ev) == len(rows); return t, rows, ev
def write_list(t, rows, ev):
    i = t.index('BRANCH_RAILS_MAIN[] = {'); k = t.index('};', t.index('BRANCH_SEC_EVANSTON[] = {'))
    t = t[:i] + 'BRANCH_RAILS_MAIN[] = {\n' + ''.join('  {%.2ff, %.2ff, %.2ff, %d, %d, %d},\n' % tuple(r) for r in rows) + '  {0, 0, 0, -1, -1, 0}\n};\nextern const int NBRANCH_RAILS_MAIN = %d;\n' % len(rows) \
        + 'extern const short BRANCH_SEC_EVANSTON[] = {\n' + ''.join('  ' + ', '.join('%d' % v for v in ev[a:a + 24]) + ',\n' for a in range(0, len(ev), 24)) + '  %d\n' % NOSEC + t[k:]
    open(os.path.join(ROOT, 'src/gen/branches.cpp'), 'w').write(t)
def chains(rows):
    out, a = [], 0
    while a < len(rows):
        b = a
        while rows[b][3] == b + 1 and b + 1 < len(rows): b += 1
        out.append((a, b + 1)); a = b + 1
    return out
def spaced(n, length, stops):
    """n points along a length, one at each of the stops, else as evenly as may be: how far along each lies"""
    k = [0.0] + sorted(s for s in stops if 1.0 < s < length - 1.0) + [length]; L = np.diff(k); c = np.maximum(1, np.floor(L / L.sum() * (n - 1))).astype(int)
    while c.sum() < n - 1: c[int(np.argmax(L / c))] += 1
    while c.sum() > n - 1: c[int(np.argmin(np.where(c > 1, L / np.maximum(c - 1, 1), 1e9)))] -= 1
    return np.concatenate([np.linspace(a, b, m + 1)[:-1] for a, b, m in zip(k[:-1], k[1:], c)] + [[length]])

def lay(say=print):
    """the whole of it: measured, the tracks laid in the list, the table written"""
    text, rows, ev = read_list(); m_ = re.search(r'CNW_BANK_FROM (\d+)', text)
    if m_:          # (a list this has been at: what it added is taken off, and the ends that it had joined lie in the open again)
        n = int(m_.group(1)); added = {(r[0], r[1]) for r in rows[n:]}; rows, ev = rows[:n], ev[:n]
        for a, b in chains(rows):
            for e in (a, b - 1):
                if b - a > 1 and (rows[e][0], rows[e][1]) in added: rows[e][5] |= ALONE
    n0 = len(rows); mids = [Line(K['middle']()) for K in BANKS]; out = [bank(K, mid, [m for m in mids if m is not mid], rows, ev, say) for K, mid in zip(BANKS, mids)]
    carried_on(rows, ev, n0, say); crossovers(rows, say)
    text = re.sub(r'// CNW_BANK_FROM \d+[^\n]*\n', '', text); i = text.index('extern const SceneRail BRANCH_RAILS_MAIN'); text = text[:i] + '// CNW_BANK_FROM %d: from this point on the tracks that tools/cnw_bank.py adds\n' % n0 + text[i:]
    write_list(text, rows, ev); say('the list: %d points, %d of them new' % (len(rows), len(rows) - n0)); table(out, say); return out

def carried_on(rows, ev, n0, say):
    """Where one length of a track of the old main line stops in the open and another begins farther on in line with it, no more than 200 m off, the track ran through: the map, or the extracts of it that are read, have lost what lay between.
    So the western track between Davis and Church Streets, Evanston, and since 2 January 2027 all three tracks over Main Street there (the bridge's two lie just between two extracts; the western one's from Washington Street on): the photograph of
    1938-39 has each of them going on. It is carried on from the one to the other. (The map's ways of that name are looked for in every extract that tools/build_branches.py lays tracks from.)
    Where the land lies OPEN and more under the rails on the way, a street passes beneath: there it is on a span, and the bank comes to it between walls. Those walls and the abutments are this piece's own: where a street comes too near an end for
    that, the track there is taken back from it (its last points are moved along it), and this begins so much sooner."""
    F = ['build/south/osm_rail.json', 'build/north2/osm_rail.json'] + ['build/scene/osm_%s.json' % k for k in 'ACN'] + [os.path.relpath(f, ROOT) for f in sorted(glob.glob(os.path.join(ROOT, 'build/evanston/api/*.json')))]
    OPEN, WALLS, WALLED = 2.5, 15.0, 1024; C = chains(rows); P = np.array([r[:2] for r in rows]); K = cKDTree(np.vstack([dense(line_of(e), 4.0) for e in osm(F, 'railway').values() if e['tags'].get('name') == MAIN['name']])); E = []; pairs = []; done = set()
    for a, b in C:
        if b - a < 20: continue
        for e, i in ((a, a + 3), (b - 1, b - 4)):
            if rows[e][5] & ALONE and not rows[e][5] & (POST | YARD) and K.query(P[e])[0] < 15.0: d = P[e] - P[i]; E.append((e, d / np.hypot(*d)))
    for n, (e, d) in enumerate(E):
        for f, g in E[n + 1:]:
            v = P[f] - P[e]; l = float(np.hypot(*v)); aside = max(abs(float(v[0] * q[1] - v[1] * q[0])) for q in (d, g))
            if 10 < l < 200 and min(float(v @ d), -float(v @ g)) >= 0.985 * l: pairs.append((aside + 0.01 * l, l, e, d, f, g))
    def way(e, d, f, g):          # from the end e to the end f, every half metre: the places, the rails, how far along
        p, q = (np.array(rows[k][:2]) for k in (e, f)); l = float(np.hypot(*(q - p))); u = np.linspace(0, 1, int(l * 2) + 1)[:, None]; w = p * (2 * u**3 - 3 * u**2 + 1) + d * l * (u**3 - 2 * u**2 + u) + q * (-2 * u**3 + 3 * u**2) - g * l * (u**3 - u**2)
        return w, rows[e][2] + (rows[f][2] - rows[e][2]) * u[:, 0], arcs(w)
    def taken_back(e, by):          # the track that ends at e ends so much sooner: its points within 60 m of the end moved along it
        a, b = next(c for c in C if c[0] <= e < c[1]); k = np.arange(a, b) if e == a else np.arange(b - 1, a - 1, -1); q = np.array([rows[i][:3] for i in k]); s = arcs(q[:, :2]); m = s < 60.0; t = by + s[m] * (1 - by / 60.0)
        for i, v in zip(k[m], np.stack([np.interp(t, s, q[:, c]) for c in range(3)], 1)): rows[i][:3] = [float(x) for x in v]
    for _, l, e, d, f, g in sorted(pairs, key=lambda q: q[0]):          # (each end once, to the one most nearly in line with it: two tracks side by side each go on in their own)
        if e in done or f in done: continue
        done |= {e, f}
        for again in range(6):
            w, y, s = way(e, d, f, g); low = y - ground(w, DEMS + NORTH_DEMS) > OPEN; i = np.flatnonzero(low); under = (float(s[i[0]]), float(s[i[-1]])) if len(i) and s[i[-1]] - s[i[0]] > 6.0 else None
            short = (WALLS - under[0], WALLS - (s[-1] - under[1])) if under else (0.0, 0.0)
            if max(short) < 0.5: break
            for k, by in ((e, short[0]), (f, short[1])):
                if by > 0.5: taken_back(k, by)
        m = max(2, int(round(l / PITCH))); t = spaced(int(round(s[-1] / PITCH)) + 3, float(s[-1]), list(under)) if under else np.interp(np.linspace(0, 1, m + 1), np.linspace(0, 1, len(s)), s); n = len(t); m0 = len(rows)
        sec = lambda x, y_: [NOSEC] * n if NOSEC in (x, y_) else [int(round(x + (y_ - x) * v / s[-1])) for v in t]; sm, se = sec(rows[e][4], rows[f][4]), sec(ev[e], ev[f])
        for i, v in enumerate(t):
            span = under and under[0] - 0.3 <= v < under[1] - 0.3; wall = under and not span and under[0] - WALLS - 0.5 < v < under[1] + WALLS
            rows.append([float(np.interp(v, s, w[:, 0])), float(np.interp(v, s, w[:, 1])), float(np.interp(v, s, y)), m0 + i + 1 if i < n - 1 else -1, sm[i], FULL | (BENT if i % 2 == 0 else 0) | (STEEL | SPAN if span else WALLED if wall else 0)]); ev.append(se[i])
        for x in (e, f): rows[x][5] &= ~(ALONE | POST)
        say('carried on: %.0f m from (%.0f, %.0f) to (%.0f, %.0f)%s' % (s[-1], *rows[e][:2], *rows[f][:2], ', on a span from %.0f to %.0f m' % under if under else ''))

def crossovers(rows, say):
    """The crossovers between the main tracks from Division Street to the terminal: each lies at the height of the two tracks it joins, evenly from the one to the other, and on steel where they are. (The list had an end of eight of them 2 to 4 m
    over or under the track it runs into: the surface has a street's bridge or the street beneath there.)"""
    P = np.array([r[:3] for r in rows]); n = len(rows); near = np.nonzero((P[:, 0] > 1800) & (P[:, 0] < 2850) & (P[:, 1] > 13600) & (P[:, 1] < 15000))[0]
    def under(e, a, b):          # the track that runs through an end: how high it lies there
        best = (1.0, None)
        for i in near:
            j = rows[i][3]
            if j != i + 1 or a <= i < b or abs(P[i, 0] - P[e, 0]) > 40 or abs(P[i, 1] - P[e, 1]) > 40: continue
            v = P[j, :2] - P[i, :2]; u = float(np.clip((P[e, :2] - P[i, :2]) @ v / max(v @ v, 1e-9), 0, 1)); d = float(np.hypot(*(P[i, :2] + v * u - P[e, :2])))
            if d < best[0]: best = (d, float(P[i, 2] + (P[j, 2] - P[i, 2]) * u))
        return best[1]
    for a, b in chains(rows):
        if a not in near or not 6 <= b - a <= 16 or not 40 < (s := arcs(P[a:b, :2]))[-1] < 100 or any(r[5] & ~(STEEL | BENT) for r in rows[a:b]): continue
        y0, y1 = under(a, a, b), under(b - 1, a, b)
        if y0 is None or y1 is None or max(abs(y0 - P[a, 2]), abs(y1 - P[b - 1, 2])) < 1.5: continue
        others = np.array([i for i in near if not a <= i < b]); k = cKDTree(P[others, :2]).query(P[a:b, :2])[1]
        for i in range(a, b): rows[i][2] = y0 + (y1 - y0) * float(s[i - a] / s[-1]); rows[i][5] = (rows[others[k[i - a]]][5] & STEEL) | (BENT if (i - a) % 2 == 0 else 0)
        say('a crossover from (%.0f, %.0f) to (%.0f, %.0f) brought to its tracks, %+.2f and %+.2f m' % (*P[a, :2], *P[b - 1, :2], y0 - P[a, 2], y1 - P[b - 1, 2]))

def bank(K, mid, others, rows, ev, say):
    B = bridges(K, mid); T = np.array(K['tracks']); NORTH, SOUTH = K['z']; say('%s: %.0f m, %d bridges' % (K['what'], mid.a[-1], len(B)))
    for b in B:
        b.at = mid.point((b.a0 + b.a1) / 2); b.ac = (b.a0 + b.a1) / 2; k = int(np.searchsorted(mid.a, b.ac)); b.t = mid.t[k]; b.r = mid.r[k]; b.slope = []
        for s in b.streets: measure(s)
        for e, a in enumerate((b.a0, b.a1)):          # each abutment lies along the street that is nearest to it
            if not b.streets: b.slope.append(0.0); continue
            s = min(b.streets, key=lambda s: abs(a - mid.at(s.at)[0][0])); c = float(s.u @ b.r); b.slope.append(float(s.u @ b.t) / c if abs(c) > 0.3 else 0.0)
    rail, sl, land = heights(K, mid, B, others); y_at = lambda a: np.interp(a, mid.a, rail); P = np.array([r[:3] for r in rows]); own = []; dead = 0
    def face(b, e, lat):          # where a track lat out from the middle one goes over onto the bridge: on the abutment's line; the outermost at the abutment's corner, where the wall that holds the bank's slope begins
        return (b.a1 if e else b.a0) + b.slope[e] * (lat - 2.35 if lat < b.west + 1.5 else lat + 2.35 if lat > b.east - 1.5 else lat)
    def spans_of(al, la, s):      # the bridges along a track: where it goes onto each and off it again, along itself (cut at the track's own ends), and which of those places a point must stand at
        out, stops = [], []
        for br in B:
            f = [face(br, e, float(np.interp(br.ac, al, la))) for e in (0, 1)]
            if max(f) < al[0] + 1 or min(f) > al[-1] - 1: continue
            v = sorted(float(np.interp(x, al, s)) for x in f); out.append(v); stops += [x for x in v if s[0] + 1 < x < s[-1] - 1]
        return out, stops
    # ---- the tracks that are in the list: their points moved along them ----
    for a, b in chains(rows):
        q = P[a:b, :2]; m = (q[:, 1] > NORTH) & (q[:, 1] < SOUTH) & (np.abs(q[:, 0]) < 700)
        if m.sum() < 5: continue
        al, la = mid.at(q[m]); far = np.hypot(*(q[m] - mid.point(np.clip(al, 0, mid.a[-1]), la)).T)
        if ((la > K['lat'][0]) & (la < K['lat'][1]) & (far < 2)).mean() < 0.9: continue
        if np.hypot(*(q[0] - q[-1])) < 1.0 or (P[a:b, 2][m] < y_at(al) - 3.0).mean() > 0.5:          # (what the map has as a way of its name and is no track: a platform's outline; a length of the third track on the river's bed, where its bridge was)
            for i in range(a, b): rows[i][3:] = [-1, NOSEC, GONE]; ev[i] = NOSEC
            dead += 1; continue
        own.append((a, b))
    if dead: say('  no tracks of its own, taken out: %d' % dead)
    for b in B:          # the outermost tracks at each bridge: of those in the list, and those that are laid below
        v = [0.0, 0.0] + ([T[0], T[2]] if K is not MAIN or b.at[1] > 7700 else [])
        for i, j in own:
            al, la = mid.at(P[i:j, :2])
            if al.min() < b.ac and al.max() > b.ac: v.append(float(la[np.argmin(np.abs(al - b.ac))]))
        b.west, b.east = min(v), max(v)
    ends = []; names = ('west', 'middle', 'east', 'third')
    for a, b in own:
        tr = int(np.argmin(np.abs(np.median(mid.at(P[a:b, :2])[1]) - T))); q = P[a:b].copy(); s = arcs(q[:, :2]); al, la = mid.at(q[:, :2]); inn = (q[:, 1] > NORTH) & (q[:, 1] < SOUTH) & (np.abs(la) < 12)
        i0, i1 = np.nonzero(inn)[0][[0, -1]]; o = np.arange(i0, i1 + 1); down = al[i1] > al[i0]; o = o if down else o[::-1]
        spans, stops = spans_of(al[o], la[o], s[o] if down else s[i1] - s[o] + s[i0]); n = i1 - i0 + 1
        if not down: spans, stops = [[s[i1] + s[i0] - v[1], s[i1] + s[i0] - v[0]] for v in spans], [s[i1] + s[i0] - v for v in stops]
        ns = s[i0] + spaced(n, s[i1] - s[i0], [v - s[i0] for v in stops]); x, z = np.interp(ns, s, q[:, 0]), np.interp(ns, s, q[:, 1]); na = np.interp(ns, s, al); old = np.interp(ns, s, q[:, 2])
        w = np.minimum(smooth((z - NORTH) / 150.0) if K is MAIN else 1.0, smooth((SOUTH - z) / 60.0)); w = np.where(np.array([r[5] & BANKED for r in rows[a + i0:a + i1 + 1]]) > 0, w >= 1, w); y = old * (1 - w) + y_at(na) * w          # (eased into the list's own height at either end; once)
        for i in range(n):
            r = rows[a + i0 + i]; on = any(f0 - 0.3 <= ns[i] < f1 - 0.3 for f0, f1 in spans)
            new = [x[i], z[i], y[i], r[3], r[4], r[5] & ~(STEEL | SPAN | YARD) | BANKED | (STEEL | SPAN | BRIDGED if on else 0)]          # (a yard track, which lies on the ground as it is, is here on the bank with the rest)
            if new[5] != r[5] or max(abs(new[k] - r[k]) for k in range(3)) > 0.03: rows[a + i0 + i] = new          # (a point that stands there already stays as it is written)
        say('  in the list: %s track, points %d to %d, from (%.0f, %.0f) to (%.0f, %.0f), %d bridges; moved by %.1f m at most, in height by %+.2f to %+.2f' % (names[tr], a + i0, a + i1, x[0], z[0], x[-1], z[-1], len(spans), np.abs(ns - s[i0:i1 + 1]).max(), (y - q[i0:i1 + 1, 2]).min(), (y - q[i0:i1 + 1, 2]).max()))
        v = sorted((float(mid.at(P[e:e + 1, :2])[0][0]), e) for e in (a, b - 1)); ends.append((tr, v[0], v[1], b - a))
    # ---- and the new ones ----
    load = lambda f: cKDTree(np.load(os.path.join(ROOT, f, 'route_line.npy'))[:, :2]); tm, te, tr_ = load('build'), load('build/line_evanston'), load('build/line_ravenswood')
    def track(tr, a0, a1, e0, e1):
        """the track tr from a0 to a1 along the middle line; e0, e1: the points of the list it begins and ends at (None: it ends there)"""
        a = np.append(np.arange(a0, a1, 1.0), a1); la = np.full(len(a), T[tr])
        for e, w in ((e0, smooth(1 - (a - a0) / 60.0)), (e1, smooth(1 - (a1 - a) / 60.0))):
            if e is not None: la = la + (float(mid.at(rows[e][:2])[1][0]) - T[tr]) * w
        p = np.stack([np.interp(a, mid.a, mid.p[:, c]) + np.interp(a, mid.a, mid.r[:, c]) * la for c in (0, 1)], 1)
        if e0 is not None: p[0] = rows[e0][:2]
        if e1 is not None: p[-1] = rows[e1][:2]
        s = arcs(p); spans, stops = spans_of(a, la, s)
        # cut where it leaves one line's reach or comes into another's
        d_ = np.stack([tm.query(p)[0] < REACH, te.query(p)[0] < REACH, tr_.query(p)[0] < REACH - 5]); cuts = [float(s[i]) for i in np.nonzero((np.diff(d_.astype(int), axis=1) != 0).any(0))[0] if 30 < s[i] < s[-1] - 30]
        cuts = [min((v for v in np.arange(c - 25, c + 25, 1.0) if not any(f0 - 1 < v < f1 + 1 for f0, f1 in spans)), key=lambda v: abs(v - c)) for c in cuts]; cuts = [c for i, c in enumerate(cuts) if not i or c > cuts[i - 1] + 30]; stops = stops + cuts
        n = max(2, int(round(s[-1] / PITCH)) + 1); ns = spaced(n, s[-1], stops); q = np.stack([np.interp(ns, s, p[:, 0]), np.interp(ns, s, p[:, 1]), y_at(np.interp(ns, s, a))], 1); at = [0] + [int(np.argmin(np.abs(ns - c))) for c in cuts] + [n - 1]
        if e0 is not None: q[0, 2] = rows[e0][2]
        if e1 is not None: q[-1, 2] = rows[e1][2]
        kd = [BANKED | FULL | (BENT if i % 2 == 0 else 0) | (STEEL | SPAN | BRIDGED if any(f0 - 0.3 <= v < f1 - 0.3 for f0, f1 in spans) else 0) for i, v in enumerate(ns)]
        if e0 is None: kd[0] |= ALONE
        if e1 is None: kd[-1] |= ALONE
        for i, j in zip(at[:-1], at[1:]):
            u = q[i:j + 1]; dm, km = tm.query(u[:, :2]); de, ke = te.query(u[:, :2]); in_m, in_e = (float((d < REACH).mean()) > 0.5 for d in (dm, de))
            for k in range(len(u)): rows.append([*u[k], len(rows) + 1 if k + 1 < len(u) else -1, int(km[k] * meta['step'] / 200.0) if in_m else NOSEC, kd[i + k]]); ev.append(int(ke[k] * meta['step'] / 200.0) if in_e else NOSEC)
        for e in (e0, e1):
            if e is not None: rows[e][5] &= ~(ALONE | POST)          # (no longer an end that meets nothing)
        say('  new: %s track, %.0f m from (%.0f, %.0f) to (%.0f, %.0f), %d bridges, in %d pieces' % (names[tr], s[-1], *q[0, :2], *q[-1, :2], len(spans), len(at) - 1))
    # (from the end of one length of a track of the list to the beginning of its next; and to the north-west as far as the ground goes)
    for tr in range(len(T)):
        v = sorted((x[1], x[2]) for x in ends if x[0] == tr and x[3] > 40)
        for (_, (a0, e0)), ((a1, e1), _) in zip(v[:-1], v[1:]):
            if a1 - a0 > 20 and (tr < 3 or a1 - a0 < 250): track(tr, a0, a1, e0, e1)
        if K is NORTHWEST: track(tr, 2.0, v[0][0][0], None, v[0][0][1])
    b_ = dict(K=K, mid=mid, B=B, y=y_at, sl=sl, land=land); return b_

def table(banks, say):
    """src/gen/cnw_bank.cpp"""
    spans, cols, dips, lines, pts = [], [], [], [], []
    for K in banks:
        mid, B, y_at = K['mid'], K['B'], K['y']; q = mid.point(K['sl']); lines.append((len(pts), len(q))); pts += [(*q[i], *(WET if not np.isfinite(v) else int(round((v - BASE) * 100)) for v in K['land'][:, i])) for i in range(len(q))]
        for b in B:
            two = len(b.streets) > 1; y = float(y_at(b.ac)); rise = float(y_at(b.ac + 10) - y_at(b.ac - 10)) / 20; low = max([s.floor for s in b.streets], default=None); clear = [s.clear for s in b.streets if s.clear]
            lng = b.a1 - b.a0 > 40; under = min(max(y - low - max(clear), 0.80), 1.55 if lng else 1.05) if clear else FLOOR_LONG if lng or not b.streets else FLOOR; r0 = len(cols)
            # the rows of columns: at the kerbs of the roadways as they are drawn, where no roadway passes and clear of the walls
            ways, cand = [], []; seg = mid.point(np.arange(b.a0 - 3, b.a1 + 3, 1.0))
            for p, w, k in _drawn:
                x = cross(seg, p)
                if x is None or not (b.a0 - 2 < mid.at(x[0])[0][0] < b.a1 + 2): continue
                c = float(x[1] @ b.r)
                if abs(c) >= 0.3: ways.append((float(mid.at(x[0])[0][0]) - b.ac, float(x[1] @ b.t) / c, w / 2 / abs(c)))
            ways = [v for i, v in enumerate(ways) if not any(abs(v[0] - o[0]) < 3.5 and abs(v[1] - o[1]) < 0.15 for o in ways[:i])]
            for s in b.streets:          # (none is drawn there: as wide as such a street was)
                if not s.drawn: c = float(s.u @ b.r); ways.append((float(mid.at(s.at)[0][0]) - b.ac, float(s.u @ b.t) / c, s.width / 2 / abs(c)))
            for c, sl_, h in ways: cand += [(c - h - 0.75, sl_), (c + h + 0.75, sl_)]
            if not b.streets: cand = [((b.a1 - b.a0) * f, 0.0) for f in (-1 / 6, 1 / 6)]
            lats = np.linspace(b.west - 1.9, b.east + 1.9, 3 + int(round((b.east - b.west) / GAP)))
            for c, sl_ in sorted(cand):
                ok = [f for f in lats if not any(abs((c + sl_ * f) - (w0 + ws * f)) < wh + 0.45 for w0, ws, wh in ways) and (c + sl_ * f) > b.a0 - b.ac + b.slope[0] * f + 1.3 and (c + sl_ * f) < b.a1 - b.ac + b.slope[1] * f - 1.3]
                if len(ok) < 2 or any(abs(c - o[0]) < 1.6 and abs(sl_ - o[1]) < 0.2 for o in cols[r0:]): continue
                cols.append((c, sl_, ok[0], ok[-1], len(ok)))
            for s in b.streets: dips.append((*s.at, *s.u, (b.a1 - b.a0) / 2 * abs(float(s.u @ b.r)) if not two else 11.0, s.floor, *[v for sd in s.ramp for v in (sd[0] + 4, min(sd[1], 74) if sd[2] > 0.25 else sd[0] + 26)]))
            spans.append((*b.at, *b.t, b.a0 - b.ac, b.slope[0], b.a1 - b.ac, b.slope[1], b.west, b.east, y, rise, under, low if low else 176.4, *mid.point(b.ac, b.west), r0, len(cols) - r0,
                          '%s%s' % (' and '.join(s.name for s in b.streets) or 'the river', ', %.1f m from the roadway to the floor' % (y - under - low) if low else '')))
    dips.sort(key=lambda d: d[1])
    with open(os.path.join(ROOT, 'src/gen/cnw_bank.cpp'), 'w') as f:
        f.write('// GENERATED by tools/cnw_bank.py - do not edit. The Chicago & North Western\'s banks by Ravenswood Avenue and Clybourn (src/cnw_bank.h).\n// Tracks, streets, posted headroom: (c) OpenStreetMap contributors, ODbL 1.0. Heights: the county\'s lidar surface of 2022, public domain.\n#include "../cnw_bank.h"\n')
        f.write('extern const BankAt CNW_BANK[] = {\n' + ''.join('  ' + ' '.join('{%.1ff, %.1ff, %d, %d},' % p for p in pts[k:k + 6]) + '\n' for k in range(0, len(pts), 6)) + '  {0, 0, 0, 0}\n};\nextern const int CNW_BANKS[][2] = {%s {0, 0}};\nextern const int NCNW_BANKS = %d;\n' % (' '.join('{%d, %d},' % l for l in lines), len(lines)))
        f.write('extern const BankDip CNW_DIPS[] = {\n' + ''.join('  {%.1ff, %.1ff, %.3ff, %.3ff, %.1ff, %.2ff, {%d, %d, %d, %d}},\n' % d for d in dips) + '  {0, 0, 0, 0, 0, 0, {0, 0, 0, 0}}\n};\nextern const int NCNW_DIPS = %d;\n' % len(dips))
        f.write('extern const BankSpan CNW_SPANS[] = {\n' + ''.join('  {%.2ff, %.2ff, %.4ff, %.4ff, %.2ff, %.3ff, %.2ff, %.3ff, %.2ff, %.2ff, %.2ff, %.5ff, %.2ff, %.2ff, %.2ff, %.2ff, %d, %d},      // %s\n' % s for s in spans) + '  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}\n};\nextern const int NCNW_SPANS = %d;\n' % len(spans))
        f.write('extern const BankRow CNW_ROWS[] = {\n' + ''.join('  {%.2ff, %.3ff, %.2ff, %.2ff, %d},\n' % c for c in cols) + '  {0, 0, 0, 0, 0}\n};\n')
    for s in spans: say('  %-70s %.1f m, slant %+.2f %+.2f, rail %.2f, floor %.2f deep, %d rows of columns' % (s[-1], s[6] - s[4], s[5], s[7], s[10], s[12], s[17]))
    say('src/gen/cnw_bank.cpp: %d places, %d dips, %d bridges, %d rows of columns' % (len(pts), len(dips), len(spans), len(cols)))

if __name__ == '__main__': lay(); lay(say=lambda *a: None)          # (twice: what is added goes by the list's points as they are written, to the centimetre; run again it changes nothing)
