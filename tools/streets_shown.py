#!/usr/bin/env python3
"""Side streets of today's map that the period photographs show, for tools/build_scene.py.

The scene leaves out a side street that no building of 1950 stands on, as laid later (a subdivision's loops and courts on what was open country).
But about Skokie, Niles Center as it was, and in many a town north of it, whole subdivisions had been graded and paved by 1930 and stood empty until after
the war: the photographs show their streets white and complete with hardly a house on them. A street that a photograph of 1938, 1946 or 1951 shows was there
in 1950, houses or none. (Not the photographs of 1956 between 54.9 and 79.8 miles: a street of theirs may be younger than 1950.)

A street shows as a band lighter than the ground on both sides of it. Across every way at 4 m steps the brightness of a band 5 m wide is taken against the
lighter of its two flanks, at each of 25 places up to 6 m either side of where the map has it, and the line that keeps to the lightest band without
jumping is followed along the way (the map and the photographs lie up to 5 m apart). Where the band stands out, the street is shown.

  streets_shown.py                 writes data/streets_shown.json: way, and the stretches of it shown, in metres from its first point
  streets_shown.py sheet <prefix> [scene.cpp]      the ones a scene lacks laid over the photographs, shown stretches green and the rest red, to be looked at
"""
import glob, json, math, os, re, sys
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import found_buildings as B, ic_yard as Y
from ways_not_in_1950 import WAYS_NOT_IN_1950
OUT = os.path.join(ROOT, 'data/streets_shown.json')
CLASSES = ('residential', 'unclassified', 'living_street'); MILES = ((16.6, 54.95), (79.75, 88.72)); REACH = 860.0
STEP = 4.0; O = np.arange(-15, 15.01, 0.5); PLACES = np.arange(-6, 6.01, 0.5); PLAIN = 0.62; GAP = 44.0; LEAST = 56.0
# looked at, and not a street of 1950 whatever the measure says (a railroad's service lane, a hedge, a path, the edge of a field)
NOT = {18995156, 23128842, 24109642, 1078576553, 18990162, 18993556, 18993684, 18997179, 21823085, 21826060, 21829440, 21831373, 21833813, 21834546, 21835482, 21840092, 21840577, 21842143, 21843191, 21843259, 21844291, 21847385, 21849074, 21850096, 21852251,
       21853119, 21853903, 21857833, 21859020, 21861779, 21863153, 21865159, 21869443, 21870075, 21870082, 21872674, 21873852, 21874364, 21875487, 21877197, 21879617, 23128550, 23271893, 24070750, 24071748, 24074818,
       24083159, 24084788, 24085601, 24086244, 24086399, 24092118, 24106554, 24106799, 24108214, 34937063, 109699398, 187355523, 207131693, 230991309, 397185215, 423222423, 550895049, 1067687843, 1070807985, 1070807986,
       1070807987, 1117404040, 1130553177, 1362688875, 1393590959, 1580010861}
# shown on both sides of a gap, or in part and seen by eye to be there from end to end
WHOLE = {21831640, 21872024, 21830752, 21844235, 21861381, 21880746, 1072470161, 21843895, 21854126, 21836187, 21871895, 21866352, 21858334}

def dens(p, st=STEP):
    p = np.asarray(p, float); L = np.hypot(*np.diff(p, axis=0).T); s = np.concatenate([[0], np.cumsum(L)]); t = np.linspace(0, s[-1], max(2, int(s[-1] / st) + 1))
    return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], 1), t
def ways():
    """today's side streets near the line: id, name, points"""
    line = np.load(os.path.join(ROOT, 'build/route_line.npy'))[:, :2]; K = cKDTree(line); seen = set()
    for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))):
        for e in json.load(open(f))['elements']:
            t = e.get('tags', {})
            if e['type'] != 'way' or e['id'] in seen or t.get('highway') not in CLASSES or len(e.get('geometry', ())) < 2: continue
            seen.add(e['id'])
            if e['id'] in WAYS_NOT_IN_1950 or t.get('tunnel') not in (None, 'no'): continue
            p = np.stack(Y.xz(np.array([q['lat'] for q in e['geometry']]), np.array([q['lon'] for q in e['geometry']])), 1); q, s = dens(p); d, i = K.query(q)
            if d.min() > REACH: continue
            m = float(np.median(i[d < REACH])) * 5 / 1609.344
            if any(a < m < b for a, b in MILES): yield e['id'], t.get('name', ''), p, q, s, d < REACH, m
def plain(q, src):
    """how plainly a light band shows at each step along a way (in spreads of the ground's own brightness), and how far aside of the map's line; nan where there is no photograph"""
    T = np.gradient(q, axis=0); T /= np.maximum(np.hypot(*T.T), 1e-6)[:, None]; n = np.stack([-T[:, 1], T[:, 0]], 1)
    im = B.grab(q[:, 0][:, None] + n[:, 0][:, None] * O, q[:, 1][:, None] + n[:, 1][:, None] * O, src); ok = (im > 0).all(1)
    if ok.sum() < 4: return np.full(len(q), np.nan), np.zeros(len(q))
    im[~ok] = np.median(im[ok]); g = nd.uniform_filter1d(im, 5, axis=0, mode='nearest'); c = nd.uniform_filter1d(g, 9, axis=1, mode='nearest'); C = np.empty((len(q), len(PLACES)))
    for j, o in enumerate(PLACES): k = int(round((o + 15) / 0.5)); C[:, j] = c[:, k] - np.maximum(g[:, max(0, k - 16):k - 9].mean(1), g[:, k + 10:k + 17].mean(1))
    C /= np.median(g.std(1)) + 5; V = C.copy(); back = np.zeros_like(V, int); D = 0.35 * np.abs(PLACES[:, None] - PLACES[None])       # (the band followed: every metre aside costs)
    for i in range(1, len(V)): w = V[i - 1][None] - D; back[i] = w.argmax(1); V[i] += w.max(1)
    j = int(V[-1].argmax()); path = [j]
    for i in range(len(V) - 1, 0, -1): j = back[i][j]; path.append(j)
    path = np.array(path[::-1]); v = nd.median_filter(C[np.arange(len(q)), path], 7, mode='nearest'); v[~ok] = np.nan; return v, PLACES[path]
def runs(v, s):
    """the stretches of a way that are shown, gaps under trees bridged"""
    on = np.nan_to_num(v, nan=-9) > PLAIN; k = np.nonzero(on)[0]; out = []
    for i in k:
        if out and s[i] - s[out[-1][1]] <= GAP: out[-1][1] = i
        else: out.append([i, i])
    R = []
    for a, b in out:
        if s[b] - s[a] < min(LEAST, 0.7 * s[-1]) or on[a:b + 1].mean() < 0.55: continue
        x, y = float(s[a]), float(s[b]); R.append([0.0 if x < 24 else round(x, 1), round(float(s[-1]), 1) if s[-1] - y < 24 else round(y, 1)])
    return R
def measure():
    out = {}
    for i, name, p, q, s, near, m in ways():
        if i in NOT: continue
        v, o = plain(q, B.photograph(m)); R = [[0.0, round(float(s[-1]), 1)]] if i in WHOLE else runs(v, s)
        if R: out[i] = (name, m, R, p)
    return out
def main():
    M = measure(); json.dump({'note': 'made by tools/streets_shown.py from the photographs of 1938, 1946 and 1951: way, and the stretches of it they show (metres from its first point)',
                              'shown': {str(i): r for i, (_, _, r, _) in sorted(M.items())}}, open(OUT, 'w'), separators=(',', ':'))
    print('side streets the photographs show: %d, %.0f km' % (len(M), sum(b - a for _, _, r, _ in M.values() for a, b in r) / 1000))
def sheet(prefix, scene=None, least=0.6):
    from PIL import Image, ImageDraw
    s = open(scene or os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read()
    def tab(n): i = s.index(n + '[] ='); i = s.index('{', i); return s[i + 1:s.index('};', i)]
    r = np.array(re.findall(r'-?\d+\.?\d*', tab('static const float rpts').replace('f', '')), float).reshape(-1, 2); R = [r[int(x):int(x) + int(n)] for x, n, w, k in re.findall(r'\{(\d+), *(\d+), *(-?[\d.]+)f?, *(\d+), *\d+\}', tab('static const SceneRoad roads')) if int(k) <= 3 and int(n) > 1]
    K = cKDTree(np.vstack([dens(p)[0] for p in R])); PX, per = 186, 99; T = []
    for i, (name, m, rr, p) in sorted(measure().items(), key=lambda t: t[1][1]):
        q, t = dens(p); on = np.zeros(len(q), bool)
        for a, b in rr: on |= (t >= a - 1) & (t <= b + 1)
        if (K.query(q[on])[0] > 6).mean() < least: continue
        c = (p.min(0) + p.max(0)) / 2; half = float(np.clip((p.max(0) - p.min(0)).max() / 2 + 20, 50, 200)); px = PX / (2 * half); g = (np.arange(PX) + .5) / px - half; im = B.grab(*np.meshgrid(c[0] + g, c[1] + g), B.photograph(m)); v = im[im > 0]; lo, hi = np.percentile(v, [1, 99]) if len(v) > 100 else (0, 255)
        I = Image.fromarray(np.clip((im - lo) / max(hi - lo, 1) * 255, 0, 255).astype('uint8')).convert('RGB'); D = ImageDraw.Draw(I); d = np.gradient(q, axis=0); d /= np.maximum(np.hypot(*d.T), 1e-6)[:, None]
        for sd in (-7, 7):
            e = (q + np.stack([-d[:, 1], d[:, 0]], 1) * sd - c + half) * px
            for u, w, z in zip(e[:-1], e[1:], on[1:]): D.line((*u, *w), fill=(70, 255, 90) if z else (255, 70, 60), width=1)
        D.rectangle((0, 0, PX, 11), fill=(0, 0, 0)); D.text((1, 0), '%d %.2f %s' % (len(T), m, name[:16]), fill=(255, 255, 0)); T.append(I); print(len(T) - 1, i, name, round(m, 2), rr, round(float(t[-1])))
    for k in range(0, len(T), per):
        t = T[k:k + per]; o = Image.new('RGB', (11 * (PX + 2), -(-len(t) // 11) * (PX + 2))); [o.paste(I, ((j % 11) * (PX + 2), (j // 11) * (PX + 2))) for j, I in enumerate(t)]; o.save('%s_%d.jpg' % (prefix, k // per), quality=88)
if __name__ == '__main__': sheet(*sys.argv[2:]) if sys.argv[1:2] == ['sheet'] else main()
