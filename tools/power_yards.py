#!/usr/bin/env python3
"""The power company's substations: what stands at them, and which of them stood about 1950.

tools/build_scene.py takes the high-tension lines from today's map, a tower at every node of a `power=line` way, and
draws the substations they end at on today's outlines. Round a substation that put a tall transmission tower on every
support the map draws there: the pole frames of the short taps from a tower line into the yard, the portals of the bus
work, even the transformers the taps end on. `apply` (called by the scene builder when its own lists are made, so that
nothing else in the scene moves) sorts them out by a rule, and sets the yards as data/power_yards_1950.json has them
for 1950:

  1. A way under LONG_M long that touches a drawn substation (a node inside its fence or within ZONE_M of it) is the
     yard's own work, not a line: the taps, ties and bus connections mappers also draw as `power=line`. A node that lies
     only on such ways, itself inside the fence or within ZONE_M of it, is not a tower and is left out.
  2. A line's end node standing inside a fence is the line's take-off structure: a low gantry (flag 4), to which the
     last tower's conductors come down.
  3. Any other line end within END_REACH of a yard's fence gets a gantry of its own just inside the fence opposite
     the last tower; and a yard no line ends at is tapped from the nearest tower of a line passing within END_REACH.
  4. A tower left with no span at all when its taps went is left out.
  5. A yard the record says did not stand in 1950 is not drawn; the gear today's map hangs on it goes, and the towers
     the record names are joined as the line ran through. A yard may have its fence of 1950 in place of today's.

Checked against the Cook County orthophotograph of 2018 at the two yards beside the track (docs/DATA.md): the nodes rule
1 takes out there are pole frames, portals and transformers, and the ones it keeps are the lattice towers."""
import json, os
import numpy as np

LONG_M = 600.0          # a way this long is a line (the shortest line way at a drawn yard is 1.2 km, the longest tap 400 m)
ZONE_M = 60.0           # how near a fence a short way's node must come for the way to be the yard's work
END_REACH = 150.0       # a line whose last tower stands this near a fence ends at that yard
GANTRY_IN = 12.0        # how far inside the fence a take-off gantry stands (less in a narrow yard)
GANTRY_APART = 26.0     # two gantries of one yard stand at least this far apart (each is 22 m wide: src/world.cpp)
GANTRY_HALF = 12.0      # from a gantry's middle to the outside of its end column
TOWER_CLEAR = 16.0      # and a gantry this far (each way) from a tower standing in the yard
FLAG_STRIP, FLAG_GANTRY = 1, 4


def _seg_near(o, q):
    """the nearest point of a closed outline to q, and its distance"""
    best = (1e18, None)
    for a, b in zip(o, np.roll(o, -1, axis=0)):
        e = b - a; l = float(e @ e) or 1.0; u = min(max(float((q - a) @ e) / l, 0.0), 1.0); c = a + e * u
        d = float(np.linalg.norm(q - c))
        if d < best[0]: best = (d, c)
    return best[1], best[0]


def _inside(o, q):
    x, z = float(q[0]), float(q[1]); c = False
    for (xk, zk), (xl, zl) in zip(o, np.roll(o, -1, axis=0)):
        if (zk > z) != (zl > z) and x < (xl - xk) * (z - zk) / (zl - zk) + xk: c = not c
    return c


def _obb(p):
    """the rectangle of least area about an outline with a side along one of its edges: axis, normal, extents"""
    best = None
    for i in range(len(p)):
        e = p[(i + 1) % len(p)] - p[i]; l = np.linalg.norm(e)
        if l < 0.5: continue
        e = e / l; n = np.array([-e[1], e[0]]); a = p @ e; b = p @ n
        ar = (a.max() - a.min()) * (b.max() - b.min())
        if best is None or ar < best[0]: best = (ar, e, n, a.min(), a.max(), b.min(), b.max())
    return best[1:]


def apply(towers, hn_ht, yards, htw, hv, hk, proj, locate, sec_of, root, log=print):
    """towers: [x, z, next, section, flags], the first hn_ht of them at nodes of the map's lines; yards: (section, x, z,
    ux, uz, half length, half width, flags, outline); htw: the map's line ways {id: (voltage, points)}; hv: the ways at
    each node {hk(point): [(way, index)]}. Returns the towers and yards to draw, and what was done at each yard."""
    rec50 = json.load(open(os.path.join(root, 'data/power_yards_1950.json')))['yards']
    zones = [np.asarray(y_[8], float) for y_ in yards]
    recs = [None] * len(yards)
    for r_ in rec50:
        if r_.get('gone'): continue                     # (taken off the map before its lines were read: tools/build_scene.py)
        q_ = np.array(proj(*r_['at']))
        hit = [j for j, o in enumerate(zones) if _inside(o, q_) or _seg_near(o, q_)[1] < 10.0]
        if len(hit) != 1: raise SystemExit('data/power_yards_1950.json: "%s" matches %d outlines' % (r_['name'], len(hit)))
        recs[hit[0]] = r_
    def zone_of(q, m):
        """the drawn yard whose fence holds q, or stands within m of it"""
        best = (1e18, None)
        for j, o in enumerate(zones):
            lo, hi = o.min(0) - m - 1, o.max(0) + m + 1
            if not (lo[0] <= q[0] <= hi[0] and lo[1] <= q[1] <= hi[1]): continue
            d = 0.0 if _inside(o, q) else _seg_near(o, q)[1]
            if d <= m and d < best[0]: best = (d, j)
        return best[1]
    # 1. which ways are a yard's own work
    wlen = {i: float(np.linalg.norm(np.diff(p, axis=0), axis=1).sum()) if len(p) > 1 else 0.0 for i, (v, p) in htw.items()}
    yardwork = {}
    for i, (v, p) in htw.items():
        if wlen[i] >= LONG_M: continue
        for q in p:
            j = zone_of(q, ZONE_M)
            if j is not None: yardwork[i] = j; break
    def named(lst, q):
        return any(np.linalg.norm(np.array(proj(*a)) - q) < 3.0 for a in lst)
    n = len(towers); nxt = [t[2] for t in towers]
    kind = ['tower'] * n; zone = [None] * n
    for i in range(hn_ht):
        q = np.array(towers[i][:2]); ws = hv.get(hk(q), [])
        lng = [(w, k) for w, k in ws if wlen[w] >= LONG_M]
        if lng:
            j = zone_of(q, 3.0)
            if j is not None and all(k == 0 or k == len(htw[w][1]) - 1 for w, k in lng): kind[i] = 'terminal'; zone[i] = j
        else:
            j = zone_of(q, ZONE_M)
            if j is not None and any(w in yardwork for w, k in ws): kind[i] = 'struct'; zone[i] = j
    for j, r_ in enumerate(recs):
        if not r_: continue
        for i in range(hn_ht):
            q = np.array(towers[i][:2])
            if named(r_.get('keep', []), q): kind[i] = 'tower'
            if named(r_.get('drop', []), q): kind[i] = 'struct'; zone[i] = j
    present = [not (r_ and not r_.get('in_1950', True)) for r_ in recs]
    fence = [np.array([proj(*a) for a in r_['outline_1950']]) if r_ and r_.get('outline_1950') else zones[j] for j, r_ in enumerate(recs)]
    # 2. what goes, and the take-off structures the map has
    gone = set(); done = [dict(name=(recs[j] or {}).get('name', ''), present=present[j], out=[], gantries=[]) for j in range(len(yards))]
    gantries = [[] for _ in yards]                  # each yard's gantries (tower indices)
    def settle(j, q, frm=None):
        """a place for a gantry in yard j: inside its fence at the point nearest q, its girder square to the span from
        the tower at frm and wholly inside, clear of the yard's other gantries and of any tower"""
        o = fence[j]; e, nrm, a0, a1, b0, b1 = _obb(o)
        mid = e * (a0 + a1) / 2 + nrm * (b0 + b1) / 2; hl = (a1 - a0) / 2
        f, d = _seg_near(o, q)
        spine = mid + e * min(max(float((f - mid) @ e), -hl), hl)                   # the nearest point of the yard's long axis
        v = spine - f; lv = float(np.linalg.norm(v))
        if lv < 1.0: return None
        depth = min(GANTRY_IN, 0.6 * lv); tang = np.array([-v[1], v[0]]) / lv
        g = q if _inside(o, q) and d >= depth else f + v / lv * depth
        for sl in (0, 1, -1, 2, -2, 3, -3):
            for deeper in (0.0, 4.0, 8.0, 12.0):
                c = g + tang * (sl * GANTRY_APART) + v / lv * min(deeper, max(0.0, 0.8 * lv - depth))
                if not _inside(o, c) or _seg_near(o, c)[1] < 0.6 * depth: continue
                if frm is not None and np.linalg.norm(frm - c) > 1.0:               # the girder's ends
                    u = (frm - c) / np.linalg.norm(frm - c); gd = np.array([-u[1], u[0]]) * GANTRY_HALF
                    if not (_inside(o, c + gd) and _inside(o, c - gd)): continue
                if any(np.linalg.norm(np.array(towers[k][:2]) - c) < GANTRY_APART for k in gantries[j]): continue
                if any(k not in gone and not towers[k][4] & FLAG_GANTRY and abs(towers[k][0] - c[0]) < TOWER_CLEAR and abs(towers[k][1] - c[1]) < TOWER_CLEAR for k in range(len(towers))): continue
                return c
        return None
    def neighbours(i):
        return ([nxt[i]] if nxt[i] >= 0 and nxt[i] not in gone else []) + [k for k in range(len(nxt)) if k not in gone and nxt[k] == i]
    for i in range(hn_ht):
        j = zone[i]
        if kind[i] == 'struct': gone.add(i)
        elif kind[i] == 'terminal':
            nb_ = [k for k in ([towers[i][2]] if towers[i][2] >= 0 else []) + [k for k in range(n) if towers[k][2] == i] if kind[k] == 'tower']
            c = settle(j, np.array(towers[i][:2]), np.array(towers[nb_[0]][:2]) if nb_ else None) if nb_ and present[j] and _inside(fence[j], towers[i][:2]) else None
            if c is None: gone.add(i)
            else:                                   # the line's own last support, set well inside the fence (a 22 m frame hard against it would stand through it)
                towers[i][0], towers[i][1] = float(c[0]), float(c[1]); towers[i][3] = sec_of(float(locate(c)[0][0])); towers[i][4] |= FLAG_GANTRY
                gantries[j].append(i)
        if i in gone: done[j]['out'].append(i)
    cut = set()
    for i in range(n):
        if i in gone:
            if nxt[i] >= 0 and nxt[i] not in gone: cut.add(nxt[i])
        elif nxt[i] in gone: nxt[i] = -1; cut.add(i)
    # 5. a line that ran through where a yard was built since
    def at(a):
        q = np.array(proj(*a)); c = [i for i in range(hn_ht) if i not in gone and np.linalg.norm(np.array(towers[i][:2]) - q) < 3.0]
        if not c: raise SystemExit('data/power_yards_1950.json: no tower at %s' % (a,))
        return c[0]
    for r_ in rec50:
        for ch in r_.get('link', []):
            ix = [at(a) for a in ch]
            for u, v in zip(ix[:-1], ix[1:]):
                if nxt[u] == v or nxt[v] == u: continue
                if nxt[u] < 0: nxt[u] = v
                elif nxt[v] < 0: nxt[v] = u
                else: raise SystemExit('data/power_yards_1950.json: towers %d and %d both lead on already' % (u, v))
    def degree(i): return len(neighbours(i))
    # 3. a gantry for each line that ends at a yard
    for i in range(hn_ht):
        if i in gone or towers[i][4] & (FLAG_STRIP | FLAG_GANTRY) or degree(i) != 1: continue
        q = np.array(towers[i][:2])
        nb = nxt[i] if nxt[i] >= 0 else [k for k in range(len(nxt)) if k not in gone and nxt[k] == i][0]
        if towers[nb][4] & FLAG_GANTRY: continue                                    # it ends on the map's own structure
        best = (1e18, None)
        for j in range(len(yards)):
            if not present[j]: continue
            d = 0.0 if _inside(fence[j], q) else _seg_near(fence[j], q)[1]
            if d <= END_REACH and d < best[0]: best = (d, j)
        j = best[1]
        if j is None: continue
        c = settle(j, q, q)
        if c is None: log('  no room for a gantry at yard %d for tower %d' % (j, i)); continue
        s_, d_ = locate(c)
        towers.append([float(c[0]), float(c[1]), -1, sec_of(float(s_[0])), FLAG_GANTRY]); nxt.append(-1); kind.append('gantry'); zone.append(j)
        g = len(towers) - 1; gantries[j].append(g)
        if nxt[i] < 0: nxt[i] = g
        else: nxt[g] = i
    # a yard no line ends at is tapped from the nearest tower of a line that passes it
    for j in range(len(yards)):
        if not present[j] or gantries[j]: continue
        best = (1e18, None)
        for i in range(hn_ht):
            if i in gone or towers[i][4] & (FLAG_STRIP | FLAG_GANTRY) or degree(i) == 0: continue
            q = np.array(towers[i][:2]); d = 0.0 if _inside(fence[j], q) else _seg_near(fence[j], q)[1]
            if d <= END_REACH and d < best[0]: best = (d, i)
        i = best[1]
        if i is None: continue
        c = settle(j, np.array(towers[i][:2]), np.array(towers[i][:2]))
        if c is None: log('  no room for a gantry at yard %d for tower %d' % (j, i)); continue
        towers.append([float(c[0]), float(c[1]), i, sec_of(float(locate(c)[0][0])), FLAG_GANTRY]); nxt.append(i); kind.append('gantry'); zone.append(j)
        gantries[j].append(len(towers) - 1)
    # 4. towers left alone
    for i in sorted(cut):
        if i not in gone and degree(i) == 0 and not towers[i][4] & (FLAG_STRIP | FLAG_GANTRY):
            gone.add(i); j = zone_of(np.array(towers[i][:2]), END_REACH)
            if j is not None: done[j]['out'].append(i)
    for j in range(len(yards)):
        for k in gantries[j]:
            if not neighbours(k): gone.add(k); done[j]['out'].append(k)          # (the map's take-off structure of a line not drawn here)
        done[j]['gantries'] = [k for k in gantries[j] if k not in gone]
    # the lists to draw
    remap = {}; out = []
    for i, t in enumerate(towers):
        if i in gone: continue
        remap[i] = len(out); out.append([t[0], t[1], nxt[i], t[3], t[4]])
    for t in out: t[2] = remap.get(t[2], -1) if t[2] >= 0 else -1
    ylist = []
    for j, y_ in enumerate(yards):
        if not present[j]: continue
        if recs[j] and recs[j].get('outline_1950'):
            o = fence[j]; e, nrm, a0, a1, b0, b1 = _obb(o); m = e * (a0 + a1) / 2 + nrm * (b0 + b1) / 2
            s_, d_ = locate(o.mean(0))
            y_ = (sec_of(float(s_[0])), float(m[0]), float(m[1]), float(e[0]), float(e[1]), float(min((a1 - a0) / 2, 120)), float(min((b1 - b0) / 2, 90)), y_[7], o)
        ylist.append(y_)
    for j, d_ in enumerate(done):
        d_['gantries'] = [remap[k] for k in d_['gantries']]; d_['out_xz'] = [(round(towers[k][0], 1), round(towers[k][1], 1)) for k in d_['out']]
    return out, ylist, done
