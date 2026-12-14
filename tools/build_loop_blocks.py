#!/usr/bin/env python3
"""Rebuild the Loop's blocks as they stood about 1950, where today's map has nothing of 1950.

Downtown has been rebuilt again and again since 1950, so the scene, which keeps only buildings put
up by 1950, leaves gaps all through the Loop and its edges. The Cook County air photograph of 29
November 1938 (Illinois State Geological Survey, frame BWQ-8-50, kept in build/chi/, not committed;
placed on the map by data/georef/ilhap_1938_bwq08050.json, sixteen points, errors 2-18 m) covers the
Loop from the river south. Wherever no building of 1950 stands and the photograph shows the ground
built up (as busy and as dark, over 25 m, as about nearly every building of 1950 still standing on
it), this sets a typical building of the district on a lot along today's streets:

- in the Loop proper (Wabash to Wells, Lake to Van Buren), office and store blocks of 8 to 18
  storeys, with LaSalle Street's higher, filling each frontage back to the alley;
- round its edges (west of the river, south of Van Buren, north of the river), lofts and warehouses
  of 5 to 9 storeys.

Heights and lot sizes are ASSUMED, from the district's character; they are stand-ins, not the
buildings that stood. Reads data/howard_dempster_buildings.csv as made by the last scene build;
writes data/reconstructed_chi_loop.json.
"""
import os, json, math, csv, numpy as np
from PIL import Image, ImageDraw
from scipy.spatial import cKDTree
from scipy.ndimage import uniform_filter, binary_dilation
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy'))
cos = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * cos, -math.radians(lat - meta['lat0']) * meta['RM'])
def unproj(x, z): return (meta['lat0'] + math.degrees(-z / meta['RM']), meta['lon0'] + math.degrees(x / (meta['RN'] * cos)))
ltree = cKDTree(line)
# round the Loop, the southbound line down Wells and along Van Buren counts as track too
import re as _re
_rsrc = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
_m = _re.search(r'static const float alt\[\] = \{([^}]*)\}', _rsrc); _mn = _re.search(r'(\d+), ([\d.]+), ([\d.]+), alt', _rsrc)
_v = np.array([float(x_.strip().rstrip('f')) for x_ in _m.group(1).split(',') if x_.strip()]).reshape(-1, 3)
ALT = _v[:, [0, 2]]; ALT_S0, ALT_S1 = float(_mn.group(2)), float(_mn.group(3)); atree = cKDTree(ALT)
def near_line(c):
    """(distance along, distance from) the nearer of our line and the southbound Loop line"""
    d, k = ltree.query(c); da, ka = atree.query(c)
    return (ALT_S0 + ka * (ALT_S1 - ALT_S0) / (len(ALT) - 1), da) if da < d else (k * 5.0, d)
S0, S1 = 8950.0, 10900.0           # along the line: from Congress Street round the Loop to north of the river
REACH = 520.0                       # as far from the line as the scene draws buildings here
STREETS = {'primary': 15, 'secondary': 13, 'tertiary': 11, 'residential': 9, 'unclassified': 9}

# ---- the photographs and their placing ----
# Two frames of the 1938 flight: BWQ-8-50 (Roosevelt Road to about 25th Street) and BWQ-8-55 (18th
# to about 43rd Street; fourteen street corners, errors under 6 m). Where both cover a lot, frame 55
# is read, as the better placed. Each frame has its own thresholds (exposure differs).
# Rail yards on each frame, traced by eye (frame pixels x0, y0, x1, y1): no stand-ins there. Today's
# streets run across ground that was yard in 1938 (Dearborn Park on the yards west of State; the
# Illinois Central's yards east of Indiana), and the yards' tracks read as busy on the photograph.
FRAMES = [('data/georef/ilhap_1938_bwq08050.json', [])]
R = 35                              # pixels, about 25 m
frames = []
for fn, yards in FRAMES:
    G = json.load(open(os.path.join(ROOT, fn))); Hi = np.linalg.inv(np.array(G['H']))
    a = np.asarray(Image.open(os.path.join(ROOT, G['frame'])).convert('L'), dtype=np.float32)
    mean = uniform_filter(a, R); spread = np.sqrt(np.maximum(uniform_filter(a * a, R) - mean * mean, 0))
    dark = uniform_filter((a < mean - 25).astype(np.float32), R)
    frames.append({'Hi': Hi, 'shape': a.shape, 'spread': spread, 'dark': dark, 'yards': yards})
# the 1950 rail yards (data/yards_1950.json) and, north of Roosevelt Road, Grant Park east of
# Michigan Avenue's kerb: no stand-ins there
_y50 = [np.array([proj(a_, b_) for a_, b_ in y_['poly']]) for y_ in json.load(open(os.path.join(ROOT, 'data/yards_1950.json')))['yards']]
def _inside(poly, pt):
    x, z = pt; n = len(poly); c = False
    for i in range(n):
        (x1, z1), (x2, z2) = poly[i], poly[(i + 1) % n]
        if (z1 > z) != (z2 > z) and x < x1 + (z - z1) * (x2 - x1) / (z2 - z1): c = not c
    return c
def excluded(lat, lon):
    if lat > 41.8665 and lon > -87.6243: return True            # Grant Park and the Illinois Central east of Michigan Avenue
    pt = proj(lat, lon); return any(_inside(q_, pt) for q_ in _y50)
def photo(lat, lon, only=None):
    """(frame index, spread, dark, in a yard) from the first frame that covers the point, or None"""
    for k, f in enumerate(frames):
        if only is not None and k != only: continue
        p = f['Hi'] @ [lon, lat, 1.0]; x, y = p[0] / p[2], p[1] / p[2]
        if not (150 < x < f['shape'][1] - 150 and 150 < y < f['shape'][0] - 150): continue
        yard = any(x0_ <= x <= x1_ and y0_ <= y <= y1_ for x0_, y0_, x1_, y1_ in f['yards'])
        return k, float(f['spread'][int(y), int(x)]), float(f['dark'][int(y), int(x)]), yard
    return None

# ---- what stands: the buildings of 1950 the scene kept; the streets; the tracks ----
kept = []
for r in csv.DictReader(open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'))):
    if int(r['osm_way']) > 0 and r['confidence'] != '0': kept.append((float(r['lat']), float(r['lon']), float(r['area_m2'])))
kc = np.array([proj(la, lo) for la, lo, _ in kept]); ks, kd = ltree.query(kc)[1] * 5.0, ltree.query(kc)[0]
near = (ks > S0 - 300) & (ks < S1 + 300) & (kd < REACH + 100)
kc = kc[near]; karea = np.array([k[2] for k in kept])[near]
ktree = cKDTree(kc)
SPREAD, DARK = {}, {}
for k in range(len(frames)):                     # each frame from every standing building it covers
    r_ = [photo(*unproj(*c), only=k) for c in kc]; r_ = np.array([v[:3] for v in r_ if v is not None and not v[3]])
    SPREAD[k], DARK[k] = float(np.percentile(r_[:, 1], 15)), float(np.percentile(r_[:, 2], 15))
    print('1938 frame %d, about the %d buildings of 1950 standing on it: spread median %.1f, dark median %.2f; built up above %.1f and %.2f' % (
        k, len(r_), np.median(r_[:, 1]), np.median(r_[:, 2]), SPREAD[k], DARK[k]))
streets = []
for fn in ('build/south4/osm_roads.json', 'build/south5/osm_roads.json', 'build/scene/osm_A.json'):
    if not os.path.exists(os.path.join(ROOT, fn)): continue
    for e in json.load(open(os.path.join(ROOT, fn)))['elements']:
        t = e.get('tags', {}); hw = t.get('highway')
        if e['type'] != 'way' or 'geometry' not in e or hw not in STREETS or t.get('area') == 'yes' or t.get('tunnel') not in (None, 'no') or t.get('bridge') not in (None, 'no'): continue
        p = np.array([proj(g['lat'], g['lon']) for g in e['geometry']]); sd_ = np.array([near_line(q_) for q_ in p]); d_, k_ = sd_[:, 1], sd_[:, 0] / 5.0
        if d_.min() > REACH + 50 or not ((k_ * 5.0 > S0 - 100) & (k_ * 5.0 < S1 + 100)).any(): continue
        streets.append((p, STREETS[hw], hw in ('primary', 'secondary')))
seen = set(); streets = [s_ for s_ in streets if not (tuple(np.round(s_[0][0], 0)), tuple(np.round(s_[0][-1], 0))) in seen and not seen.add((tuple(np.round(s_[0][0], 0)), tuple(np.round(s_[0][-1], 0))))]
import re
_bp = np.array([[float(x_), float(z_)] for x_, z_ in re.findall(r'\{(-?\d+\.\d+)f, (-?\d+\.\d+)f, -?\d+\.\d+f, -?\d+, -?\d+, \d+\}', open(os.path.join(ROOT, 'src/gen/branches.cpp')).read())])
ttree = cKDTree(np.vstack([line, _bp]))
x0, z0 = np.vstack([p for p, _, _ in streets]).min(0) - 60; x1, z1 = np.vstack([p for p, _, _ in streets]).max(0) + 60
NX, NZ = int(x1 - x0), int(z1 - z0)
def px(p): return [(float(u - x0), float(v - z0)) for u, v in p]
# the outlines of the buildings of 1950 the scene kept, from the map's own ways (a square of the same
# area about each one where the outline cannot be had)
_keep_ids = set(int(r['osm_way']) for r in csv.DictReader(open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'))) if int(r['osm_way']) > 0 and r['confidence'] != '0')
_outl = {}
for fn in ('build/south4/osm_buildings.json', 'build/scene/osm_A.json'):
    if not os.path.exists(os.path.join(ROOT, fn)): continue
    for e in json.load(open(os.path.join(ROOT, fn)))['elements']:
        if e['type'] == 'way' and e['id'] in _keep_ids and 'geometry' in e and 'building' in e.get('tags', {}): _outl[e['id']] = [proj(g['lat'], g['lon']) for g in e['geometry']]
im = Image.new('1', (NX, NZ)); dr = ImageDraw.Draw(im)
for q_ in _outl.values():
    if len(q_) >= 3: dr.polygon([(x_ - x0, z_ - z0) for x_, z_ in q_], fill=1)
print('outlines of standing buildings drawn: %d' % len(_outl))
for la, lo, ar in ([] if _outl else kept):
    c = np.array(proj(la, lo))
    if x0 < c[0] < x1 and z0 < c[1] < z1:
        h_ = max(3.0, math.sqrt(ar) / 2); dr.rectangle([c[0] - x0 - h_, c[1] - z0 - h_, c[0] - x0 + h_, c[1] - z0 + h_], fill=1)
standing = binary_dilation(np.asarray(im, bool), iterations=1)
im = Image.new('1', (NX, NZ)); dr = ImageDraw.Draw(im)
for p, w, _ in streets: dr.line(px(p), fill=1, width=int(w + 9))
street = np.asarray(im, bool)

def faces_ns(c):
    """Do the lots hereabouts run east-west, their buildings facing the north-south streets? (Chicago's rule: they mostly do)"""
    return True
def free(poly):
    q = np.vstack([poly, (poly + np.roll(poly, -1, axis=0)) / 2, poly.mean(0)[None]])
    i, j = (q[:, 1] - z0).astype(int), (q[:, 0] - x0).astype(int)
    if (i < 0).any() or (j < 0).any() or (i >= NZ).any() or (j >= NX).any(): return False
    if (ttree.query(q)[0] < 9.0).any(): return False                              # clear of the 'L' and every other track
    return not (standing[i, j].any() or street[i, j].any() or taken[i, j].any())
taken = np.zeros((NZ, NX), bool); out = []; tried = dull = 0
print('streets:', len(streets), 'grid', NX, NZ, 'standing', standing.mean().round(3), 'street', street.mean().round(3))
import zlib
CORE = (41.8752, 41.8858, -87.6340, -87.6243)             # Van Buren to Lake, Wells to Wabash: inside the 'L'
def in_core(lat, lon): return CORE[0] < lat < CORE[1] and CORE[2] < lon < CORE[3]
FAIL = {}
taken = np.zeros((NZ, NX), bool); out = []; tried = dull = 0
def lot(at, u, n, side, w, wide, dp):
    c = at + n * side * (w / 2 + 5.0 + dp / 2)
    return c, np.array([c + u * sx * wide / 2 + n * sz * dp / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
for p, w, arterial in sorted(streets, key=lambda s_: not s_[2]):              # the main streets' fronts first
    for a_, b_ in zip(p[:-1], p[1:]):
        L = np.linalg.norm(b_ - a_)
        if L < 14: continue
        u = (b_ - a_) / L; n = np.array([-u[1], u[0]])
        for side in (-1, 1):
            along = 2.0
            while along + 10 <= L:
                at0 = a_ + u * along; la_, lo_ = unproj(*at0); core = in_core(la_, lo_)
                h = zlib.crc32(('%d %d %d loop' % (at0[0], at0[1], side)).encode())
                deep = (36.0 + (h >> 7) % 3 * 6.0) if core else (28.0 + (h >> 7) % 3 * 6.0)
                FAIL['n'] = FAIL.get('n', 0) + 1
                # the widest free lot from here, 10 to 40 m, as deep as the block allows
                best = None
                for dp in (deep, deep * 0.66, 16.0):
                    wd = 10.0
                    if not free(lot(at0 + u * wd / 2, u, n, side, w, wd - 1.0, dp)[1]): continue
                    while wd + 4 <= min(40.0, L - along) and free(lot(at0 + u * (wd + 4) / 2, u, n, side, w, wd + 3.0, dp)[1]): wd += 4
                    best = (wd, dp); break
                if best is None: along += 3.0; FAIL['free'] = FAIL.get('free', 0) + 1; continue
                wd, dp = best
                c, poly = lot(at0 + u * wd / 2, u, n, side, w, wd - 1.0, dp)
                along += wd
                s_, d_ = near_line(c)
                if not (S0 < s_ < S1) or d_ > REACH: FAIL['s'] = FAIL.get('s', 0) + 1; continue
                ph = photo(*unproj(*c))
                if ph is None or excluded(*unproj(*c)): FAIL['ph'] = FAIL.get('ph', 0) + 1; continue
                tried += 1
                if ph[1] < SPREAD[ph[0]] or ph[2] < DARK[ph[0]]: dull += 1; continue
                if core:
                    lev = 8 + (h >> 11) % 11                                            # 8 to 18 storeys
                    if -87.6332 < lo_ < -87.6315: lev = 14 + (h >> 11) % 9               # LaSalle Street: higher
                    typ = 'office'
                else:
                    lev = 5 + (h >> 11) % 5; typ = 'loft'
                if wd < 16: lev = max(4, lev // 2)                                     # a narrow lot: a lower building
                i0, i1 = int(poly[:, 1].min() - z0) - 1, int(poly[:, 1].max() - z0) + 2; j0, j1 = int(poly[:, 0].min() - x0) - 1, int(poly[:, 0].max() - x0) + 2
                taken[max(i0, 0):i1, max(j0, 0):j1] = True
                out.append({'type': typ, 'levels': int(lev), 'poly': [[round(v, 6) for v in unproj(*q)] for q in poly]})
print(FAIL)
print('lots tried on open ground the photograph covers: %d; left empty (open on the photograph): %d; set: %d (%d in the Loop proper)' % (
    tried, dull, len(out), sum(1 for b in out if b['type'] == 'office')))
json.dump({'note': 'Made by tools/build_loop_blocks.py: stand-ins in and about the Loop where the 1938 air photograph shows the ground built up and nothing of 1950 stands today. See the tool and docs/DATA.md.',
           'streets': [], 'buildings': out}, open(os.path.join(ROOT, 'data/reconstructed_chi_loop.json'), 'w'), separators=(',', ':'))
