// The landmark churches' bells and, in December, their music: all synthesized here, nothing recorded. src/sound.cpp
// lists each church in earshot each frame (SND_CHURCH) with the game's clock and day; web/sound.js hands it to
// ElMusic.church, which keeps that church's own bells and music in step with the game's clock.
//  - Bells: the Westminster quarters on four bells and the hour struck on a fifth, deep one, at every hour and half hour
//    of the day (the half hour: the two changes of the half). Each bell is its partials as a church bell has them (hum,
//    prime, tierce, quint, nominal and the ones above), each dying away at its own rate. Bigger churches have deeper
//    bells; no two church clocks agree to the second.
//  - Music: from 10 a.m. to 10 p.m. in December, after the bells, one piece after another, chosen at random from the
//    catalog (the carols and hymns of web/music_hymns.js, sung by a choir with the organ; the orchestral pieces of
//    web/music_orch.js), heard through the church's walls and in its long reverberation (a cathedral's: about 4.5 s
//    in the low notes, less in the high ones, with the early echoes off its walls).
// Every voice is FM: a sine whose frequency a second sine swings (the ratio of the two sets the timbre, the depth of the
// swing its brightness), as in web/sound.js; the choir's vowels are filters over it (the formants of "ah").
'use strict';
window.ElMusic = (() => {
  const TPQ = 48;
  const hz = (m) => 440 * Math.pow(2, (m - 69) / 12);
  const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
  const rng = (seed) => () => { seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  const mix = (...a) => { let h = 2166136261 >>> 0; for (const x of a) { h ^= (x | 0); h = Math.imul(h, 16777619) >>> 0; h ^= h >>> 13; } return h >>> 0; };

  // ---- the catalog ----
  let pieces = null;
  function catalog() {
    if (pieces) return pieces;
    pieces = [];
    for (const h of (window.ElHymns || [])) {
      const parts = h.p.map((str) => { const out = []; let t = 0; for (const tok of str.split(' ')) { if (!tok) continue; const q = tok.split('.'); t += parseInt(q[0], 36); out.push([t, parseInt(q[1], 36), parseInt(q[2], 36)]); } return out; });
      pieces.push({ kind: 'hymn', title: h.t, w: h.w || 1, bpm: h.bpm, verses: h.v, len: h.len, intro: h.intro, ferm: h.f || [], parts });
    }
    for (const o of (window.ElOrch || [])) pieces.push({ kind: 'orch', title: o.t, by: o.by, w: o.w || 1, len: o.len, tracks: o.tr, dyn: !!o.dyn });
    return pieces;
  }

  // A performance: every note of a piece as {t, d, m, i (instrument), v (loudness), p (part)}, in seconds from its start,
  // sorted by time; and its length.
  const perfCache = new Map();
  function perform(k, seed, nv) {
    const key = k + ':' + seed + ':' + nv; if (perfCache.has(key)) return perfCache.get(key);
    const pc = catalog()[k], r = rng(seed); let res;
    res = pc.kind === 'hymn' ? performHymn(pc, r, nv) : performOrch(pc);
    res.ev.sort((a, b) => a.t - b.t);
    if (perfCache.size > 40) perfCache.clear();
    perfCache.set(key, res); return res;
  }
  // A hymn as a church sings it: the organ plays it over (or its last line, where the score marks one), then the choir
  // sings two or three verses with the organ; the middle verse softer, the last broadening at its end. The tempo is the
  // score's, steadied for a large building (no faster than 96 quarters a minute) and varied a little each time.
  function performHymn(pc, r, verses) {
    const bpm = Math.min(pc.bpm * (0.93 + 0.1 * r()), 96), spt = 60 / bpm / TPQ, hold = 0.55 * 60 / bpm;
    const ferm = pc.ferm.filter((f) => f > 0 && f < pc.len);
    const T = (t) => { let n = 0; for (const f of ferm) if (f <= t) n++; return t * spt + n * hold; };
    const verseLen = T(pc.len);
    const ev = []; let at = 0;
    const nparts = pc.parts.length;
    const role = (p, m) => nparts === 4 ? p : m >= 67 ? 0 : m >= 60 ? 1 : m >= 52 ? 2 : 3;      // soprano, alto, tenor, bass
    // the organ's introduction
    if (pc.intro && pc.intro[1] > pc.intro[0]) {
      const a = pc.intro[0], b = pc.intro[1], t0 = T(a);
      for (let p = 0; p < nparts; p++) for (const [t, d, m] of pc.parts[p]) {
        if (t < a || t >= b) continue;
        ev.push({ t: T(t) - t0, d: T(Math.min(t + d, b)) - T(t), m, i: 'organ', v: 0.62, p: role(p, m) });
      }
      at = T(b) - t0 + 1.6;
    } else {
      for (let p = 0; p < nparts; p++) for (const [t, d, m] of pc.parts[p]) ev.push({ t: T(t), d: T(t + d) - T(t), m, i: 'organ', v: 0.6, p: role(p, m) });
      at = verseLen + 1.6;
    }
    const nv = Math.max(1, Math.min(3, verses || pc.verses));
    for (let v = 0; v < nv; v++) {
      const last = v === nv - 1, loud = nv === 3 && v === 1 ? 0.72 : last ? 0.95 : 0.85;
      const rit = (t) => { if (!last) return t; const s = verseLen - 3 * 60 / bpm; return t <= s ? t : s + (t - s) * 1.35; };
      for (let p = 0; p < nparts; p++) for (const [t, d, m] of pc.parts[p]) {
        const s = rit(T(t)), e = rit(T(t + d)) + (last && t + d >= pc.len ? 1.4 : 0);
        ev.push({ t: at + s, d: e - s, m, i: 'choir', v: loud * (0.9 + 0.1 * r()), p: role(p, m) });
        ev.push({ t: at + s, d: e - s, m, i: 'organ', v: loud * 0.55, p: role(p, m) });
      }
      at += rit(verseLen) + (last ? 1.4 : 0.9);
    }
    return { ev, len: at + 3 };
  }

  // An orchestral or other piece as its score has it (web/music_orch.js: each track's notes in hundredths of a second, with
  // their loudness and, for the voices, their part)
  function performOrch(pc) {
    const ev = [];
    for (const tr of pc.tracks) {
      let t = 0;
      for (const tok of tr.n.split(' ')) {
        if (!tok) continue;
        const q = tok.split('.'); t += parseInt(q[0], 36);
        const vel = parseInt(q[3], 36) / 127;
        // a score transcribed with its dynamics (pp to ff) keeps their whole range; a MIDI file's velocities vary less
        ev.push({ t: t / 100, d: parseInt(q[1], 36) / 100, m: parseInt(q[2], 36), i: tr.i, v: pc.dyn ? 2.4 * Math.pow(vel, 1.6) : 0.45 + 0.75 * vel, p: +q[4] });
      }
    }
    return { ev, len: pc.len };
  }

  // ---- the cathedral's reverberation ----
  // Made, not recorded: noise dying away, the low part over about 4.5 s and the high over about 2 s, after a few early
  // echoes off the walls (the first some 23 ms after the sound, the last by 120 ms), different in the two ears.
  let irBuf = null;
  function cathedralIR(ctx) {
    if (irBuf && irBuf.sampleRate === ctx.sampleRate) return irBuf;
    const sr = ctx.sampleRate, len = Math.floor(sr * 5.2), b = ctx.createBuffer(2, len, sr);
    const r = rng(1950);
    for (let c = 0; c < 2; c++) {
      const d = b.getChannelData(c);
      let lo = 0, hi = 0;
      const pre = Math.floor(0.023 * sr);
      for (let i = pre; i < len; i++) {
        const t = (i - pre) / sr, n = r() * 2 - 1;
        lo += (n - lo) * 0.06; hi = n - lo;                              // a low band and the rest
        const eLo = Math.exp(-6.9 * t / 4.6), eHi = Math.exp(-6.9 * t / 2.0), rise = Math.min(1, t / 0.08);
        d[i] = (lo * 2.6 * eLo + hi * 0.55 * eHi) * rise;
      }
      for (let k = 0; k < 9; k++) {                                        // the early echoes
        const ti = Math.floor((0.023 + 0.011 * k + 0.009 * r() + (c ? 0.004 : 0)) * sr), g = 0.55 * Math.pow(0.8, k) * (r() < 0.5 ? -1 : 1);
        if (ti < len) d[ti] += g;
      }
      let e = 0; for (let i = 0; i < len; i++) e += d[i] * d[i];
      const s = 1 / Math.sqrt(e / 1.6); for (let i = 0; i < len; i++) d[i] *= s;
    }
    irBuf = b; return b;
  }

  // ---- voices ----
  // fm: one FM voice. o: ratio (modulator to carrier), index (the swing at the start, as a multiple of the modulator's
  // frequency), index2 (where it settles, with time constant iTau), attack, decay/sustain (to which level, with what
  // time constant), release (after the note's end), gain, vib (vibrato depth in cents, coming in over vibIn seconds),
  // detune (cents), pluck (no sustain: dies away with time constant decay).
  function fm(ctx, out, f, at, dur, o) {
    const car = ctx.createOscillator(), mod = ctx.createOscillator(), dev = ctx.createGain(), amp = ctx.createGain();
    car.frequency.value = f; mod.frequency.value = f * o.ratio;
    if (o.detune) { car.detune.value = o.detune; mod.detune.value = o.detune; }
    const i0 = f * o.ratio * o.index, i1 = f * o.ratio * (o.index2 === undefined ? o.index : o.index2);
    dev.gain.setValueAtTime(i0, at); if (i1 !== i0) dev.gain.setTargetAtTime(i1, at + 0.002, o.iTau || 0.1);
    const A = o.attack || 0.01, g = o.gain;
    amp.gain.setValueAtTime(0, at); amp.gain.linearRampToValueAtTime(g, at + A);
    let stop;
    if (o.pluck) { amp.gain.setTargetAtTime(0, at + A, o.decay); stop = at + A + o.decay * 7; }
    else {
      if (o.decay) amp.gain.setTargetAtTime(g * (o.sustain === undefined ? 1 : o.sustain), at + A, o.decay);
      const end = Math.max(at + dur, at + A + 0.01); amp.gain.setTargetAtTime(0, end, o.release || 0.08); stop = end + (o.release || 0.08) * 6;
    }
    mod.connect(dev); dev.connect(car.frequency); car.connect(amp); amp.connect(out);
    let lfo = null;
    if (o.vib) {
      lfo = ctx.createOscillator(); const lg = ctx.createGain();
      lfo.frequency.value = o.vibRate || 5.5; lg.gain.setValueAtTime(0, at); lg.gain.linearRampToValueAtTime(o.vib, at + (o.vibIn || 0.3));
      lfo.connect(lg); lg.connect(car.detune); lg.connect(mod.detune); lfo.start(at); lfo.stop(stop);
    }
    car.start(at); mod.start(at); car.stop(stop); mod.stop(stop);
    car.onended = () => { try { amp.disconnect(); } catch (x) {} };
    return { car, mod, dev, amp, lfo, stop };      // (for a caller that may have to stop it early: web/title_music.js)
  }
  // The instruments, by name: [f multiplier, options] for each FM voice the note is made of
  const INST = {
    // a singer: a buzz rich in harmonics, which the vowel filters shape; two to a part, a little apart in pitch and time
    choir: [[1, { ratio: 1, index: 3.4, index2: 2.7, iTau: 0.2, attack: 0.13, decay: 0.5, sustain: 0.8, release: 0.17, gain: 0.24, vib: 17, vibIn: 0.45, vibRate: 5.3, detune: -6 }],
            [1, { ratio: 1, index: 3.2, index2: 2.6, iTau: 0.2, attack: 0.15, decay: 0.5, sustain: 0.8, release: 0.19, gain: 0.24, vib: 15, vibIn: 0.5, vibRate: 5.8, detune: 5 }]],
    // the organ: a principal (8 ft) and its octave (4 ft); pipes speak quickly and stop at once
    organ: [[1, { ratio: 1, index: 1.1, index2: 0.7, iTau: 0.04, attack: 0.035, release: 0.07, gain: 0.15 }],
            [2, { ratio: 1, index: 0.3, attack: 0.03, release: 0.06, gain: 0.06 }]],
    pedal: [[0.5, { ratio: 1, index: 0.6, attack: 0.05, release: 0.1, gain: 0.15 }]],
    // a soloist: one voice, a fuller vibrato
    solo: [[1, { ratio: 1, index: 3.3, index2: 2.7, iTau: 0.2, attack: 0.1, decay: 0.5, sustain: 0.85, release: 0.15, gain: 0.34, vib: 26, vibIn: 0.3, vibRate: 5.6 }]],
    strings: [[1, { ratio: 1, index: 2.1, index2: 1.6, iTau: 0.2, attack: 0.16, release: 0.22, gain: 0.11, vib: 11, vibIn: 0.25, vibRate: 5.6, detune: -5 }],
              [1, { ratio: 1, index: 2.0, index2: 1.6, iTau: 0.2, attack: 0.2, release: 0.25, gain: 0.11, vib: 9, vibIn: 0.3, vibRate: 6.1, detune: 6 }]],
    cellos: [[1, { ratio: 1, index: 1.9, index2: 1.4, iTau: 0.2, attack: 0.14, release: 0.22, gain: 0.14, vib: 9, vibIn: 0.3, vibRate: 5.4 }],
             [0.5, { ratio: 1, index: 1.2, attack: 0.15, release: 0.2, gain: 0.08 }]],
    pizz: [[1, { ratio: 1, index: 1.7, index2: 0.3, iTau: 0.07, attack: 0.004, pluck: true, decay: 0.2, gain: 0.2 }]],
    flute: [[1, { ratio: 1, index: 0.45, index2: 0.28, iTau: 0.08, attack: 0.07, release: 0.12, gain: 0.15, vib: 9, vibIn: 0.35, vibRate: 5.0 }]],
    oboe: [[1, { ratio: 1, index: 2.8, index2: 2.2, iTau: 0.06, attack: 0.05, release: 0.08, gain: 0.08, vib: 7, vibIn: 0.3, vibRate: 5.4 }]],
    clarinet: [[1, { ratio: 2, index: 1.5, index2: 1.05, iTau: 0.08, attack: 0.05, release: 0.1, gain: 0.12 }]],
    bassoon: [[1, { ratio: 1, index: 2.0, index2: 1.6, iTau: 0.06, attack: 0.05, release: 0.1, gain: 0.11 }]],
    horn: [[1, { ratio: 1, index: 0.5, index2: 1.7, iTau: 0.07, attack: 0.08, release: 0.16, gain: 0.12 }]],
    trumpet: [[1, { ratio: 1, index: 1.0, index2: 3.0, iTau: 0.035, attack: 0.03, release: 0.08, gain: 0.09 }]],
    celesta: [[1, { ratio: 1, index: 1.3, index2: 0.15, iTau: 0.05, attack: 0.002, pluck: true, decay: 0.55, gain: 0.2 }],
              [4, { ratio: 1, index: 0.2, attack: 0.001, pluck: true, decay: 0.12, gain: 0.05 }]],
    glock: [[1, { ratio: 3.5, index: 1.1, index2: 0.1, iTau: 0.06, attack: 0.001, pluck: true, decay: 0.8, gain: 0.12 }]],
    harp: [[1, { ratio: 1, index: 1.3, index2: 0.15, iTau: 0.12, attack: 0.003, pluck: true, decay: 0.7, gain: 0.17 }]],
    timp: [[1, { ratio: 1.47, index: 1.6, index2: 0.3, iTau: 0.08, attack: 0.004, pluck: true, decay: 0.45, gain: 0.3 }]],
  };
  function play(ctx, dest, n, at, r) {
    const spec = INST[n.i] || INST.organ;
    const f = hz(n.m);
    for (const [mul, o] of spec) {
      const jitter = n.i === 'choir' || n.i === 'strings' ? (r() - 0.5) * 0.04 : 0;
      fm(ctx, dest, f * mul, at + Math.max(0, jitter), n.d, n.v === 1 ? o : Object.assign({}, o, { gain: o.gain * n.v }));
    }
    if (n.i === 'organ' && n.p === 3) for (const [mul, o] of INST.pedal) fm(ctx, dest, f * mul, at, n.d, Object.assign({}, o, { gain: o.gain * n.v }));
    // the ring of trained voices: a carrier on the harmonic nearest the third formant, swung by the note itself (as
    // Chowning made FM sing), so that there is something there for the vowel's third formant to shape
    if (n.i === 'choir' || n.i === 'solo') {
      const h = Math.max(2, Math.round((n.p >= 2 ? 2600 : 2850) / f));
      fm(ctx, dest, f * h, at, n.d, { ratio: 1 / h, index: 1.2, attack: 0.14, decay: 0.5, sustain: 0.8, release: 0.17, gain: 0.05 * n.v, vib: 16, vibIn: 0.45, vibRate: 5.5 });
    }
  }

  // ---- bells ----
  // A church bell struck: its partials, as fractions of the nominal (the note it is tuned by, an octave above the note
  // heard): hum 1/4, prime 1/2, tierce 0.6 (a minor third over the prime), quint 3/4, nominal, superquint 1.5, octave
  // nominal; the low ones ring longest. The hum and prime are doubled a little apart, for the slow beat a bell has.
  const PARTIALS = [[0.25, 0.55, 3.4], [0.2508, 0.25, 3.4], [0.5, 0.45, 2.3], [0.5014, 0.2, 2.3], [0.6, 0.5, 1.7], [0.75, 0.2, 1.0], [1, 0.7, 1.25], [1.5, 0.28, 0.55], [2, 0.2, 0.32], [2.66, 0.1, 0.18]];
  function bell(ctx, out, strike, at, gain, size) {
    const N = strike * 2;
    for (const [k, a, tau] of PARTIALS) {
      fm(ctx, out, N * k, at, 0, { ratio: 1, index: 0.06, attack: 0.002, pluck: true, decay: tau * size, gain: gain * a * 0.5 });
    }
    fm(ctx, out, N * 1.2, at, 0, { ratio: 1.414, index: 3.5, index2: 0.1, iTau: 0.03, attack: 0.001, pluck: true, decay: 0.06, gain: gain * 0.25 });   // the clang of the clapper
  }
  // The Westminster quarters: four bells (1 the highest), five changes rung in turn through the hour: the first quarter
  // change 1, the half hour changes 2 and 3, the third quarter changes 4, 5 and 1, and the hour changes 2 to 5 and then
  // the hour on the great bell, its first stroke on the hour.
  const CHANGES = [[1, 2, 3, 4], [3, 1, 2, 4], [3, 2, 1, 3], [1, 3, 2, 4], [4, 2, 1, 3]], QUARTER = { 1: 16, 2: 14, 3: 12, 4: 7 };
  const NOTE = 0.72, CHANGE = 4.3, PAUSE = 2.6, STROKE = 3.2;
  const QUARTER_CHANGES = { 0: [1, 2, 3, 4], 1: [0], 2: [1, 2], 3: [3, 4, 0] };
  // the strokes due at one quarter-hour boundary (at game seconds B; q 0 the hour, 1 the first quarter, 2 the half,
  // 3 the third quarter), as [time, which (0 the hour bell, 1-4 the quarter bells)]
  function peal(B, q, hour) {
    const out = [], cs = QUARTER_CHANGES[q];
    // the quarters' changes start on the quarter; the hour's before it, so that the last ends a pause before the hour
    const start = q ? B : B - 4 * CHANGE - PAUSE + CHANGE - 4 * NOTE + NOTE;
    cs.forEach((ci, c) => CHANGES[ci].forEach((b, k) => out.push([start + c * CHANGE + k * NOTE, b])));
    if (!q) { const n = hour % 12 || 12; for (let k = 0; k < n; k++) out.push([B + k * STROKE, 0]); }
    return out;
  }

  // The Angelus, in the Catholic churches at 6 a.m., noon and 6 p.m. (after the clock has struck, where it strikes):
  // three strokes of the great bell three times over, each time a pause for the prayer, and then nine.
  const ANGELUS_HOURS = [6, 12, 18], ANGELUS_LEN = 81;
  const angelusAt = (n) => (n - 1) * STROKE + 6;          // after the n strokes of the hour
  function angelus(T0) {
    const out = [];
    for (let k = 0; k < 3; k++) for (let j = 0; j < 3; j++) out.push([T0 + k * 18 + j * 3, 0]);
    for (let j = 0; j < 9; j++) out.push([T0 + 54 + j * 3, 0]);
    return out;
  }
  // The clocks are silent at night, as a chiming clock's night silencer kept them: the last strike 10 p.m., the first 7 a.m.
  const NIGHT_FROM = 22 * 3600, NIGHT_TO = 7 * 3600;

  // ---- a church ----
  // The music's program for one half hour (slot) of a December day: from when the bells have rung, a piece chosen at
  // random, a pause of 3 to 5 s, another, and so on until the bells come again (the quarter's chime in the middle of the
  // slot, then the half hour's or the hour's); a carol is sung to fewer verses where that is what fits in before them.
  const HOUR_LEAD = 3 * CHANGE + 3 * NOTE + PAUSE;        // the hour's chime begins this long before the hour
  function program(id, doy, slot, catholic) {
    const cat = catalog(); if (!cat.length) return [];
    const r = rng(mix(id, doy, slot, 77)), total = cat.reduce((s, p) => s + (p.w || 1), 0);
    const pick = () => { let x = r() * total; for (let k = 0; k < cat.length; k++) { x -= cat[k].w || 1; if (x <= 0) return k; } return cat.length - 1; };
    const s0 = slot * 1800, half = ((slot % 2) + 2) % 2 === 1, hour = Math.round(((s0 % 86400) + 86400) % 86400 / 3600) % 12 || 12;
    let t = half ? 12 : (hour - 1) * STROKE + 6;            // after the half hour's chime, or the hour's last stroke
    const sodP = ((s0 % 86400) + 86400) % 86400;
    if (catholic && !half && ANGELUS_HOURS.includes(Math.round(sodP / 3600))) t = angelusAt(hour) + ANGELUS_LEN + 5;      // (and the Angelus)
    const end = 1800 - (half ? HOUR_LEAD : 0) - 2;           // before the next bells
    const windows = [[t, 900 - 2], [900 + (half ? 3 : 1) * CHANGE + 4, end]];      // either side of the quarter's chime
    const out = []; let last = -1; const used = new Set();
    const force = window.ElMusic && window.ElMusic.force;       // (tools/render_sound.js: a given piece first)
    if (force) {
      let k = cat.findIndex((p) => p.title === force.title); if (k < 0) k = cat.findIndex((p) => p.title.startsWith(force.title));
      if (k >= 0) { const p = perform(k, 1, force.verses || 0); out.push({ k, seed: 1, nv: force.verses || 0, at: t, len: p.len }); used.add(k); last = k; t += p.len + 4; }
    }
    let tries = 0;
    for (const [w0, w1] of windows) {
      t = Math.max(t, w0);
      for (; tries < 160 && w1 - t > 20; tries++) {
        const k = pick(); if (k === last || (used.has(k) && used.size < cat.length - 1)) continue;
        const pc = cat[k], seed = mix(id, doy, slot, tries);
        let item = null;
        for (const nv of (pc.kind === 'hymn' ? [Math.min(3, pc.verses), 2, 1] : [1])) {
          const p = perform(k, seed, nv); if (t + p.len <= w1) { item = { k, seed, nv, at: t, len: p.len }; break; }
        }
        if (!item) continue;
        out.push(item); last = k; used.add(k); t += item.len + 3 + 2 * r();
      }
    }
    return out;
  }
  const MUSIC_FROM = 10 * 3600, MUSIC_TO = 22 * 3600;
  // The midnight pieces (src/sound.cpp says which midnight it is): one piece, after the twelve strokes, and nothing more
  // that night; at the New Year (3) the chime alone.
  const MIDNIGHT = { 1: 'Joy to the World', 2: 'Dance of the Sugar Plum Fairy' };
  function midnightProgram(code) {
    const cat = catalog(), title = MIDNIGHT[code];
    let k = cat.findIndex((p) => p.title === title); if (k < 0) k = cat.findIndex((p) => p.title.startsWith(title || '\u0000'));
    if (k < 0) return [];
    const nv = cat[k].kind === 'hymn' ? Math.min(3, cat[k].verses) : 1;
    return [{ k, seed: 1, nv, at: 11 * STROKE + 6, len: perform(k, 1, nv).len }];
  }

  // church(): one church's sound, made when it first comes within earshot, into `outBus`: the node that places it round
  // the listener (web/sound.js). Each frame: update(...) with its distance, its side (unused here), Doppler factor, the
  // game's clock (seconds since midnight), the day of the year, whether it is December, its size (0-31) and the ctx time
  // now; kill() when it is out of earshot.
  // One reverberation for all the churches: a convolver of 5.2 s is the costliest thing the page asks of the browser's sound, and
  // each church in earshot (and for some seconds after) had its own. Each church sends to this one, through the stone as before
  // (the walls' lowpass); its output is not placed but goes straight to `dest` (the outside bus): a nave's sound comes from all
  // round. A church's sends are cut when it is out of earshot, so none is left feeding it.
  let shared = null;
  function sharedVerb(ctx, dest) {
    if (shared && shared.ctx === ctx) return shared.inp;
    const inp = ctx.createGain(), verb = ctx.createConvolver(), stone = ctx.createBiquadFilter();
    verb.buffer = cathedralIR(ctx); stone.type = 'lowpass'; stone.frequency.value = 3400; stone.Q.value = 0.6;
    inp.connect(verb); verb.connect(stone); stone.connect(dest);
    shared = { ctx, inp }; return inp;
  }
  function church(ctx, outBus, id, verbBus) {
    const pan = ctx.createGain(); pan.connect(outBus);
    const verb = sharedVerb(ctx, verbBus || outBus);
    // the bells, in the open belfry: the air takes the highs off with distance
    const bellIn = ctx.createGain(), air = ctx.createBiquadFilter(), bellG = ctx.createGain(), bellSend = ctx.createGain();
    air.type = 'lowpass'; air.frequency.value = 9000; air.Q.value = 0.5;
    bellIn.connect(air); air.connect(bellG); bellG.connect(pan); air.connect(bellSend); bellSend.connect(verb); bellSend.gain.value = 0.16;
    // the music, inside: the reverberation of the nave, heard through the walls and the doors
    const musIn = ctx.createGain(), wall = ctx.createBiquadFilter(), musG = ctx.createGain(), musDry = ctx.createGain(), musSend = ctx.createGain();
    wall.type = 'lowpass'; wall.frequency.value = 3400; wall.Q.value = 0.6;
    musIn.connect(musDry); musDry.gain.value = 0.42; musDry.connect(wall); musIn.connect(musSend); musSend.gain.value = 1.0; musSend.connect(verb);
    wall.connect(musG); musG.connect(pan);
    // the choir's vowel: the formants of "ah", higher for the women's voices than the men's
    const vowels = [[850, 1220, 2810, 600], [700, 1100, 2600, 450]].map(([f1, f2, f3, lp]) => {
      const inp = ctx.createGain(), sum = ctx.createGain(); sum.gain.value = 1.0; sum.connect(musIn);
      for (const [f, q, g] of [[f1, 4, 1.25], [f2, 6, 0.8], [f3, 8, 0.35]]) { const b = ctx.createBiquadFilter(); b.type = 'bandpass'; b.frequency.value = f; b.Q.value = q; const bg = ctx.createGain(); bg.gain.value = g * 2.2; inp.connect(b); b.connect(bg); bg.connect(sum); }
      const l = ctx.createBiquadFilter(); l.type = 'lowpass'; l.frequency.value = lp; const lg = ctx.createGain(); lg.gain.value = 0.55; inp.connect(l); l.connect(lg); lg.connect(sum);
      return inp;
    });
    const r = rng(mix(id, 5));
    const offset = (r() - 0.5) * 40;               // this church's clock: up to 20 s fast or slow
    let base = null, done = -1, prog = null, progSlot = null, progKey = null;
    const st = {
      update(d, p, dop, clock, doy, december, size, now, midnight, catholic) {
        const gt = clock + offset;
        // the ctx time that game time gt corresponds to, kept steady from frame to frame
        const b = now - gt;
        const first = base === null;
        if (first || Math.abs(b - base) > 0.5) { base = b; done = gt; }
        else base += (b - base) * 0.02;
        const gb = Math.pow(70 / (70 + d), 1.15), gm = Math.pow(30 / (30 + d), 1.3) * Math.exp(-d / 420);
        // A church first heard is at once as loud as it is from here. (Until 0.3.27 its levels began at full and came down to
        // that over half a second, so that the first notes of a piece under way when a run began were as loud as if one stood
        // at the organ: 12 dB over the rest at 400 m in a measured case, and up to 38 dB by the figures.)
        const set = (p, v, tc) => { if (first) p.setValueAtTime(v, now); else p.setTargetAtTime(v, now, tc); };
        set(bellG.gain, gb * 1.3, 0.1); set(bellSend.gain, 0.2 * gb, 0.1);
        set(air.frequency, clamp(10000 / (1 + d / 350), 1200, 10000), 0.2);
        set(musIn.gain, gm * 1.1, 0.2);       // (the bells outdoors carry; the music is inside, through the walls)
        const from = done, to = gt + 0.3;
        if (to <= from) return;
        done = to;
        // bells: the boundaries within (from, to + the length of a peal)
        const strike = hz(57 - Math.round(size * 0.3)), hourBell = strike, quarters = (b2) => hz(57 - Math.round(size * 0.3) + QUARTER[b2]);
        for (let B = Math.ceil(from / 900) * 900 - 1800; B <= to + 30; B += 900) {
          const q = ((Math.round(B / 900) % 4) + 4) % 4, hour = Math.round(B / 3600), bt = ((B % 86400) + 86400) % 86400;
          const quiet = (bt > NIGHT_FROM || bt < NIGHT_TO) && !(bt === 0 && midnight > 0);
          const ring = quiet ? [] : peal(B, q, hour);
          if (catholic && q === 0 && ANGELUS_HOURS.includes(Math.round(bt / 3600))) ring.push(...angelus(B + (quiet ? 0 : angelusAt(hour % 12 || 12))));
          for (const [t, w] of ring) {
            if (t > from && t <= to) bell(ctx, bellIn, w === 0 ? hourBell / 2 : quarters(w) / 2, base + t, w === 0 ? 0.55 : 0.34, w === 0 ? 1.9 : 1.0);
          }
        }
        // the music
        const tod = ((gt % 86400) + 86400) % 86400, special = midnight > 0 && tod < 2400;
        if ((!special && (!december || tod < MUSIC_FROM - 60 || tod > MUSIC_TO + 1800)) || d > 900) return;
        const slot = Math.floor(gt / 1800);
        for (const s of [slot - 1, slot]) {
          const s0 = s * 1800, sod = ((s0 % 86400) + 86400) % 86400, atMidnight = special && sod === 0;
          if (!atMidnight && (sod < MUSIC_FROM || sod + 1800 > MUSIC_TO + 1)) continue;
          const key = s + ':' + doy + ':' + (atMidnight ? midnight : 0);
          if (progKey !== key) { prog = atMidnight ? midnightProgram(midnight) : program(id, doy, s, catholic); progSlot = s; progKey = key; }
          for (const it of prog) {
            const p0 = s0 + it.at;
            if (p0 + it.len < from || p0 > to) continue;
            const perf = perform(it.k, it.seed, it.nv), ev = perf.ev, rr = rng(mix(it.seed, Math.floor(from)));
            let lo = 0, hi = ev.length;                    // the first note after `from`
            while (lo < hi) { const m = (lo + hi) >> 1; if (p0 + ev[m].t <= from) lo = m + 1; else hi = m; }
            for (let k = lo; k < ev.length && p0 + ev[k].t <= to; k++) {
              const n = ev[k];
              const dest = n.i === 'choir' || n.i === 'solo' ? vowels[n.p >= 2 ? 1 : 0] : musIn;
              play(ctx, dest, n, base + p0 + n.t, rr);
            }
          }
        }
      },
      nowPlaying(clock, doy) {
        const gt = clock + offset, s = Math.floor(gt / 1800);
        if (progSlot !== s) return null;
        for (const it of prog || []) { const p0 = s * 1800 + it.at; if (gt >= p0 && gt < p0 + it.len) return catalog()[it.k].title; }
        return null;
      },
      kill() { const t = ctx.currentTime; bellIn.gain.setTargetAtTime(0, t, 0.2); musIn.gain.setTargetAtTime(0, t, 0.2); setTimeout(() => { for (const n of [pan, bellSend, musSend]) { try { n.disconnect(); } catch (x) {} } }, 6000); },
    };
    return st;
  }

  return { church, catalog, perform, program, peal, cathedralIR, fm, INST };      // (fm, INST: the voice and the instruments, for the title screen's band in web/title_music.js)
})();
