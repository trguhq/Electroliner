// Where snow lies on a landmark: see snow.h. [The figures are ASSUMED, by eye: the scene's own roofs are white up to house pitches.]
//   - by the slope: whole on what is flat or as steep as a house's roof (37 degrees), nothing from 60 degrees: a spire and a steep church roof are bare
//   - by the height: whole up to 40 m, a fifth of it from 90 m up, where the wind takes it: a skyscraper's top stays dark
//   - by the breadth: a face, with what joins it at the same corners, has to be 60 cm across to be white, and is bare under 20 cm: sills, bands and
//     mouldings do not turn a front into stripes, a coping gets a little; but a rib or a seam that lies on a roof is as white as the roof
//   - not under cover: a porch's floor, a grandstand under its roof
//   - not on water, lit glass or lamps; half on paving by the ground, which is walked on
#include "snow.h"
static inline double smooth(double a, double b, double x) { const double t = m_clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static inline u32 mixed(u32 a, u32 b) { u32 h = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u; h ^= h >> 15; h *= 2654435761u; return h ^ (h >> 13); }
void snow_marks(MeshBuilder& mb, int first) {
    const int nv = mb.v.n, nt = mb.io.n / 3; if (nt <= first) return;
    auto up_y = [&](int i) { const Vertex& v = mb.v[i]; if (v.n[1] < 0.5f || v.n[0] >= HALO_MARK) return 0.0; const double l = m_sqrt((double)v.n[0] * v.n[0] + (double)v.n[1] * v.n[1] + (double)v.n[2] * v.n[2]); return l > 0.98 && l < 1.02 ? v.n[1] / l : 0.0; };
    Vec<int> tri; for (int t = first; t < nt; t++) { bool up = true; for (int c = 0; c < 3 && up; c++) up = up_y((int)mb.io[t * 3 + c]) > 0.5; if (up) tri.push(t); }
    if (!tri.n) { tri.release(); return; }
    // corners at one place are one corner (to a centimetre), whichever face made them; and faces that share one belong together
    int cap = 64; while (cap < tri.n * 8) cap *= 2;
    Vec<int> slot, id, rep, root; slot.reserve(cap); for (int i = 0; i < cap; i++) slot.d[i] = -1;
    id.reserve(nv); memset(id.d, 0xff, sizeof(int) * (usize)nv);      // each vertex's corner, -1: not one of them
    auto key = [&](int i, int* k) { for (int c = 0; c < 3; c++) k[c] = (int)m_floor(mb.v[i].p[c] * 100.0 + 0.5); };
    auto corner = [&](int i) {
        if (id.d[i] >= 0) return id.d[i];
        int k[3]; key(i, k); u32 h = mixed(mixed((u32)k[0], (u32)k[1]), (u32)k[2]) & (u32)(cap - 1);
        for (;; h = (h + 1) & (u32)(cap - 1)) {
            const int r = slot.d[h]; if (r < 0) { slot.d[h] = rep.n; rep.push(i); root.push(root.n); return id.d[i] = rep.n - 1; }
            int q[3]; key(rep[r], q); if (q[0] == k[0] && q[1] == k[1] && q[2] == k[2]) return id.d[i] = r;
        }
    };
    auto top = [&](int a) { while (root[a] != a) { root[a] = root[root[a]]; a = root[a]; } return a; };
    for (int j = 0; j < tri.n; j++) { int c[3]; for (int k = 0; k < 3; k++) c[k] = corner((int)mb.io[tri[j] * 3 + k]); root[top(c[1])] = top(c[0]); root[top(c[2])] = top(c[0]); }
    // how broad each lies: twice its area over the length of its edge (a square's half side, a strip's breadth)
    const int nc = rep.n; Vec<double> area, edge, covered, laid, seen; area.reserve(nc); edge.reserve(nc); covered.reserve(nc); laid.reserve(nc); seen.reserve(nc);
    for (int i = 0; i < nc; i++) { area.d[i] = edge.d[i] = 0; covered.d[i] = laid.d[i] = seen.d[i] = 0; }
    struct Edge { int a, b, n; }; Vec<Edge> ed; ed.reserve(cap); for (int i = 0; i < cap; i++) ed.d[i].n = 0;
    auto at = [&](int c) { const float* p = mb.v[rep[c]].p; return V3{p[0], p[1], p[2]}; };
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (int j = 0; j < tri.n; j++) {
        int c[3]; for (int k = 0; k < 3; k++) c[k] = id.d[mb.io[tri[j] * 3 + k]];
        const V3 a = at(c[0]), b = at(c[1]), d = at(c[2]); area.d[top(c[0])] += length(cross(b - a, d - a)) * 0.5;
        for (int k = 0; k < 3; k++) { const V3 p = at(c[k]); lo[0] = m_min(lo[0], p.x); hi[0] = m_max(hi[0], p.x); lo[1] = m_min(lo[1], p.z); hi[1] = m_max(hi[1], p.z); }
        for (int k = 0; k < 3; k++) {
            const int p = c[k] < c[(k + 1) % 3] ? c[k] : c[(k + 1) % 3], q = c[k] + c[(k + 1) % 3] - p; if (p == q) continue;
            for (u32 h = mixed((u32)p, (u32)q) & (u32)(cap - 1);; h = (h + 1) & (u32)(cap - 1)) { Edge& e = ed.d[h]; if (!e.n) { e = {p, q, 1}; break; } if (e.a == p && e.b == q) { e.n++; break; } }
        }
    }
    for (int i = 0; i < cap; i++) if (ed.d[i].n == 1) edge.d[top(ed.d[i].a)] += length(at(ed.d[i].a) - at(ed.d[i].b));
    auto breadth = [&](int r) { return edge.d[r] > 1e-6 ? 2 * area.d[r] / edge.d[r] : 0.0; };
    // what has a roof over it, or lies on one: the faces broad enough to be one, in a grid over the plan; a face with four fifths of it under one is
    // under cover, one that lies with half of it within 35 cm over one belongs to it
    const double cell = m_max(3.0, m_max(hi[0] - lo[0], hi[1] - lo[1]) / 60); const int nx = (int)((hi[0] - lo[0]) / cell) + 1, nz = (int)((hi[1] - lo[1]) / cell) + 1;
    Vec<int> head, next, roof; head.reserve(nx * nz); for (int i = 0; i < nx * nz; i++) head.d[i] = -1;
    auto cells = [&](int t, int* q) { double a[4] = {1e30, 1e30, -1e30, -1e30}; for (int k = 0; k < 3; k++) { const float* p = mb.v[(int)mb.io[t * 3 + k]].p; a[0] = m_min(a[0], p[0]); a[1] = m_min(a[1], p[2]); a[2] = m_max(a[2], p[0]); a[3] = m_max(a[3], p[2]); } for (int k = 0; k < 4; k++) { q[k] = (int)((a[k] - lo[k & 1]) / cell); const int most = (k & 1 ? nz : nx) - 1; if (q[k] > most) q[k] = most; if (q[k] < 0) q[k] = 0; } };
    for (int j = 0; j < tri.n; j++) {
        const int r = top(id.d[mb.io[tri[j] * 3]]); if (breadth(r) < 0.6 || area.d[r] < 2) continue;
        int q[4]; cells(tri[j], q); for (int z = q[1]; z <= q[3]; z++) for (int x = q[0]; x <= q[2]; x++) { next.push(head.d[z * nx + x]); roof.push(tri[j]); head.d[z * nx + x] = next.n - 1; }
    }
    for (int j = 0; j < tri.n; j++) {
        const int r = top(id.d[mb.io[tri[j] * 3]]); const float* q[3]; for (int k = 0; k < 3; k++) q[k] = mb.v[(int)mb.io[tri[j] * 3 + k]].p;
        const double size = length(cross(V3{q[1][0] - q[0][0], q[1][1] - q[0][1], q[1][2] - q[0][2]}, V3{q[2][0] - q[0][0], q[2][1] - q[0][1], q[2][2] - q[0][2]})) * 0.5;
        const int n = size > 60 ? 5 : size > 6 ? 3 : 1; const double each = size / (n * (n + 1) / 2);      // (looked at in 1, 6 or 15 places)
        for (int a = 0; a < n; a++) for (int b = 0; a + b < n; b++) {
            const double wa = (a + 1.0 / 3) / n, wb = (b + 1.0 / 3) / n, wc = 1 - wa - wb; double m[3]; for (int c = 0; c < 3; c++) m[c] = q[0][c] * wa + q[1][c] * wb + q[2][c] * wc;
            bool roofed = false, lies = false; seen.d[r] += each;
            const int cx = (int)((m[0] - lo[0]) / cell), cz = (int)((m[2] - lo[1]) / cell); if (cx < 0 || cz < 0 || cx >= nx || cz >= nz) continue;
            for (int e = head.d[cz * nx + cx]; e >= 0 && !roofed; e = next[e]) {
                const float *a = mb.v[(int)mb.io[roof[e] * 3]].p, *b = mb.v[(int)mb.io[roof[e] * 3 + 1]].p, *c = mb.v[(int)mb.io[roof[e] * 3 + 2]].p;
                if (roof[e] == tri[j] || m_max(a[1], m_max(b[1], c[1])) < m[1] - 0.35) continue;
                const double d1 = (b[0] - a[0]) * (m[2] - a[2]) - (b[2] - a[2]) * (m[0] - a[0]), d2 = (c[0] - b[0]) * (m[2] - b[2]) - (c[2] - b[2]) * (m[0] - b[0]), d3 = (a[0] - c[0]) * (m[2] - c[2]) - (a[2] - c[2]) * (m[0] - c[0]);
                if (!((d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0)) || m_abs(d1 + d2 + d3) < 1e-9) continue;
                const double over = (d2 * a[1] + d3 * b[1] + d1 * c[1]) / (d1 + d2 + d3) - m[1];      // (how far that face passes over it, or under)
                if (over > 1.2) roofed = true; else if (over <= 0 && over > -0.35) lies = true;
            }
            if (roofed) covered.d[r] += each;
            if (lies) laid.d[r] += each;
        }
    }
    for (int i = 0; i < nv; i++) {
        if (id.d[i] < 0) continue;
        Vertex& v = mb.v[i]; const int r = top(id.d[i]), hiC = v.c[0] > v.c[1] ? (v.c[0] > v.c[2] ? v.c[0] : v.c[2]) : (v.c[1] > v.c[2] ? v.c[1] : v.c[2]), loC = v.c[0] < v.c[1] ? (v.c[0] < v.c[2] ? v.c[0] : v.c[2]) : (v.c[1] < v.c[2] ? v.c[1] : v.c[2]);
        if (v.c[3] != 255 || covered.d[r] > 0.8 * seen.d[r] || (v.c[2] > 1.6 * v.c[0] && v.c[2] > v.c[1] && v.c[2] > 50)) continue;
        const double paved = v.p[1] < 0.6 && hiC - loC < 34 ? 0.5 : 1.0, share = smooth(0.50, 0.80, up_y(i)) * (1 - 0.8 * smooth(40, 90, v.p[1])) * (laid.d[r] > 0.5 * seen.d[r] ? 1.0 : smooth(0.20, 0.60, breadth(r))) * paved;
        const int mark = (int)(share * 4 + 0.5); if (mark < 1) continue;
        for (int c = 0; c < 3; c++) v.n[c] = (float)(v.n[c] * ((32 + SNOW_MARK + mark) * 4 / 127.0));
    }
    tri.release(); slot.release(); id.release(); rep.release(); root.release(); area.release(); edge.release(); covered.release(); laid.release(); seen.release(); ed.release(); head.release(); next.release(); roof.release();
}
