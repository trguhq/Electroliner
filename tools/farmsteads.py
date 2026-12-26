"""The farmsteads along the line about 1950, from Skokie to Milwaukee: their barns, silos, sheds and houses as the period air photographs show them.

  python3 tools/farmsteads.py                  data/farmsteads_1950.json -> src/gen/farms.cpp
  python3 tools/farmsteads.py check            the check alone
  python3 tools/farmsteads.py add <file> ...   readings put into the data file (each the farms of one part of the line: name, mile, photograph, whole, buildings)

data/farmsteads_1950.json has each building's place, length, width and the way it lies, read off the photographs by eye on close-ups and fitted there to
the edges of its roof (about a metre either way), and what it was taken for by its size, shadow and roof: a barn, a silo, a shed or a house. What a
photograph from above cannot give is ASSUMED and is put in here by rule: shade trees about each house; a farmyard of trodden ground between a farm's
buildings (tools/trace_fields.py cuts it into the ground with the fields); and at the first farms read, miles 82 to 85 ("silos": "by rule"), a silo by
every barn of 16 m or more, on the first corner of it that is free. A farm with "whole" set has all of its buildings here: what the scene has there from the
assessor's rolls (houses set down at the middle of their lots) is left out for it.
"""
import json, math, os, re, sys
import numpy as np
from scipy.spatial import cKDTree
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); DATA = os.path.join(ROOT, 'data/farmsteads_1950.json')
KINDS = ['barn', 'shed', 'house', 'silo', 'tree', 'glass']   # src/farm.h: the same order
def load(): return json.load(open(DATA))
def rect(b, grow=0.0):
    """the four corners of a building"""
    c = np.array([b['x'], b['z']]); e = np.array([math.cos(math.radians(b['way'])), math.sin(math.radians(b['way']))]); n = np.array([-e[1], e[0]]); l, w = b['length'] / 2 + grow, b['width'] / 2 + grow
    return np.array([c - e * l - n * w, c + e * l - n * w, c + e * l + n * w, c - e * l + n * w])
def apart(p, q):
    """how far two convex outlines are apart (0: they touch or overlap)"""
    for a in (p, q):
        for i in range(len(a)):
            d = a[(i + 1) % len(a)] - a[i]; n = np.array([-d[1], d[0]]) / max(np.hypot(*d), 1e-9); u, v = p @ n, q @ n
            if u.max() < v.min() or v.max() < u.min(): break
        else: continue
        break
    else: return 0.0
    def seg(a, b, c): t = np.clip(((c - a) @ (b - a)) / max((b - a) @ (b - a), 1e-9), 0, 1); return np.hypot(*(a + (b - a) * t - c))
    return min(min(seg(a[i], a[(i + 1) % len(a)], c) for i in range(len(a)) for c in b) for a, b in ((p, q), (q, p)))
_NEAR = []
def surroundings():
    """what a farm's building must keep clear of, to be asked by place: the roads (points along them, half widths), the tracks, the scene's buildings"""
    if not _NEAR:
        sys.path.insert(0, os.path.join(ROOT, 'tools')); import trace_fields as T
        roads, blds, rows = T.world()[0]; line = np.load(os.path.join(ROOT, 'build/route_line.npy')); q = [T.dens(p, 3.0) for p, w, k in roads if k <= 3]; h = np.concatenate([np.full(len(a), w / 2) for a, (p, w, k) in zip(q, [r for r in roads if r[2] <= 3])])
        rail = np.vstack([line] + [T.dens(np.array([rows[a, :2], rows[int(n), :2]]), 5.0) for a, n in enumerate(rows[:, 2]) if n >= 0]); _NEAR.append((cKDTree(np.vstack(q)), h, cKDTree(rail), cKDTree(np.array([b.mean(0) for b in blds])), blds))
    return _NEAR[0]
def road_gap(o):
    """how far an outline is from the nearest road's edge"""
    R, h, _, _, _ = surroundings(); e = np.vstack([a + (b - a) * t for a, b in zip(o, np.roll(o, -1, axis=0)) for t in np.linspace(0, 1, 7)[:, None]]); d, k = R.query(e, k=6); return float((d - h[k]).min())
def farms():
    """each farm: its buildings as recorded, with the silos (where they are not recorded) and the trees put in by rule"""
    d = load(); _, _, rail, houses, blds = surroundings(); allb = [b for f in d['farms'] for b in f['buildings']]; own_tree = cKDTree(np.array([[b['x'], b['z']] for b in allb])); out = []
    def free(o, gap, own=(), track=14.0):                      # clear of the roads, the tracks, the scene's buildings and the farms' own
        c = o.mean(0); r = np.hypot(*(o - c).T).max()
        if rail.query(c)[0] < track + r or road_gap(o) < 2.0: return False
        return all(apart(o, rect(allb[i])) >= gap for i in own_tree.query_ball_point(c, 60)) and all(apart(o, rect(b)) >= gap for b in own) and all(apart(o, blds[i]) >= gap for i in houses.query_ball_point(c, 60))
    for f in d['farms']:
        own = []; rnd = np.random.default_rng(int(abs(f['buildings'][0]['x']) * 13) % 2 ** 31)
        for b in f['buildings'] if f.get('silos') == 'by rule' else []:
            if b['kind'] != 'barn' or b['length'] < 16: continue
            e = np.array([math.cos(math.radians(b['way'])), math.sin(math.radians(b['way']))]); n = np.array([-e[1], e[0]]); r = 2.1 + 0.3 * rnd.random(); places = []
            for s in rnd.permutation(2) * 2 - 1:
                for t in rnd.permutation(2) * 2 - 1: places.append(np.array([b['x'], b['z']]) + e * s * (b['length'] / 2 - r - 0.8) + n * t * (b['width'] / 2 + r + 0.7))
            for s in (-1, 1): places.append(np.array([b['x'], b['z']]) + e * s * (b['length'] / 2 + r + 0.7) + n * 2.2)
            for c in places:
                s = {'kind': 'silo', 'x': float(c[0]), 'z': float(c[1]), 'way': b['way'], 'length': 2 * r, 'width': 2 * r}
                if free(rect(s), 0.4, own): own.append(s); break
        for b in f['buildings']:
            if b['kind'] != 'house': continue
            for k in range(7):
                a = 2 * math.pi * (k + rnd.random()) / 7; r = 9.5 + 6 * rnd.random(); s = {'kind': 'tree', 'x': b['x'] + math.cos(a) * r, 'z': b['z'] + math.sin(a) * r, 'way': 0.0, 'length': 1.0, 'width': 1.0, 'high': 10 + 6 * rnd.random()}
                if free(rect(s), 3.2, own) and all(apart(rect(s), rect(t)) > 5 for t in own if t['kind'] == 'tree'): own.append(s)
        out.append({'name': f['name'], 'whole': f.get('whole', False), 'buildings': f['buildings'] + own})
    return out
def hull(p):
    p = sorted(map(tuple, p)); h = []
    for q in (p, p[::-1]):
        s = []
        for c in q:
            while len(s) > 1 and (s[-1][0] - s[-2][0]) * (c[1] - s[-2][1]) - (s[-1][1] - s[-2][1]) * (c[0] - s[-2][0]) <= 0: s.pop()
            s.append(c)
        h += s[:-1]
    return np.array(h)
def yards(F):
    """the farmyards: round each farm with a barn, the ground its buildings (its trees left out) stand about"""
    return [hull(np.vstack([rect(b, 4.5) for b in f['buildings'] if b['kind'] != 'tree'])) for f in F if any(b['kind'] in ('barn', 'glass') for b in f['buildings'])]
def add(files):
    """readings put into the data file: a farm read before at the same place (its first building within 25 m of one of the new one's) gives way"""
    d = load() if os.path.exists(DATA) else {'farms': []}; new = [f for p in files for f in json.load(open(p))['farms'] if f['buildings']]; K = cKDTree(np.array([[b['x'], b['z']] for f in new for b in f['buildings']]))
    old = [f for f in d['farms'] if K.query([f['buildings'][0]['x'], f['buildings'][0]['z']])[0] > 25]; print('farms: %d kept, %d replaced, %d new' % (len(old), len(d['farms']) - len(old), len(new)))
    d['farms'] = sorted(old + new, key=lambda f: -f['buildings'][0]['z']); save(d)
def save(d):
    keys = ('name', 'mile', 'photograph', 'whole', 'silos'); row = lambda f: '{' + ', '.join('%s: %s' % (json.dumps(k), json.dumps(f[k])) for k in keys if k in f) + ', "buildings": [\n  ' + ',\n  '.join(json.dumps(b) for b in f['buildings']) + ']}'
    with open(DATA, 'w') as o: o.write('{"note": ' + json.dumps(NOTE) + ',\n"farms": [\n' + ',\n'.join(row(f) for f in d['farms']) + ']}\n')
NOTE = ('Farm buildings read off the period air photographs by eye, 26 December 2026: place (x east, z south, metres), length, width, and the way the length lies (degrees from east towards '
        'south). Kinds by size, shadow and roof. whole: all of the farm is here, the scene has none of its own there. See tools/farmsteads.py.')
def glass():
    """the florists' glasshouses among the buildings of data/found_1950.json, bay by bay: a range is so many bays side by side, their ridges along its length or, "ridge": "width", across it. What is on each side of a bay goes with it"""
    out = []; p = os.path.join(ROOT, 'data/found_1950.json')
    for b in [b for q in json.load(open(p))['places'] for b in q['buildings'] if b['type'] == 'glass'] if os.path.exists(p) else []:
        l, w, way = b['length'], b['width'], b['way']
        if b.get('ridge') == 'width': l, w, way = w, l, way + 90
        n = b.get('bays') or max(1, int(round(w / 7.0))); g = math.radians(way); across = np.array([-math.sin(g), math.cos(g)])
        k = max(1, math.ceil(l / 62.0)); along = np.array([math.cos(g), math.sin(g)])              # (a record's length goes to 63 m: a longer range is so many pieces end to end)
        for i, j in [(i, j) for i in range(n) for j in range(k)]: c = np.array([b['x'], b['z']]) + across * w * ((i + .5) / n - .5) + along * l * ((j + .5) / k - .5); out.append({'kind': 'glass', 'x': float(c[0]), 'z': float(c[1]), 'way': way, 'length': l / k, 'width': w / n, 'seed': (1 if i else 0) | (2 if i < n - 1 else 0)})
    C = np.array([[b['x'], b['z']] for b in out]).reshape(-1, 2)
    for i, b in enumerate(out):                                              # bays read one by one: is another beside this one?
        g = math.radians(b['way']); e = np.array([math.cos(g), math.sin(g)]); d = C - C[i]
        for j in np.nonzero(np.hypot(*d.T) < 40)[0]:
            o = out[j]; t = float(d[j] @ np.array([-e[1], e[0]]))
            if j != i and abs((o['way'] - b['way'] + 90) % 180 - 90) < 3 and abs(d[j] @ e) < 6 and abs(abs(t) - (b['width'] + o['width']) / 2) < 0.9: b['seed'] |= 1 if t < 0 else 2
    return out
def glasshouses():
    """the glasshouses as places of their own, those within 35 m of one another together, for the tracer to lay a yard about (tools/trace_fields.py)"""
    from scipy.sparse.csgraph import connected_components; from scipy.sparse import coo_matrix
    G = glass(); K = cKDTree(np.array([[b['x'], b['z']] for b in G]).reshape(-1, 2)); q = np.array(sorted(K.query_pairs(35.0))).reshape(-1, 2) if G else np.zeros((0, 2), int)
    _, l = connected_components(coo_matrix((np.ones(len(q)), (q[:, 0], q[:, 1])), shape=(len(G), len(G))), directed=False) if G else (0, []); return [{'name': 'glasshouses %d' % k, 'buildings': [b for b, m in zip(G, l) if m == k]} for k in sorted(set(l))]
def main():
    F = farms(); rows = []; R = lambda v: ('%.2f' % v) + 'f'
    for i, f in enumerate(F):
        for b in f['buildings']: way = int(round(((b['way'] + 90) % 180 - 90) * 100)); rows.append((b['z'], '{%s,%s,%d,%d,%d,%d,%d}' % (R(b['x']), R(b['z']), way, min(255, round(b.get('high', b['length']) * 4)), min(255, round(b['width'] * 4)), KINDS.index(b['kind']), (i * 37 + 11) % 251)))
    for b in glass(): rows.append((b['z'], '{%s,%s,%d,%d,%d,%d,%d}' % (R(b['x']), R(b['z']), int(round(((b['way'] + 90) % 180 - 90) * 100)), min(255, round(b['length'] * 4)), min(255, round(b['width'] * 4)), KINDS.index('glass'), b['seed'])))
    rows = [r for _, r in sorted(rows)]; whole = []
    for f in F:
        if f['whole']: c = hull(np.vstack([rect(b) for b in f['buildings']])).mean(0); r = max(np.hypot(*(rect(b) - c).T).max() for b in f['buildings']); assert r < 110, f['name']; whole.append((c[1], '{%s,%s,%s}' % (R(c[0]), R(c[1]), R(r + 6))))
    with open(os.path.join(ROOT, 'src/gen/farms.cpp'), 'w') as o:
        o.write('// made by tools/farmsteads.py: do not edit\n#include "../farm.h"\nextern const FarmRec FARMS[]; const FarmRec FARMS[] = {\n' + ',\n'.join(','.join(rows[i:i + 6]) for i in range(0, len(rows), 6)) + '};\nextern const int NFARMS; const int NFARMS = %d;\n' % len(rows))
        o.write('// farms recorded whole: what the scene has within them is left out\nextern const float FARM_WHOLE[][3]; const float FARM_WHOLE[][3] = {' + ','.join(w for _, w in sorted(whole)) + '};\nextern const int NFARM_WHOLE; const int NFARM_WHOLE = %d;\n' % len(whole))
    n = [sum(b['kind'] == k for f in F for b in f['buildings']) for k in KINDS]; print('farmsteads %d (%d of them whole): %s; glasshouses: %d bays at %d places' % (len(F), len(whole), ', '.join('%d %ss' % (c, k) for c, k in zip(n, KINDS[:-1])), len(glass()), len(glasshouses())))
def check():
    """no building of a farm on another, on a track or on a road, or half in one of the scene's houses"""
    d = load(); B = [(f['name'], f.get('whole'), b) for f in d['farms'] for b in f['buildings']]; bad = 0; _, _, rail, houses, blds = surroundings(); K = cKDTree(np.array([[b['x'], b['z']] for _, _, b in B]))
    for i, (n, whole, b) in enumerate(B):
        o = rect(b); c = o.mean(0)
        for j in K.query_ball_point(c, 60):
            if j > i and apart(o, rect(B[j][2], -0.8)) <= 0 and apart(rect(b, -0.8), rect(B[j][2])) <= 0: print('  overlap: %s %s and %s %s' % (n, b['kind'], B[j][0], B[j][2]['kind'])); bad += 1
        t = rail.query(o)[0].min()
        if t < 9: print('  %s %s: %.1f m from a track' % (n, b['kind'], t)); bad += 1
        g = road_gap(o)
        if g < 0.8: print('  %s %s: %.1f m from a road' % (n, b['kind'], g)); bad += 1
        for j in houses.query_ball_point(c, 40):
            m = blds[j].mean(0); e = np.array([math.cos(math.radians(b['way'])), math.sin(math.radians(b['way']))]); v = m - c
            if not whole and apart(o, blds[j]) <= 0 and max(abs(v @ e) - b['length'] / 2, abs(v @ [-e[1], e[0]]) - b['width'] / 2) >= 3: print('  %s %s: into a house of the scene' % (n, b['kind'])); bad += 1      # (one whose middle is nearer is left out for it: farm_clears)
    print('buildings %d, faults %d' % (len(B), bad))
if __name__ == '__main__':
    if sys.argv[1:2] == ['add']: add(sys.argv[2:])
    if sys.argv[1:2] != ['check']: main()
    check()
