"""The fields along the line about 1950, traced from the period air photographs (a sample: miles 81.95 to 85.05, south of Milwaukee).

  python3 tools/trace_fields.py            -> data/fields_1950.json and src/gen/fields.cpp
  python3 tools/trace_fields.py check      the check alone, on what the file holds

The country is laid out square to the survey's roads, and so are its fields. The photograph is turned square to them, and
  1. what is no field is taken out: the railroads, the roads the photograph shows, water, the ground about buildings;
  2. woods, orchards and tree-lined creeks are told by their crowns and shadows (dark, and rough both ways: a strip-farmed field is rough one way only);
  3. each block of the rest is cut in two where the photograph changes most from one side to the other for most of the way across, and so on
     (cut), and neighbours are joined again unless a sharp boundary lies between them with the same side the darker all along (joined): bare soil
     is blotchy, and wants a stronger boundary;
  4. the boundaries are drawn as lines, each ONE line with a field on either side (arcs): two fields never have two edges of their own to overlap or gape.
A field's crop cannot be seen on a photograph. What can is whether the ground was bare or under grass that spring (pale and blotchy, or dark and smooth):
the crops are dealt out by that and by place (SHARES), as they were grown about Milwaukee: ASSUMED.
"""
import json, math, os, re, sys, warnings
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
warnings.filterwarnings('ignore')
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
MI0, MI1, SOURCE, REACH = 81.95, 85.05, 'mke1951', 1000.0
P = 2.0                                                     # metres a pixel of the working raster
CROPS = ['pasture', 'hay', 'oats', 'corn', 'vegetables', 'woods', 'yard']      # src/fields.h: the same order
TH, HALF_OF, STRONG, BLOTCH = 11.0, 0.5, 0.9, 1.1            # grey levels that tell two sides apart; for how much of the way; how strong on the mean; and against the ground's own blotches
# of the ground that was dark and smooth that spring, between, and pale or blotchy: the share of each crop (numbers of CROPS), added up. ASSUMED
SHARES = [[(0, .42), (1, .80), (3, 1.01)], [(2, .42), (1, .74), (3, .94), (0, 1.01)], [(3, .52), (2, .78), (4, 1.01)]]
MINA = 2600 / P / P; MINW = int(16 / P); BIN = 6

def photo(box):
    """the photograph over a box of the world (x0, x1, z0, z1), a metre a pixel"""
    import air_photos as A
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(meta['lat0'])); x0, x1, z0, z1 = box; W, H = int(x1 - x0), int(z1 - z0); out = np.zeros((H, W), 'uint8')
    for r in range(0, H, 1000):
        X, Z = np.meshgrid(x0 + np.arange(W) + .5, z0 + np.arange(r, min(r + 1000, H)) + .5); gx, gy = A.pixel((meta['lat0'] + np.degrees(-Z / meta['RM'])).ravel(), (meta['lon0'] + np.degrees(X / (meta['RN'] * cl))).ravel())
        I, J = np.floor(gx / A.N).astype(int), np.floor(gy / A.N).astype(int); im = np.zeros(I.size, 'uint8')
        for i, j in set(zip(I[::50].tolist(), J[::50].tolist())) | set(zip(I[-W:].tolist(), J[-W:].tolist())):
            if not os.path.exists(A.path(SOURCE, i, -(j + 1))): A.fetch_one(SOURCE, i, -(j + 1))
            t = A.tile(SOURCE, i, -(j + 1))
            if t is not None: m = (I == i) & (J == j); im[m] = t[np.clip((gy[m] - j * A.N).astype(int), 0, A.N - 1), np.clip((gx[m] - i * A.N).astype(int), 0, A.N - 1)]
        out[r:r + 1000] = im.reshape(-1, W)
    return out.astype(np.float32)
def dens(q, step=2.0):
    o = []
    for a, b in zip(q[:-1], q[1:]): n = max(1, int(np.hypot(*(b - a)) / step)); o.append(a + (b - a) * np.linspace(0, 1, n, endpoint=False)[:, None])
    return np.vstack(o + [q[-1:]])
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

def main():
    L = np.load(os.path.join(ROOT, 'build/route_line.npy')); line = L[int(MI0 * 1609.344 / 5):int(MI1 * 1609.344 / 5)]; x0, z0 = np.floor(line.min(0) - REACH - 50); x1, z1 = np.ceil(line.max(0) + REACH + 50); im = photo((x0, x1, z0, z1)); Hm, Wm = im.shape
    roads, blds, rows = scene(); smooth = nd.gaussian_filter(im, 1.2); tone = lambda p: nd.map_coordinates(smooth, [p[:, 1] - z0 - .5, p[:, 0] - x0 - .5], order=1, mode='nearest')
    near = lambda q, m: (q[:, 0] > x0 - m) & (q[:, 0] < x1 + m) & (q[:, 1] > z0 - m) & (q[:, 1] < z1 + m); seen = []; gone = []; tilt = []
    for q, w, k in roads:                                    # a road the photograph shows is a light line with darker ground either side
        if k > 3 or not near(q, 0).any(): continue
        d = dens(q); d = d[near(d, -20)]
        if len(d) < 12: continue
        t = np.gradient(d, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]; n = np.stack([-t[:, 1], t[:, 0]], 1); c = np.max([tone(d + n * o) for o in (-6, -3, 0, 3, 6)], 0); f = float((c - (tone(d + n * 18) + tone(d - n * 18)) / 2 > 14).mean())
        (seen if f > 0.55 or w > 10 else gone).append((q, w)); L_ = np.hypot(*(q[-1] - q[0]))
        if f > 0.55 and L_ > 300: a = math.degrees(math.atan2(*(q[-1] - q[0])[::-1])) % 90; tilt.append(((a + 45) % 90 - 45, L_))
    tl = np.array(tilt); tl = tl[np.abs(tl[:, 0]) < 6]; th = math.radians(np.average(tl[:, 0], weights=tl[:, 1])); c_, s_ = math.cos(th), math.sin(th); cen = np.array([(x0 + x1) / 2, (z0 + z1) / 2]); U0, V0 = -Wm / 2, -Hm / 2; NU, NV = int(Wm / P), int(Hm / P)
    fwd = lambda q: (np.asarray(q) - cen) @ np.array([[c_, -s_], [s_, c_]]); inv = lambda u: np.asarray(u) @ np.array([[c_, s_], [-s_, c_]]) + cen
    uu, vv = np.meshgrid(U0 + (np.arange(NU) + .5) * P, V0 + (np.arange(NV) + .5) * P); XZ = inv(np.stack([uu.ravel(), vv.ravel()], 1)); at = lambda a, **k: nd.map_coordinates(a, [XZ[:, 1] - z0 - .5, XZ[:, 0] - x0 - .5], order=1, **k).reshape(NV, NU)
    T = at(nd.gaussian_filter(im, 0.9), mode='constant', cval=0); rough = at(np.sqrt(np.maximum(nd.uniform_filter(im ** 2, 9) - nd.uniform_filter(im, 9) ** 2, 0)), mode='nearest')
    def mark(q): i, j = np.round((fwd(q) - [U0, V0]) / P - .5).astype(int).T; k = (i >= 0) & (i < NU) & (j >= 0) & (j < NV); m = np.ones((NV, NU), bool); m[j[k], i[k]] = False; return m
    def band(qs, r): m = np.ones((NV, NU), bool); [np.logical_and(m, mark(q), out=m) for q in qs]; return nd.distance_transform_edt(m) * P <= r
    # our track: for each pixel how far out it lies, and the railroad's own land by that
    k0 = int(MI0 * 1609.344 / 5); row = right_of_way(); tn = np.gradient(line, axis=0); tn /= np.hypot(*tn.T)[:, None]; tree = cKDTree(line)
    def beside(q):                                           # of places: metres right of the track, and the edge of the railroad's land there on that side (the fence, and a yard and a half beyond it)
        q = np.asarray(q, float); k = tree.query(q)[1]; d = q - line[k]; along = (d * tn[k]).sum(1); lat = d[:, 1] * tn[k, 0] - d[:, 0] * tn[k, 1]; w = (k0 + k + along / 5) / 5
        return lat, np.where(lat < 0, np.interp(w, np.arange(len(row)), row[:, 0]), np.interp(w, np.arange(len(row)), row[:, 1])) + 1.5, k, along
    D = nd.distance_transform_edt(mark(dens(line))) * P; own = np.zeros(NV * NU, bool); c = np.nonzero(D.ravel() < 60)[0]; lat, edge = beside(XZ[c])[:2]; own[c] = np.abs(lat) < edge; own = own.reshape(NV, NU); off = own | (D > REACH) | (at(im, mode='constant', cval=0) < 1)
    for w in sorted({w for q, w in seen}): off |= band([dens(q) for q, v in seen if v == w], w / 2 + 4)
    off |= band([dens(q) for q, w, k in roads if k == 4 and near(q, 0).any()], 11)
    rail = [np.array([rows[a, :2], rows[int(n), :2]]) for a, n in enumerate(rows[:, 2]) if n >= 0 and near(rows[a:a + 1, :2], 0)[0]]; off |= band([dens(q) for q in rail], 16); off_roads = off.copy()
    off |= nd.binary_closing(band([dens(np.vstack([c, c[:1]])) for c in blds if near(c, 0).any()], 18), iterations=5)
    # the farms (tools/farmsteads.py): the fields keep 13 m from their buildings; their yards, of trodden ground, are pieces of their own
    import farmsteads; from PIL import Image, ImageDraw
    farm = farmsteads.farms(); lot = np.zeros((NV, NU), np.int32); off |= band([dens(np.vstack([r, r[:1]])) for r in (farmsteads.rect(b) for f in farm for b in f['buildings'] if b['kind'] != 'tree')], 13)
    for i, h in enumerate(farmsteads.yards(farm)): im_ = Image.new('L', (NU, NV)); ImageDraw.Draw(im_).polygon([tuple(p) for p in ((fwd(h) - [U0, V0]) / P - .5)], fill=1); lot[np.asarray(im_) > 0] = i + 1
    lot[off_roads] = 0; off |= nd.binary_dilation(lot > 0, iterations=3); allok = ~off
    home = off & ~off_roads & (lot == 0) & (D < REACH)       # the grass about the buildings, farms' and others': house lots, a piece of their own each
    o = allok.astype(np.float32); m = lambda a, n: nd.uniform_filter(np.where(allok, a, 0).astype(np.float32), n) / np.maximum(nd.uniform_filter(o, n), 1e-3); gu, gv = m(np.abs(np.gradient(T, axis=1)), 15), m(np.abs(np.gradient(T, axis=0)), 15)
    wood = (m(rough, 15) > 11.5) & (m(T, 15) < 100) & (np.minimum(gu, gv) > 0.5 * np.maximum(gu, gv)) & allok; wood = nd.binary_opening(nd.binary_closing(wood, iterations=6), iterations=7) & allok
    l, n = nd.label(wood); s = np.bincount(l.ravel()); wood &= (s > 4000 / P / P)[l]; h, n = nd.label(allok & ~wood); s = np.bincount(h.ravel()); wood |= allok & ~wood & ((s < 3000 / P / P)[h]); ok = allok & ~wood
    lab = np.zeros((NV, NU), np.int64); nxt = [0]; comp, nc = nd.label(ok)
    for i, sl in enumerate(nd.find_objects(comp)): cut(T, lab, nxt, sl[0].start, sl[0].stop, sl[1].start, sl[1].stop, comp[sl] == i + 1)
    lab = joined(T, ok, lab); wl, nw = nd.label(wood); lab[wl > 0] = lab.max() + wl[wl > 0]; u, F = np.unique(lab, return_inverse=True); F = F.reshape(lab.shape); F += 0 if u[0] == 0 else 1; nf = int(F.max())
    F[lot > 0] = F.max() + lot[lot > 0]; hl, n = nd.label(home); F[home] = F.max() + hl[home]; size = np.bincount(F.ravel()); small = size * P * P < 1200; small[F[lot > 0]] = False; F[small[F]] = 0; F = whole(F); u, F = np.unique(F, return_inverse=True); F = F.reshape(lab.shape); F += 0 if u[0] == 0 else 1; nf = len(u) - 1
    Z = np.pad(F, 1) == 0
    def railside(q, t):                                      # a corner of what is no field within 4 m of the edge of the railroad's land is put on it: that edge runs as true as the track
        lat, edge, k, along = beside(q); j, i = t.T; m = (np.abs(np.abs(lat) - edge) < 4) & (Z[j - 1, i - 1] | Z[j - 1, i] | Z[j, i - 1] | Z[j, i]); out = q.copy(); r = np.stack([-tn[k, 1], tn[k, 0]], 1); out[m] = (line[k] + tn[k] * along[:, None] + r * (np.sign(lat) * edge)[:, None])[m]; return out
    A = arcs(F); tol = [3.0 / P] * len(A); free = set()       # (free: a line that would cross another if put on the railroad's edge keeps its own way between its ends)
    for turn in range(8):                                    # as few points as keep each line within 3 m, fewer metres where two would then cross
        E = []; own = []
        for k, (p, l_, r_) in enumerate(A):
            t = thin(p, tol[k]); q0 = inv((t[:, ::-1] - 1) * P + [U0, V0]); q = railside(q0, t.astype(int)); q[1:-1] = q0[1:-1] if k in free else q[1:-1]; q = q.round(2); q = q[np.r_[True, np.abs(np.diff(q, axis=0)).max(1) > 0.004]]
            for a, b in zip(q[:-1], q[1:]): E.append((a, b, l_, r_)); own.append(k)
        bad = crossings(E)
        if not bad: break
        for i, j in bad: tol[own[i]] *= 0.5; tol[own[j]] *= 0.5; free |= {own[i], own[j]} if turn > 1 else set()
    b, w = m(T, 3), F > 0; g = np.random.default_rng; size = np.bincount(F.ravel(), minlength=nf + 1); mean = np.bincount(F.ravel(), T.ravel(), nf + 1) / np.maximum(size, 1); bl = np.abs(nd.gaussian_filter(T, 2) - nd.gaussian_filter(T, 10)); blot = np.bincount(F.ravel(), bl.ravel(), nf + 1) / np.maximum(size, 1); isy = np.bincount(F.ravel(), (lot > 0).ravel(), nf + 1) > size / 2; ish = np.bincount(F.ravel(), home.ravel(), nf + 1) > size / 2; isw = np.bincount(F.ravel(), (wl > 0).ravel(), nf + 1) > size / 2
    c = np.array(nd.center_of_mass(np.ones_like(F), F, np.arange(1, nf + 1))); cw = inv(c[:, ::-1] * P + [U0, V0]); crop = [0]; way = [0]
    for i in range(1, nf + 1):
        rr = g(int(abs(cw[i - 1, 0]) * 7919 + abs(cw[i - 1, 1]) * 104729) % 2 ** 32).random(); k = 2 if mean[i] > 112 or blot[i] > 11 else 1 if mean[i] > 80 else 0
        crop.append(6 if isy[i] else 0 if ish[i] else 5 if isw[i] else next(q for q, up in SHARES[k] if rr < up))
    for sl, i in zip(nd.find_objects(F), range(1, nf + 1)): h_, w_ = sl[0].stop - sl[0].start, sl[1].stop - sl[1].start; way.append(1 if h_ >= w_ else 0)      # rows run the long way: 1 down the raster (about north and south), 0 across
    out = {'note': 'traced from the %d photograph by tools/trace_fields.py; crops ASSUMED' % 1951, 'turned': math.degrees(th), 'miles': [MI0, MI1], 'right_of_way': [round(k0 * 5 / 25) * 25] + row[round(k0 / 5):round((k0 + len(line)) / 5)].round(2).tolist(), 'fields': [[CROPS[c], int(w_), round(float(s) * P * P)] for c, w_, s in zip(crop[1:], way[1:], size[1:])],
           'edges': [[float(a[0]), float(a[1]), float(b[0]), float(b[1]), int(l_), int(r_)] for a, b, l_, r_ in E], 'not_on_photograph': [[q.round(1).tolist(), w] for q, w in gone]}
    json.dump(out, open(os.path.join(ROOT, 'data/fields_1950.json'), 'w'), separators=(',', ':'))
    n = [crop[1:].count(k) for k in range(7)]; ar = [sum(size[1:][k] for k in range(nf) if crop[1 + k] == j) * P * P / 1e4 for j in range(7)]
    print('the survey is turned %.2f degrees; roads of the scene the photograph does not show: %d pieces' % (math.degrees(th), len(gone))); print('fields: %d, of %.2f sq km; %s' % (nf, size[1:].sum() * P * P / 1e6, ', '.join('%s %d (%.0f ha)' % (CROPS[k], n[k], ar[k]) for k in range(7)))); print('boundary lines %d in %d pieces; crossing or lying on one another: %d' % (len(A), len(E), len(bad)))
    np.savez_compressed(os.path.join(ROOT, 'build/fields_raster.npz'), F=F, T=T.astype('uint8'), th=th, cen=cen, U0=U0, V0=V0); write(out)
def write(d):
    R = lambda v: ('%.2f' % v).rstrip('0').rstrip('.') + ('.f' if '.' not in ('%.2f' % v).rstrip('0').rstrip('.') else 'f')
    with open(os.path.join(ROOT, 'src/gen/fields.cpp'), 'w') as f:
        f.write('// made by tools/trace_fields.py: do not edit\n#include "../fields.h"\nextern const double FIELD_TURN; const double FIELD_TURN = %.6f;      // radians the survey is turned\n' % math.radians(d['turned']))
        w = d['right_of_way']; f.write('extern const FieldRow FIELD_ROW; static const float WIDE[] = {' + ','.join('%s,%s' % (R(a), R(b)) for a, b in w[1:]) + '};\nconst FieldRow FIELD_ROW = {%d, 25, %d, WIDE};      // the railroad\'s own land: from, every, how many, left and right\n' % (w[0], len(w) - 1))
        f.write('extern const FieldRec FIELDS[]; const FieldRec FIELDS[] = {{0,0},' + ','.join('{%d,%d}' % (CROPS.index(c), w) for c, w, a in d['fields']) + '};\nextern const int NFIELDS; const int NFIELDS = %d;\n' % (len(d['fields']) + 1))
        f.write('extern const FieldEdge FIELD_EDGES[]; const FieldEdge FIELD_EDGES[] = {\n' + ',\n'.join(','.join('{%s,%s,%s,%s,%d,%d}' % (R(a), R(b), R(c), R(e), l, r) for a, b, c, e, l, r in d['edges'][i:i + 6]) for i in range(0, len(d['edges']), 6)) + '};\nextern const int NFIELD_EDGES; const int NFIELD_EDGES = %d;\n' % len(d['edges']))
def check():
    """every field a closed ring, once round; the areas of all of them together with what lies between come to the whole; no line crosses another"""
    d = json.load(open(os.path.join(ROOT, 'data/fields_1950.json'))); E = d['edges']; n = len(d['fields']); area = np.zeros(n + 1); at = {}
    for a, b, c, e, l, r in E:
        for f, s in ((l, 1), (r, -1)):
            area[f] += s * (a * e - c * b) / 2
            p, q = ((a, b), (c, e)) if s > 0 else ((c, e), (a, b)); at.setdefault((f, p), [0, 0])[0] += 1; at.setdefault((f, q), [0, 0])[1] += 1
    open_ = sum(1 for k, v in at.items() if v[0] != v[1]); traced = np.array([0] + [f[2] for f in d['fields']]); sgn = np.sign(area[1:].sum()); off = np.abs(area[1:] * sgn - traced[1:]) / traced[1:]
    print('fields %d, edges %d; corners where a field is not closed: %d; edges with the same field both sides: %d; crossing: %d' % (n, len(E), open_, sum(e[4] == e[5] for e in E), len(crossings([((e[0], e[1]), (e[2], e[3])) for e in E]))))
    print('fields wrong side out: %d; the area of all the fields %.4f sq km by their edges, %.4f as traced; what lies outside them all, by the same edges, %.4f: sum %.6f' % ((area[1:] * sgn <= 0).sum(), sgn * area[1:].sum() / 1e6, traced.sum() / 1e6, sgn * area[0] / 1e6, area.sum() / 1e6)); print('a field\'s area by its edges against as traced: median %.1f %% off, worst %.0f %%' % (100 * np.median(off), 100 * off.max()))
if __name__ == '__main__':
    if len(sys.argv) < 2: main()
    check()
