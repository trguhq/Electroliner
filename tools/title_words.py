#!/usr/bin/env python3
"""The game's title, "Electroliner Simulator 1950", as pictures for the page: all of it but the name itself, which is the word in
the cars' own script (tools/title_script.py, web/title_script.png) and is laid over these by the page.

  web/title.svg         the title screen's and the loading screen's: a panel in the Electroliner's green-blue, and on it, under the
                        room for the script, SIMULATOR spread to the script's width and 1950 between two lightning bolts, the
                        letters leaning as the script leans
  web/title_under.svg   the heading's where a train is chosen: SIMULATOR and 1950 between two thin rules, light and upright

The owner chose the first on 30 December 2026 (docs/DATA.md, "The title on the train's green-blue"). The letters are the outlines
of Jost, a geometric face in the manner of the 1920s to 40s, which its authors publish under the SIL Open Font License
(tools/fonts/Jost-wght.ttf, with its licence beside it). The page needs no font: this tool writes the outlines themselves, so the
title is sharp at every size and is there before anything else has loaded.

  python3 tools/title_words.py            writes the two and says their proportions, and where the page is to lay the script
  python3 tools/title_words.py --check    says whether the files in web/ are what this tool makes
"""
import os, sys
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.boundsPen import BoundsPen

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.path.join(ROOT, 'tools/fonts/Jost-wght.ttf')
OUT = os.path.join(ROOT, 'web/title.svg')
UNDER = os.path.join(ROOT, 'web/title_under.svg')

INK = '#e4e8ea'      # (the script's own)

# the title: units of a thousandth of the panel's width
PANEL, SIDE, TOP, FOOT, ROUND = '#1f7d62', 52.0, 46.0, 40.0, 23.0      # its colour (the cars' own), the margins round the words, its corners
SCRIPT = (1600, 189)      # the script's picture, in its own pixels: as wide as the panel less its two margins
LEAN = 0.30               # how far the letters lean for one up, as the script's do
KIND_1 = ('SIMULATOR', 500, 55.5, 14.0, 199.0)      # text, weight, size, how far within the script's two ends, its foot from the script's top
YEAR_1 = ('1950', 600, 59.0, 0.16, 283.0)           # text, weight, size, space added after each letter (of the size), its foot likewise
BOLT = ('#f05a2a', 18.0, 23.0, 7.0)                 # the bolts: the cars' salmon, half their height, off the year, off the script's ends

# the chooser's heading: in pixels of its natural size
WIDTH = 644.83
KIND = ('SIMULATOR', 300, 44.0)              # spread to that width
YEAR = ('1950', 300, 44.0, 0.30)
LEAD = 31.25         # from the first line's foot to the top of the second's capitals
RULE = 2.5           # the two rules: thickness, and how far they stand off the year
OFF = 26.0
RULE_INK = 0.75      # (the rules are a little fainter than the letters)


def n2(v):
    """A number as the picture writes it: two decimals, no needless zeros, never '-0'."""
    t = ('%.2f' % v).rstrip('0').rstrip('.')
    return '0' if t in ('-0', '') else t


class Face:
    """One weight of the type: outlines, widths and the pair kerning of its 'kern' feature."""
    def __init__(self, weight):
        self.f = instancer.instantiateVariableFont(TTFont(FONT), {'wght': weight})
        self.upm = self.f['head'].unitsPerEm
        self.cap = self.f['OS/2'].sCapHeight
        self.cmap, self.gs, self.hmtx = self.f.getBestCmap(), self.f.getGlyphSet(), self.f['hmtx']
        g = self.f['GPOS'].table
        want = {i for fr in g.FeatureList.FeatureRecord if fr.FeatureTag == 'kern' for i in fr.Feature.LookupListIndex}
        self.lookups = []
        for i in sorted(want):
            subs = [getattr(st, 'ExtSubTable', st) for st in g.LookupList.Lookup[i].SubTable]
            self.lookups.append([st for st in subs if st.LookupType == 2])

    def kern(self, a, b):
        k = 0
        for subs in self.lookups:
            for st in subs:
                cov = st.Coverage.glyphs
                if a not in cov: continue
                if st.Format == 1:
                    hit = [r for r in st.PairSet[cov.index(a)].PairValueRecord if r.SecondGlyph == b]
                    if not hit: continue
                    v = hit[0].Value1
                else:
                    v = st.Class1Record[st.ClassDef1.classDefs.get(a, 0)].Class2Record[st.ClassDef2.classDefs.get(b, 0)].Value1
                k += getattr(v, 'XAdvance', 0) or 0 if v is not None else 0
                break
        return k

    def line(self, text, size, track):
        """The glyphs of a line with where each starts (in units of the picture), and the line's width from the
        first letter's left edge to the last one's right edge."""
        k, names = size / self.upm, [self.cmap[ord(c)] for c in text]
        x, out = 0.0, []
        for i, n in enumerate(names):
            if i: x += self.kern(names[i - 1], n) * k + track
            out.append((n, x)); x += self.hmtx[n][0] * k
        bp = BoundsPen(self.gs); self.gs[names[0]].draw(bp); left = bp.bounds[0] * k
        bp = BoundsPen(self.gs); self.gs[names[-1]].draw(bp); right = out[-1][1] + bp.bounds[2] * k
        return out, left, right

    def path(self, placed, size, x0, base):
        k, pen = size / self.upm, SVGPathPen(self.gs, ntos=n2)
        for n, x in placed: self.gs[n].draw(TransformPen(pen, (k, 0, 0, -k, x0 + x, base)))
        return pen.getCommands()


def spread(face, text, size, width):
    """A line whose letters are spaced so that it is `width` wide."""
    _, l, r = face.line(text, size, 0.0)
    return face.line(text, size, (width - (r - l)) / (len(text) - 1))


def title():
    """The panel with all but the script."""
    w = 1000.0 - 2 * SIDE
    text, weight, size, within, base = KIND_1
    kind = Face(weight); p, l, _ = spread(kind, text, size, w - 2 * within)
    def leaning(d, foot): return '<path transform="matrix(1 0 %s 1 %s 0)" d="%s"/>' % (n2(-LEAN), n2(LEAN * foot), d)
    lines = leaning(kind.path(p, size, SIDE + within - l, TOP + base), TOP + base)
    text, weight, size, track, base = YEAR_1
    year = Face(weight); p, l, r = year.line(text, size, track * size); foot = TOP + base; half = (r - l) / 2
    lines += leaning(year.path(p, size, 500 - (l + r) / 2, foot), foot)
    fill, h, off, end = BOLT
    y, reach = foot - size * year.cap / year.upm / 2, w / 2 - half - off - end
    # one bolt: thin at both ends, thickest where it doubles back; the other is its mirror image
    form = ((0, -.11 * h), (.6 * reach, h), (.6 * reach, .02 * h), (reach, .11 * h), (.4 * reach, -h), (.4 * reach, -.02 * h))
    bolts = ''.join('<path d="M%sZ"/>' % 'L'.join('%s %s' % (n2(500 + d * (half + off + a)), n2(y + b)) for a, b in form) for d in (-1, 1))
    H = round(foot + FOOT)
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 %d" fill="%s"><title>Electroliner Simulator 1950</title>'
           '<rect width="1000" height="%d" rx="%s" fill="%s"/>%s<g fill="%s">%s</g></svg>\n' % (H, INK, H, n2(ROUND), PANEL, lines, fill, bolts))
    return svg, 1000.0, float(H)


def under():
    """The chooser's two lines."""
    W, light = WIDTH, Face(KIND[1])
    p2, l2, _ = spread(light, KIND[0], KIND[2], W)
    b2 = 1.0 + KIND[2] * light.cap / light.upm
    # the year in the middle, a rule on each side at the middle of its height
    p3, l3, r3 = light.line(YEAR[0], YEAR[2], YEAR[2] * YEAR[3])
    capy = YEAR[2] * light.cap / light.upm; b3 = b2 + LEAD + capy
    x3 = (W - (r3 - l3)) / 2 - l3
    bp = BoundsPen(light.gs)
    for n, x in p3: light.gs[n].draw(TransformPen(bp, (YEAR[2] / light.upm, 0, 0, -YEAR[2] / light.upm, x3 + x, b3)))
    H = max(b3, bp.bounds[3]) + 0.5                                      # (round figures dip a hair under the line)
    ry = b3 - capy / 2 - RULE / 2
    rules = ''.join('<rect x="%s" y="%s" width="%s" height="%s"/>' % (n2(a), n2(ry), n2(b - a), n2(RULE))
                    for a, b in ((0, x3 + l3 - OFF), (x3 + r3 + OFF, W)))
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %s %s" fill="%s"><title>Simulator 1950</title>'
           '<path d="%s"/><path d="%s"/><g fill-opacity="%s">%s</g></svg>\n'
           % (n2(W), n2(H), INK, light.path(p2, KIND[2], -l2, b2), light.path(p3, YEAR[2], x3, b3), RULE_INK, rules))
    return svg, W, H


if __name__ == '__main__':
    for out, (svg, W, H) in ((OUT, title()), (UNDER, under())):
        name = 'web/' + os.path.basename(out)
        if '--check' in sys.argv:
            same = os.path.exists(out) and open(out, encoding='utf-8').read() == svg
            print('%s is %swhat tools/title_words.py makes' % (name, '' if same else 'NOT '))
            if not same: sys.exit(1)
            continue
        open(out, 'w', encoding='utf-8').write(svg)
        print('%s: %d bytes, %.2f by %.2f' % (name, len(svg.encode()), W, H))
        if out == OUT:
            w = 1000 - 2 * SIDE; h = w * SCRIPT[1] / SCRIPT[0]
            print('  the script over it: %.1f%% of its width, %.2f%% down (background-position)' % (w / 10, 100 * TOP / (H - h)))
