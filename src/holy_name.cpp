// Holy Name Cathedral, State and Superior Streets, Chicago (Patrick C. Keely, 1874-75), as it stood about 1950: a model of its
// own ("model" in its record, data/prominent.json; MODEL_HOLY_NAME). It stands 670 m east of the 'L' at Chicago Avenue.
//
// What the model rests on (docs/DATA.md has the links and what is ESTIMATED and ASSUMED):
//  - The plan and the heights of the roofs are MEASURED on Cook County's lidar surface of 2022 (Illinois State Geological
//    Survey), in the building's own frame (its axis lies 1.28 degrees north of the map's east): the body 25.0 m wide over the
//    aisles and 14.8 m over the nave, the front at 35.2 m west of the record's point, the transept 14.9 m wide and 34.6 m
//    across, the choir's three-sided end 31.6 m east; aisle eaves 11.4 m, nave eaves 18.8 m, the ridges 27.15 m; the tower
//    6.5 m square at the south-west corner; a bay as high as the aisles in each angle west of the transept; the gabled bay
//    at the north-west corner; the stair turret beside the front.
//  - The fronts, the tower's stages, the spire and the windows are from Percy Sloan's photographs of 1913-14 (Newberry Library),
//    read with the measured heights: the tower's cornice 31.3 m, its gables 37.1 m, the pinnacles 38.6 m, the spire's four
//    lucarnes 38.8 to 44.5 m, the cross's head at the 210 ft on record (64 m). That exterior is the rebuilding of 1890-93
//    (stone pinnacles for wood and metal, a new stone clerestory) and stands unchanged today.
//  - The east end is that of 1914-15, when the sanctuary was cut off and moved 15 ft east (the Chicago Architectural
//    Photographing Co.'s photographs of September 1914 in the parish's centennial book of 1949): the three-sided apse with
//    its tall windows, a low sacristy under a lean-to roof round its foot [its extent in 1950 ASSUMED], and a bay as high as
//    the aisles east of each transept arm as west of it [ASSUMED alike on both sides]. The sacristy of 1968-69 and the chapel
//    of that year, which stand there now, are left out.
//  - The air photograph and the photographs of the centennial book (1949) and a view from the south in 1950 (Wikimedia
//    Commons) show the roofs of dark slate with pale ridges, the spire as dark as the roofs (slate; a tinted postcard of 1941
//    has it green), and the stone pale in the sun. The stone is Lemont limestone, cream-yellow when cut; it is drawn a sooted
//    buff [ASSUMED: last cleaned in 1915], its dressed courses a little lighter.
//  - The rectory of 1929 behind the apse (Joseph W. McCarthy; six storeys of Joliet limestone) is drawn in its mass with its
//    windows, from the lidar and a photograph of today: it closes the view from the east.
// The glass is stained (gfx.h: a normal of length 3): dark by day, lit from within after dark. Detail is geometry and vertex
// colour only. Far off (close = false) the masses alone are drawn.
#include "skyline.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the record's point on its ground, the building's own east (its axis) and south
double FY = -3;                 // how far the walls go down
bool CLOSE = true;
const double AX = 1.0;          // the nave's axis lies this far south of the record's point
V3 P(double u, double a, double y) { return C + E * u + S * (a + AX) + UP * y; }      // u east along the axis, a south of it
V3 H(double du, double da) { return E * du + S * da; }

// ---- the plan and the heights (metres; MEASURED on the lidar unless marked) ----
const double UW = -35.2;                            // the State Street front
const double NW = 7.4, AW = 12.5;                   // the nave's and the aisles' walls, either side of the axis
const double EA = 11.4, AT = 15.0, EN = 18.8, RG = 27.15;      // aisle eaves, the aisle roof's head, nave eaves, the ridges
const double TW0 = -3.7, TW1 = 11.2, TC = (TW0 + TW1) / 2, TS = 17.3;      // the transept: its west and east walls, its middle, its ends
const double BU = -8.8, BA = 16.2, EBU = 16.3;      // the bays in the transept's angles: their outer walls west, north and south, east
const double CH1 = 26.0, AP = 31.6, APW = 3.1, RE = 24.2;      // the choir: where its walls turn, its east face, that face's half width, the ridge's end
const double TU = -32.7, TA = 9.5, TH = 3.25;       // the tower: its middle and half its width
const double FL = 0.9;                              // the floor above the sidewalk [ESTIMATED from the steps]
const double SU1 = 36.0, SE = 4.3, ST8 = 0.8;       // the low sacristy: its east wall, its eaves, its roof's slope [from the photographs of 1914]
const double GAB = 0.75;                            // a gable's coping over its roof

const Col STONE = rgb(0.68, 0.63, 0.52), TRIM = rgb(0.75, 0.71, 0.60), SLATE = rgb(0.25, 0.26, 0.29), SPIRE = rgb(0.21, 0.22, 0.25), LEAD = rgb(0.50, 0.51, 0.52),
          OAK = rgb(0.24, 0.16, 0.10), GILT = rgb(0.62, 0.52, 0.25), DARK = rgb(0.08, 0.08, 0.09), SLAT = rgb(0.20, 0.19, 0.17), STEP = rgb(0.60, 0.58, 0.52),
          RSTONE = rgb(0.64, 0.61, 0.52), RTRIM = rgb(0.72, 0.70, 0.62), RROOF = rgb(0.30, 0.30, 0.31);
Col st(int k) { return scale(STONE, 0.95 + 0.08 * hash2(k, 31)); }       // rock-faced walls: no two of a tone
double MK(int up) { return (32 + up) * 4 / 127.0; }                       // what lies flat on a wall, `up` layers up (gfx.h, marks)

void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, double nl = 1) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want, double nl = 1) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the frame: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double a0, double a1, double y0, double y1, Col c, Col top) {
    face(mb, P(u0, a0, y0), P(u1, a0, y0), P(u1, a0, y1), P(u0, a0, y1), c, S * -1.0);
    face(mb, P(u0, a1, y0), P(u1, a1, y0), P(u1, a1, y1), P(u0, a1, y1), c, S);
    face(mb, P(u0, a0, y0), P(u0, a1, y0), P(u0, a1, y1), P(u0, a0, y1), c, E * -1.0);
    face(mb, P(u1, a0, y0), P(u1, a1, y0), P(u1, a1, y1), P(u1, a0, y1), c, E);
    face(mb, P(u0, a0, y1), P(u1, a0, y1), P(u1, a1, y1), P(u0, a1, y1), top, UP);
}
V3 rp(double u, double a, double r, int n, int k, double y, double rot) { const double t = rot + 2 * PI * k / n; return P(u + r * m_cos(t), a + r * m_sin(t), y); }
// a prism, frustum or cone of n sides about the upright through (u, a): r0 to its corners at y0, r1 at y1
void frustum(MeshBuilder& mb, double u, double a, double r0, double r1, int n, double y0, double y1, Col col, double rot, bool cap = false) {
    for (int k = 0; k < n; k++) {
        const V3 p = rp(u, a, r0, n, k, y0, rot), q = rp(u, a, r0, n, k + 1, y0, rot), q1 = rp(u, a, r1, n, k + 1, y1, rot), p1 = rp(u, a, r1, n, k, y1, rot);
        V3 out = (p + q) * 0.5 - P(u, a, y0); out.y = 0; out = normalize(out) + UP * 0.02;
        const Col c = scale(col, 0.95 + 0.07 * hash2(k, n));
        if (r1 < 0.02) tri(mb, p, q, P(u, a, y1), c, out); else face(mb, p, q, q1, p1, c, out);
    }
    if (cap) for (int k = 0; k < n; k++) tri(mb, P(u, a, y1), rp(u, a, r1, n, k, y1, rot), rp(u, a, r1, n, k + 1, y1, rot), col, UP);
}
// a bar between two points, w square (a ridge's roll, a hip's)
void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    const V3 d = normalize(b - a);
    V3 p = cross(d, m_abs(d.y) > 0.9 ? V3{1, 0, 0} : UP); p = normalize(p) * (w / 2);
    const V3 q = normalize(cross(d, p)) * (w / 2);
    face(mb, a + p + q, b + p + q, b + p - q, a + p - q, c, p);
    face(mb, a - p + q, b - p + q, b - p - q, a - p - q, c, p * -1.0);
    face(mb, a + p + q, b + p + q, b - p + q, a - p + q, c, q);
    face(mb, a + p - q, b + p - q, b - p - q, a + p - q, c, q * -1.0);
}

// ---- walls and what is cut through them ----
// A wall's plane: its foot at s = 0 on the ground, running along t, facing n. Plans run clockwise as a map shows them (north
// up), so a wall from (u0, a0) to (u1, a1) faces to the left of its way.
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
Wall wall(double u0, double a0, double u1, double a1) {
    const double du = u1 - u0, da = a1 - a0, l = m_sqrt(du * du + da * da);
    return Wall{P(u0, a0, 0), H(du / l, da / l), H(da / l, -du / l), l};
}
double X(const Wall& w, double u, double a) { return dot(P(u, a, 0) - w.o, w.t); }      // where along a wall a point of the plan lies
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c, double nl = 1) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n, nl);
}
// a block standing out of the wall from d0 to d1: its front, ends, top and underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true) {
    rect(mb, w, s0, s1, y0, y1, d1, c);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), c, w.t * -1.0);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), c, w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), c, UP);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.8), UP * -1.0);
}
// a round patch and a ring lying on a wall (d out of it; nl: its normal's length, a mark or stained glass)
void disc(MeshBuilder& mb, const Wall& w, double x, double y, double r, double d, Col c, int seg, double nl = 1) {
    for (int i = 0; i < seg; i++) { const double t0 = 2 * PI * i / seg, t1 = 2 * PI * (i + 1) / seg;
        tri(mb, w.W(x, y, d), w.W(x + r * m_cos(t0), y + r * m_sin(t0), d), w.W(x + r * m_cos(t1), y + r * m_sin(t1), d), c, w.n, nl); }
}
void annulus(MeshBuilder& mb, const Wall& w, double x, double y, double r0, double r1, double d, Col c, int seg, double nl = 1) {
    for (int i = 0; i < seg; i++) { const double t0 = 2 * PI * i / seg, t1 = 2 * PI * (i + 1) / seg;
        face(mb, w.W(x + r0 * m_cos(t0), y + r0 * m_sin(t0), d), w.W(x + r0 * m_cos(t1), y + r0 * m_sin(t1), d),
             w.W(x + r1 * m_cos(t1), y + r1 * m_sin(t1), d), w.W(x + r1 * m_cos(t0), y + r1 * m_sin(t0), d), c, w.n, nl); }
}
// An opening: centred at x, w wide, its sill at ys, its arch springing at yk from arcs whose radius is k times its width (1 an
// equilateral arch, more a lancet's, 0.5 a round one); a rose is a circle about (x, yk), w across; a slit has a flat head at yk.
// What fills it: stained glass in so many lights, a door, a belfry's louvres, stone (a blind arch), a dark pane.
enum { OP_ARCH, OP_ROSE, OP_RECT };
enum { F_GLASS, F_DOOR, F_LOUVRE, F_BLIND, F_DARK };
struct Op { double x, w, ys, yk, k; int kind, fill, lights; };
double rise(const Op& e) { const double R = e.k * e.w, q = R - e.w / 2; return m_sqrt(m_max(0, R * R - q * q)); }
double top_of(const Op& e) { return e.kind == OP_ROSE ? e.yk + e.w / 2 : e.kind == OP_RECT ? e.yk : e.yk + rise(e); }
double foot_of(const Op& e) { return e.kind == OP_ROSE ? e.yk - e.w / 2 : e.ys; }
double half_at(const Op& e, double y) {       // an arched opening's half width at a height
    if (y <= e.yk || e.kind != OP_ARCH) return e.w / 2;
    const double R = e.k * e.w, dy = y - e.yk, q = R * R - dy * dy;
    return q <= 0 ? 0 : m_max(0, m_sqrt(q) - (R - e.w / 2));
}
const int AK = 5, RK = 24;                          // segments of half an arch, and round a rose
int arch(const Op& e, double* px, double* py) {     // from the left springing over the head to the right one
    const double R = e.k * e.w, hw = e.w / 2; int n = 0;
    for (int i = 0; i <= 2 * AK; i++) {
        const int j = i <= AK ? i : 2 * AK - i; const double t = (double)j / AK, dx = hw * t * t, q = R - dx;
        px[n] = i <= AK ? e.x - hw + dx : e.x + hw - dx; py[n] = e.yk + m_sqrt(m_max(0, R * R - q * q)); n++;
    }
    return n;
}
// the wall's face from x0 to x1 and y0 to y1 with the openings (in their order along the wall) cut out of it
void holed(MeshBuilder& mb, const Wall& wl, double x0, double x1, double y0, double y1, const Op* ops, int n, Col col) {
    auto q = [&](double xa, double xb, double ya, double yb) { if (xb - xa > 0.004 && yb - ya > 0.004) rect(mb, wl, xa, xb, ya, yb, 0, col); };
    double cur = x0;
    for (int i = 0; i < n; i++) {
        const Op& e = ops[i]; const double hw = e.w / 2, l = e.x - hw, r = e.x + hw, bt = foot_of(e), tp = top_of(e);
        q(cur, l, y0, y1); q(l, r, y0, bt); q(l, r, tp, y1);
        if (e.kind == OP_ROSE) {
            for (int qd = 0; qd < 4; qd++) {
                const double sx = qd == 0 || qd == 3 ? 1 : -1, sy = qd < 2 ? 1 : -1; const V3 corner = wl.W(e.x + sx * hw, e.yk + sy * hw);
                for (int k = qd * RK / 4; k < (qd + 1) * RK / 4; k++) { const double t0 = 2 * PI * k / RK, t1 = 2 * PI * (k + 1) / RK;
                    tri(mb, corner, wl.W(e.x + hw * m_cos(t0), e.yk + hw * m_sin(t0)), wl.W(e.x + hw * m_cos(t1), e.yk + hw * m_sin(t1)), col, wl.n); }
            }
        } else if (e.kind == OP_ARCH) {
            double px[2 * AK + 1], py[2 * AK + 1]; const int np = arch(e, px, py);
            for (int k = 0; k + 1 < np; k++) tri(mb, wl.W(k < AK ? l : r, tp), wl.W(px[k], py[k]), wl.W(px[k + 1], py[k + 1]), col, wl.n);
        }
        cur = r;
    }
    q(cur, x1, y0, y1);
}
// the lining of an opening, dp deep behind the wall's face
void reveal(MeshBuilder& mb, const Wall& wl, const Op& e, double dp, Col col) {
    const double hw = e.w / 2;
    if (e.kind == OP_ROSE) {
        for (int i = 0; i < RK; i++) { const double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK, tm = (t0 + t1) / 2;
            face(mb, wl.W(e.x + hw * m_cos(t0), e.yk + hw * m_sin(t0)), wl.W(e.x + hw * m_cos(t1), e.yk + hw * m_sin(t1)),
                 wl.W(e.x + hw * m_cos(t1), e.yk + hw * m_sin(t1), -dp), wl.W(e.x + hw * m_cos(t0), e.yk + hw * m_sin(t0), -dp), col, wl.t * -m_cos(tm) + UP * -m_sin(tm)); }
        return;
    }
    face(mb, wl.W(e.x - hw, e.ys), wl.W(e.x - hw, e.yk), wl.W(e.x - hw, e.yk, -dp), wl.W(e.x - hw, e.ys, -dp), col, wl.t);
    face(mb, wl.W(e.x + hw, e.ys), wl.W(e.x + hw, e.yk), wl.W(e.x + hw, e.yk, -dp), wl.W(e.x + hw, e.ys, -dp), col, wl.t * -1.0);
    face(mb, wl.W(e.x - hw, e.ys), wl.W(e.x + hw, e.ys), wl.W(e.x + hw, e.ys, -dp), wl.W(e.x - hw, e.ys, -dp), scale(col, 1.06), UP);
    if (e.kind == OP_RECT) { face(mb, wl.W(e.x - hw, e.yk), wl.W(e.x + hw, e.yk), wl.W(e.x + hw, e.yk, -dp), wl.W(e.x - hw, e.yk, -dp), scale(col, 0.8), UP * -1.0); return; }
    double px[2 * AK + 1], py[2 * AK + 1]; const int np = arch(e, px, py);
    for (int i = 0; i + 1 < np; i++)
        face(mb, wl.W(px[i], py[i]), wl.W(px[i + 1], py[i + 1]), wl.W(px[i + 1], py[i + 1], -dp), wl.W(px[i], py[i], -dp), scale(col, 0.9),
             wl.t * (e.x - (px[i] + px[i + 1]) / 2) + UP * (e.yk - 0.3 - (py[i] + py[i + 1]) / 2));
}
// stained glass by day: dark jewel colours (after dark it glows in them)
Col jewel(double h) {
    static const double J[7][3] = {{0.08, 0.13, 0.36}, {0.36, 0.05, 0.07}, {0.36, 0.26, 0.05}, {0.06, 0.24, 0.12}, {0.21, 0.08, 0.29}, {0.27, 0.27, 0.24}, {0.38, 0.20, 0.05}};
    static const double Wt[7] = {0.32, 0.22, 0.14, 0.10, 0.10, 0.05, 0.07};
    int k = 0; double acc = 0;
    for (k = 0; k < 6; k++) { acc += Wt[k]; if (h < acc) break; }
    return rgb(J[k][0], J[k][1], J[k][2]);
}
// what fills an opening, dp behind the wall's face
void fill(MeshBuilder& mb, const Wall& w, const Op& e, double dp, int seed) {
    const double hw = e.w / 2, d = -dp; double px[2 * AK + 1], py[2 * AK + 1]; const int np = e.kind == OP_ARCH ? arch(e, px, py) : 0;
    auto head = [&](Col c0, Col c1, double nl) { for (int i = 0; i + 1 < np; i++) tri(mb, w.W(e.x, e.yk, d), w.W(px[i], py[i], d), w.W(px[i + 1], py[i + 1], d), i > 1 && i < np - 3 ? c1 : c0, w.n, nl); };
    if (e.fill == F_GLASS && e.kind == OP_ROSE) {       // a wheel: its hub, twelve petals, a rim of small lights; stone spokes and rings before the glass
        const double rr[4] = {0, 0.2, 0.78, 1.0};
        for (int g = 0; g < 3; g++)
            for (int i = 0; i < RK; i++) {
                const double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK, r0 = hw * rr[g], r1 = hw * rr[g + 1];
                const Col c = g == 1 ? jewel((i / 2) % 2 ? 0.1 : 0.4) : g == 2 ? jewel(i % 2 ? 0.6 : 0.15) : jewel(0.6);      // petals blue and ruby by turns, a rim of gold and blue
                if (g == 0) tri(mb, w.W(e.x, e.yk, d), w.W(e.x + r1 * m_cos(t0), e.yk + r1 * m_sin(t0), d), w.W(e.x + r1 * m_cos(t1), e.yk + r1 * m_sin(t1), d), c, w.n, 3);
                else face(mb, w.W(e.x + r0 * m_cos(t0), e.yk + r0 * m_sin(t0), d), w.W(e.x + r0 * m_cos(t1), e.yk + r0 * m_sin(t1), d),
                          w.W(e.x + r1 * m_cos(t1), e.yk + r1 * m_sin(t1), d), w.W(e.x + r1 * m_cos(t0), e.yk + r1 * m_sin(t0), d), c, w.n, 3);
            }
        for (int i = 0; i < e.lights; i++) {
            const double t = 2 * PI * (i + 0.5) / e.lights; const V3 dir = w.t * m_cos(t) + UP * m_sin(t), side = (w.t * -m_sin(t) + UP * m_cos(t)) * (0.035 * hw);
            const V3 a = w.W(e.x, e.yk, d + 0.07) + dir * (hw * 0.2), b = w.W(e.x, e.yk, d + 0.07) + dir * (hw * 0.8);
            face(mb, a - side, b - side, b + side, a + side, TRIM, w.n, MK(1));
        }
        annulus(mb, w, e.x, e.yk, hw * 0.16, hw * 0.24, d + 0.07, TRIM, RK, MK(1)); annulus(mb, w, e.x, e.yk, hw * 0.75, hw * 0.82, d + 0.07, TRIM, RK, MK(1));
        return;
    }
    if (e.fill == F_GLASS) {
        const int L = e.lights < 1 ? 1 : e.lights, cols = e.w / L > 0.8 ? 3 : 2, rows = (int)m_max(2, (e.yk - e.ys) / 0.55 + 0.5);
        const Col border = jewel(hash2(seed, 3) * 0.5), field = jewel(hash2(seed, 5) < 0.6 ? 0.1 : 0.4);
        for (int i = 0; i < L * cols; i++)
            for (int j = 0; j < rows; j++) {
                const double xa = e.x - hw + e.w * i / (L * cols), xb = e.x - hw + e.w * (i + 1) / (L * cols), ya = e.ys + (e.yk - e.ys) * j / rows, yb = e.ys + (e.yk - e.ys) * (j + 1) / rows;
                const bool edge = j == 0 || j == rows - 1 || (cols > 2 && (i % cols == 0 || i % cols == cols - 1));
                rect(mb, w, xa, xb, ya, yb, d, edge ? border : hash2(seed * 131 + i, j * 7 + 1) < 0.45 ? field : jewel(hash2(seed * 17 + i * 5, j * 3)), 3);
            }
        head(border, field, 3);
        for (int i = 1; i < L; i++) { const double xm = e.x - hw + e.w * i / L; rect(mb, w, xm - 0.07, xm + 0.07, e.ys, e.yk + rise(e) * 0.3, d + 0.07, TRIM, MK(1)); }
        if (L >= 2 && e.w > 1.6) annulus(mb, w, e.x, e.yk + rise(e) * 0.45, hw * 0.26, hw * 0.4, d + 0.07, TRIM, 10, MK(1));
        return;
    }
    if (e.fill == F_DOOR) {
        rect(mb, w, e.x - hw, e.x + hw, e.ys, e.yk, d, OAK); head(scale(OAK, 0.85), scale(OAK, 0.85), 1);
        rect(mb, w, e.x - 0.03, e.x + 0.03, e.ys, e.yk, d + 0.012, DARK, MK(1)); rect(mb, w, e.x - hw, e.x + hw, e.yk - 0.08, e.yk + 0.08, d + 0.012, scale(OAK, 0.6), MK(1));
        return;
    }
    if (e.fill == F_LOUVRE) {
        rect(mb, w, e.x - hw, e.x + hw, e.ys, e.yk, d, DARK); head(DARK, DARK, 1);
        for (double y = e.ys + 0.15; y < top_of(e) - 0.5; y += 0.46) {
            const double h = half_at(e, y + 0.24) - 0.04; if (h < 0.15) break;
            face(mb, w.W(e.x - h, y + 0.24, d + 0.03), w.W(e.x + h, y + 0.24, d + 0.03), w.W(e.x + h, y, d + 0.26), w.W(e.x - h, y, d + 0.26), SLAT, w.n + UP);
        }
        if (e.lights > 1) block(mb, w, e.x - 0.09, e.x + 0.09, e.ys, e.yk + rise(e) * 0.75, d, d + 0.3, TRIM, false);
        return;
    }
    const Col c = e.fill == F_BLIND ? scale(STONE, 0.9) : DARK;
    rect(mb, w, e.x - hw, e.x + hw, e.ys, e.yk, d, c); head(c, c, 1);
}
// The dressed stone about an opening, wd wide, smooth and pale against the rock-faced wall: its jambs, its sill, its arch
// (`label`: the arch alone, as the moulding over a rose)
void surround(MeshBuilder& mb, const Wall& w, const Op& e, double wd, bool label = false) {
    const double hw = e.w / 2, d = 0.012, nl = MK(1);
    if (e.kind == OP_ROSE) return;
    if (!label) {
        rect(mb, w, e.x - hw - wd, e.x - hw, e.ys, e.yk, d, TRIM, nl); rect(mb, w, e.x + hw, e.x + hw + wd, e.ys, e.yk, d, TRIM, nl);
        rect(mb, w, e.x - hw - wd, e.x + hw + wd, e.ys - wd * 0.8, e.ys, d, TRIM, nl);
    }
    if (e.kind == OP_RECT) { rect(mb, w, e.x - hw - wd, e.x + hw + wd, e.yk, e.yk + wd * 0.8, d, TRIM, nl); return; }
    const Op o = {e.x, e.w + 2 * wd, e.ys, e.yk, (e.k * e.w + wd) / (e.w + 2 * wd), OP_ARCH, 0, 1};
    double px[2 * AK + 1], py[2 * AK + 1], qx[2 * AK + 1], qy[2 * AK + 1]; const int np = arch(e, px, py); arch(o, qx, qy);
    for (int i = 0; i + 1 < np; i++) face(mb, w.W(px[i], py[i], d), w.W(px[i + 1], py[i + 1], d), w.W(qx[i + 1], qy[i + 1], d), w.W(qx[i], qy[i], d), TRIM, w.n, nl);
}
// a stretch of wall with its openings: close to cut through, lined and filled; far off the plain face
void band(MeshBuilder& mb, const Wall& w, double x0, double x1, double y0, double y1, const Op* ops, int n, Col col, double dp, int seed) {
    if (!CLOSE) { rect(mb, w, x0, x1, y0, y1, 0, col); return; }
    holed(mb, w, x0, x1, y0, y1, ops, n, col);
    for (int i = 0; i < n; i++) { reveal(mb, w, ops[i], dp, scale(TRIM, 0.93)); fill(mb, w, ops[i], dp, seed * 37 + i); surround(mb, w, ops[i], ops[i].w > 1.4 ? 0.26 : 0.18); }
}
void course(MeshBuilder& mb, const Wall& w, double y, double h, double d) { if (CLOSE) block(mb, w, 0, w.len, y - h, y, 0, d, TRIM); }      // a string course or cornice the wall's length, its head at y
// A buttress against a wall, centred at s and w wide: stages from the ground up, each to its height and of its depth,
// weathered back to the next, the last to the wall
void buttress(MeshBuilder& mb, const Wall& wl, double s, double w, const double* yt, const double* dp, int n, Col col) {
    double y0 = FY;
    for (int i = 0; i < n; i++) {
        const double d = dp[i], dn = i + 1 < n ? dp[i + 1] : 0, yw = yt[i] + (d - dn) * 1.4;
        rect(mb, wl, s - w / 2, s + w / 2, y0, yt[i], d, col);
        for (int q = -1; q <= 1; q += 2) {
            const double x = s + q * w / 2;
            face(mb, wl.W(x, y0, 0), wl.W(x, y0, d), wl.W(x, yt[i], d), wl.W(x, yt[i], 0), col, wl.t * (double)q);
            tri(mb, wl.W(x, yt[i], dn), wl.W(x, yt[i], d), wl.W(x, yw, dn), col, wl.t * (double)q);
            if (dn > 0) face(mb, wl.W(x, yt[i], 0), wl.W(x, yt[i], dn), wl.W(x, yw, dn), wl.W(x, yw, 0), col, wl.t * (double)q);
        }
        face(mb, wl.W(s - w / 2, yt[i], d), wl.W(s + w / 2, yt[i], d), wl.W(s + w / 2, yw, dn), wl.W(s - w / 2, yw, dn), TRIM, wl.n + UP);
        y0 = yw;
    }
}
// a pinnacle: an eight-sided shaft, a collar, a pointed cap and its finial (far off a pointed block)
void pinnacle(MeshBuilder& mb, double u, double a, double y0, double r, double hs, double hc) {
    if (!CLOSE) { frustum(mb, u, a, r * 1.25, r * 1.25, 4, y0, y0 + hs, STONE, PI / 4); frustum(mb, u, a, r * 1.4, 0, 4, y0 + hs, y0 + hs + hc, TRIM, PI / 4); return; }
    frustum(mb, u, a, r, r, 8, y0, y0 + hs, STONE, PI / 8);
    frustum(mb, u, a, r * 1.3, r * 1.3, 8, y0 + hs, y0 + hs + 0.2, TRIM, PI / 8, true);
    frustum(mb, u, a, r * 1.18, 0.09, 8, y0 + hs + 0.2, y0 + hs + hc, TRIM, PI / 8);
    frustum(mb, u, a, 0.2, 0.2, 4, y0 + hs + hc, y0 + hs + hc + 0.28, TRIM, PI / 4, true);
    frustum(mb, u, a, 0.11, 0.02, 4, y0 + hs + hc + 0.28, y0 + hs + hc + 0.75, TRIM, PI / 4);
}
// a pier clasping a corner of the plan: from the corner (u, a) it stands dp out both ways (su, sa: which ways are out) and
// 1 m back along both walls, in stages
void corner_pier(MeshBuilder& mb, double u, double a, int su, int sa, const double* yt, const double* dp, int n, double back = 1.0) {
    double y0 = FY;
    for (int i = 0; i < n; i++) {
        const double d = dp[i], ua = u - su * back, ub = u + su * d, aa = a - sa * back, ab = a + sa * d;
        box(mb, m_min(ua, ub), m_max(ua, ub), m_min(aa, ab), m_max(aa, ab), y0, yt[i], st(i * 7 + su + 3 * sa), TRIM);
        y0 = yt[i];
    }
}
// a stone cross on a base (its arms along the wall it stands over)
void cross_on(MeshBuilder& mb, V3 foot, V3 arm, double h, Col c) {
    const double t = m_max(0.1, h * 0.075); const V3 q = normalize(cross(arm, UP)) * t, r = normalize(arm);
    auto bx = [&](V3 lo, V3 x, V3 z, double hh) {
        face(mb, lo - x - z, lo + x - z, lo + x - z + UP * hh, lo - x - z + UP * hh, c, z * -1.0); face(mb, lo - x + z, lo + x + z, lo + x + z + UP * hh, lo - x + z + UP * hh, c, z);
        face(mb, lo - x - z, lo - x + z, lo - x + z + UP * hh, lo - x - z + UP * hh, c, x * -1.0); face(mb, lo + x - z, lo + x + z, lo + x + z + UP * hh, lo + x - z + UP * hh, c, x);
        face(mb, lo - x - z + UP * hh, lo + x - z + UP * hh, lo + x + z + UP * hh, lo - x + z + UP * hh, c, UP);
    };
    bx(foot, r * t, q, h); bx(foot + UP * (h * 0.62), r * (h * 0.3), q, 2 * t);
}
// The gable over a front: the wall's triangle from x0 to x1 at y0 up to its head at y1, a coping along its rakes; `back`: how
// thick a gable that stands free is (its back is seen)
void gable(MeshBuilder& mb, const Wall& w, double x0, double x1, double y0, double y1, Col col, double back) {
    const double c = (x0 + x1) / 2;
    tri(mb, w.W(x0, y0), w.W(x1, y0), w.W(c, y1), col, w.n);
    if (back > 0) tri(mb, w.W(x0, y0, -back), w.W(x1, y0, -back), w.W(c, y1, -back), scale(col, 0.92), w.n * -1.0);
    const double bk = back > 0 ? back : 0.5, f = CLOSE ? 0.14 : 0, t = CLOSE ? 0.28 : 0.02;
    for (int s = -1; s <= 1; s += 2) {
        const double xe = s < 0 ? x0 : x1;
        face(mb, w.W(xe, y0 + t, f), w.W(c, y1 + t, f), w.W(c, y1 + t, -bk), w.W(xe, y0 + t, -bk), TRIM, UP + w.t * (s * 0.8));
        if (CLOSE) face(mb, w.W(xe, y0 - 0.12, f), w.W(c, y1 - 0.12, f), w.W(c, y1 + t, f), w.W(xe, y0 + t, f), TRIM, w.n);
    }
}
// A gabled hood standing d out of a wall over an arched doorway (close to): its jambs, the stone between the arch and the
// rakes, the rakes' tops and a finial
void hood(MeshBuilder& mb, const Wall& w, const Op& e, double hw, double yb, double y1, double d) {
    if (!CLOSE) return;
    double px[2 * AK + 1], py[2 * AK + 1]; arch(e, px, py);
    for (int s = -1; s <= 1; s += 2) {
        const double xo = e.x + s * hw, xi = e.x + s * e.w / 2;
        block(mb, w, m_min(xo, xi), m_max(xo, xi), FY, e.yk, 0, d, TRIM, false);
        for (int i = 0; i < AK; i++) {      // from the springing up: the arch on one hand, the rake on the other
            const int k0 = s < 0 ? i : 2 * AK - i, k1 = s < 0 ? i + 1 : 2 * AK - i - 1; const double t0 = (double)i / AK, t1 = (double)(i + 1) / AK;
            face(mb, w.W(xo + (e.x - xo) * t0, yb + (y1 - yb) * t0, d), w.W(xo + (e.x - xo) * t1, yb + (y1 - yb) * t1, d), w.W(px[k1], py[k1], d), w.W(px[k0], py[k0], d), TRIM, w.n);
        }
        if (yb > e.yk) rect(mb, w, m_min(xo, xi), m_max(xo, xi), e.yk, yb, d, TRIM);
        face(mb, w.W(xo, yb, d), w.W(e.x, y1, d), w.W(e.x, y1, 0), w.W(xo, yb, 0), scale(TRIM, 1.05), UP + w.t * (s * 0.7));
    }
    const V3 top = w.W(e.x, y1 - 0.15, d * 0.5);      // the finial: a stem and a knob
    for (int q = 0; q < 2; q++) { const double r0 = q ? 0.26 : 0.1, r1 = q ? 0.03 : 0.1, ya = q ? 0.55 : 0, yb2 = q ? 1.0 : 0.55;
        for (int k = 0; k < 4; k++) { const V3 a = w.t * (k == 0 || k == 3 ? -1.0 : 1.0), b = w.n * (k < 2 ? -1.0 : 1.0), a2 = w.t * (k == 0 || k == 1 ? 1.0 : -1.0), b2 = w.n * (k == 1 || k == 2 ? 1.0 : -1.0);
            face(mb, top + (a + b) * r0 + UP * ya, top + (a2 + b2) * r0 + UP * ya, top + (a2 + b2) * r1 + UP * yb2, top + (a + b) * r1 + UP * yb2, TRIM, a + b + a2 + b2); } }
}
// steps up to a doorway: three, the top one a landing d deep
void steps(MeshBuilder& mb, const Wall& w, double x, double hw, double d0, double d) {
    if (!CLOSE) return;
    for (int i = 0; i < 3; i++) block(mb, w, x - hw - 0.35 * (2 - i), x + hw + 0.35 * (2 - i), FY, FL * (i + 1) / 3, d0, d0 + d + 0.38 * (2 - i), scale(STEP, 0.94 + 0.03 * i), false);
}

// ---- a front under a gable: a doorway, an arcade of lancets, a rose (the State Street front, the transept's ends) ----
struct Front { double doorW, doorK, y1, arcS, arcK, arcW, arcGap, arcPitch, y2, roseY, roseR, ringR; int nArc; };
void front(MeshBuilder& mb, const Wall& w, const Front& f, int seed) {
    const double c = w.len / 2; const Col col = st(seed);
    const Op door = {c, f.doorW, FL, f.doorK, 1, OP_ARCH, F_DOOR, 1};
    band(mb, w, 0, w.len, FY, f.y1, &door, 1, col, 0.8, seed);
    Op arc[8];
    for (int i = 0; i < f.nArc; i++) { const int h = f.nArc / 2; const double o = i < h ? -(f.arcGap + (h - 1 - i) * f.arcPitch) : f.arcGap + (i - h) * f.arcPitch;
        arc[i] = Op{c + o, f.arcW, f.arcS, f.arcK, 1.2, OP_ARCH, F_GLASS, 1}; }
    band(mb, w, 0, w.len, f.y1, f.y2, arc, f.nArc, col, 0.3, seed + 1);
    const Op rose = {c, 2 * f.roseR, 0, f.roseY, 0, OP_ROSE, F_GLASS, 12};
    band(mb, w, 0, w.len, f.y2, EN + GAB, &rose, 1, col, 0.45, seed + 2);
    gable(mb, w, 0, w.len, EN + GAB, RG + GAB, col, 0);
    if (!CLOSE) return;
    course(mb, w, f.y1 + 0.12, 0.24, 0.1); course(mb, w, f.y2 + 0.12, 0.24, 0.1);
    annulus(mb, w, c, f.roseY, f.roseR, f.ringR, 0.1, TRIM, RK);          // the rose's moulded ring, and its edge
    for (int i = 0; i < RK; i++) { const double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK;
        face(mb, w.W(c + f.ringR * m_cos(t0), f.roseY + f.ringR * m_sin(t0), 0.1), w.W(c + f.ringR * m_cos(t1), f.roseY + f.ringR * m_sin(t1), 0.1),
             w.W(c + f.ringR * m_cos(t1), f.roseY + f.ringR * m_sin(t1)), w.W(c + f.ringR * m_cos(t0), f.roseY + f.ringR * m_sin(t0)), TRIM, w.t * m_cos((t0 + t1) / 2) + UP * m_sin((t0 + t1) / 2)); }
    disc(mb, w, c, RG - 3.6, 0.38, 0.012, DARK, 10, MK(1)); annulus(mb, w, c, RG - 3.6, 0.38, 0.55, 0.024, TRIM, 10, MK(2));       // the little round light in the gable
    const Op lab = {c, 2 * f.ringR + 0.3, 0, f.roseY, 0.56, OP_ARCH, 0, 1}; surround(mb, w, lab, 0.3, true);                     // the pointed moulding over the rose
}

// ---- the tower and its spire ----
void tower(MeshBuilder& mb) {
    const double h = TH, L = 2 * h, c = h;
    const Wall f[4] = {wall(TU - h, TA + h, TU - h, TA - h), wall(TU + h, TA + h, TU - h, TA + h), wall(TU + h, TA - h, TU + h, TA + h), wall(TU - h, TA - h, TU + h, TA - h)};     // west, south, east, north
    const double YC = 31.3, YG = 37.1;                    // the cornice under the gables, the gables' heads [from the photographs of 1913-14, by the measured ridge]
    for (int i = 0; i < 4; i++) {
        const Wall& w = f[i]; const Col col = st(40 + i); const bool low = i < 2;      // (the east face stands over the aisle's roof, the north over the nave's)
        if (!CLOSE) {
            rect(mb, w, 0, L, FY, YC, 0, col); rect(mb, w, c - 1.15, c + 1.15, 24.1, 30.3, 0.05, DARK, MK(1));
            gable(mb, w, 0.2, L - 0.2, YC, YG, col, 0.5);
            continue;
        }
        if (low) {
            // the first stage: on State Street a window of two lights under a round one, on Superior Street a door under a gable
            const Op o = i == 0 ? Op{c, 2.9, 2.4, 5.4, 1, OP_ARCH, F_GLASS, 2} : Op{c, 1.9, FL, 3.6, 1, OP_ARCH, F_DOOR, 1};
            band(mb, w, 0, L, FY, 8.5, &o, 1, col, i == 0 ? 0.45 : 0.7, 300 + i);
            if (i == 1) { hood(mb, w, o, 1.6, 4.9, 7.5, 0.45); steps(mb, w, c, 1.5, 0.45, 1.0); }
            // the second: a pair of lancets
            const Op p[2] = {{c - 0.62, 0.7, 9.2, 10.6, 1.2, OP_ARCH, F_GLASS, 1}, {c + 0.62, 0.7, 9.2, 10.6, 1.2, OP_ARCH, F_GLASS, 1}};
            band(mb, w, 0, L, 8.5, 12.0, p, 2, col, 0.3, 310 + i);
            // the third: a slit, and over it a blind arch about a round light
            const Op s3 = {c, 0.28, 12.8, 14.7, 0, OP_RECT, F_DARK, 1}, b3 = {c, 2.2, 15.6, 16.3, 1, OP_ARCH, F_BLIND, 1};
            band(mb, w, 0, L, 12.0, 15.2, &s3, 1, col, 0.3, 320 + i); band(mb, w, 0, L, 15.2, 19.0, &b3, 1, col, 0.22, 330 + i);
            disc(mb, w, c, 16.75, 0.5, -0.22 + 0.012, DARK, 12, MK(1)); annulus(mb, w, c, 16.75, 0.5, 0.68, -0.22 + 0.024, TRIM, 12, MK(2));
            course(mb, w, 8.62, 0.24, 0.1); course(mb, w, 12.12, 0.24, 0.1); course(mb, w, 15.3, 0.2, 0.08);
        } else rect(mb, w, 0, L, FY, 19.0, 0, col);
        // the fourth: a round light in a square frame; then the carved band under the belfry
        rect(mb, w, 0, L, 19.0, 22.3, 0, col);
        rect(mb, w, c - 0.85, c + 0.85, 19.65, 21.35, 0.012, TRIM, MK(1)); disc(mb, w, c, 20.5, 0.46, 0.024, DARK, 12, MK(2));
        course(mb, w, 19.12, 0.24, 0.1);
        block(mb, w, 0, L, 22.3, 23.6, 0, 0.09, TRIM);
        for (int k = 0; k < 5; k++) disc(mb, w, c + (k - 2) * 1.05, 22.95, 0.26, 0.09 + 0.012, scale(STONE, 0.72), 8, MK(1));
        // the belfry: one tall louvred opening to a face
        const Op b = {c, 2.3, 24.1, 28.6, 1, OP_ARCH, F_LOUVRE, 2};
        band(mb, w, 0, L, 23.6, YC, &b, 1, col, 0.5, 340 + i);
        block(mb, w, -0.25, L + 0.25, YC - 0.4, YC, 0, 0.24, TRIM);
        // the gable over each face, a round opening in it
        gable(mb, w, 0.2, L - 0.2, YC, YG, col, 0.5);
        disc(mb, w, c, 33.45, 0.78, 0.012, DARK, 14, MK(1)); annulus(mb, w, c, 33.45, 0.78, 1.0, 0.024, TRIM, 14, MK(2));
    }
    // the piers at its corners, stepping in, and on each a pinnacle
    const double py[5] = {8.5, 12.0, 19.0, 23.6, YC}, pd[5] = {0.7, 0.58, 0.46, 0.36, 0.28};
    for (int k = 0; k < 4; k++) {
        const int su = k == 0 || k == 3 ? -1 : 1, sa = k < 2 ? 1 : -1;
        if (CLOSE) corner_pier(mb, TU + su * h, TA + sa * h, su, sa, py, pd, 5, 1.35);
        pinnacle(mb, TU + su * (h - 0.25), TA + sa * (h - 0.25), YC, 0.55, 4.7, 2.0);
    }
    // the spire: eight slated faces from behind the gables to its point 60.6 m up; a lucarne on each of four of them; a ball
    // and the cross, whose head is the 210 ft on record
    const double R0 = 2.75 / m_cos(PI / 8), YT = 60.6;
    frustum(mb, TU, TA, R0, 0.16, 8, YC, YT, SPIRE, PI / 8);
    box(mb, TU - TH + 0.05, TU + TH - 0.05, TA - TH + 0.05, TA + TH - 0.05, YC - 0.5, YC + 0.02, SLATE, SLATE);      // (closed under the spire's foot, behind the gables)
    if (CLOSE) {
        for (int k = 0; k < 8; k++) bar(mb, rp(TU, TA, R0 + 0.03, 8, k, YC, PI / 8), rp(TU, TA, 0.19, 8, k, YT, PI / 8), 0.14, scale(LEAD, 0.8));
        for (int k = 0; k < 4; k++) {
            // a lucarne, upright before its face: a panelled base, two posts and a pointed opening, a steep stepped cap
            const double t = PI / 2 * k; const V3 n = H(m_cos(t), m_sin(t)), tt = H(-m_sin(t), m_cos(t)); const double y0 = 38.8, y1 = 39.8, y2 = 42.5, y3 = 44.5, df = 2.75 * (YT - y0) / (YT - YC) + 0.1;
            const Wall lw = {P(TU, TA, 0) + n * df - tt * 0.68, tt, n, 1.36};
            block(mb, lw, 0, 1.36, y0, y1, -1.0, 0, TRIM); block(mb, lw, 0, 0.26, y1, y2, -1.2, 0, TRIM, false); block(mb, lw, 1.1, 1.36, y1, y2, -1.2, 0, TRIM, false);
            rect(mb, lw, 0.26, 1.1, y1, y2, -0.3, DARK);
            block(mb, lw, -0.08, 1.44, y2, y2 + 0.3, -1.4, 0.06, TRIM);
            const V3 ap = lw.W(0.68, y3, -0.75); const double ya = y2 + 0.3;       // its cap: a steep pyramid
            tri(mb, lw.W(-0.06, ya, 0.04), lw.W(1.42, ya, 0.04), ap, TRIM, n + UP * 0.3);
            tri(mb, lw.W(-0.06, ya, 0.04), lw.W(-0.06, ya, -1.4), ap, scale(TRIM, 0.95), tt * -1.0 + UP * 0.3);
            tri(mb, lw.W(1.42, ya, 0.04), lw.W(1.42, ya, -1.4), ap, scale(TRIM, 0.95), tt + UP * 0.3);
        }
    }
    frustum(mb, TU, TA, 0.22, 0.30, 8, YT, YT + 0.35, GILT, PI / 8); frustum(mb, TU, TA, 0.30, 0.52, 8, YT + 0.35, YT + 0.75, GILT, PI / 8);
    frustum(mb, TU, TA, 0.52, 0.30, 8, YT + 0.75, YT + 1.2, GILT, PI / 8, true);
    cross_on(mb, P(TU, TA, YT + 1.2), S, 64.0 - YT - 1.2, GILT);
}

// ---- the rectory of 1929 behind the apse ----
Col lamp(int id, double share) {      // a room's pane with its lamp: `share` of them lit of an evening (gfx.h: red is the pane's shade)
    const double hh = hash2(977 + id * 13, id * 7 + 5), t = hash2(id * 31 + 7, id + 3), f = hash2(id, 91);
    Col c = {(u8)m_clamp(34 * (0.6 + 0.75 * f), 0, 62), 40, 46, 255};
    if (hh < share) c.a = (u8)(255 * (t < 0.25 ? 0.04 + 0.1 * f : 0.22 + 0.6 * f));
    return c;
}
void laid(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, int up, Col c, int m0, int m1) {
    const V3 n0 = marked(w.n, m0 ? m0 : up), n1 = marked(w.n, m1 ? m1 : up); const double q = 0.012 * up;
    u32 i = mb.vert(w.W(s0, y0, q), n0, c); mb.vert(w.W(s1, y0, q), n1, c); mb.vert(w.W(s1, y1, q), n1, c); mb.vert(w.W(s0, y1, q), n0, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void windows(MeshBuilder& mb, const Wall& w, double x0, double x1, int bays, int storeys, double sh, int seed) {      // rows of sash windows in stone frames
    if (!CLOSE) return;
    const double bw = (x1 - x0) / bays; const int fe = w.t.z * w.n.x - w.t.x * w.n.z > 0 ? 1 : 0, m = WIN_PANE + 2 * WIN_FLAT;
    const int wc = (int)(RSTONE.r * 31 / 255.0 + 0.5) << 11 | (int)(RSTONE.g * 63 / 255.0 + 0.5) << 5 | (int)(RSTONE.b * 31 / 255.0 + 0.5);
    for (int r = 0; r < storeys; r++)
        for (int b = 0; b < bays; b++) {
            const double xc = x0 + (b + 0.5) * bw, y0 = 1.45 + r * sh, y1 = y0 + 1.95; const Col g = lamp(seed * 97 + r * 31 + b, 0.3);
            if (CLOSE) laid(mb, w, xc - 0.72, xc + 0.72, y0 - 0.14, y1 + 0.14, 1, RTRIM, WIN_FRAME, WIN_FRAME);
            laid(mb, w, xc - 0.58, xc + 0.58, y0, y1, 2, Col{g.r, (u8)(wc >> 8), (u8)(wc & 255), g.a}, m + 1 - fe, m + fe);
            if (CLOSE) laid(mb, w, xc - 0.58, xc + 0.58, (y0 + y1) / 2 - 0.035, (y0 + y1) / 2 + 0.035, 3, g, WIN_BAR + 1, WIN_BAR + 1);
        }
}
void rectory(MeshBuilder& mb) {
    // by the lidar: 12.4 m wide and 42 m long (138 ft on record), its roof 21.3 m up, the south end of five storeys (18 m),
    // roof houses to 25.6 m (88 ft at the highest on record); a battlemented parapet
    const double u0 = 36.2, u1 = 48.6, a0 = -21.7, a1 = 14.2, a2 = 20.3, Y6 = 21.3, Y5 = 18.0, sh = 3.45;
    box(mb, u0, u1, a0, a1, FY, Y6, RSTONE, RROOF); box(mb, u0, u1, a1, a2, FY, Y5, RSTONE, RROOF);
    box(mb, u0 + 0.4, u0 + 5.8, a0 + 0.4, a0 + 10.2, Y6, 25.6, RSTONE, RROOF); box(mb, u0 + 0.4, u0 + 4.8, 7.0, 10.5, Y6, 25.0, RSTONE, RROOF);
    const Wall we = wall(u1, a0, u1, a2), ww = wall(u0, a2, u0, a0), ws = wall(u1, a2, u0, a2), wn = wall(u0, a0, u1, a0);
    // the parapets, battlemented
    const struct { const Wall* w; double x0, x1, y; } par[6] = {{&we, 0, a1 - a0, Y6}, {&we, a1 - a0, a2 - a0, Y5}, {&ww, 0, a2 - a1, Y5}, {&ww, a2 - a1, a2 - a0, Y6}, {&ws, 0, u1 - u0, Y5}, {&wn, 0, u1 - u0, Y6}};
    for (int i = 0; i < 6; i++) {
        block(mb, *par[i].w, par[i].x0, par[i].x1, par[i].y, par[i].y + 0.55, -0.4, 0, RTRIM, false);
        if (!CLOSE) continue;
        const int n = (int)((par[i].x1 - par[i].x0) / 2.4); const double p = (par[i].x1 - par[i].x0) / n;
        for (int k = 0; k < n; k++) block(mb, *par[i].w, par[i].x0 + k * p + 0.25, par[i].x0 + (k + 1) * p - 0.75, par[i].y + 0.55, par[i].y + 1.05, -0.4, 0, RTRIM, false);
        block(mb, *par[i].w, par[i].x0, par[i].x1, par[i].y - 0.3, par[i].y, 0, 0.12, RTRIM);
    }
    windows(mb, we, 0.6, a1 - a0 - 0.3, 12, 6, sh, 1); windows(mb, we, a1 - a0 + 0.3, a2 - a0 - 0.5, 2, 5, sh, 2);
    windows(mb, ww, 0.5, a2 - a1 - 0.3, 2, 5, sh, 3); windows(mb, ww, a2 - a1 + 0.3, a2 - a0 - 0.6, 12, 6, sh, 4);
    windows(mb, ws, 0.6, u1 - u0 - 0.6, 4, 5, sh, 5); windows(mb, wn, 4.0, 8.4, 1, 6, sh, 6);
}

// ---- the church ----
void church(MeshBuilder& mb) {
    const Col ROOF = SLATE;
    const double bt_y[2] = {5.2, 9.0}, bt_d[2] = {1.05, 0.7};                       // the aisles' buttresses
    const double tp_y[4] = {6.0, 12.0, EN - 1.2, EN + 0.6}, tp_d[4] = {0.95, 0.8, 0.65, 0.5};   // the transept's corner piers
    const double lp_y[2] = {6.0, EA + 0.2}, lp_d[2] = {0.6, 0.45};                  // the low bays' corner piers
    for (int sg = -1; sg <= 1; sg += 2) {
        // -- the aisle's wall of five bays, a lancet to each between buttresses; the clerestory over its roof, a window to each bay
        const double u0 = sg > 0 ? TU + TH : -28.8;
        const Wall wa = sg > 0 ? wall(BU, AW, u0, AW) : wall(u0, -AW, BU, -AW), wc = sg > 0 ? wall(TW0, NW, UW, NW) : wall(UW, -NW, TW0, -NW);
        const int NB = 5; const double bay = (BU - u0) / NB; Op ao[NB], co[NB];
        for (int i = 0; i < NB; i++) {
            const double u = u0 + (i + 0.5) * bay; const int k = sg > 0 ? NB - 1 - i : i;
            ao[k] = Op{X(wa, u, sg * AW), 1.15, 2.5, 8.0, 1.3, OP_ARCH, F_GLASS, 1}; co[k] = Op{X(wc, u, sg * NW), 1.5, 15.7, 16.7, 0.9, OP_ARCH, F_GLASS, 2};
        }
        band(mb, wa, 0, wa.len, FY, EA, ao, NB, st(1 + sg), 0.4, 100 + sg);
        rect(mb, wc, 0, wc.len, EA - 0.5, 15.4, 0, st(3 + sg)); band(mb, wc, 0, wc.len, 15.4, EN, co, NB, st(3 + sg), 0.3, 110 + sg);
        if (CLOSE) {
            block(mb, wa, 0, wa.len, FY, 1.1, 0, 0.14, scale(STONE, 0.94)); course(mb, wa, 2.4, 0.25, 0.1); course(mb, wa, EA, 0.4, 0.2); course(mb, wc, EN, 0.4, 0.2);
            for (int i = 1; i < NB; i++) buttress(mb, wa, X(wa, u0 + i * bay, sg * AW), 0.85, bt_y, bt_d, 2, st(20 + i));
        }
        face(mb, P(u0, sg * (AW + 0.3), EA - 0.2), P(BU, sg * (AW + 0.3), EA - 0.2), P(BU, sg * NW, AT), P(u0, sg * NW, AT), ROOF, UP);
        tri(mb, P(BU, sg * AW, EA), P(TW0, sg * NW, AT), P(BU, sg * NW, AT), ROOF, UP);
        // -- the bays in the transept's angles, west and east: as high as the aisle, a lean-to against the transept
        for (int sx = -1; sx <= 1; sx += 2) {
            const double ub = sx < 0 ? BU : EBU, ut = sx < 0 ? TW0 : TW1, ai = sx < 0 ? AW : NW, alo = m_min(sg * ai, sg * BA), ahi = m_max(sg * ai, sg * BA);
            const Wall ws = sx < 0 ? wall(ub, ahi, ub, alo) : wall(ub, alo, ub, ahi);
            const Op so = {X(ws, ub, sg * (AW + BA) / 2), 2.0, 2.5, 7.4, 1, OP_ARCH, F_GLASS, 2};
            band(mb, ws, 0, ws.len, FY, EA, &so, 1, st(60 + sx + 2 * sg), 0.4, 120 + sx + 3 * sg);
            const double ul = m_min(ub, ut), uh = m_max(ub, ut);
            const Wall wo = sg > 0 ? wall(uh, sg * BA, ul, sg * BA) : wall(ul, sg * BA, uh, sg * BA);
            const Op oo = {wo.len / 2, 1.0, 2.5, 8.0, 1.3, OP_ARCH, F_GLASS, 1};
            band(mb, wo, 0, wo.len, FY, EA, &oo, 1, st(64 + sx + 2 * sg), 0.4, 130 + sx + 3 * sg);
            tri(mb, P(ub, sg * BA, EA), P(ut, sg * BA, EA), P(ut, sg * BA, AT), st(64 + sx), S * (double)sg);
            face(mb, P(ub, sg * ai, EA), P(ub, sg * BA, EA), P(ut, sg * BA, AT), P(ut, sg * NW, AT), ROOF, UP);
            if (CLOSE) { course(mb, ws, 2.4, 0.25, 0.1); course(mb, wo, 2.4, 0.25, 0.1); course(mb, ws, EA, 0.4, 0.2); corner_pier(mb, ub, sg * BA, sx, sg, lp_y, lp_d, 2, 0.9); }
            pinnacle(mb, ub + sx * 0.05, sg * (BA + 0.05), EA + 0.2, 0.42, 1.6, 1.7);
        }
        // -- the transept's arm: its end under a gable (a door in a porch, six lancets, a rose), its sides with two traceried windows over the bays' roofs
        const Wall we = sg > 0 ? wall(TW1, TS, TW0, TS) : wall(TW0, -TS, TW1, -TS);
        const Front tf = {2.6, 3.6, 8.3, 8.8, 10.2, 0.55, 0.5, 1.0, 11.3, 15.3, 2.45, 3.05, 6};
        front(mb, we, tf, 70 + sg);
        cross_on(mb, we.W(we.len / 2, RG + GAB + 0.25, -0.25), E, 2.1, TRIM);
        {   // the porch before its door [its size from the photographs of 1913-14]
            const double c = we.len / 2, hw = 2.75, dp = 3.0, ye = 4.6, yr = 7.6; const Wall pf = {we.W(c - hw, 0, dp), we.t, we.n, 2 * hw};
            const Op pd = {hw, 2.2, FL * 0.67, 3.2, 1, OP_ARCH, F_DOOR, 1};
            band(mb, pf, 0, 2 * hw, FY, ye, &pd, 1, st(75 + sg), 0.5, 77 + sg);
            for (int q = 0; q < 2; q++) face(mb, pf.W(q * 2 * hw, FY), pf.W(q * 2 * hw, FY, -dp), pf.W(q * 2 * hw, ye, -dp), pf.W(q * 2 * hw, ye), st(76 + sg), we.t * (q ? 1.0 : -1.0));
            tri(mb, pf.W(0, ye), pf.W(2 * hw, ye), pf.W(hw, yr), st(75 + sg), we.n);
            for (int q = -1; q <= 1; q += 2) face(mb, pf.W(hw + q * (hw + 0.25), ye - 0.25, 0.2), pf.W(hw, yr + 0.05, 0.2), pf.W(hw, yr + 0.05, -dp), pf.W(hw + q * (hw + 0.25), ye - 0.25, -dp), ROOF, UP + we.t * (q * 0.7));
            if (CLOSE) { disc(mb, pf, hw, 6.0, 0.42, 0.012, scale(STONE, 0.75), 10, MK(1)); steps(mb, pf, hw, 1.4, 0, 0.9); }
        }
        for (int sx = -1; sx <= 1; sx += 2) {
            const double u = sx < 0 ? TW0 : TW1, alo = m_min(sg * NW, sg * TS), ahi = m_max(sg * NW, sg * TS);
            const Wall ws = sx < 0 ? wall(u, ahi, u, alo) : wall(u, alo, u, ahi);
            Op tw[2] = {{X(ws, u, sg * 10.3), 1.9, 15.8, 16.6, 0.8, OP_ARCH, F_GLASS, 2}, {X(ws, u, sg * 14.3), 1.9, 15.8, 16.6, 0.8, OP_ARCH, F_GLASS, 2}};
            if (tw[0].x > tw[1].x) { const Op t = tw[0]; tw[0] = tw[1]; tw[1] = t; }
            rect(mb, ws, 0, ws.len, FY, 15.4, 0, st(80 + sx + 2 * sg)); band(mb, ws, 0, ws.len, 15.4, EN, tw, 2, st(80 + sx + 2 * sg), 0.3, 140 + sx + 3 * sg);
            course(mb, ws, EN, 0.4, 0.2);
            if (CLOSE) corner_pier(mb, u, sg * TS, sx, sg, tp_y, tp_d, 4, 1.1);
            pinnacle(mb, u + sx * 0.1, sg * (TS + 0.1), EN + 0.6, 0.5, 2.4, 2.3);
            face(mb, P(u, sg * TS, EN), P(u, sg * NW, EN), P(TC, 0, RG), P(TC, sg * TS, RG), ROOF, UP);
        }
        // -- the nave's roof and the choir's, either side of their ridge
        face(mb, P(UW, sg * NW, EN), P(TW0, sg * NW, EN), P(TC, 0, RG), P(UW, 0, RG), ROOF, UP);
        face(mb, P(TW1, sg * NW, EN), P(CH1, sg * NW, EN), P(RE, 0, RG), P(TC, 0, RG), ROOF, UP);
        tri(mb, P(CH1, sg * NW, EN), P(AP, sg * APW, EN), P(RE, 0, RG), ROOF, UP);
        // -- the choir's wall: a window over the bay's roof, then two tall ones; the canted face of the apse, one tall window
        const Wall wq = sg > 0 ? wall(CH1, NW, TW1, NW) : wall(TW1, -NW, CH1, -NW), wk = sg > 0 ? wall(AP, APW, CH1, NW) : wall(CH1, -NW, AP, -APW);
        Op qo[3] = {{X(wq, 13.75, sg * NW), 1.5, 15.7, 16.7, 0.9, OP_ARCH, F_GLASS, 2}, {X(wq, 18.8, sg * NW), 1.7, 10.0, 14.9, 1, OP_ARCH, F_GLASS, 2}, {X(wq, 23.5, sg * NW), 1.7, 10.0, 14.9, 1, OP_ARCH, F_GLASS, 2}};
        if (sg > 0) { const Op t = qo[0]; qo[0] = qo[2]; qo[2] = t; }
        rect(mb, wq, 0, wq.len, FY, 9.4, 0, st(90 + sg)); band(mb, wq, 0, wq.len, 9.4, EN, qo, 3, st(90 + sg), 0.35, 150 + sg);
        const Op ko = {wk.len / 2, 1.7, 10.0, 14.9, 1, OP_ARCH, F_GLASS, 2};
        rect(mb, wk, 0, wk.len, FY, 9.4, 0, st(92 + sg)); band(mb, wk, 0, wk.len, 9.4, EN, &ko, 1, st(92 + sg), 0.35, 160 + sg);
        course(mb, wq, EN, 0.4, 0.2); course(mb, wk, EN, 0.4, 0.2);
        if (CLOSE) { const double ay[3] = {9.0, 13.5, 16.6}, ad[3] = {0.8, 0.6, 0.4}; buttress(mb, wk, 0.4, 0.8, ay, ad, 3, st(94)); buttress(mb, wk, wk.len - 0.4, 0.8, ay, ad, 3, st(95)); }
        // -- the low sacristy round the choir's foot: its wall with small lancets, its lean-to roof
        const Wall wl = sg > 0 ? wall(SU1, AW, EBU, AW) : wall(EBU, -AW, SU1, -AW);
        Op lo[5]; for (int i = 0; i < 5; i++) lo[i] = Op{2.2 + i * (wl.len - 4.4) / 4, 0.8, 1.6, 2.9, 1.2, OP_ARCH, F_GLASS, 1};
        if (sg < 0) { lo[2].w = 1.3; lo[2].ys = 0.3; lo[2].fill = F_DOOR; }          // (the door on the north, as the photograph of 1914 has one)
        band(mb, wl, 0, wl.len, FY, SE, lo, 5, st(96 + sg), 0.3, 170 + sg);
        course(mb, wl, SE, 0.3, 0.15);
        const double yt = SE + ST8 * AW;
        face(mb, P(EBU, sg * (AW + 0.25), SE - 0.2), P(SU1, sg * (AW + 0.25), SE - 0.2), P(SU1 - AW, 0, yt), P(EBU, 0, yt), ROOF, UP);
    }
    // the apse's east face and its roof; the sacristy's east end
    const Wall wE = wall(AP, -APW, AP, APW);
    const Op eo = {wE.len / 2, 1.7, 10.0, 14.9, 1, OP_ARCH, F_GLASS, 2};
    rect(mb, wE, 0, wE.len, FY, 9.4, 0, st(98)); band(mb, wE, 0, wE.len, 9.4, EN, &eo, 1, st(98), 0.35, 180); course(mb, wE, EN, 0.4, 0.2);
    tri(mb, P(AP, APW, EN), P(AP, -APW, EN), P(RE, 0, RG), ROOF, UP);
    rect(mb, wall(SU1, -AW, SU1, AW), 0, 2 * AW, FY, SE, 0, st(99));
    tri(mb, P(SU1, AW, SE), P(SU1, -AW, SE), P(SU1 - AW, 0, SE + ST8 * AW), ROOF, UP);
    if (CLOSE) {      // the ridges' and the hips' pale rolls
        bar(mb, P(UW, 0, RG + 0.05), P(RE, 0, RG + 0.05), 0.24, LEAD); bar(mb, P(TC, -TS, RG + 0.05), P(TC, TS, RG + 0.05), 0.24, LEAD);
        for (int sg = -1; sg <= 1; sg += 2) { bar(mb, P(RE, 0, RG + 0.05), P(CH1, sg * NW, EN + 0.05), 0.2, LEAD); bar(mb, P(RE, 0, RG + 0.05), P(AP, sg * APW, EN + 0.05), 0.2, LEAD);
            for (int sx = -1; sx <= 1; sx += 2) bar(mb, P(TC, 0, RG + 0.04), P(sx < 0 ? TW0 : TW1, sg * NW, EN + 0.04), 0.18, scale(LEAD, 0.8)); }
    }
    // -- the State Street front: the great doorway under its gable, three lancets either side of the gable's finial, the rose
    const Wall wf = wall(UW, NW, UW, -NW);
    const Front ff = {3.0, 4.2, 8.5, 9.1, 10.6, 0.6, 1.55, 1.05, 11.8, 15.8, 3.2, 4.0, 6};
    front(mb, wf, ff, 10);
    frustum(mb, UW + 0.25, 0, 0.6, 0.08, 4, RG + GAB + 0.2, RG + GAB + 1.5, SLATE, PI / 4);       // the cross on its little slated spire
    cross_on(mb, P(UW + 0.25, 0, RG + GAB + 1.4), S, 1.7, TRIM);
    {
        const Op door = {wf.len / 2, 3.0, FL, 4.2, 1, OP_ARCH, F_DOOR, 1};
        hood(mb, wf, door, 2.25, 6.0, 10.3, 0.6); steps(mb, wf, wf.len / 2, 2.4, 0.6, 1.2);
        if (CLOSE) for (int q = -1; q <= 1; q += 2) {       // a narrow blind lancet under a gablet either side of the doorway, a medallion over it
            const Op bl = {wf.len / 2 + q * 3.25, 0.7, 2.0, 4.6, 1.2, OP_ARCH, F_BLIND, 1};
            fill(mb, wf, bl, -0.02, 0); hood(mb, wf, bl, 0.62, 5.0, 6.7, 0.25);
            disc(mb, wf, wf.len / 2 + q * 3.3, 7.6, 0.4, 0.012, scale(STONE, 0.72), 10, MK(1));
        }
    }
    // the stair turret at the front's north corner: eight-sided, a tall stone cap [heights from the photographs; 28 m by the lidar]
    frustum(mb, UW, -NW, 1.2, 1.2, 8, FY, 22.8, st(11), PI / 8);
    if (CLOSE) frustum(mb, UW, -NW, 1.38, 1.38, 8, 22.8, 23.15, TRIM, PI / 8, true);
    frustum(mb, UW, -NW, 1.28, 0.1, 8, CLOSE ? 23.15 : 22.8, 28.6, TRIM, PI / 8);
    if (CLOSE) { frustum(mb, UW, -NW, 0.2, 0.2, 4, 28.6, 28.9, TRIM, PI / 4, true); frustum(mb, UW, -NW, 0.11, 0.02, 4, 28.9, 29.4, TRIM, PI / 4); }
    // -- the bay at the north-west corner: a door and three lancets to State Street, its own roof with a gable to the north
    {
        const double ua = -34.6, ub = -28.8, an = -13.0, ye = 13.6, yr = 16.3, um = (ua + ub) / 2;
        const Wall ww = wall(ua, -NW, ua, an), wn = wall(ua, an, ub, an), we = wall(ub, an, ub, -NW);
        const Op door = {ww.len / 2, 1.7, FL, 3.3, 1, OP_ARCH, F_DOOR, 1};
        band(mb, ww, 0, ww.len, FY, 8.5, &door, 1, st(12), 0.6, 190);
        Op la[3]; for (int i = 0; i < 3; i++) la[i] = Op{ww.len / 2 + (i - 1) * 0.85, 0.5, 9.1, 10.6, 1.2, OP_ARCH, F_GLASS, 1};
        band(mb, ww, 0, ww.len, 8.5, ye, la, 3, st(12), 0.3, 191);
        hood(mb, ww, door, 1.45, 4.6, 7.0, 0.4); steps(mb, ww, ww.len / 2, 1.3, 0.4, 0.9);
        const Op nl = {wn.len / 2, 1.15, 2.5, 8.0, 1.3, OP_ARCH, F_GLASS, 1};
        band(mb, wn, 0, wn.len, FY, ye, &nl, 1, st(13), 0.4, 192);
        gable(mb, wn, 0, wn.len, ye, yr + 0.4, st(13), 0);
        rect(mb, we, 0, we.len, FY, ye, 0, st(14));
        face(mb, P(ua - 0.2, an, ye - 0.15), P(ua - 0.2, -NW, ye - 0.15), P(um, -NW, yr), P(um, an, yr), ROOF, UP);
        face(mb, P(ub + 0.2, an, ye - 0.15), P(ub + 0.2, -NW, ye - 0.15), P(um, -NW, yr), P(um, an, yr), ROOF, UP);
        if (CLOSE) { course(mb, ww, 8.62, 0.24, 0.1); course(mb, ww, ye, 0.35, 0.18); course(mb, wn, 2.4, 0.25, 0.1);
            const double cy[2] = {6.0, ye}, cd[2] = {0.6, 0.45}; corner_pier(mb, ua, an, -1, -1, cy, cd, 2, 0.9); corner_pier(mb, ub, an, 1, -1, cy, cd, 2, 0.9); }
        pinnacle(mb, ua - 0.05, an - 0.05, ye, 0.42, 1.6, 1.7); pinnacle(mb, ub + 0.05, an - 0.05, ye, 0.42, 1.6, 1.7);
    }
}
}       // namespace

void holy_name_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = V3{m.ex, 0, m.ez}; S = V3{-m.ez, 0, m.ex}; CLOSE = close; FY = -foot;
    church(mb); tower(mb); rectory(mb);
}
