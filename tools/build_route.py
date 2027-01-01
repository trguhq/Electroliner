#!/usr/bin/env python3
"""Build the Howard Street - Dempster Street route data.

Inputs
  data/raw/osm_relation_2400823.osm   OpenStreetMap relation "CTA Yellow Line:
                                      Howard -> Dempster-Skokie" (ODbL), fetched with
                                      --fetch from api.openstreetmap.org
  a USGS 3DEP elevation raster         (public domain), fetched with --fetch from the
                                      3DEPElevation ImageServer into build/dem.tif
Outputs
  src/gen/route_howard_dempster.cpp   the table the simulator compiles in
  build/route_profile.csv             the same, for plotting and checking

Coordinates: local tangent plane at the Howard stop node. x = east, z = south
(so north is -z), y = height above the NAVD88 datum in metres.
"""
import sys, os, re, math, json, urllib.request, xml.etree.ElementTree as ET
from ways_not_in_1950 import WAYS_NOT_IN_1950, RAILROAD_IN_1950, as_in_1950
import ground_1950, profile_1950
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OSM = os.path.join(ROOT, 'data/raw/osm_relation_2400823.osm')
DEM = os.path.join(ROOT, 'build/dem2.tif')
BBOX = (-87.780, 42.004, -87.650, 42.076)       # lon0, lat0, lon1, lat1
EXT = os.path.join(ROOT, 'data/raw/extension_dempster_harmswoods.csv')
EXT2 = os.path.join(ROOT, 'data/raw/extension_harmswoods_stateline.csv')      # on to the Wisconsin line
EXT3 = os.path.join(ROOT, 'data/raw/extension_stateline_milwaukee.csv')        # and on to Milwaukee
NCJ = os.path.join(ROOT, 'data/raw/north_chicago_junction.csv')                 # the main line through North Chicago Junction, node by node
CITY_LAT = 42.9973                              # north of this the Milwaukee line is in the street: its points are used as they are
NORTH_BANDS = [os.path.join(ROOT, 'build/north2/dem_bands.json'), os.path.join(ROOT, 'build/wis/dem_bands.json')]   # elevation rasters for those stretches, in bands
GRID_MARGIN_E = 3000.0                          # the ground grid reaches further east, to take in the lake shore
SOUTH_START = (41.8035, -87.6188)               # (was 41.8612, -87.6262, 650 m south of Roosevelt Road) just north of 51st Street: four and a half miles of the South Side 'L' behind a train standing at Roosevelt Road
OLD_SOUTH_START = (41.8612, -87.6262)               # the South Side 'L' is built from here, so there is track behind a train standing at Roosevelt Road
# Railway bridges north of Dempster Street that the elevation data shows as a gap: (lat, lon, half length m)
NORTH_BRIDGES = [(42.08678, -87.76723, 14), (42.19980, -87.83424, 16), (42.2380, -87.8593, 26), (42.24711, -87.86167, 14), (42.45039, -87.84536, 16)]
NORTH_STOPS = [('North Chicago Junction', (42.31725, -87.84480)), ('Edison Court', (42.35945, -87.84618)), ('Zion', (42.4510, -87.8453)),
               ('Kenosha', (42.5772, -87.84215)), ('Racine', (42.7193, -87.81646)), ('Harrison Street', (42.99764, -87.91703)),
               ('Mitchell Street', (43.0123, -87.9168)), ('Greenfield Avenue', (43.0170, -87.91682)), ('National Avenue', (43.02323, -87.91824))]
# Wisconsin: bridges over water and over other railways (lat, lon, half length). All but the
# 6th Street viaduct are used only where today's ground still drops under the line there.
WIS_BRIDGES = [(42.65516, -87.82715, 12), (42.77873, -87.84377, 25), (42.88089, -87.89367, 10), (42.90104, -87.90351, 12), (42.89370, -87.89996, 12),
               (42.98281, -87.91868, 22), (42.98824, -87.91861, 14), (42.99227, -87.91856, 18), (42.99529, -87.91796, 28)]
# Bridges over another railway that still runs under the line's course on today's map: built
# whatever the ground shows, since the two cannot cross on the level. (lat, lon, half length m)
RAIL_UNDER = [(42.98279, -87.91875, 27)]        # the Chicago & North Western's two tracks, on the skew, south of Oklahoma Avenue, Milwaukee
# Fills that are no longer there: the elevation data shows the ground they stood on, so the
# line is carried level from one surviving end to the other. ((lat, lon) south end, north end)
GONE_FILLS = [((42.98075, -87.91877), (42.98362, -87.91873))]      # either side of the C&NW bridge: the bank from Howard Avenue's bridge to the far side of the railway
# Stretches where the roadbed stood whole in 1950 and no street passed under it, though the ground is cut through today:
# the fill is put back as for GONE_FILLS, and no street that meets the line there is bridged or makes a crossing.
#  - North Chicago, s 68,360 to 68,620 (42.48 to 42.64 mi), beside Pettibone Yard: the IL 137 expressway and its 24th
#    Street connection (1970s, after the railroad went in 1963) are cut 2.5 to 2.7 m through the old roadbed. The air
#    photograph of 1946 and the bulletin's track map have no street across the line or the yard between Buckley Road
#    and 22nd Street. (The line was bridged over 24th Street here until 24 December 2026, on the ground's evidence alone.)
WHOLE_1950 = [((42.313682, -87.845808), (42.315898, -87.844813))]
LEVEL_1950 = ()      # (Washington Road, Kenosha, was listed here from a crossing symbol read off the 1958 map; the ground shows a 3 m bank with a gap for the road, so it is bridged)
FLATTEN_NAMES = ('Bobby E. Thompson Expressway', 'Amstutz Expressway', 'Edens Spur', 'North-South Freeway', 'East-West Freeway', 'Airport Spur', 'West Air Cargo Way',
                 'Lake Parkway', 'Airport Freeway', 'West Ryan Road')      # roads that were not there in 1950 (tools/build_scene.py leaves the same ones out)
VIADUCT = (43.0317, -87.91818, 478)             # the 6th Street viaduct, Virginia Street to Clybourn Street
DEM_W, DEM_H = 5200, 2880                       # about 2.1 m x 2.8 m cells; same shape in degrees as the area, or the server shifts it
GRID = 25.0                                     # spacing of the wide ground grid, m
GRID_MARGIN = 1200.0                            # how far the grid reaches beyond the track
STEP = 5.0                                      # station spacing along the track, m
OFFS = [-40, -25, -14, -8, 8, 14, 25, 40]      # lateral, + = right; beyond this the wide grid takes over
# South of Howard Street: the 'L' North Side main line to Wilson Avenue (four tracks).
# build/south/*.json are OpenStreetMap extracts (ODbL) in Overpass "out geom" shape, and
# build/south/dem_south.tif a second USGS 3DEP raster; see docs/DATA.md for how they were fetched.
SOUTH_DIRS = [os.path.join(ROOT, 'build/south'), os.path.join(ROOT, 'build/south2'), os.path.join(ROOT, 'build/south3')]      # Wilson-Howard; Belmont-Wilson; Chicago Avenue-Belmont
# further elevation rasters, each with the box it covers (lon0, lat0, lon1, lat1)
SOUTH_DEMS = [(os.path.join(ROOT, 'build/south/dem_south.tif'), (-87.690, 41.955, -87.640, 42.027)),
              (os.path.join(ROOT, 'build/south2/dem_south2.tif'), (-87.685, 41.928, -87.635, 41.957)),
              (os.path.join(ROOT, 'build/south3/dem_south3.tif'), (-87.672, 41.8885, -87.622, 41.934)),
              (os.path.join(ROOT, 'build/south4/dem_south4.tif'), (-87.650, 41.860, -87.610, 41.889)),
              (os.path.join(ROOT, 'build/south5/dem_south5.tif'), (-87.650, 41.7885, -87.596, 41.861))]
# route relations whose ways are the four tracks, east to west: the North Shore Line ran on
# the outer (express) pair, northbound on track 4 and southbound on track 1
REL_TRACK4, REL_TRACK3, REL_TRACK2, REL_TRACK1 = 122552, 124354, 2584584, 2400824
# The Loop and the South Side 'L' to Roosevelt Road (build/south4). Northbound North Shore
# trains ran up Wabash Avenue and west along Lake Street (timetable of 5 June 1949); both
# Loop tracks then ran counter-clockwise. The way is found through today's track map from
# one place to the next: Roosevelt Road, Adams and Wabash, Lake Street, Merchandise Mart.
LOOP_DIRS = [os.path.join(ROOT, 'build/south3'), os.path.join(ROOT, 'build/south4'), os.path.join(ROOT, 'build/south5')]
LOOP_VIA = [(41.8674, -87.6267), (41.8796, -87.6261), (41.8857, -87.6300), (41.8888, -87.6340)]
# stations of 1950 that today's map does not have, or has under other names: (lat, lon); a lon
# of None means "where our track crosses that latitude"
MANUAL = {'Roosevelt': (41.8674, -87.6267), 'Adams/Wabash': (41.8796, -87.6261), 'Madison/Wabash': (41.8820, -87.6262),
          'Randolph/Wabash': (41.8846, -87.6262), 'State/Lake': (41.8857, -87.6278), 'Clark/Lake': (41.8857, -87.6312),
          'Merchandise Mart': (41.88897, -87.63392), 'Grand': (41.8916, None)}      # (the Mart: the station's own place, north of North Water Street; it stood 40 m too far south, across the old stub's turnout)
# Southbound they came down Wells Street and east along Van Buren Street: the other half of
# the Loop, as a second line for trains going that way (the same places in the opposite order).
LOOP_VIA_SB = [(41.8674, -87.6267), (41.8769, -87.6300), (41.8787, -87.6338), (41.8824, -87.6339), (41.8888, -87.6340)]
ALT_STATIONS = [('Dearborn-State-Van Buren', (41.8769, -87.6287)), ('LaSalle and Van Buren', (41.8769, -87.6319)), ('Quincy and Wells', (41.8787, -87.6338)),
                ('Madison and Wells', (41.8820, -87.6339)), ('Randolph and Wells', (41.8843, -87.6339))]
L_STATIONS = ['Roosevelt', 'Adams/Wabash', 'Madison/Wabash', 'Randolph/Wabash', 'State/Lake', 'Clark/Lake', 'Merchandise Mart', 'Grand', 'Chicago', 'Sedgwick', 'Armitage', 'Fullerton', 'Diversey', 'Wellington', 'Belmont', 'Addison', 'Sheridan', 'Wilson', 'Lawrence', 'Argyle', 'Berwyn', 'Bryn Mawr', 'Thorndale', 'Granville', 'Loyola', 'Morse', 'Jarvis', 'Howard']
START_BEFORE = 20000.0                          # (was 650) the whole of the track found south of the first station is kept
OLD_START_BEFORE = 650.0                            # the track built begins this far south of its first station (Belmont)
SPACING = 3.96                                  # the second track north of Howard (as TRACK_SPACING in src/world.h)
ABSENT = 1000.0

def load_south():
    els = [e for d in SOUTH_DIRS for e in json.load(open(os.path.join(d, 'osm_rail.json')))['elements']]
    ways = {}
    for e in els:                                    # a way cut by the edge of an extract appears in both: keep the fuller copy
        if e['type'] == 'way' and (e['id'] not in ways or len(e['geometry']) > len(ways[e['id']]['geometry'])): ways[e['id']] = e
    rels = {}
    for d in SOUTH_DIRS:
        for r in json.load(open(os.path.join(d, 'osm_relations.json')))['elements']: rels.setdefault(r['id'], r)
    stations = {}                                    # by name; other lines have stations of the same names, so every node is kept
    for e in els:
        if e['type'] == 'node' and e['tags'].get('railway') == 'station': stations.setdefault(e['tags'].get('name'), []).append((e['lat'], e['lon']))
    def chain(rid):
        """the relation's running track as one list of (lat, lon, on a bridge) from south to north"""
        segs = []
        for m in rels[rid]['members']:
            w = ways.get(m['ref']) if m['type'] == 'way' else None
            if not w or w['tags'].get('railway') != 'subway' or w['tags'].get('service') or w['tags'].get('tunnel') not in (None, 'no'): continue      # the State Street subway (1943) leaves the structure north of Armitage: not ours
            br = w['tags'].get('bridge') not in (None, 'no')
            segs.append((list(w['nodes']), [(g['lat'], g['lon']) for g in w['geometry']], br))
        ids, geo, flags = list(segs[0][0]), list(segs[0][1]), [segs[0][2]] * (len(segs[0][0]) - 1)
        rest = segs[1:]; grew = True
        while grew and rest:
            grew = False
            for k, (n, g, b) in enumerate(rest):
                if n[0] == ids[-1]: ids += n[1:]; geo += g[1:]; flags += [b] * (len(n) - 1)
                elif n[-1] == ids[-1]: ids += n[::-1][1:]; geo += g[::-1][1:]; flags += [b] * (len(n) - 1)
                elif n[-1] == ids[0]: ids = n[:-1] + ids; geo = g[:-1] + geo; flags = [b] * (len(n) - 1) + flags
                elif n[0] == ids[0]: ids = n[::-1][:-1] + ids; geo = g[::-1][:-1] + geo; flags = [b] * (len(n) - 1) + flags
                else: continue
                rest.pop(k); grew = True; break
        if geo[0][0] > geo[-1][0]: geo = geo[::-1]; flags = flags[::-1]
        return geo, flags
    return chain, stations

def loop_path(g4, via=None, east=True):
    """(lat, lon) along the track from Roosevelt Road round the Loop to where it meets g4"""
    import heapq
    ways = {}
    for d in LOOP_DIRS:
        for e in json.load(open(os.path.join(d, 'osm_rail.json')))['elements']:
            t = e.get('tags', {})
            if e['type'] == 'way' and t.get('railway') == 'subway' and t.get('tunnel') in (None, 'no'): ways[e['id']] = e
    pos, adj = {}, {}
    def dist(a, b): return math.hypot((a[0] - b[0]) * 111200.0, (a[1] - b[1]) * 82800.0)
    for w in ways.values():
        cost = 25.0 if w['tags'].get('service') else 1.0          # stay on the running track: a crossover only where there is no other way
        for n, g in zip(w['nodes'], w['geometry']): pos[n] = (g['lat'], g['lon'])
        for a, b in zip(w['nodes'], w['nodes'][1:]):
            c = dist(pos[a], pos[b]) * cost
            adj.setdefault(a, []).append((b, c)); adj.setdefault(b, []).append((a, c))
    def near(p, r): return [n for n, q in pos.items() if dist(p, q) < r]
    def run(src, targets):
        targets = set(targets); best = {src: 0.0}; prev = {}; heap = [(0.0, src)]
        while heap:
            c, n = heapq.heappop(heap)
            if c > best.get(n, 1e18): continue
            if n in targets:
                path = [n]
                while path[-1] in prev: path.append(prev[path[-1]])
                return path[::-1]
            for m, w_ in adj.get(n, []):
                if c + w_ < best.get(m, 1e18): best[m] = c + w_; prev[m] = n; heapq.heappush(heap, (c + w_, m))
        raise SystemExit('no way through the track map to a waypoint')
    running = set(n for w in ways.values() if not w['tags'].get('service') for n in w['nodes'])
    via = via or LOOP_VIA
    v0 = SOUTH_START if east else via[0]
    start = max([n for n in near(v0, 150) if n in running], key=lambda n: pos[n][1] * (1 if east else -1))       # the east track northbound, the west track southbound
    path = [start]
    for v in (via if east else via[1:]): path += run(path[-1], near(v, 150))[1:]       # (the map's nodes are far apart on straight track)
    g4n = [(la, lo) for la, lo in g4 if 41.8893 < la < 41.8925]
    path += run(path[-1], [n for n, q in pos.items() if any(dist(q, p) < 2.0 for p in g4n)])[1:]
    return [pos[n] for n in path]

def fetch():
    os.makedirs(os.path.dirname(DEM), exist_ok=True)
    urllib.request.urlretrieve('https://api.openstreetmap.org/api/0.6/relation/2400823/full', OSM)
    mid = (BBOX[0] + BBOX[2]) / 2
    for k, (a, b) in enumerate([(BBOX[0], mid), (mid, BBOX[2])]):
        url = ('https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage'
               '?bbox=%f,%f,%f,%f&bboxSR=4326&imageSR=4326&size=%d,%d&format=tiff&pixelType=F32'
               '&interpolation=RSP_BilinearInterpolation&f=image' % (a, BBOX[1], b, BBOX[3], DEM_W // 2, DEM_H))
        urllib.request.urlretrieve(url, DEM.replace('.tif', '_%d.tif' % k))

def load_osm():
    r = ET.parse(OSM).getroot()
    nodes = {n.get('id'): (float(n.get('lat')), float(n.get('lon')),
                           {t.get('k'): t.get('v') for t in n.findall('tag')}) for n in r.findall('node')}
    ways = {w.get('id'): ([x.get('ref') for x in w.findall('nd')],
                          {t.get('k'): t.get('v') for t in w.findall('tag')}) for w in r.findall('way')}
    rel = [x for x in r.findall('relation') if x.get('id') == '2400823'][0]
    chain, spans, stops = [], [], []
    for m in rel.findall('member'):
        if m.get('type') == 'node' and m.get('role', '').startswith('stop'):
            n = nodes[m.get('ref')]
            stops.append((n[2].get('name', '?'), m.get('ref')))
        if m.get('type') != 'way':
            continue
        nd, tags = ways[m.get('ref')]
        if tags.get('railway') != 'subway':
            continue
        if chain and chain[-1] != nd[0]:
            if chain[-1] == nd[-1]:
                nd = nd[::-1]
            else:
                raise SystemExit('route ways do not join at way ' + m.get('ref'))
        a = len(chain) - 1 if chain else 0
        chain += nd[1:] if chain else nd
        kind = 'bridge' if tags.get('bridge') else 'tunnel' if tags.get('tunnel') else None
        if kind:
            spans.append((kind, a, len(chain) - 1))
    return nodes, chain, spans, stops

def main():
    if '--fetch' in sys.argv:
        fetch()
    nodes, chain, spans, stops = load_osm()
    lat0, lon0 = nodes[chain[0]][0], nodes[chain[0]][1]
    # WGS84 radii of curvature at the origin: local tangent plane, good to centimetres over 10 km
    a, e2 = 6378137.0, 6.69437999014e-3
    sl = math.sin(math.radians(lat0))
    RN = a / math.sqrt(1 - e2 * sl * sl)
    RM = a * (1 - e2) / (1 - e2 * sl * sl) ** 1.5
    def enu(lat, lon):
        return ((math.radians(lon - lon0)) * RN * math.cos(math.radians(lat0)),
                (math.radians(lat - lat0)) * RM)
    Y = [enu(nodes[i][0], nodes[i][1]) for i in chain]                 # the Skokie line: east, north
    ext = [tuple(map(float, l.split(','))) for l in open(EXT) if l[0].isdigit()]
    # On to the state line. The map's line there is today's paths, which jog at every road
    # crossing; the railway was straight between its curves (re-lined for 90 mph in 1940-41).
    # So: drop points less than 15 m off the chord, then round the corners that remain
    # (Gaussian of 80 m along the line: a 10 degree corner becomes a curve of about 1.1 km radius).
    ext3 = [tuple(map(float, l.split(','))) for l in open(EXT3) if l[0].isdigit()]
    e2 = np.array([enu(la, lo) for la, lo in ext[-2:]] + [enu(*map(float, l.split(','))) for l in open(EXT2) if l[0].isdigit()])
    # Wisconsin's points are already the cleaned centre of the old double track (the old bank
    # shows in the elevation data, so the line must lie on it): they are kept to 2.5 m, not
    # 15 m, and moved half the track spacing to the right, since our line is the northbound
    # (east) track and theirs is the middle of the two.
    w3 = np.array([enu(la, lo) for la, lo in ext3 if la < CITY_LAT])
    # ... and the map's line is itself a few metres out in places. The old bank (or cutting)
    # shows in the elevation data, so the line is set by it: every 50 m, across the line, the
    # middle of the bank's flat top is found; those middles, evened out along the line (median
    # over 1 km, then a Gaussian of 300 m), say how far the map's line lies from the bank's.
    from PIL import Image as _Im
    _bands = [(np.array(_Im.open(os.path.join(ROOT, b_['file']))).astype(np.float32), tuple(b_['box'])) for b_ in json.load(open(NORTH_BANDS[1]))]
    def _hgt(en):
        lon = lon0 + np.degrees(en[:, 0] / (RN * math.cos(math.radians(lat0)))); lat = lat0 + np.degrees(en[:, 1] / RM)
        out = np.full(len(en), np.nan)
        for d_, box in _bands:
            ins = (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2])
            if not ins.any(): continue
            H_, W_ = d_.shape; fx = (lon - box[0]) / (box[2] - box[0]) * W_ - 0.5; fy = (box[3] - lat) / (box[3] - box[1]) * H_ - 0.5
            x0 = np.clip(np.floor(fx).astype(int), 0, W_ - 2); y0 = np.clip(np.floor(fy).astype(int), 0, H_ - 2); u = np.clip(fx - x0, 0, 1); v = np.clip(fy - y0, 0, 1)
            out = np.where(ins, d_[y0, x0] * (1 - u) * (1 - v) + d_[y0, x0 + 1] * u * (1 - v) + d_[y0 + 1, x0] * (1 - u) * v + d_[y0 + 1, x0 + 1] * u * v, out)
        return out
    def _bank_fit(pts):
        """for points about 50 m apart along a line: how far to the right of each the middle of the bank's top lies, evened out along the line"""
        tg = np.gradient(pts, axis=0); tg /= np.linalg.norm(tg, axis=1)[:, None]; rt = np.stack([tg[:, 1], -tg[:, 0]], axis=1)
        lat_ = np.arange(-30, 31, 1.0); mid_ = np.full(len(pts), np.nan)
        for i_ in range(len(pts)):
            h_ = _hgt(pts[i_][None, :] + rt[i_][None, :] * lat_[:, None])
            if np.isnan(h_).any(): continue
            h_ = h_ - np.polyval(np.polyfit(lat_, h_, 1), lat_)               # less the cross slope of the land
            core_ = np.abs(lat_) <= 14
            rise_ = np.median(h_[np.abs(lat_) <= 6]) - np.median(h_[np.abs(lat_) >= 22])
            if abs(rise_) < 0.6: continue                                      # no bank or cutting to be seen
            top_ = ((h_ > h_[core_].max() - 0.30) if rise_ > 0 else (h_ < h_[core_].min() + 0.30)) & core_
            if 3 <= top_.sum() <= 22: mid_[i_] = lat_[top_].mean()
        med_ = np.array([np.nanmedian(mid_[max(0, i_ - 10):i_ + 11]) if np.isfinite(mid_[max(0, i_ - 10):i_ + 11]).sum() >= 4 else np.nan for i_ in range(len(pts))])
        ok_ = np.isfinite(med_); idx_ = np.arange(len(pts))
        if ok_.sum() < 10: return np.full(len(pts), np.nan), rt, 0
        med_ = np.interp(idx_, idx_[ok_], med_[ok_])
        kg3 = np.exp(-0.5 * (np.arange(-18, 19) / 6.0) ** 2); kg3 /= kg3.sum()
        med_ = np.convolve(np.concatenate([np.full(18, med_[0]), med_, np.full(18, med_[-1])]), kg3, 'valid')
        return med_, rt, int(np.isfinite(mid_).sum())
    c3 = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(w3, axis=0), axis=1))]); tt3 = np.arange(0, c3[-1], 50.0)
    w3 = np.stack([np.interp(tt3, c3, w3[:, 0]), np.interp(tt3, c3, w3[:, 1])], axis=1)
    med_, r3, nfit_ = _bank_fit(w3)
    idx_ = np.arange(len(w3))
    med_ = np.clip(med_, -7, 7) * np.clip(idx_ / 12.0, 0, 1) * np.clip((len(w3) - 1 - idx_) / 12.0, 0, 1)      # eased in from the state line and out at Harrison Avenue
    print('Wisconsin: the line set by the bank at %d of %d places; the map lay %.1f m off it on average, %.1f m at most' % (nfit_, len(w3), float(np.abs(med_).mean()), float(np.abs(med_).max())))
    w3 = w3 + r3 * (med_ + SPACING / 2)[:, None]
    def dp(a, b, tol):
        if b <= a + 1: return [a]
        ch = e2[b] - e2[a]; nrm = np.array([-ch[1], ch[0]]) / max(np.linalg.norm(ch), 1e-9)
        d = np.abs((e2[a + 1:b] - e2[a]) @ nrm); k = int(d.argmax())
        return [a] if d[k] < tol else dp(a, a + 1 + k, tol) + dp(a + 1 + k, b, tol)
    n2_ = len(e2); e2 = np.vstack([e2, w3[1:]])
    e2 = e2[dp(0, n2_ - 1, 15.0) + dp(n2_ - 1, len(e2) - 1, 2.5) + [len(e2) - 1]]
    cs = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(e2, axis=0), axis=1))]); tt = np.arange(0, cs[-1], 10.0)
    d2 = np.stack([np.interp(tt, cs, e2[:, 0]), np.interp(tt, cs, e2[:, 1])], axis=1)
    kg = np.exp(-0.5 * (np.arange(-24, 25) * 10.0 / 80.0) ** 2); kg /= kg.sum()
    lo_ = d2[0] + (d2[0] - d2[1])[None, :] * np.arange(24, 0, -1)[:, None]; hi_ = d2[-1] + (d2[-1] - d2[-2])[None, :] * np.arange(1, 25)[:, None]
    q_ = np.vstack([lo_, d2, hi_]); d2 = np.stack([np.convolve(q_[:, 0], kg, 'valid'), np.convolve(q_[:, 1], kg, 'valid')], axis=1)
    # Each curve there becomes one circular arc between its two tangents (a railway curve is
    # an arc, not the lumpy thing a rounded-off polyline gives): the arc's radius is chosen so
    # that it passes as far inside the tangents' meeting point as the map's line does. The
    # ends of the arc are then eased (Gaussian of 40 m), standing in for the spirals.
    def arcs(d2):
        th = np.unwrap(np.arctan2(np.gradient(d2[:, 1]), np.gradient(d2[:, 0])))
        k = np.gradient(th, 10.0); n = len(d2); out = d2.copy()
        cur = np.abs(k) > 1.0 / 4000.0
        i = 0; made = []
        while i < n:
            if not cur[i]: i += 1; continue
            j = i; sg = np.sign(k[i])
            while j < n and ((cur[j] and np.sign(k[j]) == sg) or (j + 15 < n and (cur[j:j + 15] & (np.sign(k[j:j + 15]) == sg)).any() and not (cur[j:j + 15] & (np.sign(k[j:j + 15]) == -sg)).any())): j += 1
            a_, b_ = max(i - 12, 1), min(j + 12, n - 2)
            ta = d2[a_] - d2[a_ - 1]; ta /= np.linalg.norm(ta); tb = d2[b_ + 1] - d2[b_]; tb /= np.linalg.norm(tb)
            cr_ = ta[0] * tb[1] - ta[1] * tb[0]; delta = math.atan2(cr_, float(ta @ tb))
            if abs(delta) > math.radians(1.5) and abs(cr_) > 1e-6 and b_ - a_ > 6:
                A_, B_ = d2[a_], d2[b_]
                t_ = ((B_[0] - A_[0]) * tb[1] - (B_[1] - A_[1]) * tb[0]) / cr_          # A + ta t = B + tb u
                PI_ = A_ + ta * t_
                E_ = np.linalg.norm(d2[a_:b_ + 1] - PI_, axis=1).min()
                R_ = E_ / (1.0 / math.cos(delta / 2) - 1.0)
                R_ = min(R_, 0.98 * min(np.linalg.norm(PI_ - A_), np.linalg.norm(B_ - PI_)) / math.tan(abs(delta) / 2))      # the arc must fit between the two ends
                if R_ < 150.0: i = j + 1; continue                                   # a sharp junction curve keeps the map's own shape
                T_ = R_ * math.tan(abs(delta) / 2)
                PC = PI_ - ta * T_; PT = PI_ + tb * T_
                nrm = np.array([-ta[1], ta[0]]) * np.sign(delta); C_ = PC + nrm * R_
                a0 = math.atan2(PC[1] - C_[1], PC[0] - C_[0])
                seg = [A_ + (PC - A_) * u for u in np.linspace(0, 1, max(2, int(np.linalg.norm(PC - A_) / 10) + 1))[:-1]]
                seg += [C_ + R_ * np.array([math.cos(a0 + delta * u), math.sin(a0 + delta * u)]) for u in np.linspace(0, 1, max(3, int(R_ * abs(delta) / 10) + 1))]
                seg += [PT + (B_ - PT) * u for u in np.linspace(0, 1, max(2, int(np.linalg.norm(B_ - PT) / 10) + 1))[1:]]
                made.append((a_, b_, np.array(seg), R_, math.degrees(delta)))
            i = j + 1
        parts = []; last = 0
        for a_, b_, seg, R_, dg in made:
            if a_ < last: continue
            parts.append(d2[last:a_]); parts.append(seg); last = b_ + 1
            print('  curve: radius %.0f m through %.0f degrees' % (R_, dg))
        parts.append(d2[last:])
        o = np.vstack(parts)
        cs_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(o, axis=0), axis=1))]); tt_ = np.arange(0, cs_[-1], 10.0)
        o = np.stack([np.interp(tt_, cs_, o[:, 0]), np.interp(tt_, cs_, o[:, 1])], axis=1)
        kg_ = np.exp(-0.5 * (np.arange(-12, 13) * 10.0 / 40.0) ** 2); kg_ /= kg_.sum()
        lo2 = o[0] + (o[0] - o[1])[None, :] * np.arange(12, 0, -1)[:, None]; hi2 = o[-1] + (o[-1] - o[-2])[None, :] * np.arange(1, 13)[:, None]
        q2 = np.vstack([lo2, o, hi2])
        return np.stack([np.convolve(q2[:, 0], kg_, 'valid'), np.convolve(q2[:, 1], kg_, 'valid')], axis=1)
    d2 = arcs(d2)
    # North Chicago Junction. The main line goes through it on two sharp curves, left past the station and right again to
    # due north at Valley Junction (about 105 m radius each, 15 mph by the timetable): rounded over 80 m like the rest they
    # came out as one broad curve up to 30 m outside the real ones, which put the junction with the Shore Line and the East
    # Line 130 m south of its place. Here the line is laid on the map's own points (NCJ), rounded over 22 m only, and eased
    # into the line either side over 150 m of the tangents.
    if os.path.exists(NCJ):
        from scipy.spatial import cKDTree as _KD
        J_ = np.array([enu(*map(float, l.split(','))) for l in open(NCJ) if l[0].isdigit()])
        cj_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(J_, axis=0), axis=1))]); tj_ = np.arange(0, cj_[-1], 2.0)
        B_ = np.stack([np.interp(tj_, cj_, J_[:, 0]), np.interp(tj_, cj_, J_[:, 1])], axis=1)
        kj_ = np.exp(-0.5 * (np.arange(-33, 34) * 2.0 / 22.0) ** 2); kj_ /= kj_.sum()
        lo_ = B_[0] + (B_[0] - B_[1])[None, :] * np.arange(33, 0, -1)[:, None]; hi_ = B_[-1] + (B_[-1] - B_[-2])[None, :] * np.arange(1, 34)[:, None]
        qb_ = np.vstack([lo_, B_, hi_]); B_ = np.stack([np.convolve(qb_[:, 0], kj_, 'valid'), np.convolve(qb_[:, 1], kj_, 'valid')], axis=1)
        y0_, y1_ = enu(42.31500, -87.845)[1], enu(42.31930, -87.8465)[1]              # wholly on the map's points between these northings
        def w_of(y): u = np.clip(np.minimum((y - (y0_ - 150.0)) / 150.0, ((y1_ + 150.0) - y) / 150.0), 0, 1); return u * u * (3 - 2 * u)
        dq_, iq_ = _KD(B_).query(d2); w_ = w_of(d2[:, 1])
        south_ = d2[d2[:, 1] < y0_]; north_ = d2[d2[:, 1] > y1_]
        wS_ = w_[d2[:, 1] < y0_][:, None]; wN_ = w_[d2[:, 1] > y1_][:, None]
        south_ = south_ * (1 - wS_) + B_[iq_[d2[:, 1] < y0_]] * wS_; north_ = north_ * (1 - wN_) + B_[iq_[d2[:, 1] > y1_]] * wN_
        core_ = B_[(B_[:, 1] >= y0_) & (B_[:, 1] <= y1_)]
        o_ = np.vstack([south_, core_, north_])
        keep_ = np.concatenate([[True], np.linalg.norm(np.diff(o_, axis=0), axis=1) > 0.05]); o_ = o_[keep_]
        co_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(o_, axis=0), axis=1))]); to_ = np.arange(0, co_[-1], 10.0)
        off_ = float(dq_[w_ > 0.99].max()) if (w_ > 0.99).any() else 0.0
        d2 = np.stack([np.interp(to_, co_, o_[:, 0]), np.interp(to_, co_, o_[:, 1])], axis=1)
        th_ = np.unwrap(np.arctan2(np.gradient(core_[:, 1]), np.gradient(core_[:, 0]))); kk_ = np.abs(np.gradient(th_, 2.0))
        print('North Chicago Junction: laid on the map\'s points; the line was up to %.1f m off them; tightest radius there %.0f m' % (off_, 1.0 / max(float(kk_.max()), 1e-9)))
    # The rounding of corners and the fitting of arcs move the line a little again: so once more,
    # on the finished line north of the state line, the track is put where the bank says (our
    # track half the track spacing right of the bank's middle), and this time it stays.
    wi_ = np.nonzero((d2[:, 1] > enu(42.49315, -87.84499)[1] + 300) & (d2[:, 1] < enu(CITY_LAT, -87.917)[1] - 300))[0]
    if len(wi_) > 100:
        sub_ = wi_[::5]; med2_, rt2_, nfit2_ = _bank_fit(d2[sub_])
        if nfit2_:
            sh_ = np.clip(med2_ + SPACING / 2, -5, 5) * np.clip(np.arange(len(sub_)) / 12.0, 0, 1) * np.clip((len(sub_) - 1 - np.arange(len(sub_))) / 12.0, 0, 1)
            full_ = np.interp(wi_, sub_, sh_)
            tg_ = np.gradient(d2, axis=0); tg_ /= np.linalg.norm(tg_, axis=1)[:, None]
            d2[wi_] = d2[wi_] + np.stack([tg_[wi_, 1], -tg_[wi_, 0]], axis=1) * full_[:, None]
            print('Wisconsin: second fit to the bank moved the line %.1f m on average, %.1f m at most' % (float(np.abs(full_).mean()), float(np.abs(full_).max())))
    del _bands
    NEXT0 = len(Y) + len(ext) - 1                                       # node where that stretch begins
    Y = np.array(Y + [enu(la, lo) for la, lo in ext[:-1]] + [tuple(p_) for p_ in d2[d2[:, 1] > enu(*ext[-1])[1] - 1]][:-1]
                 + [enu(la, lo) for la, lo in ext3 if la >= CITY_LAT])   # on beyond the end of today's line, and the Milwaukee city line as mapped
    ycum = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Y, axis=0), axis=1))])

    # The 'L' from Wilson to Howard on track 4, then across to the Skokie line. The two do
    # not meet in the map (the Skokie line starts from a middle track), so the first 180 m
    # of the Skokie line is left out and the smoothing below draws the connection: a guess
    # at how North Shore trains ran through Howard, not the 1950 track layout.
    south_chain, lst = load_south()
    g4, f4 = south_chain(REL_TRACK4)
    gl = loop_path(g4)
    k4 = min(range(len(g4)), key=lambda i: (g4[i][0] - gl[-1][0]) ** 2 + (g4[i][1] - gl[-1][1]) ** 2)
    g4 = gl[:-1] + g4[k4:]; f4 = [True] * (len(gl) - 1) + f4[k4:]
    T4 = np.array([enu(la, lo) for la, lo in g4])
    T4all = np.array([enu(la, lo) for la, lo in g4])
    def pick(name):                                  # the station of that name that is on our track
        if name in MANUAL:
            la, lo = MANUAL[name]
            if lo is None:                           # where the track crosses that latitude, north of the Mart
                n0 = enu(la, lon0)[1]; mart = np.array(enu(*MANUAL['Merchandise Mart']))
                near = np.linalg.norm(T4all - mart, axis=1) < 900
                return T4all[np.argmin(np.where(near, np.abs(T4all[:, 1] - n0), 1e9))]
            q = np.array(enu(la, lo)); return T4all[np.argmin(np.linalg.norm(T4all - q, axis=1))]
        c = [np.array(enu(la, lo)) for la, lo in lst[name]]
        return min(c, key=lambda q: np.linalg.norm(T4all - q, axis=1).min())
    lst = {name: pick(name) for name in L_STATIONS}
    wil, how = lst[L_STATIONS[0]], lst['Howard']
    c4 = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(T4, axis=0), axis=1))])
    def along(q): return c4[np.argmin(np.linalg.norm(T4 - q, axis=1))]
    lo_i = int(np.searchsorted(c4, along(wil) - START_BEFORE))
    hi_i = int(np.searchsorted(c4, along(how) + 20))
    T4 = T4[lo_i:hi_i + 1]; f4 = f4[lo_i:hi_i]
    ky = int(np.searchsorted(ycum, 180.0))                             # first Skokie line node kept
    P = np.vstack([T4, Y[ky:]])
    nsouth = len(T4)
    sp2, k = [], 0                                                     # bridge spans as ranges of nodes
    while k < len(f4):
        if f4[k]:
            j = k
            while j < len(f4) and f4[j]: j += 1
            sp2.append(('bridge', k, j)); k = j
        else: k += 1
    spans = sp2 + [(kind, a - ky + nsouth, b - ky + nsouth) for kind, a, b in spans if a >= ky]

    # Straights are straight. The map's nodes wander a metre or two about the true line (and
    # jog where today's stations and bridges were rebuilt), which would show as S-bends in
    # tangent track. Nodes less than TOL off the chord between the nodes kept either side
    # are moved onto that chord; true curves keep their nodes (a 27 m curve of the Loop bows
    # 1.2 m off a 16 m chord). 0.6 m on the 'L', 2.5 m on the Skokie Valley line.
    def straighten(i0, i1, tol):
        def dp(a, b):
            if b <= a + 1: return [a]
            ch = P[b] - P[a]; L_ = np.linalg.norm(ch)
            if L_ < 1e-6: return [a]
            d = np.abs((P[a + 1:b] - P[a]) @ (np.array([-ch[1], ch[0]]) / L_)); k = int(d.argmax())
            return [a] if d[k] < tol else dp(a, a + 1 + k) + dp(a + 1 + k, b)
        import sys as _sys; _sys.setrecursionlimit(20000)
        keep_ = dp(i0, i1) + [i1]
        for a, b in zip(keep_[:-1], keep_[1:]):
            ch = P[b] - P[a]; L2 = float(ch @ ch)
            if L2 < 200.0 ** 2: continue                 # only true tangents: a curve's nodes stay where they are, or it would become a string of short chords
            for k in range(a + 1, b): P[k] = P[a] + ch * float((P[k] - P[a]) @ ch) / L2
    P = P.astype(float).copy()
    iw_ = int(np.argmin(np.linalg.norm(P - np.array(enu(42.49315, -87.84499)), axis=1)))      # the state line: north of it the line has been set by the bank, and is not pulled far off it
    straighten(0, nsouth - 1, 0.6); straighten(nsouth, iw_, 2.5); straighten(iw_, len(P) - 1, 0.8)
    # Wells Street from Tower 18 over the river to the curve at the Merchandise Mart (6.43 to 6.65 mi) is one straight.
    # The map has the two tracks swing apart across the Wells Street bridge, ours by nearly 3 m and the other the other
    # way, to 7.3 m between them, and close again: seen from the cab as a bulge. The owner: straight ahead, no space
    # between the tracks. The nodes between the two curves are laid on the chord between them (they lay up to 1.8 m off).
    _w0 = int(np.argmin(np.linalg.norm(P - np.array(enu(41.886144, -87.633936)), axis=1))); _w1 = int(np.argmin(np.linalg.norm(P - np.array(enu(41.889204, -87.634001)), axis=1)))
    # It is the same straight as the Wells Street tracks south of Tower 18 (the southbound line and the track beside it,
    # which run on from ours): laid on the chord between its own end nodes it stood a quarter of a degree off their line,
    # 1.5 m in 320 m. So the nodes are laid on a line through the first of them in the direction of the map's Wells
    # Street track between Van Buren and Lake Streets.
    # (read straight from the map's ways: every point of the elevated tracks in Wells Street between those streets, both
    # tracks together. Not through south_chain and loop_path: calling those here changed what the southbound track was
    # later taken to be, and with it the tracks' distance apart all down the South Side.)
    _Aw = []
    for _d in LOOP_DIRS:
        for _e in json.load(open(os.path.join(_d, 'osm_rail.json')))['elements']:
            _t = _e.get('tags', {})
            if _e['type'] == 'way' and _t.get('railway') == 'subway' and _t.get('tunnel') in (None, 'no') and not _t.get('service'):
                _Aw += [enu(g_['lat'], g_['lon']) for g_ in _e['geometry'] if 41.8776 < g_['lat'] < 41.8851 and -87.6347 < g_['lon'] < -87.6331]
    _Aw = np.unique(np.round(np.array(_Aw), 2), axis=0); _uw = np.linalg.svd(_Aw - _Aw.mean(0))[2][0]
    if _uw[1] < 0: _uw = -_uw                                              # northwards
    _pw = P[_w0:_w1 + 1].copy()
    for _k in range(_w0 + 1, _w1 + 1): P[_k] = P[_w0] + _uw * float((P[_k] - P[_w0]) @ _uw)
    print('Wells Street, Tower 18 to the Merchandise Mart: %d nodes over %.0f m laid straight on the line of Wells Street (%d of the map\'s points; moved by up to %.2f m)' % (_w1 - _w0 + 1, np.linalg.norm(P[_w1] - P[_w0]), len(_Aw), np.linalg.norm(P[_w0:_w1 + 1] - _pw, axis=1).max()))
    # centripetal Catmull-Rom through the map nodes, sampled densely
    def cr(p0, p1, p2, p3, n):
        def tj(ti, pa, pb): return ti + max(np.linalg.norm(pb - pa), 1e-6) ** 0.5
        t0 = 0.0; t1 = tj(t0, p0, p1); t2 = tj(t1, p1, p2); t3 = tj(t2, p2, p3)
        out = []
        for t in np.linspace(t1, t2, n, endpoint=False):
            A1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1
            A2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2
            A3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            B1 = (t2 - t) / (t2 - t0) * A1 + (t - t0) / (t2 - t0) * A2
            B2 = (t3 - t) / (t3 - t1) * A2 + (t - t1) / (t3 - t1) * A3
            out.append((t2 - t) / (t2 - t1) * B1 + (t - t1) / (t2 - t1) * B2)
        return out
    ext = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]])
    dense, node_at = [], []
    for i in range(len(P) - 1):
        node_at.append(len(dense))
        seg = np.linalg.norm(P[i + 1] - P[i])
        dense += cr(ext[i], ext[i + 1], ext[i + 2], ext[i + 3], max(2, int(seg / 0.5)))
    node_at.append(len(dense)); dense.append(P[-1]); dense = np.array(dense)
    sd = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(dense, axis=0), axis=1))])
    node_s = sd[node_at]

    # resample at even spacing, then relax the kinks the map's straight chords leave.
    # Gaussian of sigma 12 m along the track: pulls a 300 m radius curve inward by ~0.25 m.
    def resample(pts):
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))])
        n = int(s[-1] // STEP) + 1
        t = np.arange(n) * STEP
        return np.stack([np.interp(t, s, pts[:, 0]), np.interp(t, s, pts[:, 1])], axis=1), s[-1]
    line, _ = resample(dense)
    k = np.exp(-0.5 * (np.arange(-8, 9) * STEP / 12.0) ** 2); k /= k.sum()
    pad = 8
    for _ in range(1):
        lo = line[0] + (line[0] - line[1])[None, :] * np.arange(pad, 0, -1)[:, None]
        hi = line[-1] + (line[-1] - line[-2])[None, :] * np.arange(1, pad + 1)[:, None]
        q = np.vstack([lo, line, hi])
        line = np.stack([np.convolve(q[:, 0], k, 'valid'), np.convolve(q[:, 1], k, 'valid')], axis=1)
    line, length = resample(line)
    # Where two straights meet at a small angle (a joint the straightener left: under 2 degrees,
    # with straight track for 200 m on both sides), lay a long curve between them. A joint eased
    # over only some 50 m reads as a bend when one looks down the rails. The curve's radius is as
    # long as the straights allow, up to 30 km, and short enough that it lies within 0.3 m of the
    # joint (R (sec(d/2) - 1)), so the line stays on its bank; a joint that cannot be eased so is
    # left. Only north of Howard: on the 'L' the structure's angle points are real.
    def fillet(line, i_from):
        t_ = np.diff(line, axis=0); th = np.unwrap(np.arctan2(t_[:, 0], -t_[:, 1]))
        W, F = 8, 40
        def turn(a, b): return th[min(len(th) - 1, b)] - th[max(0, a)]
        joints = []; i = max(F, i_from)
        while i < len(th) - F:
            core = turn(i - W, i + W)
            if 0.0009 < abs(core) < np.radians(2.0) and abs(turn(i - F, i - W)) < abs(core) * 0.25 and abs(turn(i + W, i + F)) < abs(core) * 0.25:
                joints.append(i); i += 2 * W
            else: i += 1
        out = []; last = 0; done = 0
        for j_, i in enumerate(joints):
            dl = line[i - W] - line[i - F]; dl /= np.linalg.norm(dl); dr = line[i + F] - line[i + W]; dr /= np.linalg.norm(dr)
            pl, pr = line[i - W], line[i + W]
            M_ = np.array([dl, -dr]).T
            if abs(np.linalg.det(M_)) < 1e-9: continue
            a_, b_ = np.linalg.solve(M_, pr - pl); V = pl + dl * a_
            d_ = math.atan2(dl[0] * dr[1] - dl[1] * dr[0], float(dl @ dr))
            gap = min([abs(i - k) for k in joints if k != i] + [10 ** 6]) * STEP
            Tmax = min(190.0, 0.45 * gap, float(np.linalg.norm(V - line[i - F])) * 0.95, float(np.linalg.norm(line[i + F] - V)) * 0.95)
            R_ = min(30000.0, Tmax / math.tan(abs(d_) / 2), 0.3 / (1 / math.cos(abs(d_) / 2) - 1)); T_ = R_ * math.tan(abs(d_) / 2)
            A_ = V - dl * T_; B_ = V + dr * T_
            nl = np.array([-dl[1], dl[0]]) * (1 if d_ > 0 else -1); C_ = A_ + nl * R_
            ia = int(np.argmin(np.linalg.norm(line - A_, axis=1))); ib = int(np.argmin(np.linalg.norm(line - B_, axis=1)))
            if ia <= last or ib <= ia: continue
            a0 = math.atan2(*(A_ - C_)[::-1]); a1 = a0 + d_
            m_ = max(4, int(abs(d_) * R_ / 1.0))
            arc = np.array([C_ + R_ * np.array([math.cos(a0 + (a1 - a0) * q), math.sin(a0 + (a1 - a0) * q)]) for q in np.linspace(0, 1, m_)])
            seg_ = line[max(ia - 1, 0):ib + 2]; q0 = seg_[:-1]; q1 = seg_[1:]; dq = q1 - q0       # each arc point's distance from the old line (to its segments, not its points)
            tq = np.clip((((arc[:, None, :] - q0[None]) * dq[None]).sum(-1)) / np.maximum((dq * dq).sum(-1), 1e-9)[None], 0, 1)
            dev = np.sqrt(((arc[:, None, :] - (q0[None] + tq[..., None] * dq[None])) ** 2).sum(-1)).min(1).max()
            if dev > 0.5: continue
            out.append(line[last:ia]); out.append(arc); last = ib + 1; done += 1
        out.append(line[last:])
        print('joints between straights eased into long curves: %d' % done)
        return np.vstack(out)
    line, length = resample(fillet(line, int(np.argmin(np.linalg.norm(line - P[nsouth], axis=1))) + 40))
    # Where the track is gone the line follows today's map of the old right-of-way, which in places lies
    # metres to one side of the roadbed that is still there in the ground (north of Racine the line rode
    # the east slope of its own embankment). data/roadbed_shift.json holds, for places on the line as it
    # stands here, the sideways shift that the elevation data asks for; it is eased in and out.
    _rs = os.path.join(ROOT, 'data/roadbed_shift.json')
    if os.path.exists(_rs):
        from scipy.spatial import cKDTree as _KD
        _q = np.array(json.load(open(_rs))['points']); _d, _k = _KD(_q[:, :2]).query(line, k=2)
        _w = 1.0 / np.maximum(_d, 0.5); _sh = (_q[_k, 2] * _w).sum(1) / _w.sum(1) * (_d[:, 0] < 40)
        _t = np.gradient(line, axis=0); _t /= np.linalg.norm(_t, axis=1)[:, None]
        line = line + np.stack([_t[:, 1], -_t[:, 0]], axis=1) * _sh[:, None]
        print('line moved onto the old roadbed: %.1f km, up to %.1f m' % ((np.abs(_sh) > 0.5).sum() * STEP / 1000.0, np.abs(_sh).max()))
        line, length = resample(line)
    # South of Milwaukee, from Ryan Road nearly to Oklahoma Avenue (83.7 to 89.7 miles), the railroad was two straights and one curve between
    # them, and the line is laid on them. The map's points of the old right-of-way are few there (north of College Avenue one chord of 5.3 km),
    # and the line lay up to 8 m east and 5 m west of the railroad on the southern straight and up to 22 m east of it beyond the curve.
    #  - The southern straight: what is left of the banks and cuts in the elevation data at seven places between 83.6 and 86.0 miles lies on one
    #    straight line, 20.007 degrees west of north, to within 0.9 m at six of them and 2.5 m at the seventh.
    #  - The northern: Milwaukee County's air photographs of 1951, 1956, 1963 and 1967 (0.6 m to the pixel), each put right by its own error
    #    (matched block by block against the county's photograph of 2020: up to 5 m), at seventeen places between 87.2 and 90.3 miles: one
    #    straight, 0.520 degrees east of north, to within 2.2 m.
    #  - The curve: a half-degree curve (3,493 m radius) fits the photographs of 1951, 1963 and 1967 to 0.8, 0.8 and 1.1 m r.m.s.; 3,300 m and
    #    3,700 m fit half as well. ASSUMED: easements 60 m long.
    # Our track is the eastern of the two, half their spacing right of the middle. The number of stations stays, as at 5th Street below, so that
    # everything beyond keeps its distance along the line.
    _B0, _B1 = np.array([-18834.82, 97273.95]), np.array([-20315.15, 106720.82])       # (east, north) where it leaves the line as it was and rejoins it: 83.64 and 89.66 miles
    _k0, _k1 = int(np.argmin(np.linalg.norm(line - _B0, axis=1))), int(np.argmin(np.linalg.norm(line - _B1, axis=1)))
    if np.linalg.norm(line[_k0] - _B0) < 12.0 and np.linalg.norm(line[_k1] - _B1) < 12.0 and _k1 - _k0 > 1500:
        _PI, _b0, _b1, _R, _LS, _ds = np.array([-20364.5, 101469.1]), math.radians(20.007), math.radians(-0.520), 5729.58 / 0.5 * 0.3048, 60.0, 0.5
        _u0, _u1 = np.array([-math.sin(_b0), math.cos(_b0)]), np.array([-math.sin(_b1), math.cos(_b1)]); _tot = _R * (_b0 - _b1) + _LS       # (easement, arc, easement)
        _m = int(_tot / _ds) + 1; _uu = (np.arange(_m) + 0.5) * _tot / _m; _cv = np.clip(np.minimum(_uu, _tot - _uu) / _LS, 0, 1) / _R
        _h = _b0 - (np.cumsum(_cv) - _cv / 2) * _tot / _m; _e = np.vstack([[0.0, 0.0], np.cumsum(np.stack([-np.sin(_h), np.cos(_h)], axis=1) * _tot / _m, axis=0)])
        _al = np.linalg.solve(np.array([_u0, _u1]).T, -_e[-1])[0]; _e = _PI + _u0 * _al + _e                                        # its beginning so far down the southern straight that its end comes onto the northern
        _q = np.vstack([_e[0] + _u0 * np.arange(-6000.0, 0.0, _ds)[:, None], _e, _e[-1] + _u1 * np.arange(_ds, 7000.0, _ds)[:, None]])
        _tq = np.gradient(_q, axis=0); _tq /= np.linalg.norm(_tq, axis=1)[:, None]; _nq = np.stack([_tq[:, 1], -_tq[:, 0]], axis=1); _q = _q + _nq * SPACING / 2
        from scipy.spatial import cKDTree as _KDg
        _old = line[_k0:_k1 + 1].copy(); _j = _KDg(_q).query(_old)[1]; _dl = ((_old - _q[_j]) * _nq[_j]).sum(1); _i = np.arange(_k1 - _k0 + 1) * STEP
        _w = np.clip(np.minimum(_i, _i[-1] - _i) / 500.0, 0, 1); _w = _w * _w * (3 - 2 * _w)                                       # eased in and out over 500 m
        _p = _q[_j] + _nq[_j] * (_dl * (1 - _w))[:, None]; _p[0], _p[-1] = _old[0], _old[-1]
        _cp = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(_p, axis=0), axis=1))]); _tp = np.linspace(0, _cp[-1], _k1 - _k0 + 1)
        line[_k0:_k1 + 1] = np.stack([np.interp(_tp, _cp, _p[:, 0]), np.interp(_tp, _cp, _p[:, 1])], axis=1); _smke = (_k0, _old)
        print('South of Milwaukee: laid on its two straights and the half-degree curve between them (from s = %.0f to %.0f) from s = %.0f to %.0f; moved %.1f m west to %.1f m east; %.2f m long for %.0f m before (stations %.4f m apart)' %
              ((_k0 + np.argmin(np.linalg.norm(line[_k0:_k1 + 1] - _e[0], axis=1))) * STEP, (_k0 + np.argmin(np.linalg.norm(line[_k0:_k1 + 1] - _e[-1], axis=1))) * STEP, _k0 * STEP, _k1 * STEP, (_dl * _w).max(), -(_dl * _w).min(), _cp[-1], (_k1 - _k0) * STEP, _cp[-1] / (_k1 - _k0)))
    else: _smke = None; print('South of Milwaukee: NOT laid on its straights (the line does not pass where it did)')
    # Milwaukee: the private right-of-way from South 5th Street at Madison Street to South 6th Street at Scott Street,
    # re-laid on its own line. The points of the city line there (read off the 1951 county air photograph before that
    # photograph's tiles were placed truly) lay 6 to 9 m south-west of the tracks, on curves of some 50 m radius, and the
    # line swung west out of 5th Street half a block early and wandered 3 m west in 6th Street beyond. On the county's
    # photographs of 1951 and 1956 (lio.milwaukeecountywi.gov, aerial_1951 and aerial_1956, 0.2 m to the pixel; the two
    # agree to about a metre) the middle of the double track is: straight up 5th Street on the street's own line; a curve
    # to the left beginning 30 m south of Madison Street's middle; 23 m of straight, 56.5 degrees west of north, across
    # the alley; an equal curve to the right through the south-east corner of 6th and Scott Streets; straight up 6th
    # Street from 50 m north of Scott Street's middle. Fitted to thirteen places measured along it, the curves are of
    # 91 m radius (300 ft: 91.44 m fits to 0.23 m r.m.s., 76 m or 107 m to 0.9 m). ESTIMATED: the radius and the heading,
    # so found; ASSUMED: easements 20 m long at each end of each curve.
    # The line is replaced from one station to another without changing the number of stations, so that everything north
    # of it keeps its distance along the line: the new line is 1.5 m shorter than the old over 540 m, and its stations
    # stand 4.987 m apart there, not 5 (a quarter of one per cent).
    _A0, _A1 = np.array([-20153.42, 110783.26]), np.array([-20272.63, 111274.96])       # (east, north) where it leaves and rejoins the line as it was: at Greenfield Avenue, and 260 m north of Scott Street
    _k0, _k1 = int(np.argmin(np.linalg.norm(line - _A0, axis=1))), int(np.argmin(np.linalg.norm(line - _A1, axis=1)))
    if np.linalg.norm(line[_k0] - _A0) < 4.0 and np.linalg.norm(line[_k1] - _A1) < 4.0 and _k1 - _k0 > 60:
        _X1, _X3, _Y0, _R, _TH, _LS = -20154.6, -20272.6, 110867.296, 91.44, math.radians(56.46), 20.0      # 5th Street's line, 6th Street's, where the first easement begins
        def _core(lm, ds=0.05):
            la = _TH * _R - _LS; x, y, h = _X1, _Y0, 0.0; out = [(x, y)]
            for L_, c0, c1 in ((_LS, 0, 1 / _R), (la, 1 / _R, 1 / _R), (_LS, 1 / _R, 0), (lm, 0, 0), (_LS, 0, -1 / _R), (la, -1 / _R, -1 / _R), (_LS, -1 / _R, 0)):
                m_ = max(1, int(round(L_ / ds))); d_ = L_ / m_
                for i_ in range(m_):
                    c_ = c0 + (c1 - c0) * (i_ + 0.5) / m_; hm = h + c_ * d_ / 2
                    x -= math.sin(hm) * d_; y += math.cos(hm) * d_; h += c_ * d_; out.append((x, y))
            return np.array(out)
        _lo, _hi = 0.0, 80.0                                                # the straight between the curves: as long as brings the line onto 6th Street's
        for _ in range(60):
            _m = (_lo + _hi) / 2
            if _core(_m)[-1, 0] > _X3: _lo = _m
            else: _hi = _m
        _c = _core((_lo + _hi) / 2)
        _old = line[_k0 - 4:_k1 + 5].copy()
        def _tie(y_from, y_to, xline, into):                                # from the old line onto a street's line (or back), eased over the northings between
            ys = np.arange(y_from, y_to, 0.05); xo = np.interp(ys, _old[:, 1], _old[:, 0])
            w_ = np.clip((ys - y_from) / (min(y_to, y_from + 56.74) - y_from), 0, 1) if into else np.clip((y_to - ys) / (y_to - max(y_from, y_to - 49.96)), 0, 1)
            w_ = w_ * w_ * (3 - 2 * w_)
            return np.stack([xo * (1 - w_) + xline * w_, ys], axis=1)
        _p = np.vstack([_tie(line[_k0, 1], _c[0, 1], _X1, True), _c[1:], _tie(_c[-1, 1], line[_k1, 1], _X3, False)[1:], line[_k1][None]])
        _cp = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(_p, axis=0), axis=1))]); _tp = np.linspace(0, _cp[-1], _k1 - _k0 + 1)
        _new = np.stack([np.interp(_tp, _cp, _p[:, 0]), np.interp(_tp, _cp, _p[:, 1])], axis=1)
        print('Milwaukee, 5th Street to 6th Street: re-laid from s = %.0f to %.0f on curves of %.1f m radius, %.1f degrees, %.1f m of straight between; %.2f m long for %.0f m before (stations %.4f m apart); moved by up to %.2f m' %
              (_k0 * STEP, _k1 * STEP, _R, math.degrees(_TH), (_lo + _hi) / 2, _cp[-1], (_k1 - _k0) * STEP, _cp[-1] / (_k1 - _k0), np.linalg.norm(_new - line[_k0:_k1 + 1], axis=1).max()))
        line[_k0:_k1 + 1] = _new
    else: print('Milwaukee, 5th Street to 6th Street: NOT re-laid (the line does not pass where it did)')
    # The line on the photographed roadbed (data/alignment_1950.json; docs/DATA.md, "The line on the photographed roadbed"). North of
    # Dempster Street the line above is today's map of the abandoned right-of-way with every point less than 15 m off the chord dropped and
    # the corners rounded, which cuts the railroad's curves short and in places runs beside its roadbed. The period air photographs show
    # where the two tracks lay; each stretch that lay more than a few metres off is laid here on the photographed place, in straights, curves
    # and easements, between two stations of the line as it stands (found by their coordinates) and with the number of stations it had, so
    # that no distance along the line changes beyond it.
    _al = os.path.join(ROOT, 'data/alignment_1950.json')
    if os.path.exists(_al):
        for _z in json.load(open(_al))['stretches']:
            _f, _t, _q = np.array(_z['from']), np.array(_z['to']), np.array(_z['points'])
            _k0, _k1 = int(np.argmin(np.linalg.norm(line - _f, axis=1))), int(np.argmin(np.linalg.norm(line - _t, axis=1)))
            if np.linalg.norm(line[_k0] - _f) > 200.0 and np.linalg.norm(line[_k1] - _t) > 200.0: continue      # (not on this line at all: another line's build)
            if not (np.linalg.norm(line[_k0] - _f) < 1.0 and np.linalg.norm(line[_k1] - _t) < 1.0 and _k1 > _k0 + 20):
                print('%s: NOT laid on the photographed roadbed (the line does not pass where it did: %.1f m and %.1f m off)' % (_z['name'], np.linalg.norm(line[_k0] - _f), np.linalg.norm(line[_k1] - _t))); continue
            _q[0], _q[-1] = line[_k0], line[_k1]
            _cq = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(_q, axis=0), axis=1))]); _tq = np.linspace(0, _cq[-1], _k1 - _k0 + 1)
            _old = line[_k0:_k1 + 1].copy(); line[_k0:_k1 + 1] = np.stack([np.interp(_tq, _cq, _q[:, 0]), np.interp(_tq, _cq, _q[:, 1])], axis=1)
            print('%s: laid on the photographed roadbed from s = %.0f to %.0f; moved up to %.1f m; %.2f m long for %.0f m before (stations %.4f m apart)' %
                  (_z['name'], _k0 * STEP, _k1 * STEP, np.linalg.norm(line[_k0:_k1 + 1] - _old, axis=1).max(), _cq[-1], (_k1 - _k0) * STEP, _cq[-1] / (_k1 - _k0)))
    n = len(line)
    S = np.arange(n) * STEP
    # The railroad's own heights about 1950 where today's ground no longer has them (data/profile_1950.json, tools/profile_1950.py; docs/DATA.md,
    # "The railroad's banks, cuttings and bridges as they were"): the stretches are found on the line here, their banks and cuttings are laid in
    # the ground as it is read below, and their rails are set once the line's own heights are made. North of Howard Street only: the stations
    # that the later steps move (Roosevelt Road, Tower 18) are far to the south.
    P50 = profile_1950.lay(line, lat0, lon0, RN, RM, STEP, say=print); P50D = profile_1950.load()
    scale = (n - 1) * STEP / node_s[-1]          # map-node distances onto the smoothed line, roughly
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]
    # ... and exactly: smoothing shortens the line at its curves, not evenly, so one factor over
    # 80 km puts a bridge 15 m from its street. Each node is projected onto the finished line
    # near where the factor says it lies.
    def _onto(i):
        k0 = int(round(node_s[i] * scale / STEP)); a_ = max(0, k0 - 16); b_ = min(n, k0 + 17)
        k = a_ + int(np.argmin(((line[a_:b_] - P[i]) ** 2).sum(1)))
        return float(min(max(k * STEP + (P[i] - line[k]) @ tan[k], 0.0), (n - 1) * STEP))
    node_f = np.array([_onto(i) for i in range(len(P))])
    print('map nodes onto the line: largest shift from the even stretch %.1f m' % np.abs(node_f - node_s * scale).max())
    right = np.stack([tan[:, 1], -tan[:, 0]], axis=1)          # east,north: right of travel

    # elevation raster
    halves = [DEM.replace('.tif', '_%d.tif' % k) for k in (0, 1)]         # fetched in two halves, west then east
    dem = np.hstack([np.array(Image.open(h)) for h in halves]).astype(np.float64)
    dems = [(np.array(Image.open(p)).astype(np.float64), box) for p, box in SOUTH_DEMS]
    for d_, box_ in dems: ground_1950.refill(d_, box_, say=print)           # (the Illinois Central's yard by the Loop)
    ground_1950.refill(dem, BBOX, say=print)                                # (Glenview Road, level under today's expressway bridge)
    ndems = [(np.array(Image.open(os.path.join(ROOT, b['file']))).astype(np.float64), tuple(b['box'])) for nb_ in NORTH_BANDS for b in json.load(open(nb_))]
    for d_, box_ in ndems: ground_1950.refill(d_, box_, say=print)          # (ground a road of later years has cut, put back: tools/ground_1950.py)
    def sample(d, box, lon, lat):
        H_, W_ = d.shape
        fx = (lon - box[0]) / (box[2] - box[0]) * W_ - 0.5
        fy = (box[3] - lat) / (box[3] - box[1]) * H_ - 0.5
        x0 = np.clip(np.floor(fx).astype(int), 0, W_ - 2); y0 = np.clip(np.floor(fy).astype(int), 0, H_ - 2)
        u = np.clip(fx - x0, 0, 1); v = np.clip(fy - y0, 0, 1)
        return (d[y0, x0] * (1 - u) * (1 - v) + d[y0, x0 + 1] * u * (1 - v) +
                d[y0 + 1, x0] * (1 - u) * v + d[y0 + 1, x0 + 1] * u * v)
    def height_raw(en):
        lon = lon0 + np.degrees(en[..., 0] / (RN * math.cos(math.radians(lat0))))
        lat = lat0 + np.degrees(en[..., 1] / RM)
        out = np.full(np.shape(lon), np.nan)                               # nan: outside every raster
        for d, box in reversed(dems):
            inside = (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2])
            out = np.where(inside, sample(d, box, lon, lat), out)
        in_n = (lat >= BBOX[1]) & (lon >= BBOX[0]) & (lon <= BBOX[2]) & (lat <= BBOX[3])
        out = np.where(in_n, sample(dem, BBOX, lon, lat), out)
        for d, box in ndems:
            inside = (lat > BBOX[3]) & (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2])
            out = np.where(inside, sample(d, box, lon, lat), out)
        return out
    # Earthworks later than 1950 are taken out of the ground: the fills, cuts and ramps of the
    # freeways, and of the highways named in FLATTEN_NAMES, which today's elevation data
    # carries. Along each such road, for its half width, the ground is replaced by a straight
    # run between the ground just beyond its two sides (easing in over 12 m). What stood there
    # in 1950 is not known; this only removes what certainly did not.
    import glob as _g
    from scipy.spatial import cKDTree as _KD
    _fp, _fn, _fh = [], [], []
    # (Which roads are near enough is asked of the line as it lay before it was put on its straights south of Milwaukee, 24 m off at most: where
    # two ways share a point the nearest is the one the tree comes to first, and a list a few points longer changed the ground 100 km away.)
    _tl = line.copy()
    if _smke: _tl[_smke[0]:_smke[0] + len(_smke[1])] = _smke[1]
    _thin = _KD(_tl[::10])
    for fn_ in [os.path.join(d_, 'osm_roads.json') for d_ in SOUTH_DIRS + [os.path.join(ROOT, 'build/south4'), os.path.join(ROOT, 'build/south5'), os.path.join(ROOT, 'build/north2'), os.path.join(ROOT, 'build/wis')]] + sorted(_g.glob(os.path.join(ROOT, 'build/scene/osm_[ACN].json'))):
        if not os.path.exists(fn_): continue
        for e in json.load(open(fn_))['elements']:
            t = e.get('tags', {})
            if e['type'] != 'way' or 'geometry' not in e or not (t.get('highway') in ('motorway', 'motorway_link') or t.get('name') in FLATTEN_NAMES): continue
            q = np.array([enu(g_['lat'], g_['lon']) for g_ in e['geometry']])
            if len(q) < 2 or _thin.query(q)[0].min() > 1500: continue
            cs_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
            if cs_[-1] < 1: continue
            tt_ = np.linspace(0, cs_[-1], max(2, int(cs_[-1] / 8.0) + 1)); d_ = np.stack([np.interp(tt_, cs_, q[:, 0]), np.interp(tt_, cs_, q[:, 1])], axis=1)
            tg_ = np.gradient(d_, axis=0); tg_ /= np.maximum(np.linalg.norm(tg_, axis=1), 1e-9)[:, None]
            _fp.append(d_); _fn.append(np.stack([-tg_[:, 1], tg_[:, 0]], axis=1)); _fh.append(np.full(len(d_), 45.0 if t.get('highway') == 'motorway' else 30.0))
    if _fp:
        _fp, _fn, _fh = np.vstack(_fp), np.vstack(_fn), np.concatenate(_fh); _ft = _KD(_fp)
        print('earthworks later than 1950 flattened along %.1f km of road' % (len(_fp) * 8 / 1000.0))
    def height(en): return profile_1950.heights(P50, en, height_today(en))      # ... and on the ground so cleared, the railroad's own banks and cuttings of 1950 (the stretches laid above)
    def height_today(en):
        h = height_raw(en)
        if not len(_fp): return h
        shp = np.shape(h); flat = np.asarray(en, float).reshape(-1, 2); hf = np.array(h, float).reshape(-1)
        d_, i_ = _ft.query(flat, distance_upper_bound=60.0)
        m_ = np.isfinite(d_)
        if m_.any():
            q, nr, hw_ = _fp[i_[m_]], _fn[i_[m_]], _fh[i_[m_]]
            u = ((flat[m_] - q) * nr).sum(1); reach = (hw_ + 20.0)[:, None]
            a_, b_ = height_raw(q + nr * reach), height_raw(q - nr * reach)
            hn = b_ + (a_ - b_) * np.clip((u + hw_ + 20.0) / (2 * (hw_ + 20.0)), 0, 1)
            w_ = np.clip((hw_ + 12.0 - d_[m_]) / 12.0, 0, 1); w_ = w_ * w_ * (3 - 2 * w_)
            ok_ = np.isfinite(hn)
            hf[m_] = np.where(ok_, hf[m_] + (hn - hf[m_]) * w_, hf[m_])
        return hf.reshape(shp)
    # centre-line ground: median over a 3 m wide, 5 m long patch
    patch = [height(line + right * o + tan * f) for o in (-1.5, 0, 1.5) for f in (-2, 0, 2)]
    raw = np.median(np.array(patch), axis=0)

    # bridges: bare-earth data shows the road or water underneath. Bridge the gap linearly.
    span_s = [(kind, node_f[a], node_f[min(b, len(P) - 1)]) for kind, a, b in spans]
    NORTH_S0 = float(node_f[NEXT0 - ky + nsouth])
    # A bridge named in a written source is still built only where today's ground drops under
    # the line there (2 m or more): a caption is not proof, and without the drop there is no
    # headroom to model. (Salem Boulevard, Zion, fails this: taken as a level crossing.)
    sc_ = float(S[np.argmin(np.linalg.norm(line - np.array(enu(*VIADUCT[:2])), axis=1))]); span_s.append(('bridge', sc_ - VIADUCT[2], sc_ + VIADUCT[2]))
    # (the bridges built whatever the ground shows, RAIL_UNDER and the file's `under`, further on: found first, so that one of those below that is
    # the same bridge is not built a second time inside it, as the Milwaukee Road's would be now that its bank stands in the ground again)
    forced_ = [(float(S[np.argmin(np.linalg.norm(line - np.array(enu(la_, lo_)), axis=1))]), half_) for la_, lo_, half_ in RAIL_UNDER + [(c_['at'][0], c_['at'][1], c_['half']) for c_ in P50D.get('under', [])]
               if np.linalg.norm(line - np.array(enu(la_, lo_)), axis=1).min() < 60.0]
    for la_, lo_, half_ in NORTH_BRIDGES + WIS_BRIDGES:
        kc = int(np.argmin(np.linalg.norm(line - np.array(enu(la_, lo_)), axis=1))); h_ = int(half_ / STEP) + 1
        drop_ = min(np.median(raw[kc - 40:kc - h_ - 3]), np.median(raw[kc + h_ + 4:kc + 41])) - raw[kc - h_:kc + h_ + 1].min()
        own_ = any(abs(float(S[kc]) - sc_) < hf_ for sc_, hf_ in forced_)
        print('  bridge at %.4f: ground drops %.1f m%s' % (la_, drop_, ' (built further on, whatever the ground shows)' if own_ else '' if drop_ >= 2.0 else ' (not bridged)'))
        if drop_ >= 2.0 and not own_: span_s.append(('bridge', float(S[kc]) - half_, float(S[kc]) + half_))
    # ... and the streets the period photographs show passing under the line where today's ground is level, the bridge gone and the street filled up
    # to the roadbed (data/profile_1950.json, `under`): built whatever the ground shows, as for a railway; the street is dug down under the bridge
    # when the world is built (src/world.cpp, road_adjust).
    for sc_, half_ in forced_: span_s.append(('bridge', sc_ - half_, sc_ + half_))
    # (`whole` in the same file: a bank that the photographs show unbroken where a street has been cut through it since)
    WHOLE = WHOLE_1950 + [(tuple(c_['from']), tuple(c_['to'])) for c_ in P50D.get('whole', []) if np.linalg.norm(line - np.array(enu(*c_['from'])), axis=1).min() < 60.0]
    gone_s = [tuple(float(S[np.argmin(np.linalg.norm(line - np.array(enu(*e_)), axis=1))]) for e_ in g_) for g_ in GONE_FILLS + WHOLE]
    whole_s = [tuple(sorted(float(S[np.argmin(np.linalg.norm(line - np.array(enu(*e_)), axis=1))]) for e_ in g_)) for g_ in WHOLE]
    HOWARD = float(node_f[nsouth] - ycum[ky])                  # where distance zero of the Skokie line now lies
    JOIN = float(node_f[nsouth - 1])                           # the last of track 4
    # Today's map shows one long viaduct from Wilson to north of Bryn Mawr: the embankment of
    # 1914-22 was replaced by a concrete structure in 2021-25, and the elevation data shows the
    # ground under it. In 1950 the steel structure ended north of Lawrence Avenue and solid
    # fill began. So: keep the steel as a bridge, put the fill back at the level the line has
    # at either end, and bridge only the streets that pass under (from the street map).
    lawrence = float(S[np.argmin(np.linalg.norm(line - lst['Lawrence'], axis=1))])
    long_ = [sp for sp in span_s if sp[0] == 'bridge' and sp[1] < lawrence + 60 < sp[2]]      # today's viaduct running on north past Lawrence
    refill = (0.0, 0.0)
    if True:
        a1 = long_[0][2] if long_ else lawrence + 60
        refill = (lawrence + 60, a1)
        # everything from the start to north of Lawrence is one steel structure
        span_s = [sp for sp in span_s if not (sp[0] == 'bridge' and sp[1] < lawrence + 60)] + [('bridge', 0.0, lawrence + 60)]
        for e in [e_ for d_ in SOUTH_DIRS for e_ in json.load(open(os.path.join(d_, 'osm_roads.json')))['elements']]:
            t = e.get('tags', {})
            if e['type'] != 'way' or t.get('highway') not in ('primary', 'secondary', 'tertiary', 'residential', 'unclassified'): continue
            q = np.array([enu(g['lat'], g['lon']) for g in e['geometry']])
            for i in range(len(q) - 1):
                mid = (q[i] + q[i + 1]) / 2
                k = int(np.argmin(np.linalg.norm(line - mid, axis=1)))
                if not (refill[0] + 10 < S[k] < refill[1] - 10): continue
                d0, d1 = (q[i] - line[k]) @ right[k], (q[i + 1] - line[k]) @ right[k]
                if d0 * d1 > 0 or abs((mid - line[k]) @ tan[k]) > np.linalg.norm(q[i + 1] - q[i]): continue      # does this piece cross our track?
                sc_ = S[k] + (q[i] + (q[i + 1] - q[i]) * (d0 / (d0 - d1)) - line[k]) @ tan[k]
                half = {'primary': 12.5, 'secondary': 11.5}.get(t.get('highway'), 10.0)
                if not any(a - 15 < sc_ < b + 15 for kd, a, b in span_s if kd == 'bridge'): span_s.append(('bridge', sc_ - half, sc_ + half))
        span_s.sort(key=lambda sp: sp[1])
    # North of Howard: where a street meets the line and the ground along the line drops sharply
    # just there (the gap a street makes in an embankment, which the bare-earth elevation data
    # shows), the railway bridged the street: it was not a crossing on the level with the road
    # ramped up to the rails. A drop of 2.5 m or more below the ground 50 to 200 m either side.
    import glob as _glob
    found_ = []; street_x = []                 # street_x: where every street meets the line north of Howard
    for fn_ in sorted(_glob.glob(os.path.join(ROOT, 'build/scene/osm_[ACN].json'))) + [os.path.join(ROOT, 'build/north2/osm_roads.json'), os.path.join(ROOT, 'build/wis/osm_roads.json')]:
        for e in json.load(open(fn_))['elements']:
            t = e.get('tags', {})
            if e['type'] != 'way' or t.get('highway') not in ('primary', 'secondary', 'tertiary', 'residential', 'unclassified', 'trunk') or 'geometry' not in e: continue
            if t.get('bridge') not in (None, 'no'): continue               # the street itself goes over
            if t.get('name') in LEVEL_1950: continue                        # a level crossing in 1950 on the evidence of the 1958 map, whatever the ground shows today
            if e.get('id') in WAYS_NOT_IN_1950 - RAILROAD_IN_1950: continue      # a street laid since: the railway did not bridge it, and it is no crossing (but where it lies in the place of a railroad's tracks, those it did bridge)
            q = np.array([enu(g['lat'], g['lon']) for g in e['geometry']])
            for i in range(len(q) - 1):
                mid = (q[i] + q[i + 1]) / 2
                k = int(np.argmin(((line[::4] - mid) ** 2).sum(1))) * 4
                k = max(0, k - 6) + int(np.argmin(((line[max(0, k - 6):k + 7] - mid) ** 2).sum(1)))
                if S[k] < JOIN + 300 or k < 45 or k > n - 45: continue
                d0, d1 = (q[i] - line[k]) @ right[k], (q[i + 1] - line[k]) @ right[k]
                if d0 * d1 > 0 or abs((mid - line[k]) @ tan[k]) > np.linalg.norm(q[i + 1] - q[i]): continue
                sc_ = S[k] + (q[i] + (q[i + 1] - q[i]) * (d0 / (d0 - d1)) - line[k]) @ tan[k]
                kc = int(round(sc_ / STEP))
                if any(a_ < sc_ < b_ for a_, b_ in whole_s): continue                # the bank was whole here in 1950: nothing passed under, and nothing crossed
                street_x.append((float(sc_), {'primary': 12.5, 'secondary': 11.5, 'trunk': 14.0}.get(t.get('highway'), 10.0), t.get('name', '')))
                if kc < 45 or kc > n - 45: continue
                around = np.concatenate([raw[kc - 40:kc - 10], raw[kc + 11:kc + 41]]); here_ = raw[kc - 2:kc + 3].min()
                drop = min(np.median(raw[kc - 40:kc - 10]), np.median(raw[kc + 11:kc + 41])) - here_
                if drop < 2.5: continue
                half = {'primary': 12.5, 'secondary': 11.5, 'trunk': 14.0}.get(t.get('highway'), 10.0)
                if not any(a_ - 15 < sc_ < b_ + 15 for kd, a_, b_ in span_s if kd == 'bridge'):
                    span_s.append(('bridge', sc_ - half, sc_ + half)); found_.append((round(float(sc_)), t.get('name', ''), round(float(drop), 1)))
    span_s.sort(key=lambda sp: sp[1])
    print('streets bridged by the railway, found from the ground:', found_)
    # the other three tracks as lateral offsets from ours, and the line southbound trains take
    trk = np.full((n, 3), ABSENT); sb = np.full(n, -SPACING)
    isouth = S <= JOIN
    for col, rid in enumerate((REL_TRACK3, REL_TRACK2, REL_TRACK1)):
        g, _ = south_chain(rid)
        q = np.array([enu(la, lo) for la, lo in g])
        seg = np.linalg.norm(np.diff(q, axis=0), axis=1)
        dq = np.vstack([q[i] + (q[i + 1] - q[i]) * t for i in range(len(q) - 1) for t in np.linspace(0, 1, max(2, int(seg[i])), endpoint=False)[:, None]])
        for i in np.nonzero(isouth)[0]:
            d = dq - line[i]
            m = np.abs(d @ tan[i]) < 2.0                               # square across from this station
            if not m.any(): continue
            lat_ = d[m] @ right[i]
            lat_ = lat_[(lat_ < -2.5) & (lat_ > -40)]
            if len(lat_): trk[i, col] = lat_.max()
    # in order: each track lies further left than the one before; fill short gaps
    for col in range(3):
        v = trk[:, col]; ok = (v < ABSENT) & isouth
        if ok.any(): v[isouth] = np.interp(np.nonzero(isouth)[0], np.nonzero(ok)[0], v[ok])
        # (The map's track 1 is first found square across from ours on the Wells Street bridge, north of the Loop; south
        # of that the distance was simply carried on from the first station that has one. That station's distance was the
        # 7.3 m of the tracks' swing apart over the bridge, so 7.3 m is what the southbound track has stood from ours all
        # down the South Side, and the incline at 17th Street, the South Side's other tracks and the CTA's courses are
        # laid out on it. The bridge's swing is gone (0.2.25); the South Side keeps the 7.3 m. ASSUMED there, as before.)
        if col == 2 and ok.any():
            _f1 = int(np.nonzero(ok)[0][0]); v[:_f1] = -7.2985
            print('track 1 is first on the map at s = %.0f; south of it the southbound track is kept %.2f m from ours' % (S[_f1], 7.2985))
        kk = np.exp(-0.5 * (np.arange(-6, 7) * STEP / 10.0) ** 2); kk /= kk.sum()
        sm = np.convolve(np.concatenate([np.full(6, v[0]), v[isouth], np.full(6, v[isouth][-1])]), kk, 'valid')
        v[isouth] = sm
        # South of the subway portal near Armitage today's map has two tracks where the
        # structure of 1950 carried four: the middle pair is left out there, not invented.
        if col < 2 and ok.any(): v[:np.nonzero(ok)[0][0]] = ABSENT
    trk[:, 2] = np.where(isouth, np.minimum(trk[:, 2], -3.4), trk[:, 2])      # the map's pair pinches together on the sharpest curves
    for col in (0, 1): trk[:, col] = np.where((trk[:, col] < ABSENT) & ((trk[:, col] < trk[:, 2] + 3.0) | (trk[:, col] > -3.0)), ABSENT, trk[:, col])      # no room for it beside track 1
    # In 1950 the structure carried four tracks from Chicago Avenue north, as it does beyond Armitage; today's map has two
    # south of the subway portal. The middle pair is carried on south from where the map has it begin (the portal) to 150 m
    # north of Chicago Avenue station, at the distances it has there; the southbound track is moved out to make room for it
    # further down, and the pair begins with a switch off each outer track, as every track does.
    _p0 = int(np.nonzero((trk[:, 0] < ABSENT) & (trk[:, 1] < ABSENT) & isouth)[0][0]); SUBWAY_PORTAL = float(S[_p0])
    _chi = int(np.argmin(np.linalg.norm(line[:int(16000 / STEP)] - np.array(enu(41.89681, -87.63565)), axis=1))) + int(150 / STEP)
    if _chi < _p0: trk[_chi:_p0, 0] = trk[_p0, 0]; trk[_chi + int(40 / STEP):_p0, 1] = trk[_p0, 1]      # (track 2 leaves the southbound 40 m on, once that has begun to swing out)
    # through Howard the southbound line swings from the second track of the Skokie line to track 1
    b0, b1 = JOIN - 40, JOIN + 140
    w = np.clip((S - b0) / (b1 - b0), 0, 1); w = w * w * (3 - 2 * w)
    o1 = np.where(isouth, trk[:, 2], trk[isouth][-1, 2])
    sb = o1 * (1 - w) + (-SPACING) * w
    trk[:, 2] = np.where(S <= b1, sb, ABSENT)
    trk[S > JOIN, 0] = ABSENT; trk[S > JOIN, 1] = ABSENT
    trk[S > b1, 0] = -SPACING
    # ---- the southbound way round the Loop ----
    g1, _ = south_chain(REL_TRACK1)
    gs = loop_path(g1, LOOP_VIA_SB, east=False)
    A = np.array([enu(la, lo) for la, lo in gs])
    sa = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(A, axis=0), axis=1))])
    ta = np.arange(0, sa[-1], 1.0); A = np.stack([np.interp(ta, sa, A[:, 0]), np.interp(ta, sa, A[:, 1])], axis=1)
    ka = np.exp(-0.5 * (np.arange(-18, 19) / 6.0) ** 2); ka /= ka.sum()
    A[18:-18] = np.stack([np.convolve(A[:, 0], ka, 'valid'), np.convolve(A[:, 1], ka, 'valid')], axis=1)
    def nearest(q):                                                    # station of the route nearest each point, and how far
        k = np.empty(len(q), int); d = np.empty(len(q))
        for a0 in range(0, len(q), 500):
            dd = np.linalg.norm(q[a0:a0 + 500, None, :] - line[None, :3600, :], axis=2); k[a0:a0 + 500] = dd.argmin(1); d[a0:a0 + 500] = dd.min(1)
        return k, d
    kA, dA = nearest(A)
    far = np.nonzero(dA > 9.0)[0]
    a0, a1 = max(int(far[0]) - 40, 0), min(int(far[-1]) + 40, len(A) - 1)      # where it leaves our side at Tower 12, and comes back at Tower 18
    # beside our line (south of Tower 12, north of Tower 18) this is the southbound track: take its real distance from ours
    for i in list(range(0, kA[a0] + 1)) + list(range(kA[a1], kA[-1] + 1)):
        d_ = A - line[i]; m = np.abs(d_ @ tan[i]) < 2.0
        if m.any():
            l_ = (d_[m] @ right[i]); l_ = l_[(l_ < -2.5) & (l_ > -9)]
            if len(l_): sb[i] = l_.max()
    # Round the Loop itself the track beside ours is the inner Loop track: taken from the map
    # (the nearest running track to our left), not carried over from further north.
    lw = []
    for d_ in LOOP_DIRS:
        for e in json.load(open(os.path.join(d_, 'osm_rail.json')))['elements']:
            t_ = e.get('tags', {})
            if e['type'] == 'way' and t_.get('railway') == 'subway' and t_.get('tunnel') in (None, 'no') and not t_.get('service'):
                q_ = np.array([enu(g['lat'], g['lon']) for g in e['geometry']])
                for a_, b_ in zip(q_[:-1], q_[1:]): lw.append(a_ + (b_ - a_) * np.linspace(0, 1, max(2, int(np.linalg.norm(b_ - a_))))[:, None])
    lw = np.vstack(lw)
    for i in range(kA[a0] + 1, kA[a1]):
        d_ = lw - line[i]; m = (np.abs(d_ @ tan[i]) < 2.0)
        l_ = (d_[m] @ right[i]) if m.any() else np.array([]); l_ = l_[(l_ < -2.5) & (l_ > -7.5)]
        sb[i] = l_.max() if len(l_) else -3.8
    # 17th Street junction (State Street subway, 1943). The subway's two tracks came up between the 'L' tracks: its southbound
    # track runs straight on into the South Side's southbound track, and the southbound 'L' track from Roosevelt Road was moved
    # out round the incline, coming in to it by a switch about 17th Street (as today's map still has it, 11.2 m from ours).
    # Today's map gave the incline's own track here (the nearer one); the swing is put back. The incline itself: tools/old_l.py.
    def _k_lat(la_): return int(np.argmin(np.linalg.norm(line[:int(9000 / STEP)] - np.array(enu(la_, -87.6265)), axis=1)))
    for (la0_, la1_, v0_, v1_) in ((41.85970, 41.86042, 0.0, 1.0), (41.86042, 41.86294, 1.0, 1.0), (41.86294, 41.86375, 1.0, 0.0)):
        i0_, i1_ = _k_lat(la0_), _k_lat(la1_)
        for i in range(i0_, i1_ + 1):
            u_ = (i - i0_) / max(i1_ - i0_, 1); u_ = u_ * u_ * (3 - 2 * u_)
            sb[i] = -7.3 - 3.9 * (v0_ + (v1_ - v0_) * u_)
    lo_, hi_ = 0, kA[-1] + 1
    sb[lo_:hi_] = np.convolve(np.concatenate([np.full(6, sb[lo_]), sb[lo_:hi_], np.full(6, sb[hi_ - 1])]), np.exp(-0.5 * (np.arange(-6, 7) / 2.0) ** 2) / np.exp(-0.5 * (np.arange(-6, 7) / 2.0) ** 2).sum(), 'valid')
    sb = np.minimum(sb, -3.4); trk[:hi_, 2] = sb[:hi_]
    # ---- the middle pair of the four tracks: unbroken, and begun and ended with a switch ----
    # Where the map's four tracks pinch together on a curve the middle ones had been dropped for want
    # of room, leaving a gap in a track (at Armitage, north of Sheridan, at Loyola). They are carried
    # across instead, and the tracks outside them moved out to keep MIN_GAP between centres. And a
    # track does not begin or end in mid-air: over TURNOUT metres it leaves, or joins, the track
    # beside it (track 3 ours, track 2 the southbound), so that every track connects.
    MIN_GAP, TURNOUT = 3.3, 60.0
    for col in (0, 1):
        v = trk[:, col]; idx = np.nonzero((v < ABSENT) & isouth)[0]
        for g_ in np.nonzero(np.diff(idx) > 1)[0]:
            i0_, i1_ = idx[g_], idx[g_ + 1]
            if (i1_ - i0_) * STEP < 400: v[i0_:i1_ + 1] = np.interp(np.arange(i0_, i1_ + 1), [i0_, i1_], [v[i0_], v[i1_]])
    h0, h1 = trk[:, 0] < ABSENT, trk[:, 1] < ABSENT
    trk[:, 0] = np.where(h0 & isouth, np.minimum(trk[:, 0], -MIN_GAP), trk[:, 0])
    trk[:, 1] = np.where(h1 & h0 & isouth, np.minimum(trk[:, 1], trk[:, 0] - MIN_GAP), trk[:, 1])
    push = np.where(h1 & isouth, np.minimum(trk[:, 2], trk[:, 1] - MIN_GAP) - trk[:, 2], 0.0)
    kp_ = np.exp(-0.5 * (np.arange(-8, 9) / 3.0) ** 2); kp_ /= kp_.sum()
    push = np.minimum(push, np.convolve(np.concatenate([np.zeros(8), push, np.zeros(8)]), kp_, 'valid'))      # eased in, never less than needed
    # at Chicago Avenue the southbound track swings out by two tracks' width over 100 m, not all at once where track 2 begins
    if _chi < _p0:
        # (a track's switch is laid over the 60 m before the first place it is given: so the swing ends where track 2 is first given)
        _e1 = _chi + int(40 / STEP); _n = int(100 / STEP); _full = float(push[_e1])
        push[_e1 - _n - 20:_e1 - _n] = 0.0
        for k_ in range(_n): u_ = k_ / _n; push[_e1 - _n + k_] = _full * u_ * u_ * (3 - 2 * u_)
    trk[:, 2] = np.where(trk[:, 2] < ABSENT, trk[:, 2] + push, trk[:, 2]); sb = np.where(isouth, np.where(trk[:, 2] < ABSENT, trk[:, 2], sb), sb)
    nT_ = int(TURNOUT / STEP)
    for col in (0, 1):
        v = trk[:, col]; idx = np.nonzero((v < ABSENT) & isouth)[0]
        if not len(idx): continue
        for r_ in np.split(idx, np.nonzero(np.diff(idx) > 1)[0] + 1):
            for end, sign in ((int(r_[0]), -1), (int(r_[-1]), 1)):
                if end + sign * nT_ < 1 or end + sign * nT_ > n - 2: continue
                nb_end = 0.0 if col == 0 else sb[end]
                for j in range(1, nT_ + 1):
                    i = end + sign * j
                    if v[i] < ABSENT: break
                    u_ = 1 - j / nT_; u_ = u_ * u_ * (3 - 2 * u_)
                    v[i] = (0.0 if col == 0 else sb[i]) + (v[end] - nb_end) * u_
                print('track %d: a switch at s = %.0f (%.2f mi), %s' % (3 - col, S[end], S[end] / 1609.344, 'begins' if sign < 0 else 'ends'))
    # ---- passing tracks north of Howard ----
    # None is a track of the route any longer. They were ten third tracks of 420 m beside the southbound main, placed to
    # within a mile of the places CERA Bulletin 107's maps name. The maps scaled to the line (data/cera107_track.json) put
    # all but one of them east of the northbound main, most joined to it at one end only; tools/cera_tracks.py lays them
    # as side tracks, on their own sides, at their own places and lengths, with the crossovers the maps name, and the
    # trains take them from its list (src/gen/passing.cpp).
    PASSING = []
    PT_LEN, PT_OFF = 420.0, 4.27
    sidings = []
    for nm_, la_, lo_ in PASSING:
        kc_ = int(np.argmin(np.linalg.norm(line - np.array(enu(la_, lo_)), axis=1)))
        a_ = float(S[kc_]) - PT_LEN / 2; b_ = a_ + PT_LEN; i0_, i1_ = int(a_ / STEP), int(b_ / STEP)
        if a_ < HOWARD + 800 or b_ > S[-1] - 500 or any(k_ == 'bridge' and s0_ < b_ + 40 and s1_ > a_ - 40 for k_, s0_, s1_ in span_s):
            print('passing track at %s: left out (a bridge, or off the line)' % nm_); continue
        for i in range(i0_, i1_ + 1):
            u_ = min(1.0, max(0.0, min(S[i] - a_, b_ - S[i]) / TURNOUT)); u_ = u_ * u_ * (3 - 2 * u_)
            trk[i, 1] = sb[i] - PT_OFF * u_
        sidings.append((nm_, a_, b_)); print('passing track at %s: s = %.0f to %.0f (%.2f to %.2f mi)' % (nm_, a_, b_, a_ / 1609.344, b_ / 1609.344))
    # ---- Tower 12 (Wabash Avenue and Van Buren Street, 5.4 mi) ----
    # ---- Roosevelt Road: one straight centre line, three tracks narrowing evenly to two (0.2.28) ----
    # Today's map swings both tracks about 8 m sideways here round the island platform of 1993, and the third (centre)
    # track's room was all taken on the west side, so our track made a wide S through the station and nothing was
    # symmetrical. The station is re-laid on one straight line from the centre track 350 m south of it to the middle of
    # the two tracks 380 m north; the outer tracks stand 3.65 m either side of it and close evenly to the two-track
    # spacing over 60 m north of the platforms. ASSUMED: no track plan of the 1950 station was consulted.
    _kR = int(np.argmin(np.linalg.norm(line[:int(9000 / STEP)] - np.array(enu(*MANUAL['Roosevelt'])), axis=1)))
    _k0r, _k1r, _kn0, _kn1 = _kR - 70, _kR + 76, _kR + 14, _kR + 26
    _sbS = -7.3; _sbN = float(np.median(sb[_k1r:_k1r + 10]))
    _A0 = line[_k0r] + right[_k0r] * (_sbS / 2); _A1 = line[_k1r] + right[_k1r] * (_sbN / 2)
    _ua = (_A1 - _A0) / np.linalg.norm(_A1 - _A0); _na = np.array([_ua[1], -_ua[0]])
    if _na @ right[_k0r] < 0: _na = -_na
    _mv = 0.0
    for i in range(_k0r, _k1r + 1):
        un_ = min(1.0, max(0.0, (i - _kn0) / float(_kn1 - _kn0))); un_ = un_ * un_ * (3 - 2 * un_)
        half_ = -_sbS / 2 + (-_sbN / 2 + _sbS / 2) * un_
        tgt_ = _A0 + _ua * float((line[i] - _A0) @ _ua) + _na * half_
        w_ = min(1.0, (i - _k0r) / 12.0, (_k1r - i) / 12.0); w_ = w_ * w_ * (3 - 2 * w_)
        _mv = max(_mv, float(np.linalg.norm(tgt_ - line[i])) * w_)
        line[i] = line[i] + (tgt_ - line[i]) * w_
        sb[i] += (-2 * half_ - sb[i]) * w_
        if trk[i, 2] < ABSENT: trk[i, 2] += (-2 * half_ - trk[i, 2]) * w_
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]; right = np.stack([tan[:, 1], -tan[:, 0]], axis=1)
    print('Roosevelt Road: laid straight from s = %.0f to %.0f about one centre line; our track moved up to %.2f m; tracks %.2f m apart south of the platforms, %.2f m north' % (S[_k0r], S[_k1r], _mv, -_sbS, -_sbN))
    # The Wabash tracks run dead straight across the junction: the track beside ours took its distance from the map on
    # either side of the place where the southbound line comes in, 3.6 m south of it and 4.25 m north, and so bent in
    # the middle of the junction. It is held at one distance for 130 m through it, eased over 40 m at either end.
    _k12 = int(kA[a0]); _D12 = float(np.median(sb[_k12 + 6:_k12 + 20]))
    for i in range(_k12 - 12, _k12 + 31):
        _w = max(0.0, min(1.0, (i - (_k12 - 12)) / 8.0, ((_k12 + 30) - i) / 8.0)); _w = _w * _w * (3 - 2 * _w)
        sb[i] += (_D12 - sb[i]) * _w
        if trk[i, 2] < ABSENT: trk[i, 2] += (_D12 - trk[i, 2]) * _w
    # ... and across the Wells Street bridge the track beside ours keeps its distance: from 4.0 m north of Tower 18 in a
    # straight line to what it is at the Merchandise Mart, 300 m on (it had gone out to 7.3 m over the river and back).
    # (0.2.25: at one distance all the way, the distance it has where the southbound line leaves it at Tower 18, so that it
    # is the same straight line as that line down Wells Street; it comes back to the map's distance over the 40 m beyond,
    # in the curve at the Merchandise Mart.)
    _ka = int(kA[a1]); _kb = _ka + 64; _va = float(sb[_ka]); _vb = _va; _mx = float(np.abs(sb[_ka:_kb + 1]).max()); _sb0 = sb.copy()
    for i in range(_ka, _kb + 9):
        _w = 1.0 if i <= _kb else 1 - (i - _kb) / 8.0; _w = _w * _w * (3 - 2 * _w); _v = _sb0[i] + (_va - _sb0[i]) * _w; sb[i] = _v
        if trk[i, 2] < ABSENT: trk[i, 2] = _v
    print('Wells Street bridge: the track beside ours held from %.2f to %.2f m over s = %.0f to %.0f (it stood up to %.2f m off)' % (_va, _vb, S[_ka], S[_kb], _mx))
    ALT_S0, ALT_S1 = float(S[kA[a0]]), float(S[kA[a1]])
    alt = A[a0:a1 + 1].copy()
    for end, i in ((0, kA[a0]), (-1, kA[a1])):                        # ease its ends onto the southbound track beside our line
        want = line[i] + right[i] * sb[i]; shift = want - alt[end]
        u_ = np.clip(1 - (np.arange(len(alt)) if end == 0 else np.arange(len(alt))[::-1]) / 40.0, 0, 1)
        alt += shift[None, :] * (u_ * u_ * (3 - 2 * u_))[:, None]
    # Down Wells Street, from Tower 18 to the curve into Van Buren Street, the track is dead straight. As taken from the
    # map and eased onto ours it wandered half a metre out and back within 250 m of the junction, where it is seen end on
    # beside the other straight track (6.43 mi). The longest run back from its north end that lies within 0.8 m of one
    # line is laid on that line, eased in over 40 m at the curve's end.
    _e = len(alt) - 1; _j = _e - 200
    while _j > 40:
        _c = alt[_e] - alt[_j - 20]; _l = np.linalg.norm(_c)
        if np.abs((alt[_j - 20:_e] - alt[_e]) @ (np.array([-_c[1], _c[0]]) / _l)).max() > 0.8: break
        _j -= 20
    _c = alt[_e] - alt[_j]; _l2 = float(_c @ _c); _was = alt.copy()
    for _k in range(_j + 1, _e):
        _w = min(1.0, (_k - _j) / 40.0); _w = _w * _w * (3 - 2 * _w)
        alt[_k] += (alt[_j] + _c * float((alt[_k] - alt[_j]) @ _c) / _l2 - alt[_k]) * _w
    print('southbound Loop line, Wells Street: %.0f m laid straight (moved by up to %.2f m)' % (math.sqrt(_l2), np.linalg.norm(alt - _was, axis=1).max()))
    # At Tower 12 the southbound line turns off the south track in Van Buren Street onto the track beside ours on one
    # circular curve of 30 m radius (98 ft; the map's own curves there are of about that), tangent to both. (It was the
    # map's line, smoothed and then pulled over to our track: a curve of no one radius, and the curve beside it for the
    # other track ran on top of it for part of the way.) tools/build_branches.py lays the junction's other three curves
    # to match, from where this one leaves the Van Buren track.
    _kc = _k12 + 9; _Pw = line[_kc] + right[_kc] * _D12; _t2 = tan[_kc]
    # (The Van Buren tracks jog some 4 m sideways 90 to 170 m west of the junction, by the State Street station. The
    # street's direction is taken from the straight beyond that, 185 to 265 m off, and the track's place from where it
    # is 60 m off, on the junction's side of the jog.)
    _ds = np.linalg.norm(alt - _Pw, axis=1); _far = np.nonzero((_ds > 185) & (_ds < 265) & (np.arange(len(alt)) < 400))[0]
    _d1 = np.linalg.svd(alt[_far] - alt[_far].mean(0))[2][0]
    if _d1 @ (alt[_far].mean(0) - _Pw) < 0: _d1 = -_d1                    # along Van Buren Street, away from the junction
    _c1 = alt[int(np.argmin(np.abs(_ds[:400] - 60.0) + 1e9 * (np.arange(min(400, len(alt))) < int(np.argmin(_ds[:400])))))].copy()
    _ab = np.linalg.solve(np.array([[_t2[0], -_d1[0]], [_t2[1], -_d1[1]]]), _c1 - _Pw); _I = _Pw + _t2 * _ab[0]
    _r1 = -_t2; _phi = math.acos(float(np.clip(_r1 @ _d1, -1, 1))); _R12 = 30.0; _T = _R12 / math.tan(_phi / 2)
    _bis = _r1 + _d1; _bis /= np.linalg.norm(_bis); _C = _I + _bis * (_R12 / math.sin(_phi / 2))
    _pa = _I + _r1 * _T; _pb = _I + _d1 * _T
    _a0 = math.atan2(_pa[1] - _C[1], _pa[0] - _C[0]); _a1 = math.atan2(_pb[1] - _C[1], _pb[0] - _C[0]); _da = (_a1 - _a0 + math.pi) % (2 * math.pi) - math.pi
    _na = int(abs(_da) * _R12) + 1
    _arc = np.array([_C + _R12 * np.array([math.cos(_a0 + _da * j / _na), math.sin(_a0 + _da * j / _na)]) for j in range(_na + 1)])
    _iA = _k12 + float((_pa - line[_k12]) @ tan[_k12]) / STEP; _W = line + right * sb[:, None]
    _u = np.arange(_k12, _iA, 1.0 / STEP); _south = np.stack([np.interp(_u, np.arange(len(_W)), _W[:, 0]), np.interp(_u, np.arange(len(_W)), _W[:, 1])], axis=1)
    _jn = int(np.argmin(np.linalg.norm(alt[:400] - _I, axis=1))); _jb = _jn + int(np.argmax((alt[_jn:400] - _I) @ _d1 > _T))
    _tail = alt[_jb:].copy()
    for _m in range(min(45, len(_tail))):
        _w = 1 - max(0.0, _m - 20) / 25.0; _w = _w * _w * (3 - 2 * _w)
        _tail[_m] += (_c1 + _d1 * float((_tail[_m] - _c1) @ _d1) - _tail[_m]) * _w
    print('Tower 12: southbound curve of %.1f m radius, turning %.1f degrees; it leaves the Wabash track %.1f m north of s = %.0f and the Van Buren track %.1f m from the tracks\' crossing; the track beside ours held at %.2f m; the old line lay up to %.2f m off' % (_R12, math.degrees(math.pi - _phi), (_iA - _k12) * STEP, S[_k12], _T, _D12, max(np.linalg.norm(alt[:_jb, None, :] - np.vstack([_south, _arc])[None, :, :], axis=2).min(1).max(), 0)))
    alt = np.vstack([_south, _arc[:-1], _tail])
    # ---- Tower 8 (Wells and Van Buren Streets, 5.8 mi) ----
    # The same for the corner where the line turns out of Wells Street into Van Buren Street: one curve, tangent to the
    # Wells Street line and to the Van Buren track's line east of the corner. It is the outer of the two curves there,
    # 34 m radius; the track inside it turns on 30 m (tools/build_branches.py).
    _pW = alt[-1].copy(); _dW = alt[-1] - alt[-300]; _dW /= np.linalg.norm(_dW); _nW = np.array([-_dW[1], _dW[0]])
    _jc = int(np.nonzero(np.abs((alt - _pW) @ _nW) > 0.5)[0][-1])
    _ds = np.linalg.norm(alt - alt[_jc], axis=1); _sv = np.nonzero((_ds > 55) & (_ds < 125) & (np.arange(len(alt)) < _jc))[0]
    _cV = alt[_sv].mean(0); _dV = np.linalg.svd(alt[_sv] - _cV)[2][0]
    if _dV @ (_cV - alt[_jc]) < 0: _dV = -_dV                             # along Van Buren Street, eastwards from the corner
    _ab = np.linalg.solve(np.array([[_dW[0], -_dV[0]], [_dW[1], -_dV[1]]]), _cV - _pW); _I8 = _pW + _dW * _ab[0]
    _ph8 = math.acos(float(np.clip(_dW @ _dV, -1, 1))); _R8 = 34.0; _T8 = _R8 / math.tan(_ph8 / 2)
    _b8 = _dW + _dV; _b8 /= np.linalg.norm(_b8); _C8 = _I8 + _b8 * (_R8 / math.sin(_ph8 / 2)); _qa = _I8 + _dV * _T8; _qb = _I8 + _dW * _T8
    _a0 = math.atan2(_qa[1] - _C8[1], _qa[0] - _C8[0]); _a1 = math.atan2(_qb[1] - _C8[1], _qb[0] - _C8[0]); _da = (_a1 - _a0 + math.pi) % (2 * math.pi) - math.pi
    _na = int(abs(_da) * _R8) + 1
    _arc8 = np.array([_C8 + _R8 * np.array([math.cos(_a0 + _da * j / _na), math.sin(_a0 + _da * j / _na)]) for j in range(_na + 1)])
    _iA = int(np.nonzero(((alt - _I8) @ _dV > _T8) & (np.arange(len(alt)) < _jc))[0][-1]); _iB = _jc - 80 + int(np.argmax((alt[_jc - 80:] - _I8) @ _dW > _T8))
    _head = alt[:_iA + 1].copy(); _tl8 = alt[_iB:].copy(); _old8 = alt[_iA:_iB + 1].copy()
    for _m in range(min(45, len(_head))):
        _w = 1 - max(0.0, _m - 20) / 25.0; _w = _w * _w * (3 - 2 * _w); _k = len(_head) - 1 - _m
        _head[_k] += (_cV + _dV * float((_head[_k] - _cV) @ _dV) - _head[_k]) * _w
    for _m in range(min(80, len(_tl8))): _tl8[_m] = _pW + _dW * float((_tl8[_m] - _pW) @ _dW)
    print('Tower 8: southbound curve of %.1f m radius, turning %.1f degrees, %.1f m from the tracks\' crossing each way; the old line lay up to %.2f m off' % (_R8, math.degrees(math.pi - _ph8), _T8, np.linalg.norm(_old8[:, None, :] - _arc8[None, :, :], axis=2).min(1).max()))
    alt = np.vstack([_head, _arc8[1:-1], _tl8])
    sal = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(alt, axis=0), axis=1))])
    NALT = int((ALT_S1 - ALT_S0) / STEP) + 1
    tt = np.linspace(0, sal[-1], NALT); alt = np.stack([np.interp(tt, sal, alt[:, 0]), np.interp(tt, sal, alt[:, 1])], axis=1)
    alt_len = float(sal[-1])
    alt_st = []
    for name, (la, lo) in ALT_STATIONS:
        j = int(np.argmin(np.linalg.norm(alt - np.array(enu(la, lo)), axis=1)))
        alt_st.append((name, ALT_S0 + (ALT_S1 - ALT_S0) * j / (NALT - 1), float(alt[j, 0]), float(-alt[j, 1])))
    print('southbound Loop line: %.0f m for s = %.0f to %.0f (%.0f m of ours)' % (alt_len, ALT_S0, ALT_S1, ALT_S1 - ALT_S0), [(n_, round(s_)) for n_, s_, _, _ in alt_st])
    # ---- Tower 18 (Lake and Wells Streets, 6.40 mi) as it was from 1913 to 1969 ----
    # Our own track turns out of Lake Street into Wells Street on one true curve, tangent to both straights. (It was the
    # map's nodes smoothed: a curve eased over 100 m with no one radius, 28 m at its sharpest.) The line's length may not
    # change, or every place north of here would move: so the radius is the one that gives the same length between the
    # same two points on the straights, 35.7 m (117 ft), where the real curve was of 90 ft. ESTIMATED so. The stations
    # between are set out again evenly along it.
    # The junction's other tracks are tools/tower18.py's (laid by tools/build_branches.py); what is given here is what
    # they are set out from, and the two tracks of the route's own beside ours:
    #  - in Lake Street the Inner Loop track, held 3.90 m from ours for the last 100 m to the junction (the map has it
    #    wander between 3.7 and 4.1 m there), which ends where our curve begins: in 1950 it went left into Wells Street
    #    or on to the Lake Street line, never round with ours;
    #  - in Wells Street north of the junction the southbound track, which is the southbound Loop line (`alt`) carried
    #    straight on: on that line exactly as far as the line's own end, and eased over the next 40 m to the 3.93 m it
    #    keeps across the river (the two straights stand 0.07 degrees apart).
    # Through our curve there is no second track: `sb` is 0 there (a single track) and the third column absent.
    _kI = int(np.argmin(np.linalg.norm(line[:int(12000 / STEP)] - np.array(enu(41.885760, -87.633920)), axis=1)))
    def _fitl(q_):
        c_ = q_.mean(0); u_ = np.linalg.svd(q_ - c_)[2][0]; return c_, (u_ if u_ @ (q_[-1] - q_[0]) > 0 else -u_)
    _cL, _uL = _fitl(line[_kI - 50:_kI - 18]); _cW, _uW = _fitl(line[_kI + 14:_kI + 44])
    _nL = np.array([_uL[1], -_uL[0]]); _nW = np.array([_uW[1], -_uW[0]])                # to the right of travel
    _kA = max(k_ for k_ in range(_kI - 30, _kI) if abs(float((line[k_] - _cL) @ _nL)) < 3e-4) - 1
    _kB = min(k_ for k_ in range(_kI, _kI + 30) if abs(float((line[k_] - _cW) @ _nW)) < 3e-4) + 1
    _I18 = _cL + _uL * np.linalg.solve(np.array([[_uL[0], -_uW[0]], [_uL[1], -_uW[1]]]), _cW - _cL)[0]
    _dA = float((_I18 - line[_kA]) @ _uL); _dB = float((line[_kB] - _I18) @ _uW); _th = math.acos(float(np.clip(_uL @ _uW, -1, 1)))
    _old18 = line[_kA:_kB + 1].copy(); _len18 = float(np.linalg.norm(np.diff(_old18, axis=0), axis=1).sum())
    # (The length kept is the one the tools measure: from station to station in straight lines, 4 cm short of 130 m over
    # these 26 stations as it was. tools/nsl_branches.py and others find a place by its distance along those lines, and a
    # few centimetres more or less here moved platforms 80 km away.)
    def _lay18(R_):
        T_ = R_ * math.tan(_th / 2); TC_ = _I18 - _uL * T_; CT_ = _I18 + _uW * T_; C_ = TC_ + _nL * R_
        h_ = (_dA + _dB - 2 * T_ + R_ * _th) / (_kB - _kA); q_ = []
        for k_ in range(_kA, _kB + 1):
            d_ = (k_ - _kA) * h_ - (_dA - T_)
            if d_ <= 0: q_.append(TC_ + _uL * d_)
            elif d_ >= R_ * _th: q_.append(CT_ + _uW * (d_ - R_ * _th))
            else: q_.append(C_ + R_ * (-_nL * math.cos(d_ / R_) + _uL * math.sin(d_ / R_)))
        return np.array(q_), T_, TC_, CT_, h_
    _Ra, _Rb = 30.0, 42.0
    for _ in range(80):
        _R18 = 0.5 * (_Ra + _Rb); _q18 = _lay18(_R18)[0]
        if float(np.linalg.norm(np.diff(_q18, axis=0), axis=1).sum()) > _len18: _Ra = _R18
        else: _Rb = _R18
    _q18, _T18, _TC, _CT, _h18 = _lay18(_R18); line[_kA + 1:_kB] = _q18[1:-1]
    _sTC = _kA * STEP + (_dA - _T18) / _h18 * STEP; _sCT = _sTC + _R18 * _th / _h18 * STEP
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]; right = np.stack([tan[:, 1], -tan[:, 0]], axis=1)
    _kTC = int(math.floor(_sTC / STEP)); _kCT = int(math.ceil(_sCT / STEP)); _D18 = 3.90
    _k0h = _kTC - 26
    for i in range(_k0h, _kTC + 1):
        _w = min(1.0, (i - _k0h) / 8.0); _w = _w * _w * (3 - 2 * _w)
        sb[i] += (-_D18 - sb[i]) * _w; trk[i, 2] = sb[i]
    sb[_kTC + 1:_kCT] = 0.0; trk[_kTC + 1:_kCT, 2] = ABSENT
    _ua18 = alt[-1] - alt[-40]; _ua18 /= np.linalg.norm(_ua18); _na18 = np.array([_ua18[1], -_ua18[0]]); _kS1 = int(round(ALT_S1 / STEP)); _sbN = float(sb[_kS1 + 8])
    for i in range(_kCT, _kS1 + 9):
        _o = float((alt[-1] - line[i]) @ _na18) / float(right[i] @ _na18)             # where the southbound line's straight lies, square across from this station
        _w = min(1.0, max(0.0, (i - _kS1) / 8.0)); _w = _w * _w * (3 - 2 * _w)
        sb[i] = _o + (_sbN - _o) * _w; trk[i, 2] = sb[i]
    _T18META = {'I': [float(_I18[0]), float(-_I18[1])], 'uL': [float(_uL[0]), float(-_uL[1])], 'uW': [float(_uW[0]), float(-_uW[1])], 'R': float(_R18), 'T': float(_T18),
                'TC': [float(_TC[0]), float(-_TC[1])], 'CT': [float(_CT[0]), float(-_CT[1])], 'sTC': float(_sTC), 'sCT': float(_sCT), 'kTC': _kTC, 'kCT': _kCT, 'D': _D18}
    print('Tower 18: our curve one arc of %.2f m radius (%.0f ft) turning %.2f degrees, from s = %.1f to %.1f; stations %.0f to %.0f set out again (moved by up to %.2f m; %d of them, %.4f m apart along the curve, the same length from station to station as before to %.1e m); the Inner track %.2f m from ours from s = %.0f, ending at %.0f; the southbound track begins again at %.0f, %.3f m from ours' % (
        _R18, _R18 / 0.3048, math.degrees(_th), _sTC, _sCT, S[_kA], S[_kB], np.linalg.norm(line[_kA:_kB + 1] - _old18, axis=1).max(), _kB - _kA, _h18, abs(float(np.linalg.norm(np.diff(line[_kA:_kB + 1], axis=0), axis=1).sum()) - _len18), _D18, S[_k0h + 8], S[_kTC], S[_kCT], -sb[_kCT]))
    assert abs(ALT_S1 - 10360.0) < 1e-6 and abs(ALT_S0 - 8680.0) < 1e-6, 'the southbound Loop line no longer runs from s = 8680 to 10360'
    left = np.minimum(sb, np.where(trk < ABSENT, trk, 0).min(axis=1))   # the leftmost track
    widen = np.maximum(0, -left - SPACING)                              # how much further left the ground offsets start than on double track
    rail = raw.copy()
    masked = np.zeros(n, bool)
    for kind, s0, s1 in span_s:
        if kind != 'bridge':
            continue
        m = (S > s0 - 20) & (S < s1 + 20)
        masked |= m
    masked |= (S > refill[0] - 20) & (S < refill[1] + 20)                  # the fill that is no longer there
    for a_, b_ in gone_s: masked |= (S > a_) & (S < b_)
    masked |= (S > JOIN - 80) & (S < HOWARD + 120)                         # the connection through Howard: an even grade
    idx = np.arange(n)
    rail[masked] = np.interp(idx[masked], idx[~masked], raw[~masked])
    # the map does not tag every underpass; catch remaining sharp pits the same way
    for _ in range(3):
        med = np.array([np.median(rail[max(0, i - 20):i + 21]) for i in range(n)])
        pit = rail < med - 1.2
        if not pit.any(): break
        pit = np.convolve(pit, np.ones(7), 'same') > 0
        rail[pit] = np.interp(idx[pit], idx[~pit], rail[~pit])
        masked |= pit
    # The steel structure stands a fixed height over the street, whatever the ground does (it
    # rises toward Belmont): rails 6.4 m above street level, which leaves the usual 4 m or so
    # under the girders. ASSUMED figure. The street is read from the elevation data as the
    # lower quartile over 160 m, so that what is left of banks and buildings does not count.
    # The fill that is no longer there (Lawrence to north of Bryn Mawr) is put back at 5.3 m.
    street = np.array([np.percentile(raw[max(0, i - 16):i + 17], 25) for i in range(n)])
    steel = S < lawrence + 60
    level = np.array([np.median(street[max(0, i - 60):i + 61]) for i in range(n)])      # over 600 m: a pit or a cutting beside the line does not pull the structure down
    here = np.array([np.percentile(raw[max(0, i - 6):i + 7], 90) for i in range(n)])      # the ground right under the structure
    here = np.array([here[max(0, i - 8):i + 9].max() for i in range(n)])                  # (held for the smoothing below)
    here[S > S[np.argmin(np.linalg.norm(line - lst['Chicago'], axis=1))]] = -1e9          # downtown only: the raised streets either side of the river
    rail[steel] = np.maximum(rail[steel], np.maximum(np.maximum(level[steel] + 6.4, street[steel] + 5.6), here[steel] + 5.6) - 0.55)      # and never less than 5.6 m over the street right there (raised streets by the river)
    fill = (S >= lawrence + 60) & (S < refill[1])
    if fill.any(): rail[fill] = np.maximum(rail[fill], np.minimum(street[fill], np.percentile(street[fill], 30)) + 5.3 - 0.55)      # (near its north end the 'street' is the surviving bank)
    # On the embankment that still stands (north of Bryn Mawr to Howard Street) the rails are where the
    # elevation data puts the bank's top: about 5.4 m over the streets it bridges. That is a metre
    # lower than the steel structure, and rightly: the bank's bridges are shallow through girders, the
    # structure carries its track on top of deep ones. But at a few streets the reading comes out lower
    # (4.7-4.9 m: the bank's crest worn down or misread), which left too little under the bridge. No
    # street bridge on the bank has its rails less than 5.3 m over the street.
    _low = []
    for kind_, a_, b_ in span_s:
        if kind_ != 'bridge' or b_ - a_ > 150 or a_ < lawrence + 60 or b_ > S[-1]: continue
        q_ = (S >= a_) & (S <= b_)
        if not q_.any() or S[q_][0] > float(S[np.argmin(np.linalg.norm(line - lst['Howard'], axis=1))]) - 300: continue
        st_ = float(raw[q_].min()); need_ = st_ + 5.3 - 0.55
        if rail[q_].mean() - st_ < 1.5: continue                 # not a street under the bank: the map's bridge over something at the bank's own level
        if rail[q_].mean() < need_ - 0.05:
            w_ = (S >= a_ - 70) & (S <= b_ + 70); _low.append((round(float(a_)), round(need_ + 0.55 - (rail[q_].mean() + 0.55), 2))); rail[w_] = np.maximum(rail[w_], need_)
    if _low: print('bridges on the embankment lifted to 5.3 m over their streets (place, by how much):', _low)
    # vertical curves: Gaussian, sigma 40 m
    kv = np.exp(-0.5 * (np.arange(-24, 25) * STEP / 40.0) ** 2); kv /= kv.sum()
    q = np.concatenate([np.full(24, rail[0]), rail, np.full(24, rail[-1])])
    rail = np.convolve(q, kv, 'valid')
    # North of Old Orchard Road the ground is today's: paths ramp up to new bridges and an
    # expressway lies on part of the roadbed. Longer vertical curves there (sigma 150 m).
    kn = np.exp(-0.5 * (np.arange(-90, 91) * STEP / 150.0) ** 2); kn /= kn.sum()
    rn = np.convolve(np.concatenate([np.full(90, rail[0]), rail, np.full(90, rail[-1])]), kn, 'valid')
    # In the streets of Milwaukee (Harrison Avenue to the terminal) the rails lie in the paving:
    # the short vertical curves again, and the rail head at street level.
    CITY_S = float(S[np.argmin(np.linalg.norm(line - np.array(enu(42.99764, -87.91703)), axis=1))])
    wn = np.clip((S - NORTH_S0) / 400.0, 0, 1) * np.clip((CITY_S - S) / 300.0, 0, 1); rail = rail * (1 - wn) + rn * wn
    cw_ = np.clip((S - CITY_S + 60) / 120.0, 0, 1)
    # (Today's streets there dip and hump where a freeway of the 1960s crosses: vertical curves of
    # sigma 80 m take those out; the paving beside the rails follows the rails.)
    kc_ = np.exp(-0.5 * (np.arange(-48, 49) * STEP / 80.0) ** 2); kc_ /= kc_.sum()
    rc_ = np.convolve(np.concatenate([np.full(48, rail[0]), rail, np.full(48, rail[-1])]), kc_, 'valid')
    rail = rail * (1 - cw_) + rc_ * cw_
    rail = rail + 0.55 * (1 - cw_) + 0.24 * cw_          # ballast, ties and rail above the formation; in the street the paved track only, a little proud of the street surface
    # Tower 18: the junction stands at one level, the Loop's own in Lake Street (the rails as found 40 m short of where the
    # Inner track is first held), from there to the end of our curve; the rise to the Wells Street bridge begins beyond it
    # and is back on the profile above 100 m on, short of the raised street by the river, where the rails are no more than
    # 5.6 m over it as it is. (That profile began to rise 60 m before the curve, so that our track climbed half a metre
    # round it while the tracks it crosses were level.)
    _kh0 = _k0h - 8; _H18 = float(rail[_kh0]); _r18 = rail.copy(); rail[_kh0:_kCT + 1] = _H18
    for j_ in range(1, 20): u_ = j_ / 20.0; rail[_kCT + j_] = _r18[_kCT + j_] - (_r18[_kCT] - _H18) * (1 - u_ * u_ * (3 - 2 * u_))
    _T18META['level'] = _H18
    print('Tower 18: the junction level at %.3f m from s = %.0f to %.0f (it had risen to %.3f by the end of the curve); steepest grade on to the bridge %.1f permille' % (_H18, S[_kh0], S[_kCT], _r18[_kCT], np.abs(np.diff(rail[_kCT:_kCT + 40])).max() / STEP * 1000))
    # The rails at their heights of 1950 on the stretches where today's ground has lost the railroad's bank or cutting (the stretches laid above:
    # straight grades between the places the file gives, vertical curves between them, eased into the heights made above at both ends).
    rail = profile_1950.rails(P50, rail, say=print)
    # A street the finished line stands 2.5 m or more above passes under it: a railway bridge,
    # not a level crossing with the street ramped up to the rails. (This catches a street in a
    # long gap where the old bank has been dug away, as at 24th Street, North Chicago, which
    # the test on the ground alone, above, cannot see.) The rail level is left as it is.
    more_ = []
    for x_, half_, name_ in street_x:
        k_ = int(round(x_ / STEP))
        if k_ < 3 or k_ > n - 4 or x_ > CITY_S - 100 or any(a_ - 15 < x_ < b_ + 15 for kd_, a_, b_ in span_s if kd_ == 'bridge'): continue
        up_ = rail[k_] - 0.55 - raw[k_ - 2:k_ + 3].min()
        if up_ >= 2.5: span_s.append(('bridge', x_ - half_, x_ + half_)); more_.append((round(x_), name_, round(float(up_), 1)))
    span_s.sort(key=lambda sp: sp[1])
    print('streets bridged because the line stands well above them:', more_)
    grade = np.gradient(rail, STEP)

    # ground either side
    ground = np.stack([np.median(np.array([height(line + right * ((o - widen)[:, None] if o < 0 else o) + tan * f) for f in (-2, 0, 2)]), axis=0)
                       for o in OFFS], axis=1)
    ground = np.where(np.isnan(ground), rail[:, None] - 0.55, ground)

    # the wide ground grid: median of a 16 m patch at each node, decimetres above a base
    # Each row of the grid holds only the columns near the line (the line is 77 km long and
    # leans west: the whole rectangle would be mostly ground no one sees).
    gx0 = math.floor((line[:, 0].min() - GRID_MARGIN) / GRID) * GRID; gz0 = math.floor((-line[:, 1].max() - GRID_MARGIN) / GRID) * GRID
    gnx = int((line[:, 0].max() + GRID_MARGIN_E - gx0) / GRID) + 2; gnz = int((-line[:, 1].min() + GRID_MARGIN - gz0) / GRID) + 2
    rows = []; row0 = []; rown = []; lz = -line[:, 1]
    for j in range(gnz):
        z = gz0 + j * GRID; m = np.abs(lz - z) < GRID_MARGIN + GRID
        if not m.any(): m = np.abs(lz - z) == np.abs(lz - z).min()
        i0 = max(0, int((line[m, 0].min() - GRID_MARGIN - gx0) / GRID)); i1 = min(gnx - 1, int((line[m, 0].max() + GRID_MARGIN_E - gx0) / GRID) + 1)
        X = gx0 + np.arange(i0, i1 + 1) * GRID; Zr = np.full(len(X), z)
        smp = [height(np.stack([X + ox, -(Zr + oz)], axis=-1)) for ox in (-8, 0, 8) for oz in (-8, 0, 8)]
        with np.errstate(all='ignore'): r_ = np.nanmedian(np.array(smp), axis=0)
        rows.append(r_); row0.append(i0); rown.append(i1 - i0 + 1)
    allv = np.concatenate(rows); fillv = float(np.nanmedian(allv))
    for j in range(gnz):                                                # outside every raster: carry the nearest value along the row
        r_ = rows[j]; ok = ~np.isnan(r_)
        rows[j] = np.interp(np.arange(len(r_)), np.nonzero(ok)[0], r_[ok]) if ok.any() else np.full(len(r_), fillv)
    gbase = float(np.floor(min(r_.min() for r_ in rows)))
    gq = [np.round((r_ - gbase) * 10).astype(int) for r_ in rows]
    assert max(q_.max() for q_ in gq) < 32000
    growoff = np.concatenate([[0], np.cumsum(rown)])

    def s_of(p): return float(S[np.argmin(np.linalg.norm(line - np.array(p), axis=1))])
    lstat = [(name, s_of(lst[name])) for name in L_STATIONS]        # the 'L' stations, where their map nodes lie
    stop_s = [(nm, v) for nm, v in lstat if nm in ('Roosevelt', 'Adams/Wabash', 'Madison/Wabash', 'Randolph/Wabash', 'Clark/Lake', 'Merchandise Mart', 'Grand', 'Chicago', 'Belmont', 'Wilson', 'Howard')]
    for name, ref in stops:
        if name in ('Howard', 'Oakton-Skokie'): continue                    # Oakton is a station of 2012
        stop_s.append((name, s_of(enu(nodes[ref][0], nodes[ref][1]))))
    for name, (la_, lo_) in NORTH_STOPS: stop_s.append((name, s_of(enu(la_, lo_))))
    stop_s.append(('Milwaukee', float(S[-1]) - 6.0))

    os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    with open(os.path.join(ROOT, 'build/route_profile.csv'), 'w') as f:
        f.write('s,east,north,rail,raw_ground,masked,grade_permille\n')
        for i in range(n):
            f.write('%.1f,%.3f,%.3f,%.3f,%.3f,%d,%.2f\n' % (S[i], line[i, 0], line[i, 1], rail[i], raw[i], masked[i], grade[i] * 1000))
    with open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp'), 'w') as f:
        f.write('// GENERATED by tools/build_route.py - do not edit.\n'
                '// Alignment: (c) OpenStreetMap contributors, ODbL 1.0 (relation 2400823).\n'
                '// Heights: USGS 3D Elevation Program, public domain.\n'
                '#include "../route.h"\n\n')
        f.write('static const double pts[] = {\n')
        for i in range(n):
            f.write('  %.3f, %.3f, %.3f,\n' % (line[i, 0], rail[i], -line[i, 1]))
        # The southbound Loop line's height: the Loop's level from Tower 12 to Tower 18, where it is the junction's; over
        # its last few lengths, beside our own track north of the junction, our rails' height station for station. (It was
        # one even grade from end to end, and our own track has climbed towards the Wells Street bridge by its north end:
        # so in Wells Street it stood up to 0.7 m above the Lake Street tracks it crosses at Tower 18.)
        _sa = ALT_S0 + (ALT_S1 - ALT_S0) * np.arange(NALT) / (NALT - 1); _iJ = int(np.argmax(_sa >= S[_kh0])) - 1
        yalt = np.where(np.arange(NALT) <= _iJ, np.interp(np.arange(NALT), [0, _iJ], [rail[int(ALT_S0 / STEP)], _H18]), np.interp(_sa, S, rail))
        f.write('};\nstatic const float alt[] = {\n' + ''.join('  %.2f, %.2f, %.2f,\n' % (alt[i, 0], yalt[i], -alt[i, 1]) for i in range(NALT)))
        f.write('};\nstatic const float trk[] = {\n' + ''.join('  %.2f, %.2f, %.2f,\n' % tuple(t) for t in trk))
        f.write('};\nstatic const float sb[] = {\n' + ''.join('  %.2f,\n' % v for v in sb))
        f.write('};\nstatic const float offs[] = {' + ', '.join('%d' % o for o in OFFS) + '};\n')
        f.write('static const float ground[] = {\n')
        for i in range(n):
            f.write('  ' + ', '.join('%.2f' % g for g in ground[i]) + ',\n')
        f.write('};\nstatic const short grid[] = {\n')
        for j in range(gnz):
            f.write('  ' + ','.join(str(v) for v in gq[j]) + ',\n')
        f.write('};\nstatic const int growoff[] = {' + ','.join(str(v) for v in growoff) + '};\nstatic const short grow0[] = {' + ','.join(str(v) for v in row0) + '};\nstatic const short grown[] = {' + ','.join(str(v) for v in rown) + '};\n')
        f.write('static const short gridend[] = {0')
        f.write('};\nstatic const RouteSpan spans[] = {\n')
        for kind, s0, s1 in span_s:
            f.write('  { %.1f, %.1f, %s },\n' % (s0, s1, 'SPAN_BRIDGE' if kind == 'bridge' else 'SPAN_UNDERPASS'))
        f.write('};\nstatic const RouteStop stops[] = {\n')
        for name, s in stop_s:
            f.write('  { "%s", %.1f },\n' % (name, s))
        f.write('};\n\nextern const RouteData route_howard_dempster = {\n'
                '  "Howard Street - Dempster Street", %.9f, %.9f, %.1f, %d, pts,\n'
                '  %d, offs, ground, %d, spans, %d, stops,\n  %.1f, %.1f, %.1f, %d, %d, %.1f, grid, growoff, grow0, grown,\n  trk, sb,\n  %d, %.1f, %.1f, alt\n};\n'
                'extern const double ROUTE_HOWARD = %.1f;\nextern const double ROUTE_STREET0 = %.1f;\nextern const double ROUTE_STATE_LINE = %.1f;\nextern const double ROUTE_SOUTH0 = %.1f;\nextern const double ROUTE_SUBWAY_PORTAL = %.1f;\n'
                % (lat0, lon0, STEP, n, len(OFFS), len(span_s), len(stop_s), gx0, gz0, GRID, gnx, gnz, gbase, NALT, ALT_S0, ALT_S1, HOWARD, CITY_S, float(S[np.argmin(np.linalg.norm(line - np.array(enu(42.49315, -87.84499)), axis=1))]), float(S[np.argmin(np.linalg.norm(line - np.array(enu(*OLD_SOUTH_START)), axis=1))]), SUBWAY_PORTAL))
    json.dump({'lat0': lat0, 'lon0': lon0, 'RN': RN, 'RM': RM, 'step': STEP, 'howard': HOWARD, 'join': JOIN,
               'l_stations': lstat, 'alt_stations': alt_st, 'alt': [ALT_S0, ALT_S1], 'subway_portal': SUBWAY_PORTAL, 'street0': CITY_S, 'north_s0': NORTH_S0, 'spans': [[k, a, b] for k, a, b in span_s], 't18': _T18META}, open(os.path.join(ROOT, 'build/route_meta.json'), 'w'))
    np.save(os.path.join(ROOT, 'build/route_tracks.npy'), np.column_stack([trk, sb]))
    profile_1950.laid(P50, print)
    print('Howard offset %.1f, join %.1f, widest %.1f m at s=%.0f' % (HOWARD, JOIN, widen.max(), S[widen.argmax()]))
    print('L stations', [(nm, round(v)) for nm, v in lstat])
    for nm, v in lstat: print('  %-10s tracks %s' % (nm, np.round(trk[int(v / STEP)], 1)))
    np.save(os.path.join(ROOT, 'build/route_line.npy'), np.column_stack([line[:, 0], -line[:, 1]]))
    print('length %.0f m (map %.0f m), %d stations' % ((n - 1) * STEP, node_s[-1], n))
    print('rail height %.1f .. %.1f m, steepest grade %.1f permille' % (rail.min(), rail.max(), abs(grade).max() * 1000))
    print('spans', [(k, round(a), round(b)) for k, a, b in span_s]); print('stops', stop_s)
    hd = np.unwrap(np.arctan2(tan[:, 0], tan[:, 1])); curv = np.abs(np.gradient(hd, STEP))
    print('tightest radius %.0f m at s=%.0f' % (1 / curv.max(), S[curv.argmax()]))
    print('masked stations', int(masked.sum()))
    low = [(round(float(S[i])), round(float(rail[i] - street[i]), 1)) for i in range(0, n, 10) if masked[i] and S[i] < HOWARD and rail[i] - street[i] < 4.6]
    print('rails less than 4.6 m over the street south of Howard:', low[:12])

main()
