// The land out to the lake: see shore_land.h.
#include "shore_land.h"
#include "streams.h"

static const RouteData& MAIN = route_howard_dempster;
const double CELL = 25.0, SHORE_Y = LAKE_SURFACE + 0.05;
enum { NONE = SHORE_NOT_KNOWN, DRY = SHORE_LAND, WET = SHORE_LAKE, CARRIED = 3 };      // (the last in the table alone: land as high as the line's tiles carry their ground on there, past what the grid holds)
// ---- the table, opened once ----
static Vec<u32> RUN_H, CUTH, CUTV; static Vec<short> LAND_H, CUT_I, ROW_LAST; static Vec<float> ROW_WEST;      // where each run's heights begin; the cuts of each row, across and down, and the corner before each; each row's last corner, and the westernmost of its water (x)
static void open_table() {
    if (LAND_H.n) return;
    const short NO = -32768; const int N = SHORE_NI; static short row[2][1400]; static u8 kind[2][1400]; int h = 0;
    for (int i = 0; i < N; i++) row[1][i] = NO;
    for (int j = 0; j < SHORE_NJ; j++) {
        short *cur = row[j & 1], *up = row[(j + 1) & 1]; int i = 0, last = -1; for (int k = 0; k < N; k++) cur[k] = NO;
        for (u32 r = SHORE_ROWS_AT[j]; r < SHORE_ROWS_AT[j + 1]; r++) {
            const int k = SHORE_RUNS[r] >> 14, n = SHORE_RUNS[r] & 16383; RUN_H.push((u32)LAND_H.n); if (k) last = i + n - 1;
            for (int q = i; q < i + n && k == DRY; q++) {
                const bool w = q > 0 && cur[q - 1] != NO, u = up[q] != NO; int v = SHORE_HEIGHTS[h++];
                if (v == -128) { v = (SHORE_HEIGHTS[h] + 128) | SHORE_HEIGHTS[h + 1] * 256; h += 2; }
                else v += w && u && up[q - 1] != NO ? cur[q - 1] + up[q] - up[q - 1] : w ? cur[q - 1] : up[q];
                cur[q] = (short)v; LAND_H.push((short)v);
            }
            i += n;
        }
        ROW_LAST.push((short)last);
    }
    auto kinds = [&](int j, u8* k) { int i = 0; if (j < SHORE_NJ) for (u32 r = SHORE_ROWS_AT[j]; r < SHORE_ROWS_AT[j + 1]; r++) for (int n = SHORE_RUNS[r] & 16383; n > 0; n--) { const int q = SHORE_RUNS[r] >> 14; k[i++] = (u8)(q == CARRIED ? DRY : q); } while (i < N) k[i++] = NONE; };
    kinds(0, kind[0]); int c = 0;
    for (int j = 0; j < SHORE_NJ; j++) {
        const u8* a = kind[j & 1]; u8* b = kind[(j + 1) & 1]; kinds(j + 1, b); double west = 1e9; const double x0 = MAIN.gx0 + SHORE_I0 * CELL;
        CUTH.push((u32)c); for (int i = 0; i + 1 < N; i++) if (a[i] && a[i + 1] && a[i] != a[i + 1]) { CUT_I.push((short)i); west = m_min(west, x0 + (i + SHORE_CUTS[c] / 250.0) * CELL); c++; }
        CUTV.push((u32)c); for (int i = 0; i < N; i++) if (a[i] && b[i] && a[i] != b[i]) { CUT_I.push((short)i); west = m_min(west, x0 + i * CELL); c++; }
        ROW_WEST.push((float)west);
    }
    CUTH.push((u32)c);
}
// A corner of the net (counted from the main line's first), by the table. (Between Foster and Hollywood Avenues the lake's edge of 1950 is in the wide grid already, with its beach: route.h, SHORE50_BOX.)
static int told(int i, int j, double& y, bool* carried = nullptr) {
    const int c = i - SHORE_I0, r = j - SHORE_J0; if (r < 0 || r >= SHORE_NJ || c < 0) return NONE;
    const double x = MAIN.gx0 + i * CELL, z = MAIN.gz0 + j * CELL; if (x >= SHORE50_BOX[0] && z >= SHORE50_BOX[1] && x <= SHORE50_BOX[2] && z <= SHORE50_BOX[3]) return NONE;
    int a = 0; for (u32 k = SHORE_ROWS_AT[r]; k < SHORE_ROWS_AT[r + 1]; k++) { const int q = SHORE_RUNS[k] >> 14, n = SHORE_RUNS[k] & 16383; if (c < a + n) { if (q == DRY) y = 170 + LAND_H[(int)RUN_H[(int)k] + c - a] * 0.2; else if (q == CARRIED) { y = MAIN.gbase + grid_at(MAIN, i, j) * 0.1; if (carried) *carried = true; return DRY; } return q; } a += n; }
    return NONE;
}
static bool by_itself(double x, double z) { return x >= FAR_EAST[0] && z >= FAR_EAST[1] && z <= FAR_EAST[2]; }      // (the lakefront's own net)
int shore_table(double x, double z, double& y) { open_table(); return by_itself(x, z) ? NONE : told((int)m_floor((x - MAIN.gx0) / CELL + 0.5), (int)m_floor((z - MAIN.gz0) / CELL + 0.5), y); }
int shore_corner(double x, double z, double& y) { return stream_quay(x, z) ? NONE : shore_table(x, z, y); }
// ... or by that line's own grid. ours: that line's tiles draw it, out of the grid or by what they carry on past it
static int corner(int i, int j, double& y, bool* ours = nullptr) {
    bool carried = false; const int c = i - SHORE_I0, r = j - SHORE_J0, k = told(i, j, y, &carried); const bool held = j >= 0 && j < MAIN.gnz && i >= MAIN.grow0[j] && i < MAIN.grow0[j] + MAIN.grown[j]; V3 p; if (ours) *ours = held || carried;
    if (k) { if (k == DRY && (held || carried) && world_corner_drawn(MAIN, i, j, p)) y = p.y; return k; }      // (at the very height its tiles have there, so that no gap opens where the two meet)
    if (held) { if (!world_corner_drawn(MAIN, i, j, p)) return WET; y = p.y; return DRY; }
    if (r >= 0 && r < SHORE_NJ && ROW_LAST[r] >= 0) return c > ROW_LAST[r] ? WET : NONE;
    if (j >= 0 && j < MAIN.gnz && i >= MAIN.grow0[j] + MAIN.grown[j]) return world_corner_drawn(MAIN, MAIN.grow0[j] + MAIN.grown[j] - 1, j, p) ? NONE : WET;      // (the shore is within the grid there)
    return NONE;
}
// where the water's edge cuts the side of a cell, from its western or its northern corner; less than 0: not told. open: on the open lake
static bool cut_open(int k) { return SHORE_OPEN[k >> 3] >> (k & 7) & 1; }
static double cut_of(int i, int j, bool down, bool* open = nullptr) {
    const int c = i - SHORE_I0, r = j - SHORE_J0; if (r < 0 || r >= SHORE_NJ) return -1;
    int a = (int)(down ? CUTV[r] : CUTH[r]), b = (int)(down ? CUTH[r + 1] : CUTV[r]); while (a < b) { const int m = (a + b) / 2; if (CUT_I[m] < c) a = m + 1; else b = m; }
    if (a >= (int)(down ? CUTH[r + 1] : CUTV[r]) || CUT_I[a] != c) return -1;
    if (open) *open = cut_open(a);
    return SHORE_CUTS[a] / 250.0;
}
// how far each corner of a net of n by n (every s-th of ours) lies from the edge of the open lake, in metres: by the nearest place where it cuts a side of ours within two corners
static bool sand_by(int i0, int j0, int s, int n, float* away) {
    const int last = (n - 1) * s; bool any = false; for (int q = 0; q < n * n; q++) away[q] = 1e9f;
    for (int r = m_max(j0 - 2 - SHORE_J0, 0); r <= j0 + last + 2 - SHORE_J0 && r < SHORE_NJ; r++) for (int k = (int)CUTH[r]; k < (int)CUTH[r + 1]; k++) {
        const int c = CUT_I[k] + SHORE_I0 - i0; if (c < -3 || c > last + 2 || !cut_open(k)) continue;
        const bool down = k >= (int)CUTV[r]; const double t = SHORE_CUTS[k] / 250.0, x = c + (down ? 0 : t), z = r + SHORE_J0 - j0 + (down ? t : 0), wx = MAIN.gx0 + (i0 + x) * CELL, wz = MAIN.gz0 + (j0 + z) * CELL; if (wx >= SHORE50_BOX[0] && wz >= SHORE50_BOX[1] && wx <= SHORE50_BOX[2] && wz <= SHORE50_BOX[3]) continue;
        for (int f = (int)m_floor((z - 2) / s) + 1; f <= (int)m_floor((z + 2) / s); f++) for (int e = (int)m_floor((x - 2) / s) + 1; e <= (int)m_floor((x + 2) / s); e++) { if (f < 0 || e < 0 || f >= n || e >= n) continue; float& d = away[f * n + e]; d = m_min(d, m_sqrt((e * s - x) * (e * s - x) + (f * s - z) * (f * s - z)) * CELL); any = true; }
    }
    return any;
}
bool shore_beach(double x, double z, int n, float* away) { open_table(); return sand_by((int)m_floor((x - MAIN.gx0) / CELL + 0.5), (int)m_floor((z - MAIN.gz0) / CELL + 0.5), 1, n, away); }
static double cut_side(int i, int j, bool down, int s, bool dryFirst, double yDry, bool& open) {      // ... and a longer side's, from its first corner: the first such cut from its dry end
    open = false;
    for (int q = 0; q < s; q++) {
        const int k = dryFirst ? q : s - 1 - q, ia = i + (down ? 0 : k), ja = j + (down ? k : 0); double ya, yb; const int a = corner(ia, ja, ya), b = corner(ia + !down, ja + down, yb);
        if ((a == DRY) == (b == DRY)) continue;
        double t = cut_of(ia, ja, down, &open); if (t < 0) { const double d = a == DRY ? ya : yb, f = m_clamp((d - SHORE_Y) / (d - SHORE_Y + 1.5), 0.05, 0.95); t = a == DRY ? f : 1 - f; }
        return m_clamp((k + t) / s, 0.002, 0.998);
    }
    const double f = m_clamp((yDry - SHORE_Y) / (yDry - SHORE_Y + 1.5), 0.05, 0.95); return dryFirst ? f : 1 - f;
}
int shore_land_at(double x, double z, double& y, bool* ours) {
    open_table(); const double fx = (x - MAIN.gx0) / CELL, fz = (z - MAIN.gz0) / CELL; const int i = (int)m_floor(fx), j = (int)m_floor(fz); double h[4]; int k[4], dry = 0, wet = 0;
    bool mine, all = true; for (int q = 0; q < 4; q++) { h[q] = SHORE_Y; k[q] = corner(i + (q & 1), j + (q >> 1), h[q], &mine); all = all && mine; dry += k[q] == DRY; wet += k[q] == WET; }
    if (ours) *ours = all;
    if (dry + wet < 4) return NONE;
    const double u = fx - i, v = fz - j; y = u >= v ? h[0] + u * (h[1] - h[0]) + v * (h[3] - h[1]) : h[0] + v * (h[2] - h[0]) + u * (h[3] - h[2]); return dry && y > SHORE_Y + 0.02 ? DRY : WET;
}
bool shore_near(double x, double z) { open_table(); const int r = (int)m_floor((z - MAIN.gz0) / CELL) - SHORE_J0; return r >= 0 && r < SHORE_NJ - 1 && x > m_min(ROW_WEST[r], ROW_WEST[r + 1]) - 200; }
bool shore_square(double x, double z, ShoreCut& c) {
    open_table(); if (by_itself(x, z)) return false;
    const int i = (int)m_floor((x - MAIN.gx0) / CELL + 0.5), j = (int)m_floor((z - MAIN.gz0) / CELL + 0.5); static const int A[4] = {0, 0, 1, 1}, B[4] = {0, 1, 1, 0}; int n = 0; double y;
    for (int e = 0; e < 4; e++) { const int k = told(i + A[e], j + B[e], y); if (!k) return false; c.dry[e] = k == DRY; n += c.dry[e]; }
    if (n == 0 || n == 4) return false;
    for (int e = 0; e < 4; e++) { const double wx = MAIN.gx0 + (i + A[e]) * CELL, wz = MAIN.gz0 + (j + B[e]) * CELL; if (stream_quay(wx, wz) || (c.dry[e] && stream_dock(wx, wz) < 0)) return false; }      // (by a dock the edge is its wall, and between them is none: src/world.cpp, DOCKS. Until 0.3.59 pieces of land stood in the Milwaukee River, where the table's edge lies off the walls)
    for (int e = 0; e < 4; e++) { const int f = (e + 1) & 3; c.cut[e] = -1; c.open[e] = false; if (c.dry[e] == c.dry[f]) continue; const bool first = A[e] < A[f] || B[e] < B[f]; const double t = cut_of(i + (first ? A[e] : A[f]), j + (first ? B[e] : B[f]), A[e] == A[f], &c.open[e]); c.cut[e] = t < 0 ? 0.5 : first ? t : 1 - t; }
    return true;
}
double shore_plain(double z, double* west) {
    const double f = m_clamp((z - SHORE_PLAIN_Z) / SHORE_PLAIN_STEP, 0, SHORE_NPLAIN - 1); const int k = m_min((int)f, SHORE_NPLAIN - 2); const float *a = SHORE_PLAIN[k], *b = SHORE_PLAIN[k + 1];
    if (west) *west = m_max(a[0], b[0]) > 1e8f ? 1e9 : a[0] + (b[0] - a[0]) * (f - k);
    return a[1] + (b[1] - a[1]) * (f - k);
}
double shore_past(double x, double z, double away, bool west, bool north) {
    auto off = [](double a, double b) { a = m_max(a, 0); b = m_max(b, 0); return m_sqrt(a * a + b * b); }; const double *E = SHORE_ENDS, south = z - E[5] + E[4];
    double past = west ? m_min(off(away - E[2], z - E[3]), off(E[6] - x, south)) : 0; if (north) past = m_min(past, off(E[0] - x, E[1] - z)); return m_max(past, south);
}
double shore_west(const RouteData& rd, double z0, double z1) {
    open_table(); double w = 1e9; bool any = false;
    for (int r = (int)m_floor((z0 - MAIN.gz0) / CELL) - SHORE_J0; r <= (int)m_floor((z1 - MAIN.gz0) / CELL) - SHORE_J0; r++) if (r >= 0 && r < SHORE_NJ && ROW_WEST[r] < 1e8f) { w = m_min(w, ROW_WEST[r]); any = true; }
    const double a = m_min(world_shore(rd, z0), world_shore(rd, z1)); return any ? m_min(w, a) : a;
}

// ---- the three grades ----
const int CELLS = 32, BLOCKS = 4, GRADES = 3; static const int STEP[GRADES] = {1, 2, 8};
struct Part { int ti, tj; Mesh mesh; V3 anchor; int first[BLOCKS * BLOCKS], count[BLOCKS * BLOCKS]; };
const double WATERS_FROM = 0;      // (from Howard Street on south the land has every river, canal and lagoon, in every grade; north of it those of its own table alone, as the Menomonee in Milwaukee, which would else end where our own ground does: waters_by. A tile of the line's own kind is laid where a scene's runs on past the lines' ground in between: src/world.cpp, water_runs)
static bool waters_by(double x0, double z0, double x1, double z1) {
    if (z1 > WATERS_FROM) return true;
    static float B[32][4]; static int n = -1;
    if (n < 0) for (n = 0; n < SHORE_NWATERS && n < 32; n++) { const float* q = SHORE_WATER_PTS + SHORE_WATERS[n].first * 2; float* b = B[n]; b[0] = b[2] = q[0]; b[1] = b[3] = q[1]; for (int k = 1; k < SHORE_WATERS[n].n; k++) for (int e = 0; e < 2; e++) { b[e] = m_min(b[e], q[k * 2 + e]); b[e + 2] = m_max(b[e + 2], q[k * 2 + e]); } }
    for (int k = 0; k < n; k++) if (x1 > B[k][0] && x0 < B[k][2] && z1 > B[k][1] && z0 < B[k][3]) return true;
    return false;
}
const int FINE_MOST = 48, MIDDLE_MOST = 120, COARSE_X0 = -1, COARSE_Z0 = -1, COARSE_NX = 6, COARSE_NZ = 23;
struct PierRun { V3 mid; double half; int first, count; }; const int PIERS_MOST = 60; const double PIERS_SEEN = 14000;      // the harbours' breakwaters and piers, one mesh of them all, a run each
struct ShoreLand {
    Mesh piers; PierRun pier[PIERS_MOST]; int npier;
    Part fine[FINE_MOST], middle[MIDDLE_MOST], coarse[COARSE_NX * COARSE_NZ]; int nfine, nmiddle, ncoarse;
    u8 state[COARSE_NX * 4 * COARSE_NZ * 4];      // of each square of the middle grade: 0 not looked at, 1 no land in it, 2 land
    int gen;
};
static int slot(int ti, int tj) { const int a = ti - COARSE_X0 * 4, b = tj - COARSE_Z0 * 4; return a < 0 || b < 0 || a >= COARSE_NX * 4 || b >= COARSE_NZ * 4 ? -1 : b * COARSE_NX * 4 + a; }
static int floor_div(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
// do the tiles of the line's ground fall on the net's squares of 400 m (the main line's do)
static bool even_with(const RouteData& rd) { const double a = (rd.gx0 - MAIN.gx0) / (TILE_CELLS * CELL), b = (rd.gz0 - MAIN.gz0) / (TILE_CELLS * CELL); return m_abs(a - m_floor(a + 0.5)) < 1e-6 && m_abs(b - m_floor(b + 0.5)) < 1e-6; }
static void tile_of(const RouteData& rd, int i, int j, int& ti, int& tj) { ti = (int)m_floor((MAIN.gx0 + (i + 0.5) * CELL - rd.gx0) / (TILE_CELLS * CELL)); tj = (int)m_floor((MAIN.gz0 + (j + 0.5) * CELL - rd.gz0) / (TILE_CELLS * CELL)); }
static bool covered(World& w, int i, int j) { int ti, tj; tile_of(*w.route, i, j, ti, tj); return world_tile_there(w, ti, tj); }      // does a tile lie over this cell of 25 m

// (share: only as much of it as a frame of a run has time for, PART_MOST: false: there is more to come, for the next call for the same square. Until 0.3.58 a square took one frame, 6 to 14 thousandths of a second of it: 2 January 2027.)
static struct { int grade, ti, tj, block, cell; bool water, beach; } MAKING = {-1, 0, 0, 0, 0, false, false};      // the square begun, the next of its blocks, and the next cell in that (a block with both banks of a river in it took 20 thousandths of a second by itself)
const int PART_MOST = 420;      // (new corners, whose colour is what takes the time, and as much again for every four triangles)
static bool build_part(World& w, int grade, Part& P, bool share) {
    const RouteData& rd = *w.route; const int s = STEP[grade], i0 = P.ti * CELLS * s, j0 = P.tj * CELLS * s, M = CELLS + 3; const bool even = even_with(rd); static u8 K[35 * 35]; static double Y[35 * 35]; static int V[35 * 35]; static Col C[35 * 35]; static V3 N[35 * 35]; static float D[35 * 35];
    static Vec<V3> WATER; static MeshBuilder mb; static Part HAD; const bool on = share && MAKING.grade == grade && MAKING.ti == P.ti && MAKING.tj == P.tj;
    if (on) P = HAD; else { mb.clear(); WATER.n = 0; MAKING = {grade, P.ti, P.tj, 0, 0, false, false}; }
    P.anchor = V3{MAIN.gx0 + i0 * CELL, SHORE_Y, MAIN.gz0 + j0 * CELL};
    if (!on) for (int b = 0; b < M; b++) for (int a = 0; a < M; a++) {
        const int q = b * M + a, i = i0 + (a - 1) * s, j = j0 + (b - 1) * s; Y[q] = SHORE_Y; V[q] = -1; K[q] = (u8)corner(i, j, Y[q]);
        // (by another line's ground: that ground's own level, where one of its tiles meets the corner)
        if (grade < 2 && K[q] && !even) {
            int by = 0; for (int e = 0; e < 4; e++) by += covered(w, i - (e & 1), j - (e >> 1)); if (by == 4) Y[q] -= 1;      // (under it: a cell of 50 m may be covered by half)
            const int gi = (int)m_floor((MAIN.gx0 + i * CELL - rd.gx0) / CELL + 0.5), gj = (int)m_floor((MAIN.gz0 + j * CELL - rd.gz0) / CELL + 0.5);
            if (by && by < 4) { V3 p; if (world_corner_drawn(rd, gi, gj, p)) { K[q] = DRY; Y[q] = p.y; } else { K[q] = WET; Y[q] = SHORE_Y; } }
        }
    }
    // the mapped waters: in the fine grade their banks are cut as by our own lines (world_stream_cell), in the others, which are seen from so far that it does not tell, the water is laid on the land, a little over it
    bool& water = MAKING.water; if (!on) water = waters_by(P.anchor.x - s * CELL, P.anchor.z - s * CELL, P.anchor.x + (CELLS + 1) * s * CELL, P.anchor.z + (CELLS + 1) * s * CELL); const double lift = grade == 2 ? 1.6 : 0.6;
    auto at = [&](int a, int b) { return V3{(a - 1) * s * CELL, 0, (b - 1) * s * CELL}; };
    if (!on) MAKING.beach = grade < 2 && !w.season.snow && sand_by(i0 - s, j0 - s, s, M, D); const bool beach = MAKING.beach; int made = on ? 0 : water ? PART_MOST / 2 : PART_MOST / 8; const int tri0 = mb.io.n / 3;
    auto vert = [&](int a, int b) {
        const int q = b * M + a; if (V[q] >= 0) return V[q]; made++;
        auto h = [&](int n) { return K[n] ? Y[n] : Y[q]; }; const V3 o = at(a, b);
        N[q] = normalize(V3{h(q - 1) - h(q + 1), 2 * s * CELL, h(q - M) - h(q + M)}); C[q] = world_land_colour(rd, P.anchor.x + o.x, P.anchor.z + o.z, m_clamp((1 - N[q].y) * 6, 0, 1), Y[q] - SHORE_Y);
        if (beach) C[q] = world_sandy(C[q], D[q], Y[q] - SHORE_Y);
        return V[q] = (int)mb.vert(V3{o.x, Y[q] - SHORE_Y, o.z}, N[q], C[q]);
    };
    // one cell, its corners in the order that shows its upper side; the edge of the land cut where it crosses a side. skirt: a bit for each side that borders on something else than this grade: the land is turned down there, so that no gap shows
    const double deep = grade == 0 ? 3 : grade == 1 ? 7 : 14;
    auto cell = [&](int a, int b, int skirt) {
        const int A[4] = {a, a, a + 1, a + 1}, B[4] = {b, b + 1, b + 1, b}; int dry = 0, wet = 0; for (int e = 0; e < 4; e++) { const int k = K[B[e] * M + A[e]]; dry += k == DRY; wet += k == WET; }
        if (!dry || dry + wet < 4) return;
        u32 ix[8]; int side[8], n = 0;
        for (int e = 0; e < 4; e++) {
            const int f = (e + 1) & 3, p = B[e] * M + A[e], q = B[f] * M + A[f];
            if (K[p] == DRY) { ix[n] = (u32)vert(A[e], B[e]); side[n++] = e; }
            if ((K[p] == DRY) != (K[q] == DRY)) {
                const bool first = A[e] < A[f] || B[e] < B[f]; const int a0 = first ? A[e] : A[f], b0 = first ? B[e] : B[f]; const bool down = A[e] == A[f]; const int d = K[p] == DRY ? p : q, da = K[p] == DRY ? A[e] : A[f], db = K[p] == DRY ? B[e] : B[f]; vert(da, db);
                bool open; const double t = cut_side(i0 + (a0 - 1) * s, j0 + (b0 - 1) * s, down, s, K[b0 * M + a0] == DRY, Y[d], open); V3 o = at(a0, b0); if (down) o.z += t * s * CELL; else o.x += t * s * CELL;
                const Col c = w.season.snow || grade == 2 || !open ? C[d] : world_wet_sand(C[d], Y[d] - SHORE_Y);
                ix[n] = mb.vert(V3{o.x, 0.12, o.z}, normalize(N[d] + V3{0, 1, 0}), c); side[n++] = K[p] == DRY ? 4 : e;      // (the side that runs along the water has no skirt: the land's own edge is there)
            }
        }
        // (a stream: its channel cut into the cell and its water in it, near the camera; from farther off the water alone, on top of the land)
        if (const double x0 = P.anchor.x + (a - 1) * s * CELL, z0 = P.anchor.z + (b - 1) * s * CELL, e = s * CELL; grade < 2 && stream_in(x0, z0, x0 + e, z0 + e)) {
            V3 land[8]; int shore = -1; for (int k = 0; k < n; k++) { const Vertex& v = mb.v[(int)ix[k]]; land[k] = V3{v.p[0], v.p[1], v.p[2]} + P.anchor; if (side[k] > 3) shore = k; }
            if (grade) { const StreamLand over = {land, n}; stream_ribbon(mb, x0, z0, x0 + e, z0 + e, P.anchor, &over); }
            else {
                auto as = [&](int a, int b) { return K[b * M + a] == DRY ? mb.v[vert(a, b)] : mb.v[(int)ix[shore]]; }; const Vertex corner[4] = {as(a, b), as(a + 1, b), as(a, b + 1), as(a + 1, b + 1)};
                if (world_stream_cell(mb, P.anchor, corner, x0, z0, e, land, side, n, skirt, deep, water)) { made += water ? 60 : 0; stream_ribbon(mb, x0, z0, x0 + e, z0 + e, P.anchor); return; }
            }
        }
        if (dry == 4) {      // (the same diagonal as the wide ground's)
            mb.tri(ix[0], ix[2], ix[3]); mb.tri(ix[0], ix[1], ix[2]); if (water && grade) { auto on = [&](int a, int b) { return at(a, b) + V3{P.anchor.x, Y[b * M + a], P.anchor.z}; }; const V3 w = on(a, b), t = on(a, b + 1), e = on(a + 1, b + 1), r = on(a + 1, b); const double most = grade == 2 ? 110 : 60; made += 8 * (water_drape(WATER, w, e, r, lift, most) + water_drape(WATER, w, t, e, lift, most));
                const V3 c4[4] = {w, t, e, r}, off[4] = {{-0.15, 0, 0}, {0, 0, 0.15}, {0.15, 0, 0}, {0, 0, -0.15}}; for (int k = 0; k < 4; k++) if (skirt >> k & 1) water_hem(WATER, c4[k], c4[(k + 1) & 3], off[k], lift, deep); }
        }
        else for (int k = 1; k + 1 < n; k++) mb.tri(ix[0], ix[k], ix[k + 1]);
        for (int k = 0; k < n && skirt; k++) {
            if (side[k] > 3 || !(skirt >> side[k] & 1)) continue;
            const u32 p = ix[k], q = ix[(k + 1) % n]; u32 low[2]; for (int e = 0; e < 2; e++) { const Vertex v = mb.v[(int)(e ? q : p)]; low[e] = mb.vert(V3{v.p[0], v.p[1] - deep, v.p[2]}, V3{v.n[0], v.n[1], v.n[2]}, Col{v.c[0], v.c[1], v.c[2], v.c[3]}); }
            mb.tri(p, low[0], q); mb.tri(q, low[0], low[1]);
        }
    };
    for (int& k = MAKING.block; k < BLOCKS * BLOCKS; k++) {
        const int S = CELLS / BLOCKS, a0 = (k & 3) * S, b0 = (k >> 2) * S; if (!MAKING.cell) P.first[k] = mb.io.n;
        for (int& c = MAKING.cell; c < S * S; c++) {
            if (share && made + (mb.io.n / 3 - tri0) / 4 > PART_MOST) { HAD = P; return false; }
            const int a = a0 + c % S, b = b0 + c / S;
            const int i = i0 + a * s, j = j0 + b * s; int skirt = (a == 0) | (b == CELLS - 1) << 1 | (a == CELLS - 1) << 2 | (b == 0) << 3;      // (west, south, east, north)
            if (grade < 2) {
                // where the line's own tiles lie nothing is laid; but in the middle grade a whole block of it, for when the tile is not held (the main line's: shore_land_draws)
                const int h = s / 2; const bool in = covered(w, i + h, j + h); if (in && !(grade == 1 && even)) { if (s == 1 || even) continue; }
                if (s == 2 && !even) { int part = 0; for (int e = 0; e < 4; e++) part += covered(w, i + (e & 1), j + (e >> 1)); if (part == 4) continue; }
                const bool mine = covered(w, i + h, j + h); const int I[4] = {i - 1, i + h, i + s, i + h}, J[4] = {j + h, j + s, j + h, j - 1}; for (int e = 0; e < 4; e++) if (covered(w, I[e], J[e]) != mine) skirt |= 1 << e;
            }
            cell(a + 1, b + 1, skirt);
        }
        MAKING.cell = 0;
        water_emit(mb, WATER, P.anchor); WATER.n = 0;
        P.count[k] = mb.io.n - P.first[k];
    }
    MAKING.grade = -1; P.mesh = mb.io.n ? mb.finish() : Mesh{}; mb.clear(); return true;
}
// A flat top and two sides going down into the water, mitred where it bends
static void build_piers(const World& w, ShoreLand& L) {
    MeshBuilder mb; const Col top = w.season.snow ? rgb(0.80, 0.82, 0.86) : rgb(0.61, 0.595, 0.55), face = rgb(0.50, 0.48, 0.435); const V3 o0 = {MAIN.gx0, SHORE_Y, MAIN.gz0}; L.npier = 0;
    for (int k = 0; k < SHORE_NPIERS && L.npier < PIERS_MOST; k++) {
        const ShorePier& S = SHORE_PIERS[k]; const float* q = SHORE_PIER_PTS + S.first * 2; PierRun& R = L.pier[L.npier++]; R.first = mb.io.n; double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30; V3 l0 = {}, r0 = {};
        auto at = [&](int i) { return V3{q[i * 2] - o0.x, 0, q[i * 2 + 1] - o0.z}; }; auto P = [](V3 p, double y) { return V3{p.x, y, p.z}; };
        for (int i = 0; i < S.n; i++) {
            const V3 a = i ? normalize(at(i) - at(i - 1)) : V3{0, 0, 0}, b = i + 1 < S.n ? normalize(at(i + 1) - at(i)) : V3{0, 0, 0}, d = normalize(a + b), r = {-d.z, 0, d.x}; const double m = S.width / 2 * (i && i + 1 < S.n ? m_min(1.0 / m_max(dot(d, b), 0.3), 2.0) : 1.0);
            const V3 l = at(i) - r * m, t = at(i) + r * m; x0 = m_min(x0, q[i * 2]); x1 = m_max(x1, q[i * 2]); z0 = m_min(z0, q[i * 2 + 1]); z1 = m_max(z1, q[i * 2 + 1]);
            if (i) { mb.quad(P(l0, S.top), P(r0, S.top), P(t, S.top), P(l, S.top), top, false, true); mb.quad(P(l0, -1.5), P(l, -1.5), P(l, S.top), P(l0, S.top), face, false, true); mb.quad(P(r0, -1.5), P(t, -1.5), P(t, S.top), P(r0, S.top), face, false, true); }
            if (!i || i + 1 == S.n) mb.quad(P(l, -1.5), P(t, -1.5), P(t, S.top), P(l, S.top), face, false, true);
            l0 = l; r0 = t;
        }
        R.mid = {(x0 + x1) / 2, SHORE_Y, (z0 + z1) / 2}; R.half = m_sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0)) / 2; R.count = mb.io.n - R.first;
    }
    L.piers = mb.finish();
}
static double away(int grade, int ti, int tj, V3 p) {      // how far a square of a grade lies from a place, over the ground
    const double size = CELLS * STEP[grade] * CELL, x0 = MAIN.gx0 + ti * size, z0 = MAIN.gz0 + tj * size, dx = m_max(0, m_max(x0 - p.x, p.x - x0 - size)), dz = m_max(0, m_max(z0 - p.z, p.z - z0 - size)); return m_sqrt(dx * dx + dz * dz);
}
static double middle_reach() { return quality_level() >= QUALITY_HIGH ? 4200 : quality_level() == QUALITY_MEDIUM ? 3400 : 2600; }
const double FINE_REACH = 1400;
static bool has(const Part* p, int n, int ti, int tj) { for (int k = 0; k < n; k++) if (p[k].ti == ti && p[k].tj == tj) return true; return false; }
int shore_land_build(World& w, V3 here, int maxBuilds, bool piece, bool idle) {
    open_table();
    if (!w.shore) { w.shore = (ShoreLand*)el_alloc(sizeof(ShoreLand)); memset((void*)w.shore, 0, sizeof(ShoreLand)); }
    ShoreLand& L = *w.shore; const double reach = middle_reach(); const bool fine = w.roam; if (!L.npier && maxBuilds >= 0) build_piers(w, L);
    for (int k = L.nmiddle - 1; k >= 0; k--) if (away(1, L.middle[k].ti, L.middle[k].tj, here) > reach + 900) { mesh_free(L.middle[k].mesh); L.middle[k] = L.middle[--L.nmiddle]; }
    for (int k = L.nfine - 1; k >= 0; k--) if (!fine || away(0, L.fine[k].ti, L.fine[k].tj, here) > FINE_REACH + 300) { mesh_free(L.fine[k].mesh); L.fine[k] = L.fine[--L.nfine]; }
    for (;;) {
        // the nearest of what is wanted and not there: the coarse grade whole, before all else
        int want = COARSE_NX * COARSE_NZ - L.ncoarse, grade = want ? 2 : -1, bi = 0, bj = 0; double best = 1e30; const bool share = maxBuilds > 0 && !piece;      // (a square begun is finished before another is)
        if (want) { bi = COARSE_X0 + L.ncoarse % COARSE_NX; bj = COARSE_Z0 + L.ncoarse / COARSE_NX; }
        for (int g = fine ? 0 : 1; g < 2; g++) {
            const double size = CELLS * STEP[g] * CELL, r = g ? reach : FINE_REACH; const int a0 = (int)m_floor((here.x - r - MAIN.gx0) / size), a1 = (int)m_floor((here.x + r - MAIN.gx0) / size), b0 = (int)m_floor((here.z - r - MAIN.gz0) / size), b1 = (int)m_floor((here.z + r - MAIN.gz0) / size);
            for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++) {
                const int q = g ? slot(a, b) : slot(floor_div(a, 2), floor_div(b, 2)); if (q < 0 || L.state[q] == 1 || (!g && !L.state[q])) continue;
                const double d = away(g, a, b, here); if (d > r || has(g ? L.middle : L.fine, g ? L.nmiddle : L.nfine, a, b) || (g ? L.nmiddle >= MIDDLE_MOST : L.nfine >= FINE_MOST)) continue;
                want++; if (grade != 2 && share && g == MAKING.grade && a == MAKING.ti && b == MAKING.tj) { best = -1; grade = g; bi = a; bj = b; } if (grade != 2 && d < best) { best = d; grade = g; bi = a; bj = b; }
            }
        }
        if (grade < 0 || maxBuilds < 0 || !idle) return want;
        Part& P = grade == 2 ? L.coarse[L.ncoarse] : grade ? L.middle[L.nmiddle] : L.fine[L.nfine]; memset((void*)&P, 0, sizeof(Part)); P.ti = bi; P.tj = bj; if (!build_part(w, grade, P, share)) return want;
        if (grade == 2) L.ncoarse++; else if (grade) { const int q = slot(bi, bj); L.state[q] = P.mesh.id ? 2 : 1; if (P.mesh.id) L.nmiddle++; } else L.nfine++;      // (an empty one of the fine grade is kept, as known)
        if (maxBuilds) return piece ? want - 1 : want;
    }
}
void shore_land_drop(World& w) {
    MAKING.grade = -1; if (!w.shore) return;
    ShoreLand& L = *w.shore; mesh_free(L.piers); for (int k = 0; k < L.nfine; k++) mesh_free(L.fine[k].mesh); for (int k = 0; k < L.nmiddle; k++) mesh_free(L.middle[k].mesh); for (int k = 0; k < L.ncoarse; k++) mesh_free(L.coarse[k].mesh);
    el_free(w.shore); w.shore = nullptr;
}
int shore_land_meshes(const World& w) { if (!w.shore) return 0; const ShoreLand& L = *w.shore; int n = L.piers.id != 0; for (int k = 0; k < L.nfine; k++) n += L.fine[k].mesh.id != 0; for (int k = 0; k < L.nmiddle; k++) n += L.middle[k].mesh.id != 0; for (int k = 0; k < L.ncoarse; k++) n += L.coarse[k].mesh.id != 0; return n; }
int shore_land_draws(const World& w, V3 eye, double layer, ShoreDraw* out) {
    if (!w.shore) return 0;
    const ShoreLand& L = *w.shore; const RouteData& rd = *w.route; const bool even = even_with(rd); int n = 0;
    for (int grade = 2; grade >= 0; grade--) {
        const Part* p = grade == 2 ? L.coarse : grade ? L.middle : L.fine; const int np = grade == 2 ? L.ncoarse : grade ? L.nmiddle : L.nfine; const double side = CELLS / BLOCKS * STEP[grade] * CELL;
        for (int k = 0; k < np; k++) {
            const Part& P = p[k]; if (!P.mesh.id || (grade == 2 && away(2, P.ti, P.tj, eye) > 40000)) continue;
            int run0 = -1, run1 = 0; bool far = false;
            for (int b = 0; b <= BLOCKS * BLOCKS; b++) {
                if (b < BLOCKS * BLOCKS && !P.count[b]) continue;      // (an empty block does not end a run)
                bool show = b < BLOCKS * BLOCKS, back = grade == 2;
                if (show) {
                    const int bx = b & 3, bz = b >> 2;
                    if (grade == 2) { const int q = slot(P.ti * 4 + bx, P.tj * 4 + bz); show = q >= 0 && L.state[q] != 1 && !has(L.middle, L.nmiddle, P.ti * 4 + bx, P.tj * 4 + bz); }
                    else if (grade == 1) {
                        int ti, tj; tile_of(rd, (P.ti * 4 + bx) * 16 + 8, (P.tj * 4 + bz) * 16 + 8, ti, tj); if (even && ti >= 0 && tj >= 0 && ti < w.ntx && tj < w.ntz && w.tiles[tj * w.ntx + ti].loaded) show = false;
                        if (show && L.nfine) show = !has(L.fine, L.nfine, P.ti * 2 + bx / 2, P.tj * 2 + bz / 2);
                        const double x = P.anchor.x + (bx + 0.5) * side - eye.x, z = P.anchor.z + (bz + 0.5) * side - eye.z; back = x * x + z * z > (layer - 200) * (layer - 200);
                    }
                }
                if (run0 >= 0 && (!show || back != far)) { if (n < SHORE_DRAWS) out[n++] = {&P.mesh, P.anchor, run0, run1 - run0, far}; run0 = -1; }
                if (show) { if (run0 < 0) { run0 = P.first[b]; far = back; } run1 = P.first[b] + P.count[b]; }
            }
        }
    }
    for (int k = 0; k < L.npier && n < SHORE_DRAWS; k++) { const PierRun& R = L.pier[k]; const double x = R.mid.x - eye.x, z = R.mid.z - eye.z, d = m_sqrt(x * x + z * z); if (d - R.half < PIERS_SEEN) out[n++] = {&L.piers, V3{MAIN.gx0, SHORE_Y, MAIN.gz0}, R.first, R.count, d + R.half > layer}; }
    return n;
}
