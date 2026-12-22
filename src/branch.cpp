// North Shore trains off the main line (branch.h): placed along their courses by the clock.
#include "branch.h"
#include "nsl.h"
#include "limits.h"
#include "line.h"

static const BranchStop& stop_of(const BranchCourse& c, int i) { return c.stops[i]; }
static bool edge(const BranchStop& s) { return !s.name || !s.name[0]; }
// where the middle of a train is, tau seconds after it was at its course's start: it stands at each stop from its arrival
// to its leaving, and between stops gains speed, runs and brakes (a cubic with no speed at a stop, full speed at the edge)
static double course_pos(const BranchCourse& c, double tau, double* v) {
    if (v) *v = 0;
    if (tau <= stop_of(c, 0).leave) return stop_of(c, 0).at;
    for (int i = 0; i + 1 < c.nstops; i++) {
        const BranchStop& a = stop_of(c, i); const BranchStop& b = stop_of(c, i + 1);
        if (tau < b.arrive) {
            // it gains speed at BRANCH_ACCEL, runs, and brakes at BRANCH_BRAKE, at the speed that fills the time allowed
            // (the generator allowed it by the same rule); at the map's edge it is already running, or still is
            double T = m_max((double)(b.arrive - a.leave), 1.0), d = m_max((double)(b.at - a.at), 0.1), t = tau - a.leave;
            double k = (edge(a) ? 0 : 0.5 / BRANCH_ACCEL) + (edge(b) ? 0 : 0.5 / BRANCH_BRAKE);
            double vc = k > 0 ? (T - m_sqrt(m_max(T * T - 4 * k * d, 0.0))) / (2 * k) : d / T;
            double t1 = edge(a) ? 0 : vc / BRANCH_ACCEL, t3 = edge(b) ? 0 : vc / BRANCH_BRAKE, x, sp;
            if (t < t1) { x = 0.5 * BRANCH_ACCEL * t * t; sp = BRANCH_ACCEL * t; }
            else if (t > T - t3) { double r = T - t; x = d - 0.5 * BRANCH_BRAKE * r * r; sp = BRANCH_BRAKE * r; }
            else { x = 0.5 * vc * t1 + vc * (t - t1); sp = vc; }
            if (v) *v = sp;
            return a.at + m_clamp(x, 0.0, d);
        }
        if (tau < b.leave) return b.at;
    }
    return stop_of(c, c.nstops - 1).at;
}
// ---- under the speed restrictions (after 0.2.64) ----
// Until 0.2.64 a train ran every yard between two stops at the one speed, 45 mph through North Chicago Junction as on the
// straight. Now each course has its table of restrictions: at each of its points the lowest of the line's own
// restriction, where the point lies on one of the main line's two tracks (src/sim.cpp); the curve rule on the course's
// own line (limit_curve, the player's rule); and the rows of RESTRICTIONS that bind it there (src/limits.cpp: the
// branch's general figure, North Chicago Junction, South Upton and Lake Bluff). A run from stop to stop is worked out
// against it for the whole length of the train (run_make): it gets up speed at BRANCH_ACCEL, runs at up to BRANCH_SPEED and
// brakes at BRANCH_BRAKE for each lower figure ahead and for the stop. The times the generator gave were the least
// those three figures allow with no restriction at all, so a restriction makes the train late by what it costs; it
// stands as long as it did, and leaves each later stop late by as much. A train's place still follows from the clock.
static float* BLIM[16]; static int BLIM_GEN = -1;
struct BranchFit { int course, cars; float arrive[16], leave[16]; RunProfile rp[16]; };
const int NBFIT = 16;
static BranchFit BFIT[NBFIT]; static int NBFITS = 0;
static const float* course_limits(int ci) {
    if (BLIM_GEN != LINE_GEN) {
        for (float*& q : BLIM) { if (q) el_free(q); q = nullptr; }
        for (int f = 0; f < NBFITS; f++) for (RunProfile& r : BFIT[f].rp) run_free(r);
        NBFITS = 0; BLIM_GEN = LINE_GEN;
    }
    if (BLIM[ci]) return BLIM[ci];
    const BranchCourse& c = BRANCH_COURSES[ci]; const RouteData& rd = line_route(); const int n = c.n, W = (int)(30.0 / c.step + 0.5);
    float* L = BLIM[ci] = (float*)el_alloc(sizeof(float) * (usize)n);
    auto along = [&](int k) { k = k < 1 ? 1 : k > n - 2 ? n - 2 : k; const double dx = c.pt[k + 1].x - c.pt[k - 1].x, dz = c.pt[k + 1].z - c.pt[k - 1].z, l = m_max(m_sqrt(dx * dx + dz * dz), 1e-6); return V3{dx / l, 0, dz / l}; };
    for (int k = 0; k < n; k++) {
        const BranchPt& p = c.pt[k]; double l = LIM_NONE; bool own = false;
        double s, lat; route_locate(rd, p.x, p.z, s, lat);
        if (m_abs(lat) < 30) {
            const Frame f = route_frame(rd, s); const double sb = route_southbound(rd, s);
            if (m_abs(p.y - f.p.y) < 2.0 && (m_abs(lat) < 0.8 || (sb != 0 && m_abs(lat - sb) < 0.8))) {      // on one of the line's own two tracks
                const V3 t = along(k); own = true;
                l = limit_line(rd, s, t.x * f.t.x + t.z * f.t.z >= 0 ? 1 : -1, LIM_NSL);
            }
        }
        l = m_min(l, limit_place(c.name, p.x, p.z, own));
        if (n > 4) { const V3 t0 = along(k - W), t1 = along(k + W); l = m_min(l, limit_curve(t1.x - t0.x, t1.z - t0.z)); }
        L[k] = (float)l;
    }
    return L;
}
static const BranchFit& fit_of(int ci, int cars) {
    const float* L = course_limits(ci);
    for (int f = 0; f < NBFITS; f++) if (BFIT[f].course == ci && BFIT[f].cars == cars) return BFIT[f];
    BranchFit& f = BFIT[NBFITS < NBFIT ? NBFITS++ : NBFIT - 1]; f.course = ci; f.cars = cars;
    const BranchCourse& c = BRANCH_COURSES[ci]; const double len = cars * (NSL_CAR_L + NSL_CAR_GAP); const int half = (int)(len / 2 / c.step) + 2;
    float* cap = (float*)el_alloc(sizeof(float) * (usize)c.n * 2);
    const Perf pf = {BRANCH_ACCEL, 1e9, 1e9, BRANCH_BRAKE};
    f.arrive[0] = stop_of(c, 0).arrive; f.leave[0] = stop_of(c, 0).leave;
    for (int i = 0; i + 1 < c.nstops && i + 1 < 16; i++) {
        const BranchStop& a = stop_of(c, i); const BranchStop& b = stop_of(c, i + 1);
        int k0 = (int)(a.at / c.step + 0.5), k1 = (int)(b.at / c.step + 0.5); if (k0 > c.n - 2) k0 = c.n - 2; if (k1 > c.n - 1) k1 = c.n - 1; if (k1 <= k0) k1 = k0 + 1;
        const int n = k1 - k0 + 1;
        for (int k = 0; k < n; k++) {             // the lowest figure under the whole train, and a place further at either end
            double l = LIM_NONE;
            for (int q = k0 + k - half; q <= k0 + k + half; q++) l = m_min(l, (double)L[q < 0 ? 0 : q > c.n - 1 ? c.n - 1 : q]);
            cap[k] = (float)l;
        }
        run_settle(cap, n, (int)(120 / c.step), cap + n);      // (a higher figure for under 120 m between two lower ones is not run up to)
        run_free(f.rp[i]);
        run_make(f.rp[i], cap, n, ((double)b.at - a.at) / (n - 1), pf, BRANCH_SPEED, edge(a) ? LIM_NONE : 0, edge(b) ? LIM_NONE : 0, m_max((double)b.arrive - f.leave[i], 1.0));
        f.arrive[i + 1] = (float)m_max((double)b.arrive, f.leave[i] + f.rp[i].total);
        f.leave[i + 1] = edge(b) ? f.arrive[i + 1] : (float)m_max((double)b.leave, f.arrive[i + 1] + ((double)b.leave - b.arrive));
    }
    el_free(cap);
    return f;
}
// where the middle of a train of that many cars is on course ci, tau seconds after it was at the course's start
static double course_place(int ci, int cars, double tau, double* v) {
    const BranchCourse& c = BRANCH_COURSES[ci];
    if (LIMITS_OLD) return course_pos(c, tau, v);
    const BranchFit& f = fit_of(ci, cars);
    if (v) *v = 0;
    if (tau <= f.leave[0]) return stop_of(c, 0).at;
    for (int i = 0; i + 1 < c.nstops && i + 1 < 16; i++) {
        if (tau < f.leave[i] + f.rp[i].total) return stop_of(c, i).at + run_at(f.rp[i], tau - f.leave[i], v);
        if (tau < f.leave[i + 1]) return stop_of(c, i + 1).at;
    }
    return stop_of(c, c.nstops - 1).at;
}
static double course_end(int ci, int cars) { const BranchCourse& c = BRANCH_COURSES[ci]; return LIMITS_OLD ? stop_of(c, c.nstops - 1).arrive : fit_of(ci, cars).arrive[c.nstops - 1 < 15 ? c.nstops - 1 : 15]; }      // when it is at its last stop
static V3 course_at(const BranchCourse& c, double s) {
    double u = s / c.step; int i = (int)m_floor(u);
    if (i < 0) { V3 a = {c.pt[0].x, c.pt[0].y, c.pt[0].z}, b = {c.pt[1].x, c.pt[1].y, c.pt[1].z}; return a + (b - a) * u; }       // (off the map's edge: straight on)
    if (i >= c.n - 1) { V3 a = {c.pt[c.n - 2].x, c.pt[c.n - 2].y, c.pt[c.n - 2].z}, b = {c.pt[c.n - 1].x, c.pt[c.n - 1].y, c.pt[c.n - 1].z}; return a + (b - a) * (u - (c.n - 2)); }
    V3 a = {c.pt[i].x, c.pt[i].y, c.pt[i].z}, b = {c.pt[i + 1].x, c.pt[i + 1].y, c.pt[i + 1].z};
    return a + (b - a) * (u - i);
}
static double seg_dist(V3 p, V3 a, V3 b) {
    V3 d = b - a; double l2 = dot(d, d), u = l2 > 1e-9 ? m_clamp(dot(p - a, d) / l2, 0.0, 1.0) : 0;
    return length(p - (a + d * u));
}
static double train_len(const BranchRun& r) { return r.cars * (NSL_CAR_L + NSL_CAR_GAP); }

void branch_step(Branches& b, double clock, int weekday, bool dst, V3 pf, V3 pr) {
    double dt = b.lastClock < 0 ? 0 : clock - b.lastClock; if (dt < 0 || dt > 5) dt = 0;
    b.lastClock = clock;
    bool seen[BRANCH_MAX_TRAINS] = {};
    if (b.on) for (int i = 0; i < BRANCH_NRUNS; i++) {
        const BranchRun& r = BRANCH_RUNS[i]; const BranchCourse& c = BRANCH_COURSES[r.course];
        if ((r.season == 1 && !dst) || (r.season == 2 && dst)) continue;
        const BranchStop& first = stop_of(c, 0); const BranchStop& last = stop_of(c, c.nstops - 1);
        // a train that takes over from one on the main line, or hands over to one, is there only from and to that moment
        bool takes = first.name && first.name[0] == 'D' && first.name[1] == 'e', hands = last.name && last.name[0] == 'D' && last.name[1] == 'e';
        double lead = edge(first) || takes ? 0 : 120, linger = edge(last) || hands ? 0 : 90;
        for (int wrap = 0; wrap < 2; wrap++) {
            int day = (weekday + 7 - wrap) % 7;
            if (!(r.days >> day & 1)) continue;
            double tau = clock + wrap * 86400.0 - r.t0;
            int slot = -1;
            for (int k = 0; k < BRANCH_MAX_TRAINS; k++) if (b.trains[k].live && b.trains[k].run == i) slot = k;
            double held = slot >= 0 ? b.trains[slot].held : 0;
            if (tau - held < -lead || tau - held > course_end(r.course, r.cars) + linger) continue;
            if (slot < 0) { for (int k = 0; k < BRANCH_MAX_TRAINS; k++) if (!b.trains[k].live) { slot = k; break; } if (slot < 0) continue; b.trains[slot] = {true, i, 0, 0, 0}; }
            BranchTrain& t = b.trains[slot]; seen[slot] = true;
            double v, mid = course_place(r.course, r.cars, tau - t.held, &v), len = train_len(r);
            // the player's train in the way (on the main line, or through a junction): it waits, and runs that much late
            if (v > 0.3) { V3 ahead = course_at(c, mid + len / 2 + 25 + v * 2); if (seg_dist(ahead, pf, pr) < 14 || seg_dist(course_at(c, mid + len / 2 + 8), pf, pr) < 10) { t.held += dt; mid = course_place(r.course, r.cars, tau - t.held, &v); v = 0; } }
            t.s = mid + len / 2; t.v = v;
            break;
        }
    }
    b.n = 0;
    for (int k = 0; k < BRANCH_MAX_TRAINS; k++) { if (!seen[k]) b.trains[k].live = false; else b.n++; }
}
int branch_car_count(const Branches& b, int train) { return b.trains[train].live ? BRANCH_RUNS[b.trains[train].run].cars : 0; }
Placement branch_car_placement(const Branches& b, int train, int car, int* type) {
    const BranchTrain& t = b.trains[train]; const BranchRun& r = BRANCH_RUNS[t.run]; const BranchCourse& c = BRANCH_COURSES[r.course];
    const double truck = 10.6;                                                     // truck centres of a steel coach, about
    double mid = t.s - (car * (NSL_CAR_L + NSL_CAR_GAP) + NSL_CAR_L / 2);
    V3 a = course_at(c, mid + truck / 2), bk = course_at(c, mid - truck / 2), fwd = normalize(a - bk);
    Placement p; p.o = (a + bk) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = (r.no + car) % 4;
    return p;
}
// (tools) the lowest restriction under the whole of a train as it stands, m/s; and how late its course ends for the restrictions
double branch_train_limit(const Branches& b, int train) {
    const BranchTrain& t = b.trains[train]; const BranchRun& r = BRANCH_RUNS[t.run]; const BranchCourse& c = BRANCH_COURSES[r.course];
    const float* L = course_limits(r.course); double best = LIM_NONE;
    for (int k = (int)((t.s - train_len(r)) / c.step) + 1, z = (int)(t.s / c.step); k <= z; k++) best = m_min(best, (double)L[k < 0 ? 0 : k > c.n - 1 ? c.n - 1 : k]);
    return best;
}
double branch_course_limit(int course, double at) { const BranchCourse& c = BRANCH_COURSES[course]; int k = (int)(at / c.step + 0.5); return course_limits(course)[k < 0 ? 0 : k > c.n - 1 ? c.n - 1 : k]; }
double branch_course_late(int course, int cars, int stop) { const BranchCourse& c = BRANCH_COURSES[course]; if (stop < 0 || stop >= c.nstops || stop > 15) return 0; return fit_of(course, cars).arrive[stop] - (double)stop_of(c, stop).arrive; }
V3 branch_train_point(const Branches& b, int train) {
    const BranchTrain& t = b.trains[train]; const BranchRun& r = BRANCH_RUNS[t.run];
    return course_at(BRANCH_COURSES[r.course], t.s - train_len(r) / 2);
}
