// A phonograph for the page's music (web/title_music.js): what goes in at `inp` comes out as it would from a 78 rpm
// record on a talking machine of the 1920s, not as clean synthesis. Nothing is a recording: the band is narrowed and
// coloured by filters, the turntable's unsteadiness is a delay that swings, and the record's surface is noise made here.
//   const P = ElPhonograph.open(ctx, dest);    // the chain, standing: P.inp is where the music goes in
//   P.start(needle);                           // the surface begins to sound: with the needle set down (a scrape, the
//                                              // run-in groove; the music should begin P.LEAD seconds on), or faded in
//   P.shut(yes);                               // silent while the page is out of sight, and back
//   P.cut();                                   // silent in a thirtieth of a second (another is about to take its place)
//   P.close(when);                             // the surface fades out by ctx time `when` and every source stops then
//   P.free();                                  // every node disconnected
// The music in: one tune or two crossing, at the level they would have had going straight out. The figures below were
// set by rendering and measuring (docs/DATA.md, "a phonograph's sound for both tunes"), none by ear.
//  - One channel: a record of those years has one. What comes in is summed to one.
//  - The band: nothing below 150 Hz (24 dB an octave: the horn and the soundbox give no bass) and little above 6 kHz
//    (12 dB an octave from 5.6 kHz and 12 more from 8 kHz); two broad rises between, 2.5 dB about 1 kHz and 6 dB about
//    3.8 kHz, for the horn's and the diaphragm's own resonances. Within 3 dB from 157 Hz to 6.1 kHz. The top is higher
//    than a record of the 1920s had (4 or 5 kHz), for the singer's sake: the hiss of his s is at 5.6 kHz, and a top at
//    5 kHz took 7 dB off it against his vowels; as it is no consonant loses more than 2.3 dB.
//  - A little saturation, as a groove cut near its limit and a soundbox driven hard give: a curve that bends, a shade
//    more one way than the other (at the music's loudest, the second harmonic 31 dB under and the third 44).
//  - Wow: the pitch swings once a turn (78 turns a minute, 1.3 a second: a hole not quite in the middle), by a quarter of
//    one per cent each way; and a trace of flutter, faster and much smaller (the motor's governor). Five cents in all.
//  - The surface: a steady hiss that swells by 3 dB once in each turn (the swish), fine crackle, an occasional pop. It
//    is made 13 turns long (10 s) and goes round; it passes the horn's filters as the music does. 28 dB under the title
//    screen's tune and 25 dB under the menus', taking each tune's average.
// ASSUMED: all of these figures. They are of the order such machines and records had, not measured from one.
'use strict';
window.ElPhonograph = (() => {
  const TURN = 60 / 78, TURNS = 13;        // s: one turn of the record; and how many turns of surface are made
  const LOW = 150, HIGH = 5600, HIGH2 = 8000;      // Hz: the band
  const HORN = [[1000, 0.7, 2.5], [3800, 1.0, 6]]; // the resonances: Hz, Q, dB
  const DRIVE = 5, BIAS = 0.15;          // how far into the curve the music is pushed, and how lopsided the curve is
  const WOW = 0.0025, FLUTTER = 0.0004, FLUTTER_HZ = 8.7;      // each way, as a fraction of the pitch
  const SURFACE = 0.00049;                 // the surface's hiss, against music at 1 (before the horn's filters)
  const MAKEUP = 0.794;                    // after it all: set so that "Chicago" is as loud as heard as it was without
  const LEAD = 0.75;                       // s: from the needle set down to the music

  const rng = (seed) => () => { seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  // The surface, TURNS turns of it: hiss (1 its usual size), louder over a part of each turn; crackle, 25 ticks a second
  // of every size, most of them lost in the hiss and five or six a second heard; three pops in the 10 s, each a short
  // ring.
  let surf = null;
  function surface(ctx) {
    if (surf && surf.sampleRate === ctx.sampleRate) return surf;
    const sr = ctx.sampleRate, per = TURN * sr, n = Math.round(TURNS * per), b = ctx.createBuffer(1, n, sr), d = b.getChannelData(0), r = rng(78);
    // (the hiss falls away above 2 kHz, 6 dB an octave, so that it takes least from where a singer's consonants are)
    const k = 1 - Math.exp(-2 * Math.PI * 2000 / sr), norm = 1.732 / Math.sqrt(k / (2 - k)); let y = 0;      // (1.732: noise even between -1 and 1 has an rms of 0.577)
    for (let i = 0; i < n + 256; i++) {      // (256 samples past the end, laid over the beginning: it goes round without a join)
      const ph = i / per - Math.floor(i / per), sw = 0.5 + 0.5 * Math.cos(2 * Math.PI * (ph - 0.35));
      y += k * (r() * 2 - 1 - y);
      const v = (0.9 + 0.38 * sw * sw * sw) * y * norm;
      if (i < n) d[i] = v; else { const j = i - n, w = Math.cos(0.5 * Math.PI * j / 256); d[j] = d[j] * Math.sqrt(1 - w * w) + v * w; }
    }
    const wide = Math.sqrt(sr / 48000);      // (a tick is one sample: as much of it in the band at any sampling rate)
    for (let k = Math.round(25 * TURNS * TURN); k > 0; k--) { const u = r(); d[Math.floor(r() * n)] += 45 * wide * u * u * u * u * (r() < 0.5 ? -1 : 1); }
    for (let k = 0; k < 3; k++) {
      const i0 = Math.floor((0.12 + 0.33 * k + 0.1 * r()) * n), a = (7 + 3.5 * r()) * (r() < 0.5 ? -1 : 1), len = Math.floor(0.008 * sr);
      for (let j = 0; j < len && i0 + j < n; j++) d[i0 + j] += a * Math.exp(-j / (0.0014 * sr)) * Math.cos(2 * Math.PI * 600 * j / sr);
    }
    surf = b; return b;
  }
  // The needle set down: a soft scrape that dies away in a fifth of a second and two ticks no louder than the crackle's; in
  // the surface's units. Noise alone: until 0.3.6 there was a thump under it, a sine of 210 Hz as loud as the band, and through
  // the horn, which gives no bass, that was heard as a low note before every tune (the owner, 28 December 2026: "at the start
  // of any song playing there's a stray note").
  let drop = null;
  function needle(ctx) {
    if (drop && drop.sampleRate === ctx.sampleRate) return drop;
    const sr = ctx.sampleRate, n = Math.floor(0.4 * sr), b = ctx.createBuffer(1, n, sr), d = b.getChannelData(0), r = rng(1924);
    for (let i = 0; i < n; i++) {
      const t = i / sr;
      d[i] = 13 * (1 - Math.exp(-t / 0.006)) * Math.exp(-t / 0.05) * (r() * 2 - 1);
    }
    for (const [t, a] of [[0.06, 16], [0.13, -11]]) d[Math.floor(t * sr)] += a * Math.sqrt(sr / 48000);
    drop = b; return b;
  }
  // The curve of the saturation, for what comes in between -1 and 1: tanh, set off centre by BIAS, with a slope of 1
  // for a small sound (so that it changes the level of nothing quiet)
  let bend = null;
  function curve() {
    if (bend) return bend;
    const N = 2049, c = new Float32Array(N), t0 = Math.tanh(BIAS), k = 2 * (1 - t0 * t0);
    for (let i = 0; i < N; i++) { const x = 2 * i / (N - 1) - 1; c[i] = (Math.tanh(2 * x + BIAS) - t0) / k; }
    bend = c; return c;
  }

  function open(ctx, dest, o) {
    o = o || {};
    const P = { ctx, nodes: [], sources: [], LEAD, closing: 0 };
    const mk = (n) => { P.nodes.push(n); return n; };
    const gain = (v) => { const g = mk(ctx.createGain()); g.gain.value = v; return g; };
    const biq = (type, f, q, g) => { const b = mk(ctx.createBiquadFilter()); b.type = type; b.frequency.value = f; if (q !== undefined) b.Q.value = q; if (g !== undefined) b.gain.value = g; return b; };
    const src = (n) => { P.sources.push(n); return mk(n); };
    // from the far end back: the way out (shut while the page is out of sight), the horn, the record's band
    const out = gain(1); out.connect(dest);
    const make = gain(MAKEUP / DRIVE); make.connect(out);
    const top2 = biq('lowpass', HIGH2, -3), top = biq('lowpass', HIGH, -3); top.connect(top2); top2.connect(make);      // (a low-pass's and a high-pass's Q is its peak in dB: -3, none)
    let to = top; for (const [f, q, g] of HORN) { const p = biq('peaking', f, q, g); p.connect(to); to = p; }
    const low2 = biq('highpass', LOW, 2.3); low2.connect(to);      // (with the one before the curve, a Butterworth filter of the fourth order: their Qs 1.307 and 0.541, in dB)
    // the surface, into the horn beside the music
    const sg = gain(0); sg.connect(low2); P.surface = sg.gain;
    const sn = src(ctx.createBufferSource()); sn.buffer = surface(ctx); sn.loop = true; sn.connect(sg);
    // the music: summed to one channel, the bass off, into the curve, then the turntable's unsteadiness
    const sway = mk(ctx.createDelay(0.05)); sway.delayTime.value = 0.006; sway.connect(low2);
    for (const [hz, dev] of [[1 / TURN, WOW], [FLUTTER_HZ, FLUTTER]]) {      // (a delay swinging by a sin(wt) changes the pitch by a w cos(wt))
      const l = src(ctx.createOscillator()), lg = gain(dev / (2 * Math.PI * hz)); l.frequency.value = hz; l.connect(lg); lg.connect(sway.delayTime);
    }
    const sat = mk(ctx.createWaveShaper()); sat.curve = curve(); sat.connect(sway);
    const push = gain(o.clean ? 0.02 : DRIVE), low1 = biq('highpass', LOW, -5.3); low1.connect(push); push.connect(sat);
    if (o.clean) make.gain.value = MAKEUP / 0.02;      // (for a render that measures the filters alone: the curve not reached)
    const inp = gain(1); inp.channelCount = 1; inp.channelCountMode = 'explicit'; inp.channelInterpretation = 'speakers'; inp.connect(low1);
    P.inp = inp; P.out = out.gain; P.level = o.surface === undefined ? 1 : o.surface;
    const full = SURFACE * DRIVE * P.level; let s0 = 0, s1 = 0;      // the surface comes up from ctx time s0 to s1
    P.start = (down) => {
      const now = ctx.currentTime;
      for (const n of P.sources) n.start(now);
      sg.gain.setValueAtTime(0, now);
      if (down) {
        const nd = src(ctx.createBufferSource()); nd.buffer = needle(ctx); nd.connect(sg); nd.start(now + 0.06);
        s0 = now + 0.055; s1 = now + 0.06; sg.gain.setValueAtTime(0, s0);
      } else { s0 = now; s1 = now + 0.25; }
      sg.gain.linearRampToValueAtTime(full, s1);
    };
    P.shut = (yes) => { const now = ctx.currentTime; out.gain.cancelScheduledValues(now); out.gain.setTargetAtTime(yes ? 0 : 1, now, yes ? 0.05 : 0.08); };
    P.cut = () => { const now = ctx.currentTime; out.gain.cancelScheduledValues(now); out.gain.setValueAtTime(out.gain.value, now); out.gain.linearRampToValueAtTime(0, now + 0.03); };
    P.close = (when) => {
      if (P.closing) return; P.closing = when;
      const now = ctx.currentTime, g = sg.gain, v = now >= s1 ? full : now <= s0 ? 0 : full * (now - s0) / (s1 - s0);
      g.cancelScheduledValues(now); g.setValueAtTime(v, now); g.linearRampToValueAtTime(0, when);
      for (const n of P.sources) { try { n.stop(when); } catch (x) {} }
    };
    P.free = () => { for (const n of P.nodes) { try { n.disconnect(); } catch (x) {} } P.nodes = []; P.sources = []; };
    return P;
  }
  return { open, LEAD, TURN };
})();
