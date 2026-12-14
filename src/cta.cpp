// The 4000-series cars and the trains made of them.
//
// Cars: dimensions from the CTA's "Rapid Transit Cars" sheet of 23 May 1951 (48 ft long,
// 8 ft 8 in wide, 12 ft 3.5 in high, truck centres 33 ft 8 in), doors and windows measured
// off its side elevations. Colours as in 1950: brown body, orange through the windows, grey
// roof (described in words by chicago-l.org; the shades here are by eye). No lettering,
// no interior, fixed wheels: seen from a passing train.
//
// Service: the North-South route (Howard to the South Side by the State Street subway) came
// up the incline north of Armitage onto the middle pair of the four tracks. Its stations and
// the "A" and "B" skip-stop pattern of 1 August 1949 are from the CTA employees' guide; the
// intervals between trains and their lengths are ASSUMED (no timetable has been found):
// rush hours 3 minutes and 8 cars, midday 5 and 6, evening 8 and 4, night 20 and 2.
#include "cta.h"

const double CAR_L = 14.63, CAR_W = 2.65, CAR_GAP = 0.55, TRUCK_C = 10.26;
const double FLOOR = 1.02, BELT = 1.92, HEAD = 2.97, EAVE = 3.17, CROWN = 3.74;
const double CRUISE = 17.0, ACCEL = 0.65, BRAKE = 0.85, DWELL = 22.0;

static void bx(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 a = {lo.x, lo.y, lo.z}, b = {hi.x, lo.y, lo.z}, cc = {hi.x, lo.y, hi.z}, d = {lo.x, lo.y, hi.z}, up = {0, hi.y - lo.y, 0};
    mb.quad(a, b, b + up, a + up, c); mb.quad(b, cc, cc + up, b + up, scale(c, 0.85)); mb.quad(cc, d, d + up, cc + up, c); mb.quad(d, a, a + up, d + up, scale(c, 0.85));
    mb.quad(b + up, cc + up, d + up, a + up, c); mb.quad(b, a, d, cc, scale(c, 0.6));
}
// a pane on a side wall (side -1 left, +1 right), from z0 to z1 and y0 to y1, standing just proud of it
static void pane(MeshBuilder& mb, int side, double z0, double z1, double y0, double y1, Col c) {
    double x = side * (CAR_W / 2 + 0.012);
    if (side > 0) mb.quad(V3{x, y0, z0}, V3{x, y0, z1}, V3{x, y1, z1}, V3{x, y1, z0}, c);
    else mb.quad(V3{x, y0, z1}, V3{x, y0, z0}, V3{x, y1, z0}, V3{x, y1, z1}, c);
}
static Mesh car_mesh(int type) {
    MeshBuilder mb;
    const Col brown = rgb(0.29, 0.19, 0.13), orange = rgb(0.66, 0.34, 0.12), roof = rgb(0.38, 0.39, 0.40), dark = rgb(0.10, 0.10, 0.11), glass = rgb(0.30, 0.31, 0.30, 0), sash = rgb(0.20, 0.13, 0.09);
    double h = CAR_L / 2, w = CAR_W / 2;
    bx(mb, V3{-w, FLOOR - 0.10, -h}, V3{w, BELT, h}, brown);
    bx(mb, V3{-w, BELT, -h}, V3{w, HEAD, h}, orange);
    bx(mb, V3{-w, HEAD, -h}, V3{w, EAVE, h}, brown);
    const double rf[][2] = {{-w - 0.03, EAVE}, {-1.05, EAVE + 0.36}, {-0.55, CROWN - 0.05}, {0, CROWN}, {0.55, CROWN - 0.05}, {1.05, EAVE + 0.36}, {w + 0.03, EAVE}};
    for (int k = 0; k < 6; k++) {
        V3 a = {rf[k][0], rf[k][1], -h - 0.05}, b = {rf[k + 1][0], rf[k + 1][1], -h - 0.05}, c2 = {rf[k + 1][0], rf[k + 1][1], h + 0.05}, d = {rf[k][0], rf[k][1], h + 0.05};
        mb.quad(b, a, d, c2, roof);
        mb.quad(V3{rf[k][0], EAVE, -h - 0.05}, V3{rf[k + 1][0], EAVE, -h - 0.05}, b, a, scale(roof, 0.8)); mb.quad(V3{rf[k + 1][0], EAVE, h + 0.05}, V3{rf[k][0], EAVE, h + 0.05}, d, c2, scale(roof, 0.8));
    }
    // sides: an end door at each end; five windows, a centre door and five more (4001-4250), or thirteen windows (4251-4455)
    for (int side = -1; side <= 1; side += 2) {
        for (int e = -1; e <= 1; e += 2) {
            double z0 = e * (h - 1.38), z1 = e * (h - 0.25), a = z0 < z1 ? z0 : z1, b = z0 < z1 ? z1 : z0;
            pane(mb, side, a, b, FLOOR - 0.05, HEAD - 0.02, sash);
            pane(mb, side, a + 0.16, b - 0.16, BELT + 0.12, HEAD - 0.16, glass);
        }
        if (type == 0) {
            for (int half = 0; half < 2; half++) for (int k = 0; k < 5; k++) { double z = -h + (half ? 8.41 : 1.86) + k * 0.84; pane(mb, side, z + 0.07, z + 0.77, BELT + 0.08, HEAD - 0.08, glass); }
            pane(mb, side, -h + 6.63, -h + 7.84, FLOOR - 0.05, HEAD - 0.02, sash); pane(mb, side, -h + 6.80, -h + 7.67, BELT + 0.12, HEAD - 0.16, glass);
        } else for (int k = 0; k < 13; k++) { double z = -h + 2.10 + k * 0.822; pane(mb, side, z + 0.07, z + 0.75, BELT + 0.08, HEAD - 0.08, glass); }
    }
    for (int e = -1; e <= 1; e += 2) {                 // ends: the train door between two windows
        double z = e * (h + 0.012);
        for (int k = -1; k <= 1; k++) {
            double x0 = k * 0.86 - 0.34, x1 = k * 0.86 + 0.34, y0 = k ? BELT + 0.10 : BELT + 0.02;
            if (e > 0) mb.quad(V3{x1, y0, z}, V3{x0, y0, z}, V3{x0, HEAD - 0.10, z}, V3{x1, HEAD - 0.10, z}, glass);
            else mb.quad(V3{x0, y0, z}, V3{x1, y0, z}, V3{x1, HEAD - 0.10, z}, V3{x0, HEAD - 0.10, z}, glass);
        }
    }
    bx(mb, V3{-1.05, 0.45, -h + 3.6}, V3{1.05, FLOOR - 0.10, h - 3.6}, dark);                    // equipment under the floor
    for (int e = -1; e <= 1; e += 2) {                                                             // trucks
        double zc = e * TRUCK_C / 2;
        bx(mb, V3{-1.10, 0.30, zc - 1.25}, V3{1.10, 0.78, zc + 1.25}, dark);
        for (int ax = -1; ax <= 1; ax += 2) for (int sd = -1; sd <= 1; sd += 2) bx(mb, V3{sd * 0.72 - 0.07, 0.0, zc + ax * 0.99 - 0.40}, V3{sd * 0.72 + 0.07, 0.86, zc + ax * 0.99 + 0.40}, rgb(0.16, 0.16, 0.17));
        bx(mb, V3{-0.12, 0.55, e * (h + 0.05) - 0.25}, V3{0.12, 0.80, e * (h + 0.05) + 0.25}, dark);    // coupler
    }
    return mb.finish();
}

static double headway(double clock, int weekday, int* cars) {
    double h = clock / 3600; bool work = weekday != 0;
    if (work && ((h >= 7 && h < 9) || (h >= 16.5 && h < 18.5))) { *cars = 8; return 180; }
    if (h >= 6 && h < 19.5) { *cars = 6; return 300; }
    if (h >= 19.5 || h < 1) { *cars = 4; return 480; }
    *cars = 2; return 1200;
}
static bool skipStop(double clock, int weekday) { double h = clock / 3600; return weekday != 0 && h >= 6 && h < 19.5; }

void cta_init(Cta& c, const RouteData& rd, const SceneData& sc) {
    c.car[0] = car_mesh(0); c.car[1] = car_mesh(1);
    c.on = false; c.nstops = 0;
    c.s0 = 0; c.s1 = ROUTE_HOWARD - 60;
    for (double s = 0; s < ROUTE_HOWARD; s += 5) if (route_track(rd, s, 0) < TRACK_ABSENT && route_track(rd, s, 1) < TRACK_ABSENT) { c.s0 = s + 40; break; }
    // the route's stations north of the incline, and which trains call (the Ravenswood's own stations are on the outer tracks)
    static const char* const ALL[] = {"Fullerton", "Belmont Avenue", "Wilson Avenue", "Bryn Mawr", "Loyola", "Morse Avenue", "Howard Street"};
    static const char* const A[] = {"Sheridan Road", "Argyle", "Thorndale", "Jarvis"};
    static const char* const B[] = {"Addison", "Lawrence", "Berwyn", "Granville"};
    auto same = [](const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; };
    for (int i = 0; i < sc.nstations && c.nstops < 24; i++) {
        const SceneStation& st = sc.stations[i];
        if ((st.kind != STATION_L && st.kind != STATION_L_STOP) || st.s < c.s0 || st.s > ROUTE_HOWARD) continue;
        int kind = -1;
        for (const char* n : ALL) if (same(n, st.name)) kind = 0;
        for (const char* n : A) if (same(n, st.name)) kind = 1;
        for (const char* n : B) if (same(n, st.name)) kind = 2;
        if (kind < 0) continue;
        c.stops[c.nstops] = st.s; c.stopKind[c.nstops++] = kind;
    }
    if (c.nstops) c.s1 = c.stops[c.nstops - 1];
    for (int i = 0; i < CTA_MAX_TRAINS; i++) c.trains[i].live = false;
}
static bool calls(const Cta& c, const CtaTrain& t, int stop) { return t.pattern == 0 || c.stopKind[stop] == 0 || c.stopKind[stop] == t.pattern; }
// where the front stands at a stop: the middle of the train at the middle of the platform
static double mark(const Cta& c, const CtaTrain& t, int stop) { return c.stops[stop] + t.dir * (t.cars * (CAR_L + CAR_GAP) / 2); }
static void spawn(Cta& c, int dir, double clock, int weekday) {
    for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        CtaTrain& t = c.trains[i];
        if (t.live) continue;
        int cars; headway(clock, weekday, &cars);
        t.live = true; t.dir = dir; t.cars = cars; t.v = 0; t.dwell = DWELL;
        t.pattern = skipStop(clock, weekday) ? 1 + (c.count[dir > 0] & 1) : 0;
        c.count[dir > 0]++;
        if (dir > 0) { t.s = c.s0 + t.cars * (CAR_L + CAR_GAP); t.next = 0; t.v = CRUISE * 0.6; t.dwell = 0; }     // up from the subway, already moving
        else { t.next = c.nstops - 1; t.s = mark(c, t, t.next); t.next--; }                                          // standing at Howard Street
        return;
    }
}
void cta_step(Cta& c, const RouteData&, double clock, int weekday, double dt) {
    if (!c.on || c.nstops < 2) return;
    for (int d = 0; d < 2; d++) {
        if (clock < c.due[d] && c.due[d] - clock < 43200) continue;      // (the clock passing midnight counts as due)
        int cars; spawn(c, d ? 1 : -1, clock, weekday);
        c.due[d] = clock + headway(clock, weekday, &cars);
        if (c.due[d] >= 86400) c.due[d] -= 86400;
    }
    for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        CtaTrain& t = c.trains[i];
        if (!t.live) continue;
        if (t.dwell > 0) { t.dwell -= dt; continue; }
        while (t.next >= 0 && t.next < c.nstops && !calls(c, t, t.next)) t.next += t.dir;
        bool more = t.next >= 0 && t.next < c.nstops;
        double left = more ? (mark(c, t, t.next) - t.s) * t.dir : 1e9;
        double vmax = m_min(CRUISE, m_sqrt(m_max(2 * BRAKE * (left - 0.3), 0.0)));
        if (t.v < vmax) t.v = m_min(vmax, t.v + ACCEL * dt); else t.v = m_max(vmax, t.v - BRAKE * 1.3 * dt);
        t.s += t.dir * t.v * dt;
        if (more && left < 0.5) { t.v = 0; t.dwell = DWELL; t.next += t.dir; if (t.dir > 0 && t.next >= c.nstops) t.live = false; }     // at Howard the run is over
        if (t.dir < 0 && t.s < c.s0) t.live = false;                                                                                     // down into the subway
    }
}
void cta_reset(Cta& c, const RouteData& rd, double clock, int weekday, bool on) {
    for (int i = 0; i < CTA_MAX_TRAINS; i++) c.trains[i].live = false;
    c.on = on; c.count[0] = c.count[1] = 0;
    if (!on) return;
    double t = clock - 3000;                              // fifty minutes of service fills the line
    if (t < 0) t += 86400;
    c.due[0] = t; c.due[1] = t + 70;
    for (int k = 0; k < 3000; k++) { cta_step(c, rd, t, weekday, 1.0); t += 1.0; if (t >= 86400) t -= 86400; }
}
int cta_car_count(const Cta& c, int train) { return c.on && c.trains[train].live ? c.trains[train].cars : 0; }
Placement cta_car_placement(const Cta& c, const RouteData& rd, int train, int car, int* type) {
    const CtaTrain& t = c.trains[train];
    int col = t.dir > 0 ? 0 : 1;                           // northbound on track 3, next to ours; southbound on track 2
    double mid = t.s - t.dir * (car * (CAR_L + CAR_GAP) + CAR_L / 2);
    auto at = [&](double s) { Frame f = route_frame(rd, s); double o = route_track(rd, s, col); if (o >= TRACK_ABSENT) o = route_southbound(rd, s); return f.p + f.r * o; };
    V3 a = at(mid + t.dir * TRUCK_C / 2), b = at(mid - t.dir * TRUCK_C / 2);      // leading and trailing truck
    V3 fwd = normalize(a - b);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = (train * 7 + car / 2) % 3 == 0 ? 0 : 1;        // pairs of either kind, mixed
    return p;
}
