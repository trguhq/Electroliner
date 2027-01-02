#!/usr/bin/env python3
"""The lines of the freight tracks of June 1950, drawn out from their measures on the model's own line.

tools/freight_tracks.py lays what data/nash_sidings_1950.json, data/pettibone_yard_1950.json and the other place files give:
each track a line of points (latitude, longitude). The points of the two big places are not typed in: they are drawn here from
a few measures (where a switch lies along our line, how far out a track runs, the radius of a curve), every one read off a
period air photograph or CERA Bulletin 107's track maps and given with its source in the place's file under "design". This
tool reads those measures and writes the points back into the same file:

    python3 tools/freight_design.py            # every place: writes the "points" of each track that has a "design"
    python3 tools/freight_design.py --check    # the same, written nowhere: says how far the points on file are from it
    python3 tools/freight_design.py data/chase_yard_1950.json      # (either way) the places named and no other

It reads build/route_line.npy, build/route_tracks.npy and build/route_meta.json and nothing else, takes a second, and is not
one of the scene's or the tracks' generators: run it again only when the route's own line has moved (the yard is laid from
our own tracks, as the Harrison Street yard is), then run tools/build_branches.py.

A track's design is a list of corners. Each is a place and, for an inner corner, the radius of the curve that rounds it:
    ["sl", s, lat]                 s metres along our line, lat metres to the right of our northbound track
    ["sl", s, "sb", d]             the same, d metres to the right of our southbound track
    ["on", "<track>", along]       the point `along` metres from the start of a track already drawn (negative: from its end)
    ["meet", "<track>", lat]       where a track already drawn (another railroad's, fixed on the map) passes lat metres to the right of our
    ["meet", "<track>", "sb", d]   northbound track, or d metres to the right of our southbound; with one more number, the point that many
                                   metres further along that track (negative: back towards its start). For a track of ours that runs beside
                                   our line and turns off along another railroad's: measured so, it keeps its distance from our line when the
                                   line is re-laid (a length along the other's track, "on", does not: Racine's interchange slewed across the
                                   southbound main when the line moved 10 m west, 29 December 2026)
    ["off", "<track>", along, d]   the same, d metres to its right
    ["xz", x, z]                   world metres (x east, z south)
    ["ll", lat, lon]
    ["run", s0, s1, lat0, lat1]    a length beside our line, following its curves: a point every 5 m from s0 to s1 (either way), lat0 metres to
    ["run", s0, s1, "sb", d0, d1]  the right of our northbound track at s0 and lat1 at s1 (or d0, d1 to the right of our southbound track)
    ["along", "<track>", a0, a1,   the same beside a track already drawn: a point every 5 m from a0 to a1 metres along it (either way), d0 metres
              d0, d1]              to its right at a0 and d1 at a1, going from the one to the other in an even S (from 0 to 4 over 70 m: a turnout)
A track may instead be "parallel": ["<track>", d], d metres to the right of a track already drawn for its whole length.
A place may have "axes": {"<name>": [[x, z], ...]}, lines in world metres that are no tracks and that its tracks are measured from ("on", "off"
and "along" take their names as they take a track's): a yard that lies along no line of ours (Chase Yard, Milwaukee).
A corner may carry "r": radius. The track runs straight from corner to corner and round each inner one on that radius, so a
turnout is drawn by putting the first inner corner a little way along the track it leaves. (A "run" is for a track that keeps
beside a curve of ours for some way: corners 300 m apart would cut the curve's chord, up to several metres inside it.)
"""
import json, math, os, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLACES = ['data/nash_sidings_1950.json', 'data/pettibone_yard_1950.json', 'data/oakton_interchange_1950.json',
          'data/racine_interchange_1950.json', 'data/northfield_team_yard_1950.json', 'data/freight_spurs_1950.json',
          # the side tracks the period air photographs have and the model lacked (29 December 2026; docs/DATA.md, "Sidings and passing tracks as on the period photographs")
          'data/dempster_layover_1950.json', 'data/deerpath_team_track_1950.json', 'data/great_lakes_tracks_1950.json',
          'data/edison_court_yard_1950.json', 'data/zion_tracks_1950.json', 'data/racine_quarry_1950.json',
          'data/chase_yard_1950.json',                                  # the Chicago & North Western's yard at Milwaukee (1 January 2027)
          'data/cnw_joins_1950.json']                                   # its Skokie branch south of the interchange, and the crossover at Valley (2 January 2027)


class Line:
    """our own line: a point s along it and lat to the right of the northbound track; and back"""
    def __init__(self, root=ROOT):
        self.meta = json.load(open(os.path.join(root, 'build/route_meta.json')))
        self.line = np.load(os.path.join(root, 'build/route_line.npy')); self.tracks = np.load(os.path.join(root, 'build/route_tracks.npy'))
        self.STEP = self.meta['step']; t = np.gradient(self.line, axis=0); self.tan = t / np.linalg.norm(t, axis=1)[:, None]
        self.right = np.stack([-self.tan[:, 1], self.tan[:, 0]], axis=1); self.cos = math.cos(math.radians(self.meta['lat0']))
    def at(self, s, lat=0.0):
        k = s / self.STEP; i = int(k); u = k - i
        return self.line[i] * (1 - u) + self.line[i + 1] * u + (self.right[i] * (1 - u) + self.right[i + 1] * u) * lat
    def sb(self, s): return float(self.tracks[int(round(s / self.STEP)), 3])
    def dir(self, s):
        k = s / self.STEP; i = int(k); u = k - i; t = self.tan[i] * (1 - u) + self.tan[i + 1] * u
        return t / np.linalg.norm(t)
    def where(self, p):
        """a world point as s along our line and lat to the right of the northbound track"""
        if not hasattr(self, '_tree'):
            from scipy.spatial import cKDTree
            self._tree = cKDTree(self.line)
        i = int(self._tree.query(p)[1]); v = np.asarray(p, float) - self.line[i]; return i * self.STEP + float(v @ self.tan[i]), float(v @ self.right[i])
    def proj(self, lat, lon): return np.array([math.radians(lon - self.meta['lon0']) * self.meta['RN'] * self.cos, -math.radians(lat - self.meta['lat0']) * self.meta['RM']])
    def unproj(self, p): return (self.meta['lat0'] + math.degrees(-p[1] / self.meta['RM']), self.meta['lon0'] + math.degrees(p[0] / (self.meta['RN'] * self.cos)))


def arc_len(p): return np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
def at_along(p, d):
    """the point d metres along a polyline (from its end if negative), and its direction there"""
    a = arc_len(p)
    if d < 0: d = a[-1] + d
    d = min(max(d, 0.0), a[-1]); i = int(np.clip(np.searchsorted(a, d, side='right') - 1, 0, len(p) - 2))
    u = (d - a[i]) / max(a[i + 1] - a[i], 1e-9); t = p[i + 1] - p[i]
    return p[i] + t * u, t / max(np.linalg.norm(t), 1e-9)

NOTES = []          # what fillet() had to give way on, for main() to say
def fillet(V, R, step=2.5):
    """the polyline through the corners V with each inner corner rounded on its radius R[i] (0: left sharp), a point every `step`"""
    V = [np.asarray(v, float) for v in V]; out = [V[0]]; prev_end = V[0]
    for i in range(1, len(V) - 1):
        a, b, c = prev_end, V[i], V[i + 1]
        d1 = b - a; l1 = np.linalg.norm(d1); d2 = c - b; l2 = np.linalg.norm(d2)
        if l1 < 1e-6 or l2 < 1e-6 or not R[i]: out.append(b); prev_end = b; continue
        d1 /= l1; d2 /= l2; cosd = float(np.clip(d1 @ d2, -1, 1)); delta = math.acos(cosd)
        if delta < 1e-4: out.append(b); prev_end = b; continue
        T = R[i] * math.tan(delta / 2)
        room = min(l1, l2 * (1.0 if i == len(V) - 2 else 0.5))
        if T > room + 1e-6:
            # (the measures are along our own line: where that has been re-laid a corner may turn a little more than it did and its
            # curve no longer fit the straight it was given. Within a quarter the curve is drawn on the largest radius that fits, and
            # said; beyond that the design itself is wrong)
            if T > room * 1.34: raise ValueError('corner %d: a curve of %.0f m needs %.1f m of straight, there are %.1f and %.1f' % (i, R[i], T, l1, l2))
            NOTES.append('corner %d: its curve of %.0f m drawn on %.0f m, the straight being %.1f m for the %.1f m it needs' % (i, R[i], R[i] * room / T * 0.999, room, T))
            R = list(R); R[i] = R[i] * room / T * 0.999; T = R[i] * math.tan(delta / 2)
        p1 = b - d1 * T; p2 = b + d2 * T
        sgn = 1.0 if d1[0] * d2[1] - d1[1] * d2[0] > 0 else -1.0                  # turning towards its right (x east, z south) or its left
        n1 = np.array([-d1[1], d1[0]]) * sgn; ctr = p1 + n1 * R[i]
        n = max(2, int(R[i] * delta / step) + 1)
        for j in range(n + 1):
            th = delta * j / n; v = p1 - ctr
            cs, sn = math.cos(th * sgn), math.sin(th * sgn)
            out.append(ctr + np.array([v[0] * cs - v[1] * sn, v[0] * sn + v[1] * cs]))
        prev_end = p2
    out.append(V[-1])
    p = np.array(out); keep = np.concatenate([[True], np.linalg.norm(np.diff(p, axis=0), axis=1) > 1e-6]); p = p[keep]
    a = arc_len(p); n = max(2, int(round(a[-1] / step)) + 1); t = np.linspace(0, a[-1], n)
    return np.stack([np.interp(t, a, p[:, 0]), np.interp(t, a, p[:, 1])], axis=1)

def corner(L, done, c):
    k = c[0]
    if k == 'sl': return L.at(c[1], L.sb(c[1]) + c[3]) if c[2] == 'sb' else L.at(c[1], c[2])
    if k == 'on': return at_along(done[c[1]], c[2])[0]
    if k == 'off': p, t = at_along(done[c[1]], c[2]); return p + np.array([-t[1], t[0]]) * c[3]
    if k == 'meet':
        q = done[c[1]]; sb = c[2] == 'sb'; want = float(c[3] if sb else c[2]); more = float(c[4] if sb and len(c) > 4 else c[3] if not sb and len(c) > 3 else 0.0)
        w = [L.where(v) for v in q]; f = np.array([lat - (L.sb(s) if sb else 0.0) - want for s, lat in w]); far = np.array([abs(lat) for s, lat in w]); a = arc_len(q)
        x = [j for j in range(len(q) - 1) if f[j] * f[j + 1] <= 0 and max(far[j], far[j + 1]) < 60]
        if not x: raise ValueError('%s does not pass %.2f m beside our %s track' % (c[1], want, 'southbound' if sb else 'northbound'))
        j = min(x, key=lambda j: far[j]); u = f[j] / (f[j] - f[j + 1]) if f[j] != f[j + 1] else 0.0
        return at_along(q, max(a[j] + (a[j + 1] - a[j]) * u + more, 0.0))[0]
    if k == 'xz': return np.array(c[1:3], float)
    if k == 'll': return L.proj(c[1], c[2])
    raise ValueError(k)

def draw(L, place, done=None):
    """every designed track of a place as world points, in the order given (a track may be drawn from one before it)"""
    done = {} if done is None else done
    for nm, q in place.get('axes', {}).items(): done[nm] = np.array(q, float)
    for t in place['tracks']:
        if 'parallel' in t:                                  # beside a track already drawn, d metres to its right all the way
            q = done[t['parallel'][0]]; tq = np.gradient(q, axis=0); tq /= np.linalg.norm(tq, axis=1)[:, None]
            done[t['name']] = q + np.stack([-tq[:, 1], tq[:, 0]], axis=1) * float(t['parallel'][1]); continue
        if 'design' not in t:
            if t.get('points'): done[t['name']] = np.array([L.proj(a, b) for a, b in t['points']])
            continue
        V = []; R = []
        for c in t['design']:
            c = list(c); r = 0.0
            if isinstance(c[-1], dict): r = float(c[-1].get('r', 0)); c = c[:-1]
            if c[0] == 'run':                               # beside our line, following it: a corner every 5 m, none of them rounded
                sb = c[3] == 'sb'; s0, s1 = float(c[1]), float(c[2]); l0, l1 = (float(c[4]), float(c[5])) if sb else (float(c[3]), float(c[4]))
                n = max(1, int(round(abs(s1 - s0) / 5.0)))
                for j in range(n + 1):
                    u = j / n; s = s0 + (s1 - s0) * u; V.append(L.at(s, (L.sb(s) if sb else 0.0) + l0 + (l1 - l0) * u)); R.append(0.0)
                continue
            if c[0] == 'along':                             # beside a track already drawn, following it
                a0, a1, d0, d1 = (float(v) for v in c[2:6]); n = max(1, int(round(abs(a1 - a0) / 5.0)))
                for j in range(n + 1):
                    u = j / n; V.append(corner(L, done, ['off', c[1], a0 + (a1 - a0) * u, d0 + (d1 - d0) * u * u * (3 - 2 * u)])); R.append(0.0)
                continue
            V.append(corner(L, done, c)); R.append(r)
        done[t['name']] = fillet(V, R)
    return done

FOUL = 3.3; LEAD = 90.0     # nearer than FOUL to a main track's middle a train on it is struck; a turnout has cleared it LEAD along the track from its switch (either end of a track is one, or a stub's end)
def foul(L, p):
    """where a drawn track runs along one of our main tracks within FOUL of its middle, away from the switch it leaves or joins it by: the faults, in words"""
    w = np.array([L.where(q) for q in p]); a = arc_len(p); d = np.gradient(p, axis=0); d /= np.maximum(np.linalg.norm(d, axis=1), 1e-9)[:, None]
    along = np.array([abs(float(d[i] @ L.dir(min(max(w[i, 0], 0.0), (len(L.line) - 2) * L.STEP)))) > 0.94 for i in range(len(p))]); out = []
    for name, off in (('northbound', w[:, 1]), ('southbound', w[:, 1] - np.array([L.sb(min(max(s, 0.0), (len(L.line) - 2) * L.STEP)) for s in w[:, 0]]))):
        bad = along & (np.abs(off) < FOUL) & (a > LEAD) & (a < a[-1] - LEAD)
        if bad.any(): i = np.flatnonzero(bad); out.append('runs within %.1f m of the %s main for %.0f m, about s = %.0f to %.0f m, away from its switch' % (float(np.abs(off[i]).min()), name, len(i) * float(a[-1]) / max(len(p) - 1, 1), w[i, 0].min(), w[i, 0].max()))
    return out

def main():
    L = Line(); check = '--check' in sys.argv; faults = []; named = [a for a in sys.argv[1:] if not a.startswith('--')]
    for f in PLACES:
        if named and f not in named: continue
        fn = os.path.join(ROOT, f)
        if not os.path.exists(fn): continue
        place = json.load(open(fn)); done = draw(L, place); worst = 0.0; n = 0
        for t in place['tracks']:
            if 'design' not in t and 'parallel' not in t: continue
            p = done[t['name']]; new = [[round(v, 7) for v in L.unproj(q)] for q in p]; n += 1
            if t.get('points'):
                old = np.array([L.proj(a, b) for a, b in t['points']])
                worst = max(worst, float(np.abs(arc_len(old)[-1] - arc_len(p)[-1])), float(np.linalg.norm(old[0] - p[0])), float(np.linalg.norm(old[-1] - p[-1])))
            t['points'] = new
        g = place.get('ground')
        if g and g.get('poly_design'): g['poly'] = [[round(v, 7) for v in L.unproj(corner(L, done, list(c)))] for c in g['poly_design']]
        print('%-38s %2d tracks drawn, %5.0f m; the points on file were within %.2f m of these' % (f, n, sum(arc_len(done[t['name']])[-1] for t in place['tracks'] if 'design' in t or 'parallel' in t), worst))
        for t in place['tracks']:                              # a track that runs along ours keeps clear of both main tracks, but for the turnout it leaves one by
            if 'design' not in t and 'parallel' not in t: continue
            for q in foul(L, done[t['name']]): print('error: %s, %s: %s' % (f, t['name'], q)); faults.append(q)
        for q in NOTES: print('    ' + q)
        del NOTES[:]
        if not check:
            with open(fn, 'w') as o: json.dump(place, o, indent=1); o.write('\n')
    if faults: sys.exit('%d designed tracks foul a main track: the design leans on a place that the line has moved away from (see "meet" above)' % len(faults))

if __name__ == '__main__':
    main()
