// Browser host for electroliner.wasm: the WebGL 2 drawing backend, input and the HUD.
'use strict';
// Every file is asked for by version, so a browser never pairs a new page with an old script, program or map.
const VQ = '?v=' + (new URL(document.currentScript.src).searchParams.get('v') || Date.now());
const OWN = (VQ.match(/^\?v=(\d+\.\d+\.\d+)$/) || [])[1] || '';   // this script's own version (index.html's stamp)
(async function () {
  const { T, TH, num, safe } = Words;      // every word the page shows, by its label, in the reader's language (web/words.js; the words themselves are in lang/). TH and safe: for what is put together as HTML
  const canvas = document.getElementById('view');
  const fail = (msg) => { for (const id of ['loading', 'title']) { const l = document.getElementById(id); if (l) l.remove(); } const e = document.getElementById('err'); e.style.display = 'flex'; e.textContent = msg; };
  // The loading screen (index.html) goes up when the first run is begun, which is when the simulator is fetched and
  // started (bringSim, below): its bar fills as the simulator comes down (the file's size is written into the page
  // when it is built: the server sends it compressed, and the size it gives is then the compressed one), goes on as the
  // simulator is set up and the run's stretch of the line is built, piece by piece (byPieces, below), and the screen goes once
  // the first picture is drawn. The bar slides to each new place in SLIDE thousandths of a second, by an animation of its
  // transform, which the browser carries on with by itself while the page is at work; each begins where the last has got to by
  // the page's own clock. (Left to a CSS transition the bar slipped back after a long piece of work: it began again from where
  // the page had last seen it.)
  const loadEl = document.getElementById('loading');
  const loadingUp = () => !!loadEl && loadEl.isConnected && loadEl.classList.contains('on');
  const SLIDE = 300, slid = { from: 0, to: 0, at: 0, run: null };
  const loading = (f, what) => {                        // (true while the screen is up)
    if (!loadingUp()) return false;
    if (what && document.getElementById('loadwhat').textContent !== what) document.getElementById('loadwhat').textContent = what;
    f = Math.max(0, Math.min(1, f)); if (f > slid.to && f < slid.to + 0.004) return true;      // (the download comes in some hundreds of parts)
    const bar = document.getElementById('loadbar'), at = (v) => 'translateX(' + (100 * v - 100).toFixed(2) + '%)', now = document.timeline.currentTime;
    slid.from += (slid.to - slid.from) * Math.min(1, (now - slid.at) / SLIDE); slid.to = f; slid.at = now;
    if (slid.run) slid.run.cancel();      // (with two of them on the go the browser leaves both to the page)
    bar.style.transform = at(f); slid.run = bar.animate([{ transform: at(slid.from) }, { transform: at(f) }], { duration: SLIDE }); slid.run.startTime = now;
    return true;
  };
  const painted = (set) => new Promise((ok) => requestAnimationFrame(() => { if (set) set(); setTimeout(ok, 0); }));        // (so that the screen shows a step before a long one blocks; set: what sets it, called as the frame begins)
  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false, powerPreference: 'high-performance' });      // (a computer with two graphics chips is asked for the faster)
  if (!gl) return fail(T('loading.no_webgl'));

  // Per-vertex lighting (hemisphere ambient plus sun), per-pixel fog. No textures.
  // The program is made in two forms from the one text. The plain one draws every frame by day, and every frame at all unless
  // the dynamic lights are switched on in Settings. The other (BEAM defined) adds up to four spotlights worked out for each
  // pixel, trains' headlights (src/gfx.h, ENV_BEAM; src/sim.cpp, beams_collect, where their figures are): it is made only
  // when one of the two settings is first switched on and used only for the frames that have a light, so that with the
  // settings off, and by day, the picture and its cost are what they were before there were any. For the lights each pixel
  // needs the surface's own colour and its normal, which the plain form does not carry: two more varyings (vAlb: the
  // colour, black where the lights are not to light it, which is a lamp, a lit window, a lamplit or floodlit face, stained
  // glass; vNrm: the normal in the eye's space).
  const VS = `
    layout(location=0) in vec3 aPos; layout(location=1) in vec4 aNormal; layout(location=2) in vec4 aColor;
    uniform mat4 uMV, uProj; uniform vec3 uSun, uUp, uSunCol, uSkyAmb, uGndAmb; uniform float uUnlit, uLit, uIndoor, uDim, uNight, uFocal, uSnow;
    // windows and what else is laid flat on a wall (src/gfx.h, marks: the numbers and the colours are the same there)
    const vec3 STONE = vec3(206.0, 200.0, 186.0) / 255.0, WOOD = vec3(226.0, 224.0, 214.0) / 255.0, STEEL = vec3(97.0, 107.0, 102.0) / 255.0, PANE = vec3(34.0, 40.0, 46.0) / 255.0, SNOW = vec3(224.0, 228.0, 238.0) / 255.0;
    const vec4 PITCH = vec4(3.6, 2.9, 2.5, 4.2), PIER = vec4(0.60, 0.97, 0.77, 0.35), SHARE = vec4(0.66, 0.33, 0.38, 0.83);
    out vec4 vColor; out vec3 vView; out float vLamp;
    #ifdef BEAM
    out vec3 vAlb, vNrm;
    #endif
    void main() {
      // A corner of a lamp's halo (src/gfx.h, halo: the figures are the same there, and src/gfx_soft.cpp does the same step for
      // step): the fourth byte of its normal is below zero. The vertex stands at the lamp; its corner is put off it in the
      // picture's plane, so that the one face is round from wherever it is seen, and a lamp that shines one way shows none
      // from behind (by the angle at the lamp between its axis and the eye).
      if (aNormal.w < 0.0) {
        int code = int(aNormal.z * 127.0 + 127.5), kind = code / 48;
        float turn = float(code - kind * 48) * (6.2831853 / 48.0), reach = (floor(0.5 - aNormal.w * 127.0) - 1.0) / 64.0 * length(uMV[0].xyz);
        vec3 c = (uMV * vec4(aPos, 1.0)).xyz, off = reach * vec3(cos(turn), sin(turn), 0.0); float away = max(length(c), 0.001), shown = 1.0, lift = 0.25;
        if (kind > 0) {
          vec3 ax = vec3(aNormal.xy, 1.0 - abs(aNormal.x) - abs(aNormal.y));     // the lamp's axis, folded back off the square
          if (ax.z < 0.0) ax.xy = (1.0 - abs(ax.yx)) * vec2(ax.x < 0.0 ? -1.0 : 1.0, ax.y < 0.0 ? -1.0 : 1.0);
          ax = mat3(uMV) * ax; ax /= max(length(ax), 0.000001);
          float ca = dot(ax, -c) / away;
          if (kind == 1) { shown = smoothstep(0.0, 0.7071, ca); lift = min(max(-dot(off, ax), 0.0) / max(ca, 0.001), 12.0 * reach); }     // a beam: whole within 45 degrees of its axis, nothing from 90; never behind its lamp's face
          else shown = smoothstep(-0.5, 0.0, ca);                                // under a shade: whole up to level with it, nothing from 30 degrees above
        }
        vec3 p = shown > 0.0 ? c + off : c;
        // its depth alone is that of a place nearer the eye on the line of sight; its place and its share of the picture's depth
        // (w) are its own, so that the colours run evenly across the face
        vec4 q = uProj * vec4(p, 1.0), fore = uProj * vec4(p * (1.0 - min(lift, 0.5 * away) / max(length(p), 0.001)), 1.0);
        vColor = vec4(aColor.rgb, aColor.a * shown); vLamp = 0.0; vView = p;
        #ifdef BEAM
        vAlb = vec3(0.0); vNrm = vec3(0.0, 0.0, 1.0);
        #endif
        gl_Position = vec4(q.xy, max(fore.z / fore.w, -0.9999) * q.w, q.w);
        return;
      }
      // col: the face's own colour, day: what daylight sees of it; burns: how far it is lit with its lamp, full: how much of the lamp's light it has
      vec3 at = aPos, col = aColor.rgb, day = col; float burns = 1.0, full = 1.0, up = 0.0;
      int mark = int(aNormal.w * 127.0 + 0.5) - 32;
      if (mark > 0 && mark < 16) {
        up = mark < 4 ? float(mark) : mark < 6 ? 1.0 : mark < 8 ? 3.0 : 2.0;
        if (mark > 3) {
          // how many pixels a metre along the wall has here
          vec3 along = normalize(vec3(-aNormal.z, 0.0, aNormal.x)), e = (uMV * vec4(aPos, 1.0)).xyz, t = mat3(uMV) * along; float w = max(-e.z, 1.0), px = length(t.xy * w + e.xy * t.z) * uFocal / (w * w);
          float hall = step(0.5, aColor.r); vec3 pane = min((aColor.r - hall * 128.0 / 255.0) * vec3(1.0, 40.0 / 34.0, 46.0 / 34.0), vec3(62.0 / 255.0));      // (hall: src/gfx.h, WIN_HALL)
          float own = smoothstep(1.2, 3.6, px);      // (a frame or a bar 7 cm wide: a twelfth of a pixel to a quarter)
          if (mark < 6) day = col = mix(aColor.rgb, mark == 4 ? STONE : WOOD, own);
          else if (mark < 8) { day = col = mix(pane, mark == 6 ? STEEL : WOOD, own); burns = 1.0 - own; full = mix(1.0, 0.62, hall); }
          else {
            int k = (mark - 8) >> 1, c = int(aColor.g * 255.0 + 0.5) * 256 + int(aColor.b * 255.0 + 0.5); float f = 1.0 - smoothstep(2.5, 4.0, px * PITCH[k]);
            vec3 wall = vec3(float(c >> 11) / 31.0, float((c >> 5) & 63) / 63.0, float(c & 31) / 31.0);
            col = pane; day = mix(pane, mix(wall, PANE, SHARE[k]), f); full = mix(1.0, SHARE[k], f) * mix(1.0, 0.62, hall); at += along * ((mark & 1) == 1 ? PIER[k] : -PIER[k]) * f;
          }
        }
      }
      if (mark > 16 && mark < 21) day = mix(day, SNOW, uSnow * 0.25 * float(mark - 16));     // a roof that snow lies on, while it does (src/gfx.h, SNOW_MARK)
      vec4 v = uMV * vec4(at, 1.0);
      // a normal of length 2 marks a surface that a lamp lights (a room's wall or floor), not a lamp: see below (the normal
      // comes as its direction in xyz and its length over 4 in w)
      float nlen = aNormal.w * 4.0; vec3 nrm = aNormal.xyz / max(length(aNormal.xyz), 0.0001); bool glass = nlen > 2.5, surf = nlen > 1.75 && !glass;
      if (mark == 16 && dot(mat3(uMV) * nrm, v.xyz) > 0.0) nrm = -nrm;     // a face lit on the side one sees (src/gfx.h, LIT_SEEN): turned to the eye
      vec3 light = mix(uGndAmb, uSkyAmb, 0.5 + 0.5 * dot(nrm, uUp)) + uSunCol * max(dot(nrm, uSun), 0.0);
      // in opaque geometry alpha is a lamp's threshold: the vertex glows once uLit passes it (1/255: always)
      light = mix(light, max(light, vec3(0.60, 0.52, 0.40)), uIndoor);     // indoors after dark: the car's own lamps
      light *= uDim;     // seen from inside the car
      float lamp = aColor.a + 0.002 < uLit || abs(aColor.a - 0.0039) < 0.0015 ? 1.0 : 0.0;     // alpha 1/255: a lamp that burns day and night (a train's)
      vec3 lit = day * mix(light, vec3(1.0), uUnlit);
      // a lamp glows warm white, unless it is a red one (a tail marker)
      vec3 glow = col.g < col.r * 0.35 ? col * 1.25 : (col * 0.75 + 0.69) * vec3(1.0, 0.82, 0.55);
      // ... and a lamplit surface shows its own colour in that warm light, no brighter
      // a window pane (a lamp of a dark colour) is a lit room seen through glass, not a bulb: dimmer, and by how much goes by
      // the pane's own shade, which varies from window to window
      if (max(col.r, max(col.g, col.b)) < 0.25 && col.g >= col.r * 0.35) glow *= (0.46 + 2.3 * col.r) * full;
      if (surf) glow = (col * 1.25 + 0.10) * vec3(1.0, 0.86, 0.62);
      // a floodlit face (the floodlit tops' threshold, 150/255, on a face not dark): lit from outside, by floodlights, so its own
      // colour in their warm light, a little under a lit window; not a lamp's glare, which turned white stone to a glowing cut-out
      bool flood = abs(aColor.a - 150.0 / 255.0) < 0.5 / 255.0 && max(col.r, max(col.g, col.b)) >= 0.25;
      if (flood) glow = col * 0.66 * vec3(1.0, 0.90, 0.74) + vec3(0.03, 0.025, 0.015);
      if (surf) burns *= 1.0 - max(aNormal.w * 127.0 - 64.0, 0.0) / 16.0;     // how much of its lamp's light a lamplit surface has: a floodlight fading up a wall (src/gfx.h, LIT_PARTS)
      lamp *= burns;
      vColor = vec4(mix(lit, glow, lamp), aColor.a);
      vLamp = surf ? 0.0 : flood ? 0.5 * lamp : lamp;
      // stained glass (a normal of length 3): dark and jewel-coloured by day; after dark lit from within, glowing in its own colours
      if (glass) { float on = clamp((uNight - 0.10) * 2.5, 0.0, 1.0); vColor = vec4(mix(lit, col * 2.9 + vec3(0.03, 0.025, 0.012), on), aColor.a * (1.0 - 0.34 * on)); vLamp = on; }
      vView = v.xyz;
      #ifdef BEAM
      vAlb = glass ? vec3(0.0) : day * (1.0 - lamp); vNrm = mat3(uMV) * nrm;
      #endif
      gl_Position = uProj * v;
      gl_Position.z -= up * 9.5e-7 * gl_Position.w;     // each layer eight steps of the depth buffer nearer than it lies: from far off it cannot tell a few centimetres apart
    }`;
  const FS = `
    precision highp float;
    in vec4 vColor; in vec3 vView; in float vLamp; uniform vec3 uFogCol; uniform float uFogK, uUnlit, uFade; out vec4 o;
    #ifdef BEAM
    // uBeamN: how many lights this draw is lit by (all the frame has, or none: gfx_draw). uBeamCone: the cosines of a beam's
    // inner and outer half-angles and of the spill's, and the spill's share; uBeamFall: 1 / d0^2, 1 / reach^2, and what a
    // face edge-on to a lamp still catches; uBeamFloor: each light's floor, a plane below its train's track under which it
    // lights nothing (src/gfx.h, ENV_BEAM)
    in vec3 vAlb, vNrm; uniform vec3 uBeamPos[4], uBeamDir[4], uBeamCol[4], uBeamFall; uniform vec4 uBeamCone, uBeamFloor[4]; uniform int uBeamN;
    #endif
    void main() {
      // the haze goes by the distance alone, one law for everything (src/gfx.h, HAZE_KNEE and HAZE_EVEN); a lamp's is 0.45 of its distance
      float hz = length(vView) * (1.0 - 0.55 * vLamp), d = min(hz, 2200.0) * uFogK;
      float f = mix(exp(-d * d - max(hz - 2200.0, 0.0) * 0.462 * uFogK), 1.0, uUnlit);
      // pools of lamplight on the ground fade out with distance: far off, only the lamp itself shows
      // a mesh that melts away (uFade 2: the rows of a field's crop) is whole to 110 m and gone at 260 m (src/gfx.h, DRAW_MELT)
      float fade = uFade > 1.5 ? clamp((260.0 - length(vView)) / 150.0, 0.0, 1.0) : mix(1.0, clamp((380.0 - length(vView)) / 240.0, 0.0, 1.0), uFade);
      #ifdef BEAM
      vec3 c = vColor.rgb;
      if (uBeamN > 0) {
        vec3 n = normalize(vNrm), sum = vec3(0.0); if (dot(n, vView) > 0.0) n = -n;     // the side of the face the eye sees
        for (int i = 0; i < 4; i++) {
          if (i >= uBeamN) break;
          vec3 L = uBeamPos[i] - vView; float d2 = dot(L, L); L *= inversesqrt(max(d2, 0.0001));
          float ca = -dot(L, uBeamDir[i]);                               // the cosine of the angle off the beam's middle
          if (ca > uBeamCone.z && d2 * uBeamFall.y < 1.0) {
            float cone = smoothstep(uBeamCone.y, uBeamCone.x, ca) + uBeamCone.w * smoothstep(uBeamCone.z, uBeamCone.y, ca);
            float w = 1.0 - d2 * uBeamFall.y, att = w * w / (1.0 + d2 * uBeamFall.x);
            float fl = clamp(dot(uBeamFloor[i].xyz, vView) + uBeamFloor[i].w, 0.0, 1.0);     // nothing far below its track
            float nl = dot(n, L), face = (uBeamFall.z + (1.0 - uBeamFall.z) * max(nl, 0.0)) * clamp(1.0 + 20.0 * nl, 0.0, 1.0);     // a face turned away from the lamp: nothing, from three degrees past edge-on
            sum += uBeamCol[i] * (cone * att * fl * face);
          }
        }
        c += vAlb * sum;                                                 // the surface's own colour in the lamps' light; no shadows
      }
      o = vec4(mix(uFogCol, c, f), vColor.a * fade);
      #else
      o = vec4(mix(uFogCol, vColor.rgb, f), vColor.a * fade);
      #endif
    }`;
  const compile = (type, src) => {
    const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
    return s;
  };
  // One form of the program, with its uniforms' places: the plain one, or the one with the beam
  const makeProgram = (beam) => {
    const head = '#version 300 es\n' + (beam ? '#define BEAM\n' : ''), prog = gl.createProgram();
    gl.attachShader(prog, compile(gl.VERTEX_SHADER, head + VS)); gl.attachShader(prog, compile(gl.FRAGMENT_SHADER, head + FS));
    gl.linkProgram(prog);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog));
    const U = {};
    for (const n of ['uMV', 'uProj', 'uSun', 'uUp', 'uSunCol', 'uSkyAmb', 'uGndAmb', 'uFogCol', 'uFogK', 'uUnlit', 'uLit', 'uFade', 'uIndoor', 'uDim', 'uNight', 'uFocal', 'uSnow'].concat(beam ? ['uBeamN', 'uBeamPos', 'uBeamDir', 'uBeamCol', 'uBeamCone', 'uBeamFall', 'uBeamFloor'] : [])) U[n] = gl.getUniformLocation(prog, n);
    return { prog, U, beam };
  };
  let plainProgram;
  try { plainProgram = makeProgram(false); } catch (x) { return fail(x.message); }
  // The form with the lights: made when one of the settings is first switched on (setBeam, below), or at the first frame that
  // has a light if it was not; null if it cannot be made (then the frames are drawn plain: no lights, and nothing else amiss).
  let beamProgram, beamN = 0;       // beamN: how many lights this frame has (0: it is drawn by the plain program)
  const withBeam = () => { if (beamProgram === undefined) { try { beamProgram = makeProgram(true); } catch (x) { beamProgram = null; console.warn('the dynamic lights: ' + x.message); } } return beamProgram; };
  let active = plainProgram, U = active.U;
  gl.useProgram(active.prog);

  let memory, f32, u8;
  const views = () => { if (!f32 || f32.buffer !== memory.buffer) { f32 = new Float32Array(memory.buffer); u8 = new Uint8Array(memory.buffer); } };
  const meshes = new Map(); let nextMesh = 1;
  const stats = { meshes: 0, draws: 0, tris: 0, meshBytes: 0 }; let lit = 0;      // meshBytes: the vertex and index data handed to the graphics card and not yet let go

  // What the graphics card was last told for a draw. A frame has some hundreds of draws and most are alike, so only what differs from the draw before is told again (until 0.3.4 all of it was, some
  // fifteen calls a draw): the flags with all that hangs on them, and the sun's and the sky's way, which are the mesh's own where it is turned (a vehicle, a train)
  const told = { flags: -1, ways: new Float32Array(6) }, toldSun = told.ways.subarray(0, 3), toldUp = told.ways.subarray(3), MV = new Float32Array(16);
  const tellAll = () => { told.flags = -1; told.ways.fill(NaN); };
  // a mesh's place on the graphics card: v and x are the bytes of its vertices and indices, or how many there will be
  const meshMake = (v, x, bytes) => {
    const vao = gl.createVertexArray(); gl.bindVertexArray(vao);
    const vbo = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    // 20 bytes a vertex (GpuVertex, src/gfx.h): position, the normal in four signed bytes, colour
    gl.bufferData(gl.ARRAY_BUFFER, v, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 20, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.BYTE, true, 20, 12);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, 16);
    const ibo = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, x, gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    meshes.set(nextMesh, { vao, vbo, ibo, bytes }); stats.meshes = meshes.size; stats.meshBytes += bytes;
    return nextMesh++;
  };
  // all that hangs on a draw's flags (src/gfx.h, DRAW_BLEND and the rest)
  const drawAs = (flags) => {
    const blend = flags & 1, sky = flags & 2;
    if (beamN) gl.uniform1i(U.uBeamN, flags & 502 ? 0 : beamN);      // not the sky, a glow, what is seen through haze, a car's inside or the name boards (src/gfx.h, DRAW_NO_BEAM: 2 + 4 + 16 + 32 + 64 + 128 + 256)
    gl.uniform1f(U.uUnlit, flags & 6 ? 1 : 0); gl.uniform1f(U.uLit, flags & 7 ? 0 : lit); gl.uniform1f(U.uNight, flags & 6 ? 0 : lit); gl.uniform1f(U.uFade, flags & 512 ? 2 : (flags & 13) === 5 ? 1 : 0); gl.uniform1f(U.uIndoor, (flags & 32) && lit > 0.002 ? 1 : 0); gl.uniform1f(U.uDim, flags & 64 ? 0.82 : flags & 128 ? 0.42 + 0.58 * Math.min(1, lit * 4) : 1);
    if (sky || (flags & 256)) gl.disable(gl.DEPTH_TEST); else gl.enable(gl.DEPTH_TEST);      // 256: drawn over everything (the name boards)
    gl.depthMask(!blend && !sky);
    // lamplight lies clear of the ground and needs no bias, which let it show through a hill crest
    if (blend) { gl.enable(gl.BLEND); if (flags & 4) gl.disable(gl.POLYGON_OFFSET_FILL); else gl.enable(gl.POLYGON_OFFSET_FILL); }
    else { if (flags & 512) gl.enable(gl.BLEND); else gl.disable(gl.BLEND); gl.disable(gl.POLYGON_OFFSET_FILL); }
  };
  const env = {
    m_sin: Math.sin, m_cos: Math.cos, m_tan: Math.tan, m_exp: Math.exp, m_log: Math.log,
    gfx_mesh_create(vptr, nv, iptr, ni) {
      views(); return meshMake(u8.subarray(vptr, vptr + nv * 20), u8.subarray(iptr, iptr + ni * 4), nv * 20 + ni * 4);
    },
    // one that comes a little at a time in a run, so that no frame has megabytes to hand over: its room, then its parts
    gfx_mesh_room(nv, ni) { return meshMake(nv * 20, ni * 4, nv * 20 + ni * 4); },
    gfx_mesh_fill(id, v0, vptr, nv, i0, iptr, ni) {
      const m = meshes.get(id); if (!m) return; views();
      if (nv) { gl.bindBuffer(gl.ARRAY_BUFFER, m.vbo); gl.bufferSubData(gl.ARRAY_BUFFER, v0 * 20, u8.subarray(vptr, vptr + nv * 20)); }
      if (ni) { gl.bindVertexArray(m.vao); gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, i0 * 4, u8.subarray(iptr, iptr + ni * 4)); gl.bindVertexArray(null); }
    },
    gfx_mesh_destroy(id) {
      const m = meshes.get(id); if (!m) return;
      gl.deleteVertexArray(m.vao); gl.deleteBuffer(m.vbo); gl.deleteBuffer(m.ibo);
      meshes.delete(id); stats.meshes = meshes.size; stats.meshBytes -= m.bytes;
    },
    gfx_begin(w, h, p) {
      views(); const e = f32.subarray(p >> 2, (p >> 2) + 92);
      // the frame's program: the plain one, unless the simulator sends lights (src/gfx.h, ENV_BEAM: how many at 32, none by
      // day and with the settings off; then what all share, and each one's place, direction, colour and floor). A simulator
      // from before there were lights sends none of this, and is not asked
      const want = wasm && wasm.el_beam && e[32] > 0 && withBeam() || plainProgram;
      if (want !== active) { active = want; U = active.U; gl.useProgram(active.prog); }
      beamN = active.beam ? Math.min(4, e[32] | 0) : 0;
      if (beamN) {
        gl.uniform4fv(U.uBeamCone, e.subarray(33, 37)); gl.uniform3fv(U.uBeamFall, e.subarray(37, 40));
        gl.uniform3fv(U.uBeamPos, e.subarray(40, 52)); gl.uniform3fv(U.uBeamDir, e.subarray(52, 64)); gl.uniform3fv(U.uBeamCol, e.subarray(64, 76)); gl.uniform4fv(U.uBeamFloor, e.subarray(76, 92));
      }
      gl.viewport(0, 0, w, h);
      gl.depthMask(true); gl.clearColor(e[25], e[26], e[27], 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      gl.uniformMatrix4fv(U.uProj, false, e.subarray(0, 16));
      gl.uniform3fv(U.uSunCol, e.subarray(16, 19)); gl.uniform3fv(U.uSkyAmb, e.subarray(19, 22));
      gl.uniform3fv(U.uGndAmb, e.subarray(22, 25)); gl.uniform3fv(U.uFogCol, e.subarray(25, 28));
      gl.uniform1f(U.uFogK, e[28]); lit = e[29]; gl.uniform1f(U.uSnow, e[30]); gl.uniform1f(U.uFocal, e[5] * h / 2);      // (pixels to a radian in the middle of the picture)
      gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.polygonOffset(-2, -8);
      stats.draws = stats.tris = 0; tellAll();
    },
    gfx_layer(p) {                                   // a nearer layer: new projection, depth cleared
      views(); gl.uniformMatrix4fv(U.uProj, false, f32.subarray(p >> 2, (p >> 2) + 16));
      gl.depthMask(true); gl.clear(gl.DEPTH_BUFFER_BIT); tellAll();
    },
    gfx_draw(id, p, first, count, flags) {
      const m = meshes.get(id); if (!m) return;
      views(); const x = p >> 2, w = told.ways;
      for (let k = 0; k < 16; k++) MV[k] = f32[x + k];
      gl.uniformMatrix4fv(U.uMV, false, MV);
      if (w[0] !== f32[x + 16] || w[1] !== f32[x + 17] || w[2] !== f32[x + 18] || w[3] !== f32[x + 19] || w[4] !== f32[x + 20] || w[5] !== f32[x + 21]) {
        for (let k = 0; k < 6; k++) w[k] = f32[x + 16 + k];
        gl.uniform3fv(U.uSun, toldSun); gl.uniform3fv(U.uUp, toldUp);
      }
      if (flags !== told.flags) { told.flags = flags; drawAs(flags); }
      gl.bindVertexArray(m.vao);
      gl.drawElements(gl.TRIANGLES, count, gl.UNSIGNED_INT, first * 4);
      stats.draws++; stats.tris += count / 3;
    },
    gfx_end() { gl.bindVertexArray(null); },
  };

  // The simulator is not there until the first run is begun (the chooser's Start): nothing of it is fetched, started or
  // built while the title screen and the chooser are up, so that Settings can be gone through first (the owner's
  // instruction, 22 December 2026). Until then wasm is null.
  let wasm = null, wasmBytes = null;
  // What Settings asks of the simulator (which buildings are left out, the name boards) is kept here by the name of the
  // simulator's function, and put to the simulator whenever there is one: at once if it is there, and to each one as it
  // is started (the first, when the first run is begun; a fresh one for the other line). A setting needs only to go through
  // toSim. `early` marks a setter the simulator takes before el_init: it is then called before it, so that the world is
  // built once, as set. The others write into what el_init makes (el_hide_sources, el_placards) and are called after it.
  const SIMSET = {};
  const putSim = (fn) => wasm[fn](...[].concat(SIMSET[fn].value)), toSim = (fn, value, early) => { SIMSET[fn] = { value, early: !!early }; if (wasm && wasm[fn]) putSim(fn); };      // (value: one number, or a list of them)
  const settingsToSim = (early) => { for (const fn in SIMSET) if (SIMSET[fn].early === early && wasm[fn]) putSim(fn); };
  // ---- Render quality (Settings): 0 Low, 1 Medium, 2 High, 3 Ultra, the default on every device (src/quality.h). ----
  // The choice is kept in the browser and put to the simulator as an early setting (el_quality before el_init), so that
  // nothing is ever built to another level: until el_init the level is only a stored number. Set again later, the
  // simulator lets go what it has built and builds it again to the new level at once, which takes a few seconds.
  // Each level's memory target, MB (the figures under the slider): the most the page should hold at that level, by heldBytes,
  // in a visit begun at it. Measured over a run from Roosevelt Road through the Loop to Howard Street, the heaviest of the
  // line (270, 366, 435 and 636 MB), and rounded up (docs/DATA.md).
  const QUALITY_MB = [300, 400, 500, 700];
  // Audio (Settings): the sound switch itself is web/sound.js's (kept there as `el-sound`: the Q key, the pad's and the
  // speaker buttons are the same switch); the menus' and the title screen's music has a switch of its own here, on by default.
  let menuMusic = true;
  try { menuMusic = localStorage.getItem('electroliner.menuMusic') !== '0'; } catch (x) {}
  let quality = 3;
  try { const q = parseInt(localStorage.getItem('electroliner.quality'), 10); if (q >= 0 && q <= 3) quality = q; } catch (x) {}
  toSim('el_quality', quality, true);
  // ---- The dynamic lights (Settings, under Graphics; both on unless switched off) ----
  // "Realistic headlights - your train" (the switch first named "Dynamic lights: self"): after dark the driven train's headlight lights what its beam falls on, worked out for each pixel
  // by the second form of the program (above), in place of the patch of light laid on the track. "Realistic headlights - other trains" (first "Dynamic lights: other"):
  // the headlights of the other trains do the same, the nearest three. Each choice is kept in the browser ('electroliner.beam'
  // and 'electroliner.beamOther', '1' or '0') and both are put to the simulator as one mask (el_beam: 1 self, 2 other), which
  // sends the lights with each frame that has any; a change takes effect at the next frame, nothing is rebuilt.
  const adv = { on: false };      // the advanced controls (Settings; kept in the browser, 'electroliner.advanced'): see ADVKEYS below
  try { adv.on = localStorage.getItem('electroliner.advanced') === '1'; } catch (x) {}
  const beam = { self: true, other: true };      // (both on unless switched off: the owner, 23 December 2026, after trying them: "make dynamic headlights the default to on for both self and other"; they were off by default in 0.2.74)
  try { beam.self = localStorage.getItem('electroliner.beam') !== '0'; beam.other = localStorage.getItem('electroliner.beamOther') !== '0'; } catch (x) {}
  if (beam.self || beam.other) withBeam();
  toSim('el_beam', (beam.self ? 1 : 0) | (beam.other ? 2 : 0));
  // Smoke from the landmarks' stacks (src/smoke.h): on unless switched off (the owner, 30 December 2026: "with option under graphics ... default to on")
  let smoke = true; try { smoke = localStorage.getItem('electroliner.smoke') !== '0'; } catch (x) {}
  toSim('el_smoke', smoke ? 1 : 0);
  // ---- The 'L' trains' traffic (Settings, under Simulation) ----
  // How often the CTA's computer-run trains are sent out: Low (half as many), Medium (as it has been, the default) or
  // Realistic (by day a North-South train every three minutes, the one figure found for 1950, where Medium has five).
  // The North Shore's trains keep their timetable at every level. Kept in the browser ('electroliner.traffic': 0, 1, 2)
  // and put to the simulator (el_traffic) before it starts and at any time after: trains are sent out at the new
  // intervals from then on, and a run begun afterwards starts with the lines filled at them. Nothing is rebuilt.
  const TRAFFIC = [T('set.traffic_low'), T('set.traffic_medium'), T('set.traffic_real')];
  let traffic = 1;
  try { const t = parseInt(localStorage.getItem('electroliner.traffic'), 10); if (t >= 0 && t <= 2) traffic = t; } catch (x) {}
  toSim('el_traffic', traffic, true);
  // What the page holds that it has a count of: the program's own memory (which only grows) and the mesh data handed to the
  // graphics card. The browser's own overhead comes on top, and no browser will say how much memory is free.
  const heldBytes = () => (memory ? memory.buffer.byteLength : 0) + stats.meshBytes, megabytes = (b) => T('unit.megabytes', { n: Math.round(b / 1048576) });
  const fetchSim = async () => {                        // the program's bytes, the loading screen's bar following them
    const res = await fetch('electroliner.wasm' + VQ);
    if (!res.ok) throw new Error('HTTP ' + res.status);
    // The bar goes by the file's own unpacked size, written into the page when it is built: the site sends the file
    // compressed, and the browser hands over only the unpacked bytes as they come. No size is shown: the words say what
    // is loading (the project owner, 25 December 2026).
    const enc = res.headers.get('Content-Encoding'), plain = !enc || enc === 'identity';
    const total = (loadEl && +loadEl.dataset.wasmBytes) || (plain && +res.headers.get('Content-Length')) || 0;
    let bytes;
    if (res.body && res.body.getReader) {
      const reader = res.body.getReader(), parts = []; let got = 0;
      for (;;) {
        const { done, value } = await reader.read(); if (done) break;
        parts.push(value); got += value.length;
        loading(total ? 0.3 * Math.min(got / total, 1) : 0, T('loading.download'));
      }
      bytes = new Uint8Array(got); let o = 0; for (const p of parts) { bytes.set(p, o); o += p.length; }
    } else bytes = await res.arrayBuffer();
    return bytes;
  };
  // The lines (src/line.h): 0 the main line, Chicago to Milwaukee; 1 the Evanston line, the 'L' from the Loop to Howard and
  // the Evanston branch on to Linden Avenue, Wilmette; 2 the Ravenswood line, the 'L' from the Loop to Clark Junction and the
  // branch on to Kimball and Lawrence Avenues. The simulator holds one line at a time: it is started on the line
  // chosen, and to change, the program is started afresh on the other from the bytes kept (the old one's meshes let go
  // first). Before the simulator has been fetched a change of line is only noted.
  let lineNow = 0;
  // A long job of the simulator's, its own setting-up or a run's: with the loading screen up it is done a piece at a time (src/sim.cpp, sim_piece), the bar going from `from` to `to` and the page
  // painted some six times a second; without it, at once. (Until 0.3.4 always at once: the page stood still for the seconds it took, and the bar with it.) A page that is not seen has no bar to move.
  const byPieces = async (job, from, to, what) => {
    if (!loadingUp()) { job(); return; }
    await painted(() => loading(from, what)); wasm.el_by_pieces(1); job();
    for (let done = 0; done < 1;) {
      const t = performance.now(); do done = wasm.el_piece(); while (done < 1 && (document.hidden || performance.now() - t < 150));
      await painted(() => loading(from + (to - from) * done, what));
    }
    wasm.el_by_pieces(0);
  };
  const restartOn = async (id) => {
    if (!wasmBytes) { lineNow = id; return; }
    for (const m of meshes.values()) { gl.deleteVertexArray(m.vao); gl.deleteBuffer(m.vbo); gl.deleteBuffer(m.ibo); }
    meshes.clear(); stats.meshes = 0; stats.meshBytes = 0;
    if (loading(0.3, T('loading.start'))) await painted();
    const fresh = (await WebAssembly.instantiate(wasmBytes, { env })).instance.exports;
    if (fresh.__wasm_call_ctors) fresh.__wasm_call_ctors();       // the static objects' first state, once (see the Makefile)
    wasm = fresh; memory = wasm.memory; f32 = u8 = null;
    if (id && wasm.el_line) wasm.el_line(id);
    settingsToSim(true); await byPieces(() => wasm.el_init(), 0.32, 0.42, T('loading.landmarks')); settingsToSim(false); lineNow = id;
    if (window.electroliner) { window.electroliner.wasm = wasm; window.electroliner.memory = memory; }
  };
  // The first run begun: the loading screen goes up, and the simulator is fetched and started on the line chosen (bringSim),
  // then the run set up (setUpRun, as every run is; the first behind the loading screen, after which the frames begin). False
  // if that could not be done: the loading screen then says so, and its button goes back to the chooser as it was left, where
  // Start tries again.
  let simArrived = () => {};                            // (set at the foot of this file: the frames begin)
  let titleTune = () => {};                             // (and the title screen's music told what to do)
  const bringSim = async () => {
    if (loadingUp()) return false;
    loadEl.classList.remove('failed'); loadEl.classList.add('on'); loading(0, T('loading.download')); await painted();
    try { wasmBytes = await fetchSim(); await restartOn(lineNow); } catch (e) { return loadFailed(e); }
    return true;
  };
  const loadFailed = (e) => {
    console.error(e); wasm = wasmBytes = null;
    loading(0, T('loading.failed', { error: e.message })); loadEl.classList.add('failed'); document.getElementById('loadback').focus();
    return false;
  };
  const setUpRun = async (job) => {
    if (!loadingUp()) { job(); return true; }
    try { await byPieces(job, 0.42, 0.97, T('loading.line')); } catch (e) { return loadFailed(e); }
    loading(0.98, T('loading.view')); simArrived();
    return true;
  };
  document.getElementById('loadback').onclick = () => { loadEl.classList.remove('on', 'failed'); document.getElementById('start').focus(); titleTune(); };

  // ---- the start screen: where from, where to, and when ----
  const $ = (id) => document.getElementById(id);
  let maps = null, version = '';
  try { maps = await (await fetch('maps.json' + VQ)).json(); } catch (e) { return fail(T('loading.no_maps', { error: e.message })); }
  // (the version shown is the one that runs: the site's version.txt says a newer one's to a page that the browser kept from before it)
  try { version = OWN || (await (await fetch('version.txt' + VQ)).text()).trim(); } catch (e) { /* shown blank */ }
  // (the timetable is fetched again, fresh, if it fails: a phone on a weak connection was left with free runs only, and nothing
  // said why; if it cannot be had at all, the menu says so)
  let timetable = { trains: [] }, ttMissing = true;
  for (let i = 0; i < 3 && ttMissing; i++) {
    try { const r = await fetch('timetable.json' + VQ, i ? { cache: 'reload' } : {}); if (!r.ok) throw new Error('HTTP ' + r.status); timetable = await r.json(); ttMissing = !(timetable && timetable.trains && timetable.trains.length); }
    catch (e) { console.error('timetable.json: ' + e.message); await new Promise((ok) => setTimeout(ok, 700 * (i + 1))); }
  }
  // The freight runs and the places they begin and end (freight.json, written out of the simulator's own tables by
  // tools/shot: FREIGHTJSON). Without it the freight train has free runs only.
  let freight = null;
  try { const r = await fetch('freight.json' + VQ); if (r.ok) freight = await r.json(); } catch (e) { console.error('freight.json: ' + e.message); }
  if (!(freight && freight.trains && freight.points && freight.places)) freight = null;
  const loadImage = (src) => new Promise((ok) => { const im = new Image(); im.onload = () => ok(im); im.onerror = () => ok(null); im.src = src; });
  let M = maps;                                         // the maps of the line in use
  const IMGS = {};
  const imagesOf = async (m) => IMGS[m.route.file] || (IMGS[m.route.file] = { line: await loadImage(m.line.file + VQ), route: await loadImage(m.route.file + VQ) });
  let { line: imgLine, route: imgRoute } = await imagesOf(M);
  // The trains there are to drive. Each has its own list of stops, numbered as the simulator numbers them: the
  // Electroliner's are the stations it called at; a train of coaches may be a local, and has the local stations too.
  const LINES = { evanston: 1, ravenswood: 2 }, lineId = (name) => (maps.lines && maps.lines[name] ? LINES[name] : 0);      // the ids of the lines beside the main one, by their names in maps.json: those this page has maps of
  const mapsOf = (id) => { for (const name in LINES) if (LINES[name] === id && lineId(name)) return maps.lines[name]; return maps; };
  const EVL = lineId('evanston'), RVL = lineId('ravenswood');
  const rushHours = () => { const t = when(), h = t.seconds / 3600, d = t.date.getUTCDay(); return d > 0 && ((h >= 6 && h < 9) || (h >= 15.5 && h < (d === 6 ? 17.83 : 18.5))); };      // (as the computer's trains have them: src/cta.cpp, rush_hours)
  const TRAINS = [
    { id: 'electroliner', name: 'Electroliner', img: 'train_electroliner.png', about: T('train.electroliner_about'), kinds: ['electroliner'], cars: () => 0 },
    { id: 'coach', name: T('train.coach'), img: 'train_coach.png', about: T('train.coach_about'), kinds: ['limited', 'express', 'local'], cars: (tr) => (tr && tr.kind === 'local' ? 2 : 3) },
    // The freight locomotives, each a train to drive like the others: its own jobs are its timetable (freight.json names the
    // locomotive at the head of each), and on a free run it has the train of the first of them. (The owner, 24 December
    // 2026: locomotives to pick from, not a "freight" entry; the description says what they do.)
    { id: 'loco459', loco: '459', run: 0, name: T('train.loco', { n: 459 }), img: 'train_loco459.png', about: T('train.459_about') },
    { id: 'loco458', loco: '458', run: 6, name: T('train.loco', { n: 458 }), img: 'train_loco458.png', about: T('train.458_about') },
    { id: 'loco455', loco: '455', run: 2, name: T('train.loco', { n: 455 }), img: 'train_loco455.png', about: T('train.455_about') },
    { id: 'loco453', loco: 'pup', run: 4, name: T('train.loco', { n: 453 }), img: 'train_loco453.png', about: T('train.453_about') },
    { id: 'cta', cta: true, name: 'CTA Evanston Express', img: 'train_cta.png', about: T('train.cta_about'), kinds: ['Evanston Express'], cars: () => 0, ctaCars: () => 4, lines: [EVL] },
    ...(RVL ? [{ id: 'ravenswood', cta: true, name: 'CTA Ravenswood', img: 'train_ravenswood.png', about: T('train.ravenswood_about'), kinds: ['Ravenswood'], cars: () => 0, ctaCars: (tr) => { const c = mapsOf(RVL).service.cars; return (tr ? tr.rush : rushHours()) ? c.rush : c.other; }, lines: [RVL] }] : []),
    { id: 'camera', name: T('train.camera'), img: 'camera.svg', about: T('train.camera_about'), kinds: [], cars: () => 0, camera: true, lines: [0, EVL, RVL].filter((id, i) => !i || id) },
  ];
  for (const k of TRAINS) if (k.loco) { k.kinds = ['freight']; k.cars = () => 0; const first = k.run; k.freight = (tr) => (tr && tr.run >= 0 ? tr.run : first); }
  for (const k of TRAINS) k.lines = k.lines || [0];
  // The routes the simulator can be set up on (src/line.h), the first two by the North Shore's own names: the main line by the
  // Skokie Valley (the Electroliner's way), and the Shore Line Route, which came into Chicago over the CTA's Evanston line; the
  // third is the CTA's own
  const ROUTE_NAME = (id) => ['Skokie Valley Route', 'Shore Line Route', 'Ravenswood Route'][id];
  let ALLSTOPS = M.route.stations;
  let STATIONS = [], ST = [];                           // names, and the stops themselves, for the train chosen
  // A phone or tablet: the page may be turned on its side and the menu scaled (see "phones and tablets" below), so a
  // pointer's place in an element is worked out from that, not read straight off the screen.
  const touchy = matchMedia('(pointer: coarse)').matches || navigator.maxTouchPoints > 0;
  let turned = false, mscale = 1;
  const toStage = (X, Y) => turned ? [Y, innerWidth - X] : [X, Y];
  const elPos = (e, el) => { const r = el.getBoundingClientRect(), [px, py] = toStage(e.clientX, e.clientY), [lx, ly] = turned ? [r.top, innerWidth - r.right] : [r.left, r.top]; return [(px - lx) / mscale, (py - ly) / mscale]; };
  const elDelta = (dx, dy) => { if (turned) [dx, dy] = [dy, -dx]; return [dx / mscale, dy / mscale]; };
  // The standard ways with a map, for each of the page's maps: one finger (or the mouse) drags it, two pinch it larger and
  // smaller about the place between them, the wheel zooms about the pointer, and two quick taps zoom in at the place tapped.
  // `h.pan(dx, dy)` and `h.zoom(factor, x, y)` are in the element's own pixels; `h.twice(x, y)`, if given, is the two taps
  // (it returns false to leave them as two clicks). moved() says whether the touch just ended was a drag, a pinch or the
  // second of two taps, so that its click is not taken for a choice as well.
  const gestures = (el, h) => {
    const pts = new Map(); let moved = false, start = [0, 0], lastTap = null;
    el.addEventListener('pointerdown', (e) => {
      const p = elPos(e, el); if (!pts.size) { moved = false; start = p; }
      pts.set(e.pointerId, p); if (pts.size > 1) moved = true;
      try { el.setPointerCapture(e.pointerId); } catch (x) {}
    });
    el.addEventListener('pointermove', (e) => {
      const was = pts.get(e.pointerId); if (!was) return;
      const p = elPos(e, el);
      if (pts.size === 1) {
        if (!moved && Math.hypot(p[0] - start[0], p[1] - start[1]) < (e.pointerType === 'mouse' ? 4 : 9)) return;      // (a tap's own tremble is not a drag)
        moved = true; h.pan(p[0] - was[0], p[1] - was[1]);
      } else {
        let o = null; for (const [id, q] of pts) if (id !== e.pointerId) { o = q; break; }
        const d0 = Math.hypot(was[0] - o[0], was[1] - o[1]), d1 = Math.hypot(p[0] - o[0], p[1] - o[1]);
        h.pan((p[0] - was[0]) / 2, (p[1] - was[1]) / 2);                              // (the place between the two fingers moves half as far as the one)
        if (d0 > 8 && d1 > 8) h.zoom(d1 / d0, (p[0] + o[0]) / 2, (p[1] + o[1]) / 2);
      }
      pts.set(e.pointerId, p);
    });
    const up = (e) => {
      if (!pts.delete(e.pointerId) || pts.size || e.type !== 'pointerup') return;
      if (moved || !h.twice) { lastTap = null; return; }
      const p = elPos(e, el), t = performance.now();
      if (lastTap && t - lastTap[2] < 350 && Math.hypot(p[0] - lastTap[0], p[1] - lastTap[1]) < 30) { lastTap = null; if (h.twice(p[0], p[1]) !== false) moved = true; }
      else lastTap = [p[0], p[1], t];
    };
    el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up);
    el.addEventListener('wheel', (e) => { e.preventDefault(); const p = elPos(e, el); h.zoom(Math.exp(-e.deltaY * (e.ctrlKey ? 0.01 : 0.0015)), p[0], p[1]); }, { passive: false });      // (a trackpad's pinch comes as a wheel with Ctrl)
    return { moved: () => moved, held: () => pts.size > 0 };
  };
  const menu = { open: true, from: -1, to: -1, whole: true, hit: [], hover: -1, train: null, kind: TRAINS[0] };
  const title = { open: true };                         // the title screen, up from the first paint (index.html): over the chooser, which counts as open under it
  const showVersion = () => { $('ver').textContent = T('menu.version', { version, from: ALLSTOPS[0].name, to: ALLSTOPS[ALLSTOPS.length - 1].name }); };
  showVersion();
  for (const id of ['from', 'to']) {
    const sel = $(id);
    sel.onchange = () => { menu[id] = +sel.value; if (menu.from === menu.to) { menu[id === 'from' ? 'to' : 'from'] = -1; } menu.whole = menu.from < 0 || menu.to < 0; refresh(); };
  }
  // Daylight time as Chicago kept it: last Sunday of April to last Sunday of September
  // (of October from 1955), and "War Time" all year from 9 Feb 1942 to 30 Sep 1945.
  const lastSunday = (y, m) => { const d = new Date(Date.UTC(y, m + 1, 0)); return d.getUTCDate() - d.getUTCDay(); };
  const zoneOf = (y, m, d) => {
    const n = y * 10000 + (m + 1) * 100 + d;
    if (n >= 19420209 && n <= 19450930) return { dst: 1, name: T('zone.war') };
    const start = 400 + lastSunday(y, 3), end = (y >= 1955 ? 1000 + lastSunday(y, 9) : 900 + lastSunday(y, 8)), md = (m + 1) * 100 + d;
    return md >= start && md < end ? { dst: 1, name: T('zone.daylight') } : { dst: 0, name: T('zone.standard') };
  };
  const when = () => {
    const [y, m, d] = ($('date').value || '1950-06-06').split('-').map(Number), [hh, mm] = ($('time').value || '09:00').split(':').map(Number);
    const date = new Date(Date.UTC(y, m - 1, d)), doy = Math.round((date - Date.UTC(y, 0, 1)) / 864e5) + 1, zone = zoneOf(y, m - 1, d);
    // sunrise and sunset by the clock, from the same formulae the simulator lights the scene with
    const R = Math.PI / 180, B = 2 * Math.PI * (doy - 81) / 364, eot = 9.87 * Math.sin(2 * B) - 7.53 * Math.cos(B) - 1.5 * Math.sin(B);
    const dec = 23.44 * R * Math.sin(2 * Math.PI * (284 + doy) / 365), lat = 42.03 * R;
    const noon = 12 + zone.dst - (-87.72 + 90) / 15 - eot / 60, H = Math.acos((Math.sin(-0.833 * R) - Math.sin(lat) * Math.sin(dec)) / (Math.cos(lat) * Math.cos(dec))) / R / 15;
    return { y, m, d, date, doy, seconds: hh * 3600 + mm * 60, zone, rise: noon - H, set: noon + H };
  };
  const clockTime = Words.time, longDate = Words.day;      // a time of day from its seconds since midnight, a date in words: as the page's language has them
  // A line of words that has no room for more, in a language whose words are longer than the English, for which the page was laid out: its type is set smaller, by as little as will do and by a
  // quarter at the most; true if even so it is too long. (English is set as it always was.)
  const snug = (box, els) => {
    if (document.documentElement.lang === 'en') return false;
    for (const e of els) e.style.fontSize = '';
    for (let size = parseFloat(getComputedStyle(els[0]).fontSize), least = size * 0.75; box.scrollWidth > box.clientWidth && size > least;) { size -= 0.5; for (const e of els) e.style.fontSize = size + 'px'; }
    return box.scrollWidth > box.clientWidth;
  };
  const seasonOf = (m) => T(['season.winter', 'season.spring', 'season.summer', 'season.fall'][Math.floor(m % 12 / 3)]);
  const KINDS = { limited: ['menu.kind_limited', 'card.limited'], express: ['menu.kind_express', 'card.express'], local: ['menu.kind_local', 'card.local'] }, kindName = (k, card) => (KINDS[k] ? T(KINDS[k][card ? 1 : 0]) : k);      // a kind of train in the list of runs, or as the timetable card heads it; the Evanston Express by its name
  const inMiles = (m) => T('unit.miles', { n: num(m / 1609.344, 2) }), farOff = (m) => (m < 304.8 ? T('unit.feet', { n: Math.max(0, Math.round(m / 0.3048 / 10) * 10) }) : inMiles(m));      // how far, from metres: in miles; in feet within a thousand of them
  let resetLook = null;                                 // set where the free look lives
  let afterRestart = () => {};                          // what is put to the simulator again once it is started afresh on another line
  let run = null;                                       // the run in progress: its date, for the clock
  // ---- scheduled runs: the Electroliners of the public timetable, over the track built so far ----
  // Trains went round the Loop one way: up Wabash and along Lake northbound, down Wells and along
  // Van Buren southbound. A station on one side cannot be reached going the other way.
  const NB_ONLY = new Set(['Adams and Wabash', 'Madison and Wabash', 'Randolph and Wabash', 'Clark and Lake']);
  const SB_ONLY = new Set(['Randolph and Wells', 'Madison and Wells', 'Quincy and Wells', 'LaSalle and Van Buren', 'Dearborn-State-Van Buren']);
  const wrongWayRun = (from, to) => { if (menu.kind && menu.kind.cta) return false; const one = to < from ? NB_ONLY : SB_ONLY; return one.has(STATIONS[from]) || one.has(STATIONS[to]); };
  // The CTA's Ravenswood about 1950. Its figures are the record's (data/ravenswood_1950.json, services; tools/build_maps.py puts
  // them into maps.json): by day "A" and "B" trains in turn, each passing some of the stations, in the evening and on Sundays
  // trains that call at them all; 31 minutes from Kimball to Randolph and Wells, a train to every station 34. A train runs in, round
  // the Loop counterclockwise and home, as two runs here. Of the day's trains every fifth is on the list, of the others every third.
  // Each departure is moved by up to five minutes, or left out, to keep clear of the North Shore's trains, as the Evanston's are.
  const ravenswoodRuns = (put) => {
    const sv = M.service, at = (hm) => { const s = secOf(hm); return s < secOf(sv.first) ? s + 86400 : s; }, by = 60 * 5 * sv.every.day, late = 60 * 3 * sv.every.other, km = ALLSTOPS.filter((s) => sv.calls[s.name]).sort((a, b) => b.s - a.s);
    const one = (t, letter, days) => {
      const names = km.filter((s) => !letter || sv.calls[s.name] === 'all' || sv.calls[s.name] === letter).map((s) => s.name), h = t / 3600;
      const more = { days, pace: [11.5, 14], rush: days !== 'sun' && days !== 'daily' && ((h >= 6 && h < 9) || (h >= 15.5 && h < 18.5)), ...(letter ? { name: 'Ravenswood ' + letter } : {}) };
      put(t, names.concat(LOOP_CCW), more); put(t + 60 * (letter ? sv.minutes.skipStop : sv.minutes.local), LOOP_CCW.concat(names.slice().reverse()), more);
    };
    let turn = 0; const day0 = at(sv.skipStop.from), day1 = at(sv.every.until), end = at(sv.last);
    for (let t = at(sv.first); t <= end; t += t >= day0 && t < day1 ? by : late) {
      const letter = 'AB'[turn++ & 1];
      if (t < day0 || t > at(sv.skipStop.to)) one(t, '', 'daily');
      else if (t <= at(sv.skipStop.toSat)) one(t, letter, 'xsun');
      else { one(t, letter, 'xsat_sun'); one(t, '', 'sat'); }
    }
    for (let t = day0; t <= at(sv.skipStop.to); t += late) one(t, '', 'sun');
  };
  // The CTA's Evanston Express about 1950 (after the revision of 1 August 1949): weekday rush hours only,
  // Howard to the Loop and round it counterclockwise on the outer track (down Wells, along Van Buren, up
  // Wabash, along Lake). Southbound in the morning and northbound in the evening it called at Morse and
  // Loyola; at Wilson at all times except northbound in the evening; and at Chicago and the Merchandise
  // Mart. Source: chicago-l.org, Evanston route operations. The intervals (6 minutes in the peak
  // direction, 12 the other way), the hours and the running times are ASSUMED.
  const LOOP_CCW = ['Randolph and Wells', 'Madison and Wells', 'Quincy and Wells', 'LaSalle and Van Buren', 'Dearborn-State-Van Buren', 'Adams and Wabash', 'Madison and Wabash', 'Randolph and Wabash', 'State and Lake', 'Clark and Lake'];
  const ctaTrains = (kind) => {
    const sOf = (n) => (ALLSTOPS.find((s) => s.name === n) || {}).s, turn = M.route.loopTurn || 8680, out = [];
    const dist = (a, b) => { const A = sOf(a), B = sOf(b); const alt = (n) => LOOP_CCW.indexOf(n) >= 0 && LOOP_CCW.indexOf(n) < 5;
      return alt(a) && !alt(b) && LOOP_CCW.indexOf(b) >= 5 ? (A - turn) + (B - turn) : Math.abs(A - B); };
    const hhmm = (t) => { t = Math.round(t / 60); return String(Math.floor(t / 60) % 24).padStart(2, '0') + ':' + String(t % 60).padStart(2, '0'); };
    const make = (no, start, names, more) => {              // more: what a train of the Ravenswood has besides, its pace among it (above)
      let t = start; const stops = [];
      // on the express tracks the express kept the North Shore's own pace (Howard to the Mart in about
      // 23 minutes, 1949 timetable); round the Loop it ran at the 'L''s
      names.forEach((n, k) => { if (k) { const d = dist(names[k - 1], n), loop = LOOP_CCW.includes(n) && LOOP_CCW.includes(names[k - 1]);
        t += Math.max(60, more && !loop ? d / more.pace[0] + more.pace[1] : d / (loop ? 10.5 : 13.0)) + 20; } stops.push({ station: n, time: hhmm(t) }); });
      out.push({ no, dir: LOOP_CCW.includes(names[0]) ? 'N' : 'S', days: 'xsat_sun', season: '', kind: kind.kinds[0], route: kind.id === 'cta' ? 'evanston' : kind.id, stops, ...more });
    };
    // On the Evanston line it ran from Linden Avenue ("Linden-Loop during rush", chicago-l.org), calling at every station
    // from Linden to Howard (ASSUMED: its stops there are not listed; it was an express south of Howard)
    const EVN = lineNow === 1 ? ['Linden Avenue', 'Isabella Street', 'Central Street', 'Noyes Street', 'Foster Street', 'Davis Street', 'Dempster Street', 'Main Street', 'South Boulevard'].filter((n) => sOf(n) != null) : [];
    const sbAM = EVN.concat(['Howard Street', 'Morse Avenue', 'Loyola', 'Wilson Avenue', 'Chicago Avenue', 'Merchandise Mart']).concat(LOOP_CCW);
    const sbPM = EVN.concat(['Howard Street', 'Wilson Avenue', 'Chicago Avenue', 'Merchandise Mart']).concat(LOOP_CCW);
    const nbPM = LOOP_CCW.concat(['Merchandise Mart', 'Chicago Avenue', 'Loyola', 'Morse Avenue', 'Howard Street']).concat(EVN.slice().reverse());
    const nbAM = LOOP_CCW.concat(['Merchandise Mart', 'Chicago Avenue', 'Wilson Avenue', 'Howard Street']).concat(EVN.slice().reverse());
    // The Evanston Express shared the track from Howard to the Loop with the North Shore's own trains.
    // A made-up departure must not run up behind one of them or have one run up behind it: between
    // Howard and the Merchandise Mart each keeps at least 3 minutes from every weekday North Shore train
    // going the same way, and neither passes the other. A departure that cannot be fitted within 5
    // minutes either way is left out.
    const profile = (stops) => {                             // where and when it calls; times run on past midnight
      let last = -1, add = 0;
      return stops.map((st) => { let t = secOf(st.time) + add; if (last >= 0 && t < last - 43200) { add += 86400; t += 86400; } last = t; return { s: sOf(st.station), t }; }).filter((p) => p.s != null);
    };
    const at = (pr, x) => {                                     // time a train passes x, by its stops either side
      for (let k = 0; k + 1 < pr.length; k++) {
        const a = pr[k], b = pr[k + 1];
        if ((x - a.s) * (x - b.s) <= 0 && a.s !== b.s) return a.t + (b.t - a.t) * (x - a.s) / (b.s - a.s);
      }
      return null;
    };
    const lo = sOf('Merchandise Mart') + 50, hi = sOf(kind.id === 'ravenswood' ? 'Belmont Avenue' : 'Howard Street') - 50;      // (the Ravenswood leaves their track past Belmont)
    // the North Shore's trains on days such as `days`, by where along this line and when they call
    const DAYS = { daily: ['daily', 'xsun', 'xsat_sun', 'sat', 'sun', 'sat_sun'], sun: ['daily', 'sun', 'sat_sun'], xsun: ['daily', 'xsun', 'xsat_sun', 'sat', 'sat_sun'], sat: ['daily', 'xsun', 'sat', 'sat_sun'], xsat_sun: ['daily', 'xsun', 'xsat_sun'] }, NSL = {};
    const nslOf = (days) => (NSL[days] = NSL[days] || timetable.trains.filter((tr) => DAYS[days].includes(tr.days)).map((tr) => ({ dir: tr.dir, pr: profile(tr.stops) })).filter((x) => x.pr.length >= 2));
    const clear = (tr) => {
      const pr = profile(tr.stops).filter((p) => p.s >= lo - 600 && p.s <= hi + 600);
      for (const o of nslOf(tr.days)) {
        if (o.dir !== tr.dir) continue;
        let side = 0;
        for (let x = lo; x <= hi; x += 400) {
          const ta = at(pr, x), tb = at(o.pr, x);
          if (ta == null || tb == null) continue;
          let d = ta - tb; if (d > 43200) d -= 86400; if (d < -43200) d += 86400;
          if (Math.abs(d) < 180) return false;
          if (side && Math.sign(d) !== side) return false;
          side = Math.sign(d);
        }
      }
      return true;
    };
    const fit = (no, t0, names, more) => {
      for (const dt of [0, 60, -60, 120, -120, 180, -180, 240, -240, 300, -300]) {
        const n0 = out.length; make(no, t0 + dt, names, more);
        if (clear(out[n0])) return true;
        out.length = n0;
      }
      return false;
    };
    let no = 101, dropped = 0;
    if (kind.id === 'ravenswood') {
      no = 1; ravenswoodRuns((t, names, more) => { if (!fit(no++, t, names, more)) dropped++; });
      if (dropped) console.log('Ravenswood: ' + dropped + ' departures left out, no room among the North Shore trains'); return out;
    }
    for (let t = 6.5 * 3600; t <= 9.0 * 3600; t += 360) if (!fit(no++, t, sbAM)) dropped++;
    for (let t = 7.0 * 3600; t <= 9.5 * 3600; t += 720) if (!fit(no++, t, nbAM)) dropped++;
    for (let t = 15.5 * 3600; t <= 18.0 * 3600; t += 720) if (!fit(no++, t, sbPM)) dropped++;
    for (let t = 16.0 * 3600; t <= 18.5 * 3600; t += 360) if (!fit(no++, t, nbPM)) dropped++;
    if (dropped) console.log('Evanston Express: ' + dropped + ' departures left out, no room among the North Shore trains');
    return out;
  };
  const secOf = (hhmm) => { const [h, m] = hhmm.split(':').map(Number); return h * 3600 + m * 60; };
  // A freight's places, as the simulator lists them for it (src/sim.cpp, station_marks): the main line's stations north of
  // Howard Street (it does not go on the 'L') and among them, in order along the line, the places its jobs begin and end. A
  // place that is no station is put on the maps between the stations either side of it. The simulator numbers a freight's
  // places by this list, so if it does not agree with the simulator's own (freight.json's "places"), or the file did not
  // come, the locomotives are not offered at all: a run would begin and end at the wrong places.
  const FREIGHT_ST = (() => {
    if (!freight) return null;
    const main = maps.route.stations, howardS = (main.find((s) => s.name === 'Howard Street') || { s: 1e9 }).s;
    const st = main.filter((s) => !s.l && s.s > howardS + 500), all = st.slice();
    for (const p of freight.points) {
      let a = null, b = null;
      for (const q of st) { if (q.s <= p.s) a = q; else if (!b) b = q; }
      a = a || b; b = b || a; if (!a) return null;
      const k = b.s > a.s ? (p.s - a.s) / (b.s - a.s) : 0;
      all.push({ name: p.name, s: p.s, x: a.x + (b.x - a.x) * k, y: a.y + (b.y - a.y) * k, local: false, freight: true });
    }
    all.sort((a, b) => a.s - b.s);
    if (all.length === freight.places.length && all.every((q, i) => Math.abs(q.s - freight.places[i]) < 150)) return all;
    console.error('freight.json: its places do not agree with the stations here; the freight locomotives are left out');
    return null;
  })();
  if (!FREIGHT_ST) for (let i = TRAINS.length - 1; i >= 0; i--) if (TRAINS[i].loco) TRAINS.splice(i, 1);
  let SCHED = [];
  const OFF_LINE = new Set(['North Chicago Junction', 'Tenth Street']);       // a Shore Line train is on this line again there, after going round by Evanston: not part of a run that can be driven here
  const chooseTrain = (kind) => {
    menu.kind = kind; menu.train = null; menu.from = menu.to = -1; menu.whole = true;
    // the simulator numbers stations for each kind of train: the Electroliner's, a coach train's (with the
    // locals), a CTA train's (every station, the 'L' ones too; it runs only as far as Howard Street)
    ST = ALLSTOPS.filter((s) => kind.cta || kind.camera || (!s.l && (kind.id !== 'electroliner' || !s.local)));
    if (kind.loco) ST = FREIGHT_ST;
    // (the freight jobs are in no public timetable, and their times are this model's own: the list is not headed as the timetable's)
    { const lab = document.querySelector('#schedrow label'); if (lab) lab.textContent = T(kind.loco ? 'menu.jobs' : 'menu.timetable'); }
    STATIONS = ST.map((s) => s.name);
    document.body.classList.toggle('camchoice', !!kind.camera);
    // On a phone or tablet the whole run is chosen to begin with, so that Start is live at once (it stood grey until
    // two stations had been picked, which is fiddly with a finger); either end can still be changed.
    if (touchy && ST.length > 1) { menu.from = 0; menu.to = kind.camera ? -1 : ST.length - 1; menu.whole = !!kind.camera; }
    const howardS = (ALLSTOPS.find((s) => s.name === 'Howard Street') || { s: 1e9 }).s;
    for (const id of ['from', 'to']) $(id).innerHTML = '<option value="-1">' + TH('menu.choose') + '</option>' + STATIONS.map((n, i) => (kind.cta && lineNow === 0 && ST[i].s > howardS + 100 ? '' : `<option value="${i}">${n}</option>`)).join('');
    SCHED = timetable.trains.concat(kind.cta ? ctaTrains(kind) : []).concat(kind.loco ? freight.trains.filter((tr) => tr.loco === kind.loco) : []).filter((tr) => kind.kinds.includes(tr.kind || 'electroliner')).map((tr) => {
      let t0 = -1;
      const stops = tr.stops.filter((st) => !(tr.route === 'shore' && OFF_LINE.has(st.station))).map((st) => { let t = secOf(st.time); if (t < t0) t += 86400; t0 = t; return { i: STATIONS.indexOf(st.station), name: st.station, t }; }).filter((st) => st.i >= 0);
      return stops.length >= 2 ? { tr, stops } : null;
    }).filter(Boolean).sort((a, b) => a.stops[0].t - b.stops[0].t);
    $('sched').innerHTML = '<option value="-1">' + TH(ttMissing ? 'menu.free_only' : 'menu.free_run') + '</option>' + SCHED.map((sc, k) => {
      const a = sc.stops[0], b = sc.stops[sc.stops.length - 1];
      return `<option value="${k}">${TH(sc.tr.name ? 'menu.entry_name' : kind.id === 'electroliner' ? 'menu.entry' : 'menu.entry_kind', { time: clockTime(a.t), n: sc.tr.no, name: sc.tr.name, kind: kindName(sc.tr.kind), from: a.name, to: b.name })}</option>`;
    }).join('');
    $('sched').value = -1;
    for (const b of document.querySelectorAll('.train')) b.classList.toggle('on', b.dataset.id === kind.id);
    fillRoutes();
  };
  // The route at the top of the menu: the train's own, or a choice of the two where it can take either (the free camera)
  const fillRoutes = () => {
    const k = menu.kind; $('line').innerHTML = k.lines.map((id) => `<option value="${id}">${ROUTE_NAME(id)}</option>`).join('');
    $('line').value = lineNow; $('line').disabled = k.lines.length < 2 || switching;
  };
  const runsOn = (sc, t) => {                           // does this train run on that date? if not, why not (the label that says so)
    const dow = t.date.getUTCDay(), tr = sc.tr;
    if (tr.days === 'sun' && dow !== 0) return 'menu.only_sunday';
    if (tr.days === 'xsun' && dow === 0) return 'menu.not_sunday';
    if (tr.days === 'xsat_sun' && (dow === 0 || dow === 6)) return 'menu.not_weekend';
    if (tr.days === 'sat' && dow !== 6) return 'menu.only_saturday';
    if (tr.days === 'sat_sun' && dow !== 0 && dow !== 6) return 'menu.only_weekend';
    if (tr.season === 'dst' && !t.zone.dst) return 'menu.only_daylight';
    if (tr.season === 'cst' && t.zone.dst) return 'menu.not_daylight';
    return '';
  };
  $('trainlist').innerHTML = TRAINS.map((k) => `<button class="train" data-id="${k.id}"><img src="${k.img}${VQ}" alt=""><b>${safe(k.name)}</b><span>${safe(k.about)}</span></button>`).join('');
  // The trains column says when more of it lies below (index.html, #morecue): a phone draws no scroll bar until the list is
  // touched. Looked at again whenever the column scrolls, is shown, or changes size.
  {
    const col = $('trains');
    const moreBelow = () => { const m = col.scrollHeight - col.scrollTop - col.clientHeight > 20; col.classList.toggle('more', m); $('morecue').classList.toggle('more', m); };
    col.addEventListener('scroll', moreBelow, { passive: true });
    window.addEventListener('resize', moreBelow);
    if (window.ResizeObserver) { const ro = new ResizeObserver(moreBelow); ro.observe(col); ro.observe($('trainlist')); }
    $('morebtn').addEventListener('click', () => col.scrollBy({ top: Math.max(120, col.clientHeight * 0.7), behavior: 'smooth' }));
    moreBelow();
  }
  let switching = false;
  const useLine = async (id) => {
    await restartOn(id);
    M = mapsOf(id);
    ({ line: imgLine, route: imgRoute } = await imagesOf(M));
    ALLSTOPS = M.route.stations; run = null; showVersion(); afterRestart();
  };
  const switchLine = async (id) => {                   // the simulator started afresh on the other route; false if it could not be
    if (switching) return false;
    switching = true; document.body.style.cursor = 'progress';
    menu.switching = ROUTE_NAME(id);
    for (const x of ['from', 'to', 'sched', 'start', 'line']) $(x).disabled = true;
    if (wasm) $('ver').textContent = T('map.starting', { route: menu.switching });
    drawMap(); await painted();
    const done = () => { switching = false; menu.switching = null; document.body.style.cursor = ''; for (const x of ['from', 'to', 'sched', 'line']) $(x).disabled = false; };
    try { await useLine(id); } catch (e) { console.error(e); showVersion(); done(); return false; }
    done(); return true;
  };
  for (const b of document.querySelectorAll('.train')) b.onclick = async () => {
    const k = TRAINS.find((t) => t.id === b.dataset.id), want = k.lines.includes(lineNow) ? lineNow : k.lines[0];
    if (want !== lineNow) {
      for (const t of document.querySelectorAll('.train')) t.classList.toggle('on', t.dataset.id === k.id);
      if (!(await switchLine(want))) { fillRoutes(); refresh(); return; }
    }
    chooseTrain(k); refresh();
  };
  $('line').onchange = async () => {
    const id = +$('line').value;
    if (id !== lineNow && await switchLine(id)) chooseTrain(menu.kind);
    fillRoutes(); refresh();
  };
  chooseTrain(TRAINS[0]);
  $('sched').onchange = () => {
    const k = +$('sched').value; menu.train = k >= 0 ? SCHED[k] : null;
    if (menu.train) {
      const st = menu.train.stops; menu.from = st[0].i; menu.to = st[st.length - 1].i; menu.whole = false;
      const t0 = st[0].t - 60 - (menu.train.tr.lead || 0); $('time').value = String(Math.floor(t0 / 3600)).padStart(2, '0') + ':' + String(Math.floor(t0 / 60) % 60).padStart(2, '0');
      // move the date on to the next day the train runs, where a day of the week is all that stands in the way
      for (let n = 0; n < 7 && /sunday|saturday|weekend/.test(runsOn(menu.train, when())); n++) { const d = new Date(when().date.getTime() + 864e5); $('date').value = d.toISOString().slice(0, 10); }
    }
    refresh();
  };
  const prepare = (cv) => {
    const dpr = Math.min(devicePixelRatio || 1, 2), w = cv.clientWidth, h = cv.clientHeight;
    if (!w || !h) return null;
    if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(h * dpr)) { cv.width = Math.round(w * dpr); cv.height = Math.round(h * dpr); }
    const c = cv.getContext('2d'); c.setTransform(dpr, 0, 0, dpr, 0, 0); c.clearRect(0, 0, w, h);
    c.textBaseline = 'middle'; c.lineJoin = c.lineCap = 'round';
    return { c, w, h };
  };
  const slanted = (c, text, x, y, size, col, bold) => { c.save(); c.translate(x, y); c.rotate(-Math.PI * 0.28); label(c, text, 0, 0, 'left', size, col, bold); c.restore(); };      // (a station's name where the line runs across the map and the names would lie over one another: tools/build_maps.py)
  const label = (c, text, x, y, align, size, col, bold) => {
    c.font = (bold ? '600 ' : '') + size + 'px system-ui, sans-serif'; c.textAlign = align;
    c.lineWidth = 3.5; c.strokeStyle = 'rgba(236,230,214,.92)'; c.strokeText(text, x, y); c.fillStyle = col; c.fillText(text, x, y);
  };
  // the words at the foot of a map: on one line where that fits, else a line to each part, the last lowest (a phone's map is narrow)
  const foot = (c, w, h, parts) => {
    c.font = '12px system-ui, sans-serif';
    // (one too long even in the smallest type is broken near its middle; an English one stands as it always did)
    const broken = (t) => {
      if (document.documentElement.lang === 'en' || c.measureText(t).width * 9.5 / 12 <= w - 12) return [t];
      const m = t.length >> 1; let at = -1; for (let i = t.indexOf(' '); i >= 0; i = t.indexOf(' ', i + 1)) if (Math.abs(i - m) < Math.abs(at - m)) at = i;
      return at < 0 ? [t.slice(0, m), t.slice(m)] : [t.slice(0, at), t.slice(at + 1)];
    };
    const lines = (c.measureText(parts.join(' ')).width <= w - 16 ? [parts.join(' ')] : parts).flatMap(broken);
    c.fillStyle = 'rgba(236,230,214,.82)'; c.fillRect(0, h - 21 - (lines.length - 1) * 15, w, 21 + (lines.length - 1) * 15);      // (a pale band, so that the words read over the map)
    lines.forEach((t, i) => { const size = Math.max(9.5, Math.min(12, 12 * (w - 12) / Math.max(c.measureText(t).width, 1))); label(c, t, w / 2, h - 12 - (lines.length - 1 - i) * 15, 'center', size, '#4d463a', false); c.font = '12px system-ui, sans-serif'; });
  };
  const dot = (c, x, y, r, fill, ring) => { c.beginPath(); c.arc(x, y, r, 0, 7); c.fillStyle = fill; c.fill(); c.lineWidth = 2; c.strokeStyle = ring; c.stroke(); };
  // the map of the track built, with (cx, cy) of the bitmap at the middle of the canvas and k canvas pixels to one of its own
  const paintRoute = (c, w, h, cx, cy, k, from, to, trainS) => {
    const m = M.route, X = (x) => w / 2 + (x - cx) * k, Y = (y) => h / 2 + (y - cy) * k;
    c.fillStyle = '#ece6d6'; c.fillRect(0, 0, w, h);
    if (imgRoute) { c.imageSmoothingQuality = 'high'; c.drawImage(imgRoute, X(0), Y(0), m.w * k, m.h * k); }
    const lo = Math.min(ST[from].s, ST[to].s), hi = Math.max(ST[from].s, ST[to].s);
    const span = m.track.filter((p) => p[2] >= lo - 60 && p[2] <= hi + 60);
    c.beginPath(); span.forEach((p, i) => (i ? c.lineTo(X(p[0]), Y(p[1])) : c.moveTo(X(p[0]), Y(p[1]))));
    c.lineWidth = 9; c.strokeStyle = 'rgba(255,255,255,.9)'; c.stroke(); c.lineWidth = 5; c.strokeStyle = '#d2562c'; c.stroke();
    // Only the stops the train in question can make are shown (the owner, 23 December 2026: "only display stops available
    // to the train in question"): the kind of train's own, or a timetable train's calls with the run's two ends. Before,
    // the stations closed in 1948, the 'L' stations passed and the locals' stops were dotted in as well.
    const calls = menu.train ? new Set(menu.train.stops.map((q) => q.i)) : null, shown = (i) => !calls || calls.has(i) || i === from || i === to;
    // The names: the run's two ends first, then the other stops, then the parks and the streets crossed. Each leaves its place (points 8 pixels apart along it), and one that would run into a name already there is
    // left out, its dot stays. A station's stands to the right of its dot; to the left or on a slant where tools/build_maps.py says so. Which end of the run it is, is said in words only where that fits: the dot's
    // color says it too.
    const put = [], clear = (x, y, ux, uy, len, must) => {
      const q = []; for (let d = 4; d < len + 4; d += 8) q.push([x + ux * d, y + uy * d]);
      if (!must && put.some((a) => q.some((b) => (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) < 156))) return false;
      put.push(...q); return true;
    };
    const name = (i) => {
      const st = ST[i], x = X(st.x), y = Y(st.y), end = i === from || i === to; if (x < -200 || x > w + 200 || y < -200 || y > h + 200) return;
      c.font = '600 14px system-ui, sans-serif'; const wide = (t) => c.measureText(t).width, said = i === from ? T('map.start', { station: st.name }) : i === to ? T('map.destination', { station: st.name }) : st.name;
      const room = st.slant ? Math.min((y - 16) / 0.771, (w - x - 12) / 0.637) : st.left ? x - 17 : w - x - 17, nm = wide(said) <= room ? said : st.name, n = wide(nm);
      if (st.slant) { if (clear(x + 6, y - 10, 0.637, -0.771, n, end)) slanted(c, nm, x + 6, y - 10, 14, '#33200f', true); return; }
      const left = st.left ? x < 13 || n <= room || x > n : n > room && x > n + 17, lx = left ? x - 13 - n : x + 13, ly = st.left && left ? y : y - 13;
      if (clear(lx, ly, 1, 0, n, end)) label(c, nm, lx, ly, 'left', 14, '#33200f', true);
    };
    const small = (text, x, y, col = '#5a5244') => { const n = text.length * 6.2; if (x > -n && x < w && y > -20 && y < h + 20 && clear(x, y, 1, 0, n)) label(c, text, x, y, 'left', 11, col, false); };
    const stops = ST.map((st, i) => i).filter(shown);
    for (const i of stops) { const end = i === from || i === to; dot(c, X(ST[i].x), Y(ST[i].y), end ? 8 : 5, i === from ? '#3f9a55' : i === to ? '#c2532f' : '#fff', i === from ? '#1f5a30' : '#7a2c14'); }
    for (const i of [from, to, ...stops.filter((i) => i !== from && i !== to)]) name(i);
    for (const p of m.parks || []) { const n = p.name.length * 6.2; if (p.always || p.w * k > n * 0.5) small(p.name, X(p.x) - n / 2, Y(p.y), '#4f6b3a'); }      // (a park's in its middle, where there is room for it)
    for (const x of m.crossings) if (!m.closed.some((st) => st.name === x.name)) small(x.name, X(x.x) + 8, Y(x.y) - 9);      // (streets crossed, for finding one's place: names only)
    if (trainS != null) { const p = trackAt(trainS); dot(c, X(p[0]), Y(p[1]), 7, '#1d8f7c', '#fff'); label(c, T(run && run.cam ? 'map.you' : 'map.train'), X(p[0]) + 12, Y(p[1]) + 13, 'left', 12, '#0f5a4e', true); }
  };
  const trackAt = (s) => {
    const t = M.route.track; let i = 0;
    while (i < t.length - 2 && t[i + 1][2] < s) i++;
    const a = t[i], b = t[i + 1], u = Math.max(0, Math.min(1, (s - a[2]) / Math.max(b[2] - a[2], 1e-6)));
    return [a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u];
  };
  // a view of the bitmap that takes in the track between two distances along it
  const fitSpan = (w, h, lo, hi, margin) => {
    let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    for (const p of M.route.track) if (p[2] >= lo - 60 && p[2] <= hi + 60) { x0 = Math.min(x0, p[0]); y0 = Math.min(y0, p[1]); x1 = Math.max(x1, p[0]); y1 = Math.max(y1, p[1]); }
    // (the stations' names stand to the right of the track: on a narrow map it moves over to leave them 140 pixels, as far as there is room to its left)
    const k = Math.min((w - 44) / (x1 - x0 + 2 * margin), (h - 44) / (y1 - y0 + 2 * margin)), side = (w - (x1 - x0) * k) / 2, over = Math.max(0, Math.min(140 - side, side - 20));
    return { cx: (x0 + x1) / 2 + over / k, cy: (y0 + y1) / 2, k };
  };
  // The chooser's map as the user has zoomed and moved it: z times the fitted picture about the canvas's middle, then moved
  // by (dx, dy) of its pixels; one for the whole line and one for the run chosen. At z = 1 it is the fit and does not move;
  // zoomed, it moves no farther than keeps the fitted picture's own frame over the middle.
  const mview = { whole: { z: 1, dx: 0, dy: 0, top: 10 }, run: { z: 1, dx: 0, dy: 0, top: 8 }, wkey: -1, rkey: '' };
  const mvFix = (v, w, h) => {
    v.z = Math.max(1, Math.min(v.top, v.z)); const mx = (v.z - 1) * w / 2, my = (v.z - 1) * h / 2;
    v.dx = Math.max(-mx, Math.min(mx, v.dx)); v.dy = Math.max(-my, Math.min(my, v.dy));
  };
  const drawMap = () => {
    const pr = prepare($('map')); if (!pr) return;
    const { c, w, h } = pr; menu.hit = [];
    const pad = 22;
    if (menu.switching) {                               // the simulator being started afresh on another line
      c.fillStyle = '#ece6d6'; c.fillRect(0, 0, w, h);
      label(c, T('map.starting', { route: menu.switching }), w / 2, h / 2 - 10, 'center', 16, '#33200f', true);
      label(c, T('map.follow'), w / 2, h / 2 + 14, 'center', 12, '#5a5244', false);
      return;
    }
    if (menu.whole) {                                   // the whole line, Chicago to Milwaukee
      const v = mview.whole; if (mview.wkey !== lineNow) { mview.wkey = lineNow; v.z = 1; v.dx = v.dy = 0; }
      v.top = 10; mvFix(v, w, h);
      const m = M.line, k0 = Math.min((w - 2 * pad) / m.w, (h - 2 * pad) / m.h), k = k0 * v.z;
      const ox = ((w - m.w * k0) / 2 - w / 2) * v.z + w / 2 + v.dx, oy = ((h - m.h * k0) / 2 - h / 2) * v.z + h / 2 + v.dy;
      const calls = menu.train ? new Set(menu.train.stops.map((q) => q.i)) : null;      // (a timetable train: its own calls only)
      if (imgLine) c.drawImage(imgLine, ox, oy, m.w * k, m.h * k);
      // The route in play, in red over the bitmap's own neutral track (the owner, 24 December 2026: "just the actual current
      // route should be red"; the model's track runs on south of Roosevelt Road, where no North Shore train went): the run
      // between the two stops chosen, or until both are, as far each way as this kind of train goes.
      if (m.track && ST.length) {
        const two = menu.from >= 0 && menu.to >= 0 && menu.from !== menu.to && ST[menu.from] && ST[menu.to];
        const a = two ? ST[menu.from].s : ST[0].s, b = two ? ST[menu.to].s : ST[ST.length - 1].s, lo = Math.min(a, b) - 60, hi = Math.max(a, b) + 60;
        c.beginPath(); let n = 0;
        for (const p of m.track) if (p[2] >= lo && p[2] <= hi) { if (n++) c.lineTo(ox + p[0] * k, oy + p[1] * k); else c.moveTo(ox + p[0] * k, oy + p[1] * k); }
        if (n > 1) { c.lineJoin = c.lineCap = 'round'; c.lineWidth = Math.max(4.5, 4 * k); c.strokeStyle = 'rgba(255,255,255,.95)'; c.stroke(); c.lineWidth = Math.max(3, 2.6 * k); c.strokeStyle = '#c83c1e'; c.stroke(); }
      }
      if (m.labels) for (const lb of m.labels) label(c, lb.text, ox + lb.x * k, oy + lb.y * k, 'center', lb.kind === 'water' ? 12 : 13, lb.kind === 'water' ? '#5b7f91' : '#8a7f68', false);
      else {
        label(c, 'LAKE MICHIGAN', ox + m.w * k * 0.80, oy + m.h * k * 0.42, 'center', 12, '#5b7f91', false);
        label(c, 'Wisconsin', ox + 6, oy + m.h * k * 0.478, 'left', 11, '#8a7f68', false); label(c, 'Illinois', ox + 6, oy + m.h * k * 0.496, 'left', 11, '#8a7f68', false);
      }
      const named = [];                                 // (a name that would run into one already drawn is left off: its dot stays)
      for (const st of m.stations) {
        const at = st.built >= 0 ? STATIONS.indexOf(st.name) : -1, built = at >= 0, chosen = built && (at === menu.from || at === menu.to);
        if (!built || (calls && !calls.has(at) && !chosen)) continue;      // (only the stops the train in question can make)
        const x = ox + st.x * k, y = oy + st.y * k;
        if (built) { dot(c, x, y, chosen ? 8 : menu.hover === at ? 7 : 5.5, chosen ? '#c2532f' : '#fff', '#c2532f'); menu.hit.push({ x, y, i: at }); }
        else dot(c, x, y, 3, '#efe9da', '#6b5f4a');
        if (st.slant) { if (!named.some((q) => q[2] && Math.abs(q[0] - x) < 17 && Math.abs(q[1] - y) < 17)) { named.push([x, y, 1]); slanted(c, st.name, x + 5, y - 8, 13, '#7a2c14', built); } }
        else if (!named.some((q) => !q[2] && Math.abs(q[1] - y) < 13 && Math.abs(q[0] - x) < 150)) { named.push([x, y]); label(c, st.name, x - 11, y, 'right', built ? 13 : 12, built ? '#7a2c14' : '#4d463a', built); }
      }
      // (an end of the run chosen that is not one of the schematic's own stations, a local stop or a freight's yard: a dot
      // for it where it lies along the track, so that the red run has both its ends marked)
      if (m.track) for (const i of [menu.from, menu.to]) {
        const st = i >= 0 ? ST[i] : null; if (!st || m.stations.some((q) => q.name === st.name)) continue;
        let at = m.track[0]; for (const p of m.track) if (Math.abs(p[2] - st.s) < Math.abs(at[2] - st.s)) at = p;
        const x = ox + at[0] * k, y = oy + at[1] * k; dot(c, x, y, 8, '#c2532f', '#c2532f');
        if (!named.some((q) => Math.abs(q[1] - y) < 13 && Math.abs(q[0] - x) < 150)) { named.push([x, y]); label(c, st.name, x - 11, y, 'right', 13, '#7a2c14', true); }
      }
      foot(c, w, h, [T(menu.train ? 'map.stops' : menu.kind.camera ? (touchy ? 'map.tap_camera' : 'map.click_camera') : touchy ? 'map.tap' : 'map.click'), T(touchy ? 'map.pinch' : 'map.wheel')]);
    } else {                                            // the run chosen, on the map of the track built
      const a = ST[menu.from], b = ST[menu.to], v = fitSpan(w, h, Math.min(a.s, b.s), Math.max(a.s, b.s), 130);
      const u = mview.run, key = lineNow + ':' + menu.from + ':' + menu.to; if (mview.rkey !== key) { mview.rkey = key; u.z = 1; u.dx = u.dy = 0; }      // (another run: its own fit again)
      u.top = Math.max(3, 8 / v.k); mvFix(u, w, h);
      const kz = v.k * u.z; paintRoute(c, w, h, v.cx - u.dx / kz, v.cy - u.dy / kz, kz, menu.from, menu.to, null);
      const miles = num(Math.abs(b.s - a.s) / 1609.344, 1);
      foot(c, w, h, [T(b.s > a.s ? 'map.north' : 'map.south', { from: a.name, to: b.name, n: miles }), T(lineNow ? 'map.credit_both' : 'map.credit')]);
    }
  };
  // ---- the map during a run (M): opens on the stretch between the stops either side of
  // the train; the wheel or a pinch zooms about the pointer or the fingers, dragging moves it ----
  const rmap = { tick: 0, open: false, cx: 0, cy: 0, k: 1, s: 0, from: 0, to: 1 };
  const drawRunMap = () => {
    if (!rmap.open) return;
    const pr = prepare($('runmapc')); if (!pr) return;
    paintRoute(pr.c, pr.w, pr.h, rmap.cx, rmap.cy, rmap.k, rmap.from, rmap.to, rmap.s);
    label(pr.c, touchy ? T('map.run_pinch') : inCaps(T('map.run_wheel')), pr.w / 2, pr.h - 12, 'center', 12, '#4d463a', false);
  };
  const openRunMap = (open) => {
    rmap.open = open; $('runmap').classList.toggle('hidden', !open);
    if (!open) return;
    const cv = $('runmapc'), st = ST;
    let below = st[0].s, above = st[st.length - 1].s;                             // the stops either side of the train
    for (const q of st) if (q.s <= rmap.s + 30 && q.s > below) below = q.s;
    for (const q of st) if (q.s > below + 1 && q.s < above) above = q.s;
    if (above - below < 100) below = Math.max(st[0].s, above - 3000);
    Object.assign(rmap, fitSpan(cv.clientWidth, cv.clientHeight, below, above, 110));
    drawRunMap();
  };
  let runMapDue = false;
  const runMapSoon = () => { if (runMapDue) return; runMapDue = true; requestAnimationFrame(() => { runMapDue = false; drawRunMap(); }); };
  const runMapZoom = (f, x, y) => {
    const cv = $('runmapc'), px = x - cv.clientWidth / 2, py = y - cv.clientHeight / 2, k2 = Math.max(0.15, Math.min(8, rmap.k * f));
    rmap.cx += px / rmap.k - px / k2; rmap.cy += py / rmap.k - py / k2; rmap.k = k2;      // the point under the pointer or between the fingers stays put
    runMapSoon();
  };
  const rmapG = gestures($('runmapc'), { pan: (dx, dy) => { rmap.cx -= dx / rmap.k; rmap.cy -= dy / rmap.k; runMapSoon(); }, zoom: runMapZoom, twice: (x, y) => runMapZoom(2, x, y) });
  addEventListener('resize', drawRunMap);
  const refresh = () => {
    $('shuntrow').style.display = menu.kind && menu.kind.id === 'electroliner' ? '' : 'none';      // only the Electroliner had them
    const bk = $('backbtn'), bt = T(!run ? 'menu.back_title' : run.cam ? 'menu.back_camera' : 'menu.back_run');      // (no run before the first is begun, or once another route is chosen)
    bk.title = bt; bk.setAttribute('aria-label', bt); bk.lastChild.textContent = bt;
    $('from').value = menu.from; $('to').value = menu.to;
    const cam = !!(menu.kind && menu.kind.camera);
    const ready = menu.from >= 0 && (cam || menu.to >= 0);
    const sc = menu.train, why = sc ? runsOn(sc, when()) : '';
    const wrongWay = !cam && ready && wrongWayRun(menu.from, menu.to);
    $('start').textContent = T(cam ? 'menu.start_camera' : 'menu.start');
    $('start').disabled = !ready || !!why || wrongWay;
    $('from').disabled = $('to').disabled = $('time').disabled = !!sc;
    $('whole').textContent = T(menu.whole && ready ? 'menu.show_run' : 'menu.show_whole');
    $('whole').disabled = !ready;
    $('hint').textContent = cam ? T('menu.hint_camera') : wrongWay ? T('menu.hint_loop') : why ? T(why, { n: sc.tr.no }) : menu.from < 0 ? T('menu.hint_from') : menu.to < 0 ? T('menu.hint_to') : '';
    const t = when();
    let lines = TH('menu.when', { date: longDate(t.date), time: clockTime(t.seconds) }) + '<br>' + safe(seasonOf(t.m) + ' · ' + t.zone.name) + '<br>' + TH('menu.sun', { rise: clockTime(Math.round(t.rise * 60) * 60), set: clockTime(Math.round(t.set * 60) * 60) });
    // (The list of the chosen train's stops and times that stood here under the timetable is gone: there was no room for
    // it, and the From field lay over it. The owner, 23 December 2026. The run's own card shows them once it begins.)
    $('info').innerHTML = lines; $('info').style.whiteSpace = ''; if (snug($('info'), [$('info')])) $('info').style.whiteSpace = 'normal';
    drawMap();
  };
  $('date').onchange = $('time').onchange = refresh;
  $('whole').onclick = () => { menu.whole = !menu.whole; refresh(); };
  const mapPos = (e) => elPos(e, $('map'));
  const hitAt = (e) => { const [x, y] = mapPos(e); const reach = touchy ? 26 / mscale : 15; let best = -1, bd = reach * reach; for (const p of menu.hit) { const d = (p.x - x) ** 2 + (p.y - y) ** 2; if (d < bd) { bd = d; best = p.i; } } return best; };
  $('map').onmousemove = (e) => { const i = hitAt(e); if (i !== menu.hover) { menu.hover = i; $('map').style.cursor = i >= 0 ? 'pointer' : 'default'; drawMap(); } };
  let mapDue = false;
  const mapSoon = () => { if (mapDue) return; mapDue = true; requestAnimationFrame(() => { mapDue = false; drawMap(); }); };
  const mapZoom = (f, x, y) => {
    if (menu.switching) return;
    const v = menu.whole ? mview.whole : mview.run, cv = $('map'), fx = x - cv.clientWidth / 2, fy = y - cv.clientHeight / 2, z2 = Math.max(1, Math.min(v.top, v.z * f));
    v.dx = fx - (fx - v.dx) * z2 / v.z; v.dy = fy - (fy - v.dy) * z2 / v.z; v.z = z2;      // the place under the fingers stays under them
    mapSoon();
  };
  const mapG = gestures($('map'), {
    pan: (dx, dy) => { const v = menu.whole ? mview.whole : mview.run; v.dx += dx; v.dy += dy; mapSoon(); },
    zoom: mapZoom,
    twice: (x, y) => {                                  // two taps: in to two and a half times at the place, or back to the fit
      if (menu.whole && menu.hit.some((q) => (q.x - x) ** 2 + (q.y - y) ** 2 < 26 * 26)) return false;      // (on a station they are two choices)
      const v = menu.whole ? mview.whole : mview.run; mapZoom(v.z > 1.05 ? 1 / v.z : 2.5, x, y);
    },
  });
  $('map').onclick = (e) => {
    if (mapG.moved()) return;                           // (the end of a drag or a pinch, not a choice)
    const i = hitAt(e);
    if (i < 0 || menu.train) return;
    if (menu.kind.camera) { menu.from = i; menu.to = -1; menu.whole = true; refresh(); return; }
    if (menu.from < 0 || (menu.from >= 0 && menu.to >= 0)) { menu.from = i; menu.to = -1; menu.whole = true; }
    else if (i !== menu.from) { menu.to = i; menu.whole = false; }
    refresh();
  };
  addEventListener('resize', drawMap);
  // (Settings, Help and About stand side by side under the back button by their names; where a language's three are more than the column holds they are set a little smaller. A phone has their icons.)
  const threeSnug = () => { if (!document.body.classList.contains('phone')) snug($('setbtn').parentNode, [$('setbtn'), $('helpbtn'), $('aboutbtn')]); };
  const openMenu = (open) => { if (open) openRunMap(false); menu.open = open; $('menu').classList.toggle('hidden', !open); $('pad').classList.toggle('hidden', open); if (open) { refresh(); threeSnug(); } titleTune(); };      // (the menus' tune comes and goes with it)
  // The chooser's back button, and Escape with the chooser open: back to the run in progress (a phone or tablet, whose pad
  // has a Menu button, had no way out of the menu but to start another run), or with no run back to the title screen
  const leaveMenu = () => { if (switching) return; if (run) openMenu(false); else showTitle(true); };
  $('backbtn').onclick = leaveMenu;
  $('start').onclick = async () => {
    titleTune(1.5);
    if (!wasm && !(await bringSim())) return;      // the first run: the simulator comes now, behind the loading screen, which stays up until this run's first picture
    const t = when();
    if (menu.kind.camera && wasm.el_free_camera) {         // no train: the camera over the station's track, the timetable trains running
      const st = ST[menu.from];
      wasm.el_other_trains(1); othersOn = true; if (wasm.el_player_train) wasm.el_player_train(0);
      if (wasm.el_consist_cta) wasm.el_consist_cta(0); if (wasm.el_consist) wasm.el_consist(0); if (wasm.el_field_shunts) wasm.el_field_shunts(0);
      if (wasm.el_consist_freight) wasm.el_consist_freight(-1);
      if (wasm.el_stop_areas) wasm.el_stop_areas(0);
      if (!(await setUpRun(() => wasm.el_free_camera(st.s, t.y, t.doy, t.seconds, t.zone.dst)))) return;
      if (resetLook) resetLook();
      run = { date: t.date, seconds: t.seconds, cam: { s: st.s, name: st.name, i: menu.from }, cfg: null, free: null, sched: null };
      document.body.classList.add('freecam'); setView(null); openMenu(false);
      return;
    }
    document.body.classList.remove('freecam');
    wasm.el_other_trains(menu.train ? 1 : 0); othersOn = !!menu.train; if (wasm.el_player_train) wasm.el_player_train(menu.train && !menu.kind.cta ? menu.train.tr.no : 0);      // (a CTA train's number is none of the North Shore's)
    if (wasm.el_consist_cta) wasm.el_consist_cta(menu.kind.ctaCars ? menu.kind.ctaCars(menu.train && menu.train.tr) : 0);
    if (wasm.el_field_shunts) wasm.el_field_shunts(menu.kind.id === 'electroliner' && $('shunts').checked ? 1 : 0);
    if (wasm.el_consist) wasm.el_consist(menu.kind.cars(menu.train && menu.train.tr));      // other trains keep their service on scheduled runs; a free run has the line to itself
    if (wasm.el_freight_seed) wasm.el_freight_seed(1 + Math.floor(Math.random() * 2147483646));      // the freight cars standing on the sidings, and a freight train's own, are other cars each run
    if (wasm.el_consist_freight) wasm.el_consist_freight(menu.kind.freight ? menu.kind.freight(menu.train && menu.train.tr) : -1);      // (after the seed: a freight's train is made up by it)
    const cfg = [menu.from, menu.to, t.y, t.doy, t.seconds, t.zone.dst];
    if (!(await setUpRun(() => wasm.el_configure(...cfg)))) return;
    if (resetLook) resetLook();
    run = { date: t.date, seconds: t.seconds, cfg, free: menu.train ? null : freeCard(cfg), sched: menu.train ? { no: menu.train.tr.no, cta: !!menu.kind.cta, what: menu.train.tr.name || (menu.kind.id === 'electroliner' ? 'Electroliner' : kindName(menu.train.tr.kind, true)), stops: menu.train.stops.map((st) => ({ ...st, at: null })) } : null };
    if (run.sched) { run.sched.stops[0].at = -1; run.sched.tick = 0; }      // starts from here
    setView(null); openMenu(false);
  };
  refresh();

  // ---- About, Settings, and the timetable card put away or shown ----
  // A dialog over the page (paused while it is open): About shows about.md; Settings chooses which buildings are drawn, by
  // what they rest on (the source tags of src/scene.h: a building carrying any tag switched off is left out).
  const dlg = { open: null, since: 0 };
  const showDlg = (id) => { const was = dlg.open; if (was) $(was).classList.remove('on'); dlg.open = id; dlg.since = performance.now(); if (id) $(id).classList.add('on'); if (id === 'settings' && was !== 'settings') settingsOpened(); if (was === 'settings' && id !== 'settings') settingsClosed(); titleTune(); };      // (a panel over the title screen has the menus' tune)
  const settled = () => performance.now() - dlg.since > 400;      // (a tap that opened a dialog from the pad is not also taken as a tap on what then lies under the finger)
  // A pad button acts on its pointerdown; the click the same tap makes afterwards lands on whatever then lies under the
  // finger (a dialog the button has just opened), so it is dropped, whenever it comes. A new touch forgets it.
  let padTap = false;
  addEventListener('pointerdown', (e) => { padTap = !!(e.target && e.target.closest && e.target.closest('#pad')); }, true);
  addEventListener('click', (e) => {
    if (!padTap) return;
    padTap = false;
    if (!(e.target && e.target.closest && e.target.closest('#pad'))) { e.stopPropagation(); e.preventDefault(); }
  }, true);
  for (const id of ['about', 'news', 'settings', 'helpdlg']) { $(id).querySelector('.x').onclick = () => { if (settled()) showDlg(null); }; $(id).addEventListener('pointerdown', (e) => { if (e.target.id === id && settled()) showDlg(null); }); }
  const md = (src) => {        // the little Markdown about.md, news.md and help.md use: headings (with or without a space after the #), paragraphs, lists, rules, bold, italic, code, links
    const esc = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
    const inl = (s) => esc(s).replace(/`([^`]+)`/g, '<code>$1</code>').replace(/\*\*([^*]+)\*\*/g, '<b>$1</b>').replace(/(^|[^*\w])\*([^*\s][^*]*)\*/g, '$1<i>$2</i>')
      .replace(/\[([^\]]+)\]\((https?:[^)\s]+)\)/g, '<a href="$2" target="_blank" rel="noopener">$1</a>');
    const out = []; let list = null, para = [];
    const flush = () => {
      if (para.length) { out.push('<p>' + inl(para.join(' ')) + '</p>'); para = []; }
      if (list) { out.push(`<${list.t}>` + list.items.map((x) => '<li>' + inl(x) + '</li>').join('') + `</${list.t}>`); list = null; }
    };
    for (const raw of src.replace(/\r/g, '').split('\n')) {
      const line = raw.trim(); let m;
      if (!line) { flush(); continue; }
      if ((m = line.match(/^(#{1,4})(?:\s+|(?=[^\s#\d]))(.*)$/))) { flush(); out.push(`<h${m[1].length}>${inl(m[2])}</h${m[1].length}>`); continue; }
      if (/^(-{3,}|\*{3,})$/.test(line)) { flush(); out.push('<hr>'); continue; }
      if ((m = raw.match(/^\s*[-*]\s+(.*)$/)) || (m = raw.match(/^\s*\d+[.)]\s+(.*)$/))) {
        const t = /^\s*\d/.test(raw) ? 'ol' : 'ul';
        if (para.length || (list && list.t !== t)) flush();
        if (!list) list = { t, items: [] }; list.items.push(m[1]); continue;
      }
      if (list && /^\s{2,}\S/.test(raw)) { list.items[list.items.length - 1] += ' ' + line; continue; }      // a list item carried on
      if (list) flush();
      para.push(line);
    }
    flush(); return out.join('');
  };
  let aboutLoaded = false;
  // The version and the day it was published: the moment of the version
  // bump, stamped on index.html by tools/bump_version.py, written as the reader's own date.
  const PUBLISHED = (document.getElementById('loading') || { dataset: {} }).dataset.published || '';      // (read now: the loading screen is not always there)
  const publishedOn = () => {
    const d = new Date(PUBLISHED);
    if (isNaN(d)) return '';
    return Words.date(d);
  };
  const verLine = () => { const on = publishedOn(); return version ? '<p class="ver">' + TH(on ? 'about.version' : 'about.version_only', { version, date: on }) + '</p>' : ''; };
  // a text as Words.text gives it: the language's own, or the English one, which in a page of another language is marked as English (it is read out and set in capitals as such)
  const mdOf = (t) => (t.lang === document.documentElement.lang ? md(t.text) : `<div lang="${t.lang}">${md(t.text)}</div>`);
  const openAbout = () => {
    showDlg('about');
    if (aboutLoaded) return;
    const body = $('about').querySelector('.body'); body.innerHTML = '<p>' + TH('loading.loading') + '</p>';
    Words.text('about.md', VQ).then((t) => { body.innerHTML = mdOf(t) + verLine(); aboutLoaded = true; }).catch(() => { body.innerHTML = '<p>' + TH('about.failed') + '</p>' + verLine(); });
  };
  // News: news.md, as About shows about.md. The button on the title screen has a small light on it while there is something in
  // it that has not been read: what it says is held against what it said when News was last opened, which the browser keeps
  // (as a number made from the English words, so that the reader's language is no matter). It is asked for afresh each time, with
  // no version in its address, for it may change between versions. (0.3.13: where nothing is kept, on a first visit or in a window
  // that keeps nothing, there is no light: it is for what is new since the last visit. The owner had it at every loading.)
  const news = { text: null, at: -1e9 };
  try { for (const k of Object.keys(localStorage)) if (/^test\.\d+$/.test(k)) localStorage.removeItem(k); } catch (e) {}      // (what the test page of 28 December 2026 left in a browser)
  const newsMark = (t) => { let h = 5381; for (const c of (t.english || t.text).replace(/\s+/g, ' ').trim()) h = (h * 33 ^ c.codePointAt(0)) >>> 0; return h.toString(36); };
  const newsShown = () => {
    let read = null; try { read = localStorage.getItem('el-news'); if (!read && news.text) localStorage.setItem('el-news', newsMark(news.text)); } catch (e) {}
    const fresh = !!news.text && !!read && read !== newsMark(news.text), b = $('titlenews');
    b.classList.toggle('fresh', fresh); if (fresh) b.setAttribute('aria-label', T('title.news_unread')); else b.removeAttribute('aria-label');
  };
  const newsFetch = () => {
    news.at = performance.now(); const how = { cache: 'no-cache' };
    return Words.text('news.md', '', how).then(async (t) => { if (t.lang !== 'en') t.english = await fetch('news.md', how).then((r) => (r.ok ? r.text() : t.text)); news.text = t; newsShown(); return t; });
  };
  const openNews = () => {
    const body = $('news').querySelector('.body'), read = (t) => { body.innerHTML = mdOf(t); try { localStorage.setItem('el-news', newsMark(t)); } catch (e) {} newsShown(); };
    showDlg('news'); if (news.text) read(news.text); else body.innerHTML = '<p>' + TH('loading.loading') + '</p>';
    newsFetch().then((t) => { if (dlg.open === 'news') read(t); }).catch(() => { if (!news.text) body.innerHTML = '<p>' + TH('news.failed') + '</p>'; });
  };
  const SOURCES = [
    [T('set.stood'), [
      [0x0001, T('set.stood_records'), 'the assessor dates it to 1950 or before'],
      [0x0002, T('set.stood_district'), 'no record of its own: its district was built up by 1950'],
      [0x0004, T('set.stood_photographs'), 'a building, or a built-up block, shows on a photograph of the time'],
      [0x0008, T('set.stood_map'), 'a period map or plan shows it'],
      [0x0010, T('set.stood_written'), 'histories, registers, encyclopedias'],
      [0x0020, T('set.stood_assumed'), 'from its surroundings, with nothing direct'],
    ]],
    [T('set.shape'), [
      [0x0100, T('set.shape_outline'), "it still stands, or today's building on the lot lends its outline"],
      [0x0200, T('set.shape_records'), 'kind, storeys or walls from a record'],
      [0x0400, T('set.shape_measured'), 'outline or place measured on a period air photograph or map'],
      [0x0800, T('set.shape_photographs'), 'modelled with the help of photographs'],
      [0x1000, T('set.shape_drawings'), 'modelled from architectural drawings or surveys'],
      [0x2000, T('set.shape_descriptions'), 'built by hand from cited heights, storeys and descriptions'],
      [0x8000, T('set.shape_rebuilt'), 'a stand-in of its period and district for a building that is gone'],
    ]],
  ];
  const QUALITY = [['set.low', 'set.low_short'], ['set.medium', 'set.medium_short'], ['set.high', 'set.high_short'], ['set.ultra', 'set.ultra_short']].map((q, i) => [T(q[0]), T(q[1]), T('unit.megabytes', { n: QUALITY_MB[i] })]);
  // A notice in the middle of the picture, for what the user must not miss (it turns with the page; index.html, #toast):
  // it stays until told otherwise, or for `ms` thousandths of a second.
  let toastT = 0;
  const toast = (text, ms) => { const o = $('toast'); clearTimeout(toastT); o.textContent = text || ''; o.classList.toggle('on', !!text); if (text && ms) toastT = setTimeout(() => o.classList.remove('on'), ms); };
  // ---- a newer version on the site ----
  // A tab left open for weeks goes on running the version it was opened with, and nothing told the user. So the page asks
  // the site for version.txt (past every cache) and, when that is newer than the script it is running, shows a bar with a
  // Refresh button (index.html, #update). It asks: when the page is opened; when the tab comes back into view or gets the
  // focus back, if six hours have passed since it last asked; and once a day while it stays in view. It never asks while
  // the tab is hidden or out of focus, and keeps no timer running then. Times are read off the clock, not counted by the
  // timer, so a computer or phone that slept is seen to have been away. A failed request is tried again after ten minutes.
  const UPD_BACK = 6 * 3600e3, UPD_DAY = 24 * 3600e3, UPD_RETRY = 600e3, UPD_TICK = 1800e3;
  const upd = { at: 0, retry: 0, busy: false, timer: 0 };
  const verNewer = (a, b) => { const x = a.split('.').map(Number), y = b.split('.').map(Number); for (let i = 0; i < 3; i++) if (x[i] !== y[i]) return x[i] > y[i]; return false; };
  const inView = () => !document.hidden && document.hasFocus();
  const checkVersion = async () => {
    const mine = OWN || version;
    if (upd.busy || !inView() || !/^\d+\.\d+\.\d+$/.test(mine)) return;
    upd.busy = true;
    let v = '';
    try { const r = await fetch('version.txt?t=' + Date.now(), { cache: 'no-store' }); if (r.ok) v = (await r.text()).trim(); } catch (e) { /* tried again later */ }
    upd.busy = false;
    if (!/^\d+\.\d+\.\d+$/.test(v)) { upd.retry = Date.now() + UPD_RETRY; return; }
    upd.at = Date.now(); upd.retry = 0;
    if (!verNewer(v, mine)) return;
    const o = $('update');
    o.querySelector('.msg').textContent = T('update.out', { new: v, old: mine });
    o.classList.add('on');
  };
  const updDue = (gap) => { const now = Date.now(); return upd.retry ? now >= upd.retry : now - upd.at >= gap; };
  const updArm = () => {                                // the half-hourly look at the clock, kept only while in view
    clearTimeout(upd.timer);
    upd.timer = inView() ? setTimeout(() => { if (updDue(UPD_DAY)) checkVersion(); updArm(); }, UPD_TICK) : 0;
  };
  const updWatch = () => { if (inView() && updDue(UPD_BACK)) checkVersion(); updArm(); };      // on every change of sight or focus
  // Refresh: the page is first fetched afresh past the browser's own cache (the site lets a copy be kept ten minutes, and
  // a reload asked for by a page may be answered from that copy: the owner's browser stayed on 0.2.77 with 0.2.78 out),
  // then loaded again; if that fetch fails the page is loaded again all the same.
  $('update').querySelector('.re').onclick = () => {
    const again = () => location.reload();
    try { fetch(location.href.split('#')[0], { cache: 'reload' }).then(again, again); setTimeout(again, 4000); } catch (e) { again(); }
  };
  $('update').querySelector('.x').onclick = () => $('update').classList.remove('on');      // it comes back at the next check
  document.addEventListener('visibilitychange', updWatch);
  for (const e of ['focus', 'blur', 'pageshow', 'pagehide']) addEventListener(e, updWatch);
  updWatch();
  // Render quality with a simulator there: moving the slider only records the level; the scene is built again once, when
  // Settings is closed, and a notice says so while it is done (the owner, 23 December 2026: "It should wait to rebuild until
  // the users hits done"; before, it was rebuilt at each change, and all that said so was the dim line under the slider).
  let qualityAtOpen = 3, qualityBusy = false;
  const qualityWaits = () => !!(wasm && wasm.el_quality) && dlg.open === 'settings' && quality !== qualityAtOpen;
  const showHeld = (text) => {           // the dim line under the slider: what is held now (nothing to say until there is a simulator)
    const o = $('settings').querySelector('.qnow'); if (!o) return;
    o.textContent = text || (qualityWaits() ? T('set.quality_waits', { level: QUALITY[quality][0] }) : T('set.held', { size: wasm && memory ? megabytes(heldBytes()) : '\u2013' }));
  };
  const showQuality = (q) => {
    const o = $('settings').querySelector('.qual'); if (!o) return;
    o.querySelector('input').value = q;
    o.querySelectorAll('.qt span').forEach((x) => x.classList.toggle('on', +x.dataset.q === q));
  };
  // The dim line under the traffic slider (the owner, 23 December 2026): with a map loaded a change does not show at once,
  // for it only alters how often trains are sent out from then on; with none loaded there is nothing to say.
  // With a map loaded a change is acted on when Settings is closed: the 'L' trains are set out afresh at the new level
  // (el_traffic_refill: the lines filled again as at the start of a run, so the trains in sight jump). Until then the
  // line says so. A simulator without that call (an older one) changes gradually, and the line says that.
  let trafficAtOpen = traffic, othersOn = false;      // othersOn: the run in progress has other trains (a timetable run or the free camera; a free run has none)
  const trafficWaits = () => !!wasm && dlg.open === 'settings' && traffic !== trafficAtOpen;
  const showTrafficNote = () => {
    const o = $('settings').querySelector('.tnow'); if (!o) return;
    o.textContent = !wasm ? '' : !wasm.el_traffic_refill ? T('set.traffic_slowly')
      : !trafficWaits() ? '' : othersOn ? T('set.traffic_waits', { level: TRAFFIC[traffic] }) : T('set.traffic_none');
  };
  const showTraffic = (t) => {
    showTrafficNote();
    const o = $('settings').querySelector('.qual.traf'); if (!o) return;
    o.querySelector('input').value = t;
    o.querySelectorAll('.qt span').forEach((x) => x.classList.toggle('on', +x.dataset.l === t));
  };
  const setTraffic = (t) => {
    traffic = Math.max(0, Math.min(2, t | 0));
    try { localStorage.setItem('electroliner.traffic', String(traffic)); } catch (x) {}
    toSim('el_traffic', traffic, true); showTraffic(traffic);
  };
  const setQuality = (q) => {
    q = Math.max(0, Math.min(3, q | 0)); const changed = q !== quality; quality = q;
    try { localStorage.setItem('electroliner.quality', String(quality)); } catch (x) {}
    showQuality(quality);
    if (!changed) return;
    if (!wasm || !wasm.el_quality) { toSim('el_quality', quality, true); return; }      // no simulator yet: kept for when there is one
    SIMSET.el_quality.value = quality;                                                   // (so that a simulator started afresh is started at it)
    showHeld();
  };
  const setSmoke = (on) => { smoke = !!on; try { localStorage.setItem('electroliner.smoke', on ? '1' : '0'); } catch (x) {} toSim('el_smoke', on ? 1 : 0); };
  const setBeam = (which, on) => {                             // which: 'self' or 'other'
    beam[which] = !!on;
    try { localStorage.setItem(which === 'self' ? 'electroliner.beam' : 'electroliner.beamOther', on ? '1' : '0'); } catch (x) {}
    if (beam.self || beam.other) withBeam();                   // (the program with the lights is made now, not at the first dark frame)
    toSim('el_beam', (beam.self ? 1 : 0) | (beam.other ? 2 : 0));
    $('settings').querySelectorAll('.opt[data-beam]').forEach((o) => o.classList.toggle('on', beam[o.dataset.beam]));
  };
  const settingsOpened = () => { qualityAtOpen = quality; trafficAtOpen = traffic; showTrafficNote(); };
  const settingsClosed = () => {
    // The 'L' trains set out afresh, here and now, before the picture is seen again (the owner, 23 December 2026: "insert
    // new trains before going back to in-game screen"): this runs in the same turn that takes the panel down, so nothing
    // is painted between, and the first picture after Settings has the new trains in it.
    let said = '';
    if (wasm && wasm.el_traffic_refill && traffic !== trafficAtOpen) { try { if (wasm.el_traffic_refill()) said = T('set.traffic_done', { level: TRAFFIC[traffic] }); } catch (x) {} }
    trafficAtOpen = traffic;
    if (!wasm || !wasm.el_quality || quality === qualityAtOpen || qualityBusy) { if (said) toast(said, 2400); return; }
    // the scene is built again to the new level: said first and painted, then done (the page stands still while it is)
    const name = QUALITY[quality][0]; qualityBusy = true; qualityAtOpen = quality;
    toast(T('set.quality_building', { level: name })); document.body.style.cursor = 'progress';
    const go = () => { try { wasm.el_quality(quality); } finally { qualityBusy = false; document.body.style.cursor = ''; toast(T('set.quality_built', { level: name }) + (said && ' ' + said), 2400); } };
    requestAnimationFrame(() => requestAnimationFrame(() => setTimeout(go, 30)));
  };
  setInterval(() => { if (dlg.open === 'settings' && !qualityBusy) showHeld(); }, 500);
  let hideSrc = 0;
  try { hideSrc = (+localStorage.getItem('electroliner.hideSrc') || 0) & 0xffff; } catch (x) {}
  const setHide = (mask) => {
    hideSrc = mask & 0xffff;
    try { localStorage.setItem('electroliner.hideSrc', String(hideSrc)); } catch (x) {}
    toSim('el_hide_sources', hideSrc);
    $('settings').querySelectorAll('.opt[data-bit]').forEach((o) => o.classList.toggle('on', !(hideSrc & +o.dataset.bit)));
  };
  // What is shown over the picture besides the speed and the lever's bar, which are always there: the High-vis HUD, the stop
  // areas and the name boards in the scene (all on unless switched off), and the gauge HUD. (The readout's lines of small words
  // and the bar with the time and date went on 30 December 2026: the owner, "it's extraneous". The High-vis HUD has what they said.)
  // A choice made in Settings is kept in the browser, and only a choice: what 0.2.37-38 kept under 'electroliner.placards'
  // and 'electroliner.stops' was written whether chosen or not, so it is not read.
  // The names are the bits of the simulator's mask (el_placards): 1 the stations', 2 the landmarks', 4 the parks' and
  // cemeteries', 8 the waters'. The first two are kept under 'electroliner.names' and the two added later under
  // 'electroliner.areaNames', each written only when one of its own switches is used: a browser that kept the first
  // before there were parks and waters to name has no second, and so has those two on, as everyone has to begin with.
  // The switch towers' (16), added later again, are kept under a key of their own for the same reason
  // ('electroliner.towerNames', '1' or '0', written only when its switch is used).
  const NAME_BIT = { st: 1, lm: 2, pk: 4, wa: 8, sw: 16 };
  const view = { hv: true, names: 31, stops: true, gauges: false, speed: true };
  try {
    view.gauges = localStorage.getItem('electroliner.gauges') === '1';      // (the gauge HUD: off unless switched on)
    view.speed = localStorage.getItem('electroliner.speedbox') !== '0';      // (the box with the speed and the controls' bars)
    const v = localStorage.getItem('electroliner.hv'); if (v != null) view.hv = v !== '0';
    const nm = localStorage.getItem('electroliner.names'); if (nm != null) view.names = (view.names & 28) | ((+nm || 0) & 3);
    const an = localStorage.getItem('electroliner.areaNames'); if (an != null) view.names = (view.names & 19) | ((+an || 0) & 12);
    const tn = localStorage.getItem('electroliner.towerNames'); if (tn != null) view.names = (view.names & 15) | (tn === '0' ? 0 : 16);
    const sa = localStorage.getItem('electroliner.stopAreas'); if (sa != null) view.stops = sa === '1';
  } catch (x) {}
  const VIEWS = [
    ['hv', T('set.high_vis'), 'the time, the next stop, the next signal and what it shows, and the next speed restriction, in large figures at the upper left'],
    ['speed', T('set.speed'), 'the speed and what the controls are at, at the lower left'],
    ['gauges', T('set.gauges'), "the Electroliner's gauge board as it stands in the cab, seen head-on at the top of the picture, from any view"],
    ['stops', T('set.stops'), "a translucent green strip on the track at each stop of the train's timetable: where the front of the train must come to a stand for the stop to count"],
  ];
  // the name boards, under a heading of their own in the same section (the owner, 30 December 2026)
  const NAMES = [
    ['lm', T('set.names_landmarks'), 'the names of the landmark buildings in view, over their roofs'],
    ['pk', T('set.names_parks'), 'the names of the larger parks and cemeteries by the line, on green boards over their grounds'],
    ['st', T('set.names_stations'), 'a name board over the track at each station'],
    ['sw', T('set.names_towers'), 'the names of the switch towers by the tracks (Tower 18, Clark Junction, Howard), on rust boards over their roofs'],
    ['wa', T('set.names_water'), 'the names of the lake, the rivers, the harbors and the lagoons in view, on blue boards over the water'],
  ];
  const viewOn = (k) => (k === 'gauges' ? view.gauges : k === 'speed' ? view.speed : k === 'hv' ? view.hv : k === 'stops' ? view.stops : !!(view.names & NAME_BIT[k]));
  // (its size goes with the switch: the plate's share of the picture's height in thousandths, 0.345 on a desk and 0.399 on a phone, 15 and 33 per cent over the 0.30 it
  // had at first; the owner, 29 December 2026. The page's notice bar keeps clear by the same figure: --gs, index.html. On a phone it stands at the upper left, over the pad's
  // buttons and in line with them, 14 px in, and is gone while the camera is flown, whose up and down buttons are there: the owner, 31 December 2026)
  const gaugeSet = () => {
    const phone = document.body.classList.contains('phone'), share = phone ? 0.399 : 0.345, h = parseFloat(document.body.style.getPropertyValue('--sh')) || innerHeight; document.body.style.setProperty('--gs', String(share));
    toSim('el_gauge_hud', view.gauges ? [Math.round(share * 1000) * (upNow('gauges') ? 1 : -1), phone ? Math.round(14 / h * 1000) : 0] : [0, 0]);      // (under 0: on, but closed)
  };
  // Closed by its x but not switched off (a desktop's: index.html, .hx): a small bar where it stood then brings it back, as the timetable card's and the key legend's do. Off in Settings, it leaves no bar. (The owner,
  // 31 December 2026: "if the huds have merely been closed not turned off have more corner title bars"; "if gauge hud is enable and user clicks x, give is a Gauges title tab at the top middle".) A touch screen has no x,
  // and holds nothing closed.
  const shut = { hv: false, speed: false, gauges: false }, shutKey = (k) => 'electroliner.' + k + 'Shut';
  try { for (const k of Object.keys(shut)) shut[k] = localStorage.getItem(shutKey(k)) === '1'; } catch (x) {}
  const upNow = (k) => view[k] && (!shut[k] || document.body.classList.contains('touch'));
  const speedSet = () => { const on = upNow('speed'); $('hud').classList.toggle('hidden', !on); $('hudtab').classList.toggle('hidden', on || !view.speed); };      // (the High-vis HUD's: hvPanel; the gauges': hud)
  const setShut = (k, to) => { shut[k] = to; try { localStorage.setItem(shutKey(k), to ? '1' : '0'); } catch (x) {} gaugeSet(); speedSet(); };
  gaugeSet(); speedSet();
  const setView = (k) => {
    if (k in shut) setShut(k, false);                         // (its switch brings it whole or takes it away)
    if (k === 'gauges') { view.gauges = !view.gauges; gaugeSet(); try { localStorage.setItem('electroliner.gauges', view.gauges ? '1' : '0'); } catch (x) {} }
    else if (k === 'speed') { view.speed = !view.speed; speedSet(); try { localStorage.setItem('electroliner.speedbox', view.speed ? '1' : '0'); } catch (x) {} }
    else if (k === 'hv') view.hv = !view.hv; else if (k === 'stops') view.stops = !view.stops; else if (NAME_BIT[k]) view.names ^= NAME_BIT[k];
    try {                                                     // (kept only once chosen: until then the defaults hold)
      if (k === 'hv') localStorage.setItem('electroliner.hv', view.hv ? '1' : '0');
      if (k === 'st' || k === 'lm') localStorage.setItem('electroliner.names', String(view.names & 3));
      if (k === 'pk' || k === 'wa') localStorage.setItem('electroliner.areaNames', String(view.names & 12));
      if (k === 'sw') localStorage.setItem('electroliner.towerNames', view.names & 16 ? '1' : '0');
      if (k === 'stops') localStorage.setItem('electroliner.stopAreas', view.stops ? '1' : '0');
    } catch (x) {}
    toSim('el_placards', view.names);
    $('settings').querySelectorAll('.opt[data-view]').forEach((o) => o.classList.toggle('on', viewOn(o.dataset.view)));
  };
  {
    const body = $('settings').querySelector('.body');
    // Render quality: a slider of four stops, each level's name over its stop and under it the most the page should hold at
    // that level (QUALITY_MB: the program's memory and the mesh data together at the heaviest place on the line, the Loop,
    // measured and rounded up; docs/DATA.md). The labels are set out over the travel of the slider's thumb (index.html).
    // The group is headed Graphics (the owner, 23 December 2026), the slider keeps its own name on a line over it, and under
    // it come the two switches of the dynamic lights.
    let h = '<div class="grp">' + TH('set.graphics') + '</div><div class="lbl">' + TH('set.quality') + '</div>';
    h += '<div class="qual"><div class="qt top">' + QUALITY.map((q, i) => `<span data-q="${i}"><b>${safe(q[0])}</b><i>${safe(q[1])}</i></span>`).join('') + '</div><input type="range" min="0" max="3" step="1" aria-label="' + TH('set.quality') + '">'
      + '<div class="qt bot">' + QUALITY.map((q, i) => `<span data-q="${i}">${safe(q[2])}</span>`).join('') + '</div></div><div class="qnow"></div>';
    h += '<div class="opt" data-beam="self"><span>' + TH('set.beam_own') + '<small>after dark the headlight of your train lights the track and whatever stands in its beam (poles, bridges, platforms, a train ahead), in place of the patch of light painted on the track. It casts no shadows</small></span><i class="sw"></i></div>';
    h += '<div class="opt" data-beam="other"><span>' + TH('set.beam_others') + '<small>the headlights of the other trains light the track and what stands before them too: the nearest three trains</small></span><i class="sw"></i></div>';
    h += '<div class="opt" data-smoke="1"><span>' + TH('set.smoke') + '</span><i class="sw"></i></div>';
    // Audio: a tick box and a volume for the page's sound as a whole and for the menus' music (the owner, 23 December 2026:
    // "enable/disable tick box ... with volume slider for both main volume and music volume"). A slider's place is the
    // square root of the level it sets, so that its middle is about half as loud and not nearly full.
    h += '<div class="grp">' + TH('set.audio') + '</div>'
      + '<div class="aud" data-audio="sound"><label><input type="checkbox"><span>' + TH('set.sound') + '<small>all of the page\'s sound: the same switch as the speaker buttons and the Q key</small></span></label><input type="range" min="0" max="100" step="1" aria-label="' + TH('set.sound_volume') + '"></div>'
      + '<div class="aud" data-audio="music"><label><input type="checkbox"><span>' + TH('set.music') + '<small>the tunes on the title screen and behind the menus, Settings, Help and About</small></span></label><input type="range" min="0" max="100" step="1" aria-label="' + TH('set.music_volume') + '"></div>';
    h += '<div class="grp">' + TH('set.display') + '</div>';      // (the groups in the order the owner set on 23 December 2026: Graphics, Audio, Display, Buildings)
    // The language: the one the browser asks for, or one of those there are, each by its own name (web/words.js; languages.txt)
    h += '<div class="lang"><label for="lang">' + TH('set.language') + '</label><select id="lang" autocomplete="off"><option value="">' + TH('set.language_auto') + '</option>' + Words.list.map((l) => `<option value="${l.slug}">${safe(l.name)}</option>`).join('') + '</select></div><div class="lnow"></div>';
    const viewRow = (cls) => ([k, name, what]) => `<div class="opt${cls}" data-view="${k}"><span>${safe(name)}<small>${what}</small></span><i class="sw"></i></div>`;
    h += VIEWS.map(viewRow('')).join('') + '<div class="sub">' + TH('set.names') + '</div>' + NAMES.map(viewRow(' in')).join('');
    h += '<div class="grp">' + TH('set.simulation') + '</div><div class="lbl">' + TH('set.traffic') + '</div>'
      + '<div class="qual traf"><div class="qt top">' + TRAFFIC.map((n, i) => `<span data-l="${i}">${safe(n)}</span>`).join('') + '</div><input type="range" min="0" max="2" step="1" aria-label="' + TH('set.traffic') + '"></div><div class="tnow"></div>';
    h += '<div class="opt" data-adv="1"><span>' + TH('set.advanced') + '</span><i class="sw"></i></div>';
    h += '<div class="grp">' + TH('set.buildings') + '</div><div class="note">Which buildings are drawn, by what each rests on. A building usually rests on more than one source; switching one off leaves out every building that rests on it.</div>';
    for (const [grp, opts] of SOURCES) {
      h += `<div class="sub">${safe(grp)}</div>`;      // (two parts of one section: the owner, 30 December 2026)
      for (const [bit, name, what] of opts) h += `<div class="opt in" data-bit="${bit}"><span>${safe(name)}<small>${what}</small></span><i class="sw"></i></div>`;
    }
    body.innerHTML = h;
    body.querySelectorAll('.opt[data-bit]').forEach((o) => { o.onclick = () => { if (settled()) setHide(hideSrc ^ +o.dataset.bit); }; });
    body.querySelectorAll('.opt[data-view]').forEach((o) => { o.onclick = () => { if (settled()) setView(o.dataset.view); }; });
    {
      const S = window.ElSound, row = (k) => body.querySelector('.aud[data-audio="' + k + '"]');
      const sb = row('sound').querySelector('input[type=checkbox]'), ss = row('sound').querySelector('input[type=range]');
      const mb = row('music').querySelector('input[type=checkbox]'), ms = row('music').querySelector('input[type=range]');
      ss.value = Math.round(Math.sqrt(S.volume()) * 100); ms.value = Math.round(Math.sqrt(S.musicVolume()) * 100);
      sb.onclick = (e) => { if (!settled()) { e.preventDefault(); return; } toggleSound(); };
      mb.onclick = (e) => {
        if (!settled()) { e.preventDefault(); return; }
        menuMusic = !menuMusic; try { localStorage.setItem('electroliner.menuMusic', menuMusic ? '1' : '0'); } catch (x) {}
        soundShown(); titleTune();
      };
      const lev = (el) => (el.value / 100) ** 2;
      ss.oninput = () => S.setVolume(lev(ss), false); ss.onchange = () => S.setVolume(lev(ss));
      ms.oninput = () => S.setMusicVolume(lev(ms), false); ms.onchange = () => S.setMusicVolume(lev(ms));
    }
    body.querySelectorAll('.opt[data-adv]').forEach((o) => { o.onclick = () => { if (settled()) setAdvanced(!adv.on); }; o.classList.toggle('on', adv.on); });
    body.querySelectorAll('.opt[data-beam]').forEach((o) => { o.onclick = () => { if (settled()) setBeam(o.dataset.beam, !beam[o.dataset.beam]); }; o.classList.toggle('on', beam[o.dataset.beam]); });
    body.querySelectorAll('.opt[data-smoke]').forEach((o) => { o.onclick = () => { if (settled()) { setSmoke(!smoke); o.classList.toggle('on', smoke); } }; o.classList.toggle('on', smoke); });
    const qin = body.querySelector('.qual input');
    qin.oninput = () => showQuality(+qin.value);                 // while it is dragged: the labels follow
    qin.onchange = () => setQuality(+qin.value);                 // let go: the level is set
    body.querySelectorAll('.qual:not(.traf) .qt span').forEach((o) => { o.onclick = () => { if (settled()) setQuality(+o.dataset.q); }; });
    showQuality(quality); showHeld();
    const tin = body.querySelector('.qual.traf input');
    tin.oninput = () => showTraffic(+tin.value); tin.onchange = () => setTraffic(+tin.value);
    body.querySelectorAll('.qual.traf .qt span').forEach((o) => { o.onclick = () => { if (settled()) setTraffic(+o.dataset.l); }; });
    showTraffic(traffic);
    // another language: the page is loaded again for it at once, but not over a run, which is kept: a line under the list then says when it comes
    $('lang').value = Words.chosen(); $('lang').onchange = () => { const other = Words.choose($('lang').value); if (other && !run) location.reload(); else body.querySelector('.lnow').textContent = other ? T('set.language_later') : ''; };
    $('settings').querySelector('.all').onclick = () => { if (settled()) setHide(0); };
    $('settings').querySelector('.ok').onclick = () => { if (settled()) showDlg(null); };
    setHide(hideSrc); setView(null);
  }
  $('setbtn').onclick = () => showDlg('settings'); $('aboutbtn').onclick = openAbout;
  // The timetable card of a scheduled run: its x puts it away; T, the tab in its place, or the pad's card button bring it
  // back. A phone starts with it put away (there is little room over the picture).
  const card = { open: !(touchy && Math.min(innerWidth, innerHeight) < 600) };
  $('sheetx').onclick = () => { card.open = false; }; $('sheettab').onclick = () => { card.open = true; };
  // The key legend of a desktop the same (the owner, 31 December 2026): its x puts it away, and a bar in its corner brings it back. How it was left holds for the next time.
  const setLegend = (on) => { try { localStorage.setItem('electroliner.legend', on ? '1' : '0'); } catch (x) {} $('help').classList.toggle('hidden', !on); $('helptab').classList.toggle('hidden', on); };
  { let on = true; try { on = localStorage.getItem('electroliner.legend') !== '0'; } catch (x) {} setLegend(on); }
  $('helpx').onclick = () => setLegend(false); $('helptab').onclick = () => setLegend(true);
  // and the other three over the picture, the High-vis HUD, the speed box and the gauges, the same
  document.querySelectorAll('.hx').forEach((b) => { b.onclick = () => setShut(b.dataset.off, true); });
  document.querySelectorAll('.ctab[data-on]').forEach((b) => { b.onclick = () => setShut(b.dataset.on, false); });

  const KEYS = { KeyW: 1, ArrowUp: 1, KeyS: 2, ArrowDown: 2, Space: 3, KeyC: 4, KeyR: 5, KeyU: 7, KeyX: 9, KeyH: 10, KeyG: 11, KeyB: 19, KeyL: 22 };      // 10: horn or whistle, while held; 11: the bell, on and off; 22: the cab light, on and off (out when a run begins)
  // a camera's (src/sim.h, KEY_CAM_*): held to move it, the free camera or, while it is flown, the one tied to the moving train (B; four arrows on the pad); R (or Home) takes it back to where it starts from, over its station or behind the train, V turns it to the driver's place in the cab, C sends it round that
  const CAMKEYS = { KeyW: 12, ArrowUp: 12, KeyS: 13, ArrowDown: 13, KeyA: 14, ArrowLeft: 14, KeyD: 15, ArrowRight: 15, KeyE: 16, PageUp: 16, KeyQ: 17, PageDown: 17, ShiftLeft: 18, ShiftRight: 18, KeyR: 5, Home: 5, KeyU: 7, KeyB: 19, KeyV: 20, KeyC: 21 };
  const flying = () => (run && !run.cam && wasm && wasm.el_flying ? wasm.el_flying() : 0), camKeys = () => !!run && (!!run.cam || flying() > 0);      // (flying: 2 while it goes round the driver)
  // The advanced controls (Settings; the owner, 29 December 2026): the controller is worked a point at a time and the brake valve a
  // position at a time (src/control.h). W and S, or the up and down arrows, are then the controller's; D or the right arrow
  // moves the brake valve toward application, A or the left arrow toward release (src/sim.h, KEY_BRAKE_APPLY, KEY_BRAKE_RELEASE).
  const ADVKEYS = Object.assign({}, KEYS, { KeyD: 23, ArrowRight: 23, KeyA: 24, ArrowLeft: 24 });
  // the brake valves' positions for the strip under the brake's bar (the readout, with the advanced controls): where each
  // begins and ends, in hundredths of the strip, and its letters' label. 0 the Electroliner's valve, 1 the others'
  const QUADS = [{ cuts: [0, 12, 64, 76, 88, 100], keys: ['hud.q_release', 'hud.q_self', 'hud.q_auto_lap', 'hud.q_auto_service', 'hud.q_emergency'] },
                 { cuts: [0, 25, 50, 75, 100], keys: ['hud.q_release', 'hud.q_lap', 'hud.q_service', 'hud.q_emergency'] }];
  const keymap = () => (camKeys() ? CAMKEYS : adv.on ? ADVKEYS : KEYS);
  const setAdvanced = (on) => {
    adv.on = !!on; try { localStorage.setItem('electroliner.advanced', adv.on ? '1' : '0'); } catch (x) {}
    document.body.classList.toggle('adv', adv.on); toSim('el_advanced', adv.on ? 1 : 0); if (typeof layout === 'function') layout();
    $('settings').querySelectorAll('.opt[data-adv]').forEach((o) => o.classList.toggle('on', adv.on));
  };
  document.body.classList.toggle('adv', adv.on); toSim('el_advanced', adv.on ? 1 : 0);
  // what the page shows while the camera is flown: the camera's keys and buttons in place of the train's; and in the cab, from where it cannot be, nothing of it
  const flyShow = () => {
    const how = flying(), on = how > 0, is = document.body.classList; is.toggle('cab', !!(run && !run.cam) && f32[(wasm.el_hud() >> 2) + 7] === 0); is.toggle('orbit', how === 2); $('padorbit').classList.toggle('lit', how === 2);
    if (on === is.contains('fly')) return; is.toggle('fly', on); $('padfly').classList.toggle('lit', on); $('padfast').classList.remove('lit');
    if (on && !is.contains('flown')) { is.add('flown'); try { localStorage.setItem('el-flown', '1'); } catch (e) {} }      // (the arrows' button is ringed until the camera has once been flown: index.html, flycue)
  };
  addEventListener('blur', () => { if (!wasm) return; if (camKeys()) for (let k = 12; k <= 18; k++) wasm.el_key(k, 0); wasm.el_key(23, 0); wasm.el_key(24, 0); });      // (a key let go in another window; 23, 24: the brake handle stops where it is)
  const sound = window.ElSound;
  // The page has one sound switch, kept and remembered by sound.js (it needs no simulator and no sound begun): Q in a run (Z
  // with the free camera, whose Q is a move) and on the title screen and in the chooser, the pad's Sound button, and the
  // speaker button on the title screen and in the chooser. Whatever changes it, every one of them shows it.
  const soundShown = () => {
    const on = !!sound && sound.isOn();
    for (const b of document.querySelectorAll('.mute, #padsound, #padsoundc')) { b.classList.toggle('lit', on); if (b.classList.contains('mute')) b.setAttribute('aria-pressed', String(on)); }
    const so = $('settings').querySelector('.aud[data-audio="sound"]'), mo = $('settings').querySelector('.aud[data-audio="music"]');
    if (so) { so.querySelector('input[type=checkbox]').checked = on; so.querySelector('input[type=range]').disabled = !on; }
    if (mo) { mo.querySelector('input[type=checkbox]').checked = menuMusic; mo.querySelector('input[type=range]').disabled = !on || !menuMusic; mo.classList.toggle('dis', !on); }      // (no music with the sound off, whatever this says)
  };
  const toggleSound = () => { if (!sound) return; sound.toggle(); soundShown(); titleTune(); };
  // A browser lets sound begin only on the user's own act: a key, a click, a finger lifted from the screen (on a touch
  // screen a finger coming down does not count, so the sound is started on its lifting too: before, a phone had none).
  // An iPhone's silent switch mutes a page's sound unless it asks to play as media does.
  if (sound) {
    for (const ev of ['keydown', 'pointerdown', 'pointerup', 'touchend', 'click']) addEventListener(ev, () => sound.start());
    try { if (navigator.audioSession) navigator.audioSession.type = 'playback'; } catch (e) {}
  }
  // Keep the screen awake while the page is open, as a playing video does (the Screen Wake Lock; asked for on the user's first
  // act, and again whenever the page comes back into view, since the browser lets it go when the page is hidden)
  let wakeLock = null;
  const keepAwake = () => {
    if (!('wakeLock' in navigator) || document.hidden || (wakeLock && !wakeLock.released)) return;
    navigator.wakeLock.request('screen').then((l) => { wakeLock = l; }).catch(() => {});
  };
  for (const ev of ['pointerup', 'keydown', 'click']) addEventListener(ev, keepAwake);
  document.addEventListener('visibilitychange', keepAwake);
  // Help's key is the question mark, by what the key types (e.key), since the mark is in another place on nearly every
  // country's keyboard; the stroke, where an American keyboard has the mark without Shift, does as well. `Help` is what the
  // legend's key and the pad's button send, and the Help key of the keyboards that have one. Not with Ctrl or the like, which
  // is the browser's; not from the number pad; not while a date or a list has the keys (a date takes the stroke).
  const helpKey = (e) => e.code === 'Help' || ((e.key === '?' || e.key === '/') && e.code !== 'NumpadDivide' && !e.ctrlKey && !e.metaKey && !e.altKey);
  addEventListener('keydown', (e) => {
    if (loadingUp()) return;
    if (dlg.open) {
      const help = dlg.open === 'helpdlg' && helpKey(e); if (help) e.preventDefault();      // (a browser's own use of the stroke, a quick search, is not wanted over the page)
      if (!e.repeat && (e.code === 'Escape' || (e.code === 'KeyO' && dlg.open === 'settings') || (e.code === 'KeyI' && dlg.open === 'about') || help)) showDlg(null);
      return;
    }
    if (e.code === 'KeyO' && !e.repeat) { showDlg('settings'); return; }
    if (e.code === 'KeyI' && !e.repeat) { openAbout(); return; }
    const typing = !!e.target && /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName);
    if (helpKey(e) && !typing) { e.preventDefault(); if (!e.repeat) openHelp(); return; }      // Help, from wherever one is: the title screen, the chooser, a run (held while it is open, as for Settings and About)
    if (title.open) {      // the title screen: Enter or Space is Start, unless a button has the focus and takes the key itself; Q the sound; nothing else
      if ((e.code === 'Enter' || e.code === 'NumpadEnter' || e.code === 'Space') && !e.repeat && !(e.target && e.target.tagName === 'BUTTON')) { e.preventDefault(); showTitle(false); }
      if (e.code === 'KeyQ' && !e.repeat) toggleSound();
      return;
    }
    if (e.code === 'Escape') { if (rmap.open) openRunMap(false); else if (menu.open) leaveMenu(); else openMenu(true); return; }
    if (menu.open) { if (e.code === 'KeyQ' && !e.repeat && !typing) toggleSound(); return; }
    if (e.code === 'KeyM') { openRunMap(!rmap.open); return; }
    if (e.code === 'KeyT' && !e.repeat) { card.open = !card.open; return; }
    if (e.code === 'KeyP' && !e.repeat && !e.ctrlKey && !e.metaKey && !e.altKey) { shoot(); return; }
    if (e.code === 'KeyN' && !e.repeat) { setHide(hideSrc ^ 0x8000); return; }      // the reconstructions, as in Settings
    if (e.code === (camKeys() ? 'KeyZ' : 'KeyQ') && sound && !e.repeat) { toggleSound(); return; }      // (Q takes a camera down)
    if (e.code === 'KeyR' && run && run.sched && !flying()) {       // a scheduled run starts again from its own time
      wasm.el_configure(...run.cfg); if (resetLook) resetLook(); run.sched.stops.forEach((st, k) => { st.at = k ? null : -1; }); return;
    }
    if (e.code === 'KeyR' && run && run.free && !e.repeat && !flying()) run.free = freeCard(run.cfg);      // (and the simulator starts the free run again)
    const k = keymap()[e.code]; if (k) { if (!e.repeat) wasm.el_key(k, 1); e.preventDefault(); }
    if (/^(KeyB|KeyR|KeyC|Home)$/.test(e.code) && !e.repeat) { flyShow(); if (flying() && resetLook) resetLook(); }      // (the flying camera begins with the view there is, and the free look is turned from there)
  });
  addEventListener('keyup', (e) => { const k = keymap()[e.code]; if (k && wasm && !loadingUp()) wasm.el_key(k, 0); });
  // A screenshot: P, or the pad's camera button (the owner, 31 December 2026: "use camera for screenshot, which is standard ... hide the entire UI completely (not name placards if they are on though, leave
  // them)"). The page's readouts and buttons lie over the picture and are in none of it; what the program draws into it for the driver, the gauge HUD and the stop areas, it leaves out for the one frame it
  // draws here (el_picture). Read back at once, while the drawing buffer still holds it, and within the click, as a phone's share sheet requires. On a computer it goes where downloads go; on a touch device
  // to the share sheet, from which it can be saved among the photographs.
  const shoot = () => {
    if (!run || !wasm || !wasm.el_picture || menu.open || dlg.open || loadingUp()) return;
    wasm.el_picture(canvas.width, canvas.height);
    const raw = atob(canvas.toDataURL('image/png').split(',')[1]), bytes = new Uint8Array(raw.length); for (let i = 0; i < raw.length; i++) bytes[i] = raw.charCodeAt(i);
    views(); const min = Math.floor(f32[(wasm.el_hud() >> 2) + 13] / 60) % 1440, two = (n) => String(n).padStart(2, '0');
    const name = 'Electroliner ' + run.date.toISOString().slice(0, 10) + ' ' + two(Math.floor(min / 60)) + two(min % 60) + '.png', file = new File([bytes], name, { type: 'image/png' });
    const save = () => { const a = document.createElement('a'); a.href = URL.createObjectURL(file); a.download = name; document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 60000); };
    const blink = $('blink'); blink.classList.remove('on'); void blink.offsetWidth; blink.classList.add('on');
    if (touchy && navigator.canShare && navigator.canShare({ files: [file] })) navigator.share({ files: [file] }).catch((x) => { if (x.name !== 'AbortError') save(); }); else save();
  };
  $('padshot').addEventListener('click', shoot);
  // Full screen: F, the help's F or the pad's button. Not offered where the browser has none (Safari on an iPhone: there the
  // page added to the Home Screen opens without the browser's bars). Asked for on a click, as a browser requires.
  const fsEl = document.documentElement;
  const fsCan = !!(fsEl.requestFullscreen || fsEl.webkitRequestFullscreen) && !!(document.fullscreenEnabled || document.webkitFullscreenEnabled);
  const toggleFull = () => {
    try {
      if (document.fullscreenElement || document.webkitFullscreenElement) (document.exitFullscreen || document.webkitExitFullscreen).call(document);
      else { const r = (fsEl.requestFullscreen || fsEl.webkitRequestFullscreen).call(fsEl, { navigationUI: 'hide' }); if (r && r.catch) r.catch(() => {}); }
    } catch (x) {}
  };
  if (!fsCan) document.body.classList.add('nofs');
  try { if (localStorage.getItem('el-flown')) document.body.classList.add('flown'); } catch (e) {}
  addEventListener('keydown', (e) => { if (e.code === 'KeyF' && !e.repeat && fsCan && !dlg.open && !(e.target && /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName))) toggleFull(); });
  $('helpfull').addEventListener('click', toggleFull); $('helpfullc').addEventListener('click', toggleFull); $('padfull').addEventListener('click', toggleFull); $('fullbtn').addEventListener('click', toggleFull);
  // The keys in the help are buttons too: each sends its key, a held one (power, brake, horn) for as long as it is held
  const sendKey = (code, type) => dispatchEvent(new KeyboardEvent(type, { code, bubbles: true, cancelable: true }));
  document.querySelectorAll('#help kbd[data-key]').forEach((b) => {
    const code = b.dataset.key, hold = 'hold' in b.dataset;
    b.addEventListener('pointerdown', (e) => { if (e.button > 0) return; e.preventDefault(); try { b.setPointerCapture(e.pointerId); } catch (x) {} b.classList.add('on'); sendKey(code, 'keydown'); if (!hold) sendKey(code, 'keyup'); });
    const up = () => { if (!b.classList.contains('on')) return; b.classList.remove('on'); if (hold) sendKey(code, 'keyup'); };
    b.addEventListener('pointerup', up); b.addEventListener('pointercancel', up); b.addEventListener('lostpointercapture', up);
  });
  // The letters printed on the reader's own keyboard. A key does what it does by its place (e.code), whatever is printed on it: where an American keyboard has W A S D, a French
  // one has Z Q S D. So the legend, Help and the map's line show what is printed there: as the browser says (Chrome and Edge); else as its language makes likely, put right
  // by the first key pressed that gives another letter.
  const BOARDS = [{}, { KeyQ: 'A', KeyA: 'Q', KeyW: 'Z', KeyZ: 'W', KeyM: ',' }, { KeyY: 'Z', KeyZ: 'Y' }];      // what is otherwise than on an American one: nothing, a French or Belgian one, a German, Czech or Hungarian one
  let board = BOARDS[/^(fr(-(fr|be|mc))?|nl-be)$/i.test(navigator.language) ? 1 : /^(de|cs|hu|sk|hr|sl|fr-ch|fr-lu)\b/i.test(navigator.language) ? 2 : 0];
  const capOf = (letter) => board['Key' + letter] || letter;
  const inCaps = (text) => text.replace(/(^|[^A-Za-z\u00c0-\u024f0-9])([A-Z])(?![A-Za-z\u00c0-\u024f0-9])/g, (all, before, letter) => (before ? before + capOf(letter) : all));      // the letters that stand alone in a text (one that begins it is a word: "V" in Czech, "I" in Danish)
  const capsShown = () => {
    for (const b of document.querySelectorAll('#help kbd')) { const k = /^Key([A-Z])$/.exec(b.dataset.key || b.dataset.cap); if (k) b.textContent = capOf(k[1]); }
    $('helpdlg').querySelector('.ctl').textContent = ''; if (dlg.open === 'helpdlg') openHelp();      // (Help is made from the legend when it is opened)
  };
  capsShown();
  if (navigator.keyboard && navigator.keyboard.getLayoutMap) navigator.keyboard.getLayoutMap().then((m) => {
    if (!m.size) return;
    board = {}; for (const a of 'ABCDEFGHIJKLMNOPQRSTUVWXYZ') { const c = (m.get('Key' + a) || a).toUpperCase(); if (/^[!-~]$/.test(c) && c !== a) board['Key' + a] = c; }
    capsShown();
  }).catch(() => {});
  addEventListener('keydown', (e) => {
    const k = /^Key([A-Z])$/.exec(e.code), c = String(e.key).toUpperCase();
    if (!k || !/^[A-Z,.;']$/.test(c) || c === capOf(k[1]) || e.shiftKey || e.ctrlKey || e.altKey || e.metaKey || e.getModifierState('CapsLock')) return;
    board = BOARDS.find((x) => (x[e.code] || k[1]) === c) || { ...board, [e.code]: c }; capsShown();
  });
  // ---- phones and tablets ----
  // A control pad of icons stands in for the keys (each button sends its key, so everything else is as on a keyboard), a
  // finger on the picture turns the view, and a phone held upright has the whole page turned on its side: the picture is
  // always wider than it is tall, and the user turns the phone.
  const stage = $('stage');
  const layout = () => {
    turned = touchy && innerHeight > innerWidth * 1.05 && !title.open;      // (the title screen stands as the phone is held; the chooser, the loading of a run and the run are turned)
    stage.style.cssText = turned ? `inset:auto;left:0;top:0;width:${innerHeight}px;height:${innerWidth}px;transform-origin:0 0;transform:translateX(${innerWidth}px) rotate(90deg)` : '';
    if (loadEl) loadEl.style.cssText = stage.style.cssText;      // (the loading screen lies over the stage, not in it)
    // The menu is always laid out side by side (trains, timetable, map), never stacked for a narrow screen, and scaled down
    // to the screen's long side: on a tablet drawn at least 1040 px wide and 560 high, as on a desktop; on a phone, which has
    // a layout of its own (larger type, narrower columns: index.html, body.phone), at least 780 by 420, so that it is scaled
    // down little (drawn as a tablet's, its type came out at two thirds of its size and its fields ran under the Start button).
    const W = turned ? innerHeight : innerWidth, H = turned ? innerWidth : innerHeight;
    const phone = touchy && Math.min(W, H) < 600;                                 // (a phone: no timetable card over the picture)
    mscale = touchy ? Math.min(1, W / (phone ? 780 : 1040), H / (phone ? 420 : 560)) : 1;
    document.body.classList.toggle('phone', phone);
    // The pad's left-hand buttons (index.html, #pad .l) are as large as the width lets them be, from 44 to 56 px: four columns of
    // them must end short of the timetable card when it is out (it stands 532 px from the right edge on a phone) and of the readout.
    const ps = Math.round(Math.max(44, Math.min(56, (W - 578) / 4))); $('pad').style.setProperty('--ps', ps + 'px');
    document.body.style.setProperty('--sh', H + 'px'); if (typeof gaugeSet === 'function') gaugeSet();      // (a phone's gauge HUD is larger: known once the layout says it is a phone)
         // (the picture's height as it is laid out: index.html, the notice bar beside the gauge HUD)
    const padL = 14 + 4 * (ps + 8) - 8, padR = W - (document.body.classList.contains('adv') ? 314 : 244);
    const room = Math.max(120, padR - padL - 6); document.body.classList.toggle('tight', phone && room < 195);      // (195 px: the readout on a phone, 198 at .984: index.html, #hud)
    $('hud').style.setProperty('--hx', Math.round((padL + padR) / 2) + 'px'); $('hud').style.setProperty('--hw', room + 'px');      // (the readout on a phone: midway between the left block and the square of four on the right, whose left edge is 244 px from the screen's)
    $('menu').style.cssText = mscale < 1 ? `inset:auto;left:0;top:0;width:${W / mscale}px;height:${H / mscale}px;transform-origin:0 0;transform:scale(${mscale})` : '';
    if (menu.open) refresh();                       // the maps are drawn to the menu's new size
  };
  if (touchy) {
    document.body.classList.add('touch'); gaugeSet(); speedSet(); $('menu').appendChild($('morecue')); $('mapwrap').appendChild($('start')); $('sched').size = 1;      /* (one row high, like the other fields: a tap opens the full list in the page's own picker) */ layout();      // (the Start button under the map: index.html, #mapwrap #start)
    addEventListener('resize', layout); addEventListener('orientationchange', () => setTimeout(layout, 250));
    const send = (code, type) => dispatchEvent(new KeyboardEvent(type, { code, bubbles: true, cancelable: true }));
    document.querySelectorAll('#pad [data-key]').forEach((b) => {
      const code = b.dataset.key, hold = 'hold' in b.dataset;
      if ('toggle' in b.dataset) {              // on until pressed again (the free camera's speed)
        b.addEventListener('pointerdown', (e) => { e.preventDefault(); b.classList.toggle('lit'); send(code, b.classList.contains('lit') ? 'keydown' : 'keyup'); });
        b.addEventListener('contextmenu', (e) => e.preventDefault());
        return;
      }
      b.addEventListener('pointerdown', (e) => { e.preventDefault(); try { b.setPointerCapture(e.pointerId); } catch (x) {} b.classList.add('on'); send(code, 'keydown'); if (!hold) send(code, 'keyup'); });
      const up = () => { if (!b.classList.contains('on')) return; b.classList.remove('on'); if (hold) send(code, 'keyup'); };
      b.addEventListener('pointerup', up); b.addEventListener('pointercancel', up); b.addEventListener('lostpointercapture', up);
      b.addEventListener('contextmenu', (e) => e.preventDefault());
    });
    const soundLit = () => { for (const id of ['padsound', 'padsoundc']) $(id).classList.toggle('lit', !!sound && sound.isOn()); }; soundLit();
    for (const id of ['padsound', 'padsoundc']) $(id).addEventListener('pointerup', () => setTimeout(soundLit, 0));
    // The lists, the date and the time are chosen from a panel of the page's own (#pick), which is turned with the page: the
    // browser's own pickers for a select or a date open upright whichever way the page is turned.
    const pick = $('pick'), pcols = pick.querySelector('.cols'); let pickDone = null;
    const closePick = () => { pick.classList.remove('on'); pickDone = null; };
    const openPick = (title, cols, done) => {
      pick.querySelector('.ttl').textContent = title; pcols.innerHTML = '';
      const state = cols.map((c) => c.value), single = cols.length === 1;
      cols.forEach((c, ci) => {
        const col = document.createElement('div'); col.className = 'col';
        for (const it of c.items) {
          const d = document.createElement('div'); d.className = 'it' + (String(it.value) === String(c.value) ? ' on' : ''); d.textContent = it.label;
          d.onclick = () => {
            state[ci] = it.value;
            if (single) { closePick(); done(state); return; }
            col.querySelectorAll('.it.on').forEach((x) => x.classList.remove('on')); d.classList.add('on');
          };
          col.appendChild(d);
        }
        pcols.appendChild(col);
      });
      pick.querySelector('.ok').style.display = single ? 'none' : '';
      pickDone = () => done(state);
      pick.classList.add('on');
      pcols.querySelectorAll('.col').forEach((col) => { const on = col.querySelector('.it.on'); if (on) col.scrollTop = on.offsetTop - col.offsetTop - col.clientHeight / 2 + on.clientHeight / 2; });
    };
    pick.querySelector('.cancel').onclick = closePick;
    pick.querySelector('.ok').onclick = () => { const f = pickDone; closePick(); if (f) f(); };
    pick.addEventListener('click', (e) => { if (e.target === pick) closePick(); });
    const fire = (el) => el.dispatchEvent(new Event('change'));
    for (const id of ['line', 'sched', 'from', 'to', 'lang']) {      // (the Route list too: it was left out, and with the lists' own touches switched off in the page's style a tap on it did nothing)
      const sel = $(id); sel.tabIndex = -1;
      sel.parentElement.addEventListener('click', () => {
        if (sel.disabled || (id === 'lang' && !settled())) return;
        const items = [...sel.options].filter((o) => !o.disabled).map((o) => ({ label: o.textContent, value: o.value }));
        openPick(sel.parentElement.querySelector('label').textContent, [{ items, value: sel.value }], ([v]) => { sel.value = v; fire(sel); });
      });
    }
    const two = (n) => String(n).padStart(2, '0');
    $('date').tabIndex = $('time').tabIndex = -1;
    $('date').parentElement.addEventListener('click', () => {
      const el = $('date'); if (el.disabled) return;
      const [y, m, d] = (el.value || '1950-06-06').split('-').map(Number);
      const cols = {
        month: { items: Array.from({ length: 12 }, (x, i) => ({ label: Words.month(i + 1), value: i + 1 })), value: m },
        day: { items: Array.from({ length: 31 }, (x, i) => ({ label: String(i + 1), value: i + 1 })), value: d },
        year: { items: Array.from({ length: 23 }, (x, i) => ({ label: String(1941 + i), value: 1941 + i })), value: y } }, order = Words.dateOrder();      // (as the language writes a date)
      openPick(T('menu.date'), order.map((k) => cols[k]), (picked) => {
        let [mm, dd, yy] = ['month', 'day', 'year'].map((k) => picked[order.indexOf(k)]);
        dd = Math.min(+dd, new Date(Date.UTC(+yy, +mm, 0)).getUTCDate());                       // (the 31st of a short month: its last day)
        let v = `${yy}-${two(mm)}-${two(dd)}`; if (v < el.min) v = el.min; if (v > el.max) v = el.max;
        el.value = v; fire(el);
      });
    });
    $('time').parentElement.addEventListener('click', () => {
      const el = $('time'); if (el.disabled) return;
      const [hh, mi] = (el.value || '09:00').split(':').map(Number);
      const mins = Array.from({ length: 12 }, (x, i) => i * 5); if (mi % 5) { mins.push(mi); mins.sort((a, b) => a - b); }
      openPick(T('menu.time'), [
        { items: Array.from({ length: 24 }, (x, i) => ({ label: Words.hour(i), value: i })), value: hh },
        { items: mins.map((n) => ({ label: ':' + two(n), value: n })), value: mi }], ([h2, m2]) => { el.value = two(h2) + ':' + two(m2); fire(el); });
    });
    // going full screen and asking for a level picture, where the browser allows either (it may not: the turn above covers that)
    $('start').addEventListener('click', () => {
      const el = document.documentElement, fs = el.requestFullscreen || el.webkitRequestFullscreen;
      try { const pr = fs && fs.call(el); if (pr && pr.then) pr.then(() => screen.orientation && screen.orientation.lock && screen.orientation.lock('landscape').catch(() => {})).catch(() => {}); } catch (x) {}
    });
  }
  // free look: drag with the right button to turn the view; changing camera (C) or a right double-click looks ahead again
  const look = { yaw: 0, pitch: 0, drag: null };
  resetLook = () => { look.yaw = look.pitch = 0; };      // a new run starts looking ahead (the simulator resets its own camera in el_configure)
  canvas.addEventListener('contextmenu', (e) => e.preventDefault());
  const holds = new Map();      // what of the Electroliner's cab each button or finger that is down has hold of (below): it does not turn the view as well
  canvas.addEventListener('pointerdown', (e) => { if (e.button === 2 || e.pointerType === 'touch') { look.drag = [e.clientX, e.clientY]; canvas.setPointerCapture(e.pointerId); } });
  canvas.addEventListener('pointermove', (e) => {
    if (!look.drag || holds.has(e.pointerId)) return;
    let mx = e.clientX - look.drag[0], my = e.clientY - look.drag[1]; if (turned) [mx, my] = [my, -mx];       // (the page turned on its side: so is the finger's path)
    look.yaw += mx * 0.0035; look.pitch = Math.max(-1.45, Math.min(1.45, look.pitch - my * 0.0035));
    look.drag = [e.clientX, e.clientY];
    wasm.el_look(look.yaw, look.pitch);
  });
  canvas.addEventListener('pointerup', (e) => { if (e.button === 2 || (e.pointerType === 'touch' && !holds.has(e.pointerId))) look.drag = null; });
  canvas.addEventListener('pointercancel', (e) => { if (!holds.has(e.pointerId)) look.drag = null; });
  canvas.addEventListener('dblclick', () => { if (touchy && performance.now() - tap.hit > 900) { look.yaw = look.pitch = 0; if (flying()) wasm.el_key(20, 1); wasm.el_look(0, 0); } });       // two taps: look ahead again (the flying camera: at the train); not two taps on the cab light's switch, on and off again
  // (0.3.23: the Electroliner's cab has three more controls that work, by a click or a tap on the thing itself and by nothing
  // else: the switch lettered GAGE LT. (the gauges' lamps, lit when a run begins), the toggle of the box lettered FAN, and the
  // push button lettered SIGNAL, whose buzzer sounds for as long as it is held. el_tap, el_over and el_press say which.)
  // The cab light (out when a run begins; src/sim.cpp, "The cab light") has three handles, all one switch: the key L, the pad's
  // lamp button, and in the Electroliner's cab the switch itself, lettered CAB LT. on the black board over the motorman's
  // window: a click or a tap on it turns it. Where the switch is in the picture is the simulator's to say (el_tap; el_over
  // for the mouse's pointer, a hand over the switch). A click is the mouse's left button (the right one turns the view); a
  // tap is a finger put down and taken up within 12 px and 0.7 s, so a finger that turns the view is never one, and a tap
  // that is none of the switch's does nothing. A finger's tap may be 20 px off the switch and its plate, a click 3.
  const viewPx = (e) => {
    const r = canvas.getBoundingClientRect(), [px, py] = toStage(e.clientX, e.clientY), [lx, ly] = turned ? [r.top, innerWidth - r.right] : [r.left, r.top], k = canvas.width / Math.max(1, canvas.clientWidth);
    return [(px - lx) * k, (py - ly) * k, k];
  };
  const inCab = () => !!run && !run.cam && !!wasm && !loadingUp() && !menu.open && !dlg.open;
  // (0.3.37: and its two handles, the controller's arm and the brake valve's: with the advanced controls the mouse or a finger
  // takes hold of either and swings it, as fast as it likes, a finger to each if there are two. el_press says 5 or 6 then,
  // el_drag moves it with the pointer, el_release lets it go.)
  const HANDLE = 5, tap = { id: -1, x: 0, y: 0, t: 0, hit: 0 };
  canvas.addEventListener('pointerdown', (e) => {
    if (e.button !== 0) return;
    tap.id = e.pointerId; tap.x = e.clientX; tap.y = e.clientY; tap.t = performance.now();
    // (the push button lettered SIGNAL is not turned but held: its buzzer sounds from the press until the button or finger is lifted)
    if (inCab() && wasm.el_press) {
      const [x, y, k] = viewPx(e), what = wasm.el_press(x, y, (e.pointerType === 'mouse' ? 3 : 20) * k);
      if (what) { holds.set(e.pointerId, what); tap.hit = performance.now(); }
      if (what >= HANDLE) { canvas.setPointerCapture(e.pointerId); look.drag = null; if (e.pointerType === 'mouse') canvas.style.cursor = 'grabbing'; }
    }
  });
  canvas.addEventListener('pointermove', (e) => { const what = holds.get(e.pointerId); if (what >= HANDLE && wasm) { const [x, y] = viewPx(e); wasm.el_drag(what, x, y); } });
  const letGo = (e) => { const what = holds.get(e.pointerId); if (!what) return; holds.delete(e.pointerId); if (wasm && wasm.el_release) wasm.el_release(what); if (what >= HANDLE) { tap.hit = performance.now(); canvas.style.cursor = ''; } };
  canvas.addEventListener('pointerup', letGo); canvas.addEventListener('pointercancel', letGo);
  canvas.addEventListener('pointerup', (e) => {
    if (e.pointerId !== tap.id) return;
    tap.id = -1;
    if (!inCab() || !wasm.el_tap || Math.hypot(e.clientX - tap.x, e.clientY - tap.y) > 12 || performance.now() - tap.t > 700) return;
    const [x, y, k] = viewPx(e);
    if (wasm.el_tap(x, y, (e.pointerType === 'mouse' ? 3 : 20) * k)) tap.hit = performance.now();
  });
  canvas.addEventListener('pointermove', (e) => {
    if (e.pointerType !== 'mouse' || look.drag || holds.size) return;
    const [x, y, k] = viewPx(e), what = inCab() && wasm.el_over ? wasm.el_over(x, y, 3 * k) : 0; canvas.style.cursor = what >= HANDLE ? 'grab' : what ? 'pointer' : '';
  });
  let cabLit = null;      // the pad's lamp button is lit while the light is (whatever turned it)
  const lightShown = () => { const on = inCab() && !!wasm.el_cab_light && wasm.el_cab_light() > 0; if (on !== cabLit) { cabLit = on; $('padlight').classList.toggle('lit', on); } };
  addEventListener('keydown', (e) => { if ((e.code === 'KeyC' && !camKeys()) || e.code === 'KeyV') { look.yaw = look.pitch = 0; if (e.code === 'KeyV' && wasm && !loadingUp()) wasm.el_look(0, 0); } });

  // The stop areas (Settings): the program is told which stops to mark whenever that changes: those of the run's
  // timetable, or for a run without one every stop from where it starts to where it is bound.
  let saKey = null;
  afterRestart = () => { saKey = null; };      // (what Settings holds is put to each simulator as it is started: settingsToSim)
  // The run's stops go to the simulator whether or not their areas are shown: its next stop (both HUDs) is the next of them
  const stopAreas = () => {
    let list = [];
    if (run && run.cfg) {
      if (run.sched) list = run.sched.stops.map((st) => st.i).filter((i) => i >= 0);
      else { const a = Math.min(run.cfg[0], run.cfg[1]), b = Math.max(run.cfg[0], run.cfg[1]); for (let i = a; i <= b; i++) list.push(i); }
    }
    const key = (view.stops ? '1:' : '0:') + list.join(',');
    if (key === saKey || !wasm.el_stop_areas) return;
    saKey = key; wasm.el_stop_areas(view.stops ? 1 : 0); for (const i of list) wasm.el_stop_area(i);
  };
  // The High-vis HUD: the next stop, the next signal (drawn showing its aspect) and the next speed restriction (its
  // board), each with how far off it is in large figures; feet within 1000 ft, miles beyond.
  const hvEl = { lens: null, halo: null, mins: -1, key: '', tick: 0 };
  const hvPanel = (h, over) => {
    const free = !!run && !menu.open && !dlg.open, on = free && upNow('hv'), hv = $('hv');
    hv.classList.toggle('hidden', !on); $('hvtab').classList.toggle('hidden', on || !free || !view.hv);
    // (where the panels stand is measured off the page, which makes the browser lay it out: when one of them comes or goes or the window changes, and five times a second besides, not every frame)
    const key = on + $('sheet').className + innerWidth + 'x' + innerHeight, due = key !== hvEl.key || ++hvEl.tick % 12 === 0; if (key !== hvEl.key) { hvEl.key = key; hvEl.tick = 0; }
    if (due) placeCard(on ? hv : null);
    if (!on) return;
    if (!hvEl.lens) { hvEl.lens = hv.querySelectorAll('.lens'); hvEl.halo = hv.querySelectorAll('.halo'); }
    const dist = (m) => (m < 304.8 ? [String(Math.max(0, Math.round(m / 0.3048 / 10) * 10)), T('unit.ft')] : [num(m / 1609.344, 2), T('unit.mi')]);
    {   // the time, and the day under it
      const [t, half] = Words.timeParts(h[13]), mins = Math.floor(h[13] / 60);
      $('hvtmd').textContent = t; $('hvtmu').textContent = half;
      $('hvtmt').textContent = run && run.date ? longDate(run.date) : '';
      if (mins !== hvEl.mins) {
        hvEl.mins = mins;
        const hand = (a, r) => (20 + r * Math.sin(a)).toFixed(2) + ' ' + (20 - r * Math.cos(a)).toFixed(2);
        const m = mins % 60, hr = (mins / 60) % 12;
        $('hvhands').setAttribute('d', 'M20 20L' + hand(hr / 12 * 2 * Math.PI, 9) + 'M20 20L' + hand(m / 60 * 2 * Math.PI, 13.5));
      }
    }
    const ns = h[25] | 0, stOk = h[8] >= 0 && ns > 0 && !!STATIONS[ns - 1];
    $('hvst').classList.toggle('hidden', !stOk);
    if (stOk) { const [n, u] = dist(h[8]); $('hvstn').textContent = STATIONS[ns - 1]; $('hvstd').textContent = n; $('hvstu').textContent = u; }
    const a = h[16] | 0, sgOk = h[16] >= 0;
    $('hvsg').classList.toggle('hidden', !sgOk);
    if (sgOk) {
      const [n, u] = dist(h[17]), col = ['#3ddc6a', '#f2c230', '#ff3b24'];
      $('hvsgd').textContent = n; $('hvsgu').textContent = u;
      const t = $('hvsgt'); t.textContent = T(['hv.clear', 'hv.caution', 'hv.stop'][a]); t.style.color = col[a];
      hvEl.lens.forEach((c, k) => { c.style.fill = k === a ? col[k] : ''; });
      hvEl.halo.forEach((c, k) => { c.style.opacity = k === a ? '.38' : ''; });
    }
    const nxt = h[19] > 0, cur = h[18] > 0, lmOk = nxt || cur;      // the next restriction; else the one in force, if any
    $('hvlm').classList.toggle('hidden', !lmOk);
    if (lmOk) {
      $('hvlmf').textContent = Math.round((nxt ? h[19] : h[18]) / 0.44704);
      if (nxt) { const [n, u] = dist(h[20]); $('hvlmd').textContent = n; $('hvlmu').textContent = u; $('hvlmt').textContent = T('hv.limit_ahead', { n: Math.round(h[19] / 0.44704) }); }
      else { $('hvlmd').textContent = Math.round(h[18] / 0.44704); $('hvlmu').textContent = T('unit.mph'); $('hvlmt').textContent = T('hv.limit_now'); }
      $('hvlmt').style.color = over ? '#ff5a3c' : '';
    }
    // on a phone or tablet the panel is scaled to stand clear above the pad's buttons: on a tablet (upper left) above the
    // buttons on the left; on a phone (upper right) above those on the right, the bell the highest of them since the horn
    // and bell moved over (0.2.40). From 1 on a tablet and .75 on a phone (a quarter larger since 0.2.58: at its fullest it
    // reaches down to those buttons) down to .4 at the least.
    if (!due) return;
    if (document.body.classList.contains('touch')) {
      const phone = document.body.classList.contains('phone'), stageH = $('stage').clientHeight || innerHeight, stageW = $('stage').clientWidth || innerWidth;
      const tops = [...document.querySelectorAll('#pad button')].filter((b) => b.offsetParent !== null && (stageLeft(b) > stageW / 2) === phone).map(stageTop);
      const below = tops.length ? Math.min(...tops) : stageH - 192 - 44;
      const s = Math.max(0.4, Math.min(phone ? 0.75 : 1.0, (below - 6) / Math.max(1, hv.offsetHeight)));
      hv.style.transform = 'scale(' + s.toFixed(3) + ')';
    } else hv.style.transform = '';
  };
  // The timetable card (or its tab) stands at the upper right and stops short of the help box at the foot of the screen,
  // its list scrolling within it if it is longer. On a phone there is little room above the pad's power and brake
  // buttons, and the High-vis HUD stands over them: the card stands at the top beside them instead, right of the pad's
  // buttons on the left, down to the speed box.
  const scaleOf = (el) => { const m = getComputedStyle(el).transform; return m && m !== 'none' ? Math.hypot(...new DOMMatrixReadOnly(m).toFloat64Array().slice(0, 2)) : 1; };
  const stageLeft = (el) => { const r = el.getBoundingClientRect(); return Math.min(toStage(r.left, r.top)[0], toStage(r.right, r.bottom)[0]); };
  const stageTop = (el) => { const r = el.getBoundingClientRect(); return Math.min(toStage(r.left, r.top)[1], toStage(r.right, r.bottom)[1]); };
  const placeCard = (hv) => {
    const sheet = $('sheet'), list = $('sheetbody'), help = $($('help').classList.contains('hidden') ? 'helptab' : 'help'), stage = $('stage');
    const touch = document.body.classList.contains('touch'), edge = touch ? 8 : 16, top = touch ? 8 : 14;      // (as the page's style sets them)
    const stageH = stage.clientHeight || innerHeight, stageW = stage.clientWidth || innerWidth;
    const helpOn = getComputedStyle(help).display !== 'none';
    let right = edge, limit = helpOn ? stageH - 16 - help.offsetHeight - 14 : stageH - (touch ? 250 : 16);      // the help box stands 16 px off the foot
    const hand = touch ? [...document.querySelectorAll('#pad .go, #pad .emg, #pad [data-key="KeyH"], #padbell, #padends, #pad .cm[data-key="KeyA"]')].filter((b) => b.offsetParent !== null) : [];
    const phoneHv = hv && document.body.classList.contains('phone');
    if (hand.length && (limit - top < 120 || phoneHv)) {
      const hud = $('hud');
      const leftmost = Math.min(...hand.map(stageLeft));
      right = Math.max(edge, stageW - leftmost + 8, phoneHv ? edge + hv.offsetWidth * scaleOf(hv) + 8 : 0);
      limit = stageH - 8 - hud.offsetHeight * scaleOf(hud) - 8;
    }
    sheet.style.right = right !== edge ? right + 'px' : '';
    if (sheet.classList.contains('hidden')) return;
    const cs = getComputedStyle(sheet), pad = parseFloat(cs.paddingTop) + parseFloat(cs.paddingBottom);
    list.style.maxHeight = Math.max(60, Math.floor((limit - top) / scaleOf(sheet) - pad)) + 'px';
  };
  // A free run has no timetable, but its card too: the run's stations in the order it reaches them, how far ahead each
  // lies, and where it stopped (a phone's menu starts with a free run, and the pad's card button showed nothing)
  function freeCard(cfg) {
    const a = cfg[0], b = cfg[1], d = b >= a ? 1 : -1, stops = [];
    for (let i = a; d > 0 ? i <= b : i >= b; i += d) if (STATIONS[i] && ST[i]) stops.push({ i, name: STATIONS[i], s: ST[i].s, stopped: false });
    return { dir: d, stops, tick: 0, html: '', cta: !!menu.kind && !!menu.kind.cta, what: menu.kind ? menu.kind.name : '' };
  }
  // A dispatcher's order (into the passing track and wait: a better train is to go by), as a notice of its own at the top of
  // the view, made as the update notice is. It was first tried as a row of the High-vis HUD; the
  // owner (24 December 2026): "you can't pack the high vis HUD with text. Put a text field (as update notice?)". It stands
  // while the order does, flashes a few times when it comes and at each change, takes no clicks, and "proceed" goes after
  // twenty seconds.
  const ordEl = { st: 0, t: 0, txt: '', head: '' };
  // The wrong way (0.3.24, and by the track from 0.3.25; the owner, 29 December 2026: "when the person is going the wrong way on the
  // track a message should appear like the orders", "even just facing the wrong way ... until they are facing the right way"): after
  // a change of ends out on the line the train stands on the same track and faces against the way that track is run (the
  // simulator says so: its HUD_WRONG). The notice is up, at a stand as well as moving, until the ends are changed again.
  const wrongWay = (h) => !!run && !run.cam && h[26] > 0;
  const orderNotice = (h) => {
    const wrong = wrongWay(h);
    const st = run && !run.cam && !menu.open && !dlg.open && !(h[24] > 0) ? (h[21] | 0) || (wrong ? 100 : 0) : 0, o = $('order');
    if (st !== ordEl.st) { ordEl.st = st; ordEl.t = performance.now(); o.classList.remove('new'); if (st) { void o.offsetWidth; o.classList.add('new'); } }
    const show = st === 1 || st === 2 || (st === 3 && performance.now() - ordEl.t < 20000) || st >= 4;
    o.classList.toggle('on', show);
    if (!show) return;
    const head = T(st === 100 ? 'order.wrong_heading' : 'order.heading'); if (head !== ordEl.head) { ordEl.head = head; o.querySelector('b').textContent = head; }
    const d = h[22];
    const txt = st === 100 ? T('order.wrong_way') : T(st === 1 ? (d > 1 ? 'order.siding' : 'order.siding_here')
      : st === 2 ? 'order.wait' : st === 3 ? 'order.proceed'
      // (after 0.2.82) a freight on its yard's tracks (src/sim.cpp, player_move_notice): out of the yard, and into it at the end of the run
      : st === 4 ? (d > 1 ? 'order.leave_yard' : 'order.leave_yard_now')
      : st === 5 ? (h[23] > 0 ? 'order.hold_train' : 'order.hold')
      : st === 6 ? 'order.yard_switch'
      : st === 7 ? (d > 1 ? 'order.crossover' : 'order.crossover_stop')
      : st === 8 ? (d > 1 ? 'order.back' : 'order.back_stop')
      : (d > 45 ? 'order.yard_track' : 'order.yard_track_stop'), { train: T('order.train', { n: h[23] | 0 }), distance: farOff(d) });
    if (txt !== ordEl.txt) { ordEl.txt = txt; o.querySelector('.msg').textContent = txt; }
  };
  const hud = () => {
    views(); const h = f32.subarray(wasm.el_hud() >> 2, (wasm.el_hud() >> 2) + 42);       // HUD_COUNT (src/sim.h)
    if ((h[39] > 0) !== document.body.classList.contains('gauges')) document.body.classList.toggle('gauges', h[39] > 0);      // (the gauge HUD is in the picture: the notice bar keeps clear of it, index.html)
    $('gaugetab').classList.toggle('hidden', !(h[39] < 0) || menu.open || !!dlg.open);      // (it would be, but has been closed)
    orderNotice(h);
    if (run && run.cam) {
      rmap.s = h[1]; rmap.from = rmap.to = run.cam.i;
      if (rmap.open && !rmapG.held() && ++rmap.tick % 20 === 0) drawRunMap();
      return;
    }
    flyShow();
    const mph = Math.abs(h[0]) / 0.44704, lim = h[18] / 0.44704;
    $('mph').textContent = Math.round(mph);
    const over = lim > 0 && mph > lim + 1;
    $('mph').style.color = over ? '#ff5a3c' : '';
    const lever = h[4];
    const bar = $('leverbar');
    if (h[27] > 0) {
      // (the advanced controls: two bars, each with its name before it and no other words, always the same so that nothing beside
      // them moves. The upper one is the controller's: the point it is on of how many, green on a point that may be run on and
      // amber on one with resistance in. The lower one is the brake cylinder's. 28 the point, 29 the points, 33 a running point,
      // 35 the breaker open, 38 the cylinder: src/sim.h, HUD_CTL_ and HUD_BRAKE_)
      const trip = h[35] > 0, sign = $('trip'); if (sign.classList.contains('on') !== trip) { sign.classList.toggle('on', trip); bar.classList.toggle('trip', trip); $('leverlab').classList.toggle('trip', trip); }      // (the breaker's sign over the bars)
      // (the motors' current, as the cab's ammeter has it, 34, to the nearest ten; its colour by how far it has gone from the most
      // that points well taken give, 0, to what opens the breaker, 1: 40. So yellow comes with taking them faster than that)
      { const a = $('amps'), txt = '' + 10 * Math.round(h[34] / 10), cls = trip ? 'trip' : h[40] >= 0.55 ? 'hot' : h[40] >= 0.1 ? 'warm' : ''; if (a.textContent !== txt) a.textContent = txt; if (a.className !== cls) a.className = cls; }
      // (the breaker open: the bar is red, and as long as the controller's handle still stands from off, 30 of 31: it closes at off)
      bar.style.left = '0'; bar.style.width = (trip ? Math.max(6, h[31] > 0 ? 100 * h[30] / h[31] : 100) : h[29] > 0 ? 100 * h[28] / h[29] : 0) + '%'; bar.style.background = trip ? '#ff5a3c' : h[33] > 0 ? '#5fae6b' : '#d8a13a';
      $('brakebar').style.width = Math.max(0, Math.min(1, h[9] ? 1 : h[38])) * 100 + '%';
      // (under the controller's bar its handle's places, off and each point, each between two marks: 30 where it stands of 31.
      // The marks to both sides of off and of every place that may be run on, where the bar is green, are longer: 41, place n as bit n)
      { const te = $('tquad'), n = Math.round(h[31]), runs = Math.round(h[41]) | 1, key = n + ' ' + runs;
        if (te.dataset.n !== key) { let s = '<i></i>'; for (let k = 0; k <= n + 1; k++) s += '<u' + ((runs >> k | (k && runs >> (k - 1))) & 1 ? ' class="run"' : '') + ' style="left:' + 100 * k / (n + 1) + '%"></u>'; te.innerHTML = s + '<b></b>'; te.dataset.n = key; }
        const tm = te.lastChild, tc = trip ? 'em' : ''; tm.style.left = 100 * (Math.min(n, Math.max(0, h[30])) + 0.5) / (n + 1) + '%'; if (tm.className !== tc) tm.className = tc; }
      // (under the brake's bar the valve's positions, each between two marks with its letters, and where the handle stands. The
      // Electroliner's valve, 36 its kind and 37 its handle's place: -1 at release and running, 0 to 8 through the self-lapping
      // zone, 9 automatic lap, 10 automatic service, 11 emergency: src/control.h, HSC_. The other trains' valves have four: 37 is
      // 0 release, 1 lap, 2 service, 3 emergency)
      const bp = h[37];
      { const kind = h[36] === 0 ? 0 : 1, qe = $('quad'), lang = document.documentElement.lang || '';
        if (qe.dataset.kind !== '' + kind || qe.dataset.lang !== lang) {
          const q = QUADS[kind]; let s = '<i></i>'; for (const c of q.cuts) s += '<u style="left:' + c + '%"></u>';
          q.keys.forEach((k, n) => { s += '<span style="left:' + (q.cuts[n] + q.cuts[n + 1]) / 2 + '%">' + TH(k) + '</span>'; });
          qe.innerHTML = s + '<b></b>'; qe.dataset.kind = '' + kind; qe.dataset.lang = lang; qe.dataset.seg = '';
        }
        let x, seg;
        if (kind === 0) { x = bp <= -1 ? 6 : bp <= 0 ? 12 + bp * 6 : bp <= 8 ? 12 + bp * 6.5 : bp <= 9 ? 64 + (bp - 8) * 6 : bp <= 10 ? 70 + (bp - 9) * 12 : 82 + Math.min(bp - 10, 1) * 12; seg = bp < -0.5 ? 0 : bp < 8.5 ? 1 : bp < 9.5 ? 2 : bp < 10.5 ? 3 : 4; }
        else { seg = Math.max(0, Math.min(3, Math.round(bp))); x = 12.5 + 25 * seg; }
        const mark = qe.lastChild, cls = seg === QUADS[kind].keys.length - 1 ? 'em' : kind === 0 && seg >= 2 ? 'auto' : '';
        mark.style.left = x + '%'; if (mark.className !== cls) mark.className = cls;
        if (qe.dataset.seg !== '' + seg) { qe.querySelectorAll('span').forEach((e, n) => e.classList.toggle('on', n === seg)); qe.dataset.seg = '' + seg; }
      }
    } else {
    bar.style.left = (lever < 0 ? 50 + lever * 50 : 50) + '%'; bar.style.width = Math.abs(lever) * 50 + '%';
    bar.style.background = lever < 0 ? '#d9694a' : '#5fae6b';
    }
    if (h[10]) {
      const arrived = h[10] === h[12] && h[11] > 0;
      // At the end of a run the motorman changes ends: after a short stand the train is set for the trip back.
      if (arrived && run && run.cfg && !menu.open && !flying()) {      // (not while the camera is flown: the run set up puts the view back in the cab)
        const back = [run.cfg[1], run.cfg[0]], wrong = wrongWayRun(back[0], back[1]);
        if (!wrong) {
          run.turn = run.turn || performance.now();
          const wait = 12 - (performance.now() - run.turn) / 1000;
          if (wait <= 0) {
            run.cfg = [back[0], back[1], run.cfg[2], run.cfg[3], h[13], run.cfg[5]];
            wasm.el_configure(...run.cfg); if (resetLook) resetLook(); menu.from = back[0]; menu.to = back[1]; menu.train = null; $('sched').value = -1; run.sched = null; run.free = freeCard(run.cfg); run.turn = 0;
            look.yaw = look.pitch = 0;
          }
        }
      } else if (run) run.turn = 0;
    }
    const sh = run && run.sched, fr = run && !run.sched && run.free, any = !!(sh || fr);
    $('sheet').classList.toggle('hidden', !any || menu.open || !card.open);
    $('sheettab').classList.toggle('hidden', !any || menu.open || card.open); $('padcard').classList.toggle('lit', any && card.open);
    hvPanel(h, over); stopAreas();
    if (sh) {
      const now = h[13], mmss = (d) => { d = Math.abs(Math.round(d)); return Math.floor(d / 60) + ':' + String(d % 60).padStart(2, '0'); };
      // standing at a scheduled stop: note when the train came to rest there
      const here = h[10] ? sh.stops.find((st) => st.i === h[10] - 1) : null;
      if (here && here.at == null) here.at = now;
      const left = sh.stops[0].t - now, moving = Math.abs(h[0]) > 0.05 || !h[10];
      const rows = sh.stops.map((st, k) => {
        let note = '', cls = 'dim';
        if (k === 0) { note = moving || left <= 0 ? T('card.left') : T('card.leaves_in', { time: mmss(left) }); if (!moving && left <= 0) { note = T('card.due_out'); cls = 'late'; } }
        else if (st.at != null) { const d = st.at - st.t; note = Math.abs(d) < 30 ? T('card.on_time') : T(d > 0 ? 'card.late' : 'card.early', { time: mmss(d) }); cls = d >= 30 ? 'late' : 'ok'; }
        else { const d = st.t - now; note = T(d >= 0 ? 'card.in' : 'card.overdue', { time: mmss(d) }); cls = d >= 0 ? 'dim' : 'late'; }
        return `<div class="r"><span>${st.name}</span><span>${safe(clockTime(st.t, 1))}</span><span class="${cls}">${safe(note)}</span></div>`;
      }).join('');
      if (++sh.tick % 10 === 1 || !sh.html) { sh.html = '<div class="co" lang="en">' + (sh.cta ? 'Chicago Transit Authority' : 'Chicago North Shore and Milwaukee Ry. Co.') + '</div><div class="t">' + TH('card.train', { n: sh.no, what: sh.what || 'Electroliner' }) + '</div><div class="h"><span>' + TH('card.station') + '</span><span>' + TH('card.due') + '</span><span>' + TH('card.actual') + '</span></div>' + rows + '<div class="f">' + TH(sh.cta ? 'card.service' : 'card.timetable') + ' · ' + (run ? safe(longDate(run.date)) : '') + '</div>'; $('sheetbody').innerHTML = sh.html; }
    }
    if (fr) {
      if (h[10]) { const st = fr.stops.find((x) => x.i === h[10] - 1); if (st) st.stopped = true; }
      if (++fr.tick % 10 === 1 || !fr.html) {
        const rows = fr.stops.map((st) => {
          // (the place the simulator gives as next: by its own figure, which for a freight's yard is as far as where the train is to stand in it)
          const ahead = h[25] > 0 && st.i === h[25] - 1 && h[8] > 0 ? h[8] : (st.s - h[1]) * fr.dir; let note = inMiles(Math.max(0, ahead)), cls = 'dim';
          if (h[10] && st.i === h[10] - 1) { note = T('card.here'); cls = 'ok'; } else if (st.stopped) { note = T('card.stopped'); cls = 'ok'; } else if (ahead < -30) note = T('card.passed');
          return `<div class="r"><span>${st.name}</span><span></span><span class="${cls}">${safe(note)}</span></div>`;
        }).join('');
        fr.html = '<div class="co" lang="en">' + (fr.cta ? 'Chicago Transit Authority' : 'Chicago North Shore and Milwaukee Ry. Co.') + '</div><div class="t">' + TH('card.free_run', { what: fr.what || 'Electroliner' }) +
          '</div><div class="h"><span>' + TH('card.station') + '</span><span></span><span>' + TH('card.ahead') + '</span></div>' + rows + '<div class="f">' + TH('card.no_timetable') + ' · ' + (run ? safe(longDate(run.date)) : '') + '</div>';
        $('sheetbody').innerHTML = fr.html;
      }
    }
    rmap.s = h[1]; rmap.from = menu.from >= 0 ? menu.from : 0; rmap.to = h[12] - 1;
    if (rmap.open && !rmapG.held() && ++rmap.tick % 20 === 0) drawRunMap();
  };

  let last = performance.now();
  // Out of sight (a phone's page put in the background, another tab or app in front): the run stands still and is silent
  // until the page is seen again, and goes on at once when it is. The frames stop of themselves while the page is hidden,
  // but the sound played on: the audio is suspended and taken up again (the title screen's music with it, which runs on
  // the same context), and the first frame back takes no time. (If the browser will not take the audio up without a
  // touch, the next touch does: sound.start() on a gesture.)
  let away = false;
  const awayNow = (hid) => {
    if (hid === away) return; away = hid;
    const c = sound && sound.ctx;
    // (An iPhone shows its "now playing" control for a page that plays as media, which this page asks to do so that the
    // silent switch does not mute it: left as it was, the control stayed up over a page put out of sight, at the menu as
    // in a run. Out of sight the page gives that up as well as stopping its sound, and asks for it again when seen.)
    const session = (type) => { try { if (navigator.audioSession && navigator.audioSession.type !== type) navigator.audioSession.type = type; } catch (x) {} };
    if (hid) { if (c && c.state === 'running') { try { const q = c.suspend(); if (q && q.catch) q.catch(() => {}); } catch (x) {} } session('auto'); try { if (navigator.mediaSession) navigator.mediaSession.playbackState = 'none'; } catch (x) {} }
    else { last = performance.now(); session('playback'); if (c && c.state !== 'running' && c.state !== 'closed') { try { const q = c.resume(); if (q && q.catch) q.catch(() => {}); } catch (x) {} } }
  };
  // Why the page is away, each reason set and cleared by its own sign: `hidden` the browser says the page is out of sight (a
  // tab changed, the phone locked, another app brought up); `blur` the window lost the focus on a touch device (the app
  // switcher, the Control Centre or the notifications drawn over the page, a call: an iPhone does not call the page hidden
  // for these, and before the run went on under them); `stall` no frame was drawn for two seconds though the page thinks
  // itself seen (whatever the system gave no sign of). A touch or a key on the page ends the last two: a page being
  // touched is in front, whatever sign failed to come.
  const gone = { hidden: document.hidden, blur: false, stall: false };
  const goneSet = (why, v) => { gone[why] = v; const g = gone.hidden || gone.blur || gone.stall; $('heldnote').style.display = g && run && !menu.open && !dlg.open ? 'block' : ''; awayNow(g); };      // ("Paused" over a run held in sight)
  document.addEventListener('visibilitychange', () => { if (!document.hidden) gone.blur = gone.stall = false; goneSet('hidden', document.hidden); });
  addEventListener('blur', () => { if (touchy) goneSet('blur', true); });
  addEventListener('focus', () => goneSet('blur', false));
  document.addEventListener('freeze', () => goneSet('stall', true)); document.addEventListener('resume', () => goneSet('stall', false));
  for (const ev of ['pointerdown', 'touchstart', 'keydown']) addEventListener(ev, () => { if (gone.blur || gone.stall) { gone.blur = false; goneSet('stall', false); } }, true);
  // Nothing to be heard for a while (the menu or a panel open over a run, the sound switched off, the title screen with its
  // music silent): the audio is suspended then too, so that the phone does not show the page as playing while it is
  // silent. It is taken up again by the same touch or key that brings sound back (sound.start() on every gesture).
  let quiet = 0;
  setInterval(() => {
    const c = sound && sound.ctx; if (!c || away) return;
    const wanted = sound.isOn() && ((run && !menu.open && !dlg.open && wasm) || (window.titleMusic && window.titleMusic.playing));
    if (wanted) { quiet = 0; if (c.state === 'suspended') { try { const q = c.resume(); if (q && q.catch) q.catch(() => {}); } catch (x) {} } return; }
    if (++quiet >= 3 && c.state === 'running') { try { const q = c.suspend(); if (q && q.catch) q.catch(() => {}); } catch (x) {} }
  }, 1000);
  addEventListener('pagehide', () => goneSet('hidden', true)); addEventListener('pageshow', () => { gone.blur = gone.stall = false; goneSet('hidden', document.hidden); });
  // (no frame drawn between two of these seconds running, with the frames begun: the page is not being shown)
  let frames = 0, framesSeen = 0, idle = 0;
  setInterval(() => { if (!frames || away) { framesSeen = frames; idle = 0; return; } idle = frames === framesSeen ? idle + 1 : 0; framesSeen = frames; if (idle >= 2) goneSet('stall', true); }, 1000);
  // ---- The frame rate (the ` key, or ?fps in the page's address; not in Settings) ----
  // For finding out what a slow picture comes from: the frames in the last second and the longest of them, what the page itself took for a frame and what the graphics card took (where the browser
  // will say), how much was drawn, at what size, the memory held (heldBytes, as Settings gives it, and its two parts), and by what. Nothing of it is reckoned while it is not shown, and nothing leaves the page.
  const rate = { on: /[?&]fps\b/.test(location.search), el: null, gaps: [], page: [], card: [], ask: [], shown: 0, ext: undefined, name: '' };
  addEventListener('keydown', (e) => { if (e.code === 'Backquote' && !e.repeat && !dlg.open && !(e.target && /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName))) { rate.on = !rate.on; if (rate.el) rate.el.style.display = rate.on ? '' : 'none'; rate.gaps = []; rate.page = []; rate.card = []; } });
  const rateBegin = () => {
    if (rate.ext === undefined) {
      rate.ext = gl.getExtension('EXT_disjoint_timer_query_webgl2'); const x = gl.getExtension('WEBGL_debug_renderer_info'); rate.name = String(gl.getParameter(x ? x.UNMASKED_RENDERER_WEBGL : gl.RENDERER)).replace(/^ANGLE \((.*)\)$/, '$1');
      rate.el = document.createElement('div'); rate.el.style.cssText = 'position:fixed;left:16px;bottom:108px;max-width:44ch;z-index:50;padding:5px 9px;background:rgba(0,0,0,.72);color:#dfe6ea;font:12px/1.5 ui-monospace,Menlo,monospace;white-space:pre-wrap;pointer-events:none;border-radius:4px'; document.body.appendChild(rate.el);
    }
    if (!rate.ext || rate.ask.length > 4) return null; const q = gl.createQuery(); gl.beginQuery(rate.ext.TIME_ELAPSED_EXT, q); return q;
  };
  const rateEnd = (q, now, t0, then) => {
    if (q) { gl.endQuery(rate.ext.TIME_ELAPSED_EXT); rate.ask.push(q); }
    while (rate.ask.length && gl.getQueryParameter(rate.ask[0], gl.QUERY_RESULT_AVAILABLE)) { const d = rate.ask.shift(); if (!gl.getParameter(rate.ext.GPU_DISJOINT_EXT)) rate.card.push(gl.getQueryParameter(d, gl.QUERY_RESULT) / 1e6); gl.deleteQuery(d); }
    rate.gaps.push(now - then); rate.page.push(performance.now() - t0); if (now - rate.shown < 1000) return; rate.shown = now;
    const mean = (a) => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length), n = (x) => num(x, 1), page = n(mean(rate.page));
    rate.el.textContent = T('rate.frames', { n: n(1000 / mean(rate.gaps)), ms: n(Math.max(...rate.gaps)) }) + '\n' + (rate.card.length ? T('rate.work', { page, card: n(mean(rate.card)) }) : T('rate.work_page', { page })) + '\n'
      + T('rate.drawn', { n: stats.draws, m: num(stats.tris / 1e6, 2), size: canvas.width + ' x ' + canvas.height }) + '\n'
      + T('rate.memory', { size: megabytes(heldBytes()), program: Math.round((heldBytes() - stats.meshBytes) / 1048576), card: Math.round(stats.meshBytes / 1048576) }) + '\n' + rate.name;
    rate.gaps = []; rate.page = []; rate.card = [];
  };
  const frame = (now) => {
    const t0 = rate.on ? performance.now() : 0, asked = rate.on ? rateBegin() : null, dpr = Math.min(devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * dpr), h = Math.round(canvas.clientHeight * dpr);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    frames++; if (gone.stall) goneSet('stall', false);      // (a frame is being drawn: the page is shown again)
    wasm.el_frame(menu.open || dlg.open || away ? 0 : (now - last) / 1000, w, h); const then = last; last = now;      // (a long gap needs no rule here: the simulator takes a tenth of a second at most for a frame. A rule that gave a frame no time when it came half a second after the last, in 0.2.69 to 0.2.71, stopped the run altogether on a machine drawing fewer than two frames a second.)
    if (loadEl && loadEl.isConnected && !loadEl.classList.contains('done')) { loading(1); loadEl.classList.add('done'); setTimeout(() => loadEl.remove(), 400); }
    if (sound) { views(); const sp = wasm.el_sound() >> 2; sound.update(f32.subarray(sp, sp + 508),      /* SND_FLOATS: 18 + 24 x 9 + 1 + 24 x 3 + 1 + 32 x 6 + 2 + 5 (the last five: the controller's points and the brake's air, src/sim.h) */ menu.open || !!dlg.open || away); }
    hud(); lightShown(); if (rate.on || asked) rateEnd(asked, now, t0, then);
    requestAnimationFrame(frame);
  };
  simArrived = () => { document.body.classList.remove('nosim'); requestAnimationFrame((now) => { last = now; frame(now); }); };      // (its first frame takes no time: the wait for the simulator is not the run's)
  window.electroliner = { wasm, stats, memory, menu, version, heldBytes, quality: () => quality };      // for checks from the console (wasm and memory are filled in when the simulator is started; heldBytes(): the program's memory and the mesh data held, in bytes)

  // ---- the title screen ----
  // What the page opens on (index.html: it is there from the first paint): the name, Start, Settings, Help, News and About. Start goes to
  // the chooser of trains, routes and times; the chooser's back button and Escape come back here while no run is in progress.
  // Nothing of the simulator is loaded here or in the chooser. Its buttons are live once everything above is set up.
  const showTitle = (on) => {
    title.open = on; if (touchy) layout();
    $('title').classList.toggle('hidden', !on); $('menu').classList.toggle('hidden', on);
    if (!on) openMenu(true); else if (!touchy) $('titlestart').focus();
    if (on && performance.now() - news.at > 600000) newsFetch().catch(() => {});
    titleTune();
  };
  // Help: help.md, as News shows news.md (asked for as the page opens, and again whenever Help is opened; nothing where there is
  // none), and under it the controls: the keys of a run as the help over the run has them (index.html, #help: its lines for a train and for the free
  // camera, copied from there when first asked for, so that there is one text; the copies are not buttons), or, where a pad
  // stands in for the keys, the pad's own buttons with their names. It opens from the title screen's button, from the chooser's,
  // and in a run by the question mark (the legend's key, the pad's button), and shuts back to where it was opened from.
  const helpFetch = () => Words.text('help.md', '', { cache: 'no-cache' }).then((t) => { $('helpdlg').querySelector('.md').innerHTML = mdOf(t); }).catch(() => {});
  const openHelp = () => {
    const body = $('helpdlg').querySelector('.ctl');
    if (!body.firstChild) {
      const keys = (sel) => { const c = $('help').querySelector(sel).cloneNode(true); c.querySelectorAll('[id]').forEach((x) => x.removeAttribute('id')); c.querySelectorAll('.onfly, .onorbit').forEach((x) => x.remove()); c.querySelectorAll('.onfree, .offcab, .oncab, .offorbit').forEach((x) => x.classList.remove('onfree', 'offcab', 'oncab', 'offorbit')); return c.innerHTML; };      // (the free camera's lines; what is other while the camera is flown beside a train is said in the note)
      const pads = (not) => [...document.querySelectorAll('#pad button')].filter((b) => !b.classList.contains(not) && !(b.id === 'padfull' && document.body.classList.contains('nofs')) && !(not === 'tr' && /^pad(fly|focus|orbit|card)$/.test(b.id)))
        .map((b) => '<span>' + b.querySelector('svg').outerHTML + safe(b.getAttribute('aria-label')) + '</span>').join('');
      body.innerHTML = touchy
        ? '<div class="grp">' + TH('help.train') + '</div><div class="pads">' + pads('cm') + '</div><div class="grp">' + TH('help.camera') + '</div><div class="pads">' + pads('tr') + '</div><div class="note">' + TH('help.note_pad') + '</div>'
        : '<div class="grp">' + TH('help.train') + '</div><div class="keys">' + keys('.htrain') + '</div><div class="grp">' + TH('help.camera') + '</div><div class="keys">' + keys('.hcam') + '</div><div class="note">' + inCaps(TH('help.note_keys')) + '</div>';
    }
    showDlg('helpdlg'); helpFetch();
  };
  // The music before a run, if the page has it (web/title_music.js: window.titleMusic with play(which tune), stop(seconds to
  // fade in) and playing). Everything asked of it is asked here. There is music while the title screen or the chooser is up
  // with no run in progress and none loading, the sound is on, and the user has touched the page (a browser lets sound begin
  // only then): the title screen's own tune ('title', or 'daisy': titleSong) while the title screen is in sight with nothing over it, and the menus'
  // ('menu') in the chooser and while Settings, Help or About is open over either; the one fades into the other. It is told
  // to stop otherwise, in `fade` seconds where a run is being begun (the chooser's Start), else quickly. It is called
  // wherever one of those changes: the title screen shown or left, a panel opened or shut, the sound switched, a run begun,
  // the loading screen left.
  let touched = false, titleSong = 'title';
  titleTune = (fade) => {
    const tm = window.titleMusic; if (!tm) return;
    const music = fade == null && touched && menuMusic && (title.open || menu.open || !!dlg.open) && !loadingUp() && !!sound && sound.isOn();      // (over a run as well, since 23 December 2026: the run is held while the menu or a panel is up, and its own sound with it)
    try { if (music) tm.play(title.open && !dlg.open ? titleSong : 'menu'); else if (tm.playing) tm.stop(fade == null ? 0.3 : fade); } catch (x) {}
  };
  { const first = (e) => { touched = true; for (const ev of ['keydown', 'pointerup', 'click']) removeEventListener(ev, first, true); if (!(e.target && e.target.closest && e.target.closest('.mute'))) titleTune(); };      // (a first touch on the sound switch is left to the switch)
    for (const ev of ['keydown', 'pointerup', 'click']) addEventListener(ev, first, true); }
  for (const id of ['titlemute', 'menumute']) $(id).onclick = toggleSound;
  // A click on the version changes the title screen's song from "Chicago" to "Daisy Bell" (web/daisy_music.js) and the next one back; nothing on the page says so. Every visit begins with "Chicago".
  $('titlever').onclick = () => { titleSong = titleSong === 'title' ? 'daisy' : 'title'; titleTune(); };
  for (const b of document.querySelectorAll('.dlg .ttl .mute')) b.onclick = () => { if (settled()) toggleSound(); };      // (the panels' own; not the tap that opened the panel)
  soundShown();
  $('titlestart').onclick = () => showTitle(false); $('titleset').onclick = () => showDlg('settings'); $('titlehelp').onclick = openHelp; $('helpbtn').onclick = openHelp; $('titleabout').onclick = openAbout; $('titlenews').onclick = openNews;
  newsFetch().catch(() => {}); helpFetch();
  $('titlever').textContent = version ? T('title.version', { version }) : '';
  { const im = new Image(), src = TRAINS[0].img + VQ; im.onload = () => { $('titleart').style.backgroundImage = `url("${src}")`; $('titleart').classList.add('on'); }; im.src = src; }      // the picture, asked for by version as the chooser asks for it
  const titleSnug = () => { const row = document.querySelector('#title .row'); if (title.open) snug(row, [...row.children]); }; titleSnug(); addEventListener('resize', titleSnug);
  for (const b of document.querySelectorAll('#title button')) b.disabled = false;
  if (!touchy) $('titlestart').focus();
})();
