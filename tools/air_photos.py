#!/usr/bin/env python3
"""Period air photographs over the strip of ground the scene draws, as tiles on one grid.

Every source below is a rectified (georeferenced) mosaic served over the web, so a point on the
map is a known pixel on the photograph. Tiles are squares of 800 Web-Mercator metres at 1000
pixels (about 0.59 m of ground to the pixel at this latitude), named by their column and row on
that grid: build/air/<source>/<i>_<j>.jpg. The photographs are not committed.

  python3 tools/air_photos.py fetch [source ...]     download the tiles the strip needs
  python3 tools/air_photos.py list                   say what is on disk

Other tools import this module for `sample` (grey level at lat, lon) and `window` (a patch)."""
import os, sys, json, math, csv, subprocess, io, glob
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AIR = os.path.join(ROOT, 'build/air')
T, N = 800.0, 1000                     # tile size in Web-Mercator metres, and in pixels
RE = 6378137.0
ISGS = 'https://data.isgs.illinois.edu/arcgis/rest/services/Imagery/'
MKE = 'https://lio.milwaukeecountywi.gov/imagery/rest/services/aerial/'
# name: (year, kind, address, south and north limits in latitude along our line)
SOURCES = {
    'cook1938': (1938, 'image', ISGS + 'IL_Cook_1938_39/ImageServer', 41.80, 42.1540),
    'lake1939': (1939, 'image', ISGS + 'IL_Lake_1939/ImageServer', 42.1525, 42.4935),
    'lake1946': (1946, 'image', ISGS + 'IL_Lake_1946/ImageServer', 42.1525, 42.4935),
    'lake1961': (1961, 'image', ISGS + 'IL_Lake_1961/ImageServer', 42.1525, 42.4935),
    'kenosha1937': (1937, 'tiles', 'https://tiles.arcgis.com/tiles/DRYt3fps0uMvIxeE/arcgis/rest/services/Kenosha_1937_Imagery/MapServer', 42.4920, 42.5880),
    # not a photograph: the Sanborn fire-insurance map of Racine, 1933, as the city serves it (buildings coloured by material); kept in colour
    'racine1933': (1933, 'rgb', 'https://gis.cityofracine.org/arcgis/rest/services/Sanborn/Sanborn_1933/ImageServer', 42.6690, 42.8420),
    'mke1937': (1937, 'image', MKE + 'aerial_1937/ImageServer', 42.8415, 43.06),
    'mke1951': (1951, 'image', MKE + 'aerial_1951/ImageServer', 42.8415, 43.06),
    'mke1956': (1956, 'image', MKE + 'aerial_1956/ImageServer', 42.8415, 43.06),
}
def merc(lat, lon): return RE * np.radians(lon), RE * np.log(np.tan(np.pi / 4 + np.radians(lat) / 2))
def unmerc(X, Y): return np.degrees(2 * np.arctan(np.exp(Y / RE)) - np.pi / 2), np.degrees(X / RE)
def tile_of(lat, lon):
    X, Y = merc(lat, lon); return int(math.floor(X / T)), int(math.floor(Y / T))
def path(src, i, j): return os.path.join(AIR, src, '%d_%d.jpg' % (i, j))

_cache = {}
def tile(src, i, j):
    k = (src, i, j)
    if k not in _cache:
        if len(_cache) > 60: _cache.clear()
        p = path(src, i, j)
        if os.path.exists(p) and os.path.getsize(p) > 2000:
            from PIL import Image
            _cache[k] = np.asarray(Image.open(p).convert('L'), dtype=np.float32)
        else: _cache[k] = None
    return _cache[k]
def tile_rgb(src, i, j):
    p = path(src, i, j)
    if not (os.path.exists(p) and os.path.getsize(p) > 2000): return None
    from PIL import Image
    return np.asarray(Image.open(p).convert('RGB'))
def pixel(lat, lon):
    """Global pixel coordinates on the tile grid (x east, y south)."""
    X, Y = merc(lat, lon); return X / T * N, -Y / T * N
def window(src, lat, lon, hw):
    """A square patch of 2*hw pixels about a point, NaN where no tile is on disk; and its origin in global pixels."""
    gx, gy = pixel(lat, lon); x0, y0 = int(round(gx)) - hw, int(round(gy)) - hw
    out = np.full((2 * hw, 2 * hw), np.nan, np.float32)
    for i in range(x0 // N, (x0 + 2 * hw - 1) // N + 1):
        for jj in range(y0 // N, (y0 + 2 * hw - 1) // N + 1):          # jj: row counted southward; the tile's j is -(jj + 1)
            t = tile(src, i, -(jj + 1))
            if t is None: continue
            a0, a1 = max(x0, i * N), min(x0 + 2 * hw, (i + 1) * N); b0, b1 = max(y0, jj * N), min(y0 + 2 * hw, (jj + 1) * N)
            if a1 > a0 and b1 > b0: out[b0 - y0:b1 - y0, a0 - x0:a1 - x0] = t[b0 - jj * N:b1 - jj * N, a0 - i * N:a1 - i * N]
    return out, x0, y0

def reach_at(s, howard):
    """How far from the line the scene takes buildings (tools/build_scene.py: 520 m in the city,
    1000 m where the 'L' turns its right angles at 7.9 to 9.3 miles, 840 m north of Howard Street)."""
    return 840.0 if s >= howard else 1000.0 if 12700.0 <= s <= 14950.0 else 520.0
def wanted():
    """Tiles the scene's strip needs: any holding a building today's map or the records offer
    (kept or dropped), and their neighbours, within the scene's reach of the line."""
    from scipy.spatial import cKDTree
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); line = np.load(os.path.join(ROOT, 'build/route_line.npy'))
    cos = math.cos(math.radians(meta['lat0'])); tree = cKDTree(line)
    def proj(lat, lon): return np.column_stack([np.radians(lon - meta['lon0']) * meta['RN'] * cos, -np.radians(lat - meta['lat0']) * meta['RM']])
    rows = list(csv.DictReader(open(os.path.join(ROOT, 'data/howard_dempster_buildings.csv'))))
    ll = np.array([[float(r['lat']), float(r['lon'])] for r in rows])
    X, Y = merc(ll[:, 0], ll[:, 1]); have = set(zip(np.floor(X / T).astype(int), np.floor(Y / T).astype(int)))
    out = set()
    for (i, j) in have:
        for di in (-1, 0, 1):
            for dj in (-1, 0, 1):
                la, lo = unmerc((i + di + 0.5) * T, (j + dj + 0.5) * T)
                d, k = tree.query(proj(np.array([la]), np.array([lo]))[0])
                reach = reach_at(k * meta['step'], meta['howard'])
                if d < reach + 380: out.add((i + di, j + dj))
    # (and those of the ground beyond the two bends of the 'L', which a train looks straight out over: tools/view_ground.py)
    import view_ground
    there = view_ground.tester(lambda la, lo: proj(np.array([la]), np.array([lo]))[0]); q = view_ground.box(); (x0, y0), (x1, y1) = merc(q[0], q[1]), merc(q[2], q[3])
    for i in range(int(x0 // T), int(x1 // T) + 1):
        for j in range(int(y0 // T), int(y1 // T) + 1):
            la, lo = unmerc((i + np.array([0, 1, 0, 1, 0.5])) * T, (j + np.array([0, 0, 1, 1, 0.5])) * T)
            if there(proj(la, lo)).any(): out.add((i, j))
    return sorted(out)

def fetch_one(src, i, j):
    year, kind, url, la0, la1 = SOURCES[src]; p = path(src, i, j)
    if os.path.exists(p) and os.path.getsize(p) > 2000: return 'have'
    la, lo = unmerc((i + 0.5) * T, (j + 0.5) * T)
    if not (la0 - 0.004 < la < la1 + 0.004): return 'out'
    os.makedirs(os.path.dirname(p), exist_ok=True)
    def get(u):
        r = subprocess.run(['curl', '-sS', '-m', '120', '--retry', '2', '-A', 'research-script/1.0', u], capture_output=True)
        return r.stdout if r.returncode == 0 else b''
    from PIL import Image
    if kind in ('image', 'rgb'):
        b = get('%s/exportImage?bbox=%.2f,%.2f,%.2f,%.2f&bboxSR=3857&imageSR=3857&size=%d,%d&format=jpg&interpolation=RSP_BilinearInterpolation&f=image' % (url, i * T, j * T, (i + 1) * T, (j + 1) * T, N, N))
        try: im = Image.open(io.BytesIO(b)).convert('L' if kind == 'image' else 'RGB')
        except Exception: return 'fail'
    else:                                                     # a tile cache: mosaic level 17 and cut our square from it
        Z = 17; S = 2 * math.pi * RE / 2 ** Z; O = math.pi * RE
        c0, c1 = int((i * T + O) // S), int(((i + 1) * T + O - 1e-6) // S); r0, r1 = int((O - (j + 1) * T) // S), int((O - j * T - 1e-6) // S)
        mos = Image.new('L', ((c1 - c0 + 1) * 256, (r1 - r0 + 1) * 256)); got = 0
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                b = get('%s/tile/%d/%d/%d' % (url, Z, r, c))
                try: mos.paste(Image.open(io.BytesIO(b)).convert('L'), ((c - c0) * 256, (r - r0) * 256)); got += 1
                except Exception: pass
        if not got: return 'empty'
        px = 256 / S; x0 = (i * T + O - c0 * S) * px; y0 = (O - (j + 1) * T - r0 * S) * px
        im = mos.crop((int(round(x0)), int(round(y0)), int(round(x0 + T * px)), int(round(y0 + T * px)))).resize((N, N), Image.BICUBIC)
    a = np.asarray(im)
    if a.std() < 2.0 or (a < 4).mean() > 0.97 or (a > 251).mean() > 0.97: return 'empty'      # outside the mosaic
    if kind == 'rgb' and (a.max(-1) < 8).mean() > 0.985: return 'empty'
    im.save(p, quality=88); return 'new'

if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'list'
    if cmd == 'fetch':
        from concurrent.futures import ThreadPoolExecutor
        srcs = sys.argv[2:] or list(SOURCES); want = wanted(); print('tiles in the strip:', len(want), flush=True)
        for src in srcs:
            with ThreadPoolExecutor(3) as ex: res = list(ex.map(lambda ij: fetch_one(src, *ij), want))
            print(src, {k: res.count(k) for k in sorted(set(res))}, flush=True)
    else:
        for src in SOURCES:
            fs = glob.glob(os.path.join(AIR, src, '*.jpg')); print('%-12s %4d tiles %6.1f MB' % (src, len(fs), sum(os.path.getsize(f) for f in fs) / 1e6))
