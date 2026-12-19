"""A small reader of MusicXML scores (score-partwise; .xml, .musicxml, or compressed .mxl): every note of every part as
(seconds, length in seconds, MIDI key, velocity), with the part's name (tools/build_music.py). Chords, ties, voices
(backup/forward), tempo marks (<sound tempo>) and simple repeats (|: :| and first and second endings) are followed."""
import zipfile, io
import xml.etree.ElementTree as ET

STEP = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def _root(path):
    if path.lower().endswith('.mxl'):
        z = zipfile.ZipFile(path)
        name = None
        try:
            c = ET.fromstring(z.read('META-INF/container.xml'))
            for rf in c.iter():
                if rf.tag.endswith('rootfile'): name = rf.get('full-path'); break
        except KeyError: pass
        if not name: name = [n for n in z.namelist() if n.lower().endswith(('.xml', '.musicxml')) and not n.startswith('META-INF')][0]
        return ET.fromstring(z.read(name))
    return ET.parse(path).getroot()


def _strip(root):
    for e in root.iter():
        if '}' in e.tag: e.tag = e.tag.split('}', 1)[1]
    return root


def read(path):
    root = _strip(_root(path))
    names = {}
    for sp in root.iter('score-part'):
        n = sp.find('part-name'); names[sp.get('id')] = (n.text or '').strip() if n is not None else sp.get('id')
    parts = root.findall('part')
    # the tempo map and the order of measures (repeats) come from the first part
    first = parts[0].findall('measure') if parts else []
    order = _order(first)
    out = []
    for part in parts:
        measures = part.findall('measure')
        div = 1; tempo = 100.0; t = 0.0; notes = []; ties = {}
        for mi in order:
            if mi >= len(measures): continue
            m = measures[mi]; pos = 0.0; mlen = 0.0; lastStart = 0.0
            for e in m:
                if e.tag == 'attributes':
                    d = e.find('divisions')
                    if d is not None: div = int(d.text)
                elif e.tag == 'sound' and e.get('tempo'):
                    tempo = float(e.get('tempo'))
                elif e.tag == 'direction':
                    s = e.find('sound')
                    if s is not None and s.get('tempo'): tempo = float(s.get('tempo'))
                elif e.tag == 'backup':
                    pos -= int(e.find('duration').text) / div
                elif e.tag == 'forward':
                    pos += int(e.find('duration').text) / div; mlen = max(mlen, pos)
                elif e.tag == 'note':
                    if e.find('grace') is not None: continue
                    dur = int(e.find('duration').text) / div if e.find('duration') is not None else 0
                    chord = e.find('chord') is not None
                    start = lastStart if chord else pos
                    if not chord: lastStart = pos; pos += dur; mlen = max(mlen, pos)
                    p = e.find('pitch')
                    if p is None: continue
                    key = 12 * (int(p.find('octave').text) + 1) + STEP[p.find('step').text] + int(float(p.find('alter').text) if p.find('alter') is not None else 0)
                    spq = 60.0 / tempo
                    a, ln = t + start * spq, dur * spq
                    tie = [x.get('type') for x in e.findall('tie')]
                    if 'stop' in tie and key in ties:
                        ties[key][1] += ln
                        if 'start' not in tie: del ties[key]
                        continue
                    ev = [a, ln, key, 80]
                    notes.append(ev)
                    if 'start' in tie: ties[key] = ev
            t += mlen * 60.0 / tempo
        out.append({'name': names.get(part.get('id'), part.get('id')), 'notes': [tuple(n) for n in sorted(notes)]})
    return out


def _order(measures):
    """measure indices in playing order: a repeat taken once, first and second endings"""
    out = []; i = 0; start = 0; taken = set(); passno = 1; guard = 0
    def bars(m):
        r = {'fwd': False, 'back': False, 'ending': None}
        for b in m.findall('barline'):
            rp = b.find('repeat')
            if rp is not None and rp.get('direction') == 'forward': r['fwd'] = True
            if rp is not None and rp.get('direction') == 'backward': r['back'] = True
            en = b.find('ending')
            if en is not None and en.get('type') == 'start': r['ending'] = [int(x) for x in (en.get('number') or '1').replace(' ', '').split(',') if x.isdigit()]
        return r
    info = [bars(m) for m in measures]
    ending = None
    while i < len(measures) and guard < 20000:
        guard += 1
        b = info[i]
        if b['fwd'] and passno == 1: start = i
        if b['ending'] is not None: ending = b['ending']
        if ending is None or passno in ending: out.append(i)
        if b['back'] and (start, i) not in taken:
            taken.add((start, i)); passno = 2; i = start; ending = None; continue
        if b['back'] or (ending is not None and passno == 2 and b['ending'] is None and i + 1 < len(measures) and info[i + 1]['ending'] is None):
            pass
        if b['back']: passno = 1; ending = None
        i += 1
    return out
