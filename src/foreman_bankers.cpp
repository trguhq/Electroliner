// The American National Bank Building (33 North LaSalle Street, built 1930 as the Foreman State National Bank Building)
// and the Bankers Building (105 West Adams Street, 1927), as they stood in June 1950 (MODEL_FOREMAN, MODEL_BANKERS).
//  - The American National Bank Building (Graham, Anderson, Probst & White, 1928-30; built for the Foreman State National
//    Bank, which failed in 1931; the American National Bank and Trust Company's from 1933, and named for it), 33 N. LaSalle
//    Street at the south-east corner of Washington Street: "rectangular in plan, with its longer facade on LaSalle Street
//    ... a 38-story central tower, flanked by two 22-story sections. The building's five-story base is clad in gray granite
//    and the floors above are of limestone with dark-colored, terra cotta spandrels ... recessed windows and spandrels
//    between uninterrupted piers. The building's main entrance is located on LaSalle Street and is marked with a monumental,
//    four-story entrance surround" (the National Register's nomination of the West Loop-LaSalle Street Historic District,
//    2013). The plan and every height from the lidar surface of 2022 (Illinois State Geological Survey, IL_Cook_DSM_2022)
//    over OpenStreetMap's outline (way 145625873), checked against photographs of 2012-2015 (the nomination; Wikimedia
//    Commons).
//  - The Bankers Building (Burnham Brothers, 1926-27), 105 W. Adams Street at the south-west corner of Clark Street: "41
//    stories overall and is composed of stepped massing. Above the four-story base, the building is H-shaped in plan
//    presenting a deeper U shape to the Clark Street facade and a shallower light court above the seventh floor along the
//    alley. This U extension terminates at the 23rd floor and the center shaft extends another 18 stories creating a
//    dramatic tower. The building's base is of cast stone set on a granite bulkhead. The stone extends to the fifth floor
//    where the building transitions to brick cladding"; its main entrance on Clark Street (the same nomination). 476 ft to
//    the top of the architecture (the Council on Tall Buildings). The plan and every height from the lidar surface over
//    OpenStreetMap's outline (way 73711002), checked against the nomination's photograph 37 and photographs of 2014
//    (Wikimedia Commons) and two postcards of the 1920s-40s (the Newberry Library's no. 314; Curt Teich's no. 136).
// Night: the offices' windows light one by one, the shops and lobbies at dusk. No floodlighting was found for either
// building, and none is drawn. docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the street fronts, the entrances; far off: the masses
int SEED = 1;
int SEQ = 0;                    // numbers the faces for the lit rooms' pattern
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// a flat face, its normal from its diagonals, turned to look along `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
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
// a quad lying level, corners in the plan
void flat(MeshBuilder& mb, double u0, double v0, double u1, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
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
// the four walls of a rectangle of the plan: north (s from the west), east (s from the north), south (s from the west), west
// (s from the north)
struct Walls4 { Wall n, e, s, w; };
Walls4 walls4(double u0, double u1, double v0, double v1) {
    return Walls4{wall_out(u0, v0, u1, v0, 0, -1), wall_out(u1, v0, u1, v1, 1, 0), wall_out(u0, v1, u1, v1, 0, 1), wall_out(u0, v0, u0, v1, -1, 0)};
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
double GT = 1.0;               // the glass's shade (large panes between light piers show a little lighter by day)
Col office(int id, int i, int j, double share) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, (0.82 + 0.36 * t) * GT); c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    return c;
}
// a shop's window: lit from dusk, most of them late into the night
Col shopglass(double h) {
    double f = h * 7.31; f -= m_floor(f);
    return f < 0.22 ? A(K(0.12, 0.12, 0.11), 1.0) : A(K(0.17, 0.155, 0.13), 0.02 + 0.10 * h);
}
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk
const Col TAR = K(0.24, 0.235, 0.22);                  // a tarred roof

// ---- a face of piers and window strips ----
// How a face's windows stand: piers running up unbroken, between each two a strip set back, in it a window to each storey
// and a spandrel between the windows.
struct Style {
    double strip;               // the strip's share of a bay's width (the rest is the pier)
    double rec;                 // how far the strip stands behind the piers' face
    double wy0, wy1;            // a window's sill and head over its floor
    Col pier, span;             // the piers' stone; the spandrels
    double share;               // the share of the rooms lit after dark
    int far;                    // far off: a pane to this many storeys
    double mull;                // a mullion this wide up the strip's middle (a pair of windows to the bay); 0: none
    double sill;                // a sill of the trim's colour this high under each window; 0: none
    Col trim;
};
// n bays from a0 to a1 along a wall (the piers at the two ends of the row are half piers: a corner pier is the caller's)
struct Bays { double a0, a1; int n; };
// Storeys of windows on the wall's face between s0 and s1 (the piers' face d out of the wall's plane), from y0 up nfl storeys
// fh high: the strips of the bays `b` that lie wholly between s0 and s1, the piers between and beside them. In a strip, from
// each floor the spandrel up to the sill, the glass, and over the last head the spandrel to the top (`flush`: the stone
// carried across the strip's head there, flush with the piers: the plain band under a parapet). Far off: the wall and a pane
// over `far` storeys of two strips at a time, so that lit rooms show as blocks.
void strips(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int nfl, double fh, const Bays& b, const Style& st, bool flush = false, double d = 0) {
    if (nfl <= 0 || s1 - s0 < 0.05) return;
    const int id = SEQ++;
    const double y1 = y0 + nfl * fh, bw = (b.a1 - b.a0) / b.n, hw = bw * st.strip / 2;
    if (!CLOSE) {
        rect(mb, w, s0, s1, y0, y1, d, st.pier);
        for (int i = 0; i < b.n; i += 2) {
            const double c0 = b.a0 + (i + 0.5) * bw, c1 = b.a0 + ((i + 1 < b.n ? i + 1 : i) + 0.5) * bw;
            double l = c0 - hw, r = c1 + hw;
            if (c0 + hw > s1 || c1 - hw < s0) continue;
            if (l < s0) l = c1 - hw;
            if (r > s1) r = c0 + hw;
            if (l < s0 || r > s1 || r - l < 0.3) continue;
            for (int j = 0; j < nfl; j += st.far) {
                const int k = j + st.far < nfl ? j + st.far : nfl;
                rect(mb, w, l, r, y0 + j * fh + st.wy0 * 0.6, y0 + k * fh - (fh - st.wy1) * 0.6, d + 0.06, office(id, i, j, st.share));
            }
        }
        return;
    }
    double s = s0;
    const double dr = d - st.rec;
    for (int i = 0; i < b.n; i++) {
        const double c = b.a0 + (i + 0.5) * bw, l = c - hw, r = c + hw;
        if (l < s0 - 1e-6 || r > s1 + 1e-6) continue;
        if (l > s + 1e-6) rect(mb, w, s, l, y0, y1, d, st.pier);                  // the pier before this strip
        s = r;
        const double yt = flush ? y0 + (nfl - 1) * fh + st.wy1 : y1;              // the strip's head
        face(mb, w.W(l, y0, d), w.W(l, yt, d), w.W(l, yt, dr), w.W(l, y0, dr), scale(st.pier, 0.88), w.t);
        face(mb, w.W(r, y0, d), w.W(r, yt, d), w.W(r, yt, dr), w.W(r, y0, dr), scale(st.pier, 0.88), w.t * -1.0);
        face(mb, w.W(l, yt, d), w.W(r, yt, d), w.W(r, yt, dr), w.W(l, yt, dr), scale(st.pier, 0.60), UP * -1.0);
        if (flush) rect(mb, w, l, r, yt, y1, d, st.pier);
        double yb = y0;
        for (int j = 0; j < nfl; j++) {
            const double g0 = y0 + j * fh + st.wy0, g1 = y0 + j * fh + st.wy1;
            if (g0 > yb + 1e-6) rect(mb, w, l, r, yb, g0 - st.sill, dr, st.span);
            if (st.sill > 0) rect(mb, w, l, r, g0 - st.sill, g0, dr + 0.04, st.trim);
            rect(mb, w, l, r, g0, g1, dr - 0.05, office(id, i, j, st.share));
            yb = g1;
        }
        if (st.mull > 0) rect(mb, w, (l + r) / 2 - st.mull / 2, (l + r) / 2 + st.mull / 2, y0, yt, dr + 0.05, st.pier);
        if (!flush && y1 > yb + 1e-6) rect(mb, w, l, r, yb, y1, dr, st.span);
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, y0, y1, d, st.pier);
}
// a parapet on a wall's top: its face carried up from y0 to y1, its coping, its back toward the roof (th thick)
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, Col c, double th = 0.45) {
    rect(mb, w, s0, s1, y0, y1, 0, c);
    face(mb, w.W(s0, y1, 0), w.W(s1, y1, 0), w.W(s1, y1, -th), w.W(s0, y1, -th), scale(c, 1.05), UP);
    if (CLOSE) face(mb, w.W(s0, y0, -th), w.W(s1, y0, -th), w.W(s1, y1, -th), w.W(s0, y1, -th), scale(c, 0.78), w.n * -1.0);
}
// the parapets of a rectangle's four walls
void parapets4(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, double th = 0.45) {
    const Walls4 q = walls4(u0, u1, v0, v1);
    parapet(mb, q.n, 0, q.n.len, y0, y1, c, th); parapet(mb, q.s, 0, q.s.len, y0, y1, c, th);
    parapet(mb, q.e, 0, q.e.len, y0, y1, scale(c, 1.02), th); parapet(mb, q.w, 0, q.w.len, y0, y1, scale(c, 0.94), th);
}
// a row of square windows punched in a plain wall from s0 to s1: about `pitch` apart, ww wide, from wy0 to wy1
void punched_row(MeshBuilder& mb, const Wall& w, double s0, double s1, double wy0, double wy1, double pitch, double ww, Col wallc, double share) {
    const int id = SEQ++; const int n = (int)((s1 - s0) / pitch);
    if (n < 1) return;
    const double bw = (s1 - s0) / n;
    for (int i = 0; i < n; i++) {
        const double c = s0 + (i + 0.5) * bw;
        if (CLOSE) opening(mb, w, c - ww / 2, c + ww / 2, wy0, wy1, 0.25, wallc, office(id, i, 0, share), 0.02);
        else rect(mb, w, c - ww / 2, c + ww / 2, wy0, wy1, 0.06, office(id, i, 0, share));
    }
}
// A column of single windows punched in solid stone, one to a storey: at s (ww wide) from y0 up nfl storeys fh high; the
// wall about them is the caller's (drawn whole behind: the glass stands in a shallow sunk panel on its face). Far off a
// pane to every `far` storeys.
void singles(MeshBuilder& mb, const Wall& w, double s, double ww, double y0, int nfl, double fh, double wy0, double wy1, Col wallc, double share, int far = 4, double d = 0) {
    const int id = SEQ++;
    if (!CLOSE) {
        for (int j = 0; j < nfl; j += far) { const int k = j + far < nfl ? j + far : nfl; rect(mb, w, s - ww / 2, s + ww / 2, y0 + j * fh + wy0 * 0.6, y0 + k * fh - (fh - wy1) * 0.6, d + 0.06, office(id, 0, j, share)); }
        return;
    }
    for (int j = 0; j < nfl; j++) {
        const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
        rect(mb, w, s - ww / 2 - 0.08, s + ww / 2 + 0.08, g0 - 0.12, g1 + 0.08, d + 0.02, scale(wallc, 0.72));       // the reveal's shadow
        rect(mb, w, s - ww / 2, s + ww / 2, g0, g1, d + 0.03, office(id, 0, j, share));
    }
}
// stroke lettering on a wall, centred at (s, y), d out of it, reading left to right as one faces the wall from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d) {
    const V3 r = cross(w.n * -1.0, UP), o = w.W(s, y, d);
    double un = height / 6, Wd = -gap * un, gw;
    for (const char* p = str; *p; p++) { glyph(*p, gw); Wd += (gw + gap) * un; }
    double pen = -Wd / 2;
    for (const char* p = str; *p; p++) {
        const char* g = glyph(*p, gw); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = pen + (g[0] - 'a') / 2.0 * un, gv = -height / 2 + (g[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto Q = [&](double a, double b) { return o + r * a + UP * b; };
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, w.n);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (gw + gap) * un;
    }
}
}   // namespace


// ============================================================================================================================
// The American National Bank (Foreman State National Bank) Building
// ============================================================================================================================
namespace {
// The frame: u east along Washington Street, v south along LaSalle Street (LaSalle Street on the west at u = -AU, Washington
// Street on the north at v = -AV; an alley, Calhoun Place, on the south; the Burnham Building's lot on the east), centred
// on OpenStreetMap's outline, 34.9 by 55.6 m.
// The plan, from the lidar surface of 2022 (which lies about 0.7 m east of the outline; figures to about half a metre):
//  - the base over the whole lot; on the lot's east 6.6 m nothing stands over it (roofs at 17.4 and 24.5 m there);
//  - the main block of 22 storeys, 28.25 m on Washington Street by the lot's whole length on LaSalle Street, its roofs on
//    the two streets at 81.0 m; behind them two storeys more, set back 3.5 to 6 m from LaSalle Street and 6.5 m from
//    Washington Street, to 88.6 m; a light court on the east side over the 10th floor (38.4 m);
//  - the tower over the middle of the LaSalle Street front and a metre behind it, 17.6 m east and west by 25.2 m, 1 m north
//    of the lot's middle: its walls to a ledge at 141.5 m, a top stage set in 1.1 to 1.9 m, to 145.6;
//  - a shoulder against the tower's north face (8.9 by 4.9 m, to 130.5 m) and one against its south face (8 by 3.2 m to
//    134.8, a step 2 m deep to 128).
// Storeys [ESTIMATED]: the base 18.8 m (the sources' five storeys; the lidar's roofs at the lot's east end are 17.4 m),
// then 3.66 m: 17 of them to the main block's roof at 81.0 (the sources' 22 storeys), 33 to the 38th floor's ceiling at
// 139.6 under the ledge.
const double AU = 17.45, AV = 27.8;
const double A_ME = 10.8;                                   // the main block's east wall
const double A_TE = 0.2, A_TN = -13.6, A_TS = 11.6;         // the tower: its east, north and south walls (its west wall 1 m behind the front)
const double A_T2[4] = {-15.3, -1.1, -12.5, 9.7};           // its top stage
const double A_G = 5.2, A_4 = 15.2, A_B = 18.8, A_FH = 3.66;
const double A_W = A_B + 17 * A_FH, A_WP = 82.1, A_24 = 88.6, A_T = A_B + 33 * A_FH, A_TP = 141.5, A_TOP = 145.6;
// Indiana limestone, twenty years in the Loop's smoke [the shade ASSUMED]; gray granite on the base; dark terra cotta
// spandrels; the base's window frames dark bronze; the alley's and the lot line's walls brick [ASSUMED]
const Col ALIME = K(0.61, 0.595, 0.55), ALIME_L = K(0.67, 0.655, 0.61), ATC = K(0.21, 0.185, 0.16), AGRAN = K(0.43, 0.43, 0.435), AGRAN_D = K(0.36, 0.36, 0.37),
          ABRZ = K(0.17, 0.19, 0.17), ABRICK = K(0.56, 0.50, 0.42);
const Style AOFF = {0.56, 0.36, 0.90, 2.75, ALIME, ATC, 0.22, 4, 0, 0, ALIME};
const Style ABRK = {0.42, 0.12, 0.95, 2.70, ABRICK, ABRICK, 0.20, 4, 0, 0, ABRICK};

// A bay of the granite base on a street front, from s0 to s1: the ground storey's window, the tall opening of the 2nd to
// 4th floors between fluted piers (bronze frames, dark spandrels), the 5th floor's square windows
void a_base_bay(MeshBuilder& mb, const Wall& w, double s0, double s1, int id, int b) {
    const double pw = 0.85, a = s0 + pw, c = s1 - pw, m = (a + c) / 2;
    rect(mb, w, s0, a, FY, A_4, 0, AGRAN); rect(mb, w, c, s1, FY, A_4, 0, AGRAN);
    if (CLOSE) for (int e = 0; e < 2; e++) for (int q = 1; q < 4; q++) { const double x = (e ? c : s0) + pw * q / 4; rect(mb, w, x - 0.04, x + 0.04, A_G + 0.3, A_4 - 0.5, 0.012, AGRAN_D); }
    rect(mb, w, a, c, FY, 0.9, 0, AGRAN_D); rect(mb, w, a, c, 4.3, A_G + 0.3, 0, AGRAN);
    opening(mb, w, a, c, 0.9, 4.3, 0.3, AGRAN, shopglass(hash2(id * 37 + b, SEED + 11)));
    opening(mb, w, a, c, A_G + 0.3, A_4 - 0.4, 0.5, AGRAN, ABRZ);
    rect(mb, w, a, c, A_4 - 0.4, A_4, 0, AGRAN);
    for (int k = 0; k < 3; k++) {
        const double y0 = A_G + 0.3 + k * (A_4 - A_G - 0.7) / 3, y1 = y0 + (A_4 - A_G - 0.7) / 3;
        rect(mb, w, a + 0.12, c - 0.12, y0 + (k ? 0.85 : 0.15), y1 - 0.12, -0.47, office(id, b, k, 0.35));
    }
    if (CLOSE) for (int e = -1; e <= 1; e += 2) rect(mb, w, m + e * (c - a) / 6 - 0.05, m + e * (c - a) / 6 + 0.05, A_G + 0.3, A_4 - 0.4, -0.45, scale(ABRZ, 1.5));
    rect(mb, w, s0, s1, A_4, A_B, 0, AGRAN);
    for (int e = -1; e <= 1; e += 2) {
        const double x = m + e * (c - a) / 4;
        if (CLOSE) opening(mb, w, x - 0.65, x + 0.65, A_4 + 0.9, A_4 + 2.8, 0.28, AGRAN, office(id, b, 3 + (e > 0), 0.3), 0.01);
        else rect(mb, w, x - 0.65, x + 0.65, A_4 + 0.9, A_4 + 2.8, 0.05, office(id, b, 3 + (e > 0), 0.3));
    }
}
// a column of single windows in solid stone with a small carved panel under each (the photograph of 2015)
void a_singles(MeshBuilder& mb, const Wall& w, double s, double y0, int nfl, double d = 0) {
    singles(mb, w, s, 1.15, y0, nfl, A_FH, 0.95, 2.6, ALIME, 0.2, 4, d);
}
void foreman(MeshBuilder& mb) {
    SEQ = 0;
    const Wall ww = wall_out(-AU, -AV, -AU, AV, -1, 0);        // LaSalle Street (west), s from the north
    const Wall wn = wall_out(-AU, -AV, AU, -AV, 0, -1);        // Washington Street (north), s from the west
    const Wall ws = wall_out(-AU, AV, AU, AV, 0, 1);           // the alley (south), s from the west
    const double D = 2 * AV, LN = A_ME + AU, t0 = A_TN + AV, t1 = A_TS + AV;      // (the tower along the LaSalle Street wall)
    // ---- the base: five storeys, gray granite ----
    {
        int id = SEQ++;
        // LaSalle Street: three bays to the north wing, four to the south, and under the tower two bays either side of the
        // entrance: an opening four storeys high in a carved granite surround, a bronze grille over the doors
        for (int b = 0; b < 3; b++) a_base_bay(mb, ww, b * t0 / 3, (b + 1) * t0 / 3, id, b);
        for (int b = 0; b < 4; b++) a_base_bay(mb, ww, t1 + b * (D - t1) / 4, t1 + (b + 1) * (D - t1) / 4, id, 3 + b);
        const double ew = 7.4, e0 = (t0 + t1) / 2 - ew / 2, e1 = e0 + ew, top = A_4 - 0.2, sb = (e0 - 0.8 - t0) / 2;
        for (int b = 0; b < 2; b++) { a_base_bay(mb, ww, t0 + b * sb, t0 + (b + 1) * sb, id, 7 + b); a_base_bay(mb, ww, e1 + 0.8 + b * sb, e1 + 0.8 + (b + 1) * sb, id, 9 + b); }
        rect(mb, ww, e0 - 0.8, e0, FY, A_B, 0, AGRAN); rect(mb, ww, e1, e1 + 0.8, FY, A_B, 0, AGRAN); rect(mb, ww, e0, e1, top, A_B, 0, AGRAN);
        opening(mb, ww, e0, e1, FY, top, 1.2, ALIME_L, A(K(0.15, 0.14, 0.12), 0.02));
        if (CLOSE) {
            block(mb, ww, e0, e1, 3.2, 9.6, -1.2, -0.85, scale(ABRZ, 1.3), true);                       // the grille
            for (double x = e0 + 0.3; x < e1 - 0.15; x += 0.42) rect(mb, ww, x - 0.035, x + 0.035, 3.3, 9.5, -0.83, scale(ABRZ, 2.2));
            for (int k = 0; k < 4; k++) rect(mb, ww, e0, e1, 3.9 + k * 1.5, 4.0 + k * 1.5, -0.83, scale(ABRZ, 2.2));
            for (int k = 0; k < 4; k++) { const double x = e0 + (k + 0.5) * ew / 4; rect(mb, ww, x - 0.72, x + 0.72, 0, 3.1, -1.15, A(K(0.17, 0.16, 0.14), 0.02)); rect(mb, ww, x - 0.03, x + 0.03, 0, 3.1, -1.12, scale(ABRZ, 1.6)); }
            for (int k = 1; k < 4; k++) rect(mb, ww, e0 + k * ew / 4 - 0.05, e0 + k * ew / 4 + 0.05, 9.6, top, -1.15, scale(ABRZ, 1.6));
            block(mb, ww, e0 - 0.45, e0, 0, top, 0, 0.14, ALIME_L, false); block(mb, ww, e1, e1 + 0.45, 0, top, 0, 0.14, ALIME_L, false);
            block(mb, ww, e0 - 0.45, e1 + 0.45, top, top + 0.6, 0, 0.14, ALIME_L, true);
        }
        id = SEQ++;
        for (int b = 0; b < 6; b++) a_base_bay(mb, wn, b * LN / 6, (b + 1) * LN / 6, id, b);          // Washington Street: six bays, then the low east end
        a_base_bay(mb, wn, LN, 2 * AU, id, 6);
        for (int k = 0; k < 2; k++) { const Wall& w = k ? wn : ww; block(mb, w, -0.12, w.len + 0.12, A_B - 0.3, A_B + 0.3, 0, 0.14, AGRAN, CLOSE); }
        // the alley, and the base's east end (the lidar: its roof 17.4 m at the north, 24.5 m behind) [their walls ASSUMED brick]
        rect(mb, ws, 0, 3.0, FY, A_B, 0, AGRAN); rect(mb, ws, 3.0, 2 * AU, FY, A_B, 0, ABRICK);
        const Wall we = wall_out(AU, -AV, AU, AV, 1, 0);
        rect(mb, we, 0, D, FY, 17.4, 0, ABRICK); rect(mb, we, 6.6, D, 17.4, 24.5, 0, ABRICK);
        const Wall wl = wall_out(A_ME, -AV + 6.6, AU, -AV + 6.6, 0, -1); rect(mb, wl, 0, wl.len, 17.4, 24.5, 0, ABRICK);
        rect(mb, ws, LN, 2 * AU, A_B, 24.5, 0, ABRICK);
        flat(mb, A_ME, -AV, AU, -AV + 6.6, 17.4, TAR); flat(mb, A_ME, -AV + 6.6, AU, AV, 24.5, TAR);
    }
    // ---- the main block: 22 storeys ----
    {
        // LaSalle Street: the north wing's five strips, the tower's face (two columns of single windows in solid stone at either
        // end, six strips between), the south wing's six
        strips(mb, ww, 0, t0, A_B, 17, A_FH, Bays{0.9, t0 - 0.3, 5}, AOFF, true);
        strips(mb, ww, t1, D, A_B, 17, A_FH, Bays{t1 + 0.3, D - 0.9, 6}, AOFF, true);
        strips(mb, ww, t0, t1, A_B, 17, A_FH, Bays{t0 + 5.0, t1 - 5.0, 6}, AOFF);
        for (int k = 0; k < 4; k++) a_singles(mb, ww, k == 0 ? t0 + 1.45 : k == 1 ? t0 + 3.6 : k == 2 ? t1 - 3.6 : t1 - 1.45, A_B, 17);
        parapet(mb, ww, 0, t0, A_W, A_WP, ALIME); parapet(mb, ww, t1, D, A_W, A_WP, ALIME);
        if (CLOSE) for (int e = 0; e < 2; e++) {                                   // the wings' crowns: a carved band under the parapet
            const double a = e ? t1 : 0, b = e ? D : t0;
            block(mb, ww, a, b, A_W - 0.5, A_W + 0.15, 0, 0.1, ALIME_L, true);
        }
        // Washington Street: ten strips
        strips(mb, wn, 0, LN, A_B, 17, A_FH, Bays{1.1, LN - 1.1, 10}, AOFF, true);
        parapet(mb, wn, 0, LN, A_W, A_WP, ALIME);
        if (CLOSE) block(mb, wn, 0, LN, A_W - 0.5, A_W + 0.15, 0, 0.1, ALIME_L, true);
        // the alley's side and the east side (over the base's east end), the light court over the 10th floor
        rect(mb, ws, 0, 3.0, A_B, A_WP, 0, ALIME);
        strips(mb, ws, 3.0, LN, A_B, 19, A_FH, Bays{3.0, LN - 0.6, 9}, ABRK); parapet(mb, ws, 3.0, LN, A_B + 19 * A_FH, A_24 + 0.6, ABRICK);
        const Wall we = wall_out(A_ME, -AV, A_ME, AV, 1, 0);
        const double c0 = -8.5 + AV, c1 = 5.0 + AV, CY = A_B + 5 * A_FH + 1.3;       // (the court: 38.4 m)
        strips(mb, we, 0, c0, 24.5, 17, (A_24 - 24.5) / 17, Bays{0.8, c0 - 0.6, 6}, ABRK); strips(mb, we, c1, D, 24.5, 17, (A_24 - 24.5) / 17, Bays{c1 + 0.6, D - 0.8, 7}, ABRK);
        rect(mb, we, 0, 6.6, 17.4, 24.5, 0, ABRICK); rect(mb, we, c0, c1, 24.5, CY, 0, ABRICK);
        parapet(mb, we, 0, c0, A_24, A_24 + 0.6, ABRICK); parapet(mb, we, c1, D, A_24, A_24 + 0.6, ABRICK);
        strips(mb, wall_out(4.8, -8.5, A_ME, -8.5, 0, 1), 0, A_ME - 4.8, CY, 12, (84.9 - CY) / 12, Bays{0.4, A_ME - 4.8 - 0.4, 2}, ABRK);
        strips(mb, wall_out(4.8, 5.0, A_ME, 5.0, 0, -1), 0, A_ME - 4.8, CY, 12, (84.9 - CY) / 12, Bays{0.4, A_ME - 4.8 - 0.4, 2}, ABRK);
        strips(mb, wall_out(4.8, -8.5, 4.8, 5.0, 1, 0), 0, 13.5, CY, 12, (84.9 - CY) / 12, Bays{0.5, 13.0, 4}, ABRK);
        flat(mb, 4.8, -8.5, A_ME, 5.0, CY, TAR);
        // the roofs at 81.0 m on the two streets, and the two storeys set back behind them (the lidar: 88.6 and, round the
        // court, 84.9 m) [their walls ASSUMED limestone toward the streets, brick behind]
        const double sw = 6.0, sn = 6.5;                                           // (their set-back from LaSalle and Washington Streets)
        flat(mb, -AU, -AV, A_ME, -AV + sn, A_W, TAR); flat(mb, -AU, -AV + sn, -AU + 3.5, A_TN, A_W, TAR); flat(mb, -AU, A_TS, -AU + sw, AV, A_W, TAR);
        const Wall u1 = wall_out(-4.7, -AV + sn, A_ME, -AV + sn, 0, -1), u2 = wall_out(-AU + sw, A_TS + 5.2, -AU + sw, AV, -1, 0);
        rect(mb, u1, 0, u1.len, A_W, A_24 + 0.6, 0, ALIME); punched_row(mb, u1, 0.8, u1.len - 0.8, A_W + 1.0, A_W + 2.7, 2.6, 1.2, ALIME, 0.15); punched_row(mb, u1, 0.8, u1.len - 0.8, A_W + A_FH + 1.0, A_W + A_FH + 2.7, 2.6, 1.2, ALIME, 0.15);
        rect(mb, u2, 0, u2.len, A_W, A_24 + 0.6, 0, ALIME); punched_row(mb, u2, 0.8, u2.len - 0.8, A_W + 1.0, A_W + 2.7, 2.6, 1.2, ALIME, 0.15); punched_row(mb, u2, 0.8, u2.len - 0.8, A_W + A_FH + 1.0, A_W + A_FH + 2.7, 2.6, 1.2, ALIME, 0.15);
        const Wall u4 = wall_out(-4.7, -AV + sn, -4.7, A_TN - 4.9, -1, 0); rect(mb, u4, 0, u4.len, A_W, A_24 + 0.6, 0, ALIME);
        const Wall u6 = wall_out(-AU + sw, A_TS + 5.2, -4.2, A_TS + 5.2, 0, -1); rect(mb, u6, 0, u6.len, A_W, A_24 + 0.6, 0, ALIME);
        flat(mb, -AU + 3.5, -AV + sn, -4.7, A_TN, A_W, TAR);                        // (the roof west of the north shoulder)
        flat(mb, -4.7, -AV + sn, A_ME, A_TN + 1.1, A_24, TAR); flat(mb, A_TE, A_TN + 1.1, A_ME, 6.2, 84.9, TAR);
        flat(mb, A_TE, 6.2, A_ME, A_TS + 5.2, A_24, TAR); flat(mb, -AU + sw, A_TS + 5.2, A_ME, AV, A_24, TAR);
        flat(mb, -AU + sw, A_TS, -12.2, A_TS + 5.2, A_W, TAR); flat(mb, -4.2, A_TS, A_TE, A_TS + 5.2, A_24, TAR);
        const Wall u7 = wall_out(A_TE, 6.2, A_ME, 6.2, 0, -1); rect(mb, u7, 0, u7.len, 84.9, A_24, 0, ABRICK);
        const Wall u8 = wall_out(A_TE, A_TN + 1.1, A_ME, A_TN + 1.1, 0, 1); rect(mb, u8, 0, u8.len, 84.9, A_24, 0, ABRICK);
    }
    // ---- the tower: over the main block, a metre behind the LaSalle Street front ----
    {
        const double tw = -AU + 1.0, TL = A_TS - A_TN, TW = A_TE - tw;
        const Walls4 q = walls4(tw, A_TE, A_TN, A_TS);
        const int nt = 16;                                                         // (the 23rd to the 38th floors)
        strips(mb, q.w, 0, TL, A_W, nt, A_FH, Bays{5.0, TL - 5.0, 6}, AOFF, true);
        strips(mb, q.e, 0, TL, A_24, nt - 2, A_FH, Bays{5.0, TL - 5.0, 6}, AOFF, true); rect(mb, q.e, 0, TL, A_W, A_24, 0, ALIME);
        for (int k = 0; k < 4; k++) {
            const double x = k == 0 ? 1.45 : k == 1 ? 3.6 : k == 2 ? TL - 3.6 : TL - 1.45;
            a_singles(mb, q.w, x, A_W, nt); a_singles(mb, q.e, x, A_24, nt - 2);
        }
        for (int k = 0; k < 2; k++) {                                              // its north and south faces: four strips between solid bays
            const Wall& w = k ? q.s : q.n;
            strips(mb, w, 0, TW, A_W, nt, A_FH, Bays{TW / 2 - 5.2, TW / 2 + 5.2, 4}, AOFF, true);
            a_singles(mb, w, 1.6, A_W, nt); a_singles(mb, w, TW - 1.6, A_W, nt);
        }
        flat(mb, -AU, A_TN, tw, A_TS, A_W, TAR);                                   // the ledge on LaSalle Street
        if (CLOSE) parapet(mb, ww, A_TN + AV, A_TS + AV, A_W, A_W + 0.9, ALIME);
        const Wall* f4[4] = {&q.n, &q.e, &q.s, &q.w};
        for (int k = 0; k < 4; k++) parapet(mb, *f4[k], 0, f4[k]->len, A_T, A_TP + 0.9, scale(ALIME, k == 3 ? 0.94 : 1.0));
        flat(mb, tw, A_TN, A_TE, A_TS, A_TP, TAR);
        // the top stage (the lidar: set in 1.1 to 1.9 m, 145.6 m): tall narrow openings on its long faces (the photograph
        // of 2015) [their form ESTIMATED]
        const Walls4 t = walls4(A_T2[0], A_T2[1], A_T2[2], A_T2[3]);
        const Wall* g4[4] = {&t.n, &t.e, &t.s, &t.w};
        for (int k = 0; k < 4; k++) {
            const Wall& w = *g4[k];
            rect(mb, w, 0, w.len, A_TP, A_TOP + 0.7, 0, scale(ALIME, k == 3 ? 0.94 : 1.0));
            if (k % 2) for (int i = 0; i < 6; i++) { const double x = w.len / 2 + (i - 2.5) * 2.5; rect(mb, w, x - 0.55, x + 0.55, A_TP + 0.9, A_TOP - 0.5, 0.03, K(0.13, 0.13, 0.13)); }
            face(mb, w.W(0, A_TOP + 0.7, 0), w.W(w.len, A_TOP + 0.7, 0), w.W(w.len, A_TOP + 0.7, -0.4), w.W(0, A_TOP + 0.7, -0.4), ALIME_L, UP);
        }
        flat(mb, A_T2[0], A_T2[2], A_T2[1], A_T2[3], A_TOP, TAR);
        // the shoulders against its north and south faces
        const double n0[4] = {-13.1, -4.2, A_TN - 4.9, A_TN}, s0[4] = {-12.2, -4.2, A_TS, A_TS + 3.2}, s1[4] = {-12.2, -4.2, A_TS + 3.2, A_TS + 5.2};
        const double* sh[3] = {n0, s0, s1}; const double top[3] = {130.5, 134.8, 128.0};
        for (int k = 0; k < 3; k++) {
            const double* r = sh[k]; const Walls4 b = walls4(r[0], r[1], r[2], r[3]);
            const int nf = (int)((top[k] - 1.0 - A_24) / A_FH);
            const Wall& out = k ? b.s : b.n;
            strips(mb, out, 0, out.len, A_24, nf, A_FH, Bays{0.9, out.len - 0.9, 3}, AOFF, true); rect(mb, out, 0, out.len, A_24 + nf * A_FH, top[k], 0, ALIME); rect(mb, out, 0, out.len, A_W, A_24, 0, ALIME);
            rect(mb, b.w, 0, b.w.len, A_W, top[k], 0, scale(ALIME, 0.94)); rect(mb, b.e, 0, b.e.len, A_W, top[k], 0, ALIME);
            if (b.w.len > 2.5) { a_singles(mb, b.w, b.w.len / 2, A_24, nf); a_singles(mb, b.e, b.e.len / 2, A_24, nf); }
            flat(mb, r[0], r[2], r[1], r[3], top[k] - 0.6, TAR);
        }
    }
}
}   // namespace

// ============================================================================================================================
// The Bankers Building
// ============================================================================================================================
namespace {
// The frame: u east along Adams Street, v south along Clark Street (Adams Street on the north at v = -BV, Clark Street on the
// east at u = BU, Quincy Street on the south; an alley on the west between it and the Rookery), centred on OpenStreetMap's
// outline, 37.85 by 54.65 m.
// The plan, from the lidar surface of 2022 (which lies about 0.7 m east of the outline; figures to about half a metre):
//  - the base of four storeys over the whole lot, 16.5 m;
//  - an H of 23 storeys over it: a block along Adams Street and one along Quincy Street, each the lot's whole width
//    and about 17 m deep, joined by the middle range; between them on Clark Street a court 20.9 m wide and 12 m deep over
//    the base, and on the alley a court 5.7 m deep over the 7th floor (26.6 m);
//  - the tower over the middle range: its shaft 13.9 m east and west by 39.2 m, its two ends stopping at 124.5 m (the
//    36th floor) with a penthouse 6 m wide on each to 128.0; its middle part, 10.2 by 21.4 m, to its roof at 141.5 (the
//    41st floor).
// Storeys of 3.363 m over the base (19 of them to the 23rd floor's roof at 80.4 m, 32 to 124.1, 37 to 140.9: the lidar's
// levels within 0.6 m, so the storey is ESTIMATED from them and the storey counts are the sources' 23 and 41).
const double BU = 18.925, BV = 27.325;
const double B_CN = -10.7, B_CS = 10.2;                     // the courts' north and south sides
const double B_TW = -7.0, B_TE = 6.9, B_TV = 19.6;          // the tower's shaft
const double B_SW = -13.2;                                  // the middle range's west face (the alley court's back)
const double B_T2[4] = {-6.2, 4.0, -10.6, 10.8};            // the tower's middle part over the 36th floor
const double B_G = 5.0, B_B = 16.5, B_FH = 3.363, B_5 = B_B + B_FH;
const double B_W = B_B + 19 * B_FH, B_WP = 82.0, B_7 = B_B + 3 * B_FH, B_SP = B_W + B_FH, B_E = 124.5, B_EP = 126.0, B_R = 141.5, B_RP = 143.3, B_FIN = 145.1;
// Buff brick, twenty-three years in the Loop's smoke (photographs of 2014 show it nearly black, buff where it has been
// patched) [the shade for 1950 ASSUMED]; cream terra cotta and cast stone, sooted; a granite bulkhead
const Col BBRICK = K(0.49, 0.43, 0.345), BBRICK_D = K(0.40, 0.355, 0.29), BTC = K(0.57, 0.52, 0.43), BSTONE = K(0.61, 0.585, 0.52), BGRAN = K(0.22, 0.22, 0.225),
          BBRZ = K(0.24, 0.20, 0.14);
const Style BPAIR = {0.64, 0.22, 0.85, 2.55, BBRICK, BBRICK_D, 0.22, 4, 0.34, 0.22, BTC};      // the wings: a pair of windows to the bay
const Style BONE = {0.54, 0.18, 0.85, 2.55, BBRICK, BBRICK_D, 0.22, 4, 0, 0.22, BTC};          // the tower: single windows in columns
const Style BSTN = {0.62, 0.30, 0.90, 3.00, BSTONE, BBRZ, 0.30, 3, 0.30, 0, BSTONE};           // the base's 2nd to 4th floors in cast stone
const Style BALY = {0.44, 0.12, 0.90, 2.50, BBRICK_D, BBRICK_D, 0.20, 4, 0, 0, BBRICK_D};      // the alley and its court: plain

// The base of a street front from s0 to s1 in nb bays: the granite bulkhead and the shops' windows, the 2nd to 4th floors
// in cast stone (a pair of windows to the bay), the cornice over the fourth floor
void b_base(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb) {
    const int id = SEQ++;
    const double bw = (s1 - s0) / nb;
    for (int b = 0; b < nb; b++) {
        const double a = s0 + b * bw + 0.7, c = s0 + (b + 1) * bw - 0.7;
        rect(mb, w, s0 + b * bw, a, FY, B_G, 0, BSTONE); rect(mb, w, c, s0 + (b + 1) * bw, FY, B_G, 0, BSTONE);
        rect(mb, w, a, c, FY, 0.7, 0, BGRAN); rect(mb, w, a, c, 4.2, B_G, 0, BSTONE);
        opening(mb, w, a, c, 0.7, 4.2, 0.3, BSTONE, shopglass(hash2(id * 37 + b, SEED + 11)));
    }
    strips(mb, w, s0, s1, B_G, 3, (B_B - B_G) / 3, Bays{s0, s1, nb}, BSTN, true);
    block(mb, w, s0 - 0.1, s1 + 0.1, B_B - 0.35, B_B + 0.3, 0, 0.22, BTC, CLOSE);
}
// The crown of a wall from s0 to s1 at y: the terra cotta band under it, the parapet to yp, and (the two postcards) a
// finial over every `step` metres and at the ends, to yf [the finials' form ESTIMATED; standing in 1950 ASSUMED]
void b_crown(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double yp, double yf, double step) {
    rect(mb, w, s0, s1, y - 0.75, y, 0.03, BTC);
    parapet(mb, w, s0, s1, y, yp, BTC);
    if (yf <= yp) return;
    const int n = (int)((s1 - s0) / step + 0.5);
    for (int i = 0; i <= n; i++) {
        const double x = s0 + (s1 - s0) * i / (n > 0 ? n : 1), hw = i == 0 || i == n ? 0.55 : 0.32;
        block(mb, w, m_max(x - hw, s0), m_min(x + hw, s1), yp, yf - (CLOSE ? 0.5 : 0), -0.45, 0.06, BTC, false);
        if (CLOSE) block(mb, w, m_max(x - hw * 0.5, s0), m_min(x + hw * 0.5, s1), yf - 0.5, yf, -0.35, 0.0, BTC, false);
    }
}
void bankers(MeshBuilder& mb) {
    SEQ = 0;
    const Wall we = wall_out(BU, -BV, BU, BV, 1, 0);           // Clark Street (east), s from the north
    const Wall wn = wall_out(-BU, -BV, BU, -BV, 0, -1);        // Adams Street (north), s from the west
    const Wall wa = wall_out(-BU, -BV, -BU, BV, -1, 0);        // the alley (west), s from the north
    const Wall ws = wall_out(-BU, BV, BU, BV, 0, 1);           // Quincy Street (south), s from the west
    const double D = 2 * BV, L = 2 * BU, c0 = B_CN + BV, c1 = B_CS + BV;
    // ---- the two streets: the base, the 5th floor in stone, eighteen storeys of brick, the crown ----
    // Clark Street: the north and south blocks' ends, three bays of paired windows each; between them the court's base
    for (int e = 0; e < 2; e++) {
        const double a = e ? c1 : 0, b = e ? D : c0;
        b_base(mb, we, a, b, 3);
        strips(mb, we, a, b, B_B, 1, B_FH, Bays{a + 0.5, b - 0.5, 3}, BSTN, true);
        block(mb, we, a, b, B_5 - 0.3, B_5, 0, 0.12, BSTONE, CLOSE);                 // the fifth floor's cornice line (the nomination)
        strips(mb, we, a, b, B_5, 18, B_FH, Bays{a + 0.5, b - 0.5, 3}, BPAIR, true);
        b_crown(mb, we, a, b, B_W, B_WP, B_WP + 1.3, 5.5);
    }
    {
        // the court's base: four storeys in cast stone, the main entrance in its middle (the photograph of 2013 looking up
        // from the door: a doorway in a surround of black granite, a panel of the same over it which carries the name and
        // MCMXXVII, the 2nd to 4th floors' windows over that) [the name on it in 1950 not found: the panel drawn bare]
        const double m = (c0 + c1) / 2, ew = 5.6, e0 = m - ew / 2, e1 = m + ew / 2;
        b_base(mb, we, c0, e0 - 1.2, 1); b_base(mb, we, e1 + 1.2, c1, 1);
        rect(mb, we, e0 - 1.2, e0, FY, B_B, 0, BSTONE); rect(mb, we, e1, e1 + 1.2, FY, B_B, 0, BSTONE);
        opening(mb, we, e0, e1, FY, 4.3, 1.0, BGRAN, A(K(0.15, 0.14, 0.12), 0.02));
        rect(mb, we, e0, e1, 4.3, 6.1, 0, BGRAN);
        strips(mb, we, e0, e1, 6.1, 3, (B_B - 6.1) / 3, Bays{e0, e1, 1}, BSTN, true);
        if (CLOSE) {
            block(mb, we, e0 - 0.5, e0, 0, 6.1, 0, 0.25, BGRAN, false); block(mb, we, e1, e1 + 0.5, 0, 6.1, 0, 0.25, BGRAN, false);
            block(mb, we, e0 - 0.5, e1 + 0.5, 6.1, 6.5, 0, 0.3, BSTONE, true);
            for (int k = 0; k < 3; k++) { const double x = e0 + (k + 0.5) * ew / 3; rect(mb, we, x - 0.75, x + 0.75, 0, 2.9, -0.95, A(K(0.17, 0.16, 0.14), 0.02)); rect(mb, we, x - 0.03, x + 0.03, 0, 2.9, -0.92, BBRZ); }
            block(mb, we, e0, e1, 2.9, 3.2, -1.0, -0.8, BBRZ, true);
            for (int e = -1; e <= 1; e += 2) { const double x = e < 0 ? e0 - 0.85 : e1 + 0.85; block(mb, we, x - 0.16, x + 0.16, 2.7, 3.6, 0, 0.3, BBRZ, true); rect(mb, we, x - 0.1, x + 0.1, 2.8, 3.5, 0.31, LAMPW); }
        }
        parapet(mb, we, c0, c1, B_B, B_B + 1.0, BSTONE);
        // 'the pediment above the fourth floor where the deep light court begins' (the nomination) [its size ESTIMATED]
        tri(mb, we.W(m - 5.5, B_B + 1.0, 0), we.W(m + 5.5, B_B + 1.0, 0), we.W(m, B_B + 2.6, 0), BSTONE, we.n);
        if (CLOSE) {
            tri(mb, we.W(m + 5.5, B_B + 1.0, -0.45), we.W(m - 5.5, B_B + 1.0, -0.45), we.W(m, B_B + 2.6, -0.45), scale(BSTONE, 0.78), we.n * -1.0);
            for (int e = -1; e <= 1; e += 2)
                face(mb, we.W(m + e * 5.5, B_B + 1.0, 0), we.W(m, B_B + 2.6, 0), we.W(m, B_B + 2.6, -0.45), we.W(m + e * 5.5, B_B + 1.0, -0.45), scale(BSTONE, 1.05), UP);
        }
        flat(mb, B_TE, B_CN, BU, B_CS, B_B, TAR);
    }
    // Adams Street and Quincy Street: seven bays each [the count ESTIMATED from the postcard; Quincy Street's front, seen
    // only edge on in the photographs, ASSUMED like Adams Street's]
    for (int e = 0; e < 2; e++) {
        const Wall& w = e ? ws : wn;
        b_base(mb, w, 0, L, 7);
        strips(mb, w, 0, L, B_B, 1, B_FH, Bays{0.5, L - 0.5, 7}, BSTN, true);
        block(mb, w, 0, L, B_5 - 0.3, B_5, 0, 0.12, BSTONE, CLOSE);
        strips(mb, w, 0, L, B_5, 18, B_FH, Bays{0.5, L - 0.5, 7}, BPAIR, true);
        b_crown(mb, w, 0, L, B_W, B_WP, B_WP + 1.3, 5.3);
    }
    // ---- the alley: darker common brick, single windows [ASSUMED]; its court over the 7th floor ----
    rect(mb, wa, 0, D, FY, B_B, 0, BBRICK_D);
    strips(mb, wa, 0, c0, B_B, 19, B_FH, Bays{0.8, c0 - 0.8, 6}, BALY); strips(mb, wa, c1, D, B_B, 19, B_FH, Bays{c1 + 0.8, D - 0.8, 6}, BALY);
    strips(mb, wa, c0, c1, B_B, 3, B_FH, Bays{c0 + 0.4, c1 - 0.4, 7}, BALY);
    parapet(mb, wa, 0, c0, B_W, B_WP - 0.6, BBRICK_D); parapet(mb, wa, c1, D, B_W, B_WP - 0.6, BBRICK_D); parapet(mb, wa, c0, c1, B_7, B_7 + 0.9, BBRICK_D);
    // ---- the courts' sides ----
    for (int e = 0; e < 2; e++) {
        const double v = e ? B_CS : B_CN;
        const Wall ce = wall_out(B_TE, v, BU, v, 0, e ? -1 : 1);                   // the Clark Street court: the blocks' sides
        strips(mb, ce, 0, ce.len, B_B, 19, B_FH, Bays{0.6, ce.len - 0.6, 4}, BONE, true);
        b_crown(mb, ce, 0, ce.len, B_W, B_WP, B_WP, 5.0);
        const Wall cw = wall_out(-BU, v, B_SW, v, 0, e ? -1 : 1);                  // the alley's court
        strips(mb, cw, 0, cw.len, B_7, 16, B_FH, Bays{0.4, cw.len - 0.4, 2}, BALY); parapet(mb, cw, 0, cw.len, B_W, B_WP - 0.6, BBRICK_D);
    }
    {
        const Wall sp = wall_out(B_SW, B_CN, B_SW, B_CS, -1, 0);                   // the middle range's side to the alley's court
        strips(mb, sp, 0, sp.len, B_7, 17, B_FH, Bays{0.5, sp.len - 0.5, 7}, BALY); parapet(mb, sp, 0, sp.len, B_SP, B_SP + 0.9, BBRICK_D);
        flat(mb, -BU, B_CN, B_SW, B_CS, B_7, TAR);
        box(mb, -17.4, -13.6, -4.5, 3.0, B_7, 30.0, BBRICK_D, TAR);                // (a small house on the court's floor: the lidar)
    }
    // ---- the roofs at the 23rd floor, the middle range's (a storey higher), the penthouses (the lidar: 84 to 87 m) ----
    flat(mb, -BU, -BV, BU, B_CN, B_W, TAR); flat(mb, -BU, B_CS, BU, BV, B_W, TAR);
    flat(mb, B_SW, B_CN, B_TW, B_CS, B_SP, TAR);
    box(mb, -17.0, -11.0, -26.3, -21.0, B_W, 85.3, BBRICK_D, TAR); box(mb, -17.0, -10.5, 19.5, 26.3, B_W, 86.6, BBRICK_D, TAR); box(mb, 7.6, 12.6, 19.5, 26.0, B_W, 84.8, BBRICK_D, TAR);
    // ---- the tower ----
    {
        const Walls4 q = walls4(B_TW, B_TE, -B_TV, B_TV);
        const double TL = 2 * B_TV, TWD = B_TE - B_TW, k0 = B_CN + B_TV, k1 = B_CS + B_TV;
        const Bays long14 = {0.7, TL - 0.7, 14}, short5 = {0.5, TWD - 0.5, 5};
        // its east face in the Clark Street court from the base's roof, then the whole shaft over the 23rd floor: fourteen
        // columns of single windows on its long faces (three to each end and eight between: the photograph of 2014), five on
        // its ends
        strips(mb, q.e, k0, k1, B_B, 19, B_FH, long14, BONE);
        const int ne = 13;                                                          // (the 24th to the 36th floors)
        strips(mb, q.e, 0, TL, B_W, ne, B_FH, long14, BONE, true); strips(mb, q.w, 0, TL, B_SP, ne - 1, B_FH, long14, BONE, true);
        rect(mb, q.w, 0, TL, B_W, B_SP, 0, BBRICK);
        strips(mb, q.n, 0, TWD, B_W, ne, B_FH, short5, BONE, true); strips(mb, q.s, 0, TWD, B_W, ne, B_FH, short5, BONE, true);
        const double ye = B_W + ne * B_FH;
        // the crown at the 36th floor on all four faces (on the long faces it runs on in front of the middle part: the
        // photograph of 2014 shows the piers' caps there), the two ends' roofs, the penthouse on each
        b_crown(mb, q.e, 0, TL, ye, B_EP, B_EP + 1.2, 2.7); b_crown(mb, q.w, 0, TL, ye, B_EP, B_EP + 1.2, 2.7);
        b_crown(mb, q.n, 0, TWD, ye, B_EP, B_EP + 1.2, 2.7); b_crown(mb, q.s, 0, TWD, ye, B_EP, B_EP + 1.2, 2.7);
        for (int e = 0; e < 2; e++) {
            flat(mb, B_TW, e ? B_T2[3] : -B_TV, B_TE, e ? B_TV : B_T2[2], B_E, TAR);
            box(mb, -3.2, 2.8, e ? B_T2[3] : -B_TV + 0.8, e ? B_TV - 0.8 : B_T2[2], B_E, 128.0, BBRICK, TAR);
        }
        // The middle part: five storeys more, its crown and finials (476 ft to their tops). On its long faces (the photograph
        // of 2014, the east face) the shaft's eight middle columns go on as four columns of single windows between two broad
        // corner piers, in each of those a pair of windows to four storeys and a small square light over them; its ends
        // three columns [ASSUMED: no photograph found that shows them squarely]
        const Walls4 t = walls4(B_T2[0], B_T2[1], B_T2[2], B_T2[3]);
        const double ML = B_T2[3] - B_T2[2], MW = B_T2[1] - B_T2[0], pit = (TL - 1.4) / 14;
        const int nm = 5; const double ym = ye + nm * B_FH;
        const Wall* f4[4] = {&t.n, &t.e, &t.s, &t.w};
        for (int k = 0; k < 4; k++) {
            const Wall& w = *f4[k];
            if (k % 2 == 0) strips(mb, w, 0, w.len, ye, nm, B_FH, Bays{1.1, MW - 1.1, 3}, BONE, true);
            else {
                const double mid = ML / 2, a = mid - 2 * pit, b = mid + 2 * pit;
                strips(mb, w, a, b, ye, nm, B_FH, Bays{a, b, 4}, BONE, true);
                for (int e = 0; e < 2; e++) {
                    const double x = e ? mid + 3 * pit : mid - 3 * pit, l = e ? b : 0, r = e ? ML : a;
                    strips(mb, w, l, r, ye, nm - 1, B_FH, Bays{x - pit / 2, x + pit / 2, 1}, BPAIR, true);
                    rect(mb, w, l, r, ym - B_FH, ym, 0, BBRICK);
                    const int id = SEQ++;
                    if (CLOSE) { rect(mb, w, x - 0.75, x + 0.75, ym - B_FH + 1.0, ym - B_FH + 2.3, 0.02, BTC); rect(mb, w, x - 0.5, x + 0.5, ym - B_FH + 1.25, ym - B_FH + 2.05, 0.04, office(id, e, 0, 0.1)); }
                }
            }
            b_crown(mb, w, 0, w.len, ym, B_RP, B_FIN, k % 2 ? 2.7 : 2.6);
        }
        flat(mb, B_T2[0], B_T2[2], B_T2[1], B_T2[3], B_R, TAR);
        flat(mb, B_T2[1], B_T2[2], B_TE, B_T2[3], B_E, TAR); flat(mb, B_TW, B_T2[2], B_T2[0], B_T2[3], B_E, TAR);       // the ledges east and west of it
        box(mb, -4.6, 0.9, -9.0, -1.5, B_R, 144.2, BBRICK, TAR);                    // the penthouse on its roof (the lidar)
    }
}
}   // namespace

void foreman_bankers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    GT = 1.0;
    if (m.kind == MODEL_FOREMAN) foreman(mb); else bankers(mb);
}
