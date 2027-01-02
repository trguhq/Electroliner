#!/usr/bin/env python3
"""Names for the picture: the landmarks of the research's lists (data/skyline.json, skyline_mke.json, prominent*.json,
demolished*.json), each with where it stands and how tall it is, for the boards Settings can show over them. Writes
src/gen/placards.cpp. A name is the one it bore about 1950, without what the lists add in brackets; one standing within
60 m of one already taken is the same building again.

After them, two more kinds of board from the map extracts the scene is built from (build/scene/osm_*.json, and
build/evanston's for the Evanston line; OpenStreetMap, the same ways tools/build_scene.py takes its parks, cemeteries
and water from): the named parks and cemeteries of some size by either line, one board each, and the named water (the
lake, the rivers where a line crosses or comes near them, the harbors, lagoons and larger ponds). One table serves both
lines, as the landmarks' does. The scene is neither read nor needed.

And the switch towers, each under its own name: the rows of src/gen/switch_towers.cpp (tools/build_switch_towers.py's
table from data/switch_towers*.json: the towers that are placed, each where it is drawn) and Tower 18, which has its own
model (TOWER18 in src/gen/junctions.cpp). Run this after tools/build_switch_towers.py when the towers' records change."""
import json, math, os, re, unicodedata
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
coslat = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
def short(name):
    n = unicodedata.normalize('NFKD', name).encode('ascii', 'ignore').decode()
    n = re.sub(r'\s*\([^)]*\)', '', n).replace('\u2019', "'").strip()
    n = re.sub(r'\s+', ' ', n)
    if len(n) > 34: n = re.sub(r'\bCompany\b', 'Co.', n)                  # "Hibbard, Spencer, Bartlett & Co."
    if len(n) > 34 and re.search(r', | - ', n):                        # "X, Loyola University", "X - Pump and Blower House": the first part
        first = re.split(r', | - ', n)[0]
        if len(first) >= 10: n = first
    if len(n) > 34 and ' and ' in n: n = n.split(' and ')[0]          # "X and Y": the first
    for a_, b_ in (('North Shore Line ', 'North Shore '), ('Chicago & North Western ', 'North Western ')):     # as people said it (cut, "shops" was lost
        if len(n) > 34: n = n.replace(a_, b_)                                                                # and the Harrison Street shops read as a station)
    if len(n) > 34 and re.match(r'.{8,}\bCo\. of ', n): n = n.split(' of ')[0].replace('Co.', 'Company')      # "Public Service Company of Northern Illinois": what comes before "of"
    if len(n) > 34:                                                    # still long: up to the last whole word that fits
        cut = n[:34].rsplit(' ', 1)[0]; n = re.sub(r'( (the|of|and|&))+$', '', cut.rstrip(',;:-'))
    return n
out = []
REACH = {}      # how far off a landmark's board is seen, where not by its height: one whose near form begins at a distance of its own ("near_m": tools/build_skyline.py) has its board with that form
for f in ('skyline.json', 'skyline_mke.json', 'prominent.json', 'prominent_north.json', 'prominent_wis.json', 'demolished.json', 'demolished_wis.json', 'water_towers.json'):
    for b in json.load(open(os.path.join(ROOT, 'data', f))):
        if b.get('lat') is None or b.get('lon') is None or not b.get('name'): continue
        x, z = proj(float(b['lat']), float(b['lon']))
        top = b.get('top_m') or b.get('height_m') or (float(b['height_ft_cited']) * 0.3048 if b.get('height_ft_cited') else None) or 15.0
        if any((x - o[1]) ** 2 + (z - o[2]) ** 2 < 60 ** 2 for o in out): continue
        out.append((short(b['name']), x, z, float(top), f))
        if b.get('near_m'): REACH[out[-1][:3]] = float(b['near_m'])
# the buildings that have a file each (data/kit, data/churches; tools/landmarks.py): one board each, but none on a part of another (a parish house)
# or on a station, whose board is the station's. In the Loop they stand closer together than the 60 m that tells the lists above apart
import sys; sys.path.insert(0, os.path.join(ROOT, 'tools'))
import landmarks
for b in landmarks.load(ROOT):
    if not b.get('own_file') or b.get('part_of') or b.get('station') or re.match(r'(Loft building|Loft|Works|Hall|Warehouse|Factory|Flats|Stores?|Garage|Vaulted garages), ', b['name']): continue      # (one known by its address alone has none)
    x, z = proj(float(b['lat']), float(b['lon']))
    if any((x - o[1]) ** 2 + (z - o[2]) ** 2 < 25 ** 2 for o in out): print('  (no board of its own, one stands by it: %s)' % b['name']); continue
    out.append((short(b['name']), x, z, float(b['top_m']), 'kit'))
# ---- parks and cemeteries, and water ----
import glob
import numpy as np
from scipy.spatial import cKDTree
LINES = [np.load(os.path.join(ROOT, 'build/route_line.npy'))]                    # x east, z south, every 5 m: the main line, and those that leave it (each the main line's as far as that)
_own = [n for n in ('evanston', 'ravenswood') if os.path.exists(os.path.join(ROOT, 'build/line_%s/route_line.npy' % n))]
LINES += [np.load(os.path.join(ROOT, 'build/line_%s/route_line.npy' % n)) for n in _own]
_trees = [cKDTree(l_) for l_ in LINES]
def off_line(pts):
    """metres from each point to the nearer line"""
    pts = np.asarray(pts, float).reshape(-1, 2)
    return np.min([t_.query(pts)[0] for t_ in _trees], axis=0)
def which_lines(pt, reach):
    return [bool(t_.query(pt)[0] <= reach) for t_ in _trees]
_files = [f for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))) + [f for n in _own for d in ('api/*.json', 'osm_*.json') for f in sorted(glob.glob(os.path.join(ROOT, 'build', n, d)))]
          if not re.search(r'_(buildings|roads|msbf|rail)\.json$', f)]       # (the buildings' and roads' files hold no parks or water worth a board, and are most of the bulk)
ways = {}
for f in _files:
    for e in json.load(open(f))['elements']:
        if e['type'] == 'way' and 'geometry' in e and e.get('tags', {}).get('name'): ways[e['id']] = e
def ring_of(w):
    p = np.array([proj(g_['lat'], g_['lon']) for g_ in w['geometry']])
    return p[:-1] if len(p) >= 4 and np.linalg.norm(p[0] - p[-1]) < 0.5 else None
def poly_area(p): return 0.5 * abs(np.dot(p[:, 0], np.roll(p[:, 1], 1)) - np.dot(p[:, 1], np.roll(p[:, 0], 1)))
def edge_dist(p, pts):
    """metres from each point to the outline p"""
    a = p; b = np.roll(p, -1, axis=0); d = np.full(len(pts), 1e18)
    for (ax, az), (bx, bz) in zip(a, b):
        ex, ez = bx - ax, bz - az; l2 = max(ex * ex + ez * ez, 1e-12)
        t = np.clip(((pts[:, 0] - ax) * ex + (pts[:, 1] - az) * ez) / l2, 0, 1)
        d = np.minimum(d, np.hypot(pts[:, 0] - ax - t * ex, pts[:, 1] - az - t * ez))
    return d
def inside(p, pts):
    out = np.zeros(len(pts), bool)
    for (x0, z0), (x1, z1) in zip(p, np.roll(p, -1, axis=0)):
        if z0 == z1: continue
        out ^= ((z0 > pts[:, 1]) != (z1 > pts[:, 1])) & (pts[:, 0] < x0 + (pts[:, 1] - z0) * (x1 - x0) / (z1 - z0))
    return out
def middle(p):
    """the point inside the outline furthest from its edge (the pole of inaccessibility, to a 40th of its extent)"""
    lo, hi = p.min(0), p.max(0); best = None
    for _ in range(2):
        gx, gz = np.meshgrid(np.linspace(lo[0], hi[0], 41), np.linspace(lo[1], hi[1], 41)); g = np.stack([gx.ravel(), gz.ravel()], axis=1)
        g = g[inside(p, g)]
        if not len(g): return p.mean(0)
        k = int(edge_dist(p, g).argmax()); best = g[k]; step = (hi - lo) / 40
        lo, hi = best - step, best + step
    return best
def dense(p, step=20.0):
    out = [p[:1]]
    for a, b in zip(p[:-1], p[1:]):
        n = max(1, int(math.ceil(np.linalg.norm(b - a) / step))); out.append(a + (b - a) * (np.arange(1, n + 1) / n)[:, None])
    return np.vstack(out)

# What today's map has that June 1950 did not, or under a name plainly of later years: left out. The parks the period
# photographs show were not there are those the scene leaves out too (data/parks_1950.json), by the map's own number. Of the
# rest, by name where the date is known, and by the sort of name where the name itself says it (memorial parks that are not
# cemeteries, community and school parks, numbered parks, complexes).
PARKS50 = {p_['id'] for p_ in json.load(open(os.path.join(ROOT, 'data/parks_1950.json')))['parks']}
AREAS_LATER = {'Millennium Park', 'Maggie Daley Park',                      # the Illinois Central's yard in 1950
               'Horner Park',                                              # open ground still in 1950
               'Lakeshore East Park', 'Polk Bros Park', 'Milton Lee Olive Park', 'Chicago Riverwalk', 'Peanut Park',       # yards, docks and the lake in 1950
               'Stateway Park', 'Robert Taylor Park', 'Lake Meadows Park', 'Dunbar Park', 'Metcalfe Park',                # the South Side's renewal projects of the 1950s and 1960s
               'Rory David Park', 'Danny Cunniff Park',                    # (ASSUMED later: memorials by their full names, in suburbs built up since 1950)
               'Kennedy Park', 'MacArthur Square', 'Former North Shore right-of-way', 'Butler Field', "South President's Court", "North President's Court"}       # (the last three are parts of Grant Park, which has its own board)
AREAS_LATER_SORT = re.compile(r'Memorial (Park|Pond)$|Community Park|School Park|Park No\.|AquaPark|Complex|Recreation Center|Historical Society|Nature Preserve|Sculpture|Vision Park|Prairie')
WATER_LATER = {'31st Street Harbor', 'DuSable Harbor',                      # of 2012 and 2000
               'North Lake', 'Great Basin', 'Japanese Garden Lake', 'South Lake', 'West Lake', 'East Lake', 'Prarie Lake', 'Southeast Pond', 'Spider Island Pond',       # the Chicago Botanic Garden's, dug from 1965
               'A. B. Dick Lake', 'Knauz Auto Park Pond', 'The Confluence', 'The Swimming Hole', 'intake spillway'}
WATER_SORT = re.compile(r'Fountain|Storage|Golf|Pool|Homeowners|Corridor|Detention|Retention')       # (the first four are the scene's own rule)
RENAME = {'Middle Fork North Branch Chicago River': 'Middle Fork, North Branch', 'Middle Fork of the North Branch of the Chicago River': 'Middle Fork, North Branch'}
def area_name(t):
    n = t.get('old_name') or t['name']                                  # the map's own earlier name where it gives one
    return short(RENAME.get(n, n))
def water_name(n):
    n = re.sub(r'^Skokie Lagoon #\d+$', 'Skokie Lagoons', n)            # the seven pools are one name
    n = re.sub(r' (North|South) Basin$', '', n)                          # Burnham Harbor's two basins likewise
    return short(RENAME.get(n, n))
def far_from_same(rows, name, x, z, apart):
    return all(r[0] != name or (r[1] - x) ** 2 + (r[2] - z) ** 2 >= apart ** 2 for r in rows)

# Parks and cemeteries: leisure=park and landuse=cemetery outlines with a name, at least AREA_MIN in extent, whose middle
# of mass lies within the 1,100 m in which the scene lays them out, and whose nearest edge is within 150 m of a line and
# 30 m more for each hectare (1 km at most): a small park shows only from beside it, a large cemetery from further off.
# The board stands 12 m over the point inside furthest from the edge; it is seen from further the larger the grounds.
AREA_MIN, AREA_TOP, SAME_APART = 20000.0, 12.0, 1600.0
PARK, WATER = 4, 8                                                      # the kinds, as the bits of sim_placards' mask (a landmark is 2)
parks = []; unchecked = []
def add_area(name, x, z, area, note):
    if not far_from_same(parks, name, x, z, SAME_APART): return
    d = float(off_line([[x, z]])[0])
    reach = min(max(600.0, 300 + 1.5 * math.sqrt(area), 1.3 * d + 200), 2200.0)
    parks.append((name, x, z, AREA_TOP, PARK, reach, note))
# the two great parks of the lake front are relations in the map, not in the extracts as outlines: by hand, Grant Park
# south of the Illinois Central's yard (data/grant_park_1950.json) and Lincoln Park at its old end and at Montrose
for nm_, la_, lo_, ar_ in (('Grant Park', 41.8722, -87.6192, 9.0e5), ('Lincoln Park', 41.9214, -87.6336, 2.0e6), ('Lincoln Park', 41.9630, -87.6400, 2.0e6)):
    add_area(nm_, *proj(la_, lo_), ar_, 'by hand')
_cand = []
for w in ways.values():
    t = w['tags']
    if not (t.get('landuse') == 'cemetery' or t.get('leisure') == 'park'): continue
    p = ring_of(w)
    if p is None or w['id'] in PARKS50 or t['name'] in AREAS_LATER or AREAS_LATER_SORT.search(t['name']): continue
    if (t.get('start_date') or '0')[:4].isdigit() and int((t.get('start_date') or '0')[:4]) > 1950: continue
    a = poly_area(p)
    if a < AREA_MIN or off_line([p.mean(0)])[0] > 1100: continue
    if off_line(dense(np.vstack([p, p[:1]]), 25.0)).min() > min(150 + 30 * a / 1e4, 1000.0): continue
    _cand.append((-a, w['id'], t, p))
for na_, id_, t, p in sorted(_cand, key=lambda c_: c_[:2]):               # the largest of a name first
    x, z = middle(p); n0 = len(parks)
    add_area(area_name(t), float(x), float(z), -na_, 'old_name' if t.get('old_name') else t.get('landuse') or t.get('leisure'))
    if len(parks) > n0 and t.get('landuse') != 'cemetery': unchecked.append(parks[-1][0] + (' (the map\'s old_name for %s)' % t['name'] if t.get('old_name') else ''))

# Water. The lake: no outline in the extracts (the simulator has it from the elevation data), so by hand, a point 400 m
# or more off the shore about every two and a half miles wherever a line runs within LAKE_REACH of it: the South Side
# and the lake front, the North Side to Howard Street, Evanston to Kenilworth, and Milwaukee. (The Skokie Valley line and
# the line through Waukegan, Kenosha and Racine run three to eight kilometres inland: no lake in view, no board.)
LAKE = [(41.8380, -87.5990), (41.8720, -87.5990), (41.9050, -87.6150), (41.9400, -87.6270), (41.9800, -87.6430), (42.0170, -87.6560),
        (42.0480, -87.6660), (42.0740, -87.6740), (42.0920, -87.7010), (43.0345, -87.8875)]
LAKE_REACH, WATER_TOP = 2700.0, 10.0
water = []
for la_, lo_ in LAKE:
    x, z = proj(la_, lo_); d = float(off_line([[x, z]])[0])
    if d <= LAKE_REACH: water.append(('Lake Michigan', x, z, WATER_TOP, WATER, min(d + 900, 3400.0), 'by hand'))
    else: print('  (a lake point %.0f m from the line: no board)' % d)
# Rivers and canals: the map's centre lines of a name (waterway=river or canal, and a stream the map calls a River: the
# Pike), followed every 20 m. One board where a line crosses the water or comes nearest it (within RIVER_NEAR), stood
# 80 m along the water from the crossing so that it is not over the track; then, for a river the line follows, another
# wherever the water is within RIVER_AGAIN of the track and a mile and a half from the last. None within 200 m of
# another water's board (the branches of the Chicago River meet at one point).
# And only where the scene draws the water (DRAWN: the outlines in src/gen/scene_*.cpp, within RIVER_WET of the board): the map has
# a stream's line where a river is a ditch, and the scene draws none there (the owner, 31 December 2026, of the Skokie River at
# 38.6 mi: "says skokie river by the tracks but there is no river"). So run this after the scene has been built.
RIVER_WET = 15.0
STREAMS = json.load(open(os.path.join(ROOT, 'data/streams_1950.json')))['streams']
def drawn_water():
    out = []
    for f in ['scene_howard_dempster'] + ['scene_' + n for n in _own]:
        s = open(os.path.join(ROOT, 'src/gen/%s.cpp' % f)).read(); part = lambda head: (lambda i: s[i:s.index('};', i)])(s.index(head) + len(head))
        a = np.array([float(v) for v in part('static const float apts[] = {').split(',') if v.strip()]); a = a[:len(a) // 2 * 2].reshape(-1, 2)
        for r in re.findall(r'\{(\d+),(\d+),(\d+),', part('static const SceneArea areas[] = {')):
            if r[2] == '2' and int(r[1]) > 2: out.append(a[int(r[0]):int(r[0]) + int(r[1])])
    for o in STREAMS:                                                   # (and the streams the simulator lays in channels of their own: src/streams.h)
        q = np.array(o['pts'], float); d = np.gradient(q[:, :2], axis=0); d /= np.maximum(np.hypot(*d.T), 1e-9)[:, None]; w = np.stack([-d[:, 1], d[:, 0]], axis=1) * q[:, 3:4] / 2
        out += [np.vstack([q[k:k + 21, :2] + w[k:k + 21], (q[k:k + 21, :2] - w[k:k + 21])[::-1]]) for k in range(0, len(q) - 1, 20)]
    return out
DRAWN = drawn_water(); _dlo, _dhi = np.array([p.min(0) for p in DRAWN]), np.array([p.max(0) for p in DRAWN])
def from_drawn(x, z):
    """how far a point lies from the nearest water the scene draws (0: in it)"""
    q = np.array([x, z]); best = 1e9
    for i in np.argsort(np.maximum(np.maximum(_dlo - q, q - _dhi), 0).max(1)):
        if np.maximum(np.maximum(_dlo[i] - q, q - _dhi[i]), 0).max() >= best: break
        a = DRAWN[i]; d = np.roll(a, -1, axis=0) - a; t = np.clip(((q - a) * d).sum(1) / np.maximum((d * d).sum(1), 1e-9), 0, 1); e = float(np.hypot(*(a + d * t[:, None] - q).T).min())
        b = np.roll(a, -1, axis=0); k = (a[:, 1] > z) != (b[:, 1] > z); x_ = np.where(k, (b[:, 0] - a[:, 0]) * (z - a[:, 1]) / np.where(b[:, 1] == a[:, 1], 1e-9, b[:, 1] - a[:, 1]) + a[:, 0], -1e18)
        if (k & (x < x_)).sum() % 2: return 0.0
        best = min(best, e)
    return best
RIVER_NEAR, RIVER_AGAIN, RIVER_APART = 600.0, 350.0, 2400.0
_rivers = {}
for w in ways.values():
    t = w['tags']; n = t['name']
    if t.get('waterway') not in ('river', 'canal') and not (t.get('waterway') == 'stream' and n.endswith(' River')): continue
    if n in WATER_LATER or len(w['geometry']) < 2: continue
    _rivers.setdefault(water_name(n), []).append(dense(np.array([proj(g_['lat'], g_['lon']) for g_ in w['geometry']])))
# (the streams by their own courses: tools/build_streams.py. The North Branch above its West Fork goes by the name the map has for it now)
_own_course = {}
for o in STREAMS:
    q = np.array(o['pts'], float)[:, :2]
    for up in (True, False):
        k = (q[:, 1] < -7547.0) == up
        if o['name'] and k.sum() > 1: _own_course.setdefault('Middle Fork, North Branch' if o['name'] == 'North Branch Chicago River' and up else o['name'], []).append(dense(q[k]))
# (beyond the ends of such a course the map's line stands for the river again: the Kinnickinnic, whose own begins 1.3 km west of our viaduct, had lost its board there)
for n, q in _own_course.items(): own = cKDTree(np.vstack(q)); _rivers[n] = [r for r in _rivers.get(n, []) if n == 'North Branch Chicago River'] + [b for r in _rivers.get(n, []) if n != 'North Branch Chicago River' for b in [r[own.query(r)[0] > 500]] if len(b) > 1] + q
for n in sorted(_rivers):
    pts = np.vstack(_rivers[n]); d = off_line(pts)
    score = np.where(d >= 80, d, 160 - d); order = np.argsort(score, kind='stable')
    n0 = len(water)
    for k in order:
        if d[k] > (RIVER_NEAR if len(water) == n0 else RIVER_AGAIN): break
        if far_from_same(water, n, pts[k][0], pts[k][1], RIVER_APART) and all((r[1] - pts[k][0]) ** 2 + (r[2] - pts[k][1]) ** 2 >= 200 ** 2 for r in water) and from_drawn(*pts[k]) <= RIVER_WET:
            water.append((n, float(pts[k][0]), float(pts[k][1]), WATER_TOP, WATER, max(900.0, 1.3 * d[k] + 300), 'waterway'))
# Harbors, lagoons, lakes and ponds: natural=water outlines with a name that the scene would fill (its own rule: a
# harbor, lake or lagoon by its tag or name, or more than 3 ha), not a river's (the centre lines have those), of at
# least 3 ha (1.5 ha a harbor or lagoon), the nearest edge within 300 m and 80 m more for each hectare (1.5 km at most).
# And Graceland Cemetery's Lake Willowmere, under a hectare, which the scene lays by hand.
WATER_ALSO = {'Lake Willowmere'}
# (A lake dug since 1950 has no board either: Oakwood Lake at Caledonia, 80.5 mi, kept its when its water went (the owner, 2 January 2027: "there's a marker for oakwood lake but i dont see a lake").)
DUG_SINCE = [np.array(r_['ring'], float) for r_ in json.load(open(os.path.join(ROOT, 'data/streams_1950.json')))['not_in_1950']]
_cand = []
for w in ways.values():
    t = w['tags']; n = t['name']
    if t.get('natural') != 'water' or n in WATER_LATER or WATER_SORT.search(n): continue
    p = ring_of(w)
    if p is None or t.get('water') in ('river', 'canal', 'stream') and not re.search(r'Harbor|Lagoon', n) or water_name(n) in _rivers: continue
    a = poly_area(p); soft = t.get('water') in ('harbour', 'lagoon') or re.search(r'Harbor|Lagoon', n)
    big = t.get('water') in ('harbour', 'lake', 'lagoon', 'oxbow') or re.search(r'Harbor|Lagoon|Slough', n) or a > 30000
    dmin = off_line(dense(np.vstack([p, p[:1]]), 25.0)).min()
    if n not in WATER_ALSO and (not big or dmin > min(300 + 80 * a / 1e4, 1500.0) or a < (15000 if soft else 30000)): continue
    if any(inside(r_, np.array([middle(p)], float))[0] for r_ in DUG_SINCE): print('  (%s is younger than 1950: no board)' % n); continue
    _cand.append((-a, w['id'], n, p))
for na_, id_, n, p in sorted(_cand, key=lambda c_: c_[:2]):
    x, z = middle(p); nm_ = water_name(n)
    if not far_from_same(water, nm_, x, z, SAME_APART): continue
    d = float(off_line([[x, z]])[0])
    water.append((nm_, float(x), float(z), WATER_TOP, WATER, min(max(700.0, 400 + 1.5 * math.sqrt(-na_), 1.3 * d + 200), 2200.0), 'outline'))

# ---- switch towers ----
# One board over each tower that has a name of its own ("Tower 18", "Clark Junction tower", "Howard Tower"; one a record
# called only by what it is would have none), its foot 2 m over the roof: the row's rail level, its lower floor against
# the rail, its eaves and its roof's rise. Seen from 600 m, as the smallest landmark is. Their `top` is a level in the
# world, not a height over the ground: most stand on the 'L' structure, whose height the ground's does not give.
TOWER = 16; TOWER_REACH = 600.0; TOWER_OVER = 2.0
GENERIC_TOWER = re.compile(r'^(an? |the )?(switch|signal|interlocking|junction)? ?(tower|cabin|box)$|unnamed|unknown', re.I)
towers = []
_num = r'(-?[\d.]+(?:e-?\d+)?)f?'
_src = open(os.path.join(ROOT, 'src/gen/switch_towers.cpp')).read()
_row = re.compile(r'\{"((?:[^"\\]|\\.)*)", ' + ', '.join([_num] * 5) + r', \{(-?\d+), (-?\d+)\},\s*(\d+), ' + ', '.join([_num] * 4) + r', \{[^}]*\}, ' + ', '.join([_num] * 4) + r',\s*(\d+), \d+, \d+, \d+, ' + ', '.join([_num] * 2))
for m in _row.finditer(_src):
    name = m.group(1).replace('\\"', '"'); x, z, rail = (float(m.group(k)) for k in (2, 3, 4)); sec = (int(m.group(7)), int(m.group(8)))
    floor, we, ws = float(m.group(10)), float(m.group(12)), float(m.group(13)); eaves = float(m.group(17)); roof = int(m.group(18)); pitch, over = float(m.group(19)), float(m.group(20))
    if sec[0] < 0 and sec[1] < 0: continue                                # out of both lines' reach: not drawn
    if floor < -900: floor = 0.3                                          # (on the ground with no floor level given: just over it)
    rise = 0.0 if roof == 2 else pitch * (min(we, ws) / 2 + over)        # a flat roof none; a hip's, a gable's or (at most) a shed's
    towers.append((name, x, z, rail + floor + eaves + rise + TOWER_OVER, 'its record'))
_j = re.search(r'TOWER18\[6\] = \{' + ', '.join([_num] * 5), open(os.path.join(ROOT, 'src/gen/junctions.cpp')).read())
if _j:      # Tower 18's own model (src/tower18.cpp): its middle 0.25 m east and 0.5 m south of its point, eaves 5.55 m over the planks, a hip of 1.7 m
    _x, _z, _lv, _ex, _ez = (float(v) for v in _j.groups())
    towers.append(('Tower 18', _x + 0.25 * _ex - 0.5 * _ez, _z + 0.25 * _ez + 0.5 * _ex, _lv + 5.55 + 1.7 + TOWER_OVER, 'its own model'))
else: print('  (TOWER18 not found in src/gen/junctions.cpp: no board for Tower 18)')
_plain = [t for t in towers if GENERIC_TOWER.search(short(t[0]))]
towers = [(short(n), x, z, lv, TOWER, TOWER_REACH, src_) for n, x, z, lv, src_ in towers if not GENERIC_TOWER.search(short(n))]
# a landmark's board that names the same tower (within 60 m of it, and a tower by its name) gives way to the tower's
_same = [o for o in out if re.search(r'\btower\b', o[0], re.I) and not re.search(r'water', o[0], re.I) and any((o[1] - t[1]) ** 2 + (o[2] - t[2]) ** 2 < 60 ** 2 for t in towers)]
out = [o for o in out if o not in _same]

esc = lambda s: s.replace('\\', '\\\\').replace('"', '\\"')
with open(os.path.join(ROOT, 'src/gen/placards.cpp'), 'w') as fo:
    fo.write('// Generated by tools/build_placards.py from the research\'s lists of landmarks, and the parks, cemeteries and water of the\n// map extracts. Do not edit.\n#include "../placards.h"\n')
    fo.write('extern const Placard PLACARDS[] = {\n' + ''.join('  {"%s", %.1ff, %.1ff, %.1ff, 2, %d},\n' % (esc(n), x, z, t, round(REACH.get((n, x, z), 0))) for n, x, z, t, _ in out)
             + ''.join('  {"%s", %.1ff, %.1ff, %.1ff, %d, %d},\n' % (esc(n), x, z, t, k, round(r)) for n, x, z, t, k, r, _ in parks + water + towers)
             + '  {"", 0, 0, 0, 0, 0}\n};\nextern const int NPLACARDS = %d;\n' % (len(out) + len(parks) + len(water) + len(towers)))
print('%d landmarks named; the longest name %d letters' % (len(out), max(len(o[0]) for o in out)))
for o in out[:6] + out[-4:]: print('  %-36s %7.0f %8.0f  %5.1f m  (%s)' % o)
def _s(x, z): d_, i_ = _trees[0].query([x, z]); return i_ * 5.0 / 1609.344
for title, rows in (('parks and cemeteries', parks), ('waters', water), ('switch towers', towers)):
    on = [sum(1 for r in rows if which_lines(r[1:3], r[5])[k]) for k in range(len(LINES))]
    print('%d %s named; within reach of the main line %d%s; the longest name %d letters' % (len(rows), title, on[0], ', of the Evanston line %d' % on[1] if len(on) > 1 else '', max(len(r[0]) for r in rows)))
    if os.environ.get('LIST'):
        for r in sorted(rows, key=lambda r: _s(r[1], r[2])): print('  %-36s mile %5.1f  %5.0f m off  seen from %4.0f m  (%s)' % (r[0], _s(r[1], r[2]), off_line([r[1:3]])[0], r[5], r[6]) + ('  level %.1f' % r[3] if r[4] == TOWER else ''))
if os.environ.get('LIST'):
    print('park names not checked for 1950: ' + '; '.join(sorted(set(unchecked))))
    print('waters other than the lake with no water drawn within 60 m of their board: ' + ('; '.join('%s (%.0f m)' % (r[0], from_drawn(r[1], r[2])) for r in water if r[6] != 'by hand' and from_drawn(r[1], r[2]) > 60) or 'none'))
    print('ponds and lakes not checked for 1950: ' + '; '.join(sorted(set(r[0] for r in water if r[6] == 'outline' and not re.search(r'Harbor|Lagoons', r[0])))))
    _lm = {o[0].lower() for o in out}
    print('names a landmark already bears: ' + ('; '.join(sorted(set(r[0] for r in parks + water if r[0].lower() in _lm))) or 'none'))
for t in _plain: print('  (%s: no name of its own, no board)' % t[0])
for o in _same: print('  (the landmark board "%s" gives way to the switch tower\'s)' % o[0])
