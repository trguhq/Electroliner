"""Districts gone over building by building on the air photographs: what stood there about 1950 and the map has not, and what the map has and was not there. One file each,
all in the one form (it is told in the note of each):

  data/l_buildings_1950.json   the large buildings beside the 'L'
  data/valley_1951.json        the Menomonee valley under the Sixth Street viaduct, Milwaukee: its buildings, streets, canals and tracks
  data/south_milwaukee_1951.json   the industry south of it, from 86 to 92.6 mi
  data/howard_skokie_1950.json     the country from Howard Street past the treatment works to Skokie
  data/north_branch_1950.json      the works along the North Branch of the Chicago River, which the 'L' looks out over from its two bends at North Avenue and Halsted Street
  data/ravenswood_city_1950.json   the city along the CTA's Ravenswood 'L', from Clark junction to Kimball Avenue (tools/view_ground.py)
  data/near_north_1950.json        the ground about those bends, between Halsted, Division and Orleans Streets, that was cleared for housing projects after 1950: its streets, Ogden Avenue as wide as it was, and its large buildings
  data/chicago_river_1950.json     the Chicago River downtown, between dock walls, from the lake to North Avenue and to 18th Street

load(root) gives them as one record, a list to a key, each entry with the file it is from ('file') and where that is ('where': "beside the 'L'"). Read by tools/build_scene.py
(buildings, streets, waters), tools/build_branches.py (tracks) and tools/ways_not_in_1950.py (streets of which only a part was there).
"""
import json, os
FILES = ['l_buildings_1950.json', 'valley_1951.json', 'south_milwaukee_1951.json', 'howard_skokie_1950.json', 'north_branch_1950.json', 'near_north_1950.json', 'ravenswood_city_1950.json', 'chicago_river_1950.json']
# (buildings_out: numbers of buildings of another of the files that a closer look put right in this one; redrawn: a building the scene has from elsewhere, by its way on the map or its line in
# data/works_1951.json or data/houses_1951.json, whose storeys or kind were wrong; found_out: a building of data/found_1950.json whose place one of these takes, by its middle; stand_ins_out: places where a stand-in was put and nothing stood; camps: trailer camps, whose small outlines
# of today are drawn as trailers; glass: florists' glasshouses, as records of data/found_1950.json; rails: railroads whose ground alone is drawn, far from the line, by its middle line and width;
# paved: yards of cinders and paving, drawn as such; stood: buildings of today's map that a record gives no year of 1950 or before and that were there: way, year, and height_m where today's is not theirs)
KEYS = ('buildings', 'buildings_out', 'replaced', 'later', 'seen', 'lots', 'works_out', 'redrawn', 'found_out', 'stand_ins_out', 'camps', 'glass', 'stood', 'streets_out', 'streets_part', 'streets', 'bridged', 'water', 'rails', 'paved', 'tracks_out', 'tracks_part', 'tracks')
def load(root):
    out = {k: [] for k in KEYS}
    for f in FILES:
        p = os.path.join(root, 'data', f)
        if not os.path.exists(p): continue
        d = json.load(open(p, encoding='utf-8')); w = d.get('where', "beside the 'L'")
        for k in KEYS: out[k] += [dict(e, file='data/' + f, where=w) for e in d.get(k, [])]
    gone = {e['no'] for e in out['buildings_out']}; out['buildings'] = [b for b in out['buildings'] if b['no'] not in gone]; return out
def docks(root):
    """the waters that stood between dock walls (the files that say `docks`): a list to each place, each water by its outline, points of lat and lon. Their boxes are in src/world.cpp (DOCKS)"""
    out = []
    for f in FILES:
        d = json.load(open(os.path.join(root, 'data', f), encoding='utf-8'))
        if d.get('docks'): out.append([w['poly'] for w in d['water']])
    return out
def cut_at_docks(p, waters):
    """an outline of the map's, points of the world, where its water runs on into one of those between dock walls (waters: their outlines): cut off along the side by which that one goes on into it. Without that, the two lay over each other past the
    North Avenue bridge, and the open one's bank showed in strips on the other's wall (2 January 2027)"""
    import numpy as np
    def far(P, q):
        a, e = P, np.roll(P, -1, 0) - P; u = np.clip(((q - a) * e).sum(1) / np.maximum((e * e).sum(1), 1e-9), 0, 1); return np.hypot(*(a + e * u[:, None] - q).T).min()
    def holds(P, q):
        a, b = P, np.roll(P, -1, 0); k = (a[:, 1] > q[1]) != (b[:, 1] > q[1]); return bool((k & (q[0] < a[:, 0] + (q[1] - a[:, 1]) * (b[:, 0] - a[:, 0]) / np.where(k, b[:, 1] - a[:, 1], 1))).sum() % 2)
    for Q in waters:
        if (Q.max(0) < p.min(0)).any() or (Q.min(0) > p.max(0)).any(): continue
        for a, b in zip(Q, np.roll(Q, -1, 0)):
            m = (a + b) / 2
            if not holds(p, m) or far(p, m) < 5: continue
            n = np.array([b[1] - a[1], a[0] - b[0]]) / max(np.hypot(*(b - a)), 1e-9); n = -n if holds(Q, m + n) else n; s = (p - a) @ n; out = []      # (n: out of the water between the docks)
            for i in range(len(p)):
                j = (i + 1) % len(p)
                if s[i] >= -0.05: out.append(p[i])
                if (s[i] < -0.05) != (s[j] < -0.05): out.append(p[i] + (p[j] - p[i]) * (s[i] / (s[i] - s[j])))
            gone = p[s < -0.05]
            if len(out) > 2 and len(gone) and all(holds(Q, q) or far(Q, q) < 2 for q in gone): p = np.array(out); p = p[np.hypot(*(p - np.roll(p, 1, 0)).T) > 0.2]; break
    return p


def tracks_in_1950(root):
    """what the districts change of the map's railway tracks, for tools/build_branches.py: a function that gives a way of the map as it was (None: not there), and the tracks of the
    time as ways like the map's own (ids from -9600001; service=yard for a yard's; one that carries on a way of the map starts at that way's own point)"""
    d = load(root); out = {e['way'] for e in d['tracks_out']}; part = {e['way']: e for e in d['tracks_part']}
    def then(e):
        p = part.get(e['id'])
        if e['id'] in out: return None
        if not p or len(e['geometry']) != p['of']: return e
        a, b = p['keep']; return dict(e, geometry=e['geometry'][a:b + 1] + [{'lat': q[0], 'lon': q[1]} for q in p.get('then', [])])
    return then, [{'type': 'way', 'id': -9600001 - i, 'tags': dict({'railway': 'rail', 'name': e['name']}, **({} if e['kind'] == 'main' else {'service': 'yard'})), 'geometry': [{'lat': a, 'lon': b} for a, b in e['pts']]} for i, e in enumerate(d['tracks'])]
def levels(root, proj):
    """the tracks that have a level of their own (`rail`): name, points every metre in the world's metres, the height of the rails at each, the metres along it. Before the first height
    given and after the last the track is the map's own way going on, whose level stands"""
    import numpy as np
    for e in load(root)['tracks']:
        if not e.get('rail'): continue
        p = np.array([proj(*q) for q in e['pts']]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]); t = np.arange(0, s[-1] + 0.5, 1.0); t = np.append(t[t < s[-1]], s[-1]); r = np.array(e['rail'], float)
        yield e['name'], np.stack([np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])], axis=1), np.interp(t, r[:, 0], r[:, 1]), t, float(r[0, 0])
def _inside(q, la, lo):
    c = False
    for (a, b), (a2, b2) in zip(q, q[1:] + q[:1]):
        if (a > la) != (a2 > la) and lo < b + (la - a) * (b2 - b) / (a2 - a): c = not c
    return c
def dry(ways, water):
    """The map's rivers and canals (ways with a waterway, each a middle line that stands for a strip of water 28 m wide) where the outlines of a district's
    water take their place: each line is left with what of it lies outside the ground those outlines cover, and one wholly in it is gone. ways: the map's, by id
    (geometry as points with lat and lon); changed in place. Returns what was done, as (way, name, points left)."""
    done = []
    for f in sorted({w['file'] for w in water}):
        ps = [w['poly'] for w in water if w['file'] == f]; la = [p[0] for q in ps for p in q]; lo = [p[1] for q in ps for p in q]; box = (min(la), max(la), min(lo), max(lo))
        for i, e in list(ways.items()):
            t = e.get('tags', {}); g = e.get('geometry')
            if t.get('waterway') not in ('river', 'canal') or not g or not any(box[0] <= p['lat'] <= box[1] and box[2] <= p['lon'] <= box[3] for p in g): continue
            pts = [(g[0]['lat'], g[0]['lon'])]                             # (a point every 5 m or so, to find where it comes in)
            for a, b in zip(g[:-1], g[1:]):
                n = max(1, int((((b['lat'] - a['lat']) * 111320) ** 2 + ((b['lon'] - a['lon']) * 81400) ** 2) ** 0.5 / 5)); pts += [(a['lat'] + (b['lat'] - a['lat']) * k / n, a['lon'] + (b['lon'] - a['lon']) * k / n) for k in range(1, n + 1)]
            wet = [any(_inside(q, *p) for q in ps) for p in pts]
            if not any(wet): continue
            k0, k1 = wet.index(True), len(wet) - 1 - wet[::-1].index(True); runs = [r for r in (pts[:k0 + 1], pts[k1:]) if len(r) > 12]      # (what lies between its first and last point in the water is theirs; an end under 60 m goes too)
            del ways[i]
            for k, r in enumerate(runs):
                r = r[:1] + r[1:-1][::6] + r[-1:]; ways[i if k == 0 else -abs(i) - 8 * 10 ** 11] = dict(e, id=i if k == 0 else -abs(i) - 8 * 10 ** 11, geometry=[{'lat': a, 'lon': b} for a, b in r])
            done.append((i, t.get('name', ''), [len(r) for r in runs]))
    return done
