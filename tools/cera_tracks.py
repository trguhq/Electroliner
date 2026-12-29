"""The North Shore Line's passing tracks and main-line crossovers north of Howard Street, laid as CERA Bulletin 107's track
maps give them (data/cera107_track.json; docs/DATA.md, "CERA Bulletin 107's track maps scaled to the line").

tools/build_branches.py calls chains() and lays what it returns as it lays any crossover of the route's own (code 4), and
writes PASSING (the list the trains use, src/gen/passing.cpp).

A passing track lies outside its main track, east of the northbound main or west of the southbound: 4.27 m from it on the
Milwaukee Division, and on the Skokie Valley Route 11 m east, beyond the power company's steel towers, which stand 2.7 to
8.5 m east of the northbound track (the company's cross-section of the route keeps 31 ft 6 in beyond its tower strip "for
two more tracks"; that the sidings lay there, and how far out, is ASSUMED: the maps draw them clear of the main tracks and
no more). The maps show two kinds. Four are joined to the main at both ends (Lake Avenue, Northfield, Northbrook, Zion's east track); the others
are joined at one end only, always the end a train of that main passes last (east tracks at their north end, west tracks
at their south end), so that no switch faces the traffic: a train runs by, stops clear and backs in.
"""
import json, os
import numpy as np

XO_FROM = 35000.0                         # crossovers are laid north of Dempster Street only
OFF, TURN, XO_LEN = 4.27, 60.0, 70.0      # a passing track's distance from its main; the length of a turnout's lead as drawn; a crossover's length
SKOKIE_TO, SKOKIE_OFF, SKOKIE_TURN = 62800.0, 11.0, 110.0      # to South Upton the power company's towers stand beside the east track: a track east of it lies beyond them

# name in the readings file; the ends joined to the main (S, N); the model's own from, to where it cannot follow the map; why
SIDINGS = [
    ('Lake Av. Siding', 'SN', 38680.0, 39235.0, 'moved 60 m south, so that each turnout crosses the tower strip between two towers'),
    ('Passing Track; Wagner Brothers', 'SN', 41345.0, 41810.0, 'brought back to the main short of Willow Road (the map carries it on behind the east platform to a switch about 330 m north of the road), each turnout between two towers'),
    ('Northbrook Siding', 'SN', 45610.0, 46310.0, 'put between Sunset Ridge Road and Dundee Road, inside the 220 m the map leaves open there, each turnout between two towers'),
    ('Zion Passing Track (& Team) (east)', 'SN', 83760.0, None, 'begun north of the east platform, behind which the map carries it'),
    ('Winthrop Harbor Passing Track', 'N', 86925.0, None, "its dead end kept clear of the model's east platform (the model's station stands 120 m north of the timetable's)"),
    ('51st St. Siding', 'N', 98965.0, None, 'its dead end kept clear of 52nd Street'),
    ('Racine Passing Track', 'N', 113565.0, 113715.0, 'between 13th Street and Washington Avenue'),
    ('Four Mile Passing Track', 'N', None, None, ''),
    ('Six Mile Passing Track', 'S', 125060.0, None, "begun north of the model's west platform"),
    ('Oakwood Road Passing Track', 'N', 130200.0, 130395.0, 'moved 70 m south, clear of Pennsylvania Avenue'),
    ('Oak Creek Passing Track', 'N', 132280.0, 132585.0, 'ended short of Nicholson Road'),
]
# Tracks the maps show beside the main that are NOT laid, and why (docs/DATA.md)
NOT_LAID = {
    'Briergate Siding': 'a lead and three stubs west of the station, their places not traced',
    'Zion Passing Track (west)': "it lay behind the west platform and over Salem Boulevard's bridge",
    'Kellys Siding': 'among the tracks of South Upton Junction',
    "Downey's Storage": 'its ends not made out',
    'Northfield Siding (Track #9 - Hubbard Woods Lumber & Coal)': 'its place not sure',
    '63rd St. Siding (Kenosha Electric Ry. Connection)': 'a connection to the street railway, beside the Kenosha station',
    '12th St. Switching Lead': 'installed in or before 1954: not known to be there in 1950',
    'Switching Lead': 'Howard to Dempster: among the Weber district tracks of today\'s map',
    'Kostner Siding (Krenn & Dato)': 'Howard to Dempster: as above',
    'Town of Lake Siding': 'its place not sure',
    'Pettibone Yard Lead': 'part of the yard, not laid',
}
# crossovers the maps name that are not between the two main tracks of our line, or not in place in 1950
XO_SKIP = ('(22nd St. Crossover #28)', 'Virginia St. Crossovers', '(Crossover) between tracks 4 and 5', 'scissors in the throat', '(Express Station Crossover)', "(Blodgett's Crossover)")

def _smooth(u): u = np.clip(u, 0.0, 1.0); return u * u * (3 - 2 * u)

def ease(s, a, b, ends, turn):
    """how far out a passing track is at s (0 on the main, 1 at its full distance): eased over `turn` from a joined end"""
    e = np.ones_like(np.asarray(s, float))
    if 'S' in ends: e = e * _smooth((s - a) / turn)
    if 'N' in ends: e = e * _smooth((b - s) / turn)
    return e

def plan(env):
    """the passing tracks (name, a, b, side, ends, note) and crossovers (name, s0) to lay, and a report of what was done with each"""
    ROOT, STEP, line, sb, avoid, spans, howard = (env[k] for k in ('ROOT', 'STEP', 'line', 'sb', 'avoid', 'spans', 'howard'))
    items = json.load(open(os.path.join(ROOT, 'data/cera107_track.json')))['items']
    by = {d['name']: d for d in items if d['kind'] == 'siding'}
    L = (len(line) - 3) * STEP; rep = []; out = []
    def clear(s0, s1, pad=22.0):                                # avoid: stretches of the line a gated crossing or a station's platforms take up
        return (not any(v0 - pad < s1 and v1 + pad > s0 for v0, v1 in avoid) and not any(a < s1 + 15 and b > s0 - 15 for a, b in spans) and s0 > howard + 300 and s1 < L)
    for name, ends, a_, b_, why in SIDINGS:
        d = by[name]; lo, hi = sorted((d['s_from'], d['s_to']))
        a = float(a_ if a_ is not None else lo); b = float(b_ if b_ is not None else hi); side = 1 if d['side'] == 'east' else -1
        a = round(a / STEP) * STEP; b = round(b / STEP) * STEP
        off, turn = (SKOKIE_OFF, SKOKIE_TURN) if side > 0 and b < SKOKIE_TO else (OFF, TURN)
        ok = clear(a, b, 4.0)
        rep.append('passing track %-36s %s side, %4.1f m out, %6.0f to %6.0f (%.2f to %.2f mi, %3.0f m; the map: %.0f to %.0f), joined %s%s%s' % (
            name, d['side'], off, a, b, a / 1609.344, b / 1609.344, b - a, lo, hi, {'SN': 'at both ends', 'N': 'at its north end', 'S': 'at its south end'}[ends], '; ' + why if why else '', '' if ok else '  ** NOT CLEAR of a crossing, station or bridge **'))
        out.append((name, a, b, side, ends, why, off, turn))
    xo = []
    for d in items:
        if d['kind'] != 'crossover' or d.get('in1950') is False or any(d['name'].startswith(x) for x in XO_SKIP) or d['map'] in (21, 27): continue
        if d['s'] < XO_FROM: rep.append('crossover %-44s at %6.0f: not laid (Howard to Dempster: the tracks there are today\'s map\'s)' % (d['name'], d['s'])); continue
        if d.get('state1963') == 'removed' and d.get('in1950') is not True: continue          # removed before 1963 and not known to be there in 1950
        s0 = None
        for sh in sorted(range(-150, 151, 5), key=abs):                                        # at its mapped place, or the nearest clear 70 m within 150 m of it
            c0 = round((d['s'] - XO_LEN / 2 + sh) / STEP) * STEP
            if clear(c0, c0 + XO_LEN) and not any(abs(c0 - x[1]) < XO_LEN + 10 for x in xo):
                # not across a passing track's own switch on either main
                if any(('S' in e and abs(c0 + XO_LEN / 2 - (a + 30.0)) < 30.0 + XO_LEN / 2) or ('N' in e and abs(c0 + XO_LEN / 2 - (b - 30.0)) < 30.0 + XO_LEN / 2) for _, a, b, _, e, _, _, _ in out): continue
                s0 = float(c0); break
        if s0 is None: rep.append('crossover %-44s at %6.0f: NOT LAID (no clear 70 m within 150 m)' % (d['name'], d['s'])); continue
        xo.append((d['name'], s0)); rep.append('crossover %-44s the map %6.0f, laid %6.0f to %6.0f (%.2f mi)%s' % (d['name'], d['s'], s0, s0 + XO_LEN, s0 / 1609.344, '' if abs(s0 + XO_LEN / 2 - d['s']) < 6 else ', moved %+.0f m' % (s0 + XO_LEN / 2 - d['s'])))
    for n, w in NOT_LAID.items(): rep.append('not laid: %s (%s)' % (n, w))
    return out, xo, rep

PLATFORMS = {2: (-125.0, -5.0), 3: (-95.0, 8.0), 7: (-95.0, 8.0), 8: (-70.0, 6.0)}      # each kind of station's platforms about its place (tools/build_scene.py, src/sim.cpp)
def avoid_list(ROOT):
    """the stretches of the line that gated crossings and stations' platforms take up, from the scene as last built (build/scene_map.json):
    the scene places them from the route's line, which these tracks do not change"""
    m = json.load(open(os.path.join(ROOT, 'build/scene_map.json')))
    out = [(c[0] - 12.0, c[0] + 12.0) for c in m['cross']]
    # (29 December 2026: the scene builder writes where each station's platforms lie, 'platforms' in the order of 'stations'; a
    # station placed from its record, data/stations_1950.json, has them where the photographs do, not by its kind)
    pl = m.get('platforms')
    if pl: out += [(e[0] - 3, e[1] + 3) for (s, k, n), e in zip(m['stations'], pl) if e and k in PLATFORMS]
    else: out += [(s + PLATFORMS[k][0] - 3, s + PLATFORMS[k][1] + 3) for s, k, n in m['stations'] if k in PLATFORMS]
    return out

LAID = 'data/cera107_laid.json'
def laid(ROOT):
    """what is laid, as last planned (python3 tools/cera_tracks.py --write): the plan is kept in the repository, so that the
    side tracks do not move when a later scene build shifts a crossing by a metre"""
    d = json.load(open(os.path.join(ROOT, LAID)))
    return [tuple(r) for r in d['passing']], [tuple(r) for r in d['crossovers']], d['report']

def chains(env):
    """(points, codes) for every passing track and crossover; the list for the trains; the report"""
    STEP, line, right, sb = (env[k] for k in ('STEP', 'line', 'right', 'sb'))
    sid, xo, rep = laid(env['ROOT']); ch = []
    for name, a, b, side, ends, why, off, turn in sid:
        s = np.arange(a, b + 0.1, STEP); k = (s / STEP).astype(int); e = ease(s, a, b, ends, turn)
        lat = off * e if side > 0 else sb[k] - off * e
        ch.append((line[k] + right[k] * lat[:, None], np.full(len(s), 4)))
    for name, s0 in xo:                                                                       # every one a trailing crossover: off the southbound main at its south end, on to the northbound at its north
        s = np.arange(s0, s0 + XO_LEN + 0.1, STEP); k = (s / STEP).astype(int); u = _smooth((s - s0) / XO_LEN)
        ch.append((line[k] + right[k] * (sb[k] * (1 - u))[:, None], np.full(len(s), 4)))
    passing = [(a, b, float(side), float(('S' in ends) * 1 + ('N' in ends) * 2), off, turn) for name, a, b, side, ends, why, off, turn in sid]
    return ch, passing, rep

# The power company's towers (tools/build_scene.py) and these tracks. A tower stands 5.6 m east of the northbound track, its
# footprint 2.9 m each way; a car is 1.5 m to each side of its track's centre.
def tower_blocked(rows, s, lat, half, reach=None):
    """does a tower centred `lat` east of the northbound track at s stand in the way of a passing track (rows: the list for
    the trains)? Only where a turnout crosses the strip: the track's own length lies beyond the towers."""
    reach = half + 2.5 if reach is None else reach
    for a, b, side, ends, off, turn in rows:
        if side < 0 or s + reach <= a or s - reach >= b: continue
        ss = np.linspace(max(a, s - reach), min(b, s + reach), 9)
        la = off * ease(ss, a, b, ('S' if int(ends) & 1 else '') + ('N' if int(ends) & 2 else ''), turn)
        if ((la > lat - half - 1.9) & (la < lat + half + 1.9)).any(): return True
    return False

def own_points(env, pitch=1.0):
    """a point every metre along every track laid here: the scene's builder tells these from other companies' track by them"""
    ch, passing, rep = chains(env); out = []
    for p, c in ch:
        d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; t = np.arange(0, d[-1] + pitch / 2, pitch)
        out.append(np.stack([np.interp(t, d, p[:, 0]), np.interp(t, d, p[:, 1])], axis=1))
    return np.vstack(out), passing

# ---- crossing protection ----
# What guards each level crossing of the scene: 0 automatic gates with flashers (the scene's own kind, and that of every
# crossing the maps do not show otherwise), 1 an automatic wigwag, 2 automatic flashers without gates. The maps give the
# protection as it stood at abandonment in January 1963. A wigwag of 1963 was one in 1950 (none was installed new so late); a
# crossing the maps give gates may have had a wigwag or flashers in 1950 and is left with the scene's gates (ASSUMED).
PROT_GATES, PROT_WIGWAG, PROT_FLASHERS = 0, 1, 2
_WORDS = {'east', 'west', 'north', 'south', 'road', 'street', 'avenue', 'boulevard', 'drive', 'highway', 'the', 'at', 'of'}
def _names(n):
    """the names a crossing goes by, each cut down to its own words: 'Lebanon Avenue (30th Street)' -> {'lebanon', '30th'}"""
    out = set()
    for part in n.replace('(', '/').replace(')', '').split('/'):
        w = [x for x in part.split(',')[0].lower().replace('.', '').split() if x not in _WORDS]
        if w: out.add(' '.join(w))
    return out
def crossing_protection(ROOT, crossings):
    """for each (s, name) of the scene's crossings: its kind, and a line saying which mapped crossing it was taken from. A
    crossing takes a mapped one of its own name within 250 m, or else the nearest mapped one within that one's uncertainty
    and 30 m more, 60 m at most."""
    items = [d for d in json.load(open(os.path.join(ROOT, 'data/cera107_track.json')))['items'] if d['kind'] == 'crossing']
    kinds = []; rep = []
    for s, name in crossings:
        byname = [d for d in items if abs(d['s'] - s) <= 250 and _names(d['name']) & _names(name)]
        near = [d for d in items if abs(d['s'] - s) <= min(60.0, d.get('unc', 30.0) + 30.0)]
        d = min(byname or near, key=lambda d: abs(d['s'] - s)) if (byname or near) else None
        pr = d['protection1963'] if d else ''
        k = PROT_WIGWAG if 'wigwag' in pr else PROT_FLASHERS if pr.startswith('automatic flashers') else PROT_GATES
        kinds.append(k)
        rep.append('%7.0f  %-30s %-8s %s' % (s, name[:30], ('gates', 'WIGWAG', 'FLASHERS')[k], ('map %d "%s" at %.0f (%+.0f m): %s' % (d['map'], d['name'], d['s'], d['s'] - s, pr)) if d else 'not on the maps as read'))
    return kinds, rep

if __name__ == '__main__':
    import sys
    if '--crossings' in sys.argv:           # a dry run against the scene as last built: what the next scene build will give each crossing
        import re
        ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        src = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read(); i = src.index('static const SceneCrossing crossings[]'); j = src.index('};', i)
        cr = [(float(a), n) for a, n in re.findall(r'\{([\d.]+), -?[\d.e-]+f, -?[\d.e-]+f, [\d.]+f, "([^"]*)"', src[i:j])]
        kinds, rep = crossing_protection(ROOT, cr)
        print('\n'.join(rep)); print('%d crossings: %d gates, %d wigwags, %d flashers' % (len(cr), kinds.count(0), kinds.count(1), kinds.count(2)))
        sys.exit(0)
    ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy')); trk = np.load(os.path.join(ROOT, 'build/route_tracks.npy'))
    avoid = avoid_list(ROOT)
    sid, xo, rep = plan({'ROOT': ROOT, 'STEP': meta['step'], 'line': line, 'sb': trk[:, 3], 'avoid': avoid, 'spans': [(a, b) for k, a, b in meta['spans'] if k == 'bridge'], 'howard': meta['howard']})
    print('\n'.join(rep)); print(len(sid), 'passing tracks,', len(xo), 'crossovers')
    import sys
    if '--write' in sys.argv:
        with open(os.path.join(ROOT, LAID), 'w') as f:
            json.dump({'what': 'The passing tracks and main-line crossovers laid north of Howard Street, as planned by tools/cera_tracks.py from data/cera107_track.json '
                               'and the places of the crossings, platforms and bridges of the scene as built on the day (python3 tools/cera_tracks.py --write). '
                               'passing: name, from, to (m along the line), side (+1 east of the northbound main, -1 west of the southbound), ends joined to the main, '
                               'why it differs from the map, distance outside its main, length of a turnout. crossovers: name, its south end (m along the line).',
                       'passing': sid, 'crossovers': xo, 'report': rep}, f, indent=0)
        print('wrote', LAID)
