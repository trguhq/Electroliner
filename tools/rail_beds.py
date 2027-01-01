#!/usr/bin/env python3
"""The beds of the other railroads' tracks out in the wide ground (reads the grid of src/gen/route_howard_dempster.cpp and the scene's streets, writes src/gen/branches.cpp).

A track of today's map is given an even grade by tools/build_branches.py and is drawn no lower than 0.40 m over the ground. Near our own line the world cuts the ground down to it (src/world.cpp, track_cut). Farther out it lies on the
wide ground, whose points stand 25 m apart: a railroad in a cutting 5 m deep was caught at one point and missed at the next, and its rails rode up over the land and down again (north of Howard Street some 12 km of track; east of our
bridge at 90.47 mi in Milwaukee by 6 m in 60: the owner, 31 December 2026: "tracks going off to east under our tracks do not have level bed").

1. A hump in the given grade, narrower than HUMP, higher than TALL and steep-sided, is no railroad's: it is a road's bank or an expressway of later years that the survey has across it. It is taken out (more than 90 m from our line; a
   rise that goes on, a dip, a bridge over a street and one that needs its height over other tracks are left as they are).
2. The points of such a track, and of a yard's track whose height is given whole, that lie in the ground more than 112 m from our line are marked RAIL_DUG (and nearer to it, from 50 m on, those of every track whose height is given whole
   and whose rails the land would cover: the world cuts the ground down to the others there by itself, but left these out, and the Chicago & North Western's track beside ours lay under a low rise for 75 m north of Willow Road, Northfield,
   and the North Shore's own Shore Line by North Chicago Junction for 200 m; the owner, 1 January 2027: "near northfield the ground cuts through the c&nw track"): the world gives them a cutting, level for 5 m to either side and rising at 1 in 1.5 to the land. The ground's own table is not touched, so farms, streets and
   houses beyond the cutting's rim lie as they did. (Lowering the ground's points instead was tried: it brought 87 of them down in the fields and dropped the streets at the ends of their bridges by up to 11 m.)
3. Where such a track passes over another one it stands on steel over the whole of the other's cutting.

Only north of Howard Street. Run after tools/build_route.py, tools/build_branches.py and tools/cnw_bank.py, before tools/branch_on_line.py, tools/line_rails.py and tools/build_cnw_paths.py. A second run changes nothing.
"""
import os, re, sys
import numpy as np
ROOT = os.environ.get('RB_ROOT') or os.path.dirname(os.path.dirname(os.path.abspath(__file__))); GEN = os.path.join(ROOT, 'src/gen/')
# (src/world.cpp, rail_other: a track on the ground at a grade of its own, and not one whose height is wholly given)
NOT = 1 | 4 | 1024 | 2048 | 4096 | 8192 | 16384 | 262144 | 524288 | 1048576 | 16777216 | 268435456      # (the last: the ground is brought to it, cut or filled: BED_GRADED, tools/freight_tracks.py)
DUG = 134217728                                                       # (src/world.cpp, RAIL_DUG)
GIVEN, COVERS, NOT_GIVEN = 50.0, 0.42, 1 | 1024 | 2048 | 8192 | 262144 | 524288 | 1048576 | 16777216 | 268435456      # (a track whose height is given whole: from how far off our line, and by how much the land stands over its bed where it covers the rails; and what has ground of its own: steel, a walled fill, a tunnel, another line's own track, a levelled yard)
LEVELLED, FALLS = 16777216, 1.2                                        # (a freight yard's track on the yard's own level is no matter of this, but where it goes down under something: by so much within 60 m)
NEAR, DROP, HALF, DEEP, STEEP, HUMP, TALL, CLEAR, OVER, FAR = 112.0, 0.45, 5.0, 0.35, 0.025, 260.0, 1.0, 6.4, 5.0, 3000.0      # (NEAR: the ground's detailed strip, 95 m, and the cutting's own width)


def table(text):
    m = re.search(r'BRANCH_RAILS_MAIN\[\d*\]\s*=\s*\{(.*?)\n\};', text, re.S)
    return m, np.array([[float(q) for q in r.replace('f', '').split(',')] for r in re.findall(r'\{([^{}]*)\}', m.group(1))])


def chains(v):
    out, a = [], 0
    for i in range(len(v)):
        if int(v[i, 3]) != i + 1: out.append((a, i + 1)); a = i + 1
    return out


class Grid:
    def __init__(s, path):
        s.path = path; s.text = open(path).read(); ints = lambda q: np.array([int(k) for k in re.findall(r'-?\d+', q)])
        s.m = re.search(r'(static const short grid\[\]\s*=\s*\{)(.*?)(\};)', s.text, re.S); s.g = ints(s.m.group(2))
        s.g0 = ints(re.search(r'grow0\[\]\s*=\s*\{(.*?)\}', s.text).group(1)); s.gn = ints(re.search(r'grown\[\]\s*=\s*\{(.*?)\}', s.text).group(1)); s.off = np.r_[0, np.cumsum(s.gn)[:-1]]
        r = re.search(r'\n  (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d+), ([\d.]+), grid', s.text); s.x0, s.z0, s.step, _, nz, s.base = [float(q) for q in r.groups()]; s.nz = int(nz)
        p = re.search(r'static const double pts\[\] = \{(.*?)\n\};', s.text, re.S); s.line = np.array([float(q) for q in re.findall(r'-?\d+\.?\d*', p.group(1))]).reshape(-1, 3)[:, [0, 2]]

    def node(s, i, j):          # (outside a row its end value carries on: src/route.h)
        j = np.clip(j, 0, s.nz - 1); return s.off[j] + np.clip(i - s.g0[j], 0, s.gn[j] - 1)

    def tri(s, x, z):           # the three stored points about a place, and their shares (grid_height: each cell cut from its low corner to its high one)
        fx, fz = (x - s.x0) / s.step, (z - s.z0) / s.step; i, j = np.floor(fx).astype(int), np.floor(fz).astype(int); u, v = fx - i, fz - j; lo = u >= v
        n = np.stack([s.node(i, j), np.where(lo, s.node(i + 1, j), s.node(i, j + 1)), s.node(i + 1, j + 1)], 1); w = np.stack([np.where(lo, 1 - u, 1 - v), np.where(lo, u - v, v - u), np.where(lo, v, u)], 1); return n, w

    def at(s, q):
        n, w = s.tri(q[:, 0], q[:, 1]); return ((s.g * 0.1 + s.base)[n] * w).sum(1)


def streets():
    """how near the middle of a street of the scene, but one on a bridge of its own, comes to any of some places"""
    from scipy.spatial import cKDTree
    t = open(GEN + 'scene_howard_dempster.cpp').read(); arr = lambda n: re.search(r'\b' + n + r'\[\d*\]\s*=\s*\{(.*?)\};', t, re.S).group(1)
    p = np.array([float(q) for q in re.findall(r'-?\d+\.?\d*', arr('rpts'))]).reshape(-1, 2); at = []
    for r in re.findall(r'\{([^{}]*)\}', arr('roads')):
        f = r.split(','); a, n, kind = int(f[0]), int(f[1]), int(f[3])
        if kind > 3 or int(f[4]) & 1: continue
        q = p[a:a + n]
        for c, d in zip(q[:-1], q[1:]): k = int(np.hypot(*(d - c)) / 4) + 1; at.append(c + (d - c) * (np.arange(k + 1) / k)[:, None])
    T = cKDTree(np.concatenate(at)); return lambda q: T.query(q)[0].min()


def crossings(v, C, dist):
    """where one track goes across another (their lines cut each other in the map): the point before it on either one, the shares of the way to the next, and the sine of the angle between them"""
    from scipy.spatial import cKDTree
    chain = np.zeros(len(v), int); out = []
    for n, (a, b) in enumerate(C): chain[a:b] = n
    s = np.flatnonzero(v[:, 3] == np.arange(1, len(v) + 1)); s = s[(v[s, 1] < 0) & (dist[s] > 90)]; T = cKDTree((v[s, :2] + v[s + 1, :2]) / 2); cross = lambda e, f: e[0] * f[1] - e[1] * f[0]
    for i, j in s[T.query_pairs(12.0, output_type='ndarray')]:
        if chain[i] == chain[j]: continue
        p, r, q, w = v[i, :2], v[i + 1, :2] - v[i, :2], v[j, :2], v[j + 1, :2] - v[j, :2]; d = cross(r, w); turn = abs(d) / (np.hypot(*r) * np.hypot(*w))
        if turn < 0.2: continue
        f, g = cross(q - p, w) / d, cross(q - p, r) / d
        if 0 <= f <= 1 and 0 <= g <= 1: out.append((i, f, j, g, turn))
    return out


def goes_on(v, y, C, chain, T, i, back, need):
    """the points beyond the end of a list where the track goes on in another one: from point i, whose neighbour in its own list is `back`, for as many metres"""
    out = []; far = 0.0; used = {chain[i]}; last = i; d = v[i, :2] - v[back, :2]
    while far < need:
        best = None
        for n in T.query_ball_point(v[last, :2], 2.0):
            if chain[n] in used or abs(y[n] - y[last]) > 3.6: continue
            a, b = C[chain[n]]
            for s in (1, -1):
                if not a <= n + s < b: continue
                w = v[n + s, :2] - v[n, :2]; c = w @ d / max(np.hypot(*w) * np.hypot(*d), 1e-9)
                if c > 0.9 and (best is None or c > best[0]): best = (c, n, s)
        if best is None: break
        _, n, s = best; used.add(chain[n]); a, b = C[chain[n]]; j = n + s
        while a <= j < b and far < need: far += np.hypot(*(v[j, :2] - v[last, :2])); d = v[j, :2] - v[last, :2]; out.append(j); last = j; j += s
    return out


def even(v, C, plain, dist, under, land, over, say):
    """step 1: the humps out of the grades: the new heights, and the points inside a hump that were put on steel for it"""
    from scipy.ndimage import minimum_filter1d, maximum_filter1d, gaussian_filter1d
    from scipy.spatial import cKDTree
    y = v[:, 2].copy(); down = np.zeros(len(v), bool); places = []; kept = []; w = int(HUMP / 5) | 1; steel = (v[:, 5].astype(int) & 1) > 0; T = cKDTree(v[:, :2]); chain = np.zeros(len(v), int)
    for n, (a, b) in enumerate(C): chain[a:b] = n
    level = lambda h, i, f: h[i] + (h[i + 1] - h[i]) * f; over = [(i, f, j, g) if level(y, i, f) > level(y, j, g) else (j, g, i, f) for i, f, j, g, _ in over if abs(level(y, i, f) - level(y, j, g)) > OVER]      # (the upper one first)
    for again in range(6):      # (until nothing more is found: a track that crosses over another can come down only once the lower one has)
        kept = []; found = len(places)
        for a, b in C:
            if b - a < 2 or not plain[a:b].any() or v[a:b, 1].min() > 0: continue
            own = np.r_[goes_on(v, y, C, chain, T, a, a + 1, HUMP + 40)[::-1], np.arange(a, b), goes_on(v, y, C, chain, T, b - 1, b - 2, HUMP + 40)].astype(int)      # (the track whole: the lists it goes on in with it)
            p = v[own]; L = np.r_[0, np.cumsum(np.hypot(*np.diff(p[:, :2], axis=0).T))]
            if L[-1] < 120: continue
            t = np.arange(0, L[-1] + 5, 5.0); f = np.interp(t, L, y[own]); op = maximum_filter1d(minimum_filter1d(f, w, mode='nearest'), w, mode='nearest'); op = np.minimum(f, gaussian_filter1d(op, 4.0, mode='nearest')); r = f - op; high = r > 0.10
            e = np.flatnonzero(np.diff(np.r_[0, high.astype(int), 0]))
            for i, j in zip(e[::2], e[1::2]):
                if i == 0 or j == len(t) or r[i:j].max() < TALL or np.abs(np.diff(f[max(0, i - 1):j + 1], n=1)).max() / 5 < STEEP: continue      # (at the very end of a track: no hump that can be seen whole)
                m = np.flatnonzero((L >= t[i] - 5) & (L <= t[min(j, len(t) - 1)] + 5)); k = own[m]
                if not ((k >= a) & (k < b)).any() or (dist[k] < 90).any() or (v[k, 1] > 0).any(): continue
                on = k[steel[k]]; ok = plain[k] | steel[k]; h = y.copy(); h[k] = np.minimum(y[k], np.interp(L[m], t, op)); new = h[k]; has = set(k.tolist())
                low = [level(h, q, c) - level(y, n, d) for q, c, n, d in over if q in has or q + 1 in has]      # (another track passes under it: it may come down as far as leaves CLEAR from rail to rail)
                if not ok.all() or len(on) * 8.0 > 160 or (len(on) and under(v[on, :2]) < 30 and (y[on] - land(v[on, :2])).max() > 1.5) or (low and min(low) < CLEAR): kept.append((round(float(r[i:j].max()), 1), tuple(np.round(v[k[len(k) // 2], :2]).astype(int).tolist()))); continue      # (a bridge of its own, over a street or over other tracks: left)
                moved = (y[k] - new).max(); y[k] = new; on = on if low else on[y[on] - land(v[on, :2]) < 2.5]; down[on] = True; places.append((round(float(moved), 1), round(float(t[j - 1] - t[i])), tuple(np.round(v[k[len(k) // 2], :2]).astype(int).tolist()), len(on)))
        if len(places) == found: break
    say('humps taken out of the grades: %d (metres down, how long, where, points off their steel): %s' % (len(places), sorted(places, reverse=True))); say('   left, on bridges over streets or tracks: %s' % sorted(kept, reverse=True))
    return y, down


def settle(v, y, C, dist, say):
    """where a track went on in another list, or left it at a switch, at one height and the one has come down: the other comes down to it there, and is back at its own height some way on"""
    from scipy.spatial import cKDTree
    y = y.copy(); T = cKDTree(v[:, :2]); chain = np.zeros(len(v), int); at = np.zeros(len(v)); left = []; n_ = 0
    for n, (a, b) in enumerate(C): chain[a:b] = n; at[a + 1:b] = np.cumsum(np.hypot(*np.diff(v[a:b, :2], axis=0).T))
    same = [(q, n) for a, b in C for q in {a, b - 1} for n in T.query_ball_point(v[q, :2], 1.0) if chain[n] != chain[q] and abs(v[n, 2] - v[q, 2]) < 0.3]
    for again in range(12):
        left = []; moved = 0
        for q, n in same:
            d = y[q] - y[n]
            if abs(d) < 0.12 or max(abs(y[q] - v[q, 2]), abs(y[n] - v[n, 2])) < 0.01: continue      # (only where one of them was moved)
            u = q if d > 0 else n; a, b = C[chain[u]]; w = np.clip(1 - np.abs(at[a:b] - at[u]) / max(80.0, abs(d) / 0.015), 0, 1); w = w * w * (3 - 2 * w); m = a + np.flatnonzero(w > 0)
            if (dist[m] < 90).any() or (v[m, 1] > 0).any(): left.append((round(float(abs(d)), 1), tuple(v[q, :2].round().astype(int).tolist()))); continue
            y[a:b] -= abs(d) * w; moved += 1; n_ += 1
        if not moved: break
    say('   brought down to a neighbour at a switch or a list\'s end: %d times; steps left there: %s' % (n_, sorted(set(left), reverse=True))); return y


def spans(v, y, C, over, say):
    """step 3: where a track passes over another one, OVER and more above it (what is less is a switch or a crossing on the level), it stands on steel over the whole of the lower one's cutting (the map's bridge lay some metres off, or had been left out): the points"""
    out = np.zeros(len(v), bool); at = np.zeros(len(v)); chain = np.zeros(len(v), int); steel = (v[:, 5].astype(int) & 1) > 0; places = []
    for n, (a, b) in enumerate(C): chain[a:b] = n; at[a + 1:b] = np.cumsum(np.hypot(*np.diff(v[a:b, :2], axis=0).T))
    for i, f, j, g, turn in over:
        h = y[i] + (y[i + 1] - y[i]) * f - y[j] - (y[j + 1] - y[j]) * g
        if abs(h) < OVER: continue
        u, k = (i, f) if h > 0 else (j, g); a, b = C[chain[u]]; m = a + np.flatnonzero(np.abs(at[a:b] - at[u] - k * (at[u + 1] - at[u])) < (HALF + 2.5) / turn + 4.0); out[m] = True
        if not steel[m].all(): places.append(tuple((v[i, :2] + (v[i + 1, :2] - v[i, :2]) * f).round().astype(int).tolist()))
    say('steel put over other tracks at %d places: %s' % (len(places), sorted(places))); return out


def sunk(A, v, y, C, plain, dist, near=NEAR, deep=DEEP):
    """step 2: which points lie in the ground: runs of them with the land over the bed within HALF of their middle, somewhere by `deep` and more; and the ones next to them, where the cutting runs out"""
    out = np.zeros(len(v), bool)
    for a, b in C:
        if b - a < 2: continue
        p = v[a:b, :2]; t = np.gradient(p, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]; r = np.stack([-t[:, 1], t[:, 0]], 1)
        over = np.max([A.at(p + r * o) for o in (-HALF, 0.0, HALF)], axis=0) - (y[a:b] - DROP); q = over > 0.05; e = np.flatnonzero(np.diff(np.r_[0, q.astype(int), 0]))
        for i, j in zip(e[::2], e[1::2]):
            if over[i:j].max() > deep: out[a + max(0, i - 1):a + min(b - a, j + 1)] = True
    return out & plain & (dist > near) & (dist < FAR) & (v[:, 1] < 0)


def ramps(v, y, C, lev):
    """the points of the freight yards' levelled tracks that lie on a ramp or at its foot: the ground is brought to such a yard's level a good way round (src/world.cpp, CUT_IN), and a track that goes down in it (Howard Street's yard, under the 'L') lay in it there"""
    out = np.zeros(len(v), bool)
    for a, b in C:
        if not lev[a:b].any(): continue
        L = np.r_[0, np.cumsum(np.hypot(*np.diff(v[a:b, :2], axis=0).T))]; lo, hi = np.searchsorted(L, L - 60), np.searchsorted(L, L + 60, 'right')
        for i in range(b - a): h = y[a + lo[i]:a + hi[i]]; out[a + i] = lev[a + i] and h.max() - h.min() > FALLS
    return out


def main(say=print):
    from scipy.spatial import cKDTree
    path = GEN + 'branches.cpp'; text = open(path).read(); mm, v = table(text); C = chains(v); kind = v[:, 5].astype(int); kind &= ~DUG
    main_ = Grid(GEN + 'route_howard_dempster.cpp'); dist, _ = cKDTree(main_.line).query(v[:, :2]); plain = ((kind & NOT) == 0) & ((((kind >> 3) & 15) < 15) | (dist > 90)); over = crossings(v, C, dist); y, down = even(v, C, plain, dist, streets(), main_.at, over, say); y = settle(v, y, C, dist, say); plain = plain | down
    on = spans(v, y, C, over, say); whole = ((kind & NOT & ~4) == 0) & (((kind >> 3) & 15) == 15)      # (a track, a yard's too, whose height is given whole: it lay under the land where that stands higher)
    dug = sunk(main_, v, y, C, (plain | whole) & ~on, dist); full = ((kind >> 3) & 15) == 15; given = ((kind & NOT_GIVEN) == 0) & full; dug |= sunk(main_, v, y, C, given & ~on, dist, GIVEN, COVERS)
    lev = ((kind & NOT_GIVEN & ~LEVELLED) == 0) & ((kind & LEVELLED) > 0) & full & (dist < NEAR); dug |= sunk(main_, v, y, C, ramps(v, y, C, lev) & ~on, dist, GIVEN, COVERS)
    L = np.hypot(*np.diff(v[:, :2], axis=0).T); L = np.where(v[:-1, 3] == np.arange(1, len(v)), L, 0)
    say('in a cutting: %d points, %.1f km of track, at most %.1f m deep' % (dug.sum(), L[dug[:-1]].sum() / 1000, (main_.at(v[dug, :2]) - y[dug] + DROP).max() if dug.any() else 0))
    new = (kind & ~DUG) & np.where(down, ~1, -1) | np.where(dug, DUG, 0) | on
    if (np.abs(y - v[:, 2]) > 0.004).any() or (new != v[:, 5].astype(int)).any():
        body = mm.group(1).split('\n'); k = 0
        for i, r in enumerate(body):
            q = r.split('{')
            for c in range(1, len(q)):
                if abs(y[k] - v[k, 2]) > 0.004 or new[k] != int(v[k, 5]): f = q[c].split(','); f[2] = ' %.2ff' % y[k]; f[5] = re.sub(r'\d+', str(new[k]), f[5], count=1); q[c] = ','.join(f)
                k += 1
            body[i] = '{'.join(q)
        assert k == len(v); open(path, 'w').write(text[:mm.start(1)] + '\n'.join(body) + text[mm.end(1):])


if __name__ == '__main__': main()
