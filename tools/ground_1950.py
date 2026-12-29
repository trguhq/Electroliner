"""Ground that is not as it lay in 1950, put back.

The elevation data is of today. Where a road built since 1950 has been dug through ground the line's own tracks lay on,
the survey shows the cut, and everything made from the survey inherits it: the ground itself, a steel span under any
track that crosses the cut, a deck on any road of 1950 that today is carried over it. The streets themselves are left
out by tools/ways_not_in_1950.py; this puts their earthworks back.

Each place is a strip about a line of (lat, lon) points, `half` metres either side, or a closed outline (`half` 0). Inside
it the survey's heights are replaced by the smooth surface that hangs between the heights of the ground standing just
outside it, as a membrane stretched over that rim would (each cell the mean of its four neighbours: Laplace's equation,
solved outright): level ground stays level, a slope is carried on as a slope, and there is no crease anywhere inside.
(Up to 0.2.82 the heights were carried across in straight lines over a triangulation of the rim. That left the creases
of the triangles in the ground, and where Sheridan Road now lies at the level of the land, on what was the connector's
cut, they stood up through its roadway.) Nothing outside the places listed is touched.

A place that was graded to a plan of its own, which nothing about its rim tells, gives its whole surface instead (`surface`: the
heights at latitudes and longitudes, nan where the survey's stand; what the survey has lower than `water` is left): the Illinois
Central's yard north of Monroe Street, Chicago (tools/ic_yard.py), under the decks of today's parks.

The railroad's own banks and cuttings, where they have been dug off or filled since it went, are laid last, from the heights of
1950 in data/profile_1950.json (tools/profile_1950.py): they follow the line, so refill() is given the line they are laid on (`track`).
tools/build_branches.py gives it; tools/build_route.py does not, and lays the same earthworks itself on the ground as it asks for it,
after it has taken the freeways' own earthworks out (one of which lies across the railroad's bank in Milwaukee).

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
     'outline': [(42.315586, -87.846462), (42.315377, -87.845324), (42.315256, -87.845324), (42.313606, -87.846309), (42.313606, -87.846462)],
     # (Sheridan Road, which today is carried over the cut on a bridge, lay on the land in 1950: its roadbed is carried
     # straight across from where it stands on the land either side, 9 m each way from its middle, and the ground about it
     # hangs from that as from the rim. Without this the road dipped a metre into the filled cut and climbed out again.)
     'carry': [{'half': 9.0, 'line': [(42.31456, -87.84457), (42.31543, -87.84413)]}]},
]
# The Edens Expressway, opened in December 1951, from Glenview to Lake Cook Road: it lies on the land but where a road of 1950
# crosses it on a bridge, and there the survey has a cut under the road (5 m at Winnetka Road) or the road's banks up to the bridge
# (4 to 5 m), with the ramps. In 1950 those roads crossed old US 41 and the fields on the level (the county's photograph of 1938).
# Outlines read off the survey's relief; tools/ways_not_in_1950.py takes the bridges.
for what_, outline_ in [
    ('Glenview Road', [(42.068939, -87.759351), (42.068957, -87.757842), (42.069173, -87.757057), (42.069173, -87.756272), (42.068957, -87.755790), (42.068921, -87.754220), (42.068885, -87.752892), (42.068399, -87.752892), (42.068327, -87.754220), (42.068291, -87.755790), (42.068075, -87.755971), (42.068075, -87.756755), (42.068291, -87.757238), (42.068327, -87.759351)]),
    ('Lake Avenue', [(42.079743, -87.761223), (42.079914, -87.760317), (42.080589, -87.760559), (42.081111, -87.760076), (42.081219, -87.759231), (42.081219, -87.758144), (42.081057, -87.757299), (42.080589, -87.756695), (42.079914, -87.756937), (42.079743, -87.756031), (42.079257, -87.756031), (42.078951, -87.757057), (42.078653, -87.757963), (42.078653, -87.759170), (42.078951, -87.760076), (42.079257, -87.761223)]),
    ('Winnetka Road', [(42.096543, -87.765062), (42.096543, -87.763456), (42.094472, -87.762164), (42.094247, -87.761947), (42.093887, -87.761766), (42.091861, -87.760438), (42.091861, -87.761947), (42.093797, -87.763396), (42.093887, -87.763758), (42.094247, -87.763879), (42.094607, -87.763782)]),
    ('Willow Road', [(42.101656, -87.769747), (42.101971, -87.769445), (42.102512, -87.769566), (42.102872, -87.768841), (42.103052, -87.767875), (42.103142, -87.766306), (42.102602, -87.765642), (42.101971, -87.765340), (42.101611, -87.765219), (42.101206, -87.765219), (42.100801, -87.766185), (42.099405, -87.765279), (42.099405, -87.767006), (42.100603, -87.767779), (42.100873, -87.768479), (42.101161, -87.769747)]),
    ('Tower Road', [(42.116457, -87.779707), (42.116691, -87.778379), (42.117141, -87.778077), (42.117502, -87.776749), (42.116781, -87.776025), (42.116457, -87.774395), (42.115827, -87.774250), (42.115593, -87.775965), (42.115476, -87.776930), (42.115026, -87.777112), (42.114999, -87.778259), (42.114999, -87.779164), (42.115611, -87.779104), (42.115791, -87.779707)]),
    ('Dundee Road', [(42.138164, -87.791419), (42.138362, -87.790549), (42.138992, -87.790549), (42.139442, -87.789825), (42.139424, -87.788014), (42.139352, -87.786927), (42.138632, -87.786263), (42.138317, -87.786082), (42.138164, -87.784971), (42.137641, -87.784971), (42.137533, -87.786203), (42.137191, -87.786686), (42.136561, -87.787108), (42.136561, -87.788014), (42.137236, -87.788376), (42.137371, -87.789704), (42.137623, -87.791419)]),
    ('Lake Cook Road', [(42.152820, -87.801066), (42.153019, -87.799858), (42.153739, -87.799496), (42.153739, -87.798651), (42.153199, -87.797866), (42.152874, -87.796478), (42.152802, -87.795632), (42.152298, -87.795632), (42.152118, -87.796961), (42.151488, -87.797504), (42.151218, -87.797926), (42.151218, -87.798772), (42.151938, -87.799013), (42.152208, -87.800100), (42.152280, -87.801066)])]:
    PLACES.append({'what': "the Edens Expressway's crossing of " + what_, 'half': 0.0, 'outline': outline_})
# (end of the expressway's crossings)
# Four more roads of 1950 that later bridges carry over an expressway: their banks (4 to 5 m), and the cut Highway 41 was moved
# into at Clavey Road (5 m). The photographs of 1938 and 1946 have each of them level, across fields or across old US 41.
for what_, half_, where_ in [
    ('Church Street, Skokie, over the Edens Expressway', 38.0, {'lines': [[(42.048147, -87.763621), (42.048106, -87.760494)]]}),
    ('Old Orchard Road, Skokie, over the Edens Expressway', 44.0, {'lines': [[(42.062515, -87.756898), (42.062505, -87.753124)]]}),
    ("Dempster Street, Skokie, over the Edens Expressway, with the interchange's loops and mounds", 0.0, {'outline': [(42.039359, -87.763353), (42.039550, -87.762794), (42.039715, -87.762225), (42.039933, -87.761674), (42.040268, -87.761346), (42.040626, -87.761150), (42.040853, -87.760912), (42.041256, -87.760729), (42.041781, -87.760896), (42.042178, -87.761269), (42.042314, -87.761809), (42.042275, -87.762293), (42.042347, -87.762936), (42.042266, -87.763655), (42.042075, -87.764214), (42.041807, -87.764687), (42.041448, -87.764884), (42.041141, -87.765159), (42.041058, -87.765629), (42.040811, -87.765613), (42.040708, -87.765146), (42.040222, -87.765017), (42.039884, -87.764574), (42.039879, -87.764077), (42.039965, -87.763855), (42.039710, -87.763464)]}),
    ('Clavey Road, Highland Park, over Highway 41, which has been moved east of its line of 1950 into a cut', 0.0, {'outline': [(42.157139, -87.803772), (42.157575, -87.804229), (42.158022, -87.804653), (42.158450, -87.805131), (42.158769, -87.805633), (42.158941, -87.805987), (42.159339, -87.806271), (42.159760, -87.806490), (42.159987, -87.806691), (42.160179, -87.806990), (42.160484, -87.807255), (42.160874, -87.807561), (42.161271, -87.807846), (42.161709, -87.808157), (42.161921, -87.807570), (42.161522, -87.807150), (42.161140, -87.806822), (42.160774, -87.806451), (42.160408, -87.806079), (42.160038, -87.805719), (42.159870, -87.805489), (42.159759, -87.805243), (42.159704, -87.804979), (42.159774, -87.804649), (42.159790, -87.804325), (42.159534, -87.804064), (42.159301, -87.804101), (42.159114, -87.804288), (42.158958, -87.804442), (42.158609, -87.804135), (42.158235, -87.803785), (42.157869, -87.803414), (42.157437, -87.802946)]})]:
    PLACES.append(dict(where_, what=what_, half=half_))
# (end of the later bridges' banks)
# Deerfield Road at Briergate, over our line, the North Western's and both US 41s, on banks up to 9 m high with the ramps and the ponds of its
# interchange: built after 1961 (the photographs of 1939, 1946 and 1961 have level fields there). And beside the airport's highway south of
# Milwaukee, 86.4 to 86.7 miles, a mound up to 12 m high heaped on the railroad's own roadbed after 1967: our rails climbed it until 0.2.98.
PLACES.append({'what': 'Deerfield Road at Briergate, its bank west of the railroads', 'half': 0.0, 'outline': [(42.180881, -87.823502), (42.180926, -87.823116), (42.180296, -87.822802), (42.179918, -87.822536), (42.179846, -87.821860), (42.179558, -87.821594), (42.178315, -87.821594), (42.178027, -87.821993), (42.177937, -87.823261), (42.178945, -87.823345), (42.179216, -87.823261), (42.179576, -87.822959), (42.180026, -87.823116), (42.180386, -87.823261)]})
PLACES.append({'what': 'Deerfield Road at Briergate, its interchange with US 41', 'half': 0.0, 'outline': [(42.178063, -87.818854), (42.179125, -87.819650), (42.179648, -87.820049), (42.180242, -87.820520), (42.180782, -87.820930), (42.181070, -87.821160), (42.181601, -87.821570), (42.182160, -87.822017), (42.182475, -87.822258), (42.182772, -87.822476), (42.183033, -87.822657), (42.183231, -87.822778), (42.183492, -87.822898), (42.183735, -87.822536), (42.183735, -87.821691), (42.183735, -87.821027), (42.183402, -87.820665), (42.182997, -87.820145), (42.182727, -87.819421), (42.182475, -87.818673), (42.182367, -87.818069), (42.182205, -87.817465), (42.181916, -87.816862), (42.181601, -87.816378), (42.181286, -87.816113), (42.180926, -87.816089), (42.180296, -87.816234), (42.179846, -87.816234), (42.179558, -87.816668), (42.179468, -87.817079), (42.179108, -87.817320), (42.178495, -87.817441), (42.177937, -87.817683), (42.177919, -87.818528)]})
PLACES.append({'what': "the mound on the old roadbed by the airport's highway, Milwaukee", 'half': 0.0, 'outline': [(42.937558, -87.919659), (42.937621, -87.919176), (42.937495, -87.918910), (42.936613, -87.918765), (42.936433, -87.918548), (42.935533, -87.918307), (42.935218, -87.918258), (42.935173, -87.918017), (42.934632, -87.917993), (42.934524, -87.918355), (42.933372, -87.918210), (42.932544, -87.917824), (42.932364, -87.918331), (42.932381, -87.919200), (42.933822, -87.919369), (42.934272, -87.919659), (42.935893, -87.919671)]})
# Two places where the ground under the line itself is not as it lay. Lake Cook (County Line) Road, 29.94 mi: today it dips 5 m under both railroads in an underpass later than
# 1961; the county's photographs of 1939 and 1961 and the Geological Survey's map of 1951 have it across our tracks and the North Western's on the level, and the railroad's chart a
# crossing (the outline: the dip, read off the survey; data/found_1950.json takes the map's tunnel). And at Lake Bluff, 39.4 mi, a pond dug since on the old roadbed, where the track of
# the photograph of 1946 lay on level ground (the outline: the hollow, read off the survey).
PLACES.append({'what': 'Lake Cook Road, its underpass beneath the two railroads', 'half': 0.0, 'outline': [(42.152712, -87.805883), (42.152712, -87.802418), (42.152352, -87.802418), (42.152352, -87.805883)]})
PLACES.append({'what': 'a pond dug on the old roadbed at Lake Bluff', 'half': 0.0, 'outline': [(42.278872, -87.862786), (42.279196, -87.862665), (42.279322, -87.862448), (42.279304, -87.861844), (42.27925, -87.861542), (42.27934, -87.861361), (42.279322, -87.860999), (42.279052, -87.860878), (42.27889, -87.860975), (42.278872, -87.861663), (42.278728, -87.861941), (42.278584, -87.862267), (42.27862, -87.862593)]})
import ic_yard, navy_camps
PLACES.append({'what': "the navy's camps at Great Lakes, under what has been dug and heaped up there since", 'graded': navy_camps.graded, 'box': navy_camps.places()})
PLACES.append({'what': "the Illinois Central's yard north of Monroe Street, under Millennium Park and Illinois Center", 'surface': ic_yard.surface, 'water': ic_yard.WATER, 'box': ic_yard.BOX})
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


def _membrane(sub, m, dx, dz):
    """the heights of the cells of mask `m` that satisfy Laplace's equation with the cells about the mask held as they are
    (cells dx by dz metres): a sparse system, one row a cell, solved outright"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.linalg import spsolve
    idx = -np.ones(m.shape, int); idx[m] = np.arange(int(m.sum()))
    rr, cc = np.nonzero(m); k = idx[rr, cc]; wx = 1.0 / (dx * dx); wz = 1.0 / (dz * dz)
    rows = [k]; cols = [k]; vals = [np.full(len(k), 2 * wx + 2 * wz)]; rhs = np.zeros(len(k))
    for dr, dc, w in ((0, 1, wx), (0, -1, wx), (1, 0, wz), (-1, 0, wz)):
        j = idx[rr + dr, cc + dc]; inside = j >= 0
        rows.append(k[inside]); cols.append(j[inside]); vals.append(np.full(int(inside.sum()), -w))
        rhs[~inside] += w * sub[rr[~inside] + dr, cc[~inside] + dc]
    A = coo_matrix((np.concatenate(vals), (np.concatenate(rows), np.concatenate(cols))), shape=(len(k), len(k))).tocsc()
    return spsolve(A, rhs)


def refill(d, box, say=None, track=None):
    """put the 1950 ground back into one elevation raster `d` (rows from the north, box = west, south, east, north), in place;
    track: the line as tools/profile_1950.py has laid its stretches on it, for the railroad's own earthworks"""
    n = 0
    for place in PLACES:
        if 'graded' in place:                                                 # a surface that stands in the survey's place by degrees: its heights, and how far
            H, W = d.shape; w, s, e, t = place['box']; c0, c1 = (int(np.clip((x - box[0]) / (box[2] - box[0]) * W + k, 0, W)) for x, k in ((w, 0), (e, 2))); r0, r1 = (int(np.clip((box[3] - y) / (box[3] - box[1]) * H + k, 0, H)) for y, k in ((t, 0), (s, 2)))
            if c1 <= c0 or r1 <= r0: continue
            la, lo = np.meshgrid(box[3] - (np.arange(r0, r1) + 0.5) / H * (box[3] - box[1]), box[0] + (np.arange(c0, c1) + 0.5) / W * (box[2] - box[0]), indexing='ij')
            h, f = place['graded'](la, lo); sub = d[r0:r1, c0:c1]; by = (h - sub) * f
            if not (f > 0).any(): continue
            sub += by; n += 1
            if say: say('ground laid as in 1950, %s: %d cells of the survey, lowered by up to %.1f m and raised by up to %.1f m' % (place['what'], int((f > 0).sum()), float(-by.min()), float(by.max())))
            continue
        if 'surface' in place:                                                # the whole surface given: laid on whatever of it this raster holds
            H, W = d.shape; x0, z0, x1, z1 = place['box']; (lat1, lon0), (lat0, lon1) = ic_yard.ll(x0, z0), ic_yard.ll(x1, z1)
            c0 = max(0, int((lon0 - box[0]) / (box[2] - box[0]) * W)); c1 = min(W, int((lon1 - box[0]) / (box[2] - box[0]) * W) + 2)
            r0 = max(0, int((box[3] - lat1) / (box[3] - box[1]) * H)); r1 = min(H, int((box[3] - lat0) / (box[3] - box[1]) * H) + 2)
            if c1 <= c0 or r1 <= r0: continue
            la, lo = np.meshgrid(box[3] - (np.arange(r0, r1) + 0.5) / H * (box[3] - box[1]), box[0] + (np.arange(c0, c1) + 0.5) / W * (box[2] - box[0]), indexing='ij')
            h = place['surface'](la, lo); sub = d[r0:r1, c0:c1]; m = ~np.isnan(h) & (sub > place['water'])
            if not m.any(): continue
            was = sub[m].copy(); sub[m] = h[m]; n += 1
            if say: say('ground laid as in 1950, %s: %d cells of the survey, lowered by up to %.1f m and raised by up to %.1f m' % (place['what'], int(m.sum()), float((was - h[m]).max()), float((h[m] - was).max())))
            continue
        w = _mask(d.shape, box, place)
        if w is None: continue
        r0, r1, c0, c1, m, X, Y = w
        if not m.any() or m[0].any() or m[-1].any() or m[:, 0].any() or m[:, -1].any(): continue      # (it must lie whole on this raster, rim and all)
        sub = d[r0:r1, c0:c1]; was = sub[m].copy(); free = m.copy()
        # a roadbed carried across first: level to level between its two ends, which stand outside the place; held as the rim is
        pts = [q for l in place.get('lines', []) for q in l] + list(place.get('outline', []))
        la0 = min(q[0] for q in pts); lo0 = min(q[1] for q in pts); kx = RM_ * math.cos(math.radians((la0 + max(q[0] for q in pts)) / 2))
        for c in place.get('carry', []):
            (a, b_) = [np.array(((lo - lo0) * kx, (la - la0) * RM_)) for la, lo in c['line']]
            ends = []
            for e in (a, b_):
                near = np.hypot(X - e[0], Y - e[1]) < 4.0
                if not near.any() or (near & m).any(): ends = None; break       # (an end that is not on standing ground: leave the road to the membrane)
                ends.append(float(sub[near].mean()))
            if not ends: continue
            ab = b_ - a; t = np.clip(((X - a[0]) * ab[0] + (Y - a[1]) * ab[1]) / max(float(ab @ ab), 1e-9), 0, 1)
            on = (np.hypot(X - a[0] - t * ab[0], Y - a[1] - t * ab[1]) < float(c['half'])) & m
            sub[on] = ends[0] + (ends[1] - ends[0]) * t[on]; free &= ~on
        sub[free] = _membrane(sub, free, abs(float(X[0, 1] - X[0, 0])), abs(float(Y[1, 0] - Y[0, 0])))
        v = sub[m]; n += 1
        if say: say('ground put back as in 1950, %s: %d cells of the survey, raised by up to %.1f m and lowered by up to %.1f m' % (place['what'], int(m.sum()), float((v - was).max()), float((was - v).max())))
    if track is not None:                                                     # the railroad's own banks and cuttings, on the ground as put back above
        import profile_1950
        n += profile_1950.earthworks(d, box, track, say)
    return n
