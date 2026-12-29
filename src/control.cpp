// The driven train's controller and brake valve: see control.h.
#include "control.h"
#include "train.h"
#include "base.h"

// ASSUMED throughout but for the names of the equipment and the two counts of points the owner gave (18 and 11).
//  - Electroliner, HB-XMA1, 18 points: ten in series (nine with resistance, then full series), eight in parallel (seven,
//    then full parallel). HSC brakes: an electro-pneumatic brake worked by a self-lapping valve, quick to apply.
//  - steel coaches, HLF-28A3, 11 points: five in series, five in parallel, and the field tap. AMU brakes: release, lap,
//    service, emergency.
//  - 4000-series cars: the twelve steps taken by the equipment itself under a current limit, six in series and six in
//    parallel; the handle has three positions (switching, series, parallel). Automatic air brakes, slower.
//  - the locomotives: 459 and 458 three groupings of their four motors (all in series, two and two, all in parallel),
//    eight, seven and seven points; 455 six and five; 453 five and four. One brake handle for the whole train, slow.
static const CtlSpec SPECS[CTL_KINDS] = {
    {"HB-XMA1",  2, {{0.5, 10, CTL_SERIES}, {1, 8, CTL_PARALLEL}, {}}, false, 18, BRAKE_SELF, 1.4, 1.8},
    {"HLF-28A3", 2, {{0.5, 5, CTL_SERIES}, {1, 5, CTL_PARALLEL}, {}}, true, 11, BRAKE_LAP, 2.5, 3.0},
    {"",         2, {{0.5, 6, CTL_SERIES}, {1, 6, CTL_PARALLEL}, {}}, false, 3, BRAKE_LAP, 3.0, 4.0},
    {"",         3, {{0.25, 8, CTL_SERIES}, {0.5, 7, CTL_SERIES_PARALLEL}, {1, 7, CTL_PARALLEL}}, false, 22, BRAKE_LAP, 4.0, 7.0},
    {"",         3, {{0.25, 8, CTL_SERIES}, {0.5, 7, CTL_SERIES_PARALLEL}, {1, 7, CTL_PARALLEL}}, false, 22, BRAKE_LAP, 4.0, 7.0},
    {"",         2, {{0.5, 6, CTL_SERIES}, {1, 5, CTL_PARALLEL}, {}}, false, 11, BRAKE_LAP, 4.0, 6.0},
    {"",         2, {{0.5, 5, CTL_SERIES}, {1, 4, CTL_PARALLEL}, {}}, false, 9, BRAKE_LAP, 3.5, 5.0},
};
const CtlSpec& control_spec(int kind) { return SPECS[kind < 0 || kind >= CTL_KINDS ? 0 : kind]; }
int control_points(int kind) { const CtlSpec& s = control_spec(kind); int n = s.tap ? 1 : 0; for (int j = 0; j < s.ngroups; j++) n += s.group[j].points; return n; }

// The motors. A series motor's pull goes as its current to the power Q, about (ASSUMED 1.4: between the square of an
// unsaturated field and the first power of a saturated one). At a given current its speed goes as the voltage across it:
// half in series, less again by what the resistance in circuit drops. With the fields tapped the same current pulls less
// (1 / TAP) and turns faster (TAP). The top point's own curve is the train's as it always was (train_tractive): the
// currents are counted from it, 1 being the current at which that curve gives the full starting pull.
const double Q = 1.4, TAP = 1.18;
const double START = 0.6;             // the current the first point takes at a stand
const double TAKE_LO = 0.85, TAKE_HI = 1.15;      // a grouping's first point is laid out to be taken at the first and to give the second
const double TRIP = 1.8;              // the line breaker opens above this (a point taken far too soon)
const double STEP_T = 0.3;            // s: the least between two points taken by the lever or by the equipment itself
struct Point { double g, r, phi, kf; int circuit; bool running; };
static Point PT[CTL_MAX_POINTS + 1]; static int NPT = 0;
static double PHI_TOP = 1, KF_TOP = 1;
// the speed the full-field motor turns at on the top grouping's voltage, for a current
static double nat_speed(double i) { const double n = train_curve_power(); return train_base_speed() * m_pow(PHI_TOP * m_pow(i, Q), -1.0 / n) / KF_TOP; }
static double point_speed(const Point& p, double i) { return p.g * (1 - p.r * i) * p.kf * nat_speed(i); }
static void lay_points(int kind) {
    const CtlSpec& s = control_spec(kind);
    PHI_TOP = s.tap ? 1 / TAP : 1; KF_TOP = s.tap ? TAP : 1;
    NPT = 0; PT[0] = Point{0, 0, 1, 1, CTL_OFF, false};
    for (int j = 0; j < s.ngroups; j++) {
        const CtlGroup& G = s.group[j]; double r1;
        if (j == 0) r1 = 1 / START;
        else { const double vt = point_speed(PT[NPT], TAKE_LO); r1 = m_max(0.0, (1 - vt / (G.volts * nat_speed(TAKE_HI))) / TAKE_HI); }
        // (from a stand the first point is the switching point, a gentle pull; the second gives the notching current at a
        // stand, and from it the resistance goes out in equal steps: so the points are taken at even steps of speed)
        for (int k = 1; k <= G.points; k++) {
            double r = G.points > 1 ? r1 * (G.points - k) / (G.points - 1) : 0;
            if (j == 0 && G.points >= 3) r = k == 1 ? r1 : (1 / TAKE_HI) * (G.points - k) / (G.points - 2);
            PT[++NPT] = Point{G.volts, r, 1, 1, G.name, k == G.points};
        }
    }
    if (s.tap) { PT[NPT + 1] = Point{PT[NPT].g, 0, 1 / TAP, TAP, CTL_FIELD_TAP, true}; NPT++; }
}
int control_circuit(int kind, int point) {
    const CtlSpec& s = control_spec(kind); if (point <= 0) return CTL_OFF;
    for (int j = 0; j < s.ngroups; j++) { if (point <= s.group[j].points) return s.group[j].name; point -= s.group[j].points; }
    return s.tap ? CTL_FIELD_TAP : s.group[s.ngroups - 1].name;
}
bool control_running(int kind, int point) {
    const CtlSpec& s = control_spec(kind); if (point <= 0) return false;
    for (int j = 0; j < s.ngroups; j++) { if (point <= s.group[j].points) return point == s.group[j].points; point -= s.group[j].points; }
    return true;
}
// the current on a point at a speed
static double point_amps(int point, double v) {
    if (point <= 0 || point > NPT) return 0;
    const Point& p = PT[point];
    double lo = 1e-3, hi = p.r > 1e-9 ? m_min(1 / p.r, 4.0) : 4.0;
    if (point_speed(p, hi) >= v) return hi;
    for (int k = 0; k < 26; k++) { const double mid = (lo + hi) / 2; if (point_speed(p, mid) > v) lo = mid; else hi = mid; }
    return (lo + hi) / 2;
}
static double point_effort(int point, double v, double amps) {
    if (point <= 0 || point > NPT) return 0;
    if (point == NPT && v >= train_base_speed()) return train_tractive(v, 1);      // the top point's own curve: the train's as it always was
    return train_start_effort() * PT[point].phi * m_pow(amps, Q);
}
// where the handle's position sends the equipment (a controller that is its own points: there)
static int handle_point(int kind, int handle) {
    const CtlSpec& s = control_spec(kind); const int P = control_points(kind);
    if (handle <= 0) return 0;
    if (s.handle >= P) return handle > P ? P : handle;
    return handle == 1 ? 1 : handle == 2 ? s.group[0].points : P;      // switching, series, parallel
}
static void power_step(Control& c, double v, int target, bool byCurrent, double dt) {
    c.sinceStep += dt;
    if (target < c.point) { c.point = target; c.sinceStep = 0; }
    else if (target > c.point && (!byCurrent || (c.sinceStep >= STEP_T && (c.point == 0 || c.amps < c.up)))) { c.point++; c.sinceStep = 0; }
    c.amps = point_amps(c.point, v);
}
// how long the train takes from a stand to a little past its base speed on level track: as it always did, and with the
// lever working the controller at the current `up`
static double time_to_base(double up, double most) {
    const double m = train_inertia_mass(), goal = train_base_speed() * 1.08, h = 1.0 / 30; double v = 0, t = 0;
    if (up < 0) { for (; v < goal && t < most; t += h) v += (train_tractive(v, 1) - train_resistance(v)) / m * h; return t; }
    Control c; c.up = up;
    for (; v < goal && t < most; t += h) { power_step(c, v, NPT, true, h); v = m_max(0.0, v + (point_effort(c.point, v, c.amps) - train_resistance(v)) / m * h); }
    return t;
}
void control_use(Control& c, int kind) {
    const TrainSpec& S = train_spec();
    const double fit[6] = {(double)kind, S.mass, S.base, S.accel, S.balance, S.trail + 100.0 * S.axles};
    bool same = c.kind == kind; for (int k = 0; k < 6; k++) same = same && c.fit[k] == fit[k];
    if (same) return;
    const bool fresh = c.kind != kind;
    c.kind = kind; for (int k = 0; k < 6; k++) c.fit[k] = fit[k];
    lay_points(kind);
    // the lever takes each point as the current falls to `up`: the one that brings the train to its base speed in the time
    // it always took (the pull then saws about the full starting pull instead of standing on it)
    const double was = time_to_base(-1, 900); double lo = 0.5, hi = 1.4;
    for (int k = 0; k < 12; k++) { const double mid = (lo + hi) / 2; if (time_to_base(mid, was * 1.5 + 5) > was) lo = mid; else hi = mid; }
    c.up = (lo + hi) / 2;
    if (fresh) control_reset(c);
}
void control_reset(Control& c) { c.point = c.handle = 0; c.amps = 0; c.tripped = false; c.sinceStep = 0; c.valve = BV_SERVICE; c.step = BRAKE_STEPS; c.cyl = 1; c.effort = 0; c.decel = train_spec().brake; }
void control_step(Control& c, double v, double lever, bool& emergency, double dt) {
    const CtlSpec& s = control_spec(c.kind); const int P = NPT; v = m_abs(v);
    // ---- the controller
    if (!c.advanced) {
        const int target = lever > 0 ? (int)m_clamp(m_floor(lever * P + 0.999), 1, P) : 0;
        power_step(c, v, target, true, dt); c.handle = c.point; c.tripped = false;
    } else {
        if (c.handle == 0) c.tripped = false;
        const bool own = s.handle < P;                                   // the equipment takes its own points
        power_step(c, v, c.tripped ? 0 : handle_point(c.kind, c.handle), own, dt);
        if (!own && c.amps > TRIP) { c.tripped = true; c.point = 0; c.amps = 0; }
    }
    c.effort = emergency ? 0 : point_effort(c.point, v, c.amps);
    // ---- the brake
    const double most = 1;
    if (!c.advanced) {
        const double want = emergency ? most : lever < 0 ? -lever : 0;
        c.cyl = want > c.cyl ? m_min(want, c.cyl + dt / s.applyT) : m_max(want, c.cyl - dt / s.releaseT);
        c.valve = want > 0.02 ? BV_SERVICE : BV_RELEASE; c.step = (int)(m_clamp(want, 0, 1) * BRAKE_STEPS + 0.5);
    } else if (s.brake == BRAKE_SELF) {
        if (c.step > BRAKE_STEPS) emergency = true;
        const double want = emergency ? most : (double)c.step / BRAKE_STEPS;
        c.cyl = want > c.cyl ? m_min(want, c.cyl + dt / s.applyT) : m_max(want, c.cyl - dt / s.releaseT);
    } else {
        if (c.valve == BV_EMERGENCY) emergency = true;
        if (emergency || c.valve == BV_SERVICE) c.cyl = m_min(most, c.cyl + dt / (emergency ? s.applyT * 0.4 : s.applyT));
        else if (c.valve == BV_RELEASE) c.cyl = m_max(0.0, c.cyl - dt / s.releaseT);
    }
    c.decel = c.cyl * train_spec().brake;
}
void control_notch(Control& c, int d) {
    const int most = control_spec(c.kind).handle;
    c.handle = c.handle + d < 0 ? 0 : c.handle + d > most ? most : c.handle + d;
}
void control_valve(Control& c, int d, bool& emergency) {
    const CtlSpec& s = control_spec(c.kind);
    if (s.brake == BRAKE_SELF) { c.step = c.step + d < 0 ? 0 : c.step + d > BRAKE_STEPS + 1 ? BRAKE_STEPS + 1 : c.step + d; if (c.step > BRAKE_STEPS) emergency = true; }
    else { c.valve = c.valve + d < BV_RELEASE ? BV_RELEASE : c.valve + d > BV_EMERGENCY ? BV_EMERGENCY : c.valve + d; if (c.valve == BV_EMERGENCY) emergency = true; }
}
// the line's current: the motors' own in series, twice it with two circuits side by side (520 A for the full parallel
// current, the ammeter's scale as it was: ASSUMED)
double control_line_amps(const Control& c) { return c.point > 0 && c.point <= NPT ? 520.0 * c.amps * PT[c.point].g : 0; }
