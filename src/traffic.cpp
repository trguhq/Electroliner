// Street traffic: cars run both ways along the through streets, keep their
// distance, and stop for a grade crossing whose protection is working.
#include "sim.h"
#include "line.h"
#include "freight_move.h"
#include "cnw.h"

// Vehicles: six colours of sedan, then a pickup, a tractor and semi-trailer, a dump truck, a
// city bus, a police car and a fire engine. Half-lengths for spacing and for the lamps.
enum { V_PICKUP = 6, V_SEMI, V_DUMP, V_BUS, V_POLICE, V_FIRE, V_KINDS };
static const double V_HALF[V_KINDS] = {2.42, 2.42, 2.42, 2.42, 2.42, 2.42, 2.65, 7.4, 3.5, 5.4, 2.42, 4.3};
static const double V_LAMP_Y[V_KINDS] = {0.70, 0.70, 0.70, 0.70, 0.70, 0.70, 0.80, 1.00, 0.96, 0.95, 0.70, 1.00};      // where the models below have their headlamps: how high,
static const double V_LAMP_X[V_KINDS] = {0.66, 0.66, 0.66, 0.66, 0.66, 0.66, 0.70, 0.875, 0.84, 0.60, 0.66, 0.875};    // and how far each side of the middle
// A tractor and semi-trailer bends at its coupling (after 0.2.64; it was one rigid mesh, and swung round a corner like a
// plank). The trailer is a mesh of its own about its kingpin, which stands on the tractor's coupling plate over its rear
// axle, SEMI_PIN ahead of the vehicle's middle; its axles (the middle of the two) are SEMI_L behind the kingpin. Where
// the trailer points is worked out as it is drawn (traffic_trailer, at the end).
static const double SEMI_PIN = 2.60, SEMI_L = 8.55;
static const double SEMI_COS_MAX = 0.2588, SEMI_SIN_MAX = 0.9659;      // the most it bends: 75 degrees
bool TRAFFIC_RIGID = false;         // for the tools: the trailer drawn straight behind its tractor, as it was up to 0.2.64
struct TPath {
    int first, n; double len; int kind, density;
    int ncross; double crossD[6]; int crossI[6];                  // gated crossings of our line
    float gate[6][2];                                             // how far before the crossing's middle the gate arm stands across this street, for a vehicle going up it (0) and down it (1)
    int nrail; double railD[4], railS[4];                         // other places it crosses our tracks at grade
    // (after 0.2.82) where it crosses a yard track that a freight's move takes (src/freight_move.h), off the main line: how
    // far along the street, the leg and how far along that, how much of the street is the crossing either way, and whether
    // it is the first entry for that place (one track is on several legs: each has its entry)
    // (not yet published) ... and a track of the Chicago & North Western's that its freights run on (src/cnw.h): course c as the leg CNW_LEG0 + c
    int nmove; double moveD[12]; float moveArc[12], moveZ[12]; signed char moveLeg[12]; bool moveFirst[12];
    float railZ[4];                                               // how far along the street, either way from that place, a vehicle standing is on the crossing: 8 m where the street crosses square (clear of the track street's kerbs), more on the slant
    float railOff[4], railCos[4];                                 // (for the tools) how far along the street the mapped point before that place lies from it; how nearly the street runs along the line there (1: along it)
    int ctl0, nctl;                                               // its traffic signals and stop signs, in order along it
    int car0[2], ncar[2];                                         // its cars, each way
    double s0, s1;                                                // the stretch of our line it runs beside
    float x0, z0, x1, z1;                                         // the box it lies in
    bool street;                                                  // some of it lies along a street our track lies in (Milwaukee)
    unsigned char livery;                                         // its buses' paint: the company that ran the buses where it lies (0.2.37)
};
struct Car { int path, dir, kind; float u; bool on, beacon, shove; int held; double d, v, vmax, wait; };      // shove: the vehicle behind is on the tracks and must get off: move on
struct Traffic {
    int npaths; TPath* paths; float* cum; float* h; float* s;     // s: each point's distance along the line
    float* bend;                                                  // the speed each point of a street can be taken at (m/s; 99: no bend there)
    int ncars; Car* cars; int* order; Mesh mesh[V_KINDS], glow[V_KINDS], beacon[V_KINDS];      // order: each street's cars, each way, sorted along their way
    Mesh trailer, trailerGlow;                                    // a semi's trailer and its tail lamps' glow, about its kingpin (mesh[V_SEMI] and glow[V_SEMI]: the tractor alone)
    Mesh bus[6];                                                  // a bus in each company's paint (BL_ below)
    const SceneData* sc; double lastClock; int weekday;
    int nmv, mvLeg[24]; double mvA[24], mvB[24];                 // the trains on the yards' tracks, and the Chicago & North Western's on its own (traffic_moves)
};

static void box(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
    mb.quad(p[2], p[6], p[7], p[3], c); mb.quad(p[0], p[1], p[5], p[4], scale(c, 0.6));
    mb.quad(p[1], p[3], p[7], p[5], scale(c, 0.85)); mb.quad(p[0], p[4], p[6], p[2], scale(c, 0.85));
    mb.quad(p[4], p[5], p[7], p[6], scale(c, 0.75)); mb.quad(p[0], p[2], p[3], p[1], scale(c, 0.75));
}
// A wheel with its tyre: the outer face (xo: where it stands across the vehicle; sx: which side), the tread `width` wide
// running in under the body, and a hub cap; ten sides. (The inner face is never seen: left out. They were flat discs once.)
static void tyre_wheel(MeshBuilder& mb, double xo, double cz, double r, int sx, double width, Col hub) {
    const int S = 10; const Col tyre = rgb(0.07, 0.07, 0.07), tread = rgb(0.10, 0.10, 0.10);
    double xi = xo - sx * width;
    {
        V3 n = {(double)sx, 0, 0};
        u32 v = mb.vert(V3{xo, r, cz}, n, tyre);
        for (int k = 0; k <= S; k++) { double a = 2 * PI * (k + 0.5) / S; mb.vert(V3{xo, r + r * m_sin(a), cz + r * m_cos(a)}, n, tyre); }
        for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
    }
    const u32 t0 = (u32)mb.v.n;                                                 // the tread: round, its corners shared
    for (int k = 0; k <= S; k++) {
        double a = 2 * PI * (k + 0.5) / S; V3 n = {0, m_sin(a), m_cos(a)};
        mb.vert(V3{xo, r + r * m_sin(a), cz + r * m_cos(a)}, n, tread); mb.vert(V3{xi, r + r * m_sin(a), cz + r * m_cos(a)}, n, tread);
    }
    for (int k = 0; k < S; k++) { const u32 v = t0 + 2 * (u32)k; mb.tri(v, v + 2, v + 3); mb.tri(v, v + 3, v + 1); }
    double h = r * 0.48, x = xo + sx * 0.012; V3 n = {(double)sx, 0, 0};
    u32 v = mb.vert(V3{x, r, cz}, n, hub);
    for (int k = 0; k <= S; k++) { double a = 2 * PI * (k + 0.5) / S; mb.vert(V3{x, r + h * m_sin(a), cz + h * m_cos(a)}, n, scale(hub, 0.85)); }
    for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
}
// ---- Bodies of about 1946-50 in outline (after 0.2.63; they were boxes): each is lofted from sections across the vehicle,
// so that a bonnet stands narrower than the body, a roof is rounded, the back falls away and the mudguards stand out from
// the sides with the lamps in them. Forms are general to the years (the "fat-fendered" sedans, the pickups and the
// conventional trucks of 1946-50, the rounded transit bus), not any one maker's: ASSUMED. -z is forward. ----
static const Col V_GLASS = {26, 33, 38, 255}, V_CHROME = {191, 194, 199, 255}, V_DARK = {36, 36, 38, 255};
static void faceq(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {      // a quad whose lit side is toward `want`
    V3 n = cross(c - a, d - b);                                                     // (across its diagonals: good where one edge has closed to a point)
    if (dot(n, n) < 1e-12) return;
    if (dot(n, want) < 0) { V3 t = b; b = d; d = t; n = n * -1.0; }
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    if (length(cross(b - a, c - a)) > 1e-7) mb.tri(i, i + 1, i + 2);
    if (length(cross(c - a, d - a)) > 1e-7) mb.tri(i, i + 2, i + 3);
}
// A body lofted from sections across the vehicle. Each section is its z, then for each of L levels from the sill up a
// half-width and a height. band: a colour for each strip of the sides from the sill up (L - 1 of them), then one for the
// top. caps: 1 the front end closed, 2 the rear.
static V3 sec_at(const double* s, int L, int i, int l, double sx) { const double* q = s + i * (1 + 2 * L); return V3{sx * q[1 + 2 * l], q[2 + 2 * l], q[0]}; }
static void loft(MeshBuilder& mb, const double* s, int n, int L, const Col* band, int caps = 3) {
    for (int i = 0; i + 1 < n; i++) {
        for (int sx = -1; sx <= 1; sx += 2)
            for (int l = 0; l + 1 < L; l++) faceq(mb, sec_at(s, L, i, l, sx), sec_at(s, L, i + 1, l, sx), sec_at(s, L, i + 1, l + 1, sx), sec_at(s, L, i, l + 1, sx), band[l], V3{(double)sx, 0.35, 0});
        faceq(mb, sec_at(s, L, i, L - 1, -1), sec_at(s, L, i, L - 1, 1), sec_at(s, L, i + 1, L - 1, 1), sec_at(s, L, i + 1, L - 1, -1), band[L - 1], V3{0, 1, 0});
    }
    for (int e = 0; e < 2; e++) if (caps & (1 << e)) {
        const int i = e ? n - 1 : 0;
        for (int l = 0; l + 1 < L; l++) faceq(mb, sec_at(s, L, i, l, -1), sec_at(s, L, i, l, 1), sec_at(s, L, i, l + 1, 1), sec_at(s, L, i, l + 1, -1), scale(band[l], 0.93), V3{0, 0, e ? 1.0 : -1.0});
    }
}
static void mono(Col c, int L, Col* band) {                                         // a body in one colour: its sides a little darker than its top
    for (int l = 0; l < L; l++) band[l] = scale(c, l == L - 1 ? 1.0 : 0.86 + 0.10 * l / (L - 1));
}
static void placed(const double* s, int count, int stride, double z0, double k, double* out) {      // sections or a profile at k times the size, standing from z0
    for (int i = 0; i < count * stride; i++) out[i] = s[i] * k + (i % stride ? 0 : z0);
}
// A pane of glass (or a painted panel) standing just off a face: a, b along the face's foot, d, c along its head; the pane
// takes the face from u0 to u1 along it and from v0 to v1 up it.
static void pane(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, double u0, double u1, double v0, double v1, V3 want, Col g = V_GLASS) {
    V3 n = normalize(cross(c - a, d - b)); if (dot(n, want) < 0) n = n * -1.0;
    auto P = [&](double u, double v) { V3 lo = a + (b - a) * u, hi = d + (c - d) * u; return lo + (hi - lo) * v + n * 0.014; };
    faceq(mb, P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1), g, want);
}
// A mudguard standing out from a body's side, from xi out to xo: its crown's height at each z (p: z, y), down to `foot`;
// ch: how far its outer edge is rounded off.
static void mudguard(MeshBuilder& mb, int sx, double xi, double xo, const double* p, int n, double foot, double ch, Col c) {
    for (int i = 0; i + 1 < n; i++) {
        double z0 = p[i * 2], y0 = p[i * 2 + 1], z1 = p[i * 2 + 2], y1 = p[i * 2 + 3];
        faceq(mb, V3{sx * xo, foot, z0}, V3{sx * xo, foot, z1}, V3{sx * xo, y1 - ch, z1}, V3{sx * xo, y0 - ch, z0}, scale(c, 0.86), V3{(double)sx, 0, 0});
        faceq(mb, V3{sx * xo, y0 - ch, z0}, V3{sx * xo, y1 - ch, z1}, V3{sx * (xo - ch), y1, z1}, V3{sx * (xo - ch), y0, z0}, scale(c, 0.95), V3{(double)sx, 1, 0});
        faceq(mb, V3{sx * (xo - ch), y0, z0}, V3{sx * (xo - ch), y1, z1}, V3{sx * xi, y1, z1}, V3{sx * xi, y0, z0}, c, V3{0, 1, 0});
    }
    for (int e = 0; e < 2; e++) {
        double z = p[e ? n * 2 - 2 : 0], y = p[e ? n * 2 - 1 : 1];
        faceq(mb, V3{sx * xi, foot, z}, V3{sx * xo, foot, z}, V3{sx * xo, y - ch, z}, V3{sx * xi, y, z}, scale(c, 0.80), V3{0, 0, e ? 1.0 : -1.0});
    }
}
static void head_lamp(MeshBuilder& mb, double x, double y, double z, double r) {   // a lamp's face: lit after dark (alpha 0)
    faceq(mb, V3{x - r, y - r, z}, V3{x + r, y - r, z}, V3{x + r, y + r, z}, V3{x - r, y + r, z}, rgb(0.95, 0.93, 0.80, 0), V3{0, 0, -1});
}
static void bumper(MeshBuilder& mb, double w, double y0, double y1, double z, double way, Col c) {      // a bar across an end, its face at z (way: -1 at the front, 1 behind): the face, the top and the two ends, which are all that is seen of it
    const double zi = z - way * 0.07;
    faceq(mb, V3{-w, y0, z}, V3{w, y0, z}, V3{w, y1, z}, V3{-w, y1, z}, scale(c, 0.75), V3{0, 0, way});
    faceq(mb, V3{-w, y1, z}, V3{w, y1, z}, V3{w, y1, zi}, V3{-w, y1, zi}, c, V3{0, 1, 0});
    for (int sx = -1; sx <= 1; sx += 2) faceq(mb, V3{sx * w, y0, z}, V3{sx * w, y0, zi}, V3{sx * w, y1, zi}, V3{sx * w, y1, z}, scale(c, 0.85), V3{(double)sx, 0, 0});
}
static void tail_lamp(MeshBuilder& mb, double x, double y, double z, double r) {   // a red one behind, lit after dark
    faceq(mb, V3{x - r, y - r, z}, V3{x + r, y - r, z}, V3{x + r, y + r, z}, V3{x - r, y + r, z}, rgb(0.72, 0.06, 0.04, 0), V3{0, 0, 1});
}
// A sedan of the late 1940s: a tall bonnet narrowing to its nose between mudguards that carry the lamps in their blunt
// fronts, a grille across the foot of the nose, a rounded cabin with a windscreen in two panes, the back falling away to
// the bumper, the rear mudguards standing out.
static void car_shape(MeshBuilder& mb, Col c) {
    static const double B[][7] = {
        {-2.30, 0.46, 0.44, 0.36, 0.80, 0.24, 0.90},      // the nose, where the grille is
        {-2.05, 0.50, 0.36, 0.50, 0.90, 0.36, 1.03},
        {-1.30, 0.60, 0.34, 0.60, 0.97, 0.46, 1.10},
        {-0.72, 0.84, 0.32, 0.84, 1.00, 0.66, 1.12},      // the cowl: the foot of the windscreen
        {-0.28, 0.86, 0.32, 0.84, 1.00, 0.60, 1.56},      // the head of the windscreen
        { 0.32, 0.86, 0.32, 0.84, 1.00, 0.62, 1.63},
        { 0.95, 0.86, 0.32, 0.84, 1.00, 0.60, 1.55},
        { 1.55, 0.84, 0.34, 0.80, 0.98, 0.56, 1.12},      // the foot of the rear window
        { 2.10, 0.70, 0.38, 0.66, 0.86, 0.46, 0.94},
        { 2.34, 0.56, 0.42, 0.52, 0.70, 0.36, 0.78}};
    const int n = sizeof B / sizeof *B; const double* s = &B[0][0];
    Col band[3]; mono(c, 3, band);
    loft(mb, s, n, 3, band);
    auto T = [&](int i, double sx) { return sec_at(s, 3, i, 2, sx); };
    auto L = [&](int i, double sx) { return sec_at(s, 3, i, 1, sx); };
    pane(mb, T(3, -1), T(3, 0), T(4, 0), T(4, -1), 0.07, 0.95, 0.13, 0.87, V3{0, 0.5, -1}); pane(mb, T(3, 0), T(3, 1), T(4, 1), T(4, 0), 0.05, 0.93, 0.13, 0.87, V3{0, 0.5, -1});
    pane(mb, T(7, -1), T(7, 1), T(6, 1), T(6, -1), 0.24, 0.76, 0.22, 0.78, V3{0, 0.5, 1});
    pane(mb, sec_at(s, 3, 0, 0, -1), sec_at(s, 3, 0, 0, 1), L(0, 1), L(0, -1), 0.06, 0.94, 0.10, 0.90, V3{0, 0, -1}, V_CHROME);      // the grille
    for (int sx = -1; sx <= 1; sx += 2) {
        pane(mb, L(4, sx), L(5, sx), T(5, sx), T(4, sx), 0.08, 0.92, 0.14, 0.86, V3{(double)sx, 0.3, 0}); pane(mb, L(5, sx), L(6, sx), T(6, sx), T(5, sx), 0.08, 0.92, 0.14, 0.86, V3{(double)sx, 0.3, 0});
        static const double F[] = {-2.33, 0.87, -1.45, 0.93, -0.85, 0.80, -0.40, 0.62}, R[] = {0.72, 0.62, 1.10, 0.86, 1.90, 0.84, 2.34, 0.72};
        mudguard(mb, sx, 0.46, 0.93, F, 4, 0.30, 0.10, c); mudguard(mb, sx, 0.50, 0.94, R, 4, 0.30, 0.07, c);
        for (int sz = -1; sz <= 1; sz += 2) tyre_wheel(mb, sx * 0.95, sz * 1.45, 0.36, sx, 0.19, V_CHROME);
        head_lamp(mb, sx * 0.66, 0.70, -2.336, 0.085);
        tail_lamp(mb, sx * 0.76, 0.56, 2.346, 0.05);
    }
    bumper(mb, 0.92, 0.38, 0.50, -2.42, -1, V_CHROME); bumper(mb, 0.92, 0.38, 0.50, 2.42, 1, V_CHROME);
}
// The same sedan in outline only: a standing car away from the track or far ahead, where the render quality has it so
// (quality.h, carNear). Its body from six sections, as wide at the nose and the tail as the mudguards make the other; the
// windscreen, the rear window and a window each side; and a dark skirt from the sills to the ground, where the wheels and
// the shadow under the car are. 72 triangles (the other has about 390).
static void car_shape_plain(MeshBuilder& mb, Col c) {
    static const double B[][7] = {
        {-2.33, 0.86, 0.40, 0.86, 0.78, 0.40, 0.92},
        {-0.72, 0.90, 0.32, 0.90, 0.98, 0.66, 1.12},
        {-0.28, 0.90, 0.32, 0.88, 1.00, 0.60, 1.56},
        { 0.95, 0.90, 0.32, 0.88, 1.00, 0.60, 1.55},
        { 1.55, 0.90, 0.34, 0.88, 0.98, 0.56, 1.12},
        { 2.36, 0.84, 0.42, 0.80, 0.72, 0.40, 0.80}};
    const int n = sizeof B / sizeof *B; const double* s = &B[0][0];
    Col band[3]; mono(c, 3, band);
    loft(mb, s, n, 3, band);
    auto T = [&](int i, double sx) { return sec_at(s, 3, i, 2, sx); };
    auto L = [&](int i, double sx) { return sec_at(s, 3, i, 1, sx); };
    pane(mb, T(1, -1), T(1, 1), T(2, 1), T(2, -1), 0.06, 0.94, 0.13, 0.87, V3{0, 0.5, -1});
    pane(mb, T(4, -1), T(4, 1), T(3, 1), T(3, -1), 0.24, 0.76, 0.22, 0.78, V3{0, 0.5, 1});
    for (int sx = -1; sx <= 1; sx += 2) {
        pane(mb, L(2, sx), L(3, sx), T(3, sx), T(2, sx), 0.06, 0.94, 0.14, 0.86, V3{(double)sx, 0.3, 0});
        faceq(mb, V3{sx * 0.84, 0.02, -2.20}, V3{sx * 0.84, 0.02, 2.24}, V3{sx * 0.84, 0.42, 2.24}, V3{sx * 0.84, 0.42, -2.20}, V_DARK, V3{(double)sx, 0, 0});
    }
    for (int e = -1; e <= 1; e += 2) { const double z = e < 0 ? -2.20 : 2.24; faceq(mb, V3{-0.84, 0.02, z}, V3{0.84, 0.02, z}, V3{0.84, 0.42, z}, V3{-0.84, 0.42, z}, V_DARK, V3{0, 0, (double)e}); }
}
// ... and as two boxes, for one seen from a long way off (carFar; a lean section's): the body, and on it the cabin with
// dark glass all round under a roof of the body's colour. 20 triangles.
static void car_shape_box(MeshBuilder& mb, Col c) {
    auto box = [&](double z0, double z1, double hw, double y0, double y1, Col side, Col top) {
        for (int sx = -1; sx <= 1; sx += 2) faceq(mb, V3{sx * hw, y0, z0}, V3{sx * hw, y0, z1}, V3{sx * hw, y1, z1}, V3{sx * hw, y1, z0}, side, V3{(double)sx, 0, 0});
        for (int e = -1; e <= 1; e += 2) { const double z = e < 0 ? z0 : z1; faceq(mb, V3{-hw, y0, z}, V3{hw, y0, z}, V3{hw, y1, z}, V3{-hw, y1, z}, scale(side, 0.93), V3{0, 0, (double)e}); }
        faceq(mb, V3{-hw, y1, z0}, V3{hw, y1, z0}, V3{hw, y1, z1}, V3{-hw, y1, z1}, top, V3{0, 1, 0});
    };
    box(-2.33, 2.36, 0.88, 0.12, 1.00, scale(c, 0.86), c);
    box(-0.55, 1.40, 0.74, 1.00, 1.57, V_GLASS, c);
}
static const Col CAR_COLOURS[6] = {{24, 24, 26, 255}, {92, 28, 30, 255}, {30, 58, 44, 255}, {34, 44, 78, 255}, {150, 150, 146, 255}, {196, 186, 150, 255}};
// a standing car as part of a larger mesh: at o, facing fwd
void car_emit(MeshBuilder& mb, V3 o, V3 fwd, int colour, int form) {
    MeshBuilder tmp;
    if (form == 2) car_shape_box(tmp, CAR_COLOURS[colour % 6]); else if (form == 1) car_shape_plain(tmp, CAR_COLOURS[colour % 6]); else car_shape(tmp, CAR_COLOURS[colour % 6]);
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

// ---- the other vehicles ----
static void wheel(MeshBuilder& mb, double cz, double r, int sx, double halfW, double width = 0) { tyre_wheel(mb, sx * halfW, cz, r, sx, width > 0 ? width : r > 0.45 ? 0.27 : 0.19, r > 0.45 ? rgb(0.30, 0.30, 0.31) : rgb(0.62, 0.63, 0.65)); }
// The front of a truck of 1946-50, the same form for a pickup (k = 1) and, larger, for a heavy truck: a rounded bonnet
// with bright bars across its nose between two mudguards that carry the lamps in their blunt fronts, a rounded cab with
// a windscreen in two panes, door windows and a small window in its back wall, a running board each side, the front
// wheels (radius r). The nose stands at z0; the front bumper 0.13 k ahead of it. Returns where the cab's back wall is
// (2.72 k behind the nose). open: a fire engine's cab, with no roof or doors: a windscreen standing on the cowl, a seat.
// board: how far the running boards run on behind the cab.
static double truck_front(MeshBuilder& mb, double z0, double k, Col c, double r, bool open, double board) {
    static const double BON[][9] = {
        {0.00, 0.42, 0.48, 0.46, 0.92, 0.36, 1.04, 0.18, 1.08},
        {0.24, 0.52, 0.46, 0.56, 1.02, 0.45, 1.15, 0.24, 1.20},
        {1.38, 0.72, 0.44, 0.76, 1.12, 0.64, 1.25, 0.38, 1.30}};
    static const double CAB[][9] = {
        {1.36, 0.84, 0.42, 0.86, 1.22, 0.82, 1.25, 0.68, 1.28},      // the cowl: the foot of the windscreen
        {1.66, 0.86, 0.42, 0.88, 1.22, 0.82, 1.72, 0.68, 1.80},      // its head
        {2.38, 0.86, 0.42, 0.88, 1.22, 0.82, 1.76, 0.66, 1.86},
        {2.72, 0.86, 0.42, 0.88, 1.22, 0.80, 1.72, 0.64, 1.79}};
    static const double TUB[][5] = {{1.36, 0.84, 0.42, 0.86, 1.22}, {2.72, 0.86, 0.42, 0.88, 1.22}};
    static const double F[] = {-0.04, 0.96, 0.30, 1.02, 0.80, 1.02, 1.25, 0.88, 1.58, 0.60};
    double bon[3][9], cab[4][9], tub[2][5], f[10];
    placed(&BON[0][0], 3, 9, z0, k, &bon[0][0]); placed(&CAB[0][0], 4, 9, z0, k, &cab[0][0]); placed(&TUB[0][0], 2, 5, z0, k, &tub[0][0]); placed(F, 5, 2, z0, k, f);
    auto Z = [&](double z) { return z0 + z * k; };
    Col band[4]; mono(c, 4, band);
    loft(mb, &bon[0][0], 3, 4, band, 1);
    for (int b = 0; b < 3; b++) faceq(mb, V3{-0.40 * k, (0.54 + 0.12 * b) * k, Z(-0.012)}, V3{0.40 * k, (0.54 + 0.12 * b) * k, Z(-0.012)}, V3{0.40 * k, (0.60 + 0.12 * b) * k, Z(-0.012)}, V3{-0.40 * k, (0.60 + 0.12 * b) * k, Z(-0.012)}, V_CHROME, V3{0, 0, -1});      // the grille's bars
    if (!open) {
        const double* s = &cab[0][0];
        loft(mb, s, 4, 4, band);
        auto A = [&](int i, int l, double sx) { return sec_at(s, 4, i, l, sx); };
        pane(mb, A(0, 3, -1), A(0, 3, 0), A(1, 3, 0), A(1, 3, -1), 0.06, 0.96, 0.10, 0.90, V3{0, 0.5, -1}); pane(mb, A(0, 3, 0), A(0, 3, 1), A(1, 3, 1), A(1, 3, 0), 0.04, 0.94, 0.10, 0.90, V3{0, 0.5, -1});
        pane(mb, A(3, 1, -1), A(3, 1, 1), A(3, 2, 1), A(3, 2, -1), 0.30, 0.70, 0.25, 0.80, V3{0, 0, 1});
        for (int sx = -1; sx <= 1; sx += 2) {                                       // the door's window, and its front corner running down to the windscreen's post
            pane(mb, A(1, 1, sx), A(2, 1, sx), A(2, 2, sx), A(1, 2, sx), 0.0, 0.90, 0.12, 0.88, V3{(double)sx, 0.2, 0});
            pane(mb, A(0, 1, sx), A(1, 1, sx), A(1, 2, sx), A(0, 2, sx), 0.40, 1.0, 0.12, 0.88, V3{(double)sx, 0.2, 0});
        }
    } else {
        Col tb[2] = {band[0], V_DARK};
        loft(mb, &tub[0][0], 2, 2, tb);
        box(mb, V3{-0.88 * k, 1.22 * k, Z(2.62)}, V3{0.88 * k, 1.42 * k, Z(2.72)}, c);                                               // the back of the cab
        for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * 0.84 * k - 0.04 * k, 1.22 * k, Z(1.95)}, V3{sx * 0.84 * k + 0.04 * k, 1.36 * k, Z(2.62)}, c);      // its low sides
        box(mb, V3{-0.74 * k, 1.22 * k, Z(2.30)}, V3{0.74 * k, 1.52 * k, Z(2.60)}, rgb(0.17, 0.10, 0.07));                           // the seat
        faceq(mb, V3{-0.78 * k, 1.27 * k, Z(1.45)}, V3{0.78 * k, 1.27 * k, Z(1.45)}, V3{0.78 * k, 1.84 * k, Z(1.45)}, V3{-0.78 * k, 1.84 * k, Z(1.45)}, V_CHROME, V3{0, 0, -1});      // the windscreen's frame
        for (int sx = -1; sx <= 1; sx += 2) box(mb, V3{sx * 0.76 * k - 0.025 * k, 1.22 * k, Z(1.42)}, V3{sx * 0.76 * k + 0.025 * k, 1.84 * k, Z(1.48)}, V_CHROME);      // and its posts
        for (int sx = -1; sx <= 1; sx += 2) for (int f2 = -1; f2 <= 1; f2 += 2)
            faceq(mb, V3{sx * 0.03 * k, 1.31 * k, Z(1.45 + f2 * 0.012)}, V3{sx * 0.74 * k, 1.31 * k, Z(1.45 + f2 * 0.012)}, V3{sx * 0.74 * k, 1.80 * k, Z(1.45 + f2 * 0.012)}, V3{sx * 0.03 * k, 1.80 * k, Z(1.45 + f2 * 0.012)}, V_GLASS, V3{0, 0, (double)f2});
    }
    for (int sx = -1; sx <= 1; sx += 2) {
        mudguard(mb, sx, 0.44 * k, 0.94 * k, f, 5, 0.36 * k, 0.10 * k, c);
        head_lamp(mb, sx * 0.70 * k, 0.80 * k, Z(-0.046), 0.085 * k);
        box(mb, V3{sx * 0.875 * k - 0.075 * k, 0.38 * k, Z(1.55)}, V3{sx * 0.875 * k + 0.075 * k, 0.44 * k, Z(2.72) + board}, V_DARK);      // running board
        wheel(mb, Z(0.77), r, sx, 0.96 * k);
    }
    box(mb, V3{-0.42 * k, 0.27 * k, Z(0.05)}, V3{0.42 * k, 0.46 * k, Z(2.72)}, V_DARK);                                              // what is under it
    bumper(mb, 0.95 * k, 0.40 * k, 0.52 * k, Z(-0.13), -1, k > 1.1 ? scale(V_CHROME, 0.7) : V_CHROME);
    return Z(2.72);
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
// The transit bus of the 1940s (the rounded form the makers' buses of 1940-50 shared): both ends rounded in plan, the
// roof rounded across and falling a little to each end, a windscreen in two panes with a pane round each corner, the
// lit destination sign over it, a row of windows each side, the front door ahead of the front wheels and the exit door
// behind the middle on the right. The paint's bands keep their levels: 0.45, 0.70, 1.45, 1.58, 2.55, 3.00 and the roof.
static void bus_body(MeshBuilder& mb, int l) {
    Col c[6];
    if (l == BL_PLAIN) { Col lo = rgb(0.18, 0.36, 0.22), hi = rgb(0.86, 0.82, 0.66); c[0] = c[1] = lo; c[2] = c[3] = c[4] = c[5] = hi; }      // ASSUMED livery: green below the windows, cream above
    else bus_paint(l, c);
    static const double Y[7] = {0.45, 0.70, 1.45, 1.58, 2.55, 3.00, 3.12}, WD[7] = {1.23, 1.26, 1.26, 1.26, 1.24, 1.02, 0.58};
    static const double E[6][4] = {{-5.36, 0.60, 2.90, 2.95}, {-5.14, 0.87, 2.98, 3.08}, {-4.66, 1, 3.00, 3.12}, {4.62, 1, 3.00, 3.12}, {5.12, 0.87, 2.98, 3.08}, {5.36, 0.60, 2.90, 2.95}};      // z, how wide, the two roof levels
    double s[6][15];
    for (int i = 0; i < 6; i++) { s[i][0] = E[i][0]; for (int k = 0; k < 7; k++) { s[i][1 + 2 * k] = WD[k] * E[i][1]; s[i][2 + 2 * k] = k == 5 ? E[i][2] : k == 6 ? E[i][3] : Y[k]; } }
    const Col band[7] = {c[0], c[1], c[2], c[3], c[4], c[5], c[5]};
    loft(mb, &s[0][0], 6, 7, band);
    auto A = [&](int i, int k, double sx) { return sec_at(&s[0][0], 7, i, k, sx); };
    pane(mb, A(0, 3, -1), A(0, 3, 0), A(0, 4, 0), A(0, 4, -1), 0.05, 0.96, 0.08, 0.94, V3{0, 0, -1}); pane(mb, A(0, 3, 0), A(0, 3, 1), A(0, 4, 1), A(0, 4, 0), 0.04, 0.95, 0.08, 0.94, V3{0, 0, -1});      // windscreen
    pane(mb, A(0, 4, -1), A(0, 4, 1), A(0, 5, 1), A(0, 5, -1), 0.20, 0.80, 0.14, 0.86, V3{0, 0, -1}, rgb(0.92, 0.90, 0.80, 0));     // destination sign, lit
    pane(mb, A(5, 3, -1), A(5, 3, 0), A(5, 4, 0), A(5, 4, -1), 0.12, 0.90, 0.38, 0.90, V3{0, 0, 1}); pane(mb, A(5, 3, 0), A(5, 3, 1), A(5, 4, 1), A(5, 4, 0), 0.10, 0.88, 0.38, 0.90, V3{0, 0, 1});          // rear windows
    for (int sx = -1; sx <= 1; sx += 2) {
        pane(mb, A(0, 3, sx), A(1, 3, sx), A(1, 4, sx), A(0, 4, sx), 0.10, 0.92, 0.08, 0.94, V3{(double)sx, 0, -1});                // round the corner
        pane(mb, A(1, 3, sx), A(2, 3, sx), A(2, 4, sx), A(1, 4, sx), 0.08, 0.90, 0.10, 0.88, V3{(double)sx, 0, -0.3});
        for (int i = 0; i < 10; i++) {
            double z0 = -4.52 + 0.90 * i, x = sx * 1.274;
            bool door = sx > 0 && (i == 0 || i == 6);
            if (door) {
                faceq(mb, V3{x, 0.56, z0 - 0.04}, V3{x, 0.56, z0 + 0.72}, V3{x, 2.46, z0 + 0.72}, V3{x, 2.46, z0 - 0.04}, V_DARK, V3{(double)sx, 0, 0});
                for (int h = 0; h < 2; h++) faceq(mb, V3{x + 0.008, 1.20, z0 + 0.02 + 0.36 * h}, V3{x + 0.008, 1.20, z0 + 0.30 + 0.36 * h}, V3{x + 0.008, 2.38, z0 + 0.30 + 0.36 * h}, V3{x + 0.008, 2.38, z0 + 0.02 + 0.36 * h}, V_GLASS, V3{(double)sx, 0, 0});
            } else faceq(mb, V3{x, 1.70, z0}, V3{x, 1.70, z0 + 0.76}, V3{x, 2.42, z0 + 0.76}, V3{x, 2.42, z0}, V_GLASS, V3{(double)sx, 0, 0});
        }
        wheel(mb, -3.35, 0.50, sx, 1.27); wheel(mb, 3.40, 0.50, sx, 1.27, 0.46);
        head_lamp(mb, sx * 0.60, 0.95, -5.372, 0.09); tail_lamp(mb, sx * 0.60, 0.95, 5.372, 0.06);
    }
    bumper(mb, 0.82, 0.42, 0.58, -5.40, -1, V_CHROME); bumper(mb, 0.82, 0.42, 0.58, 5.40, 1, V_CHROME);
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
// Where the flashing red lamp stands on a police car and on a fire engine, in the vehicle's frame (-z forward): the
// models put their lamps here, and the glow is drawn here (traffic_beacon_at).
static const V3 BEACON_AT_POLICE = {0, 1.71, 0.32}, BEACON_AT_FIRE = {0, 2.40, -2.325};
static void vehicle_build(MeshBuilder& mb, int kind) {
    const double hl = V_HALF[kind];
    if (kind < 6 || kind == V_POLICE) {
        car_shape(mb, kind == V_POLICE ? rgb(0.08, 0.08, 0.09) : CAR_COLOURS[kind]);
        if (kind == V_POLICE) {                                                     // ASSUMED: a black car, white doors, a red lamp on the roof
            for (int sx = -1; sx <= 1; sx += 2) pane(mb, V3{sx * 0.86, 0.32, -0.36}, V3{sx * 0.86, 0.32, 0.68}, V3{sx * 0.84, 1.00, 0.68}, V3{sx * 0.84, 1.00, -0.36}, 0, 1, 0.12, 0.96, V3{(double)sx, 0, 0}, rgb(0.85, 0.85, 0.82));
            box(mb, V3{-0.10, 1.62, 0.21}, V3{0.10, 1.79, 0.43}, rgb(0.70, 0.08, 0.06));
        }
    } else if (kind == V_PICKUP) {                                                  // a half-ton pickup of about 1948 with a stepside bed
        const Col c = rgb(0.20, 0.30, 0.22), wood = rgb(0.42, 0.32, 0.20);
        const double zb = truck_front(mb, -hl + 0.13, 1.0, c, 0.38, false, 0.55), z0 = zb + 0.06, z1 = hl - 0.03;
        const double xo = 0.68, xi = 0.62, yf = 0.72, yt = 1.13, yb = 0.50;       // the bed: an open box, a wooden floor, a tailgate
        for (int sx = -1; sx <= 1; sx += 2) {
            faceq(mb, V3{sx * xo, yb, z0}, V3{sx * xo, yb, z1}, V3{sx * xo, yt, z1}, V3{sx * xo, yt, z0}, scale(c, 0.86), V3{(double)sx, 0, 0});
            faceq(mb, V3{sx * xi, yf, z0}, V3{sx * xi, yf, z1}, V3{sx * xi, yt, z1}, V3{sx * xi, yt, z0}, scale(c, 0.70), V3{(double)-sx, 0, 0});
            faceq(mb, V3{sx * (xi - 0.01), yt, z0}, V3{sx * (xi - 0.01), yt, z1}, V3{sx * (xo + 0.02), yt, z1}, V3{sx * (xo + 0.02), yt, z0}, c, V3{0, 1, 0});
            static const double R[] = {0.55, 0.60, 0.80, 0.86, 1.15, 0.95, 1.50, 0.86, 1.75, 0.60};
            double rr[10]; placed(R, 5, 2, 0.15, 1.0, rr);
            mudguard(mb, sx, xo, 0.94, rr, 5, 0.36, 0.07, c);
            wheel(mb, 1.30, 0.38, sx, 0.96);
            tail_lamp(mb, sx * 0.58, 0.61, z1 + 0.004, 0.05);
        }
        for (int e = 0; e < 2; e++) {                                               // its front wall, and the tailgate
            const double za = e ? z1 - 0.045 : z0 + 0.045, zo = e ? z1 : z0, w = e ? 1.0 : -1.0;
            faceq(mb, V3{-xo, yb, zo}, V3{xo, yb, zo}, V3{xo, yt, zo}, V3{-xo, yt, zo}, scale(c, 0.80), V3{0, 0, w});
            faceq(mb, V3{-xi, yf, za}, V3{xi, yf, za}, V3{xi, yt, za}, V3{-xi, yt, za}, scale(c, 0.70), V3{0, 0, -w});
            faceq(mb, V3{-xo, yt, zo}, V3{xo, yt, zo}, V3{xo, yt, za}, V3{-xo, yt, za}, c, V3{0, 1, 0});
        }
        faceq(mb, V3{-xi, yf, z0}, V3{xi, yf, z0}, V3{xi, yf, z1}, V3{-xi, yf, z1}, wood, V3{0, 1, 0});
        box(mb, V3{-0.45, 0.30, zb}, V3{0.45, yb, z1 - 0.10}, V_DARK);
    } else if (kind == V_SEMI) {                                                    // a tractor of about 1948 (its van semi-trailer: trailer_mesh, below)
        const Col c = rgb(0.62, 0.16, 0.10);
        const double zb = truck_front(mb, -hl + 0.13 * 1.25, 1.25, c, 0.50, false, 0);
        box(mb, V3{-0.48, 0.52, zb}, V3{0.48, 0.86, -1.75}, V_DARK);                // the frame behind the cab
        box(mb, V3{-0.55, 0.86, -3.15}, V3{0.55, 1.02, -2.10}, rgb(0.20, 0.20, 0.21));   // the coupling's plate
        for (int sx = -1; sx <= 1; sx += 2) wheel(mb, -2.60, 0.50, sx, 1.16, 0.50);
    } else if (kind == V_DUMP) {                                                    // a dump truck: a steel body with a shield over the cab, loaded
        const Col c = rgb(0.30, 0.34, 0.30), body = rgb(0.80, 0.52, 0.12), load = rgb(0.52, 0.48, 0.42);
        const double k = 1.2, zb = truck_front(mb, -hl + 0.13 * k, k, c, 0.48, false, 0), z0 = zb + 0.12, z1 = hl - 0.04, yf = 1.08, yt = 2.02, w = 1.14;
        box(mb, V3{-0.50, 0.55, zb}, V3{0.50, yf, z1 - 0.25}, V_DARK);              // the frame
        box(mb, V3{-w, yf, z0}, V3{w, yt, z1}, body);
        box(mb, V3{-w, yt, z0}, V3{w, 2.44, z0 + 0.08}, body);                      // its front wall stands up above the cab,
        box(mb, V3{-1.04, 2.38, z0 - 1.15}, V3{1.04, 2.44, z0}, body);              // and the shield reaches forward over the roof
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int i = 0; i < 3; i++) box(mb, V3{sx * (w + 0.03) - 0.03, yf, z0 + 0.55 + 1.05 * i}, V3{sx * (w + 0.03) + 0.03, yt, z0 + 0.65 + 1.05 * i}, scale(body, 0.9));      // the ribs of its sides
            box(mb, V3{sx * (w + 0.02) - 0.05, yt - 0.04, z0}, V3{sx * (w + 0.02) + 0.05, yt + 0.05, z1}, body);                                                                 // and the rail along the top
            wheel(mb, 2.00, 0.50, sx, 1.17, 0.50);
            tail_lamp(mb, sx * 0.96, 1.22, z1 + 0.004, 0.06);
        }
        const double a0 = z0 + 0.18, a1 = z1 - 0.18, b0 = z0 + 0.95, b1 = z1 - 0.95, yl = yt - 0.02, yh = yt + 0.30;                 // the load, heaped
        faceq(mb, V3{-0.42, yh, b0}, V3{0.42, yh, b0}, V3{0.42, yh, b1}, V3{-0.42, yh, b1}, load, V3{0, 1, 0});
        faceq(mb, V3{-1.04, yl, a0}, V3{1.04, yl, a0}, V3{0.42, yh, b0}, V3{-0.42, yh, b0}, scale(load, 0.92), V3{0, 1, -1});
        faceq(mb, V3{-1.04, yl, a1}, V3{1.04, yl, a1}, V3{0.42, yh, b1}, V3{-0.42, yh, b1}, scale(load, 0.92), V3{0, 1, 1});
        for (int sx = -1; sx <= 1; sx += 2) faceq(mb, V3{sx * 1.04, yl, a0}, V3{sx * 1.04, yl, a1}, V3{sx * 0.42, yh, b1}, V3{sx * 0.42, yh, b0}, scale(load, 0.96), V3{(double)sx, 1, 0});
    } else if (kind == V_BUS) {
        bus_body(mb, BL_PLAIN);
    } else {                                                                        // a fire engine: a pumper of the 1940s with an open cab
        const Col c = rgb(0.72, 0.08, 0.06), brass = rgb(0.78, 0.66, 0.30), wood = rgb(0.74, 0.58, 0.32), hose = rgb(0.66, 0.62, 0.50);
        const double k = 1.25, zn = -hl + 0.13 * k, zb = truck_front(mb, zn, k, c, 0.50, true, 0.9), z1 = hl - 0.34;
        box(mb, V3{-1.04, 0.52, zb}, V3{1.04, 1.56, z1}, c);                        // the body: the pump amidships, the hose bed behind
        box(mb, V3{-0.94, 1.56, zb + 1.10}, V3{0.94, 1.92, z1}, c);
        faceq(mb, V3{-0.84, 1.934, zb + 1.20}, V3{0.84, 1.934, zb + 1.20}, V3{0.84, 1.934, z1 - 0.10}, V3{-0.84, 1.934, z1 - 0.10}, hose, V3{0, 1, 0});      // the hose, folded in its bed
        box(mb, V3{-1.06, 0.46, z1}, V3{1.06, 0.54, hl - 0.02}, V_DARK);            // the step across the back
        box(mb, V3{-0.10, 2.30, zn + 1.45 * k - 0.10}, V3{0.10, 2.50, zn + 1.45 * k + 0.10}, rgb(0.70, 0.08, 0.06));   // the red lamp on the windscreen
        box(mb, V3{-0.42, 1.56, zb + 0.30}, V3{0.42, 1.80, zb + 0.80}, brass);      // the pump's head, and its panel each side
        for (int sx = -1; sx <= 1; sx += 2) {
            faceq(mb, V3{sx * 1.054, 0.86, zb + 0.14}, V3{sx * 1.054, 0.86, zb + 0.96}, V3{sx * 1.054, 1.46, zb + 0.96}, V3{sx * 1.054, 1.46, zb + 0.14}, V_CHROME, V3{(double)sx, 0, 0});
            static const double R[] = {-0.72, 0.72, -0.48, 1.04, 0.0, 1.14, 0.48, 1.04, 0.72, 0.72};
            double rr[10]; placed(R, 5, 2, 2.60, 1.0, rr);
            mudguard(mb, sx, 1.04, 1.20, rr, 5, 0.52, 0.07, c);
            wheel(mb, 2.60, 0.50, sx, 1.21, 0.46);
            tail_lamp(mb, sx * 0.86, 1.00, z1 + 0.004, 0.06);
        }
        // a ladder hung along the right side, two lengths of suction hose along the left
        for (int j = 0; j < 2; j++) box(mb, V3{1.05, 1.62 + 0.40 * j, zb + 1.15}, V3{1.11, 1.68 + 0.40 * j, z1 - 0.05}, wood);
        for (double z = zb + 1.35; z < z1 - 0.15; z += 0.42) faceq(mb, V3{1.08, 1.68, z}, V3{1.08, 1.68, z + 0.045}, V3{1.08, 2.02, z + 0.045}, V3{1.08, 2.02, z}, wood, V3{1, 0, 0});
        for (int j = 0; j < 2; j++) box(mb, V3{-1.19, 1.60 + 0.22 * j, zb + 1.15}, V3{-1.05, 1.74 + 0.22 * j, z1 - 0.30}, rgb(0.09, 0.09, 0.09));
    }
}
static Mesh vehicle_mesh(int kind) { MeshBuilder mb; vehicle_build(mb, kind); return mb.finish(); }
// The semi's trailer: a van of aluminium sheet, its front corners rounded off in plan, a band of the tractor's colour
// along it. Built about its kingpin (the origin; -z forward): z0 is where the vehicle's middle lies in that frame, and the
// figures are the ones it had as part of the one mesh, measured from that middle, so that straight behind its tractor it
// stands exactly where it did.
static Mesh trailer_mesh() {
    MeshBuilder mb;
    const Col c = rgb(0.62, 0.16, 0.10), alu = rgb(0.72, 0.73, 0.74);
    const double z0 = SEMI_PIN;
    static const double TW[4][2] = {{-3.30, 0.70}, {-3.04, 0.94}, {-2.66, 1.0}, {7.37, 1.0}};
    static const double TY[5] = {1.18, 2.00, 2.38, 3.54, 3.72}, TX[5] = {1.22, 1.22, 1.22, 1.22, 1.02};
    double s[4][11];
    for (int i = 0; i < 4; i++) { s[i][0] = z0 + TW[i][0]; for (int k = 0; k < 5; k++) { s[i][1 + 2 * k] = TX[k] * TW[i][1]; s[i][2 + 2 * k] = TY[k]; } }
    const Col band[5] = {scale(alu, 0.90), c, scale(alu, 0.90), scale(alu, 0.96), alu};
    loft(mb, &s[0][0], 4, 5, band);
    faceq(mb, V3{-1.20, 1.18, z0 - 2.66}, V3{1.20, 1.18, z0 - 2.66}, V3{1.20, 1.18, z0 + 7.37}, V3{-1.20, 1.18, z0 + 7.37}, V_DARK, V3{0, -1, 0});      // its floor, from below
    faceq(mb, V3{-0.015, 1.24, z0 + 7.384}, V3{0.015, 1.24, z0 + 7.384}, V3{0.015, 3.50, z0 + 7.384}, V3{-0.015, 3.50, z0 + 7.384}, V_DARK, V3{0, 0, 1});     // where the two doors meet
    box(mb, V3{-0.50, 0.80, z0 + 4.60}, V3{0.50, 1.18, z0 + 7.30}, V_DARK);         // the frame over its wheels
    box(mb, V3{-1.10, 0.62, z0 + 7.32}, V3{1.10, 0.74, z0 + 7.40}, V_DARK);         // the bar across its back
    for (int sx = -1; sx <= 1; sx += 2) {
        box(mb, V3{sx * 0.80 - 0.05, 0.18, z0 - 1.45}, V3{sx * 0.80 + 0.05, 1.18, z0 - 1.33}, V_DARK);      // the legs it stands on when uncoupled
        wheel(mb, z0 + 5.40, 0.50, sx, 1.20, 0.50); wheel(mb, z0 + 6.50, 0.50, sx, 1.20, 0.50);
        tail_lamp(mb, sx * 1.04, 1.34, z0 + 7.374, 0.06);
    }
    return mb.finish();
}
// What a moving vehicle's lamps add after dark: a glow round each headlamp, their light on the
// road ahead, and two red tail lamps. -z is forward. part: 0 all of it; 1 all but the tail lamps (a tractor, whose
// trailer carries them); 2 the tail lamps alone, about the trailer's kingpin.
static Mesh vehicle_glow(int kind, int part = 0) {
    MeshBuilder mb;
    double hl = V_HALF[kind], y = V_LAMP_Y[kind], hw = V_LAMP_X[kind];
    auto halo = [&](V3 c, double r, Col col, double strength, double facing) {
        Col in = col, out = col; in.a = (u8)(strength * 255); out.a = 0;
        V3 n = {0, 0, facing};
        u32 v = mb.vert(c, n, in);
        for (int k = 0; k <= 12; k++) { double a = 2 * PI * k / 12; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
        for (int k = 0; k < 12; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
    };
    for (int sx = -1; sx <= 1; sx += 2) {
        if (part != 2) { halo(V3{sx * hw, y, -hl - 0.02}, 0.42, rgb(1.0, 0.93, 0.70), 0.85, -1); halo(V3{sx * hw, y, -hl - 0.03}, 0.12, rgb(1.0, 0.97, 0.85), 1.0, -1); }
        if (part != 1) halo(V3{sx * (hw + 0.08), y - 0.03, hl + 0.04 + (part == 2 ? SEMI_PIN : 0)}, 0.16, rgb(1.0, 0.10, 0.06), 0.9, 1);
    }
    const int N = 8;                                                              // the beams on the road
    for (int k = 0; k < N && part != 2; k++) {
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
// edge-on, a thin red line, from the side). Where the lamp stands on each: BEACON_AT_POLICE and BEACON_AT_FIRE, above.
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
// Can vehicle i be within reach of a place? By the box its street lies in, 20 m wider for the lanes: false only when it cannot be. (Until 0.3.4 each frame worked out where every vehicle of the
// whole line was, some six thousand in the afternoon, to draw the hundred about the eye.)
bool traffic_car_near(const Traffic& t, int i, V3 at, double reach) {
    const TPath& p = t.paths[t.cars[i].path]; const double x = m_max(m_max(p.x0 - at.x, at.x - p.x1), 0.0), z = m_max(m_max(p.z0 - at.z, at.z - p.z1), 0.0), r = reach + 20;
    return x * x + z * z < r * r;
}

bool TRAFFIC_OLD_RAILS = false;     // for the tools: the ungated crossings of our tracks as they were found up to 0.2.79 (at the mapped point before each; none where a street crosses at under 53 degrees)
static const double TRAFFIC_RAIL_ALONG = 0.94;      // a street within 20 degrees of the line runs along it: it does not cross the tracks where its mapped line wanders over their middle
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
        p.first = sc.paths[i].first; p.n = sc.paths[i].n; p.ncross = 0; p.nrail = 0; p.nmove = 0;
        p.kind = sc.paths[i].kind; p.density = sc.paths[i].density;
        const float* q = sc.ppts + p.first * 3;
        double len = 0; p.s0 = 1e30; p.s1 = -1e30; p.x0 = p.z0 = 1e30f; p.x1 = p.z1 = -1e30f;
        for (int k = 0; k < p.n; k++) {
            if (k) len += m_sqrt((q[k * 3] - q[k * 3 - 3]) * (q[k * 3] - q[k * 3 - 3]) + (q[k * 3 + 1] - q[k * 3 - 2]) * (q[k * 3 + 1] - q[k * 3 - 2]));
            t->cum[p.first + k] = (float)len;
            const float *a = q + (k ? k - 1 : k) * 3, *b = q + (k + 1 < p.n ? k + 1 : k) * 3; const double ex = b[0] - a[0], ez = b[1] - a[1]; const V3 along = route_frame(rd, t->s[p.first + k]).t;
            t->h[p.first + k] = (float)world_road_ground(w, q[k * 3], q[k * 3 + 1], m_abs(ex * along.x + ez * along.z) < 0.8 * m_sqrt(ex * ex + ez * ez));
            p.s0 = m_min(p.s0, (double)t->s[p.first + k]); p.s1 = m_max(p.s1, (double)t->s[p.first + k]);
            p.x0 = m_min(p.x0, q[k * 3]); p.x1 = m_max(p.x1, q[k * 3]); p.z0 = m_min(p.z0, q[k * 3 + 1]); p.z1 = m_max(p.z1, q[k * 3 + 1]);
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
        double crossOff[7];                                      // how far along the street each crossing's place on our track lies from where the street itself crosses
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
                // (after 0.3.0) The crossing is where the street's own line crosses the tracks, and the gates' distances are from there. It was taken as the point of the street nearest to the crossing's place on
                // our track: a street that came within 12 m of it and crossed on the slant 24 m further on (22nd Avenue at Birch Road, 64.6 mi, as today's map has it) had its cars drive over the tracks and
                // draw up at the gates beyond, on the southbound track. A street that goes by without crossing within 45 m does not wait there at all.
                double own = 1e30;
                for (int k = 0; k + 1 < p.n; k++) {
                    const int a = p.first + k, b = a + 1; const double sm = (t->s[a] + t->s[b]) * 0.5, mid = route_left(rd, sm) * 0.5;
                    if ((lat[a] - mid) * (lat[b] - mid) > 0 || lat[a] == lat[b] || m_abs(t->s[a] - t->s[b]) > 60 || m_abs(lat[a] - lat[b]) > 60) continue;
                    const double u = m_clamp((lat[a] - mid) / (lat[a] - lat[b]), 0, 1), d = t->cum[a] + (t->cum[b] - t->cum[a]) * u; if (m_abs(d - bd) < m_abs(own - bd)) own = d;
                }
                if (m_abs(own - bd) > 45) continue;
                int at = p.ncross;                               // (of two crossings side by side, Howell and Rawson Avenues' at 85.1 mi, the one that is this street's: the nearer along it)
                for (int o = 0; o < p.ncross; o++) if (m_abs(p.crossD[o] - own) < 5) at = o;
                if (at < p.ncross && crossOff[at] <= m_abs(own - bd)) continue;
                crossOff[at] = m_abs(own - bd); if (at < p.ncross) { p.gate[at][0] = p.gate[p.ncross][0]; p.gate[at][1] = p.gate[p.ncross][1]; }
                for (int e = 0; e < 2; e++) {                    // each arm as far from there; and where that would leave a vehicle on the tracks, or beyond them, as far back as clears them
                    double g = p.gate[at][e] + (e ? bd - own : own - bd); const double sg = e ? 1 : -1; double need = 3.0;
                    for (; need < 45; need += 0.5) {
                        double d = own + sg * (need + 1.5), ss, ll; int k = 0; while (k + 2 < p.n && t->cum[p.first + k + 1] < d) k++;
                        const double seg = t->cum[p.first + k + 1] - t->cum[p.first + k], v = seg > 1e-6 ? m_clamp((d - t->cum[p.first + k]) / seg, 0, 1) : 0;
                        double x = q[k * 3] + (q[k * 3 + 3] - q[k * 3]) * v, z = q[k * 3 + 1] + (q[k * 3 + 4] - q[k * 3 + 1]) * v, fx = (q[k * 3 + 3] - q[k * 3]) * -sg, fz = (q[k * 3 + 4] - q[k * 3 + 1]) * -sg; const double fl = m_sqrt(fx * fx + fz * fz) + 1e-9;
                        x += -fz / fl * 1.7; z += fx / fl * 1.7;      // (it keeps to the right)
                        route_locate(rd, x, z, ss, ll); if (ll > 2.4 || ll < route_left(rd, ss) - 2.4) break;
                    }
                    p.gate[at][e] = (float)m_clamp(m_max(g, need), 3.0, 60.0);
                }
                p.crossD[at] = own; p.crossI[at] = c; if (at == p.ncross) p.ncross++;
            }
        }
        // Where else the street crosses our tracks at their level (no gates: a city street across
        // the line, a crossing in Milwaukee): cars wait there while a train is near.
        for (int k = 1; k < p.n && p.nrail < 4; k++) {
            int a = p.first + k - 1, b = p.first + k;
            double sm = (t->s[a] + t->s[b]) * 0.5, mid = (route_left(rd, sm)) * 0.5;
            if ((lat[a] - mid) * (lat[b] - mid) > 0 || m_abs(t->s[a] - t->s[b]) > 40) continue;
            // a street that runs along the track (Milwaukee: the track lies in it) and whose mapped line
            // wanders across the middle of the tracks does not cross them: nobody waits there.
            // (not yet published) Where the track lies in a street's paving, a street that is not that street runs "along"
            // only within 20 degrees of the line. It was within 53 everywhere (the piece taking the street more than 0.6 of
            // its length along the line), which left out South Chase Avenue, a main street that crosses South 5th Street and
            // its two tracks at 40 degrees (91.14 mi): its traffic knew nothing of the tracks, queued across them for the
            // signal just beyond, and did not wait for a train. The street the track lies in is judged as before (its mapped
            // line kinks across the middle of the tracks at up to 31 degrees, 6th Street at 92.45 mi, without its traffic
            // crossing anything), and so is every street away from the paved track: there a slanting street may pass under
            // the line where the ground under the track is at the rails (Chicago Avenue under the 'L' north of Howard Street).
            const double along = m_abs(t->s[a] - t->s[b]) / m_max((double)(t->cum[b] - t->cum[a]), 1e-6);
            if (along > (!TRAFFIC_OLD_RAILS && !p.street && world_track_paved(sm) ? TRAFFIC_RAIL_ALONG : 0.6)) continue;
            double rail = route_frame(rd, sm).p.y;
            if (m_abs((t->h[a] + t->h[b]) * 0.5 - rail) > 1.5) continue;              // over or under it on a bridge
            bool gated = false;
            for (int c = 0; c < p.ncross; c++) if (m_abs(p.crossD[c] - t->cum[a]) < 30) gated = true;
            if (gated) continue;
            // (not yet published) The place is where the street's line crosses the middle of the tracks. It was taken as the
            // mapped point before it, and a street's points stand 8 to 12 m apart: West Lincoln Avenue's (91.22 mi) lies
            // 10.7 m east of the middle, so a vehicle coming from the west took the tracks to be that much further on,
            // and when a train was near drew up 9 m short of there: on the southbound track, where the train ran through it.
            const double u = m_clamp((lat[a] - mid) / (lat[a] - lat[b]), 0, 1), off = u * (t->cum[b] - t->cum[a]);
            p.railOff[p.nrail] = (float)off; p.railCos[p.nrail] = (float)along;
            // (not yet published) How much of the street is the crossing: 8 m either way from the middle of the tracks where
            // it crosses square, which stands a vehicle clear of the kerbs of a street the track lies in. A street on the
            // slant takes more of its length to come as far from the tracks, and a vehicle keeps 1.7 m right of the street's
            // line, which on the slant is nearer the tracks beyond them: both allowed for (Chase Avenue, at 40 degrees:
            // 14.6 m; it was 8 m for every crossing, and the third vehicle of a queue for the signal beyond stood with its
            // tail over the southbound track's edge).
            p.railZ[p.nrail] = TRAFFIC_OLD_RAILS ? 8.0f : (float)((8.0 + 1.7 * along) / m_sqrt(m_max(1 - along * along, 0.05)));
            p.railD[p.nrail] = t->cum[a] + (TRAFFIC_OLD_RAILS ? 0 : off); p.railS[p.nrail++] = t->s[a] + (t->s[b] - t->s[a]) * u;
        }
        // (After 0.2.82.) Where it crosses, at its own level, a yard track that a freight's move takes: there are no gates,
        // and vehicles wait while a train on that move is on the crossing or about to be (traffic_moves). The crossing is
        // 5.5 m of the street either way from the track's middle where it crosses square, more on the slant (as above).
        if (LINE == LINE_MAIN) for (int k = 1; k < p.n && p.nmove < 8; k++) {
            if (q[(k - 1) * 3 + 2] > 0.5 || q[k * 3 + 2] > 0.5) continue;      // on a bridge
            int leg[8]; double arc[8], u[8], y[8], cs[8];
            const int nx = fm_crossings(q[(k - 1) * 3], q[(k - 1) * 3 + 1], q[k * 3], q[k * 3 + 1], leg, arc, u, y, cs, 8);
            for (int x = 0; x < nx && p.nmove < 8; x++) {
                const int a = p.first + k - 1, b = p.first + k;
                if (m_abs(t->h[a] + (t->h[b] - t->h[a]) * u[x] - y[x]) > 1.5) continue;      // over or under it
                const int m = p.nmove++;
                p.moveD[m] = t->cum[a] + (t->cum[b] - t->cum[a]) * u[x]; p.moveLeg[m] = (signed char)leg[x]; p.moveArc[m] = (float)arc[x];
                p.moveZ[m] = (float)((5.5 + 1.7 * cs[x]) / m_sqrt(m_max(1 - cs[x] * cs[x], 0.05)));
                p.moveFirst[m] = true; for (int o = 0; o < m; o++) if (m_abs(p.moveD[o] - p.moveD[m]) < 3) p.moveFirst[m] = false;
            }
        }
        // (not yet published) The same where it crosses a track of the Chicago & North Western's that its freights run on (src/cnw.h),
        // on either line: no train of theirs runs through a vehicle, and nobody stands on their track. Where two of their
        // courses are one track the place has an entry for each. The trains whistle for these streets (cnw_street).
        for (int k = 1; k < p.n && p.nmove < 12; k++) {
            if (q[(k - 1) * 3 + 2] > 0.5 || q[k * 3 + 2] > 0.5) continue;      // on a bridge
            int crs[8]; double arc[8], u[8], y[8], cs[8];
            const int nx = cnw_crossings(q[(k - 1) * 3], q[(k - 1) * 3 + 1], q[k * 3], q[k * 3 + 1], crs, arc, u, y, cs, 8);
            for (int x = 0; x < nx && p.nmove < 12; x++) {
                const int a = p.first + k - 1, b = p.first + k;
                if (m_abs(t->h[a] + (t->h[b] - t->h[a]) * u[x] - y[x]) > 1.5) continue;      // over or under it
                const int m = p.nmove++;
                p.moveD[m] = t->cum[a] + (t->cum[b] - t->cum[a]) * u[x]; p.moveLeg[m] = (signed char)(CNW_LEG0 + crs[x]); p.moveArc[m] = (float)arc[x];
                p.moveZ[m] = (float)((5.5 + 1.7 * cs[x]) / m_sqrt(m_max(1 - cs[x] * cs[x], 0.05)));
                p.moveFirst[m] = true; for (int o = 0; o < m; o++) if (m_abs(p.moveD[o] - p.moveD[m]) < 3) p.moveFirst[m] = false;
                cnw_street(crs[x], arc[x]);
            }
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
    for (int k = 0; k < V_KINDS; k++) { t->mesh[k] = vehicle_mesh(k); t->glow[k] = vehicle_glow(k, k == V_SEMI ? 1 : 0); t->beacon[k] = k == V_POLICE || k == V_FIRE ? beacon_glow() : Mesh{}; }
    t->trailer = trailer_mesh(); t->trailerGlow = vehicle_glow(V_SEMI, 2);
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
void traffic_moves(Traffic& t, const int* leg, const double* from, const double* to, int n) {
    t.nmv = n > 24 ? 24 : n < 0 ? 0 : n;
    for (int j = 0; j < t.nmv; j++) { t.mvLeg[j] = leg[j]; t.mvA[j] = from[j]; t.mvB[j] = to[j]; }
}
int traffic_move_crossings(const Traffic& t, int i, int* path, double* along, int* leg, double* arc, V3* at) {
    int n = 0;
    for (int pi = 0; pi < t.npaths; pi++) for (int k = 0; k < t.paths[pi].nmove; k++, n++) if (n == i) {
        const TPath& p = t.paths[pi]; *path = pi; *along = p.moveD[k]; *leg = p.moveLeg[k]; *arc = p.moveArc[k]; *at = p.moveLeg[k] >= CNW_LEG0 ? cnw_course_point(p.moveLeg[k] - CNW_LEG0, p.moveArc[k]) : fm_point(p.moveLeg[k], p.moveArc[k]);
    }
    return n;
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
                double zc[18], zin[18], zout[18], gin[18]; int nz = 0;
                const int di = c.dir > 0 ? 0 : 1;
                for (int k = 0; k < p.ncross; k++) { zc[nz] = (p.crossD[k] - c.d) * c.dir; gin[nz] = p.gate[k][di]; zin[nz] = m_max(8.0, p.gate[k][di] + 0.5); zout[nz++] = m_max(8.0, p.gate[k][1 - di] + 0.5); }
                for (int k = 0; k < p.nrail; k++) { zc[nz] = (p.railD[k] - c.d) * c.dir; gin[nz] = p.railZ[k]; zin[nz] = p.railZ[k]; zout[nz++] = p.railZ[k]; }
                const int zm0 = nz; bool zcnw[18] = {};
                for (int k = 0; k < p.nmove && nz < 18; k++) if (p.moveFirst[k]) { zc[nz] = (p.moveD[k] - c.d) * c.dir; gin[nz] = p.moveZ[k]; zin[nz] = p.moveZ[k]; zcnw[nz] = p.moveLeg[k] >= CNW_LEG0; zout[nz++] = p.moveZ[k]; }      // (a yard track's crossing: nobody stands on that either)
                auto clearOf = [&](double fs) {                      // fs: how far it may go before it must stand; less, if it would stand on a crossing there
                    // (not yet published: before a track of the C&NW's it is held to this for as long as its front is short of the crossing. A
                    // vehicle drawn up at the place this gives, a metre short, is at the very edge of the test above, and with a queue
                    // standing beyond the track, at a gate of ours 6 m further on, it then went on and stood on their track behind it.)
                    for (int z = 0; z < nz; z++) if ((zcnw[z] ? zc[z] > zin[z] + half + 0.3 : zc[z] > zin[z] + 1 + half) && fs + half > zc[z] - zin[z] && fs - half < zc[z] + zout[z]) fs = m_min(fs, zc[z] - zin[z] - 1 - half);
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
                    // (not yet published) ... but not on the Chicago & North Western's track, where that runs through the crossing outside our own tracks
                    // and the arm stands between the two railroads (the Skokie Valley: 19 m from our track, the arm 3 to 5 m short of theirs): then
                    // it stands clear of their track, short of it.
                    for (int z = zm0; z < nz; z++) if (zcnw[z] && zc[z] > zin[z] + half + 0.3 && dist + half > zc[z] - zin[z] && dist - half < zc[z] + zout[z]) dist = m_min(dist, zc[z] - zin[z] - 1 - half);
                    double v = m_sqrt(2 * 2.4 * m_max(dist, 0));
                    if (c.v <= v + 1.5) { limit = m_min(limit, v); rails = m_min(rails, v); }     // stop at the line if we still can
                    else if (x.gate > 0.15) hard = true;             // too late for the line, but the gate is coming down: stop short of it anyway
                }
                for (int k = 0; k < p.nrail; k++) {                  // a train near an ungated crossing of our tracks
                    double toTrack = (p.railD[k] - c.d) * c.dir;
                    if (toTrack < p.railZ[k] - 2 || toTrack > 120) continue;
                    bool train = false;
                    for (int j = 0; j < nspans; j++) if (p.railS[k] > spans[j * 2] && p.railS[k] < spans[j * 2 + 1]) train = true;
                    if (train) { double v = m_sqrt(2 * 2.6 * m_max(toTrack - (p.railZ[k] + 1) - half, 0)); limit = m_min(limit, v); rails = m_min(rails, v); }
                }
                for (int k = 0; k < p.nmove && t.nmv; k++) {         // (after 0.2.82) a train on a yard track's crossing, or about to be
                    double toTrack = (p.moveD[k] - c.d) * c.dir;
                    if (toTrack < p.moveZ[k] - 2 || toTrack > 120) continue;
                    bool train = false;
                    for (int j = 0; j < t.nmv; j++) if (t.mvLeg[j] == p.moveLeg[k] && p.moveArc[k] > t.mvA[j] && p.moveArc[k] < t.mvB[j]) train = true;
                    // (not yet published: for a train of the C&NW's it does not wait standing on a crossing of ours that it has still to come to, but before that)
                    if (train) { double stop = toTrack - (p.moveZ[k] + 1) - half; if (p.moveLeg[k] >= CNW_LEG0) stop = clearOf(stop); double v = m_sqrt(2 * 2.6 * m_max(stop, 0)); limit = m_min(limit, v); rails = m_min(rails, v); }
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
// For the tools: every place a street with traffic crosses our tracks on the level without gates. out, seven figures each:
// the street, where along our line, how far along the street, how far short of there the mapped point before it lies,
// how nearly the street runs along the line there (the cosine of the angle), the street's class, how far either way along
// the street counts as on the crossing. Returns how many.
int traffic_tool_rails(const Traffic& t, double* out, int cap) {
    int n = 0;
    for (int i = 0; i < t.npaths; i++) for (int k = 0; k < t.paths[i].nrail && n < cap; k++, n++) {
        const TPath& p = t.paths[i]; double* o = out + n * 7;
        o[0] = i; o[1] = p.railS[k]; o[2] = p.railD[k]; o[3] = p.railOff[k]; o[4] = p.railCos[k]; o[5] = p.kind; o[6] = p.railZ[k];
    }
    return n;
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
// For the tools and the tests: where vehicles wait for our trains. Each place a street's own line crosses the middle of our tracks at their level, both ways: out, ten figures each: 0 the street, 1 the
// way (1, -1), 2 how far along the street that place is, 3 where along our line, 4 what it waits at (1 a gated crossing, 2 one without gates, 0 nothing: it drives across whatever comes), 5 which
// (sc.cross; -1), 6 how far short of the place the front of the first vehicle stands (negative: it has crossed), 7 how near the nearest of our tracks' middles any of 14 m of vehicles standing there
// comes (0: on it), 8 how nearly the street runs along the line there (1: along it), 9 the street's class. Returns how many
int traffic_tool_waits(const World& w, const Traffic& t, double* out, int cap) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; int n = 0;
    for (int i = 0; i < t.npaths; i++) {
        const TPath& p = t.paths[i]; const float* q = sc.ppts + p.first * 3; double l0 = 0; bool have = false;
        for (int k = 0; k < p.n; k++) {
            double s1, l1; route_locate(rd, q[k * 3], q[k * 3 + 1], s1, l1); const int a = p.first + k - 1, b = p.first + k;
            if (have && s1 > 30 && s1 < route_length(rd) - 30) {
                const double sm = (t.s[a] + s1) * 0.5, mid = route_left(rd, sm) * 0.5;
                if ((l0 - mid) * (l1 - mid) <= 0 && l0 != l1 && m_abs(t.s[a] - s1) < 40 && m_abs(l0 - l1) < 40) {
                    const double u = m_clamp((l0 - mid) / (l0 - l1), 0, 1), d = t.cum[a] + (t.cum[b] - t.cum[a]) * u, sx = t.s[a] + (s1 - t.s[a]) * u, y = t.h[a] + (t.h[b] - t.h[a]) * u;
                    if (m_abs(y - route_frame(rd, sx).p.y) < 1.5) for (int dir = 1; dir >= -1 && n < cap; dir -= 2) {
                        double* o = out + n++ * 10; o[0] = i; o[1] = dir; o[2] = d; o[3] = sx; o[4] = 0; o[5] = -1; o[6] = o[7] = 0; o[8] = m_abs(s1 - t.s[a]) / m_max((double)(t.cum[b] - t.cum[a]), 1e-6); o[9] = p.kind;
                        double best = 45, stop = 0;                      // how far short of its crossing's middle, as it has it, the front stands
                        for (int c = 0; c < p.ncross; c++) if (m_abs(p.crossD[c] - d) < best) { best = m_abs(p.crossD[c] - d); o[4] = 1; o[5] = p.crossI[c]; stop = (d - p.crossD[c]) * dir + p.gate[c][dir > 0 ? 0 : 1] + 1.5; }
                        if (o[4] == 0) for (int c = 0; c < p.nrail; c++) if (m_abs(p.railD[c] - d) < best) { best = m_abs(p.railD[c] - d); o[4] = 2; stop = (d - p.railD[c]) * dir + p.railZ[c] + 1; }
                        if (o[4] == 0) continue;
                        o[6] = stop; o[7] = 1e9;
                        for (int m = 0; m <= 14; m++) {
                            V3 f; V3 at = path_point(t, sc, p, d - dir * (stop + m), dir, f); at = at + V3{-f.z, 0, f.x} * 1.7; double ss, ll; route_locate(rd, at.x, at.z, ss, ll);
                            const double sb = route_southbound(rd, ss); o[7] = m_min(o[7], ll > sb && ll < 0 ? 0 : m_min(m_abs(ll), m_abs(ll - sb)));
                        }
                    }
                }
            }
            l0 = l1; have = true;
        }
    }
    return n;
}
// where a vehicle is when it is d along its street (car_place), and where it is now (traffic_car)
static V3 car_place(const Traffic& t, const SceneData& sc, const Car& c, double d, V3& fwd) {
    const TPath& p = t.paths[c.path];
    V3 pos = path_point(t, sc, p, d, c.dir, fwd), right = cross(fwd, V3{0, 1, 0});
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
        const double L = 60; V3 f2, P2 = path_point(t, sc, p, d + c.dir * sg * L, c.dir, f2), qa = P2; double w2 = 0;
        if (!world_street_lane(line_route(), qa, f2, hw, &w2) || w2 < 0.6) continue;
        double lo = 0, hi = L;
        for (int it = 0; it < 6; it++) {
            double m = (lo + hi) / 2; V3 fm, qm = path_point(t, sc, p, d + c.dir * sg * m, c.dir, fm); double wm = 0;
            (void)wm; if (world_street_on(line_route(), qm.x, qm.z)) hi = m; else lo = m;
        }
        V3 fe, Pe = path_point(t, sc, p, d + c.dir * sg * hi, c.dir, fe), qe = Pe; double we = 0;
        if (!world_street_lane(line_route(), qe, fe, hw, &we) || dot(fe, fwd) < 0.9) continue;
        double offE = dot(qe - Pe, cross(fe, V3{0, 1, 0})), k = 1 - hi / L;
        k = k * k * (3 - 2 * k);
        return pos + right * (keep + (offE - keep) * k);
    }
    return own;
}
V3 traffic_car(const Traffic& t, const SceneData& sc, int i, V3& fwd) { return car_place(t, sc, t.cars[i], t.cars[i].d, fwd); }
// A tractor and semi-trailer's trailer: where it is drawn (false: vehicle i has none), given the vehicle's place and
// heading as traffic_car gives them. Its kingpin rides on the tractor, and its axles keep to the line the vehicle itself
// took: it points to the kingpin from a place on that line behind it, SEMI_L from the kingpin as nearly as one step finds
// it. (First where the vehicle's middle stood when it was as far back along its street as the axles are behind the
// middle; the line bends between, so that place is nearer the kingpin than the trailer is long: then the place that much
// further back, 3.5 m at most. The place exactly SEMI_L away was tried: at a sharp corner it comes round the corner in a
// rush, and the trailer whipped straight. One step turns the trailer about as fast as the tractor itself turns, and
// leaves its axles within 0.2 m of the line on the streets' bends and 1.3 m at the sharpest corner there is, in Milwaukee.)
// So the trailer is drawn in by the tractor round a bend, its body cutting the inside of the corner a little, and stands
// straight behind the tractor on a straight street, exactly where it stood as part of the one mesh. A real trailer's
// wheels run well inside the tractor's on a sharp corner, and its driver takes the corner wide to allow for it; these
// vehicles keep to their lane, so the trailer's wheels are kept to it too. (A trailer's own motion, dragged after its
// kingpin with its wheels never sliding sideways, was tried first: at that corner its wheels ran 4.4 m inside the lane,
// across the kerb lane where cars stand.) Nothing is carried from step to step: it is the same whatever the frame's
// time, it holds while the vehicle stands, and a vehicle that comes on to its street has its trailer straight behind
// it. Where a street's line turns at a jump (a corner too sharp for path_point to ease) the trailer is held to 75
// degrees from the tractor. It is tilted to the street as the tractor is (the same slope, taken the trailer's way: less
// as it stands across it), or level, for its lamps' glow, which is drawn level on every vehicle.
bool traffic_trailer(const Traffic& t, int i, V3 pos, V3 fwd, bool tilted, Placement& P) {
    const Car& c = t.cars[i];
    if (c.kind != V_SEMI) return false;
    V3 way = fwd;
    if (!TRAFFIC_RIGID) {
        const V3 pin = pos + fwd * SEMI_PIN; const double back = SEMI_L - SEMI_PIN;
        V3 fa, b = pin - car_place(t, *t.sc, c, c.d - c.dir * back, fa); b.y = 0;
        b = pin - car_place(t, *t.sc, c, c.d - c.dir * m_clamp(back + SEMI_L - length(b), back - 1.0, back + 3.5), fa); b.y = 0;
        const double l = length(b);
        if (l > 1) {
            b = b * (1 / l);
            const double cs = dot(fwd, b), sn = fwd.x * b.z - fwd.z * b.x;
            way = cs >= SEMI_COS_MAX ? b : fwd * SEMI_COS_MAX + V3{-fwd.z, 0, fwd.x} * (sn < 0 ? -SEMI_SIN_MAX : SEMI_SIN_MAX);
        }
    }
    const double g = tilted ? traffic_car_slope(t, i) : 0;
    const V3 right = cross(way, V3{0, 1, 0}), tilt = normalize(way + V3{0, g * dot(way, fwd), 0});
    P = Placement{pos + normalize(fwd + V3{0, g, 0}) * SEMI_PIN, right, cross(right, tilt), tilt * -1.0};
    return true;
}
const Mesh& traffic_trailer_mesh(const Traffic& t, bool glow) { return glow ? t.trailerGlow : t.trailer; }
// For the tools: a tractor and semi-trailer put on a street by itself, d along it and going `dir`, in place of the
// street's own traffic (which is taken off it). Returns the vehicle's number.
int traffic_tool_semi(Traffic& t, int path, int dir, double d) {
    const TPath& p = t.paths[path];
    for (int side = 0; side < 2; side++) for (int m = 0; m < p.ncar[side]; m++) { Car& c = t.cars[p.car0[side] + m]; c.on = false; c.u = 2; }
    Car& c = t.cars[p.car0[dir > 0 ? 1 : 0]];
    c.kind = V_SEMI; c.beacon = false; c.u = 0; c.on = true; c.d = d; c.vmax = 10; c.v = c.vmax; c.held = -1; c.wait = 0; c.shove = false;
    return (int)(&c - t.cars);
}
