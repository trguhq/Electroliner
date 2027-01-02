#!/usr/bin/env python3
"""The North Shore Line's freight trackage as it lay in June 1950: Pettibone Yard and the West Line cut-off at North Chicago,
the interchange tracks at Oakton Street and Racine, Northfield's team yard, the Nash plant's sidings at Kenosha and the
spurs and team tracks of CERA Bulletin 107's maps (docs/DATA.md, "The freight trackage").

tools/build_branches.py calls add() just after the Wilson Avenue yard's and draws what it returns as it draws any other
side track. Each place has a file under data/ (PLACES): every track a line of points (latitude, longitude) from the switch
where it leaves another track to a bumping post or to a second switch, with who owned it, its sources and what is
ESTIMATED or ASSUMED. The points of the larger places are drawn from a few measures by tools/freight_design.py.
A file that says "last": true has its tracks at the very end of the builder's list (and its cars' cuts after all others), so that no other
track there changes its number: for a place laid after the rest was settled.

How a track is laid:
  - "from" (and "to") names the track it leaves: "northbound main" or "southbound main" (our own tracks), "track:<name>"
    (one laid here before it, in any place's file) or "existing" (whatever side track of the builder's list lies nearest,
    within EXISTING_REACH: a passing track, another railroad's track). The end point is put exactly on that track and the
    difference eased out over SNAP_EASE, so the switch lies on the track it leaves whatever small changes the route has
    seen. Or the end meets nothing laid here: "bumper" (a bumping post), "open" (another railroad's line running on
    beyond what is laid: no post, the ballast tapers off), "edge" (cut off there: at a building's wall, or the coping of a
    turntable's pit) or "handover" (it ends exactly where a track the builder lays AFTER these begins: the Chicago & North
    Western's, see hand_over).
  - its rails' height, "level": "beside" (the default) at the height of our own rails abreast of it, less "drop" if one
    is given (the builder's own track of another railroad beside ours lies 0.15 m lower); "between" on one grade from
    the height at one end to the height at the other; "as:<name>" at the height of the named track abreast of it (a yard
    on one level with its lead); [[metres, height], ...] the heights themselves, by the metres along it from its first
    point, rounded off where the grade changes; "plane:<axis>" the height of a yard laid level across, by how far along one
    of the place's "axes" (tools/freight_design.py) a point lies: the place's "planes" have it, {"<axis>": [[metres, height],
    ...]}. At a switch the two tracks are at one height: the leaving track takes the other's there and eases to its own over
    LEVEL_EASE.
  - it is handed over as an explicit run with its heights given in full (as the Wilson yard's are): kind "yard" lies in a
    yard's bed (flag 4), "graded": true has the ground brought to it, cut or filled (flag 8388608, src/world.cpp
    yard_grade: for a yard on ground that has changed since), kind "main" is plain running track, kind "railroad" another
    railroad's, on a bank of its own as the tracks of today's map have it (src/world.cpp, rail_other). No overhead is drawn.
  - "bed": true, or [[from, to], ...] (metres along it): there the ground itself is brought to the track's bed, cut or
    filled, in pieces of 2.5 m, and eased to the land around (flag 268435456, src/world.cpp: BED_GRADED): for a yard away
    from our own line, on the wide ground, whose points stand 25 m apart (Chase Yard, Milwaukee). Such a track needs no
    other cutting and has none.
  - "beyond_towers": true: east of the line it runs behind the power company's towers of the strip beside our east track (BEHIND_TOWERS m or more
    from our northbound track) and is no bar to a tower there (in_bed_points, for tools/build_scene.py), as our passing tracks of the Skokie Valley are not.
  - "spans": [[from, to], ...] (metres along it from its first point): there it is carried on a deck girder span (flag 1,
    as a track on steel is drawn: over a street that passes under it in a cutting), with a bent (flag 2) at each
    distance in "bents".

    python3 tools/freight_tracks.py --check     lay everything on the route as it is and print the figures (no file written;
                                                the side tracks it leaves are read from src/gen/branches.cpp as last built)
    python3 tools/freight_tracks.py --cuts      write src/freight_cuts.h: where cars stand on these tracks (each file's "cars");
                                                and src/turntables.h: the open pits of the turntables (each file's "turntable")
"""
import json, math, os, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLACES = ['data/pettibone_yard_1950.json', 'data/oakton_interchange_1950.json', 'data/racine_interchange_1950.json',
          'data/northfield_team_yard_1950.json', 'data/nash_sidings_1950.json', 'data/freight_spurs_1950.json',
          # the side tracks the period air photographs have and the model lacked (29 December 2026)
          'data/dempster_layover_1950.json', 'data/deerpath_team_track_1950.json', 'data/great_lakes_tracks_1950.json',
          'data/edison_court_yard_1950.json', 'data/zion_tracks_1950.json', 'data/racine_quarry_1950.json',
          'data/chase_yard_1950.json',      # the Chicago & North Western's yard and engine terminal beside our bridge over its line along the Kinnickinnic (1 January 2027)
          'data/cnw_joins_1950.json']       # its Skokie branch south of the interchange, and the crossover at Valley (2 January 2027)
YARD, GRADED, STEEL, BENT = 4, 8388608, 1, 2
LEVELLED = 16777216      # the ground is cut down to this track's bed (src/world.cpp: track_cut): on every track laid here, which is drawn at the height given
BEDDED = 268435456       # the ground is brought to this track's bed, cut or filled, piece by piece (src/world.cpp: BED_GRADED)
LOOSE = ('bumper', 'open', 'handover', 'edge')
SNAP_EASE, LEVEL_EASE, EXISTING_REACH, ROUND = 20.0, 60.0, 12.0, 25.0      # (ROUND: a change of grade is rounded off over so much either side of it)
BEHIND_TOWERS = 10.4     # a track this far east of our northbound track is clear of the power company's towers of the strip (5.6 m out, 2.9 m to each side, and 1.9 m for a car's side: tools/cera_tracks.py, tower_blocked)


def places(root=ROOT):
    out = []
    for f in PLACES:
        fn = os.path.join(root, f)
        if os.path.exists(fn): d = json.load(open(fn)); d['_file'] = f; out.append(d)
    return out

def hand_over(root=ROOT):
    """where the Chicago & North Western's track laid here (traced from the air photograph of 1938 from south of Oakton
    Street) hands over to the track tools/build_branches.py puts back beside ours on to the county line: (s, lateral), or
    None, when the builder starts its own where it always did"""
    for d in places(root):
        if d.get('hand_over'): return float(d['hand_over']['s']), float(d['hand_over']['lat'])
    return None

def _arc(p): return np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
def _resample(p, pitch):
    s = _arc(p); keep = np.concatenate([[True], np.diff(s) > 1e-6]); p = p[keep]; s = s[keep]
    n = max(2, int(round(s[-1] / pitch)) + 1); t = np.linspace(0, s[-1], n)
    return np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1)
def _smooth(u): u = np.clip(u, 0.0, 1.0); return u * u * (3 - 2 * u)
def _nearest(q, P):
    """the point of the polyline P nearest q: the point, how far q is from it, the piece it lies on and how far along that piece"""
    a = P[:-1]; d = P[1:] - P[:-1]; l2 = np.maximum((d * d).sum(1), 1e-12)
    u = np.clip(((q - a) * d).sum(1) / l2, 0, 1); c = a + d * u[:, None]; e = ((c - q) ** 2).sum(1); i = int(np.argmin(e))
    return c[i], math.sqrt(float(e[i])), i, float(u[i])

def _grade(at, x):
    """the heights [[metres, height], ...] at the metres x, each change of grade rounded off"""
    at = np.array(at, float); u, y = at[:, 0], at[:, 1]; w = np.diff(y) / np.diff(u)      # (beyond either end at that end's own grade)
    u = np.r_[u[0] - 1000, u, u[-1] + 1000]; y = np.r_[y[0] - 1000 * w[0], y, y[-1] + 1000 * w[-1]]
    return np.mean([np.interp(x + o, u, y) for o in np.linspace(-ROUND, ROUND, 11)], axis=0)
def _along(q, P):
    """how far along the polyline P the points q lie"""
    a = _arc(P); out = np.empty(len(q))
    for i, v in enumerate(q): c, d, j, u = _nearest(v, P); out[i] = a[j] + u * (a[j + 1] - a[j])
    return out

class _Own:
    """our own line: where a point lies along it and to its right, and its rails' height there"""
    def __init__(self, line, tracks, rail_y, tan, right, step):
        from scipy.spatial import cKDTree
        self.line, self.tracks, self.rail, self.tan, self.right, self.step = line, tracks, rail_y, tan, right, step; self.tree = cKDTree(line)
    def locate(self, q):
        q = np.asarray(q, float).reshape(-1, 2); d, k = self.tree.query(q); rel = q - self.line[k]
        return k * self.step + (rel * self.tan[k]).sum(1), (rel * self.right[k]).sum(1), k
    def height(self, q):
        s, lat, k = self.locate(q); return np.interp(s, np.arange(len(self.rail)) * self.step, self.rail)
    def onto(self, q, which):
        """q moved square across our line onto the northbound track, or the southbound"""
        s, lat, k = self.locate(q); k = int(k[0]); to = 0.0 if which == 'northbound main' else float(self.tracks[k, 3])
        return q + self.right[k] * (to - float(lat[0]))

class _Last(list): last = True      # (tools/build_branches.py puts it at the end of the list)

def lay(env, runs=None, report=None):
    """every track of every place as a run for tools/build_branches.py: [points, heights, flags, weights, ends joined, ends' codes, ends' distances]; and what was done, by name"""
    ROOT_, proj, PITCH, line, rail_y, tan, right = (env[k] for k in ('ROOT', 'proj', 'PITCH', 'line', 'rail_y', 'tan', 'right'))
    own = _Own(line, env['tracks'], rail_y, tan, right, env.get('STEP', 5.0))
    ex_pts = ex_y = None
    if runs:                                                  # the tracks already laid, for "existing": a point every half metre
        P = []; Y = []
        for r_ in runs:
            p = np.asarray(r_[0], float)
            if len(p) < 2: continue
            a = _arc(p); t = np.arange(0, a[-1] + 0.25, 0.5)
            P.append(np.stack([np.interp(t, a, p[:, 0]), np.interp(t, a, p[:, 1])], axis=1)); Y.append(np.interp(t, a, np.asarray(r_[1], float)))
        if P:
            from scipy.spatial import cKDTree
            ex_pts = np.vstack(P); ex_y = np.concatenate(Y); ex_tree = cKDTree(ex_pts)
    laid = {}; out = []; info = {}
    def parent(name, q, what):
        """the end point q put on the track it leaves: the point, the height there (None: our own rails'), the distance moved"""
        if name in ('northbound main', 'southbound main'):
            to = own.onto(q, name); return to, float(own.height(to)[0]), float(np.linalg.norm(to - q))
        if name.startswith('track:'):
            if name[6:] not in laid: raise ValueError('%s: leaves %s, which is not laid before it' % (what, name))
            P, Yp = laid[name[6:]]; c, d, i, u = _nearest(q, P); return c, float(Yp[i] * (1 - u) + Yp[i + 1] * u), d
        if name == 'existing':
            if ex_pts is None: return q, None, -1.0
            d, j = ex_tree.query(q)
            if d > EXISTING_REACH: return q, None, -1.0
            return ex_pts[j].copy(), float(ex_y[j]), float(d)
        raise ValueError('%s: leaves "%s"?' % (what, name))
    for place in places(ROOT_):
        for t in place['tracks']:
            if not t.get('points'): continue
            what = '%s: %s' % (place['_file'], t['name'])
            p = np.array([proj(la, lo) for la, lo in t['points']], float)
            ends = []; arc = _arc(p)
            for e, key in ((0, 'from'), (-1, 'to')):
                if t[key] in LOOSE: ends.append(None); continue
                to, y_, moved = parent(t[key], p[e], what); ends.append((to, y_, moved))
                dist = arc if e == 0 else arc[-1] - arc
                p = p + (to - p[e])[None, :] * _smooth(1 - dist / SNAP_EASE)[:, None]
            q = _resample(p, PITCH); n = len(q); arc = _arc(q)
            lv = t.get('level', 'beside')
            if isinstance(lv, list): y = _grade(lv, arc)
            elif lv.startswith('plane:'): y = _grade(place['planes'][lv[6:]], _along(q, np.array(place['axes'][lv[6:]], float)))
            elif lv == 'beside': y = own.height(q) - float(t.get('drop', 0.0))
            elif lv == 'between':
                y0 = ends[0][1] if ends[0] and ends[0][1] is not None else float(own.height(q[:1])[0])
                y1 = ends[1][1] if ends[1] and ends[1][1] is not None else float(own.height(q[-1:])[0])
                y = y0 + (y1 - y0) * arc / max(arc[-1], 1e-9)
            elif lv.startswith('as:'):
                P, Yp = laid[lv[3:]]; y = np.empty(n)
                for i_ in range(n): c, d, j, u = _nearest(q[i_], P); y[i_] = Yp[j] * (1 - u) + Yp[j + 1] * u
            else: raise ValueError('%s: level "%s"?' % (what, lv))
            for e, en in ((0, ends[0]), (-1, ends[1])):          # at a switch both tracks at one height
                if en is None or en[1] is None: continue
                dist = arc if e == 0 else arc[-1] - arc; w = _smooth(1 - dist / LEVEL_EASE)
                y = y * (1 - w) + en[1] * w
            bed = t.get('bed'); rr = t.get('kind') == 'railroad'
            fl = (YARD if t.get('kind', 'yard') == 'yard' else 0) | (GRADED if t.get('graded') else 0) | (0 if bed or rr else LEVELLED)
            flags = np.full(n, fl, int)
            for a_, b_ in ([[0.0, arc[-1] + PITCH]] if bed is True else bed or []): flags[(arc >= a_ - 0.5 * PITCH) & (arc < b_ - 0.5 * PITCH)] |= BEDDED
            for a_, b_ in t.get('spans', []):                     # on a girder span: the pieces of track that begin within it
                flags[(arc >= a_ - 0.5 * PITCH) & (arc < b_ - 0.5 * PITCH)] = STEEL
            for a_ in t.get('bents', []):
                i_ = int(np.argmin(np.abs(arc - a_)))
                if flags[i_] & STEEL: flags[i_] |= BENT
            laid[t['name']] = (q, y)
            joined = [(ends[e_] is not None and ends[e_][2] >= 0) or t[key] in ('handover', 'edge') for e_, key in ((0, 'from'), (1, 'to'))]
            out.append((_Last if place.get('last') else list)([q, np.asarray(y, float), flags, np.full(n, float(t.get('weight', 1.0))), joined, [0 if t[key] == 'open' else 3 for key in ('from', 'to')], [0.0, 0.0]]))
            info[t['name']] = {'place': place['_file'], 'track': t, 'points': q, 'y': y, 'ends': ends, 'flags': fl, 'joined': joined, 'run': out[-1]}
            if ends[0] is not None and ends[0][2] < 0 or ends[1] is not None and ends[1][2] < 0:
                (report if report is not None else []).append('  ** %s: no track found within %.0f m to leave: laid from where it is given **' % (what, EXISTING_REACH))
    return out, info

def add(runs, env):
    """for tools/build_branches.py: the runs to draw"""
    rep = []; out, info = lay(env, runs, rep)
    by = {}
    for nm, i in info.items(): by.setdefault(i['place'], []).append(i)
    for f, li in by.items():
        print('freight tracks, %s: %d tracks, %.0f m%s' % (f, len(li), sum(len(i['points']) for i in li) * env['PITCH'], '; %d of them graded' % sum(1 for i in li if i['flags'] & GRADED) if any(i['flags'] & GRADED for i in li) else ''))
    for r in rep: print(r)
    return out

def in_bed_points(root=ROOT, pitch=1.0):
    """for tools/build_scene.py: a point every metre of these tracks where they still lie in our own track bed (between our
    outer tracks and a metre beyond: the first metres of a track leaving one of ours, a crossover, a track crossing ours).
    Such track is no bar to a tower of the power company's strip, which stands 5.6 m from our northbound track itself."""
    env, runs = _env(root); out, info = lay(env, runs)
    own = _Own(env['line'], env['tracks'], env['rail_y'], env['tan'], env['right'], env['STEP']); pts = []
    for i in info.values():
        q = i['points']; a = _arc(q); t = np.arange(0, a[-1] + pitch / 2, pitch); p = np.stack([np.interp(t, a, q[:, 0]), np.interp(t, a, q[:, 1])], axis=1)
        s, lat, k = own.locate(p); sb = env['tracks'][k, 3]
        # ... nor is a track marked "beyond_towers" where it runs behind the strip (BEHIND_TOWERS m or more east of our northbound track: the Deerpath
        # team track, the interchange track at Great Lakes, Edison Court's east track), as our own passing tracks of the Skokie Valley do: the towers stand
        # 2.7 to 8.5 m from that track and the side track's cars pass 1 m clear of them. Its turnout, crossing the strip, is a bar to a tower as any track is.
        pts.append(p[((lat > np.minimum(sb, 0.0) - 1.0) & (lat < 1.0)) | ((lat >= BEHIND_TOWERS) if i['track'].get('beyond_towers') else False)])
    return np.vstack(pts) if pts else np.empty((0, 2))

# ---- the cars standing on these tracks ----
def cuts(root=ROOT):
    """every cut of every place: where its first car's end stands and the way the cars run from there (world x, z), its cars, nmin, nmax"""
    sys.path.insert(0, os.path.join(root, 'tools'))
    import freight_design as D
    L = D.Line(root); rows = []; late = []
    for place in places(root):
        # (which cars a cut draws goes by its number in the list: a place that is "last" has its cuts after the districts')
        to = late if place.get('last') else rows
        tr = {t['name']: np.array([L.proj(a, b) for a, b in t['points']], float) for t in place['tracks'] if t.get('points')}
        for c in place.get('cars', {}).get('cuts', []):
            p = tr[c['track']]
            if c.get('end', 'far') == 'far': p = p[::-1]                       # from its bumping post back towards its switch
            off = float(c.get('offset', 3.0)); a, _ = D.at_along(p, off); b, _ = D.at_along(p, off + 40.0)
            to.append((a, b, c['cars'], int(c.get('nmin', 0)), int(c.get('nmax', 0)), '%s, %s' % (os.path.basename(place['_file'])[:-5], c['track'])))
    import districts_1950                                                      # ... and the rows of cars in the yards of the districts traced on the photographs (data/valley_1951.json)
    for t in districts_1950.load(root)['tracks']:
        for c in t.get('cars', []):
            p = np.array([L.proj(a, b) for a, b in t['pts']], float); a, _ = D.at_along(p, c['at']); b, _ = D.at_along(p, c['at'] + 40.0 * c['way'])
            rows.append((a, b, c['cars'], c['n'][0], c['n'][1], '%s, %s' % (os.path.basename(t['file'])[:-5], t['name'])))
    return rows + late

def write_turntables(root=ROOT):
    """src/turntables.h: each place's "turntable": its middle "at" (world x, z), the pit's "radius", the "heading" of its bridge as it stands
    (degrees east of north) and the bridge's "length", and the heights of its "rails", of the "under" side of the roundhouse's model's deck and of the pit's "floor" """
    T = [(t, p) for p in places(root) for t in [p.get('turntable')] if t]
    with open(os.path.join(root, 'src/turntables.h'), 'w') as f:
        f.write('#pragma once\n// Written by tools/freight_tracks.py --cuts from the places\' files ("turntable"): do not edit. The open pits of the turntables (src/world.cpp, build_turn_pits): the middle (x, z), the pit\'s radius,\n'
                '// the height of the rails, of the under side of the bridge\'s deck and of the pit\'s floor, half the bridge\'s length, and the way it stands (x, z).\n'
                'struct TurnPit { float x, z, r, rails, under, floor, half, tx, tz; };\nstatic const TurnPit TURN_PITS[] = {\n')
        for t, p in T:
            h = math.radians(t['heading']); f.write('    {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.5ff, %.5ff},      // %s\n' % (t['at'][0], t['at'][1], t['radius'], t['rails'], t['under'], t['floor'], t['length'] / 2, math.sin(h), -math.cos(h), os.path.basename(p['_file'])[:-5]))
        f.write('    {0, 0, 0, 0, 0, 0, 0, 0, 0}\n};\nstatic const int NTURN_PITS = %d;\n' % len(T))
    print('src/turntables.h: %d' % len(T))

def write_cuts(root=ROOT):
    rows = cuts(root)
    with open(os.path.join(root, 'src/freight_cuts.h'), 'w') as f:
        f.write("// Written by tools/freight_tracks.py --cuts from the places' files (data/pettibone_yard_1950.json and the others, each one's\n"
                "// \"cars\"): do not edit. Where cars stand on the side tracks: from (ax, az) towards (bx, bz), world metres (x east, z south);\n"
                "// the cars a cut is drawn from; between nmin and nmax of them (nmax 0: those cars, always). src/sim.cpp, freight_stand_side.\n")
        f.write('static const SideCut SIDE_CUTS[] = {\n')
        for a, b, cars, nmin, nmax, what in rows:
            f.write('    {%.2ff, %.2ff, %.2ff, %.2ff, "%s", %d, %d},      // %s\n' % (a[0], a[1], b[0], b[1], cars, nmin, nmax, what))
        f.write('    {0, 0, 0, 0, "", 0, 0}\n};\nstatic const int NSIDE_CUTS = %d;\n' % len(rows))
    print('src/freight_cuts.h: %d cuts, %d to %d cars' % (len(rows), sum(r[3] if r[4] else len(r[2]) // 2 for r in rows), sum(r[4] if r[4] else len(r[2]) // 2 for r in rows)))

# ---- a dry run: the route as it is, the side tracks as last built ----
def _env(root=ROOT):
    import csv, re
    meta = json.load(open(os.path.join(root, 'build/route_meta.json'))); line = np.load(os.path.join(root, 'build/route_line.npy')); tracks = np.load(os.path.join(root, 'build/route_tracks.npy'))
    rail = np.array([float(r['rail']) for r in csv.DictReader(open(os.path.join(root, 'build/route_profile.csv')))])
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]; right = np.stack([-tan[:, 1], tan[:, 0]], axis=1)
    cos = math.cos(math.radians(meta['lat0']))
    def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * cos, -math.radians(lat - meta['lat0']) * meta['RM'])
    src = open(os.path.join(root, 'src/gen/branches.cpp')).read(); i = src.index('BRANCH_RAILS_MAIN[] = {'); j = src.index('};', i)
    A = np.array([[float(a) for a in r] for r in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\}', src[i:j])])
    runs = []; cur = []
    for n, r in enumerate(A):
        cur.append(n)
        if int(r[3]) != n + 1:
            if len(cur) >= 2: runs.append([A[cur][:, :2], A[cur][:, 2]])
            cur = []
    return {'ROOT': root, 'proj': proj, 'PITCH': 7.62, 'line': line, 'tracks': tracks, 'rail_y': rail, 'tan': tan, 'right': right, 'STEP': meta['step'], 'meta': meta}, runs

def _crossed(f, s, q):
    """where a track passes from one side of one of our own tracks to the other at a flat angle (f: how far to its right it lies,
    along s; q its points): not where it lies ON that track at a switch (within 0.3 m), only where it is clear of it on one side
    and then on the other; and not a railroad's own line crossing ours squarely (25 degrees or more: a crossing of two railroads)"""
    out = []; last = 0.0; li = 0
    for i, (v, sv) in enumerate(zip(f, s)):
        if abs(v) < 0.3: continue
        if last * v < 0 and abs(v - last) / max(float(np.linalg.norm(q[i] - q[li])), 1e-9) < 0.42: out.append(float(sv))
        last = v; li = i
    return out
def check(root=ROOT, only=None):
    env, runs = _env(root); rep = []; out, info = lay(env, runs, rep)
    own = _Own(env['line'], env['tracks'], env['rail_y'], env['tan'], env['right'], env['STEP'])
    allp = {nm: i['points'] for nm, i in info.items()}
    print('%-24s %7s %-22s %-22s %14s %15s %9s  %s' % ('track', 'length', 'leaves', 'ends on', 'from s, lat', 'to s, lat', 'rail', 'nearest of our tracks; flags'))
    tot = {}; crossers = []
    for nm, i in info.items():
        if only and only not in i['place']: continue
        t = i['track']; q = i['points']; y = i['y']; s, lat, k = own.locate(q)
        sb = env['tracks'][k, 3]; d_own = np.minimum(np.abs(lat), np.abs(lat - sb))
        cr = [c_ for T_ in (0.0, 1.0) for c_ in _crossed(lat - T_ * sb, s, q)]
        mv = ['%s (%.2f m)' % (t[key], en[2]) if en is not None else {'bumper': 'a bumping post', 'open': 'runs on (open)', 'handover': "the builder's C&NW", 'edge': 'cut off (edge)'}[t[key]] for key, en in (('from', i['ends'][0]), ('to', i['ends'][1]))]
        g = np.abs(np.diff(y)) / np.maximum(np.linalg.norm(np.diff(q, axis=0), axis=1), 1e-9)
        far = np.nonzero(d_own > 2.2)[0]; clr = 's %.0f' % s[far[0]] if len(far) and far[0] > 0 else ('s %.0f' % s[far[-1]] if len(far) and far[-1] < len(q) - 1 else '-')
        print('%-24s %6.0f m %-22s %-22s %7.0f %+6.1f %8.0f %+6.1f %6.2f..%6.2f  %.1f m%s; clear of them from %s; grade to %.2f%%; %s' % (
            nm, (len(q) - 1) * env['PITCH'], mv[0][:22], mv[1][:22], s[0], lat[0], s[-1], lat[-1], y.min(), y.max(), d_own[1:-1].min() if len(q) > 2 else d_own.min(),
            ' (crosses a track of ours on the level at s = %s)' % ', '.join('%.0f' % c_ for c_ in sorted(cr)) if cr else '',
            clr, 100 * g.max(), ('yard' if i['flags'] & YARD else 'running') + (', graded' if i['flags'] & GRADED else '') + (', %.0f m on girder spans' % (int((np.asarray(i['run'][2]) & STEEL).astype(bool).sum()) * env['PITCH']) if (np.asarray(i['run'][2]) & STEEL).any() else '')))
        if cr: crossers.append('** %s crosses one of our own two tracks on the level at s = %s: a laid track joins the nearer of our tracks by a switch and never crosses one (the owner, 26 December 2026) **' % (nm, ', '.join('%.0f' % c_ for c_ in sorted(cr))))
        tot.setdefault(i['place'], [0, 0.0]); tot[i['place']][0] += 1; tot[i['place']][1] += (len(q) - 1) * env['PITCH']
    for c_ in crossers: print(c_)
    if not crossers: print('none of these tracks crosses one of our own two tracks')
    for f, (n, m) in tot.items(): print('%s: %d tracks, %.0f m' % (f, n, m))
    # no two of these tracks nearer than a car's width where they are not at a switch
    from scipy.spatial import cKDTree
    names = [nm for nm in info if not only or only in info[nm]['place']]; worst = []
    for a_ in range(len(names)):
        ta = cKDTree(allp[names[a_]])
        for b_ in range(a_ + 1, len(names)):
            d, j = ta.query(allp[names[b_]]); pb = allp[names[b_]]
            arc_b = _arc(pb); pa = allp[names[a_]]; arc_a = _arc(pa)
            for i_ in np.nonzero(d < 3.6)[0]:
                ea = min(arc_a[j[i_]], arc_a[-1] - arc_a[j[i_]]); eb = min(arc_b[i_], arc_b[-1] - arc_b[i_])
                if min(ea, eb) > 45.0: worst.append((float(d[i_]), names[a_], names[b_], float(min(ea, eb))))
    if worst:
        seen = {}
        for d, a_, b_, e in sorted(worst): seen.setdefault((a_, b_), (d, e))
        for (a_, b_), (d, e) in seen.items(): print('  ** %s and %s come within %.1f m of one another %.0f m from the nearest switch **' % (a_, b_, d, e))
    else: print('no two of these tracks within 3.6 m of one another more than 45 m from a switch of one of them')
    # none of them through a station's platform (the Oakton lead ran through the north end of Oakton Street's west platform
    # to its switch until 0.2.88; the owner, 26 December 2026: no track joins the main line through a station)
    hit = platform_clash(root, env, own, {nm: info[nm] for nm in names})
    for st, nm, n, s0, s1, l0, l1 in hit: print("  ** %s runs through a platform of %s: %d points, s %.0f to %.0f, %.1f to %.1f m from our northbound track **" % (nm, st, n, s0, s1, l0, l1))
    if not hit: print("none of these tracks within 1.3 m of a station's platform")
    # no two switches on top of one another in a main track: these tracks' own, and the passing tracks' and crossovers' as laid (tools/cera_tracks.py).
    # (Until 29 December 2026 a spur by rule left the northbound main 10 m short of the Lake Avenue siding's south switch.)
    sw = switches(root, env, own, {nm: info[nm] for nm in info})
    close = [(a_, b_) for i_, a_ in enumerate(sw) for b_ in sw[i_ + 1:] if a_[1] == b_[1] and a_[2] != b_[2] and abs(a_[0] - b_[0]) < SWITCH_GAP]
    for a_, b_ in close: print('  ** two switches in the %s main %.0f m apart: %s at s %.0f, %s at s %.0f **' % ({'N': 'northbound', 'S': 'southbound'}[a_[1]], abs(a_[0] - b_[0]), a_[2], a_[0], b_[2], b_[0]))
    if not close: print('no two switches in one main track within %.0f m of one another (%d switches: these tracks\' and the passing tracks\' and crossovers\')' % (SWITCH_GAP, len(sw)))
    for r in rep: print(r)
    return info

SWITCH_GAP = 20.0        # the least between two switches' points in one main track (the plan of the passing tracks and crossovers keeps 30 m: tools/cera_tracks.py)
def switches(root, env, own, info):
    """every switch in one of our two main tracks: (s, 'N' or 'S', whose), from these tracks' ends and the passing tracks and crossovers as laid"""
    out = []
    for nm, i in info.items():
        for e, key in ((0, 'from'), (-1, 'to')):
            if i['track'][key] in ('northbound main', 'southbound main'): out.append((float(own.locate(i['points'][e])[0][0]), 'N' if i['track'][key][0] == 'n' else 'S', nm))
    fn = os.path.join(root, 'data/cera107_laid.json')
    if os.path.exists(fn):
        d = json.load(open(fn))
        for name, a, b, side, ends, why, off, turn in d['passing']:
            for e, at in (('S', a), ('N', b)):
                if e in ends: out.append((float(at), 'N' if side > 0 else 'S', name))
        for name, s0 in d['crossovers']: out += [(float(s0), 'S', name), (float(s0) + 70.0, 'N', name)]
    return sorted(out)

def platform_clash(root, env, own, info):
    """the tracks that come within 1.3 m of a platform of one of our stations (the platforms as src/world.cpp lays them: by the
    station's record where it has one, data/stations_1950.json, else by its kind: its stretch along our line, and from `in` to
    `out` metres outside our outer tracks): station, track, points, where"""
    sys.path.insert(0, os.path.join(root, 'tools'))
    import stations_1950 as S50
    rows = [r for r in S50.scene_rows(root) if r['kind'] in S50.KIND_PLAT]      # HALT, STOP, LOCAL, MAIN, GRADE
    out = []
    for nm, inf in info.items():
        q = np.asarray(inf['points'])[:, :2]; s, lat, k = own.locate(q); left = np.minimum(env['tracks'][k, 3], 0.0)
        for r in rows:
            (a, b), outw = S50.extent(r), S50.KIND_PLAT[r['kind']][3]
            # (anywhere from the outside of one platform to the outside of the other: a switch or a crossover between a station's
            # platforms is a fault as much as a track through one: the south crossover at Pettibone was first drawn through Downey's)
            m = (s > a - 3) & (s < b + 3) & (lat < outw + 1.3) & (lat > left - outw - 1.3)
            if m.any(): out.append((r['name'], nm, int(m.sum()), float(s[m].min()), float(s[m].max()), float(lat[m].min()), float(lat[m].max())))
    return out

if __name__ == '__main__':
    if '--cuts' in sys.argv: write_cuts(); write_turntables()
    elif '--check' in sys.argv: check(only=sys.argv[sys.argv.index('--check') + 1] if len(sys.argv) > sys.argv.index('--check') + 1 else None)
    else: print(__doc__)
