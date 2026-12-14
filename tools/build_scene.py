#!/usr/bin/env python3
"""Build the roads, buildings and grade crossings beside the Howard - Dempster track.

Inputs (not committed; see docs/DATA.md for how they were fetched)
  build/scene/osm_*.json            OpenStreetMap ways with geometry: highway, building (ODbL)
  build/scene/assessor_parcels.csv  Cook County Assessor: parcel centroid, class, year built
  build/route_line.npy, build/route_meta.json   written by tools/build_route.py
Outputs
  src/gen/scene_howard_dempster.cpp
  data/howard_dempster_buildings.csv   every building kept or dropped, with its confidence rating

The scene is meant to stand for about 1950. Roads: today's streets, less the
expressway. Buildings: today's footprints, kept only where the assessor's year built
is 1952 or earlier, or (year unknown) where the district was already built up.
"""
import os, json, math, csv, glob, zlib
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SECTION = 200.0
ROAD_REACH, BLD_REACH = 900.0, 420.0
CUTOFF_YEAR = 1952
BUILT_UP_BEFORE_S = 3300.0      # east of the North Shore Channel (Evanston, Chicago) the streets were built up by 1950
ROADS = {'primary': (0, 15), 'primary_link': (0, 9), 'trunk': (0, 15), 'secondary': (1, 13), 'secondary_link': (1, 8),
         'tertiary': (2, 11), 'tertiary_link': (2, 8), 'residential': (3, 9), 'unclassified': (3, 9), 'living_street': (3, 8)}
HOUSE, FLAT, APARTMENT, STORE, INDUSTRIAL, GARAGE, CIVIC = range(7)
TYPE_NAMES = ['house', 'flat', 'apartment', 'store', 'industrial', 'garage', 'civic']

meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
line = np.load(os.path.join(ROOT, 'build/route_line.npy'))           # x east, z south at each station
STEP = meta['step']; L = (len(line) - 1) * STEP
NSEC = int(L / SECTION) + 1
coslat = math.cos(math.radians(meta['lat0']))
def proj(lat, lon):
    return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
def unproj(x, z):
    return (meta['lat0'] + math.degrees(-z / meta['RM']), meta['lon0'] + math.degrees(x / (meta['RN'] * coslat)))
def locate(pts):
    """distance along the track and distance from it, for an array of (x, z)"""
    pts = np.asarray(pts, float).reshape(-1, 2)
    s = np.empty(len(pts)); d = np.empty(len(pts))
    for a in range(0, len(pts), 2000):
        q = pts[a:a + 2000]
        dd = ((q[:, None, :] - line[None, ::2, :]) ** 2).sum(-1)
        k = dd.argmin(1)
        s[a:a + 2000] = k * 2 * STEP; d[a:a + 2000] = np.sqrt(dd[np.arange(len(q)), k])
    return s, d
def sec_of(s): return int(min(max(s / SECTION, 0), NSEC - 1))

ways = {}; xnodes = {}
for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))):
    for e in json.load(open(f))['elements']:
        if e['type'] == 'way' and 'geometry' in e: ways[e['id']] = e
        elif e['type'] == 'node': xnodes[e['id']] = e
for w in ways.values():
    w['xz'] = np.array([proj(g['lat'], g['lon']) for g in w['geometry']])

# ---- roads ----
roads = []          # (section, kind, flags, width, points)
road_ways = []
for w in ways.values():
    t = w['tags']; hw = t.get('highway')
    if hw not in ROADS or t.get('area') == 'yes': continue
    s, d = locate(w['xz'])
    if d.min() > ROAD_REACH: continue
    kind, width = ROADS[hw]
    if t.get('oneway') == 'yes' and kind <= 1: width *= 0.6          # one carriageway of a divided road
    flags = 1 if t.get('bridge') not in (None, 'no') else 2 if t.get('tunnel') not in (None, 'no') else 0
    road_ways.append((w, kind, width))
    pts = w['xz']
    if flags == 1: pieces = [pts]                                      # a bridge stays in one piece
    else:
        pieces = []; cur = [pts[0]]; run = 0
        for a, b in zip(pts[:-1], pts[1:]):
            run += np.linalg.norm(b - a); cur.append(b)
            if run > 120: pieces.append(np.array(cur)); cur = [b]; run = 0
        if len(cur) > 1: pieces.append(np.array(cur))
    for p in pieces:
        ps, pd = locate(p.mean(0))
        if pd[0] > ROAD_REACH + 100: continue
        roads.append((sec_of(ps[0]), kind, flags, width, p))
roads.sort(key=lambda r: r[0])

# ---- grade crossings: where a road meets our track on the level ----
cross = []
for n in xnodes.values():
    x, z = proj(n['lat'], n['lon'])
    s, d = locate([(x, z)])
    if d[0] > 9: continue
    best = None
    for w, kind, width in road_ways:
        dd = np.linalg.norm(w['xz'] - np.array([x, z]), axis=1)
        k = int(dd.argmin())
        if dd[k] < 2.0 and (best is None or dd[k] < best[0]):
            a = w['xz'][max(k - 1, 0)]; b = w['xz'][min(k + 1, len(w['xz']) - 1)]
            u = (b - a) / np.linalg.norm(b - a)
            best = (dd[k], u, width, w['tags'].get('name', 'road'))
    if best is None: continue
    if any(abs(c[0] - s[0]) < 30 for c in cross): continue            # one per road, not one per track or carriageway
    cross.append((float(s[0]), best[1], best[2], best[3]))
cross.sort()
# a divided road is mapped as two carriageways: widen the crossing to span both
cross = [(s, u, max(w, 13.0) if w < 9.5 else w, name) for s, u, w, name in cross]

# ---- buildings ----
parcels = list(csv.DictReader(open(os.path.join(ROOT, 'build/scene/assessor_parcels.csv'))))
pxz = np.array([proj(float(p['lat']), float(p['lon'])) for p in parcels])

def simplify(p):
    out = [p[0]]
    for q in p[1:]:
        if np.linalg.norm(q - out[-1]) > 0.4: out.append(q)
    if len(out) > 2 and np.linalg.norm(out[0] - out[-1]) < 0.4: out.pop()
    changed = True
    while changed and len(out) > 4:                                     # drop corners that are nearly straight
        changed = False
        for i in range(len(out)):
            a, b, c = out[i - 1], out[i], out[(i + 1) % len(out)]
            area2 = abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]))
            if area2 < 0.5 * np.linalg.norm(c - a) or (len(out) > 40 and area2 < 2.0 * np.linalg.norm(c - a)):
                out.pop(i); changed = True; break
    return np.array(out)
def poly_area(p): return 0.5 * abs(np.dot(p[:, 0], np.roll(p[:, 1], -1)) - np.dot(p[:, 1], np.roll(p[:, 0], -1)))
def rectness(p):
    best = 1e30
    for i in range(len(p)):
        e = p[(i + 1) % len(p)] - p[i]; l = np.linalg.norm(e)
        if l < 0.5: continue
        e /= l; a = p @ e; b = p @ np.array([-e[1], e[0]])
        best = min(best, (a.max() - a.min()) * (b.max() - b.min()))
    return poly_area(p) / best

cands = []
for w in ways.values():
    t = w['tags']; bt = t.get('building')
    if not bt or bt in ('no', 'roof', 'construction') or len(w['xz']) < 4: continue
    if np.linalg.norm(w['xz'][0] - w['xz'][-1]) > 0.5: continue
    cands.append(w)
cen = np.array([w['xz'][:-1].mean(0) for w in cands])
bs, bd = locate(cen)
rows = []; blds = []
for w, c, s, d in zip(cands, cen, bs, bd):
    if d > BLD_REACH: continue
    t = w['tags']; bt = t['building']
    p = simplify(w['xz'][:-1])
    if len(p) < 3 or len(p) > 48: continue
    area = poly_area(p)
    if area < 14: continue
    k = int(((pxz - c) ** 2).sum(1).argmin()); pdist = float(np.linalg.norm(pxz[k] - c))
    par = parcels[k] if pdist < 32 else None
    year = int(par['year_built']) if par and par['year_built'] else 0
    cls = par['class'] if par else ''
    stories = par['type_or_stories'] if par else ''
    typeKnown = False; levels = 0
    garage = bt in ('garage', 'garages', 'shed', 'carport') or area < 55
    if garage: typ, levels, typeKnown = GARAGE, 1, True
    elif cls[:1] == '2' and cls not in ('299', '211', '212', '241'):
        typ, typeKnown = HOUSE, True
        levels = 1 if stories.startswith('1 ') else 2
        if cls in ('205', '206', '207', '208', '278'): levels = 2
    elif cls in ('211', '212'): typ, typeKnown = FLAT, True; levels = 3 if stories.startswith('3') else 2
    elif cls == '299' or cls[:1] == '3': typ, typeKnown = APARTMENT, True; levels = 3
    elif cls[:2] in ('59', '51', '52', '53') and cls != '593': typ, typeKnown = STORE, True; levels = 1 if area > 500 else 2
    elif cls in ('593',) or cls[:1] in ('6', '8') or cls[:2] in ('58',): typ, typeKnown = INDUSTRIAL, True; levels = 1
    elif cls == 'EX': typ, typeKnown = CIVIC, bt in ('school', 'church', 'civic', 'public', 'hospital', 'university'); levels = 2
    else:
        if bt in ('house', 'detached', 'semidetached_house', 'residential', 'terrace'): typ, levels = (HOUSE, 2) if area < 260 else (APARTMENT, 3)
        elif bt == 'apartments': typ, levels = APARTMENT, 3
        elif bt in ('retail', 'commercial', 'office'): typ, levels = STORE, 1 if area > 500 else 2
        elif bt in ('industrial', 'warehouse', 'manufacture'): typ, levels = INDUSTRIAL, 1
        elif bt in ('school', 'church', 'civic', 'public', 'hospital', 'university', 'college', 'chapel'): typ, levels = CIVIC, 2
        else: typ, levels = (HOUSE, 2) if area < 230 else (STORE, 1) if area < 900 else (INDUSTRIAL, 1)
    try: levels = max(1, min(12, int(float(t['building:levels'])))) if 'building:levels' in t and not garage else levels
    except ValueError: pass
    material = {'Frame': 1, 'Stucco': 2}.get(par['ext_wall'] if par else '', 0)
    if typ == GARAGE: material = 1
    rect = rectness(p)
    # confidence that this stands for a real building of about 1950 (5 is kept for hand-built models)
    if year and year <= CUTOFF_YEAR: conf = 4 if typeKnown and rect > 0.8 and typ in (HOUSE, FLAT, GARAGE) else 3
    elif year: conf = 0
    elif s < BUILT_UP_BEFORE_S: conf = 2 if typeKnown or bt != 'yes' else 1
    else: conf = 0
    lat, lon = unproj(c[0], c[1])
    rows.append((w['id'], '%.6f' % lat, '%.6f' % lon, year or '', cls, TYPE_NAMES[typ], levels, int(area), conf,
                 'kept' if conf else ('dropped: built %d' % year if year else 'dropped: no year, district not built up by 1950')))
    if conf: blds.append((sec_of(s), typ, levels, material, conf, year, zlib.crc32(str(w['id']).encode()) & 0xffff, p))
blds.sort(key=lambda b: b[0])

with open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'), 'w', newline='') as f:
    cw = csv.writer(f); cw.writerow(['osm_way', 'lat', 'lon', 'year_built', 'assessor_class', 'type', 'levels', 'area_m2', 'confidence', 'status'])
    cw.writerows(sorted(rows))

def index(items):
    off = [0] * (NSEC + 1)
    for it in items: off[it[0] + 1] += 1
    for i in range(NSEC): off[i + 1] += off[i]
    return off
with open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp'), 'w') as f:
    f.write('// GENERATED by tools/build_scene.py - do not edit.\n'
            '// Roads and footprints: (c) OpenStreetMap contributors, ODbL 1.0.\n'
            '// Years built and building classes: Cook County Assessor\'s Office open data.\n'
            '#include "../scene.h"\n\nstatic const float rpts[] = {\n')
    n = 0; recs = []
    for sec, kind, flags, width, p in roads:
        f.write(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in p) + ',\n'); recs.append((n, len(p), width, kind, flags)); n += len(p)
    f.write('};\nstatic const SceneRoad roads[] = {\n' + ''.join(' {%d,%d,%.1ff,%d,%d},\n' % r for r in recs) + '};\n')
    f.write('static const int roadSec[] = {' + ','.join(map(str, index(roads))) + '};\nstatic const float bpts[] = {\n')
    n = 0; recs = []
    for sec, typ, levels, material, conf, year, seed, p in blds:
        f.write(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in p) + ',\n'); recs.append((n, len(p), typ, levels, material, conf, year, seed)); n += len(p)
    f.write('};\nstatic const SceneBuilding blds[] = {\n' + ''.join(' {%d,%d,%d,%d,%d,%d,%d,%d},\n' % r for r in recs) + '};\n')
    f.write('static const int bldSec[] = {' + ','.join(map(str, index(blds))) + '};\nstatic const SceneCrossing crossings[] = {\n')
    for s, u, w, name in cross: f.write(' {%.1f, %.4ff, %.4ff, %.1ff, "%s"},\n' % (s, u[0], u[1], w, name.replace('"', '')))
    f.write('};\n\nextern const SceneData scene_howard_dempster = {\n  %d, roadSec, roads, rpts, bldSec, blds, bpts, %d, crossings\n};\n' % (NSEC, len(cross)))

import collections
print('roads: %d pieces, %.0f km' % (len(roads), sum(np.linalg.norm(np.diff(r[4], axis=0), axis=1).sum() for r in roads) / 1000))
print('crossings:', [(round(c[0]), c[3], c[2]) for c in cross])
print('buildings: %d considered, %d kept' % (len(rows), len(blds)))
print(' kept by type', collections.Counter(TYPE_NAMES[b[1]] for b in blds).most_common())
print(' kept by confidence', sorted(collections.Counter(b[4] for b in blds).items()))
print(' dropped', collections.Counter(r[9].split(':')[1].strip()[:5] for r in rows if r[8] == 0).most_common(3))
