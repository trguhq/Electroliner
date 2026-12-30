#include "train.h"
#include "lettering.h"

// The train being driven: figures and their sources in train.h and docs/REFERENCES.md, "Speeds".
static TrainSpec SPEC = {TRAIN_MASS, 10, 0.55, 3, BALANCE_SPEED, BASE_SPEED, ACCEL_MAX, BRAKE_SERVICE, BRAKE_EMERGENCY, TOP_SPEED, 0};
const TrainSpec& train_spec() { return SPEC; }
void train_use(int kind, int cars, bool fieldShunts) {
    if (kind == TRAIN_COACHES)        // standard steel coaches: about 51 t each, loaded
        SPEC = {COACH_MASS * cars, 4 * cars, 1.0, (double)(cars - 1), COACH_BALANCE[cars < 1 ? 0 : cars > 6 ? 5 : cars - 1], COACH_BASE, COACH_ACCEL, COACH_BRAKE, COACH_EMERGENCY, COACH_TOP, 0};
    else if (kind == TRAIN_CTA)       // 4000-series 'L' cars
        SPEC = {CTA_MASS * cars, 4 * cars, 1.0, (double)(cars - 1), CTA_BALANCE, CTA_BASE, CTA_ACCEL, CTA_BRAKE, CTA_EMERGENCY, CTA_TOP, 0};
    else SPEC = {TRAIN_MASS, 10, 0.55, 3, BALANCE_SPEED, BASE_SPEED, ACCEL_MAX, BRAKE_SERVICE, BRAKE_EMERGENCY, TOP_SPEED, fieldShunts ? SHUNT_BALANCE : 0};
}

void train_use_freight(double locos, double mass, int vehicles) {
    SPEC = {mass, 4 * vehicles, 1.0, (double)(vehicles - 1), FREIGHT_BALANCE, FREIGHT_BASE, FREIGHT_ADHESION * locos * 9.81 / (mass * ROT_INERTIA), FREIGHT_BRAKE, FREIGHT_EMERGENCY, FREIGHT_TOP, 0};
}

// Davis-type resistance. ASSUMED coefficients: 1.3 lb/ton + 29 lb/axle journal and
// rolling, 0.03 lb/ton/mph flange, and an air term for the front (streamlined: 0.55 of a
// flat one) and for each body trailing it.
double train_resistance(double v) {
    v = m_abs(v);
    double tons = SPEC.mass / 907.2, mph = v / 0.44704;
    double lb = 1.3 * tons + 29 * SPEC.axles + 0.03 * tons * mph + 0.0024 * 100 * mph * mph * SPEC.front
              + 0.00034 * 100 * mph * mph * SPEC.trail * SPEC.front;
    return lb * 4.448;
}
// Series motors: full effort up to the base speed, then effort falling as a power of the
// speed (ASSUMED shape), the power being whatever makes effort meet resistance at the
// balancing speed: about 2 for these trains.
static double start_effort() { return SPEC.mass * ROT_INERTIA * SPEC.accel; }
double train_start_effort() { return start_effort(); }
double train_inertia_mass() { return SPEC.mass * ROT_INERTIA; }
// the power of the speed the pull falls away by above the base speed (train_tractive)
double train_curve_power() { return m_log(start_effort() / train_resistance(SPEC.balance)) / m_log(SPEC.balance / SPEC.base); }
double train_base_speed() { return SPEC.base; }
double train_tractive(double v, double lever) {
    if (lever <= 0) return 0;
    v = m_abs(v);
    if (v <= SPEC.base) return lever * start_effort();
    double n = m_log(start_effort() / train_resistance(SPEC.balance)) / m_log(SPEC.balance / SPEC.base);
    double e = start_effort() * m_exp(-n * m_log(v / SPEC.base));
    if (SPEC.shunted > 0) {
        // Field shunting weakens the motors' fields on the last notch: nothing changes at low speed,
        // and from about 45 mph the effort falls away more slowly, to meet resistance at the higher
        // balancing speed (ASSUMED where it comes in: by 60 mph it is fully in).
        double n2 = m_log(start_effort() / train_resistance(SPEC.shunted)) / m_log(SPEC.shunted / SPEC.base);
        double e2 = start_effort() * m_exp(-n2 * m_log(v / SPEC.base)), w = m_clamp((v - 45 * 0.44704) / (15 * 0.44704), 0, 1);
        e += (e2 - e) * w;
    }
    return lever * e;
}

Frame train_frame(const Train& t, const RouteData& rd, double behind) {
    double s = t.s - t.dir * behind;
    Frame f;
    if (t.dir < 0 && route_alt_frame(rd, s, f)) { f.t = f.t * -1.0; f.r = f.r * -1.0; return f; }      // southbound round the Loop: its own line
    f = route_frame(rd, s);
    if (t.dir < 0) { f.t = f.t * -1.0; f.r = f.r * -1.0; }
    if (t.dir < 0) f.p = f.p + f.r * -route_player_southbound(rd, s);     // right-hand running: the other track coming back (or a passing track beside it)
    else f.p = f.p + f.r * route_player_northbound(rd, s);                // (northbound, over to a passing track and back when ordered into one)
    return f;
}
void train_step(Train& t, const RouteData& rd, double dt) {
    double g = 0;
    for (int i = 0; i < TRAIN_TRUCKS; i++) g += train_frame(t, rd, TRUCK_POS[i]).t.y;
    g /= TRAIN_TRUCKS;
    t.grade = g;
    double m = SPEC.mass * ROT_INERTIA;
    double drive = (t.ctl ? t.ctlEffort : train_tractive(t.v, t.lever)) - SPEC.mass * 9.81 * g;      // (ctl: the controller's and the brake valve's own, control.h)
    double brake = t.emergency ? SPEC.mass * SPEC.emergency : t.ctl ? t.ctlDecel * SPEC.mass : t.lever < 0 ? -t.lever * SPEC.mass * SPEC.brake : 0;
    double resist = train_resistance(t.v) + brake;
    double a;
    if (t.v == 0 && m_abs(drive) <= resist) a = 0;                 // held at a stand
    else {
        double dir = t.v != 0 ? (t.v > 0 ? 1 : -1) : (drive > 0 ? 1 : -1);
        a = (drive - dir * resist) / m;
        double nv = t.v + a * dt;
        if (t.v != 0 && nv * t.v < 0) nv = 0;                      // resistance stops, never reverses
        if (nv > SPEC.top) nv = SPEC.top; if (nv < -SPEC.top) nv = -SPEC.top;      // the motors' limit: no faster, even downhill
        t.v = nv;
    }
    t.accel = a;
    t.s += t.dir * t.v * dt;
    double lo = t.dir > 0 ? TRAIN_LENGTH + 1 : 1, hi = route_length(rd) - (t.dir > 0 ? 1 : TRAIN_LENGTH + 1);
    if (t.s < lo) { t.s = lo; if (t.v * t.dir < 0) t.v = 0; }
    if (t.s > hi) { t.s = hi; if (t.v * t.dir > 0) t.v = 0; }
    if (t.emergency && t.v == 0) t.emergency = false;
}

Placement train_body_placement(const Train& t, const RouteData& rd, int i) {
    Frame a = train_frame(t, rd, TRUCK_POS[i]), b = train_frame(t, rd, TRUCK_POS[i + 1]);
    Placement p;
    p.o = (a.p + b.p) * 0.5;
    V3 fwd = normalize(a.p - b.p);
    p.x = normalize(cross(fwd, a.u + b.u));
    p.y = cross(p.x, fwd);
    p.z = fwd * -1.0;
    return p;
}
Placement train_truck_placement(const Train& t, const RouteData& rd, int i) {
    Frame f = train_frame(t, rd, TRUCK_POS[i]);
    return {f.p, f.r, f.u, f.t * -1.0};
}

// ---------------------------------------------------------------------------
// The model. Every position along the train and every height is measured from the
// coloured side elevation supplied by the project owner (about 2.5 cm per pixel):
// outline, nose profile, windows, doors, colour bands, lettering, roof equipment,
// skirts and trucks. The plan of the ends, the far side and the front come from the
// CERA plan and from photographs. Distances are metres behind the front; heights
// are above the rail. Colours follow photographs of the restored train, by eye.
const double T = TRAIN_LENGTH, HW = TRAIN_WIDTH / 2;
const double ROOF_Y = 3.70, FAIRING_Y = 3.84;       // the roof, one height from end to end; the top of the narrow board the poles stand on (the 12 ft 7 in overall height)
const double SILL_Y = 1.04, BAND_Y = 1.22, BELT_Y = 1.84;
const double WIN_Y0 = 2.00, WIN_Y1 = 2.60, PIN_Y0 = 2.64, PIN_Y1 = 2.77, EAVE_Y = 3.25;
// Plan of the rounded end, measured on the plan in the CERA bulletin's fold-out drawing (the
// body 344 px wide on the scan = 2.79 m): a circular arc of 1.08 m radius about the centre
// line, which runs tangent into a straight taper at 17.4 degrees to the side; the taper eases
// into the full width 2.14 m behind the foremost point. The front leans back (lean_a) across
// the arc and stands upright along the taper.
const double NOSE_R = 1.08, NOSE_TAN = 0.313381, NOSE_UT = 1.08 * 0.954240, NOSE_DT = 1.08 * (1 - 0.299041);
const double NOSE_EASE = 0.22, NOSE_FULL = NOSE_DT + (HW - NOSE_UT) / NOSE_TAN, NOSE_LEN = NOSE_FULL + NOSE_EASE, LEAN_LEN = 1.3;
static const Col GREEN = {44, 152, 124, 255}, SALMON = {228, 92, 52, 255}, ROOFC = {40, 140, 114, 255},
                 UNDER = {30, 30, 32, 255}, SILVER = {206, 210, 204, 255}, WHITE = {238, 238, 228, 255},
                 DARK = {22, 24, 24, 255}, IRON = {44, 44, 46, 255};

static double smooth01(double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); }
static double interp(const double t[][2], int n, double x) {
    if (x <= t[0][0]) return t[0][1];
    for (int k = 0; k + 1 < n; k++)
        if (x <= t[k + 1][0]) return t[k][1] + (t[k + 1][1] - t[k][1]) * (x - t[k][0]) / (t[k + 1][0] - t[k][0]);
    return t[n - 1][1];
}
static double end_dist(double d) { return d < T - d ? d : T - d; }
// roof height on the centre line
// The roof is one smooth surface at one height the whole length of the train, rounding down
// only into the forehead at each end (photographs; a scale model seen from above). What stands
// higher is a narrow board along the centre line under the trolley poles, built in build_body.
static double roof_top(double d) {
    return ROOF_Y - 0.13 * (1 - smooth01(end_dist(d) / 1.3));
}
// plan of the end: half-width fraction at dn metres behind the foremost point
// half-width in metres at dn behind the foremost point, its inverse, and its slope
static double nose_u(double dn) {
    if (dn <= 0) return 0;
    if (dn < NOSE_DT) return m_sqrt(dn * (2 * NOSE_R - dn));
    if (dn < NOSE_FULL - NOSE_EASE) return NOSE_UT + (dn - NOSE_DT) * NOSE_TAN;
    if (dn < NOSE_LEN) return HW - NOSE_TAN / (4 * NOSE_EASE) * (NOSE_LEN - dn) * (NOSE_LEN - dn);
    return HW;
}
static double nose_dn(double a) {
    if (a <= 0) return 0;
    if (a >= HW) return NOSE_LEN;
    if (a < NOSE_UT) return NOSE_R - m_sqrt(NOSE_R * NOSE_R - a * a);
    if (a < HW - NOSE_EASE * NOSE_TAN) return NOSE_DT + (a - NOSE_UT) / NOSE_TAN;
    return NOSE_LEN - m_sqrt((HW - a) * 4 * NOSE_EASE / NOSE_TAN);
}
static double nose_slope(double dn) {
    if (dn < NOSE_DT) return (NOSE_R - dn) / m_max(nose_u(dn), 1e-9);
    if (dn < NOSE_FULL - NOSE_EASE) return NOSE_TAN;
    if (dn < NOSE_LEN) return NOSE_TAN / (2 * NOSE_EASE) * (NOSE_LEN - dn);
    return 0;
}
static double plan(double dn) { return nose_u(dn) / HW; }
// how much of the front's lean applies dn behind the foremost point
static double lean_w(double dn) { return dn < LEAN_LEN ? smooth01(1 - dn / LEAN_LEN) : 0; }
// profile of the front on the centre line: how far it stands back at each height
static double lean_a(double y) {
    const double t[][2] = {{0.34, 0.03}, {0.90, 0}, {1.02, 0}, {1.06, 0.10}, {1.84, 0.24}, {2.0, 0.30},
                           {2.6, 0.43}, {3.05, 0.50}, {3.40, 0.56}, {3.60, 0.70}};
    return interp(t, 10, y);
}
// cross-section of the sides below the eave: half-width fraction at height y
static double side_x(double y) {
    const double t[][2] = {{0, 0.965}, {SILL_Y, 0.965}, {BELT_Y, 1.0}, {PIN_Y0, 0.99}, {3.0, 0.965}, {EAVE_Y, 0.93}};
    return interp(t, 6, y);
}
// bottom edge of the sides: the pilot, and the step wells below the doors
static double skirt_y(double dn, bool endCar) {
    if (!endCar) return SILL_Y;
    if (dn < 2.0) return 0.34 + (SILL_Y - 0.34) * smooth01((dn - 1.55) / 0.42);
    if (dn > 7.7 && dn < 10.7) return SILL_Y - 0.64 * (dn < 8.84 ? (dn - 7.7) / 1.14 : dn > 9.77 ? (10.7 - dn) / 0.93 : 1);
    return SILL_Y;
}

static void box(MeshBuilder& mb, V3 lo, V3 hi, Col c);
// a cylinder along axis ax (0 = x, 2 = z) from a to b, capped
static void cyl(MeshBuilder& mb, int ax, double a, double b, double c0, double c1, double r, Col side, Col capA, Col capB) {
    const int S = 16;
    auto P = [&](double along, double u, double v) { return ax == 0 ? V3{along, v, u} : V3{u, v, along}; };
    u32 v0 = (u32)mb.v.n;
    for (int k = 0; k <= S; k++) {
        double an = 2 * PI * k / S, cu = m_cos(an), sv = m_sin(an);
        V3 n = ax == 0 ? V3{0, sv, cu} : V3{cu, sv, 0};
        mb.vert(P(a, c0 + r * cu, c1 + r * sv), n, side); mb.vert(P(b, c0 + r * cu, c1 + r * sv), n, side);
    }
    for (int k = 0; k < S; k++) { u32 i = v0 + 2 * (u32)k; mb.tri(i, i + 1, i + 3); mb.tri(i, i + 3, i + 2); }
    for (int e = 0; e < 2; e++) {
        double along = e ? b : a; Col c = e ? capB : capA;
        V3 n = ax == 0 ? V3{(e ? b > a : a > b) ? 1.0 : -1.0, 0, 0} : V3{0, 0, (e ? b > a : a > b) ? 1.0 : -1.0};
        u32 cv = mb.vert(P(along, c0, c1), n, c);
        for (int k = 0; k <= S; k++) { double an = 2 * PI * k / S; mb.vert(P(along, c0 + r * m_cos(an), c1 + r * m_sin(an)), n, c); }
        for (int k = 0; k < S; k++) mb.tri(cv, cv + 1 + (u32)k, cv + 2 + (u32)k);
    }
}
// a square bar between two points
static void stick(MeshBuilder& mb, V3 a, V3 b, double th, Col c) {
    V3 e = normalize(b - a), s = normalize(cross(e, m_abs(e.y) < 0.9 ? V3{0, 1, 0} : V3{1, 0, 0})), u = cross(s, e);
    s = s * (th / 2); u = u * (th / 2);
    mb.quad(a + u - s, b + u - s, b + u + s, a + u + s, c); mb.quad(a - u + s, b - u + s, b - u - s, a - u - s, scale(c, 0.6));
    mb.quad(a + u + s, b + u + s, b - u + s, a - u + s, scale(c, 0.8)); mb.quad(a - u - s, b - u - s, b + u - s, a + u - s, scale(c, 0.8));
}
// a flat strip from (ua,va) to (ub,vb) on a surface given by map(u, v)
template <class F> static void ribbon(MeshBuilder& mb, F map, V3 hint, double ua, double va, double ub, double vb, double ta, double tb, Col c, bool blend = false) {
    double eu = ub - ua, ev = vb - va, l = m_sqrt(eu * eu + ev * ev);
    if (l < 1e-9) return;
    double nu = -ev / l, nv = eu / l;
    V3 p0 = map(ua - nu * ta / 2, va - nv * ta / 2), p1 = map(ub - nu * tb / 2, vb - nv * tb / 2),
       p2 = map(ub + nu * tb / 2, vb + nv * tb / 2), p3 = map(ua + nu * ta / 2, va + nv * ta / 2);
    V3 n = normalize(cross(p1 - p0, p3 - p0));
    if (dot(n, hint) < 0) n = n * -1.0;
    u32 v = mb.vert(p0, n, c); mb.vert(p1, n, c); mb.vert(p2, n, c); mb.vert(p3, n, c);
    mb.tri(v, v + 1, v + 2, blend); mb.tri(v, v + 2, v + 3, blend);
}
template <class F> static void rect(MeshBuilder& mb, F map, V3 hint, double u0, double u1, double v0, double v1, Col c, bool blend = false) {
    ribbon(mb, map, hint, u0, (v0 + v1) / 2, u1, (v0 + v1) / 2, v1 - v0, v1 - v0, c, blend);
}
template <class F> static void outline(MeshBuilder& mb, F map, V3 hint, double u0, double u1, double v0, double v1, double th, Col c) {
    ribbon(mb, map, hint, u0, v0, u0, v1, th, th, c); ribbon(mb, map, hint, u1, v0, u1, v1, th, th, c);
    ribbon(mb, map, hint, u0, v0, u1, v0, th, th, c); ribbon(mb, map, hint, u0, v1, u1, v1, th, th, c);
}

// Lettering is drawn as strokes: there are no textures. Each glyph is a set of
// polylines on a half-unit grid, 'a' = 0 .. 'm' = 6; block capitals are 4 x 6.
static const char* glyph(char c, bool script, double& w) {
    if (script) switch (c) {
        case 'E': w = 4; return "ikgmcmakcifhcgaeaccagaic";
        case 'l': w = 2; return "acdmcmcbea";
        case 'e': w = 2.5; return "adeeegcgaeaccafb";
        case 'c': w = 2.5; return "efcgaeaccafb";
        case 't': w = 2.5; return "cmcbea ahfh";
        case 'r': w = 2; return "aaag aecgeg";
        case 'o': w = 2; return "caacaecgeeecca";
        case 'i': w = 1.5; return "bgbbda";
        case 'n': w = 2; return "aaag aecgefea";
    }
    w = 4;
    switch (c) {
        case 'N': return "aaamiaim";
        case 'O': case '0': return "cagaicikgmcmakacca";
        case 'R': return "aaamgmikiiggag egia";
        case 'T': return "amim emea";
        case 'H': return "aaam iaim agig";
        case 'S': return "ikgmcmakaicgggieicgacaac";
        case 'E': return "imamaaia aggg";
        case 'L': return "amaaia";
        case 'I': w = 0; return "aaam";
        case '8': return "cgaiakcmgmikiiggcgaeaccagaiciegg";
        case '1': w = 2; return "ckemea";
        case '2': return "akcmgmikiiaaia";
    }
    w = 2; return "";
}
// fit a word between u0 and u1 (u1 < u0 writes it the other way round)
template <class F> static void strokes(MeshBuilder& mb, F map, V3 hint, const char* word, bool script, double u0, double u1, double v0, double v1, double th, Col c) {
    double gap = script ? 0.7 : 1.3, W = -gap, w;
    for (const char* p = word; *p; p++) { glyph(*p, script, w); W += w + gap; }
    double su = (u1 - u0) / W, sv = (v1 - v0) / 6, sl = (su > 0 ? 1 : -1) * (script ? 0.30 : 0.22) * sv, pen = 0;
    for (const char* p = word; *p; p++) {
        const char* g = glyph(*p, script, w);
        bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gx = (g[0] - 'a') / 2.0, gy = (g[1] - 'a') / 2.0;
            double u = u0 + su * (pen + gx) + sl * gy, v = v0 + sv * gy;
            if (have) {                                         // run each stroke a little past its ends so corners join
                double eu = u - pu, ev = v - pv, l = m_sqrt(eu * eu + ev * ev);
                if (l > 1e-9) { eu *= th * 0.45 / l; ev *= th * 0.45 / l; ribbon(mb, map, hint, pu - eu, pv - ev, u + eu, v + ev, th, th, c); }
            }
            pu = u; pv = v; have = true;
        }
        pen += w + gap;
    }
}
// the lightning flash: zigzags next to the lettering, then a tail tapering away
template <class F> static void flash(MeshBuilder& mb, F map, V3 hint, double uText, double uTail, double v, int nz, Col c) {
    double s = uTail > uText ? 1 : -1, len = m_abs(uTail - uText), pitch = m_min(0.66, len * 0.8 / (nz + 1)), u = uText, th = 0.05;
    for (int k = 0; k < nz; k++) {
        double a = u + s * pitch * 0.80, b = u + s * pitch * 0.64;
        ribbon(mb, map, hint, u, v - 0.02, a, v + 0.085, k ? th : 0.012, th, c);
        ribbon(mb, map, hint, a, v + 0.085, b, v - 0.035, th, th, c);
        u = b;
    }
    ribbon(mb, map, hint, u, v - 0.035, uTail, v - 0.05, th, 0.006, c);
}

// a point on a rounded end: u metres to the right of the centre line as seen from in
// front, at height y, pushed outward by `out` (negative = inside the shell)
static V3 nose_pt(double sgn, double d0, double mid, double u, double y, double out) {
    double t = m_clamp(-sgn * u / HW, -0.999, 0.999), a = m_abs(t) * HW, dn = nose_dn(a), m = nose_slope(dn);
    double nx, nf;                                                  // the outward normal in plan: across, and forward
    if (dn < NOSE_DT) { nx = a / NOSE_R; nf = (NOSE_R - dn) / NOSE_R; } else { double l = m_sqrt(1 + m * m); nx = 1 / l; nf = m / l; }
    if (t < 0) nx = -nx;
    return V3{t * HW * side_x(y) + out * nx, y, d0 + sgn * (dn + lean_a(y) * lean_w(dn) - out * nf) - mid};
}

static Mesh build_body(int i, bool polesUp) {
    MeshBuilder mb;
    const bool endCar = i == 0 || i == TRAIN_TRUCKS - 2;
    const double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5;
    const double dF = i == 0 ? 0 : TRUCK_POS[i] + 0.25, dB = i == TRAIN_TRUCKS - 2 ? T : TRUCK_POS[i + 1] - 0.25;
    auto M = [&](double d) { return i == 3 ? T - d : d; };           // the rear end section mirrors the front one

    // stations along the body, close together where the shape or the colour changes
    double ds[120]; int NR = 0;
    if (endCar) {
        const double e[] = {1e-7, 0.003, 0.01, 0.03, 0.07, 0.13, 0.21, 0.31, 0.43, 0.57, 0.757, 0.91, 1.10, 1.20, 1.30, 1.40, 1.50,
                            1.55, 1.70, 1.80, 1.92, 2.03, 2.14, 2.3, 3.0, 4.5, 6.0, 7.0, 7.7, 8.84, 9.77, 10.7, 12.0, TRUCK_POS[1] - 0.25};
        for (double x : e) ds[NR++] = x;
        if (i != 0) for (int k = 0; k < NR / 2; k++) { double t = ds[k]; ds[k] = ds[NR - 1 - k]; ds[NR - 1 - k] = t; }
        if (i != 0) for (int k = 0; k < NR; k++) ds[k] = T - ds[k];
    } else
        for (int k = 0; k <= 16; k++) ds[NR++] = dF + (dB - dF) * k / 16;
    // The side windows are real openings in the shell, so that the interior shows through
    // them: each window's edges become stations, and the shell is left out between them at
    // window height. (The windscreen and the cab's own windows stay painted.)
    double cutA[16], cutB[16]; int ncut = 0;
    if (endCar) {
        for (int k = 0; k < 7; k++) { cutA[ncut] = 2.34 + k * 0.895; cutB[ncut++] = 3.07 + k * 0.895; }
        const double more[4][2] = {{9.04, 9.56}, {10.25, 11.01}, {11.18, 11.88}, {12.07, 12.77}};
        for (const double* q : more) { cutA[ncut] = q[0]; cutB[ncut++] = q[1]; }
        for (int k = 0; k < ncut; k++) { double a = M(cutA[k]), b = M(cutB[k]); cutA[k] = m_min(a, b); cutB[k] = m_max(a, b); }
    } else if (i == 1) for (int k = 0; k < 10; k++) { cutA[ncut] = 14.27 + k * 0.893; cutB[ncut++] = 14.99 + k * 0.893; }
    else { const double q[3][2] = {{24.45, 25.46}, {26.65, 27.65}, {28.83, 29.84}}; for (const double* w : q) { cutA[ncut] = w[0]; cutB[ncut++] = w[1]; } }
    for (int k = 0; k < ncut; k++)
        for (int side2 = 0; side2 < 2; side2++) {
            double e = side2 ? cutB[k] : cutA[k];
            bool have = false;
            for (int r = 0; r < NR; r++) if (m_abs(ds[r] - e) < 0.02) { ds[r] = e; have = true; }
            if (!have) ds[NR++] = e;
        }
    for (int a = 1; a < NR; a++) for (int b = a; b > 0 && ds[b] < ds[b - 1]; b--) { double t = ds[b]; ds[b] = ds[b - 1]; ds[b - 1] = t; }
    // ... and round each rounded end the whole band at window height is open, from one cab
    // side window round the windscreen to the other; its posts are put back below
    const double NOSE_OPEN = 1.86;
    auto inWindow = [&](double d) {
        if (endCar && end_dist(d) < NOSE_OPEN) return true;
        for (int k = 0; k < ncut; k++) if (d > cutA[k] && d < cutB[k]) return true;
        return false;
    };
    if (endCar) { double e = i == 0 ? NOSE_OPEN : T - NOSE_OPEN; bool have = false; for (int r = 0; r < NR; r++) if (m_abs(ds[r] - e) < 0.02) { ds[r] = e; have = true; } if (!have) ds[NR++] = e; }
    for (int a = 1; a < NR; a++) for (int b = a; b > 0 && ds[b] < ds[b - 1]; b--) { double t = ds[b]; ds[b] = ds[b - 1]; ds[b - 1] = t; }

    // the half cross-section as bands, each one colour, bottom centre to roof centre
    struct Band { double x0, y0, x1, y1; int kind, n; };    // x < 0: take it from side_x(y); y < 0: the skirt line
    Band bands[64]; int NB = 0;
    bands[NB++] = {0, -1, -1, -1, 0, 0};
    bands[NB++] = {-1, -1, -1, SILL_Y, 1, 0};
    bands[NB++] = {-1, SILL_Y, -1, BAND_Y, 1, 0};
    for (int k = 0; k < 20; k++) bands[NB++] = {-1, BAND_Y + k * 0.031, -1, BAND_Y + (k + 1) * 0.031, 2, k};
    bands[NB++] = {-1, BELT_Y, -1, WIN_Y0, 3, 0};
    bands[NB++] = {-1, WIN_Y0, -1, WIN_Y1, 7, 0};                      // the band the windows are cut from
    bands[NB++] = {-1, WIN_Y1, -1, PIN_Y0, 3, 0};
    for (int k = 0; k < 5; k++) bands[NB++] = {-1, PIN_Y0 + k * 0.026, -1, PIN_Y0 + (k + 1) * 0.026, 4, k};
    for (int k = 0; k < 12; k++) bands[NB++] = {-1, PIN_Y1 + k * 0.04, -1, PIN_Y1 + (k + 1) * 0.04, 5, k};
    const double rf[][2] = {{0.93, EAVE_Y}, {0.80, 3.47}, {0.55, 3.62}, {0.28, 3.685}, {0, ROOF_Y}};
    for (int k = 0; k < 4; k++) bands[NB++] = {rf[k][0], rf[k][1], rf[k + 1][0], rf[k + 1][1], 6, k};
    auto colour = [](const Band& b, double dn, bool end) -> Col {
        const double peak[] = {0.30, 0.55, 0.95, 1.35};
        switch (b.kind) {
            case 0: return UNDER;
            case 1: return SALMON;
            case 2: return b.n & 1 ? SALMON : GREEN;                    // the fine stripes below the windows
            case 4: return b.n & 1 ? GREEN : SALMON;                    // three lines above the windows
            case 5: return end && dn < 2.0 - b.n * 0.12 && (b.n & 1) ? SALMON : GREEN;  // stripes round the end above the windscreen
            case 6: return end && dn < peak[b.n] ? SALMON : ROOFC;      // the peak behind the headlight
            default: return GREEN;
        }
    };
    const int RING = 4 * NB;
    for (int r = 0; r < NR; r++) {
        double d = ds[r], dn = end_dist(d), sc = endCar ? plan(dn) : 1;
        double top = roof_top(d), yb = skirt_y(dn, endCar), w = endCar ? lean_w(dn) : 0;
        for (int k = 0; k < RING; k++) {
            bool left = k >= 2 * NB;
            int j = left ? RING - 1 - k : k;                             // up the right side, down the left
            const Band& b = bands[j / 2];
            double y = j & 1 ? b.y1 : b.y0, px = j & 1 ? b.x1 : b.x0;
            if (y < 0) y = yb;
            if (px < 0) px = side_x(y);
            if (y > EAVE_Y) y = EAVE_Y + (y - EAVE_Y) * (top - EAVE_Y) / (ROOF_Y - EAVE_Y);
            double l = lean_a(y) * w, dd = d < T / 2 ? d + l : d - l;
            mb.vert(V3{px * HW * sc * (left ? -1 : 1), y, dd - mid}, V3{0, 1, 0}, colour(b, dn, endCar));
        }
    }
    for (int r = 0; r + 1 < NR; r++)
        for (int k = 0; k < RING; k++) {
            u32 a = (u32)(r * RING + k), b = (u32)(r * RING + (k + 1) % RING), c = a + RING, d = b + RING;
            int j = k >= 2 * NB ? RING - 1 - k : k, j1 = (k + 1) % RING >= 2 * NB ? RING - 1 - (k + 1) % RING : (k + 1) % RING;
            if (j / 2 == j1 / 2 && bands[j / 2].kind == 7 && inWindow((ds[r] + ds[r + 1]) / 2)) continue;       // a window
            mb.tri(a, d, c); mb.tri(a, b, d);
        }
    mb.smooth(0, 0);
    // flat closures: the articulated ends, and the sliver left at the tip of each rounded end
    for (int end = 0; end < 2; end++) {
        bool nose = (end == 0 && i == 0) || (end == 1 && i == TRAIN_TRUCKS - 2);
        int r0 = end ? (NR - 1) * RING : 0, v0 = mb.v.n;
        V3 n = {0, 0, end ? 1.0 : -1.0};
        for (int k = 0; k < RING; k++) {
            Vertex v = mb.v[r0 + k];
            mb.vert(V3{v.p[0], v.p[1], v.p[2]}, n, nose ? Col{v.c[0], v.c[1], v.c[2], 255} : DARK);
        }
        for (int k = 0; k + 1 < 2 * NB; k++) {
            u32 a = (u32)(v0 + k), b = (u32)(v0 + k + 1), c = (u32)(v0 + RING - 2 - k), d = (u32)(v0 + RING - 1 - k);
            mb.tri(a, b, c); mb.tri(a, c, d);
        }
    }

    // ---- the sides ----
    Col glass = rgb(0.30, 0.42, 0.46, 0.42), frosted = rgb(0.70, 0.74, 0.76, 0.90);
    for (int side = -1; side <= 1; side += 2) {
        V3 hint = {(double)side, 0.15, 0};
        double out = 0;
        // on the shell: near a rounded end the shell stands back by the front's lean at each
        // height, so the width there is that of the ring which the lean carried back to d
        auto S = [&](double d, double h) {
            double sc = 1;
            if (endCar) { double dn = end_dist(d), dd = dn; for (int it = 0; it < 8; it++) dd = m_max(dn - lean_a(h) * lean_w(dd), 0.0); sc = plan(dd); }
            return V3{side * (HW * side_x(h) * sc + out), h, d - mid};
        };
        auto window = [&](double a, double b, double h0, double h1, Col pane) {
            if (a > b) { double t = a; a = b; b = t; }
            if (inWindow((a + b) / 2) && h0 == WIN_Y0) {                // an opening: a silver frame round it, and the glass
                out = 0.010; outline(mb, S, hint, a, b, h0, h1, 0.04, SILVER);
                out = 0.004; rect(mb, S, hint, a, b, h0, h1, pane, true);
                return;
            }
            out = 0.010; rect(mb, S, hint, a - 0.04, b + 0.04, h0 - 0.04, h1 + 0.04, SILVER);
            // painted: what shows through the glass, ceiling and far wall above, seat backs below
            double hm = h0 + (h1 - h0) * 0.42;
            out = 0.016; rect(mb, S, hint, a, b, hm, h1, rgb(0.66, 0.64, 0.55, 0)); rect(mb, S, hint, a, b, h0, hm, rgb(0.33, 0.27, 0.22, 0));      // alpha 0: lit after dark
            out = 0.024; rect(mb, S, hint, a, b, h0, h1, pane, true);
        };
        // reading direction: front to back on the left side, back to front on the right
        auto word = [&](const char* w, bool script, double a, double b, double h0, double h1, double th) {
            out = 0.012;
            if (a > b) { double t = a; a = b; b = t; }
            if (side < 0) strokes(mb, S, hint, w, script, a, b, h0, h1, th, WHITE); else strokes(mb, S, hint, w, script, b, a, h0, h1, th, WHITE);
        };
        // the railroad's name along a side: where its three words stand on the left side; on the right the first stands where the last does there (until 0.3.13 it read LINE SHORE NORTH)
        auto name = [&](const double (&at)[3][2]) {
            const char* const w[3] = {"NORTH", "SHORE", "LINE"}; const double both = at[0][0] + at[2][1];
            for (int k = 0; k < 3; k++) word(w[k], false, side < 0 ? at[k][0] : both - at[k][1], side < 0 ? at[k][1] : both - at[k][0], 2.89, 3.13, 0.038);
        };
        if (endCar) {
            bool cabDoor = (i == 0) == (side > 0);                       // the motorman's door is on one side only
            if (cabDoor) {
                // The motorman's door, in the taper of the nose: its drop window is a real opening (one
                // sees through the cab from side to side), with the door's panel either side of it. The
                // sash stands a little taller than the band of windows: those parts are painted on the shell.
                out = 0.0; rect(mb, S, hint, M(1.22), M(1.32), WIN_Y0, WIN_Y1, GREEN); rect(mb, S, hint, M(1.74), M(1.86), WIN_Y0, WIN_Y1, GREEN);
                const Col sash = rgb(0.10, 0.13, 0.14);
                out = 0.006; rect(mb, S, hint, M(1.32), M(1.74), 1.95, WIN_Y0, sash); rect(mb, S, hint, M(1.32), M(1.74), WIN_Y1, 2.72, sash);
                out = 0.010; outline(mb, S, hint, m_min(M(1.32), M(1.74)), m_max(M(1.32), M(1.74)), 1.95, 2.72, 0.04, SILVER);
                out = 0.004; rect(mb, S, hint, M(1.32), M(1.74), WIN_Y0, WIN_Y1, glass, true);
                out = 0.008; outline(mb, S, hint, M(1.22), M(1.86), SILL_Y + 0.02, 2.95, 0.022, DARK);
            } else window(M(1.19), M(1.86), WIN_Y0, WIN_Y1, glass);            // the big window beside the front seat, in the taper
            for (int k = 0; k < 7; k++) window(M(2.34 + k * 0.895), M(3.07 + k * 0.895), WIN_Y0, WIN_Y1, glass);
            window(M(9.04), M(9.56), WIN_Y0, WIN_Y1, glass);
            window(M(10.25), M(11.01), WIN_Y0, WIN_Y1, frosted);
            window(M(11.18), M(11.88), WIN_Y0, WIN_Y1, glass);
            window(M(12.07), M(12.77), WIN_Y0, WIN_Y1, glass);
            // passenger door, its louvres, and the steps in the well below
            out = 0.008; outline(mb, S, hint, M(8.84), M(9.77), SILL_Y, 3.02, 0.04, DARK);
            for (int k = 0; k < 2; k++) for (int c = 0; c < 2; c++)
                rect(mb, S, hint, M(9.06 + c * 0.27), M(9.27 + c * 0.27), 2.84 + k * 0.05, 2.87 + k * 0.05, DARK);
            for (int k = 0; k < 3; k++) rect(mb, S, hint, M(8.86), M(9.75), 0.44 + k * 0.21, 0.52 + k * 0.21, DARK);
            // lettering
            word("Electroliner", true, M(2.34), M(5.06), 2.86, 3.13, 0.036);
            out = 0.012; flash(mb, S, hint, M(5.25), M(8.6), 3.0, 4, WHITE);
            word(i == 0 ? "802" : "801", false, M(9.87), M(10.30), 2.93, 3.10, 0.022);
        } else if (i == 1) {
            for (int k = 0; k < 10; k++) window(14.27 + k * 0.893, 14.99 + k * 0.893, WIN_Y0, WIN_Y1, glass);
            name({{16.75, 17.85}, {18.30, 19.34}, {19.82, 20.53}});
            out = 0.012; flash(mb, S, hint, 16.40, 14.16, 3.0, 2, WHITE); flash(mb, S, hint, 20.85, 23.10, 3.0, 2, WHITE);
        } else {
            window(24.45, 25.46, WIN_Y0, WIN_Y1, glass); window(26.65, 27.65, WIN_Y0, WIN_Y1, glass); window(28.83, 29.84, WIN_Y0, WIN_Y1, glass);
            name({{26.94, 28.04}, {28.48, 29.53}, {30.00, 30.74}});
            out = 0.012; flash(mb, S, hint, 26.60, 24.30, 3.0, 2, WHITE); flash(mb, S, hint, 31.00, 33.30, 3.0, 2, WHITE);
        }
    }

    // ---- the rounded ends ----
    if (endCar) {
        double sgn = i == 0 ? 1 : -1, d0 = i == 0 ? 0 : T, out = 0;
        V3 hint = {0, 0.1, -sgn};
        // a point on the end: u metres to the viewer's right of the centre line, at height y
        auto F = [&](double u, double y) { return nose_pt(sgn, d0, mid, u, y, out); };
        auto strip = [&](double u0, double u1, double y0, double y1, Col c, bool blend) {       // follows the curve
            for (int k = 0; k < 8; k++)
                for (int j = 0; j < 3; j++)
                    rect(mb, F, hint, u0 + (u1 - u0) * k / 8, u0 + (u1 - u0) * (k + 1) / 8, y0 + (y1 - y0) * j / 3, y0 + (y1 - y0) * (j + 1) / 3, c, blend);
        };
        // The windscreen: three flat panes (flat glass, which a wiper can sweep), each standing as a
        // chord of the rounded front where a curved pane would fit: the centre one square to the
        // track, the outer two turned back about 37 degrees (the plan draws them as facets). The
        // shell's curved edge above and below runs on past each pane as a brow and a sill.
        const double UPANE = 0.98, brk[6] = {-UPANE, -0.42, -0.34, 0.34, 0.42, UPANE};
        // the corner posts: from the outer panes round to the motorman's door on its side (u < 0), to the big side window on the other
        out = 0.0; strip(-nose_u(1.22), -UPANE, WIN_Y0, WIN_Y1, GREEN, false); strip(UPANE, nose_u(1.19), WIN_Y0, WIN_Y1, GREEN, false);
        for (int k = 0; k < 5; k++) {
            double ua = brk[k], ub = brk[k + 1];
            out = 0.0;
            if (k & 1) { rect(mb, F, hint, ua, ub, WIN_Y0, WIN_Y1, GREEN); continue; }       // a post between two panes
            V3 A0 = F(ua, WIN_Y0), B0 = F(ub, WIN_Y0), A1 = F(ua, WIN_Y1), B1 = F(ub, WIN_Y1);
            // the pane's plane: through the opening's bottom edge and the middle of its top edge, set 2 cm into the frame
            V3 n = normalize(cross(B0 - A0, (A1 + B1) * 0.5 - A0));
            if (dot(n, hint) < 0) n = n * -1.0;
            auto flat = [&](V3 q) { return q - n * (dot(q - A0, n) + 0.02); };
            V3 a0 = flat(A0), b0 = flat(B0), a1 = flat(A1), b1 = flat(B1), cen = (a0 + b0 + a1 + b1) * 0.25;
            // what joins the flat pane to the curved opening: brow, sill and the two sides
            const Col rev = scale(GREEN, 0.70);
            for (int e = 0; e < 2; e++) {
                double y = e ? WIN_Y1 : WIN_Y0; V3 pa = e ? a1 : a0, pb = e ? b1 : b0, nn = {0, e ? -1.0 : 1.0, 0};
                const int N = 8;
                for (int q = 0; q < N; q++) {
                    double t0 = (double)q / N, t1 = (double)(q + 1) / N;
                    u32 v = mb.vert(F(ua + (ub - ua) * t0, y), nn, rev); mb.vert(F(ua + (ub - ua) * t1, y), nn, rev);
                    mb.vert(pa + (pb - pa) * t1, nn, rev); mb.vert(pa + (pb - pa) * t0, nn, rev);
                    mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
                }
            }
            for (int e = 0; e < 2; e++) {
                V3 P0 = e ? B0 : A0, P1 = e ? B1 : A1, p0 = e ? b0 : a0, p1 = e ? b1 : a1, nn = normalize(cen - (p0 + p1) * 0.5);
                u32 v = mb.vert(P0, nn, rev); mb.vert(P1, nn, rev); mb.vert(p1, nn, rev); mb.vert(p0, nn, rev);
                mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
            }
            // a silver frame round the pane, and the glass
            V3 c4[4] = {a0, b0, b1, a1};
            for (int e = 0; e < 4; e++) {
                V3 P = c4[e] + n * 0.006, Q = c4[(e + 1) % 4] + n * 0.006, along = normalize(Q - P), in = normalize(cross(n, along));
                if (dot(in, cen - P) < 0) in = in * -1.0;
                u32 v = mb.vert(P, n, SILVER); mb.vert(Q, n, SILVER); mb.vert(Q + in * 0.04 - along * 0.04, n, SILVER); mb.vert(P + in * 0.04 + along * 0.04, n, SILVER);
                mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
            }
            u32 v = mb.vert(a0, n, glass); mb.vert(b0, n, glass); mb.vert(b1, n, glass); mb.vert(a1, n, glass);
            mb.tri(v, v + 1, v + 2, true); mb.tri(v, v + 2, v + 3, true);
        }
        // the ribbed ledge above the pilot
        out = 0.030; strip(-0.95, 0.95, SILL_Y - 0.03, SILL_Y + 0.02, scale(SALMON, 0.78), false);
        out = 0.030; strip(-0.95, 0.95, SILL_Y + 0.07, SILL_Y + 0.11, scale(SALMON, 0.78), false);
        // the access door in the pilot
        out = 0.012; outline(mb, F, hint, -0.28, 0.28, 0.52, 0.86, 0.02, scale(SALMON, 0.6));
        // the herald: white edge, salmon field, pointed ends, white lettering
        for (int layer = 0; layer < 2; layer++) {
            double g = layer ? 0 : 0.022, hw2 = 0.47 + g;
            Col c = layer ? SALMON : WHITE;
            out = layer ? 0.024 : 0.016;
            strip(-hw2, hw2, 1.50 - g, 1.74 + g, c, false);
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 a = F(sd * hw2, 1.50 - g), b = F(sd * hw2, 1.74 + g), tip = F(sd * (hw2 + 0.10 + g), 1.62);
                u32 v = mb.vert(a, hint, c); mb.vert(b, hint, c); mb.vert(tip, hint, c);
                mb.tri(v, v + 1, v + 2);
            }
        }
        out = 0.032;
        strokes(mb, F, hint, "NORTH", false, -0.44, -0.04, 1.635, 1.715, 0.014, WHITE);
        strokes(mb, F, hint, "SHORE", false, 0.05, 0.45, 1.635, 1.715, 0.014, WHITE);
        strokes(mb, F, hint, "LINE", false, -0.13, 0.13, 1.530, 1.595, 0.012, WHITE);
        // headlight in its housing, with a round grille either side
        double zf = d0 + sgn * 0.42 - mid, zb = d0 + sgn * 1.20 - mid;
        cyl(mb, 2, zb, zf, 0, 3.43, 0.19, SALMON, SALMON, rgb(0.75, 0.74, 0.70));
        // The first body always leads and the last always trails (the train is the same both
        // ways round): the headlight burns at the leading end, and the two small lamps beside
        // it are red tail markers, lit at the trailing end, day and night.
        bool leading = i == 0;
        Col lens = leading ? lamp_always(rgb(1.0, 0.95, 0.70)) : rgb(0.80, 0.78, 0.66), marker = leading ? rgb(0.42, 0.10, 0.07) : lamp_always(rgb(1.0, 0.10, 0.06));      // burning day and night
        cyl(mb, 2, zf, zf - sgn * 0.012, 0, 3.43, 0.15, rgb(0.9, 0.86, 0.6), lens, lens);
        for (int sd = -1; sd <= 1; sd += 2) {
            cyl(mb, 2, zb, zf + sgn * 0.14, sd * 0.31, 3.40, 0.105, SALMON, SALMON, SALMON);
            cyl(mb, 2, zf + sgn * 0.14, zf + sgn * 0.128, sd * 0.31, 3.40, 0.085, marker, marker, marker);
        }
    }

    // ---- roof equipment ----
    // The raised board under the poles: a little wider than a pole base, from about the passenger
    // door of each end section back to the joint, and the length of the two middle sections. Its
    // sides and ends slope. (Width and where it begins: from the model photographed from above.)
    {
        double b0 = i == 0 ? 8.45 : dF, b1 = i == TRAIN_TRUCKS - 2 ? T - 8.45 : dB;
        const double wb = 0.36, wt = 0.29, yb = ROOF_Y - 0.03, yt = FAIRING_Y, run = 0.22;
        double e0 = i == 0 ? b0 + run : b0, e1 = i == TRAIN_TRUCKS - 2 ? b1 - run : b1;      // the sloped end is the one toward the cab
        V3 p[8] = {{-wb, yb, b0 - mid}, {wb, yb, b0 - mid}, {wb, yb, b1 - mid}, {-wb, yb, b1 - mid},
                   {-wt, yt, e0 - mid}, {wt, yt, e0 - mid}, {wt, yt, e1 - mid}, {-wt, yt, e1 - mid}};
        Col top = scale(ROOFC, 0.96), sidec = scale(ROOFC, 0.82);
        mb.quad(p[4], p[7], p[6], p[5], top);
        mb.quad(p[0], p[3], p[7], p[4], sidec); mb.quad(p[1], p[5], p[6], p[2], sidec);
        mb.quad(p[0], p[4], p[5], p[1], sidec); mb.quad(p[3], p[2], p[6], p[7], sidec);
    }
    const double vent[4][2] = {{8.72, 8.98}, {18.85, 19.30}, {29.10, 29.45}, {T - 8.98, T - 8.72}};
    box(mb, V3{-0.24, FAIRING_Y - 0.02, vent[i][0] - mid}, V3{0.24, FAIRING_Y + 0.22, vent[i][1] - mid}, IRON);
    // trolley poles: the trailing pole of each motor pair is up, the others hooked down
    const double up = polesUp ? TRAIN_POLE_TIP : 0;
    const double pole[4][3] = {{9.30, 12.90, up}, {17.60, 13.95, 0}, {29.80, 33.30, up}, {37.80, 34.35, 0}};
    {
        double b = pole[i][0], t = pole[i][1], h = pole[i][2] > 0 ? pole[i][2] : FAIRING_Y + 0.14, dir = t > b ? 1 : -1;
        box(mb, V3{-0.22, FAIRING_Y - 0.02, b - 0.30 - mid}, V3{0.22, FAIRING_Y + 0.10, b + 0.30 - mid}, IRON);
        stick(mb, V3{0, FAIRING_Y + 0.14, b - dir * 0.25 - mid}, V3{0, FAIRING_Y + 0.22, b + dir * 0.35 - mid}, 0.09, IRON);
        if (pole[i][2] > 0) (void)h;                                    // a raised pole is drawn by the simulation, on the wire (train_pole)
        else { stick(mb, V3{0, FAIRING_Y + 0.20, b - mid}, V3{0, h, t - mid}, 0.05, IRON); stick(mb, V3{0, FAIRING_Y, t - mid}, V3{0, FAIRING_Y + 0.26, t - mid}, 0.04, IRON); }     // the hook
    }

    // ---- equipment slung under the floor ----
    const double eq[][5] = {{0, 5.85, 7.45, 0.42, 1.0}, {0, 10.9, 11.9, 0.58, 1.0}, {1, 15.8, 17.7, 0.45, 1.0}, {1, 17.9, 19.6, 0.62, 1.0},
                            {1, 20.9, 21.8, 0.50, 1.0}, {2, 26.0, 27.9, 0.45, 1.0}, {2, 28.1, 29.8, 0.62, 1.0}, {2, 31.1, 32.0, 0.50, 1.0},
                            {3, T - 7.45, T - 5.85, 0.42, 1.0}, {3, T - 11.9, T - 10.9, 0.58, 1.0}};
    for (const double* e : eq)
        if ((int)e[0] == i) box(mb, V3{-1.12, e[3], e[1] - mid}, V3{1.12, e[4], e[2] - mid}, UNDER);
    if (i == 1) cyl(mb, 2, 19.9 - mid, 20.6 - mid, 0.75, 0.72, 0.22, IRON, IRON, IRON), cyl(mb, 2, 19.9 - mid, 20.6 - mid, -0.75, 0.72, 0.22, IRON, IRON, IRON);
    if (i == 2) cyl(mb, 2, 30.1 - mid, 30.8 - mid, 0.75, 0.72, 0.22, IRON, IRON, IRON), cyl(mb, 2, 30.1 - mid, 30.8 - mid, -0.75, 0.72, 0.22, IRON, IRON, IRON);
    return mb.finish();
}

static void box(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
    mb.quad(p[2], p[6], p[7], p[3], c);                 // top
    mb.quad(p[0], p[1], p[5], p[4], scale(c, 0.6));     // bottom
    mb.quad(p[1], p[3], p[7], p[5], scale(c, 0.85));    // +x
    mb.quad(p[0], p[4], p[6], p[2], scale(c, 0.85));    // -x
    mb.quad(p[4], p[5], p[7], p[6], scale(c, 0.75));    // +z
    mb.quad(p[0], p[2], p[3], p[1], scale(c, 0.75));    // -z
}

const double IN_FLOOR = 1.25, IN_HW = 1.27, IN_COVE = 3.02, IN_CEIL = 3.34, NOSE_ROOM_END = 2.32;      // the car's inside: floor, half-width, where the ceiling's cove begins, the ceiling; and how far back the leading end's own walls run
// What the motorman sees of his own train, after photographs of the cabs of 801 and 802 at the Illinois Railway Museum
// supplied by the project owner (docs/DATA.md, "The Electroliner's cab rebuilt from the owner's photographs"). The cab is
// one closed room: flat walls standing a lining's depth inside the three flat panes and the taper of the nose, a floor and
// a ceiling, the partitions that divide it from the passengers, and every window an opening with its reveal out to the
// glass. The same walls, mirrored, make the passengers' side of the nose (build_interior, as drawn from inside). Everything
// is shaded by its vertex colours (the cab is lit from all round: cab_daylight), so corners, contact shadows and the dark
// of the header are painted in. Sizes are worked out from the photographs against the windscreen of the model and the
// instruments' own proportions; what is ESTIMATED or ASSUMED is said where it is built.
const double CAB_FLOOR = 1.25, CAB_CEIL = 3.31;
// the rows of every wall's mesh (the same heights all round, so that the walls meet corner to corner): the windscreen's
// inner opening is rows 5 to 7, the partitions' glass rows 6 to 10
static const double CAB_YS[] = {CAB_FLOOR, 1.31, 1.42, 1.70, 1.97, 2.03, 2.30, 2.57, 2.63, 2.78, 2.95, 3.12, 3.24, CAB_CEIL};
const int CAB_NY = 14, CAB_ROW_W0 = 5, CAB_ROW_W1 = 7, CAB_ROW_G0 = 6, CAB_ROW_G1 = 10;
const double CAB_REVEAL = 0.065, CAB_LINING = 0.07, CAB_PART = 0.04;      // ESTIMATED: the lining inside the glass of the windscreen and inside the skin of the taper; a partition's thickness

// A wall of the nose's inside: a plane, by a point on it and its normal into the room.
struct CabWall { V3 p, n; };
// ---- shapes the cab is made of ----
// a flat disc of n sides facing nrm, in the plane of (ax, ay)
static void cab_disc(MeshBuilder& mb, V3 c, V3 ax, V3 ay, double r, Col col, int n = 16, bool blend = false) {
    V3 nrm = cross(ax, ay);
    u32 v = mb.vert(c, nrm, col);
    for (int j = 0; j <= n; j++) { double a = 2 * PI * j / n; mb.vert(c + ax * (r * m_cos(a)) + ay * (r * m_sin(a)), nrm, col); }
    for (int j = 0; j < n; j++) mb.tri(v, v + 1 + (u32)j, v + 2 + (u32)j, blend);
}
// a flat four-sided face with a colour at each corner (a and b at one end, d and c at the other)
static void cab_quad4(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col ca, Col cb, Col cc, Col cd, bool blend = false) {
    V3 n = normalize(cross(b - a, d - a));
    u32 i = mb.vert(a, n, ca); mb.vert(b, n, cb); mb.vert(c, n, cc); mb.vert(d, n, cd);
    mb.tri(i, i + 1, i + 2, blend); mb.tri(i, i + 2, i + 3, blend);
}
// A turned shape: the profile (radius, height) swept about the axis an through c, in the frame (ax, ay, an). cols[i] is the
// colour at profile point i; `sheen` swings the brightness round the ring, as bare turned metal shows it.
static void cab_lathe(MeshBuilder& mb, V3 c, V3 ax, V3 ay, V3 an, const double (*pr)[2], const Col* cols, int np, int n = 32, double sheen = 0, bool blend = false) {
    u32 v0 = (u32)mb.v.n;
    for (int i = 0; i < np; i++) {
        int ia = i > 0 ? i - 1 : i, ib = i + 1 < np ? i + 1 : i;
        double dr = pr[ib][0] - pr[ia][0], dz = pr[ib][1] - pr[ia][1], l = m_sqrt(dr * dr + dz * dz), nr = l > 1e-12 ? dz / l : 0, nz = l > 1e-12 ? -dr / l : 1;
        for (int k = 0; k <= n; k++) {
            double a = 2 * PI * k / n; V3 rad = ax * m_cos(a) + ay * m_sin(a);
            mb.vert(c + rad * pr[i][0] + an * pr[i][1], rad * nr + an * nz, scale(cols[i], 1 + sheen * m_cos(2 * (a - 2.2))));
        }
    }
    for (int i = 0; i + 1 < np; i++) for (int k = 0; k < n; k++) {
        u32 a = v0 + (u32)(i * (n + 1) + k), b = a + 1, d = a + (u32)(n + 1), e = d + 1;
        mb.tri(a, b, e, blend); mb.tri(a, e, d, blend);
    }
}
// a round bar from a to b (radius ra there, rb here), shaded round its section: lighter above, darker beneath; capped at b
static void cab_cyl(MeshBuilder& mb, V3 a, V3 b, double ra, double rb, Col col, int n = 10, bool cap = true) {
    V3 an = normalize(b - a), ax = normalize(cross(an, m_abs(an.y) < 0.9 ? V3{0, 1, 0} : V3{1, 0, 0})), ay = cross(an, ax);
    u32 v0 = (u32)mb.v.n;
    for (int k = 0; k <= n; k++) {
        double ang = 2 * PI * k / n; V3 rad = ax * m_cos(ang) + ay * m_sin(ang); Col c = scale(col, 0.74 + 0.26 * (rad.y * 0.5 + 0.5));
        mb.vert(a + rad * ra, rad, c); mb.vert(b + rad * rb, rad, c);
    }
    for (int k = 0; k < n; k++) { u32 i = v0 + 2 * (u32)k; mb.tri(i, i + 1, i + 3); mb.tri(i, i + 3, i + 2); }
    if (cap) { u32 cv = mb.vert(b, an, scale(col, 0.9)); for (int k = 0; k <= n; k++) { double ang = 2 * PI * k / n; mb.vert(b + (ax * m_cos(ang) + ay * m_sin(ang)) * rb, an, scale(col, 0.82)); } for (int k = 0; k < n; k++) mb.tri(cv, cv + 1 + (u32)k, cv + 2 + (u32)k); }
}
// A pipe or conduit along a path, its corners rounded to about the radius `bend`; shaded as cab_cyl. The ends are open
// (they stand in a wall or a fitting).
static void cab_pipe(MeshBuilder& mb, const V3* path, int n, double r, double bend, Col col, int sides = 8) {
    V3 q[96]; int nq = 0;
    q[nq++] = path[0];
    for (int i = 1; i + 1 < n; i++) {
        V3 d1 = path[i] - path[i - 1], d2 = path[i + 1] - path[i]; double l1 = length(d1), l2 = length(d2); d1 = d1 * (1 / l1); d2 = d2 * (1 / l2);
        double tn = length(d2 - d1) / m_max(length(d1 + d2), 1e-6), cut = m_min(bend * tn, m_min(l1, l2) * 0.45);
        V3 t1 = path[i] - d1 * cut, t2 = path[i] + d2 * cut;
        for (int k = 0; k <= 4 && nq < 94; k++) { double t = k / 4.0; q[nq++] = t1 * ((1 - t) * (1 - t)) + path[i] * (2 * t * (1 - t)) + t2 * (t * t); }
    }
    q[nq++] = path[n - 1];
    u32 v0 = (u32)mb.v.n; V3 u = {0, 0, 0};
    for (int i = 0; i < nq; i++) {
        V3 t = normalize(q[i + 1 < nq ? i + 1 : i] - q[i > 0 ? i - 1 : i]);
        if (i == 0) u = normalize(cross(t, m_abs(t.y) < 0.9 ? V3{0, 1, 0} : V3{1, 0, 0})); else u = normalize(u - t * dot(u, t));
        V3 w = cross(t, u);
        for (int k = 0; k <= sides; k++) { double a = 2 * PI * k / sides; V3 rad = u * m_cos(a) + w * m_sin(a); mb.vert(q[i] + rad * r, rad, scale(col, 0.74 + 0.26 * (rad.y * 0.5 + 0.5))); }
    }
    for (int i = 0; i + 1 < nq; i++) for (int k = 0; k < sides; k++) {
        u32 a = v0 + (u32)(i * (sides + 1) + k), b = a + 1, d = a + (u32)(sides + 1), e = d + 1;
        mb.tri(a, b, e); mb.tri(a, e, d);
    }
}
// the outline of a four-sided plate with its corners rounded (corners counter-clockwise, radius r[k] at corner k): n points
static int cab_round4(double (*pt)[2], const double c[4][2], const double r[4], int seg = 5) {
    int n = 0;
    for (int k = 0; k < 4; k++) {
        const double *p = c[k], *a = c[(k + 3) % 4], *b = c[(k + 1) % 4];
        double d1x = p[0] - a[0], d1y = p[1] - a[1], d2x = b[0] - p[0], d2y = b[1] - p[1], l1 = m_sqrt(d1x * d1x + d1y * d1y), l2 = m_sqrt(d2x * d2x + d2y * d2y);
        d1x /= l1; d1y /= l1; d2x /= l2; d2y /= l2;
        double n1x = d1y, n1y = -d1x, n2x = d2y, n2y = -d2x, k2 = r[k] / (1 + n1x * n2x + n1y * n2y);      // the edges' outward normals; the arc's centre lies r inside both
        double cx = p[0] - (n1x + n2x) * k2, cy = p[1] - (n1y + n2y) * k2;
        for (int s = 0; s <= seg; s++) {
            double t = (double)s / seg, mx = n1x + (n2x - n1x) * t, my = n1y + (n2y - n1y) * t, l = m_sqrt(mx * mx + my * my);
            pt[n][0] = cx + mx / l * r[k]; pt[n][1] = cy + my / l * r[k]; n++;
        }
    }
    return n;
}
static int cab_rrect(double (*pt)[2], double x0, double y0, double x1, double y1, double r, int seg = 3) {
    const double c[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, rr[4] = {r, r, r, r};
    return cab_round4(pt, c, rr, seg);
}
// A plate or a box cut to an outline (convex, counter-clockwise in the plane of ax and ay): it stands from z0 to z1 along an,
// its front edge chamfered by ch. The front, the chamfer, and the sides (from `side` at the front to `back` where it meets
// what it is mounted on: the shadow there) each have their colour. With `onto`, the sides run back as far as that wall
// (a housing whose face is turned out of the wall's plane); without `front`, only the edge is made.
struct CabFrame {
    V3 o, r, u, n;      // a place and its own right, up and out
    V3 at(double a, double b, double c = 0) const { return o + r * a + u * b + n * c; }
    CabFrame moved(double a, double b, double c = 0) const { return CabFrame{at(a, b, c), r, u, n}; }
    CabFrame turned(double t) const { return CabFrame{o, r * m_cos(t) + u * m_sin(t), u * m_cos(t) - r * m_sin(t), n}; }
};
static void cab_slab(MeshBuilder& mb, const CabFrame& F, const double (*pt)[2], int n, double z0, double z1, double ch, Col front, Col bevel, Col side, Col back, bool withFront = true, const CabWall* onto = nullptr, const CabWall* onto2 = nullptr) {
    double cx = 0, cy = 0; for (int k = 0; k < n; k++) { cx += pt[k][0]; cy += pt[k][1]; } cx /= n; cy /= n;
    u32 v0 = (u32)mb.v.n;
    mb.vert(F.at(cx, cy, z1), F.n, front);
    for (int k = 0; k < n; k++) {
        const double *p = pt[k], *a = pt[(k + n - 1) % n], *b = pt[(k + 1) % n];
        double ex = b[0] - a[0], ey = b[1] - a[1], l = m_sqrt(ex * ex + ey * ey), mx = ey / l, my = -ex / l;     // outward, across the neighbours
        V3 m = F.r * mx + F.u * my, P = F.at(p[0], p[1]);
        mb.vert(P - m * ch + F.n * z1, F.n, front);                                 // 0: the front's edge
        mb.vert(P - m * ch + F.n * z1, normalize(m + F.n), bevel);                  // 1, 2: the chamfer
        mb.vert(P + F.n * (z1 - ch), normalize(m + F.n), bevel);
        mb.vert(P + F.n * (z1 - ch), m, side);                                      // 3, 4: the side
        double t = onto ? (dot(P - onto->p, onto->n) + 0.004) / dot(F.n, onto->n) : -z0;
        if (onto2) t = m_min(t, (dot(P - onto2->p, onto2->n) + 0.004) / dot(F.n, onto2->n));     // (where two walls meet behind it: whichever comes first)
        mb.vert(P - F.n * t, m, back);
    }
    for (int k = 0; k < n; k++) {
        u32 a = v0 + 1 + 5 * (u32)k, b = v0 + 1 + 5 * (u32)((k + 1) % n);
        if (withFront) mb.tri(v0, a, b);
        if (ch > 0) { mb.tri(a + 1, a + 2, b + 2); mb.tri(a + 1, b + 2, b + 1); }
        mb.tri(a + 3, a + 4, b + 4); mb.tri(a + 3, b + 4, b + 3);
    }
}
// a box with rounded corners and a chamfered front, lo to hi in the frame's right and up, z0 to z1 out of it
static void cab_rbox(MeshBuilder& mb, const CabFrame& F, double x0, double x1, double y0, double y1, double z0, double z1, double r, double ch, Col c, double sideK = 0.80, double backK = 0.55, const CabWall* onto = nullptr, const CabWall* onto2 = nullptr) {
    double pt[24][2]; int n = cab_rrect(pt, x0, y0, x1, y1, r, 3);
    cab_slab(mb, F, pt, n, z0, z1, ch, c, scale(c, 1.10), scale(c, sideK), scale(c, backK), true, onto, onto2);
}
// The shade something casts on the surface it stands on or hangs from: a dark patch over the place (lo to hi in the frame's
// right and up, on its plane), strongest at its middle and gone `spread` beyond its edges. Blended over the surface.
static void cab_shade(MeshBuilder& mb, const CabFrame& F, double x0, double x1, double y0, double y1, double spread, double strength) {
    const double xs[4] = {x0 - spread, x0 + spread * 0.3, x1 - spread * 0.3, x1 + spread}, ys[4] = {y0 - spread, y0 + spread * 0.3, y1 - spread * 0.3, y1 + spread};
    u32 v0 = (u32)mb.v.n;
    const double k = strength < 0 ? 0.55 : 0.02;                                    // (a negative strength: a pale patch, wear)
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) mb.vert(F.at(xs[i], ys[j], 0.0012), F.n, rgb(k, k, k * 0.95, (i == 0 || i == 3 || j == 0 || j == 3) ? 0 : m_abs(strength)));
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) { u32 a = v0 + (u32)(j * 4 + i); mb.tri(a, a + 1, a + 5, true); mb.tri(a, a + 5, a + 4, true); }
}
// A flat plate with round holes in it (an instrument board): the outline is cut in four by the lines x = xd and y = yd, one
// hole to each quarter, and each quarter is filled from its hole's edge out to its own edge.
static double cab_pang(double dx, double dy) { double a = m_abs(dx) + m_abs(dy); if (a < 1e-12) return 0; return dy >= 0 ? (dx >= 0 ? dy / a : 1 - dx / a) : (dx < 0 ? 2 - dy / a : 3 + dx / a); }      // grows with the angle round from +x, 0 to 4
static int cab_clip(double (*out)[2], const double (*in)[2], int n, int axis, double val, double sign) {
    int m = 0;
    for (int k = 0; k < n; k++) {
        const double *a = in[k], *b = in[(k + 1) % n]; double da = sign * (a[axis] - val), db = sign * (b[axis] - val);
        if (da >= 0) { out[m][0] = a[0]; out[m][1] = a[1]; m++; }
        if ((da >= 0) != (db >= 0)) { double t = (val - a[axis]) / (b[axis] - a[axis]); out[m][0] = a[0] + (b[0] - a[0]) * t; out[m][1] = a[1] + (b[1] - a[1]) * t; out[m][axis] = val; m++; }
    }
    return m;
}
static void cab_plate_holes(MeshBuilder& mb, const CabFrame& F, const double (*pt)[2], int n, const double hole[4][3], double xd, double yd, Col c) {
    for (int q = 0; q < 4; q++) {
        const double* h = hole[q]; double sx = h[0] > xd ? 1 : -1, sy = h[1] > yd ? 1 : -1;
        double t1[64][2], o[64][2]; int m = cab_clip(t1, pt, n, 0, xd, sx); m = cab_clip(o, t1, m, 1, yd, sy);
        const int N = 28; int j0 = 0; double best = 9;
        for (int j = 0; j < m; j++) { double a = cab_pang(o[j][0] - h[0], o[j][1] - h[1]); if (a < best) { best = a; j0 = j; } }
        u32 v0 = (u32)mb.v.n;
        for (int i = 0; i < N; i++) { double a = 2 * PI * i / N; mb.vert(F.at(h[0] + h[2] * m_cos(a), h[1] + h[2] * m_sin(a)), F.n, c); }
        for (int j = 0; j < m; j++) mb.vert(F.at(o[j][0], o[j][1]), F.n, c);
        auto ain = [&](int i) { return i < N ? cab_pang(m_cos(2 * PI * i / N), m_sin(2 * PI * i / N)) : 4.0; };
        auto aout = [&](int j) { return j < m ? cab_pang(o[(j0 + j) % m][0] - h[0], o[(j0 + j) % m][1] - h[1]) : 4.0 + best; };
        for (int i = 0, j = 0; i < N || j < m;) {
            u32 a = v0 + (u32)(i % N), b = v0 + (u32)N + (u32)((j0 + j) % m);
            if (j == m || (i < N && ain(i + 1) <= aout(j + 1))) { mb.tri(a, b, v0 + (u32)((i + 1) % N)); i++; }
            else { mb.tri(a, b, v0 + (u32)N + (u32)((j0 + j + 1) % m)); j++; }
        }
    }
}
// a screw's head: a low dome of six sides with its slot
static void cab_screw(MeshBuilder& mb, V3 p, V3 ax, V3 ay, double r, Col c, double turn = 0.6, int n = 6) {
    V3 an = cross(ax, ay); u32 v = mb.vert(p + an * (r * 0.45), an, scale(c, 1.12));
    for (int k = 0; k <= n; k++) { double a = 2 * PI * k / n; V3 rad = ax * m_cos(a) + ay * m_sin(a); mb.vert(p + rad * r, normalize(rad + an), scale(c, 0.78 + 0.16 * rad.y)); }
    for (int k = 0; k < n; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
    V3 d = ax * m_cos(turn) + ay * m_sin(turn), s = ax * -m_sin(turn) + ay * m_cos(turn), o = p + an * (r * 0.47);
    mb.quad(o - d * (r * 0.8) - s * (r * 0.14), o + d * (r * 0.8) - s * (r * 0.14), o + d * (r * 0.8) + s * (r * 0.14), o - d * (r * 0.8) + s * (r * 0.14), scale(c, 0.35));
}
// Lettering on a flat face: strokes (lettering.h) in the plane of ax, the way it reads, and ay, up, from the point o on its
// base line. `at` 0 centres the line on o, -1 starts it there, 1 ends it there.
static double cab_text_w(const char* t, double h, double gap) { double W = -gap, w; for (; *t; t++) { glyph(*t, w); W += w + gap; } return W * h / 6; }
static void cab_text(MeshBuilder& mb, V3 o, V3 ax, V3 ay, const char* text, double h, double th, Col c, double at = 0, double gap = 1.3, double wide = 1) {
    ax = ax * wide;                                                                 // (narrow figures: wide < 1)
    double u = h / 6, W = cab_text_w(text, h, gap), pen = at == 0 ? -W / 2 : at < 0 ? 0 : -W, w;
    V3 nrm = cross(ax, ay);
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, w);
        bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu = pen + (g[0] - 'a') / 2.0 * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-9) {
                    du /= l; dv /= l; double hu = -dv * th / 2 / wide, hv = du * th / 2, eu = du * th * 0.45 / wide, ev = dv * th * 0.45;
                    auto P = [&](double a, double b) { return o + ax * a + ay * b; };
                    u32 v = mb.vert(P(pu - eu - hu, pv - ev - hv), nrm, c); mb.vert(P(gu + eu - hu, gv + ev - hv), nrm, c); mb.vert(P(gu + eu + hu, gv + ev + hv), nrm, c); mb.vert(P(pu - eu + hu, pv - ev + hv), nrm, c);
                    mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * u;
    }
}
static const char* cab_num(int v, char* buf) { int n = 0; char t[8]; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); for (int k = 0; k < n; k++) buf[k] = t[n - 1 - k]; buf[n] = 0; return buf; }

// ---- the room ----
static V3 cab_corner(const CabWall& a, const CabWall& b, double y) {       // where two walls meet at height y
    double ra = dot(a.n, a.p) - a.n.y * y, rb = dot(b.n, b.p) - b.n.y * y, det = a.n.x * b.n.z - a.n.z * b.n.x;
    return V3{(ra * b.n.z - rb * a.n.z) / det, y, (a.n.x * rb - b.n.x * ra) / det};
}
static V3 cab_onto(const CabWall& w, V3 q) { return q - w.n * dot(q - w.p, w.n); }
// A column of a wall's mesh: a straight line up it, by its points at the floor and at the ceiling.
struct CabCol { V3 a, b; };
static V3 cab_at(const CabCol& c, double y) { return c.a + (c.b - c.a) * ((y - c.a.y) / (c.b.y - c.a.y)); }
static CabCol cab_col(V3 p, V3 q) { CabCol c = {p, q}; return CabCol{cab_at(c, CAB_FLOOR), cab_at(c, CAB_CEIL)}; }
// A wall's paint: below and above `split`, and how far it darkens up the header over the windows, where the light of the
// windows does not reach (0: not at all).
struct CabPaint { Col lo, hi; double split, head; };
// A window in a wall: the four corners of its glass (bottom then top, the same way round as the wall runs), how far the
// lining laps over the glass's edge at each end, the rows of the wall's mesh its opening spans, and its colours.
struct CabWindow { V3 g[4]; double lap; int r0, r1; Col reveal, rubber, glass; double fillet; };
// One wall, from the corner line e0 to e1, with its windows: the wall's mesh with the openings left out, and for each
// opening the reveal out to the glass, the rubber round the glass, the rounded corners of the lining, and the glass.
// (A wall that is not flat, because its two corners lean differently, is ruled between them and has no windows.)
static void cab_wall(MeshBuilder& mb, CabCol e0, CabCol e1, const CabWall* plane, const CabWindow* wins, int nw, const CabPaint& pt, V3 room, bool glassToo = true) {
    CabCol col[32]; double at[32]; int open[32], nc = 0;        // open[c]: the window whose opening begins at column c, plus 1
    const double YR = 2.3; V3 o = cab_at(e0, YR), dir = cab_at(e1, YR) - o; double L = length(dir); dir = dir * (1 / L);
    auto add = [&](CabCol c, int op) { double a = dot(cab_at(c, YR) - o, dir); int k = nc++; while (k > 0 && at[k - 1] > a) { col[k] = col[k - 1]; at[k] = at[k - 1]; open[k] = open[k - 1]; k--; } col[k] = c; at[k] = a; open[k] = op; };
    add(e0, 0); add(e1, 0);
    for (int w = 0; w < nw && plane; w++) {
        const CabWindow& W = wins[w]; V3 al = normalize(W.g[1] - W.g[0]);
        add(cab_col(cab_onto(*plane, W.g[0] + al * W.lap), cab_onto(*plane, W.g[3] + al * W.lap)), w + 1);
        add(cab_col(cab_onto(*plane, W.g[1] - al * W.lap), cab_onto(*plane, W.g[2] - al * W.lap)), -(w + 1));
    }
    // more columns: close to each end (the corners' shade), and every 30 cm or so; none close beside a window's edge
    double want[24]; int nwant = 0;
    const double ends[4] = {0.05, 0.13, L - 0.13, L - 0.05}; for (double a : ends) if (a > 0.03 && a < L - 0.03) want[nwant++] = a;
    for (double a = 0.40; a < L - 0.30 && nwant < 22; a += 0.27) want[nwant++] = a;
    for (int k = 0; k < nwant; k++) {
        bool clear = true; for (int c = 0; c < nc; c++) if (m_abs(at[c] - want[k]) < 0.035) clear = false;
        for (int c = 0, cur = 0; c + 1 < nc && clear; c++) { if (open[c] > 0) cur = 1; else if (open[c] < 0) cur = 0; if (cur && want[k] > at[c] && want[k] < at[c + 1]) clear = false; }     // nor inside a window
        if (clear && nc < 31) { double f = want[k] / L; add(CabCol{e0.a + (e1.a - e0.a) * f, e0.b + (e1.b - e0.b) * f}, 0); }
    }
    u32 v0 = (u32)mb.v.n;
    V3 n = normalize(cross(dir, cab_at(e0, CAB_CEIL) - cab_at(e0, CAB_FLOOR))); if (dot(n, room - o) < 0) n = n * -1.0;
    for (int j = 0; j < CAB_NY; j++) {
        double y = CAB_YS[j]; V3 p0 = cab_at(col[0], y), p1 = cab_at(col[nc - 1], y);
        for (int c = 0; c < nc; c++) {
            V3 p = cab_at(col[c], y);
            double ao = 1 - 0.24 * m_exp(-m_min(length(p - p0), length(p - p1)) / 0.08) - 0.28 * m_exp(-(y - CAB_FLOOR) / 0.11) - 0.12 * m_exp(-(CAB_CEIL - y) / 0.12);
            if (pt.head > 0 && y > WIN_Y1) ao *= 1 - pt.head * (0.62 + 0.38 * (y - WIN_Y1) / (CAB_CEIL - WIN_Y1));
            ao *= 0.975 + 0.05 * hash2((int)(p.x * 97 + p.z * 131 + 1000), (int)(y * 53));          // the paint is not even
            mb.vert(p, n, scale(y > pt.split ? pt.hi : pt.lo, ao));
        }
    }
    for (int j = 0; j + 1 < CAB_NY; j++) for (int c = 0, cur = 0; c + 1 < nc; c++) {
        if (open[c] > 0) cur = open[c]; else if (open[c] < 0) cur = 0;
        if (cur && j >= wins[cur - 1].r0 && j < wins[cur - 1].r1) continue;         // a window's opening
        u32 a = v0 + (u32)(j * nc + c), b = a + 1, d = a + (u32)nc, e = d + 1;
        mb.tri(a, b, e); mb.tri(a, e, d);
    }
    for (int c = 0; c + 1 < nc; c++) if (open[c] > 0) {
        const CabWindow& W = wins[open[c] - 1]; int c2 = c + 1; while (open[c2] != -open[c]) c2++;
        V3 in[4] = {cab_at(col[c], CAB_YS[W.r0]), cab_at(col[c2], CAB_YS[W.r0]), cab_at(col[c2], CAB_YS[W.r1]), cab_at(col[c], CAB_YS[W.r1])}, ctr = (W.g[0] + W.g[1] + W.g[2] + W.g[3]) * 0.25;
        for (int e = 0; e < 4; e++) {
            V3 i0 = in[e], i1 = in[(e + 1) % 4], g0 = W.g[e], g1 = W.g[(e + 1) % 4], m0 = i0 + (g0 - i0) * 0.72, m1 = i1 + (g1 - i1) * 0.72;
            V3 fn = normalize(cross(i1 - i0, g0 - i0)); if (dot(fn, ctr - i0) < 0) fn = fn * -1.0;
            double k = e == 0 ? 1.04 : e == 2 ? 0.74 : 0.88;                           // the sill catches the light, the head is in its own shade
            u32 v = mb.vert(i0, fn, scale(W.reveal, k)); mb.vert(i1, fn, scale(W.reveal, k)); mb.vert(m1, fn, scale(W.reveal, k * 0.86)); mb.vert(m0, fn, scale(W.reveal, k * 0.86));
            mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
            v = mb.vert(m0, fn, W.rubber); mb.vert(m1, fn, W.rubber); mb.vert(g1, fn, scale(W.rubber, 0.7)); mb.vert(g0, fn, scale(W.rubber, 0.7));
            mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
        }
        for (int k = 0; k < 4 && W.fillet > 0; k++) {                               // the lining's corners are rounded, and the rubber's behind them
            for (int lay = 0; lay < 2; lay++) {
                V3 q[4]; for (int e = 0; e < 4; e++) q[e] = lay ? in[e] + (W.g[e] - in[e]) * 0.72 : in[e];
                V3 e1v = normalize(q[(k + 1) % 4] - q[k]), e2v = normalize(q[(k + 3) % 4] - q[k]), cc = q[k] + (e1v + e2v) * W.fillet;
                Col c2 = lay ? W.rubber : scale(W.reveal, 0.97);
                u32 v = mb.vert(q[k], n, c2);
                for (int s = 0; s <= 4; s++) { double t = PI / 2 * s / 4; mb.vert(cc - e1v * (W.fillet * m_cos(t)) - e2v * (W.fillet * m_sin(t)), n, c2); }
                for (int s = 0; s < 4; s++) mb.tri(v, v + 1 + (u32)s, v + 2 + (u32)s);
            }
        }
        if (glassToo && W.glass.a) { u32 v = mb.vert(W.g[0], n, W.glass); mb.vert(W.g[1], n, W.glass); mb.vert(W.g[2], n, W.glass); mb.vert(W.g[3], n, W.glass); mb.tri(v, v + 1, v + 2, true); mb.tri(v, v + 2, v + 3, true); }
    }
}
// The glass of one pane of the windscreen, as build_body sets it: a flat pane standing as a chord of the rounded front,
// 2 cm inside the opening, from x = xa to xb (metres right of the centre line). g: its corners, bottom then top; n: its
// normal into the car.
struct CabPane { V3 g[4], n; };
static CabPane cab_pane(double mid, double xa, double xb) {
    auto F = [&](double x, double y) { return nose_pt(1, 0, mid, -x, y, 0); };
    V3 A0 = F(xa, WIN_Y0), B0 = F(xb, WIN_Y0), A1 = F(xa, WIN_Y1), B1 = F(xb, WIN_Y1);
    V3 n = normalize(cross(B0 - A0, (A1 + B1) * 0.5 - A0)); if (n.z > 0) n = n * -1.0;       // out of the car
    auto flat = [&](V3 q) { return q - n * (dot(q - A0, n) + 0.02); };
    return CabPane{{flat(A0), flat(B0), flat(B1), flat(A1)}, n * -1.0};
}
// The inside of the leading end: the walls as planes and the lines they meet in. Side 0 is the motorman's (x > 0), side 1
// the passengers' front seat. The partitions' lines are those of the CERA plan, as the interior model has had them: a
// partition runs back diagonally from the post between the centre pane and the far outer pane to 0.26 m on the cab's side
// of the centre line, the compartment's door stands along the aisle from there (1.31 to 1.90 m behind the front), and a
// partition crosses the car behind the motorman's seat.
struct NoseRoom {
    double mid;
    CabPane pc, pr[2];              // the centre pane, and the outer pane of each side
    CabWall wc, wr[2], wt[2];       // the walls inside them, and inside the taper (the corner panel and the door, or the big side window)
    CabWall wb, wd, wp;             // the cab's own side of the partitions: behind the seat, along the aisle, and the diagonal one
    CabWall wb2, wd2, wp2;          // and the passengers' side of each
    V3 post;                        // where the diagonal partition lands on the post between the panes, at the height 2.3 m (its cab face)
    double x7, z7;                  // where the diagonal's flat rear part (with its glass) gives way to the part that follows the leaning post
    V3 C(int k, double y) const {   // the cab's corners, round from the post: 0 post, 1 centre pane/own pane, 2 own pane/taper, 3 taper/back, 4 back/aisle, 5 aisle/diagonal, 6 the diagonal's fold
        switch (k) {
            case 0: return V3{post.x, y, (dot(wc.n, wc.p) - wc.n.x * post.x - wc.n.y * y) / wc.n.z};
            case 1: return cab_corner(wc, wr[0], y);
            case 2: return cab_corner(wr[0], wt[0], y);
            case 3: return cab_corner(wt[0], wb, y);
            case 4: return cab_corner(wb, wd, y);
            case 5: return cab_corner(wd, wp, y);
        }
        return V3{x7, y, z7};
    }
    V3 P(int k, double y) const {   // the passengers' corners: 0 on the post, 1 outer pane/taper, 2 taper/side wall, 3 and 4 where the coach begins, 5 side/back of the cab, 6 back/aisle, 7 aisle/diagonal, 8 the fold
        const CabWall left = {V3{-IN_HW, 0, 0}, V3{1, 0, 0}};
        switch (k) {
            case 0: { V3 c = cab_corner(wc, wr[1], y), h = normalize(cross(wr[1].n, V3{0, 1, 0})); if (h.x > 0) h = h * -1.0; return c + h * 0.03; }
            case 1: return cab_corner(wr[1], wt[1], y);
            case 2: return cab_corner(wt[1], left, y);
            case 3: return V3{-IN_HW, y, NOSE_ROOM_END - mid};
            case 4: return V3{IN_HW, y, NOSE_ROOM_END - mid};
            case 5: return V3{IN_HW, y, wb2.p.z};
            case 6: return cab_corner(wb2, wd2, y);
            case 7: return cab_corner(wd2, wp2, y);
        }
        return V3{x7, y, z7} - wp.n * CAB_PART;
    }
};
static NoseRoom nose_room() {
    NoseRoom R; const double mid = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5; R.mid = mid;
    R.pc = cab_pane(mid, -0.34, 0.34); R.pr[0] = cab_pane(mid, 0.42, 0.98); R.pr[1] = cab_pane(mid, -0.42, -0.98);
    R.wc = {R.pc.g[0] + R.pc.n * CAB_REVEAL, R.pc.n};
    for (int s = 0; s < 2; s++) {
        R.wr[s] = {R.pr[s].g[0] + R.pr[s].n * CAB_REVEAL, R.pr[s].n};
        double sd = s ? -1 : 1;
        V3 t1 = nose_pt(1, 0, mid, -sd * nose_u(0.90), 2.3, -CAB_LINING), t2 = nose_pt(1, 0, mid, -sd * nose_u(1.60), 2.3, -CAB_LINING);
        V3 n = normalize(cross(t2 - t1, V3{0, 1, 0})); if (n.x * sd > 0) n = n * -1.0;
        R.wt[s] = {t1, n};
    }
    const double PX = 0.26, DOOR_E = 1.31, BACK_E = 1.90;
    R.wb = {V3{0, 0, BACK_E - CAB_PART / 2 - mid}, V3{0, 0, -1}}; R.wb2 = {V3{0, 0, BACK_E + CAB_PART / 2 - mid}, V3{0, 0, 1}};
    R.wd = {V3{PX + CAB_PART / 2, 0, 0}, V3{1, 0, 0}}; R.wd2 = {V3{PX - CAB_PART / 2, 0, 0}, V3{-1, 0, 0}};
    R.post = V3{-0.345, 2.3, 0}; R.post.z = (dot(R.wc.n, R.wc.p) - R.wc.n.x * R.post.x - R.wc.n.y * 2.3) / R.wc.n.z;
    V3 jamb = {PX + CAB_PART / 2, 2.3, DOOR_E - mid}, n = normalize(cross(R.post - jamb, V3{0, 1, 0})); if (n.x < 0) n = n * -1.0;
    R.wp = {jamb, n}; R.wp2 = {jamb - n * CAB_PART, n * -1.0};
    V3 fold = jamb + (R.post - jamb) * 0.64; R.x7 = fold.x; R.z7 = fold.z;
    return R;
}
// the glass of a window in the taper of the nose, from d0 to d1 metres behind the front on side sd (it lies in the skin)
static void cab_taper_glass(double mid, double sd, double d0, double d1, V3 g[4]) {
    auto S = [&](double d, double h) { return V3{sd * HW * side_x(h) * plan(d), h, d - mid}; };
    g[0] = S(d0, WIN_Y0); g[1] = S(d1, WIN_Y0); g[2] = S(d1, WIN_Y1); g[3] = S(d0, WIN_Y1);
}
// the glass of a partition's window: in the middle of its thickness, between two places along the wall's cab face
static void cab_part_glass(const CabWall& w, V3 a, V3 b, V3 g[4]) {
    V3 o = w.n * (-CAB_PART / 2);
    g[0] = V3{a.x, CAB_YS[CAB_ROW_G0], a.z} + o; g[1] = V3{b.x, CAB_YS[CAB_ROW_G0], b.z} + o; g[2] = V3{b.x, CAB_YS[CAB_ROW_G1], b.z} + o; g[3] = V3{a.x, CAB_YS[CAB_ROW_G1], a.z} + o;
}
// A floor or a ceiling: the room's outline at height y, shaded toward its edges. `eye` is a point of the room that sees
// every corner (both rooms have one corner that turns the other way).
static void cab_deck(MeshBuilder& mb, const V3* pt, int n, V3 eye, bool up, Col c, double edge, double inset = 0.22) {
    V3 nrm = {0, up ? 1.0 : -1.0, 0}; u32 v0 = (u32)mb.v.n;
    for (int k = 0; k < n; k++) { mb.vert(pt[k], nrm, scale(c, edge)); mb.vert(pt[k] + (eye - pt[k]) * inset, nrm, c); }
    u32 ce = mb.vert(eye, nrm, c);
    for (int k = 0; k < n; k++) {
        u32 a = v0 + 2 * (u32)k, b = v0 + 2 * (u32)((k + 1) % n);
        mb.tri(a, b, b + 1); mb.tri(a, b + 1, a + 1); mb.tri(ce, a + 1, b + 1);
    }
}
// The passengers' side of the leading end, as it is drawn from inside the train (build_interior): the lining round the far
// outer pane and the big side window, the passengers' faces of the cab's partitions, the floor and the ceiling, out to
// where the coach's own walls begin. Colours are the coach's (wallLo, wallHi, part), and the coach's lamps light it.
static void nose_passengers(MeshBuilder& mb, Col wallLo, Col wallHi, Col part, Col lino, Col ceil) {
    const NoseRoom R = nose_room(); const double mid = R.mid;
    const V3 room = {-0.6, 2.3, 1.6 - mid};
    auto E = [&](int k) { return CabCol{R.P(k, CAB_FLOOR), R.P(k, CAB_CEIL)}; };
    const CabPaint wall = {wallLo, wallHi, WIN_Y0 - 0.01, 0}, pp = {part, part, 0, 0};
    const Col rubber = rgb(0.07, 0.07, 0.07), glass = rgb(0.70, 0.84, 0.86, 0.10);
    CabWindow w; w.lap = 0.04; w.r0 = CAB_ROW_W0; w.r1 = CAB_ROW_W1; w.reveal = wallHi; w.rubber = rubber; w.glass = glass; w.fillet = 0.035;
    for (int k = 0; k < 4; k++) w.g[k] = R.pr[1].g[k];
    cab_wall(mb, E(0), E(1), &R.wr[1], &w, 1, wall, room);
    cab_taper_glass(mid, -1, 1.19, 1.86, w.g); w.lap = 0.03;
    cab_wall(mb, E(1), E(2), &R.wt[1], &w, 1, wall, room);
    cab_wall(mb, E(2), E(3), nullptr, nullptr, 0, wall, room);
    cab_wall(mb, E(4), E(5), nullptr, nullptr, 0, wall, room);
    cab_wall(mb, E(5), E(6), nullptr, nullptr, 0, pp, room);
    // the compartment's door and the diagonal partition: each with its glass (the glass itself is drawn with the cab)
    w.lap = 0; w.r0 = CAB_ROW_G0; w.r1 = CAB_ROW_G1; w.reveal = part; w.rubber = scale(part, 0.55); w.fillet = 0.02; w.glass.a = 0;
    cab_part_glass(R.wd, V3{0, 0, 1.76 - mid} + R.wd.p, V3{0, 0, 1.44 - mid} + R.wd.p, w.g);
    cab_wall(mb, E(6), E(7), &R.wd2, &w, 1, pp, room);
    { V3 j = R.C(5, 2.3), f = R.C(6, 2.3), d = normalize(f - j); cab_part_glass(R.wp, j + d * 0.13, j + d * (length(f - j) - 0.06), w.g); }
    cab_wall(mb, E(7), E(8), &R.wp2, &w, 1, pp, room);
    cab_wall(mb, E(8), E(0), nullptr, nullptr, 0, pp, room);
    // the door's frame on this side, and its handle
    { double x = R.wd2.p.x; box(mb, V3{x - 0.012, CAB_FLOOR, 1.34 - mid}, V3{x, 3.16, 1.37 - mid}, scale(part, 0.82)); box(mb, V3{x - 0.012, CAB_FLOOR, 1.83 - mid}, V3{x, 3.16, 1.86 - mid}, scale(part, 0.82));
      box(mb, V3{x - 0.012, 3.13, 1.34 - mid}, V3{x, 3.16, 1.86 - mid}, scale(part, 0.82)); box(mb, V3{x - 0.04, 2.20, 1.40 - mid}, V3{x, 2.24, 1.50 - mid}, rgb(0.76, 0.77, 0.78)); }
    V3 fl[9], cl[9], eye = {-0.35, CAB_FLOOR, 2.12 - mid};
    for (int k = 0; k < 9; k++) { fl[k] = R.P(k, CAB_FLOOR); cl[8 - k] = R.P(k, CAB_CEIL); }
    cab_deck(mb, fl, 9, eye, true, lino, 0.72, 0.18); eye.y = CAB_CEIL; cab_deck(mb, cl, 9, eye, false, ceil, 0.80, 0.18);
    // where the flat ceiling of the end meets the coach's coved one: a triangle each side
    for (int sd = -1; sd <= 1; sd += 2) { V3 a = {sd * IN_HW, IN_COVE, NOSE_ROOM_END - mid}, b = {sd * 0.68, CAB_CEIL, NOSE_ROOM_END - mid}, c = {sd * IN_HW, CAB_CEIL, NOSE_ROOM_END - mid}; mb.quad(a, b, c, c, scale(ceil, 0.85)); }
}
// The gauges, for their hands (drawn by the simulator): each one's pivot, the board's own right and up, and the length
// its hands are drawn to, in the front section's coordinates. 0 ammeter, 1 speedometer, 2 main reservoir, 3 the duplex
// gauge (brake cylinder and brake pipe).
static V3 GAUGE_C[4], GAUGE_R, GAUGE_U, GAUGE_O, GAUGE_N; static double GAUGE_LEN[4];
void train_cab_board(V3& c, V3& right, V3& up, V3& out) { c = GAUGE_O; right = GAUGE_R; up = GAUGE_U; out = GAUGE_N; }
static V3 HUD_PIV[4];
V3 train_hud_gauge(int k) { return HUD_PIV[k & 3]; }
bool train_cab_gauge(int k, V3& c, V3& right, V3& up, double& r) {
    if (k < 0 || k > 3) return false;
    c = GAUGE_C[k]; right = GAUGE_R; up = GAUGE_U; r = 1; return true;       // (the hands are built to their size)
}
// Where each gauge's hand stands for a reading, in radians clockwise from straight up: the graduations are drawn and the
// hands are turned by the same figures. Measured on the photographs (docs/DATA.md): the ammeter reads 0 to 800 A over 100
// degrees about a pivot low on its dial; the air gauges 0 to 200 and 0 to 160 lb over 270 degrees; the speedometer's scale
// is not even (it opens out between 70 and 100 mph and closes up above), so it is a table, a figure every 10 mph.
static double gauge_angle(int k, double v) {
    const double DEG = PI / 180;
    if (k == 0) return (-50 + 100 * m_clamp(v, 0, 800) / 800) * DEG;
    if (k == 1) {
        static const double a[14] = {-135, -116, -96, -76, -56, -37, -18, 3, 30, 65, 90, 109, 126, 140};
        v = m_clamp(v, 0, 130); int i = (int)(v / 10); if (i > 12) i = 12;
        return (a[i] + (a[i + 1] - a[i]) * (v / 10 - i)) * DEG;
    }
    return (-135 + 270 * m_clamp(v, 0, k == 2 ? 200 : 160) / (k == 2 ? 200 : 160)) * DEG;
}
int train_cab_hands(double amps, double mph, double brake, double reservoir, CabHand* out, double pipe) {
    // ASSUMED pressures: the brake pipe at 70 lb; the cylinders up to 55 lb. The main reservoir is the simulator's (sim.cpp, AIR_).
    // The brake pipe is the controller engine's where it is modelled (control.h: the Electroliner's stays charged while the
    // straight air brakes, and falls in automatic service and emergency); elsewhere it is drawn down with the brake.
    out[0] = {0, 0, gauge_angle(0, amps), 0.0030}; out[1] = {1, 1, gauge_angle(1, mph), 0.0030}; out[2] = {2, 2, gauge_angle(2, reservoir), 0.0030};
    out[3] = {3, 3, gauge_angle(3, 55 * brake), 0.0026}; out[4] = {3, 2, gauge_angle(3, pipe >= 0 ? 70 * pipe : 70 - 22 * brake), 0.0048};
    return 5;
}
// The cab is glass on three sides: by day it is full of light from the sky, whichever way a surface faces. Each normal is
// turned most of the way up, keeping a little of its own lean so that faces still tell apart. (Lit by its own facing, a
// cream wall turned toward the motorman, away from the sun, came out near black.)
static void cab_daylight(MeshBuilder& mb) {
    for (int i = 0; i < mb.v.n; i++) {
        V3 n = {mb.v[i].n[0], mb.v[i].n[1], mb.v[i].n[2]}; n = normalize(n * 0.38 + V3{0, 0.86, 0});
        mb.v[i].n[0] = (float)n.x; mb.v[i].n[1] = (float)n.y; mb.v[i].n[2] = (float)n.z;
    }
}
// One instrument of the board, at F (its centre on the board's face): the bright bezel with its four screws, the dark
// throat down to the dial, the dial with its graduations and figures, and the glass. kind as GAUGE_C; Rb the bezel's
// radius. The dial and what is printed on it go to gb (lit from within after dark), the rest to mb.
static void cab_gauge(MeshBuilder& mb, MeshBuilder& gb, const CabFrame& F, int kind, double Rb) {
    const Col alu = rgb(0.60, 0.60, 0.59), black = rgb(0.04, 0.04, 0.045), ink = rgb(0.07, 0.07, 0.07);
    const double ZD = -0.0125, R = 0.705 * Rb, DEG = PI / 180;
    {   // the bezel: a pressed aluminium ring, rolled over at its inner edge, then the dark throat
        const double pr[][2] = {{1.0 * Rb, 0.0004}, {0.985 * Rb, 0.0034}, {0.945 * Rb, 0.0060}, {0.865 * Rb, 0.0066}, {0.825 * Rb, 0.0058}, {0.797 * Rb, 0.0032}, {0.79 * Rb, 0.0006},
                                {0.79 * Rb, 0.0006}, {0.772 * Rb, -0.0045}, {0.718 * Rb, -0.0112}, {0.705 * Rb, ZD}};
        const Col cs[] = {scale(alu, 0.62), scale(alu, 0.86), scale(alu, 1.16), scale(alu, 1.0), scale(alu, 1.08), scale(alu, 1.2), scale(alu, 0.7),
                          rgb(0.10, 0.10, 0.10), black, rgb(0.03, 0.03, 0.03), rgb(0.07, 0.07, 0.07)};
        cab_lathe(mb, F.o, F.r, F.u, F.n, pr, cs, 11, 40, 0.13);
        for (int k = 0; k < 4; k++) { double a = (45 + 90 * k) * DEG; cab_screw(mb, F.at(0.905 * Rb * m_cos(a), 0.905 * Rb * m_sin(a), 0.0062), F.r, F.u, 0.0042, rgb(0.62, 0.62, 0.60), 0.5 + 1.3 * k, 8); }
    }
    const CabFrame D = F.moved(0, 0, ZD);                                         // the dial
    const bool speedo = kind == 1;
    const Col face = speedo ? rgb(0.05, 0.05, 0.055) : kind == 0 ? rgb(1.0, 0.98, 0.91) : rgb(0.99, 0.96, 0.84);
    const Col mark = speedo ? rgb(0.90, 0.89, 0.82) : ink, fig = speedo ? rgb(0.88, 0.83, 0.60) : ink;
    { const double pr[][2] = {{0, 0}, {0.80 * R, 0}, {R, 0}}; const Col cs[] = {face, face, scale(face, speedo ? 0.6 : 0.70)}; cab_lathe(gb, D.o, D.r, D.u, D.n, pr, cs, 3, 40); }
    const double Z1 = 0.0006;
    V3 piv = kind == 0 ? D.at(0, -0.39 * R) : D.o;                                // the hands' pivot
    auto tick = [&](double a, double r0, double r1, double w, Col c) {
        V3 d = D.u * m_cos(a) + D.r * m_sin(a), t = D.r * m_cos(a) - D.u * m_sin(a), o = piv + D.n * Z1;
        gb.quad(o + d * r0 - t * (w / 2), o + d * r0 + t * (w / 2), o + d * r1 + t * (w / 2), o + d * r1 - t * (w / 2), c);
    };
    auto arc = [&](double a0, double a1, double r0, double r1, Col c, int n) {
        for (int k = 0; k < n; k++) {
            double a = a0 + (a1 - a0) * k / n, b = a0 + (a1 - a0) * (k + 1) / n; V3 da = D.u * m_cos(a) + D.r * m_sin(a), db = D.u * m_cos(b) + D.r * m_sin(b), o = piv + D.n * (Z1 * 0.6);
            gb.quad(o + da * r0, o + db * r0, o + db * r1, o + da * r1, c);
        }
    };
    auto label = [&](double a, double r, const char* t, double h, double th, Col c, double wide = 0.86) {
        V3 o = piv + (D.u * m_cos(a) + D.r * m_sin(a)) * r + D.n * Z1 - D.u * (h / 2);
        cab_text(gb, o, D.r, D.u, t, h, th, c, 0, 1.3, wide);
    };
    auto words = [&](double x, double y, const char* t, double h, double th, Col c, double gap = 1.3) { cab_text(gb, D.at(x, y - h / 2, Z1), D.r, D.u, t, h, th, c, 0, gap); };
    auto stud = [&](double x, double y, double r) { cab_disc(gb, D.at(x, y, Z1), D.r, D.u, r, rgb(0.30, 0.30, 0.30), 8); cab_disc(gb, D.at(x, y, Z1 * 2), D.r, D.u, r * 0.6, rgb(0.55, 0.55, 0.53), 8); };
    char buf[8];
    if (kind == 0) {
        // the ammeter: a scale of 0 to 800 A over 100 degrees, drawn as a band; the large figures below it, the small above
        const double ra = 1.15 * R, band = 0.062 * R;
        arc(-50 * DEG, 50 * DEG, ra - band, ra, scale(face, 0.84), 20);
        arc(-50 * DEG, 50 * DEG, ra - 0.0004, ra + 0.0002, ink, 20); arc(-50 * DEG, 50 * DEG, ra - band - 0.0002, ra - band + 0.0004, ink, 20);
        for (int v = 0; v <= 800; v += 20) { bool big = v % 100 == 0; tick(gauge_angle(0, v), ra - band, ra + (big ? 0.05 * R : 0), big ? 0.0007 : 0.0004, ink); }
        for (int v = 200; v <= 600; v += 200) label(gauge_angle(0, v), ra - 0.20 * R, cab_num(v, buf), 0.122 * R, 0.0012, ink);
        for (int v = 100; v <= 700; v += 200) label(gauge_angle(0, v), ra + 0.105 * R, cab_num(v, buf), 0.050 * R, 0.00045, ink);
        label(gauge_angle(0, 0) + 2 * DEG, ra - 0.135 * R, "0", 0.050 * R, 0.00045, ink); label(gauge_angle(0, 800) - 3 * DEG, ra - 0.135 * R, "800", 0.050 * R, 0.00045, ink);
        words(0, 0.17 * R, "AMPERES", 0.074 * R, 0.0006, ink);
        words(0, 0.90 * R, "WESTINGHOUSE", 0.030 * R, 0.00028, rgb(0.25, 0.25, 0.25));
        for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 2; k++) gb.quad(D.at(sd * 0.50 * R - 0.17 * R, (-0.02 - 0.12 * k) * R, Z1), D.at(sd * 0.50 * R + 0.17 * R, (-0.02 - 0.12 * k) * R, Z1), D.at(sd * 0.50 * R + 0.17 * R, (-0.005 - 0.12 * k) * R, Z1), D.at(sd * 0.50 * R - 0.17 * R, (-0.005 - 0.12 * k) * R, Z1), rgb(0.55, 0.54, 0.50));     // the maker's small print
        stud(-0.55 * R, -0.42 * R, 0.055 * R); stud(0.55 * R, -0.42 * R, 0.055 * R);
        {   // the movement's black cover: a dome round the pivot, spreading to the rim below
            const double q[][2] = {{-0.31, -0.50}, {-0.325, -0.33}, {-0.25, -0.18}, {-0.115, -0.08}, {0, -0.06}, {0.115, -0.08}, {0.25, -0.18}, {0.325, -0.33}, {0.31, -0.50},
                                   {0.35, -0.63}, {0.49, -0.853}, {0.255, -0.951}, {0, -0.985}, {-0.255, -0.951}, {-0.49, -0.853}, {-0.35, -0.63}};
            u32 v = gb.vert(D.at(0, -0.60 * R, Z1 * 1.5), D.n, black);
            for (int k = 0; k <= 16; k++) gb.vert(D.at(q[k % 16][0] * R, q[k % 16][1] * R, Z1 * 1.5), D.n, k < 9 ? rgb(0.07, 0.07, 0.075) : black);
            for (int k = 0; k < 16; k++) gb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
            cab_disc(gb, D.at(0, -0.39 * R, Z1 * 2.2), D.r, D.u, 0.07 * R, rgb(0.42, 0.42, 0.41), 10);                                   // the pivot's bridge, a bright cross
            for (int k = 0; k < 2; k++) { V3 d = k ? D.r : D.u, t = k ? D.u : D.r, o = D.at(0, -0.39 * R, Z1 * 2.6); gb.quad(o - d * (0.15 * R) - t * (0.018 * R), o + d * (0.15 * R) - t * (0.018 * R), o + d * (0.15 * R) + t * (0.018 * R), o - d * (0.15 * R) + t * (0.018 * R), rgb(0.55, 0.55, 0.53)); }
            cab_screw(gb, D.at(0, -0.80 * R, Z1 * 2), D.r, D.u, 0.065 * R, rgb(0.42, 0.42, 0.41), 1.1, 8);                               // the zero adjuster
        }
        {   // the red hand that marks the limit (802 has it set a little under 600 A): ASSUMED where it stood in service
            double a = gauge_angle(0, 550); V3 d = D.u * m_cos(a) + D.r * m_sin(a), t = D.r * m_cos(a) - D.u * m_sin(a), o = piv + D.n * 0.0018;
            gb.quad(o + d * (0.34 * R) - t * 0.0006, o + d * (0.34 * R) + t * 0.0006, o + d * (ra + 0.01 * R) + t * 0.00025, o + d * (ra + 0.01 * R) - t * 0.00025, rgb(0.66, 0.10, 0.08));
        }
        GAUGE_LEN[0] = ra + 0.03 * R;
    } else if (speedo) {
        // the speedometer: white on black, 0 to 130 mph; long marks at the tens, a figure at each (the large ones at 20, 40, 60, 80, 100 and 130)
        const double r1 = 0.93 * R;
        for (int v = 0; v <= 130; v++) { bool ten = v % 10 == 0, five = v % 5 == 0; if (!five && v < 60) continue; tick(gauge_angle(1, v), ten ? 0.75 * R : five ? 0.83 * R : 0.875 * R, r1, ten ? 0.0010 : five ? 0.0006 : 0.00035, ten ? mark : scale(mark, five ? 0.9 : 0.62)); }
        for (int v = 0; v <= 130; v += 10) {
            bool big = v == 20 || v == 40 || v == 60 || v == 80 || v == 100 || v == 130;
            if (v == 0) label(gauge_angle(1, 0) + 9 * DEG, 0.60 * R, "0", 0.13 * R, 0.0009, fig);
            else if (big) label(gauge_angle(1, v), (v >= 100 ? 0.50 : 0.56) * R, cab_num(v, buf), 0.150 * R, 0.0013, fig, 0.74);
            else label(gauge_angle(1, v), 0.655 * R, cab_num(v, buf), 0.068 * R, 0.00045, scale(fig, 0.9));
        }
        words(0, 0.30 * R, "MPH", 0.062 * R, 0.0005, mark, 3.0);
        { const double rr = 0.072 * R; V3 c = D.at(0, -0.31 * R, Z1); for (int k = 0; k < 12; k++) { double a = 2 * PI * k / 12, b = 2 * PI * (k + 1) / 12; gb.quad(c + (D.r * m_cos(a) + D.u * m_sin(a)) * rr, c + (D.r * m_cos(b) + D.u * m_sin(b)) * rr, c + (D.r * m_cos(b) + D.u * m_sin(b)) * (rr * 0.82), c + (D.r * m_cos(a) + D.u * m_sin(a)) * (rr * 0.82), scale(fig, 0.8)); } }     // the maker's round mark, and his name either side
        cab_text(gb, D.at(-0.10 * R, -0.325 * R, Z1), D.r, D.u, "GENERAL", 0.030 * R, 0.00028, scale(mark, 0.7), 1); cab_text(gb, D.at(0.10 * R, -0.325 * R, Z1), D.r, D.u, "ELECTRIC", 0.030 * R, 0.00028, scale(mark, 0.7), -1);
        for (int k = 0; k < 2; k++) { double y = (-0.62 - 0.075 * k) * R, hw = (0.24 - 0.06 * k) * R; gb.quad(D.at(-hw, y, Z1), D.at(hw, y, Z1), D.at(hw, y + 0.012 * R, Z1), D.at(-hw, y + 0.012 * R, Z1), scale(mark, 0.32)); }      // the small print
        GAUGE_LEN[1] = 0.90 * R;
    } else {
        // an air gauge: 0 to 200 lb (the main reservoir's) or 0 to 160 (the duplex gauge's), a mark every 5, a figure at 10, 30, 50 ... and at the top of the scale
        const int top = kind == 2 ? 200 : 160; const double r1 = 0.93 * R;
        arc(-135 * DEG, 135 * DEG, r1 - 0.0003, r1 + 0.0003, ink, 36);
        for (int v = 0; v <= top; v += 5) { bool ten = v % 10 == 0; tick(gauge_angle(kind, v), ten ? 0.79 * R : 0.845 * R, r1, ten ? 0.0010 : 0.0006, ink); }
        for (int v = 10; v <= top; v += 20) { if (v > top - 25) v = top; label(gauge_angle(kind, v), 0.60 * R, cab_num(v, buf), 0.122 * R, 0.0010, ink); }
        words(0, 0.27 * R, "WESTINGHOUSE", 0.066 * R, 0.0005, ink); words(0, 0.155 * R, "AIR BRAKE COMPANY", 0.036 * R, 0.0003, ink);
        { const double q[3][2] = {{-0.15, -0.20}, {0.15, -0.20}, {0, -0.46}}; for (int k = 0; k < 3; k++) { V3 a = D.at(q[k][0] * R, q[k][1] * R, Z1), b = D.at(q[(k + 1) % 3][0] * R, q[(k + 1) % 3][1] * R, Z1), d = normalize(b - a), t = cross(D.n, d) * 0.0003; gb.quad(a - t, b - t, b + t, a + t, ink); } }      // the maker's triangle
        words(0, -0.29 * R, "W", 0.07 * R, 0.0004, ink);
        stud(-0.25 * R, 0, 0.045 * R); stud(0.25 * R, 0, 0.045 * R);
        if (kind == 2) words(0, -0.63 * R, "MAIN RES.", 0.05 * R, 0.0004, ink);
        else { words(0, -0.575 * R, "RED-CYLINDER", 0.042 * R, 0.00035, ink); words(0, -0.675 * R, "BLACK-BRAKE PIPE", 0.042 * R, 0.00035, ink); }
        GAUGE_LEN[kind] = 0.86 * R;
    }
    GAUGE_C[kind] = piv;
    {   // the glass, under the bezel's lip: all but clear, with the window's light caught across its upper left
        const CabFrame G = F.moved(0, 0, 0.0012); const Col gl = rgb(0.86, 0.92, 0.94, 0.045);
        cab_disc(gb, G.o, G.r, G.u, 0.79 * Rb, gl, 28, true);
        const int N = 10; u32 v0 = (u32)gb.v.n;
        for (int k = 0; k <= N; k++) {
            double t = (double)k / N, a = (108 + 62 * t) * DEG, al = 0.20 * m_sin(PI * t) * m_sin(PI * t); V3 d = G.r * m_cos(a) + G.u * m_sin(a);
            gb.vert(G.o + d * (0.50 * Rb) + G.n * 0.0002, G.n, rgb(1, 1, 1, 0)); gb.vert(G.o + d * (0.63 * Rb) + G.n * 0.0002, G.n, rgb(1, 1, 1, al)); gb.vert(G.o + d * (0.74 * Rb) + G.n * 0.0002, G.n, rgb(1, 1, 1, 0));
        }
        for (int k = 0; k < N; k++) for (int j = 0; j < 2; j++) { u32 a = v0 + 3 * (u32)k + (u32)j, b = a + 3; gb.tri(a, a + 1, b + 1, true); gb.tri(a, b + 1, b, true); }
    }
}
// A rotary snap switch on the black panel: a round cover in steps, and its winged knob turned as it was left.
// (parts: 1 the cover, 2 the knob, 3 both. The cab light's knob is drawn apart, as the switch stands: build_cab.)
static void cab_snap(MeshBuilder& mb, const CabFrame& F, double r, Col cover, Col knob, double turn, int parts = 3) {
    const double pr[][2] = {{r, 0}, {r, 0.008}, {0.965 * r, 0.011}, {0.87 * r, 0.012}, {0.855 * r, 0.0145}, {0.73 * r, 0.0155}, {0.715 * r, 0.018}, {0.59 * r, 0.019}, {0.57 * r, 0.0215}, {0.36 * r, 0.0225}, {0, 0.0225}};
    const Col cs[] = {scale(cover, 0.62), scale(cover, 0.92), scale(cover, 1.10), scale(cover, 1.0), scale(cover, 0.74), scale(cover, 1.08), scale(cover, 0.72), scale(cover, 1.06), scale(cover, 0.76), scale(cover, 1.0), scale(cover, 0.9)};
    if (parts & 1) cab_lathe(mb, F.o, F.r, F.u, F.n, pr, cs, 11, 24, 0.05);
    if (!(parts & 2)) return;
    const CabFrame K = F.turned(turn);
    cab_cyl(mb, K.at(0, 0, 0.022), K.at(0, 0, 0.034), 0.22 * r, 0.20 * r, scale(knob, 0.82), 10, false);
    double pt[24][2]; int n = cab_rrect(pt, -0.46 * r, -0.16 * r, 0.46 * r, 0.16 * r, 0.155 * r, 3);
    cab_slab(mb, K, pt, n, 0.032, 0.046, 0.004, knob, scale(knob, 1.06), scale(knob, 0.78), scale(knob, 0.60));
    { const double pr2[][2] = {{0.24 * r, 0.046}, {0.22 * r, 0.050}, {0, 0.051}}; const Col c2[] = {scale(knob, 0.86), knob, scale(knob, 1.04)}; cab_lathe(mb, K.o, K.r, K.u, K.n, pr2, c2, 3, 12); }
}
// a small plate with a word on it, under a switch
static void cab_tag(MeshBuilder& mb, const CabFrame& F, double w, const char* a, const char* b = nullptr) {
    const double h = b ? 0.021 : 0.012;
    cab_rbox(mb, F, -w / 2, w / 2, -h / 2, h / 2, 0, 0.0015, 0.004, 0.0005, rgb(0.03, 0.03, 0.035), 1.6, 1.0);
    const Col wt = rgb(0.80, 0.80, 0.76);
    if (b) { cab_text(mb, F.at(0, 0.0015, 0.0021), F.r, F.u, a, 0.006, 0.0007, wt); cab_text(mb, F.at(0, -0.0080, 0.0021), F.r, F.u, b, 0.006, 0.0007, wt); }
    else cab_text(mb, F.at(0, -0.003, 0.0021), F.r, F.u, a, 0.006, 0.0007, wt);
    for (int sd = -1; sd <= 1; sd += 2) cab_disc(mb, F.at(sd * (w / 2 - 0.004), 0, 0.0021), F.r, F.u, 0.0013, rgb(0.5, 0.5, 0.48), 6);
}
// The cab light (the owner, 29 December 2026: "cab light key/button including clicking physical button in electroliner cab"):
// the rotary snap switch lettered CAB LT. on the black board works, and the cab has its lamp. The switch's knob is two small
// meshes, as it stands with the light off and on (knob[0], knob[1]: a snap switch goes a quarter turn on at each click;
// ASSUMED which of the two positions is which, the photographs' being taken as off), and so is the lamp, out and lit
// (lamp[0], lamp[1]): a small bowl of frosted glass on a cream base on the ceiling, ahead of the hatch and to the left, over
// the controller. ASSUMED throughout: the photographs do not show where the cab's lamp is, or what it is. The simulator
// draws the one or the other of each, and after dark lights the whole cab by it when it is on (src/sim.cpp).
// The other controls that work (the owner, 29 December 2026: the SIGNAL button's buzzer, "add the gage lt. to work", "and
// fan toggle switch", "the physical switches"; "gage lights default to on, cab lights default to off"): the snap switch
// lettered GAGE LT. (its knob as the cab light's: the photographs' position taken as off, ASSUMED), the push button lettered
// SIGNAL (out, and pushed in 2.5 mm) and the toggle of the box lettered FAN on the post (down off, up on, ASSUMED: the
// photographs have it up). The fan's four blades are a mesh of their own about the shaft, turned by the simulator, and a
// thin dark disc stands for them at speed.
struct CabCtl { V3 c, plate; double r, plateR; };
static CabCtl CAB_CTL[CAB_CTLS + 1]; static V3 CAB_FAN[4];
bool train_cab_control(int which, V3& c, double& r, V3& plate, double& plateR) {
    if (which < 1 || which > CAB_CTLS) return false;
    const CabCtl& k = CAB_CTL[which]; c = k.c; r = k.r; plate = k.plate; plateR = k.plateR; return r > 0;
}
static V3 CAB_HANDLE[2][5];
void train_cab_handle(int which, V3& c, V3& r, V3& u, V3& n, V3& g) { const V3* h = CAB_HANDLE[which ? 1 : 0]; c = h[0]; r = h[1]; u = h[2]; n = h[3]; g = h[4]; }
void train_cab_fan(V3& c, V3& r, V3& u, V3& n) { c = CAB_FAN[0]; r = CAB_FAN[1]; u = CAB_FAN[2]; n = CAB_FAN[3]; }
static Mesh build_cab(TrainMeshes& M) {
    Mesh* dials = &M.dials; Mesh* knob = M.cabKnob; Mesh* lamp = M.cabLamp; Mesh* lit = &M.cabLit;
    MeshBuilder mb, gb;          // gb: the dials' faces and their glasses, lit from within after dark
    MeshBuilder kb[2], lb[2], nb;    // the cab light's switch knob and its lamp, each off and on; nb: the cab over again, as its own lamp lights it after dark
    MeshBuilder ca, bh;              // the controller's arm and the brake valve's handle, each about its own pivot
    MeshBuilder gk[2], sb[2], ft[2], fb, fz;      // the gauge light's knob, the signal's button, the fan's toggle, each off and on; the fan's blades, and their blur
    const NoseRoom R = nose_room(); const double mid = R.mid;
    const Col cream = rgb(0.80, 0.77, 0.65), creamHi = rgb(0.87, 0.84, 0.73), dark = rgb(0.10, 0.10, 0.11), black = rgb(0.045, 0.045, 0.05);
    const Col alu = rgb(0.72, 0.72, 0.71), white = rgb(0.90, 0.89, 0.84), floorc = rgb(0.17, 0.17, 0.17), rubber = rgb(0.06, 0.06, 0.06), brass = rgb(0.62, 0.50, 0.26), ink = rgb(0.06, 0.06, 0.06);
    const V3 room = {0.75, 2.3, 1.4 - mid}, up = {0, 1, 0};
    auto E = [&](double x, double y, double e) { return V3{x, y, e - mid}; };       // x to the right, y above the rail, e metres back from the nose
    auto K = [&](int k) { return CabCol{R.C(k, CAB_FLOOR), R.C(k, CAB_CEIL)}; };
    // ---- the room: walls, windows, floor, ceiling ----
    const CabPaint paint = {cream, cream, 0, 0.16}, flat = {cream, cream, 0, 0.08};
    const Col glass = rgb(0.72, 0.84, 0.86, 0.07), pglass = rgb(0.70, 0.84, 0.86, 0.12);
    {
        CabWindow w; w.lap = 0.04; w.r0 = CAB_ROW_W0; w.r1 = CAB_ROW_W1; w.reveal = cream; w.rubber = rubber; w.glass = glass; w.fillet = 0.035;
        for (int k = 0; k < 4; k++) w.g[k] = R.pc.g[k];
        cab_wall(mb, K(0), K(1), &R.wc, &w, 1, paint, room);
        for (int k = 0; k < 4; k++) w.g[k] = R.pr[0].g[k];
        cab_wall(mb, K(1), K(2), &R.wr[0], &w, 1, paint, room);
        cab_taper_glass(mid, 1, 1.32, 1.74, w.g); w.lap = 0.03; w.rubber = rgb(0.10, 0.12, 0.12);
        cab_wall(mb, K(2), K(3), &R.wt[0], &w, 1, paint, room);
        cab_wall(mb, K(3), K(4), nullptr, nullptr, 0, flat, room);
        w.lap = 0; w.r0 = CAB_ROW_G0; w.r1 = CAB_ROW_G1; w.rubber = scale(cream, 0.5); w.glass = pglass; w.fillet = 0.02;
        cab_part_glass(R.wd, E(R.wd.p.x, 0, 1.76), E(R.wd.p.x, 0, 1.44), w.g);
        cab_wall(mb, K(4), K(5), &R.wd, &w, 1, flat, room);
        { V3 j = R.C(5, 2.3), f = R.C(6, 2.3), d = normalize(f - j); cab_part_glass(R.wp, j + d * 0.13, j + d * (length(f - j) - 0.06), w.g); }
        cab_wall(mb, K(5), K(6), &R.wp, &w, 1, flat, room);
        cab_wall(mb, K(6), K(0), nullptr, nullptr, 0, flat, room);
        V3 fl[7], cl[7], eye = E(0.62, CAB_FLOOR, 1.18);
        for (int k = 0; k < 7; k++) { fl[k] = R.C(k, CAB_FLOOR); cl[k] = R.C(k, CAB_CEIL); }
        cab_deck(mb, fl, 7, eye, true, floorc, 0.62); eye.y = CAB_CEIL; cab_deck(mb, cl, 7, eye, false, scale(cream, 0.74), 0.84);
    }
    // The walls' own frames: a place on the wall inside the motorman's pane (A: s metres along from the post, at height y,
    // `off` clear of the lining) and on the wall inside the taper (B: t metres back from where the two walls meet).
    // The post leans in the plane of the motorman's wall, as the panes' edges do, so a given s is further right the higher it is.
    const V3 an = R.wr[0].n, au = normalize(up - an * an.y), ar = cross(au, an), bn = R.wt[0].n, br = cross(up, bn), cn = R.wc.n, cu = normalize(up - cn * cn.y), cr = cross(cu, cn);
    auto A = [&](double s, double y, double off = 0) { return R.C(1, y) + ar * s + an * off; };
    auto B = [&](double t, double y, double off = 0) { return R.C(2, 2.3) + br * t + up * (y - 2.3) + bn * off; };      // (t from where they meet at the height 2.3 m: that line leans, and the taper's wall stands upright)
    auto C = [&](double s, double y, double off = 0) { return R.C(1, y) - cr * s + cn * off; };       // the wall inside the centre pane: s metres to the left of the post
    const CabFrame FB = {B(0, CAB_FLOOR), br, up, bn};
    auto seam = [&](V3 a, V3 b, V3 n, double w = 0.003) { V3 t = normalize(cross(n, b - a)) * (w / 2), o = n * 0.0007; mb.quad(a - t + o, b - t + o, b + t + o, a + t + o, scale(cream, 0.50)); };
    auto screws = [&](V3 a, V3 b, int n, V3 nrm, Col c) { V3 ax = normalize(b - a), ay = cross(nrm, ax); for (int k = 0; k < n; k++) cab_screw(mb, a + (b - a) * ((k + 0.5) / n), ax, ay, 0.0045, c, 0.7 * k); };

    // ---- over the windscreen: the gauge board ----
    // A plate with rounded corners, 0.375 m wide at its top and 0.41 m high (2.0 and 2.2 times the ammeter's bezel on the
    // photographs), on a shallow housing against the header. ASSUMED: the housing is turned 17 degrees toward the seat and
    // tipped 13 degrees down, so that the dials can be read from where the motorman sits in this model (the photographs,
    // taken from the cab's doorway, do not show how it stands to the wall).
    {
        const double YAW = 17 * PI / 180, TIP = 13 * PI / 180;
        V3 n1 = an * m_cos(YAW) + ar * m_sin(YAW), gr = ar * m_cos(YAW) - an * m_sin(YAW), gn = n1 * m_cos(TIP) - au * m_sin(TIP), gu = au * m_cos(TIP) + n1 * m_sin(TIP);
        const double off = 0.016 + 0.1875 * m_sin(YAW) + 0.205 * m_sin(TIP) * m_cos(YAW);
        const CabFrame G = {A(0.2125, 2.872, off), gr, gu, gn};
        GAUGE_R = gr; GAUGE_U = gu; GAUGE_O = G.o; GAUGE_N = gn;
        const double corner[4][2] = {{-0.1875, -0.205}, {0.160, -0.190}, {0.1875, 0.205}, {-0.1875, 0.205}}, rad[4] = {0.045, 0.05, 0.06, 0.045};
        const double inner[4][2] = {{-0.1795, -0.197}, {0.153, -0.182}, {0.1795, 0.197}, {-0.1795, 0.197}}, rad2[4] = {0.037, 0.042, 0.052, 0.037};
        double pt[40][2], pi[40][2]; int n = cab_round4(pt, corner, rad, 5), ni = cab_round4(pi, inner, rad2, 5);
        const double gauge[4][3] = {{-0.0865, 0.098, 0.092}, {0.0975, 0.098, 0.089}, {-0.0925, -0.099, 0.0775}, {0.0865, -0.088, 0.0775}};      // ammeter, speedometer, main reservoir, duplex: centre and bezel radius
        double hole[4][3]; for (int k = 0; k < 4; k++) { hole[k][0] = gauge[k][0]; hole[k][1] = gauge[k][1]; hole[k][2] = gauge[k][2] * 0.90; }
        const Col board = rgb(0.71, 0.67, 0.54);
        cab_plate_holes(mb, G, pt, n, hole, 0.007, -0.004, board);
        cab_slab(mb, G, pt, n, -0.004, 0, 0.0012, board, scale(board, 1.12), scale(board, 0.78), scale(board, 0.6), false);          // the plate's edge
        cab_slab(mb, G.moved(0, 0, -0.004), pi, ni, 0, 0, 0, board, board, scale(board, 0.50), scale(board, 0.30), false, &R.wr[0]);   // the housing behind it, in the plate's shadow
        const double sc[8][2] = {{-0.172, 0.190}, {0.006, 0.193}, {0.168, 0.176}, {-0.178, 0.0}, {0.172, -0.004}, {-0.166, -0.188}, {0.0, -0.186}, {0.140, -0.174}};
        for (int k = 0; k < 8; k++) cab_screw(mb, G.at(sc[k][0], sc[k][1]), G.r, G.u, 0.0058, scale(board, 0.94), 0.9 * k, 8);
        for (int k = 0; k < 4; k++) cab_gauge(mb, gb, G.moved(gauge[k][0], gauge[k][1]), k, gauge[k][2]);
        {   // the train telephone's box stands on the board's housing (801 has it): black, with its yellow label
            const CabFrame T = G.moved(-0.030, 0.213, -0.004);
            cab_rbox(mb, T, 0, 0.234, 0, 0.190, 0, 0.085, 0.014, 0.004, rgb(0.07, 0.07, 0.075), 0.75, 0.42, &R.wr[0]);
            cab_rbox(mb, T, 0.028, 0.214, 0.013, 0.177, 0.085, 0.0865, 0.004, 0.0004, rgb(0.80, 0.66, 0.14), 0.8, 0.8);
            const CabFrame TL = T.moved(0.121, 0, 0.0873);
            cab_text(mb, TL.at(0, 0.141), T.r, T.u, "TRANPHONE", 0.016, 0.0021, ink); cab_text(mb, TL.at(0, 0.105), T.r, T.u, "600 VOLTS", 0.016, 0.0021, ink);
            mb.quad(TL.at(-0.090, 0.065), TL.at(0.090, 0.065), TL.at(0.090, 0.089), TL.at(-0.090, 0.089), rgb(0.86, 0.85, 0.80));
            cab_text(mb, TL.at(0, 0.0735, 0.0003), T.r, T.u, "PULL HEAT AND LIGHT BUS SWITCH", 0.0068, 0.0008, ink, 0, 1.1);
            cab_text(mb, TL.at(0, 0.031), T.r, T.u, "BEFORE OPENING COVER", 0.0105, 0.0013, ink, 0, 1.1);
        }
        cab_shade(mb, CabFrame{A(0.2125, 2.872), ar, au, an}, -0.20, 0.20, -0.23, 0.42, 0.10, 0.30);
        // the air gauges' pipes and the speedometer's cable come out under the board, run along over the window and down the post
        const double px[3] = {-0.105, 0.03, 0.085};
        for (int k = 0; k < 3; k++) {
            V3 top = G.at(px[k], -0.150, -0.030), low = G.at(px[k], -0.232, -0.030); double yl = 2.622 + 0.019 * k, sl = 0.052 + 0.017 * k;
            cab_cyl(mb, top, low, 0.0075, 0.0075, k == 2 ? rgb(0.20, 0.20, 0.20) : cream, 8, false);
            cab_cyl(mb, G.at(px[k], -0.212, -0.030), G.at(px[k], -0.228, -0.030), 0.011, 0.011, k == 2 ? dark : scale(brass, 1.0), 6, true);      // the union
            const V3 path[5] = {low, A(0.2125 + px[k], yl, 0.018), A(sl, yl, 0.018), A(sl, 2.05, 0.018), A(sl, 1.80, 0.018)};
            cab_pipe(mb, path, 5, 0.0075, 0.03, k == 2 ? rgb(0.20, 0.20, 0.20) : cream, 6);
        }
    }
    // The conduit along the header, with its fitting, and its branch down behind the board; then on to the fuses.
    {
        const double yc = 3.215;
        const V3 path[5] = {C(0.42, yc, 0.035), C(0.0, yc, 0.035) + cn * 0.004, A(0.03, yc, 0.035), A(0.50, yc, 0.035), A(0.56, yc, 0.035)};
        cab_pipe(mb, path, 5, 0.021, 0.05, cream, 10);
        const CabFrame L = {A(0.105, yc, 0.012), ar, au, an};
        double pt[24][2]; int n = cab_rrect(pt, -0.068, -0.026, 0.068, 0.026, 0.0255, 4);
        cab_slab(mb, L, pt, n, 0, 0.050, 0.004, cream, creamHi, scale(cream, 0.8), scale(cream, 0.5));
        cab_screw(mb, L.at(-0.048, 0, 0.050), L.r, L.u, 0.0045, scale(cream, 0.9), 0.4); cab_screw(mb, L.at(0.048, 0, 0.050), L.r, L.u, 0.0045, scale(cream, 0.9), 1.9);
        cab_cyl(mb, L.at(0.0, -0.02, 0.024), A(0.105, 3.03, 0.036), 0.017, 0.017, cream, 10, false);                             // down behind the board
    }
    // The notice in its red frame, beside the board (802's has it).
    {
        const CabFrame N = {A(0.366, 2.690, 0), ar, au, an};
        cab_shade(mb, N, 0, 0.150, 0, 0.158, 0.03, 0.22);
        cab_rbox(mb, N, 0, 0.150, 0, 0.158, 0, 0.011, 0.004, 0.002, rgb(0.60, 0.11, 0.09), 0.8, 0.6);
        cab_rbox(mb, N, 0.020, 0.130, 0.020, 0.138, 0.011, 0.0118, 0.002, 0.0003, rgb(0.80, 0.70, 0.50), 0.9, 0.9);
        mb.quad(N.at(0.045, 0.118, 0.0121), N.at(0.105, 0.118, 0.0121), N.at(0.105, 0.1215, 0.0121), N.at(0.045, 0.1215, 0.0121), rgb(0.30, 0.25, 0.18));
        for (int k = 0; k < 8; k++) { double y = 0.105 - 0.0095 * k, x1 = k == 3 || k == 7 ? 0.085 : 0.122; mb.quad(N.at(0.028, y, 0.0121), N.at(x1, y, 0.0121), N.at(x1, y + 0.002, 0.0121), N.at(0.028, y + 0.002, 0.0121), rgb(0.42, 0.35, 0.26)); }
    }
    // ---- beside it, and standing out over the corner panel: the black board of fuses and switches (as 801 has it, its covers
    // on). It faces as the gauge board's wall does, as the photographs show the two side by side; where the corner panel's wall
    // turns in behind it, it stands that much clear (13 cm) (in the cars the two walls are nearer one plane than the model's nose has them).
    {
        const CabFrame S = {A(0.522, 2.615, 0.135), ar, au, an};
        cab_shade(mb, CabFrame{A(0.522, 2.615), ar, au, an}, 0, 0.20, -0.02, 0.66, 0.09, 0.34);
        const Col bk = rgb(0.055, 0.055, 0.06), gold = rgb(0.74, 0.62, 0.34), porcelain = rgb(0.86, 0.84, 0.76), bronze = rgb(0.42, 0.34, 0.24);
        cab_rbox(mb, S, 0, 0.347, 0, 0.640, -0.004, 0.020, 0.004, 0.002, bk, 0.8, 0.45, &R.wr[0], &R.wt[0]);
        cab_rbox(mb, S, 0.002, 0.345, 0.002, 0.262, 0.020, 0.026, 0.004, 0.0015, rgb(0.045, 0.045, 0.055), 0.9, 0.8);
        const CabFrame P = S.moved(0, 0, 0.026);
        const double cs4[4][2] = {{0.012, 0.012}, {0.335, 0.012}, {0.012, 0.250}, {0.335, 0.250}};
        for (int k = 0; k < 4; k++) cab_screw(mb, P.at(cs4[k][0], cs4[k][1]), P.r, P.u, 0.0045, rgb(0.5, 0.5, 0.48), 0.8 * k);
        // five rotary snap switches (blower, heater and blower, cab light; gauge light, headlight dimmer) and the signal's push button
        const double sw[5][5] = {{0.058, 0.186, 0.0545, 0, 0.35}, {0.173, 0.186, 0.0545, 1, 1.75}, {0.289, 0.186, 0.0545, 1, 1.45}, {0.072, 0.062, 0.052, 1, 2.2}, {0.272, 0.060, 0.057, 1, 0.25}};
        for (int k = 0; k < 5; k++) cab_snap(mb, P.moved(sw[k][0], sw[k][1]), sw[k][2], sw[k][3] ? bronze : porcelain, k == 3 ? rgb(0.09, 0.09, 0.09) : porcelain, sw[k][4], k == 2 || k == 3 ? 1 : 3);
        for (int on = 0; on < 2; on++) cab_snap(kb[on], P.moved(sw[2][0], sw[2][1]), sw[2][2], bronze, porcelain, sw[2][4] - on * PI / 2, 2);      // the cab light's knob: off as it was drawn, on a quarter turn clockwise
        for (int on = 0; on < 2; on++) cab_snap(gk[on], P.moved(sw[3][0], sw[3][1]), sw[3][2], bronze, rgb(0.09, 0.09, 0.09), sw[3][4] - on * PI / 2, 2);      // the gauge light's knob, likewise
        CAB_CTL[CAB_CTL_LIGHT] = {P.at(sw[2][0], sw[2][1], 0.03), P.at(0.289, 0.122, 0.002), sw[2][2] * 1.1, 0.022};      // (the plates: cab_tag, below)
        CAB_CTL[CAB_CTL_GAUGE] = {P.at(sw[3][0], sw[3][1], 0.03), P.at(0.072, 0.0035, 0.002), sw[3][2] * 1.1, 0.022};
        CAB_CTL[CAB_CTL_SIGNAL] = {P.at(0.172, 0.062, 0.010), P.at(0.172, 0.012, 0.002), 0.030, 0.020};
        { double pt[24][2]; int n = cab_rrect(pt, -0.0195, -0.040, 0.0195, 0.040, 0.019, 4); cab_slab(mb, P.moved(0.172, 0.062), pt, n, 0, 0.006, 0.002, rgb(0.07, 0.07, 0.075), rgb(0.16, 0.16, 0.17), rgb(0.05, 0.05, 0.05), rgb(0.03, 0.03, 0.03));
          const double pr[][2] = {{0.011, 0.006}, {0.010, 0.009}, {0.0075, 0.009}, {0.0075, 0.0085}}; const Col cs[] = {rgb(0.10, 0.10, 0.10), rgb(0.14, 0.14, 0.14), rgb(0.03, 0.03, 0.03), rgb(0.02, 0.02, 0.02)}; cab_lathe(mb, P.at(0.172, 0.062), P.r, P.u, P.n, pr, cs, 4, 12);      // the collar; the button in it, out and pushed in
          for (int on = 0; on < 2; on++) { const double in = on ? 0.0025 : 0; const double pb[][2] = {{0.0075, 0.0085}, {0.0068, 0.012 - in}, {0, 0.0128 - in}}; const Col cb[] = {rgb(0.03, 0.03, 0.03), rgb(0.10, 0.10, 0.10), rgb(0.13, 0.13, 0.13)}; cab_lathe(sb[on], P.at(0.172, 0.062), P.r, P.u, P.n, pb, cb, 3, 12); } }
        cab_tag(mb, P.moved(0.058, 0.122), 0.050, "BLOWER"); cab_tag(mb, P.moved(0.173, 0.117), 0.050, "HEATER &", "BLOWER"); cab_tag(mb, P.moved(0.289, 0.122), 0.050, "CAB LT.");
        cab_tag(mb, P.moved(0.072, 0.0035), 0.052, "GAGE LT."); cab_tag(mb, P.moved(0.172, 0.012), 0.046, "SIGNAL"); cab_tag(mb, P.moved(0.272, -0.0055), 0.074, "HDLT. DIMMER");
        // the signal's buzzer in its cast box; the box of small fuses; the cab heater's fuse box; lettered as the photographs show
        cab_rbox(mb, S, 0.014, 0.137, 0.282, 0.398, 0.020, 0.062, 0.014, 0.004, rgb(0.075, 0.075, 0.08), 0.75, 0.5);
        cab_rbox(mb, S, 0.026, 0.125, 0.294, 0.386, 0.062, 0.066, 0.010, 0.002, rgb(0.085, 0.085, 0.09), 0.8, 0.7); cab_screw(mb, S.at(0.0755, 0.322, 0.066), S.r, S.u, 0.004, rgb(0.22, 0.22, 0.22), 0.3);
        cab_rbox(mb, S, 0.164, 0.345, 0.268, 0.424, 0.020, 0.074, 0.005, 0.003, bk, 0.75, 0.5);
        { const CabFrame Q = S.moved(0.2545, 0, 0.0746); cab_text(mb, Q.at(0.012, 0.386), S.r, S.u, "5 AMP.", 0.0135, 0.0018, gold); cab_text(mb, Q.at(0, 0.354), S.r, S.u, "CAB HEATER", 0.0135, 0.0018, gold);
          cab_text(mb, Q.at(0, 0.319), S.r, S.u, "3 AMP. INST. LIGHT", 0.0115, 0.0015, gold, 0, 1.0); cab_text(mb, Q.at(0, 0.286), S.r, S.u, "3 AMP. CAB LIGHT", 0.0115, 0.0015, gold, 0, 1.0); }
        cab_rbox(mb, S, -0.006, 0.350, 0.444, 0.548, 0.020, 0.096, 0.005, 0.003, bk, 0.75, 0.5);
        { const CabFrame Q = S.moved(0.172, 0, 0.0966); cab_text(mb, Q.at(-0.012, 0.506), S.r, S.u, "CAB HEATER FUSE", 0.017, 0.0022, gold); cab_text(mb, Q.at(-0.058, 0.468), S.r, S.u, "10 AMP.", 0.017, 0.0022, gold); cab_text(mb, Q.at(0.072, 0.468), S.r, S.u, "600 VOLT.", 0.017, 0.0022, gold); }
        for (int k = 0; k < 3; k++) { const double q[3][2] = {{0.004, 0.524}, {0.338, 0.468}, {0.178, 0.412}}; cab_cyl(mb, S.at(q[k][0], q[k][1], 0.060), S.at(q[k][0], q[k][1], k == 2 ? 0.080 : 0.102), 0.004, 0.004, rgb(0.20, 0.20, 0.20), 6); mb.quad(S.at(q[k][0] - 0.014, q[k][1] - 0.003, k == 2 ? 0.0795 : 0.1015), S.at(q[k][0] + 0.014, q[k][1] - 0.003, k == 2 ? 0.0795 : 0.1015), S.at(q[k][0] + 0.014, q[k][1] + 0.003, k == 2 ? 0.0795 : 0.1015), S.at(q[k][0] - 0.014, q[k][1] + 0.003, k == 2 ? 0.0795 : 0.1015), rgb(0.24, 0.24, 0.24)); }     // the covers' wing latches
        // the long fuse in its clips at the top
        for (int sd = -1; sd <= 1; sd += 2) { cab_rbox(mb, S.moved(0.186 + sd * 0.128, 0.598), -0.012, 0.012, -0.022, 0.022, 0.020, 0.064, 0.004, 0.002, rgb(0.07, 0.07, 0.07), 0.8, 0.6); cab_cyl(mb, S.at(0.186 + sd * 0.098, 0.598, 0.046), S.at(0.186 + sd * 0.122, 0.598, 0.046), 0.0142, 0.0142, brass, 10); }
        cab_cyl(mb, S.at(0.186 - 0.099, 0.598, 0.046), S.at(0.186 + 0.099, 0.598, 0.046), 0.0125, 0.0125, rgb(0.22, 0.20, 0.52), 12, false);
        // a second fuse upright on the wall beside the board, and the conduit fittings under it
        cab_cyl(mb, A(0.468, 2.890, 0.022), A(0.468, 3.045, 0.022), 0.011, 0.011, rgb(0.07, 0.07, 0.07), 8, false);
        for (int k = 0; k < 2; k++) { double y = k ? 3.045 : 2.872; cab_cyl(mb, A(0.468, y, 0.022), A(0.468, y + 0.018, 0.022), 0.0125, 0.0125, brass, 8); cab_rbox(mb, CabFrame{A(0.468, y + 0.009, 0), ar, au, an}, -0.016, 0.016, -0.012, 0.012, 0, 0.012, 0.003, 0.001, cream); }
        cab_rbox(mb, S, 0.020, 0.075, -0.050, -0.002, -0.10, -0.045, 0.006, 0.003, cream, 0.8, 0.5, &R.wr[0]); cab_rbox(mb, S, 0.090, 0.140, -0.050, -0.002, -0.10, -0.045, 0.006, 0.003, cream, 0.8, 0.5, &R.wr[0]);
        const V3 path[2] = {A(0.11, 2.598, 0.016), A(0.54, 2.598, 0.016)};
        cab_pipe(mb, path, 2, 0.011, 0.03, cream, 8);
    }
    // ---- the post between the panes: the boxes of the fan's switch and the markers', and a small meter on a bracket ----
    {
        V3 pn = normalize(V3{an.x + cn.x, 0, an.z + cn.z}), prr = cross(up, pn);
        for (int k = 0; k < 2; k++) {
            const double y = k ? 2.410 : 2.608; const CabFrame Bx = {R.C(1, y) + pn * 0.012, prr, up, pn};
            cab_rbox(mb, Bx, -0.060, 0.060, -0.060, 0.060, -0.02, 0.052, 0.012, 0.004, creamHi, 0.82, 0.55);
            cab_rbox(mb, Bx, -0.046, 0.046, -0.046, 0.046, 0.052, 0.056, 0.008, 0.002, cream, 0.85, 0.8);
            cab_text(mb, Bx.at(k ? 0 : -0.008, 0.017, 0.0566), Bx.r, Bx.u, k ? "MARKERS" : "FAN", k ? 0.0105 : 0.015, k ? 0.0015 : 0.0021, ink);
            if (!k) cab_disc(mb, Bx.at(0.030, 0.0245, 0.0566), Bx.r, Bx.u, 0.0055, rgb(0.40, 0.42, 0.30), 8);
            cab_rbox(mb, Bx, -0.012, 0.012, -0.024, -0.004, 0.056, 0.058, 0.002, 0.0005, alu, 0.8, 0.7);                           // the toggle's plate, and the toggle
            if (k) cab_cyl(mb, Bx.at(0, -0.014, 0.058), Bx.at(-0.006, -0.020, 0.074), 0.0035, 0.0028, rgb(0.80, 0.80, 0.78), 6);
            else {      // the fan's: down (off) and up (on, as the photographs have it)
                for (int on = 0; on < 2; on++) cab_cyl(ft[on], Bx.at(0, -0.014, 0.058), Bx.at(-0.006, on ? -0.008 : -0.020, 0.074), 0.0035, 0.0028, rgb(0.80, 0.80, 0.78), 6);
                CAB_CTL[CAB_CTL_FAN] = {Bx.at(0, -0.014, 0.066), Bx.at(0, 0.017, 0.0566), 0.026, 0.030};
            }
        }
        const CabFrame M = {A(0.150, 2.215, 0.055), ar, au, an};
        cab_rbox(mb, M, -0.045, 0.045, -0.040, 0.040, -0.030, 0.012, 0.008, 0.003, creamHi, 0.82, 0.6);
        cab_rbox(mb, M, -0.034, 0.034, -0.020, 0.028, 0.012, 0.0128, 0.004, 0.0003, white, 0.9, 0.9);
        for (int k = 0; k < 9; k++) { double a = (-40 + 10 * k) * PI / 180; V3 o = M.at(0, -0.022, 0.0132), d = M.u * m_cos(a) + M.r * m_sin(a), t = M.r * m_cos(a) - M.u * m_sin(a); mb.quad(o + d * 0.036 - t * 0.0004, o + d * 0.036 + t * 0.0004, o + d * 0.041 + t * 0.0004, o + d * 0.041 - t * 0.0004, ink); }
        { V3 o = M.at(0, -0.022, 0.0135), d = M.u * m_cos(0.35) + M.r * m_sin(0.35), t = M.r * m_cos(0.35) - M.u * m_sin(0.35); mb.quad(o - t * 0.0005, o + t * 0.0005, o + d * 0.040 + t * 0.0003, o + d * 0.040 - t * 0.0003, ink); }
        mb.quad(M.at(-0.150, -0.012, -0.052), M.at(-0.045, -0.012, -0.024), M.at(-0.045, 0.014, -0.024), M.at(-0.150, 0.014, -0.052), scale(cream, 0.9));      // its strap from the post
    }
    // ---- the corner panel: its batten and screws, the stencilled lettering, the grab handle on the door's post ----
    // (The panel is 0.33 m wide at the height of the windows; the lettering's sizes are in proportion to it as the photographs show.)
    {
        seam(B(0.325, CAB_FLOOR + 0.02, 0), B(0.325, 2.60, 0), bn, 0.004); seam(B(0.288, CAB_FLOOR + 0.02, 0), B(0.288, 2.60, 0), bn);
        screws(B(0.3065, 1.36, 0.0005), B(0.3065, 2.58, 0.0005), 9, bn, scale(cream, 0.90)); screws(B(0.276, 1.40, 0.0005), B(0.276, 2.58, 0.0005), 7, bn, scale(cream, 0.90));
        seam(B(0.066, 2.602, 0), B(0.325, 2.602, 0), bn, 0.004);
        const CabFrame T = {B(0.150, 0, 0.0008), br, up, bn}; const double th = 0.125;
        cab_text(mb, T.at(0.012, 2.462), T.r, T.u, "802", 0.056, th * 0.056, ink); cab_text(mb, T.at(0.006, 2.378), T.r, T.u, "A1-CAR", 0.056, th * 0.056, ink, 0, 1.1, 0.9);
        cab_text(mb, T.at(-0.082, 2.318), T.r, T.u, "N", 0.036, th * 0.036, ink, -1); cab_text(mb, T.at(-0.054, 2.333), T.r, T.u, "O", 0.019, 0.0032, ink, -1); mb.quad(T.at(-0.055, 2.3255), T.at(-0.039, 2.3255), T.at(-0.039, 2.3285), T.at(-0.055, 2.3285), ink);
        cab_text(mb, T.at(-0.031, 2.318), T.r, T.u, "2-END", 0.036, th * 0.036, ink, -1);
        cab_text(mb, T.at(-0.012, 2.222), T.r, T.u, "OPEN", 0.018, 0.0026, ink); cab_text(mb, T.at(-0.012, 2.198), T.r, T.u, "TRIP COCK", 0.018, 0.0026, ink); cab_text(mb, T.at(-0.012, 2.174), T.r, T.u, "SLOWLY", 0.018, 0.0026, ink);
        cab_text(mb, T.at(-0.02, 2.118), T.r, T.u, "DO NOT SPIT", 0.025, 0.0033, ink, 0, 1.6); cab_text(mb, T.at(-0.02, 2.072), T.r, T.u, "IN CAB", 0.025, 0.0033, ink, 0, 1.6);
        const V3 h[4] = {B(0.3065, 1.58, 0), B(0.3065, 1.58, 0.045), B(0.3065, 1.88, 0.045), B(0.3065, 1.88, 0)};
        cab_pipe(mb, h, 4, 0.010, 0.022, creamHi, 8);
    }
    // ---- the motorman's door: its outline in the lining, the sill and the strap of its drop window, its handle ----
    {
        const double t0 = 0.335, t1 = 0.995;
        seam(B(t0, CAB_FLOOR + 0.03, 0), B(t0, 2.97, 0), bn, 0.006); seam(B(t1, CAB_FLOOR + 0.03, 0), B(t1, 2.97, 0), bn, 0.006); seam(B(t0, 2.97, 0), B(t1, 2.97, 0), bn, 0.006); seam(B(t0, CAB_FLOOR + 0.03, 0), B(t1, CAB_FLOOR + 0.03, 0), bn, 0.006);
        for (int k = 0; k < 2; k++) { double y0 = k ? 1.66 : 1.36, y1 = k ? 1.92 : 1.60; seam(B(t0 + 0.06, y0, 0), B(t1 - 0.06, y0, 0), bn); seam(B(t0 + 0.06, y1, 0), B(t1 - 0.06, y1, 0), bn); seam(B(t0 + 0.06, y0, 0), B(t0 + 0.06, y1, 0), bn); seam(B(t1 - 0.06, y0, 0), B(t1 - 0.06, y1, 0), bn); }
        cab_rbox(mb, FB.moved(0, 1.985 - CAB_FLOOR), t0 + 0.09, t1 - 0.12, 0, 0.022, 0, 0.022, 0.004, 0.003, alu, 0.8, 0.55);            // the sill of the drop sash
        mb.quad(B(0.635, 1.74, 0.004), B(0.665, 1.74, 0.004), B(0.665, 1.985, 0.004), B(0.635, 1.985, 0.004), rgb(0.33, 0.22, 0.13)); cab_rbox(mb, FB.moved(0.65, 1.735 - CAB_FLOOR), -0.02, 0.02, -0.012, 0.012, 0.004, 0.012, 0.003, 0.001, rgb(0.33, 0.22, 0.13));     // the strap it is lifted by
        cab_rbox(mb, FB.moved(t1 - 0.075, 1.90 - CAB_FLOOR), -0.016, 0.016, -0.045, 0.045, 0, 0.007, 0.004, 0.002, alu); cab_cyl(mb, B(t1 - 0.075, 1.90, 0.007), B(t1 - 0.075, 1.90, 0.040), 0.007, 0.007, alu, 8); cab_cyl(mb, B(t1 - 0.075, 1.90, 0.036), B(t1 - 0.15, 1.895, 0.036), 0.0065, 0.0055, alu, 8);     // the latch
    }
    // ---- panels' joints elsewhere: screws round the windscreen's openings, the ceiling's hatch, the partitions, the worn floor ----
    {
        for (int w = 0; w < 2; w++) {
            const CabWall& wl = w ? R.wr[0] : R.wc; const V3* g = w ? R.pr[0].g : R.pc.g; V3 al = normalize(g[1] - g[0]), in[4];
            const CabCol c0 = cab_col(cab_onto(wl, g[0] + al * 0.04), cab_onto(wl, g[3] + al * 0.04)), c1 = cab_col(cab_onto(wl, g[1] - al * 0.04), cab_onto(wl, g[2] - al * 0.04));
            in[0] = cab_at(c0, CAB_YS[CAB_ROW_W0]); in[1] = cab_at(c1, CAB_YS[CAB_ROW_W0]); in[2] = cab_at(c1, CAB_YS[CAB_ROW_W1]); in[3] = cab_at(c0, CAB_YS[CAB_ROW_W1]);
            const V3 ctr = (in[0] + in[1] + in[2] + in[3]) * 0.25;
            for (int e = 0; e < 4; e++) {
                V3 a = in[e], b = in[(e + 1) % 4], d = normalize(b - a), o = normalize(cross(wl.n, d)); if (dot(o, ctr - a) > 0) o = o * -1.0;
                if (e == 2 && w == 1) continue;                                      // (the conduit runs along over the motorman's pane)
                const int n = e & 1 ? 3 : 5; screws(a + d * 0.05 + o * 0.022 + wl.n * 0.0005, b - d * 0.05 + o * 0.022 + wl.n * 0.0005, n, wl.n, scale(cream, 0.88));
            }
        }
        seam(C(0.02, 1.62, 0), C(0.70, 1.62, 0), cn); seam(A(0.02, 1.62, 0), A(0.70, 1.62, 0), an);
        cab_shade(mb, CabFrame{E(0.72, CAB_FLOOR, 1.30), V3{1, 0, 0}, V3{0, 0, -1}, up}, -0.16, 0.16, -0.18, 0.14, 0.10, -0.10);          // the floor worn pale before the seat
        const V3 dn = {0, -1, 0}; const double q[4][2] = {{0.42, 1.10}, {1.02, 1.10}, {1.02, 1.72}, {0.42, 1.72}};
        for (int k = 0; k < 4; k++) seam(E(q[k][0], CAB_CEIL, q[k][1]), E(q[(k + 1) % 4][0], CAB_CEIL, q[(k + 1) % 4][1]), dn, 0.005);
        for (int k = 0; k < 4; k++) cab_screw(mb, E(q[k][0] + (k == 0 || k == 3 ? 0.03 : -0.03), CAB_CEIL - 0.0005, q[k][1] + (k < 2 ? 0.03 : -0.03)), V3{1, 0, 0}, V3{0, 0, -1}, 0.005, scale(cream, 0.66), 0.5 * k);
        { const double zb = R.wb.p.z + mid; const V3 bnn = R.wb.n;
          seam(E(0.30, 2.22, zb), E(1.26, 2.22, zb), bnn); seam(E(0.78, CAB_FLOOR + 0.02, zb), E(0.78, 2.22, zb), bnn); seam(E(0.78, 2.22, zb), E(0.78, CAB_CEIL - 0.02, zb), bnn);
          screws(E(0.32, 2.245, zb - 0.0005), E(1.24, 2.245, zb - 0.0005), 6, bnn, scale(cream, 0.9)); screws(E(0.32, 2.195, zb - 0.0005), E(1.24, 2.195, zb - 0.0005), 6, bnn, scale(cream, 0.9));
          cab_rbox(mb, CabFrame{E(1.05, 2.92, zb), V3{-1, 0, 0}, up, bnn}, -0.022, 0.022, -0.03, 0.03, 0, 0.005, 0.004, 0.002, alu); cab_cyl(mb, E(1.05, 2.915, zb - 0.005), E(1.05, 2.905, zb - 0.055), 0.006, 0.006, alu, 8); cab_cyl(mb, E(1.05, 2.905, zb - 0.052), E(1.05, 2.945, zb - 0.062), 0.006, 0.007, alu, 8); }       // a coat hook (ASSUMED)
        // the compartment's door in the partition along the aisle: its outline and handle
        const double x = R.wd.p.x; const V3 dn2 = R.wd.n;
        seam(E(x, CAB_FLOOR + 0.02, 1.855), E(x, 3.14, 1.855), dn2, 0.006); seam(E(x, CAB_FLOOR + 0.02, 1.345), E(x, 3.14, 1.345), dn2, 0.006); seam(E(x, 3.14, 1.345), E(x, 3.14, 1.855), dn2, 0.006);
        cab_rbox(mb, CabFrame{E(x, 2.20, 1.42), V3{0, 0, -1}, up, dn2}, -0.02, 0.02, -0.05, 0.05, 0, 0.006, 0.004, 0.002, alu); cab_cyl(mb, E(x + 0.006, 2.21, 1.42), E(x + 0.04, 2.21, 1.42), 0.008, 0.008, alu, 8); cab_cyl(mb, E(x + 0.036, 2.21, 1.42), E(x + 0.036, 2.21, 1.51), 0.007, 0.006, alu, 8);
    }
    // ---- under the windows: the sill, the heater's duct, the controller, the brake valve ----
    const V3 ah = normalize(V3{an.x, 0, an.z}), ch = normalize(V3{cn.x, 0, cn.z});       // level, out from each wall
    auto AF = [&](double s, double off) { V3 p = A(s, 1.97) + ah * off; p.y = CAB_FLOOR; return p; };       // a place on the floor: s along the motorman's wall, `off` out from it as it stands at the sill
    {
        for (int k = 0; k < 2; k++) {       // the sills of the two panes of the windscreen: a ledge of the lining
            const CabFrame Sf = k ? CabFrame{C(0, 2.03), cr * -1.0, cu, cn} : CabFrame{A(0, 2.03), ar, au, an}; double s0 = k ? 0.035 : 0.085, s1 = k ? 0.670 : 0.690;
            cab_rbox(mb, Sf, s0, s1, -0.030, 0.0, 0, 0.030, 0.004, 0.004, creamHi, 0.78, 0.6);
        }
        // the heater's duct under the motorman's pane: a cream box with an open top
        const CabFrame Df = {AF(0.07, 0), ar, up, ah};
        cab_rbox(mb, Df, 0, 0.36, 0, 0.705, -0.17, 0.150, 0.006, 0.004, cream, 0.84, 0.7);
        mb.quad(Df.at(0.012, 0.706, 0.012), Df.at(0.348, 0.706, 0.012), Df.at(0.348, 0.706, 0.138), Df.at(0.012, 0.706, 0.138), rgb(0.03, 0.03, 0.03));
    }
    {   // The controller: Westinghouse's cabinet, tall, of rounded section, with a cast cap that overhangs it; the maker's plate on the
        // side toward the seat; on the cap the handle, a cast arm on its boss reaching back to a black knob, and the reverser's key
        // socket. ESTIMATED from the photographs: 0.28 m wide, 0.32 m deep, the cap 0.70 m above the floor, a little under the sill.
        const CabFrame Cf = {AF(0.215, 0.40), ar, ah, up};       // seen from above: right along the wall, "up" out from it, out = upward
        const double top = 0.700; double pt[24][2]; int n = cab_rrect(pt, -0.140, -0.158, 0.140, 0.158, 0.060, 4);
        cab_slab(mb, Cf, pt, n, 0, top - 0.055, 0, cream, cream, cream, scale(cream, 0.62), false);
        n = cab_rrect(pt, -0.153, -0.171, 0.153, 0.171, 0.068, 4);
        cab_slab(mb, Cf, pt, n, top - 0.058, top, 0.018, creamHi, creamHi, scale(cream, 0.9), scale(cream, 0.66));
        const CabFrame Sd = {Cf.at(0, 0.158, 0), ar * -1.0, up, ah};                                                             // its side toward the seat
        cab_rbox(mb, Sd, -0.055, 0.055, top - 0.255, top - 0.205, 0, 0.0015, 0.003, 0.0005, alu, 0.8, 0.7); cab_text(mb, Sd.at(0, top - 0.048, 0.0138), Sd.r, Sd.u, "WESTINGHOUSE", 0.015, 0.0019, scale(cream, 0.70));
        for (int k = 0; k < 4; k++) cab_screw(mb, Sd.at(k & 1 ? 0.085 : -0.085, k & 2 ? top - 0.14 : 0.10, 0.0005), Sd.r, Sd.u, 0.005, scale(cream, 0.9), 0.6 * k);
        const CabFrame Tp = Cf.moved(0, 0, top);
        { const double pr[][2] = {{0.052, 0}, {0.050, 0.012}, {0.036, 0.022}, {0.030, 0.050}, {0, 0.052}}; const Col cs[] = {scale(creamHi, 0.8), creamHi, scale(creamHi, 0.9), creamHi, creamHi}; cab_lathe(mb, Tp.at(0.020, 0.030), Tp.r, Tp.u, Tp.n, pr, cs, 5, 16); }      // the handle's boss
        cab_shade(mb, CabFrame{Cf.o, ar, ah, up}, -0.14, 0.14, -0.16, 0.16, 0.09, 0.40);
        {   // the arm, and the knob for the hand: a piece of its own, made about the boss's middle and turned with the handle's
            // place when drawn (sim.cpp). At off it reaches forward and to the right, as 802's stands.
            CAB_HANDLE[0][0] = Tp.at(0.020, 0.030); CAB_HANDLE[0][1] = Tp.r; CAB_HANDLE[0][2] = Tp.u; CAB_HANDLE[0][3] = up;
            const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1}, a = Z * 0.036, b = X * 0.130 + Y * -0.145 + Z * 0.085; cab_cyl(ca, a, b, 0.030, 0.017, creamHi, 10);
            CAB_HANDLE[0][4] = b + Z * 0.066;
            cab_cyl(ca, b - Z * 0.012, b + Z * 0.045, 0.009, 0.008, dark, 8, false);
            const double pr[][2] = {{0.008, 0.040}, {0.019, 0.048}, {0.026, 0.062}, {0.024, 0.078}, {0.012, 0.090}, {0, 0.092}}; const Col cs[] = {black, rgb(0.08, 0.08, 0.09), rgb(0.13, 0.13, 0.14), rgb(0.10, 0.10, 0.11), rgb(0.07, 0.07, 0.08), black}; cab_lathe(ca, b, X, Y, Z, pr, cs, 6, 14); }
        { const double pr[][2] = {{0.024, 0}, {0.024, 0.014}, {0.019, 0.020}, {0.019, 0.034}, {0.012, 0.038}, {0, 0.038}}; const Col cs[] = {scale(cream, 0.8), cream, rgb(0.20, 0.19, 0.20), rgb(0.26, 0.25, 0.26), rgb(0.14, 0.14, 0.15), rgb(0.10, 0.10, 0.10)}; cab_lathe(mb, Tp.at(-0.075, 0.040), Tp.r, Tp.u, Tp.n, pr, cs, 6, 14); }      // the reverser's key socket
        for (int k = 0; k < 5; k++) cab_disc(mb, Tp.at(0.085 + 0.012 * (k % 3), 0.075 + 0.012 * (k / 3), 0.0006), Tp.r, Tp.u, 0.003, scale(cream, 0.7), 6);       // the notches' marks cast in the cap
    }
    {   // The brake valve: black enamel, on the cream pipe bracket; a ribbed body with its bolted top, a cap to the left, the side
        // portion with two caps to the right, and on top the socket for the handle, with flats and a slot (the handle is the
        // motorman's own, and off); its pipes with their unions down to the floor. ESTIMATED sizes.
        const V3 base = AF(0.555, 0.385); const CabFrame Bf = {base, ar, ah, up};
        const Col bkv = rgb(0.055, 0.055, 0.07), bkh = rgb(0.17, 0.18, 0.23), bks = rgb(0.035, 0.035, 0.045);
        auto blk = [&](const CabFrame& F, double x0, double x1, double y0, double y1, double z0, double z1, double r, double chm) { double pt[24][2]; int n = cab_rrect(pt, x0, y0, x1, y1, r, 3); cab_slab(mb, F, pt, n, z0, z1, chm, rgb(0.10, 0.105, 0.135), bkh, bkv, bks); };
        { const double pr[][2] = {{0.030, 0.555}, {0.070, 0.590}, {0.094, 0.640}, {0.098, 0.666}, {0.090, 0.672}}; const Col cs[] = {scale(cream, 0.7), cream, creamHi, creamHi, cream}; cab_lathe(mb, base, Bf.r, Bf.u, up, pr, cs, 5, 20); }      // the bracket's bowl
        blk(Bf, -0.098, 0.098, -0.088, 0.088, 0.668, 0.704, 0.032, 0.007);                                                            // the valve's foot
        blk(Bf, -0.064, 0.062, -0.068, 0.068, 0.704, 0.806, 0.016, 0.009);                                                            // its body
        for (int k = 0; k < 4; k++) { const CabFrame Rf = {Bf.at(-0.064 + 0.042 * k, 0.068, 0.755), ar, up, ah}; blk(Rf, -0.007, 0.007, -0.045, 0.045, 0, 0.009, 0.003, 0.003); }      // ribs on the side toward the seat
        blk(Bf, 0.052, 0.156, -0.062, 0.052, 0.716, 0.796, 0.012, 0.007);                                                             // the side portion, with its two caps
        cab_cyl(mb, Bf.at(0.15, 0.016, 0.776), Bf.at(0.212, 0.016, 0.776), 0.022, 0.022, rgb(0.08, 0.08, 0.10), 12); cab_cyl(mb, Bf.at(0.15, -0.026, 0.738), Bf.at(0.222, -0.026, 0.738), 0.024, 0.024, rgb(0.08, 0.08, 0.10), 12);
        cab_cyl(mb, Bf.at(-0.056, 0.02, 0.768), Bf.at(-0.140, 0.02, 0.768), 0.025, 0.025, rgb(0.08, 0.08, 0.10), 12);
        for (int k = 0; k < 4; k++) cab_cyl(mb, Bf.at(k & 1 ? 0.044 : -0.046, k & 2 ? 0.050 : -0.050, 0.806), Bf.at(k & 1 ? 0.044 : -0.046, k & 2 ? 0.050 : -0.050, 0.818), 0.008, 0.008, bkh, 6);      // the top's bolts
        { const double pr[][2] = {{0.036, 0.806}, {0.036, 0.832}, {0.027, 0.838}, {0.027, 0.852}}; const Col cs[] = {bkv, bkh, bkv, bkv}; cab_lathe(mb, base, Bf.r, Bf.u, up, pr, cs, 4, 14); }
        { const double pr[][2] = {{0.027, 0.850}, {0.054, 0.858}, {0.050, 0.878}, {0.034, 0.906}, {0.021, 0.906}, {0.019, 0.884}, {0, 0.884}};
          const Col cs[] = {bkv, bkh, rgb(0.11, 0.115, 0.15), bkh, rgb(0.10, 0.10, 0.12), rgb(0.02, 0.02, 0.02), rgb(0.02, 0.02, 0.02)}; cab_lathe(mb, base, Bf.r, Bf.u, up, pr, cs, 7, 8); }      // the handle's socket: eight flats
        {   // The valve's handle, in its socket: a piece of its own, turned with the handle's place when drawn. No photograph
            // shows one (the museum's cars stand with the socket empty), so its form is ASSUMED, the usual one of the maker's
            // motorman's valves: a cast hub on the socket, a flat arm toward the seat, and a turned black grip.
            CAB_HANDLE[1][0] = Bf.at(0, 0, 0.884); CAB_HANDLE[1][1] = Bf.r; CAB_HANDLE[1][2] = Bf.u; CAB_HANDLE[1][3] = up;
            const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1}; const Col brass = rgb(0.50, 0.40, 0.20), brassHi = rgb(0.62, 0.52, 0.28);
            CAB_HANDLE[1][4] = Y * 0.180 + Z * 0.056;
            { const double pr[][2] = {{0.018, 0}, {0.026, 0.004}, {0.026, 0.036}, {0.020, 0.044}, {0, 0.046}}; const Col cs[] = {brass, brassHi, brassHi, brass, brassHi}; cab_lathe(bh, V3{0, 0, 0}, X, Y, Z, pr, cs, 5, 12); }
            cab_cyl(bh, Z * 0.028, Y * 0.135 + Z * 0.050, 0.013, 0.009, brassHi, 8);
            cab_cyl(bh, Y * 0.130 + Z * 0.049, Y * 0.215 + Z * 0.062, 0.015, 0.013, rgb(0.07, 0.07, 0.08), 10);
        }
        const double pp[5][3] = {{-0.052, 0.030, 0.014}, {0.0, 0.052, 0.016}, {0.052, 0.030, 0.013}, {-0.020, -0.042, 0.012}, {0.036, -0.046, 0.012}};
        for (int k = 0; k < 5; k++) {
            cab_cyl(mb, Bf.at(pp[k][0], pp[k][1], 0.0), Bf.at(pp[k][0], pp[k][1], 0.600), pp[k][2], pp[k][2], cream, 8, false);
            cab_cyl(mb, Bf.at(pp[k][0], pp[k][1], 0.50 - 0.035 * k), Bf.at(pp[k][0], pp[k][1], 0.535 - 0.035 * k), pp[k][2] + 0.007, pp[k][2] + 0.007, creamHi, 6);      // a union on each
        }
        const V3 bend[4] = {Bf.at(0.0, 0.052, 0.30), Bf.at(0.0, 0.115, 0.22), Bf.at(0.03, 0.115, 0.06), Bf.at(0.03, 0.115, 0.0)};
        cab_pipe(mb, bend, 4, 0.014, 0.05, cream, 8);
        cab_shade(mb, CabFrame{base + up * 0.0, ar, ah, up}, -0.07, 0.07, -0.07, 0.07, 0.08, 0.35);
    }
    {   // Low on the corner panel: the trip cock with its handle on its pipe, and under it the cream casting with the long pedal
        // that hangs from its pivot to the floor. ESTIMATED sizes; what the casting is, is not known (a foot valve, by its pedal).
        const V3 p[5] = {AF(0.62, 0.20) + up * 0.58, B(-0.03, 1.875, 0.05), B(0.17, 1.83, 0.035), B(0.235, 1.60, 0.035), B(0.235, CAB_FLOOR, 0.035)};
        cab_pipe(mb, p, 5, 0.011, 0.03, cream, 8);
        const V3 ck = B(0.07, 1.853, 0.042);
        cab_rbox(mb, CabFrame{ck, br, up, bn}, -0.028, 0.028, -0.022, 0.022, -0.02, 0.022, 0.008, 0.004, creamHi); cab_cyl(mb, ck + bn * 0.02, ck + bn * 0.045, 0.012, 0.010, creamHi, 8);
        cab_cyl(mb, ck + bn * 0.042 - up * 0.004, ck + bn * 0.050 + up * 0.075 + br * 0.03, 0.007, 0.006, creamHi, 6);
        const CabFrame V = {B(0.04, 1.585, 0), br, up, bn};
        cab_shade(mb, V, -0.14, 0.14, -0.16, 0.20, 0.05, 0.28);
        double pt[40][2]; const double cq[4][2] = {{-0.14, -0.16}, {0.14, -0.16}, {0.14, 0.20}, {-0.14, 0.20}}, rq[4] = {0.03, 0.03, 0.11, 0.05}; int n = cab_round4(pt, cq, rq, 5);
        cab_slab(mb, V, pt, n, -0.01, 0.165, 0.028, cream, creamHi, scale(cream, 0.86), scale(cream, 0.6));
        cab_cyl(mb, V.at(-0.085, -0.085, 0.160), V.at(-0.085, -0.085, 0.188), 0.024, 0.019, creamHi, 10);                            // the pedal's pivot
        const V3 q[4] = {V.at(-0.118, -0.060, 0.176), V.at(-0.052, -0.060, 0.176), V.at(-0.062, -0.290, 0.400), V.at(-0.108, -0.290, 0.400)};      // the pedal: out and down to just over the floor
        const V3 pn = normalize(cross(q[1] - q[0], q[3] - q[0])), o = pn * -0.012;
        mb.quad(q[0], q[1], q[2], q[3], creamHi); mb.quad(q[1] + o, q[0] + o, q[3] + o, q[2] + o, scale(cream, 0.6)); mb.quad(q[1], q[1] + o, q[2] + o, q[2], scale(cream, 0.8)); mb.quad(q[0] + o, q[0], q[3], q[3] + o, scale(cream, 0.8)); mb.quad(q[3], q[2], q[2] + o, q[3] + o, scale(cream, 0.7));
        for (int k = 0; k < 5; k++) { V3 c = q[0] + (q[3] - q[0]) * (0.26 + 0.15 * k) + (q[1] - q[0]) * 0.5; cab_disc(mb, c + pn * 0.0008, br, normalize(cross(pn, br)), 0.010, rgb(0.10, 0.10, 0.10), 8); }
    }
    {   // left of the controller: a junction box low on the wall inside the centre pane, with its conduit
        const CabFrame J = {C(0.20, 1.62), cr * -1.0, up, ch};
        cab_rbox(mb, J, -0.07, 0.07, -0.13, 0.13, -0.06, 0.10, 0.008, 0.004, cream);
        const V3 p[3] = {J.at(0, -0.13, 0.05), J.at(0, -0.26, 0.05), J.at(0, -0.37, 0.05)}; cab_pipe(mb, p, 3, 0.022, 0.03, cream, 8);
    }
    {   // The motorman's seat (801's is covered in a dark red cloth): a round cushion on a post, and a padded back on its bar. ESTIMATED.
        const Col cloth = rgb(0.34, 0.10, 0.10); const V3 sc = E(0.70, CAB_FLOOR, 1.63);
        { const double pr[][2] = {{0.11, 0}, {0.10, 0.012}, {0.035, 0.02}, {0.03, 0.40}, {0.10, 0.41}, {0.17, 0.42}}; const Col cs[] = {scale(cream, 0.7), cream, scale(cream, 0.8), cream, scale(cream, 0.7), scale(cream, 0.6)}; cab_lathe(mb, sc, V3{1, 0, 0}, V3{0, 0, 1}, up, pr, cs, 6, 14); }
        { const double pr[][2] = {{0.175, 0.415}, {0.205, 0.430}, {0.21, 0.455}, {0.195, 0.475}, {0.12, 0.482}, {0, 0.478}}; const Col cs[] = {scale(cloth, 0.55), scale(cloth, 0.8), cloth, scale(cloth, 1.12), cloth, scale(cloth, 0.92)}; cab_lathe(mb, sc, V3{1, 0, 0}, V3{0, 0, 1}, up, pr, cs, 6, 20); }
        const V3 bar[3] = {sc + V3{0, 0.40, 0.10}, sc + V3{0, 0.42, 0.215}, sc + V3{0, 0.80, 0.235}}; cab_pipe(mb, bar, 3, 0.014, 0.05, scale(cream, 0.85), 8);
        cab_rbox(mb, CabFrame{sc + V3{0, 0.78, 0.222}, V3{-1, 0, 0}, up, V3{0, 0, -1}}, -0.17, 0.17, -0.10, 0.11, -0.012, 0.045, 0.05, 0.02, cloth, 0.75, 0.5);
    }
    {   // The fan in its wire guard, on a bracket at the left under the centre pane, turned toward the seat (801 has it there).
        const V3 fc = E(-0.02, 2.165, 0.70), fn = normalize(E(CAB_EYE_X, CAB_EYE_Y - 0.25, CAB_EYE_D) - fc), fr = normalize(cross(up, fn)), fu = cross(fn, fr);
        const CabFrame Ff = {fc, fr, fu, fn}; const Col wire = rgb(0.13, 0.11, 0.09);
        const double ring[8][2] = {{0.125, 0}, {0.119, 0.020}, {0.102, 0.036}, {0.078, 0.047}, {0.052, 0.053}, {0.026, 0.056}, {0.125, -0.022}, {0.085, -0.055}};
        for (int k = 0; k < 8; k++) for (int j = 0; j < 24; j++) {
            double a = 2 * PI * j / 24, b = 2 * PI * (j + 1) / 24, r = ring[k][0], w = 0.0016;
            V3 da = Ff.r * m_cos(a) + Ff.u * m_sin(a), db = Ff.r * m_cos(b) + Ff.u * m_sin(b), z = Ff.n * ring[k][1];
            mb.quad(fc + da * (r - w) + z, fc + db * (r - w) + z, fc + db * (r + w) + z, fc + da * (r + w) + z, wire);
        }
        for (int j = 0; j < 8; j++) { double a = 2 * PI * (j + 0.5) / 8; V3 d = Ff.r * m_cos(a) + Ff.u * m_sin(a), t = Ff.u * m_cos(a) - Ff.r * m_sin(a);
            for (int k = 0; k < 5; k++) mb.quad(fc + d * ring[k][0] + Ff.n * ring[k][1] - t * 0.0016, fc + d * ring[k][0] + Ff.n * ring[k][1] + t * 0.0016, fc + d * ring[k + 1][0] + Ff.n * ring[k + 1][1] + t * 0.0016, fc + d * ring[k + 1][0] + Ff.n * ring[k + 1][1] - t * 0.0016, wire);
            mb.quad(fc + d * 0.125 - t * 0.0016, fc + d * 0.125 + t * 0.0016, fc + d * 0.085 + Ff.n * -0.055 + t * 0.0016, fc + d * 0.085 + Ff.n * -0.055 - t * 0.0016, wire); }
        // (the blades: about the shaft, in the fan's own right, up and forward, for the simulator to turn; seen from both sides.
        // At speed a thin dark disc is drawn in their place, a third opaque.)
        CAB_FAN[0] = fc; CAB_FAN[1] = Ff.r; CAB_FAN[2] = Ff.u; CAB_FAN[3] = Ff.n;
        { const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1}, O = {0, 0, 0};
          for (int k = 0; k < 4; k++) { double a = 2 * PI * k / 4 + 0.4; V3 d = X * m_cos(a) + Y * m_sin(a), t = Y * m_cos(a) - X * m_sin(a);
            V3 q0 = O + d * 0.022 + Z * 0.006, q1 = O + d * 0.085 - t * 0.050 - Z * 0.010, q2 = O + d * 0.112 - t * 0.012 + Z * 0.002, q3 = O + d * 0.090 + t * 0.040 + Z * 0.020;
            cab_quad4(fb, q0, q1, q2, q3, rgb(0.10, 0.09, 0.08), rgb(0.07, 0.065, 0.06), rgb(0.12, 0.11, 0.10), rgb(0.16, 0.15, 0.13));
            cab_quad4(fb, q3, q2, q1, q0, rgb(0.13, 0.12, 0.10), rgb(0.10, 0.09, 0.08), rgb(0.06, 0.055, 0.05), rgb(0.08, 0.075, 0.07)); }
          const double pz[][2] = {{0.112, 0.004}, {0.070, 0.004}, {0.022, 0.004}}; const Col cz[] = {rgb(0.10, 0.09, 0.08, 0.20), rgb(0.10, 0.09, 0.08, 0.34), rgb(0.10, 0.09, 0.08, 0.50)};
          cab_lathe(fz, O, X, Y, Z, pz, cz, 3, 24, 0, true); }
        cab_cyl(mb, fc - Ff.n * 0.105, fc - Ff.n * 0.018, 0.038, 0.046, rgb(0.11, 0.10, 0.09), 12); cab_cyl(mb, fc - Ff.n * 0.018, fc + Ff.n * 0.012, 0.024, 0.020, rgb(0.14, 0.13, 0.11), 10);
        cab_disc(mb, Ff.at(0, 0, 0.0565), Ff.r, Ff.u, 0.021, rgb(0.60, 0.50, 0.24), 12); cab_disc(mb, Ff.at(0, 0, 0.0570), Ff.r, Ff.u, 0.013, rgb(0.10, 0.09, 0.08), 10);
        const V3 arm[4] = {fc - Ff.n * 0.10, fc - Ff.n * 0.13 - up * 0.10, C(0.36, 2.00, 0.10), C(0.36, 1.94, 0.012)}; cab_pipe(mb, arm, 4, 0.009, 0.04, rgb(0.11, 0.10, 0.09), 6);
        cab_rbox(mb, CabFrame{C(0.36, 1.93), cr * -1.0, cu, cn}, -0.035, 0.035, -0.045, 0.045, 0, 0.022, 0.006, 0.003, cream);
    }
    {   // By the compartment's door: the heat and light bus switch in its box with a wooden handle (the telephone's label names it), and the fire extinguisher
        V3 j = R.C(5, 2.05), f = R.C(6, 2.05), d = normalize(f - j); const CabFrame Kf = {j + d * 0.065, d * -1.0, up, R.wp.n};
        cab_rbox(mb, Kf, -0.048, 0.048, -0.10, 0.10, 0, 0.070, 0.006, 0.004, rgb(0.52, 0.52, 0.50), 0.8, 0.55);
        cab_rbox(mb, Kf, -0.030, 0.030, -0.06, 0.07, 0.070, 0.073, 0.004, 0.001, rgb(0.08, 0.08, 0.08), 0.8, 0.8);
        cab_cyl(mb, Kf.at(0.0, -0.10, 0.040), Kf.at(0.0, -0.135, 0.040), 0.006, 0.006, rgb(0.3, 0.3, 0.3), 6, false); cab_cyl(mb, Kf.at(0.0, -0.130, 0.040), Kf.at(0.0, -0.205, 0.040), 0.013, 0.016, rgb(0.72, 0.42, 0.20), 8);
        const V3 xb = E(0.36, CAB_FLOOR, 1.20); const Col red = rgb(0.62, 0.09, 0.07);
        { const double pr[][2] = {{0.050, 0}, {0.056, 0.008}, {0.056, 0.36}, {0.046, 0.395}, {0.022, 0.412}, {0.020, 0.440}, {0.026, 0.445}, {0.026, 0.462}, {0, 0.464}};
          const Col cs[] = {scale(red, 0.5), scale(red, 0.9), red, scale(red, 1.1), scale(red, 0.8), alu, alu, scale(alu, 1.1), alu}; cab_lathe(mb, xb, V3{1, 0, 0}, V3{0, 0, 1}, up, pr, cs, 9, 16, 0.06); }
        const V3 hose[4] = {xb + V3{0.024, 0.445, 0}, xb + V3{0.075, 0.44, 0.01}, xb + V3{0.078, 0.20, 0.01}, xb + V3{0.062, 0.08, 0.0}}; cab_pipe(mb, hose, 4, 0.008, 0.03, rgb(0.08, 0.08, 0.08), 6);
        mb.quad(xb + V3{-0.02, 0.466, -0.012}, xb + V3{0.055, 0.50, -0.012}, xb + V3{0.055, 0.50, 0.012}, xb + V3{-0.02, 0.466, 0.012}, scale(alu, 0.9));
    }
    {   // The cab's lamp (ASSUMED: see above): a cream base against the ceiling and a bowl of frosted glass under it, 0.2 m right of
        // the car's centre line and 0.95 m back from the nose. Lit, the bowl is a lamp from dusk (its threshold 0: gfx.h).
        const V3 lc = E(0.20, CAB_CEIL, 0.95), lx = {1, 0, 0}, lz = {0, 0, 1}, dn = {0, -1, 0};
        for (int on = 0; on < 2; on++) {
            const Col glassOut = rgb(0.80, 0.80, 0.74), glassLit = rgb(1.0, 0.93, 0.74, 0), gl = on ? glassLit : glassOut;
            const double base[][2] = {{0.066, 0}, {0.066, 0.010}, {0.054, 0.017}}; const Col bc[] = {scale(cream, 0.8), cream, creamHi};
            cab_lathe(lb[on], lc, lx, lz, dn, base, bc, 3, 20);
            const double bowl[][2] = {{0.052, 0.016}, {0.050, 0.034}, {0.041, 0.052}, {0.024, 0.064}, {0, 0.068}}; const Col gc[] = {scale(gl, 0.86), gl, gl, scale(gl, 0.96), scale(gl, 0.92)};
            cab_lathe(lb[on], lc, lx, lz, dn, bowl, gc, 5, 20);
        }
        cab_shade(mb, CabFrame{lc, lx, lz, dn}, -0.066, 0.066, -0.066, 0.066, 0.05, 0.20);
        // The cab by that lamp, after dark with the light on (*lit, drawn in place of the cab's own mesh: src/sim.cpp): the same
        // room, each surface's colour by how squarely it faces the lamp and how far from it it is, over a share that reaches
        // everything by reflection from the cream walls. So the header and the boards under the lamp are the brightest, the
        // floor and what is turned away from the lamp dim. No shadows are cast. ASSUMED strengths, by eye.
        nb.v.reserve(mb.v.n); for (int i = 0; i < mb.v.n; i++) nb.v.push(mb.v[i]);
        nb.io.reserve(mb.io.n); for (int i = 0; i < mb.io.n; i++) nb.io.push(mb.io[i]);
        nb.ib.reserve(mb.ib.n); for (int i = 0; i < mb.ib.n; i++) nb.ib.push(mb.ib[i]);
        const V3 bulb = lc + dn * 0.05;
        for (int i = 0; i < nb.v.n; i++) {
            Vertex& v = nb.v[i]; if (v.c[3] != 255) continue;
            const V3 d = bulb - V3{v.p[0], v.p[1], v.p[2]}, n = normalize(V3{v.n[0], v.n[1], v.n[2]}); const double r = m_max(length(d), 0.05);
            const double face = m_max(0.0, (dot(n, d) / r + 0.30) / 1.30), k = 0.50 + 0.78 * face / (1 + r * r / (1.15 * 1.15));
            for (int c = 0; c < 3; c++) v.c[c] = (u8)m_clamp(v.c[c] * k, 0, 255);
        }
    }
    // The light in the cab comes in at its three windows (the two panes of the windscreen and the door's): each surface is
    // shaded by how much of them it faces, over a share that reaches everything by reflection. So the wall under the sill and
    // the header over the windows lie in shade, the partition behind the seat is bright, and every fitting has a lit side.
    // (The dials are left as they are: gb.)
    {
        struct Lit { V3 c, n; double a; } win[3]; V3 dg[4]; cab_taper_glass(mid, 1, 1.32, 1.74, dg);
        win[0] = {(R.pc.g[0] + R.pc.g[1] + R.pc.g[2] + R.pc.g[3]) * 0.25, R.pc.n, 0.41}; win[1] = {(R.pr[0].g[0] + R.pr[0].g[1] + R.pr[0].g[2] + R.pr[0].g[3]) * 0.25, R.pr[0].n, 0.42};
        win[2] = {(dg[0] + dg[1] + dg[2] + dg[3]) * 0.25, R.wt[0].n, 0.25};
        MeshBuilder* all[11] = {&mb, &kb[0], &kb[1], &lb[0], &lb[1], &gk[0], &gk[1], &sb[0], &sb[1], &ft[0], &ft[1]};
        for (MeshBuilder* b : all) for (int i = 0; i < b->v.n; i++) {
            Vertex& v = b->v[i]; if (v.c[3] != 255) continue;
            V3 p = {v.p[0], v.p[1], v.p[2]}, n = normalize(V3{v.n[0], v.n[1], v.n[2]}); double e = 0;
            for (const Lit& w : win) {
                V3 d = w.c - p; double r2 = dot(d, d), r = m_sqrt(r2), cs = dot(n, d) / r, cw = -dot(w.n, d) / r;
                if (cs > 0 && cw > 0) e += w.a * cs * cw / (PI * r2 + w.a);
            }
            double k = 0.56 + 0.47 * (1 - m_exp(-e * 11));
            for (int c = 0; c < 3; c++) v.c[c] = (u8)m_clamp(v.c[c] * k, 0, 255);
        }
    }
    cab_daylight(mb); cab_daylight(gb); cab_daylight(nb);
    for (int on = 0; on < 2; on++) { cab_daylight(kb[on]); cab_daylight(lb[on]); knob[on] = kb[on].finish(); lamp[on] = lb[on].finish(); }
    for (int on = 0; on < 2; on++) { cab_daylight(gk[on]); cab_daylight(sb[on]); cab_daylight(ft[on]); M.gageKnob[on] = gk[on].finish(); M.signalBtn[on] = sb[on].finish(); M.fanTog[on] = ft[on].finish(); }
    // (the two handles are made about their own pivots, their z upward: lit as the cab is, from above)
    MeshBuilder* handles[2] = {&ca, &bh};
    for (MeshBuilder* hb : handles) for (int i = 0; i < hb->v.n; i++) { V3 n = {hb->v[i].n[0], hb->v[i].n[1], hb->v[i].n[2]}; n = normalize(n * 0.38 + V3{0, 0, 0.86}); hb->v[i].n[0] = (float)n.x; hb->v[i].n[1] = (float)n.y; hb->v[i].n[2] = (float)n.z; }
    M.ctlArm = ca.finish(); M.brakeArm = bh.finish();
    M.fanBlades = fb.finish(); M.fanBlur = fz.finish();
    *lit = nb.finish();
    *dials = gb.finish();
    return mb.finish();
}
// A gauge's hand, of length 1 up its own y from the pivot, to be scaled by the length the gauge gives: 0 the ammeter's black
// pointer with its spade tip (it comes out from under the movement's cover), 1 the speedometer's white one with its black
// boss, 2 and 3 an air gauge's black and red hands, each with the broad tail that balances it.
static Mesh build_needle(int kind);
// The gauge HUD's board (train.h, train_hud_gauge): the cab's four instruments made again by the same routine (cab_gauge), each
// HUD_R in its bezel and HUD_STEP from the middle both ways, in a square plate of TRAIN_HUD_HALF with rounded corners, a screw
// in each corner and at the middle of each side. (The owner, 29 December 2026: "the gauge front panel should be rectangular
// (with the rounded edges) and regular and flat to the camera ... a special version just for the hud that is flat and
// symmetrical and looks professional".) Made after the cab and its hands: cab_gauge and build_needle leave the cab's pivots
// and hand lengths behind them, which are put back.
static void build_gauge_hud(TrainMeshes& M) {
    const double HUD_R = 0.090, HUD_STEP = 0.098, H = TRAIN_HUD_HALF;
    V3 keepC[4]; double keepL[4]; for (int k = 0; k < 4; k++) { keepC[k] = GAUGE_C[k]; keepL[k] = GAUGE_LEN[k]; }
    const CabFrame F = {V3{0, 0, 0}, V3{1, 0, 0}, V3{0, 1, 0}, V3{0, 0, 1}};
    const Col board = rgb(0.71, 0.67, 0.54);
    const double at[4][2] = {{-HUD_STEP, HUD_STEP}, {HUD_STEP, HUD_STEP}, {-HUD_STEP, -HUD_STEP}, {HUD_STEP, -HUD_STEP}};      // ammeter, speedometer, main reservoir, duplex: as on the cab's board
    double hole[4][3]; for (int k = 0; k < 4; k++) { hole[k][0] = at[k][0]; hole[k][1] = at[k][1]; hole[k][2] = HUD_R * 0.90; }
    MeshBuilder pb, db;
    double pt[40][2]; const int n = cab_rrect(pt, -H, -H, H, H, 0.045, 6);
    cab_plate_holes(pb, F, pt, n, hole, 0, 0, board);
    cab_slab(pb, F, pt, n, -0.004, 0, 0.0012, board, scale(board, 1.12), scale(board, 0.78), scale(board, 0.6), false);
    {   // a black border round the plate (the owner, 29 December 2026: "give the gauge HUD a black border"): a black plate behind it, HUD_RIM wider all round
        const double HUD_RIM = 0.010; const Col ink = rgb(0.015, 0.015, 0.018);
        double pr[40][2]; const int nr = cab_rrect(pr, -H - HUD_RIM, -H - HUD_RIM, H + HUD_RIM, H + HUD_RIM, 0.045 + HUD_RIM, 6);
        cab_slab(pb, F.moved(0, 0, -0.016), pr, nr, -0.002, 0, 0, ink, ink, ink, ink);      // (behind the dials, which lie 12.5 mm down their throats: nearer, it would show through the plate's holes in front of them)
    }
    const double S = H - 0.017;
    const double sc[8][2] = {{-S, S}, {0, S}, {S, S}, {-S, 0}, {S, 0}, {-S, -S}, {0, -S}, {S, -S}};
    for (int k = 0; k < 8; k++) cab_screw(pb, F.at(sc[k][0], sc[k][1]), F.r, F.u, 0.0058, scale(board, 0.94), 0.9 * k, 8);
    for (int k = 0; k < 4; k++) { cab_gauge(pb, db, F.moved(at[k][0], at[k][1]), k, HUD_R); HUD_PIV[k] = GAUGE_C[k]; }
    cab_daylight(pb); cab_daylight(db); M.gaugeBoard = pb.finish(); M.hudDials = db.finish();
    for (int k = 0; k < 4; k++) M.hudNeedle[k] = build_needle(k);      // (to the lengths cab_gauge has just set)
    for (int k = 0; k < 4; k++) { GAUGE_C[k] = keepC[k]; GAUGE_LEN[k] = keepL[k]; }
}
static Mesh build_needle(int kind) {
    MeshBuilder mb; const V3 n = {0, 0, 1}; const double L = GAUGE_LEN[kind == 3 ? 3 : kind];
    auto poly = [&](const double (*q)[2], int m, Col c, double z) { u32 v = (u32)mb.v.n; for (int k = 0; k < m; k++) mb.vert(V3{q[k][0], q[k][1], z}, n, c); for (int k = 1; k + 1 < m; k++) mb.tri(v, v + (u32)k, v + (u32)k + 1); };
    if (kind == 0) {
        const Col c = rgb(0.05, 0.05, 0.055);
        const double shaft[4][2] = {{-0.011, 0.26}, {0.011, 0.26}, {0.006, 0.80}, {-0.006, 0.80}}, head[4][2] = {{0, 0.76}, {0.034, 0.855}, {0, 1.0}, {-0.034, 0.855}};
        poly(shaft, 4, c, 0); poly(head, 4, c, 0);
    } else if (kind == 1) {
        const Col c = rgb(0.92, 0.91, 0.84);
        const double shaft[4][2] = {{-0.016, -0.20}, {0.016, -0.20}, {0.009, 0.66}, {-0.009, 0.66}}, leaf[6][2] = {{-0.009, 0.62}, {0.009, 0.62}, {0.032, 0.78}, {0.004, 1.0}, {-0.004, 1.0}, {-0.032, 0.78}};
        poly(shaft, 4, c, 0); poly(leaf, 6, c, 0);
        const double pr[][2] = {{0.135, 0.004}, {0.125, 0.030}, {0.07, 0.046}, {0, 0.050}}; const Col cs[] = {rgb(0.03, 0.03, 0.03), rgb(0.07, 0.07, 0.075), rgb(0.14, 0.14, 0.15), rgb(0.10, 0.10, 0.11)};
        cab_lathe(mb, V3{0, 0, 0}, V3{1, 0, 0}, V3{0, 1, 0}, n, pr, cs, 4, 14);
    } else {
        const Col c = kind == 2 ? rgb(0.05, 0.05, 0.055) : rgb(0.66, 0.09, 0.07);
        const double blade[4][2] = {{-0.052, 0.0}, {0.052, 0.0}, {0.011, 1.0}, {-0.011, 1.0}}, tail[6][2] = {{-0.052, 0.0}, {-0.090, -0.34}, {-0.055, -0.44}, {0.055, -0.44}, {0.090, -0.34}, {0.052, 0.0}};
        poly(blade, 4, c, 0); poly(tail, 6, c, 0);
        cab_disc(mb, V3{0, 0, 0.012}, V3{1, 0, 0}, V3{0, 1, 0}, kind == 2 ? 0.085 : 0.11, rgb(0.50, 0.50, 0.48), 10); cab_disc(mb, V3{0, 0, 0.016}, V3{1, 0, 0}, V3{0, 1, 0}, 0.035, rgb(0.12, 0.12, 0.12), 8);
    }
    for (int i = 0; i < mb.v.n; i++) for (int k = 0; k < 3; k++) mb.v[i].p[k] *= (float)L;       // to its true size (a mesh scaled as it is drawn would be lit wrongly)
    cab_daylight(mb);
    return mb.finish();
}

// ---------------------------------------------------------------------------
// The interior, drawn in place of the shell when the camera is inside the train.
// Layout from the plan in the CERA bulletin's fold-out drawing: Section A-1 (coach and
// smoker), C (coach), B (tavern-lounge), A (coach and smoker). Fittings and colours from
// photographs of the preserved 801-802 at the Illinois Railway Museum supplied by the
// project owner: grey-green walkover seats in chrome frames, a red aisle carpet, pink
// walls, a cream ceiling with two aluminium ducts and round lamps, luggage racks; in the
// tavern-lounge a curved bar with a cream top, mahogany nosing and yellow panels, a
// stainless back bar, maroon partitions. Distances along the train are read from the plan
// to about 0.2 m; heights and the sizes of fittings are estimates. ASSUMED: the lounge's
// upholstery colour, and which side of the train the plan's upper half is.
// `inside`: the leading section as it is drawn from inside the train, with the cab's own model (build_cab): the
// passengers' side of the nose is built with the cab's walls, and the cab itself is left to that model.
static Mesh build_interior(int i, bool inside = false) {
    MeshBuilder mb;
    const double J[5] = {0, 13.60, 23.675, 33.75, T};
    const double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5;
    const bool endCar = i == 0 || i == TRAIN_TRUCKS - 2, lounge = i == 2, rear = i == TRAIN_TRUCKS - 2;
    // an end section is laid out in its own terms: e metres from its own nose, xr to the right facing that nose
    auto D = [&](double e) { return rear ? T - e : e; };
    const double flip = rear ? -1 : 1;
    const Col wallLo = lounge ? rgb(0.36, 0.17, 0.15) : rgb(0.70, 0.58, 0.50), wallHi = lounge ? rgb(0.40, 0.20, 0.17) : rgb(0.80, 0.67, 0.58);
    const Col ceil = rgb(0.84, 0.81, 0.69), alu = rgb(0.66, 0.67, 0.68), chrome = rgb(0.76, 0.77, 0.78), carpet = rgb(0.50, 0.15, 0.18), lino = rgb(0.11, 0.12, 0.14);
    const Col seatc = rgb(0.37, 0.45, 0.45), seatLo = rgb(0.30, 0.37, 0.38), part = lounge ? rgb(0.38, 0.18, 0.16) : rgb(0.78, 0.74, 0.64);
    const Col lampc = rgb(0.95, 0.92, 0.80, 0);                                    // alpha 0: lit after dark
    auto P = [&](double x, double y, double d) { return V3{x, y, d - mid}; };
    // a flat face whose lit side is turned toward the point `in` (the room it belongs to)
    auto face = [&](V3 a, V3 b, V3 c, V3 d, Col col, V3 in, bool blend = false) {
        if (dot(cross(b - a, c - a), in - a) < 0) mb.quad(d, c, b, a, col, blend); else mb.quad(a, b, c, d, col, blend);
    };
    auto bx = [&](double x0, double x1, double y0, double y1, double d0, double d1, Col c) {
        box(mb, P(m_min(x0, x1), y0, m_min(d0, d1)), P(m_max(x0, x1), y1, m_max(d0, d1)), c);
    };
    double d0 = J[i] + 0.30, d1 = J[i + 1] - 0.30;                                 // inside the shell's ends
    if (i == 0) d0 = 2.32; if (rear) d1 = T - 2.32;                                // the cab is modelled separately
    V3 room = P(0, 2.3, (d0 + d1) / 2);
    // ---- floor, ceiling ----
    Col floorSide = lounge ? rgb(0.33, 0.35, 0.27) : lino;
    face(P(-IN_HW, IN_FLOOR, d0), P(IN_HW, IN_FLOOR, d0), P(IN_HW, IN_FLOOR, d1), P(-IN_HW, IN_FLOOR, d1), floorSide, room);
    if (!lounge) face(P(-0.29, IN_FLOOR + 0.006, d0), P(0.29, IN_FLOOR + 0.006, d0), P(0.29, IN_FLOOR + 0.006, d1), P(-0.29, IN_FLOOR + 0.006, d1), carpet, room);
    for (int sd = -1; sd <= 1; sd += 2)
        face(P(sd * IN_HW, IN_COVE, d0), P(sd * 0.68, IN_CEIL - 0.03, d0), P(sd * 0.68, IN_CEIL - 0.03, d1), P(sd * IN_HW, IN_COVE, d1), ceil, room);
    face(P(-0.68, IN_CEIL - 0.03, d0), P(0.68, IN_CEIL - 0.03, d0), P(0.68, IN_CEIL - 0.03, d1), P(-0.68, IN_CEIL - 0.03, d1), scale(ceil, 1.04), room);
    for (int sd = -1; sd <= 1; sd += 2) bx(sd * 0.16, sd * 0.30, IN_CEIL - 0.10, IN_CEIL - 0.02, d0, d1, alu);     // the two ducts
    for (double d = d0 + 0.7; d < d1 - 0.3; d += 1.79)
        for (int sd = -1; sd <= 1; sd += 2) {                                      // round ceiling lamps
            bx(sd * 0.74 - 0.11, sd * 0.74 + 0.11, IN_CEIL - 0.115, IN_CEIL - 0.07, d - 0.11, d + 0.11, alu);
            bx(sd * 0.74 - 0.07, sd * 0.74 + 0.07, IN_CEIL - 0.135, IN_CEIL - 0.115, d - 0.07, d + 0.07, lampc);
        }
    // ---- side walls with their window openings ----
    struct Win { double a, b; bool frosted; };
    Win wins[16]; int nw = 0;
    if (endCar) {
        for (int k = 0; k < 7; k++) wins[nw++] = {2.34 + k * 0.895, 3.07 + k * 0.895, false};
        wins[nw++] = {9.04, 9.56, false}; wins[nw++] = {10.25, 11.01, true}; wins[nw++] = {11.18, 11.88, false}; wins[nw++] = {12.07, 12.77, false};
        for (int k = 0; k < nw; k++) { double a = D(wins[k].a), b = D(wins[k].b); wins[k].a = m_min(a, b); wins[k].b = m_max(a, b); }
    } else if (i == 1) for (int k = 0; k < 10; k++) wins[nw++] = {14.27 + k * 0.893, 14.99 + k * 0.893, false};
    else { wins[nw++] = {24.45, 25.46, false}; wins[nw++] = {26.65, 27.65, false}; wins[nw++] = {28.83, 29.84, false}; }
    for (int a = 1; a < nw; a++) for (int b = a; b > 0 && wins[b].a < wins[b - 1].a; b--) { Win t = wins[b]; wins[b] = wins[b - 1]; wins[b - 1] = t; }
    for (int sd = -1; sd <= 1; sd += 2) {
        double x = sd * IN_HW;
        face(P(x, IN_FLOOR, d0), P(x, IN_FLOOR, d1), P(x, WIN_Y0, d1), P(x, WIN_Y0, d0), wallLo, room);
        face(P(x, WIN_Y1, d0), P(x, WIN_Y1, d1), P(x, IN_COVE, d1), P(x, IN_COVE, d0), wallHi, room);
        double at = d0;
        for (int k = 0; k <= nw; k++) {
            double to = k < nw ? wins[k].a : d1;
            if (to > at + 0.01) face(P(x, WIN_Y0, at), P(x, WIN_Y0, to), P(x, WIN_Y1, to), P(x, WIN_Y1, at), wallHi, room);
            if (k < nw) {
                bx(x - sd * 0.06, x, WIN_Y0 - 0.03, WIN_Y0, wins[k].a - 0.03, wins[k].b + 0.03, alu);          // sill
                Col pane = wins[k].frosted ? rgb(0.80, 0.84, 0.86, 0.92) : rgb(0.70, 0.84, 0.86, 0.10);
                face(P(x + sd * 0.05, WIN_Y0, wins[k].a), P(x + sd * 0.05, WIN_Y0, wins[k].b), P(x + sd * 0.05, WIN_Y1, wins[k].b), P(x + sd * 0.05, WIN_Y1, wins[k].a), pane, room, true);
                at = wins[k].b;
            }
        }
    }
    // a partition across the car with a doorway in the middle
    auto partition = [&](double d, double xa, double xb, bool door) {
        V3 in = P(0, 2.3, d + (d < (d0 + d1) / 2 ? 0.5 : -0.5));
        for (int pass = 0; pass < 2; pass++) {                                     // both faces
            double dd = d + (pass ? 0.03 : -0.03); V3 to = P(0, 2.3, dd + (pass ? 1.0 : -1.0));
            if (!door) { face(P(xa, IN_FLOOR, dd), P(xb, IN_FLOOR, dd), P(xb, IN_CEIL, dd), P(xa, IN_CEIL, dd), part, to); continue; }
            face(P(xa, IN_FLOOR, dd), P(-0.36, IN_FLOOR, dd), P(-0.36, IN_CEIL, dd), P(xa, IN_CEIL, dd), part, to);
            face(P(0.36, IN_FLOOR, dd), P(xb, IN_FLOOR, dd), P(xb, IN_CEIL, dd), P(0.36, IN_CEIL, dd), part, to);
            face(P(-0.36, IN_FLOOR + 1.98, dd), P(0.36, IN_FLOOR + 1.98, dd), P(0.36, IN_CEIL, dd), P(-0.36, IN_CEIL, dd), part, to);
        }
        (void)in;
    };
    // a double walkover seat: the cushion's rear edge at d, facing toward -dir along the train; outer edge to the wall on side sd
    auto seat = [&](double d, int sd, double dir, Col c) {
        double xa = sd * 0.33, xb = sd * 1.22;
        bx(xa, xb, IN_FLOOR + 0.30, IN_FLOOR + 0.46, d, d - dir * 0.47, c);
        bx(xa, xb, IN_FLOOR + 0.40, IN_FLOOR + 1.06, d, d + dir * 0.11, scale(c, 0.92));
        bx(xa + sd * 0.10, xb - sd * 0.10, IN_FLOOR, IN_FLOOR + 0.30, d - dir * 0.10, d - dir * 0.36, rgb(0.12, 0.12, 0.13));
        bx(xa - sd * 0.02, xb, IN_FLOOR + 1.06, IN_FLOOR + 1.09, d - dir * 0.01, d + dir * 0.12, chrome);                 // the chrome rail over the back
        bx(xa - sd * 0.03, xa, IN_FLOOR + 0.30, IN_FLOOR + 1.08, d - dir * 0.02, d + dir * 0.12, chrome);                  // and down the aisle end
        bx(xa - sd * 0.03, xa + sd * 0.02, IN_FLOOR + 0.52, IN_FLOOR + 0.56, d, d - dir * 0.40, chrome);                   // armrest
    };
    auto rack = [&](double a, double b) {                                          // luggage racks over the windows
        for (int sd = -1; sd <= 1; sd += 2) {
            for (int k = 0; k < 4; k++) bx(sd * (IN_HW - 0.06 - k * 0.10), sd * (IN_HW - 0.09 - k * 0.10), 2.84, 2.86, a, b, alu);
            for (double d = a; d <= b + 0.01; d += 0.9) bx(sd * IN_HW, sd * (IN_HW - 0.42), 2.82, 2.84, d - 0.012, d + 0.012, alu);
        }
    };
    // The leading section's front: the cab is an enclosure on the right half only (the plan
    // shows its partitions), and on the left a passenger seat stands right at the front
    // beside it, looking out through the windscreen. The trailing section's far end is closed off.
    if (inside) nose_passengers(mb, wallLo, wallHi, part, lino, ceil);
    else if (endCar) {
        // in the section's own terms: e from its nose, x to its own right
        auto Q = [&](double x, double y, double e) { return P(flip * x, y, D(e)); };
        // The motorman's compartment is kept dark (he must see out at night): everything inside
        // it is drawn in deep shade, whatever the car's own lighting is doing.
        const double CABDIM = 0.22;
        // The nose inside the shell (the lining about 0.12 m in from the outside), at these distances
        // from the foremost point, and the line that divides the motorman's compartment from the
        // passengers' space, as the plan in the CERA bulletin draws it: a partition runs diagonally back
        // from the post between the centre pane and the far outer pane to 0.26 m on the cab's side of
        // the centre line, goes straight back from there as the compartment's door, and meets a
        // partition across the car behind the motorman's seat. The cab has the centre pane and its own
        // outer pane; the front seat on the other side looks out through the third. The partitions are
        // glazed above the waist (the plan marks glass in the diagonal one; the rest ASSUMED), so that
        // from the front seat one sees across the cab and out through the window in the motorman's door.
        const int NE = 6;
        const double en[NE] = {0.55, 0.68, 0.95, 1.31, 1.90, 2.34}, wn[NE] = {0.64, 0.78, 0.96, 1.10, 1.255, IN_HW};
        const double xs[NE] = {-0.38, -0.33, -0.077, 0.26, 0.26, 0.26};
        const double PX = 0.26, CAB_BACK = 1.90, HEAD_E = 0.80, HEAD_X = 0.86, GL0 = 2.05, GL1 = 2.75, CEILY = IN_CEIL - 0.03;
        const Col pglass = rgb(0.70, 0.84, 0.86, 0.12);
        V3 nroom = Q(-0.5, 2.3, 1.6), ncab = Q(0.75, 2.3, 1.5);
        for (int k = 0; k + 1 < NE; k++) {
            bool cab = en[k] < CAB_BACK - 0.01, high = en[k] >= 1.30;         // the front leans back: above the windows the car begins further in
            double xa = cab ? xs[k] : wn[k], xb = cab ? xs[k + 1] : wn[k + 1];
            // floor and ceiling: the passengers' part, then the cab's
            face(Q(-wn[k], IN_FLOOR, en[k]), Q(xa, IN_FLOOR, en[k]), Q(xb, IN_FLOOR, en[k + 1]), Q(-wn[k + 1], IN_FLOOR, en[k + 1]), lino, nroom);
            if (high) face(Q(-wn[k], CEILY, en[k]), Q(xa, CEILY, en[k]), Q(xb, CEILY, en[k + 1]), Q(-wn[k + 1], CEILY, en[k + 1]), ceil, nroom);
            if (cab) {
                face(Q(xa, IN_FLOOR, en[k]), Q(wn[k], IN_FLOOR, en[k]), Q(wn[k + 1], IN_FLOOR, en[k + 1]), Q(xb, IN_FLOOR, en[k + 1]), scale(lino, 0.6), ncab);
                if (high) face(Q(xa, CEILY, en[k]), Q(wn[k], CEILY, en[k]), Q(wn[k + 1], CEILY, en[k + 1]), Q(xb, CEILY, en[k + 1]), scale(ceil, CABDIM), ncab);
            }
            // the lining below the windows, and above them behind the header
            for (int sd = -1; sd <= 1; sd += 2) {
                double dim = sd > 0 && cab ? CABDIM : 1.0; V3 in = sd > 0 && cab ? ncab : nroom;
                face(Q(sd * wn[k], IN_FLOOR, en[k]), Q(sd * wn[k + 1], IN_FLOOR, en[k + 1]), Q(sd * wn[k + 1], WIN_Y0, en[k + 1]), Q(sd * wn[k], WIN_Y0, en[k]), scale(wallLo, dim), in);
                if (high) face(Q(sd * wn[k], WIN_Y1, en[k]), Q(sd * wn[k + 1], WIN_Y1, en[k + 1]), Q(sd * wn[k + 1], CEILY, en[k + 1]), Q(sd * wn[k], CEILY, en[k]), scale(wallHi, dim), in);
            }
        }
        // under the windscreen; the header above it, leaning back with the front, and its cheeks
        face(Q(-wn[0], IN_FLOOR, en[0]), Q(xs[0], IN_FLOOR, en[0]), Q(xs[0], WIN_Y0, en[0]), Q(-wn[0], WIN_Y0, en[0]), wallLo, nroom);
        face(Q(xs[0], IN_FLOOR, en[0]), Q(wn[0], IN_FLOOR, en[0]), Q(wn[0], WIN_Y0, en[0]), Q(xs[0], WIN_Y0, en[0]), scale(wallLo, CABDIM), ncab);
        auto divide = [&](double e) { return e <= 0.68 ? -0.33 : e >= 1.31 ? PX : -0.33 + (PX + 0.33) * (e - 0.68) / (1.31 - 0.68); };       // the dividing line's x at e
        {
            double xh = divide(HEAD_E);
            face(Q(-HEAD_X, WIN_Y1, HEAD_E), Q(xh, WIN_Y1, HEAD_E), Q(PX, CEILY, 1.31), Q(-wn[3], CEILY, 1.31), wallHi, nroom);
            face(Q(xh, WIN_Y1, HEAD_E), Q(HEAD_X, WIN_Y1, HEAD_E), Q(wn[3], CEILY, 1.31), Q(PX, CEILY, 1.31), scale(wallHi, CABDIM), ncab);
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 a = Q(sd * HEAD_X, WIN_Y1, HEAD_E), b = Q(sd * wn[3], WIN_Y1, 1.31), c = Q(sd * wn[3], CEILY, 1.31);
                face(a, b, c, c, scale(wallHi, sd > 0 ? CABDIM : 1.0), sd > 0 ? ncab : nroom);
            }
        }
        // a partition panel from (ea, xa2) to (eb, xb2), drawn with both its faces: solid to the waist,
        // glass above (or solid all the way), its top at ya and yb
        auto panel = [&](double ea, double xa2, double eb, double xb2, double ya, double yb, bool glazed, V3 cabSide) {
            V3 mid2 = (Q(xa2, 2.0, ea) + Q(xb2, 2.0, eb)) * 0.5, nrm = normalize(cross(Q(xb2, 2.0, eb) - Q(xa2, 2.0, ea), V3{0, 1, 0}));
            if (dot(nrm, cabSide - mid2) < 0) nrm = nrm * -1.0;                 // toward the cab
            for (int pass = 0; pass < 2; pass++) {
                V3 off = nrm * (pass ? 0.02 : -0.02), to = mid2 + nrm * (pass ? 1.0 : -1.0);
                Col c = pass ? scale(part, CABDIM) : part;
                auto q4 = [&](double y0, double y1a, double y1b, Col col, bool blend) {
                    face(Q(xa2, y0, ea) + off, Q(xb2, y0, eb) + off, Q(xb2, y1b, eb) + off, Q(xa2, y1a, ea) + off, col, to, blend);
                };
                if (!glazed) { q4(IN_FLOOR, ya, yb, c, false); continue; }
                q4(IN_FLOOR, GL0, GL0, c, false);
                double ga = m_min(GL1, ya), gb = m_min(GL1, yb);
                if (pass == 0) q4(GL0, ga, gb, pglass, true);
                if (ya > ga + 0.01 || yb > gb + 0.01) face(Q(xa2, ga, ea) + off, Q(xb2, gb, eb) + off, Q(xb2, yb, eb) + off, Q(xa2, ya, ea) + off, c, to);
            }
        };
        auto headY = [&](double e) { return e <= HEAD_E ? WIN_Y1 : e >= 1.31 ? CEILY : WIN_Y1 + (CEILY - WIN_Y1) * (e - HEAD_E) / (1.31 - HEAD_E); };
        panel(CAB_BACK, PX, CAB_BACK, wn[4], CEILY, CEILY, false, ncab);                    // across the car, behind the motorman
        panel(1.31, PX, CAB_BACK, PX, CEILY, CEILY, true, ncab);                           // the compartment's door, beside the aisle
        panel(HEAD_E, divide(HEAD_E), 1.31, PX, headY(HEAD_E), CEILY, true, ncab);         // the diagonal partition, under the header
        panel(0.68, -0.33, HEAD_E, divide(HEAD_E), WIN_Y1, WIN_Y1, true, ncab);
        panel(en[0], xs[0], 0.68, -0.33, WIN_Y1, WIN_Y1, true, ncab);                      // and on to the windscreen's post
        // the door's frame and handle
        bx(flip * (PX - 0.03), flip * (PX + 0.03), IN_FLOOR, CEILY, D(1.31) - 0.025, D(1.31) + 0.025, scale(part, 0.8));
        bx(flip * (PX - 0.045), flip * (PX - 0.02), IN_FLOOR + 0.95, IN_FLOOR + 1.0, D(1.40) - 0.05, D(1.40) + 0.05, chrome);
        // the motorman's seat and brake stand, so the cab is not empty from outside
        box(mb, Q(0.49, IN_FLOOR + 0.47, 1.40), Q(0.91, IN_FLOOR + 0.57, 1.84), scale(rgb(0.62, 0.52, 0.38), 0.35));
        box(mb, Q(0.51, IN_FLOOR + 0.70, 1.80), Q(0.89, IN_FLOOR + 1.05, 1.88), scale(rgb(0.62, 0.52, 0.38), 0.35));
        box(mb, Q(0.74, IN_FLOOR, 0.80), Q(0.86, IN_FLOOR + 0.42, 0.95), scale(rgb(0.82, 0.80, 0.71), 0.35));
        if (rear) partition(d0, -IN_HW, IN_HW, true);
    } else if (!endCar) partition(d0, -IN_HW, IN_HW, true);
    if (!rear)     partition(d1, -IN_HW, IN_HW, true);
    if (endCar) {
        // coach: seven rows either side, facing the nose; then the vestibule with the side doors; then the smoker with its toilet
        double dir = rear ? -1 : 1;                                                // a seat faces the nose: toward smaller e
        // read from the plan: seven double seats on the cab's side, eight on the other, the
        // foremost of those beside the cab; the last of each row has its back to the vestibule
        const double sr[7] = {2.98, 3.87, 4.77, 5.66, 6.56, 7.45, 8.70}, sl[8] = {2.30, 3.20, 4.09, 4.99, 5.88, 6.78, 7.67, 8.70};
        for (double e : sr) seat(D(e), (int)flip, dir, seatc);
        for (int k = 0; k < 8; k++) seat(D(sl[k]), (int)-flip, dir, seatc);
        partition(D(8.82), -IN_HW, IN_HW, true); partition(D(9.86), -IN_HW, IN_HW, true);
        bx(-0.29, 0.29, IN_FLOOR + 0.004, IN_FLOOR + 0.012, D(8.82), D(9.86), lino);
        // toilet compartment on the left of the smoker, with its door
        double tx = flip * -IN_HW, ti = flip * -0.36;
        bx(tx, ti, IN_FLOOR, IN_CEIL - 0.04, D(9.90), D(11.05), part);
        bx(ti - flip * 0.005, ti + flip * 0.012, IN_FLOOR + 0.05, IN_FLOOR + 1.95, D(10.20), D(10.85), scale(part, 0.86));
        const double er[3] = {10.75, 11.70, 12.70}, el[2] = {11.95, 12.85};
        for (double e : er) seat(D(e), (int)flip, dir, seatLo);
        for (double e : el) seat(D(e), (int)-flip, dir, seatLo);
        rack(m_min(D(2.5), D(8.7)), m_max(D(2.5), D(8.7))); rack(m_min(D(11.2), D(13.3)), m_max(D(11.2), D(13.3)));
    } else if (i == 1) {
        for (int k = 0; k < 10; k++) for (int sd = -1; sd <= 1; sd += 2) seat(14.98 + k * 0.893, sd, 1, seatc);
        rack(14.1, 23.3);
    } else {
        // ---- the tavern-lounge ----
        const Col leather = rgb(0.46, 0.15, 0.12), tableTop = rgb(0.86, 0.81, 0.68), mahog = rgb(0.30, 0.11, 0.08), panel = rgb(0.86, 0.66, 0.28), steelc = rgb(0.70, 0.72, 0.74);
        auto bench = [&](double d, int sd, double dir, double xin) {              // a booth bench across the car, its back at d
            double xa = sd * xin, xb = sd * 1.24;
            bx(xa, xb, IN_FLOOR + 0.28, IN_FLOOR + 0.45, d, d - dir * 0.46, leather);
            bx(xa, xb, IN_FLOOR + 0.40, IN_FLOOR + 1.02, d, d + dir * 0.07, scale(leather, 0.9));
            bx(xa, xb, IN_FLOOR, IN_FLOOR + 0.28, d - dir * 0.04, d - dir * 0.40, rgb(0.14, 0.10, 0.09));
        };
        auto table = [&](double a, double b, int sd, double xin) {
            bx(sd * xin, sd * 1.24, IN_FLOOR + 0.70, IN_FLOOR + 0.74, a, b, tableTop);
            bx(sd * xin, sd * 1.24, IN_FLOOR + 0.67, IN_FLOOR + 0.70, a - 0.01, b + 0.01, mahog);
            bx(sd * (xin + 0.35), sd * (xin + 0.43), IN_FLOOR, IN_FLOOR + 0.67, (a + b) / 2 - 0.04, (a + b) / 2 + 0.04, chrome);
        };
        // right side: three booths, the benches back to back between them
        const double tr[3][2] = {{24.92, 25.50}, {26.72, 27.40}, {28.60, 29.28}};
        for (const double* t : tr) { table(t[0], t[1], 1, 0.42); bench(t[0] - 0.50, 1, -1, 0.30); bench(t[1] + 0.50, 1, 1, 0.30); }
        // left side: the long curved settee at the forward end, then two booths
        bx(-1.24, -0.78, IN_FLOOR + 0.28, IN_FLOOR + 0.45, 24.40, 26.10, leather); bx(-1.24, -1.14, IN_FLOOR + 0.40, IN_FLOOR + 1.02, 24.40, 26.10, scale(leather, 0.9));
        bx(-1.24, -0.42, IN_FLOOR + 0.28, IN_FLOOR + 0.45, 24.10, 24.56, leather); bx(-1.24, -0.42, IN_FLOOR + 0.40, IN_FLOOR + 1.02, 24.03, 24.10, scale(leather, 0.9));
        bx(-1.24, -0.42, IN_FLOOR, IN_FLOOR + 0.28, 24.10, 26.10, rgb(0.14, 0.10, 0.09));
        const double tl[2][2] = {{26.72, 27.30}, {28.42, 29.00}};
        for (const double* t : tl) { table(t[0], t[1], -1, 0.42); bench(t[0] - 0.50, -1, -1, 0.30); bench(t[1] + 0.50, -1, 1, 0.30); }
        // the bar: its counter curves out from the left wall and runs back along the car; the passage is on the right
        const double bar[7][2] = {{-1.26, 30.30}, {-0.80, 30.32}, {-0.42, 30.47}, {-0.14, 30.78}, {0.04, 31.20}, {0.10, 31.70}, {0.10, 32.95}};
        const double top = IN_FLOOR + 1.07;
        for (int k = 0; k + 1 < 7; k++) {
            V3 a = P(bar[k][0], 0, bar[k][1]), b = P(bar[k + 1][0], 0, bar[k + 1][1]), dv = b - a;
            V3 out = normalize(V3{dv.z, 0, -dv.x});                                // toward the customers: forward and to the right
            if (out.x < 0 && out.z > 0) out = out * -1.0;
            V3 front = P(1.0, 2.0, 29.5);
            auto Q = [&](V3 p, double y, double o) { V3 q = p + out * o; q.y = y; return q; };
            face(Q(a, IN_FLOOR, 0), Q(b, IN_FLOOR, 0), Q(b, top - 0.06, 0), Q(a, top - 0.06, 0), mahog, front);       // the front, framed in mahogany
            V3 ia = a + dv * 0.08, ib = a + dv * 0.92;
            for (int r = 0; r < 2; r++)                                            // two rows of yellow panels
                face(Q(ia, IN_FLOOR + 0.16 + r * 0.44, 0.012), Q(ib, IN_FLOOR + 0.16 + r * 0.44, 0.012), Q(ib, IN_FLOOR + 0.52 + r * 0.44, 0.012), Q(ia, IN_FLOOR + 0.52 + r * 0.44, 0.012), panel, front);
            face(Q(a, IN_FLOOR, 0.16), Q(b, IN_FLOOR, 0.16), Q(b, IN_FLOOR + 0.13, 0.16), Q(a, IN_FLOOR + 0.13, 0.16), rgb(0.30, 0.32, 0.25), front);   // the step it stands on
            face(Q(a, IN_FLOOR + 0.13, 0.16), Q(b, IN_FLOOR + 0.13, 0.16), Q(b, IN_FLOOR + 0.13, 0), Q(a, IN_FLOOR + 0.13, 0), rgb(0.33, 0.35, 0.27), P(0, 4, 30));
            face(Q(a, top, 0.07), Q(b, top, 0.07), Q(b, top, -0.34), Q(a, top, -0.34), tableTop, P(0, 4, 31));            // the top
            face(Q(a, top - 0.07, 0.08), Q(b, top - 0.07, 0.08), Q(b, top + 0.005, 0.08), Q(a, top + 0.005, 0.08), mahog, front);   // its nosing
            face(Q(a, IN_FLOOR, -0.34), Q(b, IN_FLOOR, -0.34), Q(b, top, -0.34), Q(a, top, -0.34), scale(mahog, 0.8), P(-0.8, 2, 32));
        }
        bx(-1.26, -0.84, IN_FLOOR, IN_FLOOR + 0.95, 30.45, 32.95, rgb(0.16, 0.10, 0.09));       // the back bar: cupboards, stove and shelves in stainless steel
        bx(-1.26, -0.80, IN_FLOOR + 0.95, IN_FLOOR + 0.99, 30.45, 32.95, steelc);
        bx(-1.26, -1.20, IN_FLOOR + 0.99, IN_FLOOR + 1.95, 30.45, 32.95, steelc);
        bx(-1.26, -0.86, IN_FLOOR + 1.50, IN_FLOOR + 1.53, 31.50, 32.95, steelc);
        bx(-1.26, -0.86, IN_FLOOR + 0.99, IN_FLOOR + 1.30, 30.50, 31.35, scale(steelc, 0.8));   // the stove
        bx(-1.26, -0.90, IN_FLOOR, IN_FLOOR + 1.55, 33.00, 33.45, rgb(0.72, 0.72, 0.68));       // water heater
        bx(1.26, 1.16, IN_FLOOR + 1.62, IN_FLOOR + 1.66, 30.9, 33.3, chrome);                   // coat rack and hat rack on the right wall
        bx(1.26, 0.98, IN_FLOOR + 1.82, IN_FLOOR + 1.84, 30.9, 33.3, chrome);
        // the ring of lights over the bar
        for (int k = 0; k < 6; k++) { double a = PI * (0.15 + 0.14 * k); bx(-0.55 + 0.75 * m_cos(a) - 0.06, -0.55 + 0.75 * m_cos(a) + 0.06, IN_CEIL - 0.06, IN_CEIL - 0.04, 31.6 - 1.2 * m_sin(a) - 0.06, 31.6 - 1.2 * m_sin(a) + 0.06, lampc); }
    }
    // Indoors the light comes from all round, off the ceiling and through the windows: turn
    // every face's normal most of the way up, so nothing is left in the dark that the sky
    // would light out of doors.
    for (int k = 0; k < mb.v.n; k++) {
        V3 n = normalize(V3{mb.v[k].n[0] * 0.3, mb.v[k].n[1] * 0.3 + 1.0, mb.v[k].n[2] * 0.3});
        if (mb.v[k].c[3] == 255) {                                   // dimmer indoors than out (lamps and glass apart), and the light colours flatter
            double r = mb.v[k].c[0] / 255.0, gq = mb.v[k].c[1] / 255.0, b = mb.v[k].c[2] / 255.0, lum = 0.30 * r + 0.59 * gq + 0.11 * b;
            double flat = lum > 0.30 ? m_min(0.45, (lum - 0.30) * 1.1) : 0, gain = 0.58 - 0.10 * m_max(0.0, lum - 0.40);
            mb.v[k].c[0] = (u8)((r + (lum - r) * flat) * gain * 255); mb.v[k].c[1] = (u8)((gq + (lum - gq) * flat) * gain * 255); mb.v[k].c[2] = (u8)((b + (lum - b) * flat) * gain * 255);
        }
        mb.v[k].n[0] = (float)n.x; mb.v[k].n[1] = (float)n.y; mb.v[k].n[2] = (float)n.z;
    }
    return mb.finish();
}

// A trolley pole of length L from its base (the origin) along +z, with the shoe at its end.
Mesh train_pole_mesh(double L, Col c) {
    MeshBuilder mb;
    stick(mb, V3{0, 0, 0}, V3{0, 0, L * 0.55}, 0.065, c);               // the pole tapers toward its end
    stick(mb, V3{0, 0, L * 0.55}, V3{0, 0, L - 0.10}, 0.045, c);
    stick(mb, V3{0, 0, L - 0.16}, V3{0, 0.06, L + 0.02}, 0.03, c);      // the harp
    stick(mb, V3{0, 0.05, L - 0.12}, V3{0, 0.07, L + 0.10}, 0.06, rgb(0.50, 0.36, 0.20));   // the shoe, riding under the wire
    return mb.finish();
}
// The raised pole of body section i, if it has one: its base on the roof and where it rests on
// its hook (in the section's own coordinates), and how far its base is behind the train's front.
bool train_pole(int i, V3& base, V3& rest, double& behind) {
    const double pole[4][2] = {{9.30, 12.90}, {0, 0}, {29.80, 33.30}, {0, 0}};
    if (i < 0 || i > 3 || pole[i][0] == 0) return false;
    double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5;
    base = V3{0, FAIRING_Y + 0.20, pole[i][0] - mid}; rest = V3{0, TRAIN_POLE_TIP, pole[i][1] - mid}; behind = pole[i][0];
    return true;
}
V3 train_headlamp() { return V3{0, 3.43, 0.42 - (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5 - 0.06}; }      // (where train_build puts the lamp's glow)
void train_build(TrainMeshes& m) {
    {
        // the headlight in the forehead of the leading end, and the two markers at the trailing end
        double mid0 = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5, mid3 = (TRUCK_POS[TRAIN_TRUCKS - 2] + TRUCK_POS[TRAIN_TRUCKS - 1]) * 0.5;
        MeshBuilder h, t;
        // (each a soft round glow, bright at the lamp and gone at its edge, turned to the eye as it is drawn and seen only from before the lamp: gfx.h, halo)
        halo_cored(h, V3{0, 3.43, 0.42 - mid0 - 0.06}, HALO_BEAM, V3{0, 0, -1}, 1.15, rgb(1.0, 0.94, 0.72), 0.85, 0.30, rgb(1.0, 0.98, 0.88));
        for (int sd = -1; sd <= 1; sd += 2) halo_cored(t, V3{sd * 0.31, 3.40, T - 0.42 - mid3 + 0.10}, HALO_BEAM, V3{0, 0, 1}, 0.34, rgb(1.0, 0.10, 0.05), 0.75, 0.10, rgb(1.0, 0.25, 0.15), 12);
        m.headHalo = h.ib.n;
        // the beam itself: a cone from the lamp in the forehead, widening and falling to the track some way ahead
        {
            const int S = 12, N = 6;
            V3 apex = {0, 3.43, 0.42 - mid0 - 0.10}, far = {0, 0.9, 0.42 - mid0 - 48};
            for (int k = 0; k < N; k++) {
                double u0 = (double)k / N, u1 = (double)(k + 1) / N, r0 = 0.16 + 4.2 * u0, r1 = 0.16 + 4.2 * u1;
                V3 c0 = apex + (far - apex) * u0, c1 = apex + (far - apex) * u1;
                Col a0 = rgb(1.0, 0.94, 0.74, 0.040 * (1 - u0) * (1 - u0)), a1 = rgb(1.0, 0.94, 0.74, 0.040 * (1 - u1) * (1 - u1));
                for (int q = 0; q < S; q++) {
                    double p0 = 2 * PI * q / S, p1 = 2 * PI * (q + 1) / S;
                    V3 n = {m_cos(p0), m_sin(p0), 0};
                    u32 v = h.vert(c0 + V3{r0 * m_cos(p0), r0 * m_sin(p0) * 0.6, 0}, n, a0); h.vert(c0 + V3{r0 * m_cos(p1), r0 * m_sin(p1) * 0.6, 0}, n, a0);
                    h.vert(c1 + V3{r1 * m_cos(p1), r1 * m_sin(p1) * 0.6, 0}, n, a1); h.vert(c1 + V3{r1 * m_cos(p0), r1 * m_sin(p0) * 0.6, 0}, n, a1);
                    h.tri(v, v + 1, v + 2, true); h.tri(v, v + 2, v + 3, true);
                }
            }
        }
        m.headGlow = h.finish(); m.tailGlow = t.finish();
    }
    m.pole = train_pole_mesh(TRAIN_POLE_LEN, IRON);
    for (int i = 0; i < TRAIN_TRUCKS - 1; i++) { m.body[i] = build_body(i, true); m.bodyDown[i] = build_body(i, false); m.interior[i] = build_interior(i); }
    m.interiorIn = build_interior(0, true);
    m.cab = build_cab(m);
    for (int k = 0; k < 4; k++) m.needle[k] = build_needle(k);
    build_gauge_hud(m);
    // a truck: 28 in wheels on a 7 ft 1 in wheelbase, outside frames, motors between the axles
    MeshBuilder mb;
    Col steel = rgb(0.30, 0.30, 0.31), tyre = rgb(0.42, 0.42, 0.44);
    for (int a = -1; a <= 1; a += 2) {
        double z = a * 1.08;
        cyl(mb, 0, -0.62, 0.62, z, 0.355, 0.07, steel, steel, steel);
        for (int sd = -1; sd <= 1; sd += 2) {
            cyl(mb, 0, sd * 0.66, sd * 0.79, z, 0.355, 0.355, tyre, IRON, IRON);
            box(mb, V3{sd * 0.96 - 0.11, 0.21, z - 0.17}, V3{sd * 0.96 + 0.11, 0.50, z + 0.17}, IRON);       // journal box
            box(mb, V3{sd * 0.96 - 0.07, 0.50, z - 0.10}, V3{sd * 0.96 + 0.07, 0.66, z + 0.10}, DARK);       // spring
        }
        box(mb, V3{-0.50, 0.16, z - a * 0.75}, V3{0.50, 0.60, z - a * 0.18}, DARK);                           // motor
    }
    for (int sd = -1; sd <= 1; sd += 2) {
        box(mb, V3{sd * 0.96 - 0.06, 0.60, -1.52}, V3{sd * 0.96 + 0.06, 0.74, 1.52}, IRON);                  // side frame
        box(mb, V3{sd * 0.96 - 0.09, 0.30, -0.34}, V3{sd * 0.96 + 0.09, 0.62, 0.34}, DARK);                  // bolster springs
        stick(mb, V3{sd * 0.96, 0.60, -0.36}, V3{sd * 0.96, 0.36, -0.90}, 0.07, IRON);                      // equaliser
        stick(mb, V3{sd * 0.96, 0.60, 0.36}, V3{sd * 0.96, 0.36, 0.90}, 0.07, IRON);
        box(mb, V3{sd * 1.10 - 0.05, 0.20, -0.85}, V3{sd * 1.10 + 0.05, 0.28, 0.85}, rgb(0.24, 0.18, 0.13)); // third-rail beam
    }
    box(mb, V3{-0.92, 0.56, -0.24}, V3{0.92, 0.86, 0.24}, DARK);                                             // bolster
    m.truck = mb.finish();
    MeshBuilder gw;                                     // canvas diaphragm at each articulation: well inside the body's outline, so only a dark gap shows
    box(gw, V3{-1.02, 1.00, -0.26}, V3{1.02, 3.36, 0.26}, DARK);
    m.gangway = gw.finish();
}
