#!/usr/bin/env python3
"""The building kit's files (data/kit/<slug>.json): a building measured and counted, not drawn. This module reads one, says what is
wrong with it, and works it out in full: every wall with its bands of storeys, every bay and every window in its place along the
wall. Two tools use it: tools/build_kit.py, which writes src/gen/kit.cpp for the engine's kit (src/kit.cpp), and tools/kit_elev.py,
which draws a file's plan and elevations flat, to be laid beside a photograph. The format is described in docs/KIT.md."""
import json, math

# colours a file may use without naming them itself (red, green, blue 0..1, as sooty as 1950)
PALETTE = {
    'brick': (0.50, 0.29, 0.22), 'red_brick': (0.50, 0.26, 0.20), 'brown_brick': (0.40, 0.29, 0.22), 'buff_brick': (0.66, 0.56, 0.41), 'cream_brick': (0.72, 0.65, 0.47),
    'common': (0.50, 0.37, 0.29), 'dark_brick': (0.32, 0.22, 0.18), 'terra': (0.78, 0.75, 0.67), 'white_terra': (0.86, 0.84, 0.78), 'limestone': (0.64, 0.61, 0.54), 'stone': (0.62, 0.59, 0.52),
    'sandstone': (0.55, 0.42, 0.32), 'granite': (0.46, 0.45, 0.43), 'black_granite': (0.12, 0.12, 0.13), 'marble': (0.78, 0.76, 0.72), 'concrete': (0.58, 0.57, 0.53), 'stucco': (0.76, 0.72, 0.62),
    'wood': (0.52, 0.45, 0.36), 'white_wood': (0.86, 0.85, 0.80), 'iron': (0.20, 0.20, 0.21), 'steel': (0.42, 0.45, 0.45), 'copper': (0.33, 0.50, 0.43), 'bronze': (0.29, 0.23, 0.15),
    'slate': (0.27, 0.29, 0.32), 'tar': (0.22, 0.22, 0.22), 'shingle': (0.30, 0.28, 0.26), 'tile': (0.55, 0.29, 0.20), 'green_tile': (0.25, 0.40, 0.31), 'gold': (0.72, 0.58, 0.26),
    'red': (0.62, 0.12, 0.10), 'green': (0.14, 0.32, 0.20), 'blue': (0.14, 0.22, 0.42), 'white': (0.90, 0.89, 0.85), 'black': (0.09, 0.09, 0.10), 'cream': (0.86, 0.80, 0.64), 'yellow': (0.84, 0.66, 0.20),
    'glass': (0.13, 0.15, 0.17), 'grey': (0.50, 0.50, 0.49)}
GLASS = ['office', 'hotel', 'flat', 'loft', 'shop', 'store', 'hall', 'church', 'dark']
BANDS = ['windows', 'shops', 'blank', 'louvre', 'garage', 'open', 'columns']
ARCHES = ['flat', 'round', 'segment', 'pointed']
ROOFS = ['flat', 'gable', 'hip', 'mansard', 'pyramid', 'cone', 'dome', 'barrel', 'saw', 'monitor', 'shed', 'none']
THINGS = ['tank', 'stack', 'sign', 'clock', 'marquee', 'canopy', 'arch', 'panel', 'columns', 'pediment', 'rail', 'escape', 'spire', 'dome', 'lantern', 'urn', 'finial', 'statue', 'cross',
          'flagpole', 'box', 'bridge', 'platform_canopy']
SIDES = {'N': (0, -1), 'E': (1, 0), 'S': (0, 1), 'W': (-1, 0)}
RM, RN = 6335439.0, 6378137.0


class Fault(Exception): pass


def norm3(c):
    c = [float(v) for v in c[:3]]
    if max(c) > 1.5: c = [v / 255.0 for v in c]                      # (someone wrote 0..255)
    return tuple(max(0.0, min(1.0, v)) for v in c)


class Spec:
    """one building worked out. faults: what makes it unusable; notes: what looks odd."""
    def __init__(self, d, where=''):
        self.d, self.where, self.faults, self.notes = d, where, [], []
        self.slug = d.get('slug') or 'unnamed'
        self.colours = dict(PALETTE)
        for k, v in (d.get('colours') or {}).items():
            try: self.colours[k] = norm3(v)
            except Exception: self.faults.append('colour %r is not [red, green, blue]' % k)
        for k in ('name', 'lat', 'lon', 'class'):
            if d.get(k) in (None, ''): self.faults.append('no %r' % k)
        self.lat, self.lon, self.turn = float(d.get('lat') or 0), float(d.get('lon') or 0), float(d.get('turn') or 0)
        self.masses = []; self.by_id = {}
        for i, m in enumerate(d.get('masses') or []):
            try: q = self.mass(m, i)
            except Fault as e: self.faults.append('mass %s: %s' % (m.get('id', i), e)); continue
            except Exception as e: self.faults.append('mass %s: %s: %s' % (m.get('id', i), type(e).__name__, e)); continue
            self.masses.append(q); self.by_id[q['id']] = q
        if not self.masses and not self.faults: self.faults.append('no masses')
        self.things = []
        for i, t in enumerate(d.get('things') or []):
            try: self.things.append(self.thing(t))
            except Fault as e: self.faults.append('thing %d (%s): %s' % (i, t.get('k'), e))
            except Exception as e: self.faults.append('thing %d (%s): %s: %s' % (i, t.get('k'), type(e).__name__, e))
        self.checks()

    # ---- the frame ----
    def local(self, lat, lon):
        """latitude and longitude to the plan's own metres"""
        w = math.radians(self.lat); s = math.sin(w); q = 1 - 0.00669437999 * s * s
        rn, rm = RN / math.sqrt(q), RM / q ** 1.5
        de, ds = math.radians(lon - self.lon) * rn * math.cos(w), -math.radians(lat - self.lat) * rm
        t = math.radians(self.turn); return de * math.cos(t) - ds * math.sin(t), de * math.sin(t) + ds * math.cos(t)

    def world(self, x, z):
        """the plan's metres to metres true east and south of its origin"""
        t = math.radians(self.turn); return x * math.cos(t) + z * math.sin(t), -x * math.sin(t) + z * math.cos(t)

    def colour(self, c, default=None):
        if c is None: c = default
        if c is None: return None
        if isinstance(c, str):
            if c not in self.colours: raise Fault('no colour called %r' % c)
            return self.colours[c]
        return norm3(c)

    # ---- masses ----
    def mass(self, m, i):
        q = {'id': str(m.get('id', 'm%d' % i)), 'y0': float(m.get('y0', 0)), 'raw': m}
        q['y1'] = float(m['y1'])
        if q['y1'] <= q['y0']: raise Fault('its head %.1f is not over its foot %.1f' % (q['y1'], q['y0']))
        q['ring'] = None
        if 'ring' in m:
            r = m['ring']; n = int(r.get('n', 24)); a0, a1 = float(r['from']), float(r['to']); cx, cz = r['at']
            at = lambda rad, a: (cx + rad * math.sin(math.radians(a)), cz - rad * math.cos(math.radians(a)))
            ang = [a0 + (a1 - a0) * k / n for k in range(n + 1)]
            pts = [at(float(r['r1']), a) for a in ang] + [at(float(r['r0']), a) for a in reversed(ang)]
            q['ring'] = {'n': n, 'r0': float(r['r0']), 'r1': float(r['r1']), 'at': (float(cx), float(cz)), 'a0': a0, 'a1': a1, 'y1in': float(m.get('y1in', q['y1']))}
        elif 'rect' in m:
            x0, z0, x1, z1 = [float(v) for v in m['rect']]
            if x1 <= x0 or z1 <= z0: raise Fault('rect must be [west, north, east, south]')
            pts = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        elif 'll' in m: pts = [self.local(float(a), float(b)) for a, b in m['ll']]
        elif 'poly' in m: pts = [(float(a), float(b)) for a, b in m['poly']]
        else: raise Fault('neither rect, poly nor ll')
        if len(pts) > 3 and math.dist(pts[0], pts[-1]) < 0.05: pts = pts[:-1]
        area = sum(pts[k][0] * pts[(k + 1) % len(pts)][1] - pts[(k + 1) % len(pts)][0] * pts[k][1] for k in range(len(pts))) / 2
        if abs(area) < 1: raise Fault('its outline has no area')
        ccw = area > 0                                                # (x east, z south: a positive area runs clockwise as seen on the map)
        q['pts'], q['area'], q['rect'] = pts, abs(area), 'rect' in m
        q['wall'] = self.colour(m.get('wall'), 'brick')
        q['faces'] = []
        want = m.get('faces') or {}
        used = set()
        for k in range(len(pts)):
            a, b = pts[k], pts[(k + 1) % len(pts)]; L = math.dist(a, b)
            if L < 0.02: continue
            nx, nz = (b[1] - a[1]) / L, -(b[0] - a[0]) / L             # outward for a clockwise outline
            if not ccw: nx, nz = -nx, -nz
            tx, tz = nz, -nx                                          # left to right for someone in the street
            if (b[0] - a[0]) * tx + (b[1] - a[1]) * tz < 0: a, b = b, a
            side = max(SIDES, key=lambda s: SIDES[s][0] * nx + SIDES[s][1] * nz)
            if q['rect']: key = side
            else: key = str(k)
            bands = None
            for name in (key, side, '*'):
                if name in want: bands = want[name]; used.add(name); break
            hops = 0
            while isinstance(bands, str) and bands.startswith('=') and hops < 6:
                nm = bands[1:]; used.add(nm); hops += 1
                if '.' in nm and nm.split('.')[0] in self.by_id: bands = (self.by_id[nm.split('.')[0]]['raw'].get('faces') or {}).get(nm.split('.', 1)[1])
                else: bands = want.get(nm)
            if isinstance(bands, str): raise Fault('face %s: %r is not a list of bands or "=X"' % (key, bands))
            if isinstance(bands, dict): bands = [bands]
            f = {'key': key, 'side': side, 'a': a, 'b': b, 'L': L, 'n': (nx, nz), 't': (tx, tz), 'k': k, 'mass': q}
            f['bands'] = self.bands(bands or [], f, q)
            q['faces'].append(f)
        for name in want:
            if name not in used and name != '*': self.notes.append('mass %s: no face is called %r' % (q['id'], name))
        r = m.get('roof') or {'kind': 'flat'}
        if isinstance(r, str): r = {'kind': r}
        kind = r.get('kind', 'flat')
        if kind not in ROOFS: raise Fault('no roof called %r' % kind)
        q['roof'] = {'kind': kind, 'top': float(r.get('top', q['y1'])), 'deck': float(r.get('deck', q['y1'] - (1.0 if q['y1'] - q['y0'] > 4 else 0.3))), 'ridge': r.get('ridge'), 'over': float(r.get('over', 0.4 if kind in ('gable', 'hip', 'pyramid', 'shed') else 0)),
                     'col': self.colour(r.get('col'), 'tar' if kind == 'flat' else 'slate'), 'teeth': int(r.get('teeth', 8)), 'glass': r.get('glass', 'N'), 'w': float(r.get('w', 0) or 0), 'rise': float(r.get('rise', 0) or 0),
                     'low': r.get('low'), 'dormers': r.get('dormers') or [], 'sides': int(r.get('sides', 0) or 0)}
        if kind in ('gable', 'hip', 'mansard', 'barrel', 'saw', 'monitor', 'shed') and len(pts) != 4 and not q['ring']: self.notes.append('mass %s: a %s roof over an outline of %d corners is drawn over its bounding rectangle' % (q['id'], kind, len(pts)))
        if kind not in ('flat', 'none', 'monitor') and q['roof']['top'] <= q['y1']: self.notes.append('mass %s: its %s roof has no height ("top" is not over y1)' % (q['id'], kind))
        c = m.get('cornice'); q['cornice'] = None
        if c: q['cornice'] = {'h': float(c.get('h', 0.8)), 'out': float(c.get('out', 0.5)), 'col': self.colour(c.get('col'), m.get('wall', 'brick')), 'faces': c.get('faces')}
        q['oriels'] = []
        for o in m.get('oriels') or []:
            hit = [f for f in q['faces'] if str(o['face']) in (f['key'], f['side'])]
            if not hit: raise Fault('an oriel on a face %r that is not there' % o['face'])
            f = max(hit, key=lambda f: f['L'])
            for s in o['at'] if isinstance(o['at'], list) else [o['at']]:
                if not 0 <= float(s) <= f['L']: self.notes.append('mass %s: an oriel at %.1f m on a wall of %.1f m' % (q['id'], s, f['L']))
                q['oriels'].append({'face': f, 's': float(s), 'w': float(o['w']), 'out': float(o.get('out', 1.0)), 'y0': float(o['y0']), 'y1': float(o['y1']), 'form': o.get('form', 'canted'), 'wall': self.colour(o.get('wall'), m.get('wall', 'brick')),
                                    'span': self.colour(o.get('span'), None)})
        return q

    # ---- a face's bands ----
    def bands(self, bands, f, q):
        out = []; y = q['y0']
        for j, b in enumerate(bands):
            r = {'kind': b.get('kind', 'windows'), 'n': int(b.get('n', 1)), 'h': float(b.get('h', 3.8))}
            if r['kind'] not in BANDS: raise Fault('face %s: no kind of band called %r' % (f['key'], r['kind']))
            if r['n'] < 1 or r['h'] <= 0.2: raise Fault('face %s band %d: %s storeys of %s m' % (f['key'], j, b.get('n'), b.get('h')))
            if 'from' in b: y = float(b['from'])
            r['y0'] = y; y += r['n'] * r['h']; r['y1'] = y
            if y > q['y1'] + 0.35: self.notes.append('mass %s face %s: its bands reach %.1f m, its wall only %.1f' % (q['id'], f['key'], y, q['y1']))
            shop = r['kind'] == 'shops'
            r['sill'] = float(b.get('sill', 0.5 if shop else 0.9 if r['h'] > 2.6 else 0.3 * r['h'])); r['head'] = float(b.get('head', r['h'] - (0.9 if shop else 0.7) if r['h'] > 2.6 else 0.85 * r['h']))
            if not 0 <= r['sill'] < r['head'] <= r['h'] + 1e-6:
                self.notes.append('mass %s face %s band %d: the glass from %.2f to %.2f m in a storey of %.2f' % (q['id'], f['key'], j, r['sill'], r['head'], r['h'])); r['head'] = min(r['head'], r['h']); r['sill'] = min(r['sill'], r['head'] - 0.3)
            a = b.get('arch', 'flat')
            if a not in ARCHES: raise Fault('face %s: no arch called %r' % (f['key'], a))
            r['arch'], r['top_arch'] = ARCHES.index(a), bool(b.get('top_arch', False))
            r['rec'], r['out'] = float(b.get('rec', 0.25)), float(b.get('out', 0) or 0)
            r['wall'] = self.colour(b.get('wall'), None) or q['wall']
            r['span'] = self.colour(b.get('span'), None)
            g = b.get('glass', 'shop' if shop else 'office')
            if g not in GLASS: raise Fault('face %s: no glass called %r' % (f['key'], g))
            r['glass'] = GLASS.index(g)
            p = b.get('piers'); r['piers'] = None
            if p and not isinstance(p, dict): p = {}
            if p is not None and p is not False and 'piers' in b: r['piers'] = {'out': float(p.get('out', 0.25)), 'w': float(p.get('w', 0) or 0), 'col': self.colour(p.get('col'), None) or r['wall'], 'round': p.get('shape') == 'round'}
            c = b.get('course'); r['course'] = None
            if c: r['course'] = {'h': float(c.get('h', 0.5)), 'out': float(c.get('out', 0.3)), 'col': self.colour(c.get('col'), None) or r['wall']}
            r['door'] = [int(v) for v in ([b['door']] if isinstance(b.get('door'), int) else b.get('door') or [])]
            r['order'] = b.get('order', 'plain'); r['back'] = float(b.get('back', 2.0) or 0); r['d'] = float(b.get('d', 0) or 0)
            r['bays'], r['cols'] = self.row(b, f, q, r, j)
            out.append(r)
        return out

    def row(self, b, f, q, r, j):
        """the bays along a wall [(from, to, windows)] and its strips of windows [(middle, width, lights, mullion, chicago)]"""
        row = b.get('row'); L = f['L']; name = 'mass %s face %s band %d' % (q['id'], f['key'], j)
        if row is None:
            if r['kind'] in ('blank',): return [], []
            row = [{'bays': max(1, int(round(L / (5.0 if r['kind'] in ('shops', 'garage') else 4.2)))), 'win': 1 if r['kind'] != 'windows' else 2}] if r['kind'] != 'windows' or 'win' not in b else [{'bays': max(1, int(round(L / 3.0))), 'win': b['win']}]
            if r['kind'] == 'windows': self.notes.append(name + ': no row given, bays put in by rule')
        if isinstance(row, dict): row = [row]
        fixed = 0.0; free = 0
        for it in row:
            if 'wall' in it and 'bays' not in it: fixed += float(it['wall'])
            else:
                n = int(it.get('bays', 1))
                if 'bay' in it: fixed += n * float(it['bay'])
                else: free += n
        left = L - fixed
        if free and left / free < 0.4: raise Fault('%s: %.1f m of wall and blank leave %.1f m for %d bays' % (name, fixed, left, free))
        if left < -0.6: self.notes.append('%s: its row is %.1f m long, the wall %.1f' % (name, fixed, L))
        s = 0.0; k = L / fixed if not free and fixed > 0.1 and abs(left) < 0.12 * L else 1.0      # (a row in metres that all but fits is stretched to fit)
        if not free and fixed > 0.1 and left > 0.12 * L: self.notes.append('%s: its row is %.1f m long, the wall %.1f: the rest is blank at the right' % (name, fixed, L))
        bays, cols = [], []
        for it in row:
            if 'wall' in it and 'bays' not in it: s += float(it['wall']) * k; continue
            n = int(it.get('bays', 1)); bw = float(it['bay']) * k if 'bay' in it else left / free
            win = it.get('win', b.get('win', 1)); chi = win == 'C'; nw = 1 if chi else int(win)
            pier = float(it.get('pier', b.get('pier', 0.6 if r['kind'] in ('shops', 'garage') else min(0.9, 0.35 * bw))))
            for _ in range(n):
                bays.append((s, s + bw, 1 if chi else nw))
                if nw > 0:
                    g = it.get('gap', b.get('gap')); w = it.get('w', b.get('w'))
                    if chi: cols.append((s + bw / 2, float(w) if w else bw - pier, 3, 0.12, 1))
                    elif w is None:
                        g = 0.2 if g is None else float(g); ww = (bw - pier - (nw - 1) * g) / nw
                        if ww < 0.25: raise Fault('%s: %d windows do not fit a bay of %.1f m' % (name, nw, bw))
                        if g <= 0.45: cols.append((s + bw / 2, bw - pier, nw, g, 0))
                        else: cols += [(s + pier / 2 + ww / 2 + i * (ww + g), ww, 1, 0, 0) for i in range(nw)]
                    else:
                        w = float(w)
                        if g is None:                                       # spread evenly over the bay
                            if nw * w > bw + 0.05: self.notes.append('%s: %d windows of %.2f m in a bay of %.2f' % (name, nw, w, bw)); w = 0.9 * bw / nw
                            cols += [(s + bw * (i + 0.5) / nw, w, 1, 0, 0) for i in range(nw)]
                        else:
                            g = float(g); tot = nw * w + (nw - 1) * g
                            if tot > bw + 0.05: self.notes.append('%s: %d windows of %.2f m and their mullions in a bay of %.2f' % (name, nw, w, bw)); w *= 0.95 * bw / tot; g *= 0.95 * bw / tot; tot = 0.95 * bw
                            if g <= 0.45 and nw > 1: cols.append((s + bw / 2, tot, nw, g, 0))
                            else: cols += [(s + bw / 2 - tot / 2 + w / 2 + i * (w + g), w, 1, 0, 0) for i in range(nw)]
                s += bw
        return bays, cols

    # ---- things ----
    def wall_of(self, on):
        if not isinstance(on, (list, tuple)) or len(on) != 2: raise Fault('"on" must be [mass id, face]')
        m = self.by_id.get(str(on[0]))
        if not m: raise Fault('no mass %r' % on[0])
        hit = [f for f in m['faces'] if str(on[1]) == f['key']] or [f for f in m['faces'] if str(on[1]) == f['side']]
        if not hit: raise Fault('mass %s has no face %r' % (on[0], on[1]))
        return max(hit, key=lambda f: f['L'])

    def thing(self, t):
        k = t.get('k')
        if k not in THINGS: raise Fault('no such thing')
        q = {'k': k, 'raw': t, 'face': None}
        if 'on' in t: q['face'] = self.wall_of(t['on'])
        elif k in ('clock', 'marquee', 'canopy', 'arch', 'panel', 'columns', 'pediment', 'rail', 'escape'): raise Fault('needs "on": [mass id, face]')
        col = {'tank': 'wood', 'stack': 'brick', 'sign': 'white', 'clock': 'bronze', 'marquee': 'bronze', 'canopy': 'iron', 'arch': 'stone', 'panel': 'terra', 'columns': 'stone', 'pediment': 'stone', 'rail': 'stone', 'escape': 'iron', 'spire': 'copper',
               'dome': 'copper', 'lantern': 'copper', 'urn': 'stone', 'finial': 'copper', 'statue': 'stone', 'cross': 'gold', 'flagpole': 'white', 'box': 'common', 'bridge': 'steel', 'platform_canopy': 'wood'}[k]
        q['col'] = self.colour(t.get('col'), col); q['board'] = self.colour(t.get('board'), None) if t.get('board') else None
        need = {'tank': ('x', 'z', 'y0', 'd', 'h'), 'stack': ('x', 'z', 'y0', 'y1'), 'marquee': ('s0', 's1', 'y'), 'canopy': ('s0', 's1', 'y'), 'arch': ('s', 'w', 'y0', 'y1'), 'panel': ('s0', 's1', 'y0', 'y1'), 'columns': ('s0', 's1', 'n', 'y0', 'y1'),
                'pediment': ('s0', 's1', 'y', 'h'), 'rail': ('s0', 's1', 'y'), 'escape': ('s', 'y0', 'y1'), 'spire': ('x', 'z', 'y0', 'y1'), 'dome': ('x', 'z', 'y0', 'y1'), 'lantern': ('x', 'z', 'y0', 'y1'), 'box': ('rect', 'y0', 'y1'),
                'bridge': ('from', 'to', 'y0', 'y1'), 'platform_canopy': ('rect', 'y'), 'clock': ('s', 'y'), 'urn': ('x', 'z', 'y'), 'finial': ('x', 'z', 'y'), 'statue': ('x', 'z', 'y'), 'cross': ('x', 'z', 'y'), 'flagpole': ('x', 'z', 'y')}.get(k, ())
        miss = [n for n in need if n not in t]
        if miss: raise Fault('needs %s' % ', '.join(miss))
        if k == 'sign':
            if not str(t.get('text', '')).strip(): raise Fault('a sign without text')
            form = t.get('form', 'wall')
            if form not in ('wall', 'roof', 'blade'): raise Fault('no sign form %r' % form)
            if form == 'wall' and ('s' not in t or 'y' not in t or not q['face']): raise Fault('a wall sign needs on, s and y')
            if form == 'roof' and 'on' not in t and not all(n in t for n in ('x', 'z', 'y', 'face')): raise Fault('a roof sign needs x, z, y and face')
            if form == 'blade' and (not q['face'] or 's' not in t or 'y0' not in t or 'y1' not in t): raise Fault('a blade sign needs on, s, y0 and y1')
        return q

    # ---- the whole ----
    def box(self):
        p = [c for m in self.masses for c in m['pts']]
        return min(c[0] for c in p), min(c[1] for c in p), max(c[0] for c in p), max(c[1] for c in p)

    def top(self):
        t = [max(m['y1'], m['roof']['top'] if m['roof']['kind'] not in ('flat', 'none') else m['y1']) for m in self.masses]
        for q in self.things:
            r = q['raw']; t.append(float(r.get('y1', 0) or 0)); t.append(float(r.get('y', 0) or 0) + float(r.get('h', 0) or 0))
            if q['k'] == 'tank': t.append(float(r['y0']) + float(r.get('legs', 0) or 0) + float(r['h']) * 1.25)
        return max(t) if t else 0

    def windows(self): return sum(len(b['cols']) * b['n'] * 1 for m in self.masses for f in m['faces'] for b in f['bands'] if b['kind'] == 'windows')

    def checks(self):
        if not self.masses: return
        x0, z0, x1, z1 = self.box()
        if max(abs(x0), abs(x1), abs(z0), abs(z1)) > 450: self.faults.append('its plan reaches %.0f m from its origin: is a corner wrong, or lat and lon?' % max(abs(x0), abs(x1), abs(z0), abs(z1)))
        H = float(self.d.get('height_m') or 0)
        if H and abs(self.top() - H) > 0.35 * H + 6: self.notes.append('height_m says %.1f, its masses and things reach %.1f' % (H, self.top()))
        if abs(self.turn) > 46: self.notes.append('turned by %.0f degrees: check the sign (plan east north of true east)' % self.turn)
        for m in self.masses:
            if m['y0'] > 0.6:                                            # does it stand on something?
                cx = sum(p[0] for p in m['pts']) / len(m['pts']); cz = sum(p[1] for p in m['pts']) / len(m['pts'])
                if not any(o is not m and o['y0'] < m['y0'] and max(o['y1'], o['roof']['top'] if o['roof']['kind'] != 'flat' else o['y1']) >= m['y0'] - 1.6 and overlap(o['pts'], m['pts']) for o in self.masses):
                    self.notes.append('mass %s starts at %.1f m and nothing under it reaches that high' % (m['id'], m['y0']))


def inside(p, pts):
    x, z = p; c = False; n = len(pts)
    for i in range(n):
        (ax, az), (bx, bz) = pts[i], pts[(i + 1) % n]
        if (az > z) != (bz > z) and x < (bx - ax) * (z - az) / (bz - az) + ax: c = not c
    return c


def overlap(a, b):
    cx = sum(p[0] for p in b) / len(b); cz = sum(p[1] for p in b) / len(b)
    pts = [(cx + (p[0] - cx) * 0.96, cz + (p[1] - cz) * 0.96) for p in b] + [(cx, cz)]
    if any(inside(p, a) for p in pts): return True
    cx = sum(p[0] for p in a) / len(a); cz = sum(p[1] for p in a) / len(a)
    return any(inside((cx + (p[0] - cx) * 0.96, cz + (p[1] - cz) * 0.96), b) for p in a)


def load(path):
    with open(path, encoding='utf-8') as f: return Spec(json.load(f), path)


if __name__ == '__main__':
    import sys
    bad = 0
    for p in sys.argv[1:]:
        try: s = load(p)
        except json.JSONDecodeError as e: print('%s: not JSON: %s' % (p, e)); bad += 1; continue
        print('%s: %d masses, %d windows counted, %d things, top %.1f m%s' % (s.slug, len(s.masses), s.windows(), len(s.things), s.top() if s.masses else 0, '' if not s.faults else ', FAULTS'))
        for e in s.faults: print('   FAULT ' + e)
        for e in s.notes: print('   note  ' + e)
        bad += bool(s.faults)
    sys.exit(1 if bad else 0)
