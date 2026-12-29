// Sound, synthesized: nothing here is a recording. Tones are FM voices (a sine carrier whose
// frequency a second sine swings: the ratio of the two frequencies sets the timbre, the depth
// of the swing its brightness), the rest filtered noise, and the blows of the wheels on the rail
// joints pulses into resonators (jointVoice). The simulator says each frame what
// there is to hear (src/sound.cpp, SND_*): the driven train's speed, power and brake, and the
// other sources near by with distance, Doppler factor (by which every pitch here is multiplied)
// and the way to each from the camera: each is placed round the listener by a PannerNode, so that
// it is heard from its side, from ahead or behind and from above or below as the view turns. The
// panner only places a sound: its loudness with distance is set here, as before. HRTF (a head's
// own filtering, which tells ahead from behind and above from below) on a computer; on a phone or
// tablet, where it costs too much and is mostly heard through a loudspeaker, left and right only
// (a StereoPanner, as before).
'use strict';
window.ElSound = (() => {
  const HEAD = 18, W = 9, KNOCKS = HEAD + 24 * W, MOTORS = KNOCKS + 1 + 3 * 24, MOTOR_W = 6, BUZZER = MOTORS + 1 + MOTOR_W * 32, FAN = BUZZER + 1;      // (SND_HEAD, SND_W, SND_KNOCKS, SND_MOTORS, SND_MOTOR_W in src/sim.h)
  const POINTS = FAN + 1, POINT_HOW = FAN + 2, POINT_ARC = FAN + 3, CYL_IN = FAN + 4, CYL_OUT = FAN + 5, PUMP_ON = FAN + 6, POINTS_WRAP = 4096;      // (SND_POINTS .. SND_AIR_OUT: the controller's points and the brake's air)
  const N = 0, SPEED = 1, POWER = 2, BRAKE = 3, INSIDE = 4, HORN = 5, BELL = 6, KIND = 7, OWN_DIST = 8, OWN_PAN = 9, BRIDGE = 10, CURVE = 11, CARS = 12, EMERGENCY = 14, STREET = 15, OWN_UP = 16, OWN_BACK = 17;
  const RAIL = 11.89;            // m: a 39 ft rail, joint to joint
  const WHEELBASE = 2.0;         // m: between the two axles of a truck (ASSUMED)
  const GEAR = 21.7;             // Hz per m/s: the gears' mesh (36 in wheels, about 62 teeth on the gear)
  const ARMATURE = 2.727;        // times that: the armatures' slots (as in the recording: 62.0 Hz per m/s to its gears' 22.75)
  let ctx = null, master, music, outBus, cabin, ownBus, ownPan, ownNear, ownFar, noiseBuf, oneBuf, waves, on = true, own = null, lastT = 0, panning = 'HRTF', small = false;
  const ext = new Map();
  const HRTF_NEAR = 4, HRTF_KEEP = 6; let rankAt = 0;      // (how many outside sources are placed by HRTF: see the end of update)
  try { on = localStorage.getItem('el-sound') !== '0'; } catch (e) {}
  // Two volumes (Settings, Audio), each 0 to 1 and kept in the browser: the main one over everything the page sounds, the
  // music's over the title screen's and the menus' tunes alone (what comes in at `music`, below).
  let vol = 1, musicVol = 1, out = null;
  const unit = (x, d) => { x = parseFloat(x); return x >= 0 && x <= 1 ? x : d; };
  try { vol = unit(localStorage.getItem('el-volume'), 1); musicVol = unit(localStorage.getItem('el-music-volume'), 1); } catch (e) {}

  const tgt = (p, v, tc = 0.06) => p.setTargetAtTime(v, ctx.currentTime, tc);
  const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
  // A node that places what goes into it round the listener: aim(x, y, z[, at once]) with the way to the source in the camera's frame
  // (x right, y up, z behind). The listener stays at the origin facing -z, up +y, as Web Audio has it. No fall with
  // distance (rolloff 0: the gains here do that). Without PannerNode (or ElSound.panning = 'stereo'), left and right only,
  // `width` of the way to each side, as before 3D sound.
  function placer(width, model) {
    if (panning === 'stereo' || !ctx.createPanner) {
      const s = ctx.createStereoPanner();
      s.aim = (x, y, z, at) => { const v = clamp(x, -1, 1) * width; if (at) s.pan.setValueAtTime(v, ctx.currentTime); else tgt(s.pan, v, 0.08); }; return s;
    }
    const p = ctx.createPanner();
    p.panningModel = model || panning; p.distanceModel = 'linear'; p.refDistance = 1; p.maxDistance = 10000; p.rolloffFactor = 0;
    p.coneInnerAngle = 360; p.coneOuterAngle = 360; p.coneOuterGain = 1;
    if (p.positionX) {
      p.positionX.value = 0; p.positionY.value = 0; p.positionZ.value = -1;
      p.aim = (x, y, z, at) => { for (const [a, v] of [[p.positionX, x], [p.positionY, y], [p.positionZ, z]]) { if (at) a.setValueAtTime(v, ctx.currentTime); else tgt(a, v, 0.08); } };      // at: at once
    }
    else { p.setPosition(0, 0, -1); p.aim = (x, y, z) => p.setPosition(x, y, z); }      // (older Safari)
    return p;
  }
  function noiseSrc() { const s = ctx.createBufferSource(); s.buffer = noiseBuf; s.loop = true; s.loopStart = Math.random() * 1.5; s.start(0, Math.random() * 1.9); return s; }
  // The rumble of wheels on rail: the deep end of noise only (two low-pass stages at 150 Hz and a lift about 85 Hz), its
  // loudness wandering slowly and unevenly as the running of a train does, with a hollow drumming added on a steel span
  // (a resonance near 60-75 Hz and its octave). This is the ongoing sound of a train under way; the broader "roll" above
  // it is kept quiet (louder, it was a hiss).
  function rumbleVoice(dest) {
    const s = noiseSrc(), lp1 = ctx.createBiquadFilter(), lp2 = ctx.createBiquadFilter(), pk = ctx.createBiquadFilter(), g = ctx.createGain();
    lp1.type = lp2.type = 'lowpass'; lp1.frequency.value = lp2.frequency.value = 150; lp1.Q.value = lp2.Q.value = 0.7;
    pk.type = 'peaking'; pk.frequency.value = 85; pk.Q.value = 1.0; pk.gain.value = 7;
    g.gain.value = 0; s.connect(lp1); lp1.connect(lp2); lp2.connect(pk); pk.connect(g); g.connect(dest);
    const m = noiseSrc(), mlp = ctx.createBiquadFilter(), mg = ctx.createGain();           // the wander: noise below 5 Hz, added to the gain
    mlp.type = 'lowpass'; mlp.frequency.value = 5; mlp.Q.value = 0.5; mg.gain.value = 0; m.connect(mlp); mlp.connect(mg); mg.connect(g.gain);
    const d = noiseSrc(), d1 = ctx.createBiquadFilter(), d2 = ctx.createBiquadFilter(), dg = ctx.createGain();      // the drumming of a steel span
    d1.type = d2.type = 'bandpass'; d1.frequency.value = 68; d1.Q.value = 5; d2.frequency.value = 136; d2.Q.value = 6; dg.gain.value = 0;
    d.connect(d1); d.connect(d2); d1.connect(dg); const d2g = ctx.createGain(); d2g.gain.value = 0.5; d2.connect(d2g); d2g.connect(dg);
    const dlp = ctx.createBiquadFilter(); dlp.type = 'lowpass'; dlp.frequency.value = 900; dlp.Q.value = 0.6; dg.connect(dlp); dlp.connect(dest);      // (no hiss from the resonators' skirts)
    const mg2 = ctx.createGain(); mg2.gain.value = 0; mlp.connect(mg2); mg2.connect(dg.gain);
    const d3 = ctx.createBiquadFilter(), d3g = ctx.createGain();       // (0.2.9) the ring of the steel above the drumming: on a span only
    d3.type = 'bandpass'; d3.frequency.value = 215; d3.Q.value = 8; d3g.gain.value = 0; d.connect(d3); d3.connect(d3g); d3g.connect(dg);
    // (0.2.9) The rattle of the track itself and of the trucks and gear over it: a band of noise about 300-800 Hz (no higher:
    // higher is the hiss that was taken out), on a steel span only (0.2.9 had a little on any track: "way too much hiss").
    const r = noiseSrc(), r1 = ctx.createBiquadFilter(), r2 = ctx.createBiquadFilter(), rg = ctx.createGain();
    r1.type = 'bandpass'; r1.frequency.value = 420; r1.Q.value = 1.1; r2.type = 'lowpass'; r2.frequency.value = 850; r2.Q.value = 0.7; rg.gain.value = 0;
    r.connect(r1); r1.connect(r2); r2.connect(rg); rg.connect(dest);
    const mg5 = ctx.createGain(); mg5.gain.value = 0; mlp.connect(mg5); mg5.connect(rg.gain);
    // ... and the body of it, an octave or two up (about 200-600 Hz): what is heard of the rumble on small loudspeakers, which
    // give little below 150 Hz. (Without it there was "basically no sound" off the bridges, whose drumming has this in it.)
    const b = noiseSrc(), b1 = ctx.createBiquadFilter(), b2 = ctx.createBiquadFilter(), bg = ctx.createGain();
    b1.type = 'bandpass'; b1.frequency.value = 230; b1.Q.value = 0.9; b2.type = 'lowpass'; b2.frequency.value = 420; b2.Q.value = 0.7; bg.gain.value = 0;
    b.connect(b1); b1.connect(b2); b2.connect(bg); bg.connect(dest);
    const mg3 = ctx.createGain(); mg3.gain.value = 0; mlp.connect(mg3); mg3.connect(bg.gain);
    // Off the steel the same rumble goes on, as strong, without the ring of the span: in place of the two sharp resonances
    // one broad dull band about 120 Hz.
    const u = noiseSrc(), u1 = ctx.createBiquadFilter(), u2 = ctx.createBiquadFilter(), ug = ctx.createGain();
    u1.type = 'bandpass'; u1.frequency.value = 120; u1.Q.value = 0.9; u2.type = 'lowpass'; u2.frequency.value = 300; u2.Q.value = 0.7; ug.gain.value = 0;
    u.connect(u1); u1.connect(u2); u2.connect(ug); ug.connect(dest);
    const mg4 = ctx.createGain(); mg4.gain.value = 0; mlp.connect(mg4); mg4.connect(ug.gain);
    return { set(level, steel, v, hard = 0) {             // hard: rails laid in a paved street (a harder, fuller rumble)
      tgt(g.gain, level, 0.25); tgt(mg.gain, level * 16, 0.25);
      tgt(lp1.frequency, 150 + 2.2 * v + 70 * hard, 0.3); tgt(lp2.frequency, 150 + 2.2 * v + 70 * hard, 0.3); tgt(pk.frequency, 70 + 0.7 * v + 20 * hard, 0.3);
      const bl = level * (0.42 + 0.15 * hard); tgt(bg.gain, bl, 0.25); tgt(mg3.gain, bl * 12, 0.25); tgt(b1.frequency, 200 + 2 * v + 40 * hard, 0.3); tgt(b2.frequency, 430 + 3 * v + 70 * steel, 0.3);
      const ul = level * (1 - steel) * 0.72; tgt(ug.gain, ul, 0.2); tgt(mg4.gain, ul * 12, 0.2); tgt(u1.frequency, 105 + 0.9 * v + 25 * hard, 0.3);
      // (0.2.8: a quarter of the span's drumming off it too: the two were close, the open track a little too plain. That
      // edit left the rest of this line inside its comment, so the drumming neither wandered nor rose with speed: put right in 0.2.9.)
      const dl = level * (0.24 + 0.76 * steel) * 2.3 * (1 + 0.3 * steel); tgt(dg.gain, dl, 0.12); tgt(mg2.gain, dl * 14, 0.12); tgt(d1.frequency, 60 + 0.45 * v, 0.3); tgt(d2.frequency, 120 + 0.9 * v, 0.3);
      tgt(d3g.gain, 0, 0.15);      // (0.2.10: the third resonance is silent too: the span is as in 0.2.8)
      tgt(rg.gain, 0, 0.2); tgt(mg5.gain, 0, 0.2);      // (0.2.10: the rattle band is silent: on the span it was "terrible, like hiss")
    }, kill() { this.set(0, 0, 0, 0); for (const x of [s, m, d, b, u, r]) x.stop(ctx.currentTime + 1.2); } };
  }
  // a sustained FM voice
  function fm(dest) {
    const car = ctx.createOscillator(), mod = ctx.createOscillator(), dev = ctx.createGain(), amp = ctx.createGain();
    amp.gain.value = 0; dev.gain.value = 0; mod.connect(dev); dev.connect(car.frequency); car.connect(amp); amp.connect(dest); car.start(); mod.start();
    return { car, mod, dev, amp,
      set(f, ratio, index, gain, tc) { f = Math.max(f, 1); tgt(car.frequency, f, tc); tgt(mod.frequency, f * ratio, tc); tgt(dev.gain, f * ratio * index, tc); tgt(amp.gain, gain, tc); },
      kill() { const t = ctx.currentTime; amp.gain.setTargetAtTime(0, t, 0.05); car.stop(t + 0.4); mod.stop(t + 0.4); setTimeout(() => amp.disconnect(), 600); } };
  }
  // a struck FM voice: bright at the blow, the swing dying away faster than the tone (a bell, a gong, a wheel on a rail joint)
  function strike(dest, f, ratio, index, gain, decay, at) {
    if (gain < 0.0015) return;
    const t = Math.max(at || 0, ctx.currentTime), car = ctx.createOscillator(), mod = ctx.createOscillator(), dev = ctx.createGain(), amp = ctx.createGain();
    car.frequency.value = f; mod.frequency.value = f * ratio;
    dev.gain.setValueAtTime(f * ratio * index, t); dev.gain.exponentialRampToValueAtTime(Math.max(f * ratio * index * 0.04, 0.01), t + decay * 0.6);
    amp.gain.setValueAtTime(0, t); amp.gain.linearRampToValueAtTime(gain, t + 0.003); amp.gain.exponentialRampToValueAtTime(0.0001, t + decay);
    mod.connect(dev); dev.connect(car.frequency); car.connect(amp); amp.connect(dest);
    car.start(t); mod.start(t); car.stop(t + decay + 0.05); mod.stop(t + decay + 0.05); car.onended = () => amp.disconnect();
  }
  // The blow of a wheel on a rail joint, in its layers (after 0.2.63; until then `click`: two struck FM voices at 82 and
  // 410 Hz, each over within a fiftieth of a second, whose low part was 3 to 18 dB under the rumble in its own band, so
  // that only what they had from 250 to 2000 Hz was heard: "light and clicky").
  // A wheel carrying five tons drops across the gap between two 39 ft rails and strikes the end of the next: a push of
  // a few thousandths of a second, and what is heard of it is what it sets ringing, each part at its own pitch and
  // dying away at its own rate:
  //  - tick: steel on steel at the rail ends. The energy of such a blow is at 630 to 1100 Hz and gone in 3 ms; 1000 Hz.
  //  - ring: the rail on its seat (300 to 500 Hz) and the joint bars; 430 Hz, a few thousandths of a second.
  //  - knock: rail and ties on the ballast, a heavily damped bounce (the track's own resonances are about 100 Hz and
  //    200 to 300 Hz): one broad dull resonance at 135 to 165 Hz, dead within a cycle or two.
  //  - truck, frame: the blow goes up through the axle boxes into the truck's cast steel frame, which answers with a
  //    thud: a few cycles at 82 to 90 Hz (a frame's first bending modes), and a mode an octave above (ASSUMED), which
  //    small loudspeakers can give.
  //  - body: from the truck through the bolster into the car's underframe and floor: a boom at 46 to 52 Hz (the rate
  //    at which wheel and axle bounce on the track, the slow part of the blow), softer, a hundredth of a second later
  //    and about twice as long. Felt more than heard; inside the car it leads.
  //  - span, span2: on a steel span or the 'L' structure the blow rings the girders at the pitches of their drumming
  //    (rumbleVoice: 60 to 76 Hz and its octave), for longer than anything else.
  //  - ground: for a train going by, the thud of its trucks as the ground brings it (72 Hz), in place of truck and body.
  // Where the figures are from, and which are ASSUMED: docs/DATA.md, "The blow on a rail joint".
  // Each part is a resonator (a bandpass filter: struck, it rings at its frequency and falls to a tenth in 0.73 Q
  // cycles) and the blow a pulse into all of them: a steady 1 through a gain opened for 4 ms. The resonators stand
  // ready, so a blow creates no nodes: it is three events on the exciter's gain (`click` made eight nodes a blow).
  // Nothing in it is noise (until 0.1.99 each knock had a tick of noise at 2 kHz with it: a dozen a second ran
  // together into a hiss).
  // At speed the blows come quicker and harder and the pulse is shorter (so a little sharper), and every part is
  // damped more, so that each blow stays apart from the next: at 80 mph the truck's thud is under a tenth before the
  // second axle strikes, 56 ms on, and the body's boom under a hundredth well before the next joint.
  // JOINT: Hz, Q, and the peak of the part's answer to a pulse of unit height (worked out, to set levels by; negative
  // where a part swings the other way first: all one way, the parts' first swings piled up into one sharp spike at
  // the blow, which was its loudest instant and a click).
  const JOINT = { tick: [1000, 5, 0.0550], ring: [430, 6, -0.1179], knock: [150, 2.4, 0.3103], truck: [85, 3.5, -0.1818], frame: [176, 6, 0.1787],
                  body: [48, 4, -0.1088], span: [68, 8, -0.0827], span2: [136, 8, 0.1344], ground: [72, 3.5, -0.1587] };
  const J_RISE = 0.001, J_FALL = 0.003, J_LEAD = 0.01;      // s: the pulse; and how far ahead a blow is set (a pulse set for "now" could be half over before it is played)
  // full: the driven train's (every part); otherwise another train's (tick, ring, knock and ground only)
  function jointVoice(dest, full) {
    const src = ctx.createBufferSource(), exc = ctx.createGain(), out = ctx.createBiquadFilter();
    src.buffer = oneBuf; src.loop = true; exc.gain.value = 0; src.connect(exc); src.start();
    out.type = 'lowpass'; out.frequency.value = 3600; out.Q.value = 0.5; out.connect(dest);      // (inside the car all of it comes through the floor: set at each blow)
    let from = exc, busy = 0, cut = 3600;
    const part = (name) => {
      const k = JOINT[name], b = ctx.createBiquadFilter(), g = ctx.createGain();
      b.type = 'bandpass'; b.frequency.value = k[0]; b.Q.value = k[1]; g.gain.value = 0; from.connect(b); b.connect(g); g.connect(out);
      return { k, b, g, f: k[0], q: k[1], w: 0 };
    };
    const P = {};
    for (const name of full ? ['tick', 'ring', 'knock', 'truck', 'frame', 'span', 'span2'] : ['tick', 'ring', 'knock', 'ground']) P[name] = part(name);
    if (full) { const late = ctx.createDelay(0.05); late.delayTime.value = 0.012; exc.connect(late); from = late; P.body = part('body'); }
    // a part's pitch (f, times this joint's own `pitch`), damping and level (w: the peak it is to reach for a blow of strength 1)
    // from time t; only what has changed is set
    const set = (p, f, q, w, t, pitch = 1) => {
      const fp = f * pitch, gn = w * (q / p.k[1]) * (p.k[0] / f) / p.k[2];
      if (Math.abs(fp - p.f) > 0.003 * p.f) { p.f = fp; p.b.frequency.setValueAtTime(fp, t); }
      if (Math.abs(q - p.q) > 0.01 * p.q) { p.q = q; p.b.Q.setValueAtTime(q, t); }
      if (Math.abs(gn - p.w) > 0.01 * Math.abs(gn)) { p.w = gn; p.g.gain.setValueAtTime(gn, t); }
    };
    return {
      // at: when; g: the blow's strength; p: this joint's own pitch (about 1); v: m/s; steel: on a steel span, 0..1;
      // dop: Doppler; far: metres off (another train's). second: the truck's second axle on the same joint: the parts
      // are left as the first set them and the pulse is a quarter longer, so duller (the "thunk" of "ka-thunk").
      // ring: so many times the ring (a frog's: frogVoice), and rq its damping
      hit(at, g, p, v, inside, steel, dop, far, second, ring = 1, rq = 6) {
        if (g < 0.004) return;
        const t = Math.max(at, ctx.currentTime + J_LEAD, busy + 0.002), u = clamp(v / 36, 0, 1);
        if (second) { /* as the first left them */ }
        else if (full) {
          const lo = small ? 0.3 : 1, md = small ? 1.5 : 1;      // (a small loudspeaker: little spent on what it cannot give, more on the octave above)
          const c = inside ? 900 : 3600; if (c !== cut) { cut = c; out.frequency.setValueAtTime(c, t); }
          set(P.tick, 1000, 5, inside ? 0.024 : 0.04, t, p); set(P.ring, 430, rq, (inside ? 0.04 : 0.11) * ring, t, p);
          set(P.knock, 135 + 30 * u, 2.4, (inside ? 0.135 : 0.22) * (small ? 1.2 : 1), t, p);
          set(P.truck, 82 + 8 * u, 4.2 - 1.4 * u, (inside ? 0.21 : 0.20) * (small ? 0.75 : 1), t); set(P.frame, 2.07 * (82 + 8 * u), 7 - 2 * u, (inside ? 0.07 : 0.08) * md, t);
          set(P.body, 46 + 6 * u, 4.8 - 2 * u, (inside ? 0.15 : 0.05) * lo, t);
          set(P.span, 60 + 0.45 * v, 9 - 3 * u, (inside ? 0.08 : 0.06) * steel, t); set(P.span2, 120 + 0.9 * v, 9 - 3 * u, (inside ? 0.05 : 0.04) * steel, t);
        } else {
          // (what is bright in it is lost first with distance; the ground's part carries)
          set(P.tick, 1000, 5, 0.07 / (1 + far / 40), t, p * dop); set(P.ring, 430, rq, 0.19 * ring / (1 + far / 60), t, p * dop); set(P.knock, 135 + 30 * u, 2.4, 0.26 / (1 + far / 200), t, p * dop);
          set(P.ground, 72, 3.8 - u, 0.30 * (small ? 0.75 : 1), t, dop);
        }
        const k = (1 - 0.2 * u) * (second ? 1.25 : 1);      // (the pulse shorter or longer, and as much in it)
        exc.gain.setValueAtTime(0, t); exc.gain.linearRampToValueAtTime(g / k, t + J_RISE * k); exc.gain.linearRampToValueAtTime(0, t + (J_RISE + J_FALL) * k);
        busy = t + (J_RISE + J_FALL) * k;
      },
      kill() { src.stop(ctx.currentTime + 0.6); setTimeout(() => out.disconnect(), 800); } };
  }
  // A wheel going over a frog: the gap where a rail of a switch, or of a track that crosses, is broken to let the other's
  // flanges through. The gap is a hand's breadth, not a joint's quarter of an inch, and the wheel drops across it on the
  // straight and to the side alike: the same blow as a joint's (jointVoice), harder, and deeper by two fifths, for what it
  // falls on is a heavy casting on long timbers. Shaped after the owner's recording beside a switch (docs/DATA.md): most of
  // it a thump about 260 Hz over a lower one about 100, and from outside a clank with it, the casting's own ring, at 3500 Hz
  // with partials about 1600, 5400 and 7400 (in the recording 1900, 3500, 4200, 5500 and 7800), over in a twentieth of
  // a second. (The report says when each axle strikes one: src/sound.cpp.)
  const FROG = 3.7, CLANK = 0.15;                // how much harder than a joint; and the clank against that (0.3.9: 3 dB up from 2.6; the owner: "the switch knock a bit louder")
  // From outside (0.3.18; the owner: "very strange and hollow outside the train but sounds better inside", "much too loud it
  // doesn't like trail off in the distance its way louder than everything else"). Measured against the recording, the knock
  // heard from the lineside was a note: nearly all of it the ring at 260 Hz, gone in 15 ms, with 20 to 40 dB less than the
  // recording has from 350 Hz to 3 kHz; and it stood 14 to 18 dB over the rest of the train (11 in the cab), at any distance.
  // The recording's knock is broad and long: about as much in each band from 130 to 350 Hz, 11 dB less by 500 Hz and falling
  // from there to 30 dB less at 8 kHz, each band taking 30 to 130 ms to fall 10 dB. So from outside the blow is now mostly a
  // crash: noise of that shape (frogNoise), dying away in CRASH_FALL; the struck parts under it are softer (OUT) and the ring
  // is broad and no longer leads. One blow is a point of sound, where a train's running noise comes from its whole length:
  // it falls off faster than the train does (by the distance to the power 0.75 more, from 22 m), its bright part first,
  // and is nothing by the report's reach (KNOCK_REACH in src/sound.cpp), where it used to stop at a fifth of its full
  // strength. In the cab nothing is changed. The figures: docs/DATA.md, "The switch knock from outside".
  // Softer and lower (0.3.22; the owner: "the switch sound is a bit loud from outside the train still... it should sound more
  // like heavy carriages hitting them a bit... a little lower... softer"): from outside the blow is now more the weight coming
  // down than a crash. The crash is weaker, a fifth lower (the noise played slower: CRASH_DEEP), without its top (CRASH_TOP, where
  // it had 9 kHz) and comes up in CRASH_RISE where it struck in a thousandth of a second, and dies away a little longer; the
  // struck parts under it are stronger and deeper (OUT, OUT_PITCH, where the cab hears 0.6), and the casting's clank is a fifth.
  // With forceOut (below) the blows stand about 2 dB over the rest of what is heard beside a junction where they stood 16.
  const OUT = 0.27, OUT_PITCH = 0.52, CRASH = 0.07, CRASH_RISE = 0.004, CRASH_FALL = 0.075, CRASH_TOP = 3200, CRASH_DEEP = 0.8, CLANK_OUT = 0.2, KNOCK_NEAR = 22, KNOCK_REACH = 120;
  const knockFar = (d) => Math.pow(KNOCK_NEAR / Math.max(d, KNOCK_NEAR), 0.75) * clamp((KNOCK_REACH - d) / 45, 0, 1);
  let frogBuf = null;
  // a second and a half of noise with the spectrum of the recording's knock, fitted to it band by band (to 1.4 dB on the
  // whole, 3 at worst): a hump at 260 Hz and a broad low part about 135 Hz; of unit loudness
  function frogNoise() {
    if (frogBuf) return frogBuf;
    const sr = ctx.sampleRate, n = Math.floor(sr * 1.5), buf = ctx.createBuffer(1, n, sr), d = buf.getChannelData(0);
    const band = (f0, q) => { const w = 2 * Math.PI * f0 / sr, al = Math.sin(w) / (2 * q), a0 = 1 + al; return { b: al / a0, a1: -2 * Math.cos(w) / a0, a2: (1 - al) / a0, x1: 0, x2: 0, y1: 0, y2: 0 }; };
    const pass = (k, x) => { const y = k.b * (x - k.x2) - k.a1 * k.y1 - k.a2 * k.y2; k.x2 = k.x1; k.x1 = x; k.y2 = k.y1; k.y1 = y; return y; };
    const hump = band(260, 3.6), low = band(135, 0.8), ah = Math.exp(-2 * Math.PI * 6000 / sr), al = Math.exp(-2 * Math.PI * 250 / sr);
    let h = 0, l = 0, e = 0;
    for (let i = 0; i < n; i++) { h = (1 - ah) * pass(hump, Math.random() * 2 - 1) + ah * h; l = (1 - al) * pass(low, Math.random() * 2 - 1) + al * l; d[i] = h + 0.911 * l; e += d[i] * d[i]; }
    const k = 1 / Math.sqrt(e / n); for (let i = 0; i < n; i++) d[i] *= k;
    return frogBuf = buf;
  }
  function frogVoice(dest, full) {
    const blow = jointVoice(dest, full); let ringing = 0, crash = null;
    // the crash: the noise runs on behind a gain that each blow opens (so a blow makes no nodes, as in jointVoice); made
    // when the frog is first heard from outside
    const crashOf = () => {
      const src = ctx.createBufferSource(), g = ctx.createGain(), lid = ctx.createBiquadFilter();
      src.buffer = frogNoise(); src.loop = true; src.playbackRate.value = CRASH_DEEP; g.gain.value = 0; lid.type = 'lowpass'; lid.frequency.value = CRASH_TOP; lid.Q.value = 0.5;
      src.connect(g); g.connect(lid); lid.connect(dest); src.start(0, Math.random() * 1.4);
      return { src, g, lid, fc: CRASH_TOP, at: -1, lv: 0 };
    };
    return { last: 0,
      kill() { blow.kill(); if (crash) { const c = crash; crash = null; c.g.gain.setTargetAtTime(0, ctx.currentTime, 0.05); c.src.stop(ctx.currentTime + 0.6); setTimeout(() => c.lid.disconnect(), 800); } },
      // as a joint's blow; out: heard from outside the train (the lineside, a view of the train, another train's): the crash
      // and the casting's ring with it, which no car's floor or wall lets in
      hit(at, g, v, inside, steel, dop, far, out) {
        // blows that crowd, as over a junction's many crossings, count for less each, by what of those before still rings (they ran together to 1.08 of full scale at Lake and Wells)
        ringing *= Math.exp(-Math.max(at - this.last, 0) / 0.12); { const k = g * g; if (k > 0) g *= Math.sqrt(k / (k + ringing)); ringing += g * g; }
        this.last = at; g *= FROG * (0.9 + 0.2 * Math.random());
        if (!out) { blow.hit(at, g, 0.6 * (0.97 + 0.06 * Math.random()), v, inside, steel, dop, far, false, full ? 4 : 2.3); return; }
        g *= knockFar(far); if (g < 0.004) return;
        blow.hit(at, g * OUT, OUT_PITCH * (0.97 + 0.06 * Math.random()), v, inside, steel, dop, far, false, full ? 1.0 : 0.7, 2.6);
        if (!crash) crash = crashOf();
        const t = Math.max(at, ctx.currentTime + J_LEAD), lv = CRASH * g, c = crash;
        // (a softer blow in the tail of a harder one is covered by it, and leaves it be)
        if (lv > c.lv * Math.exp(-Math.max(t - c.at, 0) / CRASH_FALL)) {
          const fc = CRASH_TOP / (1 + Math.max(far - KNOCK_NEAR, 0) / 40); if (Math.abs(fc - c.fc) > 0.05 * c.fc) { c.fc = fc; c.lid.frequency.setValueAtTime(fc, t); }
          c.g.gain.setTargetAtTime(lv, t, CRASH_RISE); c.g.gain.setTargetAtTime(0, t + 3 * CRASH_RISE, CRASH_FALL); c.at = t; c.lv = lv;
        }
        if (far < 90) strike(dest, 3510 * (0.97 + 0.06 * Math.random()) * dop, 0.54, 1.3, CLANK * CLANK_OUT * g / (1 + far / 30), 0.055, at);
      } };
  }
  // The squeal of wheels on a sharp curve. A truck holds its two axles square, so on a curve its wheels point a little off
  // the rail's line and slide across its head by fits and starts, and a wheel rubbed so rings. It comes on curves under
  // about 200 m radius, at low speed, and from one wheel now and another then: squeaks a fifth of a second to a second long, each
  // at its wheel's own pitch, seldom on a curve that is only just sharp and all but running together round the Loop's
  // corners. It goes with the curve and not with the switch (a train that goes straight over one does not squeal; one that
  // turns off is on a curve). SQUEAKS: the pitches of those in the owner's recording, Hz. (0.3.8; until then one steady tone.)
  const SQUEAKS = [925, 1390, 1390, 2820, 3940, 4460, 4550];
  function squealVoice(dest) {
    const lid = ctx.createBiquadFilter(); lid.type = 'lowpass'; lid.frequency.value = 9000; lid.connect(dest);
    const two = [fm(lid), fm(lid)]; let next = 0, k = 0;
    return {
      // curve: 0 (220 m radius) .. 1 (60 m); v: m/s; gain: for distance
      set(curve, v, inside, gain, dop, now) {
        const how = curve * clamp(v / 2.5, 0, 1) * clamp((9 - v) / 4, 0, 1);
        if (how < 0.02 || now < next) return;
        const s = two[k = 1 - k], f = SQUEAKS[Math.random() * SQUEAKS.length | 0] * (0.97 + 0.06 * Math.random()) * dop, len = 0.2 + (0.2 + 0.6 * how) * Math.random();
        lid.frequency.setValueAtTime(inside ? 1800 : 9000, now);      // (the floor keeps the shrill ones out)
        s.car.frequency.setValueAtTime(f, now); s.mod.frequency.setValueAtTime(2 * f, now); s.dev.gain.setValueAtTime(0.7 * f, now); tgt(s.car.frequency, f * (0.985 + 0.03 * Math.random()), len);
        s.amp.gain.setTargetAtTime((inside ? 0.02 : 0.03) * (0.5 + 0.5 * how) * (0.6 + 0.4 * Math.random()) * gain, now, 0.03); s.amp.gain.setTargetAtTime(0, now + len, 0.04);
        next = now + 0.6 * len + (0.15 + 3 * (1 - how) * (1 - how)) * (0.4 + 1.2 * Math.random());
      },
      kill() { for (const s of two) s.kill(); setTimeout(() => lid.disconnect(), 700); } };
  }
  // A contactor under the floor: the switch's armature home against its stop, and the snap of its contacts. heavy: the
  // line switch, or several dropping out together.
  function clack(dest, gain, at, pitch = 1, heavy = false) {
    if (gain < 0.002) return;
    const t = Math.max(at, ctx.currentTime);
    strike(dest, (heavy ? 74 : 98) * pitch, 1.7, 2.2, gain, heavy ? 0.085 : 0.05, t); strike(dest, (heavy ? 300 : 420) * pitch, 2.3, 1.2, gain * 0.45, 0.02, t);
  }
  // The traction equipment of a 600 V direct-current train: series motors geared to the axles, their current let in through
  // resistance cut out a step at a time by contactors (0.2.14; before it one tone rising with speed, louder with the lever).
  //  - Their note (0.3.8; until then a low hum with the gears dulled under it). Shaped after a recording the owner chose,
  //    made under a train of today with direct-current motors, its speed shown in the picture ("this is more what the DC
  //    motors should sound like"; docs/DATA.md has what was measured). Two families of tones climb with the speed: the
  //    gears', at the rate the teeth meet (GEAR x speed), with four harmonics, and the armatures', the slots passing the
  //    poles, 2.73 times as high, with one. Both are heard through the same iron: a resonance about 800 Hz, 600 to 1000 Hz
  //    wide, and a little of everything below 250 Hz. So a tone swells as it climbs into it and fades as it leaves it: a
  //    growl at a walk, the armatures' singing from 15 mph to 45, the gears' deeper note above. The wheels are not all one
  //    size, so the motors' tones stand a few parts in a thousand apart and beat slowly against one another. Under load
  //    they sing; coasting they are 10 dB down, as in the recording. Its steady tones (its supply is alternating current,
  //    rectified), its noise and its bangs are left out.
  //  - Notching. From rest the resistance goes out in steps as the train gathers speed (automatic acceleration: a step each
  //    time the current falls back), ten of them to full parallel at `base`; each is a clack under the floor and a fresh
  //    surge of current, heard as the growl swelling and easing. The lever's position limits how far it goes (switching,
  //    series, parallel). Power put on at speed runs the steps up quickly. Shut off, the switches drop out together: one
  //    heavier clunk.
  //  - Above `base` the motors take less current as they turn faster, and the gears' note is more of speed than of load.
  //  - There is no electronic whine and no mains hum in such equipment, and nothing here is noise: every part is a tone or
  //    a struck tone, low-passed (no hiss).
  //  - Each is heard from where it is (0.3.9; the owner: "shouldnt the sound come from each car on the long trains? and from
  //    each motor position on the electroliner?"): a pair of tones, gears' and armatures', for every motor truck of an
  //    Electroliner, every motor car, or the locomotive, at its own distance, side and Doppler shift, so that a long train
  //    goes by car after car. (src/sound.cpp says where they are, and which cars have none.) Until then three pairs for the
  //    driven train and two for any other sounded from one place. Within the driven train they are together as loud as one
  //    whole train was, the nearest most; from outside each is CAR of what a whole train was, by its own distance.
  // ASSUMED: ten steps, the speeds of full parallel (13 m/s Electroliner, 11.5 the steel coaches, 9 the 'L' cars), the
  // series position at half of it; that the North Shore's motors sang as those of the recording do.
  const TURN = [1, 1.0029, 0.9984, 1.0051, 0.9957, 1.0016, 0.9971, 1.0042];      // how much faster each place's wheels turn than the first's
  const CAR = 0.62, OTHER = 1.34;                // (OTHER: another train's against the driven one's from outside, as it was)
  const QUIET = 0.71;                            // all of it 3 dB down since 0.3.9 (the owner: "make the motor sound a bit quieter")
  // The places a train is heard from in this frame, out of the report: which, how loud, how far to the side, its Doppler factor.
  // d, x, dop, cars: for one whose places the report does not tell (far off, or crowded out by nearer trains), and for every
  // other train on a phone: one place for all of it, as loud as its motor cars together.
  const spots = { n: 0, k: new Int32Array(16), w: new Float32Array(16), x: new Float32Array(16), dop: new Float32Array(16) };
  function placesOf(h, id, inside, ref, reach, d, x, dop, cars) {
    const all = id && small ? 0 : h[MOTORS] | 0; let n = 0, sum = 0;
    for (let i = 0; i < all && n < 16; i++) {
      const q = MOTORS + 1 + MOTOR_W * i; if (h[q] !== id) continue;
      const w = h[q + 5] * (inside ? Math.min(1, 1.5 / (1 + h[q + 2] / 6)) : CAR * (id ? OTHER : 1) * distGain(h[q + 2], ref, reach));
      spots.k[n] = h[q + 1]; spots.w[n] = w; spots.x[n] = h[q + 3]; spots.dop[n] = h[q + 4]; sum += w * w; n++;
    }
    if (inside && n) { const k = 1 / Math.sqrt(sum); for (let i = 0; i < n; i++) spots.w[i] *= k; }
    while (small && n > 3) { let l = 0; for (let i = 1; i < n; i++) if (spots.w[i] < spots.w[l]) l = i; n--; spots.k[l] = spots.k[n]; spots.w[l] = spots.w[n]; spots.x[l] = spots.x[n]; spots.dop[l] = spots.dop[n]; }      // (a phone: the three loudest)
    if (!n && cars) { spots.k[0] = 63; spots.w[0] = CAR * OTHER * Math.sqrt(cars) * distGain(d, ref, reach); spots.x[0] = x; spots.dop[0] = dop; n = 1; }
    spots.n = n;
  }
  // dest: where its contactors and its low hum go, placed with the train; out: where the tones go, each placed for itself
  function motorVoice(dest, out) {
    const flt = (type, f, q) => { const n = ctx.createBiquadFilter(); n.type = type; n.frequency.value = f; n.Q.value = q; return n; }, amp = (g, to) => { const n = ctx.createGain(); n.gain.value = g; if (to) n.connect(to); return n; };
    const sing = amp(0, out), lid = flt('lowpass', 1400, 0.7), ring = flt('bandpass', 800, 2.2), low = flt('lowpass', 230, 0.6), src = amp(1, ring);
    ring.connect(lid); lid.connect(sing); src.connect(low); low.connect(amp(0.45, sing));
    // a place: its gears' tone and its armatures', to its own side, then with the others' through the iron
    const places = new Map(); let frame = 0;
    const tone = (w, f, to) => { const o = ctx.createOscillator(); o.setPeriodicWave(w); o.frequency.value = f; o.connect(to); o.start(); return o; };
    const make = (k, f, x) => {
      const turn = TURN[k & 7], pan = ctx.createStereoPanner(), g = amp(0, pan), s = amp(0, pan); pan.pan.value = x; pan.connect(src);
      const p = { turn, pan, g, s, og: tone(waves[0], f * turn, g), os: tone(waves[1], f * turn * ARMATURE, s), at: 0 }; places.set(k, p); return p;
    };
    const stop = (p) => { const t = ctx.currentTime; for (const a of [p.g, p.s]) a.gain.setTargetAtTime(0, t, 0.06); for (const o of [p.og, p.os]) o.stop(t + 0.5); p.og.onended = () => p.pan.disconnect(); };
    const hum = fm(dest);
    let notch = 0, at = 0, surge = 0, pos = 0;
    const UP = [0.06, 0.32, 0.62], DOWN = [0.02, 0.26, 0.56];      // the lever's positions, with some slack so that a lever held near one does not chatter
    return {
      // v: m/s; pw: the power called for, 0..1; kind: 0 Electroliner, 1 steel coaches, 2 'L' cars; gain: its contactors' and hum's,
      // for distance; dop: their Doppler factor; the tones' places are in `spots` (placesOf, before)
      // told: its unit switches are heard from the controller's own points (switchVoice): none of the clacks here
      set(v, pw, kind, inside, gain, dop, now, dt, told) {
        gain *= QUIET;
        const base = kind === 2 ? 9 : kind === 1 ? 11.5 : 13, N = 10, step = base / N;
        while (pos < 3 && pw > UP[pos]) pos++;
        while (pos > 0 && pw < DOWN[pos - 1]) pos--;
        const top = [0, 3, 5, N][pos];
        const want = Math.min(top, 1 + Math.floor(v / step));
        if (want < notch) {
          if (want === 0 && !told) clack(dest, gain * (inside ? 0.075 : 0.11), now, 0.8 * dop, true);
          notch = want; at = now + 0.4;
        } else if (want > notch && now >= at) {
          notch++; surge = 1; at = now + (want - notch >= 2 ? 0.3 : 0.5);
          if (!told) clack(dest, gain * (inside ? 0.05 : 0.08), now, dop * (0.94 + 0.12 * Math.random()), notch === 1);
          if (notch === 6 && !told) clack(dest, gain * (inside ? 0.05 : 0.08), now + 0.13, dop * 0.9, true);      // series to parallel: two together
        }
        surge *= Math.exp(-dt / 0.7);
        const drive = notch > 0 ? pw * (0.85 + 0.3 * surge) : 0, eff = drive * (v < base ? 1 : Math.pow(base / v, 0.6));
        const roll = clamp(v / 3, 0, 1), type = kind === 2 ? 1.25 : kind === 1 ? 1.1 : 1;
        // The same note inside and out, a little duller through the floor. Its level was set by measure (docs/DATA.md): with
        // the hum that is left under it, as loud as the motors were before it, and a little less from 50 mph on. (At a walk
        // the tones lie below what the iron rings at: more of them, for the growl.)
        tgt(lid.frequency, inside ? 1250 : 1500, 0.2);
        frame++;
        for (let i = 0; i < spots.n; i++) {
          const f = Math.max(GEAR * v * spots.dop[i], 1), x = clamp(spots.x[i], -1, 1) * 0.9, p = places.get(spots.k[i]) || make(spots.k[i], f, x); p.at = frame;
          tgt(p.og.frequency, f * p.turn, 0.05); tgt(p.os.frequency, f * p.turn * ARMATURE, 0.05); tgt(p.pan.pan, x, 0.08);
          tgt(p.g.gain, spots.w[i] * (0.3 + 0.7 * drive), 0.08); tgt(p.s.gain, spots.w[i] * drive, 0.08);      // (no current, no field: the armatures are silent, the gears run on)
        }
        if (places.size > spots.n) for (const [k, p] of places) if (p.at !== frame) { stop(p); places.delete(k); }      // (behind now, or told as one with the rest)
        tgt(sing.gain, 0.0597 * QUIET * (0.88 + 3.2 * clamp((6 - v) / 4, 0, 1) + 0.5 * clamp(1 - Math.abs(v - 26) / 9, 0, 1)) * roll * (inside ? 1 : 1.7) * type, 0.08);
        hum.set((6.1 * v + 34) * dop, 0.5, 1 + 3.5 * drive, (0.4 + 0.3 * clamp((6 - v) / 4, 0, 1)) * (inside ? 0.6 : 1) * (0.13 * drive * clamp(v / 1.2 + 0.25, 0, 1) + 0.012 * roll) * gain, 0.08);
      },
      kill() { sing.gain.setTargetAtTime(0, ctx.currentTime, 0.05); for (const p of places.values()) stop(p); places.clear(); hum.kill(); setTimeout(() => sing.disconnect(), 700); } };
  }
  // The unit switches of the driven train (after 0.3.26): the contactors under the floor that the controller works, each closed
  // by air let in behind a piston and opened by a spring. The simulator tells each change of the motors' circuit (src/sound.cpp,
  // "the unit switches and the brake's air"): one switch for a point, several together for the first point and for a change of
  // grouping, all of them open at once when the controller is thrown off, and the line breaker. Until now the driven train's
  // clacks came as every other train's still do, by its speed (motorVoice, "Notching").
  // Shaped after the one clear bang of the recording the motors were shaped after (docs/DATA.md, "The controller's and the brake
  // valve's sounds"): it is there within a hundredth of a second, most of it from 350 Hz to 1.4 kHz, 10 dB down in 0.11 s and gone
  // in 0.3; a hiss above 2 kHz comes 0.04 s before it (taken for the valve's air); and its loudest tenth of a second is as loud as
  // that train is at speed. So a blow is noise in that band behind a gain that the blow opens (no nodes made for it), the
  // puff of air before it, and under it the armature's thump as the clacks always had it (clack). The arc of the current broken
  // is a shorter, brighter crack with it. In the cab all of it comes through the floor. SW: for each weight the blow's strength,
  // the time it dies away in, the thump's strength and pitch, a second blow so long after (0: none). ASSUMED: all four against
  // one another; that a point within a grouping is one light blow of a quarter of the bang's length.
  const SW = [null, [0.5, 0.028, 0.5, 1, 0], [0.5, 0.034, 0.75, 0.9, 0.085], [0.58, 0.045, 1, 0.8, 0], [0.82, 0.095, 1.7, 0.62, 0]];
  const SWITCH_LOUD = 0.26, SWITCH_THUMP = 0.1, SWITCH_OUT = 0.7;      // (OUT: from outside against the cab's, before the distance)
  function switchVoice(dest) {
    const lid = ctx.createBiquadFilter(); lid.type = 'lowpass'; lid.frequency.value = 1700; lid.Q.value = 0.5; lid.connect(dest);
    const blow = noiseVoice(lid, 'bandpass', 950, 0.7), snap = noiseVoice(lid, 'bandpass', 1900, 1.2), air = noiseVoice(lid, 'highpass', 2400, 0.7);
    let cut = 1700, last = 0, ringing = 0;
    const open = (p, level, t, rise, fall) => { p.g.gain.setTargetAtTime(level, t, rise); p.g.gain.setTargetAtTime(0, t + 3 * rise, fall); };
    return {
      // at: when; how: its weight (SND_SW_*: 1 one switch .. 4 the line breaker); arc: the current broken (1: the current the points
      // are taken at; 0: the switch closed); gain: how loud; dop: Doppler
      hit(at, how, arc, gain, inside, dop) {
        const k = SW[how]; if (!k || gain < 0.002) return;
        const t = Math.max(at, ctx.currentTime) + 0.045;      // (the air goes in first)
        const c = inside ? 1700 : 5200; if (c !== cut) { cut = c; lid.frequency.setValueAtTime(c, ctx.currentTime); }
        // blows that crowd, as when the lever is eased off through the points, count for less each (as the frogs' do)
        ringing *= Math.exp(-Math.max(t - last, 0) / 0.25); let g = k[0] * (how === 1 && arc > 0 ? 0.6 : 1);      // (a switch let go by its spring: lighter than one driven home)
        { const e = g * g; g *= Math.sqrt(e / (e + ringing)); ringing += e; } last = t;
        g *= gain * (inside ? 1 : SWITCH_OUT) * (0.9 + 0.2 * Math.random());
        const p = dop * (0.93 + 0.14 * Math.random());
        blow.flt.frequency.setValueAtTime(950 * p, t - 0.04);
        open(air, 0.2 * SWITCH_LOUD * g, t - 0.04, 0.004, 0.016);
        open(blow, SWITCH_LOUD * g, t, 0.0015, k[1]); if (k[4]) open(blow, SWITCH_LOUD * g * 0.8, t + k[4], 0.0015, k[1]);
        clack(lid, SWITCH_THUMP * g * k[2] / k[0], t, k[3] * p, how > 1); if (k[4]) clack(lid, SWITCH_THUMP * g * 0.8 * k[2] / k[0], t + k[4], 0.9 * k[3] * p, true);
        if (arc > 0 && how >= 3) { const a = SWITCH_LOUD * g * clamp(arc, 0, 2) / k[0]; open(snap, 0.6 * a, t + 0.004, 0.001, 0.012); open(air, 0.4 * a, t + 0.004, 0.001, 0.03 + 0.03 * (how - 3)); }
      } };
  }
  // The brake's air in the driven train (after 0.3.26; until then one hiss at 3.4 kHz for air let in or out alike, by how fast the
  // brake changed). The simulator tells how fast the brake cylinder fills and empties (src/sound.cpp):
  //  - filling: a hiss that is there at once and stops at once, louder and a little higher the faster the air goes in. In the
  //    owner's recording from the cab of 801-802 three steady hisses (3:15 to 3:21 of it, 1.1 to 1.6 s each, begun and ended within
  //    a tenth of a second) are taken for the brake valve letting air in: most of it in the octave about 2 kHz, 6 dB less in the
  //    one below and 9 in the one above.
  //  - emptying: a lower, broader blow that falls with the pressure left in the cylinder and dies away after it, and at its start
  //    the valve's own short spit of air: the recording has thirteen sharp blasts, 0.2 to 0.35 s each, as much in every octave from
  //    250 Hz to 8 kHz, taken for the valve's exhaust as its handle is moved.
  //  - an emergency application: one sharp, loud blow of that air, there in a hundredth of a second and dying away in a second.
  // ASSUMED: which of the recording's sounds are the brake's (nobody has listened: told by their spectra alone), the exhaust's
  // pitch and its dying away, and every level: all of it is kept well under what the recording has (docs/DATA.md).
  const AIR_LOUD = 0.062, AIR_EXHAUST = 0.07, AIR_SPIT = 0.03, AIR_EMERGENCY = 0.1, AIR_OUTSIDE = 0.6;
  function airVoice(dest) {
    const low = ctx.createBiquadFilter(); low.type = 'lowpass'; low.frequency.value = 2600; low.Q.value = 0.5; low.connect(dest);
    const into = noiseVoice(dest, 'bandpass', 2000, 1.1), out = noiseVoice(low, 'bandpass', 1200, 0.6), spit = noiseVoice(dest, 'bandpass', 1400, 0.35);
    let was = 0, em = null, spat = 0;
    return {
      // fill, empty: full service applications a second; cyl: the brake cylinder, 0 to 1; emergency: the emergency brake is on
      set(fill, empty, cyl, emergency, inside, now) {
        const k = inside ? 1 : AIR_OUTSIDE, f = clamp(fill / 0.7, 0, 1.5), e = clamp(empty / 0.55, 0, 1.5), p = Math.sqrt(clamp(cyl, 0, 1));
        tgt(into.g.gain, AIR_LOUD * k * Math.pow(f, 0.7), 0.03); tgt(into.flt.frequency, 1800 + 400 * f, 0.1);
        tgt(out.g.gain, AIR_EXHAUST * k * Math.pow(e, 0.7) * (0.25 + 0.75 * p), e > 0.02 ? 0.04 : 0.3); tgt(out.flt.frequency, 650 + 550 * p, 0.15);
        if (e > 0.1 && was <= 0.1 && now > spat) { spat = now + 0.3; spit.g.gain.setTargetAtTime(AIR_SPIT * k * (0.5 + 0.5 * p), now, 0.004); spit.g.gain.setTargetAtTime(0, now + 0.03, 0.06); }
        if (emergency && em === false) { spat = now + 1.5; spit.g.gain.setTargetAtTime(AIR_EMERGENCY * k, now, 0.004); spit.g.gain.setTargetAtTime(0, now + 0.12, 0.3); }
        was = e; em = emergency;
      } };
  }
  // The air compressor under a car's floor, which fills the reservoir the brakes and the horn draw on: two cylinders that take turns
  // on one crank, a motor geared to it (0.3.13; until then a row of equal hard blows, "a quiet machinegun"). Shaped after a recording
  // the owner sent, made in the cab of Electroliner 801-802 at a stand ("a lower sound not a thudding more of a wisha-wack"; docs/DATA.md has
  // what was measured): 7.34 strokes a second, two and two alike, the first a long rush of air about 300 Hz, the second a short one
  // about 420 with a snap to it, a soft push at 50 Hz under each. PUMP: for each band of pitch, one turn of the crank in 32 steps,
  // so many times 1.5 dB under the loudest ('0' to '9', then 'a' to 'l'). It is noise in those bands and three tones that keep step with
  // the crank (the push, and one each of the motor and the gears), made once, sixteen turns that run round; faster or slower, all of it goes together.
  const PUMP = [
    [40, 80, '45421133345554443311111355543233'], [80, 125, '45544445555555555433333355555443'], [125, 177, '44555565577666544455554445566655'],
    [177, 250, '77668887888778876557877779999a98'], [250, 354, '6554333579aabbba8777776789aaa987'], [354, 500, 'a889bccbbbccdc975579a999abccdeec'],
    [500, 707, 'geeffhhhhiiijlligedeeeefgiihhiji'], [707, 2000, 'qppopprrqpqrrrqpommnnoonnnoprssr'], [3000, 6000, 'ihhhjkkkklnnmmljgffgghhhijkllllk']];
  const PUMP_RATE = 22050, PUMP_TURN = 6008, PUMP_TURNS = 16;      // (samples a second, in a turn; 0.2725 s)
  let pumpBuf = null;
  async function pumpMake() {
    const OC = window.OfflineAudioContext || window.webkitOfflineAudioContext, len = PUMP_TURN * PUMP_TURNS, T = PUMP_TURN / PUMP_RATE, oc = new OC(1, 2 * len, PUMP_RATE);
    const nb = oc.createBuffer(1, len, PUMP_RATE), nd = nb.getChannelData(0); for (let i = 0; i < len; i++) nd[i] = Math.random() * 2 - 1;
    const src = oc.createBufferSource(); src.buffer = nb; src.loop = true; src.start();
    const hit = Array.from({ length: 2 * PUMP_TURNS }, () => 0.88 + 0.24 * Math.random());      // (no two strokes quite alike)
    const shaped = (from, steps, level) => {      // `from` through the band's rise and fall, to be `level` where the table has 0
      const c = new Float32Array(64 * PUMP_TURNS + 1), g = oc.createGain();
      for (let i = 0; i < c.length; i++) c[i] = level * Math.pow(10, -0.075 * parseInt(steps[i % 32], 36)) * hit[(i % (32 * PUMP_TURNS)) / 16 | 0];
      g.gain.setValueCurveAtTime(c, 0, 2 * len / PUMP_RATE); from.connect(g); g.connect(oc.destination);
    };
    const tone = (turns, steps, level) => { const o = oc.createOscillator(); o.frequency.value = turns / T; o.start(); shaped(o, steps, level * Math.SQRT2); };
    PUMP.forEach(([lo, hi, steps], k) => {
      const f = Math.sqrt(lo * hi), a = oc.createBiquadFilter(), b = oc.createBiquadFilter(); a.type = b.type = 'bandpass'; a.frequency.value = b.frequency.value = f; a.Q.value = b.Q.value = 1.1 * f / (hi - lo); src.connect(a); a.connect(b);
      const w = Math.sqrt((1 / 3) / (PUMP_RATE / 2) * (hi - lo) / 1.1 * Math.PI / 4);      // (as strong as such noise comes through the two filters)
      shaped(b, steps, 0.1 * (k === 0 ? 0.74 : 1) / w);
      if (k === 0) tone(14, steps, 0.067); if (k === 3) tone(50, steps, 0.042); if (k === 5) tone(119, steps, 0.028);
    });
    const all = await oc.startRendering(), out = ctx.createBuffer(1, len, PUMP_RATE); out.getChannelData(0).set(all.getChannelData(0).subarray(len)); pumpBuf = out;      // (the second time round, when the filters have settled: so it closes on itself)
  }
  // Its governor cuts it in when the reservoir has fallen to 85 lb and out at 100: the recorded run took 33 s. Each full brake application
  // draws 7 lb, the horn 1.2 a second, and 3 a minute leak away, so that at a stand it is heard after most stops and then every five minutes or so
  // (ASSUMED, all but the 33 s). Every car has its own ("each one turns off and on independently"); the nearest is heard.
  const PUMP_LOUD = 0.2;      // (in the cab at a stand: some 8 dB under the running noise at 5 mph. 0.14 until 0.3.22; the owner, 29 December 2026: "make the compressor a little bit louder too": 3 dB)
  const AIR_IN = 85, AIR_OUT = 100, AIR_FILL = 0.45, AIR_LEAK = 0.05, AIR_STOP = 7, AIR_HORN = 1.2;
  function pumpVoice(dest) {
    const out = ctx.createGain(); out.gain.value = 0; out.connect(dest); let s = null, r = 1, air = AIR_IN + 3 * Math.random(), on = false, own = 0.975 + 0.05 * Math.random();
    return {
      // used: the air drawn since the last frame, lb; kind: 0 Electroliner, else a car whose compressor turns 179 a minute against 220 (type D-3-F); gain: how loud, 0: out of hearing
      // run: for the driven train, whether its compressor runs (SND_PUMP: its reservoir and governor are the simulator's, which the cab's gauge shows); else by this voice's own
      set(used, kind, gain, dop, now, dt, run) {
        if (run !== undefined) on = run;
        else { air = Math.max(air - used - AIR_LEAK * dt + (on ? AIR_FILL * dt : 0), 60); if (air < AIR_IN) on = true; else if (air > AIR_OUT) on = false; }
        const want = on && gain > 0.0005 && pumpBuf; r = own * (kind ? 0.814 : 1) * dop;
        if (want && !s) {      // the motor takes hold: a thump, and up to speed within two or three strokes
          s = ctx.createBufferSource(); s.buffer = pumpBuf; s.loop = true; s.connect(out); s.playbackRate.setValueAtTime(0.35 * r, now); s.playbackRate.linearRampToValueAtTime(r, now + 0.35); s.start(now, Math.random() * pumpBuf.duration); s.up = now + 0.4;
          strike(out, 50, 1, 0.3, 0.2, 0.16, now);
        } else if (!want && s) { const t = now, o = s; s = null; o.playbackRate.cancelScheduledValues(t); o.playbackRate.setTargetAtTime(0.25 * r, t, 0.15); o.stop(t + 0.7); o.onended = () => o.disconnect(); }
        else if (s && now > s.up) tgt(s.playbackRate, r, 0.1);
        tgt(out.gain, want ? gain : 0, want ? 0.04 : 0.12);
      },
      kill() { out.gain.setTargetAtTime(0, ctx.currentTime, 0.05); if (s) s.stop(ctx.currentTime + 0.4); setTimeout(() => out.disconnect(), 600); } };
  }
  function noiseVoice(dest, type, f, q) {
    const s = noiseSrc(), flt = ctx.createBiquadFilter(), g = ctx.createGain();
    flt.type = type; flt.frequency.value = f; flt.Q.value = q; g.gain.value = 0; s.connect(flt); flt.connect(g); g.connect(dest);
    return { s, flt, g, kill() { g.gain.setTargetAtTime(0, ctx.currentTime, 0.05); s.stop(ctx.currentTime + 0.4); setTimeout(() => g.disconnect(), 600); } };
  }
  // A horn or a whistle, held while it is blown. kind 0: the Electroliner's air horn; 1: a steel coach's air whistle; 2: an 'L'
  // car's, shriller. (ASSUMED pitches for 1 and 2: neither was measured from a recording.)
  // The Electroliner's (0.3.23) is after the owner's recording from the cab of 801-802 (blasts at 4:35 and 5:22 of it): one note,
  // 156 to 159 Hz, with its second harmonic all but as strong and the third to fifth 8, 11 and 17 dB down, the rest 22 to 30 dB
  // down as far as they were followed (HORN_PARTS: each harmonic's strength). Until 0.3.22 it was two FM notes a minor third apart at
  // 311 and 370 Hz, ASSUMED. As loud as that was by the A-weighted measure (docs/DATA.md).
  const HORN_PARTS = [1, 0.79, 0.40, 0.28, 0.14, 0.04, 0.07, 0.08, 0.06, 0.10, 0.07, 0.06, 0.08, 0.06, 0.05, 0.04, 0.03, 0.04, 0.03, 0.03], HORN_HZ = 157, HORN_LOUD = 0.75;
  let hornWave = null;
  function hornVoice(dest) {
    return { a: fm(dest), b: fm(dest), air: noiseVoice(dest, 'bandpass', 600, 2.5), on: false, wave: false,
      set(blow, kind, dop, gain) {
        const f = (kind === 0 ? HORN_HZ : kind === 1 ? 587 : 784) * dop, g = blow ? gain : 0;
        if ((kind === 0) !== this.wave) { this.wave = kind === 0; if (this.wave) this.a.car.setPeriodicWave(hornWave); else this.a.car.type = 'sine'; }
        if (blow && !this.on) { this.a.car.frequency.setValueAtTime(f * 0.93, ctx.currentTime); this.b.car.frequency.setValueAtTime(f * 1.1, ctx.currentTime); }      // the note comes up as the air does
        this.on = blow;
        if (kind === 0) { this.a.set(f, 1, 0, g * HORN_LOUD, 0.04); this.b.set(f * 1.189, 1, 0, 0, 0.04); tgt(this.air.g.gain, g * 0.05, 0.04); }
        else { this.a.set(f, 1, 0.35, g * 0.42, 0.035); this.b.set(f * 1.498, 2, 0.2, g * 0.16, 0.035); tgt(this.air.g.gain, g * 0.5, 0.04); }
        tgt(this.air.flt.frequency, f * (kind === 0 ? 6 : 1.02), 0.05);
      },
      kill() { this.a.kill(); this.b.kill(); this.air.kill(); } };
  }
  // The bell (0.3.23): a gong under the floor with an air ringer, which strikes for as long as its valve is held open. After the
  // same recording (5:31 of it): about eight strokes in a second, 0.07 to 0.23 s apart and no two gaps alike, and the gong ringing
  // away for a second after the last; its partials 1114, 1669, 2272, 2923, 3607 and 4344 Hz, 13, 15, 3, 8, 7 and 15 dB under a
  // thump at 75 Hz (GONG: Hz, strength, and the time in which it falls to a third). Six tones that sound on, struck again at each
  // stroke. Until 0.3.22: a struck FM voice at 520 Hz every 0.46 s, turned on and off by the key, ASSUMED. Every North Shore
  // train has this one now (ASSUMED for all but the Electroliner).
  const GONG = [[1114, 0.22, 0.26], [1669, 0.18, 0.24], [2272, 0.71, 0.24], [2923, 0.40, 0.20], [3607, 0.45, 0.16], [4344, 0.18, 0.11]], BELL_LOUD = 0.075;
  function bellVoice(dest) {
    const out = ctx.createGain(); out.gain.value = BELL_LOUD; out.connect(dest);
    const parts = GONG.map(([f, a, fall]) => { const o = ctx.createOscillator(), g = ctx.createGain(); o.frequency.value = f; g.gain.value = 0; o.connect(g); g.connect(out); o.start(); return { g, a, fall }; });
    return {
      hit(at) {
        const t = Math.max(at, ctx.currentTime), hard = 0.7 + 0.6 * Math.random();
        for (const p of parts) { p.g.gain.cancelScheduledValues(t); p.g.gain.setTargetAtTime(p.a * hard * (0.85 + 0.3 * Math.random()), t, 0.0012); p.g.gain.setTargetAtTime(0, t + 0.006, p.fall); }
        strike(dest, 75, 1, 0.4, BELL_LOUD * 1.2 * hard, 0.06, t);
      } };
  }
  // The signal's buzzer in the Electroliner's cab, sounded by the push button lettered SIGNAL for as long as it is held (0.3.23).
  // After the same recording (1:27 of it: three pushes, 0.86, 0.37 and 0.41 s): an armature that strikes 63.2 times a second, a
  // rattle of that note's harmonics, the strongest about 565, 950 and 1330 Hz (BUZZ_PARTS: each harmonic's strength, the first held
  // down, since what the recording has at 65 Hz may be more than the buzzer's), and a little noise with it. In the recording it
  // is some 14 dB under the horn.
  const BUZZ_PARTS = [0.5, 0.06, 0.08, 0.2, 0.28, 0.28, 0.22, 0.18, 0.3, 0.12, 0.22, 0.1, 0.1, 0.14, 0.35, 0.14, 0.25, 0.28, 0.16, 0.25, 0.47, 0.28, 0.12, 0.25, 0.22, 0.1, 0.08, 0.08, 0.1, 0.2, 0.08, 0.06], BUZZ_HZ = 63.2, BUZZ_LOUD = 0.045;
  let buzzWave = null;
  function buzzVoice(dest) {
    const out = ctx.createGain(); out.gain.value = 0; out.connect(dest);
    const o = ctx.createOscillator(); o.setPeriodicWave(buzzWave); o.frequency.value = BUZZ_HZ; o.connect(out);
    const shake = noiseSrc(), low = ctx.createBiquadFilter(), dev = ctx.createGain(); low.type = 'lowpass'; low.frequency.value = 40; dev.gain.value = 6; shake.connect(low); low.connect(dev); dev.connect(o.frequency);      // (never quite steady)
    const n = noiseSrc(), band = ctx.createBiquadFilter(), ng = ctx.createGain(); band.type = 'bandpass'; band.frequency.value = 1700; band.Q.value = 0.6; ng.gain.value = 0.22; n.connect(band); band.connect(ng); ng.connect(out);
    o.start();
    return { set(on) { tgt(out.gain, on ? BUZZ_LOUD : 0, on ? 0.004 : 0.012); } };
  }
  // The cab's fan, by its toggle (0.3.23): the air it moves and the beat of its four blades, coming up and running down with it.
  // ASSUMED throughout: no recording of it.
  function fanVoice(dest) {
    const air = noiseVoice(dest, 'bandpass', 500, 0.7), beat = fm(dest);
    return { set(spin) { tgt(air.g.gain, 0.022 * spin * spin, 0.1); tgt(air.flt.frequency, 260 + 340 * spin, 0.1); beat.set(Math.max(68 * spin, 1), 2, 0.6, 0.010 * spin * spin, 0.1); } };
  }
  const distGain = (d, ref, reach) => Math.pow(ref / (ref + d), 1.25) * clamp((reach - d) / (reach * 0.3), 0, 1);
  // a crossing's bell, a siren: as loud near by, but dying away faster with distance (they carried half a mile)
  const farGain = (d, ref, reach, fall) => distGain(d, ref, reach) * Math.exp(-Math.max(d - 25, 0) / fall);

  let offline = false;
  function start(given) {
    if (ctx) { if (ctx.state === 'suspended' && !offline) ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext; if (!AC && !given) return;
    ctx = given || new AC(); offline = !!given;
    if (ElSound.panning) panning = ElSound.panning;             // (set beforehand: 'HRTF', 'equalpower' or 'stereo')
    else { try { if (matchMedia('(pointer: coarse)').matches) panning = 'stereo'; } catch (e) {} }
    const len = ctx.sampleRate * 2; noiseBuf = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = noiseBuf.getChannelData(0); for (let i = 0; i < len; i++) d[i] = Math.random() * 2 - 1;
    // (the motors' tones, their partials' strengths as measured: 0, -9, -12, -11 and -12 dB the gears', -3 and -13 the armatures')
    waves = [[0.64, 0.22, 0.16, 0.19, 0.16], [0.47, 0.15]].map((a) => ctx.createPeriodicWave(new Float32Array(a.length + 1), new Float32Array([0, ...a]), { disableNormalization: true }));
    oneBuf = ctx.createBuffer(1, 4096, ctx.sampleRate); oneBuf.getChannelData(0).fill(1);      // (the joints' exciter: jointVoice)
    hornWave = ctx.createPeriodicWave(new Float32Array(HORN_PARTS.length + 1), new Float32Array([0, ...HORN_PARTS]), { disableNormalization: true });
    buzzWave = ctx.createPeriodicWave(new Float32Array(BUZZ_PARTS.length + 1), new Float32Array([0, ...BUZZ_PARTS]), { disableNormalization: true });
    pumpMake().catch(() => {});
    try { small = matchMedia('(pointer: coarse)').matches; } catch (e) {}      // a phone or tablet: taken to be heard through its own small loudspeaker (ASSUMED)
    const comp = ctx.createDynamicsCompressor(); comp.threshold.value = -14; comp.ratio.value = 6;
    out = ctx.createGain(); out.gain.value = vol; out.connect(ctx.destination);      // the main volume, after everything
    master = ctx.createGain(); master.gain.value = 0; master.connect(comp); comp.connect(out);
    // What is not the simulator's own sound comes in here (the title screen's music, web/title_music.js): the master is
    // shut while the simulator is paused or its menu is open, and before there is a run at all; this is shut by the
    // sound switch alone (toggle, below), at once, with no frame of the simulator needed to do it.
    music = ctx.createGain(); music.gain.value = on ? musicVol : 0; music.connect(comp);
    cabin = ctx.createBiquadFilter(); cabin.type = 'lowpass'; cabin.frequency.value = 18000; cabin.connect(master);     // what is outside, heard through the car's body when the ear is inside
    outBus = ctx.createGain(); outBus.connect(cabin);
    // the driven train: from inside it, heard all round (straight to the master, not placed); from outside, placed where it is
    ownPan = placer(0.8); ownPan.connect(master); ownBus = ctx.createGain();
    ownNear = ctx.createGain(); ownFar = ctx.createGain(); ownNear.gain.value = Math.SQRT1_2; ownFar.gain.value = 0;      // (SQRT1_2: as loud as the centred panner gave it)
    ownBus.connect(ownNear); ownNear.connect(master); ownBus.connect(ownFar); ownFar.connect(ownPan);
    own = { motor: motorVoice(ownBus, master), squeal: fm(ownBus), flange: squealVoice(ownBus),
            rumble: rumbleVoice(ownBus), roll: noiseVoice(ownBus, 'lowpass', 200, 0.5), deck: noiseVoice((() => { const l = ctx.createBiquadFilter(); l.type = 'lowpass'; l.frequency.value = 900; l.Q.value = 0.6; l.connect(ownBus); return l; })(), 'bandpass', 110, 3), wind: noiseVoice(ownBus, 'highpass', 1800, 0.5),
            grind: noiseVoice(ownBus, 'bandpass', 620, 1.2), hiss: noiseVoice(ownBus, 'bandpass', 3400, 0.8),
            horn: hornVoice(ownBus), joint: jointVoice(ownBus, true), pump: pumpVoice(ownBus), bell: bellVoice(ownBus), buzz: buzzVoice(ownBus), fan: fanVoice(ownBus), sw: switchVoice(ownBus), air: airVoice(ownBus), points: -1, run: 0, brake: 0, bellAt: 0 };
    ElSound.ctx = ctx; ElSound.master = master; ElSound.music = music; ElSound.panning = panning;
  }

  // one frame: h is the simulator's SND_* floats
  function update(h, paused) {
    if (!ctx || (ctx.state !== 'running' && !offline)) return;
    const now = ctx.currentTime, dt = clamp(now - lastT, 0, 0.1); lastT = now;
    tgt(master.gain, on && !paused ? 0.8 : 0, 0.08);
    if (paused) return;
    const v = h[SPEED], pw = h[POWER], br = h[BRAKE], inside = h[INSIDE] > 0.5, kind = h[KIND] | 0, steel = h[BRIDGE];
    const og = inside ? 1 : distGain(h[OWN_DIST], 14, 900);
    tgt(ownBus.gain, og, 0.1); tgt(ownNear.gain, inside ? Math.SQRT1_2 : 0, 0.1); tgt(ownFar.gain, inside ? 0 : 1, 0.1);
    if (!inside) ownPan.aim(h[OWN_PAN], h[OWN_UP] || 0, h[OWN_BACK] || 0, own.inside !== false);      // (out of the car: straight where it is)
    own.inside = inside;
    tgt(cabin.frequency, inside ? 1500 : 18000, 0.15); tgt(outBus.gain, inside ? 0.55 : 1, 0.15);
    // traction motors and gears: the pitch is the speed, the loudness and the edge are the power taken
    const roll = clamp(v / 3, 0, 1);
    placesOf(h, 0, inside, 14, 900, 0, 0, 1, 0);
    // (its unit switches: each change of the motors' circuit as the controller made it, where the report has them: switchVoice)
    const told = h.length > CYL_OUT, points = told ? h[POINTS] | 0 : -1;
    own.motor.set(v, h[EMERGENCY] > 0.5 ? 0 : pw, kind, inside, 1, 1, now, dt, points >= 0);
    if (points >= 0 && own.points >= 0 && points !== own.points) {
      const n = Math.min((points - own.points + POINTS_WRAP) % POINTS_WRAP, 4), how = h[POINT_HOW] | 0;
      for (let i = 0; i < n; i++) own.sw.hit(now + 0.05 * i, i === n - 1 ? how : 1, i === n - 1 ? h[POINT_ARC] : 0, 1, inside, 1);      // (several in one frame: the newest as told, those before it one switch each)
    }
    own.points = points;
    // wheels on rail: a rumble that rises with speed, and a hollow roar on a steel span
    tgt(own.roll.flt.frequency, inside ? 110 + 5 * v : 80 + 5 * v); own.roll.flt.Q.value = 0.2; tgt(own.roll.g.gain, (inside ? 0.105 : 0.26) * Math.pow(v / 30, 1.25) * (1 + 0.9 * steel));      // (0.1.97: inside, a low murmur only)      // (0.1.96: a third of what it was, and duller: it drowned everything)
    // (0.2.6: the low rumble is a voice of its own, rumbleVoice: on any track, more and hollower on a steel span. The old
    // band of noise for the span is kept under it, quieter.)
    // (0.2.7: it fell away too fast with speed: at the 25 mph of Milwaukee's streets there was next to none. Now half of
    // full by 5 m/s; and on rails laid in a paved street it is a third louder and fuller.)
    { const street = h[STREET] || 0, sp = clamp(v / 2.5, 0, 1) * Math.pow(clamp(v / 26, 0.02, 1.6), 0.42);
      // (0.2.7, later: as strong on any track as on a steel span, where it was 1.7 times: the span differs by its ring, not its loudness)
      // (0.2.13: ordinary ballasted track was "too low of a rumble" beside the paved street's, which with the span's is right:
      // it is now two thirds of the way to the street's, fuller and a little louder. Spans and streets are as they were.)
      const hard = street + 0.65 * (1 - street) * (1 - steel);
      own.rumble.set((inside ? 0.6 : 0.78) * sp * (1.75 + 0.45 * steel + 0.3 * hard), steel, v, hard); }      // (0.2.10: as in 0.2.8; the span is louder by its low drumming only)
    tgt(own.deck.flt.frequency, 95 + 1.2 * v); tgt(own.deck.g.gain, (0.18 + 0.82 * steel) * (inside ? 0.10 : 0.26) * clamp(v / 22, 0, 1));      // (0.2.9: a little of it off the steel too)
    tgt(own.wind.g.gain, 0);                 // (no wind noise: a steady hiss, and unwanted)
    // rail joints under the truck beneath the listener: one beat a joint, of two knocks (the truck's two axles)
    // (0.2.8: the rails are not all one length. Nearly all are the standard 39 ft, give or take a few inches; about one
    // in twelve is a shorter rail, 24 to 36 ft, cut to fit at a switch, a crossing or on a curve. So the beat is even, with
    // a quicker pair of knocks now and then.)
    own.run += v * dt;
    if (own.run > (own.rail || RAIL)) {
      own.run -= (own.rail || RAIL);
      own.rail = RAIL * (Math.random() < 0.085 ? 0.62 + 0.30 * Math.random() : 0.992 + 0.016 * Math.random());
      // (0.2.2: one beat for each joint, as the joints come, and quieter: four knocks a rail ran together at speed.  The
      // other axles are not heard apart: one knock, and only as often as the joints come.)
      // (0.2.11: each joint is struck by the two axles of the truck in turn, the second one wheelbase behind the first:
      // "ka-thunk", the two drawing together as the train gathers speed, and no two joints quite alike. Still one beat
      // a joint. WHEELBASE ASSUMED 2 m (6 ft 6 in); the other trucks, a rail length away, strike in step and are not made.)
      // (After 0.2.63: each knock is the whole blow, tick, knock, truck and body (jointVoice); the second axle's is softer and
      // duller, where it was a knock pitched 7 per cent lower; and the blows are harder with speed, where from 0.2.2 they
      // were softened above 30 mph to keep them apart: the parts' damping does that now.)
      // (Outside: the blow comes from a truck, some 3 m further along the train than the end of the car that the train's
      // other sounds are measured from, ASSUMED. And nearer than 14 m, as from the camera before the train's nose, it is held
      // to what it is from 17 m: at speed on a steel span the running noise alone reached 0.97 of full scale there in the
      // loudest minute measured, and the blows on top of it went over.)
      if (v > 0.6) { const g = clamp(v / 7, 0.35, 1) * (0.9 + 0.25 * clamp(v / 36, 0, 1)) * (inside ? 1 : distGain(Math.max(h[OWN_DIST] + 3, 17), 14, 900) / Math.max(og, 1e-4));
        const p1 = 0.95 + 0.1 * Math.random(), g1 = g * (0.85 + 0.3 * Math.random());
        own.joint.hit(now, g1, p1, v, inside, steel, 1, 0, false); own.joint.hit(now + WHEELBASE / v, g1 * (0.72 + 0.2 * Math.random()), p1, v, inside, steel, 1, 0, true); }
    }
    // brakes: air let into or out of the cylinders, shoes grinding on the wheels, and the squeal of the last few yards
    own.pump.set(Math.max(br - own.brake, 0) * AIR_STOP + (h[HORN] > 0.5 ? AIR_HORN * dt : 0), kind, h[OWN_DIST] < 1e5 ? PUMP_LOUD * (inside ? 1 : 1.5) : 0, 1, now, dt, h.length > PUMP_ON ? h[PUMP_ON] > 0.5 : undefined);
    const dbr = Math.abs(br - own.brake) / Math.max(dt, 0.004); own.brake = br;
    if (told) { own.air.set(h[CYL_IN], h[CYL_OUT], br, h[EMERGENCY] > 0.5, inside, now); tgt(own.hiss.g.gain, 0, 0.1); }      // (the cylinder's filling and emptying, as the report has them: airVoice)
    else if (dbr > 0.05) own.hiss.g.gain.setTargetAtTime(clamp(dbr * 0.09, 0, 0.11), now, 0.03); else tgt(own.hiss.g.gain, 0, 0.25);
    tgt(own.grind.g.gain, 0.05 * br * clamp(v / 9, 0, 1));
    const sq = br * clamp((7 - v) / 4.5, 0, 1) * clamp(v / 0.7, 0, 1);
    own.squeal.set(2380 + 260 * Math.sin(now * 2.3) * sq, 0.5013, 1.3, 0.035 * sq);
    own.flange.set(h[CURVE], v, inside, 1, 1, now);
    own.horn.set(h[HORN] > 0.5, kind, 1, 0.3);
    if (h[BELL] > 0.5 && now >= own.bellAt) { own.bellAt = now + 0.075 + 0.105 * Math.random() + (Math.random() < 0.12 ? 0.06 : 0); own.bell.hit(now); }      // (the ringer's strokes: 0.13 s apart on the average, none alike)
    own.buzz.set((h[BUZZER] || 0) > 0.5); own.fan.set(h[FAN] || 0);      // (the Electroliner's cab: the SIGNAL button's buzzer, the fan)

    // everything else, by id
    const n = h[N] | 0; const live = new Set();
    for (let i = 0; i < n; i++) {
      const q = HEAD + i * W, id = h[q] | 0, k = h[q + 1] | 0, d = h[q + 2], pan = h[q + 3], dop = h[q + 4], a = h[q + 5], fl = h[q + 6] | 0, up = h[q + 7], back = h[q + 8];
      live.add(id);
      let e = ext.get(id);
      if (!e) {
        e = { k, pan: placer(0.9, panning === 'HRTF' ? 'equalpower' : panning), run: Math.random() * RAIL, at: 0, ph: Math.random() * 6, d };      // (HRTF given below to the nearest few)
        e.pan.connect(outBus);
        if (k === 1) { e.roll = noiseVoice(e.pan, 'bandpass', 200, 0.6); e.motor = motorVoice(e.pan, outBus); e.rumble = rumbleVoice(e.pan); e.horn = hornVoice(e.pan); e.joint = jointVoice(e.pan, false); e.pump = pumpVoice(e.pan); e.pv = a; e.acc = 0; }
        if (k === 3) { e.tone = fm(e.pan); }
        if (k === 4 && window.ElMusic) {          // placed by e.pan like the rest; its reverberation, shared by all the churches, is not placed
          const g = ctx.createGain(); g.gain.value = 1; g.connect(e.pan);
          e.church = window.ElMusic.church(ctx, g, id, outBus);
        }
        ext.set(id, e); e.pan.aim(pan, up, back, true);      // (first heard: straight where it is, not swung round to it)
      }
      e.pan.aim(pan, up, back); e.d = d;
      if (k === 1) {                  // another train
        const g = distGain(d, 16, 800), tv = a;
        // (0.2.14: every train makes what the driven one makes: the same motors, gears and contactors, the same rumble. What
        // its motorman is doing is told from its speed: gaining, power on; losing, off; holding a speed, partly on.)
        if (dt > 0) e.acc += ((tv - e.pv) / dt - e.acc) * Math.min(1, dt / 0.6); e.pv = tv;
        e.pw = tv < 0.2 ? 0 : e.acc > 0.08 ? 1 : e.acc < -0.08 ? 0 : Math.abs(e.acc) < 0.03 ? (tv > 4 ? 0.45 : 0) : (e.pw || 0);
        const epw = e.pw, ekind = (fl & 8) ? 2 : (fl & 4) ? 0 : 1, curve = (fl >> 4 & 15) / 15;
        if (curve > 0 && !e.squeal) e.squeal = squealVoice(e.pan);
        if (e.squeal) e.squeal.set(curve, tv, false, g, dop, now);
        tgt(e.roll.flt.frequency, (150 + 6 * tv) * dop); tgt(e.roll.g.gain, g * 1.0 * Math.pow(tv / 28, 1.1));
        placesOf(h, id, false, 16, 800, d, pan, dop, tv > 0.05 ? fl >> 8 & 63 : 0);      // (a train at a stand has none)
        e.motor.set(tv, epw, ekind, false, g * 1.4, dop, now, dt);
        e.rumble.set(g * 0.55 * clamp(tv / 2.5, 0, 1) * Math.pow(clamp(tv / 26, 0.02, 1.6), 0.42) * 1.95, 0, tv, 0.65);
        e.run += tv * dt;
        // (after 0.2.63: its joints as the driven train's, by the parts that carry: the knock, and the thud of its trucks through the ground)
        if (e.run > RAIL / 2) { e.run %= RAIL / 2; if (tv > 0.6) { const jg = g * clamp(tv / 7, 0.35, 1) * (0.9 + 0.25 * clamp(tv / 36, 0, 1)); e.joint.hit(now, jg, 1, tv, false, 0, dop, d, false); e.joint.hit(now + WHEELBASE / tv, jg * 0.86, 1, tv, false, 0, dop, d, true); } }
        e.pump.set(tv < 0.2 && e.went ? AIR_STOP : 0, ekind, d < 150 ? PUMP_LOUD * 1.5 * g : 0, dop, now, dt); if (tv < 0.2) e.went = false; else if (tv > 2) e.went = true;      // (its brakes' air: a stop's, as it comes to a stand)
        e.horn.set((fl & 1) !== 0, (fl & 8) ? 2 : (fl & 4) ? 0 : 1, dop, g * 0.9);
        if ((fl & 2) && now >= e.at) { e.at = now + 0.46; strike(e.pan, 520 * dop, 1.41, 5, g * 0.6, 0.95, now); }
      } else if (k === 2) {           // a crossing's bell: a gong struck three times a second
        if (now >= e.at) { e.at = now + 0.31; strike(e.pan, 930 * dop, 1.41, 3.2, 0.7 * farGain(d, 25, 560, 110), 0.34, now); }
      } else if (k === 4) {           // a landmark church: its bells on the hour and half hour, and in December its music (music.js)
        if (e.church) e.church.update(d, pan, dop, a, (fl >> 6) & 511, (fl & 1) !== 0, (fl >> 1) & 31, now, (fl >> 15) & 3, (fl >> 17) & 1);
      } else if (k === 3) {           // a siren: a rotor wound up and let run down, over and over; a fire engine's is deeper and it rings its bell
        const fire = a > 1.5, w = 0.5 - 0.5 * Math.cos((now + e.ph) * 2 * Math.PI / (fire ? 7.5 : 5.5)), g = farGain(d, 18, 650, 140);
        e.tone.set((fire ? 330 + 420 * w : 430 + 640 * w) * dop, 1, 1.5 + 0.6 * w, g * 0.5 * (0.55 + 0.45 * w), 0.05);
        if (fire && now >= e.at) { e.at = now + 0.52; strike(e.pan, 700 * dop, 1.41, 4, g * 0.3, 0.6, now); }
      }
    }
    // wheels over the gaps of switches and crossings: each axle of each train, as it strikes one
    const force = (v) => clamp(v / 7, 0.35, 1) * (0.9 + 0.25 * clamp(v / 36, 0, 1));      // (as a joint's)
    // From outside a slow train's blows fall away with its speed as the rest of its noise does (0.3.22; the owner, of the camera: "its
    // just much louder than the other sounds from the train"). Beside Tower 18's junction, where trains go over many frogs at
    // 10 to 15 mph, the blows' loudest instants stood 16 to 19 dB over everything else heard there (measured; at 45 mph over one
    // switch, where the level had been set, 9 to 12): a blow was still a third as hard at a walk as at full speed, where a train's
    // rolling noise is hardly heard at all. So: in proportion to the speed below 14 m/s (31 mph), as the wheel's drop is.
    const forceOut = (v) => clamp(v / 14, 0.12, 1) * (0.9 + 0.25 * clamp(v / 36, 0, 1));
    for (let i = 0, kn = h[KNOCKS] | 0; i < kn; i++) {
      const q = KNOCKS + 1 + 3 * i, id = h[q] | 0, at = now + J_LEAD + h[q + 1], d = h[q + 2], e = id ? ext.get(id) : own;
      if (!e) continue;
      if (!e.frog) e.frog = frogVoice(id ? e.pan : ownBus, !id);
      // the driven train's from within: through the floor from the truck beneath, and fainter from those behind; from outside, and
      // another train's, held nearer than 22 m to what it is from there (the joints' from 17): from beside the frog it went over full scale
      if (!id) e.frog.hit(at, inside ? force(v) * Math.min(1, 1.5 / (1 + d / 6)) : forceOut(v) * distGain(Math.max(d, 22), 14, 900) / Math.max(og, 1e-4), v, inside, steel, 1, d, !inside);
      else e.frog.hit(at, forceOut(e.pv) * distGain(Math.max(d, 22), 16, 800), e.pv, false, 0, 1, d, true);      // (from within the car too: the car's walls take the bright part, as of all that is outside)
    }
    if (own.frog && now > own.frog.last + 20) { own.frog.kill(); own.frog = null; }
    for (const [id, e] of ext) if (!live.has(id)) {
      for (const key of ['roll', 'motor', 'rumble', 'horn', 'joint', 'pump', 'frog', 'squeal', 'tone', 'church']) if (e[key]) e[key].kill();
      setTimeout(() => e.pan.disconnect(), e.k === 4 ? 6500 : 1400); ext.delete(id);      // (a church's reverberation dies away for some seconds)
    }
    // HRTF placing is costly (each such panner convolves, and twice over while the way to its source changes, as it does for
    // every source when the camera moves): only the HRTF_NEAR nearest sources have it, the rest equal power (left and right),
    // each switched as it comes near or goes away, with some slack (it keeps HRTF until it is past the HRTF_KEEP nearest)
    if (panning === 'HRTF' && now >= rankAt) {
      rankAt = now + 0.25;
      const order = [...ext.values()].filter((e) => e.pan.panningModel !== undefined).sort((a, b) => a.d - b.d);
      order.forEach((e, r) => {
        const want = r < HRTF_NEAR ? 'HRTF' : r >= HRTF_KEEP ? 'equalpower' : e.pan.panningModel;
        if (e.pan.panningModel !== want) e.pan.panningModel = want;
      });
    }
  }
  const toggle = () => { on = !on; try { localStorage.setItem('el-sound', on ? '1' : '0'); } catch (e) {} if (music) music.gain.setTargetAtTime(on ? musicVol : 0, ctx.currentTime, 0.03); return on; };
  // (`keep` false while a slider is being dragged: the level follows at once and is written down when it is let go)
  const setVolume = (v, keep) => { vol = Math.max(0, Math.min(1, +v || 0)); if (out) out.gain.setTargetAtTime(vol, ctx.currentTime, 0.03); if (keep !== false) { try { localStorage.setItem('el-volume', String(vol)); } catch (e) {} } };
  const setMusicVolume = (v, keep) => { musicVol = Math.max(0, Math.min(1, +v || 0)); if (music && on) music.gain.setTargetAtTime(musicVol, ctx.currentTime, 0.03); if (keep !== false) { try { localStorage.setItem('el-music-volume', String(musicVol)); } catch (e) {} } };
  return { start, update, toggle, isOn: () => on, setVolume, setMusicVolume, volume: () => vol, musicVolume: () => musicVol, ctx: null, master: null, music: null };
})();
