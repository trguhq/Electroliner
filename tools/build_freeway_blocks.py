#!/usr/bin/env python3
"""Rebuild the blocks that the freeways of the 1960s cleared beside the line in Milwaukee.

Today's map has no streets or buildings where the North-South Freeway (I-43/94) and its
interchanges run; the 1951 county air photograph shows that ground built up solidly. This
tool (1) joins the streets the freeway cut, where the two ends line up across it, and
(2) sets typical houses of the district on lots along the streets across the cleared
ground, wherever the 1951 photograph shows buildings there (by its texture). The houses are
stand-ins, not the ones that stood: they carry the lowest confidence and their own status.

Reads build/wis/osm_roads.json, build/wis/osm_buildings.json and build/wis/air1951/ (raw
downloads, not committed); writes data/reconstructed_mke.json, which is committed and is
all that tools/build_scene.py needs.
"""
import os, json, math, glob, zlib, numpy as np
from PIL import Image, ImageDraw
from scipy.spatial import cKDTree
from scipy.ndimage import uniform_filter, binary_dilation, binary_erosion

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy'))
cos = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * cos, -math.radians(lat - meta['lat0']) * meta['RM'])
def unproj(x, z): return (meta['lat0'] + math.degrees(-z / meta['RM']), meta['lon0'] + math.degrees(x / (meta['RN'] * cos)))
LA0, LA1 = 42.9300, 43.0405            # College Avenue to the terminal (south of Harrison Avenue the North-South Freeway runs beside the line)
REACH = 860.0                           # as far from the line as buildings are drawn
STREETS = {'primary': 15, 'secondary': 13, 'tertiary': 11, 'residential': 9, 'unclassified': 9}
W = os.path.join(ROOT, 'build/wis/')
def xz(e): return np.array([proj(p['lat'], p['lon']) for p in e['geometry']])
def dense(p, step):
    out = []
    for a, b in zip(p[:-1], p[1:]):
        n = max(1, int(np.linalg.norm(b - a) / step)); out += [a + (b - a) * i / n for i in range(n)]
    return np.array(out + [p[-1]])
ltree = cKDTree(line)
mot = []; streets = []; main = []
for e in json.load(open(W + 'osm_roads.json'))['elements']:
    t = e.get('tags', {}); hw = t.get('highway')
    if e['type'] != 'way' or 'geometry' not in e or not hw or not (LA0 < e['geometry'][0]['lat'] < LA1): continue
    p = xz(e)
    if ltree.query(p)[0].min() > REACH + 200: continue
    if hw in ('motorway', 'motorway_link'): mot.append(dense(p, 8.0)); main.append(hw == 'motorway')
    elif hw in STREETS and t.get('area') != 'yes': streets.append((p, STREETS[hw], hw in ('primary', 'secondary')))

# ---- raster of the district, 1 m cells: what stands today, the streets, our track ----
x0, x1 = line[ltree.query(np.vstack(mot))[1], 0].min() - REACH, line[ltree.query(np.vstack(mot))[1], 0].max() + REACH
z0, z1 = np.vstack(mot)[:, 1].min() - 60, np.vstack(mot)[:, 1].max() + 60
NX, NZ = int(x1 - x0), int(z1 - z0)
def px(p): return [(float(a - x0), float(b - z0)) for a, b in p]
im = Image.new('1', (NX, NZ)); dr = ImageDraw.Draw(im); old = []
for e in json.load(open(W + 'osm_buildings.json'))['elements']:
    if e['type'] != 'way' or 'geometry' not in e or not (LA0 < e['geometry'][0]['lat'] < LA1): continue
    p = xz(e)
    if x0 < p[0, 0] < x1:
        dr.polygon(px(p), fill=1)
        ext = p.max(0) - p.min(0)
        if 5 < ext.min() and ext.max() < 22: old.append((p.mean(0), ext))
standing = binary_dilation(np.asarray(im, bool), iterations=2)                 # with room for a side yard
# The ground cleared for the freeway: within 45 m of a carriageway's centre line or 26 m of a
# ramp's, and whatever those enclose (the inside of an interchange's loops), on a 4 m grid.
im = Image.new('1', (NX // 4 + 1, NZ // 4 + 1)); dr = ImageDraw.Draw(im)
for q, m in zip(mot, main): dr.line([(a / 4, b / 4) for a, b in px(q)], fill=1, width=22 if m else 13)
_c = np.asarray(im, bool); _c = binary_erosion(binary_dilation(_c, iterations=12), iterations=12) | _c
def cleared(pts):
    q = np.asarray(pts, float).reshape(-1, 2); i = ((q[:, 1] - z0) / 4).astype(int); j = ((q[:, 0] - x0) / 4).astype(int)
    ok = (i >= 0) & (j >= 0) & (i < _c.shape[0]) & (j < _c.shape[1]); out = np.zeros(len(q), bool); out[ok] = _c[i[ok], j[ok]]; return out
m_ = (line[:, 1] > z0) & (line[:, 1] < z1)
im = Image.new('1', (NX, NZ)); ImageDraw.Draw(im).line(px(line[m_]), fill=1, width=15); track = np.asarray(im, bool)
ocen = np.array([o[0] for o in old]); oext = np.array([o[1] for o in old]); otree = cKDTree(ocen)

# ---- the 1951 photograph: how busy the picture is around a point (roofs and shadows against yards) ----
DLA, DLO, TW, TH, TLA0 = 0.006, 0.008, 1310, 1334, 42.840
tiles = {}
for f in glob.glob(W + 'air1951/t_*.jpg'):
    la, lo = map(float, os.path.basename(f)[2:-4].split('_')); tiles[(int(round((la - TLA0) / DLA)), int(round(lo / DLO + 0.5)))] = f
busy = {}
DLA_REAL = DLO * TH / TW          # a tile really spans this much latitude about the centre asked for (the server keeps pixels square in degrees)
def texture(lat, lon):
    gx = (lon / DLO + 0.5) * TW; m = int(gx // TW)
    r = int(math.floor((lat - TLA0) / DLA))                    # the row whose centre is nearest: rows overlap north and south
    gy = (TLA0 + (r + 0.5) * DLA - lat) / DLA_REAL * TH + TH / 2 - (r + 1) * TH      # so that the lines below give the pixel row within the tile
    if (r, m) not in tiles: return None
    if (r, m) not in busy:
        a = np.asarray(Image.open(tiles[(r, m)]).convert('L'), dtype=np.float32)
        mean = uniform_filter(a, 50); busy[(r, m)] = np.sqrt(np.maximum(uniform_filter(a * a, 50) - mean * mean, 0))   # spread of brightness over 25 m
    t = busy[(r, m)]; i, j = int(gy + (r + 1) * TH), int(gx - m * TW)
    return float(t[min(max(i, 0), t.shape[0] - 1), min(max(j, 0), t.shape[1] - 1)])
ref = [texture(*unproj(*c)) for c in ocen[::7]]; ref = np.array([v for v in ref if v is not None])
BUSY = float(np.percentile(ref, 4))                                             # what all but a few standing houses of the district show (12 left lots beside the wide streets empty)
print('1951 photograph: brightness spread about standing houses, median %.1f; taken as built up above %.1f' % (np.median(ref), BUSY))

# ---- 1. join the streets the freeway cut: two pieces in one line with cleared ground between ----
segs = {0: [], 1: []}                   # 0: east-west pieces as (z, xa, xb, width); 1: north-south as (x, za, zb, width)
for p, w, _ in streets:
    for a, b in zip(p[:-1], p[1:]):
        d = np.abs(b - a)
        if d[0] > 5 * d[1] and d[0] > 4: segs[0].append(((a[1] + b[1]) / 2, min(a[0], b[0]), max(a[0], b[0]), w))
        elif d[1] > 5 * d[0] and d[1] > 4: segs[1].append(((a[0] + b[0]) / 2, min(a[1], b[1]), max(a[1], b[1]), w))
joined = []
for ax in (0, 1):
    S = sorted(segs[ax]); groups = []
    for s in S:
        if groups and s[0] - groups[-1][-1][0] < 7: groups[-1].append(s)
        else: groups.append([s])
    for g in groups:
        iv = sorted((s[1], s[2], s[0], s[3]) for s in g); runs = [list(iv[0])]
        for a, b, c, w in iv[1:]:
            if a <= runs[-1][1] + 12: runs[-1][1] = max(runs[-1][1], b)
            else: runs.append([a, b, c, w])
        for r, q in zip(runs[:-1], runs[1:]):
            gap = q[0] - r[1]
            if not (12 < gap < 900) or r[1] - r[0] < 40 or q[1] - q[0] < 40: continue
            ends = [(r[1], r[2]), (q[0], q[2])] if ax == 0 else [(r[2], r[1]), (q[2], q[0])]
            a, b = np.array(ends[0], float), np.array(ends[1], float)
            mid = dense(np.array([a, b]), 10.0)
            if cleared(mid).mean() < (0.5 if gap < 330 else 0.7): continue
            if ax == 1 and ltree.query(mid)[0].min() < 6: continue               # our own track's street is there already
            joined.append((np.array([a, b]), min(r[3], q[3]), min(r[3], q[3]) >= 13))
print('streets joined across the freeway: %d, %.0f m in all' % (len(joined), sum(np.linalg.norm(p[1] - p[0]) for p, _, _ in joined)))
im = Image.new('1', (NX, NZ)); dr = ImageDraw.Draw(im)
for p, w, _ in streets + joined: dr.line(px(p), fill=1, width=int(w + 9))      # the street with its walks
street = np.asarray(im, bool)

# ---- 2. houses on lots along the streets across the cleared ground ----
def faces_ns(c):
    """Do the lots hereabouts run east-west, their houses facing the north-south streets?"""
    idx = otree.query_ball_point(c, 260.0)
    if len(idx) < 12: return True
    e = oext[idx]; return (e[:, 0] > 1.2 * e[:, 1]).sum() >= (e[:, 1] > 1.2 * e[:, 0]).sum()
def free(poly):
    q = np.vstack([poly, (poly + np.roll(poly, -1, axis=0)) / 2, poly.mean(0)[None]])
    i, j = (q[:, 1] - z0).astype(int), (q[:, 0] - x0).astype(int)
    if (i < 0).any() or (j < 0).any() or (i >= NZ).any() or (j >= NX).any(): return False
    return not (standing[i, j].any() or street[i, j].any() or track[i, j].any() or taken[i, j].any())
# The line runs up the middle of South 5th and 6th Streets: where it runs straight it stands for
# its street (today's one-way frontage road is not where the street's middle was).
own = []; cur = [line[m_][0]]
for a, b in zip(line[m_][:-1:4], line[m_][4::4]):
    if abs(b[0] - a[0]) < 0.04 * abs(b[1] - a[1]): cur.append(b)
    else:
        if len(cur) > 6: own.append((np.array([cur[0], cur[-1]]), 11, False))
        cur = [b]
if len(cur) > 6: own.append((np.array([cur[0], cur[-1]]), 11, False))
def beside_own(a, b): return ltree.query(dense(np.array([a, b]), 6.0))[0].max() < 14 and abs(b[0] - a[0]) < 0.2 * abs(b[1] - a[1])
DOWNTOWN_Z = proj(43.0338, -87.918)[1]                                           # north of the Menomonee valley: business blocks, not houses
taken = np.zeros((NZ, NX), bool); houses = []; tried = dull = 0; REJECTED = []
def _first(st):          # 0: our own street; 1: streets the district's lots front; 2: the rest
    a, b = st[0][0], st[0][-1]; d = np.abs(b - a)
    return 1 if st[2] or (faces_ns((a + b) / 2) != (d[0] > d[1])) else 2
for p, w, arterial in own + sorted(streets + joined, key=_first):
    for a, b in zip(p[:-1], p[1:]):
        L = np.linalg.norm(b - a)
        if L < 12: continue
        u = (b - a) / L; n = np.array([-u[1], u[0]]); ew = abs(u[0]) > abs(u[1])
        if not any(p is o[0] for o in own) and beside_own(a, b): continue        # our street's own frontage road: its lots are set from the line
        town = (a[1] + b[1]) / 2 < DOWNTOWN_Z
        side_street = not arterial and not town and faces_ns((a + b) / 2) == ew  # the lots of this district front the other streets:
        if side_street and L < 40: continue                                      # along this one stand only the houses at the block's ends
        pitch = 23.0 if town else 7.6 if arterial else 9.14                      # a warehouse or business block; a store front; a 30-foot lot
        for side in (-1, 1):
            k = 0
            while (k + 1) * pitch <= L:
                at = a + u * (k + 0.5) * pitch; h = zlib.crc32(('%d %d %d' % (at[0], at[1], side)).encode()); k += 1
                rows = [(w / 2 + 4.5 + 0.5, 22.0, 30.0 + (h >> 4) % 3 * 6, 'store', 3 + (h >> 9) % 3)] if town else \
                       [(w / 2 + 4.5 + 0.5, 7.2, 18.0 + (h >> 4) % 3 * 3, 'store', 2)] if arterial else \
                       [(w / 2 + 4.5 + 3.0, 6.4 + (h >> 4) % 4 * 0.3, 13.0 + (h >> 7) % 4 * 1.6, 'house', 2)] + \
                       ([(w / 2 + 4.5 + 25.5, 5.6, 7.6, 'house', 1 + (h >> 13) % 2)] if (h >> 11) % 5 < 3 else [])   # three lots in five had a cottage on the alley
                if side_street: rows = rows[:1]
                for front, wide, deep, typ, lev in rows:
                    c = at + n * side * (front + deep / 2)
                    if not cleared(c)[0]: continue
                    poly = np.array([c + u * sx * wide / 2 + n * sz * deep / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                    if not free(poly): continue
                    tried += 1
                    t = texture(*unproj(*c))
                    if t is None or t < BUSY: dull += 1; REJECTED.append(poly); continue
                    i0, i1 = int(poly[:, 1].min() - z0) - 1, int(poly[:, 1].max() - z0) + 2; j0, j1 = int(poly[:, 0].min() - x0) - 1, int(poly[:, 0].max() - x0) + 2
                    taken[max(i0, 0):i1, max(j0, 0):j1] = True
                    houses.append((poly, typ, lev))
print('lots tried on cleared ground: %d; left empty where the 1951 photograph shows open ground: %d; houses set: %d (%d stores)' % (
    tried, dull, len(houses), sum(1 for h in houses if h[1] == 'store')))

# ---- 3. the rest of the blocks near the line, built over since 1951 for other reasons ----
# Everywhere within 500 m of the line from Harrison Avenue to the terminal, but on the floor of the
# Menomonee valley (open ground: the river, coal docks and yards) and on the 1951 yards: lots along
# the streets where no building of about 1950 stands (as the scene keeps them: the last scene build's
# building list) and the photograph shows the ground built up.
import csv
im = Image.new('1', (NX, NZ)); dr = ImageDraw.Draw(im)
for r in csv.DictReader(open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'))):
    if int(r['osm_way']) <= 0 or r['confidence'] == '0': continue
    la, lo = float(r['lat']), float(r['lon'])
    if not (LA0 < la < LA1): continue
    c = np.array(proj(la, lo)) - [x0, z0]; h_ = max(3.0, math.sqrt(float(r['area_m2'])) / 2)
    dr.rectangle([c[0] - h_, c[1] - h_, c[0] + h_, c[1] + h_], fill=1)
standing = binary_dilation(np.asarray(im, bool), iterations=2)
VALLEY = (43.0288, 43.0338)                                                     # the Menomonee's floor, south bank to north bank
_y50 = [np.array([proj(a_, b_) for a_, b_ in y_['poly']]) for y_ in json.load(open(os.path.join(ROOT, 'data/yards_1950.json')))['yards']]
def _inside(poly, pt):
    x, z = pt; n = len(poly); c = False
    for i in range(n):
        (xa, za), (xb, zb) = poly[i], poly[(i + 1) % n]
        if (za > z) != (zb > z) and x < xa + (z - za) * (xb - xa) / (zb - za): c = not c
    return c
def cleared(pts):
    q = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(q), bool)
    d_, _ = ltree.query(q)
    for i, c in enumerate(q):
        la, lo = unproj(*c)
        out[i] = d_[i] < 500 and not (VALLEY[0] < la < VALLEY[1]) and not any(_inside(y_, c) for y_ in _y50)
    return out
n0, tried, dull = len(houses), 0, 0
for p, w, arterial in own + sorted(streets + joined, key=_first):
    for a, b in zip(p[:-1], p[1:]):
        L = np.linalg.norm(b - a)
        if L < 12: continue
        u = (b - a) / L; n = np.array([-u[1], u[0]]); ew = abs(u[0]) > abs(u[1])
        if not cleared(np.array([a, b])).any(): continue
        if not any(p is o[0] for o in own) and beside_own(a, b): continue
        town = (a[1] + b[1]) / 2 < DOWNTOWN_Z
        side_street = not arterial and not town and faces_ns((a + b) / 2) == ew
        if side_street and L < 40: continue
        pitch = 23.0 if town else 7.6 if arterial else 9.14
        for side in (-1, 1):
            k = 0
            while (k + 1) * pitch <= L:
                at = a + u * (k + 0.5) * pitch; h = zlib.crc32(('%d %d %d g' % (at[0], at[1], side)).encode()); k += 1
                rows = [(w / 2 + 4.5 + 0.5, 22.0, 30.0 + (h >> 4) % 3 * 6, 'store', 3 + (h >> 9) % 3)] if town else \
                       [(w / 2 + 4.5 + 0.5, 7.2, 18.0 + (h >> 4) % 3 * 3, 'store', 2)] if arterial else \
                       [(w / 2 + 4.5 + 3.0, 6.4 + (h >> 4) % 4 * 0.3, 13.0 + (h >> 7) % 4 * 1.6, 'house', 2)] + \
                       ([(w / 2 + 4.5 + 25.5, 5.6, 7.6, 'house', 1 + (h >> 13) % 2)] if (h >> 11) % 5 < 3 else [])
                if side_street: rows = rows[:1]
                for front, wide, deep, typ, lev in rows:
                    c = at + n * side * (front + deep / 2)
                    if not cleared(c)[0]: continue
                    poly = np.array([c + u * sx * wide / 2 + n * sz * deep / 2 for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                    if not free(poly): continue
                    tried += 1
                    t = texture(*unproj(*c))
                    if t is None or t < BUSY: dull += 1; REJECTED.append(poly); continue
                    i0, i1 = int(poly[:, 1].min() - z0) - 1, int(poly[:, 1].max() - z0) + 2; j0, j1 = int(poly[:, 0].min() - x0) - 1, int(poly[:, 0].max() - x0) + 2
                    taken[max(i0, 0):i1, max(j0, 0):j1] = True
                    houses.append((poly, typ, lev))
print('the rest of the blocks near the line: lots tried %d, left empty %d, set %d' % (tried, dull, len(houses) - n0))
json.dump({'placed': [[list(unproj(*q)) for q in poly] for poly, _, _ in houses], 'rejected': [[list(unproj(*q)) for q in poly] for poly in REJECTED]},
          open(os.path.join(ROOT, 'build/wis/freeway_blocks_debug.json'), 'w'))
out = {'note': 'Made by tools/build_freeway_blocks.py. Streets joined across, and stand-in houses on, the ground cleared for the freeways in Milwaukee; see docs/DATA.md.',
       'streets': [{'width': w, 'pts': [[round(v, 6) for v in unproj(*q)] for q in p]} for p, w, _ in joined],
       'buildings': [{'type': typ, 'levels': lev, 'poly': [[round(v, 6) for v in unproj(*q)] for q in poly]} for poly, typ, lev in houses]}
json.dump(out, open(os.path.join(ROOT, 'data/reconstructed_mke.json'), 'w'), separators=(',', ':'))
# a plan to look at
S = 0.5; im = Image.new('RGB', (int(NX * S), int(NZ * S)), (255, 255, 255)); dr = ImageDraw.Draw(im)
g = np.asarray(Image.fromarray(standing).resize(im.size)); a = np.asarray(im).copy(); a[g] = (170, 170, 170); im = Image.fromarray(a); dr = ImageDraw.Draw(im)
for p, w, _ in streets: dr.line([(x * S, y * S) for x, y in px(p)], fill=(120, 160, 255), width=2)
for p in mot: dr.line([(x * S, y * S) for x, y in px(p)], fill=(255, 190, 190), width=2)
for p, w, _ in joined: dr.line([(x * S, y * S) for x, y in px(p)], fill=(0, 60, 220), width=3)
for poly, typ, lev in houses: dr.polygon([(x * S, y * S) for x, y in px(poly)], fill=(220, 40, 40) if typ == 'house' else (160, 0, 160))
dr.line([(x * S, y * S) for x, y in px(line[m_])], fill=(0, 150, 0), width=2)
os.makedirs(os.path.join(ROOT, 'build/wis'), exist_ok=True); im.save(os.path.join(ROOT, 'build/wis/freeway_blocks_plan.png')); print('plan', im.size)
