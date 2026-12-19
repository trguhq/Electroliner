// Renders what the game's synthesizer (web/sound.js, web/music.js) makes of a scene, ahead of real time, to a WAV file:
// a listener standing still near a landmark church at a given game time. For checking the bells and the music by ear,
// and for sending a recording. Needs the page served (python3 -m http.server in web/) and Playwright.
//   node tools/render_sound.js <url of web/> <out.wav> <church index> <metres> <way> <day of year> <hh:mm:ss> <seconds> [title to sing first] [verses]
// <way>, where the church is heard from: a number, -1 left .. 1 right (ahead of the listener); az:<degrees>[:<elevation>],
// 0 ahead, 90 right, 180 behind, -90 left; or turn:<degrees a second>, the view turning so that the church goes round the
// listener from ahead to the right. PANNING=HRTF, equalpower or stereo (left and right only, as before 3D sound) to choose
// how sounds are placed; by default as on a computer (HRTF). MIDNIGHT=1 (Christmas) or 2 (the winter solstice): the piece the
// churches play after midnight's twelve strokes on those nights. CATHOLIC=1: a Catholic church (the Angelus at 6, 12 and 6).
const { chromium } = require('playwright');
const fs = require('fs');
(async () => {
  const [base, out, k, dist, way, doy, hms, secs, title, verses] = process.argv.slice(2);
  const b = await chromium.launch(); const p = await b.newPage();
  p.on('console', (m) => console.log('page:', m.text())); p.on('pageerror', (e) => console.log('page error:', e.message));
  await p.goto(base + 'version.txt');
  for (const f of ['music_hymns.js', 'music_orch.js', 'music.js', 'sound.js']) { try { await p.addScriptTag({ url: base + f }); } catch (e) { if (f !== 'music_orch.js') throw e; } }
  const [hh, mm, ss] = hms.split(':').map(Number);
  const res = await p.evaluate(async ({ k, dist, way, doy, clock0, secs, title, verses, panning, midnight, catholic }) => {
    window.__midnight = midnight; window.__catholic = catholic;
    const sr = 44100, ctx = new OfflineAudioContext(2, Math.ceil(sr * secs), sr);
    if (title) window.ElMusic.force = { title, verses: verses ? +verses : 0 };
    if (panning) window.ElSound.panning = panning;
    window.ElSound.start(ctx);
    const HEAD = 18, W = 9, h = new Float32Array(HEAD + 24 * W);      // (SND_HEAD, SND_W, SND_MAX in src/sim.h)
    h[8] = 5000;                       // the player's own train: far off, unheard
    // the way to the church at time t, in the listener's frame: x right, y up, z behind
    const dirAt = (t) => {
      let az = 0, el = 0;
      if (way.startsWith('turn:')) az = +way.slice(5) * t;
      else if (way.startsWith('az:')) { const a = way.slice(3).split(':'); az = +a[0]; el = +(a[1] || 0); }
      else { const x = Math.max(-1, Math.min(1, +way)); return [x, 0, -Math.sqrt(1 - x * x)]; }
      const A = az * Math.PI / 180, E = el * Math.PI / 180;
      return [Math.sin(A) * Math.cos(E), Math.sin(E), -Math.cos(A) * Math.cos(E)];
    };
    const aim = (t) => { const [x, y, z] = dirAt(t); h[q + 3] = x; h[q + 7] = y; h[q + 8] = z; };
    h[0] = 1; const q = HEAD; h[q] = 5000 + k; h[q + 1] = 4; h[q + 2] = dist; h[q + 4] = 1; aim(0);
    const size = window.__size !== undefined ? window.__size : 16; h[q + 6] = 1 | (size << 1) | (doy << 6) | ((window.__midnight || 0) << 15) | ((window.__catholic || 0) << 17);
    const dt = 1 / 30, n = Math.floor(secs / dt);
    for (let i = 1; i < n; i++) {
      const t = i * dt;
      ctx.suspend(t).then(() => { h[q + 5] = clock0 + t; aim(t); window.ElSound.update(h, false); ctx.resume(); });
    }
    h[q + 5] = clock0; window.ElSound.update(h, false);
    const buf = await ctx.startRendering();
    const L = buf.getChannelData(0), R = buf.getChannelData(1), len = L.length;
    let peak = 0; const rms = [];
    for (let s = 0; s < Math.floor(len / sr); s++) { let e = 0; for (let i = s * sr; i < (s + 1) * sr; i++) { e += L[i] * L[i] + R[i] * R[i]; peak = Math.max(peak, Math.abs(L[i]), Math.abs(R[i])); } rms.push(Math.sqrt(e / (2 * sr))); }
    // 16-bit WAV
    const bytes = new Uint8Array(44 + len * 4), dv = new DataView(bytes.buffer);
    const w = (o, s) => { for (let i = 0; i < s.length; i++) bytes[o + i] = s.charCodeAt(i); };
    w(0, 'RIFF'); dv.setUint32(4, 36 + len * 4, true); w(8, 'WAVE'); w(12, 'fmt '); dv.setUint32(16, 16, true); dv.setUint16(20, 1, true); dv.setUint16(22, 2, true);
    dv.setUint32(24, sr, true); dv.setUint32(28, sr * 4, true); dv.setUint16(32, 4, true); dv.setUint16(34, 16, true); w(36, 'data'); dv.setUint32(40, len * 4, true);
    for (let i = 0; i < len; i++) { dv.setInt16(44 + i * 4, Math.max(-1, Math.min(1, L[i])) * 32767, true); dv.setInt16(46 + i * 4, Math.max(-1, Math.min(1, R[i])) * 32767, true); }
    let bin = ''; const CH = 0x8000; for (let i = 0; i < bytes.length; i += CH) bin += String.fromCharCode.apply(null, bytes.subarray(i, i + CH));
    return { wav: btoa(bin), peak, rms };
  }, { k: +k, dist: +dist, way: String(way), doy: +doy, clock0: hh * 3600 + mm * 60 + ss, secs: +secs, title: title || '', verses: verses || '', panning: process.env.PANNING || '', midnight: +(process.env.MIDNIGHT || 0), catholic: +(process.env.CATHOLIC || 0) });
  fs.writeFileSync(out, Buffer.from(res.wav, 'base64'));
  console.log('peak', res.peak.toFixed(3), '| loudness each second:', res.rms.map((x) => x.toFixed(3)).join(' '));
  await b.close();
})().catch((e) => { console.error('FAILED', e.message); process.exit(1); });
