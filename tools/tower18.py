"""Tower 18, the junction over Lake and Wells Streets, as it was from 1913 to 1969.

Called by tools/build_branches.py once every other rule has had its say. Whatever side track lay inside the junction
(today's map's junction of 1969 and after: both Lake Street tracks straight through, double-track curves) is taken out
and the junction of 1950 laid in its place, every track an exact straight or circular curve:

  - the Wells Street southbound track (the Outer Loop, the route's `alt`) dead straight through;
  - our own track's curve, north out of Lake Street (tools/build_route.py: one arc);
  - the Inner Loop's curve from Lake Street south into Wells Street, and outside it, a track's width away, the
    "Outer-Loop-around" curve (in place until 1961; no regular service in 1950);
  - the Lake Street trains' way out: off the Inner track in Lake Street, across the Outer-Loop-around curve and the
    straight Wells Street track, to the westbound Lake Street track (a reverse curve of 150 ft, ASSUMED radius);
  - the Lake Street trains' way in: off the eastbound Lake Street track, across the Outer track in Wells Street, onto
    the Inner; and the eastbound track's dead end beyond that switch, with a bumping post.

Which tracks there were and what crossed what: chicago-l.org, Tower 18 (the text, and the track map "between the 1913
and 1969 service revisions"); docs/CTA_ROUTES_1950.md. ASSUMED: every dimension. The curves all leave Lake Street at
one station, and reach Wells Street at one, and take the radii that follow from our own curve's (about 35 m inside, 40
outside, where the real curves were of 90 ft: see tools/build_route.py). Not laid: a short dead-end track the map of
1930 shows between the two tracks north of the junction (they stand 3.9 m apart here: no room).

The two crossovers the tower worked from its second machine are laid too (crossovers, below): in Wells Street at
Washington Street, from the Outer track to the Inner, and in Lake Street at LaSalle Street, from the Inner track back to
the Outer. They took Ravenswood trains round the Inner Loop late in the evening and on Sundays from 15 January 1950
(chicago-l.org, Tower 18; the Ravenswood's route history, docs/CTA_ROUTES_1950.md).

Also given, for src/world.cpp (src/gen/junctions.cpp): the bents that carry the junction, set out by hand so that no
column stands between the rows of columns of either street; the pieces of floor between tracks that part or meet a
deck's width apart; and the tower's place.

A run is [points (n, 2: x east, z south), rail height, flags, weight, joined at each end, kind at each end, distance
from the route at each end], as tools/build_branches.py keeps them.
"""
import math
import numpy as np

R_OUT = 45.72            # the reverse curve of the Lake Street trains' way out: 150 ft. ASSUMED
STUB = 14.0              # the eastbound Lake Street track beyond its switch, to the bumping post. ASSUMED length
XO_FROG = 2 * math.atan(1 / 12.0)      # the crossovers' frogs: No. 6, 1 in 6. ASSUMED
XO_R = 87.0              # and their curves: 285 ft. ASSUMED: with that frog a crossover between tracks 3.95 m apart is 38 m long over all, as today's map has the one at Washington Street
XO_WASHINGTON = 279.0    # where the Wells Street crossover comes onto the Inner track: metres south of the line of our Lake Street track (the centre line of Washington Street on today's map)
STEEL, NOBENT, FREE, POST = 1, 512, 256, 128
THIRD_L, THIRD_R = 524288, 1048576      # a third rail on the left, the right of the track (the way its points run)

def _unit(v):
    v = np.asarray(v, float); return v / max(float(np.linalg.norm(v)), 1e-12)
def _right(u): return np.array([-u[1], u[0]])            # x east, z south: to the right of travel
def _meet(p1, d1, p2, d2):
    return p1 + d1 * np.linalg.solve(np.array([[d1[0], -d2[0]], [d1[1], -d2[1]]]), p2 - p1)[0]
def _arc(p0, d0, turn, R, n=None):
    """Points along a circular curve from p0, heading d0, turning by `turn` radians (to the right if positive), and the heading at its end."""
    c = p0 + _right(d0) * R * (1.0 if turn > 0 else -1.0)
    n = n or max(2, int(math.ceil(R * abs(turn) / 0.05)))
    out = []
    for j in range(n + 1):
        a = turn * j / n; ca, sa = math.cos(a), math.sin(a)
        d = np.array([d0[0] * ca - d0[1] * sa, d0[0] * sa + d0[1] * ca])
        out.append(c - _right(d) * R * (1.0 if turn > 0 else -1.0))
    a = turn; ca, sa = math.cos(a), math.sin(a)
    return np.array(out), np.array([d0[0] * ca - d0[1] * sa, d0[0] * sa + d0[1] * ca])
def _seg(a, b, step=0.05):
    n = max(1, int(math.ceil(float(np.linalg.norm(b - a)) / step)))
    return np.array([a + (b - a) * j / n for j in range(n + 1)])
def _join(*parts):
    out = [parts[0]]
    for p in parts[1:]: out.append(p[1:] if np.linalg.norm(p[0] - out[-1][-1]) < 1e-6 else p)
    return np.vstack(out)
def _even(path, pitch):
    """The points of a finely drawn path, evenly spaced along it at about `pitch`."""
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    n = max(1, int(round(s[-1] / pitch))); t = np.linspace(0, s[-1], n + 1)
    return np.stack([np.interp(t, s, path[:, 0]), np.interp(t, s, path[:, 1])], axis=1)
def _along(path):
    return np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
def _at(path, d):
    s = _along(path); return np.array([np.interp(d, s, path[:, 0]), np.interp(d, s, path[:, 1])])
def _cross_a(path, e, I, a):
    """Where a path crosses the line a = const of the frame (e, I): the point, or None."""
    v = (path - I) @ e - a; k = np.nonzero(v[:-1] * v[1:] <= 0)[0]
    if not len(k): return None
    k = int(k[0]); u = v[k] / (v[k] - v[k + 1]) if v[k] != v[k + 1] else 0.0
    return path[k] + (path[k + 1] - path[k]) * u

def geometry(env):
    """The junction's lines and curves, each a fine path (points 5 cm apart), from what the route gives."""
    t = env['t18']; line, tracks, right, STEP = env['line'], env['tracks'], env['right'], env['STEP']
    G = {}
    uL = _unit(t['uL']); uW = _unit(t['uW']); I = np.array(t['I'], float); TC = np.array(t['TC'], float); CT = np.array(t['CT'], float)
    D = float(t['D']); R2 = float(t['R']); kTC, kCT = int(t['kTC']), int(t['kCT'])
    E = np.asarray(env['E'], float); u18 = _unit(env['u18']); n18 = np.asarray(env['n18'], float); Dw = float(env['Dw'])
    dS = -u18                                            # down Wells Street
    south = -_right(uL)                                  # square across Lake Street, southwards
    G.update(t18=t, uL=uL, uW=uW, I=I, TC=TC, CT=CT, D=D, R2=R2, dS=dS, south=south, E=E, u18=u18, n18=n18, Dw=Dw, level=float(t['level']))
    # the frame the junction is set out in: a metres east of the corner along Lake Street, b metres south of our Lake Street track
    G['e'] = -uL; G['ab'] = lambda p: np.array([float((np.asarray(p) - I) @ -uL), float((np.asarray(p) - I) @ south)])
    G['xy'] = lambda a, b: I - uL * a + south * b
    S5 = TC + south * D                                  # where the Inner track's curves leave it: square across from our own curve's beginning
    P_out = line[kTC].copy(); P_in = line[kTC] + right[kTC] * tracks[kTC, 3]       # the last station of the route's two Lake Street tracks short of the curve
    assert abs(float((P_in - S5) @ south)) < 0.02 and abs(float((P_out - TC) @ south)) < 0.02, 'the Lake Street tracks are not where Tower 18 is set out from'
    WEp = E + n18 * Dw                                   # a point of the Wells Street Inner track's line
    # our own curve (drawn by the route; here for what is set out beside it)
    t2, _ = _arc(TC, uL, +math.acos(float(np.clip(uL @ uW, -1, 1))), R2); G['T2'] = _join(_seg(P_out, TC), t2)
    # the Inner Loop's curve: Lake Street's Inner track to Wells Street's
    I5 = _meet(S5, uL, WEp, u18); T5len = float((I5 - S5) @ uL); ph = math.acos(float(np.clip(uL @ dS, -1, 1)))
    R5 = T5len / math.tan(ph / 2); t5, _ = _arc(S5, uL, -ph, R5); E5 = I5 + dS * T5len
    assert np.linalg.norm(t5[-1] - E5) < 1e-6
    G.update(S5=S5, P_in=P_in, P_out=P_out, I5=I5, E5=E5, R5=R5, T5=_join(_seg(P_in, S5), t5), C5=S5 + south * R5, ph5=ph)
    # the Outer-Loop-around curve: off our own track where its curve begins, to the Wells Street southbound track
    I3 = _meet(TC, uL, E, u18); T3len = float((I3 - TC) @ uL); R3 = T3len / math.tan(ph / 2); t3, _ = _arc(TC, uL, -ph, R3); E3 = I3 + dS * T3len
    G.update(I3=I3, E3=E3, R3=R3, T3=_join(_seg(P_out, TC), t3), C3=TC + south * R3)
    # Lake Street trains in: the eastbound track round to the Inner track, ending where the Inner Loop's curve ends
    ph6 = math.acos(float(np.clip(-uL @ dS, -1, 1))); R6 = T5len / math.tan(ph6 / 2); G6 = I5 + uL * T5len
    t6, _ = _arc(G6, -uL, +ph6, R6); assert np.linalg.norm(t6[-1] - E5) < 1e-6
    G.update(G6=G6, R6=R6, T6=t6, C6=G6 + south * R6, ph6=ph6, B6=G6 - uL * STUB)
    # Lake Street trains out: off the Inner track where its curve leaves it, over to the line of our own (the westbound Lake Street) track
    ph4 = math.acos(1 - D / (2 * R_OUT)); a4, d4 = _arc(S5, uL, +ph4, R_OUT); b4, d4b = _arc(a4[-1], d4, -ph4, R_OUT); G4 = b4[-1]
    assert abs(float((G4 - TC) @ south)) < 1e-6 and float(d4b @ uL) > 1 - 1e-9
    G.update(G4=G4, T4=_join(_seg(P_in, S5), a4, b4), ph4=ph4)
    G['Q0'] = _meet(TC, uL, E, u18)                      # where the westbound Lake Street track crosses the Wells Street southbound
    return G

def _run(pts, y, flags, joined=(True, True), kinds=(2, 2)):
    n = len(pts)
    return [np.asarray(pts, float), np.full(n, float(y)) if np.isscalar(y) else np.asarray(y, float), np.full(n, int(flags), int) if np.isscalar(flags) else np.asarray(flags, int),
            np.ones(n), [bool(joined[0]), bool(joined[1])], [int(kinds[0]), int(kinds[1])], [0.0, 0.0]]

def lay(runs, env):
    """Takes out what lay in the junction and lays it as it was. Returns the runs and what src/world.cpp is to draw there."""
    G = geometry(env); PITCH = env['PITCH']; ab = G['ab']; xy = G['xy']; uL, south, dS, u18 = G['uL'], G['south'], G['dS'], G['u18']
    H = round(G['level'], 2); D = G['D']
    aTC = ab(G['TC'])[0]; aG6 = ab(G['G6'])[0]; bE5 = ab(G['E5'])[1]; bE = ab(G['E'])[1]
    aW, aE, bN, bS = aG6 - 6.0, aTC + 12.0, bE - 3.0, bE5 + 6.0
    def inside(p):
        q = np.array([ab(v) for v in p]); return (q[:, 0] > aW) & (q[:, 0] < aE) & (q[:, 1] > bN) & (q[:, 1] < bS)
    kept, cut = [], []                                   # cut: (piece, which end was cut)
    for r in runs:
        m = inside(r[0]) if len(r[0]) else np.zeros(0, bool)
        if not m.any(): kept.append(r); continue
        i = 0; n = len(m)
        while i < n:
            if m[i]: i += 1; continue
            j = i
            while j < n and not m[j]: j += 1
            if j - i >= 2:
                piece = [np.asarray(r[c])[i:j].copy() for c in (0, 1, 2, 3)] + [[r[4][0] if i == 0 else True, r[4][1] if j == n else True], list(r[5]), [r[6][0] if i == 0 else 0.0, r[6][1] if j == n else 0.0]]
                cut.append((piece, (i > 0, j < n)))
            i = j
    # which of the four approaches each cut piece is: by where its cut end lies
    WEp = G['E'] + G['n18'] * G['Dw']
    found = {}
    for piece, (c0, c1) in cut:
        pts = piece[0]
        if c0 and c1: print('Tower 18: a track cut at both ends by the junction, %d points: left out' % len(pts)); continue
        if c0: piece[:4] = [v[::-1] for v in piece[:4]]; piece[4] = piece[4][::-1]; piece[6] = piece[6][::-1]; pts = piece[0]      # the cut end last
        a, b = ab(pts[-1]); d = _unit(pts[-1] - pts[-2]); name = None
        if a <= aW and abs(b) < 1.5 and abs(d @ uL) > 0.99: name = 'lake_w_north'
        elif a <= aW and abs(b - D) < 1.5 and abs(d @ uL) > 0.99: name = 'lake_w_south'
        elif b >= bS and abs(float((pts[-1] - G['E']) @ G['n18'])) < 0.6 and abs(d @ u18) > 0.99: name = 'wells_s_west'
        elif b >= bS and abs(float((pts[-1] - WEp) @ G['n18'])) < 0.6 and abs(d @ u18) > 0.99: name = 'wells_s_east'
        if name is None or name in found:
            L = float(np.linalg.norm(np.diff(pts, axis=0), axis=1).sum())
            print('Tower 18: a piece of track ending at the junction that is none of its approaches (%.0f m, ending at a = %.1f, b = %.1f): %s' % (L, a, b, 'left out' if L < 80 else 'KEPT'))
            if L >= 80: kept.append(piece)
            continue
        found[name] = piece
    missing = [n_ for n_ in ('lake_w_north', 'lake_w_south', 'wells_s_west', 'wells_s_east') if n_ not in found]
    assert not missing, 'Tower 18: approaches not found among the tracks: %s' % missing
    N = {}
    def ease(piece, p0, d0, dist_of):
        """A cut piece brought onto the line (p0, d0) over the last 70 m before the cut, and to the junction's level over the last 100."""
        pts, y = piece[0], np.asarray(piece[1], float)
        dd = np.array([dist_of(p) for p in pts]); w = np.clip((70.0 - dd) / 58.0, 0, 1); w = w * w * (3 - 2 * w)      # (wholly on the line for its last 12 m)
        on = p0 + np.outer((pts - p0) @ d0, d0)
        piece[0] = pts + (on - pts) * w[:, None]
        w2 = np.clip((100.0 - dd) / 88.0, 0, 1); w2 = w2 * w2 * (3 - 2 * w2); piece[1] = y * (1 - w2) + H * w2
        return float((np.linalg.norm(on - pts, axis=1) * w).max()), float(np.abs(y - piece[1]).max())
    def extend(piece, path, flags=STEEL | NOBENT, y=None, pitch=None):
        """The piece carried on along a path that begins where it ends."""
        q = _even(path, pitch or PITCH)[1:]
        piece[0] = np.vstack([piece[0], q]); piece[1] = np.concatenate([piece[1], np.full(len(q), H) if y is None else y(q)])
        piece[2] = np.concatenate([piece[2], np.full(len(q), flags, int)]); piece[3] = np.concatenate([piece[3], np.ones(len(q))])
        piece[4][1] = True; piece[6][1] = 0.0
    CURVE = PITCH / 2
    # the westbound Lake Street track: straight on our own track's line across Wells Street, then the reverse curve up from the Inner track (laid westwards here, from the junction out)
    p = found['lake_w_north']; mv = ease(p, G['TC'], uL, lambda q: aW - ab(q)[0])
    extend(p, _seg(p[0][-1], G['G4'])); extend(p, G['T4'][::-1], pitch=CURVE)
    print('Tower 18: the westbound Lake Street track brought onto the line of our own (by up to %.2f m, its rails by %.2f m) and carried across Wells Street; the way out off the Inner track a reverse curve of %.1f m radius, %.1f degrees each way, %.1f m long' % (mv[0], mv[1], R_OUT, math.degrees(G['ph4']), 2 * R_OUT * math.sin(G['ph4'])))
    N['lake_north'] = p
    # the eastbound Lake Street track, round into Wells Street; and its dead end beyond the switch
    p = found['lake_w_south']; mv = ease(p, G['S5'], uL, lambda q: aW - ab(q)[0])
    extend(p, _seg(p[0][-1], G['G6'])); extend(p, G['T6'], pitch=CURVE); N['lake_south'] = p
    stub = _run(_even(_seg(G['G6'], G['B6']), PITCH / 2), H, STEEL | NOBENT, joined=(True, False)); stub[2][-1] |= FREE | POST; N['stub'] = stub
    print('Tower 18: the eastbound Lake Street track brought onto the Inner track\'s line (by up to %.2f m, its rails by %.2f m); its curve into Wells Street %.2f m radius, turning %.1f degrees; its dead end %.0f m beyond the switch' % (mv[0], mv[1], G['R6'], math.degrees(G['ph6']), STUB))
    # Wells Street: the Inner track begins where the two curves meet; the southbound track runs on to the southbound line's end beside ours
    p = found['wells_s_east']; extend(p, _seg(p[0][-1], G['E5'])); N['wells_east'] = p
    p = found['wells_s_west']; on = G['E'] + np.outer((p[0] - G['E']) @ u18, u18); off = float(np.linalg.norm(on - p[0], axis=1)[-12:].max())
    extend(p, _seg(p[0][-1], G['E']), y=env['alt_y']); N['wells_west'] = p
    print('Tower 18: the Wells Street tracks: the southbound carried straight through to the southbound line\'s end (it lay within %.3f m of that line), the Inner begun where the curves meet, %.1f m south of the Lake Street Inner track' % (off, ab(G['E5'])[1] - D))
    # the Inner Loop's curve and the Outer-Loop-around curve
    N['inner'] = _run(_even(G['T5'], CURVE), H, STEEL | NOBENT); N['around'] = _run(_even(G['T3'], CURVE), H, STEEL | NOBENT)
    print('Tower 18: the Inner Loop\'s curve %.2f m radius and the Outer-Loop-around curve %.2f m, turning %.1f degrees, from one station of Lake Street (where our own curve of %.2f m begins) to one of Wells Street' % (G['R5'], G['R3'], math.degrees(G['ph5']), G['R2']))
    # The third rail (the route's own tracks have it: ours on the right, the track beside it on the left, outside the pair): on
    # the junction's tracks on the side that carries on from those, within the junction only. src/world.cpp breaks it
    # wherever another track comes within its reach, as it does the route's. ASSUMED sides; no side track beyond has one.
    for k, flag in (('wells_west', THIRD_L), ('wells_east', THIRD_R), ('lake_north', THIRD_L), ('lake_south', THIRD_R), ('inner', THIRD_L), ('around', THIRD_R)):
        m = inside(N[k][0]); N[k][2] = np.where(m, np.asarray(N[k][2], int) | flag, N[k][2])
    # in the order their timbers take at a crossing or a switch (src/world.cpp: the earlier track's run through): the straight tracks first
    out = kept + [N[k] for k in ('wells_west', 'wells_east', 'lake_north', 'lake_south', 'inner', 'around', 'stub')]
    G['N'] = N; G['H'] = H
    return out, G

def _xo_path(p0, d, side, D):
    """A crossover from a track at p0, heading d, to the parallel track D metres to its right (side +1) or left (-1): a curve away
    to the frog's angle, a straight, the same curve back. The fine path, its length along the tracks and its straight's length."""
    th = XO_FROG; ls = (D - 2 * XO_R * (1 - math.cos(th))) / math.sin(th); assert ls > 0
    a, d1 = _arc(p0, d, side * th, XO_R); s = _seg(a[-1], a[-1] + d1 * ls); b, d2 = _arc(s[-1], d1, -side * th, XO_R)
    assert float(d2 @ d) > 1 - 1e-12
    return _join(a, s, b), 2 * XO_R * math.sin(th) + ls * math.cos(th), ls

def crossovers(runs, env, G):
    """The two crossovers worked from Tower 18's second machine (seven levers: "one just south of Randolph/Wells, and one just
    east of the junction on Lake Street at LaSalle", chicago-l.org; a towerman's captions of 1962 there call them the
    outer-to-inner and the inner-to-outer Loop switches). Each is laid once, the way the Ravenswood's trains took it, both
    Loop tracks being run the same way round: in Wells Street off the Outer (west) track southwards onto the Inner; in
    Lake Street off the Inner (south) track westwards onto the Outer, which is our own. Today's map has a pair of scissors
    at Washington Street and a diamond at LaSalle Street (which tools/build_branches.py has always left out). The scissors
    are taken out and laid again true. Their other hand, from the Inner track to the Outer, is NOT spoken of in 1950: it
    is kept only because the Metropolitan trains' course leaves the Loop by it (tools/build_cta_paths.py: as Tower 8 is
    laid, the way west leaves the Outer track of Wells Street; in 1950 those trains left from the Inner). ASSUMED: the
    frogs and curves (above), and each one's place to within some 20 m (the Wells Street one where today's is; the Lake
    Street one from where the Inner track is first held at its distance from ours, by the centre line of LaSalle Street)."""
    PITCH = env['PITCH']; ab = G['ab']; uL, south, dS, u18, n18, E, Dw, D, H = G['uL'], G['south'], G['dS'], G['u18'], G['n18'], G['E'], G['Dw'], G['D'], G['H']
    line, tracks, right = env['line'], env['tracks'], env['right']; t = G['t18']; kTC = int(t['kTC'])
    def ynear(run, p):
        i = int(np.argmin(np.linalg.norm(run[0] - p, axis=1))); return float(np.asarray(run[1], float)[i])
    # Wells Street: what today's map has between the two tracks about Washington Street goes
    kept, gone = [], 0
    for r in runs:
        p = r[0]
        if 2 <= len(p) and float(np.linalg.norm(np.diff(p, axis=0), axis=1).sum()) < 60 and all(abs(ab(q)[1] - XO_WASHINGTON) < 90 for q in (p[0], p[-1])):
            o = sorted(abs(float((q - E) @ n18)) for q in (p[0], p[-1]))
            if o[0] < 1.2 and abs(o[1] - Dw) < 1.2: gone += 1; continue
        kept.append(r)
    # ... and the crossover of 1950 is laid: off the Outer track, southwards, to the left
    bB = XO_WASHINGTON; I = G['I']
    onW = lambda b_, off: E + u18 * float((b_ - (E - I) @ south) / (u18 @ south)) + n18 * off          # the Wells Street tracks' lines at b metres south
    B = onW(bB, Dw); probe, L, ls = _xo_path(onW(bB, 0.0), dS, -1, Dw); A = onW(bB, 0.0) - dS * L
    path, L, ls = _xo_path(A, dS, -1, Dw)
    assert np.linalg.norm(path[-1] - B) < 0.02, 'the Wells Street crossover does not come onto the Inner track: %.3f m off' % np.linalg.norm(path[-1] - B)
    q = _even(path, PITCH / 2); ya, yb = float(np.asarray(env['alt_y'](A)).ravel()[0]), ynear(G['N']['wells_east'], B)
    xw = _run(q, np.linspace(ya, yb, len(q)), STEEL | NOBENT)
    # (the other hand of the scissors, Inner to Outer: see above)
    pm, Lm, _ = _xo_path(A + n18 * Dw, dS, +1, Dw); assert np.linalg.norm(pm[-1] - onW(bB, 0.0)) < 0.02
    qm = _even(pm, PITCH / 2); xm = _run(qm, np.linspace(ynear(G['N']['wells_east'], A + n18 * Dw), float(np.asarray(env['alt_y'](onW(bB, 0.0))).ravel()[0]), len(qm)), STEEL | NOBENT)
    print('Tower 18\'s crossovers: in Wells Street %d track(s) of today\'s map between the two tracks at Washington Street taken out; the crossover of 1950 laid from the Outer track %.1f m south of our Lake Street track to the Inner at %.1f m (%.2f m over all, a 1 in 6 frog, curves of %.0f m, %.2f m straight between them; rails at %.2f and %.2f m); the scissors\' other hand, from the Inner track to the Outer, laid with it for the Metropolitan trains\' course (not of 1950)' % (
        gone, ab(A)[1], ab(B)[1], L, XO_R, ls, ya, yb))
    # Lake Street: off the Inner track, westwards, to the right, onto our own
    k = kTC
    while k > 0 and abs(tracks[k - 1, 3] + D) < 1e-3: k -= 1
    A2 = line[k] + right[k] * tracks[k, 3]; path2, L2, ls2 = _xo_path(A2, uL, +1, D); B2 = line[k] + uL * L2
    assert np.linalg.norm(path2[-1] - B2) < 0.02 and abs(float((B2 - G['TC']) @ south)) < 0.02, 'the Lake Street crossover does not come onto our own track'
    assert float((G['TC'] - B2) @ uL) > 30, 'the Lake Street crossover runs into the junction'
    q2 = _even(path2, PITCH / 2); xl = _run(q2, H, STEEL | NOBENT)
    print('Tower 18\'s crossovers: in Lake Street from the Inner track at s = %.0f to our own at s = %.1f (%.2f m over all; %.1f m short of where our curve begins), at the junction\'s level' % (
        k * env['STEP'], k * env['STEP'] + L2, L2, float((G['TC'] - B2) @ uL)))
    # last in the list: their timbers give way to those of the tracks they join
    return kept + [xw, xm, xl]

def junction(G, env):
    """What src/world.cpp draws under and between the junction's tracks: bents, floor, the tower's place."""
    ab, xy = G['ab'], G['xy']; D = G['D']; uL, south = G['uL'], G['south']; e = -uL
    # the rows the two streets' columns stand in: 1.7 m outside each outer track
    def lake_b(a, row): return -1.7 if row == 'N' else D + 1.7
    WWa = lambda b: ab(G['E'] + G['u18'] * float((b - (G['E'] - G['I']) @ south) / (G['u18'] @ south)))[0]          # the Wells Street southbound track's a at b
    def wells_a(b, row): return WWa(b) - 1.7 if row == 'W' else WWa(b) + G['Dw'] + 1.7
    bents = []
    def bent(P, Q, oa=0.7, ob=0.7, cols=3): bents.append((np.asarray(P, float), np.asarray(Q, float), oa, ob, cols))
    def across_lake(a, paths, north_row=False, south_row=False):
        """A bent square across Lake Street at a, under the given tracks: a column 1.9 m beyond the outermost each way, or on the street's own row."""
        bs = [ab(c)[1] for c in (_cross_a(p, e, G['I'], a) for p in paths) if c is not None]
        b0 = -1.7 if north_row else min(bs) - 1.9; b1 = D + 1.7 if south_row else max(bs) + 1.9
        bent(xy(a, b0), xy(a, b1), oa=max(0.7, b0 - (min(bs) - 2.6)), ob=max(0.7, max(bs) + 2.6 - b1))
    def across_wells(b, east=None, west=None, oa=0.7, ob=0.7):
        a0 = wells_a(b, 'W') if west is None else west; a1 = wells_a(b, 'E') if east is None else east
        bent(xy(a0, b), xy(a1, b), oa=oa, ob=ob)
    def radial(path, d, C, inner=1.7, outer=1.7):
        p = _at(path, d); r = _unit(p - C); bent(p - r * inner, p + r * outer)
    aTC = ab(G['TC'])[0]; aG6 = ab(G['G6'])[0]
    T2, T3, T4, T5, T6 = G['T2'], G['T3'], G['T4'], G['T5'], G['T6']
    lead = float(np.linalg.norm(G['TC'] - G['P_out']))              # T2, T3, T4 and T5 begin this far short of the curves' station
    # east of Wells Street
    across_lake(aTC - 14.4, [T2, T3, T4, T5])
    across_lake(11.0, [T4], north_row=True, south_row=True)
    C2 = G['TC'] - south * G['R2']
    radial(T2, lead + 30.4, C2)
    p = _at(T2, lead + 45.6); b_n2 = ab(p)[1]; across_wells(b_n2, east=ab(p)[0] + 1.8)
    across_wells((b_n2 - 1.7) / 2)
    # the four corners of the crossing: a column at each, a girder along each side
    cNW, cNE, cSW, cSE = (xy(wells_a(-1.7, 'W'), -1.7), xy(wells_a(-1.7, 'E'), -1.7), xy(wells_a(D + 1.7, 'W'), D + 1.7), xy(wells_a(D + 1.7, 'E'), D + 1.7))
    bent(cNW, cNE); bent(cSW, cSE); bents.append((cNW, cSW, 0.0, 0.0, 0)); bents.append((cNE, cSE, 0.0, 0.0, 0))
    # south of Lake Street
    bE5 = ab(G['E5'])[1]
    for b in (D + 1.7 + (bE5 - 2.5 - D - 1.7) * k / 3.0 for k in (1, 2, 3)):
        t5 = _cross_b(T5, G, b); reach = (ab(t5)[0] + 2.6 - wells_a(b, 'E')) if t5 is not None else 0.7
        across_wells(b, ob=max(0.7, min(reach, 3.4)))
    radial(T5, lead + G['R5'] * math.radians(44.0), G['C5'], inner=1.7, outer=float(G['R3'] - G['R5']) + 1.7)
    # west of Wells Street
    radial(T6, 27.0, G['C6'])
    across_lake(aG6 + 14.5, [T6], north_row=True)
    bent(xy(aG6 - 0.7, -1.7), xy(aG6 - 0.7, D + 1.7))
    # floors: between tracks that part or meet a deck's width apart
    floors = []
    def strip(A, B, kind=0):
        for i in range(len(A) - 1):
            floors.append((A[i], B[i], B[i + 1], kind)); floors.append((A[i], B[i + 1], A[i + 1], kind))
    def ruled(pa, pb, da, db, n, kind=0):
        """Between two paths, from distance da[0] to da[1] along the one and db[0] to db[1] along the other."""
        strip([_at(pa, da[0] + (da[1] - da[0]) * k / n) for k in range(n + 1)], [_at(pb, db[0] + (db[1] - db[0]) * k / n) for k in range(n + 1)], kind)
    def gap_end(pa, pb, d0, step, limit=5.8, sign=1.0):
        d = d0
        while abs(d - d0) < 40 and np.linalg.norm(_at(pa, d) - _at(pb, d)) < limit: d += sign * step
        return d
    L3 = _along(T3)[-1]; L5 = _along(T5)[-1]
    ruled(T3, T5, (lead, L3), (lead, L5), 24)                                    # the Inner Loop's curve and the Outer-Loop-around, side by side
    d = gap_end(T2, T4, lead, 0.5); ruled(T2, T4, (lead, d), (lead, d), 12)       # our own curve and the Lake Street trains' way out, as they part
    x34 = _first_crossing(T3, T4); ruled(T3, T4, (lead, x34[0]), (lead, x34[1]), 8)
    L2 = _along(T2)[-1]; WW = _seg(G['E3'], G['E'], 0.25)                         # the Wells Street southbound track, northwards
    dct = float(_along(WW)[np.argmin(np.linalg.norm(WW - (G['CT'] + (G['E'] - G['CT']) @ G['n18'] * G['n18']), axis=1))])
    k = 0
    while k < 80 and np.linalg.norm(_at(T2, L2 - 0.5 * k) - _at(WW, dct - 0.5 * k)) < 5.8: k += 1
    ruled(T2, WW, (L2, L2 - 0.5 * k), (dct, dct - 0.5 * k), 12)                   # our own curve coming alongside the southbound track
    k = 0
    while k < 80 and np.linalg.norm(_at(T3, L3 - 0.5 * k) - _at(WW, 0.5 * k)) < 5.8: k += 1
    ruled(T3, WW[::-1], (L3 - 0.5 * k, L3), (_along(WW)[-1] - 0.5 * k, _along(WW)[-1]), 12)      # the Outer-Loop-around coming onto it
    # the tower: on the line of the eastbound Lake Street track, east of the Wells Street southbound track, clear of both (ESTIMATED from photographs: see src/world.cpp)
    tower = {'at': xy(WWa(D) + 4.0, D + 0.75), 'east': e, 'south': south}
    return {'bents': bents, 'floors': floors, 'tower': tower, 'zone': (math.ceil(G_s(G, 'sTC') / 5.0) * 5.0, math.ceil(G_s(G, 'sCT') / 5.0) * 5.0)}

def G_s(G, key): return float(G['t18'][key])
def _cross_b(path, G, b):
    v = (path - G['I']) @ G['south'] - b; k = np.nonzero(v[:-1] * v[1:] <= 0)[0]
    if not len(k): return None
    k = int(k[0]); u = v[k] / (v[k] - v[k + 1]) if v[k] != v[k + 1] else 0.0
    return path[k] + (path[k + 1] - path[k]) * u
def _first_crossing(pa, pb):
    """Where two fine paths first cross: the distance along each."""
    from scipy.spatial import cKDTree
    sa, sb = _along(pa), _along(pb); d, j = cKDTree(pb).query(pa)
    m = np.nonzero((d < 0.06) & (sa > 3.0))[0]
    i = int(m[np.argmin(d[m])]) if len(m) else int(np.argmin(np.where(sa > 3.0, d, 1e9)))
    return float(sa[i]), float(sb[j[i]])
