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

static double body_front(int i) { return i == 0 ? 0 : TRUCK_POS[i] + 0.12; }
static double body_back(int i) { return i == TRAIN_TRUCKS - 2 ? TRAIN_LENGTH : TRUCK_POS[i + 1] - 0.12; }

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

// A plain lofted shell: enough to see where the train is and how it bends.
static Mesh build_body(int i) {
    MeshBuilder mb;
    double mid = (TRUCK_POS[i] + TRUCK_POS[i + 1]) * 0.5;
    double zf = body_front(i) - mid, zb = body_back(i) - mid;        // local z, front negative
    bool noseF = i == 0, noseB = i == TRAIN_TRUCKS - 2;
    const double hw = TRAIN_WIDTH / 2, H = TRAIN_HEIGHT;
    const double prof[][2] = {{0, 0.42}, {0.85 * hw, 0.42}, {hw, 0.75}, {hw, 2.95}, {0.93 * hw, 3.40}, {0.62 * hw, 3.74}, {0, H}};
    const int NP = 7, RING = 2 * NP - 2;
    const int NR = 26;
    Col shell = rgb(0.80, 0.81, 0.82), band = rgb(0.58, 0.60, 0.62), roof = rgb(0.62, 0.63, 0.64);
    for (int r = 0; r <= NR; r++) {
        // rings cluster toward the ends, where a nose needs them
        double u = r / (double)NR, e = 0.5 - 0.5 * m_cos(u * PI);
        double z = zf + (zb - zf) * e;
        double df = z - zf, db = zb - z, sc = 1, lift = 0;
        const double NL = 2.6;
        double d = noseF && df < NL ? df : noseB && db < NL ? db : NL;
        if (d < NL) { double q = 1 - d / NL; sc = m_sqrt(m_max(1 - q * q * 0.9, 0.02)); lift = q * q * 0.5; }
        for (int k = 0; k < RING; k++) {
            int pk = k < NP ? k : RING - k;
            double x = prof[pk][0] * (k < NP ? 1 : -1) * sc;
            double y = prof[pk][1];
            if (y > 3.0) y = 3.0 + (y - 3.0) * (0.55 + 0.45 * sc); else if (y < 1) y += lift;
            Col c = y > 3.2 ? roof : (y > 1.9 && y < 3.0 ? band : shell);
            mb.vert(V3{x, y, z}, V3{0, 1, 0}, c);
        }
    }
    for (int r = 0; r < NR; r++)
        for (int k = 0; k < RING; k++) {
            u32 a = (u32)(r * RING + k), b = (u32)(r * RING + (k + 1) % RING), c = a + RING, d = b + RING;
            mb.tri(a, d, c); mb.tri(a, b, d);
        }
    u32 cf = mb.vert(V3{0, 2.0, zf}, V3{0, 0, -1}, shell), cb = mb.vert(V3{0, 2.0, zb}, V3{0, 0, 1}, shell);
    for (int k = 0; k < RING; k++) {
        mb.tri(cf, (u32)((k + 1) % RING), (u32)k);
        mb.tri(cb, (u32)(NR * RING + k), (u32)(NR * RING + (k + 1) % RING));
    }
    mb.smooth(0, 0);
    // glazing: blended panes standing just proud of the sides
    Col glass = rgb(0.07, 0.10, 0.13, 0.72);
    double w0 = zf + (noseF ? 3.4 : 0.7), w1 = zb - (noseB ? 3.4 : 0.7);
    int nw = (int)((w1 - w0) / 1.45);
    double pitch = (w1 - w0) / nw;
    for (int k = 0; k < nw; k++) {
        double a = w0 + k * pitch + 0.14, b = w0 + (k + 1) * pitch - 0.14;
        for (int side = -1; side <= 1; side += 2) {
            double x = side * (hw + 0.015);
            if (side < 0) mb.quad(V3{x, 2.05, a}, V3{x, 2.05, b}, V3{x, 2.78, b}, V3{x, 2.78, a}, glass, true);
            else mb.quad(V3{x, 2.05, b}, V3{x, 2.05, a}, V3{x, 2.78, a}, V3{x, 2.78, b}, glass, true);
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
}
