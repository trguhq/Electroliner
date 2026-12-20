"""The North Side 'L''s Wilson Avenue yard as it stood in June 1950 (data/wilson_yard_1950.json): the shop's tracks and a small
storage yard on steel at the main line's own level, and the lower yard on the ground, reached by a two-track ramp from Montrose
Avenue, with the stub tracks of Lower Wilson at its north end. tools/build_branches.py calls add() and draws what it returns as it
draws any other track.

Each track is laid from the line of points its record gives, from where it leaves another track to a bumping post. Its first
point is put exactly on the track it leaves (our own track 4, or one laid before it here), the difference eased out over 20 m, so
that the switch lies on that track whatever small changes the route has seen. Heights:
  - "deck": at our rails' height where it stands, on steel (flag 1): the girders, deck and bents are drawn as on the 'L';
  - "ground": on the lower yard's one cinder bed, a single level (the median of the ground under it, plus ground_rail_m);
  - "ramp": level with the track it leaves for ramp.level_m, then down at ramp.grade, with vertical curves of ramp.curve_m, to that
    bed and on along it. Its first 18 m stand on the steel of the lead it leaves; then fill between concrete walls (flag 1024)
    until it is down, and yard track (flag 4) beyond."""
import json, math, os
import numpy as np

def _resample(p, pitch):
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    keep = np.concatenate([[True], np.diff(s) > 1e-6]); p = p[keep]; s = s[keep]
    n = max(2, int(round(s[-1] / pitch)) + 1); t = np.linspace(0, s[-1], n)
    return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1)

def _onto_line(q, P):
    """the point of the polyline P nearest q"""
    a = P[:-1]; d = P[1:] - P[:-1]; l2 = np.maximum((d * d).sum(1), 1e-12)
    u = np.clip(((q - a) * d).sum(1) / l2, 0, 1); c = a + d * u[:, None]
    return c[int(np.argmin(((c - q) ** 2).sum(1)))]

def add(runs, env):
    ROOT, proj, ground, PITCH, line, rail_y, tan, right = (env[k] for k in ('ROOT', 'proj', 'ground', 'PITCH', 'line', 'rail_y', 'tan', 'right'))
    D = json.load(open(os.path.join(ROOT, 'data/wilson_yard_1950.json')))
    from scipy.spatial import cKDTree
    lt = cKDTree(line)
    laid = {}; out = []
    # the lines, each started on the track it leaves
    for t in D['tracks']:
        p = np.array([proj(la, lo) for la, lo in t['points']], float)
        if t['from'] == 'track 4':
            _, k = lt.query(p[0]); to = p[0] - right[k] * float((p[0] - line[k]) @ right[k])
        else:
            to = _onto_line(p[0], laid[t['from']])
        d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
        w = np.clip(1 - d / 20.0, 0, 1); w = w * w * (3 - 2 * w)
        p = p + (to - p[0])[None, :] * w[:, None]
        laid[t['name']] = _resample(p, PITCH)
    # the lower yard's bed: one level under all its ground track
    lowpts = np.vstack([laid[t['name']] for t in D['tracks'] if t['level'] in ('ground', 'ramp')])
    g = ground(lowpts); bed = float(np.nanmedian(g)) + float(D.get('ground_rail_m', 0.45))
    rp = D['ramp']
    for t in D['tracks']:
        q = laid[t['name']]; n = len(q); _, k = lt.query(q)
        dist = np.arange(n) * PITCH
        if t['level'] == 'deck':
            y = rail_y[k].astype(float); fl = np.full(n, 1, int)
        elif t['level'] == 'ground':
            y = np.full(n, bed); fl = np.full(n, 4, int)
        else:
            top = float(rail_y[k[0]]); drop = top - bed; g_ = float(rp['grade']); vc = float(rp['curve_m'])
            # the grade along the track: none, rising to g_ over vc, g_, falling to none over vc; long enough to come down by `drop`
            L = drop / g_ + vc; d0 = float(rp['level_m'])
            gr = np.clip(np.minimum((dist - d0) / vc, (d0 + L - dist) / vc), 0, 1) * g_
            y = top - np.concatenate([[0], np.cumsum((gr[1:] + gr[:-1]) / 2 * np.diff(dist))])
            y = np.maximum(y, bed)
            gq = ground(q); gq = np.where(np.isnan(gq), bed - 0.45, gq)
            fl = np.where(dist < 18.0, 1, np.where(y - gq > 0.8, 1024, 4)).astype(int)
        out.append([q, y, fl, np.ones(n), [True, False], [3, 3], [0.0, 0.0]])
    print('Wilson yard (data/wilson_yard_1950.json): %d tracks, %.0f m, the lower yard\'s bed at %.2f m' % (len(out), sum(len(r_[0]) for r_ in out) * PITCH, bed))
    return out
