#!/usr/bin/env python3
"""Switch (interlocking) towers along the lines: the settings records made into rows for the one tower model.

Reads every data/switch_towers*.json (each {"towers": [record, ...]}; the records' fields are described in docs/DATA.md,
"Switch towers") and writes src/gen/switch_towers.cpp: one row a tower for src/switch_tower.cpp, which draws it.

For each tower this tool finds
  - its place in the world from its latitude and longitude, by the route's projection (build/route_meta.json), moved by
    the record's "shift_m" where the place as researched would stand foul of a track as drawn;
  - the track nearest it among every track drawn (the route's own track and those beside it, the southbound line round
    the Loop, every side track of src/gen/branches.cpp), the rail's level there, and the tower's own frame: its "east" is
    the way along or square to that track that lies nearest east, so that its four sides can be named by the compass;
  - the section that draws it on each line (the main line; the Evanston line), by the rule the side tracks follow
    (tools/build_branches.py): -1000 where it is out of a line's reach;
  - everything the model draws, set out in full: each wall's openings, the bay, the stair, the deck and its steel, the
    room's furniture, the lamps. A record need give little: whatever it leaves out is set to what is usual, and this
    tool prints what it set for each tower.

Run it without LINE (one list for both lines). It needs no downloads and takes a second or two.
"""
import os, sys, json, math, re, glob, csv
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SECTION = 200.0; REACH = 1500.0; NOSEC = -1000
WT = 0.12                                   # a wall's thickness (src/switch_tower.cpp)
S_, E_, N_, W_ = 0, 1, 2, 3                 # the sides, as the model numbers them
SIDE = {'S': S_, 'E': E_, 'N': N_, 'W': W_}; NAME = ['S', 'E', 'N', 'W']
STAND = {'structure': 0, 'cantilever': 1, 'ground': 2, 'canopy': 3, 'posts': 4, 'platform': 5}
ROOF = {'hip': 0, 'hipped': 0, 'pyramid': 0, 'pyramidal': 0, 'gable': 1, 'gabled': 1, 'flat': 2, 'shed': 3, 'lean-to': 3}
CLAD = {'wood siding': 0, 'wood': 0, 'frame': 0, 'clapboard': 0, 'shingle': 0, 'board and batten': 0, 'sheet metal': 1, 'metal': 1, 'corrugated iron': 1,
        'brick': 2, 'concrete': 3, 'cast concrete': 3, 'concrete block': 3, 'stucco': 4}
# colour words (red, green, blue of 255), as the flat-shaded scene takes them
COLOURS = {
    'dark green': (58, 64, 54), 'green': (62, 84, 62), 'olive': (84, 86, 60), 'olive green': (84, 86, 60), 'light green': (128, 150, 124), 'pale green': (150, 166, 140),
    'cream': (214, 204, 170), 'buff': (196, 172, 128), 'tan': (176, 150, 112), 'yellow': (206, 180, 96), 'ivory': (220, 214, 190), 'white': (226, 224, 214),
    'light grey': (168, 168, 162), 'grey': (124, 126, 124), 'gray': (124, 126, 124), 'light gray': (168, 168, 162), 'dark grey': (78, 82, 84), 'dark gray': (78, 82, 84),
    'black': (30, 30, 31), 'brown': (104, 76, 56), 'dark brown': (64, 48, 38), 'red-brown': (118, 62, 46), 'red brown': (118, 62, 46), 'boxcar red': (118, 62, 46),
    'oxide red': (118, 62, 46), 'tuscan': (118, 62, 46), 'tuscan red': (118, 62, 46), 'maroon': (96, 40, 36), 'red': (150, 52, 40), 'brick red': (128, 70, 54),
    'red brick': (128, 70, 54), 'brown brick': (112, 84, 66), 'yellow brick': (196, 178, 132), 'cream brick': (196, 178, 132), 'concrete': (160, 156, 146),
    'stucco': (188, 180, 160), 'aluminium': (170, 174, 176), 'aluminum': (170, 174, 176), 'silver': (170, 174, 176), 'orange': (190, 110, 50), 'blue': (60, 84, 120),
    'slate': (84, 88, 96), 'tar': (52, 52, 54), 'dark': (50, 54, 50), 'light': (206, 202, 186), 'near black': (34, 36, 33), 'dark olive green': (58, 64, 54),
    'dark olive': (58, 64, 54), 'dark brown-grey': (72, 66, 62), 'dark red-brown': (92, 52, 42), 'dark green-grey': (66, 74, 70), 'mid grey': (124, 126, 124),
    'brown-grey': (104, 96, 90), 'green-grey': (96, 108, 100), 'blue-grey': (88, 104, 114), 'bare concrete': (176, 170, 156),
}
GLYPHS = set("ACDEGHIKLMNOPRSTUWBFJQVXYZ.,'-/():&0123456789 ")      # what src/lettering.h can draw


# ---------------------------------------------------------------- the world as drawn
class World: pass
def load_world():
    W = World()
    meta = W.meta = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); W.step = STEP = meta['step']
    W.coslat = math.cos(math.radians(meta['lat0']))
    line = W.line = np.load(os.path.join(ROOT, 'build/route_line.npy')); trk = np.load(os.path.join(ROOT, 'build/route_tracks.npy'))
    rail = np.array([float(r['rail']) for r in csv.DictReader(open(os.path.join(ROOT, 'build/route_profile.csv')))])
    tan = np.gradient(line, axis=0); tan /= np.linalg.norm(tan, axis=1)[:, None]; right = np.stack([-tan[:, 1], tan[:, 0]], axis=1)
    W.nsec = int((len(line) - 1) * STEP / SECTION) + 1
    tracks = [('the route\'s own track', line, rail)]
    for c, nm in ((0, 'a track beside the route\'s'), (1, 'a track beside the route\'s'), (2, 'a track beside the route\'s'), (3, 'the southbound line')):
        ok = (trk[:, c] < 900) & (np.abs(trk[:, c]) > 0.5)
        if c == 3: ok &= ~((np.abs(trk[:, 3][:, None] - trk[:, :3]) < 0.3).any(1))
        idx = np.nonzero(ok)[0]
        for run in (np.split(idx, np.nonzero(np.diff(idx) > 1)[0] + 1) if len(idx) else []):
            if len(run) > 1: tracks.append((nm, line[run] + right[run] * trk[run, c][:, None], rail[run]))
    # the southbound line round the Loop (Wells and Van Buren Streets): the route's `alt` points
    try:
        src = open(os.path.join(ROOT, 'src/gen/route_howard_dempster.cpp')).read()
        i = src.index('static const float alt[] = {'); j = src.index('};', i)
        v = np.array([float(x.rstrip('f')) for x in re.findall(r'-?\d+\.?\d*(?:e-?\d+)?f?', src[i + 28:j])]).reshape(-1, 3)
        tracks.append(('the southbound line round the Loop', v[:, [0, 2]], v[:, 1]))
    except (OSError, ValueError): print('  (the southbound line round the Loop not found in src/gen/route_howard_dempster.cpp: left out)')
    # every side track
    rows = []
    for ln in open(os.path.join(ROOT, 'src/gen/branches.cpp')):
        m = re.match(r'\s*\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\},', ln)
        if m: rows.append([float(m.group(1)), float(m.group(2)), float(m.group(3)), int(m.group(4))])
        if 'BRANCH_SEC_EVANSTON' in ln and 'extern' in ln: break
    rows = np.array(rows); a = 0; nside = 0
    for i in range(len(rows)):
        if int(rows[i, 3]) == -1:
            if i > a: tracks.append(('side track %d' % nside, rows[a:i + 1, :2], rows[a:i + 1, 2]))
            nside += 1; a = i + 1
    W.tracks = tracks
    # all their pieces, for finding the nearest
    A = np.concatenate([p[:-1] for _, p, _ in tracks]); B = np.concatenate([p[1:] for _, p, _ in tracks])
    W.segA, W.segB = A, B
    W.segY = np.concatenate([np.stack([y[:-1], y[1:]], axis=1) for _, _, y in tracks])
    W.segT = np.concatenate([np.full(len(p) - 1, k) for k, (_, p, _) in enumerate(tracks)])
    from scipy.spatial import cKDTree
    W.tree = cKDTree(line)
    W.ev = None
    evd = os.path.join(ROOT, 'build/line_evanston')
    if os.path.exists(os.path.join(evd, 'route_line.npy')):
        ev = World(); ev.meta = json.load(open(os.path.join(evd, 'route_meta.json'))); ev.full = np.load(os.path.join(evd, 'route_line.npy'))
        ev.k0 = int(round((ev.meta['s0'] + ev.meta.get('keep', 0.0)) / STEP)); ev.tree = cKDTree(ev.full); ev.nsec = int((len(ev.full) - 1) * STEP / SECTION) + 1
        W.ev = ev
    else: print('  (build/line_evanston not found: the towers get no section on the Evanston line)')
    return W
def proj(W, lat, lon):
    m = W.meta
    return (math.radians(lon - m['lon0']) * m['RN'] * W.coslat, -math.radians(lat - m['lat0']) * m['RM'])
def unproj(W, x, z):
    m = W.meta
    return (m['lat0'] - math.degrees(z / m['RM']), m['lon0'] + math.degrees(x / (m['RN'] * W.coslat)))
def near_segments(W, x, z, r):
    """the pieces of track within r of a place: (index, nearest point, distance, parameter)"""
    A, B = W.segA, W.segB; P = np.array([x, z])
    box = (np.minimum(A[:, 0], B[:, 0]) < x + r) & (np.maximum(A[:, 0], B[:, 0]) > x - r) & (np.minimum(A[:, 1], B[:, 1]) < z + r) & (np.maximum(A[:, 1], B[:, 1]) > z - r)
    idx = np.nonzero(box)[0]
    if not len(idx): return idx, None, None, None
    a, b = A[idx], B[idx]; ab = b - a; L2 = np.maximum((ab * ab).sum(1), 1e-9)
    u = np.clip(((P - a) * ab).sum(1) / L2, 0, 1); q = a + ab * u[:, None]; d = np.hypot(q[:, 0] - x, q[:, 1] - z)
    return idx, q, d, u
def dense_tracks(W, x, z, r, step=0.2):
    """every track within r of a place, as points `step` apart along the curve the world draws through its points (a cubic
    through each four neighbours: on a sharp curve it bulges some 0.2 m outside the chords): list of (name, track index, points)"""
    idx, q, d, u = near_segments(W, x, z, r)
    first = np.concatenate([[0], np.cumsum([len(p) - 1 for _, p, _ in W.tracks])])
    out = {}
    for i in idx:
        k = int(W.segT[i]); P = W.tracks[k][1]; j = int(i - first[k]); n = max(1, int(np.linalg.norm(P[j + 1] - P[j]) / step))
        p0 = P[j - 1] if j > 0 else 2 * P[j] - P[j + 1]; p1 = P[j]; p2 = P[j + 1]; p3 = P[j + 2] if j + 2 < len(P) else 2 * P[j + 1] - P[j]
        t = (np.arange(n + 1) / n)[:, None]
        out.setdefault(k, []).append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    return [(W.tracks[k][0], k, np.concatenate(v)) for k, v in sorted(out.items())]
def sections(W, x, z):
    dm, kk = W.tree.query([x, z]); sm = int(min(kk * W.step / SECTION, W.nsec - 1)); se = NOSEC
    if W.ev is not None:
        dj, kj = W.ev.tree.query([x, z])
        if dj < REACH or (kj < W.ev.k0 and kj == kk): se = int(min(kj * W.step / SECTION, W.ev.nsec - 1))
        if dm >= REACH and dj < REACH: sm = NOSEC
    return sm, se, float(kk * W.step), float(dm)


def route_point(W, s, off):
    """a place given along the route: s metres from its south end, off metres to the right of a northbound train"""
    u = min(max(s / W.step, 0.0), len(W.line) - 1.001); k = int(u); t = u - k
    p = W.line[k] * (1 - t) + W.line[k + 1] * t; d = W.line[k + 1] - W.line[k]; d = d / np.linalg.norm(d)
    return float(p[0] - d[1] * off), float(p[1] + d[0] * off)


# ---------------------------------------------------------------- reading the records
def strip_comments(text):
    out = []; i = 0; instr = False
    while i < len(text):
        c = text[i]
        if instr:
            out.append(c)
            if c == '\\' and i + 1 < len(text): out.append(text[i + 1]); i += 1
            elif c == '"': instr = False
        elif c == '"': instr = True; out.append(c)
        elif c == '/' and text[i:i + 2] == '//':
            while i < len(text) and text[i] != '\n': i += 1
            continue
        else: out.append(c)
        i += 1
    return ''.join(out)
def read_records():
    recs = []
    for fn in sorted(glob.glob(os.path.join(ROOT, 'data', 'switch_towers*.json'))):
        try: doc = json.loads(strip_comments(open(fn, encoding='utf-8').read()))
        except ValueError as e: raise SystemExit('%s: not read (%s)' % (os.path.relpath(fn, ROOT), e))
        lst = doc.get('towers', doc) if isinstance(doc, dict) else doc
        for r in lst:
            if isinstance(r, dict): r['_file'] = os.path.basename(fn); recs.append(r)
    return recs
class Rec:
    """a record read with what is usual where it says nothing; what was set is noted"""
    def __init__(self, r): self.r = r; self.set = []
    def get(self, key, default, where=None, note=True):
        d = self.r if where is None else where
        v = d.get(key) if isinstance(d, dict) else None
        if v is None or v == '':
            if note: self.set.append('%s = %s' % (key, json.dumps(default) if not isinstance(default, str) else default))
            return default
        return v
    def num(self, key, default, where=None, lo=None, hi=None, note=True):
        v = self.get(key, default, where, note)
        try: v = float(v)
        except (TypeError, ValueError): self.set.append('%s: "%s" is no number, taken as %s' % (key, v, default)); v = float(default)
        if lo is not None and v < lo: self.set.append('%s %.2f raised to %.2f' % (key, v, lo)); v = lo
        if hi is not None and v > hi: self.set.append('%s %.2f cut to %.2f' % (key, v, hi)); v = hi
        return v
def number(v, default=None):
    try: return float(v)
    except (TypeError, ValueError): return default
def colour(rec, key, v, default):
    """a colour from three numbers (0 to 1) or from words: the colour word that comes first in the phrase (the longest, of those that start together)"""
    if isinstance(v, (list, tuple)) and len(v) >= 3:
        try: return tuple(int(round(max(0.0, min(1.0, float(c))) * 255)) for c in v[:3])
        except (TypeError, ValueError): pass
    if isinstance(v, str):
        s = v.strip().lower()
        if s in COLOURS: return COLOURS[s]
        hit = [(s.find(k), -len(k), k) for k in COLOURS if re.search(r'(?<![a-z])%s(?![a-z])' % re.escape(k), s)]
        hit = [(re.search(r'(?<![a-z])%s(?![a-z])' % re.escape(k), s).start(), n_, k) for _, n_, k in hit]
        if hit: return COLOURS[min(hit)[2]]
    rec.set.append('%s: "%s" not known, taken as %s' % (key, v, default))
    return COLOURS[default]
WORDS = (('north', N_), ('south', S_), ('east', E_), ('west', W_))
def sides_in(text):
    """the compass words of a phrase, in order, as sides: 'north-west corner' -> [N, W]; 'SE corner' -> [S, E]; 'E side' -> [E]"""
    s = (text or '').lower() if isinstance(text, str) else ''
    out = []
    for m in re.finditer(r'(north|south|east|west)|(?<![a-z])([ns])\s*-?\s*([ew])(?![a-z])|(?<![a-z])([nsew])(?![a-z\'])', s):
        if m.group(1): out.append(SIDE[m.group(1)[0].upper()])
        elif m.group(2): out += [SIDE[m.group(2).upper()], SIDE[m.group(3).upper()]]
        else: out.append(SIDE[m.group(4).upper()])
    return out
def side_of(v, default=None):
    """a side from a word: 'E', 'east', 'the east side' (the first compass word)"""
    if isinstance(v, int) and not isinstance(v, bool) and 0 <= v < 4: return v
    s = sides_in(v)
    return s[0] if s else default


# ---------------------------------------------------------------- the tower's own frame
# a wall's left end as seen from outside (a, b), the way along it, the way out of it, its length: in the tower's frame (a east,
# b south), for the rectangle (west, east, north, south)
def wall_of(k, R):
    XW, XE, ZN, ZS = R
    if k == S_: return (XW, ZS), (1, 0), (0, 1), XE - XW
    if k == E_: return (XE, ZS), (0, -1), (1, 0), ZS - ZN
    if k == N_: return (XE, ZN), (-1, 0), (0, -1), XE - XW
    return (XW, ZN), (0, 1), (-1, 0), ZS - ZN
def wall_frame(k, we, ws): return wall_of(k, (-we / 2, we / 2, -ws / 2, ws / 2))
OUT = {S_: (0, 1), E_: (1, 0), N_: (0, -1), W_: (-1, 0)}
def opposite(k): return (k + 2) % 4
def on(k, R, u, v=0.0):
    o, h, n, L = wall_of(k, R)
    return (o[0] + h[0] * u + n[0] * v, o[1] + h[1] * u + n[1] * v)
def end_of(k, other):
    """along wall k, is the corner it shares with wall `other` at its left end (u = 0) or its right (u = len)? -> 0 or 1"""
    o, h, n, L = wall_of(k, (-1, 1, -1, 1)); q = OUT[other]
    return 1 if h[0] * q[0] + h[1] * q[1] > 0 else 0
def rect_overlap(r1, r2): return r1[0] < r2[1] and r2[0] < r1[1] and r1[2] < r2[3] and r2[2] < r1[3]
def free_spans(lo, hi, taken, margin=0.0):
    spans = [(lo, hi)]
    for a, b in sorted(taken):
        nxt = []
        for s0, s1 in spans:
            if b + margin <= s0 or a - margin >= s1: nxt.append((s0, s1)); continue
            if a - margin > s0: nxt.append((s0, a - margin))
            if b + margin < s1: nxt.append((b + margin, s1))
        spans = nxt
    return spans
def windows_along(n, spans, sill, head, ny, wmax=0.98, wmin=0.45):
    """n sashes set out along a wall's free lengths: ganged where they would stand close, else one by one"""
    holes = []
    spans = [s for s in spans if s[1] - s[0] >= wmin + 0.2]
    if n <= 0 or not spans: return holes
    total = sum(s[1] - s[0] for s in spans)
    left = n; order = sorted(spans, key=lambda s: s[0] - s[1])
    for i, (s0, s1) in enumerate(order):
        L = s1 - s0
        k = left if i == len(order) - 1 else int(round(n * L / total))
        k = min(k, left, int((L - 0.1) / (wmin + 0.07)))
        if k <= 0: continue
        w = min(wmax, (L - 0.10) / k - 0.07)
        gap = (L - k * w) / (k + 1)
        if k > 1 and gap < 0.34:                         # a band: one hole, its sashes side by side
            width = k * w + (k - 1) * 0.07; c = (s0 + s1) / 2
            holes.append([c - width / 2, c + width / 2, sill, head, k, ny, 0.0])
        else:
            for j in range(k):
                c = s0 + gap * (j + 1) + w * (j + 0.5)
                holes.append([c - w / 2, c + w / 2, sill, head, 1, ny, 0.0])
        left -= k
    return sorted(holes)


# ---------------------------------------------------------------- one record set out in full
def resolve(r, W):
    rec = Rec(r); T = {'name': str(r.get('name', 'a tower')), 'record': r}
    if str(r.get('stood_june_1950', 'yes')).strip().lower() in ('no', 'false'): return None, 'did not stand in June 1950: left out'
    if r.get('placed') is False: return None, 'its record is kept but it is not placed (%s)' % (r.get('placed_note') or 'placed is false')
    lat, lon = number(r.get('lat')), number(r.get('lon'))
    s_m, off_m = number(r.get('s_m')), number(r.get('offset_m'))
    mh = r.get('model_hint') if isinstance(r.get('model_hint'), dict) else {}
    x = z = None
    if lat is not None and lon is not None: x, z = proj(W, lat, lon)
    if s_m is not None and off_m is not None and abs(off_m) < 60:            # given along the model's own line: that holds, the route being what it now is
        x2, z2 = route_point(W, s_m, off_m)
        if x is not None and math.hypot(x2 - x, z2 - z) > 1.0: rec.set.append('placed by s_m and offset_m, %.1f m from its latitude and longitude' % math.hypot(x2 - x, z2 - z))
        x, z = x2, z2
    elif str(mh.get('line', '')).lower() == 'main' and number(mh.get('s')) is not None and number(mh.get('right_m')) is not None:
        x2, z2 = route_point(W, float(mh['s']), float(mh['right_m']))
        if x is None or math.hypot(x2 - x, z2 - z) > 1.5:
            rec.set.append('placed by its model_hint%s' % (', %.1f m from its latitude and longitude' % math.hypot(x2 - x, z2 - z) if x is not None else '')); x, z = x2, z2
    if x is None: return None, 'no place given (latitude and longitude, or s_m and offset_m): left out'
    sh = r.get('shift_m')
    if isinstance(sh, dict):
        try:
            x += float(sh.get('east', 0)); z -= float(sh.get('north', 0))
            if float(sh.get('east', 0)) or float(sh.get('north', 0)): T['shift'] = (float(sh.get('east', 0)), float(sh.get('north', 0)), str(sh.get('why', '')))
        except (TypeError, ValueError): rec.set.append('shift_m not read')
    # the nearest track, the rail's level, the tower's own east
    idx, q, d, u = near_segments(W, x, z, 400.0)
    if not len(idx): return None, 'no track within 400 m of it: left out'
    i = int(np.argmin(d)); si = int(idx[i]); tdir = W.segB[si] - W.segA[si]; tdir = tdir / np.linalg.norm(tdir)
    face = number(r.get('facing_deg'))                    # the bearing of the tower's own north, clockwise from north, where the track's way would not give it
    if face is None:
        m = re.search(r'bearing\s+(?:about\s+)?(-?\d+(?:\.\d+)?)', str(r.get('long_axis', '')).lower())      # (or its long side's bearing: its own east or north, whichever lies nearer)
        if m:
            b = float(m.group(1)) % 180.0
            face = b - 90.0 if 45.0 <= b < 135.0 else (b if b < 45.0 else b - 180.0)
    if face is not None:
        b = math.radians(face); e = np.array([math.cos(b), math.sin(b)])        # north is (sin b, -cos b) in x east, z south: east is that turned a quarter
    else:
        cands = [tdir, -tdir, np.array([-tdir[1], tdir[0]]), np.array([tdir[1], -tdir[0]])]
        e = max(cands, key=lambda v: v[0])
    along_e = abs(e @ tdir) > 0.7                         # the track runs along the tower's own east (an east and west line)
    T['e'] = (float(e[0]), float(e[1]))
    if isinstance(sh, dict) and (number(sh.get('own_east')) or number(sh.get('own_north'))):      # a move in the tower's own frame (square to the track, or along it)
        oe, on_ = number(sh.get('own_east'), 0.0), number(sh.get('own_north'), 0.0); s0_ = np.array([-e[1], e[0]])
        mv = e * oe - s0_ * on_; x += float(mv[0]); z += float(mv[1]); T['shift_own'] = (oe, on_, str(sh.get('why', '')))
        idx, q, d, u = near_segments(W, x, z, 400.0); i = int(np.argmin(d)); si = int(idx[i])
    T['x'], T['z'] = x, z
    T['track'] = W.tracks[int(W.segT[si])][0]; T['track_d'] = float(d[i])
    T['rail'] = float(W.segY[si, 0] + (W.segY[si, 1] - W.segY[si, 0]) * u[i])
    sm, se, s_route, d_route = sections(W, x, z)
    T['sec'] = (sm, se); T['s'] = s_route; T['d_route'] = d_route
    # ---- the building
    stand_w = str(rec.get('standing_on', 'structure')).strip().lower()
    stand = STAND.get(stand_w)
    if stand is None: rec.set.append('standing_on "%s" not known, taken as structure' % stand_w); stand = 0
    plan = r.get('plan_m')
    try: across, along = float(plan[0]), float(plan[1])
    except (TypeError, ValueError, IndexError): across, along = 3.0, 4.5; rec.set.append('plan_m = [3.0, 4.5]')
    across = min(max(across, 1.8), 14.0); along = min(max(along, 1.8), 24.0)
    storeys = int(rec.num('storeys', 2, lo=1, hi=6))
    # an annex counted in the plan (a tower in two parts): the tower itself is what is left, its middle moved accordingly
    ax = r.get('annex') if isinstance(r.get('annex'), dict) else None
    if ax and ax.get('in_plan'):
        k_ = side_of(ax.get('side')); alen = number(ax.get('length_m'), 0.0)
        if k_ is not None and 0 < alen < along - 2.0:
            along -= alen; o_ = OUT[opposite(k_)]; s_ax0 = np.array([-e[1], e[0]])
            mv = (e * o_[0] + s_ax0 * o_[1]) * (alen / 2); x += float(mv[0]); z += float(mv[1]); T['x'], T['z'] = x, z
            rec.set.append('the annex (%.1f m) taken out of the plan: the tower itself %.1f m long, its middle %.1f m from the middle of the two' % (alen, along, alen / 2))
    we, ws = (along, across) if along_e else (across, along)
    eaves = rec.num('eaves_m', 5.4 if storeys >= 2 else 2.9, lo=2.3, hi=22.0)
    uw = r.get('upper_windows') if isinstance(r.get('upper_windows'), dict) else {}
    sill_m = rec.num('sill_m', 0.85, uw, lo=0.3, hi=1.6); head_m = rec.num('head_m', 2.2, uw, lo=1.4, hi=2.9)
    if storeys >= 2:
        usual = round(eaves - max(2.5, head_m + 0.45), 2)
        y1 = rec.num('upper_floor_m', usual, lo=2.1, hi=eaves - 2.1, note=False)
        if r.get('upper_floor_m') is None: rec.set.append('upper_floor_m = %.2f (%.2f m under the eaves)' % (y1, eaves - y1))
    else: y1 = 0.0
    sill = y1 + sill_m; head = min(y1 + head_m, eaves - 0.12); sill = min(sill, head - 0.5)
    kind = str(uw.get('kind', 'double-hung')).lower()
    ny = 1 if any(w_ in kind for w_ in ('fixed', 'casement', 'sliding', 'single', 'steel sash', 'picture')) else 2
    fa = number(r.get('floor_above_rail_m'))
    if stand == 2:                                        # on the ground: its floor as given against the rails (the model keeps it out of the ground), or where nothing is given 0.3 m over the ground
        floor = fa if fa is not None else -1000.0
        if fa is None: rec.set.append('floor: 0.3 m over the ground')
    elif stand == 5: floor = fa if fa is not None else 1.15       # a platform's deck
    else:
        if fa is None and stand in (3, 4): rec.set.append('floor_above_rail_m = 0'); 
        floor = (fa or 0.0) - 0.17                        # a floor "at track level" lies with the ties' tops, 0.17 m under the rail's
    bs = r.get('base') if isinstance(r.get('base'), dict) else {}
    # how far the ground lies under the lower floor, as nearly as a record tells (for steps up to a door)
    rise = number(bs.get('above_ground_m'), None)
    if rise is None: rise = (fa + 0.4) if (stand == 2 and fa is not None) else (0.3 if stand == 2 else 0.0)
    raised = stand == 2 and rise >= 0.55
    rf = r.get('roof') if isinstance(r.get('roof'), dict) else {}
    if not rf: rec.set.append('roof = hipped, 28 degrees, 0.5 m of eaves, dark grey')
    rk = str(rf.get('kind', 'hip')).strip().lower(); roof = ROOF.get(rk)
    if roof is None:
        roof = next((v for k_, v in ROOF.items() if k_ in rk), None)
        if roof is None: rec.set.append('roof kind "%s" not known, taken as hipped' % rk); roof = 0
    pitch_deg = rec.num('pitch_deg', 28 if roof != 2 else 0, rf, lo=0, hi=60, note=bool(rf)); pitch = math.tan(math.radians(pitch_deg))
    if roof == 3: pitch = max(pitch, 0.05)
    overhang = rec.num('overhang_m', 0.5, rf, lo=0.05, hi=1.6, note=bool(rf))
    cover = str(rf.get('cover', 'standing seam')).lower(); seams = 1 if ('seam' in cover or 'metal' in cover) and roof != 2 else 0
    ridge = str(rf.get('ridge', '')).lower()              # a gable's ridge: 'N-S' or 'E-W'; else along the longer side
    ridgeE = 1 if (('e' in ridge and 'w' in ridge) or (not ridge and we > ws)) else 0
    fall = side_of(rf.get('falls'), E_) if roof == 3 else 0
    cl = str(rec.get('cladding', 'wood siding')).strip().lower(); clad = CLAD.get(cl)
    if clad is None:
        clad = next((v for k_, v in sorted(CLAD.items(), key=lambda kv: -len(kv[0])) if k_ in cl), None)
        if clad is None: rec.set.append('cladding "%s" not known, taken as wood siding' % cl); clad = 0
    cv = rec.get('colour', 'dark green'); cu = r.get('colour_upper')
    if isinstance(cv, str) and ';' in cv and 'upper' in cv.lower() and cu is None:       # "light grey (lower storey); dark brown (upper storey)"
        parts = [p_.strip() for p_ in cv.split(';')]
        lowp = next((p_ for p_ in parts if 'lower' in p_.lower()), parts[0]); upp = next((p_ for p_ in parts if 'upper' in p_.lower()), None)
        cv = lowp; cu = upp
    body = colour(rec, 'colour', cv, 'dark green')
    body2 = colour(rec, 'colour_upper', cu, 'dark green') if cu not in (None, '') else body
    trim_v = r.get('trim')
    trim = colour(rec, 'trim', trim_v, 'cream') if trim_v not in (None, '') else tuple(min(255, int(c * 1.19)) for c in body2)
    if trim_v in (None, ''): rec.set.append('trim = the walls\' colour, a shade lighter')
    luma = (trim[0] * 0.3 + trim[1] * 0.59 + trim[2] * 0.11) / 255
    sash = colour(rec, 'sash', r.get('sash'), 'black') if r.get('sash') not in (None, '') else (trim if luma > 0.5 else tuple(int(c * 0.5) for c in trim))
    roofc = colour(rec, 'roof colour', rf.get('colour', 'dark grey'), 'dark grey')
    lit = 0 if r.get('lit_at_night') is False else 1
    if r.get('lit_at_night') is None: rec.set.append('lit_at_night = true')
    XW, XE, ZN, ZS = -we / 2, we / 2, -ws / 2, ws / 2; UP_R = (XW, XE, ZN, ZS)
    LEN = {S_: we, N_: we, E_: ws, W_: ws}

    # ---- the tracks round it: how far from each wall the nearest track's centre line passes (None: none within 9 m before it)
    dense = dense_tracks(W, x, z, 30.0); T['dense'] = dense
    s_ax = np.array([-e[1], e[0]])
    def to_ab(P): P = np.asarray(P, float) - np.array([x, z]); return np.stack([P @ e, P @ s_ax], axis=-1)
    T['to_ab'] = to_ab
    dist = {}
    for k in range(4):
        o, h, n, L = wall_of(k, UP_R); best = None
        for nm, ti, pts in dense:
            ab = to_ab(pts); rel = ab - np.array(o); uu = rel @ np.array(h); vv = rel @ np.array(n)
            m = (uu > -0.5) & (uu < L + 0.5) & (vv > 0)
            if m.any() and (best is None or vv[m].min() < best): best = float(vv[m].min())
        dist[k] = best if best is not None and best < 9.0 else None
    T['dist'] = dist
    front_w = side_of(r.get('front'))
    have = [k for k in range(4) if dist[k] is not None]
    if have: near_side = min(have, key=lambda k: dist[k])                                       # the side the nearest track passes
    else:                                                                                      # (none within 9 m of a wall: the side turned to the nearest track's nearest point)
        v = to_ab(q[i]); near_side = max(range(4), key=lambda k: v[0] * OUT[k][0] + v[1] * OUT[k][1])
    front = front_w if front_w is not None else near_side                                      # the side the towerman faces at his machine
    T['front'] = front; T['near_side'] = near_side

    # ---- a bay; or, where it runs the whole of a side, the operating storey standing out over what is below
    bay = r.get('bay') if isinstance(r.get('bay'), dict) else None
    baySide = -1; bayU0 = bayU1 = bayDepth = bayCant = 0.0; bayFront = [0, 0, 0, 0, 0, 0, 0]; bayEnd = [0, 0, 0, 0, 0, 0, 0]
    lowIn = [0.0, 0.0, 0.0, 0.0]
    if bay:
        k_ = side_of(bay.get('side'), front); L = LEN[k_]
        bw = rec.num('width_m', 2.4, bay, lo=0.9); dep = rec.num('depth_m', 0.5, bay, lo=0.2, hi=4.0)
        if bw >= L - 0.45 and storeys >= 2:
            lowIn[k_] = min(dep, (ws if k_ in (S_, N_) else we) - 1.8)
        else:
            baySide = k_; bw = min(bw, L - 0.4); bayDepth = min(dep, 1.5)
            at = number(bay.get('at_m')); bayU0 = at if at is not None else (L - bw) / 2
            bayU0 = min(max(bayU0, 0.2), L - bw - 0.2); bayU1 = bayU0 + bw
            canted = bay.get('canted', bayDepth <= 0.75)
            bayCant = min(bayDepth, bw / 2 - 0.45) if canted else 0.0
            bsl = y1 + number(bay.get('sill_m'), sill - y1); bh = y1 + number(bay.get('head_m'), head - y1); fl = bw - 2 * bayCant
            nf = int(number(bay.get('sashes'), max(1, round((fl - 0.18) / 0.85))))
            bayFront = [0.09, fl - 0.09, bsl, bh, nf, 1 if bay.get('sill_m') else ny, 0.0]
            el = math.hypot(bayCant, bayDepth)
            if el >= 0.62: bayEnd = [0.13, el - 0.13, bsl, bh, 1, 1 if bay.get('sill_m') else ny, 0.0]
    LO_R = (XW + lowIn[W_], XE - lowIn[E_], ZN + lowIn[N_], ZS - lowIn[S_])
    LLEN = {S_: LO_R[1] - LO_R[0], N_: LO_R[1] - LO_R[0], E_: LO_R[3] - LO_R[2], W_: LO_R[3] - LO_R[2]}
    T.update(stand=stand, floor=floor, we=we, ws=ws, y1=y1, yb=sill, yh=head, ye=eaves, roof=roof, ridgeE=ridgeE, seams=seams, fall=fall, pitch=pitch, overhang=overhang,
             clad=clad, body=body, body2=body2, trim=trim, sash=sash, roofc=roofc, lit=lit, storeys=storeys, lowIn=lowIn, LO_R=LO_R, rise=rise)

    # ---- the doors and the stair outside
    # A stair leads to the upper floor's door; or, where the record's door is on the lower floor and that stands well over
    # the ground, it is the steps up to that door. Its record says where its head or its foot is ("from") and which way it
    # runs ("runs": the way down, or with "up" the way up).
    up = {k: [] for k in range(4)}; low = {k: [] for k in range(4)}
    dr = r.get('door') if isinstance(r.get('door'), dict) else None
    dstorey = int(number((dr or {}).get('storey'), 1)); dside = side_of((dr or {}).get('side'))
    st = r.get('stair') if isinstance(r.get('stair'), dict) else None
    if st is not None and st.get('outside') is False: st = None
    target = None                                         # 'upper': to the upper floor; 'lower': steps to the lower (or only) floor
    if st is not None:
        if stand == 3: rec.set.append('stair: up through the canopy from the platform, not drawn'); st = None
        elif dr is not None and dstorey not in (1, storeys) : rec.set.append('stair and door at storey %d of %d: not drawn' % (dstorey, storeys)); st = None
        elif dr is not None and dstorey == 1 and (raised or storeys == 1): target = 'lower' if raised else None
        elif storeys >= 2: target = 'upper'
        if st is not None and target is None: st = None
    elif 'stair' not in r and storeys >= 2 and (dr is None or dstorey == 1):
        back = opposite(front); side1 = (front + 1) % 4
        st = {'from': '%s%s corner' % ((NAME[back], NAME[side1]) if back in (N_, S_) else (NAME[side1], NAME[back])), 'runs': NAME[opposite(side1)]}; target = 'upper'
        rec.set.append('stair = outside, from the %s, running %s (the side away from the track)' % (st['from'], st['runs']))
    elif st is None and dr is None and raised: st = {'from': NAME[opposite(front)], 'runs': ''}; target = 'lower'
    stair = 0; stA = stB = stFa = stFb = stLand = 0.0; stTurn = stWall = 0; stTop = 0.0; stair_rects = []; door_up = None; door_low = None; stair_door = None
    if st:
        runs = str(st.get('runs') or '').lower(); F = sides_in(st.get('from')); ds = sides_in(runs)
        ups = bool(re.search(r'\bup\b', runs)) and not re.search(r'\bdown\b', runs)
        if re.search(r'\bdown\b', runs):                   # "... then steps down to the west along the south wall": the way named after "down"
            after = sides_in(runs[re.search(r'\bdown\b', runs).end():]); ds = after + [d_ for d_ in ds if d_ not in after] if after else ds
        d1 = ds[0] if ds else None
        if ups and d1 is not None: d1 = opposite(d1)       # it is the way up that is named
        d2 = None
        m = re.search(r'\bthen\b', runs)
        if m and not ups:
            aft = sides_in(runs[m.end():])
            if aft and d1 is not None and aft[0] not in (d1, opposite(d1)) and sides_in(runs[:m.start()]): d2 = aft[0]
        D = side_of(st.get('door_side'))
        if D is None and target == 'lower' and dside is not None: D = dside
        if D is None and target == 'upper' and dr is not None and dstorey >= 2 and dside is not None: D = dside
        if D is None:
            m = re.search(r'along the (north|south|east|west)', runs)
            if m: D = SIDE[m.group(1)[0].upper()]
        if D is None and d1 is not None:
            c1 = [k_ for k_ in F if k_ == d1]; c2 = [k_ for k_ in F if d1 not in (k_, opposite(k_))]
            D = c1[0] if c1 else (c2[-1] if c2 else None)
        if D is None: D = F[0] if F else opposite(front)
        if d1 is None or d1 == opposite(D): d1 = D
        case = 1 if d1 == D else 2
        ends = [k_ for k_ in F if k_ not in (D, opposite(D))]
        endw = ends[0] if ends else None                   # the end of the wall named
        if endw is not None and ups: endw = opposite(endw) # (the foot was named: the door is at the other end)
        if endw is None and case == 2: endw = opposite(d1)
        R_ = UP_R if target == 'upper' else (LO_R if storeys >= 2 else UP_R)
        o, h, n, L = wall_of(D, R_); dw = 0.75 if target == 'upper' else 0.85
        if endw is None: u0 = (L - dw) / 2
        elif end_of(D, endw) == 0: u0 = 0.12 if target == 'upper' else 0.25
        else: u0 = L - (0.12 if target == 'upper' else 0.25) - dw
        if target == 'upper' and baySide == D and not (u0 + dw < bayU0 - 0.1 or u0 > bayU1 + 0.1): u0 = 0.12 if bayU0 > dw + 0.3 else L - 0.12 - dw
        stTop = y1 if target == 'upper' else 0.0
        if target == 'upper': up[D].append([u0, u0 + dw, y1, y1 + 2.03, 1, 1, y1 + 1.0]); door_up = (D, u0, u0 + dw); stair_door = door_up
        elif storeys >= 2: low[D].append([u0, u0 + dw, 0.0, 2.03, 1, 1, 1.0 if (dr or {}).get('glazed', True) else 2.03]); door_low = (D, u0, u0 + dw); stair_door = door_low
        else: up[D].append([u0, u0 + dw, 0.0, 2.03, 1, 1, 1.0]); door_up = (D, u0, u0 + dw); stair_door = door_up
        uc = u0 + dw / 2; f = OUT[d1]
        if case == 1: stLand = 0.95; c = on(D, R_, uc, stLand); stA, stB = c; stWall = 0
        else:
            stLand = 1.0; c = on(D, R_, uc, 0.47); stA, stB = c[0] + f[0] * 0.5, c[1] + f[1] * 0.5
            sp = (-f[1], f[0]); stWall = 1 if (-n[0] * sp[0] - n[1] * sp[1]) > 0 else -1
        stFa, stFb = float(f[0]), float(f[1]); sp = (-stFb, stFa)
        if d2 is not None: stTurn = 1 if OUT[d2][0] * sp[0] + OUT[d2][1] * sp[1] > 0 else -1
        stair = 2 if st.get('boarded') else 1
        foot = -rise if stand == 2 else 0.0; YL = min(foot + 0.95, stTop - 0.4) if stTurn else foot
        n1 = int((stTop - YL) / 0.205) + 1; run = (0.20 if stTurn else 0.23) * (n1 - 1)
        def sub(a, b): return (stA + stFa * a + sp[0] * b, stB + stFb * a + sp[1] * b)
        def rect(a0, a1, b0, b1): return [sub(a0, b0), sub(a1, b0), sub(a1, b1), sub(a0, b1)]
        stair_rects.append(('the stair' if target == 'upper' else 'the steps to its door', rect(-stLand, run + (0.95 if stTurn else 0.0), -0.47, 0.47), foot, stTop + 0.94))
        if stTurn: stair_rects.append(('the stair\'s last steps', rect(run, run + 0.95, 0.45, 0.45 + 0.21 * 4 + 0.05) if stTurn > 0 else rect(run, run + 0.95, -(0.45 + 0.21 * 4 + 0.05), -0.45), foot, YL + 0.94))
        T['stair_foot'] = sub(run + (0.5 if stTurn else 0.0), stTurn * (0.45 + 0.84) if stTurn else 0.0); T['stair_dir'] = (OUT[d2] if stTurn else f)
    T.update(stair=stair, stTop=stTop, stA=stA, stB=stB, stFa=stFa, stFb=stFb, stLand=stLand, stTurn=stTurn, stWall=stWall, stair_rects=stair_rects)
    def place_door(holes, k, R_, where, y0, w=0.80):
        o, h, n, L = wall_of(k, R_)
        c = [q_ for q_ in sides_in(where) if q_ not in (k, opposite(k))]
        at = number((dr or {}).get('at_m'))
        if at is not None: u0 = at
        elif c: u0 = 0.25 if end_of(k, c[0]) == 0 else L - 0.25 - w
        else: u0 = (L - w) / 2
        taken = [(a_[0], a_[1]) for a_ in holes[k]]
        sp_ = free_spans(0.15, L - 0.15, taken, 0.15)
        if not any(s0 <= u0 and u0 + w <= s1 for s0, s1 in sp_):
            fit = [s_ for s_ in sp_ if s_[1] - s_[0] >= w]
            if not fit: return None
            s0, s1 = max(fit, key=lambda s_: s_[1] - s_[0]); u0 = min(max(u0, s0), s1 - w)
        return [u0, u0 + w, y0, y0 + 2.03, 1, 1, y0 + (1.0 if (dr or {}).get('glazed', False) else 2.03)]
    if storeys >= 2 and door_low is None:
        ld = r.get('lower_door')                           # the lower floor's own door, where the record's door is the upper one
        want = (dr is not None and dstorey == 1) or dr is None or isinstance(ld, dict)
        if dr is None: rec.set.append('door = at the lower floor, on the side away from the track')
        if dr is not None and dstorey not in (1, storeys): rec.set.append('door at storey %d of %d: not drawn' % (dstorey, storeys))
        if dr is not None and dstorey == storeys and storeys == 2 and ld is None and stand != 2:
            want = True; ld = {}; rec.set.append('lower_door = one at the lower floor too, on the side away from the track')
        if want:
            k = side_of((ld or {}).get('side')) if isinstance(ld, dict) and (ld or {}).get('side') else (dside if (dside is not None and dstorey == 1) else opposite(front))
            if door_up is not None and door_up[0] == k and stair and stWall == 0: k = (k + 1) % 4      # (not under the stair's flight)
            hole_ = place_door(low, k, LO_R, (ld or dr or {}).get('at') if isinstance(ld, dict) or dstorey == 1 else None, 0.0)
            if hole_: low[k].append(hole_); door_low = (k, hole_[0], hole_[1])
    elif storeys < 2 and door_up is None:
        k = dside if dside is not None else opposite(front)
        if dr is None: rec.set.append('door = on the %s side (away from the track)' % NAME[k])
        hole_ = place_door(up, k, UP_R, (dr or {}).get('at'), 0.0)
        if hole_: hole_[6] = 1.0; up[k].append(hole_); door_up = (k, hole_[0], hole_[1])

    # ---- the windows
    lay = r.get('upper_layout') if isinstance(r.get('upper_layout'), dict) else {}
    counts = {}
    for k in range(4):
        v = number(uw.get(NAME[k]))
        if v is None:
            v = max(1, int(round((LEN[k] - 0.5) / 1.15))); rec.set.append('upper windows %s = %d' % (NAME[k], v))
        counts[k] = int(v)
    for k in range(4):
        L = LEN[k]; explicit = lay.get(NAME[k])
        if isinstance(explicit, list):
            for h_ in explicit:
                try:
                    u0 = float(h_['at_m']); u1 = u0 + float(h_['width_m'])
                    up[k].append([u0, u1, y1 + float(h_.get('sill_m', sill - y1)), y1 + float(h_.get('head_m', head - y1)), int(h_.get('sashes', 1)), int(h_.get('lights', ny)), 0.0])
                except (KeyError, TypeError, ValueError): rec.set.append('upper_layout %s: an entry not read' % NAME[k])
            continue
        n = counts[k]; taken = [(a_[0], a_[1]) for a_ in up[k]]
        if baySide == k:
            n -= bayFront[4] + (2 if bayEnd[4] else 0); taken.append((bayU0 - 0.05, bayU1 + 0.05))
        up[k] += windows_along(n, free_spans(0.22, L - 0.22, taken, 0.18), sill, head, ny)
    lw = r.get('lower_windows') if isinstance(r.get('lower_windows'), dict) else {}
    llay = r.get('lower_layout') if isinstance(r.get('lower_layout'), dict) else {}
    if storeys >= 2:
        levels = storeys - 1; lvh = y1 / levels
        ls = number(lw.get('sill_m'), 1.0); lh = min(number(lw.get('head_m'), 2.45), lvh - 0.25)
        for k in range(4):
            explicit = llay.get(NAME[k])
            if isinstance(explicit, list):
                for h_ in explicit:
                    try: u0 = float(h_['at_m']); low[k].append([u0, u0 + float(h_['width_m']), float(h_.get('sill_m', ls)), float(h_.get('head_m', lh)), int(h_.get('sashes', 1)), int(h_.get('lights', 2)), 0.0])
                    except (KeyError, TypeError, ValueError): rec.set.append('lower_layout %s: an entry not read' % NAME[k])
                continue
            n = int(number(lw.get(NAME[k]), 0) or 0)
            if n <= 0 or LLEN[k] < 1.0: continue
            for lv in range(levels - 1, -1, -1):          # from the floor under the room downwards, a floor's share to each
                share = int(math.ceil(n / (lv + 1))); n -= share
                if share <= 0: continue
                taken = [(a_[0], a_[1]) for a_ in low[k] if a_[2] < (lv + 1) * lvh and a_[3] > lv * lvh]
                low[k] += windows_along(share, free_spans(0.3, LLEN[k] - 0.3, taken, 0.2), lv * lvh + ls, lv * lvh + lh, 2, wmax=0.9)
    for k in range(4):
        if len(up[k]) > 6: rec.set.append('%s side: 6 openings of %d drawn' % (NAME[k], len(up[k])))
        up[k] = sorted(up[k])[:6]; low[k] = sorted(low[k])[:3]
    T.update(up=up, low=low, baySide=baySide, bayU0=bayU0, bayU1=bayU1, bayDepth=bayDepth, bayCant=bayCant, bayFront=bayFront, bayEnd=bayEnd)

    # ---- against the lower storey: a lean-to ("shed"), or a room of one storey under a flat roof ("annex")
    shed = r.get('shed') if isinstance(r.get('shed'), dict) else None
    shedSide = -1; shedU0 = shedU1 = shedDepth = shedH = 0.0; shedFlat = 0; shedWin = [0, 0, 0]
    if (shed or ax) and storeys >= 2:
        a_ = ax or shed; shedSide = side_of(a_.get('side'), opposite(front)); L = LLEN[shedSide]
        if ax:
            pl = ax.get('plan_m') if isinstance(ax.get('plan_m'), list) else None
            dep = number(ax.get('length_m'))
            if dep is None and pl: dims = sorted([float(pl[0]), float(pl[1])], key=lambda v: abs(v - L)); wid, dep = dims[0], dims[1]
            else: wid = number(ax.get('width_m'), L); dep = dep if dep is not None else 3.0
            sw_ = min(wid, L); shedDepth = dep; shedH = min(number(ax.get('height_m'), 2.5), y1 - 0.1); shedFlat = 1
            wn = ax.get('windows') if isinstance(ax.get('windows'), dict) else {}
            o_, h_, n_, L_ = wall_of(shedSide, LO_R)
            for nm_, cnt in wn.items():
                k_ = side_of(nm_)
                if k_ is None: continue
                if k_ == shedSide: shedWin[1] = int(cnt)
                elif OUT[k_][0] * h_[0] + OUT[k_][1] * h_[1] < 0: shedWin[0] = int(cnt)
                else: shedWin[2] = int(cnt)
        else:
            sw_ = min(number(shed.get('width_m'), 1.9), L + 0.8); shedDepth = number(shed.get('depth_m'), 0.9); shedH = min(number(shed.get('height_m'), 1.27), y1 - 0.2)
        at = number(a_.get('at_m')); shedU0 = at if at is not None else (L - sw_) / 2; shedU1 = shedU0 + sw_
    T.update(shedSide=shedSide, shedU0=shedU0, shedU1=shedU1, shedDepth=shedDepth, shedH=shedH, shedFlat=shedFlat, shedWin=shedWin)
    bw_ = bs.get('windows') if isinstance(bs.get('windows'), dict) else {}
    T['baseWin'] = [int(number(bw_.get(NAME[k]), 0) or 0) if stand == 2 and rise >= 1.2 else 0 for k in range(4)]

    # ---- the deck round it at the lower floor's level, a second one under the stair where that runs out beyond it, and what carries them
    dk = [0.0, 0.0, 0.0, 0.0]; dk2 = [0.0, 0.0, 0.0, 0.0]; dkRail = 0; dkTrack = near_side; dkReach = dkReach2 = 0.0; dkCols = 0
    if stand != 2:
        dm = r.get('deck_m') if isinstance(r.get('deck_m'), dict) else {}
        edge = 1.55 if stand == 5 else 1.45                  # how near a track's centre line a deck may come: a platform's own edge; the ties' ends and a little
        allp = np.concatenate([to_ab(pts) for nm, ti, pts in dense]) if dense else np.zeros((0, 2))
        def fit(rc, keep, what):
            """a deck drawn in off every track: while a track's centre line passes within `edge` of it, the side that need
            give least is drawn in (never inside `keep`). A deck over the cars' heads need not."""
            a0, a1, b0, b1 = rc
            if floor > 4.2: return [a0, a1, b0, b1]
            for _ in range(60):
                if not len(allp): break
                dx = np.maximum(np.maximum(a0 - allp[:, 0], allp[:, 0] - a1), 0); dz = np.maximum(np.maximum(b0 - allp[:, 1], allp[:, 1] - b1), 0)
                dd = np.hypot(dx, dz); i_ = int(np.argmin(dd))
                if dd[i_] >= edge - 1e-3: break
                pa, pb = allp[i_]; opts = []
                ga = math.sqrt(max(edge ** 2 - float(dz[i_]) ** 2, 0.0)); gb = math.sqrt(max(edge ** 2 - float(dx[i_]) ** 2, 0.0))
                if pa - ga >= keep[1]: opts.append((a1 - (pa - ga), 'a1', pa - ga))
                if pa + ga <= keep[0]: opts.append(((pa + ga) - a0, 'a0', pa + ga))
                if pb - gb >= keep[3]: opts.append((b1 - (pb - gb), 'b1', pb - gb))
                if pb + gb <= keep[2]: opts.append(((pb + gb) - b0, 'b0', pb + gb))
                opts = [o_ for o_ in opts if o_[0] > 1e-4]
                if not opts: rec.set.append('%s: it cannot be kept %.2f m off a track that passes %.2f m from it' % (what, edge, dd[i_])); break
                give, which, to = min(opts)
                if which == 'a1': a1 = to
                elif which == 'a0': a0 = to
                elif which == 'b1': b1 = to
                else: b0 = to
            return [a0, a1, b0, b1]
        ap = {}
        for k in range(4):
            if NAME[k] in dm: ap[k] = float(dm[NAME[k]]); continue
            usual = 0.3 if stand == 5 else (0.25 if stand in (3, 4) else 0.9)
            ap[k] = usual if dist[k] is None else max(0.15, min(usual if stand != 5 else 9.0, dist[k] - edge))
        main = [XW - ap[W_], XE + ap[E_], ZN - ap[N_], ZS + ap[S_]]
        if shedSide >= 0:
            for u_ in (shedU0 - 0.1, shedU1 + 0.1):
                p_ = on(shedSide, LO_R, u_, shedDepth + 0.3); main = [min(main[0], p_[0]), max(main[1], p_[0]), min(main[2], p_[1]), max(main[3], p_[1])]
        main = fit(main, [XW - 0.15, XE + 0.15, ZN - 0.15, ZS + 0.15], 'deck')
        if stair:                                           # under the stair, and a step or two beyond its foot
            sr = [1e9, -1e9, 1e9, -1e9]
            for nm, pts, y0_, y1_ in stair_rects:
                for p_ in pts: sr = [min(sr[0], p_[0] - 0.1), max(sr[1], p_[0] + 0.1), min(sr[2], p_[1] - 0.1), max(sr[3], p_[1] + 0.1)]
            keep2 = list(sr); fx, fz = T['stair_foot']; dv = T['stair_dir']
            sr = [min(sr[0], fx + dv[0] * 1.1 - 0.55), max(sr[1], fx + dv[0] * 1.1 + 0.55), min(sr[2], fz + dv[1] * 1.1 - 0.55), max(sr[3], fz + dv[1] * 1.1 + 0.55)]
            if sr[0] >= main[0] - 0.35 and sr[1] <= main[1] + 0.35 and sr[2] >= main[2] - 0.35 and sr[3] <= main[3] + 0.35:      # all but within the main deck: that is stretched a little
                main = fit([min(main[0], sr[0]), max(main[1], sr[1]), min(main[2], sr[2]), max(main[3], sr[3])], [XW - 0.15, XE + 0.15, ZN - 0.15, ZS + 0.15], 'deck')
            else:
                sr = fit(sr, keep2, 'the stair\'s deck')
                if sr[2] >= main[2] - 1e-6 and sr[3] <= main[3] + 1e-6:      # what of it lies on the main deck is left to that
                    if sr[0] < main[0] < sr[1] <= main[1]: sr[1] = main[0]
                    elif sr[1] > main[1] > sr[0] >= main[0]: sr[0] = main[1]
                elif sr[0] >= main[0] - 1e-6 and sr[1] <= main[1] + 1e-6:
                    if sr[2] < main[2] < sr[3] <= main[3]: sr[3] = main[2]
                    elif sr[3] > main[3] > sr[2] >= main[2]: sr[2] = main[3]
                dk2 = sr
        dk = main; a0, a1, b0, b1 = main
        ext = {W_: XW - a0, E_: a1 - XE, N_: ZN - b0, S_: b1 - ZS}
        rl = r.get('deck_rail')
        if isinstance(rl, list): dkRail = sum(1 << SIDE[str(s_)[0].upper()] for s_ in rl if str(s_)[:1].upper() in SIDE)
        else:
            for k in range(4):                                                          # a railing along each edge no track passes close by
                ea, eb = {S_: ((a0, b1), (a1, b1)), E_: ((a1, b0), (a1, b1)), N_: ((a0, b0), (a1, b0)), W_: ((a0, b0), (a0, b1))}[k]
                if stair and dk2[1] - dk2[0] < 0.1 and T['stair_dir'] == OUT[k]: continue      # (none where the stair comes down)
                if stair and dk2[1] - dk2[0] > 0.1:                                             # (nor along the edge the stair's own deck leaves by)
                    if k == W_ and dk2[1] <= a0 + 1e-6: continue
                    if k == E_ and dk2[0] >= a1 - 1e-6: continue
                    if k == N_ and dk2[3] <= b0 + 1e-6: continue
                    if k == S_ and dk2[2] >= b1 - 1e-6: continue
                if len(allp):
                    ab_ = np.array(eb) - np.array(ea); tt = np.clip(((allp - np.array(ea)) @ ab_) / max(ab_ @ ab_, 1e-9), 0, 1)
                    if np.linalg.norm(allp - (np.array(ea) + tt[:, None] * ab_), axis=1).min() < 2.85: continue
                dkRail |= 1 << k
        if stand in (0, 1):
            if dist[near_side] is None: dkCols = 2 if stand == 0 else 0
            else:
                dkReach = max(0.0, dist[near_side] - 2.3 - ext[near_side])
                ob = opposite(near_side)
                if dist[ob] is not None and stand == 0: dkReach2 = max(0.0, dist[ob] - 2.3 - ext[ob])
                elif stand == 0: dkCols = 1
    T.update(dk=dk, dk2=dk2, dkRail=dkRail, dkTrack=dkTrack, dkReach=dkReach, dkReach2=dkReach2, dkCols=dkCols)

    # ---- chimney, and the stove under it; the machine; the desk; the lamps
    ia0, ia1, ib0, ib1 = XW + WT, XE - WT, ZN + WT, ZS - WT       # the room
    taken = []                                                    # what stands in the room, in plan: (a0, a1, b0, b1)
    def inside_rect(k, u0, u1, depth):
        p = on(k, UP_R, u0, -WT); q_ = on(k, UP_R, u1, -WT - depth)
        return (min(p[0], q_[0]), max(p[0], q_[0]), min(p[1], q_[1]), max(p[1], q_[1]))
    if door_up: taken.append(inside_rect(door_up[0], door_up[1] - 0.1, door_up[2] + 0.1, 0.85))
    if baySide >= 0: taken.append(inside_rect(baySide, bayU0, bayU1, 0.35))
    mc = r.get('machine') if isinstance(r.get('machine'), dict) else None
    mk = str((mc or {}).get('kind') or '').lower()
    machine = 2 if 'panel' in mk else (1 if any(w_ in mk for w_ in ('mechanical', 'armstrong', 'saxby', 'lever frame', 'hand')) else 0)
    levers = int(number((mc or {}).get('levers'), 0) or 0)
    if mc is None: rec.set.append('machine = a desk-high machine of 12 levers (none recorded)')
    if levers <= 0:
        levers = 16 if machine == 1 else 12
        if mc is not None and machine != 2: rec.set.append('machine: no number of levers, %d drawn' % levers)
    per = 0.127 if machine == 1 else 0.1225; mdep = 0.55 if machine == 1 else (0.66 if machine == 2 else 0.62)
    def try_machine(k, lv):
        L = LEN[k]; need = 2.4 if machine == 2 else (0.20 if machine else 0.10) + per * lv
        tk = [(a_[0], a_[1]) for a_ in up[k] if a_[6] > a_[2] + 0.01]              # a door in that wall
        if baySide == k: return None
        spans = [s_ for s_ in free_spans(0.25, L - 0.25, tk, 0.25) if s_[1] - s_[0] >= need]
        if not spans: return None
        s0, s1 = max(spans, key=lambda s_: s_[1] - s_[0]); c = (s0 + s1) / 2
        rc = inside_rect(k, c - need / 2, c + need / 2, mdep + 0.30)
        if any(rect_overlap(rc, t_) for t_ in taken): return None
        return (k, c - need / 2, c + need / 2, rc)
    place = None; lv = levers
    order = [front, (front + 1) % 4, (front + 3) % 4, opposite(front)]
    while place is None and lv >= 3:
        for k in order:
            place = try_machine(k, lv)
            if place: break
        if place is None: lv -= 1
    machSide = -1; machU0 = machU1 = 0.0
    if place:
        machSide, machU0, machU1, rc = place; taken.append(rc)
        if lv != levers: rec.set.append('machine: %d of its %d levers drawn (the wall\'s length)' % (lv, levers))
        if machSide != front: rec.set.append('machine: against the %s wall (no room on the %s)' % (NAME[machSide], NAME[front]))
        levers = lv
    else: rec.set.append('machine: no room for it, left out'); levers = 0
    ch = r.get('chimney'); chimney = 0; chA = chB = 0.0
    if ch is None: ch = True; rec.set.append('chimney = true')
    if ch:
        chimney = 2 if (isinstance(ch, dict) and 'brick' in str(ch.get('kind', '')).lower()) or (not isinstance(ch, dict) and clad == 2) else 1
        want = [k_ for k_ in sides_in(ch.get('at') if isinstance(ch, dict) else r.get('chimney_at'))][:2]
        corners = [[N_, W_], [N_, E_], [S_, W_], [S_, E_]]
        if len(want) == 2: corners = [want] + [c_ for c_ in corners if set(c_) != set(want)]
        else: corners.sort(key=lambda c_: (front in c_, bool(door_up and door_up[0] in c_)))
        if isinstance(ch, dict) and number(ch.get('east_m')) is not None and number(ch.get('south_m')) is not None:      # its place given, from the building's middle
            chA = min(max(float(ch['east_m']), ia0 + 0.36), ia1 - 0.36); chB = min(max(float(ch['south_m']), ib0 + 0.36), ib1 - 0.36)
            taken.append((chA - 0.45, chA + 0.45, chB - 0.45, chB + 0.45)); corners = []
        for c_ in corners:
            a = (ia0 + 0.48) if W_ in c_ else (ia1 - 0.48); b = (ib0 + 0.48) if N_ in c_ else (ib1 - 0.48)
            rc = (a - 0.36, a + 0.36, b - 0.36, b + 0.36)
            if not any(rect_overlap(rc, t_) for t_ in taken): chA, chB = a, b; taken.append((a - 0.45, a + 0.45, b - 0.45, b + 0.45)); break
        else:
            if corners:
                a = (ia0 + 0.48) if W_ in corners[0] else (ia1 - 0.48); b = (ib0 + 0.48) if N_ in corners[0] else (ib1 - 0.48); chA, chB = a, b
                rec.set.append('stove: no clear corner, set in the %s%s one all the same' % (NAME[corners[0][0]], NAME[corners[0][1]]))
    deskSide = -1; deskU0 = 0.0
    if r.get('desk', True):
        for k in ([opposite(machSide)] if machSide >= 0 else []) + [opposite(front), (front + 1) % 4, (front + 3) % 4, front]:
            L = LEN[k]
            if baySide == k or L < 1.24 + 0.3: continue
            tk = [(a_[0], a_[1]) for a_ in up[k] if a_[6] > a_[2] + 0.01]
            for s0, s1 in sorted(free_spans(0.15, L - 0.15, tk, 0.2), key=lambda s_: s_[0] - s_[1]):
                for u0 in ((s0 + s1 - 1.24) / 2, s0, s1 - 1.24):
                    if u0 < s0 - 1e-6 or u0 + 1.24 > s1 + 1e-6: continue
                    rc = inside_rect(k, u0, u0 + 1.24, 0.64 + 0.30)
                    if not any(rect_overlap(rc, t_) for t_ in taken): deskSide, deskU0 = k, u0; break
                if deskSide >= 0: break
            if deskSide >= 0: taken.append(rc); break
        if deskSide < 0: rec.set.append('desk: no room for it, left out')
    longE = we > ws; Lr = (ia1 - ia0) if longE else (ib1 - ib0)
    nlamps = 1 if Lr < 3.7 else 2; lampA = [0.0, 0.0]; lampB = [0.0, 0.0]
    for i_ in range(nlamps):
        off = 0.0 if nlamps == 1 else (i_ * 2 - 1) * min(Lr / 2 - 1.15, Lr / 4)
        lampA[i_], lampB[i_] = (off, 0.0) if longE else (0.0, off)
    nout = 0; outA = [0.0, 0.0]; outB = [0.0, 0.0]; outY = [0.0, 0.0]; armA = [0.0, 0.0]; armB = [0.0, 0.0]
    if lit and r.get('lamps_outside', 1):
        d_ = stair_door or door_low or door_up
        if d_:
            k, u0, u1 = d_; upper = d_ is door_up and storeys >= 2; R_ = UP_R if (upper or storeys < 2) else LO_R; LL = wall_of(k, R_)[3]
            yd = (y1 if upper else 0.0) + 2.03
            ul = u1 + 0.30 if u1 + 0.45 < LL else u0 - 0.30
            p_ = on(k, R_, ul, 0.36); q_ = on(k, R_, ul, 0.0)
            outA[0], outB[0], armA[0], armB[0] = p_[0], p_[1], q_[0], q_[1]; outY[0] = min(yd + 0.12, (eaves if (upper or storeys < 2) else y1) - 0.55); nout = 1
            if dist[k] is not None and dist[k] < 3.3 and stand != 5:      # a wall a track passes close by: the lamp hangs over the cars' heads, under the eaves, or there is none
                clear_y = 3.84 + 0.30 - (floor if floor > -999 else 0.0)
                if eaves - 0.50 >= clear_y: outY[0] = max(outY[0], min(eaves - 0.50, max(clear_y, eaves - 0.55)))
                else: nout = 0
        if int(number(r.get('lamps_outside'), 1)) >= 2:
            k = front; p_ = on(k, UP_R, 0.3, 0.36); q_ = on(k, UP_R, 0.3, 0.0)
            outA[nout], outB[nout], armA[nout], armB[nout] = p_[0], p_[1], q_[0], q_[1]; outY[nout] = eaves - 0.55; nout += 1
    T.update(chimney=chimney, chA=chA, chB=chB, machine=machine, levers=levers, machSide=machSide, machU0=machU0, machU1=machU1, deskSide=deskSide, deskU0=deskU0,
             nlamps=nlamps, lampA=lampA, lampB=lampB, nout=nout, outA=outA, outB=outB, outY=outY, armA=armA, armB=armB)

    # ---- awnings; a name board
    aw = r.get('awning'); awn = []; awnc = (107, 115, 92); awnPlain = 0
    sides = []; akind = ''
    if isinstance(aw, dict):
        sides = [side_of(s_) for s_ in (aw.get('sides') or ([aw.get('side')] if aw.get('side') else []))]; akind = str(aw.get('kind') or '').lower()
        if aw.get('colour') not in (None, ''): awnc = colour(rec, 'awning colour', aw.get('colour'), 'olive')
        awnPlain = 1 if any(w_ in akind for w_ in ('metal', 'pent', 'corrugated', 'board', 'iron')) else 0
    elif isinstance(aw, list): sides = [side_of(s_) for s_ in aw]
    elif isinstance(aw, str): sides = [side_of(aw)]
    elif aw is True: sides = [front]
    for k in [s_ for s_ in sides if s_ is not None][:4]:
        hs = [h_ for h_ in up[k] if h_[6] <= h_[2] + 0.01]; drs = [h_ for h_ in up[k] if h_[6] > h_[2] + 0.01]
        if 'door' in akind and drs: lo = drs[0][0] - 0.15; hi = drs[0][1] + 0.15; out_ = 0.0
        elif baySide == k: lo = min([bayU0] + [h_[0] for h_ in hs]) - 0.1; hi = max([bayU1] + [h_[1] for h_ in hs]) + 0.1; out_ = bayDepth
        elif hs: lo = min(h_[0] for h_ in hs) - 0.18; hi = max(h_[1] for h_ in hs) + 0.18; out_ = 0.0
        else: continue
        if 'pent' in akind or 'length' in akind: lo, hi = 0.02, LEN[k] - 0.02
        awn.append((k, max(lo, 0.02), min(hi, LEN[k] - 0.02), out_))
    T['awn'] = awn; T['awnc'] = awnc; T['awnPlain'] = awnPlain
    sg = r.get('sign'); sign = None; signSide = -1; signU = signY = 0.0
    if isinstance(sg, dict): text = sg.get('text'); signSide = side_of(sg.get('side'), front)
    else: text = sg if isinstance(sg, str) else None; signSide = front
    if text:
        t_ = ''.join(c for c in str(text).upper() if c in GLYPHS).strip()
        if t_:
            sign = t_; signU = LEN[signSide] / 2
            signY = (y1 + sill) / 2 - 0.10 if storeys >= 2 else min(head + 0.10, eaves - 0.42)
        if t_ != str(text).upper().strip(): rec.set.append('sign: drawn as "%s"' % t_)
    T.update(sign=sign, signSide=signSide if sign else -1, signU=signU, signY=signY)
    T['set'] = rec.set
    return T, None


# ---------------------------------------------------------------- writing the rows
def f(v): return ('%.3ff' % v) if abs(v) < 1e5 else ('%.2ff' % v)
def hole(h): return '{%s, %s, %s, %s, %d, %d, %s}' % (f(h[0]), f(h[1]), f(h[2]), f(h[3]), int(h[4]), int(h[5]), f(h[6]))
def col(c): return '{%d, %d, %d, 255}' % tuple(c)
def cstr(s): return '"%s"' % s.replace('\\', '\\\\').replace('"', '\\"')
def row(T):
    Z = [0, 0, 0, 0, 0, 0, 0]
    up = ', '.join('{' + ', '.join(hole(h) for h in (T['up'][k] + [Z] * 6)[:6]) + '}' for k in range(4))
    low = ', '.join('{' + ', '.join(hole(h) for h in (T['low'][k] + [Z] * 3)[:3]) + '}' for k in range(4))
    awn = (T['awn'] + [(-1, 0, 0, 0)] * 4)[:4]
    p = []
    p.append('%s, %s, %s, %s, %s, %s, {%d, %d}' % (cstr(T['name']), f(T['x']), f(T['z']), f(T['rail']), '%.5ff' % T['e'][0], '%.5ff' % T['e'][1], T['sec'][0], T['sec'][1]))
    p.append('%d, %s, %s, %s, %s, {%s}, %s, %s, %s, %s' % (T['stand'], 'SWT_ON_THE_GROUND' if T['floor'] <= -999 else f(T['floor']), f(T['rise']), f(T['we']), f(T['ws']), ', '.join(f(v) for v in T['lowIn']), f(T['y1']), f(T['yb']), f(T['yh']), f(T['ye'])))
    p.append('%d, %d, %d, %d, %s, %s, %d, %s, %s, %s, %s, %s' % (T['roof'], T['ridgeE'], T['seams'], T['fall'], '%.4ff' % T['pitch'], f(T['overhang']), T['clad'], col(T['body']), col(T['body2']), col(T['trim']), col(T['sash']), col(T['roofc'])))
    p.append('{%s}, {%s}' % (up, ', '.join(str(min(6, len(T['up'][k]))) for k in range(4))))
    p.append('{%s}, {%s}' % (low, ', '.join(str(min(3, len(T['low'][k]))) for k in range(4))))
    p.append('%d, %s, %s, %s, %s, %s, %s' % (T['baySide'], f(T['bayU0']), f(T['bayU1']), f(T['bayDepth']), f(T['bayCant']), hole(T['bayFront']), hole(T['bayEnd'])))
    p.append('%d, %s, %s, %s, %s, %s, %s, %d, %d' % (T['stair'], f(T['stTop']), f(T['stA']), f(T['stB']), '%.5ff' % T['stFa'], '%.5ff' % T['stFb'], f(T['stLand']), T['stTurn'], T['stWall']))
    p.append('%d, %s, %s' % (T['chimney'], f(T['chA']), f(T['chB'])))
    p.append('{%s}, {%s}, {%s}, {%s}, %s, %d' % (', '.join(str(a[0]) for a in awn), ', '.join(f(a[1]) for a in awn), ', '.join(f(a[2]) for a in awn), ', '.join(f(a[3]) for a in awn), col(T['awnc']), T['awnPlain']))
    p.append('%s, %d, %s, %s' % (cstr(T['sign']) if T['sign'] else 'nullptr', T['signSide'], f(T['signU']), f(T['signY'])))
    p.append('{%s}, {%s}, %d, %d, %s, %s, %d' % (', '.join(f(v) for v in T['dk']), ', '.join(f(v) for v in T['dk2']), T['dkRail'], T['dkTrack'], f(T['dkReach']), f(T['dkReach2']), T['dkCols']))
    p.append('%d, %d, %d, %d, %s, %s, %d, %s' % (T['lit'], T['machine'], T['levers'], T['machSide'], f(T['machU0']), f(T['machU1']), T['deskSide'], f(T['deskU0'])))
    p.append('%d, {%s, %s}, {%s, %s}' % (T['nlamps'], f(T['lampA'][0]), f(T['lampA'][1]), f(T['lampB'][0]), f(T['lampB'][1])))
    p.append('%d, {%s}, {%s}, {%s}, {%s}, {%s}' % (T['nout'], *[', '.join(f(v) for v in T[k]) for k in ('outA', 'outB', 'outY', 'armA', 'armB')]))
    p.append('%d, %s, %s, %s, %s, %d, {%d, %d, %d}, {%d, %d, %d, %d}' % (T['shedSide'], f(T['shedU0']), f(T['shedU1']), f(T['shedDepth']), f(T['shedH']), T['shedFlat'], *T['shedWin'], *T['baseWin']))
    return '  {' + ',\n   '.join(p) + '},\n'
def resolve_all(W=None):
    W = W or load_world(); out = []; left = []
    for r in read_records():
        T, why = resolve(r, W)
        if T is None: left.append((str(r.get('name', '?')), r.get('_file', ''), why))
        else: out.append(T)
    out.sort(key=lambda T: (T['s'], T['name']))
    return W, out, left
def main():
    W, towers, left = resolve_all()
    path = os.path.join(ROOT, 'src/gen/switch_towers.cpp')
    with open(path, 'w') as fh:
        fh.write('// Generated by tools/build_switch_towers.py from data/switch_towers*.json: the switch towers\' settings, one row a tower. Do not edit.\n')
        fh.write('#include "../switch_tower.h"\n')
        fh.write('extern const SwitchTower SWITCH_TOWERS[] = {\n')
        for T in towers:
            fh.write('  // %s (%s): s %.0f, %.1f m from %s\n' % (T['name'], T['record'].get('_file', ''), T['s'], T['track_d'], T['track']))
            fh.write(row(T))
        fh.write('  {}\n};\n')
        fh.write('extern const int NSWITCH_TOWERS = %d;\n' % len(towers))
    print('%d towers written to src/gen/switch_towers.cpp' % len(towers))
    for T in towers:
        lat, lon = unproj(W, T['x'], T['z'])
        print('%s (%s)' % (T['name'], T['record'].get('_file', '')))
        print('    at x %.1f z %.1f (%.6f, %.6f), s %.0f, %.1f m from the route; %.2f m from %s, rails at %.2f; its own east (%.3f, %.3f); sections %d main, %d Evanston'
              % (T['x'], T['z'], lat, lon, T['s'], T['d_route'], T['track_d'], T['track'], T['rail'], T['e'][0], T['e'][1], T['sec'][0], T['sec'][1]))
        if 'shift' in T: print('    moved %.2f m east, %.2f m north of its recorded place: %s' % T['shift'])
        if 'shift_own' in T: print('    moved %.2f m to its own east, %.2f m to its own north: %s' % T['shift_own'])
        print('    tracks before its walls: ' + ', '.join('%s %s' % (NAME[k], ('%.2f m' % T['dist'][k]) if T['dist'][k] is not None else 'none') for k in (N_, E_, S_, W_)) + '; front %s' % NAME[T['front']])
        if T['set']: print('    set by this tool: ' + '; '.join(T['set']))
    for nm, fn, why in left: print('%s (%s): %s' % (nm, fn, why))
if __name__ == '__main__':
    if os.environ.get('LINE'): raise SystemExit('tools/build_switch_towers.py makes one list for every line: run it without LINE')
    main()
