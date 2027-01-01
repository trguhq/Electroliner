// What can be heard: the simulator's account of every sound source for the page to synthesize
// (web/sound.js: FM voices and filtered noise). Nothing is played here. Each frame it fills
// g->snd: the player's own train (speed, power, brake, horn, bell, what it runs on), then the
// nearest other sources (trains, crossing bells, sirens, church bells), each with its distance
// from the ear, the way to it in the camera's frame (right, up, behind: the page places each
// sound around the listener by it), and its Doppler factor: the pitch a source is heard at, from
// how fast the distance between it and the ear is closing or opening.
#include "sim.h"
#include "freight.h"
#include "freight_run.h"
#include "cnw.h"
#include "skyline.h"

const double SOUND_C = 343.0;                   // m/s, the speed of sound
struct Heard { int id; float d, rate; int seen; };
static Heard heard[128]; static int stamp;

// the Doppler factor of source `id`, now d metres off: its distance is remembered from frame to frame
static double doppler(int id, double d, double dt) {
    Heard* h = nullptr; Heard* old = &heard[0];
    for (Heard& e : heard) { if (e.id == id && e.seen >= stamp - 1) { h = &e; break; } if (e.seen < old->seen) old = &e; }
    if (!h) { h = old; h->id = id; h->d = (float)d; h->rate = 0; }                 // first heard: no shift yet
    else if (dt > 1e-4) {
        double r = m_clamp((d - h->d) / dt, -70.0, 70.0), k = m_min(dt / 0.12, 1.0);      // metres a second the gap opens (+) or closes (-), smoothed
        h->rate += (float)((r - h->rate) * k); h->d = (float)d;
    }
    h->seen = stamp;
    return SOUND_C / (SOUND_C + h->rate);
}

// A North Shore train's whistle for a grade crossing: two longs, a short and a long, begun a
// quarter of a minute off and the last held onto the crossing (the standard rule 14(l)).
static bool crossing_whistle(const SceneData& sc, double front, int dir, double v) {
    if (v < 4) return false;
    double best = 1e9;
    for (int i = 0; i < sc.ncross; i++) { double a = (sc.cross[i].s - front) * dir; if (a > -8 && a < best) best = a; }
    double tt = best / v;
    if (tt > 15) return false;
    double ph = 15 - tt;
    return ph < 2.6 || (ph > 3.6 && ph < 6.2) || (ph > 7.2 && ph < 8.0) || ph > 9.0;
}

// the way from the ear to p in the camera's frame: x right, y up, z behind; nothing at the ear itself
static void bearing(V3 p, V3 ear, V3 right, V3 up, V3 back, double out[3]) {
    V3 w = p - ear; double d = length(w);
    if (d < 0.5) { out[0] = out[1] = out[2] = 0; return; }
    w = w * (1.0 / d); out[0] = m_clamp(dot(w, right), -1.0, 1.0); out[1] = m_clamp(dot(w, up), -1.0, 1.0); out[2] = m_clamp(dot(w, back), -1.0, 1.0);
}

// The midnights the churches' clocks strike through their night silence: Christmas (1: then Joy to the World), the
// night nearest the winter solstice (2: then the Dance of the Sugar Plum Fairy) and the New Year (3: the chime alone);
// 0 any other time. Told from two minutes before that midnight (when its chime begins) through the hour after it.
static int midnight_piece(const Sim& S, bool leap) {
    int doy = S.dayOfYear;
    if (S.clock >= 86400 - 120) doy++;
    else if (S.clock >= 3600) return 0;
    if (doy == 359 + (leap ? 1 : 0)) return 1;
    if (doy == 1 || doy == 366 + (leap ? 1 : 0)) return 3;
    static int year = -1, day = 0;
    if (year != S.year) { year = S.year; day = ghost_season_day(S.year, 3) + 1; }
    return doy == day ? 2 : 0;
}

// ---- wheels over switches, and round curves ----
// A train's trucks from its front, told from where its cars are drawn, whatever track it is on: over a switch straight on or
// off to the side, in a yard, round the Loop.
const double AXLES = 2.0;                       // m between the two axles of a truck (ASSUMED, as web/sound.js has it for the rail joints)
const double KNOCK_REACH = 120.0;               // m: a wheel's knock on a frog is not heard beyond
struct Wheels {
    struct Car { V3 o, h; double half, pull; } c[2 * FREIGHT_RUN_MAX_CARS]; int n = 0;      // a car: its middle, the way it lies, from there to its trucks' centres (0: a truck by itself), and its motors: how strongly they are heard against a motor car's (0: it has none)
    void add(const Car& q) { if (n < 2 * FREIGHT_RUN_MAX_CARS) c[n++] = q; }
    // the part of the train nearest the ear, on the line from car to car
    V3 nearest(V3 ear) const {
        V3 best = c[0].o; double bd = length(best - ear);
        for (int i = 0; i + 1 < n; i++) { const V3 e = c[i + 1].o - c[i].o; const double l2 = dot(e, e), u = l2 > 1e-6 ? m_clamp(dot(ear - c[i].o, e) / l2, 0.0, 1.0) : 0; const V3 p = c[i].o + e * u; const double d = length(p - ear); if (d < bd) { bd = d; best = p; } }
        return best;
    }
};
static Wheels::Car car_at(const Placement& p, double truckC, double pull) { return Wheels::Car{p.o, p.z * -1.0, truckC / 2, pull}; }
// Where the motors are (docs/DATA.md, "the motors, each where it is"): on an Electroliner four trucks of the five, all but the
// middle one; on every car of an 'L' train; on every steel car but the dining cars (type 5), which were trailers; on a freight
// the locomotive alone, which stands for all its train.
const double PULL_LOCO = 1.6; const int LOCO_COUNTS = 3;
static double truck_pull(int truck) { return truck == TRAIN_TRUCKS / 2 ? 0 : 1; }
static double coach_pull(int type) { return type == 5 ? 0 : 1; }
static double freight_pull(int kind) { return freight_is_loco(kind) ? PULL_LOCO : 0; }
const double MOTOR_REACH = 150.0;               // m: nearer than this a moving train's motors are heard each from its own place
struct MotorSet { int id, n; double near; struct { V3 p; float pull; int k; double half; } at[12]; };
static MotorSet motors_of(const Wheels& w, int id, V3 ear) {
    MotorSet m; m.id = id; m.n = 0; m.near = length(w.nearest(ear) - ear);
    for (int i = 0; i < w.n && m.n < 12; i++) if (w.c[i].pull > 0) { auto& a = m.at[m.n++]; a.p = w.c[i].o; a.pull = (float)w.c[i].pull; a.k = i; a.half = w.c[i].half; }
    return m;
}
// How sharp a curve the train is on, 0 (220 m radius or more) to 1 (60 m or less), from how much each car is turned against
// the next: a switch taken to the side is a curve like any other. inside: as it is heard from within, the nearest most.
static double nearness(double d, bool inside) { return inside ? m_min(1.0, 1.5 / (1 + d / 6)) : 1; }
static double wheels_curve(const Wheels& w, V3 ear, bool inside) {
    double most = 0;
    for (int i = 0; i + 1 < w.n; i++) {
        const V3 d = w.c[i + 1].o - w.c[i].o; const double l = m_sqrt(d.x * d.x + d.z * d.z), turn = m_abs(w.c[i].h.x * w.c[i + 1].h.z - w.c[i].h.z * w.c[i + 1].h.x);
        if (l < 1 || turn < 1e-5 * l) continue;
        const double near = m_min(length(w.c[i].o - ear) - w.c[i].half, length(w.c[i + 1].o - ear) - w.c[i + 1].half);      // (to the nearest of their trucks, about)
        most = m_max(most, m_clamp((220.0 - l / turn) / 160.0, 0.0, 1.0) * nearness(m_max(near, 0.0), inside));
    }
    return most;
}
// Each axle that has gone over a frog in the last dt seconds knocks, at the moment it did.
static void wheels_knock(const Wheels& w, int id, double v, V3 ear, double dt, const V3* frogs, int nf, float* o) {
    const double ran = v * dt;
    for (int i = 0; i < w.n; i++) {
        const Wheels::Car& c = w.c[i];
        if (length(c.o - ear) > KNOCK_REACH + 15) continue;
        const int axles = c.half > 0 ? 4 : 2; int struck = 0;
        for (int k = 0; k < nf; k++) {
            const V3 q = frogs[k] - c.o; const double along = q.x * c.h.x + q.z * c.h.z;
            if (m_abs(along) > c.half + AXLES + ran || m_abs(q.y) > 0.9 || m_abs(m_abs(q.x * c.h.z - q.z * c.h.x) - 0.7175) > 0.3) continue;      // (under neither of its wheels' rails)
            for (int e = 0; e < axles; e++) {
                const double at = (axles < 4 ? 0 : e < 2 ? c.half : -c.half) + (e & 1 ? -AXLES / 2 : AXLES / 2), ago = at - along;      // how far the axle is past it
                if (ago < 0 || ago >= ran || (struck >> e & 1)) continue;      // (not in this frame; or where two tracks cross squarely both its wheels strike at once: one knock)
                const double d = length(c.o + c.h * at - ear); const int n = (int)o[SND_KNOCKS];
                if (d > KNOCK_REACH || n >= SND_KNOCK_MAX) continue;
                float* p = o + SND_KNOCKS + 1 + 3 * n; p[0] = (float)id; p[1] = (float)((ran - ago) / v); p[2] = (float)d; o[SND_KNOCKS] = (float)(n + 1); struck |= 1 << e;
            }
        }
    }
}

// ---- the unit switches and the brake's air ----
// What the controller and the brake valve (control.h) give to hear, told from how they stand now against the frame before: each
// change of the motors' circuit is a blow of the unit switches under the floor, and the brake cylinder's filling and emptying
// is air. How heavy a change is: one switch for a point within a grouping (and for the field tap, one switch more); several at
// once for the first point (the line switches with the first of the group) and for a change of grouping; all of them open
// together when the controller is thrown off, with the arc of the current they break; and the line breaker's opening, the
// heaviest. ASSUMED: which switches work on which point (docs/DATA.md, "The controller's and the brake valve's sounds").
static int switch_weight(int kind, int from, int to) {
    if (to <= 0) return SND_SW_OFF;
    int most = SND_SW_ONE;
    for (int p = from < to ? from : to; p < (from < to ? to : from); p++) {      // (every step between the two)
        const int a = control_circuit(kind, p), b = control_circuit(kind, p + 1);
        if (a == CTL_OFF || (a != b && a != CTL_FIELD_TAP && b != CTL_FIELD_TAP)) most = SND_SW_SEVERAL;
    }
    return most;
}
struct Worked { bool live, tripped, air; int kind, point, count, how; double amps, arc, cyl, rate; };      // (as the frame before had them; live, air: there was one)
static Worked worked;
static void control_heard(const Sim& S, float* o, double dt) {
    Worked& w = worked; const Train& t = S.train; const Control& c = S.ctl;
    // (the brake cylinder: its own with the controller's valve, else as the lever has the brake. A jump of it is a new run's or a
    // change of ends' brake set on, not air let in, and the controller put to off with it no switch's work)
    const double cyl = t.ctl ? m_clamp(c.cyl, 0, 1) : t.emergency ? 1 : m_max(-t.lever, 0.0);
    const bool jump = !w.air || m_abs(cyl - w.cyl) >= 0.5;
    // the points
    if (!t.ctl || c.kind < 0) { w.live = false; o[SND_POINTS] = -1; }
    else {
        if (w.live && w.kind == c.kind && !jump) {
            int n = 0;
            if (c.tripped && !w.tripped) { n = 1; w.how = SND_SW_BREAKER; w.arc = 2; }      // (it opens above TRIP, 1.8: control.cpp)
            else if (c.point != w.point) { n = c.point < w.point ? 1 : c.point - w.point > 4 ? 4 : c.point - w.point; w.how = switch_weight(c.kind, w.point, c.point); w.arc = c.point < w.point ? w.amps : 0; }
            w.count = (w.count + n) % SND_POINTS_WRAP;
        }
        w.live = true; w.kind = c.kind; w.point = c.point; w.tripped = c.tripped; w.amps = c.amps;
        o[SND_POINTS] = (float)w.count; o[SND_POINT_HOW] = (float)w.how; o[SND_POINT_ARC] = (float)w.arc;
    }
    // the air
    if (S.freeCam) { w.air = false; w.rate = 0; return; }
    if (dt > 1e-4) {
        const double r = jump ? 0 : (cyl - w.cyl) / dt;
        w.rate += (m_clamp(r, -3.0, 3.0) - w.rate) * m_min(dt / 0.05, 1.0);
        w.cyl = cyl; w.air = true;
    }
    o[SND_AIR_IN] = (float)m_max(w.rate, 0.0); o[SND_AIR_OUT] = (float)m_max(-w.rate, 0.0);
}

void sound_update(Sim& S, V3 ear, V3 right, V3 up, double dt) {
    const RouteData& rd = *S.world.route; const SceneData& sc = *S.world.scene; const Train& t = S.train;
    float* o = S.snd; stamp++;
    const V3 back = cross(right, up);
    for (int i = 0; i < SND_FLOATS; i++) o[i] = 0;
    double v = m_abs(t.v), len = S.freight ? freight_run_length(S.freight - 1) : S.ctaCars ? S.ctaCars * (CTA_CAR_L + CTA_CAR_GAP) : S.coachCars ? S.coachCars * (NSL_CAR_L + NSL_CAR_GAP) : TRAIN_LENGTH;
    bool inside = !S.freeCam && (S.camera == CAM_CAB || S.camera == CAM_COACH || S.camera == CAM_LOUNGE);
    // the player's train: heard from its nearest part
    double od = 1e9; V3 op = ear;
    for (int k = 0; k <= 4; k++) { Frame f = route_frame(rd, t.s - t.dir * len * k / 4.0); V3 q = f.p + V3{0, 1.5, 0}; double d = length(q - ear); if (d < od) { od = d; op = q; } }
    double mid = t.s - t.dir * len / 2;
    static V3 frogs[600]; const int nf = world_frogs(ear, KNOCK_REACH, frogs, 600);
    double curve = 0;
    auto motors = [&](const MotorSet& m) {      // a train's into the report
        for (int i = 0, k = (int)o[SND_MOTORS]; i < m.n && k < SND_MOTOR_MAX; i++, k++) {
            const V3 p = m.at[i].p + V3{0, 0.5, 0}; const double d = length(p - ear); double b[3]; bearing(p, ear, right, up, back, b); const bool in = inside && !m.id;
            float* q = o + SND_MOTORS + 1 + SND_MOTOR_W * k; o[SND_MOTORS] = (float)(k + 1);      // (within the train: how far the nearest of the car's trucks is, about, and no shift of pitch)
            q[0] = (float)m.id; q[1] = (float)m.at[i].k; q[2] = (float)(in ? m_max(d - m.at[i].half, 0.0) : d); q[3] = (float)(in ? 0 : b[0]); q[4] = in ? 1.0f : (float)doppler(100000 + m.id * 64 + m.at[i].k, d, dt); q[5] = m.at[i].pull;
        }
    };
    if (!S.freeCam && v > 0.05) {
        Wheels w; int type, livery;
        if (S.freight) { int n = 0; const FreightCar* f = freight_run_cars(S.freight - 1, &n); for (int i = 0; i < n; i++) { const Placement p = sim_player_freight_car(i, &type, &livery); w.add(car_at(p, f[i].truckC, freight_pull(type))); } }
        else if (S.ctaCars) for (int i = 0; i < S.ctaCars; i++) w.add(car_at(cta_player_car(rd, i, &type), CTA_TRUCK_C, 1));
        else if (S.coachCars) for (int i = 0; i < S.coachCars; i++) { const Placement p = nsl_place_car(rd, t.s, t.dir, i, S.coachCars, &type); w.add(car_at(p, NSL_TRUCK_C, coach_pull(type))); }
        else for (int i = 0; i < TRAIN_TRUCKS; i++) w.add(car_at(train_truck_placement(t, rd, i), 0, truck_pull(i)));
        if (v > 0.1) { curve = wheels_curve(w, ear, inside); wheels_knock(w, 0, v, ear, dt, frogs, nf, o); }
        motors(motors_of(w, 0, ear));
    }
    double bridge = 0;
    for (int i = 0; i < rd.nspans; i++) if (rd.spans[i].kind == SPAN_BRIDGE && mid > rd.spans[i].s0 - 10 && mid < rd.spans[i].s1 + 10) bridge = 1;
    o[SND_N] = 0; o[SND_SPEED] = (float)v;
    o[SND_POWER] = (float)(t.emergency ? 0 : m_max(t.lever, 0.0)); o[SND_BRAKE] = (float)(t.emergency ? 1 : m_max(-t.lever, 0.0));
    // (with the controller and the brake valve, control.h: the motors' load is their current, which steps up as each point is
    // taken and falls away as the train gathers speed on it, but on the top point above the base speed, where the sound is as it
    // always was at full power; and the brake is the brake cylinder's)
    if (t.ctl && !t.emergency) { const Control& c = S.ctl; o[SND_POWER] = (float)(c.point <= 0 ? 0 : c.point == control_points(c.kind) && m_abs(t.v) >= train_base_speed() ? 1 : m_clamp(c.amps, 0, 1)); o[SND_BRAKE] = (float)m_clamp(c.cyl, 0, 1); }
    o[SND_INSIDE] = inside ? 1 : 0; o[SND_HORN] = S.keyHorn ? 1 : 0; o[SND_BELL] = S.bell && !S.ctaCars ? 1 : 0;
    { const bool el = inside && S.camera == CAM_CAB && !S.coachCars && !S.ctaCars && !S.freight;      // (in the Electroliner's cab: the SIGNAL button's buzzer, and the fan)
      o[SND_PUMP] = S.pumpOn ? 1 : 0;
      o[SND_BUZZER] = el && (S.buzzer || S.buzzFor > 0) ? 1 : 0; o[SND_FAN] = el ? (float)S.fanSpin : 0; }
    control_heard(S, o, dt);
    o[SND_KIND] = S.ctaCars ? 2 : S.coachCars || S.freight ? 1 : 0;      // (a freight makes the steel cars' sound for now)
    o[SND_OWN_DIST] = (float)(inside ? 0 : od);
    if (S.freeCam) { o[SND_SPEED] = o[SND_POWER] = o[SND_BRAKE] = o[SND_HORN] = o[SND_BELL] = 0; o[SND_OWN_DIST] = 1e6f; }      // (the free camera: no train of the player's to hear)
    if (!inside && od >= 1) { double b[3]; bearing(op, ear, right, up, back, b); o[SND_OWN_PAN] = (float)b[0]; o[SND_OWN_UP] = (float)b[1]; o[SND_OWN_BACK] = (float)b[2]; }      // (inside: heard all round)
    o[SND_STREET] = mid > ROUTE_STREET0 - 10 || world_track_paved(mid) ? 1.0f : 0.0f;
    o[SND_BRIDGE] = (float)bridge; o[SND_CURVE] = (float)curve;
    o[SND_CARS] = (float)(S.freight ? 8 : S.ctaCars ? S.ctaCars : S.coachCars ? S.coachCars : 4); o[SND_ACCEL] = (float)t.accel; o[SND_EMERGENCY] = t.emergency ? 1 : 0;

    // the others: gathered, then the nearest kept. Those found by their place on the line are looked for about the ear's
    // place on it: the train's, or with the free camera the camera's (the parked train stands far off the map)
    const double es = S.freeCam ? S.freeS : t.s;
    struct Src { int id, kind; double d, dir[3], a; int flags; };
    Src all[96]; int n = 0;
    auto add = [&](int id, int kind, V3 p, double reach, double a, int flags) {
        double d = length(p - ear);
        if (d > reach || n >= 96) return;
        Src& s = all[n++]; s.id = id; s.kind = kind; s.d = d; s.a = a; s.flags = flags;
        bearing(p, ear, right, up, back, s.dir);
    };
    // Another train, n cars (or trucks) of it, each told where it stands by car(i): it is heard from its nearest part, so it comes
    // with its first car and goes with its last. Near by, its knocks go into the report, its curve into its flags, and its motors
    // are heard each from its own place. pulls: how many places of it have motors.
    static MotorSet sets[SND_MAX]; int nsets = 0;
    auto train = [&](int id, int n, double reach, double tv, int flags, int pulls, auto car) {
        Wheels w; if (n < 1) return;
        w.add(car(0)); if (n > 1) w.add(car(n - 1));                             // (far off: from its two ends)
        if (length(w.nearest(ear) - ear) < 2 * KNOCK_REACH) {
            w.n = 0; for (int i = 0; i < n; i++) w.add(car(i));
            if (tv > 0.1) { wheels_knock(w, id, tv, ear, dt, frogs, nf, o); flags |= (int)(wheels_curve(w, ear, false) * 15 + 0.5) * SND_F_CURVE; }
            if (tv > 0.05 && nsets < SND_MAX) { const MotorSet m = motors_of(w, id, ear); if (m.near < MOTOR_REACH) sets[nsets++] = m; }
        }
        add(id, SND_TRAIN, w.nearest(ear) + V3{0, 1.5, 0}, reach, tv, flags | pulls * SND_F_MOTORS);
    };
    auto nsl = [&](int k, double tv, int flags) {
        Train e = {}; int a, b;
        if (const int n = nsl_freight(S.nsl, k)) { int m; const FreightCar* f = freight_run_cars(S.nsl.trains[k].freight - 1, &m); train(100 + k, n, 900, tv, flags, LOCO_COUNTS, [&](int i) { const Placement p = nsl_freight_car(S.nsl, k, i, &a, &b, nullptr); return car_at(p, f[i].truckC, freight_pull(a)); }); }
        else if (nsl_electroliner(S.nsl, k, &e.s, &e.dir)) train(100 + k, TRAIN_TRUCKS, 900, tv, flags, TRAIN_TRUCKS - 1, [&](int i) { return car_at(train_truck_placement(e, line_route_of(S.nsl.trains[k].way), i), 0, truck_pull(i)); });
        else { const int c = nsl_car_count(S.nsl, k); train(100 + k, c, 900, tv, flags, c, [&](int i) { const Placement p = nsl_car_placement(S.nsl, k, i, &a); return car_at(p, NSL_TRUCK_C, coach_pull(a)); }); }
    };
    for (int k = 0; k < NSL_MAX_TRAINS && S.nsl.on; k++) {
        double f, tv, tl; int d; const int way = S.nsl.trains[k].way;      // (each on its own line, whichever is driven)
        if (!nsl_train(S.nsl, k, f, d, tv, tl, way)) {
            V3 mp; double mv;      // (after 0.2.82) a freight on the yards' tracks: its gong going while it moves
            if (nsl_on_move(S.nsl, k, &mp, &mv)) nsl(k, m_abs(mv), m_abs(mv) > 0.3 ? SND_F_BELL : 0);
            continue;
        }
        if (length(route_frame(line_route_of(way), f - d * tl / 2).p - ear) > 1500) continue;
        const LineAs as(way); int fl = S.nsl.trains[k].electro ? SND_F_HORN_TYPE : 0;
        if (crossing_whistle(line_scene_of(way), f, d, m_abs(tv))) fl |= SND_F_HORN;
        if ((f > ROUTE_STREET0 - 60 || world_track_paved(f)) && m_abs(tv) > 0.5) fl |= SND_F_BELL;                 // in Milwaukee's streets (and Greenleaf Avenue) the gong is kept going
        nsl(k, m_abs(tv), fl);
    }
    for (int k = 0; k < BRANCH_MAX_TRAINS; k++) {
        const int n = branch_car_count(S.branches, k); int type;
        if (!n || length(branch_train_point(S.branches, k) - ear) > 900 + n * NSL_CAR_L) continue;
        train(200 + k, n, 900, m_abs(S.branches.trains[k].v), 0, n, [&](int i) { const Placement p = branch_car_placement(S.branches, k, i, &type); return car_at(p, NSL_TRUCK_C, coach_pull(type)); });
    }
    // The Chicago & North Western's freights (src/cnw.h): what a North Shore freight gives, wheels and the motors under its
    // locomotives, and its horn for a street. A long train is heard from the eighty of its vehicles nearest the ear.
    for (int k = 0; k < CNW_MAX_TRAINS; k++) {
        const int n = cnw_cars(S.cnw, k); V3 fr, re;
        if (!n || !cnw_ends(S.cnw, k, &fr, &re)) continue;
        { const V3 e = re - fr; const double l2 = dot(e, e), u = l2 > 1e-6 ? m_clamp(dot(ear - fr, e) / l2, 0.0, 1.0) : 0; if (length(fr + e * u - ear) > 1300) continue; }
        int first = 0; const int take = n < 80 ? n : 80;
        if (n > take) { int best = 0; double bd = 1e30; for (int i = 0; i < n; i += 8) { const double d = length(cnw_car(S.cnw, k, i, nullptr, nullptr).o - ear); if (d < bd) { bd = d; best = i; } } first = best - take / 2; if (first < 0) first = 0; if (first > n - take) first = n - take; }
        train(400 + k, take, 900, m_abs(S.cnw.trains[k].v), cnw_whistling(S.cnw, k) ? SND_F_HORN | SND_F_HORN_TYPE : 0, LOCO_COUNTS, [&](int i) { int kind, liv, which; const Placement p = cnw_car(S.cnw, k, first + i, &kind, &liv, &which); return car_at(p, S.cnw.trains[k].cars[which].truckC, freight_pull(kind)); });
    }
    for (int k = 0; k < CTA_MAX_TRAINS && S.ctaOn; k++) {
        const CtaTrain& c = S.cta.trains[k]; const int n = c.live ? cta_car_count(S.cta, k) : 0; int type;
        if (!n || length(cta_train_point(S.cta, rd, k) - ear) > 700 + n * CTA_CAR_L) continue;
        train(300 + k, n, 700, m_abs(c.v), SND_F_CTA, n, [&](int i) { return car_at(cta_car_placement(S.cta, rd, k, i, &type), CTA_TRUCK_C, 1); });
    }
    for (int q = 0; q < nsets && (int)o[SND_MOTORS] < SND_MOTOR_MAX; q++) {      // (the nearest trains first, each whole)
        int b = q; for (int j = q + 1; j < nsets; j++) if (sets[j].near < sets[b].near) b = j;
        const MotorSet m = sets[b]; sets[b] = sets[q]; sets[q] = m;
        if ((int)o[SND_MOTORS] + m.n <= SND_MOTOR_MAX) motors(m);
    }
    for (int i = 0; i < MAX_CROSSINGS; i++) { Frame fr; if (S.crossings[i].active && sim_crossing(i, fr)) add(1000 + i, SND_CROSSING, fr.p + fr.r * 7.0 + V3{0, 3, 0}, 600, 1, 0); }
    if (S.traffic) for (int i = 0, nc = traffic_count(*S.traffic); i < nc; i++) {
        int k = traffic_siren(*S.traffic, i);
        if (!k || m_abs(traffic_car_s(*S.traffic, i) - es) > 900) continue;
        V3 fw; V3 p = traffic_car(*S.traffic, sc, i, fw);
        add(4000 + i, SND_SIREN, p + V3{0, 1.5, 0}, 700, k, 0);
    }
    // the landmark churches, as far as their bells carry (web/music.js rings them, and in December plays their music)
    const bool leap = (S.year % 4 == 0 && S.year % 100 != 0) || S.year % 400 == 0, december = S.dayOfYear >= 335 + (leap ? 1 : 0);
    const int midnight = midnight_piece(S, leap);
    for (int k = 0; k < NSKYLINE_CHURCH; k++) {
        const SkyChurch& c = SKYLINE_CHURCH[k]; V3 p = skyline_position(c.building);
        p.y = world_ground(rd, p.x, p.z) + c.belfry;
        add(5000 + k, SND_CHURCH, p, 3000, S.clock, (december ? 1 : 0) | (c.size << 1) | (S.dayOfYear << 6) | (midnight << 15) | (c.catholic << 17));
    }
    int m = 0;
    for (; m < SND_MAX && m < n; m++) {
        int b = m;
        for (int j = m + 1; j < n; j++) if (all[j].d < all[b].d) b = j;
        Src s = all[b]; all[b] = all[m]; all[m] = s;
        float* q = o + SND_HEAD + m * SND_W;
        q[0] = (float)s.id; q[1] = (float)s.kind; q[2] = (float)s.d; q[3] = (float)s.dir[0]; q[4] = (float)doppler(s.id, s.d, dt); q[5] = (float)s.a; q[6] = (float)s.flags;
        q[7] = (float)s.dir[1]; q[8] = (float)s.dir[2];
    }
    o[SND_N] = (float)m;
}
