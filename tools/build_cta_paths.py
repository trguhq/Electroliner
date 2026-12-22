#!/usr/bin/env python3
"""The courses the Chicago Transit Authority's trains take over the drawn tracks, 1950
-> src/gen/cta_paths.cpp

A course is a line through the tracks as drawn: the route's own tracks (build/route_tracks.npy)
and the side tracks (src/gen/branches.cpp), joined where one track ends on another. It is found
as the shortest way through that network between a few places given here for each service, a
train never reversing at a switch. Run after tools/build_branches.py.

Services and their ways round the Loop are from docs/CTA_ROUTES_1950.md: both Loop tracks ran
counter-clockwise; the Ravenswood used the Outer track, Lake Street (and the Metropolitan
routes) the Inner. From 15 January 1950 the Ravenswood ran round the Inner Loop late in the
evening and on Sundays, over the two crossovers worked from Tower 18 (tools/tower18.py): that
is a second course, which no train starts on; a train is turned onto it at the facing switch
(src/cta.cpp).
"""
import os, re, json, math, csv, heapq, sys
import numpy as np
from scipy.spatial import cKDTree

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
# One set of courses for every line (0.2.61). They are found over the joined Evanston line (the main line to Howard Street
# and the Evanston line on to Linden Avenue: build/line_evanston, tools/build_line.py), which is the whole of the CTA's
# North Side, with the world's one list of side tracks as that line sees them (src/gen/branches.cpp, BRANCH_SEC_EVANSTON).
# A point on the Evanston line's own track beyond the junction is given as track 5 (northbound) or 6 (southbound), with
# its distance along that line: one of the driven line's own tracks when the Evanston line is driven, and none of them on
# the main line (src/cta.cpp, cta_col). Until 0.2.60 the tool was run for each line and wrote two sets; the main line's had
# the Evanston trains come on at Main Street, off the edge of its own track.
if os.environ.get('LINE'): raise SystemExit('tools/build_cta_paths.py makes one set of courses for every line (src/gen/cta_paths.cpp): run it without LINE')
LINE = 'evanston' if os.path.exists(os.path.join(ROOT, 'build', 'line_evanston', 'route_meta.json')) else ''
LDIR = os.path.join(ROOT, 'build', 'line_' + LINE) if LINE else os.path.join(ROOT, 'build')
meta = json.load(open(os.path.join(LDIR, 'route_meta.json')))
line = np.load(os.path.join(LDIR, 'route_line.npy'))            # x, z (z = -north)
trk = np.load(os.path.join(LDIR, 'route_tracks.npy'))           # trk0, trk1, trk2, sb: metres right of ours
rail = np.array([float(r['rail']) for r in csv.DictReader(open(os.path.join(LDIR, 'route_profile.csv')))])
STEP = meta['step']; LAT0, LON0, RN, RM = meta['lat0'], meta['lon0'], meta['RN'], meta['RM']
def enu(lat, lon): return np.array([math.radians(lon - LON0) * RN * math.cos(math.radians(LAT0)), -math.radians(lat - LAT0) * RM])
tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]
right = np.stack([-tan[:, 1], tan[:, 0]], 1)
S_LO, S_HI = 20.0, (min(float(meta['howard']) + 300, (len(line) - 2) * STEP) if not LINE else (len(line) - 2) * STEP)

# ---- the tracks as lines of points ----
polys = []          # (points (n, 3: x, z, y), tag)
def add(p, tag):
    if len(p) >= 2: polys.append((np.asarray(p, float), tag))
k0, k1 = int(S_LO / STEP), int(S_HI / STEP)
ks = np.arange(k0, k1 + 1)
add(np.column_stack([line[ks], rail[ks]]), 'ours')
for c, name in ((3, 'beside'), (0, 'trk0'), (1, 'trk1')):
    ok = trk[ks, c] < 900
    if c != 3: ok &= np.abs(trk[ks, c] - trk[ks, 3]) > 0.5            # (south of Howard the third column is the southbound track itself)
    else: ok &= np.abs(trk[ks, c]) > 0.5                              # (0: no second track, as round our own curve at Tower 18, where the Inner track ends in Lake Street and the southbound begins in Wells Street)
    run = []
    for i, k in enumerate(ks):
        if ok[i]: run.append(np.concatenate([line[k] + right[k] * trk[k, c], [rail[k]]]))
        else:
            add(run, name); run = []
    add(run, name)
_bsrc = open(os.path.join(ROOT, 'src/gen/branches.cpp')).read()
rows = [tuple(float(x) for x in g) for g in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\}', _bsrc)]
B = np.array(rows); nxt = B[:, 3].astype(int)
# (the section that draws each point on this line; -1000: it is no side track of it)
if LINE:
    _i = _bsrc.index('BRANCH_SEC_%s[]' % LINE.upper()); _i = _bsrc.index('{', _i); BSEC = np.array([int(v_) for v_ in _bsrc[_i + 1:_bsrc.index('}', _i)].replace('\n', ' ').split(',') if v_.strip()])[:len(B)]
else: BSEC = B[:, 4].astype(int)
starts = [0] + [i + 1 for i in range(len(B) - 1) if nxt[i] != i + 1] + [len(B)]
zlo, zhi = enu(42.04 if not LINE else 42.10, LON0)[1], enu(41.80, LON0)[1]      # (a track is taken by where its first point lies: north to Main Street, Evanston; on the Evanston line to Wilmette)
for a, b in zip(starts[:-1], starts[1:]):
    if zlo < B[a, 1] < zhi and b - a >= 2 and BSEC[a] > -1000: add(B[a:b, [0, 1, 2]], 'side')
N = sum(len(p) for p, _ in polys)
X = np.concatenate([p[:, :2] for p, _ in polys]); Y = np.concatenate([p[:, 2] for p, _ in polys])
PID = np.concatenate([np.full(len(p), i) for i, (p, _) in enumerate(polys)])
first = np.cumsum([0] + [len(p) for p, _ in polys])
T = np.zeros((N, 2))
for i, (p, _) in enumerate(polys):
    t = np.gradient(p[:, :2], axis=0); t /= np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]; T[first[i]:first[i + 1]] = t
tree = cKDTree(X)

# ---- where one track ends on another ----
links = {}          # (node, dir) -> [(node, dir, cost)]
def link(a, b, c): links.setdefault(a, []).append((b[0], b[1], c))
nlink = 0
for i, (p, _) in enumerate(polys):
    for E, o in ((first[i], -1), (first[i + 1] - 1, +1)):
        u = T[E] * o
        near = [j for j in tree.query_ball_point(X[E], 7.0) if PID[j] != i]
        for q in sorted(set(PID[near])):
            js = [j for j in near if PID[j] == q]
            j = min(js, key=lambda j: np.linalg.norm(X[j] - X[E]))
            best = None
            for a in (j - 1, j):
                b = a + 1
                if a < first[q] or b >= first[q + 1]: continue
                d = X[b] - X[a]; L = np.linalg.norm(d)
                if L < 1e-6: continue
                d /= L; t = np.dot(X[E] - X[a], d); w_ = X[E] - X[a]; perp = abs(float(d[0] * w_[1] - d[1] * w_[0]))
                slack = 1.5 if (a == first[q] or b == first[q + 1] - 1) else 0.3
                if -slack <= t <= L + slack and (best is None or perp < best[0]): best = (perp, a, b, d)
            if best is None or best[0] > 0.8: continue
            perp, a, b, d = best
            cs = float(np.dot(u, d))
            if abs(cs) < 0.90: continue
            if cs > 0:      # leaving this track at its end, on along the other the way its points run
                link((E, o), (b, +1), float(np.linalg.norm(X[b] - X[E])) + 0.5)
                link((b, -1), (E, -o), float(np.linalg.norm(X[b] - X[E])) + 0.5)
            else:
                link((E, o), (a, -1), float(np.linalg.norm(X[a] - X[E])) + 0.5)
                link((a, +1), (E, -o), float(np.linalg.norm(X[a] - X[E])) + 0.5)
            nlink += 1
print('%d tracks, %d points, %d joins' % (len(polys), N, nlink))

# (0.2.33) Against the current of traffic a course pays four times the distance: southwards on our own (northbound) track, and
# northwards on the track beside it north of Tower 18 (s > 10400; round the Loop that track is the Inner Loop's, run both ways
# by these courses). Two ways into Wells Street came within a metre of the same length, and the Ravenswood's and the Evanston
# Express's inbound courses took the one that ran a kilometre down our northbound track from Chicago Avenue: trains met head
# on north of the Merchandise Mart and stood.
_OURS = [i for i, (p, t) in enumerate(polys) if t == 'ours']; _BES = [i for i, (p, t) in enumerate(polys) if t == 'beside']
_AGAINST = np.zeros((N, 2), bool)          # [node, 0: travelling -1, 1: travelling +1]
for i in _OURS: _AGAINST[first[i]:first[i + 1], 0] = True
_lt = cKDTree(line)
for i in _BES: _AGAINST[first[i]:first[i + 1], 1] = _lt.query(X[first[i]:first[i + 1]])[1] * STEP > 10400
def neighbours(n, d):
    m = n + d
    if first[PID[n]] <= m < first[PID[n] + 1]: yield m, d, float(np.linalg.norm(X[m] - X[n])) * (4.0 if _AGAINST[n, 1 if d > 0 else 0] else 1.0)
    for b in links.get((n, d), ()): yield b
def shortest(src, dst):
    dist = {src: 0.0}; prev = {}; pq = [(0.0, src)]
    while pq:
        c, st = heapq.heappop(pq)
        if st == dst: break
        if c > dist.get(st, 1e18): continue
        for m, d2, w in neighbours(*st):
            nc = c + w
            if nc < dist.get((m, d2), 1e18): dist[(m, d2)] = nc; prev[(m, d2)] = st; heapq.heappush(pq, (nc, (m, d2)))
    if dst not in dist: return None, dist
    out = [dst]
    while out[-1] != src: out.append(prev[out[-1]])
    return out[::-1], dist

def at_s(s, lateral): k = int(round(s / STEP)); return line[k] + right[k] * lateral, math.degrees(math.atan2(tan[k, 0], -tan[k, 1]))
def place(pos, heading, side, reach=12.0):
    """The track at a place: of those running the given way within reach, the right-hand, left-hand or nearest one."""
    h = np.array([math.sin(math.radians(heading)), -math.cos(math.radians(heading))]); r = np.array([-h[1], h[0]])
    cand = {}
    for j in tree.query_ball_point(pos, reach):
        cs = float(np.dot(T[j], h))
        if abs(cs) < 0.9: continue
        along = abs(float(np.dot(X[j] - pos, h)))
        if PID[j] not in cand or along < cand[PID[j]][0]: cand[PID[j]] = (along, j, 1 if cs > 0 else -1, float(np.dot(X[j] - pos, r)))
    if not cand: return None
    v = list(cand.values())
    # tracks less than 1.2 m apart across are one track drawn twice: take either
    pick = max(v, key=lambda c: c[3]) if side == 'R' else min(v, key=lambda c: c[3]) if side == 'L' else min(v, key=lambda c: abs(c[3]))
    return (pick[1], pick[2])

W = lambda lat, lon, heading, side, reach=12.0: (enu(lat, lon), heading, side, reach)
def On(col, s, back=False):          # one of the route's own tracks, at a distance along it
    i = next(i for i, (p, t) in enumerate(polys) if t == col and first[i + 1] - first[i] > 0 and np.linalg.norm(p[:, :2] - (line[int(s / STEP)] + right[int(s / STEP)] * (0 if col == 'ours' else trk[int(s / STEP), {'beside': 3, 'trk0': 0, 'trk1': 1}[col]])), axis=1).min() < 1.0)
    j = int(np.argmin(np.linalg.norm(polys[i][0][:, :2] - line[int(s / STEP)], axis=1)))
    return ('node', first[i] + j, -1 if back else 1)
RAV_W, LAKE_W = (41.94370, -87.6712), (41.88566, -87.6495)
# Between Chicago Avenue and Armitage the route has four tracks of its own (tools/build_route.py): the Ravenswood, a local, keeps to
# the outer pair as it does further north; the Evanston Express takes the inner pair if the switches as drawn let it over.
_k13 = int(13000 / STEP); _hd13 = math.degrees(math.atan2(tan[_k13, 0], -tan[_k13, 1]))
OUT_S = (line[_k13] + right[_k13] * (trk[_k13, 3] - 3.9), _hd13 + 180, 'N', 5.0); OUT_N = (line[_k13] + right[_k13] * 3.9, _hd13, 'N', 5.0)
SERVICES = [
    # name, cars at most, the places it passes
    # down track 1 (the southbound, beside ours) and round the Outer Loop; back up our own track, as the North Shore's trains ran
    ('Ravenswood', 6, [W(RAV_W[0], RAV_W[1], 90, 'R'), On('beside', 17250, True), On('beside', 16000, True), On('beside', 13000, True),
                       W(41.8820, -87.63388, 180, 'R'), W(41.87688, -87.6320, 90, 'R'),
                       On('ours', 9265), On('ours', 10035), On('ours', 13000), On('ours', 16000), On('ours', 17600), W(RAV_W[0], RAV_W[1], 270, 'R')]),
    ('Lake Street', 6, [W(LAKE_W[0], LAKE_W[1], 90, 'R'), W(41.8820, -87.63388, 180, 'L'), W(41.87688, -87.6320, 90, 'L'), On('beside', 9265), On('beside', 10035), W(41.88575, -87.6372, 270, 'R'), W(LAKE_W[0], LAKE_W[1], 270, 'R')]),      # (over to the westbound track by the first crossover west of Tower 18)
    # Garfield Park, Douglas Park and Logan Square: on and off the Inner Loop at Tower 8 (Wells and Van Buren), where their own
    # structure to the west is long gone: a circuit of the Inner track from that corner back to it
    ('Metropolitan', 6, [W(41.87688, -87.6330, 90, 'L'), On('beside', 9265), On('beside', 10035), W(41.88428, -87.63388, 180, 'L'), W(41.8820, -87.63388, 180, 'L'), W(41.87688, -87.6314, 90, 'L')]),
]
# (The place at 41.88428, Randolph and Wells on the Inner track, is there since Tower 18's two crossovers were laid: the way
# by the Lake Street crossover, the Outer-Loop-around curve and the Washington Street crossover is as short within a few
# metres as the Inner track's own curve, and a search over the tracks' points took it.)
# The Metropolitan main line as drawn (tools/old_l.py) and Tower 8 as it was in 1950 (tools/tower8.py): in from the west
# on the eastbound track, over the crossover in the junction's west side onto the north track and straight into the Inner
# Loop track; once round the Inner Loop; out of Wells Street by the curve off the Inner track, across the Outer, onto the
# westbound track. (Until Tower 8 was laid so, the only way west left the Outer track, and the course went round once and
# three quarters to reach it by a crossover at Washington Street that 1950 did not have.)
# (Both records are written by tools/build_branches.py, which runs once for every line and writes to build/: read from there.
# This tool looked in build/line_evanston, where a copy from the days of one run for each line still lay.)
_ol = os.path.join(ROOT, 'build', 'old_l.json'); _t8 = os.path.join(ROOT, 'build', 'tower8.json')
if not os.path.exists(_ol): _ol = os.path.join(LDIR, 'old_l.json')
if os.path.exists(_ol) and json.load(open(_ol)).get('metropolitan'):
    _m = json.load(open(_ol))['metropolitan']
    if os.path.exists(_t8):
        _w8 = json.load(open(_t8))
        SERVICES[2] = ('Metropolitan', 6, [W(_m['inbound_west'][0], _m['inbound_west'][1], 90, 'N', 4.5), W(_w8['in'][0], _w8['in'][1], 80, 'N', 1.5),
                                           On('beside', 9265), On('beside', 10035), W(41.88428, -87.63388, 180, 'L'), W(41.8820, -87.63388, 180, 'L'),
                                           W(_w8['out'][0], _w8['out'][1], 225, 'N', 1.5), W(_m['outbound_west'][0], _m['outbound_west'][1], 270, 'N', 4.5)])
    else:
        SERVICES[2] = ('Metropolitan', 6, [W(_m['inbound_west'][0], _m['inbound_west'][1], 90, 'N', 4.5), W(_m['inner_east_of_crossover'][0], _m['inner_east_of_crossover'][1], 90, 'N', 5.0),
                                           On('beside', 9265), On('beside', 10035), W(41.88428, -87.63388, 180, 'L'), W(41.8820, -87.63388, 180, 'L'), W(41.88428, -87.63388, 180, 'L'), W(_m['outbound_west'][0], _m['outbound_west'][1], 270, 'N', 4.5)])
# The Kenwood and Stock Yards shuttles (tools/old_l.py): in along the branch to the pocket track at Indiana Avenue, where the
# train reverses ('turn'), and out again; right-hand running, the pocket track being the north one of each branch's two.
if os.path.exists(_ol):
    _o = json.load(open(_ol))
    for _nm, _key in (('Kenwood', 'kenwood'), ('Stock Yards', 'stock_yards')):
        if _key not in _o: continue
        _b = _o[_key]; _east = _b['towards'] == 'east'
        _in, _out = (_b['north_far'], _b['south_far']) if _east else (_b['south_far'], _b['north_far'])      # towards Indiana: westbound on the Kenwood's north track, eastbound on the Stock Yards' south
        _hi, _ho = (270, 90) if _east else (90, 270)
        SERVICES.append((_nm, 2, [W(_in[0], _in[1], _hi, 'N', 2.5), W(_b['pocket'][0], _b['pocket'][1], _hi, 'N', 2.5), 'turn', W(_out[0], _out[1], _ho, 'N', 2.5)]))
# The Evanston line (docs/CTA_ROUTES_1950.md). In rush hours the Evanston Express: down from Evanston over the outer tracks
# (the North Shore's own, track 1 southbound and track 4 northbound), round the Outer Loop and back, calling only at Howard,
# Morse, Loyola, Wilson, Chicago, Merchandise Mart and the Loop stations. At other times a shuttle between Evanston and Howard,
# which reverses at Howard. Both come on and go off at the north edge of the drawn track, about Main Street.
# (Southbound it is held to the southbound track through Wilson, s = 20430: the shortest way took a short track past the platform.)
EV = (42.0310, -87.6792)
_exp_stops = ['Howard', 'Morse', 'Loyola', 'Wilson', 'Chicago', 'Merchandise Mart', 'Clark/Lake', 'State/Lake', 'Randolph/Wabash', 'Madison/Wabash', 'Adams/Wabash',
              'Dearborn-State-Van Buren', 'LaSalle and Van Buren', 'Quincy and Wells', 'Madison and Wells', 'Randolph and Wells']
def _routable(wps):
    try: st = [(w[1], w[2]) if isinstance(w[0], str) else place(*w) for w in wps]
    except StopIteration: return False
    return all(s_ is not None for s_ in st) and all(shortest(st[i_], st[i_ + 1])[0] is not None for i_ in range(len(st) - 1))
def _express(inner):
    try:
        sbm = [On('trk1', 13000, True)] if inner else [On('beside', 14000, True), On('beside', 12000, True)]
        nbm = [On('trk0', 13000)] if inner else [On('ours', 12000), On('ours', 14000)]
    except StopIteration: return None
    return ([W(EV[0], EV[1], 180, 'R', 9.0)] + [On('beside', s_, True) for s_ in (26700, 24000, 21000, 20430, 18500, 17250, 16000)] + sbm +
            [W(41.8820, -87.63388, 180, 'R'), W(41.87688, -87.6320, 90, 'R')] + [On('ours', s_) for s_ in (9265, 10035)] + nbm + [On('ours', s_) for s_ in (16000, 17600, 19000, 21000, 24000, 26700)] +
            [W(EV[0], EV[1], 0, 'R', 9.0)])
# On the Evanston line itself (LINE=evanston, tools/build_line.py) both run from Linden Avenue, its terminal, as from 31 July
# 1949: "Linden-Howard during non-rush hours, Linden-Loop during rush" (chicago-l.org, Evanston route). Each starts at the
# north end of the southbound track at Linden, already standing at the platform, and ends at the north end of the
# northbound one, its last stop Linden. The express calls at every station from Linden to Howard (ASSUMED: the page does
# not list its stops; it was an express south of Howard).
_EV_LINE = LINE == 'evanston'
if _EV_LINE:
    _stops_ev = dict((n_, float(s_)) for n_, s_ in meta['stops'] if n_ not in meta.get('stop_kinds', {}))      # (the 'L' stations: not the North Shore's own beyond Linden)
    _S_END = min((len(line) - 3) * STEP, meta.get('cta_end', 1e18))                                              # Linden's bumpers: the line goes on north as the North Shore's
    _ev_out = [On('beside', _S_END, True)] + [On('beside', s_, True) for s_ in (32400, 31200, 30000, 28800, 27600)]
    _ev_in = [On('ours', s_) for s_ in (27600, 28800, 30000, 31200, 32400)] + [On('ours', _S_END)]
    _exp_stops = _exp_stops + list(_stops_ev)
    def _express(inner, _x=_express):
        r_ = _x(inner)
        return None if r_ is None else _ev_out + r_[1:-1] + _ev_in
_ex = _express(True)
if _ex is None or not _routable(_ex): _ex = _express(False); print('Evanston Express: no way over to the inner pair between Chicago Avenue and Armitage as the switches are drawn: on the outer tracks')
else: print('Evanston Express: on the inner pair between Chicago Avenue and Armitage')
SERVICES.append(('Evanston Express', 6, _ex, {'only': _exp_stops, 'when': 1}))
def _way(a_, b_):          # how far it is from one place to another over the tracks (None: no way)
    return shortest(a_, b_)[1].get(b_)
_turns = []
for _c in ('trk1', 'trk0', 'beside', 'ours'):          # the shuttle turns on the first of Howard's tracks it can reach and leave again
    try:
        _h = On(_c, 26880, True)
        if _EV_LINE:
            # ... directly: with every yard and junction of the world in the one list of tracks there is a way to any of
            # Howard's tracks from any other, round by Wilson or the Loop; the track it turns on is one it comes to and
            # leaves within a kilometre of the junction.
            _d0, _d1 = _way(_ev_out[-1][1:], (_h[1], _h[2])), _way((_h[1], -_h[2]), _ev_in[0][1:])
            if _d0 is not None and _d1 is not None and _d0 + _d1 < 2 * (27600 - 26880) + 1000:
                SERVICES.append(('Evanston shuttle', 2, _ev_out + [_h, 'turnhere'] + _ev_in, {'when': 2})); print('Evanston shuttle: Linden to Howard, turning there on %s (%.0f m in from the Evanston line, %.0f m out)' % (_c, _d0, _d1)); break
            _turns.append((_c, _d0, _d1))
            continue
        _a = place(enu(*EV), 180, 'R', 9.0); _b = place(enu(*EV), 0, 'R', 9.0)
        if shortest(_a, (_h[1], _h[2]))[0] and shortest((_h[1], -_h[2]), _b)[0]:
            SERVICES.append(('Evanston shuttle', 2, [W(EV[0], EV[1], 180, 'R', 9.0), _h, 'turnhere', W(EV[0], EV[1], 0, 'R', 9.0)], {'only': [], 'when': 2})); print('Evanston shuttle turns at Howard on', _c); break
    except StopIteration: pass
# The North-South route on the South Side (docs/CTA_ROUTES_1950.md): out of the subway by the 13th Street incline, onto the
# southbound track at 17th Street and south to the edge of the drawn line; and back up our northbound track, over the switch
# at 17th Street and down the incline. Each comes on and goes off out of sight: in the tunnel, or at the south end.
if os.path.exists(_ol) and json.load(open(_ol)).get('incline'):
    _i = json.load(open(_ol))['incline']; _hf = _i['far_heading']
    SERVICES.append(('North-South, South Side southbound', 8, [W(_i['south_far'][0], _i['south_far'][1], _hf + 180, 'N', 2.5)] + [On('beside', s_, True) for s_ in (6400, 4500, 3000, 1200, 60)]))
    SERVICES.append(('North-South, South Side northbound', 8, [On('ours', s_) for s_ in (60, 1200, 3000, 4500, 6400)] + [W(_i['north_far'][0], _i['north_far'][1], _hf, 'N', 2.5)]))
# Wells Street Terminal (docs/OLD_L_1950.md): in rush hours some Metropolitan trains ran into the stub terminal instead of round
# the Loop. One at a time here, on the terminal's own south track (as drawn it has no switch to the others): in from the west
# edge of the drawn line to the bumping post, where it reverses, and out again the way it came.
if os.path.exists(_ol) and json.load(open(_ol)).get('metropolitan'):
    _c = json.load(open(_ol))['metropolitan']['centre']; _te = enu(_c[0], _c[2]); _best = None
    for _i, (_p, _tag) in enumerate(polys):
        if _tag != 'side' or len(_p) < 60: continue
        for _E, _W, _d in ((first[_i], first[_i + 1] - 1, -1), (first[_i + 1] - 1, first[_i], 1)):      # (the end at the bumpers, the far end, the way along it to the bumpers)
            _dd = float(np.linalg.norm(X[_E] - _te))
            if _dd < 4.0 and (_best is None or _dd < _best[0]): _best = (_dd, _E, _W, _d)
    if _best: SERVICES.append(('Wells Street Terminal', 6, [('node', _best[2] + 4 * _best[3], _best[3]), ('node', _best[1] - 12 * _best[3], _best[3]), 'turn', ('node', _best[2] + 4 * _best[3], -_best[3])], {'when': 1}))
    else: print('Wells Street Terminal: no stub track found at the terminal')
# The Ravenswood round the Inner Loop (docs/CTA_ROUTES_1950.md; docs/DATA.md): as its course above to Randolph and Wells,
# which it calls at on the Outer track; over the crossover at Washington Street to the Inner track; round the Inner Loop;
# and back to the Outer track (our own) by the crossover in Lake Street at LaSalle Street, then north as before. Last in
# the list, so that every other course keeps its number and the times its trains start. 'alt_of': no train starts on it.
_rav = next(s_ for s_ in SERVICES if s_[0] == 'Ravenswood'); _ri = next(i_ for i_, w_ in enumerate(_rav[2]) if not isinstance(w_[0], str) and w_[1] == 180)      # (the place in Wells Street)
_ASTN = dict((a_[0], np.array([a_[2], a_[3]])) for a_ in meta['alt_stations'])
SERVICES.append(('Ravenswood by the Inner Loop', _rav[1], list(_rav[2][:_ri]) + [(_ASTN['Randolph and Wells'], 180, 'R', 12.0), W(41.8820, -87.63388, 180, 'L'), W(41.87688, -87.6320, 90, 'L'),
                 On('beside', 9265), On('beside', 10035), On('ours', 10270)] + [w_ for w_ in _rav[2][_ri + 2:] if not (isinstance(w_[0], str) and w_[1] in (On('ours', 9265)[1], On('ours', 10035)[1]))], {'when': 3, 'alt_of': 'Ravenswood'}))
only = sys.argv[1] if len(sys.argv) > 1 else None

# ---- which of the route's own tracks a point of a course is on (for keeping clear of the player's train) ----
gen = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
am = re.search(r'static const float alt\[\] = \{(.*?)\};', gen, re.S)
ALT3 = np.array([float(x) for x in re.findall(r'-?[\d.]+', am.group(1))]).reshape(-1, 3) if am else np.zeros((0, 3))
ALT = ALT3[:, [0, 2]]; ALT_Y = ALT3[:, 1]
ALT_S0, ALT_S1 = meta['alt']
if len(ALT):       # a point every metre or so, so that nearness to the line is nearness to one of its points
    u_ = np.linspace(0, len(ALT) - 1, len(ALT) * 6); ALT = np.column_stack([np.interp(u_, np.arange(len(ALT)), ALT[:, 0]), np.interp(u_, np.arange(len(ALT)), ALT[:, 1])])
rtree = cKDTree(line); atree = cKDTree(ALT) if len(ALT) else None
def on_route(p, y=None):
    """(s, column): 0 our track, 1 the track beside it (the southbound, or the Loop's other track), 2 and 3 the middle pair, 4 the southbound line round the Loop; -1 none."""
    out_s = np.full(len(p), -1.0); out_c = np.full(len(p), -1, int)
    d, k = rtree.query(p)
    rel = p - line[k]; lat = (rel * right[k]).sum(1); s = k * STEP + (rel * tan[k]).sum(1)
    for c, col in ((0, None), (1, 3), (2, 0), (3, 1)):
        want = np.zeros(len(p)) if col is None else trk[k, col]
        hit = (np.abs(lat - want) < 0.7) & (d < 32) & (out_c < 0)      # (at Wilson the southbound track swings 25 m out from ours)
        if y is not None: hit &= np.abs(y - rail[np.minimum(k, len(rail) - 1)]) < 1.5      # (not a track that crosses over or under ours: the Evanston line's bridge, the subway incline)
        out_s[hit] = s[hit]; out_c[hit] = c
    if atree is not None:
        d2, j = atree.query(p); hit = (d2 < 1.2) & (out_c < 0)
        out_s[hit] = ALT_S0 + (ALT_S1 - ALT_S0) * j[hit] / (len(ALT) - 1); out_c[hit] = 4
    return out_s, out_c

STATIONS = [(n, float(s), line[int(s / STEP)]) for n, s in meta['l_stations'] if S_LO < s < S_HI] + [(a[0], float(a[1]), np.array([a[2], a[3]])) for a in meta['alt_stations']]
if LINE: STATIONS += [(n, float(s), line[int(s / STEP)]) for n, s in meta.get('stops', []) if n not in meta.get('stop_kinds', {})]       # the line's own stations beyond the main line's
# and the stations of the old lines (tools/old_l.py): a train calls where its course passes within 9 m of one
if os.path.exists(_ol): STATIONS += [(n_, -1e9, enu(la_, lo_)) for n_, la_, lo_ in json.load(open(_ol)).get('stations', [])]
PSTEP = 3.0
paths = []
for svc in SERVICES:
    name, cars, wps = svc[:3]; opts = svc[3] if len(svc) > 3 else {}
    if only and only != name: continue
    marks = [w for w in wps if w in ('turn', 'turnhere')]
    turns = [i - 1 - sum(1 for w in wps[:i] if w in ('turn', 'turnhere')) for i, w in enumerate(wps) if w in ('turn', 'turnhere')]      # after which place the train reverses
    wps = [w for w in wps if w not in ('turn', 'turnhere')]
    st = [(w[1], w[2]) if isinstance(w[0], str) else place(*w) for w in wps]
    if any(s is None for s in st): print('%s: no track at place %d' % (name, [i for i, s in enumerate(st) if s is None][0])); continue
    nodes = [st[0]]; ok = True; turn_at = None
    for i in range(len(st) - 1):
        a_ = st[i]
        if i in turns:
            # to the very end of the pocket track, then back the other way
            n_, d_ = a_
            while marks[turns.index(i)] == 'turn' and first[PID[n_]] <= n_ + d_ < first[PID[n_] + 1]: n_ += d_; nodes.append((n_, d_))
            turn_at = len(nodes) - 1; a_ = (n_, -d_)
        leg, dist = shortest(a_, st[i + 1])
        if leg is None:
            far = max(dist.items(), key=lambda kv: kv[1])
            print('%s: no way from place %d to place %d (%d states reached, furthest %.0f m at %s)' % (name, i, i + 1, len(dist), far[1], np.round(X[far[0][0]], 0))); ok = False; break
        nodes += leg[1:]
    if not ok: continue
    idx = np.array([n for n, _ in nodes]); pts = np.column_stack([X[idx], Y[idx]])
    turn = float(np.linalg.norm(np.diff(pts[:turn_at + 1, :2], axis=0), axis=1).sum()) if turn_at else 0.0
    hops = int((np.diff(PID[idx]) != 0).sum())
    # evenly spaced, the small sidesteps at joins smoothed out
    seg = np.linalg.norm(np.diff(pts[:, :2], axis=0), axis=1); keep = np.concatenate([[True], seg > 0.05]); pts = pts[keep]
    d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts[:, :2], axis=0), axis=1))])
    dd = np.arange(0, d[-1], PSTEP)
    P = np.column_stack([np.interp(dd, d, pts[:, 0]), np.interp(dd, d, pts[:, 1]), np.interp(dd, d, pts[:, 2])])
    ker = np.array([1, 2, 3, 2, 1], float); ker /= ker.sum()
    for c in range(3):
        q = np.concatenate([np.full(2, P[0, c]), P[:, c], np.full(2, P[-1, c])]); P[:, c] = np.convolve(q, ker, 'valid')
    rs, rc = on_route(P[:, :2], P[:, 2])
    m4 = rc == 4          # on our southbound line round the Loop: at its own height
    if m4.any(): P[m4, 2] = np.interp((rs[m4] - ALT_S0) / (ALT_S1 - ALT_S0) * (len(ALT_Y) - 1), np.arange(len(ALT_Y)), ALT_Y)      # (the line's own heights as the route gives them: no longer one even grade from end to end)
    dP = np.diff(P[:, :2], axis=0); kink = np.degrees(np.abs(np.diff(np.unwrap(np.arctan2(dP[:, 1], dP[:, 0])))))
    # where it calls: the stations it passes within 9 m of the track they stand on
    ptree = cKDTree(P[:, :2]); stops = []
    for sn, ss, sp in STATIONS:
        # (a station on the main line is 12 m across its four tracks: there, go by the distance along the line)
        near = sorted(set(ptree.query_ball_point(sp, 9.0)) | set(np.nonzero((rc >= 0) & (rc < 4) & (np.abs(rs - ss) < 4.0) & (np.linalg.norm(P[:, :2] - sp, axis=1) < 30))[0].tolist()))
        groups = []
        for j in near:
            if groups and j - groups[-1][-1] < 40: groups[-1].append(j)
            else: groups.append([j])
        for g in groups:
            j = min(g, key=lambda j: np.linalg.norm(P[j, :2] - sp)); stops.append((j * PSTEP, sn))
    stops.sort()
    if 'only' in opts: stops = [st_ for st_ in stops if st_[1] in opts['only']]
    if turn: stops = [st_ for st_ in stops if abs(st_[0] - turn) > 80]              # (where it reverses it stands anyway)
    print('%s: %.0f m over %d tracks, sharpest turn %.1f deg in %.0f m, on our track for %.0f m, calls at %d: %s' % (
        name, dd[-1], hops + 1, kink.max() if len(kink) else 0, PSTEP, (rc == 0).sum() * PSTEP, len(stops), ', '.join(n for _, n in stops)))
    # how fast: by the curve (1.1 m/s2 sideways: 12 mph round the Loop's corners), and slowing for the curves ahead
    hd = np.unwrap(np.arctan2(dP[:, 1], dP[:, 0])); hs = np.convolve(np.concatenate([np.full(2, hd[0]), hd, np.full(2, hd[-1])]), np.ones(5) / 5, 'valid')
    kap = np.abs(np.gradient(hs)) / PSTEP; kap = np.concatenate([kap, kap[-1:]])
    vcap = np.clip(np.sqrt(1.1 / np.maximum(kap, 1e-6)), 4.5, 17.0)
    for j in range(len(vcap) - 2, -1, -1): vcap[j] = min(vcap[j], math.sqrt(vcap[j + 1] ** 2 + 2 * 0.85 * PSTEP))
    # a circuit comes back to where it began
    back = np.linalg.norm(P[len(P) // 2:, :2] - P[0, :2], axis=1); loop = float((len(P) // 2 + int(back.argmin())) * PSTEP) if back.min() < 1.5 else 0.0
    if loop: print('   a circuit of %.0f m' % loop)
    if turn: print('   reverses %.0f m along' % turn)
    if LINE: rc = np.where((rc >= 0) & (rc < 4) & (rs > meta['s0'] + meta.get('keep', 0.0) + 0.01), rc + 5, rc)      # on the Evanston line's own track beyond the junction
    paths.append((name, cars, P, rs, rc, stops, vcap, loop, turn, int(opts.get('when', 0)), opts.get('alt_of')))

# ---- a course that parts from another at a facing switch and comes back to it: where, and its crossovers ----
# The two are point for point the same up to the switch (the same places, the same way through the tracks, measured out
# from the same start). A train on either is turned onto the other before it (src/cta.cpp: the fork); and it does not
# start over a crossover of its course (from the points it leaves by to where it stands on the next track) unless it
# can run clear of it, nor stop on one.
FORK = {}          # course -> (the other course, the fork along it, its crossovers: from, to, from, to)
for i, pa in enumerate(paths):
    if pa[10] is None: continue
    j = next((j_ for j_, pb in enumerate(paths) if pb[0] == pa[10]), None)
    if j is None: print('%s: no course %s to part from' % (pa[0], pa[10])); continue
    A, Bq = paths[j][2], pa[2]; n_ = min(len(A), len(Bq)); same = np.linalg.norm(Bq[:n_, :2] - A[:n_, :2], axis=1) < 0.05
    k0 = int(np.argmin(same)); assert k0 > 100 and not same[k0] and same[:k0].all(), 'the two courses are not the same up to a switch'
    _m = cKDTree(A[:, :2]).query(Bq[:, :2])[1]; off = np.full(len(Bq), 1e9)          # how far it is from the other course's line
    for _d in (-1, 0):
        _a = np.clip(_m + _d, 0, len(A) - 2); _p, _q = A[_a, :2], A[_a + 1, :2]; _e = _q - _p; _l = np.maximum((_e * _e).sum(1), 1e-9)
        _u = np.clip(((Bq[:, :2] - _p) * _e).sum(1) / _l, 0, 1); off = np.minimum(off, np.linalg.norm(Bq[:, :2] - (_p + _e * _u[:, None]), axis=1))
    k1 = k0 + int(np.argmax(off[k0:k0 + 60] > off[k0 + 30:k0 + 60].min() - 0.03))          # on the next track
    kr = next(k_ for k_ in range(k1 + 200, len(Bq) - 60) if off[k_:k_ + 60].max() < 0.05)   # back on the other course's track
    k2 = max(k_ for k_ in range(kr - 60, kr) if off[k_] > off[kr - 40:kr].max() - 0.03)     # the points it leaves by
    assert 20 < (k1 - k0) * PSTEP < 60 and 20 < (kr - k2) * PSTEP < 60, 'crossovers of %.0f and %.0f m' % ((k1 - k0) * PSTEP, (kr - k2) * PSTEP)
    xo = [(k0 - 1) * PSTEP, k1 * PSTEP, k2 * PSTEP, kr * PSTEP]
    # over its crossovers no faster than the Loop's own 15 mph (the curves alone would allow 22), slowing for them as for any curve
    vc = pa[6]; vc[k0 - 1:k1 + 1] = np.minimum(vc[k0 - 1:k1 + 1], 6.7); vc[k2:kr + 1] = np.minimum(vc[k2:kr + 1], 6.7)
    for k_ in range(len(vc) - 2, -1, -1): vc[k_] = min(vc[k_], math.sqrt(vc[k_ + 1] ** 2 + 2 * 0.85 * PSTEP))
    FORK[i] = (j, xo[0], xo); FORK[j] = (i, xo[0], [0, 0, 0, 0])
    sa, sb_ = [n for _, n in paths[j][5]], [n for _, n in pa[5]]
    nx = lambda st_, d_: next((n for dd_, n in st_ if dd_ > d_), '(none)')
    print('%s: parts from the %s course %.0f m along; on the next track from %.0f m, leaves it at %.0f m and is back on the other course\'s track from %.0f m (%.1f m shorter there); calls %s; the first after each crossover: %s (%.0f m beyond it), %s (%.0f m)' % (
        pa[0], paths[j][0], xo[0], xo[1], xo[2], xo[3], (len(A) - len(Bq)) * PSTEP, 'at the same stations' if sa == sb_ else 'NOT at the same stations: %s' % sorted(set(sa) ^ set(sb_)),
        nx(pa[5], xo[1]), min(dd_ for dd_, n in pa[5] if dd_ > xo[1]) - xo[1], nx(pa[5], xo[3]), min(dd_ for dd_, n in pa[5] if dd_ > xo[3]) - xo[3]))

if not only:
    with open(os.path.join(ROOT, 'src/gen/cta_paths.cpp'), 'w') as f:
        f.write('// Generated by tools/build_cta_paths.py: do not edit.\n#include "../cta.h"\n')
        for i, (name, cars, P, rs, rc, stops, vcap, loop, turn, when, _alt) in enumerate(paths):
            f.write('static const CtaPathPt pts%d[] = {\n' % i + ''.join('  {%.2ff, %.2ff, %.2ff, %.1ff, %.1ff, %d},\n' % (P[j, 0], P[j, 2], P[j, 1], rs[j], vcap[j], rc[j]) for j in range(len(P))) + '};\n')
            f.write('static const float stops%d[] = {%s};\n' % (i, ', '.join('%.1ff' % d for d, _ in stops) or '0'))
        _fk = lambda i_: FORK.get(i_, (-1, 0.0, [0, 0, 0, 0]))
        f.write('extern const CtaPath CTA_PATHS_MAIN[] = {\n' + ''.join('  {"%s", pts%d, %d, %.1ff, stops%d, %d, %d, %.1ff, %.1ff, %d, %d, %.1ff, {%s}},\n' % (name, i, len(P), PSTEP, i, len(stops), cars, loop, turn, when, _fk(i)[0], _fk(i)[1], ', '.join('%.1ff' % v_ for v_ in _fk(i)[2]))
                                                                             for i, (name, cars, P, rs, rc, stops, vcap, loop, turn, when, _alt) in enumerate(paths)) + '};\n')
        f.write('extern const int CTA_NPATHS_MAIN = %d;\n' % len(paths))
    np.save(os.path.join(LDIR, 'cta_paths.npy'), np.array([np.column_stack([p[2], p[3], p[4]]) for p in paths], dtype=object), allow_pickle=True)
