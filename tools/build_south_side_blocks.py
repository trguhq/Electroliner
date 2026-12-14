#!/usr/bin/env python3
"""Rebuild the blocks beside the South Side 'L' south of Roosevelt Road that are gone since 1950.

Most of today's buildings between Roosevelt Road and about 25th Street went up after 1950 (Dearborn
Park, Central Station, the Prairie District), so the scene keeps few there. The Cook County air
photograph of 29 November 1938 (Illinois State Geological Survey, frame BWQ-8-50, kept in build/chi/,
not committed) shows the ground built up solidly. This sets typical buildings of the district on
lots along today's streets wherever no building of 1950 stands and the photograph shows the ground
built up: stores of three storeys on the main streets, flats of three storeys with a cottage on the
alley on the side streets. They are stand-ins, not the buildings that stood.

The frame is placed on the map by a projective fit to sixteen street corners and landmarks
(data/georef/ilhap_1938_bwq08050.json; errors 2-18 m). A lot counts as built up where the photograph,
over 25 m about it, is as busy (spread of brightness) and as dark (share of pixels well below the
local mean: shadows and roofs) as it is about nearly every building of 1950 still standing nearby;
rail yards, open lots and lawns are lighter. Reads data/howard_dempster_buildings.csv as made by the
last scene build (only the buildings it kept, and not the stand-ins); writes
data/reconstructed_chi_south.json.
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
S0, S1 = 3000.0, 7700.0            # along the line: from about 33rd Street to Roosevelt Road
REACH = 520.0                       # as far from the line as the scene draws buildings here
STREETS = {'primary': 15, 'secondary': 13, 'tertiary': 11, 'residential': 9, 'unclassified': 9}

# ---- the photograph and its placing ----
G = json.load(open(os.path.join(ROOT, 'data/georef/ilhap_1938_bwq08050.json')))
H = np.array(G['H']); Hi = np.linalg.inv(H)
a = np.asarray(Image.open(os.path.join(ROOT, G['frame'])).convert('L'), dtype=np.float32)
R = 35                              # pixels, about 25 m
mean = uniform_filter(a, R); spread = np.sqrt(np.maximum(uniform_filter(a * a, R) - mean * mean, 0))
dark = uniform_filter((a < mean - 25).astype(np.float32), R)
# Rail yards on the frame, traced by eye (frame pixels x0, y0, x1, y1): no stand-ins there. Today's
# streets run across ground that was yard in 1938 (Dearborn Park on the yards west of State; the
# Illinois Central's yards east of Indiana), and the yards' tracks read as busy on the photograph.
YARDS_1938 = [(2527, 3847, 2853, 4840),      # west of State, Roosevelt to 16th: Polk Street and Rock Island freight yards
              (2200, 3600, 2527, 5200),      # west of Clark: the yards along the river
              (3460, 3773, 3800, 4800),      # east of Indiana, Roosevelt to 16th: the Illinois Central's yards
              (2200, 5100, 2327, 6033)]      # the yards at the west edge, 16th to Cermak
def in_yard(lat, lon):
    p = Hi @ [lon, lat, 1.0]; x, y = p[0] / p[2], p[1] / p[2]
    return any(x0_ <= x <= x1_ and y0_ <= y <= y1_ for x0_, y0_, x1_, y1_ in YARDS_1938)
def photo(lat, lon):
    p = Hi @ [lon, lat, 1.0]; x, y = p[0] / p[2], p[1] / p[2]
    if not (150 < x < a.shape[1] - 150 and 150 < y < a.shape[0] - 150): return None
    return float(spread[int(y), int(x)]), float(dark[int(y), int(x)])

# ---- what stands: the buildings of 1950 the scene kept; the streets; the tracks ----
kept = []
for r in csv.DictReader(open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'))):
    if int(r['osm_way']) > 0 and r['confidence'] != '0': kept.append((float(r['lat']), float(r['lon']), float(r['area_m2'])))
kc = np.array([proj(la, lo) for la, lo, _ in kept]); ks, kd = ltree.query(kc)[1] * 5.0, ltree.query(kc)[0]
near = (ks > S0 - 300) & (ks < S1 + 300) & (kd < REACH + 100)
kc = kc[near]; karea = np.array([k[2] for k in kept])[near]
ktree = cKDTree(kc)
ref = [photo(*unproj(*c)) for c in kc]; ref = np.array([v for v in ref if v is not None])
SPREAD, DARK = float(np.percentile(ref[:, 0], 15)), float(np.percentile(ref[:, 1], 15))
print('1938 photograph about the %d buildings of 1950 standing here: spread median %.1f, dark median %.2f; built up above %.1f and %.2f' % (
    len(ref), np.median(ref[:, 0]), np.median(ref[:, 1]), SPREAD, DARK))
streets = []
for fn in ('build/south4/osm_roads.json', 'build/south5/osm_roads.json'):
    if not os.path.exists(os.path.join(ROOT, fn)): continue
    for e in json.load(open(os.path.join(ROOT, fn)))['elements']:
        t = e.get('tags', {}); hw = t.get('highway')
        if e['type'] != 'way' or 'geometry' not in e or hw not in STREETS or t.get('area') == 'yes' or t.get('tunnel') not in (None, 'no') or t.get('bridge') not in (None, 'no'): continue
        p = np.array([proj(g['lat'], g['lon']) for g in e['geometry']]); d_, k_ = ltree.query(p)
        if d_.min() > REACH + 50 or not ((k_ * 5.0 > S0 - 100) & (k_ * 5.0 < S1 + 100)).any(): continue
        streets.append((p, STREETS[hw], hw in ('primary', 'secondary')))
seen = set(); streets = [s_ for s_ in streets if not (tuple(np.round(s_[0][0], 0)), tuple(np.round(s_[0][-1], 0))) in seen and not seen.add((tuple(np.round(s_[0][0], 0)), tuple(np.round(s_[0][-1], 0))))]
import re
_bp = np.array([[float(x_), float(z_)] for x_, z_ in re.findall(r'\{(-?\d+\.\d+)f, (-?\d+\.\d+)f, -?\d+\.\d+f, -?\d+, -?\d+, \d+\}', open(os.path.join(ROOT, 'src/gen/branches.cpp')).read())])
ttree = cKDTree(np.vstack([line, _bp]))
x0, z0 = np.vstack([p for p, _, _ in streets]).min(0) - 60; x1, z1 = np.vstack([p for p, _, _ in streets]).max(0) + 60
NX, NZ = int(x1 - x0), int(z1 - z0)
def px(p): return [(float(u - x0), float(v - z0)) for u, v in p]
im = Image.new('1', (NX, NZ)); dr = ImageDraw.Draw(im)
for la, lo, ar in kept:
    c = np.array(proj(la, lo))
    if x0 < c[0] < x1 and z0 < c[1] < z1:
        h_ = max(3.0, math.sqrt(ar) / 2); dr.rectangle([c[0] - x0 - h_, c[1] - z0 - h_, c[0] - x0 + h_, c[1] - z0 + h_], fill=1)
standing = binary_dilation(np.asarray(im, bool), iterations=2)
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
import zlib
for p, w, arterial in sorted(streets, key=lambda s_: not s_[2]):              # the main streets' fronts first
    for a_, b_ in zip(p[:-1], p[1:]):
        L = np.linalg.norm(b_ - a_)
        if L < 12: continue
        u = (b_ - a_) / L; n = np.array([-u[1], u[0]]); ew = abs(u[0]) > abs(u[1])
        side_street = not arterial and ew                                       # lots front the north-south streets: on an east-west one only the corners
        if side_street and L < 40: continue
        pitch = 7.6
        for side in (-1, 1):
            k = 0
            while (k + 1) * pitch <= L:
                at = a_ + u * (k + 0.5) * pitch; h = zlib.crc32(('%d %d %d' % (at[0], at[1], side)).encode()); k += 1
                rows = [(w / 2 + 4.5 + 0.5, 7.4, 24.0 + (h >> 4) % 3 * 4, 'store', 3 + (h >> 9) % 2)] if arterial else \
                       [(w / 2 + 4.5 + 2.0, 7.2, 18.0 + (h >> 7) % 3 * 2, 'flat', 3)] + \
                       ([(w / 2 + 4.5 + 30.0, 6.0, 7.6, 'house', 2)] if (h >> 11) % 10 < 3 else [])
                if side_street: rows = rows[:1]
                for front, wide, deep, typ, lev in rows:
                    c = at + n * side * (front + deep / 2)
                    s_, d_ = ltree.query(c)[1] * 5.0, ltree.query(c)[0]
                    if not (S0 < s_ < S1) or d_ > REACH: continue
                    poly = np.array([c + u * sx * wide / 2 + n * sz * deep / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                    if not free(poly): continue
                    ph = photo(*unproj(*c))
                    if ph is None or in_yard(*unproj(*c)): continue
                    tried += 1
                    if ph[0] < SPREAD or ph[1] < DARK: dull += 1; continue
                    i0, i1 = int(poly[:, 1].min() - z0) - 1, int(poly[:, 1].max() - z0) + 2; j0, j1 = int(poly[:, 0].min() - x0) - 1, int(poly[:, 0].max() - x0) + 2
                    taken[max(i0, 0):i1, max(j0, 0):j1] = True
                    out.append({'type': typ, 'levels': lev, 'poly': [[round(v, 6) for v in unproj(*q)] for q in poly]})
print('lots tried on open ground the photograph covers: %d; left empty (open on the photograph): %d; set: %d (%d stores)' % (
    tried, dull, len(out), sum(1 for b in out if b['type'] == 'store')))
json.dump({'note': 'Made by tools/build_south_side_blocks.py: stand-ins beside the South Side L south of Roosevelt Road where the 1938 air photograph shows the ground built up. See the tool and docs/DATA.md.',
           'streets': [], 'buildings': out}, open(os.path.join(ROOT, 'data/reconstructed_chi_south.json'), 'w'), separators=(',', ':'))
