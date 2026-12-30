#!/usr/bin/env python3
"""The game's title, "Electroliner Simulator 1950", set on three lines, as a picture for the page.

    ELECTROLINER          heavy capitals
    S I M U L A T O R     light capitals, spaced out to the first line's width
    -------- 1950 ------  the year in light figures between two thin rules

The owner chose this form on 29 December 2026 (docs/DATA.md, "The title in plain capitals"). The letters are
the outlines of Jost, a geometric face in the manner of the 1920s to 40s, which its authors publish under the
SIL Open Font License (tools/fonts/Jost-wght.ttf, with its licence beside it). The page needs no font: this
tool writes the outlines themselves into web/title.svg, so the title is sharp at every size and is there
before anything else has loaded.

  python3 tools/title_words.py            writes web/title.svg and says its proportions, and web/title_under.svg, its second and
                                          third lines alone: they stand under the name in the cars' own script
                                          (tools/title_script.py) where a train is chosen
  python3 tools/title_words.py --check    says whether the files in web/ are what this tool makes

Units are the pixels of the title at its natural size, where the first line's letters are 84 high in the
type's own measure (capitals 58.8).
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

INK = '#f3efe6'
NAME = ('ELECTROLINER', 600, 84.0, 0.06)     # text, weight, size, space added after each letter (of the size)
KIND = ('SIMULATOR', 300, 44.0)              # spaced to the first line's width
YEAR = ('1950', 300, 44.0, 0.30)
LEAD = 31.25         # from a line's foot to the top of the next line's capitals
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


def make():
    heavy, light = Face(NAME[1]), Face(KIND[1])
    # the first line sets the width
    p1, l1, r1 = heavy.line(NAME[0], NAME[2], NAME[2] * NAME[3]); W = r1 - l1
    b1 = NAME[2] * heavy.cap / heavy.upm                                  # its foot, from the picture's top
    # the second line's letters are spread to the same width
    p0, l0, r0 = light.line(KIND[0], KIND[2], 0.0)
    p2, l2, r2 = light.line(KIND[0], KIND[2], (W - (r0 - l0)) / (len(KIND[0]) - 1))
    b2 = b1 + LEAD + KIND[2] * light.cap / light.upm
    # the year in the middle, a rule on each side at the middle of its height
    p3, l3, r3 = light.line(YEAR[0], YEAR[2], YEAR[2] * YEAR[3])
    capy = YEAR[2] * light.cap / light.upm; b3 = b2 + LEAD + capy
    x3 = (W - (r3 - l3)) / 2 - l3
    bp = BoundsPen(light.gs)
    for n, x in p3: light.gs[n].draw(TransformPen(bp, (YEAR[2] / light.upm, 0, 0, -YEAR[2] / light.upm, x3 + x, b3)))
    foot = max(b3, bp.bounds[3]); H = foot + 0.5                         # (round figures dip a hair under the line)
    ry = b3 - capy / 2 - RULE / 2

    rules = ''.join('<rect x="%s" y="%s" width="%s" height="%s"/>' % (n2(a), n2(ry), n2(b - a), n2(RULE))
                    for a, b in ((0, x3 + l3 - OFF), (x3 + r3 + OFF, W)))
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 -1 %s %s" fill="%s"><title>Electroliner Simulator 1950</title>'
           '<path d="%s"/><path d="%s"/><path d="%s"/><g fill-opacity="%s">%s</g></svg>\n'
           % (n2(W), n2(H + 1), INK, heavy.path(p1, NAME[2], -l1, b1), light.path(p2, KIND[2], -l2, b2),
              light.path(p3, YEAR[2], x3, b3), RULE_INK, rules))
    top = b1 + LEAD - 1                                                  # the second and third lines by themselves
    under = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 %s %s %s" fill="%s"><title>Simulator 1950</title>'
             '<path d="%s"/><path d="%s"/><g fill-opacity="%s">%s</g></svg>\n'
             % (n2(top), n2(W), n2(H - top), INK, light.path(p2, KIND[2], -l2, b2), light.path(p3, YEAR[2], x3, b3), RULE_INK, rules))
    return (OUT, svg, W, H + 1), (UNDER, under, W, H - top)


if __name__ == '__main__':
    for out, svg, W, H in make():
        name = 'web/' + os.path.basename(out)
        if '--check' in sys.argv:
            same = os.path.exists(out) and open(out, encoding='utf-8').read() == svg
            print('%s is %swhat tools/title_words.py makes' % (name, '' if same else 'NOT '))
            if not same: sys.exit(1)
            continue
        open(out, 'w', encoding='utf-8').write(svg)
        print('%s: %d bytes, %.1f by %.1f, %.3f times as wide as it is tall' % (name, len(svg.encode()), W, H, W / H))
