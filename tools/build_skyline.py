#!/usr/bin/env python3
"""Make src/gen/skyline.cpp from data/skyline.json: the tall buildings of Chicago about
1950 as stacks of tiers, placed in the route's local frame (build/route_meta.json)."""
import os, re, json, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
# the tall buildings of the Loop; large buildings that stood in 1950 and are gone; prominent buildings along the line
import sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import landmarks
data = landmarks.load(ROOT)
coslat = math.cos(math.radians(meta['lat0']))
SHAPES = {'box': 0, 'octagon': 1, 'cylinder': 2, 'pyramid': 3, 'spire': 4, 'dome': 5, 'ballpark': 6, 'depot': 7, 'terminal': 8, 'gasholder': 9, 'watertower': 10}      # ballpark: Wrigley Field, a model of its own (src/wrigley.cpp); depot: a North Shore Line station building (src/depot.cpp)
def col(c): return [max(0, min(255, int(round(float(v) * 255)))) for v in c[:3]]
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
def clear_of_tracks(x, z, tiers):
    moved = 0.0
    for _ in range(4):
        pts = []
        for t in tiers:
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
        if push is None or worst < 0.05: break
        x += push[0] * (worst + 0.3); z += push[1] * (worst + 0.3); moved += worst + 0.3
    return x, z, moved
rows = []
for bi, b in enumerate(data):
    x = math.radians(b['lon'] - meta['lon0']) * meta['RN'] * coslat
    z = -math.radians(b['lat'] - meta['lat0']) * meta['RM']
    if 'Milwaukee terminal' in b['name']: moved = 0.0      # the head house stands across the end of the stub tracks, at the bumpers (the 1951 air photograph): not pushed aside
    elif (b.get('depot') or {}).get('style'): moved = 0.0  # a station placed against its platform (its canopy reaches to the platform's edge): not pushed aside
    else: x, z, moved = clear_of_tracks(x, z, [t for t in b['tiers'] if t['from_m'] < 9])
    if moved > 0.5: print('  moved %.0f m clear of the tracks: %s' % (moved, b['name'][:50]))
    walls = col(b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])); crown = col(b.get('colours', {}).get('crown', b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])))
    lit = (b.get('lit_at_night') or '').lower()
    floodlit = any(k in lit for k in ('floodlit', 'floodlight', 'beacon', 'illuminat')) and not lit.startswith('no')
    tiers = sorted(b['tiers'], key=lambda t: t['from_m'])
    for ti, t in enumerate(tiers):
        shape = SHAPES.get(t.get('shape', 'box'), 0)
        top = ti >= len(tiers) - 2 and (shape != 0 or ti == len(tiers) - 1) and len(tiers) > 1
        c = walls if shape in (SHAPES['depot'], SHAPES['terminal'], SHAPES['gasholder'], SHAPES['watertower']) else crown if (shape != 0 or (top and t['to_m'] - t['from_m'] < 25)) else walls     # (a depot's roof colour goes with its particulars)
        rows.append((x + float(t.get('offset_east_m', 0) or 0), z + float(t.get('offset_south_m', 0) or 0), float(t['from_m']), float(t['to_m']),
                     float(t['ew_m']), float(t['ns_m']), shape, bi, c, 1 if (floodlit and top and shape != 0) else 0))
with open(os.path.join(ROOT, 'src/gen/skyline.cpp'), 'w') as f:
    f.write('// GENERATED by tools/build_skyline.py from data/skyline.json - do not edit.\n#include "../skyline.h"\nextern const SkyTier SKYLINE[] = {\n')
    for r in rows: f.write('  {%.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %d, %d, {%d, %d, %d}, %d},\n' % (r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8][0], r[8][1], r[8][2], r[9]))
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
    # a water tower's particulars ("water" in its record); its name faces the nearest point of the line
    STYLE = {'elevated': 0, 'standpipe': 1, 'octagon': 2, 'steel_standpipe': 3, 'campanile': 4}; BOTTOM = {'hemispherical': 0, 'ellipsoidal': 1}; ROOF = {'cone': 0, 'parapet': 1}
    FACING = {'east': 0.0, 'south': math.pi / 2, 'west': math.pi, 'north': -math.pi / 2}
    wts = []
    for bi, b in enumerate(data):
        w = b.get('water')
        if not w: continue
        x = math.radians(b['lon'] - meta['lon0']) * meta['RN'] * coslat; z = -math.radians(b['lat'] - meta['lat0']) * meta['RM']
        k = int(((line - np.array([x, z])) ** 2).sum(1).argmin()); at = FACING[w['front']] if w.get('front') in FACING else math.atan2(line[k][1] - z, line[k][0] - x)
        paint = col(b.get('colours', {}).get('walls', [0.72, 0.73, 0.74])); trim = col(w.get('trim', [0.13, 0.15, 0.17])); roof = col(w.get('roof_colour', b.get('colours', {}).get('walls', [0.72, 0.73, 0.74])))
        wts.append('  {%d, %d, %d, %d, %d, %d, %.2ff, %.2ff, %.2ff, %.3ff, %.3ff, %.2ff, {%d, %d, %d}, {%d, %d, %d}, {%d, %d, %d}, "%s"},\n' % (
            bi, STYLE[w.get('style', 'elevated')], int(w.get('legs', 4)), BOTTOM[w.get('bottom', 'hemispherical')], ROOF[w.get('roof', 'cone')], 1 if w.get('lamp') else 0,
            float(w['tank_d_m']), float(w.get('tank_h_m', 0)), float(w.get('roof_h_m', 0)), float(w.get('batter', 0.05)), at, float(w.get('ground_m', 0)),
            paint[0], paint[1], paint[2], trim[0], trim[1], trim[2], roof[0], roof[1], roof[2], (w.get('text') or '').replace('"', '')))
    f.write('extern const SkyWater SKYLINE_WATER[] = {\n' + ''.join(wts) + ('' if wts else '  {-1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, ""},\n')
            + '};\nextern const int NSKYLINE_WATER = %d;\n' % len(wts))
    # the landmark churches, for their bells (src/sound.cpp, web/music.js): where the bells hang (six tenths of the way up
    # the tallest part), how big the church is, 0-31 from its height (the bigger, the deeper its bells), and whether it is
    # Catholic (and rings the Angelus): all of them but those of the Protestant churches named here
    CHURCH = re.compile(r'(?i)church|cathedral|basilica|chapel|seminary')
    PROTESTANT = re.compile(r'(?i)lutheran|presbyterian|methodist|episcopal|baptist|congregational|moody|unitarian|evangelical')
    chs = []
    for bi, b in enumerate(data):
        if not CHURCH.search(b.get('name', '')): continue
        top = max(float(t['to_m']) for t in b['tiers'])
        cath = 0 if PROTESTANT.search(b['name']) else 1
        chs.append('  {%d, %.1ff, %d, %d},  // %s\n' % (bi, top * 0.6, max(0, min(31, int(round((top - 15) / 3)))), cath, b['name'][:60].replace('*/', '')))
    f.write('extern const SkyChurch SKYLINE_CHURCH[] = {\n' + ''.join(chs) + ('' if chs else '  {-1, 0, 0, 0},\n') + '};\nextern const int NSKYLINE_CHURCH = %d;\n' % len(chs))
    # what each landmark rests on (tools/sources.py; the same tags as the scene's buildings carry)
    import sources as SRC, csv
    tags = [SRC.landmark(b) for b in data]
    f.write('extern const unsigned short SKYLINE_SRC[] = {' + ','.join(map(str, tags)) + '};\nextern const int NSKYLINE_SRC = %d;\n' % len(tags))
    with open(os.path.join(ROOT, 'data/landmark_sources.csv'), 'w', newline='') as g:
        cw = csv.writer(g); cw.writerow(['name', 'year', 'gone_today', 'confidence', 'sources'])
        for b, t in zip(data, tags): cw.writerow([b['name'], b.get('year', ''), 'yes' if (b.get('demolished') or b.get('year_demolished')) else '', b.get('confidence', ''), SRC.text(t)])
print('%d buildings, %d tiers' % (len(data), len(rows)))
for b in data: print('  %-34s %4s  %5.0f m  %d tiers' % (b['name'][:34], str(b.get('year', ''))[:4], max(t['to_m'] for t in b['tiers']), len(b['tiers'])))
