#!/usr/bin/env python3
"""How high the larger buildings of today's map stand over their streets, and the City of Chicago's year for each: data/roof_heights.csv, read by tools/build_scene.py.

usage: python3 tools/roof_heights.py fetch     the sources, into build/heights/ (not committed), over the squares of 1.6 km that hold larger buildings: the Illinois State Geological Survey's lidar
                                               surface of Cook County, 2022, at 1.25 m; the City's building footprints (data.cityofchicago.org, syp8-uezg); and Milwaukee County's lidar surface
                                               of 2010 (lio.milwaukeecountywi.gov, elevation/dsm_2010)
       python3 tools/roof_heights.py measure   data/roof_heights.csv
       python3 tools/roof_heights.py more LIST.npz   the buildings of the city beyond the two bends of the 'L' (tools/view_ground.py) out of a list in the form of build/candidates.npz, for a scene that
                                               has not been built with them yet: added to data/roof_heights.csv, whose other lines stay as they are
Every building of 200 m2 and more in the scene's two records (data/*_buildings.csv), whatever the scene makes of it, so that a second run gives the same file. height_m: the main roof over the street:
what two fifths of the plan reach; the street: the lowest twentieth of the ground within 30 m.
city_year: the year of the footprint that covers the most of it, half and more (0: none, or none given). A loft made into flats has the year of that there: the scene asks the photograph too."""
import csv, glob, io, json, math, os, subprocess, sys
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); RAW = os.path.join(ROOT, 'build/heights'); Q, PX, RIM = 1600.0, 1280, 40.0; N = int(PX * (Q + 2 * RIM) / Q); COOK_N, CITY_N, MKE_S = 42.075, 42.03, 42.843
m = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); CL = m.get('coslat') or math.cos(math.radians(m['lat0'])); RE = 6378137.0
def proj(la, lo): return math.radians(lo - m['lon0']) * m['RN'] * CL, -math.radians(la - m['lat0']) * m['RM']
def unproj(x, z): return m['lat0'] - math.degrees(z / m['RM']), m['lon0'] + math.degrees(x / (m['RN'] * CL))
def merc(la, lo): return RE * math.radians(lo), RE * math.log(math.tan(math.pi / 4 + math.radians(la) / 2))
def inside(p, x, y):
    r = np.zeros(x.shape, bool); j = len(p) - 1
    for i in range(len(p)):
        a, b = p[i], p[j]; k = (a[1] > y) != (b[1] > y); r ^= k & (x < (b[0] - a[0]) * (y - a[1]) / ((b[1] - a[1]) or 1e-12) + a[0]); j = i
    return r
SURFACE = {'cook': ('lidar', 'https://data.isgs.illinois.edu/arcgis/rest/services/Elevation/IL_Cook_DSM_2022/ImageServer'), 'milwaukee': ('milwaukee', 'https://lio.milwaukeecountywi.gov/imagery/rest/services/elevation/dsm_2010/ImageServer')}
def surface(la): return SURFACE['cook'] if la < COOK_N else SURFACE['milwaukee']                                  # (its folder, its service; la: a square's south edge)
def buildings():
    rows = {}
    for f in ('data/howard_dempster_buildings.csv', 'data/evanston_buildings.csv'):
        for r in csv.DictReader(open(os.path.join(ROOT, f))):
            if int(r['osm_way']) > 0 and float(r['area_m2'] or 0) >= 200 and r['type'] != 'garage' and not COOK_N <= float(r['lat']) <= MKE_S: rows.setdefault(int(r['osm_way']), r)
    out = {}
    for f in sorted(glob.glob(os.path.join(ROOT, 'build/scene/osm_*.json')) + glob.glob(os.path.join(ROOT, 'build/evanston/scene/osm_*.json')) + glob.glob(os.path.join(ROOT, 'build/evanston/osm_*.json'))):
        try: D = json.load(open(f))
        except ValueError: continue
        for w in D.get('elements', []) if isinstance(D, dict) else []:
            if w['id'] in rows and w['id'] not in out and w.get('geometry') and 'building' in (w.get('tags') or {}): out[w['id']] = np.array([(v['lat'], v['lon']) for v in w['geometry']])
    return out
def squares(B): return sorted({(int(x // Q), int(z // Q)) for x, z in (proj(*g.mean(0)) for g in B.values())})
def whole(path):                                              # is a file there, and all of it?
    if not os.path.exists(path) or os.path.getsize(path) <= 2: return False
    if not path.endswith('.tif'): return True
    from PIL import Image
    try: Image.open(path).load(); return True
    except OSError: return False
def get(url, path, args=()):
    if whole(path): return
    for _ in range(3):
        r = subprocess.run(['curl', '-sS', '--max-time', '150', '-A', 'research-script/1.0', *args, url], capture_output=True)
        if r.returncode == 0 and len(r.stdout) > 2:
            with open(path, 'wb') as f: f.write(r.stdout)
            if whole(path): return
        elif r.returncode == 0: return                        # (an empty answer: nothing there)
    print('not fetched:', os.path.basename(path), r.stderr[:100])
def fetch():
    from concurrent.futures import ThreadPoolExecutor
    jobs = [os.makedirs(os.path.join(RAW, d), exist_ok=True) for d in ('lidar', 'milwaukee', 'city')][:0]
    for i, j in squares(buildings()):
        a, b = merc(*unproj(i * Q - RIM, (j + 1) * Q + RIM)), merc(*unproj((i + 1) * Q + RIM, j * Q - RIM))
        d, url = surface(unproj(i * Q, (j + 1) * Q)[0])
        jobs.append((url + '/exportImage?bbox=%.2f,%.2f,%.2f,%.2f&bboxSR=3857&imageSR=3857&size=%d,%d&format=tiff&pixelType=F32'
                     '&interpolation=RSP_NearestNeighbor&f=image' % (a[0], a[1], b[0], b[1], N, N), os.path.join(RAW, '%s/%d_%d.tif' % (d, i, j)), ()))
        (la1, lo0), (la0, lo1) = unproj(i * Q, j * Q), unproj((i + 1) * Q, (j + 1) * Q)
        if la0 < CITY_N:
            w = "intersects(the_geom,'POLYGON((%.5f %.5f,%.5f %.5f,%.5f %.5f,%.5f %.5f,%.5f %.5f))') AND (stories > 2 OR no_stories > 2)" % (lo0, la0, lo1, la0, lo1, la1, lo0, la1, lo0, la0)
            jobs.append(('https://data.cityofchicago.org/resource/syp8-uezg.json', os.path.join(RAW, 'city/%d_%d.json' % (i, j)),
                         ('-G', '--data-urlencode', '$select=the_geom,bldg_id,year_built', '--data-urlencode', '$where=' + w, '--data-urlencode', '$limit=50000')))
    list(ThreadPoolExecutor(3).map(lambda q: get(*q), jobs)); print(len(jobs), 'pieces asked for')
def measure():
    B = buildings(); H, Y = heights(B); write({w: ('%.1f' % H.get(w, 0), Y.get(w, 0)) for w in set(H) | set(Y)}); print(len(B), 'buildings of 200 m2 and more;', len(H), 'measured,', len(Y), "with the City's year")
def more(path):
    sys.path.insert(0, os.path.join(ROOT, 'tools')); import view_ground
    d = np.load(path); f, ll = d['first'], d['latlon']; c = np.array([ll[f[k]:f[k + 1]].mean(0) for k in range(len(d['id']))]); far = view_ground.beyond(c[:, 0], c[:, 1]); had = {int(r['way']): (r['height_m'], r['city_year']) for r in csv.DictReader(open(os.path.join(ROOT, 'data/roof_heights.csv')))}; B = {}
    for k in np.flatnonzero(far):
        g = ll[f[k]:f[k + 1]]; x = np.array([proj(*q) for q in g]); a = 0.5 * abs(x[:, 0] @ np.roll(x[:, 1], -1) - x[:, 1] @ np.roll(x[:, 0], -1))
        if a >= 200 and d['typ'][k] != 5 and int(d['id'][k]) > 0 and int(d['id'][k]) not in had: B[int(d['id'][k])] = np.vstack([g, g[:1]])
    H, Y = heights(B); write({**had, **{w: ('%.1f' % H.get(w, 0), Y.get(w, 0)) for w in set(H) | set(Y)}}); print(len(B), 'buildings of 200 m2 and more beyond the bends;', len(H), 'measured,', len(Y), "with the City's year")
def write(rows):
    with open(os.path.join(ROOT, 'data/roof_heights.csv'), 'w', newline='') as f:
        c = csv.writer(f, lineterminator='\n'); c.writerow(['way', 'height_m', 'city_year'])
        for w in sorted(rows): c.writerow([w, *rows[w]])
def heights(B):
    from PIL import Image
    from scipy.spatial import cKDTree
    H, Y = {}, {}; by = {}
    for w, g in B.items(): x, z = proj(*g.mean(0)); by.setdefault((int(x // Q), int(z // Q)), []).append(w)
    for (i, j), L in by.items():
        f = os.path.join(RAW, '%s/%d_%d.tif' % (surface(unproj(i * Q, (j + 1) * Q)[0])[0], i, j))
        if not os.path.exists(f): continue
        v = np.array(Image.open(f), dtype=np.float32); v[(v < -1000) | (v > 100000)] = np.nan; v *= 0.3048006096
        a, b = merc(*unproj(i * Q - RIM, (j + 1) * Q + RIM)), merc(*unproj((i + 1) * Q + RIM, j * Q - RIM)); sx, sy = N / (b[0] - a[0]), N / (b[1] - a[1])
        for w in L:
            g = np.array([merc(*p) for p in B[w]]); p = np.stack([(g[:, 0] - a[0]) * sx, (b[1] - g[:, 1]) * sy], 1); x0, y0 = np.maximum(0, np.floor(p.min(0)).astype(int)); x1, y1 = np.minimum(N, np.ceil(p.max(0)).astype(int)); e = int(30 / Q * PX)
            near = v[max(0, y0 - e):y1 + e, max(0, x0 - e):x1 + e]
            if not near.size or np.isnan(near).all(): continue
            yy, xx = np.mgrid[y0:y1, x0:x1]; h = v[y0:y1, x0:x1][inside(p, xx + .5, yy + .5)]; h = h[~np.isnan(h)] - np.nanpercentile(near, 5)
            if len(h) < 20: continue
            H[w] = float(np.percentile(h, 60))      # (not the middle: wells, courts and the outline's own error lie in the lower part)
    F = {}
    for f in glob.glob(os.path.join(RAW, 'city/*.json')):
        for r in json.load(open(f)):
            if r.get('the_geom') and int(float(r.get('year_built') or 0)) > 1700: F[r['bldg_id']] = (int(float(r['year_built'])), [np.array(q[0]) for q in r['the_geom']['coordinates']])
    P = [(p, y) for y, L in F.values() for p in L]; K = np.array([82900.0, 111132.0]); C = np.array([p.mean(0) * K for p, _ in P]); rad = np.array([np.hypot(*((p - p.mean(0)) * K).T).max() for p, _ in P]); T = cKDTree(C)
    for w, g in B.items():
        q = g[:, ::-1]; X, Z = np.meshgrid(np.linspace(q[:, 0].min(), q[:, 0].max(), 22)[1:-1], np.linspace(q[:, 1].min(), q[:, 1].max(), 22)[1:-1]); k = inside(q, X, Z); X, Z = X[k], Z[k]
        if len(X) < 5: continue
        c = q.mean(0) * K; R0 = np.hypot(*((q - q.mean(0)) * K).T).max(); best = (0.5, 0)
        for i in T.query_ball_point(c, R0 + 120):
            if np.hypot(*(C[i] - c)) < R0 + rad[i]: best = max(best, (round(float(inside(P[i][0], X, Z).mean()), 3), P[i][1]))
        if best[1]: Y[w] = best[1]
    return H, Y
if __name__ == '__main__': {'fetch': fetch, 'measure': measure, 'more': lambda: more(sys.argv[2])}[sys.argv[1]]()
