"""Ground that a period air photograph shows built up and on which the scene has no building.

  python3 tools/find_missing.py roofs                     how sure each photograph of 1956 is of a roof, on a 6 m grid (the others have theirs: tools/photo_survey.py)
  python3 tools/find_missing.py find [from mile] [to]     the places, by mile -> build/missing.json, and a list
  python3 tools/find_missing.py draw <from> <to> <left> <right> <out.jpg>   the photograph straightened along the track (miles from left to right, metres right of it going
                                                          north from top to bottom), the scene's buildings in cyan, its streets yellow, what is missing in red

tools/build_photo_blocks.py filled the empty ground once, on lots beside today's streets and only where the photograph was very sure: it put back about half of the
buildings hidden from it. This tool builds nothing. It lists every place with roofs and no building, so that nothing goes unseen; what stands there is then read by eye.
Roofs are learned from dated buildings (tools/photo_survey.py); the 1956 frames are read with what was learned on the photograph of 1951, which is like them.
"""
import json, math, os, pickle, sys
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import trace_fields as T, air_photos as A, photo_survey as S
AIR = os.path.join(ROOT, 'build/air'); META = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); CL = math.cos(math.radians(META['lat0'])); GRID, REACH = 6.0, 1000.0
SURE = {'cook1938': 0.72, 'lake1946': 0.62, 'mke1951': 0.62, 'wis1956': 0.62}      # what counts as a roof: the older and coarser the photograph the more is asked
L = np.load(os.path.join(ROOT, 'build/route_line.npy')); G = np.gradient(L, axis=0); G /= np.hypot(*G.T)[:, None]; R = np.stack([-G[:, 1], G[:, 0]], 1); TREE = cKDTree(L)
def latlon(xz): return np.stack([META['lat0'] + np.degrees(-xz[:, 1] / META['RM']), META['lon0'] + np.degrees(xz[:, 0] / (META['RN'] * CL))], 1)
def beside(q): q = np.asarray(q, float).reshape(-1, 2); k = TREE.query(q)[1]; e = q - L[k]; return (k * 5 + (e * G[k]).sum(1)) / 1609.344, (e * R[k]).sum(1)
def at(mile, lat): s = np.asarray(mile) * 1609.344 / 5; i = np.clip(s.astype(int), 0, len(L) - 2); f = (s - i)[:, None]; return L[i] * (1 - f) + L[i + 1] * f + R[i] * np.asarray(lat)[:, None]
def source(mile): return 'cook1938' if mile < 29.934 else 'lake1946' if mile < 54.913 else 'wis1956' if mile < 79.753 else 'mke1951'
def frames(): return [f[:-5] for f in sorted(os.listdir(os.path.join(AIR, 'wis1956'))) if f.startswith('X') and f.endswith('.json')]
def roofs():
    """the 1956 frames' roof maps"""
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None; m = pickle.load(open(os.path.join(AIR, 'scores/mke1951.pkl'), 'rb'))['ground']
    for f in frames():
        a = np.asarray(Image.open(os.path.join(AIR, 'wis1956', f + '.jpg')).convert('L')).astype(np.float32); a = np.where(a < 2, np.nan, a); N, P = S.N, S.PAD; h, w = a.shape; out = np.zeros((h // S.G + 1, w // S.G + 1), np.uint8)
        a = np.where(np.isnan(a), np.nanmedian(a), a); b = np.pad(a, ((P, P + N), (P, P + N)), mode='reflect' if min(h, w) > P + N else 'edge')
        for y in range(0, h, N):
            for x in range(0, w, N):
                c = S.ctx_maps(b[y:y + N + 2 * P, x:x + N + 2 * P]); p = m.predict_proba(c.reshape(-1, c.shape[-1]))[:, 1].reshape(c.shape[:2]); t = out[y // S.G:y // S.G + p.shape[0], x // S.G:x // S.G + p.shape[1]]; t[:] = (p[:t.shape[0], :t.shape[1]] * 255).astype(np.uint8)
        os.makedirs(os.path.join(AIR, 'roof/wis1956'), exist_ok=True); np.save(os.path.join(AIR, 'roof/wis1956', f + '.npy'), out); print(f, out.shape, 'roofed %.1f %%' % (100 * (out > 158).mean()), flush=True)
_T = {}
def tile(src, name):
    if (src, name) not in _T: p = os.path.join(AIR, 'roof', src, name + '.npy'); _T[src, name] = np.load(p) if os.path.exists(p) else None
    return _T[src, name]
def roofed(xz, src):
    """how sure the photograph is of a roof at places (x, z), 0 to 1; -1 where there is none"""
    out = np.full(len(xz), -1.0)
    if src == 'wis1956':
        for f in frames():
            j = json.load(open(os.path.join(AIR, 'wis1956', f + '.json'))); t = tile(src, f); r = ((xz[:, 1] - j['z0']) / j['px'] / S.G).astype(int); c = ((xz[:, 0] - j['x0']) / j['px'] / S.G).astype(int); k = (out < 0) & (r >= 0) & (r < t.shape[0] - 1) & (c >= 0) & (c < t.shape[1] - 1); out[k] = t[r[k], c[k]] / 255.0
        return out
    ll = latlon(xz); gx, gy = A.pixel(ll[:, 0], ll[:, 1]); I, J = np.floor(gx / A.N).astype(int), np.floor(gy / A.N).astype(int)
    for i, j in set(zip(I.tolist(), J.tolist())):
        t = tile(src, '%d_%d' % (i, -(j + 1)))
        if t is not None: m = (I == i) & (J == j); out[m] = t[np.minimum(((gy[m] - j * A.N) / 10).astype(int), 99), np.minimum(((gx[m] - i * A.N) / 10).astype(int), 99)] / 255.0
    return out
def woods(xz, mile):
    """does the trace of the fields have a wood there?"""
    out = np.zeros(len(xz), bool)
    for st in T.STRETCHES:
        m = (mile >= st[0]) & (mile < st[1]); p = os.path.join(ROOT, 'build/fields', T.name_of(st))
        if not m.any() or not os.path.exists(p + '.npz'): continue
        z = np.load(p + '.npz'); F = z['F']; fl = json.load(open(p + '.json'))['fields']; w = np.array([False] + [f[0] == 'woods' for f in fl]); c, s = math.cos(float(z['th'])), math.sin(float(z['th'])); u = (xz[m] - z['cen']) @ np.array([[c, -s], [s, c]]); i = np.round((u - [float(z['U0']), float(z['V0'])]) / T.P - .5).astype(int)
        k = (i[:, 0] >= 0) & (i[:, 0] < F.shape[1]) & (i[:, 1] >= 0) & (i[:, 1] < F.shape[0]); v = np.zeros(len(i), int); v[k] = F[i[k, 1], i[k, 0]]; out[m] = w[np.clip(v, 0, len(w) - 1)]
    return out
def scene():
    import farmsteads
    (roads, blds, rows), _, _, areas = T.world(); q = np.vstack([T.dens(np.vstack([b, b[:1]]), 4.0) for b in blds] + [T.dens(np.vstack([r, r[:1]]), 4.0) for r in (farmsteads.rect(b) for f in farmsteads.farms() for b in f['buildings'] if b['kind'] != 'tree')])
    rd = np.vstack([np.c_[T.dens(p, 5.0), np.full(len(T.dens(p, 5.0)), w / 2)] for p, w, k in roads if k <= 3]); tr = np.vstack([T.dens(rows[[a, int(n)], :2], 5.0) for a, n in enumerate(rows[:, 2]) if n >= 0]); return roads, blds, cKDTree(q), cKDTree(rd[:, :2]), rd[:, 2], cKDTree(np.vstack([tr, L]))
def find(m0, m1):
    roads, blds, KB, KR, RW, KT = scene(); found = []; step = GRID / 1609.344
    for a in np.arange(m0, m1, 1.0):
        b = min(a + 1.0, m1); M, Y = np.meshgrid(np.arange(a, b, step), np.arange(-REACH, REACH + 1, GRID), indexing='ij'); xz = at(M.ravel(), Y.ravel()); src = source((a + b) / 2); p = roofed(xz, src); ok = p > SURE[src]; i = np.flatnonzero(ok)
        if len(i): d, k = KR.query(xz[i]); ok[i] = (KB.query(xz[i])[0] > 9) & (d > RW[k] + 3) & (KT.query(xz[i])[0] > 8) & ~woods(xz[i], M.ravel()[i])
        g = ok.reshape(M.shape); g = nd.binary_opening(g, np.ones((2, 1))) | nd.binary_opening(g, np.ones((1, 2))); l, n = nd.label(nd.binary_dilation(g, iterations=4))
        for j, sl in enumerate(nd.find_objects(l), 1):
            c = (l[sl] == j) & g[sl]; ar = c.sum() * GRID * GRID
            if ar < 200: continue
            y, x = Y[sl][c], M[sl][c]; found.append({'mile': [round(float(x.min()), 3), round(float(x.max()), 3)], 'lat': [round(float(y.min())), round(float(y.max()))], 'near': round(float(np.abs(y).min())), 'roof': round(float(ar)), 'source': src})
    json.dump(found, open(os.path.join(ROOT, 'build/missing.json'), 'w'))
    print('%d places, %.1f ha of roofs with no building of the scene; within 300 m of the track %d places, %.1f ha' % (len(found), sum(f['roof'] for f in found) / 1e4, sum(f['near'] < 300 for f in found), sum(f['roof'] for f in found if f['near'] < 300) / 1e4)); return found
def draw(m0, m1, l0, l1, out, width=1500, high=950):
    from PIL import Image, ImageDraw
    roads, blds, KB, KR, RW, KT = scene(); s0, s1 = m0 * 1609.344, m1 * 1609.344; k = min(width / (s1 - s0), high / (l1 - l0)); W, H = int((s1 - s0) * k), int((l1 - l0) * k); X, Y = np.meshgrid((s0 + (np.arange(W) + .5) / k) / 1609.344, l0 + (np.arange(H) + .5) / k); xz = at(X.ravel(), Y.ravel()); st = next(s for s in T.STRETCHES if s[0] <= (m0 + m1) / 2 <= s[1])
    b = (int(xz[:, 0].min()) - 2, int(xz[:, 0].max()) + 3, int(xz[:, 1].min()) - 2, int(xz[:, 1].max()) + 3); im = T.photo(b, st[2]).astype(float); v = im[im > 0]; lo, hi = np.percentile(v, [1, 99]); g = np.clip((nd.map_coordinates(im, [xz[:, 1] - b[2] - .5, xz[:, 0] - b[0] - .5], order=1) - lo) / (hi - lo) * 255, 0, 255).reshape(H, W).astype('uint8')
    I = Image.fromarray(g).convert('RGB'); D = ImageDraw.Draw(I); to = lambda q: [((m * 1609.344 - s0) * k, (y - l0) * k) for m, y in zip(*beside(q))]
    for q, w, kd in roads:
        m, y = beside(q)
        if kd <= 3 and ((m > m0 - .1) & (m < m1 + .1) & (y > l0 - 100) & (y < l1 + 100)).any() and np.ptp(m) < 1: D.line(to(q), fill=(230, 200, 0))
    c = np.array([q.mean(0) for q in blds]); m, y = beside(c)
    for j in np.flatnonzero((m > m0) & (m < m1) & (y > l0) & (y < l1)): D.polygon(to(blds[j]), outline=(0, 230, 255))
    f = os.path.join(ROOT, 'build/missing.json')
    for e in json.load(open(f)) if os.path.exists(f) else []: D.rectangle([((e['mile'][0] * 1609.344 - s0) * k - 3, (e['lat'][0] - l0) * k - 3), ((e['mile'][1] * 1609.344 - s0) * k + 3, (e['lat'][1] - l0) * k + 3)], outline=(255, 50, 50))
    D.rectangle((0, 0, 470, 14), fill=(0, 0, 0)); D.text((3, 2), '%.2f to %.2f mi (left to right), %+.0f to %+.0f m (top to bottom)  %s' % (m0, m1, l0, l1, st[2]), fill=(255, 255, 0)); I.save(out, quality=88); print(out, I.size)
if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['roofs']: roofs()
    elif a[:1] == ['find']:
        for f in sorted(find(*(float(v) for v in (a[1:3] if len(a) > 2 else (18.7, 88.7)))), key=lambda f: f['mile'][0]):
            if f['near'] < 400 or f['roof'] > 1500: print('  %.2f-%.2f mi, %+d to %+d m: %d sq m of roof  %s' % (*f['mile'], *f['lat'], f['roof'], f['source']))
    elif a[:1] == ['draw']: draw(*(float(v) for v in a[1:5]), a[5])
    else: print(__doc__)
