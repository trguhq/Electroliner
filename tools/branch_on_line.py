#!/usr/bin/env python3
"""The world's list of side tracks brought onto a line of its own where the two are one railway.

    python3 tools/branch_on_line.py          -> src/gen/branches.cpp, in place

The main and the Evanston line see the first part of the Ravenswood as side tracks (tools/build_branches.py: from Clark junction as far
as their reach goes, and again from Montrose to beyond Damen), laid from the map with a height worked out for them there; the line itself
(tools/build_line.py ravenswood) has its own, up to 2.3 m higher by Paulina, and its stations and the rest of its railway, which those two
lines take from it (src/line.cpp, other_railway), stand by that. So those points are put onto the line's own two tracks: x, z and the
rail's height from it, each at the place along the line where it was, eased over 100 m beyond the junction's switches. The crossovers of
our own day between the two tracks, which the line leaves out (tools/line_rails.py), are not drawn here either (flag 8192).
Run after tools/build_branches.py or tools/build_line.py ravenswood. Run again it changes nothing.
"""
import os, re
import numpy as np
from scipy.spatial import cKDTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); F = os.path.join(ROOT, 'src/gen/branches.cpp'); S0, STEP, NOSEC, HIDE = 17600.0, 5.0, -1000, 8192
JOIN, EASE = 17785.0, 100.0          # where the old track and the line's are one to 20 cm and in height, north of the junction's switches
src = open(os.path.join(ROOT, 'src/gen/route_ravenswood.cpp')).read()
def table(name): return np.array([float(v) for v in re.findall(r'-?\d+\.?\d*', src.split('static const %s = {' % name)[1].split('};')[0])])
P = table('double pts[]').reshape(-1, 3); SB = table('float sb[]'); L = P[:, [0, 2]]; t = np.gradient(L, axis=0); t /= np.hypot(*t.T)[:, None]; r = np.stack([-t[:, 1], t[:, 0]], 1); tree = cKDTree(L)
def locate(q):          # metres along the line and to the right of it
    k = np.clip(tree.query(q)[1], 1, len(L) - 2); a = ((q - L[k]) * t[k]).sum(1); return S0 + k * STEP + a, ((q - L[k]) * r[k]).sum(1)
def at(s, v): return np.interp((s - S0) / STEP, np.arange(len(v)), v)
lines = open(F).read().split('\n'); first = next(i for i, l in enumerate(lines) if l.startswith('extern const SceneRail BRANCH_RAILS_MAIN')) + 1
row = re.compile(r'^  \{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\},$'); W = []
for l in lines[first:]:
    m = row.match(l)
    if not m: break
    W.append([float(v) for v in m.groups()])
W = np.array(W); nxt = W[:, 3].astype(int); start = [0] + [i + 1 for i in range(len(W) - 1) if nxt[i] != i + 1] + [len(W)]; moved = hidden = 0; most = [0.0, 0.0]
for a, b in zip(start[:-1], start[1:]):
    q = W[a:b, :2]
    if b - a < 2 or (np.hypot(*(q - [L[0, 0], L[0, 1]]).T) > 6000).all(): continue
    s, lat = locate(q); sb = at(s, SB); own = (s > S0 + 10) & (s < S0 + (len(L) - 2) * STEP) & (np.minimum(np.abs(lat), np.abs(lat - sb)) < 1.9) & (np.abs(W[a:b, 2] - at(s, P[:, 1])) < 3.0)
    between = (s > S0 + 10) & (lat < 1.3) & (lat > sb - 1.3) & (np.abs(W[a:b, 2] - at(s, P[:, 1])) < 3.0)
    if between.all() and s.min() > JOIN and s.max() - s.min() < 60:          # a crossover between the two
        for i in range(a, b): W[i, 5] = int(W[i, 5]) | HIDE
        hidden += b - a; continue
    if own.sum() < 20 or own.mean() < 0.9: continue
    side = np.where(np.abs(lat) < np.abs(lat - sb), 0.0, sb); side = np.zeros(len(s)) if np.median(np.abs(side)) < 1 else sb          # the line's own track, or the one beside it: the same for the whole of it
    u = np.clip((s - JOIN) / EASE, 0, 1); u = u * u * (3 - 2 * u); new = np.stack([at(s, L[:, 0]), at(s, L[:, 1])], 1) + np.stack([at(s, r[:, 0]), at(s, r[:, 1])], 1) * side[:, None]; y = at(s, P[:, 1])
    if np.hypot(*(new - q)[u == 1].T).max() < 0.08 and np.abs(y - W[a:b, 2])[u == 1].max() < 0.08: continue          # (it is there already)
    most = [max(most[0], float((np.hypot(*(new - q).T) * (u > 0)).max())), max(most[1], float((np.abs(y - W[a:b, 2]) * (u > 0)).max()))]
    W[a:b, :2] = q + (new - q) * u[:, None]; W[a:b, 2] += (y - W[a:b, 2]) * u; moved += int((u > 0).sum())
for i, w in enumerate(W): lines[first + i] = '  {%.2ff, %.2ff, %.2ff, %d, %d, %d},' % (*w[:3], *w[3:].astype(int))
open(F, 'w').write('\n'.join(lines))
print('%d points put onto the line\'s own tracks (moved at most %.2f m, raised or lowered at most %.2f m), %d points of crossovers between them no longer drawn' % (moved, *most, hidden))
