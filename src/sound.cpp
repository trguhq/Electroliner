// What can be heard: the simulator's account of every sound source for the page to synthesize
// (web/sound.js: FM voices and filtered noise). Nothing is played here. Each frame it fills
// g->snd: the player's own train (speed, power, brake, horn, bell, what it runs on), then the
// nearest other sources (trains, crossing bells, sirens, church bells), each with its distance
// from the ear, the way to it in the camera's frame (right, up, behind: the page places each
// sound around the listener by it), and its Doppler factor: the pitch a source is heard at, from
// how fast the distance between it and the ear is closing or opening.
#include "sim.h"
#include "freight_run.h"
#include "skyline.h"

const double SOUND_C = 343.0;                   // m/s, the speed of sound
struct Heard { int id; float d, rate; int seen; };
static Heard heard[64]; static int stamp;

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
    struct Car { V3 o, h; double half; } c[2 * FREIGHT_RUN_MAX_CARS]; int n = 0;      // a car: its middle, the way it lies, and from there to its trucks' centres (0: a truck by itself)
    void add(const Placement& p, double truckC) { if (n < 2 * FREIGHT_RUN_MAX_CARS) c[n++] = Car{p.o, p.z * -1.0, truckC / 2}; }
};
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
    if (!S.freeCam && v > 0.1) {
        Wheels w; int type, livery;
        if (S.freight) { int n = 0; const FreightCar* f = freight_run_cars(S.freight - 1, &n); for (int i = 0; i < n; i++) w.add(sim_player_freight_car(i, &type, &livery), f[i].truckC); }
        else if (S.ctaCars) for (int i = 0; i < S.ctaCars; i++) w.add(cta_player_car(rd, i, &type), CTA_TRUCK_C);
        else if (S.coachCars) for (int i = 0; i < S.coachCars; i++) w.add(nsl_place_car(rd, t.s, t.dir, i, S.coachCars, &type), NSL_TRUCK_C);
        else for (int i = 0; i < TRAIN_TRUCKS; i++) w.add(train_truck_placement(t, rd, i), 0);
        curve = wheels_curve(w, ear, inside); wheels_knock(w, 0, v, ear, dt, frogs, nf, o);
    }
    double bridge = 0;
    for (int i = 0; i < rd.nspans; i++) if (rd.spans[i].kind == SPAN_BRIDGE && mid > rd.spans[i].s0 - 10 && mid < rd.spans[i].s1 + 10) bridge = 1;
    o[SND_N] = 0; o[SND_SPEED] = (float)v;
    o[SND_POWER] = (float)(t.emergency ? 0 : m_max(t.lever, 0.0)); o[SND_BRAKE] = (float)(t.emergency ? 1 : m_max(-t.lever, 0.0));
    o[SND_INSIDE] = inside ? 1 : 0; o[SND_HORN] = S.keyHorn ? 1 : 0; o[SND_BELL] = S.bell && !S.ctaCars ? 1 : 0;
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
    // another train's wheels, where they can be heard: its knocks go into the report, its curve into its flags
    auto wheels = [&](int id, V3 mid, double tl, double tv, auto fill) {
        if (m_abs(tv) < 0.1 || length(mid - ear) > tl / 2 + 2 * KNOCK_REACH) return 0;
        Wheels w; fill(w); wheels_knock(w, id, m_abs(tv), ear, dt, frogs, nf, o);
        return (int)(wheels_curve(w, ear, false) * 15 + 0.5) * SND_F_CURVE;
    };
    auto nsl_wheels = [&](int k, V3 mid, double tv) {
        return wheels(100 + k, mid, nsl_length(S.nsl, k), tv, [&](Wheels& w) {
            Train e = {}; int a, b;
            if (const int n = nsl_freight(S.nsl, k)) { int m; const FreightCar* f = freight_run_cars(S.nsl.trains[k].freight - 1, &m); for (int i = 0; i < n; i++) w.add(nsl_freight_car(S.nsl, rd, k, i, &a, &b, nullptr), f[i].truckC); }
            else if (nsl_electroliner(S.nsl, k, &e.s, &e.dir)) for (int i = 0; i < TRAIN_TRUCKS; i++) w.add(train_truck_placement(e, rd, i), 0);
            else for (int i = 0; i < nsl_car_count(S.nsl, k); i++) w.add(nsl_car_placement(S.nsl, rd, k, i, &a), NSL_TRUCK_C);
        });
    };
    for (int k = 0; k < NSL_MAX_TRAINS && S.nsl.on; k++) {
        double f, tv, tl; int d;
        if (!nsl_train(S.nsl, k, f, d, tv, tl)) {
            V3 mp; double mv;      // (after 0.2.82) a freight on the yards' tracks: heard from its middle, its gong going while it moves
            if (nsl_on_move(S.nsl, k, &mp, &mv)) add(100 + k, SND_TRAIN, mp + V3{0, 1.5, 0}, 900, m_abs(mv), (m_abs(mv) > 0.3 ? SND_F_BELL : 0) | nsl_wheels(k, mp, mv));
            continue;
        }
        double m = f - d * tl / 2;
        if (m_abs(m - es) > 1500) continue;
        Frame fr = route_frame(rd, m); double lat = d < 0 ? route_southbound(rd, m) : 0; if (lat >= TRACK_ABSENT) lat = 0;
        int fl = S.nsl.trains[k].electro ? SND_F_HORN_TYPE : 0;
        if (crossing_whistle(sc, f, d, m_abs(tv))) fl |= SND_F_HORN;
        if ((f > ROUTE_STREET0 - 60 || world_track_paved(f)) && m_abs(tv) > 0.5) fl |= SND_F_BELL;                 // in Milwaukee's streets (and Greenleaf Avenue) the gong is kept going
        const V3 p = fr.p + fr.r * lat; add(100 + k, SND_TRAIN, p + V3{0, 1.5, 0}, 900, m_abs(tv), fl | nsl_wheels(k, p, tv));
    }
    for (int k = 0; k < BRANCH_MAX_TRAINS; k++) {
        const int n = branch_car_count(S.branches, k); if (!n) continue;
        const V3 p = branch_train_point(S.branches, k); const double tv = m_abs(S.branches.trains[k].v); int type;
        add(200 + k, SND_TRAIN, p + V3{0, 1.5, 0}, 900, tv, wheels(200 + k, p, n * NSL_CAR_L, tv, [&](Wheels& w) { for (int i = 0; i < n; i++) w.add(branch_car_placement(S.branches, k, i, &type), NSL_TRUCK_C); }));
    }
    for (int k = 0; k < CTA_MAX_TRAINS && S.ctaOn; k++) {
        const CtaTrain& c = S.cta.trains[k];
        if (!c.live) continue;
        const V3 p = cta_train_point(S.cta, rd, k); const int n = cta_car_count(S.cta, k); int type;
        add(300 + k, SND_TRAIN, p + V3{0, 1.5, 0}, 700, m_abs(c.v), SND_F_CTA | wheels(300 + k, p, n * CTA_CAR_L, c.v, [&](Wheels& w) { for (int i = 0; i < n; i++) w.add(cta_car_placement(S.cta, rd, k, i, &type), CTA_TRUCK_C); }));
    }
    for (int i = 0; i < sc.ncross && i < MAX_CROSSINGS; i++) {
        if (!S.crossings[i].active || m_abs(sc.cross[i].s - es) > 900) continue;
        Frame fr = route_frame(rd, sc.cross[i].s);
        add(1000 + i, SND_CROSSING, fr.p + fr.r * 7.0 + V3{0, 3, 0}, 600, 1, 0);
    }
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
