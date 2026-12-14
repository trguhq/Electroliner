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

// The body shells. Proportions, window and door positions and the roof line are
// measured from the CERA side elevation and plan; the far side is assumed to mirror
// the side drawn. Sections from the front: A-1 coach-smoker, C coach, B tavern-lounge,
// A coach-smoker. Colours are approximate (described as turquoise green and salmon).
const double ROOF_Y = 3.61, FAIRING_Y = 3.865;      // main roof; raised roof fairing
const double SILL_Y = 1.19, STRIPE_Y = 1.79;        // striped band below the windows
const double WIN_Y0 = 1.84, WIN_Y1 = 2.59;
const double NOSE_LEN = 2.0;

static double smooth01(double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); }
// roof height at distance d behind the nose
static double roof_top(double d) {
    const double span[4][2] = {{7.4, 13.35}, {13.85, 17.0}, {27.8, 33.5}, {34.0, 39.95}};
    double k = 0;
    for (const double* sp : span) k = m_max(k, smooth01((d - sp[0]) / 0.5 + 1) * smooth01((sp[1] - d) / 0.5 + 1));
    return ROOF_Y + (FAIRING_Y - ROOF_Y) * k;
}
// side windows of body i as [from, to] distances behind the nose
static int body_windows(int i, double w[][2]) {
    int n = 0;
    auto add = [&](double a, double b) { w[n][0] = a; w[n][1] = b; n++; };
    auto endCar = [&](bool mirror) {
        double e[12][2] = {{1.10, 1.85}, {9.00, 9.50}, {10.08, 10.94}, {11.04, 11.80}, {11.92, 12.70}};
        for (int k = 0; k < 7; k++) { e[5 + k][0] = 2.39 + k * 0.873; e[5 + k][1] = e[5 + k][0] + 0.75; }
        for (auto& x : e) if (mirror) add(TRAIN_LENGTH - x[1], TRAIN_LENGTH - x[0]); else add(x[0], x[1]);
    };
    if (i == 0) endCar(false);
    if (i == 1) for (int k = 0; k < 10; k++) add(14.32 + k * 0.85, 15.07 + k * 0.85);
    if (i == 2) { add(24.68, 25.81); add(26.50, 27.67); add(28.30, 29.45); }
    if (i == 3) endCar(true);
    return n;
}

// Livery, from colour photographs of the trains in service and of the restored
// 801-802: turquoise green body; a salmon pilot wrapping round each end; a band of
// fine green and salmon stripes below the windows the whole length and round the
// ends; a striped panel above the windscreen rising to the headlight. By eye.
static const Col GREEN = {70, 148, 136, 255}, SALMON = {226, 104, 78, 255}, ROOFC = {58, 104, 98, 255},
                 SKIRT = {44, 62, 60, 255}, UNDER = {40, 40, 42, 255};

static Mesh build_body(int i) {
    MeshBuilder mb;
    double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5;
    double dF = i == 0 ? 0 : TRUCK_POS[i] + 0.25, dB = i == TRAIN_TRUCKS - 2 ? TRAIN_LENGTH : TRUCK_POS[i + 1] - 0.25;
    const double hw = TRAIN_WIDTH / 2;
    // half cross-section as bands, each with its own colour, bottom centre to roof centre
    struct Band { double x0, y0, x1, y1; int kind; };       // kind: see band_colour
    Band bands[16]; int NB = 0;
    bands[NB++] = {0, 0.55, 0.80, 0.55, 0};
    bands[NB++] = {0.80, 0.55, 1, 0.95, 1};
    bands[NB++] = {1, 0.95, 1, SILL_Y, 1};
    for (int k = 0; k < 6; k++) bands[NB++] = {1, SILL_Y + k * 0.1, 1, SILL_Y + (k + 1) * 0.1, 2 + (k & 1)};
    bands[NB++] = {1, STRIPE_Y, 1, 2.73, 4};
    bands[NB++] = {1, 2.73, 1, 2.95, 5};
    bands[NB++] = {1, 2.95, 0.94, 3.25, 6};
    bands[NB++] = {0.94, 3.25, 0.66, 3.50, 7};
    bands[NB++] = {0.66, 3.50, 0, ROOF_Y, 8};
    auto band_colour = [](int kind, double dn) -> Col {
        bool nose = dn < 1.7;
        switch (kind) {
            case 0: return UNDER;
            case 1: return dn < 3.4 ? SALMON : SKIRT;        // pilot at the ends, dark skirt between
            case 2: return SALMON;
            case 3: return GREEN;
            case 5: return nose ? SALMON : GREEN;            // striped panel above the windscreen
            case 6: return GREEN;
            case 7: return nose ? SALMON : ROOFC;            // the peak round the headlight
            case 8: return ROOFC;
            default: return GREEN;
        }
    };
    const int RING = 4 * NB, NR = 44;
    for (int r = 0; r <= NR; r++) {
        double u = r / (double)NR, e = 0.5 - 0.5 * m_cos(u * PI);      // rings cluster at the ends
        double d = dF + (dB - dF) * e;
        double dn = d < TRAIN_LENGTH - d ? d : TRAIN_LENGTH - d;        // distance from the nearer end
        double q = dn < NOSE_LEN ? m_min(1 - dn / NOSE_LEN, 0.9993) : 0;
        double sc = m_sqrt(1 - q * q);                                   // plan: half an ellipse, as drawn
        double top = roof_top(d) - 0.22 * q * q * q;
        for (int k = 0; k < RING; k++) {
            bool left = k >= 2 * NB;
            int j = left ? RING - 1 - k : k;                             // up the right side, down the left
            const Band& b = bands[j / 2];
            double px = j & 1 ? b.x1 : b.x0, y = j & 1 ? b.y1 : b.y0, lean = 0;
            double x = px * hw * sc * (left ? -1 : 1);
            if (y > 2.95) y = 2.95 + (y - 2.95) * (top - 2.95) / (ROOF_Y - 2.95);
            if (y < 1) y -= q * 0.33;                                   // the pilot drops toward the rail
            if (y > SILL_Y) lean = q * q * 0.45 * (y - SILL_Y) / (ROOF_Y - SILL_Y);   // the front leans back a little
            double dd = d < TRAIN_LENGTH / 2 ? d + lean : d - lean;
            mb.vert(V3{x, y, dd - mid}, V3{0, 1, 0}, band_colour(b.kind, dn));
        }
    }
    for (int r = 0; r < NR; r++)
        for (int k = 0; k < RING; k++) {
            u32 a = (u32)(r * RING + k), b = (u32)(r * RING + (k + 1) % RING), c = a + RING, d = b + RING;
            mb.tri(a, d, c); mb.tri(a, b, d);
        }
    mb.smooth(0, 0);
    // flat closures: the articulated ends, and the sliver left at the tip of each rounded end
    for (int end = 0; end < 2; end++) {
        bool nose = (end == 0 && i == 0) || (end == 1 && i == TRAIN_TRUCKS - 2);
        int r0 = end ? NR * RING : 0, v0 = mb.v.n;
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
    // glazing: blended panes standing just proud of the sides
    Col glass = rgb(0.07, 0.10, 0.13, 0.72);
    double w[16][2];
    int nw = body_windows(i, w);
    for (int k = 0; k < nw; k++) {
        double a = w[k][0] - mid, b = w[k][1] - mid;
        double dn = m_min(w[k][0], TRAIN_LENGTH - w[k][1]);
        double q = dn < NOSE_LEN ? 1 - dn / NOSE_LEN : 0;
        double x = hw * m_sqrt(1 - q * q) + 0.015;
        mb.quad(V3{x, WIN_Y0, b}, V3{x, WIN_Y0, a}, V3{x, WIN_Y1, a}, V3{x, WIN_Y1, b}, glass, true);
        mb.quad(V3{-x, WIN_Y0, a}, V3{-x, WIN_Y0, b}, V3{-x, WIN_Y1, b}, V3{-x, WIN_Y1, a}, glass, true);
    }
    // the rounded ends: windscreen panes following the curve, and the headlight cluster
    for (int end = 0; end < 2; end++) {
        if ((end == 0 && i != 0) || (end == 1 && i != TRAIN_TRUCKS - 2)) continue;
        double sgn = end ? -1 : 1, d0 = end ? TRAIN_LENGTH : 0;
        const int N = 40;
        auto pt = [&](double t, double y, double out) {              // t: -1 left .. +1 right across the front
            double ang = t * 1.35;                                       // 0 = dead ahead
            double x = hw * m_sin(ang), dn = NOSE_LEN * (1 - m_cos(ang));
            double qq = 1 - dn / NOSE_LEN, lean = qq * qq * 0.45 * (y - SILL_Y) / (ROOF_Y - SILL_Y);
            double nx = m_sin(ang) / hw, nz = m_cos(ang) / NOSE_LEN, nl = m_sqrt(nx * nx + nz * nz);
            return V3{x + out * nx / nl, y, d0 + sgn * (dn + lean - out * nz / nl) - mid};
        };
        for (int k = 0; k < N; k++) {
            double t0 = -1 + 2.0 * k / N, t1 = -1 + 2.0 * (k + 1) / N, tm = m_abs((t0 + t1) / 2);
            if ((tm > 0.14 && tm < 0.19) || (tm > 0.52 && tm < 0.60)) continue;     // pillars
            V3 a = pt(t0, WIN_Y0 + 0.08, 0.02), b = pt(t1, WIN_Y0 + 0.08, 0.02), c = pt(t1, WIN_Y1 + 0.06, 0.02), d = pt(t0, WIN_Y1 + 0.06, 0.02);
            if (end) mb.quad(a, b, c, d, glass, true); else mb.quad(b, a, d, c, glass, true);
        }
        // headlight with a marker lamp either side, at the roof line
        Col lamp = rgb(1.0, 0.93, 0.62), marker = rgb(0.55, 0.10, 0.08);
        for (int l = -1; l <= 1; l++) {
            double r = l ? 0.085 : 0.15, cx = l * 0.27, cy = 3.20 - (l ? 0.03 : 0);
            V3 cen = pt(cx / hw / 1.35, cy, 0.06);
            const int S = 12;
            for (int k = 0; k < S; k++) {
                double a0 = 2 * PI * k / S, a1 = 2 * PI * (k + 1) / S;
                V3 p0 = cen + V3{r * m_cos(a0), r * m_sin(a0), 0}, p1 = cen + V3{r * m_cos(a1), r * m_sin(a1), 0};
                V3 n = {0, 0, -sgn};
                u32 v = mb.vert(cen, n, l ? marker : lamp); mb.vert(p0, n, l ? marker : lamp); mb.vert(p1, n, l ? marker : lamp);
                mb.tri(v, v + 1, v + 2);
            }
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
