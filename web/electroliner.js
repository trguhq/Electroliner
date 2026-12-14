// Browser host for electroliner.wasm: the WebGL 2 drawing backend, input and the HUD.
'use strict';
(async function () {
  const canvas = document.getElementById('view');
  const fail = (msg) => { const e = document.getElementById('err'); e.style.display = 'flex'; e.textContent = msg; };
  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false });
  if (!gl) return fail('This needs WebGL 2.');

  // Per-vertex lighting (hemisphere ambient plus sun), per-pixel fog. No textures.
  const VS = `#version 300 es
    layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; layout(location=2) in vec4 aColor;
    uniform mat4 uMV, uProj; uniform vec3 uSun, uUp, uSunCol, uSkyAmb, uGndAmb; uniform float uUnlit, uLit;
    out vec4 vColor; out vec3 vView; out float vLamp;
    void main() {
      vec4 v = uMV * vec4(aPos, 1.0);
      vec3 light = mix(uGndAmb, uSkyAmb, 0.5 + 0.5 * dot(aNormal, uUp)) + uSunCol * max(dot(aNormal, uSun), 0.0);
      // in opaque geometry alpha is a lamp's threshold: the vertex glows once uLit passes it
      float lamp = aColor.a + 0.002 < uLit ? 1.0 : 0.0;
      vec3 lit = aColor.rgb * mix(light, vec3(1.0), uUnlit);
      vColor = vec4(mix(lit, (aColor.rgb * 0.75 + 0.69) * vec3(1.0, 0.82, 0.55), lamp), aColor.a);
      vLamp = lamp;
      vView = v.xyz;
      gl_Position = uProj * v;
    }`;
  const FS = `#version 300 es
    precision highp float;
    in vec4 vColor; in vec3 vView; in float vLamp; uniform vec3 uFogCol; uniform float uFogK, uUnlit; out vec4 o;
    void main() {
      float d = length(vView) * uFogK * (1.0 - 0.55 * vLamp);
      float f = mix(exp(-d * d), 1.0, uUnlit);
      o = vec4(mix(uFogCol, vColor.rgb, f), vColor.a);
    }`;
  const compile = (type, src) => {
    const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
    return s;
  };
  const prog = gl.createProgram();
  gl.attachShader(prog, compile(gl.VERTEX_SHADER, VS)); gl.attachShader(prog, compile(gl.FRAGMENT_SHADER, FS));
  gl.linkProgram(prog);
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) return fail(gl.getProgramInfoLog(prog));
  gl.useProgram(prog);
  const U = {};
  for (const n of ['uMV', 'uProj', 'uSun', 'uUp', 'uSunCol', 'uSkyAmb', 'uGndAmb', 'uFogCol', 'uFogK', 'uUnlit', 'uLit']) U[n] = gl.getUniformLocation(prog, n);

  let memory, f32, u8;
  const views = () => { if (!f32 || f32.buffer !== memory.buffer) { f32 = new Float32Array(memory.buffer); u8 = new Uint8Array(memory.buffer); } };
  const meshes = new Map(); let nextMesh = 1;
  const stats = { meshes: 0, draws: 0 }; let lit = 0;

  const env = {
    m_sin: Math.sin, m_cos: Math.cos, m_tan: Math.tan, m_exp: Math.exp, m_log: Math.log,
    gfx_mesh_create(vptr, nv, iptr, ni) {
      views();
      const vao = gl.createVertexArray(); gl.bindVertexArray(vao);
      const vbo = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      gl.bufferData(gl.ARRAY_BUFFER, u8.subarray(vptr, vptr + nv * 28), gl.STATIC_DRAW);
      gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 28, 0);
      gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 28, 12);
      gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 28, 24);
      const ibo = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, u8.subarray(iptr, iptr + ni * 4), gl.STATIC_DRAW);
      gl.bindVertexArray(null);
      meshes.set(nextMesh, { vao, vbo, ibo }); stats.meshes = meshes.size;
      return nextMesh++;
    },
    gfx_mesh_destroy(id) {
      const m = meshes.get(id); if (!m) return;
      gl.deleteVertexArray(m.vao); gl.deleteBuffer(m.vbo); gl.deleteBuffer(m.ibo);
      meshes.delete(id); stats.meshes = meshes.size;
    },
    gfx_begin(w, h, p) {
      views(); const e = f32.subarray(p >> 2, (p >> 2) + 32);
      gl.viewport(0, 0, w, h);
      gl.depthMask(true); gl.clearColor(e[25], e[26], e[27], 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      gl.uniformMatrix4fv(U.uProj, false, e.subarray(0, 16));
      gl.uniform3fv(U.uSunCol, e.subarray(16, 19)); gl.uniform3fv(U.uSkyAmb, e.subarray(19, 22));
      gl.uniform3fv(U.uGndAmb, e.subarray(22, 25)); gl.uniform3fv(U.uFogCol, e.subarray(25, 28));
      gl.uniform1f(U.uFogK, e[28]); lit = e[29];
      gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.polygonOffset(-2, -8);
      stats.draws = 0;
    },
    gfx_draw(id, p, first, count, flags) {
      const m = meshes.get(id); if (!m) return;
      views(); const x = f32.subarray(p >> 2, (p >> 2) + 22);
      const blend = flags & 1, sky = flags & 2;
      gl.uniformMatrix4fv(U.uMV, false, x.subarray(0, 16));
      gl.uniform3fv(U.uSun, x.subarray(16, 19)); gl.uniform3fv(U.uUp, x.subarray(19, 22));
      gl.uniform1f(U.uUnlit, flags & 6 ? 1 : 0); gl.uniform1f(U.uLit, flags & 7 ? 0 : lit);
      if (sky) gl.disable(gl.DEPTH_TEST); else gl.enable(gl.DEPTH_TEST);
      gl.depthMask(!blend && !sky);
      if (blend) { gl.enable(gl.BLEND); gl.enable(gl.POLYGON_OFFSET_FILL); } else { gl.disable(gl.BLEND); gl.disable(gl.POLYGON_OFFSET_FILL); }
      gl.bindVertexArray(m.vao);
      gl.drawElements(gl.TRIANGLES, count, gl.UNSIGNED_INT, first * 4);
      stats.draws++;
    },
    gfx_end() { gl.bindVertexArray(null); },
  };

  let wasm;
  try {
    const bytes = await (await fetch('electroliner.wasm')).arrayBuffer();
    wasm = (await WebAssembly.instantiate(bytes, { env })).instance.exports;
  } catch (e) { return fail('Could not load electroliner.wasm: ' + e.message); }
  memory = wasm.memory;
  wasm.el_init();

  // ---- the start screen: where from, where to, and when ----
  const $ = (id) => document.getElementById(id);
  let maps = null, version = '';
  try { maps = await (await fetch('maps.json')).json(); } catch (e) { return fail('Could not load maps.json: ' + e.message); }
  try { version = (await (await fetch('version.txt')).text()).trim(); } catch (e) { /* shown blank */ }
  const loadImage = (src) => new Promise((ok) => { const im = new Image(); im.onload = () => ok(im); im.onerror = () => ok(null); im.src = src; });
  const imgLine = await loadImage(maps.line.file), imgRoute = await loadImage(maps.route.file);
  const STATIONS = maps.route.stations.map((s) => s.name);
  const menu = { open: true, from: -1, to: -1, whole: true, hit: [], hover: -1 };
  $('ver').textContent = 'version ' + version + ' · the track built so far runs ' + STATIONS[0] + ' to ' + STATIONS[STATIONS.length - 1];
  for (const id of ['from', 'to']) {
    const sel = $(id); sel.innerHTML = '<option value="-1">— choose on the map or here —</option>' + STATIONS.map((n, i) => `<option value="${i}">${n}</option>`).join('');
    sel.onchange = () => { menu[id] = +sel.value; if (menu.from === menu.to) { menu[id === 'from' ? 'to' : 'from'] = -1; } menu.whole = menu.from < 0 || menu.to < 0; refresh(); };
  }
  // Daylight time as Chicago kept it: last Sunday of April to last Sunday of September
  // (of October from 1955), and "War Time" all year from 9 Feb 1942 to 30 Sep 1945.
  const lastSunday = (y, m) => { const d = new Date(Date.UTC(y, m + 1, 0)); return d.getUTCDate() - d.getUTCDay(); };
  const zoneOf = (y, m, d) => {
    const n = y * 10000 + (m + 1) * 100 + d;
    if (n >= 19420209 && n <= 19450930) return { dst: 1, name: 'Central War Time' };
    const start = 400 + lastSunday(y, 3), end = (y >= 1955 ? 1000 + lastSunday(y, 9) : 900 + lastSunday(y, 8)), md = (m + 1) * 100 + d;
    return md >= start && md < end ? { dst: 1, name: 'Central Daylight Time' } : { dst: 0, name: 'Central Standard Time' };
  };
  const when = () => {
    const [y, m, d] = ($('date').value || '1950-06-06').split('-').map(Number), [hh, mm] = ($('time').value || '09:00').split(':').map(Number);
    const date = new Date(Date.UTC(y, m - 1, d)), doy = Math.round((date - Date.UTC(y, 0, 1)) / 864e5) + 1, zone = zoneOf(y, m - 1, d);
    // sunrise and sunset by the clock, from the same formulae the simulator lights the scene with
    const R = Math.PI / 180, B = 2 * Math.PI * (doy - 81) / 364, eot = 9.87 * Math.sin(2 * B) - 7.53 * Math.cos(B) - 1.5 * Math.sin(B);
    const dec = 23.44 * R * Math.sin(2 * Math.PI * (284 + doy) / 365), lat = 42.03 * R;
    const noon = 12 + zone.dst - (-87.72 + 90) / 15 - eot / 60, H = Math.acos((Math.sin(-0.833 * R) - Math.sin(lat) * Math.sin(dec)) / (Math.cos(lat) * Math.cos(dec))) / R / 15;
    return { y, m, d, date, doy: Math.min(doy, 365), seconds: hh * 3600 + mm * 60, zone, rise: noon - H, set: noon + H };
  };
  const hm = (h) => { const t = Math.round(h * 60); return Math.floor(t / 60) + ':' + String(t % 60).padStart(2, '0'); };
  const clock12 = (sec) => { const t = Math.floor(sec / 60) % 1440, h = Math.floor(t / 60), m = t % 60; return ((h + 11) % 12 + 1) + ':' + String(m).padStart(2, '0') + (h < 12 ? ' a.m.' : ' p.m.'); };
  const longDate = (date) => date.toLocaleDateString('en-US', { weekday: 'long', day: 'numeric', month: 'long', year: 'numeric', timeZone: 'UTC' });
  const seasonOf = (m) => ['winter', 'winter', 'spring', 'spring', 'spring', 'summer', 'summer', 'summer', 'fall', 'fall', 'fall', 'winter'][m - 1];
  let run = null;                                       // the run in progress: its date, for the clock
  const drawMap = () => {
    const cv = $('map'), dpr = Math.min(devicePixelRatio || 1, 2), w = cv.clientWidth, h = cv.clientHeight;
    if (!w || !h) return;
    if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(h * dpr)) { cv.width = Math.round(w * dpr); cv.height = Math.round(h * dpr); }
    const c = cv.getContext('2d'); c.setTransform(dpr, 0, 0, dpr, 0, 0); c.clearRect(0, 0, w, h);
    c.textBaseline = 'middle'; c.lineJoin = c.lineCap = 'round'; menu.hit = [];
    const label = (text, x, y, align, size, col, bold) => {
      c.font = (bold ? '600 ' : '') + size + 'px system-ui, sans-serif'; c.textAlign = align;
      c.lineWidth = 3.5; c.strokeStyle = 'rgba(236,230,214,.92)'; c.strokeText(text, x, y); c.fillStyle = col; c.fillText(text, x, y);
    };
    const dot = (x, y, r, fill, ring) => { c.beginPath(); c.arc(x, y, r, 0, 7); c.fillStyle = fill; c.fill(); c.lineWidth = 2; c.strokeStyle = ring; c.stroke(); };
    const pad = 22;
    if (menu.whole) {                                   // the whole line, Chicago to Milwaukee
      const m = maps.line, k = Math.min((w - 2 * pad) / m.w, (h - 2 * pad) / m.h), ox = (w - m.w * k) / 2, oy = (h - m.h * k) / 2;
      if (imgLine) c.drawImage(imgLine, ox, oy, m.w * k, m.h * k);
      label('LAKE MICHIGAN', ox + m.w * k * 0.80, oy + m.h * k * 0.42, 'center', 12, '#5b7f91', false);
      label('Wisconsin', ox + 6, oy + m.h * k * 0.478, 'left', 11, '#8a7f68', false); label('Illinois', ox + 6, oy + m.h * k * 0.496, 'left', 11, '#8a7f68', false);
      for (const st of m.stations) {
        const x = ox + st.x * k, y = oy + st.y * k, built = st.built >= 0, chosen = built && (st.built === menu.from || st.built === menu.to);
        if (built) { dot(x, y, chosen ? 8 : menu.hover === st.built ? 7 : 5.5, chosen ? '#c2532f' : '#fff', '#c2532f'); menu.hit.push({ x, y, i: st.built }); }
        else dot(x, y, 3, '#efe9da', '#6b5f4a');
        label(st.name, x - 11, y, 'right', built ? 13 : 12, built ? '#7a2c14' : '#4d463a', built);
      }
      label('Schematic. Stations in red are on the track built so far: click one to start from, another to run to.', w / 2, h - 12, 'center', 12, '#4d463a', false);
    } else {                                            // the run chosen, on the map of the track built
      const m = maps.route, a = m.stations[menu.from], b = m.stations[menu.to], lo = Math.min(a.s, b.s), hi = Math.max(a.s, b.s);
      const span = m.track.filter((p) => p[2] >= lo - 60 && p[2] <= hi + 60);
      let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
      for (const p of span) { x0 = Math.min(x0, p[0]); y0 = Math.min(y0, p[1]); x1 = Math.max(x1, p[0]); y1 = Math.max(y1, p[1]); }
      const mar = 130; x0 -= mar; y0 -= mar; x1 += mar; y1 += mar;
      const k = Math.min((w - 2 * pad) / (x1 - x0), (h - 2 * pad) / (y1 - y0));
      const cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, X = (x) => w / 2 + (x - cx) * k, Y = (y) => h / 2 + (y - cy) * k;
      if (imgRoute) { c.save(); c.beginPath(); c.rect(0, 0, w, h); c.clip(); c.imageSmoothingQuality = 'high'; c.drawImage(imgRoute, X(0), Y(0), m.w * k, m.h * k); c.restore(); }
      c.beginPath(); span.forEach((p, i) => (i ? c.lineTo(X(p[0]), Y(p[1])) : c.moveTo(X(p[0]), Y(p[1]))));
      c.lineWidth = 9; c.strokeStyle = 'rgba(255,255,255,.9)'; c.stroke(); c.lineWidth = 5; c.strokeStyle = '#d2562c'; c.stroke();
      // small names, each only where it does not run into one already drawn
      const taken = m.stations.map((st) => [X(st.x) + 13, Y(st.y) - 13, 190]);
      const small = (text, x, y) => {
        const wd = text.length * 6.2;
        if (taken.some((t) => Math.abs(t[1] - y) < 13 && x < t[0] + t[2] && t[0] < x + wd)) return;
        taken.push([x, y, wd]); label(text, x, y, 'left', 11, '#5a5244', false);
      };
      for (const st of m.closed) { dot(X(st.x), Y(st.y), 3, '#efe9da', '#6b5f4a'); small(st.name + ' (closed 1948)', X(st.x) + 8, Y(st.y) + 11); }
      for (const x of m.crossings) if (!m.closed.some((st) => st.name === x.name)) small(x.name, X(x.x) + 8, Y(x.y) - 9);
      m.stations.forEach((st, i) => {
        if (st.s < lo - 60 || st.s > hi + 60) return;
        const end = i === menu.from || i === menu.to;
        dot(X(st.x), Y(st.y), end ? 8 : 5, i === menu.from ? '#3f9a55' : i === menu.to ? '#c2532f' : '#fff', i === menu.from ? '#1f5a30' : '#7a2c14');
        label(st.name + (i === menu.from ? ' — start' : i === menu.to ? ' — destination' : ''), X(st.x) + 13, Y(st.y) - 13, 'left', 14, '#33200f', true);
      });
      const miles = ((hi - lo) / 1609.344).toFixed(1);
      label(a.name + ' to ' + b.name + ', ' + miles + ' miles ' + (b.s > a.s ? 'northbound' : 'southbound') + '. Streets and buildings © OpenStreetMap contributors.', w / 2, h - 12, 'center', 12, '#4d463a', false);
    }
  };
  const refresh = () => {
    $('from').value = menu.from; $('to').value = menu.to;
    const ready = menu.from >= 0 && menu.to >= 0;
    $('start').disabled = !ready;
    $('whole').textContent = menu.whole ? (ready ? 'Show the run chosen' : 'Show the whole line') : 'Show the whole line';
    $('whole').disabled = !ready;
    $('hint').textContent = menu.from < 0 ? 'Choose where to start.' : menu.to < 0 ? 'Now choose where to run to.' : '';
    const t = when();
    $('info').innerHTML = longDate(t.date) + ', ' + clock12(t.seconds) + '<br>' + seasonOf(t.m) + ' · ' + t.zone.name + '<br>sunrise ' + hm(t.rise) + ' a.m. · sunset ' + hm(t.set - 12) + ' p.m.';
    drawMap();
  };
  $('date').onchange = $('time').onchange = refresh;
  $('whole').onclick = () => { menu.whole = !menu.whole; refresh(); };
  const mapPos = (e) => { const r = $('map').getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; };
  const hitAt = (e) => { const [x, y] = mapPos(e); const h = menu.hit.find((p) => (p.x - x) ** 2 + (p.y - y) ** 2 < 15 * 15); return h ? h.i : -1; };
  $('map').onmousemove = (e) => { const i = hitAt(e); if (i !== menu.hover) { menu.hover = i; $('map').style.cursor = i >= 0 ? 'pointer' : 'default'; drawMap(); } };
  $('map').onclick = (e) => {
    const i = hitAt(e);
    if (i < 0) return;
    if (menu.from < 0 || (menu.from >= 0 && menu.to >= 0)) { menu.from = i; menu.to = -1; menu.whole = true; }
    else if (i !== menu.from) { menu.to = i; menu.whole = false; }
    refresh();
  };
  addEventListener('resize', drawMap);
  const openMenu = (open) => { menu.open = open; $('menu').classList.toggle('hidden', !open); if (open) refresh(); };
  $('start').onclick = () => {
    const t = when();
    wasm.el_configure(menu.from, menu.to, t.doy, t.seconds, t.zone.dst);
    run = { date: t.date, seconds: t.seconds };
    openMenu(false);
  };
  refresh();

  const KEYS = { KeyW: 1, ArrowUp: 1, KeyS: 2, ArrowDown: 2, Space: 3, KeyC: 4, KeyR: 5, KeyB: 6 };
  addEventListener('keydown', (e) => {
    if (e.code === 'Escape') { openMenu(!menu.open || !run ? true : false); return; }
    if (menu.open) return;
    const k = KEYS[e.code]; if (k) { if (!e.repeat) wasm.el_key(k, 1); e.preventDefault(); }
  });
  addEventListener('keyup', (e) => { const k = KEYS[e.code]; if (k) wasm.el_key(k, 0); });

  const CAMS = ['cab', 'behind', 'lineside', 'front', 'broadside', 'overhead'];
  const hud = () => {
    views(); const h = f32.subarray(wasm.el_hud() >> 2, (wasm.el_hud() >> 2) + 16);
    $('mph').textContent = Math.round(Math.abs(h[0]) / 0.44704);
    const lever = h[4];
    $('state').textContent = h[9] ? 'EMERGENCY' : lever > 0.01 ? 'power ' + Math.round(lever * 100) + '%' : lever < -0.01 ? 'brake ' + Math.round(-lever * 100) + '%' : 'coasting';
    const bar = $('leverbar');
    bar.style.left = (lever < 0 ? 50 + lever * 50 : 50) + '%'; bar.style.width = Math.abs(lever) * 50 + '%';
    bar.style.background = lever < 0 ? '#d9694a' : '#5fae6b';
    $('pos').textContent = (h[1] / 1609.344).toFixed(2) + ' of ' + (h[2] / 1609.344).toFixed(2) + ' mi';
    $('grade').textContent = 'grade ' + (h[3] * 100 >= 0 ? '+' : '') + (h[3] * 100).toFixed(1) + '%';
    $('next').textContent = h[8] >= 0 ? 'next stop ' + (h[8] / 1609.344).toFixed(2) + ' mi' : 'end of the track built so far';
    if (h[10]) {
      const arrived = h[10] === h[12] && h[11] > 0;
      $('state').textContent = (arrived ? 'Arrived at ' : 'Stopped at ') + STATIONS[h[10] - 1] + (h[11] > 0 ? ' ✓' : '');
      $('next').textContent = arrived ? 'run complete — Esc for the menu' : h[11] > 0 ? 'station stops made: ' + (h[11] | 0) : 'for ' + STATIONS[h[12] - 1];
    }
    $('cam').textContent = CAMS[h[7] | 0] + ' · ' + (h[6] | 0) + ' sections';
    $('clock').textContent = clock12(h[13]) + (run ? ' · ' + longDate(run.date) : '') + ' · to ' + STATIONS[h[12] - 1];
  };

  let last = performance.now();
  const frame = (now) => {
    const dpr = Math.min(devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * dpr), h = Math.round(canvas.clientHeight * dpr);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    wasm.el_frame(menu.open ? 0 : (now - last) / 1000, w, h); last = now;
    hud();
    requestAnimationFrame(frame);
  };
  requestAnimationFrame(frame);
  window.electroliner = { wasm, stats, memory, menu, version };      // for checks from the console
})();
