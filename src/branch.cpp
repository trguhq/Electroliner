// North Shore trains off the main line (branch.h): placed along their courses by the clock.
#include "branch.h"
#include "nsl.h"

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
            if (tau - held < -lead || tau - held > last.arrive + linger) continue;
            if (slot < 0) { for (int k = 0; k < BRANCH_MAX_TRAINS; k++) if (!b.trains[k].live) { slot = k; break; } if (slot < 0) continue; b.trains[slot] = {true, i, 0, 0, 0}; }
            BranchTrain& t = b.trains[slot]; seen[slot] = true;
            double v, mid = course_pos(c, tau - t.held, &v), len = train_len(r);
            // the player's train in the way (on the main line, or through a junction): it waits, and runs that much late
            if (v > 0.3) { V3 ahead = course_at(c, mid + len / 2 + 25 + v * 2); if (seg_dist(ahead, pf, pr) < 14 || seg_dist(course_at(c, mid + len / 2 + 8), pf, pr) < 10) { t.held += dt; mid = course_pos(c, tau - t.held, &v); v = 0; } }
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
V3 branch_train_point(const Branches& b, int train) {
    const BranchTrain& t = b.trains[train]; const BranchRun& r = BRANCH_RUNS[t.run];
    return course_at(BRANCH_COURSES[r.course], t.s - train_len(r) / 2);
}
