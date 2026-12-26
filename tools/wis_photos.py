"""The air photographs of August 1956 along our line in Kenosha and Racine Counties, fitted to the map.

  python3 tools/wis_photos.py [frame ...]        fetch, fit and keep the frames (all those along the line, or the ones named)

The Wisconsin Historic Aerial Image Finder (State Cartographer's Office and Robinson Map Library, University of Wisconsin-Madison; free to use) has the
Department of Agriculture's frames as they were taken, 1:20,000, each set down at about its middle only. Here each is fitted to the roads of the map and
to our own track: first the shift, turn and scale that lay the map's roads best on the light lines of the photograph, then place by place, and through the
places that agree a plane-to-plane fit (eight figures: the country is flat, and the aeroplane never quite level). What is kept is the strip 1250 m each
side of our track, 0.6 m to the pixel, in the world's own metres (x east, z south): build/air/wis1956/<frame>.jpg and .json. Not committed.
"""
import io, json, math, os, subprocess, sys
import numpy as np
from scipy import ndimage as nd
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); OUT = os.path.join(ROOT, 'build/air/wis1956'); REACH, PX = 1250.0, 0.6
INDEX = 'https://services.arcgis.com/HRPe58bUyBqyyiCt/arcgis/rest/services/Wisconsin_Historic_Aerial_Imagery/FeatureServer/0/query'
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); CL = math.cos(math.radians(meta['lat0'])); LINE = np.load(os.path.join(ROOT, 'build/route_line.npy'))
proj = lambda lon, lat: np.array([math.radians(lon - meta['lon0']) * meta['RN'] * CL, -math.radians(lat - meta['lat0']) * meta['RM']])
def dens(q, step=4.0):
    q = np.asarray(q, float); d = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]; t = np.arange(0, d[-1], step); return np.stack([np.interp(t, d, q[:, k]) for k in (0, 1)], 1)
def index():
    p = os.path.join(OUT, 'index.json')
    if not os.path.exists(p):
        os.makedirs(OUT, exist_ok=True); r = subprocess.run(['curl', '-sL', '--max-time', '90', '-G', INDEX, '--data-urlencode', "where=acquisition_year=1956", '--data-urlencode', 'geometry=-87.95,42.45,-87.78,42.87', '--data-urlencode', 'geometryType=esriGeometryEnvelope',
            '--data-urlencode', 'inSR=4326', '--data-urlencode', 'outSR=4326', '--data-urlencode', 'outFields=roll_number,frame_number,jpeg_download_url,photo_common_name', '--data-urlencode', 'f=json'], capture_output=True).stdout
        open(p, 'wb').write(r)
    out = {}
    for f in json.load(open(p))['features']:
        a = f['attributes']; c = proj(f['geometry']['x'], f['geometry']['y']); d = np.hypot(*(LINE - c).T); k = int(d.argmin())
        if d[k] < 1500: out['_'.join(a['jpeg_download_url'].split('/')[-1].split('_')[2:5])] = (c, a['jpeg_download_url'], k * 5 / 1609.344, float(d[k]))      # (its film's letters, roll and number)
    return out
def map_lines(c, r=2700):
    """the map's roads and our track within r of a place, points every 4 m"""
    out = []; seen = set()
    for f in sorted(os.listdir(os.path.join(ROOT, 'build/scene'))):
        if not f.startswith('osm_') or not f.endswith('.json') or os.path.getsize(os.path.join(ROOT, 'build/scene', f)) < 100: continue
        for e in json.load(open(os.path.join(ROOT, 'build/scene', f)))['elements']:
            h = e.get('tags', {}).get('highway', '') if e['type'] == 'way' else ''
            if h.replace('_link', '') not in ('primary', 'secondary', 'tertiary', 'unclassified', 'residential', 'trunk') or e['id'] in seen or 'geometry' not in e: continue
            q = np.array([proj(g['lon'], g['lat']) for g in (e['geometry'][0], e['geometry'][-1])])
            if np.hypot(*(q - c).T).min() > r + 1500: continue
            seen.add(e['id']); d = dens([proj(g['lon'], g['lat']) for g in e['geometry']]); d = d[np.hypot(*(d - c).T) < r]
            if len(d) > 12: out.append((d, 1.0 if h in ('residential',) else 2.0))
    d = dens(LINE[np.hypot(*(LINE - c).T) < r]); out.append((d, 3.0)); return out
def fit(name, c, url, say=print):
    raw = subprocess.run(['curl', '-sL', '--max-time', '280', '--retry', '2', url], capture_output=True).stdout; im = Image.open(io.BytesIO(raw)); W0 = im.size[0]; im.draft('L', (im.size[0] // 2, im.size[1] // 2)); A = np.asarray(im.convert('L')); del raw; f = W0 / A.shape[1]
    small = A[:A.shape[0] // 4 * 4, :A.shape[1] // 4 * 4].reshape(A.shape[0] // 4, 4, -1, 4).mean((1, 3)).astype(np.float32); g = 0.25 * f * 4         # about 2 m to the pixel
    bg = nd.gaussian_filter(small, 6); sd = np.sqrt(np.maximum(nd.gaussian_filter((small - bg) ** 2, 12), 9)); R = np.clip((nd.gaussian_filter(small, 1.0) - bg) / sd, 0, 2.5); m = int(80 / g); R[:m] = R[-m:] = 0; R[:, :m] = R[:, -m:] = 0
    H, W = R.shape; ln = map_lines(c); P = np.vstack([d for d, w in ln]) - c; w = np.concatenate([np.full(len(d), w) for d, w in ln])
    # the shift, turn and scale, at half the size, over all the lines at once
    Q = R[:H // 2 * 2, :W // 2 * 2].reshape(H // 2, 2, -1, 2).mean((1, 3)); Q = Q - Q.mean(); N = 1350; FQ = np.fft.rfft2(Q, (N, N)); r = int(800 / g / 2); best = None
    def lay(sc, turn): a = math.radians(turn); return np.array([[math.cos(a), math.sin(a)], [-math.sin(a), math.cos(a)]]) / (g * sc)
    def test(sc, turn):
        nonlocal best
        i, j = np.round((P @ lay(sc, turn) + [W / 2, H / 2]) / 2).astype(int).T; k = (i >= 0) & (i < W // 2) & (j >= 0) & (j < H // 2); T = np.zeros((N, N), np.float32); np.add.at(T, (j[k], i[k]), w[k]); T = np.minimum(T, 5)
        C = np.roll(np.fft.irfft2(FQ * np.conj(np.fft.rfft2(T, (N, N))), (N, N)), (r, r), (0, 1))[:2 * r, :2 * r]; v = C.max() / math.sqrt((T ** 2).sum())
        if best is None or v > best[0]: dj, di = np.unravel_index(C.argmax(), C.shape); best = (v, sc, turn, (di - r) * 2, (dj - r) * 2)
    for sc in np.arange(0.96, 1.165, 0.02):
        for turn in np.arange(-4, 4.1, 0.8): test(sc, turn)
    s0, t0 = best[1:3]
    for sc in s0 + np.array([-.01, 0, .01]):
        for turn in t0 + np.array([-.5, -.25, 0, .25, .5]): test(sc, turn)
    v, sc, turn, di, dj = best; tops = best[0]; K = np.array([[-2e3, -2e3], [2e3, -2e3], [2e3, 2e3], [-2e3, 2e3]]); q0 = K @ lay(sc, turn) + [W / 2 + di, H / 2 + dj]; rep = 'shift %d %d m, scale %.2f, turn %.1f' % (di * g, dj * g, sc, turn)
    # then the plane-to-plane fit, by where its four corners go: uphill on the lines' light, blurred less and less
    from scipy.optimize import minimize
    for blur, step in ((5, 14), (2.5, 6), (1.2, 3)):
        Rs = nd.gaussian_filter(R, blur); Rs = Rs / np.percentile(Rs, 99.5)
        def lost(d): q = apply(homography(K, q0 + d.reshape(4, 2)), P); return -float(np.minimum(nd.map_coordinates(Rs, [q[:, 1], q[:, 0]], order=1), 1.0) @ w)
        o = minimize(lost, np.zeros(8), method='Powell', options={'direc': np.eye(8) * step, 'xtol': 0.05, 'ftol': 1e-5, 'maxiter': 14}); q0 = q0 + o.x.reshape(4, 2)
    Hm = homography(K, q0)
    # how good it is: each 160 m of a line, how far to its side the light line lies
    Rs = nd.gaussian_filter(R, 0.8); off = []
    for d, w_ in ln:
        for a in range(0, len(d) - 40, 40):
            p = d[a:a + 40] - c; q = apply(Hm, p); t = q[-1] - q[0]; t = t / max(np.hypot(*t), 1e-6); n = np.array([-t[1], t[0]])
            if (q < m).any() or (q[:, 0] > W - m).any() or (q[:, 1] > H - m).any(): continue
            v = np.array([nd.map_coordinates(Rs, [q[:, 1] + n[1] * k, q[:, 0] + n[0] * k], order=1).mean() for k in range(-9, 10)]); k = int(v.argmax())
            if v[k] > 0.9 and v[k] > 1.5 * np.median(v): off.append((k - 9) * g)
    off = np.array(off); rep += '; %d lengths of line seen, half within %.1f m, nine in ten within %.1f m' % (len(off), np.percentile(np.abs(off), 50), np.percentile(np.abs(off), 90)) if len(off) else '; no line seen'
    say(name, rep)
    # what is kept: the strip beside our track that lies on the frame
    k = np.hypot(*(LINE - c).T) < 2500; L = LINE[k]; x0, z0 = np.floor(L.min(0) - REACH); x1, z1 = np.ceil(L.max(0) + REACH); w_, h_ = int((x1 - x0) / PX), int((z1 - z0) / PX); out = np.zeros((h_, w_), np.uint8)
    for r in range(0, h_, 600):
        X, Z = np.meshgrid(x0 + (np.arange(w_) + .5) * PX, z0 + (np.arange(r, min(r + 600, h_)) + .5) * PX); q = apply(Hm, np.stack([X.ravel() - c[0], Z.ravel() - c[1]], 1)) * 4 + 1.5; out[r:r + 600] = nd.map_coordinates(A, [q[:, 1], q[:, 0]], order=1, cval=0).reshape(X.shape)
    os.makedirs(OUT, exist_ok=True); Image.fromarray(out).save(os.path.join(OUT, name + '.jpg'), quality=78)
    json.dump({'x0': float(x0), 'z0': float(z0), 'px': PX, 'mile': float(np.hypot(*(LINE - c).T).argmin() * 5 / 1609.344), 'fit': rep, 'middle': c.tolist()}, open(os.path.join(OUT, name + '.json'), 'w')); return rep
def homography(p, q, w=None):
    """the plane-to-plane fit that takes p to q (least squares)"""
    s = 1000.0; p = np.asarray(p) / s; w = np.ones(len(p)) if w is None else w; o = q.mean(0); r = (q - o) / 500.0; A = []
    for (x, y), (u, v), k in zip(p, r, w): A += [np.array([x, y, 1, 0, 0, 0, -u * x, -u * y, -u]) * k, np.array([0, 0, 0, x, y, 1, -v * x, -v * y, -v]) * k]
    h = np.linalg.svd(np.array(A))[2][-1].reshape(3, 3); return np.array([[500, 0, o[0]], [0, 500, o[1]], [0, 0, 1]]) @ h @ np.diag([1 / s, 1 / s, 1])
def apply(H, p): q = np.c_[p, np.ones(len(p))] @ H.T; return q[:, :2] / q[:, 2:]
if __name__ == '__main__':
    F = index()
    if sys.argv[1:] == ['list']: print(' '.join('%s:%.1f%+.0f' % (n, F[n][2], F[n][3]) for n in sorted(F, key=lambda n: F[n][2]))); sys.exit()
    names = sys.argv[1:] or sorted(F, key=lambda n: F[n][2])
    for n in names: fit(n, *F[n][:2])
