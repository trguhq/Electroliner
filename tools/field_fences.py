#!/usr/bin/env python3
"""The farm fences on the fields' boundaries.

  python3 tools/field_fences.py            data/fields_1950.json, the scene, the farms and the side tracks -> src/gen/fences.cpp
  python3 tools/field_fences.py check      the same, and what stands in the way of a fence as it came out

One mark to each of the fields' edges (in the order of src/gen/fields.cpp, so this is run again whenever that is made), and the openings in them. ASSUMED, from how
farms of the district were fenced about 1950 (Illinois Extension: fencerows were common all over the state until the 1970s; they went as the livestock did), a post to the
rod and woven wire: a pasture is fenced all round, and a hay field, which was pastured in its turn; ploughed land along the roads and wherever it ends, but not between two
crops side by side, unless the photograph has a row of trees there. A market garden lies open, but for a neighbour's fence. There is none between narrow strips, which lay
within one fence; none round a wood, which has no fence of its own (the owner, 27 December 2026): a crop ends at the trees with none, stock went in among them where a stand is
small (STAND) or lies mostly in pasture and hay, and only along a larger wood does a pasture's or a hay field's fence run by the trees; none on the edge of the railroad's own land, which has the railroad's fence (RAIL_FENCE, the last table here); and none round the paved ground of the
navy's camps, which have theirs. A fence is broken where a street, a lane, a path, a railroad track, a watercourse or water or a building stands in its way. A field that
is fenced has a gate, 14 feet, near a corner: on a street, or else to the farmyard, or to the next field."""
import json, os, re, sys, math, collections
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trace_fields as TF, farmsteads
ROOT = TF.ROOT; TILLED = ('hay', 'oats', 'corn', 'vegetables'); NARROW = 32.0; GATE = 4.3; S = 0.5; STAND = 2e4
def inside(q, P):
    r = np.zeros(len(q), bool)
    for a, b in zip(P, np.roll(P, -1, 0)):
        k = (a[1] > q[:, 1]) != (b[1] > q[:, 1]); r[k] ^= q[k, 0] < (b[0] - a[0]) * (q[k, 1] - a[1]) / (b[1] - a[1]) + a[0]
    return r
def outline(P, step=0.4): return np.vstack([a + (b - a) * ((np.arange(m) + .5) / m)[:, None] for a, b in zip(P, np.roll(P, -1, 0)) for m in [max(1, int(np.hypot(*(b - a)) / step))]])
def line(P, step=0.8): return np.vstack([a + (b - a) * ((np.arange(m) + .5) / m)[:, None] for a, b in zip(P[:-1], P[1:]) for m in [max(1, int(np.hypot(*(b - a)) / step))]])
def main():
    d = json.load(open(os.path.join(ROOT, 'data/fields_1950.json'))); E = np.array([[round(v * 10) for v in e[:4]] for e in d['edges']]) / 10.0; l, r = (np.array([e[k] for e in d['edges']]) for k in (4, 5))
    crop = np.array(['none'] + [f[0] for f in d['fields']]); A, B = E[:, :2], E[:, 2:]; L = np.hypot(*(B - A).T); N = len(E); cl, cr = crop[l], crop[r]
    # how wide a field is: twice its area to its round
    area, rim = np.zeros(len(crop)), np.zeros(len(crop)); w = (A[:, 0] * B[:, 1] - B[:, 0] * A[:, 1]) / 2
    for f, s in ((l, 1), (r, -1)): np.add.at(area, f, s * w); np.add.at(rim, f, L)
    wide = 2 * np.abs(area) / np.maximum(rim, 1); wide[0] = 1e9
    own = ('pasture',) + TILLED; isown = lambda c: np.isin(c, own); till = lambda c: np.isin(c, TILLED); shut = lambda c: np.isin(c, ('street', 'slab'))
    f = (isown(cl) | isown(cr)) & ~shut(cl) & ~shut(cr) & (l != r) & (L > 0.3)
    strips = till(cl) & till(cr) & (np.minimum(wide[l], wide[r]) < NARROW); trees = np.array([e[6] for e in d['edges']]) > 0; stock = np.isin(cl, ('pasture', 'hay')) | np.isin(cr, ('pasture', 'hay'))
    crops = ~stock & till(cl) & till(cr) & ~trees; garden = ~stock & ((cl == 'vegetables') | (cr == 'vegetables')); f &= ~strips & ~garden & ~crops
    # the woods: the pieces that touch are one stand, and each has its size and how much of its round lies along pasture or hay
    wl, wr = cl == 'woods', cr == 'woods'; stand = np.arange(len(crop)); two = np.nonzero(wl & wr)[0]
    while True:
        low = stand.copy(); np.minimum.at(low, l[two], stand[r[two]]); np.minimum.at(low, r[two], stand[l[two]])
        if (low == stand).all(): break
        stand = low
    size, along, beside_stock = (np.zeros(len(crop)) for _ in range(3)); np.add.at(size, stand, np.where(crop == 'woods', np.abs(area), 0)); trees_edge = np.nonzero(wl ^ wr)[0]; which = stand[np.where(wl, l, r)[trees_edge]]
    np.add.at(along, which, L[trees_edge]); np.add.at(beside_stock, which, L[trees_edge] * stock[trees_edge]); open_wood = np.zeros(N, bool)
    open_wood[trees_edge] = ~stock[trees_edge] | (size[which] < STAND) | (beside_stock[which] > 0.6 * along[which]); woods_ = f & open_wood; f &= ~open_wood
    # along the railroad's own land (the crops begin 2.4 m beyond its fence), and on the line where the photographs end
    R = np.load(os.path.join(ROOT, 'build/route_line.npy')); R = R[:, [0, -1]]; g = np.gradient(R, axis=0); g /= np.hypot(*g.T)[:, None]; row = d['right_of_way']; K = cKDTree(R)
    def beside(q):
        i = K.query(q)[1]; v = q - R[i]; lat = v[:, 1] * g[i, 0] - v[:, 0] * g[i, 1]; k = np.clip((i * 5 - row[0]) / 25, 0, len(row) - 2.001); j = k.astype(int); t = np.array(row[1:]); W = t[j] + (t[np.minimum(j + 1, len(t) - 1)] - t[j]) * (k - j)[:, None]
        return i * 5, lat, np.abs(lat) - W[np.arange(len(q)), (lat > 0).astype(int)]
    out = (l == 0) | (r == 0); sa, la, oa = beside(A); sb, lb, ob = beside(B); sm, lm, om = beside((A + B) / 2); rail = out & (oa < 4.6) & (ob < 4.6) & (om < 4.6); edge = out & (np.abs(lm) > 975); f &= ~rail & ~edge
    print('boundaries %.0f km; fenced %.0f km; left open: between strips %.0f, between two crops %.0f, round market gardens %.0f, round woods %.0f, the railroad\'s own fence %.0f, where the photographs end %.0f' % tuple(q / 1000 for q in (L.sum(), L[f].sum(), L[strips].sum(), L[crops & ~strips].sum(), L[garden & ~strips & ~crops].sum(), L[woods_].sum(), L[rail & (isown(cl) | isown(cr))].sum(), L[edge & (isown(cl) | isown(cr))].sum())))
    # what is in the way of a fence: lines and places with how near it may come, and outlines it may not enter; asked at points half a metre apart
    (roads, blds, tr), _, _, areas = TF.world(); near = lambda P: [p for p in P if len(p) > 2 and p[:, 1].min() < 200]; by = collections.defaultdict(list); OBST = []
    for q, w_, k_ in roads:
        if len(q) > 1 and q[:, 1].min() < 200 and k_ in (0, 1, 2, 3, 4, 5, 7, 8): by[('street' if k_ < 4 else 'watercourse' if k_ == 4 else 'lane or path', round(w_ / 2 + {4: 1.0, 5: 0.9, 7: 0.6, 8: 0.8}.get(k_, 1.6), 2))].append(line(q))
    OBST += [(n_, np.vstack(P), reach, None) for (n_, reach), P in sorted(by.items())]
    q = np.vstack([line(tr[[a, int(n)], :2]) for a, n in enumerate(tr[:, 2]) if n >= 0]); OBST += [('side track', q[q[:, 1] < 200], 3.2, None), ('our track', R, 8.0, None)]
    s_ = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); table = lambda t, n_, k_: np.array([[float(x.rstrip('f')) for x in re.split(r',\s*', m_)[:k_]] for m_ in re.findall(r'\{([^{}"]+)', re.search(n_ + r'\[\](?:\[\d\])?\s*=\s*\{(.*?)\};', t, re.S).group(1)) if m_.count(',') >= k_ - 1])
    solid = lambda n_, P, reach: OBST.append((n_, np.vstack([outline(p) for p in P]), reach, P))
    solid('building', near(blds), 0.8); solid('farm building', [farmsteads.rect(b) for x in farmsteads.farms() for b in x['buildings'] if b['kind'] != 'tree'] + [farmsteads.rect(b) for b in farmsteads.glass()], 0.8); solid('water', near([p for k_, p in areas if k_ == 2]), 0.6)
    solid('parking lot', near([np.array([[x + u * a * h - v * b * w_, z + v * a * h + u * b * w_] for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]) for x, z, u, v, h, w_ in table(s_, 'SceneLot lots', 6)]), 0.6)
    # beside a wayside station its stand-in lot of cars (src/sim.cpp, build_stations), and the landmarks, which have tables of their own
    k_ = lambda q: int(q / 5); pt = lambda q, l_: R[k_(q)] + g[k_(q)] * (q % 5) + np.array([-g[k_(q)][1], g[k_(q)][0]]) * l_
    # (29 December 2026: a station placed from its record, data/stations_1950.json, has its house, its shelter and its lot where the
    # photographs have them: tools/stations_1950.py gives the ground they take up; the others as before)
    import stations_1950 as S50
    rows_ = [r_ for r_ in S50.parse_rows(s_) if r_['s'] > 27500]
    st_ = [r_['s'] for r_ in rows_ if r_['kind'] in (3, 7) and not r_['record']]
    solid('station lot', [np.array([pt(q - 76, 14), pt(q - 14, 14), pt(q - 14, 37), pt(q - 76, 37)]) for q in st_] +
                         [np.array([pt(a_, la_), pt(b_, la_), pt(b_, lb_), pt(a_, lb_)]) for r_ in rows_ for a_, b_, la_, lb_ in S50.footprints(r_)], 0.3)
    sky = table(open(os.path.join(ROOT, 'src/gen/skyline.cpp')).read(), 'SkyTier SKYLINE', 6); solid('landmark', [np.array([[x - e / 2, z - n_ / 2], [x + e / 2, z - n_ / 2], [x + e / 2, z + n_ / 2], [x - e / 2, z + n_ / 2]]) for x, z, _, _, e, n_ in sky if z < 200], 1.2)
    fl = table(open(os.path.join(ROOT, 'src/gen/navy_camps.cpp')).read(), 'float CAMP_FENCE', 4); OBST.append(('the navy\'s fence', np.vstack([line(q.reshape(2, 2)) for q in fl]), 3.0, None))
    OBST = [o + (cKDTree(o[1]),) for o in OBST]
    def in_way(Q, skip=()):
        """of places along a line, which may have no fence, and what is in the way there"""
        bad, why, T = np.zeros(len(Q), bool), collections.Counter(), cKDTree(Q); by_what = np.zeros(len(Q), int)
        for o_, (n_, _, reach, polys, tree) in enumerate(OBST):
            if n_ in skip: continue
            h = np.isfinite(tree.query(Q, distance_upper_bound=reach, workers=-1)[0])
            for p in polys or []:
                c = p.mean(0); x = np.array(T.query_ball_point(c, np.hypot(*(p - c).T).max()), int)
                if len(x): h[x[inside(Q[x], p)]] = True
            why[n_] += int((h & ~bad).sum()); by_what[h & ~bad] = o_ + 1; bad |= h
        in_way.what = by_what; return bad, why
    I = np.nonzero(f)[0]; m = np.maximum(1, np.ceil(L[I] / S).astype(int)); own_ = np.repeat(np.arange(len(I)), m); k = np.arange(m.sum()) - np.repeat(np.cumsum(m) - m, m); t = (k + .5) / m[own_]; Q = A[I][own_] + (B - A)[I][own_] * t[:, None]; bad, why = in_way(Q)
    print('in the way, metres:', {a: round(b * S) for a, b in why.most_common()})
    # the openings of each edge; a piece of fence shorter than 4 m between two goes with them
    gaps = {}
    for a, i in enumerate(I):
        o = int(np.searchsorted(own_, a)); h = bad[o:o + m[a]]
        if not h.any(): continue
        x = np.flatnonzero(np.diff(np.concatenate([[0], h.astype(int), [0]]))).reshape(-1, 2) * L[i] / m[a]; G = []
        for p, q in x.tolist():
            if G and p - G[-1][1] < 4: G[-1][1] = q
            else: G.append([p if p >= 2.5 else 0.0, q])
        if L[i] - G[-1][1] < 2.5: G[-1][1] = L[i]
        gaps[int(i)] = [[p, q, 0] for p, q in G]
    for i in [i for i, G in gaps.items() if G[0][0] <= 0 and G[0][1] >= L[i] - 0.05]: f[i] = False; del gaps[i]
    runs = lambda i: [(p, q) for p, q in zip([0.0] + [x[1] for x in gaps.get(i, [])], [x[0] for x in gaps.get(i, [])] + [float(L[i])]) if q - p > 0.05]
    # the gates: a field's own, on the longest piece of its fence of the best sort; one between two fields serves both
    mid = (A + B) / 2; st = np.vstack([p for (n_, _), P in by.items() if n_ == 'street' for p in P]); on_street = out & (cKDTree(st).query(mid)[0] < 13); of = collections.defaultdict(list); served = np.zeros(len(crop), bool); ng = collections.Counter()
    shut_in = np.ones(len(crop), bool); [shut_in.__setitem__(w_, False) for w_ in (l[(strips | crops | garden)], r[(strips | crops | garden)])]      # (a field open to its neighbour needs no gate to it)
    for i in np.nonzero(f)[0].tolist():
        for q in (l[i], r[i]):
            if q and crop[q] in own: of[int(q)].append(i)
    for q in sorted(of, key=lambda q: -abs(area[q])):
        if served[q]: continue
        best = None
        for i in of[q]:
            other = crop[r[i] if l[i] == q else l[i]]; sort = 3 if on_street[i] else 2 if other == 'yard' else 1 if other in own and shut_in[q] else 0
            for p, z in runs(i):
                if z - p >= 13 and sort and (best is None or (sort, z - p) > best[0]): best = ((sort, z - p), i, p, z)
        if best is None: continue
        (sort, _), i, p, z = best; at = p + 3.0 if (i * 7919) % 2 else z - 3.0 - GATE; gaps.setdefault(i, []).append([at, at + GATE, 1]); gaps[i].sort(); ng[{3: 'on a street', 2: 'to a yard', 1: 'to the next field'}[sort]] += 1
        for w_ in (l[i], r[i]): served[w_] = True
    # the posts where edges meet, each set once; a corner's is stouter
    F = np.nonzero(f)[0]; at = collections.defaultdict(list)
    for i in F.tolist():
        R_ = runs(i)
        if R_ and R_[0][0] <= 0: at[tuple(np.round(A[i] * 10).astype(int))].append((i, 0))
        if R_ and R_[-1][1] >= L[i] - 0.01: at[tuple(np.round(B[i] * 10).astype(int))].append((i, 1))
    mark = np.zeros(N, int); mark[F] = 1; join = np.zeros(N, int)
    for q, v in at.items():
        u = [(B[i] - A[i]) / L[i] * (1 if e == 0 else -1) for i, e in v]; stout = len(v) != 2 or float(u[0] @ u[1]) > -0.9; i, e = v[0]; mark[i] |= (2 if e == 0 else 4) | ((8 if e == 0 else 16) if stout else 0); join[i] |= (32 if e == 0 else 64) if 0.3 < (oa if e == 0 else ob)[i] < 5.5 else 0
    mark |= join
    # The railroad's own fence, on the edge of its land each side: all along where farm land or woods lie within 9 m of it, or across a street that runs beside it, and on across any other ground between two such stretches that is no longer than BRIDGE, a
    # town apart; broken where something is in its way (not by a ditch, which it spans), and its ends brought to the farm fences that come up to it there
    BRIDGE = 300.0; NEIGHBOUR = 60.0; a_k, a_lat, a_far, a_own, a_along = TF.alongside(); beside_rr = {}; c0 = int(row[0] / 5); cs = np.arange(c0, min(len(R) - 1, c0 + 5 * (len(row) - 2))); Wd = np.array(row[1:]); kk = (cs * 5 - row[0]) / 25; jj = np.minimum(kk.astype(int), len(Wd) - 2); wd = Wd[jj] + (Wd[jj + 1] - Wd[jj]) * (kk - jj)[:, None]; nn = np.stack([-g[:, 1], g[:, 0]], 1); rail_runs = []; rw = collections.Counter()
    ends = np.concatenate([np.stack([sa, la], 1)[(join & 32) > 0], np.stack([sb, lb], 1)[(join & 64) > 0]]); land = ~np.isin(crop, ('none', 'street', 'slab')); st_s, st_l, _ = beside(st); X = E + np.array([.00137, .00071, .00137, .00071])
    def field_at(P):
        o = np.argsort(P[:, 1]); z = P[o, 1]; x = P[o, 0]; best = np.full(len(P), 1e30); f_ = np.zeros(len(P), int); lo = np.searchsorted(z, np.minimum(X[:, 1], X[:, 3])); hi = np.searchsorted(z, np.maximum(X[:, 1], X[:, 3]))
        for i in np.nonzero(hi > lo)[0]:
            q = slice(lo[i], hi[i]); e = X[i]; at_ = e[0] + (e[2] - e[0]) * (z[q] - e[1]) / (e[3] - e[1]); h = (at_ > x[q]) & (at_ < best[q])
            if h.any(): sd = (e[2] - e[0]) * (z[q] - e[1]) - (e[3] - e[1]) * (x[q] - e[0]); best[q] = np.where(h, at_, best[q]); f_[q] = np.where(h, np.where(sd > 0, r[i], l[i]), f_[q])
        out_ = np.zeros(len(P), int); out_[o] = f_; return out_
    for side in (0, 1):
        sg = side * 2 - 1; farm = np.zeros(len(cs), bool)
        for o in (3.0, 4.5, 6.0, 9.0): farm |= land[field_at(R[cs] + nn[cs] * (sg * (wd[:, side] + o))[:, None])]
        k_ = np.round(st_s / 5).astype(int) - c0; ok_ = (st_l * sg > 0) & (k_ >= 0) & (k_ < len(cs)); k_ = k_[ok_]; o_ = np.abs(st_l[ok_]) - wd[k_, side]; by = np.full(len(cs), -99.0); ok_ = (o_ > -4) & (o_ < 20); np.maximum.at(by, k_[ok_], o_[ok_])
        for o in (7.0, 10.0, 13.0): farm |= (by > -99) & land[field_at(R[cs] + nn[cs] * (sg * (wd[:, side] + by + o))[:, None])]        # a street along the edge of the railroad's land: what lies across it
        # and all along where another railroad's track runs beside ours, no further than NEIGHBOUR beyond the edge, for 150 m or more: the fence stands between the two [ASSUMED; the owner, 29 December 2026:
        # "it's missing everywhere there is a c&nw track parallel to us"]
        o_ = np.abs(a_lat) - wd[np.clip(a_k - c0, 0, len(cs) - 1), side]; ok_ = ~a_own & a_along & (a_lat * sg > 0) & (a_k >= c0) & (a_k < c0 + len(cs)) & (o_ > 0) & (o_ <= NEIGHBOUR) & (a_far < NEIGHBOUR + 40); nb = np.zeros(len(cs), bool); nb[a_k[ok_] - c0] = True
        nb = nd.binary_opening(nd.binary_closing(np.pad(nb, 12), np.ones(11)), np.ones(30))[12:-12]; land_ = farm.copy(); farm |= nb; beside_rr[side] = nb
        farm0 = farm.copy()
        x = np.flatnonzero(np.diff(np.concatenate([[0], (~farm).astype(int), [0]]))).reshape(-1, 2)
        for p, q in x:
            if p > 0 and q < len(cs) and (q - p) * 5 <= BRIDGE: farm[p:q] = True
        u = np.arange(0, (len(cs) - 1) * 10); i_ = u // 10; t_ = ((u % 10) + .5) / 10; line_ = (R[cs] + nn[cs] * (sg * wd[:, side])[:, None]); QQ = line_[i_] + (line_[i_ + 1] - line_[i_]) * t_[:, None]; no, y = in_way(QQ, skip=('watercourse', 'our track', 'station lot')); rw.update({a: b for a, b in y.items()})
        what = in_way.what; at_s = u * S + cs[0] * 5
        for p, q in np.flatnonzero(np.diff(np.concatenate([[0], no.astype(int), [0]]))).reshape(-1, 2):      # a street that crosses the line is left its walks too; one that only comes up to the fence, a dead end, does not break it
            if (q - p) * S > 90 or not any(OBST[k_ - 1][0] == 'street' for k_ in set(what[p:q].tolist())): continue
            over = np.any((st_s > at_s[p] - 6) & (st_s < at_s[q - 1] + 6) & (np.abs(st_l) < wd[i_[p], side] - 4) & (st_l * sg > 0)); e_ = [x for x in range(p, q) if OBST[what[x] - 1][0] == 'street']
            if over: no[max(0, p - 4):q + 4] = True
            else: no[e_] = False
        have = farm[i_] & ~no; z = np.flatnonzero(np.diff(np.concatenate([[0], have.astype(int), [0]]))).reshape(-1, 2) * S + cs[0] * 5; G = []
        for p, q in z.tolist():
            if G and p - G[-1][1] < 1.5: G[-1][1] = q
            else: G.append([p, q])
        en = np.sort(ends[np.sign(ends[:, 1]) == sg][:, 0])
        for p, q in G:
            for e_ in (0, 1):                                                    # an end within 7 m of a farm fence's goes to it, if it does not run over its other end
                v = (p, q)[e_]; c = en[np.abs(en - v) < 7]
                if len(c): v = float(c[np.abs(c - v).argmin()]); p, q = (v, q) if e_ == 0 else (p, v)
            if q - p >= 8: rail_runs.append((sg, round(p * 10), round(q * 10)))
        if 'check' in sys.argv:                                                  # every break in it, and what it is for
            mine = [x for x in rail_runs if x[0] == sg]
            for w_ in [x for x in sys.argv if x.startswith('near=')]:            # (near=S0,S1: every 25 m of the line between two places, the land's width, whether farm land was found beside it, and what is in the way)
                n0, n1 = (float(v) for v in w_[5:].split(','))
                for s_ in np.arange(n0, n1, 25.0):
                    h = (at_s >= s_) & (at_s < s_ + 25)
                    if h.any(): print('    %s %7.0f m (%.2f mi): land %.1f m, farm land beside %s, with the gaps closed %s, in the way: %s' % ('left ' if sg < 0 else 'right', s_, s_ / 1609.344, wd[i_[h][0], side], 'another railroad' if beside_rr[side][i_[h]].any() and not land_[i_[h]].any() else 'yes' if farm0[i_[h]].any() else 'no ', 'yes' if farm[i_[h]].any() else 'no ', ', '.join(sorted(set(OBST[k_ - 1][0] for k_ in what[h].tolist() if k_))) or '-'))
            for (_, _, a), (_, b, _) in zip(mine[:-1], mine[1:]):
                h = (u * S + cs[0] * 5 >= a / 10) & (u * S + cs[0] * 5 < b / 10); c = collections.Counter(OBST[k_ - 1][0] if k_ else ('no farm land' if not fm else 'open') for k_, fm in zip(what[h].tolist(), farm[i_][h].tolist()))
                print('  break %s %.3f mi, %4.0f m: %s' % ('left ' if sg < 0 else 'right', a / 16093.44, (b - a) / 10, ', '.join('%s %.0f' % (k_, v * S) for k_, v in c.most_common(4))))
    rail_runs.sort(key=lambda x: (x[1], x[0])); nbk = sum(1 for sg in (-1, 1) for a, b in zip([x for x in rail_runs if x[0] == sg][:-1], [x for x in rail_runs if x[0] == sg][1:]))
    print('the railroad\'s fence %.1f km in %d stretches, %d breaks (beside another railroad\'s track: %.1f km left, %.1f km right); in its way, metres: %s' % (sum(b - a for _, a, b in rail_runs) / 10000, len(rail_runs), nbk, beside_rr[0].sum() * 5 / 1000, beside_rr[1].sum() * 5 / 1000, {a: round(b * S) for a, b in rw.most_common() if b}))
    rows = [(i, round(a * 10), round(b * 10) | (32768 if g_ else 0)) for i in sorted(gaps) if f[i] for a, b, g_ in gaps[i]]; assert max(x[2] & 32767 for x in rows) < 32768 and L.max() < 3276
    with open(os.path.join(ROOT, 'src/gen/fences.cpp'), 'w') as o:
        o.write('// made by tools/field_fences.py from data/fields_1950.json: do not edit\n#include "../fields.h"\nextern const int FENCED_EDGES; const int FENCED_EDGES = %d;      // the fields they were made for: as many edges, and these places (the tests ask)\nextern const unsigned FENCED_FOR; const unsigned FENCED_FOR = %du;\n' % (N, int((np.arange(1, N + 1) * (np.round(E * 10).astype(np.int64) @ np.array([1, 3, 5, 7]))).sum()) % 2 ** 32))
        o.write('extern const unsigned char FENCES[]; const unsigned char FENCES[] = {\n' + ',\n'.join(','.join(map(str, mark[i:i + 100])) for i in range(0, N, 100)) + '};\n')
        o.write('extern const FenceGap FENCE_GAPS[]; const FenceGap FENCE_GAPS[] = {\n' + ',\n'.join(','.join('{%d,%d,%d}' % x for x in rows[i:i + 12]) for i in range(0, len(rows), 12)) + '};\nextern const int NFENCE_GAPS; const int NFENCE_GAPS = %d;\n' % len(rows))
        o.write('// the railroad\'s own fence: which side of our track (-1 left), and from where to where along the line, tenths of a metre\nextern const RailFence RAIL_FENCE[]; const RailFence RAIL_FENCE[] = {' + ','.join('{%d,%d,%d}' % x for x in rail_runs) + '};\nextern const int NRAIL_FENCE; const int NRAIL_FENCE = %d;\n' % len(rail_runs))
    lat = np.abs(lm); tot = sum(z - p for i in F.tolist() for p, z in runs(i)); print('fences %.0f km on %d of %d edges, %.0f km within 330 m of the track; openings %d, gates %d (%s); corner posts %d; carried on to the railroad\'s fence %d; fenced fields with no gate and no open side: %d of %d' % (tot / 1000, len(F), N, sum(z - p for i in F.tolist() if lat[i] < 330 for p, z in runs(i)) / 1000, len(rows) - sum(ng.values()), sum(ng.values()), ', '.join('%d %s' % (v, k_) for k_, v in ng.items()), int(((mark & 8) > 0).sum() + ((mark & 16) > 0).sum()), int(((mark & 32) > 0).sum() + ((mark & 64) > 0).sum()), sum(1 for q in of if not served[q] and shut_in[q]), len(of)))
    return f, gaps, runs, A, B, L, l, r, crop, lm, sm
if __name__ == '__main__': main()
