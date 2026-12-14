// Street traffic: cars run both ways along the through streets, keep their
// distance, and stop for a grade crossing whose protection is working.
#include "sim.h"

struct TPath { int first, n; double len; int ncross; double crossD[4]; int crossI[4]; };
struct Car { int path, dir, colour; double d, v, vmax; };
struct Traffic { int npaths; TPath* paths; float* cum; float* h; float* s; int ncars; Car* cars; Mesh mesh[6], glow; };      // s: each point's distance along the line

static void box(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
    mb.quad(p[2], p[6], p[7], p[3], c); mb.quad(p[0], p[1], p[5], p[4], scale(c, 0.6));
    mb.quad(p[1], p[3], p[7], p[5], scale(c, 0.85)); mb.quad(p[0], p[4], p[6], p[2], scale(c, 0.85));
    mb.quad(p[4], p[5], p[7], p[6], scale(c, 0.75)); mb.quad(p[0], p[2], p[3], p[1], scale(c, 0.75));
}
// A sedan of the late 1940s in outline: long bonnet, rounded cabin set back, boot. -z is forward.
static void car_shape(MeshBuilder& mb, Col c) {
    Col glass = rgb(0.10, 0.13, 0.15), tyre = rgb(0.07, 0.07, 0.07), chrome = rgb(0.75, 0.76, 0.78);
    box(mb, V3{-0.88, 0.32, -2.35}, V3{0.88, 0.92, 2.35}, c);                   // body
    box(mb, V3{-0.72, 0.92, -2.20}, V3{0.72, 1.08, -0.55}, c);                  // bonnet
    box(mb, V3{-0.74, 0.92, 1.35}, V3{0.74, 1.04, 2.20}, c);                    // boot
    // cabin, tapering to the roof
    V3 b[4] = {{-0.84, 0.92, -0.60}, {0.84, 0.92, -0.60}, {0.84, 0.92, 1.45}, {-0.84, 0.92, 1.45}};
    V3 t[4] = {{-0.70, 1.56, -0.20}, {0.70, 1.56, -0.20}, {0.70, 1.56, 1.05}, {-0.70, 1.56, 1.05}};
    mb.quad(t[0], t[3], t[2], t[1], c);
    for (int k = 0; k < 4; k++) {
        V3 a0 = b[k], a1 = b[(k + 1) % 4], c1 = t[(k + 1) % 4], c0 = t[k];
        mb.quad(a1, a0, c0, c1, scale(c, 0.9));
        V3 n = normalize(cross(a0 - a1, c1 - a1)) * 0.012, in0 = a0 + (c0 - a0) * 0.18, in1 = a1 + (c1 - a1) * 0.18, up0 = a0 + (c0 - a0) * 0.86, up1 = a1 + (c1 - a1) * 0.86;
        V3 e = (in1 - in0) * 0.08;
        mb.quad(in1 - e + n, in0 + e + n, up0 + e + n, up1 - e + n, glass);      // windows all round
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {                                    // wheels
            const int S = 10; double cx = sx * 0.80, cz = sz * 1.45, r = 0.36;
            u32 v = mb.vert(V3{cx + sx * 0.10, r, cz}, V3{(double)sx, 0, 0}, tyre);
            for (int k = 0; k <= S; k++) { double a = 2 * PI * k / S; mb.vert(V3{cx + sx * 0.10, r + r * m_sin(a), cz + r * m_cos(a)}, V3{(double)sx, 0, 0}, tyre); }
            for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
        }
    box(mb, V3{-0.90, 0.40, -2.42}, V3{0.90, 0.52, -2.35}, chrome); box(mb, V3{-0.90, 0.40, 2.35}, V3{0.90, 0.52, 2.42}, chrome);   // bumpers
    for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * 0.62 - 0.09, 0.66, -2.38}, V3{sx * 0.62 + 0.09, 0.84, -2.34}, rgb(0.95, 0.93, 0.80, 0));  // headlamps, lit after dark
}
static const Col CAR_COLOURS[6] = {{24, 24, 26, 255}, {92, 28, 30, 255}, {30, 58, 44, 255}, {34, 44, 78, 255}, {150, 150, 146, 255}, {196, 186, 150, 255}};
static Mesh car_mesh(Col c) { MeshBuilder mb; car_shape(mb, c); return mb.finish(); }
// a standing car as part of a larger mesh: at o, facing fwd
void car_emit(MeshBuilder& mb, V3 o, V3 fwd, int colour) {
    MeshBuilder tmp;
    car_shape(tmp, CAR_COLOURS[colour % 6]);
    V3 z = normalize(V3{fwd.x, 0, fwd.z}) * -1.0, x = cross(V3{0, 1, 0}, z);
    u32 base = (u32)mb.v.n;
    for (int i = 0; i < tmp.v.n; i++) {
        const Vertex& v = tmp.v[i];
        V3 p = o + x * v.p[0] + V3{0, v.p[1], 0} + z * v.p[2], n = x * v.n[0] + V3{0, v.n[1], 0} + z * v.n[2];
        mb.vert(p, n, Col{v.c[0], v.c[1], v.c[2], 255});       // a standing car's lamps are off
    }
    for (int i = 0; i + 2 < tmp.io.n; i += 3) mb.tri(base + tmp.io[i], base + tmp.io[i + 1], base + tmp.io[i + 2]);
    tmp.v.release(); tmp.io.release(); tmp.ib.release();
}

// What a moving car's lamps add after dark: a glow round each headlamp, their light on
// the road ahead, and two red tail lamps. -z is forward.
static Mesh car_glow() {
    MeshBuilder mb;
    auto halo = [&](V3 c, double r, Col col, double strength, double facing) {
        Col in = col, out = col; in.a = (u8)(strength * 255); out.a = 0;
        V3 n = {0, 0, facing};
        u32 v = mb.vert(c, n, in);
        for (int k = 0; k <= 12; k++) { double a = 2 * PI * k / 12; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
        for (int k = 0; k < 12; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
    };
    for (int sx = -1; sx <= 1; sx += 2) {
        halo(V3{sx * 0.62, 0.75, -2.40}, 0.42, rgb(1.0, 0.93, 0.70), 0.85, -1); halo(V3{sx * 0.62, 0.75, -2.41}, 0.12, rgb(1.0, 0.97, 0.85), 1.0, -1);
        halo(V3{sx * 0.70, 0.72, 2.44}, 0.16, rgb(1.0, 0.10, 0.06), 0.9, 1);
    }
    const int N = 8;                                                              // the beams on the road
    for (int k = 0; k < N; k++) {
        double u0 = (double)k / N, u1 = (double)(k + 1) / N, z0 = -2.6 - 30 * u0, z1 = -2.6 - 30 * u1, w0 = 0.9 + 3.2 * u0, w1 = 0.9 + 3.2 * u1;
        Col c0 = rgb(1.0, 0.92, 0.70, 0.26 * (1 - u0) * (1 - u0)), c1 = rgb(1.0, 0.92, 0.70, 0.26 * (1 - u1) * (1 - u1));
        V3 n = {0, 1, 0};
        u32 v = mb.vert(V3{-w0, 0.06, z0}, n, c0); mb.vert(V3{w0, 0.06, z0}, n, c0); mb.vert(V3{w1, 0.06, z1}, n, c1); mb.vert(V3{-w1, 0.06, z1}, n, c1);
        mb.tri(v, v + 1, v + 2, true); mb.tri(v, v + 2, v + 3, true);
    }
    return mb.finish();
}
const Mesh& traffic_glow(const Traffic& t) { return t.glow; }
Traffic* traffic_create(const World& w) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    Traffic* t = (Traffic*)el_alloc(sizeof(Traffic));
    memset((void*)t, 0, sizeof(Traffic));
    t->npaths = sc.npaths;
    t->paths = (TPath*)el_alloc(sizeof(TPath) * (usize)(sc.npaths + 1));
    int total = 0;
    for (int i = 0; i < sc.npaths; i++) total += sc.paths[i].n;
    t->cum = (float*)el_alloc(sizeof(float) * (usize)(total + 1)); t->h = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    t->s = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    for (int i = 0; i < sc.npaths; i++)
        for (int k = 0; k < sc.paths[i].n; k++) {
            const float* q = sc.ppts + (sc.paths[i].first + k) * 3; double s_, lat_;
            route_locate(rd, q[0], q[1], s_, lat_); t->s[sc.paths[i].first + k] = (float)s_;
        }
    int want = 0;
    for (int i = 0; i < sc.npaths; i++) {
        TPath& p = t->paths[i];
        p.first = sc.paths[i].first; p.n = sc.paths[i].n; p.ncross = 0;
        const float* q = sc.ppts + p.first * 3;
        double len = 0;
        for (int k = 0; k < p.n; k++) {
            if (k) len += m_sqrt((q[k * 3] - q[k * 3 - 3]) * (q[k * 3] - q[k * 3 - 3]) + (q[k * 3 + 1] - q[k * 3 - 2]) * (q[k * 3 + 1] - q[k * 3 - 2]));
            t->cum[p.first + k] = (float)len;
            t->h[p.first + k] = (float)world_road_ground(w, q[k * 3], q[k * 3 + 1]);
        }
        p.len = len;
        // a bridge that is not over our track: level between its ends
        for (int k = 0; k < p.n; k++) {
            if (q[k * 3 + 2] < 0.5) continue;
            int e = k;
            while (e + 1 < p.n && q[(e + 1) * 3 + 2] > 0.5) e++;
            int a = k > 0 ? k - 1 : k, b = e + 1 < p.n ? e + 1 : e, m = (k + e) / 2;
            bool over = false;
            for (int o = 0; o < sc.novers; o++) {
                V3 c = route_frame(rd, sc.overs[o].s).p;
                if ((q[m * 3] - c.x) * (q[m * 3] - c.x) + (q[m * 3 + 1] - c.z) * (q[m * 3 + 1] - c.z) < 80 * 80) over = true;
            }
            if (!over && b > a) for (int j = a; j <= b; j++) t->h[p.first + j] = t->h[p.first + a] + (t->h[p.first + b] - t->h[p.first + a]) * (j - a) / (b - a);
            k = e;
        }
        for (int c = 0; c < sc.ncross && p.ncross < 4; c++) {
            V3 cp = route_frame(rd, sc.cross[c].s).p;
            double best = 1e30; int bk = 0;
            for (int k = 0; k < p.n; k++) { double d = (q[k * 3] - cp.x) * (q[k * 3] - cp.x) + (q[k * 3 + 1] - cp.z) * (q[k * 3 + 1] - cp.z); if (d < best) { best = d; bk = k; } }
            if (best < 12 * 12) { p.crossD[p.ncross] = t->cum[p.first + bk]; p.crossI[p.ncross++] = c; }
        }
        want += 2 * ((int)(len / 170) + 1);
    }
    t->cars = (Car*)el_alloc(sizeof(Car) * (usize)(want + 1));
    for (int i = 0; i < sc.npaths; i++)
        for (int dir = -1; dir <= 1; dir += 2) {
            int n = (int)(t->paths[i].len / 170) + 1;
            for (int k = 0; k < n; k++) {
                Car& c = t->cars[t->ncars];
                c.path = i; c.dir = dir; c.colour = (int)(hash2(i * 7 + k, dir + 5) * 5.99);
                c.d = t->paths[i].len * (k + hash2(i + 100, k * 3 + dir)) / n; c.vmax = 9.5 + 4 * hash2(i + 300, k + dir * 17); c.v = c.vmax;
                t->ncars++;
            }
        }
    for (int i = 0; i < 6; i++) t->mesh[i] = car_mesh(CAR_COLOURS[i]);
    t->glow = car_glow();
    return t;
}

void traffic_step(Traffic& t, const Crossing* cr, double dt) {
    for (int i = 0; i < t.ncars; i++) {
        Car& c = t.cars[i];
        const TPath& p = t.paths[c.path];
        double limit = c.vmax;
        bool hard = false;
        for (int k = 0; k < p.ncross; k++) {                 // a working crossing ahead
            const Crossing& x = cr[p.crossI[k]];
            if (!x.active && x.gate < 0.05) continue;
            double toTrack = (p.crossD[k] - c.d) * c.dir;    // to the middle of the crossing
            if (toTrack < 7) continue;                       // on the tracks already, or past: clear off
            double dist = toTrack - 15;                      // to the stop line
            double v = m_sqrt(2 * 2.4 * m_max(dist, 0));
            if (c.v <= v + 1.5) limit = m_min(limit, v);     // stop at the line if we still can
            else if (x.gate > 0.15) hard = true;             // too late for the line, but the gate is coming down: stop short of it anyway
        }
        if (hard) limit = m_max(c.v - 7.0 * dt, 0);
        for (int j = 0; j < t.ncars; j++) {                  // the car in front
            const Car& o = t.cars[j];
            if (j == i || o.path != c.path || o.dir != c.dir) continue;
            double gap = (o.d - c.d) * c.dir;
            if (gap > 0 && gap < 70) limit = m_min(limit, m_sqrt(2 * 2.4 * m_max(gap - 8, 0)));
        }
        c.v = c.v > limit ? limit : m_min(c.v + 1.3 * dt, limit);
        c.d += c.dir * c.v * dt;
        if (c.d > p.len) c.d -= p.len;
        if (c.d < 0) c.d += p.len;
    }
}

int traffic_count(const Traffic& t) { return t.ncars; }
double traffic_car_speed(const Traffic& t, int i) { return t.cars[i].v; }
const Mesh& traffic_mesh(const Traffic& t, int i) { return t.mesh[t.cars[i].colour]; }
// where car i is: its position on the road, and the way it faces
double traffic_car_s(const Traffic& t, int i) {
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path];
    int lo = 0, hi = p.n - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= c.d) lo = m; else hi = m; }
    return t.s[p.first + lo];
}
V3 traffic_car(const Traffic& t, const SceneData& sc, int i, V3& fwd) {
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path];
    int lo = 0, hi = p.n - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= c.d) lo = m; else hi = m; }
    const float* q = sc.ppts + (p.first + lo) * 3;
    double seg = t.cum[p.first + hi] - t.cum[p.first + lo], u = seg > 1e-6 ? (c.d - t.cum[p.first + lo]) / seg : 0;
    fwd = normalize(V3{(q[3] - q[0]) * c.dir, 0, (q[4] - q[1]) * c.dir});
    V3 right = cross(fwd, V3{0, 1, 0});
    V3 pos = {q[0] + (q[3] - q[0]) * u, t.h[p.first + lo] + (t.h[p.first + hi] - t.h[p.first + lo]) * u + 0.15, q[1] + (q[4] - q[1]) * u};
    return pos + right * 1.7;                                // keep to the right
}
