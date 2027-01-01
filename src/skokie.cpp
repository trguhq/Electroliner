// Two landmarks of Niles Center (Skokie) west of the Skokie Valley line between Oakton and Main Streets, as they stood in June
// 1950, each a model of its own ("model" in its record, data/prominent.json; MODEL_NILES_HIGH, MODEL_SEARLE).
//
// Niles Township High School (Royer and Danely of Urbana with John Meldrum; a Public Works project, built in 1938 and occupied
// in January 1939; pulled down in 1993), 390 to 440 m west of the track south of Oakton Street:
//  - The plan is the Cook County air photograph of 1938-39 (roofs and shadows) read with the school's own floor layouts of
//    the 1960s, which call the first building the "old building": a three-storey range 77.5 m long facing west, the tower
//    over its middle doors; the assembly hall set back at its north end and the gymnasium (over the pool) at its south end,
//    with an entrance set cornerwise in each angle; behind, a boiler house and its chimney.
//  - Its look is the school's yearbooks of 1939 and 1950 (the front, the tower by day and lit by night, the rear with the
//    flagpole) and the photographs of 1987 and 1993 in the Skokie History Project: orange-buff brick, limestone, steel sash.
//  - East of it the athletic field as the 1938-39 photograph and the 1950 yearbook have it: a quarter-mile cinder track, the
//    football field within it, floodlights on poles, a stand on the east side. It lies 150 to 230 m from the line.
//  - The wings of 1954 and after are left out. Heights are ESTIMATED from the photographs (the building is gone).
//
// G. D. Searle & Co.'s laboratories and works (Herbert G. Banse, 1941-42), 170 to 250 m west of the track north of Oakton:
//  - The plans are those printed in Architectural Record, June 1943: eleven bays by five of 25 ft, a second storey set back
//    one bay from the front and the ends, a third over its west part, a round tower at the entrance.
//  - Sizes and heights are measured: today's building keeps the first one inside it, and the Cook County lidar surface of
//    2022 has its storeys at 5.3, 9 and 12.6 m, its tower 12.2 m across and 13.5 m high (that survey also fixed the bay: the
//    third storey's east end and the south wall stand where the plans put them at 25 ft).
//  - Its look is Hedrich-Blessing's photographs of 1943: white glazed brick, a narrow ribbon of glass round the high first
//    storey, bands of windows under projecting slabs above, slit windows up the tower, G. D. SEARLE & CO. on the east wall.
// docs/DATA.md says what is ESTIMATED and ASSUMED. Detail is geometry and vertex colour only. Windows are laid flat on their
// walls and marked (gfx.h, marks), so that far off they blend into even bands instead of flickering; after dark some are lit
// (an opaque vertex's alpha is a lamp's threshold), and the school's steps and doors stand in the light of the lamps on the steps.
#include "skyline.h"
#include "lettering.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: its origin on the ground at the record's point, its own east and south
double WX = 0, WZ = 0, G0 = 0;  // the origin's place in the world, and the ground model's height there
double GY = 0;                  // the ground under the part being built, above the origin's
double FY = -3;                 // how far footings go down (below the part's ground)
bool CLOSE = true;              // close to: every window and bar; far off: the masses
int FLOOD = 0;                  // while set: faces are surfaces a lamp lights (gfx.h: a normal of length 2), this their lamp's threshold
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * (y + GY); }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
// the ground at a point of the frame, above the origin's (the ground model's own height: parts far from the origin stand on theirs)
double ground(double u, double v) {
    if (!skyline_ground_at) return 0;
    return skyline_ground_at(WX + E.x * u + S.x * v, WZ + E.z * u + S.z * v) - G0;
}
// the highest ground under a rectangle of the frame: what stands on it stands clear of the ground everywhere
double ground_over(double u0, double u1, double v0, double v1) {
    double g = -1e9;
    for (int i = 0; i <= 4; i++) for (int j = 0; j <= 4; j++) g = m_max(g, ground(u0 + (u1 - u0) * i / 4, v0 + (v1 - v0) * j / 4));
    return g;
}

// a flat face, its normal from its diagonals, turned to look along `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    if (FLOOD) { n = n * 2.0; col.a = (u8)FLOOD; }
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    if (FLOOD) { n = n * 2.0; col.a = (u8)FLOOD; }
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
}
// the same with its underside (a slab standing out of a wall, a canopy)
void slab(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c) {
    box(mb, u0, u1, v0, v1, y0, y1, c, scale(c, 1.03));
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v1, y0), P(u0, v1, y0), scale(c, 0.62), UP * -1.0);
}
// a level face over the rectangle u0..u1 by v0..v1 at y
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
}
// a surface of revolution about the upright through (u, v): radii and heights from the bottom up, seg sides, smooth shaded
void lathe(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, int seg, Col col) {
    int v0 = mb.v.n, i0 = mb.io.n;
    auto at = [&](int j, int k) { double a = 2 * PI * k / seg; return P(u + rr[j] * m_cos(a), v + rr[j] * m_sin(a), yy[j]); };
    for (int j = 0; j + 1 < np; j++)
        for (int k = 0; k < seg; k++) {
            V3 p = at(j, k), q = at(j, k + 1), s2 = at(j + 1, k + 1), t = at(j + 1, k);
            V3 out = (p + q) * 0.5 - P(u, v, yy[j]); out.y = 0;
            const V3 want = out + UP * ((rr[j] - rr[j + 1]) * 2 + 0.01);
            if (rr[j + 1] < 0.001) tri(mb, p, q, s2, col, want); else if (rr[j] < 0.001) tri(mb, p, s2, t, col, want); else face(mb, p, q, s2, t, col, want);
        }
    mb.smooth(v0, i0);
}
// an upright prism on a plan of n corners (given in order round it), y0 to y1: its sides and its top
void prism(MeshBuilder& mb, const double (*p)[2], int n, double y0, double y1, Col c, Col top) {
    double cu = 0, cv = 0; for (int i = 0; i < n; i++) { cu += p[i][0] / n; cv += p[i][1] / n; }
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n; const double mu = (p[i][0] + p[j][0]) / 2 - cu, mv = (p[i][1] + p[j][1]) / 2 - cv;
        face(mb, P(p[i][0], p[i][1], y0), P(p[j][0], p[j][1], y0), P(p[j][0], p[j][1], y1), P(p[i][0], p[i][1], y1), scale(c, 0.9 + 0.1 * hash2(i, n)), H(mu, mv));
    }
    for (int i = 1; i + 1 < n; i++) tri(mb, P(p[0][0], p[0][1], y1), P(p[i][0], p[i][1], y1), P(p[i + 1][0], p[i + 1][1], y1), top, UP);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the part's ground, running along t, facing n (out of the building). Plans run clockwise
// as a map shows them (north up), so a wall from (u0, v0) to (u1, v1) faces to the left of its way.
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
Wall wall(double u0, double v0, double u1, double v1) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    return Wall{P(u0, v0, 0), H(du / l, dv / l), H(dv / l, -du / l), l};
}
// a rectangle in the wall's plane, d out of it
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n);
}
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true) {
    rect(mb, w, s0, s1, y0, y1, d1, c);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.04), UP);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0);
}
// What lies flat on a wall, d out of it and `up` layers up (gfx.h, marks): its two ends' marks m0 and m1
void laid(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int up, Col c, int m0, int m1) {
    const V3 n0 = marked(w.n, m0 ? m0 : up), n1 = marked(w.n, m1 ? m1 : up); const double q = d + 0.012 * up;
    u32 i = mb.vert(w.W(s0, y0, q), n0, c); mb.vert(w.W(s1, y0, q), n1, c); mb.vert(w.W(s1, y1, q), n1, c); mb.vert(w.W(s0, y1, q), n0, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// a pane's glass with a lamp of its own behind it: `share` of them lit of an evening, a few all night, no two alike (the red is
// the pane's shade, by which a lit one is brighter or dimmer: gfx.h)
Col glass(int id, double share, double late = 0.25) {
    const double h = hash2(977 + id * 13, id * 7 + 5), t = hash2(id * 31 + 7, id + 3), f = hash2(id, 91);
    Col c = {(u8)m_clamp(34 * (0.6 + 0.75 * f), 0, 62), 40, 46, 255};
    if (h < share) c.a = (u8)(255 * (t < late ? 0.04 + 0.1 * f : 0.22 + 0.6 * f));
    return c;
}
// a window's pane on a wall of colour wallc (the kind of its row: WIN_WORKS, WIN_HOUSE, WIN_FLAT, WIN_SHOP), its sash bars of
// steel (nc lights across, nr up)
void pane(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int kind, Col g, Col wallc) {
    const int m = WIN_PANE + 2 * kind, far = w.t.z * w.n.x - w.t.x * w.n.z > 0 ? 1 : 0;
    const int wc = (int)(wallc.r * 31 / 255.0 + 0.5) << 11 | (int)(wallc.g * 63 / 255.0 + 0.5) << 5 | (int)(wallc.b * 31 / 255.0 + 0.5);
    laid(mb, w, s0, s1, y0, y1, d, 2, Col{g.r, (u8)(wc >> 8), (u8)(wc & 255), g.a}, m + 1 - far, m + far);
}
void window(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int kind, Col wallc, Col g, int nc, int nr) {
    pane(mb, w, s0, s1, y0, y1, d, kind, g, wallc);
    if (!CLOSE) return;
    const double b = 0.03;
    for (int i = 1; i < nc; i++) { const double x = s0 + (s1 - s0) * i / nc; laid(mb, w, x - b, x + b, y0, y1, d, 3, g, WIN_BAR, WIN_BAR); }
    for (int j = 1; j < nr; j++) { const double y = y0 + (y1 - y0) * j / nr; laid(mb, w, s0, s1, y - b, y + b, d, 3, g, WIN_BAR, WIN_BAR); }
}
// a line of lettering on a wall, centred on sc, its feet at y0 (stroke lettering, lettering.h). A wall's s runs from right to
// left as one faces it (plans run clockwise), so the letters are set out against it
void letters(MeshBuilder& mb, const Wall& w0, double sc, double y0, const char* text, double height, double gap, double th, double d, Col c) {
    const Wall w = {w0.W(2 * sc, 0), w0.t * -1.0, w0.n, w0.len};       // (the same plane, measured the other way from twice sc: the middle stays where it is)
    const double u = height / 6; double W = -gap * u, gw;
    for (const char* p = text; *p; p++) { glyph(*p, gw); W += (gw + gap) * u; }
    double pen = sc - W / 2;
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, gw); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = pen + (g[0] - 'a') / 2.0 * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) { du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    face(mb, w.W(pu - eu - hu, y0 + pv - ev - hv, d), w.W(gu + eu - hu, y0 + gv + ev - hv, d), w.W(gu + eu + hu, y0 + gv + ev + hv, d), w.W(pu - eu + hu, y0 + pv - ev + hv, d), c, w.n); }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (gw + gap) * u;
    }
}
// a flat patch of ground cover laid over the ground model, `lift` above it: each corner on its own ground
void drape(MeshBuilder& mb, double ua, double va, double ub, double vb, double uc, double vc, double ud, double vd, double lift, Col c) {
    const double g = GY; GY = 0;
    const V3 a = P(ua, va, ground(ua, va) + lift), b = P(ub, vb, ground(ub, vb) + lift), cc = P(uc, vc, ground(uc, vc) + lift), d = P(ud, vd, ground(ud, vd) + lift);
    GY = g;
    tri(mb, a, b, cc, c, UP); tri(mb, a, cc, d, c, UP);
}
// a pole or post between two points (its four long faces), w square
void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    const V3 d = normalize(b - a);
    V3 p = cross(d, m_abs(d.y) > 0.9 ? V3{1, 0, 0} : UP); p = normalize(p) * (w / 2);
    const V3 q = normalize(cross(d, p)) * (w / 2);
    face(mb, a + p + q, b + p + q, b + p - q, a + p - q, c, p);
    face(mb, a - p + q, b - p + q, b - p - q, a - p - q, scale(c, 0.8), p * -1.0);
    face(mb, a + p + q, b + p + q, b - p + q, a - p + q, scale(c, 0.9), q);
    face(mb, a + p - q, b + p - q, b - p - q, a + p - q, scale(c, 0.7), q * -1.0);
}

// ============================================================================================================================
// Niles Township High School
// ============================================================================================================================
// The frame's origin is the record's point, 20 m behind (east of) the middle of the main range's front; u east, v south.
// Colours from the photographs of April 1993, taken in low sun and toned down [ESTIMATED]
const Col NB = K(0.74, 0.56, 0.38), NB_D = K(0.66, 0.49, 0.33), NST = K(0.80, 0.77, 0.68), NST_D = K(0.69, 0.66, 0.58), NROOF = K(0.31, 0.30, 0.29),
          NDOOR = K(0.27, 0.19, 0.12), NBRONZE = K(0.20, 0.21, 0.19), NCONC = K(0.66, 0.64, 0.59), NWOOD = K(0.44, 0.40, 0.34), NWHITE = K(0.86, 0.86, 0.82),
          CINDER = K(0.30, 0.27, 0.25), TURF = K(0.30, 0.44, 0.21), NIRON = K(0.17, 0.18, 0.18), NLAMP = {242, 228, 180, 18};
const double N_U0 = -20.0, N_U1 = 0.0, N_V0 = -37.5, N_V1 = 40.0, N_VT = 1.25;      // the main range's plan, and its middle (the tower)
const double N_YB = 1.6, N_YP = 14.7, N_YR = 13.7;                                  // the first floor over the ground, the parapet, the roof
const double N_ROW[3][2] = {{2.5, 4.9}, {6.5, 8.9}, {10.5, 12.9}};                  // the three storeys' windows [ESTIMATED]
const double N_SHARE = 0.16;                                                        // rooms lit of an evening [ASSUMED]

// Classroom bays along a wall from s0, n of them `bay` wide: a pair of steel-sashed windows to each storey. On the front they
// stand in a strip of limestone the height of the three storeys between brick piers (the yearbooks' photographs); at the back
// in plain brick over stone sills (the 1950 yearbook's).
void n_bays(MeshBuilder& mb, const Wall& w, double s0, int n, double bay, bool stone, int id) {
    for (int b = 0; b < n; b++) {
        const double c = s0 + (b + 0.5) * bay, hw = 1.9, d = stone ? 0.06 : 0;
        if (stone) { if (CLOSE) block(mb, w, c - hw, c + hw, 2.2, 13.25, 0, 0.06, NST, false); else rect(mb, w, c - hw, c + hw, 2.2, 13.25, 0.03, NST); }
        for (int r = 0; r < 3; r++) for (int k = 0; k < 2; k++) {
            const double a = k ? c + 0.2 : c - 1.68, e = a + 1.48;
            window(mb, w, a, e, N_ROW[r][0], N_ROW[r][1], d, WIN_FLAT, stone ? NST : NB, glass(id * 97 + b * 6 + r * 2 + k, N_SHARE), 3, 4);
            if (!stone && CLOSE) block(mb, w, a - 0.08, e + 0.08, N_ROW[r][0] - 0.14, N_ROW[r][0], 0, 0.07, NST);
        }
        if (CLOSE) for (int k = 0; k < 2; k++) {      // the basement's windows in the stone base (the cafeteria and the shops' level)
            const double a = k ? c + 0.2 : c - 1.68;
            pane(mb, w, a, a + 1.48, 0.45, 1.15, 0.1, WIN_FLAT, glass(id * 97 + b * 6 + 300 + k, 0.08), NST_D);
        }
    }
}
// a wall of the school from the footings to y1: brick over the limestone base, a band of stone under the parapet and its coping
void n_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double y1, bool base = true) {
    rect(mb, w, s0, s1, FY, y1, 0, NB);
    if (!CLOSE) { if (base) rect(mb, w, s0, s1, FY, N_YB, 0.04, NST_D); rect(mb, w, s0, s1, y1 - 0.3, y1, 0.04, NST); return; }
    if (base) block(mb, w, s0, s1, FY, N_YB, 0, 0.1, NST_D, false);
    block(mb, w, s0, s1, y1 - 1.35, y1 - 1.05, 0, 0.05, NST, true);
    block(mb, w, s0, s1, y1 - 0.2, y1, -0.35, 0.08, NST, true);
}
// a tall slit of a window with a carved stone panel over it (the assembly hall's, photographed in 1993)
void n_slit(MeshBuilder& mb, const Wall& w, double sc, double wd, double y0, double y1, int id, bool panel) {
    if (CLOSE) { block(mb, w, sc - wd / 2 - 0.12, sc + wd / 2 + 0.12, y0 - 0.15, y0, 0, 0.08, NST); block(mb, w, sc - wd / 2 - 0.14, sc + wd / 2 + 0.14, y1, y1 + 0.2, 0, 0.1, NST); }
    window(mb, w, sc - wd / 2, sc + wd / 2, y0, y1, 0, WIN_FLAT, NB, glass(id, N_SHARE), 1, (int)((y1 - y0) / 0.75));
    if (panel && CLOSE) { block(mb, w, sc - 0.45, sc + 0.45, y1 + 0.55, y1 + 1.75, 0, 0.06, NST); rect(mb, w, sc - 0.25, sc + 0.25, y1 + 0.75, y1 + 1.55, 0.07, NST_D); }
}
// a tall window of a hall or the gymnasium between stone jambs
void n_tall(MeshBuilder& mb, const Wall& w, double sc, double wd, double y0, double y1, int id) {
    if (CLOSE) { block(mb, w, sc - wd / 2 - 0.25, sc + wd / 2 + 0.25, y0 - 0.2, y1 + 0.25, 0, 0.05, NST, false); }
    else rect(mb, w, sc - wd / 2 - 0.25, sc + wd / 2 + 0.25, y0 - 0.2, y1 + 0.25, 0.03, NST);
    window(mb, w, sc - wd / 2, sc + wd / 2, y0, y1, CLOSE ? 0.05 : 0.03, WIN_WORKS, NST, glass(id, N_SHARE), 3, (int)((y1 - y0) / 0.9));
}

void n_range(MeshBuilder& mb) {
    const Wall ww = wall(N_U0, N_V1, N_U0, N_V0), we = wall(N_U1, N_V0, N_U1, N_V1), wn = wall(N_U0, N_V0, N_U1, N_V0), ws = wall(N_U1, N_V1, N_U0, N_V1);
    n_wall(mb, ww, 0, ww.len, N_YP); n_wall(mb, we, 0, we.len, N_YP); n_wall(mb, wn, 0, wn.len, N_YP); n_wall(mb, ws, 0, ws.len, N_YP);
    lid(mb, N_U0 + 0.35, N_U1 - 0.35, N_V0 + 0.35, N_V1 - 0.35, N_YR, NROOF);
    // the front: six bays either side of the tower, and at each end a plain bay with one narrow window to a storey
    n_bays(mb, ww, 4.25, 6, 4.9, true, 11); n_bays(mb, ww, 43.85, 6, 4.9, true, 12);
    for (int e = 0; e < 2; e++) for (int r = 0; r < 3; r++) {
        const double c = e ? ww.len - 2.1 : 2.1;
        window(mb, ww, c - 0.5, c + 0.5, N_ROW[r][0], N_ROW[r][1], 0, WIN_FLAT, NB, glass(1300 + e * 3 + r, N_SHARE), 1, 4);
        if (CLOSE) block(mb, ww, c - 0.6, c + 0.6, N_ROW[r][0] - 0.14, N_ROW[r][0], 0, 0.07, NST);
    }
    // the back: fifteen bays of paired windows in plain brick [their number from the 1950 yearbook's photograph of part of it]
    n_bays(mb, we, 2.0, 15, 4.9, false, 13);
    if (CLOSE) {
        // canvas awnings over the first-floor windows of the offices behind the tower (the 1950 yearbook) [their extent ASSUMED]
        for (int b = 5; b < 10; b++) for (int k = 0; k < 2; k++) {
            const double c = 2.0 + (b + 0.5) * 4.9, a = k ? c + 0.2 : c - 1.68, e = a + 1.48;
            face(mb, we.W(a - 0.1, 4.85, 0.05), we.W(e + 0.1, 4.85, 0.05), we.W(e + 0.1, 3.95, 0.95), we.W(a - 0.1, 3.95, 0.95), K(0.84, 0.82, 0.72), we.n + UP);
            for (int q = 0; q < 2; q++) { const double s = q ? e + 0.1 : a - 0.1; tri(mb, we.W(s, 4.85, 0.05), we.W(s, 3.95, 0.05), we.W(s, 3.95, 0.95), K(0.76, 0.74, 0.66), we.t * (q ? 1.0 : -1.0)); }
        }
        // the ends' stair windows, over the corner entrances [ASSUMED from the photograph of 1987]
        for (int e = 0; e < 2; e++) { const Wall& w = e ? ws : wn; const double c = e ? w.len - 3.2 : 3.2;
            for (int r = 1; r < 3; r++) window(mb, w, c - 0.8, c + 0.8, N_ROW[r][0], N_ROW[r][1], 0, WIN_FLAT, NB, glass(1400 + e * 3 + r, N_SHARE), 2, 4); }
    }
}
// The tower: brick piers and three strips of windows over the three doors, a fluted limestone crown (the yearbooks of 1939 and
// 1950; the photograph of 1993). 10.2 m wide and 20.3 m high [ESTIMATED from the photographs]
void n_tower(MeshBuilder& mb) {
    const double HW = 5.1, UP0 = -21.8, UW = -21.45, UB = -12.8, YT = 17.6, YC = 20.3;
    box(mb, UW, UB, N_VT - HW, N_VT + HW, FY, YT, NB, NROOF);
    const Wall wf = wall(UW, N_VT + HW, UW, N_VT - HW);
    const double pier[4][2] = {{0, 1.7}, {3.23, 4.33}, {5.87, 6.97}, {8.5, 10.2}};
    // After dark the steps and the stone about the three doors stand in the light of the lamps on the steps, and the three
    // strips of windows are lit from within. (The yearbooks' night photographs of 1939 and 1950 show the whole tower floodlit
    // and every room lit, for the photograph or an evening's occasion; an ordinary night is ASSUMED to have had the lamps alone.)
    const int LAMPLIT = 70; const double YL = 5.6;
    if (CLOSE) {
        for (int i = 0; i < 4; i++) {
            const Col pc = i == 0 || i == 3 ? NB : scale(NB, 1.04);
            block(mb, wf, pier[i][0], pier[i][1], FY, YT, 0, 0.35, pc, false);
            block(mb, wf, pier[i][0] - 0.06, pier[i][1] + 0.06, YT, YT + 0.45, 0, 0.42, NST, true);
        }
        for (int i = 0; i < 3; i++) {     // a strip: stone, the door under its round hood, a window of one storey, a bronze panel, a window of two
            const double a = pier[i][1], e = pier[i + 1][0], c = (a + e) / 2;
            FLOOD = LAMPLIT; rect(mb, wf, a, e, N_YB, YL, 0.01, NST);
            FLOOD = 0; rect(mb, wf, a, e, YL, YT, 0.01, NST);
            rect(mb, wf, a + 0.12, e - 0.12, N_YB, 4.25, 0.04, NDOOR); rect(mb, wf, c - 0.03, c + 0.03, N_YB, 4.25, 0.06, NBRONZE);
            for (int q = 0; q < 2; q++) pane(mb, wf, (q ? c + 0.1 : a + 0.3), (q ? e - 0.3 : c - 0.1), 2.7, 3.9, 0.05, WIN_FLAT, glass(1500 + i * 2 + q, 1, 1), NDOOR);
            window(mb, wf, a + 0.12, e - 0.12, 5.9, 9.0, 0.02, WIN_FLAT, NST, glass(1510 + i, 1, 1), 2, 4);
            rect(mb, wf, a + 0.12, e - 0.12, 9.0, 9.9, 0.04, NBRONZE);
            window(mb, wf, a + 0.12, e - 0.12, 9.9, 16.6, 0.02, WIN_FLAT, NST, glass(1520 + i, 1, 1), 2, 8);
            FLOOD = LAMPLIT;
            // the hood over the door: half a round slab of stone
            const int n = 6; const double r = 0.95, y0 = 4.45, y1 = 4.85;
            for (int k = 0; k < n; k++) {
                const double a0 = PI * k / n, a1 = PI * (k + 1) / n;
                const V3 p0 = wf.W(c - r * m_cos(a0), y0, 0.01 + r * m_sin(a0)), p1 = wf.W(c - r * m_cos(a1), y0, 0.01 + r * m_sin(a1));
                face(mb, p0, p1, p1 + UP * (y1 - y0), p0 + UP * (y1 - y0), NST, wf.t * -m_cos((a0 + a1) / 2) + wf.n * m_sin((a0 + a1) / 2));
                tri(mb, wf.W(c, y1, 0.01), p0 + UP * (y1 - y0), p1 + UP * (y1 - y0), scale(NST, 1.04), UP);
                tri(mb, wf.W(c, y0, 0.01), p0, p1, scale(NST, 0.6), UP * -1.0);
            }
        }
    } else rect(mb, wf, 0, wf.len, N_YB, YT, 0.3, NB);
    // the crown: a block of limestone set a little back, fluted, stepped up over the middle
    FLOOD = 0;
    box(mb, UW + 0.15, UB - 0.15, N_VT - HW + 0.25, N_VT + HW - 0.25, YT, YC - 0.55, NST, NROOF);
    box(mb, UW + 0.15, UB - 0.15, N_VT - 3.3, N_VT + 3.3, YC - 0.55, YC, NST, NROOF);
    if (CLOSE) {
        const Wall wc[4] = {wall(UW + 0.15, N_VT + HW - 0.25, UW + 0.15, N_VT - HW + 0.25), wall(UW + 0.15, N_VT - HW + 0.25, UB - 0.15, N_VT - HW + 0.25),
                            wall(UB - 0.15, N_VT - HW + 0.25, UB - 0.15, N_VT + HW - 0.25), wall(UB - 0.15, N_VT + HW - 0.25, UW + 0.15, N_VT + HW - 0.25)};
        for (int f = 0; f < 4; f++) {
            const int nf = (int)(wc[f].len / 0.86); const double st = wc[f].len / nf;
            for (int q = 0; q < nf; q++) block(mb, wc[f], q * st + st * 0.22, (q + 1) * st - st * 0.22, YT + 0.35, YC - 0.85, 0, 0.1, scale(NST, 1.05), true);
        }
    }
    FLOOD = 0;
    if (!CLOSE) return;
    // the steps up to the doors between their cheek walls, a lamp standard of stone on each (the 1939 yearbook)
    FLOOD = LAMPLIT;
    box(mb, UP0 - 2.4, UP0, N_VT - 4.7, N_VT + 4.7, FY, N_YB, NCONC, NCONC);
    for (int k = 1; k <= 13; k++) box(mb, UP0 - 2.4 - 0.34 * k, UP0 - 2.4 - 0.34 * (k - 1), N_VT - 4.7, N_VT + 4.7, FY, N_YB - 0.16 * k, scale(NCONC, 0.97), NCONC);      // (the lowest lie in the ground where it stands higher)
    for (int sd = -1; sd <= 1; sd += 2) {
        const double va = N_VT + sd * 4.7, vb = N_VT + sd * 5.65, v0 = m_min(va, vb), v1 = m_max(va, vb), vc = (va + vb) / 2;
        FLOOD = 0;
        box(mb, UP0 - 5.9, UP0, v0, v1, FY, 2.1, NB_D, NST); box(mb, UP0 - 6.0, UP0, v0 - 0.06, v1 + 0.06, 2.1, 2.3, NST, NST);
        box(mb, UP0 - 5.75, UP0 - 5.05, vc - 0.35, vc + 0.35, 2.3, 2.75, NST, NST); box(mb, UP0 - 5.65, UP0 - 5.15, vc - 0.25, vc + 0.25, 2.75, 4.9, NST, NST);
        for (int q = 0; q < 4; q++) { const double du = q & 1 ? 0.36 : -0.36, dv = q & 2 ? 0.36 : -0.36;       // four lanterns about the shaft's head
            box(mb, UP0 - 5.4 + du - 0.13, UP0 - 5.4 + du + 0.13, vc + dv - 0.13, vc + dv + 0.13, 4.2, 4.95, NLAMP, NLAMP); }
        box(mb, UP0 - 5.7, UP0 - 5.1, vc - 0.3, vc + 0.3, 4.9, 5.05, NST, NST); box(mb, UP0 - 5.55, UP0 - 5.25, vc - 0.15, vc + 0.15, 5.05, 5.45, NST, NST);
        FLOOD = LAMPLIT;
    }
    FLOOD = 0;
    // the walk from the steps towards Lincoln Avenue, laid over the lawn [its length ASSUMED: 36 m of it]
    for (int k = 0; k < 6; k++) { const double a = UP0 - 5.0 - 6.0 * k, b = a - 6.0;
        drape(mb, a, N_VT - 4.0, b, N_VT - 4.0, b, N_VT + 4.0, a, N_VT + 4.0, 0.07, k % 2 ? NCONC : scale(NCONC, 0.97)); }
}
// An entrance set cornerwise in the angle between the range's end and the hall or the gymnasium set back from it: a low block
// across the corner, lettered over its door's curved canopy, and the stair behind it rising above (the photograph of 1987, of
// the south one; the north one is ASSUMED like it). (cu, cv) the angle; dir +1 south of the range, -1 north
void n_corner(MeshBuilder& mb, double cu, double cv, double dir, int id) {
    auto V = [&](double dv) { return cv + dir * dv; };
    // (corners in order round the plan: clockwise as a map shows them for the south one)
    double a[5][2] = {{cu, V(0)}, {cu, V(9.5)}, {cu - 3.0, V(9.5)}, {cu - 9.5, V(3.0)}, {cu - 9.5, V(0)}};
    double b[5][2] = {{cu, V(0)}, {cu, V(6.2)}, {cu - 2.0, V(6.2)}, {cu - 6.2, V(2.0)}, {cu - 6.2, V(0)}};
    prism(mb, a, 5, FY, 4.9, NB, NROOF); prism(mb, b, 5, 4.9, 9.4, NB, NROOF);
    if (!CLOSE) return;
    const Wall w = dir > 0 ? wall(cu - 3.0, V(9.5), cu - 9.5, V(3.0)) : wall(cu - 9.5, V(3.0), cu - 3.0, V(9.5));       // the face across the corner
    const double c = w.len / 2;
    block(mb, w, 0, w.len, FY, 0.9, 0, 0.1, NST_D, false); block(mb, w, 0, w.len, 4.7, 4.9, -0.3, 0.08, NST, true);
    rect(mb, w, c - 1.7, c + 1.7, 0.5, 2.9, 0.03, NDOOR);
    for (int q = 0; q < 3; q++) pane(mb, w, c - 1.55 + q * 1.1, c - 0.65 + q * 1.1, 1.3, 2.6, 0.04, WIN_FLAT, glass(id + q, 1, 1), NDOOR);
    block(mb, w, c - 3.1, c + 3.1, 2.95, 3.3, 0, 1.5, NST, true);                       // the canopy [drawn straight: it is curved]
    block(mb, w, c - 2.6, c + 2.6, FY, 0.5, 0, 2.2, NCONC, false); block(mb, w, c - 2.9, c + 2.9, FY, 0.25, 2.2, 2.6, NCONC, false);
    letters(mb, w, c, 4.08, "NILES TOWNSHIP", 0.36, 1.1, 0.07, 0.04, NWHITE);
    letters(mb, w, c, 3.52, "HIGH SCHOOL", 0.36, 1.1, 0.07, 0.04, NWHITE);
    for (int sd = -1; sd <= 1; sd += 2) window(mb, w, c + sd * 3.6 - 0.45, c + sd * 3.6 + 0.45, 1.3, 2.9, 0, WIN_FLAT, NB, glass(id + 5 + sd, N_SHARE), 1, 3);
}
// The assembly hall at the north end (17.5 by 31.5 m, 13 m [ESTIMATED]): its Mulford Street face as photographed in 1993 (four
// slits under carved panels, the doors under a stone canopy); its west face ASSUMED like the gymnasium's
void n_hall(MeshBuilder& mb) {
    const double u0 = -7.5, u1 = 10.0, v0 = -69.0, v1 = N_V0, Y = 13.0;
    const Wall wn = wall(u0, v0, u1, v0), we = wall(u1, v0, u1, v1), ww = wall(u0, v1, u0, v0), ws = wall(u1, v1, N_U1, v1);
    n_wall(mb, wn, 0, wn.len, Y); n_wall(mb, we, 0, we.len, Y); n_wall(mb, ww, 0, ww.len, Y); n_wall(mb, ws, 0, ws.len, Y);
    lid(mb, u0 + 0.35, u1 - 0.35, v0 + 0.35, v1, Y - 0.9, NROOF);
    for (int i = 0; i < 4; i++) n_slit(mb, wn, 2.4 + i * 4.23, 0.8, 2.4, 10.4, 1600 + i, true);
    for (int i = 0; i < 3; i++) n_tall(mb, ww, 13.6 + i * 5.2, 2.5, 4.0, 10.2, 1610 + i);
    n_slit(mb, ww, ww.len - 2.6, 0.8, 2.4, 10.4, 1615, false);
    if (!CLOSE) return;
    const double c = wn.len / 2;
    rect(mb, wn, c - 1.9, c + 1.9, 0.3, 2.9, 0.03, NDOOR);
    for (int q = 0; q < 3; q++) pane(mb, wn, c - 1.7 + q * 1.2, c - 0.7 + q * 1.2, 1.1, 2.6, 0.04, WIN_FLAT, glass(1620 + q, 1, 1), NDOOR);
    block(mb, wn, c - 2.6, c + 2.6, 3.0, 4.2, 0, 1.2, NST, true); block(mb, wn, c - 2.9, c + 2.9, FY, 0.3, 0, 2.4, NCONC, false);
    for (int r = 0; r < 2; r++) for (int i = 0; i < 3; i++)       // the stage's end towards the court [ASSUMED]
        window(mb, we, 5.0 + i * 9.0, 6.6 + i * 9.0, 2.6 + r * 4.6, 4.8 + r * 4.6, 0, WIN_FLAT, NB, glass(1630 + r * 3 + i, N_SHARE), 2, 3);
}
// The gymnasium over the pool at the south end (48 by 29.6 m, 10.5 m): its west face from the 1950 yearbook (three tall windows
// and a slit); its south and east faces ASSUMED
void n_gym(MeshBuilder& mb) {
    const double u0 = -8.0, u1 = 40.0, v0 = N_V1, v1 = 69.6, Y = 10.5;
    const Wall ww = wall(u0, v1, u0, v0), wsw = wall(u1, v1, u0, v1), we = wall(u1, v0, u1, v1), wn = wall(N_U1, v0, u1, v0);
    n_wall(mb, ww, 0, ww.len, Y); n_wall(mb, wsw, 0, wsw.len, Y); n_wall(mb, we, 0, we.len, Y); n_wall(mb, wn, 0, wn.len, Y);
    lid(mb, u0 + 0.35, u1 - 0.35, v0, v1 - 0.35, Y - 0.9, NROOF);
    for (int i = 0; i < 3; i++) n_tall(mb, ww, 5.0 + i * 5.2, 2.6, 3.8, 8.4, 1700 + i);
    n_slit(mb, ww, 2.0, 0.8, 2.4, 8.4, 1705, false);
    for (int i = 0; i < 8; i++) n_tall(mb, wsw, 4.0 + i * 5.7, 2.8, 4.4, 8.6, 1710 + i);
    for (int i = 0; i < 6; i++) n_tall(mb, wn, 4.5 + i * 6.2, 2.8, 4.4, 8.6, 1720 + i);
    if (!CLOSE) return;
    for (int i = 0; i < 8; i++) pane(mb, wsw, 3.2 + i * 5.7, 4.8 + i * 5.7, 0.5, 1.3, 0.1, WIN_FLAT, glass(1730 + i, 0.1), NST_D);      // the pool's windows in the base
    rect(mb, we, we.len / 2 - 1.2, we.len / 2 + 1.2, 0.2, 2.6, 0.03, NDOOR);
    // the ladder to the roof on the west wall (the photograph of 1987)
    for (int q = 0; q < 2; q++) bar(mb, ww.W(ww.len - 1.2 + q * 0.45, 3.0, 0.15), ww.W(ww.len - 1.2 + q * 0.45, Y + 0.9, 0.15), 0.05, NIRON);
}
// The boiler house behind the range and its chimney: their place and size from the 1938-39 air photograph (a roof 19 by 7 m in
// the gymnasium's shadow, the chimney's own shadow running north-north-west from it) [ESTIMATED; the chimney's height from its
// standing just over the roof in the photographs of the front]
void n_boiler(MeshBuilder& mb) {
    box(mb, 11.0, 30.0, 23.0, 30.0, FY, 6.5, NB, NROOF);
    const Wall w = wall(11.0, 23.0, 30.0, 23.0);
    for (int i = 0; i < 4; i++) window(mb, w, 1.6 + i * 4.4, 3.8 + i * 4.4, 1.8, 5.0, 0, WIN_WORKS, NB, glass(1800 + i, 0.5), 3, 4);
    box(mb, 23.9, 26.1, 20.8, 23.0, FY, 21.2, NB_D, NB_D);
    if (CLOSE) { box(mb, 23.8, 26.2, 20.7, 23.1, 20.6, 20.9, NST, NST); box(mb, 23.8, 26.2, 20.7, 23.1, 21.2, 22.0, NB_D, K(0.10, 0.10, 0.10)); }
    else box(mb, 23.9, 26.1, 20.8, 23.0, 21.2, 22.0, NB_D, NB_D);
    smoke_from(P(25.0, 21.9, 22.0), 0.84, SMOKE_BOILER);
}
// the flag on a pole's head at y, flying towards +t
void flag(MeshBuilder& mb, V3 top, V3 t, double wd, double ht) {
    for (int k = 0; k < 7; k++) face(mb, top + UP * (-ht * k / 7), top + t * wd + UP * (-ht * k / 7), top + t * wd + UP * (-ht * (k + 1) / 7), top + UP * (-ht * (k + 1) / 7), k % 2 ? K(0.86, 0.86, 0.84) : K(0.66, 0.13, 0.15), cross(t, UP));
    face(mb, top + cross(t, UP) * 0.01, top + t * (wd * 0.42) + cross(t, UP) * 0.01, top + t * (wd * 0.42) + UP * (-ht * 4 / 7) + cross(t, UP) * 0.01, top + UP * (-ht * 4 / 7) + cross(t, UP) * 0.01, K(0.14, 0.18, 0.36), cross(t, UP));
    face(mb, top - cross(t, UP) * 0.01, top + t * (wd * 0.42) - cross(t, UP) * 0.01, top + t * (wd * 0.42) + UP * (-ht * 4 / 7) - cross(t, UP) * 0.01, top + UP * (-ht * 4 / 7) - cross(t, UP) * 0.01, K(0.14, 0.18, 0.36), cross(UP, t));
}
// The flagpole in the court behind the range, on a base of steps (the 1950 yearbook; it still stands) [its place ESTIMATED]
void n_flagpole(MeshBuilder& mb) {
    const double u = 27.0, v = N_VT - 12.0; GY = ground(u, v);
    const double r0[2] = {2.4, 2.4}, y0[2] = {FY, 0.25}, r1[2] = {1.7, 1.7}, y1[2] = {0.25, 0.5}, r2[2] = {1.0, 1.0}, y2[2] = {0.5, 1.3};
    lathe(mb, u, v, r0, y0, 2, 8, NCONC); lathe(mb, u, v, r1, y1, 2, 8, NCONC); lathe(mb, u, v, r2, y2, 2, 8, NST);
    for (int k = 0; k < 3; k++) { const double r = k == 0 ? 2.4 : k == 1 ? 1.7 : 1.0, y = k == 0 ? 0.25 : k == 1 ? 0.5 : 1.3;
        for (int i = 0; i < 8; i++) { const double a0 = 2 * PI * i / 8, a1 = 2 * PI * (i + 1) / 8; tri(mb, P(u, v, y), P(u + r * m_cos(a0), v + r * m_sin(a0), y), P(u + r * m_cos(a1), v + r * m_sin(a1), y), k == 2 ? NST : NCONC, UP); } }
    const double rp[2] = {0.11, 0.05}, yp[2] = {1.3, 21.0}; lathe(mb, u, v, rp, yp, 2, 6, NWHITE);
    if (CLOSE) flag(mb, P(u, v, 20.8), normalize(H(1.0, 0.35)), 2.7, 1.5);
    GY = 0;
}
// The athletic field (the 1938-39 air photograph: a quarter-mile track 73 by 173.5 m lying north and south, its middle 189 m
// east and 8 m south of the record's point; the 1950 yearbook: the football field within it, floodlights on poles along both
// sides, a low stand on the east side). Each part stands on the ground model's own height.
// [ESTIMATED: the stand's size, the poles' number, height and places; the goal posts at the end lines]
void n_field(MeshBuilder& mb) {
    const double FU = 188.7, FV = 7.7, RO = 36.5, RI = 29.5, SL = 50.25, LIFT = 0.16;
    {
        // the straights: the field in strips between the track's two bands
        const int nv = 10, nu = 6;
        for (int j = 0; j < nv; j++) {
            const double va = FV - SL + 2 * SL * j / nv, vb = FV - SL + 2 * SL * (j + 1) / nv;
            for (int sd = -1; sd <= 1; sd += 2) drape(mb, FU + sd * RI, va, FU + sd * RO, va, FU + sd * RO, vb, FU + sd * RI, vb, LIFT, CINDER);
            for (int i = 0; i < nu; i++) { const double ua = FU - RI + 2 * RI * i / nu, ub = FU - RI + 2 * RI * (i + 1) / nu;
                drape(mb, ua, va, ub, va, ub, vb, ua, vb, LIFT, j % 2 ? TURF : scale(TURF, 0.97)); }
        }
        // the two round ends
        const int ns = 12; const double rr[5] = {0, 10, 20, RI, RO};
        for (int e = -1; e <= 1; e += 2) for (int k = 0; k < ns; k++) {
            const double a0 = PI * k / ns, a1 = PI * (k + 1) / ns, vc = FV + e * SL;
            for (int q = 0; q < 4; q++) {
                const double ra = rr[q], rb = rr[q + 1];
                drape(mb, FU + ra * m_cos(a0), vc + e * ra * m_sin(a0), FU + rb * m_cos(a0), vc + e * rb * m_sin(a0), FU + rb * m_cos(a1), vc + e * rb * m_sin(a1), FU + ra * m_cos(a1), vc + e * ra * m_sin(a1),
                      LIFT, q == 3 ? CINDER : TURF);
            }
        }
    }
    // the goal posts of the football field, at its end lines (120 yards apart)
    for (int e = -1; e <= 1; e += 2) {
        const double v = FV + e * 54.86; GY = ground(FU, v);
        for (int sd = -1; sd <= 1; sd += 2) bar(mb, P(FU + sd * 2.82, v, FY), P(FU + sd * 2.82, v, 6.1), 0.13, NWHITE);
        bar(mb, P(FU - 2.82, v, 3.05), P(FU + 2.82, v, 3.05), 0.13, NWHITE);
    }
    // the floodlights: four wooden poles a side, a bank of lamps on a crossarm at the head of each (not lit: no game tonight)
    for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 4; k++) {
        const double u = FU + sd * (sd > 0 ? 47.0 : 40.5), v = FV - 60 + 40 * k; GY = ground(u, v);
        const double rp[2] = {0.2, 0.12}, yp[2] = {FY, 17.5}; lathe(mb, u, v, rp, yp, 2, 6, K(0.33, 0.27, 0.21));
        bar(mb, P(u, v - 1.6, 17.0), P(u, v + 1.6, 17.0), 0.14, K(0.33, 0.27, 0.21));
        if (CLOSE) { bar(mb, P(u, v - 1.6, 16.1), P(u, v + 1.6, 16.1), 0.12, K(0.33, 0.27, 0.21));
            for (int r = 0; r < 2; r++) for (int q = 0; q < 4; q++) { const double vq = v - 1.35 + 0.9 * q, y = 17.25 - 0.9 * r, uq = u - sd * 0.3;
                box(mb, uq - 0.2, uq + 0.2, vq - 0.26, vq + 0.26, y - 0.26, y + 0.26, K(0.62, 0.63, 0.62), K(0.5, 0.5, 0.5)); } }
    }
    // the stand on the east side: eight rows of planks on a timber frame, 72 m long
    {
        const double u0 = FU + 38.6, v0 = FV - 36, v1 = FV + 36; GY = ground_over(u0, u0 + 6.8, v0, v1);
        for (int r = 0; r < 8; r++) box(mb, u0 + r * 0.85, u0 + (r + 1) * 0.85, v0, v1, r ? 0.45 + (r - 1) * 0.38 : FY, 0.45 + r * 0.38, r % 2 ? NWOOD : scale(NWOOD, 0.92), scale(NWOOD, 1.1));
        // (its back is open timber: posts, two rails and a top rail)
        for (int k = 0; k <= 12; k++) bar(mb, P(u0 + 6.85, v0 + (v1 - v0) * k / 12, FY), P(u0 + 6.85, v0 + (v1 - v0) * k / 12, 4.1), 0.16, NWOOD);
        for (int k = 0; k < 3; k++) bar(mb, P(u0 + 6.85, v0, 1.3 + 1.4 * k), P(u0 + 6.85, v1, 1.3 + 1.4 * k), 0.12, NWOOD);
        for (int k = 0; k <= 12; k++) bar(mb, P(u0 + 0.4, v0 + (v1 - v0) * k / 12, 0.3), P(u0 + 6.85, v0 + (v1 - v0) * k / 12, 3.0), 0.14, scale(NWOOD, 0.9));
    }
    GY = 0;
}
// The court behind the range: gravel where the cars stand along the building and round the flagpole (the 1950 yearbook; bare
// ground on the 1938-39 photograph) [its extent ESTIMATED: out to the drive 50 m behind the range]
void n_court(MeshBuilder& mb) {
    if (!CLOSE) return;
    const Col gravel = K(0.47, 0.44, 0.37);
    for (int i = 0; i < 6; i++) for (int j = 0; j < 8; j++) {
        const double ua = 0.4 + 8.2 * i, ub = ua + 8.2, va = N_V0 + 0.5 + 7.4 * j, vb = va + 7.4;
        if (ub > 10.5 && va < 30.5 && vb > 20.0 && ua < 30.5) continue;       // (the boiler house stands here)
        drape(mb, ua, va, ub, va, ub, vb, ua, vb, 0.09, gravel);
    }
}
void niles_high(MeshBuilder& mb) {
    GY = ground_over(N_U0 - 3.0, N_U0, N_VT - 20.0, N_VT + 20.0) + 0.1;      // the building's level: the lawn's before the front's middle, and a little over
    n_range(mb); n_tower(mb); n_hall(mb); n_gym(mb);
    n_corner(mb, -8.0, N_V1, 1, 1900); n_corner(mb, -7.5, N_V0, -1, 1910);
    n_boiler(mb); GY = 0;
    n_court(mb); n_flagpole(mb); n_field(mb);
}

// ============================================================================================================================
// G. D. Searle & Co.
// ============================================================================================================================
// The frame's origin is the middle of the first storey's plan; u east, v south: the front is the north side (v = -19.05).
const Col SW_ = K(0.93, 0.93, 0.90), SW_D = K(0.86, 0.86, 0.83), SSTONE = K(0.80, 0.78, 0.71), SROOF = K(0.34, 0.33, 0.32), SCONC = K(0.68, 0.67, 0.62),
          SDARK = K(0.14, 0.15, 0.17), SLEAF = K(0.19, 0.34, 0.16), SBARK = K(0.30, 0.24, 0.18), SDOOR = K(0.20, 0.22, 0.24);
const double S_B = 7.62, S_HU = 41.9, S_HV = 19.05;                         // the bay (25 ft); half the first storey's plan
const double S_Y1 = 5.3, S_Y2 = 9.1, S_Y3 = 12.7, S_YT = 13.5;              // the three storeys' parapets and the tower's (lidar, 2022)
const double S_V2 = -S_HV + 7.5;                                            // the upper storeys' front wall, set back from the first's (lidar: 7.5 m)
const double S_UT = S_HU - 7.85 * S_B, S_VT = -S_HV + 3.5, S_RT = 6.1;      // the tower's middle and radius (the plans; lidar: 12 m across, 2.5 m out of the front)

// A ribbon of glass along a wall from s0 to s1, y0 to y1, broken by a white pier at every column (each `bay` from s = at0); a
// stone sill and head; each bay's glass its own room behind
void s_ribbon(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double at0, int id, double share, bool trim = true) {
    if (s1 - s0 < 0.6) return;
    if (!CLOSE) { rect(mb, w, s0, s1, y0, y1, 0.03, SDARK); return; }
    if (trim) { block(mb, w, s0, s1, y0 - 0.14, y0, 0, 0.07, SSTONE, true); block(mb, w, s0, s1, y1, y1 + 0.12, 0, 0.07, SSTONE, true); }
    for (int k = (int)m_floor((s0 - at0) / S_B); k * S_B + at0 < s1; k++) {
        const double a = m_max(s0, at0 + k * S_B + 0.22), e = m_min(s1, at0 + (k + 1) * S_B - 0.22);
        if (e - a < 0.5) continue;
        const Col g = glass(id * 211 + k, share);
        pane(mb, w, a, e, y0, y1, 0, WIN_SHOP, g, SW_);
        const int nb = (int)m_max(1.0, (e - a) / 1.25 + 0.5);
        for (int q = 1; q < nb; q++) { const double x = a + (e - a) * q / nb; laid(mb, w, x - 0.035, x + 0.035, y0, y1, 0, 3, g, WIN_BAR + 1, WIN_BAR + 1); }      // (white-painted bars)
    }
}
// a slab standing out of a wall the length of it from s0 to s1 (a sunshade, an eave)
void s_shade(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double out) {
    if (CLOSE) block(mb, w, s0, s1, y0, y1, 0, out, SW_, true); else rect(mb, w, s0, s1, y0, y1, 0.05, SW_);
}
// a young tree of the rows planted along the walls (the photographs of 1943): a stem and a small round head
void s_tree(MeshBuilder& mb, double u, double v, int id) {
    const double g = GY; GY = ground(u, v);
    const double h = 2.3 + 0.5 * hash2(id, 3), r = 0.62 + 0.14 * hash2(id, 5);
    bar(mb, P(u, v, -0.6), P(u, v, h - r * 0.8), 0.09, SBARK);
    const double rr[4] = {0.05, r, r * 0.8, 0.05}, yy[4] = {h - r, h - r * 0.35, h + r * 0.45, h + r * 0.9};
    lathe(mb, u, v, rr, yy, 4, 6, scale(SLEAF, 0.9 + 0.25 * hash2(id, 9)));
    GY = g;
}
void searle(MeshBuilder& mb) {
    // (its level: the lawn's along the front and a little over. Under today's larger building the ground model swells by 0.6 m
    // towards the south-west, which is not the ground of 1950)
    GY = ground_over(-S_HU, S_HU, -S_HV - 1.0, -S_HV + 1.0) + 0.2;
    const double B = S_B, HU = S_HU, HV = S_HV;
    const double u2w = -HU + B, u2e = HU - B, u3e = HU - 4 * B, vn = HV - B;      // the second storey's ends, the third's east end, the notch and the third's rear
    // ---- the first storey: a high, all but windowless floor over an "English" basement, a narrow ribbon at eye level ----
    const Wall n1 = wall(-HU, -HV, HU, -HV), e1 = wall(HU, -HV, HU, HV), s1 = wall(HU, HV, -HU, HV), w1 = wall(-HU, HV, -HU, -HV);
    const Wall* ws1[4] = {&n1, &e1, &s1, &w1};
    for (int i = 0; i < 4; i++) {
        const Wall& w = *ws1[i]; const bool rear = i == 2;
        rect(mb, w, 0, w.len, FY, S_Y1, 0, i == 3 ? SW_D : SW_);
        if (rear) { rect(mb, w, B, w.len - 2 * B, S_Y1, S_Y2, 0, SW_);                 // (the second storey's rear wall stands on the first's)
            if (CLOSE) { block(mb, w, 0, B, S_Y1 - 0.18, S_Y1, -0.3, 0.06, SSTONE, true); block(mb, w, w.len - 2 * B, w.len, S_Y1 - 0.18, S_Y1, -0.3, 0.06, SSTONE, true); block(mb, w, B, w.len - 2 * B, S_Y2 - 0.16, S_Y2, -0.3, 0.05, SSTONE, true); } }
        else if (CLOSE) block(mb, w, 0, w.len, S_Y1 - 0.18, S_Y1, -0.3, 0.06, SSTONE, true);
        const double ta = S_UT - 5.9 + HU, tb = S_UT + 5.9 + HU;            // the tower's place in the front
        for (int part = 0; part < (i == 0 ? 2 : 1); part++) {
            double a = 0.4, b = w.len - 0.4;
            if (i == 0) { if (part == 0) b = ta; else a = tb; }
            if (i == 1) b = w.len - 9.0;                                    // (the loading doors take the east end's last bay)
            s_ribbon(mb, w, a, b, 2.45, 3.05, 0, 20 + i * 3 + part, 0.3);
            s_ribbon(mb, w, a, b, 0.35, 0.9, 0, 40 + i * 3 + part, 0.12, false);
        }
    }
    lid(mb, -HU + 0.3, HU - 0.3, -HV + 0.3, HV - 0.3, S_Y1 - 0.25, SROOF);
    if (CLOSE) {      // the loading doors under their canopy, at the east end towards the rear (the first-floor plan: loading, shipping)
        for (int q = 0; q < 2; q++) rect(mb, e1, e1.len - 8.4 + q * 4.0, e1.len - 5.2 + q * 4.0, 1.1, 4.0, 0.03, SDOOR);
        block(mb, e1, e1.len - 9.0, e1.len - 0.6, 4.15, 4.35, 0, 2.2, SW_, true); block(mb, e1, e1.len - 9.0, e1.len - 0.6, FY, 1.1, 0, 1.6, SCONC, false);
    }
    // ---- the second storey: back one bay from the front and the two ends, flush with the rear but for a bay's notch at its
    // south-west corner (the plans); laboratories and the library behind a band of windows, the works behind blank walls ----
    {
        const Wall n2 = wall(u2w, S_V2, u2e, S_V2), e2 = wall(u2e, S_V2, u2e, HV), w2 = wall(u2w, vn, u2w, S_V2), na = wall(u2w + B, HV, u2w + B, vn), nb = wall(u2w + B, vn, u2w, vn);
        rect(mb, n2, 0, n2.len, S_Y1 - 0.3, S_Y2, 0, SW_); rect(mb, e2, 0, e2.len, S_Y1 - 0.3, S_Y2, 0, SW_); rect(mb, w2, 0, w2.len, S_Y1 - 0.3, S_Y2, 0, SW_D);
        rect(mb, na, 0, na.len, S_Y1 - 0.3, S_Y2, 0, SW_D); rect(mb, nb, 0, nb.len, S_Y1 - 0.3, S_Y2, 0, SW_);
        lid(mb, u2w + 0.3, u2e - 0.3, S_V2 + 0.3, vn, S_Y2 - 0.25, SROOF); lid(mb, u2w + B, u2e - 0.3, vn, HV - 0.3, S_Y2 - 0.25, SROOF);
        if (CLOSE) { const Wall* cs[5] = {&n2, &e2, &w2, &na, &nb}; for (int i = 0; i < 5; i++) block(mb, *cs[i], 0, cs[i]->len, S_Y2 - 0.16, S_Y2, -0.3, 0.05, SSTONE, true); }
        const double ta = S_UT - S_RT - u2w, tb = S_UT + S_RT - u2w, lab = u3e - u2w;      // along the front: the tower's back, and how far east the laboratories' windows run
        s_ribbon(mb, n2, 0.4, ta, 6.3, 8.0, 0, 60, 0.45); s_ribbon(mb, n2, tb, lab, 6.3, 8.0, 0, 61, 0.45);
        s_shade(mb, n2, 0, lab + 0.6, 8.3, 8.45, 0.85);
        s_ribbon(mb, w2, 0.4, w2.len - 0.4, 6.3, 8.0, 0, 62, 0.45); s_shade(mb, w2, 0, w2.len, 8.3, 8.45, 0.85);
        s_ribbon(mb, na, 0.4, na.len - 0.4, 6.3, 8.0, 0, 63, 0.45); s_ribbon(mb, nb, 0.4, nb.len - 0.4, 6.3, 8.0, 0, 64, 0.45);
        // the rear: round windows in the works' wall (the photograph of the rear, 1943)
        if (CLOSE) for (int q = 0; q < 5; q++) {
            const double sc = 14.0 + q * 9.2, r = 0.55; const Col g = glass(700 + q, 0.4);
            for (int k = 0; k < 8; k++) { const double a0 = 2 * PI * k / 8, a1 = 2 * PI * (k + 1) / 8;
                tri(mb, s1.W(sc, 7.2, 0.03), s1.W(sc + r * m_cos(a0), 7.2 + r * m_sin(a0), 0.03), s1.W(sc + r * m_cos(a1), 7.2 + r * m_sin(a1), 0.03), g, s1.n); }
        }
        // G. D. SEARLE & CO. on the east wall, towards the railway (the same photograph) [its size and place on the wall ESTIMATED]
        if (CLOSE) letters(mb, e2, e2.len - 11.5, 7.0, "G. D. SEARLE & CO.", 1.15, 1.2, 0.2, 0.04, SDARK);
        else rect(mb, e2, e2.len - 20.0, e2.len - 3.0, 7.0, 8.15, 0.04, K(0.62, 0.62, 0.61));
    }
    // ---- the third storey (general offices): over the second's west six bays, a bay short of the rear; windows all round
    // between projecting slabs ----
    {
        const Wall n3 = wall(u2w, S_V2, u3e, S_V2), e3 = wall(u3e, S_V2, u3e, vn), s3 = wall(u3e, vn, u2w, vn), w3 = wall(u2w, vn, u2w, S_V2);
        const Wall* ws[4] = {&n3, &e3, &s3, &w3};
        lid(mb, u2w + 0.3, u3e - 0.3, S_V2 + 0.3, vn - 0.3, S_Y3 - 0.25, SROOF);
        const double ta = S_UT - S_RT - u2w, tb = S_UT + S_RT - u2w;
        for (int i = 0; i < 4; i++) {
            const Wall& w = *ws[i];
            rect(mb, w, 0, w.len, S_Y2 - 0.3, S_Y3, 0, i == 3 ? SW_D : SW_);
            if (CLOSE) block(mb, w, 0, w.len, S_Y3 - 0.14, S_Y3, -0.3, 0.05, SSTONE, true);
            for (int part = 0; part < (i == 0 ? 2 : 1); part++) {
                double a = 0.4, b = w.len - 0.4;
                if (i == 0) { if (part == 0) b = ta; else a = tb; }
                s_ribbon(mb, w, a, b, 9.95, 11.75, 0, 80 + i * 3 + part, 0.4, false);
                const double sa = part == 0 ? (i == 0 ? 0 : -1.2) : tb, sb = i == 0 && part == 0 ? ta : w.len + (i == 0 ? 0 : 1.2);
                s_shade(mb, w, sa, sb, 9.72, 9.9, 0.45); s_shade(mb, w, sa, sb, 10.82, 10.9, 0.8); s_shade(mb, w, sa, sb, 11.95, 12.2, 1.25);
            }
        }
        // the terrace on the second storey's roof east of the offices, under its shelter on posts (the third-floor plan)
        if (CLOSE) {
            const double a = u3e + 3.0, b = u3e + 3.0 + 1.5 * B, c = -3.6, d = 3.6;
            slab(mb, a - 0.4, b + 0.4, c - 0.4, d + 0.4, 11.45, 11.63, SW_);
            for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) bar(mb, P(a + (b - a) * i / 3, j ? d : c, S_Y2 - 0.25), P(a + (b - a) * i / 3, j ? d : c, 11.45), 0.14, SW_D);
        }
        // the chimney, through the offices' roof over the boiler room (the basement plan) [gone today; its height ESTIMATED]
        box(mb, -17.75, -15.85, 8.55, 10.45, S_Y3 - 0.3, 15.9, SW_, SW_);
        box(mb, -17.8, -15.8, 8.5, 10.5, 15.9, 16.5, K(0.30, 0.29, 0.28), K(0.08, 0.08, 0.08));
        smoke_from(P(-16.8, 9.5, 16.5), 0.8, SMOKE_WORKS);
    }
    // ---- the tower: a drum of four storeys half out of the front, slit windows up it, a roof house and the flagpole ----
    {
        const int N = CLOSE ? 20 : 10; const double rc = S_RT / m_cos(PI / N);
        auto pu = [&](double a) { return S_UT + rc * m_sin(a); }; auto pv = [&](double a) { return S_VT - rc * m_cos(a); };
        { const double rd[2] = {S_RT, S_RT}, yd[2] = {FY, S_YT}; lathe(mb, S_UT, S_VT, rd, yd, 2, CLOSE ? 28 : 12, SW_); }      // the drum, round
        if (CLOSE) { const double rs[4] = {S_RT + 0.06, S_RT + 0.06, S_RT - 0.3, S_RT - 0.3}, ys[4] = {S_YT - 0.2, S_YT, S_YT, S_YT - 0.25}; lathe(mb, S_UT, S_VT, rs, ys, 4, 28, SSTONE); }
        for (int k = 0; k < N; k++) {
            const double th = 2 * PI * k / N, a0 = th - PI / N, a1 = th + PI / N;
            const Wall w = wall(pu(a0), pv(a0), pu(a1), pv(a1));
            if (!CLOSE) continue;
            const int kk = k <= N / 2 ? k : k - N;
            if (kk % 2 == 0 && kk >= -4 && kk <= 4) {         // a strip of windows on five faces of the front: lights between white bars
                const double a = w.len / 2 - 0.58, e = w.len / 2 + 0.58;
                rect(mb, w, a - 0.1, e + 0.1, 5.75, 12.85, 0.03, SSTONE);
                for (int q = 0; q < 8; q++) pane(mb, w, a, e, 5.9 + q * 0.86, 5.9 + q * 0.86 + 0.66, 0.03, WIN_FLAT, glass(900 + kk * 9 + q, 1, 0.5), SSTONE);
            }
        }
        const int v0i = mb.v.n; (void)v0i;
        for (int k = 0; k < N; k++) { const double a0 = 2 * PI * k / N - PI / N, a1 = a0 + 2 * PI / N; tri(mb, P(S_UT, S_VT, S_YT - 0.25), P(pu(a0), pv(a0), S_YT - 0.25), P(pu(a1), pv(a1), S_YT - 0.25), SROOF, UP); }
        box(mb, S_UT - S_RT, S_UT + S_RT, S_VT, S_V2 + 0.1, S_Y1 - 0.3, S_YT, SW_, SROOF);          // its back, to the upper storeys' front
        const double rh[2] = {3.3, 3.3}, yh[2] = {S_YT - 0.25, 15.8}; lathe(mb, S_UT, S_VT + 1.6, rh, yh, 2, CLOSE ? 14 : 8, SW_);
        for (int k = 0; k < 14; k++) { const double a0 = 2 * PI * k / 14, a1 = 2 * PI * (k + 1) / 14; tri(mb, P(S_UT, S_VT + 1.6, 15.8), P(S_UT + 3.3 * m_cos(a0), S_VT + 1.6 + 3.3 * m_sin(a0), 15.8), P(S_UT + 3.3 * m_cos(a1), S_VT + 1.6 + 3.3 * m_sin(a1), 15.8), SROOF, UP); }
        if (CLOSE) {
            const double rp[2] = {0.09, 0.04}, yp[2] = {S_YT - 0.25, 23.5}; lathe(mb, S_UT, S_VT - 3.6, rp, yp, 2, 6, SW_);
            flag(mb, P(S_UT, S_VT - 3.6, 23.3), normalize(H(1.0, 0.3)), 2.6, 1.45);
            // the doorway: a vestibule standing out of the drum's foot, steps down to the walk between two low piers
            const double vf = S_VT - S_RT - 1.9;
            box(mb, S_UT - 2.3, S_UT + 2.3, vf, S_VT - 5.4, FY, 4.1, SW_, SROOF);
            const Wall wd = wall(S_UT - 2.3, vf, S_UT + 2.3, vf);
            rect(mb, wd, 0.5, 4.1, 1.2, 3.7, 0.03, SDOOR);
            for (int q = 0; q < 2; q++) pane(mb, wd, 0.7 + q * 1.75, 2.15 + q * 1.75, 1.3, 3.55, 0.04, WIN_FLAT, glass(990 + q, 1, 1), SDOOR);
            block(mb, wd, -0.3, 4.9, 4.1, 4.3, -0.2, 0.5, SSTONE, true);
            for (int k = 0; k < 9; k++) box(mb, S_UT - 2.6, S_UT + 2.6, vf - 0.4 - 0.36 * (k + 1), vf - 0.4 - 0.36 * k, FY, 1.2 - 0.18 * (k + 1), SCONC, SCONC);      // (the lowest lie in the lawn)
            box(mb, S_UT - 2.6, S_UT + 2.6, vf - 0.4, vf, FY, 1.2, SCONC, SCONC);
            for (int sd = -1; sd <= 1; sd += 2) { box(mb, S_UT + sd * 3.4 - 0.55, S_UT + sd * 3.4 + 0.55, vf - 3.0, vf - 1.9, FY, 1.5, SW_, SSTONE);
                box(mb, S_UT + sd * 3.4 - 0.2, S_UT + sd * 3.4 + 0.2, vf - 2.65, vf - 2.25, 1.5, 2.15, Col{242, 228, 180, 16}, SSTONE); }
        }
    }
    GY = 0;
    if (!CLOSE) return;
    // ---- the lawn's part of it: the walk from the doors to Searle Parkway, and the rows of young trees along the walls ----
    { const double vf = S_VT - S_RT - 1.9 - 0.4 - 0.36 * 6;
      for (int k = 0; k < 5; k++) drape(mb, S_UT - 2.0, vf - 5.4 * k, S_UT - 2.0, vf - 5.4 * (k + 1), S_UT + 2.0, vf - 5.4 * (k + 1), S_UT + 2.0, vf - 5.4 * k, 0.08, k % 2 ? SCONC : scale(SCONC, 0.97)); }
    int id = 0;
    for (double u = -HU + 1.5; u < HU - 1.0; u += 2.45) { if (m_abs(u - S_UT) > 8.5) s_tree(mb, u, -HV - 2.2, id); id++; s_tree(mb, u, HV + 2.2, id++); }
    for (double v = -HV + 1.5; v < HV - 1.0; v += 2.45) s_tree(mb, -HU - 2.2, v, id++);
}
}   // namespace

void skokie_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    C = c; E = V3{m.ex, 0, m.ez}; S = V3{-E.z, 0, E.x};
    WX = t.x; WZ = t.z; G0 = skyline_ground_at ? skyline_ground_at(WX, WZ) : 0; GY = 0; FLOOD = 0;
    FY = -m_max(foot, 0.6) - 1.5; CLOSE = close;
    if (m.kind == MODEL_NILES_HIGH) niles_high(mb); else searle(mb);
    GY = 0; FLOOD = 0;
}
