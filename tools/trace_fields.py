"""The fields along the line about 1950, traced from the period air photographs, from Skokie to Milwaukee.

  python3 tools/trace_fields.py trace [stretch ...]    trace stretches (all of them, or the ones named by their first mile) -> build/fields/<stretch>.json
  python3 tools/trace_fields.py                        put the traced stretches together -> data/fields_1950.json and src/gen/fields.cpp
  python3 tools/trace_fields.py check                  the check alone, on what the file holds

The line is taken in stretches (STRETCHES), each from one crossroad to another and each from one photograph; two stretches are parted along the road
they meet at, so no field lies in both. The country is laid out square to the survey's roads, and so are its fields. The photograph is turned square to
them, stretch by stretch, and
  1. what is no field is taken out: the railroads, the roads the photograph shows, water, yards, parks and burial grounds, the ground about buildings,
     and whatever was seen by eye to be something else (data/fields_seen.json: golf courses, prairie, pits, town lots);
  2. woods, orchards and tree-lined creeks are told by their crowns and shadows (dark, and rough both ways: a strip-farmed field is rough one way only);
  3. each block of the rest is cut in two where the photograph changes most from one side to the other for most of the way across, and so on
     (cut), and neighbours are joined again unless a sharp boundary lies between them with the same side the darker all along (joined): bare soil
     is blotchy, and wants a stronger boundary;
  4. the boundaries are drawn as lines, each ONE line with a field on either side (arcs): two fields never have two edges of their own to overlap or gape.
A field's crop cannot be read off a photograph for certain. What can is whether the ground was pale, dark or between on the day: the crops are dealt out
by that, by the season it was taken in, and by place (SHARES), as they were grown in the district: ASSUMED.
"""
import json, math, os, re, sys, warnings
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
warnings.filterwarnings('ignore')
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
REACH = 1000.0
# from, to (miles), the photograph, its season, and the way the parting line lies at each end (degrees from east towards south, as the road there does)
STRETCHES = [
    (18.703, 19.600, 'cook1938', 'autumn'), (19.600, 21.736, 'cook1938', 'autumn'), (21.736, 23.718, 'cook1938', 'autumn'), (23.718, 26.036, 'cook1938', 'autumn'), (26.036, 28.820, 'cook1938', 'autumn'), (28.820, 29.934, 'cook1938', 'autumn'),
    (29.934, 32.730, 'lake1939', 'summer'), (32.730, 34.964, 'lake1946', 'summer'), (34.964, 37.141, 'lake1946', 'summer'), (37.141, 40.114, 'lake1946', 'summer'), (40.114, 42.055, 'lake1946', 'summer'), (42.055, 44.437, 'lake1946', 'summer'), (44.437, 46.933, 'lake1946', 'summer'),
    (46.933, 49.181, 'lake1946', 'summer'), (49.181, 50.933, 'lake1946', 'summer'), (50.933, 53.929, 'lake1946', 'summer'), (53.929, 54.913, 'lake1946', 'summer'),
    (54.913, 56.928, 'XD_2R_24+XD_2R_23', 'summer'), (56.928, 58.440, 'XD_2R_22+XD_2R_23', 'summer'), (58.440, 60.974, 'XD_2R_20+XD_2R_22', 'summer'), (60.974, 62.477, 'XD_2R_18+XD_2R_16', 'summer'), (62.477, 63.998, 'XD_2R_16+XD_1R_33', 'summer'), (63.998, 66.077, 'XD_1R_33+XD_1R_32', 'summer'), (66.077, 68.163, 'XD_1R_31+XD_1R_32', 'summer'),
    (68.163, 70.238, 'XC_1R_29', 'summer'), (70.238, 71.585, 'XC_1R_27', 'summer'), (71.585, 74.200, 'XC_1R_25+XC_1R_26+XC_1R_27', 'summer'), (74.200, 76.566, 'XC_2R_6', 'summer'), (76.566, 78.712, 'XC_2R_4', 'summer'), (78.712, 79.753, 'XC_2R_2', 'summer'),
    (79.753, 81.588, 'mke1951+XC_2R_2', 'spring'), (81.588, 83.511, 'mke1951', 'spring'), (83.511, 85.112, 'mke1951', 'spring'), (85.112, 86.182, 'mke1951', 'spring'), (86.182, 88.193, 'mke1951', 'spring'), (88.193, 88.703, 'mke1951', 'spring')]
# how the road lies on which two stretches meet, off the map: both are cut along the same line there
WAY = {18.703: 87.75, 19.600: 91.25, 21.736: 0.5, 23.718: 0.75, 26.036: 0.88, 28.820: 0.5, 29.934: -0.25, 32.730: 0.38, 34.964: 0.62, 37.141: 0.62, 40.114:
       0, 42.055: 0.45, 44.437: 0.38, 46.933: 0.25, 49.181: 0.12, 50.933: 0.38, 53.929: 0.12, 54.913: 1, 56.928: 1.25, 58.440: 1.38, 60.974: 0.88, 62.477:
       1.25, 63.998: 2.25, 66.077: -0.25, 68.163: -0.5, 70.238: -0.38, 71.585: 17.88, 74.200: 0.4, 76.566: 1.25, 78.712: 0.5, 79.753: 0.88, 81.588: 3.5,
       83.511: 0.75, 85.112: 1.1, 86.182: 0.5, 88.193: 0.62, 88.703: 0.38}
P = 2.0                                                     # metres a pixel of the working raster
CROPS = ['pasture', 'hay', 'oats', 'corn', 'vegetables', 'woods', 'yard']      # src/fields.h: the same order
TH, HALF_OF, STRONG, BLOTCH = 11.0, 0.5, 0.9, 1.1            # grey levels that tell two sides apart; for how much of the way; how strong on the mean; and against the ground's own blotches
# of the ground that was dark and smooth, between, and pale or blotchy: the share of each crop (numbers of CROPS), added up. ASSUMED. In spring what is
# pale is bare soil; in August it is stubble and mown hay, and the corn stands dark; in autumn it is stubble and ripe corn, and the grass is dark.
SHARES = {'spring': [[(0, .42), (1, .80), (3, 1.01)], [(2, .42), (1, .74), (3, .94), (0, 1.01)], [(3, .52), (2, .78), (4, 1.01)]],
          'summer': [[(3, .50), (1, .82), (0, 1.01)], [(3, .36), (1, .62), (0, .86), (4, 1.01)], [(2, .72), (1, .93), (4, 1.01)]],
          'autumn': [[(0, .40), (1, .80), (3, 1.01)], [(3, .34), (1, .60), (2, .80), (0, 1.01)], [(2, .46), (3, .86), (4, 1.01)]]}
MINA = 2600 / P / P; MINW = int(16 / P); BIN = 6

def photo(box, source):
    """the photograph over a box of the world (x0, x1, z0, z1), a metre a pixel, 0 where there is none. Of several (joined by +) the first is laid first, all but
    the 140 m next to its edge, where the frames of 1956 carry their numbers; what it leaves bare is filled from the next, brought to its tones, and so on"""
    if '+' in source:
        parts = [photo(box, p) for p in source.split('+')]; out = np.zeros_like(parts[0]); rest = []
        for a in parts:
            ok = ~nd.binary_opening(a < 4, iterations=4); inner = ok & (nd.distance_transform_edt(ok) > 140); both = inner & (out > 0)
            if both.sum() > 20000: a = np.where(a > 0, np.clip((a - a[both].mean()) * out[both].std() / max(a[both].std(), 1) + out[both].mean(), 1, 255), 0)
            out = np.where((out == 0) & inner, a, out); rest.append((a, ok))
        for a, ok in rest: out = np.where((out == 0) & ok, a, out)
        return out.astype(np.float32)
    import air_photos as A
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(meta['lat0'])); x0, x1, z0, z1 = box; W, H = int(x1 - x0), int(z1 - z0); out = np.zeros((H, W), np.float32)
    if source not in A.SOURCES:                              # a frame of 1956, already in the world's metres (tools/wis_photos.py)
        from PIL import Image
        d = os.path.join(ROOT, 'build/air/wis1956', source); j = json.load(open(d + '.json')); im = nd.gaussian_filter(np.asarray(Image.open(d + '.jpg').convert('L')).astype(np.float32), 0.7)
        for r in range(0, H, 1000):
            X, Z = np.meshgrid(x0 + np.arange(W) + .5, z0 + np.arange(r, min(r + 1000, H)) + .5); out[r:r + 1000] = nd.map_coordinates(im, [(Z - j['z0']) / j['px'] - .5, (X - j['x0']) / j['px'] - .5], order=1, cval=0)
    else:
        for r in range(0, H, 1000):
            X, Z = np.meshgrid(x0 + np.arange(W) + .5, z0 + np.arange(r, min(r + 1000, H)) + .5); gx, gy = A.pixel((meta['lat0'] + np.degrees(-Z / meta['RM'])).ravel(), (meta['lon0'] + np.degrees(X / (meta['RN'] * cl))).ravel())
            I, J = np.floor(gx / A.N).astype(int), np.floor(gy / A.N).astype(int); im = np.zeros(I.size, 'uint8')
            for i, j in set(zip(I[::50].tolist(), J[::50].tolist())) | set(zip(I[-W:].tolist(), J[-W:].tolist())):
                if not os.path.exists(A.path(source, i, -(j + 1))): A.fetch_one(source, i, -(j + 1))
                t = A.tile(source, i, -(j + 1))
                if t is not None: m = (I == i) & (J == j); im[m] = t[np.clip((gy[m] - j * A.N).astype(int), 0, A.N - 1), np.clip((gx[m] - i * A.N).astype(int), 0, A.N - 1)]
            out[r:r + 1000] = im.reshape(-1, W)
    return out
def dens(q, step=2.0):
    o = []
    for a, b in zip(q[:-1], q[1:]): n = max(1, int(np.hypot(*(b - a)) / step)); o.append(a + (b - a) * np.linspace(0, 1, n, endpoint=False)[:, None])
    return np.vstack(o + [q[-1:]])
def turned(im):
    """how far the fields are turned from east and north (degrees, east towards south): the way that most of the photograph's long, clear edges run (each taken
    over some 40 m, so that the grain of the picture itself does not count); and how far that peak stands above the rest"""
    a = nd.gaussian_filter(im, 2.4)[::2, ::2]; ok = nd.binary_erosion(im[::2, ::2] > 0, iterations=12); gy, gx = np.gradient(a); g = lambda v: nd.gaussian_filter(v, 5.0); xx, yy, xy = g(gx * gx), g(gy * gy), g(gx * gy)
    d = np.hypot(xx - yy, 2 * xy); t = (np.degrees(0.5 * np.arctan2(2 * xy, xx - yy)) + 45) % 90 - 45; m = ok & (d > 0.75 * (xx + yy)) & (d > np.percentile(d[ok], 70)) & (np.abs(t) < 6)
    h = nd.gaussian_filter1d(np.histogram(t[m], np.arange(-6, 6.05, 0.1), weights=np.minimum(d[m], np.percentile(d[ok], 95)))[0], 2.5); i = int(h[10:-10].argmax()) + 10; return -6 + 0.1 * (i + .5), h[i] / max(np.median(h), 1e-9)
def right_of_way():
    """the railroad's own land each side of our track every 25 m along it, metres from the track (left, right): 50 feet from the middle of its
    two tracks [ASSUMED: a right of way of 100 feet], and more where a high bank or a deep cut needs it; the fence stands on its edge"""
    t = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
    def nums(name): m = re.search(r'\b' + name + r'\[\]\s*=\s*\{', t); return np.array([float(v) for v in t[m.end():t.index('}', m.end())].split(',') if v.strip()])
    y = nums('pts').reshape(-1, 3)[:, 1]; d = np.abs(nums('ground').reshape(len(y), -1) - y[:, None])              # (eight heights across: 40, 25, 14 and 8 m each side)
    W = np.stack([np.maximum(17.5, 11 + 1.6 * d[:, :3].max(1)), np.maximum(13.5, 7 + 1.6 * d[:, 5:].max(1))], 1).clip(0, 26)
    W = nd.gaussian_filter1d(nd.maximum_filter1d(W, 21, axis=0), 8, axis=0); return W[::5]
def scene():
    s = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read()
    def nums(n): v = np.array([float(x) for x in re.findall(r'-?\d+\.?\d*', re.search(r'float\s+' + n + r'\[\]\s*=\s*\{(.*?)\};', s, re.S).group(1))]); return v[:len(v) // 2 * 2].reshape(-1, 2)
    rp, bp = nums('rpts'), nums('bpts')
    roads = [(rp[int(a):int(a) + int(n)], float(w), int(k)) for a, n, w, k, f in re.findall(r'\{(\d+),(\d+),([\d.]+)f,(\d+),(\d+)\}', re.search(r'SceneRoad\s+roads\[\]\s*=\s*\{(.*?)\};', s, re.S).group(1))]
    blds = [bp[int(a):int(a) + int(n)] for a, n in re.findall(r'\{(\d+),(\d+),\d+,\d+,\d+,\d+,\d+,\d+,\d+\}', re.search(r'SceneBuilding\s+blds\[\]\s*=\s*\{(.*?)\};', s, re.S).group(1))]
    rows = np.array([[float(r[0]), float(r[1]), float(r[2])] for r in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, -?[\d.]+f, (-?\d+), -?\d+, \d+\}', open(os.path.join(ROOT, 'src/gen/branches.cpp')).read())])
    return roads, blds, rows

def evidence(t, m):
    """for each cut between two columns of a block (t its tone, m its open ground): how well the photograph bears it out"""
    H, W = t.shape; q = H // BIN
    if q < 2 or W < 2 * MINW: return None
    t = t[:q * BIN].reshape(q, BIN, W); m = m[:q * BIN].reshape(q, BIN, W); n = m.sum(1).astype(np.float32); a = np.where(m, t, 0).sum(1) / np.maximum(n, 1); g = (n >= BIN / 2).astype(np.float32)
    ca = np.concatenate([np.zeros((q, 1), np.float32), np.cumsum(a * g, 1)], 1); cg = np.concatenate([np.zeros((q, 1), np.float32), np.cumsum(g, 1)], 1); c = np.arange(W + 1)
    def mean(x, y): x, y = np.clip(c + x, 0, W), np.clip(c + y, 0, W); return (ca[:, y] - ca[:, x]) / np.maximum(cg[:, y] - cg[:, x], 1), cg[:, y] - cg[:, x]
    fl, nl = mean(-6, -1); fr, nr = mean(1, 6); sl, _ = mean(-3, -1); sr, _ = mean(1, 3); have = (nl >= 3) & (nr >= 3); run = lambda v: nd.uniform_filter1d(np.where(have, v, 0), 3, axis=0)
    d, dn, mid = run(fl - fr), run(sl - sr), run((ca[:, np.clip(c + 1, 0, W)] - ca[:, np.clip(c - 1, 0, W)]) / 2 - (fl + fr) / 2); k = have.sum(0); kk = np.maximum(k, 1)
    sg, sm = np.sign(d.sum(0)), np.sign(mid.sum(0)); a1, a2 = np.minimum(d * sg, 1.6 * dn * sg), 0.9 * mid * sm
    share = np.maximum((have & (a1 > TH)).sum(0), (have & (a2 > TH)).sum(0)) / kk; amt = np.maximum(np.where(have, np.clip(a1, -20, 40), 0).sum(0), np.where(have, np.clip(a2, -20, 40), 0).sum(0)) / kk
    sc = share * amt; sc[(share < 0.5) | (amt < TH * 0.7)] = 0; e0 = np.maximum(np.abs(d), 0.8 * np.abs(mid)); s0 = (have & (e0 > TH)).sum(0) / kk; s1 = 0.6 * s0 * np.where(have, np.minimum(e0, 40), 0).sum(0) / kk; s1[s0 < 0.55] = 0
    sc = np.maximum(sc, s1); sc[k < 3] = 0; sc[:MINW] = 0; sc[W + 1 - MINW:] = 0; return sc
def cut(T, lab, nxt, b0, b1, a0, a1, m, depth=0):
    n = int(m.sum())
    def done():
        if n: nxt[0] += 1; lab[b0:b1, a0:a1][m] = nxt[0]
    if n < MINA: return done()
    r, c = np.nonzero(m.any(1))[0], np.nonzero(m.any(0))[0]; b1 = b0 + r[-1] + 1; b0 += r[0]; a1 = a0 + c[-1] + 1; a0 += c[0]; m = m[r[0]:r[-1] + 1, c[0]:c[-1] + 1]; t = np.where(m, T[b0:b1, a0:a1], 0); best = (0, None, 0)
    for ax, (tt, mm) in enumerate(((t, m), (t.T, m.T))):
        e = evidence(tt, mm)
        if e is None: continue
        sc = e * (0.75 + 0.25 * min(1, tt.shape[0] * P / 150))
        for k in np.argsort(-sc)[:12]:
            if sc[k] <= best[0]: break
            one = int(mm[:, :k].sum())
            if min(one, n - one) >= MINA: best = (float(sc[k]), ax, int(k)); break
    if best[1] is None or depth > 40: return done()
    k = best[2]; left, right = m.copy(), m.copy()
    if best[1] == 0: left[:, k:] = False; right[:, :k] = False
    else: left[k:] = False; right[:k] = False
    for h in (left, right): cut(T, lab, nxt, b0, b1, a0, a1, h, depth + 1)
def joined(T, ok, lab):
    f, w = np.where(ok, T, 0).astype(np.float32), ok.astype(np.float32); g = lambda s: nd.gaussian_filter(f, s) / np.maximum(nd.gaussian_filter(w, s), 1e-3); b = g(2.0) - g(10.0)
    blot = np.sqrt(np.maximum(nd.uniform_filter(np.where(ok, b ** 2, 0), 60) / np.maximum(nd.uniform_filter(w, 60), 1e-3), 0))      # how blotchy the ground is there
    def shared(lab):
        E = {}
        for ax in (0, 1):
            A, t, bt = (lab, T, blot) if ax == 0 else (lab.T, T.T, blot.T); W = A.shape[1]; y, x = np.nonzero((A[:, :-1] != A[:, 1:]) & (A[:, :-1] > 0) & (A[:, 1:] > 0))
            lo = [np.where((x - j >= 0) & (A[y, np.maximum(x - j, 0)] == A[y, x]), t[y, np.maximum(x - j, 0)], np.nan) for j in range(5)]; hi = [np.where((x + 1 + j < W) & (A[y, np.minimum(x + 1 + j, W - 1)] == A[y, x + 1]), t[y, np.minimum(x + 1 + j, W - 1)], np.nan) for j in range(5)]
            d = np.nanmean(lo[1:], 0) - np.nanmean(hi[1:], 0); nr = np.nanmean(lo[1:3], 0) - np.nanmean(hi[1:3], 0); mid = (lo[0] + hi[0]) / 2 - (np.nanmean(lo[2:], 0) + np.nanmean(hi[2:], 0)) / 2
            a, c = A[y, x], A[y, x + 1]; key = np.minimum(a, c).astype(np.int64) * 10 ** 6 + np.maximum(a, c); sg = np.where(a < c, 1, -1); o = np.argsort(key, kind='stable'); u, st = np.unique(key[o], return_index=True)
            for ky, i0, i1 in zip(u, st, list(st[1:]) + [len(o)]):
                r = o[i0:i1]; r = r[np.argsort(y[r])]; run = lambda v: nd.uniform_filter1d(np.nan_to_num(v), min(9, len(r))); dd, nn, mm = run(d[r] * sg[r]), run(nr[r] * sg[r]), run(mid[r]); s = np.sign(dd.sum())
                e = np.maximum(np.minimum(dd * s, 1.7 * nn * s), 0.9 * mm * np.sign(mm.sum())); lim = np.maximum(TH * 0.8, BLOTCH * bt[y[r], x[r]]); q = E.setdefault(int(ky), [0, 0., 0, 0.]); q[0] += len(r); q[1] += float(np.clip(e, -20, 45).sum()); q[2] += int((e > lim).sum()); q[3] += float(lim.sum())
        return E
    for turn in range(60):
        size = np.bincount(lab.ravel()); c = []
        for k, (n, e, h, lm) in shared(lab).items():
            a, b = divmod(k, 10 ** 6); small = min(size[a], size[b]) < MINA
            if h / n < HALF_OF or e / n < max(TH * STRONG, lm / n) or (small and n * P > 12): c.append((e / n - lm / n - (100 if small else 0), a, b))
        c.sort(); used = set(); mp = np.arange(len(size)); k = 0
        for v, a, b in c:
            if a not in used and b not in used: used |= {a, b}; mp[b] = a; k += 1
        if not k: break
        lab = mp[lab]
    return lab

def whole(F, least=900):
    """no piece of anything, field or none, smaller than `least` sq m: a loop smaller than one triangle of the ground (312 sq m) could not be cut into it.
    Small pieces go to what lies next to them"""
    for turn in range(6):
        drop = np.zeros(F.shape, bool)
        for i, sl in enumerate(nd.find_objects(F + 1)):
            if sl is None: continue
            l, n = nd.label(F[sl] == i); c = np.bincount(l.ravel()) * P * P; c[0] = 1e9; drop[sl] |= (c < least)[l]
        if not drop.any(): break
        j, i = nd.distance_transform_edt(drop, return_distances=False, return_indices=True); F = F[j, i]
    return F
def arcs(F):
    """the boundaries of a raster of numbers: [corner points (row, column) of a line, the number on its left, on its right], broken wherever three meet"""
    G = np.pad(F, 1); H, W = G.shape; adj = {}
    y, x = np.nonzero(G[:, 1:] != G[:, :-1])
    for j, i in zip(y.tolist(), (x + 1).tolist()): a, b = (j, i), (j + 1, i); l, r = int(G[j, i]), int(G[j, i - 1]); adj.setdefault(a, []).append((b, l, r)); adj.setdefault(b, []).append((a, r, l))      # (going down the raster its left is the higher column)
    y, x = np.nonzero(G[1:] != G[:-1])
    for j, i in zip((y + 1).tolist(), x.tolist()): a, b = (j, i), (j, i + 1); l, r = int(G[j - 1, i]), int(G[j, i]); adj.setdefault(a, []).append((b, l, r)); adj.setdefault(b, []).append((a, r, l))
    node = {k for k, v in adj.items() if len(v) != 2}; seen = set(); out = []
    def walk(a, e):
        pts = [a]; b, l, r = e
        while True:
            seen.add((pts[-1], b)); seen.add((b, pts[-1])); pts.append(b)
            if b in node or b == a: return pts, l, r
            b = next(q for q in adj[b] if q[0] != pts[-2])[0]
    for a in sorted(node):
        for e in adj[a]:
            if (a, e[0]) not in seen: out.append(walk(a, e))
    for a in sorted(adj):
        if a not in node:
            for e in adj[a]:
                if (a, e[0]) not in seen: out.append(walk(a, e)); break
    return out
def thin(p, tol):
    """a line of points with as few as keep it within tol"""
    p = np.asarray(p, float)
    if len(p) > 3 and (p[0] == p[-1]).all(): k = int(np.argmax(((p - p[0]) ** 2).sum(1))); return np.vstack([thin(p[:k + 1], tol), thin(p[k:], tol)[1:]])
    keep = np.zeros(len(p), bool); keep[[0, -1]] = True; st = [(0, len(p) - 1)]
    while st:
        a, b = st.pop()
        if b - a < 2: continue
        d = p[b] - p[a]; l = np.hypot(*d); q = p[a + 1:b] - p[a]; e = np.abs(q[:, 0] * d[1] - q[:, 1] * d[0]) / l if l > 1e-9 else np.hypot(*q.T); k = int(e.argmax())
        if e[k] > tol: keep[a + 1 + k] = True; st += [(a, a + 1 + k), (a + 1 + k, b)]
    return p[keep]
def crossings(E):
    """how many of the edges cross or lie on another anywhere but at a shared end"""
    S = np.array([[a[0], a[1], b[0], b[1]] for a, b, *_ in E]); bins = {}
    for i, s in enumerate(S):
        for u in range(int(min(s[0], s[2]) // 60), int(max(s[0], s[2]) // 60) + 1):
            for v in range(int(min(s[1], s[3]) // 60), int(max(s[1], s[3]) // 60) + 1): bins.setdefault((u, v), []).append(i)
    bad = set(); o = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    for l in bins.values():
        for k, i in enumerate(l):
            a, b = S[i, :2], S[i, 2:]
            for j in l[k + 1:]:
                c, d = S[j, :2], S[j, 2:]; same = [bool(np.abs(p - q).max() < 1e-6) for p in (a, b) for q in (c, d)]
                if sum(same) == 1:                           # one end in common: they must not run on over one another
                    p, q = (b, a) if same[0] or same[1] else (a, b); r, _ = (d, c) if same[0] or same[2] else (c, d); u, v = p - q, r - q
                    if abs(u[0] * v[1] - u[1] * v[0]) < 1e-9 * max(1, u @ u) and u @ v > 0: bad.add((min(i, j), max(i, j)))
                elif sum(same) > 1 or ((np.minimum(a, b) <= np.maximum(c, d) + 1e-9).all() and (np.minimum(c, d) <= np.maximum(a, b) + 1e-9).all() and o(a, b, c) * o(a, b, d) <= 0 and o(c, d, a) * o(c, d, b) <= 0): bad.add((min(i, j), max(i, j)))
    return bad

_SCENE = []
def world():
    """the scene, the line and the railroad's own land, once"""
    if not _SCENE:
        t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); m = re.search(r'\bapts\[\]\s*=\s*\{(.*?)\};', t, re.S); ap = np.array([float(x) for x in re.findall(r'-?\d+\.?\d*', m.group(1))]); ap = ap[:len(ap) // 2 * 2].reshape(-1, 2)
        ar = [(int(k), ap[int(f):int(f) + int(n)]) for f, n, k in re.findall(r'\{(\d+),(\d+),(\d+),', re.search(r'SceneArea\s+areas\[\]\s*=\s*\{(.*?)\};', t, re.S).group(1))]
        _SCENE.append((scene(), np.load(os.path.join(ROOT, 'build/route_line.npy')), right_of_way(), ar))
    return _SCENE[0]
def seen_by_eye(): p = os.path.join(ROOT, 'data/fields_seen.json'); return json.load(open(p)) if os.path.exists(p) else {}
def name_of(st): return '%.3f' % st[0]
def trace(st):
    s0, s1, source, season = st; (roads, blds, rows), L, row, areas = world(); A0, A1 = int(max(s0 * 1609.344 - 1400, 0) / 5), int((s1 * 1609.344 + 1400) / 5); line = L[A0:A1]; q = L[int(s0 * 1609.344 / 5) - 60:int(s1 * 1609.344 / 5) + 60]
    x0, z0 = np.floor(q.min(0) - REACH - 60); x1, z1 = np.ceil(q.max(0) + REACH + 60); im = photo((x0, x1, z0, z1), source); Hm, Wm = im.shape; smooth = nd.gaussian_filter(im, 1.2); tone = lambda p: nd.map_coordinates(smooth, [p[:, 1] - z0 - .5, p[:, 0] - x0 - .5], order=1, mode='nearest')
    near = lambda q, m: (q[:, 0] > x0 - m) & (q[:, 0] < x1 + m) & (q[:, 1] > z0 - m) & (q[:, 1] < z1 + m); seen = []; gone = []; tilt = []; spread = max(np.percentile(im[im > 0], 75) - np.percentile(im[im > 0], 25), 12) if (im > 0).any() else 49
    for q, w, k in roads:                                    # a road the photograph shows is a light line with darker ground either side
        if k > 3 or not near(q, 0).any(): continue
        d = dens(q); d = d[near(d, -20)]
        if len(d) < 12: continue
        t = np.gradient(d, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]; n = np.stack([-t[:, 1], t[:, 0]], 1); c = np.max([tone(d + n * o) for o in (-6, -3, 0, 3, 6)], 0); f = float((c - (tone(d + n * 18) + tone(d - n * 18)) / 2 > 14 * spread / 49).mean())
        (seen if f > 0.55 or w > 10 else gone).append((q, w)); L_ = np.hypot(*(q[-1] - q[0]))
        if f > 0.55 and L_ > 300: a = math.degrees(math.atan2(*(q[-1] - q[0])[::-1])) % 90; tilt.append(((a + 45) % 90 - 45, L_))
    tl = np.array(tilt).reshape(-1, 2); tl = tl[np.abs(tl[:, 0]) < 4]; o = np.argsort(tl[:, 0]); by_roads = tl[o, 0][np.searchsorted(np.cumsum(tl[o, 1]), tl[:, 1].sum() / 2)] if len(tl) else 1.0      # (the middle one, by length)
    by_photo, sure = turned(im); th = math.radians(by_photo if sure > 1.5 else by_roads)
    c_, s_ = math.cos(th), math.sin(th); cen = np.array([(x0 + x1) / 2, (z0 + z1) / 2]); U0, V0 = -(Wm + 60) / 2, -(Hm + 60) / 2; NU, NV = int((Wm + 60) / P), int((Hm + 60) / P)
    fwd = lambda q: (np.asarray(q) - cen) @ np.array([[c_, -s_], [s_, c_]]); inv = lambda u: np.asarray(u) @ np.array([[c_, s_], [-s_, c_]]) + cen
    uu, vv = np.meshgrid(U0 + (np.arange(NU) + .5) * P, V0 + (np.arange(NV) + .5) * P); XZ = inv(np.stack([uu.ravel(), vv.ravel()], 1)); at = lambda a, **k: nd.map_coordinates(a, [XZ[:, 1] - z0 - .5, XZ[:, 0] - x0 - .5], order=1, **k).reshape(NV, NU)
    def mark(q): i, j = np.round((fwd(q) - [U0, V0]) / P - .5).astype(int).T; k = (i >= 0) & (i < NU) & (j >= 0) & (j < NV); m = np.ones((NV, NU), bool); m[j[k], i[k]] = False; return m
    def band(qs, r): m = np.ones((NV, NU), bool); [np.logical_and(m, mark(q), out=m) for q in qs]; return nd.distance_transform_edt(m) * P <= r
    # our track: how far along it and out from it each place lies, and the railroad's own land by that
    tn = np.gradient(line, axis=0); tn /= np.hypot(*tn.T)[:, None]; tree = cKDTree(line)
    def beside(q):                                           # of places: metres right of the track, and the edge of the railroad's land there on that side (the fence, and 2.4 m beyond it: the lines drawn may stray 2 m from it)
        q = np.asarray(q, float); k = tree.query(q)[1]; d = q - line[k]; along = (d * tn[k]).sum(1); lat = d[:, 1] * tn[k, 0] - d[:, 0] * tn[k, 1]; w = (A0 + k + along / 5) / 5
        return lat, np.where(lat < 0, np.interp(w, np.arange(len(row)), row[:, 0]), np.interp(w, np.arange(len(row)), row[:, 1])) + 2.4, k, along
    LAT, EDGE, K, AL = beside(XZ); mile = ((A0 + K) * 5 + AL) / 1609.344; out = (np.abs(LAT) > REACH) | (np.abs(LAT) < EDGE) | (mile < s0 - 0.8) | (mile > s1 + 0.8)
    for s, sg in ((s0, 1), (s1, -1)):                        # and this side of the parting line at each end
        a = math.radians(WAY[s]); e = np.array([math.cos(a), math.sin(a)]); c = L[int(s * 1609.344 / 5)]; g = L[int(s * 1609.344 / 5) + 1] - L[int(s * 1609.344 / 5) - 1]; n = np.array([-e[1], e[0]]); n = n if n @ g > 0 else -n; out |= (((XZ - c) @ n * sg < 2.5) & (np.hypot(*(XZ - c).T) < 2600)).reshape(-1)
    out = out.reshape(NV, NU); LAT = LAT.reshape(NV, NU); mile = mile.reshape(NV, NU); raw = at(im, mode='constant', cval=0); T = at(nd.gaussian_filter(im, 0.9), mode='constant', cval=0); land = ~out & (raw > 0)
    if land.sum() < 5000: print(name_of(st), 'no ground'); return
    lo, mid, hi = np.percentile(T[land], [25, 50, 75]); k = 49 / max(hi - lo, 10); T = np.clip(91 + (T - mid) * k, 1, 255).astype(np.float32); im = im * k      # every photograph's tones as the one of 1951 has them
    rough = at(np.sqrt(np.maximum(nd.uniform_filter(im ** 2, 9) - nd.uniform_filter(im, 9) ** 2, 0)), mode='nearest'); off = out | (raw < 1)
    for w in sorted({w for q, w in seen}): off |= band([dens(q) for q, v in seen if v == w], w / 2 + 4)
    off |= band([dens(q) for q, w, k in roads if k == 4 and near(q, 0).any()], 11)
    rail = [np.array([rows[a, :2], rows[int(n), :2]]) for a, n in enumerate(rows[:, 2]) if n >= 0 and near(rows[a:a + 1, :2], 0)[0]]; off |= band([dens(q) for q in rail], 16) if rail else False
    from matplotlib.path import Path; from PIL import Image, ImageDraw
    def poly(h): im_ = Image.new('L', (NU, NV)); ImageDraw.Draw(im_).polygon([tuple(p) for p in ((fwd(h) - [U0, V0]) / P - .5)], fill=1); return np.asarray(im_) > 0
    for kind, q in areas:                                    # parks, burial grounds, schoolyards, playing fields, ponds
        if near(q, 0).any() and len(q) > 2: off |= poly(q)
    eye = {}; pts = np.stack([mile.ravel() * 1000, LAT.ravel()], 1)
    for e in seen_by_eye().get(name_of(st), []): eye.setdefault(e['what'], np.zeros((NV, NU), bool)); eye[e['what']] |= Path([(m * 1000, l) for m, l in e['round']]).contains_points(pts).reshape(NV, NU)
    if 'none' in eye: off |= eye['none']
    off_roads = off.copy(); off |= nd.binary_closing(band([dens(np.vstack([c, c[:1]])) for c in blds if near(c, 0).any()], 18), iterations=5)
    # the farms (tools/farmsteads.py): the fields keep 13 m from their buildings; their yards, of trodden ground, are pieces of their own
    import farmsteads
    farm = [f for f in farmsteads.farms() if near(np.array([[f['buildings'][0]['x'], f['buildings'][0]['z']]]), -40)[0]]; lot = np.zeros((NV, NU), np.int32); fb = [farmsteads.rect(b) for f in farm for b in f['buildings'] if b['kind'] != 'tree']
    if fb: off |= band([dens(np.vstack([r, r[:1]])) for r in fb], 13)
    for i, h in enumerate(farmsteads.yards(farm)): lot[poly(h)] = i + 1
    lot[off_roads] = 0; off |= nd.binary_dilation(lot > 0, iterations=3); allok = ~off
    home = off & ~off_roads & (lot == 0)                     # the grass about the buildings, farms' and others': house lots, a piece of their own each
    o = allok.astype(np.float32); m = lambda a, n: nd.uniform_filter(np.where(allok, a, 0).astype(np.float32), n) / np.maximum(nd.uniform_filter(o, n), 1e-3); gu, gv = m(np.abs(np.gradient(T, axis=1)), 15), m(np.abs(np.gradient(T, axis=0)), 15)
    wood = (m(rough, 15) > 11.5) & (m(T, 15) < 100) & (np.minimum(gu, gv) > 0.5 * np.maximum(gu, gv)) & allok
    if 'field' in eye: wood &= ~eye['field']
    if 'woods' in eye: wood |= eye['woods'] & allok
    wood = nd.binary_opening(nd.binary_closing(wood, iterations=6), iterations=7) & allok
    if 'wild' in eye: allok &= wood | ~eye['wild']; home &= ~eye['wild']
    l, n = nd.label(wood); s = np.bincount(l.ravel()); wood &= (s > 4000 / P / P)[l]; h, n = nd.label(allok & ~wood); s = np.bincount(h.ravel()); wood |= allok & ~wood & ((s < 3000 / P / P)[h]); ok = allok & ~wood
    lab = np.zeros((NV, NU), np.int64); nxt = [0]; comp, nc = nd.label(ok)
    for i, sl in enumerate(nd.find_objects(comp)): cut(T, lab, nxt, sl[0].start, sl[0].stop, sl[1].start, sl[1].stop, comp[sl] == i + 1)
    lab = joined(T, ok, lab); wl, nw = nd.label(wood); lab[wl > 0] = lab.max() + wl[wl > 0]; u, F = np.unique(lab, return_inverse=True); F = F.reshape(lab.shape); F += 0 if u[0] == 0 else 1
    F[lot > 0] = F.max() + lot[lot > 0]; hl, n = nd.label(home); F[home] = F.max() + hl[home]; size = np.bincount(F.ravel()); small = size * P * P < 1200; small[F[lot > 0]] = False; F[small[F]] = 0; F = whole(F); u, F = np.unique(F, return_inverse=True); F = F.reshape(lab.shape); F += 0 if u[0] == 0 else 1; nf = int(F.max())
    Z = np.pad(F, 1) == 0
    def railside(q, t):                                      # a corner of what is no field within 4 m of the edge of the railroad's land is put on it: that edge runs as true as the track
        lat, edge, k, along = beside(q); j, i = t.T; m = (np.abs(np.abs(lat) - edge) < 4) & (Z[j - 1, i - 1] | Z[j - 1, i] | Z[j, i - 1] | Z[j, i]) & np.array([tuple(v) not in stay for v in t.tolist()]); out = q.copy(); r = np.stack([-tn[k, 1], tn[k, 0]], 1); out[m] = (line[k] + tn[k] * along[:, None] + r * (np.sign(lat) * edge)[:, None])[m]; return out
    A = arcs(F); free = set(); stay = set()                  # (free: a line that would cross another if put on the railroad's edge keeps its own way between its ends; stay: and then its ends)
    tol = []; woody = np.bincount(F.ravel(), wood.ravel(), nf + 1) > np.bincount(F.ravel(), minlength=nf + 1) / 2      # how close a line of few points must keep to the boundary as it lies in the raster:
    for p, l_, r_ in A:
        la_, ed_, _, _ = beside(inv((np.asarray(p, float)[::max(1, len(p) // 12), ::-1] - 1) * P + [U0, V0])); near_ = np.abs(la_).mean() < 450
        tol.append((2.5 if np.abs(np.abs(la_) - ed_).mean() < 5 else (6.0 if near_ else 9.0) if woody[l_] or woody[r_] else 3.0 if near_ else 4.5) / P)      # beside the railroad, 2.5 m (no finer than the raster can show); round a wood, whose trees hide it, 6 m, or 9 m a quarter of a mile out; else 3 and 4.5
    for turn in range(12):                                   # as few points as keep each line within that, fewer metres where two would then cross
        E = []; own = []
        for k, (p, l_, r_) in enumerate(A):
            t = thin(p, tol[k]); q0 = inv((t[:, ::-1] - 1) * P + [U0, V0]); q = railside(q0, t.astype(int)); q[1:-1] = q0[1:-1] if k in free else q[1:-1]; q = q.round(1); q = q[np.r_[True, np.abs(np.diff(q, axis=0)).max(1) > 0.04]]
            for a, b in zip(q[:-1], q[1:]): E.append((a, b, l_, r_)); own.append(k)
        bad = crossings(E)
        if not bad: break
        finer = {o for i, j in bad for o in (own[i], own[j]) if tol[o] >= 0.75 * max(tol[own[i]], tol[own[j]])}      # (of two that cross, the coarser line is drawn finer, once a turn)
        for o in finer: tol[o] *= 0.5
        for i, j in bad: free |= {own[i], own[j]} if turn > 1 else set(); stay |= {tuple(int(v) for v in A[o][0][e]) for o in (own[i], own[j]) for e in (0, -1)} if turn > 3 else set()
    size = np.bincount(F.ravel(), minlength=nf + 1); mean = np.bincount(F.ravel(), T.ravel(), nf + 1) / np.maximum(size, 1); bl = np.abs(nd.gaussian_filter(T, 2) - nd.gaussian_filter(T, 10)); blot = np.bincount(F.ravel(), bl.ravel(), nf + 1) / np.maximum(size, 1)
    half = lambda m: np.bincount(F.ravel(), m.ravel(), nf + 1) > size / 2; isw, isy, ish, isp = half(wood), half(lot > 0), half(home), half(eye.get('pasture', np.zeros_like(wood))); c = np.array(nd.center_of_mass(np.ones_like(F), F, np.arange(1, nf + 1))).reshape(-1, 2); cw = inv(c[:, ::-1] * P + [U0, V0]); fields = []
    for i, sl in zip(range(1, nf + 1), nd.find_objects(F)):
        rr = np.random.default_rng(int(abs(cw[i - 1, 0]) * 7919 + abs(cw[i - 1, 1]) * 104729) % 2 ** 32).random(); k = 2 if mean[i] > 112 or (blot[i] > 11 and season == 'spring') else 1 if mean[i] > 80 else 0
        crop = 6 if isy[i] else 0 if ish[i] or isp[i] else 5 if isw[i] else next(q for q, up in SHARES[season][k] if rr < up); h_, w_ = sl[0].stop - sl[0].start, sl[1].stop - sl[1].start; fields.append([CROPS[crop], 1 if h_ >= w_ else 0, round(float(size[i]) * P * P)])      # rows run the long way: 1 down the raster (about north and south), 0 across
    # rows of trees: a boundary between two fields along which the photograph is dark, and much darker than the ground 13 m either side: for how much of its way
    def treed(a, b, l_, r_):
        if not l_ or not r_ or fields[l_ - 1][0] in ('woods', 'yard') or fields[r_ - 1][0] in ('woods', 'yard') or np.hypot(*(b - a)) < 18: return 0
        n_ = max(3, int(np.hypot(*(b - a)) / 3)); e_ = a + (b - a) * ((np.arange(n_) + .5) / n_)[:, None]; u_ = (b - a) / np.hypot(*(b - a)); m_ = np.array([-u_[1], u_[0]]); t_ = lambda q: nd.map_coordinates(T, [((fwd(q) - [U0, V0]) / P - .5)[:, k] for k in (1, 0)], order=1, mode='nearest')
        lo_ = np.min([t_(e_ + m_ * o) for o in (-5, -3, -1, 1, 3, 5)], 0); v_ = ((lo_ < 62) & (np.minimum(t_(e_ + m_ * 13), t_(e_ - m_ * 13)) - lo_ > 24)).mean(); return 2 if v_ >= 0.65 else 1 if v_ >= 0.3 else 0
    os.makedirs(os.path.join(ROOT, 'build/fields'), exist_ok=True); f = os.path.join(ROOT, 'build/fields', name_of(st))
    json.dump({'stretch': list(st), 'turned': round(math.degrees(th), 2), 'fields': fields, 'edges': [[float(a[0]), float(a[1]), float(b[0]), float(b[1]), int(l_), int(r_), treed(a, b, l_, r_)] for a, b, l_, r_ in E], 'not_on_photograph': [[q.round(1).tolist(), w] for q, w in gone], 'crossing': len(bad)}, open(f + '.json', 'w'), separators=(',', ':'))
    np.savez_compressed(f + '.npz', F=F.astype(np.int32), T=T.astype('uint8'), th=th, cen=cen, U0=U0, V0=V0, mile=(mile[::8, ::8]).astype(np.float32), lat=LAT[::8, ::8].astype(np.float32))
    n = {c: sum(1 for x in fields if x[0] == c) for c in CROPS}; print(name_of(st), source, 'turned %.2f; %d pieces, %.2f sq km, %d edges, crossing %d; streets not on the photograph %d; %s' % (math.degrees(th), nf, size[1:].sum() * P * P / 1e6, len(E), len(bad), len(gone), ' '.join('%s %d' % x for x in n.items())), flush=True)
def together():
    """the stretches put together, their fields numbered on"""
    fields, edges, turns, gone = [], [], [], []
    for st in STRETCHES:
        p = os.path.join(ROOT, 'build/fields', name_of(st) + '.json')
        if not os.path.exists(p): print('  (%s not traced)' % name_of(st)); continue
        d = json.load(open(p)); n = len(fields); fields += [f + [round(d['turned'] * 20)] for f in d['fields']]; edges += [e[:4] + [e[4] + n if e[4] else 0, e[5] + n if e[5] else 0, e[6]] for e in d['edges']]; gone += d['not_on_photograph']
    m = [((e[0] + e[2]) / 2, (e[1] + e[3]) / 2) for e in edges]; o = sorted(range(len(edges)), key=lambda i: (m[i][1] // 400, m[i][0])); edges = [edges[i] for i in o]      # (neighbours together: write() counts each 256 from their own middle)
    row = right_of_way(); a, b = int(STRETCHES[0][0] * 1609.344 / 25), int(STRETCHES[-1][1] * 1609.344 / 25) + 2
    out = {'note': 'traced from the air photographs by tools/trace_fields.py; crops ASSUMED', 'stretches': [list(s) for s in STRETCHES], 'right_of_way': [a * 25] + row[a:b].round(2).tolist(), 'fields': fields, 'edges': edges}
    json.dump(out, open(os.path.join(ROOT, 'data/fields_1950.json'), 'w'), separators=(',', ':')); write(out); print('fields %d, edges %d; streets of the scene not on the photographs: %d pieces' % (len(fields), len(edges), len(gone)))
def write(d):
    with open(os.path.join(ROOT, 'src/gen/fields.cpp'), 'w') as f:
        f.write('// made by tools/trace_fields.py: do not edit\n#include "../fields.h"\n')
        w = d['right_of_way']; f.write('// the railroad\'s own land, left and right, in eighths of a metre\nextern const FieldRow FIELD_ROW; static const unsigned char WIDE[] = {' + ','.join('%d,%d' % (min(255, round(a * 8)), min(255, round(b * 8))) for a, b in w[1:]) + '};\nconst FieldRow FIELD_ROW = {%d, 25, %d, WIDE};\n' % (w[0], len(w) - 1))
        f.write('extern const FieldRec FIELDS[]; const FieldRec FIELDS[] = {{0,0,0},' + ','.join('{%d,%d,%d}' % (CROPS.index(c), w, t) for c, w, a, t in d['fields']) + '};\nextern const int NFIELDS; const int NFIELDS = %d;\n' % (len(d['fields']) + 1))
        # an edge in tenths of a metre from the middle of its 256
        E = np.array([[round(v * 10) for v in e[:4]] + e[4:] for e in d['edges']], int); o = [((E[i:i + 256, [0, 2]].min() + E[i:i + 256, [0, 2]].max()) // 2, (E[i:i + 256, [1, 3]].min() + E[i:i + 256, [1, 3]].max()) // 2) for i in range(0, len(E), 256)]
        r = E.copy(); g = np.arange(len(E)) // 256; O = np.array(o); r[:, [0, 2]] -= O[g, 0:1]; r[:, [1, 3]] -= O[g, 1:2]; assert np.abs(r[:, :4]).max() < 32000 and E[:, 4:6].max() < 16384; r[:, 4] |= E[:, 6] << 14      # (above the field on its left: its row of trees)
        f.write('extern const int FIELD_FROM[][2]; const int FIELD_FROM[][2] = {' + ','.join('{%d,%d}' % (a, b) for a, b in o) + '};\nextern const FieldEdge FIELD_EDGES[]; const FieldEdge FIELD_EDGES[] = {\n' + ',\n'.join(','.join('{%d,%d,%d,%d,%d,%d}' % tuple(e[:6]) for e in r[i:i + 10].tolist()) for i in range(0, len(r), 10)) + '};\nextern const int NFIELD_EDGES; const int NFIELD_EDGES = %d;\n' % len(E))
def check():
    """every field a closed ring, once round; the areas of all of them together with what lies between come to the whole; no line crosses another"""
    d = json.load(open(os.path.join(ROOT, 'data/fields_1950.json'))); E = d['edges']; n = len(d['fields']); area = np.zeros(n + 1); at = {}
    for a, b, c, e, l, r, _ in E:
        for f, s in ((l, 1), (r, -1)):
            area[f] += s * (a * e - c * b) / 2
            p, q = ((a, b), (c, e)) if s > 0 else ((c, e), (a, b)); at.setdefault((f, p), [0, 0])[0] += 1; at.setdefault((f, q), [0, 0])[1] += 1
    open_ = sum(1 for k, v in at.items() if v[0] != v[1]); traced = np.array([0] + [f[2] for f in d['fields']]); sgn = np.sign(area[1:].sum()); off = np.abs(area[1:] * sgn - traced[1:]) / traced[1:]
    print('fields %d, edges %d; corners where a field is not closed: %d; edges with the same field both sides: %d; crossing: %d' % (n, len(E), open_, sum(e[4] == e[5] for e in E), len(crossings([((e[0], e[1]), (e[2], e[3])) for e in E]))))
    print('fields wrong side out: %d; the area of all the fields %.4f sq km by their edges, %.4f as traced; what lies outside them all, by the same edges, %.4f: sum %.6f' % ((area[1:] * sgn <= 0).sum(), sgn * area[1:].sum() / 1e6, traced.sum() / 1e6, sgn * area[0] / 1e6, area.sum() / 1e6)); print('a field\'s area by its edges against as traced: median %.1f %% off, worst %.0f %%' % (100 * np.median(off), 100 * off.max()))
if __name__ == '__main__':
    if sys.argv[1:2] == ['trace']:
        for st in STRETCHES:
            if not sys.argv[2:] or name_of(st) in sys.argv[2:]: trace(st)
    else:
        if len(sys.argv) < 2: together()
        check()
