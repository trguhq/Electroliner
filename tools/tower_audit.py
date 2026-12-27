#!/usr/bin/env python3
"""The high-tension towers of the generated scene, audited by figures.

Reads the tower list the scene builder wrote (`SceneTower { x, z, next, sec, flags }` in src/gen/scene_*.cpp; flags 1 a
tower of the strip that carries a catenary bridge, 2 its place ASSUMED, 4 a take-off gantry in a substation) and lists,
with miles along the line and metres to the right of the track:

  A   two towers at one place
  B   two towers nearer each other than two can stand side by side (SIDE; tools/build_scene.py's HT_SIDE)
  C   pairs between that and the distance the company's cross-section draws between its two tower lines (DRAWN): true
  D   a span between two towers under MIN_SPAN (to a yard's gantry: true)
  E   a span over LONG_SPAN (on the strip a tower left out where none could stand; on the map's lines the map's own)
  F   a span from a tower of the strip to one of another line
  G   a span across our track
  H   a line's last tower that is not at a gantry (its wires end in the air; true where it is out of sight), and a tower with no span at all
  J   a tower where three spans or more meet
  K   a 200 m section with more than four towers within 100 m of the track (two lines account for four)

A, B, D, F, a line's own H and K are faults: the builder's rules ("a junction's own supports are not the line's towers")
leave none, and the tool ends with status 1 if it finds one. The rest are listed to be read.

  python3 tools/tower_audit.py            the main line (LINE=evanston: that line's scene)
  python3 tools/tower_audit.py -q         the counts only"""
import os, re, sys, math, collections
import numpy as np
from scipy.spatial import cKDTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINE = os.environ.get('LINE', '')
SIDE, DRAWN, MIN_SPAN, LONG_SPAN = 13.7, 18.4, 60.0, 228.6
OUT_OF_SIGHT = 2500.0      # m from the track: a line is not followed further than it can be made out


def towers_of(path):
    s = open(path).read(); i = s.index('static const SceneTower towers[]'); j = s.index('};', i)
    t = [(float(a), float(b), int(c), int(d), int(e)) for a, b, c, d, e in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (\d+)\}', s[i:j])]
    return [u for u in t if u[3] >= 0]                      # (the list ends with a row of section -1)


def audit(T, line, verbose=True, out=sys.stdout):
    """prints the lists; returns the number of faults"""
    if not T: print('no towers', file=out); return 0
    P = np.array([t[:2] for t in T]); tree = cKDTree(P); lt = cKDTree(line)
    def s_lat(q):
        d, k = lt.query(q); t = line[min(k + 1, len(line) - 1)] - line[max(k - 1, 0)]; t = t / np.linalg.norm(t)
        return k * 5.0 + float((q - line[k]) @ t), float((q - line[k]) @ np.array([-t[1], t[0]]))
    SL = [s_lat(p) for p in P]
    mi = lambda k: '%6.2f mi %+5.0f m' % (SL[k][0] / 1609.344, SL[k][1])
    kind = lambda k: 'gantry' if T[k][4] & 4 else 'strip' if T[k][4] & 1 else 'line'
    adj = collections.defaultdict(set)
    for k, t in enumerate(T):
        if t[2] >= 0: adj[k].add(t[2]); adj[t[2]].add(k)
    L = collections.OrderedDict(); fault = set()
    def rec(key, text, bad=False):
        L.setdefault(key, []).append(text)
        if bad: fault.add(key)
    for a, b in sorted(tree.query_pairs(DRAWN)):
        d = float(np.linalg.norm(P[a] - P[b])); ks = sorted([kind(a), kind(b)]); txt = '%s  %d and %d, %.1f m apart (%s, %s)' % (mi(a), a, b, d, ks[0], ks[1])
        if d < 0.5: rec('A  two towers at one place', txt, True)
        elif d < SIDE - 0.2:                                # (the list is written to 0.1 m: a tower set out to SIDE exactly may read a little under)
            if 'gantry' in ks: rec('B0 a tower within %.1f m of a yard\'s gantry (true)' % SIDE, txt)
            else: rec('B  two towers within %.1f m of each other' % SIDE, txt, True)
        else: rec('C  two towers %.1f to %.1f m apart (true: nearer than the cross-section draws its two lines)' % (SIDE, DRAWN), txt)
    for k, t in enumerate(T):
        if t[2] < 0: continue
        n = t[2]; d = float(np.linalg.norm(P[k] - P[n])); ks = sorted([kind(k), kind(n)]); txt = '%s  %d to %d, %.0f m (%s, %s)' % (mi(k), k, n, d, ks[0], ks[1])
        if d < MIN_SPAN:
            if 'gantry' in ks: rec('D0 a span under %d m to a yard\'s gantry (true)' % MIN_SPAN, txt)
            elif d >= 0.5: rec('D  a span under %d m between two towers' % MIN_SPAN, txt, True)
        if d > LONG_SPAN: rec('E  a span over %.0f m (%s)' % (LONG_SPAN, 'the strip: a tower left out where none could stand' if ks == ['strip', 'strip'] else 'the map\'s lines'), txt)
        if ks == ['line', 'strip']: rec('F  a span from the strip\'s tower to another line\'s', txt, True)
        if 'gantry' not in ks and SL[k][1] * SL[n][1] < 0 and max(abs(SL[k][1]), abs(SL[n][1])) < 600 and abs(SL[k][0] - SL[n][0]) < 600:
            rec('G  a span across our track', txt + ', %+.0f to %+.0f m' % (SL[k][1], SL[n][1]))
    for k in range(len(T)):
        if not adj[k]: rec('H0 a tower with no span', mi(k) + '  %d (%s)' % (k, kind(k)), True)
        elif len(adj[k]) == 1 and kind(k) != 'gantry':
            off = abs(SL[k][1]) > OUT_OF_SIGHT
            rec('H%s a %s\'s last tower, not at a gantry' % ('1' if off else ' ', 'strip' if kind(k) == 'strip' else 'line') + (', over %.0f m off (true)' % OUT_OF_SIGHT if off else ''), mi(k) + '  %d' % k, kind(k) != 'strip' and not off)
        if len(adj[k]) >= 3: rec('J  a tower where three spans or more meet', mi(k) + '  %d, %d spans' % (k, len(adj[k])))
    sec = collections.Counter(t[3] for k, t in enumerate(T) if abs(SL[k][1]) < 100)
    for s_, n_ in sorted(sec.items()):
        if n_ > 4: rec('K  a 200 m section with more than 4 towers within 100 m of the track', 'section %d (%.2f mi): %d towers %s' % (s_, s_ * 200 / 1609.344, n_, [k for k, t in enumerate(T) if t[3] == s_ and abs(SL[k][1]) < 100]), True)
    print('%d towers: %d of the map\'s lines, %d of the strip, %d gantries; %d spans' % (len(T), sum(1 for k in range(len(T)) if kind(k) == 'line'), sum(1 for k in range(len(T)) if kind(k) == 'strip'),
                                                                                      sum(1 for k in range(len(T)) if kind(k) == 'gantry'), sum(1 for t in T if t[2] >= 0)), file=out)
    for key, rows in sorted(L.items()):
        print('%s%s: %d' % ('FAULT ' if key in fault else '', key, len(rows)), file=out)
        if verbose:
            for r in rows: print('      ' + r, file=out)
    nf = sum(len(L[k]) for k in fault)
    print('faults: %d' % nf, file=out)
    return nf


if __name__ == '__main__':
    ldir = os.path.join(ROOT, 'build', 'line_' + LINE) if LINE else os.path.join(ROOT, 'build')
    scene = os.path.join(ROOT, 'src/gen', 'scene_%s.cpp' % LINE if LINE else 'scene_howard_dempster.cpp')
    sys.exit(1 if audit(towers_of(scene), np.load(os.path.join(ldir, 'route_line.npy')), '-q' not in sys.argv) else 0)
