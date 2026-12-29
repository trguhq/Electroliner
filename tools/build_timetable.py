#!/usr/bin/env python3
"""The public timetable of 5 June 1949 (data/timetable_1949.json, transcribed from the folder)
as a table the simulator's other trains run to: src/gen/timetable.cpp.

Each train becomes one or more runs over the line as built: its stops at stations that are
modelled, with where the middle of the train stands at each (from build/scene_map.json, written
by tools/build_scene.py) and the time. A Shore Line train is on this line twice (Roosevelt Road
to Howard Street, and again north of North Chicago Junction): two runs. A run needs two stops.
"""
import os, json
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# LINE=evanston: the same for a line that leaves the main line (tools/build_line.py), from its own scene map, into
# src/gen/timetable_<line>.cpp. Only the main line's stations up to where the line leaves it are places to stop at: beyond
# it the line is another railway's (the Evanston line's Dempster Street is not the Skokie Valley Route's).
LINE = os.environ.get('LINE', '')
LDIR = os.path.join(ROOT, 'build', 'line_' + LINE) if LINE else os.path.join(ROOT, 'build')
tt = json.load(open(os.path.join(ROOT, 'data/timetable_1949.json')))
sm = json.load(open(os.path.join(LDIR, 'scene_map.json')))
meta = json.load(open(os.path.join(LDIR, 'route_meta.json')))
LAST = meta['s0'] + meta.get('keep', 100.0) if LINE else 1e18
# where the middle of a train stands, by the kind of station (see src/sim.cpp for each kind's platforms)
MID = {2: -55.0, 3: -43.0, 4: 0.0, 5: 0.0, 6: 0.0, 7: -43.0, 8: -32.0, 9: -25.0, 10: -55.0}
place = {}
for s, k, name in sm['stations']:
    if k in MID and s < LAST: place.setdefault(name, s + MID[k])
# (29 December 2026) A station placed from its record (data/stations_1950.json) has its platforms where the period photographs
# have them, shorter than its kind's and at a staggered halt one each side of the street: the scene builder writes where the
# middle of a train stands at each, northbound and southbound ('stops' of the scene map; tools/stations_1950.py)
REC = {n: v for n, v in sm.get('stops', {}).items() if n in place} if not LINE else {}
def stand(name, d): return REC[name][0 if d > 0 else 1] if name in REC else place[name]
# The Shore Line's trains through Evanston and on north (a line with the North Shore's own line beyond its 'L': tools/build_line.py's
# 'cta_end'). The folder gives their times at Howard Street and North Chicago Junction only; their stops between are train 513's
# (the folder of 5 June 1949, p. 5: Howard 6.13, Church St. 6.18, Foster 6.19, Noyes 6.20, Central 6.21, Linden 6.24, Wilmette Ave.
# 6.29, Forest Ave. 6.30), the same minutes after Howard for every train northbound and before it southbound (ASSUMED); Church St.
# at the 'L''s Davis Street station. They run on to the end of the line as built (two minutes beyond Forest Avenue, ASSUMED).
SHORE = []
if LINE and meta.get('cta_end'):
    import numpy as np
    _L = (len(np.load(os.path.join(LDIR, 'route_line.npy'))) - 1) * 5.0
    SHORE = [('Davis Street', 5), ('Foster Street', 6), ('Noyes Street', 7), ('Central Street', 8), ('Linden Avenue', 11), ('Wilmette Avenue', 16), ('Forest Avenue', 17), ('(end of the line)', 19)]
    for s, k, name in sm['stations']:
        if k in MID and s >= LAST and any(name == n_ for n_, _ in SHORE): place.setdefault(name, s + MID[k])
    place['(end of the line)'] = _L - 3
def hhmm(t): t %= 86400; return '%02d:%02d' % (t // 3600, t // 60 % 60)
def shore_stops(tr):
    if not SHORE or tr.get('route') != 'shore': return tr['stops']
    out = []
    for st in tr['stops']:
        if st['station'] == 'Howard Street':
            t = int(st['time'][:2]) * 3600 + int(st['time'][3:]) * 60
            extra = [{'station': n_, 'time': hhmm(t + (m_ if tr['dir'] == 'N' else -m_) * 60)} for n_, m_ in SHORE if n_ in place]
            out += ([st] + extra) if tr['dir'] == 'N' else (extra[::-1] + [st])
        else: out.append(st)
    return out
KIND = {'limited': 0, 'express': 1, 'local': 2, 'electroliner': 3}
DAYS = {'daily': 0x7f, 'xsun': 0x7e, 'xsat_sun': 0x3e, 'sat': 0x40, 'sat_sun': 0x41, 'sun': 0x01}       # bit 0 Sunday ... bit 6 Saturday
SEASON = {'': 0, 'dst': 1, 'cst': 2}
def sec(hhmm): h, m = hhmm.split(':'); return int(h) * 3600 + int(m) * 60
stops, trains, missing = [], [], set()
for tr in tt['trains']:
    d = 1 if tr['dir'] == 'N' else -1
    seq = []; last = None
    for st in shore_stops(tr):
        if st['station'] not in place: missing.add(st['station']); continue
        t = sec(st['time'])
        while last is not None and t < last: t += 86400              # past midnight
        last = t; seq.append((stand(st['station'], d), t, st['station']))
    runs = [[]]
    for a in seq:
        if runs[-1]:
            b = runs[-1][-1]; ds = (a[0] - b[0]) * d; dt = a[1] - b[1]
            # not the next place along this line (a Shore Line train gone round by Evanston, or a pair out of order): a new run
            if ds <= 20 or (tr.get('route') == 'shore' and ds > 15000) or (dt > 0 and ds / dt > 45): runs.append([])
        runs[-1].append(a)
    for run in runs:
        if len(run) < 2: continue
        trains.append((tr['no'], KIND.get(tr.get('kind', 'limited'), 2), DAYS[tr['days']], SEASON[tr.get('season', '')], d, len(stops), len(run)))
        stops += [(s, t) for s, t, _ in run]
U = LINE.upper() or 'MAIN'
with open(os.path.join(ROOT, 'src/gen/timetable%s.cpp' % ('_' + LINE if LINE else '')), 'w') as f:
    f.write('// GENERATED by tools/build_timetable.py from data/timetable_1949.json - do not edit.\n#include "../nsl.h"\nextern const TtStop TT_STOPS_%s[] = {\n' % U)
    for i in range(0, len(stops), 8): f.write(' ' + ' '.join('{%.1ff, %d},' % st for st in stops[i:i + 8]) + '\n')
    f.write('};\nextern const TtTrain TT_TRAINS_%s[] = {\n' % U)
    for t in trains: f.write(' {%d, %d, %d, %d, %d, %d, %d},\n' % t)
    f.write('};\nextern const int TT_NTRAINS_%s = %d;\n' % (U, len(trains)))
print('%d trains in the folder, %d runs over the line built, %d stops; stations not modelled: %s' % (len(tt['trains']), len(trains), len(stops), sorted(missing)))
# how many are out at once, hour by hour (a weekday)
for h in range(5, 25, 3):
    c = sum(1 for no, k, days, se, d, first, n in trains if days & 2 and se != 2 and stops[first][1] - 100 <= h * 3600 <= stops[first + n - 1][1] + 45)
    print('  %02d:00  %d trains on the line' % (h % 24, c))
