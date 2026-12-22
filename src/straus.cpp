// The Straus Building (Graham, Anderson, Probst & White, Pierce Anderson's last design; built 1923-24 for S. W. Straus &
// Co., the Continental Companies' since 1943), 310 S. Michigan Avenue at the south-west corner of Jackson Boulevard, as it
// stood in June 1950 (MODEL_STRAUS): a hollow square of twenty-two storeys round a light court, faced in Indiana limestone,
// and on its Michigan Avenue side a tower of ten storeys more, its crown a colonnade, an attic, the stepped pyramid and on
// the pyramid's top four bison carrying the glass beehive, the lantern that held the beacons. The North Shore's trains
// passed it 70 m off on the Wabash Avenue 'L'.
//  - From the Commission on Chicago Landmarks' report on the Historic Michigan Boulevard District (2002), The Architectural
//    Forum of September 1924 (plate 44: the photograph, the typical, ground and basement floor plans), Stone of July 1925,
//    the photographs of 1924 and 1928 (Chicagology), photographs of 2008-2016 (Wikimedia Commons), the Cook County
//    orthophotographs of 2016 and 2018 (Illinois State Geological Survey) and OpenStreetMap's outline (relation 17414022).
//  - Heights from the photographs of 1924 and 1928 (their verticals parallel), scaled on the main cornice at 260 ft beside
//    the McCormick Building's: the beehive's top at about 133 m, as the Commission's 430 ft; the 475 ft of Stone (1925) and
//    of the references since does not agree with the photographs (docs/DATA.md).
// Night: the offices' windows light one by one, the shops and the lobby at dusk. The stepped pyramid floodlit and the
// beehive lit, its four beacons shining to the four points of the compass, by the rule the skyline's towers follow (a top
// lit if it ever was): the pyramid "bathed in colored light" and the beehive's searchlights from 1924, the blue light only
// from 1954 (FLOODLIT below; their use in 1950 is ASSUMED). docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the cornices, the crown's detail; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// a flat face, its normal from its diagonals, turned to look along `want`; nl 2: a surface a lamp lights, 3: glass lit from
// within (gfx.h)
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
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top, double nl = 1) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0, nl);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S, nl);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0, nl);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E, nl);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP, nl);
}
// a quad lying level, corners in the plan
void flat(MeshBuilder& mb, double u0, double v0, double u1, double v1, double y, Col c, double nl = 1) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP, nl);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building).
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
// the wall from (u0, v0) to (u1, v1), facing `out` (a direction in the plan)
Wall wall_out(double u0, double v0, double u1, double v1, double ou, double ov) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    V3 t = H(du / l, dv / l), n = H(dv / l, -du / l);
    if (dot(n, H(ou, ov)) < 0) n = n * -1.0;
    return Wall{P(u0, v0, 0), t, n, l};
}
// a rectangle in the wall's plane, d out of it
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c, double nl = 1) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n, nl);
}
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true, double nl = 1) {
    rect(mb, w, s0, s1, y0, y1, d1, c, nl);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0, nl);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t, nl);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.04), UP, nl);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0, nl);
}
// an opening through the wall's face, `in` deep: its reveals, soffit and sill, and what fills it at the back
void opening(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double in, Col wallc, Col fill, double d = 0) {
    rect(mb, w, s0, s1, y0, y1, d - in, fill);
    if (!CLOSE) return;
    face(mb, w.W(s0, y0, d), w.W(s0, y1, d), w.W(s0, y1, d - in), w.W(s0, y0, d - in), scale(wallc, 0.78), w.t);
    face(mb, w.W(s1, y0, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s1, y0, d - in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(s0, y1, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s0, y1, d - in), scale(wallc, 0.58), UP * -1.0);
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y0, d - in), w.W(s0, y0, d - in), scale(wallc, 1.02), UP);
}
// the point of the frame a wall's point stands over: (u, v)
void uv_of(const Wall& w, double s, double d, double& u, double& v) { const V3 p = w.W(s, 0, d) - C; u = dot(p, E); v = dot(p, S); }

// ---- glass ----
// an office's window: about `share` of the rooms lit after dark, each from its own time in the evening (an opaque vertex's
// alpha is a lamp's threshold); its glass a little lighter or darker from room to room
Col office(int id, int i, int j, double share) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, 0.82 + 0.36 * t); c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    return c;
}
// a shop's window: lit from dusk, most of them late into the night
Col shopglass(double h) {
    double f = h * 7.31; f -= m_floor(f);
    return f < 0.22 ? A(K(0.12, 0.12, 0.11), 1.0) : A(K(0.17, 0.155, 0.13), 0.02 + 0.10 * h);
}
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk

// ---- the stone, the brick and the metal (darkened by the Loop's soot of 1950) ----
const Col LIME = K(0.63, 0.61, 0.56),          // variegated Indiana limestone: the shaft, the tower
          LIME_L = K(0.69, 0.67, 0.62),        // its mouldings, washed lighter by the rain
          BUFF = K(0.65, 0.605, 0.525),        // select buff Indiana limestone: the five lowest storeys (Stone, 1925)
          PYR = K(0.71, 0.69, 0.64),           // the pyramid's limestone, lighter than the shaft's in the photographs
          BRICK = K(0.60, 0.53, 0.43),         // the alley, the court and the wall over the neighbour [ASSUMED buff common brick]
          TAR = K(0.24, 0.235, 0.22), BRZ = K(0.27, 0.21, 0.13), SPAN = K(0.30, 0.26, 0.19),
          HIVE_RIB = K(0.24, 0.21, 0.15),      // the beehive's bronze frame
          HIVE_GL = K(0.30, 0.285, 0.235);     // its glass: dark by day, after dark lit from within (gfx.h's stained glass)
const double GLASS3 = 3;                       // (a normal of length 3: glass lit from within after dark)

// The floodlighting of the crown and the beacons in the beehive, by the rule the skyline's towers follow
// (tools/build_skyline.py: lit if the research says it was floodlit or carried a beacon at some point, 1950 not verified):
// "the stepped lantern of the Straus Building was bathed in colored light and its ornamental glass beehive included a
// flashing beacon", part of the original design (the Commission's report, 2002); "Searchlights, which beamed in all
// directions from the beehive, were replaced in 1954 by a blue light. The stepped pyramid remains floodlit." Drawn: the
// pyramid, its base and the bison's pedestal in their own colour in lamplight [the colour of 1924 not found: white
// ASSUMED], the beehive's glass glowing warm white and a searchlight's lens shining from it each way; on once it is properly
// dark, as the skyline's floodlit tops (src/skyline.cpp's threshold).
const bool FLOODLIT = true;
const double FL = FLOODLIT ? 2 : 1;            // (a normal of length 2: a surface a lamp lights, gfx.h)
Col flood(Col c) { if (FLOODLIT) c.a = 150; return c; }

// ---- the plan and the heights ----
// The frame: u east along Jackson Boulevard, v south along Michigan Avenue, centred on the lot (OpenStreetMap's outline,
// 52.8 m on Jackson Boulevard by 48.3 m on Michigan Avenue: 171 by 160 ft in the old record). The light court in the middle
// (the Forum's typical floor plan; OpenStreetMap's inner ring), 17.4 by 15 m. The tower over the middle of the Michigan
// Avenue front, its east face that front's, 23.2 m wide (eight of the front's sixteen bays) and 19 m deep, its west face on
// the court's east wall [ESTIMATED from the photographs and the orthophotographs].
const double PU = 26.4, PV = 24.13;
const double TU0 = 7.4, TU1 = PU, TV = 11.6, XU = (TU0 + TU1) / 2;          // the tower, its axis at u = XU
const double KU = 7.3, KV = 9.1;                                            // the set-in attic, about the axis
const double YU = 6.3, YV = 7.55, YT = 2.2;                                 // the pyramid's base and its top, about the axis
const double CU0 = -10.0, CU1 = TU0, CV = 7.5;                              // the light court
const double WING = 12.53;                                                  // a wing of the Michigan Avenue front (v)
// Storeys: the ground storey 5.6 m, the arcade's two storeys to 13.2 m, the fourth storey to 16.9 m and the base's cornice;
// storey 5 to 21.6 m [ESTIMATED from the photographs of 1924 and 1928]; above that the levels are the lidar survey's of 2022
// (Illinois State Geological Survey, Cook County surface model, over the Michigan Avenue sidewalk at 181.1 m): the wings'
// attic roofs 88.0 to 88.3 m, the tower's attic storey 106.3, the set-in attic 113.6, the bison's pedestal and the drum to
// 129.4, the beehive's top 137.4 m (451 ft). They fit sixteen storeys of 12 ft (3.66 m) to the main cornice's soffit at 80.2 m
// (its top 82.5 m), three more to the belt course (91.1 m), the colonnade's two (to 99.2 m), the entablature, an attic storey
// (to 106.1 m), the set-in attic's two (to 112.6 m) and its cornice; the pyramid's base, the stepped pyramid (114.9 to
// 127.5 m), the pedestal, the drum of the bells and the beehive of 20 ft. (Before the survey was used the model stood 3.5 %
// lower throughout, its beehive at 132.7 m: the main cornice had been put at the zoning's 264 ft. The cited 475 ft is not
// explained by the survey either; a few returns at about 145 m over the beehive are not a finial the photographs show.)
const double G1 = 5.6, G3 = 13.2, G4 = 16.9, GC = 18.0;
const double FH = 3.66, S6 = 21.6, S18 = S6 + 12 * FH, S19 = S18 + FH, S21 = S19 + 2 * FH, MC0 = S21 + FH, MC1 = 82.5, AT1 = 88.2;
const double TB = MC0 + 3 * FH, TC0 = TB + 0.75, TC1 = TC0 + 7.3, TE = TC1 + 3.1, TA1 = TE + 3.8, TA2 = TA1 + 6.5, TAC = TA2 + 0.9;
const double PY0 = TAC + 1.4, PY1 = PY0 + 12.6, PD1 = PY1 + 1.8, DR1 = PD1 + 1.9, BH1 = DR1 + 6.2;
const double KAR = 23.5;            // the Karpen Building's roof against the south wall (318 S. Michigan, 76 ft)
const double WY0 = 0.95, WY1 = 3.05; // a typical window: its sill and head over the floor

// Window columns: their centres along a wall and their width.
struct Cols { double c[40]; int n; double w; };
Cols cols_even(double mid, double step, int n, double w) {
    Cols r; r.n = n < 40 ? n : 40; r.w = w;
    for (int i = 0; i < r.n; i++) r.c[i] = mid + (i - (n - 1) / 2.0) * step;
    return r;
}
// the Michigan Avenue front's sixteen (four in each wing, eight in the tower's face), s from Jackson Boulevard
Cols cols_michigan() {
    Cols r; r.n = 0; r.w = 1.25;
    for (int i = 0; i < 4; i++) r.c[r.n++] = WING / 2 + (i - 1.5) * 2.55;
    for (int i = 0; i < 8; i++) r.c[r.n++] = PV + (i - 3.5) * 2.45;
    for (int i = 0; i < 4; i++) r.c[r.n++] = 2 * PV - WING / 2 + (i - 1.5) * 2.55;
    return r;
}
int SEQ = 0;      // numbers the faces for the lit rooms' pattern

// ---- the faces of the shaft ----
// Storeys of windows punched in a flat wall: the wall's face from s0 to s1, from y0 for n storeys fh high, a window in each
// storey of each column of cl whose centre lies between s0 and s1, from wy0 to wy1 over its floor, set rec into the wall
// (close to: its reveals, the head's soffit, the sill, the sashes' meeting rail). Far off the wall whole and the panes on
// its face, a pane to every three storeys, lit or dark as a block of rooms.
void punched(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int n, double fh, const Cols& cl, double wy0, double wy1,
             double rec, Col wallc, double share, double d0 = 0) {
    if (n <= 0) return;
    const int id = SEQ++;
    const double y1 = y0 + n * fh, hw = cl.w / 2;
    if (!CLOSE) {
        rect(mb, w, s0, s1, y0, y1, d0, wallc);
        for (int i = 0; i < cl.n; i++) {
            if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
            for (int j = 0; j < n; j += 3) {
                const int k = j + 2 < n ? j + 2 : n - 1;
                rect(mb, w, cl.c[i] - hw, cl.c[i] + hw, y0 + j * fh + wy0, y0 + k * fh + wy1, d0 + 0.15, office(id, i, j, share));
            }
        }
        return;
    }
    double s = s0;
    for (int i = 0; i < cl.n; i++) {                                            // the piers between the columns
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw;
        if (a > s + 1e-6) rect(mb, w, s, a, y0, y1, d0, wallc);
        s = cl.c[i] + hw;
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, y0, y1, d0, wallc);
    const double dr = d0 - rec; const Col sash = scale(wallc, 0.42);
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw, b = cl.c[i] + hw;
        double yb = y0;
        for (int j = 0; j < n; j++) {
            const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
            if (g0 > yb + 1e-6) rect(mb, w, a, b, yb, g0, d0, wallc);
            rect(mb, w, a, b, g0, g1, dr, office(id, i, j, share));
            face(mb, w.W(a, g0, d0), w.W(a, g1, d0), w.W(a, g1, dr), w.W(a, g0, dr), scale(wallc, 0.80), w.t);
            face(mb, w.W(b, g0, d0), w.W(b, g1, d0), w.W(b, g1, dr), w.W(b, g0, dr), scale(wallc, 0.80), w.t * -1.0);
            face(mb, w.W(a, g1, d0), w.W(b, g1, d0), w.W(b, g1, dr), w.W(a, g1, dr), scale(wallc, 0.60), UP * -1.0);
            face(mb, w.W(a, g0, d0), w.W(b, g0, d0), w.W(b, g0, dr), w.W(a, g0, dr), scale(wallc, 1.06), UP);
            const double ym = (g0 + g1) / 2; rect(mb, w, a, b, ym - 0.035, ym + 0.035, dr + 0.03, sash);
            yb = g1;
        }
        if (y1 > yb + 1e-6) rect(mb, w, a, b, yb, y1, d0, wallc);
    }
}
// Windows on a plain wall (the alley, the court, the wall over the neighbour): the face whole from ya to yb, the glass on
// it in storeys from y0 (only the storeys wholly over ya), no reveals
void plain(MeshBuilder& mb, const Wall& w, double s0, double s1, double ya, double yb, double y0, int n, double fh, const Cols& cl,
           Col wallc, double share) {
    const int id = SEQ++;
    rect(mb, w, s0, s1, ya, yb, 0, wallc);
    const double hw = cl.w / 2; const int step = CLOSE ? 1 : 3;
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] - hw < s0 || cl.c[i] + hw > s1) continue;
        for (int j = 0; j < n; j += step) {
            if (y0 + j * fh < ya - 0.01) continue;
            const int k = j + step - 1 < n ? j + step - 1 : n - 1;
            rect(mb, w, cl.c[i] - hw, cl.c[i] + hw, y0 + j * fh + WY0, y0 + k * fh + WY1, CLOSE ? 0.04 : 0.15, office(id, i, j, share));
        }
    }
}
// rusticated stone: the joints' shadows across a stretch of wall, every `step` up from y0 to y1
void rustic(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double step, Col c, double d = 0) {
    if (!CLOSE || s1 - s0 < 0.05) return;
    for (double y = y0 + step; y < y1 - 0.05; y += step) rect(mb, w, s0, s1, y - 0.045, y + 0.045, d + 0.012, scale(c, 0.74));
}
// a band course along a wall: d out of its face, y0 to y1
void band(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double out, Col c) {
    block(mb, w, s0, s1, y0, y1, 0, out, c, CLOSE);
}
// an engaged column standing out of the wall at s, its shaft r round (half of an octagon), from y0 to y1, its base and
// its capital; d: the face it stands on
void column(MeshBuilder& mb, const Wall& w, double s, double y0, double y1, double r, double d, Col c) {
    if (!CLOSE) { rect(mb, w, s - r * 0.8, s + r * 0.8, y0, y1, d + 0.12, scale(c, 1.05)); return; }
    const int nk = 4;
    for (int k = 0; k < nk; k++) {
        const double a0 = PI * k / nk, a1 = PI * (k + 1) / nk;
        const double s0 = s - r * m_cos(a0), s1 = s - r * m_cos(a1), e0 = d + r * m_sin(a0), e1 = d + r * m_sin(a1);
        const V3 n = w.t * -m_cos((a0 + a1) / 2) + w.n * m_sin((a0 + a1) / 2);
        face(mb, w.W(s0, y0 + 0.5, e0), w.W(s1, y0 + 0.5, e1), w.W(s1, y1 - 0.55, e1), w.W(s0, y1 - 0.55, e0), scale(c, 0.92 + 0.1 * m_sin((a0 + a1) / 2)), n);
    }
    block(mb, w, s - r - 0.12, s + r + 0.12, y0, y0 + 0.5, d, d + r + 0.1, scale(c, 1.05), false);                 // its base
    block(mb, w, s - r - 0.2, s + r + 0.2, y1 - 0.55, y1, d, d + r + 0.16, scale(c, 1.08), true);                  // its capital
    block(mb, w, s - r * 0.75, s + r * 0.75, y1 - 0.75, y1 - 0.55, d, d + r * 0.9, scale(c, 1.05), false);
}

// ---- the base: storeys 1 to 4 on the street fronts ----
// A bay of the base's arcade: s0 to s1 along the front. Its kind: 0 a shop, 1 the main entrance, 2 the entrance on Jackson
// Boulevard.
struct Bay { double s0, s1; int kind; };
// The base of a street front, rusticated select buff limestone from the footings to the cornice over the fourth storey: in
// each bay a shop in the ground storey (bronze frames, the display window, the transom), over it the arcade's opening as the
// remodelling of the 1940s left it (where the round-arched windows of the banking floors had been, a window to each of the
// two storeys in a square-headed opening; the form ASSUMED), in the fourth storey a pair of small windows; the entrances.
void base_front(MeshBuilder& mb, const Wall& w, const Bay* bays, int nb) {
    const int id = SEQ++;
    const double PI2 = 0.9;                                                     // the openings stand this far in from a bay's edges
    if (!CLOSE) {
        rect(mb, w, 0, w.len, FY, G4, 0, BUFF);
        for (int b = 0; b < nb; b++) {
            const Bay& B = bays[b]; const double a = B.s0 + PI2, c = B.s1 - PI2;
            rect(mb, w, a, c, 0.5, B.kind == 1 ? 9.4 : 4.6, 0.05, B.kind ? A(K(0.15, 0.135, 0.11), 0.02) : shopglass(hash2(id * 37 + b, SEED + 11)));
            if (B.kind != 1) rect(mb, w, a, c, G1 + 0.8, G3 - 0.4, 0.05, office(id, b, 0, 0.3));
        }
        block(mb, w, -0.1, w.len + 0.1, G4, GC, 0, 0.5, BUFF, false);
        return;
    }
    // the piers: the corners and between the bays, full height of the base, rusticated
    double s = 0;
    for (int b = 0; b <= nb; b++) {
        const double e = b < nb ? bays[b].s0 + PI2 : w.len;
        if (e > s + 1e-6) { rect(mb, w, s, e, FY, G4, 0, BUFF); rustic(mb, w, s, e, 0.0, G4, 0.62, BUFF); }
        if (b < nb) s = bays[b].s1 - PI2;
    }
    for (int b = 0; b < nb; b++) {
        const Bay& B = bays[b]; const double a = B.s0 + PI2, c = B.s1 - PI2, m = (a + c) / 2;
        const double h = hash2(id * 37 + b, SEED + 11);
        double top = G1 - 0.6;                                                  // the head of the ground storey's opening
        if (B.kind == 1) {
            // the main entrance: a tall opening, the doors under a bronze transom, a screen of bronze and glass over them to
            // the arcade's head, the lobby lit behind; a bronze lantern either side
            top = 9.4;
            const double in = 1.1;
            opening(mb, w, a, c, FY, top, in, BUFF, A(K(0.15, 0.135, 0.11), 0.02));
            for (int e = -1; e <= 1; e += 2) {                                   // two revolving doors
                const double dc = m + e * (c - a) / 4;
                block(mb, w, dc - 0.95, dc + 0.95, 0, 2.6, -in, -in + 0.06, A(K(0.15, 0.14, 0.12), 0.02), false);
                block(mb, w, dc - 1.0, dc + 1.0, 2.6, 2.85, -in, -in + 0.25, BRZ, true);
                for (int q = -1; q <= 1; q++) rect(mb, w, dc + q * 0.9 - 0.04, dc + q * 0.9 + 0.04, 0, 2.6, -in + 0.08, BRZ);
            }
            block(mb, w, a, c, 3.0, 3.45, -in, -in + 0.3, BRZ, true);              // the transom bar
            for (double x = a + 0.7; x < c - 0.3; x += 0.7) rect(mb, w, x - 0.05, x + 0.05, 3.45, top, -in + 0.06, BRZ);
            for (int r = 1; r < 4; r++) { const double y = 3.45 + r * (top - 3.45) / 4; rect(mb, w, a, c, y - 0.05, y + 0.05, -in + 0.06, BRZ); }
            rect(mb, w, a, c, 3.45, top, -in + 0.02, A(K(0.14, 0.13, 0.11), 0.02));     // the screen's glass, the lobby's light through it
            for (int e = -1; e <= 1; e += 2) {
                const double x = e < 0 ? a - 0.55 : c + 0.55;
                block(mb, w, x - 0.2, x + 0.2, 2.6, 3.9, 0, 0.4, BRZ, true);
                rect(mb, w, x - 0.14, x + 0.14, 2.7, 3.8, 0.41, LAMPW);
            }
            rect(mb, w, a, c, top, G3 + 0.3, 0, BUFF);                            // the plain stone over it, to the fourth storey
            rustic(mb, w, a, c, top, G3 + 0.3, 0.62, BUFF);
        } else {
            if (B.kind == 2) {                                                  // the entrance on Jackson Boulevard: a vestibule, a revolving door
                const double in = 0.9;
                opening(mb, w, a, c, FY, top, in, BUFF, A(K(0.15, 0.135, 0.11), 0.02));
                block(mb, w, m - 0.95, m + 0.95, 0, 2.6, -in, -in + 0.06, A(K(0.15, 0.14, 0.12), 0.02), false);
                block(mb, w, a, c, 2.6, 2.9, -in, -in + 0.25, BRZ, true);
                rect(mb, w, a, c, 2.9, top, -in + 0.04, A(K(0.14, 0.13, 0.11), 0.02));
                block(mb, w, m - 0.2, m + 0.2, 3.3, 4.1, 0, 0.35, BRZ, true);
                rect(mb, w, m - 0.14, m + 0.14, 3.4, 4.0, 0.36, LAMPW);
            } else {                                                            // a shop: the bulkhead, the window, the transom and the sign band
                block(mb, w, a, c, FY, 0.55, -0.3, -0.24, scale(BUFF, 0.7), false);
                rect(mb, w, a, c, 0.55, 3.55, -0.3, shopglass(h));
                rect(mb, w, a, c, 3.7, 4.35, -0.3, scale(shopglass(h), 0.85));
                rect(mb, w, a, c, 4.35, top, -0.22, scale(BRZ, 0.85));
                face(mb, w.W(a, 0.55, 0), w.W(a, top, 0), w.W(a, top, -0.3), w.W(a, 0.55, -0.3), scale(BUFF, 0.8), w.t);
                face(mb, w.W(c, 0.55, 0), w.W(c, top, 0), w.W(c, top, -0.3), w.W(c, 0.55, -0.3), scale(BUFF, 0.8), w.t * -1.0);
                face(mb, w.W(a, top, 0), w.W(c, top, 0), w.W(c, top, -0.3), w.W(a, top, -0.3), scale(BUFF, 0.6), UP * -1.0);
                block(mb, w, a, c, 3.55, 3.7, -0.3, -0.2, BRZ, true);
                for (int q = 1; q < 3; q++) { const double x = a + (c - a) * q / 3; rect(mb, w, x - 0.035, x + 0.035, 0.55, 3.55, -0.27, BRZ); }
                // an awning over every other shop, its canvas rolled down for the June sun [ASSUMED]
                if (hash2(id * 11 + b, 5) < 0.5) {
                    const Col cv = hash2(id + b, 9) < 0.5 ? K(0.20, 0.30, 0.22) : K(0.42, 0.17, 0.12);
                    face(mb, w.W(a + 0.1, top - 0.05, 0.05), w.W(c - 0.1, top - 0.05, 0.05), w.W(c - 0.1, 3.0, 1.6), w.W(a + 0.1, 3.0, 1.6), cv, w.n + UP);
                    rect(mb, w, a + 0.1, c - 0.1, 2.75, 3.0, 1.6, scale(cv, 0.8));
                }
            }
            // the stone over the ground storey, the arcade's opening, the stone over it to the fourth storey
            rect(mb, w, a, c, top, G1 + 0.6, 0, BUFF);
            const double o0 = G1 + 0.6, o1 = G3 - 0.4, mid = (G1 + G3) / 2 + 0.1;
            opening(mb, w, a, c, o0, o1, 0.45, BUFF, SPAN);
            rect(mb, w, a, c, o0 + 0.2, mid - 0.35, -0.42, office(id, b, 1, 0.3));                // the second storey's window
            rect(mb, w, a, c, mid + 0.35, o1 - 0.2, -0.42, office(id, b, 2, 0.3));                // the third's
            for (int q = 1; q < 3; q++) { const double x = a + (c - a) * q / 3; rect(mb, w, x - 0.06, x + 0.06, o0, o1, -0.4, scale(BRZ, 1.1)); }
            rect(mb, w, a, c, o1, G3 + 0.3, 0, BUFF);
        }
        // the fourth storey: a pair of small windows over the bay
        const double y0 = G3 + 0.3, y1 = G4, w0 = G3 + 0.95, w1 = G3 + 2.45;
        rect(mb, w, a, c, y0, w0, 0, BUFF); rect(mb, w, a, c, w1, y1, 0, BUFF);
        double xs = a;
        for (int k = 0; k < 2; k++) {
            const double x0 = m + (k ? 0.45 : -1.65), x1 = x0 + 1.2;
            rect(mb, w, xs, x0, w0, w1, 0, BUFF);
            opening(mb, w, x0, x1, w0, w1, 0.3, BUFF, office(id, b, 3 + k, 0.25));
            xs = x1;
        }
        rect(mb, w, xs, c, w0, w1, 0, BUFF);
    }
    // the base's cornice over the fourth storey, its dentils
    block(mb, w, -0.1, w.len + 0.1, G4, G4 + 0.35, 0, 0.18, BUFF, true);
    block(mb, w, -0.1, w.len + 0.1, G4 + 0.6, GC, 0, 0.55, scale(BUFF, 1.06), true);
    for (double x = 0.15; x < w.len - 0.1; x += 0.36) rect(mb, w, x - 0.1, x + 0.1, G4 + 0.35, G4 + 0.6, 0.2, scale(BUFF, 1.04));
}

// The main cornice over the 21st storey (78.2 to 80.5 m): a fillet, the corona on its modillions, the cymatium
void cornice(MeshBuilder& mb, const Wall& w, double s0, double s1, Col c, bool endA, bool endB) {
    const double e0 = endA ? -1.2 : 0, e1 = endB ? 1.2 : 0;
    block(mb, w, s0, s1, MC0 + 0.55, MC0 + 0.9, 0, 0.3, c, true);
    block(mb, w, s0 + e0, s1 + e1, MC0 + 1.05, MC1 - 0.3, 0, 1.15, scale(c, 1.03), true);
    block(mb, w, s0 + e0, s1 + e1, MC1 - 0.3, MC1, 0, 1.25, scale(c, 1.08), false);
    if (!CLOSE) return;
    for (double x = s0 + 0.45; x < s1 - 0.3; x += 0.9) block(mb, w, x - 0.12, x + 0.12, MC0 + 0.9, MC0 + 1.05, 0.3, 1.0, scale(c, 0.95), true);
}
// The attic over the main cornice on a street front (80.5 to 86 m): its wall a little behind the cornice's line, a row of
// sunk panels, a band, and its cap sloping back to the roof
void attic(MeshBuilder& mb, const Wall& w, double s0, double s1, Col c) {
    const double d = -0.3, yc = AT1 - 0.9;
    rect(mb, w, s0, s1, MC1, yc, d, c);
    face(mb, w.W(s0, yc, d), w.W(s1, yc, d), w.W(s1, AT1, d - 1.1), w.W(s0, AT1, d - 1.1), scale(c, 1.05), w.n + UP);
    if (!CLOSE) return;
    for (double x = s0 + 1.05; x < s1 - 0.8; x += 2.1) {
        rect(mb, w, x - 0.45, x + 0.45, MC1 + 1.6, MC1 + 2.8, d + 0.02, scale(c, 0.8));
        rect(mb, w, x - 0.45, x + 0.45, MC1 + 2.65, MC1 + 2.8, d + 0.03, scale(c, 0.6));
    }
    block(mb, w, s0, s1, yc - 0.6, yc - 0.3, d, d + 0.14, scale(c, 1.06), true);
}

// ---- the tower's crown, over the belt course: the colonnade, the entablature, the attic storey with its urns, the set-in
// attic; one face of four, from s = 0 to len along its wall; `cols` its window columns ----
void crown_face(MeshBuilder& mb, const Wall& w, const Cols& cl, int nbay) {
    const int id = SEQ++;
    const double L = w.len, cp = 2.2, bw = (L - 2 * cp) / nbay, rec = 0.55;
    const double sh = 0.18;
    band(mb, w, -0.15, L + 0.15, TB, TC0, 0.22, LIME_L);                                  // the belt course
    // the colonnade: the corner piers, the tall windows between the columns, the columns
    rect(mb, w, 0, cp, TC0, TC1, 0, LIME); rect(mb, w, L - cp, L, TC0, TC1, 0, LIME);
    if (!CLOSE) {                                                                        // far off: the recess, a pane to each bay, the columns
        rect(mb, w, cp, L - cp, TC0, TC1, -rec, LIME);
        for (int b = 0; b < nbay; b++) rect(mb, w, cp + b * bw + 0.42, cp + (b + 1) * bw - 0.42, TC0 + 0.5, TC1 - 0.6, -rec + 0.05, office(id, b, 0, sh));
        for (int b = 1; b < nbay; b++) column(mb, w, cp + b * bw, TC0, TC1 - 0.6, 0.36, -rec, LIME_L);
    } else {
        face(mb, w.W(cp, TC0, 0), w.W(cp, TC1, 0), w.W(cp, TC1, -rec), w.W(cp, TC0, -rec), scale(LIME, 0.8), w.t);
        face(mb, w.W(L - cp, TC0, 0), w.W(L - cp, TC1, 0), w.W(L - cp, TC1, -rec), w.W(L - cp, TC0, -rec), scale(LIME, 0.8), w.t * -1.0);
        face(mb, w.W(cp, TC1, 0), w.W(L - cp, TC1, 0), w.W(L - cp, TC1, -rec), w.W(cp, TC1, -rec), scale(LIME, 0.6), UP * -1.0);
    rect(mb, w, cp, L - cp, TC1 - 0.6, TC1, -rec, LIME);                                  // the lintel over the windows
    for (int b = 0; b < nbay; b++) {
        const double a = cp + b * bw + 0.42, c = cp + (b + 1) * bw - 0.42, ym = (TC0 + TC1 - 0.6) / 2;
        rect(mb, w, cp + b * bw, cp + (b + 1) * bw, TC0, TC0 + 0.5, -rec, LIME);          // the sill
        rect(mb, w, a, c, TC0 + 0.5, ym - 0.3, -rec - 0.05, office(id, b, 0, sh));
        rect(mb, w, a, c, ym - 0.3, ym + 0.3, -rec - 0.02, SPAN);                         // the spandrel between the two storeys
        rect(mb, w, a, c, ym + 0.3, TC1 - 0.6, -rec - 0.05, office(id, b, 1, sh));
        if (CLOSE) for (int q = 0; q < 2; q++) { const double y = q ? (ym + 0.3 + TC1 - 0.6) / 2 : (TC0 + 0.5 + ym - 0.3) / 2; rect(mb, w, a, c, y - 0.04, y + 0.04, -rec - 0.02, scale(SPAN, 0.8)); }
        if (b > 0) column(mb, w, cp + b * bw, TC0, TC1 - 0.6, 0.36, -rec, LIME_L);
        rect(mb, w, b ? cp + b * bw + 0.36 : cp, a, TC0 + 0.5, TC1 - 0.6, -rec, LIME);     // the window's jambs behind the columns
        rect(mb, w, c, b < nbay - 1 ? cp + (b + 1) * bw - 0.36 : L - cp, TC0 + 0.5, TC1 - 0.6, -rec, LIME);
    }
    }
    // the entablature: the architrave, the frieze, the cornice on its dentils
    block(mb, w, -0.1, L + 0.1, TC1, TC1 + 0.95, 0, 0.12, LIME_L, true);
    rect(mb, w, -0.1, L + 0.1, TC1 + 0.95, TC1 + 1.85, 0.0, LIME);
    block(mb, w, -0.5, L + 0.5, TC1 + 1.85, TC1 + 2.35, 0, 0.55, scale(LIME_L, 1.02), true);
    block(mb, w, -0.75, L + 0.75, TC1 + 2.35, TE, 0, 0.85, scale(LIME_L, 1.06), true);
    if (CLOSE) for (double x = 0.2; x < L - 0.1; x += 0.42) rect(mb, w, x - 0.12, x + 0.12, TC1 + 1.6, TC1 + 1.85, 0.15, LIME_L);
    // the attic storey: its small windows over the columns' bays, the corner pedestals and their urns
    Cols ca = cl; ca.w = 1.0;
    punched(mb, w, 1.6, L - 1.6, TE, 1, TA1 - TE, ca, 0.9, 2.45, 0.3, LIME, sh * 0.7);
    for (int e = 0; e < 2; e++) {
        const double x0 = e ? L - 1.6 : 0, x1 = e ? L : 1.6;
        block(mb, w, x0, x1, TE, TA1, 0, 0.25, LIME, false);
    }
    block(mb, w, -0.2, L + 0.2, TA1 - 0.3, TA1, 0, 0.35, LIME_L, true);
}
// an urn on a corner pedestal of the tower's attic storey (the photographs' corner finials): a square plinth, the vase
// in two tapering stages, a knob
void urn(MeshBuilder& mb, double u, double v, double y) {
    box(mb, u - 0.75, u + 0.75, v - 0.75, v + 0.75, y, y + 0.45, LIME_L, LIME_L);
    if (!CLOSE) { box(mb, u - 0.45, u + 0.45, v - 0.45, v + 0.45, y + 0.45, y + 2.0, LIME_L, LIME_L); return; }
    const double r[5] = {0.32, 0.55, 0.5, 0.25, 0.12}, h[5] = {0.45, 0.85, 1.6, 1.9, 2.25};
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 8; k++) {
            const double a0 = 2 * PI * k / 8, a1 = 2 * PI * (k + 1) / 8;
            const V3 o0 = H(m_cos(a0), m_sin(a0)), o1 = H(m_cos(a1), m_sin(a1));
            face(mb, P(u, v, y + h[i]) + o0 * r[i], P(u, v, y + h[i]) + o1 * r[i], P(u, v, y + h[i + 1]) + o1 * r[i + 1], P(u, v, y + h[i + 1]) + o0 * r[i + 1],
                 scale(LIME_L, 0.9 + 0.12 * m_cos(a0 - 0.6)), (o0 + o1) * 0.5 + UP * ((r[i] - r[i + 1]) / (h[i + 1] - h[i])));
        }
}

// ---- the bison, the drum of the bells and the beehive ----
// A bison at a corner of the pedestal (the four that carry the beehive, limestone): couchant, facing out along the
// diagonal (o), its back rising from the rump to the hump over the shoulders, the head low and forward, the horns; at (u, v)
// on the pyramid's top y
void bison(MeshBuilder& mb, double u, double v, double y, V3 o) {
    const V3 s = cross(UP, o);
    const Col c = flood(scale(PYR, 0.96));
    auto Q = [&](double f, double l, double h) { return P(u, v, y) + o * f + s * l + UP * h; };
    const int n = CLOSE ? 4 : 2;
    const double fc[5] = {-1.1, -0.4, 0.15, 0.45, 0.62}, hc[5] = {0.78, 0.95, 1.38, 1.45, 1.05}, lc[5] = {0.36, 0.45, 0.55, 0.55, 0.45};
    const double ff[3] = {-1.1, 0.3, 0.62}, hf[3] = {0.78, 1.42, 1.05}, lf[3] = {0.36, 0.55, 0.45};
    const double* fs = CLOSE ? fc : ff; const double* hs = CLOSE ? hc : hf; const double* ls = CLOSE ? lc : lf;
    for (int i = 0; i < n; i++) {
        const double sl = (hs[i + 1] - hs[i]) / (fs[i + 1] - fs[i]);
        face(mb, Q(fs[i], -ls[i], hs[i]), Q(fs[i + 1], -ls[i + 1], hs[i + 1]), Q(fs[i + 1], ls[i + 1], hs[i + 1]), Q(fs[i], ls[i], hs[i]), scale(c, 1.05), UP - o * sl, FL);
        face(mb, Q(fs[i], -ls[i], 0), Q(fs[i + 1], -ls[i + 1], 0), Q(fs[i + 1], -ls[i + 1], hs[i + 1]), Q(fs[i], -ls[i], hs[i]), scale(c, 0.9), s * -1.0, FL);
        face(mb, Q(fs[i], ls[i], 0), Q(fs[i + 1], ls[i + 1], 0), Q(fs[i + 1], ls[i + 1], hs[i + 1]), Q(fs[i], ls[i], hs[i]), scale(c, 0.9), s, FL);
    }
    face(mb, Q(fs[0], -ls[0], 0), Q(fs[0], ls[0], 0), Q(fs[0], ls[0], hs[0]), Q(fs[0], -ls[0], hs[0]), scale(c, 0.85), o * -1.0, FL);       // the rump
    // the head, low before the shoulders: its brow, its face sloping down to the muzzle, its jaw and beard
    const double fn = fs[n], hn = hs[n], ln = ls[n];
    face(mb, Q(fn, -ln, hn), Q(fn, ln, hn), Q(1.0, 0.3, 0.72), Q(1.0, -0.3, 0.72), scale(c, 1.02), o + UP, FL);
    face(mb, Q(1.0, -0.3, 0.72), Q(1.0, 0.3, 0.72), Q(1.2, 0.22, 0.25), Q(1.2, -0.22, 0.25), scale(c, 0.97), o, FL);
    face(mb, Q(fn, -ln, 0), Q(fn, ln, 0), Q(1.2, 0.22, 0.25), Q(1.2, -0.22, 0.25), scale(c, 0.8), o - UP, FL);
    for (int e = -1; e <= 1; e += 2) {
        face(mb, Q(fn, e * ln, 0), Q(1.2, e * 0.22, 0.25), Q(1.0, e * 0.3, 0.72), Q(fn, e * ln, hn), scale(c, 0.88), s * (double)e, FL);
        if (CLOSE) tri(mb, Q(0.85, e * 0.32, 0.8), Q(1.0, e * 0.34, 0.78), Q(0.92, e * 0.62, 1.12), scale(c, 0.7), s * (double)e + UP, FL);     // a horn
    }
}
// the beehive's profile: its radius at height h over the drum (0 to 6.2 m): a skep, widest a third of the way up
double hive_r(double h) {
    const double hs[10] = {0.0, 0.5, 1.2, 2.0, 2.8, 3.6, 4.4, 5.1, 5.7, 6.2}, rs[10] = {1.62, 1.88, 2.06, 2.1, 2.03, 1.86, 1.6, 1.26, 0.8, 0.0};
    for (int i = 0; i < 9; i++) if (h <= hs[i + 1]) return rs[i] + (rs[i + 1] - rs[i]) * (h - hs[i]) / (hs[i + 1] - hs[i]);
    return 0;
}
void beehive(MeshBuilder& mb) {
    const double u = XU, v = 0;
    const int nk = CLOSE ? 16 : 8, nr = CLOSE ? 9 : 4;
    const double hs[10] = {0.0, 0.5, 1.2, 2.0, 2.8, 3.6, 4.4, 5.1, 5.7, 6.2}, hf[5] = {0.0, 1.2, 2.8, 4.4, 6.2};
    // the drum of the bells (the carillon's four bells hang under the beehive): an octagon, open between its piers
    for (int k = 0; k < 8; k++) {
        const double a0 = 2 * PI * (k + 0.5) / 8, a1 = 2 * PI * (k + 1.5) / 8, r = 1.7;
        const V3 o0 = H(m_cos(a0), m_sin(a0)), o1 = H(m_cos(a1), m_sin(a1)), out = (o0 + o1) * 0.5;
        const V3 b0 = P(u, v, PD1) + o0 * r, b1 = P(u, v, PD1) + o1 * r;
        if (!CLOSE) { face(mb, b0, b1, b1 + UP * (DR1 - PD1), b0 + UP * (DR1 - PD1), flood(scale(PYR, 0.85)), out, FL); continue; }
        const V3 m0 = mix(b0, b1, 0.22), m1 = mix(b0, b1, 0.78);
        face(mb, b0, m0, m0 + UP * (DR1 - PD1), b0 + UP * (DR1 - PD1), flood(scale(PYR, 0.92)), out, FL);
        face(mb, m1, b1, b1 + UP * (DR1 - PD1), m1 + UP * (DR1 - PD1), flood(scale(PYR, 0.92)), out, FL);
        face(mb, m0 - out * 0.5, m1 - out * 0.5, m1 - out * 0.5 + UP * (DR1 - PD1 - 0.25), m0 - out * 0.5 + UP * (DR1 - PD1 - 0.25), K(0.10, 0.09, 0.08), out);
        face(mb, m0 + UP * (DR1 - PD1 - 0.25), m1 + UP * (DR1 - PD1 - 0.25), m1 + UP * (DR1 - PD1), m0 + UP * (DR1 - PD1), flood(scale(PYR, 0.92)), out, FL);
    }
    // the beehive: glass between the bronze bands of its courses, lit from within after dark
    for (int i = 0; i < nr; i++)
        for (int k = 0; k < nk; k++) {
            const double h0 = CLOSE ? hs[i] : hf[i], h1 = CLOSE ? hs[i + 1] : hf[i + 1], r0 = hive_r(h0), r1 = hive_r(h1);
            const double a0 = 2 * PI * k / nk, a1 = 2 * PI * (k + 1) / nk;
            const V3 o0 = H(m_cos(a0), m_sin(a0)), o1 = H(m_cos(a1), m_sin(a1));
            const V3 p00 = P(u, v, DR1 + h0) + o0 * r0, p01 = P(u, v, DR1 + h0) + o1 * r0, p11 = P(u, v, DR1 + h1) + o1 * r1, p10 = P(u, v, DR1 + h1) + o0 * r1;
            const V3 want = (o0 + o1) * 0.5 * (h1 - h0) + UP * (r0 - r1);
            const Col g = scale(HIVE_GL, 0.9 + 0.2 * hash2(i * 17 + k, 3));
            if (r1 < 0.01) tri(mb, p00, p01, p11, g, want, GLASS3); else face(mb, p00, p01, p11, p10, g, want, GLASS3);
        }
    if (CLOSE) {
        for (int i = 1; i < 9; i++) {                                           // the bands of the courses
            const double h = hs[i], r = hive_r(h) + 0.05;
            for (int k = 0; k < nk; k++) {
                const double a0 = 2 * PI * k / nk, a1 = 2 * PI * (k + 1) / nk;
                const V3 o0 = H(m_cos(a0), m_sin(a0)), o1 = H(m_cos(a1), m_sin(a1));
                face(mb, P(u, v, DR1 + h - 0.07) + o0 * r, P(u, v, DR1 + h - 0.07) + o1 * r, P(u, v, DR1 + h + 0.07) + o1 * r, P(u, v, DR1 + h + 0.07) + o0 * r,
                     HIVE_RIB, (o0 + o1) * 0.5);
            }
        }
        for (int k = 0; k < 8; k++) {                                           // its ribs
            const double a = 2 * PI * (k + 0.5) / 8; const V3 o = H(m_cos(a), m_sin(a)), sd = cross(UP, o);
            for (int i = 0; i < 8; i++) {
                const V3 p0 = P(u, v, DR1 + hs[i]) + o * (hive_r(hs[i]) + 0.04), p1 = P(u, v, DR1 + hs[i + 1]) + o * (hive_r(hs[i + 1]) + 0.04);
                face(mb, p0 - sd * 0.06, p0 + sd * 0.06, p1 + sd * 0.06, p1 - sd * 0.06, HIVE_RIB, o);
            }
        }
        box(mb, u - 0.18, u + 0.18, v - 0.18, v + 0.18, BH1 - 0.15, BH1 + 0.35, HIVE_RIB, HIVE_RIB);      // the finial
    }
    // the four beacons: a searchlight's lens in the beehive toward each point of the compass, in its bronze ring
    for (int k = 0; k < 4; k++) {
        const double a = PI / 2 * k; const V3 o = H(m_cos(a), m_sin(a)), sd = cross(UP, o);
        const double hc = 2.0, rr = hive_r(hc) + 0.08, rl = 0.6;
        const V3 c0 = P(u, v, DR1 + hc) + o * rr;
        const int nq = CLOSE ? 10 : 4;
        for (int q = 0; q < nq; q++) {
            const double b0 = 2 * PI * q / nq, b1 = 2 * PI * (q + 1) / nq;
            const V3 e0 = sd * m_cos(b0) + UP * m_sin(b0), e1 = sd * m_cos(b1) + UP * m_sin(b1);
            tri(mb, c0 + o * 0.04, c0 + e0 * rl, c0 + e1 * rl, FLOODLIT ? rgb(0.80, 0.80, 0.76, 150 / 255.0) : K(0.5, 0.5, 0.48), o);
            if (CLOSE) face(mb, c0 + e0 * rl, c0 + e1 * rl, c0 + e1 * (rl + 0.16) - o * 0.05, c0 + e0 * (rl + 0.16) - o * 0.05, HIVE_RIB, o);
        }
    }
}

// ---- the stepped pyramid: limestone in courses, each set back from the one under it, floodlit ----
void pyramid(MeshBuilder& mb) {
    const int n = CLOSE ? 17 : 4;
    const double h = (PY1 - PY0) / n;
    for (int i = 0; i < n; i++) {
        const double f0 = (double)i / n, f1 = (double)(i + 1) / n;
        const double u0 = YU + (YT - YU) * f0, v0 = YV + (YT - YV) * f0, u1 = YU + (YT - YU) * f1, v1 = YV + (YT - YV) * f1;
        const double y0 = PY0 + i * h, y1 = y0 + h;
        const Col c = flood(scale(PYR, 0.95 + 0.08 * hash2(i, 41)));
        // the course's riser, all round
        face(mb, P(XU - u0, -v0, y0), P(XU + u0, -v0, y0), P(XU + u0, -v0, y1), P(XU - u0, -v0, y1), scale(c, 0.97), S * -1.0, FL);
        face(mb, P(XU - u0, v0, y0), P(XU + u0, v0, y0), P(XU + u0, v0, y1), P(XU - u0, v0, y1), scale(c, 0.92), S, FL);
        face(mb, P(XU - u0, -v0, y0), P(XU - u0, v0, y0), P(XU - u0, v0, y1), P(XU - u0, -v0, y1), scale(c, 0.9), E * -1.0, FL);
        face(mb, P(XU + u0, -v0, y0), P(XU + u0, v0, y0), P(XU + u0, v0, y1), P(XU + u0, -v0, y1), c, E, FL);
        // its tread: the ledge between this course's face and the next's
        const Col t = scale(c, 1.06);
        face(mb, P(XU - u0, -v0, y1), P(XU + u0, -v0, y1), P(XU + u1, -v1, y1), P(XU - u1, -v1, y1), t, UP, FL);
        face(mb, P(XU - u1, v1, y1), P(XU + u1, v1, y1), P(XU + u0, v0, y1), P(XU - u0, v0, y1), t, UP, FL);
        face(mb, P(XU - u0, -v0, y1), P(XU - u1, -v1, y1), P(XU - u1, v1, y1), P(XU - u0, v0, y1), t, UP, FL);
        face(mb, P(XU + u1, -v1, y1), P(XU + u0, -v0, y1), P(XU + u0, v0, y1), P(XU + u1, v1, y1), t, UP, FL);
    }
    flat(mb, XU - YT, -YT, XU + YT, YT, PY1, flood(PYR), FL);
    // the pedestal on its top, and at its corners the four bison that carry the drum and the beehive, facing out along the
    // diagonals
    box(mb, XU - 1.5, XU + 1.5, -1.5, 1.5, PY1, PD1, flood(scale(PYR, 0.93)), flood(PYR), FL);
    for (int k = 0; k < 4; k++) {
        const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
        bison(mb, XU + su * 1.3, sv * 1.3, PY1, normalize(H(su, sv)));
    }
}

// ---- the whole ----
void straus(MeshBuilder& mb) {
    SEQ = 0;
    const double sh = 0.25;                    // the share of the offices lit after dark
    const Wall wm = wall_out(PU, -PV, PU, PV, 1, 0);          // Michigan Avenue (east), s from Jackson Boulevard
    const Wall wj = wall_out(-PU, -PV, PU, -PV, 0, -1);       // Jackson Boulevard (north), s from the alley
    const Wall ww = wall_out(-PU, PV, -PU, -PV, -1, 0);       // the alley (west), s from the south
    const Wall wsth = wall_out(PU, PV, -PU, PV, 0, 1);        // the south wall over the Karpen Building, s from Michigan Avenue
    const Cols cm = cols_michigan(), cj = cols_even(PU, 2.95, 17, 1.3), cw = cols_even(PV, 2.95, 16, 1.2), csn = cols_even(PU, 2.95, 17, 1.2);
    // ---- the base: storeys 1 to 4 ----
    {
        Bay bm[7]; double s = 2.63;
        for (int b = 0; b < 7; b++) { const double wd = b == 3 ? 7.0 : 6.0; bm[b] = Bay{s, s + wd, b == 3 ? 1 : 0}; s += wd; }
        base_front(mb, wm, bm, 7);
        Bay bj[8];
        for (int b = 0; b < 8; b++) bj[b] = Bay{2.4 + 6.0 * b, 2.4 + 6.0 * (b + 1), b == 3 ? 2 : 0};
        base_front(mb, wj, bj, 8);
    }
    // ---- the street fronts over the base: storey 5, the band over it, the shaft ----
    // Michigan Avenue: the wings to the main cornice; between them the tower's face rising unbroken to its belt course
    const double sT0 = WING, sT1 = 2 * PV - WING;
    punched(mb, wm, 0, 2 * PV, GC, 1, S6 - GC, cm, 0.8, 2.9, 0.3, BUFF, sh);
    band(mb, wm, -0.1, 2 * PV + 0.1, S6 - 0.3, S6, 0.15, BUFF);
    punched(mb, wj, 0, 2 * PU, GC, 1, S6 - GC, cj, 0.8, 2.9, 0.3, BUFF, sh);
    band(mb, wj, -0.1, 2 * PU + 0.1, S6 - 0.3, S6, 0.15, BUFF);
    punched(mb, wm, sT0, sT1, S6, 19, FH, cm, WY0, WY1, 0.3, LIME, sh);
    // the wings and Jackson Boulevard: storeys 6 to 17, a band, the 18th, a band, the colonnade of the 19th and 20th, a band,
    // the 21st under the main cornice
    struct Run { const Wall* w; double s0, s1; const Cols* c; } runs[3] = {{&wm, 0, sT0, &cm}, {&wm, sT1, 2 * PV, &cm}, {&wj, 0, 2 * PU, &cj}};
    for (int r = 0; r < 3; r++) {
        const Wall& w = *runs[r].w; const double s0 = runs[r].s0, s1 = runs[r].s1; const Cols& cl = *runs[r].c;
        const bool eA = s0 < 0.01, eB = s1 > w.len - 0.01;                       // a corner of the building at this end
        punched(mb, w, s0, s1, S6, 12, FH, cl, WY0, WY1, 0.3, LIME, sh);
        band(mb, w, s0 - (eA ? 0.1 : 0), s1 + (eB ? 0.1 : 0), S18 - 0.2, S18 + 0.15, 0.14, LIME_L);
        punched(mb, w, s0, s1, S18 + 0.15, 1, FH - 0.15, cl, WY0 - 0.15, WY1 - 0.15, 0.3, LIME, sh);
        band(mb, w, s0 - (eA ? 0.1 : 0), s1 + (eB ? 0.1 : 0), S19 - 0.15, S19 + 0.25, 0.16, LIME_L);
        // the colonnade: a tall window to each column, two storeys high, set back between columns standing on the band
        {
            const int id = SEQ++; const double y0 = S19 + 0.25, y1 = S21 - 0.2, rec = 0.35, ww2 = 1.55;
            double s = s0;
            for (int i = 0; i < cl.n; i++) {
                if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
                const double a = cl.c[i] - ww2 / 2, b = cl.c[i] + ww2 / 2;
                if (a > s) rect(mb, w, s, a, y0, y1, 0, LIME);
                s = b;
                rect(mb, w, a, b, y0, y1, -rec, office(id, i, 0, sh));
                rect(mb, w, a, b, (y0 + y1) / 2 - 0.3, (y0 + y1) / 2 + 0.3, -rec + 0.04, SPAN);
                if (CLOSE) {
                    face(mb, w.W(a, y0, 0), w.W(a, y1, 0), w.W(a, y1, -rec), w.W(a, y0, -rec), scale(LIME, 0.8), w.t);
                    face(mb, w.W(b, y0, 0), w.W(b, y1, 0), w.W(b, y1, -rec), w.W(b, y0, -rec), scale(LIME, 0.8), w.t * -1.0);
                    face(mb, w.W(a, y1, 0), w.W(b, y1, 0), w.W(b, y1, -rec), w.W(a, y1, -rec), scale(LIME, 0.6), UP * -1.0);
                }
                // the column between this window and the next
                if (i + 1 < cl.n && cl.c[i + 1] < s1) column(mb, w, (cl.c[i] + cl.c[i + 1]) / 2, y0, y1, 0.3, 0, LIME_L);
            }
            if (s1 > s) rect(mb, w, s, s1, y0, y1, 0, LIME);
        }
        band(mb, w, s0 - (eA ? 0.1 : 0), s1 + (eB ? 0.1 : 0), S21 - 0.2, S21 + 0.1, 0.16, LIME_L);
        punched(mb, w, s0, s1, S21 + 0.1, 1, MC0 - S21 - 0.1, cl, 0.75, 2.6, 0.3, LIME, sh);
        cornice(mb, w, s0, s1, LIME_L, eA, eB);
    }
    // the attic over the main cornice: along Jackson Boulevard and over the two wings of Michigan Avenue, where it is a
    // storey of its own under a low hipped roof [the roof ESTIMATED from the orthophotographs]
    attic(mb, wj, 0, 2 * PU, LIME);
    attic(mb, wm, 0, sT0, LIME); attic(mb, wm, sT1, 2 * PV, LIME);
    for (int e = 0; e < 2; e++) {                                                // the wings' attic blocks: their inner sides and roofs
        const double v0 = e ? TV : -PV, v1 = e ? PV : -TV;
        const Wall wi = wall_out(TU0, v0, TU0, v1, -1, 0);
        rect(mb, wi, 0, wi.len, MC1, AT1, 0, LIME);
        if (e) {                                                                 // the south wing's south face, over the neighbour
            const Wall wo = wall_out(TU0, PV, PU, PV, 0, 1);
            rect(mb, wo, 0, wo.len, MC1, AT1 - 0.9, -0.3, LIME);
            face(mb, wo.W(0, AT1 - 0.9, -0.3), wo.W(wo.len, AT1 - 0.9, -0.3), wo.W(wo.len, AT1, -1.4), wo.W(0, AT1, -1.4), scale(LIME, 1.05), wo.n + UP);
        }
        const double a0 = e ? TV : -PV + 1.4, a1 = e ? PV - 1.4 : -TV;
        const double am = (a0 + a1) / 2;
        face(mb, P(TU0, a0, AT1), P(PU - 1.4, a0, AT1), P(PU - 2.4, am, AT1 + 1.2), P(TU0, am, AT1 + 1.2), scale(TAR, 1.3), UP - S * 0.5);
        face(mb, P(TU0, a1, AT1), P(PU - 1.4, a1, AT1), P(PU - 2.4, am, AT1 + 1.2), P(TU0, am, AT1 + 1.2), scale(TAR, 1.2), UP + S * 0.5);
        tri(mb, P(PU - 1.4, a0, AT1), P(PU - 1.4, a1, AT1), P(PU - 2.4, am, AT1 + 1.2), scale(TAR, 1.25), E + UP);
        tri(mb, P(TU0, a0, AT1), P(TU0, a1, AT1), P(TU0, am, AT1 + 1.2), LIME, E * -1.0);
    }
    // a flagpole on each wing's attic, near its outer corner (the photographs of 1924 and 1928) [their use in 1950 ASSUMED]
    for (int e = 0; e < 2; e++) {
        const double pu = PU - 4.0, pv = e ? PV - 4.0 : -PV + 4.0, r = CLOSE ? 0.11 : 0.2;
        box(mb, pu - 0.5, pu + 0.5, pv - 0.5, pv + 0.5, AT1, AT1 + 0.6, LIME_L, LIME_L);
        box(mb, pu - r, pu + r, pv - r, pv + r, AT1 + 0.6, AT1 + 16.0, K(0.55, 0.55, 0.53), K(0.55, 0.55, 0.53));
        if (CLOSE) box(mb, pu - 0.2, pu + 0.2, pv - 0.2, pv + 0.2, AT1 + 16.0, AT1 + 16.4, K(0.70, 0.60, 0.30), K(0.70, 0.60, 0.30));
    }
    // ---- the alley's wall and the wall over the Karpen Building: common brick, the limestone of the fronts turned round
    // their corners for a bay ----
    {
        const Cols& c = cw;
        rect(mb, ww, 0, 2 * PV - 2.6, FY, G1, 0, BRICK);
        punched(mb, ww, 0, 2 * PV - 2.6, G1, 20, (MC0 - G1) / 20, c, WY0, WY1, 0.22, BRICK, sh * 0.8);
        rect(mb, ww, 2 * PV - 2.6, 2 * PV, FY, MC0, 0, LIME);                          // the return of Jackson Boulevard's front
        block(mb, ww, -0.1, 2 * PV + 0.1, MC0, MC0 + 0.6, 0, 0.25, scale(BRICK, 1.1), CLOSE);
        rect(mb, ww, 0, 2 * PV, MC0 + 0.6, MC1 + 1.1, 0, BRICK);                         // the parapet
        if (CLOSE) for (int k = 0; k < 3; k++) { const double s0 = 6.0 + 14.0 * k; opening(mb, ww, s0, s0 + 2.4, 0, 3.4, 0.25, BRICK, K(0.16, 0.15, 0.14)); }   // the freight doors
        // the south wall: the party wall against the Karpen Building's seven storeys, then windows to the main cornice; the
        // south wing's face limestone, the rest brick
        const Cols& cs = csn;
        const double sl = PU - TU0;                                                     // the south wing's width on this wall
        rect(mb, wsth, 0, 2 * PU, FY, KAR, 0, BRICK);
        rect(mb, wsth, 0, 2 * PU, KAR, S6 + FH, 0, BRICK);
        punched(mb, wsth, 0, sl, S6 + FH, 15, FH, cs, WY0, WY1, 0.25, LIME, sh);
        punched(mb, wsth, sl, 2 * PU, S6 + FH, 15, FH, cs, WY0, WY1, 0.22, BRICK, sh * 0.8);
        cornice(mb, wsth, 0, sl, LIME_L, true, false);
        block(mb, wsth, sl, 2 * PU + 0.1, MC0, MC0 + 0.6, 0, 0.25, scale(BRICK, 1.1), CLOSE);
        rect(mb, wsth, sl, 2 * PU, MC0 + 0.6, MC1 + 1.1, 0, BRICK);
    }
    // ---- the roofs round the court, the court ----
    flat(mb, -PU, -PV, TU0, -CV, MC1, TAR);
    flat(mb, -PU, CV, TU0, PV, MC1, TAR);
    flat(mb, -PU, -CV, CU0, CV, MC1, TAR);
    if (CLOSE) {
        // the light court: its brick walls from the banking floors' roof up, a window to each office, the skylight at its foot
        const Wall lc[4] = {wall_out(CU0, -CV, CU1, -CV, 0, 1), wall_out(CU1, -CV, CU1, CV, -1, 0), wall_out(CU1, CV, CU0, CV, 0, -1), wall_out(CU0, CV, CU0, -CV, 1, 0)};
        for (int k = 0; k < 4; k++) {
            const Cols cc = cols_even(lc[k].len / 2, 2.9, (int)(lc[k].len / 2.9), 1.2);
            plain(mb, lc[k], 0, lc[k].len, GC, k == 1 ? MC0 : MC1, GC, 17, (MC0 - GC) / 17, cc, BRICK, sh * 0.6);
        }
        flat(mb, CU0, -CV, CU1, CV, GC, scale(TAR, 1.1));
        box(mb, CU0 + 3.0, CU1 - 3.0, -CV + 3.0, CV - 3.0, GC, GC + 1.2, K(0.32, 0.34, 0.35), K(0.26, 0.29, 0.31));
    } else flat(mb, CU0, -CV, CU1, CV, MC1, TAR);
    // ---- the tower ----
    const Wall tn = wall_out(TU0, -TV, TU1, -TV, 0, -1), tsf = wall_out(TU1, TV, TU0, TV, 0, 1);       // north, south (over the wings' attics)
    const Wall tw = wall_out(TU0, TV, TU0, -TV, -1, 0);                                               // west, over the court
    const Wall te = wall_out(TU1, -TV, TU1, TV, 1, 0);                                                // east: Michigan Avenue's face
    const Cols ce = cols_even(TV, 2.45, 8, 1.25), cn = cols_even((TU1 - TU0) / 2, 2.45, 6, 1.25);
    rect(mb, tn, 0, tn.len, MC1, AT1 - 0.4, 0, LIME); rect(mb, tsf, 0, tsf.len, MC1, AT1 - 0.4, 0, LIME);
    punched(mb, tn, 0, tn.len, AT1 - 0.4, 1, TB - AT1 + 0.4, cn, 0.8, 2.7, 0.3, LIME, sh);
    punched(mb, tsf, 0, tsf.len, AT1 - 0.4, 1, TB - AT1 + 0.4, cn, 0.8, 2.7, 0.3, LIME, sh);
    punched(mb, tw, 0, tw.len, MC0, 3, FH, ce, WY0, WY1, 0.3, LIME, sh);
    crown_face(mb, te, ce, 8); crown_face(mb, tn, cn, 6); crown_face(mb, tsf, cn, 6); crown_face(mb, tw, ce, 8);
    for (int k = 0; k < 4; k++) {                                                    // the urns on the corner pedestals
        const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
        urn(mb, XU + su * ((TU1 - TU0) / 2 - 0.8), sv * (TV - 0.8), TA1);
    }
    flat(mb, TU0, -TV, TU1, TV, TA1, TAR);                                           // the ledge round the set-in attic
    // the set-in attic: two storeys, its cornice
    {
        const Wall ka[4] = {wall_out(XU - KU, -KV, XU + KU, -KV, 0, -1), wall_out(XU + KU, -KV, XU + KU, KV, 1, 0), wall_out(XU + KU, KV, XU - KU, KV, 0, 1), wall_out(XU - KU, KV, XU - KU, -KV, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = ka[k]; const bool longf = k % 2 == 1;
            const Cols c = cols_even(w.len / 2, longf ? 2.45 : 2.6, longf ? 6 : 4, 1.1);
            punched(mb, w, 0, w.len, TA1, 2, (TA2 - TA1) / 2, c, 0.8, 2.45, 0.3, LIME, sh * 0.6);
            block(mb, w, -0.4, w.len + 0.4, TA2, TAC, 0, 0.45, LIME_L, true);
            // the pyramid's base: a plain band, set in, with small vents; the floodlights on the ledge before it [ASSUMED]
        }
        flat(mb, XU - KU, -KV, XU + KU, KV, TAC, TAR);
        const Wall yb[4] = {wall_out(XU - YU, -YV, XU + YU, -YV, 0, -1), wall_out(XU + YU, -YV, XU + YU, YV, 1, 0), wall_out(XU + YU, YV, XU - YU, YV, 0, 1), wall_out(XU - YU, YV, XU - YU, -YV, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = yb[k];
            rect(mb, w, 0, w.len, TAC, PY0, 0, flood(PYR), FL);
            if (!CLOSE) continue;
            for (double x = 1.0; x < w.len - 0.6; x += 1.6) rect(mb, w, x - 0.25, x + 0.25, TAC + 0.45, TAC + 0.95, 0.02, K(0.14, 0.13, 0.12));
            for (double x = 0.4; x < w.len - 0.2; x += 0.8) tri(mb, w.W(x - 0.18, PY0, 0.05), w.W(x + 0.18, PY0, 0.05), w.W(x, PY0 + 0.45, 0.05), flood(scale(PYR, 1.05)), w.n, FL);
            // the floodlights: a projector to every few metres on the ledge, turned up at the pyramid
            for (double x = 2.0; x < w.len - 1.5; x += 4.0) {
                double pu, pv; uv_of(w, x, 0.9, pu, pv);
                box(mb, pu - 0.25, pu + 0.25, pv - 0.25, pv + 0.25, TAC, TAC + 0.45, K(0.20, 0.20, 0.19), FLOODLIT ? rgb(0.98, 0.94, 0.82, 150 / 255.0) : K(0.3, 0.3, 0.3));
            }
        }
    }
    pyramid(mb);
    beehive(mb);
}
}   // namespace

void straus_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    straus(mb);
}
