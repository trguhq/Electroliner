#!/usr/bin/env python3
"""The freight trains' movements between a standing place in a yard and the main line, as lines a train can be run along.

data/freight_moves_1950.json names each move and gives it as legs; a leg is a chain of pieces of track, in the order the
train's LEADING end passes over them:
    ["main", "N" | "S", from, to]      our northbound or southbound track between two places along the line (metres)
    ["track", "<name>", from, to]      a freight track of tools/freight_tracks.py (the places' files under data/), between two
                                       distances along it from its first point; "start" and "end" are its ends, and
                                       {"s": metres} the point of it abreast of that place of our line
    ["existing", from_s, to_s]         a crossover the model already has (tools/cera_tracks.py), read from src/gen/branches.cpp:
                                       the one with an end at from_s, run towards its end at to_s
"join" in place of a from or to: where the piece before it ends, or the piece after it begins (a switch).

    python3 tools/build_freight_moves.py            # writes src/gen/freight_moves.cpp
    python3 tools/build_freight_moves.py --report   # the same, and prints each move's figures

Reads the places' files (through tools/freight_tracks.py's own laying function, so these are the centre lines
tools/build_branches.py lays), the route's files (build/route_*.npy, .json, .csv) and src/gen/branches.cpp: for the
crossovers the model already has, and for these tracks themselves once tools/build_branches.py has generated them (it
redraws the first 24 m of a track at a switch, moving points by up to 0.2 m; the moves then take the points as generated).
Takes a second; touches nothing but the file it writes. It is not one of the scene's or the tracks' generators and may be
run at any time; run it again after tools/build_branches.py, and whenever a place's file or the route changes.

A freight track's line is its laid points (7.62 m apart) with one point put between each pair on the curve the world draws
through them (src/world.cpp: at each point heading for the next from the one before), so a train run along these points
rides the rails as drawn. Main-line pieces are the route's own stations (5 m apart) and the points midway: the northbound track is the route's
line, the southbound its offset to the left (build/route_tracks.npy, column 3), as src/nsl.cpp train_track() has them.
Pieces meet exactly: where a track leaves another, the first point of the one is the last point of the other.
"""
import json, math, os, re, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import freight_tracks as FT

MILE = 1609.344
JOIN_TOL = 0.12          # how far apart two pieces may be found before they are made to meet (the sag of a 7.62 m chord on the tightest curve laid)


def _arc(p): return np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p[:, :2], axis=0), axis=1))])

def _dense(q, y):
    """the laid points with one more between each pair, on the curve the world draws (a cubic through the points, at each
    heading for the next from the one before); rows x, z, y"""
    n = len(q); out = []
    for i in range(n - 1):
        a, b = q[i], q[i + 1]
        m1 = (b - q[i - 1]) * 0.5 if i > 0 else (b - a)
        m2 = (q[i + 2] - a) * 0.5 if i + 2 < n else (b - a)
        out.append([a[0], a[1], y[i]])
        u = 0.5; u2 = u * u; u3 = u2 * u
        p = a * (2 * u3 - 3 * u2 + 1) + m1 * (u3 - 2 * u2 + u) + b * (-2 * u3 + 3 * u2) + m2 * (u3 - u2)
        out.append([p[0], p[1], (y[i] + y[i + 1]) * 0.5])
    out.append([q[-1][0], q[-1][1], y[-1]])
    return np.array(out)

def _cut(P, a0, a1):
    """the polyline P (rows x, z, ...) from a0 to a1 metres along it (reversed if a0 > a1), its ends put in exactly"""
    rev = a0 > a1; lo, hi = (a1, a0) if rev else (a0, a1)
    a = _arc(P); lo = max(lo, 0.0); hi = min(hi, a[-1])
    def at(d):
        i = int(np.clip(np.searchsorted(a, d, side='right') - 1, 0, len(P) - 2)); u = (d - a[i]) / max(a[i + 1] - a[i], 1e-9); return P[i] + (P[i + 1] - P[i]) * u
    mid = P[(a > lo + 0.05) & (a < hi - 0.05)]
    out = np.vstack([at(lo)[None], mid, at(hi)[None]])
    return out[::-1] if rev else out

def _along_of(P, pt):
    """how far along the polyline P the point of it nearest pt lies, and how far pt is from it"""
    c, d, i, u = FT._nearest(np.asarray(pt, float)[:2], P[:, :2]); a = _arc(P); return float(a[i] + (a[i + 1] - a[i]) * u), d


class World:
    def __init__(self, root=ROOT):
        self.env, self.runs = FT._env(root); _, self.info = FT.lay(self.env, self.runs)
        e = self.env; self.line, self.tracks, self.rail, self.right, self.STEP = e['line'], e['tracks'], e['rail_y'], e['right'], e['STEP']
        self.own = FT._Own(e['line'], e['tracks'], e['rail_y'], e['tan'], e['right'], e['STEP'])
        # the side tracks as last generated: for the model's own crossovers, and for these tracks once they are generated
        src = open(os.path.join(root, 'src/gen/branches.cpp')).read(); i = src.index('BRANCH_RAILS_MAIN[] = {'); j = src.index('};', i)
        A = np.array([[float(a) for a in r] for r in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\}', src[i:j])])
        # The builder redraws the first 24 m of a track at a switch as a cubic of its own ("switches are curves"), which moves
        # these tracks' points by up to 0.2 m there. So once a track is in the generated file (every one of its laid points has
        # a generated point within 0.6 m), its points are taken as generated: the same points, where the world draws them.
        from scipy.spatial import cKDTree
        tree = cKDTree(A[:, :2]); self.dense = {}; self.generated = {}
        for nm, inf in self.info.items():
            q = np.asarray(inf['points'], float); y = np.asarray(inf['y'], float); d, k = tree.query(q)
            if (d < 0.6).all(): self.generated[nm] = float(d.max()); q = A[k][:, :2]; y = A[k][:, 2]
            self.dense[nm] = _dense(q, y)
        self.chains = []; cur = []
        for n, r in enumerate(A):
            cur.append(n)
            if int(r[3]) != n + 1:
                if 2 <= len(cur) <= 24: self.chains.append(A[cur][:, [0, 1, 2]])
                cur = []
    def main_pt(self, which, s):
        k = s / self.STEP; i = int(min(max(k, 0), len(self.line) - 2)); u = k - i
        lat = 0.0 if which == 'N' else float(self.tracks[i, 3] * (1 - u) + self.tracks[i + 1, 3] * u)
        p = self.line[i] * (1 - u) + self.line[i + 1] * u + (self.right[i] * (1 - u) + self.right[i + 1] * u) * lat
        return np.array([p[0], p[1], self.rail[i] * (1 - u) + self.rail[i + 1] * u])
    def main(self, which, s0, s1):
        lo, hi = min(s0, s1), max(s0, s1)
        h = self.STEP / 2                                         # the route's stations and the points midway (2.5 m: the outer track of a curve is longer than the line)
        ss = [lo] + [float(v) for v in np.arange(math.floor(lo / h + 1) * h, hi - 0.05, h) if v > lo + 0.05] + [hi]
        P = np.array([self.main_pt(which, s) for s in ss])
        return P[::-1] if s0 > s1 else P
    def s_of(self, pt): return float(self.own.locate(np.asarray(pt, float)[:2])[0][0])
    def existing(self, s_from, s_to):
        best = None
        for c in self.chains:
            s, lat, k = self.own.locate(c[:, :2])
            if abs(lat).max() > 6.0: continue
            for end, far in ((0, -1), (-1, 0)):
                d = abs(s[end] - s_from) + abs(s[far] - s_to)
                if best is None or d < best[0]: best = (d, c if end == 0 else c[::-1])
        if best is None or best[0] > 30.0: raise ValueError('no crossover of the model found from s %.0f to s %.0f' % (s_from, s_to))
        c = best[1]; return _dense(c[:, :2], c[:, 2])

def _spec_ends(W, piece):
    """the two ends of a piece where they are given outright (None where they are "join")"""
    kind = piece[0]; out = [None, None]
    if kind == 'main':
        for e in (0, 1):
            if piece[2 + e] != 'join': out[e] = W.main_pt(piece[1], float(piece[2 + e]))
    elif kind == 'track':
        P = W.dense[piece[1]]; a = _arc(P)
        for e in (0, 1):
            v = piece[2 + e]
            if v == 'join': continue
            out[e] = P[0] if v == 'start' else P[-1] if v == 'end' else P[int(np.argmin(np.abs(W.own.locate(P[:, :2])[0] - float(v['s']))))] if isinstance(v, dict) else _cut(P, float(v), float(v))[0]
    elif kind == 'existing':
        P = W.existing(float(piece[1]), float(piece[2])); out = [P[0], P[-1]]
    else: raise ValueError(kind)
    return out

def leg_points(W, path, what):
    """the points of a leg: rows x, z, y, s, on"""
    ends = [_spec_ends(W, p) for p in path]; rows = []; prev_end = None
    for i, piece in enumerate(path):
        a = ends[i][0] if ends[i][0] is not None else prev_end
        b = ends[i][1] if ends[i][1] is not None else (ends[i + 1][0] if i + 1 < len(path) else None)
        if a is None or b is None: raise ValueError('%s: piece %d (%s) has an end that joins nothing given' % (what, i, piece))
        kind = piece[0]
        if kind == 'main':
            P = W.main(piece[1], W.s_of(a), W.s_of(b)); on = 1 if piece[1] == 'N' else 2
        elif kind == 'track':
            D = W.dense[piece[1]]; a0, d0 = _along_of(D, a); a1, d1 = _along_of(D, b)
            if max(d0, d1) > JOIN_TOL: raise ValueError('%s: piece %d (%s) is %.2f m from where it should join' % (what, i, piece[1], max(d0, d1)))
            P = _cut(D, a0, a1); on = 0
        else:
            P = W.existing(float(piece[1]), float(piece[2])); on = 0
        # the piece's ends are the joints themselves, so that the move is one unbroken line
        for e, pt in ((0, a), (-1, b)):
            gap = float(np.linalg.norm(P[e, :2] - pt[:2]))
            if gap > JOIN_TOL: raise ValueError('%s: piece %d (%s) ends %.2f m from the joint' % (what, i, piece, gap))
            P[e] = pt
        s = W.own.locate(P[:, :2])[0]
        blk = np.column_stack([P[:, 0], P[:, 1], P[:, 2], s, np.full(len(P), on)])
        if rows and np.linalg.norm(rows[-1][-1, :2] - blk[0, :2]) < 1e-6: rows[-1][-1, 4] = max(rows[-1][-1, 4], blk[0, 4]); blk = blk[1:]      # (a switch in a main track is a point of that main)
        rows.append(blk); prev_end = b
    R = np.vstack(rows)
    step = np.linalg.norm(np.diff(R[:, :2], axis=0), axis=1)
    if step.max() > 5.0 + 1e-6: raise ValueError('%s: two points %.2f m apart' % (what, step.max()))
    keep = np.concatenate([[True], step > 1e-4]); return R[keep]

def build(root=ROOT, report=False):
    W = World(root); spec = json.load(open(os.path.join(root, 'data/freight_moves_1950.json')))
    pts = []; legs = []; moves = []; rep = []
    for m in spec['moves']:
        first_leg = len(legs); total = 0.0; lines = []
        for li, leg in enumerate(m['legs']):
            R = leg_points(W, leg['path'], '%s, leg %d' % (m['name'], li + 1)); L = float(_arc(R)[-1]); total += L
            legs.append((len(pts), len(R), int(leg['dir']))); pts.extend(R.tolist())
            T = float(spec['train_length']); a = _arc(R); i0 = int(np.searchsorted(a, min(T, L)))
            lines.append((li + 1, int(leg['dir']), L, R, i0))
        moves.append((m['name'], first_leg, len(m['legs']), total)); rep.append((m, total, lines))
    with open(os.path.join(root, 'src/gen/freight_moves.cpp'), 'w') as f:
        f.write('// Generated by tools/build_freight_moves.py from data/freight_moves_1950.json and the freight tracks\' files: do not edit.\n'
                '// The freight trains\' movements between a yard and the main line (src/freight_moves.h): the points of each leg in the\n'
                '// order the train\'s leading end passes them, no more than 5 m apart: x, top of rail, z (world metres), the place along\n'
                '// our line abreast of it, and whether it lies on our northbound track (1), our southbound (2) or neither (0).\n'
                '#include "../freight_moves.h"\n')
        f.write('extern const FreightMovePt FREIGHT_MOVE_PTS[] = {\n')
        for i in range(0, len(pts), 4):
            f.write('    ' + ' '.join('{%.3ff, %.3ff, %.3ff, %.2ff, %d},' % (p[0], p[2], p[1], p[3], int(p[4])) for p in pts[i:i + 4]) + '\n')
        f.write('};\nextern const FreightLeg FREIGHT_LEGS[] = {' + ', '.join('{%d, %d, %d}' % l for l in legs) + '};\n')
        f.write('extern const FreightMove FREIGHT_MOVES[] = {\n' + ''.join('    {"%s", %d, %d, %.1ff},\n' % mv for mv in moves) + '};\n')
        f.write('extern const int FREIGHT_NMOVE_PTS = %d, FREIGHT_NLEGS = %d, FREIGHT_NMOVES = %d;\n' % (len(pts), len(legs), len(moves)))
    print('src/gen/freight_moves.cpp: %d moves, %d legs, %d points, %.0f m' % (len(moves), len(legs), len(pts), sum(mv[3] for mv in moves)))
    used = sorted(set(p[1] for m in spec['moves'] for leg in m['legs'] for p in leg['path'] if p[0] == 'track'))
    gen = [nm for nm in used if nm in W.generated]
    print('freight tracks the moves run over: %d; taken as generated (src/gen/branches.cpp): %d%s' % (len(used), len(gen), ', which lie up to %.2f m from where they were laid' % max(W.generated[nm] for nm in gen) if gen else
          ' (not generated yet: laid by tools/freight_tracks.py; run this again after tools/build_branches.py)' if not gen else ''))
    if gen and len(gen) < len(used): print('  ** not found as generated: %s **' % ', '.join(nm for nm in used if nm not in W.generated))
    if report:
        T = float(spec['train_length'])
        for m, total, lines in rep:
            print('\n%s (trains %s): %.0f m in %d leg%s' % (m['name'], ', '.join(str(t) for t in m['trains']), total, len(lines), '' if len(lines) == 1 else 's'))
            for li, d, L, R, i0 in lines:
                a = _arc(R); on = R[:, 4].astype(int)
                def where(i): return 's %.0f (%.2f mi) %s' % (R[i, 3], R[i, 3] / MILE, ('on the northbound main', 'on the southbound main')[on[i] - 1] if on[i] else 'off the main')
                print('  leg %d, %s, %.0f m: a %.0f m train\'s front starts at %s and ends at %s' % (li, 'locomotive leading' if d > 0 else 'backing, caboose leading', L, T, where(i0), where(len(R) - 1)))
                ch = np.nonzero(np.diff(on) != 0)[0]
                print('    ' + '; '.join('%s at %.0f m (s %.0f)' % ('leaves the %s main' % ('northbound', 'southbound')[on[i] - 1] if on[i] else 'joins the %s main' % ('northbound', 'southbound')[on[i + 1] - 1], a[i + 1] if on[i] == 0 else a[i], R[i + (1 if on[i] == 0 else 0), 3]) for i in ch))
                # level crossings of our other track: a point off the main whose lateral place passes through a main track's
                s_, lat_, k_ = W.own.locate(R[:, :2]); sb = W.tracks[k_, 3]
                for code_, nm_, tl in ((1, 'northbound', np.zeros(len(R))), (2, 'southbound', sb)):
                    x = np.nonzero(((lat_ - tl)[:-1] * (lat_ - tl)[1:] < 0) & (on[:-1] == 0) & (on[1:] == 0))[0]
                    sw = [a[i] for i in ch if code_ in (on[i], on[i + 1])]                    # (not where it is only leaving or joining that track)
                    for i in x:
                        if all(abs(a[i] - w) > 20.0 for w in sw): print('    crosses our %s track on the level at %.0f m (s %.0f)' % (nm_, a[i], s_[i]))
                step = np.linalg.norm(np.diff(R[:, :2], axis=0), axis=1); g = np.abs(np.diff(R[:, 2])) / np.maximum(step, 1e-6)
                print('    points %d, at most %.2f m apart; rails %.2f to %.2f m, steepest %.2f%%' % (len(R), step.max(), R[:, 2].min(), R[:, 2].max(), 100 * g.max()))
    return W, rep

if __name__ == '__main__':
    build(report='--report' in sys.argv)
