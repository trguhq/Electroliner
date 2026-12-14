#!/usr/bin/env python3
"""Make src/gen/skyline.cpp from data/skyline.json: the tall buildings of Chicago about
1950 as stacks of tiers, placed in the route's local frame (build/route_meta.json)."""
import os, json, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
# the tall buildings of the Loop; large buildings that stood in 1950 and are gone; prominent buildings along the line
data = []
for fn in ('data/skyline.json', 'data/demolished.json', 'data/prominent.json', 'data/prominent_north.json', 'data/prominent_wis.json'):
    if os.path.exists(os.path.join(ROOT, fn)): data += json.load(open(os.path.join(ROOT, fn)))
coslat = math.cos(math.radians(meta['lat0']))
SHAPES = {'box': 0, 'octagon': 1, 'cylinder': 2, 'pyramid': 3, 'spire': 4, 'dome': 5}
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
    if 'Milwaukee terminal' in b['name']: z -= 24.0; moved = 0.0      # the head house stands across the end of the stub tracks: set it just beyond the bumpers, and do not push it aside
    else: x, z, moved = clear_of_tracks(x, z, [t for t in b['tiers'] if t['from_m'] < 9])
    if moved > 0.5: print('  moved %.0f m clear of the tracks: %s' % (moved, b['name'][:50]))
    walls = col(b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])); crown = col(b.get('colours', {}).get('crown', b.get('colours', {}).get('walls', [0.7, 0.68, 0.62])))
    lit = (b.get('lit_at_night') or '').lower()
    floodlit = any(k in lit for k in ('floodlit', 'floodlight', 'beacon', 'illuminat')) and not lit.startswith('no')
    tiers = sorted(b['tiers'], key=lambda t: t['from_m'])
    for ti, t in enumerate(tiers):
        shape = SHAPES.get(t.get('shape', 'box'), 0)
        top = ti >= len(tiers) - 2 and (shape != 0 or ti == len(tiers) - 1) and len(tiers) > 1
        c = crown if (shape != 0 or (top and t['to_m'] - t['from_m'] < 25)) else walls
        rows.append((x + float(t.get('offset_east_m', 0) or 0), z + float(t.get('offset_south_m', 0) or 0), float(t['from_m']), float(t['to_m']),
                     float(t['ew_m']), float(t['ns_m']), shape, bi, c, 1 if (floodlit and top and shape != 0) else 0))
with open(os.path.join(ROOT, 'src/gen/skyline.cpp'), 'w') as f:
    f.write('// GENERATED by tools/build_skyline.py from data/skyline.json - do not edit.\n#include "../skyline.h"\nextern const SkyTier SKYLINE[] = {\n')
    for r in rows: f.write('  {%.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %d, %d, {%d, %d, %d}, %d},\n' % (r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8][0], r[8][1], r[8][2], r[9]))
    f.write('};\nextern const int NSKYLINE = %d;\n' % len(rows))
print('%d buildings, %d tiers' % (len(data), len(rows)))
for b in data: print('  %-34s %4s  %5.0f m  %d tiers' % (b['name'][:34], str(b.get('year', ''))[:4], max(t['to_m'] for t in b['tiers']), len(b['tiers'])))
