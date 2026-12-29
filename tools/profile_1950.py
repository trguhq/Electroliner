"""The railroad's own heights about 1950, where today's ground no longer tells them: data/profile_1950.json.

Every height of the line comes from today's survey of the ground (tools/build_route.py: the ground under the track, evened
out, and the rail 0.55 m over it). Since the railroad went in 1963 its banks have been dug off in places and its cuttings
filled, and the rails so found climb over the fill and dip where the bank was. The file names such stretches. For each it
gives places on the line (latitude, longitude) with the rail's height there about 1950, what that rests on and how sure it
is, and how the earthwork stood: the slopes of its bank and of its cutting, and the openings in its bank (a street or a
stream that passed under a bridge).

Two things are made of a stretch, by the one reading of it here:
 - the rails (rails(), called by tools/build_route.py once the line's own heights are made): straight grades between the
   places, the corners between two grades rounded into vertical curves (a Gaussian of `curve` metres, 40 if not given),
   eased into the line's own heights over the first and last `ease` metres of the stretch (150 if not given). At its two
   ends a stretch changes nothing: they are put where the line's own heights are right;
 - the ground: the roadbed level across both tracks (and further to the right where `right` says a cutting's floor was
   wider) at the rails' height less the ballast, and from its edges a slope each
   way, up where the land is higher (a cutting) and down where it is lower (a bank). The survey's own height is kept
   wherever it already lies between the two slopes, so that a bank or a cutting that still stands is left as it is, and
   nothing beyond the earthwork's own foot or rim is touched. In an opening the bank is not raised. tools/build_route.py
   lays it on the ground as it asks for it, point by point (heights()), after the later roads' earthworks are taken out;
   tools/build_branches.py has it laid in the elevation rasters by tools/ground_1950.py's refill() (earthworks()), so
   that the line, the ground about it and the side tracks all stand on the same ground.

The file also lists what passed over and under the line where neither today's map nor today's ground says so: `under`
(a street under a railway bridge, built whatever the ground shows: tools/build_route.py), `whole` (a stretch of bank
with no opening in 1950, though a street is cut through it today: tools/build_route.py), `over` (a street carried over
the line: tools/build_scene.py) and `railroads` (another railroad's track that today's map has not, which crossed the
line: tools/build_branches.py).

  python3 tools/profile_1950.py            what the file holds, laid on the line as last built (build/route_line.npy)
"""
import json, math, os
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, 'data/profile_1950.json')
BALLAST = 0.55                 # the rail over the roadbed (tools/build_route.py)
TIE = 'as the line has it'     # a place's fourth entry: the line's own height stands there
LEFT, RIGHT = -7.2, 3.2        # the roadbed's edges from our (northbound) track: the second track 3.96 m to the left, and 3.2 m beyond each (the drawn formation's 2.7 m and a shoulder)
REACH = 60.0                   # no earthwork reaches further from the roadbed's edge
RAMP = 3.0                     # an opening's sides: the bank is whole this far beyond the opening's half width


def load():
    return json.load(open(DATA)) if os.path.exists(DATA) else {'stretches': []}


class Track:
    """the stretches of the file laid on a line: for each the stations it covers, the rails' height at each and how far it stands in the line's own place"""
    def __init__(self): self.stretches = []


def _smooth(u): u = np.clip(u, 0.0, 1.0); return u * u * (3 - 2 * u)


def lay(line, lat0, lon0, RN, RM, step=5.0, say=None):
    """the stretches on a line of stations `step` metres apart (east, north in metres about lat0, lon0)"""
    from scipy.spatial import cKDTree
    line = np.asarray(line, float); cos0 = math.cos(math.radians(lat0))
    def en(lat, lon): return np.stack([np.radians(np.asarray(lon, float) - lon0) * RN * cos0, np.radians(np.asarray(lat, float) - lat0) * RM], axis=-1)
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]
    tree = cKDTree(line); T = Track(); T.line, T.tan, T.step, T.en = line, tan, step, en
    T.lat0, T.lon0, T.RN, T.RM, T.cos0 = lat0, lon0, RN, RM, cos0
    def along(lat, lon):
        p = en(lat, lon); d, k = tree.query(p); return float(k * step + (p - line[k]) @ tan[k]), float(d)
    T.along = along
    for z in load().get('stretches', []):
        at = [along(p[0], p[1]) for p in z['points']]; s = np.array([a[0] for a in at]); h = np.array([float(p[2]) for p in z['points']])
        if min(a[1] for a in at) > 200.0: continue                                  # (not on this line at all: another line's build)
        if max(a[1] for a in at) > 25.0 or (np.diff(s) < 20.0).any():
            if say: say('%s: NOT laid at its heights of 1950 (the line does not pass where it did: a place %.0f m off it, or out of order)' % (z['name'], max(a[1] for a in at)))
            continue
        k0, k1 = int(math.ceil(s[0] / step)), int(math.floor(s[-1] / step)); sk = np.arange(k0, k1 + 1) * step
        ease = float(z.get('ease', 150.0))
        Z = dict(z); Z['k0'], Z['k1'], Z['s'] = k0, k1, sk; Z['at'], Z['h'] = s, h; Z['rail'] = _grades(s, h, float(z.get('curve', 40.0)), sk); Z['w'] = _smooth(np.minimum(sk - s[0], s[-1] - sk) / ease)
        # the roadbed's right edge, where the floor of a cutting was wider than the two tracks (`right`: places and metres from our track)
        Z['R'] = np.interp(sk, [along(q[0], q[1])[0] for q in z['right']], [float(q[2]) for q in z['right']]) if z.get('right') else np.full(len(sk), RIGHT)
        T.stretches.append(Z)
    return T


def _grades(s, h, sig, sk):
    """rail heights at the stations sk: straight grades between the places (s, h), carried on beyond the two ends, the corners rounded (a Gaussian of sig metres)"""
    pad = 4 * sig; u = np.arange(s[0] - pad, s[-1] + pad + 0.5, 1.0)
    g = np.interp(u, s, h); lo, hi = u < s[0], u > s[-1]
    g[lo] = h[0] + (u[lo] - s[0]) * (h[1] - h[0]) / (s[1] - s[0]); g[hi] = h[-1] + (u[hi] - s[-1]) * (h[-1] - h[-2]) / (s[-1] - s[-2])
    m = int(3 * sig); kern = np.exp(-0.5 * (np.arange(-m, m + 1) / sig) ** 2); kern /= kern.sum()
    g = np.convolve(np.concatenate([g[0] + (g[0] - g[1]) * np.arange(m, 0, -1), g, g[-1] + (g[-1] - g[-2]) * np.arange(1, m + 1)]), kern, 'valid')
    return np.interp(sk, u, g)


def from_build(build=None):
    """the same from the line as tools/build_route.py last wrote it (x east, z south), for the tools that run after it"""
    build = build or os.path.join(ROOT, 'build'); meta = json.load(open(os.path.join(build, 'route_meta.json'))); l = np.load(os.path.join(build, 'route_line.npy'))
    return lay(np.column_stack([l[:, 0], -l[:, 1]]), meta['lat0'], meta['lon0'], meta['RN'], meta['RM'], meta.get('step', 5.0))


def rails(T, rail, say=None):
    """the line's own rail heights with each stretch at its heights of 1950, in place. A place marked `as the line has it` (a stretch's two ends, and
    any other where the line's own height is to stand) takes the height the line has there now, whatever the file says: the file's figure is what
    that was when the stretch was written, and serves the ground, which is laid before the rails are made."""
    S = np.arange(len(rail)) * T.step
    for Z in T.stretches:
        a, b = Z['k0'], Z['k1'] + 1; was = rail[a:b].copy()
        h = np.array([np.interp(s_, S, rail) if p_[3] == TIE else h_ for s_, h_, p_ in zip(Z['at'], Z['h'], Z['points'])])
        rail[a:b] = was + Z['w'] * (_grades(Z['at'], h, float(Z.get('curve', 40.0)), Z['s']) - was); by = rail[a:b] - was
        if say: say('%s: the rails at their heights of 1950 from s = %.0f to %.0f (%.2f to %.2f mi); raised by up to %.1f m, lowered by up to %.1f m; steepest grade %.1f per mille; the line\'s own heights at the places it gives them: %s (the file: %s)' %
                    (Z['name'], Z['s'][0], Z['s'][-1], Z['s'][0] / 1609.344, Z['s'][-1] / 1609.344, max(by.max(), 0.0), max(-by.min(), 0.0), np.abs(np.diff(rail[max(a - 1, 0):b + 1])).max() / T.step * 1000,
                     ', '.join('%.2f' % v for v, p_ in zip(h, Z['points']) if p_[3] == TIE), ', '.join('%.2f' % p_[2] for p_ in Z['points'] if p_[3] == TIE)))
    return rail


def _laid(T, Z, p, sub):
    """the heights `sub` of the ground at points p (east, north) with one stretch's bank and cutting laid on them, in place; returns how much each changed (None: none is near it)"""
    from scipy.spatial import cKDTree
    L = T.line[Z['k0']:Z['k1'] + 1]; tg = T.tan[Z['k0']:Z['k1'] + 1]; pad = REACH + 20.0
    if '_box' not in Z: Z['_box'] = (L[:, 0].min() - pad, L[:, 0].max() + pad, L[:, 1].min() - pad, L[:, 1].max() + pad); Z['_tree'] = cKDTree(L)
    b = Z['_box']; near = np.nonzero((p[:, 0] > b[0]) & (p[:, 0] < b[1]) & (p[:, 1] > b[2]) & (p[:, 1] < b[3]) & np.isfinite(sub))[0]
    if not len(near): return None
    dist, k = Z['_tree'].query(p[near], distance_upper_bound=REACH + 15.0); ok = np.isfinite(dist); near, k = near[ok], k[ok]
    if not len(near): return None
    q = p[near]; rel = q - L[k]; al = (rel * tg[k]).sum(1); off = rel[:, 0] * tg[k, 1] - rel[:, 1] * tg[k, 0]      # along the line from its nearest station, and to the right of it
    s = Z['s'][k] + al; w = np.interp(s, Z['s'], Z['w'], left=0.0, right=0.0); t = np.maximum(0.0, np.maximum(off - np.interp(s, Z['s'], Z['R']), LEFT - off))
    use = (w > 0) & (t < REACH)
    if not use.any(): return None
    near, q, s, w, t = near[use], q[use], s[use], w[use], t[use]; g = sub[near]
    F = np.interp(s, Z['s'], Z['rail']) - BALLAST; sl = Z.get('slopes', {}); kb, kc = float(sl.get('bank', 1.5)), float(sl.get('cut', 1.5))
    whole = np.ones(len(q))                                                      # 0 in an opening of the bank
    for o in Z.get('openings', []):
        a, c = T.en(*o['line'][0]), T.en(*o['line'][1]); ac = (c - a) / np.linalg.norm(c - a)
        across = np.abs((q[:, 0] - a[0]) * ac[1] - (q[:, 1] - a[1]) * ac[0]); whole = np.minimum(whole, _smooth((across - float(o['half'])) / RAMP))
    v = g + whole * (np.maximum(g, F - t / kb) - g); v = np.minimum(v, F + t / kc); by = np.zeros(len(sub)); by[near] = w * (v - g)
    sub[near] = g + by[near]; Z['_up'] = max(Z.get('_up', 0.0), float(by.max())); Z['_down'] = max(Z.get('_down', 0.0), float(-by.min()))
    return by


def heights(T, p, h):
    """the ground's heights h at points p (east, north; any shape) with the banks and cuttings of 1950 laid on them: for tools/build_route.py, which
    asks for the ground point by point and takes the later roads' earthworks out of it first (the freeway of the 1960s lies across the bank at
    Bolivar Avenue, Milwaukee: laid in the rasters, the bank would be taken out with the freeway's)"""
    shp = np.shape(h); p = np.asarray(p, float).reshape(-1, 2); out = np.array(h, float).reshape(-1)
    for Z in T.stretches:
        if Z.get('ground', True): _laid(T, Z, p, out)
    return out.reshape(shp)


def laid(T, say):
    """say what heights() has laid so far"""
    for Z in T.stretches:
        if '_up' in Z: say('ground laid as in 1950, the railroad\'s own bank and cutting, %s: raised by up to %.1f m and lowered by up to %.1f m' % (Z['name'], Z['_up'], Z['_down']))


def earthworks(d, box, T, say=None):
    """the same laid in one elevation raster `d` (rows from the north, box = west, south, east, north), in place: for tools/build_branches.py, by way of tools/ground_1950.py's refill()"""
    n = 0; H, W = d.shape
    for Z in T.stretches:
        if not Z.get('ground', True): continue
        L = T.line[Z['k0']:Z['k1'] + 1]; pad = REACH + 20.0
        e0, e1, n0, n1 = L[:, 0].min() - pad, L[:, 0].max() + pad, L[:, 1].min() - pad, L[:, 1].max() + pad
        lo0, lo1 = T.lon0 + math.degrees(e0 / (T.RN * T.cos0)), T.lon0 + math.degrees(e1 / (T.RN * T.cos0)); la0, la1 = T.lat0 + math.degrees(n0 / T.RM), T.lat0 + math.degrees(n1 / T.RM)
        c0 = max(0, int((lo0 - box[0]) / (box[2] - box[0]) * W)); c1 = min(W, int((lo1 - box[0]) / (box[2] - box[0]) * W) + 2)
        r0 = max(0, int((box[3] - la1) / (box[3] - box[1]) * H)); r1 = min(H, int((box[3] - la0) / (box[3] - box[1]) * H) + 2)
        if c1 <= c0 or r1 <= r0: continue
        lat, lon = np.meshgrid(box[3] - (np.arange(r0, r1) + 0.5) / H * (box[3] - box[1]), box[0] + (np.arange(c0, c1) + 0.5) / W * (box[2] - box[0]), indexing='ij')
        sub = d[r0:r1, c0:c1].ravel().copy(); by = _laid(T, Z, T.en(lat.ravel(), lon.ravel()), sub)
        if by is None or not (np.abs(by) > 0.005).any(): continue
        d[r0:r1, c0:c1] = sub.reshape(r1 - r0, c1 - c0); n += 1
        if say: say('ground laid as in 1950, the railroad\'s own bank and cutting, %s: %d cells of the survey, raised by up to %.1f m and lowered by up to %.1f m' % (Z['name'], int((np.abs(by) > 0.05).sum()), max(float(by.max()), 0.0), max(float(-by.min()), 0.0)))
    return n


if __name__ == '__main__':
    T = from_build(); D = load()
    for Z in T.stretches:
        gr = np.diff(Z['rail']) / T.step * 1000
        print('%s: s = %.0f to %.0f (%.2f to %.2f mi), %d places; rails %.1f to %.1f m; grades %.1f to %+.1f per mille; %s' %
              (Z['name'], Z['s'][0], Z['s'][-1], Z['s'][0] / 1609.344, Z['s'][-1] / 1609.344, len(Z['points']), Z['rail'].min(), Z['rail'].max(), gr.min(), gr.max(), 'rails and ground' if Z.get('ground', True) else 'rails only'))
        for o in Z.get('openings', []): print('    opening: %s, %.0f m either side of its line, at s = %.0f' % (o['name'], o['half'], T.along(*np.mean(o['line'], axis=0))[0]))
    for key, what in (('under', 'a street under the line'), ('over', 'a street over the line')):
        for c in D.get(key, []): print('%s: %s, s = %.0f (%.2f mi)' % (what, c['name'], T.along(*c['at'])[0], T.along(*c['at'])[0] / 1609.344))
    for c in D.get('whole', []): print('the bank whole: %s, s = %.0f to %.0f' % (c['name'], T.along(*c['from'])[0], T.along(*c['to'])[0]))
    for c in D.get('railroads', []): print('another railroad\'s track: %s, %d points' % (c['name'], len(c['pts'])))
