"""The North Shore Line's other lines inside the model (data/nsl_branches_1950.json): the Shore Line Route from where it
comes into the strip south of Lake Bluff to North Chicago Junction, the East Line on from there to Tenth Street, and the
Libertyville-Mundelein branch with its two connections. tools/build_branches.py calls add() and draws what it returns as
it draws any other track; flag 16384 gives a track the North Shore's overhead wire and poles.

Each line is two tracks laid either side of its centre line. Where a line meets ours, or another of these, each of its
tracks is brought over onto the track that runs the same way (right-hand running), so a junction is a turnout on each
track and one crossing, as a double-track junction is."""
import json, math, os
import numpy as np
from scipy.spatial import cKDTree

WIRED = 16384; POLE_LEFT = 32768          # a track with the North Shore's overhead; its poles stand on its left (else its right)
CATENARY = 131072                         # (0.2.35) its overhead the Skokie Valley's compound catenary on steel bridges, not poles
_S = {}

def _smoothstep(u): u = np.clip(u, 0, 1); return u * u * (3 - 2 * u)
def _resample(p, pitch):
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    keep = np.concatenate([[True], np.diff(s) > 1e-6]); p = p[keep]; s = s[keep]
    n = max(2, int(round(s[-1] / pitch)) + 1); t = np.linspace(0, s[-1], n)
    return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1)
def _smooth_line(p, metres, pitch):
    """a polyline resampled and eased (a bike path wanders about the roadbed it lies on): ends held"""
    q = _resample(np.asarray(p, float), 2.0); n = max(1, int(metres / 2.0))
    if n > 1 and len(q) > 2 * n + 2:
        k = np.hanning(2 * n + 1); k /= k.sum()
        pad = np.vstack([q[0] + (q[0] - q[n:0:-1]), q, q[-1] + (q[-1] - q[-2:-n - 2:-1])])
        q2 = np.stack([np.convolve(pad[:, c], k, mode='valid') for c in (0, 1)], axis=1)
        w = _smoothstep(np.minimum(np.arange(len(q)), np.arange(len(q))[::-1]) * 2.0 / max(metres, 1.0))[:, None]
        q = q * (1 - w) + q2 * w
    return _resample(q, pitch)
def _normals(p):
    t = np.gradient(p, axis=0); t /= np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]
    return t, np.stack([-t[:, 1], t[:, 0]], 1)          # tangent, and the normal to its right (x east, z south)

class _Ref:
    """a line to measure along and across: ours, or the centre of another of these lines"""
    def __init__(self, pts):
        self.p = _resample(np.asarray(pts, float), 1.0); self.t, self.r = _normals(self.p); self.tree = cKDTree(self.p)
    def locate(self, q):
        d, k = self.tree.query(q); v = q - self.p[k]
        return k.astype(float) + (v * self.t[k]).sum(1), (v * self.r[k]).sum(1)      # metres along, metres to the right
    def at(self, a, lat):
        a = np.clip(a, 0, len(self.p) - 1.001); i = a.astype(int); u = (a - i)[:, None]
        p = self.p[i] * (1 - u) + self.p[i + 1] * u; r = self.r[i] * (1 - u) + self.r[i + 1] * u
        return p + r * np.asarray(lat)[:, None]

def _join(track, ref, lat_to, a_free, a_on):
    """Bring a track over onto the line `lat_to` metres right of ref: untouched where it is a_free metres along ref, on that
    line from a_on, and cut off there. Returns the track (ordered away from the junction ... no: as it came, cut) and
    which of its ends is the joined one."""
    a, lat = ref.locate(track)
    w = _smoothstep((a - a_free) / (a_on - a_free))
    q = ref.at(a, lat * (1 - w) + lat_to * w)
    q = np.where((w > 0)[:, None], q, track)
    on = np.nonzero(w >= 0.9999)[0]
    if not len(on): return q, None
    # keep the part not yet on the other track, and its first point on it
    if on[0] == 0 or (len(on) and on[-1] == len(q) - 1 and on[0] != 0 and False): pass
    if w[0] > w[-1]: i = on[-1]; return q[i:], 0            # the track starts at the junction
    i = on[0]; return q[:i + 1], -1                          # it ends at it

def add(runs, env):
    ROOT, proj, ground, smooth, PITCH, line, tracks, rail_y, STEP = (env[k] for k in ('ROOT', 'proj', 'ground', 'smooth', 'PITCH', 'line', 'tracks', 'rail_y', 'STEP'))
    D = json.load(open(os.path.join(ROOT, 'data/nsl_branches_1950.json')))
    G = D['spacing']; ours = _Ref(line); ltree = cKDTree(line); J = D['joins']
    sb = float(np.median(tracks[int(60000 / STEP):int(70000 / STEP), 3]))        # where our southbound track lies (to the left: negative)
    def centre(key):
        L = D['lines'][key]; v = np.vstack([np.array([proj(la, lo) for la, lo in part]) for part in L['parts']])
        c = _smooth_line(v, L.get('smooth_m', 30), PITCH)
        d, _ = ltree.query(c); inside = d < 1480
        return c[int(np.argmax(inside)):len(c) - int(np.argmax(inside[::-1]))]
    def pair(c): t, r = _normals(c); return {'with': c + r * G / 2, 'against': c - r * G / 2}      # right-hand running along the centre's own direction
    T = {}; joined = {}
    # ---- the through line: Shore Line, the merged length at North Chicago Junction, East Line ----
    c = centre('through'); a, _ = ours.locate(c)
    end = np.array(proj(*J['tenth_street_end'])); c = c[:int(np.linalg.norm(c - end, axis=1).argmin()) + 1]
    nc = dict(J['north_chicago']); thr = pair(c); leaves = {}
    # Where the junction is. The East Line is the straight way on (the main line of 1899): it is our line that swings away
    # to the north-west, sharply, and as drawn it begins to a little south of where the map has the two part. So the East
    # Line's tracks leave ours where ours still point the way the East Line runs (found within nc['search']); the Shore
    # Line's come onto ours just short of that, having passed under the Chicago & North Western on the way across.
    def leave_at(m_, am_, near_, s_, lat_to):                                              # leaving our track at s_: the mapped point `ahead` metres on, the way to it, and how far our heading is from that
        P_ = ours.at(np.array([s_]), np.array([lat_to]))[0]
        d_ = np.where(near_ & (am_ > s_ + 40), np.abs(np.linalg.norm(m_ - P_, axis=1) - nc['ahead']), 1e9); i_ = int(d_.argmin())
        e_ = m_[i_] - P_; e_ /= np.linalg.norm(e_)
        return P_, i_, e_, abs(float(ours.t[int(s_)][0] * e_[1] - ours.t[int(s_)][1] * e_[0]))
    am0, lat0 = ours.locate(thr['with']); near0 = np.abs(am0 - sum(nc['search']) / 2) < 600
    cand = np.arange(nc['search'][0], nc['search'][1], 1.0); ang = [leave_at(thr['with'], am0, near0, s_, 0.0)[3] for s_ in cand]
    s_star = float(cand[int(np.argmin(ang))]); nc['on1'] = s_star; nc['on0'] = s_star - 12.0; nc['free0'] = nc['on0'] - nc['shore_over']
    for way, lat_to in (('with', 0.0), ('against', sb)):
        q = thr[way]; a, lat = ours.locate(q)
        near = np.abs(a - nc['on0']) < 600                                             # (the line comes back within reach of our line's foot further on: only here)
        w = np.where(near, _smoothstep((a - nc['free0']) / (nc['on0'] - nc['free0'])), 0)
        qs = np.where((w > 0)[:, None], ours.at(a, lat * (1 - w) + lat_to * w), q)
        on = np.nonzero(w > 0.9999)[0]
        T['shore_' + way] = qs[:on[0] + 1]; joined['shore_' + way] = (False, True)
        # ... and the East Line straight on from our track to its own mapped place nc['ahead'] metres on, past where the map has the junction
        m_ = thr[way]; am_, _ = ours.locate(m_)
        P0, i0, e_, _ = leave_at(m_, am_, near, s_star, lat_to)
        # (0.2.5: with our line on its true curves the East Line no longer lies straight ahead of our track at the junction:
        # it leaves along our track and curves to its own mapped line, a cubic from one heading to the other.)
        t0_ = np.asarray(ours.t[int(s_star)], float); t1_ = m_[min(i0 + 2, len(m_) - 1)] - m_[max(i0 - 2, 0)]; t1_ = t1_ / np.linalg.norm(t1_)
        L_ = float(np.linalg.norm(m_[i0] - P0)); u_ = np.linspace(0, 1, max(3, int(nc['ahead'] / 6.0)))[:-1, None]
        lead = (2 * u_**3 - 3 * u_**2 + 1) * P0[None, :] + (u_**3 - 2 * u_**2 + u_) * L_ * t0_[None, :] + (-2 * u_**3 + 3 * u_**2) * m_[i0][None, :] + (u_**3 - u_**2) * L_ * t1_[None, :]
        east = np.vstack([lead, m_[i0:]])
        sm = _smooth_line(east, 50, PITCH); keep_ = int(30 / PITCH)                         # eased where the straight meets the mapped line; its first 30 m left dead straight off our track
        T['east_' + way] = np.vstack([_resample(east, PITCH)[:keep_], sm[keep_:]]); joined['east_' + way] = (True, False)
        leaves[way] = s_star
    nc_final = nc
    through_ref = _Ref(c)
    # ---- the branch west of Green Bay Junction ----
    cw = centre('branch_west'); bw = pair(cw); gb = J['green_bay']
    aw, _ = ours.locate(cw); east_last = aw[-1] > aw[0]                            # the centre as mapped runs west to east, or the other way
    for way in ('with', 'against'):
        runs_north = (way == 'with') == east_last                                  # towards Lake Bluff is the way our line's distance grows
        q, e = _join(bw[way], ours, 0.0 if runs_north else sb, gb['free'], gb['on'])
        T['branch_' + way] = q; joined['branch_' + way] = (e == 0, e == -1)
    branch_ref = _Ref(cw)
    # ---- the wye's north leg: straight on from South Upton Junction where our line turns east, then round to the branch facing west ----
    nl = J['north_leg']; k0 = int(nl['leaves']); p0 = ours.at(np.array([float(k0)]), np.array([sb / 2]))[0]; t0 = ours.t[k0]
    ab, _ = branch_ref.locate(cw); west = -branch_ref.t[len(branch_ref.p) // 2] if east_last else branch_ref.t[len(branch_ref.p) // 2]
    lon_mid = sum(nl['join_lon']) / 2
    best = None
    for L1 in np.arange(60.0, 700.0, 2.0):
        P = p0 + t0 * L1; v = t0; n = west - (west @ v) * v; n /= np.linalg.norm(n); th = math.acos(float(np.clip(v @ west, -1, 1)))
        E = P + n * nl['radius'] - nl['radius'] * (n * math.cos(th) - v * math.sin(th))
        _, latE = branch_ref.locate(E[None, :])
        if best is None or abs(latE[0]) < best[0]: best = (abs(float(latE[0])), L1, P, n, th, E)
    _, L1, P, n, th, E = best; R = nl['radius']; ph = np.linspace(0, th, max(3, int(R * th / 3.0)))
    arc = (P + n * R)[None, :] + R * (-n[None, :] * np.cos(ph)[:, None] + t0[None, :] * np.sin(ph)[:, None])
    aE, _ = branch_ref.locate(E[None, :]); sgn = -1.0 if east_last else 1.0     # along the branch's centre, towards the west
    tail = branch_ref.at(aE[0] + sgn * np.arange(8.0, 150.0, 8.0), np.zeros(len(np.arange(8.0, 150.0, 8.0))))
    cl = _resample(np.vstack([ours.at(np.arange(k0 - 120.0, k0, 8.0), np.full(15, sb / 2)), p0[None, :] + t0[None, :] * np.arange(0, L1, 6.0)[:, None], arc, tail]), PITCH)
    lg = pair(cl)
    for way, lat_to in (('with', 0.0), ('against', sb)):
        q, e = _join(lg[way], ours, lat_to, nl['apart'], nl['leaves'])
        # ... and its other end onto the branch's track for the same way (towards Mundelein: the track the branch's westbound trains use)
        wb = 'against' if east_last else 'with'; eb = 'with' if east_last else 'against'
        q2, e2 = _join(q, branch_ref, (G / 2) * (1 if (wb if way == 'with' else eb) == 'with' else -1), aE[0] + sgn * 20.0, aE[0] + sgn * 130.0)
        T['leg_' + way] = q2; joined['leg_' + way] = (True, True)
    info = {'third_track': [J['single']['turnout'], J['single']['beside_to']], 'north_leg': {'straight': float(L1), 'joins_lon': float(env['unproj'](E)[1]), 'off_branch': float(best[0])}}
    # ---- the branch's single track east of Green Bay Junction ----
    sg = J['single']; cs = centre('branch_single'); a, lat = ours.locate(cs)
    if a[0] > a[-1]: cs = cs[::-1]; a, lat = ours.locate(cs)
    # It lies beside our track on the right as a third track, leaves it at `beside_to`, where our line begins its curve to the north, and
    # is on its own mapped line from `free`: one curve from the one heading to the other between them (a cubic, as the East Line's at
    # North Chicago Junction). (Until 0.3.13 it was carried beside our line, by distances along OUR line, through the stretch where the
    # two part; when our curve was laid on the photographed roadbed it followed that curve round and swung back: a kink of 14 degrees.)
    i0 = int(np.argmax((a >= sg['free']) & (np.abs(lat) > G)))
    P0 = ours.at(np.array([float(sg['beside_to'])]), np.array([G]))[0]; t0_ = np.asarray(ours.t[int(sg['beside_to'])], float)
    t1_ = cs[min(i0 + 2, len(cs) - 1)] - cs[max(i0 - 2, 0)]; t1_ = t1_ / np.linalg.norm(t1_)
    L_ = float(np.linalg.norm(cs[i0] - P0)); u_ = np.linspace(0, 1, max(4, int(L_ / 6.0)))[:-1, None]
    lead = (2 * u_**3 - 3 * u_**2 + 1) * P0[None, :] + (u_**3 - 2 * u_**2 + u_) * L_ * t0_[None, :] + (-2 * u_**3 + 3 * u_**2) * cs[i0][None, :] + (u_**3 - u_**2) * L_ * t1_[None, :]
    s3 = np.arange(sg['turnout'], sg['beside_to'], 6.0)
    third = ours.at(s3, G * _smoothstep((s3 - sg['turnout']) / 75.0))
    q = _resample(np.vstack([third, lead, cs[i0:]]), PITCH)
    at, _ = through_ref.locate(q); a_on = float(at[-1]); dirn = 1.0 if at[-1] > at[-30] else -1.0
    q, e = _join(q, through_ref, -G / 2, a_on - dirn * sg['shore_over'], a_on - dirn * 6.0)
    T['single'] = q; joined['single'] = (True, True)
    out = []; SPANNED = []
    def emit(q, jn, left=False, cat_east=None):
        q = _resample(q, PITCH)
        g = ground(q); g = np.where(np.isnan(g), np.nanmedian(g) if np.isfinite(g).any() else 190.0, g)
        y = smooth(g, 8.0) + 0.50                             # on the roadbed as the ground has it, eased over 60 m
        d, k = ltree.query(q)
        wj = _smoothstep(np.clip(1 - (d - 6.0) / 50.0, 0, 1))    # beside ours, at our rails' height
        y = y * (1 - wj) + rail_y[k] * wj
        # no steeper than 3%: a hollow is crossed on a bank, a rise in a cutting
        ds = np.concatenate([[PITCH], np.linalg.norm(np.diff(q, axis=0), axis=1)]) * 0.03
        for _ in range(2):
            for i_ in range(1, len(y)): y[i_] = max(y[i_], y[i_ - 1] - ds[i_])
            for i_ in range(len(y) - 2, -1, -1): y[i_] = max(y[i_], y[i_ + 1] - ds[i_ + 1])
            for i_ in range(1, len(y)): y[i_] = min(y[i_], y[i_ - 1] + ds[i_])
            for i_ in range(len(y) - 2, -1, -1): y[i_] = min(y[i_], y[i_ + 1] + ds[i_ + 1])
        fl = np.full(len(q), WIRED | (POLE_LEFT if left else 0), int)
        if cat_east is not None: fl = np.where(q[:, 0] > cat_east, fl | CATENARY, fl)      # east of South Upton Tower
        # Over a street's subway (the data's "subways": where, and how far either way the span reaches) the track is on a girder
        # span from bank to bank (1 steel, 512 a span without bents), as the steam railroad's beside it is, and not on a bank
        # laid across the street. (Great Lakes, 42.06 mi: the road that passes under every track there ran into the Shore
        # Line's bank. The owner, 26 December 2026.)
        for sw_ in D.get('subways', []):
            c_ = env['proj'](*sw_['at']); on_ = np.hypot(q[:, 0] - c_[0], q[:, 1] - c_[1]) < float(sw_.get('half', 12.0))
            if on_.any(): fl = np.where(on_, fl | 1 | 512, fl); SPANNED.append((sw_['name'], int(on_.sum())))
        out.append([q, y, fl, np.ones(len(q)), list(jn), [2, 2], [0.0 if jn[0] else 9999.0, 0.0 if jn[1] else 9999.0]])
    # a crossover between the branch's two tracks just west of Green Bay Junction (the X of single-slip switches there, in
    # effect): the car from Lake Bluff comes off the single track onto the eastward track and crosses to the westward one
    wbk = 'branch_' + ('against' if east_last else 'with'); ebk = 'branch_' + ('with' if east_last else 'against')
    aj, _ = branch_ref.locate(T[ebk][-1:] if joined[ebk][1] else T[ebk][:1]); aj = float(aj[0])
    xs = aj + sgn * np.arange(365.0, 440.0, 6.0); xw = _smoothstep((np.arange(len(xs))) / (len(xs) - 1.0))      # (west of where the branch's tracks have drawn apart from ours)
    le = (G / 2) * (1 if ebk.endswith('with') else -1)
    T['xover'] = branch_ref.at(xs, le * (1 - xw) + (-le) * xw); joined['xover'] = (True, True)
    # ... and one at the terminal, south of the Tenth Street platforms
    ae, _ = through_ref.locate(T['east_with'][-1:]); xs2 = float(ae[0]) - np.arange(160.0, 85.0, -6.0); xw2 = _smoothstep(np.arange(len(xs2)) / (len(xs2) - 1.0))
    T['xover10'] = through_ref.at(xs2, (G / 2) * (1 - 2 * xw2)); joined['xover10'] = (True, True)
    # (0.2.35) the branch from South Upton Tower to Green Bay Junction and the wye's north leg had the Skokie Valley's
    # overhead, on steel bridges (the crossover there with them); the branch west of the Tower had wooden poles
    tower_x = env['proj'](*J['south_upton_tower']['at'])[0]
    for key in T: emit(T[key], joined[key], key.endswith('against'), tower_x if key.startswith(('leg_', 'branch_')) or key == 'xover' else None)
    _S.update({'nc': nc_final, 'leaves': leaves, 'T': T, 'ours': ours, 'sb': sb, 'D': D, 'G': G, 'branch_ref': branch_ref, 'through_ref': through_ref, 'wbk': wbk, 'ebk': ebk, 'east_last': east_last, 'sgn': sgn, 'aj': aj, 'emitted': out})
    # Today's map also draws, as abandoned railway, the roadbeds these lines lay on (and ours): a run of it lying along one of
    # the tracks laid here is that track over again and is left out. (A railroad that crosses them is on them for a few
    # metres only.)
    mine_tree = cKDTree(np.vstack([r_[0] for r_ in out])); n_dup = 0
    for ri_ in range(len(runs) - 1, -1, -1):
        r_ = runs[ri_]
        if (np.asarray(r_[2]) & 4).any(): continue
        on_ = mine_tree.query(r_[0])[0] < 5.0; n_ = len(on_)
        if on_.sum() * PITCH > 60 and on_.mean() > 0.5: del runs[ri_]; n_dup += 1; continue
        lead_ = n_ if on_.all() else int(np.argmin(on_)); trail_ = n_ if on_.all() else int(np.argmin(on_[::-1]))
        a_, b_ = (lead_ if lead_ * PITCH > 60 else 0), (n_ - trail_ if trail_ * PITCH > 60 else n_)
        if a_ == 0 and b_ == n_: continue
        if b_ - a_ < 4: del runs[ri_]; n_dup += 1; continue
        for f_ in range(4): r_[f_] = np.asarray(r_[f_])[a_:b_]
        if a_ > 0: r_[4][0] = False; r_[6][0] = 9999.0
        if b_ < n_: r_[4][1] = False; r_[6][1] = 9999.0
        n_dup += 1
    print('map tracks lying along the lines laid here, left out or cut back:', n_dup)
    # ---- where these pass under the Chicago & North Western: its tracks go over on a girder span, ours under. The
    # crossing is where the tracks as laid here meet theirs. Their line keeps the level of its own bank there (beside ours
    # it is otherwise drawn at our rails' height), ours fall toward the bridge as fast as the grade allows from the switch
    # that takes them off our line, the wire comes down under the steel (flag 65536), and their bank is raised by what
    # is still wanting, if anything, eased over 260 m each way. ----
    from scipy.ndimage import maximum_filter1d, uniform_filter1d
    LOW = 65536
    for u in D.get('under', []):
        c0 = np.array(proj(*u['at'])); mine_pts = np.vstack([r_[0] for r_ in out]); mt = cKDTree(mine_pts)
        hit_ = [p_ for r_ in runs if (np.linalg.norm(r_[0] - c0, axis=1).min() < 250 and not (np.asarray(r_[2]) & 4).any()) for p_, d_ in zip(r_[0], mt.query(r_[0])[0]) if d_ < 4.0 and np.linalg.norm(p_ - c0) < 320]
        if hit_: c0 = np.mean(hit_, axis=0)
        under_ = []; low_here = -1e9
        for r_ in out:
            d_ = np.linalg.norm(r_[0] - c0, axis=1)
            if d_.min() > 40: continue
            arc_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(r_[0], axis=0), axis=1))]); i_ = int(d_.argmin())
            floor_ = np.full(len(arc_), -1e9)                  # from an end on our track: level through the switch (35 m), then no steeper than the grade
            for e_, jn_ in ((0, r_[4][0]), (-1, r_[4][1])):
                if jn_: floor_ = np.maximum(floor_, r_[1][e_] - u['grade'] * np.maximum(np.abs(arc_ - arc_[e_]) - 35.0, 0))
            under_.append((r_, arc_, i_, floor_)); low_here = max(low_here, float(floor_[i_]))
        over_runs = []; top0 = None
        for r_ in runs:
            d_ = np.linalg.norm(r_[0] - c0, axis=1)
            if d_.min() > 30 or (np.asarray(r_[2]) & 4).any(): continue
            arc_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(r_[0], axis=0), axis=1))]); i_ = int(d_.argmin())
            g_ = ground(r_[0]); g_ = np.where(np.isnan(g_), np.nanmedian(g_) if np.isfinite(g_).any() else 190.0, g_)
            n_ = max(3, int(60 / PITCH)); bank_ = uniform_filter1d(maximum_filter1d(g_, n_, mode='nearest'), n_, mode='nearest') + 0.5      # its own bank (a creek under one of its bridges is not a dip in it)
            own_ = np.maximum(bank_, np.asarray(r_[1], float))
            over_runs.append((r_, arc_, i_, own_)); top0 = float(own_[i_]) if top0 is None else min(top0, float(own_[i_]))
        if top0 is None or not under_: print('nsl branches: no track found to pass under at', u['name']); continue
        lift_ = float(np.clip(max(low_here, -1e8) + u['clear'] - top0, 0, u.get('lift', 0.0))) if low_here > -1e8 else 0.0
        top = None
        for r_, arc_, i_, own_ in over_runs:
            w_ = _smoothstep(1 - np.abs(arc_ - arc_[i_]) / 260.0)
            r_[1] = np.asarray(r_[1], float) * (1 - w_) + (own_ + lift_) * w_; r_[3] = np.maximum(np.asarray(r_[3], float), w_)
            dm_, _ = mt.query(r_[0]); r_[2] = np.where(dm_ < 12.0, np.asarray(r_[2]) | 1 | 512 | LOW, r_[2])      # (12 m: so that the bank either side of the span comes down to our track's shoulder and not onto it)
            top = float(r_[1][i_]) if top is None else min(top, float(r_[1][i_]))
        yu = top - u['clear']; n_ = 0; got_ = 1e9
        for r_, arc_, i_, floor_ in under_:
            cap_ = np.maximum(yu + u['grade'] * np.maximum(np.abs(arc_ - arc_[i_]) - 12.0, 0), floor_)
            low_ = cap_ < r_[1]; r_[1] = np.minimum(r_[1], cap_); n_ += int(low_.sum()); got_ = min(got_, top - float(r_[1][i_]))
            g_ = ground(r_[0]); r_[2] = np.where(low_ & (r_[1] < np.where(np.isnan(g_), 1e9, g_) - 0.2), r_[2] | 4096, r_[2])
            r_[2] = np.where(np.abs(arc_ - arc_[i_]) < 30.0, np.asarray(r_[2]) | LOW, r_[2])
        print('under: %s: its rails at %.1f (its bank raised %.1f), ours %.1f under them%s; %d points of ours lowered' % (u['name'][:60], top, lift_, got_, '' if got_ > u['clear'] - 0.05 else ' (WANTED %.1f)' % u['clear'], n_))
    info['tracks'] = {key: len(T[key]) for key in T}
    json.dump(info, open(os.path.join(ROOT, 'build/nsl_branches.json'), 'w'), indent=1)
    print('the East Line leaves our tracks at s = %.0f (northbound) and %.0f (southbound)' % (leaves['with'], leaves['against']))
    print('North Shore branches: %d tracks, %.1f km; the north leg runs straight for %.0f m and meets the branch at %.5f (%.1f m off its centre)' % (len(out), sum(len(r[0]) for r in out) * PITCH / 1000, L1, info['north_leg']['joins_lon'], info['north_leg']['off_branch']))
    for n_, k_ in SPANNED: print('  on a girder span over %s: %d points of a track' % (n_, k_))
    return out


def _hms(t): h, m = t.split(':'); return int(h) * 3600 + int(m) * 60
DAYS = {'daily': 0x7f, 'xsun': 0x7e, 'xsat_sun': 0x3e, 'sat': 0x40, 'sat_sun': 0x41, 'sun': 0x01}       # bit 0 Sunday ... bit 6 Saturday
SEASON = {'': 0, 'dst': 1, 'cst': 2}

def finish(runs, env):
    """After the tracks have had their switches shaped: the stations' platforms, the courses the branch trains follow (on
    the rails as they are finally drawn) and their runs, written to src/gen/nsl_courses.cpp."""
    if not _S: return
    ROOT, proj, PITCH, line, rail_y, STEP = (env[k] for k in ('ROOT', 'proj', 'PITCH', 'line', 'rail_y', 'STEP'))
    T, ours, sb, D, G = (_S[k] for k in ('T', 'ours', 'sb', 'D', 'G'))
    # the rails as drawn: ours, and every wired track
    dense = []; dy = []
    for r_ in runs:
        if not (np.asarray(r_[2]) & WIRED).any(): continue
        arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(r_[0], axis=0), axis=1))]); t = np.arange(0, arc[-1], 0.5)
        dense.append(np.stack([np.interp(t, arc, r_[0][:, 0]), np.interp(t, arc, r_[0][:, 1])], 1)); dy.append(np.interp(t, arc, np.asarray(r_[1], float)))
    dense = np.vstack(dense); dy = np.concatenate(dy); dtree = cKDTree(dense); ltree = cKDTree(line)
    def on_ours(s0, s1, lat):
        s = np.arange(s0, s1, 5.0 if s1 > s0 else -5.0); return ours.at(s.astype(float), np.full(len(s), lat))
    def _ease(q):                                            # take the corners off where pieces meet: twice a quarter-half-quarter mean, ends held
        for _ in range(2): q = np.vstack([q[:1], (q[:-2] + 2 * q[1:-1] + q[2:]) / 4, q[-1:]])
        return q
    def course(parts):
        p = np.vstack([np.asarray(x_, float) for x_ in parts if len(x_)])
        keep = np.concatenate([[True], np.linalg.norm(np.diff(p, axis=0), axis=1) > 0.8]); p = p[keep]
        # a piece that begins behind where the last one ended (both lie on the same rail there) is taken up from where it draws ahead
        out_ = [p[0]]
        for i_ in range(1, len(p)):
            if len(out_) >= 2 and float((p[i_] - out_[-1]) @ (out_[-1] - out_[-2])) < 0: continue
            out_.append(p[i_])
        p = _resample(_ease(_resample(np.array(out_), 2.5)), 5.0)
        d, j = dtree.query(p); dl, k = ltree.query(p)
        latl = ((p - line[k]) * np.stack([-(np.gradient(line, axis=0)[k][:, 1]), np.gradient(line, axis=0)[k][:, 0]], 1)).sum(1)
        own = (dl < 5.5) & ((d > 1.2) | (dl < 0.3) | (np.abs(dl - abs(sb)) < 0.3))          # on one of our own two tracks
        q = np.where(((d < 2.5) & ~own)[:, None], dense[j], p); y = np.where(own, rail_y[k], dy[j])
        q = _resample(_ease(_resample(q, 2.5)), 5.0); d2, j2 = dtree.query(q); dl2, k2 = ltree.query(q)
        y = np.where((dl2 < 5.5) & (d2 > 1.2), rail_y[k2], dy[j2])
        y = np.convolve(np.concatenate([[y[0]] * 3, y, [y[-1]] * 3]), np.ones(7) / 7, mode='valid')
        return q, y
    def along(q, xz): return float(np.linalg.norm(q - np.asarray(xz), axis=1).argmin()) * 5.0
    def cut_from(track, pt, towards_start):
        i = int(np.linalg.norm(track - pt, axis=1).argmin()); return track[:i + 1][::-1] if towards_start else track[i:]
    J = D['joins']; nc = _S['nc']; nl = J['north_leg']; sg = J['single']; wbk, ebk, east_last = _S['wbk'], _S['ebk'], _S['east_last']
    st = {x['name']: np.array(proj(*x['at'])) for x in D['stations']['list']}
    deer = 59705.0
    def west_part(track): return track if not east_last else track[::-1]      # a branch track, run from Green Bay Junction end to the west
    C = {}
    C['Shore Line north'] = ([T['shore_with'], on_ours(nc['on0'], _S['leaves']['with'], 0.0), T['east_with']],
        ['*edge', 'Lake Bluff', 'Arden Shore', "Great Lakes, Downey's (East)", 'Great Lakes, Main Gate', 'North Chicago Junction', 'North Chicago, 22nd Street', 'North Chicago, Second Avenue', 'North Chicago, 18th Street', 'North Chicago, 14th Street', 'Waukegan, 10th Street'], 'North Chicago Junction')
    C['Shore Line south'] = ([T['east_against'][::-1], on_ours(_S['leaves']['against'], nc['on0'], sb), T['shore_against'][::-1]], C['Shore Line north'][1][::-1], 'North Chicago Junction')
    legN = T['leg_with']; legS = T['leg_against']
    C['Mundelein north'] = ([on_ours(deer, nl['leaves'], 0.0), legN, cut_from(west_part(T[wbk]), legN[-1], False)], ['Deerpath', 'Knollwood', '*edge'], 'Deerpath')
    C['Mundelein south'] = ([cut_from(west_part(T[ebk]), legS[-1], False)[::-1], legS[::-1], on_ours(nl['leaves'], deer, sb)], ['*edge', 'Knollwood', 'Deerpath'], 'Deerpath')
    eb = west_part(T[ebk]); wb = west_part(T[wbk]); xo = T['xover']
    C['Lake Bluff to Mundelein'] = ([cut_from(T['single'], st['Lake Bluff (branch platform)'], True), on_ours(sg['turnout'], J['green_bay']['on'], 0.0), cut_from(eb, xo[0], True)[::-1][:0] if False else eb[:int(np.linalg.norm(eb - xo[0], axis=1).argmin()) + 1], xo, cut_from(wb, xo[-1], False)],
        ['Lake Bluff (branch platform)', 'Knollwood', '*edge'], 'Lake Bluff (branch platform)')
    C['Mundelein to Lake Bluff'] = ([eb[::-1], on_ours(J['green_bay']['on'], sg['turnout'], 0.0), T['single'][:int(np.linalg.norm(T['single'] - st['Lake Bluff (branch platform)'], axis=1).argmin()) + 1]],
        ['*edge', 'Knollwood', 'Lake Bluff (branch platform)'], 'Lake Bluff (branch platform)')
    tr = D['trains']; a_, b_, vm, dwell = tr['accel'], tr['brake'], tr['speed'], tr['dwell']
    out = []; rows = []
    for ci, (name, (parts, stops, ref)) in enumerate(C.items()):
        q, y = course(parts); L = (len(q) - 1) * 5.0
        at = [0.0 if (n == '*edge' and i == 0) else L if n == '*edge' else along(q, st[n]) if n in st else (0.0 if i == 0 else L) for i, n in enumerate(stops)]
        if stops[0] != '*edge': at[0] = max(at[0], 0.0)
        # times: arrive and leave each stop, seconds from the course's start (an edge is passed at speed)
        arr = [0.0]; dep = [0.0 if stops[0] == '*edge' else float(dwell)]
        for i in range(1, len(stops)):
            d = max(at[i] - at[i - 1], 1.0); e0 = stops[i - 1] == '*edge'; e1 = stops[i] == '*edge'
            v = min(vm, math.sqrt(2 * d * a_ * b_ / (a_ + b_))) if not (e0 or e1) else vm
            t = d / v + (0 if e0 else v / (2 * a_)) + (0 if e1 else v / (2 * b_))
            arr.append(dep[-1] + t); dep.append(arr[-1] + (0 if e1 else dwell))
        out.append((name, q, y, stops, at, arr, dep, stops.index(ref)))
    tt = json.load(open(os.path.join(ROOT, 'data/timetable_1949.json')))['trains']
    def run(no, ci, cars, days, season, t_ref_dep=None, t_ref_arr=None):
        name, q, y, stops, at, arr, dep, ri = out[ci]
        t0 = (t_ref_dep - dep[ri]) if t_ref_dep is not None else (t_ref_arr - arr[ri])      # when the train is at the course's start
        rows.append((no, ci, cars, days, season, int(round(t0))))
    for x in tt:
        tm = {s_['station']: _hms(s_['time']) for s_ in x['stops']}
        fix = lambda t_, prev=[None]: t_
        dy_ = DAYS[x['days']]; se_ = SEASON[x.get('season', '')]
        if x['route'] == 'shore' and 'North Chicago Junction' in tm:
            t_ = tm['North Chicago Junction']; first = _hms(x['stops'][0]['time'])
            if t_ < first - 12 * 3600: t_ += 86400                                   # (after midnight on a run begun before it)
            run(x['no'], 0 if x['dir'] == 'N' else 1, tr['cars']['shore'], dy_, se_, t_ref_dep=t_)
        if x['route'] == 'mundelein' and 'Deerpath' in tm:
            t_ = tm['Deerpath']; first = _hms(x['stops'][0]['time'])
            if x['dir'] == 'N':
                if t_ < first - 12 * 3600: t_ += 86400
                run(x['no'], 2, tr['cars']['mundelein'], dy_, se_, t_ref_dep=t_ + 45 + dwell)      # it takes over from the main-line train, which stands at Deerpath 45 s past its time
            else: run(x['no'], 3, tr['cars']['mundelein'], dy_, se_, t_ref_arr=t_ - 100)              # ... and hands over to the one that appears there 100 s before its time
    for i, t_ in enumerate(tr['shuttle']['leave_lake_bluff']): run(301 + 2 * i, 4, tr['cars']['shuttle'], 0x3e, 0, t_ref_dep=_hms(t_))
    for i, t_ in enumerate(tr['shuttle']['arrive_lake_bluff']): run(300 + 2 * i, 5, tr['cars']['shuttle'], 0x3e, 0, t_ref_arr=_hms(t_))
    with open(os.path.join(ROOT, 'src/gen/nsl_courses.cpp'), 'w') as f:
        f.write('// Generated by tools/build_branches.py (tools/nsl_branches.py): the courses of the North Shore trains off the main line. Do not edit.\n#include "../branch.h"\n')
        for ci, (name, q, y, stops, at, arr, dep, ri) in enumerate(out):
            f.write('static const BranchPt c%d[] = {' % ci + ','.join('{%.2ff,%.2ff,%.2ff}' % (q[i, 0], y[i], q[i, 1]) for i in range(len(q))) + '};\n')
            f.write('static const BranchStop s%d[] = {' % ci + ','.join('{"%s",%.1ff,%.1ff,%.1ff}' % ('' if n == '*edge' else n.replace('"', ''), at[i], arr[i], dep[i]) for i, n in enumerate(stops)) + '};\n')
        f.write('extern const BranchCourse BRANCH_COURSES[] = {\n' + ''.join('  {"%s", c%d, %d, 5.0f, s%d, %d},\n' % (o[0], ci, len(o[1]), ci, len(o[3])) for ci, o in enumerate(out)) + '};\nextern const int BRANCH_NCOURSES = %d;\n' % len(out))
        f.write('// number, course, cars, days (bit 0 Sunday), season (1 daylight time only, 2 standard time only), clock seconds at the course\'s start\n')
        f.write('extern const BranchRun BRANCH_RUNS[] = {\n' + ''.join('  {%d, %d, %d, %d, %d, %d},\n' % r for r in sorted(rows, key=lambda r: r[5])) + '};\nextern const int BRANCH_NRUNS = %d;\n' % len(rows))
    for o in out: print('course %-24s %5.0f m, %4.0f s: ' % (o[0], (len(o[1]) - 1) * 5.0, o[5][-1]) + ', '.join('%s %.0f m %d:%02d' % ((n or 'edge')[:14], a, int(t) // 60, int(t) % 60) for n, a, t in zip(o[3], o[4], o[5])))
    print('branch runs: %d' % len(rows))
    # ---- platforms ----
    plats = []
    _sr = np.arange(58000.0, 73000.0, 2.0); ours_pts = ours.at(_sr, np.zeros(len(_sr))); sb_pts = ours.at(_sr, np.full(len(_sr), sb))      # our own two tracks, where these lines run near them
    for x in D['stations']['list']:
        c0 = np.array(proj(*x['at'])); keys = {'through': ['shore_with', 'shore_against', 'east_with', 'east_against'], 'branch_west': ['branch_with', 'branch_against'], 'branch_single': ['single']}[x['line']]
        near = []
        for k_ in keys:
            d_ = np.linalg.norm(T[k_] - c0, axis=1)
            if d_.min() < 40: near.append((k_, int(d_.argmin())))
        mid = np.mean([T[k_][i_] for k_, i_ in near], axis=0) if near else c0
        for k_, i_ in near:
            t_ = T[k_]
            # No platform, and no station building behind one, stands within reach of another track (ours, or another of
            # these): where the place given would put it across a turnout, it is moved along its own track, as little as
            # will clear, and a building that cannot be cleared within 250 m is left out.
            other_ = cKDTree(np.vstack([T[k2] for k2 in T if k2 != k_] + [ours_pts, sb_pts]))
            def lay(i_at, with_building):
                i0 = max(i_at - 2, 0); i1 = min(i_at + 2, len(t_) - 1); d_ = t_[i1] - t_[i0]; d_ /= np.linalg.norm(d_)
                n_ = np.array([-d_[1], d_[0]]); pt = t_[i_at]
                side = 1.0 if (len(near) == 1 or float((pt - mid) @ n_) > 0) else -1.0        # away from the other track; a single track's on its right as laid (the east side at Lake Bluff)
                if len(near) == 1 and 'branch platform' in x['name']: side = 1.0 if float(n_[0]) > 0 else -1.0     # east
                half = 1.5; c_ = pt + n_ * side * (1.6 + half); L_ = x['length'] / 2
                u_ = np.arange(-L_, L_ + 0.1, 4.0)[:, None]
                ok_ = other_.query(c_[None, :] + d_[None, :] * u_)[0].min() > half + 2.0
                if ok_ and with_building:
                    bl_ = min(11.0, 2 * L_ * 0.3); bc_ = c_ + d_ * (2 * L_ * 0.72 - L_) + n_ * side * (half + 3.4 + 0.4)
                    ok_ = other_.query(bc_[None, :] + d_[None, :] * np.arange(-bl_, bl_ + 0.1, 3.0)[:, None])[0].min() > 3.4 + 2.4
                return ok_, d_, n_, pt, side, half, c_, L_
            b_side = x.get('building'); want_b = False; moved_ = 0
            if b_side:
                _, d0_, n0_, _, side0_, _, _, _ = lay(i_, False); want_b = (b_side == 'east') == (float((n0_ * side0_)[0]) > 0)
            got = None
            for wb_ in ((True, False) if want_b else (False,)):
                for k_try in range(0, int(250 / PITCH) + 1):
                    for sg_ in ((1, -1) if k_try else (1,)):
                        i_try = i_ + sg_ * k_try
                        if i_try < 2 or i_try > len(t_) - 3: continue
                        r_ = lay(i_try, wb_)
                        if r_[0]: got = (r_, wb_, sg_ * k_try); break
                    if got: break
                if got: break
            if not got: print('  platform left out (no place clear of the other tracks): %s on %s' % (x['name'], k_)); continue
            (_, d_, n_, pt, side, half, c_, L_), has_b, moved_ = got
            if moved_ or (want_b and not has_b): print('  platform of %s on %s: moved %d m along its track to clear the other tracks%s' % (x['name'], k_, moved_ * PITCH, '' if has_b or not want_b else '; no room for its building'))
            dj, jj = dtree.query(pt); fl = 32 | (1 if x.get('shelter') else 0)
            if has_b: fl |= 64
            a0 = c_ - d_ * L_; b0 = c_ + d_ * L_
            # flag 2 / 4: which side is away from the track (the platform's own left is (dz, -dx))
            nl_ = np.array([d_[1], -d_[0]]); fl |= 2 if float((n_ * side) @ nl_) > 0 else 4
            plats.append([float(a0[0]), float(a0[1]), float(b0[0]), float(b0[1]), float(dy[jj]), half, fl])
    info = json.load(open(os.path.join(ROOT, 'build/nsl_branches.json'))); info['platforms'] = plats
    with open(os.path.join(ROOT, 'src/gen/nsl_courses.cpp'), 'a') as f:
        f.write('#include "../scene.h"\n// the branch stations\' low platforms (as OLD_PLATS; flag 32 low, 64 a station building behind it)\nextern const ScenePlat NSL_PLATS_MAIN[] = {\n')
        for ax, az, bx, bz, y_, hw, fl in plats:
            f.write('  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %d, %d},\n' % (ax, az, bx, bz, y_, hw, env['section_of']((ax + bx) / 2, (az + bz) / 2), fl))
        f.write('  {0, 0, 0, 0, 0, 0, -1, 0}\n};\nextern const int NNSL_PLATS_MAIN = %d;\n' % len(plats))
        f.write('// along our line, where the branch\'s single track lies beside ours on the right as a third track\nextern const float NSL_THIRD_TRACK[2] = {%.1ff, %.1ff};\n' % tuple(info['third_track']))
    json.dump(info, open(os.path.join(ROOT, 'build/nsl_branches.json'), 'w'))
    print('branch platforms: %d' % len(plats))
