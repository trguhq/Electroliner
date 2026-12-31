"""Traffic goes on where its street goes on (0.2.96).

tools/build_scene.py joins the through streets end to end by name, and a vehicle that comes to the end of its path is
taken off and starts again at the other end. So wherever a street changes its name its traffic vanished in the middle of
the roadway, and other traffic appeared from nothing: 54 such places within 300 m of our track, one of them at the gates
of the crossing at 24.49 mi (the owner, 26 December 2026: "cars disappear at stopping gate on street").

join() puts that right for every street by one rule:

 - two paths whose ends meet and run straight on (within STRAIGHT) are one way for traffic, whatever the names; so are
   two that meet at a bend, where no other street comes in;
 - an end that still lies within SEEN of our track is carried on along the street as it is drawn, straight ahead (or
   round the bend, where nothing else comes in), piece by piece, until it is out of sight, or the street ends, or meets
   another at a T, or has other traffic already (where the two roadways of a divided street run together, the traffic of
   one of them still begins and ends: 15.2 mi, by Loyola station, is the nearest to our track).

only_on_streets() takes the traffic off where no street is drawn. A path is laid along the map's own line of a street, and pieces
of it may not be there: the street passes under a landmark (North Water Street ran on through the Wrigley Building's two halves:
the owner, 31 December 2026, "there are cars that go"; Congress Street through the La Salle Street Station), it lay on ground
made since 1950 (Foster Avenue, out on the lake), or it is out of the scene's reach, and the cars went on over the fields.

close_slits() mends the street itself: the map breaks a few streets by a gap of 1 to 7 m (nine on the main line, one of them
16 m from our track at 70.94 mi), and the roadway was drawn with that slit across it.

The pieces are the scene's own road list, so no vehicle is led where no street is drawn. A path is a list of (x, z, on a
bridge), a point every 8 m.
"""
import math
import numpy as np
from scipy.spatial import cKDTree

SEEN = 400.0            # metres from our track: beyond this an end is left where it is
STRAIGHT = 0.8          # the cosine of the widest turn that is still straight on (37 degrees)
BEND = -0.35            # and of the sharpest corner a street takes by itself (110 degrees)
MEET = 1.6              # ends this near one another are at one place
SLIT = 8.0              # two dead ends that face one another across less than this are one street
ON, OFF = 6.0, 12.0     # a path is on a street within ON of its middle; it has left the streets where it comes further than OFF from every one (a deck drawn a few metres to the side is still its street)
LEAST = 250.0           # a path shorter than this carries no traffic


def _out(q, head):
    """the way a line of points leaves by its head (or its tail), from its last 16 m or so"""
    q = np.asarray([(a[0], a[1]) for a in (q[:4] if head else q[-4:][::-1])], float)
    d = q[0] - q[-1]
    return d / max(float(np.hypot(*d)), 1e-9)


def _across(a, u, b, v):
    """do two dead ends, at a and b, running out as u and v, face one another across a slit? -> how nearly in line, or None"""
    g = np.asarray(b, float) - np.asarray(a, float); d = float(np.hypot(*g))
    if not 0.05 < d < SLIT: return None
    g = g / d; c = min(float(-(u @ v)), float(g @ u), float(-(g @ v)))
    return c if c > 0.9 else None


def only_on_streets(paths, kinds, streets, own, say=print):
    """the paths without what of them lies on no street: each cut there, and what is left of it dropped if it is shorter than LEAST.
    streets: the points of every street drawn; own(points): is each in the street our own track lies in (drawn with the track, not among them)"""
    T = cKDTree(np.vstack([a + (b - a) * np.linspace(0, 1, max(2, int(np.hypot(*(b - a)) / 3) + 1))[:, None] for q in streets for a, b in zip(q[:-1], q[1:])])); out, ks, off, cut = [], [], 0, 0
    for p, k in zip(paths, kinds):
        q = np.array([(a[0], a[1]) for a in p], float); d = np.where(own(q), 0.0, T.query(q)[0]); bad = d > ON; e = np.flatnonzero(np.diff(np.concatenate([[0], bad.astype(int), [0]])))
        for a, b in zip(e[::2], e[1::2]): bad[a:b] = d[a:b].max() > OFF
        if not bad.any(): out.append(p); ks.append(k); continue
        off += int(bad.sum()); cut += 1; e = np.flatnonzero(np.diff(np.concatenate([[0], (~bad).astype(int), [0]])))
        for a, b in zip(e[::2], e[1::2]):
            if np.hypot(*np.diff(q[a:b], axis=0).T).sum() >= LEAST: out.append(p[a:b]); ks.append(k)
    say('traffic taken off where no street is drawn: %.1f km of %d ways; %d ways before, %d now' % (off * 0.008, cut, len(paths), len(out)))
    return out, ks


def close_slits(roads, say=print):
    """roads: the scene's list (section, kind, flags, width, points); the points of a street that stops short of its own other half are carried on to it, in place"""
    E = [(i, e) for i, r in enumerate(roads) if r[1] <= 3 and not r[2] & 6 and len(r[4]) > 1 for e in (0, -1)]
    X = np.array([roads[i][4][e] for i, e in E], float); T = cKDTree(X); n = 0
    for a, b in sorted(T.query_pairs(SLIT), key=lambda t: float(np.hypot(*(X[t[0]] - X[t[1]])))):
        (i, e), (j, f) = E[a], E[b]
        if i == j or len(T.query_ball_point(X[a], 0.6)) > 1 or len(T.query_ball_point(X[b], 0.6)) > 1: continue
        def way(k, h): q = roads[k][4]; d = q[h] - q[1 if h == 0 else -2]; return d / max(float(np.hypot(*d)), 1e-9)
        if _across(X[a], way(i, e), X[b], way(j, f)) is None: continue
        roads[j][4][f] = roads[i][4][e]; X[b] = X[a]; n += 1
    say('slits in the streets closed: %d' % n)
    return n


def _even(q):
    """a line of points put every 8 m, as the paths' are"""
    out = [q[0]]
    for a, b in zip(q[:-1], q[1:]):
        l = math.hypot(b[0] - a[0], b[1] - a[1]); n = max(1, int(l / 8))
        for k in range(1, n + 1): out.append((a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n, b[2] or a[2]))
    return out


def _travelled(paths, pieces):
    """which pieces some path runs along: both ends and the middle within 6 m of the same path (of a short piece, within 0.4 of its length: one
    a street crosses at its corner has no traffic of its own by that)"""
    P = np.array([(a[0], a[1]) for p in paths for a in p], float); own = np.array([i for i, p in enumerate(paths) for a in p])
    last = np.array([k == len(p) - 1 for p in paths for k in range(len(p))]); T = cKDTree(P); out = np.zeros(len(pieces), bool)
    def by(q, tol):                                                          # the paths that pass q within tol
        o = set()
        for h in T.query_ball_point(q, tol + 8.5):
            for a in (h - 1, h):
                if a < 0 or last[a]: continue
                d = P[a + 1] - P[a]; t = min(max(float((q - P[a]) @ d) / max(float(d @ d), 1e-9), 0.0), 1.0)
                if float(np.hypot(*(P[a] + d * t - q))) < tol: o.add(own[a]); break
        return o
    for k, (kind, bridge, p) in enumerate(pieces):
        q = np.array([(v[0], v[1]) for v in p], float); l = np.hypot(*np.diff(q, axis=0).T); L = float(l.sum()); tol = min(6.0, 0.4 * L)
        c = np.concatenate([[0], np.cumsum(l)]); j = min(int(np.searchsorted(c, L / 2, side='right')) - 1, len(l) - 1)
        mid = q[j] + (q[j + 1] - q[j]) * ((L / 2 - c[j]) / max(l[j], 1e-9))
        on = by(mid, tol)
        if on: on &= by(q[0], tol)
        if on: on &= by(q[-1], tol)
        out[k] = bool(on)
    return out


def join(paths, kinds, pieces, away, keep=(), say=print):
    """paths, their kinds; pieces: (kind, bridge, points) of every street drawn; away(points) -> metres from our track;
    keep: places whose path ends are left alone (and whose path keeps its direction). -> the paths and kinds anew"""
    paths = [list(p) for p in paths]; kinds = list(kinds)
    keep = np.asarray(keep, float).reshape(-1, 2)
    def kept(a): return len(keep) > 0 and bool((np.hypot(keep[:, 0] - a[0], keep[:, 1] - a[1]) < 6).any())
    ends = np.array([(p[e][0], p[e][1]) for k, b, p in pieces for e in (0, -1)], float); tree = cKDTree(ends)
    def streets_at(a):                                                       # the pieces that come to a place: (piece, by its head?)
        return [(h // 2, h % 2 == 0) for h in tree.query_ball_point((a[0], a[1]), MEET)]
    # ---- ends that meet ----
    def meet():
        joined = 0
        while True:
            E = [(i, h) for i, p in enumerate(paths) if p for h in (True, False)]
            X = np.array([paths[i][0 if h else -1][:2] for i, h in E], float); T = cKDTree(X); best = []
            for a, b in T.query_pairs(SLIT):
                (i, hi), (j, hj) = E[a], E[b]
                if i == j or kept(X[a]) or kept(X[b]): continue
                u, v = _out(paths[i], hi), _out(paths[j], hj)
                if np.hypot(*(X[a] - X[b])) > MEET:                              # (a street the map breaks: close_slits)
                    c = _across(X[a], u, X[b], v)
                    if c is not None and len(streets_at(X[a])) <= 2 and len(streets_at(X[b])) <= 2: best.append((-c, i, hi, j, hj))
                    continue
                c = -float(u @ v); alone = len(streets_at(X[a])) <= 2
                if c > STRAIGHT or (alone and c > BEND): best.append((-c, i, hi, j, hj))
            if not best: return joined
            done = set()
            for c, i, hi, j, hj in sorted(best):                                 # the straightest first; each path once a round
                if i in done or j in done: continue
                done |= {i, j}
                if kept(paths[j][0]): i, hi, j, hj = j, hj, i, hi                 # (a path that must keep its start goes first, as it runs)
                A, B = paths[i], paths[j]
                if hi: A, B = (B if not hj else B[::-1]), A                       # the join is at A's head: B leads up to it
                else: B = B if hj else B[::-1]
                paths[i] = A + B[1:]; kinds[i] = min(kinds[i], kinds[j]); paths[j] = []; joined += 1
    joined = meet()
    # ---- ends in sight, carried on along the street ----
    used = _travelled(paths, pieces)                                         # a piece that has its traffic already
    longer = 0; metres = 0.0
    for i, p in enumerate(paths):
        if not p: continue
        for head in (True, False):
            if kept(p[0 if head else -1]): continue
            grew = 0.0
            while grew < 1500:
                a = p[0] if head else p[-1]
                if float(away(np.array([(a[0], a[1])]))[0]) > SEEN: break
                u = _out(p, head); at = streets_at(a); pick = None
                for k, by_head in at:
                    if used[k]: continue
                    q = pieces[k][2] if by_head else pieces[k][2][::-1]
                    q = [(float(v[0]), float(v[1]), bool(pieces[k][1])) for v in q]
                    if len(q) < 2: continue
                    c = float(-_out(q, True) @ u)
                    if (c > STRAIGHT or (len(at) <= 2 and c > BEND)) and (pick is None or c > pick[0]): pick = (c, k, q)
                if pick is None: break
                c, k, q = pick; used[k] = True; more = _even(q)
                grew += sum(math.hypot(n[0] - m[0], n[1] - m[1]) for m, n in zip(more[:-1], more[1:]))
                p = (more[::-1][:-1] + p) if head else (p + more[1:])
            if grew: longer += 1; metres += grew
        paths[i] = p
    joined += meet()                                                         # (two that were carried on to one place)
    say('traffic: %d paths joined to the one their street goes on as; %d ends in sight of the line carried on along their street, %.1f km' % (joined, longer, metres / 1000))
    keepers = [i for i, p in enumerate(paths) if p]
    return [paths[i] for i in keepers], [kinds[i] for i in keepers]
