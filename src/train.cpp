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

void train_step(Train& t, const RouteData& rd, double dt) {
    double g = 0;
    for (int i = 0; i < TRAIN_TRUCKS; i++) g += route_frame(rd, t.s - TRUCK_POS[i]).t.y;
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
    t.s += t.v * dt;
    double lo = TRAIN_LENGTH + 1, hi = route_length(rd) - 1;
    if (t.s < lo) { t.s = lo; if (t.v < 0) t.v = 0; }
    if (t.s > hi) { t.s = hi; if (t.v > 0) t.v = 0; }
    if (t.emergency && t.v == 0) t.emergency = false;
}

Placement train_body_placement(const Train& t, const RouteData& rd, int i) {
    Frame a = route_frame(rd, t.s - TRUCK_POS[i]), b = route_frame(rd, t.s - TRUCK_POS[i + 1]);
    Placement p;
    p.o = (a.p + b.p) * 0.5;
    V3 fwd = normalize(a.p - b.p);
    p.x = normalize(cross(fwd, a.u + b.u));
    p.y = cross(p.x, fwd);
    p.z = fwd * -1.0;
    return p;
}
Placement train_truck_placement(const Train& t, const RouteData& rd, int i) {
    Frame f = route_frame(rd, t.s - TRUCK_POS[i]);
    return {f.p, f.r, f.u, f.t * -1.0};
}

// The body shells. Lengths, window and door positions and the roof line are measured
// from the CERA side elevation and plan. The ends, the cross-section and the livery
// are from colour photographs of the trains in service and of the restored 801-802.
// The far side is assumed to mirror the side drawn. Sections from the front:
// A-1 coach-smoker, C coach, B tavern-lounge, A coach-smoker. Colours are by eye.
const double ROOF_Y = 3.61, FAIRING_Y = 3.865;      // main roof; raised roof fairing
const double SILL_Y = 1.00, BELT_Y = 1.80, EAVE_Y = 2.68;
const double WIN_Y0 = 1.88, WIN_Y1 = 2.62;
const double NOSE_LEN = 1.6, NOSE_POW = 2.5;        // plan of the rounded end: a superellipse
static const Col GREEN = {58, 160, 141, 255}, SALMON = {232, 104, 68, 255}, ROOFC = {52, 146, 129, 255},
                 UNDER = {34, 34, 36, 255}, SILVER = {214, 216, 210, 255}, WHITE = {240, 238, 228, 255};

static double smooth01(double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); }
// roof height at distance d behind the nose
static double roof_top(double d) {
    const double span[4][2] = {{7.4, 13.35}, {13.85, 17.0}, {27.8, 33.5}, {34.0, 39.95}};
    double k = 0;
    for (const double* sp : span) k = m_max(k, smooth01((d - sp[0]) / 0.5 + 1) * smooth01((sp[1] - d) / 0.5 + 1));
    return ROOF_Y + (FAIRING_Y - ROOF_Y) * k;
}
// half-width of the plan, as a fraction, at dn metres from the nearer end
static double plan(double dn) {
    if (dn >= NOSE_LEN) return 1;
    double q = 1 - dn / NOSE_LEN;
    return m_pow(m_max(1 - m_pow(q, NOSE_POW), 0), 1 / NOSE_POW);
}
static double nose_q(double dn) { return dn < NOSE_LEN ? 1 - dn / NOSE_LEN : 0; }
// how far the end leans back (+) at height y; q is 1 dead ahead, 0 round the corner
static double lean(double y, double q) {
    if (y < SILL_Y) return -0.08 * q;                               // the pilot stands a little proud
    if (y < 1.85) return 0;
    if (y < EAVE_Y) return 0.22 * (y - 1.85) / (EAVE_Y - 1.85) * q; // the windscreen
    return (0.22 + (y - EAVE_Y) * 0.9) * q;                         // the roof sweeping back
}
// side of the cross-section: half-width fraction at height y (below the roof curve)
static double side_x(double y) {
    const double t[][2] = {{0, 0.965}, {SILL_Y, 0.965}, {1.85, 1.0}, {EAVE_Y, 0.985}, {2.95, 0.955}, {3.22, 0.875}};
    for (int k = 0; k < 5; k++)
        if (y <= t[k + 1][0]) return t[k][1] + (t[k + 1][1] - t[k][1]) * (y - t[k][0]) / (t[k + 1][0] - t[k][0]);
    return 0.875;
}
// bottom edge of the sides: the pilot at each end sweeping up behind the front truck,
// and the step wells below the doors
static double skirt_y(double dn, bool endCar) {
    if (!endCar) return SILL_Y;
    if (dn < 3.0) return 0.25 + (SILL_Y - 0.25) * smooth01((dn - 2.0) / 1.0);
    if (dn > 8.2 && dn < 10.3) {
        double k = dn < 8.85 ? (dn - 8.2) / 0.65 : dn > 9.65 ? (10.3 - dn) / 0.65 : 1;
        return SILL_Y - 0.55 * k;
    }
    return SILL_Y;
}
// side windows of body i as [from, to] distances behind the nose
static int body_windows(int i, double w[][2]) {
    int n = 0;
    auto add = [&](double a, double b) { w[n][0] = a; w[n][1] = b; n++; };
    auto endCar = [&](bool mirror) {
        double e[12][2] = {{1.75, 2.20}, {9.00, 9.50}, {10.08, 10.94}, {11.04, 11.80}, {11.92, 12.70}};
        for (int k = 0; k < 7; k++) { e[5 + k][0] = 2.39 + k * 0.873; e[5 + k][1] = e[5 + k][0] + 0.75; }
        for (auto& x : e) if (mirror) add(TRAIN_LENGTH - x[1], TRAIN_LENGTH - x[0]); else add(x[0], x[1]);
    };
    if (i == 0) endCar(false);
    if (i == 1) for (int k = 0; k < 10; k++) add(14.32 + k * 0.85, 15.07 + k * 0.85);
    if (i == 2) { add(24.68, 25.81); add(26.50, 27.67); add(28.30, 29.45); }
    if (i == 3) endCar(true);
    return n;
}

static void box(MeshBuilder& mb, V3 lo, V3 hi, Col c);
// a short cylinder along the train, closed at the z1 end
static void drum(MeshBuilder& mb, V3 c, double r, double z0, double z1, Col side, Col face) {
    const int S = 14;
    u32 v0 = (u32)mb.v.n;
    for (int k = 0; k <= S; k++) {
        double a = 2 * PI * k / S; V3 n = {m_cos(a), m_sin(a), 0};
        mb.vert(V3{c.x + r * n.x, c.y + r * n.y, z0}, n, side); mb.vert(V3{c.x + r * n.x, c.y + r * n.y, z1}, n, side);
    }
    for (int k = 0; k < S; k++) { u32 a = v0 + 2 * (u32)k; mb.tri(a, a + 1, a + 3); mb.tri(a, a + 3, a + 2); }
    V3 n = {0, 0, z1 > z0 ? 1.0 : -1.0};
    u32 cv = mb.vert(V3{c.x, c.y, z1}, n, face);
    for (int k = 0; k <= S; k++) { double a = 2 * PI * k / S; mb.vert(V3{c.x + r * 0.86 * m_cos(a), c.y + r * 0.86 * m_sin(a), z1 + (z1 > z0 ? 0.004 : -0.004)}, n, face); }
    for (int k = 0; k < S; k++) mb.tri(cv, cv + 1 + (u32)k, cv + 2 + (u32)k);
}

static Mesh build_body(int i) {
    MeshBuilder mb;
    const bool endCar = i == 0 || i == TRAIN_TRUCKS - 2;
    const double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5, hw = TRAIN_WIDTH / 2;
    const double dF = i == 0 ? 0 : TRUCK_POS[i] + 0.25, dB = i == TRAIN_TRUCKS - 2 ? TRAIN_LENGTH : TRUCK_POS[i + 1] - 0.25;

    // stations along the body, close together where the shape or the colour changes
    double ds[80]; int NR = 0;
    if (endCar) {
        const double e[] = {0.0000001, 0.003, 0.01, 0.03, 0.07, 0.13, 0.21, 0.31, 0.43, 0.57, 0.73, 0.91, 1.10, 1.22, 1.28, 1.45, 1.60, 1.88,
                            1.92, 2.0, 2.2, 2.4, 2.6, 2.8, 3.0, 4.5, 6.0, 6.9, 7.15, 7.4, 7.65, 7.9, 8.2, 8.85, 9.65, 10.3, 11.5, 12.8, 13.1, 13.35};
        for (double x : e) ds[NR++] = x;
        if (i != 0) for (int k = 0; k < NR / 2; k++) { double t = ds[k]; ds[k] = ds[NR - 1 - k]; ds[NR - 1 - k] = t; }
        if (i != 0) for (int k = 0; k < NR; k++) ds[k] = TRAIN_LENGTH - ds[k];
    } else
        for (int k = 0; k <= 24; k++) ds[NR++] = dF + (dB - dF) * k / 24;

    // the half cross-section as bands, each one colour, bottom centre to roof centre
    struct Band { double x0, y0, x1, y1; int kind, n; };    // x < 0: take it from side_x(y)
    Band bands[48]; int NB = 0;
    bands[NB++] = {0, -1, -1, -1, 0, 0};                    // underside; y filled in per station
    bands[NB++] = {-1, -1, -1, SILL_Y, 1, 0};               // skirt
    bands[NB++] = {-1, SILL_Y, -1, 1.22, 1, 0};
    for (int k = 0; k < 20; k++) bands[NB++] = {-1, 1.22 + k * 0.029, -1, 1.22 + (k + 1) * 0.029, 2, k};
    bands[NB++] = {-1, BELT_Y, -1, EAVE_Y, 3, 0};
    const double pin[] = {EAVE_Y, 2.705, 2.735, 2.76, 2.79, 2.815};
    for (int k = 0; k < 5; k++) bands[NB++] = {-1, pin[k], -1, pin[k + 1], 4, k};
    for (int k = 0; k < 9; k++) bands[NB++] = {-1, 2.815 + k * 0.045, -1, 2.815 + (k + 1) * 0.045, 5, k};
    const double rf[][2] = {{0.875, 3.22}, {0.74, 3.40}, {0.50, 3.54}, {0.25, 3.60}, {0, ROOF_Y}};
    for (int k = 0; k < 4; k++) bands[NB++] = {rf[k][0], rf[k][1], rf[k + 1][0], rf[k + 1][1], 6, k};
    auto colour = [](const Band& b, double dn, bool end) -> Col {
        switch (b.kind) {
            case 0: return UNDER;
            case 1: return SALMON;
            case 2: return b.n & 1 ? SALMON : GREEN;                                 // the fine stripes
            case 4: return b.n & 1 ? GREEN : SALMON;                                 // three lines above the windows
            case 5: return end && dn < 1.9 && (b.n & 1) ? SALMON : GREEN;            // striped panel round the end
            case 6: return end && dn < (b.n ? 1.25 : 0.5) ? SALMON : ROOFC;          // the peak behind the headlight
            default: return GREEN;
        }
    };
    const int RING = 4 * NB;
    for (int r = 0; r < NR; r++) {
        double d = ds[r], dn = d < TRAIN_LENGTH - d ? d : TRAIN_LENGTH - d;
        double q = endCar ? nose_q(dn) : 0, sc = endCar ? plan(dn) : 1;
        double top = roof_top(d), yb = skirt_y(dn, endCar) - (endCar ? 0 : 0);
        for (int k = 0; k < RING; k++) {
            bool left = k >= 2 * NB;
            int j = left ? RING - 1 - k : k;                             // up the right side, down the left
            const Band& b = bands[j / 2];
            double y = j & 1 ? b.y1 : b.y0, px = j & 1 ? b.x1 : b.x0;
            if (y < 0) y = yb;
            if (px < 0) px = side_x(y);
            if (b.kind == 0 && (j & 1)) px = side_x(yb);
            if (y > EAVE_Y) y = EAVE_Y + (y - EAVE_Y) * (top - EAVE_Y) / (ROOF_Y - EAVE_Y);
            double l = lean(y, q), dd = d < TRAIN_LENGTH / 2 ? d + l : d - l;
            mb.vert(V3{px * hw * sc * (left ? -1 : 1), y, dd - mid}, V3{0, 1, 0}, colour(b, dn, endCar));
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
            mb.vert(V3{v.p[0], v.p[1], v.p[2]}, n, nose ? Col{v.c[0], v.c[1], v.c[2], 255} : UNDER);
        }
        for (int k = 0; k + 1 < 2 * NB; k++) {
            u32 a = (u32)(v0 + k), b = (u32)(v0 + k + 1), c = (u32)(v0 + RING - 2 - k), d = (u32)(v0 + RING - 1 - k);
            mb.tri(a, b, c); mb.tri(a, c, d);
        }
    }
    // equipment slung under the floor
    double u0 = TRUCK_POS[i] + (i == 0 ? 1.9 : 1.7) - mid, u1 = TRUCK_POS[i + 1] - (i == TRAIN_TRUCKS - 2 ? 1.9 : 1.7) - mid;
    box(mb, V3{-1.05, 0.42, u0}, V3{1.05, SILL_Y, u1}, UNDER);

    // side windows: a silver frame with a blended pane just proud of it
    Col glass = rgb(0.06, 0.09, 0.11, 0.70);
    double w[16][2];
    int nw = body_windows(i, w);
    for (int k = 0; k < nw; k++) {
        double a = w[k][0] - mid, b = w[k][1] - mid;
        double dn = m_min(w[k][0], TRAIN_LENGTH - w[k][1]);
        double x = hw * (endCar ? plan(dn) : 1) * 0.993;
        for (int side = -1; side <= 1; side += 2)
            for (int layer = 0; layer < 2; layer++) {
                double g = layer ? 0 : 0.045, xx = side * (x + (layer ? 0.022 : 0.010));
                V3 p0 = {xx, WIN_Y0 - g, a - g}, p1 = {xx, WIN_Y0 - g, b + g}, p2 = {xx, WIN_Y1 + g, b + g}, p3 = {xx, WIN_Y1 + g, a - g};
                if (side > 0) mb.quad(p1, p0, p3, p2, layer ? glass : SILVER, layer);
                else mb.quad(p0, p1, p2, p3, layer ? glass : SILVER, layer);
            }
    }
    // the rounded ends
    for (int end = 0; end < 2; end++) {
        if ((end == 0 && i != 0) || (end == 1 && i != TRAIN_TRUCKS - 2)) continue;
        double sgn = end ? -1 : 1, d0 = end ? TRAIN_LENGTH : 0;
        // a point on the end's surface: t = -1 left .. +1 right, height y, pushed out by `out`
        auto pt = [&](double t, double y, double out) {
            double a = m_abs(t), qq = m_pow(m_max(1 - m_pow(a, NOSE_POW), 0), 1 / NOSE_POW), dn = NOSE_LEN * (1 - qq);
            double nx = m_pow(a, NOSE_POW - 1) / hw * (t < 0 ? -1 : 1), nz = m_pow(qq, NOSE_POW - 1) / NOSE_LEN;
            double nl = m_sqrt(nx * nx + nz * nz);
            return V3{t * hw * side_x(y) + out * nx / nl, y, d0 + sgn * (dn + lean(y, qq) - out * nz / nl) - mid};
        };
        auto panel = [&](double t0, double t1, double y0, double y1, double out, Col c, bool blend) {
            const int N = 6;
            for (int k = 0; k < N; k++) {
                double a = t0 + (t1 - t0) * k / N, b = t0 + (t1 - t0) * (k + 1) / N;
                V3 p0 = pt(a, y0, out), p1 = pt(b, y0, out), p2 = pt(b, y1, out), p3 = pt(a, y1, out);
                if (end) mb.quad(p0, p1, p2, p3, c, blend); else mb.quad(p1, p0, p3, p2, c, blend);
            }
        };
        // three windscreen panes
        const double pane[3][2] = {{-0.80, -0.29}, {-0.23, 0.23}, {0.29, 0.80}};
        for (const double* pn : pane) {
            panel(pn[0] - 0.03, pn[1] + 0.03, 1.90, 2.64, 0.012, SILVER, false);
            panel(pn[0], pn[1], 1.94, 2.60, 0.026, glass, true);
        }
        // the herald below the windscreen: white edge, salmon field, pointed ends (lettering not modelled)
        for (int layer = 0; layer < 2; layer++) {
            double g = layer ? 0 : 0.025, out = layer ? 0.030 : 0.018, tw = 0.30 + g / hw;
            Col c = layer ? SALMON : WHITE;
            panel(-tw, tw, 1.50 - g, 1.72 + g, out, c, false);
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 a = pt(sd * tw, 1.50 - g, out), b = pt(sd * tw, 1.72 + g, out), tip = pt(sd * (tw + 0.085 + g / hw), 1.61, out);
                V3 n = normalize(cross(b - a, tip - a) * (sd * sgn > 0 ? -1.0 : 1.0));
                u32 v = mb.vert(a, n, c); mb.vert(b, n, c); mb.vert(tip, n, c);
                mb.tri(v, v + 1, v + 2);
            }
        }
        // headlight housing standing forward of the roof, with a grille either side
        double zf = d0 + sgn * 0.42 - mid, zb = d0 + sgn * 1.25 - mid;
        drum(mb, V3{0, 3.40, 0}, 0.21, zb, zf, SALMON, rgb(1.0, 0.92, 0.60));
        for (int sd = -1; sd <= 1; sd += 2)
            drum(mb, V3{sd * 0.33, 3.35, 0}, 0.115, zb, zf + sgn * 0.10, SALMON, rgb(0.45, 0.16, 0.11));
    }
    // the lightning flash above the windows of the end sections (the script is not modelled)
    if (endCar) {
        const double z[][2] = {{8.45, 3.00}, {7.55, 3.06}, {7.72, 2.99}, {6.82, 3.06}, {6.99, 2.99}, {6.09, 3.06}, {6.26, 2.99}, {5.3, 3.07}};
        for (int k = 0; k + 1 < 8; k++)
            for (int side = -1; side <= 1; side += 2) {
                double da = i == 0 ? z[k][0] : TRAIN_LENGTH - z[k][0], db = i == 0 ? z[k + 1][0] : TRAIN_LENGTH - z[k + 1][0];
                double xa = side * (hw * side_x(z[k][1]) + 0.012), xb = side * (hw * side_x(z[k + 1][1]) + 0.012), t = 0.016;
                V3 p0 = {xa, z[k][1] - t, da - mid}, p1 = {xb, z[k + 1][1] - t, db - mid}, p2 = {xb, z[k + 1][1] + t, db - mid}, p3 = {xa, z[k][1] + t, da - mid};
                V3 n = {(double)side, 0.25, 0};
                u32 v = mb.vert(p0, normalize(n), WHITE); mb.vert(p1, normalize(n), WHITE); mb.vert(p2, normalize(n), WHITE); mb.vert(p3, normalize(n), WHITE);
                mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
            }
    }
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

void train_build(TrainMeshes& m) {
    for (int i = 0; i < TRAIN_TRUCKS - 1; i++) m.body[i] = build_body(i);
    MeshBuilder mb;
    Col dark = rgb(0.13, 0.13, 0.14);
    box(mb, V3{-1.05, 0.25, -1.5}, V3{1.05, 0.80, 1.5}, dark);
    for (int a = -1; a <= 1; a += 2)                    // wheelsets as slabs
        box(mb, V3{-0.80, 0.0, a * 1.0 - 0.42}, V3{0.80, 0.84, a * 1.0 + 0.42}, rgb(0.20, 0.19, 0.18));
    m.truck = mb.finish();
    MeshBuilder gw;                                     // canvas diaphragm at each articulation
    box(gw, V3{-0.75, 1.0, -0.27}, V3{0.75, 3.35, 0.27}, rgb(0.20, 0.20, 0.19));
    m.gangway = gw.finish();
}
