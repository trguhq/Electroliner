#!/usr/bin/env python3
"""The landmark records' tiers for the churches modelled in full, written from data/churches.json.

A modelled church is drawn from its particulars (data/churches.json, src/church.cpp); its record in data/prominent.json
or data/prominent_wis.json keeps tiers all the same, because tools/build_scene.py clears other buildings and trees from the
ground a landmark's tiers stand on, and the tallest tier is the height its name board and its bells go by. This tool
rewrites those tiers from the model, so that the two cannot drift apart: the body, the transept and its wings, the apse,
an annex, a porch or portico, each tower that stands on the ground, the roof, the dome. Run it after changing a church's
plan, then tools/build_skyline.py and tools/build_placards.py; the scene (tools/build_scene.py, both lines) needs
rebuilding when a footprint has moved. The deco chapel (Madonna della Strada) keeps the tiers written for it by hand.

  python3 tools/church_tiers.py          rewrite the records
  python3 tools/church_tiers.py --check  say what would change, write nothing"""
import os, sys, json, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
check = '--check' in sys.argv
models = {c['name']: c for c in json.load(open(os.path.join(ROOT, 'data/churches.json')))['churches']}
def tiers_of(m):
    fb = math.radians(m['front']); a = (math.sin(fb), -math.cos(fb)); n = (-a[1], a[0])      # along the axis to the front, and to its right (east, south)
    ox, oz = m.get('centre_offset_m', [0, 0]); bd = m['body']; out = []
    def box(u0, u1, v0, v1, y0, y1, shape, note):
        ps = [(a[0] * u + n[0] * v, a[1] * u + n[1] * v) for u in (u0, u1) for v in (v0, v1)]
        e0, e1 = min(p[0] for p in ps), max(p[0] for p in ps); s0, s1 = min(p[1] for p in ps), max(p[1] for p in ps)
        out.append({'from_m': round(y0, 1), 'to_m': round(y1, 1), 'ew_m': round(e1 - e0, 1), 'ns_m': round(s1 - s0, 1),
                    'offset_east_m': round(ox + (e0 + e1) / 2, 1), 'offset_south_m': round(oz + (s0 + s1) / 2, 1), 'shape': shape, 'note': note})
    L, W = bd['L'], bd['W']; wall = bd['eave'] + bd.get('clerestory', 0)
    box(-L / 2, L / 2, -W / 2, W / 2, 0, wall, 'box', 'the body, to the top of its walls')
    box(-L / 2, L / 2, -W / 2, W / 2, wall, wall + bd['rise'], 'pyramid', 'its roof')
    tr = m.get('transept')
    if tr:
        box(tr['u'] - tr['depth'] / 2, tr['u'] + tr['depth'] / 2, -tr['span'] / 2, tr['span'] / 2, 0, wall, 'box', 'the transept')
        if tr.get('wing'): box(tr['u'] - tr['depth'] / 2 - tr['wing'], tr['u'] + tr['depth'] / 2 + tr['wing'], -tr['span'] / 2 + 1.2, tr['span'] / 2 - 1.2, 0, tr['wing_h'], 'box', 'the lower wings beside the transept')
    ap = m.get('apse')
    if ap: box(-L / 2 - ap['r'] - ap.get('len', 0), -L / 2, -ap['r'], ap['r'], 0, ap['h'], 'box', 'the apse')
    ax = m.get('annex')
    if ax:
        box(ax['u'][0], ax['u'][1], ax['v'][0], ax['v'][1], 0, ax['h'], 'box', 'an annex')
        if ax.get('mirror'): box(ax['u'][0], ax['u'][1], -ax['v'][1], -ax['v'][0], 0, ax['h'], 'box', 'its fellow on the other side')
    ax = m.get('annex2')
    if ax: box(ax['u'][0], ax['u'][1], ax['v'][0], ax['v'][1], 0, ax['h'], 'box', 'a second annex')
    fc = m.get('facade') or {}
    if fc.get('portico'): box(L / 2, L / 2 + fc['portico_d'] + 1.8, -(fc.get('portico_w') or W) / 2, (fc.get('portico_w') or W) / 2, 0, fc['column_h'] + 3.4, 'box', 'the portico and its steps')
    if (fc.get('porch') or {}).get('d'): box(L / 2, L / 2 + fc['porch']['d'] + 1.5, -fc['porch']['w'] / 2, fc['porch']['w'] / 2, 0, fc['porch']['h'], 'box', 'the porch and its steps')
    for t in m.get('towers') or []:
        if float(t.get('y0', 0)) > 0.5: continue
        h = sum(s['h'] for s in t['stages']); tp = t.get('top') or {}; w = t['w'] / 2
        box(t['at'][0] - w, t['at'][0] + w, t['at'][1] - w, t['at'][1] + w, 0, h, 'box', 'a tower, to the top of its last stage')
        top = h + tp.get('h', 0) + tp.get('lantern', 0) + tp.get('cross', 0)
        if top > h + 0.5: box(t['at'][0] - w, t['at'][0] + w, t['at'][1] - w, t['at'][1] + w, h, top, {'spire': 'spire', 'pyramid': 'pyramid', 'bell': 'dome', 'dome': 'dome'}.get(tp.get('kind'), 'box'), 'its top, to the head of the cross')
    dm = m.get('dome')
    if dm:
        y0 = wall + dm.get('podium', 0); y1 = y0 + dm['drum'] + dm.get('attic', 0)
        box(dm['u'] - dm['r'], dm['u'] + dm['r'], -dm['r'], dm['r'], wall, y1, 'box', 'the podium and drum under the dome (round in fact)')
        box(dm['u'] - dm['r'], dm['u'] + dm['r'], -dm['r'], dm['r'], y1, y1 + dm['h'], 'dome', 'the dome')
        box(dm['u'] - 2.5, dm['u'] + 2.5, -2.5, 2.5, y1 + dm['h'], y1 + dm['h'] + dm['lantern'], 'spire', 'the lantern and its cross')
    return out
changed = 0
for fn in ('data/prominent.json', 'data/prominent_wis.json'):
    p = os.path.join(ROOT, fn); src = open(p).read(); recs = json.loads(src)
    for b in recs:
        m = models.get(b['name'])
        if not m or m['style'] == 'deco' or not isinstance(m.get('towers'), list): continue
        ts = tiers_of(m); top = max(t['to_m'] for t in ts)
        if ts != b['tiers'] or b.get('top_m') != top:
            changed += 1; print('%-42s %d tiers, top %.1f m (was %d tiers, top %s m)' % (b['name'][:42], len(ts), top, len(b['tiers']), b.get('top_m')))
            b['tiers'] = ts; b['top_m'] = top
    if not check:
        out = json.dumps(recs, indent=1, ensure_ascii=False) + ('\n' if src.endswith('\n') else '')
        if out != src: open(p, 'w').write(out)
print('%d records %s' % (changed, 'would change' if check else 'rewritten'))
