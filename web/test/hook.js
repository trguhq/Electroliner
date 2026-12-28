// For the test page only (test/index.html): the game is brought to one place on the line by itself, at speed, and then, while it runs, the moment at which a frame's work is done is moved about, a few
// seconds each: how many frames never get their turn on the screen? Nothing of this is part of the game, and nothing leaves the page.
(() => {
  if (!new URLSearchParams(location.search).has('measure')) return;
  const raf = window.requestAnimationFrame.bind(window), dpr = Object.getOwnPropertyDescriptor(window, 'devicePixelRatio'), real = () => dpr.get.call(window), P = WebGL2RenderingContext.prototype, draw = P.drawElements, wait = (ms) => new Promise((ok) => setTimeout(ok, ms)), $ = (s) => document.querySelector(s);
  let hold = true, first = true, held = null, skip = false, gl = null, now = { half: false, ahead: false, late: 0 }, rec = null; const idle = [], shown = new Map(), ch = new MessageChannel(), mark = document.createElement('div'), bar = document.createElement('div');
  Object.defineProperty(window, 'devicePixelRatio', { get: () => (now.half ? 1 : real()), configurable: true });
  P.drawElements = function (...a) { if (!skip) draw.apply(this, a); };
  const set = Storage.prototype.setItem; Storage.prototype.setItem = function (k, v) { if (String(k).startsWith('test.')) set.call(this, k, v); };      // (the player's settings are used, none is written)
  new PerformanceObserver((l) => { for (const e of l.getEntries()) if (e.renderTime) shown.set(e.identifier, e.renderTime); }).observe({ type: 'element', buffered: true });
  // the game's frames: held back while the run is brought to the place; then done in their own frame, or (ahead) right after the frame before has gone off, ready for the next. late: so many ms later, by waiting
  const work = (f, t) => {
    const a = performance.now(); f(t); if (now.ahead) { gl = gl || $('#view').getContext('webgl2'); gl.flush(); } if (!rec) return;
    rec.page += performance.now() - a; const i = rec.n++; if (rec.quiet && i % 30 > 1) return; const p = document.createElement('p'); p.setAttribute('elementtiming', rec.id + i); p.textContent = '.'; mark.replaceChildren(p); rec.last = t; if (!rec.t0) rec.t0 = t;
  };
  let next = null; ch.port1.onmessage = () => { const [f, t] = next; work(f, t); };
  window.requestAnimationFrame = (f) => {
    if (f.name !== 'frame') return raf(f); if (hold && !first) { held = f; return 0; }
    return raf((t) => { first = false; if (now.late) { const e = performance.now() + now.late; while (performance.now() < e); } if (now.ahead) { next = [f, t]; ch.port2.postMessage(0); } else work(f, t); });
  };
  mark.style.cssText = 'position:fixed;left:2px;bottom:0;z-index:90;font:9px/9px monospace;color:#777;pointer-events:none';
  bar.style.cssText = 'position:fixed;left:50%;top:10px;transform:translateX(-50%);z-index:91;padding:9px 14px;background:#101418;color:#e8edf0;font:16px/1.4 system-ui,sans-serif;border-radius:8px;border:1px solid #39424a;max-width:92vw';
  const WAYS = []; for (const half of [false, true]) for (const ahead of [false, true]) for (let late = 0; late <= (ahead ? 7 : 10); late++) WAYS.push({ half, ahead, late, ms: 2300 });
  WAYS.unshift({ half: false, ahead: false, late: 0, quiet: true, ms: 7000 }, { half: false, ahead: true, late: 0, quiet: true, ms: 7000 });
  if (/[?&]quick\b/.test(location.search)) for (const c of WAYS) c.ms *= 0.3;
  const go = async () => {
    document.body.append(mark, bar); bar.textContent = 'Loading…';
    await new Promise((ok) => { let last = 0, k = 0; const f = (t) => { if (last) idle.push(t - last); last = t; ++k < 70 ? raf(f) : ok(); }; raf(f); });
    $('#titlestart').click(); await wait(250); const el = $('#trainlist > *:first-child'); if (el) el.click(); await wait(250);
    const f = $('#from'); f.selectedIndex = f.options.length - 1; f.dispatchEvent(new Event('change', { bubbles: true })); await wait(150); const t = $('#to'); t.selectedIndex = 1; t.dispatchEvent(new Event('change', { bubbles: true })); await wait(150); $('#start').click();
    for (;;) { const l = $('#loading'); if (window.electroliner && window.electroliner.wasm && !first && (!l || l.classList.contains('done'))) break; await wait(50); }
    const w = window.electroliner.wasm, hud = () => new Float32Array(w.memory.buffer, w.el_hud(), 26), mile = () => hud()[1] / 1609.344; skip = true; w.el_configure(23, 1, 1950, 157, 9 * 3600, 1); w.el_key(1, 1);
    for (let k = 0; k < 60000 && (k < 20 || mile() > 87); k++) { w.el_frame(0.1, 64, 36); if (k % 40 === 39) { bar.textContent = 'Getting there… ' + Math.max(0, mile() - 87).toFixed(1) + ' miles'; await wait(0); } }
    skip = false; hold = false; if (held) { const h = held; held = null; window.requestAnimationFrame(h); } await wait(1500);
    const all = WAYS.reduce((s, c) => s + c.ms + 500, 0); let done = 0; const out = []; let hidden = false; document.addEventListener('visibilitychange', () => { hidden = true; });
    for (const [k, c] of WAYS.entries()) {
      now = c; bar.textContent = 'Measuring: ' + Math.ceil((all - done) / 1000) + ' seconds to go. It turns jerky and smooth by itself; that is the test. Please leave it in front.'; await wait(500);
      rec = { id: k + '_', n: 0, page: 0, quiet: c.quiet }; await wait(c.ms); out.push({ c, r: rec }); rec = null; done += c.ms + 500;
    }
    now = { half: false, ahead: false, late: 0 }; await wait(400);
    const res = out.map(({ c, r }) => { let n = 0, lost = 0; for (let i = 1; i < r.n; i++) { const x = shown.get(r.id + i), y = shown.get(r.id + (i - 1)); if (x && y) { n++; if (x - y < 5) lost++; } } return { half: c.half, ahead: c.ahead, late: c.late, quiet: !!c.quiet, n, lost, pct: n ? 100 * lost / n : null, page: r.page / Math.max(1, r.n), rate: r.n > 1 ? 1000 * (r.n - 1) / (r.last - r.t0) : 0 }; });
    const cell = (half, ahead, late) => { const r = res.find((x) => !x.quiet && x.half === half && x.ahead === ahead && x.late === late); return r && r.pct != null ? r.pct.toFixed(0) : '-'; };
    let t2 = 'Lost frames in 100, with the work done so many ms later\n\n' + 'ms later'.padEnd(34); for (let i = 0; i <= 10; i++) t2 += String(i).padStart(5); t2 += '\n';
    for (const half of [false, true]) for (const ahead of [false, true]) { t2 += ((half ? 'half' : 'full') + ' resolution, ' + (ahead ? 'a frame ahead' : 'as now')).padEnd(34); for (let i = 0; i <= 10; i++) t2 += (ahead && i > 7 ? '' : cell(half, ahead, i)).padStart(5); t2 += '\n'; }
    const q = res.filter((x) => x.quiet), s = [...idle].sort((a, b) => a - b); t2 += '\nmeasured now and then only: as now ' + q[0].lost + ' of ' + q[0].n + ', a frame ahead ' + q[1].lost + ' of ' + q[1].n + '\n';
    t2 += 'page ' + (res.reduce((a, x) => a + x.page, 0) / res.length).toFixed(1) + ' ms, screen ' + (1000 / s[s.length >> 1]).toFixed(0) + ', slowest rate ' + Math.min(...res.filter((x) => !x.quiet).map((x) => x.rate)).toFixed(1) + ', to ' + mile().toFixed(2) + ' mi' + (hidden ? ', WINDOW WAS HIDDEN' : '');
    bar.style.cssText += ';top:50%;transform:translate(-50%,-50%);padding:22px 26px;white-space:pre;font:15px/1.6 ui-monospace,Menlo,monospace'; bar.textContent = 'Thank you. Please send a picture of this.\n\n' + t2; window.__done = { res, t2 };
  };
  addEventListener('load', () => { go().catch((e) => { bar.textContent = 'Did not work: ' + e.message; window.__done = { error: e.message }; }); });
})();
