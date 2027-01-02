"""The city beyond the line's reach (tools/view_ground.py has the ground): beyond the two bends of the 'L', and along the Ravenswood: what is its own in the scene's build, and its tables.

What stands there is chosen by the scene builder as everything else is. At the end it is set apart: it belongs to no section of the line. A section's own mesh would have had to reach three
kilometres from the track, and five of them would have held the lot, to be drawn whole wherever one of them came into the picture, miles before the bends and after. So it goes by the
tiles of the wide ground, 400 m square, each with its own buildings, streets and trees; the simulator builds a tile's as the train comes near the bends and draws those that are in the picture
(src/world.cpp, "the city beyond the bends"). src/gen/far_city.cpp is the table, the same for every line, which run as one there; the ground along the Ravenswood has another, src/gen/far_ravenswood.cpp, with what
of it lies farther than 650 m from that line's own track (nearer it is in that line's scene). No garage or shed is in them: they stand under three metres
high, and not one of them shows from the line. (What the table has as one, of four storeys and more, is a gas holder.) Nor any parking lot, for the same reason. The railroads are strips of cinders,
with no track.

At the edge of the ground a street is cut (at_limit, clip), and what would be left lying by itself is left out (stubs).

Used by tools/build_scene.py; on its own it writes nothing.
"""
import json, math, os, re
import numpy as np
TILE = 16                                                         # nodes of the wide grid to a tile (src/world.h, TILE_CELLS)
RIM = 3.0                                                         # metres beyond the old reach that count to it still: an outline's middle is not the same to a metre before and after its corners are thinned out
TREES_KEPT = 0.4                                                  # the share of the street and yard trees that is kept there

def _unlike(a, b): return {k: v for k, v in a.items() if k not in b}
def streets_on_the_ground(ways, roads, in_ground, away, reach, say=print):
    """A street of today's map that is a bridge there, more than `reach` from the line, and not over water, crosses the expressway of 1960 (or was raised for it): in 1950 it lay on the ground,
    under the railroads' banks. ways: the map's, by id, changed in place (tags anew)."""
    from scipy.spatial import cKDTree
    B = [w for w in ways.values() if w['tags'].get('highway') in roads and w['tags'].get('bridge') not in (None, 'no') and len(w['xz']) >= 2 and in_ground(w['xz'].mean(0))[0] and away(w['xz']).min() > reach]
    if not B: return []
    def dense(p, step=2.0): return np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / step) + 1))[:-1, None] for a, b in zip(p[:-1], p[1:])] + [p[-1:]])
    L = [dense(w['xz'], 4.0) for w in ways.values() if w['tags'].get('waterway') in ('river', 'canal') and len(w['xz']) >= 2 and in_ground(w['xz']).any()]; T = cKDTree(np.vstack(L)) if L else None; out = []
    for w in B:
        if T is not None and T.query(dense(w['xz']))[0].min() < 14.0: continue
        w['tags'] = _unlike(w['tags'], ('bridge', 'layer', 'bridge:structure')); out.append(w['tags'].get('name') or str(w['id']))
    say('beyond the bends: %d pieces of street that are bridges today and over no water laid on the ground: %s' % (len(out), ', '.join(sorted(set(out))))); return out

def over_freeways(ways, roads, in_1950, line, least=1.5, say=print):
    """A street of today's map whose bridge has nothing under it but a freeway (and its ramps) ran there on the ground in June 1950: none of them was open then, and the scene has none of them, so the bridges lay on the ground as slabs
    with parapets, some of them beside their own street (found on 2 January 2027 in looking for more of what the project owner saw at the Kinnickinnic: a street that hung in the air). Bridges that go straight on from one another
    are judged as one. One with a railroad, a water or another street of 1950 under it too stays a bridge, and so does one where the survey's ground still has the freeway's cut, a hollow more than `least` metres deep, or where the main line's ground does not reach.
    ways: the map's, by id, changed in place (tags anew); in_1950(way): is it a street of the scene; line: our track (x, z)."""
    import shore_land
    from scipy.spatial import cKDTree
    dense = lambda p, step=1.0: shore_land.dense(np.asarray(p, float), step); hw = lambda w: w['tags'].get('highway'); up = lambda w: w['tags'].get('bridge') not in (None, 'no'); long = lambda w: len(w['xz']) >= 2
    street = [w for w in ways.values() if hw(w) in roads and not hw(w).endswith('_link') and long(w) and in_1950(w)]; B = [w for w in street if up(w)]; fast = [w for w in ways.values() if hw(w) in ('motorway', 'motorway_link') and long(w)]
    if not B or not fast: return []
    def crossed(w, L, joined=True):      # does it cross any of these lines? (joined: a node that both have counts)
        p = w['xz']; lo, hi = p.min(0), p.max(0); a, b = p[:-1], p[1:] - p[:-1]
        for v, (l, h) in L:
            if (l > hi).any() or (h < lo).any(): continue
            c, d = v[:-1], v[1:] - v[:-1]; den = b[:, None, 0] * d[None, :, 1] - b[:, None, 1] * d[None, :, 0]; e = c[None] - a[:, None]; ok = np.abs(den) > 1e-9; den = np.where(ok, den, 1)
            t = (e[..., 0] * d[None, :, 1] - e[..., 1] * d[None, :, 0]) / den; u = (e[..., 0] * b[:, None, 1] - e[..., 1] * b[:, None, 0]) / den
            for i in np.argwhere(ok & (t >= 0) & (t <= 1) & (u >= 0) & (u <= 1))[:, 0]:
                k = np.argwhere(ok[i] & (t[i] >= 0) & (t[i] <= 1) & (u[i] >= 0) & (u[i] <= 1))[:, 0]
                for q in a[i] + b[i] * t[i][k][:, None]:
                    if joined or min(np.hypot(*(p - q).T).min(), np.hypot(*(v - q).T).min()) > 0.5: return True
        return False
    box = lambda L: [(w['xz'], (w['xz'].min(0), w['xz'].max(0))) for w in L]; F, O = box(fast), box([w for w in street if not up(w)])
    R = cKDTree(np.vstack([dense(w['xz']) for w in ways.values() if w['tags'].get('railway') not in (None, 'no', 'platform', 'platform_edge', 'station', 'stop', 'signal') and long(w)])); T = cKDTree(np.vstack([shore_land.side_rails()[:, [0, 1]], np.asarray(line, float)[:, :2]]))
    W = [dense(w['xz'], 2.0) for w in ways.values() if w['tags'].get('waterway') in ('river', 'canal', 'stream', 'ditch', 'drain') and long(w)]; W = cKDTree(np.vstack(W)) if W else None
    A = [(w['xz'], (w['xz'].min(0), w['xz'].max(0))) for w in ways.values() if w['tags'].get('natural') == 'water' and len(w['xz']) >= 4 and np.hypot(*(w['xz'][0] - w['xz'][-1])) < 0.5]
    def under(w):
        q = dense(w['xz']); lo, hi = q.min(0), q.max(0)
        return R.query(q)[0].min() < 1 or T.query(q)[0].min() < 3 or (W is not None and W.query(q)[0].min() < 3) or any((l <= hi).all() and (h >= lo).all() and _holds(v, q).any() for v, (l, h) in A) or crossed(w, O, False)
    grid, x0, z0, _ = shore_land.grid()
    def level(q):
        i, j = (q[:, 0] - x0) / 25, (q[:, 1] - z0) / 25; i0, j0 = np.floor(i).astype(int), np.floor(j).astype(int); fi, fj = i - i0, j - j0
        at = lambda a, b: np.where((a >= 0) & (a < grid.shape[1]) & (b >= 0) & (b < grid.shape[0]), grid[np.clip(b, 0, grid.shape[0] - 1), np.clip(a, 0, grid.shape[1] - 1)], np.nan)
        return (at(i0, j0) * (1 - fi) + at(i0 + 1, j0) * fi) * (1 - fj) + (at(i0, j0 + 1) * (1 - fi) + at(i0 + 1, j0 + 1) * fi) * fj
    own = list(range(len(B)))      # those that meet end to end: one bridge
    def first(i):
        while own[i] != i: own[i] = own[own[i]]; i = own[i]
        return i
    E = np.array([q for w in B for q in (w['xz'][0], w['xz'][-1])]); U = np.array([(q - p) / max(np.hypot(*(q - p)), 1e-9) for w in B for p, q in ((w['xz'][0], w['xz'][1]), (w['xz'][-1], w['xz'][-2]))])
    for a, b in cKDTree(E).query_pairs(1.5):
        if U[a] @ U[b] < -0.85: own[first(a // 2)] = first(b // 2)
    G = {}; out = []; cut = []
    for i, w in enumerate(B): G.setdefault(first(i), []).append(w)
    for g in G.values():
        if not any(crossed(w, F) for w in g) or any(under(w) for w in g): continue
        q = np.vstack([dense(w['xz'], 4.0) for w in g]); q = q[np.argsort(q @ (q[len(dense(g[0]['xz'], 4.0)) - 1] - q[0]))]; h = level(q); name = g[0]['tags'].get('name') or str(g[0]['id'])      # (the places along it, in their order)
        low = float((np.minimum(np.maximum.accumulate(h), np.maximum.accumulate(h[::-1])[::-1]) - h).max()) if np.isfinite(h).all() else None
        if low is None or low > least: cut.append(name + (' (%.1f m)' % low if low is not None else '')); continue
        for w in g: w['tags'] = _unlike(w['tags'], ('bridge', 'layer', 'bridge:structure'))
        out.append(name)
    say('bridges over nothing but a freeway of today: %d streets laid on the ground (%s); %d left: the cut under them is in the survey still, or the ground is not ours (%s)' % (len(out), ', '.join(sorted(set(out))), len(cut), ', '.join(sorted(cut)))); return out

def _holds(p, q):
    """which places lie in an outline"""
    a, b = p, np.roll(p, -1, 0); s = np.zeros(len(q), bool)
    for (xa, za), (xb, zb) in zip(a, b):
        if za != zb: s ^= ((za > q[:, 1]) != (zb > q[:, 1])) & (q[:, 0] < xa + (q[:, 1] - za) * (xb - xa) / (zb - za))
    return s

def _thin(p, tol, closed):
    """a line's points, or an outline's corners, less those that stand no more than tol from the line drawn without them"""
    p = np.asarray(p, float)
    if closed:
        a = int(np.argmax(np.hypot(*(p - p.mean(0)).T))); q = np.vstack([p[a:], p[:a]]); b = int(np.argmax(np.hypot(*(q - q[0]).T)))
        if b < 1: return p
        r = np.vstack([_thin(q[:b + 1], tol, False)[:-1], _thin(np.vstack([q[b:], q[:1]]), tol, False)[:-1]]); return r if len(r) >= 3 else p
    if len(p) < 3: return p
    d = p[-1] - p[0]; l = np.hypot(*d); h = np.abs((p[1:-1] - p[0]) @ np.array([-d[1], d[0]])) / l if l > 1e-6 else np.hypot(*(p[1:-1] - p[0]).T); k = int(h.argmax()) + 1
    return np.vstack([p[0], p[-1]]) if h[k - 1] <= tol else np.vstack([_thin(p[:k + 1], tol, False)[:-1], _thin(p[k:], tol, False)])

def clip(p, inside, step=2.0, least=3.0):
    """the parts of a line that lie where inside(points) says yes, cut at the border itself (found by halving, to a centimetre); none shorter than `least`"""
    p = np.asarray(p, float); seg = np.hypot(*np.diff(p, axis=0).T); at = np.r_[0, np.cumsum(seg)]
    if at[-1] < least: return []
    t = np.unique(np.concatenate([at, np.arange(0, at[-1], step)])); xy = lambda t_: np.column_stack([np.interp(t_, at, p[:, 0]), np.interp(t_, at, p[:, 1])]); ok = np.asarray(inside(xy(t)), bool); out = []; i = 0
    if ok.all(): return [p]
    def border(a, b):      # (a: a place inside, b: one outside)
        for _ in range(9): m = (a + b) / 2; a, b = (m, b) if inside(xy(np.array([m])))[0] else (a, m)
        return a
    while i < len(t):
        if not ok[i]: i += 1; continue
        j = i
        while j + 1 < len(t) and ok[j + 1]: j += 1
        a = border(t[i], t[i - 1]) if i else t[0]; b = border(t[j], t[j + 1]) if j + 1 < len(t) else t[-1]
        if b - a >= least: out.append(np.vstack([xy(np.array([a])), p[(at > a + 0.01) & (at < b - 0.01)], xy(np.array([b]))]))
        i = j + 1
    return out

def _dense(p, step=5.0): p = np.asarray(p, float); return np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / step) + 1))[:-1, None] for a, b in zip(p[:-1], p[1:])] + [p[-1:]])
def stubs(roads, others=(), near=15.0, least=300.0, say=print):
    """the far ground's streets less the stray stubs: pieces, or groups of pieces that join, `least` metres long in all or shorter, that come within `near` metres of no other street. (Where a way of the map has only a node
    or two in the ground, a length of it was left lying by itself: about 25 of them beyond the bends in 0.3.49.) others: the streets the scene has beside them."""
    from scipy.spatial import cKDTree
    R = [r for r in roads if r[1] <= 3]; O = [r for r in others if r[1] <= 3]
    if not R: return list(roads)
    Q = [_dense(r[4]) for r in R + O]; own = np.repeat(np.arange(len(Q)), [len(q) for q in Q]); T = cKDTree(np.vstack(Q)); up = list(range(len(Q)))
    def root(i):
        while up[i] != i: up[i] = up[up[i]]; i = up[i]
        return i
    for i in range(len(R)):
        for k in {int(own[v]) for q in T.query_ball_point(Q[i], near) for v in q}: up[root(k)] = root(i)
    long = {}; out = set()
    for i, r in enumerate(R + O): g = root(i); long[g] = long.get(g, 0.0) + (float(np.hypot(*np.diff(np.asarray(r[4], float), axis=0).T).sum()) if i < len(R) else 1e9)
    for i, r in enumerate(R):
        if long[root(i)] < least: out.add(id(r))
    n = [r for r in R if id(r) in out]; say('stray stubs of street in the far ground left out: %d pieces in %d groups, at %s' % (len(n), len({root(i) for i, r in enumerate(R) if id(r) in out}), '; '.join('%.0f %.0f' % tuple(np.asarray(r[4], float).mean(0)) for r in n[:40])))
    return [r for r in roads if id(r) not in out]

def at_limit(roads, taken, whole, ground, far, alone, say=print):
    """the scene's streets, and those of the far ground cut at its edge. taken: ids of the points' arrays of the pieces that would not have been taken but for the far ground; whole(points): the ground whose pieces stay whole if
    their middle lies in it (beyond the bends); ground(points): all of it that has streets in this table; far(c): is a place farther from the line than the scene's streets go? A piece is as long as from one bend of the
    street to the next, 120 m and more, and one that only began in the ground went on out of it, or lay outside it but for its end: until 0.3.50 these stayed with the scene, 32 stubs along the edges that joined nothing there.
    And one that was taken for the far ground alone (alone(its points): yes or no) and has no part in what this table has of it is no part of the scene either: it lies outside on bare land, or in what another line's scene has (in 0.3.49 the main line's had 95 km of the
    streets about the Ravenswood too)"""
    keep, out, n, gone = [], [], 0, 0; c = np.array([np.asarray(r[4], float).mean(0) for r in roads]).reshape(-1, 2); w, g = whole(c), ground(c)
    for r, a, b, m in zip(roads, w, g, c):
        if r[1] > 3 or not (id(r[4]) in taken or (a or b) and far(m)): keep.append(r); continue
        if a: out.append(r); continue
        if id(r[4]) in taken and not ground(_dense(r[4], 2.0)).any():
            if alone(np.asarray(r[4], float)): gone += 1
            else: keep.append(r)
            continue
        q = clip(r[4], ground); n += len(q) != 1 or len(q[0]) != len(r[4]) or not np.allclose(q[0], r[4]); out += [r[:4] + (p,) + tuple(r[5:]) for p in q]
    say('streets of the far ground: %d pieces, %d of them cut at its edge; %d that lie outside, or in another line\'s scene, left out' % (len(out), n, gone)); return keep, out

def split(blds, trees, in_ground, far):
    """the scene's buildings and trees less those of the far ground, and those: (blds, trees), (blds, trees). in_ground(points): do they lie in it; far(c, rim): is a place there farther off than anything stands elsewhere"""
    c = np.array([np.asarray(b[7], float).mean(0) for b in blds]).reshape(-1, 2); ib = {int(i) for i in np.flatnonzero(in_ground(c)) if far(c[i], RIM)}
    c = np.array([(t[1], t[2]) for t in trees], float).reshape(-1, 2); it = {int(i) for i in np.flatnonzero(in_ground(c)) if far(c[i], 0.0)}
    part = lambda L, k: ([v for i, v in enumerate(L) if i not in k], [v for i, v in enumerate(L) if i in k])
    (b0, b1), (t0, t1) = part(blds, ib), part(trees, it); return (b0, t0), (b1, t1)

RAILROAD = 6                                                      # the kind of a strip that is a railroad's ground (src/far_city.h, FAR_RAILROAD)
def tracks_laid(root=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))):
    """the middle lines of the North Western's banks, whose tracks are in the world's list (tools/cnw_bank.py), every 25 m, and on through Clybourn's throat to where the ground laid ends"""
    f = os.path.join(root, 'src/gen/cnw_bank.cpp')
    if not os.path.exists(f): return np.zeros((0, 2))
    t = open(f).read(); p = [(float(a), float(b)) for a, b in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, -?\d+, -?\d+\}', t[:t.index('CNW_BANKS[]')])]; return np.array(p + [(560.0 + k * 12.0, 11640.0 + k * 22.0) for k in range(12)])
def rails(L, far):
    """the railroads' ground as strips like the streets, where it lies in the tongues and farther off than anything stands elsewhere (far(points): a yes or no for each). L: (points, width); a yard is
    laid as several side by side, none wider than 30 m, that each may lie on its own ground"""
    out = []; S = []
    for p, w in L:
        p = np.asarray(p, float); m = int(math.ceil(w / 30.0)); d = np.gradient(p, axis=0); d /= np.hypot(*d.T)[:, None]; n = np.column_stack([-d[:, 1], d[:, 0]])
        S += [(p + n * w * ((k + 0.5) / m - 0.5), w / m + (0.4 if m > 1 else 0.0)) for k in range(m)]
    laid = tracks_laid()
    for p, w in S:
        d = np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / 10) + 1))[:-1, None] for a, b in zip(p[:-1], p[1:])] + [p[-1:]]); ok = np.asarray(far(d), bool); i = 0
        if w <= 24 and len(laid): ok &= np.min(np.hypot(d[:, None, 0] - laid[None, :, 0], d[:, None, 1] - laid[None, :, 1]), axis=1) > 30.0          # (no strip where the tracks themselves are laid)
        while i < len(d):
            j = i
            while j < len(d) and ok[j] and np.hypot(*np.diff(d[i:j + 1], axis=0).T).sum() < 400: j += 1      # (no piece much longer than a tile is wide)
            if j - i >= 2: out.append((0, RAILROAD, 0, w, d[i:j + 1] if j < len(d) and ok[j] else d[i:j]))
            i = j if j > i and j < len(d) and ok[j] else j + 1
    return out

def grid(root):
    """the wide grid's corner and step, as the route's table has them"""
    m = re.search(r'(-?\d+\.\d+), (-?\d+\.\d+), (\d+\.\d+), \d+, \d+, -?\d+\.\d+, grid', open(os.path.join(root, 'src/gen/route_howard_dempster.cpp')).read()); return tuple(float(v) for v in m.groups())

def ground(root, which=''):
    """the level of that ground where the route's wide grid has none of its own (data/far_ground.json, or data/far_ground_ravenswood.json: tools/far_ground.py)"""
    f = os.path.join(root, 'data/far_ground%s.json' % ('_' + which if which else '')); return json.load(open(f)) if os.path.exists(f) else {}

BENDS = dict(name='FAR_BENDS', by='tools/build_scene.py (tools/far_city.py)', what="The city beyond the two bends of the 'L' at North Avenue and at Halsted Street: buildings, streets and trees by the tiles of the wide ground.",
             seen=14050.0, about=2300.0, plain=True, sides=False)      # (seen from midway between the two bends; nothing of it held or drawn but while the train is within 2,300 m of there, s 11,160 to 16,570: from farther off the houses about the line hide it)
RAVENSWOOD = dict(name='FAR_RAVENSWOOD', by='tools/build_scene.py (tools/far_city.py)', what="The city along the Ravenswood 'L', what of it lies farther than 650 m from that line's own track (nearer it is in that line's scene): buildings, streets and trees by the tiles of the wide ground.",
                  seen=19000.0, about=5200.0, plain=True, sides=False, say="the city along the Ravenswood 'L', beyond 650 m of its track")      # (seen from the main line beside it and from the Ravenswood as far as Kimball Avenue; a train in the Loop or past Howard Street has none of it)
def apart(items, of):
    """(blds, roads, trees) in three, by where the middle of each lies: of(points) gives 0 beyond the bends, 1 in the Ravenswood's own scene (which has them itself: they go no further here), 2 the rest of the ground along it"""
    mid = (lambda b: np.asarray(b[7], float).mean(0), lambda r: np.asarray(r[4], float).mean(0), lambda t: np.array(t[1:3], float)); out = ([], [], [])
    for L, m in zip(items, mid):
        k = of(np.array([m(v) for v in L]).reshape(-1, 2)) if len(L) else []
        for n in range(3): out[n].append([v for v, q in zip(L, k) if q == n])
    return out
def tiles_over(root, inside, step=20.0, box=None, rim=130.0):
    """the tiles of the wide ground, (row, column), that touch the places where inside(points) says yes, or lie within `rim` of them: nearer than 120 m the great plain beyond the tiles is not drawn (src/sim.cpp), and a camera at the edge would
    have nothing under it"""
    gx, gz, st = grid(root); L = TILE * st; x0, z0, x1, z1 = box; x0, z0, x1, z1 = x0 - rim, z0 - rim, x1 + rim, z1 + rim; p = np.stack(np.meshgrid(np.arange(x0, x1, step), np.arange(z0, z1, step)), -1).reshape(-1, 2); p = p[np.any([np.asarray(inside(p + [a * rim, b * rim]), bool) for a in (-1, 0, 1) for b in (-1, 0, 1)], 0)]
    return {(int(j), int(i)) for i, j in zip(np.floor((p[:, 0] - gx) / L), np.floor((p[:, 1] - gz) / L))}
def table(root, B, R, T, say=print, area=BENDS, G=None, tiles=()):
    """the text of one area's table (src/gen/far_city.cpp; tools/lakefront.py has the other). B: (section, type, levels, material, confidence, year, seed, outline, tags); R: (section, kind, flags, width, points[, a pair of
    numbers more, or more, for a deck: src/far_city.h]); T: (section, x, z, size, seed). G: the ground (none given: data/far_ground.json); tiles: tiles that are drawn for their ground alone, whether anything of the table stands on them or not"""
    gx, gz, gs = grid(root); side = gs * TILE; cell = lambda q: (int(math.floor((q[1] - gz) / side)), int(math.floor((q[0] - gx) / side)))
    def quarter(q): j, i = cell(q); return (1 if q[0] - gx - i * side >= side / 2 else 0) + (2 if q[1] - gz - j * side >= side / 2 else 0)
    b_ = [(cell(p.mean(0)), quarter(p.mean(0)), b, p) for b in B if b[1] != 5 or b[2] >= 4 for p in [_thin(np.asarray(b[7], float), 0.7, True)]]; b_.sort(key=lambda v: (v[0], v[1], tuple(v[3][0])))
    r_ = [(cell(p.mean(0)), r, p) for r in R for p in [np.asarray(r[4], float) if len(r) > 5 and r[2] & 4 else _thin(np.asarray(r[4], float), 0.4, False)]]; r_.sort(key=lambda v: (v[0], v[1][1], tuple(v[2][0]))); t_ = sorted((cell((t[1], t[2])), t) for t in T); cells = sorted({v[0] for v in b_} | {v[0] for v in r_} | {v[0] for v in t_} | set(tiles))
    out = ['// GENERATED by %s - do not edit.\n// %s\n' % (area['by'], area['what']) +
           '// Roads and footprints: (c) OpenStreetMap contributors, ODbL 1.0.\n// Years built and building classes: Cook County Assessor\'s Office open data.\n#include "../far_city.h"\n\nstatic const float bpts[] = {\n']
    n = 0; rec = []
    for _, _, b, p in b_: out.append(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in p) + ',\n'); rec.append((n, len(p), b[1], b[2], b[3], b[4], b[5], b[6], b[8])); n += len(p)
    out.append(' 0};\nstatic const SceneBuilding blds[] = {\n' + ''.join(' {%d,%d,%d,%d,%d,%d,%d,%d,%d},\n' % r for r in rec) + ' {0,0,0,0,0,0,0,0,0}};\nstatic const float rpts[] = {\n')
    n = 0; rec = []
    for _, r, p in r_: q = list(p) + [v for h in r[5:6] for v in np.asarray(h, float).reshape(-1, 2)]; out.append(' ' + ','.join('%.1f,%.1f' % (x, z) for x, z in q) + ',\n'); rec.append((n, len(p), r[3], r[1], r[2] & 1 if r[1] <= RAILROAD else r[2])); n += len(q)
    out.append(' 0};\nstatic const SceneRoad roads[] = {\n' + ''.join(' {%d,%d,%.1ff,%d,%d},\n' % r for r in rec) + ' {0,0,0,0,0}};\nstatic const SceneTree trees[] = {\n')
    for k in range(0, len(t_), 6): out.append(' ' + ''.join('{%.1ff,%.1ff,%d,%d},' % tuple(t[1:5]) for _, t in t_[k:k + 6]) + '\n')
    out.append(' {0,0,0,0}};\nstatic const FarCell cells[] = {\n')
    nb = nr = nt = 0
    for c in cells:
        q = [sum(1 for v in b_ if v[0] == c and v[1] == k) for k in range(4)]; r = sum(1 for v in r_ if v[0] == c); t = sum(1 for v in t_ if v[0] == c)
        out.append(' {%d,%d,%d,{%d,%d,%d,%d},%d,%d,%d,%d},\n' % (c[1], c[0], nb, *q, nr, r, nt, t)); nb += sum(q); nr += r; nt += t
    G = ground(root) if G is None else G; net = '{0, 0, 0, 0, 0, nullptr, nullptr, false}'; out.append(' {0,0,0,{0,0,0,0},0,0,0,0}};\n')
    if G:
        town = ', town, %d' % len(G['town']) if 'town' in G else ''
        out.append('static const short level[] = {' + ','.join('%d' % round(v * 10) for v in G['level']) + '};\n'); net = '{%.1f, %.1f, %.1f, %d, %d, level, %s, %s%s}' % (G['x0'], G['z0'], G['step'], G['nx'], G['nz'], 'cover' if 'cover' in G else 'nullptr', 'true' if G.get('over') else 'false', town)
        if 'cover' in G: out.append('static const unsigned char cover[] = {' + ','.join('%d' % v for v in G['cover']) + '};\n')
        if town: out.append('static const float town[] = {' + ','.join('%.1f,%.1f' % tuple(q) for q in G['town']) + '};\n')
    if G and G.get('over'): out.append('const double FAR_EAST[3] = {%.1f, %.1f, %.1f};\n' % (G['x0'], G['z0'], G['z0'] + G['step'] * (G['nz'] - 1)))
    if G and 'park' in G: out.append('const double FAR_PARK[4] = {%.1f, %.1f, %.1f, %.1f};\n' % tuple(G['park']))
    out.append('const FarCity %s = {%d, cells, blds, bpts, roads, rpts, trees, %s, %.1f, %.1f, %s, %s};\n' % (area['name'], len(cells), net, area['seen'], area['about'], 'true' if area['plain'] else 'false', 'true' if area['sides'] else 'false')); say(area.get('say', 'the city beyond the bends') + ': %d buildings, %d pieces of street (%.1f km), %d trees, in %d tiles of 400 m' % (len(b_), len(r_), sum(np.hypot(*np.diff(p, axis=0).T).sum() for _, _, p in r_) / 1000, len(t_), len(cells)))
    return ''.join(out)
