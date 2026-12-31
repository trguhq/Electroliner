// Riverview Park, the amusement park at Western and Belmont Avenues, Chicago (2 July 1904 to 3 October 1967), as it stood in June
// 1950 (MODEL_RIVERVIEW; "model" in its record, data/prominent.json). A novelty: the silhouettes and the plan are meant to be true,
// the rest is a fair guess (docs/DATA.md says which is which). Nothing moves.
//  - The plan is the Cook County air photograph of 1938-39 (Illinois State Geological Survey), set right by 2 m east and 9 m south
//    against the lidar surface of 2022, with the rides named and placed by the park's own map of 1950 and by an air view in colour of
//    about 1962, whose camera was worked out from places known on both.
//  - The heights are those views set against one another and the shadows of 1938: the parachute tower's deck 64 m, the coasters' highest
//    points 16 to 21 m, the Chutes' tower 29 m to its finial.
//  - The look is the photographs of the 1950s and 1960s on a local historian's page of the park.
// Three forms (riverview_model, detail): far off (0) the tower, the coasters as half-clear sheets under their tracks, the masses; near
// (1), which the 'L' three kilometres off sees too, every bent of the trestles in outline with the same sheets for the lesser timbers;
// and the finest (2), for right beside it: every post, ledger and brace, the ties, the bulbs, the horses.
// After dark the tower is floodlit from its foot and the park is in lights (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"
#include "fields.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C0;                          // the park's middle on its ground (the record's point)
V3 C, E, S;                     // the frame in use: its origin on the ground, its own east and south
int LV = 1;                     // the form being built: 0 far, 1 near, 2 the finest
double FY = -0.75;              // how far down the ground's edges go: just under the wide plain about the park, 0.7 m below it (whatever hangs lower would show: this layer is drawn over that one)
bool FAR_() { return LV == 0; }
bool FINE() { return LV == 2; }
// The plan is written in metres of the route's own frame (x east, z south) less (-1000, 8000): the parachute tower at (-381, 804)
V3 G(double x, double z, double y = 0) { return C0 + V3{x + 495, y, z - 650}; }
// a frame of its own at a place of the plan: `deg` how far its own east lies north of the map's
void frame(double x, double z, double deg = 0) { const double a = deg * PI / 180; C = G(x, z); E = V3{m_cos(a), 0, -m_sin(a)}; S = V3{-E.z, 0, E.x}; }
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col on(Col c, int thr) { c.a = (u8)thr; return c; }              // the lamp's threshold of a face (gfx.h)

// ---- faces ----
// a flat face, its normal from its diagonals, turned to look along `want`; `nl` the normal's length (2: a surface a lamp lights)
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
// a box in the frame, its four sides and its top (its underside too, if it stands clear of the ground)
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top, bool under = false) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
    if (under) face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v1, y0), P(u0, v1, y0), scale(c, 0.55), UP * -1.0);
}
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) { face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP); }
// something laid on an upright face of the frame: on the front (+v) at v; nl 2: lit by the lamps about it after dark
void plate(MeshBuilder& mb, double u0, double u1, double v, double y0, double y1, Col c, double nl = 1) { face(mb, P(u0, v, y0), P(u1, v, y0), P(u1, v, y1), P(u0, v, y1), c, S, nl); }
// a flat strip w wide from a to b, its broad side square to `n`, lit on whichever side is seen (gfx.h, LIT_SEEN); nl 2: lit by a lamp instead
void strip(MeshBuilder& mb, V3 a, V3 b, double w, V3 n, Col c, double nl = 0) {
    V3 d = normalize(b - a), s = cross(d, n); if (length(s) < 1e-6) s = cross(d, V3{0.3, 0.2, 0.93});
    s = normalize(s) * (w / 2); V3 m = normalize(cross(s, d)); if (dot(m, n) < 0) m = m * -1.0;
    m = nl > 0 ? m * nl : marked(m, LIT_SEEN);
    u32 i = mb.vert(a - s, m, c); mb.vert(b - s, m, c); mb.vert(b + s, m, c); mb.vert(a + s, m, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// a stick seen from every side: two strips crossed along it (in the finest form; one, slantwise, in the near one)
void stick(MeshBuilder& mb, V3 a, V3 b, double w, Col c, double nl = 0) {
    const V3 d = normalize(b - a); V3 p = cross(d, m_abs(d.y) > 0.8 ? V3{0.7071, 0, 0.7071} : UP); p = normalize(p); const V3 q = cross(d, p);
    strip(mb, a, b, w, p, c, nl); if (FINE()) strip(mb, a, b, w, q, scale(c, 0.94), nl);
}
// a square bar with four faces (whatever is thick enough to show them)
void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    const V3 d = normalize(b - a);
    V3 p = cross(d, m_abs(d.y) > 0.9 ? V3{1, 0, 0} : UP); p = normalize(p) * (w / 2);
    const V3 q = normalize(cross(d, p)) * (w / 2);
    face(mb, a + p + q, b + p + q, b + p - q, a + p - q, c, p);
    face(mb, a - p + q, b - p + q, b - p - q, a - p - q, scale(c, 0.85), p * -1.0);
    face(mb, a + p + q, b + p + q, b - p + q, a - p + q, scale(c, 0.93), q);
    face(mb, a + p - q, b + p - q, b - p - q, a - p - q, scale(c, 0.75), q * -1.0);
}
// a half-clear sheet, seen from both sides: what is left of open timber or lattice when its members are finer than the eye can part. nl 3:
// it glows in its own colour after dark (gfx.h: stained glass), as floodlit steel does
void veil(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, double alpha, V3 want, double nl = 1) {
    V3 n = cross(c - a, d - b); n = normalize(n); if (dot(n, want) < 0) n = n * -1.0;
    col.a = (u8)(m_clamp(alpha, 0, 1) * 255); n = n * nl;
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2, true); mb.tri(i, i + 2, i + 3, true);
}
// a surface of revolution about the upright through (u, v): radii and heights from the bottom up, seg sides, smooth shaded; nl 2 lit by lamps
void lathe(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, int seg, Col col, double turn = 0) {
    int v0 = mb.v.n, i0 = mb.io.n;
    auto at = [&](int j, int k) { double a = 2 * PI * k / seg + turn; return P(u + rr[j] * m_cos(a), v + rr[j] * m_sin(a), yy[j]); };
    for (int j = 0; j + 1 < np; j++)
        for (int k = 0; k < seg; k++) {
            V3 p = at(j, k), q = at(j, k + 1), s2 = at(j + 1, k + 1), t = at(j + 1, k);
            V3 out = (p + q) * 0.5 - P(u, v, yy[j]); if (rr[j] < 0.001) out = (s2 + t) * 0.5 - P(u, v, yy[j + 1]); out.y = 0;
            const V3 want = out * (yy[j + 1] >= yy[j] ? 1.0 : -1.0) + UP * ((rr[j] - rr[j + 1]) * 2 + 0.01);
            if (rr[j + 1] < 0.001) tri(mb, p, q, s2, col, want); else if (rr[j] < 0.001) tri(mb, p, s2, t, col, want); else face(mb, p, q, s2, t, col, want);
        }
    mb.smooth(v0, i0);
}
// a prism on a regular plan of `seg` sides, flat faced: a wall from y0 to y1, radius r0 at its foot and r1 at its head
void drum(MeshBuilder& mb, double u, double v, double r0, double r1, double y0, double y1, int seg, Col c, double turn = 0, double nl = 1) {
    for (int k = 0; k < seg; k++) {
        const double a = 2 * PI * k / seg + turn, b = 2 * PI * (k + 1) / seg + turn, m = (a + b) / 2;
        const V3 o = H(m_cos(m), m_sin(m));
        const double sh = 0.94 + 0.06 * m_cos(m - 0.6);
        if (r1 < 0.01) tri(mb, P(u + r0 * m_cos(a), v + r0 * m_sin(a), y0), P(u + r0 * m_cos(b), v + r0 * m_sin(b), y0), P(u, v, y1), scale(c, sh), o + UP * 0.2, nl);
        else face(mb, P(u + r0 * m_cos(a), v + r0 * m_sin(a), y0), P(u + r0 * m_cos(b), v + r0 * m_sin(b), y0), P(u + r1 * m_cos(b), v + r1 * m_sin(b), y1), P(u + r1 * m_cos(a), v + r1 * m_sin(a), y1), scale(c, sh), o + UP * (r0 > r1 + 0.01 ? 0.3 : r1 > r0 + 0.01 ? -0.3 : 0), nl);
    }
}
// a level disc, or a ring from r0 out to r1, facing up (or down)
void disc(MeshBuilder& mb, double u, double v, double r0, double r1, double y, int seg, Col c, double turn = 0, bool down = false, double nl = 1) {
    const V3 w = down ? UP * -1.0 : UP;
    for (int k = 0; k < seg; k++) {
        const double a = 2 * PI * k / seg + turn, b = 2 * PI * (k + 1) / seg + turn;
        if (r0 < 0.001) tri(mb, P(u, v, y), P(u + r1 * m_cos(a), v + r1 * m_sin(a), y), P(u + r1 * m_cos(b), v + r1 * m_sin(b), y), c, w, nl);
        else face(mb, P(u + r0 * m_cos(a), v + r0 * m_sin(a), y), P(u + r1 * m_cos(a), v + r1 * m_sin(a), y), P(u + r1 * m_cos(b), v + r1 * m_sin(b), y), P(u + r0 * m_cos(b), v + r0 * m_sin(b), y), c, w, nl);
    }
}
// a word on an upright plane through o: t the way it reads, n the way it faces; centred on o, whose height is its letters' foot
void word(MeshBuilder& mb, V3 o, V3 t, V3 n, const char* text, double height, double thick, Col c, double nl = 1, double gap = 2.2) {
    const double u = height / 6; double w, L = -gap * u; for (const char* p = text; *p; p++) { glyph(*p, w); L += ((*p == ' ' ? 2.6 : w) + gap) * u; }
    double pen = -L / 2;
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, w); if (*p == ' ') w = 2.6;
        bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = pen + (g[0] - 'a') / 2.0 * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) { du /= l; dv /= l; const double h = thick / 2; auto Q = [&](double a, double b) { return o + t * a + UP * b; };
                    face(mb, Q(pu - du * h + dv * h, pv - dv * h - du * h), Q(gu + du * h + dv * h, gv + dv * h - du * h), Q(gu + du * h - dv * h, gv + dv * h + du * h), Q(pu - du * h - dv * h, pv - dv * h + du * h), c, n, nl); }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * u;
    }
}

// ---- colours: from the colour slides of the 1950s and the air view of about 1962 [the same in 1950 ASSUMED] ----
const Col TIMBER = K(0.86, 0.85, 0.79), TRACK = K(0.36, 0.30, 0.25), RAIL = K(0.30, 0.25, 0.23), TIE = K(0.58, 0.55, 0.49),
          WHITE = K(0.90, 0.89, 0.84), CREAM = K(0.88, 0.83, 0.68), RED = K(0.78, 0.22, 0.13), ORANGE = K(0.84, 0.40, 0.16), YELLOW = K(0.90, 0.76, 0.16),
          BLUE = K(0.22, 0.33, 0.66), AQUA = K(0.48, 0.70, 0.70), GREEN = K(0.22, 0.45, 0.32), PINK = K(0.86, 0.62, 0.52), STONE = K(0.78, 0.70, 0.55),
          TAR = K(0.24, 0.24, 0.24), GREYROOF = K(0.46, 0.46, 0.45), STEEL = K(0.20, 0.22, 0.21), IRON = K(0.13, 0.13, 0.13), DARK = K(0.09, 0.09, 0.10),
          GRASS = K(0.325, 0.405, 0.205), DIRT = K(0.52, 0.48, 0.40), PAVE = K(0.47, 0.45, 0.43), ASPHALT = K(0.30, 0.30, 0.30), CINDER = K(0.44, 0.43, 0.40),
          WATER = K(0.17, 0.31, 0.40), BRICK = K(0.45, 0.24, 0.19), BULB = rgb(0.98, 0.94, 0.80, 0.0), NEON_R = rgb(0.92, 0.16, 0.10, 0.0);

// ---- bulbs ----
// one bulb: a little solid of four faces, seen from every side
void bulb(MeshBuilder& mb, V3 p, double r, Col c = BULB) {
    const V3 a = p + V3{r, -r * 0.6, r * 0.6}, b = p + V3{-r, -r * 0.6, r * 0.6}, d = p + V3{0, -r * 0.6, -r}, t = p + V3{0, r, 0};
    tri(mb, a, b, t, c, a + b - p * 2.0 + UP * 0.1); tri(mb, b, d, t, c, b + d - p * 2.0); tri(mb, d, a, t, c, d + a - p * 2.0); tri(mb, a, b, d, c, UP * -1.0);
}
// a string of bulbs from a to b, one every `step`; from farther off the line of light they make, its broad side to n
void lights(MeshBuilder& mb, V3 a, V3 b, double step, V3 n, double r = 0.07, Col c = BULB) {
    if (FAR_()) return;
    if (!FINE()) { strip(mb, a, b, r * 1.7, n, c, 1); return; }
    const int k = (int)m_max(1.0, m_floor(length(b - a) / step + 0.5));
    for (int i = 0; i < k; i++) bulb(mb, mix(a, b, (i + 0.5) / k) + n * (r * 0.6), r, c);
}

// ---- where things stand, so that no tree is set on them ----
struct Spot { float x0, x1, z0, z1; };
Vec<Spot> TAKEN;
void take(double x0, double x1, double z0, double z1) { TAKEN.push(Spot{(float)x0, (float)x1, (float)z0, (float)z1}); }
bool taken(double x, double z, double r) { for (int i = 0; i < TAKEN.n; i++) { const Spot& s = TAKEN[i]; if (x > s.x0 - r && x < s.x1 + r && z > s.z0 - r && z < s.z1 + r) return true; } return false; }

// ============================================================================================================================
// The ground: the park's own, a few decimetres over the wide plain about it, its edges let down
// ============================================================================================================================
struct P2 { double x, z; };
// something flat laid on the ground there: k layers up (gfx.h, marks), so that it neither flickers nor stands off
void laid(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, int k) {
    V3 n = cross(c - a, d - b); if (n.y < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; }
    n = marked(UP, k); const V3 up = UP * (0.05 * k);
    u32 i = mb.vert(a + up, n, col); mb.vert(b + up, n, col); mb.vert(c + up, n, col); mb.vert(d + up, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// a fan of triangles over a convex outline
void patch(MeshBuilder& mb, const P2* q, int n, Col col, int k, double y = 0) {
    double a = 0; for (int i = 0; i < n; i++) a += q[i].x * q[(i + 1) % n].z - q[(i + 1) % n].x * q[i].z;
    const V3 nn = marked(UP, k); u32 b = 0;
    for (int i = 0; i < n; i++) { u32 v = mb.vert(G(q[i].x, q[i].z, y + 0.05 * k), nn, col); if (!i) b = v; }
    for (int i = 1; i + 1 < n; i++) { if (a > 0) mb.tri(b, b + (u32)i + 1, b + (u32)i); else mb.tri(b, b + (u32)i, b + (u32)i + 1); }
}
// a path of width w along a line of places, mitred at its bends
void path(MeshBuilder& mb, const P2* q, int n, double w, Col col, int k) {
    V3 l0 = {0, 0, 0}, r0 = {0, 0, 0};
    for (int i = 0; i < n; i++) {
        const P2 a = q[i > 0 ? i - 1 : i], b = q[i + 1 < n ? i + 1 : i];
        auto dir = [&](P2 u, P2 v) { return normalize(V3{v.x - u.x, 0, v.z - u.z}); };
        V3 d1 = i > 0 ? dir(a, q[i]) : dir(q[i], b), d2 = i + 1 < n ? dir(q[i], b) : d1, d = normalize(d1 + d2);
        const double f = 1 / m_max(0.5, dot(d, d1)); const V3 s = V3{-d.z, 0, d.x} * (w / 2 * f), p = G(q[i].x, q[i].z);
        if (i) laid(mb, l0, p - s, p + s, r0, col, k);
        l0 = p - s; r0 = p + s;
    }
}
// the river's banks, north to south, from the lidar and the photograph of 1938-39: its east bank along the park, its west bank
const P2 BANK_E[] = {{-855, 100}, {-838, 220}, {-823, 309}, {-808, 400}, {-795, 485}, {-778, 540}, {-762, 575}, {-745, 610}, {-722, 660}, {-690, 710}, {-655, 760}, {-625, 805}, {-590, 845}, {-565, 875}, {-545, 898.5}, {-541, 922}, {-498, 957}, {-463, 984}, {-440, 1020}};
const P2 BANK_W[] = {{-902, 100}, {-880, 220}, {-868, 309}, {-853, 400}, {-842, 485}, {-830, 545}, {-815, 585}, {-795, 625}, {-770, 665}, {-737, 712}, {-705, 762}, {-683, 812}, {-655, 853}, {-634, 878}, {-606, 898.5}, {-600, 922}, {-560, 962}, {-516, 996}, {-482, 1034}};
const int NBANK = 15, NRIVER = 19;                                // (the last four: past Belmont Avenue, for the bridge's sake)
const double WATER_Y = -2.3;                                     // the river below the park's ground [the lidar's 177 to 178 m against 180]
double west_of(double z) { return -240 + 0.0235 * (z - 89); }    // the park's edge on Western Avenue, whose line runs a little west of north [the photograph]
const P2 MIDWAY[] = {{-728, 590}, {-690, 596}, {-620, 596}, {-560, 593}, {-500, 593}, {-440, 588}, {-380, 586}, {-318, 590}};
const P2 ROAD_E[] = {{-298, 652}, {-298, 700}, {-296, 740}, {-298, 764}, {-306, 775}, {-330, 777}, {-360, 775}, {-380, 766}};      // down past the lagoon and along the castle's front
const P2 ROAD_M[] = {{-380, 766}, {-384, 740}, {-386, 700}, {-391, 666}, {-400, 658}, {-440, 660}, {-476, 662}};                   // up the lagoon's other side and west
const P2 ROAD_W[] = {{-478, 596}, {-476, 650}, {-474, 720}, {-474, 780}, {-478, 815}, {-492, 834}, {-540, 838}, {-585, 836}, {-600, 828}};      // the road between the Bobs and the Greyhound, round by the rink
const P2 ROAD_R[] = {{-600, 828}, {-628, 794}, {-650, 760}, {-676, 726}, {-694, 696}, {-702, 660}, {-722, 628}, {-735, 590}, {-745, 545}, {-764, 495}, {-790, 409}, {-811, 325}, {-826, 262}};      // along the river
const P2 ROAD_B[] = {{-528, 598}, {-521, 650}, {-517, 700}, {-520, 755}, {-536, 796}, {-552, 836}};                                // past the Bobs' far end
const P2 LAGOON[] = {{-350, 689}, {-326, 689}, {-326, 744}, {-350, 744}};
void bridge(MeshBuilder& mb);
void ground(MeshBuilder& mb) {
    // the park's ground from the river to Western Avenue, from Addison Street to Belmont Avenue
    const double z0 = BANK_E[0].z, z1 = BANK_E[NBANK - 1].z, xa = BANK_E[0].x, xb = BANK_E[NBANK - 1].x;
    for (int i = 0; i + 1 < NBANK; i++) {
        const P2 a = BANK_E[i], b = BANK_E[i + 1]; const int cols = FAR_() ? 1 : 6; const double ea = west_of(a.z), eb = west_of(b.z);
        for (int k = 0; k < cols; k++) {
            const double f0 = (double)k / cols, f1 = (double)(k + 1) / cols;
            const V3 p = G(a.x + (ea - a.x) * f0, a.z), q = G(a.x + (ea - a.x) * f1, a.z), r = G(b.x + (eb - b.x) * f1, b.z), s = G(b.x + (eb - b.x) * f0, b.z);
            face(mb, p, q, r, s, scale(GRASS, 0.98 + 0.04 * hash2(i * 7 + 1, k)), UP);
        }
    }
    // the bank down to the water, the water, the far bank and a strip of the ground beyond it
    if (!FAR_()) for (int i = 0; i + 1 < NRIVER; i++) {
        const P2 a = BANK_E[i], b = BANK_E[i + 1], c = BANK_W[i], d = BANK_W[i + 1]; const Col bk = K(0.31, 0.33, 0.20); const bool past = i + 1 >= NBANK;
        auto in = [&](P2 p, P2 q) { const double dx = q.x - p.x, dz = q.z - p.z, l = m_sqrt(dx * dx + dz * dz); return G(p.x + dx / l * 4.5, p.z + dz / l * 4.5, WATER_Y); };      // (the foot of the bank, 4.5 m out toward the other)
        const V3 a1 = in(a, c), b1 = in(b, d), c1 = in(c, a), d1 = in(d, b);
        face(mb, G(a.x, a.z), G(b.x, b.z), b1, a1, bk, UP + V3{-0.4, 0, 0}); face(mb, a1, b1, d1, c1, WATER, UP);
        face(mb, c1, d1, G(d.x, d.z), G(c.x, c.z), bk, UP + V3{0.4, 0, 0}); if (i == NBANK - 1) continue;      // (the street takes it across there)
        face(mb, G(c.x, c.z), G(d.x, d.z), G(d.x - 9, d.z), G(c.x - 9, c.z), scale(GRASS, 0.98), UP); face(mb, G(c.x - 9, c.z), G(d.x - 9, d.z), G(d.x - 9, d.z, FY), G(c.x - 9, c.z, FY), bk, V3{-1, 0, 0});
        if (past) { face(mb, G(a.x, a.z), G(b.x, b.z), G(b.x + 9, b.z), G(a.x + 9, a.z), scale(GRASS, 0.98), UP); face(mb, G(a.x + 9, a.z), G(b.x + 9, b.z), G(b.x + 9, b.z, FY), G(a.x + 9, a.z, FY), bk, V3{1, 0, 0}); }
    }
    if (FAR_()) { face(mb, G(west_of(z0), z0), G(west_of(z1), z1), G(west_of(z1), z1, FY), G(west_of(z0), z0, FY), DIRT, V3{1, 0, 0}); face(mb, G(xb, z1), G(west_of(z1), z1), G(west_of(z1), z1, FY), G(xb, z1, FY), DIRT, V3{0, 0, 1}); return; }
    face(mb, G(xa, z0), G(west_of(z0), z0), G(west_of(z0), z0, FY), G(xa, z0, FY), DIRT, V3{0, 0, -1});
    // the streets about it, as far as the park lies along them: Western Avenue, 100 feet from line to line, with its car tracks; Belmont Avenue, 70
    const Col WALK = K(0.60, 0.59, 0.55), CURB = K(0.55, 0.54, 0.50); const double RY = -0.12, zb = z1 + 21.5;
    auto W = [&](double off, double z, double y) { return G(west_of(z) + off, z, y); };
    static const double OFF[4] = {0, 6, 25.5, 30};
    face(mb, W(0, z0, 0), W(6, z0, 0), W(6, z1, 0), W(0, z1, 0), WALK, UP); face(mb, W(6, z0, 0), W(6, z1, 0), W(6, z1, RY), W(6, z0, RY), CURB, V3{1, 0, 0});
    face(mb, W(6, z0, RY), W(25.5, z0, RY), W(25.5, z1, RY), W(6, z1, RY), ASPHALT, UP);
    face(mb, W(25.5, z0, 0), W(30, z0, 0), W(30, z1, 0), W(25.5, z1, 0), WALK, UP); face(mb, W(25.5, z0, 0), W(25.5, z1, 0), W(25.5, z1, RY), W(25.5, z0, RY), CURB, V3{-1, 0, 0}); face(mb, W(30, z0, 0), W(30, z1, 0), W(30, z1, FY), W(30, z0, FY), DIRT, V3{1, 0, 0});
    for (int k = 0; k < 2; k++) face(mb, W(OFF[k * 2], z0, 0), W(OFF[k * 2 + 1], z0, 0), W(OFF[k * 2 + 1], z0, FY), W(OFF[k * 2], z0, FY), DIRT, V3{0, 0, -1}); face(mb, W(6, z0, RY), W(25.5, z0, RY), W(25.5, z0, FY), W(6, z0, FY), DIRT, V3{0, 0, -1});
    for (int k = 0; k < 2; k++) face(mb, W(OFF[k * 2], z1, 0), W(OFF[k * 2 + 1], z1, 0), W(OFF[k * 2 + 1], z1, RY), W(OFF[k * 2], z1, RY), CURB, V3{0, 0, 1});
    face(mb, W(0, z1, RY), W(30, z1, RY), W(30, zb, RY), W(0, zb, RY), ASPHALT, UP); face(mb, W(0, zb, RY), W(30, zb, RY), W(30, zb, FY), W(0, zb, FY), DIRT, V3{0, 0, 1}); face(mb, W(30, z1, RY), W(30, zb, RY), W(30, zb, FY), W(30, z1, FY), DIRT, V3{1, 0, 0});      // (where the two cross)
    for (int k = 0; k < 4; k++) { const double x = 15.75 + (k < 2 ? -1.55 : 1.55) + (k % 2 ? 0.72 : -0.72); laid(mb, W(x - 0.05, z0, RY), W(x + 0.05, z0, RY), W(x + 0.05, zb, RY), W(x - 0.05, zb, RY), K(0.55, 0.55, 0.54), 1); }
    auto belmont = [&](double x0, double x1, double slant, bool north) {      // (a piece of it, from x0 to x1; `slant`: how its east end leans; its north side let down, if the park does not lie there)
        auto B = [&](bool e, double off, double y) { return G(e ? x1 + slant * off : x0, z1 + off, y); };
        face(mb, B(0, 0, 0), B(1, 0, 0), B(1, 3.5, 0), B(0, 3.5, 0), WALK, UP); face(mb, B(0, 3.5, 0), B(1, 3.5, 0), B(1, 3.5, RY), B(0, 3.5, RY), CURB, V3{0, 0, 1}); face(mb, B(0, 3.5, RY), B(1, 3.5, RY), B(1, 18, RY), B(0, 18, RY), ASPHALT, UP);
        face(mb, B(0, 18, 0), B(1, 18, 0), B(1, 21.5, 0), B(0, 21.5, 0), WALK, UP); face(mb, B(0, 18, 0), B(1, 18, 0), B(1, 18, RY), B(0, 18, RY), CURB, V3{0, 0, -1}); face(mb, B(0, 21.5, 0), B(1, 21.5, 0), B(1, 21.5, FY), B(0, 21.5, FY), DIRT, V3{0, 0, 1});
        if (north) face(mb, B(0, 0, 0), B(1, 0, 0), B(1, 0, FY), B(0, 0, FY), DIRT, V3{0, 0, -1});
        for (int e = 0; e < 2; e++) for (int k = 0; k < 2; k++) { const double o = k ? 18 : 0; face(mb, B(e, o, 0), B(e, o + 3.5, 0), B(e, o + 3.5, e ? RY : FY), B(e, o, e ? RY : FY), CURB, V3{e ? 1.0 : -1.0, 0, 0}); } if (north) face(mb, B(0, 3.5, RY), B(0, 18, RY), B(0, 18, FY), B(0, 3.5, FY), DIRT, V3{-1, 0, 0}); };
    belmont(-536.6, west_of(z1), 0.0235, false); belmont(-690, -607.4, 0, true);      // (from the bridge to Western Avenue; and on past the bridge)
    bridge(mb);
    // The plain about the park. No ground is mapped so far from the line, and the wide plain is drawn only from 120 m off (the far layer's
    // near limit, src/sim.cpp): so that nobody beside the park looks into nothing, a belt of the same plain goes round it, at its level
    { const Col land = fields_far(); const double Y = -0.70, R = 180, zs = BANK_W[NRIVER - 1].z, zn = BANK_E[NRIVER - 1].z;
      auto flat = [&](double ax, double az, double bx, double bz, double cx, double cz, double dx, double dz) { face(mb, G(ax, az, Y), G(bx, bz, Y), G(cx, cz, Y), G(dx, dz, Y), land, UP); };
      flat(BANK_W[0].x - 9 - R, z0 - R, west_of(z0) + 30 + R, z0 - R, west_of(z0) + 30 + R, z0, BANK_W[0].x - 9 - R, z0);                                                            // north of it
      flat(west_of(z0) + 30, z0, west_of(z0) + 30 + R, z0, west_of(zb) + 30 + R, zb, west_of(zb) + 30, zb);                                                                          // east
      for (int i = 0; i + 1 < NRIVER; i++) { const P2 a = BANK_W[i], b = BANK_W[i + 1]; flat(a.x - 9 - R, a.z, a.x - 9, a.z, b.x - 9, b.z, b.x - 9 - R, b.z); }                         // west, beyond the river
      const double xe = west_of(zb) + 30 + R; flat(-532, zb, xe, zb, xe, BANK_E[NBANK].z, BANK_E[NBANK].x + 9, BANK_E[NBANK].z);                                                       // south of Belmont Avenue
      for (int i = NBANK; i + 1 < NRIVER; i++) { const P2 a = BANK_E[i], b = BANK_E[i + 1]; flat(a.x + 9, a.z, xe, a.z, xe, b.z, b.x + 9, b.z); }
      const double xw = BANK_W[NRIVER - 1].x - 9 - R; flat(xw, zs, BANK_W[NRIVER - 1].x, zs, BANK_E[NRIVER - 1].x, zn, xw, zs + R); flat(BANK_E[NRIVER - 1].x, zn, xe, zn, xe, zs + R, xw, zs + R);
      const Col bk = K(0.31, 0.33, 0.20); const P2 a = BANK_W[0], b = BANK_E[0], c = BANK_W[NRIVER - 1], d = BANK_E[NRIVER - 1];                                                      // (the river's two ends)
      face(mb, G(a.x - 9, a.z, 0), G(b.x, b.z, 0), G(b.x, b.z, WATER_Y), G(a.x - 9, a.z, WATER_Y), bk, V3{0, 0, 1}); face(mb, G(c.x, c.z, Y), G(d.x, d.z, Y), G(d.x, d.z, WATER_Y), G(c.x, c.z, WATER_Y), bk, V3{0, 0, -1}); }
    // the lots: cars stood on cinders and asphalt
    const P2 lotS[] = {{-288, 684}, {-236, 662}, {-236, 894}, {-404, 894}, {-404, 838}, {-300, 832}, {-292, 800}};
    const P2 lotN[] = {{-484, 482}, {-440, 462}, {-392, 443}, {-362, 456}, {-324, 486}, {-320, 508}, {-352, 530}, {-468, 530}}, grove[] = {{-640, 642}, {-536, 636}, {-531, 690}, {-566, 684}, {-640, 668}};
    const P2 plaza[] = {{-324, 583}, {-244, 595}, {-228.1, 596}, {-227.1, 637}, {-240, 646}, {-286, 672}, {-304, 672}, {-322, 648}, {-330, 612}}, kid[] = {{-700, 598}, {-575, 598}, {-575, 604}, {-640, 616}, {-700, 618}};
    patch(mb, lotS, 7, ASPHALT, 1); patch(mb, lotN, 8, CINDER, 1); patch(mb, grove, 5, DIRT, 1); patch(mb, plaza, 9, PAVE, 1); patch(mb, kid, 5, DIRT, 1);
    // the midway and the roads
    path(mb, MIDWAY, 8, 14, PAVE, 2); path(mb, ROAD_E, 8, 10, PAVE, 2); path(mb, ROAD_M, 7, 9, PAVE, 2); path(mb, ROAD_W, 9, 10, PAVE, 2); path(mb, ROAD_R, 13, 11, PAVE, 2); path(mb, ROAD_B, 6, 8, PAVE, 2);
    for (int i = 0; i + 1 < 8; i++) take(m_min(MIDWAY[i].x, MIDWAY[i + 1].x), m_max(MIDWAY[i].x, MIDWAY[i + 1].x), m_min(MIDWAY[i].z, MIDWAY[i + 1].z) - 7, m_max(MIDWAY[i].z, MIDWAY[i + 1].z) + 7);
    take(-330, -231, 575, 672); take(-404, -231, 800, 890); take(-300, -231, 662, 890); take(-478, -324, 446, 530); take(-304, -292, 650, 780); take(-392, -300, 762, 784); take(-392, -378, 660, 770); take(-482, -392, 654, 668); take(-483, -469, 590, 830); take(-600, -478, 828, 846); take(-533, -510, 598, 800);
    for (int i = 0; i + 1 < 13; i++) for (int k = 0; k < 6; k++) { const double f = k / 6.0, x = ROAD_R[i].x + (ROAD_R[i + 1].x - ROAD_R[i].x) * f, z = ROAD_R[i].z + (ROAD_R[i + 1].z - ROAD_R[i].z) * f; take(x - 5, x + 5, z - 5, z + 5); }
}

// Belmont Avenue's bridge over the river: a low lift bridge, a truss on either side of the roadway, the keeper's house at its west end
// [its place and width from the photograph of 1938-39; its make ASSUMED: the city's bridges of that time]
void bridge(MeshBuilder& mb) {
    frame(-572, 909.25); const double L = 31, hw = 9.4, y0 = 0.25; const Col iron = K(0.30, 0.33, 0.30), dk = K(0.34, 0.34, 0.33);
    box(mb, -L, L, -hw - 1.35, hw + 1.35, -0.75, y0, iron, dk, true); for (int e = -1; e <= 1; e += 2) { box(mb, m_min(e * L, e * (L + 4.5)), m_max(e * L, e * (L + 4.5)), -hw - 1.6, hw + 1.6, FY, y0, STONE, dk); }      // the deck, its two abutments
    for (int e = -1; e <= 1; e += 2) {
        const int n = 12; auto top = [&](int k) { const double f = -1 + 2.0 * k / n; return y0 + 1.1 + 2.0 * (1 - f * f); }; const V3 o = S * (double)e;
        for (int k = 0; k < n; k++) { const double a = -28 + 56.0 * k / n, b = -28 + 56.0 * (k + 1) / n, v = e * hw; bar(mb, P(a, v, top(k)), P(b, v, top(k + 1)), 0.34, iron); strip(mb, P(a, v, y0 + 0.2), P(b, v, y0 + 0.2), 0.4, o, iron); strip(mb, P(a, v, y0), P(a, v, top(k)), 0.24, o, iron); strip(mb, P(k < n / 2 ? a : b, v, y0 + 0.2), P(k < n / 2 ? b : a, v, top(k < n / 2 ? k + 1 : k)), 0.18, o, iron); }
        strip(mb, P(28, e * hw, y0), P(28, e * hw, top(n)), 0.24, o, iron); for (int q = 0; q < 2; q++) strip(mb, P(-L - 4.5, e * (hw + 1.3), y0 + 0.55 + q * 0.5), P(L + 4.5, e * (hw + 1.3), y0 + 0.55 + q * 0.5), 0.08, o, iron);
        for (int k = 0; k <= 34; k++) strip(mb, P(-L - 4.5 + k * (2 * L + 9) / 34, e * (hw + 1.3), y0), P(-L - 4.5 + k * (2 * L + 9) / 34, e * (hw + 1.3), y0 + 1.1), 0.09, o, iron);
    }
    box(mb, -L - 4.6, -L - 0.4, -hw - 5.4, -hw - 1.6, FY, 4.2, BRICK, BRICK); { const double a = -L - 5.0, b = -L, c = -hw - 5.8, d = -hw - 1.2; const V3 r = P((a + b) / 2, (c + d) / 2, 6.0); tri(mb, P(a, c, 4.2), P(b, c, 4.2), r, RED, UP - S); tri(mb, P(a, d, 4.2), P(b, d, 4.2), r, RED, UP + S); tri(mb, P(a, c, 4.2), P(a, d, 4.2), r, RED, UP - E); tri(mb, P(b, c, 4.2), P(b, d, 4.2), r, RED, UP + E); face(mb, P(a, c, 4.2), P(b, c, 4.2), P(b, d, 4.2), P(a, d, 4.2), scale(BRICK, 0.6), UP * -1.0); }
    for (int k = 0; k < 2; k++) { plate(mb, -L - 4.0 + k * 1.9, -L - 2.7 + k * 1.9, -hw - 1.56, 1.6, 3.4, on(K(0.22, 0.24, 0.26), 60)); }
}

// ============================================================================================================================
// The Pair-O-Chutes
// ============================================================================================================================
// Twelve ribs about a ring; each an upright laced mast 0.45 m deep in its upper part whose outer chord runs out from about 44 m down to
// stand 10.6 m from the middle at the ground (photographs from the west, the north and the south-east); level rings every 4 m; two broad
// arms, each a truss that widens to a curved gallery with three stations, a parachute to each. By its foot and the shadow of its head on
// the photograph of 1938-39 and by the colour air view 61 to 67 m high; 64 m (210 ft) taken. The arms point 24 degrees north of east and
// opposite: worked out from four photographs, good to some ten degrees.
const double TOWER_X = -381, TOWER_Z = 804, TOWER_H = 64.0, ARM_DEG = 24;
double rib_in(double y) { static const double yy[5] = {0, 12, 26, 40, 64}, rr[5] = {7.3, 6.95, 6.5, 6.15, 5.95}; for (int i = 0; i < 4; i++) if (y <= yy[i + 1]) return rr[i] + (rr[i + 1] - rr[i]) * (y - yy[i]) / (yy[i + 1] - yy[i]); return rr[4]; }
double rib_out(double y) { static const double yy[8] = {0, 6, 12, 20, 28, 36, 44, 64}, rr[8] = {10.6, 9.65, 8.95, 8.15, 7.5, 6.98, 6.62, 6.4}; for (int i = 0; i < 7; i++) if (y <= yy[i + 1]) return rr[i] + (rr[i + 1] - rr[i]) * (y - yy[i]) / (yy[i + 1] - yy[i]); return rr[7]; }
const Col T_STEEL = on(K(0.21, 0.23, 0.22), 70), T_STEEL2 = on(K(0.17, 0.19, 0.18), 70);      // (lit from its foot after dark: a night photograph shows the steel bright against the sky)
void canopy(MeshBuilder& mb, double u, double v, double y, double r, Col c, double turn) {
    // an open parachute: eight gores, the seat under it on its lines
    const int n = FINE() ? 10 : 8; const double h = r * 0.62;
    for (int k = 0; k < n; k++) {
        const double a = 2 * PI * k / n + turn, b = 2 * PI * (k + 1) / n + turn, m = (a + b) / 2; const Col g = scale(c, k % 2 ? 1.0 : 0.88);
        const V3 p0 = P(u + r * m_cos(a), v + r * m_sin(a), y), p1 = P(u + r * m_cos(b), v + r * m_sin(b), y), q0 = P(u + r * 0.62 * m_cos(a), v + r * 0.62 * m_sin(a), y + h * 0.72), q1 = P(u + r * 0.62 * m_cos(b), v + r * 0.62 * m_sin(b), y + h * 0.72);
        const V3 o = H(m_cos(m), m_sin(m)); face(mb, p0, p1, q1, q0, g, o + UP * 0.4); tri(mb, q0, q1, P(u, v, y + h), g, o * 0.3 + UP);
        if (FINE() && k % 2 == 0) strip(mb, p0, P(u, v, y - r * 1.35), 0.03, o, IRON);
    }
    const double s = y - r * 1.35;                                        // the seat: a bench for two, its frame
    if (FINE()) { box(mb, u - 0.7, u + 0.7, v - 0.22, v + 0.22, s - 1.25, s - 1.15, RED, RED, true); box(mb, u - 0.7, u + 0.7, v + 0.18, v + 0.24, s - 1.15, s - 0.6, RED, RED); for (int e = -1; e <= 1; e += 2) stick(mb, P(u, v, s), P(u + e * 0.7, v, s - 1.15), 0.05, IRON); }
    else if (LV == 1) strip(mb, P(u - 0.7, v, s - 0.9), P(u + 0.7, v, s - 0.9), 0.6, S, RED);
}
void parachute_tower(MeshBuilder& mb) {
    frame(TOWER_X, TOWER_Z, ARM_DEG); take(-396, -366, 789, 819);
    const int N = 12; const double Hh = TOWER_H, step = FAR_() ? 16.0 : 4.0; const int rows = (int)(Hh / step + 0.5);
    auto at = [&](int k, double r, double y) { const double a = 2 * PI * (k + 0.5) / N; return P(r * m_cos(a), r * m_sin(a), y); };
    auto out = [&](double k) { const double a = 2 * PI * (k + 0.5) / N; return H(m_cos(a), m_sin(a)); };
    if (FAR_()) {
        // from kilometres off: its shaft as a half-clear drum of the lattice's own darkness, four ribs through it, its rings, its arms
        for (int k = 0; k < 6; k++) for (int j = 0; j < 3; j++) {
            static const double Y[4] = {0, 14, 34, 64}; const double y0 = Y[j], y1 = Y[j + 1], r0 = (rib_in(y0) + rib_out(y0)) / 2, r1 = (rib_in(y1) + rib_out(y1)) / 2;
            veil(mb, at(2 * k, r0, y0), at(2 * k + 2, r0, y0), at(2 * k + 2, r1, y1), at(2 * k, r1, y1), K(0.15, 0.17, 0.16), 0.36, out(2 * k + 1), 3);
        }
        for (int k = 0; k < 6; k++) for (int j = 0; j < 3; j++) { static const double Y[4] = {0, 14, 34, 64}; strip(mb, at(2 * k, rib_out(Y[j]), Y[j]), at(2 * k, rib_out(Y[j + 1]), Y[j + 1]), 0.75, out(2 * k), T_STEEL, 2); }
    } else {
        for (int k = 0; k < N; k++) {
            const V3 o = out(k), t = cross(o, UP); const double cw = FINE() ? 0.24 : 0.5;
            for (int j = 0; j < rows; j++) {
                const double y0 = j * step, y1 = y0 + step; const V3 a0 = at(k, rib_in(y0), y0), a1 = at(k, rib_in(y1), y1), b0 = at(k, rib_out(y0), y0), b1 = at(k, rib_out(y1), y1);
                strip(mb, a0, a1, cw, o, T_STEEL2, 2); strip(mb, b0, b1, cw, o, T_STEEL, 2);
                if (FINE()) { strip(mb, a0, a1, cw * 0.8, t, T_STEEL2, 2); strip(mb, b0, b1, cw * 0.8, t, T_STEEL, 2); }
                if (FINE() || j < 9) strip(mb, j % 2 ? a0 : b0, j % 2 ? b1 : a1, FINE() ? 0.09 : 0.16, t, T_STEEL2, 2);      // the rib's lacing
                if (FINE()) strip(mb, j % 2 ? b0 : a0, j % 2 ? a1 : b1, 0.09, t, T_STEEL2, 2);
                // the ring at the panel's head, and the ties between two ribs
                const V3 c1 = at(k + 1, rib_in(y1), y1), d1 = at(k + 1, rib_out(y1), y1), d0 = at(k + 1, rib_out(y0), y0); const V3 om = out(k + 0.5);
                strip(mb, a1, c1, FINE() ? 0.18 : 0.26, om, T_STEEL2, 2); if (y1 <= 40) strip(mb, b1, d1, FINE() ? 0.18 : 0.26, om, T_STEEL, 2);
                if (y1 <= 40 && (FINE() || j % 2 == k % 2)) strip(mb, b0, d1, FINE() ? 0.06 : 0.12, om, T_STEEL2, 2);
                if (y1 <= 40 && FINE()) strip(mb, d0, b1, 0.06, om, T_STEEL2, 2);
                if (!FINE() && j % 2 == 0) veil(mb, a0, at(k + 1, rib_in(y0), y0), at(k + 1, rib_in(y1 + step), y1 + step), at(k, rib_in(y1 + step), y1 + step), K(0.14, 0.16, 0.15), 0.24, om, 3);
            }
            if (FINE()) { strip(mb, at(k, rib_out(0), -0.4), at(k, rib_out(0), 0.5), 1.0, o, K(0.62, 0.61, 0.57)); strip(mb, at(k, rib_out(0), -0.4), at(k, rib_out(0), 0.5), 1.0, t, K(0.62, 0.61, 0.57)); }      // its footing
        }
    }
    // the head: the machinery's two heavy rings, the deck with its rail, the spokes of its open roof up to the flagpole
    const int hs = FAR_() ? 6 : 12;
    drum(mb, 0, 0, 6.5, 6.5, Hh - 5.2, Hh - 4.4, hs, T_STEEL2, PI / 12, 2); drum(mb, 0, 0, 6.6, 6.6, Hh - 0.5, Hh + 0.3, hs, T_STEEL2, PI / 12, 2);
    if (!FAR_()) { disc(mb, 0, 0, 1.2, 6.5, Hh, hs, T_STEEL2, PI / 12, false, 2); disc(mb, 0, 0, 1.2, 6.5, Hh - 0.06, hs, T_STEEL2, PI / 12, true, 2);
        for (int k = 0; k < N; k++) { strip(mb, at(k, 6.5, Hh + 0.3), at(k, 0.3, Hh + 2.6), 0.14, UP, T_STEEL, 2); if (FINE()) { strip(mb, at(k, 6.55, Hh + 1.2), at(k + 1, 6.55, Hh + 1.2), 0.08, out(k + 0.5), T_STEEL, 2); stick(mb, at(k, 6.55, Hh), at(k, 6.55, Hh + 1.2), 0.08, T_STEEL, 2); } } }
    stick(mb, P(0, 0, Hh), P(0, 0, Hh + 9.5), FAR_() ? 0.4 : 0.16, K(0.80, 0.80, 0.76)); if (!FAR_()) { tri(mb, P(0, 0, Hh + 9.3), P(0, 0, Hh + 7.9), P(2.6, 0.5, Hh + 8.3), RED, S); tri(mb, P(0, 0.02, Hh + 9.3), P(0, 0.02, Hh + 7.9), P(2.6, 0.52, Hh + 8.3), RED, S * -1.0); }
    if (FINE()) {                                                         // the lift up its middle
        for (int e = 0; e < 4; e++) stick(mb, P(e % 2 ? 1.1 : -1.1, e / 2 ? 1.1 : -1.1, 0), P(e % 2 ? 1.1 : -1.1, e / 2 ? 1.1 : -1.1, Hh), 0.12, T_STEEL2, 2);
        for (int j = 1; j < 32; j++) for (int e = 0; e < 4; e++) strip(mb, P(e % 2 ? 1.1 : -1.1, e < 2 ? -1.1 : 1.1, j * 2.0), P(e == 0 || e == 3 ? 1.1 : -1.1, e == 0 || e == 2 ? -1.1 : 1.1, j * 2.0), 0.08, UP, T_STEEL2, 2);
        box(mb, -0.9, 0.9, -0.9, 0.9, 27.0, 29.4, K(0.30, 0.31, 0.30), IRON, true);
    }
    // the two arms
    for (int sd = 1; sd >= -1; sd -= 2) {
        const double CU = 11.5, R = 8.5; auto arc = [&](double phi, double r, double y) { return P(sd * (CU + r * m_cos(phi)), sd * r * m_sin(phi), y); };
        const double yt0 = Hh - 0.3, yb0 = Hh - 5.0, yt = Hh - 1.3, yb = Hh - 2.9, ph[3] = {-1.08, 0, 1.08};
        const int na = FAR_() ? 3 : FINE() ? 12 : 6; const double A = 1.45, w1 = FAR_() ? 0.8 : FINE() ? 0.20 : 0.34, w2 = FAR_() ? 0.5 : FINE() ? 0.10 : 0.18;
        for (int k = 0; k < na; k++) {                                    // the curved gallery: a floor, two rails
            const double p0 = -A + 2 * A * k / na, p1 = -A + 2 * A * (k + 1) / na, pm = (p0 + p1) / 2; const V3 o = H(sd * m_cos(pm), sd * m_sin(pm));
            face(mb, arc(p0, R - 0.5, yb), arc(p1, R - 0.5, yb), arc(p1, R + 0.5, yb), arc(p0, R + 0.5, yb), T_STEEL2, UP, 2);
            strip(mb, arc(p0, R + 0.5, yb + 0.2), arc(p1, R + 0.5, yb + 0.2), w1 * 1.3, o, T_STEEL2, 2); strip(mb, arc(p0, R + 0.5, yt), arc(p1, R + 0.5, yt), w1 * 0.8, o, T_STEEL, 2);
            if (!FAR_()) { strip(mb, arc(p0, R + 0.5, yb), arc(p0, R + 0.5, yt), w2, o, T_STEEL, 2); strip(mb, arc(p0, R + 0.5, yb), arc(p1, R + 0.5, yt), w2, o, T_STEEL, 2); }
            if (!FINE()) veil(mb, arc(p0, R + 0.4, yb), arc(p1, R + 0.4, yb), arc(p1, R + 0.4, yt), arc(p0, R + 0.4, yt), K(0.14, 0.16, 0.15), 0.40, o, 3);
        }
        for (int j = 0; j < 5; j++) {                                     // the trusses out from the tower: five, fanned
            const double f = (j - 2) / 2.0, a0 = f * 0.92, u0 = 6.35 * m_cos(a0), v0 = 6.35 * m_sin(a0); const double p1 = f * A;
            auto T = [&](double s, bool top) { const V3 a = P(sd * u0, sd * v0, top ? yt0 : yb0), b = arc(p1, R, top ? yt : yb); return mix(a, b, s); };
            if (FAR_() && j % 2) continue;
            strip(mb, T(0, true), T(1, true), w1, UP, T_STEEL, 2); strip(mb, T(0, false), T(1, false), w1, UP, T_STEEL2, 2);
            const V3 across = cross(normalize(T(1, true) - T(0, true)), UP); if (!FAR_()) { strip(mb, T(0, true), T(1, true), w1, across, T_STEEL, 2); strip(mb, T(0, false), T(1, false), w1, across, T_STEEL2, 2); }
            const int np = FAR_() ? 0 : 4; for (int q = 0; q < np; q++) { const double s0 = (double)q / np, s1 = (double)(q + 1) / np; strip(mb, T(s0, q % 2 == 0), T(s1, q % 2 != 0), w2, across, T_STEEL, 2); strip(mb, T(s1, true), T(s1, false), w2, across, T_STEEL, 2);
                if (j < 4 && q > 0) { const double f2 = (j - 1) / 2.0, a2 = f2 * 0.92; const V3 a = P(sd * 6.35 * m_cos(a2), sd * 6.35 * m_sin(a2), yb0), b = arc(f2 * A, R, yb); strip(mb, T(s0, false), mix(a, b, s0), w2, UP, T_STEEL2, 2); if (FINE()) strip(mb, T(s0, false), mix(a, b, s1), w2, UP, T_STEEL2, 2); } }
            if (!FINE()) veil(mb, T(0, false), T(1, false), T(1, true), T(0, true), K(0.14, 0.16, 0.15), FAR_() ? 0.45 : 0.22, across, 3);
        }
        for (int j = 0; j < 3; j++) {                                     // the three stations: an outrigger, its cross arm, the wires down to the ground, a parachute
            const double p = ph[j]; const V3 o = H(sd * m_cos(p), sd * m_sin(p)), t = cross(o, UP), tip = arc(p, R + 4.4, yb + 0.35);
            for (int e = -1; e <= 1; e++) strip(mb, arc(p, R + 0.5, e ? yb : yt) + t * (e * 0.9), tip, w1, e ? UP : t, T_STEEL, 2);
            const V3 m = arc(p, R + 2.6, yb + 0.1); strip(mb, m - t * 2.7, m + t * 2.7, w1 * 1.2, UP, T_STEEL2, 2); strip(mb, m - t * 2.7, m + t * 2.7, w1, o, T_STEEL2, 2);
            const double cu = sd * (CU + (R + 2.6) * m_cos(p)), cv = sd * (R + 2.6) * m_sin(p);
            static const double AT[2][3] = {{40.0, 52.5, 6.2}, {24.0, 6.2, 55.0}};
            canopy(mb, cu, cv, AT[sd > 0 ? 0 : 1][j], 3.3, on(j == 1 ? K(0.88, 0.86, 0.78) : K(0.90, 0.72, 0.30), 150), p);
            if (FINE()) { for (int e = 0; e < 6; e++) { const double a = 2 * PI * e / 6; const V3 g = P(cu + 3.7 * m_cos(a), cv + 3.7 * m_sin(a), 0.1), h = P(cu + 2.4 * m_cos(a), cv + 2.4 * m_sin(a), yb); veil(mb, g, g + t * 0.06, h + t * 0.06, h, IRON, 0.42, o); }
                disc(mb, cu, cv, 0, 3.4, 0.16, 12, K(0.34, 0.30, 0.24)); drum(mb, cu, cv, 3.4, 3.4, -0.2, 0.16, 12, K(0.30, 0.27, 0.22)); }
        }
    }
    if (FAR_()) return;
    // its yard: a fence of white panels with dark lozenges, the ticket house, its name in lights toward the lagoon [the fence and the sign from photographs; their places ESTIMATED]
    frame(TOWER_X, TOWER_Z); const int nf = 20;
    for (int k = 0; k < nf; k++) {
        const double a0 = 2 * PI * k / nf, a1 = 2 * PI * (k + 1) / nf, am = (a0 + a1) / 2; if (k == 14 || k == 15) continue;      // (the way in, on the north)
        const V3 o = H(m_cos(am), m_sin(am)), a = P(17.5 * m_cos(a0), 17.5 * m_sin(a0), 0), b = P(17.5 * m_cos(a1), 17.5 * m_sin(a1), 0);
        face(mb, a, b, b + UP * 1.5, a + UP * 1.5, WHITE, o); face(mb, a - o * 0.05, b - o * 0.05, b - o * 0.05 + UP * 1.5, a - o * 0.05 + UP * 1.5, scale(WHITE, 0.8), o * -1.0); face(mb, a + UP * 1.5, b + UP * 1.5, b - o * 0.05 + UP * 1.5, a - o * 0.05 + UP * 1.5, WHITE, UP);
        if (FINE()) { const V3 m = (a + b) * 0.5 + o * 0.03 + UP * 0.78, t = normalize(b - a); face(mb, m - t * 0.7, m - UP * 0.42, m + t * 0.7, m + UP * 0.42, K(0.20, 0.22, 0.26), o); bar(mb, a, a + UP * 1.65, 0.14, RED); }
    }
    box(mb, -4.6, 4.6, -18.6, -16.2, 0, 2.9, on(WHITE, 40), RED); box(mb, -5.4, 5.4, -19.8, -15.8, 2.9, 3.25, RED, ORANGE, true);
    box(mb, -5.9, 5.9, -19.42, -19.28, 3.25, 4.95, K(0.12, 0.14, 0.30), WHITE);
    word(mb, P(0, -19.46, 3.62), E * -1.0, S * -1.0, "PAIR-O-CHUTES", 0.95, 0.13, BULB, 1, 1.9); lights(mb, P(-5.9, -19.45, 5.02), P(5.9, -19.45, 5.02), 0.4, S * -1.0);
    if (FINE()) for (int k = 0; k < 2; k++) face(mb, P(-3.4 + k * 4.0, -18.63, 0.9), P(-0.6 + k * 4.0, -18.63, 0.9), P(-0.6 + k * 4.0, -18.63, 2.3), P(-3.4 + k * 4.0, -18.63, 2.3), on(K(0.20, 0.19, 0.16), 0), S * -1.0);
}

// ============================================================================================================================
// The coasters
// ============================================================================================================================
// A track is given by places along its course: x and z of the plan and the height of its rails; it runs through them in order and back to
// the first. The outlines, the turns and the highest points are from the air views; what lies between is a course such a ride could have
// taken [ESTIMATED], the hills lower as they go.
struct Pt { float x, z, h; };
struct Smp { V3 p, t, r; double s, k; };                          // a place on a track: its rails' top, the way it runs (level), to the right of that, how far along, how sharply it turns (right positive)
double course(const Pt* q, int n, double ds, Vec<Smp>& o) {
    Vec<V3> f; const int sub = 10;
    auto Q = [&](int i) { const Pt& p = q[((i % n) + n) % n]; return V3{p.x, p.h, p.z}; };
    auto D = [&](int i) { V3 d = Q(i + 1) - Q(i); d.y = 0; return m_max(0.5, length(d)); };
    auto T = [&](int i) {                                          // the way through a place, by the two pieces beside it
        const double a = D(i - 1), b = D(i); const V3 u = (Q(i) - Q(i - 1)) * (1 / a), v = (Q(i + 1) - Q(i)) * (1 / b); V3 t = (u * b + v * a) * (1 / (a + b));
        if (u.y * v.y <= 0) t.y = 0; return t; };
    for (int i = 0; i < n; i++) { const V3 a = Q(i), b = Q(i + 1); const double d = D(i); const V3 m0 = T(i) * d, m1 = T(i + 1) * d;
        for (int j = 0; j < sub; j++) { const double t = (double)j / sub, t2 = t * t, t3 = t2 * t; V3 p = a * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + b * (3 * t2 - 2 * t3) + m1 * (t3 - t2); p.y = m_max(1.0, p.y); f.push(p); } }
    double L = 0; for (int i = 0; i < f.n; i++) L += length(f[(i + 1) % f.n] - f[i]);
    const int m = (int)m_max(8.0, m_floor(L / ds + 0.5)); const double st = L / m; int i = 0; double at = 0, seg = length(f[1] - f[0]);
    for (int k = 0; k < m; k++) {
        const double s = k * st; while (at + seg < s && i + 1 < f.n) { at += seg; i++; seg = length(f[(i + 1) % f.n] - f[i]); }
        const V3 p = mix(f[i], f[(i + 1) % f.n], m_clamp((s - at) / m_max(seg, 1e-6), 0, 1)); o.push(Smp{G(p.x, p.z, p.y), {0, 0, 0}, {0, 0, 0}, s, 0});
    }
    for (int k = 0; k < m; k++) { V3 t = o[(k + 1) % m].p - o[(k + m - 1) % m].p; t.y = 0; t = normalize(t); o[k].t = t; o[k].r = cross(t, UP); }
    for (int k = 0; k < m; k++) o[k].k = dot(o[(k + 1) % m].t - o[(k + m - 1) % m].t, o[k].r) / (2 * st);
    f.release(); return st;
}
double bank_of(const Vec<Smp>& c, int i) { const int n = c.n; double k = 0; for (int j = -1; j <= 1; j++) k += c[(i + j + n) % n].k / 3; return m_clamp(k * 8.0, -0.62, 0.62); }
// a coaster on its trestle. HW: half from post to post. lit0, lit1: how high its rails stand where bulbs follow them after dark (none below)
const double HW = 1.45;
void coaster(MeshBuilder& mb, const Pt* q, int nq, double litOver, Col wood = TIMBER) {
    Vec<Smp> c; const double st = course(q, nq, FAR_() ? 15.0 : FINE() ? 3.05 : 6.2, c); const int n = c.n; const double g0 = C0.y;      // (g0: the ground)
    auto A = [&](int i, double o, double dy) { const Smp& s = c[(i % n + n) % n]; return s.p + s.r * o + UP * (dy - o * m_tan(bank_of(c, (i % n + n) % n))); };
    if (FAR_()) {
        for (int i = 0; i < n; i++) { const V3 a = c[i].p, b = c[(i + 1) % n].p; const double ha = a.y - g0, hb = b.y - g0; if (ha < 3.2 && hb < 3.2) continue;
            veil(mb, V3{a.x, g0, a.z}, V3{b.x, g0, b.z}, b - UP * 0.4, a - UP * 0.4, wood, 0.34, c[i].r); veil(mb, a - UP * 0.4, b - UP * 0.4, b + UP * 1.0, a + UP * 1.0, scale(wood, 0.96), 0.72, c[i].r); }
        c.release(); return;
    }
    for (int i = 0; i < n; i++) TAKEN.push(Spot{(float)(c[i].p.x - C0.x - 495 - 2.6), (float)(c[i].p.x - C0.x - 495 + 2.6), (float)(c[i].p.z - C0.z + 650 - 2.6), (float)(c[i].p.z - C0.z + 650 + 2.6)});
    // where each post's foot stands: under the rails' edge, or as far out from it as it takes to clear a lower track that passes under
    Vec<float> foot; for (int i = 0; i < n; i++) for (int e = -1; e <= 1; e += 2) {
        double o = HW; const int skip = (int)(14 / st) + 1;
        for (int tries = 0; tries < 7; tries++, o += 0.75) {
            const V3 f = c[i].p + c[i].r * (e * o); bool clear = true;
            for (int j = 0; j < n && clear; j++) { const int d0 = i > j ? i - j : j - i, d = d0 < n - d0 ? d0 : n - d0; if (d < skip || c[j].p.y > c[i].p.y - 2.2) continue; const double dx = c[j].p.x - f.x, dz = c[j].p.z - f.z; if (dx * dx + dz * dz < 1.95 * 1.95) clear = false; }
            if (clear) break;
        }
        foot.push((float)o);
    }
    auto post = [&](int i, int e, double y) {                      // a post's line at the height y over the ground: from its foot up to the rails' edge
        const int k = (i % n + n) % n; const double top = c[k].p.y - g0, f = m_clamp(y / m_max(top, 0.5), 0, 1), o = foot[k * 2 + (e > 0)] + (HW - foot[k * 2 + (e > 0)]) * f;
        V3 p = c[k].p + c[k].r * (e * o); p.y = g0 + y; return p; };
    const double lev = FINE() ? 3.6 : 7.2, pw = FINE() ? 0.16 : 0.30, lw = FINE() ? 0.14 : 0.26; const Col dim = scale(wood, 0.93);
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n; const Smp& s = c[i]; const double h = s.p.y - g0, h2 = c[j].p.y - g0; const V3 slant = normalize(s.t + s.r);
        // the bent: two posts up to the handrail, a cap under the rails, ledgers and braces across it
        for (int e = -1; e <= 1; e += 2) {
            const V3 a = post(i, e, -0.3), b = A(i, e * HW, 0.95); strip(mb, a, b, pw, slant, wood); if (FINE()) strip(mb, a, b, pw, normalize(s.t - s.r), dim);
            // on a tall bent a raking leg outside each post
            if (h > 7.5 && (FINE() || i % 2 == 0)) { const double o = foot[i * 2 + (e > 0)] + 0.20 * h; V3 f = s.p + s.r * (e * o); f.y = g0 - 0.2; strip(mb, f, post(i, e, h * 0.78), pw, slant, dim); if (FINE()) strip(mb, f, post(i, e, h * 0.78), pw * 0.8, s.r, dim); }
        }
        strip(mb, A(i, -HW - 0.15, -0.32), A(i, HW + 0.15, -0.32), FINE() ? 0.26 : 0.30, s.t, wood);
        const int nl = (int)((h - 0.9) / lev);
        for (int k = 1; k <= nl; k++) {
            const double y = k * lev, y0 = (k - 1) * lev + 0.15; strip(mb, post(i, -1, y), post(i, 1, y), lw, s.t, wood);
            if (FINE()) strip(mb, post(i, (i + k) % 2 ? -1 : 1, y0), post(i, (i + k) % 2 ? 1 : -1, y), 0.10, s.t, dim);
        }
        if (FINE() && h - nl * lev > 1.6) strip(mb, post(i, i % 2 ? -1 : 1, nl * lev + 0.15), post(i, i % 2 ? 1 : -1, h - 0.4), 0.10, s.t, dim);
        // along the track: ledgers from bent to bent, a brace in each bay
        const int both = (int)((m_min(h, h2) - 0.4) / lev);
        for (int e = -1; e <= 1; e += 2) {
            for (int k = 1; k <= both; k++) strip(mb, post(i, e, k * lev), post(j, e, k * lev), lw, s.r, wood);
            for (int k = 0; k <= both; k++) { const double ya = k * lev + 0.15, yb = (k + 1) * lev; const bool up = (i + k) % 2 == 0; const double top = m_min(yb, (up ? h2 : h) - 0.4); if (top - ya < 1.0) continue; strip(mb, post(up ? i : j, e, ya), post(up ? j : i, e, top), FINE() ? 0.10 : 0.16, s.r, dim); }
            // the plank along the rails' edge and the two handrails
            strip(mb, A(i, e * HW, FINE() ? 0.12 : 0.18), A(j, e * HW, FINE() ? 0.12 : 0.18), FINE() ? 0.24 : 0.55, s.r, wood); strip(mb, A(i, e * HW, 0.92), A(j, e * HW, 0.92), FINE() ? 0.11 : 0.17, s.r, wood);
            if (FINE()) strip(mb, A(i, e * HW, 0.54), A(j, e * HW, 0.54), 0.08, s.r, wood);
            if (!FINE() && h + h2 > 3.0) { const V3 a = post(i, e, 0), b = post(j, e, 0); veil(mb, a, b, post(j, e, h2), post(i, e, h), wood, 0.30, s.r * (double)e); }
            if (litOver > 0 && h > litOver && h2 > litOver) lights(mb, A(i, e * HW, 1.04), A(j, e * HW, 1.04), 1.5, s.r * (double)e, 0.08);
        }
        // the track: rails on their planks, the ties under them (from farther off one dark band)
        if (FINE()) {
            for (int e = -1; e <= 1; e += 2) { const V3 a0 = A(i, e * 0.60 - 0.13, 0), a1 = A(i, e * 0.60 + 0.13, 0), b0 = A(j, e * 0.60 - 0.13, 0), b1 = A(j, e * 0.60 + 0.13, 0); face(mb, a0, b0, b1, a1, RAIL, UP); strip(mb, A(i, e * 0.60, -0.10), A(j, e * 0.60, -0.10), 0.18, s.r, TRACK); }
            for (int k = 0; k < 3; k++) { const double f = (k + 0.5) / 3; strip(mb, mix(A(i, -1.35, -0.16), A(j, -1.35, -0.16), f), mix(A(i, 1.35, -0.16), A(j, 1.35, -0.16), f), 0.22, UP, TIE); }
            face(mb, A(i, 0.98, -0.08), A(j, 0.98, -0.08), A(j, 1.42, -0.08), A(i, 1.42, -0.08), scale(TIE, 1.05), UP);      // the walk beside it
        } else face(mb, A(i, -1.0, -0.05), A(j, -1.0, -0.05), A(j, 1.0, -0.05), A(i, 1.0, -0.05), TRACK, UP);
    }
    foot.release(); c.release();
}
// the cars of a train standing on a track, from the place s0 on (metres along it), as long as `cars` of them
void train(MeshBuilder& mb, const Pt* q, int nq, double s0, int cars, double len, Col body, Col trim) {
    if (!FINE()) return;
    Vec<Smp> c; const double st = course(q, nq, 1.0, c); const int n = c.n;
    for (int k = 0; k < cars; k++) {
        const int i = ((int)((s0 + k * len) / st) % n + n) % n, j = (i + 2) % n, h = (i + n - 2) % n; const V3 o = c[i].p; const V3 t = normalize(c[j].p - c[h].p), r = c[i].r, up = cross(r, t);
        auto Q = [&](double a, double b, double y) { return o + t * a + r * b + up * y; }; const double L = len * 0.45, W = 0.78;
        for (int e = -1; e <= 1; e += 2) { face(mb, Q(-L, e * W, 0.12), Q(L, e * W, 0.12), Q(L, e * W, 0.75), Q(-L, e * W, 0.75), body, r * (double)e); face(mb, Q(-L, e * W, 0.52), Q(L, e * W, 0.52), Q(L, e * (W + 0.02), 0.62), Q(-L, e * (W + 0.02), 0.62), trim, r * (double)e); }
        face(mb, Q(L, -W, 0.12), Q(L, W, 0.12), Q(L - 0.1, W, 0.85), Q(L - 0.1, -W, 0.85), k == cars - 1 ? trim : body, t); face(mb, Q(-L, -W, 0.12), Q(-L, W, 0.12), Q(-L, W, 1.1), Q(-L, -W, 1.1), body, t * -1.0);
        face(mb, Q(-L, -W, 0.42), Q(L, -W, 0.42), Q(L, W, 0.42), Q(-L, W, 0.42), K(0.30, 0.14, 0.12), up); face(mb, Q(-L, -W, 1.1), Q(-L, W, 1.1), Q(-L + 0.18, W, 0.45), Q(-L + 0.18, -W, 0.45), K(0.35, 0.16, 0.13), t);
    }
    c.release();
}
// The Bobs (1924, F. A. Church and Prior): its lift runs up from the river road beside the station to the crest, over the top and down the
// south side to the banked bowl by the road, back up to the loop at the north-east corner, down the north side to the low loop, round the
// corner again lower, and home between the two (the air views from the river and from over Western Avenue)
const Pt BOBS[] = {{-600, 771, 3}, {-609, 777.5f, 3}, {-618, 783.5f, 3}, {-627, 786.5f, 2.8f}, {-633.5f, 783, 2.8f}, {-636, 776, 2.8f}, {-632, 769, 3.2f}, {-624, 765.8f, 4.4f},
    {-600, 756.3f, 10.4f}, {-578, 747.6f, 16.2f}, {-560, 740.5f, 20.4f}, {-552, 738.3f, 21}, {-544.5f, 741, 20.8f}, {-541, 749, 20}, {-545, 758, 18}, {-554, 764.5f, 13}, {-565, 770.5f, 6}, {-577, 777.5f, 2.2f}, {-590, 785, 2},
    {-602, 791, 3}, {-611, 797, 4.8f}, {-614.5f, 807, 7.5f}, {-608, 815.5f, 10.5f}, {-597, 817.5f, 12.6f}, {-587.5f, 812, 13}, {-583, 801.5f, 12}, {-577.5f, 790.5f, 8.5f}, {-569, 781, 6}, {-557, 774.5f, 6.5f}, {-544, 768, 9}, {-533.5f, 758, 12}, {-528, 744.5f, 14.8f},
    {-526.5f, 730, 16.6f}, {-529, 716, 17.2f}, {-537, 706, 17.3f}, {-549, 703, 17}, {-560, 708, 15}, {-570, 717, 8.5f}, {-581, 725, 3.6f}, {-594, 732, 1.8f}, {-608, 738, 1.8f}, {-622, 741.5f, 3}, {-635, 744.5f, 5}, {-642, 751.5f, 6}, {-641, 759.5f, 6}, {-632, 761.5f, 5},
    {-621, 756, 3.6f}, {-608, 749.5f, 3}, {-594, 743.5f, 5.4f}, {-579, 736.5f, 7.4f}, {-565, 728.5f, 9.4f}, {-554, 720, 11}, {-546, 716.5f, 11.6f}, {-538.5f, 719.5f, 11.8f}, {-535.5f, 728, 11.4f}, {-539, 738.5f, 10}, {-546.5f, 748, 7.4f}, {-558, 754.5f, 4.6f}, {-572, 758.5f, 2.8f}, {-586, 763.5f, 2.8f}};
// The Silver Flash (the Pippin of 1921): from its station at the plaza's corner up along the plaza to the crest behind the gate, round the
// corner and away north beside Western Avenue, out past the parking lot to its far loop by the school's fence and back
const Pt FLASH[] = {{-317, 574.5f, 2.5f}, {-310.5f, 579, 2.6f}, {-302, 580.3f, 3}, {-295, 581, 4.6f}, {-278, 582.4f, 10.4f}, {-263, 583.6f, 16}, {-256, 584, 17.3f}, {-247, 582, 16.6f}, {-242, 575, 14.4f}, {-242, 565, 13.2f}, {-244.5f, 554, 14.2f}, {-248.5f, 540, 9}, {-254, 528, 3}, {-263, 517, 2.4f},
    {-276, 506, 8.5f}, {-290, 494, 3}, {-303, 483, 8}, {-317, 470, 2.6f}, {-332, 456, 7}, {-348, 445, 2.6f}, {-365, 435.5f, 6}, {-383, 428.5f, 2.6f}, {-400, 424, 5.2f}, {-418, 420.5f, 3.4f}, {-436, 421.5f, 5}, {-450, 427, 6}, {-454, 437, 6}, {-445, 445, 5}, {-432, 443, 3.4f},
    {-418, 434, 2.8f}, {-400, 432.5f, 5}, {-383, 437, 2.4f}, {-367, 443.5f, 4.8f}, {-351, 453, 2.4f}, {-335, 464, 4.8f}, {-320, 478, 2.4f}, {-307, 490, 4.8f}, {-296, 501.5f, 2.6f}, {-291, 512, 4}, {-295, 525, 5.5f}, {-301, 540, 4}, {-307, 553, 3}, {-314, 563, 2.6f}};
// The Blue Streak (the Skyrocket of 1923; rebuilt as the Fireball in 1959): beside the midway, its lift up to the great turn at its east
// end; then west behind the booths and north round the park office to its loop by the school's fence, and back
const Pt STREAK[] = {{-429, 562.5f, 2.8f}, {-414, 568.5f, 2.8f}, {-403, 573, 3}, {-395, 574.4f, 4}, {-380, 572, 10.6f}, {-366, 569.6f, 16.8f}, {-358, 568, 18.6f}, {-350.5f, 565, 18.8f}, {-346.5f, 559, 18.3f}, {-349, 553.5f, 17.2f}, {-357, 551, 15.6f}, {-368, 550.5f, 9.6f}, {-381, 551, 3.4f}, {-395, 551.5f, 2.4f},
    {-411, 552, 8.4f}, {-427, 551.8f, 2.8f}, {-443, 550.6f, 2.4f}, {-458, 548, 7.2f}, {-471, 542.5f, 5.4f}, {-483, 533, 2.8f}, {-493, 521, 2.4f}, {-501.5f, 507.5f, 7}, {-507, 492, 3.6f}, {-510, 476, 2.8f}, {-512, 460, 6}, {-514, 445, 8.2f}, {-510, 431, 8.4f}, {-499, 421, 8}, {-486, 418, 6.4f},
    {-475, 423, 5}, {-471, 433, 4}, {-477, 443, 3.4f}, {-489, 448, 3}, {-499, 454, 3}, {-503, 465, 5.6f}, {-502, 479, 2.8f}, {-498.5f, 493, 2.4f}, {-493, 506, 5}, {-485, 517.5f, 2.8f}, {-475, 527.5f, 2.4f}, {-464, 535.5f, 5}, {-456.5f, 543.5f, 3.6f}, {-451, 551.5f, 3}, {-442, 558, 2.8f}};
// The Comet (the Big Dipper of 1920): the high turn over its station at the midway's west end, then out along the river road to its loop
// at the grove's far corner and back
const Pt COMET[] = {{-699, 576, 2.5f}, {-704, 560, 2.5f}, {-710, 543, 2.5f}, {-717, 526, 2.5f}, {-723, 512, 2.6f}, {-730, 505, 2.7f}, {-738, 506, 2.8f}, {-742, 514, 3}, {-741, 521, 3.8f}, {-734, 541, 10.6f}, {-727, 561, 16.8f}, {-723.5f, 571, 17.3f}, {-725, 580.5f, 17}, {-733, 585.5f, 16.4f}, {-741.5f, 581, 15.4f}, {-746, 571, 13.6f},
    {-750, 555, 7}, {-754, 539, 2.8f}, {-758, 522, 2.4f}, {-763, 503, 9}, {-768, 485, 3}, {-772, 468, 2.4f}, {-777, 450, 7.6f}, {-783, 430, 2.6f}, {-788, 410, 6.2f}, {-793, 390, 2.4f}, {-799, 369, 5.6f}, {-805, 348, 2.4f}, {-810, 328, 5}, {-815, 309, 6.6f}, {-814.5f, 295, 7}, {-806.5f, 287.5f, 7}, {-797, 290.5f, 6}, {-792, 302, 4.4f},
    {-788, 322, 2.4f}, {-784, 342, 4.8f}, {-780, 362, 2.4f}, {-777, 382, 4.4f}, {-773, 402, 2.4f}, {-768, 422, 4.4f}, {-763, 442, 2.4f}, {-758, 461, 4}, {-752, 477, 2.4f}, {-742, 489, 2.6f}, {-729, 494, 4}, {-716, 500, 3}, {-706, 512, 2.5f}, {-698, 529, 4}, {-692, 547, 2.5f}, {-687.5f, 564, 2.5f}, {-685.5f, 577, 2.5f}, {-690, 584.5f, 2.5f}, {-696, 583, 2.5f}};
// The Greyhound (the Gee Whiz of 1912): from its temple-fronted station its lift southward, the high turn at the Belmont Avenue end, up to
// the turn over the station, and twice more down and back, lower
const Pt GREYHOUND[] = {{-458, 676.5f, 2.4f}, {-446, 676.8f, 2.4f}, {-436, 678.5f, 2.5f}, {-430.5f, 684.5f, 2.5f}, {-431.5f, 693, 2.6f}, {-437, 702, 2.8f}, {-440.5f, 711, 3.4f}, {-440, 730, 10}, {-438.5f, 742, 14.4f}, {-437.5f, 750, 15.6f}, {-436.5f, 760, 13}, {-435.5f, 776, 4}, {-435, 790, 2.4f}, {-436, 811, 8}, {-438, 829, 2.8f}, {-440, 844, 5.2f},
    {-443, 861, 12}, {-445, 876, 16}, {-441, 888, 16.5f}, {-433, 894, 16}, {-424, 889, 15}, {-420.5f, 878, 13}, {-420, 864, 6}, {-420, 849, 2.4f}, {-420, 834, 2.4f}, {-420, 817, 7.4f}, {-420, 800, 2.4f}, {-420, 784, 6}, {-420, 769, 2.4f}, {-421, 752, 5}, {-421.5f, 735, 8}, {-421, 716, 12}, {-424, 702, 13.4f}, {-433, 693, 13.6f},
    {-444, 695.5f, 13}, {-449.5f, 706, 11.8f}, {-450.5f, 722, 9.4f}, {-450.5f, 738, 7.4f}, {-449.5f, 753, 7}, {-448, 770, 2.5f}, {-446, 787, 5.4f}, {-446, 804, 2.4f}, {-448, 822, 5}, {-450, 838, 2.4f}, {-449, 855, 4}, {-445, 867, 6}, {-437.5f, 873.5f, 6.4f}, {-430, 868.5f, 5.6f}, {-427.5f, 857, 4}, {-427.5f, 842, 2.4f}, {-427.5f, 826, 4.6f}, {-427.5f, 810, 2.4f},
    {-427.5f, 794, 4.2f}, {-427.5f, 778, 2.4f}, {-429, 763, 2.4f}, {-434, 752.5f, 2.3f}, {-443, 744, 2.2f}, {-452, 734, 2.2f}, {-456.5f, 721, 2.3f}, {-459, 706, 2.3f}, {-464, 694, 2.4f}, {-468.5f, 685.5f, 2.4f}, {-466, 678.5f, 2.4f}};
const int NBOBS = (int)(sizeof(BOBS) / sizeof(BOBS[0])), NFLASH = (int)(sizeof(FLASH) / sizeof(FLASH[0])), NSTREAK = (int)(sizeof(STREAK) / sizeof(STREAK[0])), NCOMET = (int)(sizeof(COMET) / sizeof(COMET[0])), NGREY = (int)(sizeof(GREYHOUND) / sizeof(GREYHOUND[0]));
void coasters(MeshBuilder& mb) {
    coaster(mb, BOBS, NBOBS, 12.0); coaster(mb, FLASH, NFLASH, 9.0); coaster(mb, STREAK, NSTREAK, 9.0); coaster(mb, COMET, NCOMET, 11.0); coaster(mb, GREYHOUND, NGREY, 9.5);
    train(mb, BOBS, NBOBS, 4, 11, 1.75, K(0.62, 0.12, 0.10), CREAM); train(mb, FLASH, NFLASH, 2, 8, 2.2, K(0.72, 0.74, 0.76), K(0.30, 0.32, 0.34)); train(mb, STREAK, NSTREAK, 6, 7, 2.2, K(0.30, 0.50, 0.74), WHITE);
    train(mb, COMET, NCOMET, 3, 7, 2.2, K(0.18, 0.34, 0.60), K(0.85, 0.72, 0.30)); train(mb, GREYHOUND, NGREY, 2, 7, 2.2, K(0.42, 0.44, 0.48), RED);
}

// ============================================================================================================================
// Houses and halls
// ============================================================================================================================
enum { FLAT, GABLE_U, GABLE_V, BARREL_U, BARREL_V, HIP };       // a roof's kind: its ridge (or its barrel) along u, along v
// a plain house in the frame: walls h high, a roof of that kind rising `rise` over them; its place kept clear of trees
void house(MeshBuilder& mb, double u0, double u1, double v0, double v1, double h, Col wall, Col roof, int kind = FLAT, double rise = 0, double over = 0.4) {
    { double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (int k = 0; k < 4; k++) { const V3 q = P(k & 1 ? u1 : u0, k & 2 ? v1 : v0, 0) - C0; const double x = q.x - 495, z = q.z + 650; x0 = m_min(x0, x); x1 = m_max(x1, x); z0 = m_min(z0, z); z1 = m_max(z1, z); } take(x0, x1, z0, z1); }
    const Col w[4] = {scale(wall, 0.97), scale(wall, 0.95), scale(wall, 0.92), wall};
    if (kind == FLAT) {
        box(mb, u0, u1, v0, v1, -0.3, h, wall, roof);
        if (FINE()) { const double e = 0.25; for (int k = 0; k < 4; k++) { const bool a = k < 2; const double q = k % 2 ? (a ? v1 : u1) : (a ? v0 : u0); if (a) box(mb, u0, u1, k ? q - e : q, k ? q : q + e, h, h + 0.45, wall, scale(wall, 0.9)); else box(mb, k == 3 ? q - e : q, k == 3 ? q : q + e, v0 + e, v1 - e, h, h + 0.45, wall, scale(wall, 0.9)); } }
        return;
    }
    face(mb, P(u0, v0, -0.3), P(u1, v0, -0.3), P(u1, v0, h), P(u0, v0, h), w[0], S * -1.0); face(mb, P(u0, v1, -0.3), P(u1, v1, -0.3), P(u1, v1, h), P(u0, v1, h), w[1], S);
    face(mb, P(u0, v0, -0.3), P(u0, v1, -0.3), P(u0, v1, h), P(u0, v0, h), w[2], E * -1.0); face(mb, P(u1, v0, -0.3), P(u1, v1, -0.3), P(u1, v1, h), P(u1, v0, h), w[3], E);
    if (kind == HIP) {
        const double a = m_min(u1 - u0, v1 - v0) / 2 + over; const bool lu = u1 - u0 > v1 - v0; const double um = (u0 + u1) / 2, vm = (v0 + v1) / 2;
        const V3 r0 = lu ? P(u0 - over + a, vm, h + rise) : P(um, v0 - over + a, h + rise), r1 = lu ? P(u1 + over - a, vm, h + rise) : P(um, v1 + over - a, h + rise), e00 = P(u0 - over, v0 - over, h), e10 = P(u1 + over, v0 - over, h), e11 = P(u1 + over, v1 + over, h), e01 = P(u0 - over, v1 + over, h);
        if (lu) { face(mb, e00, e10, r1, r0, scale(roof, 1.05), UP + S * -0.5); face(mb, e01, e11, r1, r0, scale(roof, 0.95), UP + S * 0.5); tri(mb, e00, e01, r0, roof, UP + E * -0.5); tri(mb, e10, e11, r1, scale(roof, 1.02), UP + E * 0.5); }
        else { face(mb, e00, e01, r1, r0, roof, UP + E * -0.5); face(mb, e10, e11, r1, r0, scale(roof, 1.04), UP + E * 0.5); tri(mb, e00, e10, r0, scale(roof, 1.03), UP + S * -0.5); tri(mb, e01, e11, r1, scale(roof, 0.95), UP + S * 0.5); }
        return;
    }
    const bool al = kind == GABLE_U || kind == BARREL_U; const int n = kind == GABLE_U || kind == GABLE_V ? 2 : FINE() ? 10 : FAR_() ? 3 : 6;
    const double a0 = al ? v0 : u0, a1 = al ? v1 : u1, b0 = al ? u0 : v0, b1 = al ? u1 : v1, am = (a0 + a1) / 2, half = (a1 - a0) / 2;
    auto Q = [&](double a, double b, double y) { return al ? P(b, a, y) : P(a, b, y); };
    auto hy = [&](int k) { const double f = -1 + 2.0 * k / n; return h + (n == 2 ? rise * (1 - m_abs(f)) : rise * (1 - f * f)); }; auto ha = [&](int k) { const double f = -1 + 2.0 * k / n; return am + half * f + (k == 0 ? -over : k == n ? over : 0); };
    for (int k = 0; k < n; k++) {
        const double ya = hy(k) - (k == 0 ? over * 0.35 : 0), yb = hy(k + 1) - (k + 1 == n ? over * 0.35 : 0); const double m = -1 + (2.0 * k + 1) / n;
        face(mb, Q(ha(k), b0 - over, ya), Q(ha(k), b1 + over, ya), Q(ha(k + 1), b1 + over, yb), Q(ha(k + 1), b0 - over, yb), scale(roof, 1.0 - 0.06 * m), UP + (al ? S : E) * (m * 0.8));
        const double y0 = hy(k), y1 = hy(k + 1), p0 = am + half * (-1 + 2.0 * k / n), p1 = am + half * (-1 + 2.0 * (k + 1) / n);
        for (int e = 0; e < 2; e++) { const double b = e ? b1 : b0; const V3 o = (al ? E : S) * (e ? 1.0 : -1.0); face(mb, Q(p0, b, h - 0.01), Q(p1, b, h - 0.01), Q(p1, b, y1), Q(p0, b, y0), scale(wall, 0.97), o); }
    }
}
// a game booth or a stand, its front at v = 0 of the frame, u0 to u1, open under a striped awning, a sign board over it with a row of bulbs
void booth(MeshBuilder& mb, double u0, double u1, double depth, double h, Col wall, Col a, Col b, const char* name, Col sign = BLUE) {
    { const V3 q = P((u0 + u1) / 2, -depth / 2, 0) - C0; const double r = m_max(u1 - u0, depth) / 2; take(q.x - 495 - r, q.x - 495 + r, q.z + 650 - r, q.z + 650 + r); }
    box(mb, u0, u1, -depth, -1.6, -0.3, h, wall, scale(GREYROOF, 0.9));
    if (!FINE()) { plate(mb, u0 + 0.3, u1 - 0.3, -1.56, 0.9, h - 1.0, on(K(0.34, 0.26, 0.18), 20), 2); plate(mb, u0, u1, 0.02, h - 0.1, h + 1.0, on(sign, 20), 2); face(mb, P(u0, -1.6, h - 0.1), P(u1, -1.6, h - 0.1), P(u1, 0, h - 0.1), P(u0, 0, h - 0.1), a, UP);
        face(mb, P(u0, 0, h - 0.1), P(u1, 0, h - 0.1), P(u1, 1.4, h - 0.9), P(u0, 1.4, h - 0.9), scale(a, 0.96), UP + S * 0.5); face(mb, P(u0, -0.6, 0), P(u1, -0.6, 0), P(u1, -0.6, 0.95), P(u0, -0.6, 0.95), scale(b, 0.9), S); lights(mb, P(u0, 0.04, h + 1.05), P(u1, 0.04, h + 1.05), 0.5, S); return; }
    // its inside, lit from dusk: a back wall of prizes, the counter
    box(mb, u0, u0 + 0.14, -1.6, 0, -0.3, h, wall, wall); box(mb, u1 - 0.14, u1, -1.6, 0, -0.3, h, wall, wall); lid(mb, u0, u1, -1.6, 0, h, scale(GREYROOF, 0.9)); face(mb, P(u0, -1.6, h - 0.12), P(u1, -1.6, h - 0.12), P(u1, 0, h - 0.12), P(u0, 0, h - 0.12), on(K(0.72, 0.66, 0.52), 0), UP * -1.0, 2);
    plate(mb, u0 + 0.14, u1 - 0.14, -1.58, 0, h - 0.12, on(K(0.56, 0.42, 0.28), 0), 2);
    const int np = (int)((u1 - u0 - 0.6) / 0.62); static const Col TOY[6] = {rgb(0.86, 0.24, 0.20), rgb(0.94, 0.90, 0.80), rgb(0.95, 0.76, 0.22), rgb(0.30, 0.50, 0.80), rgb(0.40, 0.66, 0.36), rgb(0.86, 0.56, 0.68)};
    for (int r = 0; r < 3; r++) for (int k = 0; k < np; k++) { const double x = u0 + 0.45 + k * 0.62; plate(mb, x, x + 0.34, -1.52, 1.25 + r * 0.6, 1.62 + r * 0.6, on(TOY[(int)(hash2(k + r * 31, (int)(u0 * 7)) * 5.99)], 0), 2); }
    box(mb, u0, u1, -0.55, -0.1, -0.3, 0.98, b, K(0.55, 0.40, 0.26));
    // the awning in stripes, its edge, the sign board
    const int ns = (int)m_max(3.0, m_floor((u1 - u0) / 0.55 + 0.5)); for (int k = 0; k < ns; k++) { const double x0 = u0 + (u1 - u0) * k / ns, x1 = u0 + (u1 - u0) * (k + 1) / ns; const Col c = k % 2 ? a : WHITE;
        face(mb, P(x0, 0, h - 0.12), P(x1, 0, h - 0.12), P(x1, 1.5, h - 0.95), P(x0, 1.5, h - 0.95), c, UP + S * 0.5); face(mb, P(x0, 0, h - 0.16), P(x1, 0, h - 0.16), P(x1, 1.5, h - 0.99), P(x0, 1.5, h - 0.99), scale(c, 0.7), UP * -1.0 - S * 0.5); plate(mb, x0, x1, 1.5, h - 1.22, h - 0.95, c); }
    box(mb, u0, u1, -0.12, 0.05, h, h + 1.15, on(sign, 0), WHITE); plate(mb, u0 + 0.1, u1 - 0.1, 0.07, h + 0.1, h + 1.05, on(sign, 0), 2);
    if (name) word(mb, P((u0 + u1) / 2, 0.10, h + 0.32), E, S, name, 0.52, 0.09, on(WHITE, 0), 2);
    lights(mb, P(u0 + 0.1, 0.1, h + 1.22), P(u1 - 0.1, 0.1, h + 1.22), 0.42, S); lights(mb, P(u0 + 0.2, -0.3, h - 0.25), P(u1 - 0.2, -0.3, h - 0.25), 0.8, UP * -1.0);
}
// an onion dome on a round base of radius r at y, h high, with its finial; ribs of bulbs in the finest form
void onion(MeshBuilder& mb, double u, double v, double r, double y, double h, Col c, int ribs = 0, double nl = 1) {
    (void)nl;
    if (FAR_()) { drum(mb, u, v, r * 1.05, 0, y, y + h, 6, c); return; }
    const double rr[8] = {r * 0.88, r * 1.10, r * 1.16, r * 1.02, r * 0.70, r * 0.34, r * 0.12, 0.0}, yy[8] = {y, y + h * 0.13, y + h * 0.28, y + h * 0.45, y + h * 0.62, y + h * 0.75, y + h * 0.88, y + h};
    if (FINE()) lathe(mb, u, v, rr, yy, 8, 14, c); else { const double r4[5] = {r * 0.88, r * 1.16, r * 0.76, r * 0.14, 0}, y4[5] = {y, y + h * 0.26, y + h * 0.60, y + h * 0.86, y + h}; lathe(mb, u, v, r4, y4, 5, 8, c); }
    if (FINE()) for (int k = 0; k < ribs; k++) { const double a = 2 * PI * k / ribs; for (int j = 0; j < 6; j++) { const double f = (j + 0.5) / 6 * 0.74; const int q = f < 0.13 ? 0 : f < 0.28 ? 1 : f < 0.45 ? 2 : f < 0.62 ? 3 : 4; const double g = (f * h + y - yy[q]) / (yy[q + 1] - yy[q]), R = rr[q] + (rr[q + 1] - rr[q]) * g + 0.05; bulb(mb, P(u + R * m_cos(a), v + R * m_sin(a), y + f * h), 0.07); } }
}
// a flag of the park's: a pennant, red over white
void pennant(MeshBuilder& mb, V3 foot, double h, double len, Col a = RED, Col b = WHITE) {
    if (FAR_()) return;
    stick(mb, foot, foot + UP * h, 0.09, K(0.75, 0.74, 0.70)); const V3 t = foot + UP * h, w = V3{0.93, -0.12, 0.36} * len;
    for (int e = 0; e < 2; e++) { const V3 o = V3{0.36, 0, -0.93} * (e ? 0.01 : -0.01); tri(mb, t + o, t - UP * 0.55 + o, t + w - UP * 0.5 + o, a, o); tri(mb, t - UP * 0.55 + o, t - UP * 1.1 + o, t + w - UP * 0.5 + o, b, o); }
}

// ============================================================================================================================
// The gate on Western Avenue
// ============================================================================================================================
// Two square towers, red cornered and striped, under two tiers of roof and an onion dome each, a broad flat arch between them under a tiled
// roof with a little cupola, a small domed tower on either side of the entrance walls (photographs of 10 June 1956 and others of the 1950s;
// sizes by the people before it). u: northwards along the street, v: out to the street.
void gate(MeshBuilder& mb) {
    frame(-233.5, 615, 90.7); take(-262, -228, 588, 645);
    const Col W = on(WHITE, 0), R = on(K(0.80, 0.25, 0.13), 0), B = on(K(0.24, 0.35, 0.68), 0); const int side = FAR_() ? 1 : 2;
    auto skirt = [&](double u, double v, double y0, double r0, double y1, double r1, Col c) {      // a hipped skirt of tiles about a square block, its soffit
        for (int k = 0; k < 4; k++) { const V3 d[4] = {S, E, S * -1.0, E * -1.0}, t[4] = {E, S * -1.0, E * -1.0, S}; const V3 a = P(u, v, y0) + d[k] * r0, b = P(u, v, y1) + d[k] * r1; face(mb, a - t[k] * r0, a + t[k] * r0, b + t[k] * r1, b - t[k] * r1, scale(c, k % 2 ? 0.94 : 1.0), d[k] + UP); if (FINE()) lights(mb, a - t[k] * r0 + d[k] * 0.04, a + t[k] * r0 + d[k] * 0.04, 0.33, d[k], 0.05); else lights(mb, a - t[k] * r0, a + t[k] * r0, 1, d[k], 0.08); }
        if (!FAR_()) face(mb, P(u - r0, v - r0, y0), P(u + r0, v - r0, y0), P(u + r0, v + r0, y0), P(u - r0, v + r0, y0), scale(W, 0.8), UP * -1.0, 2); };
    auto shaft = [&](double u, double v, double hw, double y1, int stripes) {      // white, red at its corners, blue stripes between
        for (int k = 0; k < 4; k++) { const V3 d[4] = {S, E, S * -1.0, E * -1.0}, t[4] = {E, S * -1.0, E * -1.0, S}; auto L = [&](double s, double y, double o) { return P(u, v, y) + d[k] * (hw + o) + t[k] * s; };
            face(mb, L(-hw, -0.3, 0), L(hw, -0.3, 0), L(hw, y1, 0), L(-hw, y1, 0), scale(W, k % 2 ? 0.95 : 1.0), d[k], 2);
            if (FAR_()) continue; for (int e = -1; e <= 1; e += 2) face(mb, L(e * hw * 0.70, -0.3, 0.04), L(e * hw * 1.0, -0.3, 0.04), L(e * hw * 1.0, y1, 0.04), L(e * hw * 0.70, y1, 0.04), scale(R, k % 2 ? 0.92 : 1.0), d[k], 2);
            for (int s = 0; s < stripes; s++) { const double c = stripes == 1 ? 0 : (s - 0.5) * hw * 0.66; face(mb, L(c - hw * 0.13, 0.5, 0.04), L(c + hw * 0.13, 0.5, 0.04), L(c + hw * 0.13, y1 - 0.2, 0.04), L(c - hw * 0.13, y1 - 0.2, 0.04), B, d[k], 2); } } };
    for (int e = -1; e <= 1; e += 2) {
        const double u = e * 6.7;                                     // a main tower
        shaft(u, 0, 1.85, 6.3, 2); box(mb, u - 2.1, u + 2.1, -2.1, 2.1, 6.3, 6.95, R, R, true); box(mb, u - 1.95, u + 1.95, -1.95, 1.95, 6.95, 9.0, W, W);
        if (FINE()) for (int k = 0; k < 4; k++) { const V3 d[4] = {S, E, S * -1.0, E * -1.0}, t[4] = {E, S * -1.0, E * -1.0, S}; for (int q = 0; q < 5; q++) { const V3 o = P(u, 0, 0) + t[k] * (-1.6 + q * 0.8) + d[k] * 1.95; stick(mb, o + UP * 7.7, o + d[k] * 0.95 + UP * 8.9, 0.13, W); } for (int q = 0; q < 2; q++) face(mb, P(u, 0, 7.35 + q * 0.4) + d[k] * 1.98 - t[k] * 1.95, P(u, 0, 7.35 + q * 0.4) + d[k] * 1.98 + t[k] * 1.95, P(u, 0, 7.45 + q * 0.4) + d[k] * 1.98 + t[k] * 1.95, P(u, 0, 7.45 + q * 0.4) + d[k] * 1.98 - t[k] * 1.95, scale(W, 0.8), d[k], 2); }
        skirt(u, 0, 9.0, 3.15, 9.95, 1.7, R); box(mb, u - 1.62, u + 1.62, -1.62, 1.62, 9.8, 11.65, W, W);
        if (FINE()) for (int k = 0; k < 4; k++) { const V3 d[4] = {S, E, S * -1.0, E * -1.0}, t[4] = {E, S * -1.0, E * -1.0, S}; const V3 o = P(u, 0, 10.75) + d[k] * 1.66; const int n = 8; for (int q = 0; q < n; q++) { const double a = 2 * PI * q / n, b = 2 * PI * (q + 1) / n; tri(mb, o, o + t[k] * (0.45 * m_cos(a)) + UP * (0.45 * m_sin(a)), o + t[k] * (0.45 * m_cos(b)) + UP * (0.45 * m_sin(b)), K(0.12, 0.13, 0.16), d[k]); } }
        skirt(u, 0, 11.65, 2.55, 12.35, 1.45, R); drum(mb, u, 0, 1.45, 1.40, 12.3, 12.6, 8, W, 0, 2); onion(mb, u, 0, 1.42, 12.55, 3.2, R, 8); pennant(mb, P(u, 0, 15.6), 2.9, 1.9);
        const double us = e * 13.7;                                   // a small tower
        shaft(us, 0, 1.0, 4.9, 1); box(mb, us - 1.2, us + 1.2, -1.2, 1.2, 4.9, 5.35, R, R, true); box(mb, us - 1.05, us + 1.05, -1.05, 1.05, 5.35, 6.5, W, W); skirt(us, 0, 6.5, 2.0, 7.15, 1.0, R); box(mb, us - 0.85, us + 0.85, -0.85, 0.85, 7.05, 8.1, W, W); skirt(us, 0, 8.1, 1.45, 8.55, 0.7, R); onion(mb, us, 0, 0.72, 8.5, 1.9, R, 6); if (FINE()) pennant(mb, P(us, 0, 10.3), 1.8, 1.2);
        // the entrance walls between them: striped, two pointed doorways each
        const double a = e > 0 ? 8.55 : -12.7, b = e > 0 ? 12.7 : -8.55; box(mb, a, b, -0.3, 0.3, -0.3, 4.5, W, R);
        if (!FAR_()) for (int q = 0; q < 2; q++) { const double c = a + (b - a) * (q + 0.5) / 2; for (int f = -1; f <= 1; f += 2) { const V3 d = S * (double)f; auto L = [&](double s, double y) { return P(c + s, f * 0.33, y); }; face(mb, L(-0.75, 0), L(0.75, 0), L(0.75, 2.5), L(-0.75, 2.5), on(K(0.14, 0.18, 0.42), 0), d, 2); tri(mb, L(-0.75, 2.5), L(0.75, 2.5), L(0, 3.5), on(K(0.14, 0.18, 0.42), 0), d, 2); } }
        if (!FAR_()) for (int q = 0; q < 3; q++) for (int f = -1; f <= 1; f += 2) { const double c = a + 0.12 + (b - a - 0.24) * q / 2; face(mb, P(c - 0.14, f * 0.34, 0.2), P(c + 0.14, f * 0.34, 0.2), P(c + 0.14, f * 0.34, 4.4), P(c - 0.14, f * 0.34, 4.4), B, S * (double)f, 2); }
    }
    // the arch between the towers, its frieze and its roof with the little cupola
    const int n = FAR_() ? 2 : 8; const double A = 4.85;
    for (int k = 0; k < n; k++) { const double a = -A + 2 * A * k / n, b = -A + 2 * A * (k + 1) / n; auto Y = [&](double s) { return 4.9 + 1.75 * (1 - (s / A) * (s / A)); };
        for (int f = -1; f <= 1; f += 2) face(mb, P(a, f * 1.0, Y(a)), P(b, f * 1.0, Y(b)), P(b, f * 1.0, 9.0), P(a, f * 1.0, 9.0), W, S * (double)f, 2); face(mb, P(a, -1.0, Y(a)), P(b, -1.0, Y(b)), P(b, 1.0, Y(b)), P(a, 1.0, Y(a)), scale(W, 0.75), UP * -1.0, 2); if (!FAR_()) lights(mb, P(a, 1.05, Y(a) + 0.12), P(b, 1.05, Y(b) + 0.12), 0.33, S, 0.05); }
    if (!FAR_()) for (int q = 0; q < 3; q++) for (int f = -1; f <= 1; f += 2) face(mb, P(-A, f * 1.03, 7.2 + q * 0.55), P(A, f * 1.03, 7.2 + q * 0.55), P(A, f * 1.03, 7.32 + q * 0.55), P(-A, f * 1.03, 7.32 + q * 0.55), scale(W, 0.80), S * (double)f, 2);
    for (int f = -1; f <= 1; f += 2) { face(mb, P(-4.6, f * 2.1, 8.95), P(4.6, f * 2.1, 8.95), P(4.6, 0, 10.2), P(-4.6, 0, 10.2), R, UP + S * (f * 0.6), 2); if (side == 2) { face(mb, P(-4.6, f * 2.1, 8.95), P(4.6, f * 2.1, 8.95), P(4.6, f * 1.0, 8.9), P(-4.6, f * 1.0, 8.9), scale(W, 0.8), UP * -1.0, 2); lights(mb, P(-4.6, f * 2.12, 8.98), P(4.6, f * 2.12, 8.98), 0.33, S * (double)f, 0.05); } }
    box(mb, -0.95, 0.95, -0.95, 0.95, 9.6, 11.1, W, W); skirt(0, 0, 11.1, 1.65, 11.55, 0.8, R); onion(mb, 0, 0, 0.8, 11.5, 1.7, R, 6);
    if (FAR_()) return;
    // the walls along the street either side: red posts with globes, blue and white boards; on the south the bill board
    for (int e = -1; e <= 1; e += 2) { const double a = e * 14.8; const int nb = e > 0 ? 5 : 4; for (int k = 0; k <= nb; k++) { const double u = a + e * k * 3.4; box(mb, u - 0.28, u + 0.28, -0.28, 0.28, -0.3, 3.4, R, R); if (FINE()) { const double rr[4] = {0.05, 0.24, 0.24, 0.0}, yy[4] = {3.42, 3.55, 3.78, 3.92}; lathe(mb, u, 0, rr, yy, 4, 8, BULB); } else box(mb, u - 0.2, u + 0.2, -0.2, 0.2, 3.4, 3.85, BULB, BULB);
            if (k == nb) break; const double u1 = u + e * 3.4, s0 = m_min(u, u1) + 0.28, s1 = m_max(u, u1) - 0.28; box(mb, s0, s1, -0.08, 0.08, -0.3, 2.9, W, W); for (int q = 0; q < 3; q++) for (int f = -1; f <= 1; f += 2) { const double c = s0 + (s1 - s0) * (q + 0.5) / 3; face(mb, P(c - 0.24, f * 0.11, 0.1), P(c + 0.24, f * 0.11, 0.1), P(c + 0.24, f * 0.11, 2.85), P(c - 0.24, f * 0.11, 2.85), B, S * (double)f, 2); } } }
    box(mb, -27.6, -15.6, 0.42, 0.62, 1.6, 4.4, on(CREAM, 0), RED, true); plate(mb, -27.3, -15.9, 0.65, 1.75, 4.25, on(K(0.86, 0.80, 0.62), 0), 2); plate(mb, -26.6, -16.6, 0.68, 1.95, 3.15, on(K(0.76, 0.18, 0.12), 0), 2);
    word(mb, P(-21.6, 0.71, 2.1), E, S, "RIVERVIEW", 0.92, 0.17, on(WHITE, 0), 2); word(mb, P(-21.6, 0.68, 3.5), E, S, "LAUGH YOUR TROUBLES AWAY", 0.48, 0.075, on(K(0.16, 0.24, 0.52), 0), 2);
    // inside, the long canopy of the ticket windows with its neon, RIVERVIEW PARK along its edge
    const double v0 = -10.2, v1 = -7.0; box(mb, -12.5, 12.5, v0, v1, 3.0, 3.5, on(K(0.24, 0.50, 0.34), 0), GREYROOF, true); for (int f = 0; f < 2; f++) { const double v = f ? v1 + 0.04 : v0 - 0.04; const V3 d = S * (f ? 1.0 : -1.0); static const Col NE[3] = {rgb(0.92, 0.16, 0.10, 0), rgb(0.96, 0.82, 0.30, 0), rgb(0.55, 0.92, 0.80, 0)}; for (int q = 0; q < 3; q++) strip(mb, P(-12.5, v, 3.08 + q * 0.17), P(12.5, v, 3.08 + q * 0.17), 0.06, d, NE[q], 1); }
    box(mb, -7.4, 7.4, v0 + 0.1, v0 + 0.25, 3.55, 4.55, on(K(0.20, 0.20, 0.24), 0), WHITE); word(mb, P(0, v0 + 0.07, 3.75), E * -1.0, S * -1.0, "RIVERVIEW PARK", 0.62, 0.11, BULB); word(mb, P(0, v0 + 0.28, 3.75), E, S, "RIVERVIEW PARK", 0.62, 0.11, NEON_R);
    for (int k = 0; k < 6; k++) { const double u = -11.0 + k * 4.4; box(mb, u - 0.75, u + 0.75, -9.4, -7.9, -0.3, 2.3, on(WHITE, 0), WHITE); if (FINE()) { for (int f = 0; f < 2; f++) face(mb, P(u - 0.5, f ? -7.87 : -9.43, 1.1), P(u + 0.5, f ? -7.87 : -9.43, 1.1), P(u + 0.5, f ? -7.87 : -9.43, 2.1), P(u - 0.5, f ? -7.87 : -9.43, 2.1), on(K(0.20, 0.19, 0.16), 0), S * (f ? 1.0 : -1.0)); } stick(mb, P(u + 2.2, -7.3, -0.3), P(u + 2.2, -7.3, 3.0), 0.12, WHITE); stick(mb, P(u + 2.2, -9.9, -0.3), P(u + 2.2, -9.9, 3.0), 0.12, WHITE); }
}

// ============================================================================================================================
// Aladdin's Castle
// ============================================================================================================================
// A funhouse of 1932: towers of painted stone under red onion domes, battlements in red and white, and the genie's head and striped shoulders
// lying over the wall between them (a colour card, slides, and a view from above toward the city). u: westwards, as one stands before it; v: out, north
void castle(MeshBuilder& mb) {
    frame(-335.5, 792, 180); take(-372, -299, 782, 820);
    const Col ST = K(0.94, 0.78, 0.63), ST2 = K(0.94, 0.88, 0.76), BL = K(0.70, 0.80, 0.90), RD = K(0.82, 0.20, 0.14); const int seg = FAR_() ? 6 : FINE() ? 14 : 8;
    auto merlons = [&](double u, double v, double r, double y, int n) { if (FAR_()) return; drum(mb, u, v, r - 0.02, r, y, y + 0.55, seg, RD); disc(mb, u, v, 0, r - 0.1, y + 0.3, seg, GREYROOF); if (FINE()) for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n; const V3 o = H(m_cos(a), m_sin(a)), t = cross(o, UP), p = P(u, v, y + 0.55) + o * (r - 0.12); face(mb, p - t * 0.28 + o * 0.12, p + t * 0.28 + o * 0.12, p + t * 0.28 + o * 0.12 + UP * 0.6, p - t * 0.28 + o * 0.12 + UP * 0.6, k % 2 ? WHITE : RD, o); face(mb, p - t * 0.28 - o * 0.12, p + t * 0.28 - o * 0.12, p + t * 0.28 - o * 0.12 + UP * 0.6, p - t * 0.28 - o * 0.12 + UP * 0.6, k % 2 ? WHITE : RD, o * -1.0); face(mb, p - t * 0.28 - o * 0.12 + UP * 0.6, p + t * 0.28 - o * 0.12 + UP * 0.6, p + t * 0.28 + o * 0.12 + UP * 0.6, p - t * 0.28 + o * 0.12 + UP * 0.6, WHITE, UP); } };
    auto tower = [&](double u, double v, double r0, double r1, double y0, double y1, Col c) { drum(mb, u, v, r0, r1, y0, y1, seg, c); if (FINE()) for (int j = 1; j < (int)((y1 - y0) / 1.3); j++) { const double y = y0 + j * 1.3, r = r0 + (r1 - r0) * (y - y0) / (y1 - y0) + 0.02; for (int k = 0; k < 5; k++) { const double a = 2 * PI * hash2(j * 7 + (int)(u * 3), k); const V3 o = H(m_cos(a), m_sin(a)), t = cross(o, UP), p = P(u, v, y) + o * (r * 0.99 + 0.03); face(mb, p - t * 0.45, p + t * 0.45, p + t * 0.45 + UP * 0.30, p - t * 0.45 + UP * 0.30, scale(c, 0.86), o); } } };
    auto arch = [&](double u, double v, V3 d, V3 t, double w, double y0, double y1, Col c, double nl) { (void)u; (void)v; const V3 o = P(u, v, 0) + d * 0.04; face(mb, o - t * w + UP * y0, o + t * w + UP * y0, o + t * w + UP * (y1 - w * 0.9), o - t * w + UP * (y1 - w * 0.9), c, d, nl); const V3 a = o - t * w + UP * (y1 - w * 0.9), b = o + t * w + UP * (y1 - w * 0.9), m1 = o - t * (w * 0.62) + UP * (y1 - w * 0.2), m2 = o + t * (w * 0.62) + UP * (y1 - w * 0.2), top = o + UP * y1; tri(mb, a, b, m1, c, d, nl); tri(mb, b, m2, m1, c, d, nl); tri(mb, m1, m2, top, c, d, nl); };
    // the house behind the front
    box(mb, -27, 31, -23, -1.5, -0.3, 6.0, scale(ST, 0.95), GREYROOF);
    // the walls of the front with their battlements
    static const double WL[3][2] = {{-26, -16}, {-13, -4}, {6, 23}};
    for (int k = 0; k < 3; k++) { box(mb, WL[k][0], WL[k][1], -1.5, 0, -0.3, 6.6, on(ST, 30), RD); if (FINE()) for (double u = WL[k][0] + 0.4; u < WL[k][1] - 0.4; u += 1.1) box(mb, u, u + 0.6, -0.5, 0, 6.6, 7.25, RD, WHITE); }
    if (!FAR_()) for (int k = 0; k < 6; k++) arch(9.4 + k * 2.3, 0, S, E, 0.75, 0.8, 4.2, on(K(0.12, 0.11, 0.13), 0), 1);
    // the round tower at the east end, two storeys, its dark doorway
    tower(-29, -1, 4.7, 4.5, -0.3, 9.0, ST2); merlons(-29, -1, 5.0, 9.0, 20); tower(-29, -1, 3.0, 2.9, 9.2, 13.4, ST); merlons(-29, -1, 3.2, 13.4, 14); tower(-29, -1, 1.7, 1.6, 13.6, 15.8, ST2); onion(mb, -29, -1, 1.7, 15.7, 2.9, RD);
    if (!FAR_()) { arch(-29, 3.72, S, E, 2.1, 0, 5.4, K(0.20, 0.36, 0.22), 1); arch(-29, 3.78, S, E, 1.6, 0, 4.7, on(K(0.07, 0.06, 0.07), 0), 1); }
    // the second, under the great dome with its crescent
    tower(-15, -2, 4.4, 4.2, -0.3, 9.4, WHITE); merlons(-15, -2, 4.6, 9.4, 18); onion(mb, -15, -2, 3.7, 10.0, 5.6, RD); if (!FAR_()) for (int k = 0; k < 5; k++) { const double a = PI / 2 + (k - 2) * 0.5; const V3 o = H(m_cos(a), m_sin(a)); arch(-15 + 4.32 * m_cos(a), -2 + 4.32 * m_sin(a), o, cross(UP, o), 0.42, 0.6, 3.1, on(K(0.13, 0.12, 0.14), 0), 1); }
    if (FINE()) { const Col gold = K(0.80, 0.66, 0.28); stick(mb, P(-15, -2, 15.4), P(-15, -2, 16.05), 0.12, gold);
        for (int k = 0; k < 9; k++) { const double a = PI * 0.92 + PI * 1.16 * k / 9, b = PI * 0.92 + PI * 1.16 * (k + 1) / 9, w = 0.20 * m_sin(PI * (k + 0.5) / 9) + 0.05; strip(mb, P(-15 + 0.62 * m_cos(a), -2, 16.6 + 0.62 * m_sin(a)), P(-15 + 0.62 * m_cos(b), -2, 16.6 + 0.62 * m_sin(b)), w, S, gold); } }
    // a blue one behind the genie's shoulder
    tower(9.5, -3.5, 2.7, 2.6, -0.3, 9.2, BL); merlons(9.5, -3.5, 2.9, 9.2, 12); onion(mb, 9.5, -3.5, 2.5, 9.7, 3.6, RD);
    // the west block: a square house with an arcade, turrets at its corners, the tall tower on it
    box(mb, 22.5, 32.5, -10, 2.6, -0.3, 7.4, on(ST, 30), GREYROOF); if (FINE()) for (int k = 0; k < 9; k++) { box(mb, 22.6 + k * 1.1, 23.2 + k * 1.1, 2.1, 2.6, 7.4, 8.1, RD, WHITE); box(mb, 22.5, 23.0, -9.8 + k * 1.3, -9.2 + k * 1.3, 7.4, 8.1, RD, WHITE); box(mb, 32.0, 32.5, -9.8 + k * 1.3, -9.2 + k * 1.3, 7.4, 8.1, RD, WHITE); } else if (!FAR_()) box(mb, 22.4, 32.6, 2.0, 2.7, 7.4, 8.0, RD, WHITE);
    if (!FAR_()) { for (int k = 0; k < 3; k++) { arch(25.2 + k * 2.4, 2.6, S, E, 0.95, 1.0, 4.4, WHITE, 1); arch(25.2 + k * 2.4, 2.63, S, E, 0.72, 1.0, 4.0, on(K(0.12, 0.11, 0.13), 0), 1); } for (int k = 0; k < 4; k++) plate(mb, 25.0 + k * 1.25, 25.9 + k * 1.25, 2.64, 5.4, 6.5, on(K(0.14, 0.13, 0.13), 40));
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { const double cu = a ? 32.3 : 22.7, cv = b ? 2.4 : -9.8; drum(mb, cu, cv, 0.75, 0.75, 6.2, 8.6, 6, K(0.24, 0.30, 0.46)); drum(mb, cu, cv, 0.95, 0, 8.6, 11.0, 6, RD); } }
    tower(27.6, -3.6, 3.3, 3.1, 7.4, 13.2, ST); merlons(27.6, -3.6, 3.5, 13.2, 16); tower(27.6, -3.6, 1.95, 1.85, 13.4, 16.2, ST); onion(mb, 27.6, -3.6, 2.0, 16.1, 3.0, RD);
    // the ticket tower standing before the wall
    drum(mb, 8.5, 9, 2.5, 2.5, -0.3, 3.0, 8, ST2, PI / 8); drum(mb, 8.5, 9, 3.4, 2.5, 3.0, 3.7, 8, RD, PI / 8); drum(mb, 8.5, 9, 2.2, 2.1, 3.7, 6.7, 8, on(WHITE, 30), PI / 8); drum(mb, 8.5, 9, 2.7, 2.2, 6.6, 7.1, 8, WHITE, PI / 8); onion(mb, 8.5, 9, 2.0, 7.0, 2.9, RD);
    if (!FAR_()) for (int k = 0; k < 8; k++) { const double a = PI / 4 * k; const V3 o = H(m_cos(a), m_sin(a)), t = cross(UP, o), p = P(8.5, 9, 0) + o * 2.06; face(mb, p - t * 0.5 + UP * 4.3, p + t * 0.5 + UP * 4.3, p + t * 0.5 + UP * 6.1, p - t * 0.5 + UP * 6.1, on(K(0.16, 0.17, 0.19), 0), o); if (k % 2) face(mb, p - t * 0.6 + o * 0.36 + UP * 1.0, p + t * 0.6 + o * 0.36 + UP * 1.0, p + t * 0.6 + o * 0.36 + UP * 2.4, p - t * 0.6 + o * 0.36 + UP * 2.4, on(K(0.20, 0.18, 0.14), 0), o); }
    // the genie. His shoulders, striped, over the wall; his head: a flat painted face standing up before it, a turban with its plume, the beard
    const double cu = 0.6, vz = 1.2; const Col SK = on(K(0.96, 0.75, 0.60), 20), TB = on(K(0.42, 0.55, 0.78), 20), HAIR = on(K(0.16, 0.12, 0.11), 20), RS = on(K(0.88, 0.22, 0.17), 20), WS = on(WHITE, 20);
    { const int n = FAR_() ? 5 : 17; const double a0 = -11.6, a1 = 11.4;                       // (the shoulders' outline: rising from the hands to the neck)
      auto top = [&](double u) { const double f = m_clamp((u - (u < 0 ? a0 : a1)) / (u < 0 ? -a0 - 2.6 : 2.6 - a1), 0, 1); return 1.6 + 6.6 * m_sqrt(m_max(0.0, 1 - (1 - f) * (1 - f))); };
      for (int k = 0; k < n; k++) { const double u0 = a0 + (a1 - a0) * k / n, u1 = a0 + (a1 - a0) * (k + 1) / n; const Col c = k % 2 ? RS : WS; const double y0 = top(u0), y1 = top(u1);
          face(mb, P(cu + u0, vz, 0), P(cu + u1, vz, 0), P(cu + u1, vz, y1), P(cu + u0, vz, y0), c, S, 2); face(mb, P(cu + u0, vz, y0), P(cu + u1, vz, y1), P(cu + u1, vz - 3.4, y1 + 0.6), P(cu + u0, vz - 3.4, y0 + 0.6), scale(c, 0.95), UP + S * 0.3); face(mb, P(cu + u0, vz - 3.4, 0), P(cu + u1, vz - 3.4, 0), P(cu + u1, vz - 3.4, y1 + 0.6), P(cu + u0, vz - 3.4, y0 + 0.6), scale(c, 0.6), S * -1.0); }
      for (int e = 0; e < 2; e++) { const double u = e ? a1 : a0; face(mb, P(cu + u, vz, 0), P(cu + u, vz - 3.4, 0), P(cu + u, vz - 3.4, top(u) + 0.6), P(cu + u, vz, top(u)), e ? (n % 2 ? WS : RS) : WS, E * (e ? 1.0 : -1.0), 2); } }
    { // an ellipse in slices, for the parts of the head
      auto oval = [&](double u, double y, double a, double b, double v, Col c, int n, double nl) { for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n; tri(mb, P(u, v, y), P(u + a * m_cos(p), v, y + b * m_sin(p)), P(u + a * m_cos(q), v, y + b * m_sin(q)), c, S, nl); } };
      const double hv = vz + 0.9; const int N = FAR_() ? 8 : FINE() ? 24 : 14;
      for (int k = 0; k < N; k++) { const double p = 2 * PI * k / N, q = 2 * PI * (k + 1) / N; auto R = [&](double a, double v) { return P(cu + 3.35 * m_cos(a), v, 10.2 + 4.2 * m_sin(a)); }; face(mb, R(p, hv), R(q, hv), R(q, hv - 1.5), R(p, hv - 1.5), m_sin((p + q) / 2) > 0.45 ? TB : m_sin((p + q) / 2) < -0.4 ? HAIR : SK, H(m_cos((p + q) / 2), 0) + UP * m_sin((p + q) / 2)); }      // the head's thickness
      oval(cu, 10.2, 3.35, 4.2, hv, SK, N, 2); oval(cu, 10.2, 3.35, 4.2, hv - 1.5, scale(SK, 0.5), N, 1);
      if (!FAR_()) {
          auto P0 = [&](double u, double y) { return P(cu + u, hv + 0.05, y); };
          // the turban: bands over the brow; the jewel and the plume
          for (int k = 0; k < 10; k++) { const double a = PI * k / 10, b = PI * (k + 1) / 10; auto T = [&](double q, double r) { return P(cu + 3.55 * r * m_cos(q), hv + 0.06, 11.7 + 3.0 * r * m_sin(q)); }; face(mb, T(a, 1), T(b, 1), T(b, 0.52), T(a, 0.52), k % 2 ? TB : scale(TB, 0.82), S, 2); }
          face(mb, P0(-3.4, 11.7), P0(3.4, 11.7), P0(1.9, 13.2), P0(-1.9, 13.2), TB, S, 2); oval(cu, 13.0, 0.62, 0.62, hv + 0.10, on(K(0.86, 0.62, 0.24), 0), 8, 2);
          for (int k = 0; k < 5; k++) { const double a = PI / 2 + (k - 2) * 0.24; const V3 o = P(cu, hv + 0.02, 13.4), t = E * m_cos(a) + UP * m_sin(a), s = E * -m_sin(a) + UP * m_cos(a); const double L = 2.7 - 0.25 * m_abs(k - 2.0); for (int f = -1; f <= 1; f += 2) face(mb, o + S * (f * 0.02), o + t * (L * 0.72) + s * 0.36 + S * (f * 0.02), o + t * L + S * (f * 0.02), o + t * (L * 0.72) - s * 0.36 + S * (f * 0.02), k % 2 ? on(K(0.80, 0.24, 0.16), 20) : on(K(0.88, 0.70, 0.30), 20), S * (double)f, 2); }
          // brows, eyes, nose, moustache, mouth, ears, beard
          for (int e = -1; e <= 1; e += 2) {
              face(mb, P0(e * 0.5, 11.15), P0(e * 2.5, 11.35), P0(e * 2.2, 11.75), P0(e * 0.7, 11.5), HAIR, S, 2); oval(cu + e * 1.45, 10.45, 0.80, 0.42, hv + 0.07, WS, 10, 2); oval(cu + e * 1.40, 10.45, 0.34, 0.36, hv + 0.09, on(K(0.20, 0.30, 0.34), 20), 8, 2); oval(cu + e * 1.40, 10.45, 0.16, 0.18, hv + 0.11, HAIR, 6, 2);
              face(mb, P0(e * 0.1, 7.95), P0(e * 1.7, 7.55), P0(e * 2.15, 6.9), P0(e * 1.0, 8.35), HAIR, S, 2); oval(cu + e * 3.45, 10.0, 0.42, 0.95, hv - 0.4, scale(SK, 0.92), 8, 2); }
          face(mb, P0(-0.32, 10.6), P0(0.32, 10.6), P0(0.62, 8.75), P0(-0.62, 8.75), scale(SK, 0.86), S, 2); face(mb, P0(-0.95, 7.45), P0(0.95, 7.45), P0(0.55, 7.05), P0(-0.55, 7.05), on(K(0.70, 0.22, 0.20), 20), S, 2);
      }
      const double bv = hv + 0.03; for (int e = -1; e <= 1; e += 2) { face(mb, P(cu, bv, 6.6), P(cu + e * 2.0, bv, 6.6), P(cu + e * 1.4, bv, 3.2), P(cu, bv, 2.4), HAIR, S, 2); face(mb, P(cu + e * 2.0, bv, 6.6), P(cu + e * 3.2, bv, 9.3), P(cu + e * 2.7, bv, 8.0), P(cu + e * 1.5, bv, 6.2), HAIR, S, 2); }
      face(mb, P(cu - 2.0, bv - 1.2, 0), P(cu + 2.0, bv - 1.2, 0), P(cu + 2.0, bv - 1.2, 6.6), P(cu - 2.0, bv - 1.2, 6.6), scale(HAIR, 0.8), S * -1.0); face(mb, P(cu - 1.4, bv - 0.02, 0), P(cu + 1.4, bv - 0.02, 0), P(cu + 1.4, bv - 0.02, 3.4), P(cu - 1.4, bv - 0.02, 3.4), scale(HAIR, 0.8), S);
    }
    if (FINE()) {      // the stair to the way in under his beard, and the fence along the lawn
        for (int k = 0; k < 9; k++) box(mb, cu - 5.6 + k * 0.55, cu - 5.0 + k * 0.55, vz + 1.0, vz + 2.6, -0.2, 0.35 + k * 0.32, K(0.62, 0.20, 0.14), K(0.66, 0.60, 0.50)); box(mb, cu - 0.8, cu + 1.6, vz + 0.95, vz + 2.6, -0.2, 3.25, K(0.62, 0.20, 0.14), K(0.66, 0.60, 0.50));
        for (int k = 0; k < 28; k++) { const double u = -23.5 + k * 1.65; if (u > 5.0 && u < 12.0) continue; stick(mb, P(u, 12.4, 0), P(u, 12.4, 1.5), 0.06, IRON); if (u + 1.65 > 5.0 && u < 12.0) continue; strip(mb, P(u, 12.4, 1.4), P(u + 1.65, 12.4, 1.4), 0.05, S, IRON); strip(mb, P(u, 12.4, 0.25), P(u + 1.65, 12.4, 0.25), 0.05, S, IRON); for (int q = 1; q < 6; q++) strip(mb, P(u + q * 0.275, 12.4, 0.1), P(u + q * 0.275, 12.4, 1.45), 0.025, S, IRON); }
    }
}
}

void riverview_model(MeshBuilder& mb, const SkyTier&, const SkyModel&, V3 c, int detail, double foot) {
    C0 = c; LV = detail; FY = -0.75; (void)foot; TAKEN.n = 0;
    ground(mb); parachute_tower(mb); coasters(mb); gate(mb); castle(mb);
    TAKEN.release();
}
