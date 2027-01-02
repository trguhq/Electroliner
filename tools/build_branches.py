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
A yard's tracks are put on one plane. Ways dated after 1950 are left out. How switches, decks and
ties are drawn where tracks meet is the world builder's business (src/world.cpp).
"""
import os, json, math, csv, re
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIRS = ['build/south', 'build/south2', 'build/south3', 'build/south4', 'build/north2', 'build/wis']
DEMS = [('build/south/dem_south.tif', (-87.690, 41.955, -87.640, 42.027)),
        ('build/south2/dem_south2.tif', (-87.685, 41.928, -87.635, 41.957)),
        ('build/south3/dem_south3.tif', (-87.672, 41.8885, -87.622, 41.934)),
        ('build/south4/dem_south4.tif', (-87.650, 41.860, -87.610, 41.889)),
        ('build/south5/dem_south5.tif', (-87.650, 41.7885, -87.596, 41.861))]      # (south of 16th Street: for the old branches at Indiana Avenue only, tools/old_l.py)
NORTH_BBOX = (-87.780, 42.004, -87.650, 42.076)
REACH = 1500.0; PITCH = 7.62; SECTION = 200.0; TRACK_GAP = 3.9
# One world (0.2.61). The side tracks are made once, for every line through the world (the main line, and the Evanston line
# that leaves it at Howard Street, tools/build_line.py), and written to one list, src/gen/branches.cpp: each point with the
# section that draws it on the main line, and beside the list its section on the other line (BRANCH_SEC_EVANSTON). A point
# out of reach of a line, or lying on that line's own track, has none there (NOSEC). Until 0.2.60 the tool was run once for
# each line and wrote two lists, which held the 'L' twice and drew the junction at Howard Street two ways.
if os.environ.get('LINE'): raise SystemExit('tools/build_branches.py makes one list of side tracks for every line (src/gen/branches.cpp): run it without LINE')
LINE = ''
LDIR = os.path.join(ROOT, 'build')
NOSEC = -1000
OWN_MAIN = 524288; OWN_EV = 1048576      # flags: the main line's own track beyond the junction (a side track of the Evanston line), the Evanston line's own (a side track of the main line)
meta = json.load(open(os.path.join(LDIR, 'route_meta.json')))
SPLIT = float(meta.get('s0', 1e18))
NORTH_S0 = meta['howard'] + 7875.0 - 60      # Dempster Street: beyond it the old roadbed on the map is our route
line = np.load(os.path.join(LDIR, 'route_line.npy')); STEP = meta['step']
tracks = np.load(os.path.join(LDIR, 'route_tracks.npy'))
# Round our own curve at Tower 18 the route has no second track (tools/build_route.py: its column absent and `sb` 0 for 50 m).
# Everything below that fits the map's tracks to ours takes the track beside ours to run on round the curve, as the map's
# own junction has it and as the route had it before Tower 18 was laid again: so the map's junction is matched to ours and taken out as it
# always was (and the Loop's Inner track, one length of the map from Tower 12 to here, is still known for our own), and
# tools/tower18.py then lays the junction of 1950 in its place from the route as it is (TRACKS_ROUTE).
TRACKS_ROUTE = tracks.copy()
_g = np.nonzero((tracks[:, 2] > 900) & (np.abs(tracks[:, 3]) < 0.5) & (np.arange(len(tracks)) * meta['step'] < meta['howard']))[0]
for _r in (np.split(_g, np.nonzero(np.diff(_g) > 1)[0] + 1) if len(_g) else []):
    if 0 < _r[0] and _r[-1] + 1 < len(tracks) and len(_r) * meta['step'] < 100 and tracks[_r[0] - 1, 2] < 900 and tracks[_r[-1] + 1, 2] < 900:
        for _c in (2, 3): tracks[_r, _c] = np.interp(_r, [_r[0] - 1, _r[-1] + 1], [tracks[_r[0] - 1, _c], tracks[_r[-1] + 1, _c]])
        print('the track beside ours taken to run on through s = %.0f to %.0f for fitting the map\'s tracks' % (_r[0] * meta['step'], _r[-1] * meta['step']))
prof = list(csv.DictReader(open(os.path.join(LDIR, 'route_profile.csv'))))
rail_y = np.array([float(r['rail']) for r in prof])
NSEC = int((len(line) - 1) * STEP / SECTION) + 1
tleft = np.minimum(tracks[:, 3], np.where(tracks[:, :3] < 900, tracks[:, :3], 0).min(1))
tan_ = np.gradient(line, axis=0); tan_ /= np.linalg.norm(tan_, axis=1)[:, None]
right_ = np.stack([-tan_[:, 1], tan_[:, 0]], axis=1)                    # x east, z south
coslat = math.cos(math.radians(meta['lat0']))
def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
from scipy.spatial import cKDTree
_tree = cKDTree(line)
def locate(pts):
    pts = np.asarray(pts, float).reshape(-1, 2)
    d, k = _tree.query(pts)
    return k, d
def on_route(pts, margin):
    k, d = locate(pts); rel = pts - line[k]
    lat = (rel * right_[k]).sum(1)
    return (lat > tleft[k] - margin) & (lat < margin) & (np.abs((rel * tan_[k]).sum(1)) < 12)
# The lines of the world: MAIN, the main line from end to end; EV, the Evanston line from the station where it is no longer
# the main line's own track (s0 + keep of tools/build_line.py). A track of the map is judged against both: what lies in
# either's bed along it is that line's own track and not a second one, a track that leaves either starts on it at its
# rail height, and so on. Each rule below is written once for a line F.
class _Line: pass
MAIN = _Line(); MAIN.line = line; MAIN.tracks = tracks; MAIN.rail = rail_y; MAIN.tan = tan_; MAIN.right = right_; MAIN.tleft = tleft; MAIN.tree = _tree
MAIN.s = np.arange(len(line)) * STEP; MAIN.howard = meta['howard']; MAIN.spans = meta['spans']
EV = None
if os.path.exists(os.path.join(ROOT, 'build/line_evanston/route_tracks.npy')) and not os.environ.get('NO_EV'):
    EV = _Line(); EV.meta = json.load(open(os.path.join(ROOT, 'build/line_evanston/route_meta.json')))
    EV.full = np.load(os.path.join(ROOT, 'build/line_evanston/route_line.npy')); EV.ftracks = np.load(os.path.join(ROOT, 'build/line_evanston/route_tracks.npy'))
    EV.frail = np.array([float(r_['rail']) for r_ in csv.DictReader(open(os.path.join(ROOT, 'build/line_evanston/route_profile.csv')))])
    EV.ftan = np.gradient(EV.full, axis=0); EV.ftan /= np.linalg.norm(EV.ftan, axis=1)[:, None]; EV.fright = np.stack([-EV.ftan[:, 1], EV.ftan[:, 0]], axis=1)
    EV.ks = int(round(EV.meta['s0'] / STEP)); EV.k0 = int(round((EV.meta['s0'] + EV.meta.get('keep', 0.0)) / STEP))
    EV.line = EV.full[EV.k0:]; EV.tracks = EV.ftracks[EV.k0:]; EV.rail = EV.frail[EV.k0:]; EV.tan = EV.ftan[EV.k0:]; EV.right = EV.fright[EV.k0:]
    EV.tleft = np.minimum(EV.tracks[:, 3], np.where(EV.tracks[:, :3] < 900, EV.tracks[:, :3], 0).min(1))
    EV.tree = cKDTree(EV.line); EV.s = (EV.k0 + np.arange(len(EV.line))) * STEP; EV.howard = EV.meta['howard']; EV.spans = EV.meta['spans']
    EV.ftree = cKDTree(EV.full); EV.nsec = int((len(EV.full) - 1) * STEP / SECTION) + 1
def f_locate(F, pts):
    pts = np.asarray(pts, float).reshape(-1, 2)
    d, k = F.tree.query(pts)
    return k, d
def f_on_route(F, pts, margin):
    k, d = f_locate(F, pts); rel = pts - F.line[k]
    lat = (rel * F.right[k]).sum(1)
    return (lat > F.tleft[k] - margin) & (lat < margin) & (np.abs((rel * F.tan[k]).sum(1)) < 12)
# Where the main line was re-laid on the photographed roadbed (data/alignment_1950.json; docs/DATA.md, "The line on the photographed roadbed") it left
# today's map's line of it behind, by up to 49 m at South Upton: how far, at a place along the line (the stretch's largest move; 0 outside them).
_ALIGNED = [(z_['miles'][0] * 1609.344 - 200.0, z_['miles'][1] * 1609.344 + 200.0, max(abs(float(v_)) for v_ in z_['moved_m'])) for z_ in (json.load(open(os.path.join(ROOT, 'data/alignment_1950.json')))['stretches'] if os.path.exists(os.path.join(ROOT, 'data/alignment_1950.json')) else [])]
def relaid(s_): return max([m_ for a_, b_, m_ in _ALIGNED if a_ <= s_ <= b_] + [0.0])
dems = [(np.array(Image.open(os.path.join(ROOT, p))).astype(float), box) for p, box in DEMS]
# (the Evanston line's own elevation bands first: where the main line's cover the same ground, theirs stand)
ndems = [(np.array(Image.open(os.path.join(ROOT, b_['file']))).astype(float), tuple(b_['box'])) for nb_ in (('build/evanston/dem_bands.json',) if os.path.exists(os.path.join(ROOT, 'build/evanston/dem_bands.json')) and not os.environ.get('NO_EV') else ()) + ('build/north2/dem_bands.json', 'build/wis/dem_bands.json') for b_ in json.load(open(os.path.join(ROOT, nb_)))]
import ground_1950, profile_1950
_P50 = profile_1950.from_build(os.path.join(ROOT, 'build'))                    # the main line's banks and cuttings of 1950, on the line as tools/build_route.py last laid it (whichever line is being built here)
for d_, box_ in dems + ndems: ground_1950.refill(d_, box_, say=print, track=_P50)          # (ground a road of later years has cut, put back, and the railroad's own earthworks, as tools/build_route.py does)
north = np.hstack([np.array(Image.open(os.path.join(ROOT, 'build/dem2_%d.tif' % k))) for k in (0, 1)]).astype(float)
ground_1950.refill(north, NORTH_BBOX, say=print, track=_P50)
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
    out = np.where(ins, sample(north, NORTH_BBOX, lon, lat), out)
    for d, box in ndems:
        ins = (lat > NORTH_BBOX[3]) & (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2]); out = np.where(ins, sample(d, box, lon, lat), out)
    return out

ways = {}
# Other railroads' tracks of 1950 that today's map has not, where they crossed the line (data/profile_1950.json, `railroads`: the Chicago & North
# Western's Belt Line over our cutting in Milwaukee): each is a way like the map's own, and is laid, bridged and banked by the rules below.
_gone = [{'type': 'way', 'id': -9500001 - i_, 'tags': {'railway': 'rail', 'name': r_['name']}, 'geometry': [{'lat': la_, 'lon': lo_} for la_, lo_ in r_['pts']]} for i_, r_ in enumerate(profile_1950.load().get('railroads', []))]
# (and those of the districts gone over on the photographs: the Milwaukee Road's yards and its way to the Union Depot beside and under the Sixth Street viaduct,
# Milwaukee; tools/districts_1950.py, data/valley_1951.json. Today's ways that were not there, or only in part, go with them)
import districts_1950
_dis_way, _dis_tracks = districts_1950.tracks_in_1950(ROOT); _gone += _dis_tracks
for fn in [os.path.join(d, 'osm_rail.json') for d in DIRS] + ['build/scene/osm_%s.json' % k for k in 'ACN'] + ([] if os.environ.get('NO_EV') or os.environ.get('NO_EV_OSM') else [os.path.relpath(f_, ROOT) for f_ in sorted(__import__('glob').glob(os.path.join(ROOT, 'build', 'evanston', 'api', '*.json')))]) + [None]:
    for e in (_gone if fn is None else json.load(open(os.path.join(ROOT, fn)))['elements']):
        t = e.get('tags', {})
        # 'L' tracks, yards and sidings among them; the steam railroads; and lines since abandoned
        # Tracks in tunnel are left out. (Those of today's stations under Millennium Park and Maggie Daley Park, at Monroe Street, among
        # them: the Illinois Central's yard that lay there in the open is laid as it was, tools/ic_yard.py, below.)
        if e['type'] != 'way' or t.get('railway') not in ('subway', 'rail', 'abandoned', 'razed', 'disused') or t.get('tunnel') not in (None, 'no') or len(e.get('geometry', [])) < 2: continue
        if t.get('service') in ('parking_aisle',) or 'highway' in t: continue
        e = _dis_way(e)
        if e is None: continue
        # "Skokie Swift" is today's name for our own line from Howard to Dempster Street: its two tracks
        # are ours, and its crossovers and spread tracks at the Dempster terminal are of 1964 and after
        # (drawn, they were a switch off our track at 21.65 mi leading nowhere).
        if t.get('name') == 'Skokie Swift': continue
        # The North Shore's own other lines are laid by tools/nsl_branches.py as they were (two tracks, joined to ours): the map's
        # single line of each is not drawn as well.
        if t.get('railway') == 'abandoned' and t.get('name') in ('East Line', 'Libertyville Branch', 'Shore Line Division'): continue
        # ... and at North Chicago Junction the map's 'West Line' and 'North Shore Line' are our own main line on its true,
        # sharper curve (ours is drawn broader, up to 30 m outside it): drawn as well, they were a second track inside ours.
        if t.get('railway') == 'abandoned' and t.get('name') in ('West Line', 'North Shore Line') and all(42.3130 < g['lat'] < 42.3215 and -87.8500 < g['lon'] < -87.8400 for g in e['geometry']): continue
        # ... and wherever else a way of that name keeps within 30 m of ours for its whole length it is ours, drawn a little off: south of
        # Milwaukee the map has it up to 27 m east of where the railroad ran (tools/build_route.py), beyond what the rule by distance
        # further down allows for, and it came out as a third track beside our two.
        # ... and the same for the map's 'Skokie Valley Division', and by as much more as the line has been moved off the map's since: at South Upton
        # the line was re-laid on the photographed curve up to 49 m inside the map's (29 December 2026), and the 305 m of the map's way that the rule by
        # distance further down no longer reached (it takes what lies within 22 m of ours) were drawn as a track 8 to 25 m outside ours, joined to nothing.
        if t.get('railway') == 'abandoned' and t.get('name') in ('North Shore Line', 'Skokie Valley Division'):
            _wk, _wd = locate([proj(g['lat'], g['lon']) for g in e['geometry']])
            if _wd.max() < 30.0 + max(relaid(float(k_) * STEP) for k_ in _wk): continue
        # ... and one unnamed abandoned way there draws the West Line running straight on into the East Line, by-passing the
        # junction (which CERA's map 21 and the 1946 air photograph put at 42.3165-42.3168): the East Line is laid from the
        # junction by tools/nsl_branches.py, and this would be a third track beside it.
        if e.get('id') == 111776264: continue
        # The junction at 17th Street and the subway's 13th Street incline are laid out as they were in 1950 by tools/old_l.py
        # (today's map has the incline, but with the crossovers of the Orange Line's junction of 1993 about it).
        if t.get('name') in ('13th Street Incline', 'State Street Subway - 13th Street Incline', '14th Middle Track'): continue
        if t.get('service') == 'crossover' and all(41.8588 < g['lat'] < 41.8662 and -87.6285 < g['lon'] < -87.6255 for g in e['geometry']): continue
        # Rapid-transit lines built since 1950 that the map does not date: the Dan Ryan line (1969) and its
        # connections, the Midway line (1993), the O'Hare extension (1970-84), the Congress (Forest Park) line (1958).
        if t.get('name') in ('Midway Branch', 'Dan Ryan Branch', 'State Street Subway Extension - Dan Ryan Branch', 'Midway - Dan Ryan Connector', "O'Hare Branch", 'Forest Park Branch', '15th Interlocking'): continue
        # built since 1950, by the map's own date: the Belmont flyover of 2021 (the Ravenswood's northbound track over the main line), for one
        sd_ = t.get('start_date', '')
        if sd_[:4].isdigit() and int(sd_[:4]) > 1950: continue
        e['nodes'] = [(round(g['lat'], 7), round(g['lon'], 7)) for g in e['geometry']]      # nodes by where they are: not every extract names them
        if e['id'] not in ways or len(e['geometry']) > len(ways[e['id']]['geometry']): ways[e['id']] = e
# join ways end to end where exactly two meet (a third way at a node is a junction: the chains stop there)
ends = {}
for w in ways.values():
    for n in (w['nodes'][0], w['nodes'][-1]): ends.setdefault(n, []).append(w['id'])
used = set(); chains = []; RAPID = set()
def is_l(w):       # 2 on the 'L' structure, 0 a steam railroad (it crosses the route on its own bridge), 1 anything else
    t = w['tags']
    if t.get('service') == 'crossover': return 5 if t.get('bridge') not in (None, 'no') else 4      # the switches between running tracks: kept even among the route's own tracks
    if t.get('name') == 'Ravenswood Branch' and t.get('service') == 'siding': return 2      # the Ravenswood's old northbound track at Clark junction: running track until the flyover of 2021, a siding on today's map
    if t.get('service') in ('yard', 'siding', 'spur'): return 3      # a yard track, siding or spur lies on the ground as the ground is (Howard yard stood on fill)
    if t.get('railway') == 'subway' and t.get('bridge') not in (None, 'no'): return 2
    # The Chicago & North Western's New Line beside ours had two tracks until the 1960s. The map has the one that was taken up as abandoned, under that line's own name: it is a steam railroad's as the other is, however near to ours it lies, and not our own
    # roadbed drawn a little off. (Until 2 January 2027 the rule for that, further down, left out what of it lies within 22 m of our track: the 2 km from Tower KO north past South Upton, where the air photograph of 1946 has both tracks.)
    if t.get('railway') == 'abandoned' and 'Milwaukee Subdivision' in (t.get('name') or ''): return 0
    return 0 if t.get('railway') == 'rail' else 1
for wid in sorted(ways):
    if wid in used: continue
    used.add(wid); w = ways[wid]
    ids = list(w['nodes']); geo = [(g['lat'], g['lon']) for g in w['geometry']]; br = [is_l(w)] * len(ids)
    rapid_ = w['tags'].get('railway') == 'subway'
    for head in (False, True):
        while True:
            n = ids[0] if head else ids[-1]
            nxt = [i for i in ends.get(n, []) if i not in used]
            if len(ends.get(n, [])) != 2 or not nxt: break
            v = ways[nxt[0]]; used.add(v['id'])
            rapid_ = rapid_ or v['tags'].get('railway') == 'subway'
            vi = list(v['nodes']); vg = [(g['lat'], g['lon']) for g in v['geometry']]; vb = [is_l(v)] * len(vi)
            if head:
                if vi[-1] != n: vi, vg = vi[::-1], vg[::-1]
                ids = vi[:-1] + ids; geo = vg[:-1] + geo; br = vb[:-1] + br
            else:
                if vi[0] != n: vi, vg = vi[::-1], vg[::-1]
                ids += vi[1:]; geo += vg[1:]; br += vb[1:]
    chains.append((np.array([proj(*g) for g in geo]), np.array(br, int)))
    if rapid_: RAPID.add(id(chains[-1][0]))          # (a rapid-transit track of today's map: tools/howard_yard.py leaves these out inside Howard yard's outline)
# Howard Street junction, laid once. Beyond the station where the Evanston line stops being the main line's own track
# (EV.k0) each line's own tracks are also the other line's side tracks: on the main line the Evanston pair is seen
# leaving it, on the Evanston line the Skokie Valley pair and the two platform tracks that run on into it. They are laid
# here on the lines' own geometry (the centre line and the other tracks' distances from it, exactly as the simulator
# draws them when that line is driven), so the junction is the same four tracks whichever line is taken: the Evanston
# northbound track leaves the main line's northbound, and its southbound track comes off the main line's southbound
# (the west platform track), crossing the inner platform track and the northbound on the level. Until 0.2.60 the main
# line had the Evanston tracks from today's map instead, tied into the yard's leads.
# OWN_OF: such a chain (by its points' id()) -> the line whose own track it is. It is a side track of the OTHER line only:
#  - it is dropped only where it lies on one of that line's own tracks (before the two part), not across its whole bed;
#  - its rails stand at its own line's heights, and at the other line's while it is within that line's bed;
#  - it is written for the other line alone (no section on its own line: there it is the line's own track).
OWN_GEOM = set()          # chains laid on our own line's geometry, not the map's (by their points' id(): the list is filtered later): not shifted to fit the map's tracks to ours
OWN_OF = {}
if EV is not None:
    def _own_chain(pts_, F_):
        if len(pts_) >= 2: chains.append((pts_, np.full(len(pts_), 1))); OWN_OF[id(pts_)] = F_
    _k0 = EV.k0; _k1 = min(len(line), _k0 + int(4000 / STEP))
    _own_chain(line[_k0:_k1].copy(), MAIN); _own_chain(line[_k0:_k1] + right_[_k0:_k1] * tracks[_k0:_k1, 3][:, None], MAIN)
    for _c in (0, 1):          # the platform tracks that run on to join them: each as far as it is a track of its own
        _n = 0
        while _k0 + _n < _k1 and tracks[_k0 + _n, _c] < 900: _n += 1
        _own_chain(line[_k0:_k0 + _n] + right_[_k0:_k0 + _n] * tracks[_k0:_k0 + _n, _c][:, None], MAIN)
    _own_chain(EV.line.copy(), EV); _own_chain(EV.line + EV.right * EV.tracks[:, 3][:, None], EV)
    print('Howard Street junction: the main line\'s own tracks beyond s=%.0f laid as the Evanston line\'s side tracks (%d chains), the Evanston line\'s as the main line\'s (2)' % (EV.k0 * STEP, sum(1 for v_ in OWN_OF.values() if v_ is MAIN)))
    # Two crossovers between the Evanston line's own tracks, each 70 m long from the southbound track at its south end to
    # the northbound at its north end (ASSUMED, as at any terminal; not found on a plan of 1950): north of Howard, past the
    # curve onto the Evanston tracks and short of the first bridge, by which the shuttle that turns back at Howard on the
    # southbound track crosses to its own; and south of Linden, between Maple Avenue's crossing and the platforms.
    # (The one north of Howard is on the CTA's layout of Howard yard drawn in 1953, between the two Evanston tracks beside
    # the yard, with rigid switches: data/howard_yard_1950.json. Its place along them and its hand are still ESTIMATED.)
    for _s0 in (27150.0, 32975.0):
        _ss = np.arange(_s0, _s0 + 70.0 + 0.1, 5.0); _u = (_ss - _s0) / 70.0; _u = _u * _u * (3 - 2 * _u); _k = (_ss / STEP).astype(int)
        _xp = EV.full[_k] + EV.fright[_k] * (EV.ftracks[_k, 3] * (1 - _u))[:, None]; OWN_GEOM.add(id(_xp)); chains.append((_xp, np.full(len(_ss), 4)))
    print('the Evanston line: crossovers from s = 27150 and 32975')
# Clark junction in 1950. Northbound Ravenswood trains came up track 4 (ours), crossed to track 3
# by the crossovers between Belmont and School Street, and left track 3 across tracks 2 and 1 on
# the level to the branch (chicago-l.org's page on Clark tower; docs/CTA_ROUTES_1950.md). Since
# the flyover of 2021 the map keeps only the part beyond track 2. It is carried back across to
# track 3, on a line from where it leaves track 2 (as crossover track: kept among the route's own).
_cj = np.array(proj(41.94228, -87.65345)); _cjdone = False
for _ci, (_cp, _cb) in enumerate(chains):
    for _end in (0, -1):
        if np.linalg.norm(_cp[_end] - _cj) > 1.5 or _cjdone: continue
        if _end == -1: _cp, _cb = _cp[::-1], _cb[::-1]
        _k = int(locate(_cp[0])[0][0]); _ka = _k - int(45 / STEP)             # 45 m back along track 3: about 1 in 10 across to track 2
        _a = line[_ka] + right_[_ka] * tracks[_ka, 0]; _n = int(np.linalg.norm(_cp[0] - _a) / 6.0)
        _add = np.array([_a + (_cp[0] - _a) * i / _n for i in range(_n)])
        chains[_ci] = (np.concatenate([_add, _cp]), np.concatenate([np.full(_n, 5), _cb])); _cjdone = True
        print('Clark junction: the northbound Ravenswood track carried back to track 3 at s = %.0f' % (_ka * STEP))
# Passing tracks and the main line's crossovers north of Howard Street: as CERA Bulletin 107's track maps give them
# (data/cera107_track.json), laid by tools/cera_tracks.py on our own line's geometry as crossover track (code 4). The list of
# passing tracks goes to src/gen/passing.cpp for the trains (src/nsl.cpp): from, to along the line; the side (+1 east of
# the northbound main, -1 west of the southbound); the ends joined to the main (1 the south, 2 the north, 3 both); its distance
# outside its main and the length of its turnouts.
import cera_tracks
PASSING_OUT = []; CERA_KEEP = set()          # (chains kept however short: a passing track joined at one end is not a stub to nowhere)
if not LINE:
    _ct, PASSING_OUT, _crep = cera_tracks.chains({'ROOT': ROOT, 'STEP': STEP, 'line': line, 'right': right_, 'sb': tracks[:, 3]})      # (as planned: data/cera107_laid.json)
    # A spur of today's map that leaves our track on a passing track's side, inside its length, and stays within 30 m is what
    # is left of a track that came off the passing track itself (Northfield's team yard, the Northbrook spurs: the maps'
    # lists are in data/cera107_track.json): left out rather than drawn across the passing track or ending short of it.
    def _on_passing(p_):
        k_, d_ = locate(p_); l_ = ((p_ - line[k_]) * right_[k_]).sum(1); s_ = k_ * STEP
        return any(pt_[2] * l_.min() > -2.6 and pt_[2] * l_.max() < 30 and np.abs(l_).min() < 2.6 and s_.min() > pt_[0] - 20 and s_.max() < pt_[1] + 20 for pt_ in PASSING_OUT)
    _n0 = len(chains); chains = [c_ for c_ in chains if len(c_[0]) < 2 or id(c_[0]) in OWN_OF or id(c_[0]) in OWN_GEOM or not _on_passing(np.asarray(c_[0], float))]
    print('spurs of today\'s map left out beside a passing track: %d' % (_n0 - len(chains)))
    # ... and one that runs on beyond 30 m (an industry's spur: Northbrook) begins at the passing track, as it did: cut where it
    # crosses the passing track's line, and the passing track given a joint there for it to leave by.
    _cut = 0
    for _ci, (_cp, _cb) in enumerate(chains):
        if len(_cp) < 2 or id(_cp) in OWN_OF or id(_cp) in OWN_GEOM: continue
        _q, _qb = np.asarray(_cp, float), np.asarray(_cb)
        _dn = np.vstack([_q[i] + (_q[i + 1] - _q[i]) * t_ for i in range(len(_q) - 1) for t_ in np.linspace(0, 1, max(2, int(np.linalg.norm(_q[i + 1] - _q[i]) / 1.0)), endpoint=False)[:, None]] + [_q[-1:]])
        _k, _d = locate(_dn); _l = ((_dn - line[_k]) * right_[_k]).sum(1); _s = _k * STEP
        for _pi, _pt in enumerate(PASSING_OUT):
            _sl = _pt[2] * _l
            if not (np.abs(_l).min() < 2.6 and _sl.min() > -2.6 and _sl.max() > _pt[4] + 3 and _s[np.abs(_l).argmin()] > _pt[0] + _pt[5] and _s[np.abs(_l).argmin()] < _pt[1] - _pt[5]): continue
            if np.abs(_l[-1]) < np.abs(_l[0]): _dn, _l, _s, _k = _dn[::-1], _l[::-1], _s[::-1], _k[::-1]; _sl = _pt[2] * _l      # from our track outwards
            _i = int(np.argmax(_sl >= _pt[4]))                                                # the first point at the passing track's distance
            _kj = int(round(_s[_i] / STEP)); _node = line[_kj] + right_[_kj] * (_pt[2] * _pt[4] if _pt[2] > 0 else tracks[_kj, 3] - _pt[4])
            _rest = _dn[_i + 3::6]                                                            # (a point every 6 m from 3 m on)
            chains[_ci] = (np.vstack([_node[None], _rest, _dn[-1:]]), np.full(len(_rest) + 2, int(_qb.max()) if _qb.max() < 4 else 0))
            # the passing track's chain is cut in two at that point
            _pc, _pb = _ct[_pi]; _j = int(np.linalg.norm(_pc - _node, axis=1).argmin())
            if 2 < _j < len(_pc) - 3:
                _ct[_pi] = (_pc[:_j + 1], _pb[:_j + 1]); _ct.append((_pc[_j:], _pb[_j:]))
            _cut += 1; print('a spur of today\'s map begins at the passing track instead of crossing it: at s = %.0f' % (_kj * STEP)); break
    for _c in _ct: OWN_GEOM.add(id(_c[0])); CERA_KEEP.add(id(_c[0])); chains.append(_c)
    print('\n'.join(_crep))
    with open(os.path.join(ROOT, 'src/gen/passing.cpp'), 'w') as _f:
        _f.write('// Generated by tools/build_branches.py (tools/cera_tracks.py): do not edit. Passing tracks as CERA Bulletin 107\'s maps give them: from, to along\n'
                 '// the line; the side (+1 east of the northbound main, -1 west of the southbound); the ends joined to the main (1 the south, 2 the north, 3 both);\n'
                 '// how far outside its main it lies, metres; the length over which it draws out to that from a joined end.\n')
        _f.write('extern const float PASSING_TRACKS[][6] = {' + ' '.join('{%.1ff, %.1ff, %.1ff, %.1ff, %.2ff, %.1ff},' % p_ for p_ in PASSING_OUT) + ' {0, 0, 0, 0, 0, 0}};\nextern const int PASSING_NTRACKS = %d;\n' % len(PASSING_OUT))
print('passing tracks: %d (%d joined at both ends); crossovers laid with them: %d' % (len(PASSING_OUT), sum(1 for p_ in PASSING_OUT if p_[3] == 3), (len(_ct) - len(PASSING_OUT) - _cut) if not LINE else 0))
# The Illinois Central's Randolph Street yard of 1950 (data/grant_park_1950.json, traced by tools/ic_yard.py from the 1938 air
# photograph): the running tracks going on from the ends of the map's in the cut, at Monroe Street, the ladder off the
# easternmost of them, and the tracks off the ladder, each on the yard's one floor (code 3). The ladder is put on the track it leaves.
_gp = json.load(open(os.path.join(ROOT, 'data/grant_park_1950.json')))
if _gp.get('yard_tracks'):
    _icp = [c_[0] for c_ in chains if len(c_[0]) > 1 and np.hypot(c_[0][:, 0] - 4185, c_[0][:, 1] - 15480).min() < 400]
    def _onto(p_, reach=8.0):
        """the nearest place on a track already laid (nearer than reach), or p_ itself"""
        best_ = (reach, p_)
        for c_ in _icp:
            a_, b_ = c_[:-1], c_[1:]; ab_ = b_ - a_; t_ = np.clip(((p_ - a_) * ab_).sum(1) / np.maximum((ab_ ** 2).sum(1), 1e-9), 0, 1); f_ = a_ + ab_ * t_[:, None]; dd_ = np.hypot(*(f_ - p_).T)
            if dd_.min() < best_[0]: best_ = (float(dd_.min()), f_[int(dd_.argmin())])
        return best_[1]
    for _t in _gp['yard_tracks']:
        _p = np.array([proj(*g_) for g_ in _t]); _p[0] = _onto(_p[0]); chains.append((_p, np.full(len(_p), 3, int))); _icp.append(_p)
    print('the Illinois Central\'s yard north of Monroe Street: %d tracks, %.1f km' % (len(_gp['yard_tracks']), sum(np.hypot(*np.diff(np.array([proj(*g_) for g_ in _t]), axis=0).T).sum() for _t in _gp['yard_tracks']) / 1000))
# The yards west of State Street about Roosevelt Road in 1950 (data/yards_1950.json, from the 1938
# air photograph): in each yard marked for tracks, a diagonal ladder across its south end and a
# stub off each of the ladder's points, north to the yard's far end, clear of its freight houses.
_y50 = json.load(open(os.path.join(ROOT, 'data/yards_1950.json')))
_sheds = [np.array([proj(*g_) for g_ in sh_['poly']]) for sh_ in _y50['sheds']]
# a yard's track ends short of a building that has its ground plan from a file (data/kit: Dearborn Station's head house and its long east wing), with room for a post
import landmarks as _lmk
_plans = [np.array(q_, float) + np.array(proj(b_['lat'], b_['lon'])) for b_ in _lmk.load(ROOT) for q_ in b_.get('walls') or []]
def _yard_end(k_, at_, from_, to_):                                              # a track along the axis k_ (0 east, 1 south) at `at_` on the other, from from_ to to_: how far it may run
    for q_ in _plans:
        lo_, hi_ = q_.min(0), q_.max(0)
        if not lo_[1 - k_] - 2.2 < at_ < hi_[1 - k_] + 2.2: continue
        if to_ < from_ and to_ < hi_[k_] + 4 and lo_[k_] < from_: to_ = hi_[k_] + 4
        elif to_ > from_ and to_ > lo_[k_] - 4 and hi_[k_] > from_: to_ = lo_[k_] - 4
    return to_
for _yd in _y50['yards']:
    if not _yd['tracks']: continue
    _q = np.array([proj(*g_) for g_ in _yd['poly']])                             # corners: NW, NE, SE, SW
    _xw, _xe = max(_q[0, 0], _q[3, 0]) + 3, min(_q[1, 0], _q[2, 0]) - 3
    _zs, _zn = min(_q[2, 1], _q[3, 1]) - 6, max(_q[0, 1], _q[1, 1]) + 6           # z grows southward
    if _yd['tracks'] == 'ns':                                                    # tracks running north and south: the ladder across the south end
        _w = _xe - _xw; _a = np.array([_xw, _zs]); _b = np.array([_xe, _zs - _w * 1.15])
    else:                                                                        # running east and west: the ladder across the west end
        _h = _zs - _zn; _a = np.array([_xw, _zs]); _b = np.array([_xw + _h * 1.15, _zn])
    _nl = max(2, int(np.linalg.norm(_b - _a) / PITCH) + 1)
    _lad = np.vstack([_a + (_b - _a) * u_ for u_ in np.linspace(0, 1, _nl)])
    chains.append((_lad, np.full(len(_lad), 3, int)))
    for _p0 in _lad[1:]:
        if _yd['tracks'] == 'ns':
            if any(sh_[:, 0].min() - 3 < _p0[0] < sh_[:, 0].max() + 3 for sh_ in _sheds if sh_[:, 1].min() < _zs and sh_[:, 1].max() > _zn): continue
            _to = _yard_end(1, _p0[0], _p0[1], _zn)
            if _p0[1] - _to < 40: continue
            _n = max(2, int((_p0[1] - _to) / 5.0) + 1)
            chains.append((np.stack([np.full(_n, _p0[0]), np.linspace(_p0[1], _to, _n)], axis=1), np.full(_n, 3, int)))
        else:
            _to = _yard_end(0, _p0[1], _p0[0], _xe)
            if _to - _p0[0] < 40: continue
            _n = max(2, int((_to - _p0[0]) / 5.0) + 1)
            chains.append((np.stack([np.linspace(_p0[0], _to, _n), np.full(_n, _p0[1])], axis=1), np.full(_n, 3, int)))
# The North Shore Line's Harrison Street yard, Milwaukee, about 1950 (data/harrison_yard_1950.json, tools/harrison_yard.py):
# its ladders off our northbound track, its body tracks from the 1951 air photograph, and the wye. Laid on our own line's
# geometry (not moved onto the map's), each a yard track lying on the ground.
import harrison_yard
_HY = {'ROOT': ROOT, 'proj': proj, 'line': line, 'tracks': tracks, 'rail_y': rail_y, 'STEP': STEP}
if not LINE:
    for _c in harrison_yard.chains(_HY): OWN_GEOM.add(id(_c[0])); chains.append(_c)

# Howard yard and its junction in June 1950 (data/howard_yard_1950.json, tools/howard_yard.py). Today's map has the yard of
# 1991-93 there (a west yard across our cut, a south yard, a loop over our cut, the Evanston flyover), which came through
# the rules below as some sixty lengths at several levels. Every length of it inside the file's outline is taken out
# here, before anything is fitted to it (the rapid transit's only: not the Chicago & North Western's, an abandoned track of
# it included, nor the lines' own tracks and the crossover laid above); the yard of 1950 is laid after the Wilson Avenue yard, below.
import howard_yard
_HWY = {'ROOT': ROOT, 'proj': proj, 'ground': ground, 'PITCH': PITCH, 'locate': locate,
        'ev': howard_yard.Ev(EV.full, EV.ftracks, EV.frail, STEP) if EV is not None and not LINE else None}
if _HWY['ev'] is not None:
    _n0 = len(chains); chains, _gone_m = howard_yard.leave_out(chains, _HWY, RAPID - set(OWN_OF) - OWN_GEOM)
    print('Howard yard: %.0f m of today\'s map\'s tracks left out inside the yard\'s outline (%d lengths before, %d after)' % (_gone_m, _n0, len(chains)))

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
# The map's tracks near ours are first moved onto ours. Our own line is not the map's line: it is
# smoothed, its curves eased, its four tracks spaced out, so beside the map's version of the very
# same tracks it lies up to 3 m off (at Tower 18, 1 to 3 m). Every track that leaves ours on the
# map leaves the MAP'S track, so it used to be cut where it crossed our bed and tied to whichever
# of our tracks lay nearest the cut: the straight track on from our own at Tower 18 was tied to
# the southbound track, and the map's copy of our own outer curve was drawn as one more track
# beside it. So the tracks are gone through twice. The first time finds the map's copies of our
# own tracks (what runs along one of ours within 3.2 m for a whole length between switches) and
# from them how far the map's track lies from ours at each station (WARP, per track). The second
# time every point near our line is moved by that much before anything else is done: then the
# map's copies fall on our tracks and are dropped, and each switch lies on the track it leaves.
TRK_ALL = np.column_stack([np.zeros(len(tracks)), tracks[:, :3]])           # ours, then tracks 3, 2 and 1 (the southbound): lateral, 1000 where absent
WARP = None
def warp_of(kk, lat):
    # how far to move a point at station kk, lateral lat (the map's): the shift of the nearest of
    # our tracks as the map has it, between two tracks the mean by distance; fading out to
    # nothing 25 m beyond our outermost tracks
    out = np.zeros(len(kk))
    for n_, (k_, l_) in enumerate(zip(kk, lat)):
        row = [(TRK_ALL[k_, c_] - WARP[k_, c_], WARP[k_, c_]) for c_ in range(4) if TRK_ALL[k_, c_] < 900]      # (the map's lateral of that track, its shift)
        row.sort()
        xs_ = [r_[0] for r_ in row]; ds_ = [r_[1] for r_ in row]
        if l_ <= xs_[0]: out[n_] = ds_[0] * max(0.0, 1 - max(0.0, xs_[0] - l_ - 4) / 21.0)
        elif l_ >= xs_[-1]: out[n_] = ds_[-1] * max(0.0, 1 - max(0.0, l_ - xs_[-1] - 4) / 21.0)
        else: out[n_] = float(np.interp(l_, xs_, ds_))
    return out
class Run(list):          # a length of track: [points, heights, flags, weight of the given height, ends snapped, ends' codes, ends' distances]
    own = None            # the line whose own track it is, beyond the junction (OWN_OF): drawn on the other line only
def _beside(F, pts, y, g, code, kk, dd):
    # (how a track beside the line F stands at F's rail height: its height where F's grading takes it, the weight of F's rails in it, and how far it is from F's bed)
    # beside the route a track stands at the route's own rail height (a yard on the same fill, the
    # tracks of a junction): full weight within 6 m of the route's tracks, none beyond 56 m.
    # Not for a steam railroad, nor for an old line that only passes by.
    rel = pts - F.line[kk]; latr = (rel * F.right[kk]).sum(1)
    db = np.maximum(0, np.maximum(F.tleft[kk] - latr, latr)) + np.maximum(0, np.abs((rel * F.tan[kk]).sum(1)) - 6)
    wj = np.clip(1 - (db - 6) / 50.0, 0, 1); wj = wj * wj * (3 - 2 * wj)
    if code.max() == 0 or (code.max() == 1 and min(dd[0], dd[-1]) > 30): wj = wj * 0
    # only where the two are at one level anyway: beside the ramp down from Howard the yard stays up on its fill
    # (a yard track is judged by the ground it lies on; but one that crosses our line, not
    # running beside it, has our own cut for its ground there: it is judged by its level
    # either side, or the yard's leads over the cut north of Howard dropped onto our rails)
    tq_ = np.gradient(pts, axis=0); tq_ /= np.maximum(np.linalg.norm(tq_, axis=1), 1e-9)[:, None]
    across_ = np.abs((tq_ * F.tan[kk]).sum(1)) < 0.8
    own = np.where((code == 3) & ~across_, g + 0.45, y); dh = np.abs(own - F.rail[kk])
    # ... and a short hump or dip in a track that runs beside ours is not a difference of level:
    # it is something built across both since (the embankment of a road bridge of today,
    # 2.3 m high over the sidings at 42.49 mi), which our own profile has had taken out.
    if len(pts) > 6:
        from scipy.ndimage import minimum_filter1d, maximum_filter1d
        w_ = int(260.0 / PITCH) | 1; dv_ = own - F.rail[kk]
        op_ = maximum_filter1d(minimum_filter1d(dv_, w_, mode='nearest'), w_, mode='nearest')      # humps narrower than 260 m gone
        cl_ = minimum_filter1d(maximum_filter1d(op_, w_, mode='nearest'), w_, mode='nearest')      # and dips
        dh = np.where(np.abs((tq_ * F.tan[kk]).sum(1)) > 0.96, np.minimum(dh, np.abs(cl_)), dh)
    wj = wj * np.clip(1 - (dh - 1.0) / 1.5, 0, 1)
    # A railroad running beside ours in the same strip (the C&NW from the county line north)
    # was graded with it: within 30 m and parallel it takes our grade, a little lower, and
    # the ground is cut or filled to it, instead of the track riding over every hump.
    if len(pts) > 2:
        tr_ = np.gradient(pts, axis=0); tr_ /= np.maximum(np.linalg.norm(tr_, axis=1), 1e-9)[:, None]
        par = np.abs((tr_ * F.tan[kk]).sum(1)) > 0.96
        wp = np.clip((45.0 - db) / 15.0, 0, 1) * par * (code == 0) * (dh < 3.0)
        wp = smooth(wp, 4.0)
        y = np.where(wp > 0, y * (1 - wp) + (F.rail[kk] - 0.15) * wp, y); wj = np.maximum(wj, wp)
    # Through one of our own bridges a track running beside ours crosses the same street: its
    # bridge stands at the height of ours, whatever level the map's bridge tag would give it
    # (it humped 1.5 m over the underpass south of Oakton Street).
    if len(pts) > 2:
        sk_ = F.s[kk]; ns_ = np.zeros(len(pts))
        for kd_, a_, b_ in F.spans:
            if kd_ == 'bridge' and b_ - a_ < 150: ns_ = np.maximum(ns_, np.clip((90.0 - np.maximum(0, np.maximum(a_ - sk_, sk_ - b_))) / 60.0, 0, 1))
        wb_ = smooth(ns_ * par * (db < 30) * (np.abs(y - F.rail[kk]) < 3.5), 3.0); wb_ = wb_ * wb_ * (3 - 2 * wb_)
        wj = np.maximum(wj, wb_)
    return y, wj, db
def build_runs(seen):
    runs = []       # (points, y, steel)
    for ci, (p, br) in enumerate(chains):
        if len(p) < 2: continue
        q, b = resample(p, br)
        k, d = locate(q)
        own_ = OWN_OF.get(id(p))                              # a line's own track beyond the junction: judged against the other line alone
        j1 = own_ is not MAIN; j2 = EV is not None and own_ is not EV
        if WARP is not None and id(p) not in OWN_GEOM:        # the second time: onto our tracks
            near_ = (d < 60) & (k * STEP < meta['join'] - 300)
            if near_.any():
                lw_ = ((q - line[k]) * right_[k]).sum(1); mv_ = np.zeros(len(q)); mv_[near_] = warp_of(k[near_], lw_[near_])
                q = q + right_[k] * mv_[:, None]; k, d = locate(q)
        # Points on our own track bed are ours, not a second track, where the track runs along ours; a
        # track that crosses our line (over it on its own bridge, or under our bridge) keeps them.
        tq_ = np.gradient(q, axis=0); tq_ /= np.maximum(np.linalg.norm(tq_, axis=1), 1e-9)[:, None]
        along_ = np.abs((tq_ * tan_[k]).sum(1)) > 0.94
        if j2: k2, d2 = f_locate(EV, q); along2_ = np.abs((tq_ * EV.tan[k2]).sum(1)) > 0.94
        reach_ = ((d < REACH) | (d2 < REACH)) if j2 else (d < REACH)      # within reach of either line
        keep = (~(on_route(q, 1.2) & (b > 0) & along_) | (b >= 4)) & reach_
        # The map's copy of one of our own tracks: a whole length between switches that runs along
        # one of ours and never more than 3.2 m from it. Dropped, and (the first time) noted.
        # ... or, through a curve of ours (where the map's curve and ours bend at different places and stand
        # further apart in the middle): a length under 90 m whose two ends both lie within 3.2 m of the same
        # track of ours and which is never 6 m from it.
        if (b > 0).all() and (b < 4).all() and (k * STEP < meta['join'] - 300).all() and 2 <= len(q) and len(q) * PITCH < 90:
            lq_ = ((q - line[k]) * right_[k]).sum(1)
            for c_ in range(4):
                if (TRK_ALL[k, c_] < 900).all() and abs(lq_[0] - TRK_ALL[k[0], c_]) < 3.2 and abs(lq_[-1] - TRK_ALL[k[-1], c_]) < 3.2 and (np.abs(lq_ - TRK_ALL[k, c_]) < 6.0).all() and SHARP[k].any():
                    keep[:] = False; break
        if (b > 0).all() and (b < 4).all() and along_.mean() >= 0.6 and (k * STEP < meta['join'] - 300).all() and len(q) >= 2:      # (along ours for most of it: through a curve the two bend at different places)
            lq_ = ((q - line[k]) * right_[k]).sum(1)
            for c_ in range(4):
                if (TRK_ALL[k, c_] < 900).all() and (np.abs(lq_ - TRK_ALL[k, c_]) < 3.2).all():
                    if seen is not None: seen.append((c_, k.copy(), (TRK_ALL[k, c_] - lq_)))
                    keep[:] = False; break
        # A running track of the 'L' that today's map draws just outside our outermost track, alongside it
        # (within 6 m), is one of ours as rebuilt since: at Roosevelt Road the tracks were spread about an
        # island platform in 1993, and the map's southbound track there stood beside ours as a third
        # track on a deck of its own, joined to nothing. South of Howard only (north of it the Evanston
        # line really does run beside ours).
        # ... but only a long stretch that keeps its distance from ours (50 m or more, drifting slowly): a track that is leaving ours at a junction passes through the same band on its way out.
        m6_ = on_route(q, 6.0) & (b == 2) & along_ & (k * STEP < meta['join'] - 300)
        lat6_ = ((q - line[k]) * right_[k]).sum(1); i6_ = 0
        while i6_ < len(q):
            if not m6_[i6_]: i6_ += 1; continue
            j6_ = i6_
            while j6_ < len(q) and m6_[j6_]: j6_ += 1
            if (j6_ - i6_) * PITCH >= 50 and np.abs(np.diff(lat6_[i6_:j6_])).mean() < 0.2: keep[i6_:j6_] = False      # (it keeps its distance: under 0.2 m in or out per 7.6 m)
            i6_ = j6_
        # Through Howard Street our line is a drawn connection from the 'L' to the Skokie line, not the
        # map's own track: whatever the map has within our two tracks' width there (the real connection,
        # crossovers, yard leads) would lie across ours, so it is left out.
        s_here = k * meta['step']
        # (A crossover laid on our own geometry, OWN_GEOM, is one of ours there.)
        if id(p) not in OWN_GEOM: keep &= ~(on_route(q, 2.4) & along_ & (s_here > meta['join'] - 250) & (s_here < meta['howard'] + 1500))
        # North of Old Orchard Road the map's abandoned line IS our route (drawn a little apart from
        # it, since ours is straightened): not a second track beside it
        keep &= ~((b == 1) & (k * STEP > NORTH_S0) & (d < 22))
        # ... and south of there today's map brings the Chicago & North Western's track over onto that
        # roadbed in the last 370 m before Dempster Street (the roadbed is all one now). In 1950 it kept
        # to the west of ours: drawn as the map has it, it was a switch off our track leading nowhere.
        # A steam railroad's track is not kept within 6.5 m of our outer tracks about there; the track
        # put back beside ours (below) starts where the map's turns in.
        keep &= ~(on_route(q, 6.5) & (b <= 1) & along_ & (k * STEP > NORTH_S0 - 600) & (k * STEP < NORTH_S0 + 400))      # (b 0: a steam railroad; 1: a line since abandoned, which is what the map calls this one)
        # not there in 1950 (CERA track map 1): the North Shore & Western, the golf club line, taken up by 1936
        la_ = meta['lat0'] + np.degrees(-q[:, 1] / meta['RM']); lo_ = meta['lon0'] + np.degrees(q[:, 0] / (meta['RN'] * coslat))
        keep &= ~((la_ > 42.0605) & (la_ < 42.0650) & (lo_ < -87.7625) & (b == 1))
        # A track that leaves ours is kept from the switch itself. What is dropped above is everything in
        # our own bed that runs along ours, which also cut off the first 10 to 30 m of every track
        # leaving ours on a curve: while it was still crossing our bed it was dropped, and what was left
        # was then joined to whichever of our tracks lay nearest the cut (at Tower 18 the straight
        # track on from our own was joined to the southbound track, so that one track had two ways on
        # and the other none). From each cut the dropped points are taken back for as long as the
        # track is still moving across ours (a quarter of a metre or more from point to point): back
        # to where it runs with one of our tracks, which is the switch.
        # The same against the other line: what the map has along the Evanston line's own tracks, within its bed, is that
        # line's track (its two running tracks, which are laid from the line's own geometry above), and a track leaving
        # it is kept from the switch. (As the Evanston line's own list had it until 0.2.60.)
        keep1_ = keep.copy(); keep2_ = np.ones(len(q), bool)
        if j2:
            in2_ = f_on_route(EV, q, 1.2) & (b > 0) & along2_ & (b < 4)
            if id(p) not in OWN_GEOM: in2_ |= f_on_route(EV, q, 2.4) & along2_ & (EV.s[k2] < EV.howard + 1500)
            keep2_ = ~in2_; keep &= keep2_
            lat2_ = ((q - EV.line[k2]) * EV.right[k2]).sum(1)
        latk_ = ((q - line[k]) * right_[k]).sum(1); kept0_ = keep.copy()
        def _moving(a_, c_):       # is the track still moving across the line in whose bed point a_ was dropped, from a_ to c_
            return (not keep1_[a_] and abs(latk_[a_] - latk_[c_]) > 0.25) or (j2 and not keep2_[a_] and abs(lat2_[a_] - lat2_[c_]) > 0.25)
        for i_ in range(1, len(q)):
            if kept0_[i_] and not kept0_[i_ - 1]:
                j_ = i_ - 1
                while j_ >= 0 and not kept0_[j_] and reach_[j_] and _moving(j_, j_ + 1) and i_ - j_ <= 14: keep[j_] = True; j_ -= 1
            if kept0_[i_ - 1] and not kept0_[i_]:
                j_ = i_
                while j_ < len(q) and not kept0_[j_] and reach_[j_] and _moving(j_, j_ - 1) and j_ - i_ < 14: keep[j_] = True; j_ += 1
        # A siding, spur or yard track of today's map north of Howard Street that leaves our line on one side of it and lies on the other was laid
        # off the single track that was left after 1963, where that track stood in the place of one of our two. With both tracks down it left the
        # track of its own side: it begins at that one, by a switch, and never crosses the other. (At Northfield the map's siding west of the line
        # leaves the map's track where our northbound track is, since the line was re-laid there: drawn as the map has it, it crossed our
        # southbound track on the level and ended dead beyond it. No laid track crosses a main track: the owner, 26 December 2026.)
        if own_ is None and id(p) not in OWN_GEOM and (b == 3).all() and keep.any() and (k * STEP > meta['howard'] + 1500).all() and (tracks[k, 3] < 900).all():
            sbk_ = tracks[k, 3]; kp_ = np.nonzero(keep)[0]
            # (beyond one of our tracks by more than a track's half-width and a walk, and on the other side no further out than the map's own copy of our track lies: 5 m)
            for sgn_, far_, near_ in ((-1, latk_[kp_].min() < sbk_[kp_].min() - 2.6 and latk_[kp_].max() < 5.0, keep & (latk_ > sbk_ - 0.25)), (1, latk_[kp_].max() > 2.6 and latk_[kp_].min() > sbk_[kp_].min() - 5.0, keep & (latk_ < 0.25))):
                if not far_ or not near_.any() or near_.sum() > 0.5 * keep.sum(): continue          # (it lies beyond that track, and what is to go is its start, not the bulk of it)
                keep = keep & ~near_; kp_ = np.nonzero(keep)[0]
                if len(kp_) < 2: break
                j_ = int(kp_[0]) - 1 if near_[:kp_[0]].any() else int(kp_[-1]) + 1                   # the point next to what is left, on the side it came from: put on the track it now leaves
                if 0 <= j_ < len(q): q[j_] = line[k[j_]] + right_[k[j_]] * (sbk_[j_] if sgn_ < 0 else 0.0)
                print("a siding of today's map that left our line across our other track begins at the track of its own side: s = %.0f, %s of the line, %.0f m" % (k[j_ if 0 <= j_ < len(q) else kp_[0]] * STEP, 'west' if sgn_ < 0 else 'east', len(kp_) * PITCH))
                break
        if own_ is not None:
            # A line's own track, as the other line's side track: it is that line's own for as long as it lies on one of
            # its tracks (before the two part), and a track of its own from there on, across that line's bed and all.
            O_ = EV if own_ is MAIN else MAIN
            ko_, do_ = f_locate(O_, q); relo_ = q - O_.line[ko_]; lato_ = (relo_ * O_.right[ko_]).sum(1)
            off_ = np.abs(lato_[:, None] - np.column_stack([np.zeros(len(q)), O_.tracks[ko_]])).min(1)      # from the nearest of that line's tracks (an absent one stands 1000 m off)
            on_ = (off_ < 0.75) & (np.abs((relo_ * O_.tan[ko_]).sum(1)) < 12)
            i0_ = int(np.argmax(~on_)) if (~on_).any() else len(q)
            # ... and it starts where the two really part, not where they are 0.75 m apart: from there back to the last point that lies
            # on the other line's track (within 3 cm; 60 m at most). Started late, its end was set over onto a track that had by then
            # curved away, and the turnout set off along that curve and swung back: the Evanston northbound's rails bowed at the
            # switch by Howard Street station, where that track runs dead straight on. (0.2.93)
            ib_ = i0_
            while 0 < ib_ < len(q) and i0_ - ib_ < 8 and on_[ib_ - 1] and off_[ib_ - 1] > 0.03: ib_ -= 1
            if 0 < ib_ < len(q) and off_[ib_ - 1] <= 0.03: i0_ = ib_
            keep = np.zeros(len(q), bool); keep[i0_:] = True; keep &= (do_ < REACH)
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
                # Within our own track bed (between our outer tracks, give or take 2.5 m) another track is
                # a crossover or a later realignment of one of ours: it lies at our rail height on our own
                # structure or fill, with no structure of its own. An 'L' track wholly inside the bed
                # duplicates one of ours as rebuilt since (the Red-Purple rebuilding north of Lawrence).
                if len(pts) >= 2:
                    k0_, _ = locate(pts); rel0_ = pts - line[k0_]; lat0_ = (rel0_ * right_[k0_]).sum(1)
                    along0_ = np.abs((rel0_ * tan_[k0_]).sum(1))
                    tp_ = np.gradient(pts, axis=0); tp_ /= np.maximum(np.linalg.norm(tp_, axis=1), 1e-9)[:, None]
                    inbed = (lat0_ > tleft[k0_] - 2.5) & (lat0_ < 2.5) & (along0_ < 6) & (np.abs((tp_ * tan_[k0_]).sum(1)) > 0.94)
                    if not j1: inbed[:] = False
                    inbed2 = np.zeros(len(pts), bool)
                    if j2:
                        kb_, _ = f_locate(EV, pts); relb_ = pts - EV.line[kb_]; latb_ = (relb_ * EV.right[kb_]).sum(1)
                        inbed2 = (latb_ > EV.tleft[kb_] - 2.5) & (latb_ < 2.5) & (np.abs((relb_ * EV.tan[kb_]).sum(1)) < 6) & (np.abs((tp_ * EV.tan[kb_]).sum(1)) > 0.94)
                    if (inbed.all() or inbed2.all()) and (code == 2).all(): i = j; continue
                    steel = steel & ~inbed & ~inbed2
                if len(pts) >= 2:
                    # a structure follows the level of the street, not the ground under each bent
                    lvl = roll(roll(g, 10, 25), 40, 50) + 6.4 - 0.55      # as the route's own rule: rail 0.55 m below the 6.4 m line
                    y = np.where(steel, lvl, roll(g, 6, 75) + 0.45)
                    kx, dx = locate(pts)
                    if j2: kx2, dx2 = f_locate(EV, pts); near2_ = dx2 < dx                # (nearer the Evanston line than ours: judged by that line's rails)
                    else: near2_ = np.zeros(len(pts), bool)
                    xo = (code >= 4) & (dx < 30) & ~near2_                               # a crossover lies in the route's own track bed, at its rail height
                    y = np.where(xo | inbed, rail_y[kx], y)       # on the ground: the upper quartile over 90 m carries it across the streets it bridges
                    if j2: y = np.where(((code >= 4) & (dx2 < 30) & near2_) | (inbed2 & ~inbed), EV.rail[kx2], y)
                    kk, dd = locate(pts)
                    for end in (0, -1):                               # leaving the route: start at its rail height
                        # ... but only a track that is near our level there: one that passes under our
                        # bridge or viaduct (cut where it crosses beneath) keeps its own level
                        e2_ = j2 and (not j1 or dx2[end] < dd[end])                # (the line it leaves: the nearer)
                        de_, re_ = (dx2[end], EV.rail[kx2[end]]) if e2_ else (dd[end], rail_y[kk[end]])
                        if (e2_ or j1) and de_ < 30 and code[end] > 0 and abs(y[end] - re_) < 2.5:
                            dist = np.arange(len(pts)) * PITCH if end == 0 else np.arange(len(pts))[::-1] * PITCH
                            wgt = np.clip(1 - dist / 150.0, 0, 1); wgt = wgt * wgt * (3 - 2 * wgt)
                            y = y * (1 - wgt) + re_ * wgt
                    y = smooth(y, 3.0)
                    y0_ = y
                    y, wj, db = _beside(MAIN, pts, y0_, g, code, kk, dd) if j1 else (y0_, np.zeros(len(pts)), np.full(len(pts), 1e9))
                    y = y * (1 - wj) + rail_y[kk] * wj
                    if j2:                                                     # ... or at the Evanston line's, where that is the line it stands beside
                        yb_, wj2_, db2_ = _beside(EV, pts, y0_, g, code, kx2, dx2)
                        m2_ = db2_ < db
                        y = np.where(m2_, yb_ * (1 - wj2_) + EV.rail[kx2] * wj2_, y); wj = np.where(m2_, wj2_, wj)
                    if own_ is not None:
                        # A line's own track: its rails at its own line's heights; within the other line's bed (where the two
                        # are one junction) at that line's, easing from one to the other over 12 m outside the bed.
                        O_ = EV if own_ is MAIN else MAIN
                        kt_, _ = f_locate(own_, pts); ko_, _ = f_locate(O_, pts); relo_ = pts - O_.line[ko_]; lato_ = (relo_ * O_.right[ko_]).sum(1)
                        yt_ = np.interp(own_.s[kt_] + ((pts - own_.line[kt_]) * own_.tan[kt_]).sum(1), own_.s, own_.rail)
                        yo_ = np.interp(O_.s[ko_] + (relo_ * O_.tan[ko_]).sum(1), O_.s, O_.rail)
                        out_ = np.maximum(0, np.maximum(O_.tleft[ko_] - 2.5 - lato_, lato_ - 2.5)) + np.maximum(0, np.abs((relo_ * O_.tan[ko_]).sum(1)) - 6)
                        w_ = np.clip(1 - out_ / 12.0, 0, 1); w_ = w_ * w_ * (3 - 2 * w_)
                        y = yt_ * (1 - w_) + yo_ * w_; wj = np.ones(len(pts)); steel = np.zeros(len(pts), bool)
                    # An end that lies among the route's own tracks is a switch out of one of them: it is put
                    # exactly on that track's centre line, and the track eases over to it within 30 m.
                    snapped = [False, False]
                    for end in (0, -1):
                        # (Against the line whose track the end lies nearest: in the junction, where the two lines' beds lie one in
                        # the other, an end is a switch out of the track it is on.)
                        frs_ = []
                        for F_ in ([MAIN] if j1 else []) + ([EV] if j2 else []):
                            kf_ = int(kk[end]) if F_ is MAIN else int(f_locate(F_, pts[end][None])[0][0])
                            lf_ = float((pts[end] - F_.line[kf_]) @ F_.right[kf_])
                            frs_.append((min(abs(v_ - lf_) for v_ in [0.0] + [float(t_) for t_ in F_.tracks[kf_] if t_ < 900]), 0 if F_ is MAIN else 1, F_))
                        frs_.sort(key=lambda v_: v_[:2])
                        for _o, _i, F_ in frs_:
                            if snapped[end]: break
                            ke = kk[end] if F_ is MAIN else int(f_locate(F_, pts[end][None])[0][0])
                            rel_ = pts[end] - F_.line[ke]; la_ = float(rel_ @ F_.right[ke])
                            if abs(float(rel_ @ F_.tan[ke])) > 12 or code[end] == 0 or abs(float(y[end]) - float(F_.rail[ke])) > 2.5: continue
                            cands_ = [0.0] + [float(v_) for v_ in F_.tracks[ke] if v_ < 900]
                            best_ = min(cands_, key=lambda v_: abs(v_ - la_))
                            if abs(best_ - la_) > (0.8 if own_ is not None else 3.0): continue      # (a line's own track is a switch out of the other line's only where it starts on it: its far end, joining its own line 2 m from where the other's track crosses, is not)
                            # At a point where several tracks end, only the through track is joined to ours.
                            at_node = (a0 == 0) if end == 0 else (a1 == len(q))
                            if at_node and (ci, 0 if end == 0 else 1) not in THROUGH: continue
                            # A track that runs straight on from ours is carried back along its own straight line to
                            # where it meets our track and runs with it (within 10 degrees there), up to 60 m: no bend
                            # is put in it. (Our curve leaves the straight before the map's switch does, so where the
                            # map's track ends our line has already turned away from it.)
                            t_ = pts[end] - pts[1 if end == 0 else -2]; t_ = t_ / max(float(np.linalg.norm(t_)), 1e-9)
                            if len(pts) >= 2 and abs(best_ - la_) > 0.2:
                                ext_ = []; met_ = False
                                for j_ in range(1, 9):
                                    pe_ = pts[end] + t_ * (PITCH * j_); k2_, _d2 = f_locate(F_, pe_[None]); k2_ = int(k2_[0]); l2_ = float((pe_ - F_.line[k2_]) @ F_.right[k2_])
                                    b2_ = min([0.0] + [float(v_) for v_ in F_.tracks[k2_] if v_ < 900], key=lambda v_: abs(v_ - l2_))
                                    ext_.append((pe_, k2_, b2_, l2_))
                                    if abs(b2_ - l2_) < 0.2: met_ = abs(float(t_ @ F_.tan[k2_])) > 0.985; break
                                    if len(ext_) > 1 and abs(b2_ - l2_) > abs(ext_[-2][2] - ext_[-2][3]) + 0.05: break      # drawing away again: it does not meet
                                if met_:
                                    pe_, k2_, b2_, l2_ = ext_[-1]
                                    ep_ = np.array([e_[0] for e_ in ext_]); ep_[-1] = ep_[-1] + F_.right[k2_] * (b2_ - l2_)          # the last point exactly on our track
                                    ey_ = np.array([F_.rail[e_[1]] for e_ in ext_]); eg_ = ground(ep_); n_ = len(ext_)
                                    def grow_(arr_, vals_): return np.concatenate([np.asarray(vals_)[::-1], arr_]) if end == 0 else np.concatenate([arr_, np.asarray(vals_)])
                                    pts = np.vstack([ep_[::-1], pts]) if end == 0 else np.vstack([pts, ep_])
                                    y = grow_(y, ey_); g = grow_(g, np.where(np.isnan(eg_), g[end], eg_)); code = grow_(code, np.full(n_, code[end])); steel = grow_(steel, np.full(n_, steel[end])); wj = grow_(wj, np.ones(n_))
                                    kk, dd = locate(pts); snapped[end] = True
                                    continue
                            shift = F_.right[ke] * (best_ - la_)
                            dist = (np.arange(len(pts)) if end == 0 else np.arange(len(pts))[::-1]) * PITCH
                            u_ = np.clip(1 - dist / 30.0, 0, 1); u_ = u_ * u_ * (3 - 2 * u_)
                            pts = pts + shift[None, :] * u_[:, None]; y = y * (1 - u_) + F_.rail[ke] * u_; wj = np.maximum(wj, u_); snapped[end] = True
                    st_ = steel | ((y - g > 2.5) & (code != 3) & (code != 4))
                    # North of Howard the Evanston 'L' and the yard leads stood on fill with concrete walls,
                    # crossing our cut on one span: steel only over our track bed, the rest an embankment.
                    # Nowhere may a bent's columns stand in our track bed (flag 512: a span, no bents).
                    kk_, dd_ = locate(pts); sk_ = kk_ * STEP
                    # A track that crosses our bed is on its span until it is 12 m clear of our outermost track on EACH side. The band was 12 m
                    # either side of our northbound track alone, so that west of our southbound track a bridge's abutment stood 0.4 to 8 m
                    # from that track's middle: at 16.95 and 16.98 mi, 2.0 to 2.7 m, in the side of a southbound train (the owner, 26
                    # December 2026). So, north of Howard, each stretch of a track inside the old band is carried on along that track as
                    # far as it lies within the wider one. (Only a track that crosses: one that runs beside our cut 12 to 16 m off was
                    # never in the band and keeps its fill and its walls. On the 'L' south of Howard the band is as it was.)
                    over_ = dd_ < 12.0
                    la_ = np.einsum('ij,ij->i', pts - line[kk_], right_[kk_])      # (how far to the right of our northbound track: dd_ is the distance alone)
                    wide_ = (la_ < 12.0) & (la_ > np.minimum(tracks[kk_, 3], 0.0) - 12.0) & (sk_ > meta['howard']) & (y - rail_y[kk_] > 3.5)      # (and only where it is a bridge: well above our rails)
                    for i_ in range(1, len(pts)):
                        if over_[i_ - 1] and wide_[i_]: over_[i_] = True
                    for i_ in range(len(pts) - 2, -1, -1):
                        if over_[i_ + 1] and wide_[i_]: over_[i_] = True
                    if not j1: over_[:] = False
                    fill_ = (sk_ > meta['howard'] - 100) & (sk_ < meta['howard'] + 2000) & ~over_
                    if not j1: fill_[:] = False
                    if j2: kq_, dq_ = f_locate(EV, pts); fill_ = fill_ & ~((dq_ < dd_) & (EV.s[kq_] >= EV.howard + 2000))      # (beside the Evanston line beyond its own fill, that line's rule: a track is nearer it than ours there)
                    st_ = st_ & ~fill_
                    st_ = st_ | (over_ & (y - rail_y[kk_] > 3.5))      # any track well above our rails where it crosses our bed is on a span
                    walled_ = fill_ & (np.abs(dd_) < 30.0)          # beside our cut the fill stands behind concrete walls (flag 1024), not slopes into it
                    if j2:                                           # (and the same beside the Evanston line, where a track is nearer it than ours)
                        nr_ = (dq_ < dd_) | (not j1); over2_ = dq_ < 12.0
                        fill2_ = nr_ & (EV.s[kq_] < EV.howard + 2000) & ~over2_
                        st_ = st_ & ~fill2_
                        st_ = st_ | (over2_ & (y - EV.rail[kq_] > 3.5))
                        walled_ = walled_ | (fill2_ & (dq_ < 30.0)); over_ = over_ | over2_
                    if own_ is not None: st_[:] = False              # a line's own roadbed is fill and cut, as that line has it
                    ed_ = np.minimum(d, d2) if j2 else d
                    r_ = Run([pts, y, st_.astype(int) + 4 * (code == 3) + 512 * (st_ & over_) + 1024 * walled_, wj, snapped, [int(code[0]), int(code[-1])], [float(ed_[a0]), float(ed_[a1 - 1])]])
                    r_.own = own_; r_.keep = id(p) in CERA_KEEP; runs.append(r_)
                    if own_ is not None: r_[2] = r_[2] | (OWN_MAIN if own_ is MAIN else OWN_EV)
            i = j
    return runs
def make_warp(seen):
    W_ = np.zeros((len(line), 4)); n_ = np.zeros((len(line), 4))
    for c_, k_, dl_ in seen:
        np.add.at(W_[:, c_], k_, dl_); np.add.at(n_[:, c_], k_, 1)
    for c_ in range(4):
        have_ = n_[:, c_] > 0
        if not have_.any(): continue
        v_ = np.where(have_, W_[:, c_] / np.maximum(n_[:, c_], 1), 0.0); ix_ = np.nonzero(have_)[0]
        full_ = np.interp(np.arange(len(line)), ix_, v_[ix_])
        gap_ = np.abs(np.arange(len(line)) - ix_[np.clip(np.searchsorted(ix_, np.arange(len(line))), 0, len(ix_) - 1)])       # stations to the next one known
        gap2_ = np.abs(np.arange(len(line)) - ix_[np.clip(np.searchsorted(ix_, np.arange(len(line))) - 1, 0, len(ix_) - 1)])
        full_ = full_ * np.clip(1 - (np.minimum(gap_, gap2_) * STEP - 40) / 60.0, 0, 1)       # carried 40 m past what is known, gone by 100 m
        W_[:, c_] = smooth(full_, 2.0)
    return W_
# Where our line turns a sharp corner (Tower 18, Lake and Wells Streets: a 90 ft curve) the map's
# tracks are NOT moved onto ours. Outside the curve the map's track and ours are the same line;
# through it ours is a longer, eased curve, which leaves the straight some metres before the
# map's switch and so lies a metre or two inside the map's straight track at the switch. That is
# not an error to correct: the map's straight track there is the straight track. Moved over to
# our curve it got a jog just where it should run dead straight across the junction. So within
# 30 m of any curve of ours sharper than 80 m radius nothing is shifted, and a track that runs
# straight on from ours is carried back along its own line to where it meets our track (below).
_hd = np.unwrap(np.arctan2(tan_[:, 0], -tan_[:, 1]))
SHARP = np.abs(np.gradient(_hd)) / STEP > 1 / 80.0
SHARP = np.convolve(SHARP.astype(float), np.ones(13), 'same') > 0                               # and 30 m either side
_kc = int(10300 / STEP); T18_J = line[_kc]
_ch = []
for p_, br_ in chains:
    # Simplified: the scissors crossovers the map has beside Tower 18 (between our own two tracks,
    # within 130 m of the junction) are left out. Whether they were there in 1950 is not known.
    if len(p_) >= 2 and (br_ >= 4).all() and np.linalg.norm(p_.mean(0) - T18_J) < 130:
        ke_, _ = locate(p_[[0, -1]]); le_ = ((p_[[0, -1]] - line[ke_]) * right_[ke_]).sum(1)
        if all(min(abs(l_ - x_) for x_ in TRK_ALL[k_] if x_ < 900) < 2.6 for l_, k_ in zip(le_, ke_)): continue
    _ch.append((p_, br_))
chains = _ch
# Which track at a switch is the straight one. Where several of the map's tracks end at one point,
# the one that runs most nearly along our line there is the through track: it alone is joined to
# our track (carried back along its own line); the others leave IT, at the point where they end.
# Tracks that will be dropped as the map's copies of ours are not counted.
def _gone(p_, br_):
    if id(p_) in OWN_OF: return False
    q_, b_ = resample(p_, br_); k_, d_ = locate(q_)
    t_ = np.gradient(q_, axis=0); t_ /= np.maximum(np.linalg.norm(t_, axis=1), 1e-9)[:, None]
    al_ = np.abs((t_ * tan_[k_]).sum(1)) > 0.94
    if (on_route(q_, 1.2) & (b_ > 0) & al_ & (b_ < 4)).all(): return True
    if EV is not None:                                                   # (the map's copy of the Evanston line's own tracks)
        ke_, _ = f_locate(EV, q_)
        if (f_on_route(EV, q_, 2.4) & (np.abs((t_ * EV.tan[ke_]).sum(1)) > 0.94) & (b_ < 4)).all(): return True
    if (b_ > 0).all() and (b_ < 4).all() and 2 <= len(q_) and len(q_) * PITCH < 90 and SHARP[k_].any():
        lq_ = ((q_ - line[k_]) * right_[k_]).sum(1)
        if any((TRK_ALL[k_, c_] < 900).all() and abs(lq_[0] - TRK_ALL[k_[0], c_]) < 3.2 and abs(lq_[-1] - TRK_ALL[k_[-1], c_]) < 3.2 and (np.abs(lq_ - TRK_ALL[k_, c_]) < 6.0).all() for c_ in range(4)): return True
    if (b_ > 0).all() and (b_ < 4).all() and al_.mean() >= 0.6:
        lq_ = ((q_ - line[k_]) * right_[k_]).sum(1)
        return any((TRK_ALL[k_, c_] < 900).all() and (np.abs(lq_ - TRK_ALL[k_, c_]) < 3.2).all() for c_ in range(4))
    return False
_node = {}
for ci_, (p_, br_) in enumerate(chains):
    if len(p_) < 2 or _gone(p_, br_): continue
    for e_, (a_, b_) in enumerate(((0, 1), (-1, -2))):
        t_ = p_[a_] - p_[b_]; t_ /= max(np.linalg.norm(t_), 1e-9); k_, dk_ = locate(p_[a_][None]); tn_ = tan_[int(k_[0])]
        if EV is not None:
            ke_, de_ = f_locate(EV, p_[a_][None])
            if de_[0] < dk_[0]: tn_ = EV.tan[int(ke_[0])]                 # (along the line it is nearer)
        _node.setdefault((round(float(p_[a_, 0]), 1), round(float(p_[a_, 1]), 1)), []).append((-abs(float(t_ @ tn_)), ci_, e_))
THROUGH = set()
for mem_ in _node.values():
    mem_.sort(); THROUGH.add((mem_[0][1], mem_[0][2]))
_seen = []; build_runs(_seen); WARP = make_warp(_seen)
WARP = WARP * (1 - smooth(SHARP.astype(float), 2.0))[:, None]
print('the map\'s tracks against ours: %d lengths found; shift up to %.1f m (ours), %.1f m (southbound); none within %d m of sharp curves' % (len(_seen), np.abs(WARP[:, 0]).max(), np.abs(WARP[:, 3]).max(), int(SHARP.sum() * STEP)))
runs = build_runs(None)
# Elevated lines of 1950 since taken down (data/old_l_1950.json): built from the tracks they joined
import old_l
def _unproj(p): return (meta['lat0'] + math.degrees(-p[1] / meta['RM']), meta['lon0'] + math.degrees(p[0] / (meta['RN'] * coslat)))
_old = old_l.add(runs, {'LDIR': LDIR, 'proj': proj, 'unproj': _unproj, 'ground': ground, 'roll': roll, 'smooth': smooth, 'PITCH': PITCH, 'ROOT': ROOT, 'line': line, 'tracks': tracks, 'tan': tan_, 'right': right_, 'rail_y': rail_y, 'STEP': STEP, 'meta': meta})
runs += _old
# The North Shore Line's own other lines inside the strip (data/nsl_branches_1950.json): the Shore Line, the East Line, the Mundelein branch
import nsl_branches
runs += [] if LINE else nsl_branches.add(runs, {'proj': proj, 'unproj': _unproj, 'ground': ground, 'roll': roll, 'smooth': smooth, 'PITCH': PITCH, 'ROOT': ROOT, 'line': line, 'tracks': tracks, 'tan': tan_, 'right': right_, 'rail_y': rail_y, 'STEP': STEP, 'meta': meta})
# The 'L''s Wilson Avenue yard in June 1950 (data/wilson_yard_1950.json): the shop's tracks and its storage yard on steel at our level, the ramp, Lower Wilson
import wilson_yard
runs += [] if LINE else wilson_yard.add(runs, {'proj': proj, 'ground': ground, 'PITCH': PITCH, 'ROOT': ROOT, 'line': line, 'rail_y': rail_y, 'tan': tan_, 'right': right_})
# The North Shore's freight trackage of June 1950 (data/pettibone_yard_1950.json and the other places' files, tools/freight_tracks.py): Pettibone Yard and the
# West Line cut-off, the interchange tracks, the team yards, the Nash plant's sidings, the mapped spurs. Explicit runs, as the Wilson yard's.
import freight_tracks
runs += [] if LINE else freight_tracks.add(runs, {'proj': proj, 'PITCH': PITCH, 'ROOT': ROOT, 'line': line, 'tracks': tracks, 'rail_y': rail_y, 'tan': tan_, 'right': right_, 'STEP': STEP})
# Howard yard in June 1950 (data/howard_yard_1950.json, tools/howard_yard.py): the two ladders, the nine stubs north and south of them, the loop track of
# February 1950 under the Evanston tracks. Explicit runs, as the Wilson yard's. And the Evanston line's own track on its span over the loop track and Chicago Avenue.
if _HWY['ev'] is not None:
    runs += howard_yard.add(runs, _HWY)
    print('Howard yard: the Evanston line\'s own track on its span over the loop track and Chicago Avenue: %d points' % howard_yard.spans(runs, _HWY, lambda r_: getattr(r_, 'own', None) is EV))
_ol = json.load(open(os.path.join(LDIR, 'old_l.json')))
with open(os.path.join(ROOT, 'src/gen/old_stations.cpp') if not LINE else os.devnull, 'w') as _f:
    _f.write('// Generated by tools/build_branches.py (tools/old_l.py): platforms of the old elevated lines. Do not edit.\n#include "../scene.h"\n')
    _rows = []
    for ax_, az_, bx_, bz_, y_, hw_, fl_ in _ol.get('platforms', []):
        kk_, _d = locate(np.array([[(ax_ + bx_) / 2, (az_ + bz_) / 2]])); _rows.append('  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %d, %d},\n' % (ax_, az_, bx_, bz_, y_, hw_, int(min(kk_[0] * STEP / SECTION, NSEC - 1)), fl_))
    _f.write('extern const ScenePlat OLD_PLATS[] = {\n' + ''.join(_rows) + '  {0, 0, 0, 0, 0, 0, -1, 0}\n};\nextern const int NOLD_PLATS = %d;\n' % len(_rows))
    _o = _ol.get('own', {}).get('outer', [0, 0, 0])
    _f.write('// where the outer pair of tracks stands its full distance outside ours (from, to along the line; the distance): the platforms there are theirs\nextern const float OUTER_PAIR[3] = {%.1ff, %.1ff, %.2ff};\n' % tuple(_o))
    _f.write('// Roosevelt Road\'s centre track: its switches from the southbound track and to our northbound (from, to along the line), its distance from ours, and how far it runs between the tracks (from, to)\nextern const float ROOSEVELT_POCKET[5] = {%.1ff, %.1ff, %.2ff, %.1ff, %.1ff};\n' % tuple(_ol.get('own', {}).get('pocket', [0, 0, 0, 0, 0])))
    _inc = _ol.get('incline', {}); _pp = _inc.get('portal', [0, 0, 0, 0, -1, 0])
    _kp, _ = locate(np.array([_pp[:2]]))
    _f.write('// the subway portal at 13th Street: where (x, z), top of rail, the way in (x, z), half the distance between its two tracks, section\nextern const float SUBWAY_PORTAL[7] = {%.2ff, %.2ff, %.2ff, %.4ff, %.4ff, %.3ff, %d};\n' % (tuple(_pp) + (int(min(_kp[0] * STEP / SECTION, NSEC - 1)) if _inc else -1,)))
    _f.write('// along our line, where the incline comes down between our two tracks: each stands on bents of its own there\nextern const float SPLIT_BENTS[2] = {%.1ff, %.1ff};\n' % tuple(_inc.get('split', [0, 0])))
print('old L: %d platforms, trains call at %d stations' % (len(_ol.get('platforms', [])), len(_ol.get('stations', []))))
# ---- the Loop is one structure at one level ----
# Our own southbound track round the Loop (the route's `alt` line, down Wells and along Van Buren) is drawn at our rails'
# height; the map's tracks beside it stood at theirs by the elevation data, about a metre lower, so the Inner track lay a
# step below the Outer and the trains on them at two levels. Steel track within 20 m of that line takes its height, easing
# to its own by 70 m off.
_gen = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
_am = re.search(r'static const float alt\[\] = \{(.*?)\};', _gen, re.S)
if _am:
    _A = np.array([float(x_) for x_ in re.findall(r'-?[\d.]+', _am.group(1))]).reshape(-1, 3)
    _u = np.linspace(0, len(_A) - 1, len(_A) * 6); _A = np.column_stack([np.interp(_u, np.arange(len(_A)), _A[:, c_]) for c_ in range(3)])
    _at = cKDTree(_A[:, [0, 2]]); _nl = 0
    for r_ in runs:
        d_, j_ = _at.query(r_[0])
        if d_.min() > 70: continue
        w_ = np.clip((70.0 - d_) / 50.0, 0, 1); w_ = w_ * w_ * (3 - 2 * w_) * ((np.asarray(r_[2]) & 1) > 0)
        r_[1] = np.asarray(r_[1], float) * (1 - w_) + _A[j_, 1] * w_; _nl += int((w_ > 0).sum())
    print('Loop tracks brought to the level of our southbound line: %d points' % _nl)
# ---- at a switch, the straighter pair is the through track ----
# Today's map often draws a siding and the stub beyond its switch as one line, bent where the lead from the main track
# comes in (19.3 mi: lead and siding in line, the stub off at an angle, drawn as a bent siding with the lead butting into the
# bend). Where a length ends at a bend of another, and is more nearly in line with one half of it than the two halves
# are with each other, it is joined to that half as the through track, and the other half ends on it (to be curved in below).
def _dirv(p_, i_, j_):
    v_ = p_[j_] - p_[i_]; return v_ / max(float(np.linalg.norm(v_)), 1e-9)
def _cut(r_, sl_, rev_=False):
    a_ = [np.asarray(r_[q_])[sl_] for q_ in (0, 1, 2, 3)]
    return [x_[::-1] for x_ in a_] if rev_ else a_
_vp = np.vstack([r_[0] for r_ in runs]); _vo = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)])
_vl = np.concatenate([np.arange(len(r_[0])) for r_ in runs]); _vt = cKDTree(_vp); _done = set(); _nrep = 0
for ri_ in range(len(runs)):
    R_ = runs[ri_]
    if ri_ in _done or len(R_[0]) < 5 or getattr(R_, 'own', None) is not None: continue
    for end_ in (0, 1):
        if ri_ in _done: break
        nR_ = len(R_[0]); e_ = 0 if end_ == 0 else nR_ - 1
        hit_ = [j_ for j_ in _vt.query_ball_point(R_[0][e_], 0.6) if _vo[j_] != ri_ and int(_vo[j_]) not in _done]
        if not hit_: continue
        hi_ = int(_vo[hit_[0]]); H_ = runs[hi_]; k_ = int(_vl[hit_[0]]); nH_ = len(H_[0])
        if k_ < 3 or k_ > nH_ - 4 or getattr(H_, 'own', None) is not None: continue
        rin_ = _dirv(R_[0], 3 if end_ == 0 else nR_ - 4, e_)
        fwd_ = _dirv(H_[0], k_, k_ + 3); back_ = _dirv(H_[0], k_, k_ - 3)
        thru_ = float(-back_ @ fwd_); ca_ = float(rin_ @ fwd_); cb_ = float(rin_ @ back_)
        if thru_ > math.cos(math.radians(2.5)) or max(ca_, cb_) < thru_ + 0.0008 or max(ca_, cb_) < 0.9: continue
        Ra_ = _cut(R_, slice(None), end_ == 0); fR_ = 1 - end_                 # R with the junction last; fR_: which of its ends is the far one
        if ca_ >= cb_: Ka_ = _cut(H_, slice(k_, None)); fK_ = 1; Oa_ = _cut(H_, slice(None, k_ + 1)); fO_ = 0; o_far_first = True
        else: Ka_ = _cut(H_, slice(None, k_ + 1), True); fK_ = 0; Oa_ = _cut(H_, slice(k_, None)); fO_ = 1; o_far_first = False
        T_ = [np.concatenate([Ra_[q_][:-1], Ka_[q_]]) for q_ in range(4)] + [[R_[4][fR_], H_[4][fK_]], [R_[5][fR_], H_[5][fK_]], [R_[6][fR_], H_[6][fK_]]]
        O_ = Oa_ + ([[H_[4][fO_], False], [H_[5][fO_], H_[5][fO_]], [H_[6][fO_], H_[6][fO_]]] if o_far_first else [[False, H_[4][fO_]], [H_[5][fO_], H_[5][fO_]], [H_[6][fO_], H_[6][fO_]]])
        runs[ri_] = T_; runs[hi_] = O_; _done.add(ri_); _done.add(hi_); _nrep += 1
print('switches where the straighter pair was made the through track: %d' % _nrep)
# ---- switches are curves ----
# A track does not leave another at an angle, as today's map draws it (a straight line off the main
# at the angle of the frog), nor does a crossover run straight across from track to track. A
# turnout leaves along the track it leaves, bends away, and (a crossover) bends back to come in
# along the other track. So wherever a length of track ends on another track (one of ours, or
# another length), its first EASE metres are redrawn as a curve that starts along that track and
# comes round to the length's own direction; a length under 60 m joined at both ends (a crossover,
# a connecting curve at a junction) is redrawn whole, as one curve from the line of the first
# track to the line of the second. The curve is a cubic; the points keep their number and order.
EASE = 24.0
_allp = np.vstack([r_[0] for r_ in runs]); _own = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)])
_loc = np.concatenate([np.arange(len(r_[0])) for r_ in runs]); _rtree = cKDTree(_allp)
def _tan_at(pts_, i_):
    t_ = pts_[min(i_ + 1, len(pts_) - 1)] - pts_[max(i_ - 1, 0)]
    return t_ / max(float(np.linalg.norm(t_)), 1e-9)
def _leaves_along(ri_, end_):
    # the direction of the track this end lies on, pointing into the length; None if it lies on none
    r_ = runs[ri_]; pts_ = r_[0]; e_ = 0 if end_ == 0 else len(pts_) - 1
    own_ = pts_[1] - pts_[0] if end_ == 0 else pts_[-2] - pts_[-1]; own_ = own_ / max(float(np.linalg.norm(own_)), 1e-9)
    cands_ = []
    k_, _d = locate(pts_[e_][None]); k_ = int(k_[0]); l_ = float((pts_[e_] - line[k_]) @ right_[k_])
    if abs(float((pts_[e_] - line[k_]) @ tan_[k_])) < 6 and min(abs(l_ - x_) for x_ in TRK_ALL[k_] if x_ < 900) < 0.35: cands_.append(tan_[k_])
    if EV is not None:                                                   # ... or on one of the Evanston line's own tracks
        ke_, _ = f_locate(EV, pts_[e_][None]); ke_ = int(ke_[0]); re_ = pts_[e_] - EV.line[ke_]; le_ = float(re_ @ EV.right[ke_])
        if abs(float(re_ @ EV.tan[ke_])) < 6 and min(abs(le_ - x_) for x_ in [0.0] + [float(v_) for v_ in EV.tracks[ke_] if v_ < 900]) < 0.35: cands_.append(EV.tan[ke_])
    for j_ in _rtree.query_ball_point(pts_[e_], 0.6):
        if _own[j_] != ri_: cands_.append(_tan_at(runs[_own[j_]][0], int(_loc[j_])))
    # and where it ends on another track between two of that track's points (they stand 7.6 m apart): along that piece
    for j_ in _rtree.query_ball_point(pts_[e_], PITCH + 1.0):
        if _own[j_] == ri_: continue
        q_ = runs[_own[j_]][0]; i_ = int(_loc[j_])
        for a_, b_ in ((i_ - 1, i_), (i_, i_ + 1)):
            if a_ < 0 or b_ >= len(q_): continue
            d_ = q_[b_] - q_[a_]; L2_ = float(d_ @ d_); w_ = pts_[e_] - q_[a_]
            if L2_ < 1e-9: continue
            if -0.05 <= float(w_ @ d_) / L2_ <= 1.05 and abs(float(d_[0] * w_[1] - d_[1] * w_[0])) / math.sqrt(L2_) < 0.6: cands_.append(d_ / math.sqrt(L2_))
    best_, bc_ = None, 0.8
    for c_ in cands_:
        cs_ = float(c_ @ own_)
        if abs(cs_) > bc_: bc_ = abs(cs_); best_ = c_ * (1.0 if cs_ > 0 else -1.0)
    return best_
def _cubic(p0_, t0_, p1_, t1_, u_):
    chord_ = float(np.linalg.norm(p1_ - p0_)); turn_ = math.acos(max(-1.0, min(1.0, float(t0_ @ t1_))))
    m_ = chord_ * (1 + 0.17 * turn_ / (math.pi / 2))                       # (a quarter turn drawn so is close to an arc of a circle)
    u_ = np.asarray(u_)[:, None]; u2_ = u_ * u_; u3_ = u2_ * u_
    return p0_ * (2 * u3_ - 3 * u2_ + 1) + t0_ * m_ * (u3_ - 2 * u2_ + u_) + p1_ * (-2 * u3_ + 3 * u2_) + t1_ * m_ * (u3_ - u2_)
_plans = []
for ri_, r_ in enumerate(runs):
    pts_ = r_[0]; n_ = len(pts_)
    if n_ < 3 or getattr(r_, 'own', None) is not None: continue
    arc_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts_, axis=0), axis=1))]); L_ = float(arc_[-1])
    d0_, d1_ = _leaves_along(ri_, 0), _leaves_along(ri_, -1)
    new_ = pts_.copy()
    if d0_ is not None and d1_ is not None and L_ <= 60:
        new_ = _cubic(pts_[0], d0_, pts_[-1], -d1_, arc_ / L_)
    else:
        if d0_ is not None:
            K_ = int(np.clip(np.searchsorted(arc_, min(EASE, L_ * 0.5)), 2, n_ - 1))
            new_[:K_ + 1] = _cubic(pts_[0], d0_, pts_[K_], _tan_at(pts_, K_), arc_[:K_ + 1] / arc_[K_])
        if d1_ is not None:
            K_ = int(np.clip(n_ - 1 - np.searchsorted(L_ - arc_[::-1], min(EASE, L_ * 0.5)), 0, n_ - 3))
            new_[K_:] = _cubic(pts_[K_], _tan_at(pts_, K_), pts_[-1], -d1_, (arc_[K_:] - arc_[K_]) / max(L_ - arc_[K_], 1e-9))
    mv_ = float(np.linalg.norm(new_ - pts_, axis=1).max())
    if 0.02 < mv_ <= 3.5: _plans.append((ri_, new_, mv_))
for ri_, new_, mv_ in _plans: runs[ri_][0] = new_
print('switches drawn as curves: %d lengths reshaped, moved up to %.1f m' % (len(_plans), max([m_ for _, _, m_ in _plans] + [0])))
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
        runs.append([q, rail_y[kk], np.ones(len(q), int), np.ones(len(q)), [True, True], [2, 2], [0.0, 0.0]])
# where tracks meet end to end they meet at one height: each end eases to the junction's over 60 m
junc = {}
for r_ in runs:
    for end in (0, -1): junc.setdefault((round(r_[0][end, 0]), round(r_[0][end, 1])), []).append((r_, end))
for key, mem in junc.items():
    if len(mem) < 2: continue
    hard = [(r_, e) for r_, e in mem if not (r_[2][e] & 4) or r_[3][e] > 0.5]      # members whose height here is their own, not the ground's
    if not hard: continue                                                        # yard track to yard track: both lie on the ground
    Y = float(np.mean([r_[1][e] for r_, e in hard]))
    ownm = [(r_, e) for r_, e in mem if getattr(r_, 'own', None) is not None]
    if ownm: Y = float(np.mean([r_[1][e] for r_, e in ownm]))                   # (a line's own track gives the height: the others come to it)
    for r_, e in mem:
        if getattr(r_, 'own', None) is not None: continue
        n_ = len(r_[0]); dist = (np.arange(n_) if e == 0 else np.arange(n_)[::-1]) * PITCH
        u = np.clip(1 - dist / 60.0, 0, 1); u = u * u * (3 - 2 * u)
        r_[1] = r_[1] * (1 - u) + Y * u
        if r_[2][e] & 4: r_[3] = np.maximum(r_[3], u)
# A yard is level: its tracks lie on one plane, not each on the ground under it (which left every
# track on its own little bank at its own height). Each point of a yard track is set at the middle
# height of all the yard track within 60 m of it, eased along the track; where a yard track nears
# the route it still comes to the route's rails, as before. The ground is cut and the bed filled
# to them when the world is built.
_yp = []; _ye = []
for ri_, r_ in enumerate(runs):
    ym_ = (r_[2] & 4) > 0
    if not ym_.any(): continue
    g_ = ground(r_[0]); g_ = np.where(np.isnan(g_), r_[1] - 0.42, g_); eff_ = r_[3] * r_[1] + (1 - r_[3]) * (g_ + 0.42)      # where the world would put it: its own height by its weight, else on the ground
    r_.append(eff_)
    _yp.append(r_[0][ym_]); _ye.append(eff_[ym_])
if _yp:
    _yp = np.vstack(_yp); _ye = np.concatenate(_ye); _yt = cKDTree(_yp)
    for r_ in runs:
        ym_ = (r_[2] & 4) > 0
        if not ym_.any(): continue
        eff_ = r_.pop()
        lvl_ = np.array([np.median(_ye[_yt.query_ball_point(q_, 60.0)]) if m_ else e_ for q_, m_, e_ in zip(r_[0], ym_, eff_)])
        lvl_ = smooth(lvl_, 4.0)
        w0_ = np.where(ym_, np.clip(r_[3], 0, 1), 0)                             # near the route: its rails' height, by the weight already found
        r_[1] = np.where(ym_, lvl_ * (1 - w0_) + r_[1] * w0_, r_[1])
        r_[3] = np.where(ym_, 1.0, r_[3])
    print('yard track levelled: %.1f km' % (len(_yp) * PITCH / 1000))
# A track of a district that has a level of its own (tools/districts_1950.py: the Milwaukee Road's way to its Union Depot, which climbed from the valley to Clybourn
# Street in a trench where an expressway's ramps have been heaped up since): that level, whatever lies there today. The ground is cut to it when the world is built.
for _nm, _q, _yq, _sq, _s0q in districts_1950.levels(ROOT, proj):
    _t = cKDTree(_q); _n = 0
    for r_ in runs:
        d_, j_ = _t.query(r_[0]); on_ = d_ < 1.0
        if on_.sum() < 3: continue
        u_ = np.where(on_, np.clip((_sq[j_] - _s0q) / 40.0 + (_s0q <= 0), 0, 1), 0.0); u_ = u_ * u_ * (3 - 2 * u_)      # (from the map's own way on to it over 40 m)
        r_[1] = np.asarray(r_[1], float) * (1 - u_) + _yq[j_] * u_; r_[3] = np.maximum(np.asarray(r_[3], float), u_); r_[2] = np.where(u_ > 0, np.asarray(r_[2]) & ~3, r_[2]); _n += int((u_ > 0).sum())
    print('a level of its own: %s, %d points, rails %.1f to %.1f' % (_nm, _n, _yq.min(), _yq.max()))
# Stray pieces: a short length of track that touches nothing else is a scrap of the map, not a railway
_allp = np.vstack([r_[0] for r_ in runs]); _own = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)]); _alltree = cKDTree(_allp)
def _touches(ri, pt): return any(_own[i_] != ri for i_ in _alltree.query_ball_point(pt, 4.0))
_n0 = len(runs)
runs = [r_ for ri, r_ in enumerate(runs) if getattr(r_, 'own', None) is not None or len(r_[0]) * PITCH >= 200 or r_[4][0] or r_[4][1] or _touches(ri, r_[0][0]) or _touches(ri, r_[0][-1])]
print('stray pieces left out:', _n0 - len(runs))
# Stubs: a short length (under 200 m) that leaves another track and ends in mid-air, and is not a
# siding, spur or yard track (those end at a bumping post), is the stump of something the rules
# above took away (at 21.0 mi the link to today's spread southbound track): a switch to nowhere.
_allp = np.vstack([r_[0] for r_ in runs]); _own = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)]); _alltree = cKDTree(_allp)
def _free(ri, e): return not runs[ri][4][e] and not _touches(ri, runs[ri][0][0 if e == 0 else -1])
_n0 = len(runs)
runs = [r_ for ri, r_ in enumerate(runs) if getattr(r_, 'keep', False) or getattr(r_, 'own', None) is not None or not (len(r_[0]) * PITCH < 200 and (_free(ri, 0) != _free(ri, 1)) and 3 not in r_[5] and not (r_[2] & 4).any())]
print('stubs to nowhere left out:', _n0 - len(runs))
# Vestiges: a group of tracks joined only to one another, that neither meets the route nor
# amounts to a railroad in its own right (under 800 m of track in all), leads nowhere: left out.
_allp = np.vstack([r_[0] for r_ in runs]); _own = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)]); _alltree = cKDTree(_allp)
_par = list(range(len(runs)))
def _find(a):
    while _par[a] != a: _par[a] = _par[_par[a]]; a = _par[a]
    return a
for ri, r_ in enumerate(runs):
    for end in (0, -1):
        for i_ in _alltree.query_ball_point(r_[0][end], 4.0):
            if _own[i_] != ri: _par[_find(ri)] = _find(int(_own[i_]))
_len = {}; _meets = {}
for ri, r_ in enumerate(runs):
    c_ = _find(ri); _len[c_] = _len.get(c_, 0) + len(r_[0]) * PITCH
    _meets[c_] = _meets.get(c_, False) or r_[4][0] or r_[4][1] or min(r_[6]) < 14
_n0 = len(runs)
runs = [r_ for ri, r_ in enumerate(runs) if getattr(r_, 'own', None) is not None or _meets[_find(ri)] or _len[_find(ri)] >= 800]
print('vestiges left out: %d pieces' % (_n0 - len(runs)))
# Laid across the roadbed since: north of Howard our line is today a path or nothing, and here and there today's map has a
# short connecting track curving right across where our two tracks lay (42.76 mi, at North Chicago Junction: 320 m of spur
# from one side of the line to the other, at our rail height, ending at nothing either way). No such track could have lain
# across a double-track main line in 1950 without an interlocking, and the railroads that did cross us are long lines.
def _laid_across(r_):
    q_ = r_[0]
    if len(q_) * PITCH >= 500 or len(q_) < 3: return False
    k_, d_ = locate(q_)
    if (k_ * STEP).min() < meta['howard'] + 1500: return False
    lat_ = ((q_ - line[k_]) * right_[k_]).sum(1) + 1.8
    x_ = np.nonzero((lat_[:-1] * lat_[1:] < 0) & (d_[:-1] < 12))[0]
    # (a crossover between two of our own tracks, or ours and a passing track, reaches only from one track to the next)
    return len(x_) > 0 and lat_.min() < -10.0 and lat_.max() > 10.0 and bool((np.abs(r_[1][x_] - rail_y[k_[x_]]) < 1.2).all())
# (Only a piece that joins no other track at either end: at South Upton the Chicago & North Western did cross us at grade,
# under the interlocking there, and the map's piece of it across our bed runs on into its own tracks both ways.)
_ap0 = np.vstack([r_[0] for r_ in runs]); _ow0 = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)]); _at0 = cKDTree(_ap0)
def _alone(ri, r_): return not (r_[4][0] or r_[4][1]) and not any(_ow0[i_] != ri for e_ in (0, -1) for i_ in _at0.query_ball_point(r_[0][e_], 4.0))
_n0 = len(runs)
_gone = [ri for ri, r_ in enumerate(runs) if _laid_across(r_) and _alone(ri, r_)]
for ri in _gone:
    r_ = runs[ri]
    if True: k_, d_ = locate(r_[0]); print('  laid across: s %d..%d, %d m, %.1f m from our line at nearest, flags %s' % (k_.min() * STEP, k_.max() * STEP, len(r_[0]) * PITCH, d_.min(), sorted(set(int(f_) for f_ in r_[2]))))
runs = [r_ for ri, r_ in enumerate(runs) if ri not in set(_gone)]
print('short tracks laid across our roadbed since, left out:', _n0 - len(runs))
# Ends that meet nothing: flag 256, drawn with the ballast tapered off; and of those, the ends of
# yard tracks, sidings, spurs and 'L' stubs near the route get a bumping post (flag 128). A
# through line that simply reaches the edge of the map data gets no post.
# The Chicago & North Western's Skokie branch: one freight track beside the North Shore's two,
# on their west side, from where today's map has it near Oakton Street to the county line,
# where its "New Line" comes alongside (CERA track maps 1-3). North of Dempster Street today's
# map has a single roadbed, which is ours; the C&NW's track is put back CNW_OFF to the left,
# outside the overhead's poles and the pole line.
# Its distance from ours: as the Cook County air photograph of 1938 has it (data/cnw_skokie_1950.json: 26.5 m from our northbound track, and
# round the yards at Northfield up to 68 m), since 29 December 2026. Until then an ASSUMED 19 m all the way (CNW_OFF, still used without that file).
CNW_OFF = -19.0      # clear of the pole line, which stands 13.5 m to the left of our northbound track
_cnw = json.load(open(os.path.join(ROOT, 'data/cnw_skokie_1950.json'))) if os.path.exists(os.path.join(ROOT, 'data/cnw_skokie_1950.json')) and not LINE else None
_i0 = int((NORTH_S0 - 245) / STEP); _la = meta['lat0'] + np.degrees(-line[:, 1] / meta['RM'])      # from where the map's track turns in towards ours, 245 m south of Dempster Street
_i1 = int(np.argmax(_la > 42.1515)) if (_la > 42.1515).any() else len(line) - 1
# ... or, when the C&NW's own track is laid from south of Oakton Street as the 1938 air photograph has it (data/oakton_interchange_1950.json,
# 'hand_over'), from where that track comes alongside ours and ends: the two are one line, and this one starts at its full distance.
_ho = None if LINE else freight_tracks.hand_over(ROOT)
if _ho: _i0 = int(round(_ho[0] / STEP)); CNW_OFF = _ho[1]
if _i1 > _i0 + 40:
    ar = np.arange(_i0, _i1); tp = np.clip(np.minimum(ar - _i0, 1e9) * STEP / 80.0, 0, 1) if not _ho else np.ones(_i1 - _i0)
    off_ = CNW_OFF * (0.55 + 0.45 * tp)
    if _cnw and _ho:
        _ct = np.array(_cnw['offsets'], float); off_ = smooth(np.interp(ar * STEP, _ct[:, 0], _ct[:, 1]), 50.0 / STEP)
        off_ = off_ + (CNW_OFF - off_[0]) * np.clip(1 - (ar - _i0) * STEP / 200.0, 0, 1)          # (it starts exactly where the track from Oakton Street ends)
    p_ = line[_i0:_i1] + right_[_i0:_i1] * off_[:, None]
    q_, _f = resample(p_, np.zeros(len(p_), int)); kk_, _d = locate(q_)
    if _cnw:
        # It ends on the first of the New Line's tracks it meets (another railroad's running track of today's map, coming in from the west north
        # of 29.3 mi): the branch joined the New Line there. Until 29 December 2026 it ran on between the New Line's two tracks to the county
        # line, three tracks drawn where two lay.
        _st = [np.asarray(r_[0], float) for r_ in runs if list(r_[5]) == [0, 0] and len(r_[0]) > 40]
        _st = [np.vstack([c_[i_] + (c_[i_ + 1] - c_[i_]) * u_ for i_ in range(len(c_) - 1) for u_ in (0.0, 0.25, 0.5, 0.75)]) for c_ in _st]
        _sp = np.vstack([c_[np.abs(locate(c_)[0] * STEP - 46500.0) < 2500.0] for c_ in _st]) if _st else np.empty((0, 2))
        if len(_sp):
            _dj, _jj = cKDTree(_sp).query(q_); _hit = np.nonzero((_dj < 1.5) & (kk_ * STEP > 45000.0))[0]
            if len(_hit):
                _n = int(_hit[0]); _n = _n + int(np.argmin(_dj[_n:_n + 6]))                          # (the nearest of the next few points: where the two lines cross)
                q_ = np.vstack([q_[:_n], _sp[_jj[_n]][None]]); kk_ = np.append(kk_[:_n], kk_[_n])
                print("the C&NW's track beside ours ends on the New Line's track at s = %.0f (%.2f mi), %.1f m from our northbound track; it was drawn on to s = %.0f" % (kk_[-1] * STEP, kk_[-1] * STEP / 1609.344, float((q_[-1] - line[kk_[-1]]) @ right_[kk_[-1]]), _i1 * STEP))
        print("the C&NW's track beside ours: from s = %.0f, %.1f m from our northbound track, to s = %.0f; at Northfield out to %.1f m (data/cnw_skokie_1950.json)" % (_i0 * STEP, off_[0], kk_[-1] * STEP, off_.min()))
    runs.append([q_, rail_y[kk_] - 0.15, np.zeros(len(q_), int), np.ones(len(q_)), [True, True], [0, 0], [0.0, 0.0]])
# ---- Tower 12 (Wabash Avenue and Van Buren Street): the junction's curves ----
# Each Van Buren track turns onto its own Wabash track both ways: four curves, two leaving each track at one point. The
# southbound line's is laid by tools/build_route.py as a true curve; the other three came through here as the map's
# lines cut and tied to our tracks, of few points and no one radius, and the two that turn south ran on top of one
# another for part of the way. Each is laid again as one circular curve, from the end of its Van Buren track (where it
# has always left it) to the Wabash track it joins, tangent to both: so the inner and outer curves stand a track's
# width apart all the way round, and the two pairs mirror one another about Van Buren Street.
_k12 = int(meta['alt'][0] / STEP) + 9; _J12 = line[_k12]; _R12 = 30.0          # (the inner curves' radius, as in tools/build_route.py)
def _unit(v_): return v_ / max(np.linalg.norm(v_), 1e-9)
def _sm(u_): u_ = min(1.0, max(0.0, u_)); return u_ * u_ * (3 - 2 * u_)
# First the two Van Buren tracks themselves: each runs dead straight up to the point where its curves leave it, on the
# street's own direction from where it is 60 m short of the Wabash tracks (the map bends each about a metre aside as it comes to its curve), and both end
# the same distance short of the Wabash track beside ours: where a 30 m curve onto that track begins.
_tw = tan_[_k12]; _Pw = line[_k12] + right_[_k12] * float(tracks[_k12, 3]); _vb = []      # (run, end, line point, direction, new end, the old points)
for ri_, r_ in enumerate(runs):
    if len(r_[0]) * PITCH <= 150: continue
    for e_ in (0, -1):
        if np.linalg.norm(r_[0][e_] - _J12) > 70: continue
        q_ = r_[0] if e_ == -1 else r_[0][::-1]
        if abs(_unit(q_[-1] - q_[-9]) @ _tw) > 0.5: continue                    # a Wabash track
        # (the street's direction from beyond the tracks' jog by the State Street station, the track's place from this side of it)
        back_ = np.linalg.norm(q_ - q_[-1], axis=1); far_ = (back_ > 150) & (back_ < 230)
        d_ = np.linalg.svd(q_[far_] - q_[far_].mean(0))[2][0]
        if d_ @ (q_[-1] - q_[far_].mean(0)) < 0: d_ = -d_
        c_ = q_[int(np.argmin(np.abs(back_ - 28.0)))].copy()
        ab_ = np.linalg.solve(np.array([[d_[0], -_tw[0]], [d_[1], -_tw[1]]]), _Pw - c_); I_ = c_ + d_ * ab_[0]
        T_ = _R12 / math.tan(math.acos(float(np.clip(abs(d_ @ _tw), 0, 1))) / 2); E_ = I_ - d_ * T_
        a_ = (I_ - q_) @ d_; old_ = q_.copy()
        new_ = np.array([p_ + (c_ + d_ * float((p_ - c_) @ d_) - p_) * _sm((85.0 - x_) / 25.0) for p_, x_ in zip(q_, a_)])
        keep_ = a_ > T_ + 0.4 * PITCH; n_ = int(keep_.sum())
        new_ = np.vstack([new_[keep_], E_])
        def _fit(v_): v_ = np.asarray(v_); v_ = v_ if e_ == -1 else v_[::-1]; v_ = np.concatenate([v_[keep_], v_[keep_][-1:]]); return v_ if e_ == -1 else v_[::-1]
        r_[1] = _fit(r_[1]); r_[2] = _fit(r_[2]); r_[3] = _fit(r_[3]); r_[0] = new_ if e_ == -1 else new_[::-1]
        _vb.append((ri_, e_, c_, d_, E_, old_, I_))
        print('Tower 12: a Van Buren track laid straight to its curves (its end moved %.2f m); they leave it %.1f m from the Wabash track beside ours' % (np.linalg.norm(old_[-1] - E_), T_))
# what joined those tracks near their ends (a crossover between them) goes with them
for ri_, r_ in enumerate(runs):
    if any(ri_ == v_[0] for v_ in _vb) or len(r_[0]) * PITCH > 150 or np.linalg.norm(r_[0][0] - _J12) > 130: continue
    if abs(_unit(r_[0][1] - r_[0][0]) @ _unit(r_[0][-1] - r_[0][-2])) < 0.5: continue        # one of the curves: laid again below
    dv_ = []
    for e_ in (0, -1):
        p_ = r_[0][e_]; mv_ = np.zeros(2)
        for _, _, c_, d_, _, old_, I_ in _vb:
            if np.linalg.norm(old_ - p_, axis=1).min() < 3.0: mv_ = (c_ + d_ * float((p_ - c_) @ d_) - p_) * _sm((85.0 - float((I_ - p_) @ d_)) / 25.0)
        dv_.append(mv_)
    if np.linalg.norm(dv_[0]) + np.linalg.norm(dv_[1]) > 0.02:
        u_ = np.linspace(0, 1, len(r_[0]))[:, None]; r_[0] = r_[0] + dv_[0][None, :] * (1 - u_) + dv_[1][None, :] * u_
        print('Tower 12: a track between the Van Buren tracks moved with them (%.2f and %.2f m at its ends)' % (np.linalg.norm(dv_[0]), np.linalg.norm(dv_[1])))
for ri_, r_ in enumerate(runs):
    pts_ = r_[0]
    if len(pts_) < 4 or len(pts_) * PITCH > 90 or np.linalg.norm(pts_[0] - _J12) > 70 or np.linalg.norm(pts_[-1] - _J12) > 70: continue
    if abs(_unit(pts_[1] - pts_[0]) @ _unit(pts_[-1] - pts_[-2])) > 0.5: continue                       # not a curve from one street into the other
    al_ = [abs(_unit(pts_[1] - pts_[0]) @ tan_[_k12]), abs(_unit(pts_[-1] - pts_[-2]) @ tan_[_k12])]
    wab_ = 0 if al_[0] > al_[1] else -1; vb_ = -1 - wab_                                                 # which end lies on a Wabash track, which on a Van Buren track
    near_ = sorted((float(np.linalg.norm(v_[5][-1] - pts_[vb_])), i_) for i_, v_ in enumerate(_vb))
    if not near_ or near_[0][0] > 4.0: print('Tower 12: a curve whose Van Buren track was not found, left as it was'); continue
    _, _, _, d_, S_, _, _ = _vb[near_[0][1]]
    kw_, _ = locate(pts_[[wab_]]); kw_ = int(kw_[0]); lw_ = float((pts_[wab_] - line[kw_]) @ right_[kw_])
    wl_ = 0.0 if abs(lw_) < 2.1 else float(tracks[_k12, 3])
    Pw_ = line[_k12] + right_[_k12] * wl_; t_ = tan_[_k12]
    ab_ = np.linalg.solve(np.array([[d_[0], -t_[0]], [d_[1], -t_[1]]]), Pw_ - S_); I_ = S_ + d_ * ab_[0]
    r2_ = t_ * (1.0 if kw_ > _k12 else -1.0); r1_ = -d_; T_ = float(ab_[0])
    phi_ = math.acos(float(np.clip(r1_ @ r2_, -1, 1))); R_ = T_ * math.tan(phi_ / 2)
    if not (T_ > 5 and 18 < R_ < 50): print('Tower 12: a curve that would be of %.1f m radius, left as it was' % R_); continue
    C_ = I_ + _unit(r1_ + r2_) * (R_ / math.sin(phi_ / 2)); B_ = I_ + r2_ * T_
    a0_ = math.atan2(S_[1] - C_[1], S_[0] - C_[0]); a1_ = math.atan2(B_[1] - C_[1], B_[0] - C_[0]); da_ = (a1_ - a0_ + math.pi) % (2 * math.pi) - math.pi
    n_ = max(4, int(round(abs(da_) * R_ / PITCH)))
    arc_ = np.array([C_ + R_ * np.array([math.cos(a0_ + da_ * j_ / n_), math.sin(a0_ + da_ * j_ / n_)]) for j_ in range(n_ + 1)])
    if vb_ == 0: arc_ = arc_; 
    else: arc_ = arc_[::-1]
    y_ = r_[1]; st_ = np.asarray(r_[2]).astype(int); wj_ = np.asarray(r_[3], float)
    r_[0] = arc_; r_[1] = np.linspace(float(y_[0]), float(y_[-1]), len(arc_)); r_[2] = np.full(len(arc_), int(np.bincount(st_ & ~(128 | 256)).argmax()), int); r_[3] = np.full(len(arc_), float(np.median(wj_)))
    print('Tower 12: curve of %.1f m radius from the Van Buren track %.1f m from the tracks\' crossing to our %s track, %s' % (R_, T_, 'own' if wl_ == 0 else 'other', 'northwards' if kw_ > _k12 else 'southwards'))
# The fourth curve: the southbound line's own, from the south Van Buren track to the Wabash track beside ours, southwards.
# Trains followed it but no rails lay under it, so the corner showed two curves north and one south. (0.2.27)
_a12 = re.search(r'static const float alt\[\] = \{(.*?)\};', open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read(), re.S)
if _a12 and _vb:
    _al = np.array([float(x_) for x_ in re.findall(r'-?[\d.]+', _a12.group(1))]).reshape(-1, 3)[:, [0, 2]]
    _uu12 = np.linspace(0, 79, 80 * 8); _ad = np.column_stack([np.interp(_uu12, np.arange(80), _al[:80, c_]) for c_ in range(2)])
    _vs = min(_vb, key=lambda v_: float(np.linalg.norm(_ad - v_[4], axis=1).min()))
    d_, S_ = _vs[3], _vs[4]
    Pw_ = line[_k12] + right_[_k12] * float(tracks[_k12, 3]); t_ = tan_[_k12]
    ab_ = np.linalg.solve(np.array([[d_[0], -t_[0]], [d_[1], -t_[1]]]), Pw_ - S_); I_ = S_ + d_ * ab_[0]
    r2_ = -t_; r1_ = -d_; T_ = float(ab_[0])
    phi_ = math.acos(float(np.clip(r1_ @ r2_, -1, 1))); R_ = T_ * math.tan(phi_ / 2)
    C_ = I_ + _unit(r1_ + r2_) * (R_ / math.sin(phi_ / 2)); B_ = I_ + r2_ * T_
    a0_ = math.atan2(S_[1] - C_[1], S_[0] - C_[0]); a1_ = math.atan2(B_[1] - C_[1], B_[0] - C_[0]); da_ = (a1_ - a0_ + math.pi) % (2 * math.pi) - math.pi
    n_ = max(4, int(round(abs(da_) * R_ / PITCH)))
    arc_ = np.array([C_ + R_ * np.array([math.cos(a0_ + da_ * j_ / n_), math.sin(a0_ + da_ * j_ / n_)]) for j_ in range(n_ + 1)])
    dev_ = max(float(np.linalg.norm(_ad - q_, axis=1).min()) for q_ in arc_)
    if dev_ > 0.12:                                                                                      # (not the arc the line was laid on: take the line's own points)
        i0_ = int(np.argmin(np.linalg.norm(_ad - S_, axis=1))); i1_ = int(np.argmin(np.linalg.norm(_ad - B_, axis=1))); lo_, hi_ = min(i0_, i1_), max(i0_, i1_)
        seg_ = _ad[lo_:hi_ + 1]; cl_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(seg_, axis=0), axis=1))]); m_ = max(4, int(round(cl_[-1] / PITCH)))
        arc_ = np.column_stack([np.interp(np.linspace(0, cl_[-1], m_ + 1), cl_, seg_[:, c_]) for c_ in range(2)])
        if np.linalg.norm(arc_[0] - S_) > np.linalg.norm(arc_[-1] - S_): arc_ = arc_[::-1]
    tm_ = None
    for r_ in runs:                                                                                      # (rails' height and kind from the curve next to it)
        q_ = r_[0]
        if len(q_) < 4 or len(q_) * PITCH > 90 or np.linalg.norm(q_[0] - _J12) > 70 or np.linalg.norm(q_[-1] - _J12) > 70: continue
        if abs(_unit(q_[1] - q_[0]) @ _unit(q_[-1] - q_[-2])) > 0.5: continue
        tm_ = r_; break
    if tm_ is not None:
        y12_ = float(np.median(np.asarray(tm_[1], float))); st12_ = int(np.bincount(np.asarray(tm_[2]).astype(int) & ~(128 | 256)).argmax()); wj12_ = float(np.median(np.asarray(tm_[3], float)))
        runs.append([arc_, np.full(len(arc_), y12_), np.full(len(arc_), st12_, int), np.full(len(arc_), wj12_), [True, True], [2, 2], [0.0, 0.0]])
        print('Tower 12: the fourth curve, the southbound line\'s own, laid: %.1f m radius, %.1f m from the tracks\' crossing, within %.2f m of the line (%d points)' % (R_, T_, dev_, len(arc_)))
    else: print('Tower 12: no curve found to take the rails from; the fourth curve NOT laid')
# The crossovers the map has in the junction's three approaches (between the two Van Buren tracks 35 to 70 m from the
# curves, and between the Wabash tracks either side) are left out, as those beside Tower 18 are: seen from the cab the one
# in Van Buren Street cut across the track just where the curves begin. Whether they were there in 1950 is not known.
_n0 = len(runs)
runs = [r_ for ri_, r_ in enumerate(runs) if any(ri_ == v_[0] for v_ in _vb) or not (len(r_[0]) >= 2 and len(r_[0]) * PITCH < 80 and np.linalg.norm(r_[0][0] - _J12) < 112 and np.linalg.norm(r_[0][-1] - _J12) < 112
        and abs(_unit(r_[0][1] - r_[0][0]) @ _unit(r_[0][-1] - r_[0][-2])) > 0.5)]
print('Tower 12: crossovers in the approaches to the junction left out: %d' % (_n0 - len(runs)))
# ---- Wells Street through Tower 18: each track one straight line ----
# The southbound line (the route's `alt`) is dead straight down Wells Street. Two things drawn here were not:
#  - the map's own copy of that track, and of the Van Buren track it comes from, lies along it a few tenths of a metre to
#    either side (up to 1.4 m in a curve): two tracks nearly on top of one another, their rails doubled. Every point of a
#    track that runs along the southbound line within 2.2 m of it is put on it.
#  - the track beside it (the one that runs on south from our own) wandered 0.3 m, and its last 55 m swung 2 m out and
#    back to meet our track while ours was still in its curve. It is laid on one line, parallel to the southbound line at
#    our own track's distance from it north of the junction, from the curve at Van Buren Street to where our track comes
#    onto that line; and whatever joins either track (the crossovers) moves with it.
JUNCTION18 = None; JUNCTION8 = None
_am2 = re.search(r'static const float alt\[\] = \{(.*?)\};', open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read(), re.S)
if _am2:
    _a3 = np.array([float(x_) for x_ in re.findall(r'-?[\d.]+', _am2.group(1))]).reshape(-1, 3)[:, [0, 2]]
    _uu = np.linspace(0, len(_a3) - 1, len(_a3) * 8); _ap = np.column_stack([np.interp(_uu, np.arange(len(_a3)), _a3[:, c_]) for c_ in range(2)])
    _apt = np.gradient(_ap, axis=0); _apt /= np.maximum(np.linalg.norm(_apt, axis=1), 1e-9)[:, None]; _aptree = cKDTree(_ap)
    _E = _ap[-1]; _sel = (np.linalg.norm(_ap - _E, axis=1) > 30) & (np.linalg.norm(_ap - _E, axis=1) < 400) & (np.arange(len(_ap)) > len(_ap) // 2)
    _u18 = np.linalg.svd(_ap[_sel] - _ap[_sel].mean(0))[2][0]
    if _u18 @ (_E - _ap[_sel].mean(0)) < 0: _u18 = -_u18
    _n18 = np.array([-_u18[1], _u18[0]])
    _k1 = int(meta['alt'][1] / STEP); _om = (line[_k1 - 8:_k1 + 12] - _E) @ _n18; _Dw = float(np.median(_om[10:18]))
    _it = int(np.argmax(np.abs(_om - _Dw) < 0.05)); _atan = float((line[_k1 - 8 + _it] - _E) @ _u18)          # where our own track comes onto that line
    _oa = np.abs((_ap - _E) @ _n18); _bad = np.nonzero(_oa > 0.5)[0]
    _as = float((_ap[_bad[-1]] - _E) @ _u18) + 15.0                                                          # the south end of the straight
    _mov = []; _moved = set(); _mr = []; _n1 = _n2 = 0
    for ri_, r_ in enumerate(runs):
        pts_ = r_[0]
        if len(pts_) < 3: continue
        t_ = np.gradient(pts_, axis=0); t_ /= np.maximum(np.linalg.norm(t_, axis=1), 1e-9)[:, None]
        d_, j_ = _aptree.query(pts_); on_ = (d_ < 3.0) & (np.abs((t_ * _apt[j_]).sum(1)) > 0.96)
        if on_.sum() >= 3:
            # (a stretch of it is the copy only if it lies ON the line, a metre off at most on the whole: the track beside the
            # southbound line comes within 3 m of it in a curve and is no copy of it)
            w_ = np.zeros(len(pts_)); i_ = 0
            while i_ < len(pts_):
                if not on_[i_]: i_ += 1; continue
                e2_ = i_
                while e2_ + 1 < len(pts_) and on_[e2_ + 1]: e2_ += 1
                if e2_ - i_ >= 2 and float(np.median(d_[i_:e2_ + 1])) < 1.0 and (e2_ - i_ >= 5 or float(d_[i_:e2_ + 1].max()) < 1.0): w_[i_:e2_ + 1] = 1.0      # (not the few points of a crossover as it leaves the line: it is 1.9 m off by its third)
                i_ = e2_ + 1
            if w_.max() > 0:
                new_ = pts_ + (_ap[j_] - pts_) * w_[:, None]
                if np.linalg.norm(new_ - pts_, axis=1).max() > 0.02: _mov.append((pts_.copy(), new_)); r_[0] = new_; _moved.add(ri_); _mr.append(r_); _n1 += 1
                continue
        a_ = (pts_ - _E) @ _u18; o_ = (pts_ - _E) @ _n18; in_ = (a_ > _as) & (a_ < _atan + 1.0)
        if in_.sum() >= 3 and len(pts_) * PITCH > 30 and abs(_unit(pts_[-1] - pts_[0]) @ _u18) > 0.98 and abs(float(np.median(o_[in_])) - _Dw) < 1.6:
            w_ = np.array([_sm((x_ - _as) / 40.0) if x_ < _atan + 1.0 else 0.0 for x_ in a_])
            new_ = pts_ + ((_E[None, :] + _u18[None, :] * a_[:, None] + _n18[None, :] * _Dw) - pts_) * w_[:, None]
            _mov.append((pts_.copy(), new_)); r_[0] = new_; _moved.add(ri_); _mr.append(r_); _n2 += 1
            e_ = 0 if a_[0] > a_[-1] else -1                                                                  # its north end: on to where our track meets the line
            if -90 < a_[e_] < _atan - 0.6 * PITCH:
                ext_ = np.array([_E + _u18 * x_ + _n18 * _Dw for x_ in list(np.arange(a_[e_] + PITCH, _atan - 0.3 * PITCH, PITCH)) + [_atan]])
                for c_ in (1, 2, 3):
                    v_ = np.asarray(r_[c_]); r_[c_] = np.concatenate([v_, np.full(len(ext_), v_[-1])]) if e_ == -1 else np.concatenate([np.full(len(ext_), v_[0]), v_])
                r_[0] = np.vstack([r_[0], ext_]) if e_ == -1 else np.vstack([ext_[::-1], r_[0]])
                print('Wells Street: the track beside the southbound line carried %.0f m further on its own line, to where ours comes onto it' % (_atan - a_[e_]))
    # (the short piece that tied that track to ours now lies along the same line as the track carried on to ours: one of
    # two tracks on one line is left out)
    _el = []
    for ri_, r_ in enumerate(runs):
        if ri_ not in _moved or len(r_[0]) < 2: continue
        ok_ = np.abs((r_[0] - _E) @ _n18 - _Dw) < 0.06
        if ok_.mean() > 0.7: _el.append((ri_, float(((r_[0][ok_] - _E) @ _u18).min()), float(((r_[0][ok_] - _E) @ _u18).max())))
    _dup = set(ri_ for ri_, a0_, a1_ in _el if any(rj_ != ri_ and b0_ <= a0_ + 6.0 and b1_ >= a1_ - 6.0 and (b1_ - b0_) > (a1_ - a0_) for rj_, b0_, b1_ in _el))
    if _dup: print('Wells Street: %d short track(s) lying wholly along the track beside the southbound line left out' % len(_dup))
    runs = [r_ for ri_, r_ in enumerate(runs) if ri_ not in _dup]; _moved = set()
    if _mov:
        _op = np.vstack([m_[0] for m_ in _mov]); _np2 = np.vstack([m_[1] for m_ in _mov]); _ot = cKDTree(_op); _n3 = 0
        for ri_, r_ in enumerate(runs):
            if len(r_[0]) < 2 or any(r_ is m_ for m_ in _mr): continue
            dv_ = []
            for e_ in (0, -1):
                d_, j_ = _ot.query(r_[0][e_]); dv_.append(_np2[j_] - _op[j_] if d_ < 1.2 else np.zeros(2))
            if np.linalg.norm(dv_[0]) + np.linalg.norm(dv_[1]) > 0.02:
                u_ = np.linspace(0, 1, len(r_[0]))[:, None]; r_[0] = r_[0] + dv_[0][None, :] * (1 - u_) + dv_[1][None, :] * u_; _n3 += 1
        print('Wells Street and the southbound line: %d tracks put on the southbound line where they ran along it, %d laid on the line beside it (%.2f m from it, from %.0f m south of Tower 18 to %.0f m north), %d tracks that join them moved with them; moved by up to %.2f m' % (_n1, _n2, _Dw, -_as, _atan, _n3, np.linalg.norm(_np2 - _op, axis=1).max()))
    # (0.2.33) The southbound line's Wells Street track is carried up to the line's north end, where it leaves the track
    # beside ours at Tower 18. It stopped 13 m short; the short lead that had joined the two was left out in 0.2.25 as a
    # duplicate, and with no way from the track beside ours into Wells Street the CTA's inbound courses were laid down
    # our own northbound track instead: trains met head-on north of the Merchandise Mart and stood.
    _eN = _ap[-1]
    for r_ in runs:
        if len(r_[0]) < 2: continue
        for e_ in (0, -1):
            p_ = np.asarray(r_[0][e_], float); q_ = np.asarray(r_[0][1 if e_ == 0 else -2], float); g_ = float(np.linalg.norm(p_ - _eN))
            if not (2.0 < g_ < 30.0): continue
            dd_ = np.linalg.norm(_ap - p_, axis=1); ia_ = int(np.argmin(dd_))
            if dd_[ia_] > 0.4 or np.linalg.norm(_ap - q_, axis=1).min() > 0.4 or np.linalg.norm(q_ - _eN) < g_: continue
            n_ = max(1, int(round(g_ / PITCH))); idx_ = np.linspace(ia_, len(_ap) - 1, n_ + 1)[1:]
            new_ = np.column_stack([np.interp(idx_, np.arange(len(_ap)), _ap[:, c_]) for c_ in range(2)]); new_[-1] = _eN
            def _grow(v_, k_): v_ = np.asarray(v_); return np.concatenate([np.repeat(v_[:1], k_), v_]) if e_ == 0 else np.concatenate([v_, np.repeat(v_[-1:], k_)])
            r_[0] = np.vstack([new_[::-1], r_[0]]) if e_ == 0 else np.vstack([r_[0], new_])
            r_[1] = _grow(r_[1], n_); r_[2] = _grow(r_[2], n_); r_[3] = _grow(r_[3], n_)
            r_[4] = list(r_[4]); r_[4][e_] = True; r_[6] = list(r_[6]); r_[6][e_] = 0.0
            print('Tower 18: the southbound line\'s Wells Street track carried %.1f m further (%d points) to the line\'s north end on the track beside ours' % (g_, n_))
            break
    # ---- Tower 8 (Wells and Van Buren Streets) ----
    # The southbound line turns out of Wells Street into Van Buren Street on the outer curve (34 m, tools/build_route.py).
    # Here: the two Van Buren tracks run dead straight across the junction; the track beside the southbound line turns
    # inside it on a true curve of 30 m; and the curve the other way, to the Metropolitan's tracks west of the junction,
    # is a true curve too, leaving the Wells Street track at the same point.
    _jc8 = int(_bad[-1]); _ds8 = np.linalg.norm(_ap - _ap[_jc8], axis=1); _sv8 = (_ds8 > 55) & (_ds8 < 125) & (np.arange(len(_ap)) < _jc8)
    _cS8 = _ap[_sv8].mean(0); _dV8 = np.linalg.svd(_ap[_sv8] - _cS8)[2][0]
    if _dV8 @ (_cS8 - _ap[_jc8]) < 0: _dV8 = -_dV8                                                          # along Van Buren Street, eastwards
    _nV8 = np.array([-_dV8[1], _dV8[0]])
    if _nV8 @ _u18 < 0: _nV8 = -_nV8                                                                         # northwards
    _cand = []
    for r_ in runs:
        pts_ = r_[0]
        if len(pts_) * PITCH < 150: continue
        nr_ = (np.linalg.norm(pts_ - _ap[_jc8], axis=1) < 125) & ((pts_ - _ap[_jc8]) @ _dV8 > 45)
        if nr_.sum() >= 3 and abs(_unit(pts_[nr_][-1] - pts_[nr_][0]) @ _dV8) > 0.98:
            o_ = float(np.median((pts_[nr_] - _cS8) @ _nV8))
            if 2.5 < o_ < 5.5: _cand.append(o_)
    if _cand:
        _sN8 = float(np.median(_cand)); _pE8 = _E + _n18 * _Dw; _pN8 = _cS8 + _nV8 * _sN8
        def _x2(p1_, d1_, p2_, d2_): return p1_ + d1_ * np.linalg.solve(np.array([[d1_[0], -d2_[0]], [d1_[1], -d2_[1]]]), p2_ - p1_)[0]
        def _arc2(I_, ra_, rb_, T_):                                                                       # from I + ra*T round to I + rb*T, tangent to both rays
            ph_ = math.acos(float(np.clip(ra_ @ rb_, -1, 1))); R_ = T_ * math.tan(ph_ / 2); C_ = I_ + _unit(ra_ + rb_) * (R_ / math.sin(ph_ / 2)); A_ = I_ + ra_ * T_; B_ = I_ + rb_ * T_
            a0_ = math.atan2(A_[1] - C_[1], A_[0] - C_[0]); a1_ = math.atan2(B_[1] - C_[1], B_[0] - C_[0]); da_ = (a1_ - a0_ + math.pi) % (2 * math.pi) - math.pi; n_ = max(4, int(round(abs(da_) * R_ / PITCH)))
            return np.array([C_ + R_ * np.array([math.cos(a0_ + da_ * j_ / n_), math.sin(a0_ + da_ * j_ / n_)]) for j_ in range(n_ + 1)]), R_
        _Iin = _x2(_pE8, _u18, _pN8, _dV8); _Tin = _R12 / math.tan(math.acos(float(np.clip(_u18 @ _dV8, -1, 1))) / 2)
        _nt = 0
        for r_ in runs:                                                                                     # the Van Buren tracks, straight across
            pts_ = r_[0]
            if len(pts_) < 3: continue
            t_ = np.gradient(pts_, axis=0); t_ /= np.maximum(np.linalg.norm(t_, axis=1), 1e-9)[:, None]
            d_ = np.linalg.norm(pts_ - _Iin, axis=1); o_ = (pts_ - _cS8) @ _nV8
            # (west of the junction, along the Metropolitan's connector, for 150 m and eased over 60 more: its crossovers lie there, tools/tower8.py)
            rc_ = np.where((pts_ - _Iin) @ _dV8 < 0, 215.0, 95.0); es_ = np.where((pts_ - _Iin) @ _dV8 < 0, 60.0, 30.0)
            m_ = (d_ < rc_) & (np.abs(t_ @ _dV8) > 0.97) & ((np.abs(o_ - _sN8) < 1.6) | (np.abs(o_) < 1.6))
            if m_.any():
                to_ = np.where(np.abs(o_ - _sN8) < np.abs(o_), _sN8, 0.0); w_ = np.array([_sm((c_ - x_) / e_) if k_ else 0.0 for x_, k_, c_, e_ in zip(d_, m_, rc_, es_)])
                r_[0] = pts_ + _nV8[None, :] * ((to_ - o_) * w_)[:, None]; _nt += 1
        for r_ in runs:                                                                                     # the inner curve: the track beside the southbound line, into the north Van Buren track
            pts_ = r_[0]
            if len(pts_) < 6: continue
            aw_ = (pts_ - _Iin) @ _u18; av_ = (pts_ - _Iin) @ _dV8; ow_ = (pts_ - _pE8) @ _n18; on_ = (pts_ - _pN8) @ _nV8
            in_ = np.nonzero((aw_ > _Tin + 0.4 * PITCH) & (np.abs(ow_) < 1.3) & (aw_ < 250))[0]; ie_ = np.nonzero((av_ > _Tin + 0.4 * PITCH) & (np.abs(on_) < 1.6) & (av_ < 250))[0]
            if len(in_) < 2: continue
            # (the track may end where it meets the north Van Buren track, short of where a 30 m curve comes onto it: its
            # end is then the curve's end)
            n_ = len(pts_)
            if in_.max() < n_ - 1 and ((len(ie_) and ie_.min() > in_.max()) or (abs(on_[-1]) < 3.0 and 0 < av_[-1] < 60 and n_ - 1 - in_.max() < 14)):
                i0_ = int(in_.max()); i1_ = int(ie_[ie_ > i0_].min()) if (len(ie_) and (ie_ > i0_).any()) else n_; arc_ = _arc2(_Iin, _u18, _dV8, _Tin)[0]
            elif in_.min() > 0 and ((len(ie_) and ie_.max() < in_.min()) or (abs(on_[0]) < 3.0 and 0 < av_[0] < 60 and in_.min() < 14)):
                i1_ = int(in_.min()); i0_ = int(ie_[ie_ < i1_].max()) if (len(ie_) and (ie_ < i1_).any()) else -1; arc_ = _arc2(_Iin, _dV8, _u18, _Tin)[0]
            else: continue
            for c_ in (1, 2, 3):
                v_ = np.asarray(r_[c_]); r_[c_] = np.concatenate([v_[:i0_ + 1], np.full(len(arc_), v_[max(i0_, 0)]), v_[i1_:]])
            r_[0] = np.vstack([pts_[:i0_ + 1], arc_, pts_[i1_:]])
            print('Tower 8: the inner curve laid as a curve of %.1f m radius (%d points of the old one replaced)' % (_R12, i1_ - i0_ - 1))
        # The rest of the junction as it was in 1950 (tools/tower8.py: the track map book of about 1950 and chicago-l.org's
        # Tower 8). Whatever curve westwards lies here (the one tools/old_l.py draws off the Inner track) is taken out first.
        # From 0.2.26 until then two curves westwards were laid here, each Wells Street track onto its own Van Buren
        # track ("two left, two right"): not of 1950, when the Outer track had no way west.
        _kp = []; _nw8 = 0
        for r_ in runs:
            pts_ = r_[0]; west_ = False
            if 4 <= len(pts_) and len(pts_) * PITCH <= 90 and np.linalg.norm(pts_[0] - _Iin) <= 75 and np.linalg.norm(pts_[-1] - _Iin) <= 75 and abs(_unit(pts_[1] - pts_[0]) @ _unit(pts_[-1] - pts_[-2])) <= 0.5:
                ew_ = 0 if abs(_unit(pts_[1] - pts_[0]) @ _u18) > abs(_unit(pts_[-1] - pts_[-2]) @ _u18) else -1
                west_ = (pts_[-1 - ew_] - _Iin) @ _dV8 <= 0
            if west_: _nw8 += 1
            else: _kp.append(r_)
        print('Tower 8: %d curve(s) westwards taken out' % _nw8)
        import tower8
        runs, JUNCTION8 = tower8.lay(_kp, {'PITCH': PITCH, 'W': _E, 'north': _u18, 'Dw': _Dw, 'S': _cS8, 'east': _dV8, 'sN': _sN8, 'R_in': _R12, 'R_out': 34.0, 'alt': _a3})
        json.dump({k_: list(_unproj(v_)) for k_, v_ in JUNCTION8['ways'].items()}, open(os.path.join(LDIR, 'tower8.json'), 'w'))      # for tools/build_cta_paths.py: a place on the way in and on the way out
        print('Tower 8: %d tracks laid straight across the junction on the two Van Buren lines (%.2f m apart); the streets meet at %.1f degrees' % (_nt, _sN8, math.degrees(math.acos(float(np.clip(_u18 @ _dV8, -1, 1))))))
    else: print('Tower 8: the north Van Buren track was not found; the junction left as it was')
    # ---- Tower 18 (Lake and Wells Streets): the junction of 1913 to 1969, laid by tools/tower18.py ----
    # Last of all, so that nothing above reshapes it: every track inside the junction is taken out and the junction of
    # 1950 laid from the route's own geometry (the main line's: build/route_meta.json, 't18'), the same on every line.
    import tower18
    _t18 = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))).get('t18')
    if _t18:
        runs, _G18 = tower18.lay(runs, {'t18': _t18, 'line': line, 'tracks': TRACKS_ROUTE, 'right': right_, 'STEP': STEP, 'PITCH': PITCH, 'E': _E, 'u18': _u18, 'n18': _n18, 'Dw': _Dw,
                                        'alt_y': lambda q_: _A[_at.query(np.asarray(q_, float).reshape(-1, 2))[1], 1]})
        JUNCTION18 = tower18.junction(_G18, None)
        # ... and the two crossovers the tower worked (Washington Street, LaSalle Street): last in the list
        runs = tower18.crossovers(runs, {'line': line, 'tracks': TRACKS_ROUTE, 'right': right_, 'STEP': STEP, 'PITCH': PITCH,
                                         'alt_y': lambda q_: _A[_at.query(np.asarray(q_, float).reshape(-1, 2))[1], 1]}, _G18)
if JUNCTION8: runs = runs + JUNCTION8['new']      # Tower 8's own tracks (tools/tower8.py): last in the list, their timbers giving way to those of the tracks they leave, cross and join
# A place whose file says "last": true (tools/freight_tracks.py) has its tracks at the very end: every other track keeps its number in the list, by which the C&NW's trains find their way and the ballast has its mottle.
runs = [r_ for r_ in runs if not getattr(r_, 'last', False)] + [r_ for r_ in runs if getattr(r_, 'last', False)]
if not LINE: print('Harrison Street yard: %d points of track under its own overhead, on its own level' % harrison_yard.finish(runs, _HY))
rows = []; sec_ev = []
_allp = np.vstack([r_[0] for r_ in runs]); _own = np.concatenate([np.full(len(r_[0]), i_) for i_, r_ in enumerate(runs)]); _alltree = cKDTree(_allp)
nsl_branches.finish(runs, {'proj': proj, 'ground': ground, 'PITCH': PITCH, 'ROOT': ROOT, 'line': line, 'rail_y': rail_y, 'STEP': STEP, 'section_of': lambda x_, z_: int(min(locate(np.array([[x_, z_]]))[0][0] * STEP / SECTION, NSEC - 1))})
# One rule for every track (0.2.85): an end meets nothing if it was not joined to a track and no track's own line (ours
# or another's) passes within 2 m of it. Until 0.2.84 an end was alone only if no other track had a point within 4 m of
# it, which in a yard is the next track over: so the yards' stub ends had no post and no tapered ballast. Which of the
# ends that meet nothing get a post is as it was: every yard track's, siding's, spur's and 'L' stub's within 900 m of
# the line; not a through line's that simply reaches the edge of the map data, nor a line's own roadbed's.
_off = np.concatenate([[0], np.cumsum([len(r_[0]) for r_ in runs])])
def _meets(ri, p):
    # (one of the route's own tracks, which are not in this list: a crossover between them, a siding's switch)
    k_ = int(locate(p.reshape(1, 2))[0][0]); lat_ = float((p - line[k_, :2]) @ right_[k_])
    if abs(lat_) < 2.0 or any(t_ < 900 and abs(lat_ - t_) < 2.0 for t_ in TRACKS_ROUTE[k_]): return True      # (the line itself is the northbound track)
    if EV is not None and float(f_locate(EV, p.reshape(1, 2))[1][0]) < 2.0: return True      # (... or the other line's own track: the Evanston Express's round the Loop)
    for g_ in _alltree.query_ball_point(p, 14.0):
        rj = int(_own[g_])
        if rj == ri: continue
        q_ = np.asarray(runs[rj][0], float); i_ = g_ - int(_off[rj])
        for a_, b_ in ((i_ - 1, i_), (i_, i_ + 1)):
            if a_ < 0 or b_ >= len(q_): continue
            u_ = q_[b_] - q_[a_]; l2_ = float(u_ @ u_); t_ = min(1.0, max(0.0, float((p - q_[a_]) @ u_) / l2_)) if l2_ > 1e-9 else 0.0
            if float(np.hypot(*(q_[a_] + u_ * t_ - p))) < 2.0: return True
    return False
_n256 = _n128 = _nwas = 0; _new = []
for ri, (pts, y, steel, wj, snapped, ecode, edist) in enumerate(runs):
    for e_ in (0, 1):
        end = 0 if e_ == 0 else -1
        was = not snapped[e_] and not any(_own[i_] != ri for i_ in _alltree.query_ball_point(pts[end], 4.0))
        alone = not snapped[e_] and not _meets(ri, np.asarray(pts[end], float))
        post = ecode[e_] in (2, 3) and edist[e_] < 900 and getattr(runs[ri], 'own', None) is None
        _nwas += bool(was and post)
        if alone:
            steel[end] = int(steel[end]) | 256; _n256 += 1
            if post:
                steel[end] = int(steel[end]) | 128; _n128 += 1
                if not was: _new.append((int(locate(np.asarray(pts[end], float).reshape(1, 2))[0][0] * STEP), float(edist[e_]), int(ecode[e_]), bool(was)))
# Over the water between docks, Milwaukee's and downtown Chicago's (districts_1950.docks), a track is on a bridge, whatever the map of today says of it: in 1951 swing bridges carried the two tracks at the mouth of Burnham's Canal and the main line at the Menomonee's
# (2 January 2027; the project owner: "major jaggies under bridge in milwaukee"; until then three of the tracks there stood on a bank through the water).
import dock_ground
_docks = [np.array([proj(a_, b_) for a_, b_ in w_]) for g_ in districts_1950.docks(ROOT) for w_ in g_]; _ndock = 0
for r_ in runs:
    q_ = np.asarray(r_[0], float); near_ = np.zeros(len(q_), bool)
    for w_ in _docks:
        k_ = ((q_ > w_.min(0) - 2) & (q_ < w_.max(0) + 2)).all(1)
        if k_.any(): near_[np.flatnonzero(k_)[dock_ground.signed(w_, q_[k_]) < 0.3]] = True
    if not near_.any(): continue
    near_[:-1] |= near_[1:]; st_ = np.asarray(r_[2]).astype(int); _ndock += int((near_ & ((st_ & 1) == 0)).sum()); r_[2] = np.where(near_, st_ | 1, st_); y_ = np.asarray(r_[1], float).copy()
    for g_ in np.split(np.flatnonzero(near_), np.flatnonzero(np.diff(np.flatnonzero(near_)) > 1) + 1):      # (and on one even grade from bank to bank: the survey's rails go down to the water there)
        i_, j_ = max(g_[0] - 4, 0), min(g_[-1] + 4, len(y_) - 1); y_[i_:j_ + 1] = np.maximum(y_[i_:j_ + 1], np.interp(np.arange(i_, j_ + 1), (i_, j_), (y_[i_], y_[j_])))
    r_[1] = y_
print('over the water between docks: %d points put on a bridge' % _ndock)
print('ends that meet nothing: %d; with a post: %d (by the rule before: %d)' % (_n256, _n128, _nwas))
for s_, d_, c_, w_ in sorted(_new): print('  a post where there was none: s %d (%.1f mi), %.0f m from our line, kind %d%s' % (s_, s_ / 1609.344, d_, c_, '' if w_ else ', another track abreast'))
for ri, (pts, y, steel, wj, snapped, ecode, edist) in enumerate(runs):
    # The section that draws each point, on each line (NOSEC: it is not a side track of that line). On the main line as
    # ever, but for what was kept only because the Evanston line reaches it; on the Evanston line by the joined line
    # (the main line to the junction, its own track beyond), within reach of it. A line's own track beyond the junction
    # is a side track of the other line only.
    kk, dm = locate(pts); own_ = getattr(runs[ri], 'own', None)
    sm = np.minimum(kk * STEP / SECTION, NSEC - 1).astype(int); se = np.full(len(pts), NOSEC)
    if EV is not None:
        dj, kj = EV.ftree.query(pts)
        se = np.where((dj < REACH) | ((kj < EV.k0) & (kj == kk)), np.minimum(kj * STEP / SECTION, EV.nsec - 1).astype(int), NOSEC)
        sm = np.where((dm >= REACH) & (dj < REACH), NOSEC, sm)
        if own_ is MAIN: sm[:] = NOSEC
        if own_ is EV: se[:] = NOSEC
    # Where a length is on one line's list for part of its way only, it is written in pieces, one for each stretch that
    # the same lines draw, the piece drawn by fewer lines starting on the last point of its neighbour: so on a line that
    # draws both they meet end to end, and on a line that draws one the track ends there (out of its reach).
    cls = (sm != NOSEC).astype(int) + 2 * (se != NOSEC).astype(int); n = len(pts); a = 0
    while a < n:
        b = a
        while b < n and cls[b] == cls[a]: b += 1
        c = int(cls[a])
        if c and b - a >= 1:
            lo, hi = a, b                                                    # points lo .. hi - 1
            if a > 0 and (cls[a - 1] & c) == c and cls[a - 1] != c: lo = a - 1      # (its neighbour is drawn by more lines: start on its last point)
            if b < n and (cls[b] & c) == c and cls[b] != c: hi = b + 1
            if hi - lo >= 2:
                for i in range(lo, hi):
                    rows.append((pts[i, 0], pts[i, 1], y[i], len(rows) + 1 if i + 1 < hi else -1, int(sm[i]) if c & 1 else NOSEC, int(steel[i]) | (2 if i % 2 == 0 else 0) | (int(round(wj[i] * 15)) << 3)))
                    sec_ev.append(int(se[i]) if c & 2 else NOSEC)
        a = b
with open(os.path.join(ROOT, 'src/gen/branches.cpp'), 'w') as f:
    f.write('// Generated by tools/build_branches.py: other tracks that joined the route. Do not edit.\n#include "../scene.h"\n')
    f.write('// One list for every line. Each point: x, z, top of rail, the next point of its track, the section that draws it on the\n// main line, its kind. BRANCH_SEC_EVANSTON: the section that draws it on the Evanston line. %d: on that line it is no side track.\n' % NOSEC)
    f.write('extern const SceneRail BRANCH_RAILS_MAIN[] = {\n' + ''.join('  {%.2ff, %.2ff, %.2ff, %d, %d, %d},\n' % r for r in rows) + '  {0, 0, 0, -1, -1, 0}\n};\nextern const int NBRANCH_RAILS_MAIN = %d;\n' % len(rows))
    f.write('extern const short BRANCH_SEC_EVANSTON[] = {\n' + ''.join('  ' + ', '.join('%d' % v for v in sec_ev[i:i + 24]) + ',\n' for i in range(0, len(sec_ev), 24)) + '  %d\n};\n' % NOSEC)
    f.write(harrison_yard.spans_cpp(_HY, lambda x_, z_: int(min(locate(np.array([[x_, z_]]))[0][0] * STEP / SECTION, NSEC - 1))))
print('on the main line %d points, on the Evanston line %d, on both %d' % (sum(1 for r in rows if r[4] != NOSEC), sum(1 for v in sec_ev if v != NOSEC), sum(1 for r, v in zip(rows, sec_ev) if r[4] != NOSEC and v != NOSEC)))
# What stands under and between a junction's tracks (tools/tower18.py), for src/world.cpp: the same on every line, written with the main line's.
if JUNCTION18:
    def _sec(p_): return int(min(locate(np.asarray(p_, float).reshape(1, 2))[0][0] * STEP / SECTION, NSEC - 1))
    _J = JUNCTION18; _lv = round(float(_t18['level']), 3)
    _JB = [(P_, Q_, oa_, ob_, c_, _lv) for P_, Q_, oa_, ob_, c_ in _J['bents']]; _JF = [(a_, b_, c_, k_, _lv) for a_, b_, c_, k_ in _J['floors']]
    if JUNCTION8:                                                            # Tower 8 (tools/tower8.py): its bents and floor in the same lists, at its own level
        _l8 = round(float(JUNCTION8['level']), 3)
        _JB += [(P_, Q_, oa_, ob_, c_, _l8) for P_, Q_, oa_, ob_, c_ in JUNCTION8['bents']]; _JF += [(a_, b_, c_, k_, _l8) for a_, b_, c_, k_ in JUNCTION8['floors']]
    with open(os.path.join(ROOT, 'src/gen/junctions.cpp'), 'w') as f:
        f.write('// Generated by tools/build_branches.py (tools/tower18.py, tools/tower8.py): what carries a junction and lies between its tracks. Do not edit.\n#include "../scene.h"\n')
        f.write('// a bent: its two columns (x, z), how far the cross girder runs on beyond each, the rails\' height, which columns stand (1 the first, 2 the second), section\n')
        f.write('extern const JunctionBent JUNCTION_BENTS[] = {\n' + ''.join('  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.3ff, %d, %d},\n' % (P_[0], P_[1], Q_[0], Q_[1], oa_, ob_, lv_, c_, _sec((P_ + Q_) / 2)) for P_, Q_, oa_, ob_, c_, lv_ in _JB) + '  {0, 0, 0, 0, 0, 0, 0, 0, -1}\n};\nextern const int NJUNCTION_BENTS = %d;\n' % len(_JB))
        f.write('// a piece of floor between tracks: a triangle (x, z of its corners), the rails\' height, kind (0 the deck\'s steel, 1 planking), section\n')
        f.write('extern const JunctionFloor JUNCTION_FLOORS[] = {\n' + ''.join('  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.3ff, %d, %d},\n' % (a_[0], a_[1], b_[0], b_[1], c_[0], c_[1], lv_, k_, _sec((a_ + b_ + c_) / 3)) for a_, b_, c_, k_, lv_ in _JF) + '  {0, 0, 0, 0, 0, 0, 0, 0, -1}\n};\nextern const int NJUNCTION_FLOORS = %d;\n' % len(_JF))
        _tw = _J['tower']
        f.write('// along the route, where a junction\'s own bents carry our track and the route sets none (from, to); and Tower 18 itself: where it stands (x, z), the rails\' height, the way east along Lake Street (x, z), section\n')
        f.write('extern const float JUNCTION_ZONES[][2] = {{%.1ff, %.1ff}, {0, 0}};\nextern const int NJUNCTION_ZONES = 1;\n' % tuple(_J['zone']))
        f.write('extern const float TOWER18[6] = {%.2ff, %.2ff, %.3ff, %.5ff, %.5ff, %d};\n' % (_tw['at'][0], _tw['at'][1], _lv, _tw['east'][0], _tw['east'][1], _sec(_tw['at'])))
        if JUNCTION8: _t8w = JUNCTION8['tower']; f.write('// Tower 8, the same\nextern const float TOWER8[6] = {%.2ff, %.2ff, %.3ff, %.5ff, %.5ff, %d};\n' % (_t8w['at'][0], _t8w['at'][1], _l8, _t8w['east'][0], _t8w['east'][1], _sec(_t8w['at'])))
        else: f.write('extern const float TOWER8[6] = {0, 0, 0, 1, 0, -1};\n')
    print('Tower 18: %d bents, %d pieces of floor; the route\'s own bents left out from s = %.0f to %.0f; with Tower 8\'s, %d bents and %d pieces of floor written' % (len(_J['bents']), len(_J['floors']), _J['zone'][0], _J['zone'][1], len(_JB), len(_JF)))
print('%d tracks, %.1f km, %d points' % (len(runs), sum(len(r[0]) for r in runs) * PITCH / 1000, len(rows)))
for pts, y, steel, wj, snapped, ecode, edist in sorted(runs, key=lambda r: locate(r[0][:1])[0][0]):
    kk, dd = locate(pts)
    print('  from s=%5.0f (%4.0f m off) to s=%5.0f (%4.0f m off): %5.0f m, steel %3d%%, rail %.1f..%.1f' % (kk[0] * STEP, dd[0], kk[-1] * STEP, dd[-1], len(pts) * PITCH, 100 * (steel & 1).mean(), y.min(), y.max()))
# The Chicago & North Western's old main line through the city and its line to the north-west, whole, on their banks (they go on beyond this list's reach, and their bridges are one for all tracks): over the list as it is written.
if not os.environ.get('NO_BANK'): import cnw_bank; cnw_bank.lay(); cnw_bank.lay(say=lambda *a: None)
import rail_beds; rail_beds.main()      # other railroads' tracks out in the wide ground: the humps of later years out of their grades, and the cuttings they lie in
