// See streams.h.
#include "streams.h"
const double CELL = 64.0; static Vec<StreamSeg> SEG; static Vec<u32> KEY; static Vec<int> FIRST, LIST; static bool LAID = false;      // the squares that one's channel reaches into, in order, and the pieces in each
static u32 key_of(int i, int j) { return (u32)(i + 32768) * 65536u + (u32)(j + 32768); }
static int cell_of(u32 key) { int lo = 0, hi = KEY.n - 1; while (lo <= hi) { const int mid = (lo + hi) >> 1; if (KEY[mid] == key) return mid; if (KEY[mid] < key) lo = mid + 1; else hi = mid - 1; } return -1; }
template <class F> static void cells(const StreamSeg& g, F f) {
    const int i0 = (int)m_floor((m_min(g.ax, g.bx) - STREAM_REACH) / CELL), i1 = (int)m_floor((m_max(g.ax, g.bx) + STREAM_REACH) / CELL), j0 = (int)m_floor((m_min(g.az, g.bz) - STREAM_REACH) / CELL), j1 = (int)m_floor((m_max(g.az, g.bz) + STREAM_REACH) / CELL);
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) f(key_of(i, j));
}
static void lay() {
    if (LAID) return;
    LAID = true; SEG.reserve(NSTREAM_STEPS);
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
    for (int i = 0; i < SEG.n; i++) cells(SEG[i], [&](u32 k) { KEY.push(k); });
    for (int gap = KEY.n / 2; gap > 0; gap /= 2) for (int i = gap; i < KEY.n; i++) { const u32 v = KEY[i]; int j = i; for (; j >= gap && KEY[j - gap] > v; j -= gap) KEY[j] = KEY[j - gap]; KEY[j] = v; }
    int n = 0; for (int i = 0; i < KEY.n; i++) if (!n || KEY[i] != KEY[n - 1]) KEY[n++] = KEY[i];
    KEY.n = n; for (int i = 0; i <= n; i++) FIRST.push(0);
    for (int i = 0; i < SEG.n; i++) cells(SEG[i], [&](u32 k) { FIRST[cell_of(k) + 1]++; });
    for (int i = 0; i < n; i++) FIRST[i + 1] += FIRST[i];
    Vec<int> at; for (int i = 0; i < n; i++) at.push(FIRST[i]);
    for (int i = 0; i < FIRST[n]; i++) LIST.push(0);
    for (int i = 0; i < SEG.n; i++) cells(SEG[i], [&](u32 k) { LIST[at[cell_of(k)]++] = i; });
    at.release();
}
int stream_segs(const StreamSeg** out) { lay(); *out = SEG.d; return SEG.n; }
int stream_cell(double x, double z, const int** list) { lay(); const int c = cell_of(key_of((int)m_floor(x / CELL), (int)m_floor(z / CELL))); if (c < 0) return 0; *list = LIST.d + FIRST[c]; return FIRST[c + 1] - FIRST[c]; }
bool stream_in(double x0, double z0, double x1, double z1) {
    lay(); const int i0 = (int)m_floor(x0 / CELL), i1 = (int)m_floor(x1 / CELL), j0 = (int)m_floor(z0 / CELL), j1 = (int)m_floor(z1 / CELL);
    for (int i = i0; i <= i1; i++) for (int j = j0; j <= j1; j++) if (cell_of(key_of(i, j)) >= 0) return true;
    return false;
}
// (the banks by the same squares: in each, those that come near it)
static Vec<StreamBank> BANK; static Vec<int> BFIRST, BLIST;
void stream_banks_are(const StreamBank* b, int n) {
    lay(); BANK.n = BFIRST.n = BLIST.n = 0; for (int i = 0; i < n; i++) BANK.push(b[i]);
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
            double w, h; const double d = stream_foot(SEG[l[k]], x, z, w, h) - r; if (d >= STREAM_REACH || stream_allows(m_max(d, 0), w, h) >= top) continue;
            bool had = false; for (int e = 0; e < n && !had; e++) had = list[e] == l[k]; if (!had) list[n++] = l[k];
        }
    }
    return n;
}
double stream_cut(double x, double z, double y, double* most, const int* only, int n) {
    if (most) *most = 1e9;
    lay(); const int c = cell_of(key_of((int)m_floor(x / CELL), (int)m_floor(z / CELL))); if (c < 0) return y; double to = 1e9;
    for (int i = only ? 0 : FIRST[c]; i < (only ? n : FIRST[c + 1]); i++) { double w, h; const double d = stream_foot(SEG[only ? only[i] : LIST[i]], x, z, w, h); if (d < STREAM_REACH) to = m_min(to, stream_allows(d, w, h)); }
    if (most) *most = to;
    to = m_min(to, y); if (to < y && BFIRST.n) for (int i = BFIRST[c]; i < BFIRST[c + 1]; i++) to = m_max(to, m_min(y, stream_bank(BANK[BLIST[i]], x, z)));
    return to;
}
bool stream_at(double x, double z, double reach, double& off, double& level, double& half) {
    const int* l; const int n = stream_cell(x, z, &l); off = 1e9;
    for (int i = 0; i < n; i++) { double w, h; const double d = stream_foot(SEG[l[i]], x, z, w, h); if (d - h < off) { off = d - h; level = w; half = h; } }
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
    for (int i = 0; i < SEG.n; i++) {
        const StreamSeg& g = SEG[i]; const double mx = (g.ax + g.bx) / 2, mz = (g.az + g.bz) / 2; if (mx < x0 || mx >= x1 || mz < z0 || mz >= z1) continue;
        const u32 a = at(g.ax - g.anx, g.ay, g.az - g.anz), b = at(g.ax + g.anx, g.ay, g.az + g.anz), d = at(g.bx - g.bnx, g.by, g.bz - g.bnz), e = at(g.bx + g.bnx, g.by, g.bz + g.bnz);
        mb.tri(a, b, e); mb.tri(a, e, d);
    }
}
