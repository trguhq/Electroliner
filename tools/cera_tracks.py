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

Where a period air photograph shows the track it overrides the map (the survey of 29 December 2026; docs/DATA.md, "Sidings
and passing tracks as on the period photographs"): its ends, its distance from its main (5.5 to 8 m where it was measured,
not 4.27) and, at Six Mile, the end it is joined at (the north: the one west track, and the one whose switch faces its
trains). And three rules keep the plan one a railway could have had:
  - a passing track's switch stands at least 20 m beyond the end of a station's platform, and a crossover's 40 m;
  - two switches in one main track stand at least 30 m apart: a crossover's end is not in a passing track's turnout, nor
    within 30 m of its points or of any other switch in that main (the freight tracks', the junctions', today's map's);
  - a passing track runs beside a platform only behind it, 6.3 m or more from its main.
The platforms are the scene's as last built, and those of data/stations_1950.json where that file (the stations laid from
the same photographs) gives a station.
"""
import json, os
import numpy as np

XO_FROM = 27300.0                         # crossovers are laid from the cut north of Howard Street's junction on (until 29 December 2026: north of Dempster Street only)
OFF, TURN, XO_LEN = 4.27, 60.0, 70.0      # a passing track's distance from its main; the length of a turnout's lead as drawn; a crossover's length
SW_GAP, PLAT_SW, PLAT_XO, BEHIND = 30.0, 20.0, 40.0, 6.3      # between two switches in one main; from a platform's end to a passing track's switch, and to a crossover's; a track beside a platform lies at least this far from its main
SKOKIE_TO, SKOKIE_OFF, SKOKIE_TURN = 62800.0, 11.0, 110.0      # to South Upton the power company's towers stand beside the east track: a track east of it lies beyond them

# name in the readings file; the ends joined to the main (S, N); the model's own from, to where it cannot follow the map; why;
# its distance from its main and the length of its turnouts where a photograph gives the first (None: the rule's, above)
SIDINGS = [
    ('Lake Av. Siding', 'SN', 38680.0, 39235.0, 'moved 60 m south, so that each turnout crosses the tower strip between two towers', None, None),
    ('Passing Track; Wagner Brothers', 'SN', 41345.0, 41750.0, 'brought back to the main 28 m short of the platforms as built (41,778 on), which the photograph of 1938 has south of Willow Road (the map carries it on behind the east platform to a switch about 330 m north of the road), each turnout between two towers', None, None),
    ('Northbrook Siding', 'SN', 45610.0, 46310.0, 'put between Sunset Ridge Road and Dundee Road, inside the 220 m the map leaves open there, each turnout between two towers', None, None),
    ('Zion Passing Track (& Team) (east)', 'SN', 83770.0, None, 'begun 27 m north of the east platform, beside which the photograph of 1946 has it and behind which the map carries it; 7.5 m from the northbound track, as on the photograph', 7.5, 70.0),
    ('Winthrop Harbor Passing Track', 'N', 86875.0, 86995.0, "its switch where the photographs of 1946 and 1961 have it (115 m south of the map's as read), 6.5 m from the northbound track as on them; they have it from 9th Street (86,810): the model's 103 m platform and its stand-in house stand there, so its dead end is north of the house, behind the platform's north end", 6.5, 60.0),
    ('51st St. Siding', 'N', 98965.0, None, 'its dead end kept clear of 52nd Street', None, None),
    ('Racine Passing Track', 'N', 113565.0, 113715.0, 'between 13th Street and Washington Avenue', None, None),
    ('Four Mile Passing Track', 'N', 121580.0, 121940.0, "as the photograph of 1956 has it, 190 m south of the map's as read: from a dead end just north of the station to a switch at 75.77 mi, 7.3 m from the northbound track", 7.3, 75.0),
    ('Six Mile Passing Track', 'N', 124970.0, 125170.0, "as the photograph of 1956 has it: dead at Six Mile Road, behind the west platform, joined to the southbound main at its NORTH end (the map as read: at its south end, and 140 m further north); 8 m from the southbound track (the photograph: 11 m at the road closing to 6)", 8.0, 80.0),
    ('Oakwood Road Passing Track', 'N', 130200.0, 130395.0, 'moved 70 m south, clear of Pennsylvania Avenue', None, None),
    ('Oak Creek Passing Track', 'N', 132100.0, 132520.0, "as the photograph of 1951 has the third track: from 82.08 mi to where it closes on the northbound main at 82.34 mi, 65 m south of the map's switch as read and 180 m longer", None, None),
]
# A crossover placed by hand, where the rule's search cannot follow what is known: its south end; why. (Still checked.)
XO_AT = {
    "Downey's Crossover": (67420.0, "south of the station's platforms as the photographs of 1946 have them and the scene builds them (67,538 to 67,661); the map draws it at the station, and its scale along the line is unsure there"),
}
# Crossovers the maps name between our two main tracks that another file lays
XO_ELSEWHERE = {'Oakton Crossover': 'laid with the Oakton Street interchange (data/oakton_interchange_1950.json), at 33,530 to 33,590'}
# Tracks the maps show beside the main that are NOT laid, and why (docs/DATA.md)
NOT_LAID = {
    'Briergate Siding': 'a lead and three stubs west of the station, their places not traced',
    'Zion Passing Track (west)': "laid north of the station with the lumber yard's spur (data/zion_tracks_1950.json); its south part lay behind the west platform and over Shiloh Boulevard's bridge",
    'Kellys Siding': 'among the tracks of South Upton Junction',
    "Downey's Storage": 'laid from the photographs of 1946 and 1961 (data/great_lakes_tracks_1950.json)',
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
    """the passing tracks (name, a, b, side, ends, note, off, turn) and crossovers (name, s0) to lay, and a report of what was done with each.
    env: cross (the stretches level crossings take up), plats (the platforms: from, to), spans (bridges), howard, switches (every other switch in
    a main track: (s, 'N' or 'S')), prev (the crossovers as last laid: a crossover keeps its place while the rules allow it)"""
    ROOT, STEP, line, sb, cross, plats, spans, howard = (env[k] for k in ('ROOT', 'STEP', 'line', 'sb', 'cross', 'plats', 'spans', 'howard'))
    other = list(env.get('switches', [])); prev = dict(env.get('prev', []))
    items = json.load(open(os.path.join(ROOT, 'data/cera107_track.json')))['items']
    by = {d['name']: d for d in items if d['kind'] == 'siding'}
    L = (len(line) - 3) * STEP; rep = []; out = []
    def hit(lst, s0, s1, pad): return any(v0 - pad < s1 and v1 + pad > s0 for v0, v1 in lst)
    def open_line(s0, s1, pad): return not hit(cross, s0, s1, pad) and not any(a < s1 + 15 and b > s0 - 15 for a, b in spans) and s0 > howard + 300 and s1 < L
    for name, ends, a_, b_, why, off_, turn_ in SIDINGS:
        d = by[name]; lo, hi = sorted((d['s_from'], d['s_to']))
        a = float(a_ if a_ is not None else lo); b = float(b_ if b_ is not None else hi); side = 1 if d['side'] == 'east' else -1
        a = round(a / STEP) * STEP; b = round(b / STEP) * STEP
        off, turn = (SKOKIE_OFF, SKOKIE_TURN) if side > 0 and b < SKOKIE_TO else (OFF, TURN)
        if off_ is not None: off, turn = float(off_), float(turn_)
        bad = []
        if not open_line(a, b, 4.0): bad.append('a crossing or a bridge within it')
        if 'S' in ends and hit(plats, a, a + turn, PLAT_SW): bad.append('its south switch within %.0f m of a platform' % PLAT_SW)
        if 'N' in ends and hit(plats, b - turn, b, PLAT_SW): bad.append('its north switch within %.0f m of a platform' % PLAT_SW)
        if off < BEHIND and hit(plats, a, b, 4.0): bad.append('it runs through a platform')
        rep.append('passing track %-36s %s side, %4.1f m out, %6.0f to %6.0f (%.2f to %.2f mi, %3.0f m; the map: %.0f to %.0f), joined %s%s%s' % (
            name, d['side'], off, a, b, a / 1609.344, b / 1609.344, b - a, lo, hi, {'SN': 'at both ends', 'N': 'at its north end', 'S': 'at its south end'}[ends], '; ' + why if why else '', '' if not bad else '  ** NOT CLEAR: %s **' % '; '.join(bad)))
        out.append((name, a, b, side, ends, why, off, turn))
        for e, at in (('S', a), ('N', b)):
            if e in ends: other.append((at, 'N' if side > 0 else 'S'))
    # where a crossover's end may not lie, in each main: within SW_GAP of another switch's points, or in a passing track's turnout
    zones = {'N': [], 'S': []}
    for name, a, b, side, ends, why, off, turn in out:
        m = 'N' if side > 0 else 'S'
        if 'S' in ends: zones[m].append((a - SW_GAP, a + turn + 10.0))
        if 'N' in ends: zones[m].append((b - turn - 10.0, b + SW_GAP))
    def sw_ok(c0):
        for m, at in (('S', c0), ('N', c0 + XO_LEN)):
            if any(z0 < at < z1 for z0, z1 in zones[m]) or any(mm == m and abs(at - ss) < SW_GAP for ss, mm in other): return False
        return True
    xo = []
    def xo_ok(c0): return open_line(c0, c0 + XO_LEN, 22.0) and not hit(plats, c0, c0 + XO_LEN, PLAT_XO) and not any(abs(c0 - x[1]) < XO_LEN + 10 for x in xo) and sw_ok(c0)
    for d in items:
        if d['kind'] != 'crossover' or d.get('in1950') is False or any(d['name'].startswith(x) for x in XO_SKIP) or d['map'] in (21, 27): continue
        if d['name'] in XO_ELSEWHERE: rep.append('crossover %-44s at %6.0f: %s' % (d['name'], d['s'], XO_ELSEWHERE[d['name']])); continue
        if d['s'] < XO_FROM: rep.append('crossover %-44s at %6.0f: not laid (south of the cut north of Howard Street)' % (d['name'], d['s'])); continue
        if d.get('state1963') == 'removed' and d.get('in1950') is not True: continue          # removed before 1963 and not known to be there in 1950
        s0 = None; how = ''
        if d['name'] in XO_AT:
            c0, how = XO_AT[d['name']]
            if xo_ok(c0): s0 = float(c0); how = '; ' + how
            else: rep.append('crossover %-44s at %6.0f: its place given by hand (%.0f) is NOT CLEAR' % (d['name'], d['s'], c0))
        else:
            # where it lies now, while the rules allow it; or, when a crossing or a platform has come a few metres nearer (a scene built on a
            # re-laid line), the nearest clear place within 40 m of where it lies, so that it keeps its side of the road or the station
            for sh in (sorted(range(-40, 41, 5), key=abs) if d['name'] in prev else []):
                c0 = float(prev[d['name']]) + sh
                if xo_ok(c0): s0 = c0; break
            for sh in (sorted(range(-150, 151, 5), key=abs) if s0 is None else []):            # at its mapped place, or the nearest clear 70 m within 150 m of it
                c0 = round((d['s'] - XO_LEN / 2 + sh) / STEP) * STEP
                if xo_ok(c0): s0 = float(c0); break
        if s0 is None: rep.append('crossover %-44s at %6.0f: NOT LAID (no clear 70 m within 150 m)' % (d['name'], d['s'])); continue
        xo.append((d['name'], s0)); rep.append('crossover %-44s the map %6.0f, laid %6.0f to %6.0f (%.2f mi)%s%s%s' % (d['name'], d['s'], s0, s0 + XO_LEN, s0 / 1609.344, '' if abs(s0 + XO_LEN / 2 - d['s']) < 6 else ', moved %+.0f m' % (s0 + XO_LEN / 2 - d['s']),
            '' if d['name'] not in prev or abs(prev[d['name']] - s0) < 0.5 else ' (until now at %.0f)' % prev[d['name']], how))
    for n, w in NOT_LAID.items(): rep.append('not laid: %s (%s)' % (n, w))
    return out, xo, rep

PLATFORMS = {0: (-34.0, 8.0), 1: (14.0, 90.0), 2: (-125.0, -5.0), 3: (-95.0, 8.0), 7: (-95.0, 8.0), 8: (-70.0, 6.0)}      # each kind of station's platforms about its place (tools/build_scene.py, src/world.cpp)
STATIONS_1950 = 'data/stations_1950.json'      # the stations laid from the period photographs (its own tool and section): each platform's two ends as latitude and longitude
def avoid_list(ROOT, line=None, meta=None):
    """the stretches of the line that level crossings take up, and the stations' platforms: (crossings, platforms). From the scene as last built
    (build/scene_map.json: the scene places them from the route's line, which these tracks do not change); a station that data/stations_1950.json
    gives (or the file named by STATIONS_1950 in the environment) has its platforms from there instead, put on the line as it is."""
    m = json.load(open(os.path.join(ROOT, 'build/scene_map.json')))
    cross = [(c[0] - 12.0, c[0] + 12.0) for c in m['cross']]
    # (29 December 2026: the scene builder writes where each station's platforms lie, 'platforms' in the order of 'stations'; a
    # station placed from its record, data/stations_1950.json, has them where the photographs do, moved clear of roadways and
    # bridges as the builder does it. Where the scene map has them they are taken from there; else from the records, as below.)
    pl = m.get('platforms')
    if pl and len(pl) == len(m['stations']):
        return cross, sorted((e[0] - 3, e[1] + 3) for (s, k, n), e in zip(m['stations'], pl) if e and k in PLATFORMS), 'build/scene_map.json'
    st = {n: (s + PLATFORMS[k][0] - 3, s + PLATFORMS[k][1] + 3) for s, k, n in m['stations'] if k in PLATFORMS}
    fn = os.environ.get('STATIONS_1950') or os.path.join(ROOT, STATIONS_1950); used = None
    if os.path.exists(fn) and line is not None:
        import math
        from scipy.spatial import cKDTree
        tree = cKDTree(line); cos = math.cos(math.radians(meta['lat0'])); used = fn
        def s_of(ll): return float(tree.query([math.radians(ll[1] - meta['lon0']) * meta['RN'] * cos, -math.radians(ll[0] - meta['lat0']) * meta['RM']])[1]) * meta['step']
        for rec in json.load(open(fn))['stations']:
            ends = [s_of(p[e]) for p in rec.get('platforms', []) for e in ('a', 'b') if p.get(e)]
            if not ends: continue
            key = next((n for n in st if n == rec['name'] or n.startswith(rec['name']) or rec['name'].startswith(n)), rec['name'])
            st[key] = (min(ends) - 3, max(ends) + 3)
    return cross, sorted(st.values()), used

def other_switches(ROOT, mine):
    """every switch in one of our two main tracks north of Howard Street that these tracks must keep clear of: (s, 'N' or 'S'). From the side
    tracks as last built (src/gen/branches.cpp: the freight tracks', the junctions', today's map's): each end of a track that lies on a main track's
    middle line, but for the ends of the passing tracks and crossovers themselves as last laid (mine: (s, main))."""
    import sys
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import freight_tracks as F
    env, runs = F._env(ROOT); own = F._Own(env['line'], env['tracks'], env['rail_y'], env['tan'], env['right'], env['STEP']); out = []
    for r in runs:
        p = np.asarray(r[0], float)
        for e in (0, -1):
            s, lat, k = own.locate(p[e]); s = float(s[0]); lat = float(lat[0]); sbk = float(env['tracks'][int(k[0]), 3])
            if s < env['meta']['howard'] + 300: continue
            m = 'N' if abs(lat) < 0.6 else 'S' if abs(lat - sbk) < 0.6 else None
            if m and not any(mm == m and abs(s - ss) < 6.0 for ss, mm in mine): out.append((round(s, 1), m))
    return sorted(set(out))

def PLATS_FROM(used):
    """in words, where avoid_list took the platforms from"""
    return ('as the scene builder wrote them (build/scene_map.json)' if used == 'build/scene_map.json' else "the scene's stations as last built, by their kinds" + (', and data/stations_1950.json' if used else ''))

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
    cross, plats, used = avoid_list(ROOT, line, meta)
    osid, oxo, orep = laid(ROOT)                                # as last laid: the crossovers keep their places while the rules allow, and these tracks' own switches are told from the others
    mine = [(a if e == 'S' else b, 'N' if side > 0 else 'S') for name, a, b, side, ends, why, off, turn in osid for e in ends] + [(v, m) for name, s0 in oxo for v, m in ((s0, 'S'), (s0 + XO_LEN, 'N'))]
    sw = other_switches(ROOT, mine)
    sid, xo, rep = plan({'ROOT': ROOT, 'STEP': meta['step'], 'line': line, 'sb': trk[:, 3], 'cross': cross, 'plats': plats, 'spans': [(a, b) for k, a, b in meta['spans'] if k == 'bridge'], 'howard': meta['howard'],
                         'switches': sw, 'prev': [(n, s0) for n, s0 in oxo]})
    print('\n'.join(rep)); print(len(sid), 'passing tracks,', len(xo), 'crossovers;', len(sw), 'other switches in the main tracks kept clear of;', 'platforms: ' + PLATS_FROM(used))
    import sys
    if '--write' in sys.argv:
        with open(os.path.join(ROOT, LAID), 'w') as f:
            json.dump({'what': 'The passing tracks and main-line crossovers laid north of Howard Street, as planned by tools/cera_tracks.py from data/cera107_track.json, '
                               'the period air photographs where they show a track (docs/DATA.md, "Sidings and passing tracks as on the period photographs") '
                               'and the places of the crossings, platforms and bridges of the scene as built on the day (the platforms as the scene builder wrote them, each station placed from its record in data/stations_1950.json where it has one) '
                               '(python3 tools/cera_tracks.py --write). '
                               'passing: name, from, to (m along the line), side (+1 east of the northbound main, -1 west of the southbound), ends joined to the main, '
                               'why it differs from the map, distance outside its main, length of a turnout. crossovers: name, its south end (m along the line).',
                       'platforms_from': PLATS_FROM(used),
                       'passing': sid, 'crossovers': xo, 'report': rep}, f, indent=0)
        print('wrote', LAID)
