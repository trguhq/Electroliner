"""The Illinois Central's Randolph Street yard, Chicago, and what lay about it, in June 1950.

North of Monroe Street today's map and elevation data have Millennium Park (2004), Maggie Daley Park (2015) and the decks of
Illinois Center: a hill 9 to 15 m over the ground of 1950. Then the railroad's cut through Grant Park ran on level under
Monroe Street and opened into the yard, one floor from there to the river; Randolph Street crossed it on a viaduct from
Michigan Avenue to the Outer Drive (both of 1937); beside it lay the parking lot, and the Drive came down from Randolph Street
to Monroe Street on a bank of its own (the owner, 26 December 2026: "Level the yard").

Everything here is read by eye off frame BWQ-8-50 of the Cook County flight of 29 November 1938 (Illinois State Geological
Survey; build/chi/, not committed) and laid in the world's metres (x east, z south). The frame's fit
(data/georef/ilhap_1938_bwq08050.json, sixteen points, all but two of them south of Monroe Street) runs 6 per cent short going
north, 21 m by Randolph Street; at() puts that right by the middles of the two streets, which have not moved. The river's
dock then falls within 20 m of today's.

Who reads it:
  tools/ground_1950.py     surface(): the ground, in place of today's
  tools/build_grant_park.py   tracks(), rows(), STREETS and the outlines, into data/grant_park_1950.json
                              (from which tools/build_branches.py lays the tracks and tools/build_scene.py the rest)

SOURCED from the frame: where everything lies; that tracks ran on under Randolph Street; the height of the viaduct (its shadow is
19 to 20 m long under a sun some 25 degrees up: about 8 m to its deck). The floor's level, 178.5 m, is that of the old
ground wherever today's survey still finds it unbuilt on north of Randolph Street (its lowest tenth, 178.4 to 178.6 m) and
of the cut south of Monroe Street (178.1). ASSUMED: the number and spacing of the tracks (one fan off one ladder, 6.5 m apart); the lot's
own fall; that the Drive's bank falls evenly from Randolph Street. The Outer Drive's viaduct from Randolph Street to the
bridge at the river's mouth is not laid: the scene has no Lake Shore Drive north of the river for it to lead to.
"""
import os, json, math
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
# the world's metres (tools/build_route.py: WGS84, about its first point)
LAT0, LON0 = 42.0196566, -87.6734958
_A, _E2 = 6378137.0, 0.00669437999014
_W = math.sqrt(1 - _E2 * math.sin(math.radians(LAT0)) ** 2)
RN = _A / _W; RM = _A * (1 - _E2) / _W ** 3; _CL = math.cos(math.radians(LAT0))
def xz(lat, lon): return np.radians(np.asarray(lon, float) - LON0) * RN * _CL, -np.radians(np.asarray(lat, float) - LAT0) * RM
def ll(x, z): return [round(LAT0 + math.degrees(-z / RM), 7), round(LON0 + math.degrees(x / (RN * _CL)), 7)]

# ---- the frame ----
MONROE_Z, RANDOLPH_Z = 15416.0, 15019.5          # the middles of the two streets, at x 4240 and 4300
_H = np.array(json.load(open(os.path.join(ROOT, 'data/georef/ilhap_1938_bwq08050.json')))['H'], float)
def _raw(px):
    p = np.atleast_2d(np.asarray(px, float)) + [3080, 300]              # (pixels are given from the corner (3080, 300) of the frame)
    v = np.column_stack([p, np.ones(len(p))]) @ _H.T
    return np.stack(xz(v[:, 1] / v[:, 2], v[:, 0] / v[:, 2]), 1)
_ZM = float(_raw([(300, 1397)])[0, 1]); _KZ = (MONROE_Z - RANDOLPH_Z) / (_ZM - float(_raw([(300, 868)])[0, 1]))
def at(px):
    """places on the frame -> the world's x, z"""
    q = _raw(px); q[:, 1] = MONROE_Z + (q[:, 1] - _ZM) * np.where(q[:, 1] < _ZM, _KZ, 1.0); return q

LOT_WEST = at([(355, 1375), (395, 1300), (440, 1215), (495, 1115), (530, 1050), (560, 1000), (580, 968), (610, 930), (640, 900), (675, 872)])      # the yard's edge, south to north
LOT_EAST = at([(820, 880), (800, 960), (792, 1010), (794, 1060), (808, 1100), (814, 1200), (817, 1322)])                                    # north to south
# the parked rows: eleven double rows, south end to north end, and the single one along the lawn on the south
ROWS2 = [((388, 1355), (585, 1012)), ((447, 1308), (599, 1025)), ((474, 1318), (612, 1060)), ((503, 1318), (619, 1104)), ((533, 1317), (628, 1131)), ((560, 1314), (636, 1168)),
         ((588, 1314), (646, 1197)), ((615, 1312), (655, 1224)), ((643, 1312), (675, 1236)), ((672, 1311), (696, 1250)), ((709, 1292), (720, 1256))]
ROWS1 = [((372, 1342), (566, 992)), ((455, 1335), (500, 1333)), ((507, 1334), (697, 1327))]

# ---- the ground ----
FLOOR = 178.5
WALL_X = 4138.0             # the foot of the promenade along Michigan Avenue (the wall stood 0 to 25 m further east: the wide ground grid's 25 m cells take that to fall)
DRIVE_X, DRIVE_HALF, DRIVE_TOP, DRIVE_FOOT = 4632.0, 17.5, 186.0, 181.5
_RIVER = np.array([(4100, 14550), (4200, 14555), (4300, 14566), (4400, 14579), (4500, 14594), (4600, 14609), (4700, 14615), (4800, 14621), (4900, 14603), (5000, 14620), (5092, 14690)], float)      # 10 m off its south bank
WATER = 177.2               # what the survey has lower than this is water or the bank by it, and is left
BOX = (4100.0, 14540.0, 5100.0, 15500.0)

def _curve(p, h0, h1, radius, step=1.0):
    """on from p, heading h0 degrees east of north, round to heading h1"""
    n = max(2, int(abs(math.radians(h1 - h0)) * radius / step) + 1); out = [np.asarray(p, float)]
    for k in range(1, n + 1):
        h = math.radians(h0 + (h1 - h0) * (k - 0.5) / n); d = abs(math.radians(h1 - h0)) * radius / n
        out.append(out[-1] + d * np.array([math.sin(h), -math.cos(h)]))
    return out
def _ladder():
    """off the east running track in the cut 105 m south of Monroe Street, round to 30 degrees east of north along the lot's edge, and round again to run north under Randolph Street"""
    p = _curve((4190.65, 15520.0), -3.4, 30.0, 150.0)
    k = (p[-1][1] - 15060.0) / math.cos(math.radians(30)); p.append(p[-1] + k * np.array([math.sin(math.radians(30)), -math.cos(math.radians(30))]))
    p += _curve(p[-1], 30.0, 0.0, 150.0)[1:]; p.append(np.array([p[-1][0], NORTH_END]))
    return np.array(p)
NORTH_END = 14965.0         # where the tracks are ended, clear of the viaduct on its north side: they ran on to the river, which is not laid
LADDER = _ladder()

def _in(poly, x, z):
    c = np.zeros(x.shape, bool)
    for (x0, z0), (x1, z1) in zip(poly, np.roll(poly, -1, axis=0)):
        if z0 != z1: c ^= ((z0 > z) != (z1 > z)) & (x < x0 + (z - z0) * (x1 - x0) / (z1 - z0))
    return c
def _off(line, x, z):
    d = np.full(x.shape, 1e9)
    for a, b in zip(line[:-1], line[1:]):
        ab = b - a; t = np.clip(((x - a[0]) * ab[0] + (z - a[1]) * ab[1]) / max(float(ab @ ab), 1e-9), 0, 1); d = np.minimum(d, np.hypot(x - a[0] - t * ab[0], z - a[1] - t * ab[1]))
    return d
def surface(lat, lon):
    """the ground of 1950 at each place, metres; nan where today's stands"""
    x, z = xz(lat, lon); h = np.full(x.shape, np.nan)
    north = (z < 14993) & (x >= 4113) & (x <= 5092) & (z > np.interp(x, _RIVER[:, 0], _RIVER[:, 1]))
    mid = (z >= 14993) & (x >= WALL_X) & (((z < 15066) & (x <= 5092)) | ((z >= 15066) & (z < 15403) & (x <= 4706)) | ((z >= 15403) & (z < 15433) & (x <= 4261)))
    south = (z >= 15433) & (z < 15487) & (x >= 4141) & (x <= 4243)
    m = north | mid | south
    if not m.any(): return h
    X, Z = x[m], z[m]; F = FLOOR - 0.4 * np.clip((Z - 15400) / 87.0, 0, 1); H = F.copy()
    # the lot and the lawn south of it: level with the yard along its edge, and up to Monroe Street and a little toward the Drive
    lad = _off(LADDER[::6], X, Z); east = X > np.interp(-Z, -LADDER[:, 1], LADDER[:, 0]) + 5
    want = np.interp(Z, [15035, 15367, 15403], [179.2, 180.6, 181.4])
    lot = (Z > 15036) & (Z < 15403) & east
    H = np.where(lot, np.minimum(want, F + 0.06 * np.maximum(0, lad - 26)), H)
    # the Drive on its bank, from Randolph Street's level down to Monroe Street's
    top = np.interp(Z, [15050, 15395], [DRIVE_TOP, DRIVE_FOOT]); out = np.maximum(0, np.abs(X - DRIVE_X) - DRIVE_HALF)
    shore = np.where(X > DRIVE_X, np.interp(Z, [15040, 15403], [178.9, 180.6]), H)
    H = np.where((Z > 15000) & (X > DRIVE_X) & (Z < 15403) & (Z > 15066), shore, H)
    H = np.maximum(H, np.where((Z >= 15000) & (Z < 15403), top - out / np.where(X < DRIVE_X, 3.5, 4.5), -1e9))
    # its corner with Randolph Street, whose roadway comes on to it from the viaduct's end; north of that nothing is laid, and the bank ends
    cx = np.maximum(0, np.maximum(4606 - X, X - (DRIVE_X + DRIVE_HALF))); cz = np.maximum(0, np.maximum(15001 - Z, Z - 15040))
    H = np.maximum(H, DRIVE_TOP - np.hypot(cx, cz) / 2.5)
    h[m] = H; return h

# ---- the tracks ----
def tracks():
    """every track of the yard, each a line of points about 7 m apart: the five that come up the cut, the ladder, and those off it, south to north"""
    def even(p, step=7.0):
        p = np.asarray(p, float); s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))]); t = np.linspace(0, s[-1], max(2, int(round(s[-1] / step)) + 1))
        return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], 1)
    def over(x0, x1, z0, z1):                                             # from one straight run to the next, eased
        u = np.linspace(0, 1, 25); e = u * u * (3 - 2 * u); return [(x0 + (x1 - x0) * e_, z0 + (z1 - z0) * u_) for u_, e_ in zip(u, e)]
    out = []
    # (the ends of the map's tracks in the cut, where it takes them into the tunnel under today's parks)
    for (x0, z0), x1 in (((4169.6, 15430.4), 4164.0), ((4174.2, 15430.3), 4170.5), ((4180.6, 15430.3), 4177.0), ((4181.9, 15430.3), 4183.5), ((4185.2, 15430.2), 4190.0)):
        out.append(even(over(x0, x1, z0, 15335.0) + [(x1, NORTH_END)]))
    out.append(even(LADDER)); k = 5
    while 4164.0 + 6.5 * k < LADDER[-1][0] - 9:                           # off the ladder, 6.5 m apart
        x = 4164.0 + 6.5 * k; z = float(np.interp(x, LADDER[:, 0], LADDER[:, 1])); out.append(even([(x, z), (x, NORTH_END)])); k += 1
    return out

# ---- the parked rows ----
def rows():
    """each row of cars by the middle of the row, end to end: a double row is two, nose to nose"""
    out = []
    for a, b in ROWS2:
        p, q = at([a, b]); u = (q - p) / np.hypot(*(q - p)); n = np.array([-u[1], u[0]]) * 3.0
        out += [(p + n, q + n), (p - n, q - n)]
    return out + [tuple(at([a, b])) for a, b in ROWS1]

# ---- the streets ----
# (name, class, width or None for the class's own, bridge, one way, points). They take the place of today's: its double-decked Randolph Street and Wacker
# Drive on the decks over the old yard, the curve of 1986 by which Lake Shore Drive now leaves the line it had, and Monroe Street's own piece over the cut.
VIADUCT = ((4139.0, 15020.3), (4608.0, 15017.0))
STREETS = [
    ('East Randolph Street', 'secondary', 17.0, False, False, [(4069.9, 15020.7), (4084.0, 15020.7), (4110.0, 15020.5), VIADUCT[0]]),
    ('East Randolph Street', 'secondary', 17.0, True, False, [VIADUCT[0], (4260.0, 15019.4), (4374.0, 15018.6), (4490.0, 15017.8), VIADUCT[1]]),
    ('East Randolph Street', 'secondary', 17.0, False, False, [VIADUCT[1], (4626.5, 15017.0), (4637.5, 15017.0)]),
    ('Lake Shore Drive', 'trunk', None, False, True, [(4626.5, 15017.0), (4626.5, 15110.0), (4626.5, 15200.0), (4628.0, 15290.0), (4632.0, 15355.0), (4637.4, 15410.0)]),
    ('Lake Shore Drive', 'trunk', None, False, True, [(4659.1, 15409.5), (4651.0, 15355.0), (4642.0, 15290.0), (4638.0, 15220.0), (4637.5, 15110.0), (4637.5, 15017.0)]),
    ('East Monroe Drive', 'secondary', None, False, False, [(4087.5, 15418.8), (4110.0, 15418.5), (4139.0, 15418.1)]),
    ('East Monroe Drive', 'secondary', None, True, False, [(4139.0, 15418.1), (4180.0, 15417.2), (4220.0, 15416.4), (4263.0, 15415.5)]),
    ('East Monroe Drive', 'secondary', None, False, False, [(4263.0, 15415.5), (4294.1, 15415.3)]),
]
WAYS_OUT = [143928401, 1184551788, 294840197, 435562941, 1214762439,      # Randolph Street's two roadways from Michigan Avenue to the decks
            230775775, 230775778,                                         # Upper Wacker Drive's from Michigan Avenue
            407991200, 1434424823, 1434424825, 56176597]                  # Monroe Street from Michigan Avenue over the cut
WAYS_KEPT = [435657109]                                                   # Lake Shore Drive's northbound roadway up to Monroe Street

# ---- the outlines ----
YARD = [(WALL_X + 2, 15010), (4488, 15010)] + [tuple(p) for p in LOT_WEST[::-1]] + [(4262, 15409), (WALL_X + 2, 15409)]
YARD_NORTH = [(4113, 14993), (4113, 14552)] + [(x, z) for x, z in _RIVER[1:]] + [(5092, 15066), (4652, 15066), (4652, 14998), (4606, 14998), (4488, 15010), (WALL_X + 2, 15010), (WALL_X + 2, 14993)]
LOT = [tuple(p) for p in LOT_WEST] + [(4594, 15033)] + [tuple(p) for p in LOT_EAST[1:]] + [(4335, 15369), (4300, 15403)]
LAWNS = {'Michigan Avenue': [(4082, 15034), (WALL_X + 2, 15034), (WALL_X + 2, 15409), (4082, 15409)],
         'Monroe Street': [(4335, 15371), (4588, 15370), (4588, 15405), (4302, 15405)],
         'west of the Drive': [(4597, 15036), (4613, 15036), (4613, 15290), (4619, 15355), (4624, 15403), (4590, 15403)] + [(p[0] + 2, p[1]) for p in LOT_EAST[1:][::-1]],
         'east of the Drive': [(4652, 15036), (4700, 15052), (4707, 15128), (4703, 15278), (4693, 15346), (4684, 15403), (4668, 15403), (4662, 15355), (4654, 15290), (4652, 15220)]}

if __name__ == '__main__':
    m = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
    assert abs(m['lat0'] - LAT0) < 1e-9 and abs(m['lon0'] - LON0) < 1e-9 and abs(m['RN'] - RN) < 0.01 and abs(m['RM'] - RM) < 0.01, 'the world is laid about another point'
    t = tracks(); L = sum(float(np.hypot(*np.diff(p, axis=0).T).sum()) for p in t); print('%d tracks, %.1f km; the ladder from (%.0f, %.0f) to (%.0f, %.0f)' % (len(t), L / 1000, *LADDER[0], *LADDER[-1]))
    r = rows(); print('%d rows of cars, %.0f m; the longest %.0f m' % (len(r), sum(np.hypot(*(b - a)) for a, b in r), max(np.hypot(*(b - a)) for a, b in r)))
    # (every track clear of every other but where it leaves it, and of the lot)
    from itertools import combinations
    w = 1e9
    for a, b in combinations(range(len(t)), 2):
        p, q = t[a], t[b]; d = np.hypot(p[:, None, 0] - q[None, :, 0], p[:, None, 1] - q[None, :, 1]); s = min(float(_off(q, p[:1, 0], p[:1, 1])[0]), float(_off(p, q[:1, 0], q[:1, 1])[0]))
        if s > 1.5 and d.min() < w: w = d.min(); at_ = (a, b)
    print('nearest two tracks that do not join: %.1f m %s' % (w, at_))
    X, Z = np.meshgrid(np.arange(4100, 4760, 60.0), np.arange(14975, 15500, 35.0)); la = LAT0 + np.degrees(-Z / RM); lo = LON0 + np.degrees(X / (RN * _CL)); h = surface(la, lo)
    print('        ' + ' '.join('%6.0f' % v for v in X[0]))
    for zz, rr in zip(Z[:, 0], h): print('%7.0f ' % zz + ' '.join('  -   ' if v != v else '%6.1f' % v for v in rr))
