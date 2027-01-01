#!/usr/bin/env python3
"""The ground is held once. Every line's wide ground is a net of corners 25 m apart, and all the nets fall on the same corners; where two lines run near each other both would have them. What the main line's file
(src/gen/route_howard_dempster.cpp) holds is taken out of the other lines' (route_evanston.cpp, route_ravenswood.cpp) here: in each row it has the one end of theirs, the other, or all of it. Whichever line is in use, the
height at a corner is the main line's where it has it, else that of the line that does (src/route.h, grid_at; src/line.cpp, join_grid), else the bare land's (src/shore_land.h), whose table leaves out what a line holds
(tools/shore_land.py).

usage: python3 tools/one_ground.py          (after tools/build_line.py, which calls it; does nothing where nothing is held twice)
       python3 tools/one_ground.py check    says what is held twice, and ends with 1 if anything is"""
import os, re, sys
import numpy as np
GEN = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src/gen/')
MAIN, OTHERS = 'route_howard_dempster.cpp', ('route_evanston.cpp', 'route_ravenswood.cpp')


class Ground:
    """a line's corners, as its file has them: row j holds n[j] from column a[j] on; held, counted by the main line's columns and rows when `by` is that one"""
    def __init__(s, name, by=None):
        s.name = name; s.text = open(GEN + name).read(); ints = lambda n: np.array([int(k) for k in re.findall(r'-?\d+', s.part(n).group(2))])
        s.g, s.a, s.n = ints('grid'), ints('grow0'), ints('grown'); s.off = np.r_[0, np.cumsum(s.n)]
        r = re.search(r'\n  (-?[\d.]+), (-?[\d.]+), ([\d.]+), (\d+), (\d+), ([\d.]+), grid', s.text); s.x0, s.z0, s.step, _, _, s.base = [float(q) for q in r.groups()]
        s.di, s.dj = (int(round((s.x0 - by.x0) / s.step)), int(round((s.z0 - by.z0) / s.step))) if by else (0, 0)
        if by: assert abs(by.x0 + s.di * s.step - s.x0) < 1e-6 and abs(by.z0 + s.dj * s.step - s.z0) < 1e-6 and s.step == by.step, name + ': its net does not fall on the main line\'s corners'
    def part(s, n): return re.search(r'(static const (?:short|int) ' + n + r'\[\]\s*=\s*\{)(.*?)(\};)', s.text, re.S)
    def run(s, J):          # the columns it holds in the main line's row J
        j = J - s.dj; return (s.a[j] + s.di, s.a[j] + s.di + s.n[j]) if 0 <= j < len(s.n) else (0, 0)
    def whole(s, i0, i1, j0, j1):          # its heights on the main line's net from column i0 to i1 and row j0 to j1, nan where it has none
        out = np.full((j1 - j0 + 1, i1 - i0 + 1), np.nan, np.float32)
        for J in range(max(j0, s.dj), min(j1 + 1, s.dj + len(s.n))):
            lo, hi = s.run(J); a, b = max(lo, i0), min(hi, i1 + 1)
            if b > a: k = s.off[J - s.dj] + a - lo; out[J - j0, a - i0:b - i0] = s.g[k:k + b - a] * 0.1 + s.base
        return out


def main(check):
    M = Ground(MAIN); twice = 0
    for name in OTHERS:
        E = Ground(name, M); rows, a, n = [], E.a.copy(), E.n.copy(); gone = 0
        for j in range(len(E.n)):
            (lo, hi), (ml, mh) = E.run(j + E.dj), M.run(j + E.dj); h = E.g[E.off[j]:E.off[j + 1]]; c0, c1 = max(lo, ml), min(hi, mh)
            if c1 > c0:
                assert c0 == lo or c1 == hi, '%s: the main line holds the middle of row %d' % (name, j); gone += c1 - c0
                h, lo = (h[c1 - lo:], c1) if c0 == lo else (h[:c0 - lo], lo)
            a[j], n[j] = (lo - E.di, len(h)) if len(h) else (0, 0); rows.append(h)
        twice += gone; print('%s: %d corners, %d of them the main line has too%s' % (name, len(E.g), gone, '' if check or not gone else ': taken out'))
        if check or not gone: continue
        put = {'grid': '\n' + ''.join('  ' + ','.join(map(str, h)) + ',\n' for h in rows if len(h)), 'growoff': ','.join(map(str, np.r_[0, np.cumsum(n)])), 'grow0': ','.join(map(str, a)), 'grown': ','.join(map(str, n))}
        for k, t in put.items(): m = E.part(k); E.text = E.text[:m.start(2)] + t + E.text[m.end(2):]
        open(GEN + name, 'w').write(E.text)
    return 1 if check and twice else 0


if __name__ == '__main__': sys.exit(main(sys.argv[1:] == ['check']))
