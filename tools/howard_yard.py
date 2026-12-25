#!/usr/bin/env python3
"""Howard yard and its junction as they stood in June 1950 (data/howard_yard_1950.json): the 'L''s yard on fill north-east of
the Evanston tracks, north of Howard Street station: two ladders side by side across it, nine stub tracks north of them (1N
to 9N) and nine south (1S to 9S), and the loop track of 10 February 1950, which runs on from the ladders round the north ends
of the stubs, under the Evanston tracks and back along their west side to the southbound one.

tools/build_branches.py uses this three times:
  leave_out(chains, env)   before the map's tracks are gone through: every rapid-transit track of today's map inside the
                           file's "clear" outline that is not one of the lines' own tracks is taken out (today's
                           yard is the yard of 1991-93: a west yard across our cut, a south yard on the lumber company's
                           ground, the loop of 1991 over our cut, the Evanston flyover);
  add(runs, env)           after the Wilson Avenue yard: the tracks of 1950, as explicit runs (as the Wilson yard's are);
  spans(runs, env)         the Evanston line's own track, as the main line's side track, is on its span where the file's
                           "evanston_bridge" carries it over the loop track and Chicago Avenue.
and tools/build_line.py reads "evanston_1938" (the Evanston line's own two tracks beside the yard, laid as they stood then) and
"evanston_bridge" (its bridge over the loop track and Chicago Avenue).

Every track is drawn from a few measures ("design"), as the freight yards' are (tools/freight_design.py: corners, each inner
one rounded on its radius). The corners here are given
    ["yd", u, v]            in the yard's own square: u metres along the Evanston tracks' straight from the file's "datum"
                            (s on the Evanston line), v metres to the right (north-east) of the northbound Evanston track;
    ["lad", a, d]           a metres along the north ladder's line from where it meets the northbound track's, d to its right;
    ["ev", s, lat]          on the Evanston line itself: s along it, lat to the right of its northbound track;
    ["ev", s, "sb", d]      the same, d to the right of its southbound track;
    ["on", "<track>", along], ["off", "<track>", along, d]      as in tools/freight_design.py.

    python3 tools/howard_yard.py            draws the designs and writes each track's "points" (latitude, longitude) and the
                                            outlines' corners back into the file (run again only when the Evanston line moves)
    python3 tools/howard_yard.py --check    lays everything on the lines as they are and lists the faults (nothing written)

How a track is laid (add): its first point is put exactly on the track it leaves ("from": "evanston northbound",
"evanston southbound" or "track:<name>"), and its last on the one it joins ("to", or "bumper"), the difference eased out over
20 m. Heights: the yard is one level ("ground_rail_m" over the middle height of the fill under its tracks); at a switch in
one of the Evanston tracks a track is at that track's rails and eases to the yard's level over 60 m; the loop track goes
down under the Evanston tracks to "clear_m" below their rails and comes up again ("ramp_m" either side). One kind of track
throughout (flag 4, yard track; flag 16777216, the ground cut down to its bed; flag 1024, a concrete wall, where it stands
more than 0.8 m over the ground beside our own cut)."""
import json, math, os, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILE = 'data/howard_yard_1950.json'
YARD, WALLED, LEVELLED, STEEL, SPAN = 4, 1024, 16777216, 1, 512
SNAP_EASE, LEVEL_EASE = 20.0, 60.0
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import freight_design as FD


def data(root=ROOT):
    fn = os.path.join(root, FILE)
    return json.load(open(fn)) if os.path.exists(fn) else None

class Ev:
    """the Evanston line (build/line_evanston): a point s along it and lat to its right, and back; its rails' height"""
    def __init__(self, line, tracks, rail, step=5.0):
        from scipy.spatial import cKDTree
        self.line, self.tracks, self.rail, self.STEP = line, tracks, rail, step
        t = np.gradient(line, axis=0); self.tan = t / np.linalg.norm(t, axis=1)[:, None]
        self.right = np.stack([-self.tan[:, 1], self.tan[:, 0]], axis=1); self.tree = cKDTree(line)
    def at(self, s, lat=0.0):
        k = s / self.STEP; i = int(k); u = k - i
        return self.line[i] * (1 - u) + self.line[i + 1] * u + (self.right[i] * (1 - u) + self.right[i + 1] * u) * lat
    def sb(self, s): return float(self.tracks[int(round(s / self.STEP)), 3])
    def locate(self, q):
        q = np.asarray(q, float).reshape(-1, 2); d, k = self.tree.query(q); rel = q - self.line[k]
        return k * self.STEP + (rel * self.tan[k]).sum(1), (rel * self.right[k]).sum(1), k
    def height(self, q):
        s, lat, k = self.locate(q); return np.interp(s, np.arange(len(self.rail)) * self.STEP, self.rail)
    def onto(self, q, which):
        s, lat, k = self.locate(q); k = int(k[0]); to = 0.0 if which == 'evanston northbound' else float(self.tracks[k, 3])
        return q + self.right[k] * (to - float(lat[0]))

class Frame:
    """the yard's own square: u along the Evanston tracks' straight from the datum, v to its right"""
    def __init__(self, ev, D):
        dm = D['datum']; self.O = ev.at(float(dm['s']), 0.0)
        t = ev.at(float(dm['straight'][1]), 0.0) - ev.at(float(dm['straight'][0]), 0.0); self.T = t / np.linalg.norm(t)
        self.N = np.array([-self.T[1], self.T[0]]); th = math.radians(float(dm['ladder_deg'])); self.c, self.s = math.cos(th), math.sin(th)
    def yd(self, u, v): return self.O + self.T * u + self.N * v
    def lad(self, a, d): return self.yd(a * self.c - d * self.s, a * self.s + d * self.c)
    def uv(self, p): p = np.asarray(p, float) - self.O; return p @ self.T, p @ self.N

def _corner(ev, fr, done, c):
    k = c[0]
    if k == 'yd': return fr.yd(c[1], c[2])
    if k == 'lad': return fr.lad(c[1], c[2])
    if k == 'ev': return ev.at(c[1], ev.sb(c[1]) + c[3]) if c[2] == 'sb' else ev.at(c[1], c[2])
    if k == 'on': return FD.at_along(done[c[1]], c[2])[0]
    if k == 'off': p, t = FD.at_along(done[c[1]], c[2]); return p + np.array([-t[1], t[0]]) * c[3]
    raise ValueError(k)

def draw(ev, D):
    """every designed track as world points, in the order given"""
    fr = Frame(ev, D); done = {}
    for t in D['tracks']:
        V = []; R = []
        for c in t['design']:
            c = list(c); r = 0.0
            if isinstance(c[-1], dict): r = float(c[-1].get('r', 0)); c = c[:-1]
            V.append(_corner(ev, fr, done, c)); R.append(r)
        done[t['name']] = FD.fillet(V, R)
    return done, fr

def _ev_files(root=ROOT):
    import csv
    d = os.path.join(root, 'build/line_evanston')
    return Ev(np.load(os.path.join(d, 'route_line.npy')), np.load(os.path.join(d, 'route_tracks.npy')), np.array([float(r['rail']) for r in csv.DictReader(open(os.path.join(d, 'route_profile.csv')))]))

def _unproj(meta, p):
    return (meta['lat0'] + math.degrees(-p[1] / meta['RM']), meta['lon0'] + math.degrees(p[0] / (meta['RN'] * math.cos(math.radians(meta['lat0'])))))

def write_points(root=ROOT):
    D = data(root); ev = _ev_files(root); meta = json.load(open(os.path.join(root, 'build/route_meta.json')))
    done, fr = draw(ev, D); worst = 0.0
    cos = math.cos(math.radians(meta['lat0']))
    def proj(lat, lon): return np.array([math.radians(lon - meta['lon0']) * meta['RN'] * cos, -math.radians(lat - meta['lat0']) * meta['RM']])
    for t in D['tracks']:
        p = done[t['name']]
        if t.get('points'):
            old = np.array([proj(a, b) for a, b in t['points']]); worst = max(worst, float(np.linalg.norm(old[0] - p[0])), float(np.linalg.norm(old[-1] - p[-1])))
        t['points'] = [[round(v, 7) for v in _unproj(meta, q)] for q in p]
    for key in ('ground', 'clear'):
        g = D.get(key)
        if g and g.get('poly_design'): g['poly'] = [[round(v, 7) for v in _unproj(meta, _corner(ev, fr, done, list(c)))] for c in g['poly_design']]
    with open(os.path.join(root, FILE), 'w') as o: json.dump(D, o, indent=1); o.write('\n')
    print('%s: %d tracks drawn, %.0f m; the points on file were within %.2f m of these' % (FILE, len(D['tracks']), sum(FD.arc_len(done[t['name']])[-1] for t in D['tracks']), worst))


# ---- for tools/build_branches.py ----
def _inside(poly, pts):
    x, y = pts[:, 0], pts[:, 1]; n = len(poly); ins = np.zeros(len(pts), bool)
    for i in range(n):
        x1, y1 = poly[i]; x2, y2 = poly[(i + 1) % n]
        c = ((y1 > y) != (y2 > y)) & (x < (x2 - x1) * (y - y1) / (y2 - y1 + 1e-30) + x1); ins ^= c
    return ins

def leave_out(chains, env, only):
    """today's map's tracks inside the "clear" outline, taken out: a length that crosses the outline is cut at it. Only the
    lengths whose id() is in `only`: the rapid transit's (the Chicago & North Western passes through the outline, an
    abandoned track of it among them), and not the lines' own tracks nor the tracks laid on our own geometry."""
    D = data(env['ROOT'])
    if D is None or not D.get('clear', {}).get('poly'): return chains, 0.0
    poly = np.array([env['proj'](la, lo) for la, lo in D['clear']['poly']], float); out = []; gone = 0.0
    for p, br in chains:
        if id(p) not in only or len(p) < 2: out.append((p, br)); continue
        # (a point every 5 m, so that a long piece of the map between two nodes is cut where it enters)
        a = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
        if a[-1] > 5.0 and (np.diff(a) > 6.0).any():
            idx = np.searchsorted(a, np.arange(0, a[-1], 5.0), side='right') - 1; t = np.unique(np.concatenate([a, np.arange(0, a[-1], 5.0)]))
            q = np.stack([np.interp(t, a, p[:, 0]), np.interp(t, a, p[:, 1])], axis=1); bq = np.asarray(br)[np.clip(np.searchsorted(a, t, side='right') - 1, 0, len(p) - 1)]
        else: q, bq = np.asarray(p, float), np.asarray(br)
        drop = _inside(poly, q)
        if not drop.any(): out.append((p, br)); continue
        aq = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]); gone += float(np.diff(aq)[drop[:-1] | drop[1:]].sum())
        i = 0
        while i < len(q):
            if drop[i]: i += 1; continue
            j = i
            while j < len(q) and not drop[j]: j += 1
            if j - i >= 2: out.append((q[i:j].copy(), bq[i:j].copy()))
            i = j
    return out, gone

def lay(env, D=None):
    """every track as a run for tools/build_branches.py: [points, heights, flags, weights, ends joined, ends' codes, ends'
    distances]; and what was done, by name"""
    D = D or data(env['ROOT']); proj, ground, PITCH = env['proj'], env['ground'], env['PITCH']
    ev = env['ev']; fr = Frame(ev, D)
    def resample(p):
        s = FD.arc_len(p); keep = np.concatenate([[True], np.diff(s) > 1e-6]); p = p[keep]; s = s[keep]
        n = max(2, int(round(s[-1] / PITCH)) + 1); t = np.linspace(0, s[-1], n)
        return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1)
    def smooth(u): u = np.clip(u, 0.0, 1.0); return u * u * (3 - 2 * u)
    def nearest(q, P):
        a = P[:-1]; d = P[1:] - P[:-1]; l2 = np.maximum((d * d).sum(1), 1e-12)
        u = np.clip(((q - a) * d).sum(1) / l2, 0, 1); c = a + d * u[:, None]; e = ((c - q) ** 2).sum(1); i = int(np.argmin(e))
        return c[i], math.sqrt(float(e[i])), i, float(u[i])
    laid = {}; info = {}
    for t in D['tracks']:
        p = np.array([proj(la, lo) for la, lo in t['points']], float); arc = FD.arc_len(p); ends = []
        for e, key in ((0, 'from'), (-1, 'to')):
            nm = t[key]
            if nm == 'bumper': ends.append(None); continue
            if nm.startswith('evanston '): to = ev.onto(p[e], nm); par = None
            else: to, _, _, _ = nearest(p[e], laid[nm[6:]]); par = nm[6:]
            dist = arc if e == 0 else arc[-1] - arc
            ends.append((to, par, float(np.linalg.norm(to - p[e]))))
            p = p + (to - p[e])[None, :] * smooth(1 - dist / SNAP_EASE)[:, None]
        laid[t['name']] = resample(p); info[t['name']] = {'track': t, 'points': laid[t['name']], 'ends': ends}
    # one level: the middle height of the fill under every track that is not the loop's way round and back
    yardpts = np.vstack([info[t['name']]['points'] for t in D['tracks'] if t.get('floor', True)])
    g = ground(yardpts); level = float(D['level_m']) if D.get('level_m') else float(np.nanmedian(g)) + float(D.get('ground_rail_m', 0.45))
    lp = D['loop']; heights = {}
    for t in D['tracks']:
        i = info[t['name']]; q = i['points']; n = len(q); arc = FD.arc_len(q); y = np.full(n, level)
        if t.get('under'):
            # under the Evanston tracks: the stretch within their bed (and `room` beyond its outer tracks), `clear_m` under their rails
            s, lat, k = ev.locate(q); sbl = ev.tracks[k, 3]; room = float(lp['room_m'])
            inb = (lat < room) & (lat > sbl - room)
            x = [j for j in range(1, n) if lat[j - 1] > 0 >= lat[j] and arc[j] > 0.3 * arc[-1]]      # where it passes under the northbound track: the stretch in the bed about that place
            if x:
                j0 = j1 = x[0]
                while j0 > 0 and inb[j0 - 1]: j0 -= 1
                while j1 < n - 1 and inb[j1 + 1]: j1 += 1
                inb = np.zeros(n, bool); inb[j0:j1 + 1] = True
            else: inb[:] = False
            if inb.any():
                a0, a1 = float(arc[inb].min()), float(arc[inb].max()); low = min(level, float(ev.height(q[inb]).min()) - float(lp['clear_m']))
                w = smooth(1 - np.maximum(0, np.maximum(a0 - arc, arc - a1)) / float(lp['ramp_m'])); y = level + (low - level) * w
                i['under'] = (a0, a1, low, float(s[inb].min()), float(s[inb].max()), float(ev.height(q[inb]).min()))
        for e, en in ((0, i['ends'][0]), (-1, i['ends'][1])):      # at a switch both tracks at one height
            if en is None: continue
            if en[1] is None: ye = float(ev.height(en[0][None])[0])
            else: c, d, j, u = nearest(en[0], laid[en[1]]); Y = heights[en[1]]; ye = float(Y[j] * (1 - u) + Y[j + 1] * u)
            dist = arc if e == 0 else arc[-1] - arc; w = smooth(1 - dist / LEVEL_EASE); y = y * (1 - w) + ye * w
        heights[t['name']] = y
        gq = ground(q); gq = np.where(np.isnan(gq), y - 0.45, gq)
        k, d = env['locate'](q)
        fl = np.full(n, YARD | LEVELLED, int); fl[(y - gq > 0.8) & (d < 30.0) & ~np.asarray(t.get('floor', True))] |= WALLED
        i['y'] = y; i['run'] = [q, y, fl, np.ones(n), [i['ends'][0] is not None, i['ends'][1] is not None], [3, 3], [0.0, 0.0]]
    return [info[t['name']]['run'] for t in D['tracks']], info, level

def add(runs, env):
    D = data(env['ROOT'])
    if D is None or env.get('ev') is None: return []
    out, info, level = lay(env, D)
    print('Howard yard (%s): %d tracks, %.0f m, on one level at %.2f m' % (FILE, len(out), sum(len(r_[0]) - 1 for r_ in out) * env['PITCH'], level))
    for nm, i in info.items():
        if 'under' in i: print('  %s passes under the Evanston tracks at s = %.0f to %.0f: its rails at %.2f m, theirs at %.2f m or more (%.2f m under them)' % (nm, i['under'][3], i['under'][4], i['under'][2], i['under'][5], i['under'][5] - i['under'][2]))
    return out

def spans(runs, env, own_ev):
    """the Evanston line's own track over the loop track and Chicago Avenue: on a span there as the main line sees it too
    (a line's own track is laid as fill for the other line; flags 1 and 512: a span, no bents). `own_ev`: is this run that line's own?"""
    D = data(env['ROOT'])
    if D is None or env.get('ev') is None or not D.get('evanston_bridge'): return 0
    a, b = float(D['evanston_bridge']['from']), float(D['evanston_bridge']['to']); n = 0
    for r in runs:
        if not own_ev(r): continue
        s, lat, k = env['ev'].locate(r[0]); m = (s >= a) & (s <= b) & (np.abs(lat - 0.0) < 12.0)
        if m.any(): r[2] = np.where(m, (np.asarray(r[2]) & ~WALLED) | STEEL | SPAN, r[2]); n += int(m.sum())
    return n

# ---- a dry run ----
def _env(root=ROOT):
    import freight_tracks as FT
    env, runs = FT._env(root); env['ev'] = _ev_files(root)
    from scipy.spatial import cKDTree
    tree = cKDTree(env['line']); env['locate'] = lambda q: tree.query(np.asarray(q, float).reshape(-1, 2))[::-1]
    env['ground'] = lambda q: np.full(len(q), np.nan)
    return env

def check(root=ROOT):
    import freight_tracks as FT
    D = data(root); env = _env(root); D.setdefault('level_m', D.get('level_check_m', 186.35))
    out, info, level = lay(env, D); ev = env['ev']
    own = FT._Own(env['line'], env['tracks'], env['rail_y'], env['tan'], env['right'], env['STEP'])
    print('%-10s %7s %-22s %-22s %19s %19s %15s' % ('track', 'length', 'leaves', 'ends on', 'from (Evanston s, lat)', 'to', 'rail'))
    faults = []
    for nm, i in info.items():
        t = i['track']; q = i['points']; y = i['y']; s, lat, k = ev.locate(q); sbl = ev.tracks[k, 3]
        mv = ['%s (%.2f m)' % (t[key], en[2]) if en is not None else 'a bumping post' for key, en in (('from', i['ends'][0]), ('to', i['ends'][1]))]
        gr = np.abs(np.diff(y)) / np.maximum(np.linalg.norm(np.diff(q, axis=0), axis=1), 1e-9)
        print('%-10s %6.0f m %-22s %-22s %9.0f %+7.1f   %9.0f %+7.1f   %6.2f..%6.2f  grade to %.1f%%' % (nm, (len(q) - 1) * env['PITCH'], mv[0][:22], mv[1][:22], s[0], lat[0], s[-1], lat[-1], y.min(), y.max(), 100 * gr.max()))
        # crossings of a track of either line: on the level (a fault), or under it (said, with the room)
        for which, f, hy in (('the Evanston northbound', lat, ev.height(q)), ('the Evanston southbound', lat - sbl, ev.height(q))):
            for c in FT._crossed(f, s, q) + [float(s[j]) for j in range(1, len(q)) if f[j - 1] * f[j] < 0 and min(abs(f[j - 1]), abs(f[j])) >= 0.3 and abs(f[j] - f[j - 1]) / max(float(np.linalg.norm(q[j] - q[j - 1])), 1e-9) >= 0.42]:
                j = int(np.argmin(np.abs(s - c))); dy = float(hy[j] - y[j])
                if dy < 4.5: faults.append('** %s crosses %s track on the level at s = %.0f (%.2f m under its rails) **' % (nm, which, c, dy))
                else: print('           passes under %s track at s = %.0f, %.2f m under its rails' % (which, c, dy))
        sm, lm, km = own.locate(q); sbm = env['tracks'][km, 3]
        cr = [c for T in (0.0, 1.0) for c in FT._crossed(lm - T * sbm, sm, q)]
        if cr: faults.append('** %s crosses one of the main line\'s two tracks on the level at s = %s **' % (nm, ', '.join('%.0f' % c for c in cr)))
        dm = np.minimum(np.abs(lm), np.abs(lm - sbm))
        if dm.min() < 8.0: print('           %.1f m from the main line\'s nearest track at its nearest (s = %.0f), its rails %.2f m over that track\'s' % (dm.min(), sm[int(dm.argmin())], y[int(dm.argmin())] - float(own.height(q[int(dm.argmin())][None])[0])))
    # no two nearer than a car's width away from a switch; no track through a platform
    from scipy.spatial import cKDTree
    names = list(info); n36 = 0
    for a in range(len(names)):
        pa = info[names[a]]['points']; ta = cKDTree(pa); aa = FD.arc_len(pa)
        for b in range(a + 1, len(names)):
            pb = info[names[b]]['points']; d, j = ta.query(pb); ab = FD.arc_len(pb); worst = None
            for i_ in np.nonzero(d < 3.6)[0]:
                e = min(aa[j[i_]], aa[-1] - aa[j[i_]], ab[i_], ab[-1] - ab[i_])
                if e > 45.0 and (worst is None or d[i_] < worst[0]): worst = (float(d[i_]), float(e))
            if worst: faults.append('** %s and %s come within %.1f m of one another %.0f m from the nearest switch **' % (names[a], names[b], worst[0], worst[1])); n36 += 1
    hit = FT.platform_clash(root, env, own, {nm: {'points': i['points']} for nm, i in info.items()})
    for st, nm, n, s0, s1, l0, l1 in hit: faults.append('** %s runs through a platform of %s: %d points, s %.0f to %.0f **' % (nm, st, n, s0, s1))
    dead = [nm for nm, i in info.items() if i['ends'][1] is None or i['ends'][0] is None]
    print('%d tracks, %.0f m; %d dead ends, each a bumping post (tools/build_branches.py: an end that meets nothing)' % (len(info), sum(len(i['points']) - 1 for i in info.values()) * env['PITCH'], len(dead)))
    for nm, i in info.items():
        if 'under' in i: print('%s under the Evanston tracks: within their bed for s = %.0f to %.0f (the bridge in the file: %.0f to %.0f); its rails at %.2f m, theirs %.2f m at the lowest there: %.2f m under them' % (nm, i['under'][3], i['under'][4], D['evanston_bridge']['from'], D['evanston_bridge']['to'], i['under'][2], i['under'][5], i['under'][5] - i['under'][2]))
    for f in faults: print(f)
    if not faults: print('no track crosses a track of either line on the level; none within 3.6 m of another away from a switch; none within 1.3 m of a platform')
    return info

if __name__ == '__main__':
    if '--check' in sys.argv: check()
    else: write_points()
