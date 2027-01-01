// Speed restrictions on every track that carries a service (limits.h): the table, and the running of a train that keeps it.
#include "limits.h"
#include "line.h"

bool LIMITS_OLD = false;
bool LIMITS_FREE = false;
bool LIMITS_POSTED = false;

// ---- the table ----
// Besides the line's own restrictions (ZONES, SPOTS and the curve rule in src/sim.cpp, which the player's train is shown
// and every computer-run train keeps on the line's own tracks), and besides the curve rule applied to each course's own
// line (src/cta.cpp, src/branch.cpp). Sources: docs/DATA.md, "Computer-run trains keep the speed restrictions". No rule
// book of the Rapid Transit's or the CTA's of about 1950 was found, nor the North Shore's instructions for its branches:
// every figure here is ASSUMED from the line's own table and from the practice of comparable track, but the two marked
// with their source.
//   kind 'G': the general figure of a line's own track, wherever a course runs off the driven line's tracks.
//   kind 'B': a place, as a box on the map (south-west corner, north-east corner).
//   kind 'N': a rule of its name, applied where the code knows the place (the turnouts of the passing tracks).
extern const Restriction RESTRICTIONS[] = {
    // -- general figures: the most a train may make on a line's own track, where no lower figure holds --
    {"Lake Street", "G its own track west of Tower 18", 0, 0, 0, 0, 45, false, "ASSUMED: the 'L''s 45 mph for these cars, as on the North Side (ZONES)"},
    {"Metropolitan", "G its own track west of Tower 8", 0, 0, 0, 0, 45, false, "ASSUMED: as above"},
    {"Wells Street Terminal", "G the Metropolitan's track to the terminal", 0, 0, 0, 0, 45, false, "ASSUMED: as above"},
    {"Ravenswood", "G the Ravenswood branch west of Clark junction", 0, 0, 0, 0, 45, false, "ASSUMED: as above"},
    {"Evanston", "G the Evanston line north of Howard Street, seen from the main line", 0, 0, 0, 0, 45, false, "ASSUMED: as the line's own table has it when that line is driven"},
    {"North-South", "G the 13th Street incline between the subway and the South Side 'L'", 0, 0, 0, 0, 45, false, "ASSUMED: as above (its two curves are held to 30 by the curve rule)"},
    {"Kenwood", "G the Kenwood branch", 0, 0, 0, 0, 25, false, "ASSUMED: a shuttle of two cars with six stations in a mile and a quarter"},
    {"Stock Yards", "G the Stock Yards branch", 0, 0, 0, 0, 25, false, "ASSUMED: as the Kenwood branch"},
    {"Shore Line", "G the Shore Line Route, Lake Bluff to Tenth Street, Waukegan", 0, 0, 0, 0, 45, false, "ASSUMED: the speed its locals are run at (data/nsl_branches_1950.json: 20 m/s)"},
    {"Mundelein", "G the Libertyville-Mundelein branch", 0, 0, 0, 0, 45, false, "ASSUMED: as the Shore Line"},
    // -- the Union Loop --
    {"*", "B the Union Loop: every track of it that is not one of the line's own (the Inner track in Wells and Van Buren Streets, the connections at Towers 18, 12 and 8, the two crossovers of the Ravenswood's way round the Inner Loop)", 41.8764, -87.6344, 41.8862, -87.6256, 15, false,
        "ASSUMED: the figure the line's own table has round the Loop (ZONES). A speed board held the Wabash and Lake curve to 10 mph by 1977 (NTSB-RAR-77-10, p. 13): see the notes"},
    {"Lake Street", "B Tower 18: Lake Street's two tracks from the junction to the river, and the crossover in them", 41.8852, -87.6373, 41.8862, -87.6344, 15, false, "ASSUMED: through an interlocking's switches as round the Loop"},
    {"*", "B the Lake Street bridge over the South Branch (a drawbridge)", 41.8852, -87.6386, 41.8862, -87.6373, 15, true, "ASSUMED: no figure found for any of the 'L''s drawbridges. (None is set on the Wells Street bridge, on the line's own tracks, where the player's train is shown none: see the notes)"},
    {"*", "B the Metropolitan's tracks from Tower 8 to the river: the junction's leads and the reverse curve at Market Street", 41.8764, -87.6372, 41.8782, -87.6344, 15, false, "ASSUMED: through an interlocking's switches as round the Loop"},
    {"*", "B the Metropolitan's bridges over the South Branch (drawbridges)", 41.8764, -87.6386, 41.8782, -87.6372, 15, true, "ASSUMED: as the Lake Street bridge"},
    {"*", "B the Metropolitan's crossovers west of the river", 41.8764, -87.6410, 41.8782, -87.6386, 15, false, "ASSUMED: a diverging move through a crossover"},
    // -- the North Side --
    {"Evanston Express", "B the switches of the middle pair north of Chicago Avenue: onto it northbound, off it southbound", 41.8970, -87.6372, 41.8981, -87.6359, 15, true, "ASSUMED: a diverging move through a turnout"},
    {"Evanston Express", "B the crossover from the middle pair back to the outer track, northbound, east of Halsted Street", 41.9100, -87.6421, 41.9108, -87.6408, 15, true, "ASSUMED: as above"},
    {"Evanston Express", "B the crossover from the outer track to the middle pair, southbound, south of Fullerton", 41.9222, -87.6534, 41.9231, -87.6522, 15, true, "ASSUMED: as above"},
    {"Ravenswood", "B Clark junction: onto the branch across the other three tracks, and off it onto the southbound track", 41.9412, -87.6542, 41.9432, -87.6529, 15, true, "ASSUMED: a diverging move through a junction and over its crossings"},
    {"Evanston shuttle", "B the crossover north of Howard Street by which the shuttle regains the northbound track", 42.0208, -87.6763, 42.0217, -87.6751, 15, true, "ASSUMED: a diverging move through a crossover"},
    // -- the South Side --
    {"North-South", "B the junction at 17th Street where the incline to the subway leaves the South Side 'L'", 41.8592, -87.6272, 41.8607, -87.6259, 15, true, "ASSUMED: a diverging move through a junction"},
    {"Kenwood", "B Indiana Avenue: the Kenwood shuttle's pocket track and its switches", 41.8212, -87.6254, 41.8224, -87.6193, 15, true, "ASSUMED: a pocket track and its turnouts"},
    {"Stock Yards", "B Indiana Avenue: the Stock Yards shuttle's pocket track and its switches", 41.8212, -87.6254, 41.8224, -87.6193, 15, true, "ASSUMED: as above"},
    // -- the North Shore's branches --
    {"Shore Line", "B North Chicago Junction: under the Chicago & North Western, through the junction and its station", 42.3155, -87.8475, 42.3195, -87.8425, 15, false, "Employee Time Table No. 58 (1956): North Chicago Junction 15 mph, as on the main line (SPOTS)"},
    {"Mundelein", "B South Upton and Lake Bluff: the branch's tracks through the junction, over the Chicago & North Western's crossing and to the Lake Bluff platform", 42.2738, -87.8700, 42.2815, -87.8445, 30, false, "Employee Time Table No. 58 (1956): South Upton Junction to Lake Bluff 30 mph, taken for the branch's tracks beside the main line's (SPOTS)"},
    // -- by rule --
    {"North Shore", "N a passing track: through its turnouts, by a train that takes it", 0, 0, 0, 0, 15, true, "ASSUMED: a diverging move through a turnout"},
};
extern const int NRESTRICTIONS = sizeof RESTRICTIONS / sizeof RESTRICTIONS[0];

// The runs a North Shore train of the timetable keeps its time on (limits.h). The public timetable gives a minute from
// each Loop station to the next, which no train can keep at 15 mph round the Loop: held to the posted figures every
// northbound train left Chicago Avenue a minute and a half late (docs/DATA.md). The owner chose the timetable.
extern const TimeKept TIME_KEPT[] = {
    {-19300, -15400, 35, "Roosevelt Road to Chicago Avenue, the Loop and its approaches: no figure above the 'L''s general 35 mph for a North Shore train there (ZONES)"},
};
extern const int NTIME_KEPT = sizeof TIME_KEPT / sizeof TIME_KEPT[0];
double limit_time_kept(double s0, double s1) {
    const double lo = m_min(s0, s1) - ROUTE_HOWARD, hi = m_max(s0, s1) - ROUTE_HOWARD;
    for (int i = 0; i < NTIME_KEPT; i++) if (lo >= TIME_KEPT[i].a && hi <= TIME_KEPT[i].b) return TIME_KEPT[i].mph * MPH;
    return 0;
}
static bool has(const char* text, const char* part) {          // is `part` found in `text`
    for (; *text; text++) { const char* a = text; const char* b = part; while (*b && *a == *b) { a++; b++; } if (!*b) return true; }
    return !*part;
}
static bool same(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
// the boxes in the world's metres (x east, z south), worked out once
static double BOX[64][4]; static bool BOXED = false;
static void boxes() {
    const RouteData& m = route_howard_dempster; const double RN = 6387724.496, RM = 6364052.237, rad = PI / 180, cl = m_cos(m.lat0 * rad);
    for (int i = 0; i < NRESTRICTIONS && i < 64; i++) {
        const Restriction& r = RESTRICTIONS[i];
        BOX[i][0] = (r.lon0 - m.lon0) * rad * RN * cl; BOX[i][1] = (r.lon1 - m.lon0) * rad * RN * cl;
        BOX[i][2] = -(r.lat1 - m.lat0) * rad * RM; BOX[i][3] = -(r.lat0 - m.lat0) * rad * RM;
    }
    BOXED = true;
}
double limit_place(const char* line, double x, double z, bool own) {
    if (!BOXED) boxes();
    double best = LIM_NONE;
    for (int i = 0; i < NRESTRICTIONS && i < 64; i++) {
        const Restriction& r = RESTRICTIONS[i]; const char k = r.place[0];
        if (k == 'N' || (own && !r.own) || !(r.line[0] == '*' || has(line, r.line))) continue;
        if (k == 'B' && (x < BOX[i][0] || x > BOX[i][1] || z < BOX[i][2] || z > BOX[i][3])) continue;
        if (r.mph * MPH < best) best = r.mph * MPH;
    }
    return best;
}
double limit_named(const char* line, const char* place) {
    for (int i = 0; i < NRESTRICTIONS; i++) { const Restriction& r = RESTRICTIONS[i]; if (r.place[0] == 'N' && same(r.line, line) && has(r.place, place)) return r.mph * MPH; }
    return LIM_NONE;
}
double limit_curve(double dx, double dz) {
    const double k = m_sqrt(dx * dx + dz * dz) / 60;
    if (k < 1.0 / 2500) return LIM_NONE;
    const double mph = m_sqrt(1.3 / k) / MPH;
    if (mph > 55) return LIM_NONE;                 // an easy curve: on the open line only the timetable's restrictions count
    return m_max(10.0, 5.0 * (int)(mph / 5)) * MPH;
}

// ---- the line's own running tracks, by the 5 m ----
// Cell i of a track holds the lowest of what is found at 5 i, 5 i + 2.5 and 5 i + 5 m: a figure asked for anywhere in it
// is never above the restriction there. Worked out a stretch at a time as trains come to it.
const double CELL = 5.0; const int CHUNK = 256, NCHUNK = 160;
// (One set for each line: whichever is driven, the computer's trains run on all of them, each by its own line's figures. whose_track: which line's the track is that is asked about, line.h, line_route_of)
static float* CACHE[LINE_COUNT][2][2][NCHUNK]; static int CACHE_GEN = -1;
static int whose_track(const RouteData& rd) {
    static const RouteData* was = nullptr; static int id = 0, gen = -1; if (was == &rd && gen == LINE_GEN) return id;
    was = &rd; gen = LINE_GEN; id = line_used(); for (int k = 0; k < LINE_COUNT; k++) if (&line_route_of(k) == &rd) id = k;
    return id;
}
static double raw_line(const RouteData& rd, double s, int dir, int cls) {
    const LineAs as(whose_track(rd)); s = m_clamp(s, 0.0, route_length(rd));
    double l = sim_line_limit(rd, s, dir, cls);
    Frame f; if (!(dir < 0 && route_alt_frame(rd, s, f))) { f = route_frame(rd, s); if (dir < 0) f.p = f.p + f.r * route_southbound(rd, s); }
    return m_min(l, limit_place(line_parted() && !line_on_main(s) ? line_course() : "", f.p.x, f.p.z, true));      // (a line's own service: as its trains the computer runs, over the junction it turns off by)
}
double limit_line(const RouteData& rd, double s, int dir, int cls) {
    if (LIMITS_FREE) return LIM_NONE;
    if (CACHE_GEN != LINE_GEN) {
        for (auto& o : CACHE) for (auto& a : o) for (auto& b : a) for (float*& p : b) if (p) { el_free(p); p = nullptr; }
        CACHE_GEN = LINE_GEN;
    }
    int i = (int)(m_clamp(s, 0.0, route_length(rd)) / CELL), c = i / CHUNK;
    if (c >= NCHUNK) return raw_line(rd, s, dir, cls);
    float*& p = CACHE[whose_track(rd)][cls == LIM_CTA][dir > 0][c];
    if (!p) {
        p = (float*)el_alloc(sizeof(float) * CHUNK);
        double at = c * CHUNK * CELL, prev = raw_line(rd, at, dir, cls);
        for (int k = 0; k < CHUNK; k++) {
            const double mid = raw_line(rd, at + CELL / 2, dir, cls), next = raw_line(rd, at + CELL, dir, cls);
            p[k] = (float)m_min(prev, m_min(mid, next)); prev = next; at += CELL;
        }
    }
    return p[i - c * CHUNK];
}
double limit_line_over(const RouteData& rd, double a, double b, int dir, int cls) {
    if (a > b) { const double q = a; a = b; b = q; }
    a = m_max(a, 0.0); b = m_min(b, route_length(rd));
    double best = LIM_NONE;
    for (int i = (int)(a / CELL), z = (int)(b / CELL); i <= z; i++) best = m_min(best, limit_line(rd, (i + 0.5) * CELL, dir, cls));
    return best;
}
// ---- the restrictions as a driver is shown them ----
// A curve's figure comes in graded steps (25, 20, 15, 20, 30 within a tenth of a mile), and two curves may lie a few yards apart: shown as
// they stand, such figures came and went within a second. So a step shorter than SETTLE that leads up from a lower figure counts with that
// one, and a rise shorter than SETTLE between two restrictions keeps the higher of the two. Nothing is raised, and it is worked out
// from the cells, fixed to the ground, so that it is the same wherever the train is that asks.
const int SETTLE = 20;                               // cells: 100 m
static float* SHOWN[2][2][NCHUNK]; static int SHOWN_GEN = -1;
// each cell of a[0..n) that is a short step up from a lower figure takes that figure -> b
static void steps_in(const float* a, float* b, int n) {
    for (int i = 0; i < n; i++) {
        b[i] = a[i];
        for (int side = -1; side <= 1; side += 2) {
            int up = 1; while (up <= SETTLE && i - side * up >= 0 && i - side * up < n && a[i - side * up] <= a[i]) up++;      // on the other side: how far to where a higher figure begins
            for (int k = 1; k + up - 1 <= SETTLE; k++) {
                const int j = i + side * k; if (j < 0 || j >= n || a[j] > a[i]) break;
                if (a[j] < b[i]) b[i] = a[j];
            }
        }
    }
}
// a rise of fewer than SETTLE cells between two lower figures takes the higher of them -> b
static void gaps_in(const float* a, float* b, int n) {
    static float least[CHUNK + 6 * SETTLE + 1];
    for (int i = 0; i + SETTLE <= n; i++) { float m = a[i]; for (int k = 1; k < SETTLE; k++) if (a[i + k] < m) m = a[i + k]; least[i] = m; }
    for (int i = 0; i < n; i++) {
        float m = -1; for (int j = i - SETTLE + 1 < 0 ? 0 : i - SETTLE + 1; j <= i && j + SETTLE <= n; j++) if (least[j] > m) m = least[j];
        b[i] = m >= 0 && m < a[i] ? m : a[i];
    }
}
static double shown_cell(const RouteData& rd, int i, int dir, int cls) {
    if (SHOWN_GEN != LINE_GEN) {
        for (auto& a : SHOWN) for (auto& b : a) for (float*& p : b) if (p) { el_free(p); p = nullptr; }
        SHOWN_GEN = LINE_GEN;
    }
    const int c = i / CHUNK; if (c >= NCHUNK) return limit_line(rd, (i + 0.5) * CELL, dir, cls);
    float*& p = SHOWN[cls == LIM_CTA][dir > 0][c];
    if (!p) {
        const int M = 3 * SETTLE, N = CHUNK + 2 * M; static float a[N], b[N];
        for (int k = 0; k < N; k++) a[k] = (float)limit_line(rd, m_clamp((c * CHUNK - M + k + 0.5) * CELL, 0.0, route_length(rd)), dir, cls);
        steps_in(a, b, N); gaps_in(b, a, N); steps_in(a, b, N);
        p = (float*)el_alloc(sizeof(float) * CHUNK); for (int k = 0; k < CHUNK; k++) p[k] = b[M + k];
    }
    return p[i - c * CHUNK];
}
// The restrictions are read where they lie, cell by cell, never at so many metres from the moving train: a curve shorter than the space
// between such samples fell under one on one look and between two on the next, and the display went back and forth between two
// figures, or between one and none (357 times on a run north and 695 on one south; the owner, 26 December 2026).
void limit_line_ahead(const RouteData& rd, double front, double len, int dir, int cls, double top, double& now, double& next, double& dist) {
    const double L = route_length(rd); const int i0 = (int)(m_clamp(front, 0.0, L) / CELL), i1 = (int)(m_clamp(front - dir * len, 0.0, L) / CELL);
    now = top; next = 0; dist = 0;
    for (int i = i0 < i1 ? i0 : i1; i <= (i0 < i1 ? i1 : i0); i++) now = m_min(now, shown_cell(rd, i, dir, cls));
    for (int k = 1; k * CELL < 2000; k++) {
        const int i = i0 + dir * k; if (i < 0 || i * CELL > L) break;
        const double l = shown_cell(rd, i, dir, cls);
        if (l < now - 0.5) { next = l; dist = m_max(dir > 0 ? i * CELL - front : front - (i + 1) * CELL, 0.0); return; }
    }
}
double limit_line_cap(const RouteData& rd, double front, double len, int dir, double v, int cls, double brake, double dt) {
    double cap = limit_line_over(rd, front - dir * len, front + dir * v * dt, dir, cls);
    // (each cell ahead that is lower than the speed being made: its near edge, less what the train runs in this step)
    const double reach = v * v / (2 * brake) + v * dt + 2 * CELL; const int i0 = (int)(m_clamp(front, 0.0, route_length(rd)) / CELL);
    for (int k = 1; k * CELL < reach; k++) {
        const int i = i0 + dir * k; if (i < 0 || i * CELL > route_length(rd)) break;
        const double l = limit_line(rd, (i + 0.5) * CELL, dir, cls);
        if (l >= v) continue;
        const double d = (dir > 0 ? i * CELL - front : front - (i + 1) * CELL) - v * dt;
        cap = m_min(cap, m_sqrt(l * l + 2 * brake * m_max(d, 0.0)));
    }
    return cap;
}

// ---- a run under the restrictions ----
// A rise in what the train may make that lasts under w places is left out: between two restrictions close together it
// holds the lower figure, as a motorman would, and does not get up speed for a few yards only to brake again. Nothing is
// raised: each place keeps the highest of the lowest figures of the stretches of w places that hold it.
void run_settle(float* cap, int n, int w, float* scratch) {
    if (w < 1 || n < 3) return;
    for (int k = 0; k < n; k++) { float m = cap[k]; for (int i = k + 1; i <= k + w && i < n; i++) if (cap[i] < m) m = cap[i]; scratch[k] = k + w < n ? m : -1; }      // (-1: a stretch that would run off the end)
    for (int k = 0; k < n; k++) {
        float m = -1;
        for (int j = k > w ? k - w : 0; j <= k; j++) if (scratch[j] > m) m = scratch[j];
        if (m >= 0 && m < cap[k]) cap[k] = m;
    }
}
double perf_accel(const Perf& p, double v) {
    const double r = p.base / p.balance, drag = r * r * (v / p.balance) * (v / p.balance);
    const double a = (v <= p.base ? 1.0 : (p.base / v) * (p.base / v)) - drag;
    return a > 0 ? p.accel * a : 0;
}
// the speeds at each place for a level speed of at most V; returns the time the run takes
static double run_pass(const float* cap, int n, double ds, const Perf& pf, double V, double v0, double v1, float* v) {
    v[0] = (float)m_min(m_min((double)cap[0], V), v0);
    for (int k = 1; k < n; k++) {
        const double u = v[k - 1], most = m_sqrt(u * u + 2 * perf_accel(pf, u) * ds);
        v[k] = (float)m_min(m_min((double)cap[k], V), most);
    }
    if (v[n - 1] > v1) v[n - 1] = (float)v1;
    for (int k = n - 2; k >= 0; k--) { const double u = v[k + 1], most = m_sqrt(u * u + 2 * pf.brake * ds); if (v[k] > most) v[k] = (float)most; }
    double t = 0;
    for (int k = 0; k + 1 < n; k++) t += 2 * ds / m_max((double)v[k] + v[k + 1], 0.02);
    return t;
}
double run_least(const float* cap, int n, double ds, const Perf& pf, double top, double v0, double v1, float* scratch) { return n < 2 ? 0 : run_pass(cap, n, ds, pf, top, v0, v1, scratch); }
void run_free(RunProfile& rp) { if (rp.v) el_free(rp.v); if (rp.t) el_free(rp.t); rp.v = rp.t = nullptr; rp.n = 0; rp.total = 0; }
void run_make(RunProfile& rp, const float* cap, int n, double ds, const Perf& pf, double top, double v0, double v1, double target) {
    run_free(rp);
    if (n < 2) return;
    rp.n = n; rp.ds = ds; rp.v = (float*)el_alloc(sizeof(float) * (usize)n); rp.t = (float*)el_alloc(sizeof(float) * (usize)n);
    double V = top, T = run_pass(cap, n, ds, pf, top, v0, v1, rp.v);
    if (T < target - 0.25) {                       // time in hand: the level speed that fills it
        double lo = 0.5, hi = top;
        for (int it = 0; it < 30; it++) {
            V = (lo + hi) / 2; T = run_pass(cap, n, ds, pf, V, v0, v1, rp.v);
            if (m_abs(T - target) < 0.2) break;
            if (T > target) lo = V; else hi = V;
        }
    }
    double t = 0; rp.t[0] = 0;
    for (int k = 0; k + 1 < n; k++) { t += 2 * ds / m_max((double)rp.v[k] + rp.v[k + 1], 0.02); rp.t[k + 1] = (float)t; }
    rp.total = t;
}
double run_at(const RunProfile& rp, double tau, double* speed) {
    if (speed) *speed = 0;
    if (rp.n < 2 || tau <= 0) return 0;
    if (tau >= rp.total) return (rp.n - 1) * rp.ds;
    int a = 0, b = rp.n - 1;
    while (b - a > 1) { const int m = (a + b) / 2; if (rp.t[m] <= tau) a = m; else b = m; }
    const double span = m_max((double)rp.t[a + 1] - rp.t[a], 1e-6), u = m_clamp(tau - rp.t[a], 0.0, span), acc = (rp.v[a + 1] - rp.v[a]) / span;
    if (speed) *speed = rp.v[a] + acc * u;
    return a * rp.ds + m_min(rp.v[a] * u + 0.5 * acc * u * u, rp.ds);
}
double run_when(const RunProfile& rp, double dist) {
    if (rp.n < 2 || dist <= 0) return 0;
    if (dist >= (rp.n - 1) * rp.ds) return rp.total;
    const int a = (int)(dist / rp.ds); const double r = dist - a * rp.ds, span = m_max((double)rp.t[a + 1] - rp.t[a], 1e-6), acc = (rp.v[a + 1] - rp.v[a]) / span, u0 = rp.v[a];
    const double u = m_abs(acc) < 1e-6 ? r / m_max(u0, 0.01) : (-u0 + m_sqrt(m_max(u0 * u0 + 2 * acc * r, 0.0))) / acc;
    return rp.t[a] + m_clamp(u, 0.0, span);
}
