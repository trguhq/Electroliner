#!/usr/bin/env python3
"""Lay a line that leaves the main line: its track, ground and stops.

    python3 tools/build_line.py evanston | ravenswood

The main line (tools/build_route.py) runs from the South Side 'L' round the Loop to Howard Street and out over the
Skokie Valley to Milwaukee. A line here is the main line as far as the place it leaves it (a section boundary, s0),
and its own track from there on. The simulator joins the two when the line is chosen (src/line.cpp): this writes the
line's own part,

  src/gen/route_<line>.cpp           its stations from s0 on (5 m apart, as the main line's), the ground beside them,
                                     the other tracks beside ours, its bridges and stops, and the wide ground grid round
                                     it on the main line's 25 m lattice

and, for the scene and side-track tools, the joined line as the main line's files describe it:

  build/line_<line>/route_line.npy, route_tracks.npy, route_profile.csv, route_meta.json

What is a line's own is in LINES below and in the function that lays its track (lay_<line>); all the rest is one code.

The Evanston line: the CTA's Evanston route from Howard Street to Linden Avenue, Wilmette, on today's OpenStreetMap
tracks (the Purple Line runs on the 1908-31 alignment), with the ground from the USGS 3DEP elevation data. Our track
is the northbound (east) one; the southbound line is the west track. Just north of Howard station the line leaves the
main line's track (which curves away west onto the Skokie Valley line) and joins the northbound Evanston track.
Inputs (not committed): build/evanston/api/*.json and tiles/rail_*.json (OpenStreetMap, ODbL), build/scene/osm_A.json,
build/dem2_[01].tif, build/south/dem_south.tif, build/evanston/dem_bands.json (USGS 3DEP, public domain).

The Ravenswood line: the CTA's Ravenswood route from Clark Junction, just north of Belmont, to Kimball and Lawrence Avenues,
on today's tracks (the Brown Line runs on the alignment of 1907). Our track is the outbound one (the map's track 2), the
inbound line the map's track 1, on its left. How the line leaves the main line, see lay_ravenswood.
Where the record of June 1950 (data/ravenswood_1950.json) has it otherwise the record holds: the stations, the detour round which
the line crossed the river on its trestle, the terminal's tracks, the rails' height along the structure of 1907.
Inputs (not committed): build/south/osm_rail.json, build/south2/osm_rail.json, build/ravenswood/osm_api.json (OpenStreetMap,
ODbL), build/south/dem_south.tif, build/south2/dem_south2.tif, build/ravenswood/dem_west.tif (USGS 3DEP, public domain).
"""
import os, sys, json, math, glob, csv
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINE = sys.argv[1] if len(sys.argv) > 1 else 'evanston'
SECTION = 200.0; STEP = 5.0; GRID = 25.0; GRID_MARGIN = 1200.0
OFFS = [-40, -25, -14, -8, 8, 14, 25, 40]
SPACING = 3.96; ABSENT = 1000.0
# What is a line's own (besides how its track is laid, further on):
#   title    its name; s0: where it leaves the main line, a section boundary; keep: the main line's own track is kept this far beyond s0
#   level    from where it leaves the main line's track its rails stay at the main line's level this far, then ease to their own over 100 m
#   smooth   the laid line is smoothed by a Gaussian of this sigma (m); apart: the two tracks' distance as the map has it is taken up to this
#   east     how far east of the line its wide ground goes (Evanston's: over the lake); the other three ways it is GRID_MARGIN
#   streets_past   its streets go this much farther than its buildings (REACH, below); ground: a file with the outline of the ground it is given: nothing of its strip beyond that
#   grade    the steepest its rails may stand on their fill (form_evanston)
#   dems     the elevation rasters, the first that holds a place gives it
# REACH: how far to each side of its track a line's buildings and trees are taken along its own part, m: the half width of its strip, one figure for every such line (tools/build_scene.py and
# tools/road_walks.py read it from build/line_<line>/route_meta.json)
REACH = 650.0
LINES = {
    'evanston': {'title': 'Howard Street - Linden Avenue', 's0': 26800.0,      # section 134's start, south of Howard station's north end
                 'keep': 100.0,                                                  # (to the north end of the platforms)
                 'level': 100.0, 'smooth': 8.0, 'apart': 10.0, 'east': 3000.0, 'grade': 0.018,
                 'dems': [(('build/dem2_0.tif', 'build/dem2_1.tif'), (-87.780, 42.004, -87.650, 42.076)), (('build/south/dem_south.tif',), (-87.690, 41.955, -87.640, 42.027)), 'build/evanston/dem_bands.json']},
    'ravenswood': {'title': 'Clark Junction - Kimball', 's0': 17600.0,         # section 88's start, north of Belmont's platforms and 15 m short of the crossover by which the line leaves
                   'keep': 15.0, 'level': 160.0, 'smooth': 4.0, 'apart': 26.0, 'east': 1200.0, 'streets_past': 0.0,
                   'gates': 3,                                         # its crossings' gates were worked by hand (src/scene.h, SceneCrossing)
                   'slim': (22795.0, 22925.0),                         # east of Western the back wall of the Jefferson Pumping Station stands 2.15 m from the middle of the inbound track: the structure keeps within 1.9 m of it there
                   'far': 520.0,                                       # beyond this from its track no garage, no shed and nothing smaller than 55 m2, no parking lot and fewer trees (tools/build_scene.py, FAR_OUT)
                   'course': 'Ravenswood',                             # the computer's trains that run on over it: the courses of that name (src/gen/cta_paths.cpp)
                   'ground': 'data/ravenswood_ground_1950.json',
                   'dems': [(('build/south/dem_south.tif',), (-87.690, 41.955, -87.640, 42.027)), (('build/south2/dem_south2.tif',), (-87.685, 41.928, -87.635, 41.957)), (('build/ravenswood/dem_west.tif',), (-87.745, 41.926, -87.675, 41.986))]},
}
C = LINES[LINE]; S0, KEEP = C['s0'], C['keep']

meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
mline = np.load(os.path.join(ROOT, 'build/route_line.npy'))          # the main line: x east, z south
mtrk = np.load(os.path.join(ROOT, 'build/route_tracks.npy'))         # three other tracks, the southbound line
mprof = list(csv.DictReader(open(os.path.join(ROOT, 'build/route_profile.csv'))))
mrail = np.array([float(r['rail']) for r in mprof])
nA = int(round(S0 / STEP))
lat0, lon0, RN, RM = meta['lat0'], meta['lon0'], meta['RN'], meta['RM']
coslat = math.cos(math.radians(lat0))
def proj(lat, lon): return (math.radians(lon - lon0) * RN * coslat, -math.radians(lat - lat0) * RM)       # x east, z south
def unproj(x, z): return (lat0 + math.degrees(-z / RM), lon0 + math.degrees(x / (RN * coslat)))

# ---- the tracks on today's map ----
def resample(P, step):
    d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    t = np.arange(0, d[-1], step)
    return np.stack([np.interp(t, d, P[:, 0]), np.interp(t, d, P[:, 1])], axis=1)
def fit_line(P):
    c = P.mean(0); return c, np.linalg.svd(P - c)[2][0]
def meet(p_, d_, q_, e_): t_ = np.linalg.solve(np.array([d_, -e_]).T, q_ - p_)[0]; return p_ + t_ * d_
def station_nodes(files):
    """the map's stations and stopping places, by name"""
    out = {}
    for fn in files:
        for e in json.load(open(fn))['elements']:
            t = e.get('tags', {})
            if e['type'] == 'node' and t.get('railway') in ('station', 'stop') and t.get('name'): out.setdefault(t['name'], []).append(proj(e['lat'], e['lon']))
    return out
def lay_evanston():
    """our track from S0 on, a point every metre; the southbound track; the map's stations; where the CTA's runs end and the curves into and out of Greenleaf Avenue"""
    W = {}
    for fn in sorted(glob.glob(os.path.join(ROOT, 'build/evanston/api/*.json'))) + sorted(glob.glob(os.path.join(ROOT, 'build/evanston/tiles/rail_*.json'))) + [os.path.join(ROOT, 'build/scene/osm_A.json')]:
        for e in json.load(open(fn))['elements']:
            t = e.get('tags', {})
            if e['type'] == 'way' and 'geometry' in e and t.get('railway') == 'subway' and not t.get('service') and t.get('name') in ('Evanston Branch', 'CTA Evanston Branch', 'Evanston Line'):
                if e['id'] not in W or len(e['geometry']) > len(W[e['id']]['geometry']): W[e['id']] = e
    # chain the ways into lines: nodes by where they are
    def key(g): return (round(g['lat'], 7), round(g['lon'], 7))
    adj = {}
    for wid, e in W.items():
        ks = [key(g) for g in e['geometry']]
        for a, b in zip(ks[:-1], ks[1:]):
            adj.setdefault(a, set()).add(b); adj.setdefault(b, set()).add(a)
    pos = {k: np.array(proj(*k)) for k in adj}
    bridge_nodes = set()
    for e in W.values():
        if e['tags'].get('bridge') not in (None, 'no'):
            for g in e['geometry']: bridge_nodes.add(key(g))
    def component_paths():
        """each connected piece of the map's track, as a line from its south end to its north end"""
        seen = set(); out = []
        for k0 in adj:
            if k0 in seen: continue
            comp = []; st = [k0]
            while st:
                x = st.pop()
                if x in seen: continue
                seen.add(x); comp.append(x); st += [y for y in adj[x] if y not in seen]
            ends = [x for x in comp if len(adj[x]) == 1] or [comp[0]]
            start = max(ends, key=lambda x: pos[x][1])            # the southernmost end (z grows southward)
            path = [start]; prev = None
            while True:
                nb = [y for y in adj[path[-1]] if y != prev and y not in path]
                if not nb: break
                prev = path[-1]; path.append(nb[0])
            out.append(np.array([pos[x] for x in path]))
        return out
    # The two tracks: the longest piece is one; the others, laid end to end from south to north (the map leaves short
    # gaps between some of its ways), the other.
    pieces = sorted(component_paths(), key=lambda P: -len(P))
    trackA = pieces[0]
    rest = sorted([P for P in pieces[1:] if len(P) >= 3], key=lambda P: -P[0][1])
    trackB = np.vstack(rest)
    TA, TB = resample(trackA, 1.0), resample(trackB, 1.0)
    # which is the east (northbound) one: compare where they stand at the same latitude, halfway up
    zm = 0.5 * (TA[:, 1].min() + TA[:, 1].max())
    xa = TA[np.argmin(np.abs(TA[:, 1] - zm)), 0]; xb = TB[np.argmin(np.abs(TB[:, 1] - zm)), 0]
    NBT, SBT = (TA, TB) if xa > xb else (TB, TA)
    print('Evanston tracks: northbound %.0f m from (%.0f, %.0f) to (%.0f, %.0f); southbound %.0f m' % (len(NBT), NBT[0][0], NBT[0][1], NBT[-1][0], NBT[-1][1], len(SBT)))

    # ---- our line: the main line's track to S0 + KEEP, then eased onto the northbound track ----
    mt = mline[nA:nA + 200]                                              # the main line beyond S0
    tree_nb = cKDTree(NBT)
    dnb, inb = tree_nb.query(mt)
    # where the northbound track comes nearest the main line (its south end, where it leaves the station's tracks)
    j0 = int(np.argmin(dnb[:60])); k_on = inb[j0]
    # carry on from there along the northbound track: control points along it from 220 m beyond the place we leave: the line eases onto it over that
    keep_n = int(KEEP / STEP)
    P_keep = mline[nA:nA + keep_n + 1]
    lead = NBT[min(len(NBT) - 1, k_on + int(220.0)):]
    # a curve from the end of the kept stretch, tangent to it, to the start of the lead, tangent to it (cubic Hermite)
    a, b = P_keep[-1], lead[0]
    ta = P_keep[-1] - P_keep[-2]; ta /= np.linalg.norm(ta)
    tb = lead[min(5, len(lead) - 1)] - lead[0]; tb /= np.linalg.norm(tb)
    L = np.linalg.norm(b - a)
    u = np.linspace(0, 1, max(4, int(L)))[:, None]
    h00, h10, h01, h11 = 2 * u**3 - 3 * u**2 + 1, u**3 - 2 * u**2 + u, -2 * u**3 + 3 * u**2, u**3 - u**2
    H = h00 * a + h10 * ta * L + h01 * b + h11 * tb * L
    # ---- north of Linden: the North Shore's Shore Line (stage 1, about two miles, to short of Kenilworth) ----
    # The North Shore left the 'L' at Linden Avenue, ran north to Greenleaf Avenue, west down the middle of Greenleaf in the
    # paving ("street-running on Greenleaf Avenue, double-track, just like any normal streetcar line": Trains forum; CERA
    # Bulletin 107, map 1; its rule book: 15 miles an hour on Greenleaf, 8 across the streets) and north-west on its own right
    # of way beside the C&NW, today's Green Bay Trail, to Kenilworth. (In 1950 its tracks passed some 40 m east of the model's
    # Linden, today's, and the CTA's terminal stood west of it (the ISGS air photograph of 1938-39): here the line runs on from
    # the model's platform.) Greenleaf's middle: the map's ways along it, tagged as the old railway (247983857, 252694367,
    # 252694366, 59527846, 23129375); the right of way: its double track's middle 16 m east of the C&NW's east track (way
    # 59237993), ESTIMATED from the trail, which wanders; the curves' radii ESTIMATED (100 m at Linden, 60 m at the C&NW).
    EXT_END_Z = -7240.0          # stage 1 ends short of the street running round the C&NW's station grounds at Kenilworth
    NSL_OFF, R1, R2 = 16.0, 100.0, 60.0
    def ways_xz(ids):
        found = {}
        for fn in sorted(glob.glob(os.path.join(ROOT, 'build/evanston/api/*.json'))) + [os.path.join(ROOT, 'build/evanston/osm_rail.json')]:
            for e in json.load(open(fn))['elements']:
                if e['type'] == 'way' and e['id'] in ids and 'geometry' in e and len(e['geometry']) > len(found.get(e['id'], [])):
                    found[e['id']] = [proj(g['lat'], g['lon']) for g in e['geometry']]
        assert set(found) == set(ids), set(ids) - set(found)
        return found
    gl = np.array([q_ for v_ in ways_xz([247983857, 252694367, 252694366, 59527846, 23129375]).values() for q_ in v_])
    gc, gd = fit_line(gl); gd = gd if gd[0] < 0 else -gd; gr = np.array([-gd[1], gd[0]])            # Greenleaf, heading west (right: north)
    up = np.array(ways_xz([59237993])[59237993]); up = up[(up[:, 1] < -6150) & (up[:, 1] > -7350)]
    uc, ud = fit_line(up); ud = ud if ud[1] < 0 else -ud; ur = np.array([-ud[1], ud[0]])              # the C&NW, heading north-west (right: east)
    end0 = lead[-1]; h0 = lead[-1] - lead[-6]; h0 = h0 / np.linalg.norm(h0)
    qa = gc + gr * (SPACING / 2); qb = uc + ur * (NSL_OFF + SPACING / 2)                               # our (the northbound) track: right of the middle
    Q1 = meet(end0, h0, qa, gd); Q2 = meet(qa, gd, qb, ud); PE = qb + ud * ((EXT_END_Z - qb[1]) / ud[1])
    def rounded(P, radii):
        out, cuts = [P[0]], []
        for i in range(1, len(P) - 1):
            d_ = (P[i] - P[i - 1]) / np.linalg.norm(P[i] - P[i - 1]); e_ = (P[i + 1] - P[i]) / np.linalg.norm(P[i + 1] - P[i])
            T_ = radii[i - 1] * math.tan(math.acos(np.clip(d_ @ e_, -1, 1)) / 2); a_ = P[i] - d_ * T_; b_ = P[i] + e_ * T_
            n_ = np.array([-d_[1], d_[0]]); n_ = n_ if n_ @ e_ > 0 else -n_; c_ = a_ + n_ * radii[i - 1]
            a0 = math.atan2(*(a_ - c_)[::-1]); da = (math.atan2(*(b_ - c_)[::-1]) - a0 + math.pi) % (2 * math.pi) - math.pi
            out += [a_] + [c_ + radii[i - 1] * np.array([math.cos(a0 + da * k_ / 64), math.sin(a0 + da * k_ / 64)]) for k_ in range(1, 64)] + [b_]
            cuts.append((a_, b_))
        return np.array(out + [P[-1]]), cuts
    ext, ext_cuts = rounded(np.array([end0, Q1, Q2, PE]), [R1, R2])
    pts = np.vstack([resample(P_keep, 1.0), H[1:], lead[1:], resample(ext, 1.0)[1:]])
    st_ = station_nodes(sorted(glob.glob(os.path.join(ROOT, 'build/evanston/api/*.json'))) + sorted(glob.glob(os.path.join(ROOT, 'build/evanston/tiles/rail_*.json'))))
    return pts, SBT, st_, end0, ext_cuts
def corner(X, d0, d1, R, La, Lb):
    """a curve of radius R from the straight along d0 to the one along d1 (which meet at X), with easements La and Lb metres long into it and out of it: its points, half a metre apart, and how far
    before X and beyond it it begins and ends"""
    D = math.acos(np.clip(d0 @ d1, -1, 1)); sg = 1.0 if d0[0] * d1[1] - d0[1] * d1[0] > 0 else -1.0
    f_ = min(1.0, 1.96 * R * D / max(La + Lb, 1e-9)); La, Lb = La * f_, Lb * f_; Lc = R * D - (La + Lb) / 2; tot = La + Lc + Lb
    u = np.linspace(0, tot, max(8, int(tot / 0.5)) + 1); kap = np.interp(u, np.array([0, La, La + Lc, tot]) + np.array([0, 1e-9, 2e-9, 3e-9]), [0 if La > 0 else 1 / R, 1 / R, 1 / R, 0 if Lb > 0 else 1 / R])
    du = np.diff(u); th = np.concatenate([[0], np.cumsum((kap[1:] + kap[:-1]) / 2 * du)]); m_ = (th[1:] + th[:-1]) / 2
    x_ = np.concatenate([[0], np.cumsum(np.cos(m_) * du)]); y_ = np.concatenate([[0], np.cumsum(np.sin(m_) * du)])
    Ta = x_[-1] - y_[-1] / math.tan(D); Tb = y_[-1] / math.sin(D)
    return X - d0 * Ta + np.outer(x_, d0) + np.outer(y_, np.array([-d0[1], d0[0]]) * sg), Ta, Tb
def thin(P, tol):
    """a line's points less those that stand no more than tol from the line drawn without them"""
    P = np.asarray(P, float)
    if len(P) < 3: return P
    d = P[-1] - P[0]; h = np.abs((P[1:-1] - P[0]) @ np.array([-d[1], d[0]])) / np.hypot(*d); k = int(h.argmax()) + 1
    return np.vstack([P[0], P[-1]]) if h[k - 1] <= tol else np.vstack([thin(P[:k + 1], tol)[:-1], thin(P[k:], tol)])
R50 = json.load(open(os.path.join(ROOT, 'data/ravenswood_1950.json'))) if LINE == 'ravenswood' else None
def lay_ravenswood():
    """(as lay_evanston) Our track is the main line's to 15 m north of the section's start; then as the outbound Ravenswood trains ran until the flyover of 2021 (chicago-l.org, Clark tower;
    docs/CTA_ROUTES_1950.md): over the crossover from track 4 to track 3, and off track 3 across tracks 2 and 1 on the level onto the branch. The map's points are set by hand, good to half a metre:
    the line is laid as straights fitted to them and curves with easements between; the curves' radii and easements are those that come nearest to the map's points."""
    W = {}
    for fn in ('build/south/osm_rail.json', 'build/south2/osm_rail.json', 'build/ravenswood/osm_api.json'):
        for e in json.load(open(os.path.join(ROOT, fn)))['elements']:
            t = e.get('tags', {})
            if e['type'] != 'way' or 'geometry' not in e or t.get('railway') != 'subway' or t.get('name') not in ('Ravenswood Branch', '#1 Pocket', '#2 Pocket') or t.get('start_date', '1907')[:4] > '1950': continue
            if e['id'] not in W or len(e['geometry']) > len(W[e['id']]['geometry']): W[e['id']] = e
    def chain(ref, start):          # the ways of one track end to end, from the end nearest to a place on
        L_ = [np.array([proj(g['lat'], g['lon']) for g in e['geometry']]) for e in W.values() if e['tags'].get('railway:track_ref') == ref]; out = np.array([start], float)
        while L_:
            k_, e_ = min(((i, j) for i in range(len(L_)) for j in (0, -1)), key=lambda q: np.hypot(*(L_[q[0]][q[1]] - out[-1])))
            if len(out) > 1 and np.hypot(*(L_[k_][e_] - out[-1])) > 1.0: break
            q_ = L_.pop(k_); q_ = q_ if e_ == 0 else q_[::-1]; out = q_ if len(out) == 1 else np.vstack([out, q_[1:]])
        return out
    OUT, IN = chain('2', proj(41.94228, -87.65345)), chain('1', proj(41.94211, -87.65350))
    print('Ravenswood tracks: outbound %d points to (%.0f, %.0f), inbound %d to (%.0f, %.0f)' % (len(OUT), *OUT[-1], len(IN), *IN[-1]))
    mt = np.gradient(mline, axis=0); mt /= np.linalg.norm(mt, axis=1)[:, None]; mr = np.stack([-mt[:, 1], mt[:, 0]], axis=1)
    at = lambda s_, lat_: (lambda k_: mline[k_] + (mline[k_ + 1] - mline[k_]) * (s_ / STEP - k_) + mr[k_] * lat_)(int(s_ / STEP))
    # the crossover from track 4 to track 3: two arcs of 100 m radius, 40 m long, as the map's lies (41.94137 to 41.94171 N)
    XA, XB = S0 + KEEP, S0 + KEEP + 40.0; d3 = lambda s_: float(np.interp(s_ / STEP, np.arange(len(mtrk)), mtrk[:, 0]))
    xo = np.array([at(s_, d3(s_) * (2 * u_ * u_ if u_ < 0.5 else 1 - 2 * (1 - u_) ** 2)) for s_ in np.arange(XA, XB + 0.1, 1.0) for u_ in [(s_ - XA) / 40.0]])
    win = lambda x0, x1, z0, z1: OUT[(OUT[:, 0] > x0) & (OUT[:, 0] < x1) & (OUT[:, 1] > z0) & (OUT[:, 1] < z1)]
    def straight(P_, to):
        c_, d_ = fit_line(P_); return c_, d_ if d_ @ np.array(to, float) > 0 else -d_
    ks = np.arange(int(17660 / STEP), int(17700 / STEP)); a = math.radians(-25.21)
    # the straights: track 3; the one over tracks 2 and 1 (its middle and heading fitted with the curves either side); Roscoe Street's alley; the one beside the Chicago & North Western; Leland
    # Avenue's, bent slightly here and there (points within 1.5 m of a straight are taken to lie on it); Kimball's east platform track
    KIM = [np.array([proj(*q_) for q_ in t_['at'][::-1]]) for t_ in R50['terminal']['tracks'][:2]]          # the west and the east platform track, from the south
    LEL = thin(OUT[(OUT[:, 0] < -340) & (OUT[:, 0] > -3245) & (OUT[:, 1] < 5953) & (OUT[:, 1] > 5905)], 1.5)
    LINES_ = [straight(mline[ks] + mr[ks] * mtrk[ks, 0][:, None], (0, -1)), (np.array(proj(41.942974, -87.653671)), np.array([math.sin(a), -math.cos(a)])), straight(win(84, 1505, 8400, 8440), (-1, 0)), straight(win(-150, -90, 6100, 8261), (0, -1))]
    LINES_ += [(p_, (q_ - p_) / np.hypot(*(q_ - p_))) for p_, q_ in zip(LEL[:-1], LEL[1:])] + [straight(KIM[1], (0, -1))]
    CURVES = {0: (215.0, 101.0, 30.0), 1: (123.6, 53.3, 43.8), 2: (130.0, 150.0, 150.0), 3: (180.0, 70.0, 70.0), len(LINES_) - 2: (36.0, 0.0, 0.0)}      # radius, easements: after each straight; a slight bend: an arc as long as the straights allow
    X_ = [meet(*LINES_[i], *LINES_[i + 1]) for i in range(len(LINES_) - 1)]; path = [resample(mline[nA:nA + int(KEEP / STEP) + 1], 1.0), xo]; say = []
    for i, x_ in enumerate(X_):
        d0, d1 = LINES_[i][1], LINES_[i + 1][1]; D_ = math.acos(np.clip(d0 @ d1, -1, 1))
        if i in CURVES: q_, ta, tb = corner(x_, d0, d1, *CURVES[i]); say.append('%.0f m radius, %.0f degrees' % (CURVES[i][0], math.degrees(D_)))
        else:
            room = min(np.hypot(*(x_ - X_[i - 1])), np.hypot(*(X_[i + 1] - x_)) if i + 1 < len(X_) else 1e9); q_, ta, tb = corner(x_, d0, d1, min(0.45 * room, 30.0) / math.tan(D_ / 2), 0.0, 0.0)
        assert (q_[0] - path[-1][-1]) @ d0 > -0.6, 'curves %d and %d overlap by %.1f m' % (i - 1, i, -(q_[0] - path[-1][-1]) @ d0)
        path.append(q_)
    e_, d_ = LINES_[-1]; path.append((e_ + d_ * ((KIM[1][-1] - e_) @ d_))[None])
    # the trestle of 1907 over the North Branch stood on a detour north of the straight line (its bow as on the photograph of 1938-39, its ends eased)
    bow = np.array([(proj(meta['lat0'], lo_)[0], v_) for lo_, v_ in R50['bridge']['bend']]); xb0, xb1, hb = bow[0, 0], bow[-1, 0], bow[:, 1].max(); gx_ = np.arange(xb1 - 60, xb0 + 60, 1.0)
    u_ = (gx_ - (xb0 + xb1) / 2) / ((xb0 - xb1) / 2); w_ = np.exp(-0.5 * (np.arange(-45, 46) / 15.0) ** 2); bv = np.convolve(np.pad(hb * np.maximum(1 - u_ * u_, 0), 45), w_ / w_.sum(), 'valid')
    def detour(P_): return P_ - np.column_stack([np.zeros(len(P_)), np.where(P_[:, 1] < 6000, np.interp(P_[:, 0], gx_, bv, left=0, right=0), 0)])
    P = resample(np.vstack(path), 1.0); off = cKDTree(P).query(OUT[1:])[0]
    print('laid as %d straights and %d curves (%s); the map\'s points lie up to %.2f m from it (short of Kimball), half of them within %.2f' % (len(LINES_), len(X_), '; '.join(say), off[OUT[1:, 0] > -3200].max(), np.median(off)))
    # the inbound track: the main line's southbound (track 1) as far as the map's branch leaves it, then the map's track 1
    km = int(np.argmin(np.linalg.norm(mline + mr * mtrk[:, 3][:, None] - IN[0], axis=1))); sbt = np.vstack([(mline + mr * mtrk[:, 3][:, None])[nA - 4:km], IN[1:]])
    st_ = station_nodes([os.path.join(ROOT, f_) for f_ in ('build/south/osm_rail.json', 'build/south2/osm_rail.json', 'build/ravenswood/osm_api.json')])
    sbt = np.vstack([sbt[~((sbt[:, 0] < -3270) & (sbt[:, 1] < 5925))], KIM[0]])          # (into the west platform track)
    return resample(detour(P), 1.0), detour(resample(sbt, 1.0)), st_, P[-1], None
pts, SBT, stations_osm, end0, ext_cuts = {'evanston': lay_evanston, 'ravenswood': lay_ravenswood}[LINE]()
line = resample(pts, STEP); keep_n = int(KEEP / STEP); P_keep = mline[nA:nA + keep_n + 1]
# smooth (a Gaussian) beyond the kept stretch only, then hold the kept stretch exactly
k = np.exp(-0.5 * (np.arange(-6, 7) * STEP / C['smooth']) ** 2); k /= k.sum()
sm = np.stack([np.convolve(np.concatenate([np.full(6, line[0, c]), line[:, c], np.full(6, line[-1, c])]), k, 'valid') for c in (0, 1)], axis=1)
wk = np.clip((np.arange(len(line)) - keep_n) / 8.0, 0, 1)[:, None]
line = line * (1 - wk) + sm * wk
line[:keep_n + 1] = P_keep
# Beside Howard yard the line is laid as it stood in 1938 and 1950 (data/howard_yard_1950.json, 'evanston_1938'), not as
# today's map has it: today's tracks leave the old line about 150 m beyond the junction for the flyover of 1991, up to
# 10 m west of it and 7.6 m apart, and come back to it north of Chicago Avenue. From 'from' the line eases (over 'blend')
# onto the straight of the yard's own square (its 'datum': the 1935 plan laid on the 1938 air photograph has the
# northbound track on that straight as far as the bridge over Chicago Avenue), runs along it to 'straight_to_u' and
# curves from there into today's line at 'to', tangent to both. The stretch keeps its number of stations, so every
# distance along the line beyond it is as it was; its stations stand a little under 5 m apart (the old line is shorter).
_hy = os.path.join(ROOT, 'data/howard_yard_1950.json'); _hy = json.load(open(_hy)) if LINE == 'evanston' and os.path.exists(_hy) else {}
RELAID = None
if _hy.get('evanston_1938'):
    _e = _hy['evanston_1938']; _dm = _hy['datum']; _ix = lambda s_: int(round((s_ - S0) / STEP))
    _O = line[_ix(_dm['s'])].copy(); _T = line[_ix(_dm['straight'][1])] - line[_ix(_dm['straight'][0])]; _T /= np.linalg.norm(_T); _N = np.array([-_T[1], _T[0]])
    _ia, _ib = _ix(_e['from']), _ix(_e['to']); _old = line[_ia:_ib + 1].copy(); _u = (_old - _O) @ _T; _v = (_old - _O) @ _N
    _m = _u < float(_e['straight_to_u']); _w = np.clip((_u[_m] - _u[0]) / float(_e['blend']), 0, 1); _w = _w * _w * (3 - 2 * _w)
    _P1 = _O + _T * _u[_m][:, None] + _N * (_v[_m] * (1 - _w))[:, None]
    _a, _b = _P1[-1], line[_ib]; _tb = line[_ib + 1] - line[_ib - 1]; _tb /= np.linalg.norm(_tb); _L = np.linalg.norm(_b - _a)
    _q = np.linspace(0, 1, max(4, int(_L)))[:, None]
    _H = (2 * _q**3 - 3 * _q**2 + 1) * _a + (_q**3 - 2 * _q**2 + _q) * _T * _L + (-2 * _q**3 + 3 * _q**2) * _b + (_q**3 - _q**2) * _tb * _L
    _path = np.vstack([_P1, _H[1:]]); _d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(_path, axis=0), axis=1))])
    _t = np.linspace(0, _d[-1], _ib - _ia + 1); _new = np.stack([np.interp(_t, _d, _path[:, 0]), np.interp(_t, _d, _path[:, 1])], axis=1)
    _hd = np.unwrap(np.arctan2(np.gradient(_new[:, 1]), np.gradient(_new[:, 0]))); _cv = np.abs(np.gradient(_hd)) / (_d[-1] / (_ib - _ia))
    print('beside Howard yard the line laid as in 1938 from s=%.0f to %.0f: moved by up to %.1f m; %.1f m long where today\'s is %.1f (its stations %.3f m apart); sharpest curve %.0f m radius'
          % (_e['from'], _e['to'], np.linalg.norm(_new - _old, axis=1).max(), _d[-1], (_ib - _ia) * STEP, _d[-1] / (_ib - _ia), 1 / max(_cv.max(), 1e-9)))
    line[_ia:_ib + 1] = _new; RELAID = (float(_e['from']), float(_e['to']))
n = len(line); S = S0 + np.arange(n) * STEP
tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]
right = np.stack([-tan[:, 1], tan[:, 0]], axis=1)                    # x east, z south: right of travel
hd = np.unwrap(np.arctan2(tan[:, 0], -tan[:, 1])); curv = np.abs(np.gradient(hd, STEP))
def s_at(p_): k_ = int(np.argmin(np.linalg.norm(line - np.array(p_), axis=1))); return float(S[k_] + (np.array(p_) - line[k_]) @ tan[k_])
CTA_END, STREETS = 0.0, []                                           # (0: the CTA's runs end where the line does)
if LINE == 'evanston':
    CTA_END = s_at(end0)                                                 # the CTA's runs end at Linden's bumpers, where the 'L' did
    # Greenleaf: the track in the street from the end of the curve off the right of way to the start of the one onto the next
    STREETS = [(round(s_at(ext_cuts[0][1]) - 10, 1), round(s_at(ext_cuts[1][0]) + 5, 1), 7.5, 0)]   # (from, to, half the width kerb to kerb (ASSUMED), paving: brick, ASSUMED)
    print('line beyond Linden: CTA end %.0f, Greenleaf %s, end %.0f' % (CTA_END, STREETS, S[-1]))
print('line: %d stations, %.0f m beyond S0 = %.0f, tightest radius %.0f m at s=%.0f' % (n, (n - 1) * STEP, S0, 1 / max(curv[keep_n:].max(), 1e-9), S[keep_n + int(np.argmax(curv[keep_n:]))]))

# ---- elevation ----
def load(p): return np.array(Image.open(os.path.join(ROOT, p))).astype(np.float64)
DEMS = []                                                            # (raster, (lon0, lat0, lon1, lat1)), the first that holds a place gives it
for d_ in C['dems']:
    if isinstance(d_, str):                                             # (a file that lists its rasters)
        for b_ in json.load(open(os.path.join(ROOT, d_))):
            if os.path.exists(os.path.join(ROOT, b_['file'])): DEMS.append((load(b_['file']), tuple(b_['box'])))
    else: DEMS.append((np.hstack([load(f_) for f_ in d_[0]]), d_[1]))
def sample(d, box, lon, lat):
    H_, W_ = d.shape
    fx = (lon - box[0]) / (box[2] - box[0]) * W_ - 0.5; fy = (box[3] - lat) / (box[3] - box[1]) * H_ - 0.5
    x0 = np.clip(np.floor(fx).astype(int), 0, W_ - 2); y0 = np.clip(np.floor(fy).astype(int), 0, H_ - 2)
    u = np.clip(fx - x0, 0, 1); v = np.clip(fy - y0, 0, 1)
    return d[y0, x0] * (1 - u) * (1 - v) + d[y0, x0 + 1] * u * (1 - v) + d[y0 + 1, x0] * (1 - u) * v + d[y0 + 1, x0 + 1] * u * v
def height(xz):
    xz = np.asarray(xz, float); shp = xz.shape[:-1]; q = xz.reshape(-1, 2)
    lat = lat0 + np.degrees(-q[:, 1] / RM); lon = lon0 + np.degrees(q[:, 0] / (RN * coslat))
    out = np.full(len(q), np.nan)
    for d, box in reversed(DEMS):
        ins = (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2])
        if ins.any(): out[ins] = sample(d, box, lon[ins], lat[ins])
    return out.reshape(shp)
patch = [height(line + right * o + tan * f) for o in (-1.5, 0, 1.5) for f in (-2, 0, 2)]
raw = np.median(np.array(patch), axis=0)

# ---- stops ----
def s_of(p): k_ = int(np.argmin(np.linalg.norm(line - np.array(p), axis=1))); return float(S[k_] + (np.array(p) - line[k_]) @ tan[k_])
STOPS = {'evanston': [('South Boulevard', 'South Boulevard'), ('Main Street', 'Main'), ('Dempster Street', 'Dempster'), ('Davis Street', 'Davis'), ('Foster Street', 'Foster'),
                      ('Noyes Street', 'Noyes'), ('Central Street', 'Central'), ('Isabella Street', None), ('Linden Avenue', 'Linden')],
         'ravenswood': [(t_['name'], t_['at']) for t_ in R50['stations'] if t_['open']] if R50 else []}[LINE]      # (the record's own places)
# Isabella's station stood at the street's level crossing (CL-IS): where the map's Isabella Street crosses the line
def street_cross(name):
    best_ = None
    for fn in sorted(glob.glob(os.path.join(ROOT, 'build/evanston/api/*.json'))):
        for e in json.load(open(fn))['elements']:
            t = e.get('tags', {})
            if e['type'] != 'way' or t.get('name') != name or 'highway' not in t: continue
            q = np.array([proj(g['lat'], g['lon']) for g in e['geometry']])
            for u_ in np.linspace(0, 1, 200):
                pts_ = q[:-1] + (q[1:] - q[:-1]) * u_
                dd = cKDTree(line).query(pts_)
                k_ = int(np.argmin(dd[0]))
                if dd[0][k_] < 6 and (best_ is None or dd[0][k_] < best_[0]): best_ = (dd[0][k_], tuple(pts_[k_]))
    return best_[1] if best_ else None
stops = []
for name, osm in STOPS:
    q = None
    if isinstance(osm, list): q = proj(*osm)
    elif osm and osm in stations_osm:
        cand = stations_osm[osm]; q = min(cand, key=lambda c_: float(np.min(np.linalg.norm(line - np.array(c_), axis=1))))
    elif name == 'Isabella Street': q = street_cross('Isabella Street')
    if q is None: print('no place for', name); continue
    stops.append((name, round(s_of(q), 1)))
# the North Shore's own stops beyond Linden (its timetable of 5 June 1949: Wilmette Ave., Forest Ave.): "Wilmette Ave. (Main
# Station)" between Wilmette and Central Avenues' crossings, "Forest and Elmwood" between theirs (the rule book's list of
# stations); low platforms and a shelter (STATION_HALT) until each is modelled
STOP_KINDS = {}
for name, a_, b_ in () if LINE != 'evanston' else (('Wilmette Avenue', 'Wilmette Avenue', 'Central Avenue'), ('Forest Avenue', 'Forest Avenue', 'Elmwood Avenue')):
    qa_, qb_ = street_cross(a_), street_cross(b_)
    if qa_ is None or qb_ is None: print('no place for', name); continue
    stops.append((name, round((s_of(qa_) + s_of(qb_)) / 2, 1))); STOP_KINDS[name] = 8
for t_ in R50['stations'] if R50 else ():
    if not t_['open']: stops.append((t_['name'], round(s_of(proj(*t_['at'])), 1))); STOP_KINDS[t_['name']] = 11      # shut, its platforms still standing (STATION_CLOSED): drawn, and no stop
stops.sort(key=lambda st: st[1])
print('stops', stops)
def stop_s(nm): return next(s_ for n_, s_ in stops if n_ == nm)

# ---- the rail ----
def form_evanston():
    """the formation's level at each station, the bridges, and from where on streets may cross on the level"""
    # Howard to the North Shore Channel the line stands on solid fill between retaining walls (1908-10, and 1928-31 north
    # of University Place), and comes down on the far bank to the ground for Isabella Street and Wilmette. The bare-earth
    # data keeps the fill and shows what passes under it as dips below the fill on both sides: the streets, the longer
    # steel viaducts of 1928-31 over the streets and station houses at Foster, Noyes and Central, and the channel. Each is
    # bridged. A street bridge has its rails at least 5.3 m over the street (as on the main line's embankment south of
    # Howard), the fill ramping up to that at no more than 1.8 per cent: 5.6 m over the lowest point the data finds under
    # the span, since the street as drawn (its crown, and the ground about it) stands up to a metre above that.
    isab = stop_s('Isabella Street')
    fillzone = (S > S0 + KEEP) & (S < isab - 40)
    WIN = 16                                                             # 80 m either way
    maxL = np.array([raw[max(0, i - WIN):i + 1].max() for i in range(n)]); maxR = np.array([raw[i:i + WIN + 1].max() for i in range(n)])
    dip = (raw < np.minimum(maxL, maxR) - 2.0) & fillzone
    spans = []
    i = 0
    while i < n:
        if dip[i]:
            j = i
            while j + 1 < n and dip[j + 1]: j += 1
            a_, b_ = S[i] - 2.5, S[j] + 2.5
            if b_ - a_ >= 7.5: spans.append(['bridge', float(a_), float(b_)])
            i = j + 1
        else: i += 1
    # The bridge over Howard yard's loop track and Chicago Avenue (data/howard_yard_1950.json, 'evanston_bridge'), and the fill
    # from it to today's line: the fill of 1908-10 is gone from there (the flyover of 1991 stands beside it) and the data has
    # the street's level, with no fill for the street to dip under, so the rule above finds no bridge and would bring the
    # rails down to the street. The bridge is added, and the stretch beyond it counts as fill between the yard's level and
    # today's fill where the old line comes back to it.
    if _hy.get('evanston_bridge'):
        _eb = _hy['evanston_bridge']
        spans = sorted([sp for sp in spans if sp[2] < _eb['from'] or sp[1] > _eb['to']] + [['bridge', float(_eb['from']), float(_eb['to'])]], key=lambda sp: sp[1])
    mask = np.convolve(dip, np.ones(5), 'same') > 0
    if _hy.get('evanston_bridge') and RELAID: mask = mask | ((S >= float(_hy['evanston_bridge']['from'])) & (S <= RELAID[1]) & (raw < raw[int(round((RELAID[1] - S0) / STEP))] - 1.0))
    form = raw.copy(); idx = np.arange(n)
    if mask.any(): form[mask] = np.interp(idx[mask], idx[~mask], raw[~mask])
    req = np.full(n, -1e9)
    for _, a_, b_ in spans:
        q_ = (S >= a_) & (S <= b_)
        if not q_.any(): continue
        need = float(raw[q_].min()) + 5.6 - 0.55
        if b_ - a_ > 60 and need > form[q_].max() + 1.0: continue          # (the channel: its bed is no street)
        d_ = np.maximum(0, np.maximum(a_ - S, S - b_))
        req = np.maximum(req, need - C['grade'] * d_)
    form = np.maximum(form, req)
    # no grade steeper than 1.8 per cent on the fill: where the data steps up (the yard's level north of Howard to the fill's
    # top at the first street bridge) the lower side is raised to a steady ramp
    g_ = C['grade'] * STEP
    for i in range(1, n): form[i] = max(form[i], form[i - 1] - g_) if fillzone[i] else form[i]
    for i in range(n - 2, -1, -1): form[i] = max(form[i], form[i + 1] - g_) if fillzone[i] else form[i]
    return form, spans, isab - 60
def form_ravenswood():
    """(the same) The structure of 1907 stands as it did: its rails lie where the county's lidar surface of 2022 has them (the record's `rail_2022`), over the Chicago & North Western's bank and
    down the ramp west of Western Avenue as well; nowhere less than 5.6 m over the street, as on the main line. West of the ramp's foot they lie on the ground as the data has it, but for the
    trestle over the North Branch."""
    street = np.array([np.percentile(raw[max(0, i - 16):i + 17], 25) for i in range(n)]); rows = R50['rail_2022']['rows']; at_ = np.array([s_of(proj(r_[0], r_[1])) for r_ in rows]); h_ = np.array([r_[2] for r_ in rows]); o_ = np.argsort(at_)
    end, foot = s_of(proj(*R50['ramp']['steel_ends'])), s_of(proj(*R50['ramp']['foot'])); a_, b_ = s_of(proj(*R50['bridge']['a'])), s_of(proj(*R50['bridge']['b']))
    s0_, k_ = S0 + KEEP + C['level'] + 100, at_[o_] < foot + 10; steel = np.interp(S, np.append(s0_, at_[o_][k_]), np.append(mrail[int(s0_ / STEP)], h_[o_][k_])) - 0.55
    steel = np.where(S < end - 500, np.maximum(steel, street + 5.6 - 0.55), steel); top_ = s_of(proj(*R50['ramp']['top'])) - 60
    steel = np.where(S > top_, np.minimum(np.interp(top_, S, steel), np.interp(foot, S, raw) + R50['ramp']['drawn']['grade'] * (foot - S)), steel)      # (the ramp: level on from the platforms, then down to its foot at one grade)
    w = np.clip((S - foot + 40) / 80.0, 0, 1); form = steel * (1 - w) + raw * w
    m_ = (S > a_ - 12) & (S < b_ + 12); form[m_] = np.interp(S[m_], S[~m_], form[~m_])      # (over the river: from bank to bank)
    print('rails over the street: least %.2f m short of the ramp, at s = %.0f; %.1f m at the most, at s = %.0f' % tuple(v_ for f_ in (np.argmin, np.argmax) for q_ in [int(f_((form + 0.55 - street)[S < end - 500][40:])) + 40] for v_ in ((form + 0.55 - street)[q_], S[q_])))
    return form, [['bridge', 0.0, round(end, 1)], ['bridge', round(a_, 1), round(b_, 1)]], end + 60
form, spans, GROUND_S0 = {'evanston': form_evanston, 'ravenswood': form_ravenswood}[LINE]()
kv = np.exp(-0.5 * (np.arange(-24, 25) * STEP / 40.0) ** 2); kv /= kv.sum()
# (in a street the rails lie in the paving: the track a little proud of the street's surface, as in Milwaukee's streets;
# eased over 120 m either end, as src/world.cpp's street_weight)
cw_ = np.zeros(n)
for a_, b_, _, _ in STREETS: cw_ = np.maximum(cw_, np.clip((S - a_ + 60) / 120.0, 0, 1) * np.clip((b_ - S + 60) / 120.0, 0, 1))
rail = np.convolve(np.concatenate([np.full(24, form[0]), form, np.full(24, form[-1])]), kv, 'valid') + 0.55 * (1 - cw_) + 0.24 * cw_
# Where it leaves the main line the rails are the main line's, easing into its own over 100 m: from C['level'] beyond
# the place the two lines part, where this line's tracks are clear of the main line's (its southbound track crosses the
# main line's northbound on the level 70 m beyond it: the junction is one level, on whichever line it is seen from. Until
# 0.2.60 the easing began where the lines part, and the two lines' rails stood half a metre apart at that crossing).
w_ = np.clip((S - (S0 + KEEP + C['level'])) / 100.0, 0, 1); w_ = w_ * w_ * (3 - 2 * w_)      # (over 100 m: at Howard the main line turns down into its cut from 150 m on, and by then the Evanston line is climbing to its first bridge)
rail = mrail[nA:nA + n] * (1 - w_) + rail * w_
rail[:keep_n + 1] = mrail[nA:nA + keep_n + 1]
grade = np.gradient(rail, STEP)
print('rail %.1f .. %.1f m, steepest grade %.1f permille at s=%.0f; %d bridges %s' % (rail.min(), rail.max(), np.abs(grade[keep_n + 30:]).max() * 1000, S[keep_n + 30 + int(np.argmax(np.abs(grade[keep_n + 30:])))], len(spans), [(round(a_), round(b_ - a_)) for _, a_, b_ in spans]))

# ---- the southbound line and the other tracks ----
dsb, isb = cKDTree(SBT).query(line)
rel = SBT[isb] - line
sb_lat = (rel * right).sum(1)
if LINE == 'ravenswood':
    # Measured square across from each station. Through the junction the inbound track is the main line's southbound outer one (track 1) until ours, coming over from track 4, has drawn near it;
    # there the branch's inbound track leaves it, and lies beside ours round the curve (the two easing into one another as ours crosses track 1: the map's points are too coarse to follow there).
    def across(P):
        out = np.full(n, np.nan)
        for i in range(n):
            q_ = P - line[i]; al = q_ @ tan[i]; la = q_ @ right[i]; j_ = np.nonzero((al[:-1] <= 0) != (al[1:] <= 0))[0]; j_ = j_[np.abs(la[j_]) < C['apart']]
            if len(j_): k_ = j_[np.argmin(np.abs(la[j_] + SPACING))]; out[i] = la[k_] + (la[k_ + 1] - la[k_]) * al[k_] / (al[k_] - al[k_ + 1])
        return out
    mt_ = np.gradient(mline, axis=0); mt_ /= np.linalg.norm(mt_, axis=1)[:, None]; one = across((mline + np.stack([-mt_[:, 1], mt_[:, 0]], axis=1) * mtrk[:, 3][:, None])[nA - 6:nA + 60]); sb_lat = across(SBT)
    w_ = 1.5 * np.clip((S - S0 - 90) / 30.0, 0, 1); one = np.where(np.isnan(one), 0.0, one); one = (one - SPACING) / 2 - np.sqrt((one + SPACING) ** 2 + w_ ** 2) / 2
    sb_lat = np.where(np.isnan(sb_lat), -SPACING, sb_lat); wide_ = -SPACING - sb_lat; sb_lat = -SPACING - np.where(wide_ < 2.8, 2 * np.maximum(wide_ - 1.4, 0), wide_)      # (up to 1.4 m more than the tracks' usual distance is the map's points; from 2.8 m on, an island platform's room, all of it is so)
    junction_sb = np.where(S < S0 + 200, one, -SPACING)
else: sb_lat = np.where(dsb < 12, sb_lat, -SPACING)
ks = np.exp(-0.5 * (np.arange(-10, 11) * STEP / 15.0) ** 2); ks /= ks.sum()
sb_lat = np.convolve(np.concatenate([np.full(10, sb_lat[0]), sb_lat, np.full(10, sb_lat[-1])]), ks, 'valid')
sb_lat = np.minimum(np.clip(sb_lat, -C['apart'], -SPACING), -SPACING)        # never closer than 13 ft; wider where the map has them apart (the island platforms)
msb = mtrk[nA:nA + n, 3]
wsb = np.clip((S - (S0 + KEEP)) / 120.0, 0, 1); wsb = wsb * wsb * (3 - 2 * wsb)
sb = msb * (1 - wsb) + sb_lat * wsb
if LINE == 'ravenswood': wsb = np.clip((S - S0 - 230) / 60.0, 0, 1); wsb = wsb * wsb * (3 - 2 * wsb); sb = junction_sb * (1 - wsb) + sb_lat * wsb
if RELAID:          # (beside Howard yard the two tracks at the line's own distance apart, as before the flyover: eased in over 30 m either end)
    _wr = np.clip(np.minimum(S - RELAID[0], RELAID[1] + 30.0 - S) / 30.0, 0, 1); _wr = _wr * _wr * (3 - 2 * _wr); sb = sb * (1 - _wr) + (-SPACING) * _wr
trk = np.full((n, 3), ABSENT)
trk[:, 0] = sb                                                       # the southbound track, as the main line's double track has it
trk[:keep_n + 1] = mtrk[nA:nA + keep_n + 1, :3]
# Beyond the stretch kept from the main line its other tracks at Howard are the main line's own (the platform tracks
# running on into the Skokie Valley pair): they are drawn on this line as side tracks, from the main line's own geometry
# (tools/build_branches.py, the junction laid once). Until 0.2.60 two of them ran on here as 30 m stubs beside those.
# And through the junction the southbound track is listed in the third place, where the west platform track it runs on
# from is listed, and in the first only once it has come alongside ours (150 m on), as the main line's own list has its
# southbound track beyond the junction. It was listed in the first place from the start: that place went from the inner
# platform track to the southbound, 9 m aside in one station, which drew a piece of track across the junction.
trk[keep_n + 1:keep_n + 30, 0] = ABSENT
trk[keep_n + 1:keep_n + 30, 2] = sb[keep_n + 1:keep_n + 30]
sb[:keep_n + 1] = msb[:keep_n + 1]
left = np.minimum(sb, np.where(trk < ABSENT, trk, 0).min(axis=1))
widen = np.maximum(0, -left - SPACING)

# ---- ground either side ----
ground = np.stack([np.median(np.array([height(line + right * ((o - widen)[:, None] if o < 0 else o) + tan * f) for f in (-2, 0, 2)]), axis=0) for o in OFFS], axis=1)
ground = np.where(np.isnan(ground), rail[:, None] - 0.55, ground)

# ---- the wide ground grid on the main line's lattice ----
src = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
import re
mm = re.search(r'extern const RouteData route_howard_dempster = \{\s*"[^"]*", [-\d.]+, [-\d.]+, [\d.]+, \d+, pts,\s*\d+, offs, ground, \d+, spans, \d+, stops,\s*([-\d.]+), ([-\d.]+), ([\d.]+), (\d+), (\d+), ([-\d.]+), grid', src)
MGX0, MGZ0 = float(mm.group(1)), float(mm.group(2))
lx, lz = line[:, 0], line[:, 1]
gx0 = MGX0 + math.floor((lx.min() - GRID_MARGIN - MGX0) / GRID) * GRID
gz0 = MGZ0 + math.floor((lz.min() - GRID_MARGIN - MGZ0) / GRID) * GRID
gnx = int((lx.max() + C['east'] - gx0) / GRID) + 2; gnz = int((lz.max() + GRID_MARGIN - gz0) / GRID) + 2
rows, row0, rown = [], [], []
for j in range(gnz):
    z = gz0 + j * GRID; m_ = np.abs(lz - z) < GRID_MARGIN + GRID
    if not m_.any(): m_ = np.abs(lz - z) == np.abs(lz - z).min()
    i0 = max(0, int((lx[m_].min() - GRID_MARGIN - gx0) / GRID)); i1 = min(gnx - 1, int((lx[m_].max() + C['east'] - gx0) / GRID) + 1)
    X = gx0 + np.arange(i0, i1 + 1) * GRID; Z = np.full(len(X), z)
    smp = [height(np.stack([X + ox, Z + oz], axis=-1)) for ox in (-8, 0, 8) for oz in (-8, 0, 8)]
    with np.errstate(all='ignore'): r_ = np.nanmedian(np.array(smp), axis=0)
    rows.append(r_); row0.append(i0); rown.append(i1 - i0 + 1)
fillv = float(np.nanmedian(np.concatenate(rows)))
for j in range(gnz):
    r_ = rows[j]; ok = ~np.isnan(r_)
    rows[j] = np.interp(np.arange(len(r_)), np.nonzero(ok)[0], r_[ok]) if ok.any() else np.full(len(r_), fillv)
gbase = float(np.floor(min(r_.min() for r_ in rows)))
gq = [np.round((r_ - gbase) * 10).astype(int) for r_ in rows]
growoff = np.concatenate([[0], np.cumsum(rown)])
print('grid %d x %d from (%.0f, %.0f), %d values' % (gnx, gnz, gx0, gz0, int(growoff[-1])))

# ---- the power: on the Evanston line trolley wire from Howard to Isabella, third rail on to Linden (CL-IS), the North Shore's wire beyond ----
# (third rail replaced the wire between Howard and South Boulevard only on 6 July 1963: CL-SB)
# (the Ravenswood has third rail from end to end)
power = [(S0, 0)] if LINE == 'ravenswood' else [(S0, 1), (stop_s('Isabella Street') - 30, 0), (CTA_END + 15, 1)]

# ---- write ----
os.makedirs(os.path.join(ROOT, 'src/gen'), exist_ok=True)
with open(os.path.join(ROOT, 'src/gen/route_%s.cpp' % LINE), 'w') as f:
    f.write('// GENERATED by tools/build_line.py %s - do not edit.\n// Alignment: (c) OpenStreetMap contributors, ODbL 1.0. Heights: USGS 3D Elevation Program, public domain.\n#include "../route.h"\n\n' % LINE)
    f.write('static const double pts[] = {\n' + ''.join('  %.3f, %.3f, %.3f,\n' % (line[i, 0], rail[i], line[i, 1]) for i in range(n)) + '};\n')
    f.write('static const float trk[] = {\n' + ''.join('  %.2f, %.2f, %.2f,\n' % tuple(t) for t in trk) + '};\n')
    f.write('static const float sb[] = {\n' + ''.join('  %.2f,\n' % v for v in sb) + '};\n')
    f.write('static const float offs[] = {' + ', '.join('%d' % o for o in OFFS) + '};\n')
    f.write('static const float ground[] = {\n' + ''.join('  ' + ', '.join('%.2f' % g for g in ground[i]) + ',\n' for i in range(n)) + '};\n')
    f.write('static const short grid[] = {\n' + ''.join('  ' + ','.join(str(v) for v in gq[j]) + ',\n' for j in range(gnz)) + '};\n')
    f.write('static const int growoff[] = {' + ','.join(str(v) for v in growoff) + '};\nstatic const short grow0[] = {' + ','.join(str(v) for v in row0) + '};\nstatic const short grown[] = {' + ','.join(str(v) for v in rown) + '};\n')
    f.write('static const RouteSpan spans[] = {\n' + ''.join('  { %.1f, %.1f, SPAN_BRIDGE },\n' % (a_, b_) for _, a_, b_ in spans) + '  { 0, 0, SPAN_BRIDGE }\n};\n')
    f.write('static const RouteStop stops[] = {\n' + ''.join('  { "%s", %.1f },\n' % st for st in stops if STOP_KINDS.get(st[0]) != 11) + '};\n')
    f.write('extern const RouteData route_%s = {\n  "%s", %.9f, %.9f, %.1f, %d, pts,\n  %d, offs, ground, %d, spans, %d, stops,\n  %.1f, %.1f, %.1f, %d, %d, %.1f, grid, growoff, grow0, grown,\n  trk, sb,\n  0, 0, 0, nullptr\n};\n'
            % (LINE, C['title'], lat0, lon0, STEP, n, len(OFFS), len(spans), sum(STOP_KINDS.get(st[0]) != 11 for st in stops), gx0, gz0, GRID, gnx, gnz, gbase))
    f.write('extern const float LINE_POWER_%s[] = {%s};\nextern const int NLINE_POWER_%s = %d;\n' % (LINE.upper(), ', '.join('%.1ff, %d' % p for p in power), LINE.upper(), len(power)))
# the joined line, for the scene and side-track tools
out = os.path.join(ROOT, 'build/line_%s' % LINE); os.makedirs(out, exist_ok=True)
jline = np.vstack([mline[:nA], line]); jtrk = np.vstack([mtrk[:nA], np.column_stack([trk, sb])])
np.save(os.path.join(out, 'route_line.npy'), jline); np.save(os.path.join(out, 'route_tracks.npy'), jtrk)
jrail = np.concatenate([mrail[:nA], rail]); jraw = np.concatenate([np.array([float(r['raw_ground']) for r in mprof[:nA]]), raw])
JS = np.arange(len(jline)) * STEP
jgrade = np.gradient(jrail, STEP)
with open(os.path.join(out, 'route_profile.csv'), 'w') as f:
    f.write('s,east,north,rail,raw_ground,masked,grade_permille\n')
    for i in range(len(jline)): f.write('%.1f,%.3f,%.3f,%.3f,%.3f,%d,%.2f\n' % (JS[i], jline[i, 0], -jline[i, 1], jrail[i], jraw[i], 0, jgrade[i] * 1000))
jm = dict(meta)
jm.update({'line': LINE, 's0': S0, 'keep': KEEP, 'ground_s0': GROUND_S0, 'street0': 1e9, 'north_s0': 1e9, 'spans': [sp for sp in meta['spans'] if sp[2] <= S0] + spans,
           'stops': stops, 'power': power, 'streets': STREETS, 'stop_kinds': STOP_KINDS, 'reach': REACH, 'streets_past': C.get('streets_past', 350.0), **{k_: C[k_] for k_ in ('gates', 'far', 'ground') if k_ in C}, **({'cta_end': CTA_END} if CTA_END else {})})
json.dump(jm, open(os.path.join(out, 'route_meta.json'), 'w'))
U = LINE.upper()
def line_file(t):
    """a line that the world's list of side tracks has no sections for (all but the Evanston) brings its own, tools/line_rails.py"""
    if LINE == 'evanston': return t
    t = t.replace('extern const short BRANCH_SEC_%s[];\n' % U, 'extern const int LINE_RAILS_OF_%s, LINE_RAIL_RUNS_%s[][3], NLINE_RAIL_RUNS_%s; extern const short LINE_RAIL_SECS_%s[]; extern const SceneRail LINE_RAILS_%s[]; extern const int NLINE_RAILS_%s;\nextern const LineView VIEW_OF_MAIN_%s, VIEW_TO_MAIN_%s;\n' % ((U,) * 8))
    t = re.sub(r'struct TtStop; struct TtTrain; extern const TtStop [^\n]*\n', '', t).replace('TT_STOPS_%s, TT_TRAINS_%s, &TT_NTRAINS_%s' % ((U,) * 3), 'nullptr, nullptr, nullptr')          # (the North Shore's trains pass it by, on the main line: src/line.h, line_parted)
    t = t.replace('BRANCH_SEC_%s, plats' % U, 'nullptr, plats').replace('and tools/build_branches.py (src/line.h)', 'tools/line_rails.py and tools/line_views.py (src/line.h)')
    return t.replace('%.1f};\n' % CTA_END, '%.1f,\n  LINE_RAIL_RUNS_%s, &NLINE_RAIL_RUNS_%s, LINE_RAIL_SECS_%s, LINE_RAILS_%s, &NLINE_RAILS_%s, &LINE_RAILS_OF_%s, %.1f, "%s", %d, %d, %.1f, %.1f, &VIEW_OF_MAIN_%s, &VIEW_TO_MAIN_%s};\n'
                     % ((CTA_END,) + (U,) * 6 + (next((a_ for _, a_, b_ in spans if abs(b_ - a_ - R50['bridge']['length']) < 1), 0), C['course'], R50['services']['cars']['rush'], R50['services']['cars']['midday']) + tuple(C.get('slim', (0.0, 0.0))) + (U, U)))
with open(os.path.join(ROOT, 'src/gen/line_%s.cpp' % LINE), 'w') as f:
    f.write(line_file('// GENERATED by tools/build_line.py %s - do not edit. The line\'s own data, made by tools/build_line.py,\n'
            '// tools/build_scene.py with LINE=%s, and tools/build_branches.py (src/line.h).\n#include "../line.h"\n'
            'extern const RouteData route_%s; extern const SceneData scene_%s;\n'
            'extern const short BRANCH_SEC_%s[];\n'
            'extern const int AREA_OF_MAIN_%s[]; extern const int NAREA_OF_MAIN_%s;\n'
            'extern const float LINE_POWER_%s[]; extern const int NLINE_POWER_%s;\n'
            'struct TtStop; struct TtTrain; extern const TtStop TT_STOPS_%s[]; extern const TtTrain TT_TRAINS_%s[]; extern const int TT_NTRAINS_%s;\n'
            'static const ScenePlat plats[] = {{0, 0, 0, 0, 0, 0, -1, 0}}; static const int nplats = 0;\n'
            'static const float streets[] = {%s}; static const int nstreets = %d;\n'
            'extern const LineData line_%s = {"%s", %.1f, &route_%s, &scene_%s, BRANCH_SEC_%s, plats, &nplats,\n'
            '  AREA_OF_MAIN_%s, &NAREA_OF_MAIN_%s, LINE_POWER_%s, &NLINE_POWER_%s,\n  TT_STOPS_%s, TT_TRAINS_%s, &TT_NTRAINS_%s, streets, &nstreets, %.1f};\n'
            % (LINE, LINE, LINE, LINE, U, U, U, U, U, U, U, U, ', '.join('%.1ff, %.1ff, %.2ff, %d' % st_ for st_ in STREETS) or '0', len(STREETS),
               LINE, C['title'], S0, LINE, LINE, U, U, U, U, U, U, U, U, CTA_END)))
print('wrote src/gen/route_%s.cpp, src/gen/line_%s.cpp and build/line_%s/' % (LINE, LINE, LINE))
import one_ground; one_ground.main(False)          # (the ground is held once: what the main line's file has of it is taken out of this one's again; tools/shore_land.py then, whose table says which corners a line holds)
