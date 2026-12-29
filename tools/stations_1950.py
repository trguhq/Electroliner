#!/usr/bin/env python3
"""The stations north of Howard Street as the period air photographs have them: data/stations_1950.json made into the
rows of the scene's station list (src/scene.h, struct SceneStation), by one rule for all of them.

tools/build_scene.py places every station that has a record here from the record, and every other by its kind's rule as
before. The tools that read the stations the scene builder wrote (tools/field_fences.py, tools/freight_tracks.py,
tools/roadbed_measure.py, tools/cera_tracks.py, tools/build_timetable.py) take the platforms' stretches from here too,
so that none of them still takes a platform to be "103 m ending 8 m beyond the mark".

A record holds places as latitude and longitude, never as a distance along the line: the line is moved sideways onto the
photographed roadbed from time to time, and a place along it would go stale. Each end of a platform is the point on the
edge of the photographed platform; it is brought onto the line as it is when the scene is built (the foot of the
perpendicular). A house keeps its place along the line and its distance from the track, so that it cannot come to stand
on a track that the model has a few metres from where the photograph has it.

The rule (place(), below):
 - each platform lies from where to where the photograph has it, on its own side of the tracks, and keeps its length;
 - a platform that would reach into a street as the scene draws it, or onto a railway bridge, is moved along whole,
   away from it, on the side of it where the photograph has it (the scene's streets are today's, some metres from the
   road of 1938 to 1951 and wider): to STREET_CLEAR from the roadway's edge, BRIDGE_CLEAR from the span. One that has
   no room between two of them is cut short. A shelter or a canopy moves with the platform it stands on;
 - a house or a lot stays where it is, but for a railway bridge or a street it would stand on;
 - a station whose house is on the photograph and whose lot is not gets the stand-in lot of cars every wayside station
   has (ASSUMED): LOT beside the house, behind the platform, on the house's side away from the nearest street or bridge
   (where the photographs do show a lot it lies so: south of the house at Glenayre and Woodridge);
 - the front of a northbound train stands as near the usual place for the station's kind (MARK, short of the platform's
   north end) as leaves TRAIN of platform behind it, and no nearer the end than 2 m; a southbound one 40 m short of
   that, as at every station, where the west platform then has TRAIN of platform behind its front, else as near its
   south end as the same rule gives. A closed station (kind 1) has no such place: s is 14 m short of its platforms.

python3 tools/stations_1950.py            what the records come to on the line as last built (build/route_line.npy and
                                          the streets of build/scene_map.json): a check, it writes nothing
python3 tools/stations_1950.py --rows     the same as rows of the generated table
"""
import os, re, sys, json, math
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = 'data/stations_1950.json'
TRACK_SPACING = 3.96                     # src/world.h
# each kind's platforms where there is no record, as src/world.cpp (plats_init) lays them about the station's place:
# from, to along the line, the edge by the track and the back edge (metres from the middle of the platform's own track)
KIND_PLAT = {1: (14.0, 90.0, 1.65, 4.4), 2: (-115.0, 5.0, 1.9, 5.5), 3: (-95.0, 8.0, 1.9, 5.0), 7: (-95.0, 8.0, 1.9, 5.0), 8: (-70.0, 6.0, 1.9, 4.6)}
MARK = {2: 5.0, 3: 8.0, 7: 8.0, 8: 6.0}  # how far short of the platform's north end the front of a northbound train stands, by kind
MID = {2: -55.0, 3: -43.0, 7: -43.0, 8: -32.0}      # where the middle of one of the timetable's trains stands, from the station's place (tools/build_timetable.py)
TRAIN = 50.0                             # the platform a train wants behind its front
STREET_CLEAR, BRIDGE_CLEAR, HOUSE_CLEAR = 4.0, 9.0, 2.0
STAGGERED, TWO_ROOFS, LOT_SEEN = 1, 2, 4  # src/scene.h: STATION_STAGGERED, STATION_TWO_ROOFS, STATION_LOT_SEEN
LOT = (30.0, 18.0)                       # the stand-in lot of cars beside a recorded house: along the line, and deep
SIDE = {'east': 1, 'west': -1}

def load(root=ROOT):
    """the records, by the station's name in the scene"""
    d = json.load(open(os.path.join(root, DATA)))
    return {r['name']: r for r in d['stations']}

def projector(line, step, proj):
    """(lat, lon) -> metres along the line as it is: the foot of the perpendicular on its nearest piece"""
    from scipy.spatial import cKDTree
    tree = cKDTree(line)
    def s_of(latlon):
        q = np.array(proj(latlon[0], latlon[1]), float); k0 = int(tree.query(q)[1]); best = None
        for k in range(max(k0 - 3, 0), min(k0 + 4, len(line) - 1)):
            a, b = line[k], line[k + 1]; e = b - a; u = float(np.clip(np.dot(q - a, e) / np.dot(e, e), 0, 1)); dd = float(np.linalg.norm(q - (a + e * u)))
            if best is None or dd < best[0]: best = (dd, (k + u) * step)
        return best[1]
    return s_of

def roadways(streets, line, step, reach=6.0):
    """the stretches of the line that a street lies on, as the scene draws it: streets is a list of (width, points) of
    centre lines on the level. A stretch is from the first to the last place along the line where the roadway (its two
    edges and its middle) comes within `reach` outside either of the two tracks: where a platform would stand in it."""
    from scipy.spatial import cKDTree
    tree = cKDTree(line); out = []
    for width, p in streets:
        p = np.asarray(p, float)
        if len(p) < 2: continue
        d = tree.query(p)[0]
        if d.min() > 150: continue
        seg = np.diff(p, axis=0); ln = np.linalg.norm(seg, axis=1); keep = ln > 1e-6
        pts = []
        for a, e, l in zip(p[:-1][keep], seg[keep], ln[keep]):
            n = np.array([-e[1], e[0]]) / l; t = np.linspace(0, 1, max(2, int(l) + 1))[:, None]
            c = a + e * t
            pts += [c, c + n * width / 2, c - n * width / 2]
        if not pts: continue
        pts = np.vstack(pts); dd, kk = tree.query(pts); pts = pts[dd < 40]; kk = kk[dd < 40]
        if not len(pts): continue
        k0 = np.clip(kk, 1, len(line) - 2); t = line[k0 + 1] - line[k0 - 1]; t /= np.linalg.norm(t, axis=1)[:, None]
        rel = pts - line[k0]; s = k0 * step + (rel * t).sum(1); lat = rel[:, 0] * -t[:, 1] + rel[:, 1] * t[:, 0]
        m = (lat > -TRACK_SPACING - reach) & (lat < reach)
        if not m.any() or s[m].max() - s[m].min() > 70: continue          # (laid along the roadbed, not across it)
        out.append((float(s[m].min()), float(s[m].max())))
    out.sort(); merged = []
    for a, b in out:
        if merged and a <= merged[-1][1] + 1.0: merged[-1] = (merged[-1][0], max(merged[-1][1], b))
        else: merged.append((a, b))
    return merged

def _clear(a, b, keep, what, notes, name):
    """the stretch a..b moved along whole until it is clear of every stretch of `keep` (each with the room it wants),
    away from each on the side where it lies; cut short where it has no room"""
    a0, b0 = a, b
    for _ in range(4):
        hit = [(lo, hi) for lo, hi in keep if lo < b and hi > a]
        if not hit: break
        lo, hi = min(hit, key=lambda h: abs((h[0] + h[1]) / 2 - (a + b) / 2))
        d = lo - b if (a + b) / 2 < (lo + hi) / 2 else hi - a
        a += d; b += d
    hit = [(lo, hi) for lo, hi in keep if lo < b and hi > a]
    for lo, hi in hit:                                                   # no room between two: cut short
        if (a + b) / 2 < (lo + hi) / 2: b = min(b, lo)
        else: a = max(a, hi)
    if abs(a - a0) > 0.05 or abs(b - b0) > 0.05:
        notes.append('%s: %s %.0f-%.0f %s to %.0f-%.0f' % (name, what, a0, b0, 'moved %+.1f m' % (a - a0) if abs((b - a) - (b0 - a0)) < 0.05 else 'cut short', a, b))
    return a, b, a - a0

def place(rec, kind, s_of, streets=(), bridges=()):
    """a record on the line: the station's row as a dict (s, kind, name, south, east, west, house, shelter, canopy, lot,
    side, shelterSide, form; a stretch is (from, to, d, w) or None) and what was moved, as lines of text.
    streets: roadways() of the scene's streets; bridges: the railway bridges' spans (from, to)."""
    notes = []; name = rec['name']; kind = int(rec.get('kind', kind))
    keep = [(lo - STREET_CLEAR, hi + STREET_CLEAR) for lo, hi in streets] + [(lo - BRIDGE_CLEAR, hi + BRIDGE_CLEAR) for lo, hi in bridges]
    row = {'name': name, 'kind': kind, 'east': None, 'west': None, 'house': None, 'shelter': None, 'canopy': None, 'lot': None, 'side': 0, 'shelterSide': 0,
           'form': STAGGERED if rec.get('form') == 'staggered' else 0, 'record': True}
    moved = {}
    for p in rec['platforms']:
        a, b = sorted((s_of(p['a']), s_of(p['b'])))
        a, b, moved[p['side']] = _clear(a, b, keep, 'the %s platform' % p['side'], notes, name)
        row[p['side']] = (a, b, 0.0, 0.0)
    def span(key, on_platform):
        x = rec.get(key)
        if not x: return None, 0
        a, b = sorted((s_of(x['a']), s_of(x['b'])))
        if on_platform: a += moved.get(x['side'], 0.0); b += moved.get(x['side'], 0.0)
        else: a, b, _ = _clear(a, b, [(lo - HOUSE_CLEAR, hi + HOUSE_CLEAR) for lo, hi in list(streets) + list(bridges)], 'the ' + key, notes, name)
        return (a, b, float(x.get('from_track', 0.0)), float(x.get('depth', 0.0))), SIDE[x['side']]
    row['house'], hs = span('house', False)
    row['shelter'], row['shelterSide'] = span('shelter', True)
    row['canopy'], cs = span('canopy', True)
    row['lot'], ls = span('lot', False)
    row['side'] = hs or cs or ls or SIDE.get(rec.get('house_side', ''), 0)
    if row['house'] and int(rec['house'].get('roofs', 1)) == 2: row['form'] |= TWO_ROOFS
    if row['lot'] and rec['lot'].get('sure') != 'ASSUMED': row['form'] |= LOT_SEEN
    if row['house'] and not row['lot'] and kind in (2, 3, 7):          # the stand-in lot
        h = row['house']; mid = (h[0] + h[1]) / 2; near = min(list(streets) + list(bridges), key=lambda o: abs((o[0] + o[1]) / 2 - mid), default=None)
        south = near is None or (near[0] + near[1]) / 2 > mid            # (the street north of the house: the lot south of it)
        a, b = (h[0] - 3.0 - LOT[0], h[0] - 3.0) if south else (h[1] + 3.0, h[1] + 3.0 + LOT[0])
        a, b, _ = _clear(a, b, [(lo - HOUSE_CLEAR, hi + HOUSE_CLEAR) for lo, hi in list(streets) + list(bridges)], 'the stand-in lot', notes, name)
        row['lot'] = (a, b, KIND_PLAT[kind][3] + 4.0, LOT[1])
    for key, sd in (('canopy', cs), ('lot', ls)):
        if sd and sd != row['side']: raise ValueError('%s: its %s is not on the side of its house' % (name, key))
    e, w = row['east'], row['west']
    if kind == 1 or kind not in MARK:                                    # closed: no train stands at it
        row['s'] = min(x[0] for x in (e, w) if x) - KIND_PLAT.get(kind, (14.0,))[0]; row['south'] = 0.0
    else:
        e = e or w; w = w or e
        margin = lambda l: min(MARK[kind], max(2.0, l - TRAIN))
        row['s'] = e[1] - margin(e[1] - e[0])
        row['south'] = max(w[0] + margin(w[1] - w[0]), min(row['s'] - 40.0, w[1] - TRAIN))
    return row, notes

def stops(row):
    """where the middle of one of the timetable's trains stands at a recorded station: northbound, southbound"""
    if row['kind'] not in MID: return None
    e = row['east'] or row['west']; w = row['west'] or row['east']; at = row['s'] + MID[row['kind']]
    mid = lambda p: min(max(at, p[0] + min(25.0, (p[1] - p[0]) / 2)), p[1] - min(25.0, (p[1] - p[0]) / 2))
    return [round(mid(e), 1), round(mid(w), 1)]

def extent(row):
    """the stretch of the line a station's platforms take up, both sides together: by its record, else by its kind (None: no platforms beside the track)"""
    p = [x for x in (row.get('east'), row.get('west')) if x]
    if p: return min(x[0] for x in p), max(x[1] for x in p)
    if row['kind'] in KIND_PLAT: return row['s'] + KIND_PLAT[row['kind']][0], row['s'] + KIND_PLAT[row['kind']][1]
    return None

def footprints(row):
    """the ground a recorded station takes up beside the track, as stretches (from, to along the line, from, to metres right
    of the northbound track): its platforms, house, shelter and lot. Nothing else of the scene stands there."""
    if not row.get('record'): return []
    out = []; k = KIND_PLAT.get(row['kind'], KIND_PLAT[7]); back = k[3]
    lat = lambda side, d0, d1: (d0, d1) if side > 0 else (-TRACK_SPACING - d1, -TRACK_SPACING - d0)
    for key, side in (('east', 1), ('west', -1)):
        if row[key]: out.append((row[key][0] - 2.0, row[key][1] + 2.0) + lat(side, 0.0, back + 1.5))
    for key, side, grow in (('house', row['side'], 1.5), ('lot', row['side'], 1.0)):
        x = row[key]
        if x and side: out.append((x[0] - grow, x[1] + grow) + lat(side, max(x[2], back) - 1.0, max(x[2], back) + x[3] + grow))
    if row['shelter'] and row['shelterSide']: out.append((row['shelter'][0] - 1.0, row['shelter'][1] + 1.0) + lat(row['shelterSide'], back, back + 3.5))
    if not row['house'] and row['kind'] in (3, 7):                       # the stand-in house and its lot, where src/sim.cpp (build_stations, recorded) sets them
        side = row['side'] or 1; p = row['east' if side > 0 else 'west'] or row['east'] or row['west']; hz = 6.0 if row['kind'] == 7 else 3.2
        at = min(max(row['s'] - 45.0, p[0] + hz + 2.0), max(p[0] + hz + 2.0, p[1] - hz - 2.0))
        out.append((at - hz - 1.5, at + hz + 1.5) + lat(side, 9.0 - 3.2 - 1.0, 9.0 + 3.2 + 1.5)); out.append((at - 21.0, at + 21.0) + lat(side, 16.0, 36.0))
    return out

def row_text(row):
    """a row of the generated table (src/scene.h, struct SceneStation)"""
    head = ' {%.1f, %d, "%s"' % (row['s'], row['kind'], row['name'])
    if not row.get('record'): return head + '},\n'
    sp = lambda x: '{%.1f, %.1f, %.1ff, %.1ff}' % x if x else '{}'
    return head + ', %.1f, %s, %d, %d, %d},\n' % (row['south'], ', '.join(sp(row[k]) for k in ('east', 'west', 'house', 'shelter', 'canopy', 'lot')), row['side'], row['shelterSide'], row['form'])

_ROW = re.compile(r'\{([-\d.]+), (\d+), "([^"]*)"(?:, ([-\d.]+), ((?:\{[^{}]*\}, ){6})(-?\d+), (-?\d+), (-?\d+))?\}')
def parse_rows(text):
    """the stations of a generated scene (the text of src/gen/scene_*.cpp), each as place() gives it"""
    i = text.index('static const SceneStation stations[] = {'); j = text.index('\n};', i); out = []
    for s, k, n, south, spans, side, ssd, form in _ROW.findall(text[i:j]):
        row = {'s': float(s), 'kind': int(k), 'name': n, 'record': bool(south), 'south': float(south or 0), 'side': int(side or 0), 'shelterSide': int(ssd or 0), 'form': int(form or 0)}
        sp = [tuple(float(v.rstrip('f')) for v in x.split(',')) if x.strip() else None for x in re.findall(r'\{([^{}]*)\}', spans)] if spans else [None] * 6
        row.update(zip(('east', 'west', 'house', 'shelter', 'canopy', 'lot'), sp)); out.append(row)
    return out

def scene_rows(root=ROOT, line=''):
    return parse_rows(open(os.path.join(root, 'src/gen/scene_%s.cpp' % (line or 'howard_dempster'))).read())

def main():
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy')); step = meta['step']
    k = meta['RN'] * math.cos(math.radians(meta['lat0']))
    proj = lambda la, lo: (math.radians(lo - meta['lon0']) * k, -math.radians(la - meta['lat0']) * meta['RM'])
    sm = json.load(open(os.path.join(ROOT, 'build/scene_map.json')))
    kinds = {n: (s, kk) for s, kk, n in sm['stations']}
    streets = roadways([(w, p) for kd, w, p in sm['roads'] if kd <= 3], line, step)
    bridges = [(a, b) for kd, a, b in meta['spans'] if kd == 'bridge' and b - a < 400]
    s_of = projector(line, step, proj)
    for name, rec in load().items():
        was = kinds.get(name)
        row, notes = place(rec, was[1] if was else rec.get('kind', 8), s_of, streets, bridges)
        if '--rows' in sys.argv: sys.stdout.write(row_text(row)); continue
        f = lambda x: '%.0f-%.0f' % x[:2] if x else '-'
        print('%-22s %s at %.0f (%.2f mi)%s: east %s, west %s, house %s, shelter %s, canopy %s, lot %s; southbound front at %.0f; the timetable\'s trains %s' % (
            name, 'kind %d' % row['kind'], row['s'], row['s'] / 1609.344, ', was at %.0f' % was[0] if was else ', NEW', f(row['east']), f(row['west']), f(row['house']), f(row['shelter']), f(row['canopy']), f(row['lot']), row['south'], stops(row)))
        for n in notes: print('    ' + n)

if __name__ == '__main__': main()
