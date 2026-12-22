#!/usr/bin/env python3
"""Every switch tower as set out (tools/build_switch_towers.py) against the tracks as drawn: for each part of each tower (its
footprint in the tower's own frame and the heights it spans against the rails), the nearest track centre line among every
track drawn (the route's own and those beside it, the southbound line round the Loop, every side track), the curve's
radius there and how much a car swings in or out on it, and what is left beyond a train's side.

python3 tools/check_switch_towers.py [folder for a plan of each tower, or -] [part of a name]

It reads what the generator reads (run it without LINE, after tools/build_switch_towers.py's inputs are in place); a plan
needs matplotlib. It ends with a summary, one line a tower, and fails (exit 1) if any tower is foul.

A part is foul where it stands within a car's height (above the ties, below the tallest car's roof) and nearer a track's
centre line than a train's side (1.50 m; the widest car drawn is 2.79 m) and the car's swing on the curve there (a 13 m
body's middle or a 14.6 m car's ends) and 0.45 m of room. A deck at the ties' level must keep 1.30 m off (the ties' ends);
a platform's deck 1.55 m (the platforms' own edge). For a foul tower the least move that clears it is printed."""
import sys, os, math
import numpy as np
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
outdir = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] != '-' else None; only = sys.argv[2] if len(sys.argv) > 2 else None
sys.path.insert(0, os.path.join(root, 'tools'))
import build_switch_towers as B
W, towers, left = B.resolve_all()
RAIL = 0.17; CAR_TOP = 3.84; HALF = 1.50; ROOM = 0.45
def seg_dist(P, a, b):
    ab = b - a; t = np.clip(((P - a) @ ab) / max(ab @ ab, 1e-12), 0, 1); return np.linalg.norm(P - (a + t[:, None] * ab), axis=1)
def inside(P, poly):
    x, y = P[:, 0], P[:, 1]; n = len(poly); ins = np.zeros(len(P), bool)
    for i in range(n):
        x0, y0 = poly[i]; x1, y1 = poly[(i + 1) % n]
        ins ^= ((y0 > y) != (y1 > y)) & (x < (x1 - x0) * (y - y0) / (y1 - y0 + 1e-12) + x0)
    return ins
def poly_dist(P, poly):
    poly = np.asarray(poly, float); d = np.full(len(P), 1e9)
    for i in range(len(poly)): d = np.minimum(d, seg_dist(P, poly[i], poly[(i + 1) % len(poly)]))
    if len(poly) > 2: d[inside(P, poly)] = 0
    return d
def nearest_on(poly, p):
    poly = np.asarray(poly, float); best = (1e9, None)
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]; ab = b - a; t = min(1, max(0, ((p - a) @ ab) / max(ab @ ab, 1e-12))); q = a + t * ab
        d = np.linalg.norm(p - q)
        if d < best[0]: best = (d, q)
    return best[1]
def radius(q, i, w=60):
    a, b, c = q[max(i - w, 0)], q[i], q[min(i + w, len(q) - 1)]
    A = np.linalg.norm(b - a); Bq = np.linalg.norm(c - b); C = np.linalg.norm(c - a)
    area = abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) / 2
    return 1e9 if area < 1e-6 else A * Bq * C / (4 * area)
def rect(a0, a1, b0, b1): return [(a0, b0), (a1, b0), (a1, b1), (a0, b1)]
def parts_of(T):
    """each part: (name, polygon in the tower's frame, bottom and top against the top of rail, kind): kind 'deck' at the ties' level, 'plat' a platform's deck, else a thing"""
    we, ws = T['we'], T['ws']; XW, XE, ZN, ZS = -we / 2, we / 2, -ws / 2, ws / 2; fl = T['floor'] if T['floor'] > -999 else -0.1; Y1, YE = T['y1'], T['ye']
    P = []
    if T['stand'] != 2:
        a0, a1, b0, b1 = T['dk']
        if T['stand'] == 5: P.append(('the platform deck it stands on', rect(a0, a1, b0, b1), fl - 0.5 - fl, fl, 'plat'))
        else: P.append(('the planking it stands on', rect(a0, a1, b0, b1), fl - 0.07, fl, 'deck'))
        c = T['dk2']
        if c[1] - c[0] > 0.1 and c[3] - c[2] > 0.1: P.append(('the planking under its stair', rect(*c), fl - 0.07 if T['stand'] != 5 else -0.5, fl, 'plat' if T['stand'] == 5 else 'deck'))
        for k in range(4):
            if not (T['dkRail'] >> k) & 1: continue
            i = 0.06; ew = k in (0, 2); r0 = (T['dkRail'] >> (3 if ew else 2)) & 1; r1 = (T['dkRail'] >> (1 if ew else 0)) & 1
            lo = (a0 + i if r0 else max(a0 + i, XW)) if ew else (b0 + i if r0 else max(b0 + i, ZN)); hi = (a1 - i if r1 else min(a1 - i, XE)) if ew else (b1 - i if r1 else min(b1 - i, ZS))
            if hi - lo < 0.4: continue
            ln = {0: [(lo, b1 - i), (hi, b1 - i)], 1: [(a1 - i, lo), (a1 - i, hi)], 2: [(lo, b0 + i), (hi, b0 + i)], 3: [(a0 + i, lo), (a0 + i, hi)]}[k]
            P.append(('the railing along the deck\'s %s edge' % B.NAME[k], ln, fl, fl + 1.07, 'thing'))
    else: P.append(('its concrete base', rect(T['LO_R'][0] - 0.08, T['LO_R'][1] + 0.08, T['LO_R'][2] - 0.08, T['LO_R'][3] + 0.08), min(fl - 0.3, -0.5), fl, 'thing'))
    LW, LE, LN, LS = T['LO_R']
    P.append(('the lower storey, its corner and base boards' if Y1 > 0.5 else 'the walls', rect(LW - 0.04, LE + 0.04, LN - 0.04, LS + 0.04) if Y1 > 0.5 else rect(XW - 0.04, XE + 0.04, ZN - 0.04, ZS + 0.04), fl, fl + (Y1 if Y1 > 0.5 else YE), 'thing'))
    if T['stand'] in (3, 4):
        a0, a1, b0, b1 = T['dk']
        A = [a0 + 0.15, a1 - 0.15]; Bq = [b0 + 0.15, b1 - 0.15]
        if T['stand'] == 3:
            if T['dkTrack'] in (0, 2): Bq = [-0.8, 0.8]; A = [XW + 0.3, XE - 0.3]
            else: A = [-0.8, 0.8]; Bq = [ZN + 0.3, ZS - 0.3]
        for la, lb in ((A[0], Bq[0]), (A[1], Bq[0]), (A[1], Bq[1]), (A[0], Bq[1])):
            P.append(('a leg', rect(la - 0.1, la + 0.1, lb - 0.1, lb + 0.1), 1.15 if T['stand'] == 3 else -7.0, fl, 'thing'))
    if Y1 > 0.5:
        out = []
        for k in (2, 1, 0, 3):
            o, h, n, L = B.wall_frame(k, we, ws); m = 0.12
            out.append((o[0] + h[0] * (L + m) + n[0] * m, o[1] + h[1] * (L + m) + n[1] * m))
            if T['baySide'] == k:
                d = T['bayDepth'] + m; c = T['bayCant']
                for u, v in ((T['bayU1'] + 0.05, m), (T['bayU1'] - c + 0.05, d), (T['bayU0'] + c - 0.05, d), (T['bayU0'] - 0.05, m)): out.append((o[0] + h[0] * u + n[0] * v, o[1] + h[1] * u + n[1] * v))
        P.append(('the band and the upper storey' + (' with its bay' if T['baySide'] >= 0 else ''), out, fl + Y1 - (0.62 if T['baySide'] >= 0 or any(v > 0.2 for v in T['lowIn']) else 0.06), fl + YE, 'thing'))
    ov = T['overhang'] + 0.06
    P.append(('the eaves and the roof', rect(XW - ov, XE + ov, ZN - ov, ZS + ov), fl + YE, fl + YE + 3.0, 'thing'))
    for nm, pts, y0, y1 in T['stair_rects']: P.append((nm + ', its landings and rails', pts, fl + y0, fl + y1, 'thing'))
    for k, u0, u1, out_ in T['awn']:
        o, h, n, L = B.wall_frame(k, we, ws); yt = min(YE - 0.08, T['yh'] + 0.22)
        pts = [(o[0] + h[0] * u + n[0] * v, o[1] + h[1] * u + n[1] * v) for u, v in ((u0, out_), (u1, out_), (u1, out_ + 0.74), (u0, out_ + 0.74))]
        P.append(('the awning on the %s side' % B.NAME[k], pts, fl + yt - 0.70, fl + yt, 'thing'))
    for i in range(T['nout']):
        a, b = T['outA'][i], T['outB'][i]; P.append(('a lamp outside', rect(a - 0.21, a + 0.21, b - 0.21, b + 0.21), fl + T['outY'][i] - 0.05, fl + T['outY'][i] + 0.35, 'thing'))
    if T['shedSide'] >= 0:
        o, h, n, L = B.wall_frame(T['shedSide'], we, ws)
        pts = [(o[0] + h[0] * u + n[0] * v, o[1] + h[1] * u + n[1] * v) for u, v in ((T['shedU0'] - 0.05, 0), (T['shedU1'] + 0.05, 0), (T['shedU1'] + 0.05, T['shedDepth'] + 0.06), (T['shedU0'] - 0.05, T['shedDepth'] + 0.06))]
        P.append(('the lean-to', pts, fl, fl + T['shedH'] + 0.03, 'thing'))
    return P
def swing_of(R): return 0.0 if R > 400 else max(13.0 ** 2 / (8 * R), ((14.63 / 2) ** 2 - (10.26 / 2) ** 2) / (2 * R))
summary = []
for T in towers:
    if only and only.lower() not in T['name'].lower(): continue
    dense = B.dense_tracks(W, T['x'], T['z'], 45.0, 0.05); to_ab = T['to_ab']; parts = parts_of(T)
    print('%s: at x %.2f z %.2f, s %.0f; its own east (%.3f, %.3f); the lower floor %.2f m %s the top of rail (%.2f)'
          % (T['name'], T['x'], T['z'], T['s'], T['e'][0], T['e'][1], abs(T['floor']), 'under' if T['floor'] < 0 else 'over', T['rail']))
    worst = (1e9, None, None, None); rows = []
    tracks = [(nm, ti, to_ab(pts)) for nm, ti, pts in dense]
    for name, poly, y0, y1, kind in parts:
        line = []
        for nm, ti, d in tracks:
            dd = poly_dist(d, poly); i = int(np.argmin(dd)); dist = float(dd[i])
            if dist > 9: continue
            R = radius(d, i, 120); sw = swing_of(R)
            if y0 >= CAR_TOP: left_ = None; note = 'above every car (its lowest point %.2f m over the tallest roof)' % (y0 - CAR_TOP)
            elif kind == 'deck' and y1 <= -RAIL + 0.02: left_ = dist - 1.30; note = 'at the ties\' level: %.2f m beyond their ends' % left_; left_ = left_ + ROOM if left_ < 0 else None      # (foul only if it reaches the ties)
            elif kind == 'plat': left_ = dist - 1.55 + ROOM; note = 'a platform\'s deck: %.2f m outside the platforms\' own edge (1.55 m)' % (dist - 1.55)
            else: left_ = dist - HALF - sw; note = '%.2f m beyond a train\'s side' % left_
            line.append('    %-34s %5.2f m  %-10s swing %.2f  %s' % (nm, dist, ('R %.0f m' % R) if R < 400 else 'straight', sw, note))
            if left_ is not None and left_ < worst[0]: worst = (left_, name, nm, (d[i], poly, kind, sw))
        if line: rows.append('  %s, %.2f to %.2f m against the rail:' % (name, y0, y1)); rows += line
    print('\n'.join(rows))
    if worst[1] is None: print('  no part within a car\'s height stands within 9 m of a track'); summary.append((T['name'], None, '', '', ''))
    verdict = 'clear' if worst[1] is None or worst[0] >= ROOM - 1e-6 else 'FOUL'
    if worst[1] is not None: print('  least room beyond a train\'s side for anything within a car\'s height: %.2f m (%s, by %s): %s' % (worst[0], worst[1], worst[2], verdict))
    move = ''
    if verdict == 'FOUL':
        p, poly, kind, sw = worst[3]; q = nearest_on(poly, p); v = q - p; n = np.linalg.norm(v)
        v = v / n if n > 1e-6 else np.array([1.0, 0.0]); need = ROOM - worst[0]
        e = np.array(T['e']); s_ax = np.array([-e[1], e[0]]); w = e * v[0] + s_ax * v[1]
        move = 'move it %.2f m (%.2f m east, %.2f m north) to clear' % (need, w[0] * need, -w[1] * need); print('  ' + move)
    if worst[1] is not None: summary.append((T['name'], worst[0], worst[1], worst[2], verdict + ('; ' + move if move else '')))
    if outdir:
        import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
        os.makedirs(outdir, exist_ok=True); fig, ax = plt.subplots(figsize=(9, 9))
        for nm, ti, d in tracks:
            m = (np.abs(d[:, 0]) < 16) & (np.abs(d[:, 1]) < 16)
            if not m.any(): continue
            dm = d.copy(); dm[~m] = np.nan; ax.plot(dm[:, 0], -dm[:, 1], '-', color='k', lw=1.2)
            t = np.gradient(d, axis=0); t /= np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]; nn = np.stack([-t[:, 1], t[:, 0]], axis=1)
            for off, colr, lw in ((0.7175, '#888', 0.6), (-0.7175, '#888', 0.6), (HALF, '#c33', 0.8), (-HALF, '#c33', 0.8)):
                r = d + nn * off; r[~m] = np.nan; ax.plot(r[:, 0], -r[:, 1], '-', color=colr, lw=lw)
        cols = ['#b08a5a', '#555', '#555', '#555', '#2a6a3a', '#1f4e8c', '#888', '#444', '#7a9a4a', '#cc9', '#333']
        for k, (name, poly, y0, y1, kind) in enumerate(parts):
            pp = np.array(list(poly) + ([poly[0]] if len(poly) > 2 else [])); ax.plot(pp[:, 0], -pp[:, 1], '-', color=cols[k % len(cols)], lw=1.5, label='%s (%.1f to %.1f m)' % (name, y0, y1))
        ax.set_xlim(-13, 13); ax.set_ylim(-13, 13); ax.set_aspect('equal'); ax.grid(alpha=0.3); ax.legend(fontsize=6, loc='upper right')
        ax.set_title('%s as set out, in plan (its own north up; metres from its middle). Black: track centre lines; grey: rails; red: a train\'s sides (1.50 m)' % T['name'], fontsize=8)
        fig.savefig(os.path.join(outdir, 'plan_%s.png' % T['name'].lower().replace(' ', '_')), dpi=100, bbox_inches='tight'); plt.close(fig)
    print()
print('Summary: least room beyond a train\'s side (1.50 m and the swing on a curve) for any part within a car\'s height; %.2f m is asked' % ROOM)
for nm, wst, part, trk, verdict in summary:
    if wst is None: print('  %-28s no track within 9 m' % nm)
    else: print('  %-28s %5.2f m  %-44s %-32s %s' % (nm, wst, part, trk, verdict))
for nm, fn, why in left: print('  %-28s not placed: %s' % (nm, why))
if any('FOUL' in v for _, w_, _, _, v in summary if w_ is not None): raise SystemExit(1)
