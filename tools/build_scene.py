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
import os, sys, json, math, csv, glob, zlib
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SECTION = 200.0
ROAD_REACH, BLD_REACH = 1000.0, 840.0   # how far from the track streets and buildings are taken
# The Lake Street 'L' runs straight on west from Tower 18, in full view down its length from a train
# coming round the Loop (6.38 mi), and its trains run out along it: a strip either side of it is
# taken as far as its track is drawn and a little beyond, whatever its distance from our line.
VIEW_STRIPS = [((41.88568, -87.6340), (41.88568, -87.6565), 210.0),
               ((41.87750, -87.6340), (41.87750, -87.6480), 210.0)]      # and along the Metropolitan main line (tools/old_l.py), which left the Loop at Wells and Van Buren      # (lat, lon) from, to; metres either side
# The Menomonee valley west of the Sixth Street viaduct, Milwaukee, is seen from end to end from a train on the viaduct: what the photograph of 1951 shows there (data/valley_1951.json) is set
# as far as this strip goes, and of today's map only what has a year of record
VALLEY_STRIP = ((43.0300, -87.9185), (43.0300, -87.9335), 700.0)
BLD_REACH_CITY = 520.0           # in the city the blocks beside the 'L' hide much of what lies behind them
CUTOFF_YEAR = 1952
BUILT_UP_BEFORE_HOWARD = 3300.0  # east of the North Shore Channel (Evanston, Chicago) the streets were built up by 1950
ROADS = {'primary': (0, 15), 'primary_link': (0, 9), 'trunk': (0, 15), 'secondary': (1, 13), 'secondary_link': (1, 8),
         'tertiary': (2, 11), 'tertiary_link': (2, 8), 'residential': (3, 9), 'unclassified': (3, 9), 'living_street': (3, 8)}
NOT_IN_1950 = {'Searle Parkway',      # today's street, across the railroad: no such crossing on the CERA track map. (The street of 1950, which ended short of the railroad, is in data/found_1950.json: a street laid from that file is let by, _found_streets below.)
               'Bobby E. Thompson Expressway', 'Amstutz Expressway', 'Edens Spur',      # expressways of the 1960s and after, one of them laid on the old roadbed itself
               'North-South Freeway', 'East-West Freeway', 'Airport Spur', 'West Air Cargo Way', 'Lake Parkway', 'Airport Freeway',
               'West Ryan Road',
               'West Freshwater Way'}      # (Milwaukee's harbour district, laid out since 2000)      # (the relocated WI 100 on its overpass: Ryan Road of 1950 is today's East Ryan Road, crossed on the level)      # Milwaukee: all after 1950
from ways_not_in_1950 import WAYS_NOT_IN_1950, NOT_BRIDGES_IN_1950, as_in_1950      # single ways of later years, by id (tools/ways_not_in_1950.py)
HOUSE, FLAT, APARTMENT, STORE, INDUSTRIAL, GARAGE, CIVIC = range(7)
TYPE_NAMES = ['house', 'flat', 'apartment', 'store', 'industrial', 'garage', 'civic']

# The main line, or (LINE=evanston ...) a line that leaves it, as tools/build_line.py lays it: the main line to SPLIT,
# its own track beyond. For such a line this writes the whole of its scene but the bulk of the main line's sections
# before SPLIT, which the simulator takes from the main line's own scene (src/line.cpp).
LINE = os.environ.get('LINE', '')
LDIR = os.path.join(ROOT, 'build', 'line_' + LINE) if LINE else os.path.join(ROOT, 'build')
meta = json.load(open(os.path.join(LDIR, 'route_meta.json')))
line = np.load(os.path.join(LDIR, 'route_line.npy'))           # x east, z south at each station
# Milwaukee: the private right-of-way from South 5th to South 6th Street was re-laid on its own line (tools/build_route.py),
# up to 7 m from where it lay. The scene is still placed about the line as it lay before (data/mke_diagonal_placement.json:
# those 109 stations), so that nothing placed by its distance from the line, or by the one stream of random numbers that
# every tree and grave marker draws on, moves anywhere else; the two blocks themselves are then put right by hand, about
# the line as it is (LINE_TRUE), at the end ("Milwaukee: the right-of-way from 5th Street to 6th Street", below).
LINE_TRUE = line
_mkd = os.path.join(ROOT, 'data/mke_diagonal_placement.json'); MKE_FIX = False
if not LINE and os.path.exists(_mkd):
    _pl = json.load(open(_mkd)); _plq = np.array(_pl['points'], float); _plk = int(_pl['k0']); MKE_FIX = True
    if _plk + len(_plq) <= len(line) and np.abs(line[_plk] - _plq[0]).max() < 0.02 and np.abs(line[_plk + len(_plq) - 1] - _plq[-1]).max() < 0.02:
        if np.abs(line[_plk:_plk + len(_plq)] - _plq).max() > 0.5: line = line.copy(); line[_plk:_plk + len(_plq)] = _plq
    else:
        # (the line's stations no longer stand where they did, as after a change to the line south of Milwaukee: the two blocks
        # are still put right, found by where they are, but the scene is placed about the line as it now lies)
        _plk = int(np.argmin(np.linalg.norm(line - _plq[0], axis=1)))
        print('WARNING: data/mke_diagonal_placement.json does not fit the line any more (station %d is %.1f m from its first point): the scene is placed about the line as it lies, and trees and other things placed by chance will differ from the last build' % (_plk, float(np.linalg.norm(line[_plk] - _plq[0]))))
SPLIT = float(meta.get('s0', 1e18))                           # beyond it nothing placed by the main line's own distances applies
LINE_REACH = float(meta.get('reach', 650.0))                    # how far out buildings are taken along the line's own part: the half width of its strip (tools/build_line.py, REACH)
LINE_ROADS = LINE_REACH + float(meta.get('streets_past', 350.0))  # and streets
def road_reach(s_): return np.where(np.asarray(s_) >= SPLIT, LINE_ROADS, ROAD_REACH)
STEP = meta['step']; L = (len(line) - 1) * STEP
NSEC = int(L / SECTION) + 1
HOWARD = meta['howard']                 # distances along the Skokie Valley line are counted from here
YELLOW_END = HOWARD + 7875.0            # where today's line ends, at Dempster Street: beyond it the track is gone
BUILT_UP_BEFORE_S = HOWARD + BUILT_UP_BEFORE_HOWARD
NORTH_S0 = YELLOW_END + 2300.0         # about Old Orchard Road: beyond it the line to the state line
tracks = np.load(os.path.join(LDIR, 'route_tracks.npy'))      # per station: three other tracks (1000 = none), the southbound line
tleft = np.minimum(tracks[:, 3], np.where(tracks[:, :3] < 900, tracks[:, :3], 0).min(1))
tan_ = np.gradient(line, axis=0); tan_ /= np.linalg.norm(tan_, axis=1)[:, None]
def on_railway(pts, margin):
    """is each (x, z) within margin of the tracks: between the leftmost track and ours"""
    pts = np.asarray(pts, float).reshape(-1, 2)
    s, d = locate(pts)
    k = np.clip((s / STEP).astype(int), 0, len(line) - 1)
    rel = pts - line[k]
    lat = rel[:, 0] * -tan_[k, 1] + rel[:, 1] * tan_[k, 0]             # to the right of the track (x east, z south)
    return (lat > tleft[k] - margin) & (lat < margin) & (np.abs(rel[:, 0] * tan_[k, 0] + rel[:, 1] * tan_[k, 1]) < 12)
class Near:
    """how close is the nearest of a set of points (a k-d tree; "cell" is only the reach the callers care about)"""
    def __init__(self, pts, cell):
        from scipy.spatial import cKDTree as _T
        self.c = cell; self.pts = np.asarray(pts, float).reshape(-1, 2); self.t = _T(self.pts) if len(self.pts) else None
    def dist(self, q):
        q = np.asarray(q, float).reshape(-1, 2)
        if self.t is None or not len(q): return np.full(len(q), 1e9)
        d, _ = self.t.query(q)
        return np.where(np.isfinite(d), d, 1e9)
coslat = math.cos(math.radians(meta['lat0']))
def proj(lat, lon):
    return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
def unproj(x, z):
    return (meta['lat0'] + math.degrees(-z / meta['RM']), meta['lon0'] + math.degrees(x / (meta['RN'] * coslat)))
# The city beyond the two bends of the 'L' at North Avenue and at Halsted Street: two tongues of ground that the driver looks out over, taken whatever their distance from our line, for streets,
# waters, open land, buildings and trees alike (tools/view_ground.py has the one rule and says how they were found; in_strip, below, asks it). What stands there beyond the reach the buildings have
# everywhere else (far_ground, below) goes by the same rules as the rest and is set apart at the end into a file of its own (tools/far_city.py, src/gen/far_city.cpp).
import view_ground, far_city
# And the city along the Ravenswood 'L' (in_raven; the owner's outline of 31 December 2026), out to Kimball Avenue: on the main line it is taken as the ground beyond the bends is; the Ravenswood's own scene has
# what lies within its own reach by the same rules, from the same files.
_nowhere = lambda pts: np.zeros(len(np.asarray(pts, float).reshape(-1, 2)), bool)
in_wedge = view_ground.tester(proj) if not LINE else _nowhere
in_bends = view_ground.tester(proj, 'bends') if not LINE else _nowhere; in_raven = view_ground.tester(proj, 'ravenswood') if LINE in ('', 'ravenswood') else _nowhere
GRANT_PARK = json.load(open(os.path.join(ROOT, 'data/grant_park_1950.json')))
VIADUCT_2002 = np.array(proj(43.02700, -87.91775))      # the roundabout at the south end of today's Sixth Street Viaduct
YARD_BOX = GRANT_PARK['yard_box']; YARD_STREETS = GRANT_PARK['streets_1950_in_yard']
# the ground of Grant Park in 1950 as traced from the 1938 air photograph (data/grantpark.json):
# lawns and elm groves become park; the lake east of the 1950 shore and Burnham Harbor become water
GP_GROUNDS = json.load(open(os.path.join(ROOT, 'data/grantpark.json')))['grounds'] + GRANT_PARK['grounds']      # (the yard, the lot and what lies north to the river: tools/ic_yard.py)
GP_SHORE = [g_ for g_ in GP_GROUNDS if g_['kind'] == 'shore' and ('Lake Michigan' in g_['name'] or 'Harbor' in g_['name'])]
# where Grant Park was open ground in 1950: its ball fields, plazas, the fountain's table, the rail
# cut and yard, the parking lot (no scattered trees there), and its elm groves (set close)
GP_OPEN_XZ = [np.array([proj(a_, b_) for a_, b_ in g_['poly']]) for g_ in GP_GROUNDS if g_['kind'] in ('plaza', 'rail_yard') or (g_['kind'] == 'lawn' and any(k_ in g_['name'] for k_ in ('Field', 'fields', 'tennis')))]
# the rail yards west of State about Roosevelt Road in 1950 (data/yards_1950.json)
YARDS50 = json.load(open(os.path.join(ROOT, 'data/yards_1950.json')))
YARDS50_XZ = [np.array([proj(a_, b_) for a_, b_ in y_['poly']]) for y_ in YARDS50['yards']]
# the 'L''s Wilson Avenue yard in June 1950 (data/wilson_yard_1950.json, tools/wilson_yard.py): its ground as the other yards' (cinders,
# no trees, no undated buildings)
_WY_XZ = np.array([proj(a_, b_) for a_, b_ in json.load(open(os.path.join(ROOT, 'data/wilson_yard_1950.json')))['ground']['poly']])
YARDS50_XZ.append(_WY_XZ)
# the North Shore's freight yards of June 1950 (tools/freight_tracks.py: each place's file may give its 'ground'): the same
import freight_tracks as _ft
for _fpl in _ft.places(ROOT):
    if _fpl.get("ground", {}).get("poly"): YARDS50_XZ.append(np.array([proj(a_, b_) for a_, b_ in _fpl["ground"]["poly"]]))
# Howard yard in June 1950 (data/howard_yard_1950.json, tools/howard_yard.py): the same
_hwy = os.path.join(ROOT, 'data/howard_yard_1950.json')
if os.path.exists(_hwy) and json.load(open(_hwy)).get('ground', {}).get('poly'): YARDS50_XZ.append(np.array([proj(a_, b_) for a_, b_ in json.load(open(_hwy))['ground']['poly']]))
# a line that has a record of its own (data/<line>_1950.json: the Ravenswood's stations and terminal): the yard at its end the same, and the shop its tracks run into, set as the yards' freight houses are
_lrf = os.path.join(ROOT, 'data/%s_1950.json' % LINE); LREC = json.load(open(_lrf)) if LINE and os.path.exists(_lrf) else {}
if 'terminal' in LREC:
    YARDS50_XZ.append(np.array([proj(a_, b_) for a_, b_ in LREC['terminal']['yard']['ground']])); (_sa, _so), (_sb, _sp) = LREC['terminal']['shop']['corners']
    YARDS50['sheds'] = YARDS50['sheds'] + [{'poly': [[_sa, _so], [_sa, _sp], [_sb, _sp], [_sb, _so]], 'what': 'the shop of the yard at the end of the line'}]
GP_GROVES_XZ = [np.array([proj(a_, b_) for a_, b_ in g_['poly']]) for g_ in GP_GROUNDS if g_['kind'] == 'trees']
def locate(pts):
    """distance along the track and distance from it, for an array of (x, z). Round the Loop the
    southbound line (down Wells and along Van Buren) counts as track too: what is near it is placed
    by its own distance along (which runs on the same count as ours), so it loads with the Loop"""
    pts = np.asarray(pts, float).reshape(-1, 2)
    if not len(pts): return np.empty(0), np.empty(0)
    d, k = _line_tree.query(pts)
    s_ = k * 2 * STEP
    if _alt_tree is not None:
        da, ka = _alt_tree.query(pts)
        nearer = da < d
        s_ = np.where(nearer, _ALT_S0 + ka * (_ALT_S1 - _ALT_S0) / max(len(_ALT) - 1, 1), s_); d = np.where(nearer, da, d)
    return s_, d
from scipy.spatial import cKDTree
_line_tree = cKDTree(line[::2])
# the southbound line round the Loop, as the route builder wrote it (x, z pairs from s = ALT_S0 to ALT_S1)
import re as _re
_rsrc = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
_m = _re.search(r'static const float alt\[\] = \{([^}]*)\}', _rsrc)
_mn = _re.search(r'(\d+), ([\d.]+), ([\d.]+), alt', _rsrc)
_alt_tree = None
if _m and _mn:
    _v = np.array([float(x_.strip().rstrip('f')) for x_ in _m.group(1).split(',') if x_.strip()])
    _per = len(_v) // int(_mn.group(1))
    _ALT = _v.reshape(-1, _per)[:, [0, _per - 1]] if _per == 2 else _v.reshape(-1, _per)[:, [0, 2]]
    _ALT_S0, _ALT_S1 = float(_mn.group(2)), float(_mn.group(3))
    _alt_tree = cKDTree(_ALT)
    print('southbound Loop line: %d points, s %.0f to %.0f' % (len(_ALT), _ALT_S0, _ALT_S1))
def sec_of(s): return int(min(max(s / SECTION, 0), NSEC - 1))

ways = {}; xnodes = {}
_raven_f = [] if LINE else sorted(glob.glob(os.path.join(ROOT, 'build/ravenswood/osm_*.json')))      # (the map west of the main line's own extracts: what these have already stays as they have it)
for f in [f_ for f_ in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))) if not (LINE and '_west_' in f_)] + (sorted(glob.glob(os.path.join(ROOT, 'build', LINE, 'api', '*.json'))) + sorted(glob.glob(os.path.join(ROOT, 'build', LINE, 'osm_*.json'))) if LINE else _raven_f):
    for e in json.load(open(f))['elements']:
        if f in _raven_f and e['id'] in (ways if e['type'] == 'way' else xnodes): continue
        if e['type'] == 'way' and 'geometry' in e:
            ways[e['id']] = e
            if e['id'] in NOT_BRIDGES_IN_1950: e['tags'] = {k_: v_ for k_, v_ in e.get('tags', {}).items() if k_ not in ('bridge', 'layer', 'bridge:structure', 'tunnel')}      # (nor in an underpass: Lake Cook Road under the railroads, 29.94 mi)
        elif e['type'] == 'node': xnodes[e['id']] = e
for w in ways.values():
    as_in_1950(w); w['xz'] = np.array([proj(g['lat'], g['lon']) for g in w['geometry']])
# ---- the parks that came after 1950 (data/parks_1950.json) ----
# Parks of today's map that the air photographs of 1938, 1946 and 1951 show were not there. Such a park gives the scene
# nothing: no lawn or trees, no walks, ball fields or buildings of its own, and no name board (tools/build_placards.py). What
# the photographs show in its place, traced by eye, is in the same file: the streets the park closed, which go into the map
# here with today's ways and are then treated as they are, and the buildings and yards that stood there (below).
PARKS50 = json.load(open(os.path.join(ROOT, 'data/parks_1950.json')))
# (and with them the streets read off the photographs that the map has lost altogether: old US 41 at Northfield; data/found_1950.json, tools/found_buildings.py)
_fnd = os.path.join(ROOT, 'data/found_1950.json'); FOUND = json.load(open(_fnd)) if os.path.exists(_fnd) else {'places': []}
# (and those that ran otherwise in the districts gone over building by building: beside the 'L', and in the Menomonee valley, Milwaukee; tools/districts_1950.py. Their
# buildings are read further on. Their waters, between dock walls, are put into the map here as outlines, and the map's middle lines of the same waters cut back)
import districts_1950
L50 = districts_1950.load(ROOT)
for i_, w_ in enumerate(L50['water']):
    ways[-(700000 + i_)] = {'type': 'way', 'id': -(700000 + i_), 'tags': {'natural': 'water', 'water': 'canal', 'name': w_['what']}, 'geometry': [{'lat': a_, 'lon': b_} for a_, b_ in w_['poly'] + w_['poly'][:1]]}
    ways[-(700000 + i_)]['xz'] = np.array([proj(a_, b_) for a_, b_ in w_['poly'] + w_['poly'][:1]])
for i_, n_, r_ in districts_1950.dry(ways, L50['water']): print("the map's middle line of %s (%d) gives way to the outlines of 1951: %s left of it" % (n_ or 'a canal', i_, ' and '.join('%d points' % k_ for k_ in r_) or 'nothing'))
for w in ways.values():
    if len(w['xz']) != len(w['geometry']) or w['id'] < -8 * 10 ** 11: w['xz'] = np.array([proj(g['lat'], g['lon']) for g in w['geometry']])
FOUND['places'] = FOUND['places'] + [{'photograph': g_.get('photograph', 'cook1938'), 'buildings': [g_['record']]} for g_ in L50['glass']]      # (florists' glasshouses)
for w_ in L50['bridged']:                                          # (a street over a water that today is filled there)
    if w_['way'] in ways: ways[w_['way']]['tags'] = dict(ways[w_['way']]['tags'], bridge='yes')
_n_parkst = len(PARKS50['streets']); PARKS50['streets'] = PARKS50['streets'] + FOUND.get('streets', []) + L50['streets']; PARKS50['ways_out'] = PARKS50['ways_out'] + FOUND.get('ways_out', []) + [w_['way'] for w_ in L50['streets_out']]; PARKS50['clear'] = PARKS50['clear'] + [q_['pts'] for q_ in FOUND.get('clear', [])]
_P50_IDS = {p_['id'] for p_ in PARKS50['parks']}
_P50_XZ = [w['xz'] for w in ways.values() if w['id'] in _P50_IDS]
for i_ in PARKS50['ways_out'] + GRANT_PARK['ways_out']: ways.pop(i_, None)          # a street of today's that a restored one takes the place of
def _in_polys(polys_, pts):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    for q_ in polys_:
        lo_, hi_ = q_.min(0), q_.max(0); m_ = ~out & (pts >= lo_).all(1) & (pts <= hi_).all(1)
        if not m_.any(): continue
        out[m_] |= inside(q_, pts[m_])
    return out
def in_lost_park(pts): return _in_polys(_P50_XZ, pts)
_p50_streets = []          # the restored streets, as ways of the map
_found_streets = set()     # ... those of data/found_1950.json and of the districts (tools/districts_1950.py)
for i_, st_ in enumerate(PARKS50['streets'] + GRANT_PARK['streets']):      # (and those over the Illinois Central's yard, tools/ic_yard.py)
    w = {'type': 'way', 'id': -(500000 + i_), 'tags': {'highway': st_['class'], **({'name': st_['name']} if st_['name'] else {})}, 'geometry': [{'lat': a_, 'lon': b_} for a_, b_ in st_['pts']]}
    w['xz'] = np.array([proj(a_, b_) for a_, b_ in st_['pts']])
    if _n_parkst <= i_ < len(PARKS50['streets']):                    # (read off the photograph with the street: how wide it was, and where it went over water)
        if st_.get('width'): w['tags']['width_1950'] = st_['width']
        if st_.get('bridge'): w['tags']['bridge'] = 'yes'
        _found_streets.add(id(w))
    if i_ >= len(PARKS50['streets']):
        w['tags'].update({k_: v_ for k_, v_ in (('bridge', 'yes' if st_.get('bridge') else None), ('oneway', 'yes' if st_.get('oneway') else None), ('width_1950', st_.get('width'))) if v_})
        for e_ in (0, -1):                                          # an end within half a metre of a corner of the map's is that corner
            c_ = min((v_['xz'][np.hypot(*(v_['xz'] - w['xz'][e_]).T).argmin()] for v_ in ways.values() if v_['tags'].get('highway') in ROADS and len(v_['xz']) > 1 and np.abs(v_['xz'][0] - w['xz'][e_]).max() < 900), key=lambda q_: np.hypot(*(q_ - w['xz'][e_])), default=None)
            if c_ is not None and np.hypot(*(c_ - w['xz'][e_])) < 0.5: w['xz'][e_] = c_
    if LINE and not any(np.abs(v_['xz'][0] - w['xz'][0]).max() < 400 for v_ in ways.values() if v_['tags'].get('highway') in ROADS): continue      # (a line's own map holds only the country about it)
    _p50_streets.append(w)
if _p50_streets:
    # Where one ends on a street between two of that street's own points, a point is put into it there, so that the two
    # share a corner as streets of the map do.
    _hw = [w for w in ways.values() if w['tags'].get('highway') in ROADS and len(w['xz']) >= 2] + _p50_streets      # (one restored street may end on another)
    _pt = cKDTree(np.vstack([w['xz'] for w in _hw]))
    _sa = np.vstack([w['xz'][:-1] for w in _hw]); _sb = np.vstack([w['xz'][1:] for w in _hw]); _sw = np.concatenate([np.full(len(w['xz']) - 1, k_) for k_, w in enumerate(_hw)]); _si = np.concatenate([np.arange(len(w['xz']) - 1) for w in _hw])
    _ins = {}
    for n_, w in enumerate(_p50_streets):
        for e_ in (0, -1):
            q_ = w['xz'][e_]
            if len(_pt.query_ball_point(q_, 0.05)) > 1: continue                 # it shares a point already
            d_ = _sb - _sa; t_ = np.clip(((q_ - _sa) * d_).sum(1) / np.maximum((d_ ** 2).sum(1), 1e-9), 0, 1); f_ = _sa + d_ * t_[:, None]; k_ = int((np.hypot(*(f_ - q_).T) + 1e9 * (_sw == len(_hw) - len(_p50_streets) + n_)).argmin())
            if np.linalg.norm(f_[k_] - q_) > 8.0: print('a restored street ends at nothing: %s, %.0f m off' % (w['tags'].get('name', '?'), np.linalg.norm(f_[k_] - q_))); continue
            w['xz'][e_] = f_[k_]; _ins.setdefault(int(_sw[k_]), []).append((int(_si[k_]), float(t_[k_]), f_[k_]))
    for k_, v_ in _ins.items():
        x_ = [tuple(r_) for r_ in _hw[k_]['xz']]
        for i_, _, f_ in sorted(v_, key=lambda r_: (r_[0], r_[1]), reverse=True): x_.insert(i_ + 1, tuple(f_))
        _hw[k_]['xz'] = np.array(x_)
    # ... and where one crosses another street on the level between their points, a corner the two share, as where today's streets cross
    _own = {id(w) for w in _p50_streets[:len(PARKS50['streets'])]}; _ncross = 0; _flat = [w for w in _hw if w['tags'].get('bridge') in (None, 'no') and w['tags'].get('tunnel') in (None, 'no')]; _put = {}
    _flo, _fhi = (np.array([f_(w['xz'], axis=0) for w in _flat]) for f_ in (np.min, np.max))
    for w in _flat:
        if id(w) not in _own: continue
        a_ = w['xz']; lo_, hi_ = a_.min(0) - 1, a_.max(0) + 1
        for v in (_flat[k_] for k_ in np.nonzero((_fhi >= lo_).all(1) & (_flo <= hi_).all(1))[0]):
            b_ = v['xz']
            if v is w or (id(v) in _own and v['id'] > w['id']): continue
            for i_ in range(len(a_) - 1):
                p_, r_ = a_[i_], a_[i_ + 1] - a_[i_]; q_, s_ = b_[:-1], np.diff(b_, axis=0); x_ = r_[0] * s_[:, 1] - r_[1] * s_[:, 0]
                with np.errstate(divide='ignore', invalid='ignore'): t_ = ((q_ - p_)[:, 0] * s_[:, 1] - (q_ - p_)[:, 1] * s_[:, 0]) / x_; u_ = ((q_ - p_)[:, 0] * r_[1] - (q_ - p_)[:, 1] * r_[0]) / x_
                for j_ in np.nonzero(np.isfinite(t_) & np.isfinite(u_) & (t_ >= 0) & (t_ <= 1) & (u_ >= 0) & (u_ <= 1))[0]:
                    c_ = p_ + r_ * t_[j_]; near_ = [k_[np.hypot(*(k_ - c_).T).argmin()] for k_ in (a_, b_)]; d_ = [np.hypot(*(n_ - c_)) for n_ in near_]
                    if np.hypot(*(near_[0] - near_[1])) < 0.05 and max(d_) < 3: continue                      # they share a corner there already
                    c_ = near_[0] if d_[0] < 1.0 else near_[1] if d_[1] < 1.0 else c_; _ncross += 1
                    if d_[0] >= 1.0: _put.setdefault(id(w), (w, []))[1].append((i_, float(t_[j_]), c_))
                    if d_[1] >= 1.0: _put.setdefault(id(v), (v, []))[1].append((int(j_), float(u_[j_]), c_))
    for w, l_ in _put.values():
        x_ = [tuple(r_) for r_ in w['xz']]
        for i_, _, c_ in sorted(l_, key=lambda r_: (r_[0], r_[1]), reverse=True): x_.insert(i_ + 1, tuple(c_))
        w['xz'] = np.array(x_)
    print('restored streets: %d crossings with other streets given a corner the two share' % _ncross)
    for w in _p50_streets: ways[w['id']] = w
    print('streets that parks of after 1950 closed, restored: %d, %.0f m in all; joined to %d streets between their points' % (len(_p50_streets), sum(np.linalg.norm(np.diff(w['xz'], axis=0), axis=1).sum() for w in _p50_streets), len(_ins)))

import time as _time
_t0 = _time.time()
def _stage(name):
    global _t0
    print('[%6.1f s] %s' % (_time.time() - _t0, name), file=sys.stderr, flush=True); _t0 = _time.time()
# ---- cemeteries and parks ----
# Open land with its own look: no generic buildings (a cemetery's mausoleums and chapels are
# not houses), trees scattered through it, and its own ground colour. From today's map; that
# each was there in 1950 is ASSUMED, except those the period photographs show were not (data/parks_1950.json, above).
# Buildings known to be later than 1950 that no record dates (a university's own, not on the assessor's roll) and that the
# rules below would keep: Loyola's Mertz Hall (a residence hall of 1968, taken for a roof of the 1938 photograph) and its
# Quinlan Life Sciences Center (2012), both on the campus by the 'L' that the Loyola landmarks now model as it stood.
BUILDINGS_NOT_IN_1950 = {'Mertz Hall': 1968, 'Quinlan Life Sciences Center': 2012,
                         "St. Peter's Church": 1953}      # (110 West Madison Street, in the Loop: the one outline of that name in the extracts; its lot is free again now that the One LaSalle Street Building's record is turned the right way)
areas = []          # (kind 0 cemetery / 1 park, points)
def poly_area_(p): return 0.5 * abs(np.dot(p[:, 0], np.roll(p[:, 1], 1)) - np.dot(p[:, 1], np.roll(p[:, 0], 1)))
def inside(poly, pts):
    pts = np.asarray(pts, float).reshape(-1, 2); a = np.asarray(poly, float); b = np.roll(a, -1, axis=0); k_ = a[:, 1] != b[:, 1]; a, b = a[k_], b[k_]
    if len(a) * len(pts) < 200000:                                   # (all the walls and all the points at once, as long as that is a small table)
        z_, x0_, z0_, x1_, z1_ = pts[None, :, 1], a[:, :1], a[:, 1:], b[:, :1], b[:, 1:]
        return np.logical_xor.reduce(((z0_ > z_) != (z1_ > z_)) & (pts[None, :, 0] < x0_ + (z_ - z0_) * (x1_ - x0_) / (z1_ - z0_)), axis=0)
    o_ = np.argsort(pts[:, 1], kind='stable'); x_, z_ = pts[o_, 0], pts[o_, 1]; in_ = np.zeros(len(pts), bool); out = np.zeros(len(pts), bool)      # (else the points in the order of their z: each wall is asked about those beside it only)
    i0_, i1_ = np.searchsorted(z_, np.minimum(a[:, 1], b[:, 1]), 'left'), np.searchsorted(z_, np.maximum(a[:, 1], b[:, 1]), 'left')
    for k_ in np.nonzero(i1_ > i0_)[0]:
        i_, j_ = i0_[k_], i1_[k_]; (x0, z0), (x1, z1) = a[k_], b[k_]; in_[i_:j_] ^= x_[i_:j_] < x0 + (z_[i_:j_] - z0) * (x1 - x0) / (z1 - z0)
    out[o_] = in_; return out
# The lake's edge of June 1950 from Hollywood Avenue to the fill at Foster Avenue (src/shore1950.h; the simulator lays the
# beach and the lake of 1950 there, src/route.cpp): east of the edge of the land of 1950 lay the beach and the lake, filled
# for Lake Shore Drive from 1951. Nothing of today's that stands there goes into the scene: its roads and paths (the Drive,
# its ramps, Bryn Mawr Avenue east of Sheridan Road, the Lakefront Trail), buildings, trees, lots and fields.
def _shore50_poly():
    src_ = open(os.path.join(ROOT, 'src/shore1950.h')).read()
    num_ = lambda n_: float(_re.search(r'\b%s = (-?[\d.]+)' % n_, src_).group(1))
    tab_ = src_[src_.index('SHORE50[][3] = {'):]; tab_ = tab_[:tab_.index('};')]
    rows_ = [tuple(float(v_) for v_ in m_.groups()) for m_ in _re.finditer(r'\{(-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\}', tab_)]
    c_, s_ = num_('SHORE50_COS'), num_('SHORE50_SIN'); v0_, v1_ = num_('SHORE50_V0'), num_('SHORE50_V1'); east_ = num_('SHORE50_EAST')
    fv_, fu_, fk_ = num_('SHORE50_FILL_V'), num_('SHORE50_FILL_U'), num_('SHORE50_FILL_K')
    o_ = np.array(proj(41.979, -87.6544))          # the frame's origin, the Edgewater Beach Hotel's record point (data/demolished.json)
    land_ = [(r_[1], r_[0]) for r_ in rows_ if v0_ <= r_[0] <= v1_]
    uv_ = land_ + [(fu_ - fk_ * (v1_ - fv_), v1_), (fu_, fv_), (east_, fv_), (east_, v0_)]
    return np.array([[o_[0] + u_ * c_ + v_ * s_, o_[1] - u_ * s_ + v_ * c_] for u_, v_ in uv_])
SHORE50_XZ = _shore50_poly()
_s50_lo, _s50_hi = SHORE50_XZ.min(0), SHORE50_XZ.max(0)
def on_shore50(pts):
    """is each (x, z) on the beach or the lake of 1950 from Hollywood Avenue to Foster Avenue (land made since 1950)"""
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    sel_ = (pts[:, 0] >= _s50_lo[0]) & (pts[:, 0] <= _s50_hi[0]) & (pts[:, 1] >= _s50_lo[1]) & (pts[:, 1] <= _s50_hi[1])
    if sel_.any(): out[sel_] = inside(SHORE50_XZ, pts[sel_])
    return out
_P50_VIEW = []      # the outlines of the parks left out, as they would have been taken: buildings are still shown beyond them (open_spans, below)
for w in ways.values():
    t = w['tags']
    kind = 0 if t.get('landuse') == 'cemetery' else 1 if t.get('leisure') == 'park' else None
    if kind is None or len(w['xz']) < 4: continue
    p = w['xz'][:-1] if np.linalg.norm(w['xz'][0] - w['xz'][-1]) < 0.5 else w['xz']
    if poly_area_(p) < 4000 or locate(p.mean(0))[1][0] > 1100 and not in_wedge(p.mean(0))[0] and not in_raven(p).any(): continue      # (one that reaches into the ground along the Ravenswood counts there though its middle lies outside)
    if len(p) > 40: p = p[::max(1, len(p) // 40)]
    if w['id'] in _P50_IDS and w['id'] not in PARKS50['lawns']: _P50_VIEW.append((kind, p))
    else: areas.append((kind, p))
# Grant Park about 1950 (data/grant_park_1950.json, from tools/build_grant_park.py): today's
# outline cut at Monroe Street, north of which lay the Illinois Central yard, and the lawns
# between Randolph and Monroe from a 1938 air photograph.
GP_SPARSE = set()      # Grant Park's lawns and fields: open ground in 1950, with few trees but its groves and rows (set below)
for g_ in GP_GROUNDS:
    if g_['kind'] == 'lawn': q_ = np.array([proj(a_, b_) for a_, b_ in g_['poly']]); areas.append((1, q_)); GP_SPARSE.add(id(q_))
# the Illinois Central's yard and cut, the parking lot and the paved plazas: cinders and paving,
# put first so that they win over any park outline beneath them
for g_ in GP_GROUNDS:
    if g_['kind'] in ('rail_yard', 'plaza'): areas.insert(0, (3, np.array([proj(a_, b_) for a_, b_ in g_['poly']])))
for q_ in YARDS50_XZ: areas.insert(0, (3, q_))
for y_ in PARKS50['yards']:                                       # and the carhouse yard and the playground where parks came later
    q_ = np.array([proj(a_, b_) for a_, b_ in y_])
    if locate(q_.mean(0))[1][0] < 1100: areas.insert(0, (3, q_))
for y_ in L50['paved']:                                           # and the paved and cindered yards read off the photographs with the districts' buildings
    q_ = np.array([proj(a_, b_) for a_, b_ in y_['poly']])
    if not LINE and in_wedge(q_.mean(0))[0] or locate(q_.mean(0))[1][0] < 1100: areas.insert(0, (3, q_))
for y_ in PARKS50['fields']:                                      # and a ball ground
    q_ = np.array([proj(a_, b_) for a_, b_ in y_])
    if locate(q_.mean(0))[1][0] < 1100: areas.insert(0, (4, q_))
for ring_ in GRANT_PARK['parks']:
    p = np.array([proj(a_, b_) for a_, b_ in ring_])
    if len(p) > 60: p = p[::max(1, len(p) // 60)]
    areas.append((1, p)); GP_SPARSE.add(id(p))
GRANT_PARK_BOX = (41.8650, -87.62385, 41.8890, -87.6120)      # south, west, north, east: Michigan Avenue's east side to the lake
# Lake Willowmere in Graceland Cemetery is not in the map extract: an oval about where it lies,
# in the north-east of the grounds. ASSUMED place and size (from general descriptions).
for kind, p in list(areas):
    lat_, lon_ = unproj(*p.mean(0))
    if kind == 0 and poly_area_(p) > 3e5 and abs(lat_ - 41.958) < 0.004 and abs(lon_ + 87.663) < 0.006:
        c_ = np.array(proj(41.9602, -87.6607)); a_ = np.linspace(0, 2 * math.pi, 15)[:-1]
        areas.append((2, np.stack([c_[0] + 70 * np.cos(a_), c_[1] + 42 * np.sin(a_)], axis=1)))
def in_area(pts, kinds=(0, 1)):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    for k, p in areas:
        if k not in kinds: continue
        lo_, hi_ = p.min(0), p.max(0)                                   # only the points inside its bounding box need the full test
        m_ = (pts[:, 0] >= lo_[0]) & (pts[:, 0] <= hi_[0]) & (pts[:, 1] >= lo_[1]) & (pts[:, 1] <= hi_[1])
        if m_.any(): out[m_] |= inside(p, pts[m_])
    return out

# ---- roads ----
def _dense(q, step=4.0):
    out = [q[0]]
    for a_, b_ in zip(q[:-1], q[1:]):
        n_ = max(1, int(np.linalg.norm(b_ - a_) / step))
        for k_ in range(1, n_ + 1): out.append(a_ + (b_ - a_) * k_ / n_)
    return np.array(out)
def _join_bridges(bw):
    """bridge ways that meet end to end, joined: ({id(way): the points of the whole bridge it is drawn as}, the ids of the ways drawn with another)"""
    pts_of = {}; absorbed = set()
    if not bw: return pts_of, absorbed
    _ends = np.array([q for w in bw for q in (w['xz'][0], w['xz'][-1])])
    _par = list(range(len(bw)))
    def _find(i):
        while _par[i] != i: _par[i] = _par[_par[i]]; i = _par[i]
        return i
    for a_, b_ in cKDTree(_ends).query_pairs(1.5):
        if a_ // 2 != b_ // 2 and ROADS[bw[a_ // 2]['tags']['highway']][0] == ROADS[bw[b_ // 2]['tags']['highway']][0]: _par[_find(a_ // 2)] = _find(b_ // 2)
    _groups = {}
    for i in range(len(bw)): _groups.setdefault(_find(i), []).append(i)
    for g_ in _groups.values():
        if len(g_) < 2: continue
        pool = {i: bw[i]['xz'] for i in g_}; grew = True
        while grew:
            grew = False
            for a_ in list(pool):
                if a_ not in pool: continue
                for b_ in list(pool):
                    if b_ == a_ or b_ not in pool: continue
                    pa, pb = pool[a_], pool[b_]
                    if np.linalg.norm(pa[-1] - pb[0]) < 1.5: pool[a_] = np.vstack([pa, pb[1:]])
                    elif np.linalg.norm(pa[-1] - pb[-1]) < 1.5: pool[a_] = np.vstack([pa, pb[::-1][1:]])
                    elif np.linalg.norm(pa[0] - pb[-1]) < 1.5: pool[a_] = np.vstack([pb, pa[1:]])
                    elif np.linalg.norm(pa[0] - pb[0]) < 1.5: pool[a_] = np.vstack([pb[::-1], pa[1:]])
                    else: continue
                    del pool[b_]; absorbed.add(id(bw[b_])); grew = True
        for i, q in pool.items(): pts_of[id(bw[i])] = q
    return pts_of, absorbed
# ---- road bridges over water: each deck as the street on its banks ----
# (docs/DATA.md, "Road bridges over water: two carriageways cross as two decks")
# Today's map draws a bridge way by way, and the way it draws one does not always agree with the street on either bank: the
# LaSalle Street bridge is one two-way way between forks, with the street two one-way carriageways on both banks, and was
# drawn as a single 13 m deck with the carriageways pinched onto it; the Kinzie Street bridge is the other way about. Put
# right here, before the roads are made, for the bridges over water (a river, a canal, or a water body of 1,500 m2 or more)
# that are not our own line's:
#  1. A main street closed for rebuilding today (highway=construction with construction=primary, trunk, secondary or
#     tertiary: the Lake Street, Chicago Avenue and Cortland Street bridges, Halsted Street at Chicago Avenue) is a street
#     of its class: it was there in 1950, and without it the street stopped at both banks. ASSUMED: as today's map draws
#     what is being built, but where that is a structure over land (the viaducts on which Halsted Street and Chicago
#     Avenue meet: two decks crossing on one structure, which the scene's bridges, each level between its own two ends,
#     cannot be) the street is laid on the ground. (A residential street under construction is a new one and stays out.)
#  2. A bridge that was not there (BRIDGES_NOT_IN_1950) is left out, its approach viaducts with it.
#  3. A deck under another (the lower level of the Michigan Avenue bridge: layer 1 beneath layer 2) is left out: the scene
#     has one level, and the two were drawn in one plane, each with its parapets through the other's roadway.
#  4. A two-way bridge whose street forks into two one-way carriageways within 60 m of both its ends crosses as two decks,
#     each a carriageway wide, straight from where the carriageways run parallel on one bank to where they do on the other.
#  5. Two one-way decks side by side whose legs join into one two-way street within 45 m of both ends cross as one deck of
#     the street's own width, on the line midway between them.
#  6. (further on, when the bridge pieces have been joined) Two one-way decks that would overlap, the street two
#     carriageways on its banks as well (18th Street: 4.8 m apart, each drawn 7.8 m wide), are drawn as one deck as wide
#     as the pair: each had its parapets standing in the other's roadway.
#  7. (further on still, where a street is carried on through a bridge of ours that has none) A deck over water is not
#     the street carried on: Central Street's, Evanston, ran on over the land to the 'L''s bridge and through it.
# 4 and 5 are for main streets only (primary, secondary): a lesser street's pieces off the bridge are what the street trees
# are set along, by one stream of random numbers for the whole scene, and must stay as they are (none is in the data).
# Whatever is changed here is noted (_road_was, _road_new), so that the things placed by chance further on (trees clear of
# intersections, parking lots clear of roads) are decided as before and then cleared off the new roadways afterwards:
# no tree and no parking lot anywhere else moves. (The lamps along the street pieces after the first changed one do, and
# each piece's shade of grey: the simulator sets them from a piece's number in the list, as after any change to the roads.)
_MAIN_ROADS = ('primary', 'trunk', 'secondary', 'tertiary')
if not LINE: far_city.streets_on_the_ground(ways, ROADS, in_wedge, lambda q_: locate(q_)[1], ROAD_REACH)      # (beyond the two bends of the 'L': what is a bridge there today and not over water crosses the expressway of 1960)
far_city.over_freeways(ways, ROADS, lambda w_: (w_['tags'].get('name') not in NOT_IN_1950 or id(w_) in _found_streets) and w_.get('id') not in WAYS_NOT_IN_1950, line)      # (and everywhere else what is a bridge over such a freeway alone: 2 January 2027)
_BRIDGE_RULES = os.environ.get('BRIDGES_AS_MAPPED') != '1'      # (for checking, tools/check_road_bridges.py: BRIDGES_AS_MAPPED=1 leaves every bridge as today's map draws it, as before these rules)
# (the bridges joined as today's map has them, before anything here is changed: what was drawn of a way that is left out)
_bw0 = [w for w in ways.values() if w['tags'].get('highway') in ROADS and w['tags'].get('bridge') not in (None, 'no') and len(w['xz']) >= 2 and w['tags'].get('name') not in NOT_IN_1950]
_bridge_pts0, _absorbed0 = _join_bridges(_bw0)
BRIDGES_NOT_IN_1950 = {'North Columbus Drive': 1982}      # the Columbus Drive bridge and its approach viaducts
_restored = {}          # id(way): way, the streets of rule 1 (the references are held, so no id is used twice)
_bridge_gone = {}       # id(way): way, not drawn and without traffic
_bridge_w = {}          # id(way): the width its deck is drawn (rule 6)
_road_was = []          # (points, width, kind, flags, name): the pieces of the ways moved or left out here, as they were drawn before (noted where the roads are made)
_road_new = {}          # id(way): way, every way restored, moved or made here
_bridge_done = set()    # id(way): a deck already set by rule 4 or 5
_bridge_notes = []
def _is_bridge(w): return w['tags'].get('bridge') not in (None, 'no')
def _one_way(w): return w['tags'].get('oneway') == 'yes'
def _rk(q): return (round(float(q[0]), 1), round(float(q[1]), 1))
def _unit(v):
    l_ = float(np.linalg.norm(v)); return v / l_ if l_ > 1e-9 else np.array([1.0, 0.0])
def _plen(p): return float(np.linalg.norm(np.diff(p, axis=0), axis=1).sum())
def _drawn_width(w):
    k_, wd_ = ROADS[w['tags']['highway']]
    return wd_ * 0.6 if _one_way(w) and k_ <= 1 else wd_
for w in (ways.values() if _BRIDGE_RULES else ()):                      # 1
    t = w['tags']
    if t.get('highway') == 'construction' and t.get('construction') in _MAIN_ROADS and len(w['xz']) >= 2:
        w['tags'] = dict(t, highway=t['construction']); _restored[id(w)] = w; _road_new[id(w)] = w
_rdw = [w for w in ways.values() if w['tags'].get('highway') in ROADS and not w['tags']['highway'].endswith('_link') and w['tags'].get('area') != 'yes'
        and len(w['xz']) >= 2 and (w['tags'].get('name') not in NOT_IN_1950 or id(w) in _found_streets) and w.get('id') not in WAYS_NOT_IN_1950]
_at = {}                # each node of the streets: the ways there, and which of their points it is
for w in _rdw:
    for k_, q_ in enumerate(w['xz']): _at.setdefault(_rk(q_), []).append((w, k_))
_bwb = [(r_.min(0), r_.max(0), r_) for r_ in (w['xz'][:-1] for w in ways.values() if w['tags'].get('natural') == 'water' and len(w['xz']) >= 4
                                                and np.linalg.norm(w['xz'][0] - w['xz'][-1]) < 0.5) if poly_area_(r_) >= 1500]
_bwl = [_dense(w['xz']) for w in ways.values() if w['tags'].get('waterway') in ('river', 'canal') and len(w['xz']) >= 2]
_bwt = cKDTree(np.vstack(_bwl)) if _bwl else None
def _over_water(p):
    q = _dense(p, 2.0)
    if _bwt is not None and (_bwt.query(q)[0] < 14.0).any(): return True
    lo, hi = q.min(0), q.max(0)
    return any(lo_[0] <= hi[0] and hi_[0] >= lo[0] and lo_[1] <= hi[1] and hi_[1] >= lo[1] and inside(r_, q).any() for lo_, hi_, r_ in _bwb)
_n_ground = 0
for w in _restored.values():                                            # (1: on the ground where it is not over water)
    if _is_bridge(w) and not _over_water(w['xz']): w['tags'] = dict(w['tags'], bridge='no'); _n_ground += 1
_no_ghost = set()
def _leave_out(w, why):
    """the way is not drawn and carries no traffic. (What of it was drawn before is noted where the roads are made, below:
    it goes through the same tests there as it did.)"""
    if id(w) in _bridge_gone: return
    _bridge_gone[id(w)] = w
    if id(w) in _road_new: _no_ghost.add(id(w)); _road_new.pop(id(w), None)      # (moved first: as it was is already noted)
_ghosts = []; _ghost_of = {}
def _as_it_was(w):
    """the way as it is now goes through the roads' tests below as a way that is left out, so that what was drawn of it
    before it is changed is noted"""
    g_ = {'type': 'way', 'id': w['id'], 'tags': dict(w['tags']), 'geometry': [], 'xz': w['xz']}
    _ghosts.append(g_); _ghost_of[id(g_)] = id(w); _bridge_gone[id(g_)] = g_
def _move(w, pts):
    """the way's points are changed"""
    if id(w) not in _road_new: _as_it_was(w)
    w['xz'] = np.asarray(pts, float); _road_new[id(w)] = w
for w in (_rdw if _BRIDGE_RULES else ()):                               # 2
    if _is_bridge(w) and w['tags'].get('name') in BRIDGES_NOT_IN_1950: _leave_out(w, 'later')
_n_later = len(_bridge_gone)
# the bridges over water, but for those over or under our own line (the Wells Street bridge under the 'L'; a street's bridge
# over the track, which has rules of its own)
_wbr = [w for w in (_rdw if _BRIDGE_RULES else ()) if _is_bridge(w) and id(w) not in _bridge_gone and _over_water(w['xz']) and locate(_dense(w['xz'], 4.0))[1].min() >= 30.0]
def _layer(w):
    try: return float(w['tags'].get('layer', 0))
    except ValueError: return 0.0
_n_lower = 0
for w in _wbr:                                                          # 3
    q = _dense(w['xz'], 3.0)
    for v in _wbr:
        if v is w or _layer(v) <= _layer(w) or id(v) in _bridge_gone: continue
        if (cKDTree(_dense(v['xz'], 1.5)).query(q)[0] < 4.0).mean() > 0.8:
            _leave_out(w, 'lower'); _n_lower += 1
            _bridge_notes.append('%s: the deck under %s left out (layer %s under %s)' % (w['tags'].get('name'), v['tags'].get('name'), w['tags'].get('layer'), v['tags'].get('layer')))
            break
_wbr = [w for w in _wbr if id(w) not in _bridge_gone]
def _others(node, but):
    """the ways at a node other than those given: (way, its points running away from the node)"""
    out = []
    for w, k_ in _at.get(node, ()):
        if any(w is b_ for b_ in but) or id(w) in _bridge_gone: continue
        if k_ == 0: out.append((w, w['xz']))
        elif k_ == len(w['xz']) - 1: out.append((w, w['xz'][::-1]))
        else: out.append((w, None))                                    # it passes through the node
    return out
def _same_class(a, b): return ROADS[a['tags']['highway']][0] == ROADS[b['tags']['highway']][0]
def _deck_chain(w, want):
    """the bridge ways that carry w on end to end (those for which want() holds): the ways in order, and their points as one line"""
    ws = [w]; pts = w['xz']
    for end in (1, 0):
        while True:
            node = _rk(pts[-1] if end else pts[0]); d_ = _unit(pts[-1] - pts[-2]) if end else _unit(pts[0] - pts[1])
            nx = [(v, p) for v, p in _others(node, ws) if p is not None and _is_bridge(v) and want(v) and _same_class(v, w) and _unit(p[1] - p[0]) @ d_ > 0.7]
            if len(nx) != 1: break
            v, p = nx[0]
            if end: ws.append(v); pts = np.vstack([pts, p[1:]])
            else: ws.insert(0, v); pts = np.vstack([p[::-1][:-1], pts])
    return ws, pts
def _straight(pts, tol=2.0):
    u_ = _unit(pts[-1] - pts[0]); return float(np.abs((pts - pts[0]) @ np.array([-u_[1], u_[0]])).max()) <= tol
def _reindex():
    _at.clear()
    for w in _rdw:
        if id(w) in _bridge_gone: continue
        for k_, q_ in enumerate(w['xz']): _at.setdefault(_rk(q_), []).append((w, k_))
def _fork_out(w0, node, d_out, ws_done):
    """from a two-way bridge's end outwards along the two-way street to where it forks into two one-way carriageways:
    (the two-way ways passed, the fork's node, [(leg way, its points from the fork outwards)] x 2, the cross streets' ways
    at the fork), or None"""
    stubs = []; run = 0.0; cur = node; but = list(ws_done)
    while run <= 60.0:
        oth = _others(cur, but + stubs)
        legs = [(v, p) for v, p in oth if p is not None and _one_way(v) and not _is_bridge(v) and _same_class(v, w0) and _unit(p[1] - p[0]) @ d_out > 0.5]
        rest = [(v, p) for v, p in oth if not any(v is l_[0] for l_ in legs)]
        # (a street crossing at the fork itself, as Upper Wacker Drive's north roadway does LaSalle Street's, is no hindrance)
        if len(legs) == 2 and all(p is None or abs(_unit(p[1] - p[0]) @ d_out) < 0.5 for v, p in rest): return stubs, cur, legs, [v for v, p in rest]
        on = [(v, p) for v, p in oth if p is not None and not _one_way(v) and not _is_bridge(v) and _same_class(v, w0) and _unit(p[1] - p[0]) @ d_out > 0.7]
        if len(on) != 1 or len(oth) != 1: return None                  # a cross street, a street passing through, or the street's end
        v, p = on[0]
        if any(len(_others(_rk(q_), [v])) for q_ in p[1:-1]): return None      # another street meets it on the way
        stubs.append(v); run += _plen(p); cur = _rk(p[-1]); d_out = _unit(p[-1] - p[-2])
    return None
def _leg_parallel(p, u_out):
    """along a leg from the fork outwards: the first point from which it runs the bridge's way (within 10 degrees), no further
    than 45 m out and no further than the first point where another street meets it; its index, or None"""
    run = 0.0
    for k_ in range(1, len(p)):
        run += float(np.linalg.norm(p[k_] - p[k_ - 1]))
        if run > 45.0: return None
        if k_ == len(p) - 1 or _unit(p[k_ + 1] - p[k_]) @ u_out > 0.985 or len(_at.get(_rk(p[k_]), ())) > 1: return k_
    return None
def _meet(a0, a1, b0, b1):
    """where the piece a0-a1 crosses the piece b0-b1 (strictly within the first, within the second or at its ends), or None"""
    da, db = a1 - a0, b1 - b0; den = da[0] * db[1] - da[1] * db[0]
    if abs(den) < 1e-9: return None
    t_ = ((b0[0] - a0[0]) * db[1] - (b0[1] - a0[1]) * db[0]) / den; s_ = ((b0[0] - a0[0]) * da[1] - (b0[1] - a0[1]) * da[0]) / den
    return a0 + da * t_ if 0.02 < t_ < 0.98 and -1e-6 <= s_ <= 1 + 1e-6 else None
def _south_of_howard(pt): return float(locate(np.asarray(pt, float).reshape(1, 2))[0][0]) <= HOWARD + 300      # (beyond it the carriageways of a divided road are made one road, below)
_junction_was = []      # where a street crossed at a fork that is no longer there: an intersection before, for the placing of trees
_node_new = set()       # the nodes made here
_n_two = _n_one = 0; _made = []
for w in list(_wbr):                                                    # 4
    if _one_way(w) or id(w) in _bridge_done or id(w) in _bridge_gone or ROADS[w['tags']['highway']][0] > 1 or not _south_of_howard(w['xz'][len(w['xz']) // 2]): continue
    ws, bp = _deck_chain(w, lambda v: not _one_way(v))
    if any(id(v) in _bridge_done for v in ws) or not _straight(bp): continue
    u_ = _unit(bp[-1] - bp[0]); nrm = np.array([-u_[1], u_[0]])
    f0 = _fork_out(w, _rk(bp[0]), -u_, ws); f1 = _fork_out(w, _rk(bp[-1]), u_, ws)
    if f0 is None or f1 is None: continue
    sides = []                                                          # per end: {side: (leg way, its points from the fork outwards, the index of the point it runs parallel from)}
    for (stubs, node, legs, cross), uo in ((f0, -u_), (f1, u_)):
        ks = [_leg_parallel(p, uo) for v, p in legs]
        if None in ks: break
        lat = [float((p[k_] - bp[0]) @ nrm) for (v, p), k_ in zip(legs, ks)]; o_ = (0, 1) if lat[0] < lat[1] else (1, 0)
        sides.append({-1: (legs[o_[0]][0], legs[o_[0]][1], ks[o_[0]]), 1: (legs[o_[1]][0], legs[o_[1]][1], ks[o_[1]])})
    if len(sides) != 2: continue
    name = w['tags'].get('name') or 'a bridge'; ends = {}
    for sd in (-1, 1):                                                  # where each carriageway's line crosses the lines of the bridge's two ends
        P0, P1 = sides[0][sd][1][sides[0][sd][2]], sides[1][sd][1][sides[1][sd][2]]; span = (P1 - P0) @ u_
        ends[sd] = (P0 + (P1 - P0) * (((bp[0] - P0) @ u_) / span), P0 + (P1 - P0) * (((bp[-1] - P0) @ u_) / span))
    wd_ = ROADS[w['tags']['highway']][1] * 0.6
    apart = ((ends[1][0] - ends[-1][0]) @ nrm, (ends[1][1] - ends[-1][1]) @ nrm)
    if min(apart) < wd_ - 0.5:                                          # the carriageways closer than they are wide: two decks would overlap
        _bridge_notes.append('%s: the street forks at both ends of its bridge, but into carriageways less than %.1f m apart: left as one deck' % (name, wd_)); continue
    was_w = _drawn_width(ws[0]); was_l = _plen(bp); nx_ = 0
    for e_, (stubs, node, legs, cross) in enumerate((f0, f1)):          # an intersection at the fork itself, before
        if any(v['tags'].get('name') != w['tags'].get('name') for v in cross): _junction_was.append(np.array(node))
    for sd in (-1, 1):
        tags = dict(w['tags'], oneway='yes')
        if sd == -1:
            deck = ws[0]; _move(deck, list(ends[sd])); deck['tags'] = tags
            for v in ws[1:]: _leave_out(v, 'joined')
        else:
            deck = {'type': 'way', 'id': -int(w['id']), 'tags': tags, 'geometry': [], 'xz': np.array(ends[sd])}
            ways[deck['id']] = deck; _rdw.append(deck); _road_new[id(deck)] = deck; _made.append(deck)
        _bridge_done.add(id(deck))
        for e_, (stubs, node, legs, cross) in enumerate((f0, f1)):
            v, p, k_ = sides[e_][sd]; E = ends[sd][e_]; P = p[k_]; mids = []
            # where this carriageway now crosses a street that met the fork: a point of both, so that they still intersect
            for c in cross:
                kc = next((i_ for i_, q_ in enumerate(c['xz']) if _rk(q_) == node), None)
                if kc is None: continue
                for i0, i1 in ((kc - 1, kc), (kc, kc + 1)):
                    if i0 < 0 or i1 >= len(c['xz']): continue
                    X = _meet(E, P, c['xz'][i0], c['xz'][i1])
                    if X is None: continue
                    X = np.round(X, 2); near_ = min((c['xz'][i0], c['xz'][i1]), key=lambda q_: float(np.linalg.norm(X - q_)))
                    if np.linalg.norm(X - near_) > 0.3: _move(c, np.vstack([c['xz'][:i1], [X], c['xz'][i1:]]))
                    else: X = near_.copy()
                    mids.append(X); _node_new.add(_rk(X)); nx_ += 1
                    break
            mids.sort(key=lambda X: float((X - E) @ (P - E)))
            out_ = np.vstack([[E]] + [[X] for X in mids] + [p[k_:]])    # from the deck's end outwards: straight to where the leg ran parallel, and on as it was
            _move(v, out_ if _rk(v['xz'][0]) == _rk(p[0]) else out_[::-1])
            _node_new.add(_rk(E))
    for stubs, node, legs, cross in (f0, f1):
        for v in stubs: _leave_out(v, 'stub')
    _reindex(); _n_two += 1
    _bridge_notes.append('%s: one two-way bridge way of %.0f m, drawn %.1f m wide, its street two one-way carriageways from %.0f m and %.0f m beyond its ends: two decks %.1f m wide, %.1f m and %.1f m apart at the banks%s' % (
        name, was_l, was_w, sum(_plen(v['xz']) for v in f0[0]), sum(_plen(v['xz']) for v in f1[0]), wd_, apart[0], apart[1], ('; %d crossings with the streets that met the forks' % nx_) if nx_ else ''))
_wbr = [w for w in _wbr if id(w) not in _bridge_gone] + _made
def _leg_in(w0, node, d_out, but):
    """from a one-way deck's end outwards along one-way ways to the node where the two-way street begins: (legs passed, node), or None"""
    legs = []; run = 0.0; cur = node
    while run <= 45.0:
        oth = _others(cur, list(but) + legs)
        two = [(v, p) for v, p in oth if p is not None and not _one_way(v) and not _is_bridge(v) and _same_class(v, w0) and _unit(p[1] - p[0]) @ d_out > 0.7]
        if len(two) == 1: return legs, cur, two[0]
        on = [(v, p) for v, p in oth if p is not None and _one_way(v) and not _is_bridge(v) and _same_class(v, w0) and _unit(p[1] - p[0]) @ d_out > 0.5]
        if len(on) != 1 or len(oth) != 1: return None                  # a street meets the deck's end or the leg
        v, p = on[0]
        if any(len(_others(_rk(q_), [v])) for q_ in p[1:-1]): return None
        legs.append(v); run += _plen(p); cur = _rk(p[-1]); d_out = _unit(p[-1] - p[-2])
    return None
_seen = set()
for w in list(_wbr):                                                    # 5
    if not _one_way(w) or id(w) in _seen or id(w) in _bridge_done or id(w) in _bridge_gone or ROADS[w['tags']['highway']][0] > 1 or not _south_of_howard(w['xz'][len(w['xz']) // 2]): continue
    ws, bp = _deck_chain(w, _one_way)
    if not _straight(bp): continue
    u_ = _unit(bp[-1] - bp[0]); nrm = np.array([-u_[1], u_[0]]); mid = (bp[0] + bp[-1]) / 2
    pair = None
    for v in _wbr:
        if not _one_way(v) or any(v is x for x in ws) or id(v) in _seen or id(v) in _bridge_done or id(v) in _bridge_gone or not _same_class(v, w): continue
        vs, vp = _deck_chain(v, _one_way); vm = (vp[0] + vp[-1]) / 2
        if abs(_unit(vp[-1] - vp[0]) @ u_) > 0.95 and abs((vm - mid) @ nrm) < 14.0 and abs((vm - mid) @ u_) < 0.4 * _plen(bp) and _straight(vp): pair = (vs, vp); break
    if pair is None: continue
    vs, vp = pair
    if (vp[-1] - vp[0]) @ u_ < 0: vp = vp[::-1]                         # both from the same bank to the same bank
    ends = []
    for e_, uo in ((0, -u_), (-1, u_)):
        a = _leg_in(w, _rk(bp[e_]), uo, ws + vs); b = _leg_in(w, _rk(vp[e_]), uo, ws + vs)
        if a is None or b is None or a[1] != b[1] or a[2][0] is not b[2][0]: ends = None; break
        ends.append((a, b))
    if ends is None: continue
    for x in ws + vs: _seen.add(id(x))
    M0, M1 = (bp[0] + vp[0]) / 2, (bp[-1] + vp[-1]) / 2
    name = w['tags'].get('name') or 'a bridge'; sep = abs((vp[0] - bp[0]) @ nrm); was = _drawn_width(w)
    for (a, b), M in zip(ends, (M0, M1)):
        st, sp = a[2]                                                    # the two-way street beyond the fork: carried on straight to the deck's end
        for v in a[0] + b[0]: _leave_out(v, 'leg')
        _move(st, np.vstack([[M], sp]) if _rk(st['xz'][0]) == _rk(sp[0]) else np.vstack([sp[::-1], [M]]))
    for v in ws[1:] + vs: _leave_out(v, 'deck')
    _move(ws[0], [M0, M1]); ws[0]['tags'] = dict(ws[0]['tags'], oneway='no'); _bridge_done.add(id(ws[0]))
    _node_new.add(_rk(M0)); _node_new.add(_rk(M1)); _reindex(); _n_one += 1
    _bridge_notes.append('%s: two one-way decks %.1f m apart (each drawn %.1f m wide) between a two-way street on both banks: one deck %.1f m wide, %.0f m' % (name, sep, was, _drawn_width(ws[0]), _plen(ws[0]['xz'])))
print('road bridges over water: %d ways under rebuilding today taken as streets (%d of them viaducts over land, laid on the ground), %d ways of later bridges and %d lower decks left out, %d bridges made two decks and %d one deck' % (
    len(_restored), _n_ground, _n_later, _n_lower, _n_two, _n_one))
for n_ in _bridge_notes: print('  ' + n_)
# A long road bridge is often mapped as several ways end to end. Each bridge piece is drawn level
# between the ground at its two ends, so a piece that ends in mid-air over a valley (the bare-earth
# elevation data has the valley floor there) would fall into it: such pieces are joined into one
# bridge, abutment to abutment.
_bw = [w for w in ways.values() if w['tags'].get('highway') in ROADS and w['tags'].get('bridge') not in (None, 'no') and len(w['xz']) >= 2 and w['tags'].get('name') not in NOT_IN_1950
       and id(w) not in _bridge_gone]
_bridge_pts, _absorbed = _join_bridges(_bw)
if _bw:
    print('road bridges: %d ways, %d joined into longer bridges' % (len(_bw), len(_absorbed)))
# (road bridges over water, 6) two one-way decks of one street that would overlap: one deck as wide as the pair, on the line
# midway between them. Each way stays a way for its traffic; only what is drawn is one.
_n_wide = 0; _used = set()
_wu = [(w, q) for w, q in ((w, _bridge_pts.get(id(w), w['xz'])) for w in (_bw if _BRIDGE_RULES else ()) if id(w) not in _absorbed and _one_way(w) and id(w) not in _bridge_done and not w['tags']['highway'].endswith('_link'))
       if _plen(q) > 5.0 and _over_water(q) and locate(_dense(q, 4.0))[1].min() >= 30.0 and _south_of_howard(q[len(q) // 2])]
for i_, (w, q) in enumerate(_wu):
    if id(w) in _used: continue
    wd_ = _drawn_width(w); dq = _dense(q, 2.0)
    for v, r in _wu[i_ + 1:]:
        if id(v) in _used or not _same_class(v, w): continue
        dr = _dense(r, 2.0); rt_ = cKDTree(dr); d_ = rt_.query(dq)[0]
        if (d_ < wd_ - 0.5).mean() < 0.8 or (cKDTree(dq).query(dr)[0] < wd_ - 0.5).mean() < 0.8: continue      # not side by side, closer than they are wide, most of the way
        sep = float(np.median(d_)); mid = q + (dr[rt_.query(q)[1]] - q) / 2
        e0, e1 = (r[0], r[-1]) if np.linalg.norm(r[0] - q[0]) < np.linalg.norm(r[-1] - q[0]) else (r[-1], r[0])
        mid[0] = (q[0] + e0) / 2; mid[-1] = (q[-1] + e1) / 2
        if id(w) not in _road_new: _as_it_was(w)
        if id(v) not in _road_new: _as_it_was(v)
        _bridge_pts[id(w)] = mid; _bridge_w[id(w)] = sep + wd_; _absorbed.add(id(v)); _road_new[id(w)] = w; _used.add(id(w)); _used.add(id(v)); _n_wide += 1
        print('  %s: two one-way decks %.1f m apart, each drawn %.1f m wide, its street two carriageways on the banks as well: one deck %.1f m wide, %.0f m' % (w['tags'].get('name') or 'a bridge', sep, wd_, sep + wd_, _plen(mid)))
        break
print('road bridges over water: %d pairs of overlapping decks drawn as one' % _n_wide)
# Divided roads and slip roads are of later years: about 1950 the highways out of the city were
# two-lane roads. North of Howard Street, each pair of one-way carriageways of a main road (the same
# name or number, running opposite ways within 45 m of each other) becomes one two-way road on
# their centre line, and the slip roads (the *_link ways) are left out everywhere.
_DUAL = {}
_cands = [w for w in ways.values() if w['tags'].get('highway') in ('primary', 'trunk', 'secondary', 'tertiary') and w['tags'].get('oneway') == 'yes'
          and (w['tags'].get('name') or w['tags'].get('ref')) and len(w['xz']) >= 2]
_cands = [w for w in _cands if float(locate(w['xz'][len(w['xz']) // 2:len(w['xz']) // 2 + 1])[0][0]) > HOWARD + 300]
_byname = {}
for w in _cands: _byname.setdefault(w['tags'].get('name') or w['tags'].get('ref'), []).append(w)
_dual_drop = set(); _dual_mid = {}
for nm_, ws_ in _byname.items():
    if len(ws_) < 2: continue
    heads = {id(w): (w['xz'][-1] - w['xz'][0]) / max(np.linalg.norm(w['xz'][-1] - w['xz'][0]), 1e-6) for w in ws_}
    ref = heads[id(ws_[0])]
    keep_, drop_ = [w for w in ws_ if heads[id(w)] @ ref >= 0], [w for w in ws_ if heads[id(w)] @ ref < 0]
    if not keep_ or not drop_: continue
    tw = np.vstack([_dense(w['xz']) for w in drop_]); ttree_ = cKDTree(tw)
    paired = []
    for w in keep_:
        d_, k_ = ttree_.query(w['xz'])
        if (d_ < 45).mean() < 0.6: continue                    # not a carriageway of a pair here
        mid = w['xz'] + np.where((d_ < 45)[:, None], (tw[k_] - w['xz']) / 2, 0)
        _dual_mid[id(w)] = mid; paired.append(w)
    if paired:                                                   # the other way's carriageways go where they run beside a kept one
        kt = cKDTree(np.vstack([_dense(w['xz']) for w in paired]))
        for w in drop_:
            if (kt.query(w['xz'])[0] < 45).mean() >= 0.6: _dual_drop.add(id(w))
print('divided roads made two-lane: %d carriageways kept on the centre line, %d left out' % (len(_dual_mid), len(_dual_drop)))
_dual_was = [(p_, q_) for w in ways.values() if id(w) in _dual_mid for p_, q_ in zip(w['xz'], _dual_mid[id(w)])]
if _dual_was and _p50_streets:                                  # a restored street that ends on a carriageway goes with it onto the centre line
    _dw = cKDTree(np.array([p_ for p_, _ in _dual_was]))
    for w in _p50_streets:
        for e_ in (0, -1):
            d_, k_ = _dw.query(w['xz'][e_])
            if d_ < 0.05: w['xz'] = np.array(w['xz']); w['xz'][e_] = _dual_was[k_][1]
for w in ways.values():
    if id(w) in _dual_mid: w['xz'] = _dual_mid[id(w)]; w['tags'] = dict(w['tags'], oneway='no')
_bwd = [w for w in _bw if id(w) in _dual_mid]                        # a bridge of several ways on such a road goes with it (until 0.3.58 it stayed on its own carriageway's line, 5 to 10 m beside the street)
for w in _bwd: _bridge_pts.pop(id(w), None); _absorbed.discard(id(w))
for _a, _b in [_join_bridges(_bwd)]: _bridge_pts.update(_a); _absorbed |= _b
# A traffic circle of today's (a small ring in the middle of a side street's crossing, laid since the 1980s; a roundabout at the crossing
# of two main roads, since the 2000s) was a plain crossing in 1950. The ring is left out below; every street that stops at it goes on to
# its middle, where they all meet. (Until 0.2.98 each such crossing had a hole of 11 to 47 m in it.)
def _open_rings():
    rings_ = [w for w in ways.values() if w['tags'].get('junction') in ('roundabout', 'circular') and w['tags'].get('highway') in ROADS and len(w['xz']) >= 2 and locate(w['xz'][:1])[1][0] < ROAD_REACH + 200]
    if not rings_: return 0, 0
    par_ = list(range(len(rings_))); own_ = {}
    def find_(x_):
        while par_[x_] != x_: par_[x_] = par_[par_[x_]]; x_ = par_[x_]
        return x_
    for i_, w in enumerate(rings_):
        for q_ in w['xz']: par_[find_(own_.setdefault(_rk(q_), i_))] = find_(i_)
    groups_ = {}
    for i_ in range(len(rings_)): groups_.setdefault(find_(i_), []).append(rings_[i_]['xz'])
    arms_ = [(w, e_) for w in ways.values() if w['tags'].get('highway') in ROADS and not w['tags']['highway'].endswith('_link') and w['tags'].get('junction') not in ('roundabout', 'circular')
             and id(w) not in _dual_drop and w['tags'].get('bridge') in (None, 'no') and len(w['xz']) >= 2 for e_ in (0, -1)]
    at_ = cKDTree(np.array([w['xz'][e_] for w, e_ in arms_])); n_ = m_ = 0
    for g_ in groups_.values():
        q_ = np.vstack([_dense(p_, 1.0) for p_ in g_]); c_ = (q_.min(0) + q_.max(0)) / 2; r_ = float(np.hypot(*(q_ - c_).T).max()); on_ = cKDTree(q_); k_ = 0
        if r_ > 40.0: continue
        for j_ in at_.query_ball_point(c_, r_ + 3.0):
            w, e_ = arms_[j_]; end_ = w['xz'][e_]
            if np.linalg.norm(end_ - c_) < 0.5 or (on_.query(end_)[0] > 1.5 and id(w) not in _dual_mid): continue
            w['xz'] = np.vstack([[c_], w['xz']]) if e_ == 0 else np.vstack([w['xz'], [c_]]); k_ += 1
        n_ += k_ > 0; m_ += k_
    return n_, m_
print('crossings under the traffic circles of today: %d opened, %d streets carried on to the middle' % _open_rings())
_strips = [(np.array(proj(*a_)), np.array(proj(*b_)), h_) for a_, b_, h_ in VIEW_STRIPS]
# The ground a line of its own is given (tools/build_line.py, `ground`: a file with its outline): of its strip nothing beyond that outline, but for what stands about the main line's own track, whose scene is not there when this line is driven
GROUND_XZ = np.array([proj(*p_) for p_ in json.load(open(os.path.join(ROOT, meta['ground'])))['outline']]) if meta.get('ground') else None
_main_line = Near(np.load(os.path.join(ROOT, 'build/route_line.npy')), 50.0) if GROUND_XZ is not None else None
def off_ground(pts):
    pts = np.asarray(pts, float).reshape(-1, 2)
    return np.zeros(len(pts), bool) if GROUND_XZ is None else ~np.asarray(inside(GROUND_XZ, pts), bool) & (_main_line.dist(pts) > LINE_REACH)
def in_views(pts):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    for a_, b_, h_ in _strips:
        d_ = b_ - a_; t_ = np.clip(((pts - a_) @ d_) / (d_ @ d_), 0, 1)
        out |= np.linalg.norm(pts - (a_ + t_[:, None] * d_), axis=1) < h_
    return out
def in_strip(pts): return in_views(pts) | in_wedge(pts)      # (and the city beyond the two bends: tools/view_ground.py)
# The streets a line's own track lies in (tools/build_line.py: Greenleaf Avenue, Wilmette), from and to where along it
LINE_STREETS = [tuple(r_) for r_ in meta.get('streets', [])]
def in_line_street(s_, margin=40.0): return any(a_ - margin < s_ < b_ + margin for a_, b_, _, _ in LINE_STREETS)
def split_at_runs(p):
    # a street's piece that runs into or out of a line's own street is cut where the street running begins or ends: the part
    # in it is drawn with the track, the rest as a road
    out = [p]
    for bnd in sorted(x_ for a_, b_, _, _ in LINE_STREETS for x_ in (a_, b_)):
        nxt = []
        for q in out:
            ss, dd = locate(q)
            i = next((i for i in range(len(q) - 1) if (ss[i] - bnd) * (ss[i + 1] - bnd) < 0 and min(dd[i], dd[i + 1]) < 12), None)
            if i is None: nxt.append(q); continue
            m = q[i] + (q[i + 1] - q[i]) * ((bnd - ss[i]) / (ss[i + 1] - ss[i]))
            nxt += [np.vstack([q[:i + 1], [m]]), np.vstack([[m], q[i + 1:]])]
        out = nxt
    return [q for q in out if len(q) >= 2 and np.linalg.norm(q[-1] - q[0]) > 0.5]
# A street does not end on the track. Today's map has streets that run on into a street since laid on our roadbed (the cross
# streets of 30th Avenue, Kenosha): that street is left out below, and what is left of the other ended in the middle of the
# tracks (the owner, 29 December 2026: "road goes halfway across tracks", at 60.45 mi after the line was laid on the
# photographed roadbed). Where a street's end lies within RAIL_ON of our line and no other street that is kept carries on
# from it, the street is cut back to RAIL_END from the line: a dead end at the railroad's fence, as in 1950; one that is
# wholly within RAIL_END goes. North of Howard and short of the Milwaukee streets, as the roadbed rule below (the same test of
# "laid on the roadbed", here for a way as a whole). Bridges and tunnels are not touched.
RAIL_ON = 6.6; RAIL_END = 11.0
def _rail_own(s_): return bool(HOWARD + 300 < s_ < min(meta['street0'] - 150, SPLIT) or (meta.get('cta_end') and s_ > meta['cta_end'] + 30 and not in_line_street(s_, 30)))
def _on_bed(w_):
    p_ = w_['xz']; q_ = np.vstack([p_[i_] + (p_[i_ + 1] - p_[i_]) * t_ for i_ in range(len(p_) - 1) for t_ in (0, 0.5)] + [p_[-1]]); s_, d_ = locate(q_); on_ = d_ < 8.0
    return bool(d_.min() < 40 and _rail_own(float(np.median(s_))) and on_.mean() > 0.6 and s_[on_].max() - s_[on_].min() > 40)
_rail_gone = set(); rail_cut = 0
_rk_ = [w for w in ways.values() if w['tags'].get('highway') in ROADS and w['tags'].get('area') != 'yes' and len(w['xz']) >= 2
        and not ((w['tags'].get('name') in NOT_IN_1950 and id(w) not in _found_streets) or w.get('id') in WAYS_NOT_IN_1950)]
_rk_ = [w for w in _rk_ if locate(w['xz'])[1].min() < 60 and not _on_bed(w)]
if _rk_:
    _rt = cKDTree(np.vstack([w['xz'] for w in _rk_])); _rw = np.concatenate([np.full(len(w['xz']), i_) for i_, w in enumerate(_rk_)])
    for i_, w in enumerate(_rk_):
        if w['tags'].get('bridge') not in (None, 'no') or w['tags'].get('tunnel') not in (None, 'no') or ROADS[w['tags']['highway']][0] > 3: continue
        for end_ in (0, -1):
            p_ = w['xz']
            if id(w) in _rail_gone or len(p_) < 2: break
            es_, ed_ = locate(p_[end_])
            if ed_[0] > RAIL_ON or not _rail_own(float(es_[0])): continue
            if any(_rw[j_] != i_ for j_ in _rt.query_ball_point(p_[end_], 3.5)): continue      # another street carries on from here
            q_ = p_[::-1] if end_ == 0 else p_                                               # (the end last)
            keep_ = None
            for k_ in range(len(q_) - 1, 0, -1):                                              # back from the end to where it stands RAIL_END from the line
                a_, b_ = q_[k_ - 1], q_[k_]; smp_ = a_ + (b_ - a_) * np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 0.5) + 1))[:, None]
                far_ = np.flatnonzero(locate(smp_)[1] >= RAIL_END)
                if len(far_): keep_ = np.vstack([q_[:k_], smp_[far_[-1]]]) if far_[-1] > 0 else q_[:k_]; break
            rail_cut += 1
            if keep_ is None or len(keep_) < 2 or np.linalg.norm(np.diff(keep_, axis=0), axis=1).sum() < 6.0: _rail_gone.add(id(w)); print('  a street that ended on the track, all of it within %.0f m of the line: left out (%s, %.2f mi)' % (RAIL_END, w['tags'].get('name'), es_[0] / 1609.344)); break
            w['xz'] = keep_[::-1].copy() if end_ == 0 else keep_
            print('  a street that ended on the track cut back to the railroad\'s fence: %s, %.2f mi' % (w['tags'].get('name'), es_[0] / 1609.344))
print('streets that ended on the track: %d cut back or left out' % rail_cut)
# The ground plans of the landmarks that give one (the buildings of the kit, data/kit: "walls" in the record tools/build_kit.py makes),
# as they lie on the map. Nothing of the scene stands in one: a street that runs through it today is cut there, a building, a
# tree or a lot is left out.
import landmarks as _lmw
WALLS = []
LATER_WAYS = {int(i_): b_['name'] for b_ in _lmw.load(ROOT) for i_ in b_.get('later') or []}      # today's buildings by one of them that were not there in 1950, by their numbers on the map ("later" in its file)
for b_ in _lmw.load(ROOT):
    for q_ in b_.get('walls') or []:
        q_ = np.array(q_, float) + np.array(proj(b_['lat'], b_['lon'])); WALLS.append((q_.min(0), q_.max(0), q_, b_['name']))
_WLO, _WHI = (np.array([w_[k_] for w_ in WALLS], float).reshape(-1, 2) for k_ in (0, 1))      # their boxes: only the plans near a building are looked at (hundreds of them, for every building of the map)
def _to_edge(q_, pts):                                               # metres from points to a plan's edge
    a_, d_ = q_, np.roll(q_, -1, axis=0) - q_; n_ = np.maximum((d_ ** 2).sum(1), 1e-9); r_ = pts[:, None, :] - a_[None]
    t_ = np.clip((r_ * d_[None]).sum(2) / n_[None], 0, 1); return np.linalg.norm(r_ - t_[:, :, None] * d_[None], axis=2).min(1)
def in_walls(pts, deep=0.0):                                         # inside a plan, farther than `deep` from its edge (less than 0: or that near it)
    pts = np.asarray(pts, float).reshape(-1, 2); m = np.zeros(len(pts), bool); r_ = max(0.0, -deep) + 0.01
    if not len(pts): return m
    for i_ in np.where((_WLO - r_ < pts.max(0)).all(1) & (_WHI + r_ > pts.min(0)).all(1))[0]:
        lo_, hi_, q_, _ = WALLS[i_]; k_ = np.where((pts > lo_ - r_).all(1) & (pts < hi_ + r_).all(1) & ~m)[0]
        if not len(k_): continue
        in_, e_ = inside(q_, pts[k_]), _to_edge(q_, pts[k_]); m[k_] |= in_ & (e_ > deep) if deep >= 0 else in_ | (e_ < -deep)
    return m
_cut_walls = {}
def off_walls(p_, what=''):                                          # a street's piece without what of it lies in a plan
    if not ((p_.max(0) > _WLO).all(1) & (p_.min(0) < _WHI).all(1)).any(): return [p_]
    s_ = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p_[:-1], p_[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_)) + 1), endpoint=False)] + [p_[-1:]])
    b_ = in_walls(s_, 0.5)
    if b_.sum() < 3: return [p_]
    nm_ = next(n_ for lo_, hi_, q_, n_ in WALLS if inside(q_, s_[b_]).any()); _cut_walls[(nm_, what)] = _cut_walls.get((nm_, what), 0) + int(b_.sum())
    out_, cur_ = [], []
    for v_, in_ in zip(s_, in_walls(s_, -1.0)):
        if in_:
            if len(cur_) > 6: out_.append(np.array(cur_))
            cur_ = []
        else: cur_.append(v_)
    if len(cur_) > 6: out_.append(np.array(cur_))
    return [simplify_line_(q_) for q_ in out_]
def simplify_line_(q_):                                              # the points a metre apart back to the corners
    keep_ = [0]
    for i_ in range(1, len(q_) - 1):
        a_, b_, c_ = q_[keep_[-1]], q_[i_], q_[i_ + 1]; u_, v_ = b_ - a_, c_ - b_
        if abs(u_[0] * v_[1] - u_[1] * v_[0]) > 0.02 * np.linalg.norm(u_) * np.linalg.norm(v_): keep_.append(i_)
    return q_[keep_ + [len(q_) - 1]]
# ---- the lower level of the streets downtown ----
# A street in tunnel today is drawn on the scene's ground like any other, for under a railroad it is the underpass of 1950. But the
# scene has one level: what ran below another street, or one level down through the middle of a landmark, came out on top of it (Lower
# Michigan Avenue and the cross streets below it in patches on the avenue; North Water Street up out of its well and through the arches
# between the two halves of the Wrigley Building: the owner, 31 December 2026). Such a stretch is left out: where a street on the ground
# lies over it, where the upper level it is called after runs beside it ("Lower" in its name), and within a landmark's plan; and with it
# what lies between the two roadways of one street, and less than 30 m of it left between a street and the landmark. Of a two-level
# street's lower roadway the plain paving stays, on the ground beneath the upper one (_FLOORS): on the river's banks the ground comes up
# through the upper roadway here and there, and there it is paving that shows, not grass.
_LOTS = []                                                           # each landmark's plan as one box, whatever lies between its parts
for b_ in _lmw.load(ROOT):
    g_ = [t_ for t_ in b_.get('tiers') or [] if float(t_['from_m']) <= 0.5]
    if not g_: continue
    m_ = np.array([[float(t_.get('offset_east_m') or 0), float(t_.get('offset_south_m') or 0), float(t_['ew_m']) / 2, float(t_['ns_m']) / 2] for t_ in g_]); o_ = np.array(proj(b_['lat'], b_['lon']))
    _LOTS.append((o_ + (m_[:, :2] - m_[:, 2:]).min(0), o_ + (m_[:, :2] + m_[:, 2:]).max(0)))
_LOTLO, _LOTHI = (np.array([l_[k_] for l_ in _LOTS]).reshape(-1, 2) for k_ in (0, 1))
_upper = {}                                                          # the streets on the ground: name, half width, points, on a bridge, one way; by squares of 250 m
for w_ in ways.values():
    t_ = w_['tags']; hw_ = t_.get('highway')
    if hw_ not in ROADS or hw_.endswith('_link') or t_.get('area') == 'yes' or t_.get('tunnel') not in (None, 'no'): continue
    if (t_.get('name') in NOT_IN_1950 and id(w_) not in _found_streets) or w_.get('id') in WAYS_NOT_IN_1950 or id(w_) in _dual_drop or id(w_) in _rail_gone: continue
    r_ = (t_.get('name') or '', ROADS[hw_][1] * (0.6 if t_.get('oneway') == 'yes' and ROADS[hw_][0] <= 1 else 1.0) / 2, w_['xz'], t_.get('bridge') not in (None, 'no'), t_.get('oneway') == 'yes')
    for c_ in {(int(x_ // 250) + i_, int(z_ // 250) + j_) for x_, z_ in w_['xz'] for i_ in (-1, 0, 1) for j_ in (-1, 0, 1)}: _upper.setdefault(c_, []).append(r_)
def _level_less(n_): return ' '.join(v_ for i_, v_ in enumerate(n_.split()) if v_ not in ('Lower', 'Upper', 'Service') and not (i_ == 0 and v_ in ('North', 'South', 'East', 'West')))      # a two-level street's name without its level and its quarter
_under, _FLOORS = {}, []
def off_upper(p_, name_, covered_, width_):                          # a tunnel street's piece without what of it lies under something
    s_ = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p_[:-1], p_[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_)) + 1), endpoint=False)] + [p_[-1:]])
    hid_ = np.full(len(s_), '', object); floor_ = np.zeros(len(s_), bool); own_ = _level_less(name_) if 'Lower ' in name_ else None      # what hides each metre of it; whether that is its own upper level
    seen_ = set(); left_ = {}                                        # (left_: by street, the metres that lie to the left of each of its one-way roadways: left of two that run opposite ways is between them)
    for c_ in {(int(x_ // 250), int(z_ // 250)) for x_, z_ in s_}:
        for r_ in _upper.get(c_, []):
            if id(r_) in seen_: continue
            seen_.add(id(r_)); nm_, half_, q_, deck_, one_ = r_; same_ = own_ is not None and _level_less(nm_) == own_; reach_ = 25.0 if same_ else half_ + 0.5
            if nm_ == name_: continue                                # (its own lanes beside the mouth of its tunnel)
            if deck_ and not (covered_ and same_): continue          # (a street below a bridge is seen. Lower Wacker Drive, "covered" on the map, lies under its upper level where that is a deck too)
            if (q_.min(0) - max(reach_, 20.0) > s_.max(0)).any() or (q_.max(0) + max(reach_, 20.0) < s_.min(0)).any(): continue
            d_ = np.diff(q_, axis=0); l_ = np.maximum(np.linalg.norm(d_, axis=1), 1e-6)
            for i_ in range(len(d_)):                                # (beside the street, not off its end: a street goes on into its own tunnel)
                f_ = (s_ - q_[i_]) @ d_[i_] / l_[i_]; e_ = (s_ - q_[i_]) @ np.array([d_[i_][1], -d_[i_][0]]) / l_[i_]
                by_ = (f_ > (0.3 if i_ == 0 else -0.5)) & (f_ < l_[i_] - (0.3 if i_ == len(d_) - 1 else -0.5)); h_ = by_ & (np.abs(e_) < reach_)
                hid_[h_] = nm_ or 'a street'; floor_ |= h_ & same_
                if one_ and nm_ and (by_ & (e_ > 0) & (e_ < 20)).any(): left_.setdefault(nm_, []).append((d_[i_] / l_[i_], by_ & (e_ > 0) & (e_ < 20)))
    for nm_, m_ in left_.items():
        for i_, (a_, h_) in enumerate(m_):
            for b_, g_ in m_[i_ + 1:]:
                if a_ @ b_ < -0.7: hid_[h_ & g_] = nm_
    for k_ in np.where((_LOTLO < s_.max(0)).all(1) & (_LOTHI > s_.min(0)).all(1))[0]: hid_[((s_ > _LOTLO[k_]) & (s_ < _LOTHI[k_])).all(1)] = 'a landmark'
    if not (hid_ != '').any(): return [p_]
    runs_ = []                                                       # [what hides it, first, last + 1]
    for i_, h_ in enumerate(hid_):
        if runs_ and runs_[-1][0] == h_: runs_[-1][2] = i_ + 1
        else: runs_.append([h_, i_, i_ + 1])
    out_ = []
    for k_, (h_, a_, b_) in enumerate(runs_):
        if h_ or b_ - a_ <= 8: continue
        if 0 < k_ < len(runs_) - 1 and b_ - a_ < 30 and 'a landmark' in (runs_[k_ - 1][0], runs_[k_ + 1][0]): continue
        out_.append(simplify_line_(s_[a_:b_]))
    if floor_.any():
        e_ = np.flatnonzero(np.diff(np.concatenate([[0], floor_.astype(int), [0]])))
        for a_, b_ in zip(e_[::2], e_[1::2]):
            if b_ - a_ > 3: _FLOORS.append((simplify_line_(s_[a_:b_]), width_))
    _under[name_] = _under.get(name_, 0) + len(s_) - sum(int(np.linalg.norm(np.diff(q_, axis=0), axis=1).sum()) + 1 for q_ in out_)
    return out_
roads = []          # (section, kind, flags, width, points)
road_ways = []; on_roadbed = 0; with_track = 0
# Across a cemetery or a large park the view runs on to whatever stands beyond it: there the
# buildings are taken out to OPEN_REACH on that side of the line.
OPEN_REACH = 1500.0
open_spans = []                                # (s0, s1, side) of each large open area
for kind, p in areas + _P50_VIEW:              # (where a park of after 1950 lies the ground was as open, or nothing nearer is shown on it)
    if kind == 2 or poly_area_(p) < 4e4: continue
    ps_, pd_ = locate(p); kc = np.clip((ps_ / STEP).astype(int), 0, len(line) - 1)
    side_ = np.sign(np.median(((p - line[kc]) * np.stack([-tan_[kc, 1], tan_[kc, 0]], axis=1)).sum(1)))
    if pd_.min() < 600 and GROUND_XZ is None: open_spans.append((ps_.min() - 250, ps_.max() + 250, side_))      # (not where a line's ground is given: it ends at its strip, and what lies beyond is the far city's affair)
# Their streets go as far as they do (31 December 2026; the project owner: "some of the area that already has buildings needs roads and trees"): until 0.3.48 the streets ended at ROAD_REACH, and the houses
# beyond stood on bare ground, some 9,000 of them. Those that no house stands by are taken out again when the buildings are known (further down). No traffic and no crossing is made of them.
def in_open(pts):
    """does each place lie beyond the streets' reach, on the open side of such a stretch and within the buildings' reach there"""
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    if LINE: return out
    s_, d_ = locate(pts); k_ = np.minimum((s_ / STEP).astype(int), len(line) - 1); r_ = pts - line[k_]; side_ = np.sign(r_[:, 0] * -tan_[k_, 1] + r_[:, 1] * tan_[k_, 0])
    for a_, b_, sd_ in open_spans: out |= (a_ <= s_) & (s_ <= b_) & (sd_ == side_)
    return out & (d_ > ROAD_REACH) & (d_ < OPEN_REACH + 60.0)
_open_ends = set()      # the ends of the pieces taken for the open stretches alone
_new_pieces = {}        # id(points): points, the road pieces of the ways restored, moved or made for the bridges over water
_tongue = {}
_whole = {}; _way_pts = {}       # each road piece's whole way, and each way's points and name: the pruning below judges a road by its whole length
for w in list(ways.values()) + _ghosts:
    t = w['tags']; hw = t.get('highway')
    if hw not in ROADS or t.get('area') == 'yes': continue
    if hw.endswith('_link'): continue                                    # slip roads: later
    if id(w) in _dual_drop: continue                                     # the other carriageway of a divided road
    ghost = id(w) in _bridge_gone                                        # (road bridges over water, above: left out, but what was drawn of it before is noted)
    if ghost and id(w) in _no_ghost: continue
    if (t.get('name') in NOT_IN_1950 and id(w) not in _found_streets) or w.get('id') in WAYS_NOT_IN_1950: continue      # (a name of NOT_IN_1950 is today's street; one of that name laid from data/found_1950.json is the street as it ran then: Searle Parkway, Skokie, 165 m of it east of Niles Avenue and no crossing)
    if id(w) in _rail_gone: continue                                     # ended on the track, and nothing of it beyond the railroad's fence (above)
    if t.get('junction') in ('roundabout', 'circular'): continue      # modern: the one beside the line is at the foot of the Sixth Street Viaduct of 2002 (the 1908 viaduct crossed the valley straight)
    if np.all(np.hypot(*(w['xz'] - VIADUCT_2002).T) < 75): continue    # and the curves of the junction about that roundabout
    _la, _lo = unproj(*w['xz'][len(w['xz']) // 2])
    if any(inside(np.array([proj(a_, b_) for a_, b_ in g_['poly']]), w['xz'][len(w['xz']) // 2])[0] for g_ in GP_SHORE): continue   # on land made since 1950
    if any(inside(q_, w['xz'][len(w['xz']) // 2])[0] for q_ in YARDS50_XZ) and not any(k_ in (t.get('name') or '') for k_ in YARDS50['streets_kept']): continue   # laid over the yards since 1950
    if YARD_BOX[0] < _la < YARD_BOX[2] and YARD_BOX[1] < _lo < YARD_BOX[3] and w['id'] > 0 and w['id'] not in GRANT_PARK['ways_kept'] and (not any(k_ in (t.get('name') or '') for k_ in YARD_STREETS)
            or (t.get('name') or '').startswith('Lower') or t.get('tunnel') not in (None, 'no')): continue   # laid over the Illinois Central yard since 1950
    s, d = locate(w['xz'])
    _far_way = (d > road_reach(s)).all() and not in_strip(w['xz']).any()      # (a street of the open stretches only)
    if _far_way and not in_open(w['xz']).any(): continue
    if (149440 < np.median(s) < 150340 and np.median(np.abs(d)) > 12 and hw in ('primary', 'secondary')
            and ('6th Street' in (t.get('name') or '') or t.get('name') is None)): continue   # the split halves and ramps of the 2002 Sixth Street Viaduct beside the line: the 1908 viaduct, which carried our line in the street, crossed the valley as one straight bridge
    kind, width = ROADS[hw]
    if t.get('oneway') == 'yes' and kind <= 1: width *= 0.6          # one carriageway of a divided road
    if t.get('width_1950'): width = float(t['width_1950'])
    flags = 1 if t.get('bridge') not in (None, 'no') else 2 if t.get('tunnel') not in (None, 'no') else 0
    if not ghost and not _far_way: road_ways.append((w, kind, width))
    _wk = _ghost_of.get(id(w), id(w))                                  # (a way as it was before it was moved stands for the way itself)
    if _wk in (_absorbed0 if ghost else _absorbed): continue           # part of a longer bridge, drawn with it
    if not ghost: width = _bridge_w.get(id(w), width)                  # (a deck drawn for the pair of them)
    pts = (_bridge_pts0 if ghost else _bridge_pts).get(_wk, w['xz'])
    if flags == 1: pieces = [pts]                                      # a bridge stays in one piece
    else:
        pieces = []; cur = [pts[0]]; run = 0
        for a, b in zip(pts[:-1], pts[1:]):
            run += np.linalg.norm(b - a); cur.append(b)
            if run > 120: pieces.append(np.array(cur)); cur = [b]; run = 0
        if len(cur) > 1: pieces.append(np.array(cur))
        if LINE_STREETS: pieces = [q_ for p_ in pieces for q_ in split_at_runs(p_)]
        if WALLS and not ghost: pieces = [q_ for p_ in pieces for q_ in off_walls(p_, t.get('name') or hw)]
        if flags == 2 and not ghost: pieces = [q_ for p_ in pieces for q_ in off_upper(p_, t.get('name') or hw, t.get('tunnel') == 'covered', width)]
    for p in pieces:
        ps, pd = locate(p.mean(0))
        if (pd[0] > road_reach(ps[0]) + 100 or off_ground(_dense(p)).all()) and not in_strip(p).any() and not in_open(p).any(): continue
        if on_shore50(p.mean(0))[0]: continue                                  # on the lake or the beach of 1950
        if ghost: _road_was.append((p, width, kind, flags, t.get('name'))); continue
        # A road lying along our track (not across it) north of Howard and short of the Milwaukee
        # streets was laid on the roadbed after the line closed (30th Avenue, Kenosha): left out.
        # (and beyond a line's 'L', on the North Shore's own right of way north of Linden: Poplar Drive, Wilmette)
        if (HOWARD + 300 < ps[0] < min(meta['street0'] - 150, SPLIT) or (meta.get('cta_end') and ps[0] > meta['cta_end'] + 30 and not in_line_street(ps[0], 30))) and pd[0] < 40:
            _ss, _dd = locate(np.vstack([p[i_] + (p[i_ + 1] - p[i_]) * t_ for i_ in range(len(p) - 1) for t_ in (0, 0.5)] + [p[-1]]))
            _on = _dd < 8.0
            # lying along it, not crossing it: the part on the roadbed runs 40 m or more down the line
            # (a street's short bridge over the track is mostly within 8 m of it too, but across it)
            if _on.mean() > 0.6 and _ss[_on].max() - _ss[_on].min() > 40: on_roadbed += 1; continue
        # In Milwaukee the track lies in the street: that street (South 5th, South 6th, the viaduct) is
        # drawn with the track as one piece (src/world.cpp, build_street). Its pieces stay in the list
        # for their traffic and junctions, flagged 4 (ROAD_WITH_TRACK), and are not drawn as roads.
        fl_ = flags
        if kind <= 3 and pd[0] < 14 and (meta['street0'] - 60 < ps[0] < meta['street0'] + 4400 or in_line_street(ps[0], 60)):
            _ss, _dd = locate(np.vstack([p[i_] + (p[i_ + 1] - p[i_]) * t_ for i_ in range(len(p) - 1) for t_ in (0, 0.5)] + [p[-1]]))
            _on = _dd < 10.0
            # only a piece lying wholly within a stretch that is drawn with the track: one that reaches past its
            # end (5th Street going on north of Greenfield Avenue, 6th Street south of Scott Street) is still a road
            _in = any(meta['street0'] + a_ - 5 <= _ss.min() and _ss.max() <= meta['street0'] + b_ + 5 for a_, b_ in ((-20, 2215), (2500, 4335))) \
                or any(a_ - 5 <= _ss.min() and _ss.max() <= b_ + 5 for a_, b_, _, _ in LINE_STREETS)
            if _in and _on.mean() > 0.8 and _ss[_on].max() - _ss[_on].min() > 0.6 * np.linalg.norm(np.diff(p, axis=0), axis=1).sum(): fl_ |= 4; with_track += 1
        # (0.2.18) From the south end of the viaduct to Clybourn Street, 6th Street is the street the track lies in, on the
        # viaduct of 1908 and off its north end. What today's map has of 6th Street there (a stub of the 2002 viaduct's
        # south approach, which hung over the old one's end; the street at the foot of its north approach, some 10 m
        # west of our track) is not drawn: main-street pieces running along within 18 m of the track.
        if kind <= 1 and not (fl_ & 4) and meta['street0'] + 3340 < ps[0] < meta['street0'] + 4333 and pd[0] < 18 and len(p) > 1:
            _u = (p[-1] - p[0]) / max(np.linalg.norm(p[-1] - p[0]), 1e-6)
            if abs(float(_u @ tan_[min(int(ps[0] / STEP), len(tan_) - 1)])) > 0.8: fl_ |= 4; with_track += 1
        roads.append((sec_of(ps[0]), kind, fl_, width, p)); _whole[id(p)] = id(w)
        if _far_way: _open_ends |= {tuple(np.round(q_, 1)) for q_ in p[[0, -1], :2]}
        if d.min() > ROAD_REACH or pd[0] > ROAD_REACH + 100: _tongue[id(p)] = p      # (taken only because it lies in one of VIEW_STRIPS or in the city beyond the two bends)
        if id(w) in _road_new: _new_pieces[id(p)] = p                  # (road bridges over water: a piece that was not drawn so before)
    if not ghost: _way_pts[id(w)] = (pts, w['tags'].get('name', ''))
# the drives and walks of a cemetery or a park: narrow gravel, no kerbs, lamps or traffic
_pw = [w for w in ways.values() if w['tags'].get('highway') in ('service', 'footway', 'path', 'track') and len(w['xz']) >= 2]
_pin = in_area(np.array([w['xz'].mean(0) for w in _pw])) & ~in_lost_park(np.array([w['xz'].mean(0) for w in _pw])) if _pw else []          # all at once: one way at a time is very slow
for w, _in in zip(_pw, _pin):
    if not _in and id(w) not in _found_streets: continue            # (a lane read off the photographs, wherever it is)
    t = w['tags']; hw = t.get('highway')
    pts = w['xz']
    if w['id'] == 185490144:                                       # Sunnyside Avenue: in 1950 it stopped at the Wilson yard; today it runs on across it to the 'L'
        pts = pts[~inside(_WY_XZ, pts)]
        if len(pts) < 2: continue
    cur = [pts[0]]; run = 0
    for k_, (a, b) in enumerate(zip(pts[:-1], pts[1:])):
        run += np.linalg.norm(b - a); cur.append(b)
        if run > 120 or k_ == len(pts) - 2:
            p = np.array(cur); ps, pd = locate(p.mean(0))
            if pd[0] < road_reach(ps[0]) and len(p) > 1 and not on_shore50(p.mean(0))[0] and not off_ground(p.mean(0))[0]: roads.append((sec_of(ps[0]), 5, 0, t.get('width_1950') or (3.6 if hw in ('service', 'track') else 1.7), p))
            cur = [b]; run = 0
# The narrow rivers and the streams, the ponds of 1950 and the lakes of later years, all north of Howard Street (data/streams_1950.json, tools/build_streams.py; 2 January 2027). A river that the simulator lays in a channel of its own
# (src/streams.h) has no strip of water here; nothing is built and no tree stands in one; the lakes dug since are left out, and the ponds that today's map has not go in with its waters.
STREAMS_1950 = json.load(open(os.path.join(ROOT, 'data/streams_1950.json')))
from scipy.spatial import cKDTree as _StreamTree
_stream_tree = _StreamTree(np.vstack([np.array(o_['pts'], float)[:, :2] for o_ in STREAMS_1950['streams']]))
def has_stream(pts_, r_=40.0): return _stream_tree.query(np.atleast_2d(np.asarray(pts_, float)))[0] < r_
_stream_last = np.concatenate([np.minimum(s_, s_[-1] - s_) < 60 for s_ in (np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.array(o_['pts'], float)[:, :2], axis=0), axis=1))] for o_ in STREAMS_1950['streams'])])      # (which of their points lie by an end of theirs)
def _off_streams(q_):
    """what of a river of the map is drawn as a strip of water here: the whole of it where no stream has a course of its own (above); else its runs of 100 m and more that go on beyond a stream's end, each from that end. Where a
    stream runs beside it, that is the river as it was in 1950, and the map's a later cut (the Skokie River south of Lake Cook Road, which had both until now). (Until 2 January 2027 it was all or nothing, by which was the more: 1.3 km of
    the Kinnickinnic, between the docks and the stream that goes on from there, would have been without water.)"""
    s_ = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q_, axis=0), axis=1))]; t_ = np.linspace(0, s_[-1], max(2, int(s_[-1] / 10) + 1)); f_ = np.stack([np.interp(t_, s_, q_[:, 0]), np.interp(t_, s_, q_[:, 1])], axis=1)
    d_, k_ = _stream_tree.query(f_); on_ = (d_ < 40) | ((d_ < 500) & ~_stream_last[k_])
    if f_[:, 1].max() >= -200 or not (d_ < 40).any(): return [q_]
    out_ = []; i_ = 0
    while i_ < len(f_):
        if on_[i_]: i_ += 1; continue
        j_ = i_
        while j_ + 1 < len(f_) and not on_[j_ + 1]: j_ += 1
        a_, b_, n_ = i_, j_, j_ + 1
        while a_ > 0 and i_ - a_ < 8 and d_[a_ - 1] < 40 and (d_[a_ - 1] < d_[a_] or d_[a_] > 12): a_ -= 1      # (back to the stream's end)
        while b_ + 1 < len(f_) and b_ - j_ < 8 and d_[b_ + 1] < 40 and (d_[b_ + 1] < d_[b_] or d_[b_] > 12): b_ += 1
        if t_[j_] - t_[i_] >= 100: m_ = (s_ > t_[a_]) & (s_ < t_[b_]); out_.append(np.vstack([f_[a_:a_ + 1], q_[m_], f_[b_:b_ + 1]]))
        i_ = n_
    return out_
def _stream_strips():
    """each stream's water with a step beside it, as outlines of 20 pieces or so"""
    for o_ in STREAMS_1950['streams']:
        q_ = np.array(o_['pts'], float); d_ = np.gradient(q_[:, :2], axis=0); d_ /= np.maximum(np.linalg.norm(d_, axis=1), 1e-9)[:, None]; n_ = np.stack([-d_[:, 1], d_[:, 0]], axis=1) * (q_[:, 3] / 2 + 1.0)[:, None]
        for k_ in range(0, len(q_) - 1, 20): e_ = slice(k_, k_ + 21); yield np.vstack([q_[e_, :2] + n_[e_], (q_[e_, :2] - n_[e_])[::-1]])
def _not_in_1950(ring_):
    """is this one of the lakes of later years"""
    c_ = ring_.mean(0); return any(np.linalg.norm(np.mean(r_['ring'], axis=0) - c_) < 60 and abs(poly_area_(np.array(r_['ring'], float)) / max(poly_area_(ring_), 1) - 1) < 0.25 for r_ in STREAMS_1950['not_in_1950'])
# watercourses are drawn like roads: the North Shore Channel
_river_of = {}          # id(piece): the piece, the whole river's points, which way its side lies at each, and from which point to which the piece runs
def _river_sides(q_):
    """at each point of a line the way to its right-hand edge, a metre off its middle: at a bend in the middle between its two lengths', so that the pieces on either side of it meet corner to corner (2 January 2027: each was squared
    off by itself, and a wedge of land stood into the river at every joint)"""
    d_ = np.diff(q_, axis=0); d_ = d_ / np.maximum(np.linalg.norm(d_, axis=1), 1e-9)[:, None]; d_ = np.stack([-d_[:, 1], d_[:, 0]], axis=1); a_, b_ = np.vstack([d_[:1], d_]), np.vstack([d_, d_[-1:]]); m_ = a_ + b_
    m_ = np.where(np.linalg.norm(m_, axis=1)[:, None] > 0.2, m_, b_); m_ /= np.linalg.norm(m_, axis=1)[:, None]; return m_ / np.maximum((m_ * b_).sum(1), 0.667)[:, None]
def _river_ring(p):
    """the outline of a river's piece, 28 m wide; where the river goes on in an outline that the map has, it reaches 12 m into that"""
    _, q_, n_, a_, b_ = _river_of[id(p)] if id(p) in _river_of else (p, p, _river_sides(p), 0, len(p) - 1); A_, B_ = list(q_[a_:b_ + 1]), list(n_[a_:b_ + 1])
    for end_, k_, step_ in ((0, a_, -1), (-1, b_, 1)):
        o_ = q_[k_]; j_ = k_ + step_; on_ = 0 <= j_ < len(q_); v_ = (q_[j_] - o_) if on_ else (o_ - q_[k_ - step_]); l_ = np.linalg.norm(v_); u_ = v_ / max(l_, 1e-9); e_ = o_ + u_ * min(12.0, l_ if on_ and l_ > 2 else 12.0)
        if not _in_water(e_): continue
        s_ = np.array([-u_[1], u_[0]]) * step_; A_.insert(0, e_) if end_ == 0 else A_.append(e_); B_.insert(0, s_) if end_ == 0 else B_.append(s_)
    A_, B_ = np.array(A_), np.array(B_); return np.vstack([A_ + B_ * 14.0, (A_ - B_ * 14.0)[::-1]])
for w in ways.values():
    if w['tags'].get('waterway') not in ('canal', 'river'): continue
    s, d = locate(w['xz'])
    if d.min() > ROAD_REACH and not in_wedge(w['xz']).any(): continue
    for pts in _off_streams(w['xz']):
        i0_ = 0; run = 0; nrm_ = _river_sides(pts)
        for i_ in range(1, len(pts)):
            run += np.linalg.norm(pts[i_] - pts[i_ - 1])
            if run > 120 or i_ == len(pts) - 1:
                p = np.array(pts[i0_:i_ + 1]); roads.append((sec_of(locate(p.mean(0))[0][0]), 4, 0, 28.0, p)); _river_of[id(p)] = (p, pts, nrm_, i0_, i_); i0_ = i_; run = 0
# Milwaukee: the streets the freeways cut, joined again, and (further down) stand-in houses on
# the ground cleared for them, from data/reconstructed_mke.json (tools/build_freeway_blocks.py).
RECON = json.load(open(os.path.join(ROOT, 'data/reconstructed_mke.json'))) if os.path.exists(os.path.join(ROOT, 'data/reconstructed_mke.json')) else {'streets': [], 'buildings': []}
for st_ in RECON['streets']:
    q_ = np.array([proj(*v) for v in st_['pts']]); n_ = max(1, int(np.linalg.norm(q_[-1] - q_[0]) / 100))
    for i_ in range(n_):
        p = np.array([q_[0] + (q_[-1] - q_[0]) * i_ / n_, q_[0] + (q_[-1] - q_[0]) * (i_ + 1) / n_]); ps, pd = locate(p.mean(0))
        if pd[0] < ROAD_REACH: roads.append((sec_of(ps[0]), 3 if st_['width'] < 11 else 2, 0, st_['width'], p))
roads.sort(key=lambda r: r[0])
for (nm_, st_), n_ in sorted(_cut_walls.items()): print('  a street cut at a landmark\'s walls: %s, %d m of it in %s' % (st_, n_, nm_))
if _under: print('  streets of the lower level not drawn (another street or a landmark lies over them): ' + ', '.join('%s %d m' % v_ for v_ in sorted(_under.items())))

# ---- water: rivers, the channel, harbours, lagoons and lakes as flat surfaces filling their outlines ----
# Outlines from today's map (natural=water rings and the rings of river relations, gathered into
# build/scene/osm_X_water.json). Ponds and basins are left out unless large: most are the
# detention ponds and golf-course water of later years. A waterway mapped only as a centre
# line (the North Shore Channel) is given an outline 28 m wide along it. Each outline is
# cut into triangles, with an apron 30 m wide outside every edge, at one level: the ground
# is lowered inside it when the world is built, so the water runs to the banks.
def _dp(p, tol):
    if len(p) < 3: return p
    keep_ = np.zeros(len(p), bool); keep_[0] = keep_[-1] = True; stack = [(0, len(p) - 1)]
    while stack:
        a_, b_ = stack.pop()
        if b_ <= a_ + 1: continue
        ch = p[b_] - p[a_]; l_ = np.linalg.norm(ch)
        d_ = np.abs((p[a_ + 1:b_] - p[a_]) @ (np.array([-ch[1], ch[0]]) / l_)) if l_ > 1e-9 else np.linalg.norm(p[a_ + 1:b_] - p[a_], axis=1)
        k_ = int(d_.argmax())
        if d_[k_] > tol: keep_[a_ + 1 + k_] = True; stack += [(a_, a_ + 1 + k_), (a_ + 1 + k_, b_)]
    return p[keep_]
def _ears(p):
    """triangles (index triples) of a simple polygon, by ear clipping"""
    n_ = len(p); idx = list(range(n_)); tris = []
    if 0.5 * (np.dot(p[:, 0], np.roll(p[:, 1], -1)) - np.dot(p[:, 1], np.roll(p[:, 0], -1))) < 0: idx.reverse()
    def cr(a_, b_, c_): return (p[b_][0] - p[a_][0]) * (p[c_][1] - p[a_][1]) - (p[b_][1] - p[a_][1]) * (p[c_][0] - p[a_][0])
    guard = 0; p = np.asarray(p, float); X_, Z_ = p[:, 0], p[:, 1]; left_ = np.ones(n_, bool)
    while len(idx) > 3 and guard < 20000:
        guard += 1; done_ = False
        for i in range(len(idx)):
            a_, b_, c_ = idx[i - 1], idx[i], idx[(i + 1) % len(idx)]
            if cr(a_, b_, c_) <= 1e-9: continue
            (xa_, za_), (xb_, zb_), (xc_, zc_) = p[a_], p[b_], p[c_]
            in_ = left_ & ((xb_ - xa_) * (Z_ - za_) - (zb_ - za_) * (X_ - xa_) >= 0) & ((xc_ - xb_) * (Z_ - zb_) - (zc_ - zb_) * (X_ - xb_) >= 0) & ((xa_ - xc_) * (Z_ - zc_) - (za_ - zc_) * (X_ - xc_) >= 0)
            in_[[a_, b_, c_]] = False
            if not in_.any(): tris.append((a_, b_, c_)); left_[idx.pop(i)] = False; done_ = True; break
        if not done_: left_[idx.pop(0)] = False                        # a degenerate corner: drop it and go on
    if len(idx) == 3: tris.append(tuple(idx))
    return tris
water_rings = []; _dockq = [np.array([proj(*v_) for v_ in q_]) for g_ in districts_1950.docks(ROOT) for q_ in g_]; _far_w = {-(700000 + i_) for i_, w_ in enumerate(L50['water']) if w_['file'] == 'ravenswood_city_1950.json'}      # (through the far ground, which every line draws, however far from its own track)
for w in ways.values():
    t = w['tags']
    if t.get('natural') != 'water' or w['id'] in WAYS_NOT_IN_1950 or len(w['xz']) < 4 or np.linalg.norm(w['xz'][0] - w['xz'][-1]) > 0.5: continue
    p = w['xz'][:-1]; ar_ = poly_area_(p); nm = t.get('name', ''); kind_ = t.get('water', '')
    big = kind_ in ('river', 'canal', 'harbour', 'lake', 'lagoon', 'oxbow') or any(k_ in nm for k_ in ('River', 'Channel', 'Harbor', 'Lagoon', 'Canal', 'Slough')) or ar_ > 30000
    if not big or ar_ < 1500 or any(k_ in nm for k_ in ('Fountain', 'Storage', 'Golf', 'Pool')): continue
    if locate(p)[1].min() > 1500 and not in_wedge(p).any() and w['id'] not in _far_w: continue
    p = _dp(np.vstack([p, p[:1]]), 1.0)[:-1]
    p = districts_1950.cut_at_docks(p, _dockq)      # (the map's, and ours of 1950 farther up the North Branch; one of those between docks itself stays as it is)
    if len(p) >= 3 and not _not_in_1950(w['xz'][:-1]): water_rings.append(p)
water_rings += [np.array(o_['ring'], float) for o_ in STREAMS_1950['ponds'] if GROUND_XZ is None]
LAKE_1950 = [np.array([proj(a_, b_) for a_, b_ in g_['poly']]) for g_ in GP_GROUNDS if g_['kind'] == 'shore' and ('Lake Michigan' in g_['name'] or 'Harbor' in g_['name'])]
water_rings += LAKE_1950
_n_outlines = len(water_rings)
_wtest = [(r_.min(0), r_.max(0), r_) for r_ in water_rings] + ([(r_.min(0), r_.max(0), r_) for r_ in _stream_strips()] if GROUND_XZ is None else [])
_wt_lo, _wt_hi = (np.array([w_[k_] for w_ in _wtest]).reshape(-1, 2) for k_ in (0, 1))
def _bodies_at(lo_, hi_): return np.nonzero((_wt_lo[:, 0] <= hi_[0]) & (_wt_hi[:, 0] >= lo_[0]) & (_wt_lo[:, 1] <= hi_[1]) & (_wt_hi[:, 1] >= lo_[1]))[0]      # those whose boxes meet this one
def _in_water(pt): return any(inside(_wtest[i_][2], pt)[0] for i_ in _bodies_at(pt, pt))
def _wet(pts):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    if not len(pts): return out
    for lo_, hi_, r_ in (_wtest[i_] for i_ in _bodies_at(pts.min(0), pts.max(0))):
        sel = (pts[:, 0] >= lo_[0]) & (pts[:, 0] <= hi_[0]) & (pts[:, 1] >= lo_[1]) & (pts[:, 1] <= hi_[1]) & ~out
        if sel.any(): out[sel] = inside(r_, pts[sel])
    return out
_LAND_W = [np.array(w_['ring'], float) for w_ in json.load(open(os.path.join(ROOT, 'data/shore_1950.json')))['waters']]
def _lands_own(p):
    # does the bare land beyond our ground have that river with an outline of its own (data/shore_1950.json, waters)? A strip laid over it too stood at another level, and the two showed in slivers (2 January 2027: the North Branch by Pulaski Road)
    p = np.asarray(p, float); k_ = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; at_ = np.linspace(0, k_[-1], int(k_[-1] / 5) + 2); q_ = np.column_stack([np.interp(at_, k_, p[:, e_]) for e_ in (0, 1)])
    for r_ in _LAND_W:
        if (q_.max(0) < r_.min(0) - 20).any() or (q_.min(0) > r_.max(0) + 20).any(): continue
        e_ = np.roll(r_, -1, 0) - r_; u_ = np.clip(((q_[:, None] - r_) * e_).sum(2) / np.maximum((e_ * e_).sum(1), 1e-9), 0, 1); d_ = np.hypot(*(r_ + e_ * u_[..., None] - q_[:, None]).transpose(2, 0, 1)).min(1)
        if (inside(r_, q_) | (d_ < 20)).mean() > 0.8: return True
    return False
_wpieces = []
for sec_, kind_, flags_, width_, p in roads:                               # waterways with no outline of their own
    if kind_ != 4 or len(p) < 2 or _in_water(p[len(p) // 2]) or _lands_own(p): continue
    _wpieces.append(np.asarray(p, float))
def _scraps(pieces, least=60.0):
    # what is left of a river that has a course of its own now (data/streams_1950.json), a nameless piece of it under a road: so short, and joined to no other water (2 January 2027: two blue patches by a road at 83.85 mi)
    group = list(range(len(pieces))); long_ = [np.hypot(*np.diff(p_, axis=0).T).sum() for p_ in pieces]; ends_ = [p_[[0, -1]] for p_ in pieces]
    for a_ in range(len(pieces)):
        for b_ in range(a_):
            if np.hypot(*(ends_[a_][:, None] - ends_[b_][None]).reshape(-1, 2).T).min() < 16: g_, h_ = group[a_], group[b_]; group = [h_ if v_ == g_ else v_ for v_ in group]
    met = lambda e_: any(((e_ > r_.min(0) - 16).all(1) & (e_ < r_.max(0) + 16).all(1)).any() and np.hypot(*(_around(r_)[:, None] - e_[None]).reshape(-1, 2).T).min() < 16 for r_ in water_rings[:_n_outlines])
    return [k_ for k_ in range(len(pieces)) if sum(long_[j_] for j_ in range(len(pieces)) if group[j_] == group[k_]) < least and not any(met(ends_[j_]) for j_ in range(len(pieces)) if group[j_] == group[k_])]
def _around(r_): q_ = np.vstack([r_, r_[:1]]); k_ = np.r_[0, np.cumsum(np.hypot(*np.diff(q_, axis=0).T))]; at_ = np.linspace(0, k_[-1], int(k_[-1] / 8) + 2); return np.column_stack([np.interp(at_, k_, q_[:, e_]) for e_ in (0, 1)])
_gone = _scraps(_wpieces)
if _gone: print('scraps of rivers left out: %d, at %s' % (len(_gone), [tuple(_wpieces[k_].mean(0).round()) for k_ in _gone]))
water_rings += [_river_ring(p_) for k_, p_ in enumerate(_wpieces) if k_ not in _gone]
wtris = []          # (section, x0, z0, x1, z1, x2, z2, index of its area)
for r_ in water_rings:
    ai = len(areas); areas.append((2, r_))
    ccw = 0.5 * (np.dot(r_[:, 0], np.roll(r_[:, 1], -1)) - np.dot(r_[:, 1], np.roll(r_[:, 0], -1))) > 0
    tl = [(r_[a_], r_[b_], r_[c_]) for a_, b_, c_ in _ears(r_)]
    for a_, b_ in zip(r_, np.roll(r_, -1, axis=0)):                        # the apron outside each edge
        e_ = b_ - a_; l_ = np.linalg.norm(e_)
        if l_ < 0.3: continue
        out_ = np.array([e_[1], -e_[0]]) / l_ * (1 if ccw else -1) * 30.0
        tl += [(a_, b_, b_ + out_), (a_, b_ + out_, a_ + out_)]
    cs_ = np.array([(a_ + b_ + c_) / 3 for a_, b_, c_ in tl]); ss_, dd_ = locate(cs_)
    for (a_, b_, c_), s_, d_ in zip(tl, ss_, dd_):
        if d_ < ROAD_REACH + 500: wtris.append((sec_of(s_), a_[0], a_[1], b_[0], b_[1], c_[0], c_[1], ai))
wtris.sort(key=lambda t_: t_[0])
print('water: %d bodies, %d triangles' % (len(water_rings), len(wtris)))

# ---- streets that carry traffic: the through streets, joined end to end by name ----
segs = {}
for w, kind, width in road_ways:
    name = w['tags'].get('name')
    if kind > 2 or not name: continue
    if locate(w['xz'])[1].min() > 650: continue
    segs.setdefault(name, []).append((w['xz'], w['tags'].get('bridge') not in (None, 'no'), kind))
paths = []
path_kind = []
for name, lst in segs.items():
    lst = [(p, b, k) for p, b, k in lst]
    while lst:
        p, b, pk = lst.pop(0); chain = [(q[0], q[1], b) for q in p]
        grew = True
        while grew:
            grew = False
            for i, (q, qb, qk) in enumerate(lst):
                head = np.array(chain[0][:2]); tail = np.array(chain[-1][:2])
                if np.linalg.norm(q[0] - tail) < 1.5: chain += [(r[0], r[1], qb) for r in q[1:]]
                elif np.linalg.norm(q[-1] - tail) < 1.5: chain += [(r[0], r[1], qb) for r in q[::-1][1:]]
                elif np.linalg.norm(q[-1] - head) < 1.5: chain = [(r[0], r[1], qb) for r in q[:-1]] + chain
                elif np.linalg.norm(q[0] - head) < 1.5: chain = [(r[0], r[1], qb) for r in q[::-1][:-1]] + chain
                else: continue
                lst.pop(i); grew = True; pk = min(pk, qk); break
        # resample every 8 m
        out = [chain[0]]
        for a, b2 in zip(chain[:-1], chain[1:]):
            l = math.hypot(b2[0] - a[0], b2[1] - a[1]); n = max(1, int(l / 8))
            for k in range(1, n + 1): out.append((a[0] + (b2[0] - a[0]) * k / n, a[1] + (b2[1] - a[1]) * k / n, b2[2] or a[2]))
        length = sum(math.hypot(b2[0] - a[0], b2[1] - a[1]) for a, b2 in zip(out[:-1], out[1:]))
        # No traffic is run along a road lying on our track. But in Milwaukee, where the track lies in the street, the cars
        # have their own lanes beside it (world_street_lane): South 5th and South 6th Streets carry their traffic (0.2.18;
        # before, a street was dropped if a quarter of it lay on the track, and those two had none).
        _os, _od = locate(np.array([(q_[0], q_[1]) for q_ in out]))
        _on = (_od < 7.0) & ~((_os > meta['street0'] - 20) & (_os < meta['street0'] + 4340)) & ~np.array([in_line_street(x_, 20) for x_ in _os], bool)
        if length > 250 and _on.mean() < 0.25: paths.append(out); path_kind.append(pk)      # (LEAST in tools/traffic_paths.py)

# ---- Milwaukee: one way for traffic from Clybourn Street down 6th Street (0.2.18) ----
# Today's map has no 6th Street from the old viaduct's south end to Clybourn Street (its viaduct of 2002 is left out), so
# the street's traffic stopped at the bridge. The way is made whole: along Clybourn Street from the west to the tracks
# at the foot of the terminal's platforms, round the corner, down the middle of the street the track lies in (the cars
# keep to their lanes beside it), over the viaduct, and on down South 6th Street as the map has it.
_S0 = meta['street0']
_ftree = cKDTree(line)
def _slat(P):
    P = np.asarray(P, float).reshape(-1, 2); _d, _k = _ftree.query(P)
    return _k * STEP, ((P - line[_k]) * np.stack([-tan_[_k, 1], tan_[_k, 0]], 1)).sum(1)      # distance along; out to the right of a northbound train
def _centre(s_):
    k_ = min(max(int(round(s_ / STEP)), 0), len(line) - 1)
    return line[k_] + np.array([-tan_[k_, 1], tan_[k_, 0]]) * -1.98                            # midway between the two tracks
_i6 = None; _cut = []
for i_, pth in enumerate(paths):
    q_ = np.array([(a_[0], a_[1]) for a_ in pth]); ss_, ll_ = _slat(q_)
    m_ = (ss_ > _S0 + 2600) & (ss_ < _S0 + 3300) & (np.abs(ll_ + 1.98) < 9)
    if m_.sum() > 20 and _i6 is None: _i6 = i_
    elif ((ss_ > _S0 + 4300) & (ss_ < _S0 + 4345) & (np.abs(ll_) < 150)).sum() > 3 and not m_.any(): _cut.append(i_)      # Clybourn Street; 6th Street north of the viaduct
_cly = [r_[4] for r_ in roads if r_[1] == 2 and len(r_[4]) > 1 and ((_slat(r_[4])[0] > _S0 + 4305) & (_slat(r_[4])[0] < _S0 + 4345)).mean() > 0.7]
if _i6 is not None and _cly:
    _cp = np.vstack(_cly); _cs, _cl = _slat(_cp)
    _sc = float(np.median(_cs[np.abs(_cl) < 30])) if (np.abs(_cl) < 30).any() else float(np.median(_cs))      # where Clybourn Street crosses the line
    # its own line west of the tracks, no further than 130 m out: the pieces that cross the line give its place and
    # direction (everything beyond the end of our line lies "at" the line's end, so other streets' pieces come in too)
    _near = _cp[(np.abs(_cl) < 60) & (np.abs(_cs - _sc) < 12)]
    _c0 = _near.mean(0); _u0 = np.linalg.svd(_near - _c0)[2][0]
    _off = np.abs((_cp - _c0) @ np.array([-_u0[1], _u0[0]]))
    _m = (_cl < -14) & (_cl > -132) & (_off < 8)
    _west = _cp[_m]; _wl = _cl[_m]
    _west = _west[np.argsort(_wl)]                                                             # from its west end towards the tracks
    k_ = min(int(round(_sc / STEP)), len(line) - 1); t_ = tan_[k_]; w_ = -np.array([-t_[1], t_[0]])      # along the line northwards; westwards
    J_ = _centre(_sc); R_ = 9.0
    new = [(float(x_), float(z_), False) for x_, z_ in _west]
    new.append(tuple((J_ + w_ * R_).tolist()) + (False,))
    for a_ in np.linspace(0, math.pi / 2, 8)[1:]:                                              # the corner, on a 9 m radius
        c_ = J_ + w_ * R_ - t_ * R_ + R_ * (math.cos(a_) * t_ - math.sin(a_) * w_); new.append((float(c_[0]), float(c_[1]), False))
    old = paths[_i6]; _os6, _ol6 = _slat(np.array([(a_[0], a_[1]) for a_ in old]))
    if _os6[0] > _os6[-1]: old = old[::-1]; _os6 = _os6[::-1]                                  # south to north
    _top = float(_os6.max())
    for s_ in np.arange(_sc - R_ - 8, _top + 4, -8.0):                                         # down the middle of the street, over the viaduct
        c_ = _centre(s_); new.append((float(c_[0]), float(c_[1]), False))
    new += [(a_[0], a_[1], a_[2]) for a_ in old[::-1]]                                         # and on down South 6th Street
    out = [new[0]]
    for a_, b_ in zip(new[:-1], new[1:]):
        l_ = math.hypot(b_[0] - a_[0], b_[1] - a_[1]); n_ = max(1, int(l_ / 8))
        for k2_ in range(1, n_ + 1): out.append((a_[0] + (b_[0] - a_[0]) * k2_ / n_, a_[1] + (b_[1] - a_[1]) * k2_ / n_, b_[2] or a_[2]))
    paths[_i6] = out; path_kind[_i6] = 0
    # the map's own Clybourn Street and 6th Street north of the viaduct end at Clybourn Street, north or east of the junction
    for i_ in sorted(_cut, reverse=True):
        q_ = paths[i_]; ss_, ll_ = _slat(np.array([(a_[0], a_[1]) for a_ in q_]))
        keep = [a_ for a_, s_, l_ in zip(q_, ss_, ll_) if s_ > _sc + 9 and abs(l_) < 150] if (np.abs(ll_[ss_ > _sc + 12]) < 60).sum() > 5 else []
        if len(keep) > 20: paths[i_] = keep
        else: del paths[i_]; del path_kind[i_]
    print('6th Street, Milwaukee: one way for traffic, %.0f m, from Clybourn Street (s = %.0f); %d other paths cut there' % (sum(math.hypot(b_[0] - a_[0], b_[1] - a_[1]) for a_, b_ in zip(out[:-1], out[1:])), _sc, len(_cut)))
else:
    print('6th Street, Milwaukee: NOT joined up (path %s, Clybourn pieces %d)' % (_i6, len(_cly)))

_stage('areas, roads, paths')
# ---- streets carried over our track ----
overs = []
for w, kind, width in road_ways:
    if w['tags'].get('bridge') in (None, 'no'): continue
    p = w['xz']
    dense = np.vstack([p[i] + (p[i + 1] - p[i]) * t for i in range(len(p) - 1) for t in np.linspace(0, 1, 12)[:, None]])
    s, d = locate(dense); k = int(d.argmin())
    # it must pass over our line: within 6 m of the centre, or (where our fitted curve lies a
    # little off the map's path, as at Green Bay Road, Lake Bluff) cross from one side to the other
    kk_ = np.clip((s / STEP).astype(int), 0, len(line) - 1); lat_ = ((dense - line[kk_]) * np.stack([-tan_[kk_, 1], tan_[kk_, 0]], axis=1)).sum(1)
    crosses_ = d[k] < 30 and lat_.min() < -2 and lat_.max() > 2 and np.ptp(s) < 120
    if not (d[k] <= 6 or crosses_) or any(abs(o[0] - s[k]) < 25 for o in overs): continue
    u = (p[-1] - p[0]) / np.linalg.norm(p[-1] - p[0])
    if abs(float(u @ tan_[min(int(s[k] / STEP), len(tan_) - 1)])) > 0.6: continue      # a street running along under the 'L' (the two-deck Wells Street bridge), not one crossing over it
    overs.append((float(s[k]), u[0], u[1], w['tags'].get('name', '')))
# Streets that were carried over the line on bridges about 1950 where today's map draws plain road, the bridge gone and the cutting under it
# filled (data/profile_1950.json, `over`, with what each rests on; the list was two places written here until 29 December 2026: College Avenue,
# on a bridge already in 1919, and Green Bay Road at Lake Bluff, 39.8 mi). The bridge is placed and turned by the street itself when the world
# is built (src/world.cpp, over_geo); here it is square to the track.
import profile_1950 as _p50o
_map_overs = list(overs)
for c_ in _p50o.load().get('over', []):
    s_, d_ = locate(np.array([proj(*c_['at'])])); k_ = min(int(s_[0] / STEP), len(tan_) - 1)
    if d_[0] > 60: continue                                                   # (not on this line)
    if any(abs(o_[0] - float(s_[0])) < 25 for o_ in _map_overs): continue     # (today's map has the bridge still)
    overs.append((float(s_[0]), float(-tan_[k_, 1]), float(tan_[k_, 0]), c_['name']))
overs.sort()

# ---- the local stations closed in 1948, and the block signals (CERA track map 1) ----
def street_s(name):
    best = None
    for w, kind, width in road_ways:
        if w['tags'].get('name') != name: continue
        s, d = locate(w['xz']); k = int(d.argmin())
        if d[k] < 12 and (best is None or d[k] < best[1]): best = (float(s[k]), d[k])
    return best[0] if best else None
stations = []
for name, kind in (('Ridge Avenue', 0), ('Asbury Avenue', 0), ('Dodge Avenue', 1), ('Crawford Avenue', 1), ('Kostner Avenue', 1), ('Oakton Street', 1), ('Main Street', 1)):
    s = street_s(name)
    if s is not None: stations.append((s, kind, name))
st = {n: s for s, k, n in stations}
stations += [(YELLOW_END - 10, 2, 'Dempster Street')]       # open in 1950: kind 2 a principal station, 3 a stop the Electroliners made, 7 a local station they ran past
# The Skokie Valley Route's stations and the Milwaukee Division's to the state line, from the
# timetable of 5 June 1949 and the places worked out in docs/north_research.md.
for name, la_, lo_, kind in (('Harmswoods', 42.0552, -87.7572, 7), ('Glenayre', 42.06870, -87.76146, 7), ('Northfield', 42.10147, -87.77135, 7), ('Northbrook', 42.13794, -87.79434, 7),
                             ('Woodridge', 42.15986, -87.80853, 7), ('Briergate', 42.17749, -87.81941, 7), ('Highmoor', 42.19980, -87.83424, 7), ('Sheridan Elms', 42.21805, -87.84631, 7),
                             ('Deerpath', 42.2465, -87.8617, 7), ('Lake Bluff', 42.2800, -87.8474, 7), ("Downey's", 42.30767, -87.84701, 7), ('North Chicago Junction', 42.31737, -87.84492, 3),
                             ('Tenth Street', 42.34134, -87.84648, 7), ('Edison Court', 42.35945, -87.84618, 3), ('Glen Flora', 42.37750, -87.84593, 7), ('Beach', 42.42098, -87.84570, 7),
                             ('Zion', 42.4510, -87.8453, 3), ('Winthrop Harbor', 42.47887, -87.84510, 7)):
    s_, d_ = locate(np.array([proj(la_, lo_)]))
    # (a station stands 45 m beyond the road it is named for, its platforms beginning at the crossing; but where that road
    # goes over the track on a bridge the station is under the bridge, its platforms either side of it: none does now. Briergate's
    # platforms lay north of Old Deerfield Road's crossing, 31.84 mi, on the photographs of 1939 to 1961 and the railroad's chart;
    # until 0.2.98 they stood under today's Deerfield Road bridge, 290 m north, which is later than the railroad)
    _ov = [o_[0] for o_ in overs if abs(o_[0] - float(s_[0])) < 60]
    stations.append((min(_ov, key=lambda v_: abs(v_ - float(s_[0]))) if _ov else float(s_[0]) + 45, kind, name))
    if _ov: print('station under the street bridge it is named for: %s at s = %.0f' % (name, stations[-1][0]))
# Wisconsin (docs/DATA.md, "State line to Milwaukee"): Kenosha and Racine, where every train
# called; the car stops in the streets of Milwaukee (kind 9) and the terminal (kind 10); and the
# local platforms between (kind 8: low platforms and a shelter), placed from the company's 1919
# photographs and the mileage list. Which locals were still served in 1950 is not known.
STREET0 = meta['street0']
for name, la_, lo_, kind in (('State Line', 42.4932, -87.8450, 8), ('McKeown Road', 42.5223, -87.8446, 8), ('Kenosha', 42.5772, -87.84215, 3), ('Birch', 42.6325, -87.8359, 8),
                             ('Berryville', 42.6533, -87.8279, 8), ('Piper', 42.6678, -87.8223, 8), ('Klinkert Road', 42.6824, -87.8169, 8), ('Taylor Avenue', 42.6987, -87.8164, 8),
                             ('Racine', 42.7193, -87.81646, 3), ('Horlicks Road', 42.7484, -87.8288, 8), ('Rapids Road', 42.7537, -87.8316, 8), ('Three Mile Road', 42.7698, -87.8395, 8),
                             ('Four Mile Road', 42.7844, -87.8466, 8), ('Five Mile Road', 42.7991, -87.8538, 8), ('Six Mile Road', 42.8138, -87.8609, 8), ('Seven Mile Road', 42.8284, -87.8681, 8),
                             ('Caledonia Road', 42.8426, -87.8750, 8), ('Oakwood', 42.8572, -87.8821, 8), ('Oak Creek', 42.8787, -87.8926, 8), ('South Milwaukee Road', 42.8937, -87.9000, 8),
                             ('Drexel', 42.9010, -87.9035, 8), ('Rawson', 42.9155, -87.9105, 8), ('College Avenue', 42.9301, -87.9176, 8), ('Grange Avenue', 42.9450, -87.9189, 8),
                             ('Oklahoma Avenue', 42.9882, -87.9186, 8), ('Harrison Street, Milwaukee', 42.99764, -87.91703, 9), ('Mitchell Street', 43.0123, -87.9168, 9),
                             ('Greenfield Avenue', 43.0170, -87.91682, 9), ('National Avenue', 43.02323, -87.91824, 9)):
    s_, d_ = locate(np.array([proj(la_, lo_)]))
    stations.append((float(s_[0]) + (45 if kind in (3, 8) else 0), kind, name))
stations.append((L - 6, 10, '6th and Michigan Streets, Milwaukee'))
# the 'L' stations between Wilson and Howard, all open in 1950: kind 4 one the North Shore trains ran past, 5 one they called at
LNAME = {'Wilson': 'Wilson Avenue', 'Howard': 'Howard Street', 'Morse': 'Morse Avenue', 'Belmont': 'Belmont Avenue', 'Sheridan': 'Sheridan Road', 'Chicago': 'Chicago Avenue', 'Roosevelt': 'Roosevelt Road', 'Adams/Wabash': 'Adams and Wabash', 'Madison/Wabash': 'Madison and Wabash',
         'Randolph/Wabash': 'Randolph and Wabash', 'State/Lake': 'State and Lake', 'Clark/Lake': 'Clark and Lake', 'Grand': 'Grand Avenue'}
stations += [(s_, 5 if n_ in ('Roosevelt', 'Adams/Wabash', 'Madison/Wabash', 'Randolph/Wabash', 'Clark/Lake', 'Merchandise Mart', 'Grand', 'Chicago', 'Belmont', 'Wilson', 'Howard') else 4, LNAME.get(n_, n_)) for n_, s_ in meta['l_stations']]
stations += [(s_, 6, n_) for n_, s_, _, _ in meta.get('alt_stations', [])]       # on the southbound line round the Loop
stations.sort()
if LINE:      # a line's own stops beyond where it leaves the main line ('L' stations: kind 5), and none of the main line's there
    # but those on the main line's own track kept past the split (Howard's platforms, to their north end)
    stations = [st_ for st_ in stations if st_[0] < SPLIT + meta.get('keep', 100.0)] + [(float(s_), meta.get('stop_kinds', {}).get(n_, 5), n_) for n_, s_ in meta.get('stops', [])]
    stations.sort()
# A local station's platforms run some 45 m either way from its mark. Where that reaches onto a
# railway bridge (Drexel stood beside its avenue, not over it) the station is moved along, the way it
# already lies from the bridge, until its platforms end 10 m clear of the span.
# (29 December 2026) The stations whose platforms the period air photographs settle are placed from their records further on
# (data/stations_1950.json, tools/stations_1950.py): neither this rule nor the next moves them.
import stations_1950 as _S50
_REC50 = _S50.load(ROOT) if not LINE else {}
_moved = []
for i_, (s_, k_, n_) in enumerate(stations):
    if s_ < HOWARD or k_ in (4, 5, 6, 10, 11) or n_ in _REC50: continue
    for kd_, a_, b_ in meta['spans']:
        if kd_ == 'bridge' and b_ - a_ < 150 and s_ + 45 > a_ and s_ - 45 < b_:
            s2_ = b_ + 55.0 if s_ >= (a_ + b_) / 2 else a_ - 55.0
            _moved.append((n_, round(s_), round(s2_))); stations[i_] = (s2_, k_, n_); break
print('stations moved clear of a bridge:', _moved)
stations.sort()
# The signals of the line north of Howard Street, each for one direction, at the places scaled off CERA Bulletin 107's track maps
# (data/cera107_track.json: maps 1 to 3, 5, 6, 18, 20, 25, 7 to 13; how each map was fitted and how sure each place is are in that
# file). Odd numbers govern northbound trains, even southbound. Automatic block signals carry number plates: Howard Street to
# 600 ft south of North Chicago Junction, 142 ft north of 22nd Street to Kenosha, Ryan to Harrison Street (Employee Time Table No. 58;
# the maps agree). Between Kenosha and Ryan, manual block: only the towers' signals (home signals either side of each railroad
# crossing, a manual-block signal, an approach signal), and at Austin and Oklahoma Avenue the absolute signals of the single track.
# The maps give the signals as they stood in January 1963: ASSUMED the same in June 1950 (the automatic signals date from 1926 and
# the track they guard did not change), which no source for 1950 confirms signal by signal.
#   (s, number plate or 0, direction +1 north / -1 south, kind 0 automatic, 1 interlocking home or absolute, 2 manual block, 3 approach)
_CERA = json.load(open(os.path.join(ROOT, 'data/cera107_track.json')))
_SIG_KIND = {'automatic': 0, 'interlocking colour light': 1, 'interlocking': 1, 'manual block': 2, 'approach': 3}
signals = []
for it_ in _CERA['items']:
    if it_['kind'] != 'signal' or it_.get('dir') not in ('N', 'S') or it_['name'].startswith('R10'): continue      # (R10 at Kenosha: not made out)
    d_ = 1 if it_["dir"] == "N" else -1; m_ = _re.match(r'\d+', it_['name'])
    if any(sg_[2] == d_ and abs(sg_[0] - it_['s']) < 15 for sg_ in signals): continue                               # two discs drawn side by side at one place (Kenosha's home and manual-block signals): one mast
    signals.append((float(it_['s']), int(m_.group(0)) if m_ and it_['type'] == 'automatic' else 0, d_, _SIG_KIND[it_['type']]))
signals.sort()
print('signals from CERA Bulletin 107: %d (%d northbound, %d southbound; %d automatic)' % (len(signals), sum(1 for sg_ in signals if sg_[2] > 0), sum(1 for sg_ in signals if sg_[2] < 0), sum(1 for sg_ in signals if sg_[3] == 0)))
if LINE: signals = [sg_ for sg_ in signals if sg_[0] < SPLIT]
GROUND_S0 = float(meta.get('ground_s0', 1e18))          # a line's own part on the ground, where streets cross it on the level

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
    if SPLIT <= s[0] < float(meta.get('ground_s0', 1e18)): continue    # a line's own part on its fill and bridges: no street crosses it on the level
    if in_line_street(float(s[0])): continue                            # (a street the track lies in: its cross streets meet it as streets do)
    cross.append((float(s[0]), best[1], best[2], best[3]))
# North of Dempster the track is gone, so today's map has no crossings to read. The through
# streets that meet the old right-of-way on the level are taken as its grade crossings.
for w, kind, width in road_ways:
    if kind > 2 or w['tags'].get('bridge') not in (None, 'no') or w['tags'].get('tunnel') not in (None, 'no'): continue
    p = w['xz']
    if locate(p)[1].min() > 400: continue
    dense = np.vstack([p[i] + (p[i + 1] - p[i]) * t for i in range(len(p) - 1) for t in np.linspace(0, 1, max(2, int(np.linalg.norm(p[i + 1] - p[i]))))[:, None]])
    s, d = locate(dense); k = int(d.argmin())
    if d[k] > 6 or ((s[k] < YELLOW_END + 20 or s[k] > STREET0 - 40) and not s[k] >= GROUND_S0) or in_line_street(s[k]): continue      # locate() measures to the nearest station, up to 5 m off the line; in the streets of Milwaukee the cross streets have no gates
    k0_, k1_ = max(k - 12, 0), min(k + 12, len(dense) - 1)
    u = (dense[k1_] - dense[k0_]) / max(np.linalg.norm(dense[k1_] - dense[k0_]), 1e-6)                  # the road's direction where it crosses
    # one per road, not one per carriageway; but a street that crosses 15 m or more further along and at another angle, by 25 degrees or more, is another road, with gates
    # of its own (Howell Avenue, at Rawson Avenue's corner, 85.1 mi: the line goes through the corner, and crosses the two 20 m apart; at Racine, 71 mi, Osborne
    # Boulevard, whose traffic waited for no train: until 0.3.0 this was so for a main street alone that met the other at more than 60 degrees)
    if any(abs(c[0] - s[k]) < 40 and (abs(c[0] - s[k]) < 15 or abs(float(u @ np.asarray(c[1]))) > 0.906) for c in cross): continue
    if any(kd_ == 'bridge' and a_ - 25 < s[k] < b_ + 25 for kd_, a_, b_ in meta['spans']): continue      # the railway bridges it there
    if any(abs(o_[0] - s[k]) < 40 for o_ in overs): continue                                              # the street bridges the railway there
    _along = abs(float(u @ tan_[min(int(s[k] / STEP), len(tan_) - 1)]))
    _near = s[d < 6.0]
    if _along > 0.8 and (_along > 0.94 or _near.max() - _near.min() > 55): continue                      # running along the line, not across it: a road laid on or beside the roadbed since. (A street that slants across in a short run is a crossing: Taylor Avenue, Racine.)
    cross.append((float(s[k]), u, max(width, 13.0), w['tags'].get('name', 'road')))
cross.sort()
# A station's platforms lie to one side of a street, not across it. (Many stations were placed by
# where their street crosses the line.) Each whose platforms would straddle a level crossing is
# moved on so that they begin just beyond the street: the far side for a northbound train. ASSUMED
# side; which side each really stood is known for few of them.
_PLAT = {2: (-125.0, -5.0), 3: (-95.0, 8.0), 7: (-95.0, 8.0), 8: (-70.0, 6.0)}       # each kind's platforms, relative to the station's place (src/sim.cpp)
# every stretch of the line a drawn street lies on, gated crossing or not (a slanting street covers more of it than its width)
_xs = []
for w, kind, width in road_ways:
    if kind > 3 or w['tags'].get('bridge') not in (None, 'no') or w['tags'].get('tunnel') not in (None, 'no'): continue
    p = w['xz']
    if len(p) < 2 or locate(p)[1].min() > 300: continue
    dense = np.vstack([p[i] + (p[i + 1] - p[i]) * t for i in range(len(p) - 1) for t in np.linspace(0, 1, max(2, int(np.linalg.norm(p[i + 1] - p[i]) / 2)))[:, None]])
    s, d = locate(dense); m_ = d < width / 2 + 3.0
    if not m_.any() or ((s[m_].min() < YELLOW_END + 20 or s[m_].max() > STREET0 - 40) and not s[m_].min() >= GROUND_S0) or in_line_street(float(s[m_].min())): continue
    if s[m_].max() - s[m_].min() > 70: continue                       # laid along the roadbed, not across it
    _xs.append((float(s[m_].min()), float(s[m_].max())))
# Where the station's own building stands as a landmark (a depot: "depot" in its record, src/depot.cpp) the
# platforms stay on the depot's side of the street, beside it: Kenosha's of 1922 stood south of 63rd Street.
import landmarks as _lmk
_DEPOT_S = []
for b_ in _lmk.load(ROOT):
    if not b_.get('depot'): continue
    s_d, d_d = locate(np.array([proj(b_['lat'], b_['lon'])]))
    if d_d[0] < 60: _DEPOT_S.append(float(s_d[0]))
_moved = []
for i_, (s_, k_, n_) in enumerate(stations):
    if k_ not in _PLAT or n_ in _REC50: continue
    dep_ = [d_ for d_ in _DEPOT_S if abs(d_ - s_) < 200]
    for _ in range(3):
        hit_ = [(c_[0] - c_[2] / 2, c_[0] + c_[2] / 2) for c_ in cross if s_ + _PLAT[k_][0] - c_[2] / 2 - 6 < c_[0] < s_ + _PLAT[k_][1] + c_[2] / 2 + 6]
        hit_ += [(a_, b_) for a_, b_ in _xs if a_ - 6 < s_ + _PLAT[k_][1] and b_ + 6 > s_ + _PLAT[k_][0]]
        if not hit_: break
        lo_, hi_ = min(h_[0] for h_ in hit_), max(h_[1] for h_ in hit_)
        s_ = lo_ - 8 - _PLAT[k_][1] if dep_ and dep_[0] < lo_ else hi_ + 8 - _PLAT[k_][0]
    if s_ != stations[i_][0]: _moved.append((n_, round(s_ - stations[i_][0]))); stations[i_] = (min(s_, L - 20), k_, n_)
stations.sort()
print('stations moved clear of their streets:', _moved)
# ---- the stations as the period air photographs have them (29 December 2026; docs/DATA.md) ----
# A station with a record in data/stations_1950.json is placed from it: each platform from where to where the photograph has
# it, on its own side of the tracks, the house or shelter on its true side, and the places where the trains stand worked out
# from the platforms. The record's places are latitudes and longitudes; they are brought onto the line as it is now, so that
# they hold when the line is moved sideways onto the photographed roadbed. tools/stations_1950.py has the rule (a platform
# keeps its length and is moved along clear of the street as the scene draws it, and of a railway bridge). A record marked
# "new" is a stop the list lacked. Every other station is as the rules above left it.
#   STATION_REC: by name, the station's row with its platforms' stretches (the generated table's trailing fields, src/scene.h)
STATION_REC = {}
if _REC50:
    # the streets on the level, as drawn: every one a platform could lie in (as _xs, and between Howard Street and Dempster Street too)
    _streets50 = _S50.roadways([(width, w['xz']) for w, kind, width in road_ways if kind <= 3 and w['tags'].get('bridge') in (None, 'no') and w['tags'].get('tunnel') in (None, 'no') and len(w['xz']) >= 2], line, STEP)
    _streets50 = [(a_, b_) for a_, b_ in _streets50 if not in_line_street(a_)]
    _bridges50 = [(a_, b_) for kd_, a_, b_ in meta['spans'] if kd_ == 'bridge' and b_ - a_ < 400]
    _s_of50 = _S50.projector(line, STEP, proj)
    for n_, rec_ in _REC50.items():
        was_ = [(i_, st_) for i_, st_ in enumerate(stations) if st_[2] == n_ and st_[0] > HOWARD]
        if not was_ and not rec_.get('new'): print('station record without a station (left out): %s' % n_); continue
        row_, notes_ = _S50.place(rec_, was_[0][1][1] if was_ else rec_['kind'], _s_of50, _streets50, _bridges50)
        if not (HOWARD < row_['s'] < L - 20): print('station record off the line (left out): %s' % n_); continue
        STATION_REC[n_] = row_
        if was_: stations[was_[0][0]] = (row_['s'], row_['kind'], n_)
        else: stations.append((row_['s'], row_['kind'], n_))
        f_ = lambda x_: '%.0f-%.0f' % x_[:2] if x_ else '-'
        print('station from its record: %-20s at %.0f%s; east %s, west %s, house %s, shelter %s, canopy %s, lot %s; southbound front %.0f' % (
            n_, row_['s'], ' (was %.0f)' % was_[0][1][0] if was_ else ' (NEW)', f_(row_['east']), f_(row_['west']), f_(row_['house']), f_(row_['shelter']), f_(row_['canopy']), f_(row_['lot']), row_['south']))
        for x_ in notes_: print('    ' + x_)
    stations.sort()
def station_row(s_, k_, n_):
    """a station of the list as tools/stations_1950.py has one: its record's row, or its place, kind and name alone"""
    return STATION_REC.get(n_) if n_ in STATION_REC and STATION_REC[n_]['s'] == s_ else {'s': s_, 'kind': k_, 'name': n_}
def station_extent(s_, k_, n_):
    """the stretch of the line a station's platforms take up (None: it has none beside the track north of Howard Street)"""
    return _S50.extent(station_row(s_, k_, n_))
# A signal's mast stands 2.9 m outside its own track (src/sim.cpp), which is where a station's platform lies. CERA's maps give a
# signal's place to some 20 m, and the stations now lie where the photographs have them: so a signal whose place falls on the
# platform of its own side of the line at a station north of Howard Street (the 2 m beyond the platform's ends counted in) is set
# just beyond the nearer end of that platform: 4 m beyond it, or 2 m where a street on the level begins nearer than that; beyond
# the other end where neither is clear. (29 December 2026: five signals, at Dempster Street, Woodridge and Tenth Street.)
def _signal_platforms(d_):
    out_ = []
    for s_, k_, n_ in stations:
        if s_ <= HOWARD: continue
        row_ = STATION_REC.get(n_)
        e_ = row_.get('east' if d_ > 0 else 'west') if row_ and row_['s'] == s_ else station_extent(s_, k_, n_)
        if e_: out_.append((float(e_[0]), float(e_[1]), n_))
    return out_
_sig_plats = {1: _signal_platforms(1), -1: _signal_platforms(-1)}; _sig_streets = _streets50 if _REC50 else []; _sig_moved = []
for i_, sg_ in enumerate(signals):
    on_ = [p_ for p_ in _sig_plats[sg_[2]] if p_[0] - 2.0 < sg_[0] < p_[1] + 2.0] if sg_[0] > HOWARD and not LINE else []      # (the main line's own stations only)
    if not on_: continue
    a_, b_, n_ = on_[0]
    for c_ in [e_ + sgn_ * gap_ for e_, sgn_ in sorted(((a_, -1), (b_, 1)), key=lambda e_: abs(e_[0] - sg_[0])) for gap_ in (4.0, 2.0)]:
        if any(p_[0] - 2.0 < c_ < p_[1] + 2.0 for p_ in _sig_plats[sg_[2]]) or any(x_ - 1.5 < c_ < y_ + 1.5 for x_, y_ in _sig_streets): continue
        if any(j_ != i_ and o_[2] == sg_[2] and abs(o_[0] - c_) < 15 for j_, o_ in enumerate(signals)): continue
        _sig_moved.append('%s %d%s at %s: %.0f to %.1f' % ('signal', sg_[1], ' northbound' if sg_[2] > 0 else ' southbound', n_, sg_[0], c_)); signals[i_] = (round(c_, 1),) + sg_[1:]; break
    else: print('NOT MOVED: signal %d at %.0f stands on the platform of %s and neither end of it is clear' % (sg_[1], sg_[0], n_))
signals.sort()
print('signals set clear of the platforms they stood on:', _sig_moved)
# a divided road is mapped as two carriageways: widen the crossing to span both
cross = [(s, u, max(w, 13.0) if w < 9.5 else w, name) for s, u, w, name in cross]

_stage('stations, signals, crossings')
# ---- buildings ----
parcels = list({r['pin']: r for f in [f_ for f_ in sorted(glob.glob(os.path.join(ROOT, 'build/scene/assessor_parcels*.csv'))) if '_west' not in f_] + (sorted(glob.glob(os.path.join(ROOT, 'build', LINE, 'assessor_parcels*.csv'))) if LINE else []) for r in csv.DictReader(open(f))}.values())
pxz = np.array([proj(float(p['lat']), float(p['lon'])) for p in parcels])
_parcel_tree = cKDTree(pxz)
# Where a building has no year on record (outside Cook County only houses have one): it is
# kept, as a guess, if the dated lots around it were mostly built on by 1950.
_dated = np.array([bool(p['year_built']) for p in parcels]); _old = np.array([bool(p['year_built']) and int(p['year_built']) <= CUTOFF_YEAR for p in parcels])
_dated_tree = cKDTree(pxz[_dated]); _dated_old = _old[_dated]
def old_district(c, lots=None):
    t_, o_ = (_dated_tree, _dated_old) if lots is None else lots[2:]
    idx = t_.query_ball_point(c, 180.0)
    return len(idx) >= 6 and o_[idx].mean() >= 0.6
# The city beyond the two bends has the county's lots from extracts of its own (build/scene/assessor_parcels_west*.csv), which are asked there and nowhere else (far_ground, below): of several lots
# at one and the same place (flats that are owned one by one) the one that is found first hangs on the whole list, and with these in the one list a hundred buildings elsewhere had changed their year or kind.
# And so the city along the Ravenswood (build/ravenswood/assessor_parcels*.csv).
def _lots_beyond(files_, in_):
    fs_ = sorted(glob.glob(os.path.join(ROOT, files_)))
    if LINE or not fs_: return None
    P_ = {p['pin']: p for p in parcels}; P_.update({r['pin']: r for f in fs_ for r in csv.DictReader(open(f))}); P_ = list(P_.values()); q_ = np.array([proj(float(p['lat']), float(p['lon'])) for p in P_])
    m_ = in_(q_); P_ = [p for p, k_ in zip(P_, m_) if k_]; q_ = q_[m_]; y_ = np.array([int(p['year_built'] or 0) for p in P_]); return P_, cKDTree(q_), cKDTree(q_[y_ > 0]), y_[y_ > 0] <= CUTOFF_YEAR
_far_lots = _lots_beyond('build/scene/assessor_parcels_west*.csv', in_bends); _raven_lots = _lots_beyond('build/ravenswood/assessor_parcels*.csv', in_raven)

# Wisconsin, where a building has no year on record (the suburbs and the country between the
# cities): three kinds of evidence, in this order.
#  1. the Milwaukee County air photograph of 1951, read by a small classifier trained where the
#     City of Milwaukee's assessor gives the year (it is right about four times in five);
#  2. the regional planning commission's outlines of the land that was urban by 1950, 1963, ...:
#     inside the 1950 outline a building is kept, inside a later one it is left out;
#  3. in country that was never classed urban it is kept (a farmstead, as likely as not).
# Whatever is kept without a year of its own carries year 0, so it can be switched off.
STATE_S = float(locate(np.array([proj(42.49315, -87.84499)]))[0][0]) if not LINE else 1e18
_ring_file = os.path.join(ROOT, 'build/wis/urban_growth.json'); _rings = []
if os.path.exists(_ring_file):
    for r_ in json.load(open(_ring_file)):
        q_ = np.array([proj(la_, lo_) for lo_, la_ in r_['ring']]); _rings.append((r_['year'], q_, q_.min(0), q_.max(0)))
def urban_year(c):
    odd = {}
    for y_, q_, lo_, hi_ in _rings:
        if lo_[0] <= c[0] <= hi_[0] and lo_[1] <= c[1] <= hi_[1] and inside(q_, np.array([c]))[0]: odd[y_] = odd.get(y_, 0) + 1
    ys = sorted(y_ for y_, n_ in odd.items() if n_ % 2)
    return ys[0] if ys else None
def urban_years(pts):                                                # the same for many places at once (0: none)
    odd = {}; out = np.zeros(len(pts), int)
    for y_, q_, lo_, hi_ in _rings:
        m_ = (pts >= lo_).all(1) & (pts <= hi_).all(1)
        if m_.any(): odd.setdefault(y_, np.zeros(len(pts), bool))[m_] ^= inside(q_, pts[m_])
    for y_ in sorted(odd, reverse=True): out[odd[y_]] = y_
    return out
PHOTO = {}
_photo_file = os.path.join(ROOT, 'build/wis/photo1951.csv'); _photo_new = os.path.join(ROOT, 'build/air/scores/mke1951.csv')
if os.path.exists(_photo_new):                 # tools/photo_survey.py: the same question, better answered (95% and 99% right on plain blocks, against 89% and 80%)
    for r_ in csv.DictReader(open(_photo_new)):
        if not r_['year'] and r_['p_outline']: PHOTO[int(r_['id'])] = float(r_['p_outline'])
elif os.path.exists(_photo_file):
    for r_ in csv.DictReader(open(_photo_file)):
        if not r_['assessor_year']: PHOTO[int(r_['osm_id'])] = float(r_['p_stood_1951'])
wis_count = {}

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
brail = in_area(cen) | in_lost_park(cen) | _in_polys([p_ for _, p_ in _P50_VIEW], cen)   # (_P50_VIEW: the outlines as thinned for the scene, which reach past the map's own here and there) today's map has buildings where the tracks and yards of 1950 lay; and none of ours belong in a cemetery or a park, or are the own buildings of a park of after 1950
brail &= np.array([w['id'] not in PARKS50['keep_buildings'] for w in cands])      # (two lakefront mansions and their coach house of the 1900s, in such a park now)
# the tall buildings of the Loop have models of their own (data/skyline.json): nothing generic where one stands
# Every tier a landmark stands on counts (a works or a terminal stands on several), and a building whose outline runs
# into one goes as well as one whose centre lies in it: since the landmarks stand on their own ground (0.2.40), what
# overlapped them shows.
LANDMARKS = []; _LMB = []
import landmarks as _lm
for b_ in _lm.load(ROOT):
    x_, z_ = proj(b_['lat'], b_['lon'])
    if b_.get('walls'): continue                                     # (its true plan is in WALLS)
    for t_ in b_['tiers']:
        if float(t_['from_m']) > 0.5: continue
        cx_, cz_, hx_, hz_ = x_ + float(t_.get('offset_east_m', 0) or 0), z_ + float(t_.get('offset_south_m', 0) or 0), float(t_['ew_m']) / 2, float(t_['ns_m']) / 2
        LANDMARKS.append((cx_, cz_, hx_ + 6, hz_ + 6)); _LMB.append((cx_ - hx_ + 0.5, cz_ - hz_ + 0.5, cx_ + hx_ - 0.5, cz_ + hz_ - 0.5))
_LMB = np.array(_LMB)
# A landmark's own grounds where the record gives them ("grounds": a box about it, as an air photograph shows its lawns):
# no other building and no tree stands in them. Applied once all else is placed, so nothing else in the scene moves.
GROUNDS = []
for b_ in _lm.load(ROOT):
    g_ = b_.get('grounds')
    if not g_: continue
    x_, z_ = proj(b_['lat'], b_['lon']); x_ += float(g_.get('offset_east_m', 0) or 0); z_ += float(g_.get('offset_south_m', 0) or 0)
    GROUNDS.append((b_['name'], x_ - float(g_['ew_m']) / 2, z_ - float(g_['ns_m']) / 2, x_ + float(g_['ew_m']) / 2, z_ + float(g_['ns_m']) / 2))
def in_grounds(q):
    q = np.asarray(q, float).reshape(-1, 2); m = np.zeros(len(q), bool)
    for _, x0, z0, x1, z1 in GROUNDS: m |= (q[:, 0] > x0) & (q[:, 0] < x1) & (q[:, 1] > z0) & (q[:, 1] < z1)
    return m
_LMK = np.array(LANDMARKS, float).reshape(-1, 4)
def on_landmarks(pts):                                               # is each place on a landmark's ground?
    pts = np.asarray(pts, float).reshape(-1, 2); out = in_walls(pts)
    for i_ in range(0, len(pts), 4000): out[i_:i_ + 4000] |= (np.abs(pts[i_:i_ + 4000, None] - _LMK[None, :, :2]) < _LMK[None, :, 2:]).all(2).any(1)
    return out
def on_landmark(c): return bool(on_landmarks(c)[0])
_WALLS_IN = [np.vstack([q_ + (np.roll(q_, -1, axis=0) - q_) * t_ for t_ in np.linspace(0, 1, 12, endpoint=False)]) for _, _, q_, _ in WALLS]
def overlaps_landmark(p):
    p = np.asarray(p, float).reshape(-1, 2); lo_, hi_ = p.min(0), p.max(0)
    for i_ in np.where((_WLO <= hi_ - 0.6).all(1) & (_WHI >= lo_ + 0.6).all(1))[0]:      # (more than 0.6 m into its walls: today's outlines and the measured ones agree to that)
        q_, e_ = WALLS[i_][2], _WALLS_IN[i_]
        s_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in np.linspace(0, 1, 12, endpoint=False)])
        if (inside(q_, s_) & (_to_edge(q_, s_) > 0.6)).any() or (inside(p, e_) & (_to_edge(p, e_) > 0.6)).any(): return True
    if not len(_LMB): return False
    m_ = (_LMB[:, 0] < hi_[0]) & (_LMB[:, 2] > lo_[0]) & (_LMB[:, 1] < hi_[1]) & (_LMB[:, 3] > lo_[1])
    for bx0, bz0, bx1, bz1 in _LMB[m_]:
        if ((p[:, 0] > bx0) & (p[:, 0] < bx1) & (p[:, 1] > bz0) & (p[:, 1] < bz1)).any(): return True
        if inside(p, np.array([[bx0, bz0], [bx1, bz0], [bx1, bz1], [bx0, bz1]])).any(): return True
    return False
_n_overlap = 0
# Where the 'L' turns a right angle (north along Sedgwick, west along North Avenue, north again up
# Sheffield: 7.9 to 9.3 miles) the view ahead runs straight out of a strip only 520 m wide, and its
# edge showed from the train. There buildings are taken 1000 m out. tools/air_photos.py has the same.
CORNER_S0, CORNER_S1, CORNER_REACH = 12700.0, 14950.0, 1000.0
# East of the 'L' from Granville to Loyola (14.3 to 15.2 mi) the blocks between the track and the lake were built up
# with apartment buildings by the 1920s and largely rebuilt in the 1960s (four-plus-ones, towers on Sheridan Road).
# The rule for a rebuilt North Side lot passes over most of them: it asks for older buildings round about, and for a
# lot under 2500 m2. From the train coming down to Loyola that ground, to the south-east, stood nearly empty. There
# every later building on the east side stands for a building of the period, whatever stands round it and up to 6000 m2,
# unless the 1938 air photograph shows its lot open. ASSUMED: what stood on each lot; three and four storeys.
# The university's own ground beside the station is left as the 1938 photograph shows it, mostly open (its fields):
# only today's buildings with a roof on the photograph stand there. (0.2.22 put invented buildings on it; the owner
# had them taken out in 0.2.23: it should be left open.)
LOYOLA_S0, LOYOLA_S1 = 23000.0, 24520.0
def east_at_loyola(c, s):
    if s >= SPLIT or not LOYOLA_S0 <= s <= LOYOLA_S1: return False
    k = min(int(s / STEP), len(line) - 1); return bool((c - line[k]) @ np.array([-tan_[k, 1], tan_[k, 0]]) > 0)
def reach_of(c, s):
    if in_strip(c)[0] or in_valley(c): return 1e9
    return near_reach(c, s)
def in_valley(c_, v_=[np.array(proj(*VALLEY_STRIP[0])), np.array(proj(*VALLEY_STRIP[1]))]):
    if LINE: return False      # (Milwaukee's valley is the main line's: on another line its 1,190 houses stood in the last section's list, 65 miles off)
    d_ = v_[1] - v_[0]; t_ = np.clip(((np.asarray(c_, float) - v_[0]) @ d_) / (d_ @ d_), 0, 1); return bool(np.linalg.norm(np.asarray(c_, float) - (v_[0] + t_ * d_)) < VALLEY_STRIP[2])
def in_valleys(pts, v_=[np.array(proj(*VALLEY_STRIP[0])), np.array(proj(*VALLEY_STRIP[1]))]):      # the same for many places at once
    if LINE: return np.zeros(len(pts), bool)
    d_ = v_[1] - v_[0]; t_ = np.clip(((pts - v_[0]) @ d_) / (d_ @ d_), 0, 1); return np.linalg.norm(pts - (v_[0] + t_[:, None] * d_), axis=1) < VALLEY_STRIP[2]
FAR_LEAST = 55.0; FAR_OUT = float(meta.get('far', 0))                                 # along a line of its own (tools/build_line.py, `far`): farther than this from its track the same holds as beyond the bends (0: nowhere)
def far_ground(c, s, d): return d > FAR_OUT if FAR_OUT else bool(in_wedge(c)[0]) and d > near_reach(c, s)      # is a place in the city beyond the two bends, farther off than anything stands elsewhere? (tools/view_ground.py)
def near_reach(c, s):                                                # (the reach without the strips)
    k = min(int(s / STEP), len(line) - 1); side_ = np.sign((c - line[k]) @ np.array([-tan_[k, 1], tan_[k, 0]]))
    if off_ground(c)[0]: return 0.0
    base = LINE_REACH if s >= SPLIT else BLD_REACH if s > HOWARD else CORNER_REACH if CORNER_S0 <= s <= CORNER_S1 else BLD_REACH_CITY
    return OPEN_REACH if any(a <= s <= b and sd == side_ for a, b, sd in open_spans) else base
def near_reaches(pts, ss):                                           # the reach without the strips, for many places at once
    k = np.minimum((ss / STEP).astype(int), len(line) - 1); rel_ = pts - line[k]; side_ = np.sign(rel_[:, 0] * -tan_[k, 1] + rel_[:, 1] * tan_[k, 0])
    out = np.where(ss >= SPLIT, LINE_REACH, np.where(ss > HOWARD, BLD_REACH, np.where((CORNER_S0 <= ss) & (ss <= CORNER_S1), CORNER_REACH, BLD_REACH_CITY))).astype(float)
    for a, b, sd in open_spans: out[(a <= ss) & (ss <= b) & (sd == side_)] = OPEN_REACH
    out[off_ground(pts)] = 0.0; return out
# Other track a building must stand clear of: the southbound line round the Loop and every
# branch, yard and railroad track drawn (src/gen/branches.cpp, made before this by
# tools/build_branches.py), with room for a structure's walks and a station's platforms.
import re as _re
_src = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read(); _i = _src.index('static const float alt[]')
_alt = np.array(_re.findall(r'-?\d+\.\d+', _src[_i:_src.index('};', _i)]), float).reshape(-1, 3)[:, [0, 2]]
_altl = _alt; _alt = np.vstack([_alt[:-1] + (_alt[1:] - _alt[:-1]) * t_ for t_ in (0, 0.5)])
_rsrc = [open(f_).read() for f_ in (os.path.join(ROOT, 'src/gen/branches.cpp'), os.path.join(ROOT, 'src/gen/rails_%s.cpp' % LINE)) if os.path.exists(f_)]      # (and those a line has of its own: tools/line_rails.py)
_bp = np.array([[float(a_), float(b_), int(k_)] for r_ in _rsrc for a_, b_, k_ in _re.findall(r'\{(-?\d+\.\d+)f, (-?\d+\.\d+)f, -?\d+\.\d+f, -?\d+, -?\d+, (\d+)\}', r_)])
_bk = _bp[:, 2].astype(int); _bp = _bp[(_bk & 8192) == 0]; _bk = _bk[(_bk & 8192) == 0]      # (track in tunnel, flag 8192, is under the ground: nothing stands clear of it)
near_alt = Near(_alt, 12.0); near_steel = Near(_bp[(_bk & 1) == 1][:, :2], 12.0); near_track = Near(_bp[:, :2], 12.0)
near_cut = Near(_bp[(_bk & 4096) != 0][:, :2], 22.0) if (_bk & 4096).any() else None      # an open cut (the subway incline): its banks are 10 m wide
def on_other_track(pts):
    pts = np.asarray(pts, float).reshape(-1, 2)
    out = (near_alt.dist(pts) < 8.0) | (near_steel.dist(pts) < 7.0) | (near_track.dist(pts) < 5.5)
    if near_cut is not None: out |= near_cut.dist(pts) < 20.0
    return out
# Our own passing tracks and crossovers north of Howard Street (tools/cera_tracks.py) are in that list too, and a building
# keeps clear of them as of any track. The power company's towers do not keep 5.5 m from them: a crossover lies between
# the two main tracks, west of the towers, and a passing track of the Skokie Valley lies beyond the tower strip and crosses
# it only in its turnouts, which cera_tracks.tower_blocked tests for by the track's own distance from the main.
import cera_tracks as _cera
if not LINE:
    _own_pts, _own_rows = _cera.own_points({'ROOT': ROOT, 'STEP': STEP, 'line': line, 'right': np.stack([-tan_[:, 1], tan_[:, 0]], axis=1), 'sb': tracks[:, 3]})
    _own_near = Near(_own_pts, 12.0); _notown = _own_near.dist(_bp[:, :2]) > 0.7
else: _own_rows = []; _own_near = None; _notown = np.ones(len(_bp), bool)
# Nor is one of the freight tracks (tools/freight_tracks.py) a bar to a tower while it still lies in our own track bed: the first metres of a track
# leaving one of ours (the West Line at 42.15 mi runs 120 m before it is clear of our northbound track), a crossover, a track crossing ours. The
# strip stands 5.6 m from our northbound track itself. Only those tracks' own points are taken out, so no other track's tower is touched.
if not LINE:
    _fbed = _ft.in_bed_points(ROOT)
    if len(_fbed): _n0 = int(_notown.sum()); _notown &= Near(_fbed, 12.0).dist(_bp[:, :2]) > 0.7; print('side-track points that are freight tracks still in our own track bed (no bar to a tower of the strip): %d' % (_n0 - int(_notown.sum())))
near_steel_twr = Near(_bp[_notown & ((_bk & 1) == 1)][:, :2], 12.0); near_track_twr = Near(_bp[_notown][:, :2], 12.0)
print('side-track points that are our own passing tracks and crossovers (no bar to a tower of the strip): %d of %d' % ((~_notown).sum(), len(_bp)))
def tower_on_track(pts, s, lat, half):
    pts = np.asarray(pts, float).reshape(-1, 2)
    out = (near_alt.dist(pts) < 8.0) | (near_steel_twr.dist(pts) < 7.0) | (near_track_twr.dist(pts) < 5.5)
    if near_cut is not None: out |= near_cut.dist(pts) < 20.0
    return bool(out.any()) or _cera.tower_blocked(_own_rows, s, lat, half)
# How near to a track a building of the map may stand: one rule by the kind of track, the same wherever on the line it lies (30 December 2026; docs/DATA.md, "The
# large buildings beside the 'L'"). Until then the middle of an outline had to lie 9 m from our tracks, and its walls 1.5, 4, 6, 7.5, 8, 7, 5.5 or 20 m from one track
# or another, by stretches of the line; and what fell out by it fell out without a word, the most of it real buildings hard against the structure.
#  - The 'L', on its structure or its bank (ours to the junction past Howard Street, the southbound line round the Loop, the Evanston branch, the other companies'
#    lines): the city's buildings backed right onto it. None nearer than L_OFF to the middle of a track, nor between its tracks; a wall nearer than L_WALL is set back to that,
#    against the structure (today's outlines, and our tracks, from the map, are good to a metre or two).
#  - A track on the ground (a yard's, a siding's, another railroad's) and the open cut of the subway's incline, whose own walls stand 3.05 m from the middle of its
#    tracks: none nearer than TRACK_OFF.
#  - The North Shore's own line on the ground, with its fence and its poles beside it: OWN_OFF from the running tracks and SIDING_OFF from the passing tracks and
#    crossovers, as it was.
#  - The stations of the 'L' as they are drawn (src/sim.cpp, sidePlatform; src/world.cpp, build_old_platforms; src/ev_stations.cpp): a wall is set back to behind a
#    platform, and round the station house and the stairs that stand out behind it.
L_OFF, L_WALL, TRACK_OFF, OWN_OFF, SIDING_OFF = 1.5, 3.0, 3.0, 7.5, 5.5
_l_end = meta.get('cta_end', HOWARD + 100)                          # as far along our own line as it is the 'L': to where it comes down off the bank past Howard Street, or to Linden Avenue
def _rgt(t_): return np.stack([-t_[..., 1], t_[..., 0]], axis=-1)   # to the right of a direction (x east, z south)
def _dirs(v_): return v_ / np.maximum(np.linalg.norm(v_, axis=-1, keepdims=True), 1e-9)
def _thick(a_, b_, step_):                                          # points along lengths of track, from a to b, no more than step_ apart
    n_ = np.maximum(np.ceil(np.linalg.norm(b_ - a_, axis=1) / step_).astype(int), 1); i_ = np.repeat(np.arange(len(n_)), n_)
    return a_[i_] + (b_ - a_)[i_] * ((np.arange(len(i_)) - np.repeat(np.cumsum(n_) - n_, n_) + 0.5) / n_[i_])[:, None]
def _beside(a_, b_, in_, out_, more_=0.3):                          # the ground along lengths of track from in_ to out_ metres to the right of it (less than 0: to the left): four corners each
    d_ = _dirs(b_ - a_); a_, b_, r_ = a_ - d_ * more_, b_ + d_ * more_, _rgt(d_); return np.stack([a_ + r_ * in_, b_ + r_ * in_, b_ + r_ * out_, a_ + r_ * out_], axis=1)
def _lengths(q_): k_ = np.linalg.norm(np.diff(q_, axis=0), axis=1) < 1.5 * STEP; return q_[:-1][k_], q_[1:][k_]      # (not over the jump where an outer track begins)
_kl = min(int(_l_end / STEP) + 1, len(line)); _own_right = line[:_kl]; _own_left = line[:_kl] + _rgt(tan_[:_kl]) * tleft[:_kl, None]
_br = []
for r_ in _rsrc: _o0 = len(_br); _br += [[float(a_), float(b_), int(n_) + (_o0 if int(n_) >= 0 else 0), int(k_)] for a_, b_, n_, k_ in _re.findall(r'\{(-?\d+\.\d+)f, (-?\d+\.\d+)f, -?\d+\.\d+f, (-?\d+), -?\d+, (\d+)\}', r_)]
_br = np.array(_br)
_lk = np.nonzero(_br[:, 2] >= 0)[0]; _ln = _br[_lk, 2].astype(int); _lf = _br[_lk, 3].astype(int); _lu = ((_lf | _br[_ln, 3].astype(int)) & 8192) == 0; _ba, _bb, _lf = _br[_lk[_lu], :2], _br[_ln[_lu], :2], _lf[_lu]      # the side tracks, length by length (none in tunnel)
_f_nsl, _f_ev, _f_l = (_lf & 524288) != 0, (_lf & 1048576) != 0, (_lf & 1) == 1      # (tools/build_branches.py: the North Shore's own track beyond the junction, the Evanston branch's, a side track on steel)
_f_sid = _own_near.dist((_ba + _bb) / 2) < 0.7 if _own_near is not None else np.zeros(len(_ba), bool)
_bank = _f_nsl & (np.linalg.norm(_ba - line[min(int(HOWARD / STEP), len(line) - 1)], axis=1) < 100); _f_l |= _bank; _f_nsl &= ~_bank      # (the North Shore's own too, as long as it lies on the 'L's bank)
if LINE: _f_l &= ~_f_ev                                             # (its own tracks are the line itself here)
else: _f_l |= _f_ev
_f_gr = ~(_f_l | _f_ev | _f_nsl | _f_sid)
_la, _lb = [np.vstack(v_) for v_ in zip(_lengths(_own_right), _lengths(_own_left), _lengths(_altl), (_ba[_f_l], _bb[_f_l]))]; _near_l = Near(_thick(_la, _lb, 1.0), 12.0)
_near_ground = Near(_thick(_ba[_f_gr], _bb[_f_gr], 1.0), 12.0); _near_nsl = Near(_thick(_ba[_f_nsl], _bb[_f_nsl], 1.0) if LINE else [], 12.0); _near_sid = Near(_bp[_own_near.dist(_bp[:, :2]) <= 0.7][:, :2] if _own_near is not None else [], 12.0)
# the ground kept clear, in pieces of four corners: beside each track of the 'L', and at each station. A platform as it is drawn reaches 4.7 m from the middle of the
# track before it, its canopy's edge 5 m; the covered stairs behind it 7.2 m, as far as 19 m either way from its middle, and the house 9.55 m
_clear = [_beside(_la, _lb, -L_WALL, L_WALL)]; _stairs = []
def _side_platform(q_, at_, side_, parts_=((-7.5, 7.5, 9.7), (-19.2, -7.5, 7.35), (7.5, 19.2, 7.35)), long_=50.0):      # q_: the middle of the track beside it, point by point; at_: the station's place, metres along that; parts_: what stands behind it, from where to where and how far out
    u_ = np.concatenate([[0.0], np.linalg.norm(np.diff(q_, axis=0), axis=1).cumsum()]); xz_ = lambda s_: np.stack([np.interp(s_, u_, q_[:, 0]), np.interp(s_, u_, q_[:, 1])], axis=-1)
    if long_: e_ = xz_(at_ + np.linspace(-long_, long_, 26)); _clear.append(_beside(e_[:-1], e_[1:], 0, side_ * 5.1))
    for a_, b_, o_ in parts_: m_ = at_ + (a_ + b_) / 2; c_, d_ = xz_(m_), _dirs(xz_(m_ + 2.0) - xz_(m_ - 2.0)) * (b_ - a_) / 2; _clear.append(_beside((c_ - d_)[None], (c_ + d_)[None], 0, side_ * o_, 0))
_ev_src = open(os.path.join(ROOT, 'src/ev_stations.cpp')).read() if LINE else ''      # the Evanston branch's stations have houses of their own: those of 1910 east of the tracks, a stair to either platform; at two of 1931 the house under the tracks is wider than they are
_ev_house = {n_: tuple(map(float, v_.split(','))) for n_, v_ in _re.findall(r'(\w+)_H = \{((?:-?[\d.]+, ){3}-?[\d.]+)', _ev_src)}; _ev_num = {n_: float(v_) for n_, v_ in _re.findall(r'\b((?:SB|CE)_\w+) = (-?[\d.]+)', _ev_src)}
def _house_ground(h_):                                               # a house of a line's record, the ground it stands on and half a metre round it: its front's middle, the way it looks, its width and depth
    d_ = np.array({'north': (0.0, -1.0), 'south': (0.0, 1.0), 'east': (1.0, 0.0), 'west': (-1.0, 0.0)}[h_['faces']]); u_, f_ = _rgt(d_) * (h_['width'] / 2 + 0.5), np.array(proj(*h_['front'])) + d_ * 0.5; b_ = f_ - d_ * (h_['depth'] + 1.0); return np.array([[f_ - u_, f_ + u_, b_ + u_, b_ - u_]])
for s_, k_, n_ in stations:
    _rst = next((r_ for r_ in LREC.get('stations', []) if s_ >= SPLIT and np.linalg.norm(np.array(proj(*r_['at'])) - line[min(int(s_ / STEP), len(line) - 1)]) < 90), None)
    if _rst:                                                        # as its record has it (src/gen/l_stations.cpp): a platform outside each track from end to end, with the stairs at its back (6.25 m out), or an island between them; and its house
        i_ = int(s_ / STEP); a_ = max(0, i_ - 15); m_, e_ = np.array(proj(*_rst['at'])), [np.array(proj(*_rst['platforms'][v_])) for v_ in 'ab']; l_ = float(max(np.linalg.norm(v_ - m_) for v_ in e_))
        if _rst['platforms']['kind'] == 'side':
            for q_, sd_ in ((_own_right[a_:i_ + 16], 1), (_own_left[a_:i_ + 16], -1)): _side_platform(q_, s_ - a_ * STEP, sd_, ((-l_ - 3.0, l_ + 3.0, 6.4),), 0)      # (3 m beyond its ends: at Damen a house's eaves reached over the corner of one)
        _clear += [_house_ground(h_) for h_ in (_rst['house'], dict(_rst['house'], **_rst['house'].get('wing') or {})) if h_]
        continue
    if k_ == 6:                                                     # round the Loop southbound: a platform outside that track, and one outside the Inner Loop's, 4 m to the other side of it
        u_ = np.concatenate([[0.0], np.linalg.norm(np.diff(_altl, axis=0), axis=1).cumsum()]); a_ = float(np.interp((s_ - meta['alt'][0]) / (meta['alt'][1] - meta['alt'][0]) * (len(_altl) - 1), np.arange(len(_altl)), u_))
        _side_platform(_altl, a_, -1); _side_platform(_altl + 4.0 * _rgt(_dirs(np.gradient(_altl, axis=0))), a_, 1)
    elif k_ in (4, 5, 11) and s_ < _l_end:
        i_ = int(s_ / STEP); t_ = np.sort(np.append(tracks[i_, :3][tracks[i_, :3] < 900], 0.0)); a_ = max(0, i_ - 15)
        near_, off_ = _own_right[a_:i_ + 16], _own_left[a_:i_ + 16]; at_ = s_ - a_ * STEP; h_ = _ev_house.get(n_.split()[0].upper())
        if LINE and n_ == 'South Boulevard': _side_platform(near_, at_, 1, ((_ev_num['SB_FRONT'], _ev_num['SB_BACK'], 4.4),), 0); _side_platform(near_, at_, -1, ((_ev_num['SB_FRONT'], _ev_num['SB_BACK'], 10.7),), 0)
        elif LINE and n_ == 'Central Street': _side_platform(near_, at_, 1, ((_ev_num['CE_BACK'], _ev_num['CE_FRONT_W'], _ev_num['CE_E'] + 0.2),), 0); _side_platform(near_, at_, -1, ((_ev_num['CE_BACK'], _ev_num['CE_FRONT_W'], 0.2 - _ev_num['CE_W']),), 0)
        elif n_ != LNAME['Roosevelt'] and len(t_) > 1 and np.diff(t_).max() >= 5.4: continue      # (an island platform between two of its tracks)
        elif h_: _side_platform(near_, at_, 1, ((h_[0] - 0.2, h_[1] + 0.2, h_[3] + 0.2), (h_[1] + 1.3, h_[1] + 14.2, 6.4))); _side_platform(off_, at_, -1, (((h_[0] + h_[1]) / 2 + 2.8, (h_[0] + h_[1]) / 2 + 15.7, 6.4),))
        else: _side_platform(near_, at_, 1); _side_platform(off_, at_, -1)
for v_ in _re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, -?[\d.]+f, ([\d.]+)f, -?\d+, (\d+)\}', open(os.path.join(ROOT, 'src/gen/old_stations.cpp')).read()):      # the old lines' stations: a platform about its own middle line, a stair straight out behind it, 3 m from its first end
    a_, b_, h_, f_ = np.array([[float(v_[0]), float(v_[1])]]), np.array([[float(v_[2]), float(v_[3])]]), float(v_[4]) + 0.3, int(v_[5]); e_ = a_ + (b_ - a_) * np.linspace(0, 1, 13)[:, None]; _clear.append(_beside(e_[:-1], e_[1:], -h_, h_, 0.1))
    if f_ & 16 and f_ & 6: d_ = _dirs(b_ - a_); o_ = (h_ + 12.3) * (-1 if f_ & 2 else 1); _stairs.append(((a_ + d_ * 3.0)[0], d_[0], _beside(a_ - d_ * 9.0, a_ + d_ * 4.1, 0, o_, 0)[0], _beside(a_ + d_ * 1.9, a_ + d_ * 15.0, 0, o_, 0)[0]))
_clear = np.vstack(_clear); _clear_tree = cKDTree(_clear.mean(1)); _clear_r = float(np.linalg.norm(_clear - _clear.mean(1)[:, None], axis=2).max())
def _round(p_, step_): return np.vstack([_thick(p_, np.roll(p_, -1, axis=0), step_), p_])      # points round an outline no more than step_ apart, and its corners
def _corners(q_, by_=0.1):                                          # an outline without the points that stand no more than by_ from the line it is drawn by without them (from its westernmost corner on, by a slant no street has, so that it begins at the same one in both lines' runs: the branch's scene knows the main line's buildings by their first corner)
    q_ = np.roll(q_, -int(np.argmin(q_ @ (1.0, 0.37))), axis=0); r_ = np.vstack([q_, q_[:1]]); m_ = int(np.argmax(((q_ - q_[0]) ** 2).sum(1))); keep_ = {0, m_}; todo_ = [(0, m_), (m_, len(q_))]
    while todo_:
        a_, b_ = todo_.pop()
        if b_ - a_ < 2: continue
        d_, e_ = r_[b_] - r_[a_], r_[a_ + 1:b_] - r_[a_]; o_ = np.linalg.norm(e_ - np.clip(e_ @ d_ / max(float(d_ @ d_), 1e-9), 0, 1)[:, None] * d_, axis=1); k_ = a_ + 1 + int(np.argmax(o_))
        if o_.max() > by_: keep_.add(k_); todo_ += [(a_, k_), (k_, b_)]
    return q_[sorted(keep_)]
def _turn(p_): return 0.5 * float(np.dot(p_[:, 0], np.roll(p_[:, 1], -1)) - np.dot(p_[:, 1], np.roll(p_[:, 0], -1)))      # its area, less than 0 the other way round
def _without(p_, r_):
    """an outline less what of it lies in a piece of ground of four corners: the largest part left of it"""
    if (p_.max(0) <= r_.min(0)).any() or (p_.min(0) >= r_.max(0)).any(): return p_
    back_ = _turn(p_) < 0; p_ = p_[::-1] if back_ else p_; r_ = r_[::-1] if _turn(r_) < 0 else r_; l_ = np.linalg.norm(np.roll(r_, -1, axis=0) - r_, axis=1); e_ = _dirs(np.roll(r_, -1, axis=0) - r_); n_ = _rgt(e_); q_ = []
    for a_, b_ in zip(p_, np.roll(p_, -1, axis=0)):                 # its walls, parted where they cross the edges of the piece
        f_, g_ = ((a_ - r_) * n_).sum(1), ((b_ - r_) * n_).sum(1); q_ += [a_] + [a_ + (b_ - a_) * t_ for t_ in sorted(f_[k_] / (f_[k_] - g_[k_]) for k_ in range(4) if f_[k_] * g_[k_] < 0)]
    q_ = np.array(q_); m_ = (q_ + np.roll(q_, -1, axis=0)) / 2; in_ = (((m_[:, None] - r_) * n_).sum(2) > 1e-3).all(1); n_ = len(q_)
    if not in_.any(): return p_[::-1] if back_ else p_
    if in_.all(): return p_[:0]
    def at_(v_): u_ = np.clip(((v_ - r_) * e_).sum(1), 0, l_); k_ = int(np.argmin(np.linalg.norm(v_ - r_ - u_[:, None] * e_, axis=1))); return k_ + u_[k_] / l_[k_]      # how far round the piece a point on its edge is
    runs_ = []; out_ = []                                           # the lengths of wall outside it, from where they leave it to where they come to it again
    for i_ in np.nonzero(~in_ & np.roll(in_, 1))[0]:
        j_ = i_ + 1
        while not in_[j_ % n_]: j_ += 1
        runs_.append((at_(q_[i_]), at_(q_[j_ % n_]), [q_[k_ % n_] for k_ in range(i_, j_ + 1)]))
    while runs_:                                                    # ... each joined to the next one back round its edge, and that to the next, till it closes
        first_, end_, pts_ = runs_.pop(0)
        while True:
            far_ = [(end_ - s_) % 4 for s_, _, _ in runs_] + [(end_ - first_) % 4]; k_ = int(np.argmin(far_)); c_ = math.ceil(end_ - 1e-9) - 1
            while c_ > end_ - far_[k_] + 1e-9: pts_.append(r_[c_ % 4]); c_ -= 1      # (round its corners)
            if k_ == len(runs_): break
            _, end_, more_ = runs_.pop(k_); pts_ += more_
        out_.append(np.array(pts_))
    q_ = max(out_, key=poly_area); return q_[::-1] if back_ else q_
def set_back(p_):
    """an outline with what of it stands too near the 'L', or on a station's ground, cut away (as it is, where nothing does; None where too little is left)"""
    c_ = p_.mean(0); far_ = float(np.linalg.norm(p_ - c_, axis=1).max()); q_ = p_
    for k_ in _clear_tree.query_ball_point(c_, far_ + _clear_r): q_ = _without(q_, _clear[k_]) if len(q_) > 2 else q_
    for o_, d_, near_, on_ in _stairs:                              # (a stair, with the ground between it and the platform's end; where the middle of the outline is on that side, with the ground on the other)
        if len(q_) > 2 and np.linalg.norm(o_ - c_) < far_ + 20.0: q_ = _without(q_, near_ if (c_ - o_) @ d_ > 0 else on_)
    if q_ is p_: return p_
    return _corners(q_) if len(q_) > 2 and poly_area(q_) >= max(14.0, 0.4 * poly_area(p_)) else None
_rail_r = float(np.abs(tleft).max())
def _rail_out(margin): return math.hypot(_rail_r + margin, 12.0)     # a place farther than this from our line is not on it by `margin` (on_railway)
def too_near(p_, c_, s_, far_=None):
    """why an outline of the map may not stand where it does, by the rule above ('' where it may). far_: how far its middle is from our line, the
    North Shore's own track, its passing tracks, the 'L' and the tracks on the ground, where that is known: most lie so far off that no wall need be measured"""
    if far_ is not None:
        r_ = float(np.linalg.norm(p_ - c_, axis=1).max()) + 0.01
        if (s_ < _l_end or far_[0] > r_ + _rail_out(9.0)) and far_[1] > r_ + OWN_OFF and far_[2] > r_ + SIDING_OFF and far_[3] > r_ + 30.0 and far_[4] > r_ + TRACK_OFF: return ''
    four_ = np.vstack([p_ + (np.roll(p_, -1, axis=0) - p_) * t_ for t_ in (0, 0.25, 0.5, 0.75)])
    if s_ >= _l_end and (on_railway(c_, 9.0)[0] or on_railway(four_, OWN_OFF).any()) or (_near_nsl.dist(four_) < OWN_OFF).any() or (_near_sid.dist(four_) < SIDING_OFF).any(): return "on the North Shore's own track on the ground, or within %.1f m of it" % OWN_OFF
    if _near_l.dist(c_)[0] < np.linalg.norm(p_ - c_, axis=1).max() + 30.0:
        all_ = _round(p_, 1.0)
        if (_near_l.dist(all_) < L_OFF).any() or (on_railway(all_, L_OFF) & (locate(all_)[0] < _l_end)).any(): return "nearer than %.1f m to a track of the 'L', or between its tracks" % L_OFF
    return 'nearer than %.0f m to a track on the ground' % TRACK_OFF if (_near_ground.dist(four_) < TRACK_OFF).any() else ''
# What the scans of the districts (beside the 'L', the Menomonee valley: tools/districts_1950.py) found wrong: outlines of today's map later than 1950, or whose place one of a file's
# buildings takes; those hard by a track, with no year, that the photograph of 1938-39 has; and ground that was built on then and open in 1950.
L_OUT = {**{w_['way']: "its place is taken by %s of %s (%s)" % (w_['no'], w_['file'], w_['why'].split(':')[0]) for w_ in L50['replaced']}, **{w_['way']: 'later than 1950: %s (%s)' % (w_['what'], w_['by']) for w_ in L50['later']}}
_L_KIND = {'store': STORE, 'flat': FLAT, 'apartment': APARTMENT, 'industrial': INDUSTRIAL, 'garage': GARAGE, 'civic': CIVIC, 'house': HOUSE}
L_SEEN = {w_['way'] for w_ in L50['seen']}; L_LOTS = [(b_['what'], np.array([proj(*v_) for v_ in b_['poly']])) for b_ in L50['lots']]; L_BARE = [np.array([proj(*v_) for v_ in b_['poly']]) for b_ in L50['lots'] if b_.get('bare')]; L_LOG = []; _l_in = []
L_RE = {(k_, r_[k_]): r_ for r_ in L50['redrawn'] for k_ in ('way', 'works', 'house') if k_ in r_}      # (storeys or a kind put right: by way of the map, or by line of data/works_1951.json, data/houses_1951.json)
# A trailer camp of 1950 where today's map has a park of long mobile homes, in the same rows: each is drawn as a trailer of the time, 8 by 2.5 m and as high as a garage, at its own place.
_CAMPS = [np.array([proj(a_, b_) for a_, b_ in ((c_['box'][0], c_['box'][2]), (c_['box'][0], c_['box'][3]), (c_['box'][1], c_['box'][3]), (c_['box'][1], c_['box'][2]))]) for c_ in L50['camps']]
_L50_XZ = [np.array([proj(*v_) for v_ in b_['poly']]) for b_ in L50['buildings'] if b_['file'] == 'data/valley_1951.json']; L_VAL = {}
def in_camp(c_): return any(inside(q_, np.asarray(c_, float)[None])[0] for q_ in _CAMPS)
def trailer(p_):
    e_ = np.roll(p_, -1, axis=0) - p_; u_ = e_[int(np.linalg.norm(e_, axis=1).argmax())]; u_ = u_ / np.linalg.norm(u_); v_ = np.array([-u_[1], u_[0]]); m_ = (p_.min(0) + p_.max(0)) / 2
    return np.array([m_ + u_ * a_ + v_ * b_ for a_, b_ in ((-4.0, -1.25), (4.0, -1.25), (4.0, 1.25), (-4.0, 1.25))])
def _over(p_):                                                      # points spread over an outline
    g_ = np.stack(np.meshgrid(*[np.linspace(a_, b_, 15)[1:-1] for a_, b_ in zip(p_.min(0), p_.max(0))]), axis=-1).reshape(-1, 2); return g_[inside(p_, g_)]
def _share(p_, q_):                                                 # how much of an outline lies in another
    if (p_.min(0) >= q_.max(0)).any() or (p_.max(0) <= q_.min(0)).any(): return 0.0
    g_ = _over(p_); return float(inside(q_, g_).mean()) if len(g_) else 0.0
_LLO, _LHI, _GLO, _GHI = (np.array([f_(q_, axis=0) for q_ in v_]).reshape(-1, 2) for v_ in ([q_ for _, q_ in L_LOTS], L_BARE) for f_ in (np.min, np.max))
def on_lot(p_):
    lo_, hi_ = p_.min(0), p_.max(0)                                  # (only those whose box meets the outline's are looked at)
    for i_ in np.nonzero((lo_ < _LHI).all(1) & (hi_ > _LLO).all(1))[0]:
        if max(_share(p_, L_LOTS[i_][1]), _share(L_LOTS[i_][1], p_)) > 0.3: return L_LOTS[i_][0]
    k_ = np.nonzero((lo_ <= _GHI).all(1) & (hi_ >= _GLO).all(1))[0]
    if len(k_): r_ = _round(p_, 2.0)
    return 'bare ground' if any(inside(L_BARE[i_], r_).any() for i_ in k_) else None      # (bare: no corner of a stand-in on it, and no tree)
# Microsoft's footprints fill in where the map had no buildings (tools/msbf_fill.py). Where it has got them since, the building stood there twice, once by either outline (some 1,700 on
# the Evanston line): the map's own stands for it, whatever the rules below make of it.
_mp = [w['xz'][:-1] for w in cands if w['tags'].get('source') != 'microsoft_buildings' and len(simplify(w['xz'][:-1])) <= 48] if any(w['tags'].get('source') == 'microsoft_buildings' for w in cands) else []
_mpc = np.array([q_.mean(0) for q_ in _mp]).reshape(-1, 2); _mpr = np.array([np.linalg.norm(q_ - q_.mean(0), axis=1).max() for q_ in _mp]); _mp_tree = cKDTree(_mpc) if _mp else None; _mp_big = np.nonzero(_mpr > 60)[0].tolist()
def mapped_too(p_):
    if _mp_tree is None: return False
    c_ = p_.mean(0); r_ = float(np.linalg.norm(p_ - c_, axis=1).max()); g_ = _over(p_); m_ = np.zeros(len(g_), bool)
    for k_ in _mp_tree.query_ball_point(c_, r_ + 60.0) + _mp_big:
        if np.linalg.norm(_mpc[k_] - c_) < _mpr[k_] + r_: m_ |= inside(_mp[k_], g_)
    return bool(len(g_)) and float(m_.mean()) >= 0.4
import sources as SRC
# The photo survey's verdicts (tools/photo_survey.py): for each outline, how sure each period air
# photograph is that a roof of that outline is on it, and that the ground at its middle is roofed.
SURVEY = {}
for _src in ('cook1938', 'lake1946', 'lake1961', 'kenosha1937'):
    for _f in [os.path.join(ROOT, 'build/air/scores', _src + e_ + '.csv') for e_ in ('_more', '_ravenswood', '')]:      # (_more, _ravenswood: outlines asked about since, by the readings learned then: tools/photo_survey.py more)
        if os.path.exists(_f):
            SURVEY.setdefault(_src, {}).update({int(r_['id']): (float(r_['p_outline']) if r_['p_outline'] else None, float(r_['p_ground']) if r_['p_ground'] else None, float(r_.get('later_share') or 0)) for r_ in csv.DictReader(open(_f))})
# How high the larger buildings of Cook County stand, by the state survey's lidar of 2022, and those of Milwaukee County, by the county's of 2010, and the City of Chicago's year for each (data/roof_heights.csv, tools/roof_heights.py); and the tall
# ones of today that were looked at one by one on the photograph of 1938-39 (data/tall_1950.json): those that stood though no record says so, those that did not though one does. Until 31
# December 2026 nothing was drawn with more than twelve storeys, and some sixty towers of our own day without a year on record stood among the rest as blocks of twelve, by the age of their district.
ROOF = {int(r_['way']): (float(r_['height_m']), int(r_['city_year'])) for r_ in csv.DictReader(open(os.path.join(ROOT, 'data/roof_heights.csv')))}
TALL = json.load(open(os.path.join(ROOT, 'data/tall_1950.json'))); TALL_STOOD = {b_['way']: b_ for b_ in TALL['stood']}; TALL_LATER = {b_['way']: b_ for b_ in TALL['later']}; TALL_M = 22.0; TALL_STOOD.update({b_['way']: b_ for b_ in L50['stood']})      # (and those along the Ravenswood that were looked at: data/ravenswood_city_1950.json)
def true_levels(typ_, levels_, h_):
    '''Rows of windows enough to stand as high as the building does: a storey is drawn 3.1 m high, a works' 5.5 m (src/buildings.cpp). A low block keeps its storeys, which one can count, unless it would stand far too low or too high.'''
    st_ = 5.5 if typ_ == INDUSTRIAL else 3.1; now_ = levels_ * st_
    if h_ >= TALL_M: return max(1, min(45, int(round(h_ / st_))))
    if h_ >= 10 and now_ < 0.7 * h_: return max(levels_, int(round(h_ / (st_ * 1.2))))
    if h_ >= 4 and now_ > 1.35 * h_: return max(1, int(round(h_ / (st_ * 1.05))))
    return levels_
def survey(src, wid):
    v = SURVEY.get(src, {}).get(wid); return v if v else (None, None, 0.0)
survey_count = {}
# Racine from the Sanborn fire-insurance map of 1933 (tools/sanborn_racine.py): every building it colours within reach
_sb = os.path.join(ROOT, 'data/sanborn_racine_1933.json'); SANBORN = []
if os.path.exists(_sb):
    for b_ in json.load(open(_sb))['buildings']: SANBORN.append((np.array([proj(*v) for v in b_['poly']]), b_['material'], b_['area']))
_sb_c = np.array([q_[0].mean(0) for q_ in SANBORN]) if SANBORN else np.zeros((0, 2)); _sb_tree = cKDTree(_sb_c) if SANBORN else None
def on_sanborn(c, area):
    return _sb_tree is not None and len(_sb_tree.query_ball_point(c, max(7.0, math.sqrt(area) / 2 + 3.0))) > 0
rows = []; blds = []; _cand_dump = []
_s50b = on_shore50(np.array(cen)) if len(cen) else np.zeros(0, bool)
# What can be asked of all the buildings of the map at once is, by their middles (350,000 of them: one by one it took most of eight minutes until 31 December 2026)
_c_near = near_reaches(cen, bs); _c_wedge = in_wedge(cen); _c_raven = in_raven(cen) & ((bd > _c_near) if not LINE else (bs >= SPLIT)); _c_reach = np.where(in_strip(cen) | in_valleys(cen), 1e9, _c_near)
_c_in = (bd <= _c_reach) & ~brail & ~_s50b; _c_in[_c_in] = ~on_landmarks(cen[_c_in]); _ix_in = np.nonzero(_c_in)[0]
def _of_all(f_, none_=1e9):                                          # a measure of the middles of those that are looked at, in the places of all
    out_ = np.full(len(cen), none_); out_[_ix_in] = f_(cen[_ix_in]); return out_
_far_nsl, _far_sid, _far_l, _far_gr = (_of_all(n_.dist) for n_ in (_near_nsl, _near_sid, _near_l, _near_ground))
_far_alt, _far_steel, _far_track, _far_cut = (_of_all(n_.dist) if n_ is not None else np.full(len(cen), 1e9) for n_ in (near_alt, near_steel, near_track, near_cut))
_far_clear = _of_all(lambda q_: _clear_tree.query(q_)[0]); _far_stair = _of_all(lambda q_: np.linalg.norm(q_[:, None] - np.array([o_[0] for o_ in _stairs])[None], axis=2).min(1)) if _stairs else np.full(len(cen), 1e9)
_c_urban = np.zeros(len(cen), int); _ix_wis = _ix_in[bs[_ix_in] > STATE_S]; _c_urban[_ix_wis] = urban_years(cen[_ix_wis]); _c_camp = np.zeros(len(cen), bool)
for q_ in _CAMPS: _c_camp |= inside(q_, cen)
_c_pd, _c_pk = _parcel_tree.query(cen)
for j_ in _ix_in:
    w, c, s, d = cands[j_], cen[j_], bs[j_], bd[j_]
    if overlaps_landmark(w['xz'][:-1]): _n_overlap += 1; continue
    t = w['tags']; bt = t['building']
    p = simplify(w['xz'][:-1])
    if len(p) < 3 or len(p) > 48: continue
    valley_ = d > _c_near[j_] and in_valley(c)
    if valley_ and any(_share(q_, p) > 0.1 or _share(p, q_) > 0.1 for q_ in _L50_XZ): L_VAL['a traced building stands there'] = L_VAL.get('a traced building stands there', 0) + 1; continue
    # (as near a track as nothing stood until the rule above, which is why no survey of the photographs has judged it)
    r_ = float(np.linalg.norm(p - c, axis=1).max()) + 0.01; close_ = False      # (by its middle and its reach: only what may lie near a track is measured wall by wall)
    if d <= r_ + _rail_out(6.0) or _far_alt[j_] <= r_ + 8.0 or _far_steel[j_] <= r_ + 7.0 or _far_track[j_] <= r_ + 5.5 or _far_cut[j_] <= r_ + 20.0:
        four_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in (0, 0.25, 0.5, 0.75)]); close_ = bool(on_railway(four_, 6.0).any() or on_other_track(four_).any())
    lot_ = on_lot(p)
    near_ = too_near(p, c, s, (d, _far_nsl[j_], _far_sid[j_], _far_l[j_], _far_gr[j_])); q_ = p if near_ or (_far_clear[j_] > 3 * r_ + _clear_r and _far_stair[j_] > 3 * r_ + 20.0) else set_back(p)
    if q_ is None: near_ = "too little of it clear of the 'L' and its stations"
    elif q_ is not p: L_LOG.append((w['id'], p, q_)); p = q_
    area = poly_area(p)
    if area < 14: continue
    camp_ = bool(_c_camp[j_]) and area < 150
    if camp_: p = trailer(p); area = poly_area(p)
    lots_ = None if d <= _c_near[j_] or not _c_wedge[j_] else _raven_lots if _c_raven[j_] else _far_lots
    if lots_ and (area < 55 or bt in ('garage', 'garages', 'shed', 'carport')): continue      # (the city beyond the two bends has none: they stand under three metres high, a kilometre and more off)
    pdist, k = lots_[1].query(c) if lots_ else (_c_pd[j_], _c_pk[j_]); k = int(k); pdist = float(pdist)
    par = (lots_[0] if lots_ else parcels)[k] if pdist < 32 else None
    year = int(par['year_built']) if par and par['year_built'] else 0
    # The map's own date (start_date) where the record gives none; and where it is later than the scene, over the record, which may be the old building's on a lot built on anew
    # (30 December 2026: the Sheraton Grand of 1992, a parking house of 1980 and some eighty more had been taken for buildings of 1950). The photograph is asked as for any other date.
    sd_ = _re.search(r'1[5-9]\d\d|20\d\d', t.get('start_date', '')); mapped_ = int(sd_.group()) if sd_ and (not year or int(sd_.group()) > CUTOFF_YEAR) else 0; year = mapped_ or year
    # Where neither the county nor the map has a year, the City of Chicago's own (data/roof_heights.csv); of the tall ones, what was found by looking (data/tall_1950.json)
    high_, city_ = ROOF.get(w['id'], (0.0, 0)); tall_ = TALL_STOOD.get(w['id'])
    if tall_: high_ = tall_.get('height_m', high_); year = year if 0 < year <= CUTOFF_YEAR else tall_['year']
    elif not year and city_: year = city_
    pyear = year
    cls = par['class'] if par else ''
    stories = par['type_or_stories'] if par else ''
    typeKnown = False; levels = 0
    garage = bt in ('garage', 'garages', 'shed', 'carport') or area < 55 or camp_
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
    storeys_ = 0
    try: storeys_ = int(float(t.get('building:levels', 0)))
    except ValueError: pass
    if storeys_ > 0 and not garage: levels = min(45, storeys_)
    # Wisconsin's records call nearly every lot a house (Kenosha's have 78 shops in 19,648 lots), so its shops, garages and works stood
    # there as houses up to 160 m long. An outline larger than any house there is a shop or a garage, a very large one a works.
    if typ == HOUSE and area > 330 and s > STATE_S: typ = STORE if area < 900 else INDUSTRIAL; survey_count['Wisconsin, a "house" of more than 330 m2: a shop or a works'] = survey_count.get('Wisconsin, a "house" of more than 330 m2: a shop or a works', 0) + 1
    if high_ and not garage:
        if typ == INDUSTRIAL and high_ >= 36: typ = STORE                         # (a club, a hall, offices in a warehouse's class: no works stands so high)
        levels = true_levels(typ, levels, high_)
        if levels > 5 and typ in (HOUSE, FLAT): typ = APARTMENT                   # (the assessor's class for flats that are owned one by one is a house's)
    if ('way', w['id']) in L_RE: o_ = L_RE['way', w['id']]; levels = o_.get('levels', levels); typ = _L_KIND[o_['type']] if o_.get('type') else typ
    material = {'Frame': 1, 'Stucco': 2}.get(par['ext_wall'] if par else '', 0)
    # No assessor's record (everything outside Cook County: Lake County and Wisconsin), so no wall material: every house came
    # out brick. The 1940 Census of Housing, the one that asked, found wood the exterior of about four dwellings in five in
    # these states outside the big city (brick about one in eight, stucco the rest): a house with no record is given a wall
    # in those proportions.
    if (par is None or not par.get('ext_wall')) and typ == HOUSE and unproj(*p.mean(0))[0] > 42.1525:      # (0.2.32: Wisconsin's parcel records give no wall either)
        h_ = (zlib.crc32(('wall %d' % w['id']).encode()) & 0xffff) / 65536.0
        material = 1 if h_ < 0.80 else 2 if h_ < 0.88 else 0
    if typ == GARAGE: material = 1
    rect = rectness(p)
    # confidence that this stands for a real building of about 1950 (5 is kept for hand-built models)
    why = ''; tag = SRC.OUTLINE_TODAY | (SRC.RECORD_TYPE if (par and (cls or stories or par.get('ext_wall'))) else 0)
    lat_ = unproj(c[0], c[1])[0]
    # the period photograph that covers this outline, the year it was flown, and its verdicts
    ph_src = 'cook1938' if lat_ < 42.1535 else 'lake1946' if lat_ < 42.4925 else 'kenosha1937' if lat_ < 42.5880 else None
    ph_year = {'cook1938': 1938, 'lake1946': 1946, 'kenosha1937': 1937}.get(ph_src, 0)
    p_out, p_gnd, later_ = survey(ph_src, w['id']) if ph_src else (None, None, 0.0)
    big = area > 1500
    # 'seen' asks more where the outlines about it are nearly all later than the photograph (ground
    # then open: a postwar subdivision), since one outline in twenty there is passed in error
    seen = p_out is not None and p_out >= (0.85 if later_ >= 0.7 else 0.6 if big else 0.5) and (p_gnd or 0) >= 0.4; unseen = p_out is not None and p_out < 0.25
    if ph_src == 'kenosha1937': seen = seen and p_out >= 0.7; unseen = p_out is not None and p_out < 0.15       # coarser photographs, right 87% of the time: asked for more
    if near_: conf, why = 0, 'dropped: ' + near_
    elif w['id'] in L_OUT: conf, why = 0, 'dropped: ' + L_OUT[w['id']]
    elif valley_ and not 0 < year <= CUTOFF_YEAR: conf, why = 0, 'dropped: far down the Menomonee valley, no year of 1950 or before on record: the traced buildings of 1951 stand there (data/valley_1951.json)'
    elif w['id'] in TALL_LATER: conf, why = 0, 'dropped: later than 1950: ' + TALL_LATER[w['id']]['why']
    elif not year and s <= STATE_S and (high_ >= TALL_M or storeys_ >= 9): conf, why = 0, 'dropped: %s high today, no year on any record and not on the photograph of 1938-39: later than 1950' % ('%.0f m' % high_ if high_ >= TALL_M else '%d storeys' % storeys_)
    elif t.get('source') == 'microsoft_buildings' and mapped_too(p): conf, why = 0, "dropped: Microsoft's outline of a building that the map has by its own"
    elif lot_: conf, why = 0, 'dropped: on ground that was open in 1950: %s' % lot_
    elif close_ and (t.get('railway') or bt in ('train_station', 'signal_box', 'transportation')): conf, why = 0, "dropped: the railway's own of today, beside its tracks (the stations of 1950 are modelled)"
    elif close_ and not year and p_out is None and PHOTO.get(w['id']) is None and w['id'] not in L_SEEN:
        conf, why = 0, 'dropped: no year, hard by a track, and not looked for on a photograph of the period yet'      # (what stands there today is as like as not a relay house, a shed or a new block; tools/photo_survey.py judges it when it is next run)
    elif t.get('name') in BUILDINGS_NOT_IN_1950:
        conf, why = 0, 'dropped: built %d (known), not on the record' % BUILDINGS_NOT_IN_1950[t['name']]
    elif w['id'] in LATER_WAYS:
        conf, why = 0, 'dropped: later than 1950 by the file of the landmark beside it (%s)' % LATER_WAYS[w['id']]
    elif year and year <= (1950 if _c_raven[j_] else CUTOFF_YEAR):
        conf = 4 if typeKnown and rect > 0.8 and typ in (HOUSE, FLAT, GARAGE) else 3; tag |= SRC.WRITTEN if mapped_ else SRC.RECORD
        if seen and year < ph_year: tag |= SRC.AIR
        elif unseen and year < ph_year: survey_count['dated before the photograph, not found on it (kept: the record stands)'] = survey_count.get('dated before the photograph, not found on it (kept: the record stands)', 0) + 1
    elif year and ph_year and p_out is not None and p_out >= (0.9 if later_ >= 0.7 else 0.6) and (p_gnd or 0) >= 0.5 and typ != GARAGE and 40 < area < 2500 and s > 10900:
        # The record dates today's building after 1950, yet a roof of this very outline is on the
        # photograph: the lot was built on, and much as now. Today's outline stands in for it.
        why = 'stand-in: built %d by the record, but a roof of this outline is on the %d air photograph' % (year, ph_year)
        conf, year, material = 1, 0, 0; levels = min(levels or 2, 4)
        tag = SRC.OUTLINE_TODAY | SRC.AIR | SRC.INVENTED
        survey_count['dated after 1950, its outline on the photograph: a stand-in'] = survey_count.get('dated after 1950, its outline on the photograph: a stand-in', 0) + 1
    elif year and 11000 < s < HOWARD and 40 < area < 2500 and typ != GARAGE and bt not in ('parking', 'garage', 'garages') and old_district(c, lots_):
        # The North Side was built up long before 1950: a lot rebuilt since, among older buildings,
        # held a building then. A flat or a small apartment block of the period stands on its
        # footprint (brick, three storeys, four at most), undated so it can be switched off.
        why = 'stand-in: North Side lot rebuilt in %d, a building of the period in its place' % year
        _y = year
        conf, year, material = 1, 0, 0
        typ, levels = (FLAT, 3) if area < 450 else (APARTMENT, max(3, min(levels or 3, 4)))
        tag = SRC.OUTLINE_TODAY | SRC.DISTRICT | SRC.ASSUMED | SRC.INVENTED
        if p_gnd is not None and (p_gnd >= 0.5 or (p_out or 0) >= 0.5):
            tag = SRC.OUTLINE_TODAY | SRC.DISTRICT | SRC.AIR | SRC.INVENTED; why += '; the lot is roofed on the 1938 air photograph'
            survey_count['North Side lot rebuilt since 1950: roofed on the photograph (kept)'] = survey_count.get('North Side lot rebuilt since 1950: roofed on the photograph (kept)', 0) + 1
        elif p_gnd is not None and p_gnd < 0.3 and (p_out or 0) < 0.3:
            conf, why = 0, 'dropped: built %d; the lot was open ground on the 1938 air photograph' % _y
            survey_count['North Side lot rebuilt since 1950: open ground on the photograph (dropped)'] = survey_count.get('North Side lot rebuilt since 1950: open ground on the photograph (dropped)', 0) + 1
    elif year and 40 < area < 6000 and typ != GARAGE and bt not in ('parking', 'garage', 'garages') and east_at_loyola(c, s):
        if p_gnd is not None and p_gnd < 0.3 and (p_out or 0) < 0.3:
            conf, why = 0, 'dropped: built %d; the lot was open ground on the 1938 air photograph' % year
        else:
            why = 'stand-in: lot east of the L at Loyola rebuilt in %d, a building of the period in its place' % year
            conf, year, material = 1, 0, 0
            typ, levels = (FLAT, 3) if area < 450 else (APARTMENT, 3 if area < 900 else 4)
            tag = SRC.OUTLINE_TODAY | SRC.DISTRICT | SRC.ASSUMED | SRC.INVENTED
            survey_count['east of the L at Loyola, rebuilt since 1950: a stand-in'] = survey_count.get('east of the L at Loyola, rebuilt since 1950: a stand-in', 0) + 1
    elif mapped_ > CUTOFF_YEAR and PHOTO.get(w['id'], 0.0) >= 0.65:      # (Milwaukee's photograph of 1951, whose verdicts are asked for below where there is no year, stands over the map's date as the others do)
        why = 'stand-in: built %d, but a roof of this outline is on the 1951 air photograph' % year; conf, year, material = 1, 0, 0; levels = min(levels or 2, 4); tag = SRC.OUTLINE_TODAY | SRC.AIR | SRC.INVENTED
    elif year: conf = 0
    elif s > STATE_S:
        ph = PHOTO.get(w['id']); uy = None if ph is not None else int(_c_urban[j_]) or None
        if ph is not None:
            if ph >= 0.65: conf, year, why = 2, 1951, 'kept: shows on the 1951 air photograph'; tag |= SRC.AIR
            elif ph >= 0.5: conf, why = 1, 'kept, undated: doubtful on the 1951 air photograph'; tag |= SRC.AIR
            else: conf, why = 0, 'dropped: not on the 1951 air photograph'
        elif seen: conf, why = 2, 'kept: no year, a roof of this outline is on the %d air photograph' % ph_year; tag |= SRC.AIR; survey_count['no year: on the photograph (kept)'] = survey_count.get('no year: on the photograph (kept)', 0) + 1
        elif on_sanborn(c, area): conf, why = 2, 'kept: no year, a building stands here on the 1933 fire-insurance map'; tag |= SRC.MAP; survey_count['no year: on the 1933 fire-insurance map of Racine (kept)'] = survey_count.get('no year: on the 1933 fire-insurance map of Racine (kept)', 0) + 1
        elif uy is not None and uy <= 1950: conf, why = (2 if area < 1500 else 1), 'kept, undated: district urban by %d' % uy; tag |= SRC.DISTRICT
        elif uy is not None: conf, why = 0, 'dropped: district became urban by %d' % uy
        elif area < 1500 and unseen: conf, why = 0, 'dropped: no year, open country, not on the %d air photograph' % ph_year; survey_count['no year: not on the photograph (dropped)'] = survey_count.get('no year: not on the photograph (dropped)', 0) + 1
        elif area < 1500:
            conf, why = 1, 'kept, undated: open country, taken as a farmstead'; tag |= SRC.ASSUMED
            if typ in (STORE, INDUSTRIAL): typ, levels = HOUSE, 2        # (by its size alone it had been a brick shop, in a field)
        else: conf, why = 0, 'dropped: large, no year, open country'
        wis_count[why.split(':')[0] + (': ' + why.split(': ')[1].split(' by ')[0] if ': ' in why else '')] = wis_count.get(why.split(':')[0] + (': ' + why.split(': ')[1].split(' by ')[0] if ': ' in why else ''), 0) + 1
    elif seen and s > 10900:
        conf, why = 2, 'kept: no year, a roof of this outline is on the %d air photograph' % ph_year; tag |= SRC.AIR
        survey_count['no year: on the photograph (kept)'] = survey_count.get('no year: on the photograph (kept)', 0) + 1
    elif unseen and s > 10900:
        conf, why = 0, 'dropped: no year, not on the %d air photograph' % ph_year
        survey_count['no year: not on the photograph (dropped)'] = survey_count.get('no year: not on the photograph (dropped)', 0) + 1
    elif s < BUILT_UP_BEFORE_S or s >= SPLIT: conf = 2 if typeKnown or bt != 'yes' else 1; tag |= SRC.DISTRICT
    elif s > NORTH_S0 and area < 1500 and old_district(c, lots_): conf = 2 if typeKnown or bt != 'yes' else 1; tag |= SRC.DISTRICT
    else: conf = 0
    lat, lon = unproj(c[0], c[1])
    rows.append((w['id'], '%.6f' % lat, '%.6f' % lon, year or '', cls, TYPE_NAMES[typ], levels, int(area), conf,
                 (why or ('kept' if conf else ('dropped: built %d' % year if year else 'dropped: no year, district not built up by 1950'))) + (" (the year, %d, is the map's own)" % mapped_ if mapped_ else ''), SRC.text(tag)))
    if conf and not (year and year <= CUTOFF_YEAR) and any(inside(q_, c)[0] for q_ in YARDS50_XZ):
        conf, why = 0, 'dropped: on the rail yards west of State of 1950, built since'
        rows[-1] = rows[-1][:8] + (0, why, '')
    if conf and (not year or mapped_) and GRANT_PARK_BOX[0] < lat < GRANT_PARK_BOX[2] and GRANT_PARK_BOX[1] < lon < GRANT_PARK_BOX[3]:
        conf, why = 0, 'dropped: in Grant Park or the Illinois Central yard, no year (park buildings of 1950 are modelled by hand)'
        rows[-1] = rows[-1][:8] + (0, why, '')
    _cand_dump.append((w['id'], pyear, conf, tag, typ, p))
    # (0.2.31) A house kept as a stand-in (dated later by the record, or undated, but roofed on the air photograph) had its
    # wall set back to brick above, which outside Cook County undid the rule for houses with no assessor's record: around
    # Racine 1,066 houses of 1,112 came out brick. The rule is applied again here.
    if (par is None or not par.get('ext_wall')) and typ == HOUSE and unproj(*p.mean(0))[0] > 42.1525:      # (0.2.32: Wisconsin's parcel records give no wall either)
        h_ = (zlib.crc32(('wall %d' % w['id']).encode()) & 0xffff) / 65536.0
        material = 1 if h_ < 0.80 else 2 if h_ < 0.88 else 0
    if conf: blds.append((sec_of(s), typ, levels, material, conf, year, zlib.crc32(str(w['id']).encode()) & 0xffff, p, tag))
    if conf and (close_ or mapped_): _l_in.append(p)
for i_, sh_ in enumerate(YARDS50['sheds']):                                   # the yards' freight houses
    p = np.array([proj(*v) for v in sh_['poly']]); c = p.mean(0); s_ = float(locate(c)[0][0]); lat, lon = unproj(c[0], c[1])
    rows.append((-(90000 + i_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[INDUSTRIAL], 1, int(poly_area(p)), 2, 'stand-in: %s on the 1938 air photograph' % sh_.get('what', 'freight house'), SRC.text(SRC.AIR | SRC.OUTLINE_AIR)))
    blds.append((sec_of(s_), INDUSTRIAL, 1, 0, 2, 1938, zlib.crc32(('shed %d' % i_).encode()) & 0xffff, p, SRC.AIR | SRC.OUTLINE_AIR))
# plants and lofts west of the bend at North Avenue, traced from the 1938 air photograph (data/bend_1938.json)
_bend = os.path.join(ROOT, 'data/bend_1938.json')
for i_, pl_ in enumerate(json.load(open(_bend))['plants'] if os.path.exists(_bend) else []):
    p = np.array([proj(*v) for v in pl_['poly']]); c = p.mean(0); s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0])
    if d_ > reach_of(c, s_) or _in_water(c) or pl_.get('anew'): continue      # (anew: traced again, building by building: data/north_branch_1950.json)
    lat, lon = unproj(c[0], c[1])
    rows.append((-(95000 + i_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[INDUSTRIAL], pl_['levels'], int(poly_area(p)), 2, 'stand-in: %s, outline traced from the 1938 air photograph' % pl_['name'], SRC.text(SRC.AIR | SRC.OUTLINE_AIR)))
    blds.append((sec_of(s_), INDUSTRIAL, pl_['levels'], 0, 2, 1938, zlib.crc32(('bend %d' % i_).encode()) & 0xffff, p, SRC.AIR | SRC.OUTLINE_AIR))
# Milwaukee beside the 6th Street viaduct and the terminal's approach: buildings of 1951 that are gone, traced by eye from
# that year's air photograph, and ground it shows open where stand-in houses had been set (data/traced_wis.json). An outline
# is left out, and named, if it would stand on a landmark's ground, on track or in the water; a stand-in whose middle lies
# in a traced outline or in the open ground is left out further on.
_tr = os.path.join(ROOT, 'data/traced_wis.json')
TRACED = json.load(open(_tr)) if os.path.exists(_tr) else {'buildings': [], 'open': []}
_TR_B = [np.array([proj(*v) for v in b_['poly']]) for b_ in TRACED['buildings']]
_TR_BOX = [(q_.min(0), q_.max(0), q_) for q_ in _TR_B + [np.array([proj(*v) for v in o_['poly']]) for o_ in TRACED['open']]]
def _traced_ground(c_): return any(lo_[0] <= c_[0] <= hi_[0] and lo_[1] <= c_[1] <= hi_[1] and inside(q_, c_)[0] for lo_, hi_, q_ in _TR_BOX)
_ntr = 0; _ntr_near = 0; _ntr_gone = 0
for i_, (b_, p) in enumerate(zip(TRACED['buildings'], _TR_B)):
    c = p.mean(0); s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0])
    edge_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in np.arange(0, 1, 0.05)])
    if d_ > reach_of(c, s_): continue                                        # (another line's build)
    _ntr_near += 1
    if _in_water(c) or on_landmark(c) or overlaps_landmark(p) or on_railway(edge_, 7.5).any() or on_other_track(edge_).any():
        print('traced outline left out (in water, on a landmark\'s ground or on track): %s' % b_['name']); continue
    lat, lon = unproj(c[0], c[1]); _ntr += 1
    rows.append((-(96000 + i_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[INDUSTRIAL], b_['levels'], int(poly_area(p)), 2, 'stand-in: %s, outline traced from the %d air photograph' % (b_['name'], b_['year']), SRC.text(SRC.AIR | SRC.OUTLINE_AIR)))
    blds.append((sec_of(s_), INDUSTRIAL, b_['levels'], 0, 2, b_['year'], zlib.crc32(('traced %d' % i_).encode()) & 0xffff, p, SRC.AIR | SRC.OUTLINE_AIR))
_nrec = 0
# and the South Side 'L' south of Roosevelt Road, from the 1938 Cook County air photograph (tools/build_south_side_blocks.py)
_chi_s = os.path.join(ROOT, 'data/reconstructed_chi_south.json')
RECON_CHI = json.load(open(_chi_s))['buildings'] if os.path.exists(_chi_s) else []
_chi_l = os.path.join(ROOT, 'data/reconstructed_chi_loop.json')            # and the Loop (tools/build_loop_blocks.py)
RECON_LOOP = json.load(open(_chi_l))['buildings'] if os.path.exists(_chi_l) else []
_n_south = len(RECON_CHI); RECON_CHI = RECON_CHI + RECON_LOOP
_sv = os.path.join(ROOT, 'data/reconstructed_survey.json')                  # and everywhere else a period photograph shows roofed ground the scene left empty (tools/build_photo_blocks.py)
RECON_SURVEY = json.load(open(_sv))['buildings'] if os.path.exists(_sv) else []
_n_loop = len(RECON_CHI); RECON_CHI = RECON_CHI + RECON_SURVEY
# and what stood where the parks of after 1950 are, traced from the photographs (data/parks_1950.json). They give way to a
# building kept, and to any street; the stand-ins set earlier give way to them where the file says so, and to a restored street.
_n_survey = len(RECON_CHI); RECON_CHI = RECON_CHI + PARKS50['buildings']
_FD_GONE = FOUND.get('stand_ins_out', []) + [proj(*q_['at']) for q_ in L50['stand_ins_out']]       # (stand-ins that a closer look at the photograph found nothing under, by their middles)
_P50_CLEAR = [np.array([proj(a_, b_) for a_, b_ in q_]) for q_ in PARKS50['clear']]; _n_p50 = _n_p50_off = _n_p50_clear = 0
def _along(p_, step_=1.5): return np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p_[:-1], p_[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / step_)))[:, None]])
def _roadway(lines_):                                                # (points and half widths) -> is an outline within room_ of a roadway's edge?
    if not lines_: return lambda p_, room_: False
    pt_ = [_along(np.asarray(q_, float)) for q_, _ in lines_]; h_ = np.concatenate([np.full(len(q_), v_[1]) for q_, v_ in zip(pt_, lines_)]); t_ = cKDTree(np.vstack(pt_)); m_ = float(h_.max())
    def on_(p_, room_):
        if t_.query(p_.mean(0))[0] > m_ + room_ + np.linalg.norm(p_ - p_.mean(0), axis=1).max(): return False
        e_ = _along(np.vstack([p_, p_[:1]])); return any(np.linalg.norm(t_.data[k_] - q_, axis=1).min() < m_ + room_ and (np.linalg.norm(t_.data[k_] - q_, axis=1) < h_[k_] + room_).any() for q_, k_ in zip(e_, t_.query_ball_point(e_, m_ + room_)) if k_)
    return on_
_on_restored = _roadway([(w['xz'], ROADS.get(w['tags']['highway'], (5, w['tags'].get('width_1950', 3.6)))[1] / 2) for w in _p50_streets])      # (or a lane of a works or a station)
_on_street = _roadway([(r_[4], r_[3] / 2) for r_ in roads if r_[1] <= 3 and len(r_[4]) >= 2]); _p50_std = None; _p50_set = set()      # (_p50_set: the outlines traced from the photographs, once set)
def _covers(p_, q_):                                                 # do two outlines overlap?
    if (p_.max(0) < q_.min(0)).any() or (q_.max(0) < p_.min(0)).any(): return False
    a_, b_ = _along(np.vstack([p_, p_[:1]]), 3.0), _along(np.vstack([q_, q_[:1]]), 3.0)
    return bool(inside(q_, np.vstack([a_, p_.mean(0)[None]])).any() or inside(p_, np.vstack([b_, q_.mean(0)[None]])).any())
_SV_YEAR = {'cook1938': 1938, 'lake1946': 1946, 'kenosha1937': 1937, 'mke1951': 1951}
# The truck lot west of the North Shore's tracks at Harrison Street, Milwaukee: parked trailers and autos on the 1951
# photograph, not roofs (the Harrison Street yard's survey, docs/DATA.md). The survey's roofed ground there is left out.
_OPEN_LOTS = [(42.9967, 42.9974, -87.9181, -87.9174)]
def _open_lot(b_, c_):
    if b_.get('src') != 'mke1951': return False
    la_, lo_ = unproj(c_[0], c_[1]); return any(a_ <= la_ <= b2_ and c2_ <= lo_ <= d2_ for a_, b2_, c2_, d2_ in _OPEN_LOTS)
MKE51_S = 88.7 * 1609.344; _n_mke51 = 0      # Milwaukee north of here is set from data/works_1951.json and data/houses_1951.json, not from the stand-ins
_rc_p = [np.array([proj(*v) for v in b_['poly']]) for b_ in RECON['buildings'] + RECON_CHI]; _rc_c = np.array([p.mean(0) for p in _rc_p]).reshape(-1, 2); _rc_s, _rc_d = locate(_rc_c)
_rc_clear = _in_polys(_P50_CLEAR, _rc_c); _rc_no = on_landmarks(_rc_c) | on_shore50(_rc_c)                                          # (in ground kept clear; on a landmark or beyond the shore)
_fdg = np.array(_FD_GONE, float).reshape(-1, 2)
for i_, b_ in enumerate(RECON['buildings'] + RECON_CHI):
    p, c, s_, d_ = _rc_p[i_], _rc_c[i_], float(_rc_s[i_]), float(_rc_d[i_])
    if _open_lot(b_, c): continue
    if s_ >= MKE51_S and (i_ < len(RECON['buildings']) or len(RECON['buildings']) + _n_loop <= i_ < len(RECON['buildings']) + _n_survey): _n_mke51 += 1; continue      # the photograph of 1951 itself says what stood there: below
    _new50 = i_ >= len(RECON['buildings']) + _n_survey
    if not _new50 and (_rc_clear[i_] or (np.abs(_fdg - c) < 3).all(1).any() or _on_restored(p, 2.5)): _n_p50_clear += 1; continue
    if _new50:
        if _p50_std is None: _p50_std = cKDTree(np.array([v_[7].mean(0) for v_ in blds]))
        if _on_street(p, 1.5) or any(_covers(p, blds[k_][7]) for k_ in _p50_std.query_ball_point(c, 60.0)): _n_p50_off += 1; continue
    if _traced_ground(c): _ntr_gone += 1; continue                           # a traced building stands there, or the photograph shows the ground open
    edge_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in (0, 0.25, 0.5, 0.75)])
    if _rc_no[i_] or d_ > reach_of(c, s_) or overlaps_landmark(p) or on_railway(edge_, 7.5).any() or on_other_track(edge_).any() or _in_water(c): continue
    typ = {'store': STORE, 'flat': FLAT, 'office': STORE, 'loft': STORE, 'apartment': APARTMENT, 'industrial': INDUSTRIAL, 'garage': GARAGE, 'civic': CIVIC}.get(b_['type'], HOUSE); lat, lon = unproj(c[0], c[1]); _nrec += 1
    rows.append((-(i_ + 1), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[typ], b_['levels'], int(poly_area(p)), 1,
                 'stand-in: ground cleared for a freeway, built up on the 1951 air photograph' if i_ < len(RECON['buildings']) else
                 ('stand-in: South Side, rebuilt since 1950, built up on the 1938 air photograph' if i_ < len(RECON['buildings']) + _n_south else
                  'stand-in: the Loop, rebuilt since 1950, built up on the 1938 air photograph' if i_ < len(RECON['buildings']) + _n_loop else
                  'stand-in: a park now, traced from the period air photograph' if _new50 else
                  'stand-in: roofed ground on the %d air photograph, nothing of 1950 standing' % _SV_YEAR.get(b_.get('src'), 0)), SRC.text(SRC.AIR | SRC.INVENTED)))
    if _new50: _n_p50 += 1; _p50_set.add(id(p))
    blds.append((sec_of(s_), typ, b_['levels'], 1 if typ == HOUSE else 0, 1, 1951, zlib.crc32(('recon %d' % i_).encode()) & 0xffff, p, SRC.AIR | SRC.INVENTED))
# Milwaukee from 88.7 mi to the terminal as the air photograph of 1951 has it: the works, warehouses and blocks downtown traced by eye
# (data/works_1951.json), then every house, flat, shop and garage no record has (data/houses_1951.json), each on its own place
_m51 = {}
for f_, base_, own_, oth_, conf_, tag_, what_ in (('works_1951.json', 420000, 3.2, 2.6, 2, SRC.AIR | SRC.OUTLINE_AIR, 'traced from the 1951 air photograph'), ('houses_1951.json', 400000, 7.5, 5.5, 1, SRC.AIR | SRC.INVENTED, 'read off the 1951 air photograph, kind and storeys as its dated neighbours\'')):
    _s51 = cKDTree(np.array([v_[7].mean(0) for v_ in blds])); n_, why_ = 0, {}
    for i_, b_ in enumerate(json.load(open(os.path.join(ROOT, 'data', f_)))['buildings']):
        if f_ == 'works_1951.json' and any(w_['line'] == i_ for w_ in L50['works_out']): why_.setdefault('traced anew', []).append(i_); continue      # (tools/districts_1950.py)
        if ('works' if f_ == 'works_1951.json' else 'house', i_) in L_RE: b_ = dict(b_, **{k_: v_ for k_, v_ in L_RE['works' if f_ == 'works_1951.json' else 'house', i_].items() if k_ in ('levels', 'type')})
        p = np.array([proj(*v) for v in b_['poly']]); c = p.mean(0); s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0]); edge_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in np.arange(0, 1, 0.1)])
        off_ = 'out of reach' if d_ > reach_of(c, s_) else 'landmark' if on_landmark(c) or overlaps_landmark(p) else 'track' if on_railway(edge_, own_).any() or ((near_alt.dist(edge_) < 8.0) | (near_steel.dist(edge_) < 7.0) | (near_track.dist(edge_) < oth_)).any() else \
            'water' if _in_water(c) or on_shore50(c)[0] else 'street' if _on_street(p, 0.0) else 'building' if any(_covers(p, blds[k_][7]) for k_ in _s51.query_ball_point(c, 60.0)) else ''
        if off_: why_.setdefault(off_, []).append(c.round(0).tolist()); continue
        typ = {'store': STORE, 'flat': FLAT, 'apartment': APARTMENT, 'industrial': INDUSTRIAL, 'garage': GARAGE, 'civic': CIVIC}.get(b_['type'], HOUSE); lat, lon = unproj(c[0], c[1]); n_ += 1
        rows.append((-(base_ + i_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[typ], b_['levels'], int(poly_area(p)), conf_, what_ + (': ' + b_['note'] if b_.get('note') else ''), SRC.text(tag_)))
        blds.append((sec_of(s_), typ, b_['levels'], 1 if typ == HOUSE else 0, conf_, 1951, zlib.crc32(('%s %d' % (f_[:5], i_)).encode()) & 0xffff, p, tag_))
    print('Milwaukee of 1951, %s: %d set, left out: %s' % (f_, n_, {k_: (len(v_), v_[:3]) for k_, v_ in why_.items()}))
print('Milwaukee north of 88.7 mi: %d stand-ins gave way' % _n_mke51)
# The open country (tools/country_houses.py, data/open_country_1950.json): buildings the period photographs show were not there, among them the
# stand-ins set on the fields south of Milwaukee where the freeway runs now. Left out before the buildings found on the photographs are set, so that
# one of those may stand where a wrong one is taken out; and again once every building is known.
_oc_f = os.path.join(ROOT, 'data/open_country_1950.json'); _oc = json.load(open(_oc_f))['out'] if os.path.exists(_oc_f) else []; _oct = cKDTree(np.array([o_[:2] for o_ in _oc])) if _oc else None
def open_country(when_):
    global rows, blds
    if _oct is None: return
    q_ = np.array([b_[7].mean(0) for b_ in blds]); dd_, kk_ = _oct.query(q_); hit_ = dd_ < 0.6; why_ = {}
    for i_ in np.nonzero(hit_)[0]: la_, lo_ = unproj(*q_[i_]); why_[('%.6f' % la_, '%.6f' % lo_)] = _oc[kk_[i_]]
    rows = [r_ if (r_[1], r_[2]) not in why_ or not r_[8] else r_[:8] + (0, 'dropped: open country, %s (%d)' % (why_[(r_[1], r_[2])][6], why_[(r_[1], r_[2])][5]), '') for r_ in rows]
    blds = [b_ for b_, h_ in zip(blds, hit_) if not h_]; print('open country, buildings %s: %d left out by the period photographs, of %d listed' % (when_, hit_.sum(), len(_oc)))
open_country('of the map and stand-ins')
# ... and the buildings that nothing of the above had: read off the photographs by eye, each with its own outline (data/found_1950.json)
_GLASS = [r_ for b_ in [b_ for p_ in FOUND['places'] for b_ in p_['buildings'] if b_['type'] == 'glass'] for g_ in [math.radians(b_['way'])] for c_ in [np.array([b_['x'], b_['z']])] for r_ in [c_ + np.array([[-1, -1], [1, -1], [1, 1], [-1, 1]]) * (b_['length'] / 2 + 2.5, b_['width'] / 2 + 2.5) @ np.array([[math.cos(g_), math.sin(g_)], [-math.sin(g_), math.cos(g_)]])]]
_YARD50 = [np.array([r_['x'], r_['z']]) + np.array([[-1, -1], [1, -1], [1, 1], [-1, 1]]) * (r_['length'] / 2 + 1.5, r_['width'] / 2 + 1.5) @ np.array([[math.cos(math.radians(r_['way'])), math.sin(math.radians(r_['way']))], [-math.sin(math.radians(r_['way'])), math.cos(math.radians(r_['way']))]]) for r_ in FOUND.get('yards', [])]
_nfd = _nfd_off = 0; _fd_std = cKDTree(np.array([v_[7].mean(0) for v_ in blds])); _fd_out = set()
for i_, (y_, b_) in enumerate((int(p_['photograph'][-4:]), b_) for p_ in FOUND['places'] for b_ in p_['buildings'] if b_['type'] != 'glass'):
    g_ = math.radians(b_['way']); u_ = np.array([math.cos(g_), math.sin(g_)]) * b_['length'] / 2; v_ = np.array([-math.sin(g_), math.cos(g_)]) * b_['width'] / 2; c = np.array([b_['x'], b_['z']]); p = np.array([c - u_ - v_, c + u_ - v_, c + u_ + v_, c - u_ + v_])
    s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0])
    if d_ > reach_of(c, s_): continue                                        # (another line's build)
    if any(np.hypot(*(c - np.array(proj(*q_['at'])))) < 3.0 for q_ in L50['found_out']): continue      # (traced anew: tools/districts_1950.py)
    on_ = [k_ for k_ in _fd_std.query_ball_point(c, 60.0) if _covers(p, blds[k_][7])]      # (a stand-in there, put where a roof showed, gives way)
    edge_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in np.arange(0, 1, 0.1)]); works_ = b_['type'] in ('industrial', 'flat', 'store')      # (a works stands close by its siding, as the photographs show: a house does not)
    why_ = 'a street' if _on_street(p, 0.3) else 'track' if on_railway(edge_, 3.2 if works_ else 5.0).any() or ((near_alt.dist(edge_) < 8.0) | (near_steel.dist(edge_) < 7.0) | (near_track.dist(edge_) < (2.6 if works_ else 5.5))).any() else 'water or a landmark' if _in_water(c) or on_landmark(c) or overlaps_landmark(p) else \
        'a building of the scene, of %s' % [blds[k_][5] or 'no year' for k_ in on_ if not blds[k_][8] & SRC.INVENTED] if any(not blds[k_][8] & SRC.INVENTED for k_ in on_) else ''
    if why_: _nfd_off += 1; print('found on the photograph and left out, on %s: %s at %s' % (why_, b_['type'], c.round(0).tolist())); continue
    _fd_out.update(on_)
    typ = {'store': STORE, 'flat': INDUSTRIAL if min(b_['length'], b_['width']) >= 13 else GARAGE, 'office': STORE, 'loft': INDUSTRIAL, 'apartment': APARTMENT, 'industrial': INDUSTRIAL, 'garage': GARAGE, 'civic': CIVIC}.get(b_['type'], HOUSE); lat, lon = unproj(c[0], c[1]); _nfd += 1
    rows.append((-(300000 + i_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[typ], b_['levels'], int(poly_area(p)), 2, ('built %d (the assessor\'s roll), outline of today (Microsoft\'s footprints); on the %d air photograph' % (b_['year'], y_) if b_.get('year', 9999) <= y_ else 'built %d (the assessor\'s roll), outline of today (Microsoft\'s footprints)' % b_['year']) if b_.get('year') else 'traced from the %d air photograph: gone since, or not on today\'s map' % y_, SRC.text(SRC.RECORD | SRC.OUTLINE_TODAY if b_.get('year') else SRC.AIR | SRC.OUTLINE_AIR)))
    blds.append((sec_of(s_), typ, b_['levels'], 1 if typ == HOUSE else 0, 2, min(b_.get('year', y_), 1950), zlib.crc32(('found ' + b_.get('of', '%d %d' % tuple(c.round(0)))).encode()) & 0xffff, p, SRC.RECORD | SRC.OUTLINE_TODAY if b_.get('year') else SRC.AIR | SRC.OUTLINE_AIR))      # ('of': parts of one building, in one brick)
blds = [b_ for k_, b_ in enumerate(blds) if k_ not in _fd_out]
if FOUND['places']: print('buildings found on the period photographs that the scene had none of (data/found_1950.json): %d set, %d left out; stand-ins that gave way to them: %d' % (_nfd, _nfd_off, len(_fd_out)))
# ---- the large buildings of the districts gone over one by one: beside the 'L' (data/l_buildings_1950.json), the Menomonee valley (data/valley_1951.json) ----
# Each on its own place, in the scene's own kinds and storeys; the outlines of today's map it takes the place of are out already (L_OUT, above). A stand-in on the ground
# of one of them, or of a building of the map that the rule about standing near a track or its own date on the map lets in, gives way to it. One that would stand where it may
# not is left out and said. And the map has some buildings twice, the whole and a part of it: a part no higher than the whole stands inside it, and is left out.
_L_TAG = {n_: b_ for b_, n_, _ in SRC.NAMES}
_l_tree = cKDTree(np.array([v_[7].mean(0) for v_ in blds])); _l_off = {}; _l_part = {}; _l_new = []
_rsa, _rsb, _rsw = [np.concatenate(v_) for v_ in zip(*[(np.asarray(r_[4], float)[:-1], np.asarray(r_[4], float)[1:], np.full(len(r_[4]) - 1, r_[3] / 2)) for r_ in roads if r_[1] <= 3 and len(r_[4]) >= 2])]
_rs_lo, _rs_hi = np.minimum(_rsa, _rsb), np.maximum(_rsa, _rsb)
def _in_street(q_):                                                  # does an outline reach more than half a metre into a street as it is drawn (its sides, not its ends)?
    (x0_, z0_), (x1_, z1_) = q_.min(0) - 15, q_.max(0) + 15; k_ = np.nonzero((_rs_lo[:, 0] < x1_) & (_rs_hi[:, 0] > x0_) & (_rs_lo[:, 1] < z1_) & (_rs_hi[:, 1] > z0_))[0]
    if not len(k_): return False
    d_ = _rsb[k_] - _rsa[k_]; l_ = np.maximum(np.linalg.norm(d_, axis=1), 1e-6); d_ = d_ / l_[:, None]; v_ = np.vstack([_round(q_, 1.0), _over(q_)])[:, None] - _rsa[k_]; u_ = (v_ * d_).sum(2)
    return bool(((u_ > 0.5) & (u_ < l_ - 0.5) & (np.abs((v_ * _rgt(d_)).sum(2)) < _rsw[k_] - 0.5)).any())
for b_ in L50['buildings']:
    p = np.array([proj(*v) for v in b_['poly']]); c = p.mean(0); s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0]); k_ = _l_part[b_['no']] = _l_part.get(b_['no'], -1) + 1
    if d_ > reach_of(c, s_): continue                                 # (another line's build)
    off_ = too_near(p, c, s_); q_ = None if off_ else set_back(p)
    if q_ is None: off_ = off_ or "too little of it clear of the 'L' and its stations"
    else:
        on_ = [j_ for j_ in _l_tree.query_ball_point(c, 90.0) if not blds[j_][8] & SRC.INVENTED and max(_share(blds[j_][7], q_), _share(q_, blds[j_][7])) > 0.1]
        off_ = "a landmark's ground" if on_landmark(q_.mean(0)) or overlaps_landmark(q_) else 'water' if _in_water(c) else 'a street' if _in_street(q_) else 'a building of the scene, at %s' % blds[on_[0]][7].mean(0).round(0).tolist() if on_ else ''
    if off_: _l_off.setdefault(off_, []).append(b_['no']); continue
    typ, tag, lat, lon = _L_KIND[b_['type']], sum(_L_TAG[n_] for n_ in b_['tags'].split('+')), *unproj(c[0], c[1]); conf = 1 if tag & SRC.INVENTED else 3 if tag & SRC.RECORD else 2
    rows.append((-(430000 + b_['no'] * 10 + k_), '%.6f' % lat, '%.6f' % lon, b_['year'] or '', '', TYPE_NAMES[typ], b_['levels'], int(poly_area(q_)), conf, ('stand-in: ' if tag & SRC.INVENTED else 'kept: ') + '%s, %s (%s, %d)' % (b_['name'] or b_['what'], b_['where'].replace("'", ''), b_['file'], b_['no']), SRC.text(tag)))
    _l_new.append((sec_of(s_), typ, b_['levels'], 1 if typ == HOUSE else 0, conf, b_['year'], zlib.crc32(('beside the L %d %d' % (b_['no'], k_)).encode()) & 0xffff, q_, tag))
_l_own = {id(q_) for q_ in _l_in}; _l_in += [b_[7] for b_ in _l_new]; _l_inv = {id(b_[7]) for b_ in blds if b_[8] & SRC.INVENTED}; _l_tree = cKDTree(np.array([q_.mean(0) for q_ in _l_in])); _l_rad = max(float(np.linalg.norm(q_ - q_.mean(0), axis=1).max()) for q_ in _l_in); _n0 = len(blds)
_l_gone = {j_: "dropped: a stand-in, on the ground of a building that is known" for j_, b_ in enumerate(blds) if b_[8] & SRC.INVENTED and (on_lot(b_[7]) or any(_l_in[k_] is not b_[7] and not (id(b_[7]) in _l_own and id(_l_in[k_]) in _l_inv) and max(_share(b_[7], _l_in[k_]), _share(_l_in[k_], b_[7])) > 0.05 for k_ in _l_tree.query_ball_point(b_[7].mean(0), _l_rad + 40.0)))}; _n_sg = len(_l_gone)
_wc, _wlo, _whi = [np.array([f_(b_[7]) for b_ in blds]) for f_ in (lambda q_: q_.mean(0), lambda q_: q_.min(0), lambda q_: q_.max(0))]; _wa = np.array([poly_area(b_[7]) for b_ in blds]); _wh = np.array([b_[2] * {INDUSTRIAL: 5.5, GARAGE: 2.5}.get(b_[1], 3.1) for b_ in blds])
for j_, near_ in enumerate(cKDTree(_wc).query_ball_point(_wc, np.linalg.norm(_whi - _wlo, axis=1) / 2)):      # (j_: the whole)
    if blds[j_][8] & SRC.INVENTED or j_ in _l_gone: continue
    for k_ in near_:
        if k_ != j_ and (_wa[k_], -k_) < (_wa[j_], -j_) and _wh[k_] <= _wh[j_] and (_wlo[k_] > _wlo[j_] - 0.5).all() and (_whi[k_] < _whi[j_] + 0.5).all() and not blds[k_][8] & SRC.INVENTED and k_ not in _l_gone and _share(blds[k_][7], blds[j_][7]) > 0.95:
            _l_gone[k_] = "dropped: the map has this twice, and by the larger outline it stands"
_l_seed = {}                                                          # (and their lines in the table: it has them by number, the scene by seed and place)
for j_ in _l_gone: _l_seed.setdefault(blds[j_][6], []).append((blds[j_][7].mean(0), _l_gone[j_]))
for i_, r_ in enumerate(rows):
    if not r_[8] or int(r_[0]) <= -90000: continue
    sd_ = zlib.crc32((('recon %d' % (-int(r_[0]) - 1)) if int(r_[0]) < 0 else str(r_[0])).encode()) & 0xffff
    for q_, why_ in _l_seed.get(sd_, []):
        if np.linalg.norm(np.array(proj(float(r_[1]), float(r_[2]))) - q_) < 8.0: rows[i_] = r_[:8] + (0, why_, r_[10])
blds = [b_ for j_, b_ in enumerate(blds) if j_ not in _l_gone] + _l_new
print("the large buildings of the districts gone over one by one (tools/districts_1950.py): %d set, left out: %s; stand-ins that gave way to them and to the %d of the map that stand near a track or by its own date: %d; a part of a building whose whole the map has too: %d; outlines set back from the 'L' and its stations: %d" % (len(_l_new), _l_off, len(_l_in) - len(_l_new), _n_sg, len(_l_gone) - _n_sg, len(L_LOG)))
# ---- the city beyond the two bends of the 'L', and the ground before it that no tile of the photograph had been fetched for: stand-ins where the photograph of 1938-39 shows roofs and nothing above stands
# (tools/build_photo_blocks.py west; data/reconstructed_west.json) ---- The last to be set: each gives way to whatever stands, and to the streets, the waters, the landmarks and the tracks.
# And along the Ravenswood 'L' (tools/build_photo_blocks.py ravenswood; data/reconstructed_ravenswood.json), for the main line beyond its own reach only and for that line's own scene within its reach.
_rw_new = []
FAR_RAILS = [] if LINE else [(np.array([proj(*q_) for q_ in r_['pts']]), float(r_['width'])) for r_ in L50['rails']]      # (the railroads there: their ground, on which no track is laid)
def on_far_rail(pts, more=0.0):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    for q_, w_ in FAR_RAILS:
        for a_, b_ in zip(q_[:-1], q_[1:]): d_ = b_ - a_; t_ = np.clip(((pts - a_) @ d_) / (d_ @ d_), 0, 1); out |= np.linalg.norm(pts - (a_ + t_[:, None] * d_), axis=1) < w_ / 2 + more
    return out
for _rw_f, _rw_n, _rw_name in ([] if LINE else [('west', 600000, 'beyond the two bends and before them')]) + ([('ravenswood', 640000, "along the Ravenswood 'L'")] if LINE in ('', 'ravenswood') else []):
    _rw_p = os.path.join(ROOT, 'data/reconstructed_%s.json' % _rw_f); _rw_new = []; _rw_off = {}
    if not os.path.exists(_rw_p): continue
    _wstr = water_rings[_n_outlines:]; _ws_lo, _ws_hi = (np.array([f_(w_, axis=0) for w_ in _wstr]).reshape(-1, 2) for f_ in (np.min, np.max))                                 # (the rivers' and canals' own strips where they have no outline: _wet does not know them)
    _rlo, _rhi = (np.array([getattr(b_[7], f_)(0) for b_ in blds]) for f_ in ('min', 'max')); _rw_at = {}      # (_rw_at: those set, by the squares of 40 m they reach into)
    def _squares(p_): (x0, z0), (x1, z1) = np.floor(p_.min(0) / 40).astype(int), np.floor(p_.max(0) / 40).astype(int); return [(x_, z_) for x_ in range(x0, x1 + 1) for z_ in range(z0, z1 + 1)]
    for i_, b_ in enumerate(json.load(open(_rw_p))['buildings']):
        p = np.array([proj(*v) for v in b_['poly']]); c = p.mean(0); s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0]); edge_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in np.arange(0, 1, 0.1)])
        off_ = 'out of reach' if d_ > reach_of(c, s_) or _rw_f == 'ravenswood' and (d_ <= near_reach(c, s_) if not LINE else s_ < SPLIT) else "a landmark's ground" if on_landmark(c) or overlaps_landmark(p) else 'track' if on_railway(edge_, 7.5).any() or on_other_track(edge_).any() or too_near(p, c, s_) else "a station's ground" if set_back(p) is not p else \
            'water' if _wet(np.vstack([edge_, c[None]])).any() or any(inside(_wstr[k_], np.vstack([edge_, c[None]])).any() for k_ in np.nonzero((_ws_lo < p.max(0)).all(1) & (_ws_hi > p.min(0)).all(1))[0]) else 'a street' if _in_street(p) else 'open ground' if on_lot(p) or _rw_f == 'ravenswood' and in_area(c[None])[0] else "a railroad's ground" if on_far_rail(edge_, 1.0).any() else 'a building' if any(_covers(p, blds[k_][7]) for k_ in np.nonzero((_rlo[:, 0] < p[:, 0].max()) & (_rlo[:, 1] < p[:, 1].max()) & (_rhi[:, 0] > p[:, 0].min()) & (_rhi[:, 1] > p[:, 1].min()))[0]) or any(_covers(p, q_) for k_ in _squares(p) for q_ in _rw_at.get(k_, ())) else ''
        if off_: _rw_off[off_] = _rw_off.get(off_, 0) + 1; continue
        for k_ in _squares(p): _rw_at.setdefault(k_, []).append(p)
        typ = _L_KIND[b_['type']]; lat, lon = unproj(c[0], c[1]); _nrec += 1
        rows.append((-(_rw_n + i_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[typ], b_['levels'], int(poly_area(p)), 1, 'stand-in: roofed ground on the 1938 air photograph, nothing of 1950 standing', SRC.text(SRC.AIR | SRC.INVENTED)))
        _rw_new.append((sec_of(s_), typ, b_['levels'], b_.get('material', 1 if typ == HOUSE else 0), 1, 1951, zlib.crc32(('%s %d %d' % (_rw_f, *c.round(0))).encode()) & 0xffff, p, SRC.AIR | SRC.INVENTED))
    blds += _rw_new; print('stand-ins %s (data/reconstructed_%s.json): %d set, left out: %s' % (_rw_name, _rw_f, len(_rw_new), _rw_off))
if _p50_streets:                                                     # a building of today's on a restored street, unless a record dates it to 1950 or before
    _gone50 = [k_ for k_, b_ in enumerate(blds) if not (b_[8] & SRC.INVENTED) and _on_restored(b_[7], -0.5)]
    for k_ in _gone50: print('on a restored street: a building of today\'s map, built %s: %s' % (blds[k_][5] or 'no year', 'left out' if not blds[k_][5] or blds[k_][5] > CUTOFF_YEAR else 'KEPT, look at it'), np.round(blds[k_][7].mean(0), 1).tolist())
    _gone50 = {k_ for k_ in _gone50 if not blds[k_][5] or blds[k_][5] > CUTOFF_YEAR}; blds = [b_ for k_, b_ in enumerate(blds) if k_ not in _gone50]
print('where parks of after 1950 are: %d buildings traced from the photographs set, %d not (a street or a kept building there, or out of reach); stand-ins set there earlier left out: %d' % (_n_p50, len(PARKS50['buildings']) - _n_p50, _n_p50_clear))
print('buildings left out where their outline runs into a landmark\'s ground tiers: %d' % _n_overlap)
print('stand-in buildings: %d (Milwaukee freeway ground %d, South Side and Loop %d, photo survey %d offered)' % (_nrec, len(RECON['buildings']), _n_loop, len(RECON_SURVEY)))
if _ntr_near or _ntr_gone: print('outlines traced from the 1951 photograph of Milwaukee (data/traced_wis.json): %d of %d placed; stand-ins left out for them and for open ground: %d' % (_ntr, _ntr_near, _ntr_gone))
# Racine's buildings of 1933 that nothing kept stands for: gone since, or not on today's map. Their
# outlines are the surveyors'; storeys are guessed from material and size (the sheets give them in figures not read).
if SANBORN:
    _kc = np.array([b[7].mean(0) for b in blds]); _kr = np.array([math.sqrt(poly_area(b[7])) / 2 + 4.0 for b in blds]); _kt = cKDTree(_kc); _nsb = 0
    for i_, (p, mat_, ar_) in enumerate(SANBORN):
        c = p.mean(0); s_, d_ = locate(c); s_, d_ = float(s_[0]), float(d_[0])
        if any(np.linalg.norm(_kc[q_] - c) < _kr[q_] for q_ in _kt.query_ball_point(c, 45.0)): continue        # a kept building stands for it
        if _on_restored(p, 0.5): continue                                     # (gone by 1956: the photograph has the road there)
        edge_ = np.vstack([p + (np.roll(p, -1, axis=0) - p) * t_ for t_ in (0, 0.25, 0.5, 0.75)])
        if d_ > reach_of(c, s_) or on_landmark(c) or overlaps_landmark(p) or on_railway(edge_, 7.5).any() or on_other_track(edge_).any(): continue
        if mat_ == 'frame': typ, lev = (GARAGE, 1) if ar_ < 42 else (HOUSE, 1) if ar_ < 75 else (HOUSE, 2)
        else: typ, lev = (INDUSTRIAL, 2) if ar_ >= 500 else (STORE, 2) if ar_ >= 120 else (GARAGE, 1) if ar_ < 42 else (HOUSE, 2)
        lat, lon = unproj(c[0], c[1]); _nsb += 1; tg_ = SRC.MAP | SRC.OUTLINE_AIR
        rows.append((-(200000 + i_), '%.6f' % lat, '%.6f' % lon, 1933, '', TYPE_NAMES[typ], lev, int(poly_area(p)), 2, 'kept: on the 1933 fire-insurance map of Racine (Sanborn), gone or unmapped today', SRC.text(tg_)))
        blds.append((sec_of(s_), typ, lev, 1 if mat_ == 'frame' else 0, 2, 1933, zlib.crc32(('sanborn %d' % i_).encode()) & 0xffff, p, tg_))
    print('Racine, Sanborn 1933: %d buildings on the map within reach, %d added (the rest stand today and are kept)' % (len(SANBORN), _nsb))
print('photo survey verdicts applied:', sorted(survey_count.items(), key=lambda kv: -kv[1]))
# every outline today's map offered within reach, kept or dropped, for tools/photo_survey.py: id, the
# record's year, confidence (0: dropped), source tags, type, and the outline as latitude and longitude
_n = np.cumsum([0] + [len(c_[5]) for c_ in _cand_dump]); _pts = np.vstack([c_[5] for c_ in _cand_dump])
_pll = np.array([unproj(x_, z_) for x_, z_ in _pts])
np.savez_compressed(os.path.join(LDIR, 'candidates.npz'), id=np.array([c_[0] for c_ in _cand_dump], np.int64), year=np.array([c_[1] for c_ in _cand_dump], np.int32),
                    conf=np.array([c_[2] for c_ in _cand_dump], np.int8), tag=np.array([c_[3] for c_ in _cand_dump], np.int32), typ=np.array([c_[4] for c_ in _cand_dump], np.int8),
                    first=_n.astype(np.int64), latlon=_pll.astype(np.float64))
open_country('added since')
# None of them stands in the water of the districts gone over building by building, whose outlines are the photographs' (tools/districts_1950.py), by more than a seventh of its ground (the owner, 31 December 2026:
# "building in water of canal on left heading south across viaduct in milwaukee": a stand-in read off a dock basin). But the bridge tenders' houses, small ones by a bridge, stood over it, and stay: the simulator has their floor a storey over the
# deck and their walls down in the water (src/world.cpp, tender_floor). Until 0.3.59 they went too; with the outlines of the Chicago River (data/chicago_river_1950.json) fifteen of its would have gone.
_w51 = [(q_.min(0), q_.max(0), q_) for q_ in [np.array([proj(*v_) for v_ in w_['poly']]) for w_ in L50['water']]]
def _wet51(q_):
    lo_, hi_ = q_.min(0), q_.max(0); near_ = [r_ for a_, b_, r_ in _w51 if (a_ < hi_).all() and (b_ > lo_).all()]
    if not near_: return False
    g_ = np.stack(np.meshgrid(np.linspace(lo_[0], hi_[0], 14)[1:-1], np.linspace(lo_[1], hi_[1], 14)[1:-1]), -1).reshape(-1, 2); in_ = np.array(inside(q_, g_), bool); g_ = g_[in_] if in_.any() else q_.mean(0)[None]
    return sum(int(np.array(inside(r_, g_), bool).sum()) for r_ in near_) > len(g_) / 7
_bridged = cKDTree(np.vstack([_dense(w['xz']) for w in ways.values() if w['tags'].get('bridge') not in (None, 'no') and ('highway' in w['tags'] or 'railway' in w['tags']) and len(w['xz']) >= 2] or [np.zeros((1, 2))]))
def _tenders(b_): q_ = np.asarray(b_[7], float); return b_[2] <= 2 and poly_area_(q_) < 60.0 and _bridged.query(q_.mean(0))[0] < 22.0
_drowned = [b_ for b_ in blds if _w51 and _wet51(np.asarray(b_[7], float)) and not _tenders(b_)]
if _drowned:
    _dr = {id(b_) for b_ in _drowned}; blds = [b_ for b_ in blds if id(b_) not in _dr]; _drs = {}
    for b_ in _drowned: _drs.setdefault(b_[6], []).append(b_[7].mean(0))
    for i_, r_ in enumerate(rows):
        if r_[8] and (zlib.crc32((('recon %d' % (-int(r_[0]) - 1)) if int(r_[0]) < 0 else str(r_[0])).encode()) & 0xffff) in _drs and any(np.linalg.norm(np.array(proj(float(r_[1]), float(r_[2]))) - q_) < 20.0 for q_ in _drs[zlib.crc32((('recon %d' % (-int(r_[0]) - 1)) if int(r_[0]) < 0 else str(r_[0])).encode()) & 0xffff]):
            rows[i_] = r_[:8] + (0, 'dropped: in the water of 1951', r_[10])
    print('buildings left out that stood in the water of the districts: %d, at %s' % (len(_drowned), [tuple(b_[7].mean(0).round(0).tolist()) for b_ in _drowned][:12]))
blds.sort(key=lambda b: b[0])
# Side streets with nothing of 1950 standing along them are taken to be later than 1950 and are
# left out (a subdivision's loops and courts on what was open country). Through roads stay.
# Not applied in the city, where every street is old.
# (A building traced where a later park lies says nothing of the streets about it: a street the park closed is itself in the
# file, and is kept; another near by may well be later, as those of the navy's housing at Great Lakes are.)
_p50_way = {id(w) for w in _p50_streets} | {id(ways[i_]) for i_ in FOUND.get('streets_kept', []) if i_ in ways}      # (and streets of today's map that a period photograph shows)
def _restored50(p): return _whole.get(id(p)) in _p50_way
_bn = cKDTree(np.array([b[7].mean(0) for b in blds if id(b[7]) not in _p50_set])) if blds else None
def _served(p):
    seg = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p[:-1], p[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 15)))[:, None]]) if len(p) > 1 else p
    d_, _ = _bn.query(seg)
    return (d_ < 75).mean() >= 0.15
# A street the period photograph shows built up is no later subdivision, whatever today's map lacks
# along it: one with a reconstructed building standing on it is kept. (The reconstructions are placed
# along every street, build/streets_all.json, before this pruning is decided.)
_rc = [b[7].mean(0) for b in blds if b[8] & SRC.INVENTED and id(b[7]) not in _p50_set]
_rn = cKDTree(np.array(_rc)) if _rc else None
def _rebuilt(p):
    if _rn is None: return False
    seg = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p[:-1], p[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 10)))[:, None]]) if len(p) > 1 else p
    return bool((_rn.query(seg)[0] < 42).any())
# And a street a photograph of 1938 to 1951 shows was there, houses or none: the subdivisions about Skokie were graded and paved by 1930 and stood
# empty until after the war (tools/streets_shown.py, data/streets_shown.json: the stretches of today's streets that show).
_shown = {}
if os.path.exists(os.path.join(ROOT, 'data/streets_shown.json')):
    for i_, runs_ in json.load(open(os.path.join(ROOT, 'data/streets_shown.json')))['shown'].items():
        w = ways.get(int(i_))
        if w is None or len(w['xz']) < 2: continue
        s_ = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(w['xz'], axis=0).T))]); k_ = s_[-1] / max(max(r_[1] for r_ in runs_), s_[-1])
        t_ = np.concatenate([np.arange(a_, b_ + 0.1, 3.0) for a_, b_ in runs_]) * k_; _shown[id(w)] = cKDTree(np.stack([np.interp(t_, s_, w['xz'][:, 0]), np.interp(t_, s_, w['xz'][:, 1])], 1))
def _shown_part(p):
    """the part of a piece of a street that is shown, None if hardly any is"""
    k_ = _shown.get(_whole.get(id(p)))
    if k_ is None: return None
    q_ = np.vstack([a_ + (b_ - a_) * np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 3) + 1))[:-1, None] for a_, b_ in zip(p[:-1], p[1:])] + [p[-1:]]); on_ = np.nonzero(k_.query(q_)[0] < 3.5)[0]
    if len(on_) < 4: return None
    a_, b_ = int(on_[0]), int(on_[-1]); s_ = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(q_, axis=0).T))])
    if s_[b_] - s_[a_] < min(20.0, 0.6 * s_[-1]): return None
    if s_[a_] < 15 and s_[-1] - s_[b_] < 15: return p
    n_ = q_[a_ if s_[a_] >= 15 else 0:(b_ if s_[-1] - s_[b_] >= 15 else len(q_) - 1) + 1]; r_ = [n_[0]] + [x_ for x_ in p[1:-1] if np.hypot(*(n_ - x_).T).min() < 0.01] + [n_[-1]]; r_ = np.array(r_); _whole[id(r_)] = _whole[id(p)]; return r_
_n0 = len(roads)
# A road that simply runs off straight into the distance is likely an old one (the section-line and
# mile roads). It is judged by its whole length: the ways of one name joined end to end, not the
# 120 m pieces it is drawn in, nor the short ways today's map cuts it into at every junction.
_par = {k_: k_ for k_ in _way_pts}
def _find(k_):
    while _par[k_] != k_: _par[k_] = _par[_par[k_]]; k_ = _par[k_]
    return k_
_ends = {}
for k_, (pts_, nm_) in _way_pts.items():
    if not nm_: continue
    for e_ in (pts_[0], pts_[-1]):
        key_ = (nm_, int(round(e_[0] / 3)), int(round(e_[1] / 3)))
        if key_ in _ends: _par[_find(k_)] = _find(_ends[key_])
        else: _ends[key_] = k_
_chain = {}
for k_, (pts_, nm_) in _way_pts.items(): _chain.setdefault(_find(k_), []).append(pts_)
_old_chain = set()
for r_, ps_ in _chain.items():
    q_ = np.vstack(ps_); ln_ = sum(np.linalg.norm(np.diff(p_, axis=0), axis=1).sum() for p_ in ps_)
    ax_ = np.linalg.svd(q_ - q_.mean(0), full_matrices=False)[2][0]; t_ = (q_ - q_.mean(0)) @ ax_
    if t_.max() - t_.min() >= 800 and t_.max() - t_.min() > 0.9 * ln_: _old_chain.add(r_)      # half a mile: a straight street of a later subdivision is shorter
def _runs_on(p):
    k_ = _whole.get(id(p))
    return k_ is not None and _find(k_) in _old_chain
# and a station had a road to it: whatever street reaches one is kept
_stn = cKDTree(np.array([line[min(int((sum(station_extent(s_, k_, n_)) / 2 if n_ in STATION_REC else s_) / STEP), len(line) - 1)] for s_, k_, n_ in stations if s_ > HOWARD] or [np.array([1e9, 1e9])]))      # (a recorded station: the middle of its platforms)
def _to_station(p):
    seg = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(p[:-1], p[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 10)))[:, None]]) if len(p) > 1 else p
    return bool((_stn.query(seg)[0] < 140).any())
# cemeteries and parks (kinds 0 and 1), for tools/photo_survey.py: ground known to hold lawns and trees, not roofs
json.dump([[int(k_), [[round(float(v_), 6) for v_ in unproj(x_, z_)] for x_, z_ in q_]] for k_, q_ in areas if k_ in (0, 1) and len(q_) >= 3], open(os.path.join(LDIR, 'open_areas.json'), 'w'))
# No street runs through the subway's incline (tools/old_l.py): under it once it is too low to drive under, or across its
# cut. A street that did is stopped short either side.
_olp = os.path.join(ROOT, 'build/old_l.json')
_ns = np.array(json.load(open(_olp)).get('incline', {}).get('no_street', [])) if os.path.exists(_olp) else np.zeros((0, 3))
if len(_ns):
    _nst = cKDTree(_ns[:, :2]); _new = []; _nsplit = 0
    for r in roads:
        p_ = np.asarray(r[4], float)
        if r[3] > 20 or len(p_) < 2 or _nst.query(p_.mean(0))[0] > 600: _new.append(r); continue
        q_ = np.vstack([p_[i] + (p_[i + 1] - p_[i]) * np.linspace(0, 1, max(2, int(np.linalg.norm(p_[i + 1] - p_[i]) / 3.0) + 1))[:-1, None] for i in range(len(p_) - 1)] + [p_[-1:]])
        d_, j_ = _nst.query(q_); bad = d_ < _ns[j_, 2] + r[3] / 2
        if not bad.any(): _new.append(r); continue
        _nsplit += 1; cur = []
        for pt_, b_ in zip(q_, bad):
            if not b_: cur.append(pt_); continue
            if len(cur) > 1 and np.linalg.norm(cur[-1] - cur[0]) > 12: pc = np.array(cur); _new.append((sec_of(locate(pc.mean(0))[0][0]), r[1], r[2], r[3], pc))
            cur = []
        if len(cur) > 1 and np.linalg.norm(cur[-1] - cur[0]) > 12: pc = np.array(cur); _new.append((sec_of(locate(pc.mean(0))[0][0]), r[1], r[2], r[3], pc))
    roads = _new; print('streets stopped at the subway incline: %d' % _nsplit)
_n5 = len(roads)
roads = [r for r in roads if not (r[1] == 5 and len(r[4]) >= 2 and _wet(np.array([r[4][0], r[4][len(r[4]) // 2], r[4][-1]])).sum() >= 2)]
print('paths and service ways on the water (riverwalks of later years) left out: %d' % (_n5 - len(roads)))
# every street before that pruning, for tools/build_photo_blocks.py: a street dropped here for want of
# buildings may have had them on the period photograph (the map lacks outlines for whole neighbourhoods)
json.dump([[r[1], r[3], [[round(float(x), 1), round(float(z), 1)] for x, z in r[4]]] for r in roads if r[1] <= 3], open(os.path.join(LDIR, 'streets_all.json'), 'w'))
_cut = [r for r in roads if not (r[1] != 3 or r[0] <= sec_of(BUILT_UP_BEFORE_S) or r[0] >= sec_of(SPLIT) or _served(r[4]))]
print('side streets that would have gone, kept as long straight roads: %d, for the reconstructed buildings on them: %d, for reaching a station: %d' % (
    sum(1 for r in _cut if _runs_on(r[4])), sum(1 for r in _cut if _rebuilt(r[4])), sum(1 for r in _cut if _to_station(r[4]))))
# A bridge of ours over a street is evidence of the street: the railroad built it for one. A side street that passes under
# one is kept whatever else; and where today's map has no street through such a bridge (closed since, or stopped short of the
# embankment: the bridge at 18.36 mi stood over grass), the nearest street that runs up to it is carried on through.
_bsp = [(float(a_), float(b_)) for k_, a_, b_ in meta['spans'] if k_ == 'bridge' and b_ - a_ < 120]
_bmid = np.array([line[int((a_ + b_) / 2 / STEP)] for a_, b_ in _bsp]) if _bsp else np.zeros((0, 2)); _btree = cKDTree(_bmid) if len(_bmid) else None
def _dense(p_, step_=4.0):
    p_ = np.asarray(p_, float)
    return np.vstack([p_[i] + (p_[i + 1] - p_[i]) * np.linspace(0, 1, max(2, int(np.linalg.norm(p_[i + 1] - p_[i]) / step_) + 1))[:-1, None] for i in range(len(p_) - 1)] + [p_[-1:]])
def _under_bridge(p_):
    return _btree is not None and len(p_) >= 2 and bool((_btree.query(_dense(p_))[0] < 9.0).any())
_kept = []; _nshown = 0
for r in roads:
    if r[1] != 3 or r[0] <= sec_of(BUILT_UP_BEFORE_S) or r[0] >= sec_of(SPLIT) or _restored50(r[4]) or _served(r[4]) or _runs_on(r[4]) or _rebuilt(r[4]) or _to_station(r[4]) or _under_bridge(r[4]): _kept.append(r); continue
    p_ = _shown_part(r[4])
    if p_ is not None: _kept.append(r if p_ is r[4] else (sec_of(locate(p_.mean(0))[0][0]), r[1], r[2], r[3], p_)); _nshown += 1
# ---- streets that would break off ----
# Side streets are chosen piece by piece, which can leave a hole in the middle of one, or cut a street with houses on it off from every other.
# (1) What is left out of a street between two parts of it that stay, 130 m at most, stays too. (2) A group of streets that meets no other (and
# does not run off the map) is given the way out that today's map has for it, over what was left out, 250 m at most and not over our tracks.
def _whole_again():
    import heapq as _hq
    kept_ = {id(r_[4]) for r_ in _kept}; part_ = {}
    for r_ in _kept: part_.setdefault((_whole.get(id(r_[4])), r_[1]), []).append(r_[4])
    out_ = []                                                          # what is left out: (piece of the roads list, its street)
    for r_ in roads:
        if r_[1] != 3 or id(r_[4]) in kept_ or len(r_[4]) < 2 or r_[2] & 6: continue
        p_ = np.asarray(r_[4], float); w_ = _whole.get(id(r_[4])); st_ = _find(w_) if w_ is not None else None; rest_ = [p_]
        for q_ in part_.get((w_, r_[1]), []):                            # a part of it stays: the two ends beyond that
            if np.hypot(*(p_ - q_[0]).T).min() > 0.02 and np.hypot(*(_dense(p_, 1.0) - q_[0]).T).min() > 1.0: continue
            if np.hypot(*(_dense(p_, 1.0) - q_[-1]).T).min() > 1.0: continue
            d_ = _dense(p_, 1.0); a_, b_ = int(np.argmin(np.hypot(*(d_ - q_[0]).T))), int(np.argmin(np.hypot(*(d_ - q_[-1]).T)))
            if a_ > b_: continue
            rest_ = [x_ for x_ in (np.vstack([d_[:a_:4], [q_[0]]]) if a_ > 1 else None, np.vstack([[q_[-1]], d_[b_ + 1::4], d_[-1:]]) if b_ < len(d_) - 2 else None) if x_ is not None]
        for x_ in rest_:
            if np.linalg.norm(np.diff(x_, axis=0), axis=1).sum() < 0.5: continue
            if locate(_dense(x_))[1].min() < 25.0: continue               # (a new crossing of our line is not made by a rule)
            _whole[id(x_)] = w_; out_.append(((sec_of(locate(x_.mean(0))[0][0]), r_[1], r_[2], r_[3], x_), st_))
    len_ = [float(np.linalg.norm(np.diff(o_[0][4], axis=0), axis=1).sum()) for o_ in out_]; back_ = set()
    # (1) holes
    at_ = {}
    for r_ in _kept:
        if r_[1] > 3 or len(r_[4]) < 2: continue
        w_ = _whole.get(id(r_[4])); st_ = _find(w_) if w_ is not None else None
        for q_ in r_[4]: at_.setdefault(_rk(q_), set()).add(st_)
    ends_ = {}
    for i_, (o_, st_) in enumerate(out_):
        for q_ in (o_[4][0], o_[4][-1]): ends_.setdefault((st_, _rk(q_)), []).append(i_)
    seen_ = set(); holes_ = 0
    for i0_ in range(len(out_)):
        if i0_ in seen_ or out_[i0_][1] is None: continue
        g_ = [i0_]; seen_.add(i0_); touch_ = set()
        for i_ in g_:
            o_, st_ = out_[i_]
            for q_ in (o_[4][0], o_[4][-1]):
                if st_ in at_.get(_rk(q_), ()): touch_.add(_rk(q_)); continue
                for j_ in ends_[(st_, _rk(q_))]:
                    if j_ not in seen_: seen_.add(j_); g_.append(j_)
        if len(touch_) >= 2 and sum(len_[i_] for i_ in g_) <= 130.0: back_ |= set(g_); holes_ += 1
    n_hole_ = sum(len_[i_] for i_ in back_)
    # (2) ways out
    K_ = [r_ for r_ in _kept if r_[1] <= 3 and len(r_[4]) >= 2] + [out_[i_][0] for i_ in back_]
    smp_ = [_dense(np.asarray(r_[4], float)[:, :2]) for r_ in K_]; own_ = np.concatenate([np.full(len(q_), k_) for k_, q_ in enumerate(smp_)]); all_ = np.vstack(smp_); tree_ = cKDTree(all_)
    half_ = np.array([r_[3] / 2 for r_ in K_]); par_ = list(range(len(K_)))
    def find_(x_):
        while par_[x_] != x_: par_[x_] = par_[par_[x_]]; x_ = par_[x_]
        return x_
    node_ = {}
    for k_, r_ in enumerate(K_):
        for q_ in r_[4]:
            j_ = node_.setdefault(_rk(q_), k_); par_[find_(j_)] = find_(k_)
    for k_, q_ in enumerate(smp_):
        for e_ in (q_[0], q_[-1]):
            for j_ in tree_.query_ball_point(e_, float(half_.max()) + 6.0):
                o_ = int(own_[j_])
                if o_ != k_ and find_(o_) != find_(k_) and float(np.hypot(*(all_[j_] - e_))) < half_[o_] + 6.0: par_[find_(o_)] = find_(k_)
    groups_ = {}
    for k_ in range(len(K_)): groups_.setdefault(find_(k_), []).append(k_)
    lone_ = {}
    for f_, g_ in groups_.items():
        q_ = np.vstack([smp_[k_] for k_ in g_]); L_ = sum(float(np.linalg.norm(np.diff(smp_[k_], axis=0), axis=1).sum()) for k_ in g_)
        s_, d_ = locate(q_)
        if L_ < 1500.0 and d_.max() < ROAD_REACH - 130.0 and s_.min() > sec_of(BUILT_UP_BEFORE_S) * SECTION and s_.max() < SPLIT: lone_[f_] = (g_, L_)
    adj_ = {}
    for i_, (o_, st_) in enumerate(out_):
        if i_ in back_: continue
        c_ = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(o_[4], axis=0).T))])
        for a_ in range(len(c_) - 1): adj_.setdefault(_rk(o_[4][a_]), []).append((_rk(o_[4][a_ + 1]), c_[a_ + 1] - c_[a_], i_, a_)); adj_.setdefault(_rk(o_[4][a_ + 1]), []).append((_rk(o_[4][a_]), c_[a_ + 1] - c_[a_], i_, a_))
    use_ = {}; n_out_ = 0; m_out_ = 0.0; left_ = []
    for g_, L_ in sorted(lone_.values(), key=lambda v_: v_[1]):
        src_ = {_rk(q_) for k_ in g_ for q_ in K_[k_][4]}; dist_ = {q_: 0.0 for q_ in src_}; prev_ = {}; heap_ = [(0.0, q_) for q_ in src_]; _hq.heapify(heap_); hit_ = None
        while heap_:
            d_, q_ = _hq.heappop(heap_)
            if d_ > dist_.get(q_, 1e9): continue
            if d_ > 250.0: break
            if q_ in node_ and find_(node_[q_]) not in lone_: hit_ = q_; break
            for n2_, l_, i_, a_ in adj_.get(q_, []):
                if d_ + l_ < dist_.get(n2_, 1e9): dist_[n2_] = d_ + l_; prev_[n2_] = (q_, i_, a_); _hq.heappush(heap_, (d_ + l_, n2_))
        c_ = np.vstack([smp_[k_] for k_ in g_]).mean(0); w_ = '%.2f mi, %.0f m off, %.0f m of street' % (locate(c_[None])[0][0] / 1609.344, locate(c_[None])[1][0], L_)
        if hit_ is None: left_.append(w_); continue
        par_[find_(g_[0])] = find_(node_[hit_]); n_out_ += 1; m_out_ += dist_[hit_]; q_ = hit_
        print('  a way out for the streets at %s: %.0f m' % (w_, dist_[hit_]))
        while q_ in prev_: q0_, i_, a_ = prev_[q_]; use_.setdefault(i_, set()).add(a_); q_ = q0_
    add_ = [out_[i_][0] for i_ in sorted(back_)]
    for i_, a_ in sorted(use_.items()):
        r_ = out_[i_][0]; a_ = sorted(a_); x_ = np.asarray(r_[4])[a_[0]:a_[-1] + 2]; _whole[id(x_)] = _whole.get(id(r_[4])); add_.append((r_[0], r_[1], r_[2], r_[3], x_))
    print('streets made whole again: %d holes (%.0f m); %d groups given their way out (%.0f m); groups that meet no other street: %d' % (holes_, n_hole_, n_out_, m_out_, len(left_)))
    for w_ in left_: print('  meets no other: ' + w_)
    return _kept + add_
roads = _whole_again(); print('side streets with no building of 1950 on them that a period photograph shows: %d pieces' % _nshown)
if _btree is not None:
    _has = np.zeros(len(_bmid), bool)
    for r in roads:
        if len(r[4]) >= 2 and r[3] < 20:
            d_, j_ = _btree.query(_dense(r[4])); _has[j_[d_ < 12.0]] = True
    # Where a railroad passes under one, the bridge was built for the railroad, and is no evidence of a street (0.2.94: South 6th
    # Street, Milwaukee, was carried on through the bridge over the railroad at 90.47 mi and ended on the hill beyond, and
    # another street through the one at 89.83 mi; the county's air photograph of 1951 shows no street under either).
    # Under: a side track that crosses our line within the bridge at least 3.5 m below our own rails there. What was carried on
    # there is taken back at the very end, before the tables are written (_TAKEN_BACK): left out here, two streets fewer
    # moved a third of the whole line's trees and a fifth of its gravestones, whose places follow one another.
    _rail50 = np.genfromtxt(os.path.join(LDIR, 'route_profile.csv'), delimiter=',', names=True)['rail']
    _rows50 = np.array([[float(v_) for v_ in m_] for m_ in _re.findall(r'\{(-?\d+\.\d+)f, (-?\d+\.\d+)f, (-?\d+\.\d+)f, (-?\d+), -?\d+, (\d+)\}', open(os.path.join(ROOT, 'src/gen/branches.cpp')).read())])
    def _railroad_under(bi_):
        a_, b_ = _bsp[bi_]; i0_, i1_ = max(int(a_ / STEP) - 1, 0), min(int(b_ / STEP) + 2, len(line) - 1)
        u_ = line[i1_] - line[i0_]; L_ = np.linalg.norm(u_); u_ = u_ / L_; n_ = np.array([-u_[1], u_[0]])
        for k_ in np.nonzero(np.hypot(_rows50[:, 0] - _bmid[bi_][0], _rows50[:, 1] - _bmid[bi_][1]) < 60)[0]:
            j_ = int(_rows50[k_, 3])
            if j_ < 0 or int(_rows50[k_, 4]) & 8192: continue
            p_, q_ = _rows50[k_, :2] - line[i0_], _rows50[j_, :2] - line[i0_]; la_, lb_ = float(p_ @ n_), float(q_ @ n_)
            if (la_ < 0) == (lb_ < 0): continue
            at_ = float(p_ @ u_ + (q_ - p_) @ u_ * la_ / (la_ - lb_))
            if 0 <= at_ <= L_ and _rail50[min(i0_ + int(at_ / STEP), len(_rail50) - 1)] - _rows50[k_, 2] > 3.5: return True
        return False
    _TAKEN_BACK = []
    _nthru = 0
    for bi_ in np.nonzero(~_has)[0]:
        m_ = _bmid[bi_]
        if _in_water(m_): continue
        best_ = None; deck_ = None
        for ri_, r in enumerate(roads):
            p_ = np.asarray(r[4], float)
            if r[1] > 3 or len(p_) < 2: continue
            for e_, o_ in ((0, 1), (len(p_) - 1, len(p_) - 2)):
                v_ = m_ - p_[e_]; dist_ = float(np.linalg.norm(v_)); h_ = p_[e_] - p_[o_]; hl_ = float(np.linalg.norm(h_))
                if not (8.0 < dist_ < 110.0) or hl_ < 1e-6: continue
                if float(v_ @ h_) / (dist_ * hl_) > 0.94:
                    # (road bridges over water) Not a bridge's deck over water: carried on, the deck ran on over the land, level
                    # between its new ends and with its parapets, beside the street it belongs to (Central Street, Evanston:
                    # the deck over the North Shore Channel ran 140 m on to the 'L''s bridge and through it, 13 m north of the
                    # street, which passes under that bridge itself). Where it would have been the one, that is noted.
                    if _BRIDGE_RULES and r[2] & 1 and _wet(_dense(p_)).any():
                        if deck_ is None or dist_ < deck_[0]: deck_ = (dist_, ri_, e_)
                    elif best_ is None or dist_ < best_[0]: best_ = (dist_, ri_, e_)
        if deck_ is not None and (best_ is None or deck_[0] < best_[0]):
            _, ri_, e_ = deck_; r = roads[ri_]; p_ = np.asarray(r[4], float); u_ = (m_ - p_[e_]) / np.linalg.norm(m_ - p_[e_])
            _road_was.append((np.array([p_[e_], m_, m_ + u_ * 45.0]), r[3], r[1], r[2], None))
            print('  a bridge deck over water not carried on through a bridge of ours: at %.1f, %.1f' % (p_[e_][0], p_[e_][1]))
        if best_ is None: continue
        _, ri_, e_ = best_; r = roads[ri_]; p_ = np.asarray(r[4], float); u_ = (m_ - p_[e_]) / np.linalg.norm(m_ - p_[e_])
        ext_ = np.array([m_, m_ + u_ * 45.0])
        if _railroad_under(bi_): _TAKEN_BACK.append(ext_)
        roads[ri_] = (r[0], r[1], r[2], r[3], np.vstack([ext_[::-1], p_]) if e_ == 0 else np.vstack([p_, ext_])); _nthru += 1
        if deck_ is not None and deck_[0] < best_[0]: _new_pieces[id(roads[ri_][4])] = roads[ri_][4]      # (carried on in the deck's place: a roadway that was not there before)
    print('bridges of ours with no street under them: %d; a street carried on through: %d' % (int((~_has).sum()), _nthru))
print('side streets left out as later than 1950: %d of %d pieces' % (_n0 - len(roads), _n0))

# A street that connects to nothing. With the streets of later years left out (above, by name, and by way in
# tools/ways_not_in_1950.py), some pieces are left that join no other street at either end: a road from nowhere to nowhere,
# which no town has. A group of street pieces that meet one another but no other street, under 600 m of street in all and
# with no house on any of them, is left out. Two streets meet where an end of one lies within 6 m of the other's edge.
# (The owner, 24 December 2026: "roads don't run from or to nowhere ... no houses, connect to nothing: obviously drop".)
def _lonely_streets():
    import collections as _co
    idx_ = [i_ for i_, r_ in enumerate(roads) if r_[1] <= 3 and len(r_[4]) >= 2]
    if not idx_: return set()
    smp_ = [_dense(np.asarray(roads[i_][4], float)[:, :2]) for i_ in idx_]
    own_ = np.concatenate([np.full(len(q_), k_) for k_, q_ in enumerate(smp_)]); all_ = np.vstack(smp_); tree_ = cKDTree(all_)
    half_ = np.array([roads[i_][3] / 2 for i_ in idx_]); par_ = list(range(len(idx_)))
    def find_(x_):
        while par_[x_] != x_: par_[x_] = par_[par_[x_]]; x_ = par_[x_]
        return x_
    reach_ = float(half_.max()) + 6.0
    for k_, q_ in enumerate(smp_):
        for e_ in (q_[0], q_[-1]):
            for j_ in tree_.query_ball_point(e_, reach_):
                o_ = int(own_[j_])
                if o_ == k_ or find_(o_) == find_(k_): continue
                if float(np.hypot(*(all_[j_] - e_))) < half_[o_] + 6.0: par_[find_(o_)] = find_(k_)
    groups_ = _co.defaultdict(list)
    for k_ in range(len(idx_)): groups_[find_(k_)].append(k_)
    out_ = set(); n_ = 0; m_ = 0.0
    for g_ in groups_.values():
        len_ = sum(float(np.linalg.norm(np.diff(smp_[k_], axis=0), axis=1).sum()) for k_ in g_)
        if len_ >= 600.0: continue
        if any(_served(roads[idx_[k_]][4]) for k_ in g_) and not (len_ < 150.0 and _bn is not None and min(float(_bn.query(smp_[k_])[0].min()) for k_ in g_) > 32.0): continue      # (a stub with no house beside it goes too)
        out_ |= set(idx_[k_] for k_ in g_); n_ += 1; m_ += len_
    print('streets that connect to nothing, with no house on them: %d groups (%d pieces, %.0f m) left out' % (n_, len(out_), m_))
    return out_
_lone = _lonely_streets()
roads = [r_ for i_, r_ in enumerate(roads) if i_ not in _lone]

# Two ends of streets that face one another across a hole, and an end that stops short of the street straight ahead of it, are joined: today's
# divided roads, turned into two-lane ones on their centre line above, leave the streets that met a carriageway some metres short, and the
# crossings of two of them open. Up to 50 m between two ends, up to 25 m to a street's edge, north of Howard Street; never through a
# building, over a railroad or water, or onto our own right of way.
def _close_gaps():
    idx_ = [i_ for i_, r_ in enumerate(roads) if r_[1] <= 3 and len(r_[4]) >= 2 and not r_[2] & 2]
    smp_ = [_dense(np.asarray(roads[i_][4], float)[:, :2], 3.0) for i_ in idx_]; own_ = np.concatenate([np.full(len(q_), k_) for k_, q_ in enumerate(smp_)]); all_ = np.vstack(smp_); tree_ = cKDTree(all_)
    half_ = np.array([roads[i_][3] / 2 for i_ in idx_]); _bt = cKDTree(np.array([b_[7].mean(0) for b_ in blds])); rails_ = [w['xz'] for w in ways.values() if w['tags'].get('railway') in ('rail', 'light_rail', 'subway') and len(w['xz']) >= 2]
    _rt = cKDTree(np.vstack([_dense(q_) for q_ in rails_])) if rails_ else None; free_ = []
    for k_, i_ in enumerate(idx_):
        r_ = roads[i_]
        if r_[2] & 5 or not (HOWARD + 300 < r_[0] * SECTION < SPLIT): continue
        p_ = np.asarray(r_[4], float)[:, :2]
        for e_ in (0, -1):
            q_ = p_[e_]; c_ = np.array([x_ for x_ in (p_[1:] if e_ == 0 else p_[-2::-1]) if np.linalg.norm(x_ - q_) > 6.0][:1] or [p_[-1] if e_ == 0 else p_[0]])[0]; u_ = q_ - c_
            if np.linalg.norm(u_) < 0.5: continue
            u_ /= np.linalg.norm(u_); near_ = [j_ for j_ in tree_.query_ball_point(q_, float(half_.max()) + 1.0) if own_[j_] != k_ and np.linalg.norm(all_[j_] - q_) < half_[own_[j_]] + 1.0]
            if not near_: free_.append((k_, e_, q_, u_))
    def clear_(a_, b_, w_):
        x_ = _dense(np.array([a_, b_]), 2.0); n_ = np.array([-(b_ - a_)[1], (b_ - a_)[0]]) / max(np.linalg.norm(b_ - a_), 1e-6)
        if locate(x_)[1].min() < 20.0 or _wet(x_).any() or (_rt is not None and _rt.query(x_)[0].min() < 6.0): return False
        y_ = np.vstack([x_, x_ + n_ * w_ / 2, x_ - n_ * w_ / 2]); m_ = (a_ + b_) / 2
        return not any(inside(blds[j_][7], y_).any() for j_ in _bt.query_ball_point(m_, np.linalg.norm(b_ - a_) / 2 + 60.0))
    done_ = {}; faces_ = 0
    at_ = cKDTree(np.array([f_[2] for f_ in free_])) if free_ else None; pairs_ = []
    for a_, (k_, e_, q_, u_) in enumerate(free_):
        for b_ in at_.query_ball_point(q_, 50.0):
            k2_, e2_, q2_, u2_ = free_[b_]; d_ = float(np.linalg.norm(q2_ - q_))
            if b_ <= a_ or k2_ == k_ or d_ < 1.0: continue
            v_ = (q2_ - q_) / d_
            if v_ @ u_ > 0.92 and v_ @ u2_ < -0.92 and (max(roads[idx_[k_]][1], roads[idx_[k2_]][1]) <= 2 or d_ < 40.0): pairs_.append((d_, a_, b_))
    for d_, a_, b_ in sorted(pairs_):
        if a_ in done_ or b_ in done_ or not clear_(free_[a_][2], free_[b_][2], roads[idx_[free_[a_][0]]][3]): continue
        done_[a_] = free_[b_][2]; done_[b_] = None; faces_ += 1
    short_ = 0
    for a_, (k_, e_, q_, u_) in enumerate(free_):
        if a_ in done_: continue
        j_ = np.array([x_ for x_ in tree_.query_ball_point(q_, 40.0) if own_[x_] != k_], int)
        if not len(j_): continue
        v_ = all_[j_] - q_; al_ = v_ @ u_; ok_ = (al_ > 0) & (np.abs(v_ @ np.array([-u_[1], u_[0]])) < 3.0)
        if not ok_.any(): continue
        g_ = j_[ok_][np.argmin(al_[ok_])]; t_ = all_[g_]; gap_ = float(np.linalg.norm(t_ - q_)) - half_[own_[g_]]
        if gap_ <= 25.0 and clear_(q_, t_, roads[idx_[k_]][3]): done_[a_] = t_; short_ += 1
    say_ = []
    for a_, t_ in done_.items():
        if t_ is None: continue
        k_, e_, q_, u_ = free_[a_]; r_ = roads[idx_[k_]]; p_ = np.asarray(r_[4], float); n_ = np.vstack([[t_], p_[:, :2]]) if e_ == 0 else np.vstack([p_[:, :2], [t_]])
        _whole[id(n_)] = _whole.get(id(r_[4])); roads[idx_[k_]] = (r_[0], r_[1], r_[2], r_[3], n_); say_.append((locate(q_[None])[0][0] / 1609.344, float(locate(q_[None])[1][0]), float(np.linalg.norm(t_ - q_))))
    print('streets that broke off joined: %d pairs of ends across a hole, %d ends carried on to the street ahead; loose ends north of Howard Street in all: %d' % (faces_, short_, len(free_)))
    print('  at (miles, metres off our line, metres): ' + '; '.join('%.2f %.0f %.0f' % x_ for x_ in sorted(say_)))
_close_gaps()

_stage('buildings')
# ---- trees: street trees where the street is built up, and some in the yards ----
# Every street, house, park and parking lot draws numbers of its own, from a seed made of its own place: what is added to the
# scene or taken from it in one place moves nothing in another (0.2.95; until then all of them drew from one stream, and two
# streets left out moved most of the trees north of them).
def _rng_at(*v_): return np.random.default_rng(zlib.crc32(np.round(np.concatenate([np.ravel(np.asarray(a_, float)) for a_ in v_]) * 10).astype(np.int64).tobytes()))
def _seed_at(x_, z_): return zlib.crc32(b'%d %d' % (round(x_ * 10), round(z_ * 10))) & 255      # a tree's or a lot's own seed
# ---- schoolyards and playing fields ----
# A school's grounds on today's map, where a building of 1950 or before stands in them: a
# cinder and asphalt yard, no trees. Pitches on or beside such grounds (a high school's
# athletic field) are mown grass, and a running track is a cinder oval. That the grounds
# and fields had today's extent in 1950 is ASSUMED.
bcent_ = np.array([b[7].mean(0) for b in blds]); school_polys = []
for w in ways.values():
    t = w['tags']
    if t.get('amenity') != 'school' or 'building' in t or len(w['xz']) < 4: continue
    p = w['xz'][:-1] if np.linalg.norm(w['xz'][0] - w['xz'][-1]) < 0.5 else w['xz']
    if not (1200 < poly_area_(p) < 150000) or locate(p.mean(0))[1][0] > 1000 and not in_wedge(p.mean(0))[0]: continue
    if not inside(p, bcent_).any(): continue                 # no school building of the period in it
    if len(p) > 30: p = p[::max(1, len(p) // 30)]
    areas.append((3, p)); school_polys.append(p)
if school_polys:
    sv = Near(np.vstack(school_polys), 160.0)
    for w in ways.values():
        t = w['tags']
        if t.get('leisure') not in ('pitch', 'track') or len(w['xz']) < 4: continue
        p = w['xz'][:-1] if np.linalg.norm(w['xz'][0] - w['xz'][-1]) < 0.5 else w['xz']
        c_ = p.mean(0)
        if sv.dist(c_)[0] > 160 and not any(inside(q_, c_)[0] for q_ in school_polys): continue
        if on_shore50(c_)[0] or in_lost_park(c_)[0]: continue
        if t['leisure'] == 'track':
            ring = np.vstack([p, p[:1]])
            for k_ in range(0, len(ring) - 1, 12):
                piece = ring[k_:k_ + 13]
                if len(piece) > 1: roads.append((sec_of(locate(piece.mean(0))[0][0]), 6, 0, 7.5, piece))
        elif 250 < poly_area_(p) < 25000 and t.get('sport') not in ('basketball', 'tennis', 'volleyball'):
            if len(p) > 16: p = p[::max(1, len(p) // 16)]
            areas.append((4, p))
    roads.sort(key=lambda r: r[0])
print('schoolyards:', len(school_polys), 'pitches:', sum(1 for a in areas if a[0] == 4))
bcen = Near(np.array([b[7].mean(0) for b in blds if b[1] != GARAGE]), 45.0)
# A station nobody could walk to: a stop out in the country (State Line stands on the embankment 75 m north of Russell Road)
# whose nearest road passes at a distance gets a cinder path from the platform down to that road. (After 0.2.98: a platform that
# begins at a street has its path to that street, along its back on the side the house stands. The nearest road was asked for from
# the platform's front end, 70 to 95 m up the line, and some paths left their own street for another, across a field: Briergate's
# for US 41. Briergate has none: its house and yard stand at the street, as the photographs show.)
_rp = [(np.asarray(r[4], float), r[1]) for r in roads if r[1] <= 3 or r[1] == 5]
_rd = np.vstack([_dense(p_) for p_, _ in _rp if len(p_) >= 2]); _rdt = cKDTree(_rd)
_npath = []
for s_, k_, n_ in stations:
    if k_ not in (2, 3, 7, 8) or s_ < HOWARD: continue
    if n_ == 'Briergate': continue
    lo_, hi_ = station_extent(s_, k_, n_) if n_ in STATION_REC else (s_ - {2: 125, 3: 95, 7: 95, 8: 70}[k_], s_ + 8)       # (a recorded station: its platforms as they lie)
    own_ = min((float(_rdt.query(line[int(q_ / STEP)])[0]), int(q_ / STEP)) for q_ in np.arange(lo_, hi_ + 1, STEP))      # (how near the platform's nearest street is, and where)
    i_ = int(min(max(s_ / STEP, 1), len(line) - 2)); t_ = line[i_ + 1] - line[i_ - 1]; t_ /= np.linalg.norm(t_); rt_ = np.array([-t_[1], t_[0]])
    best_ = None
    for sg_ in (-1.0, 1.0):
        a_ = line[i_] + rt_ * sg_ * 7.0
        d_, j_ = _rdt.query(a_)
        if best_ is None or d_ < best_[0]: best_ = (float(d_), sg_, a_, _rd[j_])
    d_, sg_, a_, q_ = best_
    if own_[0] < 28.0 and any(b_ > (lo_ - 75 if n_ in STATION_REC else s_ - 170) and a_ < (hi_ + 45 if n_ in STATION_REC else s_ + 53) for a_, b_ in _bsp): continue      # (a street under the line at the platform's end: steps and a path lead down to it already, src/sim.cpp, station_way)
    if own_[0] < 28.0 and d_ > 28.0:
        o_ = own_[1]; to_ = line[min(o_ + 1, len(line) - 1)] - line[o_ - 1]; to_ /= np.linalg.norm(to_)
        sg_, a_ = 1.0, line[i_] + rt_ * 7.0; q_ = _rd[_rdt.query(line[o_] + np.array([-to_[1], to_[0]]) * 15.0)[1]]; d_ = float(np.linalg.norm(q_ - a_))
    if not (28.0 < d_ < 450.0): continue
    # beside the track at the platform, out to the foot of the bank, along it, and across to the road
    sq_, lq_ = locate(np.array([q_])); out_ = 15.0
    b_ = line[i_] + rt_ * sg_ * out_
    kq_ = int(min(max(float(sq_[0]) / STEP, 1), len(line) - 2)); tq_ = line[kq_ + 1] - line[kq_ - 1]; tq_ /= np.linalg.norm(tq_); rq_ = np.array([-tq_[1], tq_[0]])
    side_ = float((q_ - line[kq_]) @ rq_)
    pts_ = [a_, b_]
    if abs(side_) < out_ + 4.0 or side_ * sg_ < 0:
        ks_ = np.linspace(i_, kq_, max(2, int(abs(kq_ - i_) * STEP / 12.0) + 1)).astype(int)[1:]
        for kk_ in ks_:
            tt_ = line[min(kk_ + 1, len(line) - 1)] - line[max(kk_ - 1, 0)]; tt_ /= np.linalg.norm(tt_)
            pts_.append(line[kk_] + np.array([-tt_[1], tt_[0]]) * sg_ * out_)
        q_ = _rd[_rdt.query(pts_[-1])[1]]
    pts_.append(q_)
    pts_ = np.array(pts_)
    if _wet(pts_).any(): continue
    roads.append((sec_of(s_), 5, 0, 2.2, pts_)); _npath.append((n_, round(d_)))
# The lanes at the backs of the lots about the two bends of the 'L' at North Avenue and Halsted Street, where the photograph of 1938-39 shows them (tools/build_photo_blocks.py west): strips of earth and
# cinders, each on the ground as it lies; the engine stops them at the roadways they come out on.
_nlane = [0, 0.0]; _LANE_AT = []
_lane_f = os.path.join(ROOT, 'data/reconstructed_west.json')
for l_ in (json.load(open(_lane_f)).get('lanes', []) if not LINE and os.path.exists(_lane_f) else []):
    q_ = np.array([proj(*v_) for v_ in l_['pts']]); m_ = np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(q_[:-1], q_[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 3)))[:, None]])
    if _wet(m_).any() or on_far_rail(m_, 2.0).any() or on_railway(m_, 6.0).any() or any(on_landmark(v_) for v_ in m_): continue
    _LANE_AT.append(np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(q_[:-1], q_[1:]) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_) / 1.5)))[:, None]])); roads.append((sec_of(float(locate(q_.mean(0))[0][0])), 5, 0, float(l_['width']), q_)); _nlane[0] += 1; _nlane[1] += float(np.linalg.norm(np.diff(q_, axis=0), axis=1).sum()) / 1000
print("lanes about the two bends of the 'L': %d stretches, %.1f km" % tuple(_nlane))
roads.sort(key=lambda r: r[0])
print('paths laid from a station to the nearest road: %d %s' % (len(_npath), _npath))
def built_up(pts, reach): return bcen.dist(pts) < reach

# ---- street intersections, and how they were controlled about 1950 ----
# Where two streets of the map share a node. In built-up places (a dozen buildings within 100 m):
# where two main streets (primary or secondary) cross, or a main street and an arterial (tertiary),
# or two arterials among 25 buildings, or any two streets downtown (45), a traffic signal -- Chicago's of the time
# stood on posts at the corners, with four-way heads; elsewhere stop signs on the lesser street
# (the yellow octagon of before 1954), on both where two of a class meet without one through.
# ASSUMED rules, after period practice; none on our track, on bridges or at a grade crossing.
_bc_tree = cKDTree(np.array([b[7].mean(0) for b in blds if b[1] != GARAGE]))
# The streets of the open stretches beyond ROAD_REACH (in_open): kept where a house stands within 60 m, and between two that are kept
_op = [i_ for i_, r_ in enumerate(roads) if r_[1] <= 3 and len(r_[4]) >= 2 and not in_strip(np.asarray(r_[4])[:, :2]).any()] if not LINE else []
if _op:
    _om = np.array([np.asarray(roads[i_][4], float)[:, :2].mean(0) for i_ in _op]); _of = (locate(_om)[1] > ROAD_REACH + 100) & in_open(_om); _op = [i_ for i_, f_ in zip(_op, _of) if f_ or all(tuple(np.round(q_, 1)) in _open_ends for q_ in np.asarray(roads[i_][4], float)[[0, -1], :2])]
if _op:
    # (and none that would run through a farm's field or a wood of 1950, whose outlines go by the streets there were: data/fields_1950.json)
    _fd = json.load(open(os.path.join(ROOT, 'data/fields_1950.json')))['edges']; _fe = np.array([e_[:4] for e_ in _fd], float); _fw = np.array([e_[5] if e_[3] > e_[1] else e_[4] for e_ in _fd])      # each edge, and the field to the west of it
    def _afield(q_):
        k_ = np.flatnonzero((_fe[:, 1] > q_[1]) != (_fe[:, 3] > q_[1])); x_ = _fe[k_, 0] + (q_[1] - _fe[k_, 1]) * (_fe[k_, 2] - _fe[k_, 0]) / (_fe[k_, 3] - _fe[k_, 1]); j_ = x_ > q_[0]
        return bool(j_.any()) and _fw[k_[j_][np.argmin(x_[j_])]] > 0
    _fi = {i_ for i_ in _op if any(_afield(q_) for q_ in _dense(roads[i_][4], 25.0)[1:-1])}
    _ok = {i_ for i_ in _op if i_ not in _fi and (_bc_tree.query(_dense(roads[i_][4], 20.0))[0] < 60.0).any()}; _ends = lambda i_: np.asarray(roads[i_][4], float)[[0, -1], :2]
    for _ in range(3):
        _oe = cKDTree(np.vstack([_ends(i_) for i_, r_ in enumerate(roads) if r_[1] <= 3 and len(r_[4]) >= 2 and (i_ in _ok or i_ not in set(_op))])); _ok |= {i_ for i_ in _op if i_ not in _ok and i_ not in _fi and (_oe.query(_ends(i_))[0] < 1.0).all()}
    _gone = set(_op) - _ok; print('streets beyond %d m for the houses across an open stretch: %d pieces, %.0f km (%d with no house by them or in a field left out)' % (ROAD_REACH, len(_ok), sum(np.linalg.norm(np.diff(roads[i_][4], axis=0), axis=1).sum() for i_ in _ok) / 1000, len(_gone)))
    roads = [r_ for i_, r_ in enumerate(roads) if i_ not in _gone]
_rp_all = cKDTree(np.vstack([np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(r[4][:-1], r[4][1:]) for t_ in (0, 0.5)] + [r[4][-1]]) for r in roads if r[1] <= 3]))
# (road bridges over water) the streets as they were before the bridges' ways were restored or moved: an intersection that
# is one only because of those is still made, but the trees are chosen as if it were not (and cleared from it afterwards)
_rp_old = cKDTree(np.vstack([np.vstack([a_ + (b_ - a_) * t_ for a_, b_ in zip(q_[:-1], q_[1:]) for t_ in (0, 0.5)] + [q_[-1]])
                             for q_ in [r[4] for r in roads if r[1] <= 3 and id(r[4]) not in _new_pieces] + [q_ for q_, _, k_, *_ in _road_was if k_ <= 3]]))
_j_new = set()
_nodes = {}
for wi, (w, kind, width) in enumerate(road_ways):
    if w['tags'].get('bridge') not in (None, 'no') or w['tags'].get('tunnel') not in (None, 'no'): continue
    xz = w['xz']
    for k_, q_ in enumerate(xz):
        a_ = xz[max(k_ - 1, 0)]; b_ = xz[min(k_ + 1, len(xz) - 1)]; d_ = b_ - a_; l_ = np.linalg.norm(d_)
        if l_ < 0.5: continue
        _nodes.setdefault((round(q_[0], 1), round(q_[1], 1)), []).append((wi, kind, width, w['tags'].get('name') or ('#%d' % wi), d_ / l_,
                                                                         id(w) in _restored or _rk(q_) in _node_new))
junctions = []          # (sec, x, z, ax, az, bx, bz, aw, bw, ctrl, stopA, stopB)
_jdump = []            # for tuning the signal rule: s, the two streets' classes, buildings within 100 m, names
for (x_, z_), mem in _nodes.items():
    names = {m_[3] for m_ in mem}
    if len(names) < 2: continue
    c_ = np.array([x_, z_]); s_, d_ = locate(c_[None]); s_, d_ = float(s_[0]), float(d_[0])
    if d_ < 14 or d_ > road_reach(s_) or on_railway(c_[None], 10.0)[0]: continue
    if _rp_all.query(c_)[0] > 4: continue                                       # not a street the scene draws
    mem = sorted(mem, key=lambda m_: m_[1]); A = mem[0]
    B = max((m_ for m_ in mem if m_[3] != A[3]), key=lambda m_: abs(m_[4][0] * A[4][1] - m_[4][1] * A[4][0]))
    if abs(B[4][0] * A[4][1] - B[4][1] * A[4][0]) < 0.5: continue               # meeting at a shallow angle: a fork, not a crossing
    _mo = sorted((m_ for m_ in mem if not m_[5]), key=lambda m_: m_[1])
    if not (len({m_[3] for m_ in _mo}) >= 2 and _rp_old.query(c_)[0] <= 4
            and max(abs(m_[4][0] * _mo[0][4][1] - m_[4][1] * _mo[0][4][0]) for m_ in _mo if m_[3] != _mo[0][3]) >= 0.5): _j_new.add((float(x_), float(z_)))
    nb = len(_bc_tree.query_ball_point(c_, 100.0)); urban_ = nb >= 12
    _la, _lo = unproj(x_, z_)
    in_loop_ = 41.8745 < _la < 41.8870 and -87.6385 < _lo < -87.6240          # the Loop: the river, Congress Street, Michigan Avenue; every corner signalled, worked from City Hall
    _jdump.append((round(s_), int(A[1]), int(B[1]), nb, A[3], B[3]))
    ctrl = 0; stopA = stopB = 0
    if in_loop_: ctrl = 2
    elif urban_:
        # Signals, after the counts of the time: Chicago had about 960 signalized intersections in
        # 1941, 720 city and 300 park district in 1943, 1,300-1,500 in 1955-56, near 1,900 in 1959
        # (some 1,100-1,250 in 1950, under half today's 2,800-3,000), every Loop corner among them,
        # most crossings of two half-mile or mile arterials and the busy diagonals, about two a mile
        # along an arterial; side streets stopped at through streets by law. The suburbs and the
        # Wisconsin towns had theirs in their business districts. See docs/DATA.md.
        if s_ < HOWARD:                                                            # Chicago: the crossings of its main streets and arterials (many classed tertiary today); downtown, a main street at every crossing
            sig_ = (A[1] <= 2 and B[1] <= 2) or (8000 < s_ < 11500 and A[1] <= 1)
        else:                                                                      # the suburbs and the Wisconsin towns: their main crossings and business districts
            sig_ = (A[1] <= 1 and B[1] <= 1) or (A[1] <= 2 and B[1] <= 2 and nb >= 30)
        if sig_: ctrl = 2
        else:
            ctrl = 1
            if B[1] > A[1]: stopB = 1
            elif A[1] == B[1]: stopA = stopB = 1
            else: stopA = 1
    junctions.append((sec_of(s_), x_, z_, A[4][0], A[4][1], B[4][0], B[4][1], A[2] / 2, B[2] / 2, ctrl, stopA, stopB))
junctions.sort()
json.dump(_jdump, open(os.path.join(LDIR, 'junction_dump.json'), 'w'))
print('intersections: %d (%d with signals, %d with stop signs)' % (len(junctions), sum(1 for j_ in junctions if j_[9] == 2), sum(1 for j_ in junctions if j_[9] == 1)))
print('  in the Loop: %d signals' % sum(1 for j_ in junctions if j_[9] == 2 and 41.8745 < unproj(j_[1], j_[2])[0] < 41.8870 and -87.6385 < unproj(j_[1], j_[2])[1] < -87.6240))
for nm_, a_, b_ in (('Loop and south', 0, 11000), ('North Side', 11000, HOWARD), ('Skokie Valley and North Shore', HOWARD, 85000), ('Kenosha, Racine, Milwaukee', 85000, 1e9)):
    js_ = [j_ for j_ in junctions if a_ <= j_[0] * SECTION < b_]
    print('  %s: %d signals, %d stop signs' % (nm_, sum(1 for j_ in js_ if j_[9] == 2), sum(1 for j_ in js_ if j_[9] == 1)))
_jtree = cKDTree(np.array([(j_[1], j_[2]) for j_ in junctions])) if junctions else None
_jold = [(j_[1], j_[2]) for j_ in junctions if (float(j_[1]), float(j_[2])) not in _j_new] + [tuple(q_) for q_ in _junction_was]
_jtree_old = cKDTree(np.array(_jold)) if _jold else None
if _j_new or _junction_was: print('intersections made by the bridges\' ways restored or moved: %d; no longer there: %d' % (len(_j_new), len(_junction_was)))
# Traffic goes on where its street goes on, whatever the next length of it is called (tools/traffic_paths.py). The one place left as it is:
# the end of 5th Street's path at Madison Street, Milwaukee, which is put on its own way to Scott Street further down.
import traffic_paths
traffic_paths.close_slits(roads)
paths, path_kind = traffic_paths.join(paths, path_kind, [(r[1], bool(r[2] & 1), r[4]) for r in roads if r[1] <= 3 and not r[2] & 2], lambda q_: locate(q_)[1], keep=[(-20178.5, -110897.0)])
def _own_street(q_):                                                 # the street our track lies in, or beside it in the same street
    s_, d_ = locate(q_); return (d_ < 12.0) & (((s_ > meta['street0'] - 20) & (s_ < meta['street0'] + 4340)) | np.array([in_line_street(x_, 20) for x_ in s_], bool))
paths, path_kind = traffic_paths.only_on_streets(paths, path_kind, [r[4] for r in roads if r[1] <= 3 and len(r[4]) > 1], _own_street)
# traffic paths: how built-up each is (buildings within 120 m per 100 m of street), and the signals
# and stop signs along it
path_density = []; tctl = []        # tctl: (path, d, junction, axis, kind)
_jarr = np.array([(j_[1], j_[2]) for j_ in junctions]) if junctions else np.zeros((0, 2))
for pi_, pth in enumerate(paths):
    q = np.array([(a_[0], a_[1]) for a_ in pth]); cum_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
    nb = len(set(i_ for lst_ in _bc_tree.query_ball_point(q[::6], 120.0) for i_ in lst_))
    path_density.append(int(min(255, nb / max(cum_[-1] / 100.0, 1) * 8)))
    if _jtree is None: continue
    for k_, (pt, dd) in enumerate(zip(q, cum_)):
        for ji in _jtree.query_ball_point(pt, 6.0):
            j_ = junctions[ji]
            if j_[9] == 0: continue
            dirv = q[min(k_ + 1, len(q) - 1)] - q[max(k_ - 1, 0)]; dirv = dirv / max(np.linalg.norm(dirv), 1e-6)
            axis = 0 if abs(dirv[0] * j_[3] + dirv[1] * j_[4]) >= abs(dirv[0] * j_[5] + dirv[1] * j_[6]) else 1
            kind_ = 2 if j_[9] == 2 else (1 if (j_[10] if axis == 0 else j_[11]) else 0)
            if kind_ and not any(t_[0] == pi_ and t_[2] == ji for t_ in tctl): tctl.append((pi_, float(dd), ji, axis, kind_))
tctl.sort()
print('traffic controls along the through streets: %d' % len(tctl))
cand = []
for sec, kind, flags, width, p in roads:
    if kind < 2 or flags: continue
    seg = np.diff(p, axis=0); ln = np.linalg.norm(seg, axis=1); tot = ln.sum()
    cum = np.concatenate([[0], np.cumsum(ln)]); rng = _rng_at(p)
    for d in np.arange(rng.uniform(3, 12), tot, 13.0):
        k = min(int(np.searchsorted(cum, d)) - 1, len(seg) - 1); k = max(k, 0)
        if ln[k] < 0.1: continue
        t = seg[k] / ln[k]; base = p[k] + t * (d - cum[k]); n = np.array([-t[1], t[0]])
        for side in (-1, 1):
            if rng.random() < 0.2: continue                      # gaps in the row
            cand.append((*(base + n * side * (width / 2 + 0.5) + rng.normal(0, 0.25, 2)), rng.uniform(11, 19)))
for b in blds:
    if b[1] not in (HOUSE, FLAT): continue
    rng = _rng_at(b[7])
    if rng.random() < 0.5:
        c = b[7].mean(0); ang = rng.uniform(0, 2 * math.pi); r = rng.uniform(9, 15)
        cand.append((c[0] + r * math.cos(ang), c[1] + r * math.sin(ang), rng.uniform(7, 15)))
cand = np.array(cand)
ts, td = locate(cand[:, :2])
_corner = (ts >= CORNER_S0) & (ts <= CORNER_S1)
near_line = (td < np.where(_corner, CORNER_REACH - 40, 430)) & ~on_railway(cand[:, :2], 9.0) & ((ts > HOWARD) | (td < np.where(_corner, CORNER_REACH, BLD_REACH_CITY) + 20))
keep = near_line.copy(); keep[near_line] = built_up(cand[near_line, :2], 42)
# not inside a building: clear of every footprint corner by 2.5 m
allpts = Near(np.vstack([b[7] for b in blds] + [(b[7] + np.roll(b[7], -1, axis=0)) / 2 for b in blds]), 6.0)
keep[keep] = allpts.dist(cand[keep, :2]) > 2.5
keep &= ~in_area(cand[:, :2], (0, 1, 3, 4))                          # the open land has trees of its own, a schoolyard and a pitch none
if _jtree_old is not None: keep &= _jtree_old.query(cand[:, :2])[0] > 16.0  # an intersection is clear of trees (those as they were before the bridges' ways were restored or moved: see below)
trees = [(sec_of(s), x, z, int(h * 2), _seed_at(x, z)) for (x, z, h), s, k in zip(cand, ts, keep) if k]
# The street and yard trees beyond that limit (430 m of the track; 960 m at the Sedgwick and North Avenue turns), out to
# wherever buildings are kept (reach_of): until 0.2.63 the houses beyond it stood on bare streets. They are the same
# candidates, whose places and heights were drawn above with all the others, and pass the same tests.
# TREES_FAR_KEEP: the share of them kept at 430 m and at 840 m from the track (in proportion between, the second figure
# beyond): (1, 1) keeps them all. With all of them a frame in the towns north of Howard holds up to a fifth more
# triangles (docs/DATA.md). The scene keeps them all, which is what the highest render quality draws; thinning them is
# the business of the lower render qualities, when the trees are drawn, not of this file (the owner, 22 December 2026).
# A share of (0.9, 0.2) here would keep about half and hold every frame within about a ninth: the figures to aim at there.
TREES_FAR_KEEP = (1.0, 1.0)
_rng_far = np.random.default_rng(430)
far_line = ~near_line & ~on_railway(cand[:, :2], 9.0)
keep_far = far_line.copy(); keep_far[far_line] = built_up(cand[far_line, :2], 42)
keep_far[keep_far] = allpts.dist(cand[keep_far, :2]) > 2.5
keep_far &= ~in_area(cand[:, :2], (0, 1, 3, 4))
if _jtree_old is not None: keep_far &= _jtree_old.query(cand[:, :2])[0] > 16.0
_ix = np.flatnonzero(keep_far)
keep_far[_ix] = np.array([td[i_] < reach_of(cand[i_, :2], float(ts[i_])) for i_ in _ix], bool)      # the buildings' own reach, place by place
# (in the city beyond the two bends too: from afar the program shows a share of them, close by them all: src/world.cpp, far_tree_shown)
_ix = np.flatnonzero(keep_far)
keep_far[_ix] = _rng_far.random(len(_ix)) < TREES_FAR_KEEP[0] + (TREES_FAR_KEEP[1] - TREES_FAR_KEEP[0]) * np.clip((td[_ix] - 430.0) / 410.0, 0, 1)
print('street and yard trees: %d within 430 m of the track, %d more beyond it out to the buildings\' reach' % (int(keep.sum()), int(keep_far.sum())))
trees += [(sec_of(s), x, z, int(h * 2), _seed_at(x, z)) for (x, z, h), s, k in zip(cand, ts, keep_far) if k]
# (road bridges over water) The trees were chosen as before, intersection by intersection, so that every other tree keeps
# its place, height and form. Those that now stand at an intersection that was not one go (and at the end, any that stand in a roadway).
if _j_new and trees:
    _bad = cKDTree(np.array(sorted(_j_new))).query(np.array([(t_[1], t_[2]) for t_ in trees]))[0] <= 16.0; trees = [t_ for t_, b_ in zip(trees, _bad) if not b_]
    print('trees cleared from the intersections made for the bridges over water: %d' % int(_bad.sum()))
for kind, p in areas:                                                 # scattered, thicker in a cemetery
    if kind > 1: continue                                             # not in water, a schoolyard or a pitch
    lo, hi = p.min(0), p.max(0); n_ = int(poly_area_(p) / (420 if kind == 0 else 4000 if id(p) in GP_SPARSE else 700)); rng = _rng_at(p)
    q = rng.uniform(lo, hi, (n_ * 3, 2)); q = q[inside(p, q)][:n_]
    if len(q) and len(GP_OPEN_XZ): q = q[~np.any([inside(o_, q) for o_ in GP_OPEN_XZ], axis=0) & ~in_area(q, (2,))]
    if not len(q): continue
    qs, qd = locate(q); ok = (qd < 900) & ~on_railway(q, 9.0)
    trees += [(sec_of(s_), x_, z_, int(rng.uniform(9, 19) * 2), int(rng.integers(0, 256))) for (x_, z_), s_, k_ in zip(q, qs, ok) if k_]
    ok = (qd >= 900) & in_wedge(q)                                      # (and on beyond that in the city beyond the two bends)
    trees += [(sec_of(s_), x_, z_, int(rng.uniform(9, 19) * 2), int(rng.integers(0, 256))) for (x_, z_), s_, k_ in zip(q, qs, ok) if k_]
for w_ in PARKS50['woods']:                                           # woods of 1950 where a park of later years is
    p = np.array([proj(a_, b_) for a_, b_ in w_['poly']]); lo, hi = p.min(0), p.max(0); n_ = int(poly_area_(p) / w_['m2']); rng = _rng_at(p)
    q = rng.uniform(lo, hi, (n_ * 4, 2)); q = q[inside(p, q)][:n_]
    if not len(q): continue
    qs, qd = locate(q); ok = (qd < 1100) & ~on_railway(q, 9.0)
    trees += [(sec_of(s_), x_, z_, int(rng.uniform(9, 19) * 2), int(rng.integers(0, 256))) for (x_, z_), s_, k_ in zip(q, qs, ok) if k_]
# Grant Park's elm groves and rows (1938 photograph, National Register): close-set trees
for o_ in GP_GROVES_XZ:
    lo, hi = o_.min(0), o_.max(0); n_ = int(poly_area_(o_) / 110); rng = _rng_at(o_)
    q = rng.uniform(lo, hi, (n_ * 3, 2)); q = q[inside(o_, q)][:n_]
    if not len(q): continue
    qs, qd = locate(q); ok = (qd < 1500) & ~on_railway(q, 9.0)
    trees += [(sec_of(s_), x_, z_, int(rng.uniform(13, 21) * 2), int(rng.integers(0, 256))) for (x_, z_), s_, k_ in zip(q, qs, ok) if k_]
# No trees on the rail yards of 1950 (west of State about Roosevelt Road; the Illinois Central's cut
# and yard in Grant Park), nor on any other track: today's parks there were laid out since.
_n0 = len(trees)
if trees:
    _tp = np.array([(t_[1], t_[2]) for t_ in trees])
    _bad = (near_track.dist(_tp) < 5.0) | (near_alt.dist(_tp) < 15.0)     # nor on or beside the southbound Loop line's structure and platforms
    for q_ in YARDS50_XZ + [np.array([proj(a_, b_) for a_, b_ in g_['poly']]) for g_ in GP_GROUNDS if g_['kind'] == 'rail_yard']:
        lo_, hi_ = q_.min(0), q_.max(0); m_ = (_tp[:, 0] >= lo_[0]) & (_tp[:, 0] <= hi_[0]) & (_tp[:, 1] >= lo_[1]) & (_tp[:, 1] <= hi_[1])
        if m_.any(): _bad[m_] |= inside(q_, _tp[m_])
    if FAR_RAILS: _bad |= on_far_rail(_tp, 1.0)
    trees = [t_ for t_, b_ in zip(trees, _bad) if not b_]
print('trees left off the 1950 yards and the tracks: %d' % (_n0 - len(trees)))
# no tree stands in the river, a harbour or the lake (the yards of bank buildings and riverside walks put some there)
if trees:
    _tw = _wet(np.array([[t_[1], t_[2]] for t_ in trees])); trees = [t_ for t_, w_ in zip(trees, _tw) if not w_]
    print('trees left out of the water: %d' % int(_tw.sum()))
if trees:                                  # nor on the beach or the lake of 1950 at Edgewater
    _ts = on_shore50(np.array([[t_[1], t_[2]] for t_ in trees])); trees = [t_ for t_, w_ in zip(trees, _ts) if not w_]
    print('trees left off the shore of 1950 at Edgewater: %d' % int(_ts.sum()))
if trees and L_BARE:                         # nor on ground kept bare about a landmark (tools/districts_1950.py, lots)
    _tg = _in_polys(L_BARE, np.array([[t_[1], t_[2]] for t_ in trees])); trees = [t_ for t_, g_ in zip(trees, _tg) if not g_]; print('trees kept off bare ground: %d' % int(_tg.sum()))
if trees and not LINE:                       # nor, about the two bends and in the city beyond them, inside a building or on a roadway (a yard's trees keep clear of walls, not of what lies within them, and a street's of its own roadway, not of the one it crosses)
    _tc = np.array([[t_[1], t_[2]] for t_ in trees]); _ts, _td = locate(_tc); _tk = np.flatnonzero(in_wedge(_tc) | (_ts >= 11900.0) & (_ts <= 15300.0) & (_td <= 1000.0) | (_td > ROAD_REACH - 20.0)); _to = set()
    if len(_tk):
        _x0, _x1 = _tc[_tk].min(0) - 60, _tc[_tk].max(0) + 60; _tb = [b_[7] for b_ in blds if (b_[7].max(0) > _x0).all() and (b_[7].min(0) < _x1).all()]; _tlo, _thi = np.array([q_.min(0) for q_ in _tb]), np.array([q_.max(0) for q_ in _tb])
        _tr = [(np.asarray(r_[4], float), r_[3] / 2) for r_ in roads if r_[1] <= 3 and len(r_[4]) >= 2 and (np.max(r_[4], axis=0) > _x0).all() and (np.min(r_[4], axis=0) < _x1).all()]; _ta, _tz, _tw = np.vstack([q_[:-1] for q_, _ in _tr]), np.vstack([q_[1:] for q_, _ in _tr]), np.concatenate([np.full(len(q_) - 1, w_) for q_, w_ in _tr]); _tv = _tz - _ta; _tl = np.maximum((_tv * _tv).sum(1), 1e-6)
        _tzl, _tzh = np.minimum(_ta, _tz) - _tw[:, None] - 0.01, np.maximum(_ta, _tz) + _tw[:, None] + 0.01      # (the pieces' boxes, with their half widths)
        for i_ in _tk:
            c_ = _tc[i_]
            if any(inside(_tb[k_], c_[None])[0] for k_ in np.flatnonzero((_tlo[:, 0] < c_[0]) & (_thi[:, 0] > c_[0]) & (_tlo[:, 1] < c_[1]) & (_thi[:, 1] > c_[1]))): _to.add(int(i_)); continue
            k_ = np.flatnonzero((_tzl[:, 0] <= c_[0]) & (_tzh[:, 0] >= c_[0]) & (_tzl[:, 1] <= c_[1]) & (_tzh[:, 1] >= c_[1]))
            if not len(k_): continue
            f_ = np.clip(((c_ - _ta[k_]) * _tv[k_]).sum(1) / _tl[k_], 0, 1)
            if (np.hypot(*(c_ - _ta[k_] - f_[:, None] * _tv[k_]).T) < _tw[k_]).any(): _to.add(int(i_))
    trees = [t_ for i_, t_ in enumerate(trees) if i_ not in _to]; print('trees kept out of the houses and off the roadways about the two bends and beyond them: %d of %d' % (len(_to), len(_tk)))
if trees:                                    # nor inside a building, wherever along the line: of the walls only the corners and the middles were asked about above, and trees grew up through the roofs of the larger houses
    _tc = np.array([[t_[1], t_[2]] for t_ in trees]); _bm = np.array([b_[7].mean(0) for b_ in blds]); _br = np.array([np.linalg.norm(b_[7] - m_, axis=1).max() for b_, m_ in zip(blds, _bm)]); _to = set()
    for b_, q_ in zip(blds, cKDTree(_tc).query_ball_point(_bm, _br)):
        if q_: q_ = np.array(q_); _to |= set(q_[inside(b_[7], _tc[q_])].tolist())
    trees = [t_ for i_, t_ in enumerate(trees) if i_ not in _to]; print('trees that stood inside a building left out: %d' % len(_to))
if trees and _LANE_AT:                       # nor in a lane at the backs of the lots
    _tg = cKDTree(np.vstack(_LANE_AT)).query(np.array([[t_[1], t_[2]] for t_ in trees]))[0] < 2.7; trees = [t_ for t_, g_ in zip(trees, _tg) if not g_]; print('trees kept out of the lanes about the two bends: %d' % int(_tg.sum()))
if trees and _GLASS:
    _tg = _in_polys(_GLASS, np.array([[t_[1], t_[2]] for t_ in trees])); print('trees kept out of the glasshouses: %d' % int(_tg.sum())); trees = [t_ for t_, g_ in zip(trees, _tg) if not g_]
if _YARD50 and trees:
    _tg = _in_polys(_YARD50, np.array([[t_[1], t_[2]] for t_ in trees])); print('trees kept out of the gravelled yards: %d' % int(_tg.sum())); trees = [t_ for t_, g_ in zip(trees, _tg) if not g_]
if trees and WALLS:                        # nor in a landmark, or against its walls
    _tg = in_walls(np.array([[t_[1], t_[2]] for t_ in trees]), -1.0); trees = [t_ for t_, g_ in zip(trees, _tg) if not g_]
    print('trees kept out of the landmarks\' walls: %d' % int(_tg.sum()))
if trees and GROUNDS:
    _tg = in_grounds(np.array([[t_[1], t_[2]] for t_ in trees])); trees = [t_ for t_, g_ in zip(trees, _tg) if not g_]
    _bg = in_grounds(np.array([b_[7].mean(0) for b_ in blds])); blds = [b_ for b_, g_ in zip(blds, _bg) if not g_]
    _rg = in_grounds(np.array([proj(float(r_[1]), float(r_[2])) for r_ in rows]))
    for i_, r_ in enumerate(rows):
        if r_[8] and _rg[i_]:
            rows[i_] = r_[:8] + (0, 'dropped: in the grounds of a landmark (on the air photograph its lawns)', r_[10])
    print('kept off landmarks\' grounds: %d buildings, %d trees' % (int(_bg.sum()), int(_tg.sum())))
trees.sort()

_stage('schoolyards, trees')
# ---- headstones and monuments ----
# No map gives the graves. Stones stand in rows on a grid turned a little differently from block
# to block, with gaps, clear of the drives and the water; here and there an obelisk, a pillar or
# a small granite mausoleum. Generic, for the look of the place from the train: within 380 m of the track.
stones = []
path_pts = [r[4] for r in roads if r[1] == 5]
path_near = Near(np.vstack([np.vstack([a + (b - a) * t_ for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(b - a) / 2)))]) for p in path_pts for a, b in zip(p[:-1], p[1:])]), 5.0) if path_pts else None
def _blocks(lo_, hi_):                                               # a cemetery's blocks of rows: each one's corner, and how far its middle lies from the track (no stone stands 24 m from it)
    q_ = np.array([(bx_, bz_) for bx_ in np.arange(lo_[0], hi_[0], 36.0) for bz_ in np.arange(lo_[1], hi_[1], 36.0)]).reshape(-1, 2)
    return zip(q_[:, 0], q_[:, 1], locate(q_ + 18)[1])
for kind, p in areas:
    if kind != 0: continue
    lo, hi = p.min(0), p.max(0); rng = _rng_at(p)
    for bx_, bz_, bd_ in _blocks(lo, hi):
        ang = rng.uniform(-0.5, 0.5); ca, sa = math.cos(ang), math.sin(ang)
        if rng.random() < 0.18: continue                                   # a lawn left open
        gx, gz = np.meshgrid(np.arange(-16, 16, 3.1), np.arange(-16, 16, 4.6))
        q = np.stack([bx_ + 18 + gx.ravel() * ca - gz.ravel() * sa, bz_ + 18 + gx.ravel() * sa + gz.ravel() * ca], axis=1)
        q = q[rng.random(len(q)) < 0.5]
        if not len(q) or bd_ > 380 + 40: continue
        q = q[inside(p, q) & ~in_area(q, (2,))]
        if not len(q): continue
        qs, qd = locate(q); ok = (qd < 380) & (qd > 12) & ~on_railway(q, 8.0)
        if path_near is not None: ok &= path_near.dist(q) > 3.0
        for (x_, z_), s_, k_ in zip(q, qs, ok):
            if not k_: continue
            r_ = rng.random()
            ty = 3 if r_ < 0.006 else 1 if r_ < 0.05 else 2 if r_ < 0.12 else 0
            h_ = rng.uniform(2.6, 5.5) if ty == 1 else rng.uniform(1.3, 2.0) if ty == 2 else rng.uniform(0.6, 1.1) if ty == 0 else 3.4
            stones.append((sec_of(s_), x_, z_, ty, int(h_ * 20), int((ang + (rng.normal(0, 0.04))) % (2 * math.pi) / (2 * math.pi) * 256) % 256))
stones.sort()
# The rest of each cemetery, beyond 380 m of the track: the same rows by the same rule, for the far side of a large cemetery
# as it shows from the train (Calvary in Evanston runs 880 m back from the 'L') and for an eye that leaves the line (the
# free camera). They are drawn from a stream of random numbers of their own, so that nothing the scene places by chance
# (the stones nearer the track above, the parking lots and all that follows) moves.
_rng_far = np.random.default_rng(380); _n_far = 0
for kind, p in areas:
    if kind != 0: continue
    lo, hi = p.min(0), p.max(0)
    for bx_, bz_, bd_ in _blocks(lo, hi):
        ang = _rng_far.uniform(-0.5, 0.5); ca, sa = math.cos(ang), math.sin(ang)
        if _rng_far.random() < 0.18: continue                              # a lawn left open
        gx, gz = np.meshgrid(np.arange(-16, 16, 3.1), np.arange(-16, 16, 4.6))
        q = np.stack([bx_ + 18 + gx.ravel() * ca - gz.ravel() * sa, bz_ + 18 + gx.ravel() * sa + gz.ravel() * ca], axis=1)
        q = q[_rng_far.random(len(q)) < 0.5]
        if not len(q) or bd_ < 380 - 40 or LREC and bd_ > LINE_REACH: continue      # (along a line with a record of its own none beyond its strip)
        q = q[inside(p, q) & ~in_area(q, (2,))]
        if not len(q): continue
        qs, qd = locate(q); ok = (qd >= 380) & ~on_railway(q, 8.0)
        if path_near is not None: ok &= path_near.dist(q) > 3.0
        for (x_, z_), s_, k_ in zip(q, qs, ok):
            if not k_: continue
            r_ = _rng_far.random()
            ty = 3 if r_ < 0.006 else 1 if r_ < 0.05 else 2 if r_ < 0.12 else 0
            h_ = _rng_far.uniform(2.6, 5.5) if ty == 1 else _rng_far.uniform(1.3, 2.0) if ty == 2 else _rng_far.uniform(0.6, 1.1) if ty == 0 else 3.4
            stones.append((sec_of(s_), x_, z_, ty, int(h_ * 20), int((ang + (_rng_far.normal(0, 0.04))) % (2 * math.pi) / (2 * math.pi) * 256) % 256)); _n_far += 1
stones.sort()
print('grave markers beyond 380 m of the track: %d' % _n_far)

_stage('stones')
# ---- the waters as they are drawn: every pond, river, canal and slip (where areas overlap, the first in the list holds: src/world.cpp, area_at) ----
# One rule for the whole line: nothing that stands on the ground stands in them. A lot is laid clear of them, on another side of its building if need be; what is in them at the end goes (nothing_in_the_water, below).
class Waters:
    def __init__(s): s.w = [(i_, np.asarray(r_, float)) for i_, (k_, r_) in enumerate(areas) if k_ == 2 and len(r_) >= 3]; s.lo = np.array([r_.min(0) for _, r_ in s.w]).reshape(-1, 2); s.hi = np.array([r_.max(0) for _, r_ in s.w]).reshape(-1, 2)
    def has(s, pts):
        pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
        for j_ in np.nonzero((s.lo < pts.max(0)).all(1) & (s.hi > pts.min(0)).all(1))[0] if len(pts) else ():
            i_, r_ = s.w[j_]; sel = np.nonzero((pts >= s.lo[j_]).all(1) & (pts <= s.hi[j_]).all(1) & ~out)[0]
            if len(sel): sel = sel[np.array(inside(r_, pts[sel]), bool)]
            for k2_, r2_ in areas[:i_] if len(sel) else ():
                if k2_ == 2 or len(r2_) < 3 or not len(sel): continue
                r2_ = np.asarray(r2_, float); on_ = (pts[sel] >= r2_.min(0)).all(1) & (pts[sel] <= r2_.max(0)).all(1)
                if on_.any(): on_[on_] = np.array(inside(r2_, pts[sel][on_]), bool); sel = sel[~on_]
            out[sel] = True
        return out
def _lot_grid(l_):
    ax_ = np.array([l_[3], l_[4]]); ay_ = np.array([-ax_[1], ax_[0]])
    return np.array([np.array([l_[1], l_[2]]) + ax_ * (u_ * l_[5]) + ay_ * (v_ * l_[6]) for u_ in np.linspace(-1, 1, 9) for v_ in np.linspace(-1, 1, 5)])
_waters = Waters()
# ---- parking lots beside the larger shops, works and public buildings, where the ground is clear ----
def obb(p):
    best = None
    for i in range(len(p)):
        e = p[(i + 1) % len(p)] - p[i]; l = np.linalg.norm(e)
        if l < 0.5: continue
        e = e / l; n = np.array([-e[1], e[0]]); a = p @ e; b = p @ n
        ar = (a.max() - a.min()) * (b.max() - b.min())
        if best is None or ar < best[0]: best = (ar, e, n, a.min(), a.max(), b.min(), b.max())
    return best[1:]
fp = []
for b in blds:
    q = b[7]; fp += [q, (q + np.roll(q, -1, axis=0)) / 2]
fp = Near(np.vstack(fp), 6.0)
rp = []; rw = []
_lot_new = []          # (road bridges over water) the roads restored or moved there: the lots are placed clear of the roads as they were, and cleared off these afterwards
for sec, kind, flags, width, p in [r_[:5] for r_ in roads] + [(0, k_, 0, w_, q_) for q_, w_, k_, *_ in _road_was]:
    new_ = id(p) in _new_pieces
    for a, b2 in zip(p[:-1], p[1:]):
        n = max(1, int(np.linalg.norm(b2 - a) / 6))
        for k in range(n + 1):
            if new_: _lot_new.append((a + (b2 - a) * k / n, (14 if kind == 4 else width / 2) + 3.5))
            else: rp.append(a + (b2 - a) * k / n); rw.append((14 if kind == 4 else width / 2) + 3.5)
rp = np.array(rp); rw = np.array(rw)
_rp_tree = cKDTree(rp)
lots = []
taken = np.zeros((0, 2)); _ground_track = Near(_bp[(_bk & 1) == 0][:, :2], 12.0)
for b in blds:
    sec, typ, levels, material, conf, year, seed, p = b[:8]
    if typ not in (STORE, INDUSTRIAL, CIVIC) or poly_area(p) < 350: continue
    if FAR_OUT or not LINE and in_wedge(p.mean(0))[0]: _ls, _ld = locate(p.mean(0)); _lf = far_ground(p.mean(0), float(_ls[0]), float(_ld[0]))
    else: _lf = False
    if _lf: continue                                                    # (none in the city beyond the two bends: tools/far_city.py)
    e, n, a0, a1, b0, b1 = obb(p)
    depth = 15.0
    for (ax, ay, lo, hi, edge, sign) in ((e, n, a0, a1, b1, 1), (e, n, a0, a1, b0, -1), (n, e, b0, b1, a1, 1), (n, e, b0, b1, a0, -1)):
        length = min(hi - lo, 44.0)
        if length < 14: continue
        c = ax * (lo + hi) / 2 + ay * (edge + sign * (depth / 2 + 1.5))
        us = np.arange(-length / 2, length / 2 + 0.1, 3.5); vs = np.arange(-depth / 2, depth / 2 + 0.1, 3.5)
        g = np.array([c + ax * u + ay * v for u in us for v in vs])
        if (fp.dist(g) < 2.0).any() or in_walls(g, -2.0).any(): continue
        _ix = _rp_tree.query_ball_point(c, 85.0); near = rp[_ix]; nw = rw[_ix]
        if len(near) and (np.sqrt(((g[:, None, :] - near[None, :, :]) ** 2).sum(-1)) < nw[None, :]).any(): continue
        if len(taken) and (((g[:, None, :] - taken[None, -4000:, :]) ** 2).sum(-1).min(1) < 3.0 ** 2).any(): continue      # (lots are made in order along the line: only the latest can be near)
        ls, ld = locate(g)
        if ld.min() < 16 or on_railway(g, 10.0).any() or on_shore50(g).any() or _waters.has(g).any() or len(_rsrc) > 1 and on_other_track(g).any() or (_ground_track.dist(g) < 5.5).any(): continue      # (nor on the tracks of a line's own, nor on any railroad's on the ground: until 1 January 2027 some 57 lay on one)
        taken = np.vstack([taken, g])
        lots.append((sec_of(locate(c)[0][0]), c[0], c[1], ax[0], ax[1], length / 2, depth / 2, int(length / 2.9 * _rng_at(c).uniform(0.2, 0.6)), _seed_at(*c)))
        break
if _lot_new and lots:
    _lp = np.array([q_ for q_, _ in _lot_new]); _lw = np.array([w_ for _, w_ in _lot_new]); _lt = cKDTree(_lp); _keep = []
    for l_ in lots:
        c = np.array([l_[1], l_[2]]); ax = np.array([l_[3], l_[4]]); ay = np.array([-ax[1], ax[0]])
        g = np.array([c + ax * u + ay * v for u in np.arange(-l_[5], l_[5] + 0.1, 3.5) for v in np.arange(-l_[6], l_[6] + 0.1, 3.5)])
        _ix = _lt.query_ball_point(c, 85.0)
        _keep.append(not (len(_ix) and (np.sqrt(((g[:, None, :] - _lp[_ix][None, :, :]) ** 2).sum(-1)) < _lw[_ix][None, :]).any()))
    print('parking lots cleared from the roadways made for the bridges over water: %d' % (len(lots) - sum(_keep)))
    lots = [l_ for l_, k_ in zip(lots, _keep) if k_]
# the gravelled yards about buildings by the roads, read off the period photographs (data/found_1950.json, yards)
for r_ in FOUND.get('yards', []):
    c = np.array([r_['x'], r_['z']]); s_, d_ = locate(c); g_ = math.radians(r_['way'])
    if float(d_[0]) <= reach_of(c, float(s_[0])): lots.append((sec_of(float(s_[0])), c[0], c[1], math.cos(g_), math.sin(g_), r_['length'] / 2, r_['width'] / 2, r_['cars'], _seed_at(*c), int(r_.get('police', 0))))
# the wedge of surface parking between the Illinois Central yard and the Outer Drive (1938 photograph)
for r_ in GRANT_PARK['lots']:
    a_, b_ = np.array(proj(*r_['from'])), np.array(proj(*r_['to'])); c = (a_ + b_) / 2; L_ = np.linalg.norm(b_ - a_); ax = (b_ - a_) / L_
    lots.append((sec_of(locate(c)[0][0]), c[0], c[1], ax[0], ax[1], L_ / 2, r_['depth_m'] / 2, min(255, int(L_ / 2.9 * r_['full'])), _seed_at(*c)))
lots.sort()

_stage('parking lots')
# ---- the high-tension lines beside the track, followed whole ----
# Today's 138 kV lines (OpenStreetMap power=line ways; each node is a tower). A line runs beside the track where three
# of its towers or more stand within 70 m of it. From each loose end the map is followed on, way by way (a line of the
# same kind first, then the way that goes on straightest), until the line meets another line drawn here, ends at a
# substation, or runs out past HT_REACH from the track, so that a line does not stop where the map happens to split it
# into ways, at the edge of the modelled ground, or where it crosses the railway: a tower that would stand on the track
# is left out and the wires carried over to the next (0.2.44; before, each way was taken alone, only where it ran
# beside the track and within the modelled ground, and a line stopped wherever its next way turned away). A period
# colour photograph shows such towers beside the track; that every one of today's stood in 1950 is ASSUMED. Not taken:
# a line standing on the old roadbed itself, which can only have been built after the railway closed, and a
# substation's bus work (towers a few metres apart). A substation a line drawn here ends at or passes through is
# drawn too (`yards`, below). The pole frames, portals and transformers of a yard's taps, which the map draws as lines
# as well, are sorted out at the end (tools/power_yards.py), when the towers here have served every other purpose.
# Not every node of a way taken is a tower of 1950: a junction's own supports, a second support a few metres from a
# tower and one set since in the middle of a span are left out by the rules further down ("a junction's own supports
# are not the line's towers").
import collections
HT_REACH = 6000.0
towers = []          # [x, z, next, sec, flags]: flags 1 the tower carries a catenary bridge, 2 its place is ASSUMED (no record), 4 a yard's take-off gantry
_HT_FILES = [os.path.join(ROOT, 'build/power/' + f_) for f_ in ('lines_corridor.json', 'lines.json', 'lines_north.json', 'lines_wis.json')]
_htw = {}; HT_SUBS = []; _sub_seen = set()
for pf in _HT_FILES:
    if not os.path.exists(pf): continue
    for w in json.load(open(pf))['elements']:
        tg_ = w.get('tags', {})
        if tg_.get('power') == 'substation':
            if (w['type'], w['id']) in _sub_seen: continue
            _sub_seen.add((w['type'], w['id']))
            if w['type'] == 'way' and 'geometry' in w: q_ = [proj(g['lat'], g['lon']) for g in w['geometry'] if g]
            elif w['type'] == 'relation' and 'members' in w: q_ = [proj(g['lat'], g['lon']) for m_ in w['members'] if m_.get('role') == 'outer' for g in m_.get('geometry', []) if g]
            else: continue
            if len(q_) >= 3: HT_SUBS.append((tg_.get('name') or '', np.array(q_)))
            continue
        if w.get('type') != 'way' or tg_.get('power') != 'line' or 'geometry' not in w or w['id'] in _htw: continue
        _htw[w['id']] = (tg_.get('voltage') or '', np.array([proj(g['lat'], g['lon']) for g in w['geometry']]))
# Those lines as they ran about 1950, where the air photographs show it (`lines` in data/power_yards_1950.json): ways out, ways of which a part
# stood, lines no way of today's map has; and the yards that came after them (gone) off the map before any line is followed to one.
_HY = json.load(open(os.path.join(ROOT, 'data/power_yards_1950.json'))); _HL = _HY['lines']; _hnode = lambda e: _htw[e[0]][1][e[1]]
_hstrung = {-1 - j_: ('138000', np.array([_hnode(r_['from'])] + [proj(*a_) for a_ in r_.get('pts', [])] + ([_hnode(r_['to'])] if 'to' in r_ else []))) for j_, r_ in enumerate(_HL['strung']) if r_['from'][0] in _htw}
for i_ in _HL['out']: _htw.pop(i_, None)
for i_, (a_, b_) in _HL['part'].items():
    if int(i_) in _htw: _htw[int(i_)] = (_htw[int(i_)][0], _htw[int(i_)][1][a_:b_ + 1])
_htw.update(_hstrung)
HT_SUBS = [(nm_, q_) for nm_, q_ in HT_SUBS if not any(inside(q_, np.array([proj(*r_['at'])]))[0] for r_ in _HY['yards'] if r_.get('gone'))]
def _hk(q): return (int(round(q[0])), int(round(q[1])))
_hv = collections.defaultdict(list)
for i_, (v_, p_) in _htw.items():
    for k_, q_ in enumerate(p_): _hv[_hk(q_)].append((i_, k_))
def _h138(v): return '138000' in v.split(';')
_hinfo = {}
for i_, (v_, p_) in _htw.items():
    s_, d_ = locate(p_); nr_ = d_ < 70
    _hinfo[i_] = (int(nr_.sum()), bool(nr_.sum() and np.median(d_[nr_]) < 15),
                  bool(len(p_) > 2 and np.median(np.linalg.norm(np.diff(p_, axis=0), axis=1)) < 25),
                  float(np.median(d_[nr_])) if nr_.sum() else 1e9)
# A line of today's map with two towers or more on a drawn side track, away from our own line (whose towers are the
# company's own), follows the track's bed itself: it was strung after the track was lifted, and none of it stands. It is
# not drawn, and no line is followed on into it or on from it. (Four towers of the Skokie to Devon line stood on the Oakton
# Street interchange's lead and the C&NW's track, one of them astride the rails; the owner, 24 December 2026: "were those
# high tension lines even there?" The line along our own track was: it was built with the Skokie Valley Route.)
def _ht_stand(p_):
    """of a way's nodes: those that can stand (in reach, off the railways and our passing tracks), those of them on a drawn side track, and each one's s and distance"""
    s_, d_ = locate(p_); ok_ = (d_ < HT_REACH) & ~on_railway(p_, 6.5)
    if _own_near is not None: ok_ &= _own_near.dist(p_) > 6.5          # (nor on a passing track of ours: a tower of today's map on its place has come since the track went)
    return ok_, ok_ & (near_track_twr.dist(p_) < 5.5), s_, d_
_HT_BED = {}
for i_, (v_, p_) in _htw.items():
    ok_, on_, s_, d_ = _ht_stand(p_)
    if (on_ & (d_ > 60.0)).sum() >= 2: _HT_BED[i_] = (int(on_.sum()), int(ok_.sum()), round(float(s_[on_].min())), round(float(s_[on_].max())))
HT = set(i_ for i_, (v_, p_) in _htw.items() if _h138(v_) and _hinfo[i_][0] >= 3 and not _hinfo[i_][1] and not _hinfo[i_][2] and i_ not in _HT_BED)
_n_beside = len(HT)
_hsub_c = [(nm_, q_, q_.min(0) - 120, q_.max(0) + 120) for nm_, q_ in HT_SUBS]
def _sub_at(q, margin=30.0):
    """the substation whose outline (with a margin) holds q, or None"""
    for j_, (nm_, q_, lo_, hi_) in enumerate(_hsub_c):
        if lo_[0] <= q[0] <= hi_[0] and lo_[1] <= q[1] <= hi_[1]:
            if inside(q_, np.array([q]))[0] or np.min(np.linalg.norm(q_ - q, axis=1)) < margin: return j_
    return None
_hq = [(i_, e_) for i_ in HT for e_ in (0, -1)]; _hdone = set(); HT_ENDS = []
while _hq:
    i_, e_ = _hq.pop()
    if (i_, e_) in _hdone: continue
    _hdone.add((i_, e_))
    p_ = _htw[i_][1]; q_ = p_[e_]
    oth_ = [(j_, k_) for j_, k_ in _hv[_hk(q_)] if j_ != i_]
    if any(j_ in HT for j_, k_ in oth_): continue                              # it meets a line drawn here
    d0_ = float(locate(q_)[1][0])
    if d0_ > HT_REACH: continue                                                 # out of reach: drawn to there
    if _sub_at(q_, 120.0) is not None: HT_ENDS.append((i_, 'substation', q_)); continue        # (a line comes down to a yard's frames from a last tower outside its fence)
    if any(_hinfo[j_][1] and 2.0 < _hinfo[j_][3] < 12.0 for j_, k_ in oth_): HT_ENDS.append((i_, 'strip', q_)); continue      # it goes on on the strip's towers
    dir_ = q_ - (p_[-2] if e_ == -1 else p_[1]); dir_ = dir_ / (np.linalg.norm(dir_) + 1e-9)
    cand_ = []
    for j_, k_ in oth_:
        if _hinfo[j_][1] or _hinfo[j_][2] or j_ in _HT_BED: continue
        pj_ = _htw[j_][1]; nx_ = pj_[k_ + 1] if k_ + 1 < len(pj_) else pj_[k_ - 1]
        t_ = (nx_ - q_) / (np.linalg.norm(nx_ - q_) + 1e-9)
        cand_.append((0 if _h138(_htw[j_][0]) else 1, -float(np.dot(dir_, t_)), j_))
    if cand_:
        cand_.sort(); j_ = cand_[0][2]; HT.add(j_); _hq += [(j_, 0), (j_, -1)]; continue
    HT_ENDS.append((i_, 'loose', q_))
# ---- a junction's own supports are not the line's towers; a tower a span; no tower doubled ----
# Asked: "north of northbrook there is a strange cluster of high tension towers that shouldnt be there". Where today's
# lines are tapped, tied together or led past a later substation the map draws each circuit's own way round the corner:
# short ways of a few nodes, on poles set a few metres from the line's towers and in the middle of its spans, across
# the track to a pole on the other side, two such ways side by side between the same two towers. Every node of them
# stood here as a tower, and where two ways came to a tower that led on already a second tower was set on the first to
# carry their wires. The rule now (docs/DATA.md, "Stray high-tension towers north of Northbrook"):
#   1. A way under HT_LONG that touches no drawn substation is a junction's work, not a line (one that does is the
#      yard's work, which tools/power_yards.py sorts out as before). Its own supports are not towers. A support standing
#      nearer a tower of a line than two towers can stand side by side (HT_SIDE) is that tower's auxiliary and counts
#      as the tower.
#   2. The line is carried through the junction: between two line towers that the junction's ways join, on the
#      shortest way, a tower stands at each even division at about the standard span (HT_SPAN), on the junction's
#      support nearest it, and the other supports go. Supports that lead to no second line tower (a tap to a line not
#      drawn here) go with their wires.
#   3. On a line's own way two towers stand no nearer each other than HT_MIN_SPAN (the strip's rule, below): of two
#      that do, the one whose going leaves the more even spans is left out and the wires carried over (today's pairs of
#      poles where one tower stood, a node drawn twice). And a tower standing in the middle of one standard span (its
#      two spans together no more than HT_ONE_SPAN) has been set in the span since: it is left out too.
#   4. No tower is doubled. A tower leads on to one next only (its wires): where a span joins two towers that both
#      lead on already, the shorter of the two chains is turned round to end here. A span that would close a ring of
#      towers is not made.
#   5. (when the strip's towers are set, below) A line's tower stands no nearer the strip's tower line than HT_SIDE: one
#      that does is set out square from the track to that distance. And where the map leaves a gap of two spans or
#      more between two towers of a line beside the track, with no tower of its own left out between them, ASSUMED
#      towers (flag 2) stand at the even divisions, as on the strip.
# The drawn substations are left as they were: no way of theirs is touched, and no tower within HT_YARD_KEEP of a fence.
import heapq
HT_LONG = 600.0             # a way this long is a line (tools/power_yards.py's LONG_M: the shortest line way at a drawn yard is 1.2 km)
HT_YARD = 60.0              # (its ZONE_M) a short way with a node this near a drawn yard's fence is the yard's own work
HT_YARD_KEEP = 150.0        # (its END_REACH) the towers this near a drawn yard are left to it
HT_SPAN = 152.4             # the lines' span, 500 ft (the strip's TOWER_SPACING)
HT_MIN_SPAN = 60.0          # two towers of one line stand no nearer each other
HT_ONE_SPAN = 1.1 * HT_SPAN # two spans that together make no more are one span with a tower set in it since
HT_GAP = 1.5 * HT_SPAN      # a span of more beside the track is a gap in the map (750 ft; the conductors of a span of 500 ft sag 10 ft 10 in)
# How near two towers can stand side by side: the middle arm of either form reaches 14 ft 11 in from the tower's middle
# (the company's cross-section, src/world.cpp's TOWER_ARM), and the towers keep 15 ft between a conductor and the next
# above it; two towers whose facing arms keep that much apart stand 2 x 14 ft 11 in + 15 ft = 44 ft 10 in, 13.7 m,
# middle to middle (ESTIMATED: the least; the drawing itself sets its two tower lines 60 ft 6 in, 18.4 m, apart).
HT_SIDE = 13.7
_hok = {}                   # which nodes of each way can stand: within reach and off the track
_hside_at = []
for i_ in HT:
    # Nor on any other track that is drawn (the side tracks, as the strip's own towers are kept off them): a tower of today's
    # map there has come since the track went.
    ok_, _on_side, s_, d_ = _ht_stand(_htw[i_][1])
    if _on_side.any(): _hside_at.extend(round(float(v_)) for v_ in s_[_on_side]); ok_ = ok_ & ~_on_side
    _hok[i_] = ok_
print("towers of today's map left out because they stand on a side track: %d, abreast of s = %s; lines left out whole for following a track's bed (way: towers on track, towers in reach, s from, to): %s" % (len(_hside_at), sorted(_hside_at), _HT_BED))
# the substations that are drawn (`yards`, below): those a line ends at, and those a node of the lines stands in
_yused = set(j_ for i_, w_, q_ in HT_ENDS if w_ == 'substation' for j_ in [_sub_at(q_, 120.0)] if j_ is not None)
for i_ in sorted(HT):
    for q_ in _htw[i_][1][_hok[i_]]:
        j_ = _sub_at(q_, 5.0)
        if j_ is not None: _yused.add(j_)
_hzone = []
for j_ in sorted(_yused):
    q_ = HT_SUBS[j_][1]
    if locate(q_.mean(0))[1][0] > HT_REACH: continue
    e_, n_, a0_, a1_, b0_, b1_ = obb(q_)
    if (a1_ - a0_) / 2 < 8 or (b1_ - b0_) / 2 < 6: continue
    _hzone.append(q_[:-1] if np.allclose(q_[0], q_[-1]) else q_)
def _zone_dist(q):
    """how far q stands from the nearest drawn substation's fence (0 inside it)"""
    best = 1e9
    for o_ in _hzone:
        lo_, hi_ = o_.min(0) - 200, o_.max(0) + 200
        if not (lo_[0] <= q[0] <= hi_[0] and lo_[1] <= q[1] <= hi_[1]): continue
        if inside(o_, np.array([q]))[0]: return 0.0
        for a_, b_ in zip(o_, np.roll(o_, -1, axis=0)):
            e_ = b_ - a_; l_ = float(e_ @ e_) or 1.0; u_ = min(max(float((q - a_) @ e_) / l_, 0.0), 1.0)
            best = min(best, float(np.linalg.norm(q - (a_ + e_ * u_))))
    return best
_hlen = {i_: float(np.linalg.norm(np.diff(_htw[i_][1], axis=0), axis=1).sum()) for i_ in HT}
_hyardw = set(i_ for i_ in HT if _hlen[i_] < HT_LONG and any(_zone_dist(q_) <= HT_YARD for q_ in _htw[i_][1]))
_hjw = set(i_ for i_ in HT if _hlen[i_] < HT_LONG and i_ not in _hyardw)          # the junctions' ways
_hfix = {}                  # the nodes that stand whatever a junction does: those of the lines and of the yards' work
for i_ in sorted(HT - _hjw):
    for q_ in _htw[i_][1][_hok[i_]]: _hfix.setdefault(_hk(q_), q_)
_hfix_k = sorted(_hfix); _hfix_t = cKDTree(np.array([_hfix[k_] for k_ in _hfix_k])) if _hfix else None
# 1, 2. the junctions: their ways as a net of supports between line towers
_jadj = collections.defaultdict(dict); _jpos = {}; _jcan = set(); _jheld = set()
for i_ in sorted(_hjw):
    p_ = _htw[i_][1]; ks_ = []
    for k_, q_ in enumerate(p_):
        key_ = _hk(q_)
        if key_ not in _hfix and _hfix_t is not None:
            d_, n_ = _hfix_t.query(q_)
            if d_ < HT_SIDE: key_ = _hfix_k[n_]                            # a pole beside a tower of the line: the tower
        if key_ in _hfix: _jpos[key_] = _hfix[key_]; _jheld.add(key_)
        else:
            _jpos.setdefault(key_, q_)
            if _hok[i_][k_]: _jcan.add(key_)
        ks_.append(key_)
    for a_, b_ in zip(ks_[:-1], ks_[1:]):
        if a_ == b_: continue
        d_ = float(np.linalg.norm(_jpos[a_] - _jpos[b_])); d_ = min(d_, _jadj[a_].get(b_, 1e18)); _jadj[a_][b_] = d_; _jadj[b_][a_] = d_
def _jpaths(a):
    """from line tower a through a junction's supports: the shortest way to each other line tower reached without passing a third"""
    dist_ = {a: 0.0}; prev_ = {}; pq_ = [(0.0, a)]; out_ = {}
    while pq_:
        d_, u_ = heapq.heappop(pq_)
        if d_ > dist_.get(u_, 1e18): continue
        if u_ != a and u_ in _hfix: out_[u_] = d_; continue
        for v_, w_ in sorted(_jadj[u_].items()):
            if d_ + w_ < dist_.get(v_, 1e18): dist_[v_] = d_ + w_; prev_[v_] = u_; heapq.heappush(pq_, (d_ + w_, v_))
    res_ = {}
    for b_, d_ in out_.items():
        ch_ = [b_]
        while ch_[-1] != a: ch_.append(prev_[ch_[-1]])
        res_[b_] = (d_, ch_[::-1])
    return res_
_jedges = sorted(((d_, a_, b_, ch_) for a_ in sorted(k_ for k_ in _jadj if k_ in _hfix) for b_, (d_, ch_) in _jpaths(a_).items() if a_ < b_), key=lambda e_: e_[:3])
_jroot = {}
def _jfind(k):
    while _jroot.setdefault(k, k) != k: _jroot[k] = _jroot[_jroot[k]]; k = _jroot[k]
    return k
_jspans = []                # each junction's through line: the nodes that stand, one after another
for d_, a_, b_, ch_ in _jedges:
    if _jfind(a_) == _jfind(b_): continue                                   # (those two are joined through the junction already)
    _jroot[_jfind(a_)] = _jfind(b_)
    cum_ = [0.0]
    for u_, v_ in zip(ch_[:-1], ch_[1:]): cum_.append(cum_[-1] + _jadj[u_][v_])
    n_ = max(1, int(round(cum_[-1] / HT_SPAN))); keep_ = [ch_[0]]; lo_ = 1
    for j_ in range(1, n_):
        cand_ = [(abs(cum_[m_] - cum_[-1] * j_ / n_), m_) for m_ in range(lo_, len(ch_) - 1) if ch_[m_] in _jcan]
        if not cand_: break
        dv_, m_ = min(cand_)
        if dv_ > HT_SPAN / 2: continue                                      # (no support near that division: a longer span)
        keep_.append(ch_[m_]); lo_ = m_ + 1
    _jspans.append(keep_ + [ch_[-1]])
# 3. the nodes of a line's own way that stand
_hheld_n = collections.Counter(_hk(q_) for i_ in HT if i_ not in _hjw for q_ in _htw[i_][1])
def _held(i, k):
    """must this node of way i stand: another way's node as well, a junction's line tower, or one left to a drawn yard"""
    q_ = _htw[i][1][k]; key_ = _hk(q_)
    return _hheld_n[key_] > 1 or key_ in _jheld or _zone_dist(q_) <= HT_YARD_KEEP
_hthin = 0; _hmid = 0
def _standing(i):
    global _hthin, _hmid
    p_ = _htw[i][1]; idx_ = [k_ for k_ in range(len(p_)) if _hok[i][k_]]
    if i in _hyardw: return idx_
    dd_ = lambda a, b: float(np.linalg.norm(p_[a] - p_[b]))
    while True:
        best_ = None
        for n_, (a_, b_) in enumerate(zip(idx_[:-1], idx_[1:])):
            d_ = dd_(a_, b_)
            if d_ >= HT_MIN_SPAN or (best_ is not None and d_ >= best_[0]): continue
            same_ = _hk(p_[a_]) == _hk(p_[b_])                               # (a node drawn twice)
            ha_, hb_ = _held(i, a_) and not same_, _held(i, b_) and not same_
            if ha_ and hb_: continue
            best_ = (d_, n_, ha_, hb_)
        if best_ is None: break
        d_, n_, ha_, hb_ = best_; a_, b_ = idx_[n_], idx_[n_ + 1]
        pa_ = idx_[n_ - 1] if n_ > 0 else None; nb_ = idx_[n_ + 2] if n_ + 2 < len(idx_) else None
        ca_ = (abs(dd_(pa_, b_) - HT_SPAN) if pa_ is not None else 0.0) + (abs(dd_(b_, nb_) - HT_SPAN) if nb_ is not None else 0.0)      # without a
        cb_ = (abs(dd_(pa_, a_) - HT_SPAN) if pa_ is not None else 0.0) + (abs(dd_(a_, nb_) - HT_SPAN) if nb_ is not None else 0.0)      # without b
        idx_.pop(n_ if (hb_ or (not ha_ and ca_ < cb_)) else n_ + 1); _hthin += 1
    while True:                                                             # a tower set in the middle of one span
        best_ = None
        for n_ in range(1, len(idx_) - 1):
            d_ = dd_(idx_[n_ - 1], idx_[n_]) + dd_(idx_[n_], idx_[n_ + 1])
            if d_ > HT_ONE_SPAN or (best_ is not None and d_ >= best_[0]) or _held(i, idx_[n_]): continue
            best_ = (d_, n_)
        if best_ is None: return idx_
        idx_.pop(best_[1]); _hmid += 1
# the towers: one at each node that stands; each node shared by two ways is one tower
_twi = {}
def _tower_at(q):
    k_ = _hk(q)
    if k_ not in _twi:
        s_, d_ = locate(q); towers.append([float(q[0]), float(q[1]), -1, sec_of(s_[0]), 0]); _twi[k_] = len(towers) - 1
    return _twi[k_]
def _leads_to(a, b):
    """does following the towers on from a come to b (or round a loop)? A link that would close a loop is never made"""
    seen_ = set(); k_ = a
    while k_ >= 0 and k_ not in seen_:
        if k_ == b: return True
        seen_.add(k_); k_ = towers[k_][2]
    return k_ >= 0
def _led(a):
    """the towers a leads on to, to the last"""
    ch_ = [a]
    while towers[ch_[-1]][2] >= 0 and len(ch_) <= len(towers): ch_.append(towers[ch_[-1]][2])
    return ch_
_hlinks = 0; _hturn = 0; _hring = 0; _hgaps = []
def _join(a, b):
    """the span between towers a and b (4, above)"""
    global _hlinks, _hturn, _hring
    if a == b or towers[a][2] == b or towers[b][2] == a: return                 # (two ways with the same span)
    if towers[a][2] < 0 and not _leads_to(b, a): towers[a][2] = b
    elif towers[b][2] < 0 and not _leads_to(a, b): towers[b][2] = a
    else:
        ca_, cb_ = _led(a), _led(b)
        if ca_[-1] == cb_[-1] or towers[ca_[-1]][2] >= 0 or towers[cb_[-1]][2] >= 0: _hring += 1; return      # (joined already another way round)
        if len(cb_) < len(ca_): a, b, ca_ = b, a, cb_
        for u_, v_ in zip(ca_[:-1], ca_[1:]): towers[v_][2] = u_
        towers[a][2] = b; _hturn += 1
    _hlinks += 1
for i_ in sorted(HT):
    if i_ in _hjw: continue
    p_ = _htw[i_][1]; prev_ = -1; prev_q = None; prev_k = -1
    for k_ in _standing(i_):
        t_ = _tower_at(p_[k_])
        if prev_ >= 0 and np.linalg.norm(p_[k_] - prev_q) < 700:                   # (a gap of more is the line running out of reach and back)
            _join(prev_, t_)
            if k_ == prev_k + 1 and np.linalg.norm(p_[k_] - prev_q) > HT_GAP: _hgaps.append((prev_, t_))       # (the map's own gap: no node of the way between)
        prev_ = t_; prev_q = p_[k_]; prev_k = k_
_jn_stand = 0
for keep_ in _jspans:
    ts_ = [_tower_at(_jpos[k_]) for k_ in keep_]; _jn_stand += len(keep_) - 2
    for a_, b_ in zip(ts_[:-1], ts_[1:]): _join(a_, b_)
_hn_ht = len(towers)
print('high-tension lines: %d ways beside the track, %d followed on from their ends; %d towers, %d spans; ends: %d at a substation, %d loose %s'
      % (_n_beside, len(HT) - _n_beside, _hn_ht, _hlinks, sum(1 for e_ in HT_ENDS if e_[1] == 'substation'), sum(1 for e_ in HT_ENDS if e_[1] == 'loose'),
         [(round(float(locate(q_)[0][0]) / 1609.344, 1), round(float(locate(q_)[1][0]))) for i_, w_, q_ in HT_ENDS if w_ == 'loose']))
print('  junctions: %d short ways clear of the drawn yards, carried through on %d spans; of their %d supports %d stand; towers of a line left out: %d nearer than %d m to the next, %d set in the middle of one span; %d chains of towers turned round, %d rings not closed'
      % (len(_hjw), sum(len(k_) - 1 for k_ in _jspans), len(_jcan), _jn_stand, _hthin, HT_MIN_SPAN, _hmid, _hturn, _hring))

# ---- the power company's line on the Skokie Valley strip, and the catenary bridges it carried ----
# The Skokie Valley Route was laid out on one right of way with the Public Service Company of Northern Illinois (the
# company's "Cross Section of Skokie Valley Route": from the C&NW's line eastward a 12 ft 3 in P.S. Co. strip, the
# North Shore's 33 ft 6 in strip with its two tracks, a 19 ft P.S. Co. strip for the steel towers, 31 ft 6 in kept
# for two more tracks, and a 39 ft 1 in P.S. Co. strip for a second tower line). The towers in the 19 ft strip
# carried the far (east) end of catenary bridges, as the drawing and the company's photographs of 1926 show; the
# bridges between them stood on two masts of their own. Today's map still has a line on that strip: a tower about
# every 150 m (500 ft) standing 5 to 6 m east of the northbound track (today's 345 kV line), from the Skokie
# substation (22.5 mi) to South Upton Junction (39.1 mi); the company's numbers for the catenary structures (292 at
# Golf Road, 272 at Lake Avenue, 257 at Willow Road...) step about 150 m too, so those are taken as the 1926 towers,
# each set at the drawing's place: its centre 5.6 m east of our track (8 ft 9 in from the east track's centre to its
# near legs, a base about 19 ft square). The scene had left this line out as one standing on the old roadbed.
# Where the record stops, the line is ASSUMED to go on at the same rhythm along the catenary (Dempster Street to
# the Skokie substation, and South Upton Junction through Lake Bluff, North Chicago and Waukegan to just beyond
# Glen Flora Avenue, where the catenary ended), and from there on as a line of its own beside the track, on open
# ground east of it, to Milwaukee, except where a line of today's already runs beside the track. No tower
# stands on a road, a building, a track, a platform, a bridge or in water: each is moved along the line to the
# nearest clear spot, or left out and the wires carried on to the next.
import collections
TOWER_LAT, TOWER_HALF, TOWER_SPACING = 5.6, 2.9, 152.4
CAT_S1 = [s_ for s_, k_, n_ in stations if n_ == 'Glen Flora'][0] + 100.0 if not LINE else -1.0       # where the catenary ended: src/world.cpp takes the same place (none on a line that leaves the main line before it)
S_DEM = YELLOW_END - 10.0 if not LINE else 0.0             # where the towers on the strip begin: 40 m beyond the end of today's track at Dempster Street. (Until 29 December 2026 the station was placed here too, and this was its place; the station now stands where the photographs have it, 175 m north, and the towers are left as they were.)
_rt = np.stack([-tan_[:, 1], tan_[:, 0]], axis=1)          # to the right of the track at each station
def _frame(s):
    u = min(max(s / STEP, 0.0), len(line) - 1.001); k = int(u); f = u - k
    p = line[k] * (1 - f) + line[k + 1] * f; t = tan_[k] * (1 - f) + tan_[k + 1] * f; t = t / np.linalg.norm(t)
    return p, t, np.array([-t[1], t[0]])
def _s_lat(q):
    """a point's exact distance along our track and to the right of it"""
    s0_, d0_ = locate(np.array([q])); k0 = int(round(s0_[0] / STEP)); best = None
    for k in range(max(k0 - 3, 0), min(k0 + 4, len(line) - 1)):
        a, b = line[k], line[k + 1]; e = b - a; u = float(np.clip(np.dot(q - a, e) / np.dot(e, e), 0, 1)); c = a + e * u; dd = float(np.linalg.norm(q - c))
        if best is None or dd < best[0]: best = (dd, (k + u) * STEP, float(np.dot(q - c, np.array([-e[1], e[0]]) / np.linalg.norm(e))))
    return best[1], best[2]
# what a tower must keep clear of
_rp, _rh = [], []
for sec_, kind_, flags_, width_, p_ in roads:
    if kind_ == 4: continue                                   # waterways: the water test
    for a_, b_ in zip(p_[:-1], p_[1:]):
        n_ = max(1, int(np.linalg.norm(b_ - a_) / 2.0))
        for t_ in range(n_ + 1): _rp.append(a_ + (b_ - a_) * t_ / n_); _rh.append(width_ / 2)
_rtree = cKDTree(np.array(_rp)) if _rp else None; _rh = np.array(_rh)
_bc = np.array([b_[7].mean(0) for b_ in blds]); _br = np.array([np.linalg.norm(b_[7] - b_[7].mean(0), axis=1).max() for b_ in blds])
_btree = cKDTree(_bc)
_rail_bridges = [(a_, b_) for k_, a_, b_ in meta['spans'] if k_ == 'bridge']
_station_s = [s_ for s_, k_, n_ in stations if n_ not in STATION_REC]
_station_ab = [(e_[0] - 12.0, e_[1] + 12.0) for e_ in (station_extent(*st_) for st_ in stations if st_[2] in STATION_REC) if e_]      # a recorded station: its platforms as they lie, and 12 m beyond their ends
def _blocked(c, t, r, half, s, why=None, tower=None):
    """is a footprint of half-width `half` centred at c (sides along t and r) on anything it must keep clear of"""
    h = half + 1.0
    fp = np.array([c + t * a_ * h + r * b_ * h for a_ in (-1, 0, 1) for b_ in (-1, 0, 1)])
    if any(abs(s - ss_) < 80 for ss_ in _station_s) or any(a_ < s < b_ for a_, b_ in _station_ab): return 'platform'
    if any(a_ - 12 < s < b_ + 12 for a_, b_ in _rail_bridges): return 'railway bridge'
    if any(abs(s - o_[0]) < 30 for o_ in overs): return 'street bridge'
    if on_railway(fp, 1.0).any() or (tower_on_track(fp, s, tower, half) if tower is not None else on_other_track(fp).any()): return 'track'
    if _wet(fp).any(): return 'water'
    if _rtree is not None:
        for q_ in fp:
            for j_ in _rtree.query_ball_point(q_, 16.0):
                if np.linalg.norm(_rp[j_] - q_) < _rh[j_] + 1.0: return 'road'
    for j_ in _btree.query_ball_point(c, 40.0):
        poly = blds[j_][7]
        if np.linalg.norm(c - _bc[j_]) > _br[j_] + h * 1.5 + 2: continue
        if inside(poly, fp).any(): return 'building'
        loc = poly - c
        if ((np.abs(loc @ t) < h) & (np.abs(loc @ r) < h)).any(): return 'building'
    return None
def _place(s, lat, half, offsets, lats=None, tower=False, clear=()):
    """the nearest clear place to (s, lat), moving along the line (and out from it, if lats are given); tower: one of the
    power company's towers on the strip, which our own passing tracks pass behind; clear: stretches of the line to keep out of"""
    for ds in offsets:
        if any(a_ - half - 1.0 < s + ds < b_ + half + 1.0 for a_, b_ in clear): continue
        for la in (lats or (lat,)):
            p_, t_, r_ = _frame(s + ds); c = p_ + r_ * la
            if not _blocked(c, t_, r_, half, s + ds, tower=la if tower else None): return s + ds, la, c
    return None
_offs_rec = [0, 3, -3, 6, -6, 9, -9, 12, -12]
_offs_ass = [0] + [d_ * sg_ for d_ in range(4, 44, 4) for sg_ in (1, -1)]
# today's towers on the strip beside the east track, within the catenary's reach
_inner = []
for pf in (os.path.join(ROOT, 'build/power/lines.json'), os.path.join(ROOT, 'build/power/lines_north.json'), os.path.join(ROOT, 'build/power/lines_wis.json')):
    if not os.path.exists(pf): continue
    for w in json.load(open(pf))['elements']:
        if not any(v_ in (w['tags'].get('voltage') or '') for v_ in ('138000', '345000')) or len(w['geometry']) < 5: continue
        p = np.array([proj(g['lat'], g['lon']) for g in w['geometry']])
        if np.median(np.linalg.norm(np.diff(p, axis=0), axis=1)) < 100: continue          # a substation's bus work
        sl = np.array([_s_lat(q) for q in p])
        sel = (sl[:, 0] > S_DEM) & (sl[:, 0] < CAT_S1) & (np.abs(sl[:, 1]) < 20)
        if sel.sum() < 4 or not (2.0 < np.median(sl[sel, 1]) < 12.0): continue
        _inner += [float(v_) for v_ in sl[sel & (sl[:, 1] > -4) & (sl[:, 1] < 20), 0]]
_inner.sort(); _ded = []
for v_ in _inner:
    if not _ded or v_ - _ded[-1] > 40: _ded.append(v_)
_inner = _ded
_want = []                     # (s, assumed)
if _inner:
    v_ = _inner[0] - TOWER_SPACING
    while v_ > S_DEM + 40: _want.append((v_, True)); v_ -= TOWER_SPACING
    for i_, a_ in enumerate(_inner):
        _want.append((a_, False))
        if i_ + 1 < len(_inner):
            g_ = _inner[i_ + 1] - a_; n_ = int(round(g_ / TOWER_SPACING))
            for j_ in range(1, n_): _want.append((a_ + g_ * j_ / n_, True))
    v_ = _inner[-1] + TOWER_SPACING
    while v_ < CAT_S1 - 30: _want.append((v_, True)); v_ += TOWER_SPACING
_want.sort()
# (_blocked keeps every tower 80 m from a station's place, but most platforms reach 95 m back from it. A tower the record places there stays,
# the platform built round its legs; one whose place is ASSUMED goes to beyond the platform's end, or is left out, unless that leaves more than
# 320 m from tower to tower: there it stands on the platform as well. A first round finds those.)
_plats = [station_extent(s_, k_, n_) if n_ in STATION_REC else (s_ + _PLAT[k_][0], s_ + _PLAT[k_][1]) for s_, k_, n_ in stations if k_ in _PLAT]
_onplat = set(); _ps = []
for v_, ass_ in _want:
    pl_ = _place(v_, TOWER_LAT, TOWER_HALF, _offs_ass if ass_ else _offs_rec, tower=True, clear=_plats if ass_ else ())
    if pl_ is not None and not (_ps and pl_[0] - _ps[-1] < 60): _ps.append(pl_[0])
for a_, b_ in zip(_ps[:-1], _ps[1:]):
    if b_ - a_ > 320: _onplat |= {v_ for v_, ass_ in _want if ass_ and a_ < v_ < b_}
_why = collections.Counter(); prev = -1; prev_s = -1e9; n_rec = n_ass = 0
for v_, ass_ in _want:
    pl_ = _place(v_, TOWER_LAT, TOWER_HALF, _offs_ass if ass_ else _offs_rec, tower=True, clear=_plats if ass_ and v_ not in _onplat else ())
    if pl_ is None:
        p_, t_, r_ = _frame(v_); _why[_blocked(p_ + r_ * TOWER_LAT, t_, r_, TOWER_HALF, v_, tower=TOWER_LAT)] += 1; continue
    s1_, la_, c_ = pl_
    if prev >= 0 and s1_ - prev_s < 60: continue
    towers.append([float(c_[0]), float(c_[1]), -1, sec_of(s1_), 1 | (2 if ass_ else 0)])
    if prev >= 0 and s1_ - prev_s <= 420: towers[prev][2] = len(towers) - 1
    prev = len(towers) - 1; prev_s = s1_
    if ass_: n_ass += 1
    else: n_rec += 1
print('the power company\'s line on the catenary strip: %d towers where today\'s map has them, %d ASSUMED; left out (no clear spot within reach): %s' % (n_rec, n_ass, dict(_why)))
# (0.2.36) No line is drawn on from the catenary's end. The power company's line most likely ended at Waukegan, where it
# had opened its lakefront generating station in 1923, over the same stretch as the steel catenary; nothing records a
# line of towers beside the track north of there (0.2.34 drew an ASSUMED one to Milwaukee's edge, 251 towers).
# A short run of ASSUMED towers with nothing on either side (a crowded stretch where most places were blocked) is
# left out altogether: fewer than four in a row.
_pointed = {t_[2] for t_ in towers if t_[2] >= 0}; _drop = set()
for h_ in range(len(towers)):
    if h_ in _pointed: continue
    ch_ = [h_]
    while towers[ch_[-1]][2] >= 0 and len(ch_) <= len(towers): ch_.append(towers[ch_[-1]][2])
    if len(ch_) < 4 and all(towers[c_][4] & 2 for c_ in ch_): _drop.update(ch_)
if _drop:
    _map = {}; _kept = []
    for i_, t_ in enumerate(towers):
        if i_ not in _drop: _map[i_] = len(_kept); _kept.append(list(t_))
    for t_ in _kept: t_[2] = _map.get(t_[2], -1) if t_[2] >= 0 else -1
    towers = _kept
print('short runs of ASSUMED towers left out: %d towers' % len(_drop))
# ---- the lines beside the strip keep clear of it; the map's gaps beside the track filled (5, above) ----
_strip_xz = np.array([t_[:2] for t_ in towers if t_[4] & 1]); _strip_t = cKDTree(_strip_xz) if len(_strip_xz) else None
_hset = 0; _hfill = 0; _hnofill = 0
for k_ in range(_hn_ht):
    t_ = towers[k_]; q_ = np.array(t_[:2])
    if _strip_t is None or _strip_t.query(q_)[0] > 200.0 or _zone_dist(q_) <= HT_YARD_KEEP: continue
    s_, la_ = _s_lat(q_)
    if not (TOWER_LAT - HT_SIDE < la_ < TOWER_LAT + HT_SIDE): continue
    p_, tt_, r_ = _frame(s_); c_ = p_ + r_ * ((TOWER_LAT + HT_SIDE) if la_ >= TOWER_LAT else (TOWER_LAT - HT_SIDE))
    t_[0], t_[1] = float(c_[0]), float(c_[1]); _hset += 1
for a_, b_ in _hgaps:
    qa_, qb_ = np.array(towers[a_][:2]), np.array(towers[b_][:2]); d_ = float(np.linalg.norm(qb_ - qa_))
    if d_ <= HT_GAP or max(locate(np.array([qa_, qb_]))[1]) > 70.0 or min(_zone_dist(qa_), _zone_dist(qb_)) <= HT_YARD_KEEP: continue
    if towers[a_][2] != b_: a_, b_, qa_, qb_ = b_, a_, qb_, qa_
    if towers[a_][2] != b_: continue
    n_ = int(round(d_ / HT_SPAN)); last_ = a_
    for j_ in range(1, n_):
        c_ = qa_ + (qb_ - qa_) * j_ / n_; s_, la_ = _s_lat(c_); p_, tt_, r_ = _frame(s_)
        if _blocked(c_, tt_, r_, TOWER_HALF, s_): _hnofill += 1; continue
        towers.append([float(c_[0]), float(c_[1]), b_, sec_of(s_), 2]); towers[last_][2] = len(towers) - 1; last_ = len(towers) - 1; _hfill += 1
print('the lines beside the strip: %d towers set out to %.1f m from its tower line; the map\'s gaps beside the track: %d ASSUMED towers (%d places not clear)' % (_hset, HT_SIDE, _hfill, _hnofill))
# a line that goes on onto the catenary strip's towers (today it shares them) is carried to the nearest of them
_nstrip = 0
for i_, w_, q_ in HT_ENDS:
    if w_ != 'strip': continue
    a_ = min(range(len(towers)), key=lambda k_: (0 if not (towers[k_][4] & 1) else 1e9) + math.hypot(towers[k_][0] - q_[0], towers[k_][1] - q_[1]))
    b_ = min(range(len(towers)), key=lambda k_: (0 if (towers[k_][4] & 1) else 1e9) + math.hypot(towers[k_][0] - q_[0], towers[k_][1] - q_[1]))
    if towers[a_][4] & 1 or not (towers[b_][4] & 1): continue
    if math.hypot(towers[a_][0] - towers[b_][0], towers[a_][1] - towers[b_][1]) > 400: continue
    if towers[a_][2] < 0: towers[a_][2] = b_; _nstrip += 1
print('lines carried on to the strip\'s towers: %d' % _nstrip)
# ---- the power company's substations where the lines drawn here end or pass through (0.2.44) ----
# Today's map's substation outlines. Each is drawn as a fenced, gravelled switchyard on the rectangle that best fits its
# outline: lattice frames the lines come down to, transformers, switchgear, a small brick control house (world.cpp).
# That each stood in 1950 as the lines did is ASSUMED, and so is its equipment.
yards = []           # (sec, x, z, ux, uz, half length, half width, flags, outline)
# (`_yused`, the substations a line ends at or a node of the lines stands in, is made with the towers above: a junction's
# support that no longer stands as a tower still marks its yard)
for j_ in sorted(_yused):
    nm_, q_ = HT_SUBS[j_]
    c_ = q_.mean(0); s_, d_ = locate(c_)
    if d_[0] > HT_REACH: continue
    e_, n_, a0_, a1_, b0_, b1_ = obb(q_)
    hl_, hw_ = (a1_ - a0_) / 2, (b1_ - b0_) / 2
    if hl_ < 8 or hw_ < 6: continue
    m_ = e_ * (a0_ + a1_) / 2 + n_ * (b0_ + b1_) / 2
    yards.append((sec_of(s_[0]), float(m_[0]), float(m_[1]), float(e_[0]), float(e_[1]), float(min(hl_, 120)), float(min(hw_, 90)), 0, q_[:-1] if np.allclose(q_[0], q_[-1]) else q_))
print('substations drawn where the lines end or pass: %d %s' % (len(yards), [(nm_ or '-')[:28] for j_ in sorted(_yused) for nm_ in [HT_SUBS[j_][0]]]))
yards.sort(key=lambda y_: y_[:8])
# nothing else stands in a yard: no building, no tree
def _in_yard(q, m=3.0):
    """is each point inside a yard's outline, or within m of its fence"""
    q = np.asarray(q, float).reshape(-1, 2); hit = np.zeros(len(q), bool)
    for y_ in yards:
        o_ = y_[8]; lo_, hi_ = o_.min(0) - m, o_.max(0) + m
        k_ = np.where((q[:, 0] > lo_[0]) & (q[:, 0] < hi_[0]) & (q[:, 1] > lo_[1]) & (q[:, 1] < hi_[1]))[0]
        if not len(k_): continue
        h_ = inside(o_, q[k_])
        for a_, b_ in zip(o_, np.roll(o_, -1, axis=0)):                      # near the fence
            e_ = b_ - a_; l_ = float(e_ @ e_) or 1.0; u_ = np.clip(((q[k_] - a_) @ e_) / l_, 0, 1)
            h_ |= np.linalg.norm(q[k_] - (a_ + np.outer(u_, e_)), axis=1) < m
        hit[k_] |= h_
    return hit
if yards:
    _yb = _in_yard(np.array([b_[7].mean(0) for b_ in blds])); _yt = _in_yard(np.array([[t_[1], t_[2]] for t_ in trees]))
    blds = [b_ for b_, k_ in zip(blds, _yb) if not k_]; trees = [t_ for t_, k_ in zip(trees, _yt) if not k_]
    _ry = _in_yard(np.array([proj(float(r_[1]), float(r_[2])) for r_ in rows]))
    for i_, r_ in enumerate(rows):
        if r_[8] and _ry[i_]: rows[i_] = r_[:8] + (0, "dropped: in a substation's yard (today's map)", r_[10])
    print('kept out of the substations\' yards: %d buildings, %d trees' % (int(_yb.sum()), int(_yt.sum())))

# (29 December 2026) nor on the ground of a station placed from its record (data/stations_1950.json): its platforms, its house,
# its shelter, its lot of cars. The stations stand where the photographs have them now, some of them where the scene had set
# a building or a tree of today's map. Taken out after everything is placed, so that nothing else moves.
if STATION_REC:
    _fp50 = [(n_, f_) for n_, r_ in STATION_REC.items() for f_ in _S50.footprints(r_)]
    def _on_station(q):
        """is each point on a recorded station's ground"""
        q = np.asarray(q, float).reshape(-1, 2); hit = np.zeros(len(q), bool)
        s0_, d0_ = locate(q)
        for i_ in np.where(d0_ < 80)[0]:
            if not any(a_ - 10 < s0_[i_] < b_ + 10 for n_, (a_, b_, la_, lb_) in _fp50): continue
            s_, l_ = _s_lat(q[i_])
            hit[i_] = any(a_ < s_ < b_ and la_ < l_ < lb_ for n_, (a_, b_, la_, lb_) in _fp50)
        return hit
    _sb = np.zeros(len(blds), bool)
    if blds:
        s0_, d0_ = locate(np.array([b_[7].mean(0) for b_ in blds]))
        for i_ in np.where(d0_ < 150)[0]:                                    # (a building: any corner of it, or its middle)
            if any(a_ - 80 < s0_[i_] < b_ + 80 for n_, (a_, b_, la_, lb_) in _fp50): _sb[i_] = _on_station(np.vstack([blds[i_][7], blds[i_][7].mean(0)])).any()
    _st = _on_station(np.array([[t_[1], t_[2]] for t_ in trees])) if trees else np.zeros(0, bool)
    blds = [b_ for b_, k_ in zip(blds, _sb) if not k_]; trees = [t_ for t_, k_ in zip(trees, _st) if not k_]
    _sr = _on_station(np.array([proj(float(r_[1]), float(r_[2])) for r_ in rows])) if rows else np.zeros(0, bool)
    for i_ in np.where(_sr)[0]:
        r_ = rows[i_]
        if r_[8]: rows[i_] = r_[:8] + (0, "dropped: on a station's ground as the period photographs have it", r_[10])
    print('kept off the stations\' ground as the photographs have it: %d buildings, %d trees' % (int(_sb.sum()), int(_st.sum())))

# ---- the railway's substations ----
# Five automatic substations built for the Skokie Valley line in the winter of 1925-26 (company photographs, IRM; see
# docs/north_research.md, B4), all to one pattern: a small brick converter house beside the track, a fenced yard of
# transformers and a steel structure bringing down the 33 kV lines. Places from the captions (the road each stood
# at, and the side where stated); the exact spot on the lot is ASSUMED. Winthrop Harbor (1924), Kenosha and College
# Avenue are on record without a place: set beside the track by their stations, ASSUMED (flag 2).
SUB_REC = [('Lake Avenue', 42.0806, -87.7652, 1, 0), ('Kotz Road', 42.1310, -87.7898, 1, 0), ('Briergate', 42.1790, -87.8207, -1, 0),
           ('Old Mill Road', 42.2118, -87.8422, 1, 0), ('Laurel Avenue', 42.2593, -87.8616, 1, 0)]
SUB_ASS = [('Winthrop Harbor', 'Winthrop Harbor'), ('Kenosha', 'Kenosha'), ('College Avenue', 'College Avenue')]
subs = []          # (section, x, z, ux, uz, side, flags, name)
_tw_xz = np.array([t_[:2] for t_ in towers]) if towers else np.zeros((0, 2))
def _place_sub(name, s, side, flags, reach):
    for ds in [0] + [d_ * sg_ for d_ in range(6, reach, 6) for sg_ in (1, -1)]:
        p_, t_, r_ = _frame(s + ds)
        for la in ((15.0, 17.0, 19.0) if side > 0 else (-19.0, -21.0, -23.0)):
            c = p_ + r_ * (la if side > 0 else la + float(tracks[int((s + ds) / STEP), 3]))
            if len(_tw_xz) and np.linalg.norm(_tw_xz - c, axis=1).min() < 14: continue
            if _blocked(c, t_, r_, 7.5, s + ds): continue
            subs.append((sec_of(s + ds), float(c[0]), float(c[1]), float(t_[0]), float(t_[1]), side, flags, name)); return True
    print('substation %s: no clear spot within %d m' % (name, reach)); return False
for name, la_, lo_, side, fl_ in SUB_REC:
    if locate(np.array([proj(la_, lo_)]))[1][0] < 150: _place_sub(name, _s_lat(np.array(proj(la_, lo_)))[0], side, fl_, 90)
for name, st_ in SUB_ASS:
    ss_ = [s_ for s_, k_, n_ in stations if n_ == st_]
    if ss_: _place_sub(name, ss_[0] + 160.0, 1, 2, 300)
print('substations:', [(n_, round(_s_lat(np.array([x_, z_]))[0])) for sec_, x_, z_, ux_, uz_, sd_, fl_, n_ in subs])

# ---- the substations' own structures are not transmission towers; the yards as they stood about 1950 ----
# Today's map draws the taps, ties and bus connections of a substation as lines too, so the towers above include the
# pole frames, portals and transformers in and round each yard, and every one stood there as a 30 m tower.
# tools/power_yards.py sorts them out by a rule (its head has it), sets a low take-off gantry (flag 4) where a line ends
# at a yard, and takes the yards of data/power_yards_1950.json as that file has them for 1950: Skokie Substation 88 at
# Church Street (22.4 mi) not yet built, the Niles Center substation (18.9 mi) on its smaller plot. Done here, when every
# other list is made (buildings and trees were kept out of today's outlines above, the railway's substations set clear
# of the towers as they were), so that nothing else in the scene moves.
if not LINE or towers:
    import power_yards
    _tn, _yn = len(towers), len(yards)
    towers, yards, _ydone = power_yards.apply(towers, _hn_ht, yards, _htw, _hv, _hk, proj, locate, sec_of, ROOT)
    yards.sort(key=lambda y_: y_[:8])
    print('the substations\' own structures: %d towers were %d, %d of them take-off gantries; %d yards were %d' % (len(towers), _tn, sum(1 for t_ in towers if t_[4] & 4), len(yards), _yn))
    for d_ in _ydone:
        if d_['out'] or d_['gantries'] or not d_['present']: print('  %s: %s%d left out, %d gantries' % (d_['name'] or 'a yard', '' if d_['present'] else 'not there in 1950; ', len(d_['out']), len(d_['gantries'])))

# ---- the grounds of Loyola University and Mundelein College about 1950 (data/loyola_grounds_1950.json) ----
# Traced from the 1938-39 air photograph and period photographs (docs/DATA.md): the lawns, the athletic field with its
# cinder track, bleachers and floodlight poles, the walks and drives, the tennis courts, the seawall and its beach, the
# trees, and the buildings of 1950 that today's map lacks (the Northland Apartments, Philomena Hall, two coach houses).
# Laid over the scene once everything else is placed, so nothing else moves: within the grounds the trees and parking
# lots the scene placed are taken out and the traced trees stand instead; the stand-ins and later buildings the file
# names are dropped, and their parking lots with them; the grounds' areas are put at the end of the list.
# Road kinds 7 and up are the grounds' own (src/scene.h): a walk, a drive, paving cut to the ground's triangles, the
# bleachers, a floodlight pole, a fence (or a tennis net), the seawall; the beach is paving of sand.
_LG = json.load(open(os.path.join(ROOT, 'data/loyola_grounds_1950.json')))
ROAD_TRACK, ROAD_WALK, ROAD_DRIVE, ROAD_PAVED, ROAD_BLEACHERS, ROAD_POLE, ROAD_FENCE, ROAD_SEAWALL = 6, 7, 8, 9, 10, 11, 12, 13
def _lgxz(pts): return np.array([proj(a_, b_) for a_, b_ in pts], float).reshape(-1, 2)
_lg_man = _lgxz(_LG['managed']['poly'])
def _lg_in(q):
    q = np.asarray(q, float).reshape(-1, 2); lo_, hi_ = _lg_man.min(0), _lg_man.max(0); out = np.zeros(len(q), bool)
    m_ = (q[:, 0] >= lo_[0]) & (q[:, 0] <= hi_[0]) & (q[:, 1] >= lo_[1]) & (q[:, 1] <= hi_[1])
    if m_.any(): out[m_] = inside(_lg_man, q[m_])
    return out
# the buildings it drops, by the table's id; in the scene's list (which carries no ids) by seed and place
_lg_why = {int(i_): d_['why'] for d_ in _LG['drop'] for i_ in d_['ids']}
_lg_gone = {}
for i_, r_ in enumerate(rows):
    if int(r_[0]) in _lg_why and r_[8]:
        rows[i_] = r_[:8] + (0, 'dropped: %s (the grounds of 1950, data/loyola_grounds_1950.json)' % _lg_why[int(r_[0])], r_[10])
        id_ = int(r_[0]); sd_ = zlib.crc32((('recon %d' % (-id_ - 1)) if id_ < 0 else str(id_)).encode()) & 0xffff
        _lg_gone.setdefault(sd_, []).append(np.array(proj(float(r_[1]), float(r_[2]))))
_lg_dropped = [b_ for b_ in blds if b_[6] in _lg_gone and any(np.linalg.norm(b_[7].mean(0) - q_) < 8.0 for q_ in _lg_gone[b_[6]])]
blds = [b_ for b_ in blds if not (b_[6] in _lg_gone and any(np.linalg.norm(b_[7].mean(0) - q_) < 8.0 for q_ in _lg_gone[b_[6]]))]
# the buildings it adds: a generic building of the type, storeys and wall named, its seed picked so that its colours are
# the ones the photographs show (src/buildings.cpp takes the brick, render and roof from the seed)
def _h2(a_, b_):
    h_ = (a_ * 374761393 + b_ * 668265263) & 0xffffffff; h_ = ((h_ ^ (h_ >> 13)) * 1274126177) & 0xffffffff
    return ((h_ ^ (h_ >> 16)) & 0xffffff) / 16777215.0
_LG_WALL = {'buff': 3, 'dark red': 1, 'white stone': 0}; _LG_ROOF = {'red tile': 3, 'green tile': 2}
def _lg_seed(b_):
    s_ = zlib.crc32(('grounds 1950 %s' % b_['name']).encode()) & 0xffff
    for k_ in range(65536):
        sd_ = (s_ + k_) & 0xffff; ok_ = True
        if b_['colour'] in _LG_WALL: ok_ &= int(_h2(sd_, 1) * (2 if b_['material'] == 'stucco' else 6) * 0.999) == _LG_WALL[b_['colour']]
        if b_.get('roof') == 'hip': ok_ &= _h2(sd_, 9) < 0.6
        if b_.get('roof_colour') in _LG_ROOF: ok_ &= int(_h2(sd_, 6) * 5 * 0.999) == _LG_ROOF[b_['roof_colour']]
        if ok_: return sd_
    return s_
_lg_new = []
for k_, b_ in enumerate(_LG['buildings']):
    p = _lgxz(b_['poly']); c = p.mean(0); s_ = float(locate(c)[0][0]); lat, lon = unproj(c[0], c[1])
    typ = {'apartment': APARTMENT, 'flat': FLAT, 'house': HOUSE}[b_['type']]; mat_ = {'brick': 0, 'frame': 1, 'stucco': 2}[b_['material']]
    inv_ = bool(b_.get('invented'))
    tag = SRC.AIR | SRC.OUTLINE_AIR | (SRC.INVENTED if inv_ else SRC.WRITTEN | SRC.PHOTOS)
    rows.append((-(97000 + k_), '%.6f' % lat, '%.6f' % lon, '', '', TYPE_NAMES[typ], b_['levels'], int(poly_area(p)), b_['confidence'],
                 b_['note'].split(' [')[0] if inv_ else 'kept: %s, outline traced from the 1938 air photograph (data/loyola_grounds_1950.json)' % b_['name'], SRC.text(tag)))
    blds.append((sec_of(s_), typ, b_['levels'], mat_, b_['confidence'], 1951 if inv_ else 1938, _lg_seed(b_), p, tag)); _lg_new.append(p)
blds.sort(key=lambda b_: b_[0])
# trees: those the scene placed within the grounds go; the traced ones stand, clear of every building and landmark
_n0t = len(trees)
if trees:
    _tin = _lg_in(np.array([[t_[1], t_[2]] for t_ in trees])); trees = [t_ for t_, k_ in zip(trees, _tin) if not k_]
_n1t = len(trees)
_lrng = np.random.default_rng(19500606)              # the grounds' own: the scene's stream of numbers is not drawn on
_lg_trees = [(np.array(proj(*t_['at'])), float(t_['height_m'])) for t_ in _LG['trees']]
for g_ in _LG['groves']:
    q_ = _lgxz(g_['poly']); lo_, hi_ = q_.min(0), q_.max(0); sp_ = float(g_['spacing_m'])
    for gx_ in np.arange(lo_[0] + sp_ / 2, hi_[0], sp_):
        for gz_ in np.arange(lo_[1] + sp_ / 2, hi_[1], sp_):
            t_ = np.array([gx_, gz_]) + _lrng.uniform(-0.3, 0.3, 2) * sp_
            if inside(q_, t_)[0]: _lg_trees.append((t_, float(_lrng.uniform(*g_['height_m']))))
_lg_fp = [b_[7] for b_ in blds if np.linalg.norm(b_[7].mean(0) - _lg_man.mean(0)) < 600]
def _lg_clear(t_):
    if in_grounds(t_)[0]: return False
    if ((_LMB[:, 0] - 2 < t_[0]) & (_LMB[:, 2] + 2 > t_[0]) & (_LMB[:, 1] - 2 < t_[1]) & (_LMB[:, 3] + 2 > t_[1])).any(): return False
    return not any(inside(p_, t_)[0] or np.min(np.linalg.norm(p_ - t_, axis=1)) < 2.5 for p_ in _lg_fp)
_nlt = 0
for k_, (t_, h_) in enumerate(_lg_trees):
    if not _lg_clear(t_): continue
    trees.append((sec_of(float(locate(t_)[0][0])), float(t_[0]), float(t_[1]), int(h_ * 2), zlib.crc32(('grounds tree %d' % k_).encode()) & 0xff)); _nlt += 1
trees.sort()
# parking lots: none within the grounds (they stood beside today's buildings), nor beside a building dropped here
_n0l = len(lots)
def _lg_lot_ok(l_):
    c_ = np.array([l_[1], l_[2]])
    if _lg_in(c_)[0]: return False
    return not any(np.all(c_ > b_[7].min(0) - 25.0) and np.all(c_ < b_[7].max(0) + 25.0) for b_ in _lg_dropped)
lots = [l_ for l_ in lots if _lg_lot_ok(l_)]
# the areas: first in the list wins where they overlap (src/world.cpp area_at), so the fields come before the lawn
_LG_KIND = {'lawn': 1, 'field': 4}
for a_ in _LG['areas']: areas.append((_LG_KIND[a_['kind']], _lgxz(a_['poly'])))
# walks, drives and the track, in pieces of 100 m at most
def _lg_pieces(p_, most=100.0):
    q_ = [p_[0]]
    for a_, b_ in zip(p_[:-1], p_[1:]):                                   # no step longer than 20 m, so a piece can end anywhere
        n_ = max(1, int(math.ceil(float(np.linalg.norm(b_ - a_)) / 20.0)))
        q_ += [a_ + (b_ - a_) * j_ / n_ for j_ in range(1, n_ + 1)]
    out_, k0_, run_ = [], 0, 0.0
    for k_ in range(1, len(q_)):                                          # (each piece overlaps the next by a step, so that
        run_ += float(np.linalg.norm(q_[k_] - q_[k_ - 1]))                # no wedge opens where two strips meet at an angle)
        if run_ >= most and k_ < len(q_) - 1: out_.append(np.array(q_[max(k0_ - 1, 0):k_ + 2])); k0_, run_ = k_, 0.0
    out_.append(np.array(q_[max(k0_ - 1, 0):]))
    return [o_ for o_ in out_ if len(o_) > 1]
def _lg_road(kind_, flags_, width_, p_, at_=None):
    p_ = np.asarray(p_, float).reshape(-1, 2)
    roads.append((sec_of(float(locate(p_.mean(0) if at_ is None else np.asarray(at_, float))[0][0])), kind_, flags_, float(width_), p_))
_nlr = len(roads)
for w_ in _LG['walks']:
    for q_ in _lg_pieces(_lgxz(w_['line'])): _lg_road(ROAD_WALK, 0, w_['width_m'], q_)
for w_ in _LG['drives']:
    for q_ in _lg_pieces(_lgxz(w_['line'])): _lg_road(ROAD_DRIVE, 0, w_['width_m'], q_)
_tk = _LG['track']; _tc = np.array(proj(*_tk['centre'])); _tu = np.array(_tk['axis'], float) / np.linalg.norm(_tk['axis']); _tn = np.array([_tu[1], -_tu[0]])
def _lg_stadium(off_, n_=24):
    r_ = _tk['half_width_m'] + off_; ls_ = _tk['half_length_m'] - _tk['half_width_m']; out_ = []
    for e_ in (1, -1):
        for j_ in range(n_ + 1):
            a_ = math.pi * j_ / n_; out_.append(_tc + _tu * ls_ * e_ + (_tn * math.cos(a_) + _tu * math.sin(a_)) * e_ * r_)
    return np.array(out_)
_ring = _lg_stadium(0.0); _ring = np.vstack([_ring[-1:], _ring, _ring[:2]])          # closed, a point over at either end
for j_ in range(1, len(_ring) - 2, 10): _lg_road(ROAD_TRACK, 0, _tk['width_m'], _ring[j_ - 1:min(j_ + 12, len(_ring))])
# paving: each polygon in triangles cut to the wide grid's own triangles (25 m squares halved corner to corner, as
# src/world.cpp lays the ground), so that each piece lies in the plane of the ground beneath it
_gm = _re.search(r'(-?\d+\.\d+), (-?\d+\.\d+), (\d+\.\d+), \d+, \d+, -?\d+\.\d+, grid', open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read())
_GX0, _GZ0, _GS = float(_gm.group(1)), float(_gm.group(2)), float(_gm.group(3))
def _clip(poly_, nx_, nz_, c_):
    """the part of a convex polygon where nx*x + nz*z <= c"""
    out_ = []
    for a_, b_ in zip(poly_, poly_[1:] + poly_[:1]):
        da_, db_ = nx_ * a_[0] + nz_ * a_[1] - c_, nx_ * b_[0] + nz_ * b_[1] - c_
        if da_ <= 0: out_.append(a_)
        if (da_ < 0) != (db_ < 0) and abs(da_ - db_) > 1e-12: t_ = da_ / (da_ - db_); out_.append((a_[0] + (b_[0] - a_[0]) * t_, a_[1] + (b_[1] - a_[1]) * t_))
    return out_
def _grid_tris(poly_):
    """a simple polygon cut into triangles that each lie within one of the grid's triangles"""
    p_ = np.asarray(poly_, float); out_ = []
    for ia_, ib_, ic_ in _ears(p_):
        t_ = [tuple(p_[ia_]), tuple(p_[ib_]), tuple(p_[ic_])]; tx_ = [v_[0] for v_ in t_]; tz_ = [v_[1] for v_ in t_]
        for i_ in range(int(math.floor((min(tx_) - _GX0) / _GS)), int(math.floor((max(tx_) - _GX0) / _GS)) + 1):
            for j_ in range(int(math.floor((min(tz_) - _GZ0) / _GS)), int(math.floor((max(tz_) - _GZ0) / _GS)) + 1):
                x0_, z0_ = _GX0 + i_ * _GS, _GZ0 + j_ * _GS
                cell_ = _clip(_clip(_clip(_clip(t_, -1, 0, -x0_), 1, 0, x0_ + _GS), 0, -1, -z0_), 0, 1, z0_ + _GS)
                for half_ in (_clip(cell_, -1, 1, z0_ - x0_), _clip(cell_, 1, -1, x0_ - z0_)):      # either side of the diagonal (x - x0 = z - z0)
                    if len(half_) < 3: continue
                    h_ = np.array(half_)
                    if poly_area_(h_) < 0.01: continue
                    for k_ in range(1, len(half_) - 1): out_.append((half_[0], half_[k_], half_[k_ + 1]))
    return out_
def _lg_paved(tris_, flags_, lift_):
    by_ = {}
    for t_ in tris_: by_.setdefault(sec_of(float(locate(np.mean(np.array(t_), axis=0))[0][0])), []).append(t_)
    for sc_, ts_ in by_.items(): roads.append((sc_, ROAD_PAVED, flags_, lift_, np.array([v_ for t_ in ts_ for v_ in t_], float)))
_LG_SURF = {'concrete': 0, 'court': 1, 'sand': 3, 'roadway': 16}
for pv_ in _LG['paved']: _lg_paved(_grid_tris(_lgxz(pv_['poly'])), _LG_SURF[pv_['surface']], 4.0 if pv_['surface'] == 'sand' else 5.0)      # (the lift in cm)
# the paving of the two-level streets' lower roadways, beneath the upper ones (off_upper, above)
for q_, w_ in _FLOORS:
    d_ = np.diff(q_, axis=0); d_ = d_ / np.maximum(np.linalg.norm(d_, axis=1), 1e-6)[:, None]; n_ = np.vstack([d_[:1], (d_[:-1] + d_[1:]), d_[-1:]]); n_ = n_ / np.maximum(np.linalg.norm(n_, axis=1), 0.3)[:, None]
    n_ = np.column_stack([-n_[:, 1], n_[:, 0]]) * w_ / 2
    _lg_paved([t_ for i_ in range(len(q_) - 1) for t_ in _grid_tris([q_[i_] - n_[i_], q_[i_ + 1] - n_[i_ + 1], q_[i_ + 1] + n_[i_ + 1], q_[i_] + n_[i_]])], _LG_SURF['roadway'], 5.0)
# and what is paved about a landmark, where its record gives it ("paved": metres east and south of its middle)
for b_ in _lm.load(ROOT):
    for pv_ in b_.get('paved') or []: _lg_paved(_grid_tris(np.array(proj(b_['lat'], b_['lon'])) + np.array(pv_['poly_m'], float)), _LG_SURF[pv_['surface']], 5.0)
# the tennis courts' lines (doubles courts side by side across the enclosure, their long sides north and south) and nets
def _rect(c_, u_, v_, hu_, hv_): return [c_ - u_ * hu_ - v_ * hv_, c_ + u_ * hu_ - v_ * hv_, c_ + u_ * hu_ + v_ * hv_, c_ - u_ * hu_ + v_ * hv_]
_lines = []
for f_ in _LG['fixtures']:
    if f_['kind'] != 'court_fence': continue
    q_ = _lgxz(f_['poly']); lo_, hi_ = q_.min(0), q_.max(0); ncrt_ = int(f_.get('courts', 4)); bay_ = (hi_[0] - lo_[0]) / ncrt_; zc_ = (lo_[1] + hi_[1]) / 2
    u_, v_ = np.array([1.0, 0.0]), np.array([0.0, 1.0]); LW = 0.06
    for k_ in range(ncrt_):
        cx_ = lo_[0] + bay_ * (k_ + 0.5); C_ = np.array([cx_, zc_])
        for du_ in (-5.485, -4.115, 4.115, 5.485): _lines.append(_rect(C_ + u_ * du_, u_, v_, LW, 11.885))        # side lines, doubles and singles
        for dv_ in (-11.885, 11.885): _lines.append(_rect(C_ + v_ * dv_, u_, v_, 5.485, LW))                      # base lines
        for dv_ in (-6.40, 6.40): _lines.append(_rect(C_ + v_ * dv_, u_, v_, 4.115, LW))                            # service lines
        _lines.append(_rect(C_, u_, v_, LW, 6.40))                                                                    # the centre service line
        _lg_road(ROAD_FENCE, 2, 1.0, np.array([C_ - u_ * 6.4, C_ + u_ * 6.4]))                                    # the net
_lg_paved([t_ for r_ in _lines for t_ in _grid_tris([tuple(v_) for v_ in r_])], 2, 9.0)
for f_ in _LG['fixtures']:
    if f_['kind'] == 'bleachers': _lg_road(ROAD_BLEACHERS, int(f_['rows']), f_['depth_m'], _lgxz(f_['front']))
    elif f_['kind'] == 'floodlight': _lg_road(ROAD_POLE, 0, f_['height_m'], np.vstack([_lgxz([f_['at']]), _tc[None, :]]), _lgxz([f_['at']])[0])      # turned to the field
    elif f_['kind'] == 'court_fence': q_ = _lgxz(f_['poly']); _lg_road(ROAD_FENCE, 1, f_['height_m'], np.vstack([q_, q_[:1]]))
    elif f_['kind'] == 'seawall':
        for q_ in _lg_pieces(_lgxz(f_['line'])): _lg_road(ROAD_SEAWALL, 0, 0.6, q_)
roads.sort(key=lambda r_: r_[0])
print('the grounds of 1950 at Loyola and Mundelein: %d buildings dropped (%d rows), %d added; trees %d within the grounds taken out, %d traced; '
      'parking lots taken out %d; areas %d; walks, drives, paving and fixtures %d pieces' % (
      len(_lg_dropped), sum(1 for r_ in rows if 'the grounds of 1950' in str(r_[9])), len(_lg_new), _n0t - _n1t, _nlt, _n0l - len(lots), len(_LG['areas']), len(roads) - _nlr))

# ---- Milwaukee: the right-of-way from 5th Street to 6th Street ----
# The two blocks between Greenfield Avenue and Scott Street, South 5th and South 6th Streets, as the county's air photographs
# of 1951 and 1956 show them (docs/DATA.md). Today's map has the old right-of-way as a street (South Baraga Street, laid
# on it after the line closed in 1963), 5th Street bent into it and gone between Madison and Scott Streets, a slip road off
# Scott Street, and 6th Street as two carriageways. In 1951: 5th and 6th Streets straight, Madison and Scott Streets
# across them, the two tracks leaving 5th Street's roadway over its west kerb north of Madison Street, an alley across the
# tracks midway, and the tracks coming into 6th Street's roadway over the south-east corner of Scott Street.
# Done here, after everything else is placed, and only inside the box below: the streets, one intersection, 5th Street's
# traffic, and the buildings, trees and parking that stand on the track as it now lies or on the streets put back.
# ASSUMED: 5th Street north of Madison Street paved in brick like the part the track lies in (flag 8) and as wide;
# ESTIMATED from the photographs: Scott Street 13 m between kerbs east of 6th Street.
if MKE_FIX:
    _zx0, _zx1, _zz0, _zz1 = -20300.0, -20130.0, -111080.0, -110790.0           # the two blocks (x east, z south)
    def _in_zone(q): q = np.asarray(q, float).reshape(-1, 2); return (q[:, 0] > _zx0) & (q[:, 0] < _zx1) & (q[:, 1] > _zz0) & (q[:, 1] < _zz1)
    _ka, _kb = max(_plk - 20, 0), min(_plk + len(_plq) + 20, len(LINE_TRUE) - 1)
    _tl = np.vstack([LINE_TRUE[i_] + (LINE_TRUE[i_ + 1] - LINE_TRUE[i_]) * np.linspace(0, 1, 10, endpoint=False)[:, None] for i_ in range(_ka, _kb)])
    _tt = np.gradient(_tl, axis=0); _tt /= np.linalg.norm(_tt, axis=1)[:, None]; _tlt = cKDTree(_tl)
    def _lat_true(q):                                                           # metres to the right of our track as it lies now (the other track is 3.96 m to its left)
        q = np.asarray(q, float).reshape(-1, 2); d_, k_ = _tlt.query(q)
        return ((q - _tl[k_]) * np.stack([-_tt[k_, 1], _tt[k_, 0]], axis=1)).sum(1)
    def _s_true(q): return (_ka + _tlt.query(np.asarray(q, float).reshape(-1, 2))[1] / 10.0) * STEP
    def _on_track(q, margin): l_ = _lat_true(q); return (l_ > -3.96 - margin) & (l_ < margin)
    def _near_poly(q, p, reach):                                                # within reach of a street's middle line
        q = np.asarray(q, float).reshape(-1, 2); out = np.zeros(len(q), bool)
        for a_, b_ in zip(p[:-1], p[1:]):
            d_ = b_ - a_; t_ = np.clip(((q - a_) @ d_) / max(float(d_ @ d_), 1e-9), 0, 1)
            out |= np.linalg.norm(q - (a_ + t_[:, None] * d_), axis=1) < reach
        return out
    # the streets
    def _whole_in(p, x0, x1, z0, z1): return bool(((p[:, 0] > x0) & (p[:, 0] < x1) & (p[:, 1] > z0) & (p[:, 1] < z1)).all())
    def _has(p, *pts): return all(np.linalg.norm(p - np.array(q_), axis=1).min() < 1.0 for q_ in pts)
    _gone = []; _kept = []
    for r in roads:
        p = np.asarray(r[4], float)
        if r[1] <= 3 and ((_whole_in(p, -20280.0, -20148.0, -111062.0, -110838.0) and not (np.abs(p[:, 1] + 110898.0) < 4.0).all())      # between the two streets: Baraga Street, the slip road, 6th Street's pieces, Scott Street's joined piece (not Madison Street)
                          or _has(p, (-20178.5, -110897.0), (-20154.7, -110788.6))):                                                  # 5th Street where it bends into Baraga Street
            _gone.append(r); continue
        if r[1] <= 3 and len(p) == 2 and _has(p, (-20271.7, -111092.3), (-20271.3, -111059.8)): r = (r[0], r[1], r[2] | 4, r[3], p)      # 6th Street north of the curve: now wholly in the street the track lies in
        if r[1] <= 3 and np.linalg.norm(p[0] - np.array([-20149.1, -111015.6])) < 1.0 and p[-1, 1] < -111060:                            # 5th Street north of Scott Street: straight on from the south, not bent towards Polcyn Street
            p = p.copy(); m_ = p[:, 1] > -111040.0; p[m_, 0] = -20154.6; r = (r[0], r[1], r[2], r[3], p)
        _kept.append(r)
    _new = [(2, 4, 11.0, [(-20154.6, -110788.6), (-20154.6, -110867.3)]),                                        # 5th Street, Greenfield Avenue to where the tracks begin to leave it: drawn with the track
            (2, 8, 14.6, [(-20156.58, -110867.3), (-20156.58, -110903.3), (-20156.58, -110930.0), (-20154.6, -111015.6)]),      # 5th Street on to Scott Street (brick, ASSUMED): its middle line where the roadway's is south of Madison Street
            (3, 0, 13.0, [(-20274.58, -111012.5), (-20246.0, -111012.5), (-20160.0, -111013.0), (-20149.1, -111015.6)]),      # Scott Street, 6th to 5th
            (0, 0, 15.6, [(-20274.58, -111064.0), (-20274.58, -110992.0), (-20272.0, -110905.0), (-20271.5, -110897.9), (-20271.5, -110888.7), (-20271.3, -110840.4)])]      # 6th Street south of the curve, one roadway, to Greenfield Avenue's side
    for kind_, fl_, w_, q_ in _new:
        q_ = np.array(q_, float); cur = [q_[0]]; run = 0.0
        for a_, b_ in zip(q_[:-1], q_[1:]):
            n_ = max(1, int(np.ceil(np.linalg.norm(b_ - a_) / 60.0)))
            for i_ in range(1, n_ + 1):
                c_ = a_ + (b_ - a_) * i_ / n_; run += np.linalg.norm(c_ - cur[-1]); cur.append(c_)
                if run > 110: pc = np.array(cur); _kept.append((sec_of(float(_s_true(pc.mean(0))[0])), kind_, fl_, w_, pc)); cur = [c_]; run = 0.0
        if len(cur) > 1: pc = np.array(cur); _kept.append((sec_of(float(_s_true(pc.mean(0))[0])), kind_, fl_, w_, pc))
    _nr0 = len(roads); roads = sorted(_kept, key=lambda r: r[0])
    # the intersection of Madison Street and the street today's map has on the right-of-way: it is 5th Street's with Madison Street
    _nj = 0
    for i_, j_ in enumerate(junctions):
        if abs(j_[1] + 20178.5) < 1.0 and abs(j_[2] + 110897.0) < 1.0:
            junctions[i_] = (j_[0], -20156.6, -110898.8, 0.0, -1.0, -1.0, 0.0, 7.3, 4.5, 1, 0, 1); _nj += 1
    # 5th Street's traffic: straight on to Scott Street (it ran up the right-of-way)
    _np = 0
    for i_, pth in enumerate(paths):
        if abs(pth[0][0] + 20178.5) > 1.5 or abs(pth[0][1] + 110897.0) > 1.5: continue
        k_ = next((k_ for k_, a_ in enumerate(pth) if abs(a_[0] + 20154.7) < 1.0 and abs(a_[1] + 110788.6) < 1.0), None)
        if k_ is None: continue
        _olen = sum(math.hypot(pth[j_ + 1][0] - pth[j_][0], pth[j_ + 1][1] - pth[j_][1]) for j_ in range(k_))
        ctl_ = np.array([(-20154.6, -111013.0), (-20156.58, -110930.0), (-20156.58, -110867.3), (-20154.9, -110840.0), (-20154.7, -110788.6)])
        cc_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(ctl_, axis=0), axis=1))]); tq_ = np.linspace(0, cc_[-1], int(round(cc_[-1] / 8.4)) + 1)
        head_ = [(float(np.interp(t_, cc_, ctl_[:, 0])), float(np.interp(t_, cc_, ctl_[:, 1])), 0) for t_ in tq_[:-1]]
        paths[i_] = head_ + list(pth[k_:])
        tctl = sorted((t_[0], t_[1] + (cc_[-1] - _olen), t_[2], t_[3], t_[4]) if t_[0] == i_ else t_ for t_ in tctl); _np += 1
    # what stands in the way: on the tracks as they now lie (5 m clear of a building, 4 m of a tree), on the streets put back
    # and the alley, and the trees planted along the streets that are gone
    # (a building: clear of the walks of 5th and Scott Streets, 2.7 m beyond the kerb; 6th Street was always there, and what
    # fronts it stays. A tree: out of the roadways; those behind the kerbs stay.)
    _alley = np.array([(-20264.0, -110955.5), (-20164.0, -110955.5)])
    _sts_b = [(np.array(q_, float), w_ / 2 + 2.7) for kind_, fl_, w_, q_ in _new[1:3]] + [(_alley, 2.8)]
    _sts_t = [(np.array(q_, float), w_ / 2 + 0.3) for kind_, fl_, w_, q_ in _new[1:]] + [(_alley, 2.5)]
    def _in_way(q, margin, tree=False):
        q = np.asarray(q, float).reshape(-1, 2); out = _on_track(q, margin)
        for p_, h_ in (_sts_t if tree else _sts_b): out |= _near_poly(q, p_, h_)
        return out & _in_zone(q)
    _bdrop = set()
    for i_, b in enumerate(blds):
        p = np.asarray(b[7], float)
        if not _in_zone(p.mean(0))[0]: continue
        e_ = np.vstack([p, (p + np.roll(p, -1, axis=0)) / 2, p.mean(0)[None]])
        if _in_way(e_, 5.0).any(): _bdrop.add(i_)
    if _bdrop:
        _rll = np.array([[float(r_[1]), float(r_[2])] for r_ in rows]); _rt = cKDTree(_rll)
        for i_ in _bdrop:
            c_ = np.asarray(blds[i_][7], float).mean(0); d_, k_ = _rt.query(np.array(unproj(*c_)), k=4)
            for dd_, kk_ in zip(np.atleast_1d(d_), np.atleast_1d(k_)):
                if dd_ < 3e-5 and rows[kk_][8]:
                    rows[kk_] = rows[kk_][:8] + (0, 'dropped: stood on the North Shore Line\'s right-of-way between South 5th and South 6th Streets, Milwaukee, or on a street of 1951 there (was: %s)' % rows[kk_][9], rows[kk_][10]); break
        blds = [b for i_, b in enumerate(blds) if i_ not in _bdrop]
    _nt0 = len(trees); _tq = np.array([(t_[1], t_[2]) for t_ in trees]) if trees else np.zeros((0, 2))
    _tdrop = _in_way(_tq, 4.0, True)
    for r in _gone:
        p = np.asarray(r[4], float)
        if r[1] >= 2 and not (np.abs(p[:, 0] + 20271.6).max() < 1.5): _tdrop |= _near_poly(_tq, p, r[3] / 2 + 1.5) & _in_zone(_tq) & ~((_tq[:, 1] > -110842.0) & (np.abs(_tq[:, 0] + 20154.6) < 9.0))      # (not 6th Street's own rows, nor 5th Street's south of the bend)
    trees = [t_ for t_, k_ in zip(trees, _tdrop) if not k_]
    _nl0 = len(lots); lots = [l_ for l_ in lots if not _in_way(np.array([[l_[1], l_[2]]]), 6.0)[0]]
    print('Milwaukee, 5th Street to 6th Street as in 1951: %d street pieces taken out, %d put in; %d intersection moved; %d traffic path straightened; %d buildings, %d trees and %d parking lots off the tracks and the streets' % (
        len(_gone), len(roads) - (_nr0 - len(_gone)), _nj, _np, len(_bdrop), _nt0 - len(trees), _nl0 - len(lots)))
    line = LINE_TRUE              # (the route map is drawn from the line as it lies)

# ---- nothing in the water (the owner, 31 December 2026: "building in water of canal on left heading south across viaduct in milwaukee"): trees, lots, and buildings with more than half their ground in it ----
# (Buildings by the traced water of the districts are held to a seventh, above. Many a warehouse of Chicago's stood on the dock wall itself, and the outlines there are good to a few metres.)
_waters = Waters(); _nw = len(trees), len(lots), len(blds)
if trees: _wt = _waters.has(np.array([[t_[1], t_[2]] for t_ in trees])); trees = [t_ for t_, k_ in zip(trees, _wt) if not k_]
lots = [l_ for l_ in lots if _waters.has(_lot_grid(l_)).mean() <= 0.05]
# (and no lot lies on another: two pavings at one height flicker. The owner, 31 December 2026, of Dempster Street's, which was laid twice in src/sim.cpp: "z fighting". The smaller goes)
_lots_by = sorted(lots, key=lambda l_: -l_[5] * l_[6]); _lkeep = []; _lgone = []
for l_ in _lots_by:
    g_ = _lot_grid(l_)
    for k_ in _lkeep:
        if math.hypot(k_[1] - l_[1], k_[2] - l_[2]) > math.hypot(k_[5], k_[6]) + math.hypot(l_[5], l_[6]): continue
        q_ = g_ - np.array([k_[1], k_[2]]); on_ = (np.abs(q_ @ np.array([k_[3], k_[4]])) < k_[5] - 0.2) & (np.abs(q_ @ np.array([-k_[4], k_[3]])) < k_[6] - 0.2)
        if on_.mean() > 0.08: _lgone.append(l_); break
    else: _lkeep.append(l_)
lots = sorted(_lkeep); print('parking lots left out that lay on another: %d, at %s' % (len(_lgone), [(round(l_[1]), round(l_[2])) for l_ in _lgone][:12]))
_wc = _waters.has(np.array([np.asarray(b_[7], float).mean(0) for b_ in blds])) if blds else []; _wg = []
_bridged = cKDTree(np.vstack([_dense(r_[4]) for r_ in roads if r_[2] & 1 and r_[1] <= 3 and len(r_[4]) >= 2] or [np.zeros((1, 2))]))      # (the bridge tenders' houses stay by the bridges that are drawn, not by every one of the map's: two stood alone in the river at Division Street)
def _ground_of(q_):
    g_ = np.stack(np.meshgrid(np.linspace(*q_[:, 0][[q_[:, 0].argmin(), q_[:, 0].argmax()]], 11)[1:-1], np.linspace(*q_[:, 1][[q_[:, 1].argmin(), q_[:, 1].argmax()]], 11)[1:-1]), -1).reshape(-1, 2); in_ = np.array(inside(q_, g_), bool); return g_[in_] if in_.any() else q_.mean(0)[None]
for b_, k_ in zip(blds, _wc):
    if k_ and _waters.has(_ground_of(np.asarray(b_[7], float))).mean() > 0.5 and not _tenders(b_): _wg.append(b_)
if _wg: _wid = {id(b_) for b_ in _wg}; blds = [b_ for b_ in blds if id(b_) not in _wid]
print('taken out of the water: %d trees, %d parking lots, %d buildings, at %s' % (_nw[0] - len(trees), _nw[1] - len(lots), len(_wg), [tuple(np.asarray(b_[7], float).mean(0).round(0).tolist()) for b_ in _wg][:12]))
# ---- no building in another: the same one from two sources, or a stand-in inside a larger one (tools/neighbours.py) ----
import neighbours
_two = neighbours.doubled([b_[7] for b_ in blds], [b_[1] for b_ in blds], [b_[2] for b_ in blds], [b_[8] for b_ in blds])
print('buildings left out that stood in another: %d (%d of them stand-ins), at %s' % (len(_two), sum(1 for i_ in _two if blds[i_][8] & neighbours.STAND_IN), [tuple(np.asarray(blds[i_][7], float).mean(0).round(0).tolist()) for i_ in list(_two)[:12]]))
blds = [b_ for i_, b_ in enumerate(blds) if i_ not in _two]

# ---- a line that leaves the main line: what it brings of its own ----
# The simulator joins the main line's scene before SPLIT to this one's beyond it (src/line.cpp): the bulk lists by
# section (roads, buildings, trees, lots, grave markers, water) are written here only for the sections from SPLIT on,
# and anything this run puts in an earlier section that the main line's own scene does not have there (a building
# near the place the lines part that the main line counted to its own track beyond it) is moved to the first of them.
# What the main line already has before SPLIT is never written again. The rest is written whole.
AREA_OF_MAIN = []
# A street's end put on a corner a few centimetres from its last point leaves two points in one place, and between them a piece with no
# direction: the paving stood up there in a spike of 3 m (US 41 at Old Deerfield Road, 31.85 mi). The point before the end goes.
_nd = 0
for i_, r in enumerate(roads):
    p_ = np.asarray(r[4], float)
    if r[1] > 3 or len(p_) < 3 or np.hypot(*np.diff(p_, axis=0).T).min() > 0.15: continue
    k_ = [0]
    for j_ in range(1, len(p_) - 1):
        if np.hypot(*(p_[j_] - p_[k_[-1]])) > 0.15 and np.hypot(*(p_[j_] - p_[-1])) > 0.15: k_.append(j_)
    roads[i_] = tuple(r[:4]) + (p_[k_ + [len(p_) - 1]],) + tuple(r[5:]); _nd += 1
print('streets with two points in one place, one left out: %d' % _nd)
if LINE:
    import re as _re2
    KA = int(round(SPLIT / SECTION))
    _md = os.environ.get('MAIN_SCENE_DONE')                                      # (built beside the main line's, tools/build_scenes.py: wait for it here)
    if _md:
        print('waiting for the main line\'s scene', flush=True)
        while not os.path.exists(_md): _time.sleep(1)
        if open(_md).read().strip() != '0': sys.exit('the main line\'s scene was not built')
    _msrc = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read()
    def _nums(name):
        m_ = _re2.search(r'static const [A-Za-z]+ %s\[\] = \{(.*?)\};' % name, _msrc, _re2.S)
        return [float(v_.rstrip('f')) for v_ in _re2.findall(r'-?[\d.]+f?', m_.group(1))]
    _mroads, _mrpts, _mroadSec = _nums('roads'), _nums('rpts'), [int(v_) for v_ in _nums('roadSec')]
    _mblds, _mbpts, _mbldSec = _nums('blds'), _nums('bpts'), [int(v_) for v_ in _nums('bldSec')]
    _mtrees, _mtreeSec = _nums('trees'), [int(v_) for v_ in _nums('treeSec')]
    _mlots, _mlotSec = _nums('lots'), [int(v_) for v_ in _nums('lotSec')]; _lw = _re2.search(r'SceneLot lots\[\] = \{\{([^}]*)\}', _msrc).group(1).count(',') + 1      # (how many numbers a lot has)
    _mstones, _mstoneSec = _nums('stones'), [int(v_) for v_ in _nums('stoneSec')]
    _mwtris, _mwtriSec = _nums('wtris'), [int(v_) for v_ in _nums('wtriSec')]
    _mareas, _mapts = _nums('areas'), _nums('apts')
    def _k(x_, z_): return (round(float(x_), 1), round(float(z_), 1))
    MAINKEYS = {
        'road': {(_k(_mrpts[int(_mroads[i_ * 5]) * 2], _mrpts[int(_mroads[i_ * 5]) * 2 + 1]), int(_mroads[i_ * 5 + 1])) for i_ in range(_mroadSec[KA])},
        'bld': {(_k(_mbpts[int(_mblds[i_ * 9]) * 2], _mbpts[int(_mblds[i_ * 9]) * 2 + 1]), int(_mblds[i_ * 9 + 1])) for i_ in range(_mbldSec[KA])},
        'tree': {_k(_mtrees[i_ * 4], _mtrees[i_ * 4 + 1]) for i_ in range(_mtreeSec[KA])},
        'lot': {_k(_mlots[i_ * _lw], _mlots[i_ * _lw + 1]) for i_ in range(_mlotSec[KA])},
        'stone': {_k(_mstones[i_ * 5], _mstones[i_ * 5 + 1]) for i_ in range(_mstoneSec[KA])},
        'wtri': {(_k(_mwtris[i_ * 7], _mwtris[i_ * 7 + 1]), _k(_mwtris[i_ * 7 + 2], _mwtris[i_ * 7 + 3])) for i_ in range(_mwtriSec[KA])}}
    _split_pt = line[min(int(SPLIT / STEP), len(line) - 1)]
    def _own(kind_, sec_, key_, at_):
        """the section this run's item goes in here, or None: the main line's scene has it already, or it lies too far from
        where the lines part to be one the main line left to the other track"""
        if key_ in MAINKEYS[kind_]: return None
        if sec_ >= KA: return sec_
        if kind_ == 'tree' or np.linalg.norm(np.asarray(at_, float) - _split_pt) > 700: return None
        return KA
    _moved_in = collections.Counter()
    def _pick(kind_, items, key_of, at_of, sec_at=0):
        out_ = []
        for it_ in items:
            sc_ = _own(kind_, it_[sec_at], key_of(it_), at_of(it_))
            if sc_ is None: continue
            if sc_ != it_[sec_at]: _moved_in[kind_] += 1
            out_.append((sc_,) + tuple(it_[1:]))
        return out_
    _n0 = (len(roads), len(blds), len(trees), len(lots), len(stones), len(wtris))
    roads = _pick('road', roads, lambda r_: (_k(*r_[4][0]), len(r_[4])), lambda r_: r_[4][0])
    blds = _pick('bld', blds, lambda b_: (_k(*b_[7][0]), len(b_[7])), lambda b_: b_[7][0])
    trees = _pick('tree', trees, lambda t_: _k(t_[1], t_[2]), lambda t_: (t_[1], t_[2]))
    lots = _pick('lot', lots, lambda l_: _k(l_[1], l_[2]), lambda l_: (l_[1], l_[2]))
    stones = _pick('stone', stones, lambda st_: _k(st_[1], st_[2]), lambda st_: (st_[1], st_[2]))
    wtris = _pick('wtri', wtris, lambda t_: (_k(t_[1], t_[2]), _k(t_[3], t_[4])), lambda t_: (t_[1], t_[2]))
    if FAR_OUT:                                                      # as beyond the bends no garage and no shed, and nothing smaller than FAR_LEAST
        _bd = locate(np.array([b_[7].mean(0) for b_ in blds]))[1]; _nb = len(blds); blds = [b_ for b_, d_ in zip(blds, _bd) if d_ <= FAR_OUT or poly_area(b_[7]) >= FAR_LEAST and (b_[1] != GARAGE or b_[2] >= 4)]; print('%s: garages, sheds and what is smaller than %.0f m2 left out beyond %.0f m of the track: %d' % (LINE, FAR_LEAST, FAR_OUT, _nb - len(blds)))
    print('%s: its own of roads, buildings, trees, lots, markers, water: %s of %s; moved to the first section of its own: %s' % (
        LINE, (len(roads), len(blds), len(trees), len(lots), len(stones), len(wtris)), _n0, dict(_moved_in)))
    # the main line's water triangles name its areas: their numbers in this line's list
    _akey = {}
    for i_, (kind_, p_) in enumerate(areas): _akey.setdefault((_k(*p_[0]), len(p_), int(kind_)), i_)
    _na = (len(_mareas) - 7) // 7
    for i_ in range(_na):
        f_, n_, kd_ = int(_mareas[i_ * 7]), int(_mareas[i_ * 7 + 1]), int(_mareas[i_ * 7 + 2])
        AREA_OF_MAIN.append(_akey.get((_k(_mapts[f_ * 2], _mapts[f_ * 2 + 1]), n_, kd_), -1))
    print('%s: the main line\'s areas found here %d of %d' % (LINE, sum(1 for a_ in AREA_OF_MAIN if a_ >= 0), _na))
    _keep_rows = locate(np.array([proj(float(r_[1]), float(r_[2])) for r_ in rows]))[0] >= SPLIT - 700 if rows else []
    rows = [r_ for r_, k_ in zip(rows, _keep_rows) if k_]
# The streets carried on through a bridge of ours that a railroad passes under, taken back (see _railroad_under): their last two points.
for ext_ in (globals().get('_TAKEN_BACK') or []):
    for i_, r in enumerate(roads):
        p_ = np.asarray(r[4], float)
        if len(p_) < 4: continue
        for q_ in (ext_, ext_[::-1]):
            if np.abs(p_[:2] - q_).max() < 0.5: roads[i_] = tuple(r[:4]) + (p_[2:],) + tuple(r[5:]); print('a street carried on through our bridge over a railroad, taken back: it ends at %.1f, %.1f' % tuple(p_[2])); break
            if np.abs(p_[-2:] - q_).max() < 0.5: roads[i_] = tuple(r[:4]) + (p_[:-2],) + tuple(r[5:]); print('a street carried on through our bridge over a railroad, taken back: it ends at %.1f, %.1f' % tuple(p_[-3])); break
# Today's walks and drives on the block of the Illinois Central's yard and the parking lot beside it (Monroe Street's north kerb to
# Randolph Street, Michigan Avenue to the Outer Drive): they came with the parks built over it from 1976 on, as the streets left out
# there above did, and the footbridge over Monroe Street in 2009. A piece goes if its middle or either end lies there, or more than
# 10 m inside the ground of any other rail yard of 1950 (the Illinois Central's cut south of Monroe Street, Dearborn Station's
# yards), where they lay across the tracks or under them; a walk along a yard's rim stays (0.2.95). Left out here, when
# everything else has its place, so that nothing else moves.
_YARDS_ALL = [np.asarray(q_, float) for q_ in YARDS50_XZ] + [np.array([proj(a_, b_) for a_, b_ in g_['poly']]) for g_ in GP_GROUNDS if g_['kind'] == 'rail_yard']
def _well_inside(poly_, q_, by_):
    if not inside(poly_, q_)[0]: return False
    a_ = poly_; d_ = np.roll(poly_, -1, axis=0) - a_; t_ = np.clip(((q_ - a_) * d_).sum(1) / np.maximum((d_ ** 2).sum(1), 1e-9), 0, 1)
    return float(np.linalg.norm(a_ + d_ * t_[:, None] - q_, axis=1).min()) > by_
def _on_old_yard(p_):
    p_ = np.asarray(p_, float); at_ = (p_.mean(0), p_[0], p_[-1])
    return any(41.88092 < la_ < 41.8845 and YARD_BOX[1] < lo_ < -87.6178 for la_, lo_ in (unproj(*q_) for q_ in at_)) or any(_well_inside(y_, q_, 10.0) for y_ in _YARDS_ALL for q_ in at_)
_n0r = len(roads); roads = [r for r in roads if not (r[1] == 5 and _on_old_yard(r[4]))]
print('walks and drives of today\'s parks left off the rail yards of 1950 and the Illinois Central\'s parking lot: %d pieces' % (_n0r - len(roads)))
# No tree stands in a roadway: they are chosen by the streets of today's map, and many a street is laid otherwise since, restored, moved or as wide as it was (some 3,000 stood in one until 0.3.1)
if trees:
    _tp = np.array([(t_[1], t_[2]) for t_ in trees]); _bad = np.zeros(len(trees), bool)
    for w_ in sorted({r_[3] for r_ in roads if r_[1] <= 3}):
        _rw = [_dense(np.asarray(r_[4], float), 1.0) for r_ in roads if r_[1] <= 3 and r_[3] == w_ and not r_[2] & 2 and len(r_[4]) >= 2]
        if _rw: _bad |= cKDTree(np.vstack(_rw)).query(_tp, distance_upper_bound=w_ / 2)[0] < w_ / 2          # (a street's own trees stand from its very edge to a metre beyond it)
    trees = [t_ for t_, b_ in zip(trees, _bad) if not b_]; print('trees cleared from the roadways: %d' % int(_bad.sum()))
_l_at = {id(b_[7]) for b_ in blds}; print("the large buildings beside the 'L': of the %d set above, %d are in the scene as it is written%s" % (len(_l_new), sum(id(b_[7]) in _l_at for b_ in _l_new), ' (the main line has the rest)' if LINE else ''))
# ---- the lakefront from North Avenue to the river's mouth (tools/lakefront.py, data/lakefront_1950.json) has a table of its own, made without the scene: what stands where one of its buildings does is left to it ----
import lakefront
_lake = set(lakefront.over([b_[7] for b_ in blds])); print('buildings left to the lakefront: %d, at %s' % (len(_lake), [tuple(np.asarray(blds[i_][7], float).mean(0).round(0).tolist()) for i_ in sorted(_lake)])); blds = [b_ for i_, b_ in enumerate(blds) if i_ not in _lake]
# ---- the city beyond the two bends set apart (tools/far_city.py): it is no section's, and has a table of its own ----
if not LINE:
    def _far(c_, rim_): s_, d_ = locate(c_); return bool(in_wedge(c_)[0]) and float(d_[0]) > near_reach(np.asarray(c_, float), float(s_[0])) + rim_
    _strip = view_ground.strip(proj); (blds, trees), _fc = far_city.split(blds, trees, in_wedge, _far); _beyond = lambda q_: in_bends(q_) | in_raven(q_) & ~_strip(q_)      # (within 650 m of the Ravenswood's own track they are in that line's scene, and from there on the main line too)
    _across = lambda c_: bool(in_open(c_)[0]) and not in_bends(c_)[0]      # (a street that goes with the houses across a cemetery or a park is the scene's own, as they are)
    _all = roads; roads, _fr = far_city.at_limit(_all, {k_ for k_, q_ in _tongue.items() if not _across(np.asarray(q_, float).mean(0))}, in_bends, _beyond, lambda c_: locate(c_)[1][0] > ROAD_REACH + 100 and not _across(c_), lambda p_: bool(in_wedge(p_).any()) and not in_views(p_).any() and not in_open(p_).any())
    _fr = far_city.stubs(_fr, roads + [r_[:4] + (q_,) for r_ in _all if r_[1] <= 3 and in_raven(r_[4]).any() for q_ in far_city.clip(r_[4], lambda p_: in_raven(p_) & _strip(p_))])
    _fc = (_fc[0], _fr + far_city.rails(FAR_RAILS, lambda q_: [_far(c_, 0.0) for c_ in q_]), _fc[1]); _parts = far_city.apart(_fc, lambda q_: np.where(~in_raven(q_), 0, np.where(_strip(q_), 1, 2)))
    _rg = far_city.ground(ROOT, 'ravenswood'); _river = [np.array([proj(*v_) for v_ in w_['poly']]) for w_ in L50['water'] if w_['file'] == 'ravenswood_city_1950.json']; _rt = far_city.tiles_over(ROOT, lambda q_: in_raven(q_) | view_ground.tester(proj, 'land')(q_) | (q_ >= _rg['tiles'][:2]).all(1) & (q_ <= _rg['tiles'][2:]).all(1) | _in_polys(_river, q_), box=_rg['box']) if _rg else ()
    for _part, _area, _name in ((_parts[0], far_city.BENDS, 'far_city'), (_parts[2], far_city.RAVENSWOOD, 'far_ravenswood')):
        with open(os.path.join(ROOT, 'src/gen/%s.cpp' % _name), 'w') as f: f.write(far_city.table(ROOT, *_part, area=_area, **(dict(G=_rg, tiles=_rt) if _name == 'far_ravenswood' else {})))
elif LINE == 'ravenswood':                                           # its streets end where its scene does, 650 m from its track and at the edge of its ground: there those of src/gen/far_ravenswood.cpp begin
    _own = view_ground.own(proj); roads = [r_ if r_[1] > 3 else r_[:4] + (q_,) + tuple(r_[5:]) for r_ in roads for q_ in ([r_[4]] if r_[1] > 3 else far_city.clip(r_[4], _own))]
    # A street that the main line's scene has on past that edge, in a piece whose middle lies beyond it, is seen from here as that piece (tools/line_views.py): this scene's end of it would lie in it. And a house at the edge that the far
    # tables have as well (src/gen/far_*.cpp: every line draws them) is left to them.
    _mp = np.array(_mrpts[:len(_mrpts) // 2 * 2]).reshape(-1, 2); _mq = [_mp[int(_mroads[i_]):int(_mroads[i_] + _mroads[i_ + 1])] for i_ in range(0, len(_mroads) - 4, 5) if _mroads[i_ + 3] <= 3 and _mroads[i_ + 1] >= 2]; _mq = [q_ for q_, o_ in zip(_mq, _own(np.array([q_.mean(0) for q_ in _mq]))) if not o_]
    _mt = cKDTree(np.vstack([far_city._dense(q_, 2.0) for q_ in _mq])); _n0 = (len(roads), len(blds)); roads = [r_ for r_ in roads if r_[1] > 3 or _mt.query(far_city._dense(r_[4], 2.0))[0].max() > 2.0]
    roads = far_city.stubs(roads, [(0, 3, 0, 9.0, q_) for q_ in _mq])      # (and no piece by itself at the edge: one by the river at Spaulding Avenue stood on a bank of its own)
    _fc = cKDTree(np.array([np.array(l_.strip(' ,').split(','), float).reshape(-1, 2).mean(0) for n_ in ('far_city', 'far_ravenswood') for l_ in _re2.search(r'bpts\[\] = \{\n(.*?)\n 0\};', open(os.path.join(ROOT, 'src/gen/%s.cpp' % n_)).read(), _re2.S).group(1).split('\n')]))      # (their outlines are thinned: by the middle)
    blds = [b_ for b_, d_ in zip(blds, _fc.query(np.array([b_[7].mean(0) for b_ in blds]))[0]) if d_ > 2.5]; print('%s: left to the main line\'s scene at the edge %d pieces of street, to the far tables %d houses' % (LINE, _n0[0] - len(roads), _n0[1] - len(blds)))
SCENE_NAME = 'scene_' + LINE if LINE else 'scene_howard_dempster'
with open(os.path.join(ROOT, 'data/%s_buildings.csv' % (LINE or 'howard_dempster')), 'w', newline='') as f:
    cw = csv.writer(f); cw.writerow(['osm_way', 'lat', 'lon', 'year_built', 'assessor_class', 'type', 'levels', 'area_m2', 'confidence', 'status', 'sources'])
    cw.writerows(sorted(r if r[8] else r[:10] + ('',) for r in rows))

def index(items):
    off = [0] * (NSEC + 1)
    for it in items: off[it[0] + 1] += 1
    for i in range(NSEC): off[i + 1] += off[i]
    return off
with open(os.path.join(ROOT, 'src/gen/%s.cpp' % SCENE_NAME), 'w') as f:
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
    for sec, typ, levels, material, conf, year, seed, p, tag in blds:
        f.write(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in p) + ',\n'); recs.append((n, len(p), typ, levels, material, conf, year, seed, tag)); n += len(p)
    f.write('};\nstatic const SceneBuilding blds[] = {\n' + ''.join(' {%d,%d,%d,%d,%d,%d,%d,%d,%d},\n' % r for r in recs) + '};\n')
    f.write('static const int bldSec[] = {' + ','.join(map(str, index(blds))) + '};\nstatic const SceneTree trees[] = {\n')
    for k in range(0, len(trees), 6): f.write(' ' + ''.join('{%.1ff,%.1ff,%d,%d},' % t[1:] for t in trees[k:k + 6]) + '\n')
    f.write('};\nstatic const int treeSec[] = {' + ','.join(map(str, index(trees))) + '};\nstatic const SceneCrossing crossings[] = {\n')
    # what guards each crossing, from CERA Bulletin 107's maps (tools/cera_tracks.py: 0 gates with flashers, 1 a wigwag, 2 flashers)
    _prot, _prep = _cera.crossing_protection(ROOT, [(s, name) for s, u, w, name in cross]) if not LINE else ([int(meta.get('gates', 0))] * len(cross), [])
    print('crossing protection: %d gates, %d wigwags, %d flashers' % (_prot.count(0), _prot.count(1), _prot.count(2))); print('\n'.join(r_ for r_ in _prep if 'gates' not in r_.split()[2:3]))
    for (s, u, w, name), pr_ in zip(cross, _prot): f.write(' {%.1f, %.4ff, %.4ff, %.1ff, "%s", %d},\n' % (s, u[0], u[1], w, name.replace('"', ''), pr_))
    f.write('};\nstatic const SceneStation stations[] = {\n' + ''.join(_S50.row_text(station_row(*s)) for s in stations) + '};\n')      # (a recorded station's row carries its platforms' stretches and its house's: src/scene.h)
    f.write('static const SceneSignal signals[] = {' + ''.join('{%.1f, %d, %d, %d},' % s for s in signals) + '};\nstatic const float ppts[] = {\n')
    n = 0; recs = []
    for p in paths:
        f.write(' ' + ','.join('%.1f,%.1f,%d' % q for q in p) + ',\n'); recs.append((n, len(p))); n += len(p)
    f.write('};\nstatic const ScenePath paths[] = {' + ''.join('{%d,%d,%d,%d},' % (r[0], r[1], path_kind[i_], path_density[i_]) for i_, r in enumerate(recs)) + '};\n')
    f.write('static const SceneJunction junctions[] = {' + ''.join('{%.1ff,%.1ff,%.3ff,%.3ff,%.3ff,%.3ff,%.1ff,%.1ff,%d,%d,%d},' % j_[1:] for j_ in junctions) + '{0,0,1,0,0,1,0,0,0,0,0}};\n')
    f.write('static const int junctionSec[] = {' + ','.join(map(str, index(junctions))) + '};\n')
    f.write('static const SceneTCtl tctls[] = {' + ''.join('{%d,%.1ff,%d,%d,%d},' % t_ for t_ in tctl) + '{0,0,0,0,0}};\n')
    f.write('static const SceneLot lots[] = {' + ''.join('{%.1ff,%.1ff,%.3ff,%.3ff,%.1ff,%.1ff,%d,%d,%d},' % (tuple(l[1:9]) + (l[9] if len(l) > 9 else 0,)) for l in lots) + '{0,0,1,0,0,0,0,0,0}};\n')
    f.write('static const int lotSec[] = {' + ','.join(map(str, index(lots))) + '};\n')
    f.write('static const SceneOver overs[] = {' + ''.join('{%.1f, %.4ff, %.4ff},' % o[:3] for o in overs) + '};\n')
    f.write('static const SceneTower towers[] = {\n' + ''.join('  {%.1ff, %.1ff, %d, %d, %d},\n' % tuple(t) for t in towers) + '  {0, 0, -1, -1, 0}\n};\n')
    _yp = []; _yrows = []
    for sec_, x_, z_, ux_, uz_, hl_, hw_, fl_, o_ in yards:
        _yrows.append('  {%.1ff, %.1ff, %.4ff, %.4ff, %.1ff, %.1ff, %d, %d, %d, %d},\n' % (x_, z_, ux_, uz_, hl_, hw_, sec_, fl_, len(_yp) // 2, len(o_)))
        for px_, pz_ in o_: _yp += [px_, pz_]
    f.write('static const float ypts[] = {' + ','.join('%.1ff' % v_ for v_ in (_yp or [0.0])) + '};\n')
    f.write('static const SceneYard yards[] = {\n' + ''.join(_yrows) + '  {0, 0, 1, 0, 0, 0, -1, 0, 0, 0}\n};\n')
    f.write('static const SceneSub subs[] = {\n' + ''.join('  {%.1ff, %.1ff, %.4ff, %.4ff, %d, %d, %d, "%s"},\n' % (x_, z_, ux_, uz_, sec_, sd_, fl_, n_) for sec_, x_, z_, ux_, uz_, sd_, fl_, n_ in subs) + '  {0, 0, 1, 0, -1, 0, 0, ""}\n};\n')
    n_ = 0; recs_ = []
    f.write('static const float apts[] = {\n')
    for kind, p in areas:
        f.write(' ' + ','.join('%.1f,%.1f' % (x_, z_) for x_, z_ in p) + ',\n'); recs_.append((n_, len(p), kind, p[:, 0].min(), p[:, 1].min(), p[:, 0].max(), p[:, 1].max())); n_ += len(p)
    f.write(' 0};\nstatic const SceneArea areas[] = {' + ''.join('{%d,%d,%d,%.1ff,%.1ff,%.1ff,%.1ff},' % r for r in recs_) + '{0,0,0,0,0,0,0}};\n')
    f.write('static const SceneStone stones[] = {' + ''.join('{%.1ff,%.1ff,%d,%d,%d},' % st[1:] for st in stones) + '{0,0,0,0,0}};\n')
    f.write('static const int stoneSec[] = {' + ','.join(map(str, index(stones))) + '};\n')
    f.write('static const SceneWaterTri wtris[] = {' + ''.join('{%.1ff,%.1ff,%.1ff,%.1ff,%.1ff,%.1ff,%d},' % t_[1:] for t_ in wtris) + '{0,0,0,0,0,0,0}};\n')
    f.write('static const int wtriSec[] = {' + ','.join(map(str, index(wtris))) + '};\n')
    if LINE: f.write('extern const int AREA_OF_MAIN_%s[] = {%s};\nextern const int NAREA_OF_MAIN_%s = %d;\n' % (LINE.upper(), ','.join(str(a_) for a_ in AREA_OF_MAIN) or '-1', LINE.upper(), len(AREA_OF_MAIN)))
    f.write('static const ScenePartyWall party[] = {{0,0}};\n')      # (filled in below: tools/neighbours.py)
    f.write('\nextern const SceneData ' + SCENE_NAME + ' = {\n  %d, roadSec, roads, rpts, bldSec, blds, bpts, treeSec, trees, %d, crossings,\n'
            '  %d, stations, %d, signals, %d, paths, ppts, %d, overs, lotSec, lots,\n  %d, towers,\n  %d, areas, apts, stoneSec, stones,\n  wtriSec, wtris,\n  %d, junctions, junctionSec, %d, tctls,\n  %d, subs,\n  %d, yards, ypts,\n  0, party\n};\n' % (NSEC, len(cross), len(stations), len(signals), len(paths), len(overs), len(towers), len(areas), len(junctions), len(tctl), len(subs), len(yards)))
# which of its streets have no sidewalks: a flag set in the finished file, by the streets and buildings it has (tools/road_walks.py)
import road_walks
road_walks.flag_scene(SCENE_NAME[6:])
# which walls of its buildings lie in a neighbour's, whose parapets step in: a table written into the finished file (tools/neighbours.py)
neighbours.flag_scene(SCENE_NAME[6:])

import collections
# what tools/build_maps.py draws the route map from
json.dump({'line': [[round(float(x), 1), round(float(z), 1)] for x, z in line], 'step': STEP,
           'roads': [[r[1], r[3], [[round(float(x), 1), round(float(z), 1)] for x, z in r[4]]] for r in roads],
           'blds': [[[round(float(x), 1), round(float(z), 1)] for x, z in b[7]] for b in blds],
           'stations': [[s, k, n] for s, k, n in stations], 'cross': [[c[0], c[3]] for c in cross],
           # (29 December 2026) the stretch each station's platforms take up, in the order of 'stations' (null: none beside the track), for
           # tools/cera_tracks.py; and where the middle of a timetable's train stands at a station placed from its record, northbound and southbound, for tools/build_timetable.py
           'platforms': [(lambda e_: [round(e_[0], 1), round(e_[1], 1)] if e_ and s > HOWARD else None)(station_extent(s, k, n)) for s, k, n in stations],
           'stops': {n: _S50.stops(r) for n, r in STATION_REC.items() if _S50.stops(r)},
           'far_roads': [[r[1], r[3], [[round(float(x), 1), round(float(z), 1)] for x, z in np.asarray(r[4], float)[:, :2]]] for r in (_fc[1] if not LINE else []) if r[1] <= 3],      # (the city beyond the two bends, set apart above: for the maps)
           'far_blds': [[[round(float(x), 1), round(float(z), 1)] for x, z in b[7]] for b in (_fc[0] if not LINE else [])],
           'areas': [[int(a_[0]), [[round(float(x), 1), round(float(z), 1)] for x, z in a_[1]]] for a_ in areas],      # (kind 0 a cemetery, 1 a park, 2 a pond, 3 a yard, 4 a playing field)
           'origin': [meta['lat0'], meta['lon0']]},
          open(os.path.join(LDIR, 'scene_map.json'), 'w'))
print('roads: %d pieces, %.0f km' % (len(roads), sum(np.linalg.norm(np.diff(r[4], axis=0), axis=1).sum() for r in roads) / 1000))
print('street pieces drawn with the track in Milwaukee: %d' % with_track)
print('crossings:', [(round(c[0]), c[3], c[2]) for c in cross])
print('areas:', len(areas), 'cemeteries', sum(1 for a in areas if a[0] == 0)); print('stones:', len(stones)); print('trees:', len(trees)); print('towers:', len(towers))
print('streets over the track:', [(round(o[0]), o[3]) for o in overs])
print('parking lots:', len(lots))
print('stations:', [(round(s), n) for s, k, n in stations])
print('signals:', [(round(sg_[0]), sg_[1], sg_[2], sg_[3]) for sg_ in signals])
print('traffic paths: %d, %.1f km' % (len(paths), sum(len(p) for p in paths) * 8 / 1000))
print('buildings: %d considered, %d kept' % (len(rows), len(blds)))
print(' kept by type', collections.Counter(TYPE_NAMES[b[1]] for b in blds).most_common())
print(' kept by confidence', sorted(collections.Counter(b[4] for b in blds).items()))
print(' kept by sources', sorted(collections.Counter(SRC.text(b[8]) for b in blds).items(), key=lambda kv: -kv[1]))
print(' reconstructions (invented): %d' % sum(1 for b in blds if b[8] & SRC.INVENTED))
print(' dropped', collections.Counter(r[9].split(':')[1].strip()[:5] for r in rows if r[8] == 0).most_common(3))
