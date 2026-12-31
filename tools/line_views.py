#!/usr/bin/env python3
"""What a train on one line sees of another line's city, far off: which rows of the two scenes that is.

    python3 tools/line_views.py ravenswood

A line that turns off the main line short of Howard (src/line.h, line_parted) runs through ground of its own, a kilometre or
two from the main line's. From either one looks over to the houses about the other, whose scene is not the one in use. They are
in the program all the same: src/line.cpp puts them, by the tiles of the wide ground, into an area of the far city
(src/far_city.h) that is made when a line is chosen, straight from the other scene's tables. This writes which of them:

  of_main   from the line: the main line's own houses, streets and trees that lie farther from its track than its strip is wide
            (REACH of tools/build_line.py) and are not in its scene;
  to_main   from the main line, and from every line that runs on it past there: the line's own beyond the reach that the main
            line's scene has, less what that scene has there too, or the tables of the far city (src/gen/far_city.cpp, src/gen/far_<line>.cpp).

A bit to each building, street and tree of a scene, in its order, and how many there were: a scene made anew asks for this
anew (tools/build_scene.py runs it when it has written the line's). As in the city beyond the bends no garage and no shed is
shown, nothing smaller than 55 m2, no lane or walk, and two trees of five. How far from the other line: SEEN.

Writes src/gen/views_<line>.cpp.
"""
import json, os, re, sys, zlib
import numpy as np
from scipy.spatial import cKDTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SECTION = 200.0
# m from the track of the line it is seen from: how far a train has it (beyond, what stands nearer hides it: a tile of 400 m by its middle), and how far the free camera, which flies there: all of a line's own; of the main
# line's as far as the lake
SEEN = {'of_main': (2000.0, 3200.0), 'to_main': (1800.0, 1e9)}
MAIN_REACH = 520.0                                # what stands nearer than this to the main line's track is its own scene's affair (tools/build_scene.py, BLD_REACH_CITY)
LEAST = 55.0; GARAGE = 5
TREES_KEPT = 0.4                                  # (tools/far_city.py)

class Scene:
    """a scene's buildings, streets and trees as its file has them"""
    def __init__(s, name):
        t = open(os.path.join(ROOT, 'src/gen/%s.cpp' % name)).read()
        def rows(what, wide):
            m = re.search(r'static const [A-Za-z]+ %s\[\] = \{(.*?)\n?\};' % what, t, re.S)
            v = np.array([float(q.rstrip('f')) for q in re.findall(r'-?[\d.]+f?', m.group(1))]); return v[:len(v) // wide * wide].reshape(-1, wide)
        s.b, s.r, s.t, bp, rp = rows('blds', 9), rows('roads', 5), rows('trees', 4), rows('bpts', 2), rows('rpts', 2)
        s.secs = [rows(n, 1)[:, 0].astype(int) for n in ('bldSec', 'roadSec', 'treeSec')] if 'bldSec[]' in t else None
        s.bq = [bp[int(a):int(a) + int(n)] for a, n in s.b[:, :2]]; s.rq = [rp[int(a):int(a) + int(n)] for a, n in s.r[:, :2]]
        s.bc = np.array([q.mean(0) if len(q) else (1e9, 1e9) for q in s.bq]).reshape(-1, 2); s.rc = np.array([q.mean(0) if len(q) else (1e9, 1e9) for q in s.rq]).reshape(-1, 2)
        s.area = np.array([abs(area(q)) for q in s.bq]); s.rad = np.array([np.hypot(*(q - c).T).max() if len(q) else 0.0 for q, c in zip(s.bq, s.bc)])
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
def streets(S): return (S.r[:, 3] <= 3) & (S.r[:, 1] >= 2) & (S.r[:, 4].astype(int) & (2 | 4) == 0)      # (no lane, walk or water; none in a tunnel; none that the track lies in)
def streets_too(A, ask, B):
    """which of A's streets run along one of B's for the half of their length"""
    k = np.flatnonzero(streets(B)); T = cKDTree(np.vstack([dense(B.rq[i]) for i in k])); return {i for i in ask if (T.query(dense(A.rq[i]))[0] < 5.0).mean() > 0.5}
def kept(q): return zlib.crc32(b'%d %d' % (round(q[0] * 10), round(q[1] * 10))) % 1000 < 1000 * TREES_KEPT
def pick(S, near, lim, beyond, first, others):
    """the rows of S to be seen from the line whose track is `near`: no farther from it than lim; from the row `first` on (of the buildings, the streets, the trees); farther than so much from a track:
    `beyond` (what is nearer the train's line has in its own scene); and none that one of the others has too"""
    N = cKDTree(near); F = cKDTree(beyond[0])
    def ok(c, i0): return (np.arange(len(c)) >= i0) & (N.query(c)[0] <= lim) & (F.query(c)[0] > beyond[1])
    b = np.flatnonzero(ok(S.bc, first[0]) & (S.area >= LEAST) & ((S.b[:, 2] != GARAGE) | (S.b[:, 3] >= 4))); r = np.flatnonzero(ok(S.rc, first[1]) & streets(S)); t = np.flatnonzero(ok(S.t[:, :2], first[2]))
    for O in others: b = sorted(set(b) - buildings_too(S, b, O)); r = sorted(set(r) - streets_too(S, r, O)); t = t[cKDTree(O.t[:, :2]).query(S.t[t, :2])[0] > 6.0]
    return b, r, [i for i in t if kept(S.t[i, :2])]
def bits(on):
    """(the row the bits begin at, the bytes)"""
    if not len(on): return 0, [0]
    k = min(on) // 8; v = [0] * (max(on) // 8 - k + 1)
    for i in on: v[(i >> 3) - k] |= 1 << (i & 7)
    return k * 8, v
def main(line):
    meta = json.load(open(os.path.join(ROOT, 'build/line_%s/route_meta.json' % line))); own = np.load(os.path.join(ROOT, 'build/line_%s/route_line.npy' % line)); trunk = np.load(os.path.join(ROOT, 'build/route_line.npy'))
    s0, step = meta['s0'], meta['step']; k0, kA = int(round(s0 / step)), int(round(s0 / SECTION)); own = own[k0:]; trunk = trunk[k0:int(round(meta['howard'] / step))]      # (both from where the lines part)
    M, S = Scene('scene_howard_dempster'), Scene('scene_' + line); far = [Scene(n) for n in ('far_city', 'far_' + line) if os.path.exists(os.path.join(ROOT, 'src/gen/%s.cpp' % n))]      # (far: tools/far_city.py, tables that every line has)
    views = [('of_main', M, own, pick(M, own, SEEN['of_main'][1], (own, meta['reach']), [int(v[kA]) for v in M.secs], [S])), ('to_main', S, trunk, pick(S, trunk, SEEN['to_main'][1], (trunk, MAIN_REACH), [0, 0, 0], [M] + far))]
    out = ['// GENERATED by tools/line_views.py %s - do not edit. Which buildings, streets and trees of the main line\'s scene are seen far off from this line, and which of its own from the main line: a bit each, in\n'
           '// the order of the scene\'s tables, and how many there were (src/line.h, LineView).\n#include "../line.h"\n' % line]
    for name, A, near, on in views:
        n = (len(A.b), len(A.r), len(A.t))
        # where on the line it is seen from: the middle of the stretch that has some of it within 1,200 m, and how far off a train may be to have it held (to the ends of that stretch and 300 m more)
        w = np.flatnonzero(cKDTree(A.bc[on[0]]).query(near)[0] < 1200.0); i0, i1 = int(w.min()), int(w.max()); im = (i0 + i1) // 2; about = float(np.hypot(*(near[i0:i1 + 1] - near[im]).T).max()) + 300.0
        v = [bits(q) for q in on]; out += ['static const unsigned char %s_%s[] = {%s};\n' % (name, q, ','.join(map(str, w_))) for q, (_, w_) in zip('brt', v)]
        out.append('extern const LineView VIEW_%s_%s = {{%d, %d, %d}, {%d, %d, %d}, {%d, %d, %d}, {%s_b, %s_r, %s_t}, %.0f, %.0f, %.0f};\n' % (name.upper(), line.upper(), *n, *[q[0] for q in v], *[len(q[1]) for q in v], name, name, name, s0 + im * step, about, SEEN[name][0]))
        print('%s, %s: %d buildings of %d, %d streets of %d, %d trees of %d; seen from %.0f m, %.0f m about it' % (line, name, len(on[0]), n[0], len(on[1]), n[1], len(on[2]), n[2], s0 + im * step, about))
    open(os.path.join(ROOT, 'src/gen/views_%s.cpp' % line), 'w').write(''.join(out))
if __name__ == '__main__':
    for line_ in sys.argv[1:]: main(line_)
