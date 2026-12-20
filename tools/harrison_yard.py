"""The North Shore Line's Harrison Street yard, Milwaukee, as it lay about 1950 (data/harrison_yard_1950.json).

tools/build_branches.py lays these tracks as it lays the other hand-drawn yards (yards_1950, Grant Park): chains() gives
each track as points (x east, z south) with the side-track code 3 (a yard track on the ground), and the builder treats them
as it treats the map's. Then finish() gives the yard's tracks their own overhead and cinder bed (flag 262144, drawn by
src/world.cpp) and lays them all at one level, and spans_cpp() writes the yard's cross-span wires and the cars standing in the
yard (drawn by src/sim.cpp) for src/gen/branches.cpp.

The geometry. Every body track runs due east in front of the shop (its latitude read off the 1951 county air photograph)
and ends at a bumping post, or inside the shop or the substation. It comes off a ladder by a turnout and one curve of the
radius given, tangent to the ladder at the points and to its own straight at the end of the curve. A ladder (a lead)
leaves our northbound track by a turnout to the right and curves at its own radius round to its own heading, its switch
placed along our line so that its first track leaves the ladder's straight `first_at` metres from the curve's end; its
last track is the ladder curving on into it. The wye's north leg leaves our northbound
track facing south and curves round to the east; its south leg leaves our northbound track further south, facing north,
and curves round to the right onto the north leg's tail.
"""
import json, math, os
import numpy as np

YARD_FLAG = 262144          # a track of the Harrison Street yard: its own overhead from cross-span wires, and a cinder bed
_D = None

def _load(root):
    global _D
    if _D is None: _D = json.load(open(os.path.join(root, 'data/harrison_yard_1950.json')))
    return _D

def _dir(h):  return np.array([math.sin(math.radians(h)), -math.cos(math.radians(h))])      # a heading (degrees east of north) as (x, z)
def _rgt(h):  return np.array([math.cos(math.radians(h)), math.sin(math.radians(h))])       # the right of that heading

def _arc(p0, h0, h1, R, step=0.5):
    """from p0 heading h0, round to heading h1 at radius R (a right turn if h1 > h0): the points, the end, the heading there"""
    sg = 1.0 if h1 > h0 else -1.0
    c = p0 + _rgt(h0) * R * sg
    n = max(2, int(abs(math.radians(h1 - h0)) * R / step) + 1)
    hs = np.linspace(h0, h1, n)
    pts = np.array([c - _rgt(h) * R * sg for h in hs])
    return pts, pts[-1], h1

def _heading_of(t):  return math.degrees(math.atan2(t[0], -t[1]))

class Env:
    def __init__(self, env):
        self.proj = env['proj']; self.line = env['line']; self.tracks = env['tracks']; self.STEP = env['STEP']
        t = np.gradient(self.line, axis=0); self.tan = t / np.linalg.norm(t, axis=1)[:, None]
        self.right = np.stack([-self.tan[:, 1], self.tan[:, 0]], axis=1)
    def at(self, s, lat=0.0):
        """a point of our line (s along it, lat metres to the right), and its heading there"""
        k = s / self.STEP; i = int(k); u = k - i
        p = self.line[i] * (1 - u) + self.line[i + 1] * u; r = self.right[i] * (1 - u) + self.right[i + 1] * u; t = self.tan[i] * (1 - u) + self.tan[i + 1] * u
        return p + r * lat, _heading_of(t)
    def track_line(self, s0, s1, lat=0.0, step=1.0):
        return np.array([self.at(s, lat)[0] for s in np.arange(s0, s1 + 1e-6, step)])

def _fillet_on(parent, z_to, R):
    """Where on `parent` (a dense polyline, heading east of north from 0 to 90) a right-hand curve of radius R must leave
    it to come round to due east exactly on the line z = z_to: the index of that point and the curve."""
    best = None
    for i in range(1, len(parent) - 1):
        h = _heading_of(parent[i + 1] - parent[i - 1])
        z_end = parent[i][1] - R * (1 - math.sin(math.radians(h)))
        if best is not None and (best[1] - z_to) * (z_end - z_to) <= 0:
            j = i if abs(z_end - z_to) < abs(best[1] - z_to) else best[0]
            hj = _heading_of(parent[j + 1] - parent[j - 1])
            return j, _arc(parent[j], hj, 90.0, R)[0]
        best = (i, z_end)
    raise ValueError('no place on the ladder leads round to z = %.1f at radius %.0f' % (z_to, R))

def design(env):
    """Every track of the yard as a dense polyline (x, z) and its name, in the order laid: the leads first."""
    D = _load(env['ROOT']); E = Env(env); proj = env['proj']
    out = []
    def z_of(lat): return proj(lat, -87.9)[1]
    def x_of(lon): return proj(42.996, lon)[0]
    for L in D['leads']:
        # Where the lead leaves our track: given, or found so that its first track's points lie `first_at` metres along the
        # straight of the ladder (its curve off our track then ends just short of its first switch)
        s_ = L.get('leaves_s')
        if s_ is None:
            T0 = L['tracks'][0]; z1 = z_of(T0['lat']) + T0['radius'] * (1 - math.sin(math.radians(L['heading']))) + L['first_at'] * math.cos(math.radians(L['heading']))
            def zq(s):
                p_, h_ = E.at(s); return p_[1] - L['radius'] * (math.sin(math.radians(L['heading'])) - math.sin(math.radians(h_)))
            lo_, hi_ = L['search'][0], L['search'][1]
            for _ in range(60):
                mid_ = (lo_ + hi_) / 2
                if zq(mid_) > z1: lo_ = mid_
                else: hi_ = mid_
            s_ = (lo_ + hi_) / 2
        L['_s'] = s_
        p0, h0 = E.at(s_)
        a, q, hq = _arc(p0, h0, L['heading'], L['radius'])
        ladder = np.vstack([a, q + _dir(hq) * np.arange(0.5, L['length'] + 0.01, 0.5)[:, None]])
        trs = L['tracks']
        last = trs[-1]
        # the ladder's own end: it curves on into its last track
        i_end, arc_end = _fillet_on(ladder, z_of(last['lat']), last['radius'])
        xe = x_of(last['end_lon'])
        lead = np.vstack([ladder[:i_end + 1], arc_end, np.array([[x_, arc_end[-1][1]] for x_ in np.arange(arc_end[-1][0] + 0.5, xe, 0.5)] + [[xe, arc_end[-1][1]]])])
        out.append((lead, L['name'] + ': ' + last['name'], last))
        for T in trs[:-1]:
            i, arc_ = _fillet_on(lead, z_of(T['lat']), T['radius'])
            if T.get('joins'):          # a leg that ends on another track's straight (the wye's south leg)
                pts = arc_
            else:
                xe = x_of(T['end_lon'])
                pts = np.vstack([arc_, np.array([[x_, arc_[-1][1]] for x_ in np.arange(arc_[-1][0] + 0.5, xe, 0.5)] + [[xe, arc_[-1][1]]])])
            out.append((pts, L['name'] + ': ' + T['name'], T))
    W = D.get('wye')
    if W:
        p0, h0 = E.at(W['leaves_s'])
        a, q, hq = _arc(p0, h0 + 180.0, 90.0, W['radius'])          # facing south, round to the left to due east
        zt = a[-1][1]; xe = x_of(W['end_lon'])
        tail = np.array([[x_, zt] for x_ in np.arange(a[-1][0] + 0.5, xe, 0.5)] + [[xe, zt]])
        out.append((np.vstack([a, tail]), 'wye: ' + W['name'], W))
        if W.get('south_leaves_s'):
            # the south leg: off our northbound track facing north, round to the right onto the tail, at the one radius
            # that brings it there
            p1, h1 = E.at(W['south_leaves_s'])
            R1 = (p1[1] - zt) / (1 - math.sin(math.radians(h1)))
            b, _, _ = _arc(p1, h1, 90.0, R1)
            W['_south_radius'] = R1
            out.append((b, 'wye: south leg', {'name': 'south leg', '_s': W['south_leaves_s']}))
    return out

def chains(env):
    """the yard's tracks for tools/build_branches.py: (points, codes), every track a yard track (code 3)"""
    return [(np.asarray(p, float), np.full(len(p), 3, int)) for p, _, _ in design(env)]

def finish(runs, env):
    """After the builder has laid them: every run lying along one of the yard's tracks gets the yard's flag, and its rails
    the yard's level. The yard is one plane, sloping as the ground does from Klondike Street down towards the river: each
    point at the height of our own rails where our line is level with it (the same latitude), so that every body track is
    level from end to end, a ladder climbs with our line as it runs north (about 1.3 per cent), and at each switch the two
    tracks are at one height. Returns how many points were marked."""
    from scipy.spatial import cKDTree
    line, rail_y, STEP = env['line'], env['rail_y'], env['STEP']
    pts = np.vstack([p for p, _, _ in design(env)]); tree = cKDTree(pts); n = 0
    k0 = int(145900 / STEP); k1 = int(146300 / STEP)
    zl = line[k0:k1, 1]; yl = rail_y[k0:k1]; order = np.argsort(zl)
    for r_ in runs:
        d, _ = tree.query(r_[0])
        on = d < 1.5
        if on.mean() > 0.6:
            r_[2] = np.where(on, np.asarray(r_[2]) | YARD_FLAG, np.asarray(r_[2])); n += int(on.sum())
            r_[1] = np.where(on, np.interp(r_[0][:, 1], zl[order], yl[order]), np.asarray(r_[1], float))
            r_[3] = np.where(on, 1.0, np.asarray(r_[3], float))
    return n

def spans_cpp(env, section_of):
    """the yard's cross-span wires (data/harrison_yard_1950.json 'spans') as C++ for src/gen/branches.cpp"""
    D = _load(env['ROOT']); proj = env['proj']; rows = []
    for la0, lo0, la1, lo1, ea, eb in D.get('spans', []):
        (xa, za), (xb, zb) = proj(la0, lo0), proj(la1, lo1)
        rows.append('  {%.2ff, %.2ff, %.2ff, %.2ff, %d, %d},\n' % (xa, za, xb, zb, section_of((xa + xb) / 2, (za + zb) / 2), (1 if ea == 'wall' else 0) | (2 if eb == 'wall' else 0)))
    out = ('// the Harrison Street yard\'s cross-span wires (tools/harrison_yard.py): from, to, the section that draws it, which ends are eyebolts in a wall\n'
           'extern const YardSpan HARRISON_SPANS[] = {\n' + ''.join(rows) + '  {0, 0, 0, 0, -1, 0}\n};\nextern const int NHARRISON_SPANS = %d;\n' % len(rows))
    return out + _cars_cpp(env)

CAR_L, CAR_GAP, TRUCK_C = 16.85, 0.60, 10.6      # a steel car's length and the gap between two (src/nsl.h), its truck centres (src/branch.cpp)
def _cars_cpp(env):
    """the cars standing in the yard ('cars'): each car's truck centres (east one first) at the top of its rails, and which of
    the standard steel cars it is, for src/sim.cpp"""
    D = _load(env['ROOT']); line, rail_y, STEP = env['line'], env['rail_y'], env['STEP']
    k0 = int(145900 / STEP); k1 = int(146300 / STEP); zl = line[k0:k1, 1]; yl = rail_y[k0:k1]; order = np.argsort(zl)
    def Y(z): return float(np.interp(z, zl[order], yl[order]))         # the yard's level (as finish() lays it)
    tracks = {T.get('name'): np.asarray(p, float) for p, _, T in design(env)}
    rows = []
    for name, n in D.get('cars', []):
        p = tracks[name]
        if p[-1][0] < p[0][0]: p = p[::-1]
        d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))]); L = d[-1]
        def at(u): return np.array([np.interp(L - u, d, p[:, 0]), np.interp(L - u, d, p[:, 1])])      # u metres back from the track's east end
        for c in range(n):
            mid = 2.0 + c * (CAR_L + CAR_GAP) + CAR_L / 2
            a, b = at(mid - TRUCK_C / 2), at(mid + TRUCK_C / 2)
            rows.append('  {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff, %d},\n' % (a[0], Y(a[1]), a[1], b[0], Y(b[1]), b[1], (len(rows) * 3 + 1) % 4))
    return ('// cars standing in the Harrison Street yard (tools/harrison_yard.py): the truck centres of each, east and west, at the top of its\n'
            '// rails; which of the standard steel cars it is\n'
            'extern const YardCar HARRISON_CARS[] = {\n' + ''.join(rows) + '  {0, 0, 0, 0, 0, 0, 0}\n};\nextern const int NHARRISON_CARS = %d;\n' % len(rows))
