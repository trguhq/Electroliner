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
import os, sys, json
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
check = '--check' in sys.argv
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from churches import models as church_models, tiers_of
models = church_models(ROOT)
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
