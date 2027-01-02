// Street traffic: cars run both ways along the through streets, keep their
// distance, and stop for a grade crossing whose protection is working.
#include "sim.h"
#include "line.h"
#include "freight_move.h"
#include "lettering.h"

#include "cnw.h"
#include "far_city.h"

// Vehicles: six colours of sedan, then a pickup, a tractor and semi-trailer, a dump truck, a
// city bus, a police car and a fire engine; and (not yet published) a panel delivery, a walk-in van, a milk van, an ambulance, a tank
// truck and a wrecker, each in several paints. Half-lengths for spacing and for the lamps.
enum { V_PICKUP = 6, V_SEMI, V_DUMP, V_BUS, V_POLICE, V_FIRE, V_PANEL, V_WALKIN, V_MILK, V_AMBULANCE, V_TANK, V_WRECKER, V_KINDS };
static const double V_HALF[V_KINDS] = {2.42, 2.42, 2.42, 2.42, 2.42, 2.42, 2.65, 7.4, 3.5, 5.4, 2.42, 4.3, 2.75, 2.55, 2.06, 3.08, 3.5, 3.0};
static const double V_LAMP_Y[V_KINDS] = {0.70, 0.70, 0.70, 0.70, 0.70, 0.70, 0.80, 1.00, 0.96, 0.95, 0.70, 1.00, 0.848, 0.80, 0.64, 0.74, 0.96, 0.896};      // where the models below have their headlamps: how high,
static const double V_LAMP_X[V_KINDS] = {0.66, 0.66, 0.66, 0.66, 0.66, 0.66, 0.70, 0.875, 0.84, 0.60, 0.66, 0.875, 0.742, 0.64, 0.66, 0.70, 0.84, 0.784};    // and how far each side of the middle
// A tractor and semi-trailer bends at its coupling (after 0.2.64; it was one rigid mesh, and swung round a corner like a
// plank). The trailer is a mesh of its own about its kingpin, which stands on the tractor's coupling plate over its rear
// axle, SEMI_PIN ahead of the vehicle's middle; its axles (the middle of the two) are SEMI_L behind the kingpin. Where
// the trailer points is worked out as it is drawn (traffic_trailer, at the end).
static const double SEMI_PIN = 2.60, SEMI_L = 8.55;
static const double SEMI_COS_MAX = 0.2588, SEMI_SIN_MAX = 0.9659;      // the most it bends: 75 degrees
bool TRAFFIC_RIGID = false;         // for the tools: the trailer drawn straight behind its tractor, as it was up to 0.2.64
struct TPath {
    int first, n; double len; int kind, density; const float* q;      // first: its points' place in Traffic's own lists; q: the points themselves, x, z and 1 on a bridge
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
    // (not yet published) Other tracks beside ours ("other tracks beside ours at a level crossing", below). xtD, xtZ: stretches of the street about a crossing of ours where nobody stands for the
    // tracks as drawn that are not ours: their middle and how far they reach either way. grpLo, grpHi: the ends along the street of a crossing of ours taken with the other tracks that are of one
    // crossing with it; crossG, railG, moveG: which of those each gated crossing, each crossing without gates and each crossing of a track that trains are run on belongs to (-1: none)
    int nxt; double xtD[10]; float xtZ[10]; int ngrp; double grpLo[4], grpHi[4]; signed char crossG[6], railG[4], moveG[12];
    int ctl0, nctl;                                               // its traffic signals and stop signs, in order along it
    int car0[2], ncar[2];                                         // its cars, each way
    double s0, s1;                                                // the stretch of our line it runs beside
    float x0, z0, x1, z1;                                         // the box it lies in
    bool street;                                                  // some of it lies along a street our track lies in (Milwaukee)
    unsigned char livery;                                         // its buses' paint: the company that ran the buses where it lies (0.2.37)
    unsigned char region;                                         // where it lies, for the firms whose vans and trucks run on it (region_of)
};
// (not yet published) paint: which of its kind's paints it wears. A slot may be a milk van's in the morning and a sedan's for the rest of the day: milk is
// then the share of the mornings' vans that come before it (0: never one), and sedan the colour it has otherwise. A milk van on its round: serve, how long
// it has stood at the place it is calling at (-1: the call is made, and it waits for room to pull out); served, the last place it called at (-1: none yet);
// aside, how far it has drawn in to the kerb (0 in its lane, 1 at the kerb, MILK_KERB further out from the middle of the street); yaw, how far its nose
// is turned to the kerb as it draws in or out (sideways over forwards).
struct Car { int path, dir, kind; float u; bool on, beacon, shove; int held; double d, v, vmax, wait; unsigned char paint, sedan; float milk, serve, aside, yaw; int served; };      // shove: the vehicle behind is on the tracks and must get off: move on
const double MILK_KERB = 2.0;
static bool at_kerb(const Car& c) { return c.kind == V_MILK && c.aside >= 0.95f; }      // a milk van standing clear of its lane: what comes up behind goes by it
static bool broad(int kind) { return kind == V_BUS || kind == V_SEMI || kind == V_DUMP || kind == V_TANK || kind == V_WRECKER || kind == V_FIRE; }      // (too wide to go by one)
const int MAX_PAINTS = 64;
struct Traffic {
    int npaths; TPath* paths; float* cum; float* h; float* s;     // s: each point's distance along the line
    float* bend;                                                  // the speed each point of a street can be taken at (m/s; 99: no bend there)
    int ncars; Car* cars; int* order; Mesh mesh[V_KINDS], glow[V_KINDS], beacon[V_KINDS];      // order: each street's cars, each way, sorted along their way
    Mesh trailerGlow;                                             // a semi's tail lamps' glow, about its trailer's kingpin (glow[V_SEMI]: the tractor's lamps alone)
    Mesh painted[MAX_PAINTS], strokes[MAX_PAINTS], bands[MAX_PAINTS], trailers[MAX_PAINTS];      // the kinds that have paints (paint_slot): each one's body in each paint, its name in strokes and in bands, and a semi's trailer
    Mesh bus[6];                                                  // a bus in each company's paint (BL_ below)
    const SceneData* sc; double lastClock; int weekday;
    bool beyond; const SceneData* others[FAR_OTHERS]; V3 eye; SceneTCtl* ctls; float* joined; SceneJunction* corners; int* signals; int nsignals;      // (streets_join) with the streets of the country about the other lines; those lines' scenes; the signals and stop signs along all of them; the points of streets put together of several; the corners of the far city's own streets; the corners with signals that are not the line's own (traffic_junction)
    int nmv, mvLeg[TRAFFIC_MOVES]; double mvA[TRAFFIC_MOVES], mvB[TRAFFIC_MOVES];                 // the trains on the yards' tracks, and the Chicago & North Western's on its own (traffic_moves)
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
// a police car. ASSUMED: black, with white doors and a red lamp on the roof
const Col POLICE_BLACK = rgb(0.08, 0.08, 0.09);
static void police_marks(MeshBuilder& mb) {
    for (int sx = -1; sx <= 1; sx += 2) pane(mb, V3{sx * 0.86, 0.32, -0.36}, V3{sx * 0.86, 0.32, 0.68}, V3{sx * 0.84, 1.00, 0.68}, V3{sx * 0.84, 1.00, -0.36}, 0, 1, 0.12, 0.96, V3{(double)sx, 0, 0}, rgb(0.85, 0.85, 0.82));
    box(mb, V3{-0.10, 1.62, 0.21}, V3{0.10, 1.79, 0.43}, rgb(0.70, 0.08, 0.06));
}
void car_emit(MeshBuilder& mb, V3 o, V3 fwd, int colour, int form) {
    MeshBuilder tmp; const Col paint = colour == CAR_POLICE ? POLICE_BLACK : CAR_COLOURS[colour % 6];
    if (form == 2) car_shape_box(tmp, paint); else if (form == 1) car_shape_plain(tmp, paint); else car_shape(tmp, paint);
    if (colour == CAR_POLICE && form == 0) police_marks(tmp);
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
static double truck_front(MeshBuilder& mb, double z0, double k, Col c, double r, bool open, double board, bool van = false) {      // (van: a body follows the cab at its own width and height: no back wall)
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
        loft(mb, s, 4, 4, band, van ? 1 : 3);
        auto A = [&](int i, int l, double sx) { return sec_at(s, 4, i, l, sx); };
        pane(mb, A(0, 3, -1), A(0, 3, 0), A(1, 3, 0), A(1, 3, -1), 0.06, 0.96, 0.10, 0.90, V3{0, 0.5, -1}); pane(mb, A(0, 3, 0), A(0, 3, 1), A(1, 3, 1), A(1, 3, 0), 0.04, 0.94, 0.10, 0.90, V3{0, 0.5, -1});
        if (!van) pane(mb, A(3, 1, -1), A(3, 1, 1), A(3, 2, 1), A(3, 2, -1), 0.30, 0.70, 0.25, 0.80, V3{0, 0, 1});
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
static void vehicle_build(MeshBuilder& mb, int kind, Col tractor = rgb(0.62, 0.16, 0.10)) {      // (tractor: a semi's tractor in its firm's colour)
    const double hl = V_HALF[kind];
    if (kind < 6 || kind == V_POLICE) {
        car_shape(mb, kind == V_POLICE ? POLICE_BLACK : CAR_COLOURS[kind]); if (kind == V_POLICE) police_marks(mb);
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
        const Col c = tractor;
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

// ---- (not yet published) More kinds for the streets of 1950, each in several paints: two delivery vans, a milk van, an ambulance, a tank truck and a
// wrecker; and paints for the tractor and semi-trailer. Three sorts of paint (the owner, 29 December 2026: no name that is still in use; where a name is
// still in use, "similar to the correct appearance without the trademark"):
//   REAL     a firm that ran such vehicles here about 1950 and is gone: its name plainly lettered, no emblem;
//   AFTER    the colours of the time of a firm whose name is still in use, without its name, slogan or emblem: a plain trade word where the name was;
//   MADE UP  a colour scheme that is no firm's, with a plain trade word.
// No maker's name is on any vehicle. docs/DATA.md, "Delivery vans, milk vans, an ambulance, tank trucks, a wrecker; the trailer trucks' paints", has the
// types, each paint's sources, and what is ASSUMED. ----
// Where a street lies, for whose vans run on it: by its latitude, as the buses' companies are (bus_livery_of).
enum { RG_CHICAGO, RG_SHORE, RG_KENOSHA, RG_RACINE, RG_MILWAUKEE, RG_N };      // Chicago south of Howard Street; Evanston to the state line; Kenosha; Racine; Oak Creek and Milwaukee
static int region_of(const RouteData& rd, double z) {
    const double lat = rd.lat0 - z / 6364052.2 * (180.0 / PI);
    return lat < 42.0195 ? RG_CHICAGO : lat < 42.4919 ? RG_SHORE : lat < 42.66 ? RG_KENOSHA : lat < 42.84 ? RG_RACINE : RG_MILWAUKEE;
}
// A paint: what it is called (for the tools), its words in one or two lines (a the greater), up to five colours whose use is each kind's own, how often it
// is met among its kind in each region (0: never there), and what else it has of its own (mark).
struct Paint { const char* name; const char* a; const char* b; Col c[5]; unsigned char w[RG_N]; int mark; };
enum { MARK_DIAMOND = 1, MARK_MILK = 4 };      // (the diamond: a plain red one, nothing lettered in it)
// A tractor and semi-trailer. Colours: the tractor, the trailer's sides, the band along them, the lettering, the roof. The first is the truck as it was
// (aluminium, a band of the tractor's red, no words): still the commonest.
static const Paint SEMI_PAINTS[] = {
    {"plain aluminium", nullptr, nullptr, {{158, 41, 26, 255}, {184, 186, 189, 255}, {158, 41, 26, 255}, {0, 0, 0, 255}, {184, 186, 189, 255}}, {10, 10, 10, 10, 10}, 0},
    {"REAL: Spector Motor Service", "SPECTOR", "MOTOR SERVICE", {{158, 30, 24, 255}, {184, 186, 189, 255}, {158, 30, 24, 255}, {150, 26, 22, 255}, {184, 186, 189, 255}}, {4, 3, 3, 3, 3}, 0},
    {"REAL: Railway Express Agency", "RAILWAY EXPRESS", "AGENCY", {{26, 62, 36, 255}, {26, 62, 36, 255}, {26, 62, 36, 255}, {222, 186, 62, 255}, {150, 152, 154, 255}}, {2, 2, 1, 1, 2}, MARK_DIAMOND},
    {"AFTER a grocery chain's: red, gold words", "FOOD STORES", "WAREHOUSE DELIVERY", {{150, 26, 22, 255}, {156, 28, 24, 255}, {156, 28, 24, 255}, {222, 184, 84, 255}, {176, 178, 180, 255}}, {3, 3, 2, 2, 3}, 0},
    {"AFTER a meat packer's: yellow, dark words", "MEAT PACKERS", "PROVISIONS", {{28, 36, 70, 255}, {236, 188, 44, 255}, {236, 188, 44, 255}, {22, 24, 40, 255}, {184, 186, 189, 255}}, {3, 2, 1, 1, 2}, 0},
    {"AFTER a van line's: orange, black words", "MOVING AND STORAGE", "LOCAL AND LONG DISTANCE", {{226, 112, 28, 255}, {232, 118, 30, 255}, {232, 118, 30, 255}, {20, 20, 22, 255}, {184, 186, 189, 255}}, {3, 3, 2, 2, 3}, 0},
    {"AFTER a van line's: yellow, green band", "HOUSEHOLD MOVING", "LONG DISTANCE", {{26, 84, 50, 255}, {236, 198, 56, 255}, {26, 84, 50, 255}, {26, 84, 50, 255}, {184, 186, 189, 255}}, {3, 3, 2, 2, 2}, 0},
    {"AFTER a brewery's: cream, brown band (colours ASSUMED)", "LAGER BEER", "BOTTLED AND DRAFT", {{92, 50, 26, 255}, {234, 224, 186, 255}, {92, 50, 26, 255}, {92, 50, 26, 255}, {184, 186, 189, 255}}, {2, 2, 3, 3, 5}, 0},
    {"AFTER a brewery's: white, blue band (colours ASSUMED)", "BEER", "BREWERY DELIVERY", {{26, 50, 132, 255}, {236, 236, 230, 255}, {26, 50, 132, 255}, {26, 50, 132, 255}, {184, 186, 189, 255}}, {2, 2, 3, 3, 5}, 0},
    {"MADE UP: motor freight, aluminium and blue", "MOTOR FREIGHT", "DAILY SERVICE", {{26, 50, 120, 255}, {184, 186, 189, 255}, {26, 50, 120, 255}, {26, 50, 120, 255}, {184, 186, 189, 255}}, {3, 3, 3, 3, 3}, 0},
    {"MADE UP: fast freight, pale green", "FAST FREIGHT", "OVERNIGHT", {{24, 78, 46, 255}, {160, 192, 160, 255}, {24, 78, 46, 255}, {24, 78, 46, 255}, {184, 186, 189, 255}}, {3, 3, 3, 3, 3}, 0}};
// A panel delivery. Colours: the body, -, -, the lettering.
static const Paint PANEL_PAINTS[] = {
    {"plain black", nullptr, nullptr, {{24, 24, 26, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}}, {5, 5, 5, 5, 5}, 0},
    {"plain blue", nullptr, nullptr, {{30, 42, 80, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}}, {3, 3, 3, 3, 3}, 0},
    {"plain grey", nullptr, nullptr, {{118, 120, 116, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}}, {3, 3, 3, 3, 3}, 0},
    {"REAL: Railway Express Agency", "RAILWAY EXPRESS", "AGENCY", {{26, 62, 36, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {222, 186, 62, 255}, {0, 0, 0, 255}}, {6, 6, 6, 6, 6}, MARK_DIAMOND},
    {"REAL: Ed. Schuster & Co.", "SCHUSTER'S", nullptr, {{28, 40, 92, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {232, 222, 184, 255}, {0, 0, 0, 255}}, {0, 0, 0, 0, 6}, 0},
    {"AFTER a department store's: dark green, gold words (colours ASSUMED)", "DEPARTMENT STORE", "DELIVERY", {{18, 50, 34, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {206, 170, 78, 255}, {0, 0, 0, 255}}, {5, 4, 1, 1, 1}, 0},
    {"AFTER a newspaper's: grass green", "NEWSPAPER DELIVERY", nullptr, {{52, 128, 46, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {236, 232, 210, 255}, {0, 0, 0, 255}}, {4, 2, 1, 1, 1}, 0},
    {"MADE UP: laundry, pale blue", "LAUNDRY", "DRY CLEANING", {{150, 178, 196, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {26, 44, 96, 255}, {0, 0, 0, 255}}, {3, 3, 4, 4, 3}, 0},
    {"MADE UP: grocer, maroon", "GROCER", "DELIVERY", {{110, 28, 34, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {232, 222, 184, 255}, {0, 0, 0, 255}}, {3, 3, 4, 4, 3}, 0},
    {"MADE UP: hardware, tan", "HARDWARE", "PAINTS AND TOOLS", {{196, 170, 120, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {70, 40, 22, 255}, {0, 0, 0, 255}}, {2, 2, 3, 3, 2}, 0}};
// A walk-in van. Colours: the body, the roof, -, the lettering.
static const Paint WALKIN_PAINTS[] = {
    {"plain cream", nullptr, nullptr, {{222, 214, 188, 255}, {222, 214, 188, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}}, {5, 5, 5, 5, 5}, 0},
    {"AFTER a house-to-house bakery's: cream, red roof and words (colours ASSUMED)", "BAKERY", "HOUSE TO HOUSE", {{232, 220, 176, 255}, {176, 34, 28, 255}, {0, 0, 0, 255}, {176, 34, 28, 255}, {0, 0, 0, 255}}, {0, 0, 0, 0, 5}, 0},
    {"AFTER a home-route grocer's: brown, yellow words (colours ASSUMED)", "GROCERIES", "HOME DELIVERY", {{78, 46, 26, 255}, {78, 46, 26, 255}, {0, 0, 0, 255}, {230, 198, 100, 255}, {0, 0, 0, 255}}, {5, 5, 2, 2, 3}, 0},
    {"AFTER a bakery's: white, red words", "BREAD", "FRESH DAILY", {{238, 236, 226, 255}, {238, 236, 226, 255}, {0, 0, 0, 255}, {196, 28, 26, 255}, {0, 0, 0, 255}}, {4, 3, 2, 2, 2}, 0},
    {"MADE UP: bakery, white with a blue roof", "BAKERY", "BREAD AND CAKES", {{238, 236, 226, 255}, {60, 92, 150, 255}, {0, 0, 0, 255}, {30, 46, 108, 255}, {0, 0, 0, 255}}, {2, 2, 3, 3, 2}, 0},
    {"MADE UP: laundry, pale green", "LAUNDRY", "CLEANERS", {{176, 204, 176, 255}, {176, 204, 176, 255}, {0, 0, 0, 255}, {24, 78, 46, 255}, {0, 0, 0, 255}}, {3, 3, 3, 3, 3}, 0}};
// A milk van. Colours: the body, the roof, -, the lettering.
static const Paint MILK_PAINTS[] = {
    {"plain cream", nullptr, nullptr, {{232, 224, 196, 255}, {232, 224, 196, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}}, {2, 2, 4, 2, 2}, 0},
    {"REAL: Bowman Dairy Co.", "BOWMAN", "DAIRY COMPANY", {{240, 240, 234, 255}, {240, 240, 234, 255}, {0, 0, 0, 255}, {184, 28, 26, 255}, {0, 0, 0, 255}}, {8, 7, 0, 0, 0}, 0},
    {"REAL: Sidney Wanzer & Sons", "WANZER", "SIDNEY WANZER & SONS", {{234, 226, 196, 255}, {30, 84, 52, 255}, {0, 0, 0, 255}, {30, 84, 52, 255}, {0, 0, 0, 255}}, {4, 1, 0, 0, 0}, 0},
    {"AFTER a farms dairy's: white, blue words (colours ASSUMED)", "DAIRY FARMS", "PASTEURIZED MILK", {{238, 236, 226, 255}, {238, 236, 226, 255}, {0, 0, 0, 255}, {30, 46, 108, 255}, {0, 0, 0, 255}}, {3, 6, 0, 0, 0}, 0},
    {"AFTER a dairy co-operative's: golden yellow, brown words (colours ASSUMED)", "MILK", "DAIRY CO-OPERATIVE", {{232, 184, 66, 255}, {232, 184, 66, 255}, {0, 0, 0, 255}, {84, 44, 22, 255}, {0, 0, 0, 255}}, {0, 0, 0, 0, 6}, 0},
    {"AFTER a town dairy's: white, green words (colours ASSUMED)", "DAIRY", "HOME DELIVERY", {{238, 236, 226, 255}, {238, 236, 226, 255}, {0, 0, 0, 255}, {28, 96, 56, 255}, {0, 0, 0, 255}}, {0, 0, 0, 7, 0}, 0},
    {"AFTER a dairy's: yellow, red words", "MILK", "GRADE A", {{238, 204, 92, 255}, {238, 204, 92, 255}, {0, 0, 0, 255}, {190, 30, 26, 255}, {0, 0, 0, 255}}, {5, 3, 2, 1, 5}, 0},
    {"MADE UP: dairy, white with a red roof", "DAIRY", "MILK AND CREAM", {{240, 240, 234, 255}, {170, 34, 30, 255}, {0, 0, 0, 255}, {170, 34, 30, 255}, {0, 0, 0, 255}}, {1, 1, 4, 2, 2}, 0}};
// An ambulance. Colours: the body, -, -, the lettering. (Both made up: no firm's.)
static const Paint AMBULANCE_PAINTS[] = {
    {"white", "AMBULANCE", nullptr, {{236, 236, 228, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {184, 28, 26, 255}, {0, 0, 0, 255}}, {3, 3, 3, 3, 3}, 0},
    {"grey", "AMBULANCE", nullptr, {{92, 96, 102, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {214, 214, 208, 255}, {0, 0, 0, 255}}, {2, 2, 2, 2, 2}, 0}};
// A tank truck. Colours: the cab, the tank, the stripe along its lower side, the band at its waist where the words are, the lettering. Every oil company
// of 1950 here is a name still in use: eight paints after their colours of the time, each with a trade word where the name was, and two that are no firm's.
static const Paint TANK_PAINTS[] = {
    {"AFTER an oil company's: white, red stripe, blue words", "GASOLINE - MOTOR OILS", nullptr, {{236, 236, 230, 255}, {236, 236, 230, 255}, {190, 28, 24, 255}, {236, 236, 230, 255}, {26, 50, 132, 255}}, {8, 8, 8, 8, 8}, 0},
    {"AFTER an oil company's: green, white band, red words", "GASOLINE", nullptr, {{22, 80, 44, 255}, {22, 80, 44, 255}, {22, 80, 44, 255}, {236, 236, 226, 255}, {190, 28, 24, 255}}, {5, 5, 4, 4, 4}, 0},
    {"AFTER an oil company's: yellow tank, red cab", "GASOLINE", nullptr, {{196, 28, 22, 255}, {242, 198, 34, 255}, {242, 198, 34, 255}, {242, 198, 34, 255}, {196, 28, 22, 255}}, {4, 4, 3, 3, 3}, 0},
    {"AFTER an oil company's: red, white words", "PETROLEUM PRODUCTS", nullptr, {{192, 22, 20, 255}, {192, 22, 20, 255}, {192, 22, 20, 255}, {192, 22, 20, 255}, {240, 240, 234, 255}}, {4, 4, 4, 4, 4}, 0},
    {"AFTER an oil company's: orange, black words", "GASOLINE", nullptr, {{228, 108, 22, 255}, {228, 108, 22, 255}, {20, 20, 22, 255}, {228, 108, 22, 255}, {20, 20, 22, 255}}, {3, 3, 3, 3, 3}, 0},
    {"AFTER an oil company's: white tank, green cab", "MOTOR OILS", nullptr, {{16, 78, 48, 255}, {236, 236, 228, 255}, {16, 78, 48, 255}, {236, 236, 228, 255}, {16, 78, 48, 255}}, {3, 3, 2, 2, 3}, 0},
    {"AFTER an oil company's: dark blue, white words", "FUEL OIL - KEROSENE", nullptr, {{22, 42, 108, 255}, {22, 42, 108, 255}, {22, 42, 108, 255}, {22, 42, 108, 255}, {238, 238, 232, 255}}, {4, 3, 1, 1, 1}, 0},
    {"AFTER an oil company's: red, white band, blue words", "GASOLINE", nullptr, {{200, 26, 22, 255}, {200, 26, 22, 255}, {200, 26, 22, 255}, {238, 238, 232, 255}, {26, 46, 120, 255}}, {1, 1, 4, 4, 6}, 0},
    {"MADE UP: gasoline, aluminium tank and blue cab", "GASOLINE", nullptr, {{28, 44, 96, 255}, {190, 194, 198, 255}, {28, 44, 96, 255}, {190, 194, 198, 255}, {28, 44, 96, 255}}, {2, 2, 3, 3, 2}, 0},
    {"MADE UP: fuel oil, black", "FUEL OIL", nullptr, {{28, 28, 30, 255}, {30, 30, 32, 255}, {30, 30, 32, 255}, {30, 30, 32, 255}, {232, 222, 184, 255}}, {3, 3, 3, 3, 3}, 0},
    {"REAL: Bowman Dairy Co. (milk)", "BOWMAN DAIRY COMPANY", nullptr, {{240, 240, 234, 255}, {204, 208, 212, 255}, {204, 208, 212, 255}, {204, 208, 212, 255}, {184, 28, 26, 255}}, {3, 3, 0, 0, 0}, MARK_MILK},
    {"AFTER a dairy's milk tank: yellow cab, bright tank", "MILK", nullptr, {{238, 204, 92, 255}, {204, 208, 212, 255}, {204, 208, 212, 255}, {204, 208, 212, 255}, {190, 30, 26, 255}}, {1, 1, 2, 2, 3}, MARK_MILK}};
// A wrecker. Colours: the cab and body, the crane, -, the lettering. a: on the doors; b: along the body. (No garage's or station's name: one made up, three
// after the colours of oil companies' service stations.)
static const Paint WRECKER_PAINTS[] = {
    {"MADE UP: blue, yellow words", "GARAGE", "DAY & NIGHT TOWING", {{28, 40, 92, 255}, {28, 40, 92, 255}, {0, 0, 0, 255}, {232, 200, 80, 255}, {0, 0, 0, 255}}, {4, 4, 4, 4, 4}, 0},
    {"AFTER a station's: white, red crane, blue words", "SERVICE", "24 HOUR TOWING", {{236, 236, 230, 255}, {190, 28, 24, 255}, {0, 0, 0, 255}, {26, 50, 132, 255}, {0, 0, 0, 255}}, {3, 3, 3, 3, 3}, 0},
    {"AFTER a station's: green, red crane, white words", "GARAGE", "WRECKER SERVICE", {{22, 80, 44, 255}, {190, 28, 24, 255}, {0, 0, 0, 255}, {236, 236, 226, 255}, {0, 0, 0, 255}}, {2, 2, 2, 2, 2}, 0},
    {"AFTER a station's: red, white words", "TOWING", "24 HOUR SERVICE", {{192, 22, 20, 255}, {192, 22, 20, 255}, {0, 0, 0, 255}, {240, 240, 234, 255}, {0, 0, 0, 255}}, {2, 2, 2, 2, 2}, 0}};
static int text_len(const char* q) { int n = 0; while (q && q[n]) n++; return n; }
static Col tone(Col a, Col b, double t) { return Col{(u8)(a.r + (b.r - a.r) * t + 0.5), (u8)(a.g + (b.g - a.g) * t + 0.5), (u8)(a.b + (b.b - a.b) * t + 0.5), 255}; }
static double text_width(const char* text, double h, double gap) { const double u = h / 6; double W = -gap * u, w; for (const char* q = text; *q; q++) { glyph(*q, w); W += (w + gap) * u; } return W; }
// What a painted vehicle is built into: its body; its words in strokes; the same as bands, one for each line, of the tone that the strokes and the paint
// between them make from far off (as the freight cars' stencilling goes over into pale patches); and a semi's trailer. The words may be left out.
struct Out { MeshBuilder* body; MeshBuilder* strokes; MeshBuilder* bands; MeshBuilder* trailer; };
// A line of words on both sides of a body whose sides stand upright at half-width x: h high (less, if it would be longer than `room`), about the height ym,
// centred on zc along the body.
static void name_line(const Out& o, double x, const char* text, double zc, double ym, double h, double room, Col letter, Col ground, double gap = 1.3) {
    if (!text || !*text) return;
    const double w0 = text_width(text, h, gap); if (w0 > room) h *= room / w0;
    const double W = text_width(text, h, gap) / 2, y0 = ym - h / 2;
    for (int sd = -1; sd <= 1; sd += 2) {
        const double xs = sd * (x + 0.012);
        if (o.strokes) lettering(*o.strokes, sd, xs, text, zc, y0, h, gap, m_max(h * 0.17, 0.02), letter);
        if (o.bands) faceq(*o.bands, V3{xs, y0, zc - W}, V3{xs, y0, zc + W}, V3{xs, y0 + h, zc + W}, V3{xs, y0 + h, zc - W}, tone(ground, letter, 0.36), V3{(double)sd, 0, 0});
    }
}
// a bar of square section from a to b, w across: its four sides
static void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    const V3 t = normalize(b - a); V3 u = cross(t, V3{0, 1, 0}); u = length(u) < 1e-6 ? V3{1, 0, 0} : normalize(u); const V3 v = cross(u, t); const double h = w / 2;
    const V3 q[4] = {u * h + v * h, u * -h + v * h, u * -h + v * -h, u * h + v * -h};
    for (int i = 0; i < 4; i++) faceq(mb, a + q[i], a + q[(i + 1) % 4], b + q[(i + 1) % 4], b + q[i], scale(c, i == 0 ? 1.0 : i == 2 ? 0.7 : 0.85), q[i] + q[(i + 1) % 4]);
}
// a round patch on a side (a wheel's arch, dark, from angle a0 to a1 of a circle about cy, cz; a painted disc)
static void patch(MeshBuilder& mb, int sx, double x, double cy, double cz, double r, double a0, double a1, int n, Col c) {
    const V3 nm = {(double)sx, 0, 0};
    const u32 v = mb.vert(V3{sx * x, cy, cz}, nm, c);
    for (int k = 0; k <= n; k++) { const double a = a0 + (a1 - a0) * k / n; mb.vert(V3{sx * x, cy + r * m_sin(a), cz + r * m_cos(a)}, nm, c); }
    for (int k = 0; k < n; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
}
static void shades(Col body, Col roof, int L, Col* band) {                          // a body's sides in one colour, the strip under its roof and the roof in another
    for (int l = 0; l < L; l++) band[l] = l >= L - 2 ? scale(roof, l == L - 1 ? 1.0 : 0.95) : scale(body, 0.86 + 0.10 * l / (L - 1));
}
static const Col V_RED = {180, 22, 18, 255};
// A panel delivery of about 1948 (the makers' one-ton panels and the express companies' bodies on such a chassis: the size of a Chevrolet 3800, on a
// wheelbase of 131 in here): the trucks' front (truck_front), and behind it a closed body as wide as the cab with its roof a little higher, two doors with a
// window each at the back, the rear mudguards standing out. Its words along the body above the mudguards.
static void panel_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.body;
    const double hl = V_HALF[V_PANEL], k = 1.06, zn = -hl + 0.13 * k; const Col c = p.c[0];
    const double zb = truck_front(mb, zn, k, c, 0.40, false, 0, true);
    static const double B[][9] = {
        {2.72, 0.86, 0.42, 0.88, 1.22, 0.80, 1.72, 0.64, 1.79},      // (the cab's own last section)
        {2.98, 0.88, 0.42, 0.88, 1.22, 0.88, 1.70, 0.68, 1.90},
        {4.72, 0.88, 0.42, 0.88, 1.22, 0.88, 1.70, 0.68, 1.90},
        {5.00, 0.82, 0.46, 0.83, 1.22, 0.82, 1.66, 0.60, 1.80}};
    double b[4][9]; placed(&B[0][0], 4, 9, zn, k, &b[0][0]); const double* s = &b[0][0];
    Col band[4]; mono(c, 4, band);
    loft(mb, s, 4, 4, band, 2);
    auto A = [&](int i, int l, double sx) { return sec_at(s, 4, i, l, sx); };
    pane(mb, A(3, 1, -1), A(3, 1, 0), A(3, 2, 0), A(3, 2, -1), 0.22, 0.88, 0.22, 0.86, V3{0, 0, 1}); pane(mb, A(3, 1, 0), A(3, 1, 1), A(3, 2, 1), A(3, 2, 0), 0.12, 0.78, 0.22, 0.86, V3{0, 0, 1});
    const double ze = zn + 5.00 * k, zr = zn + 3.86 * k, xs = 0.88 * k;
    faceq(mb, V3{-0.012, 0.52, ze + 0.012}, V3{0.012, 0.52, ze + 0.012}, V3{0.012, 1.74, ze + 0.012}, V3{-0.012, 1.74, ze + 0.012}, V_DARK, V3{0, 0, 1});      // where the two doors meet
    for (int sx = -1; sx <= 1; sx += 2) {
        static const double R[] = {-0.64, 0.60, -0.42, 0.90, 0.0, 0.98, 0.42, 0.90, 0.64, 0.60};
        double rr[10]; placed(R, 5, 2, zr, 1.0, rr);
        mudguard(mb, sx, xs - 0.02, xs + 0.075, rr, 5, 0.38, 0.06, c);
        wheel(mb, zr, 0.40, sx, xs + 0.085);
        tail_lamp(mb, sx * 0.72, 0.72, ze + 0.004, 0.05);
        if (p.mark & MARK_DIAMOND) { const double x = sx * (xs + 0.014), zc = zn + 2.19 * k; faceq(mb, V3{x, 0.88, zc - 0.20}, V3{x, 0.68, zc}, V3{x, 0.88, zc + 0.20}, V3{x, 1.08, zc}, V_RED, V3{(double)sx, 0, 0}); }      // a plain red diamond on the doors (the express agency's; nothing lettered in it)
    }
    bumper(mb, 0.90, 0.42, 0.54, hl, 1, V_CHROME);
    box(mb, V3{-0.45, 0.30, zb}, V3{0.45, 0.47, ze - 0.10}, V_DARK);
    const double zc = (zb + 0.10 + ze - 0.30) / 2, room = ze - 0.30 - zb - 0.16;
    name_line(o, xs, p.a, zc, p.b ? 1.50 : 1.40, 0.17, room, p.c[3], band[1]);
    name_line(o, xs, p.b, zc, 1.21, 0.13, room, p.c[3], band[1]);
}
// A walk-in delivery van: the International Metro of 1938-49 (body by the Metropolitan Body Co. of Bridgeport, to Raymond Loewy's design; the KB-1-M's
// longer body, 9 1/2 ft, on a wheelbase of 113 in): one rounded form from a short low nose up over a wide windscreen in two panes to a crowned roof, the
// sides upright and flat, the driver's door just behind the windscreen, the rear wheels half hidden under the sides, two doors at the back.
static void walkin_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.body; const double hl = V_HALF[V_WALKIN];
    static const double B[][11] = {
        {-2.48, 0.74, 0.50, 0.80, 0.86, 0.78, 1.08, 0.68, 1.16, 0.50, 1.18},      // the nose
        {-2.28, 0.90, 0.44, 0.95, 0.90, 0.95, 1.22, 0.88, 1.30, 0.76, 1.33},
        {-2.12, 0.96, 0.42, 0.98, 0.95, 0.98, 1.30, 0.94, 1.37, 0.82, 1.40},      // the foot of the windscreen
        {-1.52, 0.96, 0.42, 0.98, 0.95, 0.98, 1.30, 0.98, 2.10, 0.74, 2.30},      // its head
        {-0.86, 0.96, 0.42, 0.98, 0.95, 0.98, 1.30, 0.98, 2.14, 0.74, 2.38},
        { 2.12, 0.96, 0.42, 0.98, 0.95, 0.98, 1.30, 0.98, 2.14, 0.74, 2.38},
        { 2.47, 0.90, 0.46, 0.92, 0.95, 0.92, 1.30, 0.90, 2.06, 0.66, 2.26}};
    const double* s = &B[0][0];
    Col band[5]; shades(p.c[0], p.c[1], 5, band);
    loft(mb, s, 7, 5, band);
    auto A = [&](int i, int l, double sx) { return sec_at(s, 5, i, l, sx); };
    pane(mb, A(2, 4, -1), A(2, 4, 0), A(3, 4, 0), A(3, 4, -1), 0.05, 0.97, 0.08, 0.92, V3{0, 0.3, -1}); pane(mb, A(2, 4, 0), A(2, 4, 1), A(3, 4, 1), A(3, 4, 0), 0.03, 0.95, 0.08, 0.92, V3{0, 0.3, -1});
    pane(mb, A(6, 2, -1), A(6, 2, 0), A(6, 3, 0), A(6, 3, -1), 0.24, 0.90, 0.30, 0.86, V3{0, 0, 1}); pane(mb, A(6, 2, 0), A(6, 2, 1), A(6, 3, 1), A(6, 3, 0), 0.10, 0.76, 0.30, 0.86, V3{0, 0, 1});
    faceq(mb, V3{-0.012, 0.52, 2.482}, V3{0.012, 0.52, 2.482}, V3{0.012, 2.02, 2.482}, V3{-0.012, 2.02, 2.482}, V_DARK, V3{0, 0, 1});
    for (int g = 0; g < 3; g++) pane(mb, A(0, 0, -1), A(0, 0, 1), A(0, 1, 1), A(0, 1, -1), 0.24, 0.76, 0.10 + 0.30 * g, 0.28 + 0.30 * g, V3{0, 0, -1}, V_CHROME);      // the grille's bars
    for (int sx = -1; sx <= 1; sx += 2) {
        pane(mb, A(2, 2, sx), A(3, 2, sx), A(3, 3, sx), A(2, 3, sx), 0.36, 0.95, 0.10, 0.80, V3{(double)sx, 0, -0.2});      // the pane round the corner, and the door's
        pane(mb, A(3, 2, sx), A(4, 2, sx), A(4, 3, sx), A(3, 3, sx), 0.08, 0.90, 0.10, 0.80, V3{(double)sx, 0, 0});
        faceq(mb, V3{sx * 0.992, 0.46, -0.88}, V3{sx * 0.992, 0.46, -0.855}, V3{sx * 0.992, 2.10, -0.855}, V3{sx * 0.992, 2.10, -0.88}, V_DARK, V3{(double)sx, 0, 0});      // the door's edge, and its step
        faceq(mb, V3{sx * 0.992, 0.42, -1.46}, V3{sx * 0.992, 0.42, -0.88}, V3{sx * 0.992, 0.58, -0.88}, V3{sx * 0.992, 0.58, -1.46}, V_DARK, V3{(double)sx, 0, 0});
        patch(mb, sx, 0.988, 0.42, -1.58, 0.52, 0, PI, 6, V_DARK);                 // the front wheel's arch
        wheel(mb, -1.58, 0.40, sx, 0.995); wheel(mb, 1.25, 0.40, sx, 0.93);
        head_lamp(mb, sx * 0.64, 0.80, -2.486, 0.085); tail_lamp(mb, sx * 0.78, 0.80, 2.474, 0.05);
    }
    bumper(mb, 0.86, 0.40, 0.52, -hl, -1, V_CHROME); bumper(mb, 0.88, 0.42, 0.54, hl, 1, V_CHROME);
    box(mb, V3{-0.50, 0.26, -2.20}, V3{0.50, 0.44, 2.30}, V_DARK);
    const bool brief = p.a && text_len(p.a) <= 6;
    name_line(o, 0.98, p.a, 0.63, p.b ? 1.74 : 1.66, brief ? 0.40 : 0.26, 2.60, p.c[3], band[2]);
    name_line(o, 0.98, p.b, 0.63, 1.36, 0.16, 2.60, p.c[3], band[2]);
}
// A milk van: the Divco Model U of 1937 on (the dairies' stand-up delivery truck, here the insulated milk body, on the wheelbase of 100 3/4 in): a short
// snub bonnet between two round mudguards, an upright windscreen in two panes right across a tall narrow body, a folding door each side at the front, where
// the driver stands, the sides and the back closed, the roof rising from above the windscreen. Its words on the sides.
static void milk_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.body; const double hl = V_HALF[V_MILK];
    static const double B[][11] = {
        {-1.96, 0.40, 0.56, 0.45, 0.90, 0.45, 1.08, 0.40, 1.15, 0.28, 1.18},      // the nose
        {-1.50, 0.46, 0.50, 0.52, 0.92, 0.52, 1.14, 0.46, 1.22, 0.32, 1.25},      // the back of the bonnet
        {-1.46, 0.86, 0.44, 0.89, 1.00, 0.89, 1.26, 0.86, 1.30, 0.74, 1.31},      // the body's front: the foot of the windscreen
        {-1.34, 0.86, 0.44, 0.89, 1.00, 0.89, 1.26, 0.89, 2.02, 0.72, 2.08},      // its head
        {-1.10, 0.87, 0.44, 0.89, 1.00, 0.89, 1.26, 0.89, 2.06, 0.66, 2.24},
        { 1.62, 0.87, 0.44, 0.89, 1.00, 0.89, 1.26, 0.89, 2.06, 0.66, 2.24},
        { 1.93, 0.80, 0.48, 0.83, 1.00, 0.83, 1.26, 0.82, 1.98, 0.58, 2.12}};
    const double* s = &B[0][0];
    Col band[5]; shades(p.c[0], p.c[1], 5, band);
    loft(mb, s, 7, 5, band);
    auto A = [&](int i, int l, double sx) { return sec_at(s, 5, i, l, sx); };
    pane(mb, A(2, 4, -1), A(2, 4, 0), A(3, 4, 0), A(3, 4, -1), 0.06, 0.97, 0.08, 0.93, V3{0, 0.1, -1}); pane(mb, A(2, 4, 0), A(2, 4, 1), A(3, 4, 1), A(3, 4, 0), 0.03, 0.94, 0.08, 0.93, V3{0, 0.1, -1});
    pane(mb, A(6, 2, -1), A(6, 2, 1), A(6, 3, 1), A(6, 3, -1), 0.30, 0.70, 0.32, 0.82, V3{0, 0, 1});
    for (int g = 0; g < 4; g++) pane(mb, A(0, 0, -1), A(0, 0, 1), A(0, 1, 1), A(0, 1, -1), 0.14 + 0.195 * g, 0.275 + 0.195 * g, 0.08, 0.96, V3{0, 0, -1}, V_CHROME);      // the grille's upright bars
    for (int sx = -1; sx <= 1; sx += 2) {
        pane(mb, A(3, 2, sx), A(4, 2, sx), A(4, 3, sx), A(3, 3, sx), 0.15, 1.0, 0.12, 0.84, V3{(double)sx, 0, 0});      // the door's window
        pane(mb, A(4, 2, sx), A(5, 2, sx), A(5, 3, sx), A(4, 3, sx), 0.0, 0.19, 0.12, 0.84, V3{(double)sx, 0, 0});
        faceq(mb, V3{sx * 0.902, 0.48, -0.555}, V3{sx * 0.902, 0.48, -0.53}, V3{sx * 0.902, 2.02, -0.53}, V3{sx * 0.902, 2.02, -0.555}, V_DARK, V3{(double)sx, 0, 0});      // the door's edge
        static const double F[] = {-1.99, 0.80, -1.72, 0.90, -1.28, 0.88, -1.02, 0.64}, R[] = {0.62, 0.62, 0.84, 0.86, 1.44, 0.86, 1.66, 0.62};
        mudguard(mb, sx, 0.44, 0.95, F, 4, 0.36, 0.10, p.c[0]); mudguard(mb, sx, 0.86, 0.96, R, 4, 0.40, 0.06, p.c[0]);
        wheel(mb, -1.42, 0.39, sx, 0.97); wheel(mb, 1.14, 0.39, sx, 0.975);
        head_lamp(mb, sx * 0.66, 0.64, -1.996, 0.075); tail_lamp(mb, sx * 0.70, 0.74, 1.936, 0.05);
    }
    bumper(mb, 0.90, 0.40, 0.52, -hl, -1, V_CHROME); bumper(mb, 0.86, 0.42, 0.54, hl - 0.03, 1, V_CHROME);
    box(mb, V3{-0.42, 0.26, -1.85}, V3{0.42, 0.46, 1.80}, V_DARK);
    const bool brief = p.a && text_len(p.a) <= 8;
    name_line(o, 0.89, p.a, 0.56, p.b ? 1.76 : 1.68, brief ? 0.30 : 0.19, 1.95, p.c[3], band[2]);
    name_line(o, 0.89, p.b, 0.56, 1.42, 0.13, 1.95, p.c[3], band[2]);
}
// An ambulance: the long limousine-style car the professional-car builders made on the makers' long chassis (Henney of Freeport, Illinois, on the Packard's
// of 156 in; Superior, Miller, Meteor and others on the Cadillac's): the sedan's front, a high roof carried level to the back and rounded down to a door
// there, three windows a side behind the driver's (pale: frosted), a red lamp and a siren on the roof.
static const V3 BEACON_AT_AMBULANCE = {0, 1.90, -0.32};
static void ambulance_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.body; const double hl = V_HALF[V_AMBULANCE]; const Col c = p.c[0], frost = {150, 158, 164, 255};
    static const double B[][7] = {
        {-2.95, 0.48, 0.46, 0.38, 0.84, 0.26, 0.95},      // the nose, where the grille is
        {-2.66, 0.53, 0.38, 0.53, 0.95, 0.38, 1.09},
        {-1.80, 0.63, 0.36, 0.63, 1.02, 0.49, 1.16},
        {-1.16, 0.88, 0.34, 0.88, 1.05, 0.70, 1.18},      // the cowl
        {-0.70, 0.90, 0.34, 0.89, 1.05, 0.64, 1.68},      // the head of the windscreen
        {-0.10, 0.90, 0.34, 0.89, 1.05, 0.68, 1.80},
        { 2.20, 0.90, 0.34, 0.89, 1.05, 0.68, 1.80},
        { 2.74, 0.86, 0.36, 0.85, 1.05, 0.60, 1.62},      // the head of the back door's window
        { 3.00, 0.74, 0.42, 0.72, 0.96, 0.52, 1.08}};
    const double* s = &B[0][0];
    Col band[3]; mono(c, 3, band);
    loft(mb, s, 9, 3, band);
    auto T = [&](int i, double sx) { return sec_at(s, 3, i, 2, sx); };
    auto L = [&](int i, double sx) { return sec_at(s, 3, i, 1, sx); };
    pane(mb, T(3, -1), T(3, 0), T(4, 0), T(4, -1), 0.07, 0.95, 0.13, 0.87, V3{0, 0.5, -1}); pane(mb, T(3, 0), T(3, 1), T(4, 1), T(4, 0), 0.05, 0.93, 0.13, 0.87, V3{0, 0.5, -1});
    pane(mb, T(8, -1), T(8, 1), T(7, 1), T(7, -1), 0.22, 0.78, 0.20, 0.82, V3{0, 0.5, 1});
    pane(mb, sec_at(s, 3, 0, 0, -1), sec_at(s, 3, 0, 0, 1), L(0, 1), L(0, -1), 0.06, 0.94, 0.10, 0.90, V3{0, 0, -1}, V_CHROME);      // the grille
    for (int sx = -1; sx <= 1; sx += 2) {
        const V3 w = {(double)sx, 0.3, 0};
        pane(mb, L(4, sx), L(5, sx), T(5, sx), T(4, sx), 0.10, 0.96, 0.14, 0.86, w);
        pane(mb, L(5, sx), L(6, sx), T(6, sx), T(5, sx), 0.015, 0.25, 0.14, 0.86, w);
        pane(mb, L(5, sx), L(6, sx), T(6, sx), T(5, sx), 0.30, 0.62, 0.14, 0.86, w, frost); pane(mb, L(5, sx), L(6, sx), T(6, sx), T(5, sx), 0.66, 0.985, 0.14, 0.86, w, frost);
        pane(mb, L(6, sx), L(7, sx), T(7, sx), T(6, sx), 0.06, 0.82, 0.16, 0.84, w, frost);
        static const double F[] = {-2.98, 0.90, -2.10, 0.97, -1.40, 0.84, -0.90, 0.64}, R[] = {1.22, 0.64, 1.58, 0.90, 2.50, 0.88, 3.00, 0.74};
        mudguard(mb, sx, 0.48, 0.97, F, 4, 0.30, 0.10, c); mudguard(mb, sx, 0.52, 0.98, R, 4, 0.30, 0.07, c);
        tyre_wheel(mb, sx * 0.99, -2.05, 0.38, sx, 0.19, V_CHROME); tyre_wheel(mb, sx * 0.995, 1.91, 0.38, sx, 0.19, V_CHROME);
        head_lamp(mb, sx * 0.70, 0.74, -2.986, 0.085); tail_lamp(mb, sx * 0.80, 0.60, 3.006, 0.05);
    }
    bumper(mb, 0.95, 0.38, 0.50, -hl, -1, V_CHROME); bumper(mb, 0.95, 0.38, 0.50, hl, 1, V_CHROME);
    box(mb, V3{-0.09, 1.80, -0.42}, V3{0.09, 1.98, -0.22}, rgb(0.70, 0.08, 0.06));     // the red lamp,
    box(mb, V3{-0.07, 1.78, -0.74}, V3{0.07, 1.92, -0.52}, V_CHROME);                  // and the siren ahead of it
    name_line(o, 0.90, p.a, 0.16, 0.74, 0.17, 1.80, p.c[3], band[0]);
}
// A tank truck: a two-ton truck of 1946-50 with a tank of about 1,300 gallons in three compartments, of the kind the Heil Co. of Milwaukee and others built
// for the oil companies' local deliveries: an oval tank with dished heads, a lid for each compartment on top, a plate along each side over the wheels, a
// cabinet for the faucets and the hose across the back. Its words along the tank's waist. (mark MARK_MILK: a dairy's milk tank, bright metal, one lid.)
static void tank_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.body; const double hl = V_HALF[V_TANK], k = 1.2, zn = -hl + 0.13 * k; const Col cab = p.c[0], tank = p.c[1];
    const double zb = truck_front(mb, zn, k, cab, 0.48, false, 0), z0 = zb + 0.16, z1 = hl - 0.42, ym = 1.64;
    box(mb, V3{-0.50, 0.55, zb}, V3{0.50, 1.08, z1 - 0.20}, V_DARK);                   // the frame and the tank's bearers
    static const double TX[6] = {0.50, 0.90, 0.99, 0.99, 0.90, 0.50}, TY[6] = {1.07, 1.27, 1.46, 1.82, 2.01, 2.21};
    double s[4][13];
    for (int i = 0; i < 4; i++) {
        const double f = i == 0 || i == 3 ? 0.88 : 1.0; s[i][0] = i == 0 ? z0 : i == 1 ? z0 + 0.12 : i == 2 ? z1 - 0.12 : z1;
        for (int l = 0; l < 6; l++) { s[i][1 + 2 * l] = TX[l] * f; s[i][2 + 2 * l] = ym + (TY[l] - ym) * f; }
    }
    const Col band[6] = {scale(tank, 0.78), scale(p.c[2], 0.90), scale(p.c[3], 0.95), scale(tank, 0.98), tank, tank};
    loft(mb, &s[0][0], 4, 6, band);
    faceq(mb, V3{-0.50, 1.07, z0 + 0.12}, V3{0.50, 1.07, z0 + 0.12}, V3{0.50, 1.07, z1 - 0.12}, V3{-0.50, 1.07, z1 - 0.12}, scale(tank, 0.6), V3{0, -1, 0});
    const int lids = p.mark & MARK_MILK ? 1 : 3;
    for (int j = 0; j < lids; j++) {                                                   // the lids: their tops and sides
        const double zc = z0 + (z1 - z0) * (lids == 1 ? 0.5 : 0.2 + 0.3 * j), r = 0.20, y0 = 2.20, y1 = 2.30; const Col lc = scale(tank, 0.88);
        faceq(mb, V3{-r, y1, zc - r}, V3{r, y1, zc - r}, V3{r, y1, zc + r}, V3{-r, y1, zc + r}, lc, V3{0, 1, 0});
        for (int e = -1; e <= 1; e += 2) {
            faceq(mb, V3{-r, y0, zc + e * r}, V3{r, y0, zc + e * r}, V3{r, y1, zc + e * r}, V3{-r, y1, zc + e * r}, scale(lc, 0.8), V3{0, 0, (double)e});
            faceq(mb, V3{e * r, y0, zc - r}, V3{e * r, y0, zc + r}, V3{e * r, y1, zc + r}, V3{e * r, y1, zc - r}, scale(lc, 0.9), V3{(double)e, 0, 0});
        }
    }
    for (int sx = -1; sx <= 1; sx += 2) {
        box(mb, V3{sx * 1.02 - 0.16, 0.99, z0 + 0.05}, V3{sx * 1.02 + 0.16, 1.06, z1}, scale(cab, 0.9));      // the plate along the side
        wheel(mb, 2.02, 0.48, sx, 1.17, 0.50);
        tail_lamp(mb, sx * 0.78, 0.90, hl - 0.056, 0.06);
    }
    box(mb, V3{-0.94, 0.62, z1 - 0.02}, V3{0.94, 1.30, hl - 0.06}, cab);                // the cabinet across the back
    bumper(mb, 0.96, 0.46, 0.58, hl, 1, scale(V_CHROME, 0.7));
    name_line(o, 0.99, p.a, (z0 + z1) / 2, 1.64, 0.25, z1 - z0 - 0.50, p.c[4], band[2]);
}
// A wrecker: a ton-and-a-half truck of 1946-50 with a twin-boom crane of the Ernest Holmes Co. of Chattanooga's kind (its W-35, made from 1931 until the
// 525 replaced it in 1950) on a panel body: a mast behind the cab with the winch at its foot, two booms from the mast's foot up over the back, each with
// its stay and its cable down to the sling that hangs across the tail, the body's sides flat over double wheels. A word on the doors, its service along
// the body.
static void wrecker_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.body; const double hl = V_HALF[V_WRECKER], k = 1.12, zn = -hl + 0.13 * k; const Col c = p.c[0], crane = p.c[1], steel = {58, 58, 60, 255};
    const double zb = truck_front(mb, zn, k, c, 0.44, false, 0), z0 = zb + 0.08, z1 = hl - 0.30, zr = 1.80, xs = 1.04;
    box(mb, V3{-0.48, 0.50, zb}, V3{0.48, 0.80, z1 - 0.10}, V_DARK);                   // the frame
    for (int sx = -1; sx <= 1; sx += 2) {
        box(mb, V3{sx * 0.97 - 0.07, 0.62, z0}, V3{sx * 0.97 + 0.07, 1.30, z1}, c);     // the body's sides, where the tools are kept
        patch(mb, sx, xs + 0.006, 0.44, zr, 0.56, 0.12, PI - 0.12, 6, V_DARK);          // the wheels' arch
        wheel(mb, zr, 0.44, sx, xs + 0.012, 0.46);
        tail_lamp(mb, sx * 0.97, 0.90, z1 + 0.004, 0.055);
        bar(mb, V3{sx * 0.40, 1.00, z0 + 0.52}, V3{sx * 0.34, 2.32, z0 + 0.40}, 0.09, crane);      // the mast,
        bar(mb, V3{sx * 0.30, 1.12, z0 + 0.80}, V3{sx * 0.22, 2.30, hl - 0.10}, 0.09, crane);      // a boom,
        bar(mb, V3{sx * 0.34, 2.30, z0 + 0.40}, V3{sx * 0.22, 2.34, hl - 0.10}, 0.03, steel);      // its stay,
        bar(mb, V3{sx * 0.22, 2.28, hl - 0.07}, V3{sx * 0.22, 0.92, hl - 0.07}, 0.025, steel);     // and its cable down to the sling
    }
    faceq(mb, V3{-0.90, 1.00, z0}, V3{0.90, 1.00, z0}, V3{0.90, 1.00, z1}, V3{-0.90, 1.00, z1}, steel, V3{0, 1, 0});      // the deck between them
    faceq(mb, V3{-0.90, 0.62, z1}, V3{0.90, 0.62, z1}, V3{0.90, 1.00, z1}, V3{-0.90, 1.00, z1}, scale(c, 0.8), V3{0, 0, 1});
    bar(mb, V3{-0.38, 2.32, z0 + 0.40}, V3{0.38, 2.32, z0 + 0.40}, 0.09, crane);        // the mast's head
    box(mb, V3{-0.44, 1.00, z0 + 0.22}, V3{0.44, 1.40, z0 + 0.74}, steel);              // the winch
    box(mb, V3{-0.44, 0.52, hl - 0.13}, V3{0.44, 0.92, hl - 0.05}, rgb(0.10, 0.10, 0.10));      // the sling
    bumper(mb, 0.92, 0.44, 0.56, hl, 1, scale(V_CHROME, 0.7));
    name_line(o, 0.88 * k, p.a, zn + 2.19 * k, 0.86 * k, 0.15, 1.0, p.c[3], scale(c, 0.9));
    name_line(o, xs, p.b, (z0 + z1) / 2, 1.16, 0.19, z1 - z0 - 0.30, p.c[3], scale(c, 0.85));
}
// The semi's trailer: a van of aluminium sheet, its front corners rounded off in plan, a band of the tractor's colour
// along it. Built about its kingpin (the origin; -z forward): z0 is where the vehicle's middle lies in that frame, and the
// figures are the ones it had as part of the one mesh, measured from that middle, so that straight behind its tractor it
// stands exactly where it did. (not yet published) In a paint: its sides, the band and the roof in the paint's colours, its words along the sides above
// the band (the first paint is the plain one, as it was).
static void trailer_build(const Out& o, const Paint& p) {
    MeshBuilder& mb = *o.trailer;
    const Col c = p.c[2], alu = p.c[1], roof = p.c[4];
    const double z0 = SEMI_PIN;
    static const double TW[4][2] = {{-3.30, 0.70}, {-3.04, 0.94}, {-2.66, 1.0}, {7.37, 1.0}};
    static const double TY[5] = {1.18, 2.00, 2.38, 3.54, 3.72}, TX[5] = {1.22, 1.22, 1.22, 1.22, 1.02};
    double s[4][11];
    for (int i = 0; i < 4; i++) { s[i][0] = z0 + TW[i][0]; for (int k = 0; k < 5; k++) { s[i][1 + 2 * k] = TX[k] * TW[i][1]; s[i][2 + 2 * k] = TY[k]; } }
    const Col band[5] = {scale(alu, 0.90), c, scale(alu, 0.90), scale(roof, 0.96), roof};
    loft(mb, &s[0][0], 4, 5, band);
    faceq(mb, V3{-1.20, 1.18, z0 - 2.66}, V3{1.20, 1.18, z0 - 2.66}, V3{1.20, 1.18, z0 + 7.37}, V3{-1.20, 1.18, z0 + 7.37}, V_DARK, V3{0, -1, 0});      // its floor, from below
    faceq(mb, V3{-0.015, 1.24, z0 + 7.384}, V3{0.015, 1.24, z0 + 7.384}, V3{0.015, 3.50, z0 + 7.384}, V3{-0.015, 3.50, z0 + 7.384}, V_DARK, V3{0, 0, 1});     // where the two doors meet
    box(mb, V3{-0.50, 0.80, z0 + 4.60}, V3{0.50, 1.18, z0 + 7.30}, V_DARK);         // the frame over its wheels
    box(mb, V3{-1.10, 0.62, z0 + 7.32}, V3{1.10, 0.74, z0 + 7.40}, V_DARK);         // the bar across its back
    for (int sx = -1; sx <= 1; sx += 2) {
        box(mb, V3{sx * 0.80 - 0.05, 0.18, z0 - 1.45}, V3{sx * 0.80 + 0.05, 1.18, z0 - 1.33}, V_DARK);      // the legs it stands on when uncoupled
        wheel(mb, z0 + 5.40, 0.50, sx, 1.20, 0.50); wheel(mb, z0 + 6.50, 0.50, sx, 1.20, 0.50);
        tail_lamp(mb, sx * 1.04, 1.34, z0 + 7.374, 0.06);
        if (p.mark & MARK_DIAMOND) { const double x = sx * 1.234, zc = z0 - 1.75; faceq(mb, V3{x, 2.96, zc - 0.50}, V3{x, 2.46, zc}, V3{x, 2.96, zc + 0.50}, V3{x, 3.46, zc}, V_RED, V3{(double)sx, 0, 0}); }
    }
    const double zc = z0 + (p.mark & MARK_DIAMOND ? 3.05 : 2.355), room = p.mark & MARK_DIAMOND ? 7.4 : 8.8;
    name_line(o, 1.22, p.a, zc, p.b ? 3.13 : 2.96, text_len(p.a) <= 9 ? 0.50 : 0.38, room, p.c[3], band[2]);
    name_line(o, 1.22, p.b, zc, 2.60, text_len(p.b) > 20 ? 0.19 : 0.22, room, p.c[3], band[2]);
}
// The kinds that have paints, and each one's.
static const Paint* paints_of(int kind, int& n) {
    switch (kind) {
        case V_SEMI: n = sizeof SEMI_PAINTS / sizeof *SEMI_PAINTS; return SEMI_PAINTS;
        case V_PANEL: n = sizeof PANEL_PAINTS / sizeof *PANEL_PAINTS; return PANEL_PAINTS;
        case V_WALKIN: n = sizeof WALKIN_PAINTS / sizeof *WALKIN_PAINTS; return WALKIN_PAINTS;
        case V_MILK: n = sizeof MILK_PAINTS / sizeof *MILK_PAINTS; return MILK_PAINTS;
        case V_AMBULANCE: n = sizeof AMBULANCE_PAINTS / sizeof *AMBULANCE_PAINTS; return AMBULANCE_PAINTS;
        case V_TANK: n = sizeof TANK_PAINTS / sizeof *TANK_PAINTS; return TANK_PAINTS;
        case V_WRECKER: n = sizeof WRECKER_PAINTS / sizeof *WRECKER_PAINTS; return WRECKER_PAINTS;
    }
    n = 0; return nullptr;
}
static int paint_slot(int kind, int paint) {                                        // where a kind's paint lies among the meshes held (Traffic::painted): -1, a kind with none
    int at = 0, n;
    for (int k = V_SEMI; k < V_KINDS; k++) { paints_of(k, n); if (k == kind) return n ? at + (paint < n ? paint : 0) : -1; at += n; }
    return -1;
}
static_assert(sizeof SEMI_PAINTS / sizeof *SEMI_PAINTS + sizeof PANEL_PAINTS / sizeof *PANEL_PAINTS + sizeof WALKIN_PAINTS / sizeof *WALKIN_PAINTS + sizeof MILK_PAINTS / sizeof *MILK_PAINTS
              + sizeof AMBULANCE_PAINTS / sizeof *AMBULANCE_PAINTS + sizeof TANK_PAINTS / sizeof *TANK_PAINTS + sizeof WRECKER_PAINTS / sizeof *WRECKER_PAINTS <= MAX_PAINTS, "Traffic holds a mesh for each paint");
// which of its paints a vehicle of a kind wears where it runs: by each paint's share there (r: 0 to 1)
static int paint_pick(int kind, int region, double r) {
    int n; const Paint* p = paints_of(kind, n); int sum = 0;
    for (int i = 0; i < n; i++) sum += p[i].w[region];
    double x = r * sum;
    for (int i = 0; i < n; i++) if ((x -= p[i].w[region]) < 0) return i;
    return 0;
}
static void painted_build(int kind, const Paint& p, const Out& o) {
    if (kind == V_SEMI) { vehicle_build(*o.body, V_SEMI, p.c[0]); trailer_build(o, p); }
    else if (kind == V_PANEL) panel_build(o, p);
    else if (kind == V_WALKIN) walkin_build(o, p);
    else if (kind == V_MILK) milk_build(o, p);
    else if (kind == V_AMBULANCE) ambulance_build(o, p);
    else if (kind == V_TANK) tank_build(o, p);
    else if (kind == V_WRECKER) wrecker_build(o, p);
}
// a standing delivery van as part of a larger mesh (a kerb's): at o, facing fwd, a panel delivery or a walk-in van in a paint met where it stands
void van_emit(MeshBuilder& mb, V3 o, V3 fwd, int pick, double z) {
    const int kind = hash2(pick, 311) < 0.6 ? V_PANEL : V_WALKIN, region = region_of(line_route(), z);
    int n; const Paint* p = paints_of(kind, n);
    MeshBuilder tmp; Out out = {&tmp, &tmp, nullptr, nullptr};
    painted_build(kind, p[paint_pick(kind, region, hash2(pick, 312))], out);
    V3 zz = normalize(V3{fwd.x, 0, fwd.z}) * -1.0, x = cross(V3{0, 1, 0}, zz);
    u32 base = (u32)mb.v.n;
    for (int i = 0; i < tmp.v.n; i++) {
        const Vertex& v = tmp.v[i];
        V3 q = o + x * v.p[0] + V3{0, v.p[1], 0} + zz * v.p[2], nm = x * v.n[0] + V3{0, v.n[1], 0} + zz * v.n[2];
        mb.vert(q, nm, Col{v.c[0], v.c[1], v.c[2], 255});       // its lamps are off
    }
    for (int i = 0; i + 2 < tmp.io.n; i += 3) mb.tri(base + tmp.io[i], base + tmp.io[i + 1], base + tmp.io[i + 2]);
    tmp.v.release(); tmp.io.release(); tmp.ib.release();
}
// What a moving vehicle's lamps add after dark: a glow round each headlamp, their light on the
// road ahead, and two red tail lamps. -z is forward. part: 0 all of it; 1 all but the tail lamps (a tractor, whose
// trailer carries them); 2 the tail lamps alone, about the trailer's kingpin.
static Mesh vehicle_glow(int kind, int part = 0) {
    MeshBuilder mb;
    double hl = V_HALF[kind], y = V_LAMP_Y[kind], hw = V_LAMP_X[kind];
    for (int sx = -1; sx <= 1; sx += 2) {      // (gfx.h, halo: each one face, turned to the eye as it is drawn and seen only from before its lamp)
        if (part != 2) halo_cored(mb, V3{sx * hw, y, -hl - 0.02}, HALO_BEAM, V3{0, 0, -1}, 0.42, rgb(1.0, 0.93, 0.70), 0.85, 0.12, rgb(1.0, 0.97, 0.85), 12);
        if (part != 1) halo_cored(mb, V3{sx * (hw + 0.08), y - 0.03, hl + 0.04 + (part == 2 ? SEMI_PIN : 0)}, HALO_BEAM, V3{0, 0, 1}, 0.16, rgb(1.0, 0.10, 0.06), 0.9, 0, Col{}, 8);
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
// the flashing red lamp on a police car or a fire engine, when it is lit: a soft round glow about the origin, the same from
// all round, which is turned to the eye as it is drawn (gfx.h, halo; 0.2.36: two discs fixed facing ahead and astern were seen
// edge-on, a thin red line, from the side). Where the lamp stands on each: BEACON_AT_POLICE and BEACON_AT_FIRE, above.
static Mesh beacon_glow() {
    MeshBuilder mb;
    halo_cored(mb, V3{0, 0, 0}, HALO_BARE, V3{0, 1, 0}, 0.9, rgb(1.0, 0.12, 0.06), 0.75, 0.25, rgb(1.0, 0.12, 0.06), 12);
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
// (not yet published) The kinds that keep their own hours, each as a share of its most (ASSUMED, as the curves above): the delivery vans, tank trucks and
// wreckers of a working day, few after the shops shut and fewer on a Sunday; the milk vans of the morning's rounds, out before it is light and done by noon.
static const float HOURS_WORK[24] = {0.04f, 0.03f, 0.03f, 0.04f, 0.08f, 0.20f, 0.45f, 0.80f, 1.00f, 1.00f, 1.00f, 1.00f, 0.90f, 1.00f, 1.00f, 1.00f, 0.95f, 0.75f, 0.45f, 0.25f, 0.15f, 0.10f, 0.07f, 0.05f};
static const float HOURS_MILK[24] = {0.00f, 0.00f, 0.02f, 0.15f, 0.55f, 0.95f, 1.00f, 1.00f, 0.90f, 0.65f, 0.40f, 0.20f, 0.08f, 0.04f, 0.03f, 0.02f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f, 0.00f};
struct Demand { double all, work, milk; };                                         // at an hour: the traffic's, the working vehicles', the milk vans'
static double by_hour(const float* d, double clock) {
    double h = clock / 3600; h -= 24 * m_floor(h / 24);
    int a = (int)h % 24, b = (a + 1) % 24; double f = h - m_floor(h);
    return d[a] + (d[b] - d[a]) * f;
}
static Demand demands(double clock, int weekday) {
    const double day = weekday == 0 ? 0.15 : weekday == 6 ? 0.75 : 1.0;             // (ASSUMED: a Sunday's and a Saturday's deliveries; no milk round on a Sunday but the few that were)
    return Demand{demand(clock, weekday), by_hour(HOURS_WORK, clock) * day, by_hour(HOURS_MILK, clock) * (weekday == 0 ? 0.2 : 1.0)};
}
// what a slot on a street carries: mostly sedans; trucks, buses on the main streets of town
// (not yet published) The new kinds take their slots from the sedans', after all the others, so that every truck, bus, police car and fire engine there was is
// still the same vehicle in the same slot. Shares ASSUMED, to the registrations of 1950 (a truck to every five cars in the country: with these a little
// under a fifth of a town's main-street traffic is trucks, where it was 13.5 in the hundred): a panel delivery in three slots of a hundred on a town's main
// streets and two on its side streets, a walk-in van in one and a half, a tank truck in one on the main roads, a wrecker in one of two hundred, an ambulance
// in one of three hundred and thirty in town and six hundred and twenty outside (0.3.19: both doubled). milk (if given): the slot is a milk van's on its morning round, by this share of the round, and a sedan's otherwise (0: never):
// one slot in ten of a town's side streets, one in fifty of its main streets.
static int vehicle_kind(const TPath& p, double r, double r2, float* milk = nullptr) {
    bool main = p.kind <= 1, town = p.density > 90;
    double bus = main && town ? 0.07 : 0, semi = main ? (town ? 0.04 : 0.08) : 0.0, dump = 0.025, pickup = town ? 0.07 : 0.18, police = 0.015, fire = 0.002;      // (0.2.7: fire engines on a call were twice as common, in town and out)
    const double panel = town ? (main ? 0.030 : 0.020) : 0.010, walkin = town ? 0.015 : 0.004, tank = main ? 0.010 : 0.003, wrecker = 0.005, ambulance = town ? 0.003 : 0.0016;      // (0.3.19: twice what they were, at the owner's word: none had been seen)
    const double round = p.street ? 0 : main ? (town ? 0.02 : 0.008) : (town ? 0.10 : 0.03);
    if (milk) *milk = 0;
    double x = r;
    if ((x -= fire) < 0) return V_FIRE;
    if ((x -= police) < 0) return V_POLICE;
    if ((x -= bus) < 0) return V_BUS;
    if ((x -= semi) < 0) return V_SEMI;
    if ((x -= dump) < 0) return V_DUMP;
    if ((x -= pickup) < 0) return V_PICKUP;
    if ((x -= panel) < 0) return V_PANEL;
    if ((x -= walkin) < 0) return V_WALKIN;
    if ((x -= tank) < 0) return V_TANK;
    if ((x -= wrecker) < 0) return V_WRECKER;
    if ((x -= ambulance) < 0) return V_AMBULANCE;
    if (milk && x < round) *milk = (float)(0.03 + 0.97 * x / round);               // (the first of them are out for the whole of the round, the last only at its height)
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
int traffic_siren(const Traffic& t, int i) { const Car& c = t.cars[i]; return c.on && c.beacon ? (c.kind == V_FIRE ? 2 : 1) : 0; }      // (an ambulance's is a police car's)
const Mesh* traffic_beacon(const Traffic& t, int i, double clock) {
    const Car& c = t.cars[i];
    if (!c.beacon) return nullptr;
    double ph = clock * 1.6 + c.u * 7; ph -= m_floor(ph);
    return ph < 0.5 ? &t.beacon[c.kind] : nullptr;
}
V3 traffic_beacon_at(const Traffic& t, int i) { return t.cars[i].kind == V_FIRE ? BEACON_AT_FIRE : t.cars[i].kind == V_AMBULANCE ? BEACON_AT_AMBULANCE : BEACON_AT_POLICE; }
void traffic_about(Traffic& t, V3 eye) { t.eye = eye; }
bool traffic_active(const Traffic& t, int i) { return t.cars[i].on; }
// Can vehicle i be within reach of a place? By the box its street lies in, 20 m wider for the lanes: false only when it cannot be. (Until 0.3.4 each frame worked out where every vehicle of the
// whole line was, some six thousand in the afternoon, to draw the hundred about the eye.)
bool traffic_car_near(const Traffic& t, int i, V3 at, double reach) {
    const TPath& p = t.paths[t.cars[i].path]; const double x = m_max(m_max(p.x0 - at.x, at.x - p.x1), 0.0), z = m_max(m_max(p.z0 - at.z, at.z - p.z1), 0.0), r = reach + 20;
    return x * x + z * z < r * r;
}

// ---- other tracks beside ours at a level crossing (not yet published) ----
// The owner, 29 December 2026: "where there are additional tracks next to us like c&nw there should be at least a cross buck on the other side and cars should stop there rather than park on
// the tracks." A street knew of our own two tracks (its gates, or the 8 m either way of a crossing without gates) and of the tracks that trains are run on (a yard move's, a course of the
// Chicago & North Western's); every other track as drawn was plain street to it. So a vehicle held at our gate stood on the siding or the yard track behind the arm, the next in the queue on
// the track behind that, and at the C&NW's beside ours a car stood between the two railroads where a longer vehicle already waited short of theirs.
// One rule now, for every street and every track as drawn (world_tracks_across: another railroad's, a siding, a yard's; on the ground, at the street's own level):
//  - Each such track the street crosses within XT_REACH of a crossing of ours is a stretch of the street where nobody stands: XT_HALF either way of its middle where the street crosses
//    square, more on the slant, as at a yard track that trains are run on. Two stretches (the crossing's own among them) that leave less between them than the longest vehicle and a
//    metre are one: nobody stands between two tracks unless the whole of a tractor and semi-trailer stands clear there. The queue's rule is as it was (clearOf: nobody starts across
//    unless there is room to stand clear beyond), now over these stretches too.
//  - Tracks whose middles lie within XT_GROUP of the next along the street are one crossing with ours. A vehicle that waits for a train on any track of it (our gates or lights, a train
//    of ours near a crossing without gates, a yard move, a train of the C&NW's) stands a metre short of the first stretch on its side, outside every track, for as long as its front is
//    short of that. One that is among the tracks already goes by the rules there were.
//  - A street that crosses only our own tracks has none of this (tracks_beside finds nothing), and is as it was to the last figure.
// XT_GROUP is the figure of today's manual (MUTCD, 11th edition, section 8A.08: tracks 100 ft or less apart along the highway, between the inside rails, "should be treated as one
// individual grade crossing"), ASSUMED to be the sense of 1950 too. The signs by the same rule: build_crossing (src/world.cpp); the gates' masts clear of such tracks: signal_stand.
const double XT_GROUP = 32.0;      // tracks whose middles lie no further apart than this along a street are one crossing with one another: 100 ft between the nearer rails (the figure of today's manual, docs/DATA.md)
const double XT_HALF = 5.5;        // how much of the street either way from such a track's middle is its crossing where the street crosses square: a yard track's figure (more on the slant, as there)
const double XT_REACH = 150.0;     // how far along the street from the middle of our tracks they are looked for
// (the longest vehicle is the tractor and semi-trailer, V_SEMI: 14.8 m)
struct XTrack { double d; float z, cs, y; int id, piece, kind; };      // where along the street its middle is crossed; half of its crossing along the street; the cosine of the angle; the rails' height; which track (world_tracks_across)
// the tracks as drawn that street p crosses at its own level within XT_REACH along it of d0, in order along the street (not where the street is on a bridge)
static int tracks_about(const RouteData& rd, const Traffic& t, const TPath& p, double d0, XTrack* out, int cap) {
    static V3 P[160]; static double o[6 * 48]; int n = 0; const float* q = p.q; const double a = m_max(0.0, d0 - XT_REACH), b = m_min(p.len, d0 + XT_REACH);
    if (p.n < 2 || b - a < 1) return 0;
    auto at = [&](double d) {
        int lo = 0, hi = p.n - 1; while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= d) lo = m; else hi = m; }
        const double seg = t.cum[p.first + hi] - t.cum[p.first + lo], u = seg > 1e-6 ? m_clamp((d - t.cum[p.first + lo]) / seg, 0, 1) : 0; const float* f = q + lo * 3;
        return V3{f[0] + (f[3] - f[0]) * u, f[2] > 0.5 || f[5] > 0.5 ? 1e6 : t.h[p.first + lo] + (t.h[p.first + hi] - t.h[p.first + lo]) * u, f[1] + (f[4] - f[1]) * u};
    };
    P[n++] = at(a);
    for (int k = 0; k < p.n && n < 158; k++) { const double d = t.cum[p.first + k]; if (d > a + 0.01 && d < b - 0.01) P[n++] = V3{q[k * 3], q[k * 3 + 2] > 0.5 ? 1e6 : (double)t.h[p.first + k], q[k * 3 + 1]}; }
    P[n++] = at(b);
    const int m = world_tracks_across(rd, P, n, 1.5, o, cap < 48 ? cap : 48);
    for (int i = 0; i < m; i++) { const double cs = o[i * 6 + 2]; out[i] = XTrack{a + o[i * 6], (float)((XT_HALF + 1.7 * cs) / m_sqrt(m_max(1 - cs * cs, 0.05))), (float)cs, (float)o[i * 6 + 1], (int)o[i * 6 + 3], (int)o[i * 6 + 4], (int)o[i * 6 + 5]}; }
    return m;
}
// Of those, x[i0..i1] are one crossing with our own tracks, whose middle is at d0: each no further than XT_GROUP along the street from the one before it, going out from there either way
static void tracks_group(const XTrack* x, int n, double d0, int& i0, int& i1) {
    int up = 0; while (up < n && x[up].d < d0) up++;
    i0 = up; i1 = up - 1; double prev = d0;
    for (int i = up; i < n && x[i].d - prev <= XT_GROUP; i++) { i1 = i; prev = x[i].d; }
    prev = d0;
    for (int i = up - 1; i >= 0 && prev - x[i].d <= XT_GROUP; i--) { i0 = i; prev = x[i].d; }
}
// The zones of a street: about each crossing of our own tracks, every other track as drawn that the street crosses on the level within XT_REACH, and what is one crossing with ours
static void tracks_beside(const RouteData& rd, const Traffic& t, TPath& p) {
    p.nxt = 0; p.ngrp = 0;
    for (int k = 0; k < 6; k++) p.crossG[k] = -1;
    for (int k = 0; k < 4; k++) p.railG[k] = -1;
    for (int k = 0; k < 12; k++) p.moveG[k] = -1;
    if (WORLD_XT_OLD) return;
    for (int own = 0; own < p.ncross + p.nrail; own++) {
        const bool gated = own < p.ncross; const int k = gated ? own : own - p.ncross;
        const double d0 = gated ? p.crossD[k] : p.railD[k];
        const double a0 = d0 - (gated ? m_max(8.0, p.gate[k][0] + 0.5) : (double)p.railZ[k]), a1 = d0 + (gated ? m_max(8.0, p.gate[k][1] + 0.5) : (double)p.railZ[k]);      // the crossing's own stretch (traffic_step)
        XTrack x[48]; const int n = tracks_about(rd, t, p, d0, x, 48); int i0, i1; tracks_group(x, n, d0, i0, i1);
        // the other tracks' stretches, in order; those that overlap, or leave less between them than the longest vehicle needs to stand clear (its length and a metre), are one stretch
        double lo[49], hi[49]; int m = 0; double glo = a0, ghi = a1;
        for (int i = 0; i <= n; i++) {
            double l, h;
            if (i < n) { if (x[i].id < 10) continue; l = x[i].d - x[i].z; h = x[i].d + x[i].z; if (i >= i0 && i <= i1) { glo = m_min(glo, l); ghi = m_max(ghi, h); } }
            else { l = a0; h = a1; }                                      // (our own, taken with them)
            int at = m++; for (; at > 0 && lo[at - 1] > l; at--) { lo[at] = lo[at - 1]; hi[at] = hi[at - 1]; }
            lo[at] = l; hi[at] = h;
        }
        if (m < 2) continue;                                              // (no other track about: the street is as it was)
        int q = 0;
        for (int i = 1; i < m; i++) { if (lo[i] - hi[q] < 2 * V_HALF[V_SEMI] + 1) hi[q] = m_max(hi[q], hi[i]); else { q++; lo[q] = lo[i]; hi[q] = hi[i]; } }
        m = q + 1;
        for (int i = 0; i < m; i++) {                                     // what of each lies outside the crossing's own stretch
            const double part[2][2] = {{lo[i], m_min(hi[i], a0)}, {m_max(lo[i], a1), hi[i]}};
            for (const auto& s : part) {
                if (s[1] - s[0] < 0.05) continue;
                bool have = false; for (int o = 0; o < p.nxt && !have; o++) have = m_abs(p.xtD[o] - (s[0] + s[1]) / 2) < 0.5 && m_abs(p.xtZ[o] - (s[1] - s[0]) / 2) < 0.5;
                if (!have && p.nxt < 10) { p.xtD[p.nxt] = (s[0] + s[1]) / 2; p.xtZ[p.nxt++] = (float)((s[1] - s[0]) / 2); }
            }
        }
        if ((glo < a0 - 0.05 || ghi > a1 + 0.05) && p.ngrp < 4) {         // other tracks are of one crossing with it, beyond its own stretch
            // (an end with no other track beyond the crossing's own stretch is no end to wait at: there a vehicle stands where it always did)
            const int g = p.ngrp++; p.grpLo[g] = glo < a0 - 0.05 ? glo : -1e18; p.grpHi[g] = ghi > a1 + 0.05 ? ghi : 1e18; (gated ? p.crossG[k] : p.railG[k]) = (signed char)g;
            for (int o = 0; o < p.nmove; o++) if (p.moveD[o] > glo && p.moveD[o] < ghi) p.moveG[o] = (signed char)g;
        }
    }
}
// ---- the streets its vehicles drive on ----
// For a train, those of the line's scene. For the free camera, which goes where it likes, those of the country about the other lines as well (far_city.h, FAR_OTHER and on: a line's own scene, its houses and streets drawn out of
// its tables), out of the same scenes' lists of streets for traffic (the owner, 31 December 2026, flying over the Ravenswood from the North Shore's line: "theres no car traffic in free caemra mode out along the new
// part"). A street that two of them have is this line's as far as that goes and the other's from there on, and one street: nobody turns up or vanishes where the two lists meet.
struct Street { const float* q; int n, kind, density, c0, nc; };      // its points; its signals and signs: the first of them in Traffic::ctls, and how many
struct StreetPiece { const float* q; int n, kind, density, c0, nc; double from, len; int of; int link[2]; bool done; bool far = false; double half = 6; };      // of: another line's (which of Traffic::others), or -1; far: one of the far city's own streets (its tables have no list for traffic); half: half its roadway's width; from: how far along the whole street of its list it begins; link: the end of another piece that its beginning (0) and its end (1) run on into (twice the piece, and 1 for its end), or -1
const SceneJunction& traffic_junction(const Traffic& t, int i) {
    if (i < t.sc->njunctions) return t.sc->junctions[i];
    i -= t.sc->njunctions; for (const SceneData* o : t.others) if (o) { if (i < o->njunctions) return o->junctions[i]; i -= o->njunctions; } return t.corners[i];
}
int traffic_signals(const Traffic& t, const int** list) { *list = t.signals; return t.nsignals; }
static double step_of(const float* q, int k) { return m_sqrt((q[k * 3 + 3] - q[k * 3]) * (q[k * 3 + 3] - q[k * 3]) + (q[k * 3 + 4] - q[k * 3 + 1]) * (q[k * 3 + 4] - q[k * 3 + 1])); }
static void streets_join(Traffic& t, const World& w, Vec<Street>& out) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route; t.beyond = w.roam; int base[FAR_OTHERS + 1]; base[0] = sc.njunctions;      // base: where the junctions of each other line's scene begin among all of them, and where the corners' do
    for (int k = 0; k < FAR_OTHERS; k++) { const FarCity* F = w.roam ? FAR_CITY[FAR_OTHER + k] : nullptr; t.others[k] = F ? F->scene : nullptr; base[k + 1] = base[k] + (F ? F->scene->njunctions : 0); }
    Vec<StreetPiece> P; Vec<SceneTCtl> ctl; Vec<float> X; int ci = 0;      // X: the points of the far city's own streets, in the form the others have
    for (int i = 0; i < sc.npaths; i++) {
        const ScenePath& p = sc.paths[i]; while (ci < sc.ntctls && sc.tctls[ci].path < i) ci++;
        const int c0 = ci; while (ci < sc.ntctls && sc.tctls[ci].path == i) ci++;
        P.push(StreetPiece{sc.ppts + p.first * 3, p.n, p.kind, p.density, c0, ci - c0, 0, 0, -1, {-1, -1}, false});
    }
    if (w.roam && far_cells()) {
        // The ground out there, 100 m beyond the far city's tiles, in cells of 50 m: which of this line's streets with traffic lie in each (piece), and which streets are drawn there, its own scene's or the far city's (piece -1)
        const double side = TILE_CELLS * rd.gstep, CELL = 50, BY = 7; int a0 = 1 << 30, b0 = 1 << 30, a1 = -1, b1 = -1;
        for (const FarCity* F : FAR_CITY) for (int i = 0; F && i < F->ncells; i++) { const FarCell& c = F->cells[i]; a0 = c.ti < a0 ? c.ti : a0; a1 = c.ti > a1 ? c.ti : a1; b0 = c.tj < b0 ? c.tj : b0; b1 = c.tj > b1 ? c.tj : b1; }
        const double x0 = rd.gx0 + a0 * side - 100, z0 = rd.gz0 + b0 * side - 100; const int gw = (int)(((a1 - a0 + 1) * side + 200) / CELL) + 1, gh = (int)(((b1 - b0 + 1) * side + 200) / CELL) + 1;
        struct Seg { float ax, az, bx, bz; int piece, next; }; Vec<Seg> S; Vec<int> head; head.reserve(gw * gh + 1); head.n = gw * gh; for (int i = 0; i < head.n; i++) head[i] = -1;
        auto lay = [&](double ax, double az, double bx, double bz, int piece) {
            const int i0 = (int)m_floor((m_min(ax, bx) - BY - x0) / CELL), i1 = (int)m_floor((m_max(ax, bx) + BY - x0) / CELL), j0 = (int)m_floor((m_min(az, bz) - BY - z0) / CELL), j1 = (int)m_floor((m_max(az, bz) + BY - z0) / CELL);
            for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < gh; j++) for (int c = i0 < 0 ? 0 : i0; c <= i1 && c < gw; c++) { S.push(Seg{(float)ax, (float)az, (float)bx, (float)bz, piece, head[j * gw + c]}); head[j * gw + c] = S.n - 1; }
        };
        auto drawn = [&](const SceneRoad& r, const float* q) { if (r.kind <= 3 && !(r.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) for (int k = 0; k + 1 < r.n; k++) lay(q[k * 2], q[k * 2 + 1], q[k * 2 + 2], q[k * 2 + 3], -1); };
        for (int i = 0; i < P.n; i++) for (int k = 0; k + 1 < P[i].n; k++) { const float* q = P[i].q + k * 3; lay(q[0], q[1], q[3], q[4], i); }
        for (int r = 0; r < sc.roadSec[sc.nsec]; r++) drawn(sc.roads[r], sc.rpts + sc.roads[r].first * 2);
        for (const FarCity* F : FAR_CITY) for (int i = 0; F && i < F->ncells; i++) for (int r = F->cells[i].road; r < F->cells[i].road + F->cells[i].nroad; r++) { const SceneRoad& R = far_road(*F, r); drawn(R, F->rpts + R.first * 2); }
        // whose street a place on one that runs along (dx, dz) lies on: one of this line's (which), none of them but it is drawn (-1), nobody's (-2: no vehicle drives where no street is seen)
        auto whose = [&](double x, double z, double dx, double dz) {
            const int c = (int)m_floor((x - x0) / CELL), j = (int)m_floor((z - z0) / CELL); int is = -2; if (c < 0 || j < 0 || c >= gw || j >= gh) return is;
            for (int i = head[j * gw + c]; i >= 0; i = S[i].next) {
                const Seg& s = S[i]; if (s.piece < 0 && is == -1) continue;
                const double ex = s.bx - s.ax, ez = s.bz - s.az, l2 = ex * ex + ez * ez; if (l2 < 1e-6) continue;
                const double u = m_clamp(((x - s.ax) * ex + (z - s.az) * ez) / l2, 0, 1), px = s.ax + ex * u - x, pz = s.az + ez * u - z, al = ex * dx + ez * dz;
                if (px * px + pz * pz >= BY * BY || al * al <= 0.81 * l2 * (dx * dx + dz * dz)) continue;
                if (s.piece >= 0) return s.piece;
                is = -1;
            }
            return is;
        };
        Vec<int> on;
        for (int who = 0; who < FAR_OTHERS; who++) if (const SceneData* O = t.others[who]) for (int j = 0, oc = 0; j < O->npaths; j++) {
            const ScenePath& p = O->paths[j]; const float* q = O->ppts + p.first * 3; while (oc < O->ntctls && O->tctls[oc].path < j) oc++;
            const int c0 = oc; while (oc < O->ntctls && O->tctls[oc].path == j) oc++;
            on.n = 0; for (int k = 0; k < p.n; k++) { const float *a = q + (k ? k - 1 : k) * 3, *b = q + (k + 1 < p.n ? k + 1 : k) * 3; on.push(whose(q[k * 3], q[k * 3 + 1], b[0] - a[0], b[1] - a[1])); }
            double at = 0;                                      // how far along it point a lies
            for (int a = 0; a < p.n; a++) {
                if (a) at += step_of(q, a - 1);
                if (on[a] != -1) continue;
                int b = a; double len = 0, run = 0;             // to its last point out there; a stretch of under 30 m on another street does not part it
                for (int k = a + 1; k < p.n && on[k] != -2; k++) { run += step_of(q, k - 1); if (on[k] == -1) { b = k; len = run; } else if (run - len > 30) break; }
                if (len >= 40) {
                    const int me = P.n; P.push(StreetPiece{q + a * 3, b - a + 1, p.kind, p.density, c0, oc - c0, at, len, who, {-1, -1}, false});
                    for (int k = a; k < b; k++) lay(q[k * 3], q[k * 3 + 1], q[k * 3 + 3], q[k * 3 + 4], me);
                    for (int e = 0; e < 2; e++) {               // where it goes on as a street of this line's: with the nearer end of that (two of one list that meet end on their own, as they do on their line)
                        const int k = e ? b + 1 : a - 1; if (k < 0 || k >= p.n || on[k] < 0 || P[on[k]].of == who) continue;
                        const StreetPiece& o = P[on[k]]; const float* v = q + (e ? b : a) * 3; double d[2]; for (int f = 0; f < 2; f++) { const float* g = o.q + (f ? o.n - 1 : 0) * 3; d[f] = m_sqrt((g[0] - v[0]) * (g[0] - v[0]) + (g[1] - v[1]) * (g[1] - v[1])); }
                        const int f = d[1] < d[0]; if (d[f] > 35 || o.link[f] >= 0) continue;
                        P[me].link[e] = on[k] * 2 + f; P[on[k]].link[f] = me * 2 + e;
                    }
                }
                for (; a < b; a++) at += step_of(q, a);         // (go on behind it)
            }
        }
       
        // The far city's own main streets (the two bends', the ground's beyond 650 m of the Ravenswood, the lake shore's): their pieces that none of the others runs along
        const int far0 = P.n; int np = 0; auto main_street = [](const SceneRoad& r) { return r.kind <= 2 && r.n >= 2 && !(r.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK)); };
        for (int pass = 0; pass < 2; pass++) {
            if (pass) X.reserve(np * 3 + 3);
            for (const FarCity* F : FAR_CITY) for (int i = 0; F && !F->scene && i < F->ncells; i++) for (int r = F->cells[i].road; r < F->cells[i].road + F->cells[i].nroad; r++) {
                const SceneRoad& o = far_road(*F, r); if (!main_street(o)) continue; if (!pass) { np += o.n; continue; }
                const float *q = F->rpts + o.first * 2, *m = q + (o.n / 2) * 2; if (whose((m[0] + m[-2]) / 2, (m[1] + m[-1]) / 2, m[0] - m[-2], m[1] - m[-1]) >= 0) continue;
                P.push(StreetPiece{X.d + X.n, o.n, o.kind, 140, 0, 0, 0, 0, -1, {-1, -1}, false, true, o.width / 2}); for (int k = 0; k < o.n; k++) { X.push(q[k * 2]); X.push(q[k * 2 + 1]); X.push(o.flags & ROAD_BRIDGE ? 1.0f : 0.0f); }
            }
        }
        // each runs on at an end into the one that goes on from there most nearly straight (or into another's street that ends within 35 m, in line with it)
        struct End { V3 p, out; }; auto end_of = [&](int e) { const StreetPiece& p = P[e >> 1]; const float *a = p.q + (e & 1 ? p.n - 1 : 0) * 3, *b = p.q + (e & 1 ? p.n - 2 : 1) * 3; return End{V3{a[0], 0, a[1]}, normalize(V3{a[0] - b[0], 0, a[1] - b[1]})}; };
        auto best_of = [&](int e, bool own) {
            const End a = end_of(e); int best = -1; double least = -0.82;
            for (int f = own ? 0 : far0 * 2; f < (own ? far0 : P.n) * 2; f++) {
                if (f >> 1 == e >> 1 || P[f >> 1].link[f & 1] >= 0) continue;
                const float* q = P[f >> 1].q + (f & 1 ? P[f >> 1].n - 1 : 0) * 3; const double x = q[0] - a.p.x, z = q[1] - a.p.z, d2 = x * x + z * z; if (d2 > (own ? 35.0 * 35.0 : 0.7 * 0.7)) continue;
                if (own && m_abs(x * a.out.z - z * a.out.x) > 8) continue;
                const double c = dot(a.out, end_of(f).out); if (c < least) { least = c; best = f; }
            }
            return best;
        };
        for (int pass = 0; pass < 3; pass++) for (int e = far0 * 2; e < P.n * 2; e++) { if (P[e >> 1].link[e & 1] >= 0) continue; const int f = best_of(e, false); if (f >= 0 && best_of(f, false) == e) { P[e >> 1].link[e & 1] = f; P[f >> 1].link[f & 1] = e; } }
        for (int e = far0 * 2; e < P.n * 2; e++) if (P[e >> 1].link[e & 1] < 0) { const int f = best_of(e, true); if (f >= 0) { P[e >> 1].link[e & 1] = f; P[f >> 1].link[f & 1] = e; } }
        S.release(); head.release(); on.release();
    }
    struct Whole { bool far; double half; }; Vec<Whole> wh; int put = 0; for (int i = 0; i < P.n; i++) if (P[i].link[0] >= 0 || P[i].link[1] >= 0 || P[i].far) put += P[i].n;
    t.joined = (float*)el_alloc(sizeof(float) * (usize)(put * 3 + 3)); put = 0;
    for (int i = 0; i < P.n; i++) {
        if (P[i].done) continue;
        int e = i * 2; for (int n = 0; P[e >> 1].link[e & 1] >= 0 && n < P.n; n++) { e = P[e >> 1].link[e & 1] ^ 1; if (e >> 1 == i) break; }      // back to the beginning of the whole
        const bool alone = P[i].link[0] < 0 && P[i].link[1] < 0 && !P[i].far; bool far = false, only = true; double half = 0; const int put0 = put; Street st = {t.joined + put * 3, 0, 9, 0, ctl.n, 0}; double D = 0, full = 0, most = 0;
        for (;;) {
            StreetPiece& p = P[e >> 1]; p.done = true; far = far || p.far; only = only && p.far; half = m_max(half, p.half); const bool back = e & 1; double len = 0; for (int k = 0; k + 1 < p.n; k++) len += step_of(p.q, k);
            if (alone) { st.q = p.q; st.n = p.n; }
            else for (int k = 0; k < p.n; k++) {
                const float* v = p.q + (back ? p.n - 1 - k : k) * 3; float* o = t.joined + put * 3; if (!k && st.n) D += m_sqrt((v[0] - o[-3]) * (v[0] - o[-3]) + (v[1] - o[-2]) * (v[1] - o[-2]));
                o[0] = v[0]; o[1] = v[1]; o[2] = v[2]; put++; st.n++;
            }
            const SceneData& T = p.of < 0 ? sc : *t.others[p.of];
            for (int k = 0; k < p.nc; k++) {
                SceneTCtl c = T.tctls[p.c0 + (back ? p.nc - 1 - k : k)]; const double d = c.d - p.from; if (p.of >= 0 && (d < 0 || d > len)) continue;
                c.path = out.n; c.d = (float)(D + (back ? len - d : d)); if (p.of >= 0) c.junction += base[p.of]; ctl.push(c); st.nc++;
            }
            if (len > most || st.kind == 9) { most = len; st.kind = p.kind; }
            full += len * p.density; D += len;
            e = P[(e ^ 1) >> 1].link[(e ^ 1) & 1]; if (e < 0 || P[e >> 1].done) break;
        }
        st.density = D > 0 ? (int)(full / D + 0.5) : P[i].density; if (alone) st.density = P[i].density;
        if (only && D < 200) { put = put0; continue; }          // (a short length by itself: nobody turns up there)
        out.push(st); wh.push(Whole{far, half});
    }
    // Where two of them cross and one is of the far city's own, which has no signals listed: one there, as the main streets' corners have elsewhere (ASSUMED)
    Vec<SceneJunction> corners; struct More { int street; SceneTCtl c; }; Vec<More> more;
    for (int i = 0; i < out.n; i++) {
        if (!wh[i].far) continue;
        for (int j = 0; j < out.n; j++) {
            if (j == i || (wh[j].far && j < i)) continue;
            const Street &a = out[i], &b = out[j]; double ax0 = 1e18, az0 = 1e18, ax1 = -1e18, az1 = -1e18; for (int k = 0; k < a.n; k++) { ax0 = m_min(ax0, a.q[k * 3]); ax1 = m_max(ax1, a.q[k * 3]); az0 = m_min(az0, a.q[k * 3 + 1]); az1 = m_max(az1, a.q[k * 3 + 1]); }
            double db = 0; for (int m = 0; m + 1 < b.n; m++) {
                const float* v = b.q + m * 3; const double vl = step_of(b.q, m); const bool by = m_max(v[0], v[3]) >= ax0 && m_min(v[0], v[3]) <= ax1 && m_max(v[1], v[4]) >= az0 && m_min(v[1], v[4]) <= az1;
                double da = 0; for (int k = 0; by && k + 1 < a.n; k++) {
                    const float* u = a.q + k * 3; const double ul = step_of(a.q, k), ux = u[3] - u[0], uz = u[4] - u[1], vx = v[3] - v[0], vz = v[4] - v[1], den = ux * vz - uz * vx;
                    if (m_abs(den) > 0.4 * ul * vl && ul > 0.01 && vl > 0.01) {
                        const double s = ((v[0] - u[0]) * vz - (v[1] - u[1]) * vx) / den, r = ((v[0] - u[0]) * uz - (v[1] - u[1]) * ux) / den, x = u[0] + ux * s, z = u[1] + uz * s, sa = da + ul * s, sb = db + vl * r;
                        bool there = s >= 0 && s < 1 && r >= 0 && r < 1 && u[2] < 0.5 && v[2] < 0.5; for (int c = 0; c < a.nc && there; c++) there = m_abs(ctl[a.c0 + c].d - sa) > 25; for (int c = 0; c < b.nc && there; c++) there = m_abs(ctl[b.c0 + c].d - sb) > 25;
                        if (there) {
                            corners.push(SceneJunction{(float)x, (float)z, (float)(ux / ul), (float)(uz / ul), (float)(vx / vl), (float)(vz / vl), (float)wh[i].half, (float)wh[j].half, 2, 0, 0});
                            more.push(More{i, SceneTCtl{i, (float)sa, base[FAR_OTHERS] + corners.n - 1, 0, 2}}); more.push(More{j, SceneTCtl{j, (float)sb, base[FAR_OTHERS] + corners.n - 1, 1, 2}});
                        }
                    }
                    da += ul;
                }
                db += vl;
            }
        }
    }
    t.corners = (SceneJunction*)el_alloc(sizeof(SceneJunction) * (usize)(corners.n + 1)); for (int i = 0; i < corners.n; i++) t.corners[i] = corners[i];
    if (more.n) {                                               // (each street's in order along it)
        Vec<SceneTCtl> all; for (int i = 0; i < out.n; i++) { const int c0 = all.n; auto in = [&](const SceneTCtl& c) { all.push(c); for (int k = all.n - 1; k > c0 && all[k - 1].d > all[k].d; k--) { const SceneTCtl w_ = all[k]; all[k] = all[k - 1]; all[k - 1] = w_; } };
            for (int k = 0; k < out[i].nc; k++) in(ctl[out[i].c0 + k]); for (int k = 0; k < more.n; k++) if (more[k].street == i) in(more[k].c); out[i].c0 = c0; out[i].nc = all.n - c0; }
        ctl.release(); ctl = all;
    }
    t.nsignals = 0; t.signals = (int*)el_alloc(sizeof(int) * (usize)(ctl.n + 1));
    for (int i = 0; i < ctl.n; i++) { const int j = ctl[i].junction; if (ctl[i].kind != 2 || j < sc.njunctions) continue; bool had = false; for (int k = 0; k < t.nsignals && !had; k++) had = t.signals[k] == j; if (!had) t.signals[t.nsignals++] = j; }
    corners.release(); more.release(); wh.release(); X.release();
    t.ctls = (SceneTCtl*)el_alloc(sizeof(SceneTCtl) * (usize)(ctl.n + 1)); for (int i = 0; i < ctl.n; i++) t.ctls[i] = ctl[i];
    P.release(); ctl.release();
}
bool TRAFFIC_OLD_RAILS = false;     // for the tools: the ungated crossings of our tracks as they were found up to 0.2.79 (at the mapped point before each; none where a street crosses at under 53 degrees)
static const double TRAFFIC_RAIL_ALONG = 0.94;      // a street within 20 degrees of the line runs along it: it does not cross the tracks where its mapped line wanders over their middle
bool traffic_beyond(const Traffic& t) { return t.beyond; }
// The streets as they are for this world (streets_join), what crosses them, and a place on them for every vehicle: when the traffic is made, and again when the free camera is set out or put away.
void traffic_streets(Traffic& T, const World& w) {
    Traffic* t = &T; const SceneData& sc = *w.scene; const RouteData& rd = *w.route; Vec<Street> streets;
    if (t->paths) { el_free(t->paths); el_free(t->cum); el_free(t->h); el_free(t->s); el_free(t->bend); el_free(t->cars); el_free(t->order); el_free(t->ctls); el_free(t->joined); el_free(t->corners); el_free(t->signals); }
    t->sc = &sc; t->ncars = 0; t->nmv = 0; streets_join(T, w, streets);
    t->npaths = streets.n;
    t->paths = (TPath*)el_alloc(sizeof(TPath) * (usize)(streets.n + 1)); memset((void*)t->paths, 0, sizeof(TPath) * (usize)(streets.n + 1));
    int total = 0;
    for (int i = 0; i < streets.n; i++) { t->paths[i].first = total; t->paths[i].q = streets[i].q; total += streets[i].n; }
    t->cum = (float*)el_alloc(sizeof(float) * (usize)(total + 1)); t->h = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    t->s = (float*)el_alloc(sizeof(float) * (usize)(total + 1)); t->bend = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    float* lat = (float*)el_alloc(sizeof(float) * (usize)(total + 1));
    for (int i = 0; i < streets.n; i++)
        for (int k = 0; k < streets[i].n; k++) {
            const float* q = streets[i].q + k * 3; double s_, lat_; const int a = t->paths[i].first + k;
            route_locate(rd, q[0], q[1], s_, lat_); t->s[a] = (float)s_; lat[a] = (float)lat_;
        }
    int want = 0;
    for (int i = 0; i < streets.n; i++) {
        TPath& p = t->paths[i];
        p.n = streets[i].n; p.ncross = 0; p.nrail = 0; p.nmove = 0;
        p.kind = streets[i].kind; p.density = streets[i].density;
        const float* q = p.q;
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
        p.region = (unsigned char)region_of(rd, q[(p.n / 2) * 3 + 1]);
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
        tracks_beside(rd, *t, p);
        // The level crossings of another line that is seen from here (sim.h, OtherCross), on the streets about it that the free camera has: each as one of ours, its arms measured along the street from where that crosses between the two tracks
        OtherCross O; for (int j = 0; w.roam && p.ncross < 6 && sim_other_crossing(j, O); j++) {
            if (O.at.x < p.x0 - 20 || O.at.x > p.x1 + 20 || O.at.z < p.z0 - 20 || O.at.z > p.z1 + 20) continue;
            double d = -1; auto lat = [&](int k) { return (q[k * 3] - O.at.x) * O.across.x + (q[k * 3 + 1] - O.at.z) * O.across.z; }; auto on = [&](int k) { return (q[k * 3] - O.at.x) * O.along.x + (q[k * 3 + 1] - O.at.z) * O.along.z; };
            for (int k = 0; k + 1 < p.n && d < 0; k++) { const double a = lat(k), b = lat(k + 1); if (a * b > 0 || a == b) continue; const double u = a / (a - b); if (m_abs(on(k) + (on(k + 1) - on(k)) * u) < 15) d = t->cum[p.first + k] + (t->cum[p.first + k + 1] - t->cum[p.first + k]) * u; }
            if (d < 0) continue;
            const int n = p.ncross++; p.crossD[n] = d; p.crossI[n] = O.index; p.crossG[n] = -1; p.gate[n][0] = p.gate[n][1] = 11;
            for (int k2 = 0; k2 < 2; k2++) {
                const V3 mid = O.gate[k2].o + O.gate[k2].x * (O.len[k2] * 0.5); double gb = 15 * 15, gd = -1;
                for (int k = 0; k + 1 < p.n; k++) {
                    const double ax = q[k * 3], az = q[k * 3 + 1], dx = q[k * 3 + 3] - ax, dz = q[k * 3 + 4] - az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((mid.x - ax) * dx + (mid.z - az) * dz) / l2, 0.0, 1.0) : 0, ex = ax + dx * u - mid.x, ez = az + dz * u - mid.z;
                    if (ex * ex + ez * ez < gb) { gb = ex * ex + ez * ez; gd = t->cum[p.first + k] + (t->cum[p.first + k + 1] - t->cum[p.first + k]) * u; }
                }
                if (gd >= 0) p.gate[n][gd < d ? 0 : 1] = (float)m_clamp(m_abs(d - gd), 5.0, 60.0);
            }
        }
        // its controls
        p.ctl0 = streets[i].c0; p.nctl = streets[i].nc;
        double spacing = p.kind <= 0 ? 45 : p.kind == 1 ? 65 : p.kind == 2 ? 100 : 150;
        want += 2 * ((int)(len / spacing) + 1);
    }
    t->cars = (Car*)el_alloc(sizeof(Car) * (usize)(want + 1));
    for (int i = 0; i < streets.n; i++) {
        TPath& p = t->paths[i];
        double spacing = p.kind <= 0 ? 45 : p.kind == 1 ? 65 : p.kind == 2 ? 100 : 150;
        for (int dir = -1; dir <= 1; dir += 2) {
            int n = (int)(p.len / spacing) + 1, side = dir > 0;
            p.car0[side] = t->ncars; p.ncar[side] = n;
            for (int k = 0; k < n; k++) {
                Car& c = t->cars[t->ncars];
                memset((void*)&c, 0, sizeof(Car));
                c.path = i; c.dir = dir; c.u = (float)hash2(i * 13 + k, dir + 41);
                c.kind = vehicle_kind(p, hash2(i * 7 + k, dir + 5), hash2(i * 3 + k, dir + 9), &c.milk);
                c.sedan = (unsigned char)c.kind; c.served = -1;
                c.paint = (unsigned char)paint_pick(c.kind, p.region, hash2(i * 11 + k, dir + 23));
                if (c.milk > 0) c.paint = (unsigned char)paint_pick(V_MILK, p.region, hash2(i * 11 + k, dir + 23));
                c.beacon = (c.kind == V_FIRE) || (c.kind == V_POLICE && hash2(i, k * 5 + dir) < (p.density > 90 ? 0.35 : 0.17))      // most police cars about their rounds (out of town, half as many on a call as in it); a fire engine is answering a call
                           || (c.kind == V_AMBULANCE && hash2(i, k * 5 + dir) < 0.5);                    // (ASSUMED: half the ambulances met are on a call)
                c.d = p.len * (k + 0.5 * hash2(i + 100, k * 3 + dir)) / n;
                if (dir < 0) c.d = p.len - c.d;                                                           // in order along their way
                double v = c.kind == V_SEMI || c.kind == V_DUMP || c.kind == V_BUS || c.kind == V_TANK || c.kind == V_WRECKER || c.kind == V_WALKIN ? 9.0 : 11.0;
                if (p.kind >= 3) v *= 0.75;
                c.vmax = v + 3 * hash2(i + 300, k + dir * 17); c.v = c.vmax; c.held = -1; c.shove = false;
                t->ncars++;
            }
        }
    }
    t->order = (int*)el_alloc(sizeof(int) * (usize)(t->ncars + 1));
    for (int i = 0; i < t->ncars; i++) t->order[i] = i;
    t->lastClock = -1; el_free(lat); streets.release();
}
Traffic* traffic_create(const World& w) {
    Traffic* t = (Traffic*)el_alloc(sizeof(Traffic));
    memset((void*)t, 0, sizeof(Traffic));
    traffic_streets(*t, w);
    for (int k = 0; k < V_KINDS; k++) {
        int np; const Paint* pp = paints_of(k, np);
        t->mesh[k] = np ? Mesh{} : vehicle_mesh(k); t->glow[k] = vehicle_glow(k, k == V_SEMI ? 1 : 0); t->beacon[k] = k == V_POLICE || k == V_FIRE || k == V_AMBULANCE ? beacon_glow() : Mesh{};
        for (int j = 0; j < np; j++) {                                              // a kind with paints: its body, its words near by and from far off, and a semi's trailer, in each
            MeshBuilder body, strokes, bands, trailer; const int at = paint_slot(k, j);
            painted_build(k, pp[j], Out{&body, &strokes, &bands, &trailer});
            t->painted[at] = body.finish(); t->strokes[at] = strokes.finish(); t->bands[at] = bands.finish(); t->trailers[at] = trailer.finish();
        }
    }
    t->trailerGlow = vehicle_glow(V_SEMI, 2);
    for (int l = 0; l < BL_N; l++) t->bus[l] = bus_mesh(l);
    return t;
}
// set which slots carry a vehicle at this hour: all at once (a new run), or a car leaving at the
// end of its street and coming back on (as time goes by)
// (not yet published) A slot that is a milk van's in the morning is made one here, or a sedan again, as it comes round the end of its street or is set out of
// sight: while the round has it out it is a milk van whatever the street's own traffic is (the round is made on quiet streets too), and for the rest of the
// day the sedan it was.
static bool wanted(const Traffic& t, Car& c, const Demand& hour) {
    const double dem = hour.all;
    if (c.milk > 0) {
        const bool out = c.milk <= hour.milk;
        if (out != (c.kind == V_MILK)) { c.kind = out ? V_MILK : c.sedan; c.served = -1; c.serve = 0; c.aside = 0; c.yaw = 0; }
        if (out) return true;
    }
    double w = dem * share(t.paths[c.path]);
    if (c.kind == V_BUS) w = share(t.paths[c.path]) * (0.45 + 0.55 * dem);      // buses run to their schedules: thinner in the evening and at night, but there
    if (c.kind == V_FIRE) w *= 0.6;
    if (c.kind == V_PANEL || c.kind == V_WALKIN || c.kind == V_TANK) w = share(t.paths[c.path]) * hour.work;      // the working day's
    if (c.kind == V_WRECKER || c.kind == V_AMBULANCE) w = share(t.paths[c.path]) * (0.3 + 0.7 * dem);            // called out at any hour
    return c.u < w;
}
void traffic_moves(Traffic& t, const int* leg, const double* from, const double* to, int n) {
    t.nmv = n > TRAFFIC_MOVES ? TRAFFIC_MOVES : n < 0 ? 0 : n;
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
    const Demand dem = demands(clock, weekday);
    for (int i = 0; i < t.ncars; i++) { Car& c = t.cars[i]; c.on = wanted(t, c, dem); c.v = c.vmax; c.held = -1; c.wait = 0; c.shove = false; c.serve = 0; c.served = -1; c.aside = 0; c.yaw = 0; }
}

bool TRAFFIC_OLD_STOP = false;      // for the tools: the stopping place as it was before 0.2.22 (13 m from the crossing's middle)
void traffic_step(Traffic& t, const Crossing* cr, const double* spans, int nspans, double clock, double trainS, double dt) {
    if (t.lastClock < 0) traffic_reset(t, clock, t.weekday);
    t.lastClock = clock;
    const Demand dem = demands(clock, t.weekday);
    for (int pi = 0; pi < t.npaths; pi++) {
        const TPath& p = t.paths[pi];
        const bool near = !t.beyond ? p.s1 > trainS - 4500 && p.s0 < trainS + 6000 : m_max(m_max(p.x0 - t.eye.x, t.eye.x - p.x1), 0.0) < 2500 && m_max(m_max(p.z0 - t.eye.z, t.eye.z - p.z1), 0.0) < 2500;      // (about the free camera, wherever that is)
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
            int lead = -1, leadAny = -1;                              // (leadAny: with a milk van standing at the kerb, which only a broad vehicle waits behind)
            for (int m = n - 1; m >= 0; m--) {
                int i = o[m];
                Car& c = t.cars[i];
                int front = broad(c.kind) ? leadAny : lead;
                if (c.on) { leadAny = i; if (!at_kerb(c)) lead = i; }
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
                double zc[30], zin[30], zout[30], gin[30]; int nz = 0;
                const int di = c.dir > 0 ? 0 : 1;
                for (int k = 0; k < p.ncross; k++) { zc[nz] = (p.crossD[k] - c.d) * c.dir; gin[nz] = p.gate[k][di]; zin[nz] = m_max(8.0, p.gate[k][di] + 0.5); zout[nz++] = m_max(8.0, p.gate[k][1 - di] + 0.5); }
                for (int k = 0; k < p.nrail; k++) { zc[nz] = (p.railD[k] - c.d) * c.dir; gin[nz] = p.railZ[k]; zin[nz] = p.railZ[k]; zout[nz++] = p.railZ[k]; }
                const int zm0 = nz; bool zcnw[30] = {};
                for (int k = 0; k < p.nmove && nz < 18; k++) if (p.moveFirst[k]) { zc[nz] = (p.moveD[k] - c.d) * c.dir; gin[nz] = p.moveZ[k]; zin[nz] = p.moveZ[k]; zcnw[nz] = p.moveLeg[k] >= CNW_LEG0; zout[nz++] = p.moveZ[k]; }      // (a yard track's crossing: nobody stands on that either)
                // (not yet published) ... nor on any other track as drawn beside a crossing of ours, nor between two tracks that leave the longest vehicle no room to stand clear (tracks_beside); held to as before a track of the C&NW's
                for (int k = 0; k < p.nxt && nz < 30; k++) { zc[nz] = (p.xtD[k] - c.d) * c.dir; gin[nz] = zin[nz] = zout[nz] = p.xtZ[k]; zcnw[nz++] = true; }
                // How far ahead the near end lies of crossing g taken with the other tracks that are of one crossing with it (XT_GROUP): a vehicle that waits for a train on any track of it, ours or
                // another railroad's, and whose front is still short of that end, stands a metre short of it, outside every track of the crossing. (1e9: none, or its front is beyond that end)
                auto outside = [&](int g) { if (g < 0) return 1e9; const double e = ((c.dir > 0 ? p.grpLo[g] : p.grpHi[g]) - c.d) * c.dir; return e > half + 0.3 ? e - 1 - half : 1e9; };
                auto clearOf = [&](double fs) {                      // fs: how far it may go before it must stand; less, if it would stand on a crossing there
                    // (not yet published: before a track of the C&NW's it is held to this for as long as its front is short of the crossing. A
                    // vehicle drawn up at the place this gives, a metre short, is at the very edge of the test above, and with a queue
                    // standing beyond the track, at a gate of ours 6 m further on, it then went on and stood on their track behind it.)
                    // (not yet published: where the street has other tracks' stretches the place found is tried again, until it lies in none: short of one stretch it may lie in the one before)
                    for (int pass = 0; pass < (p.nxt ? 6 : 1); pass++) {
                        const double was = fs;
                        for (int z = 0; z < nz; z++) if ((zcnw[z] ? zc[z] > zin[z] + half + 0.3 : zc[z] > zin[z] + 1 + half) && fs + half > zc[z] - zin[z] && fs - half < zc[z] + zout[z]) fs = m_min(fs, zc[z] - zin[z] - 1 - half);
                        if (fs == was) break;
                    }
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
                    // (not yet published) Where other tracks are of one crossing with ours it stands outside all of them (`outside`). One that is among them already when the lights begin, and
                    // could not stand at the arm clear of every track, goes on over while the arms have not begun to come down (3 s), as one does that is on the tracks; after that it stands at the arm.
                    {   const double out = outside(p.crossG[k]); bool among = false;
                        if (out < 1e8) dist = m_min(dist, out);
                        else if (p.crossG[k] >= 0 && x.gate <= 0.02) for (int z = zm0; z < nz && !among; z++) among = zcnw[z] && dist + half > zc[z] - zin[z] && dist - half < zc[z] + zout[z];
                        if (among) continue; }
                    // (not yet published) ... but not on the Chicago & North Western's track, where that runs through the crossing outside our own tracks
                    // and the arm stands between the two railroads (the Skokie Valley: 19 m from our track, the arm 3 to 5 m short of theirs): then
                    // it stands clear of their track, short of it.
                    for (int pass = 0; pass < (p.nxt ? 6 : 1); pass++) {      // (as clearOf: until it lies in none)
                        const double was = dist;
                        for (int z = zm0; z < nz; z++) if (zcnw[z] && zc[z] > zin[z] + half + 0.3 && dist + half > zc[z] - zin[z] && dist - half < zc[z] + zout[z]) dist = m_min(dist, zc[z] - zin[z] - 1 - half);
                        if (dist == was) break;
                    }
                    double v = m_sqrt(2 * 2.4 * m_max(dist, 0));
                    if (c.v <= v + 1.5) { limit = m_min(limit, v); rails = m_min(rails, v); }     // stop at the line if we still can
                    else if (x.gate > 0.15) hard = true;             // too late for the line, but the gate is coming down: stop short of it anyway
                }
                for (int k = 0; k < p.nrail; k++) {                  // a train near an ungated crossing of our tracks
                    double toTrack = (p.railD[k] - c.d) * c.dir;
                    if (toTrack < p.railZ[k] - 2 || toTrack > 120) continue;
                    bool train = false;
                    for (int j = 0; j < nspans; j++) if (p.railS[k] > spans[j * 2] && p.railS[k] < spans[j * 2 + 1]) train = true;
                    if (train) {
                        double stop = toTrack - (p.railZ[k] + 1) - half;
                        // (not yet published: outside every track that is of one crossing with ours, and on no other track's stretch that it is still short of)
                        if (p.nxt) { stop = m_min(stop, outside(p.railG[k])); for (int pass = 0; pass < 6; pass++) { const double was = stop; for (int z = zm0; z < nz; z++) if (zcnw[z] && zc[z] > zin[z] + half + 0.3 && stop + half > zc[z] - zin[z] && stop - half < zc[z] + zout[z]) stop = m_min(stop, zc[z] - zin[z] - 1 - half); if (stop == was) break; } }
                        double v = m_sqrt(2 * 2.6 * m_max(stop, 0)); limit = m_min(limit, v); rails = m_min(rails, v);
                    }
                }
                for (int k = 0; k < p.nmove && t.nmv; k++) {         // (after 0.2.82) a train on a yard track's crossing, or about to be
                    double toTrack = (p.moveD[k] - c.d) * c.dir;
                    if (toTrack < p.moveZ[k] - 2 || toTrack > 120) continue;
                    bool train = false;
                    for (int j = 0; j < t.nmv; j++) if (t.mvLeg[j] == p.moveLeg[k] && p.moveArc[k] > t.mvA[j] && p.moveArc[k] < t.mvB[j]) train = true;
                    // (not yet published: for a train of the C&NW's it does not wait standing on a crossing of ours that it has still to come to, but before that)
                    if (train) { double stop = toTrack - (p.moveZ[k] + 1) - half; stop = m_min(stop, outside(p.moveG[k])); if (p.moveLeg[k] >= CNW_LEG0 || p.moveG[k] >= 0) stop = clearOf(stop); double v = m_sqrt(2 * 2.6 * m_max(stop, 0)); limit = m_min(limit, v); rails = m_min(rails, v); }      // (not yet published: outside every track of the crossing it is of, `outside`)
                }
                for (int k = 0; k < p.nctl; k++) {                   // the next signal or stop sign
                    const SceneTCtl& tc = t.ctls[p.ctl0 + k];
                    double ahead = (tc.d - c.d) * c.dir;
                    if (ahead < 0) { if (c.held == p.ctl0 + k) c.held = -1; continue; }
                    if (ahead > 90) continue;
                    const SceneJunction& J = traffic_junction(t, tc.junction);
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
                // (not yet published) A milk van on its round keeps a slow pace on a side street and calls at the houses: at places 55 m apart along the
                // street, six in ten of them, it draws in to the kerb over its last 11 m, stands 6 to 16 s while the milkman is at the doors, and pulls
                // out again when there is room behind it. While it stands at the kerb the vehicles behind go by it (a broad one waits). Never within 30 m
                // of a crossing of our tracks or of a yard's (of its gates, or of where a vehicle standing is on it), nor within 30 m of a signal, a stop
                // sign or the street's end, nor on a bridge. After the round's hours it drives home.
                if (c.kind == V_MILK) {
                    const float was = c.aside; bool calling = false;
                    limit = m_min(limit, p.kind >= 2 ? 7.5 : 10.0);
                    if (p.kind >= 2 && !p.street && dem.milk > 0.2) {
                        const double EVERY = 55, END = 30;
                        int k = c.dir > 0 ? (int)m_floor((c.d - 1.2 - END) / EVERY) + 1 : (int)m_floor((c.d + 1.2 - END) / EVERY);
                        if (c.dir > 0 && k < 0) k = 0;
                        for (int tries = 0; tries < 3; tries++, k += c.dir) {
                            const double D = END + EVERY * k, ahead = (D - c.d) * c.dir;
                            if (k < 0 || D > p.len - END || ahead > 45) break;
                            if (k == c.served || hash2(pi * 31 + k, 7) > 0.6) continue;
                            bool clear = true;
                            for (int z = 0; z < nz; z++) if (ahead > zc[z] ? ahead - zc[z] < zout[z] + 30 + half : zc[z] - ahead < zin[z] + 30 + half) clear = false;      // (clear of the crossing's whole length, wherever its gates stand)
                            for (int j = 0; j < p.nctl; j++) if (m_abs(t.ctls[p.ctl0 + j].d - D) < 30) clear = false;
                            { int lo = 0, hi = p.n - 1; while (hi - lo > 1) { int mid = (lo + hi) / 2; if (t.cum[p.first + mid] <= D) lo = mid; else hi = mid; }
                              if (p.q[lo * 3 + 2] > 0.5 || p.q[hi * 3 + 2] > 0.5) clear = false; }
                            if (!clear) continue;
                            calling = true;
                            limit = m_min(limit, m_sqrt(2 * 1.8 * m_max(ahead, 0)));
                            c.aside = (float)m_max((double)c.aside, m_clamp(1 - (ahead - 1.0) / 11.0, 0, 1));      // in to the kerb as it comes up to the place
                            if (ahead < 1.2 && c.v < 0.3) {
                                if (c.serve >= 0) { c.serve += (float)dt; if (c.serve > 6 + 10 * hash2(pi * 17 + k, 3)) c.serve = -1; }
                                if (c.serve < 0) {                                  // the call made: out again, once nothing is coming up close behind or standing beside it
                                    bool room = true;
                                    for (int b = m - 1; b >= 0; b--) {
                                        const Car& f = t.cars[o[b]]; if (!f.on || at_kerb(f)) continue;
                                        const double back = (c.d - f.d) * c.dir - half - V_HALF[f.kind]; if (back < (f.v < 0.5 ? 3.0 : 22.0)) room = false;
                                        break;
                                    }
                                    if (front >= 0 && (t.cars[front].d - c.d) * c.dir - V_HALF[t.cars[front].kind] - half < 3.0) room = false;
                                    if (room) { c.served = k; c.serve = 0; }
                                }
                            }
                            break;
                        }
                    }
                    if (!calling && c.aside > 0) c.aside = (float)m_max(0.0, c.aside - c.v * dt / 10.0);      // back into its lane over 10 m of its way
                    c.yaw = c.v * dt > 1e-3 ? (float)m_clamp((c.aside - was) * MILK_KERB / (c.v * dt), -0.25, 0.25) : 0;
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
    const Car& c = t.cars[i]; const TPath& p = t.paths[c.path];
    out[0] = c.path; out[1] = c.d; out[2] = c.dir; out[3] = p.len; out[4] = p.street; out[5] = c.held; out[6] = -1; out[7] = 0; out[8] = -1; out[9] = -1; out[10] = 1e9; out[11] = -1; out[12] = 1e9; out[13] = p.kind; out[14] = -1; out[15] = 0; out[16] = 1e9; out[17] = V_HALF[c.kind];
    for (int k = 0; k < p.nctl; k++) {
        const SceneTCtl& tc = t.ctls[p.ctl0 + k]; double ahead = (tc.d - c.d) * c.dir;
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
    { const int at = paint_slot(c.kind, c.paint); if (at >= 0) return t.painted[at]; }      // a kind with paints: in its own
    if (c.kind != V_BUS) return t.mesh[c.kind];
    int l = t.paths[c.path].livery;
    if (l == BL_CTA && hash2(i, 1950) < 0.3) l = BL_CSL;                            // ASSUMED: three in ten of Chicago's buses still in the Surface Lines' red
    return t.bus[l];
}
bool traffic_is_bus(const Traffic& t, int i) { return t.cars[i].kind == V_BUS; }
// (not yet published) The words on a vehicle's sides, or on its trailer's: strokes within 70 m of the eye, where a letter is some pixels high; beyond, one
// band for each line (a letter is then under four pixels and its strokes under one: they would only glitter).
const double LETTERING_NEAR = 70;
const Mesh* traffic_lettering(const Traffic& t, int i, double away, bool* trailer) {
    const Car& c = t.cars[i]; const int at = paint_slot(c.kind, c.paint);
    if (trailer) *trailer = c.kind == V_SEMI;
    if (at < 0) return nullptr;
    const Mesh& m = away < LETTERING_NEAR ? t.strokes[at] : t.bands[at];
    return m.id ? &m : nullptr;
}
int traffic_kinds() { return V_KINDS; }
const char* traffic_kind_name(int kind) {
    static const char* NAME[V_KINDS] = {"sedan", "sedan", "sedan", "sedan", "sedan", "sedan", "pickup", "tractor and semi-trailer", "dump truck", "bus", "police car", "fire engine", "panel delivery", "walk-in van", "milk van", "ambulance", "tank truck", "wrecker"};
    return kind >= 0 && kind < V_KINDS ? NAME[kind] : "";
}
int traffic_paints(int kind) { int n; paints_of(kind, n); return n; }
const char* traffic_paint_name(int kind, int paint) { int n; const Paint* p = paints_of(kind, n); return paint >= 0 && paint < n ? p[paint].name : ""; }
long traffic_tool_triangles(const Traffic& t, int kind, int paint, int part) {
    const int at = paint_slot(kind, paint);
    const Mesh& m = at < 0 ? t.mesh[kind] : part == 1 ? t.strokes[at] : part == 2 ? t.bands[at] : part == 3 ? t.trailers[at] : t.painted[at];
    return at < 0 && part ? 0 : (m.nOpaque + m.nBlend) / 3;
}
int traffic_car_kind(const Traffic& t, int i, int* paint) { if (paint) *paint = t.cars[i].paint; return t.cars[i].kind; }
double traffic_kind_half(int kind) { return kind >= 0 && kind < V_KINDS ? V_HALF[kind] : 0; }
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
static V3 path_point(const Traffic& t, const TPath& p, double d, int dir, V3& fwd) {
    d = m_clamp(d, 0.0, p.len);
    int lo = 0, hi = p.n - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (t.cum[p.first + m] <= d) lo = m; else hi = m; }
    const float* q = p.q + lo * 3;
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
    const RouteData& rd = *w.route; int n = 0;
    for (int i = 0; i < t.npaths; i++) {
        const TPath& p = t.paths[i]; const float* q = p.q; double l0 = 0; bool have = false;
        for (int k = 0; k < p.n; k++) {
            double s1, l1; route_locate(rd, q[k * 3], q[k * 3 + 1], s1, l1); const int a = p.first + k - 1, b = p.first + k;
            if (have && s1 > 30 && s1 < route_length(rd) - 30) {
                const double sm = (t.s[a] + s1) * 0.5, mid = route_left(rd, sm) * 0.5;
                if ((l0 - mid) * (l1 - mid) <= 0 && l0 != l1 && m_abs(t.s[a] - s1) < 40 && m_abs(l0 - l1) < 40) {
                    const double u = m_clamp((l0 - mid) / (l0 - l1), 0, 1), d = t.cum[a] + (t.cum[b] - t.cum[a]) * u, sx = t.s[a] + (s1 - t.s[a]) * u, y = t.h[a] + (t.h[b] - t.h[a]) * u;
                    if (m_abs(y - route_frame(rd, sx).p.y) < 1.5) for (int dir = 1; dir >= -1 && n < cap; dir -= 2) {
                        double* o = out + n++ * 10; o[0] = i; o[1] = dir; o[2] = d; o[3] = sx; o[4] = 0; o[5] = -1; o[6] = o[7] = 0; o[8] = m_abs(s1 - t.s[a]) / m_max((double)(t.cum[b] - t.cum[a]), 1e-6); o[9] = p.kind;
                        double best = 45, stop = 0; int grp = -1;        // how far short of its crossing's middle, as it has it, the front stands
                        for (int c = 0; c < p.ncross; c++) if (m_abs(p.crossD[c] - d) < best) { best = m_abs(p.crossD[c] - d); o[4] = 1; o[5] = p.crossI[c]; stop = (d - p.crossD[c]) * dir + p.gate[c][dir > 0 ? 0 : 1] + 1.5; grp = p.crossG[c]; }
                        if (o[4] == 0) for (int c = 0; c < p.nrail; c++) if (m_abs(p.railD[c] - d) < best) { best = m_abs(p.railD[c] - d); o[4] = 2; stop = (d - p.railD[c]) * dir + p.railZ[c] + 1; grp = p.railG[c]; }
                        if (o[4] == 0) continue;
                        // (not yet published) ... outside every track that is of one crossing with ours, and where the longest vehicle stands on no other track's stretch (traffic_step)
                        if (grp >= 0 && m_abs(dir > 0 ? p.grpLo[grp] : p.grpHi[grp]) < 1e17) stop = m_max(stop, (d - (dir > 0 ? p.grpLo[grp] : p.grpHi[grp])) * dir + 1);
                        for (int pass = 0; pass < 6; pass++) { const double was = stop; for (int k = 0; k < p.nxt; k++) { const double zc = (p.xtD[k] - d) * dir; if (-stop > zc - p.xtZ[k] && -stop - 2 * V_HALF[V_SEMI] < zc + p.xtZ[k]) stop = p.xtZ[k] - zc + 1; } if (stop == was) break; }
                        o[6] = stop; o[7] = 1e9;
                        for (int m = 0; m <= 14; m++) {
                            V3 f; V3 at = path_point(t, p, d - dir * (stop + m), dir, f); at = at + V3{-f.z, 0, f.x} * 1.7; double ss, ll; route_locate(rd, at.x, at.z, ss, ll);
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
// For the tools and the tests: the tracks as drawn that a street crosses about the place d0 along it where it crosses our own (a way of traffic_tool_waits: its figures 0 and 2). out, six figures
// each, in order along the street: how far beyond d0 its middle is crossed (negative: before it, going up the street), how much of the street either way is its crossing, how nearly the street runs
// along it (the cosine), which track (0 ours, 1.. the route's others, 10 + its chain a side track), its flags in the table of side tracks (src/scene.h), whether it is of one crossing with ours (1)
int traffic_tool_tracks(const World& w, const Traffic& t, int path, double d0, double* out, int cap) {
    XTrack x[48]; const int n = tracks_about(*w.route, t, t.paths[path], d0, x, 48); int i0, i1, m = 0; tracks_group(x, n, d0, i0, i1);
    for (int i = 0; i < n && m < cap; i++) { double* o = out + m++ * 6; o[0] = x[i].d - d0; o[1] = x[i].z; o[2] = x[i].cs; o[3] = x[i].id; o[4] = x[i].kind; o[5] = i >= i0 && i <= i1; }
    return m;
}
// ... and how near the middle of a side track as drawn `len` metres of vehicles come that stand on that street going `dir` with the first one's front `stop` short of d0 (1e9: none about)
double traffic_tool_clear(const World& w, const Traffic& t, int path, int dir, double d0, double stop, double len) {
    const TPath& p = t.paths[path]; V3 P[40]; int n = 0;
    for (double m = 0; m <= len + 1e-6 && n < 40; m += 1) { V3 f; V3 at = path_point(t, p, d0 - dir * (stop + m), dir, f); P[n++] = at + V3{-f.z, 0, f.x} * 1.7; }
    return world_tracks_clear(*w.route, P, n, 1.5);
}
// where a vehicle is when it is d along its street (car_place), and where it is now (traffic_car)
static V3 car_place(const Traffic& t, const Car& c, double d, V3& fwd) {
    const TPath& p = t.paths[c.path];
    V3 pos = path_point(t, p, d, c.dir, fwd), right = cross(fwd, V3{0, 1, 0});
    const bool wide = c.kind == V_BUS || c.kind == V_SEMI || c.kind == V_TANK || c.kind == V_WRECKER;
    const double keep = wide ? 2.0 : 1.7, hw = wide ? 1.25 : 0.95;
    V3 own = pos + right * (keep + MILK_KERB * c.aside);                           // keep to the right (a milk van at a call: at the kerb)
    if (!p.street) return own;
    // Milwaukee, where the track lies in the street: the street's own lanes, beside the tracks
    V3 q2 = pos; double wgt = 1;
    if (world_street_lane(line_route(), q2, fwd, hw, &wgt)) return own + (q2 - own) * wgt;      // (eased into its lane as it turns into the street)
    if (world_street_on(line_route(), pos.x, pos.z)) return own;         // on it, but crossing it or still turning: its heading eases it in, above
    // Within 60 m of where that street begins or ends straight ahead of it or behind: eased across between its place on
    // an ordinary street and its lane (it jumped there, by as much as the width of both tracks).
    for (int sg = -1; sg <= 1; sg += 2) {
        const double L = 60; V3 f2, P2 = path_point(t, p, d + c.dir * sg * L, c.dir, f2), qa = P2; double w2 = 0;
        if (!world_street_lane(line_route(), qa, f2, hw, &w2) || w2 < 0.6) continue;
        double lo = 0, hi = L;
        for (int it = 0; it < 6; it++) {
            double m = (lo + hi) / 2; V3 fm, qm = path_point(t, p, d + c.dir * sg * m, c.dir, fm); double wm = 0;
            (void)wm; if (world_street_on(line_route(), qm.x, qm.z)) hi = m; else lo = m;
        }
        V3 fe, Pe = path_point(t, p, d + c.dir * sg * hi, c.dir, fe), qe = Pe; double we = 0;
        if (!world_street_lane(line_route(), qe, fe, hw, &we) || dot(fe, fwd) < 0.9) continue;
        double offE = dot(qe - Pe, cross(fe, V3{0, 1, 0})), k = 1 - hi / L;
        k = k * k * (3 - 2 * k);
        return pos + right * (keep + (offE - keep) * k);
    }
    return own;
}
V3 traffic_car(const Traffic& t, const SceneData&, int i, V3& fwd) {
    const Car& c = t.cars[i]; const V3 at = car_place(t, c, c.d, fwd);
    if (c.yaw != 0) fwd = normalize(fwd + cross(fwd, V3{0, 1, 0}) * c.yaw);          // (a milk van drawing in to the kerb or out from it)
    return at;
}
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
        V3 fa, b = pin - car_place(t, c, c.d - c.dir * back, fa); b.y = 0;
        b = pin - car_place(t, c, c.d - c.dir * m_clamp(back + SEMI_L - length(b), back - 1.0, back + 3.5), fa); b.y = 0;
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
const Mesh& traffic_trailer_mesh(const Traffic& t, bool glow, int i) { return glow ? t.trailerGlow : t.trailers[paint_slot(V_SEMI, i >= 0 ? t.cars[i].paint : 0)]; }
// For the tools: a tractor and semi-trailer put on a street by itself, d along it and going `dir`, in place of the
// street's own traffic (which is taken off it). Returns the vehicle's number.
int traffic_tool_semi(Traffic& t, int path, int dir, double d) {
    const TPath& p = t.paths[path];
    for (int side = 0; side < 2; side++) for (int m = 0; m < p.ncar[side]; m++) { Car& c = t.cars[p.car0[side] + m]; c.on = false; c.u = 2; c.milk = 0; }
    Car& c = t.cars[p.car0[dir > 0 ? 1 : 0]];
    c.kind = V_SEMI; c.paint = 0; c.milk = 0; c.beacon = false; c.u = 0; c.on = true; c.d = d; c.vmax = 10; c.v = c.vmax; c.held = -1; c.wait = 0; c.shove = false;
    return (int)(&c - t.cars);
}
// For the tools: a vehicle of a kind in one of its paints set standing d along a street, facing `dir` (clear: the street's own traffic taken off it first; then
// each call takes the next of the street's slots that way). Returns the vehicle's number, or -1 when the street has no slot left.
int traffic_tool_stand(Traffic& t, int path, int dir, double d, int kind, int paint, bool clear) {
    const TPath& p = t.paths[path]; const int side = dir > 0 ? 1 : 0;
    if (clear) for (int sd = 0; sd < 2; sd++) for (int m = 0; m < p.ncar[sd]; m++) { Car& c = t.cars[p.car0[sd] + m]; c.on = false; c.u = 2; c.milk = 0; }
    for (int m = 0; m < p.ncar[side]; m++) {
        Car& c = t.cars[p.car0[side] + m]; if (c.on) continue;
        c.kind = kind; c.sedan = (unsigned char)kind; c.paint = (unsigned char)paint; c.milk = 0; c.aside = 0; c.yaw = 0; c.beacon = kind == V_FIRE || kind == V_POLICE || kind == V_AMBULANCE; c.u = 0; c.on = true; c.d = d; c.vmax = 0; c.v = 0; c.held = -1; c.wait = 0; c.shove = false;
        return (int)(&c - t.cars);
    }
    return -1;
}
