#!/usr/bin/env python3
"""How far the drawn track lies off the old roadbed: a measurement, not a change.

    python3 tools/roadbed_measure.py OUTDIR [from_station to_station]

Along a stretch of the main line (by default the Skokie Valley, Dempster Street to North Chicago Junction) it reads
the ground across the line every 25 m from the elevation data the route was built from (USGS 3DEP, cells of about
2.4 x 3.2 m) and looks in each cross-section for the roadbed: a level shelf that stands above the ground on both of
its sides (a bank) or below it on both (a cutting). The shelf's middle is taken half way between the two places where
the ground has fallen (or risen) half way to its flanks, which does not depend on how steep each side is. Our line is
the northbound track; the middle of the two tracks is 1.98 m to its left. So the figure reported is

    off = (the shelf's middle, metres right of our track) + 1.98

positive where the roadbed lies EAST of where the two tracks are drawn (the track should move right), negative where
it lies west. A shelf whose middle is within 4 m of another railway's track (the Chicago & North Western's, which runs
beside the Skokie Valley for miles) is that railway's and is set aside.

A second witness on the Skokie Valley: the power company's steel towers. The company's cross-section puts a tower's
centre 5.6 m east of the northbound track, and today's map (OpenStreetMap, power lines) still has a line of towers
there from the Skokie substation to South Upton. Each mapped tower's distance from the drawn track, less 5.6 m, is a
reading of the same thing, good to the mapper's metre or two, if today's towers stand where those of 1926 did (ASSUMED).

A third: the period air photographs (tools/air_photos.py: Cook County 1938, Lake County 1946). The ballast of the two
tracks shows as a light band about 9 m wide. Every 50 m the grey level across the line is averaged over 60 m along it,
and the band's middle found between the two places where it falls half way to the darker ground beside it. A
photograph's own place on the map may be metres out, so where another railway's track is on today's map from a survey
of its own (the Chicago & North Western's in Lake County: in Cook County that track is drawn at an ASSUMED distance
from ours and is no witness) the same is done for its band, and the photograph's reading is corrected by how far that
band lies from the mapped track: those readings are "calibrated", the rest are not and say less.

Nothing is written but OUTDIR/roadbed_offsets.csv, roadbed_towers.csv, roadbed_airphoto.csv and roadbed_offsets.png.
It changes no data.
"""
import os, sys, re, json, math
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json')))
lat0, lon0, RN, RM = meta['lat0'], meta['lon0'], meta['RN'], meta['RM']; cos0 = math.cos(math.radians(lat0))
STEP = 5.0; HALF_GAUGE_PAIR = 1.98; TOWER_LAT = 5.6
BBOX = (-87.780, 42.004, -87.650, 42.076)

def gen_array(text, decl):
    i = text.index(decl); j = text.index('};', i)
    return np.array([float(x) for x in text[text.index('{', i) + 1:j].replace('f', '').split(',') if x.strip()])
def load_route():
    t = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
    pts = gen_array(t, 'static const double pts[]').reshape(-1, 3)
    return np.stack([pts[:, 0], -pts[:, 2]], axis=1), pts[:, 1]          # east, north; the rail's height
def load_stations():
    t = open(os.path.join(ROOT, 'src/gen/scene_howard_dempster.cpp')).read()
    m = re.search(r'SceneStation stations\[\]\s*=\s*\{(.*?)\};', t, re.S)
    return [(float(s), n) for s, k, n in re.findall(r'\{([-\d.e]+),\s*(\w+),\s*"([^"]*)"', m.group(1))]      # (a row may carry more after the name: a station placed from its record, src/scene.h)
def load_other_tracks():
    """points of the other railways' tracks (not the North Shore's own, not the 'L''s): east, north"""
    t = open(os.path.join(ROOT, 'src/gen/branches.cpp')).read()
    i = t.index('BRANCH_RAILS_MAIN[] = {'); j = t.index('};', i)
    rows = re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (\d+)\}', t[i:j])
    a = np.array([(float(x), -float(z), int(k)) for x, z, y, nx, sec, k in rows])
    own = (a[:, 2].astype(int) & (16384 | 131072 | 262144 | 524288 | 1048576)) != 0     # the North Shore's other lines, its yards, a line's own track
    return a[~own, :2], a[own, :2]

def dem_sampler():
    halves = [os.path.join(ROOT, 'build/dem2_%d.tif' % k) for k in (0, 1)]
    dem = np.hstack([np.array(Image.open(h)) for h in halves]).astype(np.float64)
    bands = []
    for nb in ('build/north2/dem_bands.json', 'build/wis/dem_bands.json'):
        for b in json.load(open(os.path.join(ROOT, nb))): bands.append((os.path.join(ROOT, b['file']), tuple(b['box'])))
    cache = {}
    def sample(d, box, lon, lat):
        H, W = d.shape
        fx = (lon - box[0]) / (box[2] - box[0]) * W - 0.5; fy = (box[3] - lat) / (box[3] - box[1]) * H - 0.5
        x0 = np.clip(np.floor(fx).astype(int), 0, W - 2); y0 = np.clip(np.floor(fy).astype(int), 0, H - 2)
        u = np.clip(fx - x0, 0, 1); v = np.clip(fy - y0, 0, 1)
        return d[y0, x0] * (1 - u) * (1 - v) + d[y0, x0 + 1] * u * (1 - v) + d[y0 + 1, x0] * (1 - u) * v + d[y0 + 1, x0 + 1] * u * v
    def height(en):
        lon = lon0 + np.degrees(en[..., 0] / (RN * cos0)); lat = lat0 + np.degrees(en[..., 1] / RM)
        out = np.full(np.shape(lon), np.nan)
        inn = (lat >= BBOX[1]) & (lat <= BBOX[3]) & (lon >= BBOX[0]) & (lon <= BBOX[2])
        if inn.any(): out = np.where(inn, sample(dem, BBOX, lon, lat), out)
        for f, box in bands:
            ins = (lat > BBOX[3]) & (lat >= box[1]) & (lat <= box[3]) & (lon >= box[0]) & (lon <= box[2])
            if not ins.any(): continue
            if f not in cache: cache[f] = np.array(Image.open(f)).astype(np.float64)
            out = np.where(ins, sample(cache[f], box, lon, lat), out)
        return out
    return height

X = np.arange(-45.0, 45.01, 1.0)                     # metres right of our track
def shelf(h):
    """the roadbed in one cross-section h(X): (middle, relief, width at half height, kind) or None.
    relief: the lesser of its heights over its two flanks (negative in a cutting)."""
    best = None
    for c in np.arange(-24.0, 20.01, 0.5):
        top = h[(X >= c - 3) & (X <= c + 3)]; lf = h[(X >= c - 13) & (X <= c - 8)]; rf = h[(X >= c + 8) & (X <= c + 13)]
        if np.isnan(top).any() or np.isnan(lf).any() or np.isnan(rf).any(): continue
        t = top.mean(); a, b = t - lf.mean(), t - rf.mean()
        if a * b <= 0: continue                                        # a terrace on a slope: no reading
        rel = min(abs(a), abs(b)); rough = top.max() - top.min()
        score = rel - 1.5 * rough
        if rel >= 0.6 and rough < 0.5 * rel + 0.25 and (best is None or score > best[0]): best = (score, c, t, a, b)
    if best is None: return None
    _, c, t, a, b = best; sgn = 1.0 if a > 0 else -1.0
    # half way down (or up) each side, by straight interpolation between the 1 m samples
    def edge(direction, rel):
        level = t - 0.5 * rel; x = c
        while abs(x - c) < 16:
            xn = x + direction * 0.25; hv = np.interp(xn, X, h)
            if (t - hv) * sgn >= abs(0.5 * rel): return xn
            x = xn
        return None
    xl, xr = edge(-1, a), edge(1, b)
    if xl is None or xr is None: return None
    w = xr - xl
    if w < 5 or w > 24: return None
    return (xl + xr) / 2, sgn * min(abs(a), abs(b)), w

XA = np.arange(-60.0, 60.01, 0.5)
def photo_band(prof, want, reach):
    """the light band of a track's ballast nearest `want` (metres right of ours): its middle, its width, its contrast; or None"""
    if np.isnan(prof).mean() > 0.2: return None
    p = np.where(np.isnan(prof), np.nanmean(prof), prof); sm = np.convolve(p, np.ones(13) / 13, mode='same'); best = None
    for i in range(30, len(XA) - 30):
        if abs(XA[i] - want) > reach or sm[i] < sm[i - 1] or sm[i] < sm[i + 1]: continue
        con = sm[i] - max(sm[i - 30:i - 10].min(), sm[i + 10:i + 30].min())
        if con > 6 and (best is None or con > best[0]): best = (con, i)
    if best is None: return None
    con, i = best; half = sm[i] - con / 2; a = b = i
    while a > 0 and p[a] > half: a -= 1
    while b < len(XA) - 1 and p[b] > half: b += 1
    w = XA[b] - XA[a]
    return ((XA[a] + XA[b]) / 2, w, con) if 4 <= w <= 16 else None
def air_readings(line, s0, s1, other, otree):
    """(s, mile, photograph, off uncalibrated, off calibrated or nan, the photograph's shift or nan) every 50 m"""
    try:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import air_photos as AP
    except Exception: return []
    rows = []
    for s in np.arange(math.ceil(s0 / 50) * 50, s1, 50.0):
        k = int(round(s / STEP)); t = line[k + 2] - line[k - 2]; t /= np.linalg.norm(t); r = np.array([t[1], -t[0]])
        la0 = lat0 + math.degrees(line[k][1] / RM); src = 'cook1938' if la0 < 42.1535 else 'lake1946'
        pts = line[k][None, None, :] + t[None, None, :] * np.arange(-30, 30.1, 1.5)[:, None, None] + r[None, None, :] * XA[None, :, None]
        la = lat0 + np.degrees(pts[..., 1] / RM); lo = lon0 + np.degrees(pts[..., 0] / (RN * cos0)); gx, gy = AP.pixel(la, lo)
        win, x0, y0 = AP.window(src, la0, lon0 + math.degrees(line[k][0] / (RN * cos0)), 200)
        if np.isnan(win).all(): continue
        g = win[np.clip(np.round(gy - y0).astype(int), 0, 399), np.clip(np.round(gx - x0).astype(int), 0, 399)]
        with np.errstate(all='ignore'): prof = np.nanmean(g, axis=0)
        b = photo_band(prof, -HALF_GAUGE_PAIR, 12.0)
        if not b: continue
        # another railway's track, mapped from its own survey: the pair (or the one) nearest ours on either side
        ol = sorted(set(round(float((other[j] - line[k]) @ r), 1) for j in otree.query_ball_point(line[k], 60.0) if abs((other[j] - line[k]) @ t) < 4)) if otree is not None else []
        ol = [o for o in ol if abs(o + 19.0) > 0.35 and 10 < abs(o) < 45]                      # (not the track drawn at an ASSUMED 19 m from ours)
        cal = shift = float('nan')
        if ol:
            o0 = min(ol, key=abs); grp = [o for o in ol if abs(o - o0) < 7.5]; cm = sum(grp) / len(grp)
            ob = photo_band(prof, cm, 6.0)
            if ob and abs(ob[0] - cm) < 6.0 and abs(ob[0] - b[0]) > 10: shift = ob[0] - cm; cal = b[0] + HALF_GAUGE_PAIR - shift
        rows.append((s, s / 1609.344, src, b[0] + HALF_GAUGE_PAIR, cal, shift, b[1]))
    return rows

def main():
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    A, B = (sys.argv[2], sys.argv[3]) if len(sys.argv) > 3 else ('Dempster Street', 'North Chicago Junction')
    line, rail = load_route(); st = load_stations(); names = {n: s for s, n in st}
    s0, s1 = names[A], names[B]
    other, own = load_other_tracks()
    from scipy.spatial import cKDTree
    otree = cKDTree(other) if len(other) else None
    height = dem_sampler()
    rows = []
    for s in np.arange(math.ceil(s0 / 25) * 25, s1 + 0.1, 25.0):
        k = int(round(s / STEP)); t = line[min(k + 2, len(line) - 1)] - line[max(k - 2, 0)]; t /= np.linalg.norm(t); r = np.array([t[1], -t[0]])
        prof = np.nanmean([height(line[k][None, :] + t[None, :] * d + r[None, :] * X[:, None]) for d in (-6.0, 0.0, 6.0)], axis=0)
        sh = shelf(prof)
        # the other railways' tracks in this cross-section (metres right of ours)
        olat = []
        if otree is not None:
            for j in otree.query_ball_point(line[k], 50.0):
                d = other[j] - line[k]
                if abs(d @ t) < 6.0: olat.append(float(d @ r))
        kind = 'none'; mid = rel = wid = float('nan')
        if sh:
            mid, rel, wid = sh
            kind = 'other' if any(abs(mid - o) < 4.0 for o in olat) else 'ours'
            if kind == 'ours' and abs(mid + HALF_GAUGE_PAIR) > 14: kind = 'far'          # a shelf, but 14 m and more from the tracks: something else (a road, a dyke)
        rows.append((s, s / 1609.344, mid, mid + HALF_GAUGE_PAIR if sh else float('nan'), rel, wid, kind, min(olat, key=abs) if olat else float('nan'), rail[k] - np.interp(0.0, X, prof)))
    with open(os.path.join(out, 'roadbed_offsets.csv'), 'w') as f:
        f.write('s_m,mile,shelf_middle_m_right,off_m,relief_m,width_m,kind,nearest_other_track_m_right,rail_over_dem_m\n')
        for r_ in rows: f.write('%.0f,%.3f,%.2f,%.2f,%.2f,%.1f,%s,%.1f,%.2f\n' % r_)
    # the towers
    tw = []
    for pf in ('build/power/lines.json', 'build/power/lines_north.json', 'build/power/lines_corridor.json'):
        p = os.path.join(ROOT, pf)
        if not os.path.exists(p): continue
        for e in json.load(open(p))['elements']:
            if e.get('type') != 'way' or e.get('tags', {}).get('power') != 'line' or 'geometry' not in e: continue
            for g in e['geometry']: tw.append((math.radians(g['lon'] - lon0) * RN * cos0, math.radians(g['lat'] - lat0) * RM))
    tw = np.unique(np.round(np.array(tw), 1), axis=0); ltree = cKDTree(line); trow = []
    d, kk = ltree.query(tw)
    for q, k in zip(tw[d < 12], kk[d < 12]):
        if k < 2 or k > len(line) - 3: continue
        t = line[k + 2] - line[k - 2]; t /= np.linalg.norm(t); r = np.array([t[1], -t[0]]); s = k * STEP + float((q - line[k]) @ t); lat = float((q - line[k]) @ r)
        if s0 <= s <= s1 and 2.5 < lat < 9.5: trow.append((s, s / 1609.344, lat, lat - TOWER_LAT))
    trow.sort()
    with open(os.path.join(out, 'roadbed_towers.csv'), 'w') as f:
        f.write('s_m,mile,tower_m_right,off_m\n')
        for r_ in trow: f.write('%.0f,%.3f,%.2f,%.2f\n' % r_)
    arow = air_readings(line, s0, s1, other, otree)
    with open(os.path.join(out, 'roadbed_airphoto.csv'), 'w') as f:
        f.write('s_m,mile,photograph,off_uncalibrated_m,off_calibrated_m,photograph_shift_m,band_width_m\n')
        for r_ in arow: f.write('%.0f,%.3f,%s,%.2f,%.2f,%.2f,%.1f\n' % r_)
    # the summary, mile by mile
    R = np.array([(r_[1], r_[3], r_[4]) for r_ in rows if r_[6] == 'ours']); T = np.array([(r_[1], r_[3]) for r_ in trow]) if trow else np.zeros((0, 2))
    P = np.array([(r_[1], r_[3], r_[4]) for r_ in arow]) if arow else np.zeros((0, 3))
    print('%s to %s: %.1f km, %d cross-sections; a roadbed read in %d (%d more were another railway\'s bank, %d a shelf far from the tracks, %d none)' %
          (A, B, (s1 - s0) / 1000, len(rows), len(R), sum(r_[6] == 'other' for r_ in rows), sum(r_[6] == 'far' for r_ in rows), sum(r_[6] == 'none' for r_ in rows)))
    if len(R): print('  the ground: off %.1f m median, %.1f m mean, quartiles %.1f to %.1f; |off| > 3 m in %d of %d' % (np.median(R[:, 1]), R[:, 1].mean(), np.percentile(R[:, 1], 25), np.percentile(R[:, 1], 75), (np.abs(R[:, 1]) > 3).sum(), len(R)))
    if len(T): print('  the towers (%d): off %.2f m median, %.2f m mean, s.d. %.2f, from %.2f to %.2f' % (len(T), np.median(T[:, 1]), T[:, 1].mean(), T[:, 1].std(), T[:, 1].min(), T[:, 1].max()))
    if len(P):
        C = P[~np.isnan(P[:, 2])]
        print('  the photographs (%d readings): off %.2f m median uncalibrated; %d calibrated by another railway\'s track: off %.2f m median, quartiles %.2f to %.2f' %
              (len(P), np.median(P[:, 1]), len(C), np.median(C[:, 2]) if len(C) else float('nan'), np.percentile(C[:, 2], 25) if len(C) else float('nan'), np.percentile(C[:, 2], 75) if len(C) else float('nan')))
    print('  mile   ground: n  median off  relief  |  towers: n  median off  |  photographs: n  median off  |  calibrated: n  median off   (m)')
    m0, m1 = int(s0 / 1609.344), int(s1 / 1609.344) + 1
    def med(v): return '%.1f' % np.median(v) if len(v) else '-'
    for m in range(m0, m1):
        a = R[(R[:, 0] >= m) & (R[:, 0] < m + 1)] if len(R) else R; b = T[(T[:, 0] >= m) & (T[:, 0] < m + 1)] if len(T) else T
        c = P[(P[:, 0] >= m) & (P[:, 0] < m + 1)] if len(P) else P; d = c[~np.isnan(c[:, 2])] if len(c) else c
        print('  %2d-%2d  %9d  %10s  %6s  |  %9d  %10s  |  %14d  %10s  |  %13d  %10s' % (m, m + 1, len(a), med(a[:, 1]) if len(a) else '-', med(np.abs(a[:, 2])) if len(a) else '-', len(b), med(b[:, 1]) if len(b) else '-',
                                                                                    len(c), med(c[:, 1]) if len(c) else '-', len(d), med(d[:, 2]) if len(d) else '-'))
    plot(out, rows, trow, arow, st, s0, s1, A, B)

def plot(out, rows, trow, arow, st, s0, s1, A, B):
    import matplotlib; matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    ink, ink2, grid = '#191919', '#666666', '#e6e6e6'; blue, orange, aqua = '#257de0', '#f47230', '#00b894'
    fig, axs = plt.subplots(3, 1, figsize=(19.2, 12.6), dpi=100, sharex=True, sharey=True); fig.patch.set_facecolor('#ffffff')
    ours = np.array([(r[1], r[3], abs(r[4])) for r in rows if r[6] == 'ours']); oth = np.array([(r[1], r[3]) for r in rows if r[6] == 'other'])
    T = np.array([(r[1], r[3]) for r in trow]) if trow else np.zeros((0, 2)); P = np.array([(r[1], r[3], r[4]) for r in arow]) if arow else np.zeros((0, 3))
    def running(ax, x, y, col):                       # the median over 1 km, where there are five readings or more
        ms = np.arange(s0, s1, 200.0) / 1609.344; med = []
        for m in ms:
            w = y[np.abs(x - m) < 0.31]; med.append(np.median(w) if len(w) >= 5 else np.nan)
        ax.plot(ms, med, color=col, lw=2, zorder=5)
    a = axs[0]
    if len(T): a.scatter(T[:, 0], T[:, 1], s=30, marker='D', color=orange, edgecolor='#ffffff', lw=0.6, zorder=4); running(a, T[:, 0], T[:, 1], orange)
    a.set_title("1. The power company's towers on today's map, against their place on the company's cross-section (5.6 m east of the northbound track): %d towers" % len(T), loc='left', fontsize=11, color=ink)
    a = axs[1]
    if len(P):
        U = P[np.isnan(P[:, 2])]; C = P[~np.isnan(P[:, 2])]
        a.scatter(U[:, 0], U[:, 1], s=16, facecolor='none', edgecolor=aqua, lw=1, zorder=3, label='not calibrated: the photograph\'s own place on the map may be metres out (%d)' % len(U))
        if len(C): a.scatter(C[:, 0], C[:, 2], s=20, color=aqua, edgecolor='#ffffff', lw=0.5, zorder=4, label="calibrated by the Chicago & North Western's track, on today's map and in the photograph (%d)" % len(C)); running(a, C[:, 0], C[:, 2], aqua)
        a.legend(loc='lower left', fontsize=9, frameon=True, facecolor='#ffffff', edgecolor=grid, labelcolor=ink, ncol=2)
    a.set_title('2. The light band of the two tracks\' ballast in the air photographs of 1938 (Cook County) and 1946 (Lake County), every 50 m', loc='left', fontsize=11, color=ink)
    a = axs[2]
    if len(oth): a.scatter(oth[:, 0], np.clip(oth[:, 1], -15.5, 15.5), s=14, marker='x', color='#b0b0b0', lw=1, zorder=2, label="another railway's bank (set aside)")
    if len(ours): a.scatter(ours[:, 0], ours[:, 1], s=10 + 14 * np.clip(ours[:, 2], 0, 4), color=blue, edgecolor='#ffffff', lw=0.6, zorder=3, label='a level shelf standing above or below both its flanks (larger: more relief)')
    a.legend(loc='lower left', fontsize=9, frameon=True, facecolor='#ffffff', edgecolor=grid, labelcolor=ink, ncol=2)
    a.set_title('3. The ground today (USGS 3DEP, every 25 m): the middle of a bank or cutting within 14 m of the tracks: %d of %d cross-sections' % (len(ours), len(rows)), loc='left', fontsize=11, color=ink)
    for a in axs:
        a.set_facecolor('#ffffff'); a.axhspan(-2, 2, color='#f3f3f3', zorder=0); a.axhline(0, color=ink2, lw=1, zorder=1)
        for s, n in st:
            if s0 - 1 <= s <= s1 + 1: a.axvline(s / 1609.344, color=grid, lw=1, zorder=0)
        a.set_ylim(-16, 16); a.set_xlim(s0 / 1609.344 - 0.1, s1 / 1609.344 + 0.1); a.tick_params(colors=ink2); [sp.set_color(grid) for sp in a.spines.values()]; a.grid(axis='y', color=grid, lw=0.8)
        a.set_ylabel('east (+) or west (-), m', color=ink)
    for s, n in st:
        if s0 - 1 <= s <= s1 + 1: axs[0].text(s / 1609.344, 15.3, n, rotation=90, va='top', ha='right', fontsize=8, color=ink2)
    axs[2].set_xlabel('miles from the south end of the line', color=ink)
    fig.suptitle('How far the old roadbed lies from the tracks as drawn, %s to %s: three witnesses (a measurement; nothing is moved). Grey band: within 2 m.' % (A, B), x=0.008, ha='left', fontsize=13, color=ink)
    fig.tight_layout(rect=(0, 0, 1, 0.975)); fig.savefig(os.path.join(out, 'roadbed_offsets.png')); print('wrote', os.path.join(out, 'roadbed_offsets.png'))

if __name__ == '__main__': main()
