#!/usr/bin/env python3
"""Grant Park and the Illinois Central yard north of it, about 1950 -> data/grant_park_1950.json.

Two sources, both kept in build/chi/ (raw downloads, not committed):
- grant_park_relation.xml: Grant Park's outline today, OpenStreetMap relation 19511979
  (api.openstreetmap.org/api/0.6/relation/19511979/full). Cut at Monroe Street: north of it the
  ground was the Illinois Central's Randolph Street yard until Daley Bicentennial Plaza (1976),
  Millennium Park (2004) and Maggie Daley Park (2015) were built over it.
- ilhap_1938_bwq08050.jpg: frame BWQ-8-50 of the Cook County flight of 29 November 1938
  (Illinois State Geological Survey, Illinois Historical Aerial Photography), 5698 x 6936 px.
  Between Randolph and Monroe, from Michigan Avenue to the lake, it shows a lawn strip along
  Michigan Avenue, the fan of yard tracks, a large wedge-shaped surface parking lot with cars
  in diagonal rows over half of it, a drive, a lawn strip, the Outer Drive and the shore lawn.

"""
import os, json, math
import numpy as np
import xml.etree.ElementTree as ET
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
K = math.cos(math.radians(41.88)) * 111320.0

# ---- the park's outline, cut at Monroe ----
r = ET.parse(os.path.join(ROOT, 'build/chi/grant_park_relation.xml')).getroot()
nodes = {n.get('id'): (float(n.get('lat')), float(n.get('lon'))) for n in r.iter('node')}
ways = {w.get('id'): [nd.get('ref') for nd in w.iter('nd')] for w in r.iter('way')}
rel = [x for x in r.iter('relation') if x.get('id') == '19511979'][0]
segs = [list(ways[m.get('ref')]) for m in rel.iter('member') if m.get('type') == 'way' and m.get('role') == 'outer']
rings = []
while segs:
    cur = segs.pop(0)
    while cur[0] != cur[-1]:
        for i, sg in enumerate(segs):
            if sg[0] == cur[-1]: cur += sg[1:]; segs.pop(i); break
            if sg[-1] == cur[-1]: cur += sg[::-1][1:]; segs.pop(i); break
        else: break
    rings.append([nodes[n] for n in cur])
MONROE = 41.88075
def clip(ring, lat_max):
    out = []; R = ring[:-1] if ring[0] == ring[-1] else ring
    for i in range(len(R)):
        a, b = R[i], R[(i + 1) % len(R)]; ia, ib = a[0] <= lat_max, b[0] <= lat_max
        if ia: out.append(a)
        if ia != ib: t = (lat_max - a[0]) / (b[0] - a[0]); out.append((lat_max, a[1] + (b[1] - a[1]) * t))
    return out
def area(p):
    s = 0
    for i in range(len(p)):
        a, b = p[i], p[(i + 1) % len(p)]; s += (a[1] * K) * (b[0] * 111320) - (b[1] * K) * (a[0] * 111320)
    return abs(s) / 2
parks = [[[round(a, 6), round(b, 6)] for a, b in p] for p in (clip(x, MONROE) for x in rings) if len(p) >= 4 and area(p) > 4000]

# ---- Randolph to Monroe in 1938 ----
# The Illinois Central's yard, the parking lot beside it, the lawns, the Outer Drive and the streets on their viaducts, traced
# from the frame by tools/ic_yard.py (0.2.96; until then by the rough rows above, which ran 20 to 30 m out by Randolph Street).
import ic_yard
def poly(p): return [ic_yard.ll(float(x_), float(z_)) for x_, z_ in p]
parks += [poly(p) for p in ic_yard.LAWNS.values()]
FULL = 0.62                  # the places taken (the rows look nearly full on the frame; kept to the number of cars drawn before)
lots = [{'from': ic_yard.ll(*a), 'to': ic_yard.ll(*b), 'depth_m': 6.0, 'full': FULL} for a, b in ic_yard.rows()]
yard = [poly(t) for t in ic_yard.tracks()]
streets = [{'name': n, 'class': c, **({'width': w} if w else {}), **({'bridge': True} if b else {}), **({'oneway': True} if o else {}), 'pts': poly(p)} for n, c, w, b, o, p in ic_yard.STREETS]
out = {'note': 'Made by tools/build_grant_park.py: Grant Park about 1950 from OpenStreetMap relation 19511979 cut at Monroe Street, and the ground from Monroe Street to the river from the 1938 ISGS air photograph BWQ-8-50 (tools/ic_yard.py). See the tools and docs/DATA.md.',
       'parks': parks, 'lots': lots, 'yard_tracks': yard,
       'grounds': [{'kind': 'rail_yard', 'poly': poly(ic_yard.YARD)}, {'kind': 'rail_yard', 'poly': poly(ic_yard.YARD_NORTH)}, {'kind': 'plaza', 'poly': poly(ic_yard.LOT)}],
       # today's streets on the old yard are left out, from Michigan Avenue's east kerb to the lake, but for these; the streets of
       # 1950 there (Randolph Street on its viaduct, the Outer Drive, Monroe Street over the cut) are given
       'yard_box': [41.8806, -87.62415, 41.8892, -87.6120], 'streets_1950_in_yard': ['Monroe', 'Michigan Avenue'],
       'streets': streets, 'ways_out': ic_yard.WAYS_OUT, 'ways_kept': ic_yard.WAYS_KEPT}
json.dump(out, open(os.path.join(ROOT, 'data/grant_park_1950.json'), 'w'))
print('parks: %d, parking rows: %d (%.0f m), yard tracks: %d, streets: %d' % (len(parks), len(lots), sum(math.hypot(*(np.asarray(b) - np.asarray(a))) for a, b in ic_yard.rows()), len(yard), len(streets)))
