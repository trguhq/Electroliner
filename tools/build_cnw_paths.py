#!/usr/bin/env python3
"""The courses of the Chicago & North Western's freight trains (src/gen/cnw_paths.cpp, read by src/cnw.cpp).

The C&NW's tracks are side tracks like any other in the model (src/gen/branches.cpp, laid by tools/build_branches.py), and
that table does not say whose a track is. This tool names the C&NW's running tracks among them and strings them into
courses, each from one edge of the map to another, by rule alone: nothing here is a position. Run it after every run of
tools/build_branches.py (it takes a few seconds and writes nothing but src/gen/cnw_paths.cpp):

    python3 tools/build_cnw_paths.py

Which tracks.
  - The "New Line" (the freight line from Proviso by Valley and Tower KO to St. Francis and Butler: today's map calls it the
    Union Pacific's Milwaukee Subdivision) and the old main line by the lake (Chicago, Evanston, Waukegan, Kenosha, Racine,
    Milwaukee: the Kenosha Subdivision): the lengths of the table that lie on the map's running tracks of those names (not
    its yard tracks, sidings, spurs or crossovers), from the same extracts tools/build_branches.py reads.
  - The Skokie branch (Mayfair to Valley), which today's map no longer has: tools/build_branches.py puts it back as one
    track to the left of our two from Dempster Street to the county line, and tools/freight_tracks.py lays it from south
    of Oakton Street. It is known here as that builder lays it: a track two kilometres long or more that keeps 10 to 45 m
    to the left of our line and is not one of the North Shore's own (no overhead), and whatever track runs on from its end.
  - Not run: the connection from Tower KO to Lake Bluff (it crosses our line on the level at South Upton), the branch to
    Harvard at Kenosha, the passenger terminal's approaches in Chicago, and every yard track, siding and spur.

Courses. The tracks are a graph: a track's points in order, tracks that share an end point, and a step sideways of up
to 9 m from a track's end onto a track that runs on beside it (where the map has one track end beside another without a
switch: the trains would swing across there over 90 m, src/cnw.cpp. No course has such a step since 2 January 2027; the
last was where the Skokie branch came up to the New Line at Valley). An end that meets nothing and lies 600 m or more from our lines is an edge of the map. For every two
edges that a train can run between without turning round, the shortest way is one course and the shortest way that
keeps off it where it can is the other; the C&NW ran left-handed on double track, so each takes the trains for which it
is the left-hand track. Where there is one track, both are that track.

Written: the courses as runs of the table's points (from, to), and the lengths two courses have in common (zones), which
two trains may not be on at once.
"""
import os, re, sys, json, math, glob
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra, connected_components

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIRS = ['build/south', 'build/south2', 'build/south3', 'build/south4', 'build/north2', 'build/wis']      # as tools/build_branches.py
JOIN = 0.75          # two tracks' points this near are one point: the tracks are joined there
STEP_MAX = 9.0       # the most a course steps sideways from a track's end onto the track beside it
STEP_COST = 300.0    # what such a step costs in the search, metres: a joined track is taken before a step
GAP_MAX = 35.0       # the longest gap in a track that a course runs across (see below)
EDGE = 600.0         # an end that meets nothing this far from our lines is an edge of the map
MIN_COURSE = 1500.0  # shorter than this is not a course
OSM_NEAR = 2.5       # a point of the table within this of the map's track is on it
SKOKIE_LAT = (-45.0, -10.0); SKOKIE_MIN = 2000.0      # the band is widened to the widest the branch is laid at (below)
WIRED = 16384        # a track with the North Shore's overhead (tools/nsl_branches.py)
LINES = ['new', 'skokie', 'shore']

def main():
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
    coslat = math.cos(math.radians(meta['lat0']))
    def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
    # ---- the side tracks as they are drawn
    rows = []; pat = re.compile(r'\s*\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\},')
    with open(os.path.join(ROOT, 'src/gen/branches.cpp')) as f:
        inside = False
        for ln in f:
            if 'BRANCH_RAILS_MAIN[]' in ln: inside = True; continue
            if not inside: continue
            m = pat.match(ln)
            if not m: break
            rows.append((float(m.group(1)), float(m.group(2)), float(m.group(3)), int(m.group(4)), int(m.group(5)), int(m.group(6))))
    R = np.array(rows, float); N = len(R); XZ = R[:, :2]; nxt = R[:, 3].astype(int); kind = R[:, 5].astype(int)
    chain_of = np.zeros(N, int); chains = []; a = 0
    while a < N:
        b = a
        while nxt[b] == b + 1 and b + 1 < N: b += 1
        chain_of[a:b + 1] = len(chains); chains.append((a, b + 1)); a = b + 1
    def clen(c): a, b = chains[c]; return float(np.linalg.norm(np.diff(XZ[a:b], axis=0), axis=1).sum()) if b - a > 1 else 0.0
    tan = np.zeros((N, 2))
    for a, b in chains:
        if b - a < 2: continue
        t = np.gradient(XZ[a:b], axis=0); tan[a:b] = t / np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]
    # ---- our own lines: the main line, and the Evanston line (for how far an end lies from either)
    line = np.load(os.path.join(ROOT, 'build/route_line.npy'))[:, :2]; STEP = meta['step']; ltree = cKDTree(line)
    lt = np.gradient(line, axis=0); lt /= np.linalg.norm(lt, axis=1)[:, None]; lright = np.stack([-lt[:, 1], lt[:, 0]], axis=1)
    dl, kl = ltree.query(XZ); lat = ((XZ - line[kl]) * lright[kl]).sum(1)
    away = dl.copy()
    evp = os.path.join(ROOT, 'build/line_evanston/route_line.npy')
    if os.path.exists(evp): away = np.minimum(away, cKDTree(np.load(evp)[:, :2]).query(XZ)[0])
    # ---- the map's running tracks of the two lines, by name
    def line_of(t):
        if t.get('railway') not in ('rail', 'abandoned', 'razed', 'disused') or t.get('service') or t.get('tunnel') not in (None, 'no'): return None
        nm = t.get('name') or ''
        if 'Milwaukee Subdivision' in nm: return 'new'
        if 'Kenosha Subdivision' in nm: return 'shore'
        return None
    samples = {'new': [], 'shore': []}
    files = [os.path.join(d, 'osm_rail.json') for d in DIRS] + ['build/scene/osm_%s.json' % k for k in 'ACN'] + [os.path.relpath(f_, ROOT) for f_ in sorted(glob.glob(os.path.join(ROOT, 'build', 'evanston', 'api', '*.json')))]
    for fn in files:
        p = os.path.join(ROOT, fn)
        if not os.path.exists(p): continue
        for e in json.load(open(p))['elements']:
            if e.get('type') != 'way' or len(e.get('geometry', [])) < 2: continue
            lb = line_of(e.get('tags', {}))
            if not lb: continue
            g = np.array([proj(q['lat'], q['lon']) for q in e['geometry']])
            for i in range(len(g) - 1):
                n = max(1, int(np.linalg.norm(g[i + 1] - g[i]) / 2.0))
                samples[lb].append(g[i] + (g[i + 1] - g[i]) * (np.arange(n + 1) / n)[:, None])
    # (the old main line through the city as it was, three tracks where the map has two: tools/cnw_bank.py)
    import sys; sys.path.insert(0, os.path.join(ROOT, 'tools')); import cnw_bank
    bank = cnw_bank.Line(cnw_bank.middle())
    for o in (-cnw_bank.GAP, 0.0, cnw_bank.GAP): samples['shore'].append(bank.point(np.arange(0.0, bank.a[-1] - 100.0, 2.0), o))          # (short of Clybourn's throat, where the ladders begin)
    label = [None] * len(chains)
    for lb in ('new', 'shore'):
        if not samples[lb]: continue
        d = cKDTree(np.vstack(samples[lb])).query(XZ)[0]
        for c, (a, b) in enumerate(chains):
            if label[c] is None and b - a > 1 and (d[a:b] < OSM_NEAR).mean() >= 0.75: label[c] = lb
    # ... and what carries one of them on where the map has lost a piece of it (tools/cnw_bank.py, carried_on: the bridge over Main Street, Evanston): a short length between two of their ends that join no other track of theirs
    def open_end(p):          # the line one of whose tracks ends here and joins none of the others, or None
        on = {int(chain_of[j]) for j in np.nonzero(np.hypot(*(XZ - p).T) < JOIN)[0] if label[chain_of[j]] is not None}
        if len(on) != 1: return None
        k = on.pop(); return label[k] if min(np.hypot(*(XZ[e] - p)) for e in (chains[k][0], chains[k][1] - 1)) < JOIN else None
    for c, (a, b) in enumerate(chains):
        if label[c] is None and b - a > 1 and clen(c) < 250.0 and not (kind[a:b] & WIRED).any():
            e0, e1 = open_end(XZ[a]), open_end(XZ[b - 1])
            if e0 is not None and e0 == e1: label[c] = e0; print('carried on over a gap in the map: %.0f m of %s at (%.0f, %.0f)' % (clen(c), e0, *XZ[a]))
    # At Clybourn the old main line joins the line from the north-west, and its trains go on over the tracks they share as far as the place that lies farthest from our lines (by Goose Island, a mile
    # off); from there on those tracks come up to the 'L' again. A length of track is parted at that place, and its first part is the main line's.
    south = bank.p[-1]
    for c in [c for c in range(len(chains)) if label[c] == 'shore']:
        for e, way in ((chains[c][0], -tan[chains[c][0]]), (chains[c][1] - 1, tan[chains[c][1] - 1])):
            if np.hypot(*(XZ[e] - south)) > 250: continue
            for j in np.nonzero(np.hypot(*(XZ - XZ[e]).T) < JOIN)[0]:
                k = chain_of[j]; a, b = chains[k]
                if label[k] is not None or j not in (a, b - 1) or clen(k) < 2000 or float((tan[j] if j == a else -tan[j]) @ way) < 0.9: continue
                idx_ = np.arange(a, b) if j == a else np.arange(b - 1, a - 1, -1); m = idx_[int(np.argmax(np.minimum(away[idx_], 1480.0)))]          # (all but at the reach of what is drawn beside our line)
                parts = [(a, m + 1), (m + 1, b)] if j == a else [(m, b), (a, m)]; chains[k] = parts[0]; label[k] = 'shore'; chains.append(parts[1]); label.append(None); chain_of[parts[1][0]:parts[1][1]] = len(chains) - 1
    # ---- the Skokie branch, by the rule it is laid by
    # (the branch does not lie one distance from us all the way: at Northfield it swings out to 68 m, round the yards that stood between
    # the two railroads. How far out it goes is taken from the file it is laid from, data/cnw_skokie_1950.json, with 7 m to spare)
    sk_lo, sk_far = SKOKIE_LAT[0], 50.0
    skp = os.path.join(ROOT, 'data/cnw_skokie_1950.json')
    if os.path.exists(skp):
        out = max(abs(float(o)) for _, o in json.load(open(skp))['offsets'])
        sk_lo = min(sk_lo, -(out + 7.0)); sk_far = max(sk_far, out + 12.0)
    for c, (a, b) in enumerate(chains):
        if label[c] is not None or clen(c) < SKOKIE_MIN or (kind[a:b] & WIRED).any(): continue
        ok = (lat[a:b] >= sk_lo) & (lat[a:b] <= SKOKIE_LAT[1]) & (dl[a:b] < sk_far) & (kl[a:b] * STEP > meta['howard'])
        if ok.mean() >= 0.9: label[c] = 'skokie'
    alltree = cKDTree(XZ); grew = True
    while grew:          # ... and the track that runs on from an end of it (the C&NW's own line from south of Oakton Street)
        grew = False
        for c, (a, b) in enumerate(chains):
            if label[c] != 'skokie': continue
            for e, inward in ((a, tan[a]), (b - 1, -tan[b - 1])):
                for j in alltree.query_ball_point(XZ[e], JOIN):
                    cj = chain_of[j]
                    if label[cj] is not None or j not in (chains[cj][0], chains[cj][1] - 1) or (kind[chains[cj][0]:chains[cj][1]] & WIRED).any(): continue
                    out = tan[j] if j == chains[cj][0] else -tan[j]          # the way that track runs on from the shared point
                    if float(out @ -inward) > 0.97 and clen(cj) > 200.0: label[cj] = 'skokie'; grew = True
    for lb in LINES: print('%-7s %3d lengths of track, %6.1f km' % (lb, sum(1 for l in label if l == lb), sum(clen(c) for c in range(len(chains)) if label[c] == lb) / 1000))
    # ---- the graph
    use = np.array([label[chain_of[i]] is not None for i in range(N)]); idx = np.nonzero(use)[0]; node = -np.ones(N, int); node[idx] = np.arange(len(idx))
    tree = cKDTree(XZ[idx]); ei = []; ej = []; ew = []; steps = {}; joined_end = set()
    def edge(i, j, w): ei.append(node[i]); ej.append(node[j]); ew.append(w)
    for c, (a, b) in enumerate(chains):
        if label[c] is None: continue
        for i in range(a, b - 1): edge(i, i + 1, float(np.linalg.norm(XZ[i + 1] - XZ[i])) + 1e-6)
        for e in (a, b - 1):
            best = {}
            for q in tree.query_ball_point(XZ[e], STEP_MAX):
                j = int(idx[q]); cj = chain_of[j]
                if cj == c: continue
                d = float(np.linalg.norm(XZ[j] - XZ[e]))
                if cj not in best or d < best[cj][0]: best[cj] = (d, j)
            for cj, (d, j) in best.items():
                if d <= JOIN: edge(e, j, d + 0.01); joined_end.add(e); joined_end.add(j)
                elif abs(float(tan[e] @ tan[j])) > 0.95: edge(e, j, d + STEP_COST); steps[(min(e, j), max(e, j))] = d
            # ... and a gap in one track: its next length begins up to GAP_MAX further on, in line with it (none since 2 January 2027: until then the two
            # tracks over Main Street, Evanston, had one of 21 m, where the extracts of the map that are read do not quite meet)
            for q in tree.query_ball_point(XZ[e], GAP_MAX):
                j = int(idx[q]); cj = chain_of[j]
                if cj == c or cj in best or j not in (chains[cj][0], chains[cj][1] - 1): continue
                v = XZ[j] - XZ[e]; d = float(np.linalg.norm(v))
                off = max(float(np.linalg.norm(v - tan[e] * (tan[e] @ v))), float(np.linalg.norm(v - tan[j] * (tan[j] @ v))))          # how far out of line the two ends are
                if d > JOIN and off < 1.5: edge(e, j, d + STEP_COST); steps[(min(e, j), max(e, j))] = d
    n = len(idx); W = coo_matrix((ew + ew, (ei + ej, ej + ei)), shape=(n, n)).tocsr()
    ncomp, comp = connected_components(W, directed=False)
    # ---- the edges of the map: an end that is joined to nothing, far from our lines, and not a second track's stub beside a
    # track that runs on (where two tracks end side by side at the edge, each is within 150 m of the other's end)
    terms = []
    for c, (a, b) in enumerate(chains):
        if label[c] is None: continue
        for e in (a, b - 1):
            if e in joined_end or away[e] < EDGE: continue
            stub = False
            for q in tree.query_ball_point(XZ[e], STEP_MAX):
                j = int(idx[q]); cj = chain_of[j]
                if cj != c and min(j - chains[cj][0], chains[cj][1] - 1 - j) * 7.62 > 150.0: stub = True
            if not stub: terms.append(e)
    clusters = []
    for e in terms:
        for cl in clusters:
            if comp[node[cl[0]]] == comp[node[e]] and min(np.linalg.norm(XZ[e] - XZ[q]) for q in cl) < 150.0: cl.append(e); break
        else: clusters.append([e])
    print('%d edges of the map (%d track ends)' % (len(clusters), len(terms)))
    def path(Wm, src, dst):
        dist, pred, source = dijkstra(Wm, directed=False, indices=[node[e] for e in src], return_predecessors=True, min_only=True)
        t = min((node[e] for e in dst), key=lambda q: dist[q])
        if not np.isfinite(dist[t]): return None
        p = [t]
        while pred[p[-1]] >= 0: p.append(pred[p[-1]])
        return [int(idx[q]) for q in p[::-1]]
    def straight(p):          # a train does not turn round: no two pieces of track on the way point against each other (a joint or a step sideways is not a piece)
        d = []
        for k in range(len(p) - 1):
            if chain_of[p[k]] != chain_of[p[k + 1]]: continue
            v = XZ[p[k + 1]] - XZ[p[k]]; l = float(np.linalg.norm(v))
            if l > 0.5: d.append(v / l)
        d = np.array(d)
        return len(d) < 2 or float((d[:-1] * d[1:]).sum(1).min()) > 0.3
    def plen(p): return float(np.linalg.norm(np.diff(XZ[p], axis=0), axis=1).sum())
    courses = []
    for ia in range(len(clusters)):
        for ib in range(ia + 1, len(clusters)):
            A, B = clusters[ia], clusters[ib]
            if comp[node[A[0]]] != comp[node[B[0]]]: continue
            p1 = path(W, A, B)
            if p1 is None or not straight(p1) or plen(p1) < MIN_COURSE: continue
            on1 = np.zeros(n, bool); on1[node[p1]] = True
            W2 = W.tocoo(); w2 = np.where(on1[W2.row] | on1[W2.col], W2.data * 5.0, W2.data); W2 = coo_matrix((w2, (W2.row, W2.col)), shape=(n, n)).tocsr()
            p2 = path(W2, A, B)
            if p2 is None or not straight(p2): p2 = p1
            shared = np.array([on1[node[q]] for q in p2]); seg = np.linalg.norm(np.diff(XZ[p2], axis=0), axis=1)
            common = float(seg[shared[:-1] & shared[1:]].sum()) / max(plen(p2), 1.0)
            if common > 0.85: p2 = p1
            # which is the left-hand track, running from A to B: where the two stand apart, the side p2 lies on of p1
            side = 0.0
            if p2 is not p1:
                t1 = cKDTree(XZ[p1]); d, k = t1.query(XZ[p2]); k = np.clip(k, 1, len(p1) - 2); far = d > 2.0
                tv = XZ[np.array(p1)[k + 1]] - XZ[np.array(p1)[k - 1]]; rel = XZ[p2] - XZ[np.array(p1)[k]]
                side = float(np.sign(tv[far, 0] * rel[far, 1] - tv[far, 1] * rel[far, 0]).sum())          # > 0: p2 to the right of p1 (x east, z south)
            ab, ba = (p1, p2) if side >= 0 else (p2, p1)          # A to B on the left-hand one, B to A on the other (its own left)
            labs = set(label[chain_of[q]] for q in p1) | set(label[chain_of[q]] for q in p2)
            ln = 1 if 'skokie' in labs else 0 if 'new' in labs else 2
            # the way "out of Chicago": north, or west where the track runs more east and west than north and south
            dx, dz = XZ[p1[-1]] - XZ[p1[0]]; out = (-dz if abs(dz) >= abs(dx) else -dx) > 0
            first = len(courses)
            courses.append({'pts': ab, 'line': ln, 'out': bool(out), 'twin': first + 1, 'single': p2 is p1})
            courses.append({'pts': ba[::-1], 'line': ln, 'out': not out, 'twin': first, 'single': p2 is p1})
    # ---- written as runs of the table's points
    for c in courses:
        p = c['pts']; runs = []; a = 0
        while a < len(p):
            b = a
            while b + 1 < len(p) and abs(p[b + 1] - p[b]) == 1 and chain_of[p[b + 1]] == chain_of[p[b]] and (b == a or p[b + 1] - p[b] == p[b] - p[b - 1]): b += 1
            runs.append((p[a], p[b])); a = b + 1
        c['runs'] = runs; c['arc'] = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(XZ[p], axis=0), axis=1))]); c['len'] = float(c['arc'][-1])
    # ---- what two courses have in common
    zones = []
    for i, c in enumerate(courses):
        for j, d in enumerate(courses):
            if j <= i: continue
            where = {q: k for k, q in enumerate(d['pts'])}
            hit = np.array([q in where for q in c['pts']]); k = 0
            while k < len(hit):
                if not hit[k]: k += 1; continue
                m = k
                while m + 1 < len(hit) and hit[m + 1]: m += 1
                if c['arc'][m] - c['arc'][k] >= 20.0:
                    ja, jb = where[c['pts'][k]], where[c['pts'][m]]
                    zones.append((i, float(c['arc'][k]), float(c['arc'][m]), j, float(min(d['arc'][ja], d['arc'][jb])), float(max(d['arc'][ja], d['arc'][jb])), 1 if jb > ja else 0))
                k = m + 1
    # ---- the report
    def where_(q): return 'our mile %.2f, %+.0f m' % (kl[q] * STEP / 1609.344, lat[q])
    names = ['the New Line', 'the Skokie branch and the New Line beyond Valley', 'the old main line by the lake']
    for i, c in enumerate(courses):
        p = c['pts']; st = [(float(c['arc'][k]), steps.get((min(p[k], p[k + 1]), max(p[k], p[k + 1])))) for k in range(len(p) - 1)]
        st = [(a_, d_) for a_, d_ in st if d_ is not None]
        print('course %2d  %-48s %6.2f km  %s  %s -> %s; %d runs%s%s' % (i, names[c['line']], c['len'] / 1000, 'outward' if c['out'] else 'inward ', where_(p[0]), where_(p[-1]), len(c['runs']),
              '; one track, both ways (with %d)' % c['twin'] if c['single'] else '; twin %d' % c['twin'], ''.join('; a step or gap of %.1f m at %.0f m' % (d_, a_) for a_, d_ in st)))
    for i, c in enumerate(courses):          # left-handed: at three places along each course of a pair, how far to its right the other one's track is
        if c['single']: continue
        d = courses[c['twin']]; t2 = cKDTree(XZ[d['pts']]); out = []
        for fr in (0.25, 0.5, 0.75):
            k = int(len(c['pts']) * fr); P = XZ[c['pts'][k]]; t = XZ[c['pts'][k + 1]] - XZ[c['pts'][k - 1]]; t = t / np.linalg.norm(t)
            Q = XZ[d['pts'][t2.query(P)[1]]]; out.append(float((Q - P) @ np.array([-t[1], t[0]])))
        print('  course %2d: the other way\'s track is %s m to its right at a quarter, half and three quarters of its length' % (i, ', '.join('%+.1f' % v for v in out)))
    for z in zones: print('  courses %d and %d share track: %.0f to %.0f m of the one, %.0f to %.0f m of the other, %s' % (z[0], z[3], z[1], z[2], z[4], z[5], 'the same way' if z[6] else 'opposite ways'))
    # ---- src/gen/cnw_paths.cpp
    with open(os.path.join(ROOT, 'src/gen/cnw_paths.cpp'), 'w') as f:
        f.write('// Generated by tools/build_cnw_paths.py: the courses of the Chicago & North Western\'s freight trains over the side tracks\n// (src/gen/branches.cpp). Do not edit. Made anew after every run of tools/build_branches.py.\n#include "../cnw.h"\n')
        f.write('// how many points the table of side tracks had when this was made (the courses are runs of its points: with any other table they are not used)\nextern const int CNW_RAILS_N = %d;\n' % N)
        f.write('// a run of the side tracks\' points: from, to (both taken; counting down where from is the greater)\nextern const CnwRun CNW_RUNS[] = {\n')
        k = 0
        for c in courses:
            c['first'] = k; k += len(c['runs'])
            f.write('  ' + ' '.join('{%d, %d},' % r for r in c['runs']) + '\n')
        f.write('  {0, 0}\n};\n')
        f.write('// a course: its runs (first, how many); its line (0 the New Line, 1 the Skokie branch and the New Line beyond Valley, 2 the old main\n// line by the lake); 1 if it runs out of Chicago; the course the other way; 1 if both are one track; its length, m; its first point (x, z)\n')
        f.write('extern const CnwCourse CNW_COURSES[] = {\n' + ''.join('  {%d, %d, %d, %d, %d, %d, %.1ff, %.2ff, %.2ff},\n' % (c['first'], len(c['runs']), c['line'], 1 if c['out'] else 0, c['twin'], 1 if c['single'] else 0, c['len'], XZ[c['pts'][0]][0], XZ[c['pts'][0]][1]) for c in courses) + '  {0, 0, 0, 0, 0, 0, 0, 0, 0}\n};\nextern const int CNW_NCOURSES = %d;\n' % len(courses))
        f.write('// track that two courses have in common: course, from, to along it; the other course, from, to along that; 1 if they run it the same way\n')
        f.write('extern const CnwZone CNW_ZONES[] = {\n' + ''.join('  {%d, %.1ff, %.1ff, %d, %.1ff, %.1ff, %d},\n' % z for z in zones) + '  {0, 0, 0, 0, 0, 0, 0}\n};\nextern const int CNW_NZONES = %d;\n' % len(zones))
    print('%d courses, %.1f km in all, %d runs, %d zones -> src/gen/cnw_paths.cpp' % (len(courses), sum(c['len'] for c in courses) / 1000, sum(len(c['runs']) for c in courses), len(zones)))

if __name__ == '__main__': main()
