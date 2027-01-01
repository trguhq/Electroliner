#!/usr/bin/env python3
"""One world for every line: which rows of each line's scene stand there for the others.

    python3 tools/line_views.py                       every line that leaves the main line
    python3 tools/line_views.py ravenswood ...        those named

Each line has a scene of its own (src/gen/scene_<line>.cpp, tools/build_scene.py), and where two lines run near one another both scenes
have the same houses. Whatever line is driven, the country about the others is there as well, straight from their own scenes' tables:
src/line.cpp puts the rows named here, by the tiles of the wide ground, into an area of the far city (src/far_city.h) for each other
line, when a line is chosen. So that nothing stands twice, every house, street, tree, parking lot and grave marker of the world
belongs to one scene: to the main line's where that has it, else to the first of the others that does. This writes, for each line,

  own       the line's own rows that no scene or table before it has (the main line's; the tables of the far city,
            src/gen/far_city.cpp and src/gen/far_<line>.cpp; the lines before this one in the alphabet): what every other line shows;
  of_main   the main line's rows beyond the place where the two part that this line's scene has not: what this line shows of it.

A bit to each row, in the order of the scene's tables, and how many rows there were: a scene made anew asks for this anew
(tools/build_scenes.py runs it when it has written them all). All of them are marked, garages, lanes and every tree too: where the
free camera comes close the ground is to look as it does from the line itself. From afar the program leaves those out, as they are in
the city beyond the bends (src/world.cpp: far_house_shown, far_tree_shown). Where on its own line a train sees them from, and how
far off it is then, the program finds itself (src/line.cpp, other_city).

Writes src/gen/views_<line>.cpp.
"""
import glob, json, os, re, sys
import numpy as np
from scipy.spatial import cKDTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SECTION = 200.0
# m from the track of the line driven: how far off a train has them (beyond, what stands nearer hides it: a tile of 400 m by its middle)
OFF = {'own': 1800.0, 'of_main': 2000.0}
# m from a line's own track: how much of the main line it needs. The free camera flies 6,000 m off its line (src/sim.cpp, FREE_REACH) and sees a tile 6,600 m off (src/world.cpp, far_reach)
LIMIT = 12600.0
MAIN_REACH = (520.0, 840.0)                       # what stands nearer than this to the main line's track is its own scene's affair: south of Howard Street, and north of it (tools/build_scene.py, BLD_REACH_CITY and BLD_REACH)
# (and about a line's own track, its own scene's: the streets as far as it goes, all else as far as it has garages and every tree: tools/build_line.py, `reach` and `far`, in that line's route_meta.json)
LANE, RUNNING = 5, 6                              # (src/scene.h, ROAD_PATH: a lane, an alley, a walk in a park; ROAD_TRACK: a running track, and from there on what is traced of a school's grounds)
KINDS = ('buildings', 'streets', 'trees', 'parking lots', 'grave markers')

class Scene:
    """a scene's buildings, streets, trees, parking lots and grave markers as its file has them"""
    def __init__(s, name):
        t = open(os.path.join(ROOT, 'src/gen/%s.cpp' % name)).read()
        def rows(what, wide):
            m = re.search(r'static const [A-Za-z]+ %s\[\] = \{(.*?)\n?\};' % what, t, re.S)
            v = np.array([q for q in re.sub(r'[{}f\s]', '', m.group(1)).split(',') if q], float) if m else np.zeros(0); return v[:len(v) // wide * wide].reshape(-1, wide)
        s.b, s.r, s.t, s.l, s.g, bp, rp = rows('blds', 9), rows('roads', 5), rows('trees', 4), rows('lots', 9), rows('stones', 5), rows('bpts', 2), rows('rpts', 2)
        s.secs = [rows(n, 1)[:, 0].astype(int) for n in ('bldSec', 'roadSec', 'treeSec', 'lotSec', 'stoneSec')] if 'bldSec[]' in t else None
        if s.secs: s.l, s.g = s.l[:s.secs[3][-1]], s.g[:s.secs[4][-1]]            # (the two lists end in a row of noughts)
        s.bq = [bp[int(a):int(a) + int(n)] for a, n in s.b[:, :2]]; s.rq = [rp[int(a):int(a) + int(n)] for a, n in s.r[:, :2]]
        s.bc = np.array([q.mean(0) if len(q) else (1e9, 1e9) for q in s.bq]).reshape(-1, 2); s.rc = np.array([q.mean(0) if len(q) else (1e9, 1e9) for q in s.rq]).reshape(-1, 2)
        s.area = np.array([abs(area(q)) for q in s.bq]); s.rad = np.array([np.hypot(*(q - c).T).max() if len(q) else 0.0 for q, c in zip(s.bq, s.bc)])
    def places(s): return [s.bc, s.rc, s.t[:, :2], s.l[:, :2], s.g[:, :2]]        # where each row stands, kind by kind
def area(q): return 0.5 * float(np.dot(q[:, 0], np.roll(q[:, 1], -1)) - np.dot(q[:, 1], np.roll(q[:, 0], -1))) if len(q) else 0.0
def inside(p, q):
    a, b = p, np.roll(p, -1, axis=0); x, z = q[:, 0][:, None], q[:, 1][:, None]
    with np.errstate(all='ignore'): return (((a[:, 1] > z) != (b[:, 1] > z)) & (x < a[:, 0] + (z - a[:, 1]) * (b[:, 0] - a[:, 0]) / (b[:, 1] - a[:, 1]))).sum(1) % 2 == 1
def share(p, q):
    """how much of an outline lies in another"""
    if (p.min(0) >= q.max(0)).any() or (p.max(0) <= q.min(0)).any(): return 0.0
    g = np.stack(np.meshgrid(*[np.linspace(a, b, 12)[1:-1] for a, b in zip(p.min(0), p.max(0))]), -1).reshape(-1, 2); g = g[inside(p, g)]; return float(inside(q, g).mean()) if len(g) else 0.0
def buildings_too(A, ask, B):
    """which of A's buildings `ask` stand in B as well: the same outline, or one that lies in it or that it lies in for a quarter"""
    key = lambda q: (round(float(q[0, 0]), 1), round(float(q[0, 1]), 1), len(q)); have = {key(q) for q in B.bq if len(q)}; T = cKDTree(B.bc); big = np.flatnonzero(B.rad > 40); out = set()
    for i in ask:
        if key(A.bq[i]) in have: out.add(i); continue
        near = set(T.query_ball_point(A.bc[i], A.rad[i] + 40)) | {int(k) for k in big if np.hypot(*(B.bc[k] - A.bc[i])) < A.rad[i] + B.rad[k]}
        if any(max(share(A.bq[i], B.bq[k]), share(B.bq[k], A.bq[i])) > 0.25 for k in near): out.add(i)
    return out
def dense(q, step=4.0): return np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / step) + 1))[:, None] for a, b in zip(q[:-1], q[1:])])
def streets(S): return ((S.r[:, 3] <= 3) | (S.r[:, 3] == LANE)) & (S.r[:, 1] >= 2) & (S.r[:, 4].astype(int) & (2 | 4) == 0)      # (and lanes; no water; none in a tunnel; none that the track lies in)
def grounds(S): return (S.r[:, 3] >= RUNNING) & (S.r[:, 1] >= 1) & (S.secs is not None)      # (a running track, courts, bleachers: a scene's; in a table of the far city the same numbers are a railroad's ground, a quay, a deck)
def streets_too(A, ask, B):
    """which of A's streets run along one of B's for the half of their length, and which of its other rows B has too"""
    k = np.flatnonzero(streets(B)); T = cKDTree(np.vstack([dense(B.rq[i]) for i in k])); st = streets(A); key = lambda S, i: (int(S.r[i, 3]), int(S.r[i, 1]), tuple(S.rc[i].round(0))); have = {key(B, i) for i in np.flatnonzero(grounds(B))}
    return {i for i in ask if ((T.query(dense(A.rq[i]))[0] < 5.0).mean() > 0.5 if st[i] else key(A, i) in have)}
def near_too(a, ask, b, off): return set(np.asarray(ask)[cKDTree(b).query(a[ask])[0] < off].tolist()) if len(ask) and len(b) else set()
def too(A, k, ask, B):
    """which of A's rows `ask` of a kind stand in B as well (a tree: one within 6 m of it; a lot: one about the same middle; a grave marker: B has markers in that cemetery)"""
    if k == 0: return buildings_too(A, ask, B)
    if k == 1: return streets_too(A, ask, B)
    a, b = A.places()[k], B.places()[k]; return near_too(a, ask, b, (6.0, 12.0, 30.0)[k - 2])
def pick(S, near, lim, apart, first, others):
    """the rows of S, kind by kind: no farther from the track `near` than lim; from the row `first` of each kind on; farther from each track of `apart` than it says, a street than its second number (what is nearer is that line's own scene's affair); and none that
    one of the others has too"""
    N = cKDTree(near); F = [(cKDTree(t), d, r) for t, d, r in apart if len(t)]; out = []
    for k, c in enumerate(S.places()):
        if not len(c): out.append([]); continue
        on = np.arange(len(c)) >= first[k]
        if lim < 1e8: on &= N.query(c)[0] <= lim
        for t, d, r in F: on &= t.query(c)[0] > (r if k == 1 else d)
        if k == 1: on &= streets(S) | grounds(S)
        ask = np.flatnonzero(on).tolist()
        for O in others: gone = too(S, k, ask, O); ask = [i for i in ask if i not in gone]
        out.append(ask)
    return out
def bits(on):
    """(the row the bits begin at, the bytes)"""
    if not len(on): return 0, [0]
    k = min(on) // 8; v = [0] * (max(on) // 8 - k + 1)
    for i in on: v[(i >> 3) - k] |= 1 << (i & 7)
    return k * 8, v
def lines(): return sorted(d for d in (os.path.basename(f)[6:-4] for f in glob.glob(os.path.join(ROOT, 'src/gen/scene_*.cpp'))) if os.path.exists(os.path.join(ROOT, 'build/line_%s/route_meta.json' % d)))      # (those that leave the main line)
def main(names):
    every = lines(); trunk = np.load(os.path.join(ROOT, 'build/route_line.npy')); M = Scene('scene_howard_dempster'); S = {n: Scene('scene_' + n) for n in every[:max(every.index(n) for n in names) + 1]}
    far = [Scene(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(ROOT, 'src/gen/far_*.cpp')))]      # (tools/far_city.py: tables that every line has)
    for line in names:
        meta = json.load(open(os.path.join(ROOT, 'build/line_%s/route_meta.json' % line))); own = np.load(os.path.join(ROOT, 'build/line_%s/route_line.npy' % line)); s0, step = meta['s0'], meta['step']
        k0, kA, kH = int(round(s0 / step)), int(round(s0 / SECTION)), int(round(meta['howard'] / step)); own = own[k0:]
        views = [('own', S[line], pick(S[line], own, 1e9, [(trunk[k0:kH], MAIN_REACH[0], MAIN_REACH[0]), (trunk[max(k0, kH):], MAIN_REACH[1], MAIN_REACH[1])], [0] * 5, [M] + far + [S[n] for n in every[:every.index(line)]]), 1e9),
                 ('of_main', M, pick(M, own, LIMIT, [(own, meta.get('far', meta['reach']), meta['reach'])], [int(v[kA]) for v in M.secs], [S[line]]), LIMIT)]
        out = ['// GENERATED by tools/line_views.py %s - do not edit. Which rows of this line\'s scene are its own, seen from every other line, and which of the main line\'s are seen from it: the buildings, streets, trees, parking\n'
               '// lots and grave markers, a bit each, in the order of the scene\'s tables, and how many there were (src/line.h, LineView).\n#include "../line.h"\n' % line]
        for name, A, on, lim in views:
            v = [bits(q) for q in on]; n = [len(c) for c in A.places()]; out += ['static const unsigned char %s_%d[] = {%s};\n' % (name, k, ','.join(map(str, w))) for k, (_, w) in enumerate(v)]; five = lambda q: '{%s}' % ', '.join(map(str, q))
            out.append('extern const LineView VIEW_%s_%s = {%s, %s, %s, %s, %.0f, %.0f};\n' % (name.upper(), line.upper(), five(n), five(q[0] for q in v), five(len(q[1]) for q in v), five('%s_%d' % (name, k) for k in range(5)), OFF[name], lim))
            print('%s, %s: %s' % (line, name, ', '.join('%d %s of %d' % (len(q), k, m) for q, k, m in zip(on, KINDS, n))), flush=True)
        open(os.path.join(ROOT, 'src/gen/views_%s.cpp' % line), 'w').write(''.join(out))
if __name__ == '__main__': main(sys.argv[1:] or lines())
