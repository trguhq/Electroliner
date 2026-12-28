// For the test page only (test/index.html): a copy of the game is brought to one place on the line by itself, at speed, and how evenly its frames are really shown is measured while it runs.
// Nothing of this is part of the game, and nothing leaves the page: the figures are kept in this browser for the table at the end.
(() => {
  const q = new URLSearchParams(location.search), n = +q.get('n') || 0, of = +q.get('of') || 0; if (!n) return;
  const raf = window.requestAnimationFrame.bind(window), P = window.WebGL2RenderingContext && WebGL2RenderingContext.prototype, draw = P && P.drawElements;
  let hold = true, held = null, skip = false, rec = null, first = true; const idle = [];
  try { navigator.locks.request('test', { mode: 'shared' }, () => new Promise(() => {})); } catch (e) {}      // (so that the browser does not keep this copy when the next is opened)
  let sound = null; const AC = window.AudioContext; if (AC) window.AudioContext = class extends AC { constructor(...a) { super(...a); sound = this; } };
  if (q.has('half')) Object.defineProperty(window, 'devicePixelRatio', { get: () => 1, configurable: true });
  // the settings are the player's own, but for what a clip tries; none is written
  const get = Storage.prototype.getItem, over = {}; if (q.has('low')) over['electroliner.quality'] = '0'; Storage.prototype.getItem = function (k) { return k in over ? over[k] : get.call(this, k); };
  Storage.prototype.setItem = ((set) => function (k, v) { if (String(k).startsWith('test.')) set.call(this, k, v); })(Storage.prototype.setItem);
  if (P) P.drawElements = function (...a) { if (!skip) draw.apply(this, a); };
  // the game's frames: held back while the run is brought to the place, timed when it is there
  const shown = new Map(); try { new PerformanceObserver((l) => { for (const e of l.getEntries()) if (e.renderTime) shown.set(e.identifier, e.renderTime); }).observe({ type: 'element', buffered: true }); } catch (e) {}
  window.requestAnimationFrame = (f) => {
    if (f.name !== 'frame') return raf(f); if (hold && !first) { held = f; return 0; }
    return raf((t) => {
      first = false; const a = performance.now(); f(t); const b = performance.now(); if (!rec) return;
      const p = document.createElement('p'); p.setAttribute('elementtiming', String(rec.t.length)); p.textContent = '.'; mark.replaceChildren(p); rec.t.push(t); rec.a.push(a); rec.b.push(b);
    });
  };
  const mark = document.createElement('div'), bar = document.createElement('div'), wait = (ms) => new Promise((ok) => setTimeout(ok, ms)), $ = (s) => document.querySelector(s);
  mark.style.cssText = 'position:fixed;left:2px;bottom:0;z-index:90;font:9px/9px monospace;color:#777;pointer-events:none';
  bar.style.cssText = 'position:fixed;left:50%;top:10px;transform:translateX(-50%);z-index:91;display:flex;gap:10px;align-items:center;padding:9px 14px;background:#101418;color:#e8edf0;font:16px/1.3 system-ui,sans-serif;border-radius:8px;border:1px solid #39424a';
  const say = (t) => { bar.textContent = 'Clip ' + n + ' of ' + of + ': ' + t; };
  const sum = () => {
    const r = rec; rec = null; const gaps = [], late = [], page = []; for (let i = 1; i < r.t.length; i++) { gaps.push(r.t[i] - r.t[i - 1]); late.push(r.a[i] - r.t[i]); page.push(r.b[i] - r.a[i]); }
    const s = []; for (let i = 1; i < r.t.length; i++) { const x = shown.get(String(i)), y = shown.get(String(i - 1)); if (x && y) s.push(x - y); }
    const mean = (a) => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length), o = (a) => [...a].sort((x, y) => x - y), at = (a, f) => { const z = o(a); return z.length ? z[Math.min(z.length - 1, Math.floor(f * z.length))] : 0; };
    const beat = at(gaps, 0.5), tally = (a) => { const m = new Map(); for (const g of a) { const k = Math.round(g / 4) * 4; m.set(k, (m.get(k) || 0) + 1); } return [...m].sort((x, y) => x[0] - y[0]).map(([k, c]) => k + ':' + c).join(' '); };
    return { screen: idle.length ? 1000 / at(idle, 0.5) : 0, rate: 1000 / mean(gaps), frames: gaps.length, gaps: tally(gaps), shownFrames: s.length, shown: tally(s), uneven: s.filter((x) => Math.abs(x - beat) > 5).length, longest: Math.max(0, ...s), page: [mean(page), at(page, 0.99), Math.max(0, ...page)], late: [at(late, 0.5), at(late, 0.99)], size: $('#view') ? $('#view').width + 'x' + $('#view').height : '', sound: sound ? sound.state : 'none' };
  };
  const go = async () => {
    document.body.append(mark, bar); say('loading…');
    await new Promise((ok) => { let last = 0, k = 0; const f = (t) => { if (last) idle.push(t - last); last = t; ++k < 70 ? raf(f) : ok(); }; raf(f); });      // how often this browser shows a frame when next to nothing is drawn
    $('#titlestart').click(); await wait(250); const el = $('#trainlist > *:first-child'); if (el) el.click(); await wait(250);
    { const f = $('#from'); f.selectedIndex = f.options.length - 1; f.dispatchEvent(new Event('change', { bubbles: true })); await wait(150); const t = $('#to'); t.selectedIndex = 1; t.dispatchEvent(new Event('change', { bubbles: true })); await wait(150); }
    $('#start').click();
    for (;;) { const l = $('#loading'); if (window.electroliner && window.electroliner.wasm && !first && (!l || l.classList.contains('done'))) break; await wait(50); }
    const w = window.electroliner.wasm, hud = () => new Float32Array(w.memory.buffer, w.el_hud(), 26), mile = () => hud()[1] / 1609.344, from = 87.0; skip = true; w.el_configure(23, 1, 1950, 157, 9 * 3600, 1); w.el_key(1, 1);
    for (let k = 0; k < 60000 && (k < 20 || mile() > from); k++) { w.el_frame(0.1, 64, 36); if (k % 40 === 39) { say('getting there… ' + Math.max(0, mile() - from).toFixed(1) + ' miles'); await wait(0); } }
    if (q.has('still') && w.el_test) w.el_test(1); if (q.has('bare')) { const s = document.createElement('style'); s.textContent = '#hud,#hv,#sheet,#sheettab,#help,#clock,#pad{display:none!important}'; document.head.append(s); }
    skip = false; hold = false; if (held) raf(held), held = null;
    window.__clip = { ready: true }; say(''); bar.textContent = 'Clip ' + n + ' of ' + of; await wait(1500); rec = { t: [], a: [], b: [] };
    const res = async (word) => { const r = Object.assign({ n, v: q.get('v') || '', word, mile: mile(), mph: hud()[0] / 0.44704 }, sum()); await wait(0); localStorage.setItem('test.' + n, JSON.stringify(r)); window.__clip.result = r; try { const g = $('#view').getContext('webgl2'); if (!q.has('stay')) g.getExtension('WEBGL_lose_context').loseContext(); } catch (e) {} if (!q.has('stay')) location.href = n < of ? '../../?next=' + (n + 1) : '../../?done'; };
    for (const word of ['Smooth', 'Jerky']) { const b = document.createElement('button'); b.textContent = word; b.style.cssText = 'font:600 16px system-ui,sans-serif;padding:8px 18px;border-radius:6px;border:0;cursor:pointer;color:#fff;background:' + (word === 'Smooth' ? '#2f7d4b' : '#b0472a'); b.onclick = () => res(word); bar.append(b); }
  };
  addEventListener('load', () => { go().catch((e) => { say('did not work (' + e.message + ')'); const a = document.createElement('a'); a.textContent = 'next clip'; a.href = n < of ? '../../?next=' + (n + 1) : '../../?done'; a.style.color = '#9cc4ff'; bar.append(a); }); });
})();
