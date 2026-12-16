#include "train.h"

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
    double drive = train_tractive(t.v, t.lever) - SPEC.mass * 9.81 * g;
    double brake = t.emergency ? SPEC.mass * SPEC.emergency : t.lever < 0 ? -t.lever * SPEC.mass * SPEC.brake : 0;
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
            word("NORTH", false, 16.75, 17.85, 2.89, 3.13, 0.038); word("SHORE", false, 18.30, 19.34, 2.89, 3.13, 0.038);
            word("LINE", false, 19.82, 20.53, 2.89, 3.13, 0.038);
            out = 0.012; flash(mb, S, hint, 16.40, 14.16, 3.0, 2, WHITE); flash(mb, S, hint, 20.85, 23.10, 3.0, 2, WHITE);
        } else {
            window(24.45, 25.46, WIN_Y0, WIN_Y1, glass); window(26.65, 27.65, WIN_Y0, WIN_Y1, glass); window(28.83, 29.84, WIN_Y0, WIN_Y1, glass);
            word("NORTH", false, 26.94, 28.04, 2.89, 3.13, 0.038); word("SHORE", false, 28.48, 29.53, 2.89, 3.13, 0.038);
            word("LINE", false, 30.00, 30.74, 2.89, 3.13, 0.038);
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

// What the motorman sees of his own train, after photographs of the cabs of 801 and 802 at the
// Illinois Railway Museum supplied by the project owner: the lining and posts painted cream; over
// the windscreen a board of four gauges (ammeter, speedometer to 130 mph, two air gauges) tilted
// toward him, and beside it over the corner panel a black panel of five rotary snap switches with
// fuse boxes above; a red-framed notice between them; switch boxes for the fan and the markers on
// the post to his left; under the window the Westinghouse controller, a tall cream cabinet with
// its handle and black knob, and to its right the brake valve, black, on a cream pedestal with its
// pipes; a pedal casting on the floor by the door; a fan. Drawn in place of the front section in
// the cab view. Positions and sizes are read off the photographs, not measured; the lettering on
// the panels is left out.
const double CAB_FLOOR = 1.25;
// The gauges, for their needles (drawn by the simulator): centre, the board's own right and up, in the
// front section's coordinates. 0 ammeter, 1 speedometer, 2 the duplex air gauge, 3 brake cylinder.
static V3 GAUGE_C[4], GAUGE_R, GAUGE_U; static const double GAUGE_RAD = 0.078;
bool train_cab_gauge(int k, V3& c, V3& right, V3& up, double& r) {
    if (k < 0 || k > 3) return false;
    c = GAUGE_C[k]; right = GAUGE_R; up = GAUGE_U; r = GAUGE_RAD; return true;
}
// a flat disc of n sides facing nrm, in the plane of (ax, ay)
static void cab_disc(MeshBuilder& mb, V3 c, V3 ax, V3 ay, double r, Col col, int n = 16) {
    V3 nrm = cross(ax, ay);
    u32 v = mb.vert(c, nrm, col);
    for (int j = 0; j <= n; j++) { double a = 2 * PI * j / n; mb.vert(c + ax * (r * m_cos(a)) + ay * (r * m_sin(a)), nrm, col); }
    for (int j = 0; j < n; j++) mb.tri(v, v + 1 + (u32)j, v + 2 + (u32)j);
}
// a flat rectangle in that plane, from (u0, v0) to (u1, v1) about c
static void cab_plate(MeshBuilder& mb, V3 c, V3 ax, V3 ay, double u0, double u1, double v0, double v1, Col col) {
    mb.quad(c + ax * u0 + ay * v0, c + ax * u1 + ay * v0, c + ax * u1 + ay * v1, c + ax * u0 + ay * v1, col);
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
static Mesh build_cab(Mesh* dials) {
    MeshBuilder mb, gb;          // gb: the dials' faces, which have a lamp over them after dark
    const double mid = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5;
    const Col cream = rgb(0.80, 0.78, 0.66), creamLo = rgb(0.68, 0.66, 0.56), creamHi = rgb(0.86, 0.84, 0.73), dark = rgb(0.10, 0.10, 0.11), black = rgb(0.05, 0.05, 0.06);
    const Col alu = rgb(0.72, 0.73, 0.74), white = rgb(0.90, 0.89, 0.84), porcelain = rgb(0.88, 0.86, 0.78), red = rgb(0.62, 0.12, 0.10), floorc = rgb(0.20, 0.19, 0.18);
    double out = -0.06;
    V3 hint = {0, 0, 1};
    auto F = [&](double u, double y) { return nose_pt(1, 0, mid, u, y, out); };
    auto strip = [&](double u0, double u1, double y0, double y1, Col c, bool blend) {
        for (int k = 0; k < 10; k++)
            for (int j = 0; j < 3; j++)
                rect(mb, F, hint, u0 + (u1 - u0) * k / 10, u0 + (u1 - u0) * (k + 1) / 10, y0 + (y1 - y0) * j / 3, y0 + (y1 - y0) * (j + 1) / 3, c, blend);
    };
    auto E = [&](double x, double y, double e) { return V3{x, y, e - mid}; };       // x to the right, y above the rail, e metres back from the nose
    // Round the nose from one side to the other (u runs to the train's left as seen from in front,
    // so the motorman's side is negative): the lining below and above the band of windows, and in
    // the band the posts: between the three flat panes, the corner posts, the door's stiles either
    // side of its window on the motorman's side, and what stands behind the windows on both.
    const double UE = 1.39, uDa = nose_u(1.22), uDb = nose_u(1.32), uDc = nose_u(1.74), uDd = nose_u(1.86), uW = nose_u(1.19);
    for (int k = 0; k < 24; k++) {
        double u0 = -UE + 2 * UE * k / 24, u1 = -UE + 2 * UE * (k + 1) / 24;
        for (int j = 0; j < 3; j++) {
            rect(mb, F, hint, u0, u1, CAB_FLOOR - 0.3 + (WIN_Y0 - CAB_FLOOR + 0.3) * j / 3, CAB_FLOOR - 0.3 + (WIN_Y0 - CAB_FLOOR + 0.3) * (j + 1) / 3, j == 2 ? cream : creamLo);
            rect(mb, F, hint, u0, u1, WIN_Y1 + (3.35 - WIN_Y1) * j / 3, WIN_Y1 + (3.35 - WIN_Y1) * (j + 1) / 3, j == 0 ? cream : creamLo);
        }
    }
    const double post[8][2] = {{-UE, -uDd}, {-uDd, -uDc}, {-uDb, -uDa}, {-uDa, -0.98}, {-0.42, -0.34}, {0.34, 0.42}, {0.98, uW}, {uDd, UE}};
    for (const double* q : post) strip(q[0], q[1], WIN_Y0, WIN_Y1, cream, false);
    // a dark rubber round each of the motorman's panes, and the sill under them
    out = -0.075;
    const double rub[4] = {-0.98, -0.42, -0.34, 0.34};
    for (double u : rub) strip(u - 0.012, u + 0.012, WIN_Y0, WIN_Y1, dark, false);
    strip(-0.98, 0.34, WIN_Y0 - 0.025, WIN_Y0 + 0.004, creamHi, false); strip(-0.98, 0.34, WIN_Y1 - 0.004, WIN_Y1 + 0.02, creamLo, false);
    out = -0.06;
    // from where the taper ends back to the first coach window
    for (int sd = -1; sd <= 1; sd += 2) {
        double x = sd * (HW - 0.07), z0 = 2.04 - mid, z1 = 2.34 - mid;
        V3 a = {x, WIN_Y0, z0}, b = {x, WIN_Y0, z1}, cc = {x, WIN_Y1, z1}, d = {x, WIN_Y1, z0};
        if (sd > 0) mb.quad(b, a, d, cc, creamLo); else mb.quad(a, b, cc, d, creamLo);
    }
    // the floor
    mb.quad(E(0.20, CAB_FLOOR + 0.005, 0.50), E(1.25, CAB_FLOOR + 0.005, 0.50), E(1.25, CAB_FLOOR + 0.005, 1.95), E(0.20, CAB_FLOOR + 0.005, 1.95), floorc);

    // ---- the controller: Westinghouse's cabinet, tall and narrow with a rounded top, under the left of the window ----
    const double cx0 = 0.36, cx1 = 0.62, ce0 = 0.66, ce1 = 0.98, ctop = 2.02;
    box(mb, E(cx0, CAB_FLOOR, ce0), E(cx1, ctop - 0.05, ce1), cream);
    box(mb, E(cx0 + 0.02, ctop - 0.05, ce0 + 0.02), E(cx1 - 0.02, ctop, ce1 - 0.02), creamHi);       // the cap
    box(mb, E(cx0 + 0.05, 1.56, ce1), E(cx1 - 0.05, 1.63, ce1 + 0.006), alu);                          // the maker's plate, on the side toward the seat
    cyl(mb, 2, ce0 + 0.07 - mid, ce0 + 0.13 - mid, cx0 + 0.07, ctop + 0.015, 0.022, dark, dark, dark);   // the reverser's key socket
    // its handle: a cast arm on a boss at the cap's middle, reaching back and to the right, with a black ball for the hand
    V3 boss = E((cx0 + cx1) / 2, ctop, (ce0 + ce1) / 2 - 0.02), grip = E(cx1 + 0.10, ctop + 0.085, ce1 + 0.02);
    box(mb, boss + V3{-0.045, 0, -0.045}, boss + V3{0.045, 0.05, 0.045}, creamHi);
    stick(mb, boss + V3{0, 0.05, 0}, grip + V3{0, -0.025, 0}, 0.045, creamHi);
    stick(mb, grip + V3{0, -0.04, 0}, grip + V3{0, 0.03, 0}, 0.022, dark);
    box(mb, grip + V3{-0.028, 0.025, -0.028}, grip + V3{0.028, 0.08, 0.028}, black);                  // the knob
    // ---- the brake valve: black, on a cream pedestal, pipes down to the floor ----
    const double bx = 0.83, be = 0.80;
    stick(mb, E(bx, CAB_FLOOR, be), E(bx, 1.84, be), 0.12, cream);
    box(mb, E(bx - 0.09, 1.84, be - 0.09), E(bx + 0.09, 1.90, be + 0.09), cream);                      // the pipe bracket
    box(mb, E(bx - 0.085, 1.90, be - 0.10), E(bx + 0.085, 2.02, be + 0.07), black);                    // the valve
    box(mb, E(bx + 0.085, 1.93, be - 0.06), E(bx + 0.17, 2.00, be + 0.02), black);                     // its side portion
    stick(mb, E(bx, 2.02, be - 0.01), E(bx, 2.10, be - 0.01), 0.07, black);                           // the handle's socket (the handle is the motorman's own, and off)
    box(mb, E(bx - 0.045, 2.10, be - 0.055), E(bx + 0.045, 2.125, be + 0.035), black);
    stick(mb, E(bx - 0.07, CAB_FLOOR, be + 0.05), E(bx - 0.07, 1.86, be + 0.05), 0.035, cream);       // pipes
    stick(mb, E(bx + 0.06, CAB_FLOOR, be + 0.07), E(bx + 0.06, 1.86, be + 0.07), 0.03, cream);
    stick(mb, E(bx + 0.06, 1.70, be + 0.07), E(bx + 0.20, 1.78, be - 0.05), 0.03, cream);
    // ---- by the door: the pedal casting on the floor, and the grab handle on the panel's edge ----
    box(mb, E(1.00, CAB_FLOOR, 0.80), E(1.17, 1.62, 1.04), cream);
    mb.quad(E(0.99, 1.30, 1.05), E(1.16, 1.30, 1.05), E(1.16, 1.56, 1.14), E(0.99, 1.56, 1.14), creamHi);   // the pedal
    stick(mb, E(1.20, 1.55, 1.20), E(1.20, 2.05, 1.20), 0.022, creamHi);
    stick(mb, E(1.20, 1.55, 1.20), E(1.235, 1.55, 1.20), 0.02, creamHi); stick(mb, E(1.20, 2.05, 1.20), E(1.235, 2.05, 1.20), 0.02, creamHi);
    // the motorman's seat (photographs of 801): a round cloth cushion on a post, a small padded back
    const Col cloth = rgb(0.62, 0.52, 0.38);
    double sz = 1.62 - mid;
    box(mb, V3{0.66, CAB_FLOOR, sz - 0.04}, V3{0.74, 1.72, sz + 0.04}, creamLo);
    box(mb, V3{0.49, 1.72, sz - 0.22}, V3{0.91, 1.82, sz + 0.22}, cloth);
    box(mb, V3{0.51, 1.96, sz + 0.20}, V3{0.89, 2.30, sz + 0.28}, cloth);
    stick(mb, V3{0.70, 1.74, sz + 0.20}, V3{0.70, 2.00, sz + 0.25}, 0.04, creamLo);

    // ---- over the windscreen: the gauge board, tilted down toward the motorman's eye ----
    V3 eye = E(CAB_EYE_X, CAB_EYE_Y, CAB_EYE_D);
    auto N = [&](double x, double y, double in) { return nose_pt(1, 0, mid, -x, y, -in); };       // a point `in` metres inside the lining, x to the right (the front leans back above the windows, so what hangs there hangs from the lining)
    // The header over the windscreen leans back with the front, from the window's top up to the ceiling (the interior model
    // has it, in the deep shade it keeps the compartment in): here it is in the cab's own cream, with the ceiling behind it,
    // and the gauge board and the switch panel are mounted on it, as they are.
    const double HE0 = 0.80, HE1 = 1.31, HY0 = WIN_Y1, HY1 = 3.31;
    V3 hA = E(-0.218, HY0, HE0), hB = E(0.86, HY0, HE0), hC = E(1.10, HY1, HE1), hD = E(0.26, HY1, HE1);
    V3 gn = normalize(cross(hB - hA, hD - hA)); if (gn.z < 0) gn = gn * -1.0;                    // toward the motorman, and down
    V3 gr = normalize(cross(V3{0, 1, 0}, gn)), gu = cross(gn, gr);
    { V3 o = gn * 0.02; mb.quad(hA + o, hB + o, hC + o, hD + o, cream);
      V3 hE = E(1.27, HY0, HE0 + 0.10), hF = E(1.27, HY1, HE1); mb.quad(hB + o, hE + o, hF + o, hC + o, creamLo);      // its cheek over the corner panel and the door
      mb.quad(E(0.26, HY1 - 0.02, HE1), E(1.27, HY1 - 0.02, HE1), E(1.27, HY1 - 0.02, 1.90), E(0.26, HY1 - 0.02, 1.90), creamLo); }      // the ceiling
    // The interior model keeps the compartment's own walls in deep shade (it is drawn by the car's lamps, and the cab has
    // none burning): here they are again in the cab's cream, just inside those faces, in the daylight the rest of the cab has.
    {
        const V3 ctr = E(0.75, 2.3, 1.5);
        auto cover = [&](V3 a, V3 b, V3 c, V3 d, Col col) {
            V3 n = normalize(cross(b - a, c - a) + cross(c - a, d - a));
            if (dot(n, ctr - a) < 0) { V3 t = b; b = d; d = t; n = n * -1.0; }
            V3 o = n * 0.03; mb.quad(a + o, b + o, c + o, d + o, col);
        };
        const double en[5] = {0.55, 0.68, 0.95, 1.31, 1.90}, wn[5] = {0.64, 0.78, 0.96, 1.10, 1.255}, CY = 3.31, PX = 0.26, G0 = 2.05, G1 = 2.75;
        cover(E(-0.38, CAB_FLOOR, en[0]), E(wn[0], CAB_FLOOR, en[0]), E(wn[0], WIN_Y0, en[0]), E(-0.38, WIN_Y0, en[0]), creamLo);      // under the windscreen
        for (int k = 0; k < 4; k++)                                                                                                // below the side windows, and the door's lower panel
            cover(E(wn[k], CAB_FLOOR, en[k]), E(wn[k + 1], CAB_FLOOR, en[k + 1]), E(wn[k + 1], WIN_Y0, en[k + 1]), E(wn[k], WIN_Y0, en[k]), creamLo);
        cover(E(wn[3], WIN_Y1, en[3]), E(wn[4], WIN_Y1, en[4]), E(wn[4], CY, en[4]), E(wn[3], CY, en[3]), cream);                  // over the door
        cover(E(0.86, WIN_Y1, 0.80), E(wn[3], WIN_Y1, 1.31), E(wn[3], CY, 1.31), E(wn[3], CY, 1.31), creamLo);                     // the header's cheek
        cover(E(PX, CAB_FLOOR, 1.90), E(wn[4], CAB_FLOOR, 1.90), E(wn[4], CY, 1.90), E(PX, CY, 1.90), creamLo);                      // the partition behind the seat
        cover(E(PX, CAB_FLOOR, 1.31), E(PX, CAB_FLOOR, 1.90), E(PX, G0, 1.90), E(PX, G0, 1.31), creamLo);                            // the compartment's door, below its glass
        cover(E(PX, G1, 1.31), E(PX, G1, 1.90), E(PX, CY, 1.90), E(PX, CY, 1.31), cream);                                          // and above it
        const double de[4] = {0.55, 0.68, 0.80, 1.31}, dx[4] = {-0.38, -0.33, -0.2176, 0.26};                                      // the glazed partition running forward to the post
        for (int k = 0; k < 3; k++) cover(E(dx[k], CAB_FLOOR, de[k]), E(dx[k + 1], CAB_FLOOR, de[k + 1]), E(dx[k + 1], G0, de[k + 1]), E(dx[k], G0, de[k]), creamLo);
        cover(E(dx[2], WIN_Y1, de[2]), E(PX, G1, 1.31), E(PX, CY, 1.31), E(PX, CY, 1.31), cream);                                  // its top, up under the header
    }
    auto onHeader = [&](double x, double y) { return E(x, y, HE0 + (y - HY0) / (HY1 - HY0) * (HE1 - HE0)) + gn * 0.035; };
    V3 gc = onHeader(0.585, 2.865);                                                          // the board's middle
    GAUGE_R = gr; GAUGE_U = gu;
    const double bw = 0.215, bh = 0.205, cut = 0.05;
    {   // the plate, corners rounded off: an octagon
        V3 n = gn; u32 v = mb.vert(gc, n, cream);
        const double oc[8][2] = {{-bw + cut, -bh}, {bw - cut, -bh}, {bw, -bh + cut}, {bw, bh - cut}, {bw - cut, bh}, {-bw + cut, bh}, {-bw, bh - cut}, {-bw, -bh + cut}};
        for (int k = 0; k <= 8; k++) mb.vert(gc + gr * oc[k % 8][0] + gu * oc[k % 8][1], n, k < 2 || k > 6 ? creamLo : cream);
        for (int k = 0; k < 8; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
    }
    for (int k = 0; k < 4; k++) {
        V3 c = gc + gr * ((k & 1) ? 0.107 : -0.107) + gu * ((k >> 1) ? -0.100 : 0.102) + gn * 0.004;
        GAUGE_C[k] = c + gn * 0.006;
        bool speedo = k == 1;
        cab_disc(mb, c, gr, gu, GAUGE_RAD + 0.016, alu, 20);                                   // the bezel
        cab_disc(gb, c + gn * 0.002, gr, gu, GAUGE_RAD, speedo ? rgb(0.07, 0.07, 0.08) : white, 20);
        // the graduations: a ring of marks round the dial (the ammeter's along its upper arc only)
        int marks = k == 0 ? 7 : speedo ? 14 : 11; double a0 = k == 0 ? -0.90 : -2.36, a1 = k == 0 ? 0.90 : 2.36;
        for (int q = 0; q < marks; q++) {
            double a = a0 + (a1 - a0) * q / (marks - 1); V3 d = gu * m_cos(a) + gr * m_sin(a), t = gr * m_cos(a) - gu * m_sin(a);
            double r0 = GAUGE_RAD * (q % 2 ? 0.80 : 0.72), r1 = GAUGE_RAD * 0.93, w = q % 2 ? 0.0022 : 0.0036;
            V3 o = c + gn * 0.003; Col mc = speedo ? white : dark;
            gb.quad(o + d * r0 - t * w, o + d * r0 + t * w, o + d * r1 + t * w, o + d * r1 - t * w, mc);
        }
        if (k == 0) { cab_disc(gb, c - gu * (GAUGE_RAD * 0.52) + gn * 0.003, gr, gu, GAUGE_RAD * 0.36, dark, 12); cab_disc(gb, c - gu * (GAUGE_RAD * 0.52) + gn * 0.004, gr, gu, GAUGE_RAD * 0.12, alu, 8); }   // the ammeter's movement, behind its black cover
        else cab_disc(gb, c + gn * 0.0035, gr, gu, GAUGE_RAD * 0.13, speedo ? rgb(0.25, 0.25, 0.26) : dark, 10);           // the hub
    }
    // ---- beside it, over the corner panel: the black panel of five rotary snap switches, fuse boxes above ----
    V3 sc = onHeader(1.04, 2.83) + gn * 0.05;
    V3 sn = gn, sr = gr, su = gu;
    cab_plate(mb, sc, sr, su, -0.165, 0.165, -0.155, 0.125, black);
    box(mb, sc - sr * 0.165 - su * 0.155 - sn * 0.05, sc + sr * 0.165 + su * 0.125 - sn * 0.002, rgb(0.08, 0.08, 0.09));
    const double sw[5][2] = {{-0.105, 0.045}, {0, 0.045}, {0.105, 0.045}, {-0.085, -0.080}, {0.085, -0.080}};
    for (int k = 0; k < 5; k++) {
        V3 c = sc + sr * sw[k][0] + su * sw[k][1] + sn * 0.004;
        cab_disc(mb, c, sr, su, 0.047, k == 3 ? rgb(0.62, 0.56, 0.42) : porcelain, 16);          // the base (one is of brass)
        cab_disc(mb, c + sn * 0.012, sr, su, 0.030, k == 3 ? rgb(0.52, 0.46, 0.34) : rgb(0.80, 0.78, 0.70), 12);
        double a = (k * 37 % 5) * 0.31 - 0.5; V3 d = su * m_cos(a) + sr * m_sin(a), t = sr * m_cos(a) - su * m_sin(a);      // the wing knob, each left as it was last turned
        V3 o = c + sn * 0.026;
        mb.quad(o - d * 0.026 - t * 0.008, o - d * 0.026 + t * 0.008, o + d * 0.026 + t * 0.008, o + d * 0.026 - t * 0.008, k == 3 ? white : porcelain);
        box(mb, o - sr * 0.008 - su * 0.008 - sn * 0.014, o + sr * 0.008 + su * 0.008, rgb(0.74, 0.72, 0.64));
    }
    cab_disc(mb, sc - su * 0.082 + sn * 0.004, sr, su * 1.5, 0.017, rgb(0.16, 0.16, 0.17), 10);    // the signal lamp between the lower two
    cab_disc(mb, sc - su * 0.082 + sn * 0.006, sr, su, 0.008, rgb(0.05, 0.05, 0.05), 8);
    // the fuse boxes over the switches, and a glass fuse in its clips on top
    V3 fb = sc + su * 0.205 - sn * 0.02;
    box(mb, fb - sr * 0.16 - su * 0.065 - sn * 0.03, fb - sr * 0.01 + su * 0.065 + sn * 0.03, rgb(0.07, 0.07, 0.08));
    box(mb, fb + sr * 0.01 - su * 0.065 - sn * 0.03, fb + sr * 0.165 + su * 0.065 + sn * 0.03, rgb(0.09, 0.09, 0.10));
    box(mb, fb - sr * 0.165 + su * 0.085 - sn * 0.03, fb + sr * 0.165 + su * 0.165 + sn * 0.04, rgb(0.07, 0.07, 0.08));
    stick(mb, fb - sr * 0.11 + su * 0.20 + sn * 0.0, fb + sr * 0.11 + su * 0.20 + sn * 0.0, 0.028, rgb(0.30, 0.24, 0.55));
    const double clip[2] = {-0.12, 0.12};
    for (double q : clip) box(mb, fb + sr * (q - 0.012) + su * 0.165 - sn * 0.02, fb + sr * (q + 0.012) + su * 0.215 + sn * 0.02, rgb(0.55, 0.45, 0.22));
    // the yellow-labelled box over the gauge board (the train telephone's), with its conduit
    V3 tb = gc + gu * 0.31;
    box(mb, tb - gr * 0.13 - gu * 0.075 - gn * 0.03, tb + gr * 0.13 + gu * 0.075 + gn * 0.03, rgb(0.08, 0.08, 0.09));
    cab_plate(mb, tb + gn * 0.032, gr, gu, -0.10, 0.10, -0.055, 0.055, rgb(0.80, 0.68, 0.16));
    cab_plate(mb, tb + gn * 0.034, gr, gu, -0.09, 0.09, -0.018, -0.004, rgb(0.86, 0.84, 0.78));
    stick(mb, tb - gr * 0.13, tb - gr * 0.40 + gu * 0.02, 0.035, creamLo);
    // the red-framed notice between the two
    V3 nc = gc + gr * 0.30 - gu * 0.19 - gn * 0.01;
    cab_plate(mb, nc, gr, gu, -0.075, 0.075, -0.07, 0.07, red); cab_plate(mb, nc + gn * 0.003, gr, gu, -0.058, 0.058, -0.053, 0.053, rgb(0.78, 0.68, 0.48));
    // conduit along the header over the window, and down the post
    for (int k = 0; k < 6; k++) stick(mb, N(0.30 + 0.12 * k, WIN_Y1 + 0.05, 0.075), N(0.30 + 0.12 * (k + 1), WIN_Y1 + 0.05, 0.075), 0.03, creamLo);
    stick(mb, N(0.345, WIN_Y1 + 0.05, 0.075), N(0.345, 2.02, 0.075), 0.022, creamLo);
    // ---- on the post to his left: the boxes for the fan's switch and the markers', a small meter below; and the fan ----
    for (int k = 0; k < 2; k++) {
        V3 o = N(0.38, 2.47 - 0.15 * k, 0.07);
        box(mb, o + V3{-0.055, -0.04, 0}, o + V3{0.055, 0.04, 0.05}, creamHi);
        box(mb, o + V3{-0.006, -0.02, 0.05}, o + V3{0.006, 0.012, 0.068}, alu);                        // its toggle
        mb.quad(o + V3{-0.04, 0.012, 0.051}, o + V3{0.04, 0.012, 0.051}, o + V3{0.04, 0.03, 0.051}, o + V3{-0.04, 0.03, 0.051}, dark);   // the name on it, as a dark bar
    }
    { V3 o = N(0.365, 2.125, 0.07); box(mb, o + V3{-0.055, -0.045, 0}, o + V3{0.055, 0.045, 0.06}, creamHi);
      mb.quad(o + V3{-0.04, -0.03, 0.061}, o + V3{0.04, -0.03, 0.061}, o + V3{0.04, 0.03, 0.061}, o + V3{-0.04, 0.03, 0.061}, white); }
    {   // the fan, in its wire guard, on a bracket at the left of the cab below the centre pane, 0.35 m clear of the wall under the windscreen (0.2.3: it stood in the glass; 0.2.4: in that wall; 0.2.21: 7 cm to the right, its guard's left edge stood in the glazed partition)
        V3 fc = E(0.13, 1.87, 0.90), fnn = normalize(eye - fc), fr = normalize(cross(V3{0, 1, 0}, fnn)), fu = cross(fnn, fr);
        for (int k = 0; k < 14; k++) { double a0 = 2 * PI * k / 14, a1 = 2 * PI * (k + 1) / 14; stick(mb, fc + fr * (0.13 * m_cos(a0)) + fu * (0.13 * m_sin(a0)), fc + fr * (0.13 * m_cos(a1)) + fu * (0.13 * m_sin(a1)), 0.008, dark); }
        for (int k = 0; k < 8; k++) { double a = 2 * PI * k / 8; stick(mb, fc + fnn * 0.03, fc + fr * (0.13 * m_cos(a)) + fu * (0.13 * m_sin(a)), 0.004, dark); }
        for (int k = 0; k < 4; k++) { double a = 2 * PI * k / 4 + 0.4; V3 d = fr * m_cos(a) + fu * m_sin(a), t = fu * m_cos(a) - fr * m_sin(a); mb.quad(fc - fnn * 0.01, fc + d * 0.10 - t * 0.035 - fnn * 0.02, fc + d * 0.115, fc + d * 0.10 + t * 0.035, rgb(0.14, 0.14, 0.15)); }
        cab_disc(mb, fc + fnn * 0.032, fr, fu, 0.03, rgb(0.55, 0.47, 0.25), 10);
        stick(mb, fc - fnn * 0.02, fc - fnn * 0.10 - fu * 0.10, 0.03, dark); stick(mb, fc - fnn * 0.10 - fu * 0.10, E(0.13, 1.70, 0.60), 0.025, dark);
    }
    // a fire extinguisher on the floor at the left, as in the photographs
    stick(mb, E(0.30, CAB_FLOOR, 1.30), E(0.30, 1.70, 1.30), 0.10, rgb(0.55, 0.10, 0.08));
    stick(mb, E(0.30, 1.70, 1.30), E(0.30, 1.78, 1.30), 0.04, alu);
    cab_daylight(mb); cab_daylight(gb);
    *dials = gb.finish();
    return mb.finish();
}
// a gauge's needle: a thin pointer of length 1 up its own y from a short tail, to be scaled by the gauge's radius
static Mesh build_needle(Col c) {
    MeshBuilder mb;
    mb.quad(V3{-0.045, -0.22, 0}, V3{0.045, -0.22, 0}, V3{0.012, 0.86, 0}, V3{-0.012, 0.86, 0}, c);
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
const double IN_FLOOR = 1.25, IN_HW = 1.27, IN_COVE = 3.02, IN_CEIL = 3.34;
static Mesh build_interior(int i) {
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
    if (endCar) {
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
    } else partition(d0, -IN_HW, IN_HW, true);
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

// a soft round glow facing along the train: bright at the lamp, gone at its edge
static void halo(MeshBuilder& mb, V3 c, double r, Col col, double strength) {
    V3 n = {0, 0, c.z < 0 ? -1.0 : 1.0};
    Col in = col, out = col; in.a = (u8)(strength * 255); out.a = 0;
    u32 v = mb.vert(c, n, in);
    for (int k = 0; k <= 16; k++) { double a = 2 * PI * k / 16; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
    for (int k = 0; k < 16; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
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
void train_build(TrainMeshes& m) {
    {
        // the headlight in the forehead of the leading end, and the two markers at the trailing end
        double mid0 = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5, mid3 = (TRUCK_POS[TRAIN_TRUCKS - 2] + TRUCK_POS[TRAIN_TRUCKS - 1]) * 0.5;
        MeshBuilder h, t;
        halo(h, V3{0, 3.43, 0.42 - mid0 - 0.06}, 1.15, rgb(1.0, 0.94, 0.72), 0.85); halo(h, V3{0, 3.43, 0.42 - mid0 - 0.07}, 0.30, rgb(1.0, 0.98, 0.88), 1.0);
        for (int sd = -1; sd <= 1; sd += 2) { halo(t, V3{sd * 0.31, 3.40, T - 0.42 - mid3 + 0.10}, 0.34, rgb(1.0, 0.10, 0.05), 0.75); halo(t, V3{sd * 0.31, 3.40, T - 0.42 - mid3 + 0.11}, 0.10, rgb(1.0, 0.25, 0.15), 1.0); }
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
    m.cab = build_cab(&m.dials);
    m.needle[0] = build_needle(rgb(0.06, 0.06, 0.07)); m.needle[1] = build_needle(rgb(0.92, 0.92, 0.88)); m.needle[2] = build_needle(rgb(0.72, 0.10, 0.08));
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
