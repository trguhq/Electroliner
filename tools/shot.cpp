// Render views of the running simulator to PNG files with the software backend.
// usage: shot <outdir>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <stdlib.h>
#include "../src/sim.h"
#include "../src/limits.h"
#include "../src/freight.h"
#include "../src/freight_run.h"
#include "../src/freight_move.h"
#include "../src/line.h"
#include "../src/gfx_soft.h"
#include "../src/farm.h"
#include "png.h"

// `shot DIR [ONLY]`: with ONLY, just the views whose names contain one of its comma-separated parts
static const char* ONLY = nullptr;
static bool skip(const char* name) {
    if (!ONLY || !*ONLY) return false;
    for (const char* p = ONLY; *p;) {
        const char* e = p; while (*e && *e != ',') e++;
        for (const char* q = name; *q; q++) { int k = 0; while (p + k < e && q[k] == p[k]) k++; if (p + k == e) return false; }
        p = *e ? e + 1 : e;
    }
    return true;
}
// ---- the water's audit (WATERAUDIT=file.csv; tools/water_audit.py runs it and names the bodies) ----
// For every water body the scene holds (its areas of kind 2), against its mapped outline, on squares 2 m by 2 m seen from
// straight above, the highest of the ground and the water's surface as the world builds them (world_audit: every section's
// strip and water, every tile of far ground within reach): the ground showing inside the outline (dry land in the water),
// the water's surface outside it within 40 m (and how much of that lies where the ground everything stands on is more than
// half a metre above it: land that was sunk to be flooded), ground that carries a water colour, the dry ground outside
// that is drawn more than half a metre under the ground everything stands on, and the largest single patch of dry land
// inside and of water outside. Squares that nothing was built over (out of the tiles' reach) are not counted.
// The check of the farm land's ground (src/fields.h). Every section's strip and every tile beside a stretch of the line is laid twice, whole and
// cut along the fields' edges, and of each mesh is found: its area on the plan; the triangles that lie the wrong way up; and the edges that only one
// triangle has. A mesh cut without a gap, an overlap or a point standing on another's edge has the same area as the whole one, none the wrong way
// up, and edges to itself only round its outside, as long as the whole one's. Then the points the cutting made on the line between two sections:
// each must be the other section's too. And the rows of the crops: of the pieces along one line none may lie over another.
#include <map>
#include <set>
#include <vector>
#include <algorithm>
#include "../src/fields.h"
#include "../src/kit.h"
#include "../src/far_city.h"
extern const FieldRec FIELDS[];
namespace fc {
struct Pt { float x, y, z; bool operator<(const Pt& o) const { return x != o.x ? x < o.x : y != o.y ? y < o.y : z < o.z; } };
struct Mesh3 { int kind, which; double area = 0, upA = 0, downA = 0; long tris = 0, up = 0, down = 0, slim = 0; std::map<std::pair<Pt, Pt>, int> open; std::map<Pt, Col> tone; };
static std::vector<Mesh3> M; static V3 O;
static void mesh(int kind, int which) { Mesh3 m; m.kind = kind; m.which = which; M.push_back(m); }
static std::map<std::pair<int, int>, std::vector<V3>> GROUND;      // the points of the cut ground beside the track, by place
static void tri(V3 a, V3 b, V3 c, Col ca, Col cb, Col cc, int kind) {
    if (kind) return;
    if (WORLD_AUDIT_ROWS && M.back().kind == 0) for (const V3& p : {a, b, c}) { auto& g = GROUND[{(int)floor(p.x * 4), (int)floor(p.z * 4)}]; bool have = false; for (const V3& q : g) have = have || (fabs(q.x - p.x) < 1e-4 && fabs(q.z - p.z) < 1e-4 && fabs(q.y - p.y) < 1e-4); if (!have) g.push_back(p); }
    Mesh3& m = M.back(); const double A = ((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x)) / 2; m.area += fabs(A); m.tris++; (A > 0 ? m.upA : m.downA) += fabs(A); if (A > 2e-3) m.up++; else if (A < -2e-3) m.down++;      // (a sliver finer than the figures are kept to can fall either way)
    const double l = fmax(hypot(b.x - a.x, b.z - a.z), fmax(hypot(c.x - b.x, c.z - b.z), hypot(a.x - c.x, a.z - c.z))); if (fabs(A) * 2 / (l * l + 1e-12) < 1e-4) m.slim++;
    auto P = [&](V3 p) { return Pt{(float)(p.x - O.x), (float)(p.y - O.y), (float)(p.z - O.z)}; }; const Pt q[3] = {P(a), P(b), P(c)};
    if (!WORLD_AUDIT_ROWS && m.kind == 0) { m.tone[q[0]] = ca; m.tone[q[1]] = cb; m.tone[q[2]] = cc; }
    for (int k = 0; k < 3; k++) { const Pt &u = q[k], &v = q[(k + 1) % 3]; auto back = m.open.find({v, u}); if (back != m.open.end()) { if (--back->second == 0) m.open.erase(back); } else m.open[{u, v}]++; }
}
struct Row { int dir; double off, a, b; }; static std::vector<Row> R; static long NV = 0, SHOCKS = 0;
// oats and hay (field_stand): every edge of the cover joins another piece of it, or a side (its own, or a higher neighbour's), or lies where it has
// sunk into the ground or where the next section goes on; no edge has three pieces; no side stands through the railroad's fence
static const World* AT = nullptr; static struct { long covers, sides, open, thrice, fence, joins, sunk; double area, worst; } ST; struct Loose { V3 a, b; int of; }; static std::vector<Loose> LOOSE; static int STAND_NO = 0;
static double over_ground(V3 p) { double best = 1e9; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { auto f = GROUND.find({(int)floor(p.x * 4) + i, (int)floor(p.z * 4) + j}); if (f != GROUND.end()) for (const V3& q : f->second) if (fabs(q.x - p.x) < 0.003 && fabs(q.z - p.z) < 0.003) best = fmin(best, p.y - q.y); } return best; }
static void stand(const MeshBuilder& mb, V3 at) {
    std::map<std::pair<int, int>, std::vector<int>> cell; std::vector<V3> pts; std::map<std::pair<int, int>, int> tops, walls3; std::map<std::pair<int, int>, double> walls; std::map<std::pair<int, int>, std::vector<int>> flat; std::vector<V3> plan;
    auto id = [](std::map<std::pair<int, int>, std::vector<int>>& c, std::vector<V3>& v, V3 p, bool level) { const int i = (int)floor(p.x * 50), j = (int)floor(p.z * 50); for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { auto f = c.find({i + a, j + b}); if (f != c.end()) for (int k : f->second) if (fabs(v[(size_t)k].x - p.x) < 0.001 && fabs(v[(size_t)k].z - p.z) < 0.001 && (level || fabs(v[(size_t)k].y - p.y) < 0.001)) return k; } v.push_back(p); c[{i, j}].push_back((int)v.size() - 1); return (int)v.size() - 1; };
    auto key = [](int a, int b) { return std::make_pair(a < b ? a : b, a < b ? b : a); };
    auto P = [&](u32 k) { const float* p = mb.v.d[k].p; return V3{p[0], p[1], p[2]}; };
    for (int t = 0; t + 2 < mb.io.n; t += 3) {
        const V3 a = P(mb.io.d[t]), b = P(mb.io.d[t + 1]), c = P(mb.io.d[t + 2]); auto same = [](V3 p, V3 q) { return p.x == q.x && p.z == q.z; };
        if (same(b, c) || same(a, c) || same(a, b)) {                   // a side: (foot, foot, top), then (foot, top, top)
            ST.sides++; const V3 u = a, v = same(b, c) ? b : V3{b.x, a.y, b.z}; const int i = id(flat, plan, u, true), j = id(flat, plan, v, true); double& h = walls[key(i, j)]; h = fmax(h, fmax(a.y, fmax(b.y, c.y)) + 1e3);
            double sg, lat; route_locate(*AT->route, a.x + at.x, a.z + at.z, sg, lat); const double w = fields_railroad(sg, lat > 0 ? 1 : -1); if (w > 0 && fabs(lat) < 60) { ST.worst = fmin(ST.worst, fabs(lat) - w); if (fabs(lat) < w + 0.05) ST.fence++; }
            continue;
        }
        ST.covers++; ST.area += fabs((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x)) / 2; const int q[3] = {id(cell, pts, a, false), id(cell, pts, b, false), id(cell, pts, c, false)};
        if (q[0] != q[1] && q[1] != q[2] && q[2] != q[0]) for (int k = 0; k < 3; k++) tops[key(q[k], q[(k + 1) % 3])]++;      // (one less than a millimetre wide is only a line: its neighbours meet across it)
    }
    for (auto& e : tops) {
        if (e.second > 2 && ST.thrice++ < 4) { const V3 a = pts[(size_t)e.first.first], b = pts[(size_t)e.first.second]; double s0, l0; route_locate(*AT->route, a.x + at.x, a.z + at.z, s0, l0); printf("  %d PIECES at one edge: s %.1f lat %.1f, %.4f m long\n", e.second, s0, l0, hypot(a.x - b.x, a.z - b.z)); }
        if (e.second != 1) continue;
        const V3 a = pts[(size_t)e.first.first], b = pts[(size_t)e.first.second]; if (over_ground(a + at) < 0.006 && over_ground(b + at) < 0.006) { ST.sunk++; continue; }      // (in the ground: field_stand)
        const int i = id(flat, plan, a, true), j = id(flat, plan, b, true); auto w = walls.find(key(i, j)); if (w != walls.end() && w->second - 1e3 > fmax(a.y, b.y) - 0.02) continue;
        LOOSE.push_back({a + at, b + at, STAND_NO});                     // (it must meet its like in the next section: joins())
    }
}
static void joins(double a, double b) {                                  // the open edges that are left, each against its like in the section before or after
    std::vector<char> met(LOOSE.size(), 0); std::map<int, std::pair<size_t, size_t>> of; for (size_t i = 0; i < LOOSE.size(); i++) { auto& r = of[LOOSE[i].of]; if (!r.second) r.first = i; r.second = i + 1; }
    auto near = [](V3 p, V3 q) { return fabs(p.x - q.x) < 0.004 && fabs(p.y - q.y) < 0.004 && fabs(p.z - q.z) < 0.004; };
    for (size_t i = 0; i < LOOSE.size(); i++) { if (met[i]) continue; auto r = of.find(LOOSE[i].of + 1); if (r == of.end()) continue; for (size_t j = r->second.first; j < r->second.second; j++) if (!met[j] && ((near(LOOSE[i].a, LOOSE[j].a) && near(LOOSE[i].b, LOOSE[j].b)) || (near(LOOSE[i].a, LOOSE[j].b) && near(LOOSE[i].b, LOOSE[j].a)))) { met[i] = met[j] = 1; ST.joins++; break; } }
    for (size_t i = 0; i < LOOSE.size(); i++) if (!met[i]) {
        double s0, l0, s1, l1; route_locate(*AT->route, LOOSE[i].a.x, LOOSE[i].a.z, s0, l0); route_locate(*AT->route, LOOSE[i].b.x, LOOSE[i].b.z, s1, l1); if (fmin(s0, s1) < a + 30 || fmax(s0, s1) > b - 30) continue;      // (the ends of the stretch looked at)
        if (ST.open++ < 8) printf("  OPEN side of a stand: s %.1f lat %.1f to s %.1f lat %.1f, %.3f and %.3f m over the ground\n", s0, l0, s1, l1, over_ground(LOOSE[i].a), over_ground(LOOSE[i].b));
    }
}
static void rows(const MeshBuilder& mb, V3 at, bool stands) {
    if (stands) { STAND_NO++; stand(mb, at); return; }
    NV += mb.v.n;
    for (int i = 0; i + 5 < mb.v.n; i += 6) {
        if (mb.v.d[i + 1].n[1] < 0.9999f || mb.v.d[i + 4].n[1] < 0.9999f) { i += 7; SHOCKS++; continue; }      // (a shock of oats or corn: its thirteen points)
        const float *p = mb.v.d[i + 1].p, *q = mb.v.d[i + 4].p; const double x0 = p[0] + at.x, z0 = p[2] + at.z, x1 = q[0] + at.x, z1 = q[2] + at.z, l = hypot(x1 - x0, z1 - z0); double dx = (x1 - x0) / l, dz = (z1 - z0) / l; const int d = fabs(dx) > fabs(dz);
        if (d ? dx < 0 : dz < 0) { dx = -dx; dz = -dz; }
        const int turn = FIELDS[field_at((x0 + x1) / 2, (z0 + z1) / 2)].turn; const double th = turn * 3.14159265358979 / 3600, ux = d ? cos(th) : -sin(th), uz = d ? sin(th) : cos(th), s0 = x0 * ux + z0 * uz, s1 = x1 * ux + z1 * uz; R.push_back(Row{d + 2 * turn, -x0 * uz + z0 * ux, fmin(s0, s1), fmax(s0, s1)});
    }
}
static int run(Sim& s) {
    AT = &s.world; ST.worst = 1e9;
    double a = 131900, b = 136800, doy = 157; sscanf(getenv("FIELDCHECK"), "%lf,%lf,%lf", &a, &b, &doy); world_set_season(s.world, season_of((int)doy)); world_requality(s.world);
    O = route_frame(*s.world.route, (a + b) / 2).p; O.x = floor(O.x / 25) * 25; O.y = floor(O.y); O.z = floor(O.z / 25) * 25;
    std::vector<Mesh3> W; double ms[2]; WORLD_AUDIT_TRI = tri; WORLD_AUDIT_MESH = mesh;
    for (int cut = 0; cut < 2; cut++) { FIELDS_OFF = !cut; WORLD_AUDIT_ROWS = cut ? rows : nullptr; M.clear(); const clock_t t = clock(); world_audit(s.world, a, b); ms[cut] = (double)(clock() - t) * 1000 / CLOCKS_PER_SEC; if (!cut) W = M; }
    WORLD_AUDIT_TRI = nullptr; WORLD_AUDIT_MESH = nullptr; WORLD_AUDIT_ROWS = nullptr;
    long bad = 0; double worstA = 0, worstE = 0;
    for (int kind = 0; kind < 2; kind++) {
        long n = 0, t0 = 0, t1 = 0, turned = 0, slim0 = 0, slim1 = 0; double A0 = 0, A1 = 0, E0 = 0, E1 = 0;
        for (size_t i = 0; i < M.size(); i++) {
            const Mesh3 &w = W[i], &c = M[i]; if (c.kind != kind) continue;
            auto len = [](const Mesh3& m) { double l = 0; for (auto& e : m.open) l += e.second * hypot(e.first.first.x - e.first.second.x, e.first.first.z - e.first.second.z); return l; };
            const double e0 = len(w), e1 = len(c); const long tw = std::min(w.up, w.down), tc = std::min(c.up, c.down); n++; t0 += w.tris; t1 += c.tris; A0 += w.area; A1 += c.area; E0 += e0; E1 += e1; turned += tc - tw; slim0 += w.slim; slim1 += c.slim;
            worstA = fmax(worstA, fabs(w.area - c.area)); worstE = fmax(worstE, fabs(e0 - e1));
            const double fold = fabs(fmin(w.upA, w.downA) - fmin(c.upA, c.downA));      // (ground folded over before it is cut, by a bridge's wall, is so after: the same area of it)
            if (fabs(w.area - c.area) > 0.02 || fabs(e0 - e1) > 0.05 || fold > 0.02) { if (bad < 12) printf("  FAULT %s %d: area %.4f -> %.4f, open edges %.3f -> %.3f m, wrong way up %ld -> %ld\n", kind ? "tile" : "section", c.which, w.area, c.area, e0, e1, tw, tc);
                if (bad < 12) { int n = 0; auto rim = [&](const Pt& p, const Pt& q) { for (auto& e : w.open) { const Pt &a = e.first.first, &b = e.first.second; const double l = hypot(b.x - a.x, b.z - a.z); auto on = [&](const Pt& r) { return fabs((b.x - a.x) * (r.z - a.z) - (b.z - a.z) * (r.x - a.x)) < 0.01 * l && hypot(r.x - a.x, r.z - a.z) < l + 0.01 && hypot(r.x - b.x, r.z - b.z) < l + 0.01; }; if (on(p) && on(q)) return true; } return false; };      // (not the pieces of the mesh's own rim)
                    for (auto& e : c.open) if (!rim(e.first.first, e.first.second) && hypot(e.first.first.x - e.first.second.x, e.first.first.z - e.first.second.z) > 0.01 && n++ < 8) printf("    an edge of its own: (%.2f, %.2f) to (%.2f, %.2f)\n", e.first.first.x + O.x, e.first.first.z + O.z, e.first.second.x + O.x, e.first.second.z + O.z); }
                bad++; }
        }
        printf("%s %ld: triangles %ld -> %ld; area %.3f -> %.3f sq m; open edges %.2f -> %.2f m; wrong way up %+ld; slivers %ld -> %ld\n", kind ? "tiles" : "sections", n, t0, t1, A0, A1, E0, E1, turned, slim0, slim1);
    }
    printf("the worst single mesh: area out by %.5f sq m, open edges by %.4f m; faulty meshes: %ld\n", worstA, worstE, bad);
    // the points on the edges between sections
    std::map<std::pair<int, int>, std::vector<std::pair<Pt, int>>> at; for (const Mesh3& m : M) if (m.kind == 0) for (auto& e : m.open) for (const Pt& p : {e.first.first, e.first.second}) at[{(int)floor(p.x), (int)floor(p.z)}].push_back({p, m.which});
    std::map<Pt, int> had; for (const Mesh3& m : W) if (m.kind == 0) for (auto& e : m.open) { had[e.first.first] = 1; had[e.first.second] = 1; }
    long made = 0, alone = 0; double off = 0;
    // the uncut ground on the lines between sections: the two sections' own heights at the same place
    { std::map<std::pair<int, int>, std::vector<std::pair<Pt, int>>> near; for (const Mesh3& m : W) if (m.kind == 0) for (auto& e : m.open) near[{(int)floor(e.first.first.x * 4), (int)floor(e.first.first.z * 4)}].push_back({e.first.first, m.which});
      long steps = 0; double worst = 0; std::map<int, double> at; for (auto& c : near) for (auto& p : c.second) for (auto& q : c.second) if (q.second == p.second + 1 && fabs(p.first.x - q.first.x) < 0.01 && fabs(p.first.z - q.first.z) < 0.01 && fabs(p.first.y - q.first.y) > 0.01) { steps++; worst = fmax(worst, fabs(p.first.y - q.first.y)); at[q.second] = fmax(at[q.second], fabs(p.first.y - q.first.y)); }
      printf("steps in the uncut ground between two sections: %ld points on %zu lines, %.3f m at most:", steps, at.size(), worst); for (auto& a : at) printf(" %.2f mi %.2f", a.first * SECTION_LEN / 1609.344, a.second); printf("\n"); }
    // and the two sections' colours there
    { std::map<int, const Mesh3*> of; for (const Mesh3& m : W) if (m.kind == 0) of[m.which] = &m;
      long seams = 0, points = 0; std::map<int, std::pair<int, double>> at; for (auto& o : of) { auto n = of.find(o.first + 1); if (n == of.end()) continue; std::map<std::pair<int, int>, std::vector<std::pair<Pt, Col>>> near; for (auto& e : o.second->open) near[{(int)floor(e.first.first.x * 4), (int)floor(e.first.first.z * 4)}].push_back({e.first.first, o.second->tone.at(e.first.first)});
          int worst = 0; double where = 0; for (auto& e : n->second->open) { const Pt q = e.first.first; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { auto f = near.find({(int)floor(q.x * 4) + i, (int)floor(q.z * 4) + j}); if (f != near.end()) for (auto& p : f->second) if (fabs(p.first.x - q.x) < 0.01 && fabs(p.first.z - q.z) < 0.01 && fabs(p.first.y - q.y) < 0.01) { points++; const Col a = p.second, b = n->second->tone.at(q); const int d = std::max(abs((int)a.r - b.r), std::max(abs((int)a.g - b.g), abs((int)a.b - b.b))); if (d > worst) { worst = d; double sg, lat; route_locate(*s.world.route, q.x + O.x, q.z + O.z, sg, lat); where = lat; } } } }
          if (worst > 10) { seams++; at[n->first] = {worst, where}; } }
      printf("colours on the lines between sections: %ld points, %ld lines where they part by more than 10 of 255:", points, seams); for (auto& a : at) printf(" %.2f mi %d (%.0f m)", a.first * SECTION_LEN / 1609.344, a.second.first, a.second.second); printf("\n"); }
    for (const Mesh3& m : M) if (m.kind == 0) for (auto& e : m.open) {
        const Pt p = e.first.first; if (had.count(p)) continue;
        double sg, lat; route_locate(*s.world.route, p.x + O.x, p.z + O.z, sg, lat); if (fabs(lat) > STRIP_HALF - 0.5) continue;      // (the strip's outer edge has no neighbour)
        const double r = sg / SECTION_LEN - floor(sg / SECTION_LEN + 0.5); if (fabs(r) * SECTION_LEN > 0.5 || sg < a + 1 || sg > b - 1) continue;
        made++; double best = 1e9; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { auto f = at.find({(int)floor(p.x) + i, (int)floor(p.z) + j}); if (f != at.end()) for (auto& q : f->second) if (q.second != m.which) best = fmin(best, sqrt((q.first.x - p.x) * (q.first.x - p.x) + (q.first.y - p.y) * (q.first.y - p.y) + (q.first.z - p.z) * (q.first.z - p.z))); }
        if (best > 0.002) { if (alone++ < 12) printf("  ALONE by section %d: s %.2f lat %.2f (%.2f, %.2f), the nearest %.4f m off\n", m.which, sg, lat, p.x + O.x, p.z + O.z, best); } else off = fmax(off, best);
    }
    printf("points made on the line between two sections: %ld, without their like in the next: %ld (the rest within %.5f m)\n", made, alone, off);
    // the rows
    std::sort(R.begin(), R.end(), [](const Row& p, const Row& q) { return p.dir != q.dir ? p.dir < q.dir : fabs(p.off - q.off) > 0.004 ? p.off < q.off : p.a < q.a; }); long over = 0; double most = 0, all = 0;
    for (size_t i = 0; i < R.size(); i++) { all += R[i].b - R[i].a; if (i && R[i].dir == R[i - 1].dir && fabs(R[i].off - R[i - 1].off) <= 0.004 && R[i].a < R[i - 1].b - 0.003) { over++; most = fmax(most, R[i - 1].b - R[i].a); } }
    printf("rows: %zu pieces, %.1f km, %ld vertices, and %ld shocks; pieces that lie over another: %ld (by %.3f m at most)\n", R.size(), all / 1000, NV, SHOCKS, over, most);
    joins(a, b); printf("oats and hay: %ld pieces, %.2f ha, %ld side triangles, %ld edges met by the next section's, %ld sunk in the ground; open edges %ld, edges of three pieces %ld; nearest to the railroad's fence %.2f m, through it %ld\n", ST.covers, ST.area / 1e4, ST.sides, ST.joins, ST.sunk, ST.open, ST.thrice, ST.worst, ST.fence);
    printf("cut %ld triangles, left whole within one field %ld; could not be cut: %ld, faces of two fields: %ld, corners cut badly: %ld; area cut %.4f, laid %.4f\n", FIELD_FAULTS.cut, FIELD_FAULTS.whole, FIELD_FAULTS.odd, FIELD_FAULTS.labels, FIELD_FAULTS.ears, FIELD_FAULTS.areaIn, FIELD_FAULTS.areaOut);
    printf("time to lay it all: %.0f ms whole, %.0f ms cut and with its rows (%zu meshes)\n", ms[0], ms[1], M.size());
    return bad || alone || over || ST.open || ST.thrice || ST.fence || FIELD_FAULTS.odd || FIELD_FAULTS.labels || FIELD_FAULTS.ears ? 1 : 0;
}
}
// ---- streets the ground covers ----
// BURIED=s0,s1[,least]: along every street as drawn (two metres at a time), where the ground as drawn stands more than a centimetre above its
// roadway or a walk of its: metres of each, how deep at most, and the streets with `least` metres of it (4) or more
namespace rb {
struct Tri { V3 a, b, c; }; static std::map<std::pair<int, int>, std::vector<Tri>> G;
static void mesh(int, int) {}
static bool WATER_TOO = false;
static void tri(V3 a, V3 b, V3 c, Col, Col, Col, int kind) {
    if (kind && !(WATER_TOO && kind == 1)) return;
    const int x0 = (int)floor(fmin(a.x, fmin(b.x, c.x)) / 16), x1 = (int)floor(fmax(a.x, fmax(b.x, c.x)) / 16), z0 = (int)floor(fmin(a.z, fmin(b.z, c.z)) / 16), z1 = (int)floor(fmax(a.z, fmax(b.z, c.z)) / 16);
    for (int i = x0; i <= x1; i++) for (int j = z0; j <= z1; j++) G[{i, j}].push_back({a, b, c});
}
static double ground(double x, double z) {
    double y = -1e9; auto f = G.find({(int)floor(x / 16), (int)floor(z / 16)}); if (f == G.end()) return y;
    for (const Tri& t : f->second) {
        const double d = (t.b.z - t.c.z) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.z - t.c.z); if (fabs(d) < 1e-9) continue;
        const double u = ((t.b.z - t.c.z) * (x - t.c.x) + (t.c.x - t.b.x) * (z - t.c.z)) / d, v = ((t.c.z - t.a.z) * (x - t.c.x) + (t.a.x - t.c.x) * (z - t.c.z)) / d;
        if (u >= -1e-6 && v >= -1e-6 && u + v <= 1 + 1e-6) y = fmax(y, u * t.a.y + v * t.b.y + (1 - u - v) * t.c.y);
    }
    return y;
}
// SWITCHES=a,b: what stands at each switch from a to b metres along the line (src/world.cpp, switch_find): a row a stand, and how many of each form
static const RouteData* SW_RD = nullptr; static int SW_N[8]; static bool SW_TELL = true;
static void switch_seen(V3 at, int form, bool ind, int end) {
    static const char* nm[8] = {"none", "high stand", "low stand", "ground throw", "machine", "crank", "", ""};
    double ss, ll; route_locate(*SW_RD, at.x, at.z, ss, ll); SW_N[form & 7]++; if (ind) SW_N[7]++;
    if (SW_TELL) printf("switch %.3f mi (s %.1f) %+.1f m: %s%s (end %d, x %.1f z %.1f)\n", ss / 1609.344, ss, ll, nm[form & 7], ind ? " with indicator" : "", end, at.x, at.z);
}
static int switches(Sim& s) {
    double a = 0, b = 0; sscanf(getenv("SWITCHES"), "%lf,%lf", &a, &b); SW_RD = s.world.route; SW_TELL = !getenv("SWITCHES_COUNT"); WORLD_SWITCH_SEEN = switch_seen; world_switches(s.world, a, b); WORLD_SWITCH_SEEN = nullptr;
    printf("stands from %.0f to %.0f m: %d high (%d with the indicator), %d low, %d ground throws, %d machines, %d cranks\n", a, b, SW_N[1], SW_N[7], SW_N[2], SW_N[3], SW_N[4], SW_N[5]);
    return 0;
}
// STANDOFF=s0,s1[,least]: how far the ground as asked for (world_stand: what fences, walls, poles and trees are stood on) lies over the ground as drawn, which is cut down to the streets
// and the other tracks: the railroad's fence, post by post; the farms' fences; the walls behind the platforms; the strip itself on a net of 5 m, and the wide ground beyond it on one of 20 m. Each run of `least` metres (0.3) or more is listed
static int standoff(Sim& s) {
    double a = 0, b = 0, least = 0.3; sscanf(getenv("STANDOFF"), "%lf,%lf,%lf", &a, &b, &least); WORLD_AUDIT_TRI = tri; WORLD_AUDIT_MESH = mesh; world_requality(s.world); world_audit(s.world, a, b); WORLD_AUDIT_TRI = nullptr; WORLD_AUDIT_MESH = nullptr;
    const RouteData& rd = *s.world.route; struct Tally { const char* what; long n = 0, up = 0, down = 0; double most = 0, s = 0, lat = 0; } T[12]; { const char* nm[12] = {"the railroad's fence, posts", "the farms' fences, posts", "the platforms' walls, metres", "the strip to 30 m out", "the strip 30 to 60 m out", "the strip 60 to 90 m out", "trees of the strip", "buildings of the strip, walls", "crossings' signals", "power line towers of the strip", "the wide ground, 100 to 900 m out", "trees beyond the strip"}; for (int i = 0; i < 12; i++) T[i].what = nm[i]; }
    auto note = [&](int k, V3 p, double over, const char* name = nullptr) {
        double ss, ll; route_locate(rd, p.x, p.z, ss, ll); if (ss < a || ss >= b) return 0.0; const double g = ground(p.x, p.z); if (g < -1e8) return 0.0; const double d = p.y + over - g; Tally& t = T[k]; t.n++;
        if (d > least) t.up++; if (d < -least) t.down++; if (fabs(d) > fabs(t.most)) { t.most = d; t.s = ss; t.lat = ll; } if (name && fabs(d) > least) printf("%s %.3f mi (s %.1f) %+.1f m: %+.2f\n", name, ss / 1609.344, ss, ll, d); return d; };
    WORLD_STAND_OLD = atoi(getenv("STANDOFF_OLD") ? getenv("STANDOFF_OLD") : "0") != 0; world_stand_ready(s.world, a, b);      /* (STANDOFF_OLD=1: by the land as surveyed, as everything stood up to 0.3.0) */
    auto stood = [&](double x, double z) { return V3{x, world_stand(rd, x, z), z}; };
    const bool tell = getenv("STANDOFF_LIST") != nullptr;
    for (int i = 0; i < NRAIL_FENCE; i++) for (double q = ceil(fmax(RAIL_FENCE[i].s0 * 0.1, a) / 5) * 5; q <= fmin(RAIL_FENCE[i].s1 * 0.1, b); q += 5) { const Frame f = route_frame(rd, q); const V3 p = f.p + f.r * (RAIL_FENCE[i].side * fields_railroad(q, RAIL_FENCE[i].side)); note(0, stood(p.x, p.z), 0, tell ? "rail fence" : nullptr); }
    std::map<int, bool> seen; std::vector<int> el(8192); for (double q = a; q < b; q += SECTION_LEN) { const V3 m = route_frame(rd, q + SECTION_LEN / 2).p; const int n = fences_in(m.x - 450, m.z - 450, m.x + 450, m.z + 450, el.data(), (int)el.size()); for (int i = 0; i < n; i++) seen[el[i]] = true; }
    for (auto& it : seen) { const int e = it.first; FenceRun R[32]; const int n = fence_runs(e, R, 32); for (int r = 0; r < n; r++) { const V3 p0 = {R[r].x0, 0, R[r].z0}, d = V3{R[r].x1, 0, R[r].z1} - p0; const int m = R[r].gate ? 1 : (int)fmax(1, floor(hypot(d.x, d.z) / 5.03 + 0.5)); for (int k = 0; k <= m; k++) { const V3 p = p0 + d * ((double)k / m); double ss, ll; if (fabs(p.x) > 1e8) continue; route_locate(rd, p.x, p.z, ss, ll); if (ss < a || ss >= b || fabs(ll) > 300) continue; note(1, stood(p.x, p.z), 0, tell ? "farm fence" : nullptr); } } }
    const StationPlat* PL = nullptr; const int NP = world_platforms(&PL);
    for (int i = 0; i < NP; i++) { const StationPlat& p = PL[i]; if (p.high || p.s1 < a || p.s0 >= b) continue; for (double q = p.s0 - 8; q <= p.s1 + 8.01; q += 1) { double edge; if (!world_bench(rd, q, p.side, edge)) continue; const Frame f = route_frame(rd, q); const V3 g = f.p + f.r * (edge + p.side * 0.45); const V3 w = stood(g.x, g.z); if (w.y - world_form_level(rd, q) > 0.45) note(2, w, 0, tell ? s.world.scene->stations[p.station].name : nullptr); } }
    const SceneData& sc = *s.world.scene;
    for (int k = (int)(a / SECTION_LEN); k < (int)(b / SECTION_LEN) && k < sc.nsec; k++) {
        for (int i = sc.treeSec[k]; i < sc.treeSec[k + 1]; i++) { double ss, ll; route_locate(rd, sc.trees[i].x, sc.trees[i].z, ss, ll); if (!world_wet(rd, sc.trees[i].x, sc.trees[i].z)) note(fabs(ll) < STRIP_HALF ? 6 : 11, stood(sc.trees[i].x, sc.trees[i].z), 0, tell ? "tree" : nullptr); }
        for (int i = sc.bldSec[k]; i < sc.bldSec[k + 1]; i++) {      /* (a building's walls end 0.3 m under its lowest corner) */
            const SceneBuilding& B = sc.blds[i]; const float* q = sc.bpts + B.first * 2; double lo = 1e9; for (int j = 0; j < B.n; j++) for (int m = 0; m < 3; m++) { const int j2 = (j + 1) % B.n; lo = fmin(lo, world_stand(rd, q[j * 2] + (q[j2 * 2] - q[j * 2]) * m / 3.0, q[j * 2 + 1] + (q[j2 * 2 + 1] - q[j * 2 + 1]) * m / 3.0)); }
            V3 at = {0, 0, 0}; double most = -1e9; for (int j = 0; j < B.n; j++) for (int m = 0; m < 4; m++) { const int j2 = (j + 1) % B.n; const double x = q[j * 2] + (q[j2 * 2] - q[j * 2]) * m / 4.0, z = q[j * 2 + 1] + (q[j2 * 2 + 1] - q[j * 2 + 1]) * m / 4.0, g = ground(x, z); if (g > -1e8 && lo - 0.3 - g > most) { most = lo - 0.3 - g; at = V3{x, lo, z}; } }
            double ss, ll; route_locate(rd, at.x, at.z, ss, ll); if (most > -1e8 && fabs(ll) < STRIP_HALF) note(7, at, -0.3, tell && most > least ? "building" : nullptr);
        }
    }
    for (int i = 0; i < sc.ncross; i++) if (sc.cross[i].s >= a && sc.cross[i].s < b) for (int k = 0; k < 2; k++) { double len; const Placement p = signal_place(rd, sc.cross[i], k, len); note(8, p.o, 0, tell ? "signal" : nullptr); }
    for (int i = 0; i < sc.ntowers; i++) { double ss, ll; route_locate(rd, sc.towers[i].x, sc.towers[i].z, ss, ll); if (ss >= a && ss < b && fabs(ll) < STRIP_HALF) note(9, stood(sc.towers[i].x, sc.towers[i].z), 0, tell ? "tower" : nullptr); }
    for (double q = ceil(a / 5) * 5; q < b; q += 5) for (double l = 5; l <= 90; l += 5) for (int sd = -1; sd <= 1; sd += 2) { const Frame f = route_frame(rd, q); const V3 p = f.p + f.r * (sd * l); note(l <= 30 ? 3 : l <= 60 ? 4 : 5, stood(p.x, p.z), 0); }
    for (double q = ceil(a / 20) * 20; q < b; q += 20) for (double l = 100; l <= 900; l += 20) for (int sd = -1; sd <= 1; sd += 2) { const Frame f = route_frame(rd, q); const V3 p = f.p + f.r * (sd * l); if (!world_wet(rd, p.x, p.z)) note(10, stood(p.x, p.z), 0); }      /* (nothing stands in the water) */
    for (const Tally& t : T) if (t.n) printf("%-32s %8ld, over the ground as drawn by more than %.1f m %6ld, under it %6ld; most %+.2f m at %.3f mi (s %.0f) %+.0f m\n", t.what, t.n, least, t.up, t.down, t.most, t.s / 1609.344, t.s, t.lat);
    return 0;
}
// INWATER=s0,s1: what stands in the water as it is drawn: the scene's trees (as the scene has them: how many are left out for it), houses, stones, towers, parked cars' lots, signals and farm
// buildings, each listed; and world_wet itself against the drawn meshes on a net of 4 m wherever water is drawn (INWATER_LIST=1: every tree too)
static std::map<std::pair<int, int>, std::vector<Tri>> GW;
static void tri_both(V3 a, V3 b, V3 c, Col ca, Col cb, Col cc, int kind) { if (kind == 1) std::swap(G, GW); if (kind < 2) tri(a, b, c, ca, cb, cc, 0); if (kind == 1) std::swap(G, GW); }
static double water(double x, double z) { std::swap(G, GW); const double y = ground(x, z); std::swap(G, GW); return y; }
static int inwater(Sim& s) {
    double a = 0, b = 0; sscanf(getenv("INWATER"), "%lf,%lf", &a, &b); WORLD_AUDIT_TRI = tri_both; WORLD_AUDIT_MESH = mesh; world_requality(s.world); world_audit(s.world, a, b); WORLD_AUDIT_TRI = nullptr; WORLD_AUDIT_MESH = nullptr; world_stand_ready(s.world, a, b);
    const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const bool tell = getenv("INWATER_LIST") != nullptr;
    auto wet = [&](double x, double z) { const double w = water(x, z); return w > -1e8 && w > ground(x, z) - 0.02; };
    long n = 0, both = 0, only = 0, missed = 0; for (auto& it : GW) for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
        const double x = it.first.first * 16 + i * 4 + 1.7, z = it.first.second * 16 + j * 4 + 2.3; double ss, ll; route_locate(rd, x, z, ss, ll); if (ss < a + 30 || ss > b - 30 || fabs(ll) > 990) continue;
        const bool d = wet(x, z), t = world_wet(rd, x, z); n++; both += d && t; only += t && !d; missed += d && !t; if (tell && d != t) printf("water %s at %.3f mi %+.0f m (%.1f %.1f)\n", d ? "drawn and not told of" : "told of and not drawn", ss / 1609.344, ll, x, z); }
    printf("water: %ld places looked at, drawn and told of %ld, told of and not drawn %ld, drawn and not told of %ld\n", n, both, only, missed);
    auto say = [&](const char* what, double x, double z, double share) { double ss, ll; route_locate(rd, x, z, ss, ll); printf("in the water: %s, %.3f mi (s %.0f) %+.0f m, %.0f%% (%.1f %.1f)\n", what, ss / 1609.344, ss, ll, share * 100, x, z); };
    int trees = 0, feet = 0, all = 0; for (int i = sc.treeSec[(int)(a / SECTION_LEN)]; i < sc.treeSec[(int)fmin(sc.nsec, b / SECTION_LEN)]; i++) {
        const double x = sc.trees[i].x, z = sc.trees[i].z; all++; bool f = wet(x, z); trees += f; for (int k = 0; k < 4 && !f; k++) f = wet(x + (k == 0) * 1.5 - (k == 1) * 1.5, z + (k == 2) * 1.5 - (k == 3) * 1.5); feet += f; if (f && tell) say("tree", x, z, 1); }
    printf("the scene's trees: %d, in the water %d, or within a step of it %d\n", all, trees, feet);
    for (int i = sc.bldSec[(int)(a / SECTION_LEN)]; i < sc.bldSec[(int)fmin(sc.nsec, b / SECTION_LEN)]; i++) {
        const SceneBuilding& B = sc.blds[i]; const float* q = sc.bpts + B.first * 2; int m = 0, h = 0; for (int j = 0; j < B.n; j++) for (int k = 0; k < 4; k++) { const int j2 = (j + 1) % B.n; m++; h += wet(q[j * 2] + (q[j2 * 2] - q[j * 2]) * k / 4.0, q[j * 2 + 1] + (q[j2 * 2 + 1] - q[j * 2 + 1]) * k / 4.0); }
        if (h * 4 >= m) say("building", q[0], q[1], h / (double)m); }
    for (int i = 0; i < sc.ntowers; i++) { double ss, ll; route_locate(rd, sc.towers[i].x, sc.towers[i].z, ss, ll); if (ss >= a && ss < b && wet(sc.towers[i].x, sc.towers[i].z)) say("tower", sc.towers[i].x, sc.towers[i].z, 1); }
    for (int i = sc.lotSec[(int)(a / SECTION_LEN)]; i < sc.lotSec[(int)fmin(sc.nsec, b / SECTION_LEN)]; i++) { const SceneLot& l = sc.lots[i]; int h = 0; for (int k = 0; k < 9; k++) { const double u = (k % 3 - 1) * l.hl * 0.95, v = (k / 3 - 1) * l.hw * 0.95; h += wet(l.x + l.ux * u - l.uz * v, l.z + l.uz * u + l.ux * v); } if (h) say("parking lot", l.x, l.z, h / 9.0); }
    for (int i = 0; i < NFARMS; i++) { double ss, ll; route_locate(rd, FARMS[i].x, FARMS[i].z, ss, ll); if (ss >= a && ss < b && wet(FARMS[i].x, FARMS[i].z)) say(FARMS[i].kind == FARM_TREE ? "farm tree" : "farm building", FARMS[i].x, FARMS[i].z, 1); }
    return 0;
}
static int run(Sim& s) {
    double a = 0, b = 0, least = 4; sscanf(getenv("BURIED"), "%lf,%lf,%lf", &a, &b, &least); WORLD_AUDIT_TRI = tri; WORLD_AUDIT_MESH = mesh; world_requality(s.world); world_audit(s.world, a, b); WORLD_AUDIT_TRI = nullptr; WORLD_AUDIT_MESH = nullptr;
    const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route; static Vec<V3> q; bool br = false, ov = false; double all = 0, way = 0, walk = 0, by[4][3] = {}; int n = 0;
    for (int r = sc.roadSec[(int)(a / SECTION_LEN)]; r < sc.roadSec[(int)fmin(sc.nsec, ceil(b / SECTION_LEN))]; r++) {
        const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || road.n < 2 || (road.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK)) || !world_street_drawn(s.world, r, q, br, ov) || br || ov) continue;
        double w0 = 0, k0 = 0, deep = 0; V3 at = q[0]; const double hw = road.width / 2, lift = road.kind <= 1 ? 0.15 : 0.13;
        for (int i = 0; i + 1 < q.n; i++) {
            V3 d = q[i + 1] - q[i]; const double L = hypot(d.x, d.z); if (L < 0.01) continue; const int m = (int)(L / 2) + 1; const double nx = -d.z / L, nz = d.x / L;
            for (int k = 0; k < m; k++) {
                const V3 c = q[i] + d * ((k + 0.5) / m); double p = 0, wk = 0;
                for (double o : {-hw + 0.2, -hw / 2, 0.0, hw / 2, hw - 0.2}) p = fmax(p, ground(c.x + nx * o, c.z + nz * o) - c.y - lift);
                for (double o : {-hw - 2.2, -hw - 1.7, -hw - 1.2, hw + 1.2, hw + 1.7, hw + 2.2}) wk = fmax(wk, ground(c.x + nx * o, c.z + nz * o) - c.y - 0.16);
                double cs, cl; route_locate(rd, c.x, c.z, cs, cl); double* z = by[fabs(cl) < 100 ? 0 : fabs(cl) < 250 ? 1 : fabs(cl) < 480 ? 2 : 3]; z[0] += L / m; if (p > 0.01) z[1] += L / m; if (wk > 0.01) z[2] += L / m;
                if (getenv("BURIED_SHOW") && atoi(getenv("BURIED_SHOW")) == r) {      /* (BURIED_SHOW=street: that street place by place: its roadway's level, and the ground as drawn over it at its left edge, its middle and its right edge, and 12 and 20 m out either side) */
                    printf("  s %.0f %+.0f m: roadway %.2f; the ground over it", cs, cl, c.y + lift); for (double o : {-hw - 20, -hw - 12, -hw + 0.2, 0.0, hw - 0.2, hw + 12, hw + 20}) printf(" %+.2f", ground(c.x + nx * o, c.z + nz * o) - c.y - lift); printf("\n"); }
                all += L / m; if (p > 0.01) w0 += L / m; if (wk > 0.01) k0 += L / m; if (fmax(p, wk) > deep) { deep = fmax(p, wk); at = c; }
            }
        }
        way += w0; walk += k0; if (w0 + k0 < least) continue;
        double ss, ll; route_locate(rd, at.x, at.z, ss, ll); n++; printf("street %d kind %d: roadway %.0f m, walks %.0f m under the ground, %.2f m at most at %.3f mi %+.0f m\n", r, road.kind, w0, k0, deep, ss / 1609.344, ll);
    }
    printf("streets %.1f km; under the ground: roadway %.0f m, walks %.0f m; streets with %.0f m of it or more: %d\n", all / 1000, way, walk, least, n);
    const char* zn[4] = {"within 100 m of our track", "100 to 250 m", "250 to 480 m", "beyond"}; for (int i = 0; i < 4; i++) printf("  %s: streets %.1f km, roadway under the ground %.0f m (%.1f%%), walks %.0f m (%.1f%%)\n", zn[i], by[i][0] / 1000, by[i][1], 100 * by[i][1] / fmax(by[i][0], 1), by[i][2], 100 * by[i][2] / fmax(by[i][0], 1));
    return 0;
}
}
namespace wa {
const double CELL = 2.0, REACH = 40.0; const int BN = 32; const double BS = CELL * BN;
struct Block { int bx, bz; float* top; unsigned char* cls; short* in; short* near; };      // cls: 0 nothing, 1 ground, 2 ground in a water colour, 3 water
static Block* blocks = nullptr; static int nblocks = 0, capblocks = 0; static int* table = nullptr; static int tableN = 0;
static unsigned hashb(int bx, int bz) { return ((unsigned)(bx * 73856093) ^ (unsigned)(bz * 19349663)); }
static int find(int bx, int bz) {
    for (unsigned h = hashb(bx, bz) & (unsigned)(tableN - 1);; h = (h + 1) & (unsigned)(tableN - 1)) { const int k = table[h]; if (k < 0) return -1; if (blocks[k].bx == bx && blocks[k].bz == bz) return k; }
}
static void rehash() { for (int i = 0; i < tableN; i++) table[i] = -1; for (int k = 0; k < nblocks; k++) { unsigned h = hashb(blocks[k].bx, blocks[k].bz) & (unsigned)(tableN - 1); while (table[h] >= 0) h = (h + 1) & (unsigned)(tableN - 1); table[h] = k; } }
static void mark(int bx, int bz) {
    if (!table) { tableN = 1 << 12; table = (int*)malloc(sizeof(int) * (size_t)tableN); for (int i = 0; i < tableN; i++) table[i] = -1; }
    if (find(bx, bz) >= 0) return;
    if (nblocks == capblocks) { capblocks = capblocks ? capblocks * 2 : 1024; blocks = (Block*)realloc(blocks, sizeof(Block) * (size_t)capblocks); }
    blocks[nblocks++] = Block{bx, bz, nullptr, nullptr, nullptr, nullptr};
    if (nblocks * 2 > tableN) { tableN *= 2; table = (int*)realloc(table, sizeof(int) * (size_t)tableN); rehash(); }
    else { unsigned h = hashb(bx, bz) & (unsigned)(tableN - 1); while (table[h] >= 0) h = (h + 1) & (unsigned)(tableN - 1); table[h] = nblocks - 1; }
}
struct Body { int area, first, n; double x0, z0, x1, z1; };
static Body* bodies = nullptr; static int nbodies = 0; static const float* apts = nullptr;
static bool inside(const Body& b, double x, double z) {
    if (x < b.x0 || x > b.x1 || z < b.z0 || z > b.z1) return false;
    bool in = false;
    for (int k = 0, j = b.n - 1; k < b.n; j = k++) {
        const double xk = apts[(b.first + k) * 2], zk = apts[(b.first + k) * 2 + 1], xj = apts[(b.first + j) * 2], zj = apts[(b.first + j) * 2 + 1];
        if ((zk > z) != (zj > z) && x < xk + (z - zk) * (xj - xk) / (zj - zk)) in = !in;
    }
    return in;
}
static bool bluish(Col c) { return c.b > c.g + 4 && c.b > c.r + 15; }
static int lastBlock = -1;
static void tri(V3 a, V3 b, V3 c, Col ca, Col cb, Col cc, int kind) {
    const double x0 = fmin(a.x, fmin(b.x, c.x)), x1 = fmax(a.x, fmax(b.x, c.x)), z0 = fmin(a.z, fmin(b.z, c.z)), z1 = fmax(a.z, fmax(b.z, c.z));
    const double den = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z); if (fabs(den) < 1e-9) return;
    const int i0 = (int)floor(x0 / CELL - 0.5) + 1, i1 = (int)floor(x1 / CELL - 0.5), j0 = (int)floor(z0 / CELL - 0.5) + 1, j1 = (int)floor(z1 / CELL - 0.5);
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            const int bx = (int)floor((double)i / BN), bz = (int)floor((double)j / BN);
            if (lastBlock < 0 || blocks[lastBlock].bx != bx || blocks[lastBlock].bz != bz) { const int k = find(bx, bz); if (k < 0) { i = (bx + 1) * BN - 1; continue; } lastBlock = k; }
            const double x = (i + 0.5) * CELL, z = (j + 0.5) * CELL;
            const double wa_ = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / den, wb = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / den, wc = 1 - wa_ - wb;
            if (wa_ < -1e-9 || wb < -1e-9 || wc < -1e-9) continue;
            Block& B = blocks[lastBlock]; const int q = (j - bz * BN) * BN + (i - bx * BN);
            const double y = wa_ * a.y + wb * b.y + wc * c.y;
            if (y <= B.top[q]) continue;
            B.top[q] = (float)y;
            if (kind == 1) B.cls[q] = 3;
            else { const Col m = {(u8)(wa_ * ca.r + wb * cb.r + wc * cc.r), (u8)(wa_ * ca.g + wb * cb.g + wc * cc.g), (u8)(wa_ * ca.b + wb * cb.b + wc * cc.b), 255}; B.cls[q] = bluish(m) ? 2 : 1; }
        }
}
}
static int water_audit(Sim& s, const char* path) {
    using namespace wa;
    const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route; apts = sc.apts;
    for (int i = 0; i < sc.nareas; i++) if (sc.areas[i].kind == 2) nbodies++;
    bodies = (Body*)malloc(sizeof(Body) * (size_t)(nbodies + 1)); nbodies = 0;
    for (int i = 0; i < sc.nareas; i++) { const SceneArea& a = sc.areas[i]; if (a.kind == 2) bodies[nbodies++] = Body{i, a.first, a.n, a.x0, a.z0, a.x1, a.z1}; }
    // the blocks of squares to look at: along every outline (and a block each way), and inside it
    for (int b = 0; b < nbodies; b++) {
        const Body& B = bodies[b];
        for (int k = 0, j = B.n - 1; k < B.n; j = k++) {
            const double xa = apts[(B.first + j) * 2], za = apts[(B.first + j) * 2 + 1], xb = apts[(B.first + k) * 2], zb = apts[(B.first + k) * 2 + 1], len = hypot(xb - xa, zb - za);
            const int st = (int)(len / 16) + 1;
            for (int q = 0; q <= st; q++) { const double x = xa + (xb - xa) * q / st, z = za + (zb - za) * q / st; const int bx = (int)floor(x / BS), bz = (int)floor(z / BS); for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) mark(bx + dx, bz + dz); }
        }
        for (int bz = (int)floor(B.z0 / BS); bz <= (int)floor(B.z1 / BS); bz++) for (int bx = (int)floor(B.x0 / BS); bx <= (int)floor(B.x1 / BS); bx++) if (inside(B, (bx + 0.5) * BS, (bz + 0.5) * BS)) mark(bx, bz);
    }
    fprintf(stderr, "water audit: %d bodies, %d blocks of %d m (%.1f km2)\n", nbodies, nblocks, (int)BS, nblocks * BS * BS / 1e6);
    for (int k = 0; k < nblocks; k++) {
        Block& B = blocks[k]; const int N = BN * BN;
        B.top = (float*)malloc(sizeof(float) * (size_t)N); B.cls = (unsigned char*)calloc((size_t)N, 1); B.in = (short*)malloc(sizeof(short) * (size_t)N); B.near = (short*)malloc(sizeof(short) * (size_t)N);
        for (int q = 0; q < N; q++) { B.top[q] = -1e9f; B.in[q] = B.near[q] = -1; }
        const double bx0 = B.bx * BS, bz0 = B.bz * BS, bx1 = bx0 + BS, bz1 = bz0 + BS;
        static float dist[BN * BN]; for (int q = 0; q < N; q++) dist[q] = (float)REACH;
        for (int b = 0; b < nbodies; b++) {
            const Body& O = bodies[b];
            if (O.x1 < bx0 - REACH || O.x0 > bx1 + REACH || O.z1 < bz0 - REACH || O.z0 > bz1 + REACH) continue;
            for (int j = 0; j < BN; j++) {              // inside: by rows
                const double z = bz0 + (j + 0.5) * CELL; if (z < O.z0 || z > O.z1) continue;
                double xs[256]; int nx = 0;
                for (int k2 = 0, j2 = O.n - 1; k2 < O.n; j2 = k2++) {
                    const double xk = apts[(O.first + k2) * 2], zk = apts[(O.first + k2) * 2 + 1], xj = apts[(O.first + j2) * 2], zj = apts[(O.first + j2) * 2 + 1];
                    if ((zk > z) != (zj > z) && nx < 256) xs[nx++] = xk + (z - zk) * (xj - xk) / (zj - zk);
                }
                for (int i = 0; i < BN; i++) { const double x = bx0 + (i + 0.5) * CELL; int c = 0; for (int e = 0; e < nx; e++) if (x < xs[e]) c++; if ((c & 1) && B.in[j * BN + i] < 0) B.in[j * BN + i] = (short)b; }
            }
            for (int k2 = 0, j2 = O.n - 1; k2 < O.n; j2 = k2++) {      // outside: the nearest outline within reach
                const double xk = apts[(O.first + k2) * 2], zk = apts[(O.first + k2) * 2 + 1], xj = apts[(O.first + j2) * 2], zj = apts[(O.first + j2) * 2 + 1];
                if (fmax(xk, xj) < bx0 - REACH || fmin(xk, xj) > bx1 + REACH || fmax(zk, zj) < bz0 - REACH || fmin(zk, zj) > bz1 + REACH) continue;
                const double ex = xk - xj, ez = zk - zj, l2 = ex * ex + ez * ez;
                const int i0 = (int)fmax(0.0, floor((fmin(xk, xj) - REACH - bx0) / CELL)), i1 = (int)fmin(BN - 1.0, floor((fmax(xk, xj) + REACH - bx0) / CELL)), j0 = (int)fmax(0.0, floor((fmin(zk, zj) - REACH - bz0) / CELL)), j1 = (int)fmin(BN - 1.0, floor((fmax(zk, zj) + REACH - bz0) / CELL));
                for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
                    const double x = bx0 + (i + 0.5) * CELL, z = bz0 + (j + 0.5) * CELL, u = l2 > 1e-12 ? fmin(1.0, fmax(0.0, ((x - xj) * ex + (z - zj) * ez) / l2)) : 0, d = hypot(xj + ex * u - x, zj + ez * u - z);
                    if (d < dist[j * BN + i]) { dist[j * BN + i] = (float)d; B.near[j * BN + i] = (short)b; }
                }
            }
        }
    }
    world_requality(s.world);
    WORLD_AUDIT_TRI = wa::tri; world_audit(s.world); WORLD_AUDIT_TRI = nullptr;
    struct Stat { double in, seen, dry, blueIn, out, outLand, blueOut, dryPatch, outPatch, level, sunk, island; int wetBld; };
    Stat* st = (Stat*)calloc((size_t)nbodies + 1, sizeof(Stat));
    for (int k = 0; k < nblocks; k++) {
        Block& B = blocks[k];
        for (int q = 0; q < BN * BN; q++) {
            const double x = (B.bx * BN + q % BN + 0.5) * CELL, z = (B.bz * BN + q / BN + 0.5) * CELL, A = CELL * CELL;
            if (B.in[q] >= 0) {
                Stat& S = st[B.in[q]]; S.in += A; if (!B.cls[q]) continue;
                S.seen += A;
                if (B.cls[q] != 3 && world_water_island(x, z)) { S.island += A; B.cls[q] = 4; continue; }      /* (an island the elevation data has in it: land, and meant to be) */
                if (B.cls[q] != 3) S.dry += A; else S.level = B.top[q];
                if (B.cls[q] == 2) S.blueIn += A;
            }
            else if (B.near[q] >= 0 && B.cls[q]) { Stat& S = st[B.near[q]]; if (B.cls[q] == 3) { S.out += A; if (world_ground(rd, x, z) > B.top[q] + 0.5) S.outLand += A; } else { if (B.cls[q] == 2) S.blueOut += A; if (world_ground(rd, x, z) > B.top[q] + 0.5) S.sunk += A; } }
        }
    }
    // the largest single patches: dry land inside an outline, water outside it (squares joined by their sides)
    int* stack = (int*)malloc(sizeof(int) * 2 * 4000000); 
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < nblocks; k++)
            for (int q = 0; q < BN * BN; q++) {
                Block& B0 = blocks[k];
                const bool want = pass == 0 ? (B0.in[q] >= 0 && (B0.cls[q] == 1 || B0.cls[q] == 2)) : (B0.in[q] < 0 && B0.near[q] >= 0 && B0.cls[q] == 3);
                if (!want) continue;
                const int body = pass == 0 ? B0.in[q] : B0.near[q]; int n = 0, sp = 0;
                stack[sp++] = k; stack[sp++] = q; B0.cls[q] |= 64;
                while (sp) {
                    const int qq = stack[--sp], kk = stack[--sp]; n++;
                    const int gi = blocks[kk].bx * BN + qq % BN, gj = blocks[kk].bz * BN + qq / BN;
                    for (int d = 0; d < 4; d++) {
                        const int ni = gi + (d == 0) - (d == 1), nj = gj + (d == 2) - (d == 3), bx = (int)floor((double)ni / BN), bz = (int)floor((double)nj / BN);
                        const int nk = bx == blocks[kk].bx && bz == blocks[kk].bz ? kk : find(bx, bz); if (nk < 0) continue;
                        Block& NB = blocks[nk]; const int nq = (nj - bz * BN) * BN + (ni - bx * BN);
                        if (NB.cls[nq] & 64) continue;
                        const bool ok = pass == 0 ? (NB.in[nq] == body && (NB.cls[nq] == 1 || NB.cls[nq] == 2)) : (NB.in[nq] < 0 && NB.near[nq] == body && NB.cls[nq] == 3);
                        if (!ok || sp + 2 > 2 * 4000000) continue;
                        NB.cls[nq] |= 64; stack[sp++] = nk; stack[sp++] = nq;
                    }
                }
                double& best = pass == 0 ? st[body].dryPatch : st[body].outPatch; if (n * CELL * CELL > best) best = n * CELL * CELL;
            }
    for (int k = 0; k < nblocks; k++) for (int q = 0; q < BN * BN; q++) blocks[k].cls[q] &= 63;
    if (getenv("WATERAUDIT_MAP")) {      /* WATERAUDIT_MAP=file.ppm,x0,z0,x1,z1: the squares of that part of the world as a picture, north up: water inside an outline
                                            blue, dry land inside red (an island dark green), water outside pale blue (orange where the ground everything stands on is half a metre over it), land green, nothing built grey */
        char mp[512]; double a0, c0, a1, c1;
        if (sscanf(getenv("WATERAUDIT_MAP"), "%511[^,],%lf,%lf,%lf,%lf", mp, &a0, &c0, &a1, &c1) == 5) {
            const int w = (int)((a1 - a0) / CELL), h = (int)((c1 - c0) / CELL); FILE* fm = fopen(mp, "wb");
            if (fm && w > 0 && h > 0) {
                fprintf(fm, "P6\n%d %d\n255\n", w, h);
                for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
                    const int gi = (int)floor(a0 / CELL) + i, gj = (int)floor(c0 / CELL) + j, bx = (int)floor((double)gi / BN), bz = (int)floor((double)gj / BN), k = find(bx, bz);
                    unsigned char px[3] = {60, 60, 60};
                    if (k >= 0) {
                        const Block& B = blocks[k]; const int q = (gj - bz * BN) * BN + (gi - bx * BN); const double x = (gi + 0.5) * CELL, z = (gj + 0.5) * CELL;
                        if (!B.cls[q]) { px[0] = px[1] = px[2] = 120; }
                        else if (B.in[q] >= 0) { if (B.cls[q] == 3) { px[0] = 30; px[1] = 70; px[2] = 200; } else if (B.cls[q] == 4) { px[0] = 40; px[1] = 110; px[2] = 50; } else { px[0] = 230; px[1] = 30; px[2] = 30; } }
                        else if (B.cls[q] == 3) { if (world_ground(rd, x, z) > B.top[q] + 0.5) { px[0] = 255; px[1] = 150; px[2] = 0; } else { px[0] = 140; px[1] = 200; px[2] = 255; } }
                        else { px[0] = 90; px[1] = 150; px[2] = 80; }
                    }
                    fwrite(px, 1, 3, fm);
                }
            }
            if (fm) fclose(fm);
        }
    }
    // buildings with a corner of their outline in the water
    int wetB = 0; FILE* f = fopen(path, "w"); if (!f) { fprintf(stderr, "cannot write %s\n", path); return 1; }
    char bpath[600]; snprintf(bpath, sizeof bpath, "%s.buildings", path); FILE* fb = fopen(bpath, "w");
    for (int i = 0; i < sc.bldSec[sc.nsec]; i++) {
        const SceneBuilding& bl = sc.blds[i]; int wet = 0, body = -1; double cx = 0, cz = 0;
        for (int k = 0; k < bl.n; k++) {
            const double x = sc.bpts[(bl.first + k) * 2], z = sc.bpts[(bl.first + k) * 2 + 1]; cx += x / bl.n; cz += z / bl.n;
            for (int b = 0; b < nbodies; b++) if (inside(bodies[b], x, z)) { wet++; body = b; break; }
        }
        if (!wet) continue;
        wetB++; st[body].wetBld++;
        if (fb) fprintf(fb, "%d,%.1f,%.1f,%d,%d,%d\n", i, cx, cz, wet, bl.n, body);
    }
    if (fb) fclose(fb);
    fprintf(f, "body,area_index,points,x,z,s,off,outline_m2,seen_m2,dry_inside_m2,dry_largest_m2,blue_ground_inside_m2,water_outside_m2,water_outside_on_land_m2,water_outside_largest_m2,blue_ground_outside_m2,surface,wet_buildings,ground_sunk_outside_m2,x0,z0,x1,z1,island_m2\n");
    Stat T = {};
    for (int b = 0; b < nbodies; b++) {
        const Body& B = bodies[b]; const Stat& S = st[b]; double cx = 0, cz = 0, ss, ll;
        for (int k = 0; k < B.n; k++) { cx += apts[(B.first + k) * 2] / B.n; cz += apts[(B.first + k) * 2 + 1] / B.n; }
        route_locate(rd, cx, cz, ss, ll);
        fprintf(f, "%d,%d,%d,%.1f,%.1f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.2f,%d,%.0f,%.1f,%.1f,%.1f,%.1f,%.0f\n", b, B.area, B.n, cx, cz, ss, ll, S.in, S.seen, S.dry, S.dryPatch, S.blueIn, S.out, S.outLand, S.outPatch, S.blueOut, S.level, S.wetBld, S.sunk, B.x0, B.z0, B.x1, B.z1, S.island);
        T.in += S.in; T.seen += S.seen; T.dry += S.dry; T.blueIn += S.blueIn; T.out += S.out; T.outLand += S.outLand; T.blueOut += S.blueOut; T.sunk += S.sunk; T.island += S.island;
    }
    fclose(f);
    printf("water audit: %d bodies; outlines %.0f m2, of which built over %.0f m2\n  islands the elevation data has inside the outlines, kept as land: %.0f m2\n  dry land inside the outlines %.0f m2 (%.1f%%), of it ground in a water colour %.0f m2\n  water outside the outlines within %.0f m: %.0f m2, of it on land sunk to be flooded %.0f m2\n  ground in a water colour outside the outlines %.0f m2\n  dry ground outside the outlines, within %.0f m, drawn more than half a metre under the ground everything stands on: %.0f m2\n  buildings with a corner in the water: %d\n",
           nbodies, T.in, T.seen, T.island, T.dry, T.seen > 0 ? 100 * T.dry / T.seen : 0, T.blueIn, REACH, T.out, T.outLand, T.blueOut, REACH, T.sunk, wetB);
    return 0;
}
static double m_asin_deg(double y) { double a = 0; for (int k = 0; k < 40; k++) a -= (m_sin(a) - y) / m_cos(a); return a * 180 / PI; }      // (no maths library here)
// ZFIGHT=k (with SPOTS or SPOTW; k: 1, or more for a margin): the picture is written with every pixel in magenta where two opaque faces of
// different colours lie on one another, nearer than k times what a graphics card's 24 bits of depth tell apart at that distance
// (src/gfx_soft.h, soft_zfight), and their number is printed. ZFIGHT_ANY=1: of whatever colours (a thing laid twice in one place)
static bool spot_png(const char* path, int W, int H) {
    if (!getenv("ZFIGHT")) return png_write(path, soft_pixels(), W, H);
    std::vector<unsigned char> px(soft_pixels(), soft_pixels() + (size_t)W * H * 4); const unsigned char* m = soft_zfight_marks(); long n = 0;
    for (int i = 0; m && i < W * H; i++) if (m[i]) { px[(size_t)i * 4] = 255; px[(size_t)i * 4 + 1] = 0; px[(size_t)i * 4 + 2] = 255; n++; }
    printf("%s: %ld pixels where two faces lie on one another\n", path, n);
    return png_write(path, px.data(), W, H);
}
// LAKEFRONT=0: without the lakefront (src/gen/lakefront.cpp): to compare.
// RAVENCITY=0: without the ground along the Ravenswood 'L' (src/gen/far_ravenswood.cpp): neither what of it stands beyond that line's own scene, nor its ground. OTHERCITY=0 leaves out what the other lines draw of that scene.
static const FarCity*& far_area(const FarCity* c) { for (const FarCity*& p : FAR_CITY) if (p == c) return p; static const FarCity* none; none = nullptr; return none; }      // its place among the areas of the far city
// EXTRA=<file>: buildings, streets and trees read from a plain text file and drawn as the city beyond the two bends of the 'L' is (src/far_city.h), in place of its table, wherever they stand: to look at a list
// of buildings before the scene is built with it. A line each: B type storeys material confidence year seed sources n x z x z ... (as SceneBuilding has them, src/scene.h); R kind flags width n x z ...;
// T x z size seed; the ground's level is the table's, or the file's: G x0 z0 step nx nz and the levels, in decimetres. EXTRA=none: the scene without it.
static bool extra_read(const char* path) {
    if (!strcmp(path, "none")) { far_area(&FAR_BENDS) = nullptr; return true; }
    FILE* f = fopen(path, "r"); if (!f) { printf("EXTRA: no file %s\n", path); return false; }
    static std::vector<SceneBuilding> B, B1; static std::vector<SceneRoad> R, R1; static std::vector<SceneTree> T, T1; static std::vector<float> bp, rp; static std::vector<short> lev; static std::vector<FarCell> cells; static FarCity C;
    C.ground = FAR_BENDS.ground; C.seen = FAR_BENDS.seen; C.about = FAR_BENDS.about; C.plain = FAR_BENDS.plain; C.sides = FAR_BENDS.sides;
    char k; while (fscanf(f, " %c", &k) == 1) {
        if (k == 'B') { int a[8]; for (int& v : a) if (fscanf(f, "%d", &v) != 1) return false; SceneBuilding b = {(int)bp.size() / 2, a[7], (unsigned char)a[0], (unsigned char)a[1], (unsigned char)a[2], (unsigned char)a[3], (unsigned short)a[4], (unsigned short)a[5], (unsigned short)a[6]}; for (int i = 0; i < 2 * a[7]; i++) { float v; if (fscanf(f, "%f", &v) != 1) return false; bp.push_back(v); } B.push_back(b); }
        else if (k == 'R') { int kd, fl, n; float w; if (fscanf(f, "%d%d%f%d", &kd, &fl, &w, &n) != 4) return false; SceneRoad r = {(int)rp.size() / 2, n, w, (unsigned char)kd, (unsigned char)fl}; for (int i = 0; i < 2 * n; i++) { float v; if (fscanf(f, "%f", &v) != 1) return false; rp.push_back(v); } R.push_back(r); }
        else if (k == 'T') { float x, z; int h, sd; if (fscanf(f, "%f%f%d%d", &x, &z, &h, &sd) != 4) return false; T.push_back(SceneTree{x, z, (unsigned char)h, (unsigned char)sd}); }
        else if (k == 'G') { double x, z, st; int nx, nz; if (fscanf(f, "%lf%lf%lf%d%d", &x, &z, &st, &nx, &nz) != 5) return false; for (int i = 0; i < nx * nz; i++) { int v; if (fscanf(f, "%d", &v) != 1) return false; lev.push_back((short)v); } C.ground = FarGround{x, z, st, nx, nz, lev.data(), nullptr, false}; }
    }
    fclose(f);
    const RouteData& rd = line_route(); const double side = TILE_CELLS * rd.gstep; struct Key { int j, i, q, n; bool operator<(const Key& o) const { return j != o.j ? j < o.j : i != o.i ? i < o.i : q != o.q ? q < o.q : n < o.n; } };
    auto key = [&](double x, double z, int n) { const int i = (int)floor((x - rd.gx0) / side), j = (int)floor((z - rd.gz0) / side); return Key{j, i, (x - rd.gx0 - i * side >= side / 2) + 2 * (z - rd.gz0 - j * side >= side / 2), n}; };
    auto mid = [&](const float* p, int n, double& x, double& z) { x = z = 0; for (int i = 0; i < n; i++) { x += p[i * 2] / n; z += p[i * 2 + 1] / n; } };
    std::vector<Key> kb, kr, kt; double x, z; for (int i = 0; i < (int)B.size(); i++) { mid(&bp[B[i].first * 2], B[i].n, x, z); kb.push_back(key(x, z, i)); } for (int i = 0; i < (int)R.size(); i++) { mid(&rp[R[i].first * 2], R[i].n, x, z); Key q = key(x, z, i); q.q = 0; kr.push_back(q); } for (int i = 0; i < (int)T.size(); i++) { Key q = key(T[i].x, T[i].z, i); q.q = 0; kt.push_back(q); }
    std::sort(kb.begin(), kb.end()); std::sort(kr.begin(), kr.end()); std::sort(kt.begin(), kt.end()); std::map<std::pair<int, int>, FarCell> M;
    auto cell = [&](const Key& q) -> FarCell& { auto it = M.find({q.j, q.i}); if (it == M.end()) { FarCell c = {}; c.ti = q.i; c.tj = q.j; c.bld = c.road = c.tree = -1; it = M.insert({{q.j, q.i}, c}).first; } return it->second; };
    for (const Key& q : kb) { FarCell& c = cell(q); if (c.bld < 0) c.bld = (int)B1.size(); c.nb[q.q]++; B1.push_back(B[q.n]); } for (const Key& q : kr) { FarCell& c = cell(q); if (c.road < 0) c.road = (int)R1.size(); c.nroad++; R1.push_back(R[q.n]); } for (const Key& q : kt) { FarCell& c = cell(q); if (c.tree < 0) c.tree = (int)T1.size(); c.ntree++; T1.push_back(T[q.n]); }
    for (auto& m : M) { FarCell c = m.second; c.bld = c.bld < 0 ? 0 : c.bld; c.road = c.road < 0 ? 0 : c.road; c.tree = c.tree < 0 ? 0 : c.tree; cells.push_back(c); }
    C.ncells = (int)cells.size(); C.cells = cells.data(); C.blds = B1.data(); C.bpts = bp.data(); C.roads = R1.data(); C.rpts = rp.data(); C.trees = T1.data(); far_area(&FAR_BENDS) = &C;
    printf("EXTRA: %d buildings, %d pieces of street, %d trees in %d tiles\n", (int)B1.size(), (int)R1.size(), (int)T1.size(), C.ncells); return true;
}
static int spots_doy() { return getenv("SPOTS_DOY") ? atoi(getenv("SPOTS_DOY")) : 157; }
static double spots_dst(int doy) { return doy >= 120 && doy < 267 ? 1 : 0; }          // daylight time in 1950: 30 April to 24 September
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : "build/shots";
    ONLY = argc > 2 ? argv[2] : nullptr;
    const int W = getenv("SHOT_W") ? atoi(getenv("SHOT_W")) : 1280, H = getenv("SHOT_H") ? atoi(getenv("SHOT_H")) : 720;      // the picture's size (SHOT_W, SHOT_H: another)
    if (getenv("DRAW_ALL")) { extern bool SIM_DRAW_ALL; SIM_DRAW_ALL = true; }
    if (getenv("ZFIGHT")) soft_zfight(atof(getenv("ZFIGHT")) > 0 ? atof(getenv("ZFIGHT")) : 1, getenv("ZFIGHT_ANY") != nullptr);      // faces lying on one another marked in the pictures (spot_png, above)
    if (getenv("SOFT_FAR")) soft_far_clip(true);       // cut what lies beyond the far plane, as the page's backend does (for comparisons of what the page shows)
    if (getenv("LINE")) sim_line(atoi(getenv("LINE")));      // the line to set up on (src/line.h): 1 the Evanston line
    if (getenv("SPLITTEST")) WORLD_SPLIT_TEST = true;        // every section built in its two parts, lean and then again in full (src/world.cpp): the pictures should be Ultra's
    if (getenv("BEAM")) sim_beam(atoi(getenv("BEAM")));      // the dynamic lights (Settings, off unless switched on), after dark: BEAM=1 the driven train's headlight as a spotlight worked out for each pixel in place of the patch on the track (with SPOTS, add SPOTS_TRAIN=1 or SPOTS_BACK: the train otherwise stands 400 m back), 2 the other trains' (SPOTS_AI: they run), 3 both
    if (getenv("TRAFFIC_RAV")) CTA_REAL_RAVENSWOOD = atof(getenv("TRAFFIC_RAV"));      // (the Ravenswood's share at Realistic, to try)
    if (getenv("TRAFFIC")) sim_traffic(atoi(getenv("TRAFFIC")));      // how much 'L' traffic (src/cta.cpp): 0 Low, 1 Medium (the default), 2 Realistic
    if (getenv("FREIGHT_SEED")) sim_freight_seed((unsigned)atoi(getenv("FREIGHT_SEED")));      // the cars standing on the sidings (src/sim.cpp): another draw of them
    if (getenv("QUALITY")) sim_quality(atoi(getenv("QUALITY")));      // the render quality (src/quality.h): 0 Low, 1 Medium, 2 High, 3 Ultra (the default)
    if (getenv("BED_OLD")) WORLD_BED_OLD = true;            // other railroads' tracks and their beds as up to 0.3.13 (src/world.cpp, track_cut and build_branches): for comparing, with RAILDUMP and the pictures
    if (getenv("PLATENDS")) PLAT_ENDS_ON = true;             // (the platforms' ends are noted as the stations are built: the audit further on)
    if (getenv("OLD_XT")) WORLD_XT_OLD = true;              // level crossings without the rule for other tracks beside ours, as up to 0.3.17 (src/traffic.cpp, signal_stand, build_crossing): for comparing, with XTRACKS and the pictures
    { extern bool TRAFFIC_OLD_RAILS; if (getenv("OLD_RAILS")) TRAFFIC_OLD_RAILS = true; }      // the streets' ungated crossings of our tracks as they were found up to 0.2.79 (src/traffic.cpp): for comparing, with RAILAUDIT, STOPS and the pictures
    { extern bool (*WORLD_BUILDING_OUT)(const SceneBuilding&, const float*);                   // KITCLEAR=1: the scene's buildings inside a new landmark's plan are left out, until the scene is built again
      if (getenv("KITCLEAR")) WORLD_BUILDING_OUT = [](const SceneBuilding& b, const float* p) { double x = 0, z = 0; for (int i = 0; i < b.n; i++) { x += p[i * 2] / b.n; z += p[i * 2 + 1] / b.n; if (skyline_in_kit(p[i * 2], p[i * 2 + 1]) >= 0) return true; }
          for (int i = 0; i < NSKYLINE; i++) { const SkyTier& t = SKYLINE[i]; if (t.y0 < 1 && skyline_church_model(t.building) && fabs(x - t.x) < t.ew / 2 && fabs(z - t.z) < t.ns / 2) return true; }
          return skyline_in_kit(x, z) >= 0; }; }
    { extern bool OTHER_TRACKS; if (getenv("OTHERTRACKS")) OTHER_TRACKS = atoi(getenv("OTHERTRACKS")) != 0; }      // 0: without that line's railway
    if (getenv("OTHERSTRIPS")) OTHER_STRIPS = atoi(getenv("OTHERSTRIPS")) != 0;      // 0: the wide ground about it, and not that line's own strip (src/line.h)
    { extern bool OTHER_CITY; if (getenv("OTHERCITY")) OTHER_CITY = atoi(getenv("OTHERCITY")) != 0; }      // 0: without the city about another line that is seen far off from this one (src/line.cpp, other_city)
    if (getenv("LAKEFRONT") && !atoi(getenv("LAKEFRONT"))) far_area(&LAKEFRONT) = nullptr;
    if (getenv("RAVENCITY") && !atoi(getenv("RAVENCITY"))) far_area(&FAR_RAVENSWOOD) = nullptr;
    { extern bool (*WORLD_BUILDING_OUT)(const SceneBuilding&, const float*);      // (a building of the scene that stands where one of the lakefront's does is left out, as the scene builder does from its next run on: tools/lakefront.py, over)
      if (far_area(&LAKEFRONT) && !WORLD_BUILDING_OUT) WORLD_BUILDING_OUT = [](const SceneBuilding& b, const float* p) {
          if (p >= LAKEFRONT.bpts && p < LAKEFRONT.bpts + 100000) return false;
          double x = 0, z = 0; for (int i = 0; i < b.n; i++) { x += p[i * 2] / b.n; z += p[i * 2 + 1] / b.n; } if (x < 3500 || x > 5400 || z < 11900 || z > 14700) return false;
          if (x > 4640 && x < 4814 && z > 14388 && z < 14446) return true;      // (not_there)
          for (int c = 0; c < LAKEFRONT.ncells; c++) { const FarCell& C = LAKEFRONT.cells[c]; for (int k = C.bld; k < C.bld + C.nb[0] + C.nb[1] + C.nb[2] + C.nb[3]; k++) { const SceneBuilding& B = LAKEFRONT.blds[k]; const float* q = LAKEFRONT.bpts + B.first * 2; bool in = false;
              for (int i = 0, j = B.n - 1; i < B.n; j = i++) if ((q[i * 2 + 1] > z) != (q[j * 2 + 1] > z) && x < q[i * 2] + (z - q[i * 2 + 1]) * (q[j * 2] - q[i * 2]) / (q[j * 2 + 1] - q[i * 2 + 1])) in = !in;
              if (in) return true; } }
          return false; }; }
    if (getenv("EXTRA") && !extra_read(getenv("EXTRA"))) return 1;      // (above: a list of buildings to look at before the scene is built with it)
    sim_init();
    Sim& s = sim_get();
    s.settle = true;                         // (a picture is the settled one: where the render quality makes the landmarks' near forms as the eye comes near, all at once)
    const double HW = ROUTE_HOWARD;          // places north of Howard are given by their distance from it
    const double CA = HW - 15514.1;          // places from Chicago Avenue to Belmont by their distance from 150 m south of Chicago Avenue
    const double BL = HW - 9582.5;           // and places from Belmont to Wilson by their distance from 150 m south of Belmont
    const double WS = HW - 6627.8;           // and places on the 'L' north of Wilson by their distance from 130 m south of it
    struct Shot { const char* name; double at; int cam; double v; } shots[] = {
        {"c1_wilson_cab", 150 + WS - HW, CAM_CAB, 0}, {"c2_wilson_high", 420 + WS - HW, CAM_HIGH, 15}, {"c3_argyle_cab", 1000 + WS - HW, CAM_CAB, 20}, {"c4_bryn_mawr_high", 2500 + WS - HW, CAM_HIGH, 20},
        {"c5_granville_cab", 3200 + WS - HW, CAM_CAB, 20}, {"c6_loyola_curve_high", 4400 + WS - HW, CAM_HIGH, 20}, {"c7_morse_side", 5200 + WS - HW, CAM_SIDE, 20}, {"c8_jarvis_cab", 5950 + WS - HW, CAM_CAB, 20},
        {"c9_howard_cab", 6480 + WS - HW, CAM_CAB, 10}, {"c10_howard_high", 6700 + WS - HW, CAM_HIGH, 10}, {"c11_howard_junction_cab", 6640 + WS - HW, CAM_CAB, 10}, {"c12_berwyn_broad", 1700 + WS - HW, CAM_BROAD, 20}, {"k1_skyline_from_wilson_rear", 300 + WS - HW, CAM_FRONT, 10},
        {"d1_belmont_cab", 110 + BL - HW, CAM_CAB, 0}, {"d2_belmont_high", 380 + BL - HW, CAM_HIGH, 12}, {"d3_addison_side", 1000 + BL - HW, CAM_SIDE, 15}, {"d4_sheridan_curve_high", 1900 + BL - HW, CAM_HIGH, 8},
        {"d5_structure_broad", 2400 + BL - HW, CAM_BROAD, 15}, {"d6_irving_park_cab", 1500 + BL - HW, CAM_CAB, 12}, {"d7_belmont_street_side", 300 + BL - HW, CAM_BROAD, 8}, {"d8_addison_high", 900 + BL - HW, CAM_HIGH, 12},
        {"rc1_chicago_cab", 27150 - HW, CAM_CAB, 0}, {"rc2_custer_cab", 27450 - HW, CAM_CAB, 0}, {"rc3_ridge_cab", 27830 - HW, CAM_CAB, 0}, {"rc4_asbury_cab", 28260 - HW, CAM_CAB, 0},
        {"x1_135_high", 2320, CAM_HIGH, 12}, {"x2_135_cab", 2180, CAM_CAB, 12}, {"x3_135_side", 2330, CAM_SIDE, 12}, {"x4_yard_high", 380, CAM_HIGH, 10},
        {"x5_graceland_high", 12575 - HW, CAM_HIGH, 10}, {"x6_graceland_cab", 12325 - HW, CAM_CAB, 10}, {"x7_graceland_broad", 12625 - HW, CAM_BROAD, 10}, {"x8_135_high2", 2450, CAM_HIGH, 12},
        {"x9_wire_end_side", 4380, CAM_SIDE, 10}, {"x10_wire_end_cab", 4320, CAM_CAB, 10},
        {"g1_roosevelt_cab", 655 - HW, CAM_CAB, 0}, {"g2_wabash_high", 1975 - HW, CAM_HIGH, 8}, {"g3_lake_street_broad", 2775 - HW, CAM_BROAD, 8}, {"g4_tower18_high", 3275 - HW, CAM_HIGH, 6},
        {"g5_river_side", 3465 - HW, CAM_SIDE, 8}, {"g6_mart_cab", 3595 - HW, CAM_CAB, 6}, {"g7_wabash_cab", 2175 - HW, CAM_CAB, 8}, {"g8_loop_overhead", 2575 - HW, CAM_HIGH, 6},
        {"e1_chicago_cab", 110 + CA - HW, CAM_CAB, 0}, {"e2_chicago_high", 320 + CA - HW, CAM_HIGH, 12}, {"e3_sedgwick_side", 1900 + CA - HW, CAM_SIDE, 12}, {"e4_north_avenue_curve_high", 2560 + CA - HW, CAM_HIGH, 8},
        {"e5_armitage_cab", 3500 + CA - HW, CAM_CAB, 12}, {"e6_fullerton_broad", 4450 + CA - HW, CAM_BROAD, 12}, {"e7_portal_high", 3300 + CA - HW, CAM_HIGH, 10}, {"e8_division_broad", 1100 + CA - HW, CAM_BROAD, 12},
        // north of Dempster Street to the state line
        {"q1_glenayre_cab", 11150, CAM_CAB, 20}, {"q2_northfield_high", 15000, CAM_HIGH, 20}, {"q3_northbrook_cab", 19350, CAM_CAB, 20}, {"q4_highmoor_bridge_high", 27100, CAM_HIGH, 20},
        {"q5_lake_bluff_curve_high", 37600, CAM_HIGH, 10}, {"q6_ncj_cab", 41600, CAM_CAB, 8}, {"q7_tenth_street_cab", 44400, CAM_CAB, 20}, {"q8_edison_court_high", 46600, CAM_HIGH, 0},
        {"q9_zion_cab", 56600, CAM_CAB, 8}, {"q10_zion_high", 56800, CAM_HIGH, 0}, {"q11_state_line_cab", 61200, CAM_CAB, 0}, {"q12_great_lakes_broad", 40500, CAM_BROAD, 20},
        {"q14_channel_side", 3100, CAM_SIDE, 15}, {"q15_channel_broad", 3150, CAM_BROAD, 15}, {"q16_south_upton_high", 35500, CAM_HIGH, 20}, {"q17_roosevelt_behind_high", 520 - HW, CAM_HIGH, 0}, {"q18_cnw_beside_cab", 15450, CAM_CAB, 20}, {"q21_signal_cab", 28450, CAM_CAB, 20}, {"q23_river_high", 3440 - HW, CAM_HIGH, 6}, {"q24_river_broad", 3470 - HW, CAM_BROAD, 6}, {"q22_big_curve_high", 36300, CAM_HIGH, 20}, {"q19_cnw_beside_high", 15600, CAM_HIGH, 20}, {"q20_cnw_side", 22000, CAM_SIDE, 20},
        {"01_howard_cab", 60, CAM_CAB, 0},          {"02_evanston_cut_cab", 1200, CAM_CAB, 20},
        {"03_evanston_high", 1900, CAM_HIGH, 25},   {"04_channel_bridge_high", 3150, CAM_HIGH, 25},
        {"05_crawford_crossing_cab", 4540, CAM_CAB, 20}, {"06_kostner_high", 5300, CAM_HIGH, 20},
        {"07_oakton_cab", 6200, CAM_CAB, 20},       {"08_dempster_cab", 7650, CAM_CAB, 8},
        {"09_dempster_high", 7800, CAM_HIGH, 0}, {"16_church_street_cab", 8800, CAM_CAB, 20}, {"17_golf_road_high", 9500, CAM_HIGH, 20}, {"18_harmswoods_high", 10440, CAM_HIGH, 0}, {"19_harmswoods_cab", 10330, CAM_CAB, 8}, {"10_evanston_street_side", 1650, CAM_SIDE, 15}, {"12_ridge_bridge_cab", 930, CAM_CAB, 12}, {"13_ridge_high", 1150, CAM_HIGH, 12}, {"14_channel_bridge_high", 2850, CAM_HIGH, 15}, {"15_crawford_stopped_cars", 4640, CAM_HIGH, 10}, {"11_skokie_wire_chase", 5600, CAM_CHASE, 25},
    };
    for (const Shot& sh : shots) { if (skip(sh.name)) continue;
        double at = sh.at + HW;
        s.train.s = at; s.train.v = sh.v; s.camera = sh.cam;
        world_update(s.world, s.train.s, 0);
        s.train.s = at - sh.v * 20; s.train.lever = 0;
        for (int k = 0; k < 400 && s.train.s < at; k++) sim_step(0.05);   // run up to the spot so the crossing gates are as they would be
        world_update(s.world, s.train.s, 0);
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, sh.name);
        if (!png_write(path, soft_pixels(), W, H)) { fprintf(stderr, "cannot write %s\n", path); return 1; }
        printf("%s  (%ld triangles, %d sections)\n", path, soft_triangles_drawn(), s.world.loadedCount);
    }
    // the train on level straight track, for comparison with the drawings
    struct View { const char* name; double camS, camR, camH, lookS, lookH; } views[] = {
        {"t1_side_front_car", 6.8, -11.5, 2.2, 6.8, 2.2},  {"t2_side_car2", 18.6, -9.5, 2.2, 18.6, 2.2},
        {"t3_side_car3", 28.8, -9.5, 2.2, 28.8, 2.2},      {"t4_side_rear_car", 40.5, -11.5, 2.2, 40.5, 2.2},
        {"t5_nose_side", 1.6, -5.2, 2.1, 1.6, 2.1},        {"t6_nose_quarter", -5.0, -4.2, 2.2, 3.0, 2.0},
        {"t7_nose_front", -7.5, -0.6, 2.0, 0.0, 2.0},      {"t8_nose_high", -4.0, 3.6, 4.6, 2.0, 2.4},
        {"t9_whole", 23.7, -31.0, 2.4, 23.7, 2.2},         {"t10_right_side_front", 6.8, 11.5, 2.2, 6.8, 2.2},
    };
    s.train.s = HW + 5200; s.train.v = 0; s.camCustom = true;
    world_update(s.world, s.train.s, 0);
    for (const View& v : views) { if (skip(v.name)) continue;
        s.camS = v.camS; s.camR = v.camR; s.camH = v.camH; s.lookS = v.lookS; s.lookH = v.lookH;
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, v.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
        printf("%s\n", path);
    }
    // road underpasses and overbridges, seen from beside the line
    struct Spot { const char* name; double at, camS, camR, camH; } spots[] = {
        {"u1_dodge_right", 2229, -70, 55, 22}, {"u2_dodge_left", 2229, -70, -60, 22}, {"u3_2620_right", 2620, -70, 55, 22},
        {"u4_2620_left", 2620, -70, -60, 22}, {"u5_mccormick_right", 3090, -90, 70, 28}, {"u6_6119_right", 6119, -70, 55, 22},
        {"u7_6119_left", 6119, -70, -60, 22}, {"u8_ridge_left", 1020, -60, -45, 16}, {"u9_asbury_right", 1450, -60, 45, 16},
        {"u10_ridge_under", 1020, 42, 0.8, 2.4}, {"u13_dempster_lot", 7800, 120, 110, 45}, {"u11_dodge_low", 2229, 55, 32, 1.0}, {"u12_asbury_under", 1450, 42, -2, 2.6},
        {"u14_6119_low_right", 6122, 46, 28, 1.6}, {"u19_6119_street_right", 6122, 6, 38, -2.6}, {"u20_6119_street_left", 6122, -6, -42, -2.6}, {"u21_dodge_street_right", 2230, 4, 40, -3.4}, {"u22_2620_street_left", 2621, 0, -40, -3.0}, {"u15_6119_low_left", 6122, 46, -32, 1.6}, {"u16_2620_low", 2620, 42, 27, 1.6}, {"u17_6119_other_end", 6122, -46, 28, 1.6}, {"u18_dodge_low_left", 2229, 60, -36, 1.4},
    };
    for (const Spot& sp : spots) { if (skip(sp.name)) continue;
        s.train.s = HW + sp.at + 300; s.train.v = 0;
        world_update(s.world, HW + sp.at, 0);
        s.camS = sp.camS + 300; s.camR = sp.camR; s.camH = sp.camH; s.lookS = 300; s.lookH = 0;
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, sp.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    // times of day and of year
    s.camCustom = false;
    struct Hour { const char* name; int day; double hour; double at; int cam; int from, to; } hours[] = {
        {"n1_howard_night_cab", 157, 22.0, 60, CAM_CAB, 0, 2},       {"n2_evanston_night_high", 157, 21.5, 1900, CAM_HIGH, 0, 2},
        {"n3_evanston_dusk_side", 157, 20.4, 1650, CAM_SIDE, 0, 2},  {"n4_dempster_night_high", 157, 23.0, 7800, CAM_HIGH, 0, 2},
        {"n5_oakton_late_night_cab", 157, 2.0, 6200, CAM_CAB, 0, 2}, {"n6_sunrise_channel_high", 157, 5.4, 3150, CAM_HIGH, 0, 2},
        {"w1_winter_evanston_high", 20, 13.0, 1900, CAM_HIGH, 0, 2}, {"w2_winter_evening_side", 20, 17.6, 1650, CAM_SIDE, 0, 2},
        {"w3_winter_skokie_cab", 20, 10.0, 6200, CAM_CAB, 0, 2},     {"f1_fall_evanston_high", 290, 15.0, 1900, CAM_HIGH, 0, 2},
        {"f2_spring_evanston_side", 125, 11.0, 1650, CAM_SIDE, 0, 2}, {"s1_southbound_kostner_chase", 157, 9.0, 5300, CAM_CHASE, 2, 0},
        {"s2_southbound_cab", 157, 9.0, 4700, CAM_CAB, 2, 0}, {"k1_winter_night_orion_cab", 20, 21.0, 6200, CAM_CAB, 0, 2}, {"k2_moon_evening_cab", 268, 21.5, 5000, CAM_CAB, 2, 0}, {"k3_crescent_dusk_cab", 257, 19.9, 5200, CAM_CAB, 0, 2},        {"n7_dempster_night_cab", 157, 22.0, 7650, CAM_CAB, 0, 2}, {"n12_crossing_cars_late_night", 157, 3.5, 4520, CAM_CAB, 0, 2}, {"n13_oakton_cars_night_high", 157, 3.5, 6230, CAM_HIGH, 0, 2}, {"n10_tail_markers_night", 157, 22.0, 5300, CAM_CHASE, 0, 2}, {"n11_headlight_front_night", 157, 22.0, 5300, CAM_FRONT, 0, 2}, {"n8_bryn_mawr_night_cab", 157, 22.0, 2200 + WS - HW, CAM_CAB, 0, 2}, {"n9_city_night_high", 157, 21.0, 3400 + WS - HW, CAM_HIGH, 0, 2}, {"s3_city_southbound_cab", 157, 9.0, 3000 + WS - HW, CAM_CAB, 2, 0}, {"w4_city_winter_high", 20, 13.0, 1500 + WS - HW, CAM_HIGH, 0, 2},
    };
    for (const Hour& h : hours) { if (skip(h.name)) continue;
        sim_configure(h.from, h.to, 1950, h.day, h.hour * 3600, h.day > 115 && h.day < 270 ? 1 : 0);
        s.camera = h.cam;
        int td = s.train.dir; double at = h.at + HW;
        s.train.s = at - td * 300; s.train.v = 15; s.train.lever = 0;
        world_update(s.world, at, 0);
        for (int k = 0; k < 600 && (at - s.train.s) * td > 0; k++) sim_step(0.05);
        s.clock = h.hour * 3600; sim_step(0.001);
        world_update(s.world, s.train.s, 0);
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, h.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
        printf("%s\n", path);
    }
    // the sky itself: from beside the track at s = 5200 (which runs west there), looking up to the south and to the north
    struct SkyShot { const char* name; int day; double hour; double camR; } skies[] = {
        {"y1_full_moon_south", 268, 23.3, 40}, {"y2_winter_orion_south", 20, 21.0, 40}, {"y3_dipper_north", 157, 23.0, -40},
{"y8_dec6_1958_south", 340, 19.967, 40}, {"y9_dec6_1958_north", 340, 19.967, -40},
                {"y4_crescent_west_dusk", 257, 19.6, 40}, {"y5_quarter_moon_day", 262, 18.0, 40}, {"y6_crescent_west", 257, 19.75, 0}, {"y7_gibbous_east", 266, 21.0, 0},
    };
    for (const SkyShot& k : skies) { if (skip(k.name)) continue;
        sim_configure(0, 2, 1950, k.day, k.hour * 3600, k.day > 115 && k.day < 270 ? 1 : 0);
        s.train.s = HW + 5200; s.camCustom = true; s.camS = 0; s.camR = k.camR; s.camH = 2; s.lookS = 0; s.lookH = 42;
        s.camMoon = k.camR == 0;
        if (k.camR == 0) { s.camH = 12; s.lookS = k.day == 257 ? -60 : 60; s.lookH = k.day == 257 ? 22 : 30; }      // the track runs west here: look along it, or back east
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
        printf("%s  moon %.2f up, %.0f%% lit\n", path, s.moon.y, s.moonLit * 100);
    }
    // inside the train
    struct In { const char* name; int cam; double yaw, pitch; double hour; } ins[] = {
        {"i1_coach_seat", CAM_COACH, 0, 0, 10}, {"i2_coach_look_back", CAM_COACH, 2.6, -0.05, 10}, {"i3_coach_out_window", CAM_COACH, 1.2, -0.05, 10},
        {"i4_lounge_bar", CAM_LOUNGE, 0, 0, 10}, {"i5_lounge_booths", CAM_LOUNGE, 2.7, -0.15, 10}, {"i6_cab", CAM_CAB, 0, 0, 10}, {"i7_cab_gauges", CAM_CAB, 0.45, 0.45, 10},
        {"i8_cab_seat", CAM_CAB, 2.6, -0.5, 10}, {"i9_coach_night", CAM_COACH, 0, 0, 22},
        {"i10_cab_right", CAM_CAB, 1.25, -0.05, 10}, {"i11_cab_left", CAM_CAB, -1.25, -0.05, 10}, {"i12_cab_back_left", CAM_CAB, -2.3, -0.05, 10},
        {"i13_cab_up_at_gauges", CAM_CAB, -0.227, 0.785, 10}, {"i14_cab_controls", CAM_CAB, -0.14, -0.82, 10}, {"i15_cab_partition", CAM_CAB, -1.745, 0, 10},
        {"i16_cab_night", CAM_CAB, 0, 0, 22}, {"i17_cab_up_at_gauges_night", CAM_CAB, -0.227, 0.785, 22},
    };
    s.camMoon = false; s.camCustom = false;
    for (const In& k : ins) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        s.train.s = HW + 5300; s.camera = k.cam;
        world_update(s.world, s.train.s, 0);
        sim_look(k.yaw, k.pitch); sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    sim_look(0, 0);
    // the skyline of the Loop, looking south along the 'L' from above the track
    struct Sk { const char* name; double at; double hour; double h; } sks[] = {
        {"z1_skyline_from_wilson", 160, 10, 16}, {"z2_skyline_from_bryn_mawr", 2300, 10, 16}, {"z3_skyline_from_howard", 6560, 10, 18},
        {"z4_skyline_dusk_from_wilson", 160, 20.6, 16}, {"z5_skyline_night_from_wilson", 160, 22, 16}, {"z6_skyline_from_wilson_high", 160, 15, 120},
    };
    for (const Sk& k : sks) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        s.train.s = WS + k.at; s.camCustom = true; s.camS = 0; s.camR = 0; s.camH = k.h; s.lookS = 400; s.lookH = k.h + 6;
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    // the CTA's trains on the middle tracks, as a scheduled run meets them; and the tall buildings close to
    sim_other_trains(true);
    struct Ct { const char* name; double hour; int which; double camS, camR, camH, lookS; } cts[] = {
        {"h1_cta_northbound_side", 8.2, 1, -22, -13, 2.4, -34}, {"h2_cta_southbound_high", 8.2, -1, -40, -2, 6.5, -10}, {"h3_cta_from_cab", 17.2, -1, 0, 0, 0, 0}, {"h4_cta_midday", 12.5, 1, -30, -22, 4, -20},
        {"h5_cta_night", 21.5, 1, -22, -13, 2.4, -34}, {"h6_cta_front", 12.5, 1, -8, -6, 2.2, -30}, {"h7_cta_inside_look", 12.5, 1, -34, -5.2, 2.6, -40},
    };
    for (const Ct& k : cts) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        double at = HW - 4000;
        for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& ct = s.cta.trains[i]; if (ct.live && !ct.line && ct.dir == k.which && ct.s > BL + 800 && ct.s < HW - 500) { at = ct.s - ct.dir * 30 + (k.camH ? 0 : -ct.dir * 90); break; } }
        s.train.s = at; s.train.v = 0;
        if (k.camH) { s.camCustom = true; s.camS = k.camS; s.camR = k.camR; s.camH = k.camH; s.lookS = k.lookS; s.lookH = 2.4; } else { s.camCustom = false; s.camera = CAM_CAB; }
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    // other North Shore trains north of Howard: the steel coaches, car 420, the dining car
    struct Nt { const char* name; double hour; int kind, lead; double camS, camR, camH, lookS; } nts[] = {
        {"m1_nsl_limited_side", 9.05, 0, 0, -96, 9, 2.4, -112}, {"m2_nsl_front", 9.05, 0, 0, -150, 4.5, 2.2, -118}, {"m3_nsl_420_local", 8.80, 1, 1, -106, 11, 2.5, -94},
        {"m4_nsl_night", 21.55, 0, 0, -72, 12, 2.6, -96}, {"m5_nsl_inside_look", 9.05, 0, 0, -104, 4.4, 2.7, -90}, {"m6_nsl_diner", 18.14, 0, 2, -106, 11, 2.5, -94},
        {"m7_nsl_rear", 9.05, 0, 0, -40, -6, 2.4, -70}, {"m8_nsl_high", 9.05, 0, 0, -60, 16, 9, -95},
    };
    for (const Nt& k : nts) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        if (k.name[1] == '1') { printf("trains out at %.2f h:", k.hour); for (int i = 0; i < NSL_MAX_TRAINS; i++) { const NslTrain& q = s.nsl.trains[i]; if (q.live) printf(" %d%s@%.1fkm", q.no, q.dir > 0 ? "N" : "S", q.s / 1000); } printf("\n"); }
        double at = HW + 3000; bool found = false;
        for (int i = 0; i < NSL_MAX_TRAINS; i++) { const NslTrain& nt = s.nsl.trains[i]; if (nt.live && nt.dir == 1 && nt.kind == k.kind && nt.lead == k.lead && nt.s > HW + 300) { at = nt.s - 120; found = true; break; } }
        if (!found) printf("%s: no such train on the line at that hour\n", k.name);
        s.train.s = at; s.train.v = 0;
        s.camCustom = true; s.camS = k.camS; s.camR = k.camR; s.camH = k.camH; s.lookS = k.lookS; s.lookH = 2.3;
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    { sim_configure(0, 3, 1950, 157, 9.30 * 3600, 1);                                      // 9:18 a.m.: No. 801 is near Kenosha
      for (int i = 0; i < NSL_MAX_TRAINS; i++) { const NslTrain& q = s.nsl.trains[i]; if (q.live && q.electro && !skip("m9_other_electroliner")) {
          s.train.s = q.s - 160; s.train.v = 0; s.camCustom = true; s.camS = -110; s.camR = 14; s.camH = 3.0; s.lookS = -170; s.lookH = 2.0;
          world_update(s.world, s.train.s, 0); sim_step(0.001); sim_draw(W, H);
          char path[512]; snprintf(path, sizeof path, "%s/m9_other_electroliner.png", dir); if (!png_write(path, soft_pixels(), W, H)) return 1;
          printf("m9: Electroliner %d %s at %.1f km\n", q.no, q.dir > 0 ? "north" : "south", q.s / 1000); break; } } }
    sim_other_trains(false);
    // the start screen's pictures of the two trains: the same place, the same three-quarter view
    for (int kind = 0; kind < 2; kind++) {
        const char* nm = kind ? "icon_coach" : "icon_electroliner";
        if (skip(nm)) continue;
        sim_consist(kind ? 3 : 0);
        sim_configure(0, 3, 1950, 157, 10.5 * 3600, 1);
        s.train.s = HW + 9300; s.train.v = 0; s.camCustom = true; s.camS = -10; s.camR = -7.0; s.camH = 3.0; s.lookS = 13; s.lookH = 2.0;
        if (const char* ic = getenv("ICONCAM")) {                                              // ICONCAM="camS,camR,camH,lookS,lookR,lookH[,hour[,metres on]]": another view
            double q[8] = {-10, -7, 3, 13, 0, 2, 10.5, 0}; sscanf(ic, "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", q, q + 1, q + 2, q + 3, q + 4, q + 5, q + 6, q + 7);
            sim_configure(0, 3, 1950, 157, q[6] * 3600, 1); s.train.s = HW + 9300 + q[7]; s.train.v = 0; world_update(s.world, s.train.s, 0);
            s.camS = q[0]; s.camR = q[1]; s.camH = q[2]; s.lookS = q[3]; s.lookR = q[4]; s.lookH = q[5];
        }
        world_update(s.world, s.train.s, 0); sim_step(0.001); sim_draw(W, H);
        char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, nm); if (!png_write(path, soft_pixels(), W, H)) return 1;
        for (int cam = 0; cam < 3 && kind; cam++) {                                              // and the coach train's own views, to check them
            static const int CAMS[3] = {CAM_CAB, CAM_COACH, CAM_BROAD}; static const char* const CN[3] = {"cab", "seat", "broad"};
            s.camCustom = false; s.camera = CAMS[cam]; sim_step(0.001); sim_draw(W, H);
            snprintf(path, sizeof path, "%s/icon_coach_%s.png", dir, CN[cam]); if (!png_write(path, soft_pixels(), W, H)) return 1;
        }
    }
    if (!skip("cabdrift")) {                                                                   // the coach train's cab view at several places: straight, into a curve, round it
        sim_consist(3); sim_configure(0, 3, 1950, 157, 10.5 * 3600, 1);
        static const double AT[6] = {9300, 6280, 6320, 6360, 6400, 6440};                       // HW + ...: open straight; then the curve north of the channel
        for (int k = 0; k < 6; k++) {
            s.train.s = HW + AT[k]; s.train.v = 0; s.camCustom = false; s.camera = CAM_CAB;
            world_update(s.world, s.train.s, 0); sim_step(0.001); sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/cabdrift_%d.png", dir, k); if (!png_write(path, soft_pixels(), W, H)) return 1;
        }
    }
    sim_consist(0);
    struct Tw { const char* name; double at, camS, camR, camH, lookS, lookH, hour; } tws[] = {
        {"x11_dodge_right", HW + 2222, -80, 30, 8, 10, 2, 10}, {"x12_dodge_left", HW + 2222, -80, -30, 8, 10, 2, 10}, {"x13_dodge_above", HW + 2222, -120, 4, 30, 30, 0, 10}, {"x14_yard", HW + 380, -150, 60, 45, 60, 0, 10},
        {"w0_under_18352", 18292, -60, 60, -3.2, -60, -3.2, 11}, {"w0_above_18352", 18292, -95, 38, 14, -60, -3, 11}, {"w1_under_18478", 18418, -60, 60, -3.2, -60, -3.2, 11}, {"w1_above_18478", 18418, -95, 38, 14, -60, -3, 11}, {"w2_under_18622", 18562, -60, 60, -3.2, -60, -3.2, 11}, {"w2_above_18622", 18562, -95, 38, 14, -60, -3, 11}, {"w3_under_18894", 18834, -60, 60, -3.2, -60, -3.2, 11}, {"w3_above_18894", 18834, -95, 38, 14, -60, -3, 11}, {"w4_under_19030", 18970, -60, 60, -3.2, -60, -3.2, 11}, {"w4_above_19030", 18970, -95, 38, 14, -60, -3, 11}, {"w5_under_19611", 19551, -60, 60, -3.2, -60, -3.2, 11}, {"w5_above_19611", 19551, -95, 38, 14, -60, -3, 11}, {"v0_under_74295", 74235, -60, 60, -3.2, -60, -3.2, 11}, {"v0_above_74295", 74235, -95, 38, 14, -60, -3, 11}, {"v1_under_76535", 76475, -60, 60, -3.2, -60, -3.2, 11}, {"v1_above_76535", 76475, -95, 38, 14, -60, -3, 11}, {"v2_under_77477", 77417, -60, 60, -3.2, -60, -3.2, 11}, {"v2_above_77477", 77417, -95, 38, 14, -60, -3, 11}, {"k_kenosha_above", 90635, 60, 45, 40, -40, 0, 11}, {"k_kenosha_cab", 90635, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_nash_above", 91900, 60, 45, 40, -40, 0, 11}, {"k_nash_cab", 91900, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_racine_above", 106700, 60, 45, 40, -40, 0, 11}, {"k_racine_cab", 106700, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_rootriver_above", 113700, 60, 45, 40, -40, 0, 11}, {"k_rootriver_cab", 113700, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_ryan_above", 124700, 60, 45, 40, -40, 0, 11}, {"k_ryan_cab", 124700, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_oakcreek_above", 128200, 60, 45, 40, -40, 0, 11}, {"k_oakcreek_cab", 128200, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_cut_above", 136000, 60, 45, 40, -40, 0, 11}, {"k_cut_cab", 136000, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_kkriver_above", 138840, 60, 45, 40, -40, 0, 11}, {"k_kkriver_cab", 138840, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_harrison_above", 139115, 60, 45, 40, -40, 0, 11}, {"k_harrison_cab", 139115, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_mitchell_above", 140745, 60, 45, 40, -40, 0, 11}, {"k_mitchell_cab", 140745, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_scott_above", 141540, 60, 45, 40, -40, 0, 11}, {"k_scott_cab", 141540, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_viaduct_above", 142700, 60, 45, 40, -40, 0, 11}, {"k_viaduct_cab", 142700, 2, 1.0, 2.6, -80, 2.0, 11}, {"k_terminal_above", 143540, 60, 45, 40, -40, 0, 11}, {"k_terminal_cab", 143540, 2, 1.0, 2.6, -80, 2.0, 11}, {"s0_street_cab_139500", 139500, 2, 1.0, 2.6, -80, 1.0, 11}, {"s0_street_above_139500", 139500, 30, 14, 16, -30, 0, 11}, {"s1_street_cab_140100", 140100, 2, 1.0, 2.6, -80, 1.0, 11}, {"s1_street_above_140100", 140100, 30, 14, 16, -30, 0, 11}, {"s2_street_cab_140745", 140745, 2, 1.0, 2.6, -80, 1.0, 11}, {"s2_street_above_140745", 140745, 30, 14, 16, -30, 0, 11}, {"s3_street_cab_141270", 141270, 2, 1.0, 2.6, -80, 1.0, 11}, {"s3_street_above_141270", 141270, 30, 14, 16, -30, 0, 11}, {"s4_street_cab_141545", 141545, 2, 1.0, 2.6, -80, 1.0, 11}, {"s4_street_above_141545", 141545, 30, 14, 16, -30, 0, 11}, {"s5_street_cab_142010", 142010, 2, 1.0, 2.6, -80, 1.0, 11}, {"s5_street_above_142010", 142010, 30, 14, 16, -30, 0, 11}, {"y1_adams_above", 2020, -45, 0, 38, 10, 0, 11}, {"y2_belmont_above", 10385, -45, 0, 38, 10, 0, 11}, {"y3_wilson_above", 13370, -45, 0, 45, 10, 0, 11}, {"y4_chicago_above", 4435, -45, 0, 38, 10, 0, 11},
        {"j1_towers_from_wabash", 1975, -260, 120, 40, 200, 70, 10}, {"j2_towers_from_lake_street", 2775, -60, 90, 4, 60, 60, 15}, {"j3_towers_night", 1975, -260, 120, 40, 200, 70, 22}, {"j4_towers_from_van_buren", 1675, -150, -60, 14, 150, 80, 11},
    };
    // Grant Park from above the Wabash 'L': the eye over the station, the target out across the park
    struct Gp { const char* name; double at, camS, camR, camH, lookS, lookR, lookH; } gps[] = {
        {"sv_wilson", 20510, -420, 0, 230, 260, 0, 0},
        {"sv_north_chicago", 71440, -420, 0, 230, 260, 0, 0},
        {"sv_waukegan", 73385, -420, 0, 230, 260, 0, 0},
        {"sv_kenosha", 96885, -420, 0, 230, 260, 0, 0},
        {"sv_racine", 114175, -420, 0, 230, 260, 0, 0},
        {"sv_mke_south", 147780, -420, 0, 230, 260, 0, 0},
        {"wt1_lakeshore", 20500, -200, 500, 90, 200, 1400, 0}, {"wt2_lakeshore_low", 23000, 0, 700, 15, 100, 1300, 0}, {"wt3_mke_river", 149300, -150, 150, 120, 150, 350, 0}, {"wt4_channel", 3465 + 26931, -80, 60, 25, 60, -40, 0}, {"hj1_howard_yard_leads", 27250, -90, 60, 22, 10, 0, 4}, {"hj2_howard_yard_leads_w", 27250, 80, -60, 22, -10, 0, 4},
        {"sk0_side_track", 50613, -35, -14, 5, 40, -7, 1}, {"sk1_side_track", 50613, -35, 14, 5, 40, 7, 1}, {"sk2_side_track", 48779, -35, -14, 5, 40, -7, 1}, {"sk3_side_track", 38962, -35, -14, 5, 40, -7, 1}, {"sk4_side_track", 38962, -35, 14, 5, 40, 7, 1}, {"sk5_side_track", 31430, -35, -14, 5, 40, -7, 1}, {"sk6_side_track", 31430, -35, 14, 5, 40, 7, 1}, {"sk7_side_track", 30851, -35, -14, 5, 40, -7, 1}, 
        {"sb1_1809", 29163, -55, 28, 9, 10, 4, 1}, {"sb2_1809_low", 29163, -40, 40, 2, 20, 0, 1}, {"sb3_2045", 33057, -55, 28, 9, 10, 4, 1}, {"sb4_2045_other", 33057, -55, -28, 9, 10, -4, 1}, {"sb5_365", 58730, -60, 30, 10, 10, 4, 1}, {"sb6_365_other", 58730, -60, -30, 10, 10, -4, 1}, {"zf1_1545", 24890, -45, 22, 9, 10, 0, 1}, {"zf2_1545_other", 24890, -45, -22, 9, 10, 0, 1}, {"rd1_3778", 60801, -70, 30, 14, 10, 0, 1}, {"rd2_3778_other", 60801, -70, -30, 14, 10, 0, 1}, {"st1_8396", 135121, -70, 30, 14, 40, 0, 1}, {"st2_8396_other", 135121, -70, -30, 14, 40, 0, 1},
        {"zf3_r_low", 24890, -22, 16, -2.5, 6, 0, -1.5}, {"zf4_l_low", 24890, -22, -30, -2.5, 6, -14, -1.5}, {"zf5_top", 24890, -14, 2, 9, 10, -6, 0}, {"zf6_far", 24890, -90, 40, 6, 0, 0, 0},
        {"cn1_corner_west", 14320, -60, 60, 70, 60, -900, 0}, {"cn3_corner_west_high", 14320, 0, 100, 260, 0, -700, 0}, {"cn4_holders", 14700, -40, 10, 18, 80, -500, 20}, {"cn5_top", 14000, 1, 0, 420, -1, 0, 0}, {"al6_752_side", 121030, -40, 45, 12, 30, 0, 0}, {"al7_3979_side", 64040, -70, 40, 14, 0, 0, 2}, {"al8_6095_high", 98090, -30, 0, 60, 40, -60, 0}, {"ko1_top", 60815, 1, 0, 120, -1, 0, 0}, {"ko2_low", 60815, -70, 14, 8, 20, 0, 0}, {"sg3_board_close", 60600, 58, 1.6, 2.4, 48, 3.1, 2.3}, {"sg4_board_close", 60600, -58, 1.6, 2.4, -48, 3.1, 2.3}, {"sg5_mke_25", 146080, 58, 1.6, 2.4, 48, 3.1, 2.3}, {"sg6_mke_10", 150230, 58, 1.6, 2.4, 48, 3.1, 2.3}, {"sg7_mke_10_near", 150215, 40, 2.2, 2.6, 33, 3.1, 2.6}, {"cn2_corner_cab", 13900, -5, 0, 6, 300, 0, 4},
        {"rf1_616", 99135, -40, 20, 22, 30, 60, 3}, {"rf2_616_l", 99135, -40, -20, 22, 30, -60, 3}, {"rf3_618", 99457, -40, 20, 22, 30, 60, 3}, {"rf4_618_l", 99457, -40, -20, 22, 30, -60, 3},
        {"rb1_river_east", 10525, 10525-10525-40, 20, 40, 0, 500, 0}, {"rb2_river_west", 10525, -40, -20, 40, 0, -500, 0}, {"rb3_river_east_low", 10525, 0, 120, 12, 0, 500, 2}, {"rb4_river_down", 10525, -150, 200, 220, 60, 260, 0},
        {"gp1_grant_park_from_adams", 9140, -60, -40, 60, -60, 650, 0},
        {"gp2_grant_park_high", 9140, -60, -120, 260, -60, 520, 0},
        {"gp3_museums_from_roosevelt", 7730, -60, -40, 70, -260, 820, 0},
        {"gp4_yard_from_randolph", 9620, -60, -40, 60, -60, 450, 0},
        {"gp5_museums_high", 7730, -60, -150, 220, -350, 750, 0},
        {"gp6_fountain_close", 8560, -60, 250, 45, -60, 640, 0},
        {"gp7_yard_down", 9400, -100, 330, 520, -60, 330, 0},
        {"ss1_south_of_roosevelt", 8000, -60, -60, 90, -1800, 80, 0},
        {"ss2_cermak_cab_high", 5700, -60, 25, 25, 300, 0, 8},
        {"ss3_back_from_roosevelt", 7700, 180, 30, 70, 1400, 0, 0},
        {"ss4_31st_high", 4300, 150, -60, 90, -900, 0, 0},
        {"ss10_northeast_from_roosevelt", 7670, 60, -40, 120, -400, 600, 0},
        {"ss11_east_from_roosevelt", 7670, 0, -40, 120, 0, 900, 0},
        {"ss6_yards_nw_down", 8100, -60, -330, 420, -20, -330, 0},
        {"ss7_north_of_roosevelt", 7500, 150, -100, 110, -900, -150, 0},
        {"ss5_26th_side", 4950, 0, -90, 40, 0, 0, 6},
        {"rb1_ridge_side", 27880, -40, 45, 18, -70, 0, 0},
        {"rb3_ridge_down", 27950, -100, 0, 260, -60, 0, 0},
        {"rb4_custer_down", 27580, -100, 0, 260, -60, 0, 0},
        {"rb2_custer_side", 27510, -40, 45, 18, -70, 0, 0},
        {"mk1_skyline_from_mitchell", 147900, -60, 0, 60, 2800, 150, 40},
        {"mk2_downtown_from_viaduct", 150200, -60, -20, 30, 500, 500, 30},
        {"mk3_downtown_from_harrison", 146300, -60, 0, 90, 4200, 300, 40},
        {"mk4_harrison_down", 146300, -200, 0, 320, 100, 0, 0},
        {"sr1_5th_low", 147000, -40, 9, 7, 60, 0, 0}, {"sr7_mitchell_x", 147810, -45, 12, 14, 10, 0, 0}, {"jx1_9186_east", 147860, 30, 38, 3.5, 30, 0, 0.5}, {"jx2_9186_west", 147860, 30, -42, 3.5, 30, 0, 0.5}, {"jx5_9186_diag", 147880, 45, 14, 10, 30, -3, 0}, {"jx6_9186_low", 147870, 36, 16, 3.2, 28, 3, 0.3}, {"jx3_9186_top", 147834, 1, 0, 70, -1, 0, 0}, {"jt1", 146450, 1, 0, 150, -1, 0, 0}, {"jt2", 146950, 1, 0, 150, -1, 0, 0}, {"jt3", 147400, 1, 0, 150, -1, 0, 0}, {"jt4", 148150, 1, 0, 150, -1, 0, 0}, {"jt5", 148950, 1, 0, 150, -1, 0, 0}, {"jt6", 149350, 1, 0, 150, -1, 0, 0}, {"jx4_hill_low", 147300, -30, 10, 5, 40, 0, 0}, {"sr8_harrison_start", 146180, -70, 8, 12, 30, 0, 0}, {"sr9_link_south", 148400, -60, 6, 14, 40, -10, 0}, {"sr10_link_north", 148690, 70, -6, 14, -30, 8, 0}, {"sr11_viaduct_start", 149537, -60, 9, 10, 40, 0, 0}, {"sr13_9293_top", 149556, 1, 0, 90, -1, 0, 0}, {"sr18_9238_top", 148674, 1, 0, 90, -1, 0, 0}, {"sr19_9238_low", 148610, -30, 7, 6, 80, 0, 0}, {"sr20_9257_low", 148975, -40, 6, 7, 60, 0, 0}, {"sr21_9257_top", 148975, 1, 0, 60, -1, 0, 0}, {"sr16_patch_side", 149640, 60, 30, 6, 50, 0, 0}, {"sr17_patch_top", 149640, 50, 0, 45, 49, 0, 0}, {"sr14_9293_low_S", 149620, 40, 6, 5, 120, 0, 0}, {"sr15_9293_low_N", 149480, -40, -6, 5, -120, 0, 0}, {"sr12_viaduct_end", 150115, -70, -9, 12, 60, 0, 0}, {"sr2_row_top", 148550, 1, 0, 170, -1, 0, 0}, {"sr3_6th_low", 149100, -40, -9, 7, 60, 0, 0}, {"sr4_viaduct_low", 149900, -50, 10, 9, 60, 0, 1},
        {"sr5_5th_top", 147000, 1, 0, 60, -1, 0, 0}, {"sr6_viaduct_side", 149900, 0, 120, 25, 0, 0, 0},
        {"mk6_corridor_north_from_lincoln", 147300, 100, 120, 130, -900, 80, 0},
        {"mk7_corridor_at_mitchell_down", 147810, 60, 70, 360, 20, 70, 0},
        {"mk8_corridor_north_from_national", 148900, 100, -60, 140, -800, -150, 0},
        {"mk9_marquette_interchange", 150250, 250, -250, 220, -250, -350, 0},
        {"mk10_national_to_michigan_down", 149750, 0, 40, 700, 40, 40, 0},
        {"mk5_mitchell_down", 147810, -200, 0, 320, 100, 0, 0},
        {"ow1_curve_poles_side", 33330, 20, -16, 9, 20, 0, 6.3},
        {"ow2_curve_wire_above", 33330, -20, 6, 26, 10, 1, 0},
        {"ow3_sharp_curve_above", 64560, -20, 8, 30, 15, 0, 0},
        {"ow4_pole_close", 33330, 8, -6, 8.5, 26, 0, 6.3},
        {"ow5_pole_level", 33330, 11, -7, 6.6, 11, 2, 5.6},
        {"ow6_pole_top", 33330, 11.5, -1.5, 14, 11, -0.5, 0},
        {"ow7_sharp_pole_level", 64560, 11, -8, 6.6, 11, 2, 5.6},
        {"ow8_sharp_top", 64560, 18, -3, 22, 18, 0, 0},
        {"ow9_along_roof", 33330, 22, -1.5, 7.6, 4, 0, 6.0},
        {"jx1_signal_19070", 19070, 22, 50, 6, 0, 59, 2.5},
        {"jx2_signal_4415", 4415, 22, -38, 7, 0, -51, 2.5},
        {"jx3_stop_73510", 73510, 18, 14, 4, 0, 25, 1.5},
        {"jx4_stop_96825", 96825, 18, 16, 4, 0, 29, 1.5},
        {"nose_front_left", 40000, -4.5, 2.4, 2.7, 1.5, 0.2, 2.5},
        {"nose_front_right", 40000, -4.5, -2.4, 2.7, 1.5, -0.2, 2.5},
        {"nose_rear_left", 40000, 52.0, 2.4, 2.7, 45, 0.2, 2.5},
        {"nose_rear_right", 40000, 52.0, -2.4, 2.7, 45, -0.2, 2.5},
        {"z2055_top", 33072, 1, -40, 160, -1, -40, 0},
        {"z2055_low", 33072, 40, -45, 6, -20, -15, 2},
        {"z2055_low2", 33072, -60, -40, 6, 10, -15, 2},
        {"z2055_side", 33072, 60, -70, 25, -40, -20, 0},
        {"z2492_top", 40105, 1, -30, 160, -1, -30, 0},
        {"z2457_top", 39541, 1, -30, 160, -1, -30, 0},
        {"z137_top", 22048, 1, 0, 160, -1, 0, 0},
        {"z1257_top", 20230, 1, 0, 160, -1, 0, 0},
        {"z123_top", 19795, 1, 0, 160, -1, 0, 0},
        {"z586_top", 94307, 1, 0, 400, -1, 0, 0},
        {"t9294_top", 149572, 1, 0, 260, -1, 0, 0}, {"t9294_n", 149150, 1, 0, 420, -1, 0, 0}, {"t9294_s", 149950, 1, 0, 420, -1, 0, 0},
        {"t9294_obl", 149572, 300, -220, 120, -100, 0, 0}, {"t2492_top", 40104, 1, 0, 220, -1, 0, 0}, {"t2492_low", 40104, 0, 30, 3.5, -60, -19, 0}, {"t2492_low2", 40104, 0, -45, 5, 40, -19, 0},
        {"t2457_top", 39541, 1, 0, 220, -1, 0, 0}, {"t2055_top", 33073, 1, 0, 220, -1, 0, 0},
        {"r8507_top", 136906, 1, 0, 150, -1, 0, 0},
        {"r8507_wide", 137150, 1, 0, 420, -1, 0, 0},
        {"q590_wells_top", 9535, 0, -640, 260, -1, -640, 0},
        {"q590_wells_low", 9535, -60, -600, 14, 40, -640, 8},
        {"q590_wabash_low", 9495, -60, 25, 14, 40, 0, 8},
        {"r8507_cab", 136800, -5, 0, 4.5, -110, 0, 1.5},
        {"r8507_cabS", 137020, -5, 0, 4.5, -110, 0, 1.5},
        {"r8507_side", 136906, 40, -45, 12, 0, 0, 0},
        {"lp1_wabash_west", 9265, 0, 8, 22, 0, -400, 0},
        {"lp2_wabash_high", 9265, 60, 60, 160, -120, -500, 0},
        {"lp3_lake_south", 9900, 0, -8, 22, -10, 400, 0},
        {"lp4_loop_top", 9300, 0, -250, 900, 0, -251, 0},
        {"z1447_hi", 23286, 60, -60, 30, -120, -10, 0},
        {"z1447_top", 23286, 1, -10, 110, -1, -10, 0},
        {"z1422_top", 22884, 1, -10, 110, -1, -10, 0},
        {"z1447_low", 23286, 30, -25, 9, -80, -10, 6},
        {"z1422_hi", 22884, 60, -60, 30, -120, -10, 0},
        {"z1696_top", 27294, 1, 0, 220, -1, 0, 0},
        {"z1699_top", 27343, 1, 0, 160, -1, 0, 0}, {"z113_top", 18350, 1, 0, 260, -1, 0, 0}, {"z888_top", 142910, 1, 0, 260, -1, 0, 0}, {"z113_e", 18350, -60, 120, 40, 60, -60, 0}, {"z1699_l", 27343, 60, -45, 12, -30, 0, 0}, {"z1699_r", 27343, -55, 45, 12, 30, 0, 0},
        {"z1696_l", 27294, 90, -70, 25, -40, 0, 0},
        {"z1696_r", 27294, -80, 70, 25, 40, 0, 0},
        {"z1696_cab", 27154, -5, 0, 5, -120, 0, 2},
        {"z9292_lowL", 149540, 0, -70, 6, 0, 0, 3},
        {"z9292_lowR", 149540, 0, 70, 6, 0, 0, 3},
        {"z9337_lowL", 150264, 0, -90, 8, 0, 0, 3},
        {"z9337_lowR", 150264, 0, 90, 8, 0, 0, 3},
        {"z9292_top", 149540, 1, 0, 220, -1, 0, 0},
        {"z9337_top", 150264, 1, 0, 260, -1, 0, 0},
        {"z586_s1", 94900, -5, 0, 4.5, 400, 0, 1},
        {"z586_s2", 94500, -5, 0, 4.5, 400, 0, 1},
        {"z586_n1", 93700, -5, 0, 4.5, -400, 0, 1},
        {"z586_hi", 94300, -200, -60, 60, 400, 0, 0},
        {"uc_a586", 94247, -5, 0, 5, -90, 0, 2},
        {"ub_a586", 94367, -90, 0, 5, -5, 0, 2},
        {"uc_b2492", 40045, -5, 0, 5, -90, 0, 2},
        {"ub_b2492", 40165, -90, 0, 5, -5, 0, 2},
        {"uc_c2457", 39481, -5, 0, 5, -90, 0, 2},
        {"ub_c2457", 39601, -90, 0, 5, -5, 0, 2},
        {"uc_d2055", 33012, -5, 0, 5, -90, 0, 2},
        {"ub_d2055", 33132, -90, 0, 5, -5, 0, 2},
        {"uc_e137", 21988, -5, 0, 5, -90, 0, 2},
        {"ub_e137", 22108, -90, 0, 5, -5, 0, 2},
        {"uc_f1257", 20170, -5, 0, 5, -90, 0, 2},
        {"ub_f1257", 20290, -90, 0, 5, -5, 0, 2},
        {"uc_f123", 19735, -5, 0, 5, -90, 0, 2},
        {"ub_f123", 19855, -90, 0, 5, -5, 0, 2},
        {"uc_g9337", 150204, -5, 0, 5, -90, 0, 2},
        {"ub_g9337", 150324, -90, 0, 5, -5, 0, 2},
        {"uc_g9292", 149480, -5, 0, 5, -90, 0, 2},
        {"ub_g9292", 149600, -90, 0, 5, -5, 0, 2},
        {"uc_h8616", 138602, -5, 0, 5, -90, 0, 2},
        {"ub_h8616", 138722, -90, 0, 5, -5, 0, 2},
        {"uc_i8507", 136847, -5, 0, 5, -90, 0, 2},
        {"ub_i8507", 136967, -90, 0, 5, -5, 0, 2},
        {"us_a586_l", 94307, 70, -45, 35, -50, 0, 0},
        {"us_a586_r", 94307, -60, 45, 35, 60, 0, 0},
        {"us_b2492_l", 40105, 70, -45, 35, -50, 0, 0},
        {"us_b2492_r", 40105, -60, 45, 35, 60, 0, 0},
        {"us_c2457_l", 39541, 70, -45, 35, -50, 0, 0},
        {"us_c2457_r", 39541, -60, 45, 35, 60, 0, 0},
        {"us_d2055_l", 33072, 70, -45, 35, -50, 0, 0},
        {"us_d2055_r", 33072, -60, 45, 35, 60, 0, 0},
        {"us_e137_l", 22048, 70, -45, 35, -50, 0, 0},
        {"us_e137_r", 22048, -60, 45, 35, 60, 0, 0},
        {"us_f1257_l", 20230, 70, -45, 35, -50, 0, 0},
        {"us_f1257_r", 20230, -60, 45, 35, 60, 0, 0},
        {"us_f123_l", 19795, 70, -45, 35, -50, 0, 0},
        {"us_f123_r", 19795, -60, 45, 35, 60, 0, 0},
        {"us_g9337_l", 150264, 70, -45, 35, -50, 0, 0},
        {"us_g9337_r", 150264, -60, 45, 35, 60, 0, 0},
        {"us_g9292_l", 149540, 70, -45, 35, -50, 0, 0},
        {"us_g9292_r", 149540, -60, 45, 35, 60, 0, 0},
        {"us_h8616_l", 138662, 70, -45, 35, -50, 0, 0},
        {"us_h8616_r", 138662, -60, 45, 35, 60, 0, 0},
        {"us_i8507_l", 136907, 70, -45, 35, -50, 0, 0},
        {"us_i8507_r", 136907, -60, 45, 35, 60, 0, 0},
        {"us_j9294_l", 149572, 70, -45, 35, -50, 0, 0},
        {"us_j9294_r", 149572, -60, 45, 35, 60, 0, 0},
    };
    if (getenv("CTAPOLE")) {     // a CTA train under the wire, both ways, and on the third rail
        const double at[3] = {ROUTE_HOWARD + 5400, ROUTE_HOWARD + 5400, ROUTE_HOWARD + 2000}; const int dr[3] = {1, -1, 1};
        for (int k = 0; k < 3; k++) {
            sim_consist_cta(4); sim_configure(0, 3, 1950, 157, 10.5 * 3600, 1);
            s.train.s = at[k]; s.train.dir = dr[k]; world_update(s.world, s.train.s, 0);
            s.camCustom = true; s.camS = 42; s.camR = 14; s.camH = 7; s.lookS = 30; s.lookR = 0; s.lookH = 4.5;
            sim_step(0.001);
            sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/ctapole_%d.png", dir, k); png_write(path, soft_pixels(), W, H);
        }
        s.camCustom = false; sim_consist_cta(0);
        return 0;
    }
    if (getenv("BRIDGEDBG")) {      // road bridges near a chainage: the ground at their ends and the lowest along them
        double at = atof(getenv("BRIDGEDBG")); const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route;
        int n = sc.roadSec[sc.nsec];
        for (int r = 0; r < n; r++) {
            const SceneRoad& road = sc.roads[r]; if (!(road.flags & ROAD_BRIDGE)) continue;
            const float* q = sc.rpts + road.first * 2; double ts, lat; route_locate(rd, q[0], q[1], ts, lat);
            if (m_abs(ts - at) > 450 || m_abs(lat) > 600) continue;
            double lo = 1e9; for (int i = 0; i < road.n; i++) lo = m_min(lo, world_ground(rd, q[i * 2], q[i * 2 + 1]));
            double dx = q[road.n * 2 - 2] - q[0], dz = q[road.n * 2 - 1] - q[1], L = m_sqrt(dx * dx + dz * dz); dx /= L; dz /= L;
            printf("bridge kind %d w %.0f n %d len %.0f at s=%.0f lat=%.0f: ends %.1f %.1f lowest %.1f; 30 m beyond the ends %.1f %.1f; 60 m beyond %.1f %.1f\n", road.kind, road.width, road.n, L, ts, lat,
                   world_ground(rd, q[0], q[1]), world_ground(rd, q[road.n * 2 - 2], q[road.n * 2 - 1]), lo,
                   world_ground(rd, q[0] - dx * 30, q[1] - dz * 30), world_ground(rd, q[road.n * 2 - 2] + dx * 30, q[road.n * 2 - 1] + dz * 30),
                   world_ground(rd, q[0] - dx * 60, q[1] - dz * 60), world_ground(rd, q[road.n * 2 - 2] + dx * 60, q[road.n * 2 - 1] + dz * 60));
        }
        return 0;
    }
    if (getenv("LIMITS")) {      // the speed limit along the line, both ways: each change, in miles and mph; then how fast each train gets
        sim_configure(0, 3, 1950, 157, 9 * 3600, 1);
        for (int dir = 1; dir >= -1; dir -= 2) {
            double last = -1, L = route_length(*s.world.route); printf("%s:", dir > 0 ? "north" : "south");
            for (double x = 40; x < L - 40; x += 20) { double l = sim_limit_at(x, dir); if (l != last) { if (l > 1e8) printf(" %.2f:none", x / 1609.344); else printf(" %.2f:%.0f", x / 1609.344, l / 0.44704); last = l; } }
            printf("\n");
        }
        for (int kind = 0; kind < 4; kind++) {
            if (kind < 3) train_use(kind, kind == 2 ? 6 : 4); else train_use(0, 0, true);      /* 3: the Electroliner with its field shunts */ Train t = {}; t.lever = 1; double v = 0, tm = 0, t30 = 0, t60 = 0;
            for (; tm < 900; tm += 0.05) { double a = (train_tractive(v, 1) - train_resistance(v)) / (train_spec().mass * ROT_INERTIA); v += a * 0.05; if (!t30 && v > 30 * 0.44704) t30 = tm; if (!t60 && v > 60 * 0.44704) t60 = tm; }
            printf("kind %d: level balance %.1f mph (cap %.0f), 0-30 in %.0f s, 0-60 in %.0f s, base speed %.0f mph, peak %.0f kW\n", kind, v / 0.44704, train_spec().top / 0.44704, t30, t60, train_base_speed() / 0.44704, train_tractive(train_base_speed(), 1) * train_base_speed() / 1e3);
        }
        return 0;
    }
    if (getenv("HIDE_SRC")) sim_hide_sources(atoi(getenv("HIDE_SRC")));      // leave out buildings by source tag (32768: the reconstructions)
    if (getenv("SKYGROUND")) {   // each landmark: where it stands and the ground there, against the Loop's street level the skyline used to stand all of them on
        for (int b = 0; b < skyline_count(); b++) { V3 p = skyline_position(b); double ss, ll; route_locate(*s.world.route, p.x, p.z, ss, ll); printf("sky %d %.1f %.1f ground %.2f has %d s %.0f lat %.1f\n", b, p.x, p.z, world_ground(*s.world.route, p.x, p.z), (int)world_has_ground(*s.world.route, p.x, p.z), ss, ll); }
        for (int i = 0; i < NSKYLINE; i++) {
            const SkyTier& t = SKYLINE[i]; if (t.y0 > 0.5) continue;
            V3 p = skyline_position(t.building); double g0 = world_ground(*s.world.route, p.x, p.z), lo = 1e9, hi = -1e9;
            for (int c = 0; c < 9; c++) { double gx = t.x + (c % 3 - 1) * t.ew / 2, gz = t.z + (c / 3 - 1) * t.ns / 2, g = world_ground(*s.world.route, gx, gz); lo = g < lo ? g : lo; hi = g > hi ? g : hi; }
            printf("tier %d of %d: %.0fx%.0f m, anchor ground %.2f, footprint %.2f..%.2f\n", i, t.building, t.ew, t.ns, g0, lo, hi);
            if (skyline_depot(t.building)) {     /* a depot's ground towards the track and away from it (by the nearest track's side) */
                double ss, ll; route_locate(*s.world.route, t.x, t.z, ss, ll); const Frame f = route_frame(*s.world.route, ss); const double sd = ll > 0 ? -1 : 1;
                printf("   stands at %.2f (rail %.2f at s %.0f, %.1f m off)\n", s.skyPos[t.building].y, f.p.y, ss, ll);
                for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b += 2) { V3 q = V3{t.x, 0, t.z} + f.t * (a * 0.45 * m_max(t.ew, t.ns)) + f.r * (sd * b * 0.45 * m_min(t.ew, t.ns));
                    printf("   %s %s: %.2f\n", a < 0 ? "south" : a > 0 ? "north" : "middle", b > 0 ? "track side" : "far side", world_ground(*s.world.route, q.x, q.z)); }
            }
            double near = 1e9, ns_ = 0;
            for (int u = 0; u <= 8; u++) for (int w = 0; w <= 8; w++) { double ss, ll; route_locate(*s.world.route, t.x + (u / 8.0 - 0.5) * t.ew, t.z + (w / 8.0 - 0.5) * t.ns, ss, ll); if (m_abs(ll) < near) { near = m_abs(ll); ns_ = ss; } }
            printf("track %d of %d: nearest %.1f m at s %.0f\n", i, t.building, near, ns_);
        }
        {   // scene buildings whose outline runs into a landmark's lowest tiers (only a building's centre is checked when the scene is made)
            const SceneData& sc = scene_howard_dempster; int nb = sc.bldSec[sc.nsec];
            for (int i = 0; i < NSKYLINE; i++) {
                const SkyTier& t = SKYLINE[i]; if (t.y0 > 0.5) continue;
                double hx = t.ew / 2 - 0.5, hz = t.ns / 2 - 0.5;
                for (int q = 0; q < nb; q++) {
                    const SceneBuilding& B = sc.blds[q]; int in = 0;
                    for (int k = 0; k < B.n; k++) { double px = sc.bpts[2 * (B.first + k)], pz = sc.bpts[2 * (B.first + k) + 1]; if (m_abs(px - t.x) < hx && m_abs(pz - t.z) < hz) in++; }
                    for (int c = 0; c < 4; c++) {                 // a tier's corner inside the building's outline
                        double cx = t.x + (c & 1 ? hx : -hx), cz = t.z + (c & 2 ? hz : -hz); bool odd = false;
                        for (int k = 0, j = B.n - 1; k < B.n; j = k++) {
                            double xi = sc.bpts[2 * (B.first + k)], zi = sc.bpts[2 * (B.first + k) + 1], xj = sc.bpts[2 * (B.first + j)], zj = sc.bpts[2 * (B.first + j) + 1];
                            if ((zi > cz) != (zj > cz) && cx < (xj - xi) * (cz - zi) / (zj - zi) + xi) odd = !odd;
                        }
                        if (odd) in++;
                    }
                    if (in) { double ss, ll; route_locate(*s.world.route, sc.bpts[2 * B.first], sc.bpts[2 * B.first + 1], ss, ll); printf("overlap tier %d of %d: scene building %d (%d points, type %d, %d levels) at s %.0f lat %.1f\n", i, t.building, q, in, B.type, B.levels, ss, ll); }
                }
            }
        }
        printf("route length %.1f\n", route_length(*s.world.route));
        for (double q = 150600; q <= route_length(*s.world.route) + 1; q += 20) { Frame g = route_frame(*s.world.route, q); printf("end s %.0f: %.1f %.2f %.1f\n", q, g.p.x, g.p.y, g.p.z); }
        return 0;
    }
    if (const char* tf = getenv("TOWERFORM")) {      /* TOWERFORM=file: the high-tension towers' two forms, each part's triangles counted and written out
                                                         (a line each: form, part, three corners, colour) for a square-on drawing against the company's cross-section */
        FILE* fo = fopen(tf, "w"); static const char* part[3] = {"always", "near", "far"};
        for (int k = 0; k < 2 && fo; k++) {
            MeshBuilder m[3]; world_tower_sample(m[0], m[1], m[2], k);
            printf("tower form %d: legs and insulators %d triangles, as drawn near %d more, plain far %d more\n", k, m[0].io.n / 3, m[1].io.n / 3, m[2].io.n / 3);
            for (int j = 0; j < 3; j++) {
                for (int i = 0; i + 2 < m[j].io.n; i += 3) {
                    fprintf(fo, "%d %s", k, part[j]);
                    for (int q = 0; q < 3; q++) { const Vertex& v = m[j].v[m[j].io[i + q]]; fprintf(fo, " %.3f %.3f %.3f", v.p[0], v.p[1], v.p[2]); }
                    { const Vertex& v = m[j].v[m[j].io[i]]; fprintf(fo, " %d %d %d\n", v.c[0], v.c[1], v.c[2]); }
                }
                m[j].v.release(); m[j].io.release(); m[j].ib.release();
            }
        }
        if (fo) fclose(fo);
        /* the ground at each tower that carries a catenary bridge against the rail beside it: its lowest conductors hang 12.3 m
           over its own ground in the middle of a 500 ft span, where a bridge on two masts stands 9.5 m over the rail */
        const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route; int n = 0, low = 0; double lo = 1e9, hi = -1e9, sum = 0;
        for (int i = 0; i < sc.ntowers; i++) {
            if (!(sc.towers[i].flags & 1)) continue;
            double ts, tl; route_locate(rd, sc.towers[i].x, sc.towers[i].z, ts, tl);
            const double d = world_ground(rd, sc.towers[i].x, sc.towers[i].z) - route_frame(rd, ts).p.y;
            n++; sum += d; if (d < lo) lo = d; if (d > hi) hi = d;
            if (d < -2.3) { low++; printf("  the tower at %.2f mi stands %.1f m below the rail\n", ts / 1609.344, -d); }
        }
        if (n) printf("the %d towers that carry bridges: the ground at their feet %.1f to %.1f m against the rail (mean %.1f); %d more than 2.3 m below it\n", n, lo, hi, sum / n, low);
        return 0;
    }
    if (getenv("PLACARDS")) sim_placards(atoi(getenv("PLACARDS")));          // name boards: 1 stations, 2 landmarks, 4 parks and cemeteries, 8 waters, 16 switch towers, 31 all
    if (getenv("STOPAREAS")) { sim_stop_areas(1); for (const char* q = getenv("STOPAREAS"); *q; ) { sim_stop_area(atoi(q)); while (*q && *q != ',') q++; if (*q) q++; } }      // the stop areas at these stops (from 0), as Settings shows them
    if (getenv("ELPIC")) {       // the Electroliner's picture for the start menu
        sim_consist(getenv("ELPIC_COACH") ? atoi(getenv("ELPIC_COACH")) : 0); sim_consist_cta(getenv("ELPIC_CTA") ? atoi(getenv("ELPIC_CTA")) : 0); sim_configure(0, 3, 1950, 157, 10.5 * 3600, 1);
        const double at = getenv("ELPIC_S") ? atof(getenv("ELPIC_S")) : 94300; s.train.s = at; s.train.dir = 1; world_update(s.world, s.train.s, 0);
        s.camCustom = true; s.camS = -11; s.camR = -6.5; s.camH = 3.4; s.lookS = 16; s.lookR = 0.5; s.lookH = 2.5;
        if (getenv("ELPIC_CLOSE")) { s.camS = -4.5; s.camR = -2.2; s.camH = 3.0; s.lookS = 1.0; s.lookR = 0; s.lookH = 2.7; }
        if (getenv("ELPIC_CAM")) { double c[6]; if (sscanf(getenv("ELPIC_CAM"), "%lf,%lf,%lf,%lf,%lf,%lf", c, c + 1, c + 2, c + 3, c + 4, c + 5) == 6) { s.camS = c[0]; s.camR = c[1]; s.camH = c[2]; s.lookS = c[3]; s.lookR = c[4]; s.lookH = c[5]; } }
        if (getenv("ELPIC_HOUR")) { sim_configure(0, 3, 1950, 157, atof(getenv("ELPIC_HOUR")) * 3600, 1); s.train.s = at; s.train.dir = 1; world_update(s.world, s.train.s, 0); }
        if (getenv("ELPIC_DIR") && atoi(getenv("ELPIC_DIR")) < 0) {    // southbound instead (ELPIC_DOY: another day of the year): the sun on the other end of the train
            const int doy = getenv("ELPIC_DOY") ? atoi(getenv("ELPIC_DOY")) : 157;
            sim_configure(3, 0, 1950, doy, (getenv("ELPIC_HOUR") ? atof(getenv("ELPIC_HOUR")) : 10.5) * 3600, spots_dst(doy)); s.train.s = at; s.train.dir = -1; world_update(s.world, s.train.s, 0);
        }
        if (getenv("ELPIC_FOV")) s.fovTool = atof(getenv("ELPIC_FOV"));     // the field of view top to bottom, degrees
        // ELPIC_ALONE: the train cut out, for the page's tab icon (tools/make_favicon.py). Only the Electroliner is drawn, with no
        // ground, track, wire, sky or haze, once on black and once on white (<out>_k.png and <out>_w.png), and the same again
        // without the glow of its headlight and markers (<out>_kb.png, <out>_wb.png): from each pair the tool works out every
        // pixel's true colour and how much of the background shows through it (the glass, the glow).
        if (getenv("ELPIC_ALONE") && getenv("ELPIC_OUT")) {
            sim_step(0.001);
            for (int k = 0; k < 4; k++) {
                s.alone = k < 2 ? 1 : 2; s.aloneKey[0] = s.aloneKey[1] = s.aloneKey[2] = (float)(k & 1); sim_draw(W, H);
                const char* tag[4] = {"k", "w", "kb", "wb"}; char path2[512]; snprintf(path2, sizeof path2, "%s/%s_%s.png", dir, getenv("ELPIC_OUT"), tag[k]); png_write(path2, soft_pixels(), W, H);
            }
            s.alone = 0; s.camCustom = false; s.fovTool = 0; return 0;
        }
        if (getenv("ELPIC_OUT")) { sim_step(0.001); sim_draw(W, H); char path2[512]; snprintf(path2, sizeof path2, "%s/%s.png", dir, getenv("ELPIC_OUT")); png_write(path2, soft_pixels(), W, H); s.camCustom = false; return 0; }
        sim_step(0.001); sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/el_pic.png", dir); png_write(path, soft_pixels(), W, H);
        s.camCustom = false;
        return 0;
    }
    if (getenv("CTAPIC")) {      // the picture for the start menu
        sim_consist_cta(4); sim_configure(0, 3, 1950, 157, 10.5 * 3600, 1);
        s.train.s = 19560; s.train.dir = 1; world_update(s.world, s.train.s, 0);
        s.camCustom = true; s.camS = -14; s.camR = 13; s.camH = 9.5; s.lookS = 20; s.lookR = 0; s.lookH = 6.0;
        sim_step(0.001); sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/cta_pic.png", dir); png_write(path, soft_pixels(), W, H);
        s.camCustom = false; sim_consist_cta(0);
        return 0;
    }
    if (getenv("ROADDUMP")) {       /* the scene's streets, traffic paths, junctions and crossings beside a stretch of line: ROADDUMP=s0,s1[,out] (each point: x z | s lat) */
        double a0 = 0, a1 = 0, out = 60; sscanf(getenv("ROADDUMP"), "%lf,%lf,%lf", &a0, &a1, &out); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        for (double q = a0; q <= a1; q += 10) { Frame f = route_frame(rd, q); printf("track s %.0f  x %.2f z %.2f y %.2f  t %.4f %.4f  sb %.2f\n", q, f.p.x, f.p.z, f.p.y, f.t.x, f.t.z, route_southbound(rd, q)); }
        for (int r = 0; r < sc.roadSec[sc.nsec]; r++) {
            const SceneRoad& road = sc.roads[r]; const float* p = sc.rpts + road.first * 2; bool near = false;
            for (int i = 0; i < road.n && !near; i++) { double ss, ll; route_locate(rd, p[i * 2], p[i * 2 + 1], ss, ll); near = ss >= a0 && ss <= a1 && m_abs(ll) < out; }
            if (!near) continue;
            int sec = 0; while (sec < sc.nsec && sc.roadSec[sec + 1] <= r) sec++;
            printf("road %d sec %d kind %d flags %d width %.1f n %d\n", r, sec, road.kind, road.flags, road.width, road.n);
            for (int i = 0; i < road.n; i++) { double ss, ll; route_locate(rd, p[i * 2], p[i * 2 + 1], ss, ll); printf("    %.2f %.2f | %.1f %.1f\n", p[i * 2], p[i * 2 + 1], ss, ll); }
        }
        for (int r = 0; r < sc.npaths; r++) {
            const ScenePath& pa = sc.paths[r]; const float* p = sc.ppts + pa.first * 3; bool near = false;
            for (int i = 0; i < pa.n && !near; i++) { double ss, ll; route_locate(rd, p[i * 3], p[i * 3 + 1], ss, ll); near = ss >= a0 && ss <= a1 && m_abs(ll) < out; }
            if (!near) continue;
            printf("path %d kind %d density %d n %d\n", r, pa.kind, pa.density, pa.n);
            for (int i = 0; i < pa.n; i++) { double ss, ll; route_locate(rd, p[i * 3], p[i * 3 + 1], ss, ll); if (ss >= a0 - 200 && ss <= a1 + 200 && m_abs(ll) < out + 200) printf("    %d: %.2f %.2f bridge %.0f | %.1f %.1f\n", i, p[i * 3], p[i * 3 + 1], p[i * 3 + 2], ss, ll); }
        }
        for (int j = 0; j < sc.njunctions; j++) {
            const SceneJunction& J = sc.junctions[j]; double ss, ll; route_locate(rd, J.x, J.z, ss, ll);
            if (ss >= a0 && ss <= a1 && m_abs(ll) < out) printf("junction %d  %.2f %.2f | %.1f %.1f  a %.2f %.2f w %.1f  b %.2f %.2f w %.1f  ctrl %d stop %d %d\n", j, J.x, J.z, ss, ll, J.ax, J.az, J.aw, J.bx, J.bz, J.bw, J.ctrl, J.stopA, J.stopB);
        }
        for (int c = 0; c < sc.ncross; c++) if (sc.cross[c].s >= a0 - 100 && sc.cross[c].s <= a1 + 100) printf("crossing %d s %.1f u %.2f %.2f width %.1f %s\n", c, sc.cross[c].s, sc.cross[c].ux, sc.cross[c].uz, sc.cross[c].width, sc.cross[c].name);
        for (int c = 0; c < sc.nstations; c++) if (sc.stations[c].s >= a0 - 300 && sc.stations[c].s <= a1 + 500) printf("station s %.1f kind %d %s\n", sc.stations[c].s, sc.stations[c].kind, sc.stations[c].name);
        return 0;
    }
    if (getenv("STATIONAUDIT")) {    /* every platform beside the track (world_platforms) against the ground as it is drawn: one line each.
                                        back: how far its top stands over the ground at its back edge (least, most); bury: the ground's most over its top
                                        anywhere under it; solid/timber: its 5 m pieces lying on the ground or on posts; open: the most a solid piece's
                                        curb or back stands clear of the ground (should be none); wall: the retaining wall's most; bridge: metres of it
                                        over a railway bridge's opening; track: a side track within 1.2 m of some point of it; way: what leads to it
                                        (0 nothing, 1 a path from a level crossing, 2 steps and a path to the street under a bridge, 3 steps to a path) */
        const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const StationPlat* PL = nullptr; const int n = world_platforms(&PL);
        printf("station,s,mi,kind,side,s0,s1,back_min,back_max,bury,solid,timber,open,wall,bridge,track,way\n");
        for (int i = 0; i < n; i++) {
            const StationPlat& p = PL[i]; const SceneStation& st = sc.stations[p.station]; const double sd = p.side, L = p.s1 - p.s0; const int np = (int)(L / 5 + 0.999);
            double bmin = 1e9, bmax = -1e9, bury = 0, open = 0, wall = 0, bridge = 0; int solid = 0, timber = 0, track = 0;
            for (int k = 0; k < np; k++) {
                double dO[2];
                for (int e = 0; e < 2; e++) { Frame f = route_frame(rd, p.s0 + L * (k + e) / np); V3 b = f.p + f.r * (p.out + sd * 0.15); dO[e] = f.p.y + p.h - world_ground(rd, b.x, b.z); }
                const bool tb = p.high || dO[0] > 1.3 || dO[1] > 1.3; if (tb) timber++; else solid++;
                for (double u = 0; u <= 1.0001; u += 0.2) {
                    const double q = p.s0 + L * (k + u) / np; Frame f = route_frame(rd, q); const double deck = f.p.y + p.h;
                    V3 b = f.p + f.r * (p.out + sd * 0.15), in = f.p + f.r * p.in; const double gb = world_ground(rd, b.x, b.z), gi = world_ground(rd, in.x, in.z);
                    bmin = m_min(bmin, deck - gb); bmax = m_max(bmax, deck - gb);
                    for (double a = 0.05; a < 1; a += 0.15) { V3 m = f.p + f.r * (p.in + (p.out - p.in) * a); bury = m_max(bury, world_ground(rd, m.x, m.z) - deck); double y; if (world_side_track_height(rd, m.x, m.z, y)) track = 1; }
                    if (!tb) { open = m_max(open, world_form_level(rd, q) - 0.25 - gi); open = m_max(open, (deck - (dO[0] + (dO[1] - dO[0]) * u)) - 0.3 - gb); }
                    double edge; if (!p.high && world_bench(rd, q, p.side, edge)) { V3 g = f.p + f.r * (edge + sd * 0.45); wall = m_max(wall, world_ground(rd, g.x, g.z) - world_form_level(rd, q)); }
                    if (route_bridge_weight(rd, q, 0) > 0) bridge += L / np * 0.2;
                }
            }
            printf("%s,%.1f,%.2f,%d,%s,%.1f,%.1f,%.2f,%.2f,%.2f,%d,%d,%.2f,%.2f,%.0f,%d,%d\n", st.name, st.s, st.s / 1609.344, st.kind, p.side > 0 ? "E" : "W", p.s0, p.s1, bmin, bmax, bury, solid, timber, open, wall, bridge, track, sim_platform_way(s.world, p));
        }
        /* a station placed from its record (data/stations_1950.json, src/scene.h): each platform as built against the stretch its record gives it. The scene builder
           keeps a recorded platform clear of streets and bridges and works out where the trains stand from it; where the engine still has to cut one short (a bridge
           on the slant, a side track across its end) the two differ, and a train may be told to stand beyond the platform's end: a line here says where to look */
        for (int i = 0; i < sc.nstations; i++) {
            const SceneStation& st = sc.stations[i]; if (!station_recorded(st)) continue;
            for (int side = 1; side >= -1; side -= 2) {
                const StationSpan& sp = side > 0 ? st.east : st.west; if (sp.b <= sp.a) continue;
                double a = 0, b = 0; for (int k = 0; k < n; k++) if (PL[k].station == i && PL[k].side == side) { a = PL[k].s0; b = PL[k].s1; }
                const double mk = st.kind == STATION_CUT || st.kind == STATION_GRADE ? 0 : side > 0 ? st.s : st.south;      /* (no train stands at a closed station) */
                if (m_abs(a - sp.a) > 0.5 || m_abs(b - sp.b) > 0.5 || (mk > 0 && (mk < a || mk > b)))
                    printf("record,%s,%s,record %.1f-%.1f,built %.1f-%.1f,the front of a train at %.1f%s\n", st.name, side > 0 ? "E" : "W", sp.a, sp.b, a, b, mk, mk > 0 && (mk < a || mk > b) ? " NOT ON IT" : "");
            }
        }
        printf("# the 'L''s stations (on the structure or the walled fill; their platforms stand on it): the rail over the ground 6.5 m to the right and to the left of the outer tracks at the station's middle; and where a station house stands out on posts with a stair each end (the Loop's and the two-track stations'), how far each stair's foot is drawn over (+) or under (-) the ground there\n");
        for (int i = 0; i < sc.nstations; i++) {
            const SceneStation& st = sc.stations[i]; if (st.kind != STATION_L && st.kind != STATION_L_STOP && st.kind != STATION_ALT_STOP && st.kind != STATION_TERMINAL) continue;
            Frame f = route_frame(rd, st.s); if (st.kind == STATION_ALT_STOP) route_alt_frame(rd, st.s, f);
            const double ll = st.kind == STATION_ALT_STOP ? 0 : route_left(rd, st.s); V3 a = f.p + f.r * 6.5, b = f.p + f.r * (ll - 6.5);
            printf("L,%s,%.2f,%d,%.2f,%.2f", st.name, st.s / 1609.344, st.kind, f.p.y - world_ground(rd, a.x, a.z), f.p.y - world_ground(rd, b.x, b.z));
            if (st.kind == STATION_ALT_STOP || (st.kind != STATION_TERMINAL && st.s < 11600)) for (int side = 1; side >= -1; side -= 2) {      /* (to Chicago Avenue: the two-track 'L') */
                if (st.kind == STATION_ALT_STOP && side > 0) continue;
                Frame F = f; if (side < 0 && st.kind != STATION_ALT_STOP) F.p = F.p + F.r * ll;
                V3 gp = F.p + F.r * (side * (4.7 + 4.5 - 0.3)); const double gy = world_ground(rd, gp.x, gp.z) - F.p.y;
                if (gy >= -3.0) { printf(",-,-"); continue; }
                for (int e = -1; e <= 1; e += 2) { V3 q = F.p + F.r * (side * (4.7 + 1.85)) + F.t * (e * (7.3 + (1.15 - gy) * 1.55)); printf(",%.2f", gy - (world_ground(rd, q.x, q.z) - F.p.y)); }
            }
            {   /* a side track (a yard's, another line's, a spur) within 1.2 m of some point of the station's width, 50 m either way, between the tracks and to 4.7 m outside
                   the outer ones. Not a fault by itself: the Loop's other track, Howard's yard leads and South Boulevard's team track run beside platforms; it says where to look */
                int hit = 0; double hs = 0, hl = 0;
                for (double q = st.s - 50; q <= st.s + 50 && st.kind != STATION_TERMINAL; q += 2.5) {
                    Frame g = route_frame(rd, q); if (st.kind == STATION_ALT_STOP && !route_alt_frame(rd, q, g)) continue;
                    const double l0 = st.kind == STATION_ALT_STOP ? -4.7 : route_left(rd, q) - 4.7;
                    for (double l = l0; l <= 4.7; l += 0.8) {
                        bool own = m_abs(l) < 1.5; for (int k = 0; k < ROUTE_TRACKS && !own && st.kind != STATION_ALT_STOP; k++) { const double tk = route_track(rd, q, k); if (tk < TRACK_ABSENT && m_abs(l - tk) < 1.5) own = true; }
                        if (own) continue;                               /* (the station's own tracks) */
                        V3 m = g.p + g.r * l; double y; if (world_side_track_height(rd, m.x, m.z, y) && m_abs(y - g.p.y) < 2.5) { if (!hit) { hs = q; hl = l; } hit++; }
                    }
                }
                if (hit) printf(",a side track within the station's width at %d points (first at s %.0f, %.1f m right)", hit, hs, hl); else printf(",no side track");
            }
            printf("\n");
        }
        printf("# the platforms beside other tracks (src/gen/old_stations.cpp: the old elevated lines'; nsl_courses.cpp: the North Shore's branch stations'): flags (32 low, 8 on posts), the deck over the ground at its corners and middle (least, most)\n");
        for (int i = 0; i < NOLD_PLATS + NNSL_PLATS; i++) {
            const ScenePlat& q = i < NOLD_PLATS ? OLD_PLATS[i] : NSL_PLATS[i - NOLD_PLATS]; if (q.sec < 0) continue;
            const bool low = (q.flags & 32) != 0; const double deck = q.y + (low ? 0.22 : 1.15);
            V3 a = {q.ax, 0, q.az}, b = {q.bx, 0, q.bz}, d = normalize(b - a), nl = {d.z, 0, -d.x}; double d0 = 1e9, d1 = -1e9, ps, pl; route_locate(rd, (a.x + b.x) / 2, (a.z + b.z) / 2, ps, pl);
            for (double u = 0; u <= 1.001; u += 0.1) for (int e = -1; e <= 1; e++) { V3 m = a + (b - a) * u + nl * (e * q.half); const double g = deck - world_ground(rd, m.x, m.z); d0 = m_min(d0, g); d1 = m_max(d1, g); }
            printf("other,%s,%d,%.2f,%.0f,%d,%.2f,%.2f\n", i < NOLD_PLATS ? "old" : "nsl", i < NOLD_PLATS ? i : i - NOLD_PLATS, ps / 1609.344, pl, q.flags, d0, d1);
        }
        printf("# the stand-in station houses (a wayside station with no building of its own): the ground under the house's corners against the rail (least, most)\n");
        for (int i = 0; i < sc.nstations; i++) {
            const SceneStation& st = sc.stations[i]; if (st.kind != STATION_STOP && st.kind != STATION_LOCAL) continue;
            Frame fh = route_frame(rd, st.s - 45); if (skyline_depot_near(fh.p.x, fh.p.z, 90)) continue;
            double hx = st.kind == STATION_LOCAL ? 3.2 : 2.2, hz = st.kind == STATION_LOCAL ? 6.0 : 3.2, lat = 9.0; double g0 = 1e9, g1 = -1e9;
            if (st.house.b > st.house.a) {      // (a station placed from its record, src/scene.h: its house where the photograph has it)
                const double deep = m_max((double)st.house.w, 3.0), d = m_max((double)st.house.d, 4.5);
                fh = route_frame(rd, (st.house.a + st.house.b) / 2); hx = deep / 2; hz = (st.house.b - st.house.a) / 2; lat = st.side < 0 ? -(TRACK_SPACING + d + hx) : d + hx;
            }
            for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { V3 q = fh.p + fh.r * (lat + a * hx) + fh.t * (b * hz); double g = world_ground(rd, q.x, q.z) - fh.p.y; g0 = m_min(g0, g); g1 = m_max(g1, g); }
            printf("house,%s,%.2f,%.2f,%.2f\n", st.name, st.s / 1609.344, g0, g1);
        }
        return 0;
    }
    if (getenv("PLATENDS")) {    /* every end of every high platform (the 'L''s island and side platforms, the North Shore's side platforms on the Evanston
                                    line, the old elevated lines' platforms; and the timber platforms beside the track north of Howard, which close
                                    their own ends), one line each, as the mesh has it (plat_ends_probe, src/world.cpp):
                                    deck, framing: a face closes the deck's end, and what stands under it; railing: one runs across the end
                                    (drawn: plat_end drew one; none is drawn where a track passes through the end); track_deck: the nearest
                                    track's centre line to any point of the deck's end, track_rail: to the railing across it (tracks whose rails
                                    lie from 4.5 m under the platform's own to 2.3 m over them); FAULT where an end is open, has no railing across
                                    it, or its railing comes within 1.62 m of a track's centre line; "track" besides where the deck's own end
                                    comes within 1.38 m of one (the platform itself stands in that track's way: the line after says how far in
                                    from the end, measured straight on, which holds for a straight platform). PLATENDS=2: the faulty ones only */
        const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const bool faultsOnly = atoi(getenv("PLATENDS")) == 2;
        world_old_platform_ends(s.world);
        const PlatEnd* E = nullptr; const int n = plat_ends(&E); const char* kinds[5] = {"island", "side", "north shore side", "old line", "timber beside the track"};
        int ends[5] = {0, 0, 0, 0, 0}, openDeck[5] = {0, 0, 0, 0, 0}, openFrame[5] = {0, 0, 0, 0, 0}, noRail[5] = {0, 0, 0, 0, 0}, foul[5] = {0, 0, 0, 0, 0};
        printf("kind,station,mi,s,lat,end,width,deck,framing,railing,drawn,track_deck,track_rail,verdict\n");
        for (int i = 0; i < n; i++) {
            const PlatEnd& e = E[i]; const V3 c = (e.a + e.b) * 0.5; double ps, pl; route_locate(rd, c.x, c.z, ps, pl);
            char name[96];
            if (e.kind == PE_OLD) snprintf(name, sizeof name, "old line %d", e.station);
            else {
                int st = e.station; if (st < 0) { double best = 1e9; for (int k = 0; k < sc.nstations; k++) if (m_abs(sc.stations[k].s - ps) < best) { best = m_abs(sc.stations[k].s - ps); st = k; } }
                snprintf(name, sizeof name, "%s", sc.stations[st].name); for (char* q = name; *q; q++) if (*q == ',') *q = ';';
            }
            const char* way = m_abs(e.out.z) > m_abs(e.out.x) ? (e.out.z < 0 ? "N" : "S") : (e.out.x > 0 ? "E" : "W");
            const double rail = c.y - 1.15; double td = 1e9, tr = 1e9;
            int tw = -1; double ty = 0;
            for (int k = 0; k <= 8; k++) { const V3 q = e.a + (e.b - e.a) * (k / 8.0); int w1; double y1; const double d = world_track_distance(rd, q.x, q.z, rail, 4.5, 2.3, 7, &w1, &y1); if (d < td) { td = d; tw = w1; ty = y1; } }
            const bool hasRail = (e.found & 4) != 0;
            if (hasRail) for (int k = 0; k <= 8; k++) { const V3 q = e.ra + (e.rb - e.ra) * (k / 8.0); tr = m_min(tr, world_track_distance(rd, q.x, q.z, rail, 4.5, 2.3)); }
            const bool od = !(e.found & 1), of = !(e.found & 2), nr = !hasRail, fl = td < 1.38 || (hasRail && tr < 1.62);
            ends[e.kind]++; openDeck[e.kind] += od; openFrame[e.kind] += of; noRail[e.kind] += nr; foul[e.kind] += fl;
            if (faultsOnly && !(od || of || nr || fl)) continue;
            char t1[24], t2[24]; if (td < 1e8) snprintf(t1, sizeof t1, "%.2f", td); else snprintf(t1, sizeof t1, "-"); if (tr < 1e8) snprintf(t2, sizeof t2, "%.2f", tr); else snprintf(t2, sizeof t2, "-");
            printf("%s,%s,%.2f,%.0f,%.1f,%s,%.2f,%s,%s,%s,%s,%s,%s,%s%s%s%s%s\n", kinds[e.kind], name, ps / 1609.344, ps, pl, way, length(e.b - e.a), od ? "OPEN" : "closed", of ? "OPEN" : "closed", hasRail ? "yes" : "none",
                   e.rail ? "yes" : "no", t1, t2, od || of || nr || fl ? "FAULT" : "ok", od ? " deck" : "", of ? " framing" : "", nr ? " railing" : "", fl ? " track" : "");
            if (fl && td < 1.38) {      /* how far in from the end the platform's width first stands 1.5 m clear of every track */
                double in = 0; for (; in < 80; in += 1.0) { double m = 1e9; for (int k = 0; k <= 8; k++) { const V3 q = e.a + (e.b - e.a) * (k / 8.0) - e.out * in; m = m_min(m, world_track_distance(rd, q.x, q.z, rail, 4.5, 2.3)); } if (m >= 1.5) break; }
                printf("#   clear of every track from %.0f m in from the end\n", in);
            }
            if (fl) { if (tw >= 10) printf("#   the nearest track: side track point %d (kind %d), its rail %.2f m %s the platform's own\n", tw - 10, BRANCH_RAILS[tw - 10].kind, m_abs(ty - rail), ty < rail ? "under" : "over"); else printf("#   the nearest track: %s\n", tw == 9 ? "the southbound Loop line" : tw == 0 ? "our own" : "another of the route's"); }
        }
        printf("# kind: ends, deck's end open, framing's end open, no railing across, a track within 1.38 m of the deck's end or 1.62 m of its railing\n");
        int tot[5] = {0, 0, 0, 0, 0};
        for (int k = 0; k < 5; k++) { printf("# %s: %d, %d, %d, %d, %d\n", kinds[k], ends[k], openDeck[k], openFrame[k], noRail[k], foul[k]); tot[0] += ends[k]; tot[1] += openDeck[k]; tot[2] += openFrame[k]; tot[3] += noRail[k]; tot[4] += foul[k]; }
        printf("# all: %d, %d, %d, %d, %d\n", tot[0], tot[1], tot[2], tot[3], tot[4]);
        printf("# triangles: the stations' mesh %d, the old lines' platforms (every section's together) %d\n", plat_ends_triangles(0), plat_ends_triangles(1));
        return 0;
    }
    if (getenv("WALLDBG")) {        /* the retaining walls of the line set up on: each side's runs (rows of 10 m walled at both ends), in metres and miles, and how high the fill stands at their ends */
        const RouteData& rd = *s.world.route;
        for (int side = -1; side <= 1; side += 2) {
            double from = -1; int runs = 0; double total = 0;
            for (double q = 0; q < rd.n * rd.step; q += 10) {
                const bool on = world_walled(rd, q, side) && world_walled(rd, q + 10, side);
                if (on && from < 0) from = q;
                if (!on && from >= 0) { printf("%s wall %.0f to %.0f m (%.3f to %.3f mi), %.0f m; bridge at its ends: %s, %s\n", side < 0 ? "left" : "right", from, q, from / 1609.344, q / 1609.344, q - from, route_bridge_weight(rd, from, 14) > 0 ? "yes" : "no", route_bridge_weight(rd, q, 14) > 0 ? "yes" : "no"); runs++; total += q - from; from = -1; }
            }
            printf("# %s: %d runs, %.0f m\n", side < 0 ? "left" : "right", runs, total);
        }
        for (int i = 0; i < rd.nspans && i < 256; i++) {      // and the bridges between walls that stand on the slant: how far along the track their abutments run for each metre out
            const RouteSpan& sp = rd.spans[i]; if (sp.kind != SPAN_BRIDGE) continue;
            const double t0 = (world_abutment_at(rd, i, 0, 5) - world_abutment_at(rd, i, 0, -5)) / 10, t1 = (world_abutment_at(rd, i, 1, 5) - world_abutment_at(rd, i, 1, -5)) / 10;
            const bool wl = world_walled(rd, sp.s0 - 12, -1) || world_walled(rd, sp.s0 - 12, 1) || world_walled(rd, sp.s1 + 12, -1) || world_walled(rd, sp.s1 + 12, 1);
            if (wl && (t0 > 0.05 || t0 < -0.05 || t1 > 0.05 || t1 < -0.05)) printf("bridge %.0f to %.0f m (%.3f mi) on the slant: %.2f, %.2f\n", sp.s0, sp.s1, sp.s0 / 1609.344, t0, t1);
        }
        return 0;
    }
    if (getenv("RAILDUMP")) {       /* side tracks against the ground: RAILDUMP=first,last,step (points of BRANCH_RAILS). For each: where it lies by the line,
                                       its rail as given, its join weight (of 15), its flags without that weight, the rail as drawn, and how far that
                                       stands above the ground asked for at the place */
        int i0 = 0, i1 = 0, st = 1; sscanf(getenv("RAILDUMP"), "%d,%d,%d", &i0, &i1, &st); const RouteData& rd = *s.world.route;
        for (int i = i0; i <= i1 && i < NBRANCH_RAILS; i += st) {
            const SceneRail& p = BRANCH_RAILS[i]; double ss, ll; route_locate(rd, p.x, p.z, ss, ll); const double y = world_side_rail_height(rd, i), g = world_ground(rd, p.x, p.z);
            printf("rail %d | %.0f %+.0f | given %.2f wj %d flags %d | drawn %.2f ground %.2f | above %+.2f\n", i, ss, ll, (double)p.y, (p.kind >> 3) & 15, p.kind & ~120, y, g, y - g);
        }
    }
    if (getenv("GRIDDUMP")) {       /* the wide grid's nodes in a box of the world, as the ground has them: GRIDDUMP=x0,z0,x1,z1 (each node: x z | s lat | level) */
        double x0 = 0, z0 = 0, x1 = 0, z1 = 0; sscanf(getenv("GRIDDUMP"), "%lf,%lf,%lf,%lf", &x0, &z0, &x1, &z1); const RouteData& rd = *s.world.route;
        for (int j = (int)floor((z0 - rd.gz0) / rd.gstep); j <= (int)ceil((z1 - rd.gz0) / rd.gstep); j++)
            for (int i = (int)floor((x0 - rd.gx0) / rd.gstep); i <= (int)ceil((x1 - rd.gx0) / rd.gstep); i++) {
                const double x = rd.gx0 + i * rd.gstep, z = rd.gz0 + j * rd.gstep; double ss, ll; route_locate(rd, x, z, ss, ll);
                printf("node %d %d  %.1f %.1f | %.0f %+.0f | %.1f\n", i, j, x, z, ss, ll, grid_at(rd, i, j) * 0.1 + rd.gbase);
            }
    }
    if (getenv("BURIED")) return rb::run(s);
    if (getenv("STANDOFF")) return rb::standoff(s);
    if (getenv("SWITCHES")) return rb::switches(s);
    if (getenv("INWATER")) return rb::inwater(s);
    if (getenv("STREETGRADES")) {   /* every street as drawn: its number, its ends' levels, its steepest piece (over 4 m or more) and where that is */
        const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route; const int total = sc.roadSec[sc.nsec]; static Vec<V3> q; bool br = false, ov = false;
        for (int r = 0; r < total; r++) {
            const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || road.n < 2 || (road.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK)) || !world_street_drawn(s.world, r, q, br, ov) || q.n < 2) continue;
            double g = 0; V3 at = q[0]; for (int i = 0, j = 1; j < q.n; j++) { const double l = hypot(q[j].x - q[i].x, q[j].z - q[i].z); if (l < 4) continue; if (fabs(q[j].y - q[i].y) / l > g) { g = fabs(q[j].y - q[i].y) / l; at = q[i]; } i = j; }
            double ss, ll; route_locate(rd, at.x, at.z, ss, ll); printf("street %d f%d %.2f %.2f %.4f %.1f %.1f %.2f %.0f\n", r, road.flags, q[0].y, q[q.n - 1].y, g, at.x, at.z, ss / 1609.344, ll);
        }
        return 0;
    }
    if (getenv("STREETLEVELS")) {   /* every street as drawn, point by point (for comparing two builds of the engine, street by street): "street r n", then "x z y" for each point */
        const SceneData& sc = *s.world.scene; const int total = sc.roadSec[sc.nsec]; static Vec<V3> q; bool br = false, ov = false;
        for (int r = 0; r < total; r++) {
            const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || road.n < 2 || (road.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK)) || !world_street_drawn(s.world, r, q, br, ov) || q.n < 2) continue;
            printf("street %d %d\n", r, q.n); for (int i = 0; i < q.n; i++) printf("%.1f %.1f %.3f\n", q[i].x, q[i].z, q[i].y);
        }
        return 0;
    }
    if (getenv("BRIDGEENDS")) {     /* every street's bridge that is not over our own track, as drawn: its ends' levels, how far it tilts, and the step at each
                                       end to the street that meets it there (a bridge met by none: ----). BRIDGEENDS=2: only those that tilt or step by 0.25 m or more */
        const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route; const int total = sc.roadSec[sc.nsec], quiet = atoi(getenv("BRIDGEENDS")); static Vec<V3> q, o; bool br = false, ov = false; int n = 0, tilted = 0, stepped = 0; double worst = 0;
        for (int r = 0; r < total; r++) {
            const SceneRoad& road = sc.roads[r];
            if (!(road.flags & ROAD_BRIDGE) || road.kind > 3 || road.n < 2 || !world_street_drawn(s.world, r, q, br, ov) || !br || ov) continue;
            double L = 0, step[2] = {-1e9, -1e9}; int by[2] = {-1, -1}; const V3 e0 = q[0], e1 = q[q.n - 1];
            for (int i = 1; i < q.n; i++) L += hypot(q[i].x - q[i - 1].x, q[i].z - q[i - 1].z);
            for (int k = 0; k < total; k++) {
                const SceneRoad& R = sc.roads[k]; if (k == r || R.kind > 3 || R.n < 2 || (R.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) continue;
                const float* p = sc.rpts + R.first * 2; bool b2 = false, o2 = false;
                for (int f = 0; f < 2; f++) for (int e = 0; e < 2; e++) {
                    const V3 E = e ? e1 : e0; const int j = f ? R.n - 1 : 0; if (hypot(p[j * 2] - E.x, p[j * 2 + 1] - E.z) > 1.0) continue;
                    if (!world_street_drawn(s.world, k, o, b2, o2) || !o.n) continue;
                    const double d = (f ? o[o.n - 1] : o[0]).y - E.y; if (by[e] < 0 || fabs(d) > fabs(step[e])) { step[e] = d; by[e] = k; }
                }
            }
            const double tilt = e1.y - e0.y; double st = 0; for (int e = 0; e < 2; e++) if (by[e] >= 0) st = fmax(st, fabs(step[e]));
            n++; if (fabs(tilt) >= 0.25) tilted++; if (st >= 0.25) stepped++; worst = fmax(worst, st);
            if (quiet == 2 && fabs(tilt) < 0.25 && st < 0.25) continue;
            double ss, ll; route_locate(rd, (e0.x + e1.x) / 2, (e0.z + e1.z) / 2, ss, ll);
            const int cr = world_bridge_crosses(s.world, r); printf("bridge %5d over %s kind %d wide %4.1f long %4.0f m at %6.2f mi %+5.0f m: ends %.2f and %.2f, tilt %+.2f (%.1f%%); street at them", r, cr == 3 ? "water+rail" : cr == 2 ? "rail" : cr ? "water" : "-", road.kind, road.width, L, ss / 1609.344, ll, e0.y, e1.y, tilt, 100 * fabs(tilt) / fmax(L, 0.1));
            for (int e = 0; e < 2; e++) { if (by[e] < 0) printf(" ----"); else printf(" %+.2f", step[e]); } printf("\n");
        }
        printf("bridges %d; tilted by 0.25 m or more: %d; a step of 0.25 m or more at an end: %d; the greatest step %.2f m\n", n, tilted, stepped, worst);
        return 0;
    }
    if (getenv("ROADX")) {          /* a street against the ground it lies on: ROADX=road (its number in the scene: ROADDUMP). For each point of the
                                       street as drawn: its place along the line and to the side of it, the roadway's level, and how far the ground as
                                       it is asked for (world_ground: before the ground is cut for the street) stands above that at its middle, at
                                       both kerbs and 4 m beyond each */
        const int r = atoi(getenv("ROADX")); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const SceneRoad& road = sc.roads[r]; const float* p = sc.rpts + road.first * 2;
        printf("road %d kind %d flags %d width %.1f n %d\n", r, road.kind, road.flags, road.width, road.n);
        for (int i = 0; i + 1 < road.n; i++) {
            const double ax = p[i * 2], az = p[i * 2 + 1], bx = p[i * 2 + 2], bz = p[i * 2 + 3], L = hypot(bx - ax, bz - az); const int n = (int)(L / 5) + 1;
            for (int q = 0; q < n; q++) {
                const double x = ax + (bx - ax) * q / n, z = az + (bz - az) * q / n, nx = -(bz - az) / L, nz = (bx - ax) / L, hw = road.width / 2; double ss, ll; route_locate(rd, x, z, ss, ll);
                const double y = world_road_ground(s.world, x, z);
                printf("  (%.1f, %.1f) s %.0f lat %+.1f  road %.2f | ground over it: far left %+.2f, left kerb %+.2f, middle %+.2f, right kerb %+.2f, far right %+.2f\n", x, z, ss, ll, y,
                       world_ground(rd, x + nx * (hw + 4), z + nz * (hw + 4)) - y, world_ground(rd, x + nx * hw, z + nz * hw) - y, world_ground(rd, x, z) - y, world_ground(rd, x - nx * hw, z - nz * hw) - y, world_ground(rd, x - nx * (hw + 4), z - nz * (hw + 4)) - y);
            }
        }
        return 0;
    }
    if (getenv("GROUNDDBG")) {      /* the ground and the street's level under our track and the southbound one, along a stretch: "s0,s1" */
        double a0 = 0, a1 = 0; sscanf(getenv("GROUNDDBG"), "%lf,%lf", &a0, &a1); const RouteData& rd = *s.world.route;
        for (double q = a0; q <= a1; q += 4) {
            Frame f = route_frame(rd, q); double sb = route_southbound(rd, q); V3 l = f.p + f.r * sb;
            printf("s %.0f rail %.2f left %.1f sb %.1f | ours: ground %.2f road %.2f | southbound: ground %.2f road %.2f | bridge %.0f\n", q, f.p.y, route_left(rd, q), sb,
                   f.p.y - world_ground(rd, f.p.x, f.p.z), f.p.y - world_road_ground(s.world, f.p.x, f.p.z), f.p.y - world_ground(rd, l.x, l.z), f.p.y - world_road_ground(s.world, l.x, l.z), route_bridge_weight(rd, q, 0));
        }
        return 0;
    }
    if (getenv("GROUNDAT")) {       /* the ground over the formation on a net along and across the track: GROUNDAT=s0,s1,step,lat0,lat1,step (one line for each distance along; metres out from our track, left -) */
        double a[6] = {0, 0, 5, -20, 20, 1}; sscanf(getenv("GROUNDAT"), "%lf,%lf,%lf,%lf,%lf,%lf", a, a + 1, a + 2, a + 3, a + 4, a + 5); const RouteData& rd = *s.world.route;
        printf("%9s", "s"); for (double l = a[3]; l <= a[4] + 1e-6; l += a[5]) printf(" %6.1f", l); printf("   rail\n");
        for (double q = a[0]; q <= a[1] + 1e-6; q += a[2]) { const Frame f = route_frame(rd, q); printf("%9.1f", q); for (double l = a[3]; l <= a[4] + 1e-6; l += a[5]) { const V3 w = f.p + f.r * l; printf(" %6.2f", world_ground(rd, w.x, w.z) - world_form_level(rd, q)); } printf(" %6.2f\n", f.p.y); }
        return 0;
    }
    if (getenv("RUNSINTO")) {    /* the player's Electroliner driven over the line at every hour from every mile asked for: which of the computer's trains on its own track it runs into, or comes within 60 m of.
                                    RUNSINTO=dir,hour0,hour1,step hours,share of the limit,mile0,mile1,step miles[,most m/s]. It calls nowhere and brakes for nobody; nothing is drawn. */
        double a[9] = {-1, 6, 23, 1, 0.95, 92, 92, 10, 40}; sscanf(getenv("RUNSINTO"), "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8);
        const RouteData& rd = *s.world.route; const int dir = a[0] < 0 ? -1 : 1; int runs = 0, hit = 0, ahead = 0, waiting = 0; WORLD_NO_BUILD = true; sim_other_trains(true);
        for (double m = a[5]; m <= a[6] + 1e-6; m += a[7]) for (double h = a[1]; h <= a[2] + 1e-6; h += a[3]) {
            sim_configure(dir > 0 ? 0 : 26, dir > 0 ? 26 : 0, 1950, spots_doy(), h * 3600, spots_dst(spots_doy())); runs++;
            s.train.s = m_min(m * 1609.344, route_length(rd) - 400); s.train.dir = dir; s.train.v = 0; bool in[NSL_MAX_TRAINS] = {false}; int was[NSL_MAX_TRAINS] = {0}; bool seen[2000] = {false}, past[2000] = {false};
            for (double tt = 0; tt < 7200 && (dir < 0 ? s.train.s > ROUTE_HOWARD + 400 : s.train.s < route_length(rd) - 400); tt += 0.5) {
                double v = m_min(m_min(sim_limit_at(s.train.s, dir), a[8]) * a[4], tt * 0.6), keep = s.train.s + dir * v * 0.5; sim_step(0.5); s.train.s = keep; s.train.v = dir * v; s.train.dir = dir; const double my1 = keep, my0 = keep - dir * TRAIN_LENGTH;
                for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, ov, l; int d; if (!nsl_train(s.nsl, k, f, d, ov, l) || d != dir) { in[k] = false; continue; }
                    if (getenv("RUNSWHO") && s.nsl.trains[k].no == atoi(getenv("RUNSWHO")) && (int)(tt * 2) % 10 == 0) printf("    %.0f s: mine %.0f at %.1f m/s; No. %d front %.0f, %.1f m/s, stop in %.0f, late %.0f\n", tt, my1, v, s.nsl.trains[k].no, f, ov, s.nsl.trains[k].stop, nsl_late(s.nsl, k));
                    const NslTrain& t = s.nsl.trains[k]; if (t.no != was[k]) { was[k] = t.no; in[k] = false; } if (t.clear || t.aside) { in[k] = false; if (t.clear && m_max((f - d * l - my1) * dir, (my0 - f) * dir) < 0 && !past[t.no % 2000]) { past[t.no % 2000] = true; waiting++; } continue; }
                    const double r = f - d * l, gap = m_max((r - my1) * dir, (my0 - f) * dir);      /* (from my front to its rear, or from its front to my rear; under 0 the two are in one another) */
                    if ((r - my1) * dir > 0 && gap < 3500 && t.no >= 0 && t.no < 2000 && !seen[t.no]) { seen[t.no] = true; ahead++; }
                    if (gap < 60 && !in[k]) { in[k] = true; if (gap < 0 || (r - my1) * dir > 0) { hit++; printf("  %s from %.1f mi at %02d:%02d: No. %d (%s) %s at %.2f mi after %.1f min, mine %.0f mph, its %.0f mph\n", dir < 0 ? "south" : "north", m, (int)h, (int)(h * 60 + 0.5) % 60, t.no,
                        t.freight ? "freight" : t.electro ? "Electroliner" : t.kind == 0 ? "limited" : t.kind == 1 ? "express" : "local", gap < 0 ? "run into" : "within 60 m", s.train.s / 1609.344, tt / 60, v * 2.237, ov * 2.237); } }
                    if (gap > 200) in[k] = false; } } }
        printf("%d runs: %d trains met on my own track, %d in sight ahead of me on it, %d gone by standing in a passing track\n", runs, hit, ahead, waiting);
        return 0;
    }
    if (getenv("NSLLIST")) {     /* a scheduled southbound run from Milwaukee driven at the limits: which trains it finds on its track. NSLLIST=train no,hour[,share of the limit] */
        int no = 800; double hour = 8, share = 0.95; sscanf(getenv("NSLLIST"), "%d,%lf,%lf", &no, &hour, &share);
        const RouteData& rd = *s.world.route;
        sim_other_trains(true); sim_player_train(no);
        int from = 0; for (int f = 40; f > 0; f--) { sim_configure(f, 0, 1950, 157, hour * 3600, 1); if (s.train.s > route_length(rd) - 3000 && s.train.dir < 0) { from = f; break; } }
        printf("No. %d from stop %d: front at %.1f mi, heading %s, %02d:%02d\n", no, from, s.train.s / 1609.344, s.train.dir < 0 ? "south" : "north", (int)hour, (int)(hour * 60) % 60);
        double lastNear = -1e9, lastSide = -1e9, lastAhead = -1e9; bool shotDone = false;
        for (double tt = 0; tt < 7200 && s.train.s > ROUTE_HOWARD; tt += 0.5) {
            double v = m_min(sim_limit_at(s.train.s, -1), 40.0) * share; if (tt < 20) v *= tt / 20;
            double keep = s.train.s - v * 0.5; sim_step(0.5); s.train.s = keep; s.train.v = -v; s.train.dir = -1;
            for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, ov, l; int d; if (!nsl_train(s.nsl, k, f, d, ov, l)) continue;
                double gap = (s.train.s - (f + l)) ;      // from my front to its rear, both southbound
                const NslTrain& nt = s.nsl.trains[k];
                if (d < 0 && nt.clear && gap > 60 && gap < 190 && !shotDone) { shotDone = true; s.camCustom = false; s.camera = CAM_CAB; world_update(s.world, s.train.s, 0); sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/siding_pass_cab.png", dir); png_write(path, soft_pixels(), W, H);
                    s.camCustom = true; s.camS = 60; s.camR = 14; s.camH = 7; s.lookS = -70; s.lookR = -6; s.lookH = 1.5; sim_draw(W, H); snprintf(path, sizeof path, "%s/siding_pass_side.png", dir); png_write(path, soft_pixels(), W, H); s.camCustom = false;
                    printf("  (pictures taken at %.1f mi: No. %d standing in a passing track %.0f m ahead)\n", s.train.s / 1609.344, nt.no, gap); }
                if (d < 0 && !nt.aside && !nt.clear && gap > 0 && gap < 6000 && tt - lastAhead > 120) { lastAhead = tt; printf("  after %.1f min at %.1f mi: No. %d on the main %.0f m ahead at %.0f mph\n", tt / 60, s.train.s / 1609.344, nt.no, gap, ov * 2.237); }
                if (d < 0 && (nt.aside || nt.clear) && gap > -3000 && gap < 14000 && tt - lastSide > 45) { lastSide = tt; printf("  after %.1f min at %.1f mi: No. %d %s at %.2f mi, %.0f mph, %.0f m %s\n", tt / 60, s.train.s / 1609.344, nt.no, nt.clear ? "standing in the passing track" : "making for / on a passing track", f / 1609.344, ov * 2.237, m_abs(gap), gap > 0 ? "ahead" : "behind"); }
                if (d < 0 && !nt.clear && gap > -l - 60 && gap < 400 && tt - lastNear > 60) { lastNear = tt; printf("  after %.0f min at %.1f mi (doing %.0f mph): No. %d %s, %d cars, %.0f m ahead on my track, itself at %.0f mph\n", tt / 60, s.train.s / 1609.344, v * 2.237, s.nsl.trains[k].no, s.nsl.trains[k].electro ? "Electroliner" : "coaches", s.nsl.trains[k].cars, gap, ov * 2.237); } }
        }
        printf("reached Howard after %.0f min\n", 0.0 + (s.clock - hour * 3600) / 60);
        return 0;
    }
    if (getenv("NSLNORTH")) {     /* a scheduled southbound run from Milwaukee driven at the limits: which trains it finds on its track. NSLLIST=train no,hour[,share of the limit] */
        int no = 800; double hour = 8, share = 0.95; sscanf(getenv("NSLNORTH"), "%d,%lf,%lf", &no, &hour, &share);
        const RouteData& rd = *s.world.route;
        sim_other_trains(true); sim_player_train(no);
        int from = 0; sim_configure(0, 40, 1950, 157, hour * 3600, 1); s.train.s = ROUTE_HOWARD + 300; s.train.dir = 1;
        printf("No. %d from stop %d: front at %.1f mi, heading %s, %02d:%02d\n", no, from, s.train.s / 1609.344, s.train.dir < 0 ? "south" : "north", (int)hour, (int)(hour * 60) % 60);
        double lastNear = -1e9, lastSide = -1e9, lastAhead = -1e9; bool shotDone = false;
        for (double tt = 0; tt < 7200 && s.train.s < route_length(rd) - 9000; tt += 0.5) {
            double v = m_min(sim_limit_at(s.train.s, 1), 40.0) * share; if (tt < 20) v *= tt / 20;
            double keep = s.train.s + v * 0.5; sim_step(0.5); s.train.s = keep; s.train.v = v; s.train.dir = 1;
            if (getenv("NSLNEAR") && (int)(tt * 2) % 1200 == 0) {      /* every ten minutes: the nearest northbound train ahead, wherever it is */
                double best = 1e12; int bn = 0; double bv = 0; for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, ov, l; int d; if (!nsl_train(s.nsl, k, f, d, ov, l) || d < 0 || f - l < s.train.s) continue; if (f - l - s.train.s < best) { best = f - l - s.train.s; bn = s.nsl.trains[k].no; bv = ov; } }
                if (bn) printf("  (%.0f min, %.1f mi: the nearest northbound train ahead is No. %d, %.1f km on, at %.0f mph)\n", tt / 60, s.train.s / 1609.344, bn, best / 1000, bv * 2.237); else printf("  (%.0f min, %.1f mi: no northbound train ahead)\n", tt / 60, s.train.s / 1609.344); }
            for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, ov, l; int d; if (!nsl_train(s.nsl, k, f, d, ov, l)) continue;
                double gap = ((f - l) - s.train.s);      // from my front to its rear, both northbound
                const NslTrain& nt = s.nsl.trains[k];
                if (d > 0 && nt.clear && gap > 60 && gap < 190 && !shotDone) { shotDone = true; s.camCustom = false; s.camera = CAM_CAB; world_update(s.world, s.train.s, 0); sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/siding_passN_cab.png", dir); png_write(path, soft_pixels(), W, H);
                    s.camCustom = true; s.camS = -60; s.camR = 14; s.camH = 7; s.lookS = 70; s.lookR = -6; s.lookH = 1.5; sim_draw(W, H); snprintf(path, sizeof path, "%s/siding_passN_side.png", dir); png_write(path, soft_pixels(), W, H); s.camCustom = false;
                    printf("  (pictures taken at %.1f mi: No. %d standing in a passing track %.0f m ahead)\n", s.train.s / 1609.344, nt.no, gap); }
                if (d > 0 && !nt.aside && !nt.clear && gap > 0 && gap < 6000 && tt - lastAhead > 120) { lastAhead = tt; printf("  after %.1f min at %.1f mi: No. %d on the main %.0f m ahead at %.0f mph\n", tt / 60, s.train.s / 1609.344, nt.no, gap, ov * 2.237); }
                if (d > 0 && (nt.aside || nt.clear) && gap > -3000 && gap < 14000 && tt - lastSide > 45) { lastSide = tt; printf("  after %.1f min at %.1f mi: No. %d %s at %.2f mi, %.0f mph, %.0f m %s\n", tt / 60, s.train.s / 1609.344, nt.no, nt.clear ? "standing in the passing track" : "making for / on a passing track", f / 1609.344, ov * 2.237, m_abs(gap), gap > 0 ? "ahead" : "behind"); }
                if (d > 0 && !nt.clear && gap > -l - 60 && gap < 400 && tt - lastNear > 60) { lastNear = tt; printf("  after %.0f min at %.1f mi (doing %.0f mph): No. %d %s, %d cars, %.0f m ahead on my track, itself at %.0f mph\n", tt / 60, s.train.s / 1609.344, v * 2.237, s.nsl.trains[k].no, s.nsl.trains[k].electro ? "Electroliner" : "coaches", s.nsl.trains[k].cars, gap, ov * 2.237); } }
        }
        printf("reached Milwaukee's edge after %.0f min\n", 0.0 + (s.clock - hour * 3600) / 60);
        return 0;
    }
    if (getenv("LOCALTEST")) {   /* the player in a slow local from Lake Bluff southbound: is it ordered into a passing track, does the express go by, is it released */
        const RouteData& rd = *s.world.route;
        sim_other_trains(true); sim_consist(2); sim_player_train(708);
        int from = 0; for (int f = 40; f > 0; f--) { sim_configure(f, 0, 1950, 157, 8.9 * 3600, 1); if (s.train.s > route_length(rd) - 3000 && s.train.dir < 0) { from = f; break; } }
        int pd = atoi(getenv("LOCALTEST")) > 0 ? 1 : -1;
        if (pd > 0) { sim_player_train(0); sim_configure(0, 40, 1950, 157, 8.0 + 36.5 / 60 > 0 ? (8 * 3600 + 36 * 60 + 30) : 0, 1); }
        s.train.s = pd > 0 ? 40000 : 59500; s.train.dir = pd; double v = 0; int last = -1; double waited = 0; (void)from;
        for (double tt = 0; tt < 3600; tt += 0.5) {
            double od; int ono; int st = nsl_order(&od, &ono);
            const double (*sd)[2]; nsl_sidings(&sd);
            double want = m_min(sim_limit_at(s.train.s, pd), 40.0) * 0.30;                    // a slow local
            if (st == 1 || st == 2) { double stopAt = !route_aside ? s.train.s : pd < 0 ? route_aside[PASS_A] + route_aside[PASS_TURN] + 22 : route_aside[PASS_B] - route_aside[PASS_TURN] - 22; double left = (stopAt - s.train.s) * pd; want = m_min(want, m_sqrt(m_max(2 * 0.8 * (left - 0.5), 0.0))); }      // obey: stop in the passing track
            if (st == 2) want = 0;
            v += m_clamp(want - v, -0.6, 0.35);
            double keep = s.train.s + pd * v * 0.5; sim_step(0.5); s.train.s = keep; s.train.v = pd * v; s.train.dir = pd;
            if (st == 2) waited += 0.5;
            if (st != last) { printf("  %5.1f min at %.2f mi (%.0f mph): order stage %d%s, No. %d, switch %.0f m ahead; my track is %.2f m from our line (southbound main %.2f)\n", tt / 60, s.train.s / 1609.344, v * 2.237, st, st == 1 ? " TAKE THE PASSING TRACK" : st == 2 ? " IN THE CLEAR, WAIT" : st == 3 ? " PROCEED" : "", ono, od, pd < 0 ? route_player_southbound(rd, s.train.s) : route_player_northbound(rd, s.train.s), pd < 0 ? route_southbound(rd, s.train.s) : 0.0); last = st; }
            for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, ov, l; int d; if (!nsl_train(s.nsl, k, f, d, ov, l) || d != pd) continue;
                double gap = m_abs(f - s.train.s); if (gap < 40 && st != 0 && (int)(tt * 2) % 20 == 0) printf("        No. %d alongside at %.2f mi doing %.0f mph (I am %s)\n", s.nsl.trains[k].no, f / 1609.344, ov * 2.237, st == 2 ? "standing in the passing track" : "moving"); }
            if (last == 0 && tt > 600 && waited > 0) break;
        }
        printf("waited %.1f min in the passing track\n", waited / 60);
        sim_consist(0); return 0;
    }
    if (getenv("CTAHEIGHT")) {   /* each course's own height against the track as drawn under it: where a train would float or sink */
        sim_other_trains(true); sim_configure(0, 3, 1950, 157, 9 * 3600, 1);
        const RouteData& rd = *s.world.route;
        for (int pi = 0; pi < CTA_NPATHS; pi++) {
            const CtaPath& P = CTA_PATHS[pi]; double worst = 0; int nbad = 0, none = 0, run0 = -1; double runMax = 0;
            printf("%s:\n", P.name);
            for (int k = 0; k <= P.n; k += 2) {
                double diff = 0; bool have = false;
                if (k < P.n) {
                    const CtaPathPt& a = P.pt[k]; double y;
                    if (cta_col(a) >= 0 && cta_col(a) < 4) { y = route_frame(rd, a.s).p.y; have = true; }
                    else if (cta_col(a) == 4) { Frame f; if (route_alt_frame(rd, a.s, f)) { y = f.p.y; have = true; } }
                    else if (world_side_track_height(rd, a.x, a.z, y)) have = true; else none++;
                    if (have) diff = a.y - y;
                }
                bool bad = have && (diff > 0.25 || diff < -0.25);
                if (bad) { nbad++; if (run0 < 0) { run0 = k; runMax = 0; } if (m_abs(diff) > m_abs(runMax)) runMax = diff; if (m_abs(diff) > m_abs(worst)) worst = diff; }
                else if (run0 >= 0) {
                    double sc, lat; route_locate(rd, P.pt[run0].x, P.pt[run0].z, sc, lat);
                    printf("   %4.0f m of course from %5.0f m along it: train %+.1f m from the rails (near %.2f mi of our line, %+.0f m to the side)\n", (k - run0) * P.step, run0 * P.step, runMax, sc / 1609.344, lat);
                    run0 = -1;
                }
            }
            printf("   worst %+.2f m; %d of %d points off by more than 0.25 m; %d on no drawn track\n", worst, nbad, P.n / 2, none);
        }
        return 0;
    }
    if (getenv("FIELDSOFF")) FIELDS_OFF = true;          /* (the country without its fields, to weigh them) */
    if (getenv("GLASSCHECK")) {      /* every bay of the glasshouses on its ground (src/farm.h): the ground through its floor, a wall that does not reach the ground, a gap or an overlap where two bays meet, a side or an end left open, two on one place; and the triangles they take */
        const RouteData& rd = *s.world.route; int n = 0, faults = 0, walls = 0, joints = 0; double through = -1e9, hang = -1e9, step = 0, gap = 0, deep = 0; long tri[2][2] = {{0, 0}, {0, 0}}, verts[2] = {0, 0}, most = 0; world_stand_ready(s.world, 0, route_length(rd));      // (against the ground as it is drawn)
        for (int i = 0; i < NFARMS; i++) {
            if (FARMS[i].kind != FARM_GLASS) continue;
            const Farm f = farm_at(i); const GlassBay b = glass_bay(rd, i); n++; double ss, lat; route_locate(rd, f.x, f.z, ss, lat); double t = -1e9, u = -1e9, open = 0;
            auto X = [&](double l, double w) { return V3{f.x + f.ex * l - f.ez * w, 0, f.z + f.ez * l + f.ex * w}; };
            auto base = [&](double l, double w) { const double a = (l - b.l0) / (b.l1 - b.l0), c = (w - b.w0) / (b.w1 - b.w0); return (b.h[0] * (1 - a) + b.h[1] * a) * (1 - c) + (b.h[3] * (1 - a) + b.h[2] * a) * c; };
            for (int j = 0; j <= 40; j++) for (int k = 0; k <= 10; k++) {
                const double l = b.l0 + (b.l1 - b.l0) * j / 40, w = b.w0 + (b.w1 - b.w0) * k / 10; const V3 q = X(l, w); const double g = world_stand(rd, q.x, q.z) - base(l, w); t = fmax(t, g - 0.22);
                if (j == 0 || j == 40 || k == 0 || k == 10) u = fmax(u, b.foot - g - 0.22);
            }
            for (int side = 0; side < 2; side++) {      // along each side: another bay there, or a wall
                walls += b.non[side] == 0; joints += b.non[side];
                for (int k = 0; k < b.non[side]; k++) for (int j = 0; j < NFARMS; j++) {
                    if (j == i || FARMS[j].kind != FARM_GLASS || hypot(FARMS[j].x - f.x, FARMS[j].z - f.z) > 75) continue;
                    const Farm o = farm_at(j); const GlassBay c = glass_bay(rd, j); const double dx = o.x - f.x, dz = o.z - f.z, a = dx * f.ex + dz * f.ez, d = dz * f.ex - dx * f.ez;
                    if ((d > 0) != (side == 1) || fabs(a - (b.on[side][k][0] + b.on[side][k][1]) / 2) > 0.01 || fabs(d) - (f.wid + o.wid) / 2 > 0.9) continue;
                    const double turn = o.ex * f.ex + o.ez * f.ez > 0 ? 1 : -1, near = d > 0 ? d + (turn > 0 ? c.w0 : -c.w1) : d + (turn > 0 ? c.w1 : -c.w0); gap = fmax(gap, fabs(near - (side ? b.w1 : b.w0)));
                    const double m = (fmax(b.l0, b.on[side][k][0]) + fmin(b.l1, b.on[side][k][1])) / 2; const double lo = (m - a) * turn, wo = turn > 0 ? (d > 0 ? c.w0 : c.w1) : (d > 0 ? c.w1 : c.w0);
                    const double A = (lo - c.l0) / (c.l1 - c.l0), C = (wo - c.w0) / (c.w1 - c.w0), other = (c.h[0] * (1 - A) + c.h[1] * A) * (1 - C) + (c.h[3] * (1 - A) + c.h[2] * A) * C; step = fmax(step, fabs(other - base(m, side ? b.w1 : b.w0)));
                }
            }
            for (int j = 0; j < i; j++) {               // no two of them on one place, but for a hand's breadth at a corner
                if (FARMS[j].kind != FARM_GLASS || hypot(FARMS[j].x - f.x, FARMS[j].z - f.z) > 75) continue;
                const Farm o = farm_at(j); int in = 0; for (int p = 0; p <= 30; p++) for (int q = 0; q <= 8; q++) { const V3 y = X(b.l0 + 0.6 + (b.l1 - b.l0 - 1.2) * p / 30, b.w0 + 0.6 + (b.w1 - b.w0 - 1.2) * q / 8); const double dx = y.x - o.x, dz = y.z - o.z; if (fabs(dx * o.ex + dz * o.ez) < o.len / 2 && fabs(dz * o.ex - dx * o.ez) < o.wid / 2) in++; }
                if (in) { open = in; if (faults < 20) printf("  FAULT two glasshouses on one place at x %.0f z %.0f and x %.0f z %.0f\n", f.x, f.z, o.x, o.z); }
            }
            for (int c = 0; c < 2; c++) { MeshBuilder mb; farm_glasshouse(mb, V3{0, 0, 0}, f, b, c); tri[c][0] += mb.io.n / 3; tri[c][1] += mb.ib.n / 3; verts[c] += mb.v.n; if (c && (mb.io.n + mb.ib.n) / 3 > most) most = (mb.io.n + mb.ib.n) / 3; mb.clear(); }
            const bool bad = t > 0 || u > 0 || open; faults += bad; through = fmax(through, t); hang = fmax(hang, u); deep = fmin(deep, b.foot); if (b.foot < -1.2) printf("  high-standing: %.2f mi, %.0f m off, walls %.2f m down\n", ss / 1609.344, lat, -b.foot);
            if (bad) printf("  FAULT at %.2f mi, %.0f m off (x %.0f z %.0f, %.0f by %.0f m): the ground %.2f m over its floor, %.2f m under its wall's foot; corners %.2f %.2f %.2f %.2f\n", ss / 1609.344, lat, f.x, f.z, f.len, f.wid, t, u, b.h[0], b.h[1], b.h[2], b.h[3]);
        }
        printf("glasshouses: %d bays, faults %d; %d sides with a wall, %d with another bay; the highest ground %.2f m under a floor, the lowest %.2f m over a wall's foot; where two meet: %.3f m apart at most, %.3f m of a step\n", n, faults, walls, joints, -through, -hang, gap, step);
        printf("near: %ld solid and %ld glass triangles, %ld corners, %ld in the largest bay; far: %ld and %ld, %ld corners\n", tri[1][0], tri[1][1], verts[1], most, tri[0][0], tri[0][1], verts[0]);
        return faults ? 1 : 0;
    }
    if (getenv("FIELDCHECK")) return fc::run(s);      /* FIELDCHECK=s0,s1[,doy]: the farm land's ground there (src/fields.h), cut against whole: no gap, no overlap, no row twice */
    if (getenv("WATERAUDIT")) return water_audit(s, getenv("WATERAUDIT"));      /* the water against its mapped outlines (above; tools/water_audit.py) */
    if (getenv("XINGAUDIT")) {    /* streets cut off at the tracks' bed without a crossing: miles, metres out from our track, kind */
        extern int world_trackbed_cuts(const World& w, double* out, int cap);
        static double o[3 * 400]; int n = world_trackbed_cuts(s.world, o, 400);
        printf("%d streets cut off at the tracks' bed:\n", n);
        for (int k = 0; k < n; k++) printf("  %.2f mi (s = %.0f)  %.1f m out  kind %d\n", o[k * 3] / 1609.344, o[k * 3], o[k * 3 + 1], (int)o[k * 3 + 2]);
        return 0;
    }
    { extern bool TRAFFIC_OLD_STOP; if (getenv("OLD_STOP")) TRAFFIC_OLD_STOP = true; }
    if (getenv("GATES")) {     /* every gated crossing in turn (or GATES=first,last[,hour]): a train stands 400 m off, then comes through at 15 m/s. While the gates are
                                  fully down: how far short of its arm the front of each standing vehicle is, and any vehicle whose front is past its arm and
                                  which is still short of the far side of the crossing more than 4 s after the gates came down. */
        int first = 0, last = 100000; double hour = 12; sscanf(getenv("GATES"), "%d,%d,%lf", &first, &last, &hour);
        const SceneData& sc = *s.world.scene; int bad = 0, stood = 0, through = 0; double nearest = 1e9, furthest = -1e9, sum = 0;
        for (int ci = first; ci < sc.ncross && ci < MAX_CROSSINGS && ci <= last; ci++) {
            sim_other_trains(false); sim_configure(0, 3, 1950, 157, hour * 3600, 1);
            double at = sc.cross[ci].s; s.train.s = at - 900; s.train.v = 0; s.train.lever = -1;
            for (double tt = 0; tt < 25; tt += 0.05) { sim_step(0.05); s.train.s = at - 900; s.train.v = 0; }
            double down = -1; static double inside[20000]; int worst = -1; double worstT = 0, worstArm = 0, first = 1e9, deepest = 1e9;
            for (int i = 0; i < 20000; i++) inside[i] = 0;
            for (double tt = 0; tt < 75; tt += 0.05) {
                sim_step(0.05); s.train.s = at - 900 + 15 * tt; s.train.v = 15;
                if (s.crossings[ci].gate < 0.99) { down = -1; continue; }
                if (down < 0) down = tt;
                int n = traffic_count(*s.traffic); if (n > 20000) n = 20000;
                for (int i = 0; i < n; i++) {
                    if (!traffic_active(*s.traffic, i)) continue;
                    double o[18]; traffic_car_state(*s.traffic, i, s.clock, o);
                    if ((int)o[14] != ci) { inside[i] = 0; continue; }
                    V3 fw; traffic_car(*s.traffic, sc, i, fw);
                    double front = o[16] - o[17] - o[15];                  /* its front, short of the arm */
                    if (front < -0.5 && tt - down > 4) { inside[i] += 0.05; if (inside[i] > worstT) { worstT = inside[i]; worst = i; worstArm = o[15]; } }
                    if (o[16] > 0 && traffic_car_speed(*s.traffic, i) < 0.05 && tt - down > 6) deepest = m_min(deepest, front);      /* standing short of the tracks: how far its front is from its arm (negative: through it) */
                    if (front > -30 && front < 40 && o[16] > 0 && traffic_car_speed(*s.traffic, i) < 0.05 && m_abs(tt - down - 8) < 0.026) first = m_min(first, front);
                }
            }
            if (worstT > 1.0) { bad++; printf("  crossing %d (%.2f mi, %s): car %d was past its arm for %.1f s with the gates down (arm %.1f m out)\n", ci, at / 1609.344, sc.cross[ci].name ? sc.cross[ci].name : "", worst, worstT, worstArm); }
            if (first < 1e8) { stood++; sum += first; nearest = m_min(nearest, first); furthest = m_max(furthest, first); }
            if (deepest < -0.5) { through++; printf("  crossing %d (%.2f mi, %s): a vehicle stood with its front %.1f m through its arm\n", ci, at / 1609.344, sc.cross[ci].name ? sc.cross[ci].name : "", -deepest); }
        }
        printf("gated crossings with a vehicle past its arm while the gates were down: %d\n", bad);
        printf("gated crossings where a vehicle stood with its front through its arm: %d\n", through);
        if (stood) printf("crossings with a vehicle waiting 8 s after the gates came down: %d; the first one's front %.1f to %.1f m short of its arm, %.1f on average\n", stood, nearest, furthest, sum / stood);
        return 0;
    }
    if (getenv("VANISH")) {       /* road vehicles that disappear or appear in sight of our track: VANISH=s0,s1[,step,hour,seconds,reach]. A train stands every `step` metres from
                                     s0 to s1, every vehicle is followed for `seconds`, and each jump of more than 30 m in a tenth of a second that begins or ends within
                                     `reach` metres of our track is counted, by place. (A vehicle at its path's end goes back to its start.) */
        double s0 = 0, s1 = 0, step = 700, hour = 12, run = 60, reach = 60; sscanf(getenv("VANISH"), "%lf,%lf,%lf,%lf,%lf,%lf", &s0, &s1, &step, &hour, &run, &reach);
        const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; if (s1 <= s0) s1 = route_length(rd);
        struct Spot { double s, lat; int gone, come; }; static Spot spot[2000]; int nspot = 0, gone = 0, come = 0;
        for (double at = s0; at < s1; at += step) {
            sim_other_trains(false); sim_configure(0, 3, 1950, 157, hour * 3600, 1); const int n = traffic_count(*s.traffic); V3* was = (V3*)calloc((size_t)n + 1, sizeof(V3)); bool any = false;
            for (double tt = 0; tt < run; tt += 0.1) {
                s.train.s = at; s.train.v = 0; s.train.lever = -1; sim_step(0.1);
                for (int i = 0; i < n; i++) {
                    if (!traffic_active(*s.traffic, i)) continue;
                    V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw); const V3 q = was[i]; was[i] = p;
                    if (!any || (p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z) < 900) continue;
                    for (int e = 0; e < 2; e++) {
                        const V3 c = e ? p : q; double cs, cl; route_locate(rd, c.x, c.z, cs, cl);
                        if (cs < at - step / 2 || cs >= at + step / 2 || cl > reach || cl < route_left(rd, cs) - reach) continue;
                        (e ? come : gone)++; int k = 0; while (k < nspot && !(m_abs(spot[k].s - cs) < 15 && m_abs(spot[k].lat - cl) < 15)) k++;
                        if (k == nspot) { if (nspot == 2000) continue; spot[nspot++] = {cs, cl, 0, 0}; }
                        (e ? spot[k].come : spot[k].gone)++;
                    }
                }
                any = true;
            }
            free(was);
        }
        for (int k = 0; k < nspot; k++) printf("  %.2f mi, %+.0f m: %d disappeared, %d appeared\n", spot[k].s / 1609.344, spot[k].lat, spot[k].gone, spot[k].come);
        printf("vehicles within %.0f m of our track: %d disappeared, %d appeared, at %d places\n", reach, gone, come, nspot);
        return 0;
    }
    if (getenv("GHOSTSCENE")) {   /* GHOSTSCENE=hour,doy,s,eyeS,eyeLat,eyeH,lookS,lookLat: who is out near s then; a wide view from the eye given
                                     (along the line, off it, over the rail) toward the look point (ghost_wide.png, with each one's place printed as
                                     pixels), then each of the first four seen close from the track (ghost_zoom_k.png: 9 degrees, from 4 m over the
                                     rail at the nearest point of the line) */
        double hour = 20, doy = 304, at = 19700, es = 19400, el = -8, eh = 5, ls = 19800, ll = -250; sscanf(getenv("GHOSTSCENE"), "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &hour, &doy, &at, &es, &el, &eh, &ls, &ll);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, (int)doy, hour * 3600, spots_dst((int)doy)); const RouteData& rd = *s.world.route;
        s.train.s = at - 600; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        sim_step(0.05); s.clock = hour * 3600; s.train.s = at - 600;
        V3 gp[16]; double gf[16]; const int n = sim_ghosts(s.clock, route_frame(rd, at).p, 900, gp, gf, 16);
        printf("%d out at %02d:%02d\n", n, (int)hour, (int)((hour - (int)hour) * 60 + 0.5));
        s.camCustom = true; s.camS = s.train.s - es; s.camR = el; s.camH = eh; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = -6;
        sim_draw(W, H);
        char path[512]; snprintf(path, sizeof path, "%s/ghost_wide.png", dir); if (!png_write(path, soft_pixels(), W, H)) return 1;
        const Frame fe = route_frame(rd, es), fl2 = route_frame(rd, ls);
        const V3 E = fe.p + fe.r * el + V3{0, eh, 0}, L = fl2.p + fl2.r * ll + V3{0, -6, 0};
        printf("wide eye %.1f %.1f %.1f look %.1f %.1f %.1f fov 55 size %d %d\n", E.x, E.y, E.z, L.x, L.y, L.z, W, H);
        for (int k = 0; k < n; k++) printf("figure %d at %.1f %.1f %.1f fade %.2f\n", k, gp[k].x, gp[k].y + 0.9, gp[k].z, gf[k]);
        for (int k = 0; k < n && k < 4; k++) {
            double gs, gl; route_locate(rd, gp[k].x, gp[k].z, gs, gl);
            s.fovTool = 9; s.camS = s.train.s - gs; s.camR = gl < 0 ? -2 : 2; s.camH = 4;
            s.lookS = s.train.s - gs; s.lookR = gl; s.lookH = gp[k].y + 1.0 - route_frame(rd, gs).p.y;
            sim_draw(W, H); s.fovTool = 0;
            snprintf(path, sizeof path, "%s/ghost_zoom_%d.png", dir, k); if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("zoom %d: %.0f m off the track, %.0f m along\n", k, m_abs(gl), gs);
        }
        return 0;
    }
    if (getenv("GHOSTLIST")) {    /* GHOSTLIST=hour,doy,s[,minutes]: who is out within 700 m of s, each minute from the hour on: where (along and off the track) and how far faded in */
        double hour = 20, doy = 304, at = 19680, mins = 1; sscanf(getenv("GHOSTLIST"), "%lf,%lf,%lf,%lf", &hour, &doy, &at, &mins);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, (int)doy, hour * 3600, spots_dst((int)doy)); const RouteData& rd = *s.world.route;
        s.train.s = at - 400; world_update(s.world, at, 0); sim_step(0.001);
        const V3 c = route_frame(rd, at).p;
        for (int m = 0; m < (int)mins; m++) {
            const double t = hour * 3600 + m * 60; V3 gp[16]; double gf[16];
            const int n = sim_ghosts(t, c, 700, gp, gf, 16);
            const V3 sun = sun_direction(1950, (int)doy, t, spots_dst((int)doy));
            printf("%02d:%02d  sun %+.1f deg  %d out:", (int)(t / 3600) % 24, (int)(t / 60) % 60, m_asin_deg(sun.y), n);
            for (int k = 0; k < n; k++) { double gs, gl; route_locate(rd, gp[k].x, gp[k].z, gs, gl); printf("  [%.0f %.0f %.0f %.0f %.2f]", gs, gl, gp[k].x, gp[k].z, gf[k]); }
            printf("\n");
        }
        return 0;
    }
    if (getenv("GHOSTAREAS")) {   /* GHOSTAREAS=1: each cemetery's ground near the track and how many are out there at once on average */
        sim_other_trains(false);
        sim_configure(0, 3, 1950, 157, 22 * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        for (int i = 0; i < sc.nareas; i++) {
            const SceneArea& a = sc.areas[i];
            if (a.kind != 0 || a.n < 3) continue;
            double m2 = 0, e0 = sim_ghost_expect(i, false, &m2), e1 = sim_ghost_expect(i, true, nullptr), cs, cl;
            route_locate(rd, (a.x0 + a.x1) / 2, (a.z0 + a.z1) / 2, cs, cl);
            printf("cemetery %5d  at %7.0f m (%.2f mi) %6.0f m off  ground %6.2f ha  out at once %.3f, on her nights %.3f  box x %.0f..%.0f z %.0f..%.0f\n", i, cs, cs / 1609.344, cl, m2 * 1e-4, e0, e1, a.x0, a.x1, a.z0, a.z1);
        }
        for (int y = 1949; y <= 1951; y++) printf("%d: nights nearest the equinoxes and solstices begin on days %d %d %d %d\n", y, ghost_season_day(y, 0), ghost_season_day(y, 1), ghost_season_day(y, 2), ghost_season_day(y, 3));
        if (getenv("GHOSTAREAS")[0] == '2') { double es, el; route_locate(rd, 1440, 7560, es, el); printf("camera (1440, 7560): s %.0f lat %.0f\n", es, el); }
        return 0;
    }
    if (getenv("GHOSTPIC")) {     /* GHOSTPIC=hour,s[,doy]: from the hour on, the first time someone is out in a cemetery within 500 m of s; renders
                                     ghost_track (from the track, cab height), ghost_near (14 m) and ghost_close (4.6 m) */
        double hour = 22, at = 18500, doy = 157; sscanf(getenv("GHOSTPIC"), "%lf,%lf,%lf", &hour, &at, &doy);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, (int)doy, hour * 3600, spots_dst((int)doy)); const RouteData& rd = *s.world.route;
        s.train.s = at - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        sim_step(0.05);
        const V3 c = route_frame(rd, at).p; V3 gp[4]; double gf[4]; double t = hour * 3600; int n = 0;
        for (int k = 0; k < 7200 && !n; k++, t += 1.0) { n = sim_ghosts(t, c, 500, gp, gf, 4); if (n && gf[0] < 0.97) n = 0; }
        if (!n) { printf("no one out near s %.0f\n", at); return 1; }
        s.clock = t - 1.001; sim_step(0.001); s.train.s = at - 400; s.train.v = 0;
        n = sim_ghosts(s.clock, c, 500, gp, gf, 4);
        if (!n) { printf("lost her\n"); return 1; }
        double gs, gl; route_locate(rd, gp[0].x, gp[0].z, gs, gl);
        printf("out at clock %.0f s (%02d:%02d), %.0f m along, %.0f m off the track, ground %.1f, rail %.1f\n", s.clock, (int)(s.clock / 3600) % 24, (int)(s.clock / 60) % 60, gs, gl, gp[0].y, route_frame(rd, gs).p.y);
        const char* names[3] = {"ghost_track", "ghost_near", "ghost_close"};
        for (int view = 0; view < 3; view++) {
            V3 E;
            if (view == 0) { const Frame f = route_frame(rd, gs - 60); E = f.p + V3{0, 3.6, 0}; }
            else { V3 d = gp[0] - route_frame(rd, gs).p; d.y = 0; d = normalize(d); E = gp[0] + d * (view == 1 ? 14.0 : 4.6) + V3{0, view == 1 ? 1.7 : 1.45, 0}; }      // (from the far side, the track behind her)
            const V3 L = gp[0] + V3{0, view == 2 ? 1.05 : 1.1, 0};
            double es, el, ls, ll; route_locate(rd, E.x, E.z, es, el); route_locate(rd, L.x, L.z, ls, ll);
            s.camCustom = true; s.camS = s.train.s - es; s.camR = el; s.camH = E.y - route_frame(rd, es).p.y; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = L.y - route_frame(rd, ls).p.y;
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, names[view]);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s\n", path);
        }
        return 0;
    }
    if (getenv("GHOSTGIF")) {     /* GHOSTGIF=hour,s[,doy]: as GHOSTPIC, then one whole visit of hers frame by frame from a fixed place 16 m off,
                                     every half second from her 40 s spell's start: ghost_f000.png and on (made into an animation elsewhere) */
        double hour = 22, at = 18500, doy = 157; sscanf(getenv("GHOSTGIF"), "%lf,%lf,%lf", &hour, &at, &doy);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, (int)doy, hour * 3600, spots_dst((int)doy)); const RouteData& rd = *s.world.route;
        s.train.s = at - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        sim_step(0.05);
        const V3 c = route_frame(rd, at).p; V3 gp[4]; double gf[4]; double t = hour * 3600; int n = 0;
        for (int k = 0; k < 7200 && !n; k++, t += 1.0) { n = sim_ghosts(t, c, 500, gp, gf, 4); if (n && gf[0] < 0.97) n = 0; }
        if (!n) { printf("no one out near s %.0f\n", at); return 1; }
        const double w0 = m_floor(t / 40) * 40;
        double gs, gl; route_locate(rd, gp[0].x, gp[0].z, gs, gl);
        V3 d = gp[0] - route_frame(rd, gs).p; d.y = 0; d = normalize(d);
        const V3 E = gp[0] + d * 16.0 + V3{0, 1.7, 0}, L = gp[0] + V3{0, 1.1, 0};
        double es, el, ls, ll; route_locate(rd, E.x, E.z, es, el); route_locate(rd, L.x, L.z, ls, ll);
        int f = 0;
        for (double tt = w0; tt < w0 + 40; tt += 0.5, f++) {
            s.clock = tt; s.train.s = at - 400; s.train.v = 0;
            s.camCustom = true; s.camS = s.train.s - es; s.camR = el; s.camH = E.y - route_frame(rd, es).p.y; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = L.y - route_frame(rd, ls).p.y;
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/ghost_f%03d.png", dir, f);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
        }
        printf("%d frames from clock %.0f\n", f, w0);
        return 0;
    }
    if (getenv("CTLTAB")) {       /* the controller and the brake valve of every train (src/control.h): the points, the current the lever takes them at, and how the train gets away with the lever against how it always did. CTLTAB=1 */
        const char* names[CTL_KINDS] = {"Electroliner", "four steel coaches", "six 4000-series cars", "459", "458", "455", "453"};
        for (int k = 0; k < CTL_KINDS; k++) {
            if (k == CTL_ELECTROLINER) train_use(TRAIN_ELECTROLINER, 0); else if (k == CTL_COACH) train_use(TRAIN_COACHES, 4); else if (k == CTL_CTA) train_use(TRAIN_CTA, 6);
            else { const double locos = k == CTL_453 ? 45000 : k == CTL_455 ? 59000 : 91000, mass = locos + (k == CTL_458 ? 1500000 : k == CTL_459 ? 700000 : 300000); train_use_freight(locos, mass, 20); }
            Control c; control_use(c, k); const CtlSpec& cs = control_spec(k); const int P = control_points(k); const double vb = train_base_speed(), m = train_inertia_mass();
            printf("%s: %d points, handle %d, taken by the lever at %.2f of the notching current; base speed %.1f mph, starting pull %.0f kN\n", names[k], P, cs.handle, c.up, vb / 0.44704, train_start_effort() / 1000);
            for (int mode = 0; mode < 2; mode++) {
                Control d; control_use(d, k); double v = 0, t = 0, marks[4] = {0.5 * vb, vb, 1.5 * vb, 0.9 * train_spec().balance}, at[4] = {-1, -1, -1, -1}, most = 0, least = 9; bool em = false; int last = 0; double took[CTL_MAX_POINTS + 1] = {};
                for (; t < 900 && at[3] < 0; t += 1.0 / 120) {
                    double e;
                    if (mode == 0) e = train_tractive(v, 1);
                    else { control_step(d, v, 1, em, 1.0 / 120); e = d.effort; if (d.point != last) { took[d.point] = v; last = d.point; } if (v < vb && d.point > 1) { most = m_max(most, d.amps); least = m_min(least, d.amps); } }
                    v = m_max(0.0, v + (e - train_resistance(v)) / m / 120);
                    for (int q = 0; q < 4; q++) if (at[q] < 0 && v >= marks[q]) at[q] = t;
                }
                printf("  %s: %.1f s to half the base speed, %.1f to it, %.1f to one and a half, %.1f to nine tenths of the balancing speed", mode ? "the lever on the controller" : "as it always was", at[0], at[1], at[2], at[3]);
                if (mode) { printf("; current %.2f to %.2f below the base speed\n  points taken at (mph):", least, most); for (int q = 1; q <= P; q++) printf(" %d%s:%.1f", q, control_running(k, q) ? "*" : "", took[q] / 0.44704); }
                printf("\n");
            }
            /* a stop from 60 mph (the locomotives: 25), the lever to full service: how far */
            for (int mode = 0; mode < 2; mode++) {
                Control d; control_use(d, k); d.cyl = 0; double v = (k >= CTL_459 ? 25 : 60) * 0.44704, x = 0, t = 0; bool em = false;
                for (; v > 0 && t < 600; t += 1.0 / 120) { double dec; if (mode == 0) dec = train_spec().brake; else { control_step(d, v, -1, em, 1.0 / 120); dec = d.decel; } v -= (dec + train_resistance(v) / m) / 120; x += m_max(v, 0.0) / 120; }
                printf("  full service stop %s: %.0f m in %.1f s\n", mode ? "by the valve" : "as it always was", x, t);
            }
        }
        return 0;
    }
    if (getenv("CNWPLAN")) {      /* the Chicago & North Western's courses and the day's trains (src/cnw.h): CNWPLAN=day of the year */
        const int day = atoi(getenv("CNWPLAN")) > 0 ? atoi(getenv("CNWPLAN")) : 157; cnw_courses(); const clock_t c0 = clock(); cnw_trips(); const double took = (double)(clock() - c0) / CLOCKS_PER_SEC; sim_configure(0, 3, 1950, day, 12 * 3600, 1);
        printf("%d courses; the day planned in %.0f ms\n", cnw_courses(), took * 1000);
        for (int c = 0; c < cnw_courses(); c++) {
            double da[4], ds[4]; const int nd = cnw_diamonds(c, da, ds, 4); const V3 a = cnw_course_point(c, 0), b = cnw_course_point(c, cnw_course_length(c));
            printf("  course %2d: line %d, %s, %.2f km, from (%.0f, %.0f) to (%.0f, %.0f)", c, CNW_COURSES[c].line, CNW_COURSES[c].out ? "outward" : "inward ", cnw_course_length(c) / 1000, a.x, a.z, b.x, b.z);
            for (int k = 0; k < nd; k++) printf("; crosses our line on the level %.0f m along (our %.2f mi)", da[k], ds[k] / 1609.344);
            printf("\n");
        }
        static FreightCar cars[CNW_MAX_CARS]; int perCourse[CNW_MAX_COURSES] = {};
        for (int i = 0; i < cnw_trips(); i++) {
            int c = 0; double en = 0, top = 0, len = 0; const int n = cnw_trip(i, day, &c, &en, &top, cars, CNW_MAX_CARS, &len); if (!n) { printf("  trip %3d: no room\n", i); continue; } perCourse[c]++;
            int nl = 0; while (nl < n && freight_is_loco(cars[nl].kind)) nl++;
            printf("  trip %3d: course %2d on the map at %02d:%02d:%02d, %2.0f mph, %d units and %3d cars and a way car, %4.0f m, off the map %4.1f min later\n", i, c, (int)(en / 3600), (int)(en / 60) % 60, (int)en % 60, top / 0.44704, nl, n - nl - 1, len, (cnw_course_length(c) + len) / top / 60);
        }
        if (cnw_unplaced()) printf("  ** %d trains found no room in the day's plan **\n", cnw_unplaced());
        for (int c = 0; c < cnw_courses(); c++) for (int both = 0; both < (CNW_COURSES[c].twin > c ? 2 : 1); both++) {      // how long between two trains at the middle of each course, this way and with the other way's: front to front
            static double at[1024]; int n = 0; const int o = CNW_COURSES[c].twin; const double mid = cnw_course_length(c) / 2;
            for (int i = 0; i < cnw_trips() && n < 1024; i++) { int d = -1; double en = 0, top = 1; if (!cnw_trip(i, day, &d, &en, &top, nullptr, 0, nullptr) || (d != c && !(both && d == o))) continue; at[n++] = fmod(en + (d == c ? mid : cnw_course_length(d) - mid) / top, 86400); }
            qsort(at, (size_t)n, sizeof(double), [](const void* a, const void* b) { const double x = *(const double*)a, y = *(const double*)b; return x < y ? -1 : x > y ? 1 : 0; });
            double lo = 1e9, hi = 0; for (int i = 0; i < n; i++) { const double g = i ? at[i] - at[i - 1] : at[0] + 86400 - at[n - 1]; lo = fmin(lo, g); hi = fmax(hi, g); }
            if (both) printf("  courses %d and %d: %d trains a day, one every %.0f min at the middle (%.0f to %.0f)\n", c, o, n, 1440.0 / n, lo / 60, hi / 60); else printf("  course %2d: %d trains a day, one every %.0f min at its middle (%.0f to %.0f)\n", c, perCourse[c], 1440.0 / n, lo / 60, hi / 60);
        }
        if (const char* at = getenv("CNWPLAN_AT")) {      /* CNWPLAN_AT=s[,s...]: which courses pass within 60 m of our line there, how far along each and how far off */
            while (*at) {
                const double ss = atof(at); const RouteData& rd = *s.world.route; const Frame f = route_frame(rd, ss); int cs[8]; double ar[8]; const int n = cnw_passes(f.p, 60.0, cs, ar, 8);
                for (int k = 0; k < n; k++) { const V3 q = cnw_course_point(cs[k], ar[k]); double qs, ql; route_locate(rd, q.x, q.z, qs, ql); printf("  at our %.0f m (%.2f mi): course %d, %.0f m along it, %+.1f m from our track, its rail %+.2f m against ours\n", ss, ss / 1609.344, cs[k], ar[k], ql, q.y - f.p.y); }
                while (*at && *at != ',') at++; if (*at) at++;
            }
        }
        {   // the streets with traffic that cross a course on the level
            int path = 0, leg = 0, n = 0; double along = 0, arc = 0; V3 at{}; const int total = traffic_move_crossings(*s.traffic, -1, &path, &along, &leg, &arc, &at); const RouteData& rd = *s.world.route;
            for (int i = 0; i < total; i++) { traffic_move_crossings(*s.traffic, i, &path, &along, &leg, &arc, &at); if (leg < CNW_LEG0) continue; n++; double ss, ll; route_locate(rd, at.x, at.z, ss, ll); if (getenv("CNWPLAN_STREETS")) printf("    street path %d crosses course %d at %.0f m (our %.2f mi, %+.0f m)\n", path, leg - CNW_LEG0, arc, ss / 1609.344, ll); }
            printf("  %d places where a street with traffic crosses a course on the level\n", n);
        }
        return 0;
    }
    if (const char* cs = getenv("CNWSTREETS")) {      /* CNWSTREETS="hour,our s,seconds;trip,metres;trip,metres...": those trains of the C&NW's run for so long with the road traffic about our s
                                                         (as CNW_PLACE puts them): is any road vehicle ever within a train (1.6 m of a vehicle's middle line, along its length)?
                                                         And how many stood for one. With no trip named the day's own trains run, by the clock. Told besides: how many vehicles went over
                                                         a street's crossing of the C&NW's tracks in that time, and the longest that one stood within 120 m of such a place. */
        double hour = 17, at = 37500, secs = 300; int used = 0; sscanf(cs, "%lf,%lf,%lf%n", &hour, &at, &secs, &used); cs += used; if (*cs == ';') cs++;
        sim_other_trains(!*cs); sim_configure(0, 3, 1950, 157, hour * 3600, 1); const SceneData& sc = *s.world.scene;
        s.train.s = at; s.train.v = 0; world_update(s.world, at, 0); s.cnw.only = *cs != 0; sim_step(0.001);
        static V3 over[512]; int nover = 0, went = 0, nran = 0; static int ran[256]; double stillMost = 0; V3 stillAt{}; std::set<int> streets; std::vector<int> there; const bool day = s.cnw.only == false;      // the crossings of streets with the courses, the streets and the vehicles on them
        { int path, leg; double along, arc; V3 q; for (int i = 0, total = traffic_move_crossings(*s.traffic, -1, &path, &along, &leg, &arc, &q); i < total && nover < 512; i++) { traffic_move_crossings(*s.traffic, i, &path, &along, &leg, &arc, &q); double ps, pl; route_locate(*s.world.route, q.x, q.z, ps, pl); if (leg >= CNW_LEG0 && ps > at - 4200 && ps < at + 5700) { over[nover++] = q; streets.insert(path); } } }
        for (int i = 0; i < traffic_count(*s.traffic); i++) { double st[18]; traffic_car_state(*s.traffic, i, s.clock, st); if (streets.count((int)st[0])) there.push_back(i); }
        for (int slot = CNW_MAX_TRAINS - 1; *cs && slot >= 0; slot--) { int trip = 0, u2 = 0; double arc = 0; if (sscanf(cs, "%d,%lf%n", &trip, &arc, &u2) < 2) break; cnw_place(s.cnw, slot, trip, 157, arc); cs += u2; if (*cs == ';') cs++; }
        long hits = 0, steps = 0; int hitCars = 0, stood = 0; const int ncars = traffic_count(*s.traffic); std::vector<unsigned char> washit(ncars), wasstood(ncars), on(ncars); std::vector<float> still(ncars); double gatesDown = 0;
        for (double tt = 0; tt < secs; tt += 0.1, steps++) {
            sim_step(0.1); s.train.s = at; s.train.v = 0;
            if (getenv("CNWSTREETS_WATCH") && (int)(tt * 10 + 0.5) % 100 == 0) {      /* CNWSTREETS_WATCH=vehicle: what it is doing, every ten seconds */
                const int i = atoi(getenv("CNWSTREETS_WATCH")); double st[18]; traffic_car_state(*s.traffic, i, s.clock, st); V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw); double ps, pl; route_locate(*s.world.route, p.x, p.z, ps, pl);
                printf("  %5.0f s: vehicle %d %s on path %.0f at %.1f of %.1f m going %+.0f, our %.2f mi %+.1f m, %.1f m/s; control %.0f m ahead kind %.0f signal %.0f; next vehicle %.1f m; gated crossing %.1f m ahead (its %.0f, arm %.1f); half length %.2f\n", tt, i, traffic_active(*s.traffic, i) ? "out" : "not out", st[0], st[1], st[3], st[2], ps / 1609.344, pl, traffic_car_speed(*s.traffic, i), st[6], st[7], st[9], st[10], st[16], st[14], st[15], st[17]);
            }
            for (int i = 0; i < sc.ncross && i < MAX_CROSSINGS; i++) if (s.crossings[i].active && fabs(sc.cross[i].s - at) < 6000) gatesDown += 0.1;
            for (const int i : there) {
                if (!traffic_active(*s.traffic, i)) { still[i] = 0; on[i] = 0; continue; }
                V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw); double near = 1e9; for (int k = 0; k < nover; k++) { const double dx = p.x - over[k].x, dz = p.z - over[k].z; near = fmin(near, dx * dx + dz * dz); }
                const bool now = near < 25; if (now && !on[i]) went++; on[i] = now;
                still[i] = near < 120 * 120 && traffic_car_speed(*s.traffic, i) < 0.2 ? still[i] + 0.1f : 0; if (still[i] > stillMost) { stillMost = still[i]; stillAt = p; }
            }
            for (int k = 0; k < CNW_MAX_TRAINS; k++) {
                if (const int m = s.cnw.trains[k].live ? s.cnw.trains[k].made : 0) { bool known = false; for (int q = 0; q < nran; q++) known = known || ran[q] == m; if (!known && nran < 256) ran[nran++] = m; }
                const int n = cnw_cars(s.cnw, k); V3 fr, re; if (!n || (day && steps % 5) || !cnw_ends(s.cnw, k, &fr, &re)) continue;
                if (day) { double ps, pl, qs, ql; route_locate(*s.world.route, fr.x, fr.z, ps, pl); route_locate(*s.world.route, re.x, re.z, qs, ql); if (fmax(ps, qs) < at - 4500 || fmin(ps, qs) > at + 6000) continue; }      // (the day's own trains: those by the streets that are driven on, twice a second)
                for (int i = 0; i < ncars; i++) {
                    if (!traffic_active(*s.traffic, i)) continue;
                    V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw);
                    { const V3 e = re - fr; const double l2 = dot(e, e), u = l2 > 1e-6 ? m_clamp(dot(p - fr, e) / l2, 0.0, 1.0) : 0; if (length(fr + e * u - p) > 60) continue; }
                    bool hit = false, near = false;
                    for (int c = 0; c < n && !hit; c++) {
                        int kind, liv; const Placement q = cnw_car(s.cnw, k, c, &kind, &liv); const V3 d = p - q.o; const double along = fabs(dot(d, q.z)), across = fabs(dot(d, q.x));
                        if (along < freight_length(kind) / 2 + 1.0 && across < 1.6 + 1.0 && fabs(d.y) < 3) hit = true;
                        if (along < freight_length(kind) / 2 + 2 && across < 22) near = true;
                    }
                    if (hit) { hits++; if (!washit[i]) { washit[i] = 1; hitCars++; if (hitCars < 8) { double ps, pl; route_locate(*s.world.route, p.x, p.z, ps, pl); printf("  at %.1f s vehicle %d is within train %d, at our %.2f mi, %+.1f m; it is doing %.1f m/s\n", tt, i, k, ps / 1609.344, pl, traffic_car_speed(*s.traffic, i)); } } }
                    else if (near && traffic_car_speed(*s.traffic, i) < 0.2 && !wasstood[i]) { wasstood[i] = 1; stood++; }
                }
            }
        }
        printf("%.0f s at %.1f h about our %.2f mi: %d road vehicles were within a train (%ld vehicle-steps); %d stood beside one going by; our own crossings' gates were down for %.0f crossing-seconds\n", secs, hour, at / 1609.344, hitCars, hits, stood, gatesDown);
        { double ps, pl; route_locate(*s.world.route, stillAt.x, stillAt.z, ps, pl); printf("  %d places there where a street crosses a course; %d times a vehicle went over one; the longest that one stood within 120 m of such a place: %.0f s (our %.2f mi, %+.0f m); %d of the C&NW's trains were out in that time\n", nover, went, stillMost, ps / 1609.344, pl, nran); }
        return 0;
    }
    if (getenv("CNWDAY")) {       /* two days of the C&NW's trains run through by themselves, with a train of ours each way every 45 minutes at 65 mph: how many are
                                     out at once, whether any two come within 3 m of each other anywhere, whether any is on a crossing of our line as a train of ours
                                     passes, and how long any stands; whether every train of the day came on, and how many were held at the map's edge first.
                                     CNWDAY=1; CNWDAY=1,seconds: a train of ours each way that often (610 or more); CNWDAY=1,seconds,stand: and every six hours one
                                     that stands on the crossing for so many seconds */
        sim_configure(0, 3, 1950, 157, 12 * 3600, 1);
        static Cnw c; cnw_reset(c); c.on = true; const RouteData& rd = *s.world.route; const double L = route_length(rd), V = 29.0; double period = 2700, block = 0; sscanf(getenv("CNWDAY"), "%*lf,%lf,%lf", &period, &block); period = fmax(period, 610); bool blocked = false;
        int most = 0, touch = 0, foul = 0, ran = 0, was[CNW_MAX_TRAINS] = {}; double stood = 0, slowed = 0, longest = 0, standing[CNW_MAX_TRAINS] = {};
        static int seen[2048]; int vanished = 0, edged = 0, missed = 0; double atEdge = 0, atEdgeMost = 0, lastS[CNW_MAX_TRAINS] = {}, lateMost[CNW_MAX_COURSES] = {}; long outNow[CNW_MAX_TRAINS + 1] = {};
        for (double tt = 0; tt < 2 * 86400; tt += 1.0) {
            CnwOther ot[17]; int no = 0;
            for (int k = 0; k < 8; k++) { const double ph = fmod(tt + k * period, 8 * period) * V; if (ph < L + 300) { ot[no++] = CnwOther{ph, 1, V, 80}; ot[no++] = CnwOther{L - ph, -1, V, 80}; } }
            if (block > 0 && fmod(tt, 21600) > 21600 - block) {      // (it comes to stand there when no train of the C&NW's is near)
                double da[4], ds[4], at = -1; bool near = false; for (int k = 0; k < cnw_courses(); k++) if (cnw_diamonds(k, da, ds, 4) > 0) at = ds[0];
                for (const CnwTrain& t : c.trains) if (t.live && cnw_diamonds(t.course, da, ds, 4) > 0 && t.s > da[0] - 1500 && t.s - t.len < da[0] + 20) near = true;
                blocked = blocked || !near; if (blocked && at >= 0) ot[no++] = CnwOther{at + 40, 1, 0, 80};
            } else blocked = false;
            cnw_step(c, fmod(tt, 86400), 157 + (int)(tt / 86400), ot, no);
            int live = 0;
            for (int k = 0; k < CNW_MAX_TRAINS; k++) {
                const CnwTrain& t = c.trains[k];
                if (was[k] && (!t.live || t.made != was[k])) { if (lastS[k] < 0) { vanished++; printf("  at %.0f s train %d was taken off the map on its way\n", tt, k); } was[k] = 0; standing[k] = 0; }
                if (!t.live) continue;
                live++;
                if (!was[k]) {
                    ran++; was[k] = t.made; double en = 0; cnw_trip(t.trip, 157, nullptr, &en, nullptr, nullptr, 0, nullptr); const double late = fmod(tt - en + 2 * 86400, 86400);
                    if (tt > 0) { if (t.trip < 2048) seen[t.trip]++; if (late > 8) { edged++; atEdge += late; if (late > atEdgeMost) atEdgeMost = late; if (late > lateMost[t.course]) lateMost[t.course] = late; } }
                }
                lastS[k] = t.s - t.len + 40 - cnw_course_length(t.course);      // (less than nought: it is not near its end)
                if (t.held) slowed += 1;
                if (t.v < 0.2) { stood += 1; standing[k] += 1; if (standing[k] > longest) longest = standing[k]; } else standing[k] = 0;
                double da[4], ds[4]; const int nd = cnw_diamonds(t.course, da, ds, 4);
                for (int q = 0; q < nd; q++) if (t.s > da[q] - 5 && t.s - t.len < da[q] + 5) for (int o = 0; o < no; o++) { const double gap = (ds[q] - ot[o].s) * ot[o].dir; if (gap < 3 && gap > -(ot[o].len + 3)) { foul++; if (foul < 6) printf("  at %.0f s train %d (course %d, front %.0f m, %.1f m/s) is on the crossing at our %.2f mi with a train of ours on it\n", tt, k, t.course, t.s, t.v, ds[q] / 1609.344); } }
            }
            if (live > most) most = live;
            outNow[live]++;
            if ((int)tt % 4 == 0) for (int a = 0; a < CNW_MAX_TRAINS; a++) for (int b = a + 1; b < CNW_MAX_TRAINS; b++) {
                V3 af, ar, bf, br; if (!cnw_ends(c, a, &af, &ar) || !cnw_ends(c, b, &bf, &br)) continue;
                if (fmin(fmin(length(af - bf), length(af - br)), fmin(length(ar - bf), length(ar - br))) > 2500 + length(af - ar) + length(bf - br)) continue;
                const int na = cnw_cars(c, a), nb = cnw_cars(c, b); bool hit = false;
                for (int i = 0; i < na && !hit; i++) { const V3 p = cnw_car(c, a, i, nullptr, nullptr).o; if (length(p - bf) > length(bf - br) + 30 && length(p - br) > length(bf - br) + 30) continue; for (int j = 0; j < nb && !hit; j++) if (length(p - cnw_car(c, b, j, nullptr, nullptr).o) < 3.0) hit = true; }
                if (hit) { touch++; if (touch < 6) printf("  at %.0f s trains %d (course %d, front %.0f) and %d (course %d, front %.0f) are within 3 m of each other\n", tt, a, c.trains[a].course, c.trains[a].s, b, c.trains[b].course, c.trains[b].s); }
            }
        }
        for (int i = 0; i < cnw_trips() && i < 2048; i++) { double en = 0; if (cnw_trip(i, 157, nullptr, &en, nullptr, nullptr, 0, nullptr) && seen[i] < 2 && en > 0) { missed += 2 - seen[i]; printf("  trip %d (due at %02d:%02d) came on %d times in the two days\n", i, (int)(en / 3600), (int)(en / 60) % 60, seen[i]); } }
        printf("  out at once, in hundredths of the time:"); for (int k = 0; k <= CNW_MAX_TRAINS; k++) if (outNow[k]) printf(" %d: %.1f", k, outNow[k] / 1728.0);
        printf("\n  %d of the day's trains had no room in the plan; %d did not come on when they were due; %d were held at the map's edge first, %.0f s on average and %.0f s at most; %d were taken off on their way\n", cnw_unplaced(), missed, edged, edged ? atEdge / edged : 0.0, atEdgeMost, vanished);
        for (int k = 0; k < cnw_courses(); k++) if (lateMost[k] > 0) printf("  course %d: held at the edge %.0f s at most\n", k, lateMost[k]);
        printf("two days: %d trains ran, at most %d out at once; %d times two were within 3 m of each other; %d times one was on a crossing of our line with a train of ours; %.0f train-seconds slowing or standing for a train of ours or of their own, %.0f of them standing, the longest stand %.0f s\n", ran, most, touch, foul, slowed, stood, longest);
        return 0;
    }
    if (getenv("FREIGHTPIC")) {   /* the freight cars (src/freight.h) standing on our own track at s, pictured kind by kind:
                                     FREIGHTPIC=hour,s[,kind]. For each kind: its side, a view from the B end's quarter and one from above
                                     in the close form; its four forms in a row; its paints two to a picture in the close form. Prints
                                     the triangles of each form. */
        double hour = 16.2, at = 47970, only = -1; sscanf(getenv("FREIGHTPIC"), "%lf,%lf,%lf", &hour, &at, &only);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route;
        s.train.s = at - 600; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        for (int k = 0; k < 10; k++) { sim_step(0.05); s.train.s = at - 600; s.train.v = 0; }
        auto track = [&](double sc) { Frame f = route_frame(rd, sc); return f.p + f.r * route_player_northbound(rd, sc); };
        auto place = [&](int kind, double sc) {
            const double tc = freight_truck_centres(kind); const V3 a = track(sc + tc / 2), b = track(sc - tc / 2), fwd = normalize(a - b);
            Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0; return p;
        };
        auto shoot = [&](V3 E, V3 L, double fov, const char* kindName, const char* view) {
            double es, el, ls, ll; route_locate(rd, E.x, E.z, es, el); route_locate(rd, L.x, L.z, ls, ll);
            s.camCustom = true; s.fovTool = fov; s.camS = s.train.s - es; s.camR = el; s.camH = E.y - route_frame(rd, es).p.y; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = L.y - route_frame(rd, ls).p.y;
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/fr_%s_%s.png", dir, kindName, view);
            if (png_write(path, soft_pixels(), W, H)) printf("%s\n", path);
        };
        const char* tag[FR_KINDS] = {"box", "auto", "reefer", "hopper", "gondola", "tank", "flat", "caboose", "loco459", "loco458", "loco455", "pup", "f7a", "f7b", "waycar"};
        const V3 up = {0, 1, 0};
        for (int kind = 0; kind < FR_KINDS; kind++) {
            if (only >= 0 && kind != (int)only) continue;
            const double len = freight_length(kind); const int nl = freight_liveries(kind);
            printf("%s: %.2f m over the couplers, %d paints; triangles", freight_kind_name(kind), len, nl);
            for (int l = 0; l < FR_LODS; l++) printf(" %ld", sim_freight_triangles(kind, 0, l));
            printf("\n");
            sim_freight_clear(); Placement p = place(kind, at); sim_freight_stand(kind, 0, p, FR_CLOSE);
            shoot(p.o - p.x * 30.0 + up * 2.4, p.o + up * 2.35, 2 * 57.3 * atan((len * 0.5 + 0.7) / 30.0 * H / W), tag[kind], "side");
            shoot(p.o - p.x * 7.5 + p.z * (len * 0.5 + 6.0) + up * 3.3, p.o + up * 2.1, 36, tag[kind], "quarter");
            shoot(p.o - p.x * 6.0 - p.z * (len * 0.5 + 4.0) + up * 9.0, p.o + up * 2.4, 40, tag[kind], "above");
            shoot(p.o - p.x * 5.2 + p.z * (len * 0.5 - 0.4) + up * 1.25, p.o + p.z * (len * 0.5 - 2.4) + up * 0.9, 40, tag[kind], "truck");
            if (kind >= FR_F7A) { shoot(p.o + p.x * 6.5 - p.z * (len * 0.5 + 7.0) + up * 2.6, p.o - p.z * (len * 0.25) + up * 2.3, 36, tag[kind], "front"); shoot(p.o - p.x * 0.01 - p.z * (len * 0.5 + 11.0) + up * 2.9, p.o + up * 2.5, 30, tag[kind], "head"); }      // (the C&NW's: from the A end's quarter, and head on)
            if (freight_seen_into(kind)) { shoot(p.o - p.x * 5.0 + p.z * 1.6 + up * 3.5, p.o + up * 3.0, 34, tag[kind], "into"); shoot(p.o - p.x * 11.0 - p.z * 9.0 + up * 3.6, p.o + up * 2.6, 34, tag[kind], "dusk"); }
            sim_freight_clear();
            for (int l = 0; l < FR_LODS; l++) sim_freight_stand(kind, 0, place(kind, at + (1.5 - l) * (len + 0.8)), l);
            { Placement m = place(kind, at); shoot(m.o - m.x * 42.0 + up * 4.0, m.o + up * 2.2, 2 * 57.3 * atan((len * 2.0 + 2.4) / 42.0 * H / W), tag[kind], "forms"); }
            for (int a = 0; a < nl; a += 2) {
                sim_freight_clear();
                const int n = a + 1 < nl ? 2 : 1;
                for (int k = 0; k < n; k++) sim_freight_stand(kind, a + k, place(kind, at + (n == 2 ? (0.5 - k) : 0) * (len + 0.6)), FR_CLOSE);
                Placement m = place(kind, at); char view[32]; snprintf(view, sizeof view, "paint%d", a / 2);
                shoot(m.o - m.x * 36.0 + up * 2.6, m.o + up * 2.4, 2 * 57.3 * atan((len * n * 0.5 + 1.0) / 36.0 * H / W), tag[kind], view);
            }
        }
        sim_freight_clear(); s.camCustom = false; s.fovTool = 0;
        return 0;
    }
    if (getenv("BUSPIC")) {       /* the bus nearest s along the line, in the paint of the company there: BUSPIC=hour,s. Renders bus_side and
                                     bus_front. */
        double hour = 12, at = 8000; sscanf(getenv("BUSPIC"), "%lf,%lf", &hour, &at);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = at - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        for (int k = 0; k < 40; k++) { sim_step(0.05); s.train.s = at - 400; s.train.v = 0; }
        int pick = -1; double best = 1e9;
        for (int i = 0; i < traffic_count(*s.traffic); i++) {
            if (!traffic_active(*s.traffic, i) || !traffic_is_bus(*s.traffic, i)) continue;
            V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
            if (m_abs(cs - at) < best) { best = m_abs(cs - at); pick = i; }
        }
        if (pick < 0) { printf("no bus on the streets\n"); return 1; }
        const char* names[2] = {"bus_side", "bus_front"};
        for (int view = 0; view < 2; view++) {
            V3 fw, p = traffic_car(*s.traffic, sc, pick, fw); fw.y = 0; fw = normalize(fw); V3 rt = normalize(cross(fw, V3{0, 1, 0}));
            V3 E = view == 0 ? p + rt * 10.0 + V3{0, 1.9, 0} : p + fw * 14.0 + rt * 5.0 + V3{0, 2.6, 0};
            V3 L = p + V3{0, 1.7, 0};
            double es, el, ls, ll; route_locate(rd, E.x, E.z, es, el); route_locate(rd, L.x, L.z, ls, ll);
            s.camCustom = true; s.camS = s.train.s - es; s.camR = el; s.camH = E.y - route_frame(rd, es).p.y; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = L.y - route_frame(rd, ls).p.y;
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, names[view]);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s: bus %d, %.0f m from s %.0f\n", path, pick, best, at);
        }
        return 0;
    }
    if (getenv("LAMPPIC")) {      /* a road vehicle's lamps after dark, the moving vehicle nearest s along the line: LAMPPIC=hour,s. Renders car_ahead,
                                     car_45, car_side and car_behind, each from 7 m off at the lamps' height: from ahead of it, from 45 degrees off its
                                     way, from beside it and from behind it. */
        double hour = 22, at = 8000; sscanf(getenv("LAMPPIC"), "%lf,%lf", &hour, &at);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = at - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        for (int k = 0; k < 40; k++) { sim_step(0.05); s.train.s = at - 400; s.train.v = 0; }
        int pick = -1; double best = 1e9;
        for (int i = 0; i < traffic_count(*s.traffic); i++) {
            if (!traffic_active(*s.traffic, i) || traffic_is_bus(*s.traffic, i) || traffic_siren(*s.traffic, i) || traffic_car_speed(*s.traffic, i) < 3) continue;
            V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
            if (m_abs(cs - at) + m_abs(cl) * 0.2 < best) { best = m_abs(cs - at) + m_abs(cl) * 0.2; pick = i; }
        }
        if (pick < 0) { printf("no vehicle on the move\n"); return 1; }
        const char* names[4] = {"car_ahead", "car_45", "car_side", "car_behind"}; const double ang[4] = {0, 45, 90, 180};
        for (int view = 0; view < 4; view++) {
            V3 fw, p = traffic_car(*s.traffic, sc, pick, fw); fw.y = 0; fw = normalize(fw); V3 rt = normalize(cross(fw, V3{0, 1, 0}));
            const double a = ang[view] * PI / 180; V3 E = p + (fw * cos(a) + rt * sin(a)) * 7.0 + V3{0, 0.9, 0};
            V3 L = p + V3{0, 0.8, 0};
            double es, el, ls, ll; route_locate(rd, E.x, E.z, es, el); route_locate(rd, L.x, L.z, ls, ll);
            s.camCustom = true; s.camS = s.train.s - es; s.camR = el; s.camH = E.y - route_frame(rd, es).p.y; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = L.y - route_frame(rd, ls).p.y;
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, names[view]);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s: vehicle %d, %.0f m from s %.0f\n", path, pick, best, at);
        }
        return 0;
    }
    if (getenv("BEACONPIC")) {    /* a police car or fire engine with its lamp lit, the one nearest s along the line: BEACONPIC=hour,s,kind (1 police,
                                     2 fire, 0 either). Renders beacon_side, beacon_front and beacon_above, the lamp lit in each. */
        double hour = 21.5, at = 8000, want = 0; sscanf(getenv("BEACONPIC"), "%lf,%lf,%lf", &hour, &at, &want);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = at - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, at, 0); world_update(s.world, s.train.s, 0); world_update(s.world, at, 0);
        for (int k = 0; k < 40; k++) { sim_step(0.05); s.train.s = at - 400; s.train.v = 0; }
        int pick = -1; double best = 1e9;
        for (int i = 0; i < traffic_count(*s.traffic); i++) {
            int sk = traffic_siren(*s.traffic, i);
            if (!sk || (want > 0 && sk != (int)want)) continue;
            V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
            if (m_abs(cs - at) < best) { best = m_abs(cs - at); pick = i; }
        }
        if (pick < 0) { printf("no police car or fire engine with its lamp on\n"); return 1; }
        const char* names[3] = {"beacon_side", "beacon_front", "beacon_above"};
        for (int view = 0; view < 3; view++) {
            for (int tries = 0; tries < 40 && !traffic_beacon(*s.traffic, pick, s.clock); tries++) { sim_step(0.02); s.train.s = at - 400; s.train.v = 0; }
            V3 fw, p = traffic_car(*s.traffic, sc, pick, fw); fw.y = 0; fw = normalize(fw); V3 rt = normalize(cross(fw, V3{0, 1, 0}));
            V3 E = view == 0 ? p + rt * 9.0 + V3{0, 1.8, 0} : view == 1 ? p + fw * 12.0 + rt * 1.5 + V3{0, 2.0, 0} : p - fw * 6.0 + rt * 5.0 + V3{0, 14.0, 0};
            V3 L = p + V3{0, 1.6, 0};
            double es, el, ls, ll; route_locate(rd, E.x, E.z, es, el); route_locate(rd, L.x, L.z, ls, ll);
            s.camCustom = true; s.camS = s.train.s - es; s.camR = el; s.camH = E.y - route_frame(rd, es).p.y; s.lookS = s.train.s - ls; s.lookR = ll; s.lookH = L.y - route_frame(rd, ls).p.y;
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, names[view]);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s: vehicle %d (%s) %.0f m from s %.0f, lamp %s\n", path, pick, traffic_siren(*s.traffic, pick) == 2 ? "fire engine" : "police car", best, at, traffic_beacon(*s.traffic, pick, s.clock) ? "lit" : "dark");
        }
        return 0;
    }
    if (getenv("STANDING")) {     /* vehicles that stand a long time near a place: STANDING=hour,seconds,s[,within]. Every 30 s: each vehicle within
                                     that distance of s along the line (and 120 m out) that has not moved for 40 s, and what is ahead of it. */
        double hour = 10, run = 240, at = 146676, within = 120, toff = -300, tv = 0, least = 40; sscanf(getenv("STANDING"), "%lf,%lf,%lf,%lf,%lf,%lf,%lf", &hour, &run, &at, &within, &toff, &tv, &least);      /* then: where the train starts from s, its speed, and how long counts as standing */
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = at + toff; s.train.v = tv; s.train.lever = -1;
        static double stood[20000]; double next = 30;
        for (double tt = 0; tt < run; tt += 0.05) {
            sim_step(0.05); s.train.s = at + toff + tv * tt; s.train.v = tv;
            int n = traffic_count(*s.traffic); if (n > 20000) n = 20000;
            for (int i = 0; i < n; i++) stood[i] = traffic_active(*s.traffic, i) && traffic_car_speed(*s.traffic, i) < 0.05 ? stood[i] + 0.05 : 0;
            if (tt >= next) { next += 30; printf("t = %.0f s, train at %+.0f:\n", tt, s.train.s - at);
                for (int i = 0; i < n; i++) { if (stood[i] < least) continue;
                    V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
                    if (m_abs(cs - at) > within || m_abs(cl) > 120) continue;
                    double o[18]; traffic_car_state(*s.traffic, i, s.clock, o);
                    printf("  car %d stood %.0f s at s %.0f, %.1f out; street %d (class %.0f%s, %.0f m) at %.0f going %+.0f; held %.0f; next %s in %.1f m (junction %.0f, state %.0f); front car %.0f, %.1f m; tracks in %.1f m\n",
                           i, stood[i], cs, cl, (int)o[0], o[13], o[4] ? ", track street" : "", o[3], o[1], o[2], o[5], o[7] == 1 ? "stop sign" : o[7] == 2 ? "signal" : "none", o[6], o[8], o[9], o[11], o[10], o[12]); } }
        }
        return 0;
    }
    if (getenv("RAILAUDIT")) {    /* every place a street with traffic crosses our tracks on the level without gates (where its vehicles wait while a train is near):
                                     miles, the street and its class, the angle it crosses at, and how far the mapped point before the crossing lies from it (where the
                                     crossing was taken to be up to 0.2.79: with OLD_RAILS=1 the list is as it was then). RAILAUDIT=s0,s1: only between those. */
        double a0 = 0, a1 = 1e9; sscanf(getenv("RAILAUDIT"), "%lf,%lf", &a0, &a1);
        static double o[7 * 4096]; int n = traffic_tool_rails(*s.traffic, o, 4096), shown = 0, far = 0, slant = 0;
        for (int i = 0; i < n; i++) { const double* q = o + i * 7; if (q[1] < a0 || q[1] > a1) continue; shown++; if (q[3] > 3) far++; if (q[4] > 0.6) slant++;
            printf("  %7.3f mi (s %.1f)  street %4.0f class %.0f  at %.1f m along it  along the line %.2f%s  the mapped point %.1f m before the crossing%s  the crossing %.1f m either way\n", q[1] / 1609.344, q[1], q[0], q[5], q[2], q[4], q[4] > 0.6 ? " (NEW: under 53 degrees)" : "", q[3], q[3] > 3 ? " (over 3 m)" : "", q[6]); }
        printf("%d ungated crossings of our tracks by streets with traffic; %d with the mapped point over 3 m before the crossing; %d crossing at under 53 degrees\n", shown, far, slant);
        return 0;
    }
    if (getenv("CARPATH")) {      /* one road vehicle followed: CARPATH=hour,seconds,vehicle[,s0,s1]. Every half second (while it is between s0 and s1 along the line):
                                     where it is along the line and out from our track, how far its wheels stand over the rail's level there, its speed. */
        double hour = 10, run = 120, a0 = 0, a1 = 1e9; int v = 0; sscanf(getenv("CARPATH"), "%lf,%lf,%d,%lf,%lf", &hour, &run, &v, &a0, &a1);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = (a0 > 0 ? a0 : 146000) - 300; s.train.v = 0; s.train.lever = -1; const double keep = s.train.s;
        for (double tt = 0, next = 0; tt < run; tt += 0.1) {
            sim_step(0.1); s.train.s = keep; s.train.v = 0;
            if (tt < next || v < 0 || v >= traffic_count(*s.traffic) || !traffic_active(*s.traffic, v)) continue;
            next = tt + 0.5; V3 fw, p = traffic_car(*s.traffic, sc, v, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
            if (cs < a0 || cs > a1) continue;
            printf("  t=%6.1f  s %.1f  out %+6.1f  over the rail %+.3f m  %4.1f m/s\n", tt, cs, cl, p.y - route_frame(rd, cs).p.y, traffic_car_speed(*s.traffic, v));
        }
        return 0;
    }
    if (getenv("STOPS")) {        /* every stop a road vehicle makes beside a stretch of line while a train goes by: STOPS=hour,seconds,s0,s1[,out,train from,train speed,least].
                                     The train starts `train from` metres from s0 (negative: south of it) and runs at `train speed` m/s (negative: southwards; 0: it stands
                                     there). Each time a vehicle within `out` of our track between s0 and s1 has stood still for `least` seconds or more: when it stopped and
                                     for how long, where (along the line, out from our track), whether that is on a street the track lies in, its street and way, and what
                                     was ahead of it when it stopped (traffic_car_state). STANDING (above) lists only what is still standing at each half minute. */
        double hour = 10, run = 240, a0 = 0, a1 = 0, out = 60, toff = -600, tv = 8, least = 6; sscanf(getenv("STOPS"), "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &hour, &run, &a0, &a1, &out, &toff, &tv, &least);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1);
        const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = a0 + toff; s.train.v = m_abs(tv); s.train.lever = -1; if (tv < 0) s.train.dir = -1;
        struct Spell { double t0, len, cs, cl, st[18]; }; const int NC = traffic_count(*s.traffic); Spell* sp = (Spell*)calloc((size_t)NC + 1, sizeof(Spell));
        int nstops = 0; double longest = 0;
        auto done = [&](int i) { Spell& q = sp[i];
            if (q.len >= least) { nstops++; longest = m_max(longest, q.len);
                printf("  vehicle %5d stood %5.1f s from t=%5.1f at s %.1f, %+.1f out%s; street %d (class %.0f%s) at %.0f going %+.0f; next %s in %.1f m (junction %.0f, state %.0f); front vehicle %.0f, %.1f m; tracks in %.1f m\n",
                       i, q.len, q.t0, q.cs, q.cl, world_street_on(rd, route_frame(rd, q.cs).p.x + route_frame(rd, q.cs).r.x * q.cl, route_frame(rd, q.cs).p.z + route_frame(rd, q.cs).r.z * q.cl) ? " (IN the track street)" : "",
                       (int)q.st[0], q.st[13], q.st[4] ? ", track street" : "", q.st[1], q.st[2], q.st[7] == 1 ? "stop sign" : q.st[7] == 2 ? "signal" : "none", q.st[6], q.st[8], q.st[9], q.st[11], q.st[10], q.st[12]); }
            q.len = 0; };
        for (double tt = 0; tt < run; tt += 0.05) {
            sim_step(0.05); s.train.s = a0 + toff + tv * tt; s.train.v = m_abs(tv); if (tv < 0) s.train.dir = -1;
            for (int i = 0; i < NC; i++) {
                const bool still = traffic_active(*s.traffic, i) && traffic_car_speed(*s.traffic, i) < 0.05;
                if (!still) { if (sp[i].len > 0) done(i); continue; }
                if (sp[i].len <= 0) {
                    V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
                    if (cs < a0 || cs > a1 || m_abs(cl) > out) continue;
                    sp[i].t0 = tt; sp[i].cs = cs; sp[i].cl = cl; traffic_car_state(*s.traffic, i, s.clock, sp[i].st);
                }
                sp[i].len += 0.05;
            }
        }
        for (int i = 0; i < NC; i++) if (sp[i].len > 0) done(i);
        printf("%d stops of %.0f s or more between s %.0f and %.0f within %.0f m of the track in %.0f s (the longest %.1f s); the train from %+.0f at %.1f m/s\n", nstops, least, a0, a1, out, run, longest, toff, tv);
        free(sp); return 0;
    }
    if (getenv("CARHIT")) {       /* road vehicles a train runs through: CARHIT=hour,seconds,s0,s1[,train speed]. A train of ours runs back and forth over s0 to s1 (from 900 m before to
                                     600 m beyond) at that speed (25 m/s) on the track of its direction, and every twentieth of a second each vehicle beside it is looked at: one whose
                                     middle is within 2.4 m of that track's, between the train's two ends, is in the train. Lists where, in which street, and whether it stood or ran. */
        double hour = 10, run = 300, a0 = 0, a1 = 0, tv = 25; sscanf(getenv("CARHIT"), "%lf,%lf,%lf,%lf,%lf", &hour, &run, &a0, &a1, &tv);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        const int NC = traffic_count(*s.traffic); unsigned char* in = (unsigned char*)calloc((size_t)NC + 1, 1); int hits = 0, passes = 0, seen = 0; double x = a0 - 900; int d = 1; const double L = TRAIN_LENGTH;
        s.train.s = x; s.train.dir = 1; for (int k = 0; k < 600; k++) { sim_step(0.05); s.train.s = x; s.train.v = 0; }       /* (the traffic fills) */
        for (double tt = 0; tt < run; tt += 0.05) {
            x += d * tv * 0.05; if (d > 0 ? x > a1 + 600 : x < a0 - 600) { d = -d; passes++; x = d > 0 ? a0 - 900 : a1 + 900; memset(in, 0, (size_t)NC); }
            s.train.dir = d; s.train.s = x; s.train.v = tv; s.train.lever = 0; sim_step(0.05); s.train.s = x; s.train.v = tv; s.train.dir = d;
            for (int i = 0; i < NC; i++) {
                if (!traffic_active(*s.traffic, i)) continue;
                V3 fw, p = traffic_car(*s.traffic, sc, i, fw); const Frame f = route_frame(rd, x); if ((p.x - f.p.x) * (p.x - f.p.x) + (p.z - f.p.z) * (p.z - f.p.z) > (L + 60) * (L + 60)) continue;
                double cs, cl; route_locate(rd, p.x, p.z, cs, cl); if (cs < a0 || cs > a1) continue;
                const double lat = d > 0 ? 0 : route_southbound(rd, cs), back = (x - cs) * d; seen++;
                if (m_abs(p.y - route_frame(rd, cs).p.y) < 2.5 && m_abs(cl - lat) < 2.4 && back > 0 && back < L) { if (!in[i]) { in[i] = 1; hits++; double st[18]; traffic_car_state(*s.traffic, i, s.clock, st);
                    if (hits <= 40) printf("  vehicle %5d in a %sbound train at s %.1f, %+.1f out, %.1f m/s, %.0f m behind its front; street %d\n", i, d > 0 ? "north" : "south", cs, cl, traffic_car_speed(*s.traffic, i), back, (int)st[0]); } }
            }
        }
        printf("%d vehicles run through by a train between s %.0f and %.0f in %.0f s (%d passes at %.0f m/s; vehicles looked at %d times)\n", hits, a0, a1, run, passes, tv, seen); free(in); return 0;
    }
    if (getenv("XSPOTS")) {       /* every level crossing of the line: its place, the street's kind, width and flags (16: no sidewalks), gates or none, the angle it crosses at */
        static double o[6 * 2000]; const int n = world_crossing_spots(o, 2000); const SceneData& sc = *s.world.scene; const RouteData& rd = *s.world.route;
        for (int i = 0; i < n; i++) {
            const double* q = o + i * 6; const int r = (int)q[1]; const Frame f = route_frame(rd, q[0]); int g = -1; for (int c = 0; c < sc.ncross; c++) if (fabs(sc.cross[c].s - q[0]) < 40) g = c;
            printf("%.4f mi s %.1f street %d kind %d width %.1f flags %d %s angle %.0f way %.3f %.3f\n", q[0] / 1609.344, q[0], r, r < 0 ? -1 : sc.roads[r].kind, r < 0 ? 0 : sc.roads[r].width, r < 0 ? 0 : sc.roads[r].flags, g < 0 ? "open" : sc.cross[g].name, acos(fmin(1, fabs(q[4] * f.t.x + q[5] * f.t.z))) * 180 / 3.14159265, q[4] * f.r.x + q[5] * f.r.z, q[4] * f.t.x + q[5] * f.t.z);
        }
        return 0;
    }
    if (getenv("WAITS")) {        /* where vehicles wait for our trains (traffic_tool_waits): the faulty ones: a street that knows nothing of the tracks it crosses, a first vehicle standing beyond them, or one within
                                     2.2 m of a track's middle. WAITS=2: every one */
        static double o[10 * 4000]; const int n = traffic_tool_waits(s.world, *s.traffic, o, 4000), all = atoi(getenv("WAITS")); int bad = 0, kinds[3] = {0, 0, 0}; const SceneData& sc = *s.world.scene;
        for (int i = 0; i < n; i++) {
            const double* q = o + i * 10; const bool f = q[4] == 0 || q[6] < 0 || q[7] < 2.2; kinds[(int)q[4]]++; if (f) bad++; if (!f && all < 2) continue;
            printf("%s %.3f mi (s %.0f) street %d class %d going %+d, %.0f degrees off the line: ", f ? "FAULT" : "     ", q[3] / 1609.344, q[3], (int)q[0], (int)q[9], (int)q[1], acos(fmin(1, q[8])) * 180 / 3.14159265);
            if (q[4] == 0) printf("waits for nothing\n"); else printf("%s%s, its front %.1f m short of the tracks' middle, the vehicles %.1f m from a track\n", q[4] == 1 ? "gates of " : "no gates", q[5] >= 0 && sc.cross[(int)q[5]].name ? sc.cross[(int)q[5]].name : "", q[6], q[7]);
        }
        printf("streets' ways over our tracks on the level: %d (at gates %d, without %d, waiting for nothing %d); faults: %d\n", n, kinds[1], kinds[2], kinds[0], bad); return 0;
    }
    if (getenv("ONSIDE")) {       /* road vehicles that stand on a track beside ours: ONSIDE=hour,s0,s1[,m/s,least seconds,gap]. Trains of ours run north over s0 to s1 one after another, `gap` seconds
                                     apart (120), each from 900 m before s0, and every tenth of a second each vehicle within 150 m of our line that stands still with some of its length within 1.75 m
                                     of the middle of a side track as drawn (another railroad's, a siding, a yard's), at the rails' level, is noted. One line for each place where one stood so for
                                     `least` seconds (1) or longer. With OLD_XT=1: as up to 0.3.17 */
        double hour = 12, a0 = 0, a1 = 0, tv = 30, least = 1, gap = 120; sscanf(getenv("ONSIDE"), "%lf,%lf,%lf,%lf,%lf,%lf", &hour, &a0, &a1, &tv, &least, &gap);
        sim_other_trains(false); sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const int NC = traffic_count(*s.traffic);
        const Frame fa = route_frame(rd, a0), fb = route_frame(rd, a1); static double pc[6 * 20000];
        const int np = world_side_pieces(rd, fmin(fa.p.x, fb.p.x) - 200, fmin(fa.p.z, fb.p.z) - 200, fmax(fa.p.x, fb.p.x) + 200, fmax(fa.p.z, fb.p.z) + 200, pc, 20000);
        auto sideTrack = [&](V3 q) { for (int i = 0; i < np; i++) { const double* g = pc + i * 6; if (fabs(q.x - g[0]) > 40 || fabs(q.z - g[1]) > 40) continue; const double dx = g[3] - g[0], dz = g[4] - g[1], l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? fmax(0, fmin(1, ((q.x - g[0]) * dx + (q.z - g[1]) * dz) / l2)) : 0;
            if (hypot(g[0] + dx * u - q.x, g[1] + dz * u - q.z) < 1.75 && fabs(g[2] + (g[5] - g[2]) * u - q.y) < 1.5) return true; } return false; };
        struct Stood { double t, s, lat, train; }; std::vector<Stood> on((size_t)NC, Stood{0, 0, 0, 0}); std::map<long, std::pair<int, Stood>> at; int all = 0; double clock = 0;
        auto close = [&](int i) { Stood& q = on[(size_t)i]; if (q.t >= least) { all++; auto& e = at[(long)floor(q.s / 25 + 0.5)]; e.first++; if (q.t > e.second.t) e.second = q; } q.t = 0; };
        s.train.dir = 1; for (int k = 0; k < 500; k++) { s.train.s = a0 - 900; s.train.v = 0; s.train.lever = -1; sim_step(0.05); }
        for (int pass = 0; pass < 3; pass++) for (double x = a0 - 900; x < a1 + 300 + tv * gap; x += tv * 0.1, clock += 0.1) {
            const double tx = fmin(x, a1 + 2500);      /* (beyond the stretch it runs on out of the way, and the streets have `gap` seconds to themselves) */
            for (int h = 0; h < 2; h++) { s.train.s = tx + (x < a1 + 2500 ? tv * 0.05 * h : 0); s.train.v = x < a1 + 2500 ? tv : 0; s.train.lever = 0; s.train.dir = 1; sim_step(0.05); }
            for (int i = 0; i < NC; i++) {
                bool stands = false; double cs = 0, cl = 0;
                if (traffic_active(*s.traffic, i) && traffic_car_speed(*s.traffic, i) < 0.05) {
                    V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw); route_locate(rd, p.x, p.z, cs, cl);
                    if (cs > a0 - 200 && cs < a1 + 200 && fabs(cl) < 150) { double st[18]; traffic_car_state(*s.traffic, i, s.clock, st); for (int e = -2; e <= 2 && !stands; e++) stands = sideTrack(p + fw * (st[17] * e / 2)); } }
                Stood& q = on[(size_t)i]; if (stands) { if (q.t == 0) q = Stood{0, cs, cl, tx}; q.t += 0.1; } else if (q.t > 0) close(i);
            }
        }
        for (int i = 0; i < NC; i++) if (on[(size_t)i].t > 0) close(i);
        for (auto& e : at) printf("%.2f mi (s %.0f, %+.1f m from our track): %d vehicles stood on a side track, one for %.1f s (the train %+.0f m from there when it began)\n", e.second.second.s / 1609.344, e.second.second.s, e.second.second.lat, e.second.first, e.second.second.t, e.second.second.train - e.second.second.s);
        printf("%d vehicles stood on a side track beside s %.0f to %.0f in %.0f s, at %zu places (%d pieces of side track about)\n", all, a0, a1, clock, at.size(), np); return 0;
    }
    if (getenv("XBUCKS")) {       /* the crossbucks as the sections set them up (src/world.cpp, build_crossing): XBUCKS=s0,s1. One line each: where along our line and how far out, its crossing, how many
                                     tracks it guards, and which it is: at a crossing without gates, beyond our gates where another track lies outside them, or at other tracks that are a crossing
                                     of their own. With OLD_XT=1: as up to 0.3.17 */
        double a = 0, b = 1e9; sscanf(getenv("XBUCKS"), "%lf,%lf", &a, &b); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; b = fmin(b, route_length(rd));
        WORLD_XBUCK_LOG = true; world_requality(s.world); for (double at = a; at <= b; at += 600) world_update(s.world, at, 0); WORLD_XBUCK_LOG = false;      /* (every section of the stretch built once, in order) */
        static double o[6 * 4000]; const int n = world_crossbucks(o, 4000); int kinds[3] = {0, 0, 0}, moved = 0;
        for (int i = 0; i < n; i++) {
            const double* q = o + i * 6; double ss, ll; bool twice = false; for (int k = 0; k < i && !twice; k++) twice = fabs(o[k * 6] - q[0]) < 0.01 && fabs(o[k * 6 + 1] - q[1]) < 0.01;
            if (twice) continue; route_locate(rd, q[0], q[1], ss, ll); const char* name = "no gates"; for (int c = 0; c < sc.ncross; c++) if (fabs(sc.cross[c].s - q[2]) < 40 && sc.cross[c].name) name = sc.cross[c].name;
            kinds[(int)q[4]]++; moved += q[5] > 0;
            const V3 P[1] = {V3{q[0], world_stand(rd, q[0], q[1]), q[1]}}; const double side = world_tracks_clear(rd, P, 1, 2.5), own = fmin(fabs(ll), fabs(ll - route_southbound(rd, ss)));
            printf("%.3f mi (crossing at s %.0f, %s): at s %.1f, %+.1f m from our track, %.1f m from the nearest track's middle; %d tracks; %s%s%s\n", q[2] / 1609.344, q[2], name, ss, ll, fmin(side, own), (int)q[3],
                   q[4] == 0 ? "a crossing without gates" : q[4] == 1 ? "beyond our gates" : "other tracks, a crossing of their own", q[5] > 0 ? "; moved off a roadway" : "", world_in_roadway(sc, (int)(q[2] / SECTION_LEN), q[0], q[1]) ? "; IN A ROADWAY" : "");
        }
        printf("crossbucks: %d (at crossings without gates %d, beyond our gates %d, at other tracks' own crossings %d; moved off a roadway %d)\n", kinds[0] + kinds[1] + kinds[2], kinds[0], kinds[1], kinds[2], moved); return 0;
    }
    if (getenv("XTRACKS")) {      /* level crossings where another track lies beside ours (src/traffic.cpp, "other tracks beside ours"): each way a street with traffic crosses our tracks on the level where a
                                     side track as drawn (another railroad's, a siding, a yard's) is of one crossing with them: the tracks along the street, going its way (metres beyond the middle of
                                     ours; * one that a train of the C&NW's or a yard move runs on), where the first vehicle's front stands for a train, and how near the middle of a side track 14 m of
                                     vehicles standing there come (ON: within 2.2 m; AMONG: a track of the crossing lies behind the first vehicle's front). XTRACKS=2: every way, with the side
                                     tracks within 150 m that are not of the crossing too (in brackets). XTRACKS=3: and every gate's mast, how far it and its lowered arm stand from a side
                                     track's middle (FOUL: within 2.8 m). With OLD_XT=1: as up to 0.3.17 */
        static double o[10 * 4000]; const int n = traffic_tool_waits(s.world, *s.traffic, o, 4000), all = atoi(getenv("XTRACKS")); const SceneData& sc = *s.world.scene; int ways = 0, on = 0, between = 0;
        std::map<int, std::vector<std::pair<double, int>>> moves;      /* each street's crossings of a track that trains are run on: how far along it, the leg */
        for (int i = 0, total = traffic_move_crossings(*s.traffic, -1, nullptr, nullptr, nullptr, nullptr, nullptr); i < total; i++) { int path, leg; double along, arc; V3 at; traffic_move_crossings(*s.traffic, i, &path, &along, &leg, &arc, &at); moves[path].push_back({along, leg}); }
        for (int i = 0; i < n; i++) {
            const double* q = o + i * 10; if (q[4] == 0) continue;
            static double tr[6 * 48]; const int nt = traffic_tool_tracks(s.world, *s.traffic, (int)q[0], q[2], tr, 48), dir = (int)q[1]; int others = 0;
            for (int k = 0; k < nt; k++) if (tr[k * 6 + 5] > 0 && tr[k * 6 + 3] >= 10) others++;
            if (!others && all < 2) continue;
            const double clear = traffic_tool_clear(s.world, *s.traffic, (int)q[0], dir, q[2], q[6], 14); double lo = 0, hi = 0, behind = 0;
            for (int k = 0; k < nt; k++) if (tr[k * 6 + 5] > 0 && tr[k * 6 + 3] >= 10) { const double e = tr[k * 6] * dir; lo = fmin(lo, e - tr[k * 6 + 1]); hi = fmax(hi, e + tr[k * 6 + 1]); if (e < -q[6]) behind = fmax(behind, -e); }
            if (others) { ways++; if (clear < 2.2) on++; else if (behind > 0) between++; }
            printf("%s %.3f mi (s %.0f) street %d class %d going %+d, %.0f degrees off the line, %s%s: tracks", !others ? "     " : clear < 2.2 ? "ON   " : behind > 0 ? "AMONG" : "clear", q[3] / 1609.344, q[3], (int)q[0], (int)q[9], dir, acos(fmin(1, q[8])) * 180 / 3.14159265,
                   q[4] == 1 ? "gates of " : "no gates", q[5] >= 0 && sc.cross[(int)q[5]].name ? sc.cross[(int)q[5]].name : "");
            for (int k = dir > 0 ? 0 : nt - 1; k >= 0 && k < nt; k += dir) {
                const double* t = tr + k * 6; const int id = (int)t[3], kind = (int)t[4]; bool run = false; int leg = -1;
                for (auto& mv : moves[(int)q[0]]) if (fabs(mv.first - (q[2] + t[0])) < 3) { run = true; leg = mv.second; }
                if (t[5] == 0 && all < 2) continue;
                printf(" %s%+.1f %s%s%s", t[5] > 0 ? "" : "(", t[0] * dir, id < 10 ? "ours" : run && leg >= CNW_LEG0 ? "C&NW" : (kind & 16384) ? "NSL" : (kind & (4 | 8388608 | 262144)) ? "yard" : (kind & (524288 | 1048576)) ? "line" : "other", run ? "*" : "", t[5] > 0 ? "" : ")");
            }
            printf("; the first vehicle's front %.1f m short of our middle", q[6]);
            if (others) printf("; side tracks' crossings from %.1f to %+.1f; 14 m of vehicles %.1f m from a side track's middle", lo, hi, clear > 1e8 ? 999.0 : clear);
            printf("\n");
        }
        {   /* the gates' masts and lowered arms against the side tracks as drawn */
            const RouteData& rd = *s.world.route; int foul = 0;
            for (int i = 0; i < sc.ncross; i++) for (int k = 0; k < 2; k++) {
                double len; const Placement p = signal_place(rd, sc.cross[i], k, len); const V3 P[2] = {p.o, p.o + p.x * len}; const double mast = world_tracks_clear(rd, P, 1, 1.5), arm = world_tracks_clear(rd, P, 2, 1.5);
                double ms, ml; route_locate(rd, p.o.x, p.o.z, ms, ml);
                if (arm < 2.8 || all >= 3) { foul += arm < 2.8; printf("%s %.3f mi %s: mast %d (%+.1f m from our track) %.1f m from a side track's middle, its lowered arm %.1f m\n", arm < 2.8 ? "FOUL " : "     ", sc.cross[i].s / 1609.344, sc.cross[i].name ? sc.cross[i].name : "", k, ml, mast > 1e8 ? 999.0 : mast, arm > 1e8 ? 999.0 : arm); }
            }
            printf("gated crossings: %d; masts or lowered arms within 2.8 m of a side track's middle: %d\n", sc.ncross, foul);
        }
        printf("ways over our tracks with a side track of the same crossing: %d; vehicles waiting for a train stand on a side track at %d of them, between tracks at %d\n", ways, on, between); return 0;
    }
    if (getenv("ONTRACKS")) {     /* road vehicles that stand on our tracks: ONTRACKS=hour,s0,s1[,m/s,least seconds]. A train of ours runs from 900 m before s0 to s1 (northbound at 30 m/s), and every
                                     tenth of a second each vehicle about it that stands still with some of its length within 1.75 m of either track's middle, at the rails' level, is noted. One line for each
                                     that stood so for a second (or the seconds given) or longer: where, for how long, how far off the train was when it began, its street. */
        double hour = 12, a0 = 0, a1 = 0, tv = 30, least = 1; sscanf(getenv("ONTRACKS"), "%lf,%lf,%lf,%lf,%lf", &hour, &a0, &a1, &tv, &least);
        sim_other_trains(false); sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const int NC = traffic_count(*s.traffic);
        struct Stood { double t, s, lat, train; }; std::vector<Stood> on((size_t)NC, Stood{0, 0, 0, 0}); std::map<long, std::pair<int, Stood>> at; double x = a0 - 900; int all = 0;
        auto close = [&](int i) { Stood& q = on[(size_t)i]; if (q.t >= least) { all++; auto& e = at[(long)floor(q.s / 25 + 0.5)]; e.first++; if (q.t > e.second.t) e.second = q; if (getenv("ONTRACKS_ALL")) { double st[18]; traffic_car_state(*s.traffic, i, s.clock, st); printf("  vehicle %d stood %.1f s at %.3f mi (s %.1f) %+.1f m, the train %.0f m off when it began; street %d\n", i, q.t, q.s / 1609.344, q.s, q.lat, q.s - q.train, (int)st[0]); } } q.t = 0; };
        s.train.dir = 1; for (int k = 0; k < 500; k++) { s.train.s = x; s.train.v = 0; s.train.lever = -1; sim_step(0.05); }
        for (; x < a1; x += tv * 0.1) {
            for (int h = 0; h < 2; h++) { s.train.s = x + tv * 0.05 * h; s.train.v = tv; s.train.lever = 0; s.train.dir = 1; sim_step(0.05); }
            for (int i = 0; i < NC; i++) {
                bool stands = false; double cs = 0, cl = 0;
                if (traffic_active(*s.traffic, i) && traffic_car_speed(*s.traffic, i) < 0.05) {
                    V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw); const Frame f = route_frame(rd, x); if ((p.x - f.p.x) * (p.x - f.p.x) + (p.z - f.p.z) * (p.z - f.p.z) < 1500.0 * 1500.0) {
                        double st[18]; traffic_car_state(*s.traffic, i, s.clock, st);
                        for (int e = -2; e <= 2 && !stands; e++) { const V3 q = p + fw * (st[17] * e / 2); route_locate(rd, q.x, q.z, cs, cl); const double sb = route_southbound(rd, cs); if ((m_abs(cl) < 1.75 || m_abs(cl - sb) < 1.75) && m_abs(p.y - route_frame(rd, cs).p.y) < 1.5) stands = true; } } }
                Stood& q = on[(size_t)i]; if (stands) { if (q.t == 0) q = Stood{0, cs, cl, x}; q.t += 0.1; } else if (q.t > 0) close(i);
            }
        }
        for (int i = 0; i < NC; i++) if (on[(size_t)i].t > 0) close(i);
        for (auto& e : at) printf("%.2f mi (s %.0f, %+.1f m): %d vehicles stood on the tracks, one for %.1f s, the train %.0f m off when it began\n", e.second.second.s / 1609.344, e.second.second.s, e.second.second.lat, e.second.first, e.second.second.t, e.second.second.s - e.second.second.train);
        printf("%d vehicles stood on the tracks between s %.0f and %.0f, at %zu places\n", all, a0, a1, at.size()); return 0;
    }
    if (getenv("CARTRACE")) {     /* a car followed along the Milwaukee track streets: CARTRACE=hour,seconds,from,to (metres beyond ROUTE_STREET0 it must lie between at the start).
                                     Each 2 s: where along the line, how far out from our track, its height over the rail, its speed, and the most it moved sideways in one step. */
        double hour = 10, run = 200, a0 = 4334, a1 = 4500; sscanf(getenv("CARTRACE"), "%lf,%lf,%lf,%lf", &hour, &run, &a0, &a1);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = ROUTE_STREET0 + 4400; s.train.v = 0; s.train.lever = -1;
        for (int k = 0; k < 40; k++) sim_step(0.05);
        for (int want = -1; want <= 1; want += 2) {
            int pick = -1; double best = 1e9;
            for (int i = 0; i < traffic_count(*s.traffic); i++) {
                if (!traffic_active(*s.traffic, i)) continue;
                V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
                Frame f = route_frame(rd, cs); double al = fw.x * f.t.x + fw.z * f.t.z;
                double d = cs - ROUTE_STREET0;
                if (m_abs(cl) > 160 || (want < 0 ? (d < a0 || d > a1) : (d < 2600 || d > 4200))) continue;
                bool south = want < 0;                                       /* one heading for the street southwards, then one coming up it */
                double score = south ? m_abs(cl + 60) : m_abs(d - 3600);
                double tor = fw.x * f.r.x + fw.z * f.r.z;                    /* towards the tracks from the west */
                if (south ? (tor > 0.5 && cl < -12 && cl > -140) : (al > 0.5 && d < a0 - 200)) if (score < best) { best = score; pick = i; }
            }
            if (pick < 0) { printf("no car found (%s)\n", want < 0 ? "southbound" : "northbound"); continue; }
            printf("car %d, %s:\n", pick, want < 0 ? "turning in from Clybourn Street and down the street" : "up the street");
            V3 fw, prev = traffic_car(*s.traffic, sc, pick, fw); double worst = 0, next = 0, minTrack = 1e9, maxOff = 0, minAt = 0;
            for (double tt = 0; tt < run && traffic_active(*s.traffic, pick); tt += 0.05) {
                sim_step(0.05);
                V3 p = traffic_car(*s.traffic, sc, pick, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
                Frame f = route_frame(rd, cs); V3 dd = p - prev; dd.y = 0;
                double side = m_abs(dd.x * fw.z - dd.z * fw.x); if (side > worst) worst = side;
                double d = cs - ROUTE_STREET0;
                if (d > 2500 && d < 4300) { double mt = m_min(m_abs(cl), m_abs(cl - route_southbound(rd, cs))); if (mt < minTrack) { minTrack = mt; minAt = d; } maxOff = m_max(maxOff, m_abs(cl - route_southbound(rd, cs) * 0.5)); }
                if (tt >= next) { printf("  t=%5.1f  %6.0f m  out %6.1f  over rail %5.2f  %4.1f m/s  sideways/step max %.3f\n", tt, d, cl, p.y - f.p.y, traffic_car_speed(*s.traffic, pick), worst); next += getenv("CARTRACE_EVERY") ? atof(getenv("CARTRACE_EVERY")) : 4; worst = 0; }
                prev = p;
            }
            printf("  on the street run: nearest to a track's centre %.2f m (at %.0f m); furthest from the street's middle %.2f m\n", minTrack, minAt, maxOff);
        }
        return 0;
    }
    if (getenv("CARSNEAR")) {     /* road vehicles beside a stretch of line: CARSNEAR=hour,seconds,s0,s1[,out]. The train stands 300 m short. Each vehicle seen within `out` of
                                     the track there: how long, where it went (along the line, and out from our track), the least and most its wheels stood over the rail's level,
                                     its slowest speed, and how long it stood still within 2.6 m of a track's centre line. */
        double hour = 10, run = 120, a0 = 0, a1 = 0, out = 30; sscanf(getenv("CARSNEAR"), "%lf,%lf,%lf,%lf,%lf", &hour, &run, &a0, &a1, &out);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = a0 - 300; s.train.v = 0; s.train.lever = -1;
        struct Seen { double t, s0, s1, l0, l1, ymin, ymax, vmin, onTrack; bool any; }; const int NC = traffic_count(*s.traffic); Seen* seen = (Seen*)calloc((size_t)NC + 1, sizeof(Seen));
        for (double tt = 0; tt < run; tt += 0.1) {
            sim_step(0.1); s.train.s = a0 - 300; s.train.v = 0;
            for (int i = 0; i < NC; i++) {
                if (!traffic_active(*s.traffic, i)) continue;
                V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl);
                if (cs < a0 || cs > a1 || m_abs(cl) > out) continue;
                Seen& q = seen[i]; double over = p.y - route_frame(rd, cs).p.y, v = traffic_car_speed(*s.traffic, i);
                if (!q.any) q = Seen{0, cs, cs, cl, cl, over, over, v, 0, true};
                q.t += 0.1; q.s0 = m_min(q.s0, cs); q.s1 = m_max(q.s1, cs); q.l0 = m_min(q.l0, cl); q.l1 = m_max(q.l1, cl); q.ymin = m_min(q.ymin, over); q.ymax = m_max(q.ymax, over); q.vmin = m_min(q.vmin, v);
                if (v < 0.2 && m_min(m_abs(cl), m_abs(cl - route_southbound(rd, cs))) < 2.6) q.onTrack += 0.1;
            }
        }
        int n = 0;
        for (int i = 0; i < NC; i++) if (seen[i].any) { const Seen& q = seen[i]; n++;
            printf("vehicle %4d  %5.1f s  along %.0f to %.0f  out %+6.1f to %+6.1f  over the rail %+.3f to %+.3f m  slowest %4.1f m/s  stood on a track %.1f s\n", i, q.t, q.s0, q.s1, q.l0, q.l1, q.ymin, q.ymax, q.vmin, q.onTrack); }
        printf("%d vehicles\n", n);
        return 0;
    }
    if (getenv("TRAINSAT")) {    /* every train of the computer's, one a row, in the world: TRAINSAT=hour[,seconds]: as they stand at that hour by the clock, or that many seconds on. Its family and number (the CTA's: its course), the line it runs on
                                    and how far along that (the CTA's: along its course), the way it runs, its speed, and its front in the world. To be held against the same on another line (LINE): they are one set of trains */
        double hour = 9, run = 0; sscanf(getenv("TRAINSAT"), "%lf,%lf", &hour, &run); sim_other_trains(true); sim_free_camera(400, 1950, spots_doy(), hour * 3600, spots_dst(spots_doy()));
        for (double tt = 0; tt < run; tt += 0.1) sim_step(0.1);
        for (int k = 0; k < NSL_MAX_TRAINS; k++) { const NslTrain& t = s.nsl.trains[k]; double f, v, l; int d; if (!nsl_train(s.nsl, k, f, d, v, l, t.way)) continue; const RouteData& rd = line_route_of(t.way); Frame fr; if (!(d < 0 && route_alt_frame(rd, f, fr))) { fr = route_frame(rd, f); if (d < 0) fr.p = fr.p + fr.r * route_southbound(rd, f); }
            printf("NS %d line %d s %.1f %s %.1f m/s at %.1f %.2f %.1f late %.0f\n", t.no, t.way, f, d > 0 ? "N" : "S", t.vr, fr.p.x, fr.p.y, fr.p.z, nsl_late(s.nsl, k)); }
        for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i]; if (!t.live) continue; const V3 q = cta_train_point(s.cta, line_through(), i); printf("CTA %s s %.1f %s %.1f m/s at %.1f %.2f %.1f cars %d\n", t.line ? CTA_PATHS[t.line - 1].name : "North-South", t.s, t.dir > 0 ? "N" : "S", t.v, q.x, q.y, q.z, t.cars); }
        return 0;
    }
    if (getenv("CTALIST")) {     /* the CTA's trains as they stand at an hour, then after running a while: CTALIST=hour[,seconds[,player s]] */
        double hour = 9, run = 0, ps = 7670, pv = 0; sscanf(getenv("CTALIST"), "%lf,%lf,%lf,%lf", &hour, &run, &ps, &pv);       /* a fourth figure: the player's train runs north at that speed (m/s) from ps */
        static double onSwitch[CTA_MAX_TRAINS]; double worstSwitch = 0; int worstTrain = -1; double worstAt = 0;
        const bool south = getenv("CTASOUTH") != nullptr;      /* CTASOUTH: the player's train runs south instead (by Wells and Van Buren Streets), from ps at pv; SPOTS_DOY: the day (155 a Sunday) */
        static double onXo[CTA_MAX_TRAINS]; double worstXo = 0; int worstXoTrain = -1; double foul = 1e9, foulT = 0, foulX = 1e9, foulXT = 0; int foulTrain = -1, foulXTrain = -1;
        sim_other_trains(true); if (south) sim_configure(13, 0, 1950, spots_doy(), hour * 3600, spots_dst(spots_doy())); else sim_configure(0, 3, 1950, spots_doy(), hour * 3600, 1);
        s.train.s = ps; s.train.v = 0; if (south) s.train.dir = -1;
        const RouteData& rd = *s.world.route;
        for (int pass = 0; pass < 2; pass++) {
            int n[1 + CTA_MAX_PATHS] = {0}; double close = 1e9; int ca = -1, cb = -1;
            for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i]; if (!t.live) continue; n[t.line]++;
                if (!t.line) printf("  North-South train %d: %d cars at line s %.0f, heading %s, %.1f m/s\n", i, t.cars, t.s, t.dir > 0 ? "north" : "south", t.v);
                if (t.line) { const CtaPath& PP = CTA_PATHS[t.line - 1]; int kk = (int)(t.s / PP.step); if (kk > PP.n - 1) kk = PP.n - 1; printf("  AT line s %.0f track %d held %.0f v %.1f : %s train %d course %.0f\n", PP.pt[kk].s, cta_col(PP.pt[kk]), t.held, t.v, PP.name, i, t.s); }
                if (t.line) printf("  %s train %d: %d cars at %.0f m of %.0f, %.1f m/s%s\n", CTA_PATHS[t.line - 1].name, i, t.cars, t.s, (CTA_PATHS[t.line - 1].n - 1) * (double)CTA_PATHS[t.line - 1].step, t.v, t.dwell > 0 ? " (standing)" : "");
                for (int j = i + 1; j < CTA_MAX_TRAINS; j++) { const CtaTrain& o = s.cta.trains[j]; if (!o.live) continue;
                    for (int a = 0; a < t.cars; a++) for (int b2 = 0; b2 < o.cars; b2++) { int ty; double d = length(cta_car_placement(s.cta, rd, i, a, &ty).o - cta_car_placement(s.cta, rd, j, b2, &ty).o); if (d < close) { close = d; ca = i; cb = j; } } } }
            printf("%s: North-South %d", pass ? "after running" : "at the start", n[0]); for (int p2 = 0; p2 < CTA_NPATHS; p2++) printf(", %s %d", CTA_PATHS[p2].name, n[1 + p2]);
            printf("; nearest two cars of different trains %.1f m apart (trains %d and %d)\n", close, ca, cb);
            if (pass == 0) { double worst = 1e9; double nx = 0, nz = 0, nr = 0; const bool near = getenv("CTANEAR") && sscanf(getenv("CTANEAR"), "%lf,%lf,%lf", &nx, &nz, &nr) == 3;      /* CTANEAR=x,z,r: every 5 s, the trains within r of a place */
              for (double tt = 0; tt < run; tt += 0.1) { sim_step(0.1); s.train.s = ps + (south ? -pv : pv) * tt; s.train.v = pv; if (south) s.train.dir = -1;
                if (near && (int)(tt * 10 + 0.5) % 50 == 0) {
                    printf("t=%4.0f s  player at %.0f:", tt, s.train.s);
                    for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i]; if (!t.live || !t.line) continue; V3 q = cta_train_point(s.cta, rd, i); if ((q.x - nx) * (q.x - nx) + (q.z - nz) * (q.z - nz) > nr * nr) continue;
                        const CtaPath& P = CTA_PATHS[t.line - 1]; int k = (int)(t.s / P.step); if (k > P.n - 1) k = P.n - 1;
                        printf("  [%d %.9s%s %d cars at %.0f (track %d, line s %.0f) %.1f m/s%s%s]", i, P.name, P.when == 3 ? " INNER" : "", t.cars, t.s, cta_col(P.pt[k]), P.pt[k].s, t.v, t.dwell > 0 ? " dwell" : "", t.held > 0.5 ? " held" : ""); }
                    printf("\n"); }
                for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i];        /* how long any train stands on a crossover of its own course (any of it between the points and the next track) */
                    bool on = false;
                    if (t.live && t.line) { const CtaPath& P = CTA_PATHS[t.line - 1]; for (int z = 0; z < 2; z++) if (P.xo[2 * z + 1] > P.xo[2 * z] && t.s > P.xo[2 * z] + 1 && t.s - t.cars * (CTA_CAR_L + CTA_CAR_GAP) < P.xo[2 * z + 1] - 1) on = true; }
                    if (on && t.v < 0.05) { onXo[i] += 0.1; if (onXo[i] > worstXo) { worstXo = onXo[i]; worstXoTrain = i; } } else onXo[i] = 0;
                    /* how near a car that is not on the player's own track comes to the player's train (cars on its track are ahead of it or behind: this train does not brake for them) */
                    if (t.live && t.line && pv > 0) { const CtaPath& P = CTA_PATHS[t.line - 1]; V3 hd = cta_train_point(s.cta, rd, i), pn = train_frame(s.train, rd, 0).p;
                        if ((hd.x - pn.x) * (hd.x - pn.x) + (hd.z - pn.z) * (hd.z - pn.z) < 300.0 * 300.0) for (int x = 0; x < t.cars; x++) {
                            const double mid = x * (CTA_CAR_L + CTA_CAR_GAP) + CTA_CAR_L / 2; int k = (int)((t.s - mid) / P.step); if (k < 0) k = 0; if (k > P.n - 1) k = P.n - 1;
                            if (cta_col(P.pt[k]) == s.cta.pcol) continue;
                            int ty; V3 q = cta_car_placement(s.cta, rd, i, x, &ty).o;
                            for (double b = 0; b <= TRAIN_LENGTH; b += 3) { V3 w = train_frame(s.train, rd, b).p; double d = m_sqrt((q.x - w.x) * (q.x - w.x) + (q.z - w.z) * (q.z - w.z)); if (d < foul) { foul = d; foulT = tt; foulTrain = i; } if (P.xo[1] > P.xo[0] && d < foulX) { foulX = d; foulXT = tt; foulXTrain = i; } } } } }
                for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i];        /* how long any train stands on a switch (a place on none of the line's own tracks) */
                    if (!t.live || !t.line) { onSwitch[i] = 0; continue; }
                    const CtaPath& P = CTA_PATHS[t.line - 1]; int k = (int)(t.s / P.step); if (k > P.n - 1) k = P.n - 1;
                    /* (on a switch, or anywhere within 500 m ahead of the player's train on the line: standing there, not at a station) */
                    bool sw = (cta_col(P.pt[k]) < 0 && P.pt[k].s > 0 && k > 8 && k < P.n - 8 && (cta_col(P.pt[k - 8]) >= 0 || cta_col(P.pt[k + 8]) >= 0)) || (pv > 0 && cta_col(P.pt[k]) >= 0 && P.pt[k].s > s.train.s - 30 && P.pt[k].s < s.train.s + 500);
                    if (sw && t.v < 0.05 && t.dwell <= 0) { onSwitch[i] += 0.1; if (onSwitch[i] > worstSwitch) { worstSwitch = onSwitch[i]; worstTrain = i; worstAt = P.pt[k].s; }
                        if (getenv("CTAWHY") && m_abs(onSwitch[i] - 60.0) < 0.05) {          /* a minute standing: who is about */
                            printf("  train %d (%s) has stood a minute at course %.0f m: line s %.0f, track %d, held %.0f; the player's front at %.0f\n", i, P.name, t.s, P.pt[k].s, cta_col(P.pt[k]), t.held, s.train.s);
                            for (int kk = k - 12; kk <= k + 40 && kk < P.n; kk += 4) if (kk >= 0) printf("      course point %+4.0f m: line s %.0f track %d\n", (kk - k) * (double)P.step, P.pt[kk].s, cta_col(P.pt[kk]));
                            V3 me = cta_train_point(s.cta, rd, i);
                            for (int j = 0; j < CTA_MAX_TRAINS; j++) { const CtaTrain& o = s.cta.trains[j]; if (j == i || !o.live) continue; V3 q = cta_train_point(s.cta, rd, j); if (length(q - me) > 400) continue;
                                if (o.line) { const CtaPath& Q = CTA_PATHS[o.line - 1]; int kq = (int)(o.s / Q.step); if (kq > Q.n - 1) kq = Q.n - 1; printf("      near: train %d (%s) %.0f m off, course %.0f m, line s %.0f track %d, %.1f m/s, held %.0f, dwell %.0f\n", j, Q.name, length(q - me), o.s, Q.pt[kq].s, cta_col(Q.pt[kq]), o.v, o.held, o.dwell); }
                                else printf("      near: train %d (North-South, dir %d) %.0f m off, at s %.0f, %.1f m/s, dwell %.0f\n", j, o.dir, length(q - me), o.s, o.v, o.dwell); } } }
                    else onSwitch[i] = 0; }
                for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i]; if (!t.live) continue; for (int j = i + 1; j < CTA_MAX_TRAINS; j++) { const CtaTrain& o = s.cta.trains[j]; if (!o.live || (!o.line && !t.line)) continue;
                    V3 a = cta_train_point(s.cta, rd, i), b2 = cta_train_point(s.cta, rd, j); if (length(a - b2) > 200) continue;
                    for (int x = 0; x < t.cars; x++) for (int y = 0; y < o.cars; y++) { int ty; double d = length(cta_car_placement(s.cta, rd, i, x, &ty).o - cta_car_placement(s.cta, rd, j, y, &ty).o); if (d < worst) { worst = d; if (d < 2.5) printf("    cars meet: trains %d (%s, at %.0f m, %.1f m/s, held %.0f) and %d (%s, at %.0f m, %.1f m/s, held %.0f) %.1f m apart at t=%.0f\n", i, t.line ? CTA_PATHS[t.line - 1].name : "North-South", t.s, t.v, t.held, j, o.line ? CTA_PATHS[o.line - 1].name : "North-South", o.s, o.v, o.held, d, tt); } } } } }
                printf("over %.0f s the nearest any two cars came: %.1f m\n", run, worst);
                printf("the longest any train stood on a switch: %.0f s (train %d, about %.0f m along the line)\n", worstSwitch, worstTrain, worstAt);
                printf("the longest any train stood on a crossover of its own course: %.1f s (train %d)\n", worstXo, worstXoTrain);
                if (pv > 0) { printf("the nearest a car not on the player's track came to the player's train: %.1f m (train %d, %.0f s in)", foul, foulTrain, foulT);
                    if (foulXTrain >= 0) printf("; of a course with crossovers of its own: %.1f m (train %d, %.0f s in)", foulX, foulXTrain, foulXT);
                    printf("\n"); } }
        }
        return 0;
    }
    if (getenv("MOVEX")) {           /* the places a street crosses a yard track that a freight's move takes (src/traffic.cpp): which street, how far
                                        along it, the move's leg and how far along that, and where; a train standing in the yard at the end of that
                                        leg's move, if the leg is the move's last, is said to stand on it or clear of it (MOVEX=its length, metres) */
        sim_free_camera(route_length(*s.world.route) - 400, 1950, spots_doy(), 10 * 3600, spots_dst(spots_doy()));
        const double len = atof(getenv("MOVEX")) > 1 ? atof(getenv("MOVEX")) : 300.0;
        int path = 0, leg = 0; double along = 0, arc = 0; V3 at{}; const int n = traffic_move_crossings(*s.traffic, -1, &path, &along, &leg, &arc, &at);
        printf("%d places a street crosses a yard track on a move\n", n);
        for (int i = 0; i < n; i++) {
            traffic_move_crossings(*s.traffic, i, &path, &along, &leg, &arc, &at);
            int mv = -1; for (int m = 0; m < FREIGHT_NMOVES; m++) if (leg >= FREIGHT_MOVES[m].firstLeg && leg < FREIGHT_MOVES[m].firstLeg + FREIGHT_MOVES[m].nlegs) mv = m;
            const int k = leg - FREIGHT_MOVES[mv].firstLeg; const bool last = k == FREIGHT_MOVES[mv].nlegs - 1, in = fm_for(0, -1, true) == mv || fm_for(1, 1, true) == mv || fm_for(1, -1, true) == mv || fm_for(5, 1, true) == mv;
            double a0, a1; fm_leg_run(mv, k, len, in, &a0, &a1);
            const bool stoodOn = (k == 0 && !in && arc > a0 - len - 6 && arc < a0 + 6) || (last && in && arc > a1 - len - 6 && arc < a1 + 6);
            double ss = 0; fm_point(leg, arc, &ss);
            printf("  street %d at %.0f m along it: leg %d of %s, %.0f m along (%.1f, %.1f; abreast of %.2f mi)%s\n", path, along, k + 1, FREIGHT_MOVES[mv].name, arc, at.x, at.z, ss / 1609.344, stoodOn ? "   ** a train of that length stands on it in the yard **" : "");
        }
        return 0;
    }
    if (getenv("FREIGHTJSON")) {     /* web/freight.json, for the page: the freight runs as the player may drive them and the places they begin and end,
                                        written out of the simulator's own tables (src/freight_run.cpp) so that the two cannot differ */
        auto hhmm = [](int t) { static char b[4][8]; static int q = 0; q = (q + 1) & 3; snprintf(b[q], 8, "%02d:%02d", t / 3600 % 24, t / 60 % 60); return b[q]; };
        printf("{\n \"note\": \"Written by tools/shot (FREIGHTJSON=1 build/shot <dir> none) from src/freight_run.cpp: do not edit. The North Shore Line's freight runs as the player may drive them. No public timetable lists them: every time is ASSUMED (docs/DATA.md).\",\n \"points\": [");
        for (int i = 0; i < freight_points(); i++) printf("%s\n  {\"name\": \"%s\", \"s\": %.1f}", i ? "," : "", freight_point_name(i), freight_point_s(i));
        printf("\n ],\n \"trains\": [");
        for (int r = 0; r < freight_run_count(); r++) {
            int pt[8], tm[8]; const int nc = freight_run_calls(r, pt, tm, 8); int nv = 0; const FreightCar* cars = freight_run_cars(r, &nv);
            /* (the locomotive at its head: the chooser lists the locomotives, and each one's jobs under it) */
            const int lead = nv > 0 ? cars[0].kind : -1; const char* loco = lead == FR_LOCO_459 ? "459" : lead == FR_LOCO_458 ? "458" : lead == FR_LOCO_455 ? "455" : lead == FR_LOCO_PUP ? "pup" : "";
            printf("%s\n  {\"no\": %d, \"run\": %d, \"loco\": \"%s\", \"dir\": \"%s\", \"days\": \"%s\", \"season\": \"\", \"kind\": \"freight\", \"route\": \"skokie\", \"name\": \"%s\", \"lead\": %d, \"stops\": [", r ? "," : "", freight_run_no(r), r, loco, freight_run_dir(r) > 0 ? "N" : "S", freight_run_days(r) == 0x7e ? "xsun" : "daily", freight_run_name(r),
                   /* lead: how long before its time a run that begins in a yard is begun, for its move out onto the main line (whole minutes, in seconds) */
                   freight_run_move(r, false) >= 0 ? (int)ceil((fm_duration(freight_run_move(r, false), freight_run_length(r), false) + 20) / 60.0) * 60 : 0);
            for (int k = 0; k < nc; k++) printf("%s{\"station\": \"%s\", \"time\": \"%s\"}", k ? ", " : "", freight_point_name(pt[k]), hhmm(tm[k]));
            printf("]}");
        }
        /* (the simulator's own list of the places a freight's run may begin and end, for the page to check its list against) */
        sim_consist_freight(0); double mk[MAX_STOPS]; const int nmk = sim_marks(mk, MAX_STOPS); sim_consist_freight(-1);
        printf("\n ],\n \"places\": [");
        for (int i = 0; i < nmk; i++) printf("%s%.0f", i ? ", " : "", mk[i]);
        printf("]\n}\n");
        return 0;
    }
    if (getenv("FREIGHT_DRIVE")) {   /* A freight driven over its run by a simple driver, the other trains running: FREIGHT_DRIVE=run (0 the first of
                                        src/freight_run.cpp's; SPOTS_DOY the day, FREIGHT_SEED the cars). It keeps the limit the HUD gives, brakes for a
                                        lower one ahead, for a red signal and for its next stop, stands at each stop until its time, and when ordered
                                        into a passing track stands in the clear there until told to go on. Printed: each stop against its time, the
                                        orders, its place every five minutes, the most it made, and how far its vehicles' spacing ever was from true. */
        const int run = atoi(getenv("FREIGHT_DRIVE")), doy = spots_doy(); const RouteData& rd = *s.world.route;
        int pt[8], tm[8]; const int nc = freight_run_calls(run, pt, tm, 8);
        sim_other_trains(true); sim_player_train(freight_run_no(run)); sim_consist_freight(run);
        double mark[MAX_STOPS]; const int nm = sim_marks(mark, MAX_STOPS);
        auto idx = [&](int point) { for (int i = 0; i < nm; i++) if (fabs(mark[i] - freight_point_s(point)) < 1) return i; return -1; };
        const int from = idx(pt[0]), to = idx(pt[nc - 1]);
        if (from < 0 || to < 0) { printf("the run's places are not among the %d a freight may start from\n", nm); return 1; }
        /* (after 0.2.82) a run that begins in a yard begins early by as long as the move out of it takes, in whole minutes, as the page begins it (web/freight.json: lead) */
        const int mo = freight_run_move(run, false), lead = mo >= 0 ? (int)ceil((fm_duration(mo, freight_run_length(run), false) + 20) / 60.0) * 60 : 0;
        /* FREIGHT_DRIVE_AT=hours: the run is begun then instead (as a player may set the clock: a computer-run freight may then be due on the same yard track) */
        const double begin = getenv("FREIGHT_DRIVE_AT") ? atof(getenv("FREIGHT_DRIVE_AT")) * 3600 : tm[0] - 60 - lead;
        sim_configure(from, to, 1950, doy, begin, spots_dst(doy));
        sim_stop_areas(0); for (int k = 0; k < nc; k++) sim_stop_area(idx(pt[k]));
        const bool yardStart = s.mv != 0; if (yardStart) printf("it begins in its yard (%s), %d s before its time; its run ends %s\n", FREIGHT_MOVES[s.mv - 1].name, 60 + lead, s.mvEnd ? FREIGHT_MOVES[s.mvEnd - 1].name : "on the main line");
        auto hm = [&](double c) { static char b[4][16]; static int q = 0; q = (q + 1) & 3; snprintf(b[q], 16, "%2d:%02d:%02d", (int)(c / 3600) % 24, (int)(c / 60) % 60, (int)c % 60); return b[q]; };
        int nv = 0; const FreightCar* fc = freight_run_cars(run, &nv); double locos = 0; const double mass = freight_run_mass(run, &locos);
        printf("No. %d %s, %s: %d vehicles, %.0f m, %.0f t (locomotives %.0f t); %d places in the freight's list, from %d (%s) to %d (%s)\n", freight_run_no(run), freight_run_dir(run) > 0 ? "north" : "south", freight_run_name(run), nv, freight_run_length(run), mass / 1000, locos / 1000, nm, from, freight_point_name(pt[0]), to, freight_point_name(pt[nc - 1]));
        const float* H = sim_hud(); Train& p = s.train; const double dt = 0.1;
        int call = 0, lastOrder = 0, lastSig = -9; double vmost = 0, gapWorst = 0, nextLog = 0, t0 = 0, moved = 0; bool done = false, wasAside = false;
        int onLeg = -1; double lastX = 0, lastZ = 0, jump = 0, yardNear = 1e9; int yardSeen[8] = {0}, nSeen = 0, met = 0;
        for (double tt = 0; tt < 4 * 3600 && !done; tt += dt) {
            const double clk = H[HUD_CLOCK] > 0 ? H[HUD_CLOCK] : begin;
            const int stopped = (int)H[HUD_STOPPED_AT] - 1, order = (int)H[HUD_ORDER];
            double stopIn = call < nc ? (mark[idx(pt[call])] - p.s) * p.dir : 1e9; bool hold = false;      /* (to its next stop's mark: the HUD's figure passes to the stop after it 26 m short) */
            if (stopIn < -30) stopIn = 1e9;
            /* (after 0.2.82) the yards' tracks: out of the yard when told the main is clear, then standing on the main until its
               time; a run that ends in a yard goes by its last place's mark to the yard's switch and does what the notices say */
            if (s.mv || (s.mvEnd && call == nc - 1)) stopIn = 1e9;
            if (yardStart && call == 0 && !s.mv) { if (clk < tm[0]) hold = true; else call = 1; }
            if (order == 5) hold = true;
            if (order == 7 || order == 8) stopIn = (double)H[HUD_ORDER_DIST] + 10;
            if (order == 9) stopIn = (double)H[HUD_ORDER_DIST] - 8;
            if (s.mv && s.mvLeg != onLeg) { printf("%s   on the yards' tracks: %s, leg %d (%s), %.0f m to go on it; abreast of %.2f mi\n", hm(clk), FREIGHT_MOVES[s.mv - 1].name, s.mvLeg + 1, fm_leg_dir(FREIGHT_MOVES[s.mv - 1].firstLeg + s.mvLeg) > 0 ? "locomotive leading" : "backing", fm_leg_length(FREIGHT_MOVES[s.mv - 1].firstLeg + s.mvLeg) - s.mvArc, p.s / 1609.344); onLeg = s.mvLeg; }
            if (!s.mv && onLeg >= 0) { printf("%s   on the main line at %.2f mi, doing %.0f mph\n", hm(clk), p.s / 1609.344, p.v / 0.44704); onLeg = -1; }
            if (H[HUD_SIGNAL] == 2 && H[HUD_SIGNAL_DIST] > 0) stopIn = m_min(stopIn, (double)H[HUD_SIGNAL_DIST] - 15);
            if (order == 1 || order == 2) {      /* into the passing track ordered, to stand short of its far switch */
                const double (*sd)[2]; const int ns = nsl_sidings(&sd);
                for (int q = 0; q < ns; q++) if (nsl_siding_held(q)) { const double far = p.dir > 0 ? sd[q][1] : sd[q][0]; stopIn = m_min(stopIn, (far - p.dir * (nsl_siding_turn(q) + 20) - p.s) * p.dir); }
                if (order == 2) hold = true;
            }
            if (order != lastOrder) { printf("%s   order: %s (No. %d), at %.2f mi doing %.0f mph\n", hm(clk), order == 1 ? "take the passing track ahead" : order == 2 ? "in the clear: wait" : order == 3 ? "proceed" : order == 4 ? "the main is clear: out of the yard at 10 mph" : order == 5 ? "in the yard: wait, a train is due on the main" : order == 6 ? "the yard's switch ahead" : order == 7 ? "run on past the crossover and stop" : order == 8 ? "back through the crossover and stop" : order == 9 ? "into the yard track" : "ended", (int)H[HUD_ORDER_NO], p.s / 1609.344, p.v / 0.44704); lastOrder = order; }
            if (stopped >= 0 && call < nc && stopped == idx(pt[call])) {      /* at a stop of the run */
                if (call == 0 && t0 == 0) t0 = clk;
                if (moved > 5 || call == 0) { if (call > 0) printf("%s   at %s, %.0f m from its mark: %+.0f s by the timetable (%s)\n", hm(clk), freight_point_name(pt[call]), fabs(p.s - mark[stopped]), fmod(clk - tm[call] + 86400.0 * 3 + 43200, 86400.0) - 43200, hm(tm[call])); moved = 0; if (call == nc - 1) { done = true; break; } }
                if (clk < tm[call]) hold = true; else if (call < nc - 1) { call++; }
            }
            double lim = H[HUD_LIMIT] > 0 ? H[HUD_LIMIT] : 40.0, vt = lim - 0.4;
            if (H[HUD_LIMIT_NEXT] > 0 && H[HUD_LIMIT_NEXT] < lim) vt = m_min(vt, m_sqrt(H[HUD_LIMIT_NEXT] * H[HUD_LIMIT_NEXT] + 2 * 0.30 * m_max((double)H[HUD_LIMIT_DIST] - 20, 0.0)));
            vt = m_min(vt, m_sqrt(m_max(2 * 0.30 * (stopIn - 4), 0.0)));
            if (hold) vt = 0;
            p.emergency = false; p.lever = (vt < 0.05 && p.v < 0.5) ? -1 : m_clamp((vt - p.v) * 0.8, -1.0, 1.0);
            sim_step(dt); moved += m_abs(p.v) * dt;
            if (p.v > vmost) vmost = p.v;
            if (s.mv) for (int k = 0; k < NSL_MAX_TRAINS; k++) {      /* the computer's freights on the yards' tracks while this one is: how near any comes to it (centre lines; 3.2 m or less is the same track) */
                const NslTrain& o = s.nsl.trains[k]; if (!o.live || !o.move) continue;
                const double ol = nsl_length(s.nsl, k), ml = freight_run_length(run); const int mleg = FREIGHT_MOVES[s.mv - 1].firstLeg + s.mvLeg; double best = 1e9;
                for (double a = 0; a <= ml; a += 3) { const V3 q = fm_point(mleg, s.mvArc - a); for (double b = 0; b <= ol; b += 3) { const V3 w = fm_point(o.leg - 1, o.arc - b); best = m_min(best, m_sqrt((q.x - w.x) * (q.x - w.x) + (q.z - w.z) * (q.z - w.z))); } }
                bool seen = false; for (int x = 0; x < nSeen; x++) if (yardSeen[x] == o.no) seen = true;
                if (!seen && nSeen < 8) { yardSeen[nSeen++] = o.no; printf("%s   No. %d is on the yard's tracks too (%s), %.0f m from this train at the nearest\n", hm(clk), o.no, o.yard == 1 ? "standing before its run" : o.yard == 4 ? "standing, its run over" : "on its move", best); }
                if (best < yardNear) yardNear = best;
                if (best < 3.2 && !met) { met = 1; printf("%s   ** No. %d is on the track this train stands on, %.1f m between their centre lines **\n", hm(clk), o.no, best); }
            }
            { int k, l; const Placement q = sim_player_freight_car(0, &k, &l); const double d = tt > 0 ? m_sqrt((q.o.x - lastX) * (q.o.x - lastX) + (q.o.z - lastZ) * (q.o.z - lastZ)) - m_abs(p.v) * dt : 0; if (d > jump) { jump = d; if (d > 0.5) printf("%s   ** the locomotive moved %.2f m more than it ran in a step, at %.2f mi **\n", hm(clk), d, p.s / 1609.344); } lastX = q.o.x; lastZ = q.o.z; }      /* (the locomotive is never moved but by its own running: no jump where it changes track or leg) */
            if ((int)(tt * 10 + 0.5) % 10 == 0) {      /* the train's vehicles: each as far behind the one ahead as its place in the train says */
                V3 last = {0, 0, 0}; double lastMid = 0;
                for (int c = 0; c < nv; c++) { int k, l; const double mid = fc[c].mid; const Placement q = sim_player_freight_car(c, &k, &l); if (c) { const double e = m_abs(length(q.o - last) - m_abs(mid - lastMid)); if (e > gapWorst) { static double said = 0; if (e > 0.25 && e > said + 0.1 && (said = e) > 0) printf("%s   vehicles %d and %d are %.2f m from their true spacing, %s, abreast of %.2f mi (s %.0f)\n", hm(clk), c - 1, c, e, s.mv ? "on the yards' tracks" : "on the main line", p.s / 1609.344, p.s); gapWorst = e; } } last = q.o; lastMid = mid; }
                (void)rd;
            }
            const bool aside = route_aside != nullptr; if (aside != wasAside) { printf("%s   the passing track's switch is %s, at %.2f mi\n", hm(clk), aside ? "set for it" : "behind it", p.s / 1609.344); wasAside = aside; }
            if ((int)H[HUD_SIGNAL] != lastSig) { if ((int)H[HUD_SIGNAL] == 2) printf("%s   signal at stop %.0f m ahead, at %.2f mi\n", hm(clk), H[HUD_SIGNAL_DIST], p.s / 1609.344); lastSig = (int)H[HUD_SIGNAL]; }
            if (clk >= nextLog) { nextLog = clk + 300; printf("%s at %.2f mi, %.0f mph (limit %.0f), lever %+.2f, next stop %.0f m\n", hm(clk), p.s / 1609.344, p.v / 0.44704, lim / 0.44704, p.lever, H[HUD_NEXT_STOP]); }
        }
        if (yardNear < 1e8) printf("the nearest a computer-run freight on the yards' tracks came to this train while it was on them: %.1f m%s\n", yardNear, met ? "   ** ON ITS TRACK **" : "");
        printf("%s: the most it made %.0f mph; its vehicles' spacing was never more than %.2f m from true; the locomotive never moved more than %.2f m beyond what it ran in a step\n", done && !met ? "run made" : done ? "RUN MADE, BUT A TRAIN MET IT IN THE YARD" : "RUN NOT FINISHED in four hours", vmost / 0.44704, gapWorst, jump);
        return done ? 0 : 1;
    }
    if (getenv("FREIGHTRUN")) {      /* The freight trains through a day, run without drawing: FREIGHTRUN=from,to (hours by the clock; SPOTS_DOY the day:
                                        157 a Tuesday, 155 a Sunday; FREIGHT_SEED which cars). Printed: each freight when it comes out and when it is taken
                                        off, with its vehicles and length; the passing tracks it takes and when it stands in the clear; each train that
                                        goes by it there; how late it ran; and the nearest any other train not in the clear came to it on its own track
                                        (under 150 m is marked: no train should be that near). */
        double h0 = 0, h1 = 26; sscanf(getenv("FREIGHTRUN"), "%lf,%lf", &h0, &h1);
        const int doy = spots_doy();
        sim_other_trains(true);
        /* FREIGHT_PLAYER="dir,mile,hour,mph": the player's train (an Electroliner) is put on the line at that place and hour and
           run in that direction at that speed, braking for any train ahead on its own track (it is parked where no train
           runs before that, and again once it is 3 miles from an end of the line). Its place is printed every two minutes. */
        double pd = 0, pm = 0, ph = 0, pmph = 0; const bool pl = getenv("FREIGHT_PLAYER") && sscanf(getenv("FREIGHT_PLAYER"), "%lf,%lf,%lf,%lf", &pd, &pm, &ph, &pmph) == 4;
        /* FREIGHT_CAM=mile: the free camera stands there (the road traffic runs about it), not at the far end of the line; then
           every road vehicle that comes within 2.4 m of the centre line of the track under a freight on the yards' tracks is
           printed and counted: none should. */
        const double camS = getenv("FREIGHT_CAM") ? atof(getenv("FREIGHT_CAM")) * 1609.344 : route_length(*s.world.route) - 400; int struck = 0, waited = 0; double lastStruck = -1e9;
        if (pl) sim_configure(0, 3, 1950, doy, h0 * 3600, spots_dst(doy)); else sim_free_camera(camS, 1950, doy, h0 * 3600, spots_dst(doy));
        const double PARK = 7250; double pvel = 0, pnext = 0; int pstage = 0;
        if (pl) { s.train.s = PARK; s.train.dir = 1; s.train.v = 0; }
        auto hm = [&](double c) { static char b[4][16]; static int q = 0; q = (q + 1) & 3; snprintf(b[q], 16, "%2d:%02d:%02d", (int)(c / 3600) % 24, (int)(c / 60) % 60, (int)c % 60); return b[q]; };
        struct Seen { bool out, aside, clear; double t0, late, vmax, nearest, nearT, lastS, stoodAt, stood; int nearNo, by[8], nby, no, dir; int oNo[12]; double oGap[12], oT[12], oAt[12]; int no_; int yard; double meet; } seen[16] = {};
        const double dt = 0.5, run = (h1 - h0) * 3600; int runs = 0, close = 0, most = 0;
        for (double tt = 0; tt < run; tt += dt) {
            sim_step(dt);
            const double clk = h0 * 3600 + tt + dt; bool now[16] = {false}; int live = 0;
            if (pl) { Train& p = s.train;
                if (pstage == 0) { p.s = PARK; p.dir = 1; p.v = 0; if (clk >= ph * 3600) { pstage = 1; p.s = pm * 1609.344; p.dir = pd > 0 ? 1 : -1; pvel = 0; s.world.dir = p.dir; printf("%s player's train put on the line at %.2f mi, going %s at up to %.0f mph\n", hm(clk), pm, p.dir > 0 ? "north" : "south", pmph); } }
                else if (pstage == 1) {
                    double room = 1e9; int ahead = 0;
                    for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(s.nsl, k, f, d, v, l) && d == p.dir && !s.nsl.trains[k].clear && (f - p.s) * d > 0) { const double r = (f - d * l - p.s) * d - 30; if (r < room) { room = r; ahead = s.nsl.trains[k].no; } } }
                    const double want = m_min(pmph * 0.44704, m_sqrt(m_max(2 * 0.8 * room, 0.0)));
                    pvel = pvel < want ? m_min(want, pvel + 0.5 * dt) : m_max(want, pvel - 1.2 * dt);
                    p.v = pvel;      /* (the simulator moves it at that speed in its own step) */
                    if (clk >= pnext) { pnext = clk + 120; printf("%s   player at %.2f mi doing %.0f mph", hm(clk), p.s / 1609.344, pvel / 0.44704); if (room < 3000) printf(", %.0f m behind No. %d", room + 30, ahead); printf("\n"); }
                    if (p.s < 3 * 1609.344 + 4000 || p.s > route_length(*s.world.route) - 3 * 1609.344) { pstage = 2; printf("%s player's train taken off at %.2f mi\n", hm(clk), p.s / 1609.344); }
                } else { p.s = PARK; p.dir = 1; p.v = 0; }
            }
            for (int k = 0; k < NSL_MAX_TRAINS; k++) if (s.nsl.trains[k].live) live++;
            if (live > most) most = live;
            if (getenv("FREIGHT_CAM")) for (int k = 0; k < NSL_MAX_TRAINS; k++) {
                const NslTrain& t = s.nsl.trains[k]; if (!t.live || !t.move || (t.yard != 2 && t.yard != 3)) continue;
                const double len = nsl_length(s.nsl, k); const V3 mid = fm_point(t.leg - 1, t.arc - len / 2); const SceneData& sc = *s.world.scene;
                for (int i = 0; i < traffic_count(*s.traffic); i++) {
                    if (!traffic_active(*s.traffic, i)) continue;
                    V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw);
                    if (m_abs(p.x - mid.x) > len / 2 + 60 || m_abs(p.z - mid.z) > len / 2 + 60) continue;
                    double railY = mid.y, best = 1e9; for (double a = 0; a <= len; a += 3) { const V3 w = fm_point(t.leg - 1, t.arc - a); const double d2 = (w.x - p.x) * (w.x - p.x) + (w.z - p.z) * (w.z - p.z); if (d2 < best) { best = d2; railY = w.y; } }      /* (the rail's height where the vehicle is: a street that passes under the track is not on it) */
                    if (best < 2.4 * 2.4 && m_abs(p.y - railY) < 2.5) { struck++; if (clk - lastStruck > 5) { lastStruck = clk; printf("%s   ** a road vehicle (%d) at (%.1f, %.1f), height %.1f (the rail's %.1f), doing %.1f m/s, is in No. %d on the yard's track **\n", hm(clk), i, p.x, p.z, p.y, railY, traffic_car_speed(*s.traffic, i), t.no); } }
                    else if (traffic_car_speed(*s.traffic, i) < 0.3 && fm_track_near(t.move - 1, fm_leg_of(t.move - 1, t.leg - 1), t.arc, len, false, p, 30.0)) waited++;
                }
            }
            for (int k = 0; k < NSL_MAX_TRAINS; k++) {
                const NslTrain& t = s.nsl.trains[k]; if (!t.live || !t.freight || t.freight > 16) continue;
                const int r = t.freight - 1; Seen& q = seen[r]; now[r] = true; const double len = nsl_length(s.nsl, k);
                if (!q.out) { q = Seen{}; q.out = true; q.t0 = clk; q.nearest = 1e9; q.no = t.no; q.dir = t.dir; q.lastS = t.s; runs++;
                    printf("%s No. %d %s, %s: out at %.2f mi with %d vehicles, %.0f m long\n", hm(clk), t.no, t.dir > 0 ? "north" : "south", freight_run_name(r), t.s / 1609.344, nsl_freight(s.nsl, k), len); }
                q.late = nsl_late(s.nsl, k); const double sp = t.move || t.yard != q.yard ? t.v : m_abs(t.s - q.lastS) / dt; if (sp > q.vmax) q.vmax = sp;
                if (sp < 0.01) { if (q.stood == 0) q.stoodAt = clk; q.stood += dt; } else { if (q.stood > 45) printf("%s   No. %d stood %.1f min at %.2f mi (from %s)\n", hm(clk), t.no, q.stood / 60, t.s / 1609.344, hm(q.stoodAt)); q.stood = 0; }
                q.lastS = t.s;
                if (t.aside != q.aside) { printf("%s   No. %d %s the passing track, its front at %.2f mi\n", hm(clk), t.no, t.aside ? "takes" : "is off", t.s / 1609.344); q.aside = t.aside; }
                if (t.clear != q.clear) { printf("%s   No. %d %s\n", hm(clk), t.no, t.clear ? "is in the clear" : "is no longer in the clear"); q.clear = t.clear; }
                if (t.yard != q.yard) { printf("%s   No. %d %s%s (abreast of %.2f mi)\n", hm(clk), t.no, t.yard == 1 ? "stands in its yard" : t.yard == 2 ? "begins its move out: " : t.yard == 3 ? "begins its move in: " : t.yard == 4 ? "stands in the yard, its run over" : "is on the main line", t.yard == 2 || t.yard == 3 ? FREIGHT_MOVES[t.move - 1].name : "", t.s / 1609.344); q.yard = t.yard; }
                if (t.move) {      /* on the yards' tracks: what it holds of each main track against every train on that track; and any other train on the yards' tracks */
                    for (int tr = 0; tr < 2; tr++) { double h0, h1; if (!fm_holds(t.leg - 1, t.arc, len, tr, 0, &h0, &h1)) continue;
                        for (int j = 0; j < NSL_MAX_TRAINS; j++) { const NslTrain& o = s.nsl.trains[j]; if (j == k || !o.live || o.move || o.clear || (o.dir > 0 ? 0 : 1) != tr) continue;
                            const double ol = nsl_length(s.nsl, j), b0 = m_min(o.s, o.s - o.dir * ol), b1 = m_max(o.s, o.s - o.dir * ol), gap = m_max(b0 - h1, h0 - b1);
                            if (gap < q.nearest) { q.nearest = gap; q.nearNo = o.no; q.nearT = clk; }
                            if (gap < 2500) { int x = 0; while (x < q.no_ && q.oNo[x] != o.no) x++; if (x == q.no_ && q.no_ < 12) { q.oNo[q.no_++] = o.no; q.oGap[x] = 1e9; } if (x < q.no_ && gap < q.oGap[x]) { q.oGap[x] = gap; q.oT[x] = clk; q.oAt[x] = t.s; } } } }
                    for (int j = 0; j < NSL_MAX_TRAINS; j++) { const NslTrain& o = s.nsl.trains[j]; if (j == k || !o.live || !o.move) continue;
                        const double ol = nsl_length(s.nsl, j); double best = 1e9;
                        for (double a = 0; a <= len; a += 3) { const V3 p = fm_point(t.leg - 1, t.arc - a); for (double b = 0; b <= ol; b += 3) { const V3 w = fm_point(o.leg - 1, o.arc - b); best = m_min(best, m_sqrt((p.x - w.x) * (p.x - w.x) + (p.z - w.z) * (p.z - w.z))); } }
                        if (best < 3.4 && clk - q.meet > 120) { q.meet = clk; close++; printf("%s   ** No. %d and No. %d within %.1f m of one another on the yard's tracks **\n", hm(clk), t.no, o.no, best); } }
                    continue;
                }
                const double a0 = m_min(t.s, t.s - t.dir * len), a1 = m_max(t.s, t.s - t.dir * len);
                for (int j = 0; j < NSL_MAX_TRAINS; j++) { const NslTrain& o = s.nsl.trains[j]; if (j == k || !o.live || o.move || o.dir != t.dir) continue;
                    const double ol = nsl_length(s.nsl, j), b0 = m_min(o.s, o.s - o.dir * ol), b1 = m_max(o.s, o.s - o.dir * ol), gap = m_max(b0 - a1, a0 - b1);
                    if (t.clear || o.clear) { if (gap < 0) { bool had = false; for (int x = 0; x < q.nby; x++) if (q.by[x] == o.no) had = true; if (!had && q.nby < 8) { q.by[q.nby++] = o.no; printf("%s   No. %d goes by No. %d, which is in the clear\n", hm(clk), t.clear ? o.no : t.no, t.clear ? t.no : o.no); } } continue; }
                    if (gap < q.nearest) { q.nearest = gap; q.nearNo = o.no; q.nearT = clk; }
                    if (gap < 2500) { int x = 0; while (x < q.no_ && q.oNo[x] != o.no) x++; if (x == q.no_ && q.no_ < 12) { q.oNo[q.no_++] = o.no; q.oGap[x] = 1e9; } if (x < q.no_ && gap < q.oGap[x]) { q.oGap[x] = gap; q.oT[x] = clk; q.oAt[x] = t.s; } } }
            }
            for (int r = 0; r < 16; r++) if (seen[r].out && !now[r]) { Seen& q = seen[r]; q.out = false;
                printf("%s No. %d taken off: out %.0f min, up to %.0f mph, %.0f s late; the nearest another train on its track: ", hm(clk), q.no, (clk - q.t0) / 60, q.vmax / 0.44704, q.late);
                for (int x = 0; x < q.no_; x++) printf("             within 2.5 km on its track: No. %d, nearest %.0f m at %s when the freight's front was at %.2f mi (%s)\n", q.oNo[x], q.oGap[x], hm(q.oT[x]), q.oAt[x] / 1609.344, (q.oAt[x] - 0) * 0 == 0 ? "" : "");
                if (q.nearest > 1e8) printf("none met\n"); else { printf("%.0f m (No. %d at %s)%s\n", q.nearest, q.nearNo, hm(q.nearT), q.nearest < 150 ? "   ** TOO NEAR **" : ""); if (q.nearest < 150) close++; } }
        }
        printf("freight runs seen: %d; too near another train: %d; the most North Shore trains out at once: %d of %d\n", runs, close, most, NSL_MAX_TRAINS);
        if (getenv("FREIGHT_CAM")) printf("road vehicles in a train on a yard track: %d steps; standing within 30 m of one: %d vehicle-steps\n", struck, waited);
        return 0;
    }
    if (getenv("TRAINS")) {      /* Both families of computer-run trains, run without drawing from one hour to another: TRAINS=from,to[,v] (hours by the clock;
                                    SPOTS_DOY the day: 157 a Tuesday, 155 a Sunday; LINE=1 the Evanston line; BLIND=1 as up to 0.2.63, neither family seeing
                                    the other). Without v the player has no train (the free camera, far up the line). With v (m/s) the player's train goes
                                    back and forth through the Loop all the while, Roosevelt Road to Belmont and back by Wells and Van Buren Streets, at v
                                    or the limit, braking for any train ahead on its own track. Printed: the nearest any CTA car came to any North Shore
                                    car (centre lines, sampled every 2 m; trains passing on the next track are 3.6 m apart and more), every time it was
                                    under 2.7 m (the first few in full), the holds on each side and the longest, any train standing over four minutes, and
                                    how late the North Shore's trains ran on the 'L'. TRAINS_LOG=x,z,r: every 5 s, the trains within r of a place. */
        double h0 = 7, h1 = 9, pv = 0; const int nf = sscanf(getenv("TRAINS"), "%lf,%lf,%lf", &h0, &h1, &pv); const bool drive = nf >= 3 && pv > 0;
        CTA_BLIND = getenv("BLIND") != nullptr;
        LIMITS_OLD = getenv("OLDLIMITS") != nullptr;      /* OLDLIMITS=1: the trains run as up to 0.2.64 (the speed audit's "before") */
        const int doy = spots_doy();
        sim_other_trains(true);
        if (drive) sim_configure(0, 3, 1950, doy, h0 * 3600, spots_dst(doy)); else sim_free_camera(route_length(*s.world.route) - 400, 1950, doy, h0 * 3600, spots_dst(doy));
        const RouteData& rd = line_through();      /* (each of the North Shore's trains runs on its own line, whichever is driven: NslTrain::way) */
        const double PARK = 7250, N0 = 7700, N1 = 17500, S0 = 17800, S1 = 7720;       /* where the player's train waits between passes (no train of either family runs there), and each pass's ends */
        int pass = 0, passes = 0; double pwait = 0, pvel = 0;                         /* 0 waiting to go north, 1 going north, 2 waiting to go south, 3 going south */
        if (drive) { s.train.s = PARK; s.train.dir = 1; s.train.v = 0; }
        auto nslAt = [&](int way, int dir, double q) { const RouteData& rd = line_route_of(way); Frame f; if (dir < 0 && route_alt_frame(rd, q, f)) return f.p; f = route_frame(rd, q); return dir > 0 ? f.p : f.p + f.r * route_southbound(rd, q); };
        double lx = 0, lz = 0, lr = 0; bool log = getenv("TRAINS_LOG") && sscanf(getenv("TRAINS_LOG"), "%lf,%lf,%lf", &lx, &lz, &lr) == 3;
        double la = 0, lb = 0, lt0 = 0, lt1 = 99; bool logs = false;       /* TRAINS_LOGS=s0,s1[,from,to]: every 5 s (between two hours), the North Shore trains with their fronts on that stretch of the line and the CTA trains within 350 m of one of them */
        if (getenv("TRAINS_LOGS") && sscanf(getenv("TRAINS_LOGS"), "%lf,%lf,%lf,%lf", &la, &lb, &lt0, &lt1) >= 2) logs = true;
        static double ctaStand[CTA_MAX_TRAINS], ctaForN[CTA_MAX_TRAINS], nslStand[2048], nslLate[2048], nslVr[2048]; static bool nslSeen[2048], nslWasOn[2048]; int nslShort = 0; static int nslCars[2048];
        double least = 1e9, leastT = 0; int leastC = -1, leastN = 0, fouls = 0, shown = 0; bool fouling = false, nearing = false;
        const double under = getenv("TRAINS_UNDER") ? atof(getenv("TRAINS_UNDER")) : 2.7;      /* TRAINS_UNDER=m: list the times they came nearer than this (2.7) */
        int ctaMost = 0; double ctaMostT = 0, ctaSum = 0, ctaFull = 0; long ctaSteps = 0;      /* how many CTA trains were out: the most at once and when, on average, and for how long every place was taken */
        int ctaHolds = 0, nslHolds = 0, mostN = 0, ctaLong = 0, nslLong = 0; double ctaWorst = 0, nslWorst = 0, ctaAny = 0, nslSlow = 0; int ctaWorstI = -1, nslWorstNo = 0, ctaAnyI = -1; double ctaWorstAt = 0, nslWorstAt = 0, ctaAnyAt = 0;
        static V3 np[NSL_MAX_TRAINS][64]; static int nn[NSL_MAX_TRAINS];
        double nslNear = 1e9, nslNearT = 0; int nslNearA = 0, nslNearB = 0, nslFouls = 0; bool nslFoul = false;
        const double run = (h1 - h0) * 3600, dt = 0.1;
        auto hhmm = [&](double tt) { static char b[4][16]; static int q = 0; q = (q + 1) & 3; const double c = h0 * 3600 + tt; snprintf(b[q], 16, "%d:%02d:%02d", (int)(c / 3600), (int)(c / 60) % 60, (int)c % 60); return b[q]; };
        /* TRAINS_SHOTS="name,hour,x,z,h,lookX,lookZ;...": pictures taken on the way, each at its hour by the clock (in order), from h metres over the ground at
           (x, z) looking at the ground at (lookX, lookZ); with no train of the player's only (the free camera is sent there and back, so the run goes on as it would have) */
        const char* shq = drive ? nullptr : getenv("TRAINS_SHOTS"); char shName[64] = ""; double shv[6] = {0}; bool shHave = false;
        auto shNext = [&]() { shHave = false; int used = 0; if (shq && *shq && sscanf(shq, "%63[^,],%lf,%lf,%lf,%lf,%lf,%lf%n", shName, shv, shv + 1, shv + 2, shv + 3, shv + 4, shv + 5, &used) >= 7) { shHave = true; shq += used; if (*shq == ';') shq++; } };
        shNext();
        /* The speed audit (after 0.2.64): every computer-run train's speed against the lowest restriction under the whole of it (the table as it stands
           now: src/limits.cpp and the line's own, whichever way the trains are run), each step. By kind of train: the train-hours on the move, the time
           over by more than 1 mph (what the player's train is warned at) and by more than 5, the worst, and the places (stretches of 200 m of the line, of
           150 m of a course) where any train was over. AUDIT=n: the n worst places of each kind listed (8). AUDIT_LOG=1: each new worst printed as it comes. */
        enum { A_NSL_L, A_NSL_NORTH, A_NS, A_CTA_OURS, A_CTA_OWN, A_BRANCH, A_N };
        const char* const AKIND[A_N] = {"North Shore trains on the 'L' (south of Howard Street)", "North Shore trains north of Howard Street", "CTA North-South trains (the middle pair)", "CTA trains on courses, on the line's own tracks", "CTA trains on courses, on tracks of their own", "North Shore trains on the branches (Shore Line, Mundelein)"};
        struct Place { double over, worst, lim; }; struct Aud { double moving, over, over5, worst, worstLim, worstAt; char what[96]; };
        static Aud aud[A_N]; static Place aLine[2][2][1024], aNs[2][256], aCourse[2][CTA_MAX_PATHS][400], aBranch[8][80];
        static double aLast[2048]; static bool aHave[2048]; static double aPathMove[CTA_MAX_PATHS][2], aPathOver[CTA_MAX_PATHS][2], aPathWorst[CTA_MAX_PATHS][2];
        auto audit = [&](int kind, double v, double lim, Place& pl, double at, const char* what) {
            Aud& a = aud[kind]; if (v > 0.5) a.moving += dt;
            const double e = v - lim; if (lim >= LIM_NONE || e <= 0) return;
            if (e > MPH) { a.over += dt; pl.over += dt; if (e > pl.worst) { pl.worst = e; pl.lim = lim; } }
            if (e > 5 * MPH) a.over5 += dt;
            if (e > a.worst) { a.worst = e; a.worstLim = lim; a.worstAt = at; snprintf(a.what, sizeof a.what, "%s", what); if (getenv("AUDIT_LOG") && e > MPH) printf("  %s  over by %.1f mph (limit %.0f): %s at %.0f\n", hhmm(0), e / MPH, lim / MPH, what, at); }
        };
        /* TRAFFIC_AT="hour:level,hour:level": the 'L' traffic level changed on the way, at those hours by the clock (in order), as the Settings slider does in a run */
        double atH[8]; int atL[8], nAt = 0, atDone = 0; const bool refill = getenv("TRAFFIC_REFILL") != nullptr;      /* TRAFFIC_REFILL=1: and the trains set out afresh at each change, as on Settings' closing */
        if (getenv("TRAFFIC_AT")) { const char* q = getenv("TRAFFIC_AT"); while (nAt < 8 && sscanf(q, "%lf:%d", &atH[nAt], &atL[nAt]) == 2) { nAt++; q = strchr(q, ','); if (!q) break; q++; } }
        for (double tt = 0; tt < run; tt += dt) {
            while (atDone < nAt && h0 + tt / 3600 >= atH[atDone]) { sim_traffic(atL[atDone]); if (refill) sim_traffic_refill(); printf("  %s  'L' traffic set to level %d%s\n", hhmm(tt), atL[atDone], refill ? ", the trains set out afresh" : ""); atDone++; }
            sim_step(dt);
            {   /* the audit */
                char what[96];
                for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; const int id = s.nsl.trains[k].tt & 2047;
                    if (!nsl_train(s.nsl, k, f, d, v, l, s.nsl.trains[k].way)) continue;
                    const NslTrain& t = s.nsl.trains[k];
                    static int aTick[2048]; const int tick = (int)(tt / dt + 0.5);
                    const double sp = aHave[id] && aTick[id] == tick - 1 ? m_abs(f - aLast[id]) / dt : -1; aLast[id] = f; aHave[id] = true; aTick[id] = tick;
                    if (sp < 0 || sp > 60) continue;                           /* (just out, or its length changed with the rush hour) */
                    const double lim = nsl_train_limit(s.nsl, k); const int kind = f < ROUTE_HOWARD ? A_NSL_L : A_NSL_NORTH;      /* (on a run kept to time through the Loop: the figures as raised for that run) */
                    snprintf(what, sizeof what, "No. %d %s", t.no, d > 0 ? "northbound" : "southbound");
                    int b = (int)(f / 200); if (b > 1023) b = 1023; if (b < 0) b = 0;
                    audit(kind, sp, lim, aLine[kind == A_NSL_L ? 0 : 1][d > 0][b], f, what); }
                for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i]; if (!t.live) continue;
                    const double lim = cta_train_limit(s.cta, rd, i);
                    if (!t.line) { int b = (int)(t.s / 200); if (b > 255) b = 255; snprintf(what, sizeof what, "North-South %s", t.dir > 0 ? "northbound" : "southbound"); audit(A_NS, t.v, lim, aNs[t.dir > 0][b], t.s, what); continue; }
                    const CtaPath& P = CTA_PATHS[t.line - 1]; int k0 = (int)(t.s / P.step); if (k0 > P.n - 1) k0 = P.n - 1;
                    const int own = cta_col(P.pt[k0]) >= 0 ? 1 : 0; int b = (int)(t.s / 150); if (b > 399) b = 399;
                    snprintf(what, sizeof what, "%s, m along its course", P.name);
                    const double before = aud[own ? A_CTA_OURS : A_CTA_OWN].over;
                    audit(own ? A_CTA_OURS : A_CTA_OWN, t.v, lim, aCourse[own][t.line - 1][b], t.s, what);
                    if (t.v > 0.5) aPathMove[t.line - 1][own] += dt;
                    if (aud[own ? A_CTA_OURS : A_CTA_OWN].over > before) aPathOver[t.line - 1][own] += dt;
                    if (lim < LIM_NONE && t.v - lim > aPathWorst[t.line - 1][own]) aPathWorst[t.line - 1][own] = t.v - lim; }
                for (int k = 0; k < BRANCH_MAX_TRAINS; k++) { const BranchTrain& t = s.branches.trains[k]; if (!t.live) continue;
                    const int co = BRANCH_RUNS[t.run].course; int b = (int)(t.s / 150); if (b > 79) b = 79; if (b < 0) b = 0;
                    snprintf(what, sizeof what, "No. %d on %s, m along its course", BRANCH_RUNS[t.run].no, BRANCH_COURSES[co].name);
                    audit(A_BRANCH, t.v, branch_train_limit(s.branches, k), aBranch[co][b], t.s, what); }
            }
            if (shHave && h0 + tt / 3600 >= shv[0]) {
                const V3 keepEye = s.freeEye, keepFwd = s.freeFwd; const double keepPitch = s.freePitch, keepS = s.freeS;
                const double gx = shv[1], gz = shv[2], dx = shv[4] - gx, dz = shv[5] - gz, dh = m_sqrt(dx * dx + dz * dz);
                s.freeEye = V3{gx, world_ground(rd, gx, gz) + shv[3], gz}; s.freeFwd = V3{dx / dh, 0, dz / dh};
                s.freePitch = -atan2(s.freeEye.y - world_ground(rd, shv[4], shv[5]) - 6.5, dh);          /* (at the rails' height over the street) */
                double ss, ll; route_locate(rd, gx, gz, ss, ll); s.freeS = m_clamp(ss, 0, route_length(rd));
                for (int q = 0; q < 3; q++) world_update(s.world, s.freeS, 0);
                sim_draw(W, H);
                char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, shName);
                if (png_write(path, soft_pixels(), W, H)) printf("  %s  picture %s\n", hhmm(tt), path);
                s.freeEye = keepEye; s.freeFwd = keepFwd; s.freePitch = keepPitch; s.freeS = keepS;
                for (int q = 0; q < 3; q++) world_update(s.world, s.freeS, 0);
                shNext();
            }
            if (drive) {                    /* the player's train */
                Train& p = s.train; const double plen = TRAIN_LENGTH;
                auto clearAt = [&](int dir, double front) {           /* no train of either family on that track from 250 m behind where the rear would be to 250 m ahead of the front */
                    if (cta_ahead(s.cta, LINE_MAIN, dir, front - dir * (plen + 250), 0, 0, plen + 500) < plen + 500) return false;
                    for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(s.nsl, k, f, d, v, l) && d == dir && (f - (front - dir * (plen + 250))) * dir > 0 && (f - d * l - (front + dir * 250)) * dir < 0) return false; }
                    return true; };
                if (pass == 0 || pass == 2) {
                    p.s = PARK; p.dir = 1; p.v = 0; pwait += dt;
                    if (pwait > 60 && clearAt(pass ? -1 : 1, pass ? S0 : N0)) { p.dir = pass ? -1 : 1; p.s = pass ? S0 : N0; pvel = 0; pass++; s.world.dir = p.dir; }
                } else {
                    double room = cta_ahead(s.cta, LINE_MAIN, p.dir, p.s, plen, pvel, 600);
                    for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(s.nsl, k, f, d, v, l) && d == p.dir && (f - p.s) * d > 0) room = m_min(room, (f - d * l - p.s) * d - 30); }
                    double lim = sim_limit_at(p.s, p.dir), want = m_min(lim > 0 ? m_min(pv, lim) : pv, m_sqrt(m_max(2 * 0.8 * room, 0.0)));
                    pvel = pvel < want ? m_min(want, pvel + 0.5 * dt) : m_max(want, pvel - 1.2 * dt);
                    p.s += p.dir * pvel * dt; p.v = pvel;
                    if (pass == 1 ? p.s > N1 : p.s < S1) { pass = (pass + 1) & 3; pwait = 0; passes++; p.s = PARK; p.dir = 1; p.v = 0; s.world.dir = 1; }
                }
                p.lever = 0;
            }
            /* the North Shore's trains on the 'L': their centre lines, a point every 2 m */
            int out = 0;
            for (int k = 0; k < NSL_MAX_TRAINS; k++) { nn[k] = 0; double f, v, l; int d; if (!nsl_train(s.nsl, k, f, d, v, l, s.nsl.trains[k].way)) continue;
                const NslTrain& t = s.nsl.trains[k]; const int id = t.tt & 2047;
                if (m_min(f, f - d * l) > cta_reach(s.cta, t.way) || t.aside) { nslStand[id] = 0; nslWasOn[id] = false; continue; }
                out++;
                for (double b = 0; b <= l && nn[k] < 64; b += 2.0) np[k][nn[k]++] = nslAt(t.way, d, f - d * b);
                const double late = nsl_late(s.nsl, k);
                if (getenv("TRAINS_LATE") && (int)(late / 30) > (int)(nslLate[id] / 30)) printf("  %s  North Shore No. %d (%s) is %.0f s late at s %.0f\n", hhmm(tt), t.no, d > 0 ? "north" : "south", late, f);
                if (late > nslLate[id]) nslLate[id] = late; nslSeen[id] = true; nslCars[id] = t.cars;
                if (t.wait) nslSlow += dt;
                /* brought up short for a CTA train: its speed taken off at more than 2.5 m/s2 (its ordinary braking for one is 0.9) */
                if (t.wait && nslWasOn[id] && (nslVr[id] - t.vr) / dt > 2.5 && nslVr[id] - t.vr > 0.35) { if (nslShort < 8) printf("  %s  North Shore No. %d (%s) brought up short at s %.0f: from %.1f to %.1f m/s in a step\n", hhmm(tt), t.no, d > 0 ? "north" : "south", f, nslVr[id], t.vr); nslShort++; }
                nslVr[id] = t.vr; nslWasOn[id] = true;
                if (t.wait && t.vr < 0.05) { if (nslStand[id] == 0) nslHolds++; nslStand[id] += dt; if (nslStand[id] > nslWorst) { nslWorst = nslStand[id]; nslWorstNo = t.no; nslWorstAt = f; }
                    if (m_abs(nslStand[id] - 240) < dt / 2) { nslLong++; printf("  %s  North Shore No. %d (%s) has stood four minutes for a CTA train at s %.0f\n", hhmm(tt), t.no, d > 0 ? "north" : "south", f); } }
                else nslStand[id] = 0; }
            if (out > mostN) mostN = out;
            {   /* ... and how near any two of them came to one another (their lines part at Howard Street, and the one's northbound track crosses the other's southbound there) */
                bool foul = false;
                for (int k = 0; k < NSL_MAX_TRAINS; k++) for (int j = k + 1; j < NSL_MAX_TRAINS; j++) { if (!nn[k] || !nn[j] || length(np[k][0] - np[j][0]) > 260) continue;
                    double best = 1e9; for (int a = 0; a < nn[k]; a++) for (int b = 0; b < nn[j]; b++) { const double dx = np[k][a].x - np[j][b].x, dz = np[k][a].z - np[j][b].z; best = m_min(best, dx * dx + dz * dz); } best = m_sqrt(best);
                    if (best < nslNear) { nslNear = best; nslNearT = tt; nslNearA = s.nsl.trains[k].no; nslNearB = s.nsl.trains[j].no; }
                    if (best < 2.7) { foul = true; if (!nslFoul && nslFouls < 20) { const NslTrain &a = s.nsl.trains[k], &b = s.nsl.trains[j]; printf("  %s  %.1f m apart: North Shore No. %d (%s, front at s %.0f, %.1f m/s) and No. %d (%s, front at s %.0f, %.1f m/s)\n", hhmm(tt), best, a.no, a.dir > 0 ? "north" : "south", a.s, a.vr, b.no, b.dir > 0 ? "north" : "south", b.s, b.vr); } } }
                if (foul && !nslFoul) nslFouls++; nslFoul = foul;
            }
            { int liveNow = 0; for (int i = 0; i < CTA_MAX_TRAINS; i++) if (s.cta.trains[i].live) liveNow++; if (liveNow > ctaMost) { ctaMost = liveNow; ctaMostT = tt; } ctaSum += liveNow; ctaSteps++; if (liveNow >= CTA_MAX_TRAINS) ctaFull += dt; }
            bool foulNow = false, nearNow = false;
            for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i];
                if (!t.live) { ctaStand[i] = ctaForN[i] = 0; continue; }
                const bool still = t.v < 0.05 && t.dwell <= 0;
                if (still) { ctaStand[i] += dt; if (ctaStand[i] > ctaAny) { ctaAny = ctaStand[i]; ctaAnyI = i; ctaAnyAt = t.s; }
                    if (m_abs(ctaStand[i] - 240) < dt / 2) { ctaLong++; printf("  %s  CTA train %d (%s) has stood four minutes at %.0f m of its course (for: %s%s%s)\n", hhmm(tt), i, t.line ? CTA_PATHS[t.line - 1].name : "North-South", t.s, t.why & CTA_FOR_CTA ? "a CTA train " : "", t.why & CTA_FOR_PLAYER ? "the player's train " : "", t.why & CTA_FOR_NSL ? "a North Shore train" : ""); } }
                else ctaStand[i] = 0;
                if (still && (t.why & CTA_FOR_NSL)) { if (ctaForN[i] == 0) ctaHolds++; ctaForN[i] += dt; if (ctaForN[i] > ctaWorst) { ctaWorst = ctaForN[i]; ctaWorstI = i; ctaWorstAt = t.s; } } else ctaForN[i] = 0;
                if (!out) continue;
                V3 hd = cta_train_point(s.cta, rd, i); const double tl = t.cars * (CTA_CAR_L + CTA_CAR_GAP);
                for (int k = 0; k < NSL_MAX_TRAINS; k++) { if (!nn[k]) continue;
                    const V3 a = np[k][0], b = np[k][nn[k] - 1]; const double reachD = tl + 8;
                    if (m_min(length(hd - a), length(hd - b)) > reachD + 2 * nn[k] + 8) continue;
                    double best = 1e9;
                    for (int cr = 0; cr < t.cars; cr++) { int ty; Placement pl = cta_car_placement(s.cta, rd, i, cr, &ty);
                        for (double u = -CTA_CAR_L / 2; u <= CTA_CAR_L / 2 + 0.01; u += CTA_CAR_L / 8) { const V3 q = pl.o + pl.z * u;
                            for (int e = 0; e < nn[k]; e++) { const double dx = q.x - np[k][e].x, dz = q.z - np[k][e].z, dd = dx * dx + dz * dz; if (dd < best) best = dd; } } }
                    best = m_sqrt(best);
                    if (best < least) { least = best; leastT = tt; leastC = i; leastN = s.nsl.trains[k].no; }
                    if (best < 2.7) foulNow = true;
                    if (best < under) { nearNow = true;
                        if (!nearing && shown < 40) { shown++; const NslTrain& n = s.nsl.trains[k];
                            printf("  %s  %.1f m apart: North Shore No. %d (%s, front at s %.0f, %.1f m/s%s) and CTA train %d (%s, at %.0f m of its course, %.1f m/s, standing for %d, dwell %.0f)\n", hhmm(tt), best, n.no, n.dir > 0 ? "north" : "south", n.s, n.vr, n.wait ? ", held" : "", i, t.line ? CTA_PATHS[t.line - 1].name : "North-South", t.s, t.v, t.why, t.dwell); } } } }
            if (foulNow && !fouling) fouls++;
            fouling = foulNow; nearing = nearNow;
            if ((log || logs) && (int)(tt * 10 + 0.5) % 50 == 0 && h0 + tt / 3600 >= lt0 && h0 + tt / 3600 <= lt1) {
                printf("%s", hhmm(tt)); static V3 sel[NSL_MAX_TRAINS]; int nsel = 0;
                for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; const int way = s.nsl.trains[k].way; if (!nsl_train(s.nsl, k, f, d, v, l, way)) continue; const V3 q = nslAt(way, d, f);
                    if (logs ? f < la || f > lb : (q.x - lx) * (q.x - lx) + (q.z - lz) * (q.z - lz) > lr * lr) continue;
                    sel[nsel++] = q;
                    printf("  [No. %d %s s %.0f %.1f m/s%s late %.0f]", s.nsl.trains[k].no, d > 0 ? "N" : "S", f, s.nsl.trains[k].vr, s.nsl.trains[k].wait ? " HELD" : "", nsl_late(s.nsl, k)); }
                for (int i = 0; i < CTA_MAX_TRAINS; i++) { const CtaTrain& t = s.cta.trains[i]; if (!t.live) continue; const V3 q = cta_train_point(s.cta, rd, i);
                    if (logs) { bool nr = false; for (int e = 0; e < nsel; e++) if ((q.x - sel[e].x) * (q.x - sel[e].x) + (q.z - sel[e].z) * (q.z - sel[e].z) < 350.0 * 350.0) nr = true; if (!nr) continue; }
                    else if ((q.x - lx) * (q.x - lx) + (q.z - lz) * (q.z - lz) > lr * lr) continue;
                    if (!t.line) { printf("  (%d North-South %s s %.0f, %.1f m/s%s)", i, t.dir > 0 ? "N" : "S", t.s, t.v, t.dwell > 0 ? " dwell" : ""); continue; }
                    const CtaPath& P = CTA_PATHS[t.line - 1]; int k = (int)(t.s / P.step); if (k > P.n - 1) k = P.n - 1;
                    printf("  (%d %.9s%s at %.0f, track %d s %.0f, %.1f m/s%s%s%s%s)", i, P.name, P.when == 3 ? " INNER" : "", t.s, cta_col(P.pt[k]), P.pt[k].s, t.v, t.dwell > 0 ? " dwell" : "", t.why & CTA_FOR_NSL ? " forNS" : "", t.why & CTA_FOR_CTA ? " forCTA" : "", t.why & CTA_FOR_PLAYER ? " forP" : ""); }
                if (drive) printf("  player %s at %.0f %.1f m/s", pass == 1 ? "N" : pass == 3 ? "S" : "parked", s.train.s, s.train.v);
                printf("\n"); }
        }
        int n[1 + CTA_MAX_PATHS] = {0}, live = 0; for (int i = 0; i < CTA_MAX_TRAINS; i++) if (s.cta.trains[i].live) { n[s.cta.trains[i].line]++; live++; }
        int seen = 0, late30 = 0, late60 = 0, late120 = 0; double sum = 0, worstLate = 0; int worstNo = 0;
        for (int i = 0; i < 2048; i++) if (nslSeen[i]) { seen++; sum += nslLate[i]; if (nslLate[i] > 30) late30++; if (nslLate[i] > 60) late60++; if (nslLate[i] > 120) late120++; if (nslLate[i] > worstLate) { worstLate = nslLate[i]; worstNo = i < TT_NTRAINS ? TT_TRAINS[i].no : 0; } }
        printf("%s line, day %d, %g to %g h%s%s: ", sim_line_in_use() ? "Evanston" : "main", doy, h0, h1, CTA_BLIND ? ", BLIND (as up to 0.2.63)" : "", drive ? ", the player's train driving through the Loop" : ", no train of the player's");
        if (drive) printf("%d passes; ", passes);
        printf("\n  nearest a CTA car and a North Shore car: %.2f m (%s, No. %d and CTA train %d); times under 2.7 m: %d\n", least, hhmm(leastT), leastN, leastC, fouls);
        printf("  nearest two North Shore trains: %.2f m (%s, No. %d and No. %d); times under 2.7 m: %d\n", nslNear, hhmm(nslNearT), nslNearA, nslNearB, nslFouls);
        printf("  CTA trains stood for a North Shore train %d times, longest %.0f s (train %d at %.0f m of its course); longest a CTA train stood off a station for any cause %.0f s (train %d at %.0f m); stood over four minutes: %d\n", ctaHolds, ctaWorst, ctaWorstI, ctaWorstAt, ctaAny, ctaAnyI, ctaAnyAt, ctaLong);
        printf("  North Shore trains stood for a CTA train %d times, longest %.0f s (No. %d at s %.0f); slowed or standing for one %.0f train-seconds in all; stood over four minutes: %d; brought up short (over 2.5 m/s2): %d\n", nslHolds, nslWorst, nslWorstNo, nslWorstAt, nslSlow, nslLong, nslShort);
        printf("  North Shore trains on the 'L' in that time: %d (most at once %d); late leaving it by %.0f s on average, %.0f s at most (No. %d); over 30 s: %d, over 60 s: %d, over 120 s: %d\n", seen, mostN, seen ? sum / seen : 0, worstLate, worstNo, late30, late60, late120);
        printf("  'L' traffic level %d: CTA trains out, most at once %d of %d places (%s), on average %.1f; every place taken for %.0f s\n", cta_traffic_level(), ctaMost, CTA_MAX_TRAINS, hhmm(ctaMostT), ctaSteps ? ctaSum / ctaSteps : 0.0, ctaFull);
        printf("  CTA trains out at the end: %d (North-South %d", live, n[0]); for (int p2 = 0; p2 < CTA_NPATHS; p2++) if (n[1 + p2]) printf(", %s %d", CTA_PATHS[p2].name, n[1 + p2]); printf(")\n");
        {   /* the runs kept to time through the Loop (src/limits.h, TimeKept), for the trains that were on the 'L' in that time */
            double big = 1, bigTop = 0, lateN = 0, lateS = 0; int bigNo = 0, used = 0, runs = 0;
            for (int i = 0; i < TT_NTRAINS && i < 2048; i++) if (nslSeen[i]) { const TtTrain& T = TT_TRAINS[i]; const TtStop* st = TT_STOPS + T.first;
                for (int j = 0; j + 1 < T.n; j++) { if (limit_time_kept(st[j].s, st[j + 1].s) <= 0) continue;
                    double top = 0; const double lift = nsl_run_lift(i, j, nslCars[i], &top), late = nsl_slip(i, j + 1, nslCars[i]); runs++;
                    if (lift > 1.0005) { used++; if (lift > big) { big = lift; bigNo = T.no; } if (top > bigTop) bigTop = top; }
                    if (T.dir > 0) lateN = m_max(lateN, late); else lateS = m_max(lateS, late); } }
            printf("  the Loop's runs kept to time: of %d runs from stop to stop by these trains %d were driven above the posted figures, by a factor of %.2f at most (No. %d), to %.0f mph at most; for the restrictions alone the latest any left a stop of those runs: northbound %.0f s, southbound %.0f s\n", runs, used, big, bigNo, bigTop / MPH, lateN, lateS);
        }
        {   /* the speed audit's table */
            const int list = getenv("AUDIT") ? atoi(getenv("AUDIT")) : 8;
            printf("  SPEED AUDIT%s: over = more than 1 mph above the lowest restriction under the whole train\n", LIMITS_OLD ? " (the trains run as up to 0.2.64)" : "");
            for (int kind = 0; kind < A_N; kind++) {
                const Aud& a = aud[kind]; int places = 0;
                struct Row { double over, worst, lim, at; const char* nm; int dirn; } rows[4096]; int nr = 0;
                auto take = [&](const Place& pl, double at, const char* nm, int dirn) { if (pl.over < 0.05) return; places++; if (nr < 4096) rows[nr++] = Row{pl.over, pl.worst, pl.lim, at, nm, dirn}; };
                if (kind == A_NSL_L || kind == A_NSL_NORTH) for (int d = 0; d < 2; d++) for (int b = 0; b < 1024; b++) take(aLine[kind == A_NSL_L ? 0 : 1][d][b], b * 200.0, d ? "northbound, line s" : "southbound, line s", d);
                if (kind == A_NS) for (int d = 0; d < 2; d++) for (int b = 0; b < 256; b++) take(aNs[d][b], b * 200.0, d ? "northbound, line s" : "southbound, line s", d);
                if (kind == A_CTA_OURS || kind == A_CTA_OWN) for (int p2 = 0; p2 < CTA_NPATHS && p2 < CTA_MAX_PATHS; p2++) for (int b = 0; b < 400; b++) take(aCourse[kind == A_CTA_OURS][p2][b], b * 150.0, CTA_PATHS[p2].name, 0);
                if (kind == A_BRANCH) for (int c2 = 0; c2 < BRANCH_NCOURSES && c2 < 8; c2++) for (int b = 0; b < 80; b++) take(aBranch[c2][b], b * 150.0, BRANCH_COURSES[c2].name, 0);
                printf("  %-58s %6.2f train-hours moving; over %7.0f s (%5.2f%%), over by 5 mph and more %6.0f s; worst %+5.1f mph", AKIND[kind], a.moving / 3600, a.over, a.moving > 0 ? 100 * a.over / a.moving : 0, a.over5, a.worst / MPH);
                if (a.worst > 0) printf(" (limit %.0f: %s at %.0f)", a.worstLim / MPH, a.what, a.worstAt);
                printf("; places over: %d\n", places);
                for (int q = 0; q < list && q < nr; q++) { int best = q; for (int z = q + 1; z < nr; z++) if (rows[z].over > rows[best].over) best = z; Row r = rows[best]; rows[best] = rows[q]; rows[q] = r;
                    printf("      %-40s %6.0f to %6.0f: limit %2.0f mph, over by up to %4.1f mph, %5.0f train-seconds\n", r.nm, r.at, r.at + (kind == A_NSL_L || kind == A_NSL_NORTH || kind == A_NS ? 200 : 150), r.lim / MPH, r.worst / MPH, r.over); }
            }
            printf("  by course (on the line's own tracks | on tracks of its own): train-hours moving, seconds over, worst\n");
            for (int p2 = 0; p2 < CTA_NPATHS && p2 < CTA_MAX_PATHS; p2++) if (aPathMove[p2][0] + aPathMove[p2][1] > 0)
                printf("      %-36s ours %5.2f h, %6.0f s over, worst %+5.1f mph | own %5.2f h, %6.0f s over, worst %+5.1f mph\n", CTA_PATHS[p2].name, aPathMove[p2][1] / 3600, aPathOver[p2][1], aPathWorst[p2][1] / MPH, aPathMove[p2][0] / 3600, aPathOver[p2][0], aPathWorst[p2][0] / MPH);
        }
        for (int i = 0; i < CTA_MAX_TRAINS; i++) if (s.cta.trains[i].live && ctaStand[i] > 120) printf("  still standing at the end: CTA train %d (%s) for %.0f s at %.0f m of its course\n", i, s.cta.trains[i].line ? CTA_PATHS[s.cta.trains[i].line - 1].name : "North-South", ctaStand[i], s.cta.trains[i].s);
        for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(s.nsl, k, f, d, v, l, s.nsl.trains[k].way) && nslStand[s.nsl.trains[k].tt & 2047] > 120) printf("  still standing at the end: North Shore No. %d for %.0f s at s %.0f\n", s.nsl.trains[k].no, nslStand[s.nsl.trains[k].tt & 2047], f); }
        return 0;
    }
    if (getenv("LIMITTABLE")) {   /* The speed restrictions (after 0.2.64): the table's rows; then along each CTA course and each of the North Shore's branch
                                     courses the stretches of one figure (metres along the course, mph; "-": none), with the track it is on and the place
                                     where each lower figure begins; then the line's own two tracks for a computer-run North Shore train, each change.
                                     LIMITTABLE=2: only the rows. LINE=1: on the Evanston line. */
        sim_other_trains(true); sim_configure(0, 3, 1950, 157, 9 * 3600, 1);
        const RouteData& rd = *s.world.route; const RouteData& m0 = route_howard_dempster; const double RN = 6387724.496, RM = 6364052.237;
        auto lat = [&](double z) { return m0.lat0 - z / RM * 180 / PI; }; auto lon = [&](double x) { return m0.lon0 + x / (RN * cos(m0.lat0 * PI / 180)) * 180 / PI; };
        for (int i = 0; i < NRESTRICTIONS; i++) { const Restriction& r = RESTRICTIONS[i]; printf("%-22s %2.0f mph  %s%s  [%s]\n", r.line, r.mph, r.place + 2, r.own ? " (on the line's own tracks too)" : "", r.source); }
        if (atoi(getenv("LIMITTABLE")) == 2) return 0;
        for (int p2 = 0; p2 < CTA_NPATHS; p2++) { const CtaPath& P = CTA_PATHS[p2]; printf("== %s (%.0f m)\n", P.name, (P.n - 1) * (double)P.step);
            int a0 = 0;
            for (int k = 1; k <= P.n; k++) { const double la = cta_course_limit(rd, p2, a0 * (double)P.step);
                if (k < P.n && m_abs(cta_course_limit(rd, p2, k * (double)P.step) - la) < 0.01 && (cta_col(P.pt[k]) >= 0) == (cta_col(P.pt[a0]) >= 0)) continue;
                if (la < 44.9 * MPH || (k - a0) * P.step > 600) { printf("   %6.0f to %6.0f m: ", a0 * (double)P.step, (k - 1) * (double)P.step); if (la >= LIM_NONE) printf(" - "); else printf("%2.0f mph", la / MPH);
                    printf("  %s  from (%.5f, %.5f)", cta_col(P.pt[a0]) >= 0 ? "line's own track" : "its own track    ", lat(P.pt[a0].z), lon(P.pt[a0].x)); if (cta_col(P.pt[a0]) >= 0) printf(" line s %.0f", P.pt[a0].s); printf("\n"); }
                a0 = k; } }
        if (sim_line_in_use() == 0) for (int c2 = 0; c2 < BRANCH_NCOURSES; c2++) { const BranchCourse& C = BRANCH_COURSES[c2]; printf("== %s (%.0f m)", C.name, (C.n - 1) * (double)C.step);
            for (int q = 0; q < C.nstops; q++) printf("%s %s %.0f m (%+.0f s)", q ? "," : "; stops, with the seconds a two-car train is late there:", C.stops[q].name[0] ? C.stops[q].name : "(the edge)", C.stops[q].at, branch_course_late(c2, 2, q)); printf("\n");
            int a0 = 0;
            for (int k = 1; k <= C.n; k++) { const double la = branch_course_limit(c2, a0 * (double)C.step);
                if (k < C.n && m_abs(branch_course_limit(c2, k * (double)C.step) - la) < 0.01) continue;
                printf("   %6.0f to %6.0f m: ", a0 * (double)C.step, (k - 1) * (double)C.step); if (la >= LIM_NONE) printf(" - "); else printf("%2.0f mph", la / MPH); printf("  from (%.5f, %.5f)\n", lat(C.pt[a0].z), lon(C.pt[a0].x));
                a0 = k; } }
        for (int dir = 1; dir >= -1; dir -= 2) { double last = -1; const double L = route_length(rd); printf("the line's own track for a North Shore train, %s (miles: mph; * where it is under what the player's train is shown):", dir > 0 ? "northbound" : "southbound");
            for (double x = 40; x < L - 40; x += 5) { const double l = limit_line(rd, x, dir, LIM_NSL), pl = m_min(sim_line_limit(x, dir, LIM_NSL), m_min(sim_line_limit(x + 2.5, dir, LIM_NSL), sim_line_limit(x + 5, dir, LIM_NSL))); if (l != last) { if (l >= LIM_NONE) printf(" %.2f:none", x / 1609.344); else printf(" %.2f:%.0f%s", x / 1609.344, l / MPH, l < pl - 0.01 ? "*" : ""); last = l; } }
            printf("\n"); }
        return 0;
    }
    if (getenv("TTTRACE")) {      /* TTTRACE=number[,cars]: one train of the timetable from its first stop to its last, second by second: the clock, where its
                                     front is, its speed and the lowest restriction under the whole train (mph; 0: none), as it runs now and as it was placed up
                                     to 0.2.64. LINE=1: the Evanston line. */
        int no = 801, cars = 3; sscanf(getenv("TTTRACE"), "%d,%d", &no, &cars);
        sim_other_trains(true); sim_configure(0, 3, 1950, 157, 9 * 3600, 1);
        const RouteData& rd = *s.world.route;
        for (int i = 0; i < TT_NTRAINS; i++) { const TtTrain& T = TT_TRAINS[i]; if (T.no != no) continue; const TtStop* st = TT_STOPS + T.first;
            const double len = T.kind == 3 ? TRAIN_LENGTH : cars * (NSL_CAR_L + NSL_CAR_GAP), end = st[T.n - 1].t + nsl_slip(i, T.n - 1, cars);
            printf("# No. %d, %s, %d stops:", T.no, T.dir > 0 ? "northbound" : "southbound", T.n); for (int j = 0; j < T.n; j++) printf(" %.0f@%d(+%.0f)", st[j].s, st[j].t, nsl_slip(i, j, cars)); printf("\n# t front_now mph_now limit_now front_old mph_old limit_old\n");
            for (double t = st[0].t; t <= end + 1; t += 1) { double v0 = 0, v1 = 0; const double f0 = nsl_timetable_front(i, t, cars, false, &v0), f1 = nsl_timetable_front(i, t, cars, true, &v1);
                const double l0 = limit_line_over(rd, f0 - T.dir * len, f0, T.dir, LIM_NSL), l1 = limit_line_over(rd, f1 - T.dir * len, f1, T.dir, LIM_NSL);
                printf("%.0f %.1f %.2f %.0f %.1f %.2f %.0f\n", t, f0, v0 / MPH, l0 >= LIM_NONE ? 0 : l0 / MPH, f1, v1 / MPH, l1 >= LIM_NONE ? 0 : l1 / MPH); }
            break; }
        return 0;
    }
    if (getenv("TTFIT")) {        /* The timetable against the speed restrictions (after 0.2.64): for every train of the timetable, run alone, how late the
                                     restrictions make it at each stop (a limited of three cars, as outside the rush hours; TTFIT=5: of five). Listed: each
                                     run between two stops that cannot be made in its time, with how many trains lose time on it and how much; then each
                                     train that is over 15 s late anywhere, with where it is latest and how late it ends. LINE=1: the Evanston line. */
        LIMITS_FREE = getenv("TTFIT_FREE") != nullptr;       /* TTFIT_FREE=1: with no restriction anywhere: what the timetable asks that the cars themselves cannot do */
        sim_other_trains(true); sim_configure(0, 3, 1950, 157, 9 * 3600, 1);
        const int rushCars = atoi(getenv("TTFIT")) >= 5 ? 5 : 3;
        /* (first, how late each stop is left with every train held to the posted figures, the Loop's runs too: the "before" of the runs kept to time) */
        static float posted[16384];
        LIMITS_POSTED = true; nsl_refit();
        for (int i = 0; i < TT_NTRAINS; i++) { const TtTrain& T = TT_TRAINS[i]; const int cars = T.kind == 0 ? rushCars : T.kind == 1 ? 3 : 2; for (int j = 0; j < T.n && T.first + j < 16384; j++) posted[T.first + j] = (float)nsl_slip(i, j, cars); }
        LIMITS_POSTED = getenv("TTFIT_POSTED") != nullptr; nsl_refit();      /* TTFIT_POSTED=1: the whole listing at the posted figures */
        struct Seg { float a, b; int dir, n; double lost, most, allowed; int mostNo; } segs[4096]; int ns = 0;
        int lateTrains = 0, late60 = 0; double worstEnd = 0, worstAny = 0; int worstEndNo = 0, worstAnyNo = 0;
        auto stopName = [&](double q) { static char nm[4][64]; static int w = 0; w = (w + 1) & 3; const SceneData& sc = *s.world.scene; double best = 400; nm[w][0] = 0; for (int e = 0; e < sc.nstations; e++) if (m_abs(sc.stations[e].s - q) < best) { best = m_abs(sc.stations[e].s - q); snprintf(nm[w], 64, "%s", sc.stations[e].name); } if (!nm[w][0]) snprintf(nm[w], 64, "s %.0f", q); return nm[w]; };
        for (int i = 0; i < TT_NTRAINS; i++) { const TtTrain& T = TT_TRAINS[i]; const TtStop* st = TT_STOPS + T.first; const int cars = T.kind == 0 ? rushCars : T.kind == 1 ? 3 : 2;
            double most = 0; int mostJ = 0;
            for (int j = 0; j + 1 < T.n; j++) { const double l0 = nsl_slip(i, j, cars), l1 = nsl_slip(i, j + 1, cars), lost = l1 - l0;
                if (l1 > most) { most = l1; mostJ = j + 1; }
                if (lost > 0.5) { int q = 0; for (; q < ns; q++) if (segs[q].dir == T.dir && m_abs(segs[q].a - st[j].s) < 1 && m_abs(segs[q].b - st[j + 1].s) < 1) break;
                    if (q == ns && ns < 4096) { segs[ns++] = Seg{st[j].s, st[j + 1].s, T.dir, 0, 0, 0, 0, 0}; }
                    if (q < ns) { segs[q].n++; segs[q].lost += lost; if (lost > segs[q].most) { segs[q].most = lost; segs[q].mostNo = T.no; segs[q].allowed = st[j + 1].t - st[j].t; } } } }
            const double end = nsl_slip(i, T.n - 1, cars);
            if (most > 15) { lateTrains++; if (most > 60) late60++;
                if (getenv("TTFIT_TRAINS")) printf("  No. %d (%s, kind %d, %d stops): latest %.0f s at %s, %.0f s late at the end of its run\n", T.no, T.dir > 0 ? "north" : "south", T.kind, T.n, most, stopName(st[mostJ].s), end); }
            if (end > worstEnd) { worstEnd = end; worstEndNo = T.no; } if (most > worstAny) { worstAny = most; worstAnyNo = T.no; } }
        printf("%s line: %d trains in the timetable; over 15 s late somewhere for the restrictions alone: %d (over a minute: %d); the latest anywhere %.0f s (No. %d), the latest at the end of a run %.0f s (No. %d)\n", sim_line_in_use() ? "Evanston" : "main", TT_NTRAINS, lateTrains, late60, worstAny, worstAnyNo, worstEnd, worstEndNo);
        printf("runs between two stops that lose time (trains losing, mean loss, most; the time the timetable gives the run and its stand, for the train losing most):\n");
        for (int q = 0; q < ns; q++) { int best = q; for (int z = q + 1; z < ns; z++) if (segs[z].lost > segs[best].lost) best = z; Seg r = segs[best]; segs[best] = segs[q]; segs[q] = r;
            if (r.lost / r.n < 2 && r.most < 5) continue;
            printf("  %s %-28s to %-28s (%6.0f to %6.0f, %5.0f m): %3d trains, mean %5.1f s, most %5.1f s (No. %d, given %.0f s)\n", r.dir > 0 ? "north" : "south", stopName(r.a), stopName(r.b), r.a, r.b, m_abs(r.b - r.a), r.n, r.lost / r.n, r.most, r.mostNo, r.allowed); }
        {   /* The runs kept to time (src/limits.h, TimeKept: Roosevelt Road to Chicago Avenue): for each run from stop to stop, by kind of train, the largest
               factor its restrictions are raised by and the most it then makes; the time lost on the run at the posted figures and now (a limited of rushCars
               cars); then how late the trains leave the last stop of those runs, and the latest at any stop of them, at the posted figures and now. */
            struct LRun { float a, b; int dir, n[5], trains; double lift[5], top[5], lostB, lostA, given; } runs[64]; int nrun = 0;
            const char* const KIND[5] = {"local of 2", "express of 3", "limited of 3", "limited of 5", "Electroliner"};
            double endB[2] = {0, 0}, endA[2] = {0, 0}, endBm[2] = {0, 0}, endAm[2] = {0, 0}, anyB[2] = {0, 0}, anyA[2] = {0, 0}, bigLift = 1, bigTop = 0; int nend[2] = {0, 0}, bigNo = 0, bigCol = 0; float bigA = 0, bigB = 0;
            for (int i = 0; i < TT_NTRAINS; i++) { const TtTrain& T = TT_TRAINS[i]; const TtStop* st = TT_STOPS + T.first; const int D = T.dir > 0 ? 1 : 0;
                for (int pass = 0; pass < (T.kind == 0 ? 2 : 1); pass++) {          /* (a limited of the other length too: its factors only) */
                    const int cars = T.kind == 0 ? (pass ? 8 - rushCars : rushCars) : T.kind == 1 ? 3 : 2, col = T.kind == 2 ? 0 : T.kind == 1 ? 1 : T.kind == 0 ? (cars == 5 ? 3 : 2) : 4;
                    int last = -1;
                    for (int j = 0; j + 1 < T.n; j++) { if (limit_time_kept(st[j].s, st[j + 1].s) <= 0) continue;
                        double top = 0; const double lift = nsl_run_lift(i, j, cars, &top);
                        int q = 0; for (; q < nrun; q++) if (runs[q].dir == T.dir && m_abs(runs[q].a - st[j].s) < 1 && m_abs(runs[q].b - st[j + 1].s) < 1) break;
                        if (q == nrun) { if (nrun >= 64) continue; runs[nrun] = LRun{}; runs[nrun].a = st[j].s; runs[nrun].b = st[j + 1].s; runs[nrun].dir = T.dir; runs[nrun].given = st[j + 1].t - st[j].t; nrun++; }
                        LRun& r = runs[q]; r.n[col]++; if (lift > r.lift[col]) r.lift[col] = lift; if (top > r.top[col]) r.top[col] = top;
                        if (lift > bigLift) { bigLift = lift; bigNo = T.no; bigCol = col; bigA = st[j].s; bigB = st[j + 1].s; } if (lift > 1.0005 && top > bigTop) bigTop = top;
                        if (pass) continue;
                        const double a0 = nsl_slip(i, j, cars), a1 = nsl_slip(i, j + 1, cars), b0 = T.first + j + 1 < 16384 ? posted[T.first + j] : 0, b1 = T.first + j + 1 < 16384 ? posted[T.first + j + 1] : 0;
                        r.trains++; r.lostB += m_max(b1 - b0, 0.0); r.lostA += m_max(a1 - a0, 0.0);
                        anyB[D] = m_max(anyB[D], b1); anyA[D] = m_max(anyA[D], a1); last = j + 1; }
                    if (!pass && last >= 0) { const double b = T.first + last < 16384 ? posted[T.first + last] : 0, a = nsl_slip(i, last, cars); nend[D]++; endB[D] += b; endA[D] += a; endBm[D] = m_max(endBm[D], b); endAm[D] = m_max(endAm[D], a); } } }
            printf("the runs kept to time, Roosevelt Road to Chicago Avenue (no figure raised above %.0f mph): the largest factor %.2f (No. %d, a %s, %s to %s); the most made on a run driven above the posted figures %.1f mph\n", nrun ? limit_time_kept(runs[0].a, runs[0].b) / MPH : 0.0, bigLift, bigNo, KIND[bigCol], stopName(bigA), stopName(bigB), bigTop / MPH);
            printf("  each run: for each kind of train the factor and the most it makes (mph); the time lost on it at the posted figures and now, on average (limiteds of %d cars)\n", rushCars);
            for (int d = 1; d >= 0; d--) for (int pass = 0; pass < nrun; pass++) { int best = -1; for (int q = 0; q < nrun; q++) if ((runs[q].dir > 0) == (d == 1) && runs[q].trains >= 0 && (best < 0 || (runs[q].a - runs[best].a) * runs[q].dir < 0)) best = q; if (best < 0) break; LRun& r = runs[best];
                printf("  %s %-26s to %-26s (%4.0f m, given %3.0f s):", r.dir > 0 ? "north" : "south", stopName(r.a), stopName(r.b), m_abs(r.b - r.a), r.given);
                for (int c = 0; c < 5; c++) if (r.n[c]) printf(" %s x%.2f (%.0f)%s", KIND[c], r.lift[c], r.top[c] / MPH, c < 4 ? ";" : "");
                printf(" lost %.0f s, now %.0f s\n", r.trains ? r.lostB / r.trains : 0, r.trains ? r.lostA / r.trains : 0); r.trains = -1; }
            for (int d = 1; d >= 0; d--) printf("  %s, leaving %s: late by %.0f s on average and %.0f s at most at the posted figures; now %.0f s and %.0f s. The latest at any stop of these runs: %.0f s; now %.0f s\n", d ? "northbound" : "southbound", d ? "Chicago Avenue (the last of these stops)" : "the last of these stops (Roosevelt Road)", nend[d] ? endB[d] / nend[d] : 0, endBm[d], nend[d] ? endA[d] / nend[d] : 0, endAm[d], anyB[d], anyA[d]);
        }
        return 0;
    }
    if (getenv("TRACKMEET")) {   /* where each CTA course lies on, joins or crosses the two tracks the North Shore's trains run on (northbound: ours; southbound: the
                                    track beside it, and the line by Wells and Van Buren Streets round the Loop), as the courses' own marks have it; and, measured
                                    on the ground, every place where a course comes within 2 m of one of those tracks without being marked as on it */
        sim_other_trains(true); sim_configure(0, 3, 1950, 157, 9 * 3600, 1);
        const RouteData& rd = *s.world.route; const double L = route_length(rd);
        static V3 nb[60000], sb[60000]; int nn = 0;
        for (double q = 0; q < L && q < 59990 && nn < 60000; q += 1.0, nn++) { Frame f = route_frame(rd, q); nb[nn] = f.p; Frame a; sb[nn] = route_alt_frame(rd, q, a) ? a.p : f.p + f.r * route_southbound(rd, q); }
        printf("the line by Wells and Van Buren Streets: s %.1f to %.1f\n", rd.altS0, rd.altS1);
        /* as src/cta.cpp marks them for the North Shore's trains (on the line in use, or the main line where none run on that): each course's stretches on the two tracks, its crossings, and the junctions on each track */
        const int WAY = line_timetabled(LINE) ? LINE : LINE_MAIN;
        for (int pi = 0; pi < CTA_NPATHS; pi++) { const CtaPath& P = CTA_PATHS[pi]; int run = -9, k0 = 0; double s0 = 0, sv = 0, sp = 0; bool any = false;
            for (int k = 0; k <= P.n; k++) { const int m = k < P.n ? cta_mark(WAY, pi, k, &sv) : -9;
                if (m != run) { if (run >= 0) { if (!any) printf("%s, as marked for the North Shore's trains:\n", P.name); any = true; printf("   %s the %s track: course %6.0f to %6.0f m, line s %7.0f to %7.0f\n", run < 2 ? "on" : "in the way of", run & 1 ? "southbound" : "northbound", k0 * (double)P.step, (k - 1) * (double)P.step, s0, sp); } run = m; k0 = k; s0 = sv; }
                sp = sv; }
            const float (*x)[3]; const int nx = cta_crossings(WAY, pi, &x); for (int q = 0; q < nx; q++) printf("   a crossing: course %.0f to %.0f m; its trains wait at %.0f m\n", x[q][0], x[q][1], x[q][2]); }
        for (int K = 0; K < 2; K++) { const float (*z)[2]; const int nz = cta_junctions(WAY, K, &z); printf("junctions on the %s track:", K ? "southbound" : "northbound"); for (int q = 0; q < nz; q++) printf("  %.0f-%.0f", z[q][0], z[q][1]); printf("\n"); }
        if (getenv("TRACKMEET")[0] == '2') return 0;
        for (int pi = 0; pi < CTA_NPATHS; pi++) {
            const CtaPath& P = CTA_PATHS[pi]; printf("%s (%d points, turn %.0f, fork %.0f, crossovers %.0f-%.0f %.0f-%.0f):\n", P.name, P.n, P.turn, P.fork, P.xo[0], P.xo[1], P.xo[2], P.xo[3]);
            int run = -2, k0 = 0;
            for (int k = 0; k <= P.n; k++) { int c = k < P.n ? cta_col(P.pt[k]) : -3; if (c != run) { if (run >= 0) printf("   marked track %d: course %6.0f to %6.0f m, line s %7.0f to %7.0f\n", run, k0 * (double)P.step, (k - 1) * (double)P.step, P.pt[k0].s, P.pt[k - 1].s); run = c; k0 = k; } }
            for (int w = 0; w < 2; w++) {                  /* measured: the northbound track, then the southbound */
                const V3* T = w ? sb : nb; int from = -1; double least = 9, ls = 0; int marked = 0, lastq = 0;
                for (int k = 0; k <= P.n; k++) {
                    double best = 1e9; int bq = 0;
                    if (k < P.n) { const CtaPathPt& a = P.pt[k];
                        for (int q = (k && lastq > 40 ? lastq - 40 : 0); q < nn; q += 8) { double dx = a.x - T[q].x, dz = a.z - T[q].z, d = dx * dx + dz * dz; if (d < best) { best = d; bq = q; } if (k && lastq > 40 && q > lastq + 40 && best < 400) break; }
                        if (best > 400) for (int q = 0; q < nn; q += 8) { double dx = a.x - T[q].x, dz = a.z - T[q].z, d = dx * dx + dz * dz; if (d < best) { best = d; bq = q; } }
                        for (int q = m_max(0, bq - 8); q < nn && q <= bq + 8; q++) { double dx = a.x - T[q].x, dz = a.z - T[q].z, d = dx * dx + dz * dz; if (d < best) { best = d; bq = q; } }
                        best = m_sqrt(best); lastq = bq;
                        if (m_abs(a.y - T[bq].y) > 2.5) best = 1e9; }              /* (a track over or under the line is not one beside it) */
                    const bool near = best < 2.0;
                    if (near) { const int c = cta_col(P.pt[k]); const bool mk = w ? (c == 4 || (c == 1 && (P.pt[k].s <= rd.altS0 || P.pt[k].s >= rd.altS1))) : c == 0;
                        if (from < 0) { from = k; least = 9; marked = 0; } if (mk) marked++; if (best < least) { least = best; ls = bq; } }
                    else if (from >= 0) { if (marked < k - from) printf("   MEASURED within 2 m of the %s track: course %6.0f to %6.0f m (%d points, %d marked), nearest %.2f m at line s %.0f\n", w ? "southbound" : "northbound", from * (double)P.step, (k - 1) * (double)P.step, k - from, marked, least, ls); from = -1; }
                }
            }
        }
        return 0;
    }
    if (getenv("CABTRIS")) {     /* the triangles of the Electroliner's cab and of what is drawn with it from inside */
        const TrainMeshes& m = s.meshes; int in = 0;
        for (int i = 0; i < TRAIN_TRUCKS - 1; i++) in += (m.interior[i].nOpaque + m.interior[i].nBlend) / 3;
        printf("cab %d (of them blended %d), dials %d, hands %d %d %d %d, the leading section's interior as drawn from inside %d, the four interiors as drawn from outside %d\n", (m.cab.nOpaque + m.cab.nBlend) / 3, m.cab.nBlend / 3,
               (m.dials.nOpaque + m.dials.nBlend) / 3, m.needle[0].nOpaque / 3, m.needle[1].nOpaque / 3, m.needle[2].nOpaque / 3, m.needle[3].nOpaque / 3, (m.interiorIn.nOpaque + m.interiorIn.nBlend) / 3, in);
        printf("the leading section's interior as drawn from outside %d\n", (m.interior[0].nOpaque + m.interior[0].nBlend) / 3);
        V3 ctr = {0, 0, 0}, c, r, u; double sc;
        for (int k = 0; k < 4; k++) { train_cab_gauge(k, c, r, u, sc); ctr = ctr + c * 0.25; }
        const V3 eye = {CAB_EYE_X, CAB_EYE_Y, CAB_EYE_D - (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5}, d = eye - ctr, n = cross(r, u);
        printf("the gauge board from the motorman's eye: %.2f m off, seen %.0f degrees off square\n", length(d), 90 - m_asin_deg(dot(normalize(d), n)));
        return 0;
    }
    if (getenv("CABLIGHT")) {    /* The cab light (src/sim.cpp, "The cab light"), by figures: for each train that is driven, the light as a run begins, after the key, after the
                                    ends are changed; the meshes held against the count the drives check for leaks, before and after the first picture from the cab;
                                    and for the Electroliner a tap on its switch as the picture has it, and a tap elsewhere. Prints; draws no picture to a file. */
        const struct { const char* name; int coach, cta, freight; } TR[] = {{"the Electroliner", 0, 0, -1}, {"3 coaches", 3, 0, -1}, {"4 'L' cars", 0, 4, -1}, {"freight run 0 (459)", 0, 0, 0}, {"freight run 6 (458)", 0, 0, 6}, {"freight run 2 (455)", 0, 0, 2}, {"freight run 4 (453)", 0, 0, 4}};
        for (const auto& T : TR) {
            sim_consist(T.coach); sim_consist_cta(T.cta); sim_consist_freight(T.freight);
            sim_configure(0, 3, 1950, 157, 22 * 3600, 1); s.train.s = 32187; s.camCustom = false; s.camera = CAM_CAB; world_update(s.world, s.train.s, 0); sim_step(0.001);
            const int base = soft_live_meshes() - sim_mesh_count(), l0 = sim_cab_light();
            sim_draw(W, H); const int held1 = soft_live_meshes() - sim_mesh_count();
            sim_key(KEY_CAB_LIGHT, 1); sim_key(KEY_CAB_LIGHT, 0); const int l1 = sim_cab_light(); sim_draw(W, H); const int held2 = soft_live_meshes() - sim_mesh_count();
            s.train.v = 0; s.train.lever = -1; sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0); for (int k = 0; k < 80; k++) { sim_step(0.1); s.train.v = 0; } const int l2 = sim_cab_light();
            printf("%s: the light %s as the run begins, %s after the key, %s after the ends are changed%s; meshes not of the count: %d before the first picture from the cab, %d after it, %d with the light on\n", T.name, l0 ? "ON" : "off", l1 ? "on" : "OFF", l2 ? "ON" : "off", T.freight >= 0 ? " (a freight's are not)" : "", base, held1, held2);
        }
        sim_consist(0); sim_consist_cta(0); sim_consist_freight(-1); sim_configure(0, 3, 1950, 157, 22 * 3600, 1); s.train.s = 32187; s.camCustom = false; s.camera = CAM_CAB; world_update(s.world, s.train.s, 0); sim_step(0.001);
        sim_look(28 * 3.14159265 / 180, 24 * 3.14159265 / 180); sim_draw(W, H);
        int x0 = W, x1 = -1, y0 = H, y1 = -1; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (sim_over(x + 0.5, y + 0.5, 0) == CAB_CTL_LIGHT) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        printf("the Electroliner's switch, the view turned 28 degrees right and 24 up, %d by %d: x %d to %d, y %d to %d\n", W, H, x0, x1, y0, y1);
        const int a = sim_tap((x0 + x1) / 2.0, (y0 + y1) / 2.0, 0), la = sim_cab_light(), b = sim_tap(W * 0.2, H * 0.8, 20), lb = sim_cab_light(), c = sim_tap((x0 + x1) / 2.0, (y0 + y1) / 2.0, 0), lc = sim_cab_light();
        printf("a tap on it: %d, the light %s; a tap on the window: %d, the light %s; a tap on it again: %d, the light %s\n", a, la ? "on" : "off", b, lb ? "on" : "off", c, lc ? "on" : "off");
        s.camera = CAM_CHASE; sim_draw(W, H); printf("from outside a tap there: %d\n", sim_tap((x0 + x1) / 2.0, (y0 + y1) / 2.0, 0));
        return 0;
    }
    if (getenv("GAUGEHUD")) sim_gauge_hud(true, atoi(getenv("GAUGEHUD")) > 1 ? atoi(getenv("GAUGEHUD")) / 1000.0 : 0, getenv("GAUGELEFT") ? atoi(getenv("GAUGELEFT")) / 1000.0 : 0);      /* the gauge HUD (Settings) in whatever is rendered */
    if (getenv("CABVIEW")) {     /* the motorman's view, turned: "name,at,yaw,pitch,mph,lever[,fov[,right,up,back]];..." (degrees right and up; the speed and the controller's
                                    place it is shown at; then, for renders of the cab itself, the field of view in degrees (0: the usual) and the eye moved in the car, metres) */
        const char* q = getenv("CABVIEW");
        while (*q) {
            char name[64]; double v[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0}; int used = 0, more = 0;
            if (sscanf(q, "%63[^,],%lf,%lf,%lf,%lf,%lf%n", name, v, v + 1, v + 2, v + 3, v + 4, &used) < 6) break;
            if (sscanf(q + used, ",%lf%n", v + 5, &more) == 1) { used += more; if (sscanf(q + used, ",%lf,%lf,%lf%n", v + 6, v + 7, v + 8, &more) == 3) used += more; }
            s.fovTool = v[5]; s.cabOff = V3{v[6], v[7], v[8]};
            /* CAB_COACH=n: a train of n steel coaches, CAB_CTA=n: a CTA train of n cars, in place of the Electroliner; SPOTS_AI: the timetable's trains run;
               CAB_MEET=lo,hi[,most[,standing]]: the clock is then run on (the train held where it is) until another North Shore train's front is between lo and hi
               metres ahead and coming this way, for at most `most` seconds (3600); with standing 1, until one is standing there */
            sim_other_trains(getenv("SPOTS_AI") != nullptr); sim_consist(getenv("CAB_COACH") ? atoi(getenv("CAB_COACH")) : 0); sim_consist_cta(getenv("CAB_CTA") ? atoi(getenv("CAB_CTA")) : 0);
            if (getenv("CABSOUTH")) sim_configure(13, 0, 1950, 157, 10 * 3600, 1); else sim_configure(0, 3, 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy()));      /* CABSOUTH: a southbound train (through the Loop by Wells and Van Buren Streets) */
            s.train.s = v[0]; s.train.dir = getenv("CABSOUTH") ? -1 : 1; s.camCustom = false; s.camera = getenv("CAB_CAM") ? atoi(getenv("CAB_CAM")) : CAM_CAB; world_update(s.world, v[0], 0);      /* CAB_CAM=n: another of the page's views of the train (sim.h: 1 from behind, 2 from the side, 3 the front, 4 broadside, 5 from high up) */
            if (getenv("CAB_MEET")) {
                double lo = 80, hi = 200, most = 3600, standing = 0; sscanf(getenv("CAB_MEET"), "%lf,%lf,%lf,%lf", &lo, &hi, &most, &standing); bool met = false; double tt = 0;
                const int pd = s.train.dir;
                for (; tt < most && !met; tt += 0.25) {
                    sim_step(0.25); s.train.s = v[0]; s.train.v = 0; s.train.dir = pd;
                    for (int k = 0; k < NSL_MAX_TRAINS && !met; k++) {
                        const NslTrain& o = s.nsl.trains[k]; if (!o.live || o.dir == pd) continue;
                        const double ahead = (o.s - v[0]) * pd; met = ahead > lo && ahead < hi && (standing == 0 || o.v == 0);
                        if (met) printf("%s: train %d (%s) %.0f m ahead after %.0f s\n", name, o.no, o.electro ? "an Electroliner" : "coaches", ahead, tt);
                    }
                }
                if (!met) printf("%s: no train met in %.0f s\n", name, most);
                world_update(s.world, v[0], 0);
            }
            sim_step(0.001); s.train.v = v[3] * 0.44704; s.train.lever = v[4]; sim_look(v[1] * 3.14159265 / 180, v[2] * 3.14159265 / 180);
            if (getenv("CAB_ENDS")) { s.train.v = 0; s.train.lever = -1; for (int k = atoi(getenv("CAB_ENDS")); k > 0; k--) { sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0); } sim_step(0.001); printf("%s: ends changed, front at %.1f facing %d, on the other direction's track: %d\n", name, s.train.s, s.train.dir, route_wrong ? 1 : 0); if (getenv("CAB_CAM")) s.camera = atoi(getenv("CAB_CAM")); }      /* CAB_ENDS=n: the ends changed n times where the train stands, before the picture (a change of ends puts the view in the new cab: CAB_CAM is set again after it) */
            if (getenv("CAB_LIGHT")) s.cabLight = atoi(getenv("CAB_LIGHT")) != 0;      /* CAB_LIGHT=1: the cab light on (it is off when a run begins); also with SPOTS and SPOTS_CAM */
            if (getenv("CAB_GAGE")) s.gaugeLight = atoi(getenv("CAB_GAGE")) != 0;      /* CAB_GAGE=0: the gauges' lamps off (they are lit when a run begins); CAB_FAN=speed,turn: the fan switched on, at that speed (0 to 1) and so far round (degrees); CAB_BUZZ=1: the SIGNAL button held in */
            if (getenv("CAB_FAN")) { double sp = 1, tn = 0; sscanf(getenv("CAB_FAN"), "%lf,%lf", &sp, &tn); s.fan = sp > 0; s.fanSpin = sp; s.fanTurn = tn * 3.14159265 / 180; }
            if (getenv("CAB_BUZZ")) s.buzzer = atoi(getenv("CAB_BUZZ")) != 0;
            if (getenv("CAB_HANDLES")) { int hd = 0; double pl = 8; sscanf(getenv("CAB_HANDLES"), "%d,%lf", &hd, &pl); s.ctl.handle = hd; s.ctl.place = pl; }      /* CAB_HANDLES=handle,place: the controller's and the brake valve's handles as they would stand (a still picture) */
            sim_draw(W, H);
            if (getenv("CAB_TAP")) {      /* CAB_TAP=reach: where in this picture a click turns the cab light's switch (sim_tap), with that reach in pixels: the box of the pixels that do */
                const double reach = atof(getenv("CAB_TAP")); int x0 = W, x1 = -1, y0 = H, y1 = -1; long hits = 0;
                for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (sim_over(x + 0.5, y + 0.5, reach) == (getenv("CAB_CTL") ? atoi(getenv("CAB_CTL")) : CAB_CTL_LIGHT)) { hits++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
                if (hits) printf("%s: a click works control %s at x %d to %d, y %d to %d (%ld pixels of %d by %d, reach %.0f)\n", name, getenv("CAB_CTL") ? getenv("CAB_CTL") : "1", x0, x1, y0, y1, hits, W, H, reach); else printf("%s: no click works control %s\n", name, getenv("CAB_CTL") ? getenv("CAB_CTL") : "1");
            }
            if (getenv("CAB_DRAG")) {      /* CAB_DRAG=what,x,y[,x,y...]: with the advanced controls, a hand takes hold of the controller's arm (5) or the brake valve's handle (6) by its grip and pulls it by so many pixels from there, one after another; the picture is drawn with the hand at the last */
                s.ctl.advanced = true; sim_draw(W, H); int what = 5, n = 0; const char* d = getenv("CAB_DRAG"); sscanf(d, "%d%n", &what, &n); d += n; double gx = 0, gy = 0;
                const double at = what == 5 ? control_notch_share(s.ctl) : control_valve_share(s.ctl); const bool seen = sim_handle_at(what, at, gx, gy); const int got = seen ? sim_press(gx, gy, 0) : 0;
                printf("%s: handle %d at %.0f, %.0f of %d by %d%s: took hold of %d\n", name, what, gx, gy, W, H, seen ? "" : " (not in the picture)", got);
                for (int k = 0; k <= 10; k++) { double ax = 0, ay = 0; const bool in = sim_handle_at(what, k / 10.0, ax, ay); printf(" %.0f,%.0f%s", ax, ay, in ? "" : "*"); } printf("\n");
                double px, py; while (got && sscanf(d, ",%lf,%lf%n", &px, &py, &n) == 2) { d += n; sim_drag(got, gx + px, gy + py); printf("  pulled by %.0f, %.0f: controller %d, valve %.2f\n", px, py, s.ctl.handle, s.ctl.place); }
                sim_draw(W, H);
            }
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, name);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s\n", path);
            q += used; if (*q == ';') q++;
        }
        return 0;
    }
    { extern bool WORLD_NO_XING; if (getenv("NO_XING")) WORLD_NO_XING = true; }
    if (getenv("SUPPORTS")) {     /* the overhead's supports between two places: SUPPORTS=s0,s1 */
        double a = 0, b = 0; sscanf(getenv("SUPPORTS"), "%lf,%lf", &a, &b); double sv[4096]; int kv[4096];
        int n = world_supports(a, b, sv, kv, 4096);
        for (int i = 0; i < n; i++) printf("support %.1f kind %d%s\n", sv[i], kv[i], i ? "" : "");
        return 0;
    }
    if (getenv("DRIVEDBG")) {    // the drive test's run, watching one crossing: every road vehicle moving near it while its gates are down
        int ci = atoi(getenv("DRIVEDBG")); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        double cs = sc.cross[ci].s, target = route_length(rd) - 6, t = 0; const double dt = 1.0 / 30, vline = 31; int frames = 0;
        printf("crossing %d (%s) at s %.0f\n", ci, sc.cross[ci].name, cs);
        while (t < 1400 && s.train.s < cs + 200) {
            Train& tr = s.train; double left = target - tr.s, vt = m_min(vline, m_sqrt(m_max(2 * 0.55 * (left - 1.0), 0.0)));
            tr.lever = left < 0.3 && tr.v < 0.3 ? -1 : m_max(-1.0, m_min(1.0, (vt - tr.v) * 0.8));
            if (frames % 30 == 0) sim_frame(dt, 96, 54); else sim_step(dt);
            t += dt; frames++;
            if (s.crossings[ci].gate > 0.99) {
                V3 cp = route_frame(rd, cs).p;
                for (int k = 0; k < traffic_count(*s.traffic); k++) {
                    if (!traffic_active(*s.traffic, k)) continue;
                    V3 fw, p = traffic_car(*s.traffic, sc, k, fw);
                    if (length(p - cp) <= 9 && traffic_car_speed(*s.traffic, k) >= 0.3)
                        printf("t %.2f train s %.1f gate %.2f: car %d at %.1f m, %.2f m/s, along the line at s %.1f, bus %d, pos %.1f %.1f, fwd %.2f %.2f\n", t, tr.s, s.crossings[ci].gate, k,
                               length(p - cp), traffic_car_speed(*s.traffic, k), traffic_car_s(*s.traffic, k), (int)traffic_is_bus(*s.traffic, k), p.x, p.z, fw.x, fw.z);
                }
            }
        }
        return 0;
    }
    if (getenv("CHURCHTRIS")) {  /* the triangles of each modelled church: far off, close to, and close to with its inside */
        for (int i = 0; i < NSKYLINE_CHMODEL; i++) {
            const int b = SKYLINE_CHMODEL[i].building; const V3 at = skyline_position(b);
            Mesh far = skyline_build(at, false, b), nearM = skyline_build(at, true, b), in, see = skyline_build(at, true, b, 0, V3{0, 0, 0}, &in);
            printf("%-4d far %6d  near %6d  see %6d (glass %5d)  inside %6d\n", b, (far.nOpaque + far.nBlend) / 3, (nearM.nOpaque + nearM.nBlend) / 3, (see.nOpaque + see.nBlend) / 3, see.nBlend / 3, (in.nOpaque + in.nBlend) / 3);
        }
        return 0;
    }
    if (getenv("LMTRIS")) {      /* the landmarks' triangles, near form and far (and, of those seen into, the form with its rooms): LMTRIS=x,z lists them by
                                    their distance from that place in the world; LMTRIS=s from the place s metres along the line */
        double x = 0, z = 0; if (sscanf(getenv("LMTRIS"), "%lf,%lf", &x, &z) != 2) { const V3 c = route_frame(*s.world.route, atof(getenv("LMTRIS"))).p; x = c.x; z = c.z; }
        long nearT = 0, farT = 0, seeT = 0;
        double es, el; route_locate(*s.world.route, x, z, es, el); const V3 le = {x, route_frame(*s.world.route, es).p.y + 2.6, z};      // (which show: to an eye there, 2.6 m over the rails)
        for (int b = 0; b < s.nsky; b++) {
            const long n = (s.skyNear[b].nOpaque + s.skyNear[b].nBlend) / 3, f = (s.skyFar[b].nOpaque + s.skyFar[b].nBlend) / 3, e = (s.skySee[b].nOpaque + s.skySee[b].nBlend + s.skyIn[b].nOpaque + s.skyIn[b].nBlend) / 3;
            nearT += n; farT += f; seeT += e;
            const double away = m_sqrt((s.skyPos[b].x - x) * (s.skyPos[b].x - x) + (s.skyPos[b].z - z) * (s.skyPos[b].z - z)); double down[2] = {0, 0};
            const bool day = sim_landmark_far(b, le, sim_eye_height(le), false, &down[0]), dark = sim_landmark_far(b, le, sim_eye_height(le), true, &down[1]);
            printf("%-4d %7.0f m  near %7ld  far %6ld  seen into %7ld  ground %.1f  top %.0f m  %s\n", b, away, n, f, e, s.skyPos[b].y, s.skyFar[b].hi[1], away < 4500 ? "near" : day ? "shows" : dark ? "shows after dark" : "not drawn");
        }
        printf("%d landmarks: near %ld, far %ld, seen into %ld triangles\n", s.nsky, nearT, farT, seeT);
        return 0;
    }
    if (getenv("VIEWCOST")) {    /* what a frame costs at fixed places: VIEWCOST="name,s,lat,h[,hour];..." For each place two views, as the page has
                                    them: `cab`, the Electroliner standing with its front at s, from the motorman's seat; `free`, the free camera
                                    lat metres to the right of the track at s and h over the ground, looking level at the track 400 m further
                                    on. The timetable's trains run. Each line: the draws made, the triangles and vertices handed to the
                                    backend (nothing is culled before it: this is the graphics card's work), the triangles that reached the
                                    picture, the sections and tiles loaded, the megabytes of mesh held, and the software renderer's time for
                                    the frame (a guide only). VIEWCOST_PNG: the pictures too. VIEWCOST_PARTS: under each line, where the
                                    triangles are (the loaded sections' own meshes, their lamplight, their lattice near and far), and how
                                    long the sections about the place take to build afresh; and first what is drawn at every place alike. VIEWCOST_SOUTH: the train
                                    runs south. (DRAW_ALL, for every tool: what is out of the picture is drawn too, as until 0.3.4.) */
        const char* q = getenv("VIEWCOST"); const bool parts = getenv("VIEWCOST_PARTS") != nullptr, south = getenv("VIEWCOST_SOUTH") != nullptr;
        auto since = [](const timespec& t0) { timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1); return (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) * 1e-6; };
        if (parts) {
            sim_configure(0, 3, 1950, spots_doy(), 10 * 3600, spots_dst(spots_doy()));
            long sk = 0; for (int b = 0; b < s.nsky; b++) sk += (s.skyNear[b].nOpaque + s.skyNear[b].nBlend) / 3;
            printf("the stations of the whole line: %d triangles in one mesh, drawn in %d parts, those the eye can see (after dark their lamplight too, %d in %d parts); the %d landmarks hold %ld in their near forms (drawn within 4500 m of the eye)\n",
                   (s.stations.nOpaque + s.stations.nBlend) / 3, s.stationParts.n, s.stationLights.nBlend / 3, s.stationLightParts.n, s.nsky, sk);
        }
        printf("%-22s %6s %9s %9s %9s %5s %5s %7s %7s\n", "view", "draws", "tris", "verts", "on screen", "sect", "tiles", "MB held", "ms");
        while (*q) {
            char name[64]; double v[3]; int used = 0;
            if (sscanf(q, "%63[^,],%lf,%lf,%lf%n", name, v, v + 1, v + 2, &used) < 4) break;
            double hour = 10; { int u2 = 0; if (q[used] == ',' && sscanf(q + used, ",%lf%n", &hour, &u2) == 1) used += u2; }
            for (int view = 0; view < 2; view++) {
                sim_other_trains(true);
                const RouteData& rd = *s.world.route;
                if (view == 0) {
                    sim_free_camera_off(); sim_configure(south ? 27 : 0, south ? 0 : 3, 1950, spots_doy(), hour * 3600, spots_dst(spots_doy()));
                    s.train.s = v[0]; s.train.dir = south ? -1 : 1; s.train.v = 0; s.camera = CAM_CAB; s.camCustom = s.camWorld = false; world_update(s.world, v[0], 0);
                } else {
                    sim_free_camera(v[0], 1950, spots_doy(), hour * 3600, spots_dst(spots_doy()));
                    const Frame f = route_frame(rd, v[0]); V3 e = f.p + f.r * v[1];
                    e.y = m_max(world_ground(rd, e.x, e.z), LAKE_SURFACE) + v[2];
                    V3 to = route_frame(rd, m_min(v[0] + 400, route_length(rd))).p - e; to.y = 0;
                    s.freeEye = e; s.freeFwd = normalize(to); s.freePitch = -0.10; s.freeVel = V3{0, 0, 0};
                    sim_step(0.001); world_update(s.world, s.freeS, 0); world_eye(s.world, s.freeEye, 0); world_rails_eye(s.world, s.freeEye, 0);
                }
                sim_step(0.001);
                timespec t0; const int reps = 3;
                clock_gettime(CLOCK_MONOTONIC, &t0);
                for (int k = 0; k < reps; k++) sim_draw(W, H);
                const double ms = since(t0) / reps;
                char label[96]; snprintf(label, sizeof label, "%s %s", name, view ? "free" : "cab");
                printf("%-22s %6ld %9ld %9ld %9ld %5d %5d %7.1f %7.0f\n", label, soft_draw_calls(), soft_triangles_sent(), soft_vertices_sent(), soft_triangles_drawn(), s.world.loadedCount, s.world.tilesLoaded, soft_live_bytes() / 1048576.0, ms);
                if (getenv("VIEWCOST_PNG")) { char path[512]; snprintf(path, sizeof path, "%s/%s_%s.png", dir, name, view ? "free" : "cab"); if (!png_write(path, soft_pixels(), W, H)) return 1; }
                if (parts) {
                    printf("    drawn:"); for (int k = 0; k < SIM_DRAW_PARTS; k++) if (SIM_DRAW_CALLS[k]) printf(" %s %ld in %ld draws%s", SIM_DRAW_NAMES[k], SIM_DRAW_TRIS[k], SIM_DRAW_CALLS[k], k + 1 < SIM_DRAW_PARTS ? "," : ""); printf("\n");
                    long own = 0, lt = 0, ln = 0, lf = 0, tl = 0, wd = 0, wc = 0; int nwc = 0;
                    for (int i = 0; i < s.world.nsections; i++) { const Section& c = s.world.sections[i]; if (!c.loaded) continue; own += (c.mesh.nOpaque + c.mesh.nBlend + c.base.nOpaque + c.base.nBlend) / 3; wd += (c.wide.nOpaque + c.wide.nBlend) / 3; for (int k = 0; k < 2 * WIDE_BANDS && c.bands; k++) { wc += (c.bands[k].close.nOpaque + c.bands[k].close.nBlend) / 3; nwc += c.bands[k].close.id != 0; } lt += (c.lights.nBlend + c.lights2.nBlend) / 3; ln += (c.lodNear.nOpaque + c.lodNear2.nOpaque) / 3; lf += (c.lodFar.nOpaque + c.lodFar2.nOpaque) / 3; }
                    for (int i = 0; i < s.world.ntx * s.world.ntz; i++) if (s.world.tiles[i].loaded) tl += (s.world.tiles[i].mesh.nOpaque + s.world.tiles[i].mesh.nBlend) / 3;
                    for (long& k : WORLD_PART_TRIS) k = 0; for (double& k : WORLD_PART_MS) k = 0; WORLD_CLOCK = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; };
                    const int nb = s.world.loadedCount; clock_gettime(CLOCK_MONOTONIC, &t0); world_reload(s.world); world_update(s.world, view ? s.freeS : v[0], 0); const double bt = since(t0);
                    printf("    the sections' own meshes %ld, their lamplight %ld, their lattice near %ld and far %ld, the tiles %ld; %d sections built afresh in %.0f ms (%.0f each)\n", own, lt, ln, lf, tl, nb, bt, bt / m_max(nb, 1));
                    printf("    of the sections' own:"); for (int k = 0; k < WORLD_PARTS; k++) printf(" %s %ld (%.0f ms)%s", WORLD_PART_NAMES[k], WORLD_PART_TRIS[k], WORLD_PART_MS[k], k + 1 < WORLD_PARTS ? "," : "\n");
                    if (view) { clock_gettime(CLOCK_MONOTONIC, &t0); const int ne = world_eye(s.world, s.freeEye, 0); const double et = since(t0);
                        printf("    the buildings away from the line: plain %ld; in full near the eye %ld in %d meshes, which took %.0f ms to build (%.0f each)\n", wd, wc, nwc, et, et / m_max(ne, 1)); }
                }
            }
            q += used; if (*q == ';') q++;
        }
        sim_free_camera_off();
        return 0;
    }
    if (getenv("SECTIONTRIS")) { /* every section of the line built once, as for a train: its number and the triangles of its own mesh, its lamplight
                                    its lattice near and far and the crops in their rows, one line each (SECTIONTRIS=file: written there). For working out what a frame
                                    holds anywhere along the line without rendering it: a frame draws the sections from 2000 m behind the train
                                    to 4500 m ahead. SECTIONPRINT=1: a fingerprint of each of its meshes as well (two builds of the program that make the same
                                    world give the same file); 2: the same of sections built a step at a time, as in a run. */
        sim_free_camera_off(); sim_configure(0, 3, 1950, spots_doy(), 10 * 3600, spots_dst(spots_doy()));
        FILE* f = fopen(getenv("SECTIONTRIS"), "w"); if (!f) return 1;
        const int n = s.world.nsections; bool* seen = (bool*)calloc((size_t)n, 1);
        /* (SECTIONFORM=1: every section in full whatever the render quality would have there; 2: every one lean. The list then has what each form of each section holds at that quality.) */
        if (getenv("SECTIONFORM")) WORLD_FORCE_FORM = atoi(getenv("SECTIONFORM"));
        for (double at = quality().loadBehind; at < route_length(*s.world.route) + quality().loadAhead; at += quality().loadBehind + quality().loadAhead - 100) {
            const double a = m_min(at, route_length(*s.world.route)); s.train.s = a; s.train.dir = 1; const int print = getenv("SECTIONPRINT") ? atoi(getenv("SECTIONPRINT")) : 0;
            if (print == 2) { extern int WORLD_DID[3]; for (int idle = 0; idle < 400; idle++) { WORLD_DID[0] = -2; world_update(s.world, a, 1); if (WORLD_DID[0] != -2) idle = 0; } } else world_update(s.world, a, 0);
            for (int i = 0; i < n; i++) { const Section& c = s.world.sections[i]; if (!c.loaded || seen[i]) continue; seen[i] = true;
                fprintf(f, "%d %d %d %d %d %d\n", i, (c.mesh.nOpaque + c.mesh.nBlend + c.base.nOpaque + c.base.nBlend) / 3, (c.lights.nBlend + c.lights2.nBlend) / 3, (c.lodNear.nOpaque + c.lodNear2.nOpaque) / 3, (c.lodFar.nOpaque + c.lodFar2.nOpaque) / 3, c.crops.nOpaque / 3);
                if (print) fprintf(f, "   %016llx %016llx %016llx %016llx %016llx\n", soft_mesh_print(c.mesh.id), soft_mesh_print(c.lights.id), soft_mesh_print(c.lodNear.id), soft_mesh_print(c.lodFar.id), soft_mesh_print(c.crops.id)); }
        }
        int got = 0; for (int i = 0; i < n; i++) got += seen[i];
        fclose(f); free(seen); printf("%d of %d sections\n", got, n);
        return 0;
    }
    if (getenv("STEPCOST")) {    /* what a frame's reckoning costs apart from the drawing, part by part: STEPCOST="hour,minutes[,s0,speed]" (60 frames a second from that hour; the player's train at s0, or run from there at that
                                    speed, m/s): the longest frames with the clock at them, and each part's own longest and mean */
        double a[4] = {8, 20, 28000, 0}; if (sscanf(getenv("STEPCOST"), "%lf,%lf,%lf,%lf", a, a + 1, a + 2, a + 3) < 2) return 1;
        static const char* PART[SIM_STEP_PARTS] = {"the CTA's trains", "our trains", "the branches' trains", "road vehicles", "the world", "the rest"};
        sim_other_trains(true); sim_configure(0, 26, 1950, spots_doy(), a[0] * 3600, spots_dst(spots_doy())); s.train.s = a[2]; world_update(s.world, a[2], 0);
        WORLD_CLOCK = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; };
        struct Slow { double ms, at, p[SIM_STEP_PARTS]; }; std::vector<Slow> all; double sum[SIM_STEP_PARTS] = {0}, most[SIM_STEP_PARTS] = {0}; int over[3] = {0, 0, 0}; const int n = (int)(a[1] * 3600);
        for (int i = 0; i < n; i++) {
            s.train.v = a[3]; const double at = s.clock; sim_step(1.0 / 60); if (!a[3]) { s.train.s = a[2]; s.train.v = 0; }
            Slow x; x.ms = 0; x.at = at; for (int k = 0; k < SIM_STEP_PARTS; k++) { x.p[k] = SIM_STEP_MS[k]; x.ms += x.p[k]; sum[k] += x.p[k]; most[k] = fmax(most[k], x.p[k]); } over[0] += x.ms > 4; over[1] += x.ms > 8; over[2] += x.ms > 16; if (x.ms > 2.5) all.push_back(x);
        }
        WORLD_CLOCK = nullptr; std::sort(all.begin(), all.end(), [](const Slow& x, const Slow& y) { return x.ms > y.ms; });
        printf("%d frames; over 4 ms %d, over 8 ms %d, over 16 ms %d\n", n, over[0], over[1], over[2]);
        for (int k = 0; k < SIM_STEP_PARTS; k++) printf("  %-22s %6.3f ms each, the longest %6.1f\n", PART[k], sum[k] / n, most[k]);
        for (size_t i = 0; i < all.size() && i < 24; i++) { const Slow& x = all[i]; const int c = (int)x.at; printf("  %6.1f ms at %d:%02d:%02d:", x.ms, c / 3600, c / 60 % 60, c % 60); for (int k = 0; k < SIM_STEP_PARTS; k++) if (x.p[k] > 0.5) printf(" %s %.1f", PART[k], x.p[k]); printf("\n"); }
        return 0;
    }
    if (getenv("RUNCOST")) {     /* a train's run, for what building the world up ahead of it costs from frame to frame: RUNCOST="s0,s1,speed" (60 frames a second; negative speed: south). The slowest frames with what was built in them, the
                                    time by kind of step, and how many frames took longer than 4, 8 and 16 ms */
        extern int WORLD_DID[3]; double a[3]; if (sscanf(getenv("RUNCOST"), "%lf,%lf,%lf", a, a + 1, a + 2) != 3) return 1;
        static const char* STEP[] = {"tracks about", "cuts", "ground", "track", "side tracks", "works", "streets", "paving", "street running", "green", "farm land", "lots", "buildings", "packing", "handing over", "putting in place"};
        struct Slow { double ms, at; int did[3]; long tris; }; std::vector<Slow> all; s.world.dir = a[2] < 0 ? -1 : 1; world_update(s.world, a[0], 0); double sum[19] = {0}, most[19] = {0}; int n[19] = {0}, frames = 0, over[3] = {0, 0, 0}; double upMost = 0, upAt = 0;
        for (double q = a[0]; a[2] < 0 ? q > a[1] : q < a[1]; q += a[2] / 60, frames++) {
            WORLD_DID[0] = -2; const double b0 = soft_bytes_handed(); timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); world_update(s.world, q, 1); clock_gettime(CLOCK_MONOTONIC, &t1); const double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) * 1e-6;
            const double up = soft_bytes_handed() - b0; if (up > upMost) { upMost = up; upAt = q; }
            const int k = WORLD_DID[0] == -2 ? 17 : WORLD_DID[0] == -1 ? 16 : WORLD_DID[0] == -3 ? 18 : WORLD_DID[1]; sum[k] += ms; most[k] = fmax(most[k], ms); n[k]++; over[0] += ms > 4; over[1] += ms > 8; over[2] += ms > 16; all.push_back({ms, q, {WORLD_DID[0], WORLD_DID[1], WORLD_DID[2]}, 0});
        }
        std::sort(all.begin(), all.end(), [](const Slow& x, const Slow& y) { return x.ms > y.ms; });
        printf("%d frames; over 4 ms %d, over 8 ms %d, over 16 ms %d; the most mesh handed over in one %.1f MB (%.2f mi)\n", frames, over[0], over[1], over[2], upMost / 1048576, upAt / 1609.344);
        for (int k = 0; k < 19; k++) if (n[k]) printf("  %-16s %5d frames, %6.2f ms each, the longest %6.1f\n", k == 18 ? "a street ready" : k == 17 ? "nothing built" : k == 16 ? "far ground" : STEP[k], n[k], sum[k] / n[k], most[k]);
        for (size_t i = 0; i < all.size() && (i < 24 || all[i].ms > 5); i++) { const Slow& x = all[i]; if (x.did[0] == -1) printf("  %6.1f ms at %.2f mi: far tile %d,%d\n", x.ms, x.at / 1609.344, x.did[1], x.did[2]); else if (x.did[0] == -3) { const float* q = s.world.scene->rpts + s.world.scene->roads[x.did[1]].first * 2; printf("  %6.1f ms at %.2f mi: street %d made ready (%d points, from %.0f, %.0f)\n", x.ms, x.at / 1609.344, x.did[1], x.did[2], q[0], q[1]); } else if (x.did[0] >= 0) printf("  %6.1f ms at %.2f mi: section %d (%.2f mi) %s, share %d\n", x.ms, x.at / 1609.344, x.did[0], x.did[0] * SECTION_LEN / 1609.344, STEP[x.did[1]], x.did[2]); }
        return 0;
    }
    if (getenv("FLYCOST")) {     /* the free camera flown in a straight line, for what the world costs as the eye moves: FLYCOST="s0,lat0,s1,lat1,h,speed"
                                    (from lat0 metres right of the track at s0 to lat1 right of it at s1, h over the ground, at speed m/s; 30 frames
                                    a second). Reports the sections built and the bands of buildings modelled in full on the way (world_eye),
                                    the longest of each, the most triangles a frame, the most mesh held, and whether every mesh made is accounted for. */
        double a[6]; if (sscanf(getenv("FLYCOST"), "%lf,%lf,%lf,%lf,%lf,%lf", a, a + 1, a + 2, a + 3, a + 4, a + 5) != 6) return 1;
        auto since = [](const timespec& t0) { timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1); return (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) * 1e-6; };
        sim_other_trains(true);
        sim_free_camera(a[0], 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy()));
        const RouteData& rd = *s.world.route;
        auto at = [&](double u) { const double ss = a[0] + (a[2] - a[0]) * u, lat = a[1] + (a[3] - a[1]) * u; const Frame f = route_frame(rd, m_clamp(ss, 0, route_length(rd))); V3 e = f.p + f.r * lat; e.y = m_max(world_ground(rd, e.x, e.z), LAKE_SURFACE) + a[4]; return e; };
        const V3 e0 = at(0), e1 = at(1); const double dist = length(e1 - e0), dt = 1.0 / 30; V3 dir = e1 - e0; dir.y = 0; dir = normalize(dir);
        s.freeEye = e0; s.freeFwd = dir; s.freePitch = -0.1; s.freeVel = V3{0, 0, 0};
        sim_step(0.001); world_update(s.world, s.freeS, 0); world_eye(s.world, s.freeEye, 0); world_rails_eye(s.world, s.freeEye, 0);
        const int base = soft_live_meshes() - sim_mesh_count();
        int frames = 0, bands = 0, sections = 0, leaks = 0; double eyeMax = 0, eyeSum = 0, stepMax = 0, mb = 0; long trisMax = 0;
        for (double d = 0; d <= dist; d += a[5] * dt, frames++) {
            s.freeEye = at(d / m_max(dist, 1e-6)); s.freeVel = V3{0, 0, 0};
            timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
            const int nb = world_eye(s.world, s.freeEye, 1); const double te = since(t0);
            if (nb) { bands += nb; eyeMax = m_max(eyeMax, te); eyeSum += te; }
            const int before = s.world.buildsTotal; clock_gettime(CLOCK_MONOTONIC, &t0); sim_step(dt); stepMax = m_max(stepMax, since(t0)); sections += s.world.buildsTotal - before;
            if (soft_live_meshes() != base + sim_mesh_count()) leaks++;
            mb = m_max(mb, soft_live_bytes() / 1048576.0);
            if (frames % 15 == 0) { sim_draw(W, H); if (soft_triangles_sent() > trisMax) trisMax = soft_triangles_sent(); }
        }
        printf("flown %.0f m in %d frames at %.0f m/s: %d sections built (the longest step %.0f ms), %d bands of buildings modelled in full (%.1f ms each, the longest %.1f ms); at most %ld triangles a frame and %.1f MB of mesh held; frames with a mesh unaccounted for: %d\n",
               dist, frames, a[5], sections, stepMax, bands, eyeSum / m_max(bands, 1), eyeMax, trisMax, mb, leaks);
        sim_free_camera_off();
        return 0;
    }
    if (getenv("SPOTF") || getenv("SPOTFW")) {       /* views from the free camera itself, as the page's Free camera has it (no train of the player's, the world loaded
                                    about the camera): "name,s,lat,h,lookS,lookLat,lookH;..." The eye lat metres to the right of the track at s
                                    and h over the ground there; it looks at the point lookLat to the right of the track at lookS, lookH over the
                                    ground. SPOTS_HOUR, SPOTS_DOY as for the others; SPOTS_AI: the timetable's trains run. SPOTF_PLAIN: the buildings
                                    away from the line as a train sees them, not modelled in full where the eye is near (World::roam off).
                                    SPOTFW="name,x,z,h,lookX,lookZ,lookH;...": the same by places in the world (metres east and south of its origin). */
        const bool byWorld = getenv("SPOTFW") != nullptr; const char* q = byWorld ? getenv("SPOTFW") : getenv("SPOTF");
        while (*q) {
            char name[64]; double v[6]; int used = 0;
            if (sscanf(q, "%63[^,],%lf,%lf,%lf,%lf,%lf,%lf%n", name, v, v + 1, v + 2, v + 3, v + 4, v + 5, &used) < 7) break;
            sim_other_trains(getenv("SPOTS_AI") != nullptr);
            const RouteData& rd = *s.world.route; double s0 = v[0], l0 = 0; if (byWorld) route_locate(rd, v[0], v[1], s0, l0);
            sim_free_camera(m_clamp(s0, 0, route_length(rd)), 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy()));
            auto at = [&](double ss, double lat, double h) { const Frame f = route_frame(rd, m_clamp(ss, 0, route_length(rd))); V3 e = byWorld ? V3{ss, 0, lat} : f.p + f.r * lat; e.y = m_max(world_ground(rd, e.x, e.z), LAKE_SURFACE) + h; return e; };
            const V3 e = at(v[0], v[1], v[2]), d = at(v[3], v[4], v[5]) - e; const double hl = m_sqrt(d.x * d.x + d.z * d.z);
            if (hl < 1e-6) { fprintf(stderr, "%s: the eye and the point it looks at are on one vertical line\n", name); return 1; }
            double pitch = 0; { const double want = d.y / hl; double lo = -1.5, hi = 1.5; for (int k = 0; k < 50; k++) { pitch = (lo + hi) / 2; if (m_tan(pitch) < want) lo = pitch; else hi = pitch; } }      /* (its angle up, by halving: the simulator has no arc tangent) */
            s.freeEye = e; s.freeFwd = V3{d.x / hl, 0, d.z / hl}; s.freePitch = pitch; s.freeVel = V3{0, 0, 0};
            if (getenv("SPOTF_PLAIN")) world_roam(s.world, false);      /* (the buildings away from the line left as a train sees them) */
            sim_step(0.001); world_update(s.world, s.freeS, 0); world_eye(s.world, s.freeEye, 0); world_rails_eye(s.world, s.freeEye, 0);
            sim_step(0.001); sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, name);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s  (%ld draws, %ld triangles, %d sections)\n", path, soft_draw_calls(), soft_triangles_sent(), s.world.loadedCount);
            q += used; if (*q == ';') q++;
        }
        sim_free_camera_off();
        return 0;
    }
    { extern bool TRAFFIC_RIGID; if (getenv("SEMI_RIGID")) TRAFFIC_RIGID = true; }      /* a semi's trailer straight behind its tractor, as it was up to 0.2.64 */
    if (getenv("SEMIBENDS")) {   /* the bends of the main streets, where the tractors and semi-trailers run: SEMIBENDS=degrees[,s0,s1]. Each street's sharpest
                                    (the most it turns one way within 30 m of its length, if that is at least `degrees`): the street, the point the turn is
                                    counted from and to, where that is (world; along the line and out from it), the turn there, the sharpest single point's
                                    turn and whether the heading is eased round it (a point of more than about 72 degrees is not), the street's class. */
        double least = 45, a0 = -1e9, a1 = 1e9; sscanf(getenv("SEMIBENDS"), "%lf,%lf,%lf", &least, &a0, &a1);
        const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; int n = 0;
        for (int i = 0; i < sc.npaths; i++) {
            const ScenePath& sp = sc.paths[i]; if (sp.kind > 1 || sp.n < 3) continue;
            const float* q = sc.ppts + sp.first * 3;
            auto turn = [&](int k) { double ax = q[k * 3] - q[k * 3 - 3], az = q[k * 3 + 1] - q[k * 3 - 2], bx = q[k * 3 + 3] - q[k * 3], bz = q[k * 3 + 4] - q[k * 3 + 1]; return atan2(ax * bz - az * bx, ax * bx + az * bz) * 180 / PI; };
            double best = 0, bestOne = 0; int bk = -1, be = -1;
            for (int k = 1; k + 1 < sp.n; k++) {
                double sum = 0, run = 0, one = 0; int e = k;
                for (int j = k; j + 1 < sp.n; j++) {
                    if (j > k) run += hypot(q[j * 3] - q[j * 3 - 3], q[j * 3 + 1] - q[j * 3 - 2]);
                    if (run > 30) break;
                    sum += turn(j); e = j; if (fabs(turn(j)) > fabs(one)) one = turn(j);
                }
                if (fabs(sum) > fabs(best)) { best = sum; bk = k; be = e; bestOne = one; }
            }
            if (bk < 0 || fabs(best) < least) continue;
            double cs, cl; route_locate(rd, q[bk * 3], q[bk * 3 + 1], cs, cl); if (cs < a0 || cs > a1) continue;
            double before = hypot(q[bk * 3] - q[bk * 3 - 3], q[bk * 3 + 1] - q[bk * 3 - 2]), after = hypot(q[be * 3 + 3] - q[be * 3], q[be * 3 + 4] - q[be * 3 + 1]);
            printf("street %4d  points %3d to %3d of %3d  at (%.0f, %.0f)  s %.0f  out %+.0f  turns %+6.1f deg  sharpest point %+6.1f deg (%s)  pieces %.0f m before, %.0f m after  class %d  built up %d\n",
                   i, bk, be, sp.n, q[bk * 3], q[bk * 3 + 1], cs, cl, best, bestOne, fabs(bestOne) < 72 ? "eased" : "at a jump", before, after, sp.kind, sp.density); n++;
        }
        printf("%d streets\n", n);
        return 0;
    }
    if (getenv("SEMIPIC")) {     /* a tractor and semi-trailer put by itself on a street and followed round a bend: SEMIPIC=hour,street,point,dir[,height[,ahead]]
                                    (dir 1 the way the street's points run, -1 against them; the eye `height` over the point, or over a place `ahead` metres
                                    beyond it along the first piece after it; SEMIPIC_EYE="east,up,south[,look up]": the eye from the place looked at
                                    instead, for a view from the street). From 45 m before the point to 70 m beyond: every 2 m (SEMIPIC_EVERY: another
                                    step) its speed, its heading, the angle at its coupling and how far its middle has moved to its right; then the most
                                    the coupling bent, and how far the trailer's axles ran from the line the vehicle's middle took. Pictures (semi_<n>.png)
                                    as its middle passes the places SEMIPIC_AT="-10,-2,6,14" (metres beyond the point). SEMI_RIGID: the trailer rigid with
                                    the tractor, as it was. */
        double hour = 10, pf = 0, vf = 1, df = 1, hgt = 30, ahead = 0; sscanf(getenv("SEMIPIC"), "%lf,%lf,%lf,%lf,%lf,%lf", &hour, &pf, &vf, &df, &hgt, &ahead);
        sim_other_trains(false);
        sim_configure(0, 3, 1950, 157, hour * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        const int pi = (int)pf, vk = (int)vf, dd = df < 0 ? -1 : 1; if (pi < 0 || pi >= sc.npaths || vk < 1 || vk + 1 >= sc.paths[pi].n) return 1;
        const ScenePath& sp = sc.paths[pi]; const float* q = sc.ppts + sp.first * 3;
        double dv = 0, len = 0; for (int k = 1; k < sp.n; k++) { len += hypot(q[k * 3] - q[k * 3 - 3], q[k * 3 + 1] - q[k * 3 - 2]); if (k == vk) dv = len; }
        V3 C = {q[vk * 3], 0, q[vk * 3 + 1]}, nx = normalize(V3{(double)q[(vk + dd) * 3] - q[vk * 3], 0, (double)q[(vk + dd) * 3 + 1] - q[vk * 3 + 1]});
        C = C + nx * ahead; C.y = world_ground(rd, C.x, C.z);
        double ss, ll; route_locate(rd, C.x, C.z, ss, ll); if (ss > route_length(rd)) ss = route_length(rd);
        s.train.s = ss - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, ss, 0); world_update(s.world, s.train.s, 0); world_update(s.world, ss, 0);
        for (int k = 0; k < 20; k++) { sim_step(0.05); s.train.s = ss - 400; s.train.v = 0; }
        const int car = traffic_tool_semi(*s.traffic, pi, dd, dv - dd * 45);
        s.camWorld = true; s.camEye = C + V3{1.5, hgt, 2.5}; s.camLook = C;
        if (const char* e = getenv("SEMIPIC_EYE")) { double ev[4] = {1.5, hgt, 2.5, 0}; sscanf(e, "%lf,%lf,%lf,%lf", ev, ev + 1, ev + 2, ev + 3); s.camLook = C + V3{0, ev[3], 0}; s.camEye = C + V3{ev[0], ev[1], ev[2]}; }
        double ats[16] = {-10, -2, 6, 14}; int nat = 4;
        if (const char* a = getenv("SEMIPIC_AT")) { nat = 0; while (*a && nat < 16) { ats[nat++] = atof(a); while (*a && *a != ',') a++; if (*a) a++; } }
        double most = 0, mostAt = 0, next = -44; int ia = 0;
        static V3 mid[6000], axle[6000]; int nm = 0;      /* where its middle went, and the middle of the trailer's axles (8.55 m behind the kingpin) */
        printf("street %d (class %d) point %d at (%.0f, %.0f), s %.0f, %+.0f out from the track; the semi is vehicle %d\n", pi, sp.kind, vk, q[vk * 3], q[vk * 3 + 1], ss, ll, car);
        for (double tt = 0; tt < 150; tt += 1.0 / 30) {
            sim_step(1.0 / 30); s.train.s = ss - 400; s.train.v = 0;
            double st[18]; traffic_car_state(*s.traffic, car, s.clock, st); const double off = (st[1] - dv) * dd;
            V3 fw, p = traffic_car(*s.traffic, sc, car, fw); Placement tp; traffic_trailer(*s.traffic, car, p, fw, false, tp); const V3 way = tp.z * -1.0;
            const double ang = atan2(fw.x * way.z - fw.z * way.x, fw.x * way.x + fw.z * way.z) * 180 / PI;
            if (off > 70 || off < -60) break;                /* (off the end of its street, and round again) */
            if (fabs(ang) > fabs(most)) { most = ang; mostAt = off; }
            static V3 was; static double slid = 0; if (nm) slid += (p.x - was.x) * -fw.z + (p.z - was.z) * fw.x;      /* how far its middle has gone to its right since the last line */
            was = p;
            if (off >= next) { printf("  %+6.1f m  %4.1f m/s  heading %+7.1f  coupling %+6.1f deg  sideways %+5.2f m\n", off, traffic_car_speed(*s.traffic, car), atan2(fw.x, -fw.z) * 180 / PI, ang, slid); slid = 0; next += getenv("SEMIPIC_EVERY") ? atof(getenv("SEMIPIC_EVERY")) : 2; }
            if (ia < nat && off >= ats[ia]) {
                sim_draw(W, H);
                char path[512]; snprintf(path, sizeof path, "%s/semi_%d.png", dir, ia);
                if (!png_write(path, soft_pixels(), W, H)) return 1;
                printf("%s: %+.1f m beyond the point, coupling %+.1f deg\n", path, off, ang); ia++;
            }
            if (nm < 6000) { mid[nm] = p; axle[nm++] = tp.o - way * 8.55; }
        }
        printf("the most at the coupling: %+.1f deg, %.1f m beyond the point\n", most, mostAt);
        double in = 0, out = 0;                           /* how far the trailer's axles ran from the line the vehicle's middle took: to its right, to its left */
        for (int i = 0; i < nm; i++) {
            double best = 1e30, side = 0; bool behind = false;      /* (behind: it has not yet come to where the line begins) */
            for (int j = 0; j + 1 < nm; j++) {
                const V3 a = mid[j], d = mid[j + 1] - a; const double l2 = d.x * d.x + d.z * d.z; if (l2 < 1e-8) continue;
                const double u = m_clamp(((axle[i].x - a.x) * d.x + (axle[i].z - a.z) * d.z) / l2, 0.0, 1.0), ex = axle[i].x - a.x - d.x * u, ez = axle[i].z - a.z - d.z * u, e2 = ex * ex + ez * ez;
                if (e2 < best) { best = e2; side = d.z * ex - d.x * ez; behind = u <= 0 && (axle[i].x - mid[0].x) * (mid[1].x - mid[0].x) + (axle[i].z - mid[0].z) * (mid[1].z - mid[0].z) < 0; }
            }
            if (best > 1e29 || behind) continue;
            const double e = sqrt(best) * (side < 0 ? 1 : -1);      /* (to the right of its way: positive) */
            if (e > in) in = e;
            if (e < out) out = e;
        }
        printf("the trailer's axles ran at most %.2f m to the right and %.2f m to the left of the line the vehicle's middle took\n", in, -out);
        return 0;
    }
    if (getenv("VEHLIST")) {     /* the road vehicles' kinds and their paints, with the triangles of each: its body (a semi's tractor and its trailer), its firm's name in
                                    strokes and as bands */
        sim_other_trains(false); sim_configure(0, 3, 1950, 157, 10 * 3600, 1);
        for (int k = 5; k < traffic_kinds(); k++) {
            const int np = traffic_paints(k);
            if (!np) { printf("%-26s %4ld triangles\n", traffic_kind_name(k), traffic_tool_triangles(*s.traffic, k, 0, 0)); continue; }
            for (int j = 0; j < np; j++) {
                const long body = traffic_tool_triangles(*s.traffic, k, j, 0), tr = traffic_tool_triangles(*s.traffic, k, j, 3);
                printf("%-26s %4ld triangles%s  name: %3ld in strokes, %ld in bands   paint %d: %s\n", traffic_kind_name(k), body + tr, tr ? " with its trailer" : "", traffic_tool_triangles(*s.traffic, k, j, 1), traffic_tool_triangles(*s.traffic, k, j, 2), j, traffic_paint_name(k, j));
            }
        }
        return 0;
    }
    if (getenv("VEHSTREETS")) {  /* straight stretches of the streets that carry traffic, to stand vehicles on (VEHROW): VEHSTREETS=metres[,class,most built up]: each street's
                                    longest run of points off bridges that keeps within a degree of one heading, if it is that long: the street, the run's first point, how
                                    far along the street that is, where (x, z; along our line, out from it), its class and how built up it is */
        double least = 300, cls = 1, dens = 40; sscanf(getenv("VEHSTREETS"), "%lf,%lf,%lf", &least, &cls, &dens);
        sim_other_trains(false); sim_configure(0, 3, 1950, 157, 10 * 3600, 1); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        for (int i = 0; i < sc.npaths; i++) {
            const ScenePath& sp = sc.paths[i]; const float* q = sc.ppts + sp.first * 3; if (sp.kind > cls || sp.density > dens) continue;
            double best = 0, bd = 0, d = 0; int bk = 0;
            for (int a = 0; a + 1 < sp.n; a++) {
                double len = 0, hx = q[a * 3 + 3] - q[a * 3], hz = q[a * 3 + 4] - q[a * 3 + 1]; const double hl = hypot(hx, hz); int b = a;
                if (hl > 0.5 && q[a * 3 + 2] < 0.5) for (; b + 1 < sp.n; b++) {
                    const double ex = q[b * 3 + 3] - q[b * 3], ez = q[b * 3 + 4] - q[b * 3 + 1], el = hypot(ex, ez);
                    if (q[b * 3 + 5] > 0.5 || (el > 0.5 && fabs(ex * hz - ez * hx) / (el * hl) > 0.0175) || ex * hx + ez * hz < 0) break;
                    len += el;
                }
                if (len > best) { best = len; bk = a; bd = d; }
                d += hl;
            }
            if (best < least) continue;
            double ss, ll; route_locate(rd, q[bk * 3], q[bk * 3 + 1], ss, ll);
            printf("street %4d  point %3d  %6.0f m along it  straight for %5.0f m  at (%.0f, %.0f), %.2f mi, %+.0f m out  class %d  built up %d\n", i, bk, bd, best, q[bk * 3], q[bk * 3 + 1], ss / 1609.344, ll, sp.kind, sp.density);
        }
        return 0;
    }
    if (getenv("VEHFIND")) {     /* where vehicles of a kind are out at an hour: VEHFIND=hour,kind[,s0,s1,weekday seconds run]: each one's number, paint, place (x, z), how far
                                    along our line and out from it, its speed, the class of its street. The train stands at s0. */
        double hour = 10, kind = 12, a0 = 30000, a1 = 40000, run = 20; sscanf(getenv("VEHFIND"), "%lf,%lf,%lf,%lf,%lf", &hour, &kind, &a0, &a1, &run);
        sim_other_trains(false); sim_configure(0, 3, 1950, spots_doy(), hour * 3600, spots_dst(spots_doy())); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        s.train.s = a0; world_update(s.world, s.train.s, 0);
        for (double tt = 0; tt < run; tt += 0.1) { sim_step(0.1); s.train.s = a0; s.train.v = 0; }
        int n = 0, out[32] = {0};
        for (int i = 0; i < traffic_count(*s.traffic); i++) {
            if (!traffic_active(*s.traffic, i)) continue;
            int paint; const int k = traffic_car_kind(*s.traffic, i, &paint); if (k >= 0 && k < 32) out[k]++;
            if (kind < 0 ? !(k >= 12 || (k == 7 && paint > 0)) : k != (int)kind) continue;      /* (kind -1: every vehicle of the kinds with paints, but the plain semis) */
            V3 fw, p = traffic_car(*s.traffic, sc, i, fw); double cs, cl; route_locate(rd, p.x, p.z, cs, cl); if (cs < a0 || cs > a1) continue;
            double st[18]; traffic_car_state(*s.traffic, i, s.clock, st);
            printf("  %s %5d  paint %d (%s)  at (%.1f, %.1f)  %.2f mi (s %.0f) %+.0f m out  %.1f m/s  facing (%.2f, %.2f)  street %d class %.0f\n", traffic_kind_name(k), i, paint, traffic_paint_name(k, paint), p.x, p.z, cs / 1609.344, cs, cl, traffic_car_speed(*s.traffic, i), fw.x, fw.z, (int)st[0], st[13]); n++;
        }
        printf("%d of that kind between s %.0f and %.0f; out on the whole line at %.1f h:", n, a0, a1, hour);
        { int sedans = 0, all = 0; for (int k = 0; k < traffic_kinds(); k++) { all += out[k]; if (k < 6) sedans += out[k]; } printf(" %d vehicles: %d sedans", all, sedans); for (int k = 6; k < traffic_kinds(); k++) printf(", %d %s", out[k], traffic_kind_name(k)); printf("\n"); }
        return 0;
    }
    if (getenv("VEHROW")) {      /* road vehicles standing in a row on a street, pictured: VEHROW="hour,street,d,dir,gap;kind:paint,kind:paint,..." The first stands d metres
                                    along the street facing dir (1: up it), the others behind it, `gap` metres between one and the next; the street's own traffic is taken
                                    off. VEHCAM="name[@k],ahead,right,up,lookAhead,lookRight,lookUp[,fov];...": a picture each (veh_<name>.png), the eye and the point it looks at
                                    given from the middle of the row (or of its vehicle k) on the road: metres ahead of it the way the vehicles face, to their right, and
                                    up. VEHBEACON=k: the picture is taken with vehicle k's flashing lamp lit. */
        double hour = 11, pf = 0, d0 = 0, df = 1, gap = 2.0; const char* list = strchr(getenv("VEHROW"), ';');
        if (sscanf(getenv("VEHROW"), "%lf,%lf,%lf,%lf,%lf", &hour, &pf, &d0, &df, &gap) < 4 || !list) { fprintf(stderr, "VEHROW=hour,street,d,dir,gap;kind:paint,...\n"); return 1; }
        sim_other_trains(false); sim_configure(0, 3, 1950, spots_doy(), hour * 3600, spots_dst(spots_doy())); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
        int car[64], nc = 0; double d = d0, lastHalf = 0;
        for (const char* q = list + 1; *q && nc < 64;) {
            int kind = 0, paint = 0, used = 0; if (sscanf(q, "%d:%d%n", &kind, &paint, &used) < 2) break;
            const double half = traffic_kind_half(kind); if (nc) d -= (int)df * (lastHalf + half + gap);
            car[nc] = traffic_tool_stand(*s.traffic, (int)pf, (int)df, d, kind, paint, nc == 0); lastHalf = half;
            if (car[nc] < 0) { fprintf(stderr, "street %d has no more slots (%d stand)\n", (int)pf, nc); break; }
            nc++; q += used; if (*q == ',') q++;
        }
        if (!nc) return 1;
        V3 f0, p0 = traffic_car(*s.traffic, sc, car[0], f0), f1, p1 = traffic_car(*s.traffic, sc, car[nc - 1], f1); double ss, ll; route_locate(rd, p0.x, p0.z, ss, ll); if (ss > route_length(rd)) ss = route_length(rd);
        s.train.s = ss - 400; s.train.v = 0; s.train.lever = -1;
        world_update(s.world, ss, 0); world_update(s.world, s.train.s, 0); world_update(s.world, ss, 0);
        for (int k = 0; k < 20; k++) { sim_step(0.05); s.train.s = ss - 400; s.train.v = 0; }
        if (getenv("VEHBEACON")) { const int b = atoi(getenv("VEHBEACON")); for (int tries = 0; b >= 0 && b < nc && tries < 60 && !traffic_beacon(*s.traffic, car[b], s.clock); tries++) { sim_step(0.02); s.train.s = ss - 400; s.train.v = 0; } }
        printf("%d vehicles on street %d from (%.1f, %.1f) to (%.1f, %.1f), %.2f mi, %+.0f m out, facing (%.2f, %.2f)\n", nc, (int)pf, p0.x, p0.z, p1.x, p1.z, ss / 1609.344, ll, f0.x, f0.z);
        const char* q = getenv("VEHCAM"); if (!q) q = "side,0,14,2.2,0,0,1.2";
        while (*q) {
            char name[64]; double v[7] = {0, 0, 0, 0, 0, 0, 0}; int used = 0;
            if (sscanf(q, "%63[^,],%lf,%lf,%lf,%lf,%lf,%lf%n", name, v, v + 1, v + 2, v + 3, v + 4, v + 5, &used) < 7) break;
            q += used; if (*q == ',') { int u2 = 0; sscanf(q, ",%lf%n", v + 6, &u2); q += u2; }
            int at = -1; if (char* a = strchr(name, '@')) { at = atoi(a + 1); *a = 0; }
            V3 fw, O = at >= 0 && at < nc ? traffic_car(*s.traffic, sc, car[at], fw) : (p0 + p1) * 0.5; if (at < 0 || at >= nc) fw = f0;
            fw.y = 0; fw = normalize(fw); const V3 rt = normalize(cross(fw, V3{0, 1, 0})), up = {0, 1, 0};
            s.camWorld = true; s.fovTool = v[6]; s.camEye = O + fw * v[0] + rt * v[1] + up * v[2]; s.camLook = O + fw * v[3] + rt * v[4] + up * v[5];
            sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/veh_%s.png", dir, name);
            if (!png_write(path, soft_pixels(), W, H)) return 1;
            printf("%s  (%ld triangles)\n", path, soft_triangles_drawn());
            if (*q == ';') q++;
        }
        s.camWorld = false; s.fovTool = 0;
        return 0;
    }
    if (getenv("SMOKELIST")) {       /* every stack that smokes (src/smoke.h): its landmark, its mouth's height over the ground, its radius, its kind; and the wind at both ends of the line through the year */
        static const char* const KIND[SMOKE_KINDS] = {"nothing", "works", "power", "flue", "jack", "boiler", "house"};
        auto KITNAME = [](int b) { const SkyModel* m = skyline_model(b); static char t[64]; if (m && m->kind >= MODEL_KIT) return KIT_NAMES[m->kind - MODEL_KIT]; snprintf(t, sizeof t, "landmark %d", b); return (const char*)t; };
        for (int i = 0, b, k; i < smoke_stacks(); i++) { V3 m; double r; smoke_stack(i, &b, &m, &r, &k); printf("stack %3d  %-60.60s %6.1f m  r %.2f  %s\n", i, KITNAME(b), m.y, r, KIND[k]); }
        for (int d = 1; d < 366; d += 7) { const Wind c = smoke_wind(0, 1950, d, 14 * 3600), w = smoke_wind(1, 1950, d, 14 * 3600); printf("day %3d  Chicago from %3.0f at %.1f m/s   Milwaukee from %3.0f at %.1f m/s\n", d, c.from, c.speed, w.from, w.speed); }
        return 0;
    }
    if (getenv("SMOKECOST")) {       /* SMOKECOST=step[,from,to]: what the smoke costs a frame, from the track every so many metres (from one mile to another) and all round: the puffs drawn and the time they take to make, the dearest places first (QUALITY=0..3) */
        double step = 50, from = 0, to = 1e6; sscanf(getenv("SMOKECOST"), "%lf,%lf,%lf", &step, &from, &to); step = m_max(50, step); struct Cost { double s, ms; int puffs, turn; }; static Cost top[8]; int nt = 0; double sum = 0, puffs = 0; long views = 0; int thin = 0;
        auto clock = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; };
        const int ROOM = 40000; static GpuVertex room[ROOM * SMOKE_PUFF_V]; sim_configure(0, 3, 1950, spots_doy(), 10 * 3600, spots_dst(spots_doy())); s.camera = CAM_CAB; sim_step(0.001); sim_draw(W, H); const Quality& Q = quality();
        for (double at = from * 1609.344; at < m_min(to * 1609.344, route_length(*s.world.route)); at += step) {
            const Frame fr = route_frame(*s.world.route, at);
            for (int turn = 0; turn < 12; turn++) {
                const double a = turn * PI / 6; SmokeFrame f = {}; f.eye = fr.p + V3{0, 3.3, 0}; f.u = {0, 1, 0}; f.b = {-m_sin(a), 0, m_cos(a)}; f.r = {m_cos(a), 0, m_sin(a)}; f.tanH = 0.5; f.tanW = 0.5 * 16 / 9; f.light = s.light; f.lightDir = s.lightDir; f.wind = sim_wind(f.eye);
                f.time = s.time; f.day = s.dayOfYear; f.weekday = 3; f.clock = s.clock; f.reach = Q.smokeReach; f.share = Q.smokeShare; f.most = 1 << 20;
                const double t0 = clock(); int n = 0; for (int k = 0; k < 3; k++) n = smoke_fill(f, s.skyPos, s.nsky, room, ROOM, nullptr, nullptr); const double ms = (clock() - t0) / 3;
                views++; sum += ms; puffs += n; thin += n > Q.smokePuffs * 0.6; int j = nt < 8 ? nt++ : 8; while (j > 0 && top[j - 1].puffs < n) { if (j < 8) top[j] = top[j - 1]; j--; } if (j < 8) top[j] = {at, ms, n, turn * 30};
            }
        }
        printf("%s: %ld views: %.2f ms and %.0f puffs on the average; in %d of them the far smoke is thinned (at most %d puffs)\n", Q.name, views, sum / views, puffs / views, thin, Q.smokePuffs);
        for (int k = 0; k < nt; k++) printf("  %.2f mi, looking %d: %d puffs, %.2f ms, %d triangles, %.0f kB\n", top[k].s / 1609.344, top[k].turn, top[k].puffs, top[k].ms, top[k].puffs * SMOKE_PUFF_I / 3, top[k].puffs * SMOKE_PUFF_V * sizeof(GpuVertex) / 1024.0);
        return 0;
    }
    if (getenv("SMOKEEVEN")) {       /* SMOKEEVEN="from,to[,mph[,side,up]]": does any smoke go out or jump? The eye goes along the track from one mile to the other (so far to the side of it and so high over it), 30 frames a second, the
                                        picture turned eight ways, and once more turning by 40 degrees a second. How much of the picture the smoke covers is worked out from the puffs that are given, on a grid of 32 by 18 rays, and every
                                        change from one frame to the next of more than a hundredth of the picture is told; and so is every puff left out that a wider picture shows to be in it. OLD=1500: only so many, the farthest first (until 0.3.42) */
        double from = 0, to = 1, mph = 60, side = 0, up = 3.3; sscanf(getenv("SMOKEEVEN"), "%lf,%lf,%lf,%lf,%lf", &from, &to, &mph, &side, &up); from *= 1609.344; to *= 1609.344; const double v = mph * 0.44704; const RouteData& rd = *s.world.route; const int old = getenv("OLD") ? atoi(getenv("OLD")) : 0;
        const int ROOM = 40000, GX = 32, GY = 18; static GpuVertex room[ROOM * SMOKE_PUFF_V], wide[ROOM * SMOKE_PUFF_V]; static SmokeRun run[SMOKE_RUNS]; long frames = 0, lost = 0, jumps = 0, over = 0; double most = 0, worst = 0;
        sim_configure(0, 3, 1950, spots_doy(), 10 * 3600, spots_dst(spots_doy())); s.camera = CAM_CAB; sim_step(0.001); sim_draw(W, H); const Quality& Q = quality();
        for (int way = 0; way < 16; way++) {
            const double T = (to - from) / v; int nr = 0; double was = 0;
            for (long i = 0; i / 30.0 < T; i++, frames++) {
                const double t = i / 30.0, a = (way & 7) * PI / 4 + (way >> 3) * t * 40 * PI / 180; const Frame fr = route_frame(rd, from + v * t); const V3 back = normalize(V3{-fr.t.x, 0, -fr.t.z});
                SmokeFrame f = {}; f.eye = fr.p + fr.r * side + V3{0, up, 0}; f.u = {0, 1, 0}; f.b = normalize(V3{back.x * m_cos(a) - back.z * m_sin(a), 0, back.x * m_sin(a) + back.z * m_cos(a)}); f.r = cross(f.u, f.b); f.tanH = 0.5; f.tanW = 0.5 * 16 / 9; f.light = s.light; f.lightDir = s.lightDir; f.wind = sim_wind(f.eye);
                f.time = 500 + t; f.day = s.dayOfYear; f.weekday = 3; f.clock = 10 * 3600; f.reach = Q.smokeReach; f.share = Q.smokeShare; f.most = Q.smokePuffs;
                const int n = smoke_fill(f, s.skyPos, s.nsky, room, ROOM, run, &nr), cut = old && n > old ? old : n; const GpuVertex* const g0 = room + (ROOM - n) * SMOKE_PUFF_V; most = m_max(most, n); over += cut < n;
                struct Disc { double x, y, r, a; }; auto disc = [&](const GpuVertex* g, Disc& d) { const V3 c = {g[0].p[0], g[0].p[1], g[0].p[2]}; const double deep = -dot(c, f.b), R = length(V3{g[9].p[0], g[9].p[1], g[9].p[2]} - c); d = {dot(c, f.r) / deep, dot(c, f.u) / deep, R / deep, g[0].c[3] / 255.0}; };
                auto seen = [&](const Disc& d) { return m_abs(d.x) - d.r < f.tanW && m_abs(d.y) - d.r < f.tanH && d.a > 0.02; };
                static double left[GY][GX]; for (int y = 0; y < GY; y++) for (int x = 0; x < GX; x++) left[y][x] = 1; long here = 0;
                for (int p = 0; p < cut; p++) {
                    Disc d; disc(g0 + p * SMOKE_PUFF_V, d); if (!seen(d)) continue;
                    here++;
                    for (int y = 0; y < GY; y++) for (int x = 0; x < GX; x++) { const double dx = ((x + 0.5) / GX * 2 - 1) * f.tanW - d.x, dy = ((y + 0.5) / GY * 2 - 1) * f.tanH - d.y, q = sqrt(dx * dx + dy * dy) / d.r; if (q < 1) left[y][x] *= 1 - d.a * (q < 0.55 ? 1 - 0.4 * q / 0.55 : 0.6 * (1 - q) / 0.45); }
                }
                double sum = 0; for (int y = 0; y < GY; y++) for (int x = 0; x < GX; x++) sum += 1 - left[y][x]; sum /= GX * GY;
                if (i && fabs(sum - was) > 0.01) { worst = m_max(worst, fabs(sum - was)); if (jumps++ < 12) printf("  %.3f mi, way %d: smoke covers %.3f of the picture, a thirtieth of a second later %.3f (%d puffs)\n", (from + v * t) / 1609.344, way, was, sum, n); }
                was = sum;
                if (i % 6 == 0) { SmokeFrame g2 = f; g2.tanW *= 2.5; g2.tanH *= 2.5; const int nw = smoke_fill(g2, s.skyPos, s.nsky, wide, ROOM, nullptr, nullptr); long all = 0; Disc d; for (int p = 0; p < nw; p++) { disc(wide + (ROOM - nw + p) * SMOKE_PUFF_V, d); all += seen(d); } if (all > here) { if (lost++ < 6) printf("  %.3f mi, way %d: %ld of %ld puffs are left out\n", (from + v * t) / 1609.344, way, all - here, all); } }
            }
        }
        printf("%ld frames: %ld jumps, the largest %.3f of the picture; in %ld of %ld looked at puffs were left out; at most %.0f puffs, over the old limit in %ld\n", frames, jumps, worst, lost, frames / 6, most, over);
        return 0;
    }
    if (getenv("SPOTW")) {       /* views placed in the world: "name,x,z,h,lookX,lookZ,lookH;..." (heights over the ground there) */
        const char* q = getenv("SPOTW");
        while (*q) {
            char name[64]; double v[6]; int used = 0;
            if (sscanf(q, "%63[^,],%lf,%lf,%lf,%lf,%lf,%lf%n", name, v, v + 1, v + 2, v + 3, v + 4, v + 5, &used) < 7) break;
            sim_other_trains(getenv("SPOTS_AI") != nullptr);
            /* SPOTS_PLAYER=s,v: the player's train runs from s at v m/s while SPOTS_RUN lasts (northwards; with CTASOUTH southwards, by Wells and Van Buren Streets) */
            double ps0 = 0, pv0 = 0; const bool mv = getenv("SPOTS_PLAYER") && sscanf(getenv("SPOTS_PLAYER"), "%lf,%lf", &ps0, &pv0) == 2, psouth = getenv("CTASOUTH") != nullptr;
            if (psouth) sim_configure(13, 0, 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy()));
            else sim_configure(0, 3, 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy()));
            const RouteData& rd = *s.world.route; double ss, ll; route_locate(rd, v[0], v[1], ss, ll);
            if (ss > route_length(rd)) ss = route_length(rd);
            s.train.s = mv ? ps0 : ss - 400; if (psouth) s.train.dir = -1; s.camWorld = true;
            s.camEye = V3{v[0], world_ground(rd, v[0], v[1]) + v[2], v[1]}; s.camLook = V3{v[3], world_ground(rd, v[3], v[4]) + v[5], v[4]};
            if (getenv("SPOTW_FREE")) {      /* SPOTW_FREE=1: by the free camera itself, with all that it has about it (what lies near in full, the whole of the other line's city and railway); SPOTS_RUN: after so many seconds */
                const V3 e = s.camEye, to = s.camLook - e; sim_free_camera(ss, 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy())); s.camWorld = false;
                auto put = [&]() { s.freeEye = e; s.freeFwd = normalize(V3{to.x, 0, to.z}); s.freePitch = atan2(to.y, hypot(to.x, to.z)); s.freeVel = V3{0, 0, 0}; };
                put(); sim_step(0.001); for (double tt = 0; tt < (getenv("SPOTS_RUN") ? atof(getenv("SPOTS_RUN")) : 0); tt += 0.1) { sim_step(0.1); put(); }
                put(); world_update(s.world, s.freeS, 0); world_eye(s.world, s.freeEye, 0); world_rails_eye(s.world, s.freeEye, 0); sim_step(0.001); sim_draw(W, H);
                char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, name); if (!spot_png(path, W, H)) return 1;
                printf("%s  (the whole frame %ld triangles in %ld draws; %d sections, %.0f MB of meshes)\n", path, soft_triangles_sent(), soft_draw_calls(), s.world.loadedCount, soft_live_bytes() / 1048576.0);
                sim_free_camera_off(); q += used; if (*q == ';') q++;
                continue;
            }
            world_update(s.world, ss, 0); world_update(s.world, s.train.s, 0); world_update(s.world, ss, 0);
            if (const char* cp = getenv("CNW_PLACE")) {      /* CNW_PLACE="trip,metres[;trip,metres...]": only these trains of the C&NW's are out, each the day's trip of that number with its front so far along its course (CNWPLAN lists them); "+" before the list: the day's own trains run as well */
                const bool also = *cp == '+'; if (also) cp++;
                s.cnw.only = !also; sim_step(0.001); int slot = CNW_MAX_TRAINS - 1;
                for (; *cp && slot >= 0; slot--) { int trip = 0, used2 = 0; double arc = 0; if (sscanf(cp, "%d,%lf%n", &trip, &arc, &used2) < 2) break; cnw_place(s.cnw, slot, trip, spots_doy(), arc); cp += used2; if (*cp == ';') cp++; }
            }
            if (getenv("SPOTS_RUN")) { double keep = s.train.s; for (double tt = 0; tt < atof(getenv("SPOTS_RUN")); tt += 0.1) { sim_step(0.1); s.train.s = mv ? ps0 + (psouth ? -pv0 : pv0) * tt : keep; s.train.v = mv ? pv0 : 0; if (psouth) s.train.dir = -1; } world_update(s.world, ss, 0); world_update(s.world, s.train.s, 0); world_update(s.world, ss, 0); }      /* the other trains run on this long first (with SPOTS_AI) */
            if (getenv("CLIP")) {      /* CLIP=frames,seconds,first (SPOTS, SPOTW): so many pictures, that many seconds apart, name_0000.png and on, the world running between them (first: only from that one on, so that several runs can share the work) */
                int frames = 0, first = 0; double dt = 0.05; sscanf(getenv("CLIP"), "%d,%lf,%d", &frames, &dt, &first); const double at = s.train.s;
                for (int k = 0; k < first + frames; k++) {
                    sim_step(dt); s.train.s = at; s.train.v = 0; if (k < first) continue;
                    sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/%s_%04d.png", dir, name, k); if (!spot_png(path, W, H)) return 1;
                }
                q += used; if (*q == ';') q++;
                continue;
            }
            sim_step(0.001); sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, name);
            if (!spot_png(path, W, H)) return 1;
            printf("%s  (%ld triangles, %d sections; the whole frame %ld triangles in %ld draws, of them other trains %ld in %ld, glass and decals %ld in %ld, glows %ld in %ld)\n", path, soft_triangles_drawn(), s.world.loadedCount, soft_triangles_sent(), soft_draw_calls(), SIM_DRAW_TRIS[8], SIM_DRAW_CALLS[8], SIM_DRAW_TRIS[9], SIM_DRAW_CALLS[9], SIM_DRAW_TRIS[10], SIM_DRAW_CALLS[10]);
            if (getenv("SPOTW_SEMIS")) {      /* SPOTW_SEMIS=metres: the tractors and semi-trailers within that of the eye: where, their heading, speed and coupling's angle */
                const SceneData& sc = *s.world.scene;
                for (int i = 0; i < traffic_count(*s.traffic); i++) {
                    Placement tp; V3 fw, p = traffic_car(*s.traffic, sc, i, fw);
                    if (!traffic_active(*s.traffic, i) || !traffic_trailer(*s.traffic, i, p, fw, false, tp) || hypot(p.x - v[0], p.z - v[1]) > atof(getenv("SPOTW_SEMIS"))) continue;
                    const V3 way = tp.z * -1.0;
                    printf("  semi %d at (%.1f, %.1f)  heading %+.1f deg  %.1f m/s  coupling %+.2f deg\n", i, p.x, p.z, atan2(fw.x, -fw.z) * 180 / PI, traffic_car_speed(*s.traffic, i), atan2(fw.x * way.z - fw.z * way.x, fw.x * way.x + fw.z * way.z) * 180 / PI);
                }
            }
            q += used; if (*q == ';') q++;
        }
        return 0;
    }
    if (getenv("SPOTS")) {       /* free views named at run time: "name,at,camS,camR,camH,lookS,lookR,lookH;..." (the train is hidden by standing it 400 m back unless SPOTS_TRAIN is set) */
        const char* q = getenv("SPOTS");
        while (*q) {
            char name[64]; double v[7]; int used = 0;
            if (sscanf(q, "%63[^,],%lf,%lf,%lf,%lf,%lf,%lf,%lf%n", name, v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, &used) < 8) break;
            sim_other_trains(getenv("SPOTS_AI") != nullptr);
            if (getenv("SPOTS_FREIGHT")) sim_consist_freight(atoi(getenv("SPOTS_FREIGHT")));      /* SPOTS_FREIGHT=run: the player's train is that freight run's (with SPOTS_TRAIN, its front at `at`) */
            if (getenv("SPOTS_COACH")) sim_consist(atoi(getenv("SPOTS_COACH")));      /* SPOTS_COACH=n, SPOTS_CTA=n: a train of n steel coaches, or a CTA train of n cars, in place of the Electroliner */
            if (getenv("SPOTS_CTA")) sim_consist_cta(atoi(getenv("SPOTS_CTA")));
            sim_configure(0, 3, 1950, spots_doy(), (getenv("SPOTS_HOUR") ? atof(getenv("SPOTS_HOUR")) : 10) * 3600, spots_dst(spots_doy()));
            if (getenv("SPOTS_FOLLOW")) {      /* SPOTS_FOLLOW=<train number>: `at` is then measured from the front of that computer-run North Shore train, wherever the hour has it */
                const int no = atoi(getenv("SPOTS_FOLLOW")); bool found = false;
                for (int k = 0; k < NSL_MAX_TRAINS && !found; k++) { const NslTrain& t = s.nsl.trains[k]; if (t.live && t.no == no) { v[0] += t.s; found = true; printf("No. %d: its front at %.0f m (%.2f mi), going %s%s%s\n", no, t.s, t.s / 1609.344, t.dir > 0 ? "north" : "south", t.aside ? ", on a passing track" : "", t.clear ? ", in the clear" : ""); } }
                if (!found) printf("No. %d is not out at that hour\n", no);
            }
            double back = getenv("SPOTS_TRAIN") ? 0 : getenv("SPOTS_BACK") ? atof(getenv("SPOTS_BACK")) : 400;
            s.train.s = v[0] - back; s.camCustom = true; s.camS = v[1] - back; s.camR = v[2]; s.camH = v[3]; s.lookS = v[4] - back; s.lookR = v[5]; s.lookH = v[6]; s.world.high = v[3];
            world_update(s.world, v[0], 0); world_update(s.world, s.train.s, 0); world_update(s.world, v[0], 0);
            if (const char* cp = getenv("CNW_PLACE")) {      /* CNW_PLACE="trip,metres[;trip,metres...]": only these trains of the C&NW's are out, each the day's trip of that number with its front so far along its course (CNWPLAN lists them); "+" before the list: the day's own trains run as well */
                const bool also = *cp == '+'; if (also) cp++;
                s.cnw.only = !also; sim_step(0.001); int slot = CNW_MAX_TRAINS - 1;
                for (; *cp && slot >= 0; slot--) { int trip = 0, used2 = 0; double arc = 0; if (sscanf(cp, "%d,%lf%n", &trip, &arc, &used2) < 2) break; cnw_place(s.cnw, slot, trip, spots_doy(), arc); cp += used2; if (*cp == ';') cp++; }
            }
            if (getenv("SPOTS_RUN")) {      /* (SPOTS_COME="metres,m/s": the train comes up from that far back at that speed and then stands, in place of standing there from the first) */
                double keep = s.train.s, cm = 0, cv = 0; const bool come = getenv("SPOTS_COME") && sscanf(getenv("SPOTS_COME"), "%lf,%lf", &cm, &cv) == 2;
                for (double tt = 0; tt < atof(getenv("SPOTS_RUN")); tt += 0.1) { const double at = come ? fmin(keep, keep - cm + cv * tt) : keep; if (come) { s.train.s = at; s.train.v = at < keep ? cv : 0; } sim_step(0.1); s.train.s = at; s.train.v = at < keep ? cv : 0; }
                s.train.s = keep; s.train.v = 0; world_update(s.world, v[0], 0);
            }
            if (getenv("SPOTS_CAM")) { s.camCustom = false; s.camera = !strcmp(getenv("SPOTS_CAM"), "cab") ? CAM_CAB : CAM_COACH; }      /* SPOTS_CAM=cab|coach: from inside the player's train instead (the spot's own camera figures are then not used) */
            if (getenv("CAB_ENDS")) { s.train.v = 0; s.train.lever = -1; for (int k = atoi(getenv("CAB_ENDS")); k > 0; k--) { sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0); } sim_step(0.001); printf("%s: ends changed, front at %.1f facing %d, on the other direction's track: %d\n", name, s.train.s, s.train.dir, route_wrong ? 1 : 0); }      /* CAB_ENDS=n: the ends changed n times where the train stands, before the picture */
            if (getenv("CAB_LIGHT")) s.cabLight = atoi(getenv("CAB_LIGHT")) != 0;      /* CAB_LIGHT=1: the cab light on (as with CABVIEW) */
            if (getenv("SPOTS_LOOK")) { double yaw = 0, pitch = 0; sscanf(getenv("SPOTS_LOOK"), "%lf,%lf", &yaw, &pitch); sim_look(yaw * 3.14159265 / 180, pitch * 3.14159265 / 180); }      /* SPOTS_LOOK=yaw,pitch: with SPOTS_CAM, the view turned so many degrees right and up */
            if (getenv("CLIP")) {      /* CLIP=frames,seconds,first (SPOTS, SPOTW): so many pictures, that many seconds apart, name_0000.png and on, the world running between them (first: only from that one on, so that several runs can share the work) */
                int frames = 0, first = 0; double dt = 0.05; sscanf(getenv("CLIP"), "%d,%lf,%d", &frames, &dt, &first); const double at = s.train.s;
                for (int k = 0; k < first + frames; k++) {
                    sim_step(dt); s.train.s = at; s.train.v = 0; if (k < first) continue;
                    sim_draw(W, H); char path[512]; snprintf(path, sizeof path, "%s/%s_%04d.png", dir, name, k); if (!spot_png(path, W, H)) return 1;
                }
                q += used; if (*q == ';') q++;
                continue;
            }
            sim_step(0.001); sim_draw(W, H);
            char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, name);
            if (!spot_png(path, W, H)) return 1;
            printf("%s  (%ld triangles, %d sections; the whole frame %ld triangles in %ld draws, of them other trains %ld in %ld, glass and decals %ld in %ld, glows %ld in %ld)\n", path, soft_triangles_drawn(), s.world.loadedCount, soft_triangles_sent(), soft_draw_calls(), SIM_DRAW_TRIS[8], SIM_DRAW_CALLS[8], SIM_DRAW_TRIS[9], SIM_DRAW_CALLS[9], SIM_DRAW_TRIS[10], SIM_DRAW_CALLS[10]);
            if (getenv("LAMPTRIS")) { const int i = (int)(v[0] / SECTION_LEN); const Section& sec = s.world.sections[i]; printf("section %d (s %.0f): lamplight %d + %d triangles; the Electroliner's head glow %d (its halo %d), tail glow %d; the stations' lamplight %d\n", i, v[0], sec.lights.nBlend / 3, sec.lights2.nBlend / 3, s.meshes.headGlow.nBlend / 3, s.meshes.headHalo / 3, s.meshes.tailGlow.nBlend / 3, s.stationLights.nBlend / 3); }      /* LAMPTRIS: how many triangles the lamplight of the section at `at` has (halos and pools), the Electroliner's lamps' glow and the stations' lamplight */
            q += used; if (*q == ';') q++;
        }
        return 0;
    }
    for (const Gp& k : gps) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, 10 * 3600, 1);
        s.train.s = k.at; s.camCustom = true; s.camS = k.camS; s.camR = k.camR; s.camH = k.camH; s.lookS = k.lookS; s.lookR = k.lookR; s.lookH = k.lookH;
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    s.lookR = 0;
    for (const Tw& k : tws) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        s.train.s = k.at; s.camCustom = true; s.camS = k.camS; s.camR = k.camR; s.camH = k.camH; s.lookS = k.lookS; s.lookH = k.lookH;
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    struct Gt { const char* name; double at, camS, camR, camH, lookS, lookR, lookH, hour, run; } gts[] = {
        {"tr1_signal_rush", 19070, 22, 50, 7, 0, 59, 2.5, 8.0, 60},
        {"tr2_signal_night", 19070, 22, 50, 7, 0, 59, 2.5, 22.0, 60},
        {"tr3_signal_close", 19070, 12, 47, 3.5, -2, 59, 3.5, 17.5, 45},
        {"tr4_stop_rush", 96825, 18, 16, 6, 0, 29, 1.5, 8.0, 60},
        {"tr5_main_high", 4415, 60, -20, 45, -60, -51, 0, 17.0, 60},
        {"tr6_crossing_rush", 33300, 70, -40, 18, 0, 0, 0, 8.0, 90},
        {"tr7_3am", 4415, 60, -20, 45, -60, -51, 0, 3.0, 60},
        {"tr8_8pm_signal", 19070, 22, 50, 7, 0, 59, 2.5, 20.0, 60}, {"tr10_station_night", 18317, 60, 12, 6, -20, -4, 5, 22.0, 5}, {"tr11_dempster_night", ROUTE_HOWARD + 7875, 70, 14, 5, 0, -2, 3, 22.0, 5}, {"tr9_8pm_high", 4415, 60, -20, 45, -60, -51, 0, 20.0, 60},
    };
    for (const Gt& k : gts) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        s.train.s = k.at; s.camCustom = true; s.camS = k.camS; s.camR = k.camR; s.camH = k.camH; s.lookS = k.lookS; s.lookR = k.lookR; s.lookH = k.lookH;
        world_update(s.world, s.train.s, 0);
        for (int q = 0; q < (int)(k.run * 10); q++) sim_step(0.1);
        s.train.s = k.at; world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    s.lookR = 0;
    struct Cv { const char* name; double at; int dir, cam; double hour; } cvs[] = {
        {"cv_quincy_wells_cab", 9700, -1, CAM_CAB, 11}, {"cv_3778_N", 60801, 1, CAM_CAB, 11}, {"sg1_sr_board_N", 60515, 1, CAM_CAB, 11}, {"al1_752_S", 121030, -1, CAM_CAB, 11}, {"al2_6345_S", 102113, -1, CAM_CAB, 11}, {"al3_795_S", 128000, -1, CAM_CAB, 11}, {"al4_3979_N", 63900, 1, CAM_CAB, 11}, {"al5_6095_S", 98200, -1, CAM_CAB, 11}, {"sg2_sr_board_ncj", 68370, 1, CAM_CAB, 11}, {"cv_3778_S", 60801, -1, CAM_CAB, 11}, {"cv_3760_N", 60500, 1, CAM_CAB, 11}, {"cv_3800_S", 61150, -1, CAM_CAB, 11},
        {"cv_7443_N", 119700, 1, CAM_CAB, 11}, {"cv_7659_N", 123170, 1, CAM_CAB, 11}, {"cv_6925_N", 111420, 1, CAM_CAB, 11}, {"cv_quincy_wells_cab2", 9600, -1, CAM_CAB, 11},
        {"cv_randolph_wabash_cab", 9400, 1, CAM_CAB, 11},
        {"cv_888_S", 143050, -1, CAM_CAB, 11},
        {"cv_113_N", 18190, 1, CAM_CAB, 11}, {"cv_114_N", 18350, 1, CAM_CAB, 11},
        {"cv_1699_S", 27480, -1, CAM_CAB, 11}, {"cv_1699_N", 27200, 1, CAM_CAB, 11},
        {"cv_9294_S", 149700, -1, CAM_CAB, 11}, {"cv_2492_S", 40230, -1, CAM_CAB, 11}, {"cv_2457_S", 39670, -1, CAM_CAB, 11},
        {"cv_2055_S", 33200, -1, CAM_CAB, 11}, {"cv_586_S", 94460, -1, CAM_CAB, 11},
    };
    for (const Cv& k : cvs) { if (skip(k.name)) continue;
        sim_configure(0, 3, 1950, 157, k.hour * 3600, 1);
        s.train.s = k.at; s.train.dir = k.dir; s.world.dir = k.dir; s.camCustom = false; s.camera = k.cam;
        world_update(s.world, s.train.s, 0);
        sim_step(0.001); sim_draw(W, H);
        char path[512]; snprintf(path, sizeof path, "%s/%s.png", dir, k.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    s.camCustom = false;
    return 0;
}
