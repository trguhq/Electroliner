#!/usr/bin/env python3
"""Draw a building file of the kit (tools/kit_spec.py) flat: its plan, with every wall's name and length, and what one sees of it
squarely from the north, east, south and west, with a grid of 10 m, to be laid beside a photograph and counted.
usage: kit_elev.py file.json [more ...] [--out dir]     -> <slug>.png beside each file (or in dir)"""
import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit_spec as K
from PIL import Image, ImageDraw, ImageFont
try: FONT = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 15); SMALL = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 12)
except Exception: FONT = SMALL = ImageFont.load_default()
SKY, INK = (214, 224, 232), (30, 34, 40)
def rgb(c, k=1.0): return tuple(int(max(0, min(1, v * k)) * 255) for v in c)
LIT = {'N': 0.86, 'E': 1.0, 'S': 1.0, 'W': 0.92}


def roof_faces(m):
    """a pitched roof's faces, as lists of corners (x, z, y) with a colour; over the mass's four corners, or its bounding rectangle"""
    r = m['roof']; kind = r['kind']; y, top = m['y1'], r['top']; P = m['pts']; col = r['col']
    if kind in ('flat', 'none') or top <= y: return []
    if m['ring']:                                                     # a shed down from the outer wall to the inner, or up
        n = m['ring']['n']; out = []; yi = m['ring']['y1in']
        for i in range(n): a, b, c, d = P[i], P[i + 1], P[2 * n + 1 - i - 1], P[2 * n + 1 - i]; out.append(([(*a, y), (*b, y), (*c, yi), (*d, yi)], col))
        return out
    if kind in ('cone', 'pyramid') and len(P) != 4 or kind == 'cone':
        cx, cz = sum(p[0] for p in P) / len(P), sum(p[1] for p in P) / len(P)
        return [([(*P[i], y), (*P[(i + 1) % len(P)], y), (cx, cz, top)], K.norm3([v * (0.9 + 0.1 * (i % 2)) for v in col])) for i in range(len(P))]
    if kind == 'dome':
        cx, cz = sum(p[0] for p in P) / len(P), sum(p[1] for p in P) / len(P); out = []; N = 5
        for k in range(N):
            f0, f1 = math.cos(k / N * math.pi / 2), math.cos((k + 1) / N * math.pi / 2); y0, y1 = y + (top - y) * math.sin(k / N * math.pi / 2), y + (top - y) * math.sin((k + 1) / N * math.pi / 2)
            for i in range(len(P)):
                a, b = P[i], P[(i + 1) % len(P)]; g = lambda p, f: (cx + (p[0] - cx) * f, cz + (p[1] - cz) * f)
                out.append(([(*g(a, f0), y0), (*g(b, f0), y0), (*g(b, f1), y1), (*g(a, f1), y1)], col))
        return out
    if len(P) != 4: x0, z0, x1, z1 = min(p[0] for p in P), min(p[1] for p in P), max(p[0] for p in P), max(p[1] for p in P); P = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    e = [math.dist(P[i], P[(i + 1) % 4]) for i in range(4)]; d0 = (P[1][0] - P[0][0], P[1][1] - P[0][1])
    along0 = (e[0] + e[2] >= e[1] + e[3]) if r['ridge'] not in ('x', 'z') else ((abs(d0[0]) >= abs(d0[1])) == (r['ridge'] == 'x'))
    if not along0: P = P[1:] + P[:1]; e = e[1:] + e[:1]               # now the ridge runs along P0-P1 and P3-P2
    mid = lambda a, b, f=0.5: (a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f)
    A, B, C, D = P; L, W = (e[0] + e[2]) / 2, (e[1] + e[3]) / 2
    ra, rb = mid(A, D), mid(B, C)
    if kind == 'gable': return [([(*A, y), (*B, y), (*rb, top), (*ra, top)], col), ([(*D, y), (*C, y), (*rb, top), (*ra, top)], col), ([(*A, y), (*D, y), (*ra, top)], m['wall']), ([(*B, y), (*C, y), (*rb, top)], m['wall'])]
    if kind == 'hip':
        i = min(0.5, W / 2 / L); r0, r1 = mid(ra, rb, i), mid(ra, rb, 1 - i)
        return [([(*A, y), (*B, y), (*r1, top), (*r0, top)], col), ([(*D, y), (*C, y), (*r1, top), (*r0, top)], col), ([(*A, y), (*D, y), (*r0, top)], col), ([(*B, y), (*C, y), (*r1, top)], col)]
    if kind == 'pyramid': c = mid(ra, rb); return [([(*P[i], y), (*P[(i + 1) % 4], y), (*c, top)], col) for i in range(4)]
    if kind == 'mansard':
        i = min(0.42 * (top - y), 0.3 * min(L, W)); fu, fv = i / L, i / W
        Q = [mid(mid(A, B, fu), mid(D, C, fu), fv), mid(mid(A, B, 1 - fu), mid(D, C, 1 - fu), fv), mid(mid(A, B, 1 - fu), mid(D, C, 1 - fu), 1 - fv), mid(mid(A, B, fu), mid(D, C, fu), 1 - fv)]
        return [([(*P[i], y), (*P[(i + 1) % 4], y), (*Q[(i + 1) % 4], top), (*Q[i], top)], col) for i in range(4)] + [([(*q, top) for q in Q], col)]
    if kind == 'barrel':
        # (an arc of a circle over the walls, as a bowstring truss or a vault is; a half ellipse where it is higher than half the width)
        out = []; N = 8; h, w = top - y, W / 2
        if h < w: R = (w * w + h * h) / 2 / h; q = math.asin(min(1, w / R)); arc = [(0.5 + R * math.sin(q * (2 * k / N - 1)) / W, y + h - R + R * math.cos(q * (2 * k / N - 1))) for k in range(N + 1)]
        else: arc = [(0.5 - 0.5 * math.cos(math.pi * k / N), y + h * math.sin(math.pi * k / N)) for k in range(N + 1)]
        for k in range(N): out.append(([(*mid(A, D, arc[k][0]), arc[k][1]), (*mid(B, C, arc[k][0]), arc[k][1]), (*mid(B, C, arc[k + 1][0]), arc[k + 1][1]), (*mid(A, D, arc[k + 1][0]), arc[k + 1][1])], col))
        for s, t in ((A, D), (B, C)): out.append(([(*mid(s, t, f), h) for f, h in arc], m['wall']))
        return out
    if kind == 'shed':
        lo = K.SIDES.get(r['low'] or 'S', (0, 1)); hi = [(*p, top if p[0] * lo[0] + p[1] * lo[1] < sum(q[0] * lo[0] + q[1] * lo[1] for q in P) / 4 else y) for p in P]
        return [(hi, col)] + [([(*P[i], y), (*P[(i + 1) % 4], y), hi[(i + 1) % 4], hi[i]], m['wall']) for i in range(4)]
    if kind == 'saw':
        out = []; n = max(1, r['teeth']); g = K.SIDES.get(r['glass'], (0, -1)); fwd = (B[0] - A[0]) * g[0] + (B[1] - A[1]) * g[1] > 0; across = abs((B[0] - A[0]) * g[0] + (B[1] - A[1]) * g[1]) > abs((D[0] - A[0]) * g[0] + (D[1] - A[1]) * g[1])
        if not across: A, B, C, D = B, C, D, A; fwd = (B[0] - A[0]) * g[0] + (B[1] - A[1]) * g[1] > 0
        for k in range(n):
            f0, f1 = k / n, (k + 1) / n; g0, g1 = (f1, f0) if fwd else (f0, f1)      # the upright glass at g0, the slope down to g1
            a, b, c, d = mid(A, B, g0), mid(D, C, g0), mid(A, B, g1), mid(D, C, g1)
            out += [([(*a, y), (*b, y), (*b, top), (*a, top)], K.PALETTE['glass']), ([(*a, top), (*b, top), (*d, y), (*c, y)], col), ([(*a, y), (*a, top), (*c, y)], m['wall']), ([(*b, y), (*b, top), (*d, y)], m['wall'])]
        return out
    if kind == 'monitor':
        w = (r['w'] or W * 0.3) / W / 2; f = 0.04
        Q = [mid(mid(A, B, f), mid(D, C, f), 0.5 - w), mid(mid(A, B, 1 - f), mid(D, C, 1 - f), 0.5 - w), mid(mid(A, B, 1 - f), mid(D, C, 1 - f), 0.5 + w), mid(mid(A, B, f), mid(D, C, f), 0.5 + w)]
        h = top - y
        return [([(*Q[i], y), (*Q[(i + 1) % 4], y), (*Q[(i + 1) % 4], top), (*Q[i], top)], K.PALETTE['glass']) for i in range(4)] + [([(*q, top) for q in Q], col)]
    return []


def elevation(s, side, scale, W, H, x_min, ground=26):
    im = Image.new('RGB', (W, H), SKY); d = ImageDraw.Draw(im); n = K.SIDES[side]; right = (n[1], -n[0])
    U = lambda x, z: (x * right[0] + z * right[1] - x_min) * scale + 34
    Y = lambda y: H - ground - y * scale
    d.rectangle((0, Y(0), W, H), fill=(150, 150, 142))
    for g in range(0, 200, 10):
        if Y(g) > 4: d.line((0, Y(g), W, Y(g)), fill=(190, 202, 212)); d.text((2, Y(g) - 13), str(g), fill=(110, 124, 138), font=SMALL)
    jobs = []
    for m in s.masses:
        for f in m['faces']:
            c = f['n'][0] * n[0] + f['n'][1] * n[1]
            if c > 0.03: jobs.append((max(f['a'][0] * n[0] + f['a'][1] * n[1], f['b'][0] * n[0] + f['b'][1] * n[1]) * 0.5 + 0.5 * min(f['a'][0] * n[0] + f['a'][1] * n[1], f['b'][0] * n[0] + f['b'][1] * n[1]), 0, f, m))
        for pts, col in roof_faces(m):
            jobs.append((sum(p[0] * n[0] + p[1] * n[1] for p in pts) / len(pts), 1, pts, col))
        for o in m['oriels']:
            f = o['face']; c = f['n'][0] * n[0] + f['n'][1] * n[1]
            if c > 0.3: jobs.append((f['a'][0] * n[0] + f['a'][1] * n[1] + 1, 2, o, m))
    for t in s.things:
        r = t['raw']
        if t['face']:
            f = t['face']; c = f['n'][0] * n[0] + f['n'][1] * n[1]
            if c > 0.03 or (r.get('form') == 'blade' and c > -0.5): jobs.append((max(f['a'][0] * n[0] + f['a'][1] * n[1], f['b'][0] * n[0] + f['b'][1] * n[1]) + 0.5, 3, t, c))
        else:
            if 'rect' in r: x, z = (r['rect'][0] + r['rect'][2]) / 2, (r['rect'][1] + r['rect'][3]) / 2
            elif 'from' in r: x, z = (r['from'][0] + r['to'][0]) / 2, (r['from'][1] + r['to'][1]) / 2
            else: x, z = r['x'], r['z']
            jobs.append((x * n[0] + z * n[1], 3, t, 1.0))
    jobs.sort(key=lambda j: j[0])
    for _, kind, a, b in jobs:
        if kind == 0: wall(d, a, b, U, Y, scale, LIT[side] * (0.72 + 0.28 * (a['n'][0] * n[0] + a['n'][1] * n[1])))
        elif kind == 1: d.polygon([(U(p[0], p[1]), Y(p[2])) for p in a], fill=rgb(b, LIT[side]), outline=rgb(b, 0.6))
        elif kind == 2:
            f = a['face']; p = lambda q: (f['a'][0] + f['t'][0] * q, f['a'][1] + f['t'][1] * q); u0, u1 = sorted((U(*p(a['s'] - a['w'] / 2)), U(*p(a['s'] + a['w'] / 2))))
            d.rectangle((u0, Y(a['y1']), u1, Y(a['y0'])), fill=rgb(a['wall'], 1.08), outline=rgb(a['wall'], 0.6))
            hs = [bb['h'] for bb in f['bands'] if bb['y0'] <= (a['y0'] + a['y1']) / 2 < bb['y1']]; fh = hs[0] if hs else 3.4; y = a['y0']
            while y + fh <= a['y1'] + 0.2:
                for q in (-0.38, 0, 0.38): w = 0.16 * a['w'] * scale; c = (u0 + u1) / 2 + q * a['w'] * scale; d.rectangle((c - w, Y(y + 0.8 * fh), c + w, Y(y + 0.28 * fh)), fill=(44, 50, 56))
                y += fh
        else: thing(d, a, b, U, Y, scale, right)
    return im


def wall(d, f, m, U, Y, scale, k):
    P = lambda q: U(f['a'][0] + f['t'][0] * q, f['a'][1] + f['t'][1] * q)
    def R(s0, s1, y0, y1, c, out=None):
        a, b = sorted((P(s0), P(s1)))
        if b - a >= 0.3: d.rectangle((a, Y(y1), b, Y(y0)), fill=c, outline=out)
    L = f['L']; y1 = m['y1']
    if m['ring'] and f['a'] is not None and abs(f['n'][0] * (f['a'][0] - m['ring']['at'][0]) + f['n'][1] * (f['a'][1] - m['ring']['at'][1])) < m['ring']['r1'] * 0.9: y1 = min(y1, m['ring']['y1in'])
    R(0, L, m['y0'], y1, rgb(m['wall'], k), rgb(m['wall'], 0.55 * k))
    for b in f['bands']:
        y0 = b['y0']; R(0, L, y0, b['y1'], rgb(b['wall'], k))
        if b['kind'] == 'blank': pass
        elif b['kind'] == 'shops':
            for i, (s0, s1, nw) in enumerate(b['bays']):
                if nw == 0: continue
                door = i in b['door']; c = (24, 26, 30) if door else (58, 66, 74)
                for j in range(b['n']): R(s0 + 0.3, s1 - 0.3, y0 + j * b['h'] + (0 if door else b['sill']), y0 + j * b['h'] + b['head'], c)
        else:
            for c, w, lights, g, chi in b['cols']:
                if b['span']: R(c - w / 2, c + w / 2, y0, b['y1'], rgb(b['span'], k * 0.97))
                for j in range(b['n']):
                    a0, a1 = y0 + j * b['h'] + b['sill'], y0 + j * b['h'] + b['head']; dark = (40, 46, 52) if b['kind'] != 'garage' else (70, 62, 54)
                    R(c - w / 2, c + w / 2, a0, a1, dark)
                    arch = b['arch'] and (not b['top_arch'] or j == b['n'] - 1)
                    if arch and w * scale > 3:                        # the wall over the arch's haunches
                        rise = min(w / 2, a1 - a0) if b['arch'] in (1, 3) else w * 0.18; N = 8; top = []
                        for q in range(N + 1):
                            x = -1 + 2 * q / N; h = math.sqrt(max(0, 1 - x * x)) if b['arch'] != 3 else 1 - abs(x) ** 1.4; top.append((P(c + x * w / 2), Y(a1 - rise + rise * h)))
                        d.polygon(top + [(P(c + w / 2), Y(a1) - 1), (P(c - w / 2), Y(a1) - 1)], fill=rgb(b['wall'], k))
                    if chi:
                        for q in (-0.25, 0.25): R(c + q * w - 0.07, c + q * w + 0.07, a0, a1, rgb(b['wall'], k * 0.8))
                    elif lights > 1:
                        ww = (w - (lights - 1) * g) / lights
                        for q in range(1, lights): x = c - w / 2 + q * (ww + g) - g / 2; R(x - max(g, 0.08) / 2, x + max(g, 0.08) / 2, a0, a1, rgb(b['wall'], k * 0.92))
        if b['piers'] or b['kind'] == 'columns':
            p = b['piers'] or {'w': b['d'] or 0.8, 'col': b['wall']}; edges = sorted({round(s, 3) for bay in b['bays'] for s in bay[:2]}); w = (p.get('w') or 0.7)
            for e in edges: R(max(0, e - w / 2), min(L, e + w / 2), y0, b['y1'], rgb(p['col'], k * 1.06), rgb(p['col'], 0.7 * k))
        if b['course']: R(-b['course']['out'], L + b['course']['out'], b['y1'] - b['course']['h'], b['y1'], rgb(b['course']['col'], k * 1.1), rgb(b['course']['col'], 0.6 * k))
    c = m['cornice']
    if c and (not c['faces'] or f['side'] in c['faces'] or f['key'] in c['faces']): R(-c['out'], L + c['out'], y1 - c['h'], y1, rgb(c['col'], k * 1.12), rgb(c['col'], 0.55 * k))
    R(0, L, m['y0'], y1, None, rgb(m['wall'], 0.5 * k))


def thing(d, t, c, U, Y, scale, right):
    r = t['raw']; k = t['k']; col = rgb(t['col']); f = t['face']
    if f: P = lambda q: U(f['a'][0] + f['t'][0] * q, f['a'][1] + f['t'][1] * q)
    def B(u0, u1, y0, y1, fill=col, out=None): a, b = sorted((u0, u1)); d.rectangle((a, Y(y1), max(b, a + 1), Y(y0)), fill=fill, outline=out)
    if k == 'tank':
        u = U(r['x'], r['z']); w = r['d'] / 2 * scale; y = r['y0'] + float(r.get('legs', 0) or 0)
        for q in (-0.8, 0, 0.8): d.line((u + q * w, Y(y), u + q * w, Y(r['y0'])), fill=(60, 60, 60), width=1)
        B(u - w, u + w, y, y + r['h'], col, rgb(t['col'], 0.6)); d.polygon([(u - w, Y(y + r['h'])), (u + w, Y(y + r['h'])), (u, Y(y + r['h'] * 1.25))], fill=rgb(t['col'], 0.7))
    elif k == 'stack':
        u = U(r['x'], r['z']); a, b = float(r.get('d0', 2)) / 2 * scale, float(r.get('d1', r.get('d0', 2))) / 2 * scale; d.polygon([(u - a, Y(r['y0'])), (u + a, Y(r['y0'])), (u + b, Y(r['y1'])), (u - b, Y(r['y1']))], fill=col, outline=rgb(t['col'], 0.6))
    elif k == 'sign':
        form = r.get('form', 'wall'); h = float(r.get('h', 1.0)); txt = str(r['text']); back = rgb(t['board']) if t['board'] else None
        if form == 'blade':
            u = P(float(r['s'])); w = max(3, float(r.get('out', 1.2)) * scale / 2); B(u - w, u + w, r['y0'], r['y1'], back or (60, 30, 30), col)
            fs = max(7, min(int((Y(r['y0']) - Y(r['y1'])) / max(1, len(txt)) * 0.9), 26)); ft = ImageFont.truetype(FONT.path, fs) if hasattr(FONT, 'path') else FONT
            for i, ch in enumerate(txt): d.text((u - fs * 0.32, Y(r['y1']) + i * (Y(r['y0']) - Y(r['y1'])) / max(1, len(txt))), ch, fill=col, font=ft)
        else:
            u = P(float(r['s'])) if f and 's' in r else U(r['x'], r['z']); y = float(r['y']); ft = ImageFont.truetype(FONT.path, max(6, int(h * scale * 1.25))) if hasattr(FONT, 'path') else FONT; tw = d.textlength(txt, font=ft)
            if back: d.rectangle((u - tw / 2 - 4, Y(y + h * 1.2), u + tw / 2 + 4, Y(y - h * 0.2)), fill=back)
            if form == 'roof': d.line((u - tw / 2, Y(y), u + tw / 2, Y(y)), fill=(70, 70, 70), width=2)
            d.text((u - tw / 2, Y(y + h) - h * scale * 0.2), txt, fill=col, font=ft)
    elif k == 'clock': u = P(float(r['s'])); a = float(r.get('d', 1.5)) / 2 * scale; d.ellipse((u - a, Y(r['y']) - a, u + a, Y(r['y']) + a), fill=(236, 232, 218), outline=col, width=2)
    elif k in ('marquee', 'canopy', 'panel', 'rail', 'pediment', 'columns'):
        y0 = float(r.get('y0', r.get('y', 0))); y1 = float(r['y1']) if 'y1' in r else y0 + float(r.get('h', {'marquee': 1.4, 'canopy': 0.3, 'rail': 1.0, 'pediment': 2.0}.get(k, 1)))
        if k == 'columns':
            n = int(r['n']); dm = float(r.get('d', 0.8)) * scale / 2
            for i in range(n): u = P(r['s0'] + (r['s1'] - r['s0']) * (i / (n - 1) if n > 1 else 0.5)); B(u - dm, u + dm, y0, y1, col, rgb(t['col'], 0.7))
        elif k == 'pediment': d.polygon([(P(r['s0']), Y(y0)), (P(r['s1']), Y(y0)), ((P(r['s0']) + P(r['s1'])) / 2, Y(y1))], fill=col, outline=rgb(t['col'], 0.6))
        else:
            B(P(r['s0']), P(r['s1']), y0, y1, col, rgb(t['col'], 0.6))
            if r.get('text'): d.text(((P(r['s0']) + P(r['s1'])) / 2 - 3 * len(str(r['text'])), Y(y1) + 1), str(r['text']), fill=(255, 240, 190), font=SMALL)
    elif k == 'arch':
        w, s = float(r['w']), float(r['s']); y0, y1 = float(r['y0']), float(r['y1']); rise = {'round': min(w / 2, y1 - y0), 'pointed': min(w * 0.7, y1 - y0)}.get(r.get('form', 'round'), 0); pts = [(P(s - w / 2), Y(y0))]
        for q in range(13): x = -1 + q / 6; h = (math.sqrt(max(0, 1 - x * x)) if r.get('form', 'round') == 'round' else 1 - abs(x) ** 1.4) if rise else 0; pts.append((P(s + x * w / 2), Y(y1 - rise + rise * h)))
        d.polygon(pts + [(P(s + w / 2), Y(y0))], fill=(46, 50, 56), outline=col)
    elif k == 'escape':
        w = float(r.get('w', 3)); y = float(r['y0']); st = float(r.get('step', 3.6)); a, b = P(r['s'] - w / 2), P(r['s'] + w / 2); up = True
        while y < r['y1']: d.line((a, Y(y), b, Y(y)), fill=(40, 40, 42), width=2); d.line((a, Y(y + 1), b, Y(y + 1)), fill=(70, 70, 72)); d.line((a if up else b, Y(y), b if up else a, Y(min(y + st, r['y1']))), fill=(60, 60, 62)); y += st; up = not up
    elif k in ('spire', 'dome', 'lantern'):
        u = U(r['x'], r['z']); a = float(r.get('d', 3)) / 2 * scale
        if k == 'spire': d.polygon([(u - a, Y(r['y0'])), (u + a, Y(r['y0'])), (u, Y(r['y1']))], fill=col, outline=rgb(t['col'], 0.6))
        elif k == 'dome': h = Y(r['y0']) - Y(r['y1']); d.pieslice((u - a, Y(r['y0']) - h, u + a, Y(r['y0']) + h), 180, 360, fill=col, outline=rgb(t['col'], 0.6))
        else: B(u - a, u + a, r['y0'], r['y1'], col, rgb(t['col'], 0.6))
    elif k in ('urn', 'finial', 'statue', 'cross', 'flagpole'):
        u = U(r['x'], r['z']); h = float(r.get('h', 2)); w = {'urn': 0.6, 'statue': 0.5}.get(k, 0.12) * scale; B(u - w, u + w, r['y'], r['y'] + h)
        if k == 'cross': B(u - 0.25 * h * scale, u + 0.25 * h * scale, r['y'] + 0.62 * h, r['y'] + 0.72 * h)
    elif k in ('box', 'platform_canopy'):
        x0, z0, x1, z1 = r['rect']; us = [U(x, z) for x in (x0, x1) for z in (z0, z1)]
        if k == 'box': B(min(us), max(us), r['y0'], r['y1'], col, rgb(t['col'], 0.6))
        else:
            B(min(us), max(us), r['y'], r['y'] + float(r.get('rise', 0.5)) + 0.2, col, rgb(t['col'], 0.6)); n = int(r.get('posts', 4))
            for i in range(n): u = min(us) + (max(us) - min(us)) * (i + 0.5) / n; d.line((u, Y(0), u, Y(r['y'])), fill=(70, 70, 66), width=2)
    elif k == 'bridge': B(U(*r['from']), U(*r['to']), r['y0'], r['y1'], col, rgb(t['col'], 0.6))


def plan(s, W, H):
    im = Image.new('RGB', (W, H), (244, 243, 238)); d = ImageDraw.Draw(im); x0, z0, x1, z1 = s.box(); sc = min((W - 110) / max(1, x1 - x0), (H - 110) / max(1, z1 - z0)); ox, oz = (W - (x1 - x0) * sc) / 2 - x0 * sc, (H - (z1 - z0) * sc) / 2 - z0 * sc
    Q = lambda p: (p[0] * sc + ox, p[1] * sc + oz)
    st = 10 if x1 - x0 < 160 else 50
    for g in range(-400, 401, st):
        if x0 - 20 < g < x1 + 20: d.line((*Q((g, z0 - 20)), *Q((g, z1 + 20))), fill=(226, 226, 220))
        if z0 - 20 < g < z1 + 20: d.line((*Q((x0 - 20, g)), *Q((x1 + 20, g))), fill=(226, 226, 220))
    for m in sorted(s.masses, key=lambda m: m['y1']):
        h = min(1, m['y1'] / max(1, s.top())); d.polygon([Q(p) for p in m['pts']], fill=tuple(int(235 - 110 * h + v * 20) for v in (1, 0.8, 0.5)), outline=INK)
    for m in s.masses:
        cx = sum(p[0] for p in m['pts']) / len(m['pts']); cz = sum(p[1] for p in m['pts']) / len(m['pts']); d.text((Q((cx, cz))[0] - 20, Q((cx, cz))[1] - 8), '%s %.4g-%.4g' % (m['id'], m['y0'], m['y1']), fill=(150, 20, 20), font=SMALL)
        for f in m['faces']:
            if f['L'] * sc < 26: continue
            p = ((f['a'][0] + f['b'][0]) / 2 + f['n'][0] * 9 / sc, (f['a'][1] + f['b'][1]) / 2 + f['n'][1] * 9 / sc); d.text((Q(p)[0] - 16, Q(p)[1] - 7), '%s %.1f' % (f['key'], f['L']), fill=(20, 60, 130), font=SMALL)
    for t in s.things:
        if 'x' in t['raw']: q = Q((t['raw']['x'], t['raw']['z'])); d.ellipse((q[0] - 4, q[1] - 4, q[0] + 4, q[1] + 4), outline=(180, 80, 20), width=2); d.text((q[0] + 5, q[1] - 6), t['k'], fill=(180, 80, 20), font=SMALL)
    a = math.radians(s.turn); n = (math.sin(-a), -math.cos(a)); c = (W - 40, 50); d.line((c[0], c[1], c[0] + n[0] * 30, c[1] + n[1] * 30), fill=(180, 30, 30), width=3); d.text((c[0] + n[0] * 38 - 5, c[1] + n[1] * 38 - 8), 'N', fill=(180, 30, 30), font=FONT)
    d.text((8, H - 20), 'plan: grid %d m, north as the arrow; each wall: its key and length' % st, fill=INK, font=SMALL)
    return im


def sheet(s, out):
    x0, z0, x1, z1 = s.box(); H = max(8.0, s.top() * 1.06); wid = {'N': (-x1, x1 - x0), 'S': (x0, x1 - x0), 'E': (-z1, z1 - z0), 'W': (z0, z1 - z0)}
    CW, CH = 1150, 900; sc = min((CW - 70) / max(v[1] for v in wid.values()), (CH - 60) / H, 28)
    tiles = [('from the ' + n, elevation(s, k, sc, CW, int(min(CH, H * sc + 60)), wid[k][0] - (((CW - 70) / sc) - wid[k][1]) / 2)) for k, n in (('E', 'EAST'), ('S', 'SOUTH'), ('W', 'WEST'), ('N', 'NORTH'))]
    h = tiles[0][1].size[1]; pw = 900
    head = 30 + 17 * min(14, len(s.faults) + len(s.notes) + 1)
    im = Image.new('RGB', (2 * CW + 10 + pw, head + 2 * h + 10), (255, 255, 255)); d = ImageDraw.Draw(im)
    d.text((10, 6), '%s (%s)   %s m high, %d storeys   %d masses, %d windows counted   turned %.2f' % (s.d.get('name'), s.d.get('class'), s.d.get('height_m'), int(s.d.get('storeys') or 0), len(s.masses), s.windows(), s.turn), fill=INK, font=FONT)
    for i, e in enumerate(s.faults + s.notes):
        if i < 14: d.text((10, 28 + 17 * i), ('FAULT ' if i < len(s.faults) else 'note  ') + e, fill=(190, 20, 20) if i < len(s.faults) else (90, 90, 90), font=SMALL)
    for i, (n, t) in enumerate(tiles): x, y = (i % 2) * (CW + 10), head + (i // 2) * (h + 10); im.paste(t, (x, y)); d.text((x + 40, y + 6), n, fill=INK, font=FONT)
    im.paste(plan(s, pw - 10, min(2 * h + 10, 900)), (2 * CW + 20, head)); im.save(out, optimize=True); return im.size


if __name__ == '__main__':
    a = sys.argv[1:]; od = None
    if '--out' in a: i = a.index('--out'); od = a[i + 1]; a = a[:i] + a[i + 2:]
    if not a: print(__doc__); sys.exit(2)
    bad = 0
    for p in a:
        try: s = K.load(p)
        except Exception as e: print('%s: cannot be read: %s' % (p, e)); bad = 1; continue
        for e in s.faults: print('   FAULT ' + e)
        for e in s.notes: print('   note  ' + e)
        bad |= bool(s.faults)
        if not s.masses: print(s.slug, 'nothing to draw'); continue
        o = os.path.join(od or os.path.dirname(os.path.abspath(p)), s.slug + '.png'); print('%s: %d masses, %d windows counted, top %.1f m -> %s %s' % (s.slug, len(s.masses), s.windows(), s.top(), o, sheet(s, o)))
    sys.exit(bad)
