// Street traffic: cars run both ways along the through streets, keep their
// distance, and stop for a grade crossing whose protection is working.
#include "sim.h"
#include "line.h"

// Vehicles: six colours of sedan, then a pickup, a tractor and semi-trailer, a dump truck, a
// city bus, a police car and a fire engine. Half-lengths for spacing and for the lamps.
enum { V_PICKUP = 6, V_SEMI, V_DUMP, V_BUS, V_POLICE, V_FIRE, V_KINDS };
static const double V_HALF[V_KINDS] = {2.42, 2.42, 2.42, 2.42, 2.42, 2.42, 2.65, 7.4, 3.5, 5.4, 2.42, 4.3};
static const double V_LAMP_Y[V_KINDS] = {0.75, 0.75, 0.75, 0.75, 0.75, 0.75, 0.80, 1.05, 1.05, 0.95, 0.75, 1.05};
struct TPath {
    int first, n; double len; int kind, density;
    int ncross; double crossD[6]; int crossI[6];                  // gated crossings of our line
    float gate[6][2];                                             // how far before the crossing's middle the gate arm stands across this street, for a vehicle going up it (0) and down it (1)
    int nrail; double railD[4], railS[4];                         // other places it crosses our tracks at grade
    int ctl0, nctl;                                               // its traffic signals and stop signs, in order along it
    int car0[2], ncar[2];                                         // its cars, each way
    double s0, s1;                                                // the stretch of our line it runs beside
    bool street;                                                  // some of it lies along a street our track lies in (Milwaukee)
    unsigned char livery;                                         // its buses' paint: the company that ran the buses where it lies (0.2.37)
};
struct Car { int path, dir, kind; float u; bool on, beacon, shove; int held; double d, v, vmax, wait; };      // shove: the vehicle behind is on the tracks and must get off: move on
struct Traffic {
    int npaths; TPath* paths; float* cum; float* h; float* s;     // s: each point's distance along the line
    float* bend;                                                  // the speed each point of a street can be taken at (m/s; 99: no bend there)
    int ncars; Car* cars; int* order; Mesh mesh[V_KINDS], glow[V_KINDS], beacon[V_KINDS];      // order: each street's cars, each way, sorted along their way
    Mesh bus[6];                                                  // a bus in each company's paint (BL_ below)
    const SceneData* sc; double lastClock; int weekday;
};

static void box(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
    mb.quad(p[2], p[6], p[7], p[3], c); mb.quad(p[0], p[1], p[5], p[4], scale(c, 0.6));
    mb.quad(p[1], p[3], p[7], p[5], scale(c, 0.85)); mb.quad(p[0], p[4], p[6], p[2], scale(c, 0.85));
    mb.quad(p[4], p[5], p[7], p[6], scale(c, 0.75)); mb.quad(p[0], p[2], p[3], p[1], scale(c, 0.75));
}
// A sedan of the late 1940s in outline: long bonnet, rounded cabin set back, boot. -z is forward.
// A wheel with its tyre: the outer face (xo: where it stands across the vehicle; sx: which side), the tread `width` wide
// running in under the body, the inner face, and a hub cap. (They were flat discs.)
static void tyre_wheel(MeshBuilder& mb, double xo, double cz, double r, int sx, double width, Col hub) {
    const int S = 10; const Col tyre = rgb(0.07, 0.07, 0.07), tread = rgb(0.10, 0.10, 0.10);
    double xi = xo - sx * width;
    for (int f = 0; f < 1; f++) {                                               // (the inner face is never seen: left out)
        double x = f ? xi : xo; V3 n = {(double)(f ? -sx : sx), 0, 0};
        u32 v = mb.vert(V3{x, r, cz}, n, tyre);
        for (int k = 0; k <= S; k++) { double a = 2 * PI * k / S; mb.vert(V3{x, r + r * m_sin(a), cz + r * m_cos(a)}, n, tyre); }
        for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
    }
    for (int k = 0; k < S; k++) {
        double a0 = 2 * PI * k / S, a1 = 2 * PI * (k + 1) / S;
        V3 p0 = {xo, r + r * m_sin(a0), cz + r * m_cos(a0)}, p1 = {xo, r + r * m_sin(a1), cz + r * m_cos(a1)}, q0 = p0, q1 = p1; q0.x = q1.x = xi;
        V3 n0 = {0, m_sin(a0), m_cos(a0)}, n1 = {0, m_sin(a1), m_cos(a1)};
        u32 v = mb.vert(p0, n0, tread); mb.vert(p1, n1, tread); mb.vert(q1, n1, tread); mb.vert(q0, n0, tread);
        mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
    }
    double h = r * 0.48, x = xo + sx * 0.012; V3 n = {(double)sx, 0, 0};
    u32 v = mb.vert(V3{x, r, cz}, n, hub);
    for (int k = 0; k <= S; k++) { double a = 2 * PI * k / S; mb.vert(V3{x, r + h * m_sin(a), cz + h * m_cos(a)}, n, scale(hub, 0.85)); }
    for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
}
// ---- Bodies of about 1946-50 in outline (after 0.2.63; they were boxes): each is lofted from sections across the vehicle,
// so that a bonnet stands narrower than the body, a roof is rounded, the back falls away and the mudguards stand out from
// the sides with the lamps in them. Forms are general to the years (the "fat-fendered" sedans, the pickups and the
// conventional trucks of 1946-50, the rounded transit bus), not any one maker's: ASSUMED. -z is forward. ----
static const Col V_GLASS = {26, 33, 38, 255}, V_CHROME = {191, 194, 199, 255}, V_DARK = {36, 36, 38, 255};
static void faceq(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {      // a quad whose lit side is toward `want`
    if (dot(cross(b - a, d - a), want) < 0) { V3 t = b; b = d; d = t; }
    mb.quad(a, b, c, d, col);
}
// A section across a body at z: half-width and height at the sill, at the belt and at the top.
struct Sec { double z, w0, y0, w1, y1, w2, y2; };
static void loft(MeshBuilder& mb, const Sec* s, int n, Col c, int caps = 3) {       // caps: 1 the front end closed, 2 the rear
    for (int i = 0; i + 1 < n; i++) {
        const Sec &a = s[i], &b = s[i + 1];
        for (int sx = -1; sx <= 1; sx += 2) {
            faceq(mb, V3{sx * a.w0, a.y0, a.z}, V3{sx * b.w0, b.y0, b.z}, V3{sx * b.w1, b.y1, b.z}, V3{sx * a.w1, a.y1, a.z}, scale(c, 0.86), V3{(double)sx, 0, 0});
            faceq(mb, V3{sx * a.w1, a.y1, a.z}, V3{sx * b.w1, b.y1, b.z}, V3{sx * b.w2, b.y2, b.z}, V3{sx * a.w2, a.y2, a.z}, scale(c, 0.93), V3{(double)sx, 0.5, 0});
        }
        faceq(mb, V3{-a.w2, a.y2, a.z}, V3{a.w2, a.y2, a.z}, V3{b.w2, b.y2, b.z}, V3{-b.w2, b.y2, b.z}, c, V3{0, 1, 0});
    }
    for (int e = 0; e < 2; e++) if (caps & (1 << e)) {
        const Sec& a = s[e ? n - 1 : 0]; V3 w = {0, 0, e ? 1.0 : -1.0};
        faceq(mb, V3{-a.w0, a.y0, a.z}, V3{a.w0, a.y0, a.z}, V3{a.w1, a.y1, a.z}, V3{-a.w1, a.y1, a.z}, scale(c, 0.80), w);
        faceq(mb, V3{-a.w1, a.y1, a.z}, V3{a.w1, a.y1, a.z}, V3{a.w2, a.y2, a.z}, V3{-a.w2, a.y2, a.z}, scale(c, 0.80), w);
    }
}
// A pane of glass standing just off a face: a, b along the face's foot, d, c along its head; mu, mv: the shares of the
// face left clear at each side and at foot and head.
static void pane(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, double mu, double mv, V3 want, Col g = V_GLASS) {
    V3 n = normalize(cross(b - a, d - a)); if (dot(n, want) < 0) n = n * -1.0;
    auto P = [&](double u, double v) { V3 lo = a + (b - a) * u, hi = d + (c - d) * u; return lo + (hi - lo) * v + n * 0.014; };
    faceq(mb, P(mu, mv), P(1 - mu, mv), P(1 - mu, 1 - mv), P(mu, 1 - mv), g, want);
}
// A mudguard standing out from a body's side, from xi out to xo: its crown's height at each z (p: z, y), down to `foot`.
static void mudguard(MeshBuilder& mb, int sx, double xi, double xo, const double (*p)[2], int n, double foot, Col c) {
    const double ch = 0.10 * (xo - xi > 0.3 ? 1.0 : 0.7);
    for (int i = 0; i + 1 < n; i++) {
        double z0 = p[i][0], y0 = p[i][1], z1 = p[i + 1][0], y1 = p[i + 1][1];
        faceq(mb, V3{sx * xo, foot, z0}, V3{sx * xo, foot, z1}, V3{sx * xo, y1 - ch, z1}, V3{sx * xo, y0 - ch, z0}, scale(c, 0.86), V3{(double)sx, 0, 0});
        faceq(mb, V3{sx * xo, y0 - ch, z0}, V3{sx * xo, y1 - ch, z1}, V3{sx * (xo - ch), y1, z1}, V3{sx * (xo - ch), y0, z0}, scale(c, 0.95), V3{(double)sx, 1, 0});
        faceq(mb, V3{sx * (xo - ch), y0, z0}, V3{sx * (xo - ch), y1, z1}, V3{sx * xi, y1, z1}, V3{sx * xi, y0, z0}, c, V3{0, 1, 0});
    }
    for (int e = 0; e < 2; e++) {
        double z = p[e ? n - 1 : 0][0], y = p[e ? n - 1 : 0][1];
        faceq(mb, V3{sx * xi, foot, z}, V3{sx * xo, foot, z}, V3{sx * xo, y - ch, z}, V3{sx * xi, y, z}, scale(c, 0.80), V3{0, 0, e ? 1.0 : -1.0});
    }
}
static void head_lamp(MeshBuilder& mb, double x, double y, double z, double r) {   // a lamp's face: lit after dark (alpha 0)
    faceq(mb, V3{x - r, y - r, z}, V3{x + r, y - r, z}, V3{x + r, y + r, z}, V3{x - r, y + r, z}, rgb(0.95, 0.93, 0.80, 0), V3{0, 0, -1});
}
// A sedan of the late 1940s: a tall narrow bonnet between mudguards that carry the lamps, a rounded cabin with a
// windscreen in two panes, the back falling away to the bumper, the rear mudguards standing out.
static void car_shape(MeshBuilder& mb, Col c) {
    static const Sec B[] = {
        {-2.30, 0.30, 0.44, 0.34, 0.80, 0.24, 0.90},      // the nose, where the grille is
        {-2.05, 0.48, 0.36, 0.50, 0.90, 0.36, 1.03},
        {-1.30, 0.60, 0.34, 0.60, 0.97, 0.46, 1.10},
        {-0.72, 0.84, 0.32, 0.84, 1.00, 0.66, 1.12},      // the cowl: the foot of the windscreen
        {-0.28, 0.86, 0.32, 0.84, 1.00, 0.60, 1.56},      // the head of the windscreen
        { 0.32, 0.86, 0.32, 0.84, 1.00, 0.62, 1.63},
        { 0.95, 0.86, 0.32, 0.84, 1.00, 0.60, 1.55},
        { 1.55, 0.84, 0.34, 0.80, 0.98, 0.56, 1.12},      // the foot of the rear window
        { 2.10, 0.70, 0.38, 0.66, 0.86, 0.46, 0.94},
        { 2.34, 0.56, 0.42, 0.52, 0.70, 0.36, 0.78}};
    const int n = sizeof B / sizeof *B;
    loft(mb, B, n, c);
    auto T = [&](int i, double sx) { return V3{sx * B[i].w2, B[i].y2, B[i].z}; };
    auto L = [&](int i, double sx) { return V3{sx * B[i].w1, B[i].y1, B[i].z}; };
    pane(mb, T(3, -1), T(3, 0), T(4, 0), T(4, -1), 0.07, 0.13, V3{0, 0.5, -1}); pane(mb, T(3, 0), T(3, 1), T(4, 1), T(4, 0), 0.07, 0.13, V3{0, 0.5, -1});
    pane(mb, T(7, -1), T(7, 1), T(6, 1), T(6, -1), 0.24, 0.22, V3{0, 0.5, 1});
    for (int sx = -1; sx <= 1; sx += 2) {
        pane(mb, L(4, sx), L(5, sx), T(5, sx), T(4, sx), 0.08, 0.14, V3{(double)sx, 0.3, 0}); pane(mb, L(5, sx), L(6, sx), T(6, sx), T(5, sx), 0.08, 0.14, V3{(double)sx, 0.3, 0});
        static const double F[][2] = {{-2.36, 0.60}, {-2.08, 0.86}, {-1.45, 0.93}, {-0.85, 0.80}, {-0.40, 0.62}}, R[][2] = {{0.72, 0.62}, {1.08, 0.84}, {1.50, 0.89}, {2.05, 0.78}, {2.36, 0.58}};
        mudguard(mb, sx, 0.46, 0.93, F, 5, 0.30, c); mudguard(mb, sx, 0.76, 0.94, R, 5, 0.30, c);
        for (int sz = -1; sz <= 1; sz += 2) tyre_wheel(mb, sx * 0.95, sz * 1.45, 0.36, sx, 0.19, V_CHROME);
        head_lamp(mb, sx * 0.66, 0.74, -2.31, 0.09);
    }
    faceq(mb, V3{-0.27, 0.47, -2.315}, V3{0.27, 0.47, -2.315}, V3{0.31, 0.79, -2.315}, V3{-0.31, 0.79, -2.315}, V_CHROME, V3{0, 0, -1});      // the grille
    box(mb, V3{-0.92, 0.38, -2.44}, V3{0.92, 0.50, -2.37}, V_CHROME); box(mb, V3{-0.92, 0.38, 2.36}, V3{0.92, 0.50, 2.43}, V_CHROME);       // bumpers
}
static const Col CAR_COLOURS[6] = {{24, 24, 26, 255}, {92, 28, 30, 255}, {30, 58, 44, 255}, {34, 44, 78, 255}, {150, 150, 146, 255}, {196, 186, 150, 255}};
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

// ---- the other vehicles, in outline ----
static void wheel(MeshBuilder& mb, double cx, double cz, double r, int sx, double halfW) { (void)cx; tyre_wheel(mb, sx * halfW, cz, r, sx, r > 0.45 ? 0.27 : 0.19, r > 0.45 ? rgb(0.30, 0.30, 0.31) : rgb(0.62, 0.63, 0.65)); }
static void lamps(MeshBuilder& mb, double halfW, double y, double front) {
    for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * (halfW - 0.26) - 0.09, y - 0.09, front - 0.04}, V3{sx * (halfW - 0.26) + 0.09, y + 0.09, front}, rgb(0.95, 0.93, 0.80, 0));
}
static void glass_band(MeshBuilder& mb, double x0, double x1, double y0, double y1, double z0, double z1) {
    Col g = rgb(0.10, 0.13, 0.15);
    mb.quad(V3{x1 + 0.01, y0, z1}, V3{x1 + 0.01, y0, z0}, V3{x1 + 0.01, y1, z0}, V3{x1 + 0.01, y1, z1}, g);
    mb.quad(V3{x0 - 0.01, y0, z0}, V3{x0 - 0.01, y0, z1}, V3{x0 - 0.01, y1, z1}, V3{x0 - 0.01, y1, z0}, g);
}
// A city bus, in the paint of the company that ran the buses where it runs (0.2.37; docs/DATA.md). Bands from the
// ground up: a skirt, below the windows, a belt line at the sills, through the windows, above them, and the roof.
//   BL_CTA        Chicago Transit Authority: its standard green and cream, the Mercury green, Croydon cream and Swamp Holly
//                 orange of its 1950 'L' cars and the Surface Lines' postwar streetcars (chosen to make bus and rail one
//                 system); laid out as on those cars (ASSUMED on a bus): green below, an orange line, cream through the
//                 windows, green above
//   BL_CSL        a Chicago bus not yet repainted from the Surface Lines' red and cream with black trim (layout ASSUMED)
//   BL_KENOSHA    Kenosha Motor Coach Lines: orange, as its trolley buses are remembered (the cream window band ASSUMED)
//   BL_RACINE     Racine Motor Coach Lines, Brooks Stevens's scheme of 1940, still worn in 1968: silver roof, an orange line
//                 at the roof, maroon through the windows, cream sides, maroon skirt
//   BL_MILWAUKEE  The Milwaukee Electric Railway & Transport Co. ("The Transport Co."): orange, with the ivory of its one-man
//                 streetcars above (layout ASSUMED)
//   BL_PLAIN      where the company's colours are not known (Evanston, Waukegan and North Chicago): green and cream, as before
enum { BL_PLAIN, BL_CTA, BL_CSL, BL_KENOSHA, BL_RACINE, BL_MILWAUKEE, BL_N };
static_assert(BL_N == 6, "Traffic::bus holds one bus for each paint");
static void bus_paint(int l, Col* c) {                                              // skirt, lower, belt, windows, above, roof
    const Col cream = rgb(0.87, 0.83, 0.67), ivory = rgb(0.91, 0.88, 0.77);
    if (l == BL_CTA) { const Col g = rgb(0.22, 0.40, 0.27), o = rgb(0.87, 0.45, 0.16); c[0] = g; c[1] = g; c[2] = o; c[3] = cream; c[4] = g; c[5] = g; }
    else if (l == BL_CSL) { const Col r = rgb(0.60, 0.13, 0.10), k = rgb(0.08, 0.08, 0.08); c[0] = k; c[1] = r; c[2] = k; c[3] = cream; c[4] = cream; c[5] = cream; }
    else if (l == BL_KENOSHA) { const Col o = rgb(0.86, 0.43, 0.13); c[0] = o; c[1] = o; c[2] = o; c[3] = cream; c[4] = o; c[5] = o; }
    else if (l == BL_RACINE) { const Col m = rgb(0.42, 0.12, 0.13), o = rgb(0.88, 0.47, 0.15); c[0] = m; c[1] = cream; c[2] = cream; c[3] = m; c[4] = o; c[5] = rgb(0.74, 0.75, 0.77); }
    else { const Col o = rgb(0.88, 0.45, 0.14); c[0] = o; c[1] = o; c[2] = o; c[3] = ivory; c[4] = ivory; c[5] = ivory; }
}
static void bus_body(MeshBuilder& mb, int l) {
    if (l == BL_PLAIN) {                                                            // ASSUMED livery: green below the windows, cream above
        Col lo = rgb(0.18, 0.36, 0.22), hi = rgb(0.86, 0.82, 0.66);
        box(mb, V3{-1.26, 0.45, -5.40}, V3{1.26, 1.45, 5.40}, lo);
        box(mb, V3{-1.26, 1.45, -5.40}, V3{1.26, 3.00, 5.40}, hi);
        box(mb, V3{-1.10, 3.00, -5.10}, V3{1.10, 3.12, 5.10}, hi);
    } else {
        Col c[6]; bus_paint(l, c);
        const double y[6] = {0.45, 0.70, 1.45, 1.58, 2.55, 3.00};
        for (int b = 0; b < 5; b++) box(mb, V3{-1.26, y[b], -5.40}, V3{1.26, y[b + 1], 5.40}, c[b]);
        box(mb, V3{-1.10, 3.00, -5.10}, V3{1.10, 3.12, 5.10}, c[5]);
    }
    glass_band(mb, -1.26, 1.26, 1.65, 2.45, -4.60, 4.90);
    box(mb, V3{-1.10, 1.50, -5.42}, V3{1.10, 2.55, -5.40}, rgb(0.10, 0.13, 0.15));   // windscreen
    box(mb, V3{-0.80, 2.70, -5.43}, V3{0.80, 2.92, -5.40}, rgb(0.92, 0.90, 0.80, 0)); // destination sign, lit
    for (int sx = -1; sx <= 1; sx += 2) { wheel(mb, 0, -3.6, 0.50, sx, 1.27); wheel(mb, 0, 3.4, 0.50, sx, 1.27); }
    lamps(mb, 1.26, 0.95, -5.40);
}
static Mesh bus_mesh(int l) { MeshBuilder mb; bus_body(mb, l); return mb.finish(); }
// Which company's buses run on a street, by where its middle lies: its latitude from the route's origin (6,364 km, the
// meridian's radius of curvature here, as tools/build_route.py projects; good to a few metres along the whole line).
static int bus_livery_of(const RouteData& rd, double z) {
    const double lat = rd.lat0 - z / 6364052.2 * (180.0 / PI);
    if (lat < 42.0195) return BL_CTA;                                               // Chicago, south of Howard Street
    if (lat > 42.4919 && lat < 42.66) return BL_KENOSHA;                            // from the state line
    if (lat >= 42.66 && lat < 42.84) return BL_RACINE;
    if (lat > 42.92) return BL_MILWAUKEE;
    return BL_PLAIN;
}
static Mesh vehicle_mesh(int kind) {
    MeshBuilder mb;
    Col tyre = rgb(0.07, 0.07, 0.07); (void)tyre;
    if (kind < 6 || kind == V_POLICE) {
        car_shape(mb, kind == V_POLICE ? rgb(0.08, 0.08, 0.09) : CAR_COLOURS[kind]);
        if (kind == V_POLICE) {                                                     // ASSUMED: a black car, white doors, a red lamp on the roof
            for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * 0.885 - 0.01, 0.40, -0.55}, V3{sx * 0.885 + 0.01, 0.90, 1.05}, rgb(0.85, 0.85, 0.82));
            box(mb, V3{-0.12, 1.56, 0.30}, V3{0.12, 1.74, 0.54}, rgb(0.70, 0.08, 0.06));
        }
    } else if (kind == V_PICKUP) {                                                  // cab forward, open bed behind
        Col c = rgb(0.20, 0.30, 0.22);
        box(mb, V3{-0.92, 0.36, -2.65}, V3{0.92, 1.00, -0.45}, c);                  // bonnet and front
        box(mb, V3{-0.92, 0.36, -0.45}, V3{0.92, 1.95, 0.75}, c);                   // cab
        glass_band(mb, -0.92, 0.92, 1.30, 1.80, -0.35, 0.60);
        box(mb, V3{-0.84, 1.30, -0.47}, V3{0.84, 1.80, -0.45}, rgb(0.10, 0.13, 0.15));
        box(mb, V3{-0.95, 0.55, 0.80}, V3{0.95, 0.72, 2.65}, rgb(0.25, 0.20, 0.15));  // bed floor
        for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * 0.95 - 0.05, 0.72, 0.80}, V3{sx * 0.95 + 0.05, 1.25, 2.65}, c);
        box(mb, V3{-0.95, 0.72, 2.60}, V3{0.95, 1.25, 2.65}, c);
        for (int sx = -1; sx <= 1; sx += 2) { wheel(mb, 0, -1.75, 0.38, sx, 0.94); wheel(mb, 0, 1.80, 0.38, sx, 0.94); }
        lamps(mb, 0.92, 0.80, -2.65);
    } else if (kind == V_SEMI) {                                                    // tractor with a long nose, and a box trailer
        Col c = rgb(0.62, 0.16, 0.10), trailer = rgb(0.72, 0.72, 0.68);
        box(mb, V3{-1.05, 0.55, -7.40}, V3{1.05, 1.55, -5.20}, c);                  // nose
        box(mb, V3{-1.15, 0.55, -5.20}, V3{1.15, 2.75, -3.80}, c);                  // cab
        glass_band(mb, -1.15, 1.15, 1.95, 2.55, -5.10, -4.20);
        box(mb, V3{-0.98, 1.95, -5.22}, V3{0.98, 2.55, -5.20}, rgb(0.10, 0.13, 0.15));
        box(mb, V3{-0.95, 0.55, -3.80}, V3{0.95, 0.95, -1.80}, rgb(0.15, 0.15, 0.15));   // chassis under the coupling
        box(mb, V3{-1.25, 1.15, -3.20}, V3{1.25, 3.95, 7.40}, trailer);             // trailer
        for (int sx = -1; sx <= 1; sx += 2) { wheel(mb, 0, -6.4, 0.50, sx, 1.08); wheel(mb, 0, -2.6, 0.50, sx, 1.08); wheel(mb, 0, 5.4, 0.50, sx, 1.12); wheel(mb, 0, 6.5, 0.50, sx, 1.12); }
        lamps(mb, 1.05, 1.05, -7.40);
    } else if (kind == V_DUMP) {
        Col c = rgb(0.30, 0.34, 0.30), body = rgb(0.80, 0.52, 0.12);
        box(mb, V3{-1.10, 0.60, -3.50}, V3{1.10, 1.60, -2.10}, c);                  // nose
        box(mb, V3{-1.20, 0.60, -2.10}, V3{1.20, 2.65, -0.90}, c);                  // cab
        glass_band(mb, -1.20, 1.20, 1.85, 2.45, -2.00, -1.10);
        box(mb, V3{-1.04, 1.85, -2.12}, V3{1.04, 2.45, -2.10}, rgb(0.10, 0.13, 0.15));
        box(mb, V3{-1.25, 1.10, -0.70}, V3{1.25, 2.55, 3.50}, body);                // the dump body
        box(mb, V3{-1.10, 0.60, -0.90}, V3{1.10, 1.10, 3.40}, rgb(0.15, 0.15, 0.15));
        for (int sx = -1; sx <= 1; sx += 2) { wheel(mb, 0, -2.7, 0.52, sx, 1.12); wheel(mb, 0, 1.6, 0.52, sx, 1.16); wheel(mb, 0, 2.8, 0.52, sx, 1.16); }
        lamps(mb, 1.10, 1.05, -3.50);
    } else if (kind == V_BUS) {
        bus_body(mb, BL_PLAIN);
    } else {                                                                        // a fire engine: a red pumper with a ladder
        Col c = rgb(0.72, 0.08, 0.06), chrome = rgb(0.75, 0.76, 0.78);
        box(mb, V3{-1.10, 0.60, -4.30}, V3{1.10, 1.70, -2.90}, c);
        box(mb, V3{-1.20, 0.60, -2.90}, V3{1.20, 2.50, -1.60}, c);
        glass_band(mb, -1.20, 1.20, 1.80, 2.35, -2.80, -1.80);
        box(mb, V3{-1.04, 1.80, -2.92}, V3{1.04, 2.35, -2.90}, rgb(0.10, 0.13, 0.15));
        box(mb, V3{-1.25, 0.60, -1.60}, V3{1.25, 2.05, 4.30}, c);
        for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * 0.55 - 0.05, 2.30, -2.50}, V3{sx * 0.55 + 0.05, 2.40, 4.50}, chrome);   // the ladder's rails
        for (int k = 0; k < 14; k++) box(mb, V3{-0.55, 2.30, -2.40 + k * 0.5}, V3{0.55, 2.38, -2.36 + k * 0.5}, chrome);
        box(mb, V3{-0.15, 2.50, -2.40}, V3{0.15, 2.72, -2.10}, rgb(0.70, 0.08, 0.06));        // the red lamp on the cab
        for (int sx = -1; sx <= 1; sx += 2) { wheel(mb, 0, -3.2, 0.52, sx, 1.12); wheel(mb, 0, 2.8, 0.52, sx, 1.22); }
        lamps(mb, 1.10, 1.05, -4.30);
    }
    if (kind == V_PICKUP || kind >= V_SEMI) {
        box(mb, V3{-1.0, 0.45, -V_HALF[kind] - 0.08}, V3{1.0, 0.58, -V_HALF[kind]}, rgb(0.60, 0.60, 0.60));   // front bumper
    }
    return mb.finish();
}
// What a moving vehicle's lamps add after dark: a glow round each headlamp, their light on the
// road ahead, and two red tail lamps. -z is forward.
static Mesh vehicle_glow(int kind) {
    MeshBuilder mb;
    double hl = V_HALF[kind], y = V_LAMP_Y[kind], hw = kind < 6 || kind == V_POLICE ? 0.62 : 0.80;
    auto halo = [&](V3 c, double r, Col col, double strength, double facing) {
        Col in = col, out = col; in.a = (u8)(strength * 255); out.a = 0;
        V3 n = {0, 0, facing};
        u32 v = mb.vert(c, n, in);
        for (int k = 0; k <= 12; k++) { double a = 2 * PI * k / 12; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
        for (int k = 0; k < 12; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
    };
    for (int sx = -1; sx <= 1; sx += 2) {
        halo(V3{sx * hw, y, -hl - 0.02}, 0.42, rgb(1.0, 0.93, 0.70), 0.85, -1); halo(V3{sx * hw, y, -hl - 0.03}, 0.12, rgb(1.0, 0.97, 0.85), 1.0, -1);
        halo(V3{sx * (hw + 0.08), y - 0.03, hl + 0.04}, 0.16, rgb(1.0, 0.10, 0.06), 0.9, 1);
    }
    const int N = 8;                                                              // the beams on the road
    for (int k = 0; k < N; k++) {
        double u0 = (double)k / N, u1 = (double)(k + 1) / N, z0 = -hl - 0.2 - 30 * u0, z1 = -hl - 0.2 - 30 * u1, w0 = 0.9 + 3.2 * u0, w1 = 0.9 + 3.2 * u1;
        Col c0 = rgb(1.0, 0.92, 0.70, 0.26 * (1 - u0) * (1 - u0)), c1 = rgb(1.0, 0.92, 0.70, 0.26 * (1 - u1) * (1 - u1));
        V3 n = {0, 1, 0};
        u32 v = mb.vert(V3{-w0, 0.06, z0}, n, c0); mb.vert(V3{w0, 0.06, z0}, n, c0); mb.vert(V3{w1, 0.06, z1}, n, c1); mb.vert(V3{-w1, 0.06, z1}, n, c1);
        mb.tri(v, v + 1, v + 2, true); mb.tri(v, v + 2, v + 3, true);
    }
    return mb.finish();
}
// the flashing red lamp on a police car or a fire engine, when it is lit: a soft disc about the origin, facing +z, which
// the drawing turns to face the eye wherever it is seen from (0.2.36: two discs fixed facing ahead and astern were seen
// edge-on, a thin red line, from the side). Where the lamp stands on each, in the vehicle's frame (-z forward):
static const V3 BEACON_AT_POLICE = {0, 1.66, 0.42}, BEACON_AT_FIRE = {0, 2.62, -2.25};
static Mesh beacon_glow() {
    MeshBuilder mb;
    auto halo = [&](double r, double strength) {
        Col in = rgb(1.0, 0.12, 0.06), out = in; in.a = (u8)(strength * 255); out.a = 0;
        V3 n = {0, 0, 1};
        u32 v = mb.vert(V3{0, 0, 0}, n, in);
        for (int k = 0; k <= 12; k++) { double a = 2 * PI * k / 12; mb.vert(V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
        for (int k = 0; k < 12; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
    };
    halo(0.9, 0.75); halo(0.25, 1.0);
    return mb.finish();
}

// ---- how much traffic: by the hour, the kind of street and how built up it is ----
// ASSUMED shapes: the weekday rush hours, a quieter Saturday, Sunday afternoons out. The evening
// stays busy, as city counts of the time had it (well over half the peak hour's traffic at 7 and 8
// p.m.: shopping nights, the pictures, the theatres downtown), with Saturday night the busiest.
static const float DEMAND_WEEK[24] = {0.16f, 0.10f, 0.07f, 0.06f, 0.07f, 0.16f, 0.42f, 0.85f, 1.00f, 0.78f, 0.66f, 0.68f, 0.74f, 0.72f, 0.70f, 0.76f, 0.92f, 1.00f, 0.86f, 0.72f, 0.64f, 0.54f, 0.42f, 0.28f};
static const float DEMAND_SAT[24] = {0.22f, 0.14f, 0.09f, 0.06f, 0.06f, 0.09f, 0.20f, 0.34f, 0.48f, 0.62f, 0.72f, 0.76f, 0.78f, 0.76f, 0.74f, 0.74f, 0.72f, 0.70f, 0.68f, 0.70f, 0.70f, 0.64f, 0.52f, 0.36f};
static const float DEMAND_SUN[24] = {0.18f, 0.12f, 0.08f, 0.06f, 0.05f, 0.06f, 0.09f, 0.15f, 0.26f, 0.38f, 0.46f, 0.52f, 0.58f, 0.62f, 0.64f, 0.64f, 0.62f, 0.58f, 0.54f, 0.50f, 0.44f, 0.36f, 0.28f, 0.22f};
static double demand(double clock, int weekday) {
    const float* d = weekday == 0 ? DEMAND_SUN : weekday == 6 ? DEMAND_SAT : DEMAND_WEEK;
    double h = clock / 3600; h -= 24 * m_floor(h / 24);
    int a = (int)h % 24, b = (a + 1) % 24; double f = h - m_floor(h);
    return d[a] + (d[b] - d[a]) * f;
}
static double share(const TPath& p) {
    double kf = p.kind <= 0 ? 1.0 : p.kind == 1 ? 0.75 : p.kind == 2 ? 0.5 : 0.32;
    return kf * (0.35 + 0.75 * p.density / 255.0);       // may pass 1 on a crowded main street: every slot taken
}
// what a slot on a street carries: mostly sedans; trucks, buses on the main streets of town
static int vehicle_kind(const TPath& p, double r, double r2) {
    bool main = p.kind <= 1, town = p.density > 90;
    double bus = main && town ? 0.07 : 0, semi = main ? (town ? 0.04 : 0.08) : 0.0, dump = 0.025, pickup = town ? 0.07 : 0.18, police = 0.015, fire = 0.002;      // (0.2.7: fire engines on a call were twice as common, in town and out)
    double x = r;
    if ((x -= fire) < 0) return V_FIRE;
    if ((x -= police) < 0) return V_POLICE;
    if ((x -= bus) < 0) return V_BUS;
    if ((x -= semi) < 0) return V_SEMI;
    if ((x -= dump) < 0) return V_DUMP;
    if ((x -= pickup) < 0) return V_PICKUP;
    return (int)(r2 * 5.99);
}

// A signalled junction runs a fixed cycle (ASSUMED 60 s): one street green 27 s, amber 3 s,
// then the other. Junctions are not linked; each has its own offset.
int traffic_signal(int junction, int axis, double clock) {
    const double C = 60;
    double t = clock + hash2(junction, 77) * C + (axis ? C / 2 : 0);
    t -= C * m_floor(t / C);
    return t < 27 ? 0 : t < 30 ? 1 : 2;
}

const Mesh& traffic_glow(const Traffic& t, int i) { return t.glow[t.cars[i].kind]; }
int traffic_siren(const Traffic& t, int i) { const Car& c = t.cars[i]; return c.on && c.beacon ? (c.kind == V_FIRE ? 2 : 1) : 0; }
const Mesh* traffic_beacon(const Traffic& t, int i, double clock) {
    const Car& c = t.cars[i];
    if (!c.beacon) return nullptr;
    double ph = clock * 1.6 + c.u * 7; ph -= m_floor(ph);
    return ph < 0.5 ? &t.beacon[c.kind] : nullptr;
}
V3 traffic_beacon_at(const Traffic& t, int i) { return t.cars[i].kind == V_FIRE ? BEACON_AT_FIRE : BEACON_AT_POLICE; }
bool traffic_active(const Traffic& t, int i) { return t.cars[i].on; }

Traffic* traffic_create(const World& w) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    Traffic* t = (Traffic*)el_alloc(sizeof(Traffic));
    memset((void*)t, 0, sizeof(Traffic));
    t->sc = &sc;
    t->npaths = sc.npaths;
    t->paths = (TPath*)el_alloc(sizeof(TPath) * (usize)(sc.npaths + 1));
    int total = 0;
    for (int i = 0; i < sc.npaths; i++) total += sc.paths[i].n;
    t->cum = (float*)el_alloc(sizeof(float) * (usize)(total + 1)); t->h = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    t->s = (float*)el_alloc(sizeof(float) * (usize)(total + 1)); t->bend = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    float* lat = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    for (int i = 0; i < sc.npaths; i++)
        for (int k = 0; k < sc.paths[i].n; k++) {
            const float* q = sc.ppts + (sc.paths[i].first + k) * 3; double s_, lat_;
            route_locate(rd, q[0], q[1], s_, lat_); t->s[sc.paths[i].first + k] = (float)s_; lat[sc.paths[i].first + k] = (float)lat_;
        }
    int want = 0, ci = 0;
    for (int i = 0; i < sc.npaths; i++) {
        TPath& p = t->paths[i];
        p.first = sc.paths[i].first; p.n = sc.paths[i].n; p.ncross = 0; p.nrail = 0;
        p.kind = sc.paths[i].kind; p.density = sc.paths[i].density;
        const float* q = sc.ppts + p.first * 3;
        double len = 0; p.s0 = 1e30; p.s1 = -1e30;
        for (int k = 0; k < p.n; k++) {
            if (k) len += m_sqrt((q[k * 3] - q[k * 3 - 3]) * (q[k * 3] - q[k * 3 - 3]) + (q[k * 3 + 1] - q[k * 3 - 2]) * (q[k * 3 + 1] - q[k * 3 - 2]));
            t->cum[p.first + k] = (float)len;
            t->h[p.first + k] = (float)world_road_ground(w, q[k * 3], q[k * 3 + 1]);
            p.s0 = m_min(p.s0, (double)t->s[p.first + k]); p.s1 = m_max(p.s1, (double)t->s[p.first + k]);
        }
        p.livery = (unsigned char)bus_livery_of(rd, q[(p.n / 2) * 3 + 1]);
        p.len = len;
        // (0.2.18) Bends: a vehicle slows for a sharp one (it took a street corner at full speed). From the turn at each point
        // and the pieces either side, the radius; the speed that gives 2 m/s2 sideways, no less than 3.5 m/s.
        int onStreet = 0;
        for (int k = 0; k < p.n; k++) {
            t->bend[p.first + k] = 99;
            if ((t->s[p.first + k] > ROUTE_STREET0 - 30 || world_track_paved(t->s[p.first + k])) && m_abs(lat[p.first + k] + TRACK_SPACING / 2) < 9) onStreet++;
            if (k == 0 || k + 1 >= p.n) continue;
            double ax = q[k * 3] - q[k * 3 - 3], az = q[k * 3 + 1] - q[k * 3 - 2], bx = q[k * 3 + 3] - q[k * 3], bz = q[k * 3 + 4] - q[k * 3 + 1];
            double la = m_sqrt(ax * ax + az * az), lb = m_sqrt(bx * bx + bz * bz);
            if (la < 0.5 || lb < 0.5) continue;
            double cs = m_clamp((ax * bx + az * bz) / (la * lb), -1, 1), turn = m_sqrt(m_max(0.0, 2 - 2 * cs));      // (the chord between the two unit ways: the angle, closely)
            if (turn < 0.12) continue;
            double radius = (la + lb) / 2 / turn;
            t->bend[p.first + k] = (float)m_clamp(m_sqrt(2.0 * radius), 3.5, 99.0);
        }
        p.street = onStreet >= 10;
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
        for (int c = 0; c < sc.ncross && p.ncross < 6; c++) {
            V3 cp = route_frame(rd, sc.cross[c].s).p;
            // (measured to the street's line, not to its mapped points: a street whose points lie 30 m apart crossed with
            // none of them within reach, knew nothing of the gates, and its cars drove through them)
            double best = 1e30, bd = 0;
            for (int k = 0; k + 1 < p.n; k++) {
                double ax = q[k * 3], az = q[k * 3 + 1], dx = q[k * 3 + 3] - ax, dz = q[k * 3 + 4] - az, l2 = dx * dx + dz * dz;
                double u = l2 > 1e-9 ? m_clamp(((cp.x - ax) * dx + (cp.z - az) * dz) / l2, 0.0, 1.0) : 0;
                double ex = ax + dx * u - cp.x, ez = az + dz * u - cp.z, d = ex * ex + ez * ez;
                if (d < best) { best = d; bd = t->cum[p.first + k] + (t->cum[p.first + k + 1] - t->cum[p.first + k]) * u; }
            }
            if (best < 12 * 12) {
                // Where the two gate arms stand along this street, measured as the signals are placed (signal_place): one each
                // side of the tracks, each across the lane that comes to it. On a street that crosses at a slant, or where the
                // arms are set back to clear more tracks, that is well out from the middle of the crossing.
                p.gate[p.ncross][0] = p.gate[p.ncross][1] = 11;
                for (int k2 = 0; k2 < 2; k2++) {
                    double len; Placement sp = signal_place(rd, sc.cross[c], k2, len);
                    V3 mid = sp.o + sp.x * (len * 0.5);
                    double gb = 1e30, gd = 0;
                    for (int k = 0; k + 1 < p.n; k++) {
                        double ax = q[k * 3], az = q[k * 3 + 1], dx = q[k * 3 + 3] - ax, dz = q[k * 3 + 4] - az, l2 = dx * dx + dz * dz;
                        double u = l2 > 1e-9 ? m_clamp(((mid.x - ax) * dx + (mid.z - az) * dz) / l2, 0.0, 1.0) : 0;
                        double ex = ax + dx * u - mid.x, ez = az + dz * u - mid.z, d = ex * ex + ez * ez;
                        if (d < gb) { gb = d; gd = t->cum[p.first + k] + (t->cum[p.first + k + 1] - t->cum[p.first + k]) * u; }
                    }
                    if (gb > 15 * 15) continue;
                    if (gd < bd) p.gate[p.ncross][0] = (float)m_clamp(bd - gd, 3.0, 45.0); else p.gate[p.ncross][1] = (float)m_clamp(gd - bd, 3.0, 45.0);
                }
                p.crossD[p.ncross] = bd; p.crossI[p.ncross++] = c;
            }
        }
        // Where else the street crosses our tracks at their level (no gates: a city street across
        // the line, a crossing in Milwaukee): cars wait there while a train is near.
        for (int k = 1; k < p.n && p.nrail < 4; k++) {
            int a = p.first + k - 1, b = p.first + k;
            double sm = (t->s[a] + t->s[b]) * 0.5, mid = (route_left(rd, sm)) * 0.5;
            if ((lat[a] - mid) * (lat[b] - mid) > 0 || m_abs(t->s[a] - t->s[b]) > 40) continue;
            // a street that runs along the track (Milwaukee: the track lies in it) and whose mapped line
            // wanders across the middle of the tracks does not cross them: nobody waits there
            if (m_abs(t->s[a] - t->s[b]) > 0.6 * (t->cum[b] - t->cum[a])) continue;
            double rail = route_frame(rd, sm).p.y;
            if (m_abs((t->h[a] + t->h[b]) * 0.5 - rail) > 1.5) continue;              // over or under it on a bridge
            bool gated = false;
            for (int c = 0; c < p.ncross; c++) if (m_abs(p.crossD[c] - t->cum[a]) < 30) gated = true;
            if (gated) continue;
            p.railD[p.nrail] = t->cum[a]; p.railS[p.nrail++] = sm;
        }
        // its controls
        p.ctl0 = ci; p.nctl = 0;
        while (ci < sc.ntctls && sc.tctls[ci].path < i) ci++;
        p.ctl0 = ci;
        while (ci < sc.ntctls && sc.tctls[ci].path == i) { ci++; p.nctl++; }
        double spacing = p.kind <= 0 ? 45 : p.kind == 1 ? 65 : p.kind == 2 ? 100 : 150;
        want += 2 * ((int)(len / spacing) + 1);
    }
    t->cars = (Car*)el_alloc(sizeof(Car) * (usize)(want + 1));
    for (int i = 0; i < sc.npaths; i++) {
        TPath& p = t->paths[i];
        double spacing = p.kind <= 0 ? 45 : p.kind == 1 ? 65 : p.kind == 2 ? 100 : 150;
        for (int dir = -1; dir <= 1; dir += 2) {
            int n = (int)(p.len / spacing) + 1, side = dir > 0;
            p.car0[side] = t->ncars; p.ncar[side] = n;
            for (int k = 0; k < n; k++) {
                Car& c = t->cars[t->ncars];
                memset((void*)&c, 0, sizeof(Car));
                c.path = i; c.dir = dir; c.u = (float)hash2(i * 13 + k, dir + 41);
                c.kind = vehicle_kind(p, hash2(i * 7 + k, dir + 5), hash2(i * 3 + k, dir + 9));
                c.beacon = (c.kind == V_FIRE) || (c.kind == V_POLICE && hash2(i, k * 5 + dir) < (p.density > 90 ? 0.35 : 0.17));      // most police cars about their rounds (out of town, half as many on a call as in it); a fire engine is answering a call
                c.d = p.len * (k + 0.5 * hash2(i + 100, k * 3 + dir)) / n;
                if (dir < 0) c.d = p.len - c.d;                                                           // in order along their way
                double v = c.kind == V_SEMI || c.kind == V_DUMP || c.kind == V_BUS ? 9.0 : 11.0;
                if (p.kind >= 3) v *= 0.75;
                c.vmax = v + 3 * hash2(i + 300, k + dir * 17); c.v = c.vmax; c.held = -1; c.shove = false;
                t->ncars++;
            }
        }
    }
    t->order = (int*)el_alloc(sizeof(int) * (usize)(t->ncars + 1));
    for (int i = 0; i < t->ncars; i++) t->order[i] = i;
    for (int k = 0; k < V_KINDS; k++) { t->mesh[k] = vehicle_mesh(k); t->glow[k] = vehicle_glow(k); t->beacon[k] = k == V_POLICE || k == V_FIRE ? beacon_glow() : Mesh{}; }
    for (int l = 0; l < BL_N; l++) t->bus[l] = bus_mesh(l);
    t->lastClock = -1;
    return t;
}
// set which slots carry a vehicle at this hour: all at once (a new run), or a car leaving at the
// end of its street and coming back on (as time goes by)
static bool wanted(const Traffic& t, const Car& c, double dem) {
    double w = dem * share(t.paths[c.path]);
    if (c.kind == V_BUS) w = share(t.paths[c.path]) * (0.45 + 0.55 * dem);      // buses run to their schedules: thinner in the evening and at night, but there
    if (c.kind == V_FIRE) w *= 0.6;
    return c.u < w;
}
void traffic_reset(Traffic& t, double clock, int weekday) {
    t.weekday = weekday; t.lastClock = clock;
    double dem = demand(clock, weekday);
    for (int i = 0; i < t.ncars; i++) { Car& c = t.cars[i]; c.on = wanted(t, c, dem); c.v = c.vmax; c.held = -1; c.wait = 0; c.shove = false; }
}

bool TRAFFIC_OLD_STOP = false;      // for the tools: the stopping place as it was before 0.2.22 (13 m from the crossing's middle)
void traffic_step(Traffic& t, const Crossing* cr, const double* spans, int nspans, double clock, double trainS, double dt) {
    if (t.lastClock < 0) traffic_reset(t, clock, t.weekday);
    t.lastClock = clock;
    const SceneData& sc = *t.sc;
    double dem = demand(clock, t.weekday);
    for (int pi = 0; pi < t.npaths; pi++) {
        const TPath& p = t.paths[pi];
        bool near = p.s1 > trainS - 4500 && p.s0 < trainS + 6000;
        for (int side = 0; side < 2; side++) {
            int* o = t.order + p.car0[side]; int n = p.ncar[side];
            if (!near) { for (int m = 0; m < n; m++) { Car& c = t.cars[o[m]]; c.on = wanted(t, c, dem); } continue; }      // out of sight: as the hour has it
            // keep them in order along their way (no one overtakes, so this is nearly sorted already),
            // and note for each the vehicle in front of it
            for (int a = 1; a < n; a++) {
                int x = o[a]; double kx = t.cars[x].d * t.cars[x].dir; int b = a - 1;
                while (b >= 0 && t.cars[o[b]].d * t.cars[o[b]].dir > kx) { o[b + 1] = o[b]; b--; }
                o[b + 1] = x;
            }
            int lead = -1;
            for (int m = n - 1; m >= 0; m--) {
                int i = o[m];
                Car& c = t.cars[i];
                int front = lead;
                if (c.on) lead = i;
                if (!c.on) {                                                                // an empty slot: rides along unseen
                    c.d += c.dir * c.vmax * dt;
                    if (c.d > p.len || c.d < 0) { c.d = c.d > p.len ? c.d - p.len : c.d + p.len; c.on = wanted(t, c, dem); c.held = -1; }
                    continue;
                }
                double limit = c.vmax, half = V_HALF[c.kind], rails = 1e9;      // rails: what a crossing's gates or a train on it allow, which nothing overrides
                {   // a bend within 45 m: down to its speed by the time it is reached
                    int lo = 0, hi = p.n - 1;
                    while (hi - lo > 1) { int mid = (lo + hi) / 2; if (t.cum[p.first + mid] <= c.d) lo = mid; else hi = mid; }
                    for (int k = c.dir > 0 ? hi : lo, nb = 0; k >= 0 && k < p.n && nb < 10; k += c.dir, nb++) {
                        double ahead = (t.cum[p.first + k] - c.d) * c.dir;
                        if (ahead > 45) break;
                        double vb = t.bend[p.first + k];
                        if (vb < 90) limit = m_min(limit, m_sqrt(vb * vb + 2 * 1.8 * m_max(ahead, 0.0)));
                    }
                }
                bool hard = false, urgent = c.beacon;
                // Nobody stops on the tracks. A driver does not start across a crossing unless there is room
                // to stand clear beyond it: a stop line just past the tracks, or the back of a queue, that
                // would leave the vehicle standing on the crossing is taken as a line before the crossing
                // instead. (Vehicles used to pull up on the tracks behind a stop sign or the car in front, and
                // sit there.) Once committed (within stopping distance of the tracks) it keeps going.
                // (0.2.22: "on the crossing" is between its two gates, wherever they stand, and at least the 8 m each way from
                // its middle that it was for every crossing: at a slanting one the arms are further out than that)
                double zc[10], zin[10], zout[10], gin[10]; int nz = 0;
                const int di = c.dir > 0 ? 0 : 1;
                for (int k = 0; k < p.ncross; k++) { zc[nz] = (p.crossD[k] - c.d) * c.dir; gin[nz] = p.gate[k][di]; zin[nz] = m_max(8.0, p.gate[k][di] + 0.5); zout[nz++] = m_max(8.0, p.gate[k][1 - di] + 0.5); }
                for (int k = 0; k < p.nrail; k++) { zc[nz] = (p.railD[k] - c.d) * c.dir; gin[nz] = 8; zin[nz] = 8; zout[nz++] = 8; }
                auto clearOf = [&](double fs) {                      // fs: how far it may go before it must stand; less, if it would stand on a crossing there
                    for (int z = 0; z < nz; z++) if (zc[z] > zin[z] + 1 + half && fs + half > zc[z] - zin[z] && fs - half < zc[z] + zout[z]) fs = m_min(fs, zc[z] - zin[z] - 1 - half);
                    return fs;
                };
                // And a vehicle that is on the tracks all the same gets off them, whatever the signal, sign or
                // queue ahead says: there is no signal not to clear a crossing. It keeps moving, closes right up
                // to the vehicle in front, and that one is made to move on too (`shove`, taken up on its next step).
                bool onTracks = false;
                for (int z = 0; z < nz; z++) if (zc[z] < m_min(zin[z] - 1.5, gin[z] - 0.5) + half && zc[z] > -(zout[z] - 1.5 + half)) onTracks = true;
                const bool clearing = onTracks || c.shove; c.shove = false;
                for (int k = 0; k < p.ncross; k++) {                 // a working crossing ahead
                    const Crossing& x = cr[p.crossI[k]];
                    if (!x.active && x.gate < 0.05) continue;
                    double toTrack = (p.crossD[k] - c.d) * c.dir;    // to the middle of the crossing
                    // (0.2.22: it is the gate arm that stops a vehicle: it draws up with its front a metre and a half short of
                    // the arm across its lane, wherever that stands. It had stopped 13 m from the crossing's middle at every
                    // crossing, well short of most arms; and at a slanting crossing, where the arms stand further out than
                    // that, drove through the arm and stood beyond it.)
                    const double arm = p.gate[k][di];
                    if (TRAFFIC_OLD_STOP ? toTrack < 7 : toTrack - half < arm - 0.5) continue;        // its front past the arm already: on the tracks, or past them: clear off
                    double dist = TRAFFIC_OLD_STOP ? toTrack - 13 - half : toTrack - arm - 1.5 - half;        // to where it stands
                    double v = m_sqrt(2 * 2.4 * m_max(dist, 0));
                    if (c.v <= v + 1.5) { limit = m_min(limit, v); rails = m_min(rails, v); }     // stop at the line if we still can
                    else if (x.gate > 0.15) hard = true;             // too late for the line, but the gate is coming down: stop short of it anyway
                }
                for (int k = 0; k < p.nrail; k++) {                  // a train near an ungated crossing of our tracks
                    double toTrack = (p.railD[k] - c.d) * c.dir;
                    if (toTrack < 6 || toTrack > 120) continue;
                    bool train = false;
                    for (int j = 0; j < nspans; j++) if (p.railS[k] > spans[j * 2] && p.railS[k] < spans[j * 2 + 1]) train = true;
                    if (train) { double v = m_sqrt(2 * 2.6 * m_max(toTrack - 9 - half, 0)); limit = m_min(limit, v); rails = m_min(rails, v); }
                }
                for (int k = 0; k < p.nctl; k++) {                   // the next signal or stop sign
                    const SceneTCtl& tc = sc.tctls[p.ctl0 + k];
                    double ahead = (tc.d - c.d) * c.dir;
                    if (ahead < 0) { if (c.held == p.ctl0 + k) c.held = -1; continue; }
                    if (ahead > 90) continue;
                    const SceneJunction& J = sc.junctions[tc.junction];
                    double line = ahead - (tc.axis ? J.aw : J.bw) - 3.0 - half;   // to the stop line, before the cross street
                    if (line < -2) continue;                          // already in the junction: carry on through
                    line = clearOf(line);                             // (a stop line that would stand it on a crossing: wait before the crossing)
                    if (urgent) { limit = m_min(limit, 7.0); break; }
                    if (tc.kind == 1) {                               // stop sign: stop, wait a moment, go
                        if (c.held == p.ctl0 + k) break;
                        limit = m_min(limit, m_sqrt(2 * 2.6 * m_max(line, 0)));
                        if (line < 1.5 && c.v < 0.3) { c.wait += dt; if (c.wait > 1.2 + c.u) { c.held = p.ctl0 + k; c.wait = 0; } }
                    } else {                                          // signal
                        int st = traffic_signal(tc.junction, tc.axis, clock);
                        bool canStop = c.v * c.v / (2 * 3.0) < line;
                        if (st == 2 || (st == 1 && canStop)) limit = m_min(limit, m_sqrt(2 * 2.6 * m_max(line, 0)));
                    }
                    break;
                }
                // (Clearing one crossing never means entering another against its gates or under a train: a vehicle
                // standing at the gates of ours with a second track just behind it counted as on the tracks, and went
                // through; and one shoved on from behind went through with it. From 0.1.87 to 0.1.99.)
                if (clearing) limit = m_min(m_max(limit, m_min(c.vmax, 4.5)), rails);
                if (hard) limit = m_max(c.v - 7.0 * dt, 0);
                if (front >= 0) {                                    // the vehicle in front
                    Car& f = t.cars[front];
                    double gap = (f.d - c.d) * c.dir - V_HALF[f.kind] - half;
                    if (clearing) { if (gap < 70) limit = m_min(limit, m_sqrt(2 * 2.4 * m_max(gap - 0.8, 0))); if (gap < 8 && f.dir == c.dir) f.shove = true; }
                    else if (gap < 70) limit = m_min(limit, m_sqrt(2 * 2.4 * m_max(clearOf(gap - 3.5), 0)));      // behind it, but not on a crossing
                }
                c.v = c.v > limit ? m_max(limit, c.v - 6.0 * dt) : m_min(c.v + 1.3 * dt, limit);
                c.d += c.dir * c.v * dt;
                if (c.d > p.len || c.d < 0) {                        // off the end of its street: round again, if the hour still wants it
                    c.d = c.d > p.len ? c.d - p.len : c.d + p.len; c.held = -1;
                    c.on = wanted(t, c, dem);
                }
            }
        }
    }
}

int traffic_count(const Traffic& t) { return t.ncars; }
// For the tools. out: 0 its street, 1 how far along it, 2 its way, 3 the street's length, 4 whether the street lies in a
// track street, 5 the stop sign or signal it is held at (-1), 6 how far to its next signal or sign (-1: none), 7 that
// one's kind (1 sign, 2 signal), 8 its junction, 9 the signal's state (0 green, 1 amber, 2 red), 10 to the vehicle in
// front (bumper to bumper; 1e9: none), 11 that vehicle, 12 to the next crossing of our tracks ahead (1e9: none),
// 13 the street's class, 14 the gated crossing ahead or under it (-1), 15 how far before that one's middle its gate arm stands,
// 16 how far to that crossing's middle, 17 half the vehicle's length
void traffic_car_state(const Traffic& t, int i, double clock, double* out) {
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path]; const SceneData& sc = *t.sc;
    out[0] = c.path; out[1] = c.d; out[2] = c.dir; out[3] = p.len; out[4] = p.street; out[5] = c.held; out[6] = -1; out[7] = 0; out[8] = -1; out[9] = -1; out[10] = 1e9; out[11] = -1; out[12] = 1e9; out[13] = p.kind; out[14] = -1; out[15] = 0; out[16] = 1e9; out[17] = V_HALF[c.kind];
    for (int k = 0; k < p.nctl; k++) {
        const SceneTCtl& tc = sc.tctls[p.ctl0 + k]; double ahead = (tc.d - c.d) * c.dir;
        if (ahead < 0) continue;
        if (out[6] >= 0 && ahead > out[6]) continue;
        out[6] = ahead; out[7] = tc.kind; out[8] = tc.junction; out[9] = tc.kind == 2 ? traffic_signal(tc.junction, tc.axis, clock) : -1;
    }
    for (int side = 0; side < 2; side++) for (int m = 0; m < p.ncar[side]; m++) {
        int j = t.order[p.car0[side] + m]; const Car& f = t.cars[j];
        if (j == i || !f.on || f.dir != c.dir) continue;
        double gap = (f.d - c.d) * c.dir; if (gap <= 0) continue;
        gap -= V_HALF[f.kind] + V_HALF[c.kind]; if (gap < out[10]) { out[10] = gap; out[11] = j; }
    }
    for (int k = 0; k < p.ncross; k++) { double a = (p.crossD[k] - c.d) * c.dir; if (a > -8 && a < out[12]) out[12] = a;
        if (a > -p.gate[k][c.dir > 0 ? 1 : 0] && a < out[16]) { out[16] = a; out[14] = p.crossI[k]; out[15] = p.gate[k][c.dir > 0 ? 0 : 1]; } }
    for (int k = 0; k < p.nrail; k++) { double a = (p.railD[k] - c.d) * c.dir; if (a > -8 && a < out[12]) out[12] = a; }
}
double traffic_car_speed(const Traffic& t, int i) { return t.cars[i].v; }
const Mesh& traffic_mesh(const Traffic& t, int i) {
    const Car& c = t.cars[i];
    if (c.kind != V_BUS) return t.mesh[c.kind];
    int l = t.paths[c.path].livery;
    if (l == BL_CTA && hash2(i, 1950) < 0.3) l = BL_CSL;                            // ASSUMED: three in ten of Chicago's buses still in the Surface Lines' red
    return t.bus[l];
}
bool traffic_is_bus(const Traffic& t, int i) { return t.cars[i].kind == V_BUS; }
// where car i is: its position on the road, and the way it faces
double traffic_car_s(const Traffic& t, int i) {
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path];
    int lo = 0, hi = p.n - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= c.d) lo = m; else hi = m; }
    return t.s[p.first + lo];
}
// the slope of the street under a vehicle, the way it is going (rise over run): it is drawn tilted to it
double traffic_car_slope(const Traffic& t, int i) {
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path];
    int lo = 0, hi = p.n - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= c.d) lo = m; else hi = m; }
    double seg = t.cum[p.first + hi] - t.cum[p.first + lo];
    return seg > 1e-6 ? m_clamp((t.h[p.first + hi] - t.h[p.first + lo]) / seg * c.dir, -0.16, 0.16) : 0;
}
// a place on a street: d along it, and the way a vehicle going `dir` along it faces there
static V3 path_point(const Traffic& t, const SceneData& sc, const TPath& p, double d, int dir, V3& fwd) {
    d = m_clamp(d, 0.0, p.len);
    int lo = 0, hi = p.n - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= d) lo = m; else hi = m; }
    const float* q = sc.ppts + (p.first + lo) * 3;
    double seg = t.cum[p.first + hi] - t.cum[p.first + lo], u = seg > 1e-6 ? (d - t.cum[p.first + lo]) / seg : 0;
    fwd = normalize(V3{(q[3] - q[0]) * dir, 0, (q[4] - q[1]) * dir});
    // (0.2.18) Round a bend the heading turns as the vehicle goes along each piece, from that piece's own way to the next
    // one's (or the last one's, going the other way): it had turned at a jump at every point of its street, and in
    // Milwaukee, where its lane depends on its heading, jumped sideways with it.
    if (dir > 0 ? hi + 1 < p.n : lo > 0) {
        V3 nx = dir > 0 ? V3{(double)q[6] - q[3], 0, (double)q[7] - q[4]} : V3{(double)q[-3] - q[0], 0, (double)q[-2] - q[1]};
        if (dot(nx, nx) > 1e-6) { nx = normalize(nx); if (dot(nx, fwd) > 0.3) fwd = normalize(fwd + (nx - fwd) * (dir > 0 ? u : 1 - u)); }
    }
    return V3{q[0] + (q[3] - q[0]) * u, t.h[p.first + lo] + (t.h[p.first + hi] - t.h[p.first + lo]) * u + 0.15, q[1] + (q[4] - q[1]) * u};
}
V3 traffic_car(const Traffic& t, const SceneData& sc, int i, V3& fwd) {
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path];
    V3 pos = path_point(t, sc, p, c.d, c.dir, fwd), right = cross(fwd, V3{0, 1, 0});
    const double keep = c.kind == V_BUS || c.kind == V_SEMI ? 2.0 : 1.7, hw = c.kind == V_BUS || c.kind == V_SEMI ? 1.25 : 0.95;
    V3 own = pos + right * keep;                                                   // keep to the right
    if (!p.street) return own;
    // Milwaukee, where the track lies in the street: the street's own lanes, beside the tracks
    V3 q2 = pos; double wgt = 1;
    if (world_street_lane(line_route(), q2, fwd, hw, &wgt)) return own + (q2 - own) * wgt;      // (eased into its lane as it turns into the street)
    if (world_street_on(line_route(), pos.x, pos.z)) return own;         // on it, but crossing it or still turning: its heading eases it in, above
    // Within 60 m of where that street begins or ends straight ahead of it or behind: eased across between its place on
    // an ordinary street and its lane (it jumped there, by as much as the width of both tracks).
    for (int sg = -1; sg <= 1; sg += 2) {
        const double L = 60; V3 f2, P2 = path_point(t, sc, p, c.d + c.dir * sg * L, c.dir, f2), qa = P2; double w2 = 0;
        if (!world_street_lane(line_route(), qa, f2, hw, &w2) || w2 < 0.6) continue;
        double lo = 0, hi = L;
        for (int it = 0; it < 6; it++) {
            double m = (lo + hi) / 2; V3 fm, qm = path_point(t, sc, p, c.d + c.dir * sg * m, c.dir, fm); double wm = 0;
            (void)wm; if (world_street_on(line_route(), qm.x, qm.z)) hi = m; else lo = m;
        }
        V3 fe, Pe = path_point(t, sc, p, c.d + c.dir * sg * hi, c.dir, fe), qe = Pe; double we = 0;
        if (!world_street_lane(line_route(), qe, fe, hw, &we) || dot(fe, fwd) < 0.9) continue;
        double offE = dot(qe - Pe, cross(fe, V3{0, 1, 0})), k = 1 - hi / L;
        k = k * k * (3 - 2 * k);
        return pos + right * (keep + (offE - keep) * k);
    }
    return own;
}
