// Lines joined from the main line's data and their own (see line.h).
#include "line.h"
#include "world.h"
#include "cta.h"
#include "nsl.h"
#include "far_city.h"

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
static void* OWNED[48]; static int NOWNED = 0; // what was allocated for it

template <class T> static T* grab(long n) {
    T* p = (T*)el_alloc(sizeof(T) * (usize)(n > 0 ? n : 1));
    if (NOWNED < 48) OWNED[NOWNED++] = p;
    return p;
}
template <class T> static void put(T* to, const T* from, long n) { if (n > 0) memcpy((void*)to, (const void*)from, sizeof(T) * (usize)n); }

// The wide ground of the two, on the main line's lattice: each row from the leftmost column either stores to the
// rightmost, the main line's values where it has them, the other's where it does not, and straight across any gap
// between the two (columns neither stores, far from both lines).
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

static void join(const LineData& L) {
    const RouteData& M = route_howard_dempster; const SceneData& MS = scene_howard_dempster;
    const RouteData& E = *L.rd; const SceneData& ES = *L.sc;
    const int kA = (int)(L.s0 / SECTION_LEN + 0.5), nA = (int)(L.s0 / M.step + 0.5);
    // the track: the main line's stations before s0, then the line's own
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
    join_grid(M, E, CRD);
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
static CtaPath COURSES[CTA_MAX_PATHS];
static void join_courses(const LineData& L) {
    const double end = route_length(CRD) - 3; const RouteData& E = *L.rd;
    auto at = [&](double s, bool in) { const Frame f = route_frame(CRD, s); return in ? f.p + f.r * route_southbound(CRD, s) : f.p; };
    int n = 0;
    for (int p = 0; p < CTA_NPATHS_MAIN && p < CTA_MAX_PATHS; p++) {
        const CtaPath& P = CTA_PATHS_MAIN[p]; CtaPath& C = COURSES[n++]; C = P;
        if (!line_own_course(P.name)) continue;
        int a = -1, b = -1; for (int k = 0; k < P.n; k++) { if (a < 0 && P.pt[k].col == 1 && P.pt[k].s < L.s0 - 4) a = k; if (P.pt[k].col == 0 && P.pt[k].s < L.s0 - 4) b = k; }
        if (a < 0 || b <= a) continue;
        // the track in and the track out, each from the junction to the end
        const int cap = (int)((end - L.s0) / P.step * 1.05) + 20; float* D[2]; int m[2]; double endAt[2] = {0, 0};
        for (int w = 0; w < 2; w++) {      // 0 in, 1 out: the distances along the line, `step` metres of track apart
            D[w] = (float*)el_alloc(sizeof(float) * (usize)cap); m[w] = 0; double s = P.pt[w ? b : a].s; V3 q = at(s, !w);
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

void line_use(int id) {
    for (int i = 0; i < NOWNED; i++) el_free(OWNED[i]);
    NOWNED = 0; CUR = nullptr;
    LINE = id; LINE_GEN++;
    BRANCH_RAILS = BRANCH_RAILS_MAIN; NBRANCH_RAILS = NBRANCH_RAILS_MAIN; BRANCH_SEC = nullptr;
    NSL_PLATS = NSL_PLATS_MAIN; NNSL_PLATS = NNSL_PLATS_MAIN;
    CTA_PATHS = CTA_PATHS_MAIN; CTA_NPATHS = CTA_NPATHS_MAIN;
    TT_STOPS = TT_STOPS_MAIN; TT_TRAINS = TT_TRAINS_MAIN; TT_NTRAINS = TT_NTRAINS_MAIN;
    if (id == LINE_EVANSTON) CUR = &line_evanston;
    if (id == LINE_RAVENSWOOD) CUR = &line_ravenswood;
    LINE_GROUND = ROUTE_HOWARD + 150; FAR_CITY[FAR_OTHER] = nullptr;
    if (!CUR) { LINE = LINE_MAIN; FAR_CITY[FAR_OTHER] = other_city(*line_ravenswood.sc, *line_ravenswood.toMain); return; }
    if (CUR->s0 < ROUTE_HOWARD - 1000) {           // a line that leaves the 'L' well short of Howard: from the end of the structure it leaves it on
        LINE_GROUND = CUR->s0;
        for (int i = 0; i < CUR->rd->nspans; i++) if (CUR->rd->spans[i].s0 <= LINE_GROUND + 50) LINE_GROUND = m_max(LINE_GROUND, CUR->rd->spans[i].s1);
    }
    join(*CUR);
    BRANCH_SEC = CUR->railSec;                     // (the side tracks are the world's, one list: this line's sections for them)
    if (CUR->rails) join_rails(*CUR);
    if (CUR->course) join_courses(*CUR);
    FAR_CITY[FAR_OTHER] = CUR->ofMain ? other_city(scene_howard_dempster, *CUR->ofMain) : other_city(*line_ravenswood.sc, *line_ravenswood.toMain);
    NSL_PLATS = CUR->plats; NNSL_PLATS = *CUR->nplats;
    if (CUR->ttStops) { TT_STOPS = CUR->ttStops; TT_TRAINS = CUR->ttTrains; TT_NTRAINS = *CUR->ttN; }      // (none of its own: the main line's, by which they pass it: line_parted)
}
const RouteData& line_route() { return CUR ? CRD : route_howard_dempster; }
const SceneData& line_scene() { return CUR ? CSC : scene_howard_dempster; }
bool line_on_main(double s) { return !CUR || s < CUR->s0; }
int line_streets(const float** runs) { *runs = CUR ? CUR->streets : nullptr; return CUR && CUR->streets ? *CUR->nstreets : 0; }
double line_cta_end() { return CUR ? CUR->ctaEnd : 0; }
bool line_parted() { return CUR && CUR->s0 < ROUTE_HOWARD - 1000; }
const RouteData& line_through() { return CUR && !line_parted() ? CRD : route_howard_dempster; }
const SceneData& line_through_scene() { return CUR && !line_parted() ? CSC : scene_howard_dempster; }
bool line_own_course(const char* name) { if (!CUR || !CUR->course) return false; const char* a = CUR->course; while (*a && *a == *name) { a++; name++; } return !*a; }
const char* line_course() { return CUR && CUR->course ? CUR->course : ""; }
int line_cta_cars(bool rush) { return !CUR ? 0 : rush ? CUR->carsRush : CUR->carsOther; }
bool line_trestle(double s0) { return CUR && CUR->trestle > 0 && m_abs(CUR->trestle - s0) < 1; }
double line_slim(double s) { return !CUR || CUR->slim1 <= 0 ? 0 : m_clamp(m_min(s - CUR->slim0, CUR->slim1 - s) / 15 + 1, 0, 1); }      // (eased over 15 m, a bay, either end)
double line_split() { return CUR ? CUR->s0 : 1e18; }
bool line_third_rail(double s) {
    if (!CUR || s < CUR->s0) return s < third_rail_end();
    int kind = 0;
    for (int i = 0; i < *CUR->npower; i++) if (s >= CUR->power[i * 2]) kind = (int)CUR->power[i * 2 + 1];
    return kind == 0;
}
