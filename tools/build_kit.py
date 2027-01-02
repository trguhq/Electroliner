#!/usr/bin/env python3
"""Make src/gen/kit.cpp from the building files (data/kit/*.json; tools/kit_spec.py reads them, docs/KIT.md describes them): every
wall, band of storeys, bay, window, roof face and thing of every building of the kit, in the tables of src/kit.h.
Other tools import `files` and `record`: tools/landmarks.py makes a landmark's record of each file (its place, its tiers as boxes for
the scene's builder and the ground under it), and the order of the files is the kit's own numbering."""
import os, sys, glob, math, json
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit_spec as K, kit_elev as V
KINDS = {'windows': 0, 'shops': 1, 'blank': 2, 'louvre': 3, 'garage': 4, 'open': 5, 'columns': 6}
ORDERS = {'plain': 0, 'doric': 1, 'ionic': 2, 'corinthian': 3}
FORMS = {'flat': 0, 'round': 1, 'segment': 2, 'pointed': 3}
NONE = 255


def files(root=ROOT): return sorted(p for p in glob.glob(os.path.join(root, 'data/kit/*.json')))


def record(d):
    """a building file as a landmark's record (tools/landmarks.py): its place, its height, and a tier to every mass, its bounding box squared to the map"""
    s = K.Spec(d); t = math.radians(s.turn); tiers = []
    for m in s.masses:
        w = [s.world(*p) for p in m['pts']]; x0, x1, z0, z1 = min(p[0] for p in w), max(p[0] for p in w), min(p[1] for p in w), max(p[1] for p in w)
        # (squared to the map a turned block's box is wider than the block: a tenth of the way is taken back, enough for a street grid's degree or two)
        top = max(m['y1'], m['roof']['top'] if m['roof']['kind'] not in ('flat', 'none') else m['y1'])
        if abs(s.turn) < 8 and m['rect']:
            cx, cz = s.world((m['pts'][0][0] + m['pts'][2][0]) / 2, (m['pts'][0][1] + m['pts'][2][1]) / 2); ew, ns = m['pts'][2][0] - m['pts'][0][0], m['pts'][2][1] - m['pts'][0][1]
        else: cx, cz, ew, ns = (x0 + x1) / 2, (z0 + z1) / 2, x1 - x0, z1 - z0
        tiers.append({'from_m': round(m['y0'], 2), 'to_m': round(top, 2), 'ew_m': round(ew, 2), 'ns_m': round(ns, 2), 'offset_east_m': round(cx, 2), 'offset_south_m': round(cz, 2), 'shape': 'box', 'note': m['id']})
    tiers.sort(key=lambda q: q['from_m'])
    x = [s.world(*p) for m in s.masses for p in m['pts']]; big = max(s.masses, key=lambda m: m['area'] * (m['y1'] - m['y0']))
    # ("part_of": a part of another landmark, a church's parish house, which has no name board and no bells of its own; "station": one of the
    # line's, whose board is the station's; "bells": a tower with bells in it, how high they hang; "later": today's buildings beside it that were not there in
    # 1950, by their numbers on the map, which tools/build_scene.py leaves out; "track_clear_m": one that truly stood nearer than 3.6 m to a track's middle, how near)
    r = {k: d[k] for k in ('name', 'name_today', 'address', 'lat', 'lon', 'coord_basis', 'year', 'demolished', 'description', 'sources', 'part_of', 'station', 'bells', 'later', 'track_clear_m') if k in d}
    r['own_file'] = True
    r.update({'rank': int(d.get('rank', 1)), 'made_by': d.get('made_by', 'A'), 'height_m': d.get('height_m') or round(s.top(), 1), 'top_m': round(s.top(), 1), 'floors': d.get('storeys'), 'storeys': d.get('storeys'),
              'plan': {'ew_m': round(max(p[0] for p in x) - min(p[0] for p in x), 1), 'ns_m': round(max(p[1] for p in x) - min(p[1] for p in x), 1), 'shape': d['class'], 'note': 'data/kit/%s.json' % d['slug']},
              'colours': {'walls': [round(v, 3) for v in big['wall']]}, 'tiers': tiers,
              # (as large as it reaches either way from its origin, which is where it stands: src/sim.cpp asks for the ground over that much, and how near the eye is to it)
              'model': {'kind': 'kit', 'slug': d['slug'], 'grid_deg': s.turn, 'plan_m': [round(2 * max(abs(p[0]) for p in x), 1), round(2 * max(abs(p[1]) for p in x), 1)]}})
    out = []; beneath = {q['id'] for q in d['masses'] if q.get('beneath')}      # its walls' line on the ground, a point to every 2 m: how near it stands to the tracks ("beneath": a block that stands under the 'L' structure, as the Uptown station's does, asks for no room beside it)
    for m in s.masses:
        if m['y0'] > 6 or m['id'] in beneath: continue
        for i, p in enumerate(m['pts']):
            q = m['pts'][(i + 1) % len(m['pts'])]; n = max(1, int(math.dist(p, q) / 2))
            out += [[round(v, 2) for v in s.world(p[0] + (q[0] - p[0]) * k / n, p[1] + (q[1] - p[1]) * k / n)] for k in range(n)]
    r['outline'] = out
    # its ground plan: the walls of what stands on the ground, for all that the scene keeps off it (tools/build_scene.py, WALLS)
    r['walls'] = [[[round(v, 2) for v in s.world(*p)] for p in m['pts']] for m in s.masses if m['y0'] < 1.0]
    if d.get('measured') or d.get('estimated') or d.get('assumed'): r['confidence'] = 'measured: %d, estimated: %d, assumed: %d points in its file' % (len(d.get('measured') or []), len(d.get('estimated') or []), len(d.get('assumed') or []))
    return r


class Tables:
    def __init__(self): self.col, self.bay, self.band, self.face, self.mass, self.poly, self.oriel, self.thing, self.building, self.pal = [], [], [], [], [], [], [], [], [], []; self.cols, self.bays = {}, {}

    def pool(self, store, index, rows):
        """the same row of windows used again is kept once"""
        key = tuple(rows)
        if not key: return 0
        if key not in index: index[key] = len(store); store.extend(key)
        return index[key]


def f(v): return ('%.3f' % v).rstrip('0').rstrip('.') + ('.0f' if '.' not in ('%.3f' % v).rstrip('0').rstrip('.') else 'f')


def triangles(pts):
    """an outline cut into triangles (ears), as triples of its corners"""
    n = len(pts); area = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n)); idx = list(range(n)) if area > 0 else list(range(n))[::-1]; out = []; guard = 0
    cr = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    while len(idx) > 3 and guard < 4000:
        guard += 1
        for k in range(len(idx)):
            a, b, c = pts[idx[k - 1]], pts[idx[k]], pts[idx[(k + 1) % len(idx)]]
            if cr(a, b, c) <= 1e-9: continue
            if any(cr(a, b, pts[j]) >= -1e-9 and cr(b, c, pts[j]) >= -1e-9 and cr(c, a, pts[j]) >= -1e-9 for j in idx if j not in (idx[k - 1], idx[k], idx[(k + 1) % len(idx)])): continue
            out.append((idx[k - 1], idx[k], idx[(k + 1) % len(idx)])); idx.pop(k); break
        else: idx.pop(0)
    if len(idx) == 3: out.append(tuple(idx))
    return out


def mitre(m, i, out, has):
    """how far a moulding `out` m proud runs on past the two ends of face i (0 where nothing meets it), and which ends are closed; `has`: whether another face carries it too"""
    F = m['faces']; fc = F[i]; ends = []
    for p in (fc['a'], fc['b']):
        q = next((g for g in F if g is not fc and (math.dist(g['a'], p) < 0.03 or math.dist(g['b'], p) < 0.03)), None)
        if q is None or not has(q): ends.append(None); continue
        c = fc['n'][0] * q['n'][0] + fc['n'][1] * q['n'][1]; c = max(-0.98, min(1.0, c)); t = math.sqrt((1 - c) / (1 + c))      # the tangent of half the turn
        # convex: the next wall looks away along this one's own direction past this end
        d = (fc['t'][0], fc['t'][1]) if p is fc['b'] else (-fc['t'][0], -fc['t'][1]); convex = q['n'][0] * d[0] + q['n'][1] * d[1] > 0; ends.append((1 if convex else -1) * out * min(t, 2.5))
    return ends[0] or 0.0, ends[1] or 0.0, (1 if ends[0] is None else 0) | (2 if ends[1] is None else 0)


# What comes out of a building's chimneys (src/smoke.h, SMOKE_*): as its file says ("smoke": works, power, jack, boiler, house or none), or by what each `stack` is: a works' smoke
# out of every chimney of the works here, a power house's out of one that stands on the ground and is 25 m high, and out of any other chimney the light smoke of a large
# building's boiler or, up to 1.35 m across, of a stove or a fireplace, which is out in summer (the owner, 1 January 2027: "i just dont want anything that is not an actual
# chimney or smoke stack smoking. there could be some smoke from anything with a chimney"; "small chimneys for heating for fireplaces might not smoke in summer"). A silo or a tank (on the ground, and not three and a half times as high as it is wide), a ventilator (low, or wider at its head), a mere
# pipe and a turret with something standing on it are no chimneys. A chimney drawn as a plain `box` smokes only if its file says so.
SMOKE = {'works': 1, 'power': 2, 'jack': 4, 'boiler': 5, 'house': 6}
SMOKE_WORKS = {'berger_bedding', 'chicago_hardware_foundry', 'coopers_mill', 'cutler_hammer', 'hibbard_spencer_bartlett', 'nordberg_manufacturing', 'plankinton_packing', 'lindemann_hoverson', 'pfister_vogel_virginia_street', 'commonwealth_avenue_east_works', 'steel_works_oklahoma_avenue', 'fansteel', 'ziegler_candy', 'schulz_box_factory', 'snap_on_tools'}
# Houses where people live and eat all the year round, schools with boarders, hospitals, homes, hotels, flats: the kitchen range is lit and the hot water is heated in summer too (the owner, 2 January 2027: "marywood academy probably needs one
# chimney smoking in the summer considering hot water and cooking needs? if not two?"). So their widest chimney is a boiler's whatever its size; of a house with five chimneys or more, the next one in use as well.
SMOKE_LIVED_IN = {'marywood_academy', 'taylor_orphan_asylum', 'house_of_providence', 'st_augustines_home', 'lake_forest_hospital', 'st_francis_hospital_evanston', 'mccormick_seminary', 'mccormick_commons', 'royal_hotel', 'hotel_roosevelt', 'ymca_hotel', 'mecca_flats', 'vautravers_building'}
def smoke(s, r):
    g = lambda n, dv=0.0: float(r.get(n, dv) or 0)
    if r.get('smoke'): return SMOKE.get(r['smoke'], 0)
    if r['k'] != 'stack': return 0
    x, z, y0, y1, d0, d1 = g('x'), g('z'), g('y0'), g('y1'), g('d0', 2.5), g('d1', r.get('d0', 2.0)); ground = y0 < 3
    if r.get('col') == 'jack': return SMOKE['jack']
    if d1 < 0.65 or d1 > 1.15 * d0 or y1 - y0 < (3.5 if ground else 0.9) * d0: return 0      # (a flue, a horn, a tank or silo, a ventilator on a roof)
    if any(q['k'] in ('dome', 'spire', 'lantern', 'finial', 'cross', 'urn', 'statue', 'flagpole') and math.hypot(float(q['raw'].get('x', 1e9)) - x, float(q['raw'].get('z', 1e9)) - z) < 1 for q in s.things): return 0      # a turret drawn as one: something stands on it
    return SMOKE['works'] if s.slug in SMOKE_WORKS else SMOKE['power'] if ground and y1 - y0 >= 25 else SMOKE['boiler'] if d1 > 1.35 else SMOKE['house']
def smokes(s):
    """each thing's kind of smoke, by its number. Of a house of many chimneys only some are in use: the widest, and of the rest, from the wider to the narrower, every third"""
    kind = [smoke(s, q['raw']) for q in s.things]; every = list(kind)
    def wide(i): r = s.things[i]['raw']; return math.sqrt(abs(float(r['rect'][2]) - float(r['rect'][0])) * abs(float(r['rect'][3]) - float(r['rect'][1]))) if r['k'] == 'box' else float(r.get('d1', r.get('d0', 2.0)))
    for n, i in enumerate(sorted((i for i in range(len(kind)) if kind[i] >= SMOKE['boiler']), key=lambda i: (-wide(i), i))):
        if n % 3: kind[i] = 0
        elif s.slug in SMOKE_LIVED_IN and n < (4 if sum(k >= SMOKE['boiler'] for k in every) >= 5 else 1): kind[i] = SMOKE['boiler']
    return kind
THINGS = ['tank', 'stack', 'sign', 'clock', 'marquee', 'canopy', 'arch', 'panel', 'columns', 'pediment', 'rail', 'escape', 'spire', 'dome', 'lantern', 'urn', 'finial', 'statue', 'cross', 'flagpole', 'box', 'bridge', 'platform_canopy']


def hangs_over(s, m):
    """a block that starts over the ground and does not stand on others all round: some of its foot, 0.4 m in from its edge, has nothing under it"""
    if m['y0'] < 0.6 or m['ring']: return False
    P = m['pts']; n = len(P); lower = [o for o in s.masses if o is not m and o['y0'] < m['y0'] - 0.1 and o['y1'] > m['y0'] - 0.4]
    for i in range(n):
        a, b = P[i], P[(i + 1) % n]; L = math.dist(a, b)
        if L < 0.8: continue
        for t in (0.15, 0.5, 0.85):
            x, z = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
            for sg in (1, -1):
                p = (x - (b[1] - a[1]) / L * 0.4 * sg, z + (b[0] - a[0]) / L * 0.4 * sg)
                if K.inside(p, P):
                    if not any(K.inside(p, o['pts']) for o in lower): return True
                    break
    return False


def add(T, s):
    d = s.d; pal0 = len(T.pal); local = {}
    def colour(c):
        if c is None: return NONE
        k = tuple(max(0, min(255, int(round(v * 255)))) for v in c)
        if k not in local: assert len(local) < 250, 'too many colours: ' + s.slug; local[k] = len(local); T.pal.append(k)
        return local[k]
    mass0, thing0, oriel0 = len(T.mass), len(T.thing), len(T.oriel); face_no = {}
    for m in s.masses:
        face0 = len(T.face); rf = m['roof']; flat = rf['kind'] in ('flat', 'monitor')
        for i, fc in enumerate(m['faces']):
            band0 = len(T.band); y1 = m['y1']; inner = 0
            if m['ring']:
                cx, cz = m['ring']['at']; inner = 1 if fc['n'][0] * ((fc['a'][0] + fc['b'][0]) / 2 - cx) + fc['n'][1] * ((fc['a'][1] + fc['b'][1]) / 2 - cz) < 0 else 0
                if inner: y1 = m['ring']['y1in']
            for b in fc['bands']:
                if b['y0'] >= y1 - 0.05: continue
                cols = [(int(round(c * 100)), int(round(w * 100)), l, int(round(g * 100)), h) for c, w, l, g, h in b['cols']]
                bays = [(int(round(a * 100)), int(round(e * 100)), 1 if w else 0, 1 if j in b['door'] else 0) for j, (a, e, w) in enumerate(b['bays'])]
                e0 = e1 = 0.0; cap = 3; cs = b['course']
                if cs:
                    y = b['y1']; same = lambda g: any(x['course'] and abs(x['y1'] - y) < 0.12 and abs(x['course']['out'] - cs['out']) < 0.05 for x in g['bands'])
                    e0, e1, cap = mitre(m, i, cs['out'], same)
                pw = 0.0
                if b['piers']:
                    pw = b['piers']['w']
                    if not pw:                                        # as wide as the wall between the windows at a bay line, less a hand's breadth
                        gaps = [c[0] / 100 - c[1] / 200 for c in cols] + [c[0] / 100 + c[1] / 200 for c in cols]; e = sorted({x[0] / 100 for x in bays} | {x[1] / 100 for x in bays})[1:-1]
                        near = [min(abs(g - x) for g in gaps) for x in e] if gaps else []; pw = max(0.3, min(1.6, 2 * min(near) - 0.12)) if near else 0.7
                T.band.append((b['y0'], b['h'], b['sill'], b['head'], b['rec'], b['out'], cs['h'] if cs else 0, cs['out'] if cs else 0, e0, e1, b['piers']['out'] if b['piers'] else 0, pw, b['back'], b['d'],
                               T.pool(T.col, T.cols, cols), T.pool(T.bay, T.bays, bays), len(cols), len(bays), b['n'], KINDS[b['kind']], b['glass'], b['arch'], 1 if b['top_arch'] else 0, 1 if b['piers'] and b['piers']['round'] else 0,
                               ORDERS.get(b['order'], 0), cap, colour(b['wall']), colour(b['span']), colour(b['piers']['col']) if b['piers'] else NONE, colour(cs['col']) if cs else NONE))
            c = m['cornice']; has = lambda g: bool(c) and (not c['faces'] or g['side'] in c['faces'] or g['key'] in c['faces'])
            ce = mitre(m, i, c['out'], has) if c and has(fc) else (0.0, 0.0, 3)
            face_no[id(fc)] = len(T.face)
            T.face.append((fc['a'][0], fc['a'][1], fc['b'][0], fc['b'][1], m['y0'], y1, ce[0], ce[1], band0, len(T.band) - band0, colour(m['wall']), 1 if c and has(fc) else 0, ce[2], inner))
        poly0 = len(T.poly); P = m['pts']; n = len(P)
        if flat and not m['ring']:
            for a, b, c in triangles(P): T.poly.append(([(*P[a], rf['deck']), (*P[b], rf['deck']), (*P[c], rf['deck'])], colour(rf['col'] if rf['kind'] == 'flat' else K.PALETTE['tar']), 2))
        elif rf['kind'] == 'none': pass
        if hangs_over(s, m):                                          # a block on columns, on legs or over a walk: its underside, which one sees from below
            for a, b, c in triangles(P): T.poly.append(([(*P[a], m['y0'] + 0.012), (*P[c], m['y0'] + 0.012), (*P[b], m['y0'] + 0.012)], colour(m['wall']), 3))
        for pts, col in V.roof_faces(m) if rf['kind'] != 'flat' else []:
            # (a face of more than four corners, a barrel's end wall, as a fan of fours from its first)
            for q in ([pts] if len(pts) <= 4 else [[pts[0]] + pts[j:j + 3] for j in range(1, len(pts) - 1, 2)]): T.poly.append((q, colour(col), 1 if tuple(col) == tuple(K.PALETTE['glass']) else 0))
        over_eaves(T, m, colour); dormers(T, m, colour)
        c = m['cornice']
        T.mass.append((m['y0'], m['y1'], rf['deck'], c['h'] if c else 0, c['out'] if c else 0, face0, poly0, len(T.poly) - poly0, len(T.face) - face0, colour(m['wall']), colour(c['col']) if c else NONE, 1 if flat else 0))
        for o in m['oriels']:
            bs = [b for b in o['face']['bands'] if b['y1'] > o['y0'] + 0.5 and b['y0'] < o['y1'] - 0.5]; b = max(bs, key=lambda b: min(b['y1'], o['y1']) - max(b['y0'], o['y0'])) if bs else None; fh = b['h'] if b else 3.3
            fy = b['y0'] if b else o['y0']
            while fy - fh >= o['y0'] - 0.35: fy -= fh
            while fy < o['y0'] - 0.35: fy += fh
            T.oriel.append((face_no[id(o['face'])], o['s'], o['w'], o['out'], o['y0'], o['y1'], fy, fh, {'canted': 0, 'round': 1, 'square': 2}.get(o['form'], 0), colour(o['wall']), colour(o['span'])))
    for q, puff in zip(s.things, smokes(s)):
        r = q['raw']; k = q['k']; g = lambda n, dv=0.0: float(r.get(n, dv) or 0); fc = face_no[id(q['face'])] if q['face'] else -1; form = 0; n = 0; txt = str(r.get('text', '') or '')
        lit = 1 if r.get('lit') not in (None, False, 'no', '', 0) else 0; v = []
        if k == 'tank': v = [g('x'), g('z'), g('y0'), g('legs'), g('d', 5), g('h', 5), g('letter'), {'E': 0, 'S': 90, 'W': 180, 'N': 270}.get(str(r.get('reads', 'E')), 0)]
        elif k == 'stack': v = [g('x'), g('z'), g('y0'), g('y1'), g('d0', 2.5), g('d1', r.get('d0', 2.0))]; n = 1 if r.get('square') else 0; form = puff
        elif k == 'sign':
            form = {'wall': 0, 'roof': 1, 'blade': 2}[r.get('form', 'wall')]
            if form == 2: v = [g('s'), g('y0'), g('h', 0.8), g('y1'), g('out', 1.4)]
            elif form == 1 and fc < 0: nn = K.SIDES[str(r['face'])]; v = [g('x'), g('y'), g('h', 2), g('z'), nn[0], nn[1], g('w')]
            else: v = [g('s', q['face']['L'] / 2 if q['face'] else 0), g('y'), g('h', 1), 0, 0, 0, g('w')]
        elif k == 'clock': v = [g('s'), g('y'), g('d', 1.5)]; form = 1 if r.get('form') == 'bracket' else 0
        elif k == 'marquee': v = [g('s0'), g('s1'), g('y'), g('h', 1.4), g('out', 3)]
        elif k == 'canopy': v = [g('s0'), g('s1'), g('y'), g('h', 0.25), g('out', 2.5)]
        elif k == 'arch': v = [g('s'), g('w'), g('y0'), g('y1'), g('deep', 0.5)]; form = FORMS.get(r.get('form', 'round'), 1); n = {'door': 0, 'glass': 1, 'open': 2, 'dark': 3}.get(r.get('fill', 'glass'), 1)
        elif k == 'panel': v = [g('s0'), g('s1'), g('y0'), g('y1'), g('out')]
        elif k == 'columns': v = [g('s0'), g('s1'), g('y0'), g('y1'), g('d', 0.8), g('out')]; n = int(r['n']); form = ORDERS.get(r.get('order', 'plain'), 0)
        elif k == 'pediment': v = [g('s0'), g('s1'), g('y'), g('h'), g('out', 0.3)]
        elif k == 'rail': v = [g('s0'), g('s1'), g('y'), g('h', 1.0)]
        elif k == 'escape': v = [g('s'), g('w', 3), g('y0'), g('y1'), g('step', 3.6)]
        elif k in ('spire', 'dome', 'lantern'): v = [g('x'), g('z'), g('y0'), g('y1'), g('d', 3), g('open') if k == 'lantern' else 0]; n = int(r.get('sides', 0) or 0)
        elif k in ('urn', 'finial', 'statue', 'cross', 'flagpole'): v = [g('x'), g('z'), g('y'), g('h', 8 if k == 'flagpole' else 2)]
        elif k == 'box': v = [*[float(c) for c in r['rect']], g('y0'), g('y1')]; form = puff
        elif k == 'bridge': v = [*[float(c) for c in r['from']], *[float(c) for c in r['to']], g('y0'), g('y1'), g('w', 3)]
        elif k == 'platform_canopy': v = [*[float(c) for c in r['rect']], g('y'), g('rise', 0.4)]; n = int(r.get('posts', 4) or 0)
        T.thing.append((THINGS.index(k), colour(q['col']), colour(q['board']), lit, form, n, fc, v + [0.0] * (8 - len(v)), txt.upper()))
    assert len(T.mass) - mass0 < 256 and len(T.thing) - thing0 < 256 and len(T.oriel) - oriel0 < 256, 'too many parts: ' + s.slug
    T.building.append((mass0, thing0, oriel0, pal0, len(T.mass) - mass0, len(T.thing) - thing0, len(T.oriel) - oriel0, (1 if d.get('class') == 'stand-in' else 0) | (2 if d.get('station') else 0), s.slug))      # (KIT_STANDIN, KIT_STATION)


def over_eaves(T, m, colour):
    """what a pitched roof stands out over its walls: along the eaves, and up a gable's two ends, in the roof's own slope, with its underside (no lower than 0.6 m
    under the walls' heads: a steep roof's eaves stand out less)"""
    r = m['roof']
    if r['kind'] not in ('gable', 'hip', 'pyramid', 'shed') or r['over'] < 0.1 or m['ring']: return
    y = m['y1']; o = r['over']; strips = []
    if r['kind'] == 'gable':
        for pts, col in V.roof_faces(m)[:2]:                          # (each slope: its two corners at the eaves, then the ridge over the second and over the first)
            a, b, rb, ra = pts; L = math.dist(a[:2], b[:2]); W = math.dist(a[:2], ra[:2])
            if L < 0.5 or W < 0.3: continue
            t = ((b[0] - a[0]) / L, (b[1] - a[1]) / L); d = ((a[0] - ra[0]) / W, (a[1] - ra[1]) / W); slope = (ra[2] - a[2]) / W; e = min(o, 0.6 / max(slope, 0.05))
            q = lambda p, along, down: (p[0] + t[0] * along + d[0] * down, p[1] + t[1] * along + d[1] * down, p[2] - slope * down)
            strips += [[q(a, 0, 0), q(b, 0, 0), q(b, 0, e), q(a, 0, e)], [q(a, 0, e), q(a, -o, e), q(ra, -o, 0), q(ra, 0, 0)], [q(b, 0, e), q(b, o, e), q(rb, o, 0), q(rb, 0, 0)]]
    else:
        for fc in m['faces']:
            a, b, n, t = fc['a'], fc['b'], fc['n'], fc['t']; p = lambda q, e, g: (q[0] + n[0] * g + t[0] * e, q[1] + n[1] * g + t[1] * e, y - (0.35 * g if g > 0 else 0))
            strips.append([p(a, 0, 0), p(b, 0, 0), p(b, o, o), p(a, -o, o)])
    for q in strips: T.poly += [(q, colour(r['col']), 0), ([(u, w, h - 0.03) for u, w, h in q[::-1]], colour(K.PALETTE['tar'] if m['wall'] is None else [v * 0.7 for v in m['wall']]), 3)]


def dormers(T, m, colour):
    r = m['roof']
    for q in r['dormers']:
        hit = [f for f in m['faces'] if str(q['face']) in (f['key'], f['side'])]
        if not hit: continue
        fc = max(hit, key=lambda f: f['L']); w, h = float(q.get('w', 1.4)), float(q.get('h', 1.8)); n, t = fc['n'], fc['t']; back = float(q.get('back', 2.2)); set_in = float(q.get('in', 0.8)); y = m['y1'] + float(q.get('up', 0.5))
        for s in q['at'] if isinstance(q['at'], list) else [q['at']]:
            p = lambda e, g, yy: (fc['a'][0] + t[0] * (s + e) - n[0] * g, fc['a'][1] + t[1] * (s + e) - n[1] * g, yy); wc, rc = colour(m['wall']), colour(r['col']); gl = colour(K.PALETTE['glass']); W = w / 2
            T.poly += [([p(-W, set_in, y), p(W, set_in, y), p(W, set_in, y + h), p(-W, set_in, y + h)], wc, 0), ([p(-W + 0.2, set_in - 0.03, y + 0.3), p(W - 0.2, set_in - 0.03, y + 0.3), p(W - 0.2, set_in - 0.03, y + h - 0.15), p(-W + 0.2, set_in - 0.03, y + h - 0.15)], gl, 1),
                       ([p(-W, set_in, y + h), p(W, set_in, y + h), p(0, set_in, y + h + w * 0.42)], wc, 0), ([p(-W, set_in, y), p(-W, back + set_in, y), p(-W, back + set_in, y + h), p(-W, set_in, y + h)], wc, 0), ([p(W, set_in, y), p(W, back + set_in, y), p(W, back + set_in, y + h), p(W, set_in, y + h)], wc, 0),
                       ([p(-W - 0.15, set_in - 0.15, y + h - 0.06), p(0, set_in - 0.15, y + h + w * 0.42), p(0, back + set_in, y + h + w * 0.42), p(-W - 0.15, back + set_in, y + h - 0.06)], rc, 0), ([p(W + 0.15, set_in - 0.15, y + h - 0.06), p(0, set_in - 0.15, y + h + w * 0.42), p(0, back + set_in, y + h + w * 0.42), p(W + 0.15, back + set_in, y + h - 0.06)], rc, 0)]


def turned(pts, centre):
    """a roof's face with its corners running round so that it looks up, or, upright, away from the mass's middle"""
    p = pts + [pts[-1]] * (4 - len(pts)); a, b, c = p[0], p[1], p[2]; u = [b[i] - a[i] for i in range(3)]; v = [c[i] - a[i] for i in range(3)]      # (x, z, y)
    # the normal as the engine works it out from (x, y, z)
    nx, ny, nz = u[2] * v[1] - u[1] * v[2], u[1] * v[0] - u[0] * v[1], u[0] * v[2] - u[2] * v[0]; L = math.sqrt(nx * nx + ny * ny + nz * nz) or 1
    mx, mz = sum(q[0] for q in pts) / len(pts) - centre[0], sum(q[1] for q in pts) / len(pts) - centre[1]; look = ny / L if abs(ny / L) > 0.05 else (nx * mx + nz * mz)
    if look >= 0: return p
    r = pts[::-1]; return r + [r[-1]] * (4 - len(r))


def main(paths=None, out=None):
    """every building's file into the engine's tables; or those named, into a file of their own (tools/kit_view.py)"""
    T = Tables(); bad = 0; out = out or os.path.join(ROOT, 'src/gen/kit.cpp'); head = '../kit.h' if out.startswith(ROOT) else 'kit.h'
    for p in paths or files():
        s = K.load(p)
        for e in s.faults: print('  %s: FAULT %s' % (s.slug, e)); bad += 1
        assert paths or os.path.basename(p) == s.slug + '.json', 'a file is named after its slug: ' + p
        if s.faults: continue
        add(T, s)
    assert not bad, 'the kit is not written: %d faults' % bad
    for rows, n, lim in ((T.col, 'windows', 65535), (T.bay, 'bays', 65535), (T.band, 'bands', 65535), (T.face, 'walls', 32767), (T.poly, 'roof faces', 65535), (T.pal, 'colours', 65535)): assert len(rows) < lim, 'too many ' + n
    centre = {}
    for bi, b in enumerate(T.building):
        for m in range(b[0], b[0] + b[4]):
            fs = T.face[T.mass[m][5]:T.mass[m][5] + T.mass[m][8]]; centre[m] = (sum(q[0] + q[2] for q in fs) / (2 * len(fs)), sum(q[1] + q[3] for q in fs) / (2 * len(fs)))
    q8 = lambda t: '"' + t.replace('\\', '').replace('"', '') + '"' if t else '0'
    with open(out, 'w') as o:
        w = o.write; w('// GENERATED by tools/build_kit.py from data/kit/*.json - do not edit.\n#include "%s"\n' % head)
        def table(kind, name, rows, fmt, empty): w('extern const %s %s[] = {\n' % (kind, name) + ''.join(fmt(r) for r in rows) + ('' if rows else empty) + '};\n')
        table('KitCol', 'KIT_COL', T.col, lambda r: '{%d,%d,%d,%d,%d},' % r, '{0,0,0,0,0},'); w('\n'); table('KitBay', 'KIT_BAY', T.bay, lambda r: '{%d,%d,%d,%d},' % r, '{0,0,0,0},'); w('\n')
        table('KitBand', 'KIT_BAND', T.band, lambda r: '  {%s, %s},\n' % (', '.join(f(v) for v in r[:14]), ', '.join('%d' % v for v in r[14:])), '  {},\n')
        table('KitFace', 'KIT_FACE', T.face, lambda r: '  {%s, %s},\n' % (', '.join(f(v) for v in r[:8]), ', '.join('%d' % v for v in r[8:])), '  {},\n')
        table('KitMass', 'KIT_MASS', T.mass, lambda r: '  {%s, %s},\n' % (', '.join(f(v) for v in r[:5]), ', '.join('%d' % v for v in r[5:])), '  {},\n')
        where = {}
        for mi, m in enumerate(T.mass):
            for k in range(m[6], m[6] + m[7]): where[k] = mi
        w('extern const KitPoly KIT_POLY[] = {\n')
        for k, (pts, c, kind) in enumerate(T.poly): w('  {{%s}, %d, %d},\n' % (', '.join('{%s, %s, %s}' % tuple(f(v) for v in p) for p in turned(pts, centre[where[k]])), c, kind))
        w(('' if T.poly else '  {},\n') + '};\n')
        table('KitOriel', 'KIT_ORIEL', T.oriel, lambda r: '  {%d, %s, %s},\n' % (r[0], ', '.join(f(v) for v in r[1:8]), ', '.join('%d' % v for v in r[8:])), '  {},\n')
        table('KitThing', 'KIT_THING', T.thing, lambda r: '  {%s, {%s}, %s},\n' % (', '.join('%d' % v for v in r[:7]), ', '.join(f(v) for v in r[7]), q8(r[8])), '  {},\n')
        table('KitBuilding', 'KIT_BUILDING', T.building, lambda r: '  {%s},      // %s\n' % (', '.join('%d' % v for v in r[:8]), r[8]), '  {},\n')
        w('extern const u8 KIT_PAL[][3] = {' + ','.join('{%d,%d,%d}' % c for c in T.pal) + ('' if T.pal else '{0,0,0}') + '};\nextern const int NKIT = %d;\n' % len(T.building))
        w('extern const char* const KIT_NAMES[] = {' + ', '.join('"%s"' % b[8] for b in T.building) + ('' if T.building else '""') + '};\n')
    print('the kit: %d buildings, %d masses, %d walls, %d bands, %d rows\' windows kept once, %d roof faces, %d bay windows, %d things; %d kB' % (len(T.building), len(T.mass), len(T.face), len(T.band), len(T.col), len(T.poly), len(T.oriel), len(T.thing), os.path.getsize(out) // 1024))


if __name__ == '__main__': main()
