# msbf_fill.py OUT.json BOX(s,w,n,e) TILE.csv.gz... : building outlines from Microsoft's Global ML Building Footprints
# (ODbL; github.com/microsoft/GlobalMLBuildingFootprints, the quadkey tiles' .csv.gz) where today's OpenStreetMap has
# none, written as Overpass-style ways (building=yes, ids from 9,000,000,001) for tools/build_scene.py, which then dates
# and keeps or drops them by the assessor's records like any other outline. An outline is taken as already mapped when
# its middle lies in an OpenStreetMap building within 40 m or an OpenStreetMap building's middle lies in it. The
# OpenStreetMap extracts are those named by the glob in OSMGLOB. Used for the Evanston line (build/evanston/osm_msbf.json),
# where north Evanston and Wilmette are only partly mapped.
import sys, json, gzip, glob, os, math
import numpy as np
from scipy.spatial import cKDTree
out = sys.argv[1]; s0, w0, n0, e0 = [float(v) for v in sys.argv[2].split(',')]; tiles = sys.argv[3:]
osm = {}
for f in glob.glob(os.environ['OSMGLOB']):
    for e in json.load(open(f))['elements']:
        if e['type'] == 'way' and 'building' in e.get('tags', {}) and 'geometry' in e and len(e['geometry']) >= 3: osm[e['id']] = e
lat0 = (s0 + n0) / 2; kx = 111320 * math.cos(math.radians(lat0)); ky = 110540
def xy(lon, lat): return np.array([(lon - w0) * kx, (lat - s0) * ky])
opolys = [np.array([xy(g['lon'], g['lat']) for g in e['geometry']]) for e in osm.values()]
ocent = np.array([p.mean(0) for p in opolys]) if opolys else np.zeros((0, 2))
otree = cKDTree(ocent)
def inside(poly, q):
    x, y = q; c = False; n = len(poly)
    for i in range(n):
        a, b = poly[i], poly[(i + 1) % n]
        if (a[1] > y) != (b[1] > y) and x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1] + 1e-12) + a[0]: c = not c
    return c
els = []; nid = 9000000000; seen = skipped = 0
for tf in tiles:
    with gzip.open(tf, 'rt') as fh:
        for ln in fh:
            f = json.loads(ln); g = f['geometry']
            if g['type'] != 'Polygon': continue
            ring = g['coordinates'][0]
            lo = [p[0] for p in ring]; la = [p[1] for p in ring]
            cx, cy = sum(lo) / len(lo), sum(la) / len(la)
            if not (s0 < cy < n0 and w0 < cx < e0): continue
            seen += 1
            poly = np.array([xy(p[0], p[1]) for p in ring]); c = poly.mean(0)
            hit = False
            for j in otree.query_ball_point(c, 40.0):
                if inside(opolys[j], c) or inside(poly, ocent[j]): hit = True; break
            if hit: skipped += 1; continue
            nid += 1
            els.append({'type': 'way', 'id': nid, 'tags': {'building': 'yes', 'source': 'microsoft_buildings', 'height': '%.1f' % f['properties'].get('height', -1)},
                        'geometry': [{'lat': p[1], 'lon': p[0]} for p in ring]})
json.dump({'elements': els}, open(out, 'w'))
print('footprints in the box %d, already mapped %d, added %d' % (seen, skipped, len(els)))
