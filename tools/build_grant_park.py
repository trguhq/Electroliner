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

Pixel positions below were read off the frame by eye. They are placed by Michigan Avenue
(x 3187, lon -87.62437) at 0.716 m a pixel across, and by the streets' rows down the frame
(Randolph 1160, Monroe 1690, Jackson 2087, Congress 2475); Buckingham Fountain and Lake Shore
Drive at Monroe then fall within about 20 m of where today's map has them.
"""
import os, json, math
import xml.etree.ElementTree as ET
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
K = math.cos(math.radians(41.88)) * 111320.0
def lon_of(x): return -87.62437 + (x - 3187) * 0.716 / K
ROWS = [(1160, 41.88459), (1690, 41.88063), (2087, 41.87810), (2475, 41.87577)]
def lat_of(y):
    if y <= ROWS[0][0]: return ROWS[0][1] + (ROWS[0][0] - y) * 0.69 / 111320.0
    for (y0, a0), (y1, a1) in zip(ROWS[:-1], ROWS[1:]):
        if y <= y1: return a0 + (a1 - a0) * (y - y0) / (y1 - y0)
    return ROWS[-1][1] - (y - ROWS[-1][0]) * 0.69 / 111320.0
def ll(x, y): return [round(lat_of(y), 6), round(lon_of(x), 6)]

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

# ---- Randolph to Monroe in 1938 (frame pixels, read by eye) ----
# lawn along Michigan Avenue, east kerb to the yard tracks
parks.append([ll(3205, 1175), ll(3268, 1175), ll(3268, 1672), ll(3205, 1672)])
# the drive's lawn east of the parking lot, and the shore lawn east of the Outer Drive
parks.append([ll(3905, 1182), ll(3936, 1182), ll(3936, 1672), ll(3905, 1672)])
parks.append([ll(3995, 1182), ll(4045, 1182), ll(4045, 1672), ll(3995, 1672)])
# The parking lot, on its outline in data/grantpark.json (the same frame, fitted to ten street corners there; the pixels
# above put it 30 m too far south, over Monroe Street). It was not full on the frame (0.2.94: it was drawn full, 1,900 cars):
# eleven double rows stand in its south-west half, parallel to its long side by the yard, the longest beside it and each
# shorter than the last toward the east, with a single row along the lawn on the south; all the rest is bare.
# Their lengths are read off the frame; the first is cut short where the yard's ladder, as drawn below, comes across it.
LOT = next(g for g in json.load(open(os.path.join(ROOT, 'data/grantpark.json')))['grounds'] if 'surface parking lot' in g['name'])['poly']
M = 111320.0                                                # (metres a degree of latitude; K, above, of longitude here)
def en(p): return ((p[1] + 87.62437) * K, (p[0] - 41.88063) * M)      # metres east of Michigan Avenue, north of Monroe Street
def geo(e, n): return [round(41.88063 + n / M, 6), round(-87.62437 + e / K, 6)]
_q = [en(p) for p in LOT]; _s = sorted(_q, key=lambda p: p[1]); SW, SE = sorted(_s[:2]); NW, NE = sorted(_s[2:])
ax, ay = NW[0] - SW[0], NW[1] - SW[1]; L = math.hypot(ax, ay); ux, uy = ax / L, ay / L; nx, ny = uy, -ux      # along the long side, and in from it
ROWS_M = [295, 244, 219, 180, 156, 124, 98, 77, 60, 49, 29]      # the double rows, metres
PITCH, DEPTH, FULL = 18.0, 6.0, 0.88                         # a double row and its aisle; a car and its gravel; the places taken
_la, _lb = en(ll(3268, 1665)), en(ll(3885, 1185))            # (the ladder, below)
def ladder_clear(e, n):
    """how far a point lies east of the yard's ladder"""
    dx, dy = _lb[0] - _la[0], _lb[1] - _la[1]; return ((e - _la[0]) * dy - (n - _la[1]) * dx) / math.hypot(dx, dy)
lots = []
for k, len_ in enumerate(ROWS_M):
    for half in (0, 1):
        d = 10.0 + k * PITCH + half * DEPTH                   # in from the long side
        e0, n0 = SW[0] + nx * d, SW[1] + ny * d
        t = (SW[1] + (SE[1] - SW[1]) * (e0 - SW[0]) / (SE[0] - SW[0]) + 16 - n0) / uy      # up to 16 m north of the lot's south side
        e0, n0 = e0 + ux * t, n0 + uy * t; run = len_
        while run > 20 and ladder_clear(e0 + ux * run, n0 + uy * run) < 9: run -= 1
        lots.append({'from': geo(e0, n0), 'to': geo(e0 + ux * run, n0 + uy * run), 'depth_m': DEPTH, 'full': FULL})
for f0, f1 in ((0.155, 0.270), (0.285, 0.720)):              # the row along the lawn, in two: how far along the south side
    a, b = [(SW[0] + (SE[0] - SW[0]) * f, SW[1] + (SE[1] - SW[1]) * f + 4.0) for f in (f0, f1)]
    lots.append({'from': geo(*a), 'to': geo(*b), 'depth_m': DEPTH, 'full': FULL})
# ---- the Randolph Street yard: a fan of stub tracks between the main tracks and the lot ----
# On the 1938 frame the yard is a triangle: its west side the Illinois Central's main tracks along
# the Michigan Avenue lawn, its north side Randolph Street, and its diagonal the parking lot's
# edge from the main tracks at Monroe to the drive at Randolph. Drawn as a ladder track along the
# diagonal with stub tracks off it every 6 m, running north to Randolph. The number and spacing of
# the tracks are ESTIMATED (the frame shows the fan but not every track clearly).
YARD_W = 3268                                   # the main tracks' east side (frame x), Randolph to Monroe
ladder = [(YARD_W, 1665), (3885, 1185)]          # Monroe at the main tracks to Randolph at the drive
yard = [[ll(*ladder[0]), ll(*ladder[1])]]
(xa, ya), (xb, yb) = ladder; e = 6.0 / 0.716     # 6 m in frame pixels
k = 1
while True:
    x = YARD_W + k * e
    if x > xb - e: break
    t = (x - xa) / (xb - xa); y0 = ya + (yb - ya) * t          # where this track leaves the ladder
    if y0 - 1185 > 30: yard.append([ll(x, y0), ll(x, 1185 + 14)])
    k += 1
out = {'note': 'Made by tools/build_grant_park.py: Grant Park about 1950 from OpenStreetMap relation 19511979 cut at Monroe Street, and the ground between Randolph and Monroe from the 1938 ISGS air photograph BWQ-8-50. See the tool and docs/DATA.md.',
       'parks': parks, 'lots': lots, 'yard_tracks': yard,
       # today's streets on the old yard are left out, from Michigan Avenue's east kerb to the lake,
       # but for these (today's Randolph Drive, the lower levels and Beaubien Court are later)
       'yard_box': [41.8806, -87.62415, 41.8892, -87.6120],
       'streets_1950_in_yard': ['Randolph Street', 'Monroe', 'Michigan Avenue', 'Lake Shore Drive', 'Wacker']}
json.dump(out, open(os.path.join(ROOT, 'data/grant_park_1950.json'), 'w'))
print('parks: %d, parking rows: %d, yard tracks: %d' % (len(parks), len(lots), len(yard)))
