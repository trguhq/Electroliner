#!/usr/bin/env python3
"""The land between our lines' own ground and Lake Michigan, as far as its edge of June 1950, and the land on the line's other side, two miles of it from Howard Street on and in Chicago as far as a mile past Kimball Avenue:
src/gen/shore_land.cpp, out of data/shore_1950.json, data/lakefront_1950.json, the survey's heights and the wide grid (src/gen/route_howard_dempster.cpp).

usage: python3 tools/shore_land.py           (half a minute; `heights` fetches the survey's heights into build/hills first, 30 MB)

The wide grid reaches 1,250 m and a little more from the track. What lies beyond it, to the lake, is kept here on the same net of 25 m (numbered from the grid's own first corner): which corners are land, how high, in fifths of a
metre (or, kind 3, as high as the ground has it there that a line or the far city keeps: src/route.h, grid_at), and where between two corners the water's edge runs. In the south it ends with the main line's own ground, by
58th Street, and eases into the plain before that. To the west it goes over, from two miles past the track on, and in Chicago from a mile past Kimball Avenue on (KIMBALL), into the great plain, which lies as high there as the
land does on the average (SHORE_PLAIN: where it begins and how high it is, every 200 m).
The heights are the survey's of today (USGS 3DEP, public domain). Taken out of them: landfills and heaps of ash (HEAPS), pits (every hollow without an outlet that is 3 m deep and more), roads' and railroads' narrow banks, and west of
the line in Chicago every cutting up to 160 m wide (the expressways of 1955 to 1964). Where the lake has taken land since 1950, and where the survey has the water's level, the land is a low beach [ASSUMED].
The rivers, canals and lagoons of Chicago's west side that no line's scene has (`waters` in the data) go into the table as outlines with their levels: src/world.cpp, water_setup, cuts them into the land as it does the scenes' own."""
import heapq, json, math, os, re, subprocess, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import one_ground
from scipy import ndimage as nd
from scipy.spatial import cKDTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D = os.path.join(ROOT, 'build/hills/')
LAKE = 175.45                                                   # the lake's surface as it is drawn (src/world.h, LAKE_SURFACE + 0.05)
STEP, REACH = 25.0, 1250 + 0.71 * 400                           # (src/world.cpp: a tile of the wide ground is drawn where its middle lies within this of the track)
BAND, EASE, FLAT = 3219.0, 1100.0, 600.0                        # two miles: so far from the track the land to the west is whole; over the next EASE metres its rises and hollows ease off into the great plain, and FLAT metres more lie level under that one's edge
SOUTH_W = 1000.0                                                # ... and so far south (Howard Street is at 53), easing off there as well
NORTH, WEST = -117400.0, -21575.0                               # past Milwaukee's terminal it runs on to here whole
PLAIN_TOP, PLAIN_LOW, UNDER = 179.4, 174.9, 0.3                 # (src/sim.cpp: the great plain south of Howard Street, and north of the land); the land's last edge lies so much under it
PLAIN_Z, PLAIN_STEP, PLAIN_N = -119025.0, 200.0, 724            # the rows that SHORE_PLAIN has, from the first on
BY_LINE = 450.0
KIMBALL = -4910.0                                               # in Chicago it is whole as far west as this: a mile past Kimball Avenue (the owner, 2 January 2027: "fill everything until a mile west of kimball")
SOUTH, RIVER, END = 11425.0, 14775.0, 25275.0                   # from North Avenue to the river's mouth the lakefront has ground of its own (tools/lakefront.py), which holds there as another line's does; and the last row of the wide grid
EAST = 8225.0                                                   # (the lake begins west of this in every row)
HEAPS = [(-12652, -90809), (-13093, -91938), (-13642, -92506), (-14373, -91808), (-13924, -90775), (-12514, -90434), (-13509, -91499), (-14262, -98462), (-14196, -95158), (-11500, -40046), (-11242, -40175), (-11464, -40882),
         (-18548, -111923), (-10792, -83647), (-6697, -8826),
         (-16754, -51521), (-17918, -51956), (-15630, -76486), (-11798, -10089), (-11212, -8002), (-18762, -58188), (-18833, -57799), (-18888, -30698),      # (the second row and these: west of the line)
         (-3075, 20850), (-5550, 20600), (-1850, 20725), (-775, 20275), (2175, 19175), (2075, 19625)]      # (by the canal; and the park of 2009 on the old Stearns quarry)


def fetch():
    """the survey's heights in cells of 25 m: eight strips from Howard Street to north of Milwaukee, Chicago's lakefront, and its west side"""
    m = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(m['lat0'])); lat = lambda z: m['lat0'] - math.degrees(z / m['RM']); lon = lambda x: m['lon0'] + math.degrees(x / (m['RN'] * cl))
    os.makedirs(D, exist_ok=True)
    for name, x0, z0, w, h in [('h%d' % k, -28000, -122000 + k * 626 * 25, 1280, 626) for k in range(8)] + [('south', 0, 3200, 224, 352), ('south2', 2000, 12000, 280, 556), ('west', -8000, 3200, 400, 908)]:
        u = 'https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage?bbox=%.7f,%.7f,%.7f,%.7f&bboxSR=4326&imageSR=4326&size=%d,%d&adjustAspectRatio=false&format=tiff&pixelType=F32&interpolation=RSP_BilinearInterpolation&f=image' % (
            lon(x0), lat(z0 + h * 25), lon(x0 + w * 25), lat(z0), w, h)
        subprocess.run(['curl', '-sSf', '-m', '300', '--retry', '3', '-o', D + name + '.tif', u], check=True)


def traced(data):
    """the lake's edge in one line from north of Milwaukee to 58th Street, with the lakefront's own between North Avenue and the river's mouth (data/lakefront_1950.json), and that one's beaches"""
    import lakefront
    s = lakefront.load()['shore']; edge = [(e['kind'], lakefront.proj(e['pts'])) for e in s['edge']]; mid = np.vstack([q for _, q in edge] + [lakefront.proj(s['inland'])[:3]]); a, b = np.array(data['shore'], float), np.array(data['shore_south'], float)
    return np.vstack([a[a[:, 1] < mid[0, 1]], mid, b]), [q for k, q in edge if k == 'beach']


def grid():
    t = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read(); ints = lambda n: np.array([int(k) for k in re.findall(r'-?\d+', re.search(n + r'\[\]\s*=\s*\{(.*?)\}', t, re.S).group(1))])
    g, g0, gn = ints('short grid'), ints('grow0'), ints('grown'); r = re.search(r'\n  (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d+), ([\d.]+), grid', t[t.rindex('const RouteData route_'):]); x0, z0, step, nx, nz, base = [float(q) for q in r.groups()]
    a = np.full((int(nz), int(nx)), np.nan, np.float32); off = np.r_[0, np.cumsum(gn)]
    for j in range(int(nz)): a[j, g0[j]:g0[j] + gn[j]] = g[off[j]:off[j + 1]] * 0.1 + base
    p = re.search(r'static const double pts\[\] = \{(.*?)\n\};', t, re.S); line = np.array([float(q) for q in re.findall(r'-?\d+\.?\d*', p.group(1))]).reshape(-1, 3)[:, [0, 2]]
    return a, x0, z0, line


def far_net(X, Z, own):
    """how high the far city's ground lies at the corners that the lines' files have not (src/route.cpp, far_ground_at, as grid_at asks it): its nets, and which corners take their height from one: west of what a row holds, about
    Riverview Park, and on the lakefront from North Avenue to the river's mouth, where the net goes before the row's"""
    out = np.full(X.shape, np.nan, np.float32); west = np.isnan(own) & ~(np.cumsum(~np.isnan(own), 1) > 0)
    for f in ('far_ravenswood', 'far_city', 'lakefront'):
        t = open(os.path.join(ROOT, 'src/gen/%s.cpp' % f)).read(); q = np.array([int(v) for v in re.search(r'short level\[\] = \{(.*?)\};', t, re.S).group(1).split(',') if v.strip()], float)
        x0, z0, step, nx, nz, over = re.search(r'\{(-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d+), level, \w+, (true|false)', t).groups(); x0, z0, step, nx, nz = float(x0), float(z0), float(step), int(nx), int(nz); q = q.reshape(nz, nx)
        fx, fz = (X - x0) / step, (Z - z0) / step; i, j = np.clip(fx, 0, nx - 1.001).astype(int), np.clip(fz, 0, nz - 1.001).astype(int); u, v = np.clip(fx, 0, nx - 1) - i, fz - j; c = [q[j, i], q[j, i + 1], q[j + 1, i], q[j + 1, i + 1]]
        h = ((c[0] * (1 - u) + c[1] * u) * (1 - v) + (c[2] * (1 - u) + c[3] * u) * v) * 0.1; at = (fx >= 0) & (fz >= 0) & (fz <= nz - 1)
        if over == 'true': node = np.where(v >= .5, np.where(u >= .5, c[3], c[2]), np.where(u >= .5, c[1], c[0])); h = np.where(np.min(c, 0) > 0, h, node * 0.1); at &= h > 0; here = at & (Z >= SOUTH) & (Z <= RIVER); lake = here
        else: at &= fx <= nx - 1; here = at & west & np.isnan(out)
        out = np.where(here, h, out)
    return out, lake


def side_rails():
    """the points of the other railroads' tracks (x, z, height of the rails), but for those in tunnels"""
    t = open(os.path.join(ROOT, 'src/gen/branches.cpp')).read(); i = t.index('BRANCH_RAILS_MAIN[] = {'); a = np.array([[float(v) for v in q] for q in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, -?\d+, -?\d+, (\d+)\}', t[i:t.index('\n};', i)])])
    return a[(a[:, 3].astype(int) & 8192) == 0, :3]


def inside(shore, x, z):
    """is a place on the land side of the shore (the lake lies east of it), and in none of the ponds: by how many times the lines pass east of it along its row"""
    out = np.zeros(x.shape, bool); xs = x[0]; zs = z[:, 0]; a, b = np.vstack([q[:-1] for q in shore]), np.vstack([q[1:] for q in shore]); lo, hi = np.minimum(a[:, 1], b[:, 1]), np.maximum(a[:, 1], b[:, 1])
    order = np.argsort(lo); lo, hi, a, b = lo[order], hi[order], a[order], b[order]; top = np.maximum.accumulate(hi)
    for j, zz in enumerate(zs):
        n = np.searchsorted(lo, zz, 'right'); k0 = np.searchsorted(top, zz, 'right'); k = np.arange(k0, n); k = k[hi[k] > zz]
        if len(k): at = a[k, 0] + (zz - a[k, 1]) * (b[k, 0] - a[k, 0]) / (b[k, 1] - a[k, 1]); out[j] = (at[None, :] > xs[:, None]).sum(1) % 2 == 1
    return out


def dense(p, step=4.0):
    out = []
    for a, b in zip(p[:-1], p[1:]): n = max(1, int(np.hypot(*(b - a)) / step)); out.append(a + (b - a) * np.arange(n)[:, None] / n)
    return np.vstack(out + [p[-1:]])


def smooth(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)


def fill(h, hole):
    """a surface over its holes, from what lies round them: coarse first, then finer"""
    out = np.where(hole, 0, h); w = (~hole).astype(np.float32); got = np.where(hole, np.nan, h)
    for s in (2, 5, 12, 30, 80):
        a, b = nd.gaussian_filter(out.astype(np.float32), s), nd.gaussian_filter(w, s); k = np.isnan(got) & (b > 0.02); got[k] = (a / np.maximum(b, 1e-6))[k]
    got = np.where(np.isnan(got), LAKE + 2, got)
    for _ in range(60): q = nd.uniform_filter(got, 3); got = np.where(hole, q, got)
    return got


def hollows(h):
    """how deep each place lies in a hollow without an outlet"""
    H, W = h.shape; f = np.full_like(h, np.inf); q = []; seen = np.zeros((H, W), bool)
    for j in range(H): q += [(h[j, 0], j, 0), (h[j, W - 1], j, W - 1)]
    for i in range(W): q += [(h[0, i], 0, i), (h[H - 1, i], H - 1, i)]
    heapq.heapify(q)
    while q:
        v, j, i = heapq.heappop(q)
        if seen[j, i]: continue
        seen[j, i] = True; f[j, i] = v
        for b, c in ((j + 1, i), (j - 1, i), (j, i + 1), (j, i - 1)):
            if 0 <= b < H and 0 <= c < W and not seen[b, c]: heapq.heappush(q, (max(v, h[b, c]), b, c))
    return f - h


def main():
    from PIL import Image
    G, x0, z0, line = grid(); data = json.load(open(os.path.join(ROOT, 'data/shore_1950.json'))); line50, strands = traced(data); shore = [line50] + [np.array(p['ring'] + p['ring'][:1], float) for p in data['ponds']]
    # the net: the wide grid's own corners, numbered from its first, and on past its edges
    i0, i1, j0, j1 = int((line[:, 0].min() - BAND - EASE - FLAT - x0) / STEP) - 2, int((EAST - x0) / STEP), int((NORTH - EASE - z0) / STEP) - 2, int((END - z0) / STEP); X, Z = np.meshgrid(x0 + np.arange(i0, i1 + 1) * STEP, z0 + np.arange(j0, j1 + 1) * STEP); S = X.shape
    dry = inside(shore, X, Z); tree = cKDTree(np.vstack([dense(q) for q in shore])); near = tree.query(np.stack([X.ravel(), Z.ravel()], 1), distance_upper_bound=3000, workers=3)[0].reshape(S); near = np.minimum(near, 3000)
    # today's heights
    raw = np.full((5916, 1480), np.nan, np.float32); raw[:5008, :1280] = np.vstack([np.array(Image.open(D + 'h%d.tif' % k)) for k in range(8)]); raw[5008:, :] = np.nan; s = np.array(Image.open(D + 'south.tif')); raw[5008:5360, 1120:1320] = s[:, :200]; raw[5360:, 1200:] = np.array(Image.open(D + 'south2.tif')); raw[5008:, 800:1200] = np.array(Image.open(D + 'west.tif'))
    at = [(Z + 122000) / 25 - .5, (X + 28000) / 25 - .5]; bad = np.isnan(raw); h = nd.map_coordinates(np.where(bad, LAKE, raw), at, order=1, mode='nearest').astype(np.float32)
    level = np.where(Z < -69000, 176.95, np.where(Z < -39800, 175.9, 175.3)) + 0.45; hole = ~dry | (h < level)                                  # (the lake's level in each county's survey)
    beach = LAKE + 0.45 + np.minimum(near * 0.02, 1.4); g = np.where(hole, beach, h)
    # hollows of later years, and heaps
    c = g[::2, ::2].astype(np.float64); deep = hollows(c); deep[deep < 3] = 0; g = g + nd.map_coordinates(deep, np.mgrid[0:S[0], 0:S[1]] / 2.0, order=1, mode='nearest') * (deep.max() > 0); print('hollows filled: %d ha' % ((deep > 0).sum() * 0.25))
    c = nd.gaussian_filter(g[::2, ::2], 0.5); r = 9; disc = np.hypot(*np.mgrid[-r:r + 1, -r:r + 1]) <= r; up = c - nd.grey_opening(c, footprint=disc); lab, n = nd.label(up > 2.5); heap = np.zeros(c.shape, bool); J, I = np.mgrid[0:c.shape[0], 0:c.shape[1]]
    for x, z in HEAPS:
        u, v = int(round((z - Z[0, 0]) / 50)), int(round((x - X[0, 0]) / 50)); k = lab[max(0, u - 4):u + 5, max(0, v - 4):v + 5]; k = k[k > 0]
        if len(k): heap |= (lab == np.bincount(k).argmax()) & (np.hypot(J - u, I - v) < 16)
    heap = nd.binary_dilation(heap, iterations=2); big = np.kron(heap, np.ones((2, 2), bool))[:S[0], :S[1]] & dry; g = fill(g, big); print('heaps: %d ha' % (big.sum() * 0.0625))
    # the narrow banks of roads and railroads, but for the ravines and the bluffs by the lake; and all of it a little smoother
    disc = np.hypot(*np.mgrid[-3:4, -3:4]) <= 3.3; rows = np.array([line[np.abs(line[:, 1] - min(z, line[:, 1].max())) < 400, 0].min(initial=1e9) for z in Z[:, 0]])[:, None]; city = smooth((Z - 50) / 600) * (X < rows); k = slice(int(np.argmax(city.any(1))), None)
    g[k] += (nd.grey_closing(g[k], footprint=disc) - g[k]) * city[k]      # (first the cuttings in Chicago west of the line are closed up, and its rivers with them: those are cut in as they are drawn)
    for w_ in data['waters']:      # (and the bed of any of the land's own rivers north of Howard Street in the same way, the Menomonee's, from bank to bank)
        q = np.array(w_['ring'] + w_['ring'][:1], float)
        if q[:, 1].max() > -200: continue
        u = (slice(*np.searchsorted(Z[:, 0], (q[:, 1].min() - 400, q[:, 1].max() + 400))), slice(*np.searchsorted(X[0], (q[:, 0].min() - 400, q[:, 0].max() + 400)))); off = cKDTree(dense(q)).query(np.stack([X[u].ravel(), Z[u].ravel()], 1))[0].reshape(X[u].shape)
        off[inside([q], X[u], Z[u])] = 0; was = g[u].copy(); g[u] += (nd.grey_closing(g[u], footprint=disc) - g[u]) * (1 - smooth((off - 50) / 75)); print('%s: its bed closed up, %d corners by 0.3 m and more, %.1f m at most' % (w_['name'][:40], (g[u] - was > 0.3).sum(), (g[u] - was).max()))
    lowest = nd.grey_opening(g, footprint=disc); g = g + (lowest - g) * smooth((near - 1200) / 600)
    w = dry.astype(np.float32); g = np.where(dry, nd.gaussian_filter(g * w, 0.9) / np.maximum(nd.gaussian_filter(w, 0.9), 1e-3), g)
    # how far each corner lies from the track, and which squares lie west of it
    T = cKDTree(line); DT = T.query(np.stack([X.ravel(), Z.ravel()], 1), distance_upper_bound=BAND + EASE + FLAT + 200, workers=3)[0].reshape(S)
    cx, cz = x0 + 200, z0 + 200; ti, tj = np.floor((X + 12.5 - x0) / 400), np.floor((Z + 12.5 - z0) / 400); tx, tz = cx + ti * 400, cz + tj * 400; key = np.stack([tx.ravel(), tz.ravel()], 1); u, inv = np.unique(key, axis=0, return_inverse=True)
    d = T.query(u)[0]; lx = np.array([line[np.abs(line[:, 1] - min(q, line[:, 1].max())) < 400, 0].max(initial=-1e9) for q in u[:, 1]])      # (the line's easternmost place by each row, and south of its beginning that one's)
    on = (u[:, 1] > z0) & (u[:, 0] > x0); inner = on & (d <= REACH - 20); tiles = (on & (d <= REACH))[inv.ravel()].reshape(S); side = (u[:, 0] > lx)[inv.ravel()].reshape(S) & ((Z > line[:, 1].min()) | (X > WEST)); inner = inner[inv.ravel()].reshape(S)
    # the wide grid's own where it has the ground, and over 300 m from it over into this
    own = np.full(S, np.nan, np.float32); a = slice(-j0, -j0 + min(G.shape[0], S[0] + j0)); b = slice(-i0, -i0 + min(G.shape[1], S[1] + i0)); own[a, b] = G[:a.stop - a.start, :b.stop - b.start]
    # (the ground is held once: what the other lines' files have is theirs, and the table says so (kind 3) and has no height of its own there; but for the lake's own edge, where the survey of today may have water that was land in 1950.
    # The far city's likewise, where no line has it: its nets along the Ravenswood and beyond the two bends, and the lakefront's, which goes before the row's own)
    net, front = far_net(X, Z, own); own = np.where(front, net, own); park = re.search(r'FAR_PARK\[4\] = \{(.*?)\}', open(os.path.join(ROOT, 'src/gen/far_ravenswood.cpp')).read()).group(1); pa = [float(v) for v in park.split(',')]; park = (X >= pa[0]) & (Z >= pa[1]) & (X <= pa[2]) & (Z <= pa[3])
    M = one_ground.Ground(one_ground.MAIN); theirs = np.full(S, np.nan, np.float32)
    for name in one_ground.OTHERS: e = one_ground.Ground(name, M).whole(i0, i1, j0, j1); theirs = np.where(np.isnan(theirs), e, theirs)
    line_has = np.isnan(own) & ((theirs > LAKE + 1.2) | ((near > 150) & ~np.isnan(theirs))) & dry & ~park; own = np.where(line_has, theirs, own); line_has |= front & dry
    city_has = np.isnan(own) & ~np.isnan(net) & dry; own = np.where(city_has, net, own)
    # (and in the west the line's tiles reach past the columns that it holds, up to half a mile, and draw the row's last height there: the land begins with that one)
    carried = (tiles | np.roll(tiles, 1, 1) | np.roll(tiles, 1, 0) | np.roll(np.roll(tiles, 1, 0), 1, 1)) & ~side & np.isnan(own) & dry; r, c = np.where(carried); k = (r + j0 >= 0) & (r + j0 < G.shape[0]); carried[r[~k], c[~k]] = False; r, c = r[k], c[k]
    own[r, c] = G[r + j0, (~np.isnan(G)).argmax(1)[r + j0]]; carried |= line_has | city_has
    have = ~np.isnan(own) & ((own > LAKE + 1.2) | line_has) & dry; off, idx = nd.distance_transform_edt(~have, return_indices=True); g = np.where(have, own, g + (own[idx[0], idx[1]] - g[idx[0], idx[1]]) * (1 - smooth(off * 25 / 300)))
    g = np.maximum(g, LAKE + 0.35)
    # and it lies under the rails of the other railroads that run on over it (by them our own tiles take its height too, past what the grid holds: src/world.cpp, wide_node)
    R = side_rails(); q, k = cKDTree(R[:, :2]).query(np.stack([X.ravel(), Z.ravel()], 1), distance_upper_bound=90, workers=3); q = q.reshape(S); cap = np.where(np.isinf(q), 1e9, R[np.minimum(k, len(R) - 1), 2].reshape(S) - 0.6 + np.maximum(np.where(np.isinf(q), 0, q) - 36, 0) / 12)
    low = carried & ~line_has & (g > cap); carried &= ~low; have &= ~low; print('land lowered under rails: %d corners, %d of them our tiles\'' % ((~have & (g > cap) & dry).sum(), low.sum())); g = np.where(have | ~dry, g, np.maximum(np.minimum(g, cap), LAKE + 0.35))
    # past: how far a corner lies past the land that is whole (0 on it, and everywhere on the lake's side as far as Milwaukee)
    past = np.minimum(np.hypot(np.maximum(DT - BAND, 0), np.maximum(Z - SOUTH_W, 0)), np.hypot(np.maximum(KIMBALL - X, 0), np.maximum(Z - END + EASE, 0))); past = np.where(side & (Z > NORTH), 0, past);      # (src/shore_land.cpp, shore_past)
    past = np.where(Z < line[:, 1].min(), np.minimum(past, np.hypot(np.maximum(WEST - X, 0), np.maximum(NORTH - Z, 0))), past); past = np.where(side & (Z > END - EASE), Z - END + EASE, past)
    # (the corner between the two edges in the west, two miles past the track and a mile past Kimball Avenue, filled level with the plain on a slant: the plain's sheet goes by rows, and its edge may not leap from one to the next)
    past = np.where(~side & (Z > 2400) & (Z < 5300) & (X > -9000 + (Z - 2500) * 2400 / 2800), np.minimum(past, EASE + 1), past)
    w = 1 - smooth(past / EASE)
    # the plain's level in the west: what the land has on the average about its edge there, row by row, smoothed along the line; to the south and to the north it goes over into the plain there
    at = ~side & (DT > 2700) & (DT < BAND + EASE) & (Z < 2600); n = at.sum(1); mean = np.where(n > 20, (g * at).sum(1) / np.maximum(n, 1), np.nan); zs = Z[:, 0]; k = np.isnan(mean); mean[k] = np.interp(zs[k], zs[~k], mean[~k])
    mean = nd.gaussian_filter1d(mean, 60); rz = PLAIN_Z + np.arange(PLAIN_N) * PLAIN_STEP; level = np.interp(rz, zs, mean)
    level += (PLAIN_TOP - level) * smooth((rz + 1400) / 3500); level += (PLAIN_LOW - level) * smooth((-113500 - rz) / 5000); plain = np.interp(zs, rz, level)[:, None]
    # (out there nothing stands on it: smoother from half a mile past the tiles on, its ditches and roads' cuttings with it)
    soft = nd.gaussian_filter(g, 3.0); g = g + (soft - g) * np.where(side, 0, smooth((DT - 1750) / 700)); g = np.where(past > 0, plain - UNDER + (g - plain + UNDER) * w, g)
    # which squares are wanted: land in them, outside what the line's own tiles cover
    sq = ~inner & (past < EASE + FLAT)
    here = Z < END; any4 = lambda m: m | np.roll(m, -1, 1) | np.roll(m, -1, 0) | np.roll(np.roll(m, -1, 0), -1, 1)
    sq &= any4(dry) & here; sq[:, -1] = sq[-1] = False; need = sq | np.roll(sq, 1, 1) | np.roll(sq, 1, 0) | np.roll(np.roll(sq, 1, 0), 1, 1); print('%.0f km2 of land, %d corners' % ((sq & dry).sum() * 625 / 1e6, need.sum()))
    # the wide grid's corners out over the lake (and for the other lines' own grids every one within 1,600 m of the shore) have the land's last height carried on over the water (its raster ended at the shore): told to be the lake; and the squares that the shore runs through, for the line's own tiles
    # to be cut along it as well (src/world.cpp, build_tile), but for the rivers within BY_LINE of the track, whose banks are laid out with the line
    far = DT > BY_LINE; ring = any4(dry) & any4(~dry) & here; ring[:, -1] = ring[-1] = False; mixed = ring | np.roll(ring, 1, 1) | np.roll(ring, 1, 0) | np.roll(np.roll(ring, 1, 0), 1, 1)
    need |= (~dry & (~np.isnan(own) | (near < 1600)) & here & far) | (nd.binary_dilation(mixed, np.ones((5, 5), bool)) & ~np.isnan(own) & dry & here & far) | (mixed & far) | (~np.isnan(own) & dry & (own < 176.6) & here & far)      # (the last: dry in 1950 where the survey has the lake today)
    ours = tiles | np.roll(tiles, 1, 1) | np.roll(tiles, 1, 0) | np.roll(np.roll(tiles, 1, 0), 1, 1); bare = ours & np.isnan(own) & dry & here & (DT < REACH + 300); print('corners of our tiles that no line holds: %d of them in the east' % (bare & side).sum())
    need |= carried & (~line_has | ours) | low | bare      # (every corner of our tiles that the main line's file does not hold: for a lower quality, which lays fewer tiles, and for the other lines, which lay none of these)
    g = np.where(w < 1, g, np.maximum(g, LAKE + 0.35)); v = np.round((g - 170) * 5).astype(int)
    # where the land ends in the west, by those rows (1e9: nowhere), for the plain's sheet
    first = np.where((need & dry).any(1), X[0, np.argmax(need & dry, 1)], 1e9); end = np.array([first[np.abs(zs - q) <= PLAIN_STEP / 2 + STEP].min(initial=1e9) for q in rz]); end[rz >= END] = 1e9
    # the water's edge between two corners: from the western or the northern one, in 250ths
    def cross(a, b):
        t = np.linspace(0, 1, 51); px = a[:, :1] + (b[:, :1] - a[:, :1]) * t; pz = a[:, 1:] + (b[:, 1:] - a[:, 1:]) * t; f = np.empty(px.shape, bool)
        for k in range(51): f[:, k] = side_of(px[:, k], pz[:, k])
        ch = f[:, 1:] != f[:, :-1]; first = np.argmax(ch, 1); last = 49 - np.argmax(ch[:, ::-1], 1); return np.where(f[:, 0], first, last) / 50.0 + 0.01      # (from the land's side the first)
    seg = np.vstack([np.stack([q[:-1], q[1:]], 1) for q in shore])
    zlo, zhi = np.minimum(seg[:, 0, 1], seg[:, 1, 1]), np.maximum(seg[:, 0, 1], seg[:, 1, 1]); order = np.argsort(zlo); seg, zlo, zhi = seg[order], zlo[order], zhi[order]; tops = np.maximum.accumulate(zhi)
    def side_of(x, z):
        out = np.zeros(len(x), bool)
        for n in range(len(x)):
            k = np.arange(np.searchsorted(tops, z[n], 'right'), np.searchsorted(zlo, z[n], 'right')); k = k[zhi[k] > z[n]]
            if len(k): e = seg[k]; at = e[:, 0, 0] + (z[n] - e[:, 0, 1]) * (e[:, 1, 0] - e[:, 0, 0]) / (e[:, 1, 1] - e[:, 0, 1]); out[n] = (at > x[n]).sum() % 2 == 1
        return out
    Hc = need[:, :-1] & need[:, 1:] & (dry[:, :-1] != dry[:, 1:]); Vc = need[:-1] & need[1:] & (dry[:-1] != dry[1:]); P = np.stack([X, Z], -1)
    th = cross(P[:, :-1][Hc], P[:, 1:][Hc]); tv = cross(P[:-1][Vc], P[1:][Vc]); TH = np.zeros(Hc.shape); TH[Hc] = th; TV = np.zeros(Vc.shape); TV[Vc] = tv
    def beach_by(J, I):
        """does the lake lie open before the shore there (600 m of it, over five sixteenths of the way round): a beach, and not a harbour's or a river's bank"""
        n = np.zeros(len(J), int); k = np.arange(1, 25)[None]
        for a in np.arange(16) * np.pi / 8: n += (~dry[np.clip(np.round(J[:, None] + np.sin(a) * k).astype(int), 0, S[0] - 1), np.clip(np.round(I[:, None] + np.cos(a) * k).astype(int), 0, S[1] - 1)]).all(1)
        x, z = x0 + (i0 + I) * STEP, z0 + (j0 + J) * STEP; sand = np.any([np.hypot(x - q['at'][0], z - q['at'][1]) < q['r'] for q in data['beaches_south']], 0); sand |= strand.query(np.stack([x, z], 1))[0] < 60; return (n >= 5) & ((z < SOUTH) | sand)      # (south of North Avenue walls and stone, but for a few beaches)
    strand = cKDTree(np.vstack([dense(q) for q in strands])); OH = np.zeros(Hc.shape, bool); J, I = np.where(Hc); OH[Hc] = beach_by(J, I + dry[J, I]); OV = np.zeros(Vc.shape, bool); J, I = np.where(Vc); OV[Vc] = beach_by(J + dry[J, I], I)
    print('as a line\'s own ground has it: %d corners, %d of them another line\'s than the main one' % ((need & carried).sum(), (need & line_has).sum())); rows, runs, height, cuts, sandy = [], [], [], [], []
    for j in range(S[0]):
        k = np.where(need[j], np.where(dry[j], np.where(carried[j], 3, 1), 2), 0); rows.append(len(runs)); ch = np.r_[0, np.where(k[1:] != k[:-1])[0] + 1, len(k)]
        if need[j].any():
            for a, b in zip(ch[:-1], ch[1:]):
                if b == len(k) and k[a] == 0: continue
                n = b - a
                while n > 0: m = min(n, 16383); runs.append(int(k[a]) << 14 | m); n -= m
            n = need[j] & dry[j] & ~carried[j]; up = need[j - 1] & dry[j - 1] & ~carried[j - 1] if j else np.zeros(S[1], bool)
            for i in np.where(n)[0]:
                west_, north = i > 0 and n[i - 1], up[i]; nw = i > 0 and up[i - 1]
                p = v[j, i - 1] + v[j - 1, i] - v[j - 1, i - 1] if west_ and north and nw else v[j, i - 1] if west_ else v[j - 1, i] if north else 0; e = v[j, i] - p
                if -127 <= e <= 127 and (west_ or north): height.append(int(e))
                else: height += [-128, (int(v[j, i]) & 255) - 128, int(v[j, i]) >> 8]
        cuts += [int(round(t * 250)) for t in TH[j][Hc[j]]]; sandy += list(OH[j][Hc[j]])
        if j + 1 < S[0]: cuts += [int(round(t * 250)) for t in TV[j][Vc[j]]]; sandy += list(OV[j][Vc[j]])
    rows.append(len(runs)); print('%d runs, %d bytes of heights, %d crossings, %d of them on the open lake' % (len(runs), len(height), len(cuts), sum(sandy)))
    import zlib; print('packed: %d bytes' % (len(zlib.compress(np.array(height, np.int8).tobytes(), 9)) + len(zlib.compress(np.array(runs, np.uint16).tobytes(), 9)) + len(zlib.compress(np.array(cuts, np.uint8).tobytes(), 9))))
    wrap = lambda a: ',\n'.join(','.join(map(str, a[k:k + 60])) for k in range(0, len(a), 60))
    with open(os.path.join(ROOT, 'src/gen/shore_land.cpp'), 'w') as f:
        f.write('// Generated by tools/shore_land.py from data/shore_1950.json and the survey\'s heights: the land out to the lake (src/shore_land.h).\n#include "../shore_land.h"\n')
        f.write('const int SHORE_I0 = %d, SHORE_J0 = %d, SHORE_NI = %d, SHORE_NJ = %d;\n' % (i0, j0, S[1], S[0]))
        f.write('const unsigned SHORE_ROWS_AT[] = {\n%s\n};\nconst unsigned short SHORE_RUNS[] = {\n%s\n};\nconst signed char SHORE_HEIGHTS[] = {\n%s\n};\nconst unsigned char SHORE_CUTS[] = {\n%s\n};\nconst unsigned char SHORE_OPEN[] = {\n%s\n};\n' % (wrap(rows), wrap(runs), wrap(height), wrap(cuts), wrap(list(np.packbits(np.array(sandy, bool), bitorder='little')))))
        f.write('const int SHORE_NHEIGHTS = %d, SHORE_NCUTS = %d;\nconst double SHORE_ENDS[7] = {%.0f, %.0f, %.0f, %.0f, %.0f, %.0f, %.0f};\n' % (len(height), len(cuts), WEST, NORTH, BAND, SOUTH_W, EASE, END, KIMBALL))
        f.write('const int SHORE_NPLAIN = %d;\nconst float SHORE_PLAIN[][2] = {\n%s\n};\nconst double SHORE_PLAIN_Z = %.0f, SHORE_PLAIN_STEP = %.0f;\n' % (PLAIN_N, ',\n'.join(','.join('{%.0f,%.2f}' % (e, l) for e, l in zip(end[k:k + 12], level[k:k + 12])) for k in range(0, PLAIN_N, 12)), PLAIN_Z, PLAIN_STEP))
        # the waters, each at the level that the survey has in it (0: the lake's own)
        waters = [(w['name'], np.array(w['ring'], float), w.get('level')) for w in data['waters']]; at = np.cumsum([0] + [len(q) for _, q, _ in waters]); rows_ = []      # (level: where it must meet a water of a line's scene)
        for n, (name, q, low) in enumerate(waters):
            wx, wz = np.meshgrid(np.arange(q[:, 0].min(), q[:, 0].max(), 10), np.arange(q[:, 1].min(), q[:, 1].max(), 10)); wet = np.zeros(wx.shape, bool)
            for (xa, za), (xb, zb) in zip(q, np.roll(q, -1, 0)):
                if za != zb: wet ^= ((za > wz) != (zb > wz)) & (wx < xa + (wz - za) * (xb - xa) / (zb - za))
            if low is None: low = float(np.percentile(nd.map_coordinates(raw, [(wz[wet] + 122000) / 25 - .5, (wx[wet] + 28000) / 25 - .5], order=0), 10))
            low = 0.0 if low < LAKE + 1.3 else low; print('%s: %s' % (name, 'level with the lake' if not low else '%.2f m' % low)); rows_.append('  {%d, %d, %.2ff},      // %s' % (at[n], len(q), low, name))
        f.write('const float SHORE_WATER_PTS[] = {\n%s\n};\nconst ShoreWater SHORE_WATERS[] = {\n%s\n};\nconst int SHORE_NWATERS = %d;\n' % (',\n'.join(','.join('%.0f,%.0f' % tuple(v) for v in np.vstack([q for _, q, _ in waters])[k:k + 20]) for k in range(0, at[-1], 20)), '\n'.join(rows_), len(waters)))
        piers = data['piers']; at = np.cumsum([0] + [len(p['line']) for p in piers])
        f.write('const float SHORE_PIER_PTS[] = {%s};\nconst ShorePier SHORE_PIERS[] = {\n%s\n};\nconst int SHORE_NPIERS = %d;\n' % (','.join('%.0f,%.0f' % tuple(q) for p in piers for q in p['line']),
                ',\n'.join('  {%d, %d, %.1ff, %.1ff}' % (at[k], len(p['line']), p['width'], p['top']) for k, p in enumerate(piers)), len(piers)))
    np.savez_compressed(D + 'shore_land.npz', dry=dry, need=need, g=g.astype(np.float32), sq=sq, past=past.astype(np.float32), DT=DT.astype(np.float32), end=end, level=level, i0=i0, j0=j0, x0=x0, z0=z0)


if __name__ == '__main__': fetch() if sys.argv[1:] == ['heights'] else main()
