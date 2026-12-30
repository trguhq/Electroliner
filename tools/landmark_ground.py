#!/usr/bin/env python3
"""How high the ground lies at every landmark, in metres above the sea, into data/landmark_ground.csv (tools/build_skyline.py puts it in the
simulator's table). From the elevation survey the route's own ground is from (USGS 3DEP, bare earth, NAVD88; docs/DATA.md): the rasters in build/
where they reach, the survey's point query beyond them. The scene's own ground is used wherever it is mapped (src/sim.cpp, landmark_place); this is
for a landmark beyond it, which stood on the level of the Loop's streets until 0.3.36 (the Techny seminary 18 m too low).

  python3 tools/landmark_ground.py          the landmarks without a row yet (a new record)
  python3 tools/landmark_ground.py --all    every one afresh

At each: the ground at the middle, and at four places 40 m from it; the middle's, unless it is more than 1.5 m from the middle one of the five (a
pit, a ramp or a mound of today under the building). A row may be set by hand and marked `over` 1: then it goes before the scene's own ground too,
where that is not the ground of 1950. Such rows are kept by --all."""
import ast, csv, json, math, os, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import landmarks
Image.MAX_IMAGE_PIXELS = None
OUT = os.path.join(ROOT, 'data/landmark_ground.csv')
def rasters():
    # the list tools/build_route.py keeps, read out of its source (it is a script: to import it is to build the route)
    ns = {'os': os, 'ROOT': ROOT}; want = ('DEM', 'BBOX', 'NORTH_BANDS', 'SOUTH_DEMS')
    for n in ast.parse(open(os.path.join(ROOT, 'tools/build_route.py'), encoding='utf-8').read()).body:
        if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') in want: exec(compile(ast.Module([n], []), 'build_route.py', 'exec'), ns)
    box = ns['BBOX']; mid = (box[0] + box[2]) / 2; out = list(ns['SOUTH_DEMS'])
    out += [(ns['DEM'].replace('.tif', '_%d.tif' % k), (a, box[1], b, box[3])) for k, (a, b) in enumerate([(box[0], mid), (mid, box[2])])]
    for f in ns['NORTH_BANDS'] + [os.path.join(ROOT, 'build/evanston/dem_bands.json')]:
        if os.path.exists(f): out += [(os.path.join(ROOT, b['file']), tuple(b['box'])) for b in json.load(open(f))]
    return [r for r in out if os.path.exists(r[0])]
_held = {}
def on_disk(rs, lat, lon):
    for f, b in rs:
        if b[0] <= lon <= b[2] and b[1] <= lat <= b[3]:
            if f not in _held: _held[f] = np.asarray(Image.open(f))
            d = _held[f]; h, w = d.shape; v = float(d[min(int((b[3] - lat) / (b[3] - b[1]) * h), h - 1), min(int((lon - b[0]) / (b[2] - b[0]) * w), w - 1)])
            if v > 100: return v
    return None
def asked(p):
    for _ in range(3):
        try: return float(json.load(urllib.request.urlopen('https://epqs.nationalmap.gov/v1/json?x=%.6f&y=%.6f&units=Meters&wkid=4326&includeDate=false' % (p[1], p[0]), timeout=15))['value'])
        except Exception as e: why = e
    print('no answer for %.5f %.5f: %s' % (p[0], p[1], why)); return None
def key(b): return b['name'], '%.6f' % float(b['lat']), '%.6f' % float(b['lon'])      # (two records may share a name, and one that is moved is looked up again)
def main():
    rows = {(r['name'], r['lat'], r['lon']): r for r in csv.DictReader(open(OUT, encoding='utf-8'))} if os.path.exists(OUT) else {}
    data = landmarks.load(ROOT); every = '--all' in sys.argv
    todo = [b for b in data if key(b) not in rows or (every and rows[key(b)]['over'] != '1')]
    rs = rasters(); pts = {}
    for b in todo:
        la, lo = float(b['lat']), float(b['lon']); k = 111320 * math.cos(math.radians(la))
        pts[key(b)] = [(la + n / 111200, lo + e / k) for e, n in ((0, 0), (40, 0), (-40, 0), (0, 40), (0, -40))]
    val = {n: [on_disk(rs, *p) for p in q] for n, q in pts.items()}
    miss = [(n, i) for n, q in val.items() for i, v in enumerate(q) if v is None]
    with ThreadPoolExecutor(10) as ex:
        for (n, i), v in zip(miss, ex.map(lambda m: asked(pts[m[0]][m[1]]), miss)): val[n][i] = v
    for n, q in val.items():
        got = sorted(v for v in q if v is not None)
        if not got: print('NO GROUND FOUND: ' + n[0]); continue
        md = got[len(got) // 2]; g = q[0] if q[0] is not None and abs(q[0] - md) <= 1.5 else md
        rows[n] = {'name': n[0], 'lat': n[1], 'lon': n[2], 'ground_m': '%.1f' % g, 'over': '0', 'note': ''}
    with open(OUT, 'w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, ['name', 'lat', 'lon', 'ground_m', 'over', 'note'], lineterminator='\n'); w.writeheader()
        for b in data:
            if key(b) in rows: w.writerow(rows[key(b)])
    print('%d landmarks, %d looked up (%d places beyond the rasters), %d set by hand' % (len(data), len(todo), len(miss), sum(r['over'] == '1' for r in rows.values())))
if __name__ == '__main__': main()
