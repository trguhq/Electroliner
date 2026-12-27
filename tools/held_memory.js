// node tools/held_memory.js web/electroliner.wasm <mode> [args]: the web build run under Node without a picture, to count what the page would hold.
// The count is the page's own (web/electroliner.js, heldBytes): the program's memory, which only grows, and the vertex
// and index data of every mesh handed over and not yet let go (20 bytes a vertex, 4 an index).
//   run <quality> <from> <until s> [hour]: the Electroliner driven at full power from stop <from> until its front is <until s> metres along
//                           the line; prints the peak, what is held every 2 km, and the longest frames (a section built in a frame)
//   switch <from> <q0> <q1> ...: at stop <from>, the level changed from each to the next: how long each change takes
const fs = require('fs');
const [, , file, mode, ...args] = process.argv;
const bytes = fs.readFileSync(file);
function make() {
  const st = { meshBytes: 0, meshes: new Map(), next: 1, draws: 0, tris: 0, peakMesh: 0 };
  const env = {
    m_sin: Math.sin, m_cos: Math.cos, m_tan: Math.tan, m_exp: Math.exp, m_log: Math.log,
    gfx_mesh_create(v, nv, i, ni) { const b = nv * 20 + ni * 4; st.meshes.set(st.next, b); st.meshBytes += b; if (st.meshBytes > st.peakMesh) st.peakMesh = st.meshBytes; return st.next++; },
    gfx_mesh_room(nv, ni) { return env.gfx_mesh_create(0, nv, 0, ni); }, gfx_mesh_fill() {},
    gfx_mesh_destroy(id) { const b = st.meshes.get(id); if (b === undefined) return; st.meshBytes -= b; st.meshes.delete(id); },
    gfx_begin() { st.draws = 0; st.tris = 0; }, gfx_layer() {}, gfx_draw(id, p, first, count) { st.draws++; st.tris += count / 3; }, gfx_end() {},
  };
  const w = new WebAssembly.Instance(new WebAssembly.Module(bytes), { env }).exports;
  if (w.__wasm_call_ctors) w.__wasm_call_ctors();
  st.w = w; st.held = () => w.memory.buffer.byteLength + st.meshBytes;
  st.hud = () => new Float32Array(w.memory.buffer, w.el_hud(), 26);
  return st;
}
const MB = (b) => (b / 1048576).toFixed(0);
const ms = (f) => { const t = process.hrtime.bigint(); f(); return Number(process.hrtime.bigint() - t) / 1e6; };
if (mode === 'run') {
  const q = +args[0], from = +args[1], until = +args[2], hour = +(args[3] || 9);
  const st = make(), w = st.w;
  w.el_quality(q);
  const tInit = ms(() => w.el_init());
  w.el_other_trains(1);
  const tConf = ms(() => w.el_configure(from, 99, 1950, 157, hour * 3600, 1));
  let peak = st.held(), peakAt = 0, frames = 0, next = 0, slow = [], maxTris = 0, maxTrisAt = 0, maxDraws = 0;
  console.log(`quality ${q}: el_init ${tInit.toFixed(0)} ms, the run set up in ${tConf.toFixed(0)} ms; held at the start ${MB(st.held())} MB (program ${MB(w.memory.buffer.byteLength)}, meshes ${MB(st.meshBytes)})`);
  w.el_key(1, 1);
  for (;;) {
    const t = ms(() => w.el_frame(0.1, 1280, 720)); frames++;
    const h = st.hud(), s = h[1];
    if (t > 12) slow.push(t);
    if (st.held() > peak) { peak = st.held(); peakAt = s; }
    if (st.tris > maxTris) { maxTris = st.tris; maxTrisAt = s; }
    if (st.draws > maxDraws) maxDraws = st.draws;
    if (s >= next) { console.log(`  ${(s / 1609.344).toFixed(1)} mi (${s.toFixed(0)} m), ${(h[0] / 0.44704).toFixed(0)} mph: held ${MB(st.held())} MB (program ${MB(w.memory.buffer.byteLength)}, meshes ${MB(st.meshBytes)}), ${h[6]} sections, ${(st.tris / 1e6).toFixed(2)} M triangles in ${st.draws} draws`); next = s + 2000; }
    if (s >= until || frames > 40000) break;
  }
  slow.sort((a, b) => b - a);
  console.log(`quality ${q}: PEAK held ${MB(peak)} MB at ${(peakAt / 1609.344).toFixed(1)} mi; meshes alone at most ${MB(st.peakMesh)} MB; the program's memory ${MB(w.memory.buffer.byteLength)} MB; most triangles a frame ${(maxTris / 1e6).toFixed(2)} M at ${(maxTrisAt / 1609.344).toFixed(1)} mi, most draws ${maxDraws}; ${frames} frames; frames over 12 ms: ${slow.length}, the longest ${slow.slice(0, 6).map((x) => x.toFixed(0)).join(', ')} ms, their middle ${slow.length ? slow[slow.length >> 1].toFixed(0) : 0} ms, together ${(slow.reduce((a, b) => a + b, 0) / 1000).toFixed(1)} s`);
} else if (mode === 'switch') {
  const from = +args[0], levels = args.slice(1).map(Number);
  const st = make(), w = st.w;
  w.el_quality(levels[0]); w.el_init(); w.el_other_trains(1); w.el_configure(from, 99, 1950, 157, 9 * 3600, 1);
  for (let k = 0; k < 5; k++) w.el_frame(0.03, 1280, 720);
  console.log(`at stop ${from} (${st.hud()[1].toFixed(0)} m), level ${levels[0]}: held ${MB(st.held())} MB (meshes ${MB(st.meshBytes)})`);
  for (let i = 1; i < levels.length; i++) {
    const t = ms(() => w.el_quality(levels[i]));
    for (let k = 0; k < 3; k++) w.el_frame(0.03, 1280, 720);
    console.log(`  to level ${levels[i]}: ${t.toFixed(0)} ms; then held ${MB(st.held())} MB (program ${MB(w.memory.buffer.byteLength)}, meshes ${MB(st.meshBytes)}), ${st.hud()[6]} sections, ${(st.tris / 1e6).toFixed(2)} M triangles in ${st.draws} draws`);
  }
}
