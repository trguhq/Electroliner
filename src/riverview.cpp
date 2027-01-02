// Riverview Park, the amusement park at Western and Belmont Avenues, Chicago (2 July 1904 to 3 October 1967), as it stood in June
// 1950 (MODEL_RIVERVIEW; "model" in its record, data/prominent.json). A novelty: the silhouettes and the plan are meant to be true,
// the rest is a fair guess (docs/DATA.md says which is which). In it, a landmark of its own (MODEL_PAIR_O_CHUTES), its parachute tower.
//  - The plan is the Cook County air photograph of 1938-39 (Illinois State Geological Survey), set right by 2 m east and 9 m south
//    against the lidar surface of 2022, with the rides named and placed by the park's own map of 1950 and by an air view in colour of
//    about 1962, whose camera was worked out from places known on both.
//  - The heights are those views set against one another and the shadows of 1938: the parachute tower's deck 64 m, the coasters' highest
//    points 16 to 21 m, the Chutes' tower 29 m to its finial.
//  - The look is the photographs of the 1950s and 1960s on a local historian's page of the park.
// Three forms (riverview_model, detail): far off (0) what stands up on the horizon and nothing else (far_off); near (1), from as far off as its record has it (near_m), the whole park on its own ground, every bent of the trestles in outline, half-clear
// sheets for the lesser timbers; and the finest (2), for right beside it: every post, ledger and brace, the ties, the bulbs. The tower has the same three, its near one from as far off as every landmark's.
// Three things move, by the simulator's day and clock (riverview_moving_at): the tower's six parachutes, the carousel, the two wheels by the plaza.
// After dark the tower is floodlit from its foot and the park is in lights (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"
#include "fields.h"
#include "world.h"
#include "snow.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C0;                          // the park's middle on its ground (the record's point; for the tower by itself, where that would lie)
V3 C, E, S;                     // the frame in use: its origin on the ground, its own east and south
int LV = 1;                     // the form being built: 0 far, 1 near, 2 the finest
const double FY = -0.75;        // how far down the ground's edges go: just under the ground laid about the park, 0.7 m below it (data/far_ground_ravenswood.json), and the great plain beyond, as low
int OWN[3];                     // how many of the indices of the park's three forms are the park's own, which go by its hours; the school's come after them, and keep the town's
bool FAR_() { return LV == 0; }
bool FINE() { return LV == 2; }
#define CALLED __attribute__((noinline))      // (the little builders below stand in some thousand places; written out at each they made this file's code a quarter larger)
// The plan is written in metres of the route's own frame (x east, z south) less (-1000, 8000): the parachute tower at (-381, 804)
V3 G(double x, double z, double y = 0) { return C0 + V3{x + 495, y, z - 650}; }
// a frame of its own at a place of the plan: `deg` how far its own east lies north of the map's
CALLED void frame(double x, double z, double deg = 0) { const double a = deg * PI / 180; C = G(x, z); E = V3{m_cos(a), 0, -m_sin(a)}; S = V3{-E.z, 0, E.x}; }
CALLED V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col on(Col c, int thr) { c.a = (u8)thr; return c; }              // the lamp's threshold of a face (gfx.h)
const int GLOW_ = 150;                                              // paint in the light of the bulbs about it: the threshold of a floodlit face, its own colour and dimmer than a lamp

// ---- faces ----
// a flat face, its normal from its diagonals, turned to look along `want`; `nl` the normal's length (gfx.h): 1 as it is or, with a lamp's threshold, a lamp;
// 2 a surface a lamp lights; 0, if nothing is said: 2 where its colour has a threshold, else 1
CALLED void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, double nl = 0) {
    if (nl == 0) nl = col.a < 255 ? 2 : 1;
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
CALLED void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want, double nl = 0) {
    if (nl == 0) nl = col.a < 255 ? 2 : 1;
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the frame, its four sides and its top (its underside too, if it stands clear of the ground)
CALLED void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top, bool under = false) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
    if (under) face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v1, y0), P(u0, v1, y0), scale(c, 0.55), UP * -1.0);
}
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) { face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP); }
// something laid on an upright face of the frame: on the front (+v) at v; nl 2: lit by the lamps about it after dark
CALLED void plate(MeshBuilder& mb, double u0, double u1, double v, double y0, double y1, Col c, double nl = 1) { face(mb, P(u0, v, y0), P(u1, v, y0), P(u1, v, y1), P(u0, v, y1), c, S, nl); }
// a flat strip w wide from a to b, its broad side square to `n`, lit on whichever side is seen (gfx.h, LIT_SEEN); nl 2: lit by a lamp instead
CALLED void strip(MeshBuilder& mb, V3 a, V3 b, double w, V3 n, Col c, double nl = 0) {
    V3 d = normalize(b - a), s = cross(d, n); if (length(s) < 1e-6) s = cross(d, V3{0.3, 0.2, 0.93});
    s = normalize(s) * (w / 2); V3 m = normalize(cross(s, d)); if (dot(m, n) < 0) m = m * -1.0;
    m = nl > 0 ? m * nl : marked(m, LIT_SEEN);
    u32 i = mb.vert(a - s, m, c); mb.vert(b - s, m, c); mb.vert(b + s, m, c); mb.vert(a + s, m, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// a stick seen from every side: two strips crossed along it (in the finest form; one, slantwise, in the near one)
CALLED void stick(MeshBuilder& mb, V3 a, V3 b, double w, Col c, double nl = 0) {
    const V3 d = normalize(b - a); V3 p = cross(d, m_abs(d.y) > 0.8 ? V3{0.7071, 0, 0.7071} : UP); p = normalize(p); const V3 q = cross(d, p);
    strip(mb, a, b, w, p, c, nl); if (FINE()) strip(mb, a, b, w, q, scale(c, 0.94), nl);
}
// a square bar with four faces (whatever is thick enough to show them)
CALLED void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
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
CALLED void veil(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, double alpha, V3 want, double nl = 1) {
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
CALLED void drum(MeshBuilder& mb, double u, double v, double r0, double r1, double y0, double y1, int seg, Col c, double turn = 0, double nl = 0) {
    for (int k = 0; k < seg; k++) {
        const double a = 2 * PI * k / seg + turn, b = 2 * PI * (k + 1) / seg + turn, m = (a + b) / 2;
        const V3 o = H(m_cos(m), m_sin(m));
        const double sh = 0.94 + 0.06 * m_cos(m - 0.6);
        if (r1 < 0.01) tri(mb, P(u + r0 * m_cos(a), v + r0 * m_sin(a), y0), P(u + r0 * m_cos(b), v + r0 * m_sin(b), y0), P(u, v, y1), scale(c, sh), o + UP * 0.2, nl);
        else face(mb, P(u + r0 * m_cos(a), v + r0 * m_sin(a), y0), P(u + r0 * m_cos(b), v + r0 * m_sin(b), y0), P(u + r1 * m_cos(b), v + r1 * m_sin(b), y1), P(u + r1 * m_cos(a), v + r1 * m_sin(a), y1), scale(c, sh), o + UP * (r0 > r1 + 0.01 ? 0.3 : r1 > r0 + 0.01 ? -0.3 : 0), nl);
    }
}
// a level disc, or a ring from r0 out to r1, facing up (or down)
CALLED void disc(MeshBuilder& mb, double u, double v, double r0, double r1, double y, int seg, Col c, double turn = 0, bool down = false, double nl = 0) {
    const V3 w = down ? UP * -1.0 : UP;
    for (int k = 0; k < seg; k++) {
        const double a = 2 * PI * k / seg + turn, b = 2 * PI * (k + 1) / seg + turn;
        if (r0 < 0.001) tri(mb, P(u, v, y), P(u + r1 * m_cos(a), v + r1 * m_sin(a), y), P(u + r1 * m_cos(b), v + r1 * m_sin(b), y), c, w, nl);
        else face(mb, P(u + r0 * m_cos(a), v + r0 * m_sin(a), y), P(u + r1 * m_cos(a), v + r1 * m_sin(a), y), P(u + r1 * m_cos(b), v + r1 * m_sin(b), y), P(u + r0 * m_cos(b), v + r0 * m_sin(b), y), c, w, nl);
    }
}
// a word on an upright plane through o: t the way it reads, n the way it faces; centred on o, whose height is its letters' foot
CALLED void word(MeshBuilder& mb, V3 o, V3 t, V3 n, const char* text, double height, double thick, Col c, double nl = 1, double gap = 2.2) {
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

// how high its letters may be for a word to lie within `room` metres, `most` at the most
double fitted(const char* text, double room, double most, double gap = 2.2) { double w, L = -gap; for (const char* p = text; *p; p++) { glyph(*p, w); L += (*p == ' ' ? 2.6 : w) + gap; } return m_min(most, room * 6 / m_max(1.0, L)); }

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
    tri(mb, a, b, t, c, a + b - p * 2.0 + UP * 0.1, 1); tri(mb, b, d, t, c, b + d - p * 2.0, 1); tri(mb, d, a, t, c, d + a - p * 2.0, 1); tri(mb, a, b, d, c, UP * -1.0, 1);
}
// a string of bulbs from a to b, one every `step`; from farther off the line of light they make, its broad side to n
CALLED void lights(MeshBuilder& mb, V3 a, V3 b, double step, V3 n, double r = 0.08, Col c = BULB) {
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
const P2 BANK_E[] = {{-853, 113}, {-838, 220}, {-823, 309}, {-808, 400}, {-795, 485}, {-781, 540}, {-767, 575}, {-750, 610}, {-723, 660}, {-694, 710}, {-662, 760}, {-636, 805}, {-603, 845}, {-575, 875}, {-545, 898.5}, {-541, 922}, {-498, 957}, {-463, 984}, {-440, 1020}};
const P2 BANK_W[] = {{-900, 113}, {-880, 220}, {-868, 309}, {-853, 400}, {-842, 485}, {-830, 545}, {-815, 585}, {-795, 625}, {-770, 665}, {-737, 712}, {-705, 762}, {-683, 812}, {-655, 853}, {-634, 878}, {-606, 898.5}, {-600, 922}, {-560, 962}, {-516, 996}, {-482, 1034}};
const int NBANK = 15, NRIVER = 19;                                // (the last four: past Belmont Avenue, for the bridge's sake)
const double PARK_GROUND = 180.1, WATER_Y = LAKE_SURFACE + 0.18 - PARK_GROUND, BANK = 6.5;      // the park's own ground (data/landmark_ground.csv: it keeps to it); the river below that: a hand's breadth over the river as it runs through the land about the park (src/world.cpp, water_setup: one water with the lake), whose surface goes on beneath; how far out the bank's foot lies
double west_of(double z) { return -240 + 0.0235 * (z - 89); }    // the park's edge on Western Avenue, whose line runs a little west of north [the photograph]
const P2 MIDWAY[] = {{-719, 594}, {-690, 596}, {-620, 596}, {-560, 593}, {-500, 593}, {-440, 588}, {-380, 586}, {-318, 590}};
const P2 ROAD_E[] = {{-298, 652}, {-298, 700}, {-296, 740}, {-298, 764}, {-306, 775}, {-330, 777}, {-360, 775}, {-380, 766}};      // down past the lagoon and along the castle's front
const P2 ROAD_M[] = {{-380, 766}, {-384, 740}, {-386, 700}, {-391, 666}, {-400, 658}, {-440, 660}, {-476, 662}};                   // up the lagoon's other side and west
const P2 ROAD_W[] = {{-478, 596}, {-477.5, 650}, {-476, 690}, {-473, 715}, {-472, 750}, {-470, 785}, {-471, 806}, {-480, 826}, {-498, 836}, {-540, 838}, {-585, 837}, {-603, 831}};      // the road between the Bobs and the Greyhound, round by the rink
const P2 ROAD_R[] = {{-603, 831}, {-619.5, 814.2}, {-633, 796}, {-643.5, 778}, {-653, 760}, {-662, 740}, {-672.5, 720}, {-682, 700}, {-693, 680}, {-705, 660}, {-718, 640}, {-731, 620}, {-737, 600}};      // along the river, between it and the Bobs, the carousel and the Chutes
const P2 ROAD_N[] = {{-737, 600}, {-740, 575}, {-743.5, 555}, {-748, 535}, {-757, 518}, {-768, 503}, {-779, 480}, {-785, 450}, {-792, 415}, {-800, 380}, {-809.5, 345}, {-818, 300}, {-825, 250}, {-834, 190}, {-845, 115}};      // and on north, under the Comet twice, to Addison Street
const P2 WALK1[] = {{-704, 503}, {-712, 478}, {-700, 455}, {-715, 445}, {-735, 420}, {-742, 405}, {-737, 380}, {-735, 362}, {-728, 352}, {-708, 341}, {-716, 318}}, WALK2[] = {{-708, 341}, {-695, 365}, {-683, 383}, {-660, 384}, {-647, 376}, {-640, 400}, {-641, 430}, {-650, 455}, {-670, 477}, {-695, 495}, {-704, 503}}, WALK3[] = {{-683, 383}, {-686, 420}, {-690, 440}, {-700, 455}};      // the large picnic grove's walks
const P2 WALK4[] = {{-540, 445}, {-556, 462}, {-568, 474}, {-566, 492}, {-552, 510}, {-531, 524}, {-512, 545}, {-504, 583}}, WALK5[] = {{-571, 442}, {-568, 474}, {-592, 470}, {-583, 498}}, WALK6[] = {{-531, 524}, {-522, 500}};      // the small grove's; the way up to it past the office
const P2 OVAL[] = {{-611, 330}, {-611, 232}, {-606, 214}, {-594, 203}, {-579, 199}, {-564, 203}, {-552, 214}, {-547, 232}, {-547, 330}, {-552, 340}, {-564, 351}, {-579, 355}, {-594, 351}, {-606, 340}, {-611, 330}};      // the school's running track
const P2 ROAD_B[] = {{-528, 598}, {-520, 650}, {-514.5, 700}, {-516.5, 755}, {-536, 796}, {-552, 836}};                                // past the Bobs' far end
void bridge(MeshBuilder& mb);
void ground(MeshBuilder& mb) {
    // the park's ground from the river to Western Avenue, from Addison Street to Belmont Avenue
    const double z0 = BANK_E[0].z, z1 = BANK_E[NBANK - 1].z;
    for (int i = 0; i + 1 < NBANK; i++) {
        const P2 a = BANK_E[i], b = BANK_E[i + 1]; const int cols = 6; const double ea = west_of(a.z), eb = west_of(b.z);
        for (int k = 0; k < cols; k++) {
            const double f0 = (double)k / cols, f1 = (double)(k + 1) / cols;
            const V3 p = G(a.x + (ea - a.x) * f0, a.z), q = G(a.x + (ea - a.x) * f1, a.z), r = G(b.x + (eb - b.x) * f1, b.z), s = G(b.x + (eb - b.x) * f0, b.z);
            face(mb, p, q, r, s, scale(GRASS, 0.98 + 0.04 * hash2(i * 7 + 1, k)), UP);
        }
    }
    // the bank down to the water, the water, the far bank and a strip of the ground beyond it, whose outer edge goes on down: the ground about the park, which its foot rests on elsewhere, slopes to the water there, as wide as its mesh.
    // At its end south of Belmont Avenue all of it runs down to the water's level, under the ground there, through which the river goes on
    auto top = [](int i) { return i == NRIVER - 1 ? WATER_Y : 0.0; };
    auto deep = [&](P2 p, P2 q, V3 out, double yp = 0, double yq = 0) { const V3 o = out * 9.0; face(mb, G(p.x, p.z, yp + FY), G(q.x, q.z, yq + FY), G(q.x, q.z, m_min(yq + FY, WATER_Y)) + o, G(p.x, p.z, m_min(yp + FY, WATER_Y)) + o, scale(GRASS, 0.95), UP + out * 0.3); };
    for (int i = 0; i + 1 < NRIVER; i++) {
        const P2 a = BANK_E[i], b = BANK_E[i + 1], c = BANK_W[i], d = BANK_W[i + 1]; const Col bk = K(0.31, 0.33, 0.20); const bool past = i + 1 >= NBANK;
        auto in = [&](P2 p, P2 q) { const double dx = q.x - p.x, dz = q.z - p.z, l = m_sqrt(dx * dx + dz * dz); return G(p.x + dx / l * BANK, p.z + dz / l * BANK, WATER_Y); };      // (the foot of the bank)
        const V3 a1 = in(a, c), b1 = in(b, d), c1 = in(c, a), d1 = in(d, b);
        const double ya = top(i), yb = top(i + 1);
        face(mb, G(a.x, a.z, ya), G(b.x, b.z, yb), b1, a1, bk, UP + V3{-0.4, 0, 0}); face(mb, a1, b1, d1, c1, WATER, UP);
        face(mb, c1, d1, G(d.x, d.z, yb), G(c.x, c.z, ya), bk, UP + V3{0.4, 0, 0}); if (i == NBANK - 1) continue;      // (the street takes it across there)
        face(mb, G(c.x, c.z, ya), G(d.x, d.z, yb), G(d.x - 9, d.z, yb), G(c.x - 9, c.z, ya), scale(GRASS, 0.98), UP); face(mb, G(c.x - 9, c.z, ya), G(d.x - 9, d.z, yb), G(d.x - 12.5, d.z, yb + FY), G(c.x - 12.5, c.z, ya + FY), scale(GRASS, 0.96), UP); deep({c.x - 12.5, c.z}, {d.x - 12.5, d.z}, V3{-1, 0, 0}, ya, yb);
        if (past) { face(mb, G(a.x, a.z, ya), G(b.x, b.z, yb), G(b.x + 9, b.z, yb), G(a.x + 9, a.z, ya), scale(GRASS, 0.98), UP); face(mb, G(a.x + 9, a.z, ya), G(b.x + 9, b.z, yb), G(b.x + 12.5, b.z, yb + FY), G(a.x + 12.5, a.z, ya + FY), scale(GRASS, 0.96), UP); deep({a.x + 12.5, a.z}, {b.x + 12.5, b.z}, V3{1, 0, 0}, ya, yb); }
    }
    // the streets about it, as far as the park lies along them: Western Avenue, 100 feet from line to line, with its car tracks; Belmont Avenue, 70
    const Col WALK = K(0.60, 0.59, 0.55), CURB = K(0.55, 0.54, 0.50); const double RY = -0.12, zb = z1 + 21.5, zn = z0 - 21.5;
    auto W = [&](double off, double z, double y) { return G(west_of(z) + off, z, y); };
    static const double OFF[4] = {0, 6, 25.5, 30};
    face(mb, W(0, z0, 0), W(6, z0, 0), W(6, z1, 0), W(0, z1, 0), WALK, UP); face(mb, W(6, z0, 0), W(6, z1, 0), W(6, z1, RY), W(6, z0, RY), CURB, V3{1, 0, 0});
    face(mb, W(6, z0, RY), W(25.5, z0, RY), W(25.5, z1, RY), W(6, z1, RY), ASPHALT, UP);
    face(mb, W(25.5, z0, 0), W(30, z0, 0), W(30, z1, 0), W(25.5, z1, 0), WALK, UP); face(mb, W(25.5, z0, 0), W(25.5, z1, 0), W(25.5, z1, RY), W(25.5, z0, RY), CURB, V3{-1, 0, 0}); face(mb, W(30, z0, 0), W(30, z1, 0), W(33, z1, FY), W(33, z0, FY), scale(GRASS, 0.96), UP);
    for (int e = 0; e < 2; e++) {      // (its two crossings)
        const double za = e ? z1 : zn, zc = e ? zb : z0; const V3 o = {0, 0, e ? 1.0 : -1.0}; for (int k = 0; k < 2; k++) face(mb, W(OFF[k * 2], e ? z1 : z0, 0), W(OFF[k * 2 + 1], e ? z1 : z0, 0), W(OFF[k * 2 + 1], e ? z1 : z0, RY), W(OFF[k * 2], e ? z1 : z0, RY), CURB, o);
        face(mb, W(0, za, RY), W(30, za, RY), W(30, zc, RY), W(0, zc, RY), ASPHALT, UP); face(mb, W(0, e ? zb : zn, RY), W(30, e ? zb : zn, RY), W(30, e ? zb : zn, FY), W(0, e ? zb : zn, FY), DIRT, o); face(mb, W(30, za, RY), W(30, zc, RY), W(30, zc, FY), W(30, za, FY), DIRT, V3{1, 0, 0}); }
    for (int k = 0; k < 4; k++) { const double x = 15.75 + (k < 2 ? -1.55 : 1.55) + (k % 2 ? 0.72 : -0.72); laid(mb, W(x - 0.05, zn, RY), W(x + 0.05, zn, RY), W(x + 0.05, zb, RY), W(x - 0.05, zb, RY), K(0.55, 0.55, 0.54), 1); }
    auto across = [&](double z, double x0, double x1, double slant, bool north, bool south, bool west) {      // a piece of a cross street from its north line z, from x0 to x1; `slant`: how its east end leans; its sides and its west end let down, where nothing joins them
        auto B = [&](bool e, double off, double y) { return G(e ? x1 + slant * off : x0, z + off, y); };
        face(mb, B(0, 0, 0), B(1, 0, 0), B(1, 3.5, 0), B(0, 3.5, 0), WALK, UP); face(mb, B(0, 3.5, 0), B(1, 3.5, 0), B(1, 3.5, RY), B(0, 3.5, RY), CURB, V3{0, 0, 1}); face(mb, B(0, 3.5, RY), B(1, 3.5, RY), B(1, 18, RY), B(0, 18, RY), ASPHALT, UP);
        face(mb, B(0, 18, 0), B(1, 18, 0), B(1, 21.5, 0), B(0, 21.5, 0), WALK, UP); face(mb, B(0, 18, 0), B(1, 18, 0), B(1, 18, RY), B(0, 18, RY), CURB, V3{0, 0, -1});
        if (south) face(mb, B(0, 21.5, 0), B(1, 21.5, 0), B(1, 24.5, FY), B(0, 24.5, FY), scale(GRASS, 0.96), UP); if (north) face(mb, B(0, 0, 0), B(1, 0, 0), B(1, -3, FY), B(0, -3, FY), scale(GRASS, 0.96), UP);
        for (int e = 0; e < 2; e++) for (int k = 0; k < 2; k++) { const double o = k ? 18 : 0, d = !e && west ? FY : RY; face(mb, B(e, o, 0), B(e, o + 3.5, 0), B(e, o + 3.5, d), B(e, o, d), CURB, V3{e ? 1.0 : -1.0, 0, 0}); } if (west) face(mb, B(0, 3.5, RY), B(0, 18, RY), B(0, 18, FY), B(0, 3.5, FY), DIRT, V3{-1, 0, 0}); };
    across(z1, -536.6, west_of(z1), 0.0235, false, true, false); across(z1, -690, -607.4, 0, true, true, true); { const double w = BANK_W[0].x, e = BANK_E[0].x; across(zn, -935, w, 0, true, false, true); across(zn, w, e, 0, false, false, false); across(zn, e, west_of(zn), 0.0235, true, false, false); for (int k = 0; k < 2; k++) { const double z = k ? z0 : zn; face(mb, G(w, z, 0), G(e, z, 0), G(e, z, -1.0), G(w, z, -1.0), STONE, V3{0, 0, k ? 1.0 : -1.0}); face(mb, G(k ? w : e, zn, 0), G(k ? w : e, z0, 0), G(k ? w : e, z0, WATER_Y), G(k ? w : e, zn, WATER_Y), STONE, V3{k ? 1.0 : -1.0, 0, 0}); }
      face(mb, G(w, zn, -1.0), G(e, zn, -1.0), G(e, z0, -1.0), G(w, z0, -1.0), scale(STONE, 0.6), UP * -1.0); deep({w - 28, zn - 3}, {w, zn - 3}, V3{0, 0, -1}); deep({e, zn - 3}, {e + 28, zn - 3}, V3{0, 0, -1}); }      // (Belmont from the bridge to Western Avenue, and on past the bridge; Addison, which takes the river on a plain concrete span [ASSUMED])
    bridge(mb);
    // the lots: cars stood on cinders and asphalt
    const P2 lotS[] = {{-290, 684}, {-236, 662}, {-236, 894}, {-300, 894}, {-300, 830}}, lotT[] = {{-404, 838}, {-300, 832}, {-300, 894}, {-404, 894}};
    const P2 yard[] = {{-716, 640}, {-668, 640}, {-640, 684}, {-640, 735}, {-660, 742}, {-694, 682}}, court[] = {{-475, 655}, {-434, 655}, {-434, 676}, {-475, 676}}, lane[] = {{-727, 588}, {-560, 586}, {-560, 604}, {-727, 605}};
    const P2 lotN[] = {{-484, 482}, {-440, 462}, {-392, 443}, {-362, 456}, {-324, 486}, {-320, 508}, {-352, 530}, {-468, 530}}, grove[] = {{-640, 642}, {-536, 636}, {-531, 690}, {-566, 684}, {-640, 668}};
    const P2 plaza[] = {{-324, 583}, {-244, 595}, {-228.1, 596}, {-227.1, 637}, {-240, 646}, {-286, 672}, {-304, 672}, {-322, 648}, {-330, 612}};
    patch(mb, lotS, 5, ASPHALT, 1); patch(mb, lotT, 4, ASPHALT, 1); patch(mb, yard, 6, PAVE, 1); patch(mb, court, 4, PAVE, 1); patch(mb, lane, 4, PAVE, 1); patch(mb, lotN, 8, CINDER, 1); patch(mb, grove, 5, DIRT, 1); patch(mb, plaza, 9, PAVE, 1);
    const P2 field[] = {{-622, 128}, {-536, 128}, {-536, 418}, {-622, 418}}, turf[] = {{-607, 330}, {-607, 232}, {-602, 216}, {-592, 207}, {-579, 203}, {-566, 207}, {-556, 216}, {-551, 232}, {-551, 330}, {-556, 338}, {-566, 347}, {-579, 351}, {-592, 347}, {-602, 338}};
    patch(mb, field, 4, K(0.47, 0.46, 0.31), 1); patch(mb, turf, 14, K(0.36, 0.43, 0.23), 2); path(mb, OVAL, 15, 7, CINDER, 3);
    // the midway and the roads, the groves' and the school's walks
    path(mb, MIDWAY, 8, 14, PAVE, 2); path(mb, ROAD_E, 8, 10, PAVE, 2); path(mb, ROAD_M, 7, 9, PAVE, 2); path(mb, ROAD_W, 12, 10, PAVE, 2); path(mb, ROAD_R, 13, 11, PAVE, 2); path(mb, ROAD_N, 15, 8, PAVE, 2); path(mb, ROAD_B, 6, 8, PAVE, 2);
    static const double JN[9][3] = {{-603, 831, 5.7}, {-737, 600, 5.6}, {-478, 597, 6}, {-528, 598, 5}, {-298, 652, 5.6}, {-476, 661, 6}, {-380, 766, 5.4}, {-552, 837, 5.6}, {-727, 598, 6.8}}; for (int j = 0; j < 9; j++) { P2 q[8]; for (int k = 0; k < 8; k++) q[k] = P2{JN[j][0] + JN[j][2] * m_cos(PI / 4 * k + 0.39), JN[j][1] + JN[j][2] * m_sin(PI / 4 * k + 0.39)}; patch(mb, q, 8, PAVE, 1); }      // (where two of them meet)
    const Col grit = K(0.55, 0.52, 0.43); path(mb, WALK1, 11, 4.5, grit, 1); path(mb, WALK2, 11, 3.5, grit, 1); path(mb, WALK3, 4, 5, grit, 1); path(mb, WALK4, 8, 6, grit, 1); path(mb, WALK5, 4, 4, grit, 1); path(mb, WALK6, 2, 9, grit, 1);
    { const Col pale = K(0.60, 0.58, 0.52); static const P2 S1[] = {{-490, 335}, {-236, 335}}, S2[] = {{-341, 113}, {-341, 333}}, S3[] = {{-363, 250}, {-238, 250}}, S4[] = {{-238.5, 120}, {-262, 132}, {-318, 141}, {-341, 153}}, S5[] = {{-528, 113}, {-528, 332}, {-490, 335}}; path(mb, S1, 2, 3.5, pale, 1); path(mb, S2, 2, 3, pale, 2); path(mb, S3, 2, 3, pale, 1); path(mb, S4, 4, 3, pale, 1); path(mb, S5, 3, 3, pale, 1); }
    auto along = [&](const P2* q, int n, double r) { for (int i = 0; i + 1 < n; i++) { const double dx = q[i + 1].x - q[i].x, dz = q[i + 1].z - q[i].z; const int m = (int)(m_sqrt(dx * dx + dz * dz) / (r + 1)) + 1; for (int k = 0; k <= m; k++) { const double f = (double)k / m, x = q[i].x + dx * f, z = q[i].z + dz * f; take(x - r, x + r, z - r, z + r); } } };
    along(MIDWAY, 8, 6.5); along(ROAD_E, 8, 4.6); along(ROAD_M, 7, 4); along(ROAD_W, 12, 4.6); along(ROAD_R, 13, 5.2); along(ROAD_N, 15, 3.6); along(ROAD_B, 6, 3.6); along(WALK1, 11, 1.6); along(WALK2, 11, 1.2); along(WALK3, 4, 1.8); along(WALK4, 8, 2.4); along(WALK5, 4, 1.4);
    take(-330, -224, 575, 672); take(-404, -224, 838, 898); take(-300, -224, 662, 898); take(-478, -324, 446, 530); take(-630, -530, 113, 424); take(-528, -224, 113, 345); take(-642, -590, 784, 832);      // (the last: open ground between the Bobs and the river road, on the photograph)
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
        if (FINE()) for (int k = 0; k <= 34; k++) strip(mb, P(-L - 4.5 + k * (2 * L + 9) / 34, e * (hw + 1.3), y0), P(-L - 4.5 + k * (2 * L + 9) / 34, e * (hw + 1.3), y0 + 1.1), 0.09, o, iron);
    }
    box(mb, -L - 4.6, -L - 0.4, -hw - 5.4, -hw - 1.6, FY, 4.2, BRICK, BRICK); { const double a = -L - 5.0, b = -L, c = -hw - 5.8, d = -hw - 1.2; const V3 r = P((a + b) / 2, (c + d) / 2, 6.0); tri(mb, P(a, c, 4.2), P(b, c, 4.2), r, RED, UP - S); tri(mb, P(a, d, 4.2), P(b, d, 4.2), r, RED, UP + S); tri(mb, P(a, c, 4.2), P(a, d, 4.2), r, RED, UP - E); tri(mb, P(b, c, 4.2), P(b, d, 4.2), r, RED, UP + E); face(mb, P(a, c, 4.2), P(b, c, 4.2), P(b, d, 4.2), P(a, d, 4.2), scale(BRICK, 0.6), UP * -1.0); }
    for (int k = 0; k < 2; k++) { plate(mb, -L - 4.0 + k * 1.9, -L - 2.7 + k * 1.9, -hw - 1.56, 1.6, 3.4, on(K(0.22, 0.24, 0.26), 60)); }
}

// ============================================================================================================================
// The Pair-O-Chutes
// ============================================================================================================================
// A landmark of its own (MODEL_PAIR_O_CHUTES): seen, as they all are, from as far off as it stands over the horizon; its yard is the park's.
// Twelve ribs about a ring; each an upright laced mast 0.4 m deep in its upper part whose outer chord runs out from about 44 m down to
// stand 9.3 m from the middle at the ground (photographs from the west, the north and the south-east); level rings every 4 m; two broad
// arms, each a truss that widens to a gallery bent round the tower with three stations, a parachute to each (they are what moves of it:
// below). By the shadow of its head on the photograph of 1938-39 and by the colour air view 60 to 67 m high; 64 m (210 ft) taken. The six
// parachutes stand open on the ground on that air view, 15 m from the tower's middle, due east and west of it and 36 degrees to either side:
// so the arms lie east and west, and the stations of either stand on a round of 15.9 m about the tower.
const double TOWER_X = -381, TOWER_Z = 804, TOWER_H = 64.0, ARM_DEG = 0;
double rib_in(double y) { static const double yy[5] = {0, 12, 26, 40, 64}, rr[5] = {6.42, 6.12, 5.72, 5.41, 5.24}; for (int i = 0; i < 4; i++) if (y <= yy[i + 1]) return rr[i] + (rr[i + 1] - rr[i]) * (y - yy[i]) / (yy[i + 1] - yy[i]); return rr[4]; }
double rib_out(double y) { static const double yy[8] = {0, 6, 12, 20, 28, 36, 44, 64}, rr[8] = {9.33, 8.49, 7.88, 7.17, 6.60, 6.14, 5.83, 5.63}; for (int i = 0; i < 7; i++) if (y <= yy[i + 1]) return rr[i] + (rr[i + 1] - rr[i]) * (y - yy[i]) / (yy[i + 1] - yy[i]); return rr[7]; }
// Dark steel by day. After dark floodlights at its foot light it nearly white against the sky, brighter than anything else in the park but the parachutes (a night photograph from over the
// lagoon): more than its own colour in lamplight, so it has the normal of what glows then in its own colour, three times as bright (gfx.h: stained glass). (Until 0.3.61 it was the colour it
// is by day, in lamplight; the owner, 2 January 2027, at dusk: "parachute tower is active but not lit up".)
const Col T_STEEL = K(0.235, 0.226, 0.200), T_STEEL2 = K(0.190, 0.183, 0.162); const double FLOODLIT = 3;
// its six stations, in its own frame: 0 to 2 on the east arm, 3 to 5 on the other; where a parachute hangs, the way out from the tower there and the way square to that; and the way each of a parachute's five guide wires lies from there
const double HEAD_R = 5.63, ARM_R = 16.3, HANG_R = 15.9, ARM_Y = TOWER_H - 2.9, STEP_A = 0.637;
struct Station { V3 at, o, t; };
Station station(int j) { const double sd = j < 3 ? 1 : -1, p = (j % 3 - 1) * STEP_A; const V3 o = H(sd * m_cos(p), sd * m_sin(p)); return {P(sd * HANG_R * m_cos(p), sd * HANG_R * m_sin(p), 0), o, cross(o, UP)}; }
V3 arm5(const Station& s, int e) { const double a = 2 * PI * e / 5; return s.o * m_cos(a) + s.t * m_sin(a); }
void tower(MeshBuilder& mb) {
    frame(TOWER_X, TOWER_Z, ARM_DEG);
    const int N = 12; const double Hh = TOWER_H, step = 4.0; const int rows = (int)(Hh / step + 0.5);
    auto at = [&](int k, double r, double y) { const double a = 2 * PI * (k + 0.5) / N; return P(r * m_cos(a), r * m_sin(a), y); };
    auto out = [&](double k) { const double a = 2 * PI * (k + 0.5) / N; return H(m_cos(a), m_sin(a)); };
    if (FAR_()) {
        // from kilometres off: its shaft as a half-clear drum of the lattice's own darkness, six ribs through it, its rings, its arms
        static const double Y[4] = {FY, 14, 34, 64};
        for (int k = 0; k < 6; k++) for (int j = 0; j < 3; j++) {
            const double y0 = Y[j], y1 = Y[j + 1], r0 = (rib_in(y0) + rib_out(y0)) / 2, r1 = (rib_in(y1) + rib_out(y1)) / 2;
            veil(mb, at(2 * k, r0, y0), at(2 * k + 2, r0, y0), at(2 * k + 2, r1, y1), at(2 * k, r1, y1), K(0.15, 0.17, 0.16), 0.36, out(2 * k + 1), 3);
            strip(mb, at(2 * k, rib_out(y0), y0), at(2 * k, rib_out(y1), y1), 0.75, out(2 * k), T_STEEL, FLOODLIT);
        }
    } else {
        for (int k = 0; k < N; k++) {
            const V3 o = out(k), t = cross(o, UP); const double cw = FINE() ? 0.24 : 0.5;
            for (int j = 0; j < rows; j++) {
                const double y0 = j * step, y1 = y0 + step, yf = j ? y0 : FY; const V3 a0 = at(k, rib_in(y0), y0), a1 = at(k, rib_in(y1), y1), b0 = at(k, rib_out(y0), y0), b1 = at(k, rib_out(y1), y1), af = at(k, rib_in(yf), yf), bf = at(k, rib_out(yf), yf);      // (yf: its feet go down to the plain about the park, on which it stands while the park's own ground is not drawn)
                strip(mb, af, a1, cw, o, T_STEEL2, FLOODLIT); strip(mb, bf, b1, cw, o, T_STEEL, FLOODLIT);
                if (FINE()) { strip(mb, af, a1, cw * 0.8, t, T_STEEL2, FLOODLIT); strip(mb, bf, b1, cw * 0.8, t, T_STEEL, FLOODLIT); }
                if (FINE() || j < 9) strip(mb, j % 2 ? a0 : b0, j % 2 ? b1 : a1, FINE() ? 0.09 : 0.16, t, T_STEEL2, FLOODLIT);      // the rib's lacing
                if (FINE()) strip(mb, j % 2 ? b0 : a0, j % 2 ? a1 : b1, 0.09, t, T_STEEL2, FLOODLIT);
                // the ring at the panel's head, and the ties between two ribs
                const V3 c1 = at(k + 1, rib_in(y1), y1), d1 = at(k + 1, rib_out(y1), y1), d0 = at(k + 1, rib_out(y0), y0); const V3 om = out(k + 0.5);
                strip(mb, a1, c1, FINE() ? 0.18 : 0.26, om, T_STEEL2, FLOODLIT); if (y1 <= 40) strip(mb, b1, d1, FINE() ? 0.18 : 0.26, om, T_STEEL, FLOODLIT);
                if (y1 <= 40 && (FINE() || j % 2 == k % 2)) strip(mb, b0, d1, FINE() ? 0.06 : 0.12, om, T_STEEL2, FLOODLIT);
                if (y1 <= 40 && FINE()) strip(mb, d0, b1, 0.06, om, T_STEEL2, FLOODLIT);
                if (!FINE() && j % 2 == 0) veil(mb, af, at(k + 1, rib_in(yf), yf), at(k + 1, rib_in(y1 + step), y1 + step), at(k, rib_in(y1 + step), y1 + step), K(0.14, 0.16, 0.15), 0.24, om, 3);
            }
            if (FINE()) {                                                 // its two footings, a block of concrete under either leg
                const V3 C1 = C, E1 = E, S1 = S; const Col cc = K(0.60, 0.59, 0.55); C = at(k, 0, 0); E = o; S = V3{-o.z, 0, o.x};
                box(mb, rib_out(0) - 0.55, rib_out(0) + 0.55, -0.5, 0.5, -0.3, 0.5, cc, scale(cc, 1.06)); box(mb, rib_in(0) - 0.4, rib_in(0) + 0.4, -0.4, 0.4, -0.3, 0.36, cc, scale(cc, 1.06)); C = C1; E = E1; S = S1;
            }
        }
    }
    // the head: the machinery's two heavy rings, the deck with its rail, the spokes of its open roof up to the flagpole
    const int hs = FAR_() ? 6 : 12;
    drum(mb, 0, 0, HEAD_R + 0.1, HEAD_R + 0.1, Hh - 5.2, Hh - 4.4, hs, T_STEEL2, PI / 12, FLOODLIT); drum(mb, 0, 0, HEAD_R + 0.2, HEAD_R + 0.2, Hh - 0.5, Hh + 0.3, hs, T_STEEL2, PI / 12, FLOODLIT);
    if (!FAR_()) { disc(mb, 0, 0, 1.2, HEAD_R + 0.1, Hh, hs, T_STEEL2, PI / 12, false, FLOODLIT); disc(mb, 0, 0, 1.2, HEAD_R + 0.1, Hh - 0.06, hs, T_STEEL2, PI / 12, true, FLOODLIT);
        for (int k = 0; k < N; k++) { strip(mb, at(k, HEAD_R + 0.1, Hh + 0.3), at(k, 0.3, Hh + 2.4), 0.14, UP, T_STEEL, FLOODLIT); if (FINE()) { strip(mb, at(k, HEAD_R + 0.15, Hh + 1.2), at(k + 1, HEAD_R + 0.15, Hh + 1.2), 0.08, out(k + 0.5), T_STEEL, FLOODLIT); stick(mb, at(k, HEAD_R + 0.15, Hh), at(k, HEAD_R + 0.15, Hh + 1.2), 0.08, T_STEEL, FLOODLIT); } } }
    stick(mb, P(0, 0, Hh), P(0, 0, Hh + 9.5), FAR_() ? 0.4 : 0.16, K(0.80, 0.80, 0.76)); if (!FAR_()) { tri(mb, P(0, 0, Hh + 9.3), P(0, 0, Hh + 7.9), P(2.6, 0.5, Hh + 8.3), RED, S); tri(mb, P(0, 0.02, Hh + 9.3), P(0, 0.02, Hh + 7.9), P(2.6, 0.52, Hh + 8.3), RED, S * -1.0); }
    if (FINE()) {                                                         // the lift up its middle
        for (int e = 0; e < 4; e++) stick(mb, P(e % 2 ? 1.1 : -1.1, e / 2 ? 1.1 : -1.1, 0), P(e % 2 ? 1.1 : -1.1, e / 2 ? 1.1 : -1.1, Hh), 0.12, T_STEEL2, FLOODLIT);
        for (int j = 1; j < 32; j++) for (int e = 0; e < 4; e++) strip(mb, P(e % 2 ? 1.1 : -1.1, e < 2 ? -1.1 : 1.1, j * 2.0), P(e == 0 || e == 3 ? 1.1 : -1.1, e == 0 || e == 2 ? -1.1 : 1.1, j * 2.0), 0.08, UP, T_STEEL2, FLOODLIT);
        box(mb, -0.9, 0.9, -0.9, 0.9, 27.0, 29.4, K(0.30, 0.31, 0.30), IRON, true);
    }
    // the two arms
    const double R = ARM_R, yt0 = Hh - 0.3, yb0 = Hh - 5.0, yt = Hh - 1.3, yb = ARM_Y, A = 0.80, w1 = FAR_() ? 0.8 : FINE() ? 0.20 : 0.34, w2 = FAR_() ? 0.5 : FINE() ? 0.10 : 0.18; const int na = FAR_() ? 3 : FINE() ? 12 : 6;
    for (int sd = 1; sd >= -1; sd -= 2) {
        auto arc = [&](double phi, double r, double y) { return P(sd * r * m_cos(phi), sd * r * m_sin(phi), y); };
        for (int k = 0; k < na; k++) {                                    // the curved gallery: a floor, two rails
            const double p0 = -A + 2 * A * k / na, p1 = -A + 2 * A * (k + 1) / na, pm = (p0 + p1) / 2; const V3 o = H(sd * m_cos(pm), sd * m_sin(pm));
            face(mb, arc(p0, R - 0.5, yb), arc(p1, R - 0.5, yb), arc(p1, R + 0.5, yb), arc(p0, R + 0.5, yb), T_STEEL2, UP, FLOODLIT);
            strip(mb, arc(p0, R + 0.5, yb + 0.2), arc(p1, R + 0.5, yb + 0.2), w1 * 1.3, o, T_STEEL2, FLOODLIT); strip(mb, arc(p0, R + 0.5, yt), arc(p1, R + 0.5, yt), w1 * 0.8, o, T_STEEL, FLOODLIT);
            if (!FAR_()) { strip(mb, arc(p0, R + 0.5, yb), arc(p0, R + 0.5, yt), w2, o, T_STEEL, FLOODLIT); strip(mb, arc(p0, R + 0.5, yb), arc(p1, R + 0.5, yt), w2, o, T_STEEL, FLOODLIT); }
            if (!FINE()) veil(mb, arc(p0, R + 0.4, yb), arc(p1, R + 0.4, yb), arc(p1, R + 0.4, yt), arc(p0, R + 0.4, yt), K(0.14, 0.16, 0.15), 0.40, o, 3);
        }
        for (int j = 0; j < 5; j++) {                                     // the trusses out from the tower: five, fanned
            const double f = (j - 2) / 2.0, p1 = f * A, r0 = HEAD_R - 0.05, u0 = r0 * m_cos(p1), v0 = r0 * m_sin(p1);
            auto T = [&](double s, bool top) { const V3 a = P(sd * u0, sd * v0, top ? yt0 : yb0), b = arc(p1, R, top ? yt : yb); return mix(a, b, s); };
            if (FAR_() && j % 2) continue;
            strip(mb, T(0, true), T(1, true), w1, UP, T_STEEL, FLOODLIT); strip(mb, T(0, false), T(1, false), w1, UP, T_STEEL2, FLOODLIT);
            const V3 across = cross(normalize(T(1, true) - T(0, true)), UP); if (!FAR_()) { strip(mb, T(0, true), T(1, true), w1, across, T_STEEL, FLOODLIT); strip(mb, T(0, false), T(1, false), w1, across, T_STEEL2, FLOODLIT); }
            const int np = FAR_() ? 0 : 4; for (int q = 0; q < np; q++) { const double s0 = (double)q / np, s1 = (double)(q + 1) / np; strip(mb, T(s0, q % 2 == 0), T(s1, q % 2 != 0), w2, across, T_STEEL, FLOODLIT); strip(mb, T(s1, true), T(s1, false), w2, across, T_STEEL, FLOODLIT);
                if (j < 4 && q > 0) { const double p2 = (j - 1) / 2.0 * A; const V3 a = P(sd * r0 * m_cos(p2), sd * r0 * m_sin(p2), yb0), b = arc(p2, R, yb); strip(mb, T(s0, false), mix(a, b, s0), w2, UP, T_STEEL2, FLOODLIT); if (FINE()) strip(mb, T(s0, false), mix(a, b, s1), w2, UP, T_STEEL2, FLOODLIT); } }
            if (!FINE()) veil(mb, T(0, false), T(1, false), T(1, true), T(0, true), K(0.14, 0.16, 0.15), FAR_() ? 0.45 : 0.22, across, 3);
        }
        for (int j = 0; j < 3; j++) {                                     // the three stations: an outrigger; a star of five arms under its end, a guide wire from each down to the ground
            const Station s = station((sd > 0 ? 0 : 3) + j); const double p = (j - 1) * STEP_A; const V3 tip = arc(p, R + 4.6, yb + 0.35), m = s.at + UP * (yb - 0.05);
            for (int e = -1; e <= 1; e++) strip(mb, arc(p, R + 0.5, e ? yb : yt) + s.t * (e * 0.9), tip, w1, e ? UP : s.t, T_STEEL, FLOODLIT);
            if (FAR_()) strip(mb, m - s.t * 2.7, m + s.t * 2.7, w1, s.o, T_STEEL2, FLOODLIT);
            else for (int e = 0; e < 5; e++) { const V3 d = arm5(s, e), q = cross(d, UP); strip(mb, m, m + d * 3.65, w1, UP, T_STEEL2, FLOODLIT); strip(mb, m, m + d * 3.65, w1 * 0.8, q, T_STEEL2, FLOODLIT); if (FINE()) { const V3 g = s.at + d * 3.9 + UP * 0.1, h = m + d * 3.55; veil(mb, g, g + q * 0.05, h + q * 0.05, h, IRON, 0.42, d); veil(mb, g, g + d * 0.05, h + d * 0.05, h, IRON, 0.42, q); } }
        }
    }
}
// its yard, which is the park's: the six places where the seats come down, a fence of white panels with dark lozenges, the ticket house, its name in lights toward the
// lagoon [the fence and the sign from photographs; their places ESTIMATED]
void tower_yard(MeshBuilder& mb) {
    take(-406, -361, 781, 826); { const P2 way[2] = {{TOWER_X + 1, 768}, {TOWER_X, 786}}; path(mb, way, 2, 9, PAVE, 2); P2 q[16]; for (int k = 0; k < 16; k++) q[k] = P2{TOWER_X + 20.4 * m_cos(PI / 8 * k), TOWER_Z + 20.4 * m_sin(PI / 8 * k)}; patch(mb, q, 16, K(0.58, 0.55, 0.48), 1); }
    frame(TOWER_X, TOWER_Z, ARM_DEG);
    if (FINE()) for (int j = 0; j < 6; j++) { const V3 q = station(j).at - C; const double u = dot(q, E), v = dot(q, S); disc(mb, u, v, 0, 3.4, 0.16, 12, K(0.34, 0.30, 0.24)); drum(mb, u, v, 3.4, 3.4, -0.2, 0.16, 12, K(0.30, 0.27, 0.22)); }
    frame(TOWER_X, TOWER_Z); const int nf = 24; const double fr = 20.5;
    for (int k = 0; k < nf; k++) {
        const double a0 = 2 * PI * k / nf, a1 = 2 * PI * (k + 1) / nf, am = (a0 + a1) / 2; if (k == 17 || k == 18 || m_cos(am) > 0.80) continue;      // (the way in, on the north; on the east the castle's walls close it)
        const V3 o = H(m_cos(am), m_sin(am)), a = P(fr * m_cos(a0), fr * m_sin(a0), 0), b = P(fr * m_cos(a1), fr * m_sin(a1), 0);
        face(mb, a, b, b + UP * 1.5, a + UP * 1.5, WHITE, o); face(mb, a - o * 0.05, b - o * 0.05, b - o * 0.05 + UP * 1.5, a - o * 0.05 + UP * 1.5, scale(WHITE, 0.8), o * -1.0); face(mb, a + UP * 1.5, b + UP * 1.5, b - o * 0.05 + UP * 1.5, a - o * 0.05 + UP * 1.5, WHITE, UP);
        if (FINE()) { const V3 m = (a + b) * 0.5 + o * 0.03 + UP * 0.78, t = normalize(b - a); face(mb, m - t * 0.7, m - UP * 0.42, m + t * 0.7, m + UP * 0.42, K(0.20, 0.22, 0.26), o); bar(mb, a, a + UP * 1.65, 0.14, RED); }
    }
    for (int k = 0; k < 8; k++) {                                         // the floodlights, on posts within the fence, each turned up to the tower [the light is the night photograph's; their number and places ASSUMED]
        const double a = 2 * PI * (k + 0.5) / 8; const V3 o = H(m_cos(a), m_sin(a)), t = cross(UP, o), d = normalize(o * -1.0 + UP * 1.5), s = cross(d, t), q = P(18.6 * m_cos(a), 18.6 * m_sin(a), 2.3);
        bar(mb, q - UP * 2.5, q - UP * 0.25, 0.10, IRON); const int n = FINE() ? 10 : 6;
        for (int i = 0; i < n; i++) { const double b0 = 2 * PI * i / n, b1 = 2 * PI * (i + 1) / n; const V3 r0 = t * m_cos(b0) + s * m_sin(b0), r1 = t * m_cos(b1) + s * m_sin(b1);
            face(mb, q - d * 0.28 + r0 * 0.14, q - d * 0.28 + r1 * 0.14, q + d * 0.10 + r1 * 0.30, q + d * 0.10 + r0 * 0.30, K(0.24, 0.26, 0.25), r0 + r1); tri(mb, q + d * 0.08, q + d * 0.08 + r0 * 0.28, q + d * 0.08 + r1 * 0.28, BULB, d, 1); }
    }
    box(mb, -4.6, 4.6, -21.6, -19.2, 0, 2.9, on(WHITE, GLOW_), RED); box(mb, -5.4, 5.4, -22.8, -18.8, 2.9, 3.25, RED, ORANGE, true);
    box(mb, -5.9, 5.9, -22.42, -22.28, 3.25, 4.95, K(0.12, 0.14, 0.30), WHITE);
    word(mb, P(0, -22.46, 3.62), E * -1.0, S * -1.0, "PAIR-O-CHUTES", 0.95, 0.13, BULB, 1, 1.9); lights(mb, P(-5.9, -22.45, 5.02), P(5.9, -22.45, 5.02), 0.4, S * -1.0);
    if (FINE()) for (int k = 0; k < 2; k++) face(mb, P(-3.4 + k * 4.0, -21.63, 0.9), P(-0.6 + k * 4.0, -21.63, 0.9), P(-0.6 + k * 4.0, -21.63, 2.3), P(-3.4 + k * 4.0, -21.63, 2.3), on(K(0.20, 0.19, 0.16), 0), S * -1.0);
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
// where the river road goes through under the Comet: no timber stands in it there below this height, a beam on either side carries what is over it
struct Gap { double x, z, r; }; const Gap GAPS[] = {{-762.3, 510, 9.5}, {-739.5, 582.5, 5}}; const double GAP_H = 4.9;
double gap_at(V3 p) { for (int k = 0; k < 2; k++) { const double x = p.x - C0.x - 495 - GAPS[k].x, z = p.z - C0.z + 650 - GAPS[k].z; if (x * x + z * z < GAPS[k].r * GAPS[k].r) return GAP_H; } return 0; }
// a coaster on its trestle. HW: half from post to post. lit0, lit1: how high its rails stand where bulbs follow them after dark (none below)
const double HW = 1.45;
void coaster(MeshBuilder& mb, const Pt* q, int nq, double litOver, Col wood = TIMBER) {
    Vec<Smp> c; const double st = course(q, nq, FINE() ? 3.9 : 8.0, c); const int n = c.n; const double g0 = C0.y;      // (g0: the ground)
    auto A = [&](int i, double o, double dy) { const Smp& s = c[(i % n + n) % n]; return s.p + s.r * o + UP * (dy - o * m_tan(bank_of(c, (i % n + n) % n))); };
    if (FAR_()) {
        // from farther off, bay for bay as the near form has it, but for the single sticks: its sheets a little denser for them, the plank and the handrail along either edge as one. The bays lower than the sheds about them are left out
        for (int i = 0; i < n; i++) { const int j = (i + 1) % n; const double h = c[i].p.y - g0, h2 = c[j].p.y - g0; if (m_max(h, h2) < 4.5) continue;
            for (int e = -1; e <= 1; e += 2) { const V3 a = c[i].p + c[i].r * (e * HW), b = c[j].p + c[j].r * (e * HW), o = c[i].r * (double)e;
                veil(mb, V3{a.x, g0 + FY, a.z}, V3{b.x, g0 + FY, b.z}, b, a, wood, 0.37, o); strip(mb, A(i, e * HW, 0.24), A(j, e * HW, 0.24), 0.70, c[i].r, wood); if (h > litOver && h2 > litOver) strip(mb, A(i, e * HW, 1.04), A(j, e * HW, 1.04), 0.14, o, BULB, 1); }
            face(mb, A(i, -1.0, -0.05), A(j, -1.0, -0.05), A(j, 1.0, -0.05), A(i, 1.0, -0.05), TRACK, UP); }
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
    Vec<float> low; for (int i = 0; i < n; i++) { const double g = gap_at(c[i].p); low.push((float)(g > 0 && c[i].p.y - g0 > g + 1.5 ? g : 0)); }
    const double lev = FINE() ? 3.6 : 7.2, pw = FINE() ? 0.16 : 0.30, lw = FINE() ? 0.14 : 0.26; const Col dim = scale(wood, 0.93); const double off = 0.07;      // (off: ledgers are bolted to one face of the posts, braces to the other)
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n; const Smp& s = c[i]; const double h = s.p.y - g0, h2 = c[j].p.y - g0; const V3 slant = normalize(s.t + s.r);
        // the bent: two posts up to the handrail, a cap under the rails, ledgers and braces across it
        for (int e = -1; e <= 1; e += 2) {
            const V3 a = post(i, e, low[i] > 0 ? low[i] : -0.3), b = A(i, e * HW, 0.95); strip(mb, a, b, pw, slant, wood); if (FINE()) strip(mb, a, b, pw, normalize(s.t - s.r), dim);
            // on a tall bent a raking leg outside each post
            if (h > 7.5 && !(low[i] > 0) && (FINE() || i % 2 == 0)) { const double o = foot[i * 2 + (e > 0)] + 0.20 * h; V3 f = s.p + s.r * (e * o); f.y = g0 - 0.2; strip(mb, f, post(i, e, h * 0.78), pw, slant, dim); if (FINE()) strip(mb, f, post(i, e, h * 0.78), pw * 0.8, s.r, dim); }
        }
        strip(mb, A(i, -HW - 0.15, -0.32), A(i, HW + 0.15, -0.32), FINE() ? 0.26 : 0.30, s.t, wood);
        const int nl = (int)((h - 0.9) / lev);
        for (int k = 1; k <= nl; k++) {
            const double y = k * lev, y0 = m_max((k - 1) * lev + 0.15, (double)low[i]); if (y <= low[i]) continue; strip(mb, post(i, -1, y) + s.t * off, post(i, 1, y) + s.t * off, lw, s.t, wood);
            if (FINE()) strip(mb, post(i, (i + k) % 2 ? -1 : 1, y0) - s.t * off, post(i, (i + k) % 2 ? 1 : -1, y) - s.t * off, 0.10, s.t, dim);
        }
        if (FINE() && h - nl * lev > 1.6) strip(mb, post(i, i % 2 ? -1 : 1, nl * lev + 0.15) - s.t * off, post(i, i % 2 ? 1 : -1, h - 0.4) - s.t * off, 0.10, s.t, dim);
        // along the track: ledgers from bent to bent, a brace in each bay
        const int both = (int)((m_min(h, h2) - 0.4) / lev);
        for (int e = -1; e <= 1; e += 2) {
            const double lo = m_max(low[i], low[j]); if (lo > 0) bar(mb, post(i, e, lo), post(j, e, lo), 0.36, wood);
            for (int k = 1; k <= both; k++) if (k * lev > lo) strip(mb, post(i, e, k * lev) + s.r * (e * off), post(j, e, k * lev) + s.r * (e * off), lw, s.r, wood);
            for (int k = 0; k <= both; k++) { const double ya = m_max(k * lev + 0.15, lo), yb = (k + 1) * lev; const bool up = (i + k) % 2 == 0; const double top = m_min(yb, (up ? h2 : h) - 0.4); if (top - ya < 1.0) continue; strip(mb, post(up ? i : j, e, ya) - s.r * (e * off), post(up ? j : i, e, top) - s.r * (e * off), FINE() ? 0.10 : 0.16, s.r, dim); }
            // the plank along the rails' edge and the two handrails
            strip(mb, A(i, e * HW, FINE() ? 0.12 : 0.18), A(j, e * HW, FINE() ? 0.12 : 0.18), FINE() ? 0.24 : 0.55, s.r, wood); strip(mb, A(i, e * HW, 0.92), A(j, e * HW, 0.92), FINE() ? 0.11 : 0.17, s.r, wood);
            if (FINE() && e > 0) strip(mb, A(i, e * HW, 0.54), A(j, e * HW, 0.54), 0.08, s.r, wood);      // (a middle rail on the side of the walk)
            if (!FINE() && h + h2 > 3.0) { const V3 a = post(i, e, lo), b = post(j, e, lo); veil(mb, a, b, post(j, e, h2), post(i, e, h), wood, 0.30, s.r * (double)e); }
            if (litOver > 0 && h > litOver && h2 > litOver) lights(mb, A(i, e * HW, 1.04), A(j, e * HW, 1.04), 1.5, s.r * (double)e, 0.08);
        }
        // the track: rails on their planks, the ties under them (from farther off one dark band)
        if (FINE()) {
            for (int e = -1; e <= 1; e += 2) { const V3 a0 = A(i, e * 0.60 - 0.13, 0), a1 = A(i, e * 0.60 + 0.13, 0), b0 = A(j, e * 0.60 - 0.13, 0), b1 = A(j, e * 0.60 + 0.13, 0); face(mb, a0, b0, b1, a1, RAIL, UP); strip(mb, A(i, e * 0.60, -0.10), A(j, e * 0.60, -0.10), 0.18, s.r, TRACK); }
            for (int k = 0; k < 3; k++) { const double f = (k + 0.5) / 3; strip(mb, mix(A(i, -1.35, -0.16), A(j, -1.35, -0.16), f), mix(A(i, 1.35, -0.16), A(j, 1.35, -0.16), f), 0.22, UP, TIE); }
            face(mb, A(i, 0.98, -0.08), A(j, 0.98, -0.08), A(j, 1.42, -0.08), A(i, 1.42, -0.08), scale(TIE, 1.05), UP);      // the walk beside it
        } else face(mb, A(i, -1.0, -0.05), A(j, -1.0, -0.05), A(j, 1.0, -0.05), A(i, 1.0, -0.05), TRACK, UP);
    }
    foot.release(); low.release(); c.release();
}
// the cars of a train standing on a track, from the place s0 on (metres along it), as long as `cars` of them
void train(MeshBuilder& mb, const Pt* q, int nq, double s0, int cars, double len, Col body, Col trim) {
    if (!FINE()) return;
    Vec<Smp> c; const double st = course(q, nq, 1.0, c); const int n = c.n;
    for (int k = 0; k < cars; k++) {
        const int i = ((int)((s0 + k * len) / st) % n + n) % n, j = (i + 2) % n, h = (i + n - 2) % n; const V3 o = c[i].p; const V3 t = normalize(c[j].p - c[h].p), r = c[i].r, up = cross(r, t);
        auto Q = [&](double a, double b, double y) { return o + t * a + r * b + up * y; }; const double L = len * 0.45, W = 0.78;
        for (int e = -1; e <= 1; e += 2) { face(mb, Q(-L, e * W, 0.12), Q(L, e * W, 0.12), Q(L, e * W, 0.75), Q(-L, e * W, 0.75), body, r * (double)e); face(mb, Q(-L, e * (W + 0.02), 0.52), Q(L, e * (W + 0.02), 0.52), Q(L, e * (W + 0.02), 0.62), Q(-L, e * (W + 0.02), 0.62), trim, r * (double)e); }
        face(mb, Q(L, -W, 0.12), Q(L, W, 0.12), Q(L - 0.1, W, 0.85), Q(L - 0.1, -W, 0.85), k == cars - 1 ? trim : body, t); face(mb, Q(-L, -W, 0.12), Q(-L, W, 0.12), Q(-L, W, 1.1), Q(-L, -W, 1.1), body, t * -1.0);
        face(mb, Q(-L, -W, 0.42), Q(L, -W, 0.42), Q(L, W, 0.42), Q(-L, W, 0.42), K(0.30, 0.14, 0.12), up); face(mb, Q(-L, -W, 1.1), Q(-L, W, 1.1), Q(-L + 0.18, W, 0.45), Q(-L + 0.18, -W, 0.45), K(0.35, 0.16, 0.13), t);
    }
    c.release();
}
// The Bobs (1924, F. A. Church and Prior): its lift runs up from the river road beside the station to the crest, over the top and down the
// south side to the banked bowl by the road, back up to the loop at the north-east corner, down the north side to the low loop, round the
// corner again lower, and home between the two (the air views from the river and from over Western Avenue)
const Pt BOBS[] = {{-600, 771, 3}, {-609, 777.5f, 3}, {-618, 783.5f, 3}, {-625.5f, 786, 2.8f}, {-631, 782.5f, 2.8f}, {-633.2f, 776, 2.8f}, {-630.2f, 769.6f, 3.2f}, {-623, 766, 4.4f},
    {-600, 756.3f, 10.4f}, {-578, 747.6f, 16.2f}, {-560, 740.5f, 20.4f}, {-552, 738.3f, 21}, {-544.5f, 741, 20.8f}, {-541, 749, 20}, {-545, 758, 18}, {-554, 764.5f, 13}, {-565, 770.5f, 6}, {-577, 777.5f, 2.2f}, {-590, 785, 2},
    {-601, 791.3f, 3}, {-608.5f, 797.3f, 4.8f}, {-611, 806.3f, 7.5f}, {-605.5f, 814, 10.5f}, {-596.3f, 816.5f, 12.6f}, {-587.5f, 811.6f, 13}, {-583, 801.5f, 12}, {-577.5f, 790.5f, 8.5f}, {-569, 781, 6}, {-557, 774.5f, 6.5f}, {-544, 768, 9}, {-533.5f, 758, 12}, {-528, 744.5f, 14.8f},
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
    {-750, 555, 8.4f}, {-753.5f, 541, 4.2f}, {-757.5f, 526, 5.6f}, {-762, 509, 9.8f}, {-766.5f, 489, 4}, {-771.5f, 468, 2.4f}, {-776, 450, 7.6f}, {-780.5f, 430, 2.6f}, {-784.5f, 410, 6.2f}, {-788.5f, 390, 2.4f}, {-794.5f, 369, 5.6f}, {-801, 348, 2.4f}, {-806.5f, 328, 5}, {-810.5f, 309, 6.6f}, {-810.5f, 296, 7}, {-805, 288, 7}, {-797, 290.5f, 6}, {-792, 302, 4.4f},
    {-788, 322, 2.4f}, {-784, 342, 4.8f}, {-780, 362, 2.4f}, {-777, 382, 4.4f}, {-773, 402, 2.4f}, {-768, 422, 4.4f}, {-763, 442, 2.4f}, {-758, 461, 4}, {-752, 477, 2.4f}, {-742, 489, 2.6f}, {-729, 494, 4}, {-716, 500, 3}, {-706, 512, 2.5f}, {-698, 529, 4}, {-692, 547, 2.5f}, {-687.5f, 564, 2.5f}, {-685.5f, 577, 2.5f}, {-690, 584.5f, 2.5f}, {-696, 583, 2.5f}};
// The Greyhound (the Gee Whiz of 1912): from its temple-fronted station its lift southward, the high turn at the Belmont Avenue end, up to
// the turn over the station, and twice more down and back, lower
const Pt GREYHOUND[] = {{-458, 681.5f, 2.4f}, {-446, 681.5f, 2.4f}, {-436.5f, 682.5f, 2.5f}, {-431.5f, 687.5f, 2.5f}, {-432, 695, 2.6f}, {-437, 703, 2.8f}, {-440.5f, 711, 3.4f}, {-440, 730, 10}, {-438.5f, 742, 14.4f}, {-437.5f, 750, 15.6f}, {-436.5f, 760, 13}, {-435.5f, 776, 4}, {-435, 790, 2.4f}, {-436, 811, 8}, {-438, 829, 2.8f}, {-440, 844, 5.2f},
    {-443, 861, 12}, {-445, 876, 16}, {-441, 888, 16.5f}, {-433, 894, 16}, {-424, 889, 15}, {-420.5f, 878, 13}, {-420, 864, 6}, {-420, 849, 2.4f}, {-420, 834, 2.4f}, {-420, 817, 7.4f}, {-420, 800, 2.4f}, {-420, 784, 6}, {-420, 769, 2.4f}, {-421, 752, 5}, {-421.5f, 735, 8}, {-421, 716, 12}, {-424, 702, 13.4f}, {-433, 693, 13.6f},
    {-444, 695.5f, 13}, {-449.5f, 706, 11.8f}, {-450.5f, 722, 9.4f}, {-450.5f, 738, 7.4f}, {-449.5f, 753, 7}, {-448, 770, 2.5f}, {-446, 787, 5.4f}, {-446, 804, 2.4f}, {-448, 822, 5}, {-450, 838, 2.4f}, {-449, 855, 4}, {-445, 867, 6}, {-437.5f, 873.5f, 6.4f}, {-430, 868.5f, 5.6f}, {-427.5f, 857, 4}, {-427.5f, 842, 2.4f}, {-427.5f, 826, 4.6f}, {-427.5f, 810, 2.4f},
    {-427.5f, 794, 4.2f}, {-427.5f, 778, 2.4f}, {-429, 763, 2.4f}, {-434, 752.5f, 2.3f}, {-443, 744, 2.2f}, {-452, 734, 2.2f}, {-456.5f, 721, 2.3f}, {-459, 707, 2.3f}, {-464.5f, 697, 2.4f}, {-468.5f, 689.5f, 2.4f}, {-466.5f, 683, 2.4f}};
const int NBOBS = (int)(sizeof(BOBS) / sizeof(BOBS[0])), NFLASH = (int)(sizeof(FLASH) / sizeof(FLASH[0])), NSTREAK = (int)(sizeof(STREAK) / sizeof(STREAK[0])), NCOMET = (int)(sizeof(COMET) / sizeof(COMET[0])), NGREY = (int)(sizeof(GREYHOUND) / sizeof(GREYHOUND[0]));
// each coaster: its course, from what height on bulbs follow its rails after dark, the train that stands in its station
const struct { const Pt* q; int n; double lit, at, len; int cars; Col body, trim; } COASTERS[5] = {{BOBS, NBOBS, 12.0, 4, 1.75, 11, K(0.62, 0.12, 0.10), CREAM}, {FLASH, NFLASH, 9.0, 2, 2.2, 8, K(0.72, 0.74, 0.76), K(0.30, 0.32, 0.34)},
    {STREAK, NSTREAK, 9.0, 6, 2.2, 7, K(0.30, 0.50, 0.74), WHITE}, {COMET, NCOMET, 11.0, 3, 2.2, 7, K(0.18, 0.34, 0.60), K(0.85, 0.72, 0.30)}, {GREYHOUND, NGREY, 9.5, 2, 2.2, 7, K(0.42, 0.44, 0.48), RED}};
void coasters(MeshBuilder& mb, int from = 0, int to = 5) { for (int k = from; k < to; k++) { const auto& c = COASTERS[k]; coaster(mb, c.q, c.n, c.lit); train(mb, c.q, c.n, c.at, c.cars, c.len, c.body, c.trim); } }

// ============================================================================================================================
// Houses and halls
// ============================================================================================================================
enum { FLAT, GABLE_U, GABLE_V, BARREL_U, BARREL_V, HIP };       // a roof's kind: its ridge (or its barrel) along u, along v
// a plain house in the frame: walls h high, a roof of that kind rising `rise` over them; its place kept clear of trees
CALLED void house(MeshBuilder& mb, double u0, double u1, double v0, double v1, double h, Col wall, Col roof, int kind = FLAT, double rise = 0, double over = 0.4) {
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
    const bool al = kind == GABLE_U || kind == BARREL_U; const int n = kind == GABLE_U || kind == GABLE_V ? 2 : FINE() ? 10 : 6;
    const double a0 = al ? v0 : u0, a1 = al ? v1 : u1, b0 = al ? u0 : v0, b1 = al ? u1 : v1, am = (a0 + a1) / 2, half = (a1 - a0) / 2;
    auto Q = [&](double a, double b, double y) { return al ? P(b, a, y) : P(a, b, y); };
    auto hy = [&](int k) { const double f = -1 + 2.0 * k / n; return h + (n == 2 ? rise * (1 - m_abs(f)) : rise * (1 - f * f)); }; auto ha = [&](int k) { const double f = -1 + 2.0 * k / n; return am + half * f + (k == 0 ? -over : k == n ? over : 0); };
    for (int k = 0; k < n; k++) {
        const double ya = hy(k) - (k == 0 ? over * 0.35 : 0), yb = hy(k + 1) - (k + 1 == n ? over * 0.35 : 0); const double m = -1 + (2.0 * k + 1) / n;
        face(mb, Q(ha(k), b0 - over, ya), Q(ha(k), b1 + over, ya), Q(ha(k + 1), b1 + over, yb), Q(ha(k + 1), b0 - over, yb), scale(roof, 1.0 - 0.06 * m), UP + (al ? S : E) * (m * 0.8));
        const double y0 = hy(k), y1 = hy(k + 1), p0 = am + half * (-1 + 2.0 * k / n), p1 = am + half * (-1 + 2.0 * (k + 1) / n);
        for (int e = 0; e < 2; e++) { const double b = e ? b1 : b0; const V3 o = (al ? E : S) * (e ? 1.0 : -1.0); face(mb, Q(p0, b, h), Q(p1, b, h), Q(p1, b, y1), Q(p0, b, y0), scale(wall, 0.97), o); }
    }
}
// a game booth or a stand, its front at v = 0 of the frame, u0 to u1, open under a striped awning, a sign board over it with a row of bulbs
void booth(MeshBuilder& mb, double u0, double u1, double depth, double h, Col wall, Col a, Col b, const char* name, Col sign = BLUE) {
    { const V3 q = P((u0 + u1) / 2, -depth / 2, 0) - C0; const double r = m_max(u1 - u0, depth) / 2; take(q.x - 495 - r, q.x - 495 + r, q.z + 650 - r, q.z + 650 + r); }
    box(mb, u0, u1, -depth, -1.6, -0.3, h, wall, scale(GREYROOF, 0.9));
    if (!FINE()) { plate(mb, u0 + 0.3, u1 - 0.3, -1.56, 0.9, h - 1.0, on(K(0.34, 0.26, 0.18), 20), 2); plate(mb, u0, u1, 0.02, h - 0.1, h + 1.0, on(sign, GLOW_), 2); face(mb, P(u0, -1.6, h - 0.1), P(u1, -1.6, h - 0.1), P(u1, 0, h - 0.1), P(u0, 0, h - 0.1), a, UP);
        face(mb, P(u0, 0, h - 0.1), P(u1, 0, h - 0.1), P(u1, 1.4, h - 0.9), P(u0, 1.4, h - 0.9), scale(a, 0.96), UP + S * 0.5); face(mb, P(u0, -0.6, 0), P(u1, -0.6, 0), P(u1, -0.6, 0.95), P(u0, -0.6, 0.95), scale(b, 0.9), S); lights(mb, P(u0, 0.04, h + 1.05), P(u1, 0.04, h + 1.05), 0.5, S); return; }
    // its inside, lit from dusk: a back wall of prizes, the counter
    box(mb, u0, u0 + 0.14, -1.6, 0, -0.3, h, wall, wall); box(mb, u1 - 0.14, u1, -1.6, 0, -0.3, h, wall, wall); lid(mb, u0, u1, -1.6, 0, h + 0.02, scale(GREYROOF, 0.9)); face(mb, P(u0, -1.6, h - 0.12), P(u1, -1.6, h - 0.12), P(u1, 0, h - 0.12), P(u0, 0, h - 0.12), on(K(0.72, 0.66, 0.52), 0), UP * -1.0, 2);
    plate(mb, u0 + 0.14, u1 - 0.14, -1.58, 0, h - 0.12, on(K(0.56, 0.42, 0.28), 0), 2);
    const int np = (int)((u1 - u0 - 0.6) / 0.62); static const Col TOY[6] = {rgb(0.86, 0.24, 0.20), rgb(0.94, 0.90, 0.80), rgb(0.95, 0.76, 0.22), rgb(0.30, 0.50, 0.80), rgb(0.40, 0.66, 0.36), rgb(0.86, 0.56, 0.68)};
    for (int r = 0; r < 3; r++) for (int k = 0; k < np; k++) { const double x = u0 + 0.45 + k * 0.62; plate(mb, x, x + 0.34, -1.52, 1.25 + r * 0.6, 1.62 + r * 0.6, on(TOY[(int)(hash2(k + r * 31, (int)(u0 * 7)) * 5.99)], 0), 2); }
    box(mb, u0 + 0.15, u1 - 0.15, -0.55, -0.1, -0.3, 0.98, on(b, GLOW_), K(0.55, 0.40, 0.26));
    // the awning in stripes, its edge, the sign board
    const int ns = (int)m_max(3.0, m_floor((u1 - u0) / 0.55 + 0.5)); for (int k = 0; k < ns; k++) { const double x0 = u0 + (u1 - u0) * k / ns, x1 = u0 + (u1 - u0) * (k + 1) / ns; const Col c = on(k % 2 ? a : WHITE, GLOW_);
        face(mb, P(x0, 0, h - 0.12), P(x1, 0, h - 0.12), P(x1, 1.5, h - 0.95), P(x0, 1.5, h - 0.95), c, UP + S * 0.5); face(mb, P(x0, 0, h - 0.16), P(x1, 0, h - 0.16), P(x1, 1.5, h - 0.99), P(x0, 1.5, h - 0.99), scale(c, 0.7), UP * -1.0 - S * 0.5); plate(mb, x0, x1, 1.5, h - 1.22, h - 0.95, c); }
    box(mb, u0, u1, -0.12, 0.05, h, h + 1.15, on(sign, GLOW_), WHITE); plate(mb, u0 + 0.1, u1 - 0.1, 0.07, h + 0.1, h + 1.05, on(sign, GLOW_), 2);
    if (name) { const double lh = fitted(name, u1 - u0 - 0.5, 0.52); word(mb, P((u0 + u1) / 2, 0.10, h + 0.58 - lh / 2), E, S, name, lh, lh * 0.17, on(WHITE, 0), 2); }
    lights(mb, P(u0 + 0.1, 0.1, h + 1.22), P(u1 - 0.1, 0.1, h + 1.22), 0.42, S); lights(mb, P(u0 + 0.2, -0.3, h - 0.25), P(u1 - 0.2, -0.3, h - 0.25), 0.8, UP * -1.0);
}
// an onion dome on a round base of radius r at y, h high, with its finial; ribs of bulbs in the finest form
void onion(MeshBuilder& mb, double u, double v, double r, double y, double h, Col c, int ribs = 0) {
    const double rr[8] = {r * 0.88, r * 1.10, r * 1.16, r * 1.02, r * 0.70, r * 0.34, r * 0.12, 0.0}, yy[8] = {y, y + h * 0.13, y + h * 0.28, y + h * 0.45, y + h * 0.62, y + h * 0.75, y + h * 0.88, y + h};
    if (FINE()) lathe(mb, u, v, rr, yy, 8, 14, c); else { const double r4[5] = {r * 0.88, r * 1.16, r * 0.76, r * 0.14, 0}, y4[5] = {y, y + h * 0.26, y + h * 0.60, y + h * 0.86, y + h}; lathe(mb, u, v, r4, y4, 5, 8, c); }
    if (FINE()) for (int k = 0; k < ribs; k++) { const double a = 2 * PI * k / ribs; for (int j = 0; j < 6; j++) { const double f = (j + 0.5) / 6 * 0.74; const int q = f < 0.13 ? 0 : f < 0.28 ? 1 : f < 0.45 ? 2 : f < 0.62 ? 3 : 4; const double g = (f * h + y - yy[q]) / (yy[q + 1] - yy[q]), R = rr[q] + (rr[q + 1] - rr[q]) * g + 0.05; bulb(mb, P(u + R * m_cos(a), v + R * m_sin(a), y + f * h), 0.07); } }
}
// a flag of the park's: a pennant, red over white
void pennant(MeshBuilder& mb, V3 foot, double h, double len, Col a = RED, Col b = WHITE) {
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
    const Col W = on(WHITE, GLOW_), R = on(K(0.80, 0.25, 0.13), GLOW_), B = on(K(0.24, 0.35, 0.68), GLOW_);
    auto skirt = [&](double u, double v, double y0, double r0, double y1, double r1, Col c) {      // a hipped skirt of tiles about a square block, its soffit
        for (int k = 0; k < 4; k++) { const V3 d[4] = {S, E, S * -1.0, E * -1.0}, t[4] = {E, S * -1.0, E * -1.0, S}; const V3 a = P(u, v, y0) + d[k] * r0, b = P(u, v, y1) + d[k] * r1; face(mb, a - t[k] * r0, a + t[k] * r0, b + t[k] * r1, b - t[k] * r1, scale(c, k % 2 ? 0.94 : 1.0), d[k] + UP); if (FINE()) lights(mb, a - t[k] * r0 + d[k] * 0.04, a + t[k] * r0 + d[k] * 0.04, 0.33, d[k], 0.05); else lights(mb, a - t[k] * r0, a + t[k] * r0, 1, d[k], 0.08); }
        face(mb, P(u - r0, v - r0, y0), P(u + r0, v - r0, y0), P(u + r0, v + r0, y0), P(u - r0, v + r0, y0), scale(W, 0.8), UP * -1.0, 2); };
    auto shaft = [&](double u, double v, double hw, double y1, int stripes) {      // white, red at its corners, blue stripes between
        for (int k = 0; k < 4; k++) { const V3 d[4] = {S, E, S * -1.0, E * -1.0}, t[4] = {E, S * -1.0, E * -1.0, S}; auto L = [&](double s, double y, double o) { return P(u, v, y) + d[k] * (hw + o) + t[k] * s; };
            face(mb, L(-hw, -0.3, 0), L(hw, -0.3, 0), L(hw, y1, 0), L(-hw, y1, 0), scale(W, k % 2 ? 0.95 : 1.0), d[k], 2);
            for (int e = -1; e <= 1; e += 2) face(mb, L(e * hw * 0.70, -0.3, 0.04), L(e * hw * 1.0, -0.3, 0.04), L(e * hw * 1.0, y1, 0.04), L(e * hw * 0.70, y1, 0.04), scale(R, k % 2 ? 0.92 : 1.0), d[k], 2);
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
        for (int q = 0; q < 2; q++) { const double c = a + (b - a) * (q + 0.5) / 2; for (int f = -1; f <= 1; f += 2) { const V3 d = S * (double)f; auto L = [&](double s, double y) { return P(c + s, f * 0.33, y); }; face(mb, L(-0.75, 0), L(0.75, 0), L(0.75, 2.5), L(-0.75, 2.5), on(K(0.14, 0.18, 0.42), GLOW_), d, 2); tri(mb, L(-0.75, 2.5), L(0.75, 2.5), L(0, 3.5), on(K(0.14, 0.18, 0.42), GLOW_), d, 2); } }
        for (int q = 0; q < 3; q++) for (int f = -1; f <= 1; f += 2) { const double c = a + 0.12 + (b - a - 0.24) * q / 2; face(mb, P(c - 0.14, f * 0.34, 0.2), P(c + 0.14, f * 0.34, 0.2), P(c + 0.14, f * 0.34, 4.4), P(c - 0.14, f * 0.34, 4.4), B, S * (double)f, 2); }
    }
    // the arch between the towers, its frieze and its roof with the little cupola
    const int n = 8; const double A = 4.85;
    for (int k = 0; k < n; k++) { const double a = -A + 2 * A * k / n, b = -A + 2 * A * (k + 1) / n; auto Y = [&](double s) { return 4.9 + 1.75 * (1 - (s / A) * (s / A)); };
        for (int f = -1; f <= 1; f += 2) face(mb, P(a, f * 1.0, Y(a)), P(b, f * 1.0, Y(b)), P(b, f * 1.0, 9.0), P(a, f * 1.0, 9.0), W, S * (double)f, 2); face(mb, P(a, -1.0, Y(a)), P(b, -1.0, Y(b)), P(b, 1.0, Y(b)), P(a, 1.0, Y(a)), scale(W, 0.75), UP * -1.0, 2); lights(mb, P(a, 1.05, Y(a) + 0.12), P(b, 1.05, Y(b) + 0.12), 0.33, S, 0.05); }
    for (int q = 0; q < 3; q++) for (int f = -1; f <= 1; f += 2) face(mb, P(-A, f * 1.03, 7.2 + q * 0.55), P(A, f * 1.03, 7.2 + q * 0.55), P(A, f * 1.03, 7.32 + q * 0.55), P(-A, f * 1.03, 7.32 + q * 0.55), scale(W, 0.80), S * (double)f, 2);
    for (int f = -1; f <= 1; f += 2) { face(mb, P(-4.6, f * 2.1, 8.95), P(4.6, f * 2.1, 8.95), P(4.6, 0, 10.2), P(-4.6, 0, 10.2), R, UP + S * (f * 0.6), 2); { face(mb, P(-4.6, f * 2.1, 8.95), P(4.6, f * 2.1, 8.95), P(4.6, f * 1.0, 8.9), P(-4.6, f * 1.0, 8.9), scale(W, 0.8), UP * -1.0, 2); lights(mb, P(-4.6, f * 2.12, 8.98), P(4.6, f * 2.12, 8.98), 0.33, S * (double)f, 0.05); } }
    box(mb, -0.95, 0.95, -0.95, 0.95, 9.6, 11.1, W, W); skirt(0, 0, 11.1, 1.65, 11.55, 0.8, R); onion(mb, 0, 0, 0.8, 11.5, 1.7, R, 6);
    // the walls along the street either side: red posts with globes, blue and white boards; on the south the bill board
    for (int e = -1; e <= 1; e += 2) { const double a = e * 14.8; const int nb = e > 0 ? 5 : 4; for (int k = 0; k <= nb; k++) { const double u = a + e * k * 3.4; box(mb, u - 0.28, u + 0.28, -0.28, 0.28, -0.3, 3.4, R, R); if (FINE()) { const double rr[4] = {0.05, 0.24, 0.24, 0.0}, yy[4] = {3.42, 3.55, 3.78, 3.92}; lathe(mb, u, 0, rr, yy, 4, 8, BULB); } else box(mb, u - 0.2, u + 0.2, -0.2, 0.2, 3.4, 3.85, BULB, BULB);
            if (k == nb) break; const double u1 = u + e * 3.4, s0 = m_min(u, u1) + 0.28, s1 = m_max(u, u1) - 0.28; box(mb, s0, s1, -0.08, 0.08, -0.3, 2.9, W, W); for (int q = 0; q < 3; q++) for (int f = -1; f <= 1; f += 2) { const double c = s0 + (s1 - s0) * (q + 0.5) / 3; face(mb, P(c - 0.24, f * 0.11, 0.1), P(c + 0.24, f * 0.11, 0.1), P(c + 0.24, f * 0.11, 2.85), P(c - 0.24, f * 0.11, 2.85), B, S * (double)f, 2); } } }
    box(mb, -27.6, -15.6, 0.42, 0.62, 1.6, 4.4, on(CREAM, GLOW_), RED, true); plate(mb, -27.3, -15.9, 0.65, 1.75, 4.25, on(K(0.86, 0.80, 0.62), GLOW_), 2); plate(mb, -26.6, -16.6, 0.68, 1.95, 3.15, on(K(0.76, 0.18, 0.12), GLOW_), 2);
    word(mb, P(-21.6, 0.71, 2.1), E, S, "RIVERVIEW", 0.92, 0.17, on(WHITE, 0), 2); word(mb, P(-21.6, 0.68, 3.5), E, S, "LAUGH YOUR TROUBLES AWAY", 0.48, 0.075, on(K(0.16, 0.24, 0.52), 0), 2);
    // inside, the long canopy of the ticket windows with its neon, RIVERVIEW PARK along its edge
    const double v0 = -10.2, v1 = -7.0; box(mb, -12.5, 12.5, v0, v1, 3.0, 3.5, on(K(0.24, 0.50, 0.34), GLOW_), GREYROOF, true); for (int f = 0; f < 2; f++) { const double v = f ? v1 + 0.04 : v0 - 0.04; const V3 d = S * (f ? 1.0 : -1.0); static const Col NE[3] = {rgb(0.92, 0.16, 0.10, 0), rgb(0.96, 0.82, 0.30, 0), rgb(0.55, 0.92, 0.80, 0)}; for (int q = 0; q < 3; q++) strip(mb, P(-12.5, v, 3.08 + q * 0.17), P(12.5, v, 3.08 + q * 0.17), 0.06, d, NE[q], 1); }
    box(mb, -7.4, 7.4, v0 + 0.1, v0 + 0.25, 3.55, 4.55, on(K(0.20, 0.20, 0.24), GLOW_), WHITE); word(mb, P(0, v0 + 0.07, 3.75), E * -1.0, S * -1.0, "RIVERVIEW PARK", 0.62, 0.11, BULB); word(mb, P(0, v0 + 0.28, 3.75), E, S, "RIVERVIEW PARK", 0.62, 0.11, NEON_R);
    for (int k = 0; k < 6; k++) { const double u = -11.0 + k * 4.4; box(mb, u - 0.75, u + 0.75, -9.4, -7.9, -0.3, 2.3, on(WHITE, GLOW_), WHITE); if (FINE()) { for (int f = 0; f < 2; f++) face(mb, P(u - 0.5, f ? -7.87 : -9.43, 1.1), P(u + 0.5, f ? -7.87 : -9.43, 1.1), P(u + 0.5, f ? -7.87 : -9.43, 2.1), P(u - 0.5, f ? -7.87 : -9.43, 2.1), on(K(0.20, 0.19, 0.16), 0), S * (f ? 1.0 : -1.0)); } stick(mb, P(u + 2.2, -7.3, -0.3), P(u + 2.2, -7.3, 3.0), 0.12, WHITE); stick(mb, P(u + 2.2, -9.9, -0.3), P(u + 2.2, -9.9, 3.0), 0.12, WHITE); }
}

// ============================================================================================================================
// Aladdin's Castle
// ============================================================================================================================
// A funhouse of 1932: towers of painted stone under red onion domes, battlements in red and white, and the genie's head and striped shoulders
// lying over the wall between them (a colour card, slides, and a view from above toward the city). u: westwards, as one stands before it; v: out, north. Its west end by the colour air view, clear of where the parachutes come down
const double CASTLE_X = -329, CASTLE_Z = 792;
void castle(MeshBuilder& mb) {
    frame(CASTLE_X, CASTLE_Z, 180); take(CASTLE_X - 36.5, CASTLE_X + 36.5, 782, 820);
    const Col ST = on(K(0.94, 0.78, 0.63), GLOW_), ST2 = on(K(0.94, 0.88, 0.76), GLOW_), BL = on(K(0.70, 0.80, 0.90), GLOW_), RD = on(K(0.82, 0.20, 0.14), GLOW_); const int seg = FINE() ? 14 : 8;
    auto merlons = [&](double u, double v, double r, double y, int n) { drum(mb, u, v, r - 0.02, r, y, y + 0.55, seg, RD); disc(mb, u, v, 0, r - 0.1, y + 0.3, seg, GREYROOF); if (FINE()) for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n; const V3 o = H(m_cos(a), m_sin(a)), t = cross(o, UP), p = P(u, v, y + 0.55) + o * (r - 0.12); face(mb, p - t * 0.28 + o * 0.12, p + t * 0.28 + o * 0.12, p + t * 0.28 + o * 0.12 + UP * 0.6, p - t * 0.28 + o * 0.12 + UP * 0.6, k % 2 ? WHITE : RD, o); face(mb, p - t * 0.28 - o * 0.12, p + t * 0.28 - o * 0.12, p + t * 0.28 - o * 0.12 + UP * 0.6, p - t * 0.28 - o * 0.12 + UP * 0.6, k % 2 ? WHITE : RD, o * -1.0); face(mb, p - t * 0.28 - o * 0.12 + UP * 0.6, p + t * 0.28 - o * 0.12 + UP * 0.6, p + t * 0.28 + o * 0.12 + UP * 0.6, p - t * 0.28 + o * 0.12 + UP * 0.6, WHITE, UP); } };
    auto tower = [&](double u, double v, double r0, double r1, double y0, double y1, Col c) { drum(mb, u, v, r0, r1, y0, y1, seg, c); if (FINE()) for (int j = 1; j < (int)((y1 - y0) / 1.3); j++) { const double y = y0 + j * 1.3, r = r0 + (r1 - r0) * (y - y0) / (y1 - y0) + 0.02; for (int k = 0; k < 5; k++) { const double a = 2 * PI * hash2(j * 7 + (int)(u * 3), k); const V3 o = H(m_cos(a), m_sin(a)), t = cross(o, UP), p = P(u, v, y) + o * (r * 0.99 + 0.03); face(mb, p - t * 0.45, p + t * 0.45, p + t * 0.45 + UP * 0.30, p - t * 0.45 + UP * 0.30, scale(c, 0.86), o); } } };
    auto arch = [&](double u, double v, V3 d, V3 t, double w, double y0, double y1, Col c, double nl) { const V3 o = P(u, v, 0) + d * 0.04; face(mb, o - t * w + UP * y0, o + t * w + UP * y0, o + t * w + UP * (y1 - w * 0.9), o - t * w + UP * (y1 - w * 0.9), c, d, nl); const V3 a = o - t * w + UP * (y1 - w * 0.9), b = o + t * w + UP * (y1 - w * 0.9), m1 = o - t * (w * 0.62) + UP * (y1 - w * 0.2), m2 = o + t * (w * 0.62) + UP * (y1 - w * 0.2), top = o + UP * y1; tri(mb, a, b, m1, c, d, nl); tri(mb, b, m2, m1, c, d, nl); tri(mb, m1, m2, top, c, d, nl); };
    // the house behind the front
    box(mb, -27, 31, -23, -1.5, -0.3, 6.0, K(0.89, 0.74, 0.60), GREYROOF);
    // the walls of the front with their battlements
    static const double WL[3][2] = {{-26, -16}, {-13, -4}, {6, 23}};
    for (int k = 0; k < 3; k++) { box(mb, WL[k][0], WL[k][1], -1.5, 0, -0.3, 6.6, ST, RD); if (FINE()) for (double u = WL[k][0] + 0.4; u < WL[k][1] - 0.4; u += 1.1) box(mb, u, u + 0.6, -0.5, 0, 6.6, 7.25, RD, WHITE); }
    for (int k = 0; k < 6; k++) arch(9.4 + k * 2.3, 0, S, E, 0.75, 0.8, 4.2, K(0.12, 0.11, 0.13), 1);
    // the round tower at the east end, two storeys, its dark doorway
    tower(-29, -1, 4.7, 4.5, -0.3, 9.0, ST2); merlons(-29, -1, 5.0, 9.0, 20); tower(-29, -1, 3.0, 2.9, 9.2, 13.4, ST); merlons(-29, -1, 3.2, 13.4, 14); tower(-29, -1, 1.7, 1.6, 13.6, 15.8, ST2); onion(mb, -29, -1, 1.7, 15.7, 2.9, RD);
    { arch(-29, 3.72, S, E, 2.1, 0, 5.4, on(K(0.24, 0.42, 0.26), GLOW_), 2); arch(-29, 3.78, S, E, 1.6, 0, 4.7, K(0.07, 0.06, 0.07), 1); }
    // the second, under the great dome with its crescent
    tower(-15, -2, 4.4, 4.2, -0.3, 9.4, on(WHITE, GLOW_)); merlons(-15, -2, 4.6, 9.4, 18); onion(mb, -15, -2, 3.7, 10.0, 5.6, RD); for (int k = 0; k < 5; k++) { const double a = PI / 2 + (k - 2) * 0.5; const V3 o = H(m_cos(a), m_sin(a)); arch(-15 + 4.42 * m_cos(a), -2 + 4.42 * m_sin(a), o, cross(UP, o), 0.42, 0.6, 3.1, K(0.13, 0.12, 0.14), 1); }
    if (FINE()) { const Col gold = K(0.80, 0.66, 0.28); stick(mb, P(-15, -2, 15.4), P(-15, -2, 16.05), 0.12, gold);
        for (int k = 0; k < 9; k++) { const double a = PI * 0.92 + PI * 1.16 * k / 9, b = PI * 0.92 + PI * 1.16 * (k + 1) / 9, w = 0.20 * m_sin(PI * (k + 0.5) / 9) + 0.05; strip(mb, P(-15 + 0.62 * m_cos(a), -2, 16.6 + 0.62 * m_sin(a)), P(-15 + 0.62 * m_cos(b), -2, 16.6 + 0.62 * m_sin(b)), w, S, gold); } }
    // a blue one behind the genie's shoulder
    tower(9.5, -3.5, 2.7, 2.6, -0.3, 9.2, BL); merlons(9.5, -3.5, 2.9, 9.2, 12); onion(mb, 9.5, -3.5, 2.5, 9.7, 3.6, RD);
    // the west block: a square house with an arcade, turrets at its corners, the tall tower on it
    box(mb, 22.5, 32.5, -10, 2.6, -0.3, 7.4, ST, GREYROOF); if (FINE()) for (int k = 0; k < 9; k++) { box(mb, 22.6 + k * 1.1, 23.2 + k * 1.1, 2.1, 2.6, 7.4, 8.1, RD, WHITE); box(mb, 22.5, 23.0, -9.8 + k * 1.3, -9.2 + k * 1.3, 7.4, 8.1, RD, WHITE); box(mb, 32.0, 32.5, -9.8 + k * 1.3, -9.2 + k * 1.3, 7.4, 8.1, RD, WHITE); } else box(mb, 22.4, 32.6, 2.0, 2.7, 7.4, 8.0, RD, WHITE);
    { for (int k = 0; k < 3; k++) { arch(25.2 + k * 2.4, 2.6, S, E, 0.95, 1.0, 4.4, on(WHITE, GLOW_), 2); arch(25.2 + k * 2.4, 2.63, S, E, 0.72, 1.0, 4.0, K(0.12, 0.11, 0.13), 1); } for (int k = 0; k < 4; k++) plate(mb, 25.0 + k * 1.25, 25.9 + k * 1.25, 2.64, 5.4, 6.5, on(K(0.14, 0.13, 0.13), 40));
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { const double cu = a ? 32.3 : 22.7, cv = b ? 2.4 : -9.8; drum(mb, cu, cv, 0.75, 0.75, 6.2, 8.6, 6, K(0.24, 0.30, 0.46)); drum(mb, cu, cv, 0.95, 0, 8.6, 11.0, 6, RD); } }
    tower(27.6, -3.6, 3.3, 3.1, 7.4, 13.2, ST); merlons(27.6, -3.6, 3.5, 13.2, 16); tower(27.6, -3.6, 1.95, 1.85, 13.4, 16.2, ST); onion(mb, 27.6, -3.6, 2.0, 16.1, 3.0, RD);
    // the ticket tower standing before the wall
    drum(mb, 8.5, 9, 2.5, 2.5, -0.3, 3.0, 8, ST2, PI / 8); drum(mb, 8.5, 9, 3.4, 2.5, 3.0, 3.7, 8, RD, PI / 8); drum(mb, 8.5, 9, 2.2, 2.1, 3.7, 6.7, 8, on(WHITE, GLOW_), PI / 8); drum(mb, 8.5, 9, 2.7, 2.2, 6.6, 7.1, 8, WHITE, PI / 8); onion(mb, 8.5, 9, 2.0, 7.0, 2.9, RD);
    for (int k = 0; k < 8; k++) { const double a = PI / 4 * k; const V3 o = H(m_cos(a), m_sin(a)), t = cross(UP, o), p = P(8.5, 9, 0) + o * 2.06; face(mb, p - t * 0.5 + UP * 4.3, p + t * 0.5 + UP * 4.3, p + t * 0.5 + UP * 6.1, p - t * 0.5 + UP * 6.1, on(K(0.16, 0.17, 0.19), 0), o); if (k % 2) face(mb, p - t * 0.6 + o * 0.36 + UP * 1.0, p + t * 0.6 + o * 0.36 + UP * 1.0, p + t * 0.6 + o * 0.36 + UP * 2.4, p - t * 0.6 + o * 0.36 + UP * 2.4, on(K(0.20, 0.18, 0.14), 0), o); }
    // the genie. His shoulders, striped, over the wall; his head: a flat painted face standing up before it, a turban with its plume, the beard
    const double cu = 0.6, vz = 1.2; const Col SK = on(K(0.96, 0.75, 0.60), GLOW_), TB = on(K(0.42, 0.55, 0.78), GLOW_), HAIR = on(K(0.16, 0.12, 0.11), GLOW_), RS = on(K(0.88, 0.22, 0.17), GLOW_), WS = on(WHITE, GLOW_);
    { const int n = 17; const double a0 = -11.6, a1 = 11.4;                       // (the shoulders' outline: rising from the hands to the neck)
      auto top = [&](double u) { const double f = m_clamp((u - (u < 0 ? a0 : a1)) / (u < 0 ? -a0 - 2.6 : 2.6 - a1), 0, 1); return 1.6 + 6.6 * m_sqrt(m_max(0.0, 1 - (1 - f) * (1 - f))); };
      for (int k = 0; k < n; k++) { const double u0 = a0 + (a1 - a0) * k / n, u1 = a0 + (a1 - a0) * (k + 1) / n; const Col c = k % 2 ? RS : WS; const double y0 = top(u0), y1 = top(u1);
          face(mb, P(cu + u0, vz, 0), P(cu + u1, vz, 0), P(cu + u1, vz, y1), P(cu + u0, vz, y0), c, S, 2); face(mb, P(cu + u0, vz, y0), P(cu + u1, vz, y1), P(cu + u1, vz - 3.4, y1 + 0.6), P(cu + u0, vz - 3.4, y0 + 0.6), scale(c, 0.95), UP + S * 0.3); face(mb, P(cu + u0, vz - 3.4, 0), P(cu + u1, vz - 3.4, 0), P(cu + u1, vz - 3.4, y1 + 0.6), P(cu + u0, vz - 3.4, y0 + 0.6), scale(c, 0.6), S * -1.0); }
      for (int e = 0; e < 2; e++) { const double u = e ? a1 : a0; face(mb, P(cu + u, vz, 0), P(cu + u, vz - 3.4, 0), P(cu + u, vz - 3.4, top(u) + 0.6), P(cu + u, vz, top(u)), e ? (n % 2 ? WS : RS) : WS, E * (e ? 1.0 : -1.0), 2); } }
    { // an ellipse in slices, for the parts of the head
      auto oval = [&](double u, double y, double a, double b, double v, Col c, int n, double nl) { for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n; tri(mb, P(u, v, y), P(u + a * m_cos(p), v, y + b * m_sin(p)), P(u + a * m_cos(q), v, y + b * m_sin(q)), c, S, nl); } };
      const double hv = vz + 0.9; const int N = FINE() ? 24 : 14;
      for (int k = 0; k < N; k++) { const double p = 2 * PI * k / N, q = 2 * PI * (k + 1) / N; auto R = [&](double a, double v) { return P(cu + 3.35 * m_cos(a), v, 10.2 + 4.2 * m_sin(a)); }; face(mb, R(p, hv), R(q, hv), R(q, hv - 1.5), R(p, hv - 1.5), m_sin((p + q) / 2) > 0.45 ? TB : m_sin((p + q) / 2) < -0.4 ? HAIR : SK, H(m_cos((p + q) / 2), 0) + UP * m_sin((p + q) / 2)); }      // the head's thickness
      oval(cu, 10.2, 3.35, 4.2, hv, SK, N, 2); oval(cu, 10.2, 3.35, 4.2, hv - 1.5, scale(SK, 0.5), N, 1);
      {
          auto P0 = [&](double u, double y) { return P(cu + u, hv + 0.05, y); };
          // the turban: bands over the brow; the jewel and the plume
          for (int k = 0; k < 10; k++) { const double a = PI * k / 10, b = PI * (k + 1) / 10; auto T = [&](double q, double r) { return P(cu + 3.55 * r * m_cos(q), hv + 0.06, 11.7 + 3.0 * r * m_sin(q)); }; face(mb, T(a, 1), T(b, 1), T(b, 0.52), T(a, 0.52), k % 2 ? TB : scale(TB, 0.82), S, 2); }
          face(mb, P0(-3.4, 11.7), P0(3.4, 11.7), P0(1.9, 13.2), P0(-1.9, 13.2), TB, S, 2); oval(cu, 13.0, 0.62, 0.62, hv + 0.10, on(K(0.86, 0.62, 0.24), GLOW_), 8, 2);
          for (int k = 0; k < 5; k++) { const double a = PI / 2 + (k - 2) * 0.24; const V3 o = P(cu, hv + 0.03 + 0.04 * k, 13.4), t = E * m_cos(a) + UP * m_sin(a), s = E * -m_sin(a) + UP * m_cos(a); const double L = 2.7 - 0.25 * m_abs(k - 2.0); for (int f = -1; f <= 1; f += 2) face(mb, o + S * (f * 0.02), o + t * (L * 0.72) + s * 0.36 + S * (f * 0.02), o + t * L + S * (f * 0.02), o + t * (L * 0.72) - s * 0.36 + S * (f * 0.02), k % 2 ? on(K(0.80, 0.24, 0.16), GLOW_) : on(K(0.88, 0.70, 0.30), GLOW_), S * (double)f, 2); }
          // brows, eyes, nose, moustache, mouth, ears, beard
          for (int e = -1; e <= 1; e += 2) {
              face(mb, P0(e * 0.5, 11.15), P0(e * 2.5, 11.35), P0(e * 2.2, 11.75), P0(e * 0.7, 11.5), HAIR, S, 2); oval(cu + e * 1.45, 10.45, 0.80, 0.42, hv + 0.07, WS, 10, 2); oval(cu + e * 1.40, 10.45, 0.34, 0.36, hv + 0.09, on(K(0.20, 0.30, 0.34), GLOW_), 8, 2); oval(cu + e * 1.40, 10.45, 0.16, 0.18, hv + 0.11, HAIR, 6, 2);
              face(mb, P0(e * 0.1, 7.95), P0(e * 1.7, 7.55), P0(e * 2.15, 6.9), P0(e * 1.0, 8.35), HAIR, S, 2); oval(cu + e * 3.45, 10.0, 0.42, 0.95, hv - 0.4, scale(SK, 0.92), 8, 2); }
          face(mb, P0(-0.32, 10.6), P0(0.32, 10.6), P0(0.62, 8.75), P0(-0.62, 8.75), scale(SK, 0.86), S, 2); face(mb, P0(-0.95, 7.45), P0(0.95, 7.45), P0(0.55, 7.05), P0(-0.55, 7.05), on(K(0.70, 0.22, 0.20), GLOW_), S, 2);
      }
      const double bv = hv + 0.03; for (int e = -1; e <= 1; e += 2) { face(mb, P(cu, bv, 6.6), P(cu + e * 2.0, bv, 6.6), P(cu + e * 1.4, bv, 3.2), P(cu, bv, 2.4), HAIR, S, 2); face(mb, P(cu + e * 2.0, bv, 6.6), P(cu + e * 3.2, bv, 9.3), P(cu + e * 2.7, bv, 8.0), P(cu + e * 1.5, bv, 6.2), HAIR, S, 2); }
      face(mb, P(cu - 2.0, bv - 1.2, 0), P(cu + 2.0, bv - 1.2, 0), P(cu + 2.0, bv - 1.2, 6.6), P(cu - 2.0, bv - 1.2, 6.6), scale(HAIR, 0.8), S * -1.0); face(mb, P(cu - 1.4, bv - 0.02, 0), P(cu + 1.4, bv - 0.02, 0), P(cu + 1.4, bv - 0.02, 3.4), P(cu - 1.4, bv - 0.02, 3.4), scale(HAIR, 0.8), S);
    }
    if (FINE()) {      // the stair to the way in under his beard, and the fence along the lawn
        for (int k = 0; k < 9; k++) box(mb, cu - 5.6 + k * 0.55, cu - 5.0 + k * 0.55, vz + 1.0, vz + 2.6, -0.2, 0.35 + k * 0.32, K(0.62, 0.20, 0.14), K(0.66, 0.60, 0.50)); box(mb, cu - 0.8, cu + 1.6, vz + 0.95, vz + 2.6, -0.2, 3.25, K(0.62, 0.20, 0.14), K(0.66, 0.60, 0.50));
        for (int k = 0; k < 28; k++) { const double u = -23.5 + k * 1.65; if (u > 5.0 && u < 12.0) continue; stick(mb, P(u, 12.4, 0), P(u, 12.4, 1.5), 0.06, IRON); if (u + 1.65 > 5.0 && u < 12.0) continue; strip(mb, P(u, 12.4, 1.4), P(u + 1.65, 12.4, 1.4), 0.05, S, IRON); strip(mb, P(u, 12.4, 0.25), P(u + 1.65, 12.4, 0.25), 0.05, S, IRON); for (int q = 1; q < 6; q++) strip(mb, P(u + q * 0.275, 12.4, 0.1), P(u + q * 0.275, 12.4, 1.45), 0.025, S, IRON); }
    }
}

// ============================================================================================================================
// Small things: lamps, fences, trees, tables, cars
// ============================================================================================================================
void globe(MeshBuilder& mb, V3 p, double r, Col c = BULB) {      // a lamp's globe
    const int n = FINE() ? 6 : 4;
    for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n, b = 2 * PI * (k + 1) / n; const V3 q0 = V3{r * m_cos(a), 0, r * m_sin(a)}, q1 = V3{r * m_cos(b), 0, r * m_sin(b)}; tri(mb, p + q0, p + q1, p + UP * r, c, q0 + q1 + UP * r, 1); tri(mb, p + q0, p + q1, p - UP * r, c, q0 + q1 - UP * r, 1); }
}
// the light a lamp throws on the ground about it after dark: a round of the ground's own colour that glows then (gfx.h, stained glass) and
// is hardly to be seen by day
void pool(MeshBuilder& mb, double x, double z, double r, double strength = 0.36, Col c = K(0.46, 0.42, 0.34)) {
    const int n = FINE() ? 10 : 6; const V3 up = UP * 3.0; const double y = FINE() ? 0.22 : 0.4;
    auto V = [&](double q, double a, double s) { Col k = c; k.a = (u8)(s * 255); return mb.vert(G(x + q * m_cos(a), z + q * m_sin(a), y), up, k); };
    const u32 m = V(0, 0, strength); u32 i0 = 0, o0 = 0; for (int k = 0; k <= n; k++) { const double a = 2 * PI * k / n; const u32 o = V(r, a, 0), i = FINE() ? V(r * 0.45, a, strength * 0.50) : o; if (k) { mb.tri(m, i, i0, true); if (FINE()) { mb.tri(i0, i, o, true); mb.tri(i0, o, o0, true); } } i0 = i; o0 = o; }
}
// a lamp of the walks: a white dish a couple of metres across, its face studded with bulbs, a loudspeaker's horn in the middle of it, upright on a red post (slides
// and a colour card of the 1950s). Its face looks along `deg` [their places ASSUMED: along the walks, where the photographs show some]
void dish(MeshBuilder& mb, double x, double z, double deg) {
    frame(x, z, deg); take(x - 0.4, x + 0.4, z - 0.4, z + 0.4); const double y = 5.2, R = 1.0; const int n = FINE() ? 12 : 6; const Col red = K(0.60, 0.13, 0.10), li = on(K(0.92, 0.93, 0.95), 0), li2 = on(K(0.72, 0.80, 0.92), 0), bk = K(0.62, 0.64, 0.68);
    if (FINE()) bar(mb, P(0, 0, -0.3), P(0, 0, y), 0.13, red); else stick(mb, P(0, 0, -0.3), P(0, 0, y), 0.18, red);
    auto Q = [&](double a, double r, double v) { return P(r * m_cos(a), v, y + r * m_sin(a)); };
    for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n, b = 2 * PI * (k + 1) / n;
        if (FINE()) { face(mb, Q(a, 0.24, 0.12), Q(b, 0.24, 0.12), Q(b, 0.62, 0.18), Q(a, 0.62, 0.18), k % 2 ? li : li2, S, 1); face(mb, Q(a, 0.62, 0.18), Q(b, 0.62, 0.18), Q(b, R, 0.28), Q(a, R, 0.28), k % 2 ? li2 : li, S, 1); tri(mb, P(0, 0.30, y), Q(a, 0.24, 0.12), Q(b, 0.24, 0.12), red, S + UP * 0.1); tri(mb, P(0, 0.05, y), Q(a, R, 0.25), Q(b, R, 0.25), bk, S * -1.0); }
        else { tri(mb, P(0, 0.12, y), Q(a, R, 0.26), Q(b, R, 0.26), li, S, 1); tri(mb, P(0, 0.05, y), Q(a, R, 0.22), Q(b, R, 0.22), bk, S * -1.0); } }
    const V3 f = P(0, 1.6, 0) - C0; pool(mb, f.x - 495, f.z + 650, 7.5);
}
// an iron fence from a to b: posts and two rails, its pickets a half-clear sheet
void fence(MeshBuilder& mb, V3 a, V3 b, double h, Col c, double clear = 0.30) {
    const V3 d = normalize(b - a), n = cross(d, UP);
    if (!FINE()) { veil(mb, a, b, b + UP * h, a + UP * h, c, clear + 0.12, n); return; }
    const int k = (int)m_max(1.0, m_floor(length(b - a) / 2.5 + 0.5));
    for (int i = 0; i <= k; i++) { const V3 p = mix(a, b, (double)i / k); stick(mb, p - UP * 0.2, p + UP * (h + 0.10), 0.07, c); }
    strip(mb, a + UP * (h - 0.08), b + UP * (h - 0.08), 0.06, n, c); strip(mb, a + UP * 0.16, b + UP * 0.16, 0.06, n, c); veil(mb, a + UP * 0.12, b + UP * 0.12, b + UP * h, a + UP * h, c, clear, n);
}
void round_fence(MeshBuilder& mb, double u, double v, double r, double h, int seg, Col c, int skip0 = -1, int skip1 = -1) { for (int k = 0; k < seg; k++) { if (k >= skip0 && k <= skip1) continue; const double a = 2 * PI * k / seg, b = 2 * PI * (k + 1) / seg; fence(mb, P(u + r * m_cos(a), v + r * m_sin(a), 0), P(u + r * m_cos(b), v + r * m_sin(b), 0), h, c); } }
// a fence of white boards: posts and two planks
void planks(MeshBuilder& mb, V3 a, V3 b, Col c = WHITE) {
    const V3 n = cross(normalize(b - a), UP); const int k = (int)m_max(1.0, m_floor(length(b - a) / 2.6 + 0.5));
    if (FINE()) for (int i = 0; i <= k; i++) { const V3 p = mix(a, b, (double)i / k); stick(mb, p - UP * 0.2, p + UP * 1.05, 0.14, c); }
    strip(mb, a + UP * 0.92, b + UP * 0.92, FINE() ? 0.18 : 0.35, n, c); strip(mb, a + UP * 0.50, b + UP * 0.50, FINE() ? 0.18 : 0.35, n, c);
}
// a tree, the scene's own kind (src/world.cpp): a trunk, a crown of faceted lumps; `inner`: one within a grove, of a single lump
struct Tr { float x, z; }; Vec<Tr> TREES;
double bank_at(double z) { for (int i = 0; i + 1 < NRIVER; i++) if (z < BANK_E[i + 1].z) return BANK_E[i].x + (BANK_E[i + 1].x - BANK_E[i].x) * m_clamp((z - BANK_E[i].z) / (BANK_E[i + 1].z - BANK_E[i].z), 0, 1); return BANK_E[NRIVER - 1].x; }
void tree(MeshBuilder& mb, double x, double z, double H_, int seed, bool inner) {
    const Col bark = K(0.27, 0.22, 0.17); const V3 base = G(x, z); const double tr = 0.16 + H_ * 0.012, th = H_ * 0.58; const int ns = FINE() ? inner ? 3 : 4 : 0;
    for (int k = 0; k < ns; k++) { const double a = 2 * PI * k / ns, b = 2 * PI * (k + 1) / ns; const V3 p = V3{m_cos(a), 0, m_sin(a)} * tr, q = V3{m_cos(b), 0, m_sin(b)} * tr; face(mb, base + p - UP * 0.3, base + q - UP * 0.3, base + q * 0.6 + UP * th, base + p * 0.6 + UP * th, scale(bark, 0.85 + 0.3 * hash2(seed, k)), p + q); }
    if (!ns) strip(mb, base - UP * 0.3, base + UP * th, tr * 1.7, V3{0.6, 0, 0.8}, bark);
    static const double iv[12][3] = {{-1, 1.618, 0}, {1, 1.618, 0}, {-1, -1.618, 0}, {1, -1.618, 0}, {0, -1, 1.618}, {0, 1, 1.618}, {0, -1, -1.618}, {0, 1, -1.618}, {1.618, 0, -1}, {1.618, 0, 1}, {-1.618, 0, -1}, {-1.618, 0, 1}};
    static const int it[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    const double tone = 0.82 + 0.3 * hash2(seed, 77); auto leaf = [&](V3 A, V3 B, V3 Cc, double k) { V3 n = normalize(cross(B - A, Cc - A)); if (dot(n, (A + B + Cc) * (1 / 3.0) - base - UP * (H_ * 0.62)) < 0) { const V3 q = B; B = Cc; Cc = q; n = n * -1.0; } const double sh = tone * (0.80 + 0.35 * k) * (0.85 + 0.25 * n.y); const Col col = rgb(0.20 * sh, 0.38 * sh, 0.15 * sh); mb.tri(mb.vert(A, n, col), mb.vert(B, n, col), mb.vert(Cc, n, col)); };
    if (!FINE()) {      // (from farther off: a crown of ten faces)
        V3 q[5]; for (int k = 0; k < 5; k++) { const double a = 2 * PI * (k + 0.5 * hash2(seed, k)) / 5, r = H_ * (0.32 + 0.09 * hash2(seed, k + 9)); q[k] = base + V3{r * m_cos(a), H_ * (0.60 + 0.12 * hash2(seed, k + 19)), r * m_sin(a)}; } const V3 top = base + UP * H_, bot = base + UP * (H_ * 0.36);
        for (int k = 0; k < 5; k++) { leaf(q[k], q[(k + 1) % 5], top, hash2(seed, k + 40)); leaf(q[k], q[(k + 1) % 5], bot, hash2(seed, k + 50) * 0.5); } return;
    }
    const int lumps = inner ? 1 : 2;
    for (int l = 0; l < lumps; l++) {
        const double r = H_ * (lumps == 1 ? 0.37 : 0.32 - 0.05 * l), a = 2 * PI * hash2(seed, 20 + l); const V3 c = base + V3{m_cos(a) * H_ * 0.17 * l, H_ * (lumps == 1 ? 0.66 : 0.61 + 0.10 * l), m_sin(a) * H_ * 0.17 * l}; V3 p[12];
        for (int k = 0; k < 12; k++) p[k] = c + V3{iv[k][0] * 0.88, iv[k][1] * (lumps == 1 ? 0.60 : 0.54), iv[k][2] * 0.88} * (r * (0.75 + 0.5 * hash2(seed + l * 13, k)) * 0.78);
        for (int k = 0; k < 20; k++) { const V3 A = p[it[k][0]], B = p[it[k][1]], Cc = p[it[k][2]], n = normalize(cross(B - A, Cc - A)); const double sh = tone * (0.80 + 0.35 * hash2(seed + l, k + 40)) * (0.85 + 0.25 * n.y); const Col col = rgb(0.20 * sh, 0.38 * sh, 0.15 * sh); mb.tri(mb.vert(A, n, col), mb.vert(B, n, col), mb.vert(Cc, n, col)); }
    }
}
// trees over a piece of the plan, as many as `n` where there is room between what stands there, no two nearer than `gap`.
void grove(MeshBuilder& mb, double x0, double x1, double z0, double z1, int n, int seed, double h0, double h1, double gap, double inner = 0.5) {
    int made = 0;
    for (int k = 0; k < n * 5 && made < n; k++) {
        const double x = x0 + (x1 - x0) * hash2(seed, k * 3), z = z0 + (z1 - z0) * hash2(seed, k * 3 + 1), h = h0 + (h1 - h0) * hash2(seed, k * 3 + 2); if (taken(x, z, 1.7) || x < bank_at(z) + 3.0) continue;
        bool ok = true; for (int i = 0; i < TREES.n && ok; i++) { const double dx = TREES[i].x - x, dz = TREES[i].z - z; if (dx * dx + dz * dz < gap * gap) ok = false; } if (!ok) continue;
        TREES.push(Tr{(float)x, (float)z}); tree(mb, x, z, h, seed * 97 + k, hash2(seed, k + 5000) < inner); made++;
    }
}
void table(MeshBuilder& mb, double x, double z, double deg) {      // a picnic table and its two benches
    if (!FINE() || taken(x, z, 1.4)) return; for (int i = 0; i < TREES.n; i++) { const double dx = TREES[i].x - x, dz = TREES[i].z - z; if (dx * dx + dz * dz < 2.7 * 2.7) return; }      // (none in another, none about a trunk)
    TREES.push(Tr{(float)x, (float)z}); frame(x, z, deg); const Col w = K(0.52, 0.46, 0.35), d = scale(w, 0.8);
    lid(mb, -0.95, 0.95, -0.38, 0.38, 0.76, w); for (int e = -1; e <= 1; e += 2) { strip(mb, P(-0.95, e * 0.38, 0.71), P(0.95, e * 0.38, 0.71), 0.10, S, d); lid(mb, -0.95, 0.95, e * 0.72 - 0.14, e * 0.72 + 0.14, 0.44, w); strip(mb, P(-0.95, e * 0.86, 0.40), P(0.95, e * 0.86, 0.40), 0.08, S, d); strip(mb, P(e * 0.7, -0.78, 0), P(e * 0.7, 0.3, 0.74), 0.10, E, d); strip(mb, P(e * 0.7, 0.78, 0), P(e * 0.7, -0.3, 0.74), 0.10, E, d); }
}
void bench(MeshBuilder& mb, double x, double z, double deg) {      // a white bench of planks, its back to -v
    if (!FINE()) return; frame(x, z, deg); const Col w = on(WHITE, GLOW_); face(mb, P(-1.1, -0.2, 0.44), P(1.1, -0.2, 0.44), P(1.1, 0.24, 0.46), P(-1.1, 0.24, 0.46), w, UP, 2); strip(mb, P(-1.1, 0.25, 0.41), P(1.1, 0.25, 0.41), 0.09, S, w, 2); for (int q = 0; q < 2; q++) strip(mb, P(-1.1, -0.26 - q * 0.05, 0.64 + q * 0.2), P(1.1, -0.26 - q * 0.05, 0.64 + q * 0.2), 0.13, S, w, 2); for (int e = -1; e <= 1; e += 2) { strip(mb, P(e * 0.9, -0.32, 0), P(e * 0.9, -0.32, 0.92), 0.09, S, w, 2); strip(mb, P(e * 0.9, 0.2, 0), P(e * 0.9, 0.2, 0.44), 0.09, S, w, 2); }
}
// a ticket booth: a panelled box, a window on its front, a flat roof standing out over it, a word along the roof's edge
void ticket(MeshBuilder& mb, double u, double v, Col body, Col roof) {
    box(mb, u - 0.75, u + 0.75, v - 0.75, v + 0.75, -0.2, 2.25, on(WHITE, GLOW_), roof); if (FINE()) { box(mb, u - 0.80, u + 0.80, v - 0.80, v + 0.80, -0.2, 0.95, on(body, GLOW_), body); plate(mb, u - 0.5, u + 0.5, v + 0.78, 1.1, 1.95, on(K(0.20, 0.19, 0.16), 0)); for (int e = -1; e <= 1; e += 2) face(mb, P(u + e * 0.78, v - 0.45, 1.1), P(u + e * 0.78, v + 0.45, 1.1), P(u + e * 0.78, v + 0.45, 1.95), P(u + e * 0.78, v - 0.45, 1.95), on(K(0.20, 0.19, 0.16), 0), E * (double)e, 1); }
    box(mb, u - 1.15, u + 1.15, v - 1.1, v + 1.2, 2.25, 2.6, on(roof, GLOW_), roof, true); lights(mb, P(u - 1.15, v + 1.22, 2.24), P(u + 1.15, v + 1.22, 2.24), 0.4, S); if (FINE()) word(mb, P(u, v + 1.23, 2.31), E, S, "TICKETS", 0.23, 0.045, on(WHITE, 0), 2);
}
// a stand by itself in the walk: a counter all round under a striped roof like a tent, a board over it (a photograph from the ride over the park)
void kiosk(MeshBuilder& mb, double x, double z, double deg, const char* name, Col a, Col b) {
    frame(x, z, deg); take(x - 3, x + 3, z - 3, z + 3); const double A = 2.0, B = 2.7; box(mb, -A, A, -A, A, -0.2, 1.0, on(b, GLOW_), K(0.56, 0.42, 0.28)); for (int k = 0; k < 4; k++) stick(mb, P(k & 1 ? A - 0.1 : -A + 0.1, k & 2 ? A - 0.1 : -A + 0.1, 1.0), P(k & 1 ? A - 0.1 : -A + 0.1, k & 2 ? A - 0.1 : -A + 0.1, 2.5), 0.12, on(WHITE, GLOW_), 2);
    const V3 D[4] = {S, E, S * -1.0, E * -1.0}, T[4] = {E, S * -1.0, E * -1.0, S}, o = P(0, 0, 0); const int n = FINE() ? 5 : 1; box(mb, -0.9, 0.9, -0.9, 0.9, 1.0, 2.3, on(K(0.72, 0.62, 0.44), GLOW_), WHITE);
    for (int k = 0; k < 4; k++) { for (int q = 0; q < n; q++) { const double f0 = -1 + 2.0 * q / n, f1 = -1 + 2.0 * (q + 1) / n; face(mb, o + D[k] * B + T[k] * (B * f0) + UP * 2.5, o + D[k] * B + T[k] * (B * f1) + UP * 2.5, o + D[k] * 0.35 + T[k] * (0.35 * f1) + UP * 4.0, o + D[k] * 0.35 + T[k] * (0.35 * f0) + UP * 4.0, on(q % 2 ? a : WHITE, GLOW_), D[k] + UP, 2); } if (FINE()) face(mb, o + D[k] * B - T[k] * B + UP * 2.2, o + D[k] * B + T[k] * B + UP * 2.2, o + D[k] * B + T[k] * B + UP * 2.5, o + D[k] * B - T[k] * B + UP * 2.5, on(a, GLOW_), D[k], 2); lights(mb, o + D[k] * B - T[k] * B + UP * 2.54, o + D[k] * B + T[k] * B + UP * 2.54, 0.6, D[k]); }
    if (FINE()) face(mb, P(-B, -B, 2.48), P(B, -B, 2.48), P(B, B, 2.48), P(-B, B, 2.48), on(K(0.70, 0.62, 0.48), GLOW_), UP * -1.0, 2);
    box(mb, -2.1, 2.1, -0.08, 0.08, 4.15, 5.1, on(b, GLOW_), WHITE, true); for (int e = -1; e <= 1; e += 2) stick(mb, P(e * 1.5, 0, 3.0), P(e * 1.5, 0, 4.2), 0.10, on(WHITE, GLOW_), 2); if (FINE()) { const double lh = fitted(name, 3.8, 0.5); for (int e = 0; e < 2; e++) word(mb, P(0, e ? -0.11 : 0.11, 4.625 - lh / 2), E * (e ? -1.0 : 1.0), S * (e ? -1.0 : 1.0), name, lh, lh * 0.18, on(WHITE, 0), 2); } pool(mb, x, z, 6.5);
}
// a row of cars standing side by side from (x, z) on, each (dx, dz) from the last, facing (fx, fz); `share` of the places taken
void cars(MeshBuilder& mb, double x, double z, double dx, double dz, int n, double fx, double fz, double share, int seed) {
    for (int k = 0; k < n; k++) { if (hash2(seed, k) > share || (!FINE() && (k + seed) % 3)) continue; car_emit(mb, G(x + dx * k + 0.3 * (hash2(seed, k + 60) - 0.5), z + dz * k + 0.5 * (hash2(seed, k + 90) - 0.5), 0.12), V3{fx, 0, fz} * (hash2(seed, k + 30) < 0.8 ? 1.0 : -1.0), (int)(hash2(seed, k + 200) * 5.99), 2); }
}

// ============================================================================================================================
// The carousel in its house
// ============================================================================================================================
// The house: an arcade of scalloped yellow arches on each side under a wide roof of red tiles, a many-sided drum on it under a roof of its own, a yellow cupola with
// a red onion over all (a colour slide and card, the air view in colour, a view down from the Chutes). 33 m square; its eaves 5.6 m [the people in the slide].
void horse(MeshBuilder& mb, V3 o, V3 f, double y, int k, bool full, double sz, double foot) {      // a horse of the carousel's, `sz` of the full size, facing f, its hoofs' level y over the deck's place o; its pole from `foot` up to the sweeps; `full`: one of the outer rows, which are looked at
    static const Col HC[7] = {rgb(0.90, 0.88, 0.82), rgb(0.14, 0.13, 0.13), rgb(0.44, 0.25, 0.14), rgb(0.62, 0.61, 0.58), rgb(0.80, 0.62, 0.34), rgb(0.88, 0.85, 0.78), rgb(0.52, 0.31, 0.18)};
    static const Col SC[5] = {rgb(0.76, 0.16, 0.14), rgb(0.16, 0.28, 0.62), rgb(0.88, 0.68, 0.20), rgb(0.16, 0.46, 0.30), rgb(0.62, 0.24, 0.42)};
    const Col c = on(HC[(int)(hash2(k, 3) * 6.99)], 0), m = on(hash2(k, 3) < 0.3 ? K(0.80, 0.72, 0.55) : K(0.20, 0.15, 0.12), 0), sd = on(SC[(int)(hash2(k, 7) * 4.99)], 0), tr = on(SC[(int)(hash2(k, 8) * 4.99)], 0), hoof = on(K(0.24, 0.20, 0.17), 0);
    const V3 s = cross(f, UP); auto Q = [&](double a, double b, double h) { return o + f * (a * sz) + s * (b * sz) + UP * (y + h * sz); };
    // a piece between two ends, each a rectangle upright in the horse's own plane: a, h its middle, w and t its half breadth and half depth, (n, g) the way its depth lies
    auto part = [&](double a0, double h0, double w0, double t0, double n0, double g0, double a1, double h1, double w1, double t1, double n1, double g1, Col q, bool end) {
        V3 p[2][4]; for (int e = 0; e < 4; e++) { const double u = e == 0 || e == 3 ? -1 : 1, v = e < 2 ? -1 : 1; p[0][e] = Q(a0 + n0 * t0 * v, u * w0, h0 + g0 * t0 * v); p[1][e] = Q(a1 + n1 * t1 * v, u * w1, h1 + g1 * t1 * v); }
        const V3 mid = (p[0][0] + p[0][2] + p[1][0] + p[1][2]) * 0.25; for (int e = 0; e < 4; e++) { const int g = (e + 1) % 4; face(mb, p[0][e], p[0][g], p[1][g], p[1][e], e == 2 ? scale(q, 0.96) : q, (p[0][e] + p[1][g]) * 0.5 - mid, 2); } if (end) face(mb, p[1][0], p[1][1], p[1][2], p[1][3], scale(q, 0.9), Q(a1, 0, h1) - Q(a0, 0, h0), 2); };
    if (full) {
        part(-0.02, 0.93, 0.20, 0.24, 0, 1, -0.60, 0.98, 0.13, 0.18, 0, 1, c, true); part(-0.02, 0.93, 0.20, 0.24, 0, 1, 0.50, 0.95, 0.14, 0.20, 0, 1, c, true);                          // quarters and chest
        part(0.40, 1.02, 0.11, 0.20, 0.55, -0.83, 0.76, 1.56, 0.065, 0.12, 0.60, -0.80, c, false); part(0.72, 1.62, 0.092, 0.11, 0.62, 0.78, 1.10, 1.32, 0.052, 0.065, 0.62, 0.78, c, true);      // neck, head
        for (int e = -1; e <= 1; e += 2) tri(mb, Q(0.70, e * 0.02, 1.68), Q(0.76, e * 0.09, 1.66), Q(0.70, e * 0.07, 1.84), c, s * (double)e + UP, 2);
        for (int e = -1; e <= 1; e += 2) { const bool up = (k + (e > 0)) % 2;
            auto limb = [&](double a, double h, double b, double g, double wd, Col q) { strip(mb, Q(a, e * 0.10, h), Q(b, e * 0.10, g), wd, s, q, 2); strip(mb, Q(a, e * 0.10, h), Q(b, e * 0.10, g), wd * 0.8, f, scale(q, 0.92), 2); };
            limb(0.40, 0.84, up ? 0.74 : 0.62, up ? 0.66 : 0.50, 0.12, c); limb(up ? 0.74 : 0.62, up ? 0.66 : 0.50, up ? 0.66 : 0.46, up ? 0.30 : 0.16, 0.08, c); limb(-0.46, 0.88, up ? -0.62 : -0.48, 0.46, 0.14, c); limb(up ? -0.62 : -0.48, 0.46, up ? -0.80 : -0.60, 0.12, 0.08, c); limb(up ? 0.66 : 0.46, up ? 0.30 : 0.16, up ? 0.63 : 0.42, up ? 0.22 : 0.08, 0.10, hoof); limb(up ? -0.80 : -0.60, 0.12, up ? -0.84 : -0.62, 0.05, 0.10, hoof);
            face(mb, Q(-0.24, e * 0.212, 0.78), Q(0.16, e * 0.212, 0.78), Q(0.13, e * 0.205, 1.18), Q(-0.27, e * 0.205, 1.19), sd, s * (double)e, 2); face(mb, Q(-0.27, e * 0.216, 0.74), Q(0.19, e * 0.216, 0.74), Q(0.19, e * 0.214, 0.80), Q(-0.27, e * 0.214, 0.80), tr, s * (double)e, 2); face(mb, Q(0.38, e * 0.170, 0.80), Q(0.46, e * 0.165, 0.80), Q(0.44, e * 0.155, 1.16), Q(0.36, e * 0.165, 1.16), tr, s * (double)e, 2); }
        face(mb, Q(-0.28, -0.20, 1.195), Q(0.14, -0.20, 1.185), Q(0.14, 0.20, 1.185), Q(-0.28, 0.20, 1.195), sd, UP, 2); face(mb, Q(-0.30, -0.15, 1.20), Q(-0.30, 0.15, 1.20), Q(-0.36, 0.13, 1.34), Q(-0.36, -0.13, 1.34), tr, f, 2);
        strip(mb, Q(0.24, 0, 1.24), Q(0.62, 0, 1.70), 0.13, s, m, 2); strip(mb, Q(-0.60, 0, 1.12), Q(-0.82, 0, 0.86), 0.12, s, m, 2); strip(mb, Q(-0.82, 0, 0.86), Q(-0.86, 0, 0.42), 0.15, s, m, 2); strip(mb, Q(0.80, 0.098, 1.52), Q(0.98, 0.080, 1.36), 0.05, s, tr, 2);
    } else {
        for (int e = -1; e <= 1; e += 2) { const V3 d = s * (double)e;
            face(mb, Q(-0.56, e * 0.15, 0.74), Q(0.48, e * 0.16, 0.70), Q(0.50, e * 0.15, 1.14), Q(-0.56, e * 0.13, 1.16), c, d, 2); face(mb, Q(-0.22, e * 0.17, 0.74), Q(0.16, e * 0.17, 0.74), Q(0.18, e * 0.16, 1.17), Q(-0.24, e * 0.16, 1.18), sd, d, 2);
            face(mb, Q(0.24, e * 0.11, 1.12), Q(0.50, e * 0.13, 0.88), Q(0.86, e * 0.06, 1.46), Q(0.62, e * 0.06, 1.64), c, d, 2); face(mb, Q(0.62, e * 0.07, 1.64), Q(0.80, e * 0.07, 1.40), Q(1.06, e * 0.05, 1.12), Q(1.14, e * 0.05, 1.24), c, d, 2);
            strip(mb, Q(0.42, e * 0.11, 0.76), Q(e > 0 ? 0.74 : 0.62, e * 0.11, e > 0 ? 0.44 : 0.30), 0.11, s, c, 2); strip(mb, Q(-0.46, e * 0.11, 0.78), Q(e > 0 ? -0.72 : -0.58, e * 0.11, 0.12), 0.11, s, c, 2); }
        face(mb, Q(-0.56, -0.13, 1.16), Q(0.40, -0.15, 1.14), Q(0.40, 0.15, 1.14), Q(-0.56, 0.13, 1.16), sd, UP, 2); strip(mb, Q(0.24, 0, 1.18), Q(0.62, 0, 1.68), 0.12, s, m, 2); strip(mb, Q(-0.55, 0, 1.12), Q(-0.86, 0, 0.60), 0.13, s, m, 2);
    }
    strip(mb, o + UP * foot, o + UP * 4.2, 0.05, s, on(K(0.80, 0.66, 0.30), 0), 2); strip(mb, o + UP * foot, o + UP * 4.2, 0.05, f, on(K(0.80, 0.66, 0.30), 0), 2);
}
// The machine that turns in it: Philadelphia Toboggan Company no. 17 of 1908; it runs today in a park in Georgia. Its plan is the drawing that goes with its papers for the National Register of Historic Places: a deck 16 m across
// about a round middle room; sixteen ranks of horses in four rows, 56 that go up and down; fourteen more that stand along the rim; four chariots, two large, two small. It turns counter-clockwise, as such machines do in America, and its
// horses face so. The colours ASSUMED.
const double ROOM_R = 4.15, DECK_R = 8.0, DECK_Y = 0.42;
struct Mount { double r, a, size; int row; };      // a horse's place: how far out, how far round (degrees counter-clockwise from the machine's own east), how large it is; its row, 0 the innermost, 4 the standing ones
int mounts(Mount* o) {
    static const double R[4] = {4.45, 5.18, 5.92, 6.60}, Z[4] = {0.80, 0.86, 0.93, 1.0}; int n = 0;
    for (int k = 1; k <= 16; k++) for (int r = 0; r < 4; r++) { if ((k == 3 || k == 4 || k == 11 || k == 12) && r == 3) continue; if (k % 8 == 0 && r < 2) continue; o[n++] = {R[r], 168.75 + 22.5 * (k - 1), Z[r], r}; }
    for (int j = 0; j < 16; j++) if (j != 2 && j != 10) o[n++] = {7.37, 180 + 22.5 * j, 1.06, 4};      // (two gaps, where the large chariots stand)
    return n;
}
V3 round_to(double r, double deg, double y) { const double a = deg * PI / 180; return P(r * m_cos(a), -r * m_sin(a), y); }
void chariot(MeshBuilder& mb, double r, double deg, double L, double W, Col c) {      // a bench for four between two carved sides, facing as the horses do
    const V3 o = round_to(r, deg, DECK_Y), d = normalize(o - P(0, 0, DECK_Y)), f = cross(UP, d); const Col g = on(K(0.86, 0.70, 0.28), 0), c1 = on(c, 0), c2 = scale(c1, 0.7);
    static const double Q[8][2] = {{-0.5, 0.08}, {0.42, 0.08}, {0.5, 0.42}, {0.38, 0.86}, {0.10, 0.70}, {-0.12, 0.84}, {-0.34, 1.26}, {-0.5, 1.10}}; auto V = [&](int k, double s) { return o + f * (Q[k % 8][0] * L) + d * s + UP * Q[k % 8][1]; };
    for (int e = -1; e <= 1; e += 2) { const double s = e * W / 2; for (int k = 0; k < 8; k++) { tri(mb, o + d * s + UP * 0.5, V(k, s), V(k + 1, s), c1, d * (double)e, 2); tri(mb, o + d * (s - e * 0.06) + UP * 0.5, V(k, s - e * 0.06), V(k + 1, s - e * 0.06), c2, d * (double)-e, 2); face(mb, V(k, s), V(k + 1, s), V(k + 1, s - e * 0.06), V(k, s - e * 0.06), g, (V(k, 0) + V(k + 1, 0)) * 0.5 - o - UP * 0.5, 2); if (k > 0) strip(mb, V(k, s + e * 0.01), V(k + 1, s + e * 0.01), 0.07, d * (double)e, g, 2); } }
    auto B = [&](double a0, double h0, double a1, double h1, Col q, V3 n) { const V3 w = d * (W / 2 - 0.05); face(mb, o + f * (a0 * L) - w + UP * h0, o + f * (a0 * L) + w + UP * h0, o + f * (a1 * L) + w + UP * h1, o + f * (a1 * L) - w + UP * h1, q, n, 2); };
    B(-0.45, 0.13, 0.45, 0.13, c2, UP); B(-0.36, 0.46, -0.10, 0.46, g, UP); B(-0.10, 0.13, -0.10, 0.46, c1, f); B(-0.36, 0.46, -0.42, 1.0, scale(g, 0.9), f); B(-0.38, 0.13, -0.44, 1.0, c2, f * -1.0); B(0.45, 0.13, 0.48, 0.50, c1, f);
}
// what of it turns and does no more: the deck, the sweeps over it, the rounding boards and their lamps, the standing horses, the chariots. From farther off (not FINE) the boards and the deck, the horses as patches of colour on it
void machine_deck(MeshBuilder& mb) {
    const int n = FINE() ? 32 : 16; const Col floor_ = on(K(0.56, 0.44, 0.30), 0), edge = on(K(0.55, 0.18, 0.14), 0), cr = on(K(0.76, 0.69, 0.52), 0), cr2 = on(K(0.58, 0.51, 0.37), 0), RD = on(K(0.76, 0.18, 0.14), 0), BL = on(K(0.20, 0.34, 0.62), 0);
    disc(mb, 0, 0, ROOM_R + 0.08, DECK_R, DECK_Y, n, floor_, 0, false, 2); drum(mb, 0, 0, DECK_R, DECK_R, 0.20, DECK_Y, n, edge, 0, 2);
    for (int k = 0; k < 16; k++) { const double a = 22.5 * k, b = a + 22.5, m = a + 11.25; const V3 d = normalize(round_to(1, m, 0) - P(0, 0, 0)), t = cross(UP, d);
        if (!FINE()) { face(mb, round_to(8.45, a, 4.05), round_to(8.45, b, 4.05), round_to(8.55, b, 4.95), round_to(8.55, a, 4.95), k % 2 ? cr : k % 4 ? RD : BL, d, 2); const V3 c = round_to(7.2, m, DECK_Y); face(mb, c - t * 0.8 + UP * 0.5, c + t * 0.8 + UP * 0.5, c + t * 0.8 + UP * 1.4, c - t * 0.8 + UP * 1.4, on(k % 3 == 0 ? K(0.86, 0.83, 0.76) : k % 3 == 1 ? K(0.36, 0.22, 0.14) : K(0.62, 0.58, 0.52), 0), d, 2); continue; }
        for (int e = 0; e < 2; e++) { const double q0 = e ? m : a, q1 = e ? b : m, qm = (q0 + q1) / 2; const V3 dd = normalize(round_to(1, qm, 0) - P(0, 0, 0)), tt = cross(UP, dd); face(mb, round_to(8.35, q0, 4.05), round_to(8.35, q1, 4.05), round_to(8.55, q1, 4.95), round_to(8.55, q0, 4.95), cr, dd, 2); face(mb, round_to(8.30, q0, 4.05), round_to(8.30, q1, 4.05), round_to(8.50, q1, 4.95), round_to(8.50, q0, 4.95), cr2, dd * -1.0, 2);
            const V3 c = P(0, 0, 4.5) + dd * 8.47; face(mb, c - tt * 0.5, c - UP * 0.3 - dd * 0.05, c + tt * 0.5, c + UP * 0.3 + dd * 0.08, e ? RD : BL, dd, 2); lights(mb, round_to(8.57, q0, 5.02), round_to(8.57, q1, 5.02), 0.55, dd, 0.06); lights(mb, round_to(8.37, q0, 3.98), round_to(8.37, q1, 3.98), 0.55, dd, 0.06); }
        strip(mb, round_to(ROOM_R - 0.3, a, 5.14), round_to(8.5, a, 4.97), 0.14, UP, on(K(0.88, 0.80, 0.60), 0), 2); strip(mb, round_to(ROOM_R, a, 4.66), round_to(8.3, a, 4.66), 0.09, UP, on(K(0.42, 0.40, 0.37), 0), 2); strip(mb, round_to(8.3, a, 4.66), round_to(8.3, a, 4.98), 0.09, d, on(K(0.42, 0.40, 0.37), 0), 2); }
    if (!FINE()) return;
    Mount o[72]; const int nm = mounts(o); for (int k = 0; k < nm; k++) if (o[k].row == 4) { const V3 q = round_to(o[k].r, o[k].a, DECK_Y); horse(mb, q, cross(UP, normalize(q - P(0, 0, DECK_Y))), 0.02, 200 + k, true, o[k].size, 0); }
    for (int e = 0; e < 2; e++) { chariot(mb, 6.9, 225 - 180 * e, 2.3, 1.5, e ? K(0.18, 0.32, 0.60) : K(0.70, 0.16, 0.13)); chariot(mb, 4.82, 326.25 - 180 * e, 1.5, 0.95, e ? K(0.20, 0.44, 0.30) : K(0.62, 0.24, 0.42)); }
}
// its jumpers, an eighth of them: those whose cranks stand alike, `g` eighths of a turn on. In a rank each next row is a quarter behind, and each next rank an eighth [the drawing's note on the cranks: quarter, third and half turns within a rank]
void jumpers(MeshBuilder& mb, int g) { Mount o[72]; const int n = mounts(o); for (int k = 0; k < n; k++) { const int rank = (int)((o[k].a - 168.75) / 22.5 + 0.5); if (o[k].row == 4 || (o[k].row * 2 + rank) % 8 != g) continue; const V3 q = round_to(o[k].r, o[k].a, DECK_Y); horse(mb, q, cross(UP, normalize(q - P(0, 0, DECK_Y))), 0.36, k, o[k].row >= 2, o[k].size, -0.30); } }
// the house, and what stands still in the middle of the machine
void carousel(MeshBuilder& mb) {
    frame(-667, 684, 31); take(-691, -643, 660, 708); const double A = 16.5; const int nb = 9; const double pitch = 2 * A / nb;
    const Col Y = on(K(0.94, 0.78, 0.13), GLOW_), Y2 = on(K(0.86, 0.68, 0.10), GLOW_), AQ = K(0.55, 0.75, 0.75), RF = K(0.79, 0.33, 0.19), DIM = K(0.40, 0.34, 0.27);
    const V3 D[4] = {S, E, S * -1.0, E * -1.0}, T[4] = {E, S * -1.0, E * -1.0, S}; const V3 o = P(0, 0, 0);
    // the great roof, its eave, the drum with its own roof, the cupola
    const double B = A + 0.95, ye = 5.62, I = 7.0, yi = 9.35; const int nd = 16; const double rd = 9.7;
    for (int k = 0; k < 4; k++) { face(mb, o + D[k] * B - T[k] * B + UP * ye, o + D[k] * B + T[k] * B + UP * ye, o + D[k] * I + T[k] * I + UP * yi, o + D[k] * I - T[k] * I + UP * yi, scale(RF, k % 2 ? 0.95 : 1.0), D[k] + UP * 2.0);
        { face(mb, o + D[k] * B - T[k] * B + UP * (ye - 0.24), o + D[k] * B + T[k] * B + UP * (ye - 0.24), o + D[k] * B + T[k] * B + UP * ye, o + D[k] * B - T[k] * B + UP * ye, Y2, D[k], 2);
            face(mb, o + D[k] * B - T[k] * B + UP * (ye - 0.24), o + D[k] * B + T[k] * B + UP * (ye - 0.24), o + D[k] * (A - 0.2) + T[k] * (A - 0.2) + UP * (ye - 0.24), o + D[k] * (A - 0.2) - T[k] * (A - 0.2) + UP * (ye - 0.24), scale(Y2, 0.75), UP * -1.0, 2); } }
    drum(mb, 0, 0, rd, rd, 7.6, 9.9, nd, AQ, PI / nd); drum(mb, 0, 0, rd + 1.15, 2.2, 9.85, 12.1, nd, RF, PI / nd); disc(mb, 0, 0, rd - 0.1, rd + 1.15, 9.84, nd, scale(AQ, 0.7), PI / nd, true);
    drum(mb, 0, 0, 2.15, 2.15, 11.8, 14.1, 12, Y); { drum(mb, 0, 0, 2.15, 2.60, 13.9, 14.3, 12, Y2); disc(mb, 0, 0, 0, 2.60, 14.3, 12, Y2); } onion(mb, 0, 0, 2.1, 14.3, 3.1, K(0.80, 0.30, 0.20), 6);
    if (FINE()) { for (int k = 0; k < 2 * nd; k++) { const double a = PI * (k + 0.5) / nd; const V3 d = H(m_cos(a), m_sin(a)); strip(mb, o + d * (rd * 0.985) + UP * 9.15, o + d * (rd + 1.0) + UP * 9.8, 0.16, cross(d, UP), K(0.20, 0.19, 0.18)); }      // the brackets under the drum's eave, the seams of its roof
        for (int k = 0; k < nd; k++) { const double a = 2 * PI * k / nd + PI / nd; const V3 d = H(m_cos(a), m_sin(a)); strip(mb, o + d * (rd + 1.15) + UP * 9.88, o + d * 2.25 + UP * 12.13, 0.12, UP, scale(RF, 0.8)); } for (int k = 0; k < 4; k++) strip(mb, o + (D[k] + T[k]) * B + UP * (ye + 0.03), o + (D[k] + T[k]) * I + UP * (yi + 0.03), 0.22, UP + D[k] + T[k], scale(RF, 0.8)); }
    // the arcade
    for (int k = 0; k < 4; k++) {
        auto L = [&](double s, double y, double out = 0) { return o + D[k] * (A + out) + T[k] * s + UP * y; };
        for (int b = 0; b <= nb; b++) { const double s = -A + b * pitch; if (b == nb) continue;
            if (FINE()) { bar(mb, L(s, -0.2), L(s, 1.15), 0.52, on(AQ, GLOW_)); bar(mb, L(s, 1.15), L(s, 5.4), 0.34, Y); bar(mb, L(s, 2.95), L(s, 3.2), 0.54, Y2); } else strip(mb, L(s, 0), L(s, 5.4), 0.4, D[k], Y, 2);
            // the scalloped arch of the bay beside it: five lobes
            const double w = pitch / 2 - 0.17, m = s + pitch / 2; const int nl = FINE() ? 5 : 1, per = FINE() ? 3 : 4, np = nl * per; double px = m - w, py = 3.2;
            for (int q = 1; q <= np; q++) { const double a = PI - PI * q / np, lobe = m_abs(m_sin(PI * (double)q / per)), R = FINE() ? 0.86 + 0.14 * lobe : 1.0; const double x = q == np ? m + w : m + w * R * m_cos(a), y = q == np ? 3.2 : 3.2 + 1.72 * R * m_sin(a); face(mb, L(px, py), L(x, y), L(x, 5.42), L(px, 5.42), Y, D[k], 2); px = x; py = y; }
        }
        lights(mb, L(-A - 0.9, ye - 0.34, 0.95), L(A + 0.9, ye - 0.34, 0.95), 0.72, D[k], 0.07);
    }
    // the floor, the dark under the roof, the counter by the door, its sign
    lid(mb, -A, A, -A, A, 0.17, on(K(0.46, 0.38, 0.28), GLOW_)); if (FINE()) for (int k = 0; k < 4; k++) face(mb, o + D[k] * A - T[k] * A, o + D[k] * A + T[k] * A, o + D[k] * A + T[k] * A + UP * 0.17, o + D[k] * A - T[k] * A + UP * 0.17, K(0.50, 0.48, 0.42), D[k]); face(mb, P(-A, -A, 5.36), P(A, -A, 5.36), P(A, A, 5.36), P(-A, A, 5.36), on(DIM, GLOW_), UP * -1.0, 2); if (FINE()) for (int k = 0; k < 9; k++) strip(mb, P(-A, -A + 1.83 + k * 3.667, 5.24), P(A, -A + 1.83 + k * 3.667, 5.24), 0.2, S, on(scale(DIM, 0.7), GLOW_), 2);
    { frame(-667, 684, 31); const double u0 = 11.2, v0 = -14.6; box(mb, u0, u0 + 2.2, v0, v0 + 2.0, 0, 2.2, on(K(0.90, 0.86, 0.74), GLOW_), RED); box(mb, u0 - 0.3, u0 + 2.5, v0 - 0.3, v0 + 2.3, 2.2, 2.5, on(K(0.74, 0.16, 0.12), GLOW_), RED, true); if (FINE()) { plate(mb, u0 + 0.35, u0 + 1.85, v0 + 2.03, 1.05, 1.95, on(K(0.20, 0.19, 0.16), 0)); box(mb, u0 + 0.05, u0 + 2.15, v0 + 0.05, v0 + 2.12, 0, 0.7, on(K(0.74, 0.16, 0.12), GLOW_), RED); } }
    // the machine room, white, a mirror in a gilt frame on each of its sides
    { const Col wh = on(K(0.88, 0.86, 0.78), 0), gilt = on(K(0.80, 0.64, 0.26), 0); drum(mb, 0, 0, ROOM_R, ROOM_R, 0.17, 5.3, FINE() ? 16 : 8, wh, 0, 2);
      if (FINE()) for (int k = 0; k < 16; k++) { const double a = 22.5 * k + 11.25; const V3 d = normalize(round_to(1, a, 0) - P(0, 0, 0)), t = cross(UP, d), c = P(0, 0, 2.45) + d * (ROOM_R * 0.981 + 0.03); auto R = [&](double w, double y0, double y1, double off, Col q) { face(mb, c - t * w + UP * y0 + d * off, c + t * w + UP * y0 + d * off, c + t * w + UP * y1 + d * off, c - t * w + UP * y1 + d * off, q, d, 2); }; R(0.60, -1.30, 1.15, 0, gilt); R(0.50, -1.20, 1.05, 0.02, on(k % 2 ? K(0.46, 0.56, 0.62) : K(0.40, 0.50, 0.58), 0)); R(0.78, 1.45, 1.75, 0.01, gilt); R(0.78, -2.0, -1.75, 0.01, gilt); } }
    if (!FINE()) return;
    for (int k = 0; k < 2; k++) { const V3 at = o + D[k ? 1 : 2] * (A - 0.1) + T[k ? 1 : 2] * (A - pitch / 2) * (k ? 1.0 : -1.0); static const char* W[3] = {"MERRY", "GO", "ROUND"}; for (int q = 0; q < 3; q++) word(mb, at + D[k ? 1 : 2] * 0.12 + UP * (4.05 - q * 0.52), T[k ? 1 : 2] * 1.0, D[k ? 1 : 2], W[q], 0.40, 0.06, rgb(0.95, 0.95, 0.98, 0.0)); }
}

// ============================================================================================================================
// The Strat-O-Stat, the Shoot-the-Chutes, the Flying Turns
// ============================================================================================================================
// Three silver aeroplanes hung on long cables from the arms of a red tower, bulbs up its legs (a slide, a night view, the view from the Chutes) [its height, 22 m, by that view's horizon]
void strat(MeshBuilder& mb) {
    frame(-677, 657, 20); take(-689, -666, 645, 668); const Col R = on(K(0.78, 0.22, 0.12), GLOW_), R2 = on(K(0.66, 0.17, 0.10), GLOW_); const double Ht = 20.5;
    auto leg = [&](int k, double y) { const double r = 2.7 - 1.75 * m_clamp(y / 16.0, 0, 1); return P((k & 1 ? 1 : -1) * r, (k & 2 ? 1 : -1) * r, y); }; static const int Q4[4] = {0, 1, 3, 2};
    const int nl = FINE() ? 8 : 3; const double st = 16.0 / nl;
    for (int k = 0; k < 4; k++) { const int a = Q4[k], b = Q4[(k + 1) % 4]; const V3 o = (leg(a, 5) + leg(b, 5)) * 0.5 - P(0, 0, 5); if (FINE()) bar(mb, leg(a, 0), leg(a, 16), 0.24, R); else strip(mb, leg(a, 0), leg(a, 16), 0.32, S + E, R, 2); if (FINE()) bar(mb, leg(a, 16), leg(a, Ht), 0.20, R); else strip(mb, leg(a, 16), leg(a, Ht), 0.3, S, R, 2);
        const V3 w = normalize(o) * 0.06; for (int j = 0; j < nl; j++) { strip(mb, leg(a, (j + 1) * st) + w, leg(b, (j + 1) * st) + w, 0.14, o, R2, 2); if (j || !FINE()) strip(mb, j % 2 ? leg(a, j * st) : leg(b, j * st), j % 2 ? leg(b, (j + 1) * st) : leg(a, (j + 1) * st), 0.10, o, R2, 2); if (FINE() && j) strip(mb, (j % 2 ? leg(b, j * st) : leg(a, j * st)) - w, (j % 2 ? leg(a, (j + 1) * st) : leg(b, (j + 1) * st)) - w, 0.10, o, R2, 2); }
        lights(mb, leg(a, 5), leg(a, 16) + (leg(a, 5) - P(0, 0, 5)) * 0.04, 0.95, normalize(leg(a, 5) - P(0, 0, 5)), 0.09); }
    // the head: a cabin, the wheel of six trussed arms, a flag
    box(mb, -1.15, 1.15, -1.15, 1.15, 15.4, 17.0, R2, R, true); box(mb, -1.0, 1.0, -1.0, 1.0, Ht - 0.5, Ht + 0.6, R2, R, true); const double Ra = 6.2;
    for (int k = 0; k < 6; k++) { const double a = PI / 3 * k; const V3 d = H(m_cos(a), m_sin(a)), t = cross(d, UP), e0 = P(0, 0, Ht) + d * Ra, n0 = P(0, 0, Ht) + H(m_cos(a + PI / 3), m_sin(a + PI / 3)) * Ra;
        strip(mb, P(0, 0, Ht), e0, 0.22, UP, R, 2); strip(mb, P(0, 0, Ht + 1.9), e0, 0.12, t, R, 2); strip(mb, P(0, 0, Ht + 0.95), mix(P(0, 0, Ht), e0, 0.5) + UP * 0.95, 0.10, t, R2, 2); strip(mb, mix(P(0, 0, Ht), e0, 0.5), mix(P(0, 0, Ht), e0, 0.5) + UP * 0.95, 0.10, t, R2, 2); strip(mb, e0, n0, 0.14, UP, R2, 2); if (FINE()) lights(mb, P(0, 0, Ht) + d * 1.2, e0, 0.9, UP * -1.0, 0.09); }
    stick(mb, P(0, 0, Ht), P(0, 0, Ht + 2.0), 0.24, R, 2); pennant(mb, P(0, 0, Ht + 1.9), 4.6, 2.0);
    // the ring that keeps the planes apart, the roof of the platform under it
    const int ns = FINE() ? 12 : 6; for (int k = 0; k < ns; k++) { const double a = 2 * PI * k / ns, b = 2 * PI * (k + 1) / ns; const V3 d = H(m_cos(a), m_sin(a)), e = H(m_cos(b), m_sin(b)), c5 = P(0, 0, 4.7); strip(mb, c5 + d * 5.0, c5 + e * 5.0, 0.16, d, R, 2); if (FINE()) { strip(mb, c5 + d * 5.0 - UP * 0.5, c5 + e * 5.0 - UP * 0.5, 0.10, d, R2, 2); strip(mb, c5 + d * 5.0, c5 + e * 5.0 - UP * 0.5, 0.07, d, R2, 2); } if (k % 2 == 0) strip(mb, c5 + d * 2.0, c5 + d * 5.0, 0.12, UP, R2, 2); }
    drum(mb, 0, 0, 3.6, 0.8, 3.1, 4.1, 8, R, PI / 8, 2); disc(mb, 0, 0, 0, 3.6, 3.09, 8, on(K(0.62, 0.55, 0.42), GLOW_), PI / 8, true, 2); disc(mb, 0, 0, 0, 6.6, 0.22, FINE() ? 16 : 8, K(0.46, 0.40, 0.32)); drum(mb, 0, 0, 6.6, 6.6, -0.3, 0.22, FINE() ? 16 : 8, K(0.40, 0.34, 0.27));
    // the planes at rest: a silver body, its nose and tail drawn in, five open cockpits, a striped tail, two stub wings
    for (int k = 0; k < 3; k++) { const double a = 2 * PI * k / 3 + 0.5; const V3 d = H(m_cos(a), m_sin(a)), t = cross(UP, d), c = P(0, 0, 1.55) + d * 7.4; const Col AL = on(K(0.72, 0.73, 0.75), GLOW_); static const double X[6] = {-4.0, -2.9, -1.6, 1.8, 2.9, 3.6}, W[6] = {0.10, 0.42, 0.72, 0.72, 0.55, 0.08}; const int m = FINE() ? 8 : 5, np = FINE() ? 6 : 4; static const int PK[4] = {0, 2, 3, 5};
        auto V = [&](int i, int j) { const int q = FINE() ? i : PK[i]; const double b = 2 * PI * j / m; return c + t * X[q] + (d * m_cos(b) + UP * m_sin(b)) * W[q] + UP * (q == 0 ? 0.25 : 0); };
        for (int i = 0; i + 1 < np; i++) for (int j = 0; j < m; j++) { const double b = 2 * PI * (j + 0.5) / m; face(mb, V(i, j), V(i + 1, j), V(i + 1, j + 1), V(i, j + 1), AL, d * m_cos(b) + UP * m_sin(b), 2); }
        const V3 tl = c - t * 3.9 + UP * 0.25; for (int e = -1; e <= 1; e += 2) { const V3 s = d * (0.03 * e); face(mb, tl + t * 0.9 + s, tl - t * 0.2 + s, tl - t * 0.7 + UP * 1.5 + s, tl + UP * 1.5 + s, on(K(0.80, 0.20, 0.14), GLOW_), d * (double)e, 2); if (FINE()) face(mb, tl + t * 0.45 + UP * 0.55 + s * 1.6, tl - t * 0.38 + UP * 0.55 + s * 1.6, tl - t * 0.55 + UP * 1.0 + s * 1.6, tl + t * 0.2 + UP * 1.0 + s * 1.6, on(K(0.90, 0.90, 0.88), GLOW_), d * (double)e, 2); }
        face(mb, tl + t * 0.8 - d * 0.1, tl - d * 1.1 - t * 0.1, tl + d * 1.1 - t * 0.1, tl + t * 0.8 + d * 0.1, AL, UP, 2); face(mb, c + t * 0.5 - d * 0.6, c - t * 0.3 - d * 1.9, c - t * 0.8 - d * 1.9, c - t * 0.8 - d * 0.6, AL, UP, 2); face(mb, c + t * 0.5 + d * 0.6, c - t * 0.3 + d * 1.9, c - t * 0.8 + d * 1.9, c - t * 0.8 + d * 0.6, AL, UP, 2);
        if (FINE()) for (int q = 0; q < 5; q++) { const V3 z = c + t * (-1.35 + q * 0.72); face(mb, z - t * 0.24 - d * 0.42 + UP * 0.62, z + t * 0.24 - d * 0.42 + UP * 0.62, z + t * 0.24 + d * 0.42 + UP * 0.62, z - t * 0.24 + d * 0.42 + UP * 0.62, K(0.16, 0.13, 0.12), UP); }
        const V3 arm = P(0, 0, Ht) + d * (Ra - 0.2); for (int q = 0; q < 2; q++) { const V3 z = c + t * (q ? 1.5 : -1.3) + UP * 0.7; if (FINE()) for (int e = -1; e <= 1; e += 2) strip(mb, z + d * (0.45 * e), arm, 0.035, t, IRON); else strip(mb, z, arm, 0.05, t, IRON); } }
    round_fence(mb, 0, 0, 11.4, 1.2, 14, IRON, 3, 3); pool(mb, -677, 657, 13, 0.30);
    if (FINE()) { box(mb, 1.42, 1.52, 1.15, 1.95, 5.4, 14.6, on(WHITE, GLOW_), WHITE); static const char* N = "STRATOSTAT"; char w[2] = {0, 0}; for (int k = 0; k < 10; k++) { w[0] = N[k]; word(mb, P(1.55, 1.55, 13.7 - k * 0.88), S * -1.0, E, w, 0.62, 0.11, on(K(0.12, 0.22, 0.55), 0), 2); } }
}
// The Shoot-the-Chutes: a white trestle seven metres wide from the lift tower down into its pond, a lamp every few metres down its middle; the tower's
// open storey under a heavy cornice, a lantern on its roof (photographs by day and by night). Place and length from the photograph of 1938-39; the deck 17 m
void chutes(MeshBuilder& mb) {
    frame(-707, 627, 4); take(-713, -628, 614, 640); take(-634, -560, 602, 638); const Col W = on(K(0.88, 0.87, 0.82), GLOW_), W2 = on(K(0.76, 0.75, 0.70), GLOW_), AQ = on(K(0.50, 0.70, 0.72), GLOW_), RD = on(K(0.76, 0.24, 0.16), GLOW_);
    const double U1 = 70, hw = 3.5, Yd = 17.0; auto y = [&](double u) { const double f = m_clamp((u - 3.5) / (U1 - 3.5), 0, 1), l = 1 - f * 1.09; const double g = m_max(0.0, (f - 0.80) / 0.20); return Yd * l + (0.32 + Yd * 0.09) * g * g; };      // (straight, then easing out over its last fifth)
    // the pond and its wall
    const P2 PO[6] = {{-637, 616.5}, {-600, 611}, {-562.5, 604}, {-561, 636.5}, {-600, 633.5}, {-637, 630.5}}; { u32 b = 0; for (int i = 0; i < 6; i++) { const u32 v = mb.vert(G(PO[i].x, PO[i].z, 0.24), UP, WATER); if (!i) b = v; } for (int i = 1; i < 5; i++) mb.tri(b, b + (u32)i + 1, b + (u32)i); }
    { const Col cc = K(0.58, 0.57, 0.52); auto kerb = [&](P2 a, P2 b) { const V3 p = G(a.x, a.z), q = G(b.x, b.z), o = cross(normalize(q - p), UP) * 0.2; face(mb, p + o - UP * 0.2, q + o - UP * 0.2, q + o + UP * 0.62, p + o + UP * 0.62, cc, o); face(mb, p - o - UP * 0.2, q - o - UP * 0.2, q - o + UP * 0.62, p - o + UP * 0.62, scale(cc, 0.85), o * -1.0); face(mb, p - o + UP * 0.62, q - o + UP * 0.62, q + o + UP * 0.62, p + o + UP * 0.62, scale(cc, 1.06), UP); };
        for (int i = 0; i < 5; i++) kerb(PO[i], PO[i + 1]); kerb(PO[5], P2{-637, 625.9}); kerb(P2{-637, 618.2}, PO[0]); }
    // the way down: its boards, the boats' rails, a low wall on either side
    const int n = FINE() ? 14 : 7;
    for (int k = 0; k < n; k++) { const double a = 3.5 + (U1 - 3.5) * k / n, b = 3.5 + (U1 - 3.5) * (k + 1) / n, ya = y(a), yb = y(b);
        face(mb, P(a, -hw, ya), P(b, -hw, yb), P(b, hw, yb), P(a, hw, ya), W, UP, 2);
        face(mb, P(a, -hw, ya - 0.3), P(b, -hw, yb - 0.3), P(b, hw, yb - 0.3), P(a, hw, ya - 0.3), scale(W2, 0.7), UP * -1.0);
        for (int e = -1; e <= 1; e += 2) { const double v = e * hw; face(mb, P(a, v, ya - 0.35), P(b, v, yb - 0.35), P(b, v, yb + 0.75), P(a, v, ya + 0.75), W, S * (double)e, 2); face(mb, P(a, v - e * 0.16, ya), P(b, v - e * 0.16, yb), P(b, v - e * 0.16, yb + 0.75), P(a, v - e * 0.16, ya + 0.75), W2, S * (double)-e, 2); face(mb, P(a, v, ya + 0.75), P(b, v, yb + 0.75), P(b, v - e * 0.16, yb + 0.75), P(a, v - e * 0.16, ya + 0.75), W, UP, 2); }
        for (int q = 0; q < (FINE() ? 4 : 2); q++) { const double v = FINE() ? (q < 2 ? -2.6 : 1.0) + (q % 2) * 1.6 : q ? 1.8 : -1.8; face(mb, P(a, v - 0.09, ya + 0.05), P(b, v - 0.09, yb + 0.05), P(b, v + 0.09, yb + 0.05), P(a, v + 0.09, ya + 0.05), K(0.36, 0.33, 0.30), UP); } }
    // the trestle under it
    const int nb = FINE() ? 13 : 7; for (int k = 0; k <= nb; k++) { const double u = 8 + (U1 - 14) * k / nb, h = y(u) - 0.35; if (h < 0.7) continue; const int lv = (int)(h / 3.6); const double un = 8 + (U1 - 14) * (k + 1) / nb, hn = k < nb ? y(un) - 0.35 : 0;
        for (int e = -1; e <= 1; e++) { if (!e && !FINE()) continue; strip(mb, P(u, e * 3.2, -0.2), P(u, e * 3.2, h), 0.24, S + E * 0.4, W); if (FINE()) strip(mb, P(u, e * 3.2, -0.2), P(u, e * 3.2, h), 0.24, E, W2);
            if (e && hn > 0.7) { for (int q = 1; q * 3.6 < hn; q++) strip(mb, P(u, e * 3.28, q * 3.6), P(un, e * 3.28, q * 3.6), 0.18, S, W); strip(mb, P(u, e * 3.12, 0.1), P(un, e * 3.12, m_min(hn, 3.6)), 0.12, S, W2); if (hn > 7.2) strip(mb, P(u, e * 3.12, 3.6), P(un, e * 3.12, m_min(hn, 10.8)), 0.12, S, W2); } }
        for (int q = 1; q <= lv; q++) { strip(mb, P(u + 0.08, -3.2, q * 3.6), P(u + 0.08, 3.2, q * 3.6), 0.18, E, W); strip(mb, P(u - 0.08, q % 2 ? -3.2 : 3.2, (q - 1) * 3.6 + 0.1), P(u - 0.08, q % 2 ? 3.2 : -3.2, q * 3.6), 0.12, E, W2); } strip(mb, P(u + 0.04, -3.3, h), P(u + 0.04, 3.3, h), 0.24, E, W); }
    // the tower on its four posts
    const double a0 = -4.5, a1 = 3.5, v0 = -4; auto c4 = [&](int k, double yy, double g = 0) { return P(k == 0 || k == 3 ? a0 - g : a1 + g, k < 2 ? v0 - g : -v0 + g, yy); }; const int fl = FINE() ? 5 : 3;
    for (int k = 0; k < 4; k++) { const V3 o = (c4(k, 0) + c4((k + 1) % 4, 0)) * 0.5 - P(-0.5, 0, 0); if (FINE()) bar(mb, c4(k, -0.2), c4(k, Yd), 0.34, W); else strip(mb, c4(k, -0.2), c4(k, Yd), 0.45, S + E, W, 2);
        for (int j = 0; j < fl; j++) { const double ya = Yd * j / fl, yb = Yd * (j + 1) / fl; const V3 A = c4(k, ya), B = c4((k + 1) % 4, ya), A1 = c4(k, yb), B1 = c4((k + 1) % 4, yb), m0 = (A + B) * 0.5, m1 = (A1 + B1) * 0.5; const V3 w = normalize(o) * 0.08; strip(mb, A1 + w, B1 + w, 0.22, o, W, 2); strip(mb, A - w, m1 - w, 0.14, o, W2, 2); strip(mb, B - w * 1.4, m1 - w * 1.4, 0.14, o, W2, 2); if (FINE()) { strip(mb, m0, m1, 0.18, o, W, 2); strip(mb, m0 - w * 1.8, A1 - w * 1.8, 0.10, o, W2, 2); strip(mb, m0 - w * 2.2, B1 - w * 2.2, 0.10, o, W2, 2); } } }
    box(mb, a0 - 0.5, a1 + 0.1, v0 - 0.5, -v0 + 0.5, Yd - 0.45, Yd, W, W2, true); lights(mb, P(a0 - 0.5, -v0 + 0.55, Yd - 0.2), P(a1 + 0.1, -v0 + 0.55, Yd - 0.2), 0.5, S, 0.07); lights(mb, P(a0 - 0.5, v0 - 0.55, Yd - 0.2), P(a1 + 0.1, v0 - 0.55, Yd - 0.2), 0.5, S * -1.0, 0.07);
    // the open storey: posts, brackets like arches, a rail; the cornice with its corner blocks; the hipped roof, the lantern
    for (int k = 0; k < 4; k++) { const int j = (k + 1) % 4; const V3 A = c4(k, Yd), B = c4(j, Yd), o = normalize((A + B) * 0.5 - P(-0.5, 0, Yd)), t = normalize(B - A); const double L = length(B - A); const int m = 3;
        for (int q = 0; q < m; q++) { const V3 p = A + t * (L * q / m), r = A + t * (L * (q + 1) / m); if (FINE()) bar(mb, p, p + UP * 3.6, 0.28, AQ); else strip(mb, p, p + UP * 3.6, 0.35, o, AQ, 2); const V3 mid = (p + r) * 0.5; tri(mb, p + UP * 2.3, p + UP * 3.6, mid + UP * 3.6, AQ, o, 2); tri(mb, r + UP * 2.3, r + UP * 3.6, mid + UP * 3.6, AQ, o, 2); }
        if (k != 1) { strip(mb, A + UP * 1.05, B + UP * 1.05, 0.14, o, W, 2); veil(mb, A + UP * 0.05, B + UP * 0.05, B + UP * 1.0, A + UP * 1.0, W2, 0.5, o); }
        const V3 A2 = c4(k, 20.6, 0.95), B2 = c4(j, 20.6, 0.95); face(mb, A2, B2, B2 + UP * 1.35, A2 + UP * 1.35, k % 2 ? on(K(0.86, 0.72, 0.26), GLOW_) : on(K(0.30, 0.42, 0.66), GLOW_), o, 2); const V3 b0 = c4(k, 20.4, 1.1), t2 = t * 1.7; face(mb, b0, b0 + t2, b0 + t2 + UP * 1.8, b0 + UP * 1.8, RD, o, 2); const V3 b1 = c4(j, 20.4, 1.1); face(mb, b1, b1 - t2, b1 - t2 + UP * 1.8, b1 + UP * 1.8, RD, o, 2);
        strip(mb, A2 + UP * 0.35 + o * 0.2 + t * 1.8, B2 + UP * 0.35 + o * 0.2 - t * 1.8, 0.10, o, rgb(0.62, 0.82, 0.98, 0), 1); strip(mb, A2 + UP * 0.95 + o * 0.2 + t * 1.8, B2 + UP * 0.95 + o * 0.2 - t * 1.8, 0.10, o, rgb(0.62, 0.82, 0.98, 0), 1);
        const V3 r0 = c4(k, 21.95, 0.95), r1 = c4(j, 21.95, 0.95), s0 = P(-0.5, 0, 23.4) + (c4(k, 0) - P(-0.5, 0, 0)) * 0.28, s1 = P(-0.5, 0, 23.4) + (c4(j, 0) - P(-0.5, 0, 0)) * 0.28; face(mb, r0, r1, s1, s0, RD, o + UP * 1.5, 2); lights(mb, r0 + UP * 0.1, r1 + UP * 0.1, 0.6, o, 0.07); }
    face(mb, c4(0, 20.6, 0.95), c4(1, 20.6, 0.95), c4(2, 20.6, 0.95), c4(3, 20.6, 0.95), W2, UP * -1.0, 2);
    drum(mb, -0.5, 0, 1.35, 1.25, 23.3, 23.7, 8, W, 0, 2); drum(mb, -0.5, 0, 1.05, 1.0, 23.7, 25.6, 8, on(K(0.92, 0.80, 0.52), GLOW_), 0, 1); if (FINE()) for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8; stick(mb, P(-0.5 + 1.12 * m_cos(a), 1.12 * m_sin(a), 23.7), P(-0.5 + 1.08 * m_cos(a), 1.08 * m_sin(a), 25.6), 0.20, W, 2); } drum(mb, -0.5, 0, 1.55, 1.2, 25.6, 26.0, 8, RD, 0, 2); { const double r[5] = {1.05, 0.95, 0.55, 0.22, 0}, yy[5] = {26.0, 26.7, 27.4, 28.1, 29.0}; lathe(mb, -0.5, 0, r, yy, 5, 8, on(K(0.90, 0.86, 0.76), GLOW_)); }
    // the lamps down the middle, two bright standards by the water, a boat on its way and one at the foot
    const int nm = FINE() ? 16 : 0; for (int k = 0; k < nm; k++) { const double u = 6 + 58.0 * k / (nm - 1); stick(mb, P(u, 0, y(u)), P(u, 0, y(u) + 1.7), 0.09, RED); globe(mb, P(u, 0, y(u) + 1.85), 0.24); } if (!FINE()) strip(mb, P(6, 0, y(6) + 1.7), P(38, 0, y(38) + 1.7), 0.16, S, BULB, 1);
    for (int e = -1; e <= 1; e += 2) { stick(mb, P(U1 - 1, e * 4.4, 0), P(U1 - 1, e * 4.4, 3.4), 0.12, WHITE); drum(mb, U1 - 1, e * 4.4, 0.16, 0.16, 3.4, 5.2, 6, rgb(0.80, 0.92, 0.98, 0), 0, 1); const V3 f = P(U1 + 3, e * 4.4, 0) - C0; pool(mb, f.x - 495, f.z + 650, 9, 0.30); }
    if (FINE()) for (int b = 0; b < 2; b++) { const double u = b ? U1 + 16 : 22, v = b ? 2.5 : -1.8, yy = b ? 0.24 : y(u) + 0.12, sl = b ? 0 : (y(u + 1) - y(u - 1)) / 2; auto Q = [&](double a, double c, double h) { return P(u + a, v + c, yy + h + a * sl); }; const Col hu = b ? K(0.86, 0.86, 0.82) : K(0.24, 0.40, 0.70);
        for (int e = -1; e <= 1; e += 2) face(mb, Q(-2.4, e * 0.85, 0), Q(2.2, e * 0.85, 0), Q(2.6, e * 0.95, 0.75), Q(-2.5, e * 0.95, 0.65), hu, S * (double)e); face(mb, Q(2.2, -0.85, 0), Q(2.2, 0.85, 0), Q(2.6, 0.95, 0.75), Q(2.6, -0.95, 0.75), hu, E); face(mb, Q(-2.4, -0.85, 0), Q(-2.4, 0.85, 0), Q(-2.5, 0.95, 0.65), Q(-2.5, -0.95, 0.65), hu, E * -1.0); face(mb, Q(-2.4, -0.88, 0.25), Q(2.3, -0.88, 0.25), Q(2.3, 0.88, 0.25), Q(-2.4, 0.88, 0.25), K(0.45, 0.36, 0.26), UP); for (int q = 0; q < 4; q++) box(mb, u - 1.7 + q * 1.1, u - 1.4 + q * 1.1, v - 0.85, v + 0.85, yy + 0.25 + (-1.55 + q * 1.1) * sl, yy + 0.55 + (-1.55 + q * 1.1) * sl, K(0.55, 0.20, 0.15), K(0.55, 0.20, 0.15)); }
    // the fence along the pond's midway side
    fence(mb, G(-637, 615.8), G(-600, 610.3), 1.2, IRON); fence(mb, G(-600, 610.3), G(-562, 603.3), 1.2, IRON); planks(mb, G(-637, 631.4), G(-600, 634.4)); planks(mb, G(-600, 634.4), G(-560.4, 637.4)); planks(mb, G(-560.4, 637.4), G(-561.8, 603.4));
}
// The Flying Turns: a toboggan's trough of wood on white timber (a ride of the fair of 1933-34, here from 1935): from under the barrel roof by the road the lift
// goes up the north side, round the high bowl twice, and the way home swings to and fro (an air view straight down, slides of its front) [the course between ESTIMATED]
const Pt FTURNS[] = {{-648.5f, 716, 2.6f}, {-647.5f, 708, 2.6f}, {-643.5f, 703.6f, 2.8f}, {-635, 702.8f, 4.2f}, {-622, 703, 8.4f}, {-611, 703.5f, 11.6f}, {-602.5f, 705.5f, 12}, {-596, 711.5f, 11.5f}, {-595.5f, 720, 10.9f}, {-601.5f, 726, 10.3f}, {-610.5f, 725.5f, 9.7f}, {-615.5f, 719, 9.1f}, {-613.5f, 712, 8.5f}, {-607.5f, 709.5f, 7.9f}, {-602, 713, 7.4f}, {-601.8f, 719, 6.9f}, {-607, 721.8f, 6.4f},
    {-615, 722.5f, 5.9f}, {-620.5f, 726.5f, 5.7f}, {-624.5f, 723.5f, 5.5f}, {-624, 715.5f, 5.3f}, {-625.5f, 710.3f, 5.1f}, {-629.5f, 710.5f, 4.9f}, {-630.5f, 717, 4.7f}, {-630.5f, 724, 4.5f}, {-633.5f, 727.5f, 4.3f}, {-637, 724.5f, 4.1f}, {-637, 716.5f, 3.9f}, {-639, 711.5f, 3.7f}, {-642, 714, 3.5f}, {-642, 723, 3.2f}, {-644, 729.5f, 2.9f}, {-647.5f, 729.5f, 2.7f}, {-649, 724, 2.6f}};
const int NFT = (int)(sizeof(FTURNS) / sizeof(FTURNS[0]));
void flying_turns(MeshBuilder& mb) {
    take(-662, -594, 699, 737); const Col out = K(0.86, 0.85, 0.80), in = K(0.35, 0.31, 0.27);
    Vec<Smp> c; const double st = course(FTURNS, NFT, FINE() ? 2.0 : 5.0, c); const int n = c.n, ns = FINE() ? 6 : 3; const double g0 = C0.y;
    { auto Q = [&](int i, double q, double r) { const Smp& s = c[(i % n + n) % n]; double k = 0; for (int j = -2; j <= 2; j++) k += c[((i + j) % n + n) % n].k / 5; const double lean = m_clamp(k * 7, -0.62, 0.62), a = -1.25 + 2.5 * q / ns - lean; return s.p + s.r * (r * m_sin(a)) + UP * (1.75 - r * m_cos(a)); };
        for (int i = 0; i < n; i++) { const V3 ax = c[i].p + UP * 1.75; for (int q = 0; q < ns; q++) { const V3 a = Q(i, q, 1.7), b = Q(i + 1, q, 1.7), d = Q(i + 1, q + 1, 1.7), e = Q(i, q + 1, 1.7), w = ax - (a + d) * 0.5; face(mb, a, b, d, e, in, w); face(mb, Q(i, q, 1.82), Q(i + 1, q, 1.82), Q(i + 1, q + 1, 1.82), Q(i, q + 1, 1.82), scale(out, (i & 1) ? 1.0 : 0.95), w * -1.0); }
            for (int e = 0; e < 2; e++) strip(mb, Q(i, e ? ns : 0, 1.76), Q(i + 1, e ? ns : 0, 1.76), 0.22, e ? c[i].r : c[i].r * -1.0, out);
            const double h = c[i].p.y - g0; if (h < 2.7 || (FINE() && i % 2) || (c[i].p.x - C0.x - 495 < -646)) continue;      // the timber under it, where nothing lower runs beneath
            bool clear = true; for (int j = 0; j < n && clear; j++) { const int d0 = i > j ? i - j : j - i, dd = d0 < n - d0 ? d0 : n - d0; if (dd * st < 9 || c[j].p.y > c[i].p.y - 1.5) continue; const double dx = c[j].p.x - c[i].p.x, dz = c[j].p.z - c[i].p.z; if (dx * dx + dz * dz < 3.4 * 3.4) clear = false; } if (!clear) continue;
            const V3 f = V3{c[i].p.x, g0, c[i].p.z}, s = c[i].r * 1.62; for (int e = -1; e <= 1; e += 2) { strip(mb, f + s * (double)e - UP * 0.2, f + s * (double)e + UP * (h + 1.3), 0.20, c[i].t + c[i].r, out); if (FINE()) strip(mb, f + s * (double)e - UP * 0.2, f + s * (double)e + UP * (h + 1.3), 0.20, c[i].t - c[i].r, out); }
            strip(mb, f - s + UP * (h - 0.16), f + s + UP * (h - 0.16), 0.22, c[i].t, out); for (int q = 1; q * 3.0 < h - 0.8; q++) { strip(mb, f - s + UP * (q * 3.0), f + s + UP * (q * 3.0), 0.15, c[i].t, out); } if (FINE() && h > 3.4) for (int q = 0; q * 3.0 < h - 1.6; q++) strip(mb, f + s * (q % 2 ? -1.0 : 1.0) + UP * (q * 3.0 + 0.1), f + s * (q % 2 ? 1.0 : -1.0) + UP * m_min(q * 3.0 + 3.0, h - 0.2), 0.10, c[i].t, scale(out, 0.92)); } }
    c.release(); train(mb, FTURNS, NFT, 5, 5, 2.2, K(0.72, 0.74, 0.77), K(0.76, 0.22, 0.16));
    // the front by the road: the great cream gable with its name in green, on white columns, the barrel roof behind it, a tiled hood over the way in, two booths
    frame(-651.5, 723.5, -90); const Col CR = on(K(0.94, 0.90, 0.64), GLOW_), GR = on(K(0.20, 0.38, 0.18), GLOW_); static const double U[9] = {-11, -8, -5, -2, 1, 4, 7, 9.5, 11}, TP[9] = {5.0, 6.1, 7.1, 7.8, 8.1, 8.0, 7.3, 6.0, 4.4}, BT[9] = {4.0, 3.8, 3.6, 3.5, 3.55, 3.7, 3.8, 3.85, 3.85};
    for (int k = 0; k < 8; k++) { face(mb, P(U[k], 0.12, BT[k]), P(U[k + 1], 0.12, BT[k + 1]), P(U[k + 1], 0.12, TP[k + 1]), P(U[k], 0.12, TP[k]), CR, S, 2); face(mb, P(U[k], -0.1, BT[k]), P(U[k + 1], -0.1, BT[k + 1]), P(U[k + 1], -0.1, TP[k + 1]), P(U[k], -0.1, TP[k]), scale(CR, 0.7), S * -1.0, 2); face(mb, P(U[k], 0.2, TP[k] + 0.04), P(U[k + 1], 0.2, TP[k + 1] + 0.04), P(U[k + 1], -9, TP[k + 1] - 0.4), P(U[k], -9, TP[k] - 0.4), scale(TAR, 1.1), UP); face(mb, P(U[k], 0.1, TP[k] - 0.1), P(U[k + 1], 0.1, TP[k + 1] - 0.1), P(U[k + 1], -9, TP[k + 1] - 0.55), P(U[k], -9, TP[k] - 0.55), on(K(0.50, 0.46, 0.36), GLOW_), UP * -1.0, 2); lights(mb, P(U[k], 0.22, TP[k] + 0.1), P(U[k + 1], 0.22, TP[k + 1] + 0.1), 0.6, S); }
    word(mb, P(1.6, 0.17, 4.85), E, S, "FLYING TURNS", 1.28, 0.27, GR, 2, 2.0); box(mb, -11, 2.6, -8.8, -0.6, -0.3, 1.15, on(K(0.42, 0.66, 0.72), GLOW_), K(0.45, 0.42, 0.36)); for (int k = 0; k < 4; k++) { const double u = -10.4 + k * 6.9; drum(mb, u, -0.35, 0.36, 0.36, 0, 3.8, FINE() ? 10 : 5, on(WHITE, GLOW_), 0, 2); drum(mb, u, -0.35, 0.40, 0.40, 0, 1.9, FINE() ? 10 : 5, on(K(0.34, 0.55, 0.24), GLOW_), 0, 2); { static const double top[4] = {4.6, 6.8, 7.4, 4.5}; stick(mb, P(u, -8.6, 0), P(u, -8.6, top[k]), 0.24, on(WHITE, GLOW_), 2); } }
    { const Col g = K(0.40, 0.60, 0.24); for (int q = 0; q < 3; q++) strip(mb, P(-10.6, -0.5, 1.45 + q * 0.36), P(2.6, -0.5, 1.45 + q * 0.36), 0.07, S, g); if (FINE()) for (int k = 0; k < 8; k++) stick(mb, P(-10.6 + k * 1.88, -0.5, 1.1), P(-10.6 + k * 1.88, -0.5, 2.25), 0.07, g); }
    { const Col tl = on(K(0.74, 0.50, 0.44), GLOW_); face(mb, P(3.6, 2.9, 2.9), P(11.6, 2.9, 2.9), P(10.8, 1.2, 3.5), P(4.4, 1.2, 3.5), tl, UP + S, 2); face(mb, P(4.4, 1.2, 3.5), P(10.8, 1.2, 3.5), P(10.2, 0.14, 4.5), P(5.0, 0.14, 4.5), tl, S + UP * 0.5, 2); tri(mb, P(3.6, 2.9, 2.9), P(4.4, 1.2, 3.5), P(4.4, 0.14, 2.9), tl, E * -1.0, 2); tri(mb, P(11.6, 2.9, 2.9), P(10.8, 1.2, 3.5), P(10.8, 0.14, 2.9), tl, E, 2); lights(mb, P(3.6, 2.92, 2.84), P(11.6, 2.92, 2.84), 0.5, S); for (int e = 0; e < 2; e++) stick(mb, P(e ? 11.2 : 4.0, 2.6, 0), P(e ? 11.2 : 4.0, 2.6, 2.95), 0.14, WHITE); }
    for (int e = 0; e < 2; e++) ticket(mb, e ? 8.8 : 5.4, 4.6, K(0.76, 0.16, 0.12), K(0.78, 0.18, 0.13));
    pennant(mb, P(-8, -0.2, 6.0), 4.2, 1.9); { const V3 f = P(1, 6, 0) - C0; pool(mb, f.x - 495, f.z + 650, 12, 0.40); }
}

// ============================================================================================================================
// Round rides and small ones
// ============================================================================================================================
// A great wheel of radius R, its axle along v and `hub` over the ground, in the parts that move apart from one another (the two by the plaza turn: below): its stand, two A-frames; its two rims on their spokes, the lights along
// these; a car, hung from its pin at (u, y)
void wheel_stand(MeshBuilder& mb, double hub, Col F, double foot = -0.2) {
    for (int e = -1; e <= 1; e += 2) { const V3 o = S * (double)e; for (int k = -1; k <= 1; k += 2) { if (FINE()) bar(mb, P(k * 2.9, e * 1.9, foot), P(0, e * 1.15, hub), 0.22, F); else strip(mb, P(k * 2.9, e * 1.9, foot), P(0, e * 1.15, hub), 0.28, o, F, 2); } strip(mb, P(-1.45, e * 1.52, hub / 2), P(1.45, e * 1.52, hub / 2), 0.14, o, F, 2); }
    if (FINE()) bar(mb, P(0, -1.25, hub), P(0, 1.25, hub), 0.34, F);
}
void wheel_rim(MeshBuilder& mb, double R, double hub, int seats, Col F) {
    const int n = FINE() ? seats * 2 : 10, ns = FINE() ? seats : seats / 2;
    for (int e = -1; e <= 1; e += 2) { const double v = e * 0.85; const V3 o = S * (double)e;
        for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n; strip(mb, P(R * m_cos(p), v, hub + R * m_sin(p)), P(R * m_cos(q), v, hub + R * m_sin(q)), FINE() ? 0.12 : 0.22, o, F, 2); if (FINE()) strip(mb, P(R * 0.72 * m_cos(p), v, hub + R * 0.72 * m_sin(p)), P(R * 0.72 * m_cos(q), v, hub + R * 0.72 * m_sin(q)), 0.07, o, F, 2); }
        for (int k = 0; k < ns; k++) { const double p = 2 * PI * k / ns; strip(mb, P(0, v, hub), P(R * m_cos(p), v, hub + R * m_sin(p)), FINE() ? 0.09 : 0.16, o, F, 2); if (e > 0) lights(mb, P(R * 0.15 * m_cos(p), v + 0.06, hub + R * 0.15 * m_sin(p)), P(R * m_cos(p), v + 0.06, hub + R * m_sin(p)), 1.15, o, 0.08); } }
}
void wheel_car(MeshBuilder& mb, double u, double y, Col c0, Col F) {
    const Col c = on(c0, GLOW_); if (!FINE()) { face(mb, P(u - 0.4, 0, y - 1.05), P(u + 0.4, 0, y - 1.05), P(u + 0.4, 0, y - 0.25), P(u - 0.4, 0, y - 0.25), c, S, 2); return; }
    strip(mb, P(u, -0.85, y), P(u, 0.85, y), 0.08, UP, F, 2); face(mb, P(u - 0.35, -0.62, y - 1.0), P(u - 0.35, 0.62, y - 1.0), P(u - 0.45, 0.62, y - 0.27), P(u - 0.45, -0.62, y - 0.27), c, E * -1.0, 2); face(mb, P(u - 0.33, -0.60, y - 1.0), P(u - 0.33, 0.60, y - 1.0), P(u - 0.43, 0.60, y - 0.29), P(u - 0.43, -0.60, y - 0.29), scale(c, 0.8), E, 2);
    face(mb, P(u - 0.35, -0.62, y - 1.0), P(u + 0.35, -0.62, y - 1.0), P(u + 0.35, 0.62, y - 1.0), P(u - 0.35, 0.62, y - 1.0), c, UP, 2); face(mb, P(u + 0.35, -0.62, y - 1.0), P(u + 0.35, 0.62, y - 1.0), P(u + 0.42, 0.62, y - 1.35), P(u + 0.42, -0.62, y - 1.35), c, E, 2); for (int e = -1; e <= 1; e += 2) tri(mb, P(u - 0.35, e * 0.62, y - 1.0), P(u + 0.35, e * 0.62, y - 1.0), P(u, e * 0.62, y), c, S * (double)e, 2);
}
const double WHEEL_R = 6.3, WHEEL_HUB = 7.7; const Col WHEEL_COL = on(K(0.80, 0.78, 0.70), GLOW_), WHEEL_CARS[4] = {RED, BLUE, K(0.88, 0.70, 0.18), GREEN};      // the two by the plaza: their steel, the colours of each one's cars
void wheel_frame(int k) { frame(k ? -336.5 : -351, 604); }
void wheel(MeshBuilder& mb, double x, double z, double deg, double R, double hub, int seats, Col fr, Col a, Col b) {      // one that stands
    frame(x, z, deg); take(x - R, x + R, z - 3, z + 3); const Col F = on(fr, GLOW_); wheel_stand(mb, hub, F); wheel_rim(mb, R, hub, seats, F); for (int k = 0; k < seats; k++) wheel_car(mb, R * m_cos(2 * PI * k / seats), hub + R * m_sin(2 * PI * k / seats), k % 2 ? a : b, F);
}
// a round tent of a roof on posts, in gores of two colours, a fringe about its edge; `open` the floor under it
void tent(MeshBuilder& mb, double u, double v, double r, double y0, double y1, Col a, Col b, int posts, double fringe = 0.45) {
    const int n = FINE() ? (r > 5 ? 20 : 12) : 8;
    for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n, m = (p + q) / 2; const V3 o = H(m_cos(m), m_sin(m)); const Col c = on(k % 2 ? a : b, GLOW_); tri(mb, P(u + r * m_cos(p), v + r * m_sin(p), y0), P(u + r * m_cos(q), v + r * m_sin(q), y0), P(u, v, y1), c, o * 0.4 + UP, 2); if (FINE()) { tri(mb, P(u + r * m_cos(p), v + r * m_sin(p), y0 - 0.03), P(u + r * m_cos(q), v + r * m_sin(q), y0 - 0.03), P(u, v, y1 - 0.12), scale(c, 0.6), o * -0.4 - UP, 2); face(mb, P(u + r * m_cos(p), v + r * m_sin(p), y0 - fringe), P(u + r * m_cos(q), v + r * m_sin(q), y0 - fringe), P(u + r * m_cos(q), v + r * m_sin(q), y0), P(u + r * m_cos(p), v + r * m_sin(p), y0), on(k % 2 ? b : a, GLOW_), o, 2); } }
    for (int k = 0; k < posts; k++) { const double p = 2 * PI * (k + 0.5) / posts; stick(mb, P(u + r * 0.94 * m_cos(p), v + r * 0.94 * m_sin(p), -0.2), P(u + r * 0.94 * m_cos(p), v + r * 0.94 * m_sin(p), y0 + 0.05), 0.12, on(WHITE, GLOW_), 2); }
    for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n; lights(mb, P(u + r * m_cos(p), v + r * m_sin(p), y0 + 0.05), P(u + r * m_cos(q), v + r * m_sin(q), y0 + 0.05), r > 5 ? 0.8 : 1.0, H(m_cos(p), m_sin(p))); }
}
// a round deck standing a little off the ground, its edge in panels
void deck(MeshBuilder& mb, double u, double v, double r, double y, Col top, Col a, Col b) { const int n = FINE() ? 20 : 10; disc(mb, u, v, 0, r, y, n, on(top, GLOW_), 0, false, 2); for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n, m = (p + q) / 2; face(mb, P(u + r * m_cos(p), v + r * m_sin(p), -0.2), P(u + r * m_cos(q), v + r * m_sin(q), -0.2), P(u + r * m_cos(q), v + r * m_sin(q), y), P(u + r * m_cos(p), v + r * m_sin(p), y), on(k % 2 ? a : b, GLOW_), H(m_cos(m), m_sin(m)), 2); } }
// a tub to sit in: a low round car open on one side
void tub(MeshBuilder& mb, double u, double v, double y, double r, double turn, Col c) { if (!FINE()) { drum(mb, u, v, r, r, y, y + 0.9, 5, on(c, GLOW_), turn, 2); return; } const int n = 9; for (int k = 0; k < n; k++) { const double p = turn + 1.55 * PI * k / n, q = turn + 1.55 * PI * (k + 1) / n, m = (p + q) / 2, h0 = 0.55 + 0.75 * m_sin(PI * (double)k / n), h1 = 0.55 + 0.75 * m_sin(PI * (double)(k + 1) / n); const V3 o = H(m_cos(m), m_sin(m)); face(mb, P(u + r * m_cos(p), v + r * m_sin(p), y), P(u + r * m_cos(q), v + r * m_sin(q), y), P(u + r * m_cos(q), v + r * m_sin(q), y + h1), P(u + r * m_cos(p), v + r * m_sin(p), y + h0), on(c, GLOW_), o, 2); face(mb, P(u + (r - 0.07) * m_cos(p), v + (r - 0.07) * m_sin(p), y), P(u + (r - 0.07) * m_cos(q), v + (r - 0.07) * m_sin(q), y), P(u + (r - 0.07) * m_cos(q), v + (r - 0.07) * m_sin(q), y + h1), P(u + (r - 0.07) * m_cos(p), v + (r - 0.07) * m_sin(p), y + h0), on(scale(c, 0.7), GLOW_), o * -1.0, 2); } disc(mb, u, v, 0, r * 0.95, y + 0.42, 9, on(scale(c, 0.55), GLOW_), 0, false, 2); }
// the round pavilion within the gate, two tiers of red roof on a ring of posts; the Tilt-a-Whirl under it [what the 1950 map puts there]
void pavilion(MeshBuilder& mb) {
    frame(-311, 621.5); take(-328, -294, 604, 639); const Col RF = K(0.80, 0.34, 0.19); const int n = FINE() ? 24 : 12;
    drum(mb, 0, 0, 16.8, 9.2, 4.5, 7.7, n, RF); drum(mb, 0, 0, 9.0, 9.0, 7.6, 8.9, n, on(K(0.90, 0.82, 0.56), GLOW_)); drum(mb, 0, 0, 10.2, 0.6, 8.8, 12.0, n, RF); drum(mb, 0, 0, 0.6, 0.0, 12.0, 13.0, 6, WHITE);
    disc(mb, 0, 0, 0.5, 16.8, 4.46, n, on(K(0.62, 0.52, 0.38), GLOW_), 0, true, 2); disc(mb, 0, 0, 9.0, 10.2, 8.78, n, scale(RF, 0.6), 0, true);
    for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n; const V3 o = H(m_cos(p), m_sin(p)); stick(mb, P(15.9 * m_cos(p), 15.9 * m_sin(p), -0.2), P(15.9 * m_cos(p), 15.9 * m_sin(p), 4.5), 0.22, on(WHITE, GLOW_), 2); lights(mb, P(16.85 * m_cos(p), 16.85 * m_sin(p), 4.42), P(16.85 * m_cos(q), 16.85 * m_sin(q), 4.42), 0.75, o); lights(mb, P(10.25 * m_cos(p), 10.25 * m_sin(p), 8.75), P(10.25 * m_cos(q), 10.25 * m_sin(q), 8.75), 0.9, o); if (FINE()) { strip(mb, P(16.8 * m_cos(p), 16.8 * m_sin(p), 4.54), P(9.2 * m_cos(p), 9.2 * m_sin(p), 7.74), 0.12, UP, scale(RF, 0.8)); if (k % 6 != 4) for (int e = 0; e < 2; e++) strip(mb, P(15.9 * m_cos(p), 15.9 * m_sin(p), 0.5 + e * 0.5), P(15.9 * m_cos(q), 15.9 * m_sin(q), 0.5 + e * 0.5), 0.07, o, RED); } }
    disc(mb, 0, 0, 0, 16.4, 0.12, n, on(K(0.46, 0.40, 0.32), GLOW_), 0, false, 2); deck(mb, 0, 0, 9.4, 0.75, K(0.52, 0.42, 0.30), RED, CREAM); for (int k = 0; k < 7; k++) { const double a = 2 * PI * k / 7; tub(mb, 6.7 * m_cos(a), 6.7 * m_sin(a), 0.75, 1.15, a - 0.4 + 2.2 * hash2(k, 5), k % 2 ? RED : K(0.86, 0.68, 0.16)); } drum(mb, 0, 0, 1.3, 1.0, 0.75, 3.0, 8, on(K(0.84, 0.76, 0.54), GLOW_), 0, 2);
}
void rides(MeshBuilder& mb) {
    // by the plaza: the two great wheels' stands (what turns on them: below)
    for (int k = 0; k < 2; k++) { wheel_frame(k); take(k ? -342.8 : -357.3, k ? -330.2 : -344.7, 601, 607); wheel_stand(mb, WHEEL_HUB, WHEEL_COL); }
    // along the road between the Bobs and the Greyhound: the motordrome, the Flying Saucer, the Fly-O-Plane
    frame(-459.5, 742.5); take(-467, -452, 735, 750); { const int n = FINE() ? 20 : 10; for (int k = 0; k < n; k++) { const double p = 2 * PI * k / n, q = 2 * PI * (k + 1) / n, m = (p + q) / 2; face(mb, P(6.4 * m_cos(p), 6.4 * m_sin(p), -0.2), P(6.4 * m_cos(q), 6.4 * m_sin(q), -0.2), P(6.4 * m_cos(q), 6.4 * m_sin(q), 5.4), P(6.4 * m_cos(p), 6.4 * m_sin(p), 5.4), on(k % 2 ? K(0.76, 0.22, 0.15) : CREAM, GLOW_), H(m_cos(m), m_sin(m))); } tent(mb, 0, 0, 6.9, 6.3, 8.6, K(0.50, 0.20, 0.15), K(0.44, 0.17, 0.13), 10); }
    { frame(-467.2, 742.5, -90); { box(mb, -3.4, 3.4, -0.4, -0.2, 3.0, 4.5, on(BLUE, GLOW_), WHITE, true); word(mb, P(0, -0.16, 3.42), E, S, "MOTORDROME", 0.66, 0.12, BULB); lights(mb, P(-3.4, -0.18, 4.58), P(3.4, -0.18, 4.58), 0.45, S); for (int e = -1; e <= 1; e += 2) stick(mb, P(e * 3.2, -0.3, -0.2), P(e * 3.2, -0.3, 3.1), 0.14, WHITE); } }
    frame(-456.5, 777); take(-463, -450, 771, 783); deck(mb, 0, 0, 5.4, 0.7, K(0.40, 0.46, 0.52), BLUE, WHITE); { for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8; strip(mb, P(0, 0, 1.6), P(4.2 * m_cos(a), 4.2 * m_sin(a), 1.2), 0.16, UP, on(K(0.72, 0.73, 0.74), GLOW_), 2); tub(mb, 4.2 * m_cos(a), 4.2 * m_sin(a), 0.8, 0.8, a, k % 2 ? K(0.72, 0.74, 0.78) : K(0.30, 0.50, 0.74)); } drum(mb, 0, 0, 0.8, 0.5, 0.7, 2.6, 8, RED); globe(mb, P(0, 0, 2.9), 0.32); }
    frame(-456, 803); take(-463, -450, 797, 809); { deck(mb, 0, 0, 4.8, 0.5, K(0.45, 0.42, 0.38), RED, WHITE); drum(mb, 0, 0, 0.55, 0.40, 0.5, 5.2, 8, on(RED, GLOW_), 0, 2); for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8; const V3 d = H(m_cos(a), m_sin(a)), t = cross(UP, d), c = P(0, 0, 3.0) + d * 4.9; strip(mb, P(0, 0, 4.8), c, 0.14, UP, on(K(0.76, 0.76, 0.74), GLOW_), 2); strip(mb, P(0, 0, 3.4), c, 0.10, UP, on(K(0.76, 0.76, 0.74), GLOW_), 2); for (int e = -1; e <= 1; e += 2) { const Col cc = on(k % 2 ? K(0.86, 0.66, 0.16) : K(0.74, 0.76, 0.80), GLOW_); face(mb, c - t * 1.1 + d * (e * 0.02), c + t * 0.7 + d * (e * 0.38) - UP * 0.35, c + t * 1.0 + d * (e * 0.15), c + t * 0.6 + UP * 0.45 + d * (e * 0.28), cc, d * (double)e + UP * 0.3, 2); } face(mb, c - d * 1.0 - t * 0.1, c + d * 1.0 - t * 0.1, c + d * 0.9 + t * 0.3, c - d * 0.9 + t * 0.3, on(RED, GLOW_), UP, 2); } lights(mb, P(0.6, 0, 0.8), P(0.5, 0, 5.0), 0.6, E); globe(mb, P(0, 0, 5.6), 0.35); }
    // the Boomerang's round house; the little autos' oval; the Water Bug's pool; the Rock-O-Plane
    frame(-503, 683); take(-514, -492, 672, 694); { deck(mb, 0, 0, 9.6, 0.5, K(0.44, 0.40, 0.35), BLUE, YELLOW); tent(mb, 0, 0, 10.4, 4.2, 7.4, RED, WHITE, 14); drum(mb, 0, 0, 2.2, 2.2, 0.5, 5.0, 8, on(K(0.30, 0.46, 0.70), GLOW_), 0, 2); for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8; tub(mb, 6.8 * m_cos(a), 6.8 * m_sin(a), 0.5, 1.0, a, k % 2 ? RED : GREEN); } }
    { frame(-487, 770, 90); take(-496, -478, 755, 785); const int n = FINE() ? 20 : 10; auto O = [&](double a, double r, double y) { const double c = m_cos(a), s = m_sin(a); return P((c > 0 ? 5.0 : -5.0) + r * c, r * s, y); }; for (int k = 0; k < n; k++) { const double a = 2 * PI * (k + 0.5) / n, b = 2 * PI * (k + 1.5) / n; const V3 p = O(a, 4.0, 0.14), q = O(b, 4.0, 0.14), r = O(b, 7.6, 0.14), s = O(a, 7.6, 0.14); face(mb, p, q, r, s, K(0.66, 0.65, 0.60), UP); fence(mb, V3{s.x, C0.y, s.z}, V3{r.x, C0.y, r.z}, 0.9, WHITE, 0.45); }
        for (int k = 0; k < (FINE() ? 9 : 4); k++) { const double a = 2 * PI * (k + 0.2) / (FINE() ? 9 : 4); const V3 c = O(a, 5.8, 0.14), d = O(a + 0.02, 5.8, 0.14); V3 f = normalize(d - c); if (m_abs(m_cos(a)) < 0.05) f = E; const V3 s = cross(f, UP); static const Col KC[4] = {rgb(0.80, 0.18, 0.14), rgb(0.20, 0.36, 0.70), rgb(0.90, 0.72, 0.16), rgb(0.26, 0.52, 0.30)}; const Col cc = KC[k % 4]; for (int e = -1; e <= 1; e += 2) face(mb, c - f * 0.75 + s * (e * 0.35) + UP * 0.12, c + f * 0.75 + s * (e * 0.35) + UP * 0.12, c + f * 0.75 + s * (e * 0.35) + UP * 0.5, c - f * 0.75 + s * (e * 0.35) + UP * 0.7, cc, s * (double)e); face(mb, c + f * 0.05 - s * 0.35 + UP * 0.58, c + f * 0.05 + s * 0.35 + UP * 0.58, c + f * 0.75 + s * 0.35 + UP * 0.5, c + f * 0.75 - s * 0.35 + UP * 0.5, cc, UP); for (int e = -1; e <= 1; e += 2) face(mb, c + f * (e * 0.75) - s * 0.35 + UP * 0.12, c + f * (e * 0.75) + s * 0.35 + UP * 0.12, c + f * (e * 0.75) + s * 0.35 + UP * (e > 0 ? 0.5 : 0.7), c + f * (e * 0.75) - s * 0.35 + UP * (e > 0 ? 0.5 : 0.7), scale(cc, 0.9), f * (double)e); } }
    frame(-405, 684.5); take(-417, -393, 674, 695); { face(mb, P(-10.5, -8.5, 0.55), P(10.5, -8.5, 0.55), P(10.5, 8.5, 0.55), P(-10.5, 8.5, 0.55), WATER, UP); box(mb, -11, 11, -9, -8.5, -0.2, 0.75, on(K(0.80, 0.30, 0.20), GLOW_), WHITE); box(mb, -11, 11, 8.5, 9, -0.2, 0.75, on(K(0.80, 0.30, 0.20), GLOW_), WHITE); box(mb, -11, -10.5, -8.5, 8.5, -0.2, 0.75, on(K(0.80, 0.30, 0.20), GLOW_), WHITE); box(mb, 10.5, 11, -8.5, 8.5, -0.2, 0.75, on(K(0.80, 0.30, 0.20), GLOW_), WHITE);
        for (int k = 0; k < (FINE() ? 9 : 5); k++) { const double u = -8.5 + 17 * hash2(k, 71), v = -6.5 + 13 * hash2(k, 72); drum(mb, u, v, 1.05, 1.15, 0.50, 0.95, FINE() ? 10 : 5, on(k % 2 ? RED : K(0.92, 0.74, 0.18), GLOW_), 0, 2); disc(mb, u, v, 0, 1.0, 0.86, FINE() ? 10 : 5, K(0.22, 0.20, 0.20)); } for (int e = -1; e <= 1; e += 2) { lights(mb, P(-11, e * 9.0, 2.9), P(11, e * 9.0, 2.9), 0.9, S * (double)e); if (FINE()) strip(mb, P(-11, e * 9.05, 2.95), P(11, e * 9.05, 2.95), 0.04, S, IRON); for (int k = 0; k < 4; k++) stick(mb, P(-11 + k * 22 / 3.0, e * 9.05, 0), P(-11 + k * 22 / 3.0, e * 9.05, 2.95), 0.10, WHITE); } }
    wheel(mb, -406, 716, 90, 5.4, 6.8, 8, K(0.30, 0.46, 0.62), K(0.74, 0.76, 0.80), RED);
    // the Flying Scooters at the river road's end; the Bubble Bounce by the Flying Turns' corner
    frame(-575, 825); take(-587, -564, 814, 836); { disc(mb, 0, 0, 0, 10.8, 0.16, FINE() ? 20 : 10, K(0.64, 0.62, 0.56)); round_fence(mb, 0, 0, 10.8, 1.1, FINE() ? 16 : 8, WHITE, 4, 4); drum(mb, 0, 0, 0.6, 0.45, 0.1, 6.2, 8, on(K(0.80, 0.30, 0.18), GLOW_), 0, 2); drum(mb, 0, 0, 1.6, 0.2, 6.0, 7.4, 8, on(ORANGE, GLOW_), 0, 2);
        for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8; const V3 d = H(m_cos(a), m_sin(a)), t = cross(UP, d), h = P(0, 0, 6.1) + d * 5.2, c = P(0, 0, 1.3) + d * 6.6; strip(mb, P(0, 0, 6.1), h, 0.16, UP, on(K(0.80, 0.30, 0.18), GLOW_), 2); for (int e = 0; e < (FINE() ? 2 : 1); e++) strip(mb, h, c + t * (e ? 0.8 : -0.8), 0.04, d, IRON); const Col cc = on(k % 2 ? K(0.88, 0.70, 0.18) : K(0.28, 0.46, 0.68), GLOW_); face(mb, c - t * 1.2 - d * 0.4, c + t * 1.0 - d * 0.4, c + t * 1.0 + d * 0.4, c - t * 1.2 + d * 0.4, cc, UP, 2); for (int e = -1; e <= 1; e += 2) face(mb, c - t * 1.2 + d * (e * 0.4), c + t * 1.0 + d * (e * 0.4), c + t * 0.8 + d * (e * 0.4) + UP * 0.45, c - t * 1.0 + d * (e * 0.4) + UP * 0.45, cc, d * (double)e, 2); face(mb, c + t * 1.1, c + t * 1.9 + UP * 0.1, c + t * 1.9 + UP * 1.2, c + t * 1.2 + UP * 1.2, on(RED, GLOW_), d, 2); if (FINE()) lights(mb, P(0, 0, 6.2) + d * 1.4, h, 0.9, UP); } }
    frame(-641.5, 741.5); { deck(mb, 0, 0, 4.2, 0.6, K(0.40, 0.42, 0.46), ORANGE, WHITE); for (int k = 0; k < 5; k++) { const double a = 2 * PI * k / 5; tub(mb, 2.6 * m_cos(a), 2.6 * m_sin(a), 0.7, 0.9, a + 1.0, k % 2 ? K(0.92, 0.72, 0.16) : K(0.72, 0.24, 0.40)); } globe(mb, P(0, 0, 2.6), 0.3); stick(mb, P(0, 0, 0.6), P(0, 0, 2.6), 0.12, WHITE); }
    // the children's rides along the Chutes' pond: tents, a ring of little boats
    static const double KX[4] = {-684, -668, -652, -626}; for (int k = 0; k < 4; k++) { frame(KX[k], 608.8 + (k == 3 ? -1.0 : 0)); take(KX[k] - 4.6, KX[k] + 4.6, 604, 613); deck(mb, 0, 0, 3.8, 0.3, K(0.50, 0.44, 0.34), k % 2 ? BLUE : RED, WHITE); tent(mb, 0, 0, 4.1, 2.6, 4.4, k == 0 ? RED : k == 1 ? BLUE : k == 2 ? K(0.90, 0.72, 0.16) : GREEN, WHITE, 6, 0.3); for (int q = 0; q < (FINE() ? 6 : 0); q++) { const double a = 2 * PI * q / 6; tub(mb, 2.6 * m_cos(a), 2.6 * m_sin(a), 0.35, 0.55, a, q % 2 ? RED : BLUE); } }
}

// ============================================================================================================================
// The coasters' stations and fronts, the midway's houses, the lagoon and its railroad, the school
// ============================================================================================================================
CALLED void windows(MeshBuilder& mb, double u0, double u1, double v, double y0, double y1, double pitch, double w, int thr, Col c = K(0.15, 0.17, 0.19)) { if (!FINE()) { plate(mb, u0 + 0.3, u1 - 0.3, v, y0, y1, on(c, thr)); return; } const int n = (int)m_max(1.0, m_floor((u1 - u0) / pitch + 0.5)); for (int k = 0; k < n; k++) { const double m = u0 + (u1 - u0) * (k + 0.5) / n; plate(mb, m - w / 2, m + w / 2, v, y0, y1, on(c, (int)m_min(255.0, thr + 60 * hash2(k, (int)(v * 7 + u0))))); } }
CALLED void sign(MeshBuilder& mb, double u, double v, double y, double w, double h, Col board, Col edge, const char* text, double lh, double thick, Col letters, double gap = 2.2) {      // a board on the front (+v) with a word on it, its edge in bulbs
    box(mb, u - w / 2, u + w / 2, v - 0.14, v, y, y + h, on(board, GLOW_), edge, true); plate(mb, u - w / 2 + 0.05, u + w / 2 - 0.05, v + 0.03, y + 0.05, y + h - 0.05, on(board, GLOW_), 2);
    { const double k = fitted(text, w - 0.6, lh, gap); word(mb, P(u, v + 0.07, y + (h - k) / 2), E, S, text, k, thick * k / lh, letters, 2, gap); } lights(mb, P(u - w / 2, v + 0.05, y + h + 0.06), P(u + w / 2, v + 0.05, y + h + 0.06), 0.42, S); lights(mb, P(u - w / 2, v + 0.05, y - 0.05), P(u + w / 2, v + 0.05, y - 0.05), 0.42, S);
}
// a sheet of a front cut to an outline: a fan about (cu, cy), its thickness showing at its edge
void cutout(MeshBuilder& mb, const double (*q)[2], int n, double cu, double cy, double v, double thick, Col c, double nl = 2) { for (int k = 0; k < n; k++) { const double* a = q[k]; const double* b = q[(k + 1) % n]; tri(mb, P(cu, v, cy), P(a[0], v, a[1]), P(b[0], v, b[1]), c, S, nl); tri(mb, P(cu, v - thick, cy), P(a[0], v - thick, a[1]), P(b[0], v - thick, b[1]), scale(c, 0.8), S * -1.0); const V3 p = P(a[0], v, a[1]), r = P(b[0], v, b[1]), m = (p + r) * 0.5 - P(cu, v, cy); face(mb, p, r, r - S * thick, p - S * thick, scale(c, 0.92), m); } }
void column(MeshBuilder& mb, double u, double v, double r, double y0, double y1, Col c) { if (!FINE()) { drum(mb, u, v, r, r * 0.88, y0, y1, 5, c, 0, 2); return; } box(mb, u - r * 1.35, u + r * 1.35, v - r * 1.35, v + r * 1.35, y0, y0 + 0.22, c, c); drum(mb, u, v, r, r * 0.86, y0 + 0.22, y1 - 0.45, 10, c, 0, 2); drum(mb, u, v, r * 0.86, r * 1.35, y1 - 0.45, y1 - 0.12, 10, c, 0, 2); box(mb, u - r * 1.4, u + r * 1.4, v - r * 1.4, v + r * 1.4, y1 - 0.12, y1, c, c, true); }
void stations(MeshBuilder& mb) {
    const Col W = on(WHITE, GLOW_);
    // the Bobs' station: an open shed with a hipped red roof along the track, its platforms; the great sign over its end, a coaster's track of bulbs winding through the letters
    frame(-609.3, 775.3, 29.4); take(-628, -591, 762, 790); { const Col rf = K(0.72, 0.29, 0.18); const double L = 15.6, V = 6.4, h = 5.5, r = 7.7; face(mb, P(-L, V, h), P(L, V, h), P(L - 5, 0, r), P(-L + 5, 0, r), rf, UP + S); face(mb, P(-L, -V, h), P(L, -V, h), P(L - 5, 0, r), P(-L + 5, 0, r), scale(rf, 0.95), UP - S); tri(mb, P(-L, -V, h), P(-L, V, h), P(-L + 5, 0, r), rf, UP - E); tri(mb, P(L, -V, h), P(L, V, h), P(L - 5, 0, r), rf, UP + E);
      { face(mb, P(-L, -V, h - 0.05), P(L, -V, h - 0.05), P(L, V, h - 0.05), P(-L, V, h - 0.05), on(K(0.50, 0.44, 0.34), GLOW_), UP * -1.0, 2); for (int k = 0; k < 6; k++) for (int e = -1; e <= 1; e += 2) stick(mb, P(-14.6 + k * 5.84, e * 5.9, -0.2), P(-14.6 + k * 5.84, e * 5.9, h), 0.2, W, 2); box(mb, -13.5, 13.5, 3.9, 6.0, -0.2, 2.55, on(K(0.52, 0.50, 0.44), GLOW_), K(0.52, 0.46, 0.36)); box(mb, -13.5, 13.5, -4.6, 0.2, -0.2, 2.55, on(K(0.52, 0.50, 0.44), GLOW_), K(0.52, 0.46, 0.36));
          for (int e = -1; e <= 1; e += 2) { lights(mb, P(-L, e * V, h - 0.08), P(L, e * V, h - 0.08), 0.8, S * (double)e); strip(mb, P(-13.5, e > 0 ? 6.0 : -4.6, 3.5), P(13.5, e > 0 ? 6.0 : -4.6, 3.5), 0.08, S * (double)e, W, 2); if (FINE()) for (int k = 0; k <= 10; k++) stick(mb, P(-13.5 + k * 2.7, e > 0 ? 6.0 : -4.6, 2.5), P(-13.5 + k * 2.7, e > 0 ? 6.0 : -4.6, 3.55), 0.07, W, 2); } } }
    { frame(-624.4, 783.8, -60.6); static const double B[10][2] = {{-6.0, 7.0}, {-4.4, 6.0}, {0, 5.5}, {4.4, 6.0}, {6.0, 7.0}, {5.6, 8.2}, {3.4, 9.2}, {0, 9.6}, {-3.4, 9.2}, {-5.6, 8.2}}; cutout(mb, B, 10, 0, 7.5, 0, 0.3, on(K(0.20, 0.24, 0.42), GLOW_)); static const char* N = "BOBS"; char w[2] = {0, 0}; for (int k = 0; k < 4; k++) { w[0] = N[k]; word(mb, P(-3.45 + k * 2.3, 0.08, 6.72), E, S, w, 1.55, 0.40, on(K(0.94, 0.92, 0.86), 0), 2); }
        const int n = FINE() ? 48 : 16; V3 p0 = {0, 0, 0}; for (int k = 0; k <= n; k++) { const double u = -4.9 + 9.8 * k / n, y = 7.5 + 1.42 * m_cos(PI * (u + 3.45) / 2.3); const V3 p = P(u, 0.16, y); if (k) { strip(mb, p0, p, 0.24, S, on(K(0.90, 0.84, 0.62), GLOW_), 2); if (FINE()) bulb(mb, (p0 + p) * 0.5 + S * 0.05, 0.07); } p0 = p; } for (int e = -1; e <= 1; e += 2) stick(mb, P(e * 5.6, -0.15, -0.2), P(e * 5.6, -0.15, 7.6), 0.26, W, 2); }
    // the white colonnade that curves along the road where the Bobs comes down: five fluted columns under a heavy entablature
    frame(-632, 757); { const double r = 14.4; auto A = [&](double a, double q, double y) { const double t = a * PI / 180; return P(-q * m_cos(t), q * m_sin(t), y); }; const int n = FINE() ? 12 : 5; const Col c = on(K(0.90, 0.90, 0.84), GLOW_), c2 = on(K(0.76, 0.80, 0.74), GLOW_);
      for (int k = 0; k < n; k++) { const double a = -4 + 76.0 * k / n, b = -4 + 76.0 * (k + 1) / n; const V3 o = A((a + b) / 2, 1, 0) - P(0, 0, 0); for (int q = 0; q < 3; q++) { static const double ya[4] = {6.6, 7.2, 8.0, 8.4}, x[3] = {0.55, 0.45, 0.95}; face(mb, A(a, r + x[q], ya[q]), A(b, r + x[q], ya[q]), A(b, r + x[q], ya[q + 1]), A(a, r + x[q], ya[q + 1]), q == 1 ? c2 : c, o, 2); face(mb, A(a, r - x[q], ya[q]), A(b, r - x[q], ya[q]), A(b, r - x[q], ya[q + 1]), A(a, r - x[q], ya[q + 1]), q == 1 ? c2 : c, o * -1.0, 2); } face(mb, A(a, r - 0.95, 8.4), A(b, r - 0.95, 8.4), A(b, r + 0.95, 8.4), A(a, r + 0.95, 8.4), c, UP); face(mb, A(a, r - 0.55, 6.6), A(b, r - 0.55, 6.6), A(b, r + 0.55, 6.6), A(a, r + 0.55, 6.6), c2, UP * -1.0, 2); face(mb, A(a, r - 0.95, 8.0), A(b, r - 0.95, 8.0), A(b, r + 0.95, 8.0), A(a, r + 0.95, 8.0), c2, UP * -1.0, 2); lights(mb, A(a, r + 0.97, 8.05), A(b, r + 0.97, 8.05), 0.5, o); }
      if (n) { for (int e = 0; e < 2; e++) { const double a = e ? 72 : -4; const V3 o = (A(e ? 90 : -20, 1, 0) - P(0, 0, 0)); face(mb, A(a, r - 0.55, 6.6), A(a, r + 0.55, 6.6), A(a, r + 0.55, 8.4), A(a, r - 0.55, 8.4), c, o, 2); face(mb, A(a, r - 0.95, 8.0), A(a, r + 0.95, 8.0), A(a, r + 0.95, 8.4), A(a, r - 0.95, 8.4), c, o, 2); } for (int k = 0; k < 5; k++) { const V3 f = A(k * 17.0, r, 0) - P(0, 0, 0); column(mb, dot(f, E), dot(f, S), 0.42, 0, 6.6, c); } } }
    { frame(-632, 757); const int n = 9; for (int k = 0; k < n; k++) { const double a = (-6 + 84.0 * k / n) * PI / 180, b = (-6 + 84.0 * (k + 1) / n) * PI / 180; fence(mb, P(-15.7 * m_cos(a), 15.7 * m_sin(a), 0), P(-15.7 * m_cos(b), 15.7 * m_sin(b), 0), 1.3, K(0.62, 0.14, 0.14), 0.25); } }
    // the Greyhound's: a temple's front with its name in the gable, a flat roof on white columns over the track
    frame(-450.5, 681.8); take(-468, -433, 669, 689); { const double L = 16.5, V = 6.2, h = 5.3; box(mb, -L, L, -V, V, h, h + 1.1, W, GREYROOF, true); {
          for (int k = 0; k < 8; k++) column(mb, -L + 0.7 + k * (2 * L - 1.4) / 7, -V + 0.6, 0.38, 0, h, W); for (int k = 2; k < 8; k++) column(mb, -L + 0.7 + k * (2 * L - 1.4) / 7, V - 0.6, 0.38, 0, h, W); box(mb, -11.5, 13.0, -4.6, -1.7, -0.2, 2.1, on(K(0.56, 0.54, 0.48), GLOW_), K(0.52, 0.46, 0.36)); face(mb, P(-L + 0.1, -V + 0.1, h - 0.03), P(L - 0.1, -V + 0.1, h - 0.03), P(L - 0.1, V - 0.1, h - 0.03), P(-L + 0.1, V - 0.1, h - 0.03), on(K(0.56, 0.50, 0.40), GLOW_), UP * -1.0, 2);
          for (int e = -1; e <= 1; e += 2) lights(mb, P(-L, e * (V + 0.05), h + 0.1), P(L, e * (V + 0.05), h + 0.1), 0.7, S * (double)e);
          frame(-450.5, 675.6, 180); for (int k = 0; k < 4; k++) column(mb, -4.8 + k * 3.2, 3.2, 0.42, 0, h, W); box(mb, -5.6, 5.6, 0, 3.9, h, h + 1.1, W, W, true); { static const double T[3][2] = {{-6.0, 6.4}, {6.0, 6.4}, {0, 8.5}}; cutout(mb, T, 3, 0, 7.1, 4.1, 0.35, W); face(mb, P(-6.2, 4.3, 6.35), P(0, 4.3, 8.6), P(0, 0, 8.6), P(-6.2, 0, 6.35), K(0.60, 0.60, 0.57), UP - E * 0.4); face(mb, P(6.2, 4.3, 6.35), P(0, 4.3, 8.6), P(0, 0, 8.6), P(6.2, 0, 6.35), K(0.60, 0.60, 0.57), UP + E * 0.4); } word(mb, P(0, 3.96, 5.58), E, S, "GREYHOUND", 0.66, 0.13, on(K(0.12, 0.14, 0.18), 0), 2); lights(mb, P(-6.1, 4.32, 6.4), P(0, 4.32, 8.65), 0.45, S); lights(mb, P(0, 4.32, 8.65), P(6.1, 4.32, 6.4), 0.45, S); pennant(mb, P(0, 1, 8.5), 3.6, 1.8); } }
    // the Blue Streak's: a white wall stepped down to either side, edged in blue, two square piers with blue caps, a round opening under its name (a slide)
    frame(-414, 580.6); take(-434, -396, 568, 584); { const Col bl = on(K(0.34, 0.58, 0.82), GLOW_), w = on(K(0.90, 0.88, 0.80), GLOW_); const int m = FINE() ? 16 : 8; auto ring = [&](double a, double r) { return P(r * m_cos(a), 0, 3.0 + r * m_sin(a)); };
        for (int k = 0; k < m; k++) { const double a = 2 * PI * k / m, b = 2 * PI * (k + 1) / m; auto edge = [&](double q) { const double c = m_cos(q), s = m_sin(q), t = m_min(m_abs(c) > 1e-6 ? 5.4 / m_abs(c) : 1e9, s > 1e-6 ? 3.9 / s : s < -1e-6 ? -3.0 / s : 1e9); return P(t * c, 0, 3.0 + t * s); }; face(mb, ring(a, 2.5), ring(b, 2.5), edge(b), edge(a), w, S, 2); face(mb, ring(a, 2.5) - S * 0.3, ring(b, 2.5) - S * 0.3, edge(b) - S * 0.3, edge(a) - S * 0.3, scale(w, 0.7), S * -1.0); face(mb, ring(a, 2.5), ring(b, 2.5), ring(b, 2.5) - S * 0.3, ring(a, 2.5) - S * 0.3, bl, ring((a + b) / 2, 0) - ring((a + b) / 2, 1), 2); face(mb, ring(a, 2.5) + S * 0.04, ring(b, 2.5) + S * 0.04, ring(b, 2.85) + S * 0.04, ring(a, 2.85) + S * 0.04, bl, S, 2); for (int q = 0; q < 4; q++) { const double cx = q & 1 ? 5.4 : -5.4, cy = q & 2 ? 3.9 : -3.0, ax = m_cos(a), ay = m_sin(a), bx = m_cos(b), by = m_sin(b); if (ax * cy - ay * cx > 1e-6 && cx * by - cy * bx > 1e-6 && ax * cx + ay * cy > 0) { tri(mb, edge(a), P(cx, 0, 3.0 + cy), edge(b), w, S, 2); tri(mb, edge(a) - S * 0.3, P(cx, -0.3, 3.0 + cy), edge(b) - S * 0.3, scale(w, 0.7), S * -1.0); } } if (m_sin((a + b) / 2) > 0.2) face(mb, ring(a, 2.9) + S * 0.05, ring(b, 2.9) + S * 0.05, ring(b, 3.8) + S * 0.05, ring(a, 3.8) + S * 0.05, on(K(0.17, 0.17, 0.28), GLOW_), S, 2); }
        if (FINE()) { static const char* N = "BLUE STREAK"; char q[2] = {0, 0}; for (int k = 0; k < 11; k++) { q[0] = N[k]; if (q[0] == ' ') continue; const double a = PI * 0.84 - PI * 0.68 * k / 10; const V3 r = E * m_cos(a) + UP * m_sin(a), t = E * m_sin(a) - UP * m_cos(a), o = P(0, 0.09, 3.0) + r * 3.08; double gw; const char* g = glyph(q[0], gw); const double z = 0.58 / 6; bool have = false; V3 lp = o; for (; *g; g += (*g == ' ' ? 1 : 2)) { if (*g == ' ') { have = false; continue; } const V3 p = o + t * (((g[0] - 'a') / 2.0 - gw / 2) * z) + r * ((g[1] - 'a') / 2.0 * z); if (have) strip(mb, lp, p, 0.11, S, W, 2); lp = p; have = true; } } }
        for (int e = -1; e <= 1; e += 2) { const double u = e * 6.6; box(mb, u - 1.2, u + 1.2, -1.0, 0.5, -0.2, 7.6, w, w); box(mb, u - 1.7, u + 1.7, -1.5, 1.0, 7.6, 8.1, bl, bl, true); for (int q = 0; q < 3; q++) box(mb, u - 0.65 + q * 0.5, u - 0.35 + q * 0.5, 0.5, 0.75, 0.2, 9.4 + (q == 1 ? 0.5 : 0), W, W); static const double X[4] = {7.8, 10.6, 13.0, 15.0}, HH[3] = {5.4, 4.2, 3.0}; for (int q = 0; q < 3; q++) { const double a = e * X[q], b = e * X[q + 1]; if (e > 0 && q) continue; box(mb, m_min(a, b), m_max(a, b), -0.15, 0.15, -0.2, HH[q], w, bl); plate(mb, m_min(a, b), m_max(a, b), 0.18, HH[q] - 0.25, HH[q], bl, 2); plate(mb, m_min(a, b), m_max(a, b), 0.18, 0, 0.3, bl, 2); lights(mb, P(m_min(a, b), 0.2, HH[q] + 0.06), P(m_max(a, b), 0.2, HH[q] + 0.06), 0.5, S); } lights(mb, P(u - 1.7, 1.02, 7.6), P(u + 1.7, 1.02, 7.6), 0.45, S); }
        lights(mb, P(-5.4, 0.1, 6.98), P(5.4, 0.1, 6.98), 0.5, S); ticket(mb, 10.4, 1.7, K(0.74, 0.16, 0.12), K(0.80, 0.18, 0.14)); }
    // the Comet's: a white wall like a fin with its name down it, a long red hood, a shooting star; the hall of games beside it under its flat arch (a slide)
    frame(-692, 588.3); take(-712, -666, 574, 592); { const Col w = on(K(0.92, 0.92, 0.92), GLOW_), rd = on(K(0.80, 0.16, 0.16), GLOW_); static const double Fn[7][2] = {{-19, 0}, {-14.5, 0}, {-14.5, 4.0}, {-15.0, 6.2}, {-16.2, 7.6}, {-17.6, 8.3}, {-19, 8.5}}; cutout(mb, Fn, 7, -17.2, 3.5, 0.4, 0.5, w); static const char* N = "COMET"; char q[2] = {0, 0}; for (int k = 0; k < 5; k++) { q[0] = N[k]; word(mb, P(-17.9, 0.46, 6.9 - k * 1.12), E, S, q, 0.85, 0.20, on(K(0.12, 0.16, 0.34), 0), 2); }
        static const double Bk[6][2] = {{-14.5, 3.6}, {2.5, 3.6}, {2.5, 5.6}, {0, 6.0}, {-8, 5.7}, {-14.5, 5.0}}; cutout(mb, Bk, 6, -6, 4.6, -0.2, 0.3, w); box(mb, -14.5, 2.5, 0.0, 1.9, 2.95, 3.75, rd, rd, true); strip(mb, P(-14.4, 1.93, 3.2), P(2.4, 1.93, 3.2), 0.09, S, rgb(0.98, 0.95, 0.90, 0), 1); strip(mb, P(-14.4, 1.93, 3.5), P(2.4, 1.93, 3.5), 0.09, S, NEON_R, 1); for (int k = 0; k < 5; k++) { const double a = PI / 2 + 2 * PI * k / 5, b = a + 2 * PI * 0.4; tri(mb, P(-12.4, 0.04, 4.6), P(-12.4 + 0.75 * m_cos(a), 0.04, 4.6 + 0.75 * m_sin(a)), P(-12.4 + 0.75 * m_cos(b), 0.04, 4.6 + 0.75 * m_sin(b)), rd, S, 2); } for (int q2 = 0; q2 < 3; q2++) strip(mb, P(-11.6, 0.03, 4.75 - q2 * 0.16), P(-9.0 + q2 * 0.5, 0.03, 5.05 - q2 * 0.16), 0.10, S, on(K(0.24, 0.44, 0.76), GLOW_), 2); for (int k = 0; k < 3; k++) box(mb, -14.2 + k * 8.0, -13.9 + k * 8.0, 0.2, 0.5, -0.2, 3.0, w, w); ticket(mb, -9.0, 2.9, K(0.76, 0.16, 0.14), K(0.80, 0.18, 0.16));
        static const double HW_[9][2] = {{3.0, 3.0}, {25, 3.0}, {25, 4.6}, {22, 5.8}, {18, 6.6}, {14, 6.9}, {10, 6.6}, {6, 5.8}, {3.0, 4.6}}; cutout(mb, HW_, 9, 14, 4.6, 0.3, 0.35, w); house(mb, 3.0, 25, -10, -0.2, 3.0, K(0.80, 0.80, 0.78), GREYROOF, BARREL_V, 3.4, 0); for (int k = 0; k < 4; k++) box(mb, 3.1 + k * 7.2, 3.5 + k * 7.2, -0.1, 0.3, -0.2, 3.0, on(BLUE, GLOW_), BLUE); sign(mb, 14, 0.36, 4.0, 9.5, 1.7, K(0.88, 0.88, 0.88), WHITE, "SKEE BALL", 1.05, 0.2, NEON_R); plate(mb, 3.5, 24.7, -0.12, 0, 2.95, on(K(0.30, 0.24, 0.18), GLOW_), 2); for (int k = 0; k < 7; k++) lights(mb, P(3.4 + k * 3.1, 0.34, 6.0), P(3.4 + (k + 1) * 3.1, 0.34, 6.0), 9, S); }
    // the Silver Flash's: a red lattice pylon, a long hood of yellow and red points, the streamlined engine painted over it (slides)
    frame(-314, 585.8); take(-326, -302, 566, 589); { const Col sky_ = on(K(0.36, 0.66, 0.82), GLOW_), cr = on(K(0.88, 0.84, 0.72), GLOW_), rd = on(K(0.86, 0.14, 0.22), GLOW_), ye = on(K(0.95, 0.80, 0.12), GLOW_); static const double Bd[6][2] = {{-8.5, 3.9}, {9.5, 3.9}, {9.5, 5.4}, {4, 6.6}, {-3, 7.8}, {-8.5, 8.3}}; cutout(mb, Bd, 6, -1, 5.4, -0.3, 0.3, cr);
        static const double Lo[9][2] = {{-8.2, 4.4}, {6.8, 4.4}, {5.0, 5.2}, {0.6, 5.6}, {0.4, 7.0}, {-0.6, 7.7}, {-1.8, 7.0}, {-2.2, 5.9}, {-8.2, 5.4}}; for (int k = 0; k < 9; k++) tri(mb, P(-1, -0.26, 5.0), P(Lo[k][0], -0.26, Lo[k][1]), P(Lo[(k + 1) % 9][0], -0.26, Lo[(k + 1) % 9][1]), sky_, S, 2); for (int q = 0; q < 3; q++) plate(mb, -1.5 + q * 0.5, -1.15 + q * 0.5, -0.22, 6.2, 7.0, on(K(0.12, 0.14, 0.18), GLOW_)); word(mb, P(5.0, -0.2, 4.55), E, S, "SILVER FLASH", 0.55, 0.12, on(K(0.10, 0.16, 0.30), 0), 2);
        box(mb, -8.5, 9.5, -0.2, 1.3, 3.0, 3.9, ye, ye, true); for (int k = 0; k < 18; k++) tri(mb, P(-8.5 + k, 1.34, 3.0), P(-7.5 + k, 1.34, 3.0), P(-8.0 + k, 1.34, 3.85), rd, S, 2); lights(mb, P(-8.5, 1.36, 3.98), P(9.5, 1.36, 3.98), 0.5, S);
        for (int e = 0; e < 2; e++) { bar(mb, P(-10.6 + e * 1.9, 0.9, -0.2), P(-10.6 + e * 1.9, 0.9, 10.2), 0.32, rd); } for (int k = 0; k < 6; k++) { bar(mb, P(k % 2 ? -10.6 : -8.7, 0.9, k * 1.7), P(k % 2 ? -8.7 : -10.6, 0.9, (k + 1) * 1.7), 0.20, rd); } box(mb, -10.9, -8.4, 0.6, 1.2, 10.2, 10.6, rd, rd); box(mb, 7.4, 9.3, 0.6, 2.4, -0.2, 2.3, on(K(0.62, 0.64, 0.66), GLOW_), STEEL); for (int q = 0; q < 4; q++) box(mb, 7.0 - q * 0.05, 9.7 + q * 0.05, 0.3, 2.7, 2.3 + q * 0.18, 2.44 + q * 0.18, q % 2 ? on(ORANGE, GLOW_) : on(K(0.62, 0.10, 0.12), GLOW_), RED); plate(mb, 7.8, 8.9, 2.44, 1.05, 2.05, on(K(0.20, 0.19, 0.16), 0)); fence(mb, P(-8.3, 0, 0), P(6.6, 0, 0), 1.2, IRON); }
}
void houses(MeshBuilder& mb) {
    const Col W = K(0.86, 0.85, 0.80);
    // at the midway's west end Hades, a black mouth in a red mountain; north of the midway the Tunnel of Love, the casino, the freak show, the booths, the arcade
    frame(-726.5, 596, 90); take(-735, -720, 585, 606); { static const double Mt[12][2] = {{-8.6, 0}, {8.6, 0}, {8.8, 3.4}, {7.4, 5.6}, {5.2, 5.2}, {3.6, 7.8}, {1.4, 8.8}, {-1.4, 9.0}, {-3.4, 7.6}, {-5.4, 5.8}, {-7.0, 6.2}, {-8.8, 3.2}}; cutout(mb, Mt, 12, 0, 4.0, 0, 0.5, on(K(0.78, 0.24, 0.12), GLOW_)); static const double Md[8][2] = {{-4.2, 0}, {4.2, 0}, {4.4, 2.2}, {3.0, 3.6}, {1.2, 3.2}, {-1.2, 3.2}, {-3.0, 3.6}, {-4.4, 2.2}}; for (int k = 0; k < 8; k++) tri(mb, P(0, 0.05, 1.5), P(Md[k][0], 0.05, Md[k][1]), P(Md[(k + 1) % 8][0], 0.05, Md[(k + 1) % 8][1]), on(K(0.06, 0.04, 0.05), GLOW_), S);
        for (int e = -1; e <= 1; e += 2) { tri(mb, P(e * 0.9, 0.06, 6.0), P(e * 3.0, 0.06, 6.9), P(e * 2.4, 0.06, 5.6), on(K(0.95, 0.85, 0.30), GLOW_), S, 1); tri(mb, P(e * 1.0, 0.06, 7.6), P(e * 3.4, 0.06, 8.6), P(e * 2.6, 0.06, 7.3), on(K(0.20, 0.06, 0.06), GLOW_), S, 2); } word(mb, P(0, 0.08, 4.0), E, S, "HADES", 1.15, 0.24, on(K(0.98, 0.86, 0.40), 0), 1); house(mb, -8.2, 8.2, -7.5, -0.5, 4.4, K(0.34, 0.30, 0.28), TAR); }
    frame(-625, 587.6); house(mb, -25, 25, -13, -1.2, 4.2, W, GREYROOF, GABLE_U, 2.0); { box(mb, -8, 8, -1.2, 0, -0.2, 5.4, on(K(0.90, 0.62, 0.66), GLOW_), WHITE); plate(mb, -5.5, 5.5, 0.04, 0, 2.8, on(K(0.10, 0.08, 0.12), GLOW_)); sign(mb, 0, 0.12, 3.2, 12.5, 1.5, K(0.62, 0.14, 0.26), WHITE, "TUNNEL OF LOVE", 0.9, 0.16, BULB); for (int e = -1; e <= 1; e += 2) { static const double Ht[8][2] = {{0, 5.5}, {1.5, 7.1}, {1.55, 8.0}, {0.95, 8.5}, {0, 7.9}, {-0.95, 8.5}, {-1.55, 8.0}, {-1.5, 7.1}}; double h2[8][2]; for (int k = 0; k < 8; k++) { h2[k][0] = Ht[k][0] + e * 5.2; h2[k][1] = Ht[k][1]; } cutout(mb, h2, 8, e * 5.2, 7.2, -0.3, 0.25, on(K(0.86, 0.14, 0.22), GLOW_)); } windows(mb, -24, -9, -1.16, 1.4, 2.8, 3.0, 1.4, 0); windows(mb, 9, 24, -1.16, 1.4, 2.8, 3.0, 1.4, 0); }
    frame(-534, 585.4); house(mb, -18, 18, -30, 0, 4.8, K(0.80, 0.79, 0.74), TAR); { for (int k = 0; k < 9; k++) { const double u = -16 + k * 4.0; plate(mb, u - 1.5, u + 1.5, 0.04, 0.6, 3.2, on(K(0.46, 0.36, 0.24), GLOW_), 2); } sign(mb, 0, 0.14, 5.0, 11, 1.7, K(0.16, 0.34, 0.26), WHITE, "CASINO", 1.15, 0.22, BULB, 4.0); for (int k = 0; k < 6; k++) { const Col c = k % 2 ? on(WHITE, GLOW_) : on(K(0.24, 0.50, 0.36), GLOW_); face(mb, P(-18 + k * 6, 0.05, 3.9), P(-12 + k * 6, 0.05, 3.9), P(-12 + k * 6, 2.4, 3.1), P(-18 + k * 6, 2.4, 3.1), c, UP + S, 2); } lights(mb, P(-18, 2.42, 3.05), P(18, 2.42, 3.05), 0.6, S); }
    { frame(-516, 570.4, 90); windows(mb, -13, 13, 0.05, 1.5, 3.0, 4.3, 1.5, 0); frame(-552, 570.4, -90); windows(mb, -13, 13, 0.05, 1.5, 3.0, 4.3, 1.5, 0); }
    frame(-566, 542); house(mb, -13, 13, -5, 5, 4.2, K(0.62, 0.34, 0.26), K(0.56, 0.24, 0.17), GABLE_U, 2.6); frame(-551, 553); house(mb, -8, 6, -5, 4, 3.8, W, K(0.66, 0.70, 0.72), GABLE_U, 1.8);
    frame(-489, 568); take(-499, -479, 558, 578); { deck(mb, 0, 0, 8.4, 0.5, K(0.42, 0.40, 0.34), GREEN, YELLOW); const int n = FINE() ? 18 : 8; for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n, b = 2 * PI * (k + 1) / n; auto R = [&](double q, double r, double y) { return P(r * m_cos(q), r * m_sin(q), y + 0.55 * m_sin(3 * q)); }; const V3 o = H(m_cos((a + b) / 2), m_sin((a + b) / 2)); const Col g = on(K(0.28, 0.52, 0.26), GLOW_), g2 = scale(g, k % 2 ? 0.82 : 1.0); face(mb, R(a, 7.6, 1.2), R(b, 7.6, 1.2), R(b, 7.2, 2.6), R(a, 7.2, 2.6), g2, o, 2); face(mb, R(a, 7.2, 2.6), R(b, 7.2, 2.6), R(b, 5.6, 2.6), R(a, 5.6, 2.6), g2, UP, 2); face(mb, R(a, 5.6, 2.6), R(b, 5.6, 2.6), R(b, 5.2, 1.2), R(a, 5.2, 1.2), g2, o * -1.0, 2); } drum(mb, 0, 0, 1.4, 1.2, 0.5, 3.2, 8, on(YELLOW, GLOW_), 0, 2); globe(mb, P(0, 0, 3.6), 0.4); }
    frame(-457, 582); house(mb, -13, 13, -11, -1.0, 4.6, K(0.62, 0.58, 0.50), GREYROOF, GABLE_U, 1.6); { static const Col BC[6] = {rgb(0.88, 0.68, 0.22), rgb(0.24, 0.40, 0.64), rgb(0.76, 0.24, 0.18), rgb(0.88, 0.84, 0.70), rgb(0.30, 0.52, 0.36), rgb(0.80, 0.46, 0.20)}; for (int k = 0; k < 6; k++) { const double u = -11.6 + k * 4.64; box(mb, u - 2.1, u + 2.1, -0.3, -0.1, 2.1, 5.6, on(BC[k], GLOW_), WHITE, true); plate(mb, u - 1.8, u + 1.8, -0.06, 2.4, 5.3, on(scale(BC[k], 0.86), GLOW_), 2); if (FINE()) { const Col ink = on(K(0.16, 0.12, 0.12), GLOW_); plate(mb, u - 0.32, u + 0.32, -0.03, 2.9, 4.1, on(BC[(k + 2) % 6], GLOW_), 2); plate(mb, u - 0.22, u + 0.22, -0.03, 4.15, 4.65, on(K(0.90, 0.70, 0.56), GLOW_), 2); plate(mb, u - 1.0, u - 0.36, -0.03, 3.4 + 0.3 * (k % 2), 3.65 + 0.3 * (k % 2), on(K(0.90, 0.70, 0.56), GLOW_), 2); plate(mb, u + 0.36, u + 1.0, -0.03, 3.7 - 0.3 * (k % 2), 3.95 - 0.3 * (k % 2), on(K(0.90, 0.70, 0.56), GLOW_), 2); plate(mb, u - 0.3, u - 0.04, -0.03, 2.4, 2.9, ink, 2); plate(mb, u + 0.04, u + 0.3, -0.03, 2.4, 2.9, ink, 2); } } sign(mb, 0, 0.0, 5.8, 15, 1.3, K(0.70, 0.16, 0.12), YELLOW, "PALACE OF WONDERS", 0.82, 0.15, on(K(0.98, 0.88, 0.50), GLOW_)); box(mb, -9, 9, -0.05, 1.8, -0.2, 0.9, on(K(0.24, 0.32, 0.56), GLOW_), K(0.50, 0.42, 0.30)); for (int k = 0; k < 2; k++) ticket(mb, -10.7 + k * 21.4, 1.4, BLUE, K(0.86, 0.66, 0.18)); }
    { static const char* N[9] = {"HOT DOGS", "RING TOSS", "POP CORN", "DARTS", "FROZEN CUSTARD", "FISH POND", "BASEBALLS", "PHOTOS", "ROOT BEER"}; static const Col A_[4] = {rgb(0.80, 0.20, 0.15), rgb(0.22, 0.36, 0.68), rgb(0.24, 0.50, 0.32), rgb(0.88, 0.62, 0.16)}; double x = -395.5; for (int k = 0; k < 7; k++) { const double w = k == 4 ? 7.6 : 5.6; frame(x + w / 2, 577.5); booth(mb, -w / 2, w / 2, 6.0, 3.0, on(k % 2 ? CREAM : W, GLOW_), A_[k % 4], A_[(k + 1) % 4], N[k], A_[(k + 2) % 4]); x += w + 0.35; } }
    frame(-589, 583.5); house(mb, -8, 8, -7, 0, 3.4, W, GREYROOF, GABLE_U, 1.4); { windows(mb, -7, 7, 0.05, 1.6, 2.6, 3.2, 1.2, 0); sign(mb, 0, 0.12, 3.0, 4.4, 0.8, K(0.20, 0.34, 0.28), WHITE, "REST ROOMS", 0.42, 0.08, on(WHITE, GLOW_)); }
    { static const char* N[3] = {"LEMONADE", "TAFFY APPLES", "SNOW CONES"}; for (int k = 0; k < 3; k++) { frame(-574.5 + k * 6.0, 584); booth(mb, -2.8, 2.8, 5, 3.0, on(CREAM, GLOW_), k == 1 ? BLUE : k ? GREEN : RED, k == 1 ? RED : BLUE, N[k], k == 1 ? K(0.62, 0.16, 0.14) : K(0.18, 0.32, 0.56)); } }
    kiosk(mb, -541, 603.5, 180, "COTTON CANDY", RED, K(0.62, 0.15, 0.13)); kiosk(mb, -499, 603, 180, "CRACKER JACK", BLUE, K(0.20, 0.32, 0.60)); kiosk(mb, -453, 598.8, 180, "ICE CREAM", K(0.90, 0.66, 0.70), K(0.60, 0.24, 0.32)); kiosk(mb, -299, 606, 20, "SOUVENIRS", K(0.90, 0.72, 0.16), K(0.24, 0.42, 0.30)); kiosk(mb, -716, 604, 90, "CORN POPS", GREEN, K(0.22, 0.42, 0.28));
    // the arcade: a stepped front in stripes, its name down a pylon (a slide)
    frame(-333, 583.4); house(mb, -7, 7, -37, -1.4, 5.0, K(0.46, 0.42, 0.44), K(0.52, 0.30, 0.22), BARREL_V, 2.2); { static const Col SC[4] = {rgb(0.44, 0.16, 0.34), rgb(0.86, 0.80, 0.52), rgb(0.18, 0.30, 0.44), rgb(0.86, 0.80, 0.52)}; const int n = 16; for (int k = 0; k < n; k++) { const double a = -7.6 + 15.2 * k / n, b = -7.6 + 15.2 * (k + 1) / n; const double hh = 4.6 + (k < 2 ? 0 : k < 4 ? 0.7 : k < 6 ? 1.4 : k < 11 ? 2.4 : k < 14 ? 1.8 : 1.0); box(mb, a, b, -1.2, 0, 3.0, hh, on(SC[k % 4], GLOW_), SC[k % 4], true); } box(mb, -3.6, -1.9, -0.3, 0.9, 3.0, 9.6, on(K(0.90, 0.86, 0.74), GLOW_), WHITE, true); static const char* T = "ARCADE"; char q[2] = {0, 0}; for (int k = 0; k < 6; k++) { q[0] = T[k]; word(mb, P(-2.75, 0.94, 8.5 - k * 1.02), E, S, q, 0.78, 0.17, on(K(0.78, 0.16, 0.18), 0), 2); } plate(mb, -7.4, 7.4, -1.36, 0, 3.0, on(K(0.26, 0.22, 0.20), GLOW_), 2); strip(mb, P(-7.6, 0.05, 2.98), P(7.6, 0.05, 2.98), 0.12, S, rgb(0.96, 0.96, 0.98, 0), 1); for (int k = 0; k < 4; k++) box(mb, -7.5 + k * 4.9, -7.1 + k * 4.9, -0.5, -0.1, -0.2, 3.0, on(K(0.62, 0.14, 0.12), GLOW_), RED); { const V3 f = P(0, 5, 0) - C0; pool(mb, f.x - 495, f.z + 650, 10, 0.4); } }
    // south of the midway: the Dodgem's hall, the long brown roof beside it, the house at the gate's corner, Spooktown, the washrooms
    frame(-399, 611.5); house(mb, -18, 18, -8.5, 8.5, 4.6, K(0.72, 0.66, 0.56), K(0.74, 0.62, 0.52), BARREL_U, 3.4); { frame(-399, 602.9, 180); for (int k = 0; k < 6; k++) plate(mb, -17 + k * 5.7, -12.4 + k * 5.7, 0.05, 0.9, 3.4, on(K(0.34, 0.30, 0.26), GLOW_), 2); sign(mb, 0, 0.2, 3.9, 13, 1.6, K(0.20, 0.30, 0.60), WHITE, "DODGEM", 1.1, 0.22, on(K(0.98, 0.86, 0.36), GLOW_), 4); }
    frame(-429.5, 612); house(mb, -10.5, 10.5, -10, 10, 4.2, K(0.60, 0.54, 0.46), K(0.40, 0.30, 0.25), GABLE_U, 2.6);
    frame(-260, 658.6, 34.7); house(mb, -28, 28, -4.6, 4.6, 4.2, W, TAR, BARREL_U, 2.0); { frame(-260, 658.6, 214.7); windows(mb, -27, 27, 4.64, 1.6, 2.9, 4.0, 1.6, 0); }
    frame(-282.5, 724.5); house(mb, -6.5, 6.5, -23, 23, 4.4, W, GREYROOF); { frame(-289, 724.5, -90); for (int k = 0; k < 7; k++) { const double u = -21 + k * 7.0; plate(mb, u - 1.6, u + 1.6, 0.05, 0.4, 3.2, on(k % 2 ? K(0.16, 0.16, 0.26) : K(0.36, 0.52, 0.30), GLOW_), 2); if (FINE()) { for (int j = 0; j < 6; j++) { const double a = PI * j / 6, b = PI * (j + 1) / 6; tri(mb, P(u, 0.08, 1.8), P(u + 0.75 * m_cos(a), 0.08, 1.9 + 0.95 * m_sin(a)), P(u + 0.75 * m_cos(b), 0.08, 1.9 + 0.95 * m_sin(b)), on(K(0.92, 0.92, 0.88), GLOW_), S, 2); } plate(mb, u - 0.75, u + 0.75, 0.08, 1.0, 1.9, on(K(0.92, 0.92, 0.88), GLOW_), 2); for (int e = -1; e <= 1; e += 2) plate(mb, u + e * 0.3 - 0.12, u + e * 0.3 + 0.12, 0.11, 2.05, 2.4, on(K(0.08, 0.08, 0.10), GLOW_)); } } sign(mb, 0, 0.22, 4.4, 15, 1.7, K(0.14, 0.14, 0.24), K(0.50, 0.70, 0.36), "SPOOKTOWN", 1.15, 0.22, on(K(0.62, 0.92, 0.46), GLOW_)); }
    frame(-284, 768, 0); house(mb, -4, 4, -3, 3, 3.0, W, GREYROOF); frame(-286, 782, 8); house(mb, -6, 6, -4.5, 4.5, 3.6, W, TAR, BARREL_U, 1.8);
    // between the Greyhound and the tower: two long sheds with barrel roofs; the penny arcade; the black shed inside the Bobs' south turn; the house in the groves' corner
    frame(-407, 758.5); house(mb, -7, 7, -13.5, 13.5, 4.0, W, K(0.22, 0.22, 0.24), BARREL_V, 2.4); frame(-491, 803, 0); house(mb, -9, 9, -11, 11, 4.4, K(0.70, 0.60, 0.42), K(0.42, 0.18, 0.13), GABLE_V, 3.4); { frame(-482, 803, 90); plate(mb, -9.5, 9.5, 0.05, 0.6, 3.2, on(K(0.40, 0.32, 0.22), GLOW_), 2); sign(mb, 0, 0.2, 3.5, 13, 1.3, K(0.66, 0.16, 0.12), YELLOW, "PENNY ARCADE", 0.82, 0.16, BULB); }
    frame(-531, 806, 12); house(mb, -9, 9, -5, 5, 3.6, K(0.40, 0.36, 0.32), K(0.20, 0.20, 0.22), GABLE_U, 2.0); frame(-559, 676); house(mb, -7, 7, -8, 8, 4.6, W, K(0.70, 0.26, 0.16), GABLE_U, 2.8); frame(-552, 706); house(mb, -6, 6, -3.5, 3.5, 4.2, W, K(0.72, 0.28, 0.18), GABLE_U, 2.2);
    frame(-565.5, 851, 0); house(mb, -10, 10, -9, 9, 4.6, K(0.72, 0.70, 0.64), K(0.46, 0.19, 0.14), BARREL_V, 3.0);
    // the band stand at the picnic ground's edge: a shell open to the west
    frame(-541, 650, 180); take(-549, -533, 642, 658); { const int a = FINE() ? 8 : 4, b = FINE() ? 4 : 2; const Col sh = on(K(0.88, 0.86, 0.78), GLOW_); for (int i = 0; i < a; i++) for (int j = 0; j < b; j++) { auto Q = [&](int p, int q) { const double t = PI * p / a - PI / 2, f = PI / 2 * q / b; return P(-6.4 * m_cos(t) * m_cos(f) + 1.0, 6.4 * m_sin(t) * m_cos(f), 1.0 + 6.4 * m_sin(f)); }; face(mb, Q(i, j), Q(i + 1, j), Q(i + 1, j + 1), Q(i, j + 1), sh, P(1, 0, 1) - (Q(i, j) + Q(i + 1, j + 1)) * 0.5, 2); } box(mb, -5.4, 4.6, -6.4, 6.4, -0.2, 1.0, on(K(0.52, 0.50, 0.44), GLOW_), K(0.48, 0.42, 0.32)); }
    // the park's office, a white frame house of two storeys by the way to the small grove; the shed and the garage by the lots
    frame(-522, 503.5, 0); house(mb, -7.5, 7.5, -17, 17, 6.6, W, K(0.62, 0.62, 0.60), HIP, 3.4, 0.7); { frame(-514.5, 503.5, 90); for (int f = 0; f < 2; f++) windows(mb, -16, 16, 0.05, 1.1 + f * 3.1, 2.7 + f * 3.1, 3.6, 1.2, f ? 140 : 60); frame(-529.5, 503.5, -90); for (int f = 0; f < 2; f++) windows(mb, -16, 16, 0.05, 1.1 + f * 3.1, 2.7 + f * 3.1, 3.6, 1.2, f ? 150 : 70); frame(-522, 520.5); for (int f = 0; f < 2; f++) windows(mb, -7, 7, 0.05, 1.1 + f * 3.1, 2.7 + f * 3.1, 3.4, 1.2, 80); }
    frame(-446, 460, 0); house(mb, -15.5, 15.5, -8, 8, 3.6, K(0.62, 0.62, 0.60), K(0.50, 0.50, 0.50), BARREL_U, 2.0); frame(-251, 497); house(mb, -12, 10, -34, 34, 5.2, K(0.60, 0.44, 0.34), TAR);
    // the roller rink on Belmont Avenue: a great shed of blue-green sheet metal, its front stepped, a tall sign with a round one under it (slides of 1967; it was new after the war)
    frame(-507, 870); { const Col T = K(0.30, 0.50, 0.50), T2 = K(0.26, 0.44, 0.45); house(mb, -20, 51, -21, 19.5, 6.4, T, K(0.40, 0.42, 0.42), BARREL_U, 3.2, 0.3); house(mb, -51, -20, -19, 19.5, 4.6, T2, GREYROOF); static const double X[6] = {-52, -20, -2, 16, 44, 52}, HH[5] = {5.2, 7.0, 8.8, 10.6, 8.8}; for (int k = 0; k < 5; k++) { box(mb, X[k], X[k + 1], 19.5, 20.1, -0.2, HH[k], T, K(0.40, 0.40, 0.38)); }
      { windows(mb, -50, -21, 20.14, 2.0, 3.3, 3.6, 2.2, 0); windows(mb, -18, 15, 20.14, 2.2, 3.4, 6.0, 1.6, 0); box(mb, 23, 39, 20.1, 22.8, 3.2, 3.9, on(K(0.52, 0.44, 0.40), GLOW_), GREYROOF, true); plate(mb, 25, 37, 20.16, 0, 2.8, on(K(0.44, 0.32, 0.20), GLOW_), 2); lights(mb, P(23, 22.84, 3.55), P(39, 22.84, 3.55), 0.5, S); for (int k = 0; k < 5; k++) box(mb, 25.2 + k * 2.9, 25.4 + k * 2.9, 20.1, 20.3, 0, 2.8, on(K(0.34, 0.16, 0.12), GLOW_), RED);
          box(mb, 30.2, 31.8, 20.1, 20.8, 6.4, 17.0, on(K(0.20, 0.17, 0.32), GLOW_), K(0.70, 0.66, 0.50), true); static const char* N = "RIVERVIEW"; char q[2] = {0, 0}; for (int f = 0; f < 2; f++) for (int k = 0; k < 9; k++) { q[0] = N[k]; if (f) continue; word(mb, P(31, 20.86, 16.0 - k * 0.96), E, S, q, 0.74, 0.17, on(K(0.92, 0.94, 0.90), 0), 2); } for (int e = -1; e <= 1; e += 2) lights(mb, P(31 + e * 0.78, 20.84, 6.5), P(31 + e * 0.78, 20.84, 16.9), 0.45, S); const int m = FINE() ? 20 : 8; for (int k = 0; k < m; k++) { const double a = 2 * PI * k / m, b = 2 * PI * (k + 1) / m; tri(mb, P(31, 21.0, 5.4), P(31 + 2.1 * m_cos(a), 21.0, 5.4 + 2.1 * m_sin(a)), P(31 + 2.1 * m_cos(b), 21.0, 5.4 + 2.1 * m_sin(b)), on(K(0.18, 0.18, 0.42), GLOW_), S, 2); face(mb, P(31 + 2.1 * m_cos(a), 21.0, 5.4 + 2.1 * m_sin(a)), P(31 + 2.1 * m_cos(b), 21.0, 5.4 + 2.1 * m_sin(b)), P(31 + 2.1 * m_cos(b), 20.2, 5.4 + 2.1 * m_sin(b)), P(31 + 2.1 * m_cos(a), 20.2, 5.4 + 2.1 * m_sin(a)), on(K(0.60, 0.58, 0.46), GLOW_), H(m_cos(a), 0) + UP * m_sin(a), 2); lights(mb, P(31 + 2.0 * m_cos(a), 21.03, 5.4 + 2.0 * m_sin(a)), P(31 + 2.0 * m_cos(b), 21.03, 5.4 + 2.0 * m_sin(b)), 9, S); } word(mb, P(31, 21.06, 5.95), E, S, "ROLLER", 0.62, 0.12, BULB); word(mb, P(31, 21.06, 4.6), E, S, "RINK", 0.95, 0.19, NEON_R, 1, 3); } }
}
// The lagoon with its low wall, and the miniature railroad about it: a third of a mile, its engine and five cars standing by the midway end [the 1950 map; the course ESTIMATED]
const P2 RAILS[] = {{-318, 684}, {-317, 748}, {-322, 756.5f}, {-332, 759}, {-352, 758.5f}, {-359, 751}, {-361, 725}, {-362, 700}, {-366, 681}, {-375, 668}, {-376.5f, 645}, {-372, 633}, {-362, 629}, {-353, 635}, {-347, 650}, {-339, 667}, {-327, 675}, {-318, 684}};
void lagoon(MeshBuilder& mb) {
    face(mb, G(-350, 689, 0.30), G(-326, 689, 0.30), G(-326, 744, 0.30), G(-350, 744, 0.30), WATER, UP); take(-353, -323, 686, 747); const Col cc = K(0.60, 0.59, 0.53); frame(-338, 716.5);
    box(mb, -12.4, 12.4, -27.9, -27.5, -0.2, 0.55, cc, cc); box(mb, -12.4, 12.4, 27.5, 27.9, -0.2, 0.55, cc, cc); box(mb, -12.4, -12, -27.5, 27.5, -0.2, 0.55, cc, cc); box(mb, 12, 12.4, -27.5, 27.5, -0.2, 0.55, cc, cc);
    P2 rr[70]; int nr = 0; { const P2 m = {(RAILS[0].x + RAILS[1].x) / 2, (RAILS[0].z + RAILS[1].z) / 2}; rr[nr++] = m;      // its corners rounded, for right beside it: from the middle of the train's straight round to it again
        for (int j = 1; j <= 17; j++) { const P2 p = RAILS[j - 1], q = RAILS[j % 17], r = RAILS[j % 17 + 1]; const double la = m_sqrt((p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z)), lb = m_sqrt((r.x - q.x) * (r.x - q.x) + (r.z - q.z) * (r.z - q.z)), d = m_min(la, lb) * 0.45;
            for (int k = 0; k < 4; k++) { const double f = k / 3.0, g = 1 - f; rr[nr++] = P2{q.x + (p.x - q.x) * d / la * g * g + (r.x - q.x) * d / lb * f * f, q.z + (p.z - q.z) * d / la * g * g + (r.z - q.z) * d / lb * f * f}; } }
        rr[nr++] = m; }
    const Col bed = K(0.48, 0.45, 0.40); if (FINE()) path(mb, rr, nr, 2.6, bed, 1); else path(mb, RAILS, 18, 2.6, bed, 1);
    for (int i = 0; i < 17; i++) { const double dx = RAILS[i + 1].x - RAILS[i].x, dz = RAILS[i + 1].z - RAILS[i].z; const int m = (int)(m_sqrt(dx * dx + dz * dz) / 3) + 1; for (int k = 0; k <= m; k++) { const double x = RAILS[i].x + dx * k / m, z = RAILS[i].z + dz * k / m; take(x - 1.6, x + 1.6, z - 1.6, z + 1.6); } }
    if (!FINE()) return; for (int i = 0; i + 1 < nr; i++) { const V3 a = G(rr[i].x, rr[i].z, 0.16), b = G(rr[i + 1].x, rr[i + 1].z, 0.16), s = cross(normalize(b - a), UP) * 0.24; for (int e = -1; e <= 1; e += 2) strip(mb, a + s * (double)e, b + s * (double)e, 0.07, UP, K(0.40, 0.38, 0.36)); }
    // the train on its straight by the lagoon's east side
    frame(-317.6, 716, 90.9); const Col bk = K(0.13, 0.13, 0.15), rd = K(0.74, 0.18, 0.13); for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8, b = 2 * PI * (k + 1) / 8; const V3 o = S * m_cos((a + b) / 2) + UP * m_sin((a + b) / 2); face(mb, P(5.2, 0.36 * m_cos(a), 0.92 + 0.36 * m_sin(a)), P(5.2, 0.36 * m_cos(b), 0.92 + 0.36 * m_sin(b)), P(7.3, 0.36 * m_cos(b), 0.92 + 0.36 * m_sin(b)), P(7.3, 0.36 * m_cos(a), 0.92 + 0.36 * m_sin(a)), bk, o); tri(mb, P(7.3, 0, 0.92), P(7.3, 0.36 * m_cos(a), 0.92 + 0.36 * m_sin(a)), P(7.3, 0.36 * m_cos(b), 0.92 + 0.36 * m_sin(b)), rd, E); }
    drum(mb, 6.9, 0, 0.13, 0.18, 1.2, 1.75, 6, bk); drum(mb, 6.1, 0, 0.16, 0.12, 1.2, 1.5, 6, K(0.80, 0.64, 0.28)); box(mb, 4.4, 5.3, -0.45, 0.45, 0.25, 1.75, rd, bk); box(mb, 5.2, 7.5, -0.42, 0.42, 0.22, 0.46, bk, bk); box(mb, 2.9, 4.2, -0.42, 0.42, 0.3, 1.0, rd, bk); for (int k = 0; k < 5; k++) { const double u = 0.8 - k * 2.6; box(mb, u - 1.15, u + 1.15, -0.45, 0.45, 0.3, 0.72, k % 2 ? K(0.88, 0.72, 0.20) : K(0.24, 0.42, 0.66), K(0.30, 0.26, 0.22)); for (int q = 0; q < 3; q++) box(mb, u - 0.95 + q * 0.75, u - 0.85 + q * 0.75, -0.42, 0.42, 0.72, 1.1, rd, rd); }
}
// Lane Technical High School (1934), plain: its brick ranges about two courts, its clock tower and its power house's stack [the outline from the photograph of 1938-39 and the lidar
// surface of 2022: roofs 17.7 to 21 m, the clock tower 33 m, the stack 46 m]; the bleachers by the running track
const int SCHOOL_N = 11; const double SCHOOL_X = -430, SCHOOL_Z = 243;
struct Range { double u0, u1, v0, v1, h; };          // west, east, north, south, roof, from the middle of the first court
Range school_range(int k) {                          // (each a hair inside the last, so that no two of their walls lie in one plane)
    static const double R[SCHOOL_N][5] = {{-82, -56, -86, -29, 19.2}, {56, 85, -86, -36, 19.2}, {-56, 56, -54, -39, 18.4}, {-13, 13, -60, -39, 21.6}, {-52, -37, -39, 0, 17.8}, {36, 51, -39, 0, 17.8}, {-56, 59, 0, 19, 19.4}, {-56, -37, 19, 79, 18.4}, {40, 59, 19, 79, 18.4}, {-82, -56, 55, 79, 17.8}, {59, 87, 55, 79, 17.8}};
    return {R[k][0] + k * 0.013, R[k][1] - k * 0.013, R[k][2] + k * 0.011, R[k][3] - k * 0.011, R[k][4]};
}
double school_front(const Range& r, int f) {         // the frame of one of its fronts, 0 south, 1 east, 2 north, 3 west; how long it is
    static const double DG[4] = {0, 90, 180, 270}; frame(SCHOOL_X + (f == 1 ? r.u1 : f == 3 ? r.u0 : (r.u0 + r.u1) / 2), SCHOOL_Z + (f == 0 ? r.v1 : f == 2 ? r.v0 : (r.v0 + r.v1) / 2), DG[f]); return f % 2 ? r.v1 - r.v0 : r.u1 - r.u0;
}
// Its rooms after dark (the owner, 31 December 2026: "the big building of the riverview park model doesnt have lights and its smoke stack doesnt smoke"): it kept evening classes, so a good third of them are lit,
// each from its own time in the evening [ASSUMED]; two windows to a room, from far off as one, the same rooms as from near. What another range stands before is left out.
void school_rooms(MeshBuilder& mb) {
    frame(SCHOOL_X, SCHOOL_Z); const V3 o = P(0, 0, 0);
    for (int k = 0; k < SCHOOL_N; k++) { const Range r = school_range(k); for (int f = 0; f < 4; f++) { const double w = school_front(r, f); const int n = (int)(w / 4.2); if (w < 6) continue;
        for (int m = 0; m < n; m += 2) { const double at = w * ((m + m_min(1.0, (n - m) / 2.0)) / n - 0.5); const V3 q = P(at, 0.8, 0) - o; bool hid = false; for (int j = 0; j < SCHOOL_N && !hid; j++) { const Range t = school_range(j); hid = j != k && q.x > t.u0 && q.x < t.u1 && q.z > t.v0 && q.z < t.v1; } if (hid) continue;
            for (int l = 0; l < 4; l++) { const int id = (k * 4 + f) * 16 + m / 2; if (hash2(id * 7 + 3, l * 31 + 5) > 0.36) continue; const double t = hash2(id * 3 + 1, l * 17 + 2), y = 1.6 + l * 4.1; Col c = scale(K(0.19, 0.17, 0.14), 0.75 + 0.5 * t); c.a = (u8)((0.06 + 0.7 * t) * 255);
                const auto lit = [&](double a, double b, double v) { plate(mb, m_max(a, -w / 2 + 1.2), m_min(b, w / 2 - 1.2), v, y, y + 2.4, c); };
                if (FAR_()) lit(w * ((double)m / n - 0.5) + 0.75, w * (m_min(m + 2.0, n) / n - 0.5) - 0.75, 0.5);
                else for (int e = m; e < m + 2 && e < n; e++) lit(w * ((double)e / n - 0.5) + 0.75, w * ((e + 1.0) / n - 0.5) - 0.75, 0.08); } } } }
    frame(SCHOOL_X, SCHOOL_Z);
}
void school_smoke() { frame(SCHOOL_X, SCHOOL_Z); smoke_from(P(0.5, 83, 46), 1.4, SMOKE_POWER); }
void school(MeshBuilder& mb) {
    frame(SCHOOL_X, SCHOOL_Z); const Col b = K(0.50, 0.28, 0.20), rf = K(0.50, 0.49, 0.46), lime = K(0.74, 0.70, 0.60);
    for (int k = 0; k < SCHOOL_N; k++) { const Range r = school_range(k); const double u0 = r.u0, u1 = r.u1, v0 = r.v0, v1 = r.v1, h = r.h; box(mb, u0, u1, v0, v1, -0.3, h, b, rf); box(mb, u0 - 0.12, u1 + 0.12, v0 - 0.12, v1 + 0.12, h - 1.5, h - 1.1, lime, lime, true);
        for (int f = 0; f < 4; f++) { const double w = school_front(r, f); if (w < 6) continue;
            const int fl = 4; for (int q = 0; q < fl; q++) { const double y0 = 1.6 + q * 4.1; plate(mb, -w / 2 + 1.2, w / 2 - 1.2, 0.06, y0, y0 + 2.4, on(K(0.17, 0.18, 0.19), 255)); } if (FINE()) { const int n = (int)(w / 4.2); for (int q = 1; q < n; q++) { const double u = -w / 2 + w * q / n; plate(mb, u - 0.75, u + 0.75, 0.10, 1.2, 17.0 < h - 1.6 ? 17.0 : h - 1.6, b); } } }
        frame(SCHOOL_X, SCHOOL_Z); }
    school_rooms(mb);
    box(mb, 59.5, 66.5, 8, 15, -0.3, 29.5, b, rf); box(mb, 60.5, 65.5, 9, 14, 29.5, 32.6, lime, lime); face(mb, P(60.2, 8.7, 32.6), P(65.8, 8.7, 32.6), P(63, 11.5, 36.0), P(63, 11.5, 36.0), K(0.34, 0.44, 0.40), UP - S); tri(mb, P(60.2, 14.3, 32.6), P(65.8, 14.3, 32.6), P(63, 11.5, 36), K(0.34, 0.44, 0.40), UP + S); tri(mb, P(60.2, 8.7, 32.6), P(60.2, 14.3, 32.6), P(63, 11.5, 36), K(0.36, 0.46, 0.42), UP - E); tri(mb, P(65.8, 8.7, 32.6), P(65.8, 14.3, 32.6), P(63, 11.5, 36), K(0.36, 0.46, 0.42), UP + E);
    for (int f = 0; f < 4; f++) { static const double DG[4] = {0, 90, 180, 270}; const double x = -430 + 63 + (f == 1 ? 3.5 : f == 3 ? -3.5 : 0), z = 243 + 11.5 + (f == 0 ? 3.5 : f == 2 ? -3.5 : 0); frame(x, z, DG[f]); const int n = FINE() ? 14 : 8; for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n, c = 2 * PI * (k + 1) / n; tri(mb, P(0, 0.08, 26.6), P(1.5 * m_cos(a), 0.08, 26.6 + 1.5 * m_sin(a)), P(1.5 * m_cos(c), 0.08, 26.6 + 1.5 * m_sin(c)), on(K(0.90, 0.88, 0.78), GLOW_), S, 2); } strip(mb, P(0, 0.12, 26.6), P(0.05, 0.12, 27.7), 0.16, S, IRON); strip(mb, P(0, 0.12, 26.6), P(-0.75, 0.12, 26.3), 0.18, S, IRON); }
    frame(-430, 243); box(mb, -20, 22, 63, 95, -0.3, 9.5, b, rf); drum(mb, 0.5, 83, 2.1, 1.5, 9.4, 46, FINE() ? 12 : 7, K(0.60, 0.42, 0.32)); { disc(mb, 0.5, 83, 0, 1.5, 46, 7, DARK);
        box(mb, -20.12, 22.12, 62.88, 95.12, 8.1, 8.5, lime, lime, true); const Col gl = K(0.17, 0.18, 0.19); windows(mb, -20, 22, 95.06, 1.8, 6.8, 5.2, 2.8, 12, gl); frame(-430 + 22, 243 + 79, 90); windows(mb, -16, 16, 0.06, 1.8, 6.8, 5.2, 2.8, 12, gl); frame(-430 - 20, 243 + 79, -90); windows(mb, -16, 16, 0.06, 1.8, 6.8, 5.2, 2.8, 12, gl); frame(-430, 243); }
    for (int e = 0; e < 2; e++) { frame(e ? -540.5 : -617.5, 265, e ? 90 : -90); for (int q = 0; q < 5; q++) { face(mb, P(-38, -q * 0.75, 0.5 + q * 0.42), P(38, -q * 0.75, 0.5 + q * 0.42), P(38, -q * 0.75 - 0.45, 0.5 + q * 0.42), P(-38, -q * 0.75 - 0.45, 0.5 + q * 0.42), K(0.58, 0.52, 0.42), UP); if (FINE()) for (int k = 0; k < 9; k++) strip(mb, P(-37 + k * 9.25, -q * 0.75 - 0.2, 0), P(-37 + k * 9.25, -q * 0.75 - 0.2, 0.5 + q * 0.42), 0.12, S, K(0.40, 0.36, 0.30)); } }
}
void planting(MeshBuilder& mb, int k) {      // (in three goes: a tree looks at every one planted before it)
    // the groves: as the air photographs show them, thick between the river road and the school's field, about the small grove, and in the park's own middle
    if (k == 0) { grove(mb, -790, -632, 296, 496, 140, 11, 11, 16, 9.0, 0.85); return; }
    if (k == 1) { grove(mb, -606, -526, 426, 550, 34, 23, 10, 15, 9, 0.6); grove(mb, -692, -558, 508, 572, 36, 31, 10, 15, 9, 0.7); grove(mb, -515, -480, 604, 668, 16, 41, 11, 16, 8.5, 0.5); grove(mb, -468, -395, 622, 656, 28, 43, 11, 16, 8.0, 0.7);
    grove(mb, -650, -532, 638, 700, 36, 53, 11, 16, 9.0, 0.5); grove(mb, -372, -322, 605, 684, 22, 61, 9, 14, 7.5, 0.5); grove(mb, -325, -303, 684, 758, 16, 67, 8, 11, 6.5, 0.2); grove(mb, -378, -353, 684, 750, 12, 71, 8, 11, 6.5, 0.2); return; }
    grove(mb, -520, -478, 694, 834, 16, 79, 9, 14, 8.5, 0.2); grove(mb, -600, -536, 716, 830, 9, 83, 8, 12, 9, 0.2); grove(mb, -790, -735, 520, 610, 8, 89, 9, 13, 8, 0.2); grove(mb, -660, -560, 800, 880, 8, 97, 9, 13, 8, 0.2); grove(mb, -455, -345, 482, 556, 7, 101, 8, 12, 10, 0.2); grove(mb, -300, -232, 500, 640, 6, 103, 8, 11, 9, 0.2); grove(mb, -420, -395, 700, 830, 8, 107, 8, 12, 8, 0.2); grove(mb, -522, -340, 116, 148, 10, 109, 8, 11, 12, 0); grove(mb, -336, -244, 150, 420, 9, 113, 8, 12, 16, 0);
    for (int i = 0; i < 40; i++) { table(mb, -640 + 100 * hash2(i, 201), 642 + 46 * hash2(i, 202), 180 * hash2(i, 203)); table(mb, -770 + 130 * hash2(i, 211), 310 + 180 * hash2(i, 212), 180 * hash2(i, 213)); }
}
void walks(MeshBuilder& mb) {
    // the lamps, along the midway first
    static const double M[17][3] = {{-706, 601.5, 90}, {-684, 602.5, 90}, {-660, 602.5, 90}, {-636, 602.5, 90}, {-612, 602.5, 90}, {-588, 601.5, 90}, {-566, 600.5, 90}, {-545, 600, 90}, {-524, 599.8, 90}, {-502, 599.6, 90}, {-486, 588.5, 90}, {-464, 597.5, 90}, {-443, 595, 90}, {-421, 593.8, 90}, {-396, 593, 90}, {-374, 592.6, 90}, {-352, 593.4, 90}}; for (int k = 0; k < 17; k++) dish(mb, M[k][0], M[k][1], M[k][2]);
    static const double Q[28][3] = {{-322, 596, 60}, {-296, 594, 20}, {-270, 595, 0}, {-250, 600, -20}, {-272, 638, 160}, {-250, 634, 180}, {-292, 646, 170}, {-303.5, 672, 0}, {-303.5, 700, 0}, {-302, 732, 0}, {-304, 760, 0}, {-352, 770.5, 90}, {-376, 764, 120}, {-378.5, 720, 0}, {-380.5, 690, 0}, {-392, 673, 45}, {-424, 665, 90}, {-466.5, 622, 0}, {-482, 640, 0}, {-479.5, 720, 0}, {-478, 748, 0}, {-476, 792, 0}, {-514, 612, 0}, {-512.5, 660, 0}, {-512, 720, 0}, {-650.5, 748, 150}, {-672, 712, 150}, {-694, 666, 150}}; for (int k = 0; k < 28; k++) dish(mb, Q[k][0], Q[k][1], Q[k][2]);
    for (int k = 0; k < 14; k++) { const double x = -694 + k * 24.5; bench(mb, x, 602.4 - m_max(0.0, (x + 560) * 0.035), 180); } for (int k = 0; k < 8; k++) { const double a = 2 * PI * (k + 0.5) / 8; bench(mb, -266 + 12.6 * m_cos(a), 618 + 12.6 * m_sin(a), 90 - 45.0 * (k + 0.5)); } for (int k = 0; k < 6; k++) { bench(mb, -304.2, 684 + k * 14, 90); bench(mb, -483 + 0.6 * k, 612 + k * 9, 90); bench(mb, -604 + k * 9, 639.4, 0); }
    // the lots' cars, those along Western Avenue; the board fences by the streets
    for (int r = 0; r < 9; r++) { const double z = 706 + r * 20.5; const double x0 = z < 800 ? -270 : -296 + (z - 800) * 0.1; const int n = (int)((-240 - x0) / 2.9); cars(mb, x0, z, 2.9, 0, n, 0, 1, 0.52, 301 + r); cars(mb, x0, z + 5.6, 2.9, 0, n, 0, -1, 0.44, 331 + r); }
    for (int r = 0; r < 2; r++) { cars(mb, -398, 846 + r * 20, 2.9, 0, 32, 0, 1, 0.36, 361 + r); cars(mb, -398, 851.6 + r * 20, 2.9, 0, 32, 0, -1, 0.30, 371 + r); } for (int r = 0; r < 3; r++) { cars(mb, -458 + r * 10, 476 + r * 19 - 4, 2.9, 0, 34 - r * 3, 0, 1, 0.45, 381 + r); cars(mb, -458 + r * 10, 481.6 + r * 19 - 4, 2.9, 0, 34 - r * 3, 0, -1, 0.40, 391 + r); }
    if (FINE()) for (int k = 0; k < 24; k++) { const double z = 150 + 730 * hash2(k, 401); if (hash2(k, 402) < 0.75) car_emit(mb, G(west_of(z) + (k % 2 ? 7.2 : 24.3), z, -0.10), V3{0, 0, k % 2 ? 1.0 : -1.0}, (int)(hash2(k, 403) * 5.99), 1); }
    for (int k = 0; k < 13; k++) { const double za = 646 + k * 19, zb = za + 17.5; if (k == 5) continue; planks(mb, G(west_of(za) - 1.2, za), G(west_of(zb) - 1.2, zb)); } for (int k = 0; k < 9; k++) planks(mb, G(-398 + k * 18.5, 896.6), G(-398 + k * 18.5 + 17.6, 896.6)); for (int k = 0; k < 7; k++) { const double za = 432 + k * 20; planks(mb, G(west_of(za) - 1.2, za), G(west_of(za + 19) - 1.2, za + 19)); }
    // strings of bulbs over the midway, sagging from post to post across it [the photographs show such strings on the fronts and the carousel's house; over the walk ASSUMED]
    { static const double X[9] = {-708, -664, -620, -583, -528, -470, -436, -366, -344}; for (int k = 0; k < 9; k++) { double zc = 0; for (int i = 0; i + 1 < 8; i++) if (X[k] >= MIDWAY[i].x && X[k] <= MIDWAY[i + 1].x) zc = MIDWAY[i].z + (MIDWAY[i + 1].z - MIDWAY[i].z) * (X[k] - MIDWAY[i].x) / (MIDWAY[i + 1].x - MIDWAY[i].x); const double za = zc - 7.4, zb_ = zc + 7.4; const int m = FINE() ? 12 : 4; V3 p0 = {0, 0, 0};
        for (int e = 0; e < 2; e++) stick(mb, G(X[k], e ? zb_ : za, -0.2), G(X[k], e ? zb_ : za, 6.6), 0.14, K(0.62, 0.14, 0.11)); for (int i = 0; i <= m; i++) { const double f = (double)i / m, s = 2 * f - 1; const V3 p = G(X[k], za + (zb_ - za) * f, 5.2 + 1.3 * s * s); if (i) { strip(mb, p0, p, FINE() ? 0.03 : 0.12, V3{1, 0, 0}, FINE() ? IRON : BULB, FINE() ? 0 : 1); if (FINE()) bulb(mb, (p0 + p) * 0.5 - UP * 0.1, 0.10); } p0 = p; } } }
    // flags on the Comet's high turn (a slide)
    { static const double F[6][3] = {{-723, 566, 17.2}, {-723.6, 574, 17.3}, {-728, 583.5, 16.8}, {-735, 586.3, 16.3}, {-742, 582, 15.4}, {-746.5, 573.5, 14}}; for (int k = 0; k < 6; k++) pennant(mb, G(F[k][0], F[k][1], F[k][2]), 4.6, 1.8); }
    // the lawn within the gate, a round bed in the paving
    frame(-266, 618); take(-279, -253, 605, 632); { const int n = FINE() ? 24 : 10; { disc(mb, 0, 0, 0, 11.2, 0.26, n, K(0.34, 0.46, 0.22)); for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n, b = 2 * PI * (k + 1) / n; const V3 o = H(m_cos(a), m_sin(a)); face(mb, P(11.2 * m_cos(a), 11.2 * m_sin(a), 0), P(11.2 * m_cos(b), 11.2 * m_sin(b), 0), P(11.2 * m_cos(b), 11.2 * m_sin(b), 0.3), P(11.2 * m_cos(a), 11.2 * m_sin(a), 0.3), K(0.62, 0.61, 0.56), o); if (FINE()) { face(mb, P(7.4 * m_cos(a), 7.4 * m_sin(a), 0.32), P(7.4 * m_cos(b), 7.4 * m_sin(b), 0.32), P(8.6 * m_cos(b), 8.6 * m_sin(b), 0.32), P(8.6 * m_cos(a), 8.6 * m_sin(a), 0.32), k % 2 ? K(0.80, 0.22, 0.20) : K(0.92, 0.80, 0.30), UP); face(mb, P(2.0 * m_cos(a), 2.0 * m_sin(a), 0.32), P(2.0 * m_cos(b), 2.0 * m_sin(b), 0.32), P(3.4 * m_cos(b), 3.4 * m_sin(b), 0.32), P(3.4 * m_cos(a), 3.4 * m_sin(a), 0.32), k % 2 ? K(0.86, 0.60, 0.72) : K(0.90, 0.88, 0.80), UP); } } drum(mb, 0, 0, 1.1, 0.8, 0.26, 1.0, 8, K(0.70, 0.68, 0.62)); stick(mb, P(0, 0, 1.0), P(0, 0, 11.5), 0.12, WHITE); for (int e = 0; e < 2; e++) { const V3 t = P(0, 0, 11.4), w = V3{0.93, -0.06, 0.36}, o = V3{0.36, 0, -0.93} * (e ? 0.01 : -0.01); for (int q = 0; q < 7; q++) { const double y0 = -q * 0.2, x0 = q < 4 ? 1.1 : 0; face(mb, t + o + w * x0 + UP * y0, t + o + w * 2.7 + UP * y0, t + o + w * 2.7 + UP * (y0 - 0.2), t + o + w * x0 + UP * (y0 - 0.2), q % 2 ? WHITE : K(0.70, 0.13, 0.14), o); } face(mb, t + o, t + o + w * 1.1, t + o + w * 1.1 - UP * 0.8, t + o - UP * 0.8, K(0.12, 0.17, 0.38), o); } } }
    { static const double PL[10][3] = {{-292, 600, 15}, {-262, 604, 12}, {-240, 604, 9}, {-300, 660, 11}, {-244, 624, 9}, {-370, 577, 9}, {-385, 577, 9}, {-355, 577, 9}, {-534, 590, 12}, {-690, 592, 13}}; for (int k = 0; k < 10; k++) pool(mb, PL[k][0], PL[k][1] + (k > 4 && k < 8 ? 6 : 0), PL[k][2], 0.36); for (int k = 0; k < 13; k++) { const double x = -708 + k * 31.5; pool(mb, x, 591.5 - (x > -560 ? (x + 560) * 0.027 : 0), 15, 0.34); } }      // (and the light of the fronts on the walk before them)
}

// ============================================================================================================================
// The park from farther off than its near form is drawn
// ============================================================================================================================
// What of it stands up over the roofs and trees about it, and nothing else: no ground, no walk, no water, no low house, no tree. All of it stands on the wide plain (FY), each thing just where the near form has it and in the same
// tones, so that where that one takes over only what is low and the ground come in. It is drawn as far as its top is over the horizon, by the rule of every landmark (src/sim.cpp, sim_landmark_far)
void far_off(MeshBuilder& mb) {
    coasters(mb);
    const Col W = on(WHITE, GLOW_), R = on(K(0.80, 0.25, 0.13), GLOW_), RF = K(0.79, 0.33, 0.19); const double q2 = 1.4142;
    // the gate's two towers under their skirts and onions, the arch between them with its cupola
    frame(-233.5, 615, 90.7);
    for (int e = -1; e <= 1; e += 2) { const double u = e * 6.7; box(mb, u - 1.92, u + 1.92, -1.92, 1.92, FY, 9.0, scale(W, 0.94), R); drum(mb, u, 0, 3.15 * q2, 1.7 * q2, 9.0, 9.95, 4, R, PI / 4); box(mb, u - 1.62, u + 1.62, -1.62, 1.62, 9.8, 11.65, W, R); drum(mb, u, 0, 2.55 * q2, 1.45 * q2, 11.65, 12.35, 4, R, PI / 4); drum(mb, u, 0, 1.35, 1.55, 12.35, 13.4, 6, R); drum(mb, u, 0, 1.55, 0, 13.4, 15.75, 6, R); }
    box(mb, -4.85, 4.85, -1, 1, 5.7, 9.0, W, R, true); for (int f = -1; f <= 1; f += 2) face(mb, P(-4.6, f * 2.1, 8.95), P(4.6, f * 2.1, 8.95), P(4.6, 0, 10.2), P(-4.6, 0, 10.2), R, UP + S * (f * 0.6), 2); box(mb, -0.95, 0.95, -0.95, 0.95, 9.6, 11.1, W, R); drum(mb, 0, 0, 1.3, 0, 11.1, 13.2, 6, R);
    // the castle's towers and domes, the genie's head
    { frame(CASTLE_X, CASTLE_Z, 180); const Col ST = on(K(0.94, 0.78, 0.63), GLOW_), ST2 = on(K(0.94, 0.88, 0.76), GLOW_), BL = on(K(0.70, 0.80, 0.90), GLOW_), RD = on(K(0.82, 0.20, 0.14), GLOW_);
      drum(mb, -29, -1, 4.7, 4.5, FY, 9.5, 6, ST2); drum(mb, -29, -1, 3.0, 2.9, 9.3, 13.9, 6, ST); drum(mb, -29, -1, 1.7, 1.6, 13.7, 15.8, 6, ST2); drum(mb, -29, -1, 2.0, 0, 15.7, 18.6, 6, RD);
      drum(mb, -15, -2, 4.4, 4.2, FY, 9.9, 6, W); drum(mb, -15, -2, 3.3, 4.2, 9.8, 11.6, 6, RD); drum(mb, -15, -2, 4.2, 0, 11.6, 15.6, 6, RD); drum(mb, 9.5, -3.5, 2.7, 2.6, FY, 9.7, 6, BL); drum(mb, 9.5, -3.5, 2.8, 0, 9.7, 13.3, 6, RD);
      box(mb, 22.5, 32.5, -10, 2.6, FY, 7.6, ST, GREYROOF); drum(mb, 27.6, -3.6, 3.3, 3.1, 7.5, 13.7, 6, ST); drum(mb, 27.6, -3.6, 1.95, 1.85, 13.6, 16.2, 6, ST); drum(mb, 27.6, -3.6, 2.2, 0, 16.1, 19.1, 6, RD);
      box(mb, -2.6, 3.8, 0.6, 2.1, FY, 8.6, on(K(0.50, 0.36, 0.30), GLOW_), BL); box(mb, -2.7, 3.9, 0.6, 2.1, 8.6, 12.0, on(K(0.90, 0.71, 0.57), GLOW_), BL); box(mb, -2.2, 3.4, 0.6, 2.1, 12.0, 14.4, on(K(0.42, 0.55, 0.78), GLOW_), BL); }
    // the carousel's house: its great roof, the drum on it, the cupola
    { frame(-667, 684, 31); const double A = 16.5; const Col Y = on(K(0.94, 0.78, 0.13), GLOW_), AQ = K(0.55, 0.75, 0.75);
      box(mb, -A, A, -A, A, FY, 5.4, on(scale(Y, 0.62), GLOW_), RF); drum(mb, 0, 0, (A + 0.95) * q2, 7.0 * q2, 5.4, 9.35, 4, RF, PI / 4); drum(mb, 0, 0, 9.7, 9.7, 7.6, 9.9, 8, AQ, PI / 8); drum(mb, 0, 0, 10.85, 2.2, 9.85, 12.1, 8, RF, PI / 8); drum(mb, 0, 0, 2.2, 2.4, 11.8, 14.3, 6, Y); drum(mb, 0, 0, 2.4, 0, 14.3, 17.4, 6, K(0.80, 0.30, 0.20)); }
    // the Strat-O-Stat: its red tower, the six arms of its head
    { frame(-677, 657, 20); const Col R1 = on(K(0.78, 0.22, 0.12), GLOW_), R2 = on(K(0.66, 0.17, 0.10), GLOW_); auto leg = [&](int k, double y) { const double r = 2.7 - 1.75 * m_clamp(y / 16.0, 0, 1); return P((k & 1 ? 1 : -1) * r, (k & 2 ? 1 : -1) * r, y); };
      for (int k = 0; k < 4; k++) { strip(mb, leg(k, 0) - UP * 0.75, leg(k, 16), 0.42, k == 1 || k == 2 ? S + E : S - E, R1, 2); strip(mb, leg(k, 5), leg(k, 16), 0.15, leg(k, 5) - P(0, 0, 5), BULB, 1); } box(mb, -1.1, 1.1, -1.1, 1.1, 15.4, 21.1, R2, R1, true); for (int k = 0; k < 6; k++) { const V3 d = H(m_cos(PI / 3 * k), m_sin(PI / 3 * k)); strip(mb, P(0, 0, 20.5), P(0, 0, 20.5) + d * 6.2, 0.45, UP, R1, 2); strip(mb, P(0, 0, 22.4), P(0, 0, 20.5) + d * 6.2, 0.20, cross(d, UP), R1, 2); } }
    // the Shoot-the-Chutes: its slope down to where it is no higher than a house, the tower on its open frame
    { frame(-707, 627, 4); const Col W1 = on(K(0.88, 0.87, 0.82), GLOW_), W2 = on(K(0.76, 0.75, 0.70), GLOW_), RD = on(K(0.76, 0.24, 0.16), GLOW_); static const double U[5] = {3.5, 18, 32, 44, 53}; auto y = [](double u) { return 17.0 * (1 - (u - 3.5) / 66.5 * 1.09); };
      for (int k = 0; k < 4; k++) { const double a = U[k], b = U[k + 1], ya = y(a), yb = y(b); face(mb, P(a, -3.5, ya), P(b, -3.5, yb), P(b, 3.5, yb), P(a, 3.5, ya), W1, UP, 2); for (int e = -1; e <= 1; e += 2) { strip(mb, P(a, e * 3.5, ya + 0.2), P(b, e * 3.5, yb + 0.2), 1.1, S, W1, 2); veil(mb, P(a, e * 3.3, FY), P(b, e * 3.3, FY), P(b, e * 3.3, yb), P(a, e * 3.3, ya), W1, 0.22, S * (double)e); } } strip(mb, P(6, 0, y(6) + 1.7), P(38, 0, y(38) + 1.7), 0.16, S, BULB, 1);
      auto c4 = [&](int k, double yy, double g = 0) { return P(k == 0 || k == 3 ? -4.5 - g : 3.5 + g, k < 2 ? -4 - g : 4 + g, yy); };
      for (int k = 0; k < 4; k++) { const int j = (k + 1) % 4; const V3 o = (c4(k, 0) + c4(j, 0)) * 0.5 - P(-0.5, 0, 0); strip(mb, c4(k, FY), c4(k, 20.6), 0.5, k % 2 ? S + E : S - E, W1, 2); veil(mb, c4(k, FY), c4(j, FY), c4(j, 17), c4(k, 17), W2, 0.24, o); veil(mb, c4(k, 17), c4(j, 17), c4(j, 20.6), c4(k, 20.6), on(K(0.50, 0.70, 0.72), GLOW_), 0.36, o); face(mb, c4(k, 21.95, 0.95), c4(j, 21.95, 0.95), P(-0.5, 0, 23.6), P(-0.5, 0, 23.6), RD, o + UP * 1.5, 2); }
      box(mb, -5.0, 3.6, -4.5, 4.5, 16.5, 17.05, W1, W2, true); box(mb, -5.45, 4.45, -4.95, 4.95, 20.6, 21.95, on(K(0.62, 0.52, 0.44), GLOW_), RD, true); drum(mb, -0.5, 0, 1.25, 1.1, 23.0, 25.7, 6, on(K(0.92, 0.80, 0.52), GLOW_), 0, 1); drum(mb, -0.5, 0, 1.3, 0, 25.7, 29.0, 6, on(K(0.90, 0.86, 0.76), GLOW_)); }
    // the high part of the Flying Turns: the trough's two sides, the timber under it
    { Vec<Smp> c; course(FTURNS, NFT, 5.0, c); const Col out = K(0.84, 0.83, 0.78); const double g0 = C0.y; for (int i = 0; i < c.n; i++) { const V3 a = c[i].p, b = c[(i + 1) % c.n].p, r = c[i].r * 1.6, s = c[(i + 1) % c.n].r * 1.6; if (m_max(a.y, b.y) - g0 < 5.6) continue; face(mb, a - r + UP * 0.9, b - s + UP * 0.9, b + s + UP * 0.9, a + r + UP * 0.9, K(0.46, 0.42, 0.37), UP); for (int e = -1; e <= 1; e += 2) { strip(mb, a + r * (double)e + UP * 0.85, b + s * (double)e + UP * 0.85, 1.5, c[i].r, out); veil(mb, V3{a.x + e * r.x, g0 + FY, a.z + e * r.z}, V3{b.x + e * s.x, g0 + FY, b.z + e * s.z}, b + s * (double)e, a + r * (double)e, out, 0.10, r * (double)e); } } c.release(); }
    // the round pavilion within the gate, its two tiers of red roof
    { frame(-311, 621.5); const Col r2 = K(0.80, 0.34, 0.19); drum(mb, 0, 0, 15.8, 15.8, FY, 4.5, 8, on(K(0.42, 0.34, 0.26), GLOW_)); drum(mb, 0, 0, 16.8, 9.2, 4.5, 7.7, 8, r2); drum(mb, 0, 0, 9.0, 9.0, 7.6, 8.9, 8, on(K(0.90, 0.82, 0.56), GLOW_)); drum(mb, 0, 0, 10.2, 0, 8.8, 12.4, 8, r2); }
    // the two great wheels, standing; the sign of the roller rink
    for (int k = 0; k < 2; k++) { wheel_frame(k); wheel_stand(mb, WHEEL_HUB, WHEEL_COL, FY); wheel_rim(mb, WHEEL_R, WHEEL_HUB, 12, WHEEL_COL); for (int q = 0; q < 12; q++) wheel_car(mb, WHEEL_R * m_cos(PI / 6 * q), WHEEL_HUB + WHEEL_R * m_sin(PI / 6 * q), WHEEL_CARS[k * 2 + (q % 2 ? 0 : 1)], WHEEL_COL); }
    frame(-507, 870); box(mb, 30.2, 31.8, 20.1, 20.8, FY, 17.0, on(K(0.26, 0.23, 0.36), GLOW_), K(0.70, 0.66, 0.50));
    // the school's ranges and its clock tower, their brick and their windows in one tone, its lit rooms and dials; its power house's stack and its smoke
    OWN[0] = mb.io.n;
    { frame(SCHOOL_X, SCHOOL_Z); const Col b = K(0.44, 0.245, 0.17), rf = K(0.50, 0.49, 0.46), lime = K(0.74, 0.70, 0.60); for (int k = 0; k < SCHOOL_N; k++) { const Range r = school_range(k); box(mb, r.u0, r.u1, r.v0, r.v1, FY, r.h, b, rf); }
      school_rooms(mb); school_smoke(); box(mb, 59.5, 66.5, 8, 15, FY, 29.5, K(0.50, 0.28, 0.20), rf); for (int f = 0; f < 4; f++) { school_front({59.5, 66.5, 8, 15, 0}, f); plate(mb, -1.2, 1.2, 0.5, 25.4, 27.8, on(K(0.90, 0.88, 0.78), GLOW_), 2); } frame(SCHOOL_X, SCHOOL_Z); box(mb, 60.5, 65.5, 9, 14, 29.5, 32.6, lime, lime); drum(mb, 63, 11.5, 4.0, 0, 32.6, 36, 4, K(0.35, 0.45, 0.41), PI / 4); drum(mb, 0.5, 83, 2.15, 1.5, FY, 46, 6, K(0.60, 0.42, 0.32)); }
}

// ============================================================================================================================
// What moves: the tower's six parachutes; the carousel; the two wheels by the plaza
// ============================================================================================================================
// Each thing that moves is a mesh made about its own middle and drawn wherever the day and the clock have it (skyline.h, SkyPart): nothing is kept between two frames, and what the simulator's clock does, they do. They run while the
// park is open, from the middle of May to the middle of September, from 9 in the morning to midnight [ASSUMED: the days and the hours]; a round that would not be over by midnight is not begun, and every round ends as it began, so
// that for the rest of the time each stands as it did before the first.
const int SEASON[2] = {135, 258}; const double HOURS[2] = {9 * 3600.0, 24 * 3600.0};      // (15 May, 15 September)
bool open_then(int day, double clock) { return day >= SEASON[0] && day <= SEASON[1] && clock >= HOURS[0] && clock < HOURS[1]; }
double into_round(int day, double clock, double first, double round) {      // how far a ride is into a round, which takes `round` seconds, the first of them begun `first` after the opening; -1: it stands still
    const double t = clock - HOURS[0] - first; if (day < SEASON[0] || day > SEASON[1] || t < 0) return -1;
    const double k = m_floor(t / round); return HOURS[0] + first + (k + 1) * round > HOURS[1] ? -1 : t - k * round;
}
double eased(double f) { f = m_clamp(f, 0, 1); return f * f * (3 - 2 * f); }
double run_up(double t, double T, double ramp) { t = m_clamp(t, 0, T); const double v = 1 / (T - ramp); return t < ramp ? v * t * t / (2 * ramp) : t > T - ramp ? 1 - v * (T - t) * (T - t) / (2 * ramp) : v * (t - ramp / 2); }      // the share done at t of a way that takes T, coming up to its speed within `ramp` and slowing down over as long

// ---- The parachutes ----
// Cream cloth on five corners [slides and a night photograph of the 1950s], a seat for two far below. Hoisted, it hangs from its crown by the cable, drawn up to a point like a tent; let go it falls as a low round dome, its five
// corners running down their guide wires; and on the ground it stays open, a round white cap over the seat [all six stand so on the air view of about 1962]. The five-armed spider that holds the crown stays aloft when it lets go and
// comes down after it [slides show it hanging there alone]. Coney Island's, by the same maker, took just under a minute up its 250 feet and 11 to 15 seconds down: so 1.2 and 5 metres a second here. The pause at the top, how long the
// riders take to change and how the six fall out of step are ASSUMED.
const double CLOTH_LIT = 0.81;                            // (how much of a lamp's warm light it takes, gfx.h: with all of it the cream came out a lemon yellow)
const Col CLOTH = on(K(0.91, 0.88, 0.78), 90), CORD = K(0.20, 0.18, 0.16);
const double TENT_TOP = 8.9, DOME_TOP = 6.8, RIM = 4.5, SEAT_Y = 2.45;                // the crown and the corners over the seat's hanger, that over the ground when the seat is down
const double LOW_TOP = 5.4, LOW_RIM = 3.7, HIGH_TOP = ARM_Y - 1.3;                    // the crown and the corners over the ground at rest; the crown at the top
void canopy(MeshBuilder& mb, bool dome) {
    static const double TR[5] = {0.10, 0.42, 1.05, 1.80, 2.55}, TC[5] = {0, 0.10, 0.35, 0.75, 0.95}, TY[5] = {8.9, 8.0, 6.85, 5.75, 5.05}, TD[5] = {0, 0, 0, 0.15, 0.55};      // each ring's radius and height midway between two corners, how much farther out and lower it is at a corner
    static const double DR[5] = {0.25, 1.40, 2.45, 3.05, 3.25}, DC[5] = {0, 0, 0.08, 0.20, 0.25}, DY[5] = {6.8, 6.62, 6.10, 5.40, 4.98}, DD[5] = {0, 0, 0, 0.12, 0.48};
    const int n = FINE() ? 20 : 10;
    auto V = [&](int k, int i, double in) { const double a = 2 * PI * k / n, q = 0.5 + 0.5 * m_cos(5 * a), w = i == 4 ? q * q : q, r = dome ? DR[i] + DC[i] * w : TR[i] + TC[i] * w; return P((r - in) * m_cos(a), (r - in) * m_sin(a), (dome ? DY[i] - DD[i] * w : TY[i] - TD[i] * w) - in); };
    auto cloth = [&](V3 a, V3 b, V3 c, V3 d, Col col, V3 w) { V3 q = cross(c - a, d - b); q = normalize(q) * (dot(q, w) < 0 ? -1.0 : 1.0) * lit_length(CLOTH_LIT); const u32 i = mb.vert(a, q, col); mb.vert(b, q, col); mb.vert(c, q, col); mb.vert(d, q, col); mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3); };      // (a piece of it, always folded the one way, so that its two sides lie one over the other)
    for (int k = 0; k < n; k++) { const double m = 2 * PI * (k + 0.5) / n; const V3 o = H(m_cos(m), m_sin(m)); const Col c = scale(CLOTH, (k * 5 / n) % 2 ? 0.95 : 1.0);
        tri(mb, V(k, 0, 0), V(k + 1, 0, 0), P(0, 0, (dome ? DY[0] : TY[0]) + 0.03), c, UP);
        for (int i = 0; i < 4; i++) for (int l = 0; l < (FINE() ? 2 : 1); l++) { const V3 w = o + UP * (dome && i < 2 ? 3.0 : 0.6); const double in = l * 0.05; const Col cl = l ? scale(c, 0.74) : c; V3 a = V(k, i, in), b = V(k + 1, i, in), d = V(k + 1, i + 1, in), e = V(k, i + 1, in);      // (its outside, and in the fine one its inside, which the daylight comes through to)
            const bool c0 = k % 4 == 0, c1 = k % 4 == 3; if (!FINE() || i < 3 || !(c0 || c1)) { cloth(a, b, d, e, cl, w); continue; }
            if (c1) { V3 t = a; a = b; b = t; t = d; d = e; e = t; } const V3 p = mix(e, d, 0.5), q = mix(e, a, 0.45); tri(mb, a, b, q, cl, w, 2); tri(mb, b, d, p, cl, w, 2); tri(mb, b, p, q, cl, w, 2); tri(mb, e, p, q, CORD, w); } }      // (a corner, e, has a dark patch sewn on)
    if (!FINE()) return;
    for (int k = 0; k < 5; k++) { const double a = 2 * PI * k / 5; const V3 d = H(m_cos(a), m_sin(a)), e = V(k * 4, 4, 0); strip(mb, e, e + d * 0.42 + UP * 0.06, 0.07, UP, CORD); bulb(mb, e + d * 0.46 + UP * 0.06, 0.10, IRON); strip(mb, e, P(0, d.z > -0.01 ? 0.62 : -0.62, -0.35), 0.028, cross(UP, d), CORD); }      // a strap from each to its wire, a cord to the seat's posts
    if (!dome) drum(mb, 0, 0, 0.17, 0.06, 8.82, 9.25, 5, IRON);
}
void chute_seat(MeshBuilder& mb) {      // a red bench for two between its padded posts; it looks out from the tower
    box(mb, -0.26, 0.26, -0.60, 0.60, -1.84, -1.74, on(RED, GLOW_), RED, true); box(mb, -0.34, -0.26, -0.60, 0.60, -1.74, -1.12, on(RED, GLOW_), RED, true); for (int e = -1; e <= 1; e += 2) { bar(mb, P(0, e * 0.64, -1.95), P(0, e * 0.64, -0.35), 0.09, on(K(0.20, 0.17, 0.16), GLOW_)); strip(mb, P(0.1, e * 0.5, -1.8), P(0.52, e * 0.5, -2.2), 0.05, S, IRON); }
    strip(mb, P(0.52, -0.55, -2.2), P(0.52, 0.55, -2.2), 0.08, UP, IRON); strip(mb, P(0.30, -0.64, -1.35), P(0.30, 0.64, -1.35), 0.06, E, IRON); strip(mb, P(0, -0.64, -0.40), P(0, 0.64, -0.40), 0.06, E, IRON);
}
enum { TENT, DOME, TENT_FAR, DOME_FAR, SEAT, SPIDER, CABLE, TOWER_MESHES };
int put(SkyPart* out, int n, int mesh, double size, V3 o, V3 x, V3 y, V3 z) { out[n] = {mesh, size, o, x, y, z}; return n + 1; }
// how far parachute j is into its round; -1: it stands on the ground until the park opens. They go up a sixth of a round apart, one arm's after the other's, each some seconds later or sooner than the last time, as its riders were quick to change
double chute_round(int day, double clock, int j) {
    static const double SLOT[6] = {0, 34, 68, 51, 85, 17}; const double t = clock - HOURS[0], round = 102, whole = 84; if (day < SEASON[0] || day > SEASON[1]) return -1;
    for (int n = (int)m_floor((t - SLOT[j]) / round), k = 0; n >= 0 && k < 2; n--, k++) { const double s = SLOT[j] + n * round + 10 * hash2(n * 7 + 3, j); if (t >= s) return HOURS[0] + s + whole > HOURS[1] ? -1 : t - s; }
    return -1;
}
int chutes_at(int day, double clock, V3 eye, SkyPart* out) {
    const double lift = HIGH_TOP - LOW_TOP, up = lift / 1.2 + 1.5, held = up + 2.5, high = HIGH_TOP - TENT_TOP - SEAT_Y, vt = 5.0, tau = vt / 9.8, soft = (high - 1) / vt + tau; int n = 0;      // (seconds into a round: at the top; let go. Then of the fall: a metre up, into the springs at its foot)
    frame(TOWER_X, TOWER_Z, ARM_DEG);
    for (int j = 0; j < 6; j++) {
        const Station s = station(j); const double t = chute_round(day, clock, j), T = t - held;
        double top = LOW_TOP, rim = LOW_RIM, seat = SEAT_Y, hook = LOW_TOP; bool dome = true;      // the crown's, the corners', the seat's hanger's and the cable's end's height over the ground
        if (t >= 0 && T < 0) { dome = false; hook = top = LOW_TOP + lift * run_up(t, up, 1.5); seat = m_max(SEAT_Y, top - TENT_TOP); const double f = m_clamp((top - LOW_TOP) / (TENT_TOP + SEAT_Y - LOW_TOP), 0, 1); rim = LOW_RIM + (seat + RIM - LOW_RIM) * f; }      // (the crown is drawn up first, and the seat goes when the cords are taut)
        else if (T >= 0) {      // it falls: at first as anything falls, then as fast as its cloth lets it
            seat = SEAT_Y + (T < soft ? high - vt * (T - tau * (1 - m_exp(-T / tau))) : m_exp(-5 * (T - soft))); const double sink = eased((T - soft - 0.6) / 2.4); dome = T > 0.35;
            top = seat + (dome ? DOME_TOP : TENT_TOP + (DOME_TOP - TENT_TOP) * T / 0.35); rim = seat + RIM; top += (LOW_TOP - top) * sink; rim += (LOW_RIM - rim) * sink; hook = m_max(top, HIGH_TOP - lift * run_up(T - soft - 2.5, lift / 3 + 1, 1));
        }
        const double away = length(s.at + UP * top - eye); const bool near = away < 110; const double k = (top - rim) / ((dome ? DOME_TOP : TENT_TOP) - RIM);
        n = put(out, n, (dome ? DOME : TENT) + (near ? 0 : 2), 6.0, s.at + UP * (rim - RIM * k), s.o, UP * k, s.t); n = put(out, n, SEAT, 1.0, s.at + UP * seat, s.o, UP, s.t);
        if (hook > top + 0.05) n = put(out, n, SPIDER, 0.5, s.at + UP * hook, s.o, UP, s.t);
        n = put(out, n, CABLE, 0.15, s.at + UP * hook, s.o, UP * (ARM_Y - hook), s.t);
    }
    return n;
}

// ---- The carousel and the wheels ----
// The carousel: a ride of two minutes and twenty-five seconds [the National Register's papers], eleven turns, so under five a minute at its fastest [others of its maker's run at three to five]; its horses rise and fall five times in a
// turn [ASSUMED], eight groups of them one after another. The wheels: twelve stops to fill their twelve cars, then seven turns, under six a minute [a wheel of the time was not to turn faster than 6.75]; the second half a round behind the first.
enum { DECK, DECK_FAR, JUMP, RIMS = JUMP + 8, RIMS_FAR, CARS = RIMS_FAR + 2, PARK_MESHES = CARS + 4 };
double wheel_turns(double t) { if (t < 0) return 0; if (t < 90) { const double k = m_floor(t / 7.5); return (k + eased((t - k * 7.5 - 4.5) / 3)) / 12; } return 1 + 7 * run_up(t - 90, 80, 6); }
int rides_at(int day, double clock, V3 eye, SkyPart* out) {
    const double turns = 11 * run_up(into_round(day, clock, 40, 210), 145, 9); int n = 0; frame(-667, 684, 31 + 360 * (turns - m_floor(turns)));
    if (length(C - eye) > 170) n = put(out, n, DECK_FAR, 3.0, C, E, UP, S);
    else { n = put(out, n, DECK, 3.0, C, E, UP, S); for (int g = 0; g < 8; g++) n = put(out, n, JUMP + g, 1.0, C + UP * (0.18 * m_sin(2 * PI * (5 * turns + g / 8.0))), E, UP, S); }
    for (int w = 0; w < 2; w++) { wheel_frame(w); const V3 hub = C + UP * WHEEL_HUB; const double a = 2 * PI * wheel_turns(into_round(day, clock, 10 + 85 * w, 170)); const V3 x = E * m_cos(a) + UP * m_sin(a), y = UP * m_cos(a) - E * m_sin(a);
        if (length(hub - eye) > 260) { n = put(out, n, RIMS_FAR + w, 6.0, hub, x, y, S); continue; }
        n = put(out, n, RIMS, 6.0, hub, x, y, S); for (int k = 0; k < 12; k++) { const double b = 2 * PI * k / 12; n = put(out, n, CARS + w * 2 + (k % 2 ? 0 : 1), 0.8, hub + x * (WHEEL_R * m_cos(b)) + y * (WHEEL_R * m_sin(b)), E, UP, S); } }
    return n;
}
}

void riverview_model(MeshBuilder& mb, int kind, V3 c, int detail, int k) {
    LV = detail;
    if (kind == MODEL_PAIR_O_CHUTES) { C0 = c - V3{TOWER_X + 495, 0, TOWER_Z - 650}; tower(mb); return; }
    C0 = c; if (FAR_()) { far_off(mb); return; }
    // (in pieces, so that no frame has to make it all: src/sim.cpp, form_share. What stands is told to the last ones, which plant the trees between)
    if (k == 0) { TAKEN.n = TREES.n = 0; ground(mb); tower_yard(mb); gate(mb); castle(mb); }
    else if (k == 1) coasters(mb, 0, 2);
    else if (k == 2) coasters(mb, 2, 4);
    else if (k == 3) { coasters(mb, 4, 5); chutes(mb); strat(mb); }
    else if (k == 4) { carousel(mb); flying_turns(mb); pavilion(mb); rides(mb); }
    else if (k == 5) { stations(mb); houses(mb); lagoon(mb); take(-514, -342, 150, 340); }      // (that is the school's ground)
    else if (k == 6) walks(mb);
    else { planting(mb, k - 7); if (k == RIVERVIEW_PIECES - 1) { OWN[LV] = mb.io.n; school(mb); TAKEN.release(); TREES.release(); } }      // (the school last: see OWN)
}
bool riverview_open(int day, double clock) { return open_then(day, clock); }
int riverview_hours(int kind, int detail) { return kind == MODEL_PAIR_O_CHUTES ? 0x7fffffff : kind == MODEL_RIVERVIEW ? OWN[detail] : 0; }
int riverview_moving(int kind) { return kind == MODEL_PAIR_O_CHUTES ? (int)TOWER_MESHES : kind == MODEL_RIVERVIEW ? (int)PARK_MESHES : 0; }
void riverview_moving_build(int kind, Mesh* out) {
    const bool t = kind == MODEL_PAIR_O_CHUTES; C0 = C = V3{0, 0, 0}; E = V3{1, 0, 0}; S = V3{0, 0, 1};
    for (int k = 0; k < riverview_moving(kind); k++) { MeshBuilder mb; LV = t ? (k == TENT_FAR || k == DOME_FAR ? 1 : 2) : k == DECK_FAR || k == RIMS_FAR || k == RIMS_FAR + 1 ? 1 : 2;
        if (t) { if (k <= DOME_FAR) canopy(mb, k == DOME || k == DOME_FAR); else if (k == SEAT) chute_seat(mb); else if (k == CABLE) stick(mb, P(0, 0, 0), P(0, 0, 1), 0.035, IRON);
            else { drum(mb, 0, 0, 0.17, 0.05, 0, 0.5, 5, IRON); for (int e = 0; e < 5; e++) { const double a = 2 * PI * e / 5; const V3 q = P(3.35 * m_cos(a), 3.35 * m_sin(a), -1.7); strip(mb, P(0, 0, 0.1), q, 0.05, UP, IRON); bulb(mb, q, 0.15, IRON); } } }
        else if (k == DECK || k == DECK_FAR) machine_deck(mb); else if (k >= JUMP && k < JUMP + 8) jumpers(mb, k - JUMP);
        else if (k >= CARS) wheel_car(mb, 0, 0, WHEEL_CARS[k - CARS], WHEEL_COL); else { wheel_rim(mb, WHEEL_R, 0, 12, WHEEL_COL); if (k != RIMS) for (int q = 0; q < 12; q++) wheel_car(mb, WHEEL_R * m_cos(PI / 6 * q), WHEEL_R * m_sin(PI / 6 * q), WHEEL_CARS[(k - RIMS_FAR) * 2 + (q % 2 ? 0 : 1)], WHEEL_COL); }
        out[k] = mb.finish(); }
}
int riverview_moving_at(int kind, int day, double clock, V3 eye, SkyPart* out) {
    if (kind == MODEL_PAIR_O_CHUTES) { C0 = V3{-TOWER_X - 495, 0, 650 - TOWER_Z}; return chutes_at(day, clock, eye, out); }
    C0 = V3{0, 0, 0}; return rides_at(day, clock, eye, out);
}
