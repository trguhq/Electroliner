"""A small reader of Standard MIDI Files: every note as (seconds, length in seconds, key, velocity) on each track, with
the track's name and program (tools/build_music.py)."""
import struct


def read(path):
    data = open(path, 'rb').read()
    if data[:4] != b'MThd': raise ValueError('not a MIDI file')
    hl = struct.unpack('>I', data[4:8])[0]; fmt, ntr, div = struct.unpack('>HHH', data[8:14])
    pos = 8 + hl; tracks = []
    while pos + 8 <= len(data) and len(tracks) < ntr:
        tag, ln = data[pos:pos + 4], struct.unpack('>I', data[pos + 4:pos + 8])[0]; pos += 8
        if tag == b'MTrk': tracks.append(data[pos:pos + ln])
        pos += ln
    tempos = [(0, 500000)]                       # (tick, microseconds a quarter)
    parsed = []
    for tr in tracks:
        i = 0; tick = 0; status = 0; name = ''; prog = None; ch = None
        on = {}; notes = []
        def var():
            nonlocal i
            v = 0
            while True:
                b = tr[i]; i += 1; v = (v << 7) | (b & 0x7f)
                if not b & 0x80: return v
        while i < len(tr):
            tick += var()
            b = tr[i]
            if b & 0x80: status = b; i += 1
            if status == 0xff:
                t = tr[i]; i += 1; ln = var(); d = tr[i:i + ln]; i += ln
                if t == 0x51 and ln == 3: tempos.append((tick, (d[0] << 16) | (d[1] << 8) | d[2]))
                if t in (0x03, 0x04) and not name: name = d.decode('latin-1', 'replace').strip()
                continue
            if status in (0xf0, 0xf7): ln = var(); i += ln; continue
            hi = status & 0xf0; c = status & 0x0f
            if hi in (0x80, 0x90, 0xa0, 0xb0, 0xe0): a, v = tr[i], tr[i + 1]; i += 2
            else: a = tr[i]; v = 0; i += 1
            if hi == 0xc0: prog = a if prog is None else prog; ch = c
            elif hi == 0x90 and v > 0: on.setdefault((c, a), []).append((tick, v)); ch = c if ch is None else ch
            elif hi == 0x80 or (hi == 0x90 and v == 0):
                st = on.get((c, a))
                if st: t0, vel = st.pop(0); notes.append((t0, tick, a, vel, c))
        parsed.append({'name': name, 'prog': prog, 'ch': ch, 'notes': notes})
    tempos.sort()
    def sec(t):
        s = 0.0; last_t, us = 0, 500000
        for tt, u in tempos:
            if tt > t: break
            s += (tt - last_t) * us / 1e6 / div; last_t, us = tt, u
        return s + (t - last_t) * us / 1e6 / div
    out = []
    for p in parsed:
        ns = [(sec(a), sec(b) - sec(a), k, v) for a, b, k, v, c in sorted(p['notes'])]
        out.append({'name': p['name'], 'prog': p['prog'], 'ch': p['ch'], 'notes': ns})
    return out
