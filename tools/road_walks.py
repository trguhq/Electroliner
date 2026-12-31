#!/usr/bin/env python3
"""Which streets have sidewalks (0.3.2).

A street has them where it is built up, and none where nobody would walk along it: out in the country, through a yard,
along the lake, on a highway through fields. Decided along each street from end to end, over the pieces it is stored in
(tools/build_scene.py lays a street in pieces of 120 m or so; the state changes only where one piece ends and the next
begins), and written into the pieces' flags: 16, ROAD_NO_WALKS (src/scene.h), on those that have none.

  frontage   the share of the street's two sides, over 100 m either way, that has a town building's front within 35 m of the
             roadway's edge (a farm's buildings are not the scene's, a garage does not count, nor anything under 35 m2); a street with
             buildings on one side only, along a railroad or a park, counts by that side, ONE_SIDE of it
  density    the share of the ground within 100 m that such buildings cover
  built up   frontage of FRONT or more, at a density of SPARSE or more (a hamlet of eight or ten houses strung along a country road has
             less); or, among buildings (density of DENSE or more: the cross streets of a block of houses that face the other way),
             frontage of FRONT_DENSE or more
  a gap      between two built-up stretches keeps its walks up to GAP; a stretch shorter than LEAST has none of its own
  in a city  (CITY of the streets within 600 m built up at a density of CITY_DENSE) a street goes on past a park, a cemetery or
             a works with its walks for up to CITY_GAP, and up to CITY_TAIL where it runs out at the lake or into a park
  beyond the ground whose buildings the scene knows (520 m from the line in the city, 840 m north of Howard Street,
             tools/build_scene.py: reach_of) a street is as those are that lie inside it nearby
  a stub     a link between two streets or a dead end shorter than LEAST is as the streets it runs into
  an island  walks that hang together over less than ISLAND in all, at a density below DENSE and not in a city, are none
  a corner   walks that would end between two of them go on to the next, up to CORNER away
  a level crossing, 75 m either side of the tracks, is of one kind: as the period photograph shows it (data/walks_1950.json, read
             by eye), or else as the street is on the whole about it

Works on a generated scene (src/gen/scene_*.cpp), in place, and changes nothing in it but that flag. tools/build_scene.py runs
it on the scene it has just written; alone it does the same (the main line's scene first: the Evanston line's leans on it):
    python3 tools/road_walks.py howard_dempster | evanston | both     (-n: only say what it would do)
"""
import collections, json, math, os, re, sys
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
NO_WALKS = 16; NOT_DRAWN = 1 | 2 | 4                      # (ROAD_BRIDGE, ROAD_TUNNEL, ROAD_WITH_TRACK: drawn otherwise; a street goes on through them)
STEP = 5.0; REACH, MARGIN, WINDOW = 35.0, 8.0, 100.0
FRONT, SPARSE, DENSE, FRONT_DENSE, ONE_SIDE = 0.30, 0.03, 0.06, 0.10, 0.7
GAP, LEAST = 250.0, 150.0
CITY, CITY_DENSE, CITY_GAP, CITY_TAIL = 0.5, 0.08, 800.0, 400.0
CROSS, CORNER, ISLAND = 75.0, 150.0, 300.0; SEEN = os.path.join(ROOT, 'data/walks_1950.json')

def _runs(v): return np.flatnonzero(np.diff(np.concatenate([[0], np.asarray(v, int), [0]]))).reshape(-1, 2)
def _window(x, l, w):
    """the mean of x, a value for each step of length l along a street, over the steps within w of each"""
    s = np.cumsum(l) - l / 2; X = np.concatenate([[0], np.cumsum(x * l)]); S = np.concatenate([[0], np.cumsum(l)])
    a, b = np.searchsorted(s, s - w), np.searchsorted(s, s + w, 'right'); return (X[b] - X[a]) / np.maximum(S[b] - S[a], 1e-9)
def _steps(pts):
    """a piece's middle line in steps of about 5 m: their middles, directions and length"""
    q = np.asarray(pts, float); d = np.diff(q, axis=0); l = np.hypot(*d.T); L = l.sum()
    if L < 1e-6: return np.zeros((0, 2)), np.zeros((0, 2)), 0.0
    m = max(1, int(round(L / STEP))); s = (np.arange(m) + .5) * L / m; c = np.concatenate([[0], np.cumsum(l)]); j = np.clip(np.searchsorted(c, s, 'right') - 1, 0, len(l) - 1)
    while (l[j] < 1e-9).any(): j = np.where(l[j] < 1e-9, np.maximum(j - 1, 0), j)
    u = d[j] / l[j][:, None]; return q[j] + u * (s - c[j])[:, None], u, L / m
def _chains(P, W, K, use):
    """The streets end to end: where pieces meet, the straightest pair goes on in one another. Lists of (piece, laid the other way about)."""
    at = collections.defaultdict(list); end = {}; link = {}
    for i in use:
        q = P[i]
        for e in (0, 1):
            p = q[-1] if e else q[0]; k = len(q) - 2 if e else 1; o = q[k]
            while np.hypot(*(o - p)) < 4 and 0 < k < len(q) - 1: k += -1 if e else 1; o = q[k]
            end[i, e] = (p, (o - p) / max(np.hypot(*(o - p)), 1e-9)); at[round(p[0] * 5), round(p[1] * 5)].append((i, e))
    for key in list(at):
        L = [x for a in (-1, 0, 1) for b in (-1, 0, 1) for x in at.get((key[0] + a, key[1] + b), ()) if np.hypot(*(end[x][0] - np.array(key) / 5)) < 0.45]; C = []
        for n, x in enumerate(L):
            for y in L[n + 1:]:
                c = -float(end[x][1] @ end[y][1])
                if x[0] != y[0] and c > (0.55 if len(L) > 2 else 0.0): C.append((-c - 0.08 * ((K[x[0]] == K[y[0]]) + (abs(W[x[0]] - W[y[0]]) < 0.05)), x, y))
        for _, x, y in sorted(C):
            if x not in link and y not in link: link[x] = y; link[y] = x
    seen = set(); out = []
    for i in use:
        if i in seen: continue
        e = (i, 0); n = 0
        while e in link and n < 9999:                      # back to an end of it (or once round)
            e = link[e]; e = (e[0], 1 - e[1]); n += 1
            if e[0] == i: break
        c = []
        while e[0] not in seen:
            seen.add(e[0]); c.append((e[0], e[1] == 1)); far = (e[0], 1 - e[1])
            if far not in link: break
            e = link[far]
        out.append(c)
    return out

def no_walks(roads, blds, line, reach, seen=None, say=print, trace=None):
    """roads: (kind, flags, width, points) of every street; blds: (type, points) of every building; line: our track, a point
    every 5 m; reach(points, their place along the line): how far out from it the buildings there are known; seen: the crossings read by eye. For each street, whether it has no walks."""
    n = len(roads); K = np.array([r[0] for r in roads]); FL = np.array([r[1] for r in roads]); W = np.array([float(r[2]) for r in roads]); P = [np.asarray(r[3], float) for r in roads]
    use = [i for i in range(n) if K[i] <= 3 and len(P[i]) > 1]; S = {i: _steps(P[i]) for i in use}; use = [i for i in use if len(S[i][0])]
    first = {}; m = 0
    for i in use: first[i] = (m, m + len(S[i][0])); m += len(S[i][0])
    Q = np.vstack([S[i][0] for i in use]); T = np.vstack([S[i][1] for i in use]); l = np.concatenate([np.full(len(S[i][0]), S[i][2]) for i in use]); hw = np.concatenate([np.full(len(S[i][0]), W[i] / 2) for i in use]); N = np.stack([-T[:, 1], T[:, 0]], 1)
    # the town's buildings: which steps of a street have one in front of them, each side, and how much of the ground they cover
    B = [np.asarray(p, float) for t, p in blds if t != 5]; area = np.array([abs((p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]).sum()) / 2 for p in B]); B = [p for p, a in zip(B, area) if a > 35]; area = area[area > 35]
    lo, hi = np.array([p.min(0) for p in B]), np.array([p.max(0) for p in B]); C = (lo + hi) / 2; H = np.hypot(*(hi - lo).T) / 2; tree = cKDTree(Q); hit = np.zeros((len(Q), 2), bool)
    for p, ix in zip(B, tree.query_ball_point(C, H + hw.max() + REACH + MARGIN + STEP, workers=-1)):
        if not ix: continue
        ix = np.asarray(ix); v = p[None] - Q[ix][:, None]; al = (v * T[ix][:, None]).sum(2); la = (v * N[ix][:, None]).sum(2); by = (al.min(1) < MARGIN + STEP / 2) & (al.max(1) > -MARGIN - STEP / 2)
        for side, x in enumerate((-la, la)): f = by & (x.min(1) - hw[ix] < REACH) & (x.min(1) > -2); hit[ix[f], side] = True
    dense = np.array([np.minimum(area[q], 3000.0).sum() if q else 0.0 for q in cKDTree(C).query_ball_point(Q, 100.0, workers=-1)]) / (math.pi * 1e4)
    d, k = cKDTree(line).query(Q); known = d < np.asarray(reach(Q, k * 5.0), float) - 30.0
    # along each street
    chains = _chains(P, W, K, use); built = np.zeros(len(Q), bool); front = np.zeros(len(Q)); near = np.zeros(len(Q)); IX = []
    for c in chains:
        ix = np.concatenate([np.arange(*first[i])[::-1] if rev else np.arange(*first[i]) for i, rev in c]); IX.append(ix)
        sides = [_window(hit[ix, k_], l[ix], WINDOW) for k_ in (0, 1)]; front[ix] = np.maximum((sides[0] + sides[1]) / 2, ONE_SIDE * np.maximum(*sides)); near[ix] = _window(dense[ix], l[ix], WINDOW)
    built = ((front >= FRONT) & (near >= SPARSE)) | ((near >= DENSE) & (front >= FRONT_DENSE)); known |= built
    kn = np.flatnonzero(known); T6 = cKDTree(Q[kn]); isc = (built & (near >= CITY_DENSE))[kn]
    city = np.zeros(len(Q)); at = Q[::4]      # (4,000 at a time: the lists of all of them at once took 11 GB)
    share = np.array([isc[q].mean() if len(q) > 20 else 0.0 for f_ in range(0, len(at), 4000) for q in T6.query_ball_point(at[f_:f_ + 4000], 600.0, workers=-1)]); city = np.repeat(share, 4)[:len(Q)] >= CITY
    state = np.zeros(len(Q), bool)
    for ix in IX:
        v = built[ix].copy(); s = np.concatenate([[0], np.cumsum(l[ix])]); ct = city[ix]; kk = known[ix]
        for a, b in _runs(v):                              # a house or two by themselves
            if s[b] - s[a] < LEAST and not (a == 0 and b == len(v)) and not ct[a:b].mean() > 0.5: v[a:b] = False
        for a, b in _runs(~v):
            most = CITY_GAP if ct[a:b].mean() > 0.5 else GAP
            if a > 0 and b < len(v) and s[b] - s[a] < most: v[a:b] = True
            elif ct[a:b].mean() > 0.5:                      # out to the lake, into a park
                if a > 0: v[a:max(a, np.searchsorted(s, s[a] + CITY_TAIL, 'right') - 1)] = True
                if b < len(v): v[min(b, np.searchsorted(s, s[b] - CITY_TAIL)):b] = True
        state[ix] = v
    # beyond the ground that is known: as the streets inside it are, nearest by (120 steps of them, 600 m of street)
    un = np.flatnonzero(~known)
    if len(un): state[un] = state[kn][T6.query(Q[un], min(120, len(kn)), workers=-1)[1]].mean(1) >= 0.4
    none = np.zeros(n, bool)
    for i in use: a, b = first[i]; none[i] = state[a:b].mean() < 0.5
    # a link or a stub shorter than LEAST, of which its own buildings tell little: as the streets it runs into, by the more of them
    V = cKDTree(np.vstack([P[i] for i in use])); whose = np.concatenate([np.full(len(P[i]), i) for i in use]); length = lambda i: S[i][2] * len(S[i][0]); was = none.copy()
    meet = lambda p, mine: set(whose[V.query_ball_point(p, 0.6)].tolist()) - mine
    for c in chains:
        if sum(length(i) for i, _ in c) >= LEAST: continue
        ends = [P[c[0][0]][-1 if c[0][1] else 0], P[c[-1][0]][0 if c[-1][1] else -1]]; mine = {i for i, _ in c}; by = [was[i] for p in ends for i in meet(p, mine)]
        if by: none[list(mine)] = np.mean(by) > 0.5
    # walks that hang together over less than ISLAND in all, by themselves out in the country, are none (a bridge or a street laid with the track carries them on)
    pair = V.query_pairs(0.6, output_type='ndarray'); a, b = whose[pair[:, 0]], whose[pair[:, 1]]; own = (FL & NOT_DRAWN) == 0; on = ~none | ~own; k = on[a] & on[b]
    net = connected_components(coo_matrix((np.ones(k.sum()), (a[k], b[k])), shape=(n, n)), directed=False)[1]; size, cover, town = np.zeros(n), np.zeros(n), np.zeros(n)
    for i in use:
        if own[i] and not none[i]: a, b = first[i]; size[net[i]] += length(i); cover[net[i]] += length(i) * near[a:b].mean(); town[net[i]] += length(i) * city[a:b].mean()
    none |= (size[net] < ISLAND) & (cover[net] < DENSE * size[net]) & (town[net] < CITY * size[net])
    # a level crossing is of one kind: the pieces that lie within CROSS of the tracks along the street, as the period photograph shows it, or else by what the street is within 160 m
    was = none.copy(); whole = np.concatenate([np.full(first[i][1] - first[i][0], i) for i in use]); at_track = np.zeros(n, bool); eye = json.load(open(SEEN))['crossings'] if seen is None else seen; read = cKDTree([(q['x'], q['z']) for q in eye]) if eye else None
    for c, ix in zip(chains, IX):
        s = np.concatenate([[0], np.cumsum(l[ix])]); mid = (s[1:] + s[:-1]) / 2; j = np.flatnonzero(d[ix] < 6.0)
        for a, b in _runs(np.isin(np.arange(len(ix)), j)):
            m0, m1 = mid[a], mid[b - 1]; w = (mid > m0 - 160) & (mid < m1 + 160); w = w & (d[ix] > 25) if (w & (d[ix] > 25)).sum() >= 8 else w; all_none = was[whole[ix][w]].mean() > 0.5; p0 = 0; far, k = read.query(Q[ix[(a + b - 1) // 2]]) if read else (99, 0)
            if far < 20: all_none = not eye[k]['walks']
            for i, rev in c:
                q0, q1 = s[p0], s[p0 + first[i][1] - first[i][0]]; p0 += first[i][1] - first[i][0]
                if q1 > m0 - CROSS + 1 and q0 < m1 + CROSS - 1: none[i] = all_none; at_track[i] = True
    # walks that end between two corners go on to the next one, or to the street's own end, if it is near
    corner = lambda p, mine: bool(meet(p, mine))
    for c in chains + [[(i, not rev) for i, rev in c[::-1]] for c in chains]:
        far = lambda k: P[c[k][0]][0 if c[k][1] else -1]
        for k in range(len(c) - 1):
            if none[c[k][0]] or not none[c[k + 1][0]] or at_track[c[k + 1][0]] or corner(far(k), {c[k][0], c[k + 1][0]}): continue
            j, go = k + 1, length(c[k + 1][0])
            while j + 1 < len(c) and none[c[j + 1][0]] and not at_track[c[j + 1][0]] and go < CORNER and not corner(far(j), {c[j][0], c[j + 1][0]}): j += 1; go += length(c[j][0])
            if go < CORNER and (j + 1 == len(c) or not none[c[j + 1][0]] or corner(far(j), {c[j][0], c[j + 1][0]})): none[[i for i, _ in c[k + 1:j + 1]]] = False
    none &= np.isin(K, (0, 1, 2, 3)) & ((FL & NOT_DRAWN) == 0)
    if trace is not None: trace.update(Q=Q, I=whole, state=state, known=known, city=city, front=front, near=near, chains=chains, L=l)
    L = np.array([S[i][2] * len(S[i][0]) if i in S else 0.0 for i in range(n)]); o = (K <= 3) & ((FL & NOT_DRAWN) == 0)
    say('sidewalks: %.0f km of street have them, %.0f km have none (%d pieces of %d)' % (L[o & ~none].sum() / 1000, L[none].sum() / 1000, none.sum(), o.sum()))
    return none

# ---- a generated scene, in place ----
_NUM = re.compile(r'-?\d+\.?\d*(?:e-?\d+)?')
def _table(s, name):
    m = re.search(r'static const \w+ ' + name + r'\[\]\s*=\s*\{', s); return m.end(), s.index('};', m.end())
def read_scene(s):
    num = lambda name: np.array(_NUM.findall(s[slice(*_table(s, name))]), float)
    rp, bp = num('rpts').reshape(-1, 2), num('bpts').reshape(-1, 2); r, b = num('roads').reshape(-1, 5), num('blds').reshape(-1, 9)
    return [(int(k), int(f), w, rp[int(a):int(a + n)]) for a, n, w, k, f in r], [(int(t), bp[int(a):int(a + n)]) for a, n, t in b[:, :3]]
def line_reach(which):
    """our track, and how far out from it the scene's buildings are known there (tools/build_scene.py, reach_of)"""
    if which != 'howard_dempster': far = json.load(open(os.path.join(ROOT, 'build/line_%s/route_meta.json' % which))).get('reach', 650.0); return np.load(os.path.join(ROOT, 'build/line_%s/route_line.npy' % which))[:, :2], lambda q, s: np.full(len(q), far)
    import air_photos
    h = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))['howard']; return np.load(os.path.join(ROOT, 'build/route_line.npy'))[:, :2], lambda q, s: np.array([air_photos.reach_at(x, h) for x in s])
def flag_scene(which, write=True, trace=None):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); path = os.path.join(ROOT, 'src/gen/scene_%s.cpp' % which); s = open(path).read(); roads, blds = read_scene(s); mine = len(roads)
    if which != 'howard_dempster':                          # (a line's own scene begins where it leaves the main line: the main line's streets and buildings lie about its first ones)
        r2, b2 = read_scene(open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read()); key = lambda p: (round(float(p[0][0]), 1), round(float(p[0][1]), 1), len(p)); have = {key(r[3]) for r in roads if len(r[3])}; hb = {key(p) for _, p in blds}
        roads = roads + [r for r in r2 if len(r[3]) and key(r[3]) not in have]; blds = blds + [b for b in b2 if key(b[1]) not in hb]
    line, reach = line_reach(which); none = no_walks([(k, f & ~NO_WALKS, w, p) for k, f, w, p in roads], blds, line, reach, trace=trace)[:mine]
    a, b = _table(s, 'roads'); row = iter(none.tolist()); out = re.sub(r'\{(\d+,\d+,[\d.]+f,\d+),(\d+)\}', lambda m: '{%s,%d}' % (m.group(1), (int(m.group(2)) & ~NO_WALKS) | (NO_WALKS if next(row) else 0)), s[a:b])
    assert next(row, None) is None
    if write: open(path, 'w').write(s[:a] + out + s[b:])
    return none
if __name__ == '__main__':
    for which in (('howard_dempster', 'evanston') if 'both' in sys.argv else [a for a in sys.argv[1:] if not a.startswith('-')]): print(which); flag_scene(which, '-n' not in sys.argv)
