#!/usr/bin/env python3
"""Survey the scene's buildings against period air photographs (tools/air_photos.py fetches them).

  python3 tools/photo_survey.py ctx <source>      per tile, how the ground looks on a 6 m grid (features)
  python3 tools/photo_survey.py train <source>    learn 'roofed ground' and 'this outline is a roof' from dated buildings
  python3 tools/photo_survey.py score <source>    a verdict for every outline today's map offers; a roofed-ground map
  python3 tools/photo_survey.py more <source> [candidates.npz] [ravenswood]
                                                  verdicts for the outlines of the city beyond the two bends of the 'L' (tools/view_ground.py), whose
                                                  tiles were fetched since, by what was learned then: scores/<source>_more.csv; nothing is learned anew
                                                  and no verdict that is there changes. With `ravenswood` those of the city along the Ravenswood 'L':
                                                  scores/<source>_ravenswood.csv

Labels come from the records: an outline whose record dates it before the photograph was a roof on
it; one dated after it was not (unless it replaced an older building, which the neighbourhood test
below guards against). Nothing is labelled by eye. Reads build/candidates.npz (tools/build_scene.py)."""
import os, sys, json, math, csv, glob, pickle
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import air_photos as A
from scipy.ndimage import uniform_filter
ROOT = A.ROOT; N = A.N
G = 10                               # grid step in pixels (about 6 m)
PAD = 130                            # margin read from the neighbouring tiles
SM, MD, LG = 15, 40, 120             # half-sizes of the boxes the ground is described over: 9, 24 and 71 m
NB = 8                               # orientation bins
CTX_NAMES = ['mean_s', 'std_s', 'std_m', 'grad_s', 'grad_m', 'dark_s', 'bright_s', 'dark_m', 'bright_m', 'rect_m', 'contrast_L', 'level_L', 'rect_s', 'gradfrac_m']

def padded(src, i, j):
    """The tile with a margin from its neighbours; None if the tile is not on disk."""
    t = A.tile(src, i, j)
    if t is None: return None
    out = np.full((N + 2 * PAD, N + 2 * PAD), np.nan, np.float32); out[PAD:PAD + N, PAD:PAD + N] = t
    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            if di == 0 and dj == 0: continue
            n = A.tile(src, i + di, j + dj)
            if n is None: continue
            # the neighbour to the east is di = +1; to the north dj = +1 (rows run south)
            xs = slice(0, PAD) if di < 0 else slice(PAD, PAD + N) if di == 0 else slice(PAD + N, PAD + N + PAD)
            ys = slice(0, PAD) if dj > 0 else slice(PAD, PAD + N) if dj == 0 else slice(PAD + N, PAD + N + PAD)
            nx = slice(N - PAD, N) if di < 0 else slice(0, N) if di == 0 else slice(0, PAD)
            ny = slice(N - PAD, N) if dj > 0 else slice(0, N) if dj == 0 else slice(0, PAD)
            out[ys, xs] = n[ny, nx]
    bad = np.isnan(out)
    if bad.any(): out[bad] = np.nanmedian(t)
    return out

def box(a, h): return uniform_filter(a, 2 * h + 1, mode='nearest')

def ctx_maps(img):
    """Feature maps over a padded tile, sampled on the grid: (N/G, N/G, K)."""
    mL = box(img, LG); sL = np.sqrt(np.maximum(box(img * img, LG) - mL * mL, 0)) + 4.0
    n = (img - mL) / sL                                               # brightness against the wider neighbourhood
    gy, gx = np.gradient(n); g = np.hypot(gx, gy)
    def stdbox(h):
        m = box(n, h); return m, np.sqrt(np.maximum(box(n * n, h) - m * m, 0))
    ms, ss = stdbox(SM); mm, sm = stdbox(MD)
    dark = (n < -0.7).astype(np.float32); bright = (n > 0.7).astype(np.float32)
    # how far the edges keep to two directions at right angles, as walls and roofs on a street grid do
    ang = np.mod(np.arctan2(gy, gx), np.pi); b = np.minimum((ang / np.pi * NB).astype(int), NB - 1); strong = g > 0.12
    def rect(h):
        hs = np.stack([box((strong & (b == k)).astype(np.float32) * g, h) for k in range(NB)], -1); tot = hs.sum(-1) + 1e-6
        pair = hs + np.roll(hs, NB // 2, -1); return pair.max(-1) / tot
    maps = [ms, ss, sm, box(g, SM), box(g, MD), box(dark, SM), box(bright, SM), box(dark, MD), box(bright, MD), rect(MD), sL / 40.0, mL / 128.0, rect(SM), box(strong.astype(np.float32), MD)]
    sl = slice(PAD + G // 2, PAD + N, G)
    return np.stack([m[sl, sl] for m in maps], -1).astype(np.float32)

def ctx_path(src, i, j): return os.path.join(A.AIR, 'ctx', src, '%d_%d.npy' % (i, j))
def do_ctx(args):
    src, i, j = args; p = ctx_path(src, i, j)
    if os.path.exists(p): return 0
    img = padded(src, i, j)
    if img is None: return 0
    os.makedirs(os.path.dirname(p), exist_ok=True); np.save(p, ctx_maps(img).astype(np.float16)); return 1

_ctx = {}
def ctx_tile(src, i, j):
    k = (src, i, j)
    if k not in _ctx:
        if len(_ctx) > 400: _ctx.clear()
        p = ctx_path(src, i, j); _ctx[k] = np.load(p).astype(np.float32) if os.path.exists(p) else None
    return _ctx[k]
def ctx_at(src, lat, lon):
    """Ground features at points (arrays); rows of NaN where no photograph."""
    gx, gy = A.pixel(np.asarray(lat, float), np.asarray(lon, float)); out = np.full((len(gx), len(CTX_NAMES)), np.nan, np.float32)
    ti = np.floor(gx / N).astype(int); tj = np.floor(gy / N).astype(int)
    for (i, jj) in set(zip(ti, tj)):
        t = ctx_tile(src, i, -(jj + 1))
        if t is None: continue
        m = (ti == i) & (tj == jj)
        cx = np.clip(((gx[m] - i * N) / G).astype(int), 0, N // G - 1); cy = np.clip(((gy[m] - jj * N) / G).astype(int), 0, N // G - 1)
        out[m] = t[cy, cx]
    return out


HW = 72
def shape_feats(args):
    """How well one outline matches a roof on the photograph: contrast of its inside against a ring
    about it, strength of the photograph's edges along its sides, evenness inside; at the best
    shift within about 9 m (the photographs and the map differ by that much) and with no shift."""
    src, poly = args
    from PIL import Image, ImageDraw
    gx, gy = A.pixel(poly[:, 0], poly[:, 1]); ext = max(gx.max() - gx.min(), gy.max() - gy.min())
    k = max(1, int(math.ceil(ext / (2 * HW - 44.0))))
    if k > 6: return None
    img, x0, y0 = A.window(src, poly[:, 0].mean(), poly[:, 1].mean(), HW * k)
    if np.isnan(img).mean() > 0.02: return None
    if np.isnan(img).any(): img = np.where(np.isnan(img), np.nanmean(img), img)
    if k > 1: img = img.reshape(2 * HW, k, 2 * HW, k).mean((1, 3))
    px, py = (gx - x0) / k, (gy - y0) / k
    im = Image.new('1', (2 * HW, 2 * HW)); ImageDraw.Draw(im).polygon(list(zip(px, py)), fill=1); M = np.asarray(im, bool)
    if M.sum() < 40: return None
    def dil(m, n):
        o = m.copy()
        for _ in range(n): o = o | np.roll(o, 1, 0) | np.roll(o, -1, 0) | np.roll(o, 1, 1) | np.roll(o, -1, 1)
        return o
    ring = dil(M, 16) & ~dil(M, 4); edge = dil(M, 3) & dil(~M, 3)
    g0, g1 = np.gradient(img); Gm = np.hypot(g0, g1); gm = Gm.mean() + 1e-3; sd = img.std() + 1e-3
    best = None; zero = None
    for dy in range(-16, 17, 4):
        for dx in range(-16, 17, 4):
            Ms = np.roll(np.roll(M, dy, 0), dx, 1); Rs = np.roll(np.roll(ring, dy, 0), dx, 1); Es = np.roll(np.roll(edge, dy, 0), dx, 1)
            c = abs(img[Ms].mean() - img[Rs].mean()) / sd; ed = Gm[Es].mean() / gm; hom = img[Ms].std() / sd
            sc = c + 0.5 * ed - 0.3 * hom
            if dx == 0 and dy == 0: zero = (c, ed, hom)
            if best is None or sc > best[0]: best = (sc, c, ed, hom, math.hypot(dx, dy))
    area = M.sum() * (0.59 * k) ** 2
    return [best[1], best[2], best[3], zero[0], zero[1], zero[2], best[4], math.log(area), float(k)]
SHAPE_NAMES = ['c_best', 'edge_best', 'hom_best', 'c_zero', 'edge_zero', 'hom_zero', 'shift', 'log_area', 'scale']

def load_candidates(src, path=None):
    year, kind, url, la0, la1 = A.SOURCES[src]
    d = np.load(path or os.path.join(ROOT, 'build/candidates.npz')); ll = d['latlon']; first = d['first']
    cen = np.array([ll[first[k]:first[k + 1]].mean(0) for k in range(len(d['id']))])
    have = set(tiles_on_disk(src)); ti = np.floor(A.merc(cen[:, 0], cen[:, 1])[0] / A.T).astype(int); tj = np.floor(A.merc(cen[:, 0], cen[:, 1])[1] / A.T).astype(int)
    keep = np.array([(la0 <= c[0] < la1) and ((i, j) in have) for c, i, j in zip(cen, ti, tj)])
    idx = np.nonzero(keep)[0]
    return dict(id=d['id'][idx], year=d['year'][idx], conf=d['conf'][idx], tag=d['tag'][idx], typ=d['typ'][idx], cen=cen[idx], polys=[ll[first[k]:first[k + 1]] for k in idx], tile=ti[idx] * 100003 + tj[idx])

def interior_points(poly, n=4):
    c = poly.mean(0); out = [c]
    for v in poly[np.linspace(0, len(poly) - 1, min(n, len(poly))).astype(int)]: out.append((c + v) / 2)
    return np.array(out)

def run(src):
    from sklearn.ensemble import HistGradientBoostingClassifier as HGB
    from scipy.spatial import cKDTree
    from multiprocessing import Pool
    Y = A.SOURCES[src][0]; C = load_candidates(src); n = len(C['id']); yr = C['year']
    print('%s (%d): %d outlines on the photograph; %d dated before it, %d dated after' % (src, Y, n, ((yr > 0) & (yr < Y)).sum(), (yr >= Y + 2).sum()), flush=True)
    coslat = math.cos(math.radians(C['cen'][:, 0].mean())); xy = np.column_stack([C['cen'][:, 1] * 111320 * coslat, C['cen'][:, 0] * 111320])
    old = (yr > 0) & (yr < Y); new = yr >= Y + 2
    # an outline dated after the photograph on a block where most others are too: ground that was open
    tr = cKDTree(xy); nb = tr.query_ball_point(xy, 100.0)
    newshare = np.array([(new[q].sum() / max(1, (old[q] | new[q]).sum())) for q in nb]); clean_new = new & (newshare >= 0.7); clean_old = old & (newshare <= 0.3)
    print(' on blocks then open: %d; on blocks then built: %d' % (clean_new.sum(), clean_old.sum()), flush=True)
    # ---- roofed ground: the ground's look where a roof was, against open ground, streets and tracks ----
    pts = []; lab = []; grp = []
    for k in np.nonzero(clean_old | clean_new)[0]:
        ip = interior_points(C['polys'][k]) if clean_old[k] else interior_points(C['polys'][k], 2)
        pts.append(ip); lab += [1 if clean_old[k] else 0] * len(ip); grp += [C['tile'][k]] * len(ip)
    meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(meta['lat0']))
    def unproj(xz): return np.column_stack([meta['lat0'] + np.degrees(-xz[:, 1] / meta['RM']), meta['lon0'] + np.degrees(xz[:, 0] / (meta['RN'] * cl))])
    sm = json.load(open(os.path.join(ROOT, 'build/scene_map.json'))); la0, la1 = A.SOURCES[src][3], A.SOURCES[src][4]
    open_pts = [unproj(np.array(sm['line'])[::6])]
    for kind, width, p in sm['roads']:
        if kind <= 1 and len(p) > 1:
            p = np.array(p); seg = np.vstack([a + (b - a) * t for a, b in zip(p[:-1], p[1:]) for t in np.linspace(0, 1, max(2, int(np.linalg.norm(b - a) / 40)))[:-1, None]]) if len(p) > 1 else p
            open_pts.append(unproj(seg))
    # lawns and trees: points 12 m apart inside cemeteries and parks, 25 m and more from any outline
    # (a summer photograph's tree crowns are as busy and as dark as roofs; they must be shown as not roofs)
    _oa = os.path.join(ROOT, 'build/open_areas.json'); green = 0
    if os.path.exists(_oa):
        from PIL import Image, ImageDraw
        ctree = cKDTree(xy)
        for kind, poly in json.load(open(_oa)):
            poly = np.array(poly)
            if poly[:, 0].max() < la0 or poly[:, 0].min() >= la1: continue
            px = np.column_stack([poly[:, 1] * 111320 * coslat, poly[:, 0] * 111320]); lo_, hi_ = px.min(0), px.max(0)
            W_, H_ = int((hi_[0] - lo_[0]) / 12) + 2, int((hi_[1] - lo_[1]) / 12) + 2
            if W_ * H_ > 4e6: continue
            im = Image.new('1', (W_, H_)); ImageDraw.Draw(im).polygon([((x - lo_[0]) / 12, (y - lo_[1]) / 12) for x, y in px], fill=1); m = np.asarray(im, bool)
            yy, xx = np.nonzero(m)
            if not len(yy): continue
            g = np.column_stack([lo_[0] + xx * 12.0, lo_[1] + yy * 12.0]); g = g[ctree.query(g)[0] > 25.0]
            if len(g) > 400: g = g[np.random.default_rng(len(g)).choice(len(g), 400, replace=False)]
            if len(g): open_pts.append(np.column_stack([g[:, 1] / 111320, g[:, 0] / (111320 * coslat)])); green += len(g)
    op = np.vstack(open_pts); op = op[(op[:, 0] >= la0) & (op[:, 0] < la1)]
    pts.append(op); lab += [0] * len(op); gi = np.floor(A.merc(op[:, 0], op[:, 1])[0] / A.T).astype(int) * 100003 + np.floor(A.merc(op[:, 0], op[:, 1])[1] / A.T).astype(int); grp += list(gi)
    P = np.vstack(pts); lab = np.array(lab); grp = np.array(grp); F = ctx_at(src, P[:, 0], P[:, 1]); ok = ~np.isnan(F).any(1); F, lab, grp = F[ok], lab[ok], grp[ok]
    print(' roofed-ground samples: %d roof, %d not (of which streets, track, cemeteries and parks %d; lawns and trees offered %d)' % ((lab == 1).sum(), (lab == 0).sum(), ok[-len(op):].sum(), green), flush=True)
    fold = (grp * 2654435761 % 5).astype(int)
    def cv(Xm, ym, fm, name):
        tp = fn = tn = fp = 0; pall = np.zeros(len(ym))
        for f in range(5):
            te = fm == f
            if te.sum() == 0 or len(set(ym[~te])) < 2: continue
            m = HGB(max_iter=150, learning_rate=0.1, class_weight='balanced', random_state=1).fit(Xm[~te], ym[~te]); pr = m.predict_proba(Xm[te])[:, 1]; pall[te] = pr
            tp += ((pr > 0.5) & (ym[te] == 1)).sum(); fn += ((pr <= 0.5) & (ym[te] == 1)).sum(); tn += ((pr <= 0.5) & (ym[te] == 0)).sum(); fp += ((pr > 0.5) & (ym[te] == 0)).sum()
        print(' %s, tested on tiles held out: roofs found %.1f%%, open ground rejected %.1f%% (n = %d, %d)' % (name, 100 * tp / max(1, tp + fn), 100 * tn / max(1, tn + fp), tp + fn, tn + fp), flush=True)
        return pall
    cv(F, lab, fold, 'roofed ground')
    mB = HGB(max_iter=150, learning_rate=0.1, class_weight='balanced', random_state=1).fit(F, lab)
    # ---- this outline is a roof: shape against the photograph, with the ground's look at its middle ----
    _sc = os.path.join(A.AIR, 'scores', src + '_shape.npy')          # the outline features, kept: they do not change unless the outlines do
    if os.path.exists(_sc) and len(np.load(_sc)) == n: sh = [None if np.isnan(r_).all() else list(r_) for r_ in np.load(_sc)]
    else:
        with Pool(4) as pool: sh = pool.map(shape_feats, [(src, p) for p in C['polys']], chunksize=200)
        os.makedirs(os.path.join(A.AIR, 'scores'), exist_ok=True); np.save(_sc, np.array([s_ if s_ is not None else [np.nan] * len(SHAPE_NAMES) for s_ in sh], np.float32))
    has = np.array([s is not None for s in sh]); S = np.array([s if s is not None else [np.nan] * len(SHAPE_NAMES) for s in sh], np.float32)
    Fc = ctx_at(src, C['cen'][:, 0], C['cen'][:, 1]); pBc = np.full(n, np.nan); okc = ~np.isnan(Fc).any(1); pBc[okc] = mB.predict_proba(Fc[okc])[:, 1]
    X = np.column_stack([S, Fc, pBc]); use = has & okc
    labA = np.where(old, 1, np.where(new, 0, -1)); trn = use & (labA >= 0); foldA = (C['tile'] * 2654435761 % 5).astype(int)
    pcv = np.full(n, np.nan); pcv[trn] = cv(X[trn], labA[trn], foldA[trn], 'this outline (all dated)')
    cl_ = trn & (clean_old | clean_new)
    if cl_.sum() > 50:
        pr = pcv[cl_]; yy = labA[cl_]; print('   of which on blocks plainly built or plainly open then: roofs found %.1f%%, open rejected %.1f%% (n = %d, %d)' % (100 * ((pr > 0.5) & (yy == 1)).sum() / max(1, (yy == 1).sum()), 100 * ((pr <= 0.5) & (yy == 0)).sum() / max(1, (yy == 0).sum()), (yy == 1).sum(), (yy == 0).sum()), flush=True)
    mA = HGB(max_iter=200, learning_rate=0.1, class_weight='balanced', random_state=1).fit(X[trn], labA[trn])
    pA = np.full(n, np.nan); pA[use] = mA.predict_proba(X[use])[:, 1]; pA[trn] = pcv[trn]            # dated outlines keep their held-out score
    os.makedirs(os.path.join(A.AIR, 'scores'), exist_ok=True)
    with open(os.path.join(A.AIR, 'scores', src + '.csv'), 'w', newline='') as f:
        w = csv.writer(f); w.writerow(['id', 'lat', 'lon', 'year', 'conf', 'tag', 'p_outline', 'p_ground', 'later_share'])     # later_share: of the dated outlines within 100 m, the share dated after the photograph
        for k in range(n): w.writerow([C['id'][k], '%.6f' % C['cen'][k, 0], '%.6f' % C['cen'][k, 1], yr[k] or '', C['conf'][k], C['tag'][k], '' if np.isnan(pA[k]) else '%.3f' % pA[k], '' if np.isnan(pBc[k]) else '%.3f' % pBc[k], '%.2f' % newshare[k]])
    pickle.dump({'ground': mB, 'outline': mA, 'year': Y}, open(os.path.join(A.AIR, 'scores', src + '.pkl'), 'wb'))
    # ---- the roofed-ground map ----
    os.makedirs(os.path.join(A.AIR, 'roof', src), exist_ok=True); nt = 0
    for (i, j) in tiles_on_disk(src):
        t = ctx_tile(src, i, j)
        if t is None: continue
        pr = mB.predict_proba(t.reshape(-1, t.shape[-1]))[:, 1].reshape(t.shape[:2]); np.save(os.path.join(A.AIR, 'roof', src, '%d_%d.npy' % (i, j)), (pr * 255).astype(np.uint8)); nt += 1
    und = (yr == 0) & use
    print(' no year on record: %d outlines; a roof on the photograph (p > 0.5): %d; clearly not (p < 0.25): %d; map tiles %d' % (und.sum(), (pA[und] > 0.5).sum(), (pA[und] < 0.25).sum(), nt), flush=True)

def more(src, path=None, which='bends'):
    """Verdicts for the outlines beyond the two bends of the 'L' that scores/<src>.csv has none for, by the two readings learned when it was made."""
    from scipy.spatial import cKDTree
    from multiprocessing import Pool
    Y = A.SOURCES[src][0]; M = pickle.load(open(os.path.join(A.AIR, 'scores', src + '.pkl'), 'rb')); OUT = os.path.join(A.AIR, 'scores', src + ('_more.csv' if which == 'bends' else '_%s.csv' % which)); had = {int(r['id']) for f in glob.glob(os.path.join(A.AIR, 'scores', src + '*.csv')) if f != OUT for r in csv.DictReader(open(f))}
    ts = tiles_on_disk(src)
    with Pool(2) as pool: print(src, 'tiles', len(ts), 'described anew', sum(pool.imap_unordered(do_ctx, [(src, i, j) for i, j in ts], chunksize=4)), flush=True)
    C = load_candidates(src, path); yr = C['year']; old = (yr > 0) & (yr < Y); new = yr >= Y + 2; coslat = math.cos(math.radians(C['cen'][:, 0].mean())); xy = np.column_stack([C['cen'][:, 1] * 111320 * coslat, C['cen'][:, 0] * 111320])
    import view_ground
    far = view_ground.beyond(C['cen'][:, 0], C['cen'][:, 1], which); k = np.array([i for i in range(len(yr)) if far[i] and int(C['id'][i]) not in had]); nb = cKDTree(xy).query_ball_point(xy[k], 100.0); later = np.array([new[q].sum() / max(1, (old[q] | new[q]).sum()) for q in nb])
    with Pool(2) as pool: sh = pool.map(shape_feats, [(src, C['polys'][i]) for i in k], chunksize=100)
    has = np.array([s is not None for s in sh]); S = np.array([s if s is not None else [np.nan] * len(SHAPE_NAMES) for s in sh], np.float32); F = ctx_at(src, C['cen'][k, 0], C['cen'][k, 1]); ok = ~np.isnan(F).any(1)
    pB = np.full(len(k), np.nan); pB[ok] = M['ground'].predict_proba(F[ok])[:, 1]; use = has & ok; pA = np.full(len(k), np.nan); pA[use] = M['outline'].predict_proba(np.column_stack([S, F, pB])[use])[:, 1]
    with open(OUT, 'w', newline='') as f:
        w = csv.writer(f); w.writerow(['id', 'lat', 'lon', 'year', 'conf', 'tag', 'p_outline', 'p_ground', 'later_share'])
        for n, i in enumerate(k): w.writerow([C['id'][i], '%.6f' % C['cen'][i, 0], '%.6f' % C['cen'][i, 1], yr[i] or '', C['conf'][i], C['tag'][i], '' if np.isnan(pA[n]) else '%.3f' % pA[n], '' if np.isnan(pB[n]) else '%.3f' % pB[n], '%.2f' % later[n]])
    nt = 0
    for (i, j) in ts:
        p = os.path.join(A.AIR, 'roof', src, '%d_%d.npy' % (i, j)); t = None if os.path.exists(p) else ctx_tile(src, i, j)
        if t is not None: np.save(p, (M['ground'].predict_proba(t.reshape(-1, t.shape[-1]))[:, 1].reshape(t.shape[:2]) * 255).astype(np.uint8)); nt += 1
    o, a, u = old[k] & use, new[k] & use, (yr[k] == 0) & use
    print('%d outlines judged that had no verdict, %d tiles of the roofed-ground map more. Dated before the photograph: %d, found on it %.1f%%; dated after: %d, of them passed for a roof %.1f%%; no year: %d, a roof %d, clearly none %d' %
          (use.sum(), nt, o.sum(), 100 * (pA[o] > 0.5).mean() if o.any() else 0, a.sum(), 100 * (pA[a] > 0.5).mean() if a.any() else 0, u.sum(), (pA[u] > 0.5).sum(), (pA[u] < 0.25).sum()), flush=True)

def tiles_on_disk(src): return [tuple(map(int, os.path.basename(f)[:-4].rsplit('_', 1))) for f in glob.glob(os.path.join(A.AIR, src, '*.jpg'))]

if __name__ == '__main__':
    cmd, src = sys.argv[1], sys.argv[2]
    if cmd == 'ctx':
        from multiprocessing import Pool
        ts = tiles_on_disk(src)
        with Pool(4) as pool: n = sum(pool.imap_unordered(do_ctx, [(src, i, j) for i, j in ts], chunksize=4))
        print(src, 'tiles', len(ts), 'made', n)
    elif cmd == 'run': run(src)
    elif cmd == 'more': more(src, next((a for a in sys.argv[3:] if a.endswith('.npz')), None), 'ravenswood' if 'ravenswood' in sys.argv[3:] else 'bends')
