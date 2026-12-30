#!/usr/bin/env python3
"""The word "Electroliner" in the script the trains carried on their sides, for the heading of the page where a train is chosen.

The lettering is this project's own drawing: every letter is a few strokes, each a centre line through the
points listed below (a smooth curve through them) with the width of the painted stroke at each point. The
proportions were measured by eye on photographs of 801-802 as restored at the Illinois Railway Museum and
checked against period photographs and the railroad's own printed name (docs/DATA.md, "The title screen's
"Electroliner" in the cars' own script"). No photograph is read by this tool and none is in the repository.

  python3 tools/title_script.py            writes web/title_script.png
  python3 tools/title_script.py --check    says whether the file in web/ is what the table makes

Units: the height of the small letters (e, c, o, n) is about 91 on a baseline of 0; x runs to the right, y up.
A stroke is (name, cap at its start, cap at its end, points); a point is (x, y, width across the stroke).
Caps: 'round'; 'butt' (square across); ('cut', dx, dy) a straight cut lying along that direction, as a
signwriter's flat brush leaves the top of an l or the end of the long bar.
"""
import os, sys, math, zlib, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SLANT = ('cut', 0.45, 1.0)      # ends cut parallel to the stems, which lean 0.45 to 0.47 across for 1 up
LEVEL = ('cut', 1.0, 0.0)       # ends cut level: the tops of l, t, i, n and r, the feet of n and the last r

STROKES = [
    # ---- E: a heavy arm, a bowl, a leaf-shaped loop at the waist, a larger bowl and a base that runs into the l
    ('E arm and upper bowl', SLANT, 'round', [
        (261, 200.8, 52), (200, 200.8, 52), (150, 198.3, 51.5), (125.5, 192.3, 53), (108.5, 185.8, 53),
        (94, 176.8, 51), (81.5, 164.3, 48), (75, 150.8, 45.5), (72.5, 138.8, 42), (74, 123.3, 39),
        (80, 110.3, 34), (86, 102.3, 26)]),
    ('E loop, upper side', 'round', 'round', [
        (90, 99.3, 14), (104, 103.3, 14), (118, 106.8, 15), (143, 109.8, 19), (164, 110.3, 20),
        (185, 108.8, 17), (203, 104.8, 12.5), (215, 101.8, 6), (222, 100.3, 1)]),
    ('E loop, lower side', 'round', 'round', [
        (222, 100.3, 1), (212, 96.8, 5), (200, 93.3, 8.5), (185, 89.8, 11), (169, 86.1, 12),
        (150.5, 83.3, 12), (132, 85.3, 12), (116, 88.6, 13.5), (103, 92.3, 13), (92, 97.3, 12)]),
    ('E lower bowl and base', 'round', 'round', [
        (84, 99.3, 20), (70.5, 90.3, 20.6), (54.5, 79.3, 23.6), (42, 65.3, 30), (36, 51.3, 37),
        (37.5, 35.3, 43), (48, 23.8, 44), (69, 21.8, 43), (121.5, 20.8, 41), (158, 22.8, 37),
        (187, 26.8, 29), (208, 32.3, 19), (221.5, 36.8, 9), (227, 38.8, 5)]),
    # ---- l
    ('l stem', LEVEL, 'round', [(306.1, 158, 45.3), (253.5, 44.4, 45.3), (243.5, 22.9, 42)]),
    ('l foot', 'round', 'round', [
        (252, 21.9, 40), (280, 21.4, 42.5), (300, 22.4, 41), (314, 23.9, 37), (329.5, 28.9, 27),
        (337, 33.4, 18), (341, 37.6, 10)]),
    # ---- e: up from the l's foot into the thin bar; the bowl begins cut level at the bar's end, goes over the top,
    #      down the heavy back and out along the line
    ('e bar', 'round', 'butt', [
        (341, 37.6, 10), (358, 46, 16), (376, 50, 22), (384, 52.5, 19), (392, 57, 12.4), (400, 57.9, 11.4),
        (410, 58, 11.3), (432, 58.1, 11.3)]),
    ('e bowl and foot', LEVEL, 'round', [
        (436, 52.5, 37.5), (436, 64.7, 37.5), (437, 74, 27), (431, 81, 18), (424, 85.7, 12),
        (408, 84.2, 14), (392, 78, 22.4), (378.5, 70.7, 28.7), (364, 56.7, 30), (360, 38.7, 36),
        (368, 25.7, 42), (380, 22.7, 41.5), (390, 22.2, 41), (437, 22.7, 40), (466, 27.2, 35),
        (487, 33.2, 23), (499, 37.2, 13)]),
    # ---- c: a drop at the top that begins cut on the slant, a thin arch, a heavy back and foot
    ('c', SLANT, 'round', [
        (590, 67, 29), (603, 68, 29), (606.5, 76, 24), (601, 84, 16), (589, 86.3, 10), (570.5, 82.3, 14.6),
        (555, 74.5, 24), (541, 64, 35), (532, 54.5, 46), (529, 40, 50), (537, 27.5, 46),
        (555, 22, 43.5), (598, 21.5, 43), (629.5, 23, 40), (658.4, 27.7, 30.6), (678, 33, 20),
        (686.8, 35.5, 15)]),
    # ---- t, and the long bar that crosses it from over the e to over the o
    ('t stem', LEVEL, 'round', [(770.8, 161, 49.3), (715.6, 43.7, 49.3), (706.2, 23.7, 46)]),
    ('t foot and the neck of the r', 'round', 'round', [
        (715, 22.7, 42), (742.6, 21.7, 43.5), (782, 23, 40.6), (808, 27, 32.6), (820, 32.2, 23),
        (829, 38.2, 14), (836, 46.2, 12.5), (841, 53.7, 13), (842, 61.7, 16)]),
    ('bar', SLANT, SLANT, [(456, 126, 24), (1155, 126, 24)]),
    # ---- r: a round ear, a level shoulder, a stem and a foot
    ('r ear', 'round', 'round', [(838.5, 77, 46), (839.5, 77, 46)]),
    ('r shoulder', 'butt', 'butt', [(850, 71, 28), (864, 74, 28), (882, 74, 28)]),
    ('r stem', LEVEL, 'round', [(901.5, 88.2, 43.8), (884, 49, 43.8), (871, 21.5, 42)]),
    ('r foot', 'round', 'round', [
        (878, 21.5, 42), (919, 22, 42.6), (947.9, 23, 40), (963, 25.3, 35), (976.8, 30.3, 24.5),
        (985, 35, 15), (989.8, 37, 11)]),
    # ---- o, and the heavy link that climbs from it to the l
    ('o', 'round', 'round', [
        (1083, 76.5, 12), (1066, 79, 20), (1046, 75.5, 29.6), (1025.5, 61, 41.7), (1017, 46, 46),
        (1021, 30, 45), (1036, 17.5, 35), (1058, 16.3, 24.6), (1075, 22.5, 21), (1087, 33, 22),
        (1092, 45, 21)]),
    ('o link', ('cut', 0.0, 1.0), SLANT, [
        (1082, 59, 27), (1100.5, 60.2, 38.5), (1126.8, 65, 38.5), (1153, 69.8, 34), (1176, 76.2, 22)]),
    # ---- l
    ('l stem', LEVEL, 'round', [(1238.8, 158, 48), (1186, 42.1, 48), (1177, 24, 47)]),
    ('l foot', 'round', 'round', [
        (1185, 21.5, 42), (1205.8, 21, 42), (1240, 21.8, 39.4), (1258, 25.7, 31.4), (1269, 30.8, 20.6),
        (1274, 33.8, 14.5)]),
    # ---- i and its dot (wider than it is tall)
    ('i stem', LEVEL, 'round', [(1323.8, 87, 43.7), (1302.9, 41.5, 47), (1294.8, 24, 46)]),
    ('i foot', 'round', 'round', [
        (1305, 21, 41), (1337, 20.5, 41), (1363.7, 22.2, 37.4), (1379.5, 25.3, 30.6), (1387, 29, 23),
        (1391, 33, 14.5)]),
    ('i dot', 'round', 'round', [(1333, 124.5, 52.6), (1347, 124.5, 52.6)]),
    # ---- n: a stem cut level at both ends, an arch out of it, a heavy second stem and a foot
    ('n first stem', LEVEL, LEVEL, [(1441.4, 88.2, 40.9), (1405.8, 0, 48.3)]),
    ('n arch and second stem', 'round', 'round', [
        (1445, 68.4, 17), (1462, 70.5, 17.5), (1478, 72, 25), (1492, 70, 38), (1504.5, 66.5, 47),
        (1501, 52, 54), (1494, 40.4, 51), (1489, 23.5, 47)]),
    ('n foot', 'round', 'round', [
        (1495, 21.5, 43), (1525, 21.5, 43.5), (1550.5, 21.5, 43), (1577, 24.6, 36.8), (1592.6, 29.7, 26),
        (1599.5, 34.2, 16)]),
    # ---- e, as the first, and on up into the neck of the last r
    ('e bar', 'round', 'butt', [
        (1599.5, 34.2, 16), (1617, 46, 16), (1634, 51, 20), (1643, 53.5, 18.5), (1651, 57.3, 13.4),
        (1660, 58.9, 11.6), (1672, 59.2, 11), (1697, 59.3, 11.3)]),
    ('e bowl, foot and the neck of the r', LEVEL, 'round', [
        (1700.5, 53.9, 41), (1701, 67, 41), (1701.5, 75.5, 30), (1694, 83, 17),
        (1688.5, 86, 12.4), (1671.6, 84.5, 15), (1655, 79.3, 20), (1640.7, 72.3, 26), (1624, 58, 32),
        (1620, 42, 38), (1627, 27, 42), (1642, 23, 44), (1680, 21.2, 42.4), (1720, 21.5, 42),
        (1745, 23, 40), (1760, 25, 37), (1772, 31, 26), (1781, 38, 16), (1787, 47, 13.5),
        (1791.5, 55.5, 13.5), (1793, 66, 16)]),
    # ---- the last r: its stem cut level on the line, and the tail drawn out to the right
    ('r ear', 'round', 'round', [(1789.5, 84, 48), (1790.5, 84, 48)]),
    ('r shoulder', 'butt', 'butt', [(1800, 79, 24), (1814, 81, 24), (1830, 81, 24)]),
    ('r stem', LEVEL, LEVEL, [(1851.9, 93, 46), (1815, 0, 45)]),
    ('r tail', 'round', 'round', [
        (1825, 22.3, 44.5), (1863, 22.3, 44.6), (1912, 22.6, 44.2), (1944.7, 23.5, 42), (1961, 25.1, 38.4),
        (1974, 27.9, 32.6), (1983.9, 31, 26), (1989.5, 34.3, 18), (1993, 38, 10), (1995, 41, 4)]),
    ('r tail, its upper edge kept level to the end', 'butt', 'round', [(1940, 39.6, 10), (1990, 39.6, 10)]),
]

# the drawing's box in units, and the picture made of it
X0, X1, Y0, Y1 = -8.0, 2004.0, -6.0, 232.0
WIDTH = 1600                    # pixels across; the height follows
OVER = 5                        # each pixel is the mean of OVER x OVER samples
SOFT = 1.1                      # units: corners eased by this much, as paint eases them
COLOUR = (0xE4, 0xE8, 0xEA)     # aluminium paint seen in daylight (the page's own light grey, a touch cooler)
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'web', 'title_script.png')


def curve(points, step=1.0):
    """A smooth curve through the points (centripetal Catmull-Rom), sampled about every `step` units; the width goes from
    point to point by a monotone curve, so that it is never more or less than the widths given either side of it."""
    P = np.array(points, float)
    if len(P) == 2:
        n = max(2, int(math.hypot(*(P[1, :2] - P[0, :2])) / step) + 1)
        t = np.linspace(0, 1, n)[:, None]
        return P[0] * (1 - t) + P[1] * t
    Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]])
    out, at = [], []
    for i in range(1, len(Q) - 2):
        p0, p1, p2, p3 = Q[i - 1][:2], Q[i][:2], Q[i + 1][:2], Q[i + 2][:2]
        d = lambda a, b: max(1e-6, math.hypot(*(b - a))) ** 0.5
        t0 = 0.0; t1 = t0 + d(p0, p1); t2 = t1 + d(p1, p2); t3 = t2 + d(p2, p3)
        n = max(2, int(math.hypot(*(p2 - p1)) / step) + 1)
        for t in np.linspace(t1, t2, n, endpoint=(i == len(Q) - 3)):
            a1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1
            a2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2
            a3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            b1 = (t2 - t) / (t2 - t0) * a1 + (t - t0) / (t2 - t0) * a2
            b2 = (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3
            out.append((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2)
            at.append((i - 1) + (t - t1) / (t2 - t1))
    # the widths: a cubic from point to point whose slopes are limited so that it cannot overshoot (Fritsch and Carlson)
    w = P[:, 2]; h = np.maximum(np.hypot(*np.diff(P[:, :2], axis=0).T), 1e-6); dl = np.diff(w) / h
    m = np.zeros(len(w)); m[0], m[-1] = dl[0], dl[-1]
    for k in range(1, len(w) - 1):
        if dl[k - 1] * dl[k] > 0:
            a, b = 2 * h[k] + h[k - 1], h[k] + 2 * h[k - 1]
            m[k] = (a + b) / (a / dl[k - 1] + b / dl[k])
    ws = []
    for u in at:
        k = min(int(u), len(w) - 2); x = u - k
        h00, h10, h01, h11 = 2 * x**3 - 3 * x**2 + 1, x**3 - 2 * x**2 + x, -2 * x**3 + 3 * x**2, x**3 - x**2
        ws.append(h00 * w[k] + h10 * h[k] * m[k] + h01 * w[k + 1] + h11 * h[k] * m[k + 1])
    return np.column_stack([np.array(out), np.array(ws)])


def clip(poly, e, m):
    """The part of a polygon on the side of the line through e that its normal m points to."""
    out = []
    for i in range(len(poly)):
        p, q = np.array(poly[i - 1]), np.array(poly[i])
        dp, dq = float((p - e) @ m), float((q - e) @ m)
        if (dp >= 0) != (dq >= 0): out.append(tuple(p + (q - p) * (dp / (dp - dq))))
        if dq >= 0: out.append(tuple(q))
    return out


def outline(stroke):
    """The pieces of one stroke as polygons and discs in units: [('poly', [(x, y), ...]) | ('disc', x, y, r)]."""
    name, cap0, cap1, pts = stroke
    C = curve(pts)
    xy = C[:, :2]; w = np.maximum(C[:, 2], 0.2)
    tan = np.gradient(xy, axis=0); tan /= np.maximum(np.hypot(tan[:, 0], tan[:, 1]), 1e-9)[:, None]
    run = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(xy, axis=0).T))])
    near = [run, run[-1] - run]                     # how far along the stroke each point is from its two ends
    cuts = []
    for end, cap, out in ((0, cap0, -tan[0]), (-1, cap1, tan[-1])):
        if isinstance(cap, tuple):                  # a straight cut along (dx, dy) through the end point: the stroke is
            c = np.array(cap[1:], float); c /= math.hypot(*c)       # run on past its end and cut off along that line
            m = np.array([-c[1], c[0]]); m = m if float(m @ out) < 0 else -m
            cuts.append((end, xy[end].copy(), m, 0.75 * w[end]))
            far = xy[end] + out * w[end]
            if end == 0:
                xy = np.vstack([far, xy]); w = np.concatenate([[w[0]], w]); tan = np.vstack([tan[0], tan])
                near = [np.concatenate([[0.0], n]) for n in near]
            else:
                xy = np.vstack([xy, far]); w = np.concatenate([w, [w[-1]]]); tan = np.vstack([tan, tan[-1]])
                near = [np.concatenate([n, [0.0]]) for n in near]
    nor = np.stack([-tan[:, 1], tan[:, 0]], axis=1)
    L = xy + nor * (w / 2)[:, None]; R = xy - nor * (w / 2)[:, None]
    parts = []
    for i in range(len(xy) - 1):                    # each piece in two halves about the centre line, so that a tight
        a, b = tuple(xy[i]), tuple(xy[i + 1])       # bend folds only its inner half
        for poly in ([tuple(L[i]), tuple(L[i + 1]), b, a], [a, b, tuple(R[i + 1]), tuple(R[i])]):
            for end, e, m, reach in cuts:           # (a cut trims only the pieces near its own end)
                if min(near[end][i], near[end][i + 1]) < reach: poly = clip(poly, e, m)
            if len(poly) >= 3: parts.append(('poly', poly))
    for i in range(len(xy)):                        # a disc at each point fills the inside of a tight bend and rounds
        cap = cap0 if i == 0 else cap1 if i == len(xy) - 1 else 'round'       # the round ends
        if cap != 'round': continue
        if any(near[end][i] < reach and float((xy[i] - e) @ m) < w[i] / 2 for end, e, m, reach in cuts): continue
        parts.append(('disc', xy[i, 0], xy[i, 1], w[i] / 2))                   # (none may reach past a straight cut)
    return parts


def mask(px_per_unit, box=(X0, X1, Y0, Y1), strokes=STROKES, soft=SOFT):
    """The lettering as a float array 0..1 (1 = paint), drawn at px_per_unit, with nothing else done to it."""
    x0, x1, y0, y1 = box
    W = int(round((x1 - x0) * px_per_unit)); H = int(round((y1 - y0) * px_per_unit))
    im = Image.new('L', (W, H), 0); d = ImageDraw.Draw(im)
    P = lambda x, y: ((x - x0) * px_per_unit, (y1 - y) * px_per_unit)
    for s in strokes:
        for part in outline(s):
            if part[0] == 'poly': d.polygon([P(*q) for q in part[1]], fill=255)
            else:
                _, x, y, r = part
                cx, cy = P(x, y); rr = r * px_per_unit
                d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=255)
    if soft > 0:                                    # ease the corners: blur, then sharpen the edge again
        b = np.asarray(im.filter(ImageFilter.GaussianBlur(soft * px_per_unit)), float) / 255.0
        k = soft * px_per_unit * 0.8                # about one sample wide after the cut
        return np.clip((b - 0.5) * k + 0.5, 0.0, 1.0)
    return np.asarray(im, float) / 255.0


def picture():
    ppu = WIDTH * OVER / (X1 - X0)
    m = mask(ppu)
    H = (m.shape[0] // OVER) * OVER; W = (m.shape[1] // OVER) * OVER
    a = m[:H, :W].reshape(H // OVER, OVER, W // OVER, OVER).mean(axis=(1, 3))
    return np.round(a * 255).astype(np.uint8)       # the cover of each pixel, 0..255


def png_bytes(alpha):
    """An 8-bit palette PNG: one colour, 256 levels of cover in the palette's transparency. Written here byte for byte, so
    that the same table always makes the same file."""
    h, w = alpha.shape
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    raw = b''.join(b'\x00' + alpha[y].tobytes() for y in range(h))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0))
            + chunk(b'PLTE', bytes(COLOUR) * 256) + chunk(b'tRNS', bytes(range(256)))
            + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


if __name__ == '__main__':
    data = png_bytes(picture())
    if '--check' in sys.argv:
        same = os.path.exists(OUT) and open(OUT, 'rb').read() == data
        print('web/title_script.png is what the table makes' if same else 'web/title_script.png DIFFERS from what the table makes')
        sys.exit(0 if same else 1)
    open(OUT, 'wb').write(data)
    w, h = struct.unpack('>II', data[16:24])
    print('web/title_script.png: %d by %d pixels, %d bytes' % (w, h, len(data)))
