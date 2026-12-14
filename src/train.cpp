#include "train.h"

// Davis-type resistance. ASSUMED coefficients: 1.3 lb/ton + 29 lb/axle journal and
// rolling, 0.03 lb/ton/mph flange, and a streamlined-front air term.
double train_resistance(double v) {
    v = m_abs(v);
    double tons = TRAIN_MASS / 907.2, mph = v / 0.44704, axles = 10;
    double lb = 1.3 * tons + 29 * axles + 0.03 * tons * mph + 0.0024 * 100 * mph * mph * 0.55
              + 0.00034 * 100 * mph * mph * 3 * 0.55;
    return lb * 4.448;
}
// Series motors without field shunting: full effort up to a base speed, then effort
// falling as 1/v^2 (ASSUMED shape). The base speed is whatever makes effort meet
// resistance at the published balancing speed.
static double start_effort() { return TRAIN_MASS * ROT_INERTIA * ACCEL_MAX; }
double train_base_speed() { return BALANCE_SPEED * m_sqrt(train_resistance(BALANCE_SPEED) / start_effort()); }
double train_tractive(double v, double lever) {
    if (lever <= 0) return 0;
    double vb = train_base_speed();
    v = m_abs(v);
    return lever * start_effort() * (v > vb ? vb * vb / (v * v) : 1);
}

Frame train_frame(const Train& t, const RouteData& rd, double behind) {
    Frame f = route_frame(rd, t.s - t.dir * behind);
    if (t.dir < 0) { f.t = f.t * -1.0; f.r = f.r * -1.0; }
    if (t.dir < 0) f.p = f.p + f.r * -route_southbound(rd, t.s - t.dir * behind);     // right-hand running: the other track coming back
    return f;
}
void train_step(Train& t, const RouteData& rd, double dt) {
    double g = 0;
    for (int i = 0; i < TRAIN_TRUCKS; i++) g += train_frame(t, rd, TRUCK_POS[i]).t.y;
    g /= TRAIN_TRUCKS;
    t.grade = g;
    double m = TRAIN_MASS * ROT_INERTIA;
    double drive = train_tractive(t.v, t.lever) - TRAIN_MASS * 9.81 * g;
    double brake = t.emergency ? TRAIN_MASS * BRAKE_EMERGENCY : t.lever < 0 ? -t.lever * TRAIN_MASS * BRAKE_SERVICE : 0;
    double resist = train_resistance(t.v) + brake;
    double a;
    if (t.v == 0 && m_abs(drive) <= resist) a = 0;                 // held at a stand
    else {
        double dir = t.v != 0 ? (t.v > 0 ? 1 : -1) : (drive > 0 ? 1 : -1);
        a = (drive - dir * resist) / m;
        double nv = t.v + a * dt;
        if (t.v != 0 && nv * t.v < 0) nv = 0;                      // resistance stops, never reverses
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
const double ROOF_Y = 3.70, FAIRING_Y = 3.84;       // end-car roof; raised roof (the 12 ft 7 in overall height)
const double SILL_Y = 1.04, BAND_Y = 1.22, BELT_Y = 1.84;
const double WIN_Y0 = 2.00, WIN_Y1 = 2.60, PIN_Y0 = 2.64, PIN_Y1 = 2.77, EAVE_Y = 3.25;
const double NOSE_LEN = 1.5, NOSE_POW = 2.6;        // plan of the rounded end: a superellipse
static const Col GREEN = {52, 158, 122, 255}, SALMON = {232, 98, 62, 255}, ROOFC = {46, 144, 110, 255},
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
static double roof_top(double d) {
    const double span[4][2] = {{7.25, 14}, {13, 24}, {23, 34.4}, {33.4, T - 7.25}};
    double k = 0;
    for (const double* sp : span) k = m_max(k, smooth01((d - sp[0]) / 0.25 + 1) * smooth01((sp[1] - d) / 0.25 + 1));
    return ROOF_Y + (FAIRING_Y - ROOF_Y) * k - 0.13 * (1 - smooth01(end_dist(d) / 1.3));
}
// plan of the end: half-width fraction at dn metres behind the foremost point
static double nose_q(double dn) { return dn < NOSE_LEN ? 1 - dn / NOSE_LEN : 0; }
static double plan(double dn) {
    double q = nose_q(dn);
    return q <= 0 ? 1 : m_pow(m_max(1 - m_pow(q, NOSE_POW), 0), 1 / NOSE_POW);
}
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
    double t = m_clamp(-sgn * u / HW, -0.999, 0.999), a = m_abs(t);
    double qq = m_pow(1 - m_pow(a, NOSE_POW), 1 / NOSE_POW), dn = NOSE_LEN * (1 - qq);
    double nx = m_pow(a, NOSE_POW - 1) / HW * (t < 0 ? -1 : 1), nz = m_pow(qq, NOSE_POW - 1) / NOSE_LEN, nl = m_sqrt(nx * nx + nz * nz);
    return V3{t * HW * side_x(y) + out * nx / nl, y, d0 + sgn * (dn + lean_a(y) * smooth01(qq) - out * nz / nl) - mid};
}

static Mesh build_body(int i, bool polesUp) {
    MeshBuilder mb;
    const bool endCar = i == 0 || i == TRAIN_TRUCKS - 2;
    const double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5;
    const double dF = i == 0 ? 0 : TRUCK_POS[i] + 0.25, dB = i == TRAIN_TRUCKS - 2 ? T : TRUCK_POS[i + 1] - 0.25;
    auto M = [&](double d) { return i == 3 ? T - d : d; };           // the rear end section mirrors the front one

    // stations along the body, close together where the shape or the colour changes
    double ds[80]; int NR = 0;
    if (endCar) {
        const double e[] = {1e-7, 0.003, 0.01, 0.03, 0.07, 0.13, 0.21, 0.31, 0.43, 0.57, 0.73, 0.91, 1.10, 1.20, 1.30, 1.40, 1.50,
                            1.55, 1.66, 1.76, 1.87, 1.97, 2.3, 3.0, 4.5, 6.0, 7.0, 7.25, 7.7, 8.84, 9.77, 10.7, 12.0, TRUCK_POS[1] - 0.25};
        for (double x : e) ds[NR++] = x;
        if (i != 0) for (int k = 0; k < NR / 2; k++) { double t = ds[k]; ds[k] = ds[NR - 1 - k]; ds[NR - 1 - k] = t; }
        if (i != 0) for (int k = 0; k < NR; k++) ds[k] = T - ds[k];
    } else
        for (int k = 0; k <= 16; k++) ds[NR++] = dF + (dB - dF) * k / 16;

    // the half cross-section as bands, each one colour, bottom centre to roof centre
    struct Band { double x0, y0, x1, y1; int kind, n; };    // x < 0: take it from side_x(y); y < 0: the skirt line
    Band bands[64]; int NB = 0;
    bands[NB++] = {0, -1, -1, -1, 0, 0};
    bands[NB++] = {-1, -1, -1, SILL_Y, 1, 0};
    bands[NB++] = {-1, SILL_Y, -1, BAND_Y, 1, 0};
    for (int k = 0; k < 20; k++) bands[NB++] = {-1, BAND_Y + k * 0.031, -1, BAND_Y + (k + 1) * 0.031, 2, k};
    bands[NB++] = {-1, BELT_Y, -1, PIN_Y0, 3, 0};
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
        double d = ds[r], dn = end_dist(d), q = endCar ? nose_q(dn) : 0, sc = endCar ? plan(dn) : 1;
        double top = roof_top(d), yb = skirt_y(dn, endCar), w = smooth01(q);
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
        auto S = [&](double d, double h) { return V3{side * (HW * side_x(h) * (endCar ? plan(end_dist(d)) : 1) + out), h, d - mid}; };
        auto window = [&](double a, double b, double h0, double h1, Col pane) {
            if (a > b) { double t = a; a = b; b = t; }
            out = 0.010; rect(mb, S, hint, a - 0.04, b + 0.04, h0 - 0.04, h1 + 0.04, SILVER);
            // what shows through the glass: ceiling and far wall above, seat backs below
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
                window(M(1.32), M(1.74), 1.95, 2.72, glass);
                out = 0.008; outline(mb, S, hint, M(1.22), M(1.86), SILL_Y + 0.02, 2.95, 0.022, DARK);
            } else window(M(1.19), M(1.86), WIN_Y0, WIN_Y1, glass);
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
        // three windscreen panes
        const double pane[3][2] = {{-1.21, -0.46}, {-0.38, 0.38}, {0.46, 1.21}};
        for (const double* pn : pane) {
            out = 0.030; strip(pn[0] - 0.04, pn[1] + 0.04, WIN_Y0 - 0.04, WIN_Y1 + 0.04, SILVER, false);
            out = 0.038; strip(pn[0], pn[1], WIN_Y0, WIN_Y1, rgb(0.20, 0.22, 0.21), false);     // the dim cab behind
            out = 0.048; strip(pn[0], pn[1], WIN_Y0, WIN_Y1, glass, true);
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
        // it are red tail markers, lit at the trailing end. Alpha 0: on after dark.
        bool leading = i == 0;
        Col lens = leading ? rgb(1.0, 0.95, 0.70, 0) : rgb(0.80, 0.78, 0.66), marker = leading ? rgb(0.42, 0.10, 0.07) : rgb(1.0, 0.10, 0.06, 0);
        cyl(mb, 2, zf, zf - sgn * 0.012, 0, 3.43, 0.15, rgb(0.9, 0.86, 0.6), lens, lens);
        for (int sd = -1; sd <= 1; sd += 2) {
            cyl(mb, 2, zb, zf + sgn * 0.14, sd * 0.31, 3.40, 0.105, SALMON, SALMON, SALMON);
            cyl(mb, 2, zf + sgn * 0.14, zf + sgn * 0.128, sd * 0.31, 3.40, 0.085, marker, marker, marker);
        }
    }

    // ---- roof equipment ----
    const double vent[4][2] = {{7.75, 8.20}, {18.85, 19.30}, {29.10, 29.45}, {39.15, 39.60}};
    box(mb, V3{-0.26, FAIRING_Y - 0.02, vent[i][0] - mid}, V3{0.26, FAIRING_Y + 0.24, vent[i][1] - mid}, IRON);
    // trolley poles: the trailing pole of each motor pair is up, the others hooked down
    const double up = polesUp ? TRAIN_POLE_TIP : 0;
    const double pole[4][3] = {{9.30, 12.90, up}, {17.60, 13.95, 0}, {29.80, 33.30, up}, {37.80, 34.35, 0}};
    {
        double b = pole[i][0], t = pole[i][1], h = pole[i][2] > 0 ? pole[i][2] : FAIRING_Y + 0.14, dir = t > b ? 1 : -1;
        box(mb, V3{-0.22, FAIRING_Y - 0.02, b - 0.30 - mid}, V3{0.22, FAIRING_Y + 0.10, b + 0.30 - mid}, IRON);
        stick(mb, V3{0, FAIRING_Y + 0.14, b - dir * 0.25 - mid}, V3{0, FAIRING_Y + 0.22, b + dir * 0.35 - mid}, 0.09, IRON);
        stick(mb, V3{0, FAIRING_Y + 0.20, b - mid}, V3{0, h, t - mid}, 0.05, IRON);
        if (pole[i][2] > 0) stick(mb, V3{0, h, t - 0.12 - mid}, V3{0, h, t + 0.12 - mid}, 0.07, IRON);
        else stick(mb, V3{0, FAIRING_Y, t - mid}, V3{0, FAIRING_Y + 0.26, t - mid}, 0.04, IRON);     // the hook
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

// What the motorman sees of his own train: the windscreen surround, corner posts and
// side windows as a dark outline, and the main items of the cab after the simplified
// cab diagram in the CERA bulletin (controller to the left of the seat, brake stand
// to the right, gauges above the windscreen). Drawn in place of the front section in
// the cab view. Sizes and positions of the fittings are estimates.
const double CAB_FLOOR = 1.25;
static Mesh build_cab() {
    MeshBuilder mb;
    const double mid = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5;
    Col trim = rgb(0.34, 0.40, 0.37), dark = rgb(0.16, 0.18, 0.18), panelc = rgb(0.42, 0.46, 0.43), brass = rgb(0.62, 0.52, 0.28);
    double out = -0.06;
    V3 hint = {0, 0, 1};
    auto F = [&](double u, double y) { return nose_pt(1, 0, mid, u, y, out); };
    auto strip = [&](double u0, double u1, double y0, double y1, Col c, bool blend) {
        for (int k = 0; k < 10; k++)
            for (int j = 0; j < 3; j++)
                rect(mb, F, hint, u0 + (u1 - u0) * k / 10, u0 + (u1 - u0) * (k + 1) / 10, y0 + (y1 - y0) * j / 3, y0 + (y1 - y0) * (j + 1) / 3, c, blend);
    };
    strip(-1.38, 1.38, CAB_FLOOR - 0.3, WIN_Y0, trim, false);                 // below the windscreen
    strip(-1.38, 1.38, WIN_Y1, 3.35, trim, false);                            // header
    const double post[4][2] = {{-1.38, -1.21}, {-0.46, -0.38}, {0.38, 0.46}, {1.21, 1.38}};
    for (const double* q : post) strip(q[0], q[1], WIN_Y0, WIN_Y1, dark, false);
    out = -0.03;
    strip(-1.21, 1.21, WIN_Y0, WIN_Y1, rgb(0.55, 0.70, 0.72, 0.10), true);    // the glass itself, barely there
    // side walls back to the bulkhead, each with its window opening; ceiling and floor
    const double back = 2.35 - mid, front = 1.05 - mid;
    for (int sd = -1; sd <= 1; sd += 2) {
        double x = sd * (HW - 0.10), w0 = 1.19 - mid, w1 = 1.86 - mid;
        auto wq = [&](double z0, double z1, double y0, double y1, Col c) {
            V3 a = {x, y0, z0}, b = {x, y0, z1}, cc = {x, y1, z1}, d = {x, y1, z0};
            if (sd > 0) mb.quad(b, a, d, cc, c); else mb.quad(a, b, cc, d, c);
        };
        wq(front, back, CAB_FLOOR, WIN_Y0, trim); wq(front, back, WIN_Y1, 3.35, trim);
        wq(front, w0, WIN_Y0, WIN_Y1, dark); wq(w1, back, WIN_Y0, WIN_Y1, dark);
    }
    mb.quad(V3{-HW, 3.35, front - 1.2}, V3{HW, 3.35, front - 1.2}, V3{HW, 3.35, back}, V3{-HW, 3.35, back}, rgb(0.50, 0.50, 0.44));
    mb.quad(V3{-HW, CAB_FLOOR, back}, V3{HW, CAB_FLOOR, back}, V3{HW, CAB_FLOOR, front - 1.2}, V3{-HW, CAB_FLOOR, front - 1.2}, rgb(0.20, 0.17, 0.14));
    // the motorman sits on the right. Controller cabinet with its deadman handle:
    double cz = 0.62 - mid;
    box(mb, V3{0.22, CAB_FLOOR, cz}, V3{0.56, 1.98, cz + 0.36}, panelc);
    stick(mb, V3{0.39, 1.98, cz + 0.18}, V3{0.39, 2.05, cz + 0.18}, 0.05, dark);
    stick(mb, V3{0.39, 2.05, cz + 0.18}, V3{0.60, 2.07, cz + 0.34}, 0.035, dark);
    cyl(mb, 2, cz + 0.32, cz + 0.38, 0.61, 2.07, 0.03, dark, dark, dark);
    // engineer's brake valve on its pedestal, with the handle
    cyl(mb, 2, cz + 0.02, cz + 0.20, 0.98, 1.62, 0.09, panelc, panelc, panelc);
    box(mb, V3{0.93, CAB_FLOOR, cz + 0.05}, V3{1.03, 1.62, cz + 0.17}, panelc);
    stick(mb, V3{0.98, 1.74, cz + 0.11}, V3{0.76, 1.77, cz + 0.30}, 0.03, brass);
    // gauge panel above the windscreen: ammeter, speedometer, two air gauges
    out = -0.10;
    strip(-0.92, -0.30, 2.66, 3.12, panelc, false);          // u runs to the train's left, so the motorman's side is negative
    for (int k = 0; k < 4; k++) {
        V3 c = nose_pt(1, 0, mid, -0.47 - (k & 1) * 0.28, 2.78 + (k >> 1) * 0.22, -0.13);
        const int S = 12; V3 n = {0, 0, 1};
        u32 v = mb.vert(c, n, rgb(0.86, 0.86, 0.80));
        for (int j = 0; j <= S; j++) { double a = 2 * PI * j / S; mb.vert(c + V3{0.085 * m_cos(a), 0.085 * m_sin(a), 0}, n, rgb(0.86, 0.86, 0.80)); }
        for (int j = 0; j < S; j++) mb.tri(v, v + 1 + (u32)j, v + 2 + (u32)j);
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
void train_build(TrainMeshes& m) {
    {
        // the headlight in the forehead of the leading end, and the two markers at the trailing end
        double mid0 = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5, mid3 = (TRUCK_POS[TRAIN_TRUCKS - 2] + TRUCK_POS[TRAIN_TRUCKS - 1]) * 0.5;
        MeshBuilder h, t;
        halo(h, V3{0, 3.43, 0.42 - mid0 - 0.06}, 1.15, rgb(1.0, 0.94, 0.72), 0.85); halo(h, V3{0, 3.43, 0.42 - mid0 - 0.07}, 0.30, rgb(1.0, 0.98, 0.88), 1.0);
        for (int sd = -1; sd <= 1; sd += 2) { halo(t, V3{sd * 0.31, 3.40, T - 0.42 - mid3 + 0.10}, 0.34, rgb(1.0, 0.10, 0.05), 0.75); halo(t, V3{sd * 0.31, 3.40, T - 0.42 - mid3 + 0.11}, 0.10, rgb(1.0, 0.25, 0.15), 1.0); }
        m.headGlow = h.finish(); m.tailGlow = t.finish();
    }
    for (int i = 0; i < TRAIN_TRUCKS - 1; i++) { m.body[i] = build_body(i, true); m.bodyDown[i] = build_body(i, false); }
    m.cab = build_cab();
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
    MeshBuilder gw;                                     // canvas diaphragm at each articulation
    box(gw, V3{-1.27, 0.95, -0.27}, V3{1.27, FAIRING_Y - 0.03, 0.27}, DARK);
    m.gangway = gw.finish();
}
