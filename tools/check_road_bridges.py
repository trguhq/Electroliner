#!/usr/bin/env python3
"""The road bridges over water as the scene builder will make them, without building the scene.

Runs tools/build_scene.py's own first part (the map's ways, the rules for the bridges over water, the
roads: under a minute, and nothing is written) and prints, for every bridge whose roads those rules
change, what was drawn before and what will be drawn: each piece's class, whether it is a deck, its
width, length and ends; and a line of summary, decks before and after. (The builder notes both itself:
the pieces as they were in _road_was, the new ones in _new_pieces.)

  python3 tools/check_road_bridges.py                  the figures (LINE=evanston: that line's)
  python3 tools/check_road_bridges.py --plan DIR       and a plan of each bridge, before and after, as DIR/<name>.png
  python3 tools/check_road_bridges.py --lots           and proof that the parking lots are placed clear of the same
                                                       road points as before (a second run of the builder's first
                                                       part with the bridges' rules switched off: a minute more)

It reads the same inputs as the scene build (build/scene/osm_*.json, the route) and takes about 3 GB
for that minute: run it under the lock that the scene build uses.
What it cannot show is what the rest of the build makes of the roads (intersections, traffic paths,
trees, parking lots): docs/DATA.md, "Road bridges over water", says what the full build printed.
"""
import os, sys, math
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILDER = os.path.join(ROOT, 'tools', 'build_scene.py')

def run_roads(rules=True):
    """the builder's namespace after its roads are made (rules False: with the bridges' rules left out, as it was before)"""
    src = open(BUILDER).read()
    src = src[:src.index('# ---- water: rivers')]
    if not rules: os.environ['BRIDGES_AS_MAPPED'] = '1'      # (the builder's own switch)
    else: os.environ.pop('BRIDGES_AS_MAPPED', None)
    ns = {'__file__': BUILDER, '__name__': 'roads_only'}
    sys.path.insert(0, os.path.dirname(BUILDER))
    out = sys.stdout; sys.stdout = sys.stderr
    try: exec(compile(src, BUILDER, 'exec'), ns)
    finally: sys.stdout = out; os.environ.pop('BRIDGES_AS_MAPPED', None)
    return ns

def dense(p, step=2.0):
    out = [p[0]]
    for a, b in zip(p[:-1], p[1:]):
        n = max(1, int(np.linalg.norm(b - a) / step))
        for k in range(1, n + 1): out.append(a + (b - a) * k / n)
    return np.array(out)
def plen(p): return float(np.linalg.norm(np.diff(p, axis=0), axis=1).sum())
def lot_points(pieces):
    """the points the parking lots are kept clear of (the builder's own sampling: every 6 m or less along each piece), counted"""
    from collections import Counter
    c = Counter()
    for kind, width, p in pieces:
        for a, b in zip(p[:-1], p[1:]):
            m = max(1, int(np.linalg.norm(b - a) / 6))
            for k in range(m + 1):
                q = a + (b - a) * k / m; c[(round(float(q[0]), 2), round(float(q[1]), 2), round((14 if kind == 4 else width / 2) + 3.5, 2))] += 1
    return c

if __name__ == '__main__':
    ns = run_roads()
    from scipy.spatial import cKDTree
    line = ns['line']; STEP = ns['STEP']; ltree = cKDTree(line)
    roads = ns['roads']; newp = ns['_new_pieces']; whole = ns['_whole']
    name_of = {id(w): w['tags'].get('name') for w in list(ns['_road_new'].values()) + list(ns['_bridge_gone'].values())}
    after = [(np.asarray(r[4], float), r[3], r[1], r[2], name_of.get(whole.get(id(r[4])))) for r in roads if id(r[4]) in newp]
    before = [(np.asarray(q, float), w, k, fl, nm) for q, w, k, fl, nm in ns['_road_was']]
    allp = [(0, x) for x in before] + [(1, x) for x in after]
    # the bridges: pieces within 45 m of one another are one bridge's
    par = list(range(len(allp)))
    def find(i):
        while par[i] != i: par[i] = par[par[i]]; i = par[i]
        return i
    pts = [dense(x[0], 4.0) for _, x in allp]; trees = [cKDTree(q) for q in pts]
    for i in range(len(allp)):
        for j in range(i + 1, len(allp)):
            if np.abs(pts[i].mean(0) - pts[j].mean(0)).max() > 700: continue
            if trees[i].sparse_distance_matrix(trees[j], 45.0, output_type='coo_matrix').nnz: par[find(i)] = find(j)
    groups = {}
    for i in range(len(allp)): groups.setdefault(find(i), []).append(i)
    rows = []
    for g in groups.values():
        bf = [allp[i][1] for i in g if allp[i][0] == 0]; af = [allp[i][1] for i in g if allp[i][0] == 1]
        decks = [x for x in bf + af if x[3] & 1]; ref = decks if decks else bf + af
        c = np.vstack([x[0] for x in ref]).mean(0); d, k = ltree.query(c)
        names = [x[4] for x in decks if x[4]] or [x[4] for x in bf + af if x[4]]
        rows.append((k * STEP / 1609.344, max(set(names), key=names.count) if names else '(unnamed)', c, float(d), bf, af))
    rows.sort(key=lambda r: r[0])
    def summ(lst):
        dk = [x for x in lst if x[3] & 1]
        return ('%d deck%s (%s m wide; %s m long)' % (len(dk), '' if len(dk) == 1 else 's', ' + '.join('%.1f' % x[1] for x in dk), ', '.join('%.0f' % plen(x[0]) for x in dk))) if dk else 'no deck'
    print('road bridges over water whose roads the builder changes: %d (%s)' % (len(rows), 'LINE=' + ns['LINE'] if ns['LINE'] else 'the main line'))
    for mi, nm, c, d, bf, af in rows:
        print('\n%s, %.2f mi, %.0f m from the line (x %.0f, z %.0f): %s  ->  %s' % (nm, mi, d, c[0], c[1], summ(bf), summ(af)))
        for label, lst in (('before', bf), ('after ', af)):
            for q, w, k, fl, n_ in sorted(lst, key=lambda x: (-(x[3] & 1), x[0][0][1], x[0][0][0])):
                print('   %s  %-6s class %d  %4.1f m wide  %4.0f m  (%.1f, %.1f) -> (%.1f, %.1f)%s' % (label, 'deck' if fl & 1 else 'tunnel' if fl & 2 else 'street', k, w, plen(q), q[0][0], q[0][1], q[-1][0], q[-1][1],
                      '  %d points' % len(q) if len(q) > 2 else ''))
    if '--lots' in sys.argv:
        old = run_roads(rules=False)
        a = lot_points([(r[1], r[3], np.asarray(r[4], float)) for r in old['roads']])
        b = lot_points([(r[1], r[3], np.asarray(r[4], float)) for r in roads if id(r[4]) not in newp] + [(k, w, q) for q, w, k, fl, nm in before])
        print('\nthe road points the parking lots are kept clear of: %d before; %d now (the unchanged roads and those noted as they were); only before %d, only now %d, counted differently %d'
              % (sum(a.values()), sum(b.values()), len(set(a) - set(b)), len(set(b) - set(a)), sum(1 for k in a if k in b and a[k] != b[k])))
        print('road pieces: %d before, %d now' % (len(old['roads']), len(roads)))
    if '--plan' in sys.argv:
        out = sys.argv[sys.argv.index('--plan') + 1]; os.makedirs(out, exist_ok=True)
        import matplotlib; matplotlib.use('Agg')
        import matplotlib.pyplot as plt
        from matplotlib.patches import Polygon
        water = [r for _, _, r in ns['_bwb']]
        ctx = [(np.asarray(r[4], float), r[3], r[2]) for r in roads if r[1] <= 3 and id(r[4]) not in newp]
        def band(q, w):
            d = np.gradient(q, axis=0); d /= np.maximum(np.linalg.norm(d, axis=1), 1e-9)[:, None]; n = np.stack([-d[:, 1], d[:, 0]], 1) * w / 2
            return np.vstack([q + n, (q - n)[::-1]])
        for mi, nm, c, d, bf, af in rows:
            allq = np.vstack([x[0] for x in bf + af]); lo, hi = allq.min(0) - 45, allq.max(0) + 45
            span = max(hi - lo); mid = (lo + hi) / 2; lo, hi = mid - span / 2, mid + span / 2
            fig, axs = plt.subplots(1, 2, figsize=(11, 5.6), dpi=110)
            for ax, lst, label in ((axs[0], bf, 'before: ' + summ(bf)), (axs[1], af, 'after: ' + summ(af))):
                ax.set_facecolor('#e9e6dc')
                for r in water:
                    if r[:, 0].max() < lo[0] or r[:, 0].min() > hi[0] or r[:, 1].max() < lo[1] or r[:, 1].min() > hi[1]: continue
                    ax.add_patch(Polygon(r, closed=True, fc='#a9c9e6', ec='#7fa8cc', lw=0.6))
                for q, w, fl in ctx:
                    if q[:, 0].max() < lo[0] or q[:, 0].min() > hi[0] or q[:, 1].max() < lo[1] or q[:, 1].min() > hi[1]: continue
                    ax.add_patch(Polygon(band(q, w), closed=True, fc='#8d8d8d' if fl & 1 else '#c4c4c4', ec='none'))
                for q, w, k, fl, n_ in lst:
                    ax.add_patch(Polygon(band(q, w), closed=True, fc='#b5402a' if fl & 1 else '#5c6f8a', ec='black', lw=0.5, alpha=0.9))
                    ax.plot(q[:, 0], q[:, 1], color='white', lw=0.7, marker='.', ms=3)
                ax.set_xlim(lo[0], hi[0]); ax.set_ylim(hi[1], lo[1]); ax.set_aspect('equal'); ax.set_title(label, fontsize=9)
                ax.plot([lo[0] + 8, lo[0] + 28], [hi[1] - 8, hi[1] - 8], color='black', lw=2); ax.text(lo[0] + 8, hi[1] - 11, '20 m', fontsize=7)
                ax.tick_params(labelsize=6)
            fig.suptitle('%s (%.2f mi): red, its decks; blue, its streets as changed; grey, the streets unchanged (dark: other decks). North is up; metres east and south.' % (nm, mi), fontsize=9)
            fig.tight_layout()
            fn = os.path.join(out, '%05.2f_%s.png' % (mi, ''.join(ch if ch.isalnum() else '_' for ch in nm)))
            fig.savefig(fn); plt.close(fig); print('plan:', fn)
