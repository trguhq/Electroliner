#!/usr/bin/env python3
"""Draw the start screen's two maps as bitmaps.

  web/map_line.png    the whole North Shore Line, Chicago to Milwaukee. SCHEMATIC: the lake
                      shore and every station outside the stretch built so far are placed from
                      approximate coordinates, good to a kilometre or so, not from a survey.
  web/map_route.png   the stretch built so far, from the same OpenStreetMap streets and
                      footprints the scene uses (build/scene_map.json, written by build_scene.py)
  web/maps.json       where things are on the two bitmaps, for the start screen to draw
                      stations, names and the chosen run over them

With LINE=evanston, the same for a line that leaves the main line (tools/build_line.py): web/map_route_evanston.png (the
main line's streets and buildings before it leaves, the line's own beyond), web/map_line_evanston.png (a schematic of
Chicago's North Side and Evanston) and their entry in maps.json under "lines". Likewise LINE=ravenswood, whose entry has the
line's service besides, out of its record (data/ravenswood_1950.json), for the page to make a timetable of.
"""
import os, json, math, re
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINE = os.environ.get('LINE', '')
LDIR = os.path.join(ROOT, 'build', 'line_' + LINE) if LINE else os.path.join(ROOT, 'build')
SUF = '_' + LINE if LINE else ''
sm = json.load(open(os.path.join(LDIR, 'scene_map.json')))
def with_far(m): m['blds'] = m['blds'] + m.pop('far_blds', []); m['roads'] = m['roads'] + m.pop('far_roads', []); return m      # (with the city beyond the two bends, which the scene has apart)
with_far(sm)
if LINE:      # the main line's streets and buildings before the line leaves it (the line's own scene has only those beyond; all of them for one that parts from it short of Howard, whose trains see them too: src/line.h)
    import numpy as np
    from scipy.spatial import cKDTree
    msm = with_far(json.load(open(os.path.join(ROOT, 'build/scene_map.json')))); SPLIT_S = json.load(open(os.path.join(LDIR, 'route_meta.json')))['s0']
    _mt = cKDTree(np.array(msm['line'])); _before = lambda pts: SPLIT_S < 25000 or _mt.query(np.mean(np.array(pts, float), axis=0))[1] * msm['step'] < SPLIT_S
    sm['blds'] = [b for b in msm['blds'] if _before(b)] + sm['blds']
    sm['roads'] = [r for r in msm['roads'] if _before(r[2])] + sm['roads']
# The schematic of a line: the part of the map it shows (north, south, west, east), km a pixel, the latitude it is true to scale at, and the names on it. slant: is a stretch that runs across the map to have its
# stations' names on a slant (side by side they would lie over one another)?
VIEW = {'evanston': dict(box=(42.105, 41.855, -87.80, -87.57), km=0.034, at=41.98, slant=False, names=(('LAKE MICHIGAN', 41.99, -87.615, 'water'), ('Evanston', 42.047, -87.715, 'place'), ('Wilmette', 42.077, -87.735, 'place'), ('Chicago', 41.93, -87.735, 'place'))),
        'ravenswood': dict(box=(41.9995, 41.8605, -87.760, -87.600), km=0.018, at=41.93, slant=True, names=(('LAKE MICHIGAN', 41.935, -87.618, 'water'), ('Chicago', 41.905, -87.725, 'place'), ('Riverview Park', 41.9418, -87.6935, 'place')))}.get(LINE)
LAND, WATER, STREET, MAIN, BLOCK, RAIL, FAINT = (236, 230, 214), (168, 198, 212), (252, 250, 244), (214, 204, 180), (196, 184, 160), (120, 40, 30), (150, 140, 120)
# The track as the bitmaps show it: a neutral dark line, not red. The model's track runs on beyond where the North Shore's
# trains went (some 4.8 miles south of Roosevelt Road, for the 'L' trains), and the owner asked (24 December 2026) that only
# the route actually in play be red: the page paints that over the bitmap, from the 'track' lists in maps.json.
TRACK = (96, 88, 74)
PARK = (206, 217, 182)

# ---------------------------------------------------------------- the stretch built
line = sm['line']; step = sm['step']
xs = [p[0] for p in line]; zs = [p[1] for p in line]
M = 14.0; PAD = 750                                  # metres per pixel; margin round the track
x0, z0 = min(xs) - PAD, min(zs) - PAD
W, H = int((max(xs) + PAD - x0) / M), int((max(zs) + PAD - z0) / M)
def px(p): return ((p[0] - x0) / M, (p[1] - z0) / M)
im = Image.new('RGB', (W * 2, H * 2), LAND); d = ImageDraw.Draw(im)       # drawn double size, then reduced, for smooth lines
def poly(pts, col, width):
    d.line([(x * 2, y * 2) for x, y in map(px, pts)], fill=col, width=max(1, int(width * 2)), joint='curve')
# The parks, cemeteries and playing fields, green under the streets: the scene's own, and Riverview's ground, which stands beyond the scene, out of its landmark's record (data/prominent.json, "grounds"; the
# project owner, 31 December 2026: "no riverside park in the map"). Those with a name board in the picture (src/gen/placards.cpp: a park or cemetery of some size) are named; the page leaves out a name far wider than its park, but never Riverview's.
BOARDS = [(n_, float(x_), float(z_), int(k_)) for n_, x_, z_, k_ in re.findall(r'\{"([^"]*)", (-?[\d.]+)f, (-?[\d.]+)f, -?[\d.]+f, (\d+), \d+\}', open(os.path.join(ROOT, 'src/gen/placards.cpp')).read())]
greens = [p_ for k_, p_ in sm.get('areas', []) if k_ in (0, 1, 4)]; parks = []
def green(n_, x_, z_, q_): lo, hi = px((min(p_[0] for p_ in q_), min(p_[1] for p_ in q_))), px((max(p_[0] for p_ in q_), max(p_[1] for p_ in q_))); parks.append({'name': n_, 'x': round((lo[0] + hi[0]) / 2, 1), 'y': round((lo[1] + hi[1]) / 2, 1), 'w': round(hi[0] - lo[0], 1)})
for r_ in json.load(open(os.path.join(ROOT, 'data/prominent.json'))):
    if (r_.get('model') or {}).get('kind') != 'riverview': continue
    g_ = r_['grounds']
    for n_, x_, z_, k_ in BOARDS:
        if n_ == r_['name']:
            x_, z_, a_, b_ = x_ + g_['offset_east_m'], z_ + g_['offset_south_m'], g_['ew_m'] / 2, g_['ns_m'] / 2; q_ = [(x_ - a_, z_ - b_), (x_ + a_, z_ - b_), (x_ + a_, z_ + b_), (x_ - a_, z_ + b_)]; greens.append(q_); green(n_, x_, z_, q_); parks[-1]['always'] = 1
def within(q_, x_, z_): return sum((a_[1] > z_) != (b_[1] > z_) and x_ < a_[0] + (z_ - a_[1]) * (b_[0] - a_[0]) / (b_[1] - a_[1]) for a_, b_ in zip(q_, q_[1:] + q_[:1])) % 2 == 1
for n_, x_, z_, k_ in BOARDS:
    q_ = max((q for q in greens if within(q, x_, z_)), key=lambda q: max(p_[0] for p_ in q) - min(p_[0] for p_ in q), default=None) if k_ == 4 else None
    if q_: green(n_, x_, z_, q_)
for q_ in greens: d.polygon([(x * 2, y * 2) for x, y in map(px, q_)], fill=PARK)
for b in sm['blds']: d.polygon([(x * 2, y * 2) for x, y in map(px, b)], fill=BLOCK)
for kind, width, pts in sm['roads']:
    if kind == 4: poly(pts, WATER, width / M)
for k_, q_ in sm.get('areas', []):
    if k_ == 2: d.polygon([(x * 2, y * 2) for x, y in map(px, q_)], fill=WATER)      # (the waters the scene has by their banks)
for o_ in json.load(open(os.path.join(ROOT, 'data/streams_1950.json')))['streams']: poly([p_[:2] for p_ in o_['pts']], WATER, max(o_['pts'][-1][3], 24.0) / M)      # (and the narrow rivers and the streams: src/streams.h)
for kind, width, pts in sm['roads']:
    if kind in (2, 3): poly(pts, STREET, max(width / M, 1.0))
for kind, width, pts in sm['roads']:
    if kind in (0, 1): poly(pts, MAIN, max(width / M, 1.6) + 0.4)
poly(line, (255, 255, 255), 3.4); poly(line, TRACK, 1.8)
im = im.resize((W, H), Image.LANCZOS).quantize(64, dither=Image.Dither.NONE)
im.save(os.path.join(ROOT, 'web/map_route%s.png' % SUF), optimize=True)

def at(s):
    i = min(int(s / step), len(line) - 2); t = s / step - i
    return px((line[i][0] + (line[i + 1][0] - line[i][0]) * t, line[i][1] + (line[i + 1][1] - line[i][1]) * t))
L = (len(line) - 1) * step
ALT = {n_: (x_, z_) for n_, s_, x_, z_ in json.load(open(os.path.join(LDIR, 'route_meta.json'))).get('alt_stations', [])}      # stations on the southbound line round the Loop: where they really are
def spot(s, n): return px(ALT[n]) if n in ALT else at(s)
# every stop, as the simulator numbers them for a CTA train (it has every 'L' station); the flags: a local
# station (the Electroliners ran past it), and an 'L' station no North Shore train called at
allstops = [(s + (12 if k in (4, 5, 6) else 0), n, k in (7, 8), k == 4) for s, k, n in sm['stations'] if k in (2, 3, 4, 5, 6, 7, 8, 9, 10)]
opened = [(s, n) for s, n, loc, l_ in allstops if not loc and not l_]                                       # ... and as it numbers them for the Electroliner
def across(s):
    """how a station's name stands on a line whose own part turns across the map (VIEW, slant): on a slant where the line runs more east and west than north and south, else to the left of it"""
    if VIEW is None or not VIEW['slant'] or s <= SPLIT_S: return {}
    turned = lambda s_: abs(at(min(s_ + 120, L))[0] - at(max(s_ - 120, 0))[0]) > abs(at(min(s_ + 120, L))[1] - at(max(s_ - 120, 0))[1])
    return {'slant': 1} if turned(s) or s > L - 400 and turned(s - 700) else {'left': 1}      # (and at the line's end, close by one so named: Kimball)
route = {'file': 'map_route%s.png' % SUF, 'w': W, 'h': H, 'metresPerPixel': M, 'length': L,
         'track': [[round(v, 1) for v in at(s)] + [s] for s in [min(k * 50.0, L) for k in range(int(L / 50) + 2)]],
         'stations': [dict({'name': n, 's': s, 'x': round(spot(s, n)[0], 1), 'y': round(spot(s, n)[1], 1), 'local': loc}, **({'l': True} if l_ else {}), **across(s)) for s, n, loc, l_ in allstops],
         'loopTurn': json.load(open(os.path.join(LDIR, 'route_meta.json')))['alt'][0],          # Tower 12: where a train round the Loop turns up Wabash
         'parks': parks,
         'closed': [{'name': n, 'x': round(at(s)[0], 1), 'y': round(at(s)[1], 1)} for s, k, n in sm['stations'] if k < 2],
         'passed': [{'name': n, 'x': round(at(s)[0], 1), 'y': round(at(s)[1], 1), 'kind': 'L' if k == 4 else 'local'} for s, k, n in sm['stations'] if k == 4],
         'crossings': [{'name': n, 'x': round(at(s)[0], 1), 'y': round(at(s)[1], 1)} for s, n in sm['cross']]}

# ---------------------------------------------------------------- the whole line (schematic)
lat0, lon0 = sm['origin']
def ll(x, z): return (lat0 - z / 111200.0, lon0 + x / (111320.0 * math.cos(math.radians(lat0))))
built = [ll(*p) for p in line[::20]]
SHORE = [(41.80, -87.58), (41.88, -87.612), (41.925, -87.628), (41.963, -87.634), (42.02, -87.662), (42.055, -87.670), (42.08, -87.682), (42.107, -87.722),
         (42.135, -87.752), (42.185, -87.787), (42.255, -87.820), (42.31, -87.830), (42.36, -87.815), (42.44, -87.800), (42.49, -87.798), (42.585, -87.810),
         (42.68, -87.800), (42.73, -87.778), (42.78, -87.757), (42.84, -87.822), (42.91, -87.850), (42.98, -87.868), (43.03, -87.893), (43.10, -87.865)]
MAINLINE_N = [(42.4927, -87.8450), (42.530, -87.846), (42.580, -87.852), (42.650, -87.842), (42.716, -87.826), (42.800, -87.846),
              (42.880, -87.880), (42.960, -87.910), (43.010, -87.918), (43.0375, -87.919)]
MAINLINE_S = [(41.9398, -87.6532), (41.918, -87.6527), (41.910, -87.649),
              (41.8968, -87.6359), (41.8885, -87.6337), (41.8857, -87.6260), (41.8795, -87.6260), (41.8674, -87.6266)]
SHORE_LINE = [(42.0193, -87.6732), (42.045, -87.682), (42.073, -87.6906), (42.105, -87.733), (42.135, -87.758), (42.184, -87.797), (42.252, -87.840), (42.279, -87.846), (42.318, -87.853)]
MUNDELEIN = [(42.280, -87.850), (42.283, -87.953), (42.263, -88.003)]
# principal stations about 1950 (the Electroliners' stops among them); built: index among the simulator's open stations
STATIONS = []
for i, (s, n) in enumerate(opened):
    la, lo = ll(*(ALT[n] if n in ALT else line[min(int(s / step), len(line) - 1)])); STATIONS.append((n, la, lo, i))
LAT1, LAT0, LON0, LON1 = 43.09, 41.84, -88.03, -87.56
KM = 0.11                                           # km per pixel
if LINE: (LAT1, LAT0, LON0, LON1), KM = VIEW['box'], VIEW['km']
c = math.cos(math.radians(42.45 if not LINE else VIEW['at']))
def lp(la, lo): return ((lo - LON0) * 111.32 * c / KM, (LAT1 - la) * 111.2 / KM)
LW, LH = int(lp(LAT0, LON1)[0]), int(lp(LAT0, LON1)[1])
im = Image.new('RGB', (LW * 3, LH * 3), LAND); d = ImageDraw.Draw(im)
def lpoly(pts, col, width): d.line([(x * 3, y * 3) for x, y in (lp(*p) for p in pts)], fill=col, width=max(1, int(width * 3)), joint='curve')
d.polygon([(x * 3, y * 3) for x, y in [lp(*p) for p in SHORE] + [lp(43.10, -87.50), lp(41.80, -87.50)]], fill=WATER)
y = lp(42.4925, 0)[1] * 3                            # the state line
if not LINE:
    for x in range(0, LW * 3, 24): d.line([(x, y), (x + 12, y)], fill=FAINT, width=2)
lpoly(SHORE_LINE, FAINT, 1.0); lpoly(MUNDELEIN, FAINT, 1.0)
if LINE: lpoly([ll(*p) for p in msm['line'][int(SPLIT_S / msm['step'])::20]], FAINT, 1.2)      # the North Shore's own line on, out of Howard
if not LINE or VIEW['km'] > 0.03: lpoly(MAINLINE_S, TRACK, 1.5)      # (good to a few hundred metres: at a finer scale it shows beside the line as built, which covers it)
lpoly(built, (255, 255, 255), 4.0); lpoly(built, TRACK, 2.2)
im = im.resize((LW, LH), Image.LANCZOS).quantize(32, dither=Image.Dither.NONE)
im.save(os.path.join(ROOT, 'web/map_line%s.png' % SUF), optimize=True)
whole = {'file': 'map_line%s.png' % SUF, 'w': LW, 'h': LH, 'kmPerPixel': KM,
         'track': [[round(lp(*ll(*line[i]))[0], 1), round(lp(*ll(*line[i]))[1], 1), round(i * step, 1)] for i in list(range(0, len(line) - 1, 20)) + [len(line) - 1]],      # the track built, for the page to paint the route in play over the bitmap
         'stations': [dict({'name': n, 'x': round(lp(la, lo)[0], 1), 'y': round(lp(la, lo)[1], 1), 'built': b}, **across(opened[b][0])) for n, la, lo, b in STATIONS]}
if LINE:      # where the schematic's names go (the main line's map has its own, in the page)
    whole['labels'] = [{'text': n_, 'x': round(lp(la_, lo_)[0], 1), 'y': round(lp(la_, lo_)[1], 1), 'kind': k_} for n_, la_, lo_, k_ in VIEW['names']]
_mp = os.path.join(ROOT, 'web/maps.json')
def service(sv):
    """The line's service as its record has it, for the page's timetable: which trains call at each station short of the Loop ('all', or only the A or the B trains), from when to when a train runs, from when to
    when they skip stops, how often, how long to Randolph and Wells, how many cars"""
    def clock(text): return ['%02d:%02d' % ((int(h) % 12 + (12 if ap == 'p' else 0)), int(m)) for h, m, ap in re.findall(r'(\d+):(\d+) ([ap])\.m\.', text)]
    sk, ev, stops = sv['skip_stop'], sv['every'], [n for _, n, _, _ in allstops]; calls = {}
    for which, names in (('all', sk['all']), ('A', sk['A']), ('B', sk['B'])):
        for nm in names:
            hit = [n for n in stops if n.split()[:len(nm.split())] == nm.split()]
            if hit: calls[hit[0]] = which          # (the ten Loop stations are the page's own list)
    hours, till = clock(sv['hours']), clock(sk['to'])
    return {'calls': calls, 'first': hours[0], 'last': hours[1], 'skipStop': {'from': clock(sk['from'])[0], 'to': till[0], 'toSat': till[1]}, 'every': {'day': int(re.search(r'every (\d+) minutes', ev['what']).group(1)), 'until': clock(ev['what'])[1], 'other': ev['otherwise_min'][0]},
            'minutes': {'skipStop': sv['minutes']['kimball_to_randolph_wells'], 'local': sv['minutes']['local']}, 'cars': {'rush': sv['cars']['rush'], 'other': sv['cars']['midday']}}
if LINE:
    _rec = os.path.join(ROOT, 'data/%s_1950.json' % LINE); _sv = json.load(open(_rec)).get('services') if os.path.exists(_rec) else None
    _all = json.load(open(_mp)); _all.setdefault('lines', {})[LINE] = {'line': whole, 'route': route, **({'service': service(_sv)} if _sv else {})}
else:
    _all = {'line': whole, 'route': route}
    try: _all['lines'] = json.load(open(_mp)).get('lines', {})          # (the lines' own maps, kept)
    except (OSError, ValueError): pass
json.dump(_all, open(_mp, 'w'), separators=(',', ':'))
print('map_route%s.png %dx%d, map_line%s.png %dx%d, %d open stations' % (SUF, W, H, SUF, LW, LH, len(opened)))
