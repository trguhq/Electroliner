"""The farmsteads along the line about 1950: their barns, sheds and houses as the air photograph shows them (a sample: miles 82 to 85, south of Milwaukee).

  python3 tools/farmsteads.py          data/farmsteads_1951.json -> src/gen/farms.cpp
  python3 tools/farmsteads.py check    the check alone

data/farmsteads_1951.json has each building's place, length, width and the way it lies, read off the 1951 photograph by eye (about a metre either
way), and what it was taken for by its size, shadow and roof: a barn, a shed or a house. What a photograph from above cannot give is ASSUMED and is
put in here by rule: a silo by every barn of 16 m or more, on the first corner of it that is free; shade trees about each house; a farmyard of
trodden ground between a farm's buildings (tools/trace_fields.py cuts it into the ground with the fields). A record with "whole" set has all of its
farm's buildings: what the scene has there from the assessor's rolls (houses set down at the middle of their lots) is left out for it.
"""
import json, math, os, re, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); DATA = os.path.join(ROOT, 'data/farmsteads_1951.json')
KINDS = ['barn', 'shed', 'house', 'silo', 'tree']            # src/farm.h: the same order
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
def farms():
    """each farm: its buildings as recorded, with the silos and trees put in by rule"""
    sys.path.insert(0, os.path.join(ROOT, 'tools')); import trace_fields as T
    d = load(); roads, blds, rows = T.scene(); line = np.load(os.path.join(ROOT, 'build/route_line.npy')); allb = [b for f in d['farms'] for b in f['buildings']]; out = []
    P = np.array([[b['x'], b['z']] for b in allb]); lo, hi = P.min(0) - 200, P.max(0) + 200; within = lambda q: ((q > lo) & (q < hi)).all(1).any()
    road = [(T.dens(q), w) for q, w, k in roads if k <= 3 and within(q)]; road = [(q, w) for q, w in road]; near = [c for c in blds if within(c)]; line = line[((line > lo) & (line < hi)).all(1)]
    def free(o, gap, own=(), track=14.0):                      # clear of the roads, the track, the scene's buildings and the farms' own
        c = o.mean(0); r = np.hypot(*(o - c).T).max()
        if np.hypot(*(line - c).T).min() < track + r: return False
        if any(len(q) and np.hypot(*(q - c).T).min() < w / 2 + r + 2.0 for q, w in road): return False
        return all(apart(o, rect(b)) >= gap for b in list(allb) + list(own) if abs(b['x'] - c[0]) + abs(b['z'] - c[1]) < 90) and all(apart(o, q) >= gap for q in near if np.hypot(*(q.mean(0) - c)) < 60)
    for f in d['farms']:
        own = []; rnd = np.random.default_rng(int(abs(f['buildings'][0]['x']) * 13) % 2 ** 31)
        for b in f['buildings']:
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
    return [hull(np.vstack([rect(b, 4.5) for b in f['buildings'] if b['kind'] != 'tree'])) for f in F if any(b['kind'] == 'barn' for b in f['buildings'])]
def main():
    F = farms(); R = lambda v: ('%.2f' % v) + 'f'; rows = []
    for f in F:
        for b in f['buildings']:
            a = math.radians(b['way']); rows.append('{%s,%s,%s,%s,%s,%s,%d,%d}' % (R(b['x']), R(b['z']), R(math.cos(a)), R(math.sin(a)), R(b.get('high', b['length'])), R(b['width']), KINDS.index(b['kind']), (F.index(f) * 37 + 11) % 251))
    whole = [hull(np.vstack([rect(b) for b in f['buildings']])).mean(0).tolist() + [max(np.hypot(*(rect(b) - hull(np.vstack([rect(c) for c in f['buildings']])).mean(0)).T).max() for b in f['buildings'])] for f in F if f['whole']]
    with open(os.path.join(ROOT, 'src/gen/farms.cpp'), 'w') as o:
        o.write('// made by tools/farmsteads.py: do not edit\n#include "../farm.h"\nextern const FarmRec FARMS[]; const FarmRec FARMS[] = {\n' + ',\n'.join(','.join(rows[i:i + 4]) for i in range(0, len(rows), 4)) + '};\nextern const int NFARMS; const int NFARMS = %d;\n' % len(rows))
        o.write('// farms recorded whole: what the scene has within them is left out\nextern const float FARM_WHOLE[][3]; const float FARM_WHOLE[][3] = {' + ','.join('{%s,%s,%s}' % (R(a), R(b), R(c + 6)) for a, b, c in whole) + '};\nextern const int NFARM_WHOLE; const int NFARM_WHOLE = %d;\n' % len(whole))
    n = [sum(b['kind'] == k for f in F for b in f['buildings']) for k in KINDS]; print('farmsteads %d: %s' % (len(F), ', '.join('%d %ss' % (c, k) for c, k in zip(n, KINDS))))
def check():
    """no building of a farm on another, on the track or on a road"""
    d = load(); B = [(f['name'], b) for f in d['farms'] for b in f['buildings']]; bad = 0; sys.path.insert(0, os.path.join(ROOT, 'tools')); import trace_fields as T
    roads, blds, rows = T.scene(); line = np.load(os.path.join(ROOT, 'build/route_line.npy'))
    for i, (n, b) in enumerate(B):
        o = rect(b); c = o.mean(0)
        for m, q in B[i + 1:]:
            if abs(q['x'] - b['x']) + abs(q['z'] - b['z']) < 60 and apart(o, rect(q)) <= 0: print('  overlap: %s %s and %s %s' % (n, b['kind'], m, q['kind'])); bad += 1
        t = min(np.hypot(*(line - k).T).min() for k in o)
        if t < 12: print('  %s %s: %.1f m from the track' % (n, b['kind'], t)); bad += 1
        for q, w, k in roads:
            if k > 3 or np.hypot(*(q - c).T).min() > 400: continue
            g = min(np.hypot(*(T.dens(q) - k_).T).min() for k_ in o) - w / 2
            if g < 1.0: print('  %s %s: %.1f m from a road' % (n, b['kind'], g)); bad += 1; break
    print('buildings %d, faults %d' % (len(B), bad))
if __name__ == '__main__':
    if len(sys.argv) < 2: main()
    check()
