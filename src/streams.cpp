// See streams.h.
#include "streams.h"
const double CELL = 64.0; static Vec<StreamSeg> SEG; static Vec<u32> KEY; static Vec<int> FIRST, LIST; static bool LAID = false; static int NS = 0;      // the squares that one's channel reaches into, in order, and the pieces in each; NS: how many pieces are streams'
static Vec<StreamPool> POOL; static Vec<DockEnd> ENDS; static bool (*HOLDS)(int, double, double) = nullptr; static bool (*ISLE)(int, double, double) = nullptr; static void index(); static void banks_lay();
static u32 key_of(int i, int j) { return (u32)(i + 32768) * 65536u + (u32)(j + 32768); }
static int cell_of(u32 key) { int lo = 0, hi = KEY.n - 1; while (lo <= hi) { const int mid = (lo + hi) >> 1; if (KEY[mid] == key) return mid; if (KEY[mid] < key) lo = mid + 1; else hi = mid - 1; } return -1; }
template <class F> static void cells(const StreamSeg& g, F f) {
    const int i0 = (int)m_floor((m_min(g.ax, g.bx) - STREAM_REACH) / CELL), i1 = (int)m_floor((m_max(g.ax, g.bx) + STREAM_REACH) / CELL), j0 = (int)m_floor((m_min(g.az, g.bz) - STREAM_REACH) / CELL), j1 = (int)m_floor((m_max(g.az, g.bz) + STREAM_REACH) / CELL);
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) f(key_of(i, j));
}
static void lay() {
    world_waters_ready();                                        // (the waters with an outline are this line's scene's)
    if (LAID) return;
    LAID = true; SEG.n = 0; SEG.reserve(NSTREAM_STEPS);
    for (int k = 0; k < NSTREAM_LINES; k++) {
        const StreamLine& L = STREAM_LINES[k]; double x = L.x, z = L.z, y = L.y; const int from = SEG.n;
        for (int i = 0; i < L.n; i++) {
            const short* s = STREAM_STEPS[L.first + i]; const double x1 = x + s[0] * 0.1, z1 = z + s[1] * 0.1, y1 = y + s[2] * 0.01, h1 = s[3] * 0.05;
            if (i) { StreamSeg g = {(float)x, (float)z, (float)y, (float)(STREAM_STEPS[L.first + i - 1][3] * 0.05), (float)x1, (float)z1, (float)y1, (float)h1, 0, 0, 0, 0, k}; SEG.push(g); }
            x = x1; z = z1; y = y1;
        }
        // its edges: at each point across the way from the one before to the one after, no farther out at a bend than half as much again
        for (int i = from; i <= SEG.n; i++) {
            const StreamSeg* const a = i > from ? &SEG[i - 1] : nullptr; StreamSeg* const b = i < SEG.n ? &SEG[i] : nullptr; double ux = 0, uz = 0, vx = 0, vz = 0;
            auto way = [](const StreamSeg& g, double& x, double& z) { const double dx = g.bx - g.ax, dz = g.bz - g.az, l = m_max(m_sqrt(dx * dx + dz * dz), 1e-6); x = dx / l; z = dz / l; };
            if (a) way(*a, ux, uz); if (b) way(*b, vx, vz); if (!a) { ux = vx; uz = vz; } if (!b) { vx = ux; vz = uz; }
            double nx = -(uz + vz), nz = ux + vx; const double l = m_sqrt(nx * nx + nz * nz); if (l < 1e-3) { nx = -uz; nz = ux; } else { nx /= l; nz /= l; }
            const double out = (b ? b->ah : a->bh) / m_max(nx * -uz + nz * ux, 0.667); nx *= out; nz *= out;
            if (a) { SEG[i - 1].bnx = (float)nx; SEG[i - 1].bnz = (float)nz; } if (b) { b->anx = (float)nx; b->anz = (float)nz; }
        }
    }
    NS = SEG.n; index();
}
static void index() {
    SEG.n = NS; KEY.n = FIRST.n = LIST.n = 0; Vec<u32> ink; Vec<int> ins;      // (the squares wholly in one of those waters, and the side each is given: the nearest)
    for (int p = 0; p < POOL.n; p++) {
        StreamPool& P = POOL[p]; P.first = SEG.n; for (int k = 0; k < P.n; k++) { const int j = (k + 1) % P.n; StreamSeg g = {P.q[k * 2], P.q[k * 2 + 1], P.y[k], 0, P.q[j * 2], P.q[j * 2 + 1], P.y[j], 0, 0, 0, 0, 0, -1 - p}; SEG.push(g); }
        const int i0 = (int)m_floor(P.x0 / CELL), i1 = (int)m_floor(P.x1 / CELL), j0 = (int)m_floor(P.z0 / CELL), j1 = (int)m_floor(P.z1 / CELL), w = i1 - i0 + 1, h = j1 - j0 + 1; if (w * (long)h > 20000) continue;
        Vec<u8> by; for (int k = 0; k < w * h; k++) by.push(0);
        for (int k = P.first; k < SEG.n; k++) cells(SEG[k], [&](u32 key) { const int i = (int)(key >> 16) - 32768 - i0, j = (int)(key & 65535) - 32768 - j0; if (i >= 0 && j >= 0 && i < w && j < h) by[j * w + i] = 1; });
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (!by[j * w + i]) {
            const double x = (i0 + i + 0.5) * CELL, z = (j0 + j + 0.5) * CELL; if (!HOLDS(p, x, z)) continue;
            int best = P.first; double least = 1e18; for (int k = P.first; k < SEG.n && P.falls; k++) { double y, half; const double d = stream_foot(SEG[k], x, z, y, half); if (d < least) { least = d; best = k; } }
            ink.push(key_of(i0 + i, j0 + j)); ins.push(best);
        }
        by.release();
    }
    // (a side by which one without walls goes on into another at its own level is no bank either, from end to end of it)
    for (int p = 0; p < POOL.n; p++) for (int k = 0; k < POOL[p].n && !POOL[p].wall && !POOL[p].falls; k++) {
        StreamSeg& g = SEG[POOL[p].first + k]; const StreamPool& P = POOL[p]; const double dx = g.bx - g.ax, dz = g.bz - g.az, l = m_max(m_sqrt(dx * dx + dz * dz), 1e-6), nx = dz / l * 0.7, nz = -dx / l * 0.7;
        for (int q = 0; q < POOL.n; q++) {
            const StreamPool& Q = POOL[q]; if (q == p || Q.falls || m_abs(Q.y[0] - P.y[k]) > 0.03 || m_max(g.ax, g.bx) < Q.x0 - 1 || m_min(g.ax, g.bx) > Q.x1 + 1 || m_max(g.az, g.bz) < Q.z0 - 1 || m_min(g.az, g.bz) > Q.z1 + 1) continue;
            bool all = true; for (int e = 1; e < 10 && all; e += 4) { const double x = g.ax + dx * e / 10, z = g.az + dz * e / 10; all = HOLDS(q, x + nx, z + nz) || HOLDS(q, x - nx, z - nz); }
            if (all) { g.anx = DOCK_SHARED; break; }
        }
    }
    ENDS.n = 0;
    for (int p = 0; p < POOL.n; p++) for (int k = 0; k < POOL[p].n && POOL[p].wall; k++) {
        StreamSeg& g = SEG[POOL[p].first + k]; const int* o = POOL[p].open;
        const double dx = g.bx - g.ax, dz = g.bz - g.az, l = m_max(m_sqrt(dx * dx + dz * dz), 1e-6), x = (g.ax + g.bx) / 2, z = (g.az + g.bz) / 2, nx = dz / l * 0.7, nz = -dx / l * 0.7;
        if (k == o[0] || k == o[1] || k == o[2]) {
            const StreamPool& P = POOL[p]; double area = 0; for (int i = 0; i < P.n; i++) { const StreamSeg& w = SEG[P.first + i]; area += (double)w.ax * w.bz - (double)w.bx * w.az; }
            const double turn = area > 0 ? 1 : -1, ox = dz / l * turn, oz = -dx / l * turn; bool on = false; for (int q = 0; q < POOL.n && !on; q++) on = !POOL[q].wall && HOLDS(q, x + ox * 0.7, z + oz * 0.7);
            g.anx = on ? DOCK_ON : DOCK_OPEN;
            for (int end = 0; end < 2; end++) {      // (the wall beside it there, and which way is over the land from it)
                int j = k; double ex = 0, ez = 0; do { j = (j + (end ? 1 : P.n - 1)) % P.n; const StreamSeg& w = SEG[P.first + j]; ex = w.bx - w.ax; ez = w.bz - w.az; } while (ex * ex + ez * ez < 0.01 && j != k);
                const double f = m_max(m_sqrt(ex * ex + ez * ez), 1e-6), way = end ? 1 : -1; ENDS.push(DockEnd{end ? g.bx : g.ax, end ? g.bz : g.az, (float)ox, (float)oz, (float)(dx / l * way), (float)(dz / l * way), (float)(ez / f * turn), (float)(-ex / f * turn), on});
            }
            continue;
        }
        for (int q = 0; q < POOL.n; q++) if (q != p && POOL[q].wall && (HOLDS(q, x + nx, z + nz) || HOLDS(q, x - nx, z - nz))) { g.anx = DOCK_SHARED; break; }
    }
    for (int i = 0; i < SEG.n; i++) cells(SEG[i], [&](u32 k) { KEY.push(k); });
    for (int i = 0; i < ink.n; i++) KEY.push(ink[i]);
    for (int gap = KEY.n / 2; gap > 0; gap /= 2) for (int i = gap; i < KEY.n; i++) { const u32 v = KEY[i]; int j = i; for (; j >= gap && KEY[j - gap] > v; j -= gap) KEY[j] = KEY[j - gap]; KEY[j] = v; }
    int n = 0; for (int i = 0; i < KEY.n; i++) if (!n || KEY[i] != KEY[n - 1]) KEY[n++] = KEY[i];
    KEY.n = n; for (int i = 0; i <= n; i++) FIRST.push(0);
    for (int i = 0; i < SEG.n; i++) cells(SEG[i], [&](u32 k) { FIRST[cell_of(k) + 1]++; });
    for (int i = 0; i < ink.n; i++) FIRST[cell_of(ink[i]) + 1]++;
    for (int i = 0; i < n; i++) FIRST[i + 1] += FIRST[i];
    Vec<int> at; for (int i = 0; i < n; i++) at.push(FIRST[i]);
    for (int i = 0; i < FIRST[n]; i++) LIST.push(0);
    for (int i = 0; i < SEG.n; i++) cells(SEG[i], [&](u32 k) { LIST[at[cell_of(k)]++] = i; });
    for (int i = 0; i < ink.n; i++) LIST[at[cell_of(ink[i])]++] = ins[i];
    at.release(); ink.release(); ins.release(); banks_lay();
}
void stream_pools_are(const StreamPool* p, int n, bool (*holds)(int, double, double), bool (*isle)(int, double, double)) { POOL.n = 0; for (int i = 0; i < n; i++) POOL.push(p[i]); HOLDS = holds; ISLE = isle; if (LAID) index(); }
int stream_pools_got(const StreamPool** p) { lay(); *p = POOL.d; return POOL.n; }
int stream_segs(const StreamSeg** out) { lay(); *out = SEG.d; return NS; }
int stream_dock_ends(const DockEnd** out) { lay(); *out = ENDS.d; return ENDS.n; }
static bool behind(double x, double z) { for (int i = 0; i < ENDS.n; i++) if (stream_behind(ENDS[i], x, z)) return true; return false; }
// The waters with an outline whose sides are in a list of pieces: how far the nearest side of each is, and its level there; f(pool, distance, level, in it)
struct PoolNear { int line; double d, w; };
template <class F> static void pools_near(const PoolNear* near, int n, double x, double z, F f) { for (int k = 0; k < n; k++) { const int p = -1 - near[k].line; f(p, near[k].d, near[k].w, HOLDS(p, x, z)); } }
static void pool_note(PoolNear* near, int& n, int line, double d, double w) { int k = 0; while (k < n && near[k].line != line) k++; if (k == n) { if (n == 6) return; near[n++] = {line, 1e18, 0}; } if (d < near[k].d) { near[k].d = d; near[k].w = w; } }
int stream_cell(double x, double z, const int** list) { lay(); const int c = cell_of(key_of((int)m_floor(x / CELL), (int)m_floor(z / CELL))); if (c < 0) return 0; *list = LIST.d + FIRST[c]; return FIRST[c + 1] - FIRST[c]; }
bool stream_in(double x0, double z0, double x1, double z1) {
    lay(); const int i0 = (int)m_floor(x0 / CELL), i1 = (int)m_floor(x1 / CELL), j0 = (int)m_floor(z0 / CELL), j1 = (int)m_floor(z1 / CELL);
    for (int i = i0; i <= i1; i++) for (int j = j0; j <= j1; j++) if (cell_of(key_of(i, j)) >= 0) return true;
    return false;
}
// (the banks by the same squares: in each, those that come near it)
static Vec<StreamBank> BANK; static Vec<int> BFIRST, BLIST;
void stream_banks_are(const StreamBank* b, int n) { lay(); BANK.n = 0; for (int i = 0; i < n; i++) BANK.push(b[i]); banks_lay(); }
static void banks_lay() {
    BFIRST.n = BLIST.n = 0; const StreamBank* const b = BANK.d; const int n = BANK.n; if (!n) return;
    for (int c = 0; c < KEY.n; c++) {
        BFIRST.push(BLIST.n); const double x0 = ((int)(KEY[c] >> 16) - 32768) * CELL - STREAM_BANK_REACH, z0 = ((int)(KEY[c] & 65535) - 32768) * CELL - STREAM_BANK_REACH, w = CELL + 2 * STREAM_BANK_REACH;
        for (int i = 0; i < n; i++) if (m_max(b[i].ax, b[i].bx) > x0 && m_min(b[i].ax, b[i].bx) < x0 + w && m_max(b[i].az, b[i].bz) > z0 && m_min(b[i].az, b[i].bz) < z0 + w) BLIST.push(i);
    }
    BFIRST.push(BLIST.n);
}
int stream_banks_got(const StreamBank** b) { *b = BANK.d; return BANK.n; }
int stream_near(double x, double z, double r, double top, int* list, int room) {
    int n = 0; const int i0 = (int)m_floor((x - r) / CELL), i1 = (int)m_floor((x + r) / CELL), j0 = (int)m_floor((z - r) / CELL), j1 = (int)m_floor((z + r) / CELL);
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        const int* l; const int m = stream_cell((i + 0.5) * CELL, (j + 0.5) * CELL, &l);
        for (int k = 0; k < m && n < room; k++) {
            if (SEG[l[k]].line < 0) continue; double w, h; const double d = stream_foot(SEG[l[k]], x, z, w, h) - r; if (d >= STREAM_REACH || stream_allows(m_max(d, 0), w, h) >= top) continue;
            bool had = false; for (int e = 0; e < n && !had; e++) had = list[e] == l[k]; if (!had) list[n++] = l[k];
        }
    }
    return n;
}
double stream_cut(double x, double z, double y, double* most, const int* only, int n, bool docks) {
    if (most) *most = 1e9;
    lay(); const int c = cell_of(key_of((int)m_floor(x / CELL), (int)m_floor(z / CELL))); if (c < 0) return y; double to = 1e9;
    PoolNear near[6]; int np = 0;
    for (int i = only ? 0 : FIRST[c]; i < (only ? n : FIRST[c + 1]); i++) { const StreamSeg& g = SEG[only ? only[i] : LIST[i]]; double w, h; const double d = stream_foot(g, x, z, w, h); if (g.line < 0) pool_note(near, np, g.line, g.anx == DOCK_SHARED ? 1e6 : d, w); else if (d < STREAM_REACH) to = m_min(to, stream_allows(d, w, h)); }
    pools_near(near, np, x, z, [&](int p, double d, double w, bool in) { if (POOL[p].wall) { if (in && docks) to = m_min(to, w - DOCK_DEEP); } else if (in) to = m_min(to, ISLE(p, x, z) ? stream_isle(w, y) : stream_bed(d, w)); else if (d < STREAM_REACH && !behind(x, z)) to = m_min(to, stream_allows(d, w, 0)); });
    if (most) *most = to;
    to = m_min(to, y); if (to < y && BFIRST.n) for (int i = BFIRST[c]; i < BFIRST[c + 1]; i++) to = m_max(to, m_min(y, stream_bank(BANK[BLIST[i]], x, z)));
    return to;
}
int stream_pools_at(double x, double z, int* pool, double* off) {
    lay(); const int c = cell_of(key_of((int)m_floor(x / CELL), (int)m_floor(z / CELL))); if (c < 0) return 0; PoolNear near[6]; int np = 0, n = 0;
    for (int i = FIRST[c]; i < FIRST[c + 1]; i++) { const StreamSeg& g = SEG[LIST[i]]; if (g.line >= 0 || POOL[-1 - g.line].wall) continue; double w, h; const double d = stream_foot(g, x, z, w, h); pool_note(near, np, g.line, g.anx == DOCK_SHARED ? 1e6 : d, w); }
    pools_near(near, np, x, z, [&](int p, double d, double, bool in) { pool[n] = p; off[n++] = in ? -d : d; }); return n;
}
double stream_dock(double x, double z, bool* open) {
    if (open) *open = false; lay(); const int c = cell_of(key_of((int)m_floor(x / CELL), (int)m_floor(z / CELL))); if (c < 0) return 1e9; PoolNear near[6]; int np = 0; double off = 1e9;
    for (int i = FIRST[c]; i < FIRST[c + 1]; i++) { const int k = LIST[i]; const StreamSeg& g = SEG[k]; if (g.line >= 0 || !POOL[-1 - g.line].wall) continue; double w, h; const double d = g.anx == DOCK_SHARED ? 1e6 : stream_foot(g, x, z, w, h); pool_note(near, np, g.line, d, k); }      // (w: which side it is)
    pools_near(near, np, x, z, [&](int, double d, double k, bool in) { d = in ? -d : d; if (d >= off) return; off = d; if (open) { const float is = SEG[(int)k].anx; *open = is == DOCK_OPEN || (is == DOCK_ON && !in); } }); return off;
}
bool stream_quay(double x, double z) {
    bool open; const double d = stream_dock(x, z, &open); if (d < 0 || d >= STREAM_REACH || open) return false;
    for (int i = 0; i < ENDS.n; i++) { const DockEnd& e = ENDS[i]; const double dx = x - e.x, dz = z - e.z; if (!e.on && dx * dx + dz * dz < 1600 && dx * e.nx + dz * e.nz > -4) return false; }
    return true;
}
bool stream_at(double x, double z, double reach, double& off, double& level, double& half) {
    const int* l; const int n = stream_cell(x, z, &l); off = 1e9; PoolNear near[6]; int np = 0;
    for (int i = 0; i < n; i++) { const StreamSeg& g = SEG[l[i]]; double w, h; const double d = stream_foot(g, x, z, w, h); if (g.line < 0) pool_note(near, np, g.line, g.anx == DOCK_SHARED ? 1e6 : d, w); else if (d - h < off) { off = d - h; level = w; half = h; } }
    pools_near(near, np, x, z, [&](int p, double d, double w, bool in) { const double o = in && !ISLE(p, x, z) ? -d : d; if (o < off) { off = o; level = w; half = 0; } });
    return off <= reach;
}
bool stream_wet(double x, double z) { double off, level, half; return stream_at(x, z, 0, off, level, half); }
double StreamLand::height(double x, double z) const {
    double best = -1e18, y = p[0].y; for (int k = 1; k + 1 < n; k++) {
        const V3 &a = p[0], &b = p[k], &c = p[k + 1]; const double d = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z); if (m_abs(d) < 1e-6) continue;
        const double v = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / d, w = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / d, in = m_min(1 - v - w, m_min(v, w)); if (in > best) { best = in; y = a.y + (b.y - a.y) * v + (c.y - a.y) * w; }
    }
    return y;
}
void stream_ribbon(MeshBuilder& mb, double x0, double z0, double x1, double z1, V3 anchor, const StreamLand* over) {
    if (!stream_in(x0, z0, x1, z1)) return;
    const V3 up = {0, 1, 0}; const Col c = world_water_colour(0.5); auto at = [&](double x, double y, double z) { return mb.vert(V3{x, over ? m_max(y, over->height(x, z) + 0.6) : y, z} - anchor, up, c); };
    for (int i = 0; i < NS; i++) {
        const StreamSeg& g = SEG[i]; const double mx = (g.ax + g.bx) / 2, mz = (g.az + g.bz) / 2; if (mx < x0 || mx >= x1 || mz < z0 || mz >= z1) continue;
        const u32 a = at(g.ax - g.anx, g.ay, g.az - g.anz), b = at(g.ax + g.anx, g.ay, g.az + g.anz), d = at(g.bx - g.bnx, g.by, g.bz - g.bnz), e = at(g.bx + g.bnx, g.by, g.bz + g.bnz);
        mb.tri(a, b, e); mb.tri(a, e, d);
    }
}
