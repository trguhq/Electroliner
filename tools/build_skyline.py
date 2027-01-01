#!/usr/bin/env python3
"""Make src/gen/skyline.cpp from data/skyline.json: the tall buildings of Chicago about
1950 as stacks of tiers, placed in the route's local frame (build/route_meta.json)."""
import os, re, csv, json, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
# the tall buildings of the Loop; large buildings that stood in 1950 and are gone; prominent buildings along the line
import sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import landmarks, churches
data = landmarks.load(ROOT)
coslat = math.cos(math.radians(meta['lat0']))
SHAPES = {'box': 0, 'octagon': 1, 'cylinder': 2, 'pyramid': 3, 'spire': 4, 'dome': 5, 'ballpark': 6, 'depot': 7, 'terminal': 8, 'gasholder': 9, 'watertower': 10, 'church': 11, 'model': 12, 'campus': 13, 'gastank': 18}      # ballpark: Wrigley Field, a model of its own (src/wrigley.cpp); depot: a North Shore Line station building (src/depot.cpp); model: a landmark modelled in its own right ("model" in its record, src/uptown.cpp)
MODEL_KIND = {'aragon': 0, 'bank': 1, 'riviera': 2, 'dyche': 3, 'bahai': 4, 'calvary_gate': 5, 'calvary_station': 6, 'orrington': 7,
              'mart': 8, 'auditorium': 9, 'pittsfield': 10, 'carbide': 11, 'granada': 12, 'uptown_theatre': 13, 'edgewater': 14, 'nash': 15, 'oscar_mayer': 16, 'field_gardens': 17, 'bryn_mawr': 18, 'belle_shore': 19,
              'wrigley': 20, 'jewelers': 21, 'tribune': 22, 'palmolive': 23, 'board_of_trade': 24, 'chicago_temple': 25,
              'lasalle_wacker': 26, 'straus': 27, 'vic_theatre': 28, 'belmont_sheffield': 29,
              'wilson_shops': 30, 'sheridan_plaza': 31, 'harrison_shops': 32,
              'howard_theatre': 33, 'norshore': 34, 'broadway_armory': 35,
              'field_building': 36, 'one_lasalle': 37, 'foreman': 38, 'bankers': 39,
              'civic_opera': 40, 'morrison': 41, 'mather': 42, 'furniture_mart': 43,
              'wirt_dexter': 44, 'isabella': 45, 'mcjunkin': 46, 'sewage_works': 47, 'navy_camps': 48,
              'niles_high': 49, 'searle': 50, 'holy_name': 51,
              'mke_city_hall': 52, 'wis_telephone': 53, 'wis_tower': 54,
              'schroeder': 55, 'gas_light': 56, 'gesu': 57, 'riverview': 58, 'pair_o_chutes': 59}      # (MODEL_* in src/skyline.h; from dyche on, src/evanston.cpp)
KIT_FIRST = 60      # (MODEL_KIT: the kit's buildings are numbered on from there, src/kit.h)
assert max(MODEL_KIND.values()) + 1 == KIT_FIRST
def col(c): return [max(0, min(255, int(round(float(v) * 255)))) for v in c[:3]]
# roofs over a long plan, for the buildings drawn from their tiers alone (TIER_HIP, TIER_GABLE, TIER_MANSARD in src/skyline.h):
# the ridge runs along the tier's longer side (gable_across: along the shorter, as over a portico's pediment); a mansard's sides rise steeply to a flat top
SHAPES.update({'hip': 14, 'gable': 15, 'mansard': 16, 'gable_across': 17}); assert len(set(SHAPES.values())) == len(SHAPES), 'two shapes with one number'
# Researched positions are good to ten metres or so, and several of these buildings stood hard
# against the 'L'. None may stand on the tracks: one that overlaps them is moved straight away
# from the line, on the side its centre lies, until it clears them by CLEAR.
import re
import numpy as np
CLEAR = 7.0
line = np.load(os.path.join(ROOT, 'build/route_line.npy')); trk = np.load(os.path.join(ROOT, 'build/route_tracks.npy'))
tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]; rgt = np.stack([-tan[:, 1], tan[:, 0]], axis=1)
left = np.minimum(trk[:, 3], np.where(trk[:, :3] < 900, trk[:, :3], 0).min(1))
src = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
i0 = src.index('static const float alt[]'); av = np.array(re.findall(r'-?\d+\.\d+', src[i0:src.index('};', i0)]), float).reshape(-1, 3)[:, [0, 2]]      # the southbound line round the Loop
KIT_CLEAR = 3.6      # (a building of the kit is placed by its measured outline: it is moved only where it would stand in the 'L' structure as drawn, 3.6 m from a track's middle)
# The other tracks of the 'L' on its steel, its branches, stubs and curves (src/gen/branches.cpp), a point every two metres with its direction. The shops and
# stations the tracks run into stay where they are.
_rail = [(float(a), float(c), int(n), int(k)) for a, c, _, n, _, k in re.findall(r'\{(-?[\d.]+)f?, ?(-?[\d.]+)f?, ?(-?[\d.]+)f?, ?(-?\d+), ?(-?\d+), ?(\d+)\}', open(os.path.join(ROOT, 'src/gen/branches.cpp')).read())]
steel = []
for a, c, n, k in _rail:
    if n < 0 or not k & 1 or k & 8192: continue
    d = np.array([_rail[n][0] - a, _rail[n][1] - c]); l = float(np.hypot(*d))
    if l > 0.1: steel += [(a + d[0] * f, c + d[1] * f, d[0] / l, d[1] / l) for f in np.arange(0, l, 2.0) / l]
steel = np.array(steel)
TRACKS_RUN_IN = re.compile(r'\bshops\b|train shed|station', re.I)
def edges(q, step=1.5):      # the points of a plan's edge, closed, and between its corners
    q = np.asarray(q, float); return [tuple(a_ + (b_ - a_) * t_) for a_, b_ in zip(q, np.roll(q, -1, axis=0)) for t_ in np.linspace(0, 1, max(1, int(np.hypot(*(b_ - a_)) / step)), endpoint=False)]
def clear_of_tracks(x, z, tiers, outline=None, name='', clear=KIT_CLEAR):
    moved = 0.0; CLEAR = clear if outline else globals()['CLEAR']
    for _ in range(4):
        pts = [(x + e, z + s) for e, s in outline] if outline else []
        for t in [] if outline else tiers:
            cx, cz = x + float(t.get('offset_east_m', 0) or 0), z + float(t.get('offset_south_m', 0) or 0)
            for u in np.linspace(-0.5, 0.5, 7):
                for v in np.linspace(-0.5, 0.5, 7): pts.append((cx + u * float(t['ew_m']), cz + v * float(t['ns_m'])))
        pts = np.array(pts); worst = 0.0; push = None
        k = ((pts[:, None, :] - line[None, ::2, :]) ** 2).sum(-1).argmin(1) * 2
        lat = ((pts - line[k]) * rgt[k]).sum(1)
        kc = int(((np.array([x, z]) - line[::2]) ** 2).sum(1).argmin() * 2); side = 1.0 if (np.array([x, z]) - line[kc]) @ rgt[kc] > (left[kc] / 2) else -1.0
        inside = (lat > left[k] - CLEAR) & (lat < CLEAR) & (np.linalg.norm(pts - line[k], axis=1) < 60)
        if inside.any():
            need = (CLEAR - lat[inside]).max() if side > 0 else (lat[inside] - (left[k][inside] - CLEAR)).max()
            worst, push = need, rgt[kc] * side
        da = np.sqrt(((pts[:, None, :] - av[None, :, :]) ** 2).sum(-1)); ka = da.argmin(1); dmin = da.min(1)
        if dmin.min() < CLEAR and CLEAR - dmin.min() > worst:
            j = int(dmin.argmin()); a = av[ka[j]]; ta = av[min(ka[j] + 1, len(av) - 1)] - av[max(ka[j] - 1, 0)]; ta /= np.linalg.norm(ta); ra = np.array([-ta[1], ta[0]])
            sd = 1.0 if (np.array([x, z]) - a) @ ra > 0 else -1.0
            worst, push = CLEAR - ((pts - a) @ ra * sd).min(), ra * sd
        if outline and not TRACKS_RUN_IN.search(name):
            by = steel[np.hypot(steel[:, 0] - x, steel[:, 1] - z) < np.hypot(*(pts - [x, z]).T).max() + CLEAR + 1]
            if len(by):
                da = np.hypot(pts[:, None, 0] - by[None, :, 0], pts[:, None, 1] - by[None, :, 1]); j, ka = np.unravel_index(int(da.argmin()), da.shape)
                if da[j, ka] < CLEAR:
                    a = by[ka, :2]; ra = np.array([-by[ka, 3], by[ka, 2]]); sd = 1.0 if (np.array([x, z]) - a) @ ra > 0 else -1.0; need = CLEAR - ((pts - a) @ ra * sd)[np.hypot(*(pts - a).T) < 15].min()
                    if need > worst: worst, push = need, ra * sd
        if push is None or worst < 0.05: break
        x += push[0] * (worst + 0.3); z += push[1] * (worst + 0.3); moved += worst + 0.3
    return x, z, moved
# The landmark churches modelled in full (tools/churches.py, src/church.cpp): one tier of shape "church" in place of the
# record's tiers, at the body's centre and as large as its plan, which the model fills from its particulars
CHMODEL = churches.models(ROOT)
def church_plan(m, points=False):
    # the plan's extent east and south of the body's centre (the body, apse, transept, towers and portico)
    fb = math.radians(m['front']); a = (math.sin(fb), -math.cos(fb)); n = (-a[1], a[0])      # (n: to the right looking out of the front, x east and z south)
    bd = m['body']; pts = []
    def at(u, v): pts.append((a[0] * u + n[0] * v, a[1] * u + n[1] * v))
    for su in (-1, 1):
        for sv in (-1, 1): at(su * bd['L'] / 2, sv * bd['W'] / 2)
    if m.get('apse') and m['style'] != 'deco': at(-bd['L'] / 2 - m['apse']['r'] - m['apse'].get('len', 0), 0)
    for axk in ('annex', 'annex2'):
        if m.get(axk):
            for su in m[axk]['u']:
                for sv in m[axk]['v']: at(su, sv); (at(su, -sv) if m[axk].get('mirror') else None)
    if m.get('podium_back'):
        for sv in (-1, 1): at(-bd['L'] / 2 - m['podium_back'], sv * bd['W'] / 2)
    if m.get('transept'):
        t = m['transept']
        for su in (-1, 1):
            for sv in (-1, 1): at(t['u'] + su * t['depth'] / 2, sv * t['span'] / 2)
    tws = m.get('towers') or {}
    if isinstance(tws, list):       # (towers built stage by stage: those that stand on the ground)
        for t in tws:
            if t.get('y0', 0) > 0.5: continue
            w = t['w'] / 2 + 0.6
            for su in (-1, 1):
                for sv in (-1, 1): at(t['at'][0] + su * w, t['at'][1] + sv * w)
    else:
        for u, v in tws.get('at', []):
            w = tws['w'] / 2; dd = tws.get('d', tws['w']) / 2
            for su in (-1, 1):
                for sv in (-1, 1): at(u + su * w, v + sv * dd)
    fc = m.get('facade') or {}
    if fc.get('portico'): at(bd['L'] / 2 + fc['portico_d'] + 1.5, 0)
    if (fc.get('porch') or {}).get('d'): at(bd['L'] / 2 + fc['porch']['d'] + 1.5, 0)
    if m.get('transept') and m['transept'].get('wing'):
        t = m['transept']
        for su in (-1, 1):
            for sv in (-1, 1): at(t['u'] + su * (t['depth'] / 2 + t['wing']), sv * t['span'] / 2)
    if points: return pts
    xs = [p[0] for p in pts]; zs = [p[1] for p in pts]
    return (max(xs) + min(xs)) / 2, (max(zs) + min(zs)) / 2, max(xs) - min(xs), max(zs) - min(zs)
def around(pts):      # the line round a set of points
    from scipy.spatial import ConvexHull
    q = np.array(pts, float); return q[ConvexHull(q).vertices]
# Shop windows along the street under a band course (src/skyline.cpp) belong to a business building: a hotel, an office block, a
# theatre, a store. Until 0.3.8 every landmark over 12 m high that is drawn from its tiers had them, schools, churches and power
# stations too, and from the train their ground floors were a black band (the owner, 29 December 2026, of the high school near
# Oakton Street). What a landmark is, its name tells; a record can say otherwise itself ("shops": true or false).
NO_SHOPS = re.compile(r'church|cathedral|school|college|seminary|institute|courthouse|city hall(?! square)|federal building|post office|hospital|station|depot|terminal|museum|aquarium|library|stadium|peristyle|coliseum|naval|'
                      r'plant\b|works\b|brewery|warehouse|elevator|laborator|mail order|administration building', re.I)
# What comes out of a chimney drawn as a plain tier ("smoke" in the tier; src/smoke.h, SMOKE_*); a chimney of a building modelled in detail says it itself.
SMOKE = {'works': 1, 'power': 2, 'flue': 3, 'jack': 4, 'boiler': 5, 'house': 6}
def shops(b): return int(b['shops'] if 'shops' in b else not NO_SHOPS.search(b['name']))
rows = []; models = []
for bi, b in enumerate(data):
    x = math.radians(b['lon'] - meta['lon0']) * meta['RN'] * coslat
    z = -math.radians(b['lat'] - meta['lat0']) * meta['RM']
    if b.get('model'):
        # a landmark modelled in its own right: one tier of shape "model" in place of its tiers, at the plan's centre (its
        # record's place) and as large as its plan, which the model fills from its own particulars; laid out on the street
        # grid, whose east axis lies grid_deg north of the frame's (its outline on OpenStreetMap). It too stands clear of the tracks.
        md = b['model']
        x, z, moved = clear_of_tracks(x, z, [t for t in b['tiers'] if t['from_m'] < 9], b.get('outline'), b['name'], b.get('track_clear_m', KIT_CLEAR))
        if moved > 0.5: print('  moved %.1f m clear of the tracks: %s' % (moved, b['name'][:50]))
        top = max(float(t['to_m']) for t in b['tiers'])
        rows.append((x, z, 0.0, top, float(md['plan_m'][0]), float(md['plan_m'][1]), SHAPES['model'], bi, col(b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])), 0))
        g = math.radians(float(md.get('grid_deg', 0)))
        models.append((bi, KIT_FIRST + md['number'] if md['kind'] == 'kit' else MODEL_KIND[md['kind']], math.cos(g), -math.sin(g), b['name']))
        continue
    if b['name'] in CHMODEL:
        m = CHMODEL[b['name']]; ox, oz = m.get('centre_offset_m', [0, 0])
        top = max(float(t['to_m']) for t in b['tiers'])
        walls = col(m['colours']['walls'])
        # clear of the tracks as the kit's buildings are (until 0.3.41 the churches were not: St. Joseph's sacristy stood in the 'L's outer track, which
        # as it is drawn lies some metres west of the real one in the bend there; the owner, 30 December 2026)
        x, z, moved = clear_of_tracks(x + ox, z + oz, None, edges(around(church_plan(m, True))), b['name'], m.get('track_clear_m', KIT_CLEAR)); x -= ox; z -= oz      # (track_clear_m: nearer, where a street lies on its other side)
        if moved > 0.5: print('  moved %.1f m clear of the tracks: %s' % (moved, b['name'][:50]))
        rows.append((x + ox, z + oz, 0.0, top, 0, 0, SHAPES['church'], bi, walls, 0))      # (its plan's size below, from the model)
        cx, cz, ew, ns = church_plan(m)
        rows[-1] = (x + ox, z + oz, 0.0, top, ew, ns, SHAPES['church'], bi, walls, 0)
        continue
    if b.get('campus'):
        # a building of the Loyola campus or of Mundelein College modelled in full (src/loyola.cpp): one tier of shape "campus" at
        # its plan's centre, as large as its ground tiers' boxes together; the record's tiers stay for the scene (what they clear)
        cp = b['campus']; ox, oz = cp.get('centre_offset_m', [0, 0])
        g = [t for t in b['tiers'] if float(t['from_m']) <= 0.5]
        e0 = min(float(t.get('offset_east_m', 0) or 0) - float(t['ew_m']) / 2 for t in g); e1 = max(float(t.get('offset_east_m', 0) or 0) + float(t['ew_m']) / 2 for t in g)
        s0 = min(float(t.get('offset_south_m', 0) or 0) - float(t['ns_m']) / 2 for t in g); s1 = max(float(t.get('offset_south_m', 0) or 0) + float(t['ns_m']) / 2 for t in g)
        top = float(b.get('top_m') or max(float(t['to_m']) for t in b['tiers']))
        rows.append((x + ox, z + oz, 0.0, top, e1 - e0, s1 - s0, SHAPES['campus'], bi, col(b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])), 0))
        continue
    if 'Milwaukee terminal' in b['name']: moved = 0.0      # the head house stands across the end of the stub tracks, at the bumpers (the 1951 air photograph): not pushed aside
    elif (b.get('depot') or {}).get('style'):
        # a station placed against its platform (its canopy reaches to the platform's edge): not pushed aside. It stands as far from our track as it
        # was placed ("from_track_m": its middle, metres to the right of the northbound track), wherever the line is re-laid: its place was worked out
        # from the line, and when that moved 11 m at Racine the depot stood on the tracks (the owner, 29 December 2026)
        moved = 0.0; ft = b['depot'].get('from_track_m')
        if ft is not None:
            q = np.array([x, z]); kc = int(((q - line) ** 2).sum(1).argmin()); x, z = (line[kc] + tan[kc] * float((q - line[kc]) @ tan[kc]) + rgt[kc] * float(ft)).tolist()
    else: x, z, moved = clear_of_tracks(x, z, [t for t in b['tiers'] if t['from_m'] < 9])
    if moved > 0.5: print('  moved %.0f m clear of the tracks: %s' % (moved, b['name'][:50]))
    walls = col(b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])); crown = col(b.get('colours', {}).get('crown', b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])))
    lit = (b.get('lit_at_night') or '').lower()
    floodlit = any(k in lit for k in ('floodlit', 'floodlight', 'beacon', 'illuminat')) and not lit.startswith('no')
    tiers = sorted(b['tiers'], key=lambda t: t['from_m'])
    for ti, t in enumerate(tiers):
        shape = SHAPES.get(t.get('shape', 'box'), 0)
        top = ti >= len(tiers) - 2 and (shape != 0 or ti == len(tiers) - 1) and len(tiers) > 1
        c = walls if shape in (SHAPES['depot'], SHAPES['terminal'], SHAPES['gasholder'], SHAPES['gastank'], SHAPES['watertower']) else crown if (shape != 0 or (top and t['to_m'] - t['from_m'] < 25)) else walls     # (a depot's roof colour goes with its particulars)
        if t.get('colour'): c = col(t['colour'])      # a tier of another material than the record's walls and crown (a stone base under brick, a stone top)
        rows.append((x + float(t.get('offset_east_m', 0) or 0), z + float(t.get('offset_south_m', 0) or 0), float(t['from_m']), float(t['to_m']),
                     float(t['ew_m']), float(t['ns_m']), shape, bi, c, 1 if (floodlit and top and shape != 0) else 0, shops(b), SMOKE.get(t.get('smoke'), 0)))
with open(os.path.join(ROOT, 'src/gen/skyline.cpp'), 'w') as f:
    f.write('// GENERATED by tools/build_skyline.py from data/skyline.json - do not edit.\n#include "../skyline.h"\nextern const SkyTier SKYLINE[] = {\n')
    for r in rows: f.write('  {%.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %d, %d, {%d, %d, %d}, %d, %d, %d},\n' % (r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8][0], r[8][1], r[8][2], r[9], r[10] if len(r) > 10 else 0, r[11] if len(r) > 11 else 0))
    f.write('};\nextern const int NSKYLINE = %d;\n' % len(rows))
    # a depot's particulars ("depot" in its record): which way its veranda faces, how deep, its roof's colour, its name board
    FRONT = {'north': (0, -1), 'south': (0, 1), 'east': (1, 0), 'west': (-1, 0)}
    # (style: the 1922 depot, or one of the line's other stations drawn by src/depot.cpp's station_model)
    STYLE_D = {'': 0, 'racine': 1, 'zion': 2, 'edison': 3, 'ncj': 4}
    deps = [(bi, FRONT[b['depot'].get('front', 'north')], float(b['depot'].get('veranda_m', 0)),
             col(b.get('colours', {}).get('roof', b.get('colours', {}).get('crown', [0.31, 0.46, 0.34]))), b['depot'].get('board', '').replace('"', ''), STYLE_D[b['depot'].get('style', '')])
            for bi, b in enumerate(data) if b.get('depot')]
    f.write('extern const SkyDepot SKYLINE_DEPOT[] = {\n' + ''.join('  {%d, %d, %d, %.1ff, {%d, %d, %d}, "%s", %d},\n' % (bi, fr[0], fr[1], v, r[0], r[1], r[2], bd, st) for bi, fr, v, r, bd, st in deps)
            + ('' if deps else '  {-1, 0, 0, 0, {0, 0, 0}, "", 0},\n') + '};\nextern const int NSKYLINE_DEPOT = %d;\n' % len(deps))
    # the ground under each, from the elevation survey (data/landmark_ground.csv, tools/landmark_ground.py), for where the scene's own ground does not reach
    GROUND = {(r['name'], r['lat'], r['lon']): r for r in csv.DictReader(open(os.path.join(ROOT, 'data/landmark_ground.csv'), encoding='utf-8'))}
    gkey = lambda b: (b['name'], '%.6f' % float(b['lat']), '%.6f' % float(b['lon']))
    lacking = [b['name'] for b in data if gkey(b) not in GROUND]; assert not lacking, 'no ground on record (run tools/landmark_ground.py): %s' % lacking
    f.write('extern const SkyLevel SKYLINE_LEVEL[] = {\n' + ''.join('  {%.1ff, %s},\n' % (float(GROUND[gkey(b)]['ground_m']), GROUND[gkey(b)]['over']) for b in data) + '};\nextern const int NSKYLINE_LEVEL = %d;\n' % len(data))
    # a waterless gas holder's particulars ("tank" in its record; src/skyline.h, SkyTank)
    tanks = []
    for bi, b in enumerate(data):
        w = b.get('tank')
        if not w: continue
        sg = w.get('sign') or {}; ln = [str(v).replace('"', '') for v in (sg.get('lines') or [])]; ln += [''] * (4 - len(ln)); rc = col(w.get('roof_colour', b.get('colours', {}).get('crown', [0.7, 0.7, 0.7]))); pc = col(sg.get('colour', [0.9, 0.9, 0.9]))
        tanks.append('  {%d, %d, %d, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, {%d, %d, %d}, {%d, %d, %d}, {%s}},\n' % (
            bi, int(w.get('sides', 24)), int(w.get('walks', 3)), float(w.get('post_deg', 0)), float(w['rise_m']), float(w.get('vent_m', 2.2)), float(w['walk0_m']), float(w['step_m']), float(w.get('lift_deg', -1)),
            float(w.get('main_deg', -1)), float(w.get('apron_m', 0)), float(sg.get('reads_deg', 0)), rc[0], rc[1], rc[2], pc[0], pc[1], pc[2], ', '.join('"%s"' % v for v in ln[:4])))
    f.write('extern const SkyTank SKYLINE_TANK[] = {\n' + ''.join(tanks) + ('' if tanks else '  {-1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0, 0, 0}, {0, 0, 0}, {"", "", "", ""}},\n') + '};\nextern const int NSKYLINE_TANK = %d;\n' % len(tanks))
    # a water tower's particulars ("water" in its record); its name faces the nearest point of the line
    STYLE = {'elevated': 0, 'standpipe': 1, 'octagon': 2, 'steel_standpipe': 3, 'campanile': 4, 'deco': 5}; BOTTOM = {'hemispherical': 0, 'ellipsoidal': 1}; ROOF = {'cone': 0, 'parapet': 1}
    FACING = {'east': 0.0, 'south': math.pi / 2, 'west': math.pi, 'north': -math.pi / 2}
    wts = []
    for bi, b in enumerate(data):
        w = b.get('water')
        if not w: continue
        x = math.radians(b['lon'] - meta['lon0']) * meta['RN'] * coslat; z = -math.radians(b['lat'] - meta['lat0']) * meta['RM']
        k = int(((line - np.array([x, z])) ** 2).sum(1).argmin()); at = FACING[w['front']] if w.get('front') in FACING else math.atan2(line[k][1] - z, line[k][0] - x)
        paint = col(b.get('colours', {}).get('walls', [0.72, 0.73, 0.74])); trim = col(w.get('trim', [0.13, 0.15, 0.17])); roof = col(w.get('roof_colour', b.get('colours', {}).get('walls', [0.72, 0.73, 0.74])))
        wts.append('  {%d, %d, %d, %d, %d, %d, %.2ff, %.2ff, %.2ff, %.3ff, %.3ff, {%d, %d, %d}, {%d, %d, %d}, {%d, %d, %d}, "%s"},\n' % (
            bi, STYLE[w.get('style', 'elevated')], int(w.get('legs', 4)), BOTTOM[w.get('bottom', 'hemispherical')], ROOF[w.get('roof', 'cone')], 1 if w.get('lamp') else 0,
            float(w['tank_d_m']), float(w.get('tank_h_m', 0)), float(w.get('roof_h_m', 0)), float(w.get('batter', 0.05)), at,
            paint[0], paint[1], paint[2], trim[0], trim[1], trim[2], roof[0], roof[1], roof[2], (w.get('text') or '').replace('"', '')))
    f.write('extern const SkyWater SKYLINE_WATER[] = {\n' + ''.join(wts) + ('' if wts else '  {-1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, ""},\n')
            + '};\nextern const int NSKYLINE_WATER = %d;\n' % len(wts))
    # the Loyola campus and Mundelein College ("campus" in the record; src/loyola.cpp): which building, its plan's turn, its colours
    CAMPUS_STYLE = {'mundelein': 0, 'cudahy_science': 1, 'dumbach': 2, 'library': 3, 'gym': 4, 'jesuit_residence': 5, 'piper': 6}
    cps = []
    for bi, b in enumerate(data):
        cp = b.get('campus')
        if not cp: continue
        cl = b.get('colours', {}); wl = col(cl.get('walls', [0.7, 0.68, 0.62])); tr = col(cl.get('trim', cl.get('crown', cl.get('walls', [0.8, 0.78, 0.72])))); rf = col(cl.get('roof', [0.3, 0.3, 0.3]))
        cps.append('  {%d, %d, %.2ff, {%d, %d, %d}, {%d, %d, %d}, {%d, %d, %d}},  // %s\n' % (bi, CAMPUS_STYLE[cp['style']], float(cp['rot_deg']), wl[0], wl[1], wl[2], tr[0], tr[1], tr[2], rf[0], rf[1], rf[2], b['name'][:50]))
    f.write('extern const SkyCampus SKYLINE_CAMPUS[] = {\n' + ''.join(cps) + ('' if cps else '  {-1, 0, 0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},\n') + '};\nextern const int NSKYLINE_CAMPUS = %d;\n' % len(cps))
    # the landmark churches, for their bells (src/sound.cpp, web/music.js): where the bells hang (the record's or the church
    # model's belfry_m, or six tenths of the way up the tallest part), how big the church is, 0-31 from its height (the bigger, the deeper its bells), and whether it is
    # Catholic (and rings the Angelus): all of them but those of the Protestant churches named here
    CHURCH = re.compile(r'(?i)church|cathedral|basilica|chapel|seminary')
    PROTESTANT = re.compile(r'(?i)lutheran|presbyterian|methodist|episcopal|baptist|congregational|moody|unitarian|evangelical')
    chs = []
    for bi, b in enumerate(data):
        if not CHURCH.search(b.get('name', '')) and not b.get('bells'): continue
        if (b.get('model') or {}).get('kind') == 'kit' and not b.get('bells'): continue      # (a building of the kit has bells only where its file says so)
        if b['name'] in CHMODEL and CHMODEL[b['name']].get('bells') is False: continue      # (a tower that stood empty)
        top = max(float(t['to_m']) for t in b['tiers'])
        bel = (float(CHMODEL[b['name']]['belfry_m']) if b['name'] in CHMODEL and CHMODEL[b['name']].get('belfry_m')
               else float(b['belfry_m']) if b.get('belfry_m') else float(b['bells']) if b.get('bells') else top * 0.6)      # (a landmark modelled in its own right says where its bells hang)
        cath = 0 if PROTESTANT.search(b['name']) else 1
        chs.append('  {%d, %.1ff, %d, %d},  // %s\n' % (bi, bel, max(0, min(31, int(round((top - 15) / 3)))), cath, b['name'][:60].replace('*/', '')))
    f.write('extern const SkyChurch SKYLINE_CHURCH[] = {\n' + ''.join(chs) + ('' if chs else '  {-1, 0, 0, 0},\n') + '};\nextern const int NSKYLINE_CHURCH = %d;\n' % len(chs))
    # a modelled church's particulars (data/churches.json): its front's bearing, body, apse, transept, towers, dome, front,
    # windows, annex, clocks, colours, and the kind of its interior, altar and glass
    STYLE_C = {'gothic': 0, 'romanesque': 1, 'classical': 2, 'deco': 3}; TOP_C = {'spire': 0, 'onion': 1, 'pyramid': 2, 'crown': 3, 'cap': 4, 'tile': 5, 'cupola': 6, 'cross': 7}
    INT_C = {'hall': 0, 'basilica': 1, 'open': 2}; ALT_C = {'gothic': 0, 'baroque': 1, 'baldachin': 2, 'fresco': 3}; GL_C = {'rich': 0, 'munich': 1, 'light': 2}
    PLAN_C = {'square': 0, 'octagon': 1, 'round': 2}; FACE_C = {'plain': 0, 'slits': 1, 'window': 2, 'louvre': 3, 'clock': 4, 'arcade': 5, 'round': 6, 'open': 7, 'rose': 8}
    CORNER_C = {'none': 0, 'pilaster': 1, 'buttress': 2, 'piers': 3, 'pinnacles': 4}; CROWN_C = {'none': 0, 'string': 1, 'cornice': 2, 'heavy': 3, 'parapet': 4, 'gablets': 5}
    TONE_C = {'wall': 0, 'trim': 1, 'top': 2}; TOPS_C = {'flat': 0, 'spire': 1, 'pyramid': 2, 'bell': 3, 'dome': 4, 'crown': 5, 'gable': 6}
    cms = []
    for bi, b in enumerate(data):
        m = CHMODEL.get(b['name'])
        if not m: continue
        fb = math.radians(m['front']); bd = m['body']; ap = m.get('apse') or {}; tr = m.get('transept') or {}; tw = m.get('towers') or {}; dm = m.get('dome') or {}
        fc = m.get('facade') or {}; rr = m.get('rear') or {}; wn = m['windows']; ax = m.get('annex') or {}; cl = m['colours']
        staged = tw if isinstance(tw, list) else []
        if staged: tw = {}
        at = (tw.get('at') or []) + [[0, 0], [0, 0]]
        c3 = lambda k: '{%d, %d, %d}' % tuple(col(cl[k]))
        # the staged towers (src/skyline.h: SkyChTower)
        assert len(staged) <= 6, 'more towers than CH_MAXTOWER: ' + m['name']
        def one_stage(sg, wprev):
            w = float(sg.get('w', 0) or 0)
            return '{%.2ff, %.2ff, %d, %d, %d, %d, %d, %d, %.2ff}' % (float(sg['h']), w, PLAN_C[sg.get('plan', 'square')], FACE_C[sg.get('face', 'plain')], int(sg.get('n', 1)),
                                                                   CORNER_C[sg.get('corner', 'none')], CROWN_C[sg.get('crown', 'none')], TONE_C[sg.get('tone', 'wall')], float(sg.get('a', 0)))
        def one_tower(t):
            st = t.get('stages') or []; assert 1 <= len(st) <= 8, 'a tower of 1 to 8 stages: ' + m['name']
            tp = t.get('top') or {}
            fl = (1 if tp.get('lucarnes') or tp.get('dormers') else 0) | (2 if tp.get('broach') else 0) | (4 if tp.get('pinnacles') else 0) | (8 if tp.get('across') else 0) | (16 if t.get('clock_lit') else 0)
            return '{%.2ff, %.2ff, %.2ff, %.2ff, %d, %d, {%s}, %d, %.2ff, %.2ff, %.2ff, %.2ff, %d, %.1ff}' % (
                t['at'][0], t['at'][1], float(t.get('y0', 0)), float(t['w']), int(t.get('door', 0)), len(st), ', '.join(one_stage(sg, 0) for sg in st),
                TOPS_C[tp.get('kind', 'flat')], float(tp.get('h', 0)), float(tp.get('w', 0)), float(tp.get('lantern', 0)), float(tp.get('cross', 0)), fl, float(t.get('turn', 0)))
        towers_c = '%d, {%s}' % (len(staged), ', '.join(one_tower(t) for t in staged) if staged else '{0, 0, 0, 0, 0, 0, {{0, 0, 0, 0, 0, 0, 0, 0, 0}}, 0, 0, 0, 0, 0, 0, 0}')
        if staged:      # (the old particulars, as far as the rest of the builder asks them: the towers on the ground, the widest one's width)
            gr = [t for t in staged if float(t.get('y0', 0)) < 0.5]
            at = [list(t['at']) for t in gr[:2]] + [[0, 0], [0, 0]]
            tw = {'at': [t['at'] for t in gr[:2]], 'w': max([t['w'] for t in gr] or [0]), 'shaft': max([sum(sg['h'] for sg in t['stages']) for t in gr] or [0])}
        po = fc.get('porch') or {}; gw = fc.get('window') or {}; ax2 = m.get('annex2') or {}; dr = bd.get('dormers') or {}
        extra = '%s,  %.2ff, %.2ff, %.2ff, %d, %d, %d,  %.2ff, %.2ff, %.2ff, %d, %d,  %.2ff, %d,  %.2ff, %.2ff, %.2ff,  %.2ff, %.2ff, %d,  %d, %.2ff,  %d, %d,  %.2ff, %d, %.2ff,  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff}, %.2ff,  %.2ff, %.2ff,  %d, {%s}' % (
            towers_c, po.get('d', 0), po.get('h', 0), po.get('w', 0), int(po.get('arches', 0)), {'': 0, 'screen': 1, 'gabled': 2}[po.get('kind', '')], int(fc.get('portal_gables', 0)),
            gw.get('w', 0), gw.get('h', 0), gw.get('sill', 0), int(gw.get('lights', 3)), 1 if fc.get('niche') else 0,
            bd.get('parapet', 0), 1 if bd.get('statues') else 0,
            tr.get('window_w', 0), tr.get('wing', 0), tr.get('wing_h', 0),
            dm.get('podium', 0), dm.get('attic', 0), int(dm.get('clocks', 0)),
            1 if fc.get('antis') else 0, fc.get('segmental', 0),
            {'vault': 0, 'coved': 1}[m.get('ceiling', 'vault')], {'polygon': 0, 'round': 1}[ap.get('kind', 'polygon')], fc.get('gable_w', 0), 1 if ax.get('mirror') else 0, fc.get('portico_w', 0),
            (ax2.get('u') or [0, 0])[0], (ax2.get('u') or [0, 0])[1], (ax2.get('v') or [0, 0])[0], (ax2.get('v') or [0, 0])[1], ax2.get('h', 0), ap.get('len', 0),
            tr.get('eave', 0), tr.get('rise', 0), int(dr.get('n', 0)), ', '.join('%.2ff' % float(dr.get(k, 0)) for k in ('u', 'step', 'w', 'out', 'sill', 'eave', 'top')))
        cms.append('  {%d, %.4ff, %.4ff, %d,  %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff,  %.2ff, %.2ff,  %.2ff, %.2ff, %.2ff,  %d, {%.2ff, %.2ff}, {%.2ff, %.2ff}, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %d,'
                   '  %.2ff, %.2ff, %.2ff, %.2ff, %.2ff,  %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %d, %d, %.2ff, %.2ff,  %d, %.2ff, %.2ff, %.2ff, %d, %d,  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff}, %d,'
                   '  %s, %s, %s, %s, %s, %s, %s,  %d, %d, %d,  %.2ff, %.2ff, %.2ff, %.2ff, %.2ff,\n     %s},  // %s\n' % (
            bi, math.sin(fb), -math.cos(fb), STYLE_C[m['style']], bd['L'], bd['W'], bd['eave'], bd['rise'], bd['nave_w'], bd['clerestory'],
            ap.get('r', 0), ap.get('h', 0), tr.get('u', 0), tr.get('span', 0), tr.get('depth', 0),
            len(tw.get('at') or []), at[0][0], at[1][0], at[0][1], at[1][1], tw.get('w', 0), tw.get('shaft', 0), tw.get('belfry', 0), tw.get('octagon', 0), tw.get('top_h', 0), TOP_C[tw.get('top', 'spire')],
            dm.get('u', 0), dm.get('r', 0), dm.get('drum', 0), dm.get('h', 0), dm.get('lantern', 0),
            fc.get('h', bd['eave']), fc.get('gable', bd['rise']), fc.get('rose_r', 0), fc.get('rose_y', 0), rr.get('rose_r', 0), rr.get('rose_y', 0), fc.get('portals', 1), fc.get('portico', 0), fc.get('portico_d', 0), fc.get('column_h', 0),
            wn['bays'], wn['w'], wn['h'], wn['sill'], wn.get('lights', 2), 1 if wn.get('arch') == 'round' else 0,
            (ax.get('u') or [0, 0])[0], (ax.get('u') or [0, 0])[1], (ax.get('v') or [0, 0])[0], (ax.get('v') or [0, 0])[1], ax.get('h', 0), 1 if m.get('clock') else 0,
            c3('walls'), c3('trim'), c3('roof'), c3('top'), c3('inside_walls'), c3('ceiling'), c3('floor'), INT_C[m['interior']], ALT_C[m['altar']], GL_C[m['glass']],
            tw.get('d', 0), fc.get('depth', 0), fc.get('width', 0), rr.get('h', 0), m.get('podium_back', 0), extra, b['name'][:50]))
    missing = set(CHMODEL) - {b['name'] for b in data}
    assert not missing, 'church models without a landmark record: %s' % missing
    f.write('extern const SkyChurchModel SKYLINE_CHMODEL[] = {\n' + ''.join(cms) + '};\nextern const int NSKYLINE_CHMODEL = %d;\n' % len(cms))
    # the landmarks modelled in their own right: which, and the street grid's east axis (x east, z south)
    f.write('extern const SkyModel SKYLINE_MODEL[] = {\n' + ''.join('  {%d, %d, %.5ff, %.5ff},  // %s\n' % (bi, k, ex, ez, n[:50]) for bi, k, ex, ez, n in models)
            + ('' if models else '  {-1, 0, 1, 0},\n') + '};\nextern const int NSKYLINE_MODEL = %d;\n' % len(models))
    # a landmark whose near form begins nearer than the render quality has it for them all ("near_m" in its record; src/skyline.h, skyline_nearer)
    nr = [(bi, float(b['near_m']), b['name']) for bi, b in enumerate(data) if b.get('near_m')]
    f.write('extern const SkyNearer SKYLINE_NEARER[] = {\n' + ''.join('  {%d, %.1ff},  // %s\n' % (bi, m, n[:50]) for bi, m, n in nr) + ('' if nr else '  {-1, 0},\n') + '};\nextern const int NSKYLINE_NEARER = %d;\n' % len(nr))
    # what each landmark rests on (tools/sources.py; the same tags as the scene's buildings carry)
    import sources as SRC, csv
    tags = [SRC.landmark(b) for b in data]
    f.write('extern const unsigned short SKYLINE_SRC[] = {' + ','.join(map(str, tags)) + '};\nextern const int NSKYLINE_SRC = %d;\n' % len(tags))
    with open(os.path.join(ROOT, 'data/landmark_sources.csv'), 'w', newline='') as g:
        cw = csv.writer(g); cw.writerow(['name', 'year', 'gone_today', 'confidence', 'sources'])
        for b, t in zip(data, tags): cw.writerow([b['name'], b.get('year', ''), 'yes' if (b.get('demolished') or b.get('year_demolished')) else '', b.get('confidence', ''), SRC.text(t)])
print('%d buildings, %d tiers' % (len(data), len(rows)))
for b in data: print('  %-34s %4s  %5.0f m  %d tiers' % (b['name'][:34], str(b.get('year', ''))[:4], max(t['to_m'] for t in b['tiers']), len(b['tiers'])))
