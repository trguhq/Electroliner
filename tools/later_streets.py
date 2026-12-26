"""The streets of today's map that were not there about 1950, where the line runs through open country: subdivisions laid out over farm land since.

  python3 tools/later_streets.py find [stretch ...]     each street within 1000 m of the line against the period photograph -> build/fields/<stretch>.streets.json
  python3 tools/later_streets.py                        the ones to leave out -> data/later_streets.json (read by tools/ways_not_in_1950.py)

A street shows on a photograph as a light line with darker ground either side; the share of its length that does is measured (seen). The rule, for side
streets (residential, unclassified, living streets, links) in the stretches tools/trace_fields.py has traced:
  - on a photograph later than 1950 (August 1956, spring 1951) and seen for less than 0.55 of its way: out;
  - on one earlier than 1950 (1938 to 1946) and so little seen: out if the scene has no house of 1950 or before along it (within 45 m);
  - seen on the photograph of 1956, but short (under 600 m) and with no such house along it: laid out between 1950 and 1956: out;
  - of a street that shows only for a stretch of its way, with a house along that, the rest is cut off: 150 m or more at an end, not seen, no house along it.
In the towns (data/fields_seen.json, "none") nothing is touched: their streets lie hidden under trees. Main roads are only listed, for the eye; those taken
out or kept against the rule after a look at the photograph are in BY_EYE. The streets of miles 82 to 85 were done way by way: data/later_streets_1951.json.
"""
import glob, json, math, os, re, sys
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import trace_fields as T
SIDE = {'residential', 'unclassified', 'living_street', 'residential_link', 'tertiary_link', 'secondary_link', 'primary_link', 'trunk_link'}; MAIN = {'tertiary', 'secondary', 'primary', 'trunk'}
# way: True out, False kept. Kept: lanes and roads the photographs show plainly, though no house of the scene stands along them
BY_EYE = {i: False for i in (21822310, 21854586, 21852591, 21873833, 21497797, 690820541, 21499913, 21502570, 1339656153, 397013639, 397013638, 21567092, 1274630770, 1274630772, 1274630773,
                             21572595, 21566553, 994034078, 550037273, 550037279, 550037288, 550037272, 550037274, 550037290, 614479328)}
# Out: roads the photographs show were not there yet (Northfield Road, Lawler Avenue, Lewis Avenue at Zion, 89th Street at Kenosha, Memorial Drive at Racine), and the
# frontage roads of the Edens Expressway, laid with it and opened in December 1951 (the expressway itself is left out as well)
BY_EYE.update({i: True for i in (24074110, 722262267, 26802612, 24102585, 28040835, 623293807, 1428434445, 1029071409, 1427935585, 1427935586, 1431665173, 1431665174, 21861430,
                             21875441, 690820539, 21500342, 377487434, 23128543, 23128544, 23292668, 24096909, 24096911, 24097461, 24110846, 24110855, 24110885, 24110902,
                             26800073, 59244688, 61603428, 61603442, 156437777, 435562495, 435562498, 435562501, 435562503, 676510841, 681237215, 681237221, 723086401, 723102992,
                             723102993, 765967862, 958567486, 958567488, 1173224794, 1305140068)})
def houses():
    """the scene's buildings of 1950 or before, or without a year: places every few metres round their outlines"""
    t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); b = T.world()[0][1]; y = [int(v) for v in re.findall(r'\{\d+,\d+,\d+,\d+,\d+,\d+,(\d+),\d+,\d+\}', re.search(r'SceneBuilding\s+blds\[\]\s*=\s*\{(.*?)\};', t, re.S).group(1))]
    p = np.array([p.mean(0) for p, v in zip(b, y) if v <= 1950]); o = json.load(open(os.path.join(ROOT, 'data/open_country_1950.json')))['out']      # (less those tools/country_houses.py found not to have been there)
    return p[cKDTree([v[:2] for v in o]).query(p)[0] > 0.6]
def ways():
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(meta['lat0'])); seen = {}
    for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))):
        if os.path.getsize(f) < 100: continue
        for e in json.load(open(f))['elements']:
            h = e.get('tags', {}).get('highway')
            if e['type'] == 'way' and 'geometry' in e and h in SIDE | MAIN and e['id'] not in seen:
                seen[e['id']] = (h, e['tags'].get('name', ''), np.array([(math.radians(a['lon'] - meta['lon0']) * meta['RN'] * cl, -math.radians(a['lat'] - meta['lat0']) * meta['RM']) for a in e['geometry']]))
    return seen
def find(st, W, H):
    s0, s1, source, season = st; L = np.load(os.path.join(ROOT, 'build/route_line.npy')); q = L[int(s0 * 1609.344 / 5):int(s1 * 1609.344 / 5) + 1]; x0, z0 = np.floor(q.min(0) - 1060); x1, z1 = np.ceil(q.max(0) + 1060)
    im = T.photo((x0, x1, z0, z1), source); sm = nd.gaussian_filter(im, 1.2); g = im[im > 0]; spread = max(np.percentile(g, 75) - np.percentile(g, 25), 12); tone = lambda p: nd.map_coordinates(sm, [p[:, 1] - z0 - .5, p[:, 0] - x0 - .5], order=1, mode='nearest')
    tree = cKDTree(L); G = np.gradient(L, axis=0); G /= np.hypot(*G.T)[:, None]; none = [e['round'] for e in T.seen_by_eye().get(T.name_of(st), []) if e['what'] == 'none']; out = []
    for i, (h, name, p) in W.items():
        if p[:, 0].max() < x0 or p[:, 0].min() > x1 or p[:, 1].max() < z0 or p[:, 1].min() > z1: continue
        d = T.dens(p, 4.0); D, k = tree.query(d); mi = k * 5 / 1609.344; lat = ((d - L[k]) * np.stack([-G[k, 1], G[k, 0]], 1)).sum(1); a = np.round(d - [x0, z0]).astype(int)
        m = (D < 1020) & (mi >= s0) & (mi < s1) & (a[:, 0] > 20) & (a[:, 0] < im.shape[1] - 20) & (a[:, 1] > 20) & (a[:, 1] < im.shape[0] - 20); m[m] &= im[a[m, 1], a[m, 0]] > 0
        if m.sum() < 6: continue
        town = np.zeros(len(d), bool)
        for r in none: r = np.array(r); town |= (mi >= r[:, 0].min()) & (mi <= r[:, 0].max()) & (lat >= r[:, 1].min()) & (lat <= r[:, 1].max())
        t = np.gradient(d, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]; n = np.stack([-t[:, 1], t[:, 0]], 1); e, n = d[m], n[m]
        c = np.max([tone(e + n * o) for o in (-6, -3, 0, 3, 6)], 0); v = float((c - (tone(e + n * 18) + tone(e - n * 18)) / 2 > 14 * spread / 49).mean()); far = H.query(d[::3])[0]
        parts = []                                           # from point to point of it: metres, places looked at (none in a town or off the photograph), how many of them seen, houses along
        for a_, b_ in zip(p[:-1], p[1:]):
            e = T.dens(np.array([a_, b_]), 4.0); l = float(np.hypot(*(b_ - a_))); u = (b_ - a_) / max(l, 1e-9); n = np.array([-u[1], u[0]]); D_, k_ = tree.query(e); mi_ = k_ * 5 / 1609.344; la_ = ((e - L[k_]) * np.stack([-G[k_, 1], G[k_, 0]], 1)).sum(1); j = np.round(e - [x0, z0]).astype(int)
            on = (D_ < 1020) & (mi_ >= s0) & (mi_ < s1) & (j[:, 0] > 20) & (j[:, 0] < im.shape[1] - 20) & (j[:, 1] > 20) & (j[:, 1] < im.shape[0] - 20); on[on] &= im[j[on, 1], j[on, 0]] > 0
            for r in none: r = np.array(r); on &= ~((mi_ >= r[:, 0].min()) & (mi_ <= r[:, 0].max()) & (la_ >= r[:, 1].min()) & (la_ <= r[:, 1].max()))
            c = np.max([tone(e + n * o) for o in (-6, -3, 0, 3, 6)], 0); w = c - (tone(e + n * 18) + tone(e - n * 18)) / 2 > 14 * spread / 49; parts.append([round(l, 1), int(on.sum()), int((w & on).sum()), int((H.query(e[::3])[0] < 45).sum())])
        out.append([i, h, name, round(float(mi[m].mean()), 3), round(float(lat[m].mean())), round(float(np.hypot(*np.diff(p, axis=0).T).sum())), round(v, 2), int((far < 45).sum()), round(float(town[m].mean()), 2), round(float(m.mean()), 2), parts])
    json.dump(out, open(os.path.join(ROOT, 'build/fields', T.name_of(st) + '.streets.json'), 'w')); print(T.name_of(st), len(out), 'streets', flush=True)
def verdict(w, year):
    i, h, name, mile, lat, long, seen, along, town, share = w[:10]
    if i in BY_EYE: return BY_EYE[i]
    if h in MAIN or town > 0.4: return False
    if seen < 0.55: return year > 1950 or along == 0
    return year == 1956 and long < 600 and along == 0
def kept_part(w, out):
    """the part of a street that was there: (first point, last point, number of points), or None if that is all of it or none"""
    if w[0] in BY_EYE or w[1] in MAIN or (w[8] > 0.4 and not out): return None
    q = [[l, s / n if n else 1.0, h] for l, n, s, h in w[10]]; ok = [s >= 0.6 for l, s, n in q]; ok = [o or (q[k][0] < 60 and 0 < k < len(q) - 1 and ok[k - 1] and ok[k + 1]) for k, o in enumerate(ok)]; best = None; k = 0
    while k < len(q):
        if not ok[k]: k += 1; continue
        j = k
        while j < len(q) and ok[j]: j += 1
        l = sum(v[0] for v in q[k:j]); n = sum(v[2] for v in q[k:j])
        if l >= 80 and n > 0 and (best is None or l > best[2]): best = (k, j, l)
        k = j
    if best is None: return None
    a, b, l = best
    if not out:                                              # a street that shows on the whole: only a long end of it that does not, with no house, comes off
        def bare(v): return sum(x[0] for x in v) >= 150 and sum(x[0] * x[1] for x in v) <= 0.3 * sum(x[0] for x in v) and sum(x[2] for x in v) == 0
        a = a if bare(q[:a]) else 0; b = b if bare(q[b:]) else len(q)
    return None if (a, b) == (0, len(q)) else (a, b, len(q) + 1)
def main():
    parts = {}; out = {}; year = lambda s: 1938 if '1938' in s else 1939 if '1939' in s else 1946 if '1946' in s else 1951 if '1951' in s else 1956; mains = []
    whole = {}                                               # (a street that lies in two stretches is looked at on both photographs)
    for st in T.STRETCHES:
        for w in json.load(open(os.path.join(ROOT, 'build/fields', T.name_of(st) + '.streets.json'))):
            for k, v in enumerate(w[10]): q = whole.setdefault(w[0], [[0, 0] for _ in w[10]])[k]; q[0] += v[1]; q[1] += v[2]
    for st in T.STRETCHES:
        for w in json.load(open(os.path.join(ROOT, 'build/fields', T.name_of(st) + '.streets.json'))):
            if 82.0 <= w[3] <= 85.0: continue
            w[10] = [[v[0], *q, v[3]] for v, q in zip(w[10], whole[w[0]])]; n = sum(q[0] for q in whole[w[0]]); w[6] = round(sum(q[1] for q in whole[w[0]]) / n, 2) if n else 1.0
            late = verdict(w, year(st[2])); part = kept_part(w, late)
            if part: parts.setdefault(w[0], [w[0], *part, w[2], w[3], w[4], w[5], round(sum(v[0] for v in w[10][part[0]:part[1]]))])
            elif late: out.setdefault(w[0], [w[0], w[2], w[3], w[4], w[5], w[6], year(st[2])])
            elif w[1] in MAIN and w[6] < 0.5 and w[8] < 0.4: mains.append(w)
    for i in parts: out.pop(i, None)
    l = sorted(out.values(), key=lambda w: w[2]); c = sorted(parts.values(), key=lambda w: w[5]); json.dump({'note': 'Streets of the present map that were not there about 1950, miles 18.7 to 82 and 85 to 88.2, within 1000 m of the line (tools/later_streets.py has the rule): way, name, mile, metres right of the track, length, share of it seen on the photograph, year of that. Read by tools/ways_not_in_1950.py: not drawn, not bridged, no crossing. Parts: streets that then reached only from one of their points to another: way, first and last point, number of points, name, mile, metres right, length today, length then.', 'ways': l, 'parts': c}, open(os.path.join(ROOT, 'data/later_streets.json'), 'w'), indent=0, ensure_ascii=False)
    print(len(l), 'streets out, %.1f km; %d cut back, %.1f km' % (sum(w[4] for w in l) / 1000, len(c), sum(w[7] - w[8] for w in c) / 1000)); print('main roads little seen, for the eye:'); [print('  ', w) for w in sorted(mains, key=lambda w: w[3])]
if __name__ == '__main__':
    if sys.argv[1:2] == ['find']:
        W = ways(); H = cKDTree(houses())
        for st in T.STRETCHES:
            if not sys.argv[2:] or T.name_of(st) in sys.argv[2:]: find(st, W, H)
    else: main()
