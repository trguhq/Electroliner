"""The landmark churches modelled in full (src/church.cpp), for the tools that ask of them: each one's particulars, its landmark's
record, and its record's tiers.

Nine stand together in data/churches.json, their landmarks' records in data/prominent.json and data/prominent_wis.json. The
later ones have a file each, data/churches/<slug>.json, which holds both: the particulars as in data/churches.json, and under
"record" what a landmark's record says (its place, its years, its sources). docs/KIT.md says how such a file is written."""
import os, sys, glob, json, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def files(root=ROOT): return sorted(glob.glob(os.path.join(root, 'data/churches/*.json')))


def models(root=ROOT):
    """every church's particulars, by the name of its landmark"""
    out = {c['name']: c for c in json.load(open(os.path.join(root, 'data/churches.json'), encoding='utf-8'))['churches']}
    for p in files(root): c = json.load(open(p, encoding='utf-8')); out[c['name']] = c
    return out


def record(c):
    """a church's own file as a landmark's record (tools/landmarks.py)"""
    q = c['record']; ts = tiers_of(c); bd = c['body']; g = [t for t in ts if t['from_m'] <= 0.5]
    lo = lambda a, b: min(t[a] - t[b] / 2 for t in g); hi = lambda a, b: max(t[a] + t[b] / 2 for t in g)
    r = {k: q[k] for k in ('name', 'name_today', 'address', 'lat', 'lon', 'coord_basis', 'year', 'demolished', 'description', 'sources') if k in q}
    r.update({'name': c['name'], 'rank': 1, 'made_by': c.get('made_by', 'A'), 'height_m': round(bd['eave'] + bd.get('clerestory', 0) + bd['rise'], 1), 'top_m': max(t['to_m'] for t in ts), 'floors': 1, 'storeys': 1,
              'plan': {'ew_m': round(hi('offset_east_m', 'ew_m') - lo('offset_east_m', 'ew_m'), 1), 'ns_m': round(hi('offset_south_m', 'ns_m') - lo('offset_south_m', 'ns_m'), 1), 'shape': 'church', 'note': 'data/churches/%s.json' % c['slug']},
              'colours': {'walls': c['colours']['walls']}, 'tiers': ts})
    r.setdefault('sources', c.get('sources', [])); r['own_file'] = True
    if c.get('later'): r['later'] = c['later']
    n = [len(q.get(k) or []) for k in ('measured', 'estimated', 'assumed')]
    if any(n): r['confidence'] = 'measured: %d, estimated: %d, assumed: %d points in its file' % tuple(n)
    return r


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
