#!/usr/bin/env python3
"""Stand-ins on ground a period air photograph shows roofed and the scene leaves empty.

tools/photo_survey.py turns each photograph into a map of roofed ground (how sure, on a 6 m grid),
learned from the buildings the records date. This tool walks the scene's streets north of the
Loop, sets lots along both sides, and puts a building of the neighbourhood's kind on every lot
that is free (no building of 1950 kept there, no street, clear of the tracks) and roofed on the
photograph. What kind, how wide and how tall comes from the dated buildings standing nearest:
they are stand-ins for buildings that are gone, not the buildings themselves.

  python3 tools/build_photo_blocks.py             write data/reconstructed_survey.json
  python3 tools/build_photo_blocks.py --holdout   a test: hide one dated building in ten and see
                                                  how many the tool puts back, and how often it
                                                  builds on ground that was open
  python3 tools/build_photo_blocks.py west [LIST.json]   the same for the ground about the two bends of the 'L' at
                                                  North Avenue and Halsted Street and the city beyond them
                                                  (tools/view_ground.py): write data/reconstructed_west.json.
                                                  What stands and the streets are the scene's tables as last
                                                  written, or LIST.json's: {"streets": [[kind, width, points]],
                                                  "buildings": [[type, storeys, year, source tags, outline, seed]]},
                                                  in metres; this tool's own earlier stand-ins do not count
  python3 tools/build_photo_blocks.py ravenswood LIST.json   the same for the city along the Ravenswood 'L': the lots along
                                                  its streets, without what is special to the bends (lanes, rear houses):
                                                  write data/reconstructed_ravenswood.json, for that line's own scene and
                                                  for the main line's

Reads data/howard_dempster_buildings.csv and build/candidates.npz as the last scene build left
them, build/scene_map.json (the streets the scene draws) and build/air/roof/ (the maps)."""
import os, sys, json, math, csv, zlib, re
import numpy as np
from scipy.spatial import cKDTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import air_photos as A
from PIL import Image, ImageDraw
ROOT = A.ROOT; HOLDOUT = '--holdout' in sys.argv; RAVEN = len(sys.argv) > 1 and sys.argv[1] == 'ravenswood'; WEST = RAVEN or len(sys.argv) > 1 and sys.argv[1] == 'west'; BENDS = WEST and not RAVEN
PLACE = 'ravenswood' if RAVEN else 'west'      # (its file, and the first word of its stand-ins' seeds)
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy'))
cos = math.cos(math.radians(meta['lat0'])); STEP = meta['step']; HOWARD = meta['howard']
def proj(ll): ll = np.asarray(ll, float).reshape(-1, 2); return np.column_stack([np.radians(ll[:, 1] - meta['lon0']) * meta['RN'] * cos, -np.radians(ll[:, 0] - meta['lat0']) * meta['RM']])
def unproj(xz): xz = np.asarray(xz, float).reshape(-1, 2); return np.column_stack([meta['lat0'] + np.degrees(-xz[:, 1] / meta['RM']), meta['lon0'] + np.degrees(xz[:, 0] / (meta['RN'] * cos))])
ltree = cKDTree(line)
S_FROM = 10900.0                    # south of this the Loop and the South Side have their own tools, with yards traced by eye
ROOFED = 0.70                       # a lot is built on if the photograph's roofed-ground map averages this over it
LONE = 0.88                         # and this, where fewer than three dated buildings stand within 150 m
# the 1938 and 1937 photographs are coarser and read less surely (shadowed gaps between tall rows pass for roofs): more is asked of them
ASK = {'cook1938': 0.08, 'kenosha1937': 0.10}
# which photograph speaks for a latitude (the Lake County flight of 1946 is the nearest to 1950 there)
BANDS = [(41.0, 42.1535, 'cook1938'), (42.1535, 42.4925, 'lake1946'), (42.4925, 42.5880, 'kenosha1937'), (42.8415, 43.2, 'mke1951')]
def source_of(lat):
    for a, b, s in BANDS:
        if a <= lat < b: return s
    return None
_roof = {}
def roof(ll):
    """How sure the photograph is of a roof at each point (NaN: no photograph)."""
    ll = np.asarray(ll, float).reshape(-1, 2); out = np.full(len(ll), np.nan)
    gx, gy = A.pixel(ll[:, 0], ll[:, 1]); ti = np.floor(gx / A.N).astype(int); tj = np.floor(gy / A.N).astype(int)
    for k in range(len(ll)):
        s = source_of(ll[k, 0])
        if s is None: continue
        key = (s, ti[k], -(tj[k] + 1))
        if key not in _roof:
            p = os.path.join(A.AIR, 'roof', s, '%d_%d.npy' % key[1:])
            _roof[key] = busy_tile(*key) if key in BLIND else np.load(p) if os.path.exists(p) else None
        t = _roof[key]
        if t is not None: out[k] = t[min(int((gy[k] - tj[k] * A.N) / 10), 99), min(int((gx[k] - ti[k] * A.N) / 10), 99)] / 255.0
    if YARDS:
        xz = proj(ll)
        for k in range(len(ll)):
            if any(_inside(y_, xz[k]) for y_ in YARDS): out[k] = 0.0
    return out
# Where the trained reading fails. In the inner city (the Near North Side about the river) it scores
# even buildings known to predate the photograph as open ground: the frames are darker there, the
# blocks are solid masses of roof, and few dated buildings are left to learn from. In those tiles
# (BLIND, found below from the dated buildings) a lot counts as built up where the photograph is
# busy (the spread of brightness over about 25 m is 14 or more, as about nearly every old building
# still standing there): the district was built up solid, and what was open (a vacant lot, a
# playground, water) is smooth. Rail yards are busy too: those traced by eye (data/bend_1938.json)
# are left empty.
BLIND = set(); BUSY = 14.0
def busy_tile(src, i, j):
    a = A.tile(src, i, j)
    if a is None: return None
    from scipy.ndimage import uniform_filter
    mean = uniform_filter(a, 31); spread = np.sqrt(np.maximum(uniform_filter(a * a, 31) - mean * mean, 0)); ask = BUSY
    if WEST: m = uniform_filter(a, 331); ask = np.clip(0.42 * np.sqrt(np.maximum(uniform_filter(a * a, 331) - m * m, 0)), 9.0, BUSY).reshape(100, 10, 100, 10).mean((1, 3))      # (less in a hazy frame, by its own contrast over 200 m)
    return np.where(spread.reshape(100, 10, 100, 10).mean((1, 3)) >= ask, 235, 20).astype(np.uint8)
def _inside(poly, pt):
    x, z = pt; n = len(poly); c = False
    for i in range(n):
        x1, z1 = poly[i]; x2, z2 = poly[(i + 1) % n]
        if (z1 > z) != (z2 > z) and x < x1 + (z - z1) * (x2 - x1) / (z2 - z1): c = not c
    return c
_bend = os.path.join(ROOT, 'data/bend_1938.json')
YARDS = [proj(np.array(y_['poly'])) for y_ in json.load(open(_bend))['yards']] if os.path.exists(_bend) else []
_nb = {}                                                            # and the ground along the North Branch and about the bends that the photograph has open, busy as it looks: yards, tips, a works' own ground
for f_ in ('ravenswood_city_1950.json',) if RAVEN else ('north_branch_1950.json', 'near_north_1950.json') if WEST else ():
    f_ = os.path.join(ROOT, 'data', f_)
    for k_, v_ in (json.load(open(f_)) if os.path.exists(f_) else {}).items():
        if isinstance(v_, list): _nb[k_] = _nb.get(k_, []) + v_
YARDS += [proj(np.array(y_['poly'])) for y_ in _nb.get('lots', []) + _nb.get('water', []) + _nb.get('grounds', [])]      # (grounds: a landmark's, or built on anew between the photograph and 1950)

class Mask:
    """A sparse picture of the ground at 1 m: what is taken."""
    C = 256
    def __init__(self): self.c = {}
    def _chunk(self, i, j):
        k = (i, j)
        if k not in self.c: self.c[k] = np.zeros((self.C, self.C), bool)
        return self.c[k]
    def poly(self, p, grow=0.0, width=None):
        p = np.asarray(p, float); x0, z0 = np.floor(p.min(0) - grow - (width or 0) - 2).astype(int); x1, z1 = np.ceil(p.max(0) + grow + (width or 0) + 2).astype(int)
        im = Image.new('1', (int(x1 - x0), int(z1 - z0))); dr = ImageDraw.Draw(im); q = [(float(a - x0), float(b - z0)) for a, b in p]
        if width is None:
            dr.polygon(q, fill=1)
            if grow > 0: dr.line(q + [q[0]], fill=1, width=int(2 * grow) + 1)
        else: dr.line(q, fill=1, width=int(width))
        a = np.asarray(im, bool)
        for ci in range(x0 // self.C, (x1 - 1) // self.C + 1):
            for cj in range(z0 // self.C, (z1 - 1) // self.C + 1):
                ax0, ax1 = max(x0, ci * self.C), min(x1, (ci + 1) * self.C); az0, az1 = max(z0, cj * self.C), min(z1, (cj + 1) * self.C)
                if ax1 > ax0 and az1 > az0:
                    sub = a[az0 - z0:az1 - z0, ax0 - x0:ax1 - x0]
                    if sub.any(): self._chunk(ci, cj)[az0 - cj * self.C:az1 - cj * self.C, ax0 - ci * self.C:ax1 - ci * self.C] |= sub
    def any(self, pts):
        for x, z in pts:
            xi, zi = int(math.floor(x)), int(math.floor(z)); c = self.c.get((xi // self.C, zi // self.C))
            if c is not None and c[zi % self.C, xi % self.C]: return True
        return False

# ---- what stands, the streets, the tracks ----
def in_reach(c, d, s):
    """is a place the tool's to fill? d: metres from the line, s: along it"""
    if RAVEN: return bool(IN_WEDGE(c)[0]) and d > A.reach_at(s, HOWARD)      # (beyond Graceland Cemetery too, where the main line's scene has only what is known: these are for the Ravenswood's own)
    if not WEST or NEAR_S[0] <= s <= NEAR_S[1] and d <= A.reach_at(s, HOWARD): return d <= A.reach_at(s, HOWARD)
    # (about the bends: every lot; much of that ground was cleared from 1955 to 1962 for the Cabrini Extension and the Green Homes, and no dated building is left there to tell the first survey of it)
    # (beyond the bends; and before them, west of 87.6585 W: to 87.6612 W no tile of the photograph had been fetched until 31 December 2026, and in the next 220 m, between Elston Avenue and the river,
    # the trained reading passed over blocks full of houses, as it does all over the inner city)
    return bool(IN_WEDGE(c)[0]) and (d > A.reach_at(s, HOWARD) or c[0] < WEST_OF)
NEAR_S = (11500.0, 15300.0); NEAR_OFF = 10.5       # the blocks about the bends: from, to along the line; and how near the middle of the 'L' a stand-in may come there
if WEST:
    import view_ground
    IN_WEDGE = view_ground.tester(lambda la, lo: proj([la, lo])[0], 'ravenswood' if RAVEN else 'bends'); WEST_OF = float(proj([41.91, -87.6585])[0, 0])
def west_list():
    """what stands and the streets there: from a list, or out of the scene's tables"""
    if len(sys.argv) > 2: L = json.load(open(sys.argv[2])); return L['streets'], [(t, l, y, src, np.array(p, float), sd) for t, l, y, src, p, sd in L['buildings']]
    streets, blds = [], []
    for f in ('scene_howard_dempster.cpp', 'far_city.cpp'):
        t = open(os.path.join(ROOT, 'src/gen', f)).read()
        def nums(name, typ, w): i = t.index('static const %s %s[] = {' % (typ, name)); q = np.array(re.findall(r'-?\d+\.?\d*', t[t.index('{', i) + 1:t.index('};\n', i)]), float); return q[:len(q) // w * w].reshape(-1, w)
        rp, bp = nums('rpts', 'float', 2), nums('bpts', 'float', 2)
        streets += [[int(k), float(w), rp[int(a):int(a) + int(n)].tolist()] for a, n, w, k, _ in nums('roads', 'SceneRoad', 5) if k <= 3 and n >= 2]
        blds += [(int(b[2]), int(b[3]), int(b[6]), int(b[8]), bp[int(b[0]):int(b[0]) + int(b[1])], int(b[7])) for b in nums('blds', 'SceneBuilding', 9) if b[1] >= 3]
    return streets, blds
def is_own(c, seed): return any(zlib.crc32(('%s %d %d' % (PLACE, round(c[0]) + i, round(c[1]) + j)).encode()) & 0xffff == seed for i in (-1, 0, 1) for j in (-1, 0, 1))      # (the seed tools/build_scene.py gives one of this file's)
if WEST: rows = []; W_STREETS, W_BLDS = west_list()
else: cand = np.load(os.path.join(ROOT, 'build/candidates.npz')); cfirst = cand['first']; cll = cand['latlon']; cid = {int(v): k for k, v in enumerate(cand['id'])}; rows = [r for r in csv.DictReader(open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'))) if r['confidence'] != '0']
TYPES = ['house', 'flat', 'apartment', 'store', 'industrial', 'garage', 'civic']
standing = Mask(); beside = Mask(); kept = []                   # kept: (x, z, type, levels, area, dated); beside: within 4.5 m of a standing building, where the 6 m roof map still sees its roof
rng = np.random.default_rng(7); hidden = []
for r in rows:
    k = cid.get(int(r['osm_way']))
    if k is None: continue                                      # an earlier tool's stand-in: taken below from its own file
    p = proj(cll[cfirst[k]:cfirst[k + 1]]); c = p.mean(0); dated = bool(r['year_built']) and 'stand-in' not in r['status']
    if HOLDOUT and dated and r['type'] not in ('garage',) and rng.random() < 0.1: hidden.append((c, p, int(r['year_built']))); continue
    standing.poly(p, grow=1.5); beside.poly(p, grow=4.5)
    if dated and r['type'] != 'garage':
        e_ = np.roll(p, -1, axis=0) - p; e_ = e_[np.argmax((e_ ** 2).sum(1))]                 # its longest wall: which way the building lies
        kept.append((c[0], c[1], TYPES.index(r['type']), int(r['levels']), float(r['area_m2']), math.atan2(e_[1], e_[0])))
W_OLD = []                                                      # (west) the middles of the dated buildings older than the photograph
for typ, lev, year, src, p, seed_ in (W_BLDS if WEST else []):
    c = p.mean(0); own = src == 0x8004 and is_own(c, seed_)
    if own or not (-2000 < c[0] < 3600 and 8000 < c[1] < 15000 if BENDS else -4600 < c[0] < 2400 and 4100 < c[1] < 11000): continue
    if HOLDOUT and year and year < 1938 and typ != 5 and in_reach(c, *(lambda q: (float(q[0]), float(q[1]) * STEP))(ltree.query(c))) and rng.random() < 0.1: hidden.append((c, p, year)); continue
    standing.poly(p, grow=0.4); beside.poly(p, grow=4.5)      # (a lot between two houses that stand is 7.6 m wide, and theirs reach to within half a metre of its edges)
    if 0 < year <= 1950 and not src & 0x8000 and typ != 5:
        e_ = np.roll(p, -1, axis=0) - p; e_ = e_[np.argmax((e_ ** 2).sum(1))]; kept.append((c[0], c[1], typ, lev, 0.5 * abs(p[:, 0] @ np.roll(p[:, 1], -1) - p[:, 1] @ np.roll(p[:, 0], -1)), math.atan2(e_[1], e_[0])))
        if year < 1936: W_OLD.append(unproj(c)[0])
for fn in () if WEST else ('data/reconstructed_mke.json', 'data/reconstructed_chi_south.json', 'data/reconstructed_chi_loop.json'):
    f = os.path.join(ROOT, fn)
    if os.path.exists(f):
        for b in json.load(open(f))['buildings']: standing.poly(proj(np.array(b['poly'])), grow=1.5); beside.poly(proj(np.array(b['poly'])), grow=4.5)
for y_ in _nb.get('lots', []):
    if y_.get('bare'): standing.poly(proj(np.array(y_['poly'])))      # (nothing at all on it, not a corner)
kept = np.array(kept); ktree = cKDTree(kept[:, :2])
# the tiles of the 1938 photograph where the trained reading misses most buildings known to be older
_old = np.array(W_OLD) if WEST else np.array([(float(r['lat']), float(r['lon'])) for r in rows if r['year_built'] and 1850 < int(r['year_built']) < 1936 and 'stand-in' not in r['status'] and float(r['lat']) < BANDS[0][1]])
_gx, _gy = A.pixel(_old[:, 0], _old[:, 1]); _ti = np.floor(_gx / A.N).astype(int); _tj = -(np.floor(_gy / A.N).astype(int) + 1)
_seen = {}
for k_ in range(len(_old)):
    f_ = os.path.join(A.AIR, 'roof', 'cook1938', '%d_%d.npy' % (_ti[k_], _tj[k_]))
    if (_ti[k_], _tj[k_]) not in _seen: _seen[(_ti[k_], _tj[k_])] = [np.load(f_) if os.path.exists(f_) else None, []]
    t_ = _seen[(_ti[k_], _tj[k_])]
    if t_[0] is not None: t_[1].append(t_[0][min(int((_gy[k_] - np.floor(_gy[k_] / A.N) * A.N) / 10), 99), min(int((_gx[k_] - _ti[k_] * A.N) / 10), 99)] / 255.0)
_J_MAX = int(A.merc(42.0 if RAVEN else 41.94 if WEST else 41.925, -87.65)[1] // A.T)   # the inner city only: further out a tile with few old buildings is simply open country
# (beyond the bends the whole ground was built up solid, to Diversey and past it, and a tile whose old buildings are missed by one in four is read by busyness already)
_bad = {k_ for k_, (t_, v_) in _seen.items() if len(v_) >= 15 and (np.array(v_) > 0.7).mean() < (0.75 if BENDS else 0.6 if RAVEN else 0.45) and k_[1] <= _J_MAX}
_few = {(int(os.path.basename(f_)[:-4].rsplit('_', 1)[0]), int(os.path.basename(f_)[:-4].rsplit('_', 1)[1])) for f_ in __import__('glob').glob(os.path.join(A.AIR, 'roof', 'cook1938', '*.npy'))}
_few = {k_ for k_ in _few if k_[1] <= _J_MAX and len(_seen.get(k_, [None, []])[1]) < 15}
BLIND = {('cook1938', i_, j_) for i_, j_ in _bad | {k_ for k_ in _few if any((k_[0] + di_, k_[1] + dj_) in _bad for di_ in (-1, 0, 1) for dj_ in (-1, 0, 1))}}
if BENDS:                                                       # about the bends every tile from Armitage Avenue south
    for i_, j_ in list(_seen):
        c_ = proj(np.column_stack(A.unmerc((i_ + np.array([0, 1, 0, 1, 0.5])) * A.T, (j_ + np.array([0, 0, 1, 1, 0.5])) * A.T))); d_, k_ = ltree.query(c_)
        if ((d_ < 1000.0) & (k_ * STEP >= NEAR_S[0]) & (k_ * STEP <= NEAR_S[1]) & (c_[:, 1] > 11150.0)).any(): BLIND.add(('cook1938', i_, j_))
print('tiles of the 1938 photograph read by busyness, the trained reading failing there: %d' % len(BLIND), flush=True)
street = Mask(); streets = []
_all = os.path.join(ROOT, 'build/streets_all.json')              # every street of today's map, also those the scene dropped for want of buildings along them
if not WEST: sm = json.load(open(os.path.join(ROOT, 'build/scene_map.json')))
for kind, width, p in W_STREETS if WEST else (json.load(open(_all)) if os.path.exists(_all) else []) + [r for r in sm['roads'] if r[0] > 3 or not os.path.exists(_all)]:
    p = np.array(p)
    if len(p) < 2: continue
    street.poly(p, width=(width + 7.0) if kind <= 3 else max(width, 3.0))
    if kind <= 3: streets.append((p, width, kind <= 1))
for r_ in _nb.get('rails', []): street.poly(proj(np.array(r_['pts'])), width=r_['width'] + 6.0)      # (and the railroads there, by the ground they take)
_bp = np.array([[float(x_), float(z_)] for x_, z_ in re.findall(r'\{(-?\d+\.\d+)f, (-?\d+\.\d+)f, -?\d+\.\d+f, -?\d+, -?\d+, \d+\}', open(os.path.join(ROOT, 'src/gen/branches.cpp')).read())])
if RAVEN:      # (its own two tracks; and the railroads of the map there, by the ground they take)
    q_ = proj(np.array(view_ground.RAVEN['track'])); q_ = np.vstack([a_ + (b_ - a_) * np.linspace(0, 1, max(2, int(np.hypot(*(b_ - a_)) / 2)))[:, None] for a_, b_ in zip(q_[:-1], q_[1:])]); d_ = np.gradient(q_, axis=0); d_ /= np.hypot(*d_.T)[:, None]; _bp = np.vstack([_bp, q_, q_ + np.column_stack([d_[:, 1], -d_[:, 0]]) * 3.9])
    seen_ = set(); LATER_PARKS = {p_['id'] for p_ in json.load(open(os.path.join(ROOT, 'data/parks_1950.json')))['parks']}
    for f_ in sorted(__import__('glob').glob(os.path.join(ROOT, 'build/scene/osm_*.json')) + __import__('glob').glob(os.path.join(ROOT, 'build/ravenswood/osm_*.json'))):
        for e_ in json.load(open(f_))['elements']:
            if e_['type'] == 'way' and e_['id'] not in seen_ and e_.get('tags', {}).get('railway') == 'rail' and 'geometry' in e_ and e_['tags'].get('tunnel', 'no') == 'no': seen_.add(e_['id']); street.poly(proj([(v['lat'], v['lon']) for v in e_['geometry']]), width=11.0)
            t_ = e_.get('tags', {})                                 # (nor in a park or a cemetery that was there in 1950: courts and paths read as roofs)
            if e_['type'] == 'way' and e_['id'] not in seen_ and e_['id'] not in LATER_PARKS and (t_.get('leisure') == 'park' or t_.get('landuse') == 'cemetery') and len(e_.get('geometry', ())) > 3: seen_.add(e_['id']); street.poly(proj([(v['lat'], v['lon']) for v in e_['geometry']]))
ttree = cKDTree(np.vstack([line, _bp]))
print('standing: %d dated buildings to take the kind from; streets: %d pieces%s' % (len(kept), len(streets), '; hidden for the test: %d' % len(hidden) if HOLDOUT else ''), flush=True)

def kind_here(c, arterial, city):
    """The kind, storeys and plan of the dated buildings nearest: what a stand-in here should be."""
    d, i = ktree.query(c, k=10, distance_upper_bound=250.0); i = i[np.isfinite(d)]
    if len(i) < 3: return ('flat', 3, 7.2, 20.0, 0.6, 2.5) if city else ('house', 2, 8.5, 11.0, 6.0, 7.0)
    t = kept[i, 2].astype(int); lev = kept[i, 3]; ar = kept[i, 4]
    stores = (t == 3)
    if arterial and (stores.sum() >= 2 or city):
        return ('store', int(np.clip(np.median(lev[stores]) if stores.any() else (3 if city else 2), 1, 4)), 7.4, float(np.clip(np.median(ar[stores]) / 7.4 if stores.any() else 24.0, 16, 30)), 0.2, 0.5)
    res = np.isin(t, (0, 1, 2))
    if res.sum() < 2:
        if (t == 4).sum() >= len(t) / 2: return ('industrial', 1, 18.0, 28.0, 6.0, 4.0)
        return ('flat', 3, 7.2, 20.0, 0.6, 2.5) if city else ('house', 2, 8.5, 11.0, 6.0, 7.0)
    tt = np.bincount(t[res], minlength=3).argmax(); m = t == tt; a = float(np.median(ar[m])); L = int(np.clip(round(float(np.median(lev[m]))), 1, 4))
    if tt == 0:
        w = float(np.clip(math.sqrt(a / 1.4), 6.0, 11.0)); return ('house', min(L, 2), w, float(np.clip(a / w, 8, 15)), 1.6 if city else 6.0, 3.5 if city else 7.0)
    if tt == 1: return ('flat', L, 7.0, float(np.clip(a / 7.0, 15, 26)), 0.6, 2.5)
    w = float(np.clip(math.sqrt(a / 2.0), 9.0, 20.0)); return ('apartment', max(L, 3), w, float(np.clip(a / w, 16, 32)), 2.5, 3.0)

# (west) Each lot has its own: the kind, storeys and size of one of the two dozen dated dwellings nearest, whichever its place draws, so that a street is as mixed as its neighbours are; along a main street two
# lots in three have a shop with flats over it. And a lot reaches back no farther than half way to the street behind.
_home = kept[np.isin(kept[:, 2], (0, 1, 2)) & (kept[:, 4] > 45) & (kept[:, 4] < 330) & (kept[:, 3] <= 4)] if WEST else kept[:0]; htree = cKDTree(_home[:, :2]) if len(_home) else None
def one_of(c, arterial, h):
    d, i = htree.query(c, k=24, distance_upper_bound=1200.0); i = i[np.isfinite(d)]; g = _home[i[(h >> 6) % len(i)]] if len(i) else (0, 0, 1, 2, 110.0); t, L, a = int(g[2]), int(g[3]), float(g[4])
    if arterial and (h >> 18) % 3 < 2: return 'store', int(np.clip(L, 2, 3)), 7.2, float(np.clip(a / 7.0, 14, 21))
    if t == 0 or (h >> 20) % 4 == 0: w = float(np.clip(math.sqrt(a / 1.8), 5.8, 6.8)); return 'house', min(L, 2), w, float(np.clip(a / w, 9.5, 15))
    return 'flat', int(np.clip(L, 2, 3)), 7.0, float(np.clip(a / 7.0, 13, 21))
if WEST:
    _dp, _dd = [], []
    for p, w, art in streets:
        for a_, b_ in zip(p[:-1], p[1:]):
            l_ = float(np.hypot(*(b_ - a_)))
            if l_ > 0.5: t_ = np.arange(0.5, l_, 3.0)[:, None] / l_; _dp.append(a_ + (b_ - a_) * t_); _dd.append(np.repeat(((b_ - a_) / l_)[None], len(t_), 0))
    _dp, _dd = np.vstack(_dp), np.vstack(_dd); dtree = cKDTree(_dp)
def half_way(at, u, n, front, deep):
    """how deep a building may be whose front stands `front` from the street's middle at `at`, n the way it faces away: up to half way to the next street that runs alongside"""
    k = np.array(dtree.query_ball_point(at + n * 45.0, 70.0), int)
    if not len(k): return deep
    v = (_dp[k] - at) @ n; k = k[(np.abs(_dd[k] @ u) > 0.8) & (v > 12.0) & (np.abs((_dp[k] - at) @ u) < 40.0)]
    return deep if not len(k) else min(deep, float(((_dp[k] - at) @ n).min()) / 2 - 1.5 - front)

taken = Mask(); out = []; tried = open_ = 0; lone = 0
def samples(poly):
    c = poly.mean(0); return np.vstack([poly, (poly + np.roll(poly, -1, axis=0)) / 2, c[None], (poly + c) / 2])
def blocked(pt): return standing.any([pt]) or street.any([pt]) or taken.any([pt])
def neighbours(c): return len(ktree.query_ball_point(c, 150.0))
order = sorted(streets, key=lambda s_: (not s_[2], abs(s_[0][-1][0] - s_[0][0][0]) > abs(s_[0][-1][1] - s_[0][0][1])))   # main streets first, then north-south, then east-west
def pieces(p):
    """A street cut into pieces of 80 m at most: the kind of building is asked afresh for each."""
    for a_, b_ in zip(p[:-1], p[1:]):
        L = float(np.linalg.norm(b_ - a_)); m = max(1, int(math.ceil(L / 80.0)))
        for q_ in range(m): yield a_ + (b_ - a_) * (q_ / m), a_ + (b_ - a_) * ((q_ + 1) / m)
for p, w, arterial in order:
    for a_, b_ in pieces(p):
        L = float(np.linalg.norm(b_ - a_))
        if L < 8: continue
        mid = (a_ + b_) / 2; d_, k_ = ltree.query(mid); s_ = k_ * STEP; city = s_ < HOWARD
        d3, k3 = ltree.query(np.array([a_, mid, b_]))                      # a long piece of street may reach into the strip at one end only
        if (k3 * STEP < S_FROM).all() or RAVEN and not IN_WEDGE(np.array([a_ + u_ for a_ in (a_, mid, b_) for u_ in ((0, 0), (40, 0), (-40, 0), (0, 40), (0, -40))])).any() or not WEST and (d3 > np.array([A.reach_at(v, HOWARD) for v in k3 * STEP]) + 60).all() or BENDS and not ((k3 * STEP >= NEAR_S[0]) & (k3 * STEP <= NEAR_S[1]) & (d3 < 1060.0)).any() and not IN_WEDGE(np.array([a_ + u_ for a_ in (a_, mid, b_) for u_ in ((0, 0), (60, 0), (-60, 0), (0, 60), (0, -60))])).any(): continue
        if source_of(unproj(mid)[0, 0]) is None: continue
        u = (b_ - a_) / L; n = np.array([-u[1], u[0]])
        for side in (-1, 1):
            typ, lev, wide, deep, gap, setback = kind_here(mid + n * side * (w / 2 + 20), arterial, city)
            if WEST: typ, wide, deep, gap, setback = 'any', 7.2, 21.0, 0.4, 0.5 if arterial else 1.5
            front = w / 2 + 4.5 + setback
            if WEST:
                clear = min(next((v - 1.0 for v in np.arange(8.0, front + deep + 1.0) if ltree.query(q_ + n * side * v)[0] < NEAR_OFF), 99.0) for q_ in (a_ + u * 3, mid, b_ - u * 3))      # (where the 'L' runs behind the lots they reach back to it)
                if clear - front < 13.0 and clear < 90: front = max(w / 2 + 3.4, front - 2.6)
                deep = min(half_way(mid, u, n * side, front, deep), clear - front)
                if deep < 8.0: continue
            # the frontage that is free, metre by metre, at the building's front, middle and back
            free = np.array([not (blocked(a_ + u * t + n * side * (front + 1.0)) or blocked(a_ + u * t + n * side * (front + deep / 2)) or blocked(a_ + u * t + n * side * (front + deep - 1.0))) for t in np.arange(0.5, L, 1.0)])
            runs = []; t0 = None
            for t, f in enumerate(np.append(free, False)):
                if f and t0 is None: t0 = t
                elif not f and t0 is not None: runs.append((t0, t)); t0 = None
            for t0, t1 in runs:
                room = t1 - t0
                if room < (5.4 if WEST else 6.2): continue      # nothing narrower than 5.5 m (west: than 4.8)
                nlots = max(1, int((room + gap) // (wide + gap))); wd = min(wide, room - 0.6) if nlots == 1 else wide
                pitch = (room - nlots * wd) / (nlots + 1) + wd; start = t0 + (room - nlots * wd - (nlots - 1) * (pitch - wd)) / 2
                for q_ in range(nlots):
                    at = a_ + u * (start + wd / 2 + q_ * pitch)
                    h = zlib.crc32(('%d %d %d' % (at[0], at[1], side)).encode())
                    dp = deep + ((h >> 4) % 3 - 1) * (2.0 if typ != 'house' else 1.0)
                    if WEST: kind_, lev, wd_, dp = one_of(at + n * side * 20.0, arterial, h); wd_ = min(wd_, wd); dp = min(dp, deep - (0 if kind_ == 'store' else (h >> 9) % 3)); at = at + n * side * (0 if kind_ == 'store' else (h >> 9) % 3)
                    else: kind_, wd_ = typ, wd
                    c = at + n * side * (front + dp / 2)
                    dd, kk = ltree.query(c)
                    if kk * STEP < S_FROM or not in_reach(c, dd, kk * STEP): continue
                    poly = np.array([c + u * sx * wd_ / 2 + n * sz * dp / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]); q = samples(poly)
                    if standing.any(q) or street.any(q) or taken.any(q) or (ttree.query(q)[0] < (NEAR_OFF if WEST else 9.0)).any(): continue
                    r = roof(unproj(q))
                    if np.isnan(r).any(): continue
                    tried += 1
                    # a lot alone in open country needs the photograph to be very sure; among dated buildings, less
                    # (beyond the bends and before them the city was built up solid, and it is where most was cleared since, for the expressway of 1960 above all, that no dated building stands near)
                    need = (ROOFED if neighbours(c) >= 3 or WEST else LONE) + ASK.get(source_of(unproj(c)[0, 0]), 0.0); need = min(need, 0.95)
                    if r.mean() < need:
                        open_ += 1; continue
                    if need >= LONE: lone += 1
                    taken.poly(poly, grow=0.5)
                    src_ = source_of(unproj(c)[0, 0]); lv = int(lev if typ != 'store' else max(1, lev - (h >> 12) % 2))
                    if WEST: out.append({'type': kind_, 'levels': lv, 'src': src_, 'poly': [[round(float(v), 6) for v in ll] for ll in unproj(poly)]}); continue
                    # Period ground photographs (docs/PHOTO_SURVEY.md) show the frame houses of North Chicago,
                    # Waukegan, Kenosha and Milwaukee's South Side as often one storey or a storey and a half as two.
                    if typ == 'house' and lv == 2 and (h >> 16) % 100 < (45 if src_ == 'lake1946' else 25 if src_ in ('kenosha1937', 'mke1951') else 0): lv = 1
                    out.append({'type': typ, 'levels': lv, 'src': src_, 'poly': [[round(float(v), 6) for v in ll] for ll in unproj(poly)]})
# (west) About the bends, the roofs that stand out by themselves on the photograph, where the lots along the streets have left the ground free: a patch brighter than the 34 m about it, as large as a house or a small
# works and four-square, set as it lies. (Dark roofs are not found so. The photograph's frames lie some metres off the map there: data/near_north_1950.json, frames.)
def lone_roofs(x0, z0, w, h, ppm=2.0):
    from scipy.ndimage import gaussian_filter, uniform_filter, label, find_objects
    nx, nz = int((w + 40) * ppm), int((h + 40) * ppm); X, Z = np.meshgrid(x0 - 20 + (np.arange(nx) + 0.5) / ppm, z0 - 20 + (np.arange(nz) + 0.5) / ppm); la, lo = unproj2(X.ravel(), Z.ravel()); gx, gy = A.pixel(la, lo); im = np.zeros(len(gx), np.float32); ti, tj = np.floor(gx / A.N).astype(int), np.floor(gy / A.N).astype(int)
    for i, j in set(zip(ti.tolist(), tj.tolist())):
        t = A.tile('cook1938', i, -(j + 1)); m = (ti == i) & (tj == j)
        if t is not None: im[m] = t[np.clip((gy[m] - j * A.N).astype(int), 0, A.N - 1), np.clip((gx[m] - i * A.N).astype(int), 0, A.N - 1)]
    g = gaussian_filter(im.reshape(nz, nx), 0.9); k = int(34 * ppm) | 1; m = uniform_filter(g, k); sd = np.sqrt(np.maximum(uniform_filter(g * g, k) - m * m, 1)); found = []
    for t in (0.35, 0.7, 1.1, 1.6):                             # (at several levels: a roof beside a bright yard shows apart from it at one of them)
        lab, _ = label(g > m + t * sd)
        for i, sl in enumerate(find_objects(lab)):
            ny_, nx_ = sl[0].stop - sl[0].start, sl[1].stop - sl[1].start
            if ny_ * nx_ < 22 * ppm ** 2 or max(ny_, nx_) > 45 * ppm: continue
            zz, xx = np.nonzero(lab[sl] == i + 1); ar = len(zz) / ppm ** 2
            if not 22 <= ar <= 420: continue
            P = np.column_stack([xx + sl[1].start + 0.5, zz + sl[0].start + 0.5]) / ppm; c = P.mean(0); best = None; C_ = np.cov((P - c).T); a0_ = 0.5 * math.degrees(math.atan2(2 * C_[0, 1], C_[0, 0] - C_[1, 1])); lo_ = max(int(0.015 * len(P)), 1)
            for d in (a0_, a0_ + 8, a0_ - 8, a0_ + 45, 0.0):       # (the way it is longest, and a few others for one that is nearly square)
                u = np.array([math.cos(math.radians(d)), math.sin(math.radians(d))]); v = np.array([-u[1], u[0]]); b = []
                for e in ((P - c) @ u, (P - c) @ v): e = np.partition(e, (lo_, len(e) - 1 - lo_)); b += [e[lo_], e[len(e) - 1 - lo_]]
                r = (b[1] - b[0] + 0.4) * (b[3] - b[2] + 0.4)
                if best is None or r < best[0]: best = (r, u, v, b)
            r, u, v, b = best; long_, short = max(b[1] - b[0], b[3] - b[2]), min(b[1] - b[0], b[3] - b[2])
            if ar / r >= (0.72 if ar < 150 else 0.78) and short >= 4.0 and long_ / short <= 5: found.append((ar / r * math.sqrt(ar), ar, np.array([c + u * e_ + v * f_ for e_, f_ in ((b[0], b[2]), (b[1], b[2]), (b[1], b[3]), (b[0], b[3]))]) + (x0 - 20, z0 - 20)))
    found.sort(key=lambda o: -o[0]); keep = []                  # the best of those that lie on one another
    for sc, ar, b in found:
        if all(np.hypot(*(b.mean(0) - q.mean(0))) > 0.38 * (math.sqrt(ar) + math.sqrt(a2)) for a2, q in keep): keep.append((ar, b))
    return [(ar, b) for ar, b in keep if x0 <= b[:, 0].mean() < x0 + w and z0 <= b[:, 1].mean() < z0 + h]
def unproj2(x, z): return meta['lat0'] + np.degrees(-np.asarray(z, float) / meta['RM']), meta['lon0'] + np.degrees(np.asarray(x, float) / (meta['RN'] * cos))
n_alone = 0
if BENDS:
    s_ = np.arange(NEAR_S[0], NEAR_S[1], 50.0); at_ = line[(s_ / STEP).astype(int)]; cells = sorted({(int(math.floor((p[0] + dx) / 200)), int(math.floor((p[1] + dz) / 200))) for p in at_ for dx in range(-1000, 1001, 200) for dz in range(-1000, 1001, 200)})
    for i, j in cells:
        c = np.array([i * 200 + 100.0, j * 200 + 100.0]); dd, kk = ltree.query(c)
        if c[1] < 11150 or not in_reach(c, max(dd - 140, 0), min(max(kk * STEP, NEAR_S[0]), NEAR_S[1])): continue
        for ar, b in lone_roofs(i * 200.0, j * 200.0, 200.0, 200.0):
            c = b.mean(0); f_ = next((f for f in _nb.get('frames', []) if f['x'][0] <= c[0] < f['x'][1] and f['z'][0] <= c[1] < f['z'][1]), None); b = b + (f_['by'] if f_ else (0.0, 0.0)); c = b.mean(0); dd, kk = ltree.query(c)
            if not in_reach(c, dd, kk * STEP) or not NEAR_S[0] <= kk * STEP <= NEAR_S[1]: continue
            q = np.vstack([b + (np.roll(b, -1, axis=0) - b) * t for t in (0, 0.25, 0.5, 0.75)] + [c[None], (b + c) / 2])
            if standing.any(q) or street.any(q) or taken.any(q) or (ttree.query(q)[0] < NEAR_OFF).any(): continue
            r = roof(unproj(q))
            if np.isnan(r).any() or r.mean() < 0.5: continue                     # (a traced yard, or smooth ground)
            h = zlib.crc32(('roof %d %d' % tuple(c)).encode()); kind_, lv = ('garage', 1) if ar < 45 else ('house', 1 + h % 2) if ar < 115 else ('flat', 2 + h % 2) if ar < 240 else ('industrial', 1)
            taken.poly(b, grow=1.0); n_alone += 1; out.append({'type': kind_, 'levels': lv, 'src': 'cook1938', 'poly': [[round(float(v), 6) for v in ll] for ll in unproj(b)]})
    print('roofs that stand out by themselves, off the lots along the streets: %d' % n_alone, flush=True)
# (west) At the backs of those lots, along the lanes: the small frame houses and the sheds the photograph shows there on two lots in three. Which has which is ASSUMED. The lanes themselves are looked for on the
# photograph: midway between two streets that run alongside, 60 to 135 m apart, a light strip between darker lots (lane_seen), and those read off it by eye (data/near_north_1950.json, alleys). Where a lane shows
# it is drawn as well ('lanes' in the file); where none does the houses stand along the middle of the block all the same, and nothing is drawn.
n_lane = 0
LANES = [(proj(np.array(al_['pts'])), al_['width'], True) for al_ in _nb.get('alleys', [])]      # (points, width, whether it shows)
def frame_off(c): return next((f['by'] for f in _nb.get('frames', []) if f['x'][0] <= c[0] < f['x'][1] and f['z'][0] <= c[1] < f['z'][1]), (0.0, 0.0))
def lane_seen(a, b, far=9.0):
    """the light strip that lies nearest along the line from a to b: its ends, how much lighter it is than what lies 3 to 6 m to either side of it (by the picture's own spread), and over how much of its length"""
    l = float(np.hypot(*(b - a))); u = (b - a) / l; n = np.array([-u[1], u[0]]); cut = min(8.0, l / 5); a, b, l = a + u * cut, b - u * cut, l - 2 * cut; t = np.arange(0.5, l, 1.0); o = np.arange(-far - 8, far + 8.01, 0.5); off = frame_off((a + b) / 2)
    X, Z = a[0] - off[0] + u[0] * t[:, None] + n[0] * o[None], a[1] - off[1] + u[1] * t[:, None] + n[1] * o[None]; la, lo = unproj2(X.ravel(), Z.ravel()); gx, gy = A.pixel(la, lo); P = np.full(len(gx), np.nan, np.float32); ti, tj = np.floor(gx / A.N).astype(int), np.floor(gy / A.N).astype(int)
    for i, j in set(zip(ti.tolist(), tj.tolist())):
        q = A.tile('cook1938', i, -(j + 1)); m = (ti == i) & (tj == j)
        if q is not None: P[m] = q[np.clip((gy[m] - j * A.N).astype(int), 0, A.N - 1), np.clip((gx[m] - i * A.N).astype(int), 0, A.N - 1)]
    if np.isnan(P).mean() > 0.1: return None
    P = np.nan_to_num(P, nan=float(np.nanmean(P))).reshape(X.shape); sd = float(P.std()) + 1e-6; C = np.concatenate([np.zeros((len(t), 1)), np.cumsum(P, 1)], 1); r = np.arange(len(t)); best = None
    mean = lambda i, j: (C[r, np.clip(j, 0, len(o))] - C[r, np.clip(i, 0, len(o))]) / np.maximum(np.clip(j, 0, len(o)) - np.clip(i, 0, len(o)), 1)
    for o0 in np.arange(-far, far + 0.1, 1.0):
        for o1 in np.arange(max(-far, o0 - 5), min(far, o0 + 5) + 0.1, 1.0):
            c = np.round((o0 + (o1 - o0) * t / l - o[0]) / 0.5).astype(int); s1, s2 = mean(c - 13, c - 6), mean(c + 7, c + 14); g = mean(c - 2, c + 3) - np.maximum(s1, s2) * 0.5 - (s1 + s2) * 0.25; sc = float(g.mean()) / sd - 0.012 * (abs(o0) + abs(o1))
            if best is None or sc > best[0]: best = (sc, o0, o1, float(np.mean([q.mean() > 0.15 * sd for q in np.array_split(g, max(1, int(l // 10)))])))
    e = (best[2] - best[1]) / l * cut; return a - u * cut + n * (best[1] - e), b + u * cut + n * (best[2] + e), best[0], best[3]
if BENDS:
    n_seen = 0; read_ = []
    for p, w, _ in LANES:                                       # (those read by eye, each stretch put where the strip lies, if it is within 4 m)
        s_ = [lane_seen(a_, b_, 4.0) if np.hypot(*(b_ - a_)) > 25 else None for a_, b_ in zip(p[:-1], p[1:])]; read_.append((np.array([s_[0][0], s_[0][1]]) if len(s_) == 1 and s_[0] and s_[0][2] > 0.3 else p, w, True))
    n_read = len(read_); LANES = read_; mids = []
    def straights(p):
        """a street's straight stretches, the points along each left out, in pieces of 110 m at most"""
        i = 0
        while i < len(p) - 1:
            j = i + 1
            while j < len(p) - 1 and (p[j + 1] - p[j]) @ (p[i + 1] - p[i]) > 0.999 * np.hypot(*(p[j + 1] - p[j])) * np.hypot(*(p[i + 1] - p[i])): j += 1
            m = max(1, int(math.ceil(float(np.hypot(*(p[j] - p[i]))) / 110.0)))
            for q in range(m): yield p[i] + (p[j] - p[i]) * (q / m), p[i] + (p[j] - p[i]) * ((q + 1) / m)
            i = j
    for p, w, art in streets:                                   # (the middle lines of the blocks, from either side of each)
        for a_, b_ in straights(p):
            L = float(np.hypot(*(b_ - a_)))
            if L < 25: continue
            u = (b_ - a_) / L; m_ = (a_ + b_) / 2; dd, kk = ltree.query(m_)
            if m_[1] < 11000 or dd > 1000 or not NEAR_S[0] <= kk * STEP <= NEAR_S[1]: continue
            for sd_ in (1, -1):
                n = np.array([-u[1], u[0]]) * sd_; k_ = np.array(dtree.query_ball_point(m_ + n * 66.0, 72.0), int); v_ = (_dp[k_] - m_) @ n; k_ = k_[(np.abs(_dd[k_] @ u) > 0.97) & (v_ > 60) & (v_ < 135) & (np.abs((_dp[k_] - m_) @ u) < 20)]
                if len(k_): h_ = float(((_dp[k_] - m_) @ n).min()) / 2; mids.append((a_ + n * h_, b_ + n * h_))
    have = [np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p[:-1], p[1:]) for t_ in np.linspace(0, 1, max(2, int(np.hypot(*(b_ - a_)) / 4)))[:, None]]) for p, _, _ in LANES]
    for a2, b2 in sorted(mids, key=lambda m: -float(np.hypot(*(m[1] - m[0])))):      # (the longest first; of another only what lies clear of those before it)
        L = float(np.hypot(*(b2 - a2))); q_ = a2 + (b2 - a2) * np.linspace(0, 1, max(2, int(L / 4) + 1))[:, None]; free_ = cKDTree(np.vstack(have)).query(q_)[0] > 14.0 if have else np.ones(len(q_), bool); t0 = None
        for t, f in enumerate(np.append(free_, False)):
            if f and t0 is None: t0 = t
            elif not f and t0 is not None:
                a3, b3 = q_[t0], q_[t - 1]; t0 = None; L = float(np.hypot(*(b3 - a3))); c_ = (a3 + b3) / 2; dd, kk = ltree.query(c_)
                if L < 25 or not in_reach(c_, dd, kk * STEP): continue
                u = (b3 - a3) / L; s_ = lane_seen(a3, b3); seen = bool(s_) and s_[2] > 0.3 and s_[3] >= 0.6; n_seen += seen; have.append(a3 + (b3 - a3) * np.linspace(0, 1, max(2, int(L / 4)))[:, None])
                LANES.append((np.array([s_[0], s_[1]]) if seen else np.array([a3 + u * 12, b3 - u * 12]) if L > 45 else np.array([a3, b3]), 5.0, seen))
    print('lanes at the backs of the lots about the bends: %d read off the photograph by eye, %d found on it, %d blocks where none shows' % (n_read, n_seen, len(LANES) - n_read - n_seen), flush=True)
    # what is drawn of them: within LANE_FAR of the line, clear of whatever stands, in stretches of 20 m and more
    LANE_FAR = 450.0; LANE_WIDE = 4.2; drawn = []
    for i_, (p, w, seen) in enumerate(LANES):
        if not seen or i_ >= n_read and (float(np.hypot(*(p[-1] - p[0]))) < 45 or ltree.query(p[0] + (p[-1] - p[0]) * np.linspace(0, 1, 9)[:, None])[0].mean() < 9.0): continue      # (a short one, or one that lies under the 'L', may be something else)
        q = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p[:-1], p[1:]) for t_ in np.linspace(0, 1, max(2, int(np.hypot(*(b_ - a_))) + 1))[:-1, None]] + [p[-1:]]); d_ = np.gradient(q, axis=0); d_ = d_ / np.maximum(np.hypot(*d_.T), 1e-6)[:, None]; nn = np.column_stack([-d_[:, 1], d_[:, 0]])
        ok = np.array([ltree.query(c_)[0] < LANE_FAR and not any(_inside(y_, c_) for y_ in YARDS) and not any(m_.any([c_, c_ + v_ * 1.2, c_ - v_ * 1.2]) for m_ in (standing, taken)) for c_, v_ in zip(q, nn)]); t0 = None; k_ = 0
        while k_ < len(ok):                                     # (a wall that stands into its edge does not break it, nor a corner less than 8 m long)
            if ok[k_]: k_ += 1; continue
            e_ = k_ + int(np.argmax(ok[k_:])) if ok[k_:].any() else len(ok)
            if 0 < k_ and e_ < len(ok) and e_ - k_ < 8: ok[k_:e_] = True
            k_ = e_
        for t, f in enumerate(np.append(ok, False)):
            if f and t0 is None: t0 = t
            elif not f and t0 is not None:
                r_ = q[t0:t]; t0 = None
                if len(r_) < 20: continue
                keep_ = [0]                                     # (its corners alone: where it leaves the straight by more than 0.3 m)
                def bend(i, j):
                    if j - i < 2: return
                    v_ = r_[j] - r_[i]; e_ = np.abs((r_[i + 1:j] - r_[i]) @ np.array([-v_[1], v_[0]])) / max(float(np.hypot(*v_)), 1e-6); m_ = i + 1 + int(e_.argmax())
                    if e_.max() > 0.3: bend(i, m_); keep_.append(m_); bend(m_, j)
                bend(0, len(r_) - 1); drawn.append(r_[keep_ + [len(r_) - 1]])
    print('lanes drawn: %d stretches, %.1f km' % (len(drawn), sum(float(np.hypot(*np.diff(r_, axis=0).T).sum()) for r_ in drawn) / 1000), flush=True)
for p, w, _ in LANES:
    street.poly(p, width=w + 0.6)
    for a_, b_ in zip(p[:-1], p[1:]):
        L = float(np.hypot(*(b_ - a_))); u = (b_ - a_) / L; n = np.array([-u[1], u[0]])
        for side in (-1, 1):
            for t in np.arange(4.0, L - 3.0, 7.6):
                at = a_ + u * t; h = zlib.crc32(('lane %d %d %d' % (at[0], at[1], side)).encode()); k_ = h % 100
                if k_ >= 66: continue
                kind_, lv, wd, dp = ('house', 1 + (h >> 8) % 2, 5.8, 7.0 + (h >> 10) % 3 * 0.8) if k_ < 36 else ('garage', 1, 4.6 + (h >> 8) % 3 * 0.5, 5.6)
                c = at + n * side * (w / 2 + 0.6 + dp / 2); dd, kk = ltree.query(c)
                poly = np.array([c + u * sx * wd / 2 + n * sz * dp / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]); q = samples(poly)
                if not in_reach(c, dd, kk * STEP) or dd < NEAR_OFF + 4 or standing.any(q) or street.any(q) or taken.any(q): continue
                r = roof(unproj(q))
                if np.isnan(r).any() or r.mean() < ROOFED + ASK['cook1938']: continue
                taken.poly(poly, grow=0.5); n_lane += 1; out.append({'type': kind_, 'levels': lv, 'src': 'cook1938', 'poly': [[round(float(v), 6) for v in ll] for ll in unproj(poly)]})
if n_lane: print('along the lanes at the backs of the lots: %d small houses and sheds' % n_lane)
# (west) And within the blocks nearest the line, behind the houses along the streets and the lanes, whatever ground is left that the photograph shows as built up as the rest: a frame house or a shed on every 200 m2 or so,
# square to the nearest street, with 2.6 m or more about it. Rear houses filled these blocks (the photograph shows roofs all over them); where each stood, and which was a house, is ASSUMED.
if BENDS:
    n_back = 0; BACK_FAR = 420.0
    for i, j in cells:
        c = np.array([i * 200 + 100.0, j * 200 + 100.0]); dd, kk = ltree.query(c)
        if dd - 142 > BACK_FAR or not NEAR_S[0] - 200 <= kk * STEP <= NEAR_S[1] + 200: continue
        tries = sorted((zlib.crc32(('back %d %d' % (i * 200 + 6 * a, j * 200 + 6 * b)).encode()), a, b) for a in range(34) for b in range(34))
        for h, a, b in tries:
            at = np.array([i * 200 + 6.0 * a + h % 5 - 2, j * 200 + 6.0 * b + (h >> 4) % 5 - 2]); dd, kk = ltree.query(at)
            if dd > BACK_FAR or dd < NEAR_OFF + 6 or not NEAR_S[0] <= kk * STEP <= NEAR_S[1] or not in_reach(at, dd, kk * STEP) or blocked(at): continue
            d_, k_ = dtree.query(at)
            if not 20.0 < d_ < 90.0: continue                     # (the front of a lot is a house's of the street, or a yard before it)
            u = _dd[k_]; n = np.array([-u[1], u[0]]); shed = h % 100 >= 62; wd, dp = (4.6 + (h >> 8) % 3 * 0.5, 5.6) if shed else (5.8 + (h >> 8) % 2 * 0.6, 8.0 + (h >> 10) % 3)
            box = lambda g: np.array([at + u * sx * (wd / 2 + g) + n * sz * (dp / 2 + g) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]); poly = box(0.0); wide_ = box(2.6)
            q = np.vstack([wide_ + (np.roll(wide_, -1, axis=0) - wide_) * t for t in (0, 0.2, 0.4, 0.6, 0.8)] + [samples(poly)])
            if standing.any(q) or taken.any(q) or street.any(samples(poly)) or (ttree.query(poly)[0] < NEAR_OFF + 3).any(): continue
            r = roof(unproj(samples(poly)))
            if np.isnan(r).any() or r.mean() < ROOFED + ASK['cook1938']: continue
            taken.poly(poly, grow=0.5); n_back += 1; out.append({'type': 'garage' if shed else 'house', 'levels': 1 if shed else 1 + (h >> 12) % 2, 'src': 'cook1938', 'poly': [[round(float(v), 6) for v in ll] for ll in unproj(poly)]})
    print('within the blocks nearest the line, behind those: %d rear houses and sheds' % n_back, flush=True)
print('free lots along the streets, on a photograph: %d; open ground on it: %d; roofed, a stand-in set: %d (%d of them alone in open country)' % (tried, open_, len(out), lone), flush=True)
# ---- second pass: roofed ground the lots along the streets did not reach (rear buildings, odd lots,
# ground whose streets are gone). Each patch of free, roofed cells becomes one building, or a row of
# them, set square to the nearest street. Patches as large as a factory or a school are listed for
# tracing by eye (build/air/large_roofs.json) and get no stand-in here.
from scipy.ndimage import label
_sm = np.array([(a_ + b_) / 2 for p, w, art in streets for a_, b_ in zip(p[:-1], p[1:])]); _su = np.array([(b_ - a_) / (np.linalg.norm(b_ - a_) + 1e-9) for p, w, art in streets for a_, b_ in zip(p[:-1], p[1:])])
stree = cKDTree(_sm); n_street = len(out); large = []
import glob as _glob
for a0_, a1_, src in BANDS:
    for f in sorted(_glob.glob(os.path.join(A.AIR, 'roof', src, '*.npy'))):
        i, j = map(int, os.path.basename(f)[:-4].rsplit('_', 1)); la_c = A.unmerc(0.0, (j + 0.5) * A.T)[0]
        if not (a0_ <= la_c < a1_): continue
        if (src, i, j) in BLIND: continue                       # busyness cannot tell a roofed patch from a yard: only the lots along the streets there
        t = np.load(f).astype(np.float32) / 255.0
        cy, cx = np.mgrid[0:100, 0:100]; X = (i * A.N + (cx + 0.5) * 10) / A.N * A.T; Y = (j + 1) * A.T - (cy + 0.5) * 10 / A.N * A.T
        la, lo = A.unmerc(X, Y); xz = proj(np.column_stack([la.ravel(), lo.ravel()])); dd, kk = ltree.query(xz); ss = kk * STEP
        far_ = dd <= np.where(ss >= HOWARD, 840.0, np.where((ss >= 12700.0) & (ss <= 14950.0), 1000.0, 520.0))
        if WEST: far_ = IN_WEDGE(xz) & (~far_ | BENDS & (xz[:, 0] < WEST_OF))
        if not far_.any(): continue
        ok = (t.ravel() >= 0.80 + ASK.get(src, 0.0)) & (ss >= S_FROM) & far_ & (ttree.query(xz)[0] >= 9.0)
        idx = np.nonzero(ok)[0]
        ok[idx] = [not (beside.any([xz[q]]) or street.any([xz[q]]) or taken.any([xz[q]])) for q in idx]
        lab, nl = label(ok.reshape(100, 100))
        for b in range(1, nl + 1):
            m = (lab.ravel() == b); nc = int(m.sum())
            if nc < 3: continue
            pts = xz[m]; c = pts.mean(0); city = ss[m].mean() < HOWARD
            # In open country a roofed patch with no dated building near is more likely trees or a yard than a
            # house; in Chicago, built up solid by 1938, whole districts have been cleared since and have none.
            if neighbours(c) < 3 and not (city and src == 'cook1938'): continue
            u = _su[stree.query(c)[1]]
            dk, ik = ktree.query(c)
            if dk < 90.0:                                       # square to the nearest dated building rather than to a street that may be later
                th = kept[ik, 5]; cand_ = [np.array([math.cos(th + q_ * math.pi / 2), math.sin(th + q_ * math.pi / 2)]) for q_ in range(4)]
                u = max(cand_, key=lambda v: float(v @ u))
            n = np.array([-u[1], u[0]]); a = (pts - c) @ u; bb = (pts - c) @ n
            lu, ln = a.max() - a.min() + 5.9, bb.max() - bb.min() + 5.9
            if nc * 35.0 >= 1200 and min(lu, ln) >= 26 and nc * 35.0 >= 0.6 * lu * ln:
                cen = c + u * (a.max() + a.min()) / 2 + n * (bb.max() + bb.min()) / 2
                large.append({'src': src, 'area': nc * 35, 'lu': round(float(lu), 1), 'ln': round(float(ln), 1), 'at': [round(float(v), 6) for v in unproj(cen)[0]],
                              'poly': [[round(float(v), 6) for v in ll] for ll in unproj(np.array([cen + u * sx * lu / 2 + n * sz * ln / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]))]})
            typ, lev, wide, deep, gap, setback = kind_here(c, False, city)
            if ln > lu * 1.6: u, n, a, bb, lu, ln = n, -u, bb, -a, ln, lu                      # a row running away from the street: split it that way
            # The patch is covered with buildings of the neighbourhood's kind, side by side along it and in
            # rows across it (a block's interior of rear houses; a cleared district's rows), each kept only
            # where the photograph shows roof under it and nothing else stands.
            pu = wide + gap; pn = deep + 5.0; small = nc < 8
            nu = max(1, int(round(lu / pu))); nn_ = 1 if small else max(1, int(round(ln / pn)))
            for qn in range(nn_):
                for q_ in range(nu):
                    if small:
                        slot = lu / nu; sub = (a >= a.min() - 3 + q_ * slot) & (a < a.min() - 3 + (q_ + 1) * slot + 0.01)
                        if sub.sum() < 2 and nu > 1: continue
                        cc = c + u * a[sub].mean() + n * bb[sub].mean()
                        wd0 = float(min(wide, slot - min(gap, 1.0), a[sub].max() - a[sub].min() + 5.0)); dp0 = float(np.clip(bb[sub].max() - bb[sub].min() + 5.0, 6.0, deep + 4.0))
                    else:
                        cc = c + u * (a.min() - 2.9 + (q_ + 0.5) * lu / nu) + n * (bb.min() - 2.9 + (qn + 0.5) * ln / nn_)
                        if np.abs(pts - cc).max(1).min() > 6.0: continue                      # no roofed cell under this place
                        wd0 = float(min(wide, lu / nu - min(gap, 1.0))); dp0 = float(min(deep, ln / nn_ - 3.0))
                    for k_ in (1.0, 0.8, 0.62):
                        wd, dp = max(5.5, wd0 * k_), max(6.0, dp0 * k_)
                        if max(wd, dp) > 4.0 * min(wd, dp): continue             # no slivers
                        poly = np.array([cc + u * sx * wd / 2 + n * sz * dp / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]); q = samples(poly)
                        if standing.any(q) or street.any(q) or taken.any(q) or (ttree.query(q)[0] < 9.0).any(): continue
                        r = roof(unproj(q))
                        if np.isnan(r).any() or r.mean() < ROOFED + 0.04 + ASK.get(src, 0.0): continue
                        taken.poly(poly, grow=0.5); ar = wd * dp
                        # small patches off the street are the alley's garages and sheds; middling ones rear cottages
                        t2, l2 = ('garage', 1) if ar < 60 else ('house', 1 if ar < 85 else 2) if ar < 120 else (typ if typ != 'store' else 'flat', int(min(lev, 3)))
                        out.append({'type': t2, 'levels': l2, 'src': src, 'pass': 2, 'poly': [[round(float(v), 6) for v in ll] for ll in unproj(poly)]})
                        break
print('second pass, roofed patches off the street lots: %d more stand-ins; patches the size of a factory or school, listed for the eye: %d' % (len(out) - n_street, len(large)), flush=True)
json.dump(large, open(os.path.join(A.AIR, 'large_roofs_%s.json' % PLACE if WEST else 'large_roofs.json'), 'w'))

import collections
print(' by photograph:', dict(collections.Counter(b['src'] for b in out)), ' by kind:', dict(collections.Counter(b['type'] for b in out)))
if HOLDOUT:
    oc = cKDTree(np.array([proj(np.array(b['poly'])).mean(0) for b in out])) if out else None
    json.dump({'buildings': out, 'hidden': [[[round(float(v), 6) for v in ll] for ll in unproj(p)] for c, p, y in hidden]}, open(os.path.join(ROOT, 'build/air/holdout_%s.json' % PLACE if WEST else 'build/air/holdout.json'), 'w'))
    for src in ('cook1938', 'lake1946', 'kenosha1937', 'mke1951'):
        Y = A.SOURCES[src][0]
        hid = [c for c, p, y in hidden if y < Y and ltree.query(c)[1] * STEP > S_FROM and source_of(unproj(c)[0, 0]) == src and not np.isnan(roof(unproj(c))[0])]
        if not hid: continue
        on = sum(1 for c in hid if taken.any([c])); near = sum(1 for c in hid if taken.any([c]) or (oc is not None and oc.query(c)[0] < 15.0)); rf = np.array([roof(unproj(c))[0] for c in hid])
        print(' %s: %d hidden buildings dated before it; a stand-in over the spot %d (%.0f%%), within 15 m %d (%.0f%%); the roof map alone finds %.0f%% of them' % (src, len(hid), on, 100.0 * on / len(hid), near, 100.0 * near / len(hid), 100.0 * (rf >= ROOFED).mean()))
    # ground known to have been open: outlines dated after the photograph on blocks where nearly all are
    for src in ('cook1938', 'lake1946', 'kenosha1937', 'mke1951'):
        f = os.path.join(A.AIR, 'scores', src + '.csv')
        if not os.path.exists(f): continue
        Y = A.SOURCES[src][0]; sites = np.array([[float(r['lat']), float(r['lon'])] for r in csv.DictReader(open(f)) if r['year'] and int(r['year']) >= Y + 2 and float(r.get('later_share') or 0) >= 0.7])
        if not len(sites): continue
        xz = proj(sites); ok = np.array([ltree.query(c)[1] * STEP > S_FROM for c in xz]); xz = xz[ok]
        hit = sum(1 for c in xz if taken.any([c]))
        mine = [b for b in out if b['src'] == src]
        print(' %s: %d stand-ins; of %d sites known open then, a stand-in covers %d (%.1f%%)' % (src, len(mine), len(xz), hit, 100.0 * hit / max(1, len(xz))))
else:
    json.dump({'note': 'Made by tools/build_photo_blocks.py%s: stand-ins on ground a period air photograph shows roofed and the scene left empty; src names the photograph. See the tool and docs/PHOTO_SURVEY.md.' % (' ravenswood, for the city along the Ravenswood \'L\' (tools/view_ground.py)' if RAVEN else ' west, for the city beyond the two bends of the \'L\' (tools/view_ground.py) and the ground just before it' if WEST else ''),
               **({'lanes': [{'width': LANE_WIDE, 'pts': [[round(float(v), 6) for v in ll] for ll in unproj(r_)]} for r_ in drawn]} if BENDS else {}), 'buildings': out}, open(os.path.join(ROOT, 'data/reconstructed_%s.json' % PLACE if WEST else 'data/reconstructed_survey.json'), 'w'), separators=(',', ':'))
