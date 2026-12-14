#include "sim.h"

static Sim* g;
Sim& sim_get() { return *g; }

static const V3 SUN = {-0.42, 0.74, 0.52};      // from the south-west, mid afternoon
static const double FOG_K = 1.0 / 4200.0;

static Mesh build_sky() {
    MeshBuilder mb;
    const int NA = 24, NE = 10;
    Col horizon = rgb(0.74, 0.80, 0.86), zenith = rgb(0.27, 0.46, 0.76);
    for (int e = 0; e <= NE; e++)
        for (int a = 0; a <= NA; a++) {
            double el = -0.35 + (PI / 2 + 0.35) * e / NE, az = 2 * PI * a / NA;
            double t = m_clamp(el / (PI / 2), 0, 1);
            t = 1 - (1 - t) * (1 - t) * (1 - t);
            Col c = rgb(horizon.r / 255.0 + (zenith.r - horizon.r) / 255.0 * t,
                        horizon.g / 255.0 + (zenith.g - horizon.g) / 255.0 * t,
                        horizon.b / 255.0 + (zenith.b - horizon.b) / 255.0 * t);
            mb.vert(V3{m_cos(el) * m_cos(az), m_sin(el), m_cos(el) * m_sin(az)} * 50.0, V3{0, 1, 0}, c);
        }
    for (int e = 0; e < NE; e++)
        for (int a = 0; a < NA; a++) {
            u32 i = (u32)(e * (NA + 1) + a);
            mb.tri(i, i + 1, i + NA + 2); mb.tri(i, i + NA + 2, i + NA + 1);
        }
    return mb.finish();
}

static void sbox(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
    mb.quad(p[2], p[6], p[7], p[3], c); mb.quad(p[0], p[1], p[5], p[4], scale(c, 0.6));
    mb.quad(p[1], p[3], p[7], p[5], scale(c, 0.85)); mb.quad(p[0], p[4], p[6], p[2], scale(c, 0.85));
    mb.quad(p[4], p[5], p[7], p[6], scale(c, 0.75)); mb.quad(p[0], p[2], p[3], p[1], scale(c, 0.75));
}
static void disc(MeshBuilder& mb, V3 c, double r, double facing, Col col) {
    const int S = 14; V3 n = {0, 0, facing};
    u32 v = mb.vert(c, n, col);
    for (int k = 0; k <= S; k++) { double a = 2 * PI * k / S; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, col); }
    for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
}
// Crossing signal, generic for the period: a mast with a crossbuck, a pair of
// flashing lamps back to back, and a gate arm. Local x runs along the arm (across
// the road), z faces the traffic. The arm and the lit lamp are separate meshes.
const double SIG_ARM_Y = 1.25, SIG_LAMP_Y = 2.45, SIG_LAMP_X = 0.40, SIG_ARM_LEN = 5.0;
static void build_signals() {
    MeshBuilder mb;
    Col alu = rgb(0.62, 0.63, 0.64), black = rgb(0.08, 0.08, 0.09), white = rgb(0.92, 0.92, 0.88);
    sbox(mb, V3{-0.07, 0, -0.07}, V3{0.07, 4.2, 0.07}, alu);                    // mast
    sbox(mb, V3{-0.28, 0, -0.28}, V3{0.28, 0.35, 0.28}, rgb(0.55, 0.55, 0.52)); // footing
    sbox(mb, V3{-0.30, 0.9, -0.42}, V3{0.22, 1.6, -0.08}, alu);                 // gate mechanism
    sbox(mb, V3{-0.62, SIG_LAMP_Y - 0.04, -0.05}, V3{0.62, SIG_LAMP_Y + 0.04, 0.05}, alu);
    for (int sd = -1; sd <= 1; sd += 2)
        for (int f = -1; f <= 1; f += 2) {
            disc(mb, V3{sd * SIG_LAMP_X, SIG_LAMP_Y, f * 0.10}, 0.26, f, black);        // backgrounds
            disc(mb, V3{sd * SIG_LAMP_X, SIG_LAMP_Y, f * 0.11}, 0.11, f, rgb(0.30, 0.04, 0.03));   // dark lenses
        }
    for (int k = -1; k <= 1; k += 2)                                              // crossbuck
        for (int f = -1; f <= 1; f += 2) {
            V3 d = normalize(V3{1.0, k * 0.62, 0}) * 0.95, t = normalize(V3{-k * 0.62, 1.0, 0}) * 0.11, o = {0, 3.55, f * 0.09};
            if (f > 0) mb.quad(o - d - t, o + d - t, o + d + t, o - d + t, white); else mb.quad(o + d - t, o - d - t, o - d + t, o + d + t, white);
        }
    g->sigMast = mb.finish();
    MeshBuilder arm;                                                              // pivot at the origin, along +x
    sbox(arm, V3{-0.9, -0.09, -0.06}, V3{-0.1, 0.09, 0.06}, black);              // counterweight
    for (int k = 0; k < 10; k++) sbox(arm, V3{k * SIG_ARM_LEN / 10, -0.07, -0.025}, V3{(k + 1) * SIG_ARM_LEN / 10, 0.07, 0.025}, k & 1 ? black : white);
    g->sigArm = arm.finish();
    MeshBuilder lamp;
    for (int f = -1; f <= 1; f += 2) disc(lamp, V3{0, 0, f * 0.115}, 0.12, f, rgb(1.0, 0.16, 0.08));
    g->sigLamp = lamp.finish();
}

// Stations, as guesses until photographs or plans are to hand: platforms of the right
// kind in the right place, and at Dempster Street a plain station building.
static Mesh build_stations(const World& w) {
    const RouteData& rd = *w.route;
    MeshBuilder mb;
    Col conc = rgb(0.60, 0.59, 0.56), timber = rgb(0.42, 0.33, 0.24), brick = rgb(0.56, 0.38, 0.28), roof = rgb(0.24, 0.30, 0.27);
    V3 anchor = route_frame(rd, 0).p;
    auto platform = [&](double s0, double s1, double lat0, double lat1, double h, Col c) {
        V3 up = {0, h, 0}, dn = {0, -1.6, 0};
        for (double s = s0; s < s1 - 0.01; s += 5) {
            Frame a = route_frame(rd, s), b = route_frame(rd, m_min(s + 5, s1));
            V3 a0 = a.p + a.r * lat0 - anchor, a1 = a.p + a.r * lat1 - anchor, b0 = b.p + b.r * lat0 - anchor, b1 = b.p + b.r * lat1 - anchor;
            mb.quad(a0 + up, a1 + up, b1 + up, b0 + up, c);
            mb.quad(a0 + dn, a0 + up, b0 + up, b0 + dn, scale(c, 0.7)); mb.quad(a1 + up, a1 + dn, b1 + dn, b1 + up, scale(c, 0.7));
        }
        for (int e = 0; e < 2; e++) {                                               // closed ends
            Frame a = route_frame(rd, e ? s1 : s0);
            V3 a0 = a.p + a.r * lat0 - anchor, a1 = a.p + a.r * lat1 - anchor;
            if (e) mb.quad(a0 + dn, a1 + dn, a1 + up, a0 + up, scale(c, 0.6)); else mb.quad(a1 + dn, a0 + dn, a0 + up, a1 + up, scale(c, 0.6));
        }
    };
    auto canopy = [&](double s0, double s1, double lat, double h) {
        for (double s = s0; s < s1 - 0.1; s += 5) {
            Frame a = route_frame(rd, s), b = route_frame(rd, m_min(s + 5, s1));
            V3 up = {0, h + 3.3, 0}, a0 = a.p + a.r * (lat - 1.7) - anchor + up, a1 = a.p + a.r * (lat + 1.7) - anchor + up, b0 = b.p + b.r * (lat - 1.7) - anchor + up, b1 = b.p + b.r * (lat + 1.7) - anchor + up;
            mb.quad(a0, a1, b1, b0, roof); mb.quad(a0, b0, b1, a1, scale(roof, 0.6));
            V3 post = a.p + a.r * lat - anchor;
            sbox(mb, post + V3{-0.08, h, -0.08}, post + V3{0.08, h + 3.3, 0.08}, timber);
        }
    };
    // Howard Street: high-level 'L' platforms either side of the two tracks
    platform(10, 150, 1.65, 5.2, 1.05, timber); platform(10, 150, -TRACK_SPACING - 5.2, -TRACK_SPACING - 1.65, 1.05, timber);
    canopy(40, 120, 3.4, 1.05); canopy(40, 120, -TRACK_SPACING - 3.4, 1.05);
    // Dempster Street: low platforms, a shelter, and the station building on the east side
    double e = route_length(rd);
    for (int i = 0; i < w.scene->nstations; i++) if (w.scene->stations[i].kind == STATION_MAIN) e = w.scene->stations[i].s + 10;
    platform(e - 125, e - 5, 1.9, 5.5, 0.22, conc); platform(e - 125, e - 5, -TRACK_SPACING - 5.5, -TRACK_SPACING - 1.9, 0.22, conc);
    canopy(e - 90, e - 40, -TRACK_SPACING - 3.7, 0.22);
    Frame f = route_frame(rd, e - 40);
    V3 o = f.p + f.r * 12.5 - anchor;
    V3 ax = f.t, ay = f.r;
    auto P = [&](double u, double v, double y) { return o + ax * u + ay * v + V3{0, y, 0}; };
    double hu = 15, hv = 5.5, wall = 4.6;
    mb.quad(P(-hu, -hv, -0.6), P(hu, -hv, -0.6), P(hu, -hv, wall), P(-hu, -hv, wall), brick);
    mb.quad(P(hu, hv, -0.6), P(-hu, hv, -0.6), P(-hu, hv, wall), P(hu, hv, wall), brick);
    mb.quad(P(-hu, hv, -0.6), P(-hu, -hv, -0.6), P(-hu, -hv, wall), P(-hu, hv, wall), scale(brick, 0.9));
    mb.quad(P(hu, -hv, -0.6), P(hu, hv, -0.6), P(hu, hv, wall), P(hu, -hv, wall), scale(brick, 0.9));
    double ov = 1.6;                                                              // broad hipped roof with deep eaves
    V3 r0 = P(-hu + hv, 0, wall + 3.0), r1 = P(hu - hv, 0, wall + 3.0);
    V3 e0 = P(-hu - ov, -hv - ov, wall - 0.3), e1 = P(hu + ov, -hv - ov, wall - 0.3), e2 = P(hu + ov, hv + ov, wall - 0.3), e3 = P(-hu - ov, hv + ov, wall - 0.3);
    mb.quad(e0, e1, r1, r0, roof); mb.quad(e2, e3, r0, r1, roof);
    u32 v = mb.vert(e3, normalize(cross(r0 - e3, e0 - e3)), scale(roof, 0.9)); mb.vert(e0, V3{0, 1, 0}, scale(roof, 0.9)); mb.vert(r0, V3{0, 1, 0}, scale(roof, 0.9)); mb.tri(v, v + 1, v + 2);
    v = mb.vert(e1, V3{0, 1, 0}, scale(roof, 0.9)); mb.vert(e2, V3{0, 1, 0}, scale(roof, 0.9)); mb.vert(r1, V3{0, 1, 0}, scale(roof, 0.9)); mb.tri(v, v + 1, v + 2);
    for (int k = -5; k <= 5; k++)                                                 // windows on the track side
        mb.quad(P(k * 2.6 - 0.6, -hv - 0.05, 1.0), P(k * 2.6 + 0.6, -hv - 0.05, 1.0), P(k * 2.6 + 0.6, -hv - 0.05, 3.2), P(k * 2.6 - 0.6, -hv - 0.05, 3.2), rgb(0.13, 0.15, 0.17));
    // Dempster Street's parking lot (the CERA map marks one), beyond the station building
    {
        Frame fl = route_frame(rd, e - 62);
        V3 c = fl.p + fl.r * 44;
        SceneLot lot = {(float)c.x, (float)c.z, (float)fl.t.x, (float)fl.t.z, 46, 19, 22, 50};
        lot_emit(mb, w, lot, anchor);
        SceneLot lot2 = {(float)(c.x + fl.r.x * 3), (float)(c.z + fl.r.z * 3), (float)-fl.t.x, (float)-fl.t.z, 46, 16, 14, 51};
        lot_emit(mb, w, lot2, anchor);
    }
    // The local stations closed 3/27/48 (CERA track map 1 shows high-level platforms at
    // each). Taken as still standing, disused, in 1950; everything but their place is a guess.
    const SceneData& sc = *w.scene;
    Col weathered = rgb(0.40, 0.36, 0.30);
    for (int i = 0; i < sc.nstations; i++) {
        const SceneStation& st = sc.stations[i];
        if (st.kind == STATION_MAIN) continue;
        if (st.kind == STATION_STOP) {                                            // a wayside stop: low platforms, a shelter, a few cars
            platform(st.s - 95, st.s + 8, 1.9, 5.0, 0.22, conc); platform(st.s - 95, st.s + 8, -TRACK_SPACING - 5.0, -TRACK_SPACING - 1.9, 0.22, conc);
            canopy(st.s - 60, st.s - 35, 3.6, 0.22);
            Frame fh = route_frame(rd, st.s - 45);
            V3 o = fh.p + fh.r * 9.0 - anchor;
            sbox(mb, o + V3{-2.2, -0.4, -3.2}, o + V3{2.2, 2.9, 3.2}, brick);
            sbox(mb, o + V3{-3.0, 2.9, -4.0}, o + V3{3.0, 3.15, 4.0}, roof);
            V3 c = fh.p + fh.r * 26;
            SceneLot lot = {(float)c.x, (float)c.z, (float)fh.t.x, (float)fh.t.z, 20, 9, 5, 77};
            lot_emit(mb, w, lot, anchor);
            continue;
        }
        bool cut = st.kind == STATION_CUT;
        double a = cut ? st.s - 38 : st.s + 14, b = a + 76;
        platform(a, b, 1.65, 4.4, 1.05, weathered); platform(a, b, -TRACK_SPACING - 4.4, -TRACK_SPACING - 1.65, 1.05, weathered);
        Frame fs = route_frame(rd, cut ? st.s : st.s + 30);
        if (cut) {
            // stairs from each platform up to the street bridge, and a small station house on the bridge
            double deck = fs.p.y + 5.4;
            for (int o = 0; o < sc.novers; o++) if (m_abs(sc.overs[o].s - st.s) < 30) deck = world_over_level(w, o);
            for (int side = -1; side <= 1; side += 2) {
                double l0 = side > 0 ? 3.0 : -TRACK_SPACING - 4.4, l1 = side > 0 ? 4.4 : -TRACK_SPACING - 3.0;
                const int N = 12;
                for (int k = 0; k < N; k++) {
                    Frame fa = route_frame(rd, st.s + 16 - k * 0.9);
                    double y0 = fa.p.y + 1.05 + (deck - fa.p.y - 1.05) * k / N, y1 = fa.p.y + 1.05 + (deck - fa.p.y - 1.05) * (k + 1) / N;
                    V3 p0 = fa.p + fa.r * l0 - anchor, p1 = fa.p + fa.r * l1 - anchor, t = fa.t * -0.9;
                    p0.y = p1.y = y1 - anchor.y;
                    mb.quad(p0, p1, p1 + t, p0 + t, weathered);
                    V3 q0 = p0, q1 = p1; q0.y = q1.y = y0 - anchor.y;
                    mb.quad(q0, q1, p1, p0, scale(weathered, 0.8));
                }
            }
            V3 o = fs.p + fs.r * 7.5 - anchor; o.y = deck - anchor.y;
            sbox(mb, o + V3{-2.6, 0, -2.2}, o + V3{2.6, 3.1, 2.2}, brick);
            sbox(mb, o + V3{-3.0, 3.1, -2.6}, o + V3{3.0, 3.35, 2.6}, roof);
        } else {
            V3 o = fs.p + fs.r * 8.5 - anchor;
            sbox(mb, o + V3{-3.2, -0.5, -4.5}, o + V3{3.2, 3.3, 4.5}, brick);
            sbox(mb, o + V3{-4.0, 3.3, -5.3}, o + V3{4.0, 3.55, 5.3}, roof);
            sbox(mb, o + V3{-2.4, 3.55, -3.6}, o + V3{2.4, 4.3, 3.6}, roof);
        }
    }
    return mb.finish();
}

// Automatic block signals, one for our direction at each place the CERA track map
// shows a pair. The type is a guess: a three-light colour signal on a mast.
const double SIG_HEAD_Y = 4.3;
static void build_block_signals() {
    MeshBuilder mb;
    Col alu = rgb(0.60, 0.61, 0.62), black = rgb(0.07, 0.07, 0.08);
    sbox(mb, V3{-0.07, -0.6, -0.07}, V3{0.07, SIG_HEAD_Y + 0.75, 0.07}, alu);
    sbox(mb, V3{-0.25, SIG_HEAD_Y - 0.65, 0.06}, V3{0.25, SIG_HEAD_Y + 0.65, 0.16}, black);
    for (int k = 0; k < 3; k++) disc(mb, V3{0, SIG_HEAD_Y + 0.40 - k * 0.40, 0.165}, 0.10, 1, rgb(0.14, 0.14, 0.14));
    sbox(mb, V3{-0.18, 2.6, 0.06}, V3{0.18, 2.85, 0.09}, rgb(0.9, 0.9, 0.86));   // number plate
    g->blockSignal = mb.finish();
    const Col lit[3] = {rgb(0.25, 1.0, 0.45), rgb(1.0, 0.80, 0.15), rgb(1.0, 0.15, 0.08)};
    for (int k = 0; k < 3; k++) { MeshBuilder l; disc(l, V3{0, SIG_HEAD_Y + 0.40 - k * 0.40, 0.17}, 0.11, 1, lit[k]); g->blockLamp[k] = l.finish(); }
}
// 0 green, 1 yellow, 2 red: red with the train in the block beyond, yellow with it in the block after
static int block_aspect(const SceneData& sc, int i, const Train& t) {
    double head = t.s, tail = t.s - TRAIN_LENGTH;
    double a = sc.signals[i].s, b = i + 1 < sc.nsignals ? sc.signals[i + 1].s : 1e9, c = i + 2 < sc.nsignals ? sc.signals[i + 2].s : 1e9;
    if (head >= a && tail < b) return 2;
    if (head >= b && tail < c) return 1;
    return 0;
}

// Where the two signals of a crossing stand (k = 0, 1): one on each side of the
// tracks, on the right of the road as traffic approaches. However the road slants
// across, the mast and the whole lowered arm are kept clear of the trains.
const double SIGNAL_CLEAR = 2.9;      // from the nearest track centre
Placement signal_place(const RouteData& rd, const SceneCrossing& c, int k, double& armLen) {
    Frame f = route_frame(rd, c.s);
    V3 u = normalize(V3{c.ux, 0, c.uz});
    double side = k ? -1 : 1;
    V3 toward = u * -side;                                                        // the way traffic approaches
    V3 right = normalize(cross(toward, V3{0, 1, 0}));
    armLen = c.width / 2 + 0.8;
    double off = c.width / 2 + 1.0, ur = dot(u, f.r), rr = dot(right, f.r);
    if (m_abs(ur) < 0.15) ur = ur < 0 ? -0.15 : 0.15;                             // a road almost along the track
    // going out this side of the crossing takes us to the right of the track, or to the left
    bool toRight = ur * side > 0;
    double mastLat = off * rr, tipLat = (off - armLen) * rr;                      // lateral position with no shift along the road
    double need = toRight ? SIGNAL_CLEAR - m_min(mastLat, tipLat) : -(TRACK_SPACING + SIGNAL_CLEAR) - m_max(mastLat, tipLat);
    double along = need / ur;                                                     // shift along the road to get clear
    if (along * side < 4) along = side * 4;                                       // and never closer than this to the middle
    V3 o = f.p + u * along + right * off;
    o.y = world_ground(rd, o.x, o.z);
    V3 x = right * -1.0;
    return {o, x, {0, 1, 0}, cross(x, V3{0, 1, 0})};
}

static void crossings_step(double dt) {
    const SceneData& sc = *g->world.scene;
    const Train& t = g->train;
    for (int i = 0; i < sc.ncross && i < MAX_CROSSINGS; i++) {
        Crossing& c = g->crossings[i];
        double ahead = sc.cross[i].s - t.s, warn = m_max(t.v * 25, 120);
        bool on = (t.v > 0.5 && ahead > 0 && ahead < warn) || (ahead <= 10 && ahead > -(TRAIN_LENGTH + 15));
        if (on && !c.active) c.since = g->time;
        c.active = on;
        if (on) { if (g->time - c.since > 3) c.gate = m_min(c.gate + dt / 7, 1); }
        else c.gate = m_max(c.gate - dt / 6, 0);
    }
}

void sim_init() {
    g = (Sim*)el_alloc(sizeof(Sim));
    memset((void*)g, 0, sizeof(Sim));
    world_init(g->world, route_howard_dempster, scene_howard_dempster);
    build_signals();
    g->stations = build_stations(g->world);
    build_block_signals();
    g->traffic = traffic_create(g->world);
    g->train.s = TRAIN_LENGTH + 4;
    g->train.lever = -1;
    train_build(g->meshes);
    g->sky = build_sky();
    world_update(g->world, g->train.s, 0);
}

void sim_key(int key, int down) {
    if (key == KEY_POWER) g->keyPower = down != 0;
    if (key == KEY_BRAKE) g->keyBrake = down != 0;
    if (!down) return;
    if (key == KEY_EMERGENCY) { g->train.emergency = true; g->train.lever = -1; }
    if (key == KEY_CAMERA) g->camera = (g->camera + 1) % CAM_COUNT;
    if (key == KEY_CONFIDENCE) { g->world.showConfidence = !g->world.showConfidence; world_reload(g->world); }
    if (key == KEY_RESET) { g->train.s = TRAIN_LENGTH + 4; g->train.v = 0; g->train.lever = -1; world_update(g->world, g->train.s, 0); }
}

void sim_step(double dt) {
    Train& t = g->train;
    if (g->keyPower) t.lever = m_min(t.lever + 0.7 * dt, 1);
    if (g->keyBrake) t.lever = m_max(t.lever - 0.7 * dt, -1);
    const RouteData& rd = *g->world.route;
    for (double left = dt; left > 1e-9;) {              // fixed small steps keep the physics stable
        double h = left > 1.0 / 120 ? 1.0 / 120 : left;
        train_step(t, rd, h);
        left -= h;
    }
    g->time += dt;
    crossings_step(dt);
    traffic_step(*g->traffic, g->crossings, dt);
    world_update(g->world, t.s, 1);
    float* H = g->hud;
    H[HUD_SPEED] = (float)t.v; H[HUD_S] = (float)t.s; H[HUD_LENGTH] = (float)route_length(rd);
    H[HUD_GRADE] = (float)t.grade; H[HUD_LEVER] = (float)t.lever; H[HUD_ACCEL] = (float)t.accel;
    H[HUD_SECTIONS] = (float)g->world.loadedCount; H[HUD_CAMERA] = (float)g->camera;
    H[HUD_EMERGENCY] = t.emergency ? 1 : 0;
    // Stations as of 1950: the local stops between were closed in 1948. A stop counts
    // when the train comes to a stand with its front within 25 m of the mark.
    double mark[8]; int nmark = 0;
    mark[nmark++] = TRAIN_LENGTH + 4;                                             // Howard Street
    for (int i = 0; i < g->world.scene->nstations && nmark < 8; i++)
        if (g->world.scene->stations[i].kind >= STATION_MAIN) mark[nmark++] = g->world.scene->stations[i].s;
    double next = -1;
    for (int i = 0; i < nmark; i++) if (mark[i] > t.s + 26) { next = mark[i] - t.s; break; }
    H[HUD_NEXT_STOP] = (float)next;
    if (t.v != 0) { g->wasMoving = true; g->stoppedAt = 0; }
    else if (g->wasMoving) {
        g->wasMoving = false;
        for (int i = 0; i < nmark; i++) if (m_abs(t.s - mark[i]) < 25) { g->stoppedAt = i + 1; g->stopsMade++; }
    }
    H[HUD_STOPPED_AT] = (float)g->stoppedAt; H[HUD_STOPS_MADE] = (float)g->stopsMade;
}

struct View { V3 eye, r, u, b; };

static void draw(const View& v, const Mesh& m, const Placement& p, bool blend, int flags = 0) {
    int count = blend ? m.nBlend : m.nOpaque;
    if (!m.id || !count) return;
    float xf[22];
    V3 ax[3] = {p.x, p.y, p.z}, d = p.o - v.eye;      // the subtraction is where precision matters
    for (int c = 0; c < 3; c++) {
        xf[c * 4] = (float)dot(v.r, ax[c]); xf[c * 4 + 1] = (float)dot(v.u, ax[c]); xf[c * 4 + 2] = (float)dot(v.b, ax[c]); xf[c * 4 + 3] = 0;
    }
    xf[12] = (float)dot(v.r, d); xf[13] = (float)dot(v.u, d); xf[14] = (float)dot(v.b, d); xf[15] = 1;
    V3 up = {0, 1, 0};
    for (int c = 0; c < 3; c++) { xf[16 + c] = (float)dot(SUN, ax[c]) / (float)length(SUN); xf[19 + c] = (float)dot(up, ax[c]); }
    gfx_draw(m.id, xf, blend ? m.nOpaque : 0, count, flags | (blend ? DRAW_BLEND : 0));
}

void sim_draw(int w, int h) {
    const RouteData& rd = *g->world.route;
    const Train& t = g->train;
    // camera
    V3 eye, look;
    if (g->camCustom) {
        Frame f = route_frame(rd, t.s - g->camS);
        eye = f.p + f.r * g->camR + V3{0, g->camH, 0};
        look = route_frame(rd, t.s - g->lookS).p + V3{0, g->lookH, 0};
    } else if (g->camera == CAM_BROAD) {
        Frame f = route_frame(rd, t.s - TRAIN_LENGTH / 2);
        eye = f.p + f.r * -31.0 + V3{0, 2.4, 0};
        look = f.p + V3{0, 2.2, 0};
    } else if (g->camera == CAM_CAB) {
        // from the motorman's seat, looking along the track ahead
        Placement b0 = train_body_placement(t, rd, 0);
        double mid = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5;
        eye = b0.o + b0.x * CAB_EYE_X + b0.y * CAB_EYE_Y + b0.z * (CAB_EYE_D - mid);
        Frame fa = route_frame(rd, t.s + 70);
        look = fa.p + fa.r * CAB_EYE_X + V3{0, CAB_EYE_Y - 0.9, 0};
    } else if (g->camera == CAM_CHASE) {
        Frame f = route_frame(rd, t.s - TRAIN_LENGTH - 16);
        eye = f.p + f.r * 5.5 + V3{0, 5.2, 0};
        look = route_frame(rd, t.s + 15).p + V3{0, 1.5, 0};
    } else if (g->camera == CAM_SIDE) {
        Frame f = route_frame(rd, t.s + 13);
        eye = f.p + f.r * -12.0 + V3{0, 2.3, 0};
        look = route_frame(rd, t.s - 13).p + V3{0, 1.8, 0};
    } else if (g->camera == CAM_FRONT) {
        Frame f = route_frame(rd, t.s + 5.5);
        eye = f.p + f.r * -3.6 + V3{0, 1.9, 0};
        look = route_frame(rd, t.s - 5).p + V3{0, 2.1, 0};
    } else {
        Frame f = route_frame(rd, t.s - 150);
        eye = f.p + f.r * 60 + V3{0, 90, 0};
        look = route_frame(rd, t.s + 200).p;
    }
    View v;
    V3 fwd = normalize(look - eye);
    v.eye = eye; v.r = normalize(cross(fwd, V3{0, 1, 0})); v.u = cross(v.r, fwd); v.b = fwd * -1.0;

    float env[29];
    memset(env, 0, sizeof(env));
    double fovy = 55 * PI / 180, nearZ = g->camera == CAM_CAB && !g->camCustom ? 0.15 : 1.0, farZ = 16000, fl = 1 / m_tan(fovy / 2);
    env[0] = (float)(fl * h / w); env[5] = (float)fl; env[10] = (float)((farZ + nearZ) / (nearZ - farZ));
    env[11] = -1; env[14] = (float)(2 * farZ * nearZ / (nearZ - farZ));
    const float light[] = {0.85f, 0.80f, 0.70f, 0.36f, 0.42f, 0.52f, 0.22f, 0.21f, 0.18f, 0.74f, 0.80f, 0.86f, (float)FOG_K};
    for (int i = 0; i < 13; i++) env[16 + i] = light[i];
    gfx_begin(w, h, env);

    Placement id = {eye, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    draw(v, g->sky, id, false, DRAW_SKY);

    for (int i = 0; i < g->world.ntx * g->world.ntz; i++) {
        const Tile& tl = g->world.tiles[i];
        if (tl.loaded) draw(v, tl.mesh, Placement{tl.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false);
    }
    draw(v, g->stations, Placement{route_frame(rd, 0).p, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false);
    const SceneData& sc = *g->world.scene;
    for (int i = 0; i < sc.ncross && i < MAX_CROSSINGS; i++) {
        if (m_abs(sc.cross[i].s - t.s) > 2500) continue;
        const Crossing& c = g->crossings[i];
        bool flash = c.active || c.gate > 0.02;
        int phase = (int)(g->time * 1.6) & 1;
        for (int k = 0; k < 2; k++) {
            double len;
            Placement p = signal_place(rd, sc.cross[i], k, len);
            draw(v, g->sigMast, p, false);
            double a = (1 - c.gate) * 1.48;
            Placement arm = {p.o + p.y * SIG_ARM_Y + p.z * -0.25, (p.x * m_cos(a) + p.y * m_sin(a)) * (len / SIG_ARM_LEN), p.y * m_cos(a) - p.x * m_sin(a), p.z};
            draw(v, g->sigArm, arm, false);
            if (flash) draw(v, g->sigLamp, Placement{p.o + p.y * SIG_LAMP_Y + p.x * (phase ? SIG_LAMP_X : -SIG_LAMP_X), p.x, p.y, p.z}, false, DRAW_GLOW);
        }
    }
    for (int i = 0; i < sc.nsignals; i++) {
        if (m_abs(sc.signals[i].s - t.s) > 2500) continue;
        Frame f = route_frame(rd, sc.signals[i].s);
        Placement p = {f.p + f.r * 2.9, f.r * -1.0, {0, 1, 0}, f.t * -1.0};      // on the right, facing the train
        draw(v, g->blockSignal, p, false);
        draw(v, g->blockLamp[block_aspect(sc, i, t)], p, false, DRAW_GLOW);
    }
    for (int i = 0; i < traffic_count(*g->traffic); i++) {
        V3 fwd, pos = traffic_car(*g->traffic, sc, i, fwd);
        if (length(pos - eye) > 1600) continue;
        V3 right = cross(fwd, V3{0, 1, 0});
        draw(v, traffic_mesh(*g->traffic, i), Placement{pos, right, {0, 1, 0}, fwd * -1.0}, false);
    }
    struct Item { const Mesh* m; Placement p; double d; };
    Item items[128]; int n = 0;
    for (int i = 0; i < g->world.nsections; i++) {
        const Section& s = g->world.sections[i];
        if (!s.loaded) continue;
        Placement p = {s.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        draw(v, s.mesh, p, false);
        if (n < 120) items[n++] = {&s.mesh, p, length(route_frame(rd, (i + 0.5) * SECTION_LEN).p - eye) + 1e4};
    }
    for (int i = 0; i < TRAIN_TRUCKS; i++) draw(v, g->meshes.truck, train_truck_placement(t, rd, i), false);
    for (int i = 1; i < TRAIN_TRUCKS - 1; i++) draw(v, g->meshes.gangway, train_truck_placement(t, rd, i), false);
    for (int i = 0; i < TRAIN_TRUCKS - 1; i++) {
        Placement p = train_body_placement(t, rd, i);
        if (g->camera == CAM_CAB && !g->camCustom && i == 0) {       // from inside: the cab, not the shell
            draw(v, g->meshes.cab, p, false);
            if (n < 128) items[n++] = {&g->meshes.cab, p, 0};
            continue;
        }
        const Mesh& bm = t.s - TRAIN_LENGTH / 2 < THIRD_RAIL_END ? g->meshes.bodyDown[i] : g->meshes.body[i];    // poles go up where the wire begins
        draw(v, bm, p, false);
        if (n < 128) items[n++] = {&bm, p, length(p.o - eye)};   // glass sorts in front of ground decals
    }
    // blended pass, far to near (ground decals are offset so they always draw before glass)
    for (int i = 1; i < n; i++) {
        Item it = items[i]; int j = i - 1;
        while (j >= 0 && items[j].d < it.d) { items[j + 1] = items[j]; j--; }
        items[j + 1] = it;
    }
    for (int i = 0; i < n; i++) draw(v, *items[i].m, items[i].p, true);
    gfx_end();
}

void sim_frame(double dt, int w, int h) {
    if (dt > 0.1) dt = 0.1;
    sim_step(dt);
    sim_draw(w, h);
}
const float* sim_hud() { return g->hud; }
