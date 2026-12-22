"""Tower 8, the junction over Wells and Van Buren Streets, as it was in 1950.

Called by tools/build_branches.py from its Tower 8 block, once the two Van Buren Street tracks have been laid straight
across the junction and the Inner Loop's curve true (both there, as before). The southbound line's own curve (the Outer
Loop's, the route's `alt`) is as tools/build_route.py has it. Here the rest of the junction is laid as the track map
book of about 1950 draws it (Illinois Railway Museum, irm-cta.org: "119 Page Detailed Track Map Book c1950", the sheet
"Union Loop") and as chicago-l.org describes it (Tower 8; photographs of 1937 and the 1940s looking west):

  - both tracks of the Metropolitan's connector run straight in from the west along Van Buren Street: the north one
    into the Inner Loop track, the south one into the Outer (as tools/old_l.py lays them); the north one crosses the
    Outer Loop's curve on the level;
  - the way out: off the Inner track in Wells Street, round to the west across the Outer track, onto the north
    (westbound) connector track. The Metropolitan ran right-handed and its trains used the Inner Loop only;
  - the way in: a crossover in the junction's west side, off the south (eastbound) connector track onto the north one,
    so that a train runs on straight into the Inner Loop track ("a Metropolitan Division train crosses over to the Inner
    Loop track at Van Buren and Wells", a caption of the 1940s);
  - a short dead-end track off the Outer track in Wells Street, turning west ("by the mid-1930s a stub track had been
    added diverging to the west from the Outer Loop track ... it ended in a bumping post");
  - a pair of scissors between the connector's two tracks west of the junction, and a crossover from the Inner track to
    the Outer in Van Buren Street east of it, at Sherman Street.

The Outer track had no way west and the south connector track none from Wells Street: the two curves laid here in 0.2.26
(each Wells Street track onto its own Van Buren track westwards) were not of 1950 and are gone.

ASSUMED: every dimension. The map book draws the tracks several times too far apart and no radius can be taken from
it. The way out turns on the Inner curve's own radius (30 m), leaving the Inner track where that curve does, as the map
draws the two (a wye); the dead end turns on the same radius from where the Outer track's curve begins and is 12 m long;
the crossovers are those of Tower 18 (1 in 6 frogs, curves of 87 m: tools/tower18.py); the way in comes onto the north
track 17 m short of where the Outer Loop's curve crosses it, about under the Outer track's line, as both sheets draw it;
the scissors lie next west of it (the Metropolitan sheet, at 1/2 in to 100 ft, has them from some 40 to 60 m west of Wells
Street, between the junction and the platforms of Franklin and Van Buren); the Sherman Street crossover's middle is
96 m east of the Wells Street tracks, short of the platforms of LaSalle and Van Buren.

Also given, for src/world.cpp (src/gen/junctions.cpp): the bents that carry the junction (none of the tracks inside it
sets its own), their columns on the rows of the two streets' columns or outside them, never in a roadway between rows;
the floor between tracks that part or meet a deck's width apart; and the tower's place (the building is a plain
two-storey one with a hipped roof, a door at track level and an outside stair, by chicago-l.org's description:
src/world.cpp, build_tower8).

A run is [points (n, 2: x east, z south), rail height, flags, weight, joined at each end, kind at each end, distance
from the route at each end], as tools/build_branches.py keeps them.
"""
import math
import numpy as np
from tower18 import _unit, _right, _meet, _arc, _seg, _join, _even, _along, _at, _run, _xo_path, STEEL, NOBENT, FREE, POST

R_OUT_WAY = 30.0         # the way out, off the Inner track round to the west: the Inner curve's own radius. ASSUMED
STUB_R, STUB_LEN = 30.0, 12.0      # the dead end off the Outer track. ASSUMED
WAY_IN_SHORT = 17.0      # the way in comes onto the north track this far short of the Outer curve's crossing. ASSUMED
SCISSORS_AT = -57.0      # the middle of the scissors west of the junction, metres east of the Outer track's line in Wells Street (the map book, to some 10 m)
TOWER_AT = -4.0      # the tower's middle, on the same measure. ASSUMED
SHERMAN_AT = 96.0        # and of the crossover at Sherman Street

def lay(runs, env):
    """Takes out the crossover tools/old_l.py lays west of the junction, lays the junction's own tracks, and gives what
    src/world.cpp is to draw under and between them. (The curves westwards that were there are taken out by the caller.)"""
    PITCH = env['PITCH']; north = _unit(env['north']); east = _unit(env['east']); south = -north; Dw = float(env['Dw']); sN = float(env['sN']); R_in = float(env['R_in']); R_out = float(env['R_out'])
    n_e = _right(north) if _right(north) @ east > 0 else -_right(north)          # across Wells Street, eastwards
    n_n = -_right(east) if -_right(east) @ north > 0 else _right(east)            # across Van Buren Street, northwards
    Wp = np.asarray(env['W'], float); Ep = Wp + n_e * Dw; Sp = np.asarray(env['S'], float); Np = Sp + n_n * sN
    O = _meet(Wp, north, Np, east)                                               # the Outer track's line in Wells Street and the north Van Buren track's
    I_WS, I_EN, I_ES = _meet(Wp, north, Sp, east), _meet(Ep, north, Np, east), _meet(Ep, north, Sp, east)
    sv = -n_n                                                                    # southwards across Van Buren Street
    def xy(a, b): return O + east * a + sv * b
    def ab(p): q = np.asarray(p, float) - O; return float(q @ east), float(q @ sv)
    onN = lambda a: O + east * a; onS = lambda a: I_WS + east * (a - ab(I_WS)[0])
    # the two curves of the Loop itself, as they lie (fine paths, for the bents and the floor; the tracks themselves are the caller's)
    th_e = math.acos(float(np.clip(south @ east, -1, 1))); th_w = math.pi - th_e
    T_in = R_in * math.tan(th_e / 2); T_out = R_out * math.tan(th_e / 2)
    inner, _ = _arc(I_EN - south * T_in, south, -th_e, R_in); outer, _ = _arc(I_WS - south * T_out, south, -th_e, R_out)
    if env.get('alt') is not None:                                              # (the route's own southbound line round its curve: how near this curve it lies)
        from scipy.spatial import cKDTree as _T
        d_, j_ = _T(outer).query(np.asarray(env['alt'], float)); m_ = (d_ < 1.0) & (j_ > 0) & (j_ < len(outer) - 1)
        print('Tower 8: the route\'s southbound line has %d stations round the Outer curve, within %.3f m of a true curve of %.1f m' % (int(m_.sum()), float(d_[m_].max()) if m_.any() else -1, R_out))
    # the way out: off the Inner track where its own curve leaves it, round to the west, onto the north track
    T_a = R_OUT_WAY * math.tan(th_w / 2); A0 = I_EN - south * T_a
    way_out, d_end = _arc(A0, south, th_w, R_OUT_WAY)
    assert abs(ab(way_out[-1])[1]) < 0.02 and float(d_end @ -east) > 1 - 1e-9, 'Tower 8: the way out does not come onto the north track'
    # the dead end off the Outer track, from where its curve begins
    S0 = I_WS - south * T_out; stub, _ = _arc(S0, south, STUB_LEN / STUB_R, STUB_R)
    # the way in: a crossover off the south track onto the north, ending short of the Outer curve's crossing of the north track
    xN = None
    for i in range(len(outer) - 1):
        b0, b1 = ab(outer[i])[1], ab(outer[i + 1])[1]
        if b0 <= 0 <= b1 or b1 <= 0 <= b0: xN = ab(outer[i])[0]; break
    assert xN is not None, 'Tower 8: the Outer curve does not cross the north Van Buren track'
    aB = xN - WAY_IN_SHORT
    probe, L, ls = _xo_path(onS(0.0), east, -1, sN)
    way_in, L, ls = _xo_path(onS(aB - L), east, -1, sN)
    assert np.linalg.norm(way_in[-1] - onN(aB)) < 0.02, 'Tower 8: the way in does not come onto the north track: %.3f m off' % np.linalg.norm(way_in[-1] - onN(aB))
    # the scissors west of the junction, and the crossover at Sherman Street (Inner to Outer, eastwards)
    sc1, _, _ = _xo_path(onS(SCISSORS_AT - L / 2), east, -1, sN); sc2, _, _ = _xo_path(onN(SCISSORS_AT - L / 2), east, +1, sN)
    sher, _, _ = _xo_path(onN(SHERMAN_AT - L / 2), east, +1, sN)
    assert np.linalg.norm(sc2[-1] - onS(SCISSORS_AT + L / 2)) < 0.02 and np.linalg.norm(sher[-1] - onS(SHERMAN_AT + L / 2)) < 0.02
    # what tools/old_l.py laid between the connector's two tracks west of the junction goes
    kept, gone = [], 0
    for r in runs:
        p = r[0]
        if 2 <= len(p) and float(np.linalg.norm(np.diff(p, axis=0), axis=1).sum()) < 70:
            (a0, b0), (a1, b1) = ab(p[0]), ab(p[-1])
            if -200 < min(a0, a1) and max(a0, a1) < -15 and abs(min(b0, b1)) < 1.0 and abs(max(b0, b1) - sN) < 1.0: gone += 1; continue      # (one end on the north track, the other on the south)
        kept.append(r)
    runs = kept
    # the two curves of the Loop itself: each track's points round its curve are put on the true curve at half the pitch
    # (they stood a pitch apart, the Outer track's on the route's southbound line as its 5 m stations have it)
    from scipy.spatial import cKDTree
    for nm, arc in (('Outer', outer), ('Inner', inner)):
        tr = cKDTree(arc); done = False
        for r in runs:
            q = np.asarray(r[0], float)
            if len(q) < 30: continue
            d, j = tr.query(q); m = np.nonzero((d < 0.3) & (j > 0) & (j < len(arc) - 1))[0]
            e0, e1 = np.linalg.norm(q - arc[0], axis=1), np.linalg.norm(q - arc[-1], axis=1)
            if len(m) < 3 or m[-1] - m[0] != len(m) - 1: continue
            lo, hi = int(m[0]), int(m[-1])
            if lo > 0 and min(e0[lo - 1], e1[lo - 1]) < 0.3: lo -= 1                 # (a point at the curve's very end)
            if hi < len(q) - 1 and min(e0[hi + 1], e1[hi + 1]) < 0.3: hi += 1
            new = _even(arc, PITCH / 2)
            if j[lo] > j[hi]: new = new[::-1]
            dev = float(d[lo:hi + 1].max())
            for c in (1, 2, 3):
                v = np.asarray(r[c]); r[c] = np.concatenate([v[:lo], np.full(len(new), v[lo]), v[hi + 1:]])
            r[0] = np.vstack([q[:lo], new, q[hi + 1:]]); done = True
            print('Tower 8: the %s track\'s curve: %d points replaced by %d on the true curve (they lay within %.3f m of it)' % (nm, hi - lo + 1, len(new), dev))
            break
        assert done, 'Tower 8: the %s track\'s curve was not found among the tracks' % nm
    # heights: every new track takes the rails' height of the track it leaves and of the one it joins
    def ynear(p):
        best = (1e9, None)
        for r in runs:
            q = np.asarray(r[0], float)
            if len(q) < 30: continue
            i = int(np.linalg.norm(q - p, axis=1).argmin())
            for j in (i - 1, i):                                                 # the nearer of the two lengths of track that meet at that point
                if j < 0 or j + 1 >= len(q): continue
                v = q[j + 1] - q[j]; u = float(np.clip((p - q[j]) @ v / max(float(v @ v), 1e-9), 0, 1)); d = float(np.linalg.norm(q[j] + v * u - p))
                if d < best[0]: best = (d, float(r[1][j] + (r[1][j + 1] - r[1][j]) * u))
        assert best[0] < 0.05, 'Tower 8: a new track begins %.2f m from any track (a = %.1f, b = %.1f)' % ((best[0],) + ab(p))
        return best[1]
    def track(path, pitch, **kw):
        q = _even(path, pitch); return _run(q, np.linspace(ynear(path[0]), ynear(path[-1]), len(q)), STEEL | NOBENT, **kw)
    N = {}
    N['way_out'] = track(way_out, PITCH / 2); N['way_in'] = track(way_in, PITCH / 2)
    qs = _even(stub, PITCH / 2); N['stub'] = _run(qs, ynear(stub[0]), STEEL | NOBENT, joined=(True, False)); N['stub'][2][-1] |= FREE | POST
    N['scissors_1'] = track(sc1, PITCH / 2); N['scissors_2'] = track(sc2, PITCH / 2); N['sherman'] = track(sher, PITCH / 2)
    H = float(N['way_out'][1][0])
    # the junction's own bents carry every track inside it
    aW, aE, bN, bS = -52.0, 52.0, -42.0, 10.0; nz = 0
    for r in runs:
        if not len(r[0]): continue
        q = (np.asarray(r[0], float) - O); a_, b_ = q @ east, q @ sv; m = (a_ > aW) & (a_ < aE) & (b_ > bN) & (b_ < bS)
        if m.any(): r[2] = np.where(m, np.asarray(r[2], int) | NOBENT, np.asarray(r[2], int)); nz += int(m.sum())
    new = [N[k] for k in ('way_out', 'way_in', 'stub', 'scissors_1', 'scissors_2', 'sherman')]       # (the caller puts them last in the list, after the tracks they leave and join: those tracks' timbers run through)
    print('Tower 8: %d track(s) between the connector\'s two tracks west of the junction taken out' % gone)
    print('Tower 8: the way out off the Inner track %.1f m radius, turning %.1f degrees, leaving Wells Street %.1f m north of the north Van Buren track and coming onto it %.1f m west of the Outer track\'s line; rails at %.2f to %.2f m' % (
        R_OUT_WAY, math.degrees(th_w), T_a, -ab(way_out[-1])[0], N['way_out'][1][0], N['way_out'][1][-1]))
    print('Tower 8: the way in, a crossover off the south track from %.1f m west of that line onto the north track at %.1f m east of it (%.2f m over all), %.1f m short of where the Outer Loop\'s curve crosses the north track (%.1f m east)' % (-(aB - L), aB, L, WAY_IN_SHORT, xN))
    print('Tower 8: the dead end off the Outer track from where its curve begins (%.1f m north of the north track): %.1f m radius, %.1f m long, a bumping post at its end' % (-ab(S0)[1], STUB_R, STUB_LEN))
    print('Tower 8: the scissors %.0f to %.0f m west of the Outer track\'s line (rails %.2f to %.2f m); the Sherman Street crossover %.0f to %.0f m east of it, off the Inner track onto the Outer' % (
        -(SCISSORS_AT - L / 2), -(SCISSORS_AT + L / 2), N['scissors_1'][1][0], N['scissors_1'][1][-1], SHERMAN_AT - L / 2, SHERMAN_AT + L / 2))
    print('Tower 8: %d points of the tracks inside the junction carried by its own bents' % nz)
    # ---- what stands under the junction ----
    paths = {'W': _join(_seg(xy(0.0, bN - 8), I_WS - south * T_out), outer, _seg(outer[-1], onS(aE + 8))), 'E': _join(_seg(xy(Dw, bN - 8), I_EN - south * T_in), inner, _seg(inner[-1], onN(aE + 8))),
             'N': _seg(onN(aW - 8), onN(aE + 8)), 'S': _seg(onS(aW - 8), onS(aE + 8)), 'out': way_out, 'in': way_in, 'stub': stub}
    AB = {k: (np.asarray(v, float) - O) @ np.stack([east, sv], axis=1) for k, v in paths.items()}
    def crossings(axis, v, lo, hi):
        """Where the junction's tracks cross the line a = v (axis 0) or b = v (axis 1): the other coordinate of each, within lo..hi."""
        out_ = []
        for q in AB.values():
            w = q[:, axis] - v; k = np.nonzero(w[:-1] * w[1:] <= 0)[0]
            for i in k:
                u = w[i] / (w[i] - w[i + 1]) if w[i] != w[i + 1] else 0.0; c = float(q[i, 1 - axis] + (q[i + 1, 1 - axis] - q[i, 1 - axis]) * u)
                if lo <= c <= hi: out_.append(c)
        return out_
    rowW, rowE, rowN, rowS = -1.7, Dw + 1.7, -1.7, sN + 1.7                       # the rows the two streets' columns stand in: 1.7 m outside each outer track
    bents = []
    def bent(P, Q, oa=0.7, ob=0.7, cols=3): bents.append((np.asarray(P, float), np.asarray(Q, float), oa, ob, cols))
    def across_wells(b):
        c = crossings(1, b, -20.0, 30.0); a0 = min(rowW, min(c) - 1.9); a1 = max(rowE, max(c) + 1.9); bent(xy(a0, b), xy(a1, b))
    def across_van_buren(a):
        c = crossings(0, a, -40.0, 12.0); b0 = min(rowN, min(c) - 1.9); b1 = max(rowS, max(c) + 1.9); bent(xy(a, b0), xy(a, b1))
    for b in (-36.0, -24.0, -13.0): across_wells(b)
    cNW, cNE, cSW, cSE = xy(rowW, rowN), xy(rowE, rowN), xy(rowW, rowS), xy(rowE, rowS)       # the four corners of the crossing: a column at each, a girder along each side
    bent(cNW, cNE); bent(cSW, cSE); bents.append((cNW, cSW, 0.0, 0.0, 0)); bents.append((cNE, cSE, 0.0, 0.0, 0))
    for a in (-46.0, -36.0, -26.0, -16.0, -7.5, 13.0, 22.0, 31.0, 40.0, 49.0): across_van_buren(a)
    # the tower: south of the south track at the junction's west side, over the corner of the two streets, carried out from the
    # structure on two girders (chicago-l.org: "set south of the junction, cantilevered off the elevated structure over the
    # corner of Wells and Van Buren"). ASSUMED: its place to a few metres, from the photographs looking west
    tw = xy(TOWER_AT, sN + 2.0 + 2.3)
    for da in (-1.2, 1.2): bents.append((xy(TOWER_AT + da, rowS), xy(TOWER_AT + da, sN + 2.0 + 4.6 + 0.4), 0.0, 0.0, 0))
    # no column in a roadway: between the rows of either street only at the crossing's own corners
    for P, Q, oa, ob, cols in bents:
        for c in ((P,) if cols & 1 else ()) + ((Q,) if cols & 2 else ()):
            a, b = ab(c); inw = rowW + 0.05 < a < rowE - 0.05 and b < rowN; inv = rowN + 0.05 < b < rowS - 0.05
            assert not (inw or inv), 'Tower 8: a column in the roadway at a = %.1f, b = %.1f' % (a, b)
    # ---- the floor between tracks that part or meet a deck's width apart ----
    floors = []
    def strip(A, B, kind=0):
        for i in range(len(A) - 1):
            floors.append((A[i], B[i], B[i + 1], kind)); floors.append((A[i], B[i + 1], A[i + 1], kind))
    def ruled(pa, pb, da, db, n, kind=0):
        strip([_at(pa, da[0] + (da[1] - da[0]) * k / n) for k in range(n + 1)], [_at(pb, db[0] + (db[1] - db[0]) * k / n) for k in range(n + 1)], kind)
    def parting(pa, pb, limit=5.8, step=0.5, n=10):
        """Two paths that begin together (or a track's width apart) and part: the floor between them for as long as they are within a deck's width."""
        d = 0.0
        while d < min(_along(pa)[-1], _along(pb)[-1]) - step and np.linalg.norm(_at(pa, d + step) - _at(pb, d + step)) < limit: d += step
        if d > 1.0: ruled(pa, pb, (0.0, d), (0.0, d), n)
        return d
    Li, Lo = _along(inner)[-1], _along(outer)[-1]
    ruled(inner, outer, (0.0, Li), (0.0, Lo), 24)                                 # the two curves of the Loop, side by side
    parting(inner, way_out); parting(outer, stub); parting(way_out, _join(stub, _seg(stub[-1], stub[-1] + _unit(stub[-1] - stub[-2]) * 0.1)))
    parting(way_out[::-1], _seg(way_out[-1], onN(ab(way_out[-1])[0] + 40.0)))      # the way out coming onto the north track
    parting(inner[::-1], _seg(inner[-1], onN(ab(inner[-1])[0] - 40.0))); parting(outer[::-1], _seg(outer[-1], onS(ab(outer[-1])[0] - 40.0)))      # the curves coming onto the Van Buren tracks
    print('Tower 8: %d bents, %d pieces of floor' % (len(bents), len(floors)))
    mid = lambda path: _at(path, _along(path)[-1] / 2)
    J = {'new': new, 'bents': bents, 'floors': floors, 'level': H, 'tower': {'at': tw, 'east': east}, 'ways': {'in': mid(way_in), 'out': mid(way_out)}, 'xy': xy, 'ab': ab,
         'paths': {'way_out': way_out, 'way_in': way_in, 'stub': stub, 'inner': inner, 'outer': outer, 'scissors_1': sc1, 'scissors_2': sc2, 'sherman': sher}}
    return runs, J
