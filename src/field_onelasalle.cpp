// The Field Building (135 South LaSalle Street, 1934) and the One LaSalle Street Building (1 North LaSalle Street, 1930),
// as they stood in June 1950 (MODEL_FIELD_BUILDING, MODEL_ONE_LASALLE).
//  - The Field Building (Graham, Anderson, Probst & White, Alfred Shaw designer; built in three units, the LaSalle Street
//    part 1932, the Clark Street part 1933, the tower 1934): the north side of Adams Street from LaSalle to Clark Street, half
//    a block. "Composed of multiple tower-like masses rising from a rectangular, four-story base. The central tower is deeply
//    set back from the street facades ... massive towers at each corner"; limestone, black granite at the first floor; on
//    LaSalle and Clark Streets "a monumental entrance ... a five-story opening with a sleek, black granite surround and
//    slender, white marble piers" (the National Register's nomination of the West Loop-LaSalle Street Historic District,
//    2013); "a dense array of uniform vertical limestone bands topped by a horizontal spandrel that simply marks the outer
//    face of the parapet at the roof" (Condit, in the Commission on Chicago Landmarks' report, 1990); 43 storeys, the floors
//    numbered to 44 for want of a 13th, "up 535 feet from the sidewalk level" (Chicago Tribune, 3 January 1959).
//    The plan and every height from the lidar survey of Cook County of 2022 (Illinois State Geological Survey, the surface
//    model IL_Cook_DSM_2022, 1 ft cells) over OpenStreetMap's outline (way 64888258), checked against the photograph of
//    1934 (Chicagology) and photographs of 2012-2018 (the nomination; Wikimedia Commons).
//  - The One LaSalle Street Building (K. M. Vitzthum & Co. with John J. Burns, 1929-30), 1 N. LaSalle Street at the
//    north-east corner of Madison Street: 49 storeys and 530 ft, its long front on LaSalle Street. "Anchored securely on a
//    five-story base, the building, sheathed above its granite-faced first floor in Bedford stone, streams straight up to a
//    height of 530 feet ... Above the base a recessed tower rises in three slab-like parts, each one successively decreasing
//    in height ... flanked at the front by two projecting wings ... Tightly enclosed by narrow end bays with fluted corners,
//    the piers rise in clean, unbroken lines to the tapered square of the roof top"; terra cotta spandrels; Leon Hermant's
//    relief panels at the fifth floor (the Commission on Chicago Landmarks' report, 1992). "The center portion of the building
//    is setback from LaSalle Street and rises to form a wide, central tower that extends beyond flanking, 24-story building
//    wings"; the entrance "slightly recessed within a monumental, 4-story opening" (the National Register's nomination, 2013).
//    The plan and every height from the lidar surface of 2022 over OpenStreetMap's outline (way 64888440), checked against
//    Bob Thall's photographs in the Commission's report and photographs of 2007-2012 (Wikimedia Commons).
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
            if (g0 > yb + 1e-6) rect(mb, w, l, r, yb, g0, dr, st.span);
            rect(mb, w, l, r, g0, g1, dr - 0.05, office(id, i, j, st.share));
            yb = g1;
        }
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
// The Field Building
// ============================================================================================================================
namespace {
// The frame: u east along Adams Street, v south (LaSalle Street on the west at u = -FU, Clark Street on the east, Adams Street
// on the south at v = FV, the alley on the north), centred on OpenStreetMap's outline, 97.7 by 57.2 m.
// The plan, from the lidar surface of 2022 (the tower's own axis 0.95 m east of the outline's middle, taken here as the
// middle; figures to about half a metre):
//  - the base of four storeys over the whole lot, its roof 18.1 m over the sidewalk;
//  - the tower in the middle, 67.7 m long from east to west: its middle part 42.9 m long and 22.3 m deep (its walls 11.3 m
//    north and 11.0 m south of the axis), its two end parts 12.4 m long and 18.1 m deep;
//  - four wings at the corners, on the lot lines: the two on Adams Street 34.5 by 20.9 m, a court 28.7 m wide between them over
//    the base, open to Adams Street; the two on the alley 16 by 20.5 m; between a north and a south wing, on LaSalle Street and
//    on Clark Street, a court 15.8 m wide and 15 m deep over the base, the tower's end at its back: the two entrances;
//  - a north range between the two north wings, its face 4.3 m behind the alley's lot line, joined to the tower.
// Heights over the sidewalk, from the same survey: the wings' walls 82.0 m (their roofs' ledges; 22 storeys, sourced), their
// set-back tops 91.8; the north range 97.6, its parapet 99.1; the tower's end ledges 151.8, its end parts' roofs 159.7 and
// parapets 160.9, its middle part's roof 161.0 and parapet 164.0 (538 ft; "535 feet", the Tribune). Storeys of 3.55 m from
// the base's roof: the 22nd floor's ceiling at 82.0, the 43rd's at 156.55 [the storey ESTIMATED from the wings' 18 storeys
// over the base].
const double FU = 48.85, FV = 28.6;
const double F_TU = 33.85, F_TCU = 21.45, F_TN = -11.3, F_TS = 11.0, F_EN = -9.3, F_ES = 8.8;
const double F_SWU = 14.35, F_SWV = 7.7;                // the south wings: their faces to the south court and to the entrance courts
const double F_NWU = 32.9, F_NWV = -8.1;                // the north wings: their inner faces; their faces to the entrance courts
const double F_NRV = -24.3, F_NRU = 28.2;               // the north range: its north face; its top's half length
const double F_IN = 3.4;                                // how far the wings' tops stand back from their walls
const double F_G = 5.6, F_B = 18.1, F_BP = 19.3, F_FH = 3.55, F_BFH = (F_B - F_G) / 3;
const double F_W = F_B + 18 * F_FH, F_WP = 82.9, F_WT = 91.8, F_NR = 97.6, F_NRP = 99.1;
const double F_T43 = F_B + 39 * F_FH, F_T41 = F_B + 37 * F_FH, F_LED = 151.8, F_ER = 159.7, F_EP = 160.9, F_CR = 161.0, F_CP = 164.0;
// Indiana limestone, sixteen years in the Loop's smoke [the shade ASSUMED]; polished black granite; the entrances' white Yule
// marble; "white bronze" (aluminium) trim; the spandrels dark between the piers
const Col FLIME = K(0.70, 0.685, 0.64), FLIME_L = K(0.74, 0.725, 0.68), FGRAN = K(0.085, 0.085, 0.09), FMARB = K(0.82, 0.81, 0.78),
          FALU = K(0.56, 0.58, 0.60), FSPAN = K(0.29, 0.30, 0.31), FBRZ = K(0.33, 0.34, 0.35);
const Style FOFF = {0.42, 0.50, 0.80, 2.80, FLIME, FSPAN, 0.22, 4};           // the offices' storeys
const Style FLOW = {0.42, 0.50, 1.00, 3.35, FLIME, FALU, 0.30, 3};            // the 2nd to 4th floors: aluminium spandrels, fluted

// The ground storey of a street front between s0 and s1: polished black granite, a shop's window in each bay (lit at dusk)
// under a band of aluminium
void f_ground(MeshBuilder& mb, const Wall& w, double s0, double s1, const Bays& b) {
    const int id = SEQ++;
    rect(mb, w, s0, s1, FY, 0.6, 0, FGRAN);
    rect(mb, w, s0, s1, 4.5, F_G, 0, FGRAN);
    const double bw = (b.a1 - b.a0) / b.n;
    double s = s0;
    for (int i = 0; i < b.n; i += 2) {                                         // a shop front to every two bays
        const int k = i + 1 < b.n ? i + 1 : i;
        const double l = b.a0 + i * bw + 0.55, r = b.a0 + (k + 1) * bw - 0.55;
        if (l < s0 - 1e-6 || r > s1 + 1e-6) continue;
        if (l > s) rect(mb, w, s, l, 0.6, 4.5, 0, FGRAN);
        s = r;
        opening(mb, w, l, r, 0.6, 4.5, 0.3, FGRAN, shopglass(hash2(id * 37 + i, SEED + 11)));
        if (CLOSE) {
            rect(mb, w, l, r, 3.55, 3.7, -0.26, FBRZ);
            for (int q = 1; q < 3; q++) { const double x = l + (r - l) * q / 3; rect(mb, w, x - 0.035, x + 0.035, 0.6, 3.55, -0.27, FBRZ); }
        }
    }
    if (s1 > s) rect(mb, w, s, s1, 0.6, 4.5, 0, FGRAN);
    if (CLOSE) rect(mb, w, s0, s1, F_G - 0.28, F_G - 0.1, 0.02, FALU);
}
// A street front of a wing from s0 to s1 along its wall, a corner pier `cp` wide at each end marked: the ground storey, the
// 2nd to 4th floors, the eighteen office storeys, the plain band and the parapet
void f_front(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, bool c0, bool c1, bool ground = true) {
    const double a0 = s0 + (c0 ? 0.55 : 0), a1 = s1 - (c1 ? 0.55 : 0);      // (a corner pier is 0.55 m wider than half a pier)
    const Bays b = {a0, a1, nb};
    if (ground) f_ground(mb, w, s0, s1, b); else rect(mb, w, s0, s1, FY, F_G, 0, FLIME);
    strips(mb, w, s0, s1, F_G, 3, F_BFH, b, FLOW);
    strips(mb, w, s0, s1, F_B, 18, F_FH, b, FOFF, true);
    parapet(mb, w, s0, s1, F_W, F_WP, FLIME);
}
// A wall of a wing or of the tower that rises from the base's roof (a court's side): the office storeys from the base's roof
void f_court(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, bool c0, bool c1) {
    const double a0 = s0 + (c0 ? 0.55 : 0), a1 = s1 - (c1 ? 0.55 : 0);
    strips(mb, w, s0, s1, F_B, 18, F_FH, Bays{a0, a1, nb}, FOFF, true);
    parapet(mb, w, s0, s1, F_W, F_WP, FLIME);
}
// A wing's set-back top (the photograph of 1934: a plain block, a row of square windows, a flat roof): u0..u1 by v0..v1
void f_top(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, bool wn, bool we, bool ws, bool ww) {
    const Walls4 q = walls4(u0, u1, v0, v1);
    const Wall* ws4[4] = {&q.n, &q.e, &q.s, &q.w}; const bool on[4] = {wn, we, ws, ww};
    for (int k = 0; k < 4; k++) {
        const Wall& w = *ws4[k];
        rect(mb, w, 0, w.len, y0, y1 + 0.5, 0, scale(FLIME, k == 3 ? 0.94 : k == 1 ? 1.02 : 1.0));
        if (on[k]) punched_row(mb, w, 1.0, w.len - 1.0, y0 + 4.6, y0 + 6.7, 2.6, 1.6, FLIME, 0.12);
        if (CLOSE) face(mb, w.W(0, y1, -0.4), w.W(w.len, y1, -0.4), w.W(w.len, y1 + 0.5, -0.4), w.W(0, y1 + 0.5, -0.4), scale(FLIME, 0.78), w.n * -1.0);
        face(mb, w.W(0, y1 + 0.5, 0), w.W(w.len, y1 + 0.5, 0), w.W(w.len, y1 + 0.5, -0.4), w.W(0, y1 + 0.5, -0.4), FLIME_L, UP);
    }
    flat(mb, u0, v0, u1, v1, y1, TAR);
}
// An entrance court's front on LaSalle or Clark Street: the base's wall of polished black granite between the two wings,
// and in its middle the entrance: five fluted piers of white marble under a lintel cut with a zigzag, between them the
// revolving doors (the number 135 over each) and a screen of glass and dark fluted metal, the lobby lit behind; a flagpole
// leaning out on either side [the flagpoles from photographs of 2006-2013: ASSUMED for 1950]
void f_entrance(MeshBuilder& mb, const Wall& w) {
    const int id = SEQ++;
    const double L = w.len, m = L / 2, fw = 10.6, pw = 0.78, top = 15.3, lin = 16.3, in = 1.5;
    const double a = m - fw / 2, b = m + fw / 2, ow = (fw - 5 * pw) / 4;
    rect(mb, w, 0, a, FY, F_BP, 0, FGRAN); rect(mb, w, b, L, FY, F_BP, 0, FGRAN); rect(mb, w, a, b, lin, F_BP, 0, FGRAN);
    face(mb, w.W(0, F_BP, 0), w.W(L, F_BP, 0), w.W(L, F_BP, -0.5), w.W(0, F_BP, -0.5), scale(FGRAN, 1.6), UP);
    if (CLOSE) face(mb, w.W(0, F_B, -0.5), w.W(L, F_B, -0.5), w.W(L, F_BP, -0.5), w.W(0, F_BP, -0.5), scale(FLIME, 0.7), w.n * -1.0);
    // the lintel and its zigzag
    block(mb, w, a - 0.15, b + 0.15, top, lin, -in, 0.12, FMARB, true);
    if (CLOSE) for (double x = a + 0.3; x < b - 0.3; x += 0.6) {
        tri(mb, w.W(x, top + 0.3, 0.14), w.W(x + 0.3, top + 0.7, 0.14), w.W(x + 0.6, top + 0.3, 0.14), scale(FMARB, 0.86), w.n);
    }
    if (!CLOSE) {
        rect(mb, w, a, b, FY, top, -in, A(K(0.16, 0.15, 0.13), 0.02));
        for (int k = 0; k < 5; k++) { const double x = a + k * (pw + ow); block(mb, w, x, x + pw, FY, top, -in, 0.1, FMARB, false); }
        return;
    }
    // the piers, fluted
    for (int k = 0; k < 5; k++) {
        const double x = a + k * (pw + ow);
        block(mb, w, x, x + pw, FY, top, -in, 0.1, FMARB, false);
        for (int q = 1; q < 4; q++) rect(mb, w, x + pw * q / 4 - 0.035, x + pw * q / 4 + 0.035, 0.4, top - 0.1, 0.11, scale(FMARB, 0.8));
    }
    // between them: a revolving door under its number, the glass and the fluted metal bands of the screen over it
    for (int k = 0; k < 4; k++) {
        const double x0 = a + k * (pw + ow) + pw, x1 = x0 + ow, d = -in + 0.3;
        rect(mb, w, x0, x1, FY, 2.7, d, A(K(0.17, 0.16, 0.14), 0.02));           // the door's glass, the lobby's light through it
        rect(mb, w, (x0 + x1) / 2 - 0.04, (x0 + x1) / 2 + 0.04, 0, 2.7, d + 0.03, FBRZ);
        block(mb, w, x0, x1, 2.7, 3.35, -in, d + 0.12, FGRAN, true);              // the number's panel
        rect(mb, w, (x0 + x1) / 2 - 0.3, (x0 + x1) / 2 + 0.3, 2.92, 3.14, d + 0.13, FALU);
        double y = 3.35;
        for (int r = 0; r < 4; r++) {
            const double g = r == 3 ? top - 0.2 : y + 2.25;
            rect(mb, w, x0, x1, y, g, d, office(id, k, r, 0.9));
            for (int q = 1; q < 3; q++) rect(mb, w, x0 + ow * q / 3 - 0.025, x0 + ow * q / 3 + 0.025, y, g, d + 0.03, FBRZ);
            if (r < 3) { rect(mb, w, x0, x1, g, g + 0.85, d + 0.04, scale(FBRZ, 0.7)); y = g + 0.85; }
        }
        rect(mb, w, x0, x1, top - 0.2, top, d, FGRAN);
    }
    face(mb, w.W(a, top, 0), w.W(b, top, 0), w.W(b, top, -in), w.W(a, top, -in), scale(FMARB, 0.6), UP * -1.0);
    // the flagpoles: from a bronze foot 3.4 m up the granite, leaning out over the walk
    for (int e = -1; e <= 1; e += 2) {
        const double x = m + e * (fw / 2 + 1.5);
        block(mb, w, x - 0.22, x + 0.22, 3.0, 4.3, 0, 0.45, FBRZ, true);
        const V3 p0 = w.W(x, 3.9, 0.3), p1 = w.W(x + e * 0.6, 13.5, 4.6), sd = w.t * 0.07, up = normalize(cross(w.t, p1 - p0)) * 0.07;
        face(mb, p0 - sd, p0 + sd, p1 + sd * 0.6, p1 - sd * 0.6, K(0.62, 0.62, 0.6), w.n + UP * 0.3);
        face(mb, p0 - up, p0 + up, p1 + up * 0.6, p1 - up * 0.6, K(0.52, 0.52, 0.5), w.t);
    }
}

void field(MeshBuilder& mb) {
    SEQ = 0; GT = 1.3;
    // ---- the four wings ----
    for (int e = -1; e <= 1; e += 2) {                                          // west (LaSalle Street), east (Clark Street)
        const double uo = e * FU, x0 = e < 0 ? -FU : F_SWU, x1 = e < 0 ? -F_SWU : FU;
        // the south wing: Adams Street, the street front, the entrance court's side, the south court's side
        {
            const Wall wa = wall_out(x0, FV, x1, FV, 0, 1);                      // Adams Street (s from the west)
            f_front(mb, wa, 0, wa.len, 11, true, true);
            const Wall wst = wall_out(uo, F_SWV, uo, FV, e, 0);                  // LaSalle or Clark Street (s from the north)
            f_front(mb, wst, 0, wst.len, 6, true, true);
            const Wall wc = wall_out(e < 0 ? -FU : F_TU, F_SWV, e < 0 ? -F_TU : FU, F_SWV, 0, -1);      // the entrance court
            f_court(mb, wc, 0, wc.len, 5, e < 0, e > 0);
            const Wall wi = wall_out(e * F_SWU, F_TS, e * F_SWU, FV, -e, 0);     // the south court (s from the north)
            f_court(mb, wi, 0, wi.len, 6, false, true);
            flat(mb, x0, F_SWV, x1, FV, F_W, TAR);
            const double t0 = e < 0 ? -FU + F_IN : F_SWU + F_IN, t1 = e < 0 ? -F_SWU - F_IN : FU - F_IN;
            f_top(mb, t0, t1, F_SWV + F_IN + 0.5, FV - F_IN, F_W, F_WT, false, true, true, true);
        }
        // the north wing: the alley, the street front, the entrance court's side, the return to the north range
        {
            const double n0 = e < 0 ? -FU : F_NWU, n1 = e < 0 ? -F_NWU : FU;
            const Wall wal = wall_out(n0, -FV, n1, -FV, 0, -1);                  // the alley
            f_front(mb, wal, 0, wal.len, 5, true, true, false);
            const Wall wst = wall_out(uo, -FV, uo, F_NWV, e, 0);                 // LaSalle or Clark Street (s from the north)
            f_front(mb, wst, 0, wst.len, 6, true, true);
            const Wall wc = wall_out(e < 0 ? -FU : F_TU, F_NWV, e < 0 ? -F_TU : FU, F_NWV, 0, 1);       // the entrance court
            f_court(mb, wc, 0, wc.len, 5, e < 0, e > 0);
            const Wall wr = wall_out(e * F_NWU, -FV, e * F_NWU, F_NRV, -e, 0);   // the return
            rect(mb, wr, 0, wr.len, F_B, F_WP, 0, FLIME);
            flat(mb, n0, -FV, n1, F_NWV, F_W, TAR);
            const double t0 = e < 0 ? -FU + F_IN + 0.5 : F_NRU, t1 = e < 0 ? -F_NRU : FU - F_IN - 0.5;
            f_top(mb, t0, t1, -FV + F_IN, F_NWV - F_IN - 0.5, F_W, F_WT, true, e > 0, true, e < 0);
        }
        // the entrance court: the base between the wings, its roof, and the tower's end at its back
        {
            const Wall wf = wall_out(uo, F_NWV, uo, F_SWV, e, 0);
            f_entrance(mb, wf);
            flat(mb, e < 0 ? -FU : F_TU, F_NWV, e < 0 ? -F_TU : FU, F_SWV, F_B, TAR);
        }
    }
    // ---- the south court: the base's front on Adams Street between the south wings, its roof ----
    {
        const Wall wa = wall_out(-F_SWU, FV, F_SWU, FV, 0, 1);
        const Bays b = {0, wa.len, 9};
        f_ground(mb, wa, 0, wa.len, b);
        strips(mb, wa, 0, wa.len, F_G, 3, F_BFH, b, FLOW, true);
        parapet(mb, wa, 0, wa.len, F_B, F_BP, FLIME);
        flat(mb, -F_SWU, F_TS, F_SWU, FV, F_B, TAR);
    }
    // ---- the north range and the base's strip along the alley ----
    {
        const Wall wal = wall_out(-F_NWU, -FV, F_NWU, -FV, 0, -1);
        rect(mb, wal, 0, wal.len, FY, F_B, 0, FLIME);
        parapet(mb, wal, 0, wal.len, F_B, F_B + 0.9, FLIME);
        if (CLOSE) for (int k = 0; k < 4; k++) { const double s0 = 9.0 + 14.0 * k; opening(mb, wal, s0, s0 + 3.0, 0, 3.6, 0.3, FLIME, K(0.15, 0.15, 0.15)); }   // the freight doors [ASSUMED]
        flat(mb, -F_NWU, -FV, F_NWU, F_NRV, F_B, TAR);
        const Wall wn = wall_out(-F_NWU, F_NRV, F_NWU, F_NRV, 0, -1);
        const Bays b = {0.6, wn.len - 0.6, 21};
        strips(mb, wn, 0, wn.len, F_B, 18, F_FH, b, FOFF);
        const double o = F_NWU - F_NRU;
        strips(mb, wn, o, wn.len - o, F_W, 4, F_FH, b, FOFF, true);
        rect(mb, wn, 0, o, F_W, F_WP, 0, FLIME); rect(mb, wn, wn.len - o, wn.len, F_W, F_WP, 0, FLIME);
        rect(mb, wn, o, wn.len - o, F_W + 4 * F_FH, F_NRP, 0, FLIME);
        const Wall ws = wall_out(-F_NRU, F_TN, F_NRU, F_TN, 0, 1);             // (its back, hidden by the tower but for the corners)
        rect(mb, ws, 0, ws.len, F_WT, F_NRP, 0, FLIME);
        for (int e = -1; e <= 1; e += 2) { const Wall wv = wall_out(e * F_NRU, F_NRV, e * F_NRU, F_TN, e, 0); rect(mb, wv, 0, wv.len, F_WT, F_NRP, 0, scale(FLIME, 0.95)); }
        flat(mb, -F_NRU, F_NRV, F_NRU, F_TN, F_NR, TAR);
    }
    // ---- the tower ----
    {
        const double L = 2 * F_TCU;
        // the middle part's south face: in the south court from the base's roof, whole over the wings
        const Wall ws = wall_out(-F_TCU, F_TS, F_TCU, F_TS, 0, 1);
        const Bays bc = {0.6, L - 0.6, 14};
        strips(mb, ws, F_TCU - F_SWU, F_TCU + F_SWU, F_B, 18, F_FH, bc, FOFF);
        strips(mb, ws, 0, L, F_W, 21, F_FH, bc, FOFF, true);
        rect(mb, ws, 0, L, F_T43, F_CP, 0, FLIME);
        // its north face over the north range
        const Wall wn = wall_out(-F_TCU, F_TN, F_TCU, F_TN, 0, -1);
        strips(mb, wn, 0, L, F_W + 5 * F_FH, 16, F_FH, bc, FOFF, true);
        rect(mb, wn, 0, L, F_NR, F_W + 5 * F_FH, 0, FLIME);
        rect(mb, wn, 0, L, F_T43, F_CP, 0, FLIME);
        // the two shafts against the north face (the lidar: 6 by 2.6 m, to 152.5 m) [their purpose and facing ASSUMED]
        for (int e = -1; e <= 1; e += 2) box(mb, e * 9.0 - 3.0, e * 9.0 + 3.0, F_TN - 2.6, F_TN, F_NR, 152.5, FLIME, TAR);
        for (int e = -1; e <= 1; e += 2) {
            // the middle part's ends, over the end parts' roofs and beside them
            const Wall wr = wall_out(e * F_TCU, F_TN, e * F_TCU, F_TS, e, 0);
            rect(mb, wr, 0, F_EN - F_TN, F_W, F_CP, 0, FLIME); rect(mb, wr, F_ES - F_TN, wr.len, F_W, F_CP, 0, FLIME);
            rect(mb, wr, F_EN - F_TN, F_ES - F_TN, F_ER, F_CP, 0, FLIME);
            // the end part: its south and north faces (three bays), its end (five bays) to the ledge, the two set-back storeys
            const double a0 = e < 0 ? -F_TU : F_TCU, a1 = e < 0 ? -F_TCU : F_TU, EL = F_TU - F_TCU;
            const Wall es = wall_out(a0, F_ES, a1, F_ES, 0, 1), en = wall_out(a0, F_EN, a1, F_EN, 0, -1);
            // (three bays between a wide pier at the outer corner and the middle part's corner; the outermost 2 m stops at the ledge)
            const Bays be = {e < 0 ? 1.9 : 0.9, e < 0 ? EL - 0.9 : EL - 1.9, 3};
            const double i0 = e < 0 ? 2.0 : 0, i1 = e < 0 ? EL : EL - 2.0, o0 = e < 0 ? 0 : EL - 2.0, o1 = e < 0 ? 2.0 : EL;
            strips(mb, es, i0, i1, F_W, 21, F_FH, be, FOFF, true);
            strips(mb, en, i0, i1, F_W + 3 * F_FH, 18, F_FH, be, FOFF, true);
            rect(mb, en, i0, i1, F_W, F_W + 3 * F_FH, 0, FLIME);
            for (int k = 0; k < 2; k++) {
                const Wall& w = k ? en : es;
                rect(mb, w, i0, i1, F_T43, F_EP, 0, FLIME); rect(mb, w, o0, o1, F_W, F_LED + 1.1, 0, FLIME);
            }
            const Wall we = wall_out(e * F_TU, F_EN, e * F_TU, F_ES, e, 0);
            const Bays b5 = {0.7, we.len - 0.7, 5};
            strips(mb, we, 0, we.len, F_B, 37, F_FH, b5, FOFF, true);
            rect(mb, we, 0, we.len, F_T41, F_LED + 1.1, 0, FLIME);
            flat(mb, e < 0 ? -F_TU : F_TU - 2.0, F_EN, e < 0 ? -F_TU + 2.0 : F_TU, F_ES, F_LED, TAR);
            const Wall wt = wall_out(e * (F_TU - 2.0), F_EN, e * (F_TU - 2.0), F_ES, e, 0);          // the set-back top: small square windows
            rect(mb, wt, 0, wt.len, F_LED, F_EP, 0, FLIME);
            punched_row(mb, wt, 0.9, wt.len - 0.9, 155.3, 156.9, 2.7, 1.3, FLIME, 0.15);
            flat(mb, e < 0 ? -F_TU + 2.0 : F_TCU, F_EN, e < 0 ? -F_TCU : F_TU - 2.0, F_ES, F_ER, TAR);
            if (CLOSE) {                                                        // the end parts' parapets' backs
                const double r0 = e < 0 ? -F_TU + 2.0 : F_TCU, r1 = e < 0 ? -F_TCU : F_TU - 2.0;
                const Wall q[3] = {wall_out(r0, F_ES - 0.4, r1, F_ES - 0.4, 0, -1), wall_out(r0, F_EN + 0.4, r1, F_EN + 0.4, 0, 1),
                                   wall_out(e * (F_TU - 2.4), F_EN, e * (F_TU - 2.4), F_ES, -e, 0)};
                for (int k = 0; k < 3; k++) rect(mb, q[k], 0, q[k].len, F_ER, F_EP, 0, scale(FLIME, 0.78));
            }
        }
        // the roof behind its parapet, the penthouses on it (the lidar: 163.4 to 164.1 m, under the parapet's line)
        flat(mb, -F_TCU, F_TN, F_TCU, F_TS, F_CR, TAR);
        if (CLOSE) {
            const Walls4 q = walls4(-F_TCU + 0.45, F_TCU - 0.45, F_TN + 0.45, F_TS - 0.45);
            rect(mb, q.n, 0, q.n.len, F_CR, F_CP, -0.9, scale(FLIME, 0.78)); rect(mb, q.s, 0, q.s.len, F_CR, F_CP, -0.9, scale(FLIME, 0.78));
            rect(mb, q.e, 0, q.e.len, F_CR, F_CP, -0.9, scale(FLIME, 0.78)); rect(mb, q.w, 0, q.w.len, F_CR, F_CP, -0.9, scale(FLIME, 0.78));
            const Walls4 p4 = walls4(-F_TCU, F_TCU, F_TN, F_TS);
            const Wall* pp[4] = {&p4.n, &p4.e, &p4.s, &p4.w};
            for (int k = 0; k < 4; k++) face(mb, pp[k]->W(0, F_CP, 0), pp[k]->W(pp[k]->len, F_CP, 0), pp[k]->W(pp[k]->len, F_CP, -0.45), pp[k]->W(0, F_CP, -0.45), FLIME_L, UP);
        }
        box(mb, -8.5, 10.5, -4.0, 2.5, F_CR, 164.1, scale(FLIME, 0.9), TAR);
        box(mb, -8.7, -2.6, 2.5, 10.0, F_CR, 163.4, scale(FLIME, 0.9), TAR);
        // two slender poles on the roof, the eastern one the flagpole (Curt Teich's postcard of the 1930s-40s) [their height
        // ESTIMATED from it; standing in 1950 ASSUMED]. Zenith's FM station (W51C from 1940, WEFM) had its studio and
        // transmitter on the top floor: its aerial's form was not found, and the western pole stands for it
        for (int k = 0; k < 2; k++) {
            const double pu = k ? 9.5 : -1.5, r = CLOSE ? 0.09 : 0.2, h = k ? 15.0 : 13.0;
            box(mb, pu - 0.45, pu + 0.45, -0.45, 0.45, 164.1, 164.7, scale(FLIME, 0.9), TAR);
            box(mb, pu - r, pu + r, -r, r, 164.7, 164.7 + h, K(0.55, 0.55, 0.53), K(0.55, 0.55, 0.53));
        }
    }
}
}   // namespace

// ============================================================================================================================
// The One LaSalle Street Building
// ============================================================================================================================
namespace {
// The frame: u east along Madison Street, v south along LaSalle Street (LaSalle Street on the west at u = -OU, Madison Street
// on the south at v = OV; an alley, Calhoun Place, on the north; the neighbour's lot on the east), centred on OpenStreetMap's
// outline, 31.25 by 53.46 m.
// The plan, from the lidar surface of 2022 (which lies about 0.7 m east of the outline; figures to about half a metre):
//  - the base of five storeys over the whole lot, 18.1 m;
//  - the main block of 24 storeys over the lot, but for two recesses over the base: in the middle of the LaSalle Street
//    front, 21.7 m wide and 3.6 m deep between the two wings (the tower's face at its back), and a court on the east side
//    17.1 m wide and 8.4 m deep; its walls on the streets 80.2 m, the storey over them set back 3.5 m, to 83.2;
//  - the tower in three stages, each set in from the one below: 19.2 by 36.0 m to 119.2 m (the 36th floor), 14.8 by 34.1 m
//    to 145.4 (the 44th), 12.5 by 29.7 m to its roof at 160.5 (the 49th; 530 ft is 161.5 m), its middle 2.4 m west and 0.7 m
//    south of the lot's; a penthouse on the roof to 165.5.
// Storeys of 3.25 m over the base (18.1 + 19 of them is 79.85, + 31 is 118.85, + 39 is 144.85, + 44 is 161.1: the lidar's
// four levels, so the storey is ESTIMATED from them and the storey counts are the sources' 24 and 49).
const double OU = 15.625, OV = 26.73;
const double O_T1[4] = {-12.0, 7.2, -17.3, 18.7}, O_T2[4] = {-9.9, 4.9, -16.3, 17.8}, O_T3[4] = {-8.9, 3.6, -14.8, 14.9};     // u0, u1, v0, v1
const double O_RV0 = -10.4, O_RV1 = 11.3;                 // the recess in the LaSalle Street front
const double O_CV0 = -8.6, O_CV1 = 8.5;                   // the east court
const double O_G = 5.2, O_4 = 14.6, O_B = 18.1, O_FH = 3.25;
const double O_W = O_B + 19 * O_FH, O_WP = 80.3, O_25 = 83.2, O_S1 = O_B + 31 * O_FH, O_S1P = 119.3, O_S2 = O_B + 39 * O_FH, O_S2P = 145.5,
             O_S3 = O_B + 44 * O_FH, O_S3P = 161.5;
const double O_PIT = 2.41, O_TC = 0.7;                    // the strips' pitch; the tower's middle (v)
// Bedford (Indiana) limestone, twenty years in the Loop's smoke [the shade ASSUMED]; dark terra cotta spandrels; gray granite
// at the first floor; bronze; the alley's and the lot line's walls buff brick [ASSUMED]
const Col OLIME = K(0.60, 0.585, 0.54), OLIME_L = K(0.66, 0.645, 0.60), OTC = K(0.23, 0.225, 0.21), OGRAN = K(0.27, 0.27, 0.275), OBRZ = K(0.25, 0.21, 0.15),
          OBRICK = K(0.56, 0.50, 0.42);
const Style OOFF = {0.66, 0.34, 0.85, 2.55, OLIME, OTC, 0.22, 4};           // the offices' storeys: wide windows between narrow piers
const Style OBRK = {0.42, 0.12, 0.90, 2.50, OBRICK, OBRICK, 0.20, 4};       // the alley's side: windows in brick

// A wall of the shaft: `nz0` and `nz1` wide solid end bays (each with a column of single windows if wider than 2 m), the strips
// of pitch O_PIT between them centred on `mid`; nfl storeys from y0
void o_face(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int nfl, double mid, int ns) {
    const double a0 = mid - ns * O_PIT / 2, a1 = mid + ns * O_PIT / 2;
    if (ns > 0) strips(mb, w, s0, s1, y0, nfl, O_FH, Bays{a0, a1, ns}, OOFF, true);
    else rect(mb, w, s0, s1, y0, y0 + nfl * O_FH, 0, OLIME);
    const double hp = O_PIT * (1 - OOFF.strip) / 2;                             // (the strips' row ends half a pier inside a0 and a1)
    if (ns > 0 && a0 + hp - s0 > 2.0) singles(mb, w, (s0 + a0 + hp) / 2, 1.2, y0, nfl, O_FH, 0.95, 2.45, OLIME, 0.2);
    if (ns > 0 && s1 - a1 + hp > 2.0) singles(mb, w, (s1 + a1 - hp) / 2, 1.2, y0, nfl, O_FH, 0.95, 2.45, OLIME, 0.2);
    if (ns == 0 && s1 - s0 > 2.0) singles(mb, w, (s0 + s1) / 2, 1.2, y0, nfl, O_FH, 0.95, 2.45, OLIME, 0.2);
}
// A bay of the base on a street front, from s0 to s1: the granite and the shop's window, the tall opening of the 2nd to 4th
// floors (bronze frames, dark spandrels), the 5th floor's pair of windows between carved panels
void o_base_bay(MeshBuilder& mb, const Wall& w, double s0, double s1, int id, int b) {
    const double pw = 0.75, a = s0 + pw, c = s1 - pw, m = (a + c) / 2;
    rect(mb, w, s0, a, FY, O_G, 0, OGRAN); rect(mb, w, c, s1, FY, O_G, 0, OGRAN);
    rect(mb, w, a, c, FY, 0.6, 0, OGRAN); rect(mb, w, a, c, 4.4, O_G, 0, OGRAN);
    opening(mb, w, a, c, 0.6, 4.4, 0.3, OGRAN, shopglass(hash2(id * 37 + b, SEED + 11)));
    rect(mb, w, s0, a, O_G, O_4, 0, OLIME); rect(mb, w, c, s1, O_G, O_4, 0, OLIME);
    opening(mb, w, a, c, O_G + 0.4, O_4 - 0.4, 0.45, OLIME, OBRZ);
    rect(mb, w, a, c, O_G, O_G + 0.4, 0, OLIME); rect(mb, w, a, c, O_4 - 0.4, O_4, 0, OLIME);
    for (int k = 0; k < 3; k++) {                                                // the three storeys' glass in the bronze frame
        const double y0 = O_G + 0.4 + k * (O_4 - O_G - 0.8) / 3, y1 = y0 + (O_4 - O_G - 0.8) / 3;
        rect(mb, w, a + 0.12, c - 0.12, y0 + (k ? 0.75 : 0.15), y1 - 0.12, -0.42, office(id, b, k, 0.35));
    }
    if (CLOSE) rect(mb, w, m - 0.06, m + 0.06, O_G + 0.4, O_4 - 0.4, -0.40, scale(OBRZ, 1.25));
    // the fifth floor: two windows, a carved panel between and beside them (the panels of the explorers on LaSalle Street)
    rect(mb, w, s0, s1, O_4, O_B, 0, OLIME);
    for (int e = -1; e <= 1; e += 2) {
        const double x = m + e * (c - a) / 4;
        if (CLOSE) opening(mb, w, x - 0.6, x + 0.6, O_4 + 0.85, O_4 + 2.75, 0.25, OLIME, office(id, b, 3 + (e > 0), 0.3), 0.01);
        else rect(mb, w, x - 0.6, x + 0.6, O_4 + 0.85, O_4 + 2.75, 0.05, office(id, b, 3 + (e > 0), 0.3));
    }
    if (CLOSE) { rect(mb, w, m - 0.4, m + 0.4, O_4 + 0.8, O_4 + 2.8, 0.03, scale(OLIME, 0.9)); rect(mb, w, s0 - 0.3, s0 + 0.3, O_4 + 0.8, O_4 + 2.8, 0.03, scale(OLIME, 0.9)); }
}
// one stage of the tower over its ledge: its four faces from y0 up nfl storeys, the parapet to yp, the roof
void o_stage(MeshBuilder& mb, const double* r, double y0, int nfl, double yp, int nlong, int nshort, bool roof) {
    const Walls4 q = walls4(r[0], r[1], r[2], r[3]);
    const double ml = O_TC - r[2], ms = (r[1] - r[0]) / 2;
    o_face(mb, q.w, 0, q.w.len, y0, nfl, ml, nlong); o_face(mb, q.e, 0, q.e.len, y0, nfl, ml, nlong);
    o_face(mb, q.n, 0, q.n.len, y0, nfl, ms, nshort); o_face(mb, q.s, 0, q.s.len, y0, nfl, ms, nshort);
    const double yt = y0 + nfl * O_FH;
    parapet(mb, q.w, 0, q.w.len, yt, yp, scale(OLIME, 0.94)); parapet(mb, q.e, 0, q.e.len, yt, yp, OLIME);
    parapet(mb, q.n, 0, q.n.len, yt, yp, OLIME); parapet(mb, q.s, 0, q.s.len, yt, yp, OLIME);
    if (roof) flat(mb, r[0], r[2], r[1], r[3], yt, TAR);
}
// the piers' heads standing over a stage's parapet on its long faces (the lidar: about 1 m wide, 5 m over the second
// stage's ledge; Thall's photograph: stepped heads on the top stage's piers) [their form ESTIMATED]
void o_heads(MeshBuilder& mb, const double* r, double y0, double y1, int ns) {
    const Walls4 q = walls4(r[0], r[1], r[2], r[3]);
    const double ml = O_TC - r[2];
    for (int k = 0; k < 2; k++) {
        const Wall& w = k ? q.e : q.w;
        for (int i = 0; i <= ns; i++) {
            const double s = ml + (i - ns / 2.0) * O_PIT, hw = O_PIT * (1 - OOFF.strip) / 2;
            block(mb, w, s - hw, s + hw, y0, y1 - 0.5, -0.5, 0.06, OLIME_L, false);
            if (CLOSE) block(mb, w, s - hw * 0.6, s + hw * 0.6, y1 - 0.5, y1, -0.4, 0.0, OLIME_L, false);
        }
    }
}
void one_lasalle(MeshBuilder& mb) {
    SEQ = 0;
    const Wall ww = wall_out(-OU, -OV, -OU, OV, -1, 0);        // LaSalle Street (west), s from the north
    const Wall wm = wall_out(-OU, OV, OU, OV, 0, 1);           // Madison Street (south), s from the west
    const Wall wn = wall_out(-OU, -OV, OU, -OV, 0, -1);        // the alley (north), s from the west
    const Wall we = wall_out(OU, -OV, OU, OV, 1, 0);           // the lot line (east), s from the north
    const double D = 2 * OV, L = 2 * OU, r0 = O_RV0 + OV, r1 = O_RV1 + OV;       // (the recess along the LaSalle Street wall)
    // ---- the base: five storeys ----
    {
        int id = SEQ++;
        // LaSalle Street: four bays to each wing, and in the middle the entrance between two bays
        for (int b = 0; b < 4; b++) { o_base_bay(mb, ww, b * r0 / 4, (b + 1) * r0 / 4, id, b); o_base_bay(mb, ww, r1 + b * (D - r1) / 4, r1 + (b + 1) * (D - r1) / 4, id, 4 + b); }
        const double ew = 7.6, e0 = (r0 + r1) / 2 - ew / 2, e1 = e0 + ew, top = O_4 - 0.3;
        o_base_bay(mb, ww, r0, e0 - 0.6, id, 8); o_base_bay(mb, ww, e1 + 0.6, r1, id, 9);
        rect(mb, ww, e0 - 0.6, e0, FY, O_B, 0, OLIME); rect(mb, ww, e1, e1 + 0.6, FY, O_B, 0, OLIME); rect(mb, ww, e0, e1, top, O_B, 0, OLIME);
        // the entrance: a recess four storeys high in a carved frame, the doors under a bronze grille, the glass of the
        // banking floors over it, the building's name in bronze letters above (Thall's photograph)
        opening(mb, ww, e0, e1, FY, top, 1.3, OLIME_L, A(K(0.15, 0.14, 0.12), 0.02));
        if (CLOSE) {
            block(mb, ww, e0, e1, 3.1, 4.6, -1.3, -0.9, OBRZ, true);
            for (double x = e0 + 0.35; x < e1 - 0.2; x += 0.5) rect(mb, ww, x - 0.04, x + 0.04, 3.2, 4.5, -0.88, scale(OBRZ, 1.6));
            for (int k = 0; k < 4; k++) { const double x = e0 + (k + 0.5) * ew / 4; rect(mb, ww, x - 0.75, x + 0.75, 0, 3.0, -1.25, A(K(0.17, 0.16, 0.14), 0.02)); rect(mb, ww, x - 0.03, x + 0.03, 0, 3.0, -1.22, OBRZ); }
            for (int k = 1; k < 5; k++) rect(mb, ww, e0 + k * ew / 5 - 0.05, e0 + k * ew / 5 + 0.05, 4.6, top, -1.25, OBRZ);
            for (int k = 1; k < 3; k++) rect(mb, ww, e0, e1, 4.6 + k * (top - 4.6) / 3 - 0.2, 4.6 + k * (top - 4.6) / 3 + 0.2, -1.24, OBRZ);
            block(mb, ww, e0 - 0.35, e0, 0, top, 0, 0.12, OLIME_L, false); block(mb, ww, e1, e1 + 0.35, 0, top, 0, 0.12, OLIME_L, false);
            block(mb, ww, e0 - 0.35, e1 + 0.35, top, top + 0.5, 0, 0.12, OLIME_L, true);
            letters(mb, ww, (e0 + e1) / 2, O_4 + 2.35, "ONE LA SALLE", 0.62, 0.1, 1.3, OBRZ, 0.06);
            letters(mb, ww, (e0 + e1) / 2, O_4 + 1.35, "STREET BUILDING", 0.62, 0.1, 1.3, OBRZ, 0.06);
        }
        id = SEQ++;
        for (int b = 0; b < 7; b++) o_base_bay(mb, wm, b * L / 7, (b + 1) * L / 7, id, b);       // Madison Street: seven bays
        // the alley and the lot line: brick, a few windows [ASSUMED]
        rect(mb, wn, 0, 3.2, FY, O_B, 0, OLIME); rect(mb, wn, 3.2, L, FY, O_G, 0, OBRICK);
        strips(mb, wn, 3.2, L, O_G, 4, (O_B - O_G) / 4, Bays{3.2, L - 0.6, 9}, OBRK);
        rect(mb, we, 0, D, FY, O_B, 0, OBRICK);
        for (int k = 0; k < 2; k++) {                                              // the cornice over the base on the two streets
            const Wall& w = k ? wm : ww;
            block(mb, w, -0.12, w.len + 0.12, O_B - 0.35, O_B + 0.25, 0, 0.14, OLIME_L, CLOSE);
        }
    }
    // ---- the main block: 24 storeys ----
    {
        // LaSalle Street: the two wings, a solid bay with single windows at either end of each and four strips between
        const double wz = 2.9;
        const double n0 = 0, n1 = r0, s0 = r1, s1 = D;
        strips(mb, ww, n0, n1, O_B, 19, O_FH, Bays{n0 + wz - 0.4, n1 - wz + 0.4, 4}, OOFF, true);
        strips(mb, ww, s0, s1, O_B, 19, O_FH, Bays{s0 + wz - 0.4, s1 - wz + 0.4, 4}, OOFF, true);
        for (int k = 0; k < 4; k++) { const double x = k == 0 ? n0 + wz / 2 : k == 1 ? n1 - wz / 2 : k == 2 ? s0 + wz / 2 : s1 - wz / 2; singles(mb, ww, x, 1.2, O_B, 19, O_FH, 0.95, 2.45, OLIME, 0.2); }
        parapet(mb, ww, n0, n1, O_W, O_WP, OLIME); parapet(mb, ww, s0, s1, O_W, O_WP, OLIME);
        // the wings' sides to the recess
        for (int e = 0; e < 2; e++) {
            const Wall wi = wall_out(-OU, e ? O_RV1 : O_RV0, O_T1[0], e ? O_RV1 : O_RV0, 0, e ? -1 : 1);
            rect(mb, wi, 0, wi.len, O_B, O_W, 0, OLIME); parapet(mb, wi, 0, wi.len, O_W, O_WP, OLIME);
            singles(mb, wi, wi.len / 2, 1.1, O_B, 19, O_FH, 0.95, 2.45, OLIME, 0.2);
        }
        flat(mb, -OU, O_RV0, O_T1[0], O_RV1, O_B, TAR);                            // the recess's floor over the base
        // Madison Street: a solid bay at either corner, ten strips between
        strips(mb, wm, 0, L, O_B, 19, O_FH, Bays{L / 2 - 5 * O_PIT, L / 2 + 5 * O_PIT, 10}, OOFF, true);
        singles(mb, wm, 1.6, 1.2, O_B, 19, O_FH, 0.95, 2.45, OLIME, 0.2); singles(mb, wm, L - 1.6, 1.2, O_B, 19, O_FH, 0.95, 2.45, OLIME, 0.2);
        parapet(mb, wm, 0, L, O_W, O_WP, OLIME);
        // the alley: the limestone turned round the corner for a bay, then brick with windows; the lot line with the court
        rect(mb, wn, 0, 3.2, O_B, O_WP, 0, OLIME);
        strips(mb, wn, 3.2, L, O_B, 19, O_FH, Bays{3.2, L - 0.6, 10}, OBRK); parapet(mb, wn, 3.2, L, O_W, O_25, OBRICK);
        const double c0 = O_CV0 + OV, c1 = O_CV1 + OV;
        strips(mb, we, 0, c0, O_B, 19, O_FH, Bays{0.8, c0 - 0.8, 6}, OBRK); strips(mb, we, c1, D, O_B, 19, O_FH, Bays{c1 + 0.8, D - 0.8, 6}, OBRK);
        parapet(mb, we, 0, c0, O_W, O_25, OBRICK); parapet(mb, we, c1, D, O_W, O_25, OBRICK);
        for (int e = 0; e < 2; e++) {                                              // the court's sides
            const Wall wc = wall_out(O_T1[1], e ? O_CV1 : O_CV0, OU, e ? O_CV1 : O_CV0, 0, e ? -1 : 1);
            strips(mb, wc, 0, wc.len, O_B, 19, O_FH, Bays{0.5, wc.len - 0.5, 3}, OBRK); parapet(mb, wc, 0, wc.len, O_W, O_25, OBRICK);
        }
        flat(mb, O_T1[1], O_CV0, OU, O_CV1, O_B, TAR);
        // the 25th storey, set back 3.5 m from the two streets, and the roofs
        const double sb = 3.5;
        flat(mb, -OU, -OV, -OU + sb, O_RV0, O_W, TAR); flat(mb, -OU, O_RV1, -OU + sb, OV, O_W, TAR); flat(mb, -OU + sb, OV - sb, OU, OV, O_W, TAR);
        const Wall w25 = wall_out(-OU + sb, -OV, -OU + sb, OV, -1, 0), m25 = wall_out(-OU + sb, OV - sb, OU, OV - sb, 0, 1);
        rect(mb, w25, 0, r0, O_W, O_25, 0, OLIME); rect(mb, w25, r1, D, O_W, O_25, 0, OLIME); rect(mb, m25, 0, m25.len, O_W, O_25, 0, OLIME);
        punched_row(mb, w25, 0.8, r0 - 0.8, O_W + 0.95, O_W + 2.45, 2.6, 1.2, OLIME, 0.15); punched_row(mb, w25, r1 + 0.8, D - 0.8, O_W + 0.95, O_W + 2.45, 2.6, 1.2, OLIME, 0.15);
        punched_row(mb, m25, 0.8, m25.len - 0.8, O_W + 0.95, O_W + 2.45, 2.6, 1.2, OLIME, 0.15);
        for (int e = 0; e < 2; e++) { const Wall wi = wall_out(-OU + sb, e ? O_RV1 : O_RV0, O_T1[0], e ? O_RV1 : O_RV0, 0, e ? -1 : 1); if (wi.len > 0.05) rect(mb, wi, 0, wi.len, O_W, O_25, 0, OLIME); }
        flat(mb, -OU + sb, -OV, OU, O_T1[2], O_25 - 0.3, TAR); flat(mb, -OU + sb, O_T1[3], OU, OV - sb, O_25 - 0.3, TAR);
        flat(mb, O_T1[1], O_T1[2], OU, O_CV0, O_25 - 0.3, TAR); flat(mb, O_T1[1], O_CV1, OU, O_T1[3], O_25 - 0.3, TAR);
        flat(mb, -OU + sb, O_T1[2], O_T1[0], O_RV0, O_25 - 0.3, TAR); flat(mb, -OU + sb, O_RV1, O_T1[0], O_T1[3], O_25 - 0.3, TAR);
        // the penthouses against the tower's ends (the lidar: 86.4 to 87.5 m) [their walls ASSUMED brick]
        box(mb, -4.9, 9.3, -22.5, O_T1[2], O_25 - 0.3, 87.3, OBRICK, TAR); box(mb, -4.9, 10.0, O_T1[3], 22.0, O_25 - 0.3, 86.4, OBRICK, TAR);
    }
    // ---- the tower ----
    {
        // its first stage: on LaSalle Street from the base's roof in the recess (nine strips between the wings), elsewhere
        // from the main block's roof; on its long faces nine strips between two wide solid bays, each with its column of
        // single windows; on its ends five strips
        const Walls4 q = walls4(O_T1[0], O_T1[1], O_T1[2], O_T1[3]);
        const double ml = O_TC - O_T1[2];
        strips(mb, q.w, O_RV0 - O_T1[2], O_RV1 - O_T1[2], O_B, 19, O_FH, Bays{ml - 4.5 * O_PIT, ml + 4.5 * O_PIT, 9}, OOFF);
        strips(mb, q.e, O_CV0 - O_T1[2], O_CV1 - O_T1[2], O_B, 19, O_FH, Bays{ml - 3.5 * O_PIT, ml + 3.5 * O_PIT, 7}, OBRK);
        o_stage(mb, O_T1, O_W, 12, O_S1P, 9, 5, false);
        // the ledges, the second stage (eight storeys) and the third (five), the piers' heads
        flat(mb, O_T1[0], O_T1[2], O_T1[1], O_T1[3], O_S1, TAR);
        o_stage(mb, O_T2, O_S1, 8, O_S2P, 9, 4, false);
        flat(mb, O_T2[0], O_T2[2], O_T2[1], O_T2[3], O_S2, TAR);
        o_heads(mb, O_T2, O_S2P, O_S2 + 4.6, 9);
        o_stage(mb, O_T3, O_S2, 5, O_S3P, 9, 3, true);
        o_heads(mb, O_T3, O_S3P, O_S3P + 1.3, 9);
        // the penthouse on the roof (the lidar: 165.5 m, toward the south end)
        box(mb, -5.7, 1.3, -3.0, 12.2, O_S3, 165.5, OLIME, TAR);
    }
}
}   // namespace

void field_onelasalle_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    GT = 1.0;
    if (m.kind == MODEL_FIELD_BUILDING) field(mb); else one_lasalle(mb);
}
