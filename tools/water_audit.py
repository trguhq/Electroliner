#!/usr/bin/env python3
"""The water against its mapped outlines, by figures.

  python3 tools/water_audit.py [--line evanston] [--csv FILE] [--top N] [--before FILE]

Runs the renderer's audit (tools/shot.cpp, WATERAUDIT; build/shot must be built) and prints, for the scene's
water bodies ranked by what is wrong with them:
  dry      ground showing inside the mapped outline (dry land in the water), m2, and the largest single patch
  outside  the water's surface outside the outline, within 40 m of it, m2; "on land": the part of that where the
           ground everything stands on is more than half a metre above the water (land sunk to be flooded)
  blue     ground that carries a water colour, inside and outside the outline, m2
  sunk     dry ground outside the outline, within 40 m, drawn more than half a metre under the ground everything
           stands on (a bank lowered to the water's level), m2
The figures are taken on squares 2 m by 2 m seen from straight above: the highest of the ground and the water's
surface as the world builds them (every section's strip, every tile of far ground within reach of the track).
Squares nothing is built over (beyond the tiles' reach) are left out. Road and railway bridges, buildings and
streets are not looked at: only the ground and the water.

Names come from the map extracts in build/scene (not in the repository); without them the bodies are numbered only.
--csv FILE keeps the renderer's table (and FILE.buildings: the buildings with a corner in the water: index, x, z,
corners in the water, corners, body). --before FILE sets an earlier table beside this one, body by body (the bodies
must be the same list, as they are while the scene data has not been rebuilt).
"""
import os, sys, json, glob, math, csv, subprocess, tempfile, collections

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def arg(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default

def names_for(rows, line):
    """a name for each body from the map extracts: that of the map's water outline it was made from (the one with the same
    bounds), or, where that has none (the rings of a river's relation), of the named waterway that runs through it; for a
    body made from a waterway's centre line, the nearest named waterway"""
    try:
        import numpy as np
    except ImportError:
        return {}
    try: meta = json.load(open(os.path.join(ROOT, 'build', 'route_meta.json')))
    except OSError: return {}
    coslat = math.cos(math.radians(meta['lat0']))
    def proj(lat, lon): return (math.radians(lon - meta['lon0']) * meta['RN'] * coslat, -math.radians(lat - meta['lat0']) * meta['RM'])
    polys = []; lines = []
    files = sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json'))) + sorted(glob.glob(os.path.join(ROOT, 'build/evanston/api/*.json'))) + sorted(glob.glob(os.path.join(ROOT, 'build/evanston/osm_*.json')))
    for fn in files:
        try: els = json.load(open(fn))['elements']
        except (OSError, ValueError, KeyError): continue
        for e in els:
            if e.get('type') != 'way' or 'geometry' not in e: continue
            t = e.get('tags', {})
            if t.get('natural') == 'water' and len(e['geometry']) > 3:
                polys.append((t.get('name') or '', t.get('water') or 'water', np.array([proj(g['lat'], g['lon']) for g in e['geometry']])))
            elif t.get('waterway') in ('river', 'canal', 'stream') and t.get('name'):
                lines.append((t['name'], np.array([proj(g['lat'], g['lon']) for g in e['geometry']])))
    def inside(p, q):
        a = p; b = np.roll(p, -1, axis=0); out = np.zeros(len(q), bool)
        for (x0, z0), (x1, z1) in zip(a, b):
            if z0 == z1: continue
            out ^= ((z0 > q[:, 1]) != (z1 > q[:, 1])) & (q[:, 0] < x0 + (q[:, 1] - z0) * (x1 - x0) / (z1 - z0))
        return out
    def through(p):
        best, bn = 0, ''
        for name, l in lines:
            if l[:, 0].max() < p[:, 0].min() or l[:, 0].min() > p[:, 0].max() or l[:, 1].max() < p[:, 1].min() or l[:, 1].min() > p[:, 1].max(): continue
            n = int(inside(p, l).sum())
            if n > best: best, bn = n, name
        return bn
    out = {}
    for r in rows:
        x, z = float(r['x']), float(r['z']); nm = ''
        if 'x0' in r:
            bb = [float(r[k]) for k in ('x0', 'z0', 'x1', 'z1')]
            for name, kind, p in polys:
                if abs(p[:, 0].min() - bb[0]) < 2.5 and abs(p[:, 1].min() - bb[1]) < 2.5 and abs(p[:, 0].max() - bb[2]) < 2.5 and abs(p[:, 1].max() - bb[3]) < 2.5:
                    nm = name or through(p) or 'unnamed ' + kind; break
        if not nm:
            best = 60.0
            for name, p in lines:
                if p[:, 0].min() - 60 > x or p[:, 0].max() + 60 < x or p[:, 1].min() - 60 > z or p[:, 1].max() + 60 < z: continue
                a = p[:-1]; e = p[1:] - a; l2 = np.maximum((e * e).sum(1), 1e-9); u = np.clip(((x - a[:, 0]) * e[:, 0] + (z - a[:, 1]) * e[:, 1]) / l2, 0, 1)
                d = float(np.hypot(a[:, 0] + e[:, 0] * u - x, a[:, 1] + e[:, 1] * u - z).min())
                if d < best: best = d; nm = name
        out[r['body']] = nm
    return out

def main():
    line = arg('--line', ''); top = int(arg('--top', '30')); keep = arg('--csv'); before = arg('--before')
    path = keep or os.path.join(tempfile.mkdtemp(prefix='water_audit_'), 'audit.csv')
    env = dict(os.environ, WATERAUDIT=path)
    if line == 'evanston': env['LINE'] = '1'
    shot = os.path.join(ROOT, 'build', 'shot')
    if not os.path.exists(shot): sys.exit('build/shot is not built (make build/shot)')
    res = subprocess.run([shot, os.path.dirname(path), 'zzzz'], env=env, cwd=ROOT, capture_output=True, text=True)
    summary = [l for l in res.stdout.splitlines() if l.strip() and not l.startswith('southbound')]
    if res.returncode or not os.path.exists(path): sys.exit('the audit failed:\n' + res.stdout + res.stderr)
    rows = list(csv.DictReader(open(path)))
    nm = names_for(rows, line)
    old = {r['body']: r for r in csv.DictReader(open(before))} if before else {}
    F = lambda r, k: float(r[k])
    print('\n'.join(summary))
    # by name: the rivers and lakes as wholes
    groups = collections.defaultdict(lambda: collections.defaultdict(float))
    for r in rows:
        g = groups[nm.get(r['body']) or '(not named)']
        for k in ('seen_m2', 'dry_inside_m2', 'water_outside_m2', 'water_outside_on_land_m2', 'blue_ground_inside_m2', 'blue_ground_outside_m2', 'wet_buildings', 'ground_sunk_outside_m2'): g[k] += F(r, k) if k in r else 0
        g['n'] += 1; g['patch'] = max(g['patch'], F(r, 'dry_largest_m2')); g['mi0'] = min(g.get('mi0', 1e9), F(r, 's') / 1609.344); g['mi1'] = max(g.get('mi1', -1e9), F(r, 's') / 1609.344)
        if old.get(r['body']):
            o = old[r['body']]; g['dry0'] += F(o, 'dry_inside_m2'); g['out0'] += F(o, 'water_outside_m2'); g['land0'] += F(o, 'water_outside_on_land_m2'); g['patch0'] = max(g['patch0'], F(o, 'dry_largest_m2'))
    print('\nBy name (m2; mile along the line of the bodies\' middles):')
    hdr = '%-40s %3s %11s %9s %8s %8s %9s %9s %5s %8s %4s' % ('water', 'n', 'mile', 'built', 'dry', 'patch', 'outside', 'on land', 'blue', 'sunk', 'bld')
    if old: hdr += '   | before: %8s %8s %9s %9s' % ('dry', 'patch', 'outside', 'on land')
    print(hdr)
    for name, g in sorted(groups.items(), key=lambda kv: -(kv[1]['dry_inside_m2'] + kv[1]['water_outside_on_land_m2'] + kv[1].get('dry0', 0) + kv[1].get('land0', 0))):
        l = '%-40s %3d %5.1f-%5.1f %9.0f %8.0f %8.0f %9.0f %9.0f %5.0f %8.0f %4d' % (name[:40], g['n'], g['mi0'], g['mi1'], g['seen_m2'], g['dry_inside_m2'], g['patch'], g['water_outside_m2'], g['water_outside_on_land_m2'], g['blue_ground_inside_m2'] + g['blue_ground_outside_m2'], g['ground_sunk_outside_m2'], g['wet_buildings'])
        if old: l += '   | %16.0f %8.0f %9.0f %9.0f' % (g['dry0'], g['patch0'], g['out0'], g['land0'])
        print(l)
    print('\nThe %d worst bodies (dry land inside, then land flooded outside):' % top)
    print('%4s %-34s %6s %6s %8s %8s %8s %9s %9s %7s' % ('body', 'water', 'mile', 'off m', 'built', 'dry', 'patch', 'outside', 'on land', 'surface'))
    for r in sorted(rows, key=lambda r: -(F(r, 'dry_inside_m2') + F(r, 'water_outside_on_land_m2')))[:top]:
        print('%4s %-34s %6.2f %6.0f %8.0f %8.0f %8.0f %9.0f %9.0f %7.2f' % (r['body'], (nm.get(r['body']) or '')[:34], F(r, 's') / 1609.344, F(r, 'off'), F(r, 'seen_m2'), F(r, 'dry_inside_m2'), F(r, 'dry_largest_m2'), F(r, 'water_outside_m2'), F(r, 'water_outside_on_land_m2'), F(r, 'surface')))
    if keep: print('\ntable kept: %s (and %s.buildings)' % (path, path))

if __name__ == '__main__':
    main()
