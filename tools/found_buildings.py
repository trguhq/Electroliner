"""Buildings that stood along the line in 1950 and that the scene lacks, read off the period air photographs: data/found_1950.json.

  python3 tools/found_buildings.py sheet <mile> <lat> <half> <out.jpg> [photograph]     a picture of the place, north up, 2 x half metres across (100 gives 8 pixels a metre), ticks every
                                         10 m from its middle: east +, south +. The scene's own buildings cyan, streets yellow, tracks white
  python3 tools/found_buildings.py propose <mile> <lat> <half> <name>                    what looks like a roof there and is none of the scene's, as lines to be checked by eye and corrected
  python3 tools/found_buildings.py lay <readings.txt> <out prefix> [names ...]           every outline moved to the edges of its roof, checked, and drawn numbered on its sheet; <out prefix>.json
  python3 tools/found_buildings.py add <readings.json> ...                               readings put into the data file (those already there within 4 m of a new one give way)
  python3 tools/found_buildings.py check                                                 the data file: nothing on a street, a track, one of the scene's buildings or one another

A readings file has places and what stands in them, in the sheet's own metres:
  site <name> <mile> <lat> <half> [photograph]
  <type> <storeys> <east> <south> <length>x<width> <ew|ns|degrees> [keep]               ew, ns: the way the long side lies; degrees: from east towards south; keep: do not move it to the photograph
types: house, apartment, store, flat, industrial, garage, civic, office, loft (as tools/build_scene.py takes them). # begins a comment.
mile and lat are the scene's own: miles along our line from Chicago, metres right of our track going north. (tools/find_missing.py lists where to look.)
"""
import json, math, os, sys
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import find_missing as F, trace_fields as T, air_photos as A, farmsteads as Y
DATA = os.path.join(ROOT, 'data/found_1950.json'); TYPES = ('house', 'apartment', 'store', 'flat', 'industrial', 'garage', 'civic', 'office', 'loft')
_S = []
def scene():
    if not _S:
        roads, blds, rows = T.world()[0]; own = [Y.rect(b) for f in Y.load()['farms'] for b in f['buildings']] ; c = os.path.join(ROOT, 'data/navy_camps.json')
        if os.path.exists(c): import navy_camps as N; own += [N.xz([r[0], r[1], r[1], r[0]], [r[2], r[2], r[3], r[3]]) for b in N.load()['buildings'] for r in N.rects(b)]
        B = [np.asarray(b, float) for b in blds] + own; q = [T.dens(np.asarray(p, float), 2.0) for p, w, k in roads if k <= 3]; h = np.concatenate([np.full(len(a), w / 2) for a, (p, w, k) in zip(q, [r for r in roads if r[2] <= 3])])
        rail = np.vstack([T.dens(np.array([rows[a, :2], rows[int(n), :2]]), 4.0) for a, n in enumerate(rows[:, 2]) if n >= 0] + [F.L]); _S.append((roads, B, cKDTree(np.array([b.mean(0) for b in B])), cKDTree(np.vstack(q)), h, cKDTree(rail)))
    return _S[0]
def photograph(mile): return 'mke1951' if mile >= 79.753 else 'wis1956' if mile >= 54.913 else 'lake1946' if mile >= 29.934 else 'cook1938'
def grab(X, Z, src):
    """the photograph at places of the world, 0 where there is none"""
    if src == 'wis1956':                                     # (its frames: the ones the fields of that stretch were traced from)
        k = int(np.argmin(np.hypot(F.L[:, 0] - X.mean(), F.L[:, 1] - Z.mean()))) * 5 / 1609.344; src = next((q[2] for q in T.STRETCHES if q[0] <= k < q[1]), T.STRETCHES[0][2])
    if src not in A.SOURCES:
        b = (int(X.min()) - 3, int(X.max()) + 4, int(Z.min()) - 3, int(Z.max()) + 4); im = T.photo(b, next((s[2] for s in T.STRETCHES if src in s[2]), src)).astype(np.float32); return nd.map_coordinates(im, [Z - b[2] - .5, X - b[0] - .5], order=1)
    ll = F.latlon(np.stack([X.ravel(), Z.ravel()], 1)); gx, gy = A.pixel(ll[:, 0], ll[:, 1]); o = np.zeros(len(gx), np.float32); I, J = np.floor(gx / A.N).astype(int), np.floor(gy / A.N).astype(int)
    for i, j in set(zip(I.tolist(), J.tolist())):
        t = A.tile(src, i, -(j + 1))
        if t is not None: m = (I == i) & (J == j); o[m] = nd.map_coordinates(np.asarray(t, np.float32), [gy[m] - j * A.N - .5, gx[m] - i * A.N - .5], order=1, mode='nearest')
    return o.reshape(X.shape)
def middle(mile, lat): return F.at(np.array([mile]), np.array([lat]))[0]
def lie_of(p):
    """the way the nearest street runs, 0 to 90 degrees from east towards south"""
    roads, _, _, KR, _, _ = scene(); d, k = KR.query(p, k=2)
    if d[0] > 160: return 0.5
    a = KR.data[k[1]] - KR.data[k[0]]; return math.degrees(math.atan2(a[1], a[0])) % 90
def fit(b, src, reach=3.0):
    """a reading moved by up to 3 m, and its sides by up to 2, to where the photograph changes most along its four sides"""
    r = math.radians(b['way']); e = np.array([math.cos(r), math.sin(r)]); n = np.array([-e[1], e[0]]); q = .5; l, w = b['length'], b['width']; ho, hw = l / 2 + 7, w / 2 + 7; s = np.arange(-ho, ho + .01, q); t = np.arange(-hw, hw + .01, q); S, U = np.meshgrid(s, t)
    im = nd.gaussian_filter(grab(b['x'] + S * e[0] + U * n[0], b['z'] + S * e[1] + U * n[1], src), 1.0); gs, gt = np.gradient(im, axis=1), np.gradient(im, axis=0); best = None; I = lambda p, o: int(round((p + o) / q)); cs = np.cumsum(np.vstack([np.zeros(gs.shape[1]), gs]), 0); ct = np.cumsum(np.hstack([np.zeros((gt.shape[0], 1)), gt]), 1)
    for ds in np.arange(-reach, reach + .01, .5):
        for dt in np.arange(-reach, reach + .01, .5):
            for dl in (-2, -1, 0, 1, 2):
                for dw in (-1.5, -.75, 0, .75, 1.5):
                    i0, i1, j0, j1 = I(ds - (l + dl) / 2, ho), I(ds + (l + dl) / 2, ho), I(dt - (w + dw) / 2, hw), I(dt + (w + dw) / 2, hw)
                    if w + dw < 4 or i0 < 1 or j0 < 1 or i1 >= len(s) - 1 or j1 >= len(t) - 1: continue
                    f = sorted((abs(cs[j1 + 1, i0] - cs[j0, i0]) / (j1 + 1 - j0), abs(cs[j1 + 1, i1] - cs[j0, i1]) / (j1 + 1 - j0), abs(ct[j0, i1 + 1] - ct[j0, i0]) / (i1 + 1 - i0), abs(ct[j1, i1 + 1] - ct[j1, i0]) / (i1 + 1 - i0))); m = max(sum(f) / 4, .5)
                    v = f[0] * 1.5 + f[1] * 1.2 + f[2] + f[3] * .7 - .06 * (ds * ds + dt * dt) * m - .12 * (abs(dl) + abs(dw)) * m
                    if best is None or v > best[0]: best = (v, ds, dt, dl, dw)
    if best is None: return b
    _, ds, dt, dl, dw = best; return dict(b, x=b['x'] + ds * e[0] + dt * n[0], z=b['z'] + ds * e[1] + dt * n[1], length=l + dl, width=w + dw)
def faults(b, others=()):
    """what is wrong with where a building stands"""
    roads, B, KB, KR, H, KT = scene(); o = Y.rect(b); c = o.mean(0); r = np.hypot(*(o - c).T).max(); e = np.vstack([p + (q - p) * t for p, q in zip(o, np.roll(o, -1, axis=0)) for t in np.linspace(0, 1, 8)[:, None]]); out = []; d, k = KR.query(e); g = (d - H[k]).min()
    if g < 1.5: out.append('%.1f m from a street\'s edge' % g)
    t = KT.query(e)[0].min()
    if t < 8: out.append('%.0f m from a track' % t)
    if any(Y.apart(o, B[i]) <= 0 for i in KB.query_ball_point(c, r + 60) if np.hypot(*(np.asarray(B[i], float).mean(0) - c)) > 0.5): out.append('runs into a building the scene has')      # (one of the scene's in the very same place is itself)
    if any(np.hypot(b['x'] - q['x'], b['z'] - q['z']) < r + 40 and Y.apart(o, Y.rect(q)) <= 0 for q in others if q is not b): out.append('runs into another of these')
    return out
def picture(mile, lat, half, src, recs=(), px=None):
    from PIL import Image, ImageDraw
    px = px or min(8.0, 1600 / (2 * half)); c = middle(mile, lat); N = int(2 * half * px); X, Z = np.meshgrid(c[0] - half + (np.arange(N) + .5) / px, c[1] - half + (np.arange(N) + .5) / px); im = grab(X, Z, src); v = im[im > 0]
    lo, hi = np.percentile(v, [.7, 99.3]) if len(v) > 100 else (0, 255); I = Image.fromarray(np.clip((im - lo) / max(hi - lo, 1) * 255, 0, 255).astype('uint8')).convert('RGB'); D = ImageDraw.Draw(I); to = lambda q: [((x - c[0] + half) * px, (z - c[1] + half) * px) for x, z in np.asarray(q, float)]
    roads, B, KB, KR, H, KT = scene()
    for p, w, k in roads:
        if k <= 3 and (np.abs(np.asarray(p, float) - c).max(1) < half + 400).any(): D.line(to(p), fill=(235, 200, 0), width=1)
    for i in KB.query_ball_point(c, half * 1.5): D.polygon(to(B[i]), outline=(0, 230, 255))
    for i in KT.query_ball_point(c, half * 1.45): x, y = to([KT.data[i]])[0]; D.point((x, y), fill=(255, 255, 255))
    for i, (b, bad) in enumerate(recs): D.polygon(to(Y.rect(b)), outline=(255, 60, 60) if bad else (60, 255, 90)); x, y = to([[b['x'], b['z']]])[0]; D.text((x - 5, y - 5), str(i + 1), fill=(255, 60, 60) if bad else (60, 255, 90))
    for q in range(-int(half // 10) * 10, int(half) + 1, 10):
        p = (q + half) * px; L = 14 if q % 50 == 0 else 6; D.line((p, 0, p, L), fill=(255, 230, 0)); D.line((0, p, L, p), fill=(255, 230, 0)); D.line((N - L, p, N, p), fill=(255, 230, 0)); D.line((p, N - L, p, N), fill=(255, 230, 0))
        if q % 50 == 0 or half <= 110 and q % 20 == 0: D.text((p + 2, 12), str(q), fill=(255, 230, 0)); D.text((15, p - 5), str(q), fill=(255, 230, 0))
    D.rectangle((0, N - 13, 520, N), fill=(0, 0, 0)); D.text((3, N - 12), '%.3f mi, %+.0f m  %s  north up; middle x %.1f z %.1f' % (mile, lat, src, *c), fill=(0, 255, 255)); return I
def propose(mile, lat, half, src=None):
    """rectangles with strong edges all round on ground the photograph takes for roofed and the scene leaves empty"""
    src = src or photograph(mile); c = middle(mile, lat); th = lie_of(c); r = math.radians(th); e = np.array([math.cos(r), math.sin(r)]); n = np.array([-e[1], e[0]]); q = .5; R = half * 1.42; s = np.arange(-R, R, q); S, U = np.meshgrid(s, s); X, Z = c[0] + S * e[0] + U * n[0], c[1] + S * e[1] + U * n[1]
    raw = grab(X, Z, src); im = nd.gaussian_filter(raw, 1.0); loc = np.sqrt(nd.gaussian_filter((im - nd.gaussian_filter(im, 30)) ** 2, 30)) + 2; gs, gt = np.gradient(im, axis=1) / loc, np.gradient(im, axis=0) / loc; p = F.roofed(np.stack([X[::4, ::4].ravel(), Z[::4, ::4].ravel()], 1), src).reshape(X[::4, ::4].shape); p = nd.zoom(p, 4, order=1)[:X.shape[0], :X.shape[1]]; found = []
    for L, W in ((9, 7.5), (11, 8), (13, 8.5), (16, 9.5), (20, 12), (7, 6), (28, 14), (40, 18)):
        for l, w in ((L, W), (W, L)):
            a, b = int(l / 2 / q), int(w / 2 / q); vs = np.abs(nd.uniform_filter1d(gs, 2 * b + 1, axis=0)); hs = np.abs(nd.uniform_filter1d(gt, 2 * a + 1, axis=1)); f = np.stack([np.roll(vs, a, 1), np.roll(vs, -a, 1), np.roll(hs, b, 0), np.roll(hs, -b, 0)]); f.sort(0); sc = f[0] * 1.5 + f[1] * 1.2 + f[2] + f[3] * .7
            sd = np.sqrt(np.maximum(nd.uniform_filter(im * im, (2 * b - 1, 2 * a - 1)) - nd.uniform_filter(im, (2 * b - 1, 2 * a - 1)) ** 2, 0)) / loc; v = sc - .10 * sd + .20 * np.clip(p, 0, 1); pk = (v == nd.maximum_filter(v, 9)) & (p > .35) & (f[0] > .035) & (raw > 0); j, i = np.nonzero(pk); found += [(v[y, x], x, y, l, w) for y, x in zip(j, i)]
    found.sort(reverse=True); out = []
    for v, x, y, l, w in found:
        if v < .75 or len(out) >= 40: break
        P = c + s[x] * e + s[y] * n
        if np.abs(P - c).max() > half: continue
        b = {'type': 'house', 'levels': 2, 'x': float(P[0]), 'z': float(P[1]), 'way': th if l >= w else th + 90, 'length': float(max(l, w)), 'width': float(min(l, w))}; b = fit(b, src, 1.5)
        if b['length'] * b['width'] < 55: b['type'] = 'garage'; b['levels'] = 1
        if b['length'] * b['width'] > 330: b['type'] = 'flat'; b['levels'] = 1
        if not faults(b, out): b['v'] = v; out.append(b)
    return c, th, out
def readings(path):
    sites = []
    for l in open(path):
        l = l.split('#')[0].split()
        if not l: continue
        if l[0] == 'site': sites.append((l[1], float(l[2]), float(l[3]), float(l[4]), l[5] if len(l) > 5 else photograph(float(l[2])), [])); continue
        assert l[0] in TYPES, l; a, w = map(float, l[4].lower().split('x')); g = 0.0 if l[5] == 'ew' else 90.0 if l[5] == 'ns' else float(l[5])
        if w > a: a, w, g = w, a, g + 90
        sites[-1][5].append(({'type': l[0], 'levels': int(l[1]), 'x': float(l[2]), 'z': float(l[3]), 'way': g, 'length': a, 'width': w}, 'keep' in l[6:]))
    return sites
def lay(path, prefix, only=()):
    out = []; n = bad = 0; every = []
    for name, mile, lat, half, src, B in readings(path):
        c = middle(mile, lat); th = lie_of(c); th = th if th < 45 else th - 90; R = []
        for b, keep in B:
            b = dict(b, x=c[0] + b['x'], z=c[1] + b['z'], way=b['way'] + (th if b['way'] in (0.0, 90.0, 180.0) else 0)); b = b if keep else fit(b, src); R.append({k: (round(float(v), 2) if isinstance(v, (float, np.floating)) else v) for k, v in b.items()})
        every += R; recs = [(b, faults(b, every)) for b in R]; n += len(R)
        for i, (b, f) in enumerate(recs):
            if f: bad += 1; print('  %s %d: %s' % (name, i + 1, '; '.join(f)))
        out.append({'place': name, 'mile': mile, 'photograph': src, 'buildings': R})
        if not only or name in only: picture(mile, lat, half, src, recs).save('%s%s.jpg' % (prefix, name), quality=88)
    json.dump({'places': out}, open(prefix + '.json', 'w')); print('%d places, %d buildings, %d with a fault; %s.json' % (len(out), n, bad, prefix))
def save(J):
    """the file with one building, street or list a line, every part of it kept"""
    one = lambda p: '{"place": %s, "mile": %s, "photograph": %s, "buildings": [\n  ' % tuple(json.dumps(p[k]) for k in ('place', 'mile', 'photograph')) + ',\n  '.join(json.dumps(b) for b in p['buildings']) + ']}'
    with open(DATA, 'w') as f:
        f.write('{"note": ' + json.dumps(NOTE) + ',\n"streets": [\n' + ',\n'.join(json.dumps(s) for s in J.get('streets', [])) + '],\n"ways_out": ' + json.dumps(J.get('ways_out', [])) + ',\n"ways_out_note": ' + json.dumps(J.get('ways_out_note', '')) + ',\n"parts": ' + json.dumps(J.get('parts', [])) + ',\n"streets_kept": ' + json.dumps(J.get('streets_kept', [])) + ',\n"stand_ins_out": ' + json.dumps(J.get('stand_ins_out', [])) + ',\n"not_bridges": ' + json.dumps(J.get('not_bridges', []))
                + ',\n"clear": [\n' + ',\n'.join(json.dumps(c) for c in J.get('clear', [])) + ']'
                + ',\n"places": [\n' + ',\n'.join(one(p) for p in J['places']) + ']}\n')
def add(files):
    J = json.load(open(DATA)) if os.path.exists(DATA) else {'places': []}; new = [p for f in files for p in json.load(open(f))['places'] if p['buildings']]; K = cKDTree(np.array([[b['x'], b['z']] for p in new for b in p['buildings']]))
    for p in J['places']: p['buildings'] = [b for b in p['buildings'] if K.query([b['x'], b['z']])[0] > 4]
    J['places'] = sorted([p for p in J['places'] if p['buildings']] + new, key=lambda p: p['mile']); save(J)
    print('%d places, %d buildings' % (len(J['places']), sum(len(p['buildings']) for p in J['places'])))
NOTE = ('Buildings that stood along the line about 1950 and that the scene had none of, read off the period air photographs by eye (cook1938, lake1946, wis1956, mke1951) and fitted to the edges of their roofs: middle (x east, z south, metres), length, width, '
        'the way the length lies (degrees from east towards south). Types and storeys by size, shadow and roof: ASSUMED. See tools/found_buildings.py.')
def check():
    J = json.load(open(DATA)); B = [b for p in J['places'] for b in p['buildings']]; bad = 0; K = cKDTree(np.array([[b['x'], b['z']] for b in B]))
    for b in B:
        f = faults(b, [B[i] for i in K.query_ball_point([b['x'], b['z']], 90)])
        if f: bad += 1; print('  %s at (%.0f, %.0f): %s' % (b['type'], b['x'], b['z'], '; '.join(f)))
    print('%d buildings, %d with a fault' % (len(B), bad)); return bad
if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['sheet']: m = float(a[1]); I = picture(m, float(a[2]), float(a[3]), a[5] if len(a) > 5 else photograph(m)); I.save(a[4], quality=88); print(a[4], I.size)
    elif a[:1] == ['propose']:
        c, th, B = propose(*map(float, a[1:4])); print('site %s %s %s %s' % (a[4], a[1], a[2], a[3]))
        for b in B: print('%s %d %.1f %.1f %.1fx%.1f %.1f   # %.2f' % (b['type'], b['levels'], b['x'] - c[0], b['z'] - c[1], b['length'], b['width'], b['way'], b['v']))
    elif a[:1] == ['lay']: lay(a[1], a[2], a[3:])
    elif a[:1] == ['add']: add(a[1:])
    elif a[:1] == ['check']: sys.exit(1 if check() else 0)
    else: print(__doc__)
