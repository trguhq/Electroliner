"""Houses the scene had in the open country that the period photographs show were not there.

  python3 tools/country_houses.py find <part> <of>     measure what the photograph shows at every building of the scene beside the traced farm land -> build/fields/houses<part>.json
  python3 tools/country_houses.py                      the ones to leave out -> data/open_country_1950.json (read by tools/build_scene.py)

Beyond the towns (the stretches of tools/trace_fields.py, less the boxes marked "none" in data/fields_seen.json) a building is left out if
  - it is a stand-in set on "ground cleared for a freeway, built up on the 1951 air photograph" (data/reconstructed_mke.json) south of Morgan Avenue, Milwaukee
    (CITY): the photograph shows fields there, whose furrows had been taken for rows of roofs; and north of it, where the ground about it is bare;
  - it is another stand-in, and the photograph shows no roof at its place;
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
        elif invented: why = None if roof else 'stand-in, no roof on the photograph'
        elif year > 1950: why = None if photo == 1951 and year == 1951 and roof else 'built after 1950'
        elif year <= photo and bare and photo >= 1946: why = 'nothing at its place on the photograph'
        if why: out.setdefault((x, z), [x, z, mile, lat, year, photo, why])
    l = sorted(out.values(), key=lambda o: o[2]); [n.__setitem__(o[6], n.get(o[6], 0) + 1) for o in l]
    with open(OUT, 'w') as f: f.write('{"note": "Buildings left out of the scene in the open country (tools/country_houses.py has the rules): x, z (the middle of the outline, metres), mile, metres right of the track, year (0 none), the photograph\'s year, why",\n"out": [\n' + ',\n'.join(json.dumps(o) for o in l) + ']}\n')
    print(len(l), 'buildings to leave out:', n)
if __name__ == '__main__': find(int(sys.argv[2]), int(sys.argv[3])) if sys.argv[1:2] == ['find'] else main()
