// The Marshall Field Garden Apartments as they stood in June 1950 (MODEL_FIELD_GARDENS): ten walk-up blocks of red tapestry
// brick round a garden 800 ft long, filling the two city blocks between Sedgwick Street and Hudson Avenue from Evergreen Avenue
// (Sigel Street) to Blackhawk Street, a block west of the 'L' south of Sedgwick station. Built 1928-29 by the Marshall Field
// Estate as housing of moderate rent (628 flats): Andrew J. Thomas, architect; Graham, Anderson, Probst & White, consulting
// architects. The Town and Garden Apartments from 1942.
//  - The plan is the architect's general plan, with its key of four- and five-storey parts, and his plans of the typical and
//    the end buildings, in The Architectural Forum of September 1930 (J. T. Boyd, "Opportunity in the Garden Apartment",
//    p. 356), set out to OpenStreetMap's outlines of today and turned with the street grid, 1.49 degrees off the frame's axes.
//    (Today's outlines have two light courts filled and one passage closed that the 1930 plan and today's air photographs
//    show open: the plan is followed there.) Eight H-shaped buildings, four on each street, 55 by 31 m; at each end a
//    building the width of the block on Blackhawk and on Evergreen.
//  - The look is the National Register nomination's (1991) and its photographs': red tapestry brick; rows of projecting
//    headers at the base; a moulded band of headers and stretchers at the fourth storey's lintels; double-hung windows with
//    sills of one row of headers; flat roofs behind brick parapets with terra cotta copings, patterned in lighter brick; on
//    the outer walls the horse in a ring on panels of sand-coloured cast stone standing up through the parapet, over each
//    entrance court an eagle; arched doorways into open vestibules, the middle one of each court in limestone with a twisted
//    cord round its arch, those from the garden with brick radiating to a square hood; twenty shops along Sedgwick Street;
//    the sunken playground in the middle of the garden with its arched gates and an arcade on its west side. Proportions
//    from those photographs, the Forum's photograph of the garden (1930) and photographs of 2013-14 (Wikimedia Commons).
//    docs/DATA.md says what is estimated or assumed.
// Close to (the landmarks' near model, within 4.5 km; about 60,000 triangles): the windows of the street fronts and their
// courts and of the fronts on the garden cut through the walls, glass set back behind reveals with its meeting rail; panes on
// the walls of the garden courts, the light courts and the passages; bands, copings, panels, doorways and shops; the garden's
// walks, hedges, lawns, trees and the playground. Far off (about 2,600): the masses, and a strip of glass to each storey of the
// larger fronts. After dark the flats light one by one as the scene's flats do (an opaque vertex's alpha is its lamp's
// threshold, gfx.h), the stair halls and the shops early, and a lantern each side of the courts' middle doorways.
#include "skyline.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the record's point on its ground; east and south along the street grid
bool NEAR = true;               // close to
double FY = -3;                 // the walls' foot, under the ground
// The plan is drawn about the middle of the two blocks (u east, v south). The record's point, where the landmark is stood on
// the ground, lies OU east and OV south of it: on the level ground under the buildings, clear of the hollow the map's ground
// has over the sunken playground in the middle (1.2 m deep there: stood on it the whole block was sunk with it).
const double OU = 27.0, OV = -45.0;
V3 P(double u, double v, double y) { return C + E * (u - OU) + S * (v - OV) + UP * y; }
Col K(double r, double g, double b) { return rgb(r, g, b); }

// ---- the plan ----
const double UH = 40.1;         // the street fronts on Sedgwick (u = UH) and Hudson (u = -UH)
const double VE = 142.7;        // the end buildings' fronts on Evergreen (v = VE) and Blackhawk (v = -VE)
const double HV[4] = {-90.5, -30.3, 30.3, 90.5};      // the H buildings' middles along the streets
// ---- the heights ----
const double F1 = 0.9, STY = 3.0;                     // the first floor over the ground, storeys
double FL(int k) { return F1 + STY * k; }             // floor k, the first 0
const double SILL = 0.8, WIN_H = 1.7, WIN_W = 1.1;    // a window over its floor, its height and width
const double ROOF5 = 15.9, ROOF4 = 12.9, PAR5 = 17.0, PAR4 = 13.9, COPE = 0.12;
const double BAND0 = 12.45, BAND1 = 12.9;             // the moulded band at the fourth storey's lintels
const double SHOP0 = 0.3, SHOP1 = 3.55, SHOPB0 = 3.95, SHOPB1 = 4.25;    // a shop's opening; the band over the shops
const double LAWN_Y = 0.10, WALK_Y = 0.13, BED_Y = 0.24, PLAY_Y = -0.40;   // the garden, its walks, the raised beds of the street courts, the playground

// ---- colours ----
const Col BRICK = K(0.52, 0.35, 0.27), BRICK_DK = K(0.42, 0.27, 0.21), BRICK_LT = K(0.66, 0.52, 0.40), BRICK_IN = K(0.45, 0.31, 0.25),
          TERRA = K(0.76, 0.71, 0.62), CAST = K(0.80, 0.77, 0.69), LIME = K(0.79, 0.76, 0.69), SASH = K(0.86, 0.84, 0.77),
          TAR = K(0.27, 0.26, 0.25), TILE = K(0.46, 0.36, 0.30), DOOR = K(0.25, 0.18, 0.12), BULK = K(0.17, 0.19, 0.17),
          IRON = K(0.11, 0.11, 0.11), LAWN = K(0.27, 0.40, 0.17), WALK = K(0.68, 0.67, 0.63), HEDGE = K(0.15, 0.29, 0.11),
          GRAVEL = K(0.63, 0.58, 0.49), BARK = K(0.27, 0.22, 0.17), CANVAS = K(0.84, 0.82, 0.74), WOOD = K(0.40, 0.30, 0.20),
          LAMP = rgb(0.95, 0.90, 0.72, 0.0);
const Col SIGNS[4] = {K(0.12, 0.25, 0.16), K(0.40, 0.11, 0.09), K(0.10, 0.10, 0.11), K(0.82, 0.78, 0.66)};
const Col AWN[3] = {K(0.16, 0.36, 0.22), K(0.60, 0.16, 0.12), K(0.20, 0.28, 0.45)};
const Col PANE = {34, 40, 46, 255};
// a flat's window: dark by day; after dark its lamp's threshold in its alpha, as the scene's flats have it (src/buildings.cpp):
// homes light through the dusk, each room's glass a shade of its own
Col flat_pane(double h) {
    Col c = PANE; c.a = (u8)(m_clamp(0.05 + 1.5 * h, 0, 1) * 255);
    double f = h * 9.73; f -= m_floor(f); double g = h * 23.1; g -= m_floor(g);
    const double v = g < 0.14 ? 0.22 + 0.25 * f : 0.55 + 0.80 * f;
    c.r = (u8)m_clamp(c.r * v, 0, 62); c.g = (u8)m_clamp(c.g * v, 0, 62); c.b = (u8)m_clamp(c.b * v, 0, 62);
    return c;
}
Col stair_pane(double h) { Col c = scale(PANE, 0.9); c.a = (u8)(m_clamp(0.02 + 0.12 * h, 0, 1) * 255); return c; }     // the stair halls' lamps: on from dusk
Col shop_pane(double h) { Col c = K(0.15, 0.15, 0.13); c.a = (u8)(m_clamp(0.03 + 0.12 * h, 0, 1) * 255); return c; }   // the shops': the evening's first lights
Col tone(Col c, int seed, int k) { const double h = hash2(seed, k); return rgb(c.r / 255.0 * (0.95 + 0.08 * h), c.g / 255.0 * (0.95 + 0.07 * h), c.b / 255.0 * (0.96 + 0.06 * h)); }

// ---- faces ----
// a flat face, its normal from its diagonals, turned to look along `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the plan, u0..u1 by v0..v1, y0 to y1: its four sides and (lid) its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col side, Col top, bool lid = true) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(side, 0.95), S * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(side, 0.92), S);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(side, 0.88), E * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), side, E);
    if (lid) face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
}
// a flat piece of ground in the plan
void ground(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) {
    if (u1 - u0 < 0.05 || v1 - v0 < 0.05) return;
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the frame's ground, running along t, facing n (out of the building); d out of it.
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
// the wall from (u0, v0) to (u1, v1) in the plan, facing (nu, nv)
Wall wall_uv(double u0, double v0, double u1, double v1, double nu, double nv) {
    const double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    return Wall{P(u0, v0, 0), (E * du + S * dv) * (1 / l), normalize(E * nu + S * nv), l};
}
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n);
}
// a block standing out of the wall from d0 to d1: its front, ends, top and underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c) {
    rect(mb, w, s0, s1, y0, y1, d1, c);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.05), UP);
    face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0);
}
struct Hole { double s0, s1, y0, y1; };
// the wall's face from s0 to s1 and y0 to y1 with rectangular holes left in it (holes do not overlap one another), its
// brick a little lighter or darker from piece to piece
void holed(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, Col col, int seed) {
    double ys[160]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 160) ys[m++] = y; };
    add(y0); add(y1);
    for (int i = 0; i < nh; i++) {
        if (h[i].y0 > y0 && h[i].y0 < y1) add(h[i].y0);
        if (h[i].y1 > y0 && h[i].y1 < y1) add(h[i].y1);
    }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    int piece = 0;
    for (int i = 0; i + 1 < m; i++) {
        const double ya = ys[i], yb = ys[i + 1], ym = (ya + yb) / 2;
        if (yb - ya < 1e-6) continue;
        double iv[64][2]; int k = 0;
        for (int j = 0; j < nh && k < 64; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].s1 > s0 && h[j].s0 < s1) { iv[k][0] = h[j].s0; iv[k][1] = h[j].s1; k++; }
        for (int a = 1; a < k; a++) for (int b = a; b > 0 && iv[b][0] < iv[b - 1][0]; b--) {
            double t0 = iv[b][0], t1 = iv[b][1]; iv[b][0] = iv[b - 1][0]; iv[b][1] = iv[b - 1][1]; iv[b - 1][0] = t0; iv[b - 1][1] = t1;
        }
        double s = s0;
        for (int j = 0; j < k; j++) {
            if (iv[j][0] > s + 1e-6) rect(mb, w, s, iv[j][0], ya, yb, 0, tone(col, seed, piece++));
            s = m_max(s, iv[j][1]);
        }
        if (s1 > s + 1e-6) rect(mb, w, s, s1, ya, yb, 0, tone(col, seed, piece++));
    }
}
// a window cut through the wall: the reveals at its sides and head, its sill of headers, the glass set back with the
// sashes' meeting rail across it (and for a stair's window its glazing bars)
void window_cut(MeshBuilder& mb, const Wall& w, const Hole& o, Col glass, bool stair) {
    const double in = 0.13, ym = (o.y0 + o.y1) / 2;
    face(mb, w.W(o.s0, o.y0, 0), w.W(o.s0, o.y1, 0), w.W(o.s0, o.y1, -in), w.W(o.s0, o.y0, -in), scale(BRICK, 0.80), w.t);
    face(mb, w.W(o.s1, o.y0, 0), w.W(o.s1, o.y1, 0), w.W(o.s1, o.y1, -in), w.W(o.s1, o.y0, -in), scale(BRICK, 0.80), w.t * -1.0);
    face(mb, w.W(o.s0, o.y1, 0), w.W(o.s1, o.y1, 0), w.W(o.s1, o.y1, -in), w.W(o.s0, o.y1, -in), scale(BRICK, 0.58), UP * -1.0);
    face(mb, w.W(o.s0, o.y0, 0), w.W(o.s1, o.y0, 0), w.W(o.s1, o.y0, -in), w.W(o.s0, o.y0, -in), scale(BRICK_LT, 0.95), UP);
    rect(mb, w, o.s0, o.s1, o.y0, o.y1, -in, glass);
    rect(mb, w, o.s0, o.s1, ym - 0.05, ym + 0.05, -in + 0.025, SASH);
    if (stair) {
        const double d = -in + 0.02;
        for (int i = 1; i < 3; i++) { const double s = o.s0 + (o.s1 - o.s0) * i / 3; rect(mb, w, s - 0.025, s + 0.025, o.y0, o.y1, d, SASH); }
        rect(mb, w, o.s0, o.s1, o.y0 + (o.y1 - o.y0) * 0.25 - 0.025, o.y0 + (o.y1 - o.y0) * 0.25 + 0.025, d, SASH);
        rect(mb, w, o.s0, o.s1, o.y0 + (o.y1 - o.y0) * 0.75 - 0.025, o.y0 + (o.y1 - o.y0) * 0.75 + 0.025, d, SASH);
    }
}
// a window on the wall's face: the glass, and (`rail`) the sashes' meeting rail across it (none in the light courts, the
// passages and over the corners' roofs, seen only from close by or from the air)
void window_flat(MeshBuilder& mb, const Wall& w, const Hole& o, Col glass, bool rail) {
    const double ym = (o.y0 + o.y1) / 2;
    rect(mb, w, o.s0, o.s1, o.y0, o.y1, 0.03, glass);
    if (rail) rect(mb, w, o.s0, o.s1, ym - 0.05, ym + 0.05, 0.045, SASH);
}
// a terra cotta coping along the parapet's top: its face and its top, over the wall's thickness
void cope(MeshBuilder& mb, const Wall& w, double s0, double s1, double y) {
    const double out = 0.06, in = -0.34;
    rect(mb, w, s0 - out, s1 + out, y, y + COPE, out, TERRA);
    face(mb, w.W(s0 - out, y + COPE, out), w.W(s1 + out, y + COPE, out), w.W(s1 + out, y + COPE, in), w.W(s0 - out, y + COPE, in), scale(TERRA, 1.08), UP);
}

// ---- arches ----
// n + 1 points of a half circle about (sc, ys), radius r, from its left springing over to its right
void arch_pts(double sc, double ys, double r, int n, double* s, double* y) {
    for (int i = 0; i <= n; i++) { const double a = PI * (1 - (double)i / n); s[i] = sc + r * m_cos(a); y[i] = ys + r * m_sin(a); }
}
// a band round an arch from radius r0 to r1, d out of the wall; light and dark by turns if `twist` (a twisted cord)
void arch_band(MeshBuilder& mb, const Wall& w, double sc, double ys, double r0, double r1, double d, Col c, bool twist, int n = 8) {
    double a0[13], b0[13], a1[13], b1[13];
    arch_pts(sc, ys, r0, n, a0, b0); arch_pts(sc, ys, r1, n, a1, b1);
    for (int i = 0; i < n; i++)
        face(mb, w.W(a0[i], b0[i], d), w.W(a0[i + 1], b0[i + 1], d), w.W(a1[i + 1], b1[i + 1], d), w.W(a1[i], b1[i], d), twist && i % 2 ? scale(c, 0.80) : c, w.n);
}
// An arched doorway into an open vestibule, cut through the wall at sc, hw to either side, the arch springing at ys: the wall's
// face in the corners over the arch, the soffit and the reveals `dep` deep, steps up to the first floor's level in it, the
// door at its back under a fanlight lit from dusk. (The wall's hole is the rectangle sc - hw .. sc + hw, 0 .. ys + hw.)
void doorway(MeshBuilder& mb, const Wall& w, double sc, double hw, double ys, double dep) {
    const int n = 6; double ps[9], py[9];
    arch_pts(sc, ys, hw, n, ps, py);
    const double yc = ys + hw;
    for (int i = 0; i < n / 2; i++) tri(mb, w.W(sc - hw, yc, 0), w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), BRICK, w.n);
    for (int i = n / 2; i < n; i++) tri(mb, w.W(sc + hw, yc, 0), w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), BRICK, w.n);
    for (int i = 0; i < n; i++)
        face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(ps[i + 1], py[i + 1], -dep), w.W(ps[i], py[i], -dep), scale(BRICK, 0.55),
             w.t * (sc - (ps[i] + ps[i + 1]) / 2) + UP * -1.0);
    face(mb, w.W(sc - hw, 0, 0), w.W(sc - hw, ys, 0), w.W(sc - hw, ys, -dep), w.W(sc - hw, 0, -dep), scale(BRICK, 0.72), w.t);
    face(mb, w.W(sc + hw, 0, 0), w.W(sc + hw, ys, 0), w.W(sc + hw, ys, -dep), w.W(sc + hw, 0, -dep), scale(BRICK, 0.72), w.t * -1.0);
    const int ns = 3; const double rise = F1 / ns, run = 0.30;      // brick risers, slate treads
    for (int k = 0; k < ns; k++) {
        const double y0 = rise * k, y1 = rise * (k + 1), d0 = -run * k, d1 = k == ns - 1 ? -dep : -run * (k + 1);
        rect(mb, w, sc - hw, sc + hw, y0, y1, d0, BRICK_DK);
        face(mb, w.W(sc - hw, y1, d0), w.W(sc + hw, y1, d0), w.W(sc + hw, y1, d1), w.W(sc - hw, y1, d1), K(0.30, 0.31, 0.33), UP);
    }
    rect(mb, w, sc - hw, sc + hw, F1, ys, -dep, DOOR);
    rect(mb, w, sc - 0.03, sc + 0.03, F1, ys, -dep + 0.02, scale(DOOR, 0.6));
    Col fan = K(0.12, 0.13, 0.13); fan.a = 8;
    for (int i = 0; i < n; i++) tri(mb, w.W(sc, ys, -dep), w.W(ps[i], py[i], -dep), w.W(ps[i + 1], py[i + 1], -dep), fan, w.n);
}
// the limestone frame of a court's middle doorway: a twisted cord round the arch, a three-quarter round pilaster each side
// under an abstracted bird for its capital
void limestone_frame(MeshBuilder& mb, const Wall& w, double sc, double hw, double ys) {
    arch_band(mb, w, sc, ys, hw, hw + 0.28, 0.06, LIME, true, 8);
    for (int e = -1; e <= 1; e += 2) {
        const double s = sc + e * (hw + 0.15), r = 0.15;
        for (int k = 0; k < 3; k++) {
            const double a0 = PI * k / 3, a1 = PI * (k + 1) / 3;
            face(mb, w.W(s + r * m_cos(a0), 0, r * m_sin(a0)), w.W(s + r * m_cos(a1), 0, r * m_sin(a1)), w.W(s + r * m_cos(a1), ys - 0.32, r * m_sin(a1)),
                 w.W(s + r * m_cos(a0), ys - 0.32, r * m_sin(a0)), scale(LIME, 0.84 + 0.1 * k), w.t * m_cos((a0 + a1) / 2) + w.n * m_sin((a0 + a1) / 2));
        }
        block(mb, w, s - 0.21, s + 0.21, ys - 0.32, ys + 0.02, 0, 0.27, LIME);       // the capital: the bird, in the round from afar
        block(mb, w, s - 0.07, s + 0.09, ys + 0.02, ys + 0.20, 0.08, 0.24, scale(LIME, 0.95));
    }
}
// a side doorway's arch of stretchers, the semicircular hood mould over it
void brick_arch(MeshBuilder& mb, const Wall& w, double sc, double hw, double ys) {
    arch_band(mb, w, sc, ys, hw, hw + 0.23, 0.015, BRICK_DK, true, 6);
    arch_band(mb, w, sc, ys, hw + 0.25, hw + 0.36, 0.08, BRICK_LT, false, 6);
    for (int e = -1; e <= 1; e += 2) block(mb, w, sc + e * (hw + 0.305) - 0.09, sc + e * (hw + 0.305) + 0.09, ys - 0.22, ys, 0, 0.08, BRICK_LT);
}
// a doorway from the garden: brick radiating from the arch out to a square frame, a hood mould over the frame and down its
// sides (a Tudor arch, the nomination says)
void radiating_frame(MeshBuilder& mb, const Wall& w, double sc, double hw, double ys) {
    const double fw = hw + 0.72, ft = ys + hw + 0.55; const int n = 6;
    for (int i = 0; i < n; i++) {
        double a[2] = {PI * (1 - (double)i / n), PI * (1 - (double)(i + 1) / n)}, ps[2], py[2], qs[2], qy[2];
        for (int j = 0; j < 2; j++) {
            const double dx = m_cos(a[j]), dy = m_sin(a[j]);
            const double ts = m_abs(dx) > 1e-6 ? fw / m_abs(dx) : 1e9, tt = dy > 1e-6 ? (ft - ys) / dy : 1e9, t = m_min(ts, tt);
            ps[j] = sc + hw * dx; py[j] = ys + hw * dy; qs[j] = sc + t * dx; qy[j] = ys + t * dy;
        }
        // (a wedge that turns a corner of the frame: its outer edge as two triangles through the corner)
        const Col c = i % 2 ? BRICK_LT : scale(BRICK, 1.06);
        if ((qy[0] < ft - 1e-6) != (qy[1] < ft - 1e-6)) {
            const double cs = sc + (qs[0] < sc ? -fw : fw);
            tri(mb, w.W(ps[0], py[0], 0.015), w.W(qs[0], qy[0], 0.015), w.W(cs, ft, 0.015), c, w.n);
            tri(mb, w.W(ps[0], py[0], 0.015), w.W(cs, ft, 0.015), w.W(ps[1], py[1], 0.015), c, w.n);
            tri(mb, w.W(ps[1], py[1], 0.015), w.W(cs, ft, 0.015), w.W(qs[1], qy[1], 0.015), c, w.n);
        } else face(mb, w.W(ps[0], py[0], 0.015), w.W(ps[1], py[1], 0.015), w.W(qs[1], qy[1], 0.015), w.W(qs[0], qy[0], 0.015), c, w.n);
    }
    block(mb, w, sc - fw - 0.13, sc + fw + 0.13, ft, ft + 0.17, 0, 0.09, BRICK_LT);
    for (int e = -1; e <= 1; e += 2) block(mb, w, m_min(sc + e * fw, sc + e * (fw + 0.13)), m_max(sc + e * fw, sc + e * (fw + 0.13)), ys - 0.25, ft, 0, 0.09, BRICK_LT);
}
// a lantern on an iron bracket, lit from dusk
void lantern(MeshBuilder& mb, const Wall& w, double s, double y) {
    block(mb, w, s - 0.03, s + 0.03, y + 0.30, y + 0.36, 0, 0.34, IRON);
    block(mb, w, s - 0.11, s + 0.11, y - 0.14, y + 0.26, 0.23, 0.45, LAMP);
}

// ---- shops ----
// a shop's front in its opening, s0 to s1 (cut through the wall already): the reveals; the bulkhead, the display glass and a
// door set back between; the transom over them painted with the shop's sign; a canvas awning over some
void shopfront(MeshBuilder& mb, const Wall& w, double s0, double s1, int seed) {
    const double in = 0.30, sm = (s0 + s1) / 2, y0 = SHOP0, y1 = SHOP1, g0 = 0.85, g1 = 2.85;
    face(mb, w.W(s0, y0, 0), w.W(s0, y1, 0), w.W(s0, y1, -in), w.W(s0, y0, -in), scale(BRICK, 0.78), w.t);
    face(mb, w.W(s1, y0, 0), w.W(s1, y1, 0), w.W(s1, y1, -in), w.W(s1, y0, -in), scale(BRICK, 0.78), w.t * -1.0);
    face(mb, w.W(s0, y1, 0), w.W(s1, y1, 0), w.W(s1, y1, -in), w.W(s0, y1, -in), scale(BRICK, 0.55), UP * -1.0);
    face(mb, w.W(s0, y0, 0), w.W(s1, y0, 0), w.W(s1, y0, -in), w.W(s0, y0, -in), K(0.55, 0.54, 0.51), UP);
    const Col g = shop_pane(hash2(seed, 5));
    const double dw = 0.55;                              // half the door's width
    rect(mb, w, s0, sm - dw, y0, g0, -in, BULK); rect(mb, w, sm + dw, s1, y0, g0, -in, BULK);
    rect(mb, w, s0, sm - dw, g0, g1, -in, g); rect(mb, w, sm + dw, s1, g0, g1, -in, g);
    // the door, set back in its lobby
    rect(mb, w, sm - dw, sm + dw, y0, g1, -in - 0.9, scale(g, 0.8));
    face(mb, w.W(sm - dw, y0, -in), w.W(sm - dw, g1, -in), w.W(sm - dw, g1, -in - 0.9), w.W(sm - dw, y0, -in - 0.9), g, w.t);
    face(mb, w.W(sm + dw, y0, -in), w.W(sm + dw, g1, -in), w.W(sm + dw, g1, -in - 0.9), w.W(sm + dw, y0, -in - 0.9), g, w.t * -1.0);
    rect(mb, w, s0, s1, g1, y1, -in + 0.02, SIGNS[(int)(hash2(seed, 7) * 3.99)]);
    const int nm = (int)((sm - dw - s0) / 1.8);
    for (int k = 1; k <= nm; k++) {
        const double a = s0 + (sm - dw - s0) * k / (nm + 1), b = s1 - (s1 - sm - dw) * k / (nm + 1);
        rect(mb, w, a - 0.04, a + 0.04, g0, g1, -in + 0.02, K(0.30, 0.27, 0.20)); rect(mb, w, b - 0.04, b + 0.04, g0, g1, -in + 0.02, K(0.30, 0.27, 0.20));
    }
    if (hash2(seed, 11) < 0.55) {                         // the awning, let down against the sun
        const double yt = 3.30, yb = 2.55, out = 1.35; const Col c = AWN[(int)(hash2(seed, 13) * 2.99)];
        const int ns = (int)m_clamp((s1 - s0) / 0.7, 3, 14);
        for (int k = 0; k < ns; k++) {
            const double a = s0 + (s1 - s0) * k / ns, b = s0 + (s1 - s0) * (k + 1) / ns;
            face(mb, w.W(a, yt, 0.02), w.W(b, yt, 0.02), w.W(b, yb, out), w.W(a, yb, out), k % 2 ? CANVAS : c, w.n + UP);
        }
        rect(mb, w, s0, s1, yb - 0.26, yb, out, c);
        tri(mb, w.W(s0, yt, 0.02), w.W(s0, yb, out), w.W(s0, yb - 0.26, out), scale(c, 0.8), w.t * -1.0);
        tri(mb, w.W(s1, yt, 0.02), w.W(s1, yb, out), w.W(s1, yb - 0.26, out), scale(c, 0.8), w.t);
    }
}

// ---- ornament ----
// The horse in a ring on a panel of sand-coloured cast stone, standing up through the parapet of an outer wall at sc: the
// parapet stepped up about it in two steps, coped; the panel a pendant tapering in steps under the ring.
void horse_panel(MeshBuilder& mb, const Wall& w, double sc) {
    for (int k = 0; k < 2; k++) {
        const double hw = k ? 1.3 : 2.2, y0 = PAR5 + 0.35 * k, y1 = y0 + 0.35;
        rect(mb, w, sc - hw, sc + hw, y0, y1, 0, BRICK);
        face(mb, w.W(sc - hw, y0, 0), w.W(sc - hw, y1, 0), w.W(sc - hw, y1, -0.3), w.W(sc - hw, y0, -0.3), scale(BRICK, 0.85), w.t * -1.0);
        face(mb, w.W(sc + hw, y0, 0), w.W(sc + hw, y1, 0), w.W(sc + hw, y1, -0.3), w.W(sc + hw, y0, -0.3), scale(BRICK, 0.85), w.t);
        if (k == 0) { cope(mb, w, sc - 2.2, sc - 1.3, y1); cope(mb, w, sc + 1.3, sc + 2.2, y1); }
        else cope(mb, w, sc - 1.3, sc + 1.3, y1);
    }
    // the panel's outline, its right half from the pendant's point up to the crown (the left the same turned over)
    static const double PS[9][2] = {{0, 15.25}, {0.22, 15.65}, {0.36, 15.65}, {0.36, 16.35}, {0.58, 16.35}, {0.58, 17.15}, {0.68, 17.15},
                                    {0.68, 17.95}, {0, 18.45}};
    const double d = 0.10, yc = 17.2;
    for (int e = -1; e <= 1; e += 2)
        for (int i = 0; i < 8; i++)
            tri(mb, w.W(sc, yc, d), w.W(sc + e * PS[i][0], PS[i][1], d), w.W(sc + e * PS[i + 1][0], PS[i + 1][1], d), CAST, w.n);
    for (int e = -1; e <= 1; e += 2) face(mb, w.W(sc + e * 0.68, 17.15, 0), w.W(sc + e * 0.68, 17.95, 0), w.W(sc + e * 0.68, 17.95, d), w.W(sc + e * 0.68, 17.15, d), scale(CAST, 0.85), w.t * e);
    // the ring and the horse in it, in relief
    const double rc = 17.72, ri = 0.40, ro = 0.50; const int n = 10;
    for (int i = 0; i < n; i++) {
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        face(mb, w.W(sc + ri * m_cos(a0), rc + ri * m_sin(a0), 0.17), w.W(sc + ri * m_cos(a1), rc + ri * m_sin(a1), 0.17), w.W(sc + ro * m_cos(a1), rc + ro * m_sin(a1), 0.17),
             w.W(sc + ro * m_cos(a0), rc + ro * m_sin(a0), 0.17), scale(CAST, 1.04), w.n);
    }
    const Col hc = scale(CAST, 0.9);
    rect(mb, w, sc - 0.20, sc + 0.14, rc - 0.08, rc + 0.07, 0.15, hc);                                                     // the body
    face(mb, w.W(sc + 0.08, rc + 0.02, 0.15), w.W(sc + 0.16, rc - 0.02, 0.15), w.W(sc + 0.27, rc + 0.20, 0.15), w.W(sc + 0.19, rc + 0.24, 0.15), hc, w.n);   // the neck
    face(mb, w.W(sc + 0.19, rc + 0.24, 0.15), w.W(sc + 0.29, rc + 0.17, 0.15), w.W(sc + 0.34, rc + 0.10, 0.15), w.W(sc + 0.25, rc + 0.27, 0.15), hc, w.n);  // the head
    rect(mb, w, sc - 0.17, sc - 0.12, rc - 0.30, rc - 0.08, 0.15, hc); rect(mb, w, sc + 0.06, sc + 0.11, rc - 0.30, rc - 0.08, 0.15, hc);    // the legs
    face(mb, w.W(sc - 0.20, rc + 0.05, 0.15), w.W(sc - 0.18, rc + 0.01, 0.15), w.W(sc - 0.30, rc - 0.16, 0.15), w.W(sc - 0.33, rc - 0.12, 0.15), hc, w.n);    // the tail
}
// The eagle over a court: stone blocks set in the parapet either side, a cartouche under a bracket standing out of the
// parapet's top, the bird on the bracket with its wings spread.
void eagle(MeshBuilder& mb, const Wall& w, double sc) {
    rect(mb, w, sc - 1.55, sc - 0.72, 16.15, 16.95, 0.02, LIME); rect(mb, w, sc + 0.72, sc + 1.55, 16.15, 16.95, 0.02, LIME);
    tri(mb, w.W(sc - 0.36, 16.42, 0.07), w.W(sc + 0.36, 16.42, 0.07), w.W(sc + 0.36, 15.98, 0.07), LIME, w.n);
    tri(mb, w.W(sc - 0.36, 16.42, 0.07), w.W(sc + 0.36, 15.98, 0.07), w.W(sc, 15.70, 0.07), LIME, w.n);
    tri(mb, w.W(sc - 0.36, 16.42, 0.07), w.W(sc, 15.70, 0.07), w.W(sc - 0.36, 15.98, 0.07), LIME, w.n);
    block(mb, w, sc - 0.55, sc + 0.55, 16.55, PAR5 + COPE, 0, 0.45, LIME);
    const double y0 = PAR5 + COPE, d0 = 0.08, d1 = 0.40;
    const Col c = scale(LIME, 0.92);
    // the body, narrowing upward, and the head
    face(mb, w.W(sc - 0.24, y0, d1), w.W(sc + 0.24, y0, d1), w.W(sc + 0.15, y0 + 0.62, d1 - 0.05), w.W(sc - 0.15, y0 + 0.62, d1 - 0.05), c, w.n);
    face(mb, w.W(sc - 0.24, y0, d0), w.W(sc - 0.24, y0, d1), w.W(sc - 0.15, y0 + 0.62, d1 - 0.05), w.W(sc - 0.15, y0 + 0.62, d0 + 0.05), scale(c, 0.85), w.t * -1.0);
    face(mb, w.W(sc + 0.24, y0, d0), w.W(sc + 0.24, y0, d1), w.W(sc + 0.15, y0 + 0.62, d1 - 0.05), w.W(sc + 0.15, y0 + 0.62, d0 + 0.05), scale(c, 0.85), w.t);
    block(mb, w, sc - 0.09, sc + 0.09, y0 + 0.62, y0 + 0.84, d0 + 0.10, d1 + 0.02, c);
    // the wings, spread up and out
    for (int e = -1; e <= 1; e += 2)
        face(mb, w.W(sc + e * 0.16, y0 + 0.58, d1 - 0.12), w.W(sc + e * 0.74, y0 + 1.02, d1 - 0.28), w.W(sc + e * 0.66, y0 + 0.30, d1 - 0.24), w.W(sc + e * 0.20, y0 + 0.20, d1 - 0.10),
             scale(c, 0.97), w.n + UP * 0.3);
}

// ---- a building's walls ----
enum { K_STREET, K_GARDEN, K_COURT, K_STEP, K_GSTEP, K_LINK, K_PROJ, K_GPROJ, K_FLANK, K_NOTCH, K_END, K_PORCH, K_GCENTRE, K_GCOURT, K_GLINK, K_SCOURT, K_BLANK };
enum { O_NONE, O_HORSE, O_EAGLE };
struct EA { int kind, st, bays, orn; };       // a wall: its kind, storeys (4 or 5), window bays, ornament
// One wall of a building from its foot to its parapet's top (`upper`: the fifth storey's wall over a four-storey corner's
// roof): close to, its windows, doors and shops cut through it, the bands, the coping and the parapet's inner face, its
// ornament; far off, the wall and a strip of glass to each storey of a larger front. `sedg`: it faces Sedgwick Street (shops
// on its ground floor). The windows are cut through the walls seen from the streets and along the garden (the street fronts
// and the H buildings' courts on them, the wings' and end buildings' fronts on the garden); in the garden courts, the end
// buildings' side courts, the light courts and the passages, and over the corners' roofs, their panes lie on the wall (only
// the doorways cut through it).
void facade(MeshBuilder& mb, const Wall& w, const EA& ea, bool upper, bool sedg, int seed) {
    const double L = w.len, ytop = ea.st == 5 ? PAR5 : PAR4, yroof = ea.st == 5 ? ROOF5 : ROOF4, ybase = upper ? ROOF4 : FY;
    const int kind = ea.kind;
    const bool narrow = kind == K_FLANK || kind == K_NOTCH || upper;
    const bool flat = narrow || kind == K_GCOURT || kind == K_GLINK || kind == K_GPROJ || kind == K_GSTEP || kind == K_PORCH || kind == K_SCOURT;
    const bool shops = sedg && (kind == K_STREET || kind == K_END);
    if (!NEAR) {
        rect(mb, w, 0, L, ybase, ytop, 0, tone(BRICK, seed, 0));
        const bool big = (kind == K_STREET || kind == K_GARDEN || kind == K_END || kind == K_GCENTRE || kind == K_PROJ || kind == K_GPROJ || kind == K_LINK || kind == K_GLINK) && ea.bays >= 2;
        if (!big) return;
        const double a = 0.5 * L / ea.bays - WIN_W / 2, b = L - a;
        for (int k = upper ? 4 : 0; k < ea.st; k++) {
            if (k == 0 && shops) { rect(mb, w, 0.6, L - 0.6, SHOP0 + 0.5, SHOP1 - 0.7, 0.04, shop_pane(hash2(seed, 1))); continue; }
            rect(mb, w, a, b, FL(k) + SILL, FL(k) + SILL + WIN_H, 0.04, flat_pane(hash2(seed * 7 + k, 99)));
        }
        return;
    }
    // the openings
    Hole hs[80]; int kinds[80]; double hh[80]; int n = 0;
    auto add = [&](double s0, double s1, double y0, double y1, int k, double h) { if (n < 80) { hs[n] = Hole{s0, s1, y0, y1}; kinds[n] = k; hh[n] = h; n++; } };
    enum { OP_WIN, OP_STAIR, OP_SHOP, OP_MAIN, OP_SIDE, OP_GARDEN };
    const double mid = L / 2;
    if (kind == K_PROJ) add(mid - 0.8, mid + 0.8, 0, 2.65 + 0.8, OP_MAIN, 0);
    if (kind == K_STEP) add(mid - 0.6, mid + 0.6, 0, 2.35 + 0.6, OP_SIDE, 0);
    if (kind == K_GSTEP || kind == K_GPROJ || kind == K_PORCH || kind == K_GCENTRE) add(mid - 0.65, mid + 0.65, 0, 2.4 + 0.65, OP_GARDEN, 0);
    if (shops) {
        if (L < 15) add(0.65, L - 0.65, SHOP0, SHOP1, OP_SHOP, 0);
        else { add(0.7, mid - 0.35, SHOP0, SHOP1, OP_SHOP, 0); add(mid + 0.35, L - 0.7, SHOP0, SHOP1, OP_SHOP, 1); }
    }
    for (int k = upper ? 4 : 0; k < ea.st; k++)
        for (int i = 0; i < ea.bays; i++) {
            const double s = (i + 0.5) * L / ea.bays;
            const bool stair = kind == K_STEP || kind == K_GSTEP;
            if (k == 0 && (shops || stair)) continue;
            if (k == 0 && (kind == K_PROJ || kind == K_GPROJ) && m_abs(s - mid) < 1.6) continue;
            const double hw = stair ? 0.45 : WIN_W / 2;
            add(s - hw, s + hw, FL(k) + SILL, FL(k) + SILL + WIN_H, stair ? OP_STAIR : OP_WIN, hash2(seed * 131 + k * 17, i * 7 + 3));
        }
    // the wall, cut where it is cut: on a wall whose panes lie on it, only for its doorway
    if (flat) {
        Hole dh[2]; int nd = 0;
        for (int i = 0; i < n && nd < 2; i++) if (kinds[i] >= OP_MAIN) dh[nd++] = hs[i];
        if (nd) holed(mb, w, 0, L, ybase, ytop, dh, nd, BRICK, seed); else rect(mb, w, 0, L, ybase, ytop, 0, tone(BRICK, seed, 0));
    } else holed(mb, w, 0, L, ybase, ytop, hs, n, BRICK, seed);
    for (int i = 0; i < n; i++) {
        const Hole& o = hs[i]; const double sc = (o.s0 + o.s1) / 2, hw = (o.s1 - o.s0) / 2;
        switch (kinds[i]) {
            case OP_WIN: if (flat) window_flat(mb, w, o, flat_pane(hh[i]), !narrow); else window_cut(mb, w, o, flat_pane(hh[i]), false); break;
            case OP_STAIR: if (flat) window_flat(mb, w, o, stair_pane(hh[i]), true); else window_cut(mb, w, o, stair_pane(hh[i]), true); break;
            case OP_SHOP: shopfront(mb, w, o.s0, o.s1, seed * 3 + (int)hh[i]); break;
            case OP_MAIN: doorway(mb, w, sc, hw, o.y1 - hw, 1.6); limestone_frame(mb, w, sc, hw, o.y1 - hw);
                          lantern(mb, w, sc - 1.45, 2.75); lantern(mb, w, sc + 1.45, 2.75); break;
            case OP_SIDE: doorway(mb, w, sc, hw, o.y1 - hw, 1.2); brick_arch(mb, w, sc, hw, o.y1 - hw); break;
            case OP_GARDEN: doorway(mb, w, sc, hw, o.y1 - hw, 1.3); radiating_frame(mb, w, sc, hw, o.y1 - hw); break;
        }
    }
    // the bands: two rows of headers standing out at the base, broken by the doors and the shops; the band over the shops;
    // the moulded band at the fourth storey's lintels, a row of headers under a course of stretchers standing out further
    if (!upper) {
        const double by[2] = {0.50, 1.05};
        for (int r = 0; r < 2 && kind != K_FLANK && kind != K_NOTCH; r++) {
            double s = -0.03;
            for (int i = 0; i <= n; i++) {
                double e = L + 0.03, next = L + 0.03;
                if (i < n) { if (!(kinds[i] >= OP_SHOP && hs[i].y0 < by[r] + 0.08)) continue; e = hs[i].s0; next = hs[i].s1; }
                if (e > s + 0.05) rect(mb, w, s, e, by[r], by[r] + 0.08, 0.03, BRICK_DK);
                s = next;
            }
        }
        if (shops) block(mb, w, -0.05, L + 0.05, SHOPB0, SHOPB1, 0, 0.05, BRICK_LT);
        rect(mb, w, -0.06, L + 0.06, BAND0, 12.70, 0.06, BRICK_DK);
        rect(mb, w, -0.10, L + 0.10, 12.70, BAND1, 0.10, tone(BRICK, seed, 77));
        face(mb, w.W(-0.10, 12.70, 0), w.W(L + 0.10, 12.70, 0), w.W(L + 0.10, 12.70, 0.10), w.W(-0.10, 12.70, 0.10), scale(BRICK, 0.62), UP * -1.0);
    }
    // the coping (split about a stepped gable), the parapet's inner face over the roof
    if (ea.orn == O_HORSE && ea.st == 5) { cope(mb, w, 0, mid - 2.2, ytop); cope(mb, w, mid + 2.2, L, ytop); horse_panel(mb, w, mid); }
    else cope(mb, w, 0, L, ytop);
    face(mb, w.W(0, yroof, -0.3), w.W(L, yroof, -0.3), w.W(L, ytop, -0.3), w.W(0, ytop, -0.3), BRICK_IN, w.n * -1.0);
    if (ea.orn == O_EAGLE) eagle(mb, w, mid);
    // the parapet's pattern of lighter brick on the outer walls: diagonals zig-zagging along it (none behind a panel)
    if (kind == K_STREET || kind == K_END) {
        const double y0 = yroof - 0.30 + (ea.st == 5 ? 0 : 0.30), y1 = ytop - 0.15, per = 2.4, th = 0.07;
        const int np = (int)(L / per); const double p = L / (np > 0 ? np : 1);
        for (int i = 0; i < np; i++) {
            const double a = i * p, m = a + p / 2, b = a + p;
            if (ea.orn == O_HORSE && b > mid - 2.6 && a < mid + 2.6) continue;
            face(mb, w.W(a, y0, 0.01), w.W(a + 2 * th, y0, 0.01), w.W(m + th, y1, 0.01), w.W(m - th, y1, 0.01), BRICK_LT, w.n);
            face(mb, w.W(m - th, y1, 0.01), w.W(m + th, y1, 0.01), w.W(b, y0, 0.01), w.W(b - 2 * th, y0, 0.01), BRICK_LT, w.n);
        }
    }
}

// ---- the buildings ----
struct P2 { double u, v; };
// The H buildings (the plan's typical building): d from the street front in (0 to 31), w along the street (+-27.5). Two wings
// across the block joined by a range along it, a court opening to the street and one to the garden; light courts in the
// wings' outer sides, shared with the next building across the passage between; the four corners beside them four storeys
// with roof gardens, the rest five. The wings' ends widen into the courts' mouths. The outline runs round:
const double HP[44][2] = {
    {0, -27.5}, {0, -21.3}, {0, -7.9}, {5.7, -7.9}, {5.7, -10.7}, {11.25, -10.7}, {11.25, -5.6}, {10.65, -5.6}, {10.65, 5.6}, {11.25, 5.6},
    {11.25, 10.7}, {5.7, 10.7}, {5.7, 7.9}, {0, 7.9}, {0, 21.3}, {0, 27.5}, {10.4, 27.5}, {10.4, 21.3}, {10.4, 17.3}, {20.6, 17.3},
    {20.6, 21.3}, {20.6, 27.5}, {31, 27.5}, {31, 21.3}, {31, 7.9}, {25.3, 7.9}, {25.3, 10.7}, {19.5, 10.7}, {19.5, 5.0}, {20.6, 5.0},
    {20.6, -5.0}, {19.5, -5.0}, {19.5, -10.7}, {25.3, -10.7}, {25.3, -7.9}, {31, -7.9}, {31, -21.3}, {31, -27.5}, {20.6, -27.5}, {20.6, -21.3},
    {20.6, -17.3}, {10.4, -17.3}, {10.4, -21.3}, {10.4, -27.5}};
// each wall from its point to the next: six bays across a wing's end (two in the corner, four in the five-storey part, the
// horse over those), eight across the back of a court (two, four with the door and the eagle over it, two)
const EA HE[44] = {
    {K_STREET, 4, 2, 0}, {K_STREET, 5, 4, O_HORSE}, {K_COURT, 5, 1, 0}, {K_STEP, 5, 1, 0}, {K_COURT, 5, 1, 0},
    {K_LINK, 5, 2, 0}, {K_BLANK, 5, 0, 0}, {K_PROJ, 5, 4, O_EAGLE}, {K_BLANK, 5, 0, 0}, {K_LINK, 5, 2, 0},
    {K_COURT, 5, 1, 0}, {K_STEP, 5, 1, 0}, {K_COURT, 5, 1, 0}, {K_STREET, 5, 4, O_HORSE}, {K_STREET, 4, 2, 0},
    {K_FLANK, 4, 3, 0}, {K_NOTCH, 4, 2, 0}, {K_NOTCH, 5, 1, 0}, {K_NOTCH, 5, 3, 0}, {K_NOTCH, 5, 1, 0},
    {K_NOTCH, 4, 2, 0}, {K_FLANK, 4, 3, 0}, {K_GARDEN, 4, 2, 0}, {K_GARDEN, 5, 4, 0}, {K_GCOURT, 5, 1, 0},
    {K_GSTEP, 5, 1, 0}, {K_GCOURT, 5, 1, 0}, {K_GLINK, 5, 2, 0}, {K_BLANK, 5, 0, 0}, {K_GPROJ, 5, 4, 0},
    {K_BLANK, 5, 0, 0}, {K_GLINK, 5, 2, 0}, {K_GCOURT, 5, 1, 0}, {K_GSTEP, 5, 1, 0}, {K_GCOURT, 5, 1, 0},
    {K_GARDEN, 5, 4, 0}, {K_GARDEN, 4, 2, 0}, {K_FLANK, 4, 3, 0}, {K_NOTCH, 4, 2, 0}, {K_NOTCH, 5, 1, 0},
    {K_NOTCH, 5, 3, 0}, {K_NOTCH, 5, 1, 0}, {K_NOTCH, 4, 2, 0}, {K_FLANK, 4, 3, 0}};
// the fifth storey's walls over the corners' roofs (d0, w0, d1, w1): they face out over them
const double HU[4][4] = {{0, -21.3, 10.4, -21.3}, {20.6, -21.3, 31, -21.3}, {0, 21.3, 10.4, 21.3}, {20.6, 21.3, 31, 21.3}};
// the roofs (d0, d1, w0, w1, height): the five-storey parts, the corners' roof gardens
const double HR[17][5] = {
    {0, 10.4, -21.3, -10.7, ROOF5}, {0, 5.7, -10.7, -7.9, ROOF5}, {10.4, 20.6, -17.3, -10.7, ROOF5}, {20.6, 31, -21.3, -10.7, ROOF5}, {25.3, 31, -10.7, -7.9, ROOF5},
    {0, 10.4, 10.7, 21.3, ROOF5}, {0, 5.7, 7.9, 10.7, ROOF5}, {10.4, 20.6, 10.7, 17.3, ROOF5}, {20.6, 31, 10.7, 21.3, ROOF5}, {25.3, 31, 7.9, 10.7, ROOF5},
    {11.25, 19.5, -10.7, 10.7, ROOF5}, {10.65, 11.25, -5.6, 5.6, ROOF5}, {19.5, 20.6, -5.0, 5.0, ROOF5},
    {0, 10.4, -27.5, -21.3, ROOF4}, {20.6, 31, -27.5, -21.3, ROOF4}, {0, 10.4, 21.3, 27.5, ROOF4}, {20.6, 31, 21.3, 27.5, ROOF4}};
// the stair halls' bulkheads on the roof (d, w)
const double HB[5][2] = {{8.0, -12.4}, {8.0, 12.4}, {23.0, -12.4}, {23.0, 12.4}, {15.4, 0}};
// The end buildings, the width of the block on Blackhawk and on Evergreen: s along the street (-40.1 to 40.1), t from the street
// front in (0 to 19.5). Five storeys; three courts to the street, the middle one as an H building's, those either side four
// bays wide and shallower; two shallow courts to the garden with a doorway in a porch in each.
const double EP[40][2] = {
    {-40.1, 0}, {-30.6, 0}, {-30.6, 8.3}, {-19.0, 8.3}, {-19.0, 0}, {-7.9, 0}, {-7.9, 5.7}, {-10.7, 5.7}, {-10.7, 11.25}, {-5.6, 11.25},
    {-5.6, 10.65}, {5.6, 10.65}, {5.6, 11.25}, {10.7, 11.25}, {10.7, 5.7}, {7.9, 5.7}, {7.9, 0}, {19.0, 0}, {19.0, 8.3}, {30.6, 8.3},
    {30.6, 0}, {40.1, 0}, {40.1, 19.5}, {31.2, 19.5}, {31.2, 16.1}, {27.4, 16.1}, {27.4, 16.9}, {20.7, 16.9}, {20.7, 16.1}, {17.8, 16.1},
    {17.8, 19.5}, {-17.8, 19.5}, {-17.8, 16.1}, {-20.7, 16.1}, {-20.7, 16.9}, {-27.4, 16.9}, {-27.4, 16.1}, {-31.2, 16.1}, {-31.2, 19.5}, {-40.1, 19.5}};
const EA EE[40] = {
    {K_STREET, 5, 2, O_HORSE}, {K_SCOURT, 5, 2, 0}, {K_SCOURT, 5, 4, 0}, {K_SCOURT, 5, 2, 0}, {K_STREET, 5, 4, O_HORSE},
    {K_COURT, 5, 1, 0}, {K_STEP, 5, 1, 0}, {K_COURT, 5, 1, 0}, {K_LINK, 5, 2, 0}, {K_BLANK, 5, 0, 0},
    {K_PROJ, 5, 4, O_EAGLE}, {K_BLANK, 5, 0, 0}, {K_LINK, 5, 2, 0}, {K_COURT, 5, 1, 0}, {K_STEP, 5, 1, 0},
    {K_COURT, 5, 1, 0}, {K_STREET, 5, 4, O_HORSE}, {K_SCOURT, 5, 2, 0}, {K_SCOURT, 5, 4, 0}, {K_SCOURT, 5, 2, 0},
    {K_STREET, 5, 2, O_HORSE}, {K_END, 5, 6, O_HORSE}, {K_GARDEN, 5, 3, 0}, {K_GCOURT, 5, 1, 0}, {K_GCOURT, 5, 1, 0},
    {K_BLANK, 5, 0, 0}, {K_PORCH, 5, 2, 0}, {K_BLANK, 5, 0, 0}, {K_GCOURT, 5, 1, 0}, {K_GCOURT, 5, 1, 0},
    {K_GCENTRE, 5, 10, 0}, {K_GCOURT, 5, 1, 0}, {K_GCOURT, 5, 1, 0}, {K_BLANK, 5, 0, 0}, {K_PORCH, 5, 2, 0},
    {K_BLANK, 5, 0, 0}, {K_GCOURT, 5, 1, 0}, {K_GCOURT, 5, 1, 0}, {K_GARDEN, 5, 3, 0}, {K_END, 5, 6, O_HORSE}};
const double ER[15][4] = {
    {-40.1, 40.1, 11.25, 16.1}, {-17.8, 17.8, 16.1, 19.5}, {31.2, 40.1, 16.1, 19.5}, {-40.1, -31.2, 16.1, 19.5}, {20.7, 27.4, 16.1, 16.9}, {-27.4, -20.7, 16.1, 16.9},
    {30.6, 40.1, 0, 11.25}, {-40.1, -30.6, 0, 11.25}, {7.9, 19.0, 0, 5.7}, {-19.0, -7.9, 0, 5.7}, {10.7, 19.0, 5.7, 11.25}, {-19.0, -10.7, 5.7, 11.25},
    {19.0, 30.6, 8.3, 11.25}, {-30.6, -19.0, 8.3, 11.25}, {-5.6, 5.6, 10.65, 11.25}};
const double EB[5][2] = {{-12.4, 8.0}, {12.4, 8.0}, {0, 15.4}, {-24.0, 13.0}, {24.0, 13.0}};
// a building's own frame into the plan: an H (type 0) on Sedgwick (side 1) or Hudson (side -1) with its middle at vc; an end
// building (type 1) on Evergreen (side 1) or Blackhawk (side -1)
P2 to_plan(int type, int side, double vc, double a, double b) { return type == 0 ? P2{side * (UH - a), vc + b} : P2{a, side * (VE - b)}; }
bool inside(const P2* p, int n, double u, double v) {
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++)
        if ((p[i].v > v) != (p[j].v > v) && u < p[j].u + (v - p[j].v) * (p[i].u - p[j].u) / (p[i].v - p[j].v)) in = !in;
    return in;
}
void building(MeshBuilder& mb, int type, int side, double vc, int seed) {
    const int np = type == 0 ? 44 : 40;
    const double (*pts)[2] = type == 0 ? HP : EP; const EA* ea = type == 0 ? HE : EE;
    P2 p[44];
    for (int i = 0; i < np; i++) p[i] = to_plan(type, side, vc, pts[i][0], pts[i][1]);
    for (int i = 0; i < np; i++) {
        const P2 a = p[i], b = p[(i + 1) % np];
        const double du = b.u - a.u, dv = b.v - a.v, l = m_sqrt(du * du + dv * dv);
        double nu = dv / l, nv = -du / l;
        if (inside(p, np, (a.u + b.u) / 2 + nu * 0.05, (a.v + b.v) / 2 + nv * 0.05)) { nu = -nu; nv = -nv; }
        const bool sedg = nu > 0.9 && a.u > UH - 1;
        facade(mb, wall_uv(a.u, a.v, b.u, b.v, nu, nv), ea[i], false, sedg, seed * 61 + i);
    }
    if (type == 0) {
        for (int i = 0; i < 4; i++) {
            const P2 a = to_plan(type, side, vc, HU[i][0], HU[i][1]), b = to_plan(type, side, vc, HU[i][2], HU[i][3]);
            const double du = b.u - a.u, dv = b.v - a.v, l = m_sqrt(du * du + dv * dv), sw = HU[i][1] < 0 ? -1 : 1;
            double nu = dv / l, nv = -du / l;
            if (nv * sw < 0) { nu = -nu; nv = -nv; }           // out over the corner: along w away from the middle
            facade(mb, wall_uv(a.u, a.v, b.u, b.v, nu, nv), EA{K_FLANK, 5, 3, 0}, true, false, seed * 61 + 50 + i);
        }
        for (int i = 0; i < 17; i++) {
            const P2 a = to_plan(type, side, vc, HR[i][0], HR[i][2]), b = to_plan(type, side, vc, HR[i][1], HR[i][3]);
            const double u0 = m_min(a.u, b.u), u1 = m_max(a.u, b.u), v0 = m_min(a.v, b.v), v1 = m_max(a.v, b.v);
            const bool garden = HR[i][4] < ROOF5 - 1;
            ground(mb, u0, u1, v0, v1, HR[i][4], garden ? TILE : TAR);
            if (garden && NEAR) {                                      // the roof garden: planters along its parapets [assumed]
                const double cu = (u0 + u1) / 2, cv = (v0 + v1) / 2;
                box(mb, u0 + 0.5, u0 + 1.2, cv - 2.0, cv + 2.0, ROOF4, ROOF4 + 0.55, WOOD, HEDGE);
                box(mb, cu - 1.6, cu + 1.6, v0 + 0.5, v0 + 1.1, ROOF4, ROOF4 + 0.55, WOOD, HEDGE);
            }
        }
    } else {
        for (int i = 0; i < 15; i++) {
            const P2 a = to_plan(type, side, vc, ER[i][0], ER[i][2]), b = to_plan(type, side, vc, ER[i][1], ER[i][3]);
            ground(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v), ROOF5, TAR);
        }
    }
    if (!NEAR) return;
    for (int i = 0; i < 5; i++) {              // the stair halls' bulkheads, brick boxes on the roof [assumed]
        const double* q = type == 0 ? HB[i] : EB[i];
        const P2 c = to_plan(type, side, vc, q[0], q[1]);
        box(mb, c.u - 1.3, c.u + 1.3, c.v - 1.6, c.v + 1.6, ROOF5 - 0.1, ROOF5 + 2.3, tone(BRICK, seed, 200 + i), TAR);
    }
}

// ---- the garden ----
// a street elm of twenty years: a trunk and a crown of faceted lumps, in leaf (the landmark is built once, for June)
void tree(MeshBuilder& mb, double u, double v, double H, int seed) {
    const double tr = 0.12 + H * 0.012, th = H * 0.55;
    for (int k = 0; k < 4; k++) {
        const double a0 = PI / 4 + PI / 2 * k, a1 = a0 + PI / 2;
        face(mb, P(u + tr * m_cos(a0), v + tr * m_sin(a0), -0.3), P(u + tr * m_cos(a1), v + tr * m_sin(a1), -0.3),
             P(u + tr * 0.6 * m_cos(a1), v + tr * 0.6 * m_sin(a1), th), P(u + tr * 0.6 * m_cos(a0), v + tr * 0.6 * m_sin(a0), th),
             scale(BARK, 0.8 + 0.3 * hash2(seed, k)), E * m_cos((a0 + a1) / 2) + S * m_sin((a0 + a1) / 2));
    }
    const double t = 1.618;
    static const double iv[12][3] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    static const int it[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                  {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    const double tone_ = 0.85 + 0.3 * hash2(seed, 77);
    for (int l = 0; l < 2; l++) {
        const double r = H * (0.31 - 0.06 * l), a = 2 * PI * hash2(seed, 20 + l);
        const V3 c = P(u + m_cos(a) * H * 0.10 * l, v + m_sin(a) * H * 0.10 * l, H * (0.64 + 0.12 * l));
        V3 q[12];
        for (int k = 0; k < 12; k++) {
            const double j = 0.78 + 0.44 * hash2(seed + l * 13, k);
            q[k] = c + (E * iv[k][0] * 0.62 + UP * iv[k][1] * 0.52 + S * iv[k][2] * 0.62) * (r * j * 0.78);
        }
        for (int k = 0; k < 20; k++) {
            const V3 A = q[it[k][0]], B = q[it[k][1]], Cc = q[it[k][2]], nn = normalize(cross(B - A, Cc - A));
            const double sh = tone_ * (0.80 + 0.35 * hash2(seed + l, k + 40)) * (0.85 + 0.25 * nn.y);
            const Col col = rgb(0.20 * sh, 0.38 * sh, 0.15 * sh);
            mb.tri(mb.vert(A, nn, col), mb.vert(B, nn, col), mb.vert(Cc, nn, col));
        }
    }
}
// a shrub: one lump
void shrub(MeshBuilder& mb, double u, double v, double r, double h, int seed) {
    const int n = 6; const V3 top = P(u, v, LAWN_Y + h);
    for (int k = 0; k < n; k++) {
        const double a0 = 2 * PI * (k + 0.3 * hash2(seed, k)) / n, a1 = 2 * PI * (k + 1 + 0.3 * hash2(seed, k + 1)) / n;
        const V3 p0 = P(u + r * m_cos(a0), v + r * m_sin(a0), LAWN_Y), p1 = P(u + r * m_cos(a1), v + r * m_sin(a1), LAWN_Y);
        const V3 m0 = P(u + r * 1.1 * m_cos(a0), v + r * 1.1 * m_sin(a0), LAWN_Y + h * 0.55), m1 = P(u + r * 1.1 * m_cos(a1), v + r * 1.1 * m_sin(a1), LAWN_Y + h * 0.55);
        const Col c = scale(HEDGE, 0.9 + 0.35 * hash2(seed, 10 + k));
        face(mb, p0, p1, m1, m0, c, E * m_cos((a0 + a1) / 2) + S * m_sin((a0 + a1) / 2));
        tri(mb, m0, m1, top, scale(c, 1.15), E * m_cos((a0 + a1) / 2) + S * m_sin((a0 + a1) / 2) + UP);
    }
}
// a clipped hedge, u0..u1 by v0..v1
void hedge(MeshBuilder& mb, double u0, double u1, double v0, double v1, double h) { box(mb, u0, u1, v0, v1, LAWN_Y - 0.05, LAWN_Y + h, HEDGE, scale(HEDGE, 1.2)); }
// a raised bed of lawn in a street court, its kerbs
void bed(MeshBuilder& mb, double u0, double u1, double v0, double v1) {
    if (u1 - u0 < 0.1 || v1 - v0 < 0.1) return;
    ground(mb, u0, u1, v0, v1, BED_Y, LAWN);
    face(mb, P(u0, v0, -0.5), P(u1, v0, -0.5), P(u1, v0, BED_Y), P(u0, v0, BED_Y), K(0.62, 0.61, 0.57), S * -1.0);
    face(mb, P(u0, v1, -0.5), P(u1, v1, -0.5), P(u1, v1, BED_Y), P(u0, v1, BED_Y), K(0.60, 0.59, 0.55), S);
    face(mb, P(u0, v0, -0.5), P(u0, v1, -0.5), P(u0, v1, BED_Y), P(u0, v0, BED_Y), K(0.58, 0.57, 0.53), E * -1.0);
    face(mb, P(u1, v0, -0.5), P(u1, v1, -0.5), P(u1, v1, BED_Y), P(u1, v0, BED_Y), K(0.62, 0.61, 0.57), E);
}
// an H building's courts and light courts: lawns, the walks to the doors, a tree in the garden court, shrubs; on Hudson
// Avenue low walls of pierced brick across the street court's mouth
void h_grounds(MeshBuilder& mb, int side, double vc, int seed) {
    auto G = [&](double d0, double d1, double w0, double w1, double y, Col c) {
        const P2 a = to_plan(0, side, vc, d0, w0), b = to_plan(0, side, vc, d1, w1);
        ground(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v), y, c);
    };
    auto B = [&](double d0, double d1, double w0, double w1) {
        const P2 a = to_plan(0, side, vc, d0, w0), b = to_plan(0, side, vc, d1, w1);
        bed(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v));
    };
    for (int e = -1; e <= 1; e += 2) {
        B(0.35, 5.7, e > 0 ? 1.1 : -7.9, e > 0 ? 7.9 : -1.1);                         // the street court: raised beds, the walks to the side doors
        B(7.4, 10.65, e > 0 ? 1.1 : -10.7, e > 0 ? 10.7 : -1.1);
        G(5.7, 7.4, e > 0 ? 1.1 : -10.0, e > 0 ? 10.0 : -1.1, WALK_Y, WALK);
        G(25.3, 31, e > 0 ? 1.1 : -7.9, e > 0 ? 7.9 : -1.1, LAWN_Y, LAWN);             // the garden court
        G(20.6, 23.6, e > 0 ? 1.1 : -10.7, e > 0 ? 10.7 : -1.1, LAWN_Y, LAWN);
        G(19.5, 20.6, e > 0 ? 5.0 : -10.7, e > 0 ? 10.7 : -5.0, LAWN_Y, LAWN);
        G(23.6, 25.3, e > 0 ? 1.1 : -10.0, e > 0 ? 10.0 : -1.1, WALK_Y, WALK);
        G(10.4, 20.6, e > 0 ? 17.3 : -27.5, e > 0 ? 27.5 : -17.3, LAWN_Y, LAWN);       // the light court
        const P2 s1 = to_plan(0, side, vc, 15.5, e * 22.4); shrub(mb, s1.u, s1.v, 1.0, 1.4, seed + 3 + e);
        const P2 s2 = to_plan(0, side, vc, 29.8, e * 6.6); shrub(mb, s2.u, s2.v, 0.8, 1.2, seed + 7 + e);
        const P2 a = to_plan(0, side, vc, 31.0, e * 8.5), b = to_plan(0, side, vc, 32.1, e * 26.9);   // the planting along the wing's end
        hedge(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v), 0.85);
    }
    G(0, 10.65, -1.1, 1.1, WALK_Y, WALK);
    G(20.6, 31, -1.1, 1.1, WALK_Y, WALK);
    const P2 t = to_plan(0, side, vc, 27.6, 4.4); tree(mb, t.u, t.v, 11.0 + 2.0 * hash2(seed, 1), seed * 5 + 1);
    if (side < 0) {
        for (int e = -1; e <= 1; e += 2) {
            const P2 a = to_plan(0, side, vc, 0.0, e * 1.1), b = to_plan(0, side, vc, 0.3, e * 7.9);
            const double u0 = m_min(a.u, b.u), u1 = m_max(a.u, b.u), v0 = m_min(a.v, b.v), v1 = m_max(a.v, b.v);
            box(mb, u0, u1, v0, v1, -0.4, 0.95, BRICK, TERRA);
            const Wall w = wall_uv(u0, v1, u0, v0, -1, 0);
            for (int k = 0; k < 7; k++) { const double s = 0.45 + k * (w.len - 0.9) / 6; rect(mb, w, s - 0.11, s + 0.11, 0.45, 0.67, 0.01, K(0.10, 0.08, 0.07)); }
        }
    }
}
// the end buildings' courts: beds and a tree in the courts to the street, the walk to the middle doors; lawn in the shallow
// courts to the garden, the walks to their porches
void e_grounds(MeshBuilder& mb, int side, int seed) {
    auto G = [&](double s0, double s1, double t0, double t1, double y, Col c) {
        const P2 a = to_plan(1, side, 0, s0, t0), b = to_plan(1, side, 0, s1, t1);
        ground(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v), y, c);
    };
    auto B = [&](double s0, double s1, double t0, double t1) {
        const P2 a = to_plan(1, side, 0, s0, t0), b = to_plan(1, side, 0, s1, t1);
        bed(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v));
    };
    for (int e = -1; e <= 1; e += 2) {
        B(e > 0 ? 19.3 : -30.3, e > 0 ? 30.3 : -19.3, 0.35, 8.3);
        const P2 t = to_plan(1, side, 0, e * 24.8, 4.6); tree(mb, t.u, t.v, 10.5 + 2.0 * hash2(seed, e + 4), seed * 7 + e + 3);
        B(e > 0 ? 1.1 : -7.9, e > 0 ? 7.9 : -1.1, 0.35, 5.7);
        B(e > 0 ? 1.1 : -10.7, e > 0 ? 10.7 : -1.1, 7.4, 10.65);
        G(e > 0 ? 1.1 : -10.0, e > 0 ? 10.0 : -1.1, 5.7, 7.4, WALK_Y, WALK);
        G(e > 0 ? 17.8 : -31.2, e > 0 ? 31.2 : -17.8, 16.9, 19.5, LAWN_Y, LAWN);
        G(e > 0 ? 23.3 : -24.8, e > 0 ? 24.8 : -23.3, 16.9, 19.6, WALK_Y + 0.01, WALK);
        const P2 s1 = to_plan(1, side, 0, e * 19.2, 17.9); shrub(mb, s1.u, s1.v, 0.9, 1.3, seed + 20 + e);
        const P2 s2 = to_plan(1, side, 0, e * 29.8, 17.9); shrub(mb, s2.u, s2.v, 0.9, 1.3, seed + 30 + e);
        const P2 a = to_plan(1, side, 0, e * 2.2, 19.5), b = to_plan(1, side, 0, e * 16.8, 20.6);       // the planting along the garden front
        hedge(mb, m_min(a.u, b.u), m_max(a.u, b.u), m_min(a.v, b.v), m_max(a.v, b.v), 0.85);
    }
    G(-1.1, 1.1, 0, 10.65, WALK_Y, WALK);
}
// the playground's walls, railed: a run along u at v (dv its thickness, signed)
void play_wall_u(MeshBuilder& mb, double u0, double u1, double v, double dv) {
    const double v0 = m_min(v, v + dv), v1 = m_max(v, v + dv), vm = (v0 + v1) / 2;
    box(mb, u0, u1, v0, v1, PLAY_Y - 1.0, 0.55, BRICK, TERRA);
    const int n = (int)((u1 - u0) / 2.0) > 1 ? (int)((u1 - u0) / 2.0) : 1;
    for (int k = 0; k <= n; k++) { const double u = u0 + 0.1 + (u1 - u0 - 0.2) * k / n; box(mb, u - 0.03, u + 0.03, vm - 0.03, vm + 0.03, 0.55, 1.45, IRON, IRON, false); }
    box(mb, u0, u1, vm - 0.03, vm + 0.03, 1.40, 1.46, IRON, IRON);
}
void steps_v(MeshBuilder& mb, double u0, double u1, double v0, double dir) {          // two steps down along v from v0 (dir: +1 south)
    for (int k = 0; k < 2; k++) {
        const double y = WALK_Y - (WALK_Y - PLAY_Y) * (k + 1) / 2, a = v0 + dir * 0.5 * k, b = v0 + dir * 0.5 * (k + 1);
        ground(mb, u0, u1, m_min(a, b), m_max(a, b), y, K(0.62, 0.61, 0.57));
        face(mb, P(u0, a, y), P(u1, a, y), P(u1, a, y + (WALK_Y - PLAY_Y) / 2), P(u0, a, y + (WALK_Y - PLAY_Y) / 2), BRICK_DK, S * dir);
    }
}
void steps_u(MeshBuilder& mb, double v0, double v1, double u0, double dir) {          // the same along u
    for (int k = 0; k < 2; k++) {
        const double y = WALK_Y - (WALK_Y - PLAY_Y) * (k + 1) / 2, a = u0 + dir * 0.5 * k, b = u0 + dir * 0.5 * (k + 1);
        ground(mb, m_min(a, b), m_max(a, b), v0, v1, y, K(0.62, 0.61, 0.57));
        face(mb, P(a, v0, y), P(a, v1, y), P(a, v1, y + (WALK_Y - PLAY_Y) / 2), P(a, v0, y + (WALK_Y - PLAY_Y) / 2), BRICK_DK, E * dir);
    }
}
// an arched gate of brick and wrought iron on the playground's wall at v, on the walk (facing along dir)
void play_gate(MeshBuilder& mb, double v, double dir) {
    for (int e = -1; e <= 1; e += 2) box(mb, e > 0 ? 1.1 : -1.7, e > 0 ? 1.7 : -1.1, v - 0.3, v + 0.3, PLAY_Y - 1.0, 2.45, BRICK, TERRA);
    const Wall w = wall_uv(-1.4, v, 1.4, v, 0, dir);
    const int n = 8; double ps[9], py[9], qs[9], qy[9];
    arch_pts(1.4, 2.45, 1.4, n, ps, py); arch_pts(1.4, 2.45, 1.32, n, qs, qy);
    for (int i = 0; i < n; i++) face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(qs[i + 1], qy[i + 1], 0), w.W(qs[i], qy[i], 0), IRON, w.n);
    for (int k = 1; k < 8; k++) { const double s = 0.08 + 2.64 * k / 8; rect(mb, w, s - 0.02, s + 0.02, WALK_Y, 1.9 + 0.25 * (1 - m_abs(s - 1.4) / 1.4), 0.0, IRON); }
    rect(mb, w, 0.08, 2.72, 1.80, 1.86, 0, IRON); rect(mb, w, 0.08, 2.72, 0.35, 0.41, 0, IRON);
}
// The garden: the long walk down its middle between clipped hedges, lawns either side to the buildings, walks across to the
// passages and to the H buildings' garden courts, trees along the walk; in the middle the sunken playground, walled and
// railed, with an arched gate at each end, steps down from the passages either side, an arcade over the west one, swings, a
// slide and a sand box. The passages between the buildings paved from street to garden.
void garden(MeshBuilder& mb) {
    const double CW = 1.1, HG = 1.65, GU = 9.1;          // the walk's half width, the hedges' outer side, the garden's half width
    const double N0 = -(VE - 19.5), S1 = VE - 19.5, PN = -24.0, PS = 18.0;    // the garden's ends; the playground's
    const double cross[8] = {-120.6, -90.5, -60.4, -30.3, 30.3, 60.4, 90.5, 120.6};
    for (int half = 0; half < 2; half++) {
        const double a = half ? PS : N0, b = half ? S1 : PN;
        ground(mb, -CW, CW, a, b, WALK_Y, WALK);
        double cuts[20]; int nc = 0; cuts[nc++] = a;                  // the lawns and hedges, broken by the walks across
        for (int i = 0; i < 8; i++) if (cross[i] > a && cross[i] < b) { cuts[nc++] = cross[i] - 1.1; cuts[nc++] = cross[i] + 1.1; }
        cuts[nc++] = b;
        for (int k = 0; k + 1 < nc; k += 2) {
            const double v0 = cuts[k], v1 = cuts[k + 1];
            for (int e = -1; e <= 1; e += 2) {
                ground(mb, e > 0 ? HG : -GU, e > 0 ? GU : -HG, v0, v1, LAWN_Y, LAWN);
                if (v1 - v0 > 1.2) hedge(mb, e > 0 ? CW : -HG, e > 0 ? HG : -CW, v0 + 0.4, v1 - 0.4, 0.75);
            }
        }
        for (int i = 0; i < 8; i++) if (cross[i] > a && cross[i] < b) {
            ground(mb, -GU, -CW, cross[i] - 1.1, cross[i] + 1.1, WALK_Y, WALK); ground(mb, CW, GU, cross[i] - 1.1, cross[i] + 1.1, WALK_Y, WALK);
        }
        for (double v = a + 7.0; v < b - 4.0; v += 12.5) {             // the trees along the walk, in pairs
            bool clear = true;
            for (int i = 0; i < 8; i++) if (m_abs(v - cross[i]) < 3.2) clear = false;
            if (!clear) continue;
            for (int e = -1; e <= 1; e += 2) tree(mb, e * 3.3, v + e * 0.8, 12.0 + 2.5 * hash2((int)(v * 10), e + 7), (int)(v * 10) + e * 3 + 1000);
        }
    }
    // the passages between the buildings, paved from street to garden, and their kerbs at the street
    const double pv[5][2] = {{-123.2, -118.0}, {-63.0, -57.8}, {-2.8, 2.8}, {57.8, 63.0}, {118.0, 123.2}};
    for (int i = 0; i < 5; i++)
        for (int e = -1; e <= 1; e += 2) {
            ground(mb, e > 0 ? GU : -UH, e > 0 ? UH : -GU, pv[i][0], pv[i][1], WALK_Y, WALK);
            face(mb, P(e * UH, pv[i][0], -0.5), P(e * UH, pv[i][1], -0.5), P(e * UH, pv[i][1], WALK_Y), P(e * UH, pv[i][0], WALK_Y), K(0.62, 0.61, 0.57), E * e);
        }
    // the playground
    ground(mb, -GU, GU, PN, PS, PLAY_Y, GRAVEL);
    for (int e = -1; e <= 1; e += 2) {
        play_wall_u(mb, e > 0 ? 1.7 : -GU, e > 0 ? GU : -1.7, PN, -0.3); play_wall_u(mb, e > 0 ? 1.7 : -GU, e > 0 ? GU : -1.7, PS, 0.3);
        box(mb, e > 0 ? GU - 0.3 : -GU, e > 0 ? GU : -GU + 0.3, PN, -22.4, PLAY_Y - 1.0, 0.55, BRICK, TERRA);       // where it meets the garden courts' mouths
        steps_u(mb, -2.8, 2.8, e * GU, -e);                                                                           // down from the passages
    }
    play_gate(mb, PN, -1); play_gate(mb, PS, 1);
    steps_v(mb, -1.1, 1.1, PN, 1); steps_v(mb, -1.1, 1.1, PS, -1);
    // the arcade on its west side, over the passage from Hudson Avenue: three round arches in a brick front, a flat roof [assumed form]
    {
        const Wall w = wall_uv(-GU, 2.8, -GU, -2.8, 1, 0);
        Hole ah[3]; const double ys = 2.25, r = 0.66;
        for (int k = 0; k < 3; k++) { const double s = 0.95 + 1.87 * k; ah[k] = Hole{s - r, s + r, WALK_Y, ys + r}; }
        holed(mb, w, 0, w.len, PLAY_Y - 1.0, 3.75, ah, 3, BRICK, 4242);
        for (int k = 0; k < 3; k++) {
            const double s = 0.95 + 1.87 * k; double ps[9], py[9]; arch_pts(s, ys, r, 8, ps, py);
            for (int i = 0; i < 4; i++) tri(mb, w.W(s - r, ys + r, 0), w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), BRICK, w.n);
            for (int i = 4; i < 8; i++) tri(mb, w.W(s + r, ys + r, 0), w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), BRICK, w.n);
            for (int i = 0; i < 8; i++) face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(ps[i + 1], py[i + 1], -0.45), w.W(ps[i], py[i], -0.45), scale(BRICK, 0.6), UP * -1.0);
            arch_band(mb, w, s, ys, r, r + 0.12, 0.02, BRICK_LT, false, 8);
        }
        cope(mb, w, 0, w.len, 3.75);
        ground(mb, -GU - 3.0, -GU, -2.8, 2.8, 3.62, TAR);
        box(mb, -GU - 3.0, -GU - 2.7, -2.8, 2.8, 3.25, 3.62, BRICK, TAR);
    }
    // swings, a slide and a sand box [assumed]
    for (int e = -1; e <= 1; e += 2) {
        const double u = e * 3.2;
        face(mb, P(u - 0.8, -15.0, PLAY_Y), P(u - 0.75, -15.0, PLAY_Y), P(u + 0.03, -15.0, 2.6), P(u - 0.03, -15.0, 2.6), IRON, S);
        face(mb, P(u + 0.8, -15.0, PLAY_Y), P(u + 0.75, -15.0, PLAY_Y), P(u - 0.03, -15.0, 2.6), P(u + 0.03, -15.0, 2.6), IRON, S);
    }
    box(mb, -3.2, 3.2, -15.04, -14.96, 2.55, 2.63, IRON, IRON);
    for (int k = 0; k < 4; k++) {
        const double u = -2.2 + k * 1.45;
        face(mb, P(u - 0.22, -15.0, 2.58), P(u - 0.20, -15.0, 2.58), P(u - 0.20, -15.0, 0.15), P(u - 0.22, -15.0, 0.15), IRON, S);
        face(mb, P(u + 0.20, -15.0, 2.58), P(u + 0.22, -15.0, 2.58), P(u + 0.22, -15.0, 0.15), P(u + 0.20, -15.0, 0.15), IRON, S);
        box(mb, u - 0.24, u + 0.24, -15.12, -14.88, 0.10, 0.15, WOOD, WOOD);
    }
    face(mb, P(4.2, 6.0, 2.0), P(5.0, 6.0, 2.0), P(5.0, 10.0, PLAY_Y + 0.2), P(4.2, 10.0, PLAY_Y + 0.2), K(0.62, 0.64, 0.66), UP + S);   // the slide
    box(mb, 4.15, 4.2, 5.3, 6.0, PLAY_Y, 2.0, IRON, IRON); box(mb, 5.0, 5.05, 5.3, 6.0, PLAY_Y, 2.0, IRON, IRON);
    box(mb, -6.0, -3.0, -6.5, -3.5, PLAY_Y, PLAY_Y + 0.3, WOOD, K(0.80, 0.74, 0.58));
    tree(mb, -6.7, PN + 3.2, 11.5, 2001); tree(mb, 6.7, PN + 3.2, 12.0, 2002); tree(mb, -6.7, PS - 3.2, 11.0, 2003); tree(mb, 6.7, PS - 3.2, 12.5, 2004);
}
}   // namespace

void field_gardens_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.5); NEAR = close;
    for (int i = 0; i < 4; i++) { building(mb, 0, 1, HV[i], 10 + i); building(mb, 0, -1, HV[i], 20 + i); }
    building(mb, 1, 1, 0, 30); building(mb, 1, -1, 0, 31);
    if (!NEAR) return;
    for (int i = 0; i < 4; i++) { h_grounds(mb, 1, HV[i], 100 + i); h_grounds(mb, -1, HV[i], 200 + i); }
    e_grounds(mb, 1, 300); e_grounds(mb, -1, 301);
    garden(mb);
}
