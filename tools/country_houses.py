"""Houses the scene had in the open country that the period photographs show were not there.

  python3 tools/country_houses.py find <part> <of>     measure what the photograph shows at every building of the scene beside the traced farm land -> build/fields/houses<part>.json
  python3 tools/country_houses.py                      the ones to leave out -> data/open_country_1950.json (read by tools/build_scene.py)

Beyond the towns (the stretches of tools/trace_fields.py, less the boxes marked "none" in data/fields_seen.json) a building is left out if
  - it is a stand-in set on "ground cleared for a freeway, built up on the 1951 air photograph" (data/reconstructed_mke.json) south of Morgan Avenue, Milwaukee
    (CITY): the photograph shows fields there, whose furrows had been taken for rows of roofs; and north of it, where the ground about it is bare;
  - it is another stand-in, but for the few that lie on a roof (KEPT): each of the 550 left was looked at on its photograph on 26 December 2026, and nine in ten
    stood on a lawn, a drive, a garden or among trees, beside the houses that are there (from Racine County to CITY this holds in the towns' rows as well);
  - a record dates it to 1951 or 1952 (the scene goes to 1952 in the towns), unless the photograph of spring 1951 shows a roof there;
  - it is older than the photograph, or undated, and the photograph shows nothing at all at its place: the assessors' rolls often gave only the middle of a farm.
What the photograph shows at a place: the spread of its tones over 18 m, and how sharp its edges are. Open ground and a roof lie far apart by both.
"""
import json, math, os, re, sys
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import trace_fields as T
CITY = 88.703                                                # miles: the edge of the built-up city in 1951
# the stand-ins that lie on a roof the photograph shows, or stand for a house beside which they were set: seen by eye (x, z)
KEPT = [(-10169.6, -14840.7), (-13859.3, -32402.7), (-13848.8, -32401.5), (-14421.5, -35097.7), (-14421.5, -35110.7), (-15000.2, -36152.5), (-14956.2, -36284.1), (-14999.2, -36365.9), (-14663.9, -36364.0), (-14998.0, -36395.9), (-14955.9, -36408.5), (-14997.8, -36421.7), (-14955.3, -36421.4), (-14998.6, -36447.6), (-14955.1, -36447.2), (-14998.5, -36465.8), (-14955.4, -36479.6), (-14998.3, -36494.0), (-14954.2, -36507.8), (-13502.8, -40829.6), (-13454.7, -40871.2), (-13453.7, -41021.5), (-14304.5, -43448.6), (-14304.7, -43475.6), (-14304.1, -43489.1), (-14303.8, -43509.2), (-14847.0, -43838.6), (-14454.0, -43949.8), (-13509.7, -44013.7), (-13748.2, -45829.7), (-14345.2, -46205.9), (-14992.2, -46244.8), (-14385.2, -46264.6), (-14779.0, -46364.4), (-14360.9, -47553.6), (-14338.5, -48177.8), (-14337.7, -48198.1), (-13689.4, -48364.9), (-13535.8, -48375.4), (-13611.0, -48470.0), (-13510.5, -48496.9), (-13462.0, -48567.2), (-13687.8, -48645.2), (-13519.8, -57366.2), (-13710.9, -59845.6), (-19635.9, -98436.3), (-20383.3, -101173.4), (-19647.0, -99153.9), (-20142.4, -99478.0), (-20768.8, -102938.0), (-20452.6, -102663.9), (-20571.1, -102694.7), (-19682.5, -100357.8), (-19709.4, -104906.9), (-20369.4, -101069.0), (-20350.6, -99601.8)]
OUT = os.path.join(ROOT, 'data/open_country_1950.json')
def year_of(src): return next(y for k, y in (('1938', 1938), ('1939', 1939), ('1946', 1946), ('1951', 1951), ('X', 1956)) if k in src)
def beside(c):
    """mile, and metres right of the track, of places"""
    L = np.load(os.path.join(ROOT, 'build/route_line.npy')); d, k = cKDTree(L).query(c); g = np.gradient(L, axis=0); g /= np.hypot(*g.T)[:, None]; return k * 5 / 1609.344, ((c - L[k]) * np.stack([-g[k, 1], g[k, 0]], 1)).sum(1), d
def places():
    t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); r = np.array([[int(v) for v in m] for m in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\}', re.search(r'SceneBuilding\s+blds\[\]\s*=\s*\{(.*?)\};', t, re.S).group(1))])
    return np.array([b.mean(0) for b in T.world()[0][1]]), r[:, 6], r[:, 8]
def look(im, c):
    """tones' spread and edges at a place (18 m across), and about it (56 m across)"""
    o = []
    for w, a, b, e in ((9, 96, 4, 90), (28, 97, 3, 85)):
        p = im[max(c[1] - w, 0):c[1] + w + 1, max(c[0] - w, 0):c[0] + w + 1]
        if min(p.shape) < 8 or (p < 2).mean() > .1: return None
        gy, gx = np.gradient(p); o += [float(np.percentile(p, a) - np.percentile(p, b)), float(np.percentile(np.hypot(gx, gy), e))]
    return o
def find(part, of):
    C, Y, F = places(); mile, lat, dist = beside(C); L = np.load(os.path.join(ROOT, 'build/route_line.npy')); out = []
    stretches = [s + (s[0], s[1]) for s in T.STRETCHES] + [(a, a + 1.5, 'mke1951', 'spring', a, a + 1.5) for a in (T.STRETCHES[-1][1], T.STRETCHES[-1][1] + 1.5, T.STRETCHES[-1][1] + 3)]
    for st in stretches[part::of]:
        I = np.nonzero((mile >= st[0]) & (mile < st[1]) & (dist < 1000))[0]; city = st[0] >= T.STRETCHES[-1][1]
        if city: I = I[(F[I] & 0x8000) > 0]
        if not len(I): continue
        q = L[int(st[0] * 1609.344 / 5):int(st[1] * 1609.344 / 5) + 1]; x0, z0 = np.floor(q.min(0) - 1060); x1, z1 = np.ceil(q.max(0) + 1060); im = T.photo((x0, x1, z0, z1), st[2]); g = im[im > 0]; im = nd.gaussian_filter(im, 0.6) * 49 / max(np.percentile(g, 75) - np.percentile(g, 25), 12)
        none = [np.array(e['round']) for e in T.seen_by_eye().get(T.name_of(st), []) if e['what'] == 'none']
        for i in I:
            if any(r[:, 0].min() <= mile[i] <= r[:, 0].max() and r[:, 1].min() <= lat[i] <= r[:, 1].max() for r in none): continue
            v = look(im, (C[i] - [x0, z0]).astype(int))
            if v: out.append([round(float(C[i, 0]), 2), round(float(C[i, 1]), 2), round(float(mile[i]), 3), round(float(lat[i])), int(Y[i]), int(F[i]), year_of(st[2])] + [round(a, 1) for a in v])
    json.dump(out, open(os.path.join(ROOT, 'build/fields/houses%d.json' % part), 'w')); print(part, len(out), flush=True)
def main():
    import glob
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(meta['lat0'])); proj = lambda la, lo: [math.radians(lo - meta['lon0']) * meta['RN'] * cl, -math.radians(la - meta['lat0']) * meta['RM']]
    fw = cKDTree([np.mean([proj(*v) for v in b['poly']], 0) for b in json.load(open(os.path.join(ROOT, 'data/reconstructed_mke.json')))['buildings']]); A = sum((json.load(open(f)) for f in sorted(glob.glob(os.path.join(ROOT, 'build/fields/houses?.json')))), [])
    out = {tuple(o[:2]): o for o in json.load(open(OUT))['out']} if os.path.exists(OUT) else {}; n = {}      # (the scene measured may have been built without the ones found before: they stay in the list)
    for x, z, mile, lat, year, flags, photo, c0, e0, c1, e1 in A:
        invented = flags & 0x8000; bare = c0 < 42 and e0 < 10.5; roof = c0 >= 60 and e0 >= 15; why = None
        if invented and fw.query([x, z])[0] < 0.5: why = 'freeway stand-in on open ground' if mile < CITY or c1 < 75 or e1 < 14 else None
        elif mile >= CITY: continue
        elif invented: why = None if roof else 'stand-in, no roof on the photograph'      # (the rest by eye, below)
        elif year > 1950: why = None if photo == 1951 and year == 1951 and roof else 'built after 1950'
        elif year <= photo and bare and photo >= 1946: why = 'nothing at its place on the photograph'
        if why: out.setdefault((x, z), [x, z, mile, lat, year, photo, why])
    C, Y, F = places(); mile, lat, dist = beside(C); kept = cKDTree(KEPT); town = np.zeros(len(C), bool)
    for st in T.STRETCHES:
        for e in T.seen_by_eye().get(T.name_of(st), []) if st[0] < 79 else []:
            if e['what'] == 'none': r = np.array(e['round']); town |= (mile >= r[:, 0].min()) & (mile <= r[:, 0].max()) & (lat >= r[:, 1].min()) & (lat <= r[:, 1].max())
    for i in np.nonzero(((F & 0x8000) > 0) & (dist < 1050) & (mile >= T.STRETCHES[0][0]) & (mile < CITY) & ~town)[0]:
        if kept.query(C[i])[0] > 3: q = (round(float(C[i, 0]), 2), round(float(C[i, 1]), 2)); out.setdefault(q, [q[0], q[1], round(float(mile[i]), 3), round(float(lat[i])), int(Y[i]), next(year_of(st[2]) for st in T.STRETCHES if st[0] <= mile[i] < st[1]), 'stand-in, no roof on the photograph'])
    l = sorted(out.values(), key=lambda o: o[2]); [n.__setitem__(o[6], n.get(o[6], 0) + 1) for o in l]
    with open(OUT, 'w') as f: f.write('{"note": "Buildings left out of the scene in the open country (tools/country_houses.py has the rules): x, z (the middle of the outline, metres), mile, metres right of the track, year (0 none), the photograph\'s year, why",\n"out": [\n' + ',\n'.join(json.dumps(o) for o in l) + ']}\n')
    print(len(l), 'buildings to leave out:', n)
if __name__ == '__main__': find(int(sys.argv[2]), int(sys.argv[3])) if sys.argv[1:2] == ['find'] else main()
