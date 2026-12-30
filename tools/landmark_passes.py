#!/usr/bin/env python3
"""Which pass of work made each landmark: its record (the research) and its model (the code that draws it).

    python3 tools/landmark_passes.py            report only: docs/LANDMARK_PASSES.md
    python3 tools/landmark_passes.py --write    also write "made_by" into every landmark's record

The project was built in passes by two different authors, told apart here as A and B by the attribution line each
commit carries (a commit without one takes the pass of the commits about it, marked '?'). For every landmark in the
researched files (tools/landmarks.py) and data/churches.json:

  record   who wrote the lines of its record in the data file (git blame);
  model    who wrote the code that draws it: the file of its model (the dispatch in src/skyline.cpp), or for a landmark
           drawn from its record's tiers alone, the record itself.

"made_by" is every pass with a tenth or more of the model's lines: "A", "B" or "A+B". It is a guide to what to go over
again, not a judgement of any one model. Lines this tool writes are not counted. Run it again after any merge.
"""
import os, sys, re, json, subprocess, collections
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import landmarks, churches
def git(*a): return subprocess.run(['git', '-C', ROOT] + list(a), capture_output=True, text=True, check=True).stdout
# ---- each commit's pass ----
log = [l.split('\x1f') for l in git('log', '--format=%H%x1f%at%x1f%(trailers:key=Co-Authored-By,valueonly,separator=;)').splitlines() if l]
KEY = [k.strip() for k in os.environ.get('PASS_KEY', '').split(',') if k.strip()]      # two words that tell the attribution lines apart, A's then B's (given when the tool is run; not kept in the repository)
if len(KEY) != 2: raise SystemExit('give the two passes\' marks: PASS_KEY="<a word of A\'s attribution line>,<one of B\'s>" python3 tools/landmark_passes.py')
known = []; PASS = {}
for h, t, tr in log:
    p = 'A' if KEY[0] in tr else 'B' if KEY[1] in tr else None
    if p: known.append((int(t), p)); PASS[h] = p
known.sort()
for h, t, tr in log:
    if h not in PASS: PASS[h] = min(known, key=lambda k: abs(k[0] - int(t)))[1] + '?'
# ---- who wrote each line of a file ----
_blame = {}
def blame(path):
    if path not in _blame:
        out = []; cur = None
        for l in git('blame', '--line-porcelain', '--', path).split('\n'):
            m = re.match(r'^([0-9a-f]{40}) \d+ \d+', l)
            if m: cur = m.group(1)
            elif l.startswith('\t'): out.append((PASS.get(cur, '?'), l[1:]))
        _blame[path] = out
    return _blame[path]
def share(lines):
    c = collections.Counter(p[0] for p, t in lines if t.strip() and '"made_by"' not in t)
    n = sum(c.values()) or 1
    return {k: v / n for k, v in c.items()}, any(p.endswith('?') for p, t in lines)
def made_by(sh): return '+'.join(k for k in 'AB' if sh.get(k, 0) >= 0.10) or max(sh, key=sh.get)
# ---- the model that draws each kind (src/skyline.cpp) ----
sky = open(os.path.join(ROOT, 'src/skyline.cpp')).read()
FN_FILE = {}
for f in sorted(os.listdir(os.path.join(ROOT, 'src'))):
    if f.endswith('.cpp'):
        for m in re.finditer(r'^void (\w+_model)\(', open(os.path.join(ROOT, 'src', f)).read(), re.M): FN_FILE[m.group(1)] = 'src/' + f
KIND_FILE = {}
for m in re.finditer(r'if \(((?:md\.kind == MODEL_\w+(?: \|\| )?)+)\) (\w+_model)\(', sky):
    for k in re.findall(r'MODEL_(\w+)', m.group(1)): KIND_FILE[k.lower()] = FN_FILE[m.group(2)]
bs = open(os.path.join(ROOT, 'tools/build_skyline.py')).read()
KINDS = dict((k, int(v)) for k, v in re.findall(r"'(\w+)': (\d+)", bs[bs.index('MODEL_KIND = {'):bs.index('}', bs.index('MODEL_KIND = {'))]))
for k, v in KINDS.items():
    if k not in KIND_FILE: KIND_FILE[k] = FN_FILE['evanston_model'] if v >= KINDS['dyche'] else FN_FILE['uptown_model']
CHURCHES = set(churches.models(ROOT))
def model_of(b):
    md = b.get('model')
    if isinstance(md, dict) and md.get('kind') in KIND_FILE: return KIND_FILE[md['kind']], 'its own model'
    if b.get('name') in CHURCHES: return FN_FILE['church_model'], 'a church, modelled in full'
    if b.get('campus'): return FN_FILE['campus_model'], 'a campus building, modelled'
    if b.get('depot'): return FN_FILE['depot_model'], 'a station building'
    if b.get('water'): return FN_FILE['watertower_model'], 'a water tower'
    shapes = set(t.get('shape') for t in b.get('tiers', []) if isinstance(t, dict))
    if 'ballpark' in shapes: return FN_FILE['wrigley_model'], 'the ballpark'
    if 'terminal' in shapes: return FN_FILE['terminal_model'], 'the terminal'
    if 'gasholder' in shapes: return FN_FILE['gasholder_model'], 'a gas holder'
    return None, 'from its record\'s tiers'
# ---- each record's lines in its file ----
def records(path):
    """(name, first line, last line) of every object with a name in a list at the top of the file or under one key"""
    txt = open(os.path.join(ROOT, path)).read().split('\n'); out = []; depth = 0; start = None; lvl = None; name = None; instr = False
    for i, l in enumerate(txt):
        j = 0
        while j < len(l):
            ch = l[j]
            if instr:
                if ch == '\\': j += 1
                elif ch == '"': instr = False
            elif ch == '"': instr = True
            elif ch in '{[':
                depth += 1
                if ch == '{' and start is None and depth in (2, 3): start = i; lvl = depth; name = None
            elif ch in '}]':
                if ch == '}' and start is not None and depth == lvl:
                    if name: out.append((name, start, i))
                    start = None
                depth -= 1
            j += 1
        if start is not None and name is None:
            m = re.match(r'^\s*"name": "((?:[^"\\]|\\.)*)"', l)
            if m and depth == lvl: name = json.loads('"' + m.group(1) + '"')
    return txt, out
rows = []; edits = {}
for path in list(landmarks.FILES) + ['data/churches.json']:
    if not os.path.exists(os.path.join(ROOT, path)): continue
    d = json.load(open(os.path.join(ROOT, path)))
    items = d['buildings'] if isinstance(d, dict) and 'buildings' in d else d['churches'] if isinstance(d, dict) and 'churches' in d else d
    byname = dict((b['name'], b) for b in items if isinstance(b, dict) and 'name' in b)
    txt, recs = records(path); bl = blame(path)
    if len(bl) < len(txt) - 1: bl = bl + [('?', '')] * (len(txt) - len(bl))
    for name, a, z in recs:
        if name not in byname: continue
        b = byname[name]; rsh, rq = share(bl[a:z + 1])
        if path == 'data/churches.json': mf, what = FN_FILE['church_model'], 'a church, modelled in full'
        else: mf, what = model_of(b)
        msh, mq = share(blame(mf)) if mf else (rsh, rq)
        rows.append((path, name, what, mf or '', msh, rsh, made_by(msh), mq or rq))
        edits.setdefault(path, []).append((a, z, made_by(msh)))
# the buildings that have a file each (data/kit, data/churches): the file is the record and the model both, and carries its own mark ("A" where it says nothing)
for b in landmarks.load(ROOT):
    if not b.get('own_file'): continue
    kit = isinstance(b.get('model'), dict); path = 'data/kit/%s.json' % b['model']['slug'] if kit else b['plan']['note']
    rows.append((path, b['name'], 'a kit building, from its file' if kit else 'a church, from its file', 'src/kit.cpp' if kit else FN_FILE['church_model'], {b['made_by']: 1.0}, {b['made_by']: 1.0}, b['made_by'], False))
# (a church has two records, its landmark record and its model's: one line in the report)
seen = set(); uniq = []
for r in rows:
    k = (r[1], r[3])
    if r[0] == 'data/churches.json' and any(q[1] == r[1] and q[0] != r[0] for q in rows): continue
    if k in seen: continue
    seen.add(k); uniq.append(r)
def pc(sh): return ', '.join('%s %d%%' % (k, round(100 * sh.get(k, 0) + 100 * sh.get(k + '?', 0))) for k in 'AB' if sh.get(k, 0) + sh.get(k + '?', 0) > 0.004)
out = ['# Which pass made each landmark', '',
       'Made by `tools/landmark_passes.py` (see its notes): for each landmark, who wrote the code that draws it and who wrote',
       'its record. A and B are the two authors\' passes of work, told apart by each commit\'s attribution line.',
       '"Made by" names every pass with a tenth or more of the model\'s lines. A guide to what to go over again.', '']
cnt = collections.Counter(r[6] for r in uniq)
out += ['%d landmarks: %s.' % (len(uniq), ', '.join('%s %d' % (k, v) for k, v in sorted(cnt.items()))), '']
for title, sel in (('Modelled in their own code', [r for r in uniq if r[3]]), ('Drawn from their records\' tiers alone', [r for r in uniq if not r[3]])):
    out += ['## ' + title, '', '| Landmark | Made by | Model | Its lines | Record\'s lines | File of the record |', '|---|---|---|---|---|---|']
    for r in sorted(sel, key=lambda r: (r[6], r[3], r[1])): out.append('| %s | **%s** | %s | %s | %s | `%s` |' % (r[1].replace('|', '/'), r[6], ('`%s` (%s)' % (r[3], r[2])) if r[3] else r[2], pc(r[4]), pc(r[5]), r[0]))
    out.append('')
open(os.path.join(ROOT, 'docs/LANDMARK_PASSES.md'), 'w').write('\n'.join(out))
print('%d landmarks: %s' % (len(uniq), dict(cnt)))
if '--write' in sys.argv:
    for path, ed in edits.items():
        txt = open(os.path.join(ROOT, path)).read().split('\n'); n = 0
        for a, z, mb in sorted(ed, reverse=True):
            old = [i for i in range(a, z + 1) if re.match(r'^\s*"made_by": ', txt[i])]
            ni = next(i for i in range(a, z + 1) if re.match(r'^\s*"name": ', txt[i]))
            line = re.match(r'^(\s*)', txt[ni]).group(1) + '"made_by": "%s",' % mb
            if old:
                if txt[old[0]] != line: txt[old[0]] = line; n += 1
            else: txt.insert(ni + 1, line); n += 1
        open(os.path.join(ROOT, path), 'w').write('\n'.join(txt)); json.load(open(os.path.join(ROOT, path)))
        print('  %s: %d records marked' % (path, n))
