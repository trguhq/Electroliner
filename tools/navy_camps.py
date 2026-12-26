"""The navy's recruit camps at Great Lakes about 1950: data/navy_camps.json -> src/gen/navy_camps.cpp (drawn by src/navy_camps.cpp).

  python3 tools/navy_camps.py                                the tables
  python3 tools/navy_camps.py check                          no building on another, on a track, on a road or on one of the scene's
  python3 tools/navy_camps.py grade                          the camps' ground, fitted to the survey, into data/navy_camps.json
  python3 tools/navy_camps.py draw <u0> <u1> <v0> <v1> <out.jpg> [photograph]   the outlines over the air photograph (lake1946, lake1961)

Places are in the camps' own frame, for they lie square to the track: u metres along our line (its own metres from the start, where it is straight, to
67.7 km), v metres east of it. data/navy_camps.json has each building's form and its measures as they were read off the photograph of 1946, the
paved ground, the walks and the trees. See the notes there and in src/navy_camps.cpp for what is measured and what is ASSUMED.
"""
import json, math, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); DATA = os.path.join(ROOT, 'data/navy_camps.json')
KINDS = ['barracks', 'mess', 'dispensary', 'gable', 'drill', 'hall', 'boiler', 'arch', 'shed', 'store', 'vents', 'ring', 'flat', 'gate']      # src/navy_camps.h: the same order
A = np.array([0.0088866, -0.9999605]); B = np.array([0.9999605, 0.0088866]); P0 = np.array([-14381.6512, -30308.4763])      # north along the track, east of it, and u 66000 on our track (x east, z south)
def load(): return json.load(open(DATA))
def save(J):
    def many(v, k): t = [json.dumps(x, separators=(',', ':') if not isinstance(x, dict) else None) for x in v]; return '[\n  ' + ',\n  '.join(','.join(t[i:i + k]) for i in range(0, len(t), k)) + ']'
    out = []
    for k, v in J.items(): out.append(json.dumps(k) + ': ' + (many(v, 1) if k in ('buildings', 'fences') else many(v, 12) if k in ('trees', 'ways_out') else '{"kinds": %s,\n "lines": %s}' % (json.dumps(v['kinds']), many(v['lines'], 8)) if k == 'paved' else json.dumps(v)))
    with open(DATA, 'w') as f: f.write('{' + ',\n'.join(out) + '}\n')
def xz(u, v): u, v = np.asarray(u, float), np.asarray(v, float); return P0 + (u - 66000)[..., None] * A + v[..., None] * B
def uv(p): d = np.asarray(p, float) - P0; return d @ A + 66000, d @ B
# The camps' ground. The survey is of today, and shows the ponds, mounds and running track made since where the barracks stood. Within these outlines
# the ground is taken to have been graded: a slow surface (cubic splines SPAN metres apart) fitted to the survey, what stands far off it left out of the
# fit, running into the survey over the last RIM metres. ASSUMED, but for the lie of the land as a whole and the streets, which are still there.
GROUNDS = [[(66135, -24), (66135, -335), (66610, -392), (66790, -385), (66900, -345), (67560, -362), (67742, -372), (67742, -190), (67690, -150), (67690, -24)],
           [(67800, -24), (67800, -170), (67775, -195), (67775, -338), (68330, -365), (68330, -24)], [(67745, -404), (67745, -772), (68610, -772), (68610, -404)]]
SPAN, RIM = 170.0, 24.0
def splines(t, n):
    t = np.clip(t, 0, n - 1e-9); i = np.floor(t).astype(int); f = t - i; M = np.zeros((len(t), n + 3))
    for k, w in enumerate(((1 - f) ** 3 / 6, (3 * f ** 3 - 6 * f ** 2 + 4) / 6, (-3 * f ** 3 + 3 * f ** 2 + 3 * f + 1) / 6, f ** 3 / 6)): M[np.arange(len(t)), i + k] = w
    return M
def patch(o): o = np.array(o, float); a, b = o.min(0), o.max(0); return a, b, max(1, round((b[0] - a[0]) / SPAN)), max(1, round((b[1] - a[1]) / SPAN))
def sheet(o, u, v): a, b, n, m = patch(o); return (splines((u - a[0]) / (b[0] - a[0]) * n, n)[:, :, None] * splines((v - a[1]) / (b[1] - a[1]) * m, m)[:, None, :]).reshape(len(u), -1)
def within(o, u, v):
    """0 outside an outline and at its rim, 1 from RIM metres inside it"""
    from matplotlib.path import Path
    d = np.full(len(u), 1e9); q = np.array(list(o) + list(o[:1]), float); on = Path(q).contains_points(np.stack([u, v], 1))
    for a, b in zip(q[:-1], q[1:]): e = b - a; t = np.clip(((u - a[0]) * e[0] + (v - a[1]) * e[1]) / (e @ e), 0, 1); d = np.minimum(d, np.hypot(u - a[0] - t * e[0], v - a[1] - t * e[1]))
    t = np.clip(d / RIM, 0, 1); return np.where(on, t * t * (3 - 2 * t), 0)
def graded(la, lo):
    """the camps' ground at latitudes and longitudes, and how far it stands in the survey's place, 0 to 1 (tools/ground_1950.py)"""
    import ic_yard
    x, z = ic_yard.xz(np.ravel(la), np.ravel(lo)); u, v = uv(np.stack([x, z], 1)); h, w = np.zeros(len(u)), np.zeros(len(u))
    for o, c in zip(GROUNDS, load()['ground']):
        e = within(o, u, v); k = e > 0
        if k.any(): h[k] = sheet(o, u[k], v[k]) @ np.array(c); w[k] = e[k]
    return h.reshape(np.shape(la)), w.reshape(np.shape(la))
def places():
    import ic_yard
    p = np.array([xz(*q) for o in GROUNDS for q in o]); a, b = ic_yard.ll(p[:, 0].min(), p[:, 1].max()), ic_yard.ll(p[:, 0].max(), p[:, 1].min()); return (a[1], a[0], b[1], b[0])      # west, south, east, north
def grade():
    from PIL import Image
    import ic_yard
    J = load(); J['ground'] = []; bands = []
    for b in json.load(open(os.path.join(ROOT, 'build/north2/dem_bands.json'))):
        if b['box'][3] > 42.28 and b['box'][1] < 42.33: bands.append((b['box'], np.array(Image.open(os.path.join(ROOT, b['file']))).astype(float)))
    for o in GROUNDS:
        a, b, n, m = patch(o); U, V = np.meshgrid(np.arange(a[0], b[0], 4.0), np.arange(a[1], b[1], 4.0)); k = within(o, U.ravel(), V.ravel()) > 0; u, v = U.ravel()[k], V.ravel()[k]; p = xz(u, v); h = np.full(len(u), np.nan)
        lat, lon = ic_yard.LAT0 - np.degrees(p[:, 1] / ic_yard.RM), ic_yard.LON0 + np.degrees(p[:, 0] / (ic_yard.RN * ic_yard._CL))
        for (w, s, e, t), d in bands: i, j = ((t - lat) / (t - s) * d.shape[0]).astype(int), ((lon - w) / (e - w) * d.shape[1]).astype(int); q = (i >= 0) & (j >= 0) & (i < d.shape[0]) & (j < d.shape[1]) & np.isnan(h); h[q] = d[i[q], j[q]]
        assert not np.isnan(h).any(); X = sheet(o, u, v); P = []
        for i in range(n + 3):                               # (its bending held down a little, so that the corners an outline leaves empty stay quiet)
            for j in range(m + 3):
                for di, dj in ((1, 0), (0, 1)):
                    if di <= i < n + 3 - di and dj <= j < m + 3 - dj: r = np.zeros((n + 3, m + 3)); r[i, j] = -2; r[i - di, j - dj] += 1; r[i + di, j + dj] += 1; P.append(r.ravel())
        P = np.array(P) * math.sqrt(len(u)) * .02; w = np.ones(len(u))
        for _ in range(25): c = np.linalg.lstsq(np.vstack([X * w[:, None], P]), np.concatenate([h * w, np.zeros(len(P))]), rcond=None)[0]; r = h - X @ c; g = max(.15, 1.4826 * np.median(np.abs(r))); w = np.clip(1 - (r / (3.5 * g)) ** 2, 0, 1)
        J['ground'].append(c.round(3).tolist()); print('ground %d by %d spans over %.1f hectares: the survey stands off it by %.2f m (median), as far as %.1f above and %.1f below' % (n, m, len(u) * 16 / 1e4, np.median(np.abs(r)), r.max(), -r.min()))
    save(J)
def rects(b):
    """a building's outline as rectangles u0, u1, v0, v1"""
    f, t = b['form'], b.get('turn', 0); turn = lambda R: [(r[2], r[3], r[0], r[1]) for r in R] if t else R
    if f == 'barracks': p, q = b['at'] if not t else b['at'][::-1]; return turn([(p - 15.5, p + 15.5, q - 26.33, q - 16.27), (p - 15.5, p + 15.5, q + 16.27, q + 26.33), (p - 5.03, p + 5.03, q - 16.27, q + 16.27)])
    if f == 'mess': g = b['lines']; return turn([(x - 5.75, x + 5.75, b['short'] if i == 2 else b['reach'][0], b['reach'][1]) for i, x in enumerate(g)] + [(g[i] + 5.75, g[i + 1] - 5.75, *b['kitchen']) for i in range(4)])
    if f == 'dispensary': p0, p1 = b['reach']; l = b['lines']; w = b['wide'] / 2; return turn([(p0, p1, x - w, x + w) for x in l] + [(b['bar'][0], b['bar'][1], l[0] + w, l[1] - w)])
    if f == 'hall': m, F, s = b['mid'], b['front'], b['faces']; return turn([(m + a, m + c, *sorted((F - s * d, F - s * e))) for a, c, d, e in ((-10.6, 10.6, 0, 57), (10.6, 30.2, 6.6, 23.6), (-30.2, -10.6, 6.6, 23.6), (30.2, 50.3, 6.6, 23.6), (-50.3, -30.2, 6.6, 23.6), (30.4, 46.4, 0, 6.6), (-46.4, -30.4, 0, 6.6))])
    if f == 'shed' and 'cut' in b: u0, u1, v0, v1 = b['box']; cp, cq = b['cut']; return [(u0, u1 - cp, v0, v1), (u1 - cp, u1, v0, v1 - cq)]
    return [tuple(b['box'])] + ([tuple(b['lean'])] if 'lean' in b else [])
def record(b):
    """middle (u, v), half lengths along p and q, turn and measures (metres from the middle) as src/navy_camps.cpp takes them"""
    f, t = b['form'], b.get('turn', 0); R = rects(b); u0, u1, v0, v1 = min(r[0] for r in R), max(r[1] for r in R), min(r[2] for r in R), max(r[3] for r in R); cu, cv = (u0 + u1) / 2, (v0 + v1) / 2; cp, cq = (cv, cu) if t else (cu, cv); hu, hv = (u1 - u0) / 2, (v1 - v0) / 2; d = []
    if f == 'barracks': d = [b['walk']]
    elif f == 'mess': d = [x - cp for x in b['lines']] + [b['reach'][0] - cq, b['reach'][1] - cq, b['short'] - cq, b['kitchen'][0] - cq, b['kitchen'][1] - cq]
    elif f == 'dispensary': d = [(b['reach'][1] - b['reach'][0]) / 2, (b['lines'][1] - b['lines'][0]) / 2, b['wide'] / 2, (b['bar'][1] - b['bar'][0]) / 2, (b['bar'][0] + b['bar'][1]) / 2 - cp, b.get('walk', 1)]
    elif f == 'gable': d = [1 if b.get('ridge', 'u' if hu >= hv else 'v') == 'v' else 0, b.get('eaves', 3.3), b.get('slope', 0.45), (2 if b.get('roof') == 'tar' else 1) if b.get('walls') == 'boards' or b.get('roof') == 'tar' else 0]
    elif f == 'drill':
        x = b['box']; l = b['lean']; x, l = (x, l) if not t else ((x[2], x[3], x[0], x[1]), (l[2], l[3], l[0], l[1])); cp, cq = (x[0] + x[1]) / 2, (x[2] + x[3]) / 2; d = [(x[1] - x[0]) / 2, (x[3] - x[2]) / 2, l[0] - cp, l[1] - cp, l[3] - x[3]]; cu, cv = (cq, cp) if t else (cp, cq)
        hu, hv = ((d[1] + d[4], d[0]) if t else (d[0], d[1] + d[4]))
    elif f == 'hall': d = [b['front'] - cq, b['faces'], 1 if b.get('name') else 0]
    elif f == 'boiler': d = [c for s in b['stacks'] for c in (s[0] - cu, s[1] - cv)]
    elif f == 'shed': d = b.get('cut', [0, 0])
    elif f == 'ring': d = [b['deep']]
    elif f == 'flat': d = [b['high'], 1 if b.get('roof') == 'tar' else 0]
    elif f == 'gate': d = [b['booth'][1] - cv, b['booth'][0] - cu, b['flag'][1] - cv, b['flag'][0] - cu]
    hp, hq = (hv, hu) if t else (hu, hv); return cu, cv, hp, hq, t, d
def main():
    J = load(); rows = []; dims = []
    for b in J['buildings']:
        cu, cv, hp, hq, t, d = record(b); x, z = xz(cu, cv); rows.append((z, x, hp, hq, KINDS.index(b['form']), t, d))
    rows.sort(key=lambda r: r[0]); out = []; T = lambda v: int(round(v * 10))
    for z, x, hp, hq, k, t, d in rows: out.append('{%.2ff,%.2ff,%d,%d,%d,%d,%d,%d}' % (x, z, T(hp), T(hq), k, t, len(d), len(dims))); dims += [T(v) for v in d]
    assert max(map(abs, dims)) < 32768
    with open(os.path.join(ROOT, 'src/gen/navy_camps.cpp'), 'w') as f:
        f.write('// made by tools/navy_camps.py: do not edit\n#include "../navy_camps.h"\nextern const CampRec CAMPS[]; const CampRec CAMPS[] = {\n' + ',\n'.join(','.join(out[i:i + 6]) for i in range(0, len(out), 6)) + '};\nextern const int NCAMPS; const int NCAMPS = %d;\n' % len(out))
        f.write('extern const short CAMP_DIMS[]; const short CAMP_DIMS[] = {' + ','.join(map(str, dims)) + '};\n')
        t = sorted(((*xz(u, v)[::-1], r) for u, v, r in J.get('trees', [])), key=lambda t: t[0]); f.write('extern const float CAMP_TREES[][3]; const float CAMP_TREES[][3] = {' + ','.join('{%.1ff,%.1ff,%.1ff}' % (x, z, r) for z, x, r in t) + '};\nextern const int NCAMP_TREES; const int NCAMP_TREES = %d;\n' % len(t))
        q = []                                               # (each run turned so that its camp lies on the left; a run's own camp is the one whose graded ground it goes round)
        for r in J.get('fences', []):
            c = min((np.mean(o, 0) for o in GROUNDS), key=lambda c: min(np.hypot(*(np.array(p) - c)) for p in r) + 0.5 * np.hypot(*(np.mean(r, 0) - c))); p = xz(*np.array(r, float).T); m = xz(*c)
            if sum((b[0] - a[0]) * (m[1] - a[1]) - (b[1] - a[1]) * (m[0] - a[0]) for a, b in zip(p[:-1], p[1:])) > 0: p = p[::-1]
            q += [(*a, *b) for a, b in zip(p[:-1], p[1:])]
        f.write('extern const float CAMP_FENCE[][4]; const float CAMP_FENCE[][4] = {' + ','.join('{%.1ff,%.1ff,%.1ff,%.1ff}' % e for e in q) + '};\nextern const int NCAMP_FENCE; const int NCAMP_FENCE = %d;\n' % len(q))
    n = {k: sum(b['form'] == k for b in J['buildings']) for k in KINDS}; print('%d buildings: %s' % (len(out), ', '.join('%d %s' % (c, k) for k, c in n.items() if c)))
def ground(n):
    """the camps' paved ground as pieces and edges of the fields' table (tools/trace_fields.py, together): their fields numbered on from n"""
    J = load(); kinds = J['paved']['kinds']; L = np.array(J['paved']['lines'], float); a, b = xz(L[:, 0], L[:, 1]).round(1), xz(L[:, 2], L[:, 3]).round(1); area = np.zeros(len(kinds) + 1); out = []
    for p, q, l, r in zip(a.tolist(), b.tolist(), L[:, 4].astype(int), L[:, 5].astype(int)):
        if p == q: continue
        c = (p[0] * q[1] - q[0] * p[1]) / 2; area[l] += c; area[r] -= c; out.append(p + q + [int(l + n) if l else 0, int(r + n) if r else 0, 0])
    return [[k, 0, round(float(abs(area[i + 1])), 1), 0] for i, k in enumerate(kinds)], out
def check():
    J = load(); R = [(i, r) for i, b in enumerate(J['buildings']) for r in rects(b)]; bad = 0; name = lambda i: '%s %d at (%.0f, %.0f)' % (J['buildings'][i]['form'], i, *record(J['buildings'][i])[:2])
    for a in range(len(R)):
        for c in range(a + 1, len(R)):
            i, p = R[a]; j, q = R[c]; du, dv = min(p[1], q[1]) - max(p[0], q[0]), min(p[3], q[3]) - max(p[2], q[2])
            if du > 0.05 and dv > 0.05: bad += 1; print('  overlap %.1f by %.1f m: %s and %s' % (du, dv, name(i), name(j)))
    sys.path.insert(0, os.path.join(ROOT, 'tools')); import trace_fields as T; from scipy.spatial import cKDTree
    roads, blds, rows = T.world()[0]; line = np.load(os.path.join(ROOT, 'build/route_line.npy')); rail = np.vstack([line] + [T.dens(np.array([rows[a, :2], rows[int(n), :2]]), 5.0) for a, n in enumerate(rows[:, 2]) if n >= 0]); K = cKDTree(rail)
    P = [(T.dens(np.asarray(p, float), 2.0), w / 2, k) for p, w, k in roads if k <= 3]; Q = cKDTree(np.vstack([p for p, _, _ in P])); W = np.concatenate([np.full(len(p), w) for p, w, _ in P]); C = cKDTree(np.array([np.mean(b, 0) for b in blds])); out = set(J.get('later_buildings', []))
    for i, r in R:
        g = np.array([[u, v] for u in np.linspace(r[0], r[1], 9) for v in np.linspace(r[2], r[3], 9)]); e = xz(g[:, 0], g[:, 1]); d = K.query(e)[0].min(); dr, k = Q.query(e); m = (dr - W[k]).min()
        if d < 6: bad += 1; print('  %.1f m from a track: %s' % (d, name(i)))
        if m < 1.0: bad += 1; print('  %.1f m from a street\'s edge: %s' % (m, name(i)))
        for j in C.query_ball_point(e.mean(0), 80):
            uu, vv = uv(blds[j]); 
            if ((uu > r[0] - .5) & (uu < r[1] + .5) & (vv > r[2] - .5) & (vv < r[3] + .5)).any(): bad += 1; print('  one of the scene\'s buildings (%d) in it: %s' % (j, name(i)))
    print('faults: %d' % bad); return bad
def draw(u0, u1, v0, v1, out, src='lake1946'):
    from PIL import Image, ImageDraw
    from scipy import ndimage as nd
    sys.path.insert(0, os.path.join(ROOT, 'tools')); import air_photos as P, find_missing as F
    K = min(1700 / (u1 - u0), 1700 / (v1 - v0)); U, V = np.meshgrid(np.arange(u0, u1, 1 / K), np.arange(v0, v1, 1 / K)); q = xz(U, V); ll = F.latlon(q.reshape(-1, 2)); gx, gy = P.pixel(ll[:, 0], ll[:, 1]); im = np.zeros(len(gx), np.float32); I, L = np.floor(gx / P.N).astype(int), np.floor(gy / P.N).astype(int)
    for i, j in set(zip(I.tolist(), L.tolist())):
        t = P.tile(src, i, -(j + 1))
        if t is not None: m = (I == i) & (L == j); im[m] = nd.map_coordinates(np.asarray(t, np.float32), [gy[m] - j * P.N - .5, gx[m] - i * P.N - .5], order=1, mode='nearest')
    im = im.reshape(U.shape); lo, hi = np.percentile(im[im > 0], [.5, 99.5]); I = Image.fromarray(np.clip((im - lo) / (hi - lo) * 255, 0, 255).astype('uint8')).convert('RGB'); D = ImageDraw.Draw(I); J = load()
    for a, b, c, d, l, r in J.get('paved', {}).get('lines', []): D.line(((a - u0) * K, (b - v0) * K, (c - u0) * K, (d - v0) * K), fill=(80, 170, 255) if l != r else (60, 90, 120))
    for r in J.get('fences', []): D.line([((u - u0) * K, (v - v0) * K) for u, v in r], fill=(120, 255, 90), width=2)
    for u, v, r in J.get('trees', []): D.ellipse(((u - r - u0) * K, (v - r - v0) * K, (u + r - u0) * K, (v + r - v0) * K), outline=(255, 220, 0))
    for b in J['buildings']:
        for r in rects(b): D.rectangle(((r[0] - u0) * K, (r[2] - v0) * K, (r[1] - u0) * K, (r[3] - v0) * K), outline=(255, 60, 40))
    I.save(out, quality=90); print(out, I.size)
if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['check']: sys.exit(1 if check() else 0)
    elif a[:1] == ['grade']: grade()
    elif a[:1] == ['draw']: draw(*map(float, a[1:5]), a[5], *a[6:7])
    else: main()
