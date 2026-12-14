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
    uniform mat4 uMV, uProj; uniform vec3 uSun, uUp, uSunCol, uSkyAmb, uGndAmb; uniform float uUnlit;
    out vec4 vColor; out vec3 vView;
    void main() {
      vec4 v = uMV * vec4(aPos, 1.0);
      vec3 light = mix(uGndAmb, uSkyAmb, 0.5 + 0.5 * dot(aNormal, uUp)) + uSunCol * max(dot(aNormal, uSun), 0.0);
      vColor = vec4(aColor.rgb * mix(light, vec3(1.0), uUnlit), aColor.a);
      vView = v.xyz;
      gl_Position = uProj * v;
    }`;
  const FS = `#version 300 es
    precision highp float;
    in vec4 vColor; in vec3 vView; uniform vec3 uFogCol; uniform float uFogK, uUnlit; out vec4 o;
    void main() {
      float d = length(vView) * uFogK;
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
  for (const n of ['uMV', 'uProj', 'uSun', 'uUp', 'uSunCol', 'uSkyAmb', 'uGndAmb', 'uFogCol', 'uFogK', 'uUnlit']) U[n] = gl.getUniformLocation(prog, n);

  let memory, f32, u8;
  const views = () => { if (!f32 || f32.buffer !== memory.buffer) { f32 = new Float32Array(memory.buffer); u8 = new Uint8Array(memory.buffer); } };
  const meshes = new Map(); let nextMesh = 1;
  const stats = { meshes: 0, draws: 0 };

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
      views(); const e = f32.subarray(p >> 2, (p >> 2) + 29);
      gl.viewport(0, 0, w, h);
      gl.depthMask(true); gl.clearColor(e[25], e[26], e[27], 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      gl.uniformMatrix4fv(U.uProj, false, e.subarray(0, 16));
      gl.uniform3fv(U.uSunCol, e.subarray(16, 19)); gl.uniform3fv(U.uSkyAmb, e.subarray(19, 22));
      gl.uniform3fv(U.uGndAmb, e.subarray(22, 25)); gl.uniform3fv(U.uFogCol, e.subarray(25, 28));
      gl.uniform1f(U.uFogK, e[28]);
      gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.polygonOffset(-2, -8);
      stats.draws = 0;
    },
    gfx_draw(id, p, first, count, flags) {
      const m = meshes.get(id); if (!m) return;
      views(); const x = f32.subarray(p >> 2, (p >> 2) + 22);
      const blend = flags & 1, sky = flags & 2;
      gl.uniformMatrix4fv(U.uMV, false, x.subarray(0, 16));
      gl.uniform3fv(U.uSun, x.subarray(16, 19)); gl.uniform3fv(U.uUp, x.subarray(19, 22));
      gl.uniform1f(U.uUnlit, flags & 6 ? 1 : 0);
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

  const KEYS = { KeyW: 1, ArrowUp: 1, KeyS: 2, ArrowDown: 2, Space: 3, KeyC: 4, KeyR: 5, KeyB: 6 };
  addEventListener('keydown', (e) => { const k = KEYS[e.code]; if (k) { if (!e.repeat) wasm.el_key(k, 1); e.preventDefault(); } });
  addEventListener('keyup', (e) => { const k = KEYS[e.code]; if (k) wasm.el_key(k, 0); });

  const $ = (id) => document.getElementById(id);
  const CAMS = ['cab', 'behind', 'lineside', 'front', 'broadside', 'overhead'];
  const hud = () => {
    views(); const h = f32.subarray(wasm.el_hud() >> 2, (wasm.el_hud() >> 2) + 12);
    $('mph').textContent = Math.round(Math.abs(h[0]) / 0.44704);
    const lever = h[4];
    $('state').textContent = h[9] ? 'EMERGENCY' : lever > 0.01 ? 'power ' + Math.round(lever * 100) + '%' : lever < -0.01 ? 'brake ' + Math.round(-lever * 100) + '%' : 'coasting';
    const bar = $('leverbar');
    bar.style.left = (lever < 0 ? 50 + lever * 50 : 50) + '%'; bar.style.width = Math.abs(lever) * 50 + '%';
    bar.style.background = lever < 0 ? '#d9694a' : '#5fae6b';
    $('pos').textContent = (h[1] / 1609.344).toFixed(2) + ' of ' + (h[2] / 1609.344).toFixed(2) + ' mi';
    $('grade').textContent = 'grade ' + (h[3] * 100 >= 0 ? '+' : '') + (h[3] * 100).toFixed(1) + '%';
    $('next').textContent = h[8] >= 0 ? 'next stop ' + (h[8] / 1609.344).toFixed(2) + ' mi' : 'end of the track built so far';
    if (h[10]) { $('state').textContent = 'Stopped at ' + ['Howard Street', 'Dempster Street', 'Harmswoods'][h[10] - 1] + ' ✓'; $('next').textContent = 'station stops made: ' + (h[11] | 0); }
    $('cam').textContent = CAMS[h[7] | 0] + ' · ' + (h[6] | 0) + ' sections';
  };

  let last = performance.now();
  const frame = (now) => {
    const dpr = Math.min(devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * dpr), h = Math.round(canvas.clientHeight * dpr);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    wasm.el_frame((now - last) / 1000, w, h); last = now;
    hud();
    requestAnimationFrame(frame);
  };
  requestAnimationFrame(frame);
  window.electroliner = { wasm, stats, memory };      // for checks from the console
})();
