#!/usr/bin/env python3
"""Build the Howard Street - Dempster Street route data.

Inputs
  data/raw/osm_relation_2400823.osm   OpenStreetMap relation "CTA Yellow Line:
                                      Howard -> Dempster-Skokie" (ODbL), fetched with
                                      --fetch from api.openstreetmap.org
  a USGS 3DEP elevation raster         (public domain), fetched with --fetch from the
                                      3DEPElevation ImageServer into build/dem.tif
Outputs
  src/gen/route_howard_dempster.cpp   the table the simulator compiles in
  build/route_profile.csv             the same, for plotting and checking

Coordinates: local tangent plane at the Howard stop node. x = east, z = south
(so north is -z), y = height above the NAVD88 datum in metres.
"""
import sys, os, math, urllib.request, xml.etree.ElementTree as ET
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OSM = os.path.join(ROOT, 'data/raw/osm_relation_2400823.osm')
DEM = os.path.join(ROOT, 'build/dem2.tif')
BBOX = (-87.780, 42.004, -87.650, 42.076)       # lon0, lat0, lon1, lat1
EXT = os.path.join(ROOT, 'data/raw/extension_dempster_harmswoods.csv')
DEM_W, DEM_H = 5200, 2880                       # about 2.1 m x 2.8 m cells; same shape in degrees as the area, or the server shifts it
GRID = 25.0                                     # spacing of the wide ground grid, m
GRID_MARGIN = 1200.0                            # how far the grid reaches beyond the track
STEP = 5.0                                      # station spacing along the track, m
OFFS = [-40, -25, -14, -8, 8, 14, 25, 40]      # lateral, + = right; beyond this the wide grid takes over

def fetch():
    os.makedirs(os.path.dirname(DEM), exist_ok=True)
    urllib.request.urlretrieve('https://api.openstreetmap.org/api/0.6/relation/2400823/full', OSM)
    mid = (BBOX[0] + BBOX[2]) / 2
    for k, (a, b) in enumerate([(BBOX[0], mid), (mid, BBOX[2])]):
        url = ('https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage'
               '?bbox=%f,%f,%f,%f&bboxSR=4326&imageSR=4326&size=%d,%d&format=tiff&pixelType=F32'
               '&interpolation=RSP_BilinearInterpolation&f=image' % (a, BBOX[1], b, BBOX[3], DEM_W // 2, DEM_H))
        urllib.request.urlretrieve(url, DEM.replace('.tif', '_%d.tif' % k))

def load_osm():
    r = ET.parse(OSM).getroot()
    nodes = {n.get('id'): (float(n.get('lat')), float(n.get('lon')),
                           {t.get('k'): t.get('v') for t in n.findall('tag')}) for n in r.findall('node')}
    ways = {w.get('id'): ([x.get('ref') for x in w.findall('nd')],
                          {t.get('k'): t.get('v') for t in w.findall('tag')}) for w in r.findall('way')}
    rel = [x for x in r.findall('relation') if x.get('id') == '2400823'][0]
    chain, spans, stops = [], [], []
    for m in rel.findall('member'):
        if m.get('type') == 'node' and m.get('role', '').startswith('stop'):
            n = nodes[m.get('ref')]
            stops.append((n[2].get('name', '?'), m.get('ref')))
        if m.get('type') != 'way':
            continue
        nd, tags = ways[m.get('ref')]
        if tags.get('railway') != 'subway':
            continue
        if chain and chain[-1] != nd[0]:
            if chain[-1] == nd[-1]:
                nd = nd[::-1]
            else:
                raise SystemExit('route ways do not join at way ' + m.get('ref'))
        a = len(chain) - 1 if chain else 0
        chain += nd[1:] if chain else nd
        kind = 'bridge' if tags.get('bridge') else 'tunnel' if tags.get('tunnel') else None
        if kind:
            spans.append((kind, a, len(chain) - 1))
    return nodes, chain, spans, stops

def main():
    if '--fetch' in sys.argv:
        fetch()
    nodes, chain, spans, stops = load_osm()
    lat0, lon0 = nodes[chain[0]][0], nodes[chain[0]][1]
    # WGS84 radii of curvature at the origin: local tangent plane, good to centimetres over 10 km
    a, e2 = 6378137.0, 6.69437999014e-3
    sl = math.sin(math.radians(lat0))
    RN = a / math.sqrt(1 - e2 * sl * sl)
    RM = a * (1 - e2) / (1 - e2 * sl * sl) ** 1.5
    def enu(lat, lon):
        return ((math.radians(lon - lon0)) * RN * math.cos(math.radians(lat0)),
                (math.radians(lat - lat0)) * RM)
    P = [enu(nodes[i][0], nodes[i][1]) for i in chain]                 # east, north
    ext = [tuple(map(float, l.split(','))) for l in open(EXT) if l[0].isdigit()]
    P = np.array(P + [enu(la, lo) for la, lo in ext])                  # on beyond the end of today's line

    # centripetal Catmull-Rom through the map nodes, sampled densely
    def cr(p0, p1, p2, p3, n):
        def tj(ti, pa, pb): return ti + max(np.linalg.norm(pb - pa), 1e-6) ** 0.5
        t0 = 0.0; t1 = tj(t0, p0, p1); t2 = tj(t1, p1, p2); t3 = tj(t2, p2, p3)
        out = []
        for t in np.linspace(t1, t2, n, endpoint=False):
            A1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1
            A2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2
            A3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            B1 = (t2 - t) / (t2 - t0) * A1 + (t - t0) / (t2 - t0) * A2
            B2 = (t3 - t) / (t3 - t1) * A2 + (t - t1) / (t3 - t1) * A3
            out.append((t2 - t) / (t2 - t1) * B1 + (t - t1) / (t2 - t1) * B2)
        return out
    ext = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]])
    dense, node_at = [], []
    for i in range(len(P) - 1):
        node_at.append(len(dense))
        seg = np.linalg.norm(P[i + 1] - P[i])
        dense += cr(ext[i], ext[i + 1], ext[i + 2], ext[i + 3], max(2, int(seg / 0.5)))
    node_at.append(len(dense)); dense.append(P[-1]); dense = np.array(dense)
    sd = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(dense, axis=0), axis=1))])
    node_s = sd[node_at]

    # resample at even spacing, then relax the kinks the map's straight chords leave.
    # Gaussian of sigma 12 m along the track: pulls a 300 m radius curve inward by ~0.25 m.
    def resample(pts):
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))])
        n = int(s[-1] // STEP) + 1
        t = np.arange(n) * STEP
        return np.stack([np.interp(t, s, pts[:, 0]), np.interp(t, s, pts[:, 1])], axis=1), s[-1]
    line, _ = resample(dense)
    k = np.exp(-0.5 * (np.arange(-8, 9) * STEP / 12.0) ** 2); k /= k.sum()
    pad = 8
    for _ in range(1):
        lo = line[0] + (line[0] - line[1])[None, :] * np.arange(pad, 0, -1)[:, None]
        hi = line[-1] + (line[-1] - line[-2])[None, :] * np.arange(1, pad + 1)[:, None]
        q = np.vstack([lo, line, hi])
        line = np.stack([np.convolve(q[:, 0], k, 'valid'), np.convolve(q[:, 1], k, 'valid')], axis=1)
    line, length = resample(line)
    n = len(line)
    S = np.arange(n) * STEP
    scale = (n - 1) * STEP / node_s[-1]          # map-node distances onto the smoothed line
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]
    right = np.stack([tan[:, 1], -tan[:, 0]], axis=1)          # east,north: right of travel

    # elevation raster
    halves = [DEM.replace('.tif', '_%d.tif' % k) for k in (0, 1)]         # fetched in two halves, west then east
    dem = np.hstack([np.array(Image.open(h)) for h in halves]).astype(np.float64)
    def height(en):
        lon = lon0 + np.degrees(en[..., 0] / (RN * math.cos(math.radians(lat0))))
        lat = lat0 + np.degrees(en[..., 1] / RM)
        fx = (lon - BBOX[0]) / (BBOX[2] - BBOX[0]) * DEM_W - 0.5
        fy = (BBOX[3] - lat) / (BBOX[3] - BBOX[1]) * DEM_H - 0.5
        x0 = np.clip(np.floor(fx).astype(int), 0, DEM_W - 2); y0 = np.clip(np.floor(fy).astype(int), 0, DEM_H - 2)
        u = np.clip(fx - x0, 0, 1); v = np.clip(fy - y0, 0, 1)
        return (dem[y0, x0] * (1 - u) * (1 - v) + dem[y0, x0 + 1] * u * (1 - v) +
                dem[y0 + 1, x0] * (1 - u) * v + dem[y0 + 1, x0 + 1] * u * v)
    # centre-line ground: median over a 3 m wide, 5 m long patch
    patch = [height(line + right * o + tan * f) for o in (-1.5, 0, 1.5) for f in (-2, 0, 2)]
    raw = np.median(np.array(patch), axis=0)

    # bridges: bare-earth data shows the road or water underneath. Bridge the gap linearly.
    span_s = [(kind, node_s[a] * scale, node_s[b] * scale) for kind, a, b in spans]
    rail = raw.copy()
    masked = np.zeros(n, bool)
    for kind, s0, s1 in span_s:
        if kind != 'bridge':
            continue
        m = (S > s0 - 20) & (S < s1 + 20)
        masked |= m
    idx = np.arange(n)
    rail[masked] = np.interp(idx[masked], idx[~masked], raw[~masked])
    # the map does not tag every underpass; catch remaining sharp pits the same way
    for _ in range(3):
        med = np.array([np.median(rail[max(0, i - 20):i + 21]) for i in range(n)])
        pit = rail < med - 1.2
        if not pit.any(): break
        pit = np.convolve(pit, np.ones(7), 'same') > 0
        rail[pit] = np.interp(idx[pit], idx[~pit], rail[~pit])
        masked |= pit
    # vertical curves: Gaussian, sigma 40 m
    kv = np.exp(-0.5 * (np.arange(-24, 25) * STEP / 40.0) ** 2); kv /= kv.sum()
    q = np.concatenate([np.full(24, rail[0]), rail, np.full(24, rail[-1])])
    rail = np.convolve(q, kv, 'valid') + 0.55          # ballast, ties and rail above the formation
    grade = np.gradient(rail, STEP)

    # ground either side
    ground = np.stack([np.median(np.array([height(line + right * o + tan * f) for f in (-2, 0, 2)]), axis=0)
                       for o in OFFS], axis=1)

    # the wide ground grid: median of a 16 m patch at each node, decimetres above a base
    gx0 = math.floor((line[:, 0].min() - GRID_MARGIN) / GRID) * GRID; gz0 = math.floor((-line[:, 1].max() - GRID_MARGIN) / GRID) * GRID
    gnx = int((line[:, 0].max() + GRID_MARGIN - gx0) / GRID) + 2; gnz = int((-line[:, 1].min() + GRID_MARGIN - gz0) / GRID) + 2
    X, Z = np.meshgrid(gx0 + np.arange(gnx) * GRID, gz0 + np.arange(gnz) * GRID)
    samples = [height(np.stack([X + ox, -(Z + oz)], axis=-1)) for ox in (-8, 0, 8) for oz in (-8, 0, 8)]
    grid = np.median(np.array(samples), axis=0)
    gbase = float(np.floor(grid.min()))
    gq = np.round((grid - gbase) * 10).astype(int)
    assert gq.max() < 32000

    stop_s = []
    for name, ref in stops:
        p = np.array(enu(nodes[ref][0], nodes[ref][1]))
        stop_s.append((name, float(S[np.argmin(np.linalg.norm(line - p, axis=1))])))
    stop_s = [s for s in stop_s if s[0] != 'Oakton-Skokie'] + [('Harmswoods', float(S[-1]))]      # stations of 1950

    os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    with open(os.path.join(ROOT, 'build/route_profile.csv'), 'w') as f:
        f.write('s,east,north,rail,raw_ground,masked,grade_permille\n')
        for i in range(n):
            f.write('%.1f,%.3f,%.3f,%.3f,%.3f,%d,%.2f\n' % (S[i], line[i, 0], line[i, 1], rail[i], raw[i], masked[i], grade[i] * 1000))
    with open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp'), 'w') as f:
        f.write('// GENERATED by tools/build_route.py - do not edit.\n'
                '// Alignment: (c) OpenStreetMap contributors, ODbL 1.0 (relation 2400823).\n'
                '// Heights: USGS 3D Elevation Program, public domain.\n'
                '#include "../route.h"\n\n')
        f.write('static const double pts[] = {\n')
        for i in range(n):
            f.write('  %.3f, %.3f, %.3f,\n' % (line[i, 0], rail[i], -line[i, 1]))
        f.write('};\nstatic const float offs[] = {' + ', '.join('%d' % o for o in OFFS) + '};\n')
        f.write('static const float ground[] = {\n')
        for i in range(n):
            f.write('  ' + ', '.join('%.2f' % g for g in ground[i]) + ',\n')
        f.write('};\nstatic const short grid[] = {\n')
        for j in range(gnz):
            f.write('  ' + ','.join(str(v) for v in gq[j]) + ',\n')
        f.write('};\nstatic const RouteSpan spans[] = {\n')
        for kind, s0, s1 in span_s:
            f.write('  { %.1f, %.1f, %s },\n' % (s0, s1, 'SPAN_BRIDGE' if kind == 'bridge' else 'SPAN_UNDERPASS'))
        f.write('};\nstatic const RouteStop stops[] = {\n')
        for name, s in stop_s:
            f.write('  { "%s", %.1f },\n' % (name, s))
        f.write('};\n\nextern const RouteData route_howard_dempster = {\n'
                '  "Howard Street - Dempster Street", %.9f, %.9f, %.1f, %d, pts,\n'
                '  %d, offs, ground, %d, spans, %d, stops,\n  %.1f, %.1f, %.1f, %d, %d, %.1f, grid\n};\n'
                % (lat0, lon0, STEP, n, len(OFFS), len(span_s), len(stop_s), gx0, gz0, GRID, gnx, gnz, gbase))
    import json
    json.dump({'lat0': lat0, 'lon0': lon0, 'RN': RN, 'RM': RM, 'step': STEP}, open(os.path.join(ROOT, 'build/route_meta.json'), 'w'))
    np.save(os.path.join(ROOT, 'build/route_line.npy'), np.column_stack([line[:, 0], -line[:, 1]]))
    print('length %.0f m (map %.0f m), %d stations' % ((n - 1) * STEP, node_s[-1], n))
    print('rail height %.1f .. %.1f m, steepest grade %.1f permille' % (rail.min(), rail.max(), abs(grade).max() * 1000))
    print('spans', [(k, round(a), round(b)) for k, a, b in span_s]); print('stops', stop_s)
    hd = np.unwrap(np.arctan2(tan[:, 0], tan[:, 1])); curv = np.abs(np.gradient(hd, STEP))
    print('tightest radius %.0f m at s=%.0f' % (1 / curv.max(), S[curv.argmax()]))
    print('masked stations', int(masked.sum()))

main()
