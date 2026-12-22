#!/usr/bin/env python3
"""Every road bridge over water in the scene, by figures: is each one drawn straight through?

Reads the generated scene of a line (src/gen/scene_howard_dempster.cpp, or with LINE=evanston
src/gen/scene_evanston.cpp, which holds that line's own part north of Howard) and lists every
crossing of water by a street on a bridge deck: the street, the water, where it is, the decks
(how many, how wide, how far apart), the street's carriageways on each bank, and a verdict.

  python3 tools/audit_road_bridges.py            the main line, a table on standard output
  LINE=evanston python3 tools/audit_road_bridges.py
  python3 tools/audit_road_bridges.py --md       the same as a Markdown table (docs/DATA.md)
  python3 tools/audit_road_bridges.py --all      every figure of every crossing, not one line each

How a crossing is judged (all from the scene's own road list, as the simulator draws it):
  * a deck is a road of kind 0-3 flagged as a bridge (ROAD_BRIDGE) with a point over a water body
    (an area of kind 2: the outlines of rivers, channels, harbours, lagoons and lakes);
    bridge pieces that meet end to end count as one deck, decks side by side as one crossing;
  * the street on a bank is what crosses a line drawn square to the bridge 45 m beyond the
    decks' ends (25 m and 12 m if nothing does there): each road of kind 0-3 running the
    bridge's way within 9 m of the decks' outer edges is one carriageway;
  * from each end of each deck the street is followed outwards along the pieces that meet it:
    a deck whose end forks into two carriageways within 60 m is a street narrowed onto its bridge.
Verdicts
  straight through   as many decks as carriageways on both banks, each deck as wide as its carriageway
  narrowing          two carriageways on both banks drawn into one deck (the deck's ends fork)
  missing a deck     two carriageways on both banks, one of them without a deck
  widening           more decks, or wider ones, than the street has carriageways on either bank
  kinked             a deck that bends more than 20 degrees at one point, or 35 degrees in all
  doubled            decks that overlap (each has its parapets in the other's roadway), a deck that turns back on itself,
                     or a deck drawn over land beside its own street on the ground
  one bank single    two carriageways on one bank and a single street on the other: one deck (as mapped)
  ends at the bank   no street found beyond one end (it turns along the bank there, or leaves the scene's reach)
  no deck            a street that stops at both banks, its two ends facing each other across the water (listed after the bridges)

Names come from today's map (the nearest bridge way and waterway of build/scene/osm_*.json, where
those extracts are on disk); the figures do not depend on them.
"""
import os, sys, re, json, glob, math
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINE = os.environ.get('LINE', '')
SCENE = os.path.join(ROOT, 'src/gen', 'scene_%s.cpp' % LINE if LINE else 'scene_howard_dempster.cpp')
LDIR = os.path.join(ROOT, 'build', 'line_' + LINE) if LINE else os.path.join(ROOT, 'build')
ROAD_BRIDGE, ROAD_TUNNEL, ROAD_WITH_TRACK = 1, 2, 4
BANK_OUT = (45.0, 25.0, 12.0)       # how far beyond the decks' ends the street on the bank is counted
SIDE_REACH = 9.0                    # ... and how far outside the decks' outer edges
FORK_REACH = 60.0                   # a fork this near a deck's end is the street narrowing onto its bridge
ROADS = ('primary', 'trunk', 'secondary', 'tertiary', 'residential', 'unclassified', 'living_street')

def _block(src, name):
    i = src.index(name); i = src.index('{', i); j = src.index('};', i)
    return src[i + 1:j]
def parse_scene(path):
    src = open(path).read()
    rp = np.array([float(v) for v in re.findall(r'-?\d+\.?\d*', _block(src, 'static const float rpts[] ='))]).reshape(-1, 2)
    roads = [(int(a), int(b), float(c), int(d), int(e)) for a, b, c, d, e in re.findall(r'\{(\d+),(\d+),([\d.]+)f,(\d+),(\d+)\}', _block(src, 'static const SceneRoad roads[] ='))]
    av = [float(v) for v in re.findall(r'-?\d+\.?\d*', _block(src, 'static const float apts[] ='))]
    ap = np.array(av[:len(av) // 2 * 2]).reshape(-1, 2)
    areas = [(int(a), int(b), int(c)) for a, b, c in re.findall(r'\{(\d+),(\d+),(\d+),', _block(src, 'static const SceneArea areas[] ='))]
    return rp, roads, ap, areas

def inside(poly, pts):
    pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
    for (x0, z0), (x1, z1) in zip(poly, np.roll(poly, -1, axis=0)):
        if z0 == z1: continue
        out ^= ((z0 > pts[:, 1]) != (z1 > pts[:, 1])) & (pts[:, 0] < x0 + (pts[:, 1] - z0) * (x1 - x0) / (z1 - z0))
    return out
def dense(p, step=2.0):
    out = [p[0]]
    for a, b in zip(p[:-1], p[1:]):
        n = max(1, int(np.linalg.norm(b - a) / step))
        for k in range(1, n + 1): out.append(a + (b - a) * k / n)
    return np.array(out)
def unit(v):
    l = float(np.linalg.norm(v)); return v / l if l > 1e-9 else np.array([1.0, 0.0])

def audit(scene=SCENE, ldir=LDIR, names=True):
    meta = json.load(open(os.path.join(ldir, 'route_meta.json')))
    line = np.load(os.path.join(ldir, 'route_line.npy')); STEP = meta['step']
    coslat = math.cos(math.radians(meta['lat0']))
    def unproj(x, z): return (meta['lat0'] + math.degrees(-z / meta['RM']), meta['lon0'] + math.degrees(x / (meta['RN'] * coslat)))
    def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
    rp, roads, ap, areas = parse_scene(scene)
    water = [ap[a:a + n] for a, n, k in areas if k == 2 and n >= 3]
    wbox = [(p.min(0), p.max(0), p) for p in water]
    def wet(pts):
        pts = np.asarray(pts, float).reshape(-1, 2); out = np.full(len(pts), -1)
        for i, (lo, hi, r) in enumerate(wbox):
            sel = (pts[:, 0] >= lo[0]) & (pts[:, 0] <= hi[0]) & (pts[:, 1] >= lo[1]) & (pts[:, 1] <= hi[1]) & (out < 0)
            if sel.any(): out[sel] = np.where(inside(r, pts[sel]), i, -1)
        return out
    # the streets: every piece of kind 0-3 that is not in a tunnel
    st = [(i, rp[f:f + n], w, k, fl) for i, (f, n, w, k, fl) in enumerate(roads) if k <= 3 and n >= 2 and not (fl & ROAD_TUNNEL)]
    sa = np.vstack([p[:-1] for _, p, _, _, _ in st]); sb = np.vstack([p[1:] for _, p, _, _, _ in st])
    sr = np.concatenate([np.full(len(p) - 1, j) for j, (_, p, _, _, _) in enumerate(st)])
    ends = np.array([q for _, p, _, _, _ in st for q in (p[0], p[-1])])
    from scipy.spatial import cKDTree
    etree = cKDTree(ends); ltree = cKDTree(line)
    # ---- decks: bridge pieces over water, joined end to end ----
    pieces = {}
    for j, (i, p, w, k, fl) in enumerate(st):
        if not (fl & ROAD_BRIDGE): continue
        d = dense(p); wt = wet(d)
        if (wt >= 0).any(): pieces[j] = (d, wt)
    par = {j: j for j in pieces}
    def find(a):
        while par[a] != a: par[a] = par[par[a]]; a = par[a]
        return a
    for j in pieces:                                   # a bridge piece that carries a wet one on, end to end and the same way, is part of its deck
        p = st[j][1]
        for e, q, d0 in ((0, p[0], unit(p[0] - p[1])), (1, p[-1], unit(p[-1] - p[-2]))):
            for m in etree.query_ball_point(q, 1.5):
                j2 = m // 2
                if j2 == j or not (st[j2][4] & ROAD_BRIDGE) or abs(st[j2][2] - st[j][2]) > 0.1: continue
                p2 = st[j2][1]; d2 = unit(p2[1] - p2[0]) if m % 2 == 0 else unit(p2[-2] - p2[-1])
                if d0 @ d2 < 0.8: continue
                if j2 in pieces: par[find(j)] = find(j2)
    # ... and a bridge piece that runs beside a wet one, within 30 m of it and alongside it, is a deck of the same crossing
    # (the water's outline is coarse: of the two decks of one bridge one may miss it)
    wetj = list(pieces)
    for j, (i, p, w, k, fl) in enumerate(st):
        if not (fl & ROAD_BRIDGE) or j in pieces: continue
        u = unit(p[-1] - p[0]); m = (p[0] + p[-1]) / 2
        for j2 in wetj:
            p2 = st[j2][1]; u2 = unit(p2[-1] - p2[0]); m2 = (p2[0] + p2[-1]) / 2; dm = m - m2
            if abs(u @ u2) > 0.94 and abs(dm @ np.array([-u2[1], u2[0]])) < 30 and abs(dm @ u2) < 0.5 * np.linalg.norm(p2[-1] - p2[0]):
                d = dense(p); pieces[j] = (d, wet(d)); par[j] = j; break
    chains = {}
    for j in pieces: chains.setdefault(find(j), []).append(j)
    decks = []
    for g in chains.values():
        pool = [st[j][1] for j in g]; cur = pool.pop(0); grew = True
        while grew and pool:
            grew = False
            for k_, q in enumerate(pool):
                if np.linalg.norm(cur[-1] - q[0]) < 1.5: cur = np.vstack([cur, q[1:]])
                elif np.linalg.norm(cur[-1] - q[-1]) < 1.5: cur = np.vstack([cur, q[::-1][1:]])
                elif np.linalg.norm(cur[0] - q[-1]) < 1.5: cur = np.vstack([q, cur[1:]])
                elif np.linalg.norm(cur[0] - q[0]) < 1.5: cur = np.vstack([q[::-1], cur[1:]])
                else: continue
                pool.pop(k_); grew = True; break
        d = dense(cur); wt = wet(d)
        seg = np.diff(cur, axis=0); sl = np.linalg.norm(seg, axis=1); chord = cur[-1] - cur[0]; cl = float(np.linalg.norm(chord))
        u = unit(chord); nrm = np.array([-u[1], u[0]])
        dirs = seg[sl > 0.5] / sl[sl > 0.5][:, None]
        bend = float(np.degrees(np.arccos(np.clip((dirs[:-1] * dirs[1:]).sum(1), -1, 1))).sum()) if len(dirs) > 1 else 0.0
        decks.append(dict(roads=[st[j][0] for j in g], st=g, p=cur, width=st[g[0]][2], kind=st[g[0]][3], u=u, len=float(sl.sum()), chord=cl,
                          off=float(np.abs((cur - cur[0]) @ nrm).max()), bend=bend, back=bool(len(dirs) and (dirs @ u).min() < -0.2),
                          sharp=float(np.degrees(np.arccos(np.clip((dirs[:-1] * dirs[1:]).sum(1), -1, 1))).max()) if len(dirs) > 1 else 0.0,
                          wetpts=d[wt >= 0] if (wt >= 0).any() else d[len(d) // 2:len(d) // 2 + 1]))
    # ---- crossings: decks side by side ----
    cp = list(range(len(decks)))
    def cfind(a):
        while cp[a] != a: cp[a] = cp[cp[a]]; a = cp[a]
        return a
    for a in range(len(decks)):
        for b in range(a + 1, len(decks)):
            A, B = decks[a], decks[b]
            if abs(A['u'] @ B['u']) < 0.94: continue
            dm = B['wetpts'].mean(0) - A['wetpts'].mean(0); nrm = np.array([-A['u'][1], A['u'][0]])
            if abs(dm @ nrm) < 45 and abs(dm @ A['u']) < 60: cp[cfind(a)] = cfind(b)
    groups = {}
    for a in range(len(decks)): groups.setdefault(cfind(a), []).append(a)
    # ---- names from today's map, if the extracts are here ----
    bridge_names = []; water_names = []
    if names:
        files = [f for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))) if 'buildings' not in f]
        if LINE: files += [f for f in sorted(glob.glob(os.path.join(ROOT, 'build', LINE, 'api', '*.json'))) + sorted(glob.glob(os.path.join(ROOT, 'build', LINE, 'osm_*.json'))) if 'buildings' not in f]
        for f in files:
            try: els = json.load(open(f))['elements']
            except Exception: continue
            for e in els:
                t = e.get('tags') or {}
                if e.get('type') != 'way' or 'geometry' not in e or not t.get('name'): continue
                if (t.get('highway') in ROADS or t.get('construction') in ROADS) and t.get('bridge') not in (None, 'no'):
                    q = np.array([proj(g['lat'], g['lon']) for g in e['geometry']]); bridge_names.append((dense(q, 4.0), t['name'], t))
                elif t.get('waterway') in ('river', 'canal', 'stream', 'drain', 'ditch') or t.get('natural') == 'water':
                    q = np.array([proj(g['lat'], g['lon']) for g in e['geometry']]); water_names.append((dense(q, 8.0), t['name']))
    def nearest_name(lst, pt, reach):
        best = (reach, '', None)
        for item in lst:
            q = item[0]
            if abs(q[0, 0] - pt[0]) > 3000 or abs(q[0, 1] - pt[1]) > 3000: continue
            d = float(np.linalg.norm(q - pt, axis=1).min())
            if d < best[0]: best = (d, item[1], item[2] if len(item) > 2 else None)
        return best[1], best[2]
    # ---- the street beyond a deck's end: followed along the pieces that meet it ----
    def follow(j0, end, reach):
        """from end `end` of street piece j0 outwards: the branches still running at `reach` metres, and how far out the first fork is"""
        p = st[j0][1]; start = p[-1] if end else p[0]; d0 = unit(p[-1] - p[-2]) if end else unit(p[0] - p[1])
        front = [(start, d0, 0.0, j0)]; out = []; fork = None; seen = {j0}; fork_w = []
        while front:
            q, d, run, jfrom = front.pop()
            nxt = []
            for m in etree.query_ball_point(q, 1.5):
                j2 = m // 2
                if j2 in seen: continue
                p2 = st[j2][1] if m % 2 == 0 else st[j2][1][::-1]
                if unit(p2[1] - p2[0]) @ d < 0.6: continue            # a cross street, or one turning away
                nxt.append((j2, p2))
            if len(nxt) >= 2 and fork is None: fork = run; fork_w = [st[j2][2] for j2, _ in nxt]
            if not nxt: out.append((q, run, jfrom, False)); continue
            for j2, p2 in nxt:
                seen.add(j2); l2 = float(np.linalg.norm(np.diff(p2, axis=0), axis=1).sum())
                if run + l2 >= reach: out.append((p2[-1], run + l2, j2, True))
                else: front.append((p2[-1], unit(p2[-1] - p2[-2]), run + l2, j2))
        return out, fork, fork_w
    def section(c0, u, lo, hi):
        """the streets crossing the line through c0 square to u, between lo and hi metres to its side: (lateral, width, piece)"""
        nrm = np.array([-u[1], u[0]]); ta = (sa - c0) @ u; tb = (sb - c0) @ u
        m = ((ta <= 0) & (tb > 0)) | ((ta >= 0) & (tb < 0)); idx = np.nonzero(m)[0]; res = []
        for i in idx:
            f = ta[i] / (ta[i] - tb[i]); x = sa[i] + (sb[i] - sa[i]) * f; l = float((x - c0) @ nrm)
            sd = unit(sb[i] - sa[i])
            if l < lo or l > hi or abs(sd @ u) < 0.82: continue
            j = int(sr[i])
            if st[j][4] & ROAD_WITH_TRACK: pass
            if any(abs(l - r[0]) < 1.0 for r in res): continue
            res.append((l, st[j][2], j))
        return sorted(res)
    out = []
    for g in groups.values():
        D = [decks[a] for a in g]; main = max(D, key=lambda d: d['chord'])
        u = main['u']
        if (abs(u[1]) >= abs(u[0]) and u[1] > 0) or (abs(u[1]) < abs(u[0]) and u[0] < 0): u = -u      # pointing north where the bridge runs more north than east, east otherwise (so the first bank is the south or the west one)
        nrm = np.array([-u[1], u[0]])
        wp = np.vstack([d['wetpts'] for d in D]); c = wp.mean(0)
        tw = (wp - c) @ u; allp = np.vstack([d['p'] for d in D]); td = (allp - c) @ u
        mid = c + u * (tw.min() + tw.max()) / 2
        # the decks where they cross the middle of the water
        lat = []
        for d in D:
            dd = dense(d['p'], 1.0); k = int(np.abs((dd - mid) @ u).argmin()); lat.append(float((dd[k] - mid) @ nrm))
        order = np.argsort(lat); D = [D[k] for k in order]; lat = [lat[k] for k in order]
        lo, hi = min(l - d['width'] / 2 for l, d in zip(lat, D)) - SIDE_REACH, max(l + d['width'] / 2 for l, d in zip(lat, D)) + SIDE_REACH
        banks = []
        for sign in (-1, 1):
            # each deck's own end on this bank and the way it runs there (a long bridge may curve: the street beyond is
            # looked for along the decks' own line at their ends, not along the chord)
            de = []
            for d in D:
                p = d['p'] if ((d['p'][-1] - d['p'][0]) @ u) * sign > 0 else d['p'][::-1]
                de.append((p[-1], unit(p[-1] - p[-2]), d['width']))
            E, ue, _ = de[int(np.argmax([np.linalg.norm(d['p'][-1] - d['p'][0]) for d in D]))]
            if ue @ u * sign < 0: ue = -ue
            ne = np.array([-ue[1], ue[0]]) * sign                      # (to the same side as nrm)
            lo2 = min((q - E) @ ne - w / 2 for q, _, w in de) - SIDE_REACH; hi2 = max((q - E) @ ne + w / 2 for q, _, w in de) + SIDE_REACH
            found = []; used = None
            for dist in BANK_OUT:
                found = [(l * sign, w, j) for l, w, j in section(E + ue * dist, ue, min(lo2 * sign, hi2 * sign), max(lo2 * sign, hi2 * sign))]
                # (the decks' own pieces are not the street on the bank)
                found = sorted(r for r in found if not any(r[2] in d['st'] for d in D))
                used = dist
                if found: break
            banks.append(dict(out=used, cw=[(round(l, 1), w) for l, w, _ in found]))
        forks = []
        for d in D:
            for end in (0, 1):
                # the piece of the deck whose end this is
                q = d['p'][-1] if end else d['p'][0]
                j0 = next((j for j in d['st'] if np.linalg.norm((st[j][1][-1]) - q) < 1.5 or np.linalg.norm(st[j][1][0] - q) < 1.5), d['st'][0])
                e0 = 1 if np.linalg.norm(st[j0][1][-1] - q) < 1.5 else 0
                br, fk, fw = follow(j0, e0, FORK_REACH)
                forks.append((fk, len([b for b in br if b[3]]), len(br), fw))
        # a street on the ground running beside a deck (within 14 m of its edge, the same way): the deck is drawn over land
        # that its own street already crosses
        beside = 0.0
        for d in D:
            dd = dense(d['p'], 15.0)
            for k in range(1, len(dd) - 1):
                if min(np.linalg.norm(dd[k] - d['p'][0]), np.linalg.norm(dd[k] - d['p'][-1])) < 12.0: continue
                t = unit(dd[k + 1] - dd[k - 1])
                if any(not (st[j][4] & ROAD_BRIDGE) for _, _, j in section(dd[k], t, -(d['width'] / 2 + 14.0), d['width'] / 2 + 14.0)): beside += 15.0
        nd = len(D); na, nb = len(banks[0]['cw']), len(banks[1]['cw'])
        wd = sum(d['width'] for d in D); wa = sum(w for _, w in banks[0]['cw']); wb = sum(w for _, w in banks[1]['cw'])
        over = [(lat[k + 1] - lat[k]) < (D[k]['width'] + D[k + 1]['width']) / 2 - 0.5 for k in range(nd - 1)]      # decks that overlap: each one's parapets stand in the other's roadway
        forked = [f for f in forks if f[0] is not None]
        if any(over) or any(d['back'] for d in D) or beside >= 30.0: verdict = 'doubled'
        elif any(d['sharp'] > 20 or d['bend'] > 35 for d in D): verdict = 'kinked'
        elif nd == 1 and all(f[0] is not None and len(f[3]) == 2 and max(f[3]) < D[0]['width'] - 0.6 for f in forks): verdict = 'narrowing'      # (a deck whose street forks into two narrower roadways at both ends, however far apart they run)
        elif na == 0 or nb == 0: verdict = 'ends at the bank'
        elif nd < na and nd < nb: verdict = 'narrowing' if len(forked) >= 2 else 'missing a deck'
        elif nd > na and nd > nb: verdict = 'widening'
        elif na != nb and nd in (na, nb): verdict = 'one bank single'
        elif nd == na == nb and abs(wd - wa) < 0.6 and abs(wd - wb) < 0.6: verdict = 'straight through'
        elif wd < min(wa, wb) - 0.6: verdict = 'narrowing'
        elif wd > max(wa, wb) + 0.6: verdict = 'widening'
        else: verdict = 'straight through'
        dl, kk = ltree.query(mid); k2 = min(max(int(kk), 1), len(line) - 2); tl = unit(line[k2 + 1] - line[k2 - 1])
        side = float((mid - line[kk]) @ np.array([-tl[1], tl[0]]))                # to the right of a northbound train (x east, z south)
        name, tags = nearest_name(bridge_names, mid, 40.0); wname, _ = nearest_name(water_names, mid, 150.0)
        la, lo_ = unproj(*mid)
        out.append(dict(street=name or '', water=wname or '', mi=kk * STEP / 1609.344, side=side, lat=la, lon=lo_, x=float(mid[0]), z=float(mid[1]),
                        decks=[(round(l, 1), d['width']) for l, d in zip(lat, D)], deck_len=[round(d['len']) for d in D], span=float(tw.max() - tw.min()),
                        bend=[round(d['bend']) for d in D], off=[round(d['off'], 1) for d in D], banks=banks, forks=forks, verdict=verdict,
                        over=[round((D[k]['width'] + D[k + 1]['width']) / 2 - (lat[k + 1] - lat[k]), 1) for k in range(nd - 1) if over[k]], beside=beside,
                        roads=[r for d in D for r in d['roads']], kind=min(d['kind'] for d in D), tags=tags or {}, heading=float(np.degrees(np.arctan2(u[0], -u[1])) % 180)))
    out.sort(key=lambda r: (r['mi'], r['x']))
    # ---- streets cut at the water: an end on each bank, facing each other across it, and no deck between; and a main
    # street (primary or secondary) that stops at the water's edge with no street facing it ----
    cuts = []; dead = []
    for j, (i, p, w, k, fl) in enumerate(st):
        for q, d in ((p[0], unit(p[0] - p[1])), (p[-1], unit(p[-1] - p[-2]))):
            if not section(q + d * 4.0, d, -6.0, 6.0): dead.append((q, d, j))      # nothing carries it on
    def cut_row(mid, **kw):
        dl, kk = ltree.query(mid); la, lo_ = unproj(*mid); k2 = min(max(int(kk), 1), len(line) - 2); tl = unit(line[k2 + 1] - line[k2 - 1])
        name, _ = nearest_name(bridge_names, mid, 60.0); wname, _ = nearest_name(water_names, mid, 150.0)
        return dict(street=name or '', water=wname or '', mi=kk * STEP / 1609.344, side=float((mid - line[kk]) @ np.array([-tl[1], tl[0]])), lat=la, lon=lo_, x=float(mid[0]), z=float(mid[1]), **kw)
    if dead:
        dq = np.array([q for q, _, _ in dead]); dd = np.array([d for _, d, _ in dead]); dtree = cKDTree(dq); paired = set(); rows = []
        for a, (q, d, j) in enumerate(dead):
            for b in dtree.query_ball_point(q, 300.0):
                if b <= a: continue
                v = dq[b] - q; t = float(v @ d); l = float(v @ np.array([-d[1], d[0]]))
                if t < 20 or abs(l) > 10 or dd[b] @ d > -0.8: continue
                smp = q + np.outer(np.arange(2.0, t, 2.0), unit(v)); wt = wet(smp)
                if (wt >= 0).mean() < 0.3: continue
                paired.add(a); paired.add(b)
                rows.append(cut_row((q + dq[b]) / 2, gap=t, widths=(st[j][2], st[dead[b][2]][2]), wet=float((wt >= 0).mean()), both=True))
        for r in rows:                                                 # (the two roadways of a divided street give four pairs: one row)
            if not any(abs(r['x'] - c['x']) < 25 and abs(r['z'] - c['z']) < 25 for c in cuts): cuts.append(r)
        for a, (q, d, j) in enumerate(dead):
            if a in paired or st[j][3] > 1 or st[j][2] < 11.0 or ltree.query(q)[0] > 950.0: continue      # (not one roadway of a divided street, nor a street cut by the scene's own reach)
            wt = wet(q + np.outer(np.arange(2.0, 60.0, 2.0), d)) >= 0
            if wt[:12].any() and wt.sum() >= 8: cuts.append(cut_row(q + d * 20.0, gap=float(wt.sum() * 2), widths=(st[j][2], 0.0), wet=float(wt.mean()), both=False))
    cuts.sort(key=lambda r: r['mi'])
    audit.cuts = cuts
    return out

def _cw(lst): return ' + '.join('%.1f' % w for _, w in lst) if lst else 'none'
def _gap(lst): return ('%.1f' % (lst[-1][0] - lst[0][0])) if len(lst) > 1 else '-'
if __name__ == '__main__':
    res = audit()
    md = '--md' in sys.argv; full = '--all' in sys.argv
    wrong = [r for r in res if r['verdict'] not in ('straight through', 'one bank single', 'ends at the bank')]
    cuts = audit.cuts
    if md:
        print('| mi | side | street (today\'s map) | water | decks: widths (m), apart | south or west bank | north or east bank | verdict |')
        print('|---|---|---|---|---|---|---|---|')
        for r in res:
            print('| %.2f | %d m %s | %s | %s | %s%s | %s%s | %s%s | %s |' % (r['mi'], abs(round(r['side'])), 'right' if r['side'] > 0 else 'left', r['street'] or '(unnamed)', r['water'] or '(unnamed)',
                  _cw(r['decks']), (', ' + _gap(r['decks']) + ' apart') if len(r['decks']) > 1 else '', _cw(r['banks'][0]['cw']), (', ' + _gap(r['banks'][0]['cw']) + ' apart') if len(r['banks'][0]['cw']) > 1 else '',
                  _cw(r['banks'][1]['cw']), (', ' + _gap(r['banks'][1]['cw']) + ' apart') if len(r['banks'][1]['cw']) > 1 else '', r['verdict'] + (' (overlapping by %s m)' % ', '.join(str(o) for o in r['over']) if r['over'] else '') + ((' (the street runs on the ground beside %d m of the deck)' % r['beside']) if r['beside'] >= 30 else '')))
        for c in cuts:
            if c['both']: print('| %.2f | %d m %s | %s | %s | none: the street stops at both banks, %.0f m apart | %.1f | %.1f | no deck |' % (c['mi'], abs(round(c['side'])), 'right' if c['side'] > 0 else 'left', c['street'] or '(unnamed)', c['water'] or '(unnamed)', c['gap'], c['widths'][0], c['widths'][1]))
            else: print('| %.2f | %d m %s | %s | %s | none: a main street stops at the water | %.1f | | no deck |' % (c['mi'], abs(round(c['side'])), 'right' if c['side'] > 0 else 'left', c['street'] or '(unnamed)', c['water'] or '(unnamed)', c['widths'][0]))
    else:
        print('%s: %d road bridges over water, %d not straight through; %d streets cut at the water with no deck' % (os.path.basename(SCENE), len(res), len(wrong), len(cuts)))
        print('   mi   side  street                           water                          decks (width)        bank S/W            bank N/E            verdict')
        for r in res:
            print('%6.2f %5d  %-32s %-30s %-20s %-19s %-19s %s' % (r['mi'], round(r['side']), (r['street'] or '(unnamed)')[:32], (r['water'] or '(unnamed)')[:30],
                  _cw(r['decks']) + (' @' + _gap(r['decks']) if len(r['decks']) > 1 else ''), _cw(r['banks'][0]['cw']) + (' @' + _gap(r['banks'][0]['cw']) if len(r['banks'][0]['cw']) > 1 else ''),
                  _cw(r['banks'][1]['cw']) + (' @' + _gap(r['banks'][1]['cw']) if len(r['banks'][1]['cw']) > 1 else ''), r['verdict'] + (' (overlapping by %s m)' % ', '.join(str(o) for o in r['over']) if r['over'] else '') + ((' (the street runs on the ground beside %d m of the deck)' % r['beside']) if r['beside'] >= 30 else '')))
            if full:
                print('        at %.5f, %.5f (x %.0f, z %.0f); runs %.0f deg from north; water %.0f m wide under it; decks %s m long, bends %s deg, off their chords %s m; scene roads %s'
                      % (r['lat'], r['lon'], r['x'], r['z'], r['heading'], r['span'], r['deck_len'], r['bend'], r['off'], r['roads']))
                print('        decks at %s; south/west bank %d m out: %s; north/east bank %d m out: %s; ends fork at %s' % (r['decks'], r['banks'][0]['out'], r['banks'][0]['cw'], r['banks'][1]['out'], r['banks'][1]['cw'],
                      ['%.0f m' % f[0] if f[0] is not None else '-' for f in r['forks']]))
        for c in cuts:
            if c['both']: print('%6.2f %5d  %-32s %-30s no deck: the street (%.1f m and %.1f m wide) stops at both banks, %.0f m apart, %.0f%% of the gap over water (x %.0f, z %.0f)' % (
                  c['mi'], round(c['side']), (c['street'] or '(unnamed)')[:32], (c['water'] or '(unnamed)')[:30], c['widths'][0], c['widths'][1], c['gap'], 100 * c['wet'], c['x'], c['z']))
            else: print('%6.2f %5d  %-32s %-30s no deck: a main street (%.1f m wide) stops at the water\'s edge, nothing facing it (x %.0f, z %.0f)' % (
                  c['mi'], round(c['side']), (c['street'] or '(unnamed)')[:32], (c['water'] or '(unnamed)')[:30], c['widths'][0], c['x'], c['z']))
        from collections import Counter
        print('verdicts:', dict(Counter(r['verdict'] for r in res)), ' streets cut at the water with no deck:', len(cuts))
