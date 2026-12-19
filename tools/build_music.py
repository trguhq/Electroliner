#!/usr/bin/env python3
"""The Christmas music the landmark churches play in December game time (web/music_catalog.js, played by web/music.js).

The carols and hymns are the four-part settings of the Open Hymnal Project (openhymnal.org: "an effort to create a freely
distributable, downloadable database of Christian hymns"), read from its ABC sources (the zip of them is downloaded to
build/hymnal/abc, not committed). Each ABC file states the copyright of its music and its setting; only those stating
"public domain" for both are taken, and of those only music written before 1900 (the setting may be later, up to the
1920s: all public domain in the USA). Hymns tagged Christmas, Advent or Epiphany, and a few chosen by name.

The notes are kept as they are written: four voices (soprano, alto, tenor, bass), each a list of (start, length, MIDI
note) in ticks of 1/48 of a quarter note, with the tempo the score gives, its verses (how many stanzas it has, at most
3), the organ's introduction where the score marks one (!sintro! .. !eintro!) and its fermatas.

The orchestral pieces (Tchaikovsky, Handel, Corelli and others) are arranged by hand in web/music_orch.js.
"""
import os, re, sys, json, glob
from fractions import Fraction as Fr

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'build/hymnal/abc')
TPQ = 48                                   # ticks to a quarter note

WANT = re.compile(r'(?i)christmas|advent|epiphany')
ALSO = ['Good_King_Wenceslas', 'O_Holy_Night-Cantique_de_Noel-Minuit_Chretiens.abc', 'JesuJoy', 'Joyful_Joyful_We_Adore_Thee']
SKIP = ['in_the_bleak', 'o_blessed_jesus_this', 'magnificat', 'twas_in_the_moon', 'sing_my_tongue', 'that_men_a_godly',
        'our_father_thou', 'to_jordan_came', 'we_all_believe', 'from_heaven_above-vom', 'with_chorus', 'jesujoy']
        # (20th-century music, a modern setting, not of the season; or a second copy of a tune with its voices uneven)
# heard more often: the carols everyone knows
FAMOUS = ['Dance of the Sugar Plum Fairy', 'Silent Night', 'O Come, All Ye Faithful', 'Hark! The Herald', 'Joy to the World', 'The First Noel', 'God Rest Ye',
          'O Little Town', 'It Came Upon', 'Angels We Have Heard', 'What Child', 'Away In A Manger', 'O Come O Come Emmanuel',
          'Good King Wenceslas', 'Lo, How A Rose', 'Angels From the Realms', 'O Holy Night', 'I Heard The Bells', 'Jesu, Joy',
          'Of The Father', 'Gentle Mary']

SHARPS = 'FCGDAEB'
MAJ = {'C': 0, 'G': 1, 'D': 2, 'A': 3, 'E': 4, 'B': 5, 'F#': 6, 'C#': 7, 'F': -1, 'Bb': -2, 'Eb': -3, 'Ab': -4, 'Db': -5, 'Gb': -6, 'Cb': -7}
MODE = {'': 0, 'maj': 0, 'ion': 0, 'm': -3, 'min': -3, 'aeo': -3, 'dor': -2, 'phr': -4, 'lyd': 1, 'mix': -1, 'loc': -5}
STEP = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def key_sig(k):
    """K: field -> {letter: semitone offset}"""
    k = k.split('%')[0].strip()
    m = re.match(r'([A-G])([#b]?)\s*([A-Za-z]*)', k)
    if not m or k.lower().startswith('none'): return {}
    tonic = m.group(1) + m.group(2); mode = m.group(3).lower()[:3]
    if mode in ('cle', 'tre', 'bas', 'alt', 'ten'): mode = ''          # (a clef, not a mode)
    mode = 'm' if mode in ('m',) or m.group(3) == 'm' else mode
    n = MAJ.get(tonic, 0) + MODE.get(mode, 0)
    acc = {}
    if n > 0:
        for c in SHARPS[:n]: acc[c] = 1
    elif n < 0:
        for c in SHARPS[::-1][:-n]: acc[c] = -1
    return acc


def parse_len(s, i):
    """a duration after a note at s[i:]: returns (Fraction, new i)"""
    j = i
    while j < len(s) and s[j].isdigit(): j += 1
    num = int(s[i:j]) if j > i else 1
    den = 1
    if j < len(s) and s[j] == '/':
        k = j
        while k < len(s) and s[k] == '/': k += 1
        nslash = k - j
        m = k
        while m < len(s) and s[m].isdigit(): m += 1
        if m > k: den = int(s[k:m]) * (2 ** (nslash - 1)); j = m
        else: den = 2 ** nslash; j = k
    return Fr(num, den), j


class Voice:
    def __init__(self, key, L, bar=Fr(1)):
        self.key = key; self.L = L; self.barlen = bar      # barlen: a bar, in whole notes (for a Z rest)
        self.meas = [[]]                 # measures: lists of (time within the voice, Fraction length, midi or None, flags)
        self.bars = []                   # the bar token that ends each measure
        self.t = Fr(0); self.marks = {}  # 'sintro'/'eintro' -> time
        self.ferm = []
        self.acc_bar = {}; self.tie = None; self.tuplet = None; self.broken = None; self.last = None
        self.ending = {}                 # measure index -> ending number

    def bar(self, tok):
        self.bars.append(tok); self.meas.append([]); self.acc_bar = {}
        m = re.search(r'(\d)', tok)
        if m: self.ending[len(self.meas) - 1] = int(m.group(1))

    def note(self, midi, length, fermata=False):
        if self.tuplet:
            p, q, r = self.tuplet; length = length * Fr(q, p); r -= 1
            self.tuplet = (p, q, r) if r > 0 else None
        if self.broken:
            length = length * self.broken; self.broken = None
        if midi is not None and self.tie is not None and self.tie[0] == midi and self.tie[1] is not None:
            ev = self.tie[1]; ev[1] += length * self.L; self.tie = None; self.t += length * self.L; self.last = ev
            return ev
        ties = getattr(self, 'ties', None)
        if ties is not None:
            if midi is not None and midi in ties:
                ev = ties.pop(midi); ev[1] += length * self.L; self.t += length * self.L; self.last = ev
                return ev
            if midi is None: ties.clear()
        ev = [self.t, length * self.L, midi]
        self.meas[-1].append(ev); self.t += length * self.L; self.tie = None; self.last = ev
        if fermata: self.ferm.append(self.t)
        if midi is not None and hasattr(self, 'tag'): self.tag(ev)
        return ev


def parse_music(v, s):
    """one line of music for voice v"""
    i = 0; n = len(s); fermata = False
    while i < n:
        c = s[i]
        if c in ' \t\\$y`': i += 1; continue
        if c == '%': break
        if c == '"':
            j = s.find('"', i + 1); i = (j + 1) if j >= 0 else n; continue
        if c == '!' or c == '+':
            j = s.find(c, i + 1)
            if j < 0: i = n; continue
            d = s[i + 1:j]
            if d in ('sintro', 'eintro'): v.marks[d] = v.t
            if hasattr(v, 'deco'): v.deco(d)
            if d == 'fermata': fermata = True
            i = j + 1; continue
        if c == '{':
            j = s.find('}', i + 1); i = (j + 1) if j >= 0 else n; continue
        if c == '[' and i + 1 < n and s[i + 1].isdigit():
            v.ending[len(v.meas) - 1] = int(s[i + 1]); i += 2; continue
        if c == '[' and re.match(r'\[[A-Za-z]:', s[i:i + 3]):
            j = s.find(']', i); fld = s[i + 1:j]; i = j + 1
            if fld[0] == 'K': v.key = key_sig(fld[2:])
            elif fld[0] == 'L': a, b = fld[2:].strip().split('/'); v.L = Fr(int(a), int(b))
            elif fld[0] == 'M' and re.match(r'\s*\d+/\d+', fld[2:]): a, b = re.match(r'\s*(\d+)/(\d+)', fld[2:]).groups(); v.barlen = Fr(int(a), int(b))
            elif fld[0] == 'Q' and hasattr(v, 'tempo'):
                q = re.match(r'Q:\s*(\d+)/(\d+)\s*=\s*([\d.]+)', fld)
                if q: v.tempo.append((v.t, float(q.group(3)) * int(q.group(1)) / int(q.group(2)) * 4))
            continue
        if c in '|:' or (c == '[' and i + 1 < n and s[i + 1] == '|'):
            j = i
            while j < n and s[j] in '|:[]': j += 1
            while j < n and s[j].isdigit(): j += 1
            tok = s[i:j].strip()
            if tok in ('[', ']'): i = j; continue
            v.bar(tok); i = j; continue
        if c == ']': i += 1; continue
        if c == '(':
            m = re.match(r'\((\d)(?::(\d)?)?(?::(\d))?', s[i:])
            if m:
                p = int(m.group(1)); q = int(m.group(2)) if m.group(2) else {2: 3, 3: 2, 4: 3, 6: 2}.get(p, 2); r = int(m.group(3)) if m.group(3) else p
                v.tuplet = (p, q, r); i += len(m.group(0)); continue
            i += 1; continue
        if c == ')': i += 1; continue
        if c == '-':
            if v.last is not None: v.tie = (v.last[2], v.last)
            if getattr(v, 'ties', None) is not None and v.lastchord and v.last is v.lastchord[-1]:
                v.ties.clear(); v.ties.update({e[2]: e for e in v.lastchord if e[2] is not None}); v.tie = None
            i += 1; continue
        if c in '.~HLMOPSTuvJR':
            if c == 'H': fermata = True
            if c == '.' and hasattr(v, 'deco'): v.deco('.')
            i += 1; continue
        if c in '<>':
            k = i
            while k < n and s[k] == c: k += 1
            cnt = k - i; f = Fr(1, 2 ** cnt)
            if v.last is not None:
                full = v.last[1]; base = full / (2 - f) if c == '>' else full / f       # (undo, then apply)
                # dotted: '>' makes the last longer by (2 - f) and the next shorter by f; '<' the other way
                if c == '>': v.last[1] = full * (2 - f); v.t += full * (1 - f); v.broken = f
                else: v.last[1] = full * f; v.t -= full * (1 - f); v.broken = 2 - f
            i = k; continue
        if c == '[':                                          # a chord: its notes together
            j = s.find(']', i); body = s[i + 1:j]; i = j + 1
            length, i = parse_len(s, i)
            t0 = v.t; maxl = Fr(0); evs = []
            k = 0
            while k < len(body):
                m = re.match(r"([_^=]*)([A-Ga-g])([',]*)", body[k:])
                if not m: k += 1; continue
                k += len(m.group(0)); l2, k = parse_len(body, k)
                midi = pitch(v, m.group(1), m.group(2), m.group(3))
                v.t = t0; ev = v.note(midi, l2 * length); evs.append(ev); maxl = max(maxl, l2 * length * v.L)
            v.t = t0 + maxl
            if fermata: v.ferm.append(v.t); fermata = False
            if getattr(v, 'ties', None) is not None: v.ties.clear(); v.lastchord = evs
            continue
        m = re.match(r"([_^=]*)([A-Ga-g])([',]*)", s[i:])
        if m:
            i += len(m.group(0)); length, i = parse_len(s, i)
            v.note(pitch(v, m.group(1), m.group(2), m.group(3)), length, fermata); fermata = False
            if getattr(v, 'ties', None) is not None: v.ties.clear(); v.lastchord = None
            continue
        if c in 'zxZX':
            i += 1; length, i = parse_len(s, i)
            if c in 'ZX': length = length * v.barlen / v.L        # (whole bars' rest)
            v.note(None, length); continue
        i += 1


def pitch(v, acc, letter, octs):
    base = 60 if letter.isupper() else 72
    L = letter.upper(); octave = octs.count("'") - octs.count(',')
    key = (L, octave + (0 if letter.isupper() else 1))
    if acc:
        a = {'^': 1, '^^': 2, '_': -1, '__': -2, '=': 0}.get(acc, 0); v.acc_bar[key] = a
    else:
        a = v.acc_bar.get(key, v.key.get(L, 0))
    return base + STEP[L] + a + 12 * octave


def expand(v):
    """the measures in the order played: repeats taken once, first and second endings"""
    meas = v.meas; bars = v.bars + ['|]']
    out = []; i = 0; start = 0; passno = 1; taken = set(); in_end = None
    guard = 0
    while i < len(meas) and guard < 10000:
        guard += 1
        if i > 0 and ('|:' in bars[i - 1] or '::' in bars[i - 1]) and passno == 1: start = i
        if i in v.ending: in_end = v.ending[i]
        if in_end is None or in_end == passno: out.append(meas[i])
        b = bars[i]
        if (':|' in b or '::' in b) and (start, i) not in taken:
            taken.add((start, i)); passno = 2; i = start; in_end = None; continue
        if ':|' in b or '||' in b or '|]' in b or '::' in b:
            if in_end is not None or passno == 2: passno = 1
            in_end = None
        i += 1
    # times laid end to end
    t = Fr(0); evs = []
    for m in out:
        if not m: continue
        m0 = m[0][0]; mlen = max(e[0] + e[1] for e in m) - m0
        for e in m: evs.append((t + e[0] - m0, e[1], e[2]) + tuple(e[3:]))
        t += mlen
    return evs, t


def parse_file(path):
    s = open(path, encoding='utf-8', errors='replace').read()
    head = {}
    for line in s.splitlines():
        m = re.match(r'^([A-Za-z]):\s*(.*)$', line)
        if m and m.group(1) in 'XTCMLQKS' and m.group(1) not in head: head[m.group(1)] = m.group(2)
        if m and m.group(1) == 'C': head.setdefault('Cs', []).append(m.group(2))
    text = '\n'.join(head.get('Cs', []))
    cp = re.search(r'(?i)copyright:\s*(.*)', text)
    if not cp or not re.match(r'(?i)\s*(public domain|music & lyrics public domain)', cp.group(1)): return None, 'not public domain: ' + (cp.group(1)[:60] if cp else '?')
    music = re.search(r'Music:\s*(.*?)(?:Setting:\s*(.*?))?$', text.replace('\n', ' '))
    musicTxt = (music.group(1).strip() if music else ''); settingTxt = (music.group(2).strip() if music and music.group(2) else '')
    years = [int(y) for y in re.findall(r'\b(1[0-9]{3})\b', musicTxt)]
    if years and min(years) >= 1900: return None, 'music of %d' % min(years)
    comp = re.search(r'%OHCOMPOSER\s+(.*)', s)
    L = Fr(1, 8)
    if 'L' in head:
        a, b = head['L'].split('%')[0].strip().split('/'); L = Fr(int(a), int(b))
    key = {}; bar = Fr(1)
    mm = re.search(r'(?m)^M:\s*(\d+)/(\d+)', s)
    if mm: bar = Fr(int(mm.group(1)), int(mm.group(2)))
    voices = {}; order = []; cur = None; stanzas = 0; counting = False
    q = re.search(r'Q:\s*(\d+)/(\d+)\s*=\s*(\d+)', s)
    bpm = float(q.group(3)) * (int(q.group(1)) / int(q.group(2))) * 4 if q else 90.0       # quarter notes a minute
    body = False
    for line in s.splitlines():
        if line.startswith('K:'):
            key = key_sig(line[2:]); body = True
            for vv in voices.values(): vv.key = dict(key)
            continue
        if not body:
            m = re.match(r'^V:\s*(\S+)', line)
            if m and m.group(1) not in voices: voices[m.group(1)] = Voice(key, L, bar); order.append(m.group(1))
            continue
        if line.startswith('%') or not line.strip(): continue
        if line.startswith('w:') or line.startswith('W:'):
            if counting: stanzas += 1
            continue
        counting = False
        m = re.match(r'^\s*\[V:\s*([^\]\s]+)\s*\](.*)$', line) or re.match(r'^V:\s*(\S+)\s*(.*)$', line)
        if m:
            cur = m.group(1)
            if cur not in voices: voices[cur] = Voice(key, L, bar); order.append(cur)
            if voices[cur].key == {} and key: voices[cur].key = dict(key)
            line = m.group(2)
            if cur == order[0] and stanzas == 0: counting = True
        if cur is None: continue
        if re.match(r'^[A-Za-z]:', line.strip()): continue
        parse_music(voices[cur], line)
    if not order: return None, 'no voices'
    parts = []; total = Fr(0); intro = None; ferm = set()
    for vid in order:
        v = voices[vid]
        evs, t = expand(v)
        total = max(total, t)
        parts.append([(int(e[0] * 4 * TPQ), int(e[1] * 4 * TPQ), e[2]) for e in evs if e[2] is not None])
        for f in v.ferm: ferm.add(int(f * 4 * TPQ))
        if 'sintro' in v.marks and intro is None:
            intro = [int(v.marks['sintro'] * 4 * TPQ), int(v.marks.get('eintro', t) * 4 * TPQ)]
    title = re.sub(r'^Bonus Carol:\s*', '', head.get('T', os.path.basename(path)).strip())
    title = re.sub(r'\s*\((Soprano|Tenor)[^)]*\)', '', title)
    return {'t': title, 'ids': order, 'w': 3 if any(title.lower().startswith(k.lower()) for k in FAMOUS) else 1, 'm': musicTxt[:120], 's': settingTxt[:120], 'by': comp.group(1).strip() if comp else '',
            'bpm': round(bpm, 1), 'v': max(1, min(3, stanzas or 1)), 'len': int(total * 4 * TPQ), 'intro': intro,
            'f': sorted(ferm), 'p': parts}, None


def main():
    files = sorted(glob.glob(os.path.join(SRC, '*.abc')))
    out = []; seen = set()
    for f in files:
        name = os.path.basename(f)
        s = open(f, encoding='utf-8', errors='replace').read()
        cat = ' '.join(re.findall(r'%OH(?:CATEGORY|TOPICS)\s+(.*)', s))
        if not (WANT.search(cat) or any(a in name for a in ALSO)) or any(k in name.lower() for k in SKIP): continue
        piece, why = parse_file(f)
        if not piece: print('  skipped %-60s %s' % (name[:60], why)); continue
        if piece['t'] in seen: continue
        seen.add(piece['t'])
        lens = [max((e[0] + e[1]) for e in p) if p else 0 for p in piece['p']]
        sec = piece['len'] / TPQ * 60 / piece['bpm']
        print('  %-42s %d voices %s, %4.0f s a verse x %d  %s%s' % (piece['t'][:42], len(piece['p']), '' if max(lens) - min(lens) < 2 else 'UNEVEN %s' % lens,
              sec, piece['v'], 'intro ' if piece['intro'] else '', piece['m'][:40]))
        out.append(piece)
    # compact: each part as one string of base-36 numbers (start delta, length, note)
    def enc(p):
        r = []; last = 0
        for t, d, m in p: r.append('%s.%s.%s' % (b36(t - last), b36(d), b36(m))); last = t
        return ' '.join(r)
    cat = [{k: (v if k != 'p' else [enc(p) for p in v]) for k, v in piece.items()} for piece in out]
    js = ('// GENERATED by tools/build_music.py from the Open Hymnal Project\'s ABC sources (public domain settings) - do not edit.\n'
          '// Each part: "start-delta.length.note" in base 36, ticks of 1/48 of a quarter note.\n'
          'window.ElHymns = ' + json.dumps(cat, separators=(',', ':'), ensure_ascii=True) + ';\n')
    open(os.path.join(ROOT, 'web/music_hymns.js'), 'w').write(js)
    print('%d pieces, %d bytes' % (len(out), len(js)))


# ---- the orchestral and other pieces: from the Mutopia Project's MIDI files (build/mutopia, not committed) ----
# Each: the file, its title, composer, how often it comes up, the instrument for each track in order (None: left out;
# 'choir' parts by role 0-3 soprano to bass; 'solo' one singer), a tempo factor (above 1 slower), and where to stop.
# Every one in the public domain (the music and the Mutopia Project's edition of it): those under any other licence, such
# as the Mutopia edition of the rest of Messiah (Creative Commons Attribution), are left out.
MUTO = os.path.join(ROOT, 'build/mutopia')
MSS = 'Messiah-mids/Messiah'
STR4 = [('strings', 0), ('strings', 0), ('strings', 1), ('cellos', 3)]
SATB = [('choir', 0), ('choir', 1), ('choir', 2), ('choir', 3)]
ORCH = [
    ('hallelujah-mids/combined-score.mid', 'Hallelujah (Messiah)', 'George Frideric Handel, 1741', 3, 1.12, None,
     [('oboe', 0), ('bassoon', 3), ('trumpet', 0), ('timp', 3), ('strings', 0), ('strings', 0), ('strings', 1), ('cellos', 3)] + SATB),
    ('nr8-quartet-mids/soundch.mid', 'Christmas Concerto, Op. 6 No. 8: Vivace, Grave', 'Arcangelo Corelli, 1714', 1, 1.1, None, STR4),
    ('minuit_chretiens.mid', 'Minuit, chretiens (O Holy Night), soloist and organ', 'Adolphe Adam, 1847', 2, 1.0, None, [('solo', 0), ('organ', 1), ('organ', 3)]),
    ('bwv751.mid', 'In dulci jubilo, BWV 751, for organ', 'Johann Sebastian Bach', 1, 0.95, None, [('organ', 0), ('organ', 2), ('organ', 3)]),
    ('bortniansky-xmas-kontakion.mid', 'Kontakion of Christmas', 'Dmitry Bortniansky (1751-1825)', 1, 1.0, None, [('oboe', 0), ('oboe', 1), ('strings', 2), ('cellos', 3)]),
    ('Nuz_my_dzis_krzescijani.mid', 'Nuz my dzis krzescijani (Polish carol, 1586)', 'Anonymous, Kancjonal Staniatecki', 1, 1.0, None, [('choir', 0), ('choir', 1), ('choir', 3)]),
    ('Lyngham.mid', 'Lyngham (While Shepherds Watched)', 'Thomas Jarman, c. 1821', 1, 1.0, None, [('choir', -1), ('choir', -1), ('organ', 1)]),
    ('AveMaria-PianoViolin.mid', 'Ave Maria (Meditation on the First Prelude of Bach)', 'Charles Gounod, 1853', 1, 1.0, None, [('strings', 0), ('harp', 1), ('harp', 3)]),
    ('SchubertF-D839_AveMaria.mid', 'Ave Maria (Ellens dritter Gesang)', 'Franz Schubert, 1825', 1, 1.0, 152.0, [('solo', 0), ('harp', 1), ('harp', 3)]),
]


def build_orch():
    import midi
    out = []
    for f, title, by, w, stretch, stop, inst in ORCH:
        path = os.path.join(MUTO, f)
        if not os.path.exists(path): print('  missing', f); continue
        tracks = [t for t in midi.read(path) if t['notes']]
        if len(tracks) != len(inst): print('  %s: %d tracks, %d instruments' % (f, len(tracks), len(inst)))
        parts = []; end = 0.0
        for t, spec in zip(tracks, inst):
            if spec is None: continue
            name, role = spec; enc = []; last = 0
            for (a, d, k, v) in t['notes']:
                if stop and a >= stop: continue
                if stop and a + d > stop: d = stop - a + 0.4
                r = role if role >= 0 else (0 if k >= 67 else 1 if k >= 60 else 2 if k >= 52 else 3)
                cs = int(round(a * stretch * 100)); enc.append('%s.%s.%s.%s.%d' % (b36(cs - last), b36(max(1, int(round(d * stretch * 100)))), b36(k), b36(v), r)); last = cs
                end = max(end, (a + d) * stretch)
            parts.append({'i': name, 'n': ' '.join(enc)})
        out.append({'kind': 'orch', 't': title, 'by': by, 'w': w, 'len': round(end + 2.5, 1), 'tr': parts})
        print('  %-52s %3d tracks  %4.0f s' % (title[:52], len(parts), end))
    out += build_scores()
    js = ('// GENERATED by tools/build_music.py from the Mutopia Project\'s MIDI files and the scores in tools/scores, all in the public domain - do not edit.\n'
          '// Each track: "start-delta.length.note.velocity.part" in base 36, times in hundredths of a second.\n'
          'window.ElOrch = ' + json.dumps(out, separators=(',', ':'), ensure_ascii=True) + ';\n')
    open(os.path.join(ROOT, 'web/music_orch.js'), 'w').write(js)
    print('%d pieces, %d bytes' % (len(out), len(js)))


# ---- pieces transcribed by hand from public-domain full scores (tools/scores/*.abc) ----
# The same ABC as the hymns, one voice for each part ("V:cel1 inst=celesta transpose=12"), written as each part sounds
# unless the voice gives transpose= (the celesta is written an octave below its sound, the double basses an octave
# above), with dynamics (!p! !mf! ...), hairpins (!<(! !<)! !>(! !>)!), accents (!>! !sf! !fp!), staccato dots, !pizz!
# and !arco! for the strings, and tempo changes ([Q:1/4=60]). Each bar is checked against the metre.
SCORES = os.path.join(ROOT, 'tools/scores')
DYN = {'ppp': 24, 'pp': 36, 'p': 52, 'mp': 66, 'mf': 80, 'f': 96, 'ff': 110, 'fff': 122}
PLUCKED = ('celesta', 'pizz', 'harp', 'glock', 'timp')


class ScoreVoice(Voice):
    def __init__(self, key, L, bar, inst, tr):
        super().__init__(key, L, bar)
        self.inst = inst; self.tr = tr; self.ties = {}; self.lastchord = None; self.art = 'arco'
        self.dyn = []; self.hair = []; self.tempo = []; self.bar_t = []
        self.acc_at = None; self.acc_add = 0; self.stac_at = None

    def bar(self, tok):
        super().bar(tok); self.bar_t.append(self.t)

    def deco(self, d):
        if d in DYN: self.dyn.append((self.t, DYN[d]))
        elif d in ('sf', 'sfz', 'fz', 'sff'): self.acc_at = self.t; self.acc_add = 26
        elif d in ('>', 'accent', 'emphasis'): self.acc_at = self.t; self.acc_add = 14
        elif d == 'fp': self.dyn.append((self.t, DYN['p'])); self.acc_at = self.t; self.acc_add = 40
        elif d in ('pizz', 'arco'): self.art = d
        elif d == '.': self.stac_at = self.t
        elif d in ('<(', '>(', 'crescendo(', 'diminuendo('): self.hair.append([self.t, None, 1 if d[0] in '<c' else -1])
        elif d in ('<)', '>)', 'crescendo)', 'diminuendo)') and self.hair and self.hair[-1][1] is None: self.hair[-1][1] = self.t

    def tag(self, ev):
        ev.extend([self.acc_add if self.acc_at == ev[0] else 0, self.art, self.stac_at == ev[0]])

    def level(self, t):
        """the dynamic in force at t: the last marking, a hairpin ramping from it to the next marking (or a step)"""
        lm = [(mt, ml) for mt, ml in self.dyn if mt <= t]
        base = lm[-1][1] if lm else DYN['mp']; last = lm[-1][0] if lm else Fr(-1)
        for s0, e0, d0 in self.hair:
            if e0 is None: e0 = s0 + Fr(1, 2)
            if s0 > t or last > s0: continue
            nxt = [ml for mt, ml in self.dyn if e0 <= mt <= e0 + Fr(1, 2)]
            T = nxt[0] if nxt else max(20, min(124, base + 18 * d0))
            base = base + (T - base) * min(Fr(1), (t - s0) / max(e0 - s0, Fr(1, 64)))
        return float(base)


def parse_score(path):
    s = open(path, encoding='utf-8').read()
    head = {}; voices = {}; order = []; cur = None; key = {}; L = Fr(1, 8); bar = Fr(1)
    for line in s.splitlines():
        ls = line.strip()
        if not ls or ls.startswith('%'): continue
        m = re.match(r'^V:\s*(\S+)(.*)$', ls)
        if m:
            vid = m.group(1); attrs = dict(re.findall(r'(\w+)=(\S+)', m.group(2)))
            if vid not in voices:
                voices[vid] = ScoreVoice(dict(key), L, bar, attrs.get('inst', 'strings'), int(attrs.get('transpose', 0))); order.append(vid)
            cur = vid; continue
        m = re.match(r'^([A-Z]):\s*(.*)$', ls)
        if m:
            f, val = m.group(1), m.group(2).split('%')[0].strip()
            head.setdefault(f, val)
            if f == 'K': key = key_sig(val)
            elif f == 'L': a, b = val.split('/'); L = Fr(int(a), int(b))
            elif f == 'M': a, b = val.split('/'); bar = Fr(int(a), int(b))
            continue
        m = re.match(r'^\[V:\s*([^\]\s]+)\s*\](.*)$', ls)
        if m: cur = m.group(1); ls = m.group(2)
        if cur is None: continue
        parse_music(voices[cur], ls)
    # every bar the length of the metre
    bad = []
    for vid in order:
        v = voices[vid]; prev = Fr(0)
        for k, bt in enumerate(v.bar_t):
            if bt - prev != v.barlen: bad.append('%s bar %d: %s' % (vid, k + 1, bt - prev))
            prev = bt
    q = re.match(r'(\d+)/(\d+)\s*=\s*([\d.]+)', head.get('Q', '1/4=72'))
    tempo = sorted({(Fr(0), float(q.group(3)) * int(q.group(1)) / int(q.group(2)) * 4)} | {tq for vid in order for tq in voices[vid].tempo})
    def sec(t):                                           # whole notes -> seconds, through the tempo changes
        x = 0.0; t0, bpm = tempo[0]
        for t1, b1 in tempo[1:] + [(Fr(10 ** 9), 0)]:
            if t <= t1: return x + float(t - t0) * 4 * 60 / bpm
            x += float(t1 - t0) * 4 * 60 / bpm; t0, bpm = t1, b1
        return x
    tracks = {}; end = 0.0
    for vid in order:
        v = voices[vid]; evs, _ = expand(v)
        for e in evs:
            if e[2] is None: continue
            t, d, midi = e[0], e[1], e[2] + v.tr
            acc, art, stac = (e[3], e[4], e[5]) if len(e) > 5 else (0, 'arco', False)
            inst = 'pizz' if art == 'pizz' and v.inst in ('strings', 'cellos') else v.inst
            a = sec(t); b = sec(t + d)
            if stac and inst not in PLUCKED: b = a + max(0.06, (b - a) * 0.45)
            vel = int(round(max(1, min(127, v.level(t) + acc))))
            tracks.setdefault((vid, inst), []).append((a, b - a, midi, vel)); end = max(end, b)
    return head, tracks, end, bad


def build_scores():
    out = []
    for path in sorted(glob.glob(os.path.join(SCORES, '*.abc'))):
        head, tracks, end, bad = parse_score(path)
        for b in bad: print('  %s: %s' % (os.path.basename(path), b))
        parts = []
        for (vid, inst), notes in tracks.items():
            enc = []; last = 0
            for a, d, k, v in sorted(notes):
                cs = int(round(a * 100)); enc.append('%s.%s.%s.%s.0' % (b36(cs - last), b36(max(1, int(round(d * 100)))), b36(k), b36(v))); last = cs
            parts.append({'i': inst, 'n': ' '.join(enc)})
        w = 3 if any(head.get('T', '').lower().startswith(k.lower()) for k in FAMOUS) else 1
        out.append({'kind': 'orch', 't': head.get('T', os.path.basename(path)), 'by': head.get('C', ''), 'w': w, 'len': round(end + 3.0, 1), 'dyn': 1, 'tr': parts})
        print('  %-52s %3d tracks  %4.0f s%s' % (out[-1]['t'][:52], len(parts), end, '  (%d bars of the wrong length)' % len(bad) if bad else ''))
    return out


def b36(n):
    if n < 0: return '-' + b36(-n)
    d = '0123456789abcdefghijklmnopqrstuvwxyz'; s = ''
    while True:
        s = d[n % 36] + s; n //= 36
        if not n: return s


if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    main()
    build_orch()
