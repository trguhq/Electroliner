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
  Michigan Avenue, the fan of yard tracks, a large wedge-shaped surface parking lot full of
  cars in diagonal rows, a drive, a lawn strip, the Outer Drive and the shore lawn.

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
# the parking lot: a wedge with its point at Monroe on the yard side, filled with rows of cars
# parallel to its long diagonal side (from the tracks at Monroe to Randolph by the drive)
LOT = [(3444, 1673), (3891, 1673), (3891, 1180)]
lots = []
ax, ay = LOT[2][0] - LOT[0][0], LOT[2][1] - LOT[0][1]; L = math.hypot(ax, ay); ux, uy = ax / L, ay / L; nx, ny = -uy, ux
if (LOT[1][0] - LOT[0][0]) * nx + (LOT[1][1] - LOT[0][1]) * ny < 0: nx, ny = -nx, -ny
depth_px = (LOT[1][0] - LOT[0][0]) * nx + (LOT[1][1] - LOT[0][1]) * ny
ROW = 9.5 / 0.716                                           # a row of cars and its aisle, in pixels
k = 0
while (k + 1) * ROW <= depth_px:
    d = (k + 0.5) * ROW
    # where this row meets the wedge's other two sides: the bottom (Monroe) and the right (the drive)
    px0, py0 = LOT[0][0] + nx * d, LOT[0][1] + ny * d
    ts = []
    for (x1, y1), (x2, y2) in ((LOT[0], LOT[1]), (LOT[1], LOT[2])):
        ex, ey = x2 - x1, y2 - y1; den = ux * ey - uy * ex
        if abs(den) < 1e-9: continue
        t = ((x1 - px0) * ey - (y1 - py0) * ex) / den; sgm = ((x1 - px0) * uy - (y1 - py0) * ux) / den
        if -0.01 <= sgm <= 1.01: ts.append(t)
    if len(ts) >= 2:
        t0, t1 = min(ts) + 6, max(ts) - 6
        if t1 - t0 > 20:
            a = ll(px0 + ux * t0, py0 + uy * t0); b = ll(px0 + ux * t1, py0 + uy * t1)
            lots.append({'from': a, 'to': b, 'depth_m': 6.0, 'full': 0.85})
    k += 1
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
