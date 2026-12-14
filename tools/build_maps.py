#!/usr/bin/env python3
"""Draw the start screen's two maps as bitmaps.

  web/map_line.png    the whole North Shore Line, Chicago to Milwaukee. SCHEMATIC: the lake
                      shore and every station outside the stretch built so far are placed from
                      approximate coordinates, good to a kilometre or so, not from a survey.
  web/map_route.png   the stretch built so far, from the same OpenStreetMap streets and
                      footprints the scene uses (build/scene_map.json, written by build_scene.py)
  web/maps.json       where things are on the two bitmaps, for the start screen to draw
                      stations, names and the chosen run over them
"""
import os, json, math
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sm = json.load(open(os.path.join(ROOT, 'build/scene_map.json')))
LAND, WATER, STREET, MAIN, BLOCK, RAIL, FAINT = (236, 230, 214), (168, 198, 212), (252, 250, 244), (214, 204, 180), (196, 184, 160), (120, 40, 30), (150, 140, 120)

# ---------------------------------------------------------------- the stretch built
line = sm['line']; step = sm['step']
xs = [p[0] for p in line]; zs = [p[1] for p in line]
M = 4.0; PAD = 750                                  # metres per pixel; margin round the track
x0, z0 = min(xs) - PAD, min(zs) - PAD
W, H = int((max(xs) + PAD - x0) / M), int((max(zs) + PAD - z0) / M)
def px(p): return ((p[0] - x0) / M, (p[1] - z0) / M)
im = Image.new('RGB', (W * 2, H * 2), LAND); d = ImageDraw.Draw(im)       # drawn double size, then reduced, for smooth lines
def poly(pts, col, width):
    d.line([(x * 2, y * 2) for x, y in map(px, pts)], fill=col, width=max(1, int(width * 2)), joint='curve')
for b in sm['blds']: d.polygon([(x * 2, y * 2) for x, y in map(px, b)], fill=BLOCK)
for kind, width, pts in sm['roads']:
    if kind == 4: poly(pts, WATER, width / M)
for kind, width, pts in sm['roads']:
    if kind in (2, 3): poly(pts, STREET, max(width / M, 1.0))
for kind, width, pts in sm['roads']:
    if kind in (0, 1): poly(pts, MAIN, max(width / M, 1.6) + 0.4)
poly(line, (255, 255, 255), 3.4); poly(line, RAIL, 1.8)
im = im.resize((W, H), Image.LANCZOS).quantize(64, dither=Image.Dither.NONE)
im.save(os.path.join(ROOT, 'web/map_route.png'), optimize=True)

def at(s):
    i = min(int(s / step), len(line) - 2); t = s / step - i
    return px((line[i][0] + (line[i + 1][0] - line[i][0]) * t, line[i][1] + (line[i + 1][1] - line[i][1]) * t))
L = (len(line) - 1) * step
ALT = {n_: (x_, z_) for n_, s_, x_, z_ in json.load(open(os.path.join(ROOT, 'build/route_meta.json'))).get('alt_stations', [])}      # stations on the southbound line round the Loop: where they really are
def spot(s, n): return px(ALT[n]) if n in ALT else at(s)
opened = [(s + (12 if k in (5, 6) else 0), n) for s, k, n in sm['stations'] if k in (2, 3, 5, 6)]      # the stops, as the simulator numbers them
route = {'file': 'map_route.png', 'w': W, 'h': H, 'metresPerPixel': M, 'length': L,
         'track': [[round(v, 1) for v in at(s)] + [s] for s in [min(k * 50.0, L) for k in range(int(L / 50) + 2)]],
         'stations': [{'name': n, 's': s, 'x': round(spot(s, n)[0], 1), 'y': round(spot(s, n)[1], 1)} for s, n in opened],
         'closed': [{'name': n, 'x': round(at(s)[0], 1), 'y': round(at(s)[1], 1)} for s, k, n in sm['stations'] if k < 2],
         'passed': [{'name': n, 'x': round(at(s)[0], 1), 'y': round(at(s)[1], 1)} for s, k, n in sm['stations'] if k == 4],
         'crossings': [{'name': n, 'x': round(at(s)[0], 1), 'y': round(at(s)[1], 1)} for s, n in sm['cross']]}

# ---------------------------------------------------------------- the whole line (schematic)
lat0, lon0 = sm['origin']
def ll(x, z): return (lat0 - z / 111200.0, lon0 + x / (111320.0 * math.cos(math.radians(lat0))))
built = [ll(*p) for p in line[::20]]
SHORE = [(41.80, -87.58), (41.88, -87.612), (41.925, -87.628), (41.963, -87.634), (42.02, -87.662), (42.055, -87.670), (42.08, -87.682), (42.107, -87.722),
         (42.135, -87.752), (42.185, -87.787), (42.255, -87.820), (42.31, -87.830), (42.36, -87.815), (42.44, -87.800), (42.49, -87.798), (42.585, -87.810),
         (42.68, -87.800), (42.73, -87.778), (42.78, -87.757), (42.84, -87.822), (42.91, -87.850), (42.98, -87.868), (43.03, -87.893), (43.10, -87.865)]
MAINLINE_N = [(42.0628, -87.7585), (42.079, -87.768), (42.128, -87.797), (42.170, -87.823), (42.225, -87.842), (42.280, -87.850), (42.318, -87.853), (42.343, -87.847),
              (42.400, -87.836), (42.447, -87.830), (42.480, -87.826), (42.530, -87.840), (42.580, -87.852), (42.650, -87.842), (42.716, -87.826), (42.800, -87.846),
              (42.880, -87.880), (42.960, -87.910), (43.010, -87.918), (43.0375, -87.919)]
MAINLINE_S = [(41.9398, -87.6532), (41.918, -87.6527), (41.910, -87.649),
              (41.8968, -87.6359), (41.8885, -87.6337), (41.8857, -87.6260), (41.8795, -87.6260), (41.8674, -87.6266)]
SHORE_LINE = [(42.0193, -87.6732), (42.045, -87.682), (42.073, -87.6906), (42.105, -87.733), (42.135, -87.758), (42.184, -87.797), (42.252, -87.840), (42.279, -87.846), (42.318, -87.853)]
MUNDELEIN = [(42.280, -87.850), (42.283, -87.953), (42.263, -88.003)]
# principal stations about 1950 (the Electroliners' stops among them); built: index among the simulator's open stations
STATIONS = [('Milwaukee', 43.0375, -87.919, -1), ('Racine', 42.716, -87.826, -1), ('Kenosha', 42.580, -87.852, -1), ('Zion', 42.447, -87.830, -1),
            ('Waukegan', 42.343, -87.847, -1), ('North Chicago Jct.', 42.318, -87.853, -1), ('Lake Bluff', 42.280, -87.850, -1), ('Briergate', 42.170, -87.823, -1),
            ('Northbrook', 42.128, -87.797, -1), ('Glenayre', 42.079, -87.768, -1),]
for i, (s, n) in enumerate(opened):
    la, lo = ll(*(ALT[n] if n in ALT else line[min(int(s / step), len(line) - 1)])); STATIONS.append((n, la, lo, i))
LAT1, LAT0, LON0, LON1 = 43.09, 41.84, -88.03, -87.56
KM = 0.11                                           # km per pixel
c = math.cos(math.radians(42.45))
def lp(la, lo): return ((lo - LON0) * 111.32 * c / KM, (LAT1 - la) * 111.2 / KM)
LW, LH = int(lp(LAT0, LON1)[0]), int(lp(LAT0, LON1)[1])
im = Image.new('RGB', (LW * 3, LH * 3), LAND); d = ImageDraw.Draw(im)
def lpoly(pts, col, width): d.line([(x * 3, y * 3) for x, y in (lp(*p) for p in pts)], fill=col, width=max(1, int(width * 3)), joint='curve')
d.polygon([(x * 3, y * 3) for x, y in [lp(*p) for p in SHORE] + [lp(43.10, -87.50), lp(41.80, -87.50)]], fill=WATER)
y = lp(42.4925, 0)[1] * 3                            # the state line
for x in range(0, LW * 3, 24): d.line([(x, y), (x + 12, y)], fill=FAINT, width=2)
lpoly(SHORE_LINE, FAINT, 1.0); lpoly(MUNDELEIN, FAINT, 1.0)
lpoly(MAINLINE_S, RAIL, 1.5); lpoly(MAINLINE_N, RAIL, 1.5)
lpoly(built + [MAINLINE_N[0]], (255, 255, 255), 4.0); lpoly(built + [MAINLINE_N[0]], (200, 60, 30), 2.6)
im = im.resize((LW, LH), Image.LANCZOS).quantize(32, dither=Image.Dither.NONE)
im.save(os.path.join(ROOT, 'web/map_line.png'), optimize=True)
whole = {'file': 'map_line.png', 'w': LW, 'h': LH, 'kmPerPixel': KM,
         'stations': [{'name': n, 'x': round(lp(la, lo)[0], 1), 'y': round(lp(la, lo)[1], 1), 'built': b} for n, la, lo, b in STATIONS]}
json.dump({'line': whole, 'route': route}, open(os.path.join(ROOT, 'web/maps.json'), 'w'), separators=(',', ':'))
print('map_route.png %dx%d, map_line.png %dx%d, %d open stations' % (W, H, LW, LH, len(opened)))
