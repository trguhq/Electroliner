"""Elevated lines of 1950 that have since been taken down (data/old_l_1950.json), as track.

Called by tools/build_branches.py once the map's tracks have been made into runs. Each old line is
built FROM the tracks it joined: a track that ran straight on from one of the Loop's starts at a
point of that track and continues along its own straight line; a track that curved away starts
at a point of the track it left, heading the way that track heads, so that every junction is a
switch on a track already drawn and nothing has to be moved to fit afterwards.

A run is [points (n, 2: x east, z south), rail height, flags, weight, joined at each end, kind at
each end, distance from the route at each end], as tools/build_branches.py keeps them.
"""
import json, math, os
import numpy as np

def _unit(v):
    v = np.asarray(v, float); return v / max(float(np.linalg.norm(v)), 1e-9)
def _tan(p, i):
    return _unit(p[min(i + 1, len(p) - 1)] - p[max(i - 1, 0)])
def _fit_dir(p, i, sgn, metres, pitch):
    """The direction of the straight a run lies on at point i, looking sgn along it."""
    n = max(2, int(metres / pitch)); j = int(np.clip(i + sgn * n, 0, len(p) - 1))
    return _unit(p[j] - p[i])
def _hermite(p0, t0, p1, t1, n):
    chord = float(np.linalg.norm(p1 - p0)); turn = math.acos(max(-1.0, min(1.0, float(t0 @ t1))))
    m = chord * (1 + 0.17 * turn / (math.pi / 2))
    u = np.linspace(0, 1, n)[:, None]; u2 = u * u; u3 = u2 * u
    return p0 * (2 * u3 - 3 * u2 + 1) + t0 * m * (u3 - 2 * u2 + u) + p1 * (-2 * u3 + 3 * u2) + t1 * m * (u3 - u2)
def _rounded(verts, radii, step=1.0):
    """A line through the given corners, each rounded to its radius (a circular arc)."""
    V = [np.asarray(v, float) for v in verts]; out = [V[0]]
    for i in range(1, len(V) - 1):
        a = _unit(V[i] - V[i - 1]); b = _unit(V[i + 1] - V[i]); r = radii[i - 1]
        cs = max(-1.0, min(1.0, float(a @ b))); th = math.acos(cs)
        if th < 1e-4 or r <= 0: out.append(V[i]); continue
        tl = r * math.tan(th / 2); p0 = V[i] - a * tl; p1 = V[i] + b * tl
        side = 1.0 if (a[0] * b[1] - a[1] * b[0]) > 0 else -1.0
        nrm = np.array([-a[1], a[0]]) * side; c = p0 + nrm * r
        a0 = math.atan2(p0[1] - c[1], p0[0] - c[0]); n = max(3, int(r * th / step))
        for k in range(n + 1):
            ang = a0 + side * th * k / n; out.append(c + r * np.array([math.cos(ang), math.sin(ang)]))
    out.append(V[-1])
    return np.array(out)
def _resample(p, pitch):
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    keep = np.concatenate([[True], np.diff(s) > 1e-6]); p = p[keep]; s = s[keep]
    n = max(2, int(round(s[-1] / pitch)) + 1); t = np.linspace(0, s[-1], n)
    return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1)

PLATS = []; STATS = []          # platforms (ends of the middle line, rail height, half width, flags) and where trains call
def _plat(a, b, y, half, away=None, canopy=True, posts=True, stair=False):
    """A platform: flags 1 a canopy, 2 or 4 a railing along its left or right edge (the side away from the track), 8 on posts, 16 a stair."""
    a = np.asarray(a, float); b = np.asarray(b, float); d = _unit(b - a); nl = np.array([d[1], -d[0]])
    f = (1 if canopy else 0) | (8 if posts else 0) | (16 if stair else 0)
    if away is not None: f |= 2 if float(np.asarray(away, float) @ nl) > 0 else 4
    PLATS.append([float(a[0]), float(a[1]), float(b[0]), float(b[1]), float(y), float(half), f])

def _tracks_at(runs, pos, head, radius=9.0):
    """The tracks running along `head` near a place: (run, point, metres to the right of the place), leftmost first."""
    right = np.array([-head[1], head[0]]); out = []
    for ri, r in enumerate(runs):
        p = r[0]; d = np.linalg.norm(p - pos, axis=1); i = int(d.argmin())
        if d[i] > radius or not (r[2][i] & 1): continue
        if abs(float(_tan(p, i) @ head)) < 0.95: continue
        out.append((ri, i, float((p[i] - pos) @ right)))
    return sorted(out, key=lambda t: t[2])

def metropolitan(runs, M, env):
    proj, ground, roll, smooth, PITCH, unproj = env['proj'], env['ground'], env['roll'], env['smooth'], env['PITCH'], env['unproj']
    E = np.array([1.0, 0.0]); S = np.array([0.0, 1.0])               # x east, z south
    vb = _tracks_at(runs, np.array(proj(*M['probe_van_buren'])), E)   # heading east the right is south: Inner (north) first, Outer last
    wl = _tracks_at(runs, np.array(proj(*M['probe_wells'])), S)       # heading south the right is west: Inner (east) first, Outer last
    if len(vb) < 2 or len(wl) < 2: print('old L: the Loop tracks at Tower 8 not found (%d, %d)' % (len(vb), len(wl))); return [], {}
    (ri_in, i_in, _), (ri_out, i_out, _) = vb[0], vb[-1]
    win = [t for t in wl if t[0] == ri_in]
    if not win: print('old L: the Inner track on Wells is not the Inner track on Van Buren'); return [], {}
    w_in = win[0][1]
    P_out, P_in = runs[ri_out][0], runs[ri_in][0]
    def west_step(p, i): return 1 if p[min(i + 1, len(p) - 1), 0] < p[max(i - 1, 0), 0] else -1
    def tangent_point(p, i, d):
        """Going west along Van Buren from point i: the last point before the track turns up into Wells."""
        sg = west_step(p, i); j = i
        while 0 <= j + sg < len(p) and float(_unit(p[j + sg] - p[j]) @ -d) > math.cos(math.radians(1.5)): j += sg
        return j, sg
    sg_o = west_step(P_out, i_out)
    dE_o = _unit(P_out[int(np.clip(i_out - sg_o * 6, 0, len(P_out) - 1))] - P_out[i_out])     # the Outer track's straight, pointing east
    sg_i = west_step(P_in, i_in); dE_i = _unit(P_in[int(np.clip(i_in - sg_i * 6, 0, len(P_in) - 1))] - P_in[i_in])
    dE_i = dE_o      # the connector's two tracks run parallel out of the junction (each used to take its own Loop track's heading as the map has it, a fifth of a degree apart: 4.0 m apart at Wells Street, 5.2 m at Market Street)
    t_o, _ = tangent_point(P_out, i_out, dE_o); T_o = P_out[t_o]
    t_i, _ = tangent_point(P_in, i_in, dE_i); T_i = P_in[t_i]
    gauge_gap = abs(float((T_i - T_o) @ np.array([-dE_o[1], dE_o[0]])))                     # the Loop's two tracks apart
    g = gauge_gap
    # The connector's north track leaves the junction at the distance the Loop's two tracks keep along Van Buren Street east of the junction (the median over 45 to
    # 125 m, as tools/build_branches.py lays them straight across it), not the 4.3 m today's map has at this one point (which stays the main line's own spacing, g)
    _nS = np.array([-dE_o[1], dE_o[0]]); _of = [float((p_ - T_o) @ _nS) for p_ in P_in if 45 < float((p_ - T_i) @ dE_o) < 125 and abs(float((p_ - T_o) @ _nS)) < 8]
    if len(_of) >= 3: T_i = T_o + dE_o * float((T_i - T_o) @ dE_o) + _nS * float(np.median(_of))
    # the outbound curve: off the Inner track on Wells, round to the west on the line of the Inner track on Van Buren
    sg_w = 1 if P_in[min(w_in + 1, len(P_in) - 1), 1] > P_in[max(w_in - 1, 0), 1] else -1     # the way south along Wells
    dS_i = _unit(P_in[w_in] - P_in[int(np.clip(w_in - sg_w * 6, 0, len(P_in) - 1))])          # the Inner track's straight on Wells, pointing south
    # where the two straights cross
    A_ = np.column_stack([dS_i, -dE_i]); lam = np.linalg.solve(A_, T_i - P_in[w_in]); C0 = P_in[w_in] + dS_i * lam[0]
    r0 = M['curve_radius']
    cand = [(abs(float((C0 - P_in[j]) @ dS_i) - r0), j) for j in range(len(P_in)) if 10 < float((C0 - P_in[j]) @ dS_i) < 45 and abs(float((P_in[j] - C0) @ np.array([-dS_i[1], dS_i[0]]))) < 0.6]
    if not cand: print('old L: no point on the Inner track on Wells to leave from'); return [], {}
    a_i = min(cand)[1]; A = P_in[a_i]; r_eff = float((C0 - A) @ dS_i)
    tA = _tan(P_in, a_i) * (1.0 if float(_tan(P_in, a_i) @ dS_i) > 0 else -1.0)
    B = C0 - dE_i * r_eff
    # the two tracks west along Van Buren, up Market Street and west along the main line
    xm = proj(M['tower8'][0], M['market_street_lon'])[0]
    zc = proj(M['main_line_lat'], M['tower8'][1])[1]                       # the middle of the four tracks
    xw = proj(M['tower8'][0], M['west_end_lon'])[0]; xt = proj(M['tower8'][0], M['terminal_end_lon'])[0]
    def z_on(P0, d, x): return float(P0[1] + d[1] * (x - P0[0]) / d[0])
    # the main line's own course west of the junction: level to the river bank, then as the atlas has it (a skew over the river,
    # south a little to Canal Street, back north between Clinton and Jefferson Streets), eased
    ml = np.array([proj(la, lo) for la, lo in M['main_line']]); ml = ml[np.argsort(ml[:, 0])]
    gx = np.arange(xw - 60, xm + 60, 2.0); gz = np.interp(gx, np.concatenate([ml[:, 0], [xm - 34, xm + 60]]), np.concatenate([ml[:, 1], [zc, zc]]))
    kz = np.exp(-0.5 * (np.arange(-30, 31) / 10.0) ** 2); kz /= kz.sum(); gz = np.convolve(np.concatenate([np.full(30, gz[0]), gz, np.full(30, gz[-1])]), kz, 'valid')
    xcan = proj(M['tower8'][0], M['canal_lon'])[0]
    def bend(q, extra=0.0):        # a track laid out along the junction's latitude, moved on to the main line's course
        q = q.copy(); west = q[:, 0] < xm - 34; q[west, 1] += np.interp(q[west, 0], gx, gz) - zc
        if extra:                  # (the outer track of each pair stands off at Canal station, for the island platform between)
            w_ = np.clip((45.0 + 40.0 - np.abs(q[:, 0] - xcan)) / 40.0, 0, 1); q[:, 1] += extra * w_ * w_ * (3 - 2 * w_)
        return q
    zS_vb = z_on(T_o, dE_o, xm); zN_vb = z_on(T_i, dE_i, xm)
    zS_m, zN_m = zc + 1.5 * g, zc + 0.5 * g
    R = min(29.0, ((zS_vb + zN_vb) / 2 - (zS_m + zN_m) / 2) / 2 - 0.4)
    trS = _rounded([T_o, (xm - g / 2, zS_vb), (xm - g / 2, zS_m), (xw, zS_m)], [R + g / 2, R - g / 2])
    # (the outbound track too runs straight in to the Loop, to the Inner track: inbound trains come over to it by the crossover west of the junction)
    trN = _rounded([T_i, (xm + g / 2, zN_vb), (xm + g / 2, zN_m), (xw, zN_m)], [R - g / 2, R + g / 2])
    qS = bend(_resample(trS, PITCH), 3.4); qS[0] = T_o; qN = bend(_resample(trN, PITCH)); qN[0] = T_i
    b_n = int(np.linalg.norm(qN - B, axis=1).argmin()); B = qN[b_n]                        # the curve off Wells comes in at a point of that track
    curve = _hermite(A, tA, B, _unit(qN[b_n + 1] - qN[b_n]), max(8, int(r_eff * 1.6)))
    stubs = [np.array([(xt, zc - 0.5 * g), (xw, zc - 0.5 * g)]), np.array([(xt, zc - 1.5 * g), (xw, zc - 1.5 * g)])]
    # the crossover west of the junction, from the inbound track to the outbound: inbound trains reach the Inner track by it
    # (this one, and the outbound curve above, are taken out again by tools/tower8.py, which lays the junction as the track map book of about 1950 has it)
    a0, a1 = M['crossover_west_of_curve']
    xo_a = int(np.linalg.norm(qS - (B - dE_o * a1 + (T_o - T_i)), axis=1).argmin()); xo_b = int(np.linalg.norm(qN - (B - dE_i * a0), axis=1).argmin())
    xo = np.array([qS[xo_a], qN[xo_b]])
    # heights: the structure follows the level of the street; over the river the banks' level carried across
    yT = float(runs[ri_out][1][t_o]); yA = float(runs[ri_in][1][a_i])
    xs = np.arange(xw - 20, xt + 20, PITCH); cl = bend(np.column_stack([xs, np.full(len(xs), zc)]))
    gc = ground(cl); lon = np.array([unproj(p)[1] for p in cl]); wet = (lon > M['river_lon'][0]) & (lon < M['river_lon'][1])
    ok = ~np.isnan(gc) & ~wet; gc = np.interp(xs, xs[ok], gc[ok])
    prof = smooth(roll(roll(gc, 10, 25), 40, 50) + 6.4 - 0.55, 4.0)
    def f_main(x): return np.interp(x, xs, prof)
    out = []
    def run_of(p, y, joined, far_end):
        lonp = np.array([unproj(q)[1] for q in p])
        flags = np.ones(len(p), int) + 512 * ((lonp > M['river_lon'][0] - 0.00012) & (lonp < M['river_lon'][1] + 0.00012))
        out.append([p, y, flags, np.zeros(len(p)), joined, [2, 2], [0.0 if not far_end[0] else 9999.0, 0.0 if not far_end[1] else 9999.0]])
    # The connector leaves the Loop at the Loop's own level: the route's southbound line there (the map's tracks beside
    # that line are brought to its level later, tools/build_branches.py; by the elevation data they stand some 0.7 m
    # lower here, and the connector, begun at that, came up to the junction on a short grade inside it).
    import re as _re
    _am = _re.search(r'static const float alt\[\] = \{(.*?)\};', open(os.path.join(env['ROOT'], 'src/gen/route_howard_dempster.cpp')).read(), _re.S)
    yL0 = yL1 = None
    if _am:
        _al = np.array([float(x_) for x_ in _re.findall(r'-?[\d.]+', _am.group(1))]).reshape(-1, 3)
        yL0 = float(_al[np.linalg.norm(_al[:, [0, 2]] - T_o, axis=1).argmin(), 1]); yL1 = float(_al[np.linalg.norm(_al[:, [0, 2]] - T_i, axis=1).argmin(), 1])
    ys = []
    for q, y0 in ((qS, yT if yL0 is None else yL0), (qN, float(runs[ri_in][1][t_i]) if yL1 is None else yL1)):
        d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
        on_main = (q[:, 0] < xm - R - 2); i_m = int(np.argmax(on_main)) if on_main.any() else len(q) - 1
        y = np.where(on_main, f_main(q[:, 0]), y0 + (float(f_main(q[i_m, 0])) - y0) * np.clip(d / max(d[i_m], 1e-6), 0, 1))
        run_of(q, y, [True, False], [False, True]); ys.append(y)
    qc = _resample(curve, PITCH); qc[0] = A; qc[-1] = B
    out.append([qc, np.linspace(yA, float(ys[1][b_n]), len(qc)), np.ones(len(qc), int), np.zeros(len(qc)), [True, True], [2, 2], [0.0, 0.0]])
    for p, ex in zip(stubs, (0.0, -3.4)):
        q = bend(_resample(p, PITCH), ex); run_of(q, f_main(q[:, 0]), [False, False], [False, True])
    qx = _resample(xo, PITCH); qx[0] = xo[0]; qx[-1] = xo[1]
    yx = np.linspace(float(ys[0][xo_a]), float(ys[1][xo_b]), len(qx))
    out.append([qx, yx, np.ones(len(qx), int), np.zeros(len(qx)), [True, True], [5, 5], [0.0, 0.0]])
    # The terminal's tracks are joined to the Loop's pair by a crossover west of the river, and two more stub tracks leave the
    # north one east of Market Street, one after the other (the terminal had four)
    sA, sB = out[-3][0], out[-2][0]                                        # the two stub tracks: 0.5 and 1.5 track spacings north of the middle
    xc0, xc1 = proj(M['tower8'][0], -87.63880)[0], proj(M['tower8'][0], -87.63940)[0]
    ia = int(np.abs(qN[:, 0] - xc0).argmin()); ib = int(np.abs(sA[:, 0] - xc1).argmin())
    qt = _resample(np.array([qN[ia], sA[ib]]), PITCH); qt[0] = qN[ia]; qt[-1] = sA[ib]
    out.append([qt, f_main(qt[:, 0]), np.ones(len(qt), int), np.zeros(len(qt)), [True, True], [5, 5], [0.0, 0.0]])
    parent = sB
    for n_, x_sw in ((2.5, xm + 25.0), (3.5, xm + 80.0)):
        iv = int(np.abs(parent[:, 0] - x_sw).argmin()); xs_ = np.arange(parent[iv, 0] + 40.0, xt, PITCH)
        q3 = np.vstack([parent[iv:iv + 1], np.column_stack([xs_, np.full(len(xs_), zc - n_ * g)]), [[xt, zc - n_ * g]]])
        out.append([q3, f_main(q3[:, 0]), np.ones(len(q3), int), np.zeros(len(q3)), [True, False], [2, 3], [0.0, 0.0]]); parent = q3      # (ends as a terminal track does, at a bumping post: not a stray stub)
    # Stations: Franklin and Van Buren (a side platform outside each track, west of the crossover), Canal (an island platform
    # in each pair of tracks), and the terminal (a platform along each outer track and a concourse across the ends)
    xf = proj(M['tower8'][0], M['franklin_lon'])[0]; iS = int(np.abs(qS[:60, 0] - xf).argmin()); iN = int(np.abs(qN[:60, 0] - xf).argmin())
    Wd = np.array([-1.0, 0.0]); So = np.array([0.0, 1.0])
    for p_, o_, y_ in ((qS[iS], So, ys[0][iS]), (qN[iN], -So, ys[1][iN])):
        c_ = p_ + o_ * (1.55 + 1.6); _plat(c_ - Wd * 35, c_ + Wd * 35, y_, 1.6, o_, stair=True)
    STATS.append(['Franklin and Van Buren'] + list(unproj((qS[iS] + qN[iN]) / 2)))
    for ta, tb in ((qN, qS), (sA, sB)):
        ia_ = int(np.abs(ta[:, 0] - xcan).argmin()); ib_ = int(np.abs(tb[:, 0] - xcan).argmin()); c_ = (ta[ia_] + tb[ib_]) / 2
        t_ = _unit(ta[min(ia_ + 3, len(ta) - 1)] - ta[max(ia_ - 3, 0)]); hw_ = float(np.linalg.norm(ta[ia_] - tb[ib_])) / 2 - 1.55
        _plat(c_ - t_ * 35, c_ + t_ * 35, float(f_main(c_[0])), hw_, None, stair=False)
    STATS.append(['Canal'] + list(unproj((qN[int(np.abs(qN[:, 0] - xcan).argmin())] + qS[int(np.abs(qS[:, 0] - xcan).argmin())]) / 2)))
    yt = float(f_main(xt)); zn = zc - 3.5 * g - 3.15; zs = zc - 0.5 * g + 3.15
    _plat((xt - 95, zn), (xt, zn), yt, 1.6, -So); _plat((xt - 95, zs), (xt, zs), yt, 1.6, So)
    _plat((xt + 3.4, zn - 1.6), (xt + 3.4, zs + 1.6), yt, 3.0, np.array([1.0, 0.0]), canopy=False, stair=True)
    info = {'inbound_west': list(unproj(qS[-5])), 'outbound_west': list(unproj(qN[-5])),
            'inner_east_of_crossover': list(unproj(T_i + dE_i * 20)), 'centre': [M['main_line_lat'], M['west_end_lon'], M['terminal_end_lon']]}
    print('old L, Metropolitan: Loop tracks %.2f m apart; outbound curve of %.1f m radius off Wells; S-bend of %.1f m radius at Market Street; %d runs, %.0f m of track'
          % (g, r_eff, R, len(out), sum(len(r[0]) for r in out) * PITCH))
    return out, info

def congress(C, env):
    """The Congress stub: straight on up the alley from where the route's two tracks turn east for Wabash, off the southbound (west) track."""
    line, tracks, tan, right, rail_y, STEP, PITCH, unproj = env['line'], env['tracks'], env['tan'], env['right'], env['rail_y'], env['STEP'], env['PITCH'], env['unproj']
    lat = np.array([unproj(p)[0] for p in line[:4000]])
    k = int(np.argmax(lat > C['leaves_at_lat'])); p0 = line[k] + right[k] * tracks[k, 3]; d = tan[k]
    L = (C['end_lat'] - C['leaves_at_lat']) * 111132.0
    n = int(L / PITCH) + 1; pts = p0[None, :] + d[None, :] * (np.arange(n) * PITCH)[:, None]
    # level with the route's rails where it leaves them, and level from there on
    y = np.full(n, float(rail_y[k]))
    print('old L, Congress stub: off the southbound track at s = %.0f, %.0f m to the bumpers' % (k * STEP, (n - 1) * PITCH))
    # a northbound train for the stub crossed to the southbound track just south of the switch
    k1, k2 = k - int(75 / STEP), k - int(30 / STEP)
    xo = _resample(np.array([line[k1], line[k2] + right[k2] * tracks[k2, 3]]), PITCH); xo[0] = line[k1]; xo[-1] = line[k2] + right[k2] * tracks[k2, 3]
    xrun = [xo, np.linspace(float(rail_y[k1]), float(rail_y[k2]), len(xo)), np.ones(len(xo), int), np.ones(len(xo)), [True, True], [5, 5], [0.0, 0.0]]
    _plat(pts[-9] + right[k] * 3.15, pts[-1] + right[k] * 3.15, y[0], 1.6, right[k], stair=True)        # the platform: on the east half of the structure
    return [[pts, y, np.ones(n, int), np.ones(n), [True, False], [2, 2], [0.0, 0.0]], xrun], {'leaves_s': k * STEP, 'end': list(unproj(pts[-1]))}

def north_water(N, env):
    """The North Water Street stub: a double-track turnout to the east off the main line on Wells Street, just north of the
    river and south of the Merchandise Mart platforms, and two tracks over North Water Street (Carroll Avenue) to short of Clark."""
    line, tracks, tan, right, rail_y, STEP, PITCH, proj, unproj = (env[k] for k in ('line', 'tracks', 'tan', 'right', 'rail_y', 'STEP', 'PITCH', 'proj', 'unproj'))
    E = np.array([1.0, 0.0]); zc = proj(N['lat'], -87.634)[1]; xe = proj(N['lat'], N['end_lon'])[0]; g = N['tracks_apart']
    k0 = int(10300 / STEP); k1 = int(10900 / STEP); out = []; where = []
    # the northbound (east) track turns in to the south track of the stub, the southbound (west) track to the north one, across the northbound
    for col, zt, r_want in ((None, zc + g / 2, N['radius']), (3, zc - g / 2, N['radius'] + g)):
        best = None
        for k in range(k0, k1):
            p = line[k] + right[k] * (0.0 if col is None else tracks[k, col]); d = tan[k]
            if abs(d[1]) < 0.5: continue
            t = (zt - p[1]) / d[1]
            if t <= 0: continue
            th = math.acos(max(-1.0, min(1.0, float(d @ E)))); r = t / math.tan(th / 2)
            if best is None or abs(r - r_want) < best[0]: best = (abs(r - r_want), k, p, p + d * t, r)
        _, k, p, corner, r = best
        q = _resample(_rounded([p, corner, (xe, zt)], [r]), PITCH); q[0] = p
        out.append([q, np.full(len(q), float(rail_y[k])), np.ones(len(q), int), np.ones(len(q)), [True, False], [2, 2], [0.0, 0.0]]); where.append((k * STEP, r))
    xa = out[0][0][0, 0] + 75.0; i0_ = int(np.abs(out[0][0][:, 0] - xa).argmin()); i1_ = int(np.abs(out[1][0][:, 0] - (xa + 45.0)).argmin())
    xo = _resample(np.array([out[0][0][i0_], out[1][0][i1_]]), PITCH); xo[0] = out[0][0][i0_]; xo[-1] = out[1][0][i1_]
    out.append([xo, np.full(len(xo), float(out[0][1][0])), np.ones(len(xo), int), np.ones(len(xo)), [True, True], [5, 5], [0.0, 0.0]])
    for tr_, o_ in ((out[0][0], 1.0), (out[1][0], -1.0)):           # a side platform outside each track, to the end of track
        _plat((xe - 85, tr_[-1, 1] + o_ * 3.15), (xe, tr_[-1, 1] + o_ * 3.15), float(out[0][1][0]), 1.6, np.array([0.0, o_]), stair=o_ > 0)
    print('old L, North Water stub: off the northbound track at s = %.0f (%.1f m radius) and the southbound at s = %.0f (%.1f m); two tracks, %.0f m each'
          % (where[0][0], where[0][1], where[1][0], where[1][1], len(out[0][0]) * PITCH))
    return out, {'leaves_s': where[0][0], 'end': list(unproj(out[0][0][-1]))}

def shuttle_branch(B, env, name):
    """A branch worked as a shuttle from a pocket track beside the main line at Indiana Avenue: the pocket track runs beside
    ours to where our tracks turn away, and on along the branch as its north track; the south track leaves it beyond."""
    line, tracks, tan, right, rail_y, STEP, PITCH, proj, unproj, ground = (env[k] for k in ('line', 'tracks', 'tan', 'right', 'rail_y', 'STEP', 'PITCH', 'proj', 'unproj', 'ground'))
    from scipy.spatial import cKDTree
    n4 = int(4500 / STEP); lon = np.array([unproj(p)[1] for p in line[:n4]]); lat = np.array([unproj(p)[0] for p in line[:n4]])
    on40 = (lat > 41.8215) & (lat < 41.8221)                                     # along 40th Street
    k = int(np.argmin(np.where(on40, np.abs(lon - B['pocket_lon']), 1e9)))
    off = 3.9 if B['pocket_side'].startswith('north') else float(tracks[k, 3]) - 3.9
    P0 = line[k] + right[k] * off
    verts = [P0] + [np.array(proj(la, lo)) + np.array([0.0, -1.95]) for la, lo in B['centre']]      # the north track: 1.95 m north of the middle of the two
    A = _resample(_rounded(verts, [120.0] * (len(verts) - 2)), PITCH); A[0] = P0
    d, _ = cKDTree(line).query(A); far = np.nonzero(d > 1480)[0]
    if len(far): A = A[:far[0]]
    level = float(rail_y[k]); g = ground(A); g = np.where(np.isnan(g), level - 6.0, g)
    def run(q, gq, joined, edist):
        steel = ((level - gq) > 2.5).astype(int)
        if 'embankment' in B:
            # The Kenwood's embankment: earth between concrete walls (1024 + 2048) from Prairie Avenue to Lake Park Avenue, a
            # girder span (1 + 512) at each street; steel structure west and east of it
            lo_ = np.array([unproj(p_)[1] for p_ in q]); e0_, e1_ = B['embankment']; onb = np.zeros(len(q), bool)
            for b0_, b1_ in B['bridges']: onb |= (lo_ > b0_ - 0.00005) & (lo_ < b1_ + 0.00005)
            inside = (lo_ > e0_) & (lo_ < e1_)
            steel = np.where(inside & ~onb, 1024 + 2048, np.where(inside, 1 + 512, 1))
        return [q, np.full(len(q), level), steel, np.ones(len(q)), joined, [2, 2], edist]
    out = [run(A, g, [False, False], [0.0, 9999.0])]
    i0 = int(110 / PITCH); i1 = i0 + 5
    t = np.gradient(A, axis=0); t /= np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]
    nrm = np.stack([-t[:, 1], t[:, 0]], 1); nrm *= np.sign(nrm[:, 1:2] + 1e-12)      # towards the south
    # the south track stands 3.9 m off; about a station with an island platform, 7.3 m
    arc = np.arange(len(A)) * PITCH; spread = np.zeros(len(A)); st_idx = []
    for nm_, la_, lo_ in B.get('stations', []):
        j_ = int(np.linalg.norm(A - np.array(proj(la_, lo_)), axis=1).argmin())
        if j_ < i1 + 12 or j_ > len(A) - 8: continue
        st_idx.append((nm_, j_))
        if B.get('platforms') == 'island':
            w_ = np.clip((30.0 + 35.0 - np.abs(arc - arc[j_])) / 35.0, 0, 1); spread = np.maximum(spread, w_ * w_ * (3 - 2 * w_))
    Bq = np.vstack([A[i0:i0 + 1], A[i1:] + nrm[i1:] * (3.9 + 3.4 * spread[i1:])[:, None]])
    for nm_, j_ in st_idx:
        pa_, pb_ = A[j_], Bq[j_ - i1 + 1]; t_ = t[j_]
        if B.get('platforms') == 'island': _plat((pa_ + pb_) / 2 - t_ * 30, (pa_ + pb_) / 2 + t_ * 30, level, float(np.linalg.norm(pa_ - pb_)) / 2 - 1.55, None, posts=False)
        else:
            for p_, o_ in ((pa_, -nrm[j_]), (pb_, nrm[j_])): c_ = p_ + o_ * 3.15; _plat(c_ - t_ * 28, c_ + t_ * 28, level, 1.6, o_, stair=True)
        STATS.append([nm_] + list(unproj((pa_ + pb_) / 2)))
    out.append(run(Bq, np.concatenate([g[i0:i0 + 1], g[i1:]]), [True, False], [0.0, 9999.0]))
    # the pocket track is joined to the main-line track beside it by a crossover beyond the pocket (a train's length of pocket is left clear)
    sg = -1 if B['towards'] == 'east' else 1
    kb = k + sg * int(round((6 * PITCH + 42.0) / STEP)); pb = line[kb] + right[kb] * (0.0 if B['pocket_side'].startswith('north') else float(tracks[kb, 3]))
    xo = _resample(np.array([A[6], pb]), PITCH); xo[0] = A[6]; xo[-1] = pb
    out.append([xo, np.full(len(xo), level), np.ones(len(xo), int), np.ones(len(xo)), [True, True], [5, 5], [0.0, 0.0]])
    # Indiana Avenue's platform on this side: beside the main-line track, and round the far side of the pocket track at its end
    north = B['pocket_side'].startswith('north'); side = 1.0 if north else -1.0
    def onroute(s_, lat_): kk_ = int(round(s_ / STEP)); return line[kk_] + right[kk_] * ((0.0 if north else float(tracks[kk_, 3])) + side * lat_)
    _plat(onroute(k * STEP - sg * 80, 3.45), onroute(k * STEP - sg * 8, 3.45), level, 1.9, right[k] * side, stair=True)
    _plat(onroute(k * STEP - sg * 12, 7.05), onroute(k * STEP + sg * 50, 7.05), level, 1.6, right[k] * side, canopy=False)
    print('old L, %s: pocket beside the main line at s = %.0f, %.0f m of double track to the edge of the model, %d%% on steel' % (name, k * STEP, len(A) * PITCH, 100 * (out[0][2] & 1).mean()))
    east = B['towards'] == 'east'
    return out, {'pocket': list(unproj(A[0])), 'north_far': list(unproj(A[-6])), 'south_far': list(unproj(Bq[-6])), 'towards': B['towards']}

def extra_tracks(D, env):
    """Tracks of our own line that today's map no longer has: the outer (local) pair from Chicago Avenue to Armitage, and the
    South Side's centre track. Each lies beside ours at a set distance and comes in to one of our tracks at each end."""
    line, tracks, right, rail_y, STEP, PITCH, unproj, meta = (env[k] for k in ('line', 'tracks', 'right', 'rail_y', 'STEP', 'PITCH', 'unproj', 'meta'))
    out = []; info = {}
    def beside(k0, k1, lat_fn, ease, both=True):
        ks = np.arange(k0, k1 + 1); d = (np.minimum(ks - k0, k1 - ks) if both else (ks - k0)) * STEP
        w = np.clip(d / ease, 0, 1); w = w * w * (3 - 2 * w)
        p = line[ks] + right[ks] * np.array([lat_fn(k, w_) for k, w_ in zip(ks, w)])[:, None]
        q = _resample(p, PITCH); q[0] = p[0]; q[-1] = p[-1]
        kk = np.clip(k0 + np.round(np.linspace(0, k1 - k0, len(q))).astype(int), 0, len(line) - 1)
        out.append([q, rail_y[kk].astype(float), np.ones(len(q), int), np.ones(len(q)), [True, True], [2, 2], [0.0, 0.0]])
    # the outer pair: track 4 outside ours, track 1 outside the southbound
    O = D['outer_pair']; chi = dict((n_, s_) for n_, s_ in meta['l_stations'])[O['from_station']] + O['after_station_m']
    has_mid = tracks[:, 0] < 900; portal = int(np.argmax(has_mid)); k0, k1 = int(chi / STEP), portal - 4; sp = O['spacing']
    if portal > k0 + 40:        # (only where the route itself has two tracks there: since 0.1.92 it has four, its own, from Chicago Avenue, and this is not used)
        beside(k0, k1, lambda k, w: sp * w, 60.0); out[-1][2] = out[-1][2] + 512          # (flag 512: on the one structure with ours, whose bents are widened to carry them: src/world.cpp, outer_w)
        beside(k0, k1, lambda k, w: float(tracks[k, 3]) - sp * w, 60.0); out[-1][2] = out[-1][2] + 512
        info['outer'] = [k0 * STEP + 60.0, k1 * STEP - 60.0, sp]
    else: info['outer'] = [0.0, 0.0, 0.0]
    # the South Side's centre track, midway between ours and the southbound
    lat = np.array([unproj(p)[0] for p in line[:int(9000 / STEP)]]); n_c = 0
    csp = D['incline']['spacing']
    for r in D['centre_track']['runs']:
        a = int(np.argmax(lat > r['from_lat'])); thru = r.get('to') == 'incline'
        if thru: b = int(np.argmax(lat > D['incline']['top_lat']))      # (it runs on as the incline's northbound track: tools/old_l.py, subway_incline)
        elif 'to_lat' in r: b = int(np.argmax(lat > r['to_lat']))
        else:
            wide = np.nonzero(tracks[a + 20:len(lat), 3] > -7.0)[0]; b = a + 20 + int(wide[0]) - int(r['to_s_before_narrowing_m'] / STEP)
        beside(a, b, lambda k, w: -csp * w, 45.0, not thru); n_c += (b - a) * STEP
        if not thru:
            # Roosevelt Road's centre track, where North Shore trains were turned: south of the platforms a switch to it from
            # the southbound track and one from it to our northbound track (ASSUMED: their places; the notes say only that
            # trains were turned and held on this track)
            xb = dict((n_, s_) for n_, s_ in meta['l_stations'])['Roosevelt'] - 75.0; xa = xb - 50.0
            ks = np.arange(int(xa / STEP), int(xb / STEP) + 1); u = (ks * STEP - xa) / (xb - xa); u = u * u * (3 - 2 * u)
            for tgt in (np.zeros(len(ks)), tracks[ks, 3].astype(float)):
                p = line[ks] + right[ks] * (-csp + (tgt + csp) * u)[:, None]; q = _resample(p, PITCH); q[0] = p[0]; q[-1] = p[-1]
                kk = np.clip(ks[0] + np.round(np.linspace(0, len(ks) - 1, len(q))).astype(int), 0, len(line) - 1)
                out.append([q, rail_y[kk].astype(float), np.ones(len(q), int) + 512, np.ones(len(q)), [True, True], [5, 5], [0.0, 0.0]])
            info['pocket'] = [float(ks[0] * STEP), float(ks[-1] * STEP), -csp, a * STEP + 45.0, b * STEP - 45.0]
        out[-1][2] = out[-1][2] + 512                      # between our two tracks on their structure: no bents of its own
    print('our own line: outer pair from s = %.0f to %.0f; centre track, %.0f m in %d lengths' % (k0 * STEP, k1 * STEP, n_c, len(D['centre_track']['runs'])))
    return out, info

def subway_incline(D, env):
    """The State Street subway's south incline (1943). From the junction at 17th Street its two tracks run down between the
    'L' tracks, the east one straight on from the centre track (and reached from our northbound track by a switch), the west
    one straight on from the southbound track; steel structure to the ground, an open cut from there, a curve west under the
    southbound 'L' track to the portal at 13th Street, and on under State Street out of sight (flag 8192: not drawn)."""
    line, tracks, tan, right, rail_y, STEP, PITCH, unproj, ground = (env[k] for k in ('line', 'tracks', 'tan', 'right', 'rail_y', 'STEP', 'PITCH', 'unproj', 'ground'))
    from scipy.spatial import cKDTree
    I = D['incline']; n9 = int(9000 / STEP); lat = np.array([unproj(p)[0] for p in line[:n9]]); leg = lat > 41.83
    def s_at(la): return float(np.argmin(np.where(leg, np.abs(lat - la), 1e9))) * STEP
    def pt(s, off):
        f = s / STEP; k = int(f); u = f - k
        return line[k] + (line[k + 1] - line[k]) * u + (right[k] + (right[k + 1] - right[k]) * u) * off
    sp = I['spacing']; c = -1.5 * sp
    s_sb, s_top, s_g, s_cv, s_st, s_end = (s_at(I[k]) for k in ('southbound_begins_lat', 'top_lat', 'grade_change_lat', 'curve_lat', 'under_state_lat', 'end_lat'))
    s_t0, s_t1 = s_at(I['turnout_lats'][0]), s_at(I['turnout_lats'][1])
    C = _resample(_rounded([pt(s_top, c), pt(s_cv, c), pt(s_st, I['under_state_off']), pt(s_end, I['under_state_off'])], [I['curve_radius']] * 2), 1.0)
    t = np.gradient(C, axis=0); t /= np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]; nr = np.stack([-t[:, 1], t[:, 0]], 1)
    arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))])
    ip = int(np.argmax(np.array([unproj(p)[0] for p in C]) > I['portal_lat']))
    tree = cKDTree(line[:n9])
    def drop(d):
        g1, g2, ve, d1 = I['grade_1'], I['grade_2'], 30.0, s_g - s_top
        a = np.where(d < ve, g1 * np.maximum(d, 0) ** 2 / (2 * ve), g1 * (d - ve / 2))
        return np.where(d > d1, g1 * (d1 - ve / 2) + g2 * (d - d1), a)
    def track(side, lead):
        p = C + nr * (side * sp / 2); d = arc.copy()
        if len(lead): p = np.vstack([lead, p]); d = np.concatenate([np.full(len(lead), 0.0), arc])
        cum = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
        q = _resample(p, PITCH); q[0] = p[0]; dq = np.interp(np.linspace(0, cum[-1], len(q)), cum, d)
        _, kk = tree.query(q); y = rail_y[kk].astype(float) - drop(dq)
        g = ground(q); g = np.where(np.isnan(g), rail_y[kk] - 6.2, g)
        fl = np.where(y - g > 0.9, 1, 4096); fl = np.where(dq > arc[ip], 4096 + 8192, fl)
        low = np.nonzero(fl != 1)[0]
        if len(low): fl[low[0]:] = np.where(fl[low[0]:] == 1, 4096, fl[low[0]:])          # once down, down
        # where no street can pass: under the incline once it is too low to drive under, across it on the ground, and about its cut
        for p_, h_, f_ in zip(q, y - g, fl):
            if not (f_ & 8192) and h_ < 4.9: NOST.append([float(p_[0]), float(p_[1]), 4.5 if h_ > -0.3 else 15.0])
        return q, y, fl.astype(int)
    NOST = []
    qe, ye, fe = track(+1, np.zeros((0, 2)))
    lead = np.array([pt(s_, -2 * sp) for s_ in np.arange(s_sb, s_top - 0.5, 2.5)])
    qw, yw, fw = track(-1, lead)
    out = [[qe, ye, fe, np.ones(len(qe)), [False, False], [2, 2], [0.0, 9999.0]], [qw, yw, fw, np.ones(len(qw)), [True, False], [2, 2], [0.0, 9999.0]]]
    # our northbound track's switch to the incline: over to the centre track's line south of the top
    ss = np.arange(s_t0, s_t1 + 0.1, 2.5); u = (ss - s_t0) / (s_t1 - s_t0); u = u * u * (3 - 2 * u)
    xo = _resample(np.array([pt(s_, -sp * u_) for s_, u_ in zip(ss, u)]), PITCH); xo[0] = pt(s_t0, 0.0); xo[-1] = pt(s_t1, -sp)
    _, kx = tree.query(xo)
    out.append([xo, rail_y[kx].astype(float), np.ones(len(xo), int) + 512, np.ones(len(xo)), [True, True], [5, 5], [0.0, 0.0]])
    kp = int(tree.query(C[ip])[1]); yp = float(rail_y[kp] - drop(arc[ip])); gp = ground(C[ip:ip + 1])[0]
    print('subway incline: top at s = %.0f, on the ground %.0f m on, portal %.0f m on at s = %.0f, %.0f m left of ours, rails %.1f m below the street; %.0f m of tunnel beyond' % (
        s_top, float(np.argmax(fe != 1) * PITCH), arc[ip], kp * STEP, -float((C[ip] - line[kp]) @ right[kp]), (gp if not np.isnan(gp) else rail_y[kp] - 6.2) - yp, arc[-1] - arc[ip]))
    info = {'portal': [float(C[ip, 0]), float(C[ip, 1]), yp, float(t[ip, 0]), float(t[ip, 1]), sp / 2], 'split': [s_top - 20.0, s_cv + 45.0],
            'north_far': list(unproj(qe[-5])), 'south_far': list(unproj(qw[-5])), 'far_heading': float(math.degrees(math.atan2(t[-5, 0], -t[-5, 1]))), 'no_street': NOST}
    # the South Side's stations of 1950: a platform outside each outer track
    SS = D['south_side']; hl = SS['platform_half_length']; both = (lat > 41.8225) | (lat < 41.8212)
    for nm, la in SS['stations']:
        k = int(np.argmin(np.where(both, np.abs(lat - la), 1e9))); sbl = float(tracks[k, 3]); y = float(rail_y[k])
        for off, away in ((3.15, right[k]), (sbl - 3.15, -right[k])):
            cc = line[k] + right[k] * off; _plat(cc - tan[k] * hl, cc + tan[k] * hl, y, 1.6, away, stair=True)
        STATS.append([nm] + list(unproj(line[k] + right[k] * (sbl / 2))))
    lon = np.array([unproj(p)[1] for p in line[:n9]]); on40 = (lat > 41.8215) & (lat < 41.8221)
    k = int(np.argmin(np.where(on40, np.abs(lon - D['kenwood']['pocket_lon']), 1e9))) + int(38 / STEP)
    STATS.append(['Indiana'] + list(unproj(line[k] + right[k] * (float(tracks[k, 3]) / 2))))
    return out, info

def add(runs, env):
    del PLATS[:]; del STATS[:]
    D = json.load(open(os.path.join(env['ROOT'], 'data/old_l_1950.json')))
    new, info = metropolitan(runs, D['metropolitan'], env)
    new2, info2 = congress(D['congress'], env)
    new3, info3 = north_water(D['north_water'], env)
    new4, info4 = shuttle_branch(D['kenwood'], env, 'Kenwood'); new5, info5 = shuttle_branch(D['stock_yards'], env, 'Stock Yards')
    new6, info6 = extra_tracks(D, env)
    new7, info7 = subway_incline(D, env)
    json.dump({'metropolitan': info, 'congress': info2, 'north_water': info3, 'kenwood': info4, 'stock_yards': info5, 'platforms': PLATS, 'stations': STATS, 'own': info6, 'incline': info7}, open(os.path.join(env.get('LDIR') or os.path.join(env['ROOT'], 'build'), 'old_l.json'), 'w'), indent=1)
    return new + new2 + new3 + new4 + new5 + new6 + new7
