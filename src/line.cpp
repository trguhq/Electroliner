// Lines joined from the main line's data and their own (see line.h).
#include "line.h"
#include "world.h"
#include "cta.h"
#include "nsl.h"
#include "far_city.h"
#include "shore_land.h"
extern const RouteData route_evanston, route_ravenswood;      // src/gen

extern const SceneRail BRANCH_RAILS_MAIN[]; extern const int NBRANCH_RAILS_MAIN;      // src/gen/branches.cpp
extern const ScenePlat NSL_PLATS_MAIN[]; extern const int NNSL_PLATS_MAIN;            // src/gen/nsl_courses.cpp

const SceneRail* BRANCH_RAILS = BRANCH_RAILS_MAIN; int NBRANCH_RAILS = 0;
const short* BRANCH_SEC = nullptr;
const ScenePlat* NSL_PLATS = NSL_PLATS_MAIN; int NNSL_PLATS = 0;
const CtaPath* CTA_PATHS = CTA_PATHS_MAIN; int CTA_NPATHS = 0;      // (the count set by line_use, before anything runs)
const TtStop* TT_STOPS = TT_STOPS_MAIN; const TtTrain* TT_TRAINS = TT_TRAINS_MAIN; int TT_NTRAINS = 0;
int LINE = LINE_MAIN;
double LINE_GROUND = 0;
int LINE_GEN = 0;

static const LineData* CUR = nullptr;          // the line in use, if not the main one
static RouteData CRD; static SceneData CSC;    // the joined line
static const LineData* ASK = nullptr;          // the line that is asked about: that one, or another while a LineAs stands (line.h)
static void* OWNED[200]; static int NOWNED = 0; // what was allocated for it

template <class T> static T* grab(long n) {
    T* p = (T*)el_alloc(sizeof(T) * (usize)(n > 0 ? n : 1));
    if (NOWNED < 200) OWNED[NOWNED++] = p;
    return p;
}
template <class T> static void put(T* to, const T* from, long n) { if (n > 0) memcpy((void*)to, (const void*)from, sizeof(T) * (usize)n); }

// The ground that one line holds and another asks for (route.h): all nets fall on the same corners, 25 m apart.
bool ground_elsewhere(const RouteData& rd, double x, double z, int& h) {
    static const RouteData* const GROUND[] = {&route_howard_dempster, &route_evanston, &route_ravenswood};
    for (const RouteData* g : GROUND) {
        if (g == &rd) continue;
        const int i = (int)m_floor((x - g->gx0) / g->gstep + 0.5), j = (int)m_floor((z - g->gz0) / g->gstep + 0.5); if (j < 0 || j >= g->gnz) continue;
        const int k = i - g->grow0[j]; if (k < 0 || k >= g->grown[j]) continue;
        h = (int)m_floor((g->gbase - rd.gbase) * 10 + g->grid[g->growoff[j] + k] + 0.5); return true;
    }
    return false;
}

// The wide ground of the two, on the main line's lattice: each row from the leftmost column either stores to the
// rightmost, the main line's values where it has them, the other's where it does not; and across a gap between the
// two (columns neither stores, far from both lines) the bare land's (shore_land.h), straight where that has none.
static void join_grid(const RouteData& M, const RouteData& E, RouteData& J) {
    if (E.gnz <= 0 || !E.grid) return;
    const double st = M.gstep;
    int di = (int)m_floor((E.gx0 - M.gx0) / st + 0.5), dj = (int)m_floor((E.gz0 - M.gz0) / st + 0.5);      // E's column 0 is the main grid's column di
    int i0 = di < 0 ? di : 0, j0 = dj < 0 ? dj : 0;
    int i1 = M.gnx > di + E.gnx ? M.gnx : di + E.gnx, j1 = M.gnz > dj + E.gnz ? M.gnz : dj + E.gnz;
    J.gx0 = M.gx0 + i0 * st; J.gz0 = M.gz0 + j0 * st; J.gnx = i1 - i0; J.gnz = j1 - j0; J.gbase = M.gbase;
    int* off = grab<int>(J.gnz); short* r0 = grab<short>(J.gnz); short* rn = grab<short>(J.gnz);
    long total = 0;
    struct Run { int a, b; };          // columns [a, b) of the joined grid
    auto runM = [&](int j) -> Run { int mj = j + j0; if (mj < 0 || mj >= M.gnz) return {0, 0}; int a = M.grow0[mj] - i0; return {a, a + M.grown[mj]}; };
    auto runE = [&](int j) -> Run { int ej = j + j0 - dj; if (ej < 0 || ej >= E.gnz) return {0, 0}; int a = E.grow0[ej] + di - i0; return {a, a + E.grown[ej]}; };
    for (int j = 0; j < J.gnz; j++) {
        Run m = runM(j), e = runE(j);
        int a, b;
        if (m.b <= m.a) { a = e.a; b = e.b; } else if (e.b <= e.a) { a = m.a; b = m.b; } else { a = m.a < e.a ? m.a : e.a; b = m.b > e.b ? m.b : e.b; }
        if (b <= a) { a = 0; b = 1; }
        r0[j] = (short)a; rn[j] = (short)(b - a); off[j] = (int)total; total += b - a;
    }
    short* g = grab<short>(total);
    const double conv = 10.0;          // decimetres
    for (int j = 0; j < J.gnz; j++) {
        Run m = runM(j), e = runE(j);
        int a = r0[j], n = rn[j];
        short* row = g + off[j];
        bool have[2] = {m.b > m.a, e.b > e.a};
        for (int k = 0; k < n; k++) {
            int c = a + k; short v = 0; bool got = false;
            if (have[0] && c >= m.a && c < m.b) { v = M.grid[M.growoff[j + j0] + (c - m.a)]; got = true; }
            else if (have[1] && c >= e.a && c < e.b) {
                double h = E.gbase + E.grid[E.growoff[j + j0 - dj] + (c - e.a)] / conv;
                double q = (h - J.gbase) * conv; v = (short)(q < -32000 ? -32000 : q > 32000 ? 32000 : q + (q >= 0 ? 0.5 : -0.5)); got = true;
            }
            if (double y; !got && (have[0] || have[1]) && shore_corner(J.gx0 + c * st, J.gz0 + j * st, y) == SHORE_LAND) { v = (short)m_floor((y - J.gbase) * conv + 0.5); got = true; }
            row[k] = got ? v : (short)-32768;
        }
        // across a gap between the two: straight from the last value either side
        for (int k = 0; k < n; k++) {
            if (row[k] != -32768) continue;
            int lo = k - 1, hi = k; while (hi < n && row[hi] == -32768) hi++;
            short vl = lo >= 0 ? row[lo] : (hi < n ? row[hi] : 0), vh = hi < n ? row[hi] : vl;
            for (int q = k; q < hi; q++) row[q] = (short)(vl + (vh - vl) * (q - lo) / (double)(hi - lo));
            k = hi;
        }
    }
    J.grid = g; J.growoff = off; J.grow0 = r0; J.grown = rn;
}

// A list kept by section: the main line's sections before kA, then the line's own.
template <class T> static void join_sec(const int* mSec, const T* mItems, const int* eSec, const T* eItems, int kA, int nsec,
                                         const int*& outSec, const T*& outItems, int*& base) {
    int nM = mSec[kA], nE = eSec[nsec];
    int* sec = grab<int>(nsec + 1); T* it = grab<T>(nM + nE);
    for (int k = 0; k <= nsec; k++) sec[k] = k <= kA ? mSec[k] : nM + eSec[k];
    put(it, mItems, nM); put(it + nM, eItems, nE);
    outSec = sec; outItems = it; base = sec;
}

// the track: the main line's stations before s0, then the line's own
static void join_track(const LineData& L, RouteData& CRD) {
    const RouteData& M = route_howard_dempster; const RouteData& E = *L.rd; const int nA = (int)(L.s0 / M.step + 0.5);
    CRD = M; CRD.name = L.name; CRD.n = nA + E.n;
    double* pts = grab<double>(CRD.n * 3L); put(pts, M.pts, nA * 3L); put(pts + nA * 3L, E.pts, E.n * 3L); CRD.pts = pts;
    float* gr = grab<float>(CRD.n * (long)M.noffs); put(gr, M.ground, nA * (long)M.noffs); put(gr + nA * (long)M.noffs, E.ground, E.n * (long)M.noffs); CRD.ground = gr;
    float* tk = grab<float>(CRD.n * (long)ROUTE_TRACKS); put(tk, M.trk, nA * (long)ROUTE_TRACKS); put(tk + nA * (long)ROUTE_TRACKS, E.trk, E.n * (long)ROUTE_TRACKS); CRD.trk = tk;
    float* sb = grab<float>(CRD.n); put(sb, M.sb, nA); put(sb + nA, E.sb, E.n); CRD.sb = sb;
    int ns = 0; for (int i = 0; i < M.nspans; i++) if (M.spans[i].s1 <= L.s0) ns++;
    RouteSpan* sp = grab<RouteSpan>(ns + E.nspans); ns = 0;
    for (int i = 0; i < M.nspans; i++) if (M.spans[i].s1 <= L.s0) sp[ns++] = M.spans[i];
    for (int i = 0; i < E.nspans; i++) sp[ns++] = E.spans[i];
    CRD.spans = sp; CRD.nspans = ns;
    int nst = 0; for (int i = 0; i < M.nstops; i++) if (M.stops[i].s < L.s0) nst++;
    RouteStop* st = grab<RouteStop>(nst + E.nstops); nst = 0;
    for (int i = 0; i < M.nstops; i++) if (M.stops[i].s < L.s0) st[nst++] = M.stops[i];
    for (int i = 0; i < E.nstops; i++) st[nst++] = E.stops[i];
    CRD.stops = st; CRD.nstops = nst;
}
static void join(const LineData& L) {
    const SceneData& MS = scene_howard_dempster; const SceneData& ES = *L.sc; const int kA = (int)(L.s0 / SECTION_LEN + 0.5);
    join_track(L, CRD); join_grid(route_howard_dempster, *L.rd, CRD);
    // the scene: the bulk by section, the main line's before kA; the line's own lists for the rest
    CSC = ES;
    int* base;
    {   // roads and their points
        const int nM = MS.roadSec[kA]; int pM = 0, pE = 0;
        for (int i = 0; i < nM; i++) if (MS.roads[i].first + MS.roads[i].n > pM) pM = MS.roads[i].first + MS.roads[i].n;
        for (int i = 0; i < ES.roadSec[ES.nsec]; i++) if (ES.roads[i].first + ES.roads[i].n > pE) pE = ES.roads[i].first + ES.roads[i].n;
        const SceneRoad* rr; join_sec(MS.roadSec, MS.roads, ES.roadSec, ES.roads, kA, ES.nsec, CSC.roadSec, rr, base);
        SceneRoad* r = (SceneRoad*)rr; for (int i = nM; i < base[ES.nsec]; i++) r[i].first += pM;
        float* p = grab<float>((pM + pE) * 2L); put(p, MS.rpts, pM * 2L); put(p + pM * 2L, ES.rpts, pE * 2L);
        CSC.roads = r; CSC.rpts = p;
    }
    {   // buildings and their outlines
        const int nM = MS.bldSec[kA]; int pM = 0, pE = 0;
        for (int i = 0; i < nM; i++) if (MS.blds[i].first + MS.blds[i].n > pM) pM = MS.blds[i].first + MS.blds[i].n;
        for (int i = 0; i < ES.bldSec[ES.nsec]; i++) if (ES.blds[i].first + ES.blds[i].n > pE) pE = ES.blds[i].first + ES.blds[i].n;
        const SceneBuilding* bb; join_sec(MS.bldSec, MS.blds, ES.bldSec, ES.blds, kA, ES.nsec, CSC.bldSec, bb, base);
        SceneBuilding* b = (SceneBuilding*)bb; for (int i = nM; i < base[ES.nsec]; i++) b[i].first += pM;
        float* p = grab<float>((pM + pE) * 2L); put(p, MS.bpts, pM * 2L); put(p + pM * 2L, ES.bpts, pE * 2L);
        CSC.blds = b; CSC.bpts = p;
    }
    join_sec(MS.treeSec, MS.trees, ES.treeSec, ES.trees, kA, ES.nsec, CSC.treeSec, CSC.trees, base);
    join_sec(MS.lotSec, MS.lots, ES.lotSec, ES.lots, kA, ES.nsec, CSC.lotSec, CSC.lots, base);
    join_sec(MS.stoneSec, MS.stones, ES.stoneSec, ES.stones, kA, ES.nsec, CSC.stoneSec, CSC.stones, base);
    {   // water: the main line's triangles name its own areas, numbered as this line numbers them
        const SceneWaterTri* ww; join_sec(MS.wtriSec, MS.wtris, ES.wtriSec, ES.wtris, kA, ES.nsec, CSC.wtriSec, ww, base);
        SceneWaterTri* w = (SceneWaterTri*)ww;
        for (int i = 0; i < MS.wtriSec[kA]; i++) w[i].area = w[i].area >= 0 && w[i].area < *L.nAreaOfMain ? L.areaOfMain[w[i].area] : -1;
        CSC.wtris = w;
    }
}

// The side tracks of a line whose sections for them are not in the world's list: those it has of that list, in the list's order, and its own after them, each with the section of this line that draws it.
static void join_rails(const LineData& L) {
    const int kA = (int)(L.s0 / SECTION_LEN + 0.5), n = NBRANCH_RAILS_MAIN; const bool fits = *L.railsOf == n;      // (made from another list than this one: only what lies short of the junction)
    SceneRail* r = nullptr; int m = 0;
    for (int pass = 0; pass < 2; pass++) {
        int k = 0, run = 0; bool on = false;              // on: the point before is on the list and runs on to the next
        for (int i = 0; i < n; i++) {
            while (fits && run < *L.nrailRuns && i >= L.railRuns[run][0] + L.railRuns[run][1]) run++;
            const SceneRail& p = BRANCH_RAILS_MAIN[i]; const bool in = fits && run < *L.nrailRuns && i >= L.railRuns[run][0];
            const int sec = in ? L.railSecs[L.railRuns[run][2] + i - L.railRuns[run][0]] : p.sec >= 0 && p.sec < kA ? p.sec : RAIL_NOSEC;
            if (sec == RAIL_NOSEC) { if (pass && on) r[k - 1].next = -1; on = false; continue; }
            if (pass) { r[k] = p; r[k].sec = sec; r[k].next = p.next == i + 1 ? k + 1 : -1; }
            on = p.next == i + 1; k++;
        }
        if (pass && on) r[k - 1].next = -1;
        for (int i = 0; fits && i < *L.nrails; i++) { if (pass) { r[k + i] = L.rails[i]; if (r[k + i].next >= 0) r[k + i].next += k; } }
        k += fits ? *L.nrails : 0;
        if (!pass) { m = k; r = grab<SceneRail>(m + 1); }
    }
    r[m] = SceneRail{0, 0, 0, -1, -1, 0};
    BRANCH_RAILS = r; NBRANCH_RAILS = m;
}

// The computer's trains of the line's own service. Their courses (tools/build_cta_paths.py: the Ravenswood's two, round the Outer and the Inner Loop) turn off the main line and run to the edge of what it shows of
// the branch. On the line itself they are carried on over its own two tracks to its end: from where a course comes onto the southbound track short of the junction to where it leaves the northbound one it is as it
// was, point for point; before it come the points of the line's track in, after it those of its track out, as far apart and numbered 8 and 7 (cta.h); its stops, its fork and its crossovers are moved on by as much.
// Seen from another line (OTHER_RAIL) they run on over it just the same, on its tracks as they are drawn there (LAID).
static CtaPath COURSES[CTA_MAX_PATHS];
static bool course_of(const LineData& L, const char* name) { const char* a = L.course; if (!a) return false; while (*a && *a == *name) { a++; name++; } return !*a; }      // is a course of that name the line's own service
struct RailAt { float x, y, z, tx, tz; bool have, here; };
static RailAt* LAID = nullptr; static int LAID_N = 0;      // where another line's own track and the one beside it lie as they are drawn here: first the one, then the other, a point every RAIL_PITCH metres from s0 on (other_railway)
const double RAIL_PITCH = 7.62, LIST_JOIN = 185.0;
static void join_courses(const LineData& L, const RouteData& R) {
    const double end = route_length(R) - 3; const RouteData& E = *L.rd; const bool own = &R == &CRD;
    auto at = [&](double s, bool in) {
        const Frame f = route_frame(R, s); const V3 p = in ? f.p + f.r * route_southbound(R, s) : f.p; if (own) return p;
        const double q = (s - L.s0) / RAIL_PITCH; const int j = (int)q; const RailAt* A = LAID + (in ? LAID_N : 0); if (j < 1 || j + 2 >= LAID_N || !A[j - 1].have || !A[j].have || !A[j + 1].have || !A[j + 2].have) return p;
        const double u = q - j, u2 = u * u, u3 = u2 * u; auto P = [&](int k) { return V3{A[k].x, A[k].y, A[k].z}; }; const V3 a = P(j), b = P(j + 1), m = (b - P(j - 1)) * 0.5, n = (P(j + 2) - a) * 0.5;      // (a cubic through the points, as the rails are drawn: world.cpp, build_branches)
        return a * (2 * u3 - 3 * u2 + 1) + m * (u3 - 2 * u2 + u) + b * (3 * u2 - 2 * u3) + n * (u3 - u2);
    };
    int n = 0;
    for (int p = 0; p < CTA_NPATHS_MAIN && p < CTA_MAX_PATHS; p++) {
        const CtaPath& P = CTA_PATHS_MAIN[p]; CtaPath& C = COURSES[n++]; C = P;
        if (!course_of(L, P.name)) continue;
        int a = -1, b = -1; for (int k = 0; own && k < P.n; k++) { if (a < 0 && P.pt[k].col == 1 && P.pt[k].s < L.s0 - 4) a = k; if (P.pt[k].col == 0 && P.pt[k].s < L.s0 - 4) b = k; }
        // (seen from another line the junction is that line's, with the switches it has there, which the course goes by: it is kept as far as LIST_JOIN beyond, from where on the tracks of the list are the line's own: tools/branch_on_line.py)
        auto far = [&](int k) { double s, l; route_locate(R, P.pt[k].x, P.pt[k].z, s, l); return s; };
        double cut[2] = {0, 0}; if (!own) { a = 0; while (a < P.n - 1 && (cut[0] = far(a)) > L.s0 + LIST_JOIN) a++; b = P.n - 1; while (b > a && (cut[1] = far(b)) > L.s0 + LIST_JOIN) b--; }
        if (a < 0 || b <= a) continue;
        // the track in and the track out, each from the junction to the end
        const int cap = (int)((end - L.s0) / P.step * 1.05) + 20; float* D[2]; int m[2]; double endAt[2] = {0, 0};
        for (int w = 0; w < 2; w++) {      // 0 in, 1 out: the distances along the line, `step` metres of track apart
            D[w] = (float*)el_alloc(sizeof(float) * (usize)cap); m[w] = 0; double s = own ? P.pt[w ? b : a].s : cut[w]; V3 q = at(s, !w);
            while (m[w] < cap) {
                double ds = P.step; for (int it = 0; it < 3; it++) { const V3 z = at(s + ds, !w) - q; ds *= P.step / m_max(m_sqrt(z.x * z.x + z.z * z.z), 0.5); }
                if (s + ds > end) break;
                s += ds; q = at(s, !w); D[w][m[w]++] = (float)s;
            }
            endAt[w] = s;
        }
        const int n0 = m[0], n1 = b - a + 1, N = n0 + n1 + m[1]; CtaPathPt* pt = grab<CtaPathPt>(N);
        for (int k = 0; k < N; k++) {
            if (k >= n0 && k < n0 + n1) { pt[k] = P.pt[a + k - n0]; continue; }
            const bool in = k < n0; const double s = in ? D[0][n0 - 1 - k] : D[1][k - n0 - n1]; const V3 q = at(s, in);
            pt[k] = CtaPathPt{(float)q.x, (float)q.y, (float)q.z, (float)s, 17.0f, (signed char)(in ? 8 : 7)};
        }
        const float moved = (n0 - a) * P.step; float* st = grab<float>(P.nstops + 2 * E.nstops + 1); int ns = 0;
        auto along = [&](int w, double s) { int k = 0; while (k + 1 < m[w] && D[w][k] < s) k++; return (float)((w ? n0 + n1 + k : n0 - 1 - k) * P.step); };
        for (int i = E.nstops - 1; i >= 0; i--) if (E.stops[i].s < endAt[0]) st[ns++] = along(0, E.stops[i].s);
        for (int i = 0; i < P.nstops; i++) if (P.stops[i] >= a * P.step && P.stops[i] <= b * P.step) st[ns++] = P.stops[i] + moved;
        for (int i = 0; i < E.nstops; i++) if (E.stops[i].s < endAt[1]) st[ns++] = along(1, E.stops[i].s);
        C.pt = pt; C.n = N; C.stops = st; C.nstops = ns;
        if (P.fork > 0) C.fork = P.fork + moved;
        for (int z = 0; z < 2; z++) if (P.xo[2 * z + 1] > P.xo[2 * z]) { C.xo[2 * z] = P.xo[2 * z] + moved; C.xo[2 * z + 1] = P.xo[2 * z + 1] + moved; }
        el_free(D[0]); el_free(D[1]);
    }
    CTA_PATHS = COURSES; CTA_NPATHS = n;
}

// The city about another line, as far as it is seen from this one (far_city.h): an area of the far city made of the other line's own scene, which it goes on pointing into. The rows that are seen (LineView) are put in
// order by the tiles of the wide ground, the buildings by the quarters of a tile. Four bytes a row and some fifty a tile, in hand until another line is chosen.
static FarCity OTHER; static const SceneData* OTHER_SCENE = nullptr;
const SceneData* line_other_scene() { return FAR_CITY[FAR_OTHER] ? OTHER_SCENE : nullptr; }
bool OTHER_CITY = true;      // (for the tools: tools/shot.cpp, OTHERCITY=0)
static const FarCity* other_city(const SceneData& sc, const LineView& V) {
    if (!OTHER_CITY || sc.bldSec[sc.nsec] != V.n[0] || sc.roadSec[sc.nsec] != V.n[1] || sc.treeSec[sc.nsec] != V.n[2]) return nullptr;
    const RouteData& rd = line_route(); const double side = TILE_CELLS * rd.gstep;
    auto each = [&](int k, auto f) {      // the rows seen of the buildings (0), the streets, the trees: which row, and the tile and its quarter that the middle lies in
        for (int b = 0; b < V.bytes[k] * 8; b++) {
            if (!(V.show[k][b >> 3] >> (b & 7) & 1)) continue;
            const int i = V.first[k] + b; double x = 0, z = 0;
            if (k == 2) { x = sc.trees[i].x; z = sc.trees[i].z; }
            else { const int n = k ? sc.roads[i].n : sc.blds[i].n; const float* q = k ? sc.rpts + sc.roads[i].first * 2 : sc.bpts + sc.blds[i].first * 2; for (int p = 0; p < n; p++) { x += q[p * 2] / n; z += q[p * 2 + 1] / n; } }
            const double u = (x - rd.gx0) / side, v = (z - rd.gz0) / side; const int ti = (int)m_floor(u), tj = (int)m_floor(v); f(i, ti, tj, (u - ti >= 0.5 ? 1 : 0) + (v - tj >= 0.5 ? 2 : 0));
        }
    };
    int i0 = 1 << 30, j0 = 1 << 30, i1 = -1, j1 = -1, all[3] = {0, 0, 0};
    for (int k = 0; k < 3; k++) each(k, [&](int, int ti, int tj, int) { if (ti < i0) i0 = ti; if (ti > i1) i1 = ti; if (tj < j0) j0 = tj; if (tj > j1) j1 = tj; all[k]++; });
    if (i1 < i0) return nullptr;
    // how many of each lie in every tile of the rectangle about them; the tiles that have any; and each row in its place
    const int W = i1 - i0 + 1, N = W * (j1 - j0 + 1); struct Count { int n[6], at[6]; }; Count* c = (Count*)el_alloc(sizeof(Count) * (usize)N); memset((void*)c, 0, sizeof(Count) * (usize)N);
    for (int k = 0; k < 3; k++) each(k, [&](int, int ti, int tj, int q) { c[(tj - j0) * W + ti - i0].n[k ? 3 + k : q]++; });
    int cells = 0, at[3] = {0, 0, 0}; for (int t = 0; t < N; t++) { bool any = false; for (int k = 0; k < 6; k++) { int& a = at[k < 4 ? 0 : k - 3]; c[t].at[k] = a; a += c[t].n[k]; any = any || c[t].n[k]; } cells += any; }
    FarCell* C = grab<FarCell>(cells); int* ix[3]; for (int k = 0; k < 3; k++) ix[k] = grab<int>(all[k]);
    int m = 0; for (int t = 0; t < N; t++) { const Count& q = c[t]; if (q.n[0] + q.n[1] + q.n[2] + q.n[3] + q.n[4] + q.n[5]) C[m++] = FarCell{i0 + t % W, j0 + t / W, q.at[0], {q.n[0], q.n[1], q.n[2], q.n[3]}, q.at[4], q.n[4], q.at[5], q.n[5]}; }
    for (int k = 0; k < 3; k++) each(k, [&](int i, int ti, int tj, int q) { ix[k][c[(tj - j0) * W + ti - i0].at[k ? 3 + k : q]++] = i; });
    el_free(c);
    OTHER = FarCity{cells, C, sc.blds, sc.bpts, sc.roads, sc.rpts, sc.trees, {0, 0, 0, 0, 0, nullptr, nullptr, false}, V.seen, V.about, true, false, ix[0], ix[1], ix[2], V.off}; OTHER_SCENE = &sc; return &OTHER;
}

// ---- The other lines' railways (line.h, OtherRailway) ----
OtherRailway OTHER_RAIL = {};
static RouteData ORD[LINE_COUNT];                 // another line's track from the start on, where it is a line of its own
static Vec<SceneRail> ORAIL; static Vec<RailCell> OCELL;      // the one list of all their tracks in the making, and its parts
static unsigned char* WHOSE = nullptr;            // who has each point of the world's list of side tracks: 1 the line in use (or it is a line's own track, which is made of its route), 2 + k the k-th other line, whose sections draw it; 0 neither
int rail_whose(int i) { return WHOSE ? WHOSE[i] : 1; }
static struct { int first, last; V3 at; } GIVEN[8]; static int NGIVEN = 0;      // (chains of BRANCH_RAILS from a point on, and the place where the track is handed over, a little short of that point)
bool rail_given(int i) { for (int k = 0; k < NGIVEN; k++) if (i >= GIVEN[k].first && i <= GIVEN[k].last) return true; return false; }
bool rail_cut(int i, V3& p) { for (int k = 0; k < NGIVEN; k++) if (i == GIVEN[k].first - 1) { p = GIVEN[k].at; return true; } return false; }
const double RAIL_JOIN = 150.0, RAIL_ON = 0.7; const int RK_STEEL = 1, RK_BENT = 2, RK_YARD = 4, RK_FULL = 15 << 3, RK_ALONE = 256, RK_SPAN = 512, RK_WALLED = 1024, RK_GRADED = 8388608, RK_OWN_MAIN = 524288, RK_OWN_EVANSTON = 1048576, RK_THIRD_L = 2097152, RK_THIRD_R = 4194304, RK_DUG = 134217728;      // (a point's kind: scene.h, world.cpp)
static const LineData* line_data(int id) { return id == LINE_EVANSTON ? &line_evanston : id == LINE_RAVENSWOOD ? &line_ravenswood : nullptr; }      // (null: the main line, which the others bring theirs to)
const short* line_rail_sec(int id) { const LineData* L = line_data(id); return L ? L->railSec : nullptr; }
int line_used() { return CUR == &line_evanston ? LINE_EVANSTON : CUR == &line_ravenswood ? LINE_RAVENSWOOD : LINE_MAIN; }
static double ground_from(const LineData* L) {     // LINE_GROUND on that line (line_use)
    if (!L || L->s0 >= ROUTE_HOWARD - 1000) return ROUTE_HOWARD + 150;
    double g = L->s0; for (int i = 0; i < L->rd->nspans; i++) if (L->rd->spans[i].s0 <= g + 50) g = m_max(g, L->rd->spans[i].s1); return g;
}
LineAs::LineAs(int id) : was(LINE), ground(LINE_GROUND) { LINE = id; ASK = line_data(id); LINE_GROUND = ground_from(ASK); }
LineAs::~LineAs() { LINE = was; ASK = line_data(was); LINE_GROUND = ground; }
const RouteData& line_route_of(int id) { return id == line_used() ? line_route() : id == LINE_MAIN ? route_howard_dempster : ORD[id]; }
const SceneData& line_scene_of(int id) { return id == line_used() ? line_scene() : id == LINE_MAIN ? scene_howard_dempster : *line_data(id)->sc; }
double line_shared(int a, int b) { if (a == b) return 1e18; const LineData *A = line_data(a), *B = line_data(b); return m_min(A ? A->s0 : 1e18, B ? B->s0 : 1e18); }
bool line_timetabled(int id) { return id == LINE_MAIN || (line_data(id) && line_data(id)->ttStops); }
static int own_flag(int id) { return id == LINE_MAIN ? RK_OWN_MAIN : id == LINE_EVANSTON ? RK_OWN_EVANSTON : 0; }
static bool track_at(const RouteData& rd, double s, int t, V3& p, V3& along) {      // a line's own track t at s: 0 ours, 1 and on the route's others; false: there is none there
    const double lat = t ? route_track(rd, s, t - 1) : 0; if (lat >= TRACK_ABSENT) return false;
    const Frame f = route_frame(rd, s); p = f.p + f.r * lat; along = f.t; return true;
}
// A point's kind, where the track is a line's own (asked while a LineAs of that line stands): on which of its bridges it lies, over the C&NW's bank (cnw_bank.h), between walls, and the third rail beside it. j: how many points on, for the bents
static int own_kind(const RouteData& rd, double s, int j, int t, const BankOver& over) {
    int k = !line_third_rail(s) ? 0 : t ? RK_THIRD_L : RK_THIRD_R;
    for (int i = 0; i < rd.nspans; i++) if (rd.spans[i].kind == SPAN_BRIDGE && s >= rd.spans[i].s0 && s <= rd.spans[i].s1) { const bool tr = line_trestle(rd.spans[i].s0); k |= RK_STEEL | RK_FULL | (tr || rd.spans[i].s1 - rd.spans[i].s0 > 150 ? (tr || j % 2 == 0 ? RK_BENT : 0) : RK_SPAN); break; }
    if (s > over.a - 0.1 && s < over.b - 0.1) k = (s > over.a + 0.1 ? k & ~RK_BENT : k) | RAIL_BANK_SPAN;
    // (a fill of two metres and more stands between concrete walls: world.cpp, walled. The main line's as far as Howard Street; a line of its own's, or where that turns off well short of Howard only at the foot of its structure)
    const bool fills = line_on_main(s) ? s < ROUTE_HOWARD - 70 : !line_parted() || s < LINE_GROUND + 300;
    if (!(k & RK_STEEL) && fills && route_frame(rd, s).p.y - 0.55 - (route_ground(rd, s, rd.noffs / 2) + route_ground(rd, s, rd.noffs / 2 - 1)) / 2 > 2.0) k |= RK_WALLED;
    return k;
}
// Short of `own`: every track of that line from s0 on, a point every RAIL_PITCH metres of it, and the chains of `beside` (side tracks beside it, from another list) are held against the tracks that are here already: the line in use's own,
// those of the list of side tracks, and those of the other lines before this one. What has such a track under it, to within RAIL_ON of its middle, is left out (a crossover between two of them has its own way: it covers no more than a point
// or two). Each length of the line's that is left runs from the end of the list's track before it to the end of the one after it, and is drawn over to either within RAIL_JOIN metres, for the two were laid from the same map by two tools
// and lie up to a metre and a half and a few decimetres of height apart.
static void other_tracks(const OtherLine& O, const SceneRail* beside, int nbeside) {
    const LineAs as(O.line); const RouteData& rd = *O.rd; const double s0 = O.s0, s1 = m_min(O.s1, O.own); const bool stops = O.s1 <= O.own, parts = !CUR || s0 <= CUR->s0;      // (stops: nothing of it goes on beyond s1; parts: it leaves the track of the line in use)
    const RouteData& R = line_route(); const int N = (int)((s1 - s0) / RAIL_PITCH) + 1, T = 1 + ROUTE_TRACKS, nr = N * T, all = nr + nbeside, n0 = ORAIL.n, nb = NBRANCH_RAILS;
    RailAt* q = (RailAt*)el_alloc(sizeof(RailAt) * (usize)(all + 1)); double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30;
    for (int i = 0; i < all; i++) {
        RailAt& a = q[i]; a = RailAt{0, 0, 0, 0, 1, false, false};
        if (i < nr) {
            const double s = s0 + (i % N) * RAIL_PITCH; V3 p, t; if (!track_at(rd, s, i / N, p, t)) continue;
            a = RailAt{(float)p.x, (float)p.y, (float)p.z, (float)t.x, (float)t.z, true, parts && s < s0 + LIST_JOIN};      // (as far as LIST_JOIN the junction is the line in use's, with the switches it has there)
        } else {
            const int k = i - nr; const SceneRail& p = beside[k]; const int o = p.next >= 0 ? p.next : k && beside[k - 1].next == k ? k - 1 : -1; if (o < 0 || (p.kind & (RK_OWN_MAIN | 8192))) continue;      // (none of the main line's own tracks, nor what lies in a tunnel)
            const double dx = beside[o].x - p.x, dz = beside[o].z - p.z, l = m_max(m_sqrt(dx * dx + dz * dz), 1e-6); a = RailAt{p.x, p.y, p.z, (float)(dx / l), (float)(dz / l), true, false};
        }
        x0 = m_min(x0, (double)a.x); x1 = m_max(x1, (double)a.x); z0 = m_min(z0, (double)a.z); z1 = m_max(z1, (double)a.z);
        double s, lat; route_locate(R, a.x, a.z, s, lat);                                        // (on one of the tracks of the line in use)
        if (s > 1 && s < route_length(R) - 1 && m_abs(lat) < 40 && m_abs(route_frame(R, s).p.y - a.y) < 2.6) for (int k = -1; k < ROUTE_TRACKS; k++) { const double l = k < 0 ? 0 : route_track(R, s, k); if (l < TRACK_ABSENT && m_abs(lat - l) < RAIL_ON) a.here = true; }
    }
    // the tracks that are here: the points of the list in use, and after them those of the lines before this one
    auto pt = [&](int i) -> const SceneRail& { return i < nb ? BRANCH_RAILS[i] : ORAIL[i - nb]; }; auto next = [&](int i) { const int n = pt(i).next; return n < 0 || i < nb ? n : n + nb; }; auto there = [&](int i) { return i >= nb || (rail_here(i) && !rail_given(i)); };
    // the places by squares of 16 m, and every point of those held against the places about it; and the list's ends there
    const double C = 16.0; const int nx = (int)((x1 - x0) / C) + 3, nz = (int)((z1 - z0) / C) + 3; int* head = (int*)el_alloc(sizeof(int) * (usize)(nx * nz + all + 2 * nr)); int *after = head + nx * nz, *of = after + all; float* off = (float*)(of + nr); for (int i = 0; i < nx * nz; i++) head[i] = -1; for (int i = 0; i < nr; i++) { of[i] = -1; off[i] = 1e9f; }
    for (int i = 0; i < all; i++) if (q[i].have) { int& h = head[((int)((q[i].z - z0) / C) + 1) * nx + (int)((q[i].x - x0) / C) + 1]; after[i] = h; h = i; }
    static int ends[1024]; int nends = 0;
    for (int i = 0; i < nb + n0; i++) {
        const SceneRail& p = pt(i); if (p.x < x0 - 8 || p.x > x1 + 8 || p.z < z0 - 8 || p.z > z1 + 8 || (p.kind & 8192) || !there(i)) continue;
        if (i < nb && (p.next < 0 || !there(p.next) || i == 0 || BRANCH_RAILS[i - 1].next != i || !there(i - 1)) && nends < 1024) ends[nends++] = i;
        const int ci = (int)((p.x - x0) / C) + 1, cj = (int)((p.z - z0) / C) + 1;
        for (int j = cj - 1; j <= cj + 1; j++) for (int c = ci - 1; c <= ci + 1; c++) if (j >= 0 && j < nz && c >= 0 && c < nx) for (int k = head[j * nx + c]; k >= 0; k = after[k]) {
            RailAt& a = q[k]; const double dx = p.x - a.x, dz = p.z - a.z; const double d2 = dx * dx + dz * dz; if (d2 < 4.6 * 4.6 && m_abs(dx * a.tz - dz * a.tx) < RAIL_ON && m_abs(p.y - a.y) < 2.6) { a.here = true; if (k < nr && d2 < off[k]) { off[k] = (float)d2; of[k] = i; } }
        }
    }
    for (int k = 0; k < nr; k++) if (of[k] >= 0) {                  // (such a place is on the list's track: the nearest place of that)
        RailAt& a = q[k]; double best = 1e9; const V3 c = {a.x, a.y, a.z}; for (int e = 0; e < 2; e++) {
            const int i = of[k] - e; if (i < 0 || next(i) != i + 1) continue; const SceneRail &p = pt(i), &r = pt(i + 1); const double dx = r.x - p.x, dz = r.z - p.z, u = m_clamp(((c.x - p.x) * dx + (c.z - p.z) * dz) / m_max(dx * dx + dz * dz, 1e-6), 0, 1);
            const double x = p.x + dx * u, z = p.z + dz * u, d2 = (x - c.x) * (x - c.x) + (z - c.z) * (z - c.z); if (d2 < best) { best = d2; a.x = (float)x; a.y = (float)(p.y + (r.y - p.y) * u); a.z = (float)z; }
        }
    }
    auto put = [&](double x, double y, double z, int kind, bool on) { ORAIL.push(SceneRail{(float)x, (float)z, (float)y, on ? ORAIL.n + 1 : -1, 0, kind}); };
    auto sm = [](double u) { u = m_clamp(u, 0, 1); return u * u * (3 - 2 * u); };
    const BankOver over = bank_over(rd, s0, 2 * RAIL_PITCH);      // (over the C&NW's bank it is on a bridge of its own: cnw_bank.h)
    for (int t = 0; t < T; t++) {
        RailAt* p = q + t * N; auto open = [&](int j) { return p[j].have && !p[j].here; };
        for (int j = 0; j < N;) {
            if (!open(j)) { j++; continue; }
            int b = j, miss = 0; for (int k = j; k < N && p[k].have && miss < 4; k++) { if (open(k)) { b = k; miss = 0; } else miss++; }      // (a track that only crosses it covers a point or two)
            const int a = j; j = b + 1; if (b - a < 4) continue;
            // the ends: the list's track's end nearest to the last place before it that has one, and the first after it; or at `own` the place where that line's sections take it on
            double at[2] = {s0 + a * RAIL_PITCH, s0 + b * RAIL_PITCH}, dl[2] = {0, 0}, dy[2] = {0, 0}; V3 E[2], along; bool joined[2] = {false, false};
            for (int e = 0; e < 2; e++) {
                const int m = e ? b + 1 : a - 1; if (m >= N && !stops && track_at(rd, s1, t, E[e], along)) { at[e] = s1; joined[e] = true; continue; }
                if (m < 0 || m >= N || !p[m].have) continue;
                double best = 12; int at_ = -1; for (int k = 0; k < nends; k++) { const SceneRail& v = BRANCH_RAILS[ends[k]]; const double dx = v.x - p[m].x, dz = v.z - p[m].z, d = m_sqrt(dx * dx + dz * dz); if (d < best && m_abs(dx * p[m].tz - dz * p[m].tx) < 2.2 && m_abs(v.y - p[m].y) < 2.6) { best = d; at_ = ends[k]; } }
                const RailAt& c = p[m]; E[e] = at_ >= 0 ? V3{BRANCH_RAILS[at_].x, BRANCH_RAILS[at_].y, BRANCH_RAILS[at_].z} : V3{c.x, c.y, c.z}; joined[e] = true;
                at[e] = s0 + m * RAIL_PITCH + (E[e].x - c.x) * c.tx + (E[e].z - c.z) * c.tz;
                const Frame f = route_frame(rd, at[e]); const double lat = t ? route_track(rd, at[e], t - 1) : 0; const V3 o = f.p + f.r * lat; dl[e] = (E[e].x - o.x) * f.r.x + (E[e].z - o.z) * f.r.z; dy[e] = E[e].y - o.y;
            }
            const double J = m_min(RAIL_JOIN, (at[1] - at[0]) / 2); const bool stop = t == 0 && b == N - 1 && stops && s1 < route_length(rd) - 10;
            if (joined[0]) put(E[0].x, E[0].y, E[0].z, own_kind(rd, at[0], a, t, over), true);
            for (int k = a; k <= b; k++) {
                const double s = s0 + k * RAIL_PITCH; if ((joined[0] && s < at[0] + 2.5) || (joined[1] && s > at[1] - 2.5)) continue;
                const double w0 = joined[0] ? 1 - sm((s - at[0]) / J) : 0, w1 = joined[1] ? 1 - sm((at[1] - s) / J) : 0; const Frame f = route_frame(rd, s); const double lat = (t ? route_track(rd, s, t - 1) : 0) + dl[0] * w0 + dl[1] * w1; const V3 o = f.p + f.r * lat;
                put(o.x, o.y + dy[0] * w0 + dy[1] * w1, o.z, own_kind(rd, s, k, t, over) | (k == b && stop ? RK_ALONE : 0), k < b || joined[1]);
                p[k].x = (float)o.x; p[k].y = (float)(o.y + dy[0] * w0 + dy[1] * w1); p[k].z = (float)o.z;
            }
            if (joined[1]) put(E[1].x, E[1].y, E[1].z, own_kind(rd, at[1], b, t, over), false); else if (ORAIL.n > n0) ORAIL[ORAIL.n - 1].next = -1;
        }
    }
    for (int i = 0; i < nbeside;) {                                                             // the side tracks beside it, whole, but for those that are here already
        int e = i, on = 0, have = 0; for (;; e++) { have += q[nr + e].have; on += q[nr + e].have && q[nr + e].here; if (beside[e].next != e + 1) break; }
        if (have >= 2 && on * 2 <= have) for (int k = i; k <= e; k++) { const SceneRail& p = beside[k]; put(p.x, p.y, p.z, p.kind & RK_YARD ? p.kind & ~(RK_GRADED | RK_FULL) : p.kind, k < e); }
        i = e + 1;
    }
    for (int i = n0, k = 0; i < ORAIL.n; i++) {                                                 // the square each piece lies in
        const SceneRail& o = ORAIL[ORAIL[i].next >= 0 ? ORAIL[i].next : i]; const int ci = (int)m_floor((ORAIL[i].x + o.x) / 2 / RAIL_CELL), cj = (int)m_floor((ORAIL[i].z + o.z) / 2 / RAIL_CELL);
        auto is = [&](int c) { return c < OCELL.n && OCELL[c].of < 0 && OCELL[c].i == ci && OCELL[c].j == cj; }; if (!is(k)) { k = 0; while (k < OCELL.n && !is(k)) k++; }
        if (k == OCELL.n) OCELL.push(RailCell{-1, ci, cj});
        ORAIL[i].sec = RAIL_SEC + k;
    }
    LAID = q; LAID_N = N; el_free(head);
}
// From `own` on that line's sections, each a part: its own tracks, a point at either end of a section and every 200 / 26 m between, and the side tracks that it has in those sections and the line in use has not (rail_whose), filed as that
// line files them. They are what is seen of a section from far off; near the eye src/world.cpp lays the section itself.
static void other_sections(int of) {
    const OtherLine& O = OTHER_RAIL.of[of]; if (O.own >= O.s1) return;
    const LineAs as(O.line); const RouteData& rd = *O.rd; const int k0 = (int)(O.own / SECTION_LEN + 0.5), k1 = (int)((O.s1 - 1) / SECTION_LEN) + 1, c0 = OCELL.n, P = 26, last = (k1 - k0) * P;
    for (int k = k0; k < k1; k++) OCELL.push(RailCell{of, k, 0});
    const double st = SECTION_LEN / P; const BankOver over = bank_over(rd, O.own, 2 * st); const bool cut = O.s1 < route_length(rd) - 10;      // (cut: the line goes on, out of sight)
    for (int t = 0; t <= ROUTE_TRACKS; t++) {
        bool on = false; V3 was = {0, 0, 0};                     // (the point before is there and runs on to this one)
        for (int j = 0; j <= last; j++) {
            const double s = m_min(O.own + j * st, O.s1); const bool end = s >= O.s1 || j == last; V3 p, along;
            if (!track_at(rd, s, t, p, along)) {                 // (it ends; or the route goes on with it as another of its tracks: on to where that begins)
                if (!on) continue; on = false; ORAIL[ORAIL.n - 1].next = -1;
                for (int o = 1; o <= ROUTE_TRACKS; o++) { V3 q; if (o == t || !track_at(rd, s, o, q, along) || track_at(rd, s - st, o, p, along) || m_abs((q.x - was.x) * along.z - (q.z - was.z) * along.x) > 0.8) continue; const SceneRail& a = ORAIL[ORAIL.n - 1]; ORAIL[ORAIL.n - 1].next = ORAIL.n; ORAIL.push(SceneRail{(float)q.x, (float)q.z, (float)q.y, -1, a.sec, a.kind}); break; }
            }
            else { ORAIL.push(SceneRail{(float)p.x, (float)p.z, (float)p.y, end ? -1 : ORAIL.n + 1, RAIL_SEC + c0 + (j < last ? j / P : k1 - k0 - 1), own_kind(rd, s, j, t, over) | own_flag(O.line) | RK_FULL | (end && cut ? RK_ALONE : 0)}); on = true; was = p; }
            if (end) break;
        }
    }
    const short* sec = line_rail_sec(O.line);
    for (int i = 0; i < NBRANCH_RAILS_MAIN; i++) {
        const SceneRail& p = BRANCH_RAILS_MAIN[i]; if (WHOSE[i] != 2 + of) continue;
        auto add = [&](int k, int at, bool on) { const SceneRail& r = BRANCH_RAILS_MAIN[k]; ORAIL.push(SceneRail{r.x, r.z, r.y, on ? ORAIL.n + 1 : -1, RAIL_SEC + c0 + (sec ? sec[at] : BRANCH_RAILS_MAIN[at].sec) - k0, r.kind & RK_YARD ? r.kind & ~(RK_GRADED | RK_FULL) : r.kind}); };
        const bool on = p.next == i + 1, was = i && BRANCH_RAILS_MAIN[i - 1].next == i && WHOSE[i - 1] == 2 + of; if (on || was) add(i, i, on);
        if (on && WHOSE[i + 1] != 2 + of) add(i + 1, i, false);      // (on to the first point that another has)
    }
}
bool other_station(int k, const SceneStation& st) {
    const OtherLine& O = OTHER_RAIL.of[k]; if (st.s < O.s0 || st.s > O.s1 || !st.name) return false;
    const V3 p = route_frame(*O.rd, st.s).p;
    for (int j = -1; j < k; j++) {
        const SceneData& sc = j < 0 ? line_scene() : *OTHER_RAIL.of[j].sc; const RouteData& rd = j < 0 ? line_route() : *OTHER_RAIL.of[j].rd;
        for (int i = 0; i < sc.nstations; i++) {
            const SceneStation& q = sc.stations[i]; if (!q.name || q.s > route_length(rd) || (j >= 0 && (q.s < OTHER_RAIL.of[j].s0 || q.s > OTHER_RAIL.of[j].s1))) continue;
            const char *a = q.name, *b = st.name; while (*a && *a == *b) { a++; b++; } if (*a != *b) continue;
            const V3 d = route_frame(rd, q.s).p - p; if (d.x * d.x + d.z * d.z < 150 * 150) return false;
        }
    }
    return true;
}
bool OTHER_TRACKS = true;      // (for the tools: tools/shot.cpp, OTHERTRACKS=0)
// The side tracks that are drawn with another line's railway short of its `own`: that line's own list (its yard), and after them what of the world's list nobody has (WHOSE: too far from the line in use) and lies within AREA of the
// junction, the same place for every line, or of `mid`, the middle of what is seen of the other line, but for the lines' own tracks. (The Ravenswood had only what lay about the main line's middle, up by Howard Street: the C&NW's bank ended south of Diversey Avenue there.)
// A length at a time, from the last point that is there of the track to the next one, so that the two go on into one another.
static int beside_other(const SceneRail* own, int nown, V3 mid, SceneRail* out) {
    const double AREA = 6000; const V3 part = route_frame(route_howard_dempster, line_ravenswood.s0).p; int n = 0;
    auto about = [&](const SceneRail& p, V3 c) { return m_abs(p.x - c.x) < AREA && m_abs(p.z - c.z) < AREA; };
    for (int i = 0; i < nown; i++) { if (out) out[n] = own[i]; n++; }
    for (int i = 0; i < NBRANCH_RAILS_MAIN;) {
        int e = i; bool in = false; for (;; e++) { const SceneRail& p = BRANCH_RAILS_MAIN[e]; in = in || about(p, part) || about(p, mid); if (p.next != e + 1) break; }
        for (int a = i; in && a <= e;) {
            if (WHOSE[a]) { a++; continue; }
            int b = a; while (b < e && !WHOSE[b + 1]) b++;
            const int u = a > i ? a - 1 : a, v = b < e ? b + 1 : b; if (v > u) for (int k = u; k <= v; k++) { if (out) { out[n] = BRANCH_RAILS_MAIN[k]; out[n].next = k < v ? n + 1 : -1; } n++; }
            a = b + 1;
        }
        i = e + 1;
    }
    return n;
}
// Is a point of the world's list on the list of the line in use? (Of the Ravenswood's as join_rails has it; or it lies in that line's own bed: the branch as the main line has it, and the crossovers at the junction that its own way across takes the place of.)
static bool rail_used(int i) {
    const SceneRail& p = BRANCH_RAILS_MAIN[i]; if (!CUR || CUR->railSec) return (CUR ? CUR->railSec[i] : p.sec) != RAIL_NOSEC;
    const LineData& L = *CUR; for (int k = 0; k < *L.nrailRuns && i >= L.railRuns[k][0]; k++) if (i < L.railRuns[k][0] + L.railRuns[k][1]) return L.railSecs[L.railRuns[k][2] + i - L.railRuns[k][0]] != RAIL_NOSEC;
    if (p.sec >= 0 && p.sec < (int)(L.s0 / SECTION_LEN + 0.5)) return true;
    if (m_abs(p.x - 1660) > 600 || m_abs(p.z - 8500) > 400) return false;
    double s, l; route_locate(CRD, p.x, p.z, s, l); return s > L.s0 && s < L.s0 + 400 && l > route_left(CRD, s) - 5 && l < 5;
}
// From where on a line's own track is laid as that line has it, seen from another (OtherLine::own): north of Howard Street, the first section boundary past the last place where one of its tracks runs beside one of another line's, no more than OWN_CLEAR from it
const double OWN_CLEAR = 4.3, OWN_LOOK = 2500;
static double own_from(int id) {
    const RouteData& rd = line_route_of(id); double last = ROUTE_HOWARD; if (route_length(rd) < last) return 1e9;
    for (int k = 0; k < LINE_COUNT; k++) {
        const RouteData& R = line_route_of(k); if (k == id || route_length(R) < ROUTE_HOWARD) continue;
        for (double s = ROUTE_HOWARD; s < ROUTE_HOWARD + OWN_LOOK; s += 5) for (int t = 0; t <= ROUTE_TRACKS; t++) {
            V3 p, along; if (!track_at(rd, s, t, p, along)) continue;
            double q, lat; route_locate(R, p.x, p.z, q, lat); if (m_abs(route_frame(R, q).p.y - p.y) > 2.6) continue;
            for (int j = 0; j <= ROUTE_TRACKS; j++) { const double l = j ? route_track(R, q, j - 1) : 0; if (l < TRACK_ABSENT && m_abs(lat - l) < OWN_CLEAR) last = m_max(last, s); }
        }
    }
    return (m_floor(last / SECTION_LEN) + 1) * SECTION_LEN;
}
const double RAILS_SEEN = 12600;      // m: the free camera flies 6 km off the line in use (src/sim.cpp, FREE_REACH) and sees the ground as far as 6.6 km off (src/world.cpp): another line is there as near as this to the one in use
static void other_lines() {
    for (int id = 1; id < LINE_COUNT; id++) if (id != LINE) join_track(*line_data(id), ORD[id]);
    OTHER_RAIL = OtherRailway{}; NGIVEN = 0; WHOSE = nullptr; if (!OTHER_CITY || !OTHER_TRACKS) return;
    OtherRailway& A = OTHER_RAIL; ORAIL.n = OCELL.n = 0; WHOSE = grab<unsigned char>(NBRANCH_RAILS_MAIN + 1);
    for (int id = 0; id < LINE_COUNT; id++) {
        if (id == LINE) continue;
        const LineData* L = line_data(id); OtherLine& o = A.of[A.lines++]; o = OtherLine{id, &line_route_of(id), L ? L->sc : &scene_howard_dempster, L ? L->s0 : CUR->s0, 0, own_from(id), nullptr, 0}; o.s1 = route_length(*o.rd) - 0.5;
        if (!L) {                                                // (the main line goes on to Milwaukee: as far as the last of its sections that is near enough to this line's own track)
            const RouteData& E = *CUR->rd; double far = o.s0; for (double s = o.s0; s < o.s1; s += SECTION_LEN) { const V3 p = route_frame(*o.rd, s).p; for (int j = 0; j < E.n; j += 8) { const double x = E.pts[j * 3] - p.x, z = E.pts[j * 3 + 2] - p.z; if (x * x + z * z < RAILS_SEEN * RAILS_SEEN) { far = s + SECTION_LEN; break; } } }
            o.s1 = m_min(o.s1, far);
        }
        int c0 = 0, c1; while (c0 < o.sc->ncross && o.sc->cross[c0].s < o.s0) c0++; c1 = c0; while (c1 < o.sc->ncross && o.sc->cross[c1].s < o.s1) c1++; o.cross = o.sc->cross + c0; o.ncross = c1 - c0;
        // its own track on the list of side tracks, from `own` on
        for (int i = 0; i < NBRANCH_RAILS && o.own < o.s1; i++) {
            if (!(BRANCH_RAILS[i].kind & own_flag(id)) || !rail_here(i)) continue;
            const V3 p = {BRANCH_RAILS[i].x, BRANCH_RAILS[i].y, BRANCH_RAILS[i].z}; double s, l; route_locate(*o.rd, p.x, p.z, s, l); if (s < o.own) continue;
            int e = i; while (BRANCH_RAILS[e].next == e + 1) e++;
            V3 at = p; double best = 1; for (int t = 0; t <= ROUTE_TRACKS; t++) { V3 a, d; if (!track_at(*o.rd, o.own, t, a, d)) continue; const double off = m_abs((p.x - a.x) * d.z - (p.z - a.z) * d.x); if (off < best) { best = off; at = a; } }
            if (NGIVEN < 8) { GIVEN[NGIVEN].first = i; GIVEN[NGIVEN].last = e; GIVEN[NGIVEN++].at = at; }
            i = e;
        }
    }
    auto sections = [&](const OtherLine& o, int i) { const short* sec = line_rail_sec(o.line); const int k = sec ? sec[i] : BRANCH_RAILS_MAIN[i].sec; return o.own < o.s1 && k >= (int)(o.own / SECTION_LEN + 0.5) && k < (int)((o.s1 - 1) / SECTION_LEN) + 1; };      // (is a point of the world's list in the sections that are laid as that line has them)
    for (int i = 0; i < NBRANCH_RAILS_MAIN; i++) { WHOSE[i] = (BRANCH_RAILS_MAIN[i].kind & (RK_OWN_MAIN | RK_OWN_EVANSTON)) || rail_used(i); for (int k = 0; k < A.lines && !WHOSE[i]; k++) if (sections(A.of[k], i)) WHOSE[i] = (unsigned char)(2 + k); }
    for (int k = 0; k < A.lines; k++) {
        const OtherLine& o = A.of[k]; const LineData* L = line_data(o.line); SceneRail* beside = nullptr; int n = 0;
        if (o.s0 < ROUTE_HOWARD - 1000) {                        // (what stands beside its squares: a line that parts at Howard Street has its sections from there on)
            const V3 mid = route_frame(*o.rd, L ? L->s0 : (o.s0 + ROUTE_HOWARD + 2500) / 2).p; const SceneRail* own = L ? L->rails : nullptr; const int nown = own ? *L->nrails : 0;
            n = beside_other(own, nown, mid, nullptr); beside = (SceneRail*)el_alloc(sizeof(SceneRail) * (usize)(n + 1)); beside_other(own, nown, mid, beside);
        }
        other_tracks(o, beside, n); if (beside) el_free(beside);
        if (L && L->course) join_courses(*L, *o.rd);
        el_free(LAID); LAID = nullptr; other_sections(k);
    }
    // Where the land stands over a track's bed it lies in a cutting (src/world.cpp, RAIL_DUG): the line in use's ground is not cut down to the other lines' tracks as their own is. Not on a bridge, nor where the height is given by the ground
    const double BED = 0.45, OVER = 0.20;      // (m: as high over the bed the land may lie, and the ties still stand out of it)
    for (int i = 0; i < ORAIL.n; i++) { SceneRail& p = ORAIL[i]; if (!(p.kind & (RK_STEEL | RK_YARD | 8192)) && grid_height(line_route(), p.x, p.z) > p.y - BED + OVER) p.kind |= RK_DUG; }
    SceneRail* r = grab<SceneRail>(ORAIL.n + 1); put(r, ORAIL.d, ORAIL.n); r[ORAIL.n] = SceneRail{0, 0, 0, -1, -1, 0}; RailCell* c = grab<RailCell>(OCELL.n); put(c, OCELL.d, OCELL.n);
    A.rails = r; A.n = ORAIL.n; A.cells = c; A.ncells = OCELL.n; ORAIL.release(); OCELL.release();
}

// The North Shore's timetable, one whichever line is driven: the main line's, in which a run that goes off the main line, or comes onto it, where another line leaves it (the Shore Line's, at Howard Street) is that line's own run, from that
// line's own timetable and on its track (TtTrain::way). The same run in the two: its number, its days and its direction; and that line's goes on past there.
static void one_timetable() {
    auto stops = [](const TtTrain* t, int n) { int most = 0; for (int i = 0; i < n; i++) if (t[i].first + t[i].n > most) most = t[i].first + t[i].n; return most; };
    auto far = [](const TtStop* st, const TtTrain& t) { return m_max((double)st[t.first].s, (double)st[t.first + t.n - 1].s); };
    int ns = stops(TT_TRAINS_MAIN, TT_NTRAINS_MAIN), all = ns; for (int id = 1; id < LINE_COUNT; id++) if (const LineData& L = *line_data(id); L.ttStops) all += stops(L.ttTrains, *L.ttN);
    TtStop* st = grab<TtStop>(all); TtTrain* tr = grab<TtTrain>(TT_NTRAINS_MAIN); put(st, TT_STOPS_MAIN, ns); put(tr, TT_TRAINS_MAIN, TT_NTRAINS_MAIN);
    for (int id = 1; id < LINE_COUNT; id++) {
        const LineData& L = *line_data(id); if (!L.ttStops) continue;
        const int n = stops(L.ttTrains, *L.ttN); const double off = L.s0 + 500; put(st + ns, L.ttStops, n);
        for (int i = 0; i < TT_NTRAINS_MAIN; i++) {
            TtTrain& T = tr[i]; if (T.way != LINE_MAIN || far(st, T) > off) continue;
            for (int j = 0; j < *L.ttN; j++) { const TtTrain& E = L.ttTrains[j]; if (E.no == T.no && E.days == T.days && E.season == T.season && E.dir == T.dir && far(L.ttStops, E) > off) { T = E; T.first += ns; T.way = (unsigned char)id; break; } }
        }
        ns += n;
    }
    TT_STOPS = st; TT_TRAINS = tr; TT_NTRAINS = TT_NTRAINS_MAIN;
}

void line_use(int id) {
    for (int i = 0; i < NOWNED; i++) el_free(OWNED[i]);
    NOWNED = 0; CUR = nullptr;
    LINE = id; LINE_GEN++;
    BRANCH_RAILS = BRANCH_RAILS_MAIN; NBRANCH_RAILS = NBRANCH_RAILS_MAIN; BRANCH_SEC = nullptr;
    NSL_PLATS = NSL_PLATS_MAIN; NNSL_PLATS = NNSL_PLATS_MAIN;
    CTA_PATHS = CTA_PATHS_MAIN; CTA_NPATHS = CTA_NPATHS_MAIN;
    one_timetable();
    if (id == LINE_EVANSTON) CUR = &line_evanston;
    if (id == LINE_RAVENSWOOD) CUR = &line_ravenswood;
    ASK = CUR;
    LINE_GROUND = ROUTE_HOWARD + 150; FAR_CITY[FAR_OTHER] = nullptr;
    if (!CUR) { LINE = LINE_MAIN; FAR_CITY[FAR_OTHER] = other_city(*line_ravenswood.sc, *line_ravenswood.toMain); other_lines(); return; }
    if (CUR->s0 < ROUTE_HOWARD - 1000) {           // a line that leaves the 'L' well short of Howard: from the end of the structure it leaves it on
        LINE_GROUND = CUR->s0;
        for (int i = 0; i < CUR->rd->nspans; i++) if (CUR->rd->spans[i].s0 <= LINE_GROUND + 50) LINE_GROUND = m_max(LINE_GROUND, CUR->rd->spans[i].s1);
    }
    join(*CUR);
    BRANCH_SEC = CUR->railSec;                     // (the side tracks are the world's, one list: this line's sections for them)
    if (CUR->rails) join_rails(*CUR);
    if (CUR->course) join_courses(*CUR, CRD);
    FAR_CITY[FAR_OTHER] = CUR->ofMain ? other_city(scene_howard_dempster, *CUR->ofMain) : other_city(*line_ravenswood.sc, *line_ravenswood.toMain);
    NSL_PLATS = CUR->plats; NNSL_PLATS = *CUR->nplats;
    other_lines();
}
const RouteData& line_route() { return CUR ? CRD : route_howard_dempster; }
const SceneData& line_scene() { return CUR ? CSC : scene_howard_dempster; }
bool line_on_main(double s) { return !ASK || s < ASK->s0; }
int line_streets(const float** runs) { *runs = ASK ? ASK->streets : nullptr; return ASK && ASK->streets ? *ASK->nstreets : 0; }
double line_cta_end() { return ASK ? ASK->ctaEnd : 0; }
bool line_parted() { return ASK && ASK->s0 < ROUTE_HOWARD - 1000; }
const RouteData& line_through() { return CUR && CUR->s0 >= ROUTE_HOWARD - 1000 ? CRD : route_howard_dempster; }
const SceneData& line_through_scene() { return CUR && CUR->s0 >= ROUTE_HOWARD - 1000 ? CSC : scene_howard_dempster; }
bool line_own_course(const char* name) { return ASK && course_of(*ASK, name); }
const char* line_course() { return ASK && ASK->course ? ASK->course : ""; }
int line_cta_cars(bool rush) { return !ASK ? 0 : rush ? ASK->carsRush : ASK->carsOther; }
int line_course_cars(const char* name, bool rush) { return !course_of(line_ravenswood, name) ? 0 : rush ? line_ravenswood.carsRush : line_ravenswood.carsOther; }
bool line_trestle(double s0) { return ASK && ASK->trestle > 0 && m_abs(ASK->trestle - s0) < 1; }
double line_slim(double s) { return !ASK || ASK->slim1 <= 0 ? 0 : m_clamp(m_min(s - ASK->slim0, ASK->slim1 - s) / 15 + 1, 0, 1); }      // (eased over 15 m, a bay, either end)
double line_split() { return ASK ? ASK->s0 : 1e18; }
bool line_third_rail(double s) {
    if (!ASK || s < ASK->s0) return s < third_rail_end();
    int kind = 0;
    for (int i = 0; i < *ASK->npower; i++) if (s >= ASK->power[i * 2]) kind = (int)ASK->power[i * 2 + 1];
    return kind == 0;
}
