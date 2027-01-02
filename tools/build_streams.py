#!/usr/bin/env python3
"""The streams and rivers along the line north of Howard Street that are too narrow for the map to have an outline of them (2 January 2027; the project owner: "i'm more interested in what we've missed along our
tracks"; "Let's add the suggested water"): data/streams_1950.json -> src/gen/streams.cpp.

  python3 tools/build_streams.py           the table for the simulator, from the data file
  python3 tools/build_streams.py bridges   the streams of the data file led through the middle of the street bridges over them (trace does that too)
  python3 tools/build_streams.py trace [NAME ...]  (those of these names alone, the others as they are)
                                           their courses, widths and levels over again, into the data file (needs what `fetch` brings, and the ground: src/gen/route_howard_dempster.cpp, build/hills/shore_land.npz)
  python3 tools/build_streams.py fetch     the survey's lines and heights into build/streams (10 minutes at most, 60 MB, not committed)

The courses are the U.S. Geological Survey's (National Hydrography Dataset, public domain). Every one was laid over the survey's own maps of 1953 to 1960 and runs as those have it. The widths are read off the air
photographs of 1946 and 1956 where the water can be seen, and go evenly from one such place to the next (WIDTHS): ESTIMATED. The level of the water is the lowest ground the survey has across the channel (cells of 5 m),
never rising downstream, and a quarter of a metre under the ground as the simulator has it; where either has a hole that a later time has dug, it is passed over (HOLE)."""
import json, math, os, re, subprocess, sys, collections, heapq
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D = os.path.join(ROOT, 'build/streams/'); DATA = os.path.join(ROOT, 'data/streams_1950.json')
NHD = 'https://hydro.nationalmap.gov/arcgis/rest/services/nhd/MapServer/6/query?'; DEM = 'https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage?'
LAKE = 175.53                                                   # the lake's surface and that of every water that stands with it (src/world.cpp: LAKE_SURFACE + 0.08)
HOLE = 2.0                                                      # m: what lies so much lower than the stream does for 600 m to either side is no bed of it
# the squares of heights: x0, x1, z0, z1 in the world's metres
BOXES = {'pike': (-16500, -11800, -72400, -65000), 'kell': (-16300, -10250, -50400, -47900), 'bull': (-16300, -10600, -46700, -42900), 'barn': (-15600, -11350, -57800, -55700), 'pett': (-15200, -13300, -32500, -29300), 'skok1': (-17000, -14400, -33200, -27000),
         'skok2': (-16400, -12500, -27000, -21000), 'nb1': (-18000, -14500, -27500, -21500), 'nb2': (-16500, -11500, -21500, -15000), 'nb3': (-12500, -7600, -15000, -9000), 'nb4': (-10400, -7600, -9100, -400), 'wils': (-21800, -19300, -105500, -104100), 'oak': (-21500, -15000, -101000, -94500), 'wauk': (-15000, -12400, -39300, -36200), 'kinn': (-24300, -21100, -109200, -105000)}
# what is fetched: a name's lines, or all of a square's (for the branches that have no name)
NAMES = ['Pike River', 'Kellogg Creek', 'Skokie River', 'Pettibone Creek', 'Bull Creek', 'Dead River', 'Barnes Creek', 'North Branch Chicago River', 'Oak Creek']
SQUARES = {'bull': (-16600, -12300, -46200, -43200), 'lake': (-16200, -15200, -28400, -27200), 'pike': (-13700, -11900, -71700, -70000), 'wils': (-22000, -19200, -105600, -104000), 'wauk': (-15000, -12400, -39300, -36200), 'kinn': (-24300, -21100, -109200, -105000)}
# name on the board; the lines: a name's, or from the one that begins at each of these places on; how wide, metres, at so many metres from its head
STREAMS = [
    ('Pike River', ['Pike River'], [(0, 5), (14000, 6), (20000, 7)]),
    ('', [('pike', (-12782, -71975), (-12431, -70390))], [(0, 1.6), (2500, 2.4)]),                  # a branch of it that runs all year, under our culvert at 66.63 mi
    ('Kellogg Creek', ['Kellogg Creek'], [(0, 1.6), (4500, 2.2), (6500, 3), (11000, 4)]),
    ('Bull Creek', ['Bull Creek', 'Dead River'], [(0, 1.8), (3500, 2.5), (6000, 3.5), (8200, 5), (8400, 12), (11000, 14)]),
    ('Bull Creek', [('bull', (-15224, -45025), (-13160, -45314))], [(0, 1.4), (2500, 2), (4500, 2.5)]),      # its south branch, by Beach
    ('Barnes Creek', ['Barnes Creek'], [(0, 1.4), (2500, 1.8), (4000, 3), (6000, 4)]),
    ('Pettibone Creek', ['Pettibone Creek'], [(0, 1.6), (1500, 2.2), (3500, 3.5), (4700, 5)]),
    ('Skokie River', ['Skokie River'], [(0, 2.4), (3000, 3.2), (6000, 4), (12000, 5.5), (20000, 7)]),
    ('', [('lake', (-15578, -27884), (-15688, -27682))], [(0, 2), (200, 2)]),                        # out of the lake by the track at 38.7 mi
    ('North Branch Chicago River', ['North Branch Chicago River'], [(0, 4), (8000, 5), (16000, 6), (30000, 8)]),
    ('Waukegan River', [('wauk', (-14771, -39141), (-12096, -37961))], [(0, 2), (1500, 3), (3500, 4), (7000, 6)]),
    ('Waukegan River', [('wauk', (-14050, -36533), (-13394, -37455))], [(0, 1.8), (1300, 2.5)]),     # its south branch
    ('Oak Creek', ['Oak Creek'], [(0, 3), (6000, 5), (15000, 7)]),
    ('', [[(-14800, -40852), (-14785, -40825), (-14690, -40645), (-14683, -40588), (-14683, -40570)]], [(0, 2), (400, 2)]),      # a ditch into the marsh at Waukegan (photograph of 1946)
    ('Wilson Park Creek', [('wils', (-18497, -103720), (-23016, -106917)), ('kinn', (-23016, -106917), (-23103, -107867))], [(0, 2.5), (4000, 3.5), (8000, 5)]),
    ('Kinnickinnic River', [('kinn', (-24337, -108579), (-20130, -108361))], [(0, 4), (1800, 6), (4500, 9)]),      # above the piece that the scene has (28 m wide, as all that the map has as a line): about 6 m at Jackson Park and 9 by 27th Street on the photograph of 1951
]

# where one ran otherwise about 1950 than it does now: from the first of these places to the last it takes this way
THEN = {'Skokie River': [[(-9961, -14741), (-9620, -14350), (-9622, -13560), (-9500, -13460), (-9380, -13350), (-9265, -13250), (-9205, -13180), (-9200, -13090)]],      # its ditch where the Botanic Garden's lakes are since about 1970 (photograph of 1938, map of 1953)
        'Oak Creek': [[(-18299, -95611), (-18279, -95638), (-18262, -95652.1), (-18241.3, -95659.7), (-18221, -95667.1), (-18209, -95680), (-18196, -95702)]],      # square through the middle of our bridge (on the photograph of 1951 it runs 21 degrees from that, through a longer opening than ours)
        'Kinnickinnic River': [[(-21670.9, -108601.6), (-21651.3, -108613.8), (-21640, -108615.8), (-21628.9, -108613.9), (-21619.5, -108610.5), (-21611.8, -108606), (-21599.8, -108592), (-21592.8, -108585.3), (-21584.4, -108580.5), (-21573.6, -108578), (-21558.6, -108576.8)]]}      # as the scene's own piece of it lies, where it goes over into that
# and where one lies in a pipe from the middle of one bank to the middle of another, under all that is between them
PIPED = {'Pettibone Creek': [((-14388, -29554), (-14299, -29616))]}      # from under our track to under Sheridan Road, beneath four tracks of the Chicago & North Western's (photograph of 1946: nothing open between them)
# the last of a course, by the maps of 1953 to 1960, where the survey's line stops short of the lake or runs on along its edge: from the first of these places on it goes this way (and is so wide), into the lake
MOUTHS = {'Pike River': [(-12349, -66412, 22), (-12322, -66350, 26), (-12311, -66290, 24), (-12281, -66210, 26), (-12247, -66150, 27), (-12235, -66090, 25), (-12238, -66030, 24), (-12275, -65968, 28), (-12343, -65910, 34), (-12380, -65850, 36), (-12386, -65790, 36), (-12372, -65735, 36), (-12308, -65690, 36),
                         (-12270, -65640, 36), (-12262, -65590, 36), (-12273, -65530, 36), (-12288, -65470, 36), (-12279, -65430, 34), (-12248, -65388, 28), (-12205, -65355, 34), (-12172, -65310, 30), (-12143, -65280, 26), (-12112, -65262, 18), (-12052, -65277, 12)],
          'Kellogg Creek': [(-10440, -49389, 4), (-10320, -49384, 4), (-10260, -49382, 4)], 'Bull Creek': [(-10815, -43180, 14), (-10740, -43183, 14), (-10704, -43184, 12)], 'Barnes Creek': [(-11475, -55924, 4), (-11410, -55910, 4)],
          'Oak Creek': [(-14160, -98606, 9), (-14110, -98580, 16), (-14050, -98540, 24), (-14003, -98510, 26)], 'Pettibone Creek': [(-13446, -32174, 8), (-13395, -32160, 14), (-13326, -32129, 18)], 'Waukegan River': [(-12640, -37358, 6), (-12618, -37330, 7)]}
# wider than its length says, from one place to another; and the last place of one that goes on in a piece of the scene's own, with that one's level
WIDER, LAST = {'Pike River': [((-12440, -66990), (-12349, -66412), 22)], 'Kinnickinnic River': [((-21600, -108592), (-21558.6, -108576.8), 28)]}, {'Kinnickinnic River': (-21558.6, -108576.8, 183.6)}


def frame():
    m = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(m['lat0']))
    return m, (lambda z: m['lat0'] - math.degrees(z / m['RM'])), (lambda x: m['lon0'] + math.degrees(x / (m['RN'] * cl))), (lambda l: np.column_stack([np.radians(np.array([q[0] for q in l]) - m['lon0']) * m['RN'] * cl, -np.radians(np.array([q[1] for q in l]) - m['lat0']) * m['RM']]))


def fetch():
    import urllib.parse
    from concurrent.futures import ThreadPoolExecutor
    os.makedirs(D, exist_ok=True); m, lat, lon, _ = frame(); box = lambda b: '%.5f,%.5f,%.5f,%.5f' % (lon(b[0]), lat(b[3]), lon(b[1]), lat(b[2]))
    def lines(a):
        f, where, b = a; out = []
        while True:
            q = urllib.parse.urlencode(dict(where=where, geometry=box(b), geometryType='esriGeometryEnvelope', inSR=4326, spatialRel='esriSpatialRelIntersects', outFields='GNIS_NAME,FCODE', outSR=4326, geometryPrecision=6, f='geojson', resultOffset=len(out), resultRecordCount=1000))
            got = json.loads(subprocess.run(['curl', '-sSf', '-m', '60', '--retry', '3', NHD + q], capture_output=True, text=True, check=True).stdout)['features']; out += got
            if len(got) < 1000: break
        json.dump(out, open(D + f + '.json', 'w')); return f, len(out)
    def heights(n):
        x0, x1, z0, z1 = BOXES[n]; u = DEM + 'bbox=%.7f,%.7f,%.7f,%.7f&bboxSR=4326&imageSR=4326&size=%d,%d&adjustAspectRatio=false&format=tiff&pixelType=F32&interpolation=RSP_BilinearInterpolation&f=image' % (lon(x0), lat(z1), lon(x1), lat(z0), (x1 - x0) / 5, (z1 - z0) / 5)
        if not os.path.exists(D + n + '.tif'): subprocess.run(['curl', '-sSf', '-m', '300', '--retry', '4', '-o', D + n + '.tif', u], check=True)
        return n, os.path.getsize(D + n + '.tif')
    with ThreadPoolExecutor(4) as e:
        for r in e.map(lines, [(n.replace(' ', '_'), "GNIS_NAME='%s'" % n, (-20500, -6000, -104000, 100)) for n in NAMES] + [('all_' + k, '1=1', b) for k, b in SQUARES.items()]): print(*r)
        for r in e.map(heights, BOXES): print(*r)


length = lambda p: np.hypot(*np.diff(p, axis=0).T).sum()


def network(f):
    """the survey's pieces, each running downstream, joined where one ends and another begins: the places they meet at, and the pieces as (from, to, points)"""
    _, _, _, world = frame(); N, E = [], []
    def node(q):
        for i, c in enumerate(N):
            if np.hypot(*(c - q)) < 3: return i
        N.append(q); return len(N) - 1
    for a in json.load(open(D + f + '.json')):
        g = a['geometry']
        for l in ([g['coordinates']] if g['type'] == 'LineString' else g['coordinates']):
            p = world(l)
            if length(p) > 1: E.append((node(p[0]), node(p[-1]), p))
    return np.array(N), E


def down(f, a=None, b=None):
    """one way down through those pieces: from the head that lies farthest from where the water leaves, or from near a to near b"""
    N, E = network(f); up = collections.defaultdict(list)
    for k, (i, j, p) in enumerate(E): up[j].append(k)
    at = lambda q: int(np.hypot(*(N - np.array(q)).T).argmin()); starts = {e[0] for e in E}
    dist = {at(b): 0.0} if b else {q: 0.0 for q in {e[1] for e in E} - starts}; via = {}; h = [(0.0, q) for q in dist]
    while h:
        d, q = heapq.heappop(h)
        if d > dist.get(q, 1e18): continue
        for k in up[q]:
            w = d + length(E[k][2])
            if w < dist.get(E[k][0], 1e18): dist[E[k][0]] = w; via[E[k][0]] = k; heapq.heappush(h, (w, E[k][0]))
    here = min(via, key=lambda q: np.hypot(*(N[q] - np.array(a)))) if a else max(via, key=lambda q: dist[q]); out = []
    while here in via: out.append(E[via[here]][2]); here = E[via[here]][1]
    return np.vstack(out)


def even(p, st=5.0):
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; q = np.linspace(0, s[-1], max(2, int(s[-1] / st) + 1)); return np.column_stack([np.interp(q, s, p[:, 0]), np.interp(q, s, p[:, 1])]), q


def falling(y):
    """the nearest line to y that never rises"""
    v, w = [], []
    for a in -np.asarray(y):
        v.append(a); w.append(1)
        while len(v) > 1 and v[-2] > v[-1]: m = (v[-2] * w[-2] + v[-1] * w[-1]) / (w[-2] + w[-1]); w[-2] += w[-1]; v[-2] = m; v.pop(); w.pop()
    return -np.repeat(v, w)


def thin(p, tol=0.55, rise=0.25, far=30.0):
    """as few points as keep it within tol in plan and rise in height, none farther than far from the next"""
    keep = np.zeros(len(p), bool); keep[[0, -1]] = True; st = [(0, len(p) - 1)]
    while st:
        a, b = st.pop()
        if b - a < 2: continue
        q, d = p[a + 1:b], p[b, :2] - p[a, :2]; l = np.hypot(*d); e = np.abs((q[:, 0] - p[a, 0]) * d[1] - (q[:, 1] - p[a, 1]) * d[0]) / l if l > 1e-6 else np.hypot(*(q[:, :2] - p[a, :2]).T)
        h = np.abs(q[:, 2] - (p[a, 2] + (p[b, 2] - p[a, 2]) * np.arange(1, b - a) / (b - a))); k = int(np.argmax(e / tol + h / rise))
        if e[k] > tol or h[k] > rise: pass
        elif l > far: k = (b - a) // 2 - 1
        else: continue
        keep[a + 1 + k] = True; st += [(a, a + 1 + k), (a + 1 + k, b)]
    return p[keep]


class Ground:
    """the ground as the simulator has it (the main line's wide grid, and the table of the land beyond), and the survey's in cells of 5 m"""
    def __init__(s):
        import shore_land; from PIL import Image
        s.g, s.x0, s.z0, s.line = shore_land.grid()[:4]; n = np.load(os.path.join(ROOT, 'build/hills/shore_land.npz')); s.land, s.dry, s.past = n['g'], n['dry'], n['past']; s.lx, s.lz = float(n['x0']) + int(n['i0']) * 25, float(n['z0']) + int(n['j0']) * 25
        s.dem = {k: np.asarray(Image.open(D + k + '.tif')).astype(np.float32) for k in BOXES}
    def corner(s, i, j):
        ok = (i >= 0) & (j >= 0) & (i < s.g.shape[1]) & (j < s.g.shape[0]); h = np.where(ok, s.g[np.clip(j, 0, s.g.shape[0] - 1), np.clip(i, 0, s.g.shape[1] - 1)], np.nan)
        a, b = np.round((s.x0 + i * 25 - s.lx) / 25).astype(int), np.round((s.z0 + j * 25 - s.lz) / 25).astype(int); k = (a >= 0) & (b >= 0) & (a < s.land.shape[1]) & (b < s.land.shape[0])
        return np.where(np.isnan(h), np.where(k, s.land[np.clip(b, 0, s.land.shape[0] - 1), np.clip(a, 0, s.land.shape[1] - 1)], np.nan), h)
    def drawn(s, p):
        fx, fz = (p[:, 0] - s.x0) / 25, (p[:, 1] - s.z0) / 25; i, j = np.floor(fx).astype(int), np.floor(fz).astype(int); u, v = fx - i, fz - j; a, b, d, e = s.corner(i, j), s.corner(i + 1, j), s.corner(i, j + 1), s.corner(i + 1, j + 1)
        return np.where(u >= v, a + (b - a) * u + (e - b) * v, a + (d - a) * v + (e - d) * u)
    def survey(s, p):
        o = np.full(len(p), np.nan)
        for n, (x0, x1, z0, z1) in BOXES.items():
            a = s.dem[n]; c, r = (p[:, 0] - x0) / 5 - .5, (p[:, 1] - z0) / 5 - .5; k = (c >= 0) & (r >= 0) & (c < a.shape[1] - 1) & (r < a.shape[0] - 1) & np.isnan(o)
            if k.any(): ci, ri = c[k].astype(int), r[k].astype(int); u, v = c[k] - ci, r[k] - ri; o[k] = a[ri, ci] * (1 - u) * (1 - v) + a[ri, ci + 1] * u * (1 - v) + a[ri + 1, ci] * (1 - u) * v + a[ri + 1, ci + 1] * u * v
        return o
    def on_land(s, p):
        i, j = np.round((p[:, 0] - s.lx) / 25).astype(int), np.round((p[:, 1] - s.lz) / 25).astype(int); ok = (i >= 0) & (j >= 0) & (i < s.dry.shape[1]) & (j < s.dry.shape[0]); i, j = np.clip(i, 0, s.dry.shape[1] - 1), np.clip(j, 0, s.dry.shape[0] - 1)
        return ok & s.dry[j, i] & (s.past[j, i] <= 0) & (p[:, 1] < -200)


def outlines():
    """the waters the main line's scene has outlines of (not the strips 28 m wide that it lays along a river's middle line: tools/build_scene.py), each with its level as src/world.cpp takes it (water_setup)"""
    import shore_land; t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); nums = lambda n: np.array([float(q) for q in re.findall(r'-?\d+\.?\d*', re.search(n + r'\[\] = \{(.*?)\};', t, re.S).group(1))])
    pts = nums(r'float apts'); pts = pts[:len(pts) // 2 * 2].reshape(-1, 2); g, x0, z0 = shore_land.grid()[:3]; out = []
    for f, n, kind in re.findall(r'\{(\d+), ?(\d+), ?(\d+),', re.search(r'SceneArea areas\[\] = \{(.*?)\};', t, re.S).group(1)):
        p = pts[int(f):int(f) + int(n)]
        if int(kind) != 2 or p[:, 1].max() > -200: continue
        if len(p) % 2 == 0 and np.median(np.abs(np.hypot(*(p - p[::-1]).T) - 28)) < 0.6: continue      # (the pieces share their corners at a bend, where they are wider)
        i, j = np.meshgrid(np.arange(int((p[:, 0].min() - x0) / 25), int((p[:, 0].max() - x0) / 25) + 2), np.arange(int((p[:, 1].min() - z0) / 25), int((p[:, 1].max() - z0) / 25) + 2)); q = np.column_stack([x0 + i.ravel() * 25, z0 + j.ravel() * 25]); h = g[np.clip(j.ravel(), 0, g.shape[0] - 1), np.clip(i.ravel(), 0, g.shape[1] - 1)][inside(p, q)]; h = np.sort(h[~np.isnan(h)])
        y = h[(len(h) - 1) // 10] if len(h) >= 10 else h[0] if len(h) else np.nan; out.append((p, LAKE if np.isnan(y) or y < 175.2 + 2.5 else float(y)))
    return out


def inside(p, q):
    o = np.zeros(len(q), bool)
    for (xa, za), (xb, zb) in zip(p, np.roll(p, -1, 0)):
        if za != zb: o ^= ((za > q[:, 1]) != (zb > q[:, 1])) & (q[:, 0] < xa + (q[:, 1] - za) * (xb - xa) / (zb - za))
    return o


def trace(only=None):
    from scipy.ndimage import minimum_filter1d, gaussian_filter1d, median_filter
    sys.path.insert(0, os.path.join(ROOT, 'tools')); G = Ground(); data = json.load(open(DATA)); gone = [np.array(r['ring'], float) for r in data['not_in_1950']]; W = [w for w in outlines() if not any(len(r) == len(w[0]) and np.abs(r - w[0]).max() < 1 for r in gone)]; W += [(np.array(p['ring'], float), None) for p in data['ponds']]; out = []
    def across(q, w): t = np.gradient(q, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]; r = np.column_stack([-t[:, 1], t[:, 0]]); return [q + r * k for k in np.linspace(-w, w, 7)]
    def whole(y): y = np.where(np.isnan(y), np.interp(np.arange(len(y)), np.nonzero(~np.isnan(y))[0], y[~np.isnan(y)]), y); m = median_filter(y, 241, mode='nearest'); return np.where(y < m - HOLE, np.nan, y)
    fill = lambda y: np.interp(np.arange(len(y)), np.nonzero(~np.isnan(y))[0], y[~np.isnan(y)])
    for name, parts, wide in STREAMS:
        if only and name not in only: continue
        p = np.vstack([down(q.replace(' ', '_')) if isinstance(q, str) else np.array(q, float) if isinstance(q, list) else down('all_' + q[0], q[1], q[2]) for q in parts])
        for old in THEN.get(name, []): old = np.array(old, float); i, j = (int(np.hypot(*(p - q).T).argmin()) for q in (old[0], old[-1])); p = np.vstack([p[:i], old, p[j + 1:]])
        mouth, at = None, lambda x, z: int(np.hypot(p[:, 0] - x, p[:, 1] - z).argmin())
        if name in LAST: p = np.vstack([p[:at(*LAST[name][:2])], np.array(LAST[name][:2], float)])
        if (m := np.array(MOUTHS.get(name, np.zeros((0, 3))), float)).size and np.hypot(*(p[at(*m[0, :2])] - m[0, :2])) < 60: p = np.vstack([p[:at(*m[0, :2])], m[:, :2]]); mouth = m
        p, s = even(p); ends = p[[0, -1]].copy(); p = gaussian_filter1d(p, 1.8, axis=0, mode='nearest'); p[[0, -1]] = ends; ok = np.nonzero(G.on_land(p))[0]
        if not len(ok): print('%s: none of it on the land' % name); continue
        e = len(p) if mouth is not None else ok[-1] + 1; p, s = p[ok[0]:e], s[ok[0]:e]; w = np.interp(s, *np.array(wide, float).T)
        for a, b, v in WIDER.get(name, []): a, b = at(*a), at(*b); d = np.arange(len(p)); w = np.maximum(w, v - (v - w) * np.clip(np.maximum(a - d, d - b) / 20, 0, 1))
        if mouth is not None: k = [at(*q[:2]) for q in mouth]; d = np.arange(k[0], len(p)); w[k[0]:] = np.interp(d, k, mouth[:, 2]); w[:k[0]] = np.maximum(w[:k[0]], mouth[0, 2] - (k[0] - np.arange(k[0])) * 0.1)
        dug = fill(whole(np.nanmin([G.survey(a) for a in across(p, 5.0)], axis=0) if not np.isnan(G.survey(p)).all() else np.nanmin([G.drawn(a) for a in across(p, 2.0)], axis=0))); land = whole(np.nanmin([G.drawn(a) for a in across(p, 2.0)], axis=0))
        y = falling(minimum_filter1d(dug, 5)) - 0.15; y = np.maximum(np.minimum.accumulate(np.where(np.isnan(land), y, np.minimum(y, land - 0.25))), LAKE); y = np.minimum.accumulate(gaussian_filter1d(y, 3)); held = np.full(len(p), -1)
        if mouth is not None: k = max(0, at(*mouth[0, :2]) - 40); y[k:] = np.minimum.accumulate(np.minimum(y[k:], np.linspace(y[k], LAKE, len(p) - k)))      # (down to the lake: in a ravine the survey's heights there are of the banks)
        for k, (r, _) in enumerate(W):
            near = (p >= r.min(0) - 1).all(1) & (p <= r.max(0) + 1).all(1) & (held < 0)
            if near.any(): i = np.nonzero(near)[0]; held[i[inside(r, p[i])]] = k
        if mouth is not None: held[at(*mouth[0, :2]):] = -1      # (the scene's outlines of the Pike River there are pieces of it)
        for old in PIPED.get(name, []): i, j = (int(np.hypot(*(p - np.array(q, float)).T).argmin()) for q in old); held[i + 1:j] = -2
        a = 0
        while a < len(p):                                       # the parts that no such outline holds, each some way into the water it comes from or runs into, and at that one's level there
            if held[a] != -1: a += 1; continue
            b = a
            while b < len(p) and held[b] == -1: b += 1
            if (b - a) * 5 > (600 if a and b < len(p) and min(held[a - 1], held[b]) >= 0 else 60):      # (a shorter one between two outlines is the two maps' difference)
                u, v = max(0, a - 2 * (held[a - 1] >= 0 if a else 0)), min(len(p), b + 2 * (held[b] >= 0 if b < len(p) else 0)); q = np.column_stack([p[u:v], y[u:v], w[u:v]]); d = np.arange(v - u) * 5.0
                for end, k in ((0, held[a - 1] if a else -1), (1, held[b] if b < len(p) else -1)):
                    if k >= 0 and W[k][1] is not None: e = d if not end else d[::-1]; q[:, 2] += (W[k][1] - q[-1 if end else 0, 2]) * np.clip(1 - e / 150, 0, 1)
                if name in LAST and b == len(p): q[:, 2] += (LAST[name][2] - q[-1, 2]) * np.clip(1 - d[::-1] / 150, 0, 1)
                q[:, 2] = np.minimum.accumulate(q[:, 2]); t = thin(q); out.append({'name': name, 'pts': [[round(float(r[0]), 1), round(float(r[1]), 1), round(float(r[2]), 2), round(float(r[3]), 1)] for r in t]})
                print('%-36s %5.1f km, %4d points, (%.0f, %.0f) to (%.0f, %.0f), %.1f to %.1f m; under the ground as drawn by %.1f m, at most %.1f' % (name or '(a branch)', (v - u) * 5 / 1000, len(t), *t[0][:2], *t[-1][:2], t[0][2], t[-1][2], np.nanmedian(G.drawn(p[a:b]) - y[a:b]), np.nanmax(G.drawn(p[a:b]) - y[a:b])))
            a = b
    through_bridges(out); data['streams'] = ([o for o in data['streams'] if o['name'] not in only] if only else []) + out; write(data); print(len(out), 'parts,', sum(len(o['pts']) for o in out), 'points')


def street_bridges():
    """the street bridges of the main line's scene: each one's middle line and width"""
    t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); q = np.array([float(v) for v in re.findall(r'-?\d+\.?\d*', re.search(r'float rpts\[\] = \{(.*?)\};', t, re.S).group(1))]); q = q[:len(q) // 2 * 2].reshape(-1, 2)
    rows = [[v.strip().rstrip('f') for v in r.split(',')] for r in re.findall(r'\{([^{}]*)\}', re.search(r'SceneRoad roads\[\] = \{(.*?)\n?\};', t, re.S).group(1))]
    return [(q[int(r[0]):int(r[0]) + int(r[1])], float(r[2])) for r in rows if r[3] == '3' and int(r[4]) & 1]


ROOM, REACH, CLEAR = 3.0, 60.0, 11.0      # m: as much as is wanted between a stream's water and its bridge's abutments; from how far off it is led to the bridge's middle; how far past the deck it runs square to the road
def through_bridges(streams):
    """A bridge in the scene is a deck between two abutments square across its road, with the road's bank behind them; the survey's line of a stream crosses some of them aslant or beside the middle, and then runs into an abutment and that bank
    (2 January 2027; the project owner: "at berryville the river runs under our tracks but the bridge next to it has land where the river should be"). Such a one goes through the middle of its bridge, square to the road."""
    def crossing(q, p):
        for i in range(len(q) - 1):
            for j in range(len(p) - 1):
                d, e, c = q[i + 1, :2] - q[i, :2], p[j + 1] - p[j], p[j] - q[i, :2]; n = d[0] * e[1] - d[1] * e[0]
                if abs(n) > 1e-9 and 0 <= (u := (c[0] * e[1] - c[1] * e[0]) / n) <= 1 and 0 <= (v := (c[0] * d[1] - c[1] * d[0]) / n) <= 1: return i + u, j + v, abs(n) / np.hypot(*d) / np.hypot(*e)
    for o in streams:
        for p, w in street_bridges():
            q = np.array(o['pts'], float)
            if (p.max(0) < q[:, :2].min(0)).any() or (p.min(0) > q[:, :2].max(0)).any() or not (hit := crossing(q, p)): continue
            s = np.r_[0, np.cumsum(np.hypot(*np.diff(q[:, :2], axis=0).T))]; r = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; at, by, sine = np.interp(hit[0], range(len(s)), s), np.interp(hit[1], range(len(r)), r), hit[2]
            room = min(by, r[-1] - by) - (np.interp(at, s, q[:, 3]) / 2 + (w / 2 + 1) * math.sqrt(max(0, 1 - sine * sine))) / max(sine, 0.2)
            if room >= ROOM: continue
            on = lambda v: np.array([np.interp(v, s, q[:, k]) for k in range(4)]); mid = np.array([np.interp(r[-1] / 2, r, p[:, k]) for k in (0, 1)]); a, b = max(s[0], at - REACH), min(s[-1], at + REACH); way = lambda v: (lambda d: d / np.hypot(*d))(on(min(v + 4, s[-1]))[:2] - on(max(v - 4, 0))[:2])
            e = p[-1] - p[0]; n = np.array([-e[1], e[0]]) / np.hypot(*e); n *= np.sign(n @ (on(b)[:2] - on(a)[:2])); h = w / 2 + CLEAR
            def curve(f, tf, g, tg): l = np.hypot(*(g - f)); t = np.linspace(0, 1, max(3, int(l / 3)))[:, None]; return f * (2 * t ** 3 - 3 * t ** 2 + 1) + tf * l * (t ** 3 - 2 * t ** 2 + t) + g * (3 * t ** 2 - 2 * t ** 3) + tg * l * (t ** 3 - t ** 2)
            new = np.vstack([curve(on(a)[:2], way(a), mid - n * h, n), curve(mid + n * h, n, on(b)[:2], way(b))]); d = np.r_[0, np.cumsum(np.hypot(*np.diff(new, axis=0).T))]; new = np.column_stack([new, *(np.interp(a + d / d[-1] * (b - a), s, q[:, k]) for k in (2, 3))])
            full = np.vstack([q[s < a - 0.5], thin(new), q[s > b + 0.5]]); o['pts'] = [[round(float(c[0]), 1), round(float(c[1]), 1), round(float(c[2]), 2), round(float(c[3]), 1)] for c in full]
            print('%s led through the middle of the bridge at (%.0f, %.0f), %.0f m long: it passed %.1f m from there at %.0f degrees, %.1f m short of room' % (o['name'] or '(a branch)', *mid, r[-1], abs(by - r[-1] / 2), math.degrees(math.asin(min(1, sine))), ROOM - room))


def bridges(): d = json.load(open(DATA)); through_bridges(d['streams']); write(d); build()


def write(d):
    """one stream or pond to a line"""
    j = lambda v: json.dumps(v, separators=(',', ':')); o = ['{']
    for k, v in d.items(): o.append(' ' + json.dumps(k) + ': ' + ('[\n  ' + ',\n  '.join(j(q) for q in v) + ']' if isinstance(v, list) and v and not isinstance(v[0], str) else json.dumps(v)) + ',')
    o[-1] = o[-1][:-1]; open(DATA, 'w').write('\n'.join(o + ['}', '']))


def build():
    S = json.load(open(DATA))['streams']; rows, pts = [], []
    for o in S:
        q = np.array(o['pts']); base = q[0, :3].copy(); at = base.copy(); first = len(pts)
        for r in q: d = [int(round((r[0] - at[0]) * 10)), int(round((r[1] - at[1]) * 10)), int(round((r[2] - at[2]) * 100)), int(round(r[3] * 10))]; at += [d[0] / 10, d[1] / 10, d[2] / 100]; pts.append(d)
        rows.append('    {%.1f, %.1f, %.2f, %d, %d},' % (*base, first, len(q)) + ('      // ' + o['name'] if o['name'] else ''))
    assert max(abs(v) for d in pts for v in d) < 32768
    open(os.path.join(ROOT, 'src/gen/streams.cpp'), 'w').write('\n'.join(['// generated by tools/build_streams.py from data/streams_1950.json; do not edit', '#include "../streams.h"', '// (each point from the one before it: x and z in decimetres, the height of the water in centimetres; and the width there in decimetres)',
        'extern const short STREAM_STEPS[][4] = {'] + ['    ' + ','.join('{%d,%d,%d,%d}' % tuple(d) for d in pts[k:k + 12]) + ',' for k in range(0, len(pts), 12)] + ['};', 'extern const StreamLine STREAM_LINES[] = {'] + rows + ['};', 'extern const int NSTREAM_LINES = %d, NSTREAM_STEPS = %d;' % (len(S), len(pts)), '']))
    print(len(S), 'streams,', len(pts), 'points')


if __name__ == '__main__': {'fetch': fetch, 'trace': lambda: trace(sys.argv[2:]), 'bridges': bridges}.get(sys.argv[1] if len(sys.argv) > 1 else '', build)()
