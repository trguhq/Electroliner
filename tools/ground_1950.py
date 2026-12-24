"""Ground that is not as it lay in 1950, put back.

The elevation data is of today. Where a road built since 1950 has been dug through ground the line's own tracks lay on,
the survey shows the cut, and everything made from the survey inherits it: the ground itself, a steel span under any
track that crosses the cut, a deck on any road of 1950 that today is carried over it. The streets themselves are left
out by tools/ways_not_in_1950.py; this puts their earthworks back.

Each place is a strip about a line of (lat, lon) points, `half` metres either side, or a closed outline (`half` 0). Inside
it the survey's heights are replaced by heights carried across, in straight lines, from the ground standing just outside
it (a triangulation of that rim): level ground stays level, and a slope is carried on as a slope. Nothing outside the
places listed is touched.

tools/build_route.py and tools/build_branches.py both read the survey, and both call refill() on each raster as they
load it, so the line's own ground, the ground grid and the side tracks all stand on the same restored ground.
"""
import math
import numpy as np

# The 24th Street connector at North Chicago (42.58 mi): a road of the expressway's time from Commonwealth Avenue under
# the expressway (which lies on our own roadbed there), under the Shore Line's roadbed and under Sheridan Road, round a
# loop and up to Sheridan Road; and the storm-water basin dug beside it, on Pettibone Yard's ground. The county's air
# photograph of 1946 shows the yard's tracks where the basin is and no road, cut or loop (the owner, 24 December 2026:
# "remove that whole loop bridge anything obviously that wasn't there"). The lines are today's map's own centre lines of
# the connector's two roadways and of the loop's.
PLACES = [
    {'what': "the 24th Street connector's cut and the basin beside it, North Chicago", 'half': 32.0, 'lines': [
        [(42.315831, -87.846649), (42.315771, -87.846481), (42.315635, -87.8461), (42.315465, -87.84562), (42.315375, -87.845369),
         (42.315356, -87.845315), (42.315207, -87.844922), (42.315002, -87.844324), (42.314931, -87.844122), (42.314882, -87.843973),
         (42.314853, -87.843844), (42.314841, -87.843755)],
        [(42.315952, -87.846646), (42.315884, -87.846458), (42.315647, -87.845798), (42.315562, -87.845563), (42.315452, -87.845259),
         (42.315426, -87.845187), (42.31531, -87.844859), (42.315106, -87.844287)],
        [(42.314841, -87.843755), (42.31484, -87.84366), (42.314859, -87.843464), (42.314909, -87.843302), (42.315002, -87.843146),
         (42.31511, -87.843024), (42.315241, -87.84294), (42.315379, -87.842903), (42.31553, -87.842901), (42.315665, -87.84296),
         (42.315794, -87.843059), (42.315884, -87.843153), (42.31595, -87.84328), (42.316024, -87.843465)],
        [(42.315923, -87.843472), (42.315877, -87.843356), (42.315802, -87.843231), (42.31574, -87.84315), (42.315629, -87.843072),
         (42.315541, -87.843033), (42.315458, -87.843018), (42.315401, -87.84302), (42.315337, -87.843032), (42.31526, -87.843062),
         (42.315208, -87.843096), (42.315151, -87.843143), (42.315109, -87.84319), (42.315067, -87.84325), (42.315018, -87.843339),
         (42.314985, -87.843419), (42.314956, -87.843537), (42.314945, -87.843608), (42.314944, -87.843699), (42.314954, -87.843813),
         (42.31498, -87.84393), (42.315106, -87.844287)]],
     # (the basin: a three-cornered hollow 9 m deep between Commonwealth Avenue and the roadbed, its outline read off the survey)
     'outline': [(42.315586, -87.846462), (42.315377, -87.845324), (42.315256, -87.845324), (42.313606, -87.846309), (42.313606, -87.846462)]},
]
RM_ = 6371000.0 * math.pi / 180.0        # metres to a degree of latitude, near enough for a mask a few hundred metres across


def _mask(shape, box, place):
    """the raster's cells inside one place, as (rows, columns, mask over that window), or None if it lies off the raster"""
    H, W = shape; half = float(place.get('half', 0.0))
    pts = [p for l in place.get('lines', []) for p in l] + list(place.get('outline', []))
    la0 = min(p[0] for p in pts); la1 = max(p[0] for p in pts); lo0 = min(p[1] for p in pts); lo1 = max(p[1] for p in pts)
    mlat = (la0 + la1) / 2; kx = RM_ * math.cos(math.radians(mlat)); pad = half + 30.0
    if la1 + pad / RM_ < box[1] or la0 - pad / RM_ > box[3] or lo1 + pad / kx < box[0] or lo0 - pad / kx > box[2]: return None
    c0 = max(0, int((lo0 - pad / kx - box[0]) / (box[2] - box[0]) * W)); c1 = min(W, int((lo1 + pad / kx - box[0]) / (box[2] - box[0]) * W) + 2)
    r0 = max(0, int((box[3] - la1 - pad / RM_) / (box[3] - box[1]) * H)); r1 = min(H, int((box[3] - la0 + pad / RM_) / (box[3] - box[1]) * H) + 2)
    if c1 - c0 < 3 or r1 - r0 < 3: return None
    lon = box[0] + (np.arange(c0, c1) + 0.5) / W * (box[2] - box[0]); lat = box[3] - (np.arange(r0, r1) + 0.5) / H * (box[3] - box[1])
    X, Y = np.meshgrid((lon - lo0) * kx, (lat - la0) * RM_)
    m = np.zeros(X.shape, bool)
    for l in place.get('lines', []):
        q = np.array([((lo - lo0) * kx, (la - la0) * RM_) for la, lo in l])
        for a, b in zip(q[:-1], q[1:]):
            ab = b - a; t = np.clip(((X - a[0]) * ab[0] + (Y - a[1]) * ab[1]) / max(float(ab @ ab), 1e-9), 0, 1)
            m |= np.hypot(X - a[0] - t * ab[0], Y - a[1] - t * ab[1]) < half
    if place.get('outline'):
        from matplotlib.path import Path
        q = [((lo - lo0) * kx, (la - la0) * RM_) for la, lo in place['outline']]
        m |= Path(q).contains_points(np.stack([X.ravel(), Y.ravel()], 1)).reshape(X.shape)
    return (r0, r1, c0, c1, m, X, Y)


def refill(d, box, say=None):
    """put the 1950 ground back into one elevation raster `d` (rows from the north, box = west, south, east, north), in place"""
    from scipy.ndimage import binary_dilation
    from scipy.interpolate import griddata
    n = 0
    for place in PLACES:
        w = _mask(d.shape, box, place)
        if w is None: continue
        r0, r1, c0, c1, m, X, Y = w
        if not m.any() or m[0].any() or m[-1].any() or m[:, 0].any() or m[:, -1].any(): continue      # (it must lie whole on this raster, rim and all)
        rim = binary_dilation(m, iterations=2) & ~m
        sub = d[r0:r1, c0:c1]
        v = griddata(np.stack([X[rim], Y[rim]], 1), sub[rim], np.stack([X[m], Y[m]], 1), method='linear')
        bad = np.isnan(v)
        if bad.any(): v[bad] = griddata(np.stack([X[rim], Y[rim]], 1), sub[rim], np.stack([X[m][bad], Y[m][bad]], 1), method='nearest')
        was = sub[m].copy(); sub[m] = v; n += 1
        if say: say('ground put back as in 1950, %s: %d cells of the survey, raised by up to %.1f m and lowered by up to %.1f m' % (place['what'], int(m.sum()), float((v - was).max()), float((was - v).max())))
    return n
