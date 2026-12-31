"""The ground that is taken beyond the buildings' usual reach because a train looks straight out over it: one rule, asked by every tool that must know the same ground.

North of Chicago Avenue the 'L' turns a right angle to the west at North Avenue (8.13 to 8.19 mi) and later half a right angle to the right again (8.85 to 9.05 mi). Down those two
ways the driver looked out over the edge of the buildings, which ended 1,000 m from the line, and beyond Sheffield Avenue 520 m (the owner, 31 December 2026: "fill in into the
distance a bit so they dont see off the edge of the buildings heading north"). A tongue of ground lies about each view, wide where the old reach ends and narrower towards its end:
west along North Avenue to Damen Avenue, 2.6 km from the bend, and north-west across Clybourn Avenue and the river to Diversey, 2.9 km from the other. How they were found
(docs/DATA.md, "The city beyond the two bends"): lines of sight a twentieth of a degree apart from every 25 m of the line between 13,080 and 14,650 m, 4, 8 and 12 m over the rail, over today's
outlines at their measured heights. Of all that could show from there beyond the old reach, out to 6 km, the two take in 92 parts in a hundred for the driver, 83 and 76 from higher up.

  WEDGES           (from, to, metres to either side at `from`, metres to either side at `to`, what it is); from and to: latitude, longitude
  tester(proj)     a function that says for each (x, z) whether it lies in one of them; proj: latitude and longitude to x and z, as each tool has it
  beyond(lat, lon) of places (arrays): do they lie in one of them, farther from the line than buildings stand elsewhere?
  box(margin)      the box about them: south, west, north, east
Read by tools/build_scene.py (streets, waters, open land, buildings and trees alike), tools/air_photos.py, tools/photo_survey.py, tools/build_photo_blocks.py, tools/roof_heights.py and
tools/far_city.py. The main line's build only: on the Evanston line's it is the main line's scene that a train sees there (src/line.cpp).
"""
import math
import numpy as np
WEDGES = [((41.91045, -87.65297), (41.91045, -87.67890), 1500.0, 600.0, "west along North Avenue, from the bend at Sedgwick Street"),
          ((41.91836, -87.65598), (41.93319, -87.67468), 1100.0, 650.0, "north-west from the bend at Halsted Street, over Clybourn Avenue and the river"),
          ((41.90712, -87.64392), (41.89316, -87.65116), 650.0, 700.0, "south-west down Ogden Avenue, from where the 'L' crosses it between the bends, over Goose Island")]
def tester(proj):
    T = [(np.array(proj(*a), float).ravel(), np.array(proj(*b), float).ravel(), h0, h1) for a, b, h0, h1, _ in WEDGES]
    def inside(pts):
        pts = np.asarray(pts, float).reshape(-1, 2); out = np.zeros(len(pts), bool)
        for a, b, h0, h1 in T:
            d = b - a; L = float(np.hypot(*d)); u = d / L; v = pts - a; t = (v @ u) / L; off = np.abs(v @ np.array([-u[1], u[0]]))
            out |= (t >= 0) & (t <= 1) & (off < h0 + (h1 - h0) * np.clip(t, 0, 1))
        return out
    return inside
def beyond(lat, lon):
    """the ground whose buildings, streets and trees are the city beyond the bends (tools/build_scene.py has the same: far_ground)"""
    import json, os
    from scipy.spatial import cKDTree
    import air_photos as A
    if not hasattr(beyond, 'at'):
        m = json.load(open(os.path.join(A.ROOT, 'build/route_meta.json'))); k = math.cos(math.radians(m['lat0'])); beyond.at = (lambda la, lo: np.stack([np.radians(np.asarray(lo, float) - m['lon0']) * m['RN'] * k, -np.radians(np.asarray(la, float) - m['lat0']) * m['RM']], -1), cKDTree(np.load(os.path.join(A.ROOT, 'build/route_line.npy'))), m)
    P, T, m = beyond.at; q = P(np.ravel(lat), np.ravel(lon)); d, i = T.query(q); return tester(P)(q) & (d > np.array([A.reach_at(s, m['howard']) for s in i * m['step']]))
def corners():
    """each tongue's four corners, as latitude and longitude (good to a few metres: on the level, a degree as long everywhere)"""
    out = []
    for a, b, h0, h1, _ in WEDGES:
        k = 111132.0 * math.cos(math.radians((a[0] + b[0]) / 2)) * 1.0033; d = np.array([(b[1] - a[1]) * k, (b[0] - a[0]) * 111070.0]); u = d / np.hypot(*d); n = np.array([-u[1], u[0]])
        out.append([(p[0] + s * h * n[1] / 111070.0, p[1] + s * h * n[0] / k) for p, h, s in ((a, h0, 1), (b, h1, 1), (b, h1, -1), (a, h0, -1))])
    return out
def box(margin=0.0):
    c = [p for q in corners() for p in q]; la, lo = [p[0] for p in c], [p[1] for p in c]; return min(la) - margin / 111070.0, min(lo) - margin / 82900.0, max(la) + margin / 111070.0, max(lo) + margin / 82900.0
if __name__ == '__main__':
    for (a, b, h0, h1, w), c in zip(WEDGES, corners()): print(w, '\n  ', ['%.5f, %.5f' % p for p in c])
    print('box', ['%.4f' % v for v in box()])
