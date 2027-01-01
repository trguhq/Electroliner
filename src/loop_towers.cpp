// The Pittsfield Building (1927) and the Carbide and Carbon Building (1929) as they stood in June 1950 (MODEL_PITTSFIELD,
// MODEL_CARBIDE): two towers of the Loop's north-east quarter, the one hard by the Wabash Avenue 'L' on which the North
// Shore's trains came round the Loop, the other a block east of the 'L' at Lake and Wabash.
//  - The Pittsfield Building (Graham, Anderson, Probst & White, Alfred Shaw designing; built November 1926 to October 1927 for
//    the Marshall Field estate), 55 E. Washington Street at the south-east corner of Wabash Avenue: a base of 21 storeys over
//    the whole lot, 162 ft on Washington Street and 120 ft on Wabash, round a closed light court, and a tower of 17 storeys
//    more rising sheer from the Washington Street front, its east and west sides set back at the 35th and 38th floors, a
//    gabled top floor and a pyramid of copper weathered green with the boiler stack's lantern on its top, 557 ft above the
//    sidewalk; black granite on the ground storey, gray terra cotta over it, the windows in recessed strips between
//    projecting piers, Gothic ornament at the five lowest storeys, the setbacks' parapets and the top. From the Commission on
//    Chicago Landmarks' report (2001-02, with the firm's plans of 1933 and photographs of 1927), the National Register's Loop
//    Retail Historic District (1998), the Chicago Tribune of 28 May 1926, 20 November 1927 and 7 February 1959 (as quoted by
//    Chicagology), photographs of 2005 to 2024 (Wikimedia Commons) and OpenStreetMap's outline (way 124865459).
//  - The Carbide and Carbon Building (Burnham Brothers, 1929), 230 N. Michigan Avenue at the south-west corner of South Water
//    Street: a base of 23 storeys, 84 ft on Michigan Avenue and 131 1/2 ft on South Water Street, and at its north-east corner
//    a tower of 15 storeys more, a crown of gold-trimmed setbacks and the fifty-foot campanile, 503 ft; polished black granite
//    on the three lowest storeys, dark green terra cotta over them, gold terra cotta on the piers, the crown and the campanile.
//    From the Commission's report (1989, 1996), the Chicago Tribune of 30 January 1927 and 13 May 1928 (Chicagology), the
//    architects' elevations of the tower and the entrance (1928), photographs of 1929 to 2020 (Paschen Brothers, Chicago
//    Architectural Photographing Co., Wikimedia Commons) and OpenStreetMap's outline (way 147400407). In about 1950 a slender
//    mast stood on the campanile (photographs of the Archie family, 1950, and of 1951).
// Night: the rooms' windows light one by one, the shops and lobbies at dusk, the Pittsfield's arcade lamps over the sidewalk.
// The Carbide's crown and campanile floodlit, by the rule the skyline's towers follow (floodlit if it ever was): lit when new
// (The American Architect, December 1929), its use in 1950 not verified (FLOODLIT below). docs/DATA.md says what is ESTIMATED
// and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the street fronts, the crowns' detail; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// a flat face, its normal from its diagonals, turned to look along `want`; nl 2: a surface a lamp lights (gfx.h)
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
// a triangle in the wall's plane (a gable's face), d out of it
void wtri(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double s2, double y2, double d, Col c) {
    tri(mb, w.W(s0, y0, d), w.W(s1, y1, d), w.W(s2, y2, d), c, w.n);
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
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side n
void text3(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, const char* s, double height, double th, double gap, Col c, double nl = 1) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    double pen = -W / 2;
    for (const char* p = s; *p; p++) {
        const char* g = glyph(*p, w); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu = pen + (g[0] - 'a') / 2.0 * un, gv = -height / 2 + (g[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto Q = [&](double a, double b) { return o + r * a + u * b; };
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n, nl);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}
// lettering on a wall, centred at (s, y), d out of it, reading left to right as one faces the wall from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d, double nl = 1) {
    const V3 right = cross(w.n * -1.0, UP);         // to one's right, facing the wall (looking along -n)
    text3(mb, w.W(s, y, d), right, UP, w.n, str, height, th, gap, c, nl);
}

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

// ---- the face of a tall building: piers full height, the windows in recessed strips between them ----
// Window columns: the centres along the wall, each w wide.
struct Cols { double c[64]; int n; double w; };
// nb bays across s0..s1 (a pier pw wide on each bay line, half of it at the ends), per windows to a bay (two: a pair either
// side of a mullion mw wide); the windows fill the bay between its piers
Cols cols(double s0, double s1, int nb, int per, double pw, double mw) {
    Cols r; r.n = 0; const double bw = (s1 - s0) / nb;
    r.w = per == 2 ? (bw - pw - mw) / 2 : bw - pw;
    for (int b = 0; b < nb && r.n < 62; b++) {
        const double bc = s0 + (b + 0.5) * bw;
        if (per == 1) r.c[r.n++] = bc;
        else { r.c[r.n++] = bc - (r.w + mw) / 2; r.c[r.n++] = bc + (r.w + mw) / 2; }
    }
    return r;
}
// a single window centred on each of the n places given (as cols, for a face of irregular bays)
Cols cols_at(const double* c, int n, double w) { Cols r; r.n = n < 62 ? n : 62; r.w = w; for (int i = 0; i < r.n; i++) r.c[i] = c[i]; return r; }
// Storeys of windows on a face, the pier-and-spandrel way. The wall's face (d0 out of the plane) stands between the window
// strips from s0 to s1; the strips run the full height from y0, n storeys fh high, `rec` deep; in each storey the spandrel
// from the floor to the sill (wy0) and from the head (wy1) up to the next sill, the glass between them a little further in,
// the double-hung sashes' meeting rail across it. Only the columns whose centres lie between s0 and s1. `orn`: 1 a sunk
// panel on each spandrel, 2 its panel ribbed (Gothic), 3 a boss of gold (the Carbide's). Far off the strips lie in the face,
// all glass, three storeys to a pane, so the lit rooms show as blocks.
void storeys(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int n, double fh, const Cols& cl, double wy0, double wy1,
             double rec, Col wallc, Col span, int id, double share, double d0 = 0, int orn = 0, Col ornc = Col{0, 0, 0, 255}) {
    if (n <= 0) return;
    const double y1 = y0 + n * fh, hw = cl.w / 2;
    double s = s0;
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw;
        if (a > s + 1e-6) rect(mb, w, s, a, y0, y1, d0, wallc);
        s = cl.c[i] + hw;
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, y0, y1, d0, wallc);
    const double dr = CLOSE ? d0 - rec : d0;
    const int step = CLOSE ? 1 : 3;
    const Col sash = scale(span, 0.42);
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw, b = cl.c[i] + hw;
        if (CLOSE) {
            face(mb, w.W(a, y0, d0), w.W(a, y1, d0), w.W(a, y1, dr), w.W(a, y0, dr), scale(wallc, 0.80), w.t);
            face(mb, w.W(b, y0, d0), w.W(b, y1, d0), w.W(b, y1, dr), w.W(b, y0, dr), scale(wallc, 0.80), w.t * -1.0);
            face(mb, w.W(a, y1, d0), w.W(b, y1, d0), w.W(b, y1, dr), w.W(a, y1, dr), scale(wallc, 0.6), UP * -1.0);
            face(mb, w.W(a, y0, d0), w.W(b, y0, d0), w.W(b, y0, dr), w.W(a, y0, dr), scale(wallc, 1.02), UP);
        }
        if (!CLOSE) {           // far off: the strip all glass, a pane to every three storeys (the spandrels too small to show)
            for (int j = 0; j < n; j += step) {
                const int k = j + step - 1 < n ? j + step - 1 : n - 1;
                rect(mb, w, a, b, y0 + j * fh, y0 + (k + 1) * fh, dr, office(id, i, j, share));
            }
            continue;
        }
        double yb = y0;
        for (int j = 0; j < n; j += step) {
            const int k = j + step - 1 < n ? j + step - 1 : n - 1;
            const double g0 = y0 + j * fh + wy0, g1 = y0 + k * fh + wy1;
            if (g0 > yb + 1e-6) {
                rect(mb, w, a, b, yb, g0, dr, span);
                if (CLOSE && orn && g0 - yb > 0.5) {
                    const double m = 0.12, p0 = yb + m, p1 = g0 - m;
                    if (orn == 1) rect(mb, w, a + m, b - m, p0, p1, dr + 0.03, scale(span, 1.10));
                    else if (orn == 2) for (int r = 1; r <= 3; r++) { const double x = a + (b - a) * r / 4; block(mb, w, x - 0.05, x + 0.05, p0, p1, dr, dr + 0.07, scale(span, 1.18), false); }
                    else { const double x = (a + b) / 2, hy = (p0 + p1) / 2; block(mb, w, x - 0.16, x + 0.16, hy - 0.16, hy + 0.16, dr, dr + 0.06, ornc, true); }
                }
            }
            rect(mb, w, a, b, g0, g1, dr - (CLOSE ? 0.06 : 0), office(id, i, j, share));
            if (CLOSE) { const double ym = (g0 + g1) / 2; rect(mb, w, a, b, ym - 0.035, ym + 0.035, dr - 0.03, sash); }
            yb = g1;
        }
        if (y1 > yb + 1e-6) rect(mb, w, a, b, yb, y1, dr, span);
    }
}

// ---- roofs and Gothic ornament ----
// the point of the frame a wall's point stands over: (u, v)
void uv_of(const Wall& w, double s, double d, double& u, double& v) { const V3 p = w.W(s, 0, d) - C; u = dot(p, E); v = dot(p, S); }
// a truncated pyramid (a hipped roof to a level top): from the rectangle u0..u1 by v0..v1 at y0 up to tu0..tu1 by tv0..tv1
// at y1; close to, each face in nr rows of nc panels a shade lighter and darker by turns (the copper's seams and weathering)
void pyramid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double tu0, double tu1, double tv0, double tv1, double y1,
             Col c, int nr, int nc, bool top) {
    const double bu[4] = {u0, u1, u1, u0}, bv[4] = {v0, v0, v1, v1}, tu[4] = {tu0, tu1, tu1, tu0}, tv[4] = {tv0, tv0, tv1, tv1};
    const V3 outs[4] = {S * -1.0, E, S, E * -1.0}; const double sh[4] = {0.97, 1.0, 0.92, 0.88};
    if (!CLOSE) { nr = 1; nc = 1; }
    for (int k = 0; k < 4; k++) {
        const int k1 = (k + 1) % 4;
        const V3 a = P(bu[k], bv[k], y0), b = P(bu[k1], bv[k1], y0), d = P(tu[k], tv[k], y1), e = P(tu[k1], tv[k1], y1);
        const V3 want = outs[k] + UP * 0.4;
        for (int r = 0; r < nr; r++)
            for (int q = 0; q < nc; q++) {
                const double r0 = (double)r / nr, r1 = (double)(r + 1) / nr, q0 = (double)q / nc, q1 = (double)(q + 1) / nc;
                auto L = [&](double rr, double qq) { return mix(mix(a, b, qq), mix(d, e, qq), rr); };
                const double f = nr > 1 ? ((r + q) % 2 ? 1.05 : 0.95) * (0.97 + 0.06 * hash2(k * 97 + r, q + SEED)) : 1.0;
                face(mb, L(r0, q0), L(r0, q1), L(r1, q1), L(r1, q0), scale(c, sh[k] * f), want);
            }
    }
    if (top) face(mb, P(tu0, tv0, y1), P(tu1, tv0, y1), P(tu1, tv1, y1), P(tu0, tv1, y1), scale(c, 0.8), UP);
}
// a square pinnacle centred at (u, v): its shaft w square from y0 to y1, a pyramidal spirelet to yt; close to, a little gable
// each way at the spirelet's foot
void pinnacle(MeshBuilder& mb, double u, double v, double w, double y0, double y1, double yt, Col c, double nl = 1) {
    box(mb, u - w / 2, u + w / 2, v - w / 2, v + w / 2, y0, y1, c, c, nl);
    const double h = w / 2 + 0.04;
    const V3 a = P(u - h, v - h, y1), b = P(u + h, v - h, y1), cc = P(u + h, v + h, y1), d = P(u - h, v + h, y1), apex = P(u, v, yt);
    tri(mb, a, b, apex, scale(c, 0.95), S * -1.0, nl); tri(mb, b, cc, apex, c, E, nl); tri(mb, cc, d, apex, scale(c, 0.9), S, nl); tri(mb, d, a, apex, scale(c, 0.86), E * -1.0, nl);
    if (CLOSE && yt - y1 > 0.6) for (int k = 0; k < 4; k++) {
        const double ang = PI / 2 * k; const V3 o = H(m_cos(ang), m_sin(ang)), side = H(-m_sin(ang), m_cos(ang));
        const V3 base = P(u, v, y1) + o * h;
        tri(mb, base - side * h, base + side * h, base + UP * (w * 0.75), c, o, nl);
    }
}
// a pinnacle standing on a wall's top: at s along it, d out of its face
void wall_pinnacle(MeshBuilder& mb, const Wall& w, double s, double d, double wd, double y0, double y1, double yt, Col c) {
    double u, v; uv_of(w, s, d, u, v); pinnacle(mb, u, v, wd, y0, y1, yt, c);
}
// a parapet on the wall's top at y: the face carried up h, its coping a little proud, its back toward the roof
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h, Col c, Col cope, double th = 0.45) {
    rect(mb, w, s0, s1, y, y + h - 0.22, 0, c);
    block(mb, w, s0, s1, y + h - 0.22, y + h, -th, 0.10, cope, CLOSE);
    if (CLOSE) face(mb, w.W(s0, y, -th), w.W(s1, y, -th), w.W(s1, y + h - 0.22, -th), w.W(s0, y + h - 0.22, -th), scale(c, 0.78), w.n * -1.0);
}
// a Gothic gable standing up from a wall's top at y0: centred at s, hw half wide, its apex `rise` over y0; a slab from the
// face d0 back `th`, its coping along the slopes; close to, crockets up the slopes and a finial on the apex
void gable(MeshBuilder& mb, const Wall& w, double s, double hw, double y0, double rise, double d0, double th, Col c, Col cope) {
    const double ya = y0 + rise, db = d0 - th;
    wtri(mb, w, s - hw, y0, s + hw, y0, s, ya, d0, c);
    tri(mb, w.W(s - hw, y0, db), w.W(s + hw, y0, db), w.W(s, ya, db), scale(c, 0.8), w.n * -1.0);
    face(mb, w.W(s - hw, y0, d0 + 0.06), w.W(s, ya, d0 + 0.06), w.W(s, ya, db), w.W(s - hw, y0, db), cope, UP * hw + w.t * -rise);
    face(mb, w.W(s + hw, y0, d0 + 0.06), w.W(s, ya, d0 + 0.06), w.W(s, ya, db), w.W(s + hw, y0, db), scale(cope, 0.92), UP * hw + w.t * rise);
    if (!CLOSE) return;
    const int n = (int)(rise / 0.75);
    for (int i = 1; i < n; i++) for (int e = -1; e <= 1; e += 2) {          // the crockets: little leaves standing up off the slopes
        const double f = (double)i / n, cs = s + e * hw * (1 - f), cy = y0 + rise * f;
        tri(mb, w.W(cs, cy, d0 - 0.05), w.W(cs + e * 0.16, cy + 0.06, d0 - 0.05), w.W(cs + e * 0.02, cy + 0.34, d0 - 0.05), scale(cope, 1.05), w.n);
    }
    wall_pinnacle(mb, w, s, d0 - th / 2, 0.32, ya - 0.3, ya + 0.35, ya + 1.15, cope);
}
// a pointed (lancet) window: the glass in a recess from y0 to the springing ys, its head a triangle to the apex ya, the
// reveals; the wall about it is the caller's (a hole left from y0 to ya)
void lancet(MeshBuilder& mb, const Wall& w, double s, double hw, double y0, double ys, double ya, double in, Col wallc, Col g) {
    rect(mb, w, s - hw, s + hw, y0, ys, -in, g);
    tri(mb, w.W(s - hw, ys, -in), w.W(s + hw, ys, -in), w.W(s, ya, -in), g, w.n);
    tri(mb, w.W(s - hw, ya, 0), w.W(s - hw, ys, 0), w.W(s, ya, 0), wallc, w.n);         // the wall's face over the head's slopes
    tri(mb, w.W(s + hw, ya, 0), w.W(s, ya, 0), w.W(s + hw, ys, 0), wallc, w.n);
    if (!CLOSE) return;
    face(mb, w.W(s - hw, y0, 0), w.W(s - hw, ys, 0), w.W(s - hw, ys, -in), w.W(s - hw, y0, -in), scale(wallc, 0.78), w.t);
    face(mb, w.W(s + hw, y0, 0), w.W(s + hw, ys, 0), w.W(s + hw, ys, -in), w.W(s + hw, y0, -in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(s - hw, ys, 0), w.W(s, ya, 0), w.W(s, ya, -in), w.W(s - hw, ys, -in), scale(wallc, 0.62), UP * -1.0 + w.t);
    face(mb, w.W(s + hw, ys, 0), w.W(s, ya, 0), w.W(s, ya, -in), w.W(s + hw, ys, -in), scale(wallc, 0.62), UP * -1.0 - w.t);
    face(mb, w.W(s - hw, y0, 0), w.W(s + hw, y0, 0), w.W(s + hw, y0, -in), w.W(s - hw, y0, -in), scale(wallc, 1.02), UP);
}
}   // namespace

// ============================================================================================================================
// The Pittsfield Building
// ============================================================================================================================
namespace {
// The frame: u east along Washington Street, v south along Wabash Avenue, centred on the lot (OpenStreetMap's outline, 50.2 by
// 36.2 m: 162 by 120 ft in the Tribune of 1959). Columns on 16-ft centres (the landmark report): bays of 5.0 m along
// Washington Street, ten of them, and seven of 5.15 m along Wabash Avenue; a pair of double-hung windows to each bay between
// the projecting piers. Storeys [estimated]: the ground storey 5.5 m, four shop storeys of 3.9 m round the rotunda (the first
// five floors were built for shops), office storeys of 3.7 m: the base's roof at 80.3 m (264 ft, the zoning's limit at the
// street line), the 35th floor at 128.4 m, the 38th at 139.5 m.
const double PU = 25.1, PV = 18.075;
const double P_G = 5.5, P_SH = 3.9, P_6 = P_G + 4 * P_SH, P_FH = 3.7, P_TOP = P_6 + 16 * P_FH;
const double P_T35 = P_TOP + 13 * P_FH, P_T38 = P_TOP + 16 * P_FH;
const double P_EAVE = P_T38 + 7.4, P_PYR = P_EAVE + 14.7, P_TIP = 169.8;
// The tower (the firm's typical tower floor plan, 1933): four bays of the Washington Street front, 21.3 m, its face that
// front's; 16.8 m (55 ft) deep; its east and west faces standing out 2.1 m (7 ft) over the middle 10.7 m (35 ft) up to the
// 35th floor; the top stage, the 38th floor and the gabled attic, 17.7 by 12.5 m about the tower's middle [estimated from
// photographs].
const double TU = 10.65, TV0 = -PV, TV1 = -PV + 16.8, TPU = TU + 2.1, TPV0 = -PV + 2.95, TPV1 = -PV + 13.65;
const double KU = 8.85, KVC = (TV0 + TV1) / 2, KV = 6.25;
// the light court over the rotunda (the typical floor plan): 21.2 m by 12.8 m, from the tower's south face to 6.6 m short of
// the south wall
const double LCU = 10.6, LCV0 = TV1, LCV1 = 11.5;
const Col PTC = K(0.66, 0.65, 0.61), PTC_L = K(0.72, 0.71, 0.67), PSPAN = K(0.55, 0.545, 0.515), PGRAN = K(0.105, 0.105, 0.115),
          PBRZ = K(0.27, 0.21, 0.13), PCOP = K(0.30, 0.48, 0.41), PMARB = K(0.43, 0.19, 0.16), PTAR = K(0.24, 0.235, 0.22),
          PBRICK = K(0.45, 0.33, 0.27);
int PSEQ = 0;     // numbers the faces for the lit rooms' pattern

// The ground storey of a street front, from s0 along nb bays of bw: polished black granite piers on the bay lines (pw wide,
// standing a little proud), between them the shop windows set back over granite bulkheads, bronze frames, transoms with
// bronze grilles of hard-edged Gothic tracery, a bronze sign band. `door`: the bays that are the building's entrances (their
// vestibules lined in red Verona marble, revolving doors at the back under a bronze transom, lamps either side).
void p_shops(MeshBuilder& mb, const Wall& w, double s0, int nb, double bw, double pw, const int* door, int nd) {
    const int id = PSEQ++;
    if (!CLOSE) {                                                            // far off: the granite, a pane of glass to each bay
        rect(mb, w, s0 - 0.1, s0 + nb * bw + 0.1, FY, P_G, 0, PGRAN);
        for (int b = 0; b < nb; b++) rect(mb, w, s0 + b * bw + pw / 2, s0 + (b + 1) * bw - pw / 2, 0.55, 4.4, 0.05, shopglass(hash2(id * 37 + b, SEED + 11)));
        return;
    }
    for (int b = 0; b <= nb; b++) {                                          // the piers
        const double x = s0 + b * bw, a = b == 0 ? x - 0.1 : x - pw / 2, c = b == nb ? x + 0.1 : x + pw / 2;
        block(mb, w, a, c, FY, P_G, 0, 0.06, PGRAN, false);
    }
    for (int b = 0; b < nb; b++) {
        const double a = s0 + b * bw + pw / 2, c = s0 + (b + 1) * bw - pw / 2;
        bool isdoor = false; for (int k = 0; k < nd; k++) if (door[k] == b) isdoor = true;
        if (isdoor) {
            const double top = 4.4, in = 1.5;
            rect(mb, w, a, c, top, P_G, 0, PGRAN);
            opening(mb, w, a, c, FY, top, in, PMARB, A(K(0.13, 0.12, 0.10), 0.02));      // the vestibule, lit from the lobby
            if (!CLOSE) continue;
            const double m = (a + c) / 2;
            for (int e = -1; e <= 1; e += 2) {                                 // two revolving doors: their drums' bronze, the leaves' glass
                const double dc = m + e * (c - a) / 4;
                block(mb, w, dc - 0.95, dc + 0.95, 0, 2.6, -in, -in + 0.06, A(K(0.15, 0.14, 0.12), 0.02), false);
                block(mb, w, dc - 1.0, dc + 1.0, 2.6, 2.85, -in, -in + 0.25, PBRZ, true);
                for (int q = -1; q <= 1; q++) rect(mb, w, dc + q * 0.9 - 0.04, dc + q * 0.9 + 0.04, 0, 2.6, -in + 0.08, PBRZ);
            }
            rect(mb, w, a, c, 2.85, top, -in + 0.02, A(K(0.14, 0.13, 0.11), 0.02));      // the transom's glass, and its grille
            for (double x = a + 0.25; x < c - 0.1; x += 0.3) rect(mb, w, x - 0.025, x + 0.025, 2.85, top, -in + 0.06, PBRZ);
            for (int e = -1; e <= 1; e += 2) {                                 // a bronze lantern on each pier
                const double x = e < 0 ? a - pw / 2 : c + pw / 2;
                block(mb, w, x - 0.17, x + 0.17, 2.7, 3.5, 0.06, 0.42, PBRZ, true);
                rect(mb, w, x - 0.12, x + 0.12, 2.8, 3.4, 0.43, LAMPW);
            }
            continue;
        }
        const double h = hash2(id * 37 + b, SEED + 11);
        block(mb, w, a, c, FY, 0.55, -0.32, -0.25, PGRAN, false);              // the bulkhead
        rect(mb, w, a, c, 0.55, 3.45, -0.32, shopglass(h));                    // the display window
        rect(mb, w, a, c, 3.6, 4.55, -0.32, scale(shopglass(h), 0.85));        // the transom's glass
        rect(mb, w, a, c, 4.55, P_G, -0.25, scale(PBRZ, 0.8));                 // the sign band
        if (!CLOSE) continue;
        face(mb, w.W(a, 0.55, 0), w.W(a, P_G, 0), w.W(a, P_G, -0.32), w.W(a, 0.55, -0.32), scale(PGRAN, 1.2), w.t);
        face(mb, w.W(c, 0.55, 0), w.W(c, P_G, 0), w.W(c, P_G, -0.32), w.W(c, 0.55, -0.32), scale(PGRAN, 1.2), w.t * -1.0);
        block(mb, w, a, c, 3.45, 3.6, -0.32, -0.22, PBRZ, true);               // the frame's head
        for (int q = 1; q < 3; q++) { const double x = a + (c - a) * q / 3; rect(mb, w, x - 0.035, x + 0.035, 0.55, 3.45, -0.29, PBRZ); }
        for (double x = a + 0.18; x < c - 0.1; x += 0.28) rect(mb, w, x - 0.022, x + 0.022, 3.6, 4.55, -0.29, PBRZ);   // the grille's mullions
        for (int r = 0; r < 2; r++) { const double y = 3.92 + r * 0.32; rect(mb, w, a, c, y - 0.025, y + 0.025, -0.29, PBRZ); }
    }
}
// The arcade over the sidewalk at the head of the ground storey (the landmark report's photographs): a band of terra cotta
// standing out over the shop fronts, a pointed arch to every 1.25 m along it and from the foot of each arch's pier a pendant
// with a lamp, lit at dusk.
void p_arcade(MeshBuilder& mb, const Wall& w, double s0, double s1) {
    const double y0 = P_G - 0.15, y1 = P_G + 0.75, out = 0.55;
    block(mb, w, s0, s1, y0, y1, 0, out, PTC_L, true);
    if (!CLOSE) return;
    const int n = (int)((s1 - s0) / 1.25 + 0.5); const double st = (s1 - s0) / n;
    for (int i = 0; i < n; i++) {
        const double a = s0 + i * st, b = a + st, m = (a + b) / 2;
        wtri(mb, w, a + 0.12, y0 + 0.05, b - 0.12, y0 + 0.05, m, y1 - 0.12, out + 0.02, scale(PTC, 0.82));      // the arch's sunk field
        wtri(mb, w, m - 0.12, y0 + 0.05, m + 0.12, y0 + 0.05, m, y0 + 0.5, out + 0.035, PTC_L);                  // its mullion's foot
    }
    for (int i = 0; i <= n; i++) {
        const double x = s0 + i * st;
        block(mb, w, x - 0.09, x + 0.09, y0 - 0.42, y0, out - 0.28, out - 0.06, PTC_L, true);                     // the pendant
        block(mb, w, x - 0.08, x + 0.08, y0 - 0.66, y0 - 0.42, out - 0.25, out - 0.09, LAMPW, true);              // its lamp's globe
    }
}
// the parapet over the base's 21st floor and the tower's setbacks: Gothic, a little pinnacle over every pier (`pins` along the
// wall) and a taller one at a corner (cornerA at s0, cornerB at s1)
void p_parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h, const double* pins, int np, bool cornerA, bool cornerB) {
    parapet(mb, w, s0, s1, y, h, PTC, PTC_L, 0.4);
    if (CLOSE) for (int i = 0; i < np; i++) if (pins[i] > s0 + 0.3 && pins[i] < s1 - 0.3) {
        wall_pinnacle(mb, w, pins[i], -0.1, 0.5, y + h - 0.2, y + h + 0.9, y + h + 1.9, PTC_L);
        block(mb, w, pins[i] - 0.28, pins[i] + 0.28, y, y + h - 0.2, 0, 0.12, PTC_L, false);
    }
    if (!CLOSE) return;                                                      // (far off the pinnacles are too small to show)
    if (cornerA) wall_pinnacle(mb, w, s0 + 0.45, -0.45, 0.95, y, y + h + 1.9, y + h + 4.0, PTC_L);
    if (cornerB) wall_pinnacle(mb, w, s1 - 0.45, -0.45, 0.95, y, y + h + 1.9, y + h + 4.0, PTC_L);
}
void pittsfield(MeshBuilder& mb) {
    PSEQ = 0;
    const double sh = 0.22;                   // the share of the offices lit after dark (some doctors kept evening hours)
    // ---- the base: 21 storeys over the lot ----
    const Wall wn = wall_out(-PU, -PV, PU, -PV, 0, -1);      // Washington Street (north), s from the Wabash Avenue corner
    const Wall wwb = wall_out(-PU, -PV, -PU, PV, -1, 0);     // Wabash Avenue (west), s from the Washington Street corner
    const Wall we = wall_out(PU, -PV, PU, PV, 1, 0);         // Garland Court (east), s from the north
    const Wall ws = wall_out(-PU, PV, PU, PV, 0, 1);         // the south wall, over the five storeys next door, s from the west
    const double BNS = 5.0, BEW = 5.15;                      // the bays
    const Cols cn = CLOSE ? cols(0.1, 50.1, 10, 2, 1.3, 0.4) : cols(0.1, 50.1, 10, 1, 1.3, 0);
    const Cols ce = CLOSE ? cols(0.05, 36.1, 7, 2, 1.3, 0.4) : cols(0.05, 36.1, 7, 1, 1.3, 0);
    const double sT0 = PU - TU, sT1 = PU + TU;               // the tower's face on Washington Street (s)
    // the ground storey: the shops and the two entrances, on Washington Street (its middle two bays) and on Wabash Avenue (the
    // sixth bay from Washington Street, the plan's)
    { const int dn[2] = {4, 5}; p_shops(mb, wn, 0.1, 10, BNS, 1.3, dn, 2); }
    { const int dw[1] = {5}; p_shops(mb, wwb, 0.05, 7, BEW, 1.3, dw, 1); }
    // Garland Court: the granite turns the corner for a bay; then the alley's wall, its freight door near the south end
    {
        const int id = PSEQ++;
        block(mb, we, 0, BEW + 0.6, FY, P_G, 0, 0.06, PGRAN, false);
        rect(mb, we, BEW + 0.6, 36.15, FY, P_G, 0, scale(PTC, 0.85));
        opening(mb, we, 27.0, 30.6, 0, 4.2, 0.3, PTC, K(0.16, 0.15, 0.14));
        if (CLOSE) for (int i = 0; i < 4; i++) { const double x = 8.5 + i * 4.6; opening(mb, we, x, x + 1.6, 2.3, 4.6, 0.25, PTC, office(id, i, 0, 0.3)); }
    }
    rect(mb, ws, 0, 50.2, FY, P_6, 0, PBRICK);                       // the party wall, the neighbour against it
    p_arcade(mb, wn, 0.1, 50.1); p_arcade(mb, wwb, 0.05, 36.1);
    // the shop storeys (2 to 5) and the offices over them (6 to 21); on Washington Street the tower's storeys run on up
    // unbroken over its four bays
    storeys(mb, wn, 0, sT0, P_G, 4, P_SH, cn, 1.05, 3.45, 0.42, PTC, PSPAN, PSEQ++, 0.3, 0, 2);
    storeys(mb, wn, sT0, sT1, P_G, 4, P_SH, cn, 1.05, 3.45, 0.42, PTC, PSPAN, PSEQ++, 0.3, 0, 2);
    storeys(mb, wn, sT1, 50.2, P_G, 4, P_SH, cn, 1.05, 3.45, 0.42, PTC, PSPAN, PSEQ++, 0.3, 0, 2);
    storeys(mb, wn, 0, sT0, P_6, 16, P_FH, cn, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    storeys(mb, wn, sT0, sT1, P_6, 32, P_FH, cn, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    storeys(mb, wn, sT1, 50.2, P_6, 16, P_FH, cn, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    storeys(mb, wwb, 0, 36.15, P_G, 4, P_SH, ce, 1.05, 3.45, 0.42, PTC, PSPAN, PSEQ++, 0.3, 0, 2);
    storeys(mb, wwb, 0, 36.15, P_6, 16, P_FH, ce, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    storeys(mb, we, 0, 36.15, P_G, 4, P_SH, ce, 1.05, 3.45, 0.42, PTC, PSPAN, PSEQ++, 0.25, 0, 0);
    storeys(mb, we, 0, 36.15, P_6, 16, P_FH, ce, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    storeys(mb, ws, 0, 50.2, P_6, 16, P_FH, cn, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    // the Gothic dress of the five lowest storeys: on each street front's piers a shaft of tracery rising to a little gable
    // under the sixth floor's band; the band itself (a string course, the landmark report's photographs)
    const Wall* fronts[2] = {&wn, &wwb}; const double flen[2] = {50.2, 36.15}, fs0[2] = {0.1, 0.05}, fbw[2] = {BNS, BEW}; const int fnb[2] = {10, 7};
    for (int f = 0; f < 2; f++) {
        const Wall& w = *fronts[f];
        block(mb, w, 0, flen[f], P_6 - 0.45, P_6 - 0.05, 0, 0.16, PTC_L, true);
        if (!CLOSE) continue;
        for (int b = 0; b <= fnb[f]; b++) {
            const double x = fs0[f] + b * fbw[f];
            block(mb, w, x - 0.22, x + 0.22, P_G + 0.75, P_6 - 0.45, 0, 0.1, PTC_L, false);
            wtri(mb, w, x - 0.3, P_6 - 0.45, x + 0.3, P_6 - 0.45, x, P_6 + 0.45, 0.11, PTC_L);
        }
    }
    // the base's top: the parapet, a pinnacle over each pier and taller ones at the corners; on the south wall, over the
    // neighbour's roof, the building's name in the terra cotta (the landmark report's photograph)
    {
        double pn[12], pe[9];
        for (int b = 0; b <= 10; b++) pn[b] = 0.1 + b * BNS;
        for (int b = 0; b <= 7; b++) pe[b] = 0.05 + b * BEW;
        p_parapet(mb, wn, 0, sT0, P_TOP, 1.5, pn, 11, true, false);
        p_parapet(mb, wn, sT1, 50.2, P_TOP, 1.5, pn, 11, false, true);
        p_parapet(mb, wwb, 0, 36.15, P_TOP, 1.5, pe, 8, false, true);
        p_parapet(mb, we, 0, 36.15, P_TOP, 1.5, pe, 8, false, true);
        p_parapet(mb, ws, 0, 50.2, P_TOP, 1.5, pn, 11, false, false);
        const double a = 25.1 - 8.2, b = 25.1 + 8.2;                 // the name's panel, raised between two gabled piers
        rect(mb, ws, a, b, P_TOP + 1.3, P_TOP + 4.0, 0.04, PTC_L);
        face(mb, ws.W(a, P_TOP + 1.3, -0.4), ws.W(b, P_TOP + 1.3, -0.4), ws.W(b, P_TOP + 4.0, -0.4), ws.W(a, P_TOP + 4.0, -0.4), scale(PTC, 0.78), ws.n * -1.0);
        block(mb, ws, a, b, P_TOP + 4.0, P_TOP + 4.2, -0.45, 0.12, PTC_L, false);
        for (int e = 0; e < 2; e++) {
            const double x = e ? b : a;
            block(mb, ws, x - 0.45, x + 0.45, P_TOP - 1.0, P_TOP + 4.6, 0, 0.2, PTC_L, false);
            wtri(mb, ws, x - 0.5, P_TOP + 4.6, x + 0.5, P_TOP + 4.6, x, P_TOP + 5.7, 0.2, PTC_L);
        }
        letters(mb, ws, 25.1, P_TOP + 3.15, "PITTSFIELD", 1.0, 0.16, 1.2, scale(PTC, 0.55), 0.07);
        letters(mb, ws, 25.1, P_TOP + 1.85, "BUILDING", 1.0, 0.16, 1.2, scale(PTC, 0.55), 0.07);
    }
    // the roof round the light court, and the court: its walls with a band of windows to each storey, the rotunda's skylight
    flat(mb, -PU, LCV1, PU, PV, P_TOP, PTAR);
    flat(mb, -PU, -PV, -TU, LCV1, P_TOP, PTAR);
    flat(mb, TU, -PV, PU, LCV1, P_TOP, PTAR);
    flat(mb, -TU, LCV0, -LCU, LCV1, P_TOP, PTAR);
    flat(mb, LCU, LCV0, TU, LCV1, P_TOP, PTAR);
    if (CLOSE) {
        const Wall lc[4] = {wall_out(-LCU, LCV0, LCU, LCV0, 0, 1), wall_out(LCU, LCV0, LCU, LCV1, -1, 0), wall_out(LCU, LCV1, -LCU, LCV1, 0, -1), wall_out(-LCU, LCV1, -LCU, LCV0, 1, 0)};
        for (int k = 0; k < 4; k++) {
            rect(mb, lc[k], 0, lc[k].len, P_6, P_TOP, 0, PBRICK);
            for (int j = 0; j < 16; j++) { const double f = P_6 + j * P_FH; rect(mb, lc[k], 0.6, lc[k].len - 0.6, f + 0.9, f + 3.0, 0.03, office(90 + k, j, 0, 0.1)); }
            block(mb, lc[k], 0, lc[k].len, P_TOP, P_TOP + 1.0, -0.3, 0.0, PTC, false);
        }
        pyramid(mb, -LCU, LCU, LCV0, LCV1, P_6, -LCU + 3, LCU - 3, LCV0 + 3, LCV1 - 3, P_6 + 2.2, K(0.30, 0.33, 0.35), 1, 1, true);
    }

    // ---- the tower ----
    const Wall tsf = wall_out(-TU, TV1, TU, TV1, 0, 1);              // its south face, over the light court, s from the west
    const Wall tw = wall_out(-TU, TV0, -TU, TV1, -1, 0), te = wall_out(TU, TV0, TU, TV1, 1, 0);      // west and east, s from the north
    const Wall pw = wall_out(-TPU, TPV0, -TPU, TPV1, -1, 0), pe2 = wall_out(TPU, TPV0, TPU, TPV1, 1, 0);   // the projections' faces
    const double pv0 = TPV0 - TV0, pv1 = TPV1 - TV0;                  // the projection along the east and west faces (s)
    const Cols ct = CLOSE ? cols(0.1, 21.2, 4, 2, 1.3, 0.4) : cols(0.1, 21.2, 4, 1, 1.3, 0);     // the south face's, as the north's
    const Cols cp = CLOSE ? cols(0.35, 10.35, 2, 2, 1.3, 0.4) : cols(0.35, 10.35, 2, 1, 1.3, 0);  // a projection's face
    const double flank[2] = {pv0 / 2, (pv1 + 16.8) / 2};
    const Cols cf = cols_at(flank, 2, 1.45);
    storeys(mb, tsf, 0, 2 * TU, P_TOP, 16, P_FH, ct, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
    for (int e = 0; e < 2; e++) {
        const Wall& w = e ? te : tw; const Wall& pf = e ? pe2 : pw;
        storeys(mb, w, 0, pv0, P_TOP, 16, P_FH, cf, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
        storeys(mb, w, pv1, 16.8, P_TOP, 16, P_FH, cf, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
        Cols cpw = cp; for (int i = 0; i < cpw.n; i++) cpw.c[i] += pv0;
        storeys(mb, w, pv0, pv1, P_T35, 3, P_FH, cpw, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 2);
        storeys(mb, pf, 0, 10.7, P_TOP, 13, P_FH, cp, 0.9, 3.05, 0.42, PTC, PSPAN, PSEQ++, sh, 0, 1);
        // the projection's ends, and its top: a parapet with pinnacles at its outer corners
        const double uo = e ? TPU : -TPU, ui = e ? TU : -TU;
        const Wall en = wall_out(ui, TPV0, uo, TPV0, 0, -1), es = wall_out(ui, TPV1, uo, TPV1, 0, 1);
        rect(mb, en, 0, 2.1, P_TOP, P_T35, 0, PTC); rect(mb, es, 0, 2.1, P_TOP, P_T35, 0, PTC);
        flat(mb, e ? TU : -TPU, TPV0, e ? TPU : -TU, TPV1, P_T35, PTAR);
        const double pp[3] = {0.35, 5.35, 10.35};
        p_parapet(mb, pf, 0, 10.7, P_T35, 1.2, pp, 3, true, true);
        parapet(mb, en, 0, 2.1, P_T35, 1.2, PTC, PTC_L, 0.4); parapet(mb, es, 0, 2.1, P_T35, 1.2, PTC, PTC_L, 0.4);
    }
    // the shaft's top at the 38th floor: the parapet round it, pinnacles at the corners and over the piers
    {
        const Wall tnn = wall_out(-TU, TV0, TU, TV0, 0, -1);
        double ptn[5]; for (int b = 0; b <= 4; b++) ptn[b] = 0.65 + b * BNS;
        p_parapet(mb, tnn, 0, 2 * TU, P_T38, 1.3, ptn, 5, true, true);
        p_parapet(mb, tsf, 0, 2 * TU, P_T38, 1.3, ptn, 5, true, true);
        const double pf3[2] = {pv0, pv1};
        p_parapet(mb, tw, 0, 16.8, P_T38, 1.3, pf3, 2, false, false);
        p_parapet(mb, te, 0, 16.8, P_T38, 1.3, pf3, 2, false, false);
        flat(mb, -TU, TV0, TU, TV1, P_T38, PTAR);
    }
    // ---- the top stage: the 38th floor and the gabled attic, three gables on Washington Street and to the south, one to east
    // and west, each over a column of windows with a lancet in the gable; pinnacles at the corners ----
    {
        const double u0 = -KU, u1 = KU, v0 = KVC - KV, v1 = KVC + KV, yb = P_T38, ye = P_EAVE;
        const Wall kw[4] = {wall_out(u0, v0, u1, v0, 0, -1), wall_out(u1, v0, u1, v1, 1, 0), wall_out(u1, v1, u0, v1, 0, 1), wall_out(u0, v1, u0, v0, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = kw[k]; const double L = w.len, m = L / 2;
            const bool longf = k % 2 == 0;
            double gs[3]; int ng = 0;
            if (longf) { gs[0] = m - 5.0; gs[1] = m; gs[2] = m + 5.0; ng = 3; } else { gs[0] = m; ng = 1; }
            double xs[3]; int nx = 0;                                  // the window columns, in order along the wall
            if (longf) { for (int i = 0; i < 3; i++) xs[nx++] = gs[i]; } else { xs[nx++] = m - 3.6; xs[nx++] = m; xs[nx++] = m + 3.6; }
            double sprev = 0;
            for (int i = 0; i < nx; i++) {
                const double hw = 0.75, x = xs[i];
                const bool under = longf || i == 1;                      // under a gable: a lancet in it over the window
                if (x - hw > sprev) rect(mb, w, sprev, x - hw, yb, ye, 0, PTC);
                rect(mb, w, x - hw, x + hw, yb, yb + 0.9, -0.3, PSPAN);
                rect(mb, w, x - hw, x + hw, yb + 0.9, yb + 3.0, -0.36, office(PSEQ, k, i, sh));
                rect(mb, w, x - hw, x + hw, yb + 3.0, yb + 4.3, -0.3, PSPAN);
                if (under) lancet(mb, w, x, hw, yb + 4.3, ye - 1.3, ye, 0.36, PTC, office(PSEQ + 1, k, i, sh * 0.6));
                else { rect(mb, w, x - hw, x + hw, yb + 4.3, yb + 6.2, -0.36, office(PSEQ + 1, k, i, sh)); rect(mb, w, x - hw, x + hw, yb + 6.2, ye, 0, PTC); }
                if (CLOSE) for (int e = -1; e <= 1; e += 2) {
                    const double xe = x + e * hw;
                    face(mb, w.W(xe, yb, 0), w.W(xe, yb + 4.3, 0), w.W(xe, yb + 4.3, -0.36), w.W(xe, yb, -0.36), scale(PTC, 0.8), w.t * (double)-e);
                }
                sprev = x + hw;
            }
            if (L > sprev) rect(mb, w, sprev, L, yb, ye, 0, PTC);
            block(mb, w, 0, L, ye - 0.35, ye, 0, 0.18, PTC_L, true);                     // the cornice under the eaves
            for (int g = 0; g < ng; g++) gable(mb, w, gs[g], 1.65, ye - 0.35, 4.1, 0.18, 0.7, PTC, PTC_L);
            // between the gables, the dark panels the photographs show (blind panels or louvres)
            if (longf && CLOSE) for (int g = 0; g + 1 < ng; g++) rect(mb, w, (gs[g] + gs[g + 1]) / 2 - 0.55, (gs[g] + gs[g + 1]) / 2 + 0.55, yb + 1.2, ye - 1.2, 0.02, K(0.30, 0.31, 0.30));
        }
        PSEQ += 2;
        // the corners: a pinnacle at each (the photographs' carved corner ornaments)
        const double cu[4] = {u0, u1, u1, u0}, cv[4] = {v0, v0, v1, v1};
        if (CLOSE) for (int k = 0; k < 4; k++) pinnacle(mb, cu[k], cv[k], 0.8, ye - 0.35, ye + 1.0, ye + 2.4, PTC_L);
        // ---- the pyramid: copper weathered green, its hips crocketed, dormers with little gables, a pinnacle at each top
        // corner, and on its top the lantern round the boiler stack ----
        const double inset = 0.25, tq = 1.7;
        pyramid(mb, u0 + inset, u1 - inset, v0 + inset, v1 - inset, ye - 0.2, -tq, tq, KVC - tq, KVC + tq, P_PYR, PCOP, 12, 9, true);
        if (CLOSE) {
            const double bu[4] = {u0 + inset, u1 - inset, u1 - inset, u0 + inset}, bv[4] = {v0 + inset, v0 + inset, v1 - inset, v1 - inset};
            const double tu4[4] = {-tq, tq, tq, -tq}, tv4[4] = {KVC - tq, KVC - tq, KVC + tq, KVC + tq};
            for (int k = 0; k < 4; k++) {                                                 // crockets up the hips
                const V3 a = P(bu[k], bv[k], ye - 0.2), b = P(tu4[k], tv4[k], P_PYR);
                const V3 out = normalize(H(bu[k] - tu4[k], bv[k] - tv4[k]));
                const V3 side = cross(UP, out);
                for (int i = 1; i < 11; i++) {
                    const V3 p = mix(a, b, i / 11.0);
                    tri(mb, p, p + out * 0.45 + UP * 0.1, p + UP * 0.55, scale(PCOP, 1.1), side);
                    tri(mb, p, p + out * 0.45 + UP * 0.1, p + UP * 0.55, scale(PCOP, 0.9), side * -1.0);
                }
            }
            // dormers: two on the long faces, one on the short, low on the roof
            const double yd = ye + 3.2, hd = 1.6, f = (yd - (ye - 0.2)) / (P_PYR - (ye - 0.2));
            for (int k = 0; k < 4; k++) {
                const bool longf = k % 2 == 0; const int nd = longf ? 2 : 1;
                for (int i = 0; i < nd; i++) {
                    const double along = longf ? (i ? 3.4 : -3.4) : 0;
                    double cu2, cv2; V3 o, t2;
                    if (k == 0) { cu2 = along; cv2 = (v0 + inset) * (1 - f) + (KVC - tq) * f; o = S * -1.0; t2 = E; }
                    else if (k == 2) { cu2 = along; cv2 = (v1 - inset) * (1 - f) + (KVC + tq) * f; o = S; t2 = E; }
                    else if (k == 1) { cu2 = (u1 - inset) * (1 - f) + tq * f; cv2 = KVC; o = E; t2 = S; }
                    else { cu2 = (u0 - inset) * (1 - f) - tq * f; cv2 = KVC; o = E * -1.0; t2 = S; }
                    const V3 base = P(cu2, cv2, 0) + o * 0.5;
                    const Wall dw{base - t2 * 0.6, t2, o, 1.2};
                    rect(mb, dw, 0, 1.2, yd, yd + hd, 0, PCOP);
                    rect(mb, dw, 0.25, 0.95, yd + 0.2, yd + hd - 0.15, 0.02, K(0.12, 0.13, 0.13));
                    gable(mb, dw, 0.6, 0.7, yd + hd, 0.9, 0.05, 1.4, PCOP, scale(PCOP, 1.1));
                    face(mb, dw.W(0, yd, 0), dw.W(0, yd + hd, 0), dw.W(0, yd + hd, -1.4), dw.W(0, yd, -1.4), scale(PCOP, 0.85), t2 * -1.0);
                    face(mb, dw.W(1.2, yd, 0), dw.W(1.2, yd + hd, 0), dw.W(1.2, yd + hd, -1.4), dw.W(1.2, yd, -1.4), scale(PCOP, 0.85), t2);
                }
            }
        }
        if (CLOSE) for (int k = 0; k < 4; k++) {                                          // the pinnacles round the lantern
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
            pinnacle(mb, su * (tq + 0.15), KVC + sv * (tq + 0.15), 0.45, P_PYR - 0.6, P_PYR + 0.9, P_PYR + 2.6, scale(PCOP, 1.05));
        }
        // the lantern: a square stack of copper with buttresses at its corners and pinnacles over them, open at the top
        const double lw = 1.5, ly1 = P_TIP - 2.2;
        box(mb, -lw, lw, KVC - lw, KVC + lw, P_PYR - 0.3, ly1, PCOP, K(0.10, 0.10, 0.10)); smoke_from(P(0, KVC, ly1), 0.84, SMOKE_BOILER);
        for (int k = 0; k < 4; k++) {
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
            box(mb, su * lw - 0.25, su * lw + 0.25, KVC + sv * lw - 0.25, KVC + sv * lw + 0.25, P_PYR - 0.3, ly1 + 0.2, scale(PCOP, 1.08), scale(PCOP, 1.1));
            pinnacle(mb, su * lw, KVC + sv * lw, 0.42, ly1 + 0.2, ly1 + 0.9, P_TIP, scale(PCOP, 1.08));
        }
        if (CLOSE) {                                                                      // its louvred openings
            const Wall lw4[4] = {wall_out(-lw, KVC - lw, lw, KVC - lw, 0, -1), wall_out(lw, KVC - lw, lw, KVC + lw, 1, 0), wall_out(lw, KVC + lw, -lw, KVC + lw, 0, 1), wall_out(-lw, KVC + lw, -lw, KVC - lw, -1, 0)};
            for (int k = 0; k < 4; k++) for (int i = 0; i < 2; i++) rect(mb, lw4[k], 0.55 + i * 1.1, 1.35 + i * 1.1, P_PYR + 1.0, ly1 - 0.8, 0.02, K(0.13, 0.17, 0.15));
        }
    }
}
}   // namespace

// ============================================================================================================================
// The Carbide and Carbon Building
// ============================================================================================================================
namespace {
// The frame: u east along South Water Street, v south along Michigan Avenue, centred on the lot (OpenStreetMap's outline of
// the building itself, 39.5 by 25.5 m: 131 1/2 by 84 ft in the Tribune of 1927). Thirteen bays on South Water Street and
// eight on Michigan Avenue, a window to each between piers [counted on photographs]. Storeys [estimated]: the ground storey
// 5.4 m, two more of 3.6 m in the granite (to 12.6 m), twenty of 3.4 m in green terra cotta: the base's roof at 80.6 m (the
// 23rd floor's); the tower's shaft fourteen storeys more to 128.2 m, the crown's two stages to 136.4 m, the campanile to
// 153.3 m (503 ft).
const double CU = 19.77, CV = 12.735;
const double C_G = 5.4, C_GR = 12.6, C_FH = 3.4, C_TOP = C_GR + 20 * C_FH;
const double C_SH = C_TOP + 14 * C_FH, C_KA = C_SH + 3.4, C_KB = C_KA + 4.8, C_CTOP = 153.3, C_MAST = 168.0;
// The tower, at the north-east corner and flush with both fronts (the photographs of 1929 and 2020; the architects' east
// elevation): five bays square, 15.9 m (52 ft, about what the zoning's quarter of the lot allowed) [estimated]. Its crown:
// the corners stepped back NC at the 38th floor, the corner piers rising free; over the middle the last storey and the
// frieze of medallions inset KI; the campanile on top, 4.3 m square, chamfered.
const double TW = 15.9, CTU0 = CU - TW, CTV1 = -CV + TW, CTU = CU - TW / 2, CTV = -CV + TW / 2;
const double NC = 3.4, KI = 1.6, CW = 2.15;
// The floodlighting of 1929 (The American Architect, December 1929): the tower's shaft lit from the setback at the 24th floor,
// fading out by the 35th, "the brilliantly lighted tower corners" and the campanile's foot rising from the dark. The company's
// brochure of 1932 still has it "flood lighted at night"; nothing found shows whether it was lit in 1950 (the gold top has
// been lit every night since November 2007). Drawn by the rule the skyline's other towers follow (tools/build_skyline.py:
// floodlit if the research says it ever was, 1950 not verified): the crown's top storey, the corner piers and the campanile
// lit once it is properly dark, each in its own colour (surfaces a lamp lights, gfx.h); the shaft and the base's gold dark.
const bool FLOODLIT = true;
const Col CGRAN = K(0.09, 0.09, 0.10), CGRN = K(0.18, 0.265, 0.215), CGRN2 = K(0.23, 0.32, 0.26), CSPAN = K(0.14, 0.20, 0.17),
          CGOLD = K(0.74, 0.59, 0.27), CBRZ = K(0.28, 0.22, 0.13), CTAR = K(0.22, 0.22, 0.21), CSTEEL = K(0.30, 0.31, 0.31);
const double CFL = FLOODLIT ? 2 : 1;                       // (a normal of length 2: a surface a lamp lights, gfx.h)
Col gold(double k = 1) { return scale(CGOLD, k); }
// a colour of the floodlit top: on with the skyline's floodlit tops, once it is properly dark (skyline.cpp's threshold)
Col flood(Col c) { if (FLOODLIT) c.a = 150; return c; }
Col goldf(double k = 1) { return flood(gold(k)); }
int CSEQ = 0;

// the granite storeys of a front, from s0 along nb bays of bw: the piers, the shop windows of the ground storey under their
// transoms, and the windows of the 2nd and 3rd floors over bronze spandrels; the bays from sk0 to sk1 left for an entrance
void c_granite(MeshBuilder& mb, const Wall& w, double L, double s0, int nb, double bw, double pw, double sk0, double sk1, bool shops) {
    const int id = CSEQ++;
    if (!CLOSE) {                                                            // far off: the granite, the shops' and the windows' panes, the gold band
        rect(mb, w, 0, L, FY, C_GR, 0, CGRAN);
        for (int b = 0; b < nb; b++) {
            const double a = s0 + b * bw + pw / 2, c = s0 + (b + 1) * bw - pw / 2;
            if (a >= sk0 - 0.01 && c <= sk1 + 0.01) continue;
            if (shops) rect(mb, w, a, c, 0.6, 4.5, 0.05, shopglass(hash2(id * 41 + b, SEED + 5)));
            rect(mb, w, a, c, C_G + 0.7, C_GR - 1.25, 0.05, office(id, b, 0, 0.3));
        }
        rect(mb, w, 0, L, C_GR, C_GR + 0.55, 0.05, gold(0.92));
        return;
    }
    double s = 0;
    for (int b = 0; b < nb; b++) {
        const double a = s0 + b * bw + pw / 2, c = s0 + (b + 1) * bw - pw / 2;
        if (a > s) rect(mb, w, s, a, FY, C_GR, 0, CGRAN);
        s = c;
        if (a >= sk0 - 0.01 && c <= sk1 + 0.01) continue;
        const double h = hash2(id * 41 + b, SEED + 5);
        if (shops) {
            rect(mb, w, a, c, FY, 0.6, 0, CGRAN);
            opening(mb, w, a, c, 0.6, 3.5, 0.3, CGRAN, shopglass(h));
            rect(mb, w, a, c, 3.5, 4.5, -0.25, scale(shopglass(h), 0.8));
            rect(mb, w, a, c, 4.5, C_G, 0, CGRAN);
            if (CLOSE) for (double x = a + 0.3; x < c - 0.1; x += 0.36) rect(mb, w, x - 0.025, x + 0.025, 3.5, 4.5, -0.21, CBRZ);
        } else rect(mb, w, a, c, FY, C_G, 0, CGRAN);
        rect(mb, w, a, c, C_G, C_G + 0.7, 0, CGRAN);                     // floors 2 and 3: a window each, bronze between them
        opening(mb, w, a, c, C_G + 0.7, C_G + 2.9, 0.3, CGRAN, office(id, b, 0, 0.3));
        rect(mb, w, a, c, C_G + 2.9, C_G + 3.9, -0.12, CBRZ);
        opening(mb, w, a, c, C_G + 3.9, C_GR - 1.25, 0.3, CGRAN, office(id, b, 1, 0.3));
        if (CLOSE) {
            face(mb, w.W(a, C_G + 2.9, 0), w.W(a, C_G + 3.9, 0), w.W(a, C_G + 3.9, -0.12), w.W(a, C_G + 2.9, -0.12), scale(CGRAN, 1.3), w.t);
            face(mb, w.W(c, C_G + 2.9, 0), w.W(c, C_G + 3.9, 0), w.W(c, C_G + 3.9, -0.12), w.W(c, C_G + 2.9, -0.12), scale(CGRAN, 1.3), w.t * -1.0);
        }
        rect(mb, w, a, c, C_GR - 1.25, C_GR, 0, CGRAN);
    }
    if (L > s) rect(mb, w, s, L, FY, C_GR, 0, CGRAN);
    // the band of gold flower medallions over the granite (the landmark report)
    block(mb, w, 0, L, C_GR, C_GR + 0.55, 0, 0.1, gold(0.92), true);
    if (CLOSE) for (double x = 0.5; x < L - 0.3; x += 0.95) block(mb, w, x - 0.17, x + 0.17, C_GR + 0.1, C_GR + 0.45, 0.1, 0.17, gold(1.05), false);
}
// the green storeys of a face: the piers in two shades of the green, gold strips on them and gold bosses in the spandrels
// over the first `low` storeys
void c_green(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int n, const Cols& cl, int low, double share) {
    const int id = CSEQ++;
    if (low > 0) {
        storeys(mb, w, s0, s1, y0, low, C_FH, cl, 0.85, 2.95, 0.36, CGRN, CSPAN, id, share, 0, 3, gold());
        storeys(mb, w, s0, s1, y0 + low * C_FH, n - low, C_FH, cl, 0.85, 2.95, 0.36, CGRN, CSPAN, id + 500, share, 0, 1);
    } else storeys(mb, w, s0, s1, y0, n, C_FH, cl, 0.85, 2.95, 0.36, CGRN, CSPAN, id, share, 0, 1);
    if (!CLOSE) return;
    double s = s0;
    for (int i = 0; i <= cl.n; i++) {
        if (i < cl.n && cl.c[i] <= s0) continue;
        const bool last = i == cl.n || cl.c[i] >= s1;
        const double e = last ? s1 : cl.c[i] - cl.w / 2;
        if (e - s > 0.4) {
            const double m = (s + e) / 2;
            if (hash2(id * 7 + i, 3) < 0.4) rect(mb, w, s + 0.12, e - 0.12, y0, y0 + n * C_FH, 0.02, CGRN2);
            if (low > 0) block(mb, w, m - 0.09, m + 0.09, y0 + 0.4, y0 + low * C_FH - 0.3, 0, 0.07, gold(), false);
        }
        if (last) break;
        s = cl.c[i] + cl.w / 2;
    }
}
// the parapet over the base, its coping gold and a crest of gold over each pier
void c_parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, const Cols& cl) {
    parapet(mb, w, s0, s1, y, 1.3, CGRN, gold(0.9), 0.4);
    if (!CLOSE) return;
    for (int i = 0; i + 1 < cl.n; i++) {
        const double m = (cl.c[i] + cl.c[i + 1]) / 2;
        if (m <= s0 + 0.3 || m >= s1 - 0.3) continue;
        block(mb, w, m - 0.2, m + 0.2, y - 0.5, y + 1.6, 0, 0.12, gold(), false);
    }
}
void carbide(MeshBuilder& mb) {
    CSEQ = 0;
    const double sh = 0.24;
    const Wall wn = wall_out(-CU, -CV, CU, -CV, 0, -1);        // South Water Street (north), s from Garland Court (west)
    const Wall we = wall_out(CU, -CV, CU, CV, 1, 0);           // Michigan Avenue (east), s from the north corner
    const Wall ww = wall_out(-CU, -CV, -CU, CV, -1, 0);        // Garland Court (west), s from the north
    const Wall ws = wall_out(-CU, CV, CU, CV, 0, 1);           // the south wall, over the five storeys next door, s from the west
    const double LN = 2 * CU, LE = 2 * CV;
    const double BN = (LN - 0.8) / 13, BE = (LE - 0.8) / 8, PW = 1.2;
    const Cols cn = cols(0.4, LN - 0.4, 13, 1, PW, 0), ce = cols(0.4, LE - 0.4, 8, 1, PW, 0);
    const double sTn = LN - TW, sTe = TW;                      // where the tower's faces end on the two fronts (s)
    // ---- the granite storeys: shops; on Michigan Avenue the entrance, two storeys high, in its middle two bays ----
    const double ea = LE / 2 - 2.2, eb = LE / 2 + 2.2;
    c_granite(mb, wn, LN, 0.4, 13, BN, PW, -1, -1, true);
    c_granite(mb, we, LE, 0.4, 8, BE, PW, 0.4 + 3 * BE, 0.4 + 5 * BE, true);
    c_granite(mb, ww, LE, 0.4, 8, BE, PW, -1, -1, false);
    rect(mb, ws, 0, LN, FY, C_GR + 2 * C_FH, 0, scale(CGRN, 0.8));            // the party wall
    {   // the entrance (the architects' elevation, 1928; the landmark report): the opening in the granite, its bronze grille
        // over the doors, CARBIDE AND CARBON BUILDING on the doors' head, the frieze of black and gold tiles over it, a bronze
        // lantern either side; the lobby beyond lit at dusk
        const double a = 0.4 + 3 * BE + PW / 2, b = 0.4 + 5 * BE - PW / 2;
        rect(mb, we, a, ea, FY, C_GR, 0, CGRAN); rect(mb, we, eb, b, FY, C_GR, 0, CGRAN);
        rect(mb, we, ea, eb, 9.4, C_GR, 0, CGRAN);
        opening(mb, we, ea, eb, 0, 9.4, 0.9, CGRAN, A(K(0.15, 0.135, 0.11), 0.02));
        block(mb, we, ea - 0.3, eb + 0.3, 9.4, 10.5, 0, 0.12, CGRAN, true);
        if (CLOSE) {
            for (int i = 0; i < 5; i++) { const double x = ea + 0.4 + i * (eb - ea - 0.8) / 4; block(mb, we, x - 0.32, x + 0.32, 9.55, 10.35, 0.12, 0.17, gold(), false); }
            block(mb, we, ea, eb, 3.3, 3.85, -0.9, -0.75, CBRZ, true);                                    // the doors' head
            letters(mb, we, LE / 2, 3.575, "CARBIDE AND CARBON BUILDING", 0.32, 0.05, 1.1, gold(1.1), -0.74);
            for (double x = ea + 0.22; x < eb - 0.1; x += 0.22) rect(mb, we, x - 0.02, x + 0.02, 3.85, 9.4, -0.62, CBRZ);   // the grille
            for (int r = 0; r < 6; r++) { const double y = 4.3 + r * 0.85; rect(mb, we, ea, eb, y - 0.03, y + 0.03, -0.6, CBRZ); }
            for (int q = 0; q < 3; q++) { const double x = ea + 0.75 + q * (eb - ea - 1.5) / 2; block(mb, we, x - 0.8, x + 0.8, 0, 2.6, -0.9, -0.84, A(K(0.15, 0.14, 0.12), 0.02), false); }
            for (int e = -1; e <= 1; e += 2) {
                const double x = e < 0 ? ea - 0.65 : eb + 0.65;
                block(mb, we, x - 0.2, x + 0.2, 3.0, 4.2, 0, 0.35, CBRZ, true);
                rect(mb, we, x - 0.14, x + 0.14, 3.1, 4.1, 0.36, LAMPW);
            }
        }
    }
    // the name in the granite over the 3rd floor's windows on the two fronts
    letters(mb, wn, LN / 2, C_GR - 0.62, "CARBIDE AND CARBON BUILDING", 0.75, 0.11, 1.3, gold(0.95), 0.02);
    letters(mb, we, LE / 2, C_GR - 0.62, "CARBIDE AND CARBON BUILDING", 0.6, 0.09, 1.2, gold(0.95), 0.02);
    // ---- the green storeys of the base, 4 to 23; on the two fronts the tower's run on to the 37th ----
    c_green(mb, wn, 0, sTn, C_GR, 20, cn, 3, sh);
    c_green(mb, wn, sTn, LN, C_GR, 34, cn, 3, sh);
    c_green(mb, we, 0, sTe, C_GR, 34, ce, 3, sh);
    c_green(mb, we, sTe, LE, C_GR, 20, ce, 3, sh);
    c_green(mb, ww, 0, LE, C_GR, 20, ce, 3, sh);
    c_green(mb, ws, 0, LN, C_GR + 2 * C_FH, 18, cn, 0, sh);
    // the base's top: the parapet, the roof
    c_parapet(mb, wn, 0, sTn, C_TOP, cn);
    c_parapet(mb, ww, 0, LE, C_TOP, ce);
    c_parapet(mb, ws, 0, LN, C_TOP, cn);
    c_parapet(mb, we, sTe, LE, C_TOP, ce);
    flat(mb, -CU, CTV1, CU, CV, C_TOP, CTAR);
    flat(mb, -CU, -CV, CTU0, CTV1, C_TOP, CTAR);
    // ---- the tower: its south and west faces over the base's roof ----
    const Wall ts = wall_out(CTU0, CTV1, CU, CTV1, 0, 1), tw = wall_out(CTU0, -CV, CTU0, CTV1, -1, 0);
    Cols cts = cn; for (int i = 0; i < cts.n; i++) cts.c[i] -= sTn;
    c_green(mb, ts, 0, TW, C_TOP, 14, cts, 0, sh);
    c_green(mb, tw, 0, TW, C_TOP, 14, ce, 0, sh);
    // ---- the crown ----
    // The corners stepped back NC square at the 38th floor, gold on the steps' edges; the middle of each face carried up a
    // storey more with three windows; over that, inset KI all round, the last storey (two windows), a band of gold zigzag,
    // the frieze of gold-rimmed medallions and the parapet; the four corner piers rising free from the steps with gold fins.
    const double u0 = CTU0, u1 = CU, v0 = -CV, v1 = CTV1;
    const Wall kf[4] = {wall_out(u0, v0, u1, v0, 0, -1), wall_out(u1, v0, u1, v1, 1, 0), wall_out(u1, v1, u0, v1, 0, 1), wall_out(u0, v1, u0, v0, -1, 0)};
    for (int k = 0; k < 4; k++) {
        const Wall& w = kf[k];
        Cols c3; c3.n = 0; c3.w = BN - PW;
        for (int i = 1; i < 4; i++) c3.c[c3.n++] = (i + 0.5) * (TW / 5);
        storeys(mb, w, NC, TW - NC, C_SH, 1, C_KA - C_SH, c3, 0.85, 2.95, 0.36, CGRN, CSPAN, 600 + k, sh, 0, 1);
        block(mb, w, NC, TW - NC, C_KA - 0.55, C_KA, 0, 0.14, goldf(), true, CFL);                    // the gold band and its fans
        if (CLOSE) for (int e = 0; e < 2; e++) {
            const double x = e ? TW - NC - 0.5 : NC + 0.5;
            block(mb, w, x - 0.42, x + 0.42, C_KA - 1.6, C_KA - 0.55, 0, 0.18, goldf(), true, CFL);
        }
        // the notch at this face's far corner: its two faces, its level top, gold along its edges
        const double ca = TW - NC;
        double cu0, cv0; uv_of(w, ca, 0, cu0, cv0);
        double cu1, cv1; uv_of(w, ca, -NC, cu1, cv1);
        double cu2, cv2; uv_of(w, TW, -NC, cu2, cv2);
        double au, av; uv_of(w, TW, 0, au, av);
        const Wall n1 = wall_out(cu0, cv0, cu1, cv1, dot(w.t, E), dot(w.t, S));
        const Wall n2 = wall_out(cu1, cv1, cu2, cv2, dot(w.n, E), dot(w.n, S));
        rect(mb, n1, 0, NC, C_SH, C_KA, 0, CGRN);
        rect(mb, n2, 0, NC, C_SH, C_KA, 0, CGRN);
        face(mb, P(cu0, cv0, C_SH), P(au, av, C_SH), P(cu2, cv2, C_SH), P(cu1, cv1, C_SH), CTAR, UP);
        block(mb, w, ca, TW, C_SH - 0.5, C_SH + 0.25, 0, 0.12, goldf(), false, CFL);
        if (CLOSE) { const Wall& wr = kf[(k + 1) % 4]; block(mb, wr, 0, NC, C_SH - 0.5, C_SH + 0.25, 0, 0.12, goldf(), false, CFL); }
    }
    {   // the inset last storey, the zigzag band, the medallions, the parapet
        const double a0 = u0 + KI, a1 = u1 - KI, b0 = v0 + KI, b1 = v1 - KI, L = TW - 2 * KI;
        const Wall ki[4] = {wall_out(a0, b0, a1, b0, 0, -1), wall_out(a1, b0, a1, b1, 1, 0), wall_out(a1, b1, a0, b1, 0, 1), wall_out(a0, b1, a0, b0, -1, 0)};
        flat(mb, u0 + NC, v0, u1 - NC, v1, C_KA, CTAR);
        flat(mb, u0, v0 + NC, u1, v1 - NC, C_KA - 0.01, CTAR);
        for (int k = 0; k < 4; k++) {
            const Wall& w = ki[k];
            Cols c2; c2.n = 0; c2.w = 1.4;
            for (int i = 0; i < 4; i++) c2.c[c2.n++] = L / 2 + (i - 1.5) * 2.0;
            storeys(mb, w, 0, L, C_KA, 1, 3.0, c2, 0.5, 2.5, 0.3, CGRN, CSPAN, 700 + k, sh * 0.5, 0, 0);
            if (CLOSE) { rect(mb, w, c2.c[0] - 0.7, c2.c[0] + 0.7, C_KA + 0.5, C_KA + 2.5, -0.25, CGRN); rect(mb, w, c2.c[3] - 0.7, c2.c[3] + 0.7, C_KA + 0.5, C_KA + 2.5, -0.25, CGRN); }
            block(mb, w, 0, L, C_KA + 3.0, C_KA + 3.4, 0, 0.1, goldf(0.95), true, CFL);              // the zigzag band
            rect(mb, w, 0, L, C_KA + 3.4, C_KB, 0, flood(CGRN), CFL);
            if (CLOSE) for (int i = 0; i < 12; i++) {                                               // the medallions
                const double x = (i + 0.5) * L / 12, y = C_KA + 3.4 + 0.55, r = 0.36;
                double xs[9], ys[9]; xs[0] = x; ys[0] = y;
                for (int q = 0; q < 8; q++) { const double an = PI / 8 + q * PI / 4; xs[q + 1] = x + r * m_cos(an); ys[q + 1] = y + r * m_sin(an); }
                for (int q = 0; q < 8; q++) tri(mb, w.W(xs[0], ys[0], 0.08), w.W(xs[q + 1], ys[q + 1], 0.08), w.W(xs[(q + 1) % 8 + 1], ys[(q + 1) % 8 + 1], 0.08), goldf(1.05), w.n, CFL);
                rect(mb, w, x - 0.16, x + 0.16, y - 0.16, y + 0.16, 0.1, flood(CGRN2), CFL);
            }
            block(mb, w, -0.1, L + 0.1, C_KB - 0.3, C_KB, 0, 0.16, goldf(0.9), true, CFL);
            if (!CLOSE) rect(mb, w, 0, L, C_KA + 3.6, C_KA + 4.2, 0.05, goldf(0.9), CFL);
        }
        flat(mb, a0, b0, a1, b1, C_KB, CTAR);
    }
    // the corner piers: free-standing in the steps, gold fins on their outer faces, gold caps
    for (int k = 0; k < 4; k++) {
        const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
        const double cu = CTU + su * (TW / 2 - NC + CW / 2 - 0.15), cv = CTV + sv * (TW / 2 - NC + CW / 2 - 0.15);
        const double top = C_KB + 2.4;
        box(mb, cu - CW / 2, cu + CW / 2, cv - CW / 2, cv + CW / 2, C_SH, top, flood(CGRN), goldf(), CFL);
        box(mb, cu - CW / 2 + 0.25, cu + CW / 2 - 0.25, cv - CW / 2 + 0.25, cv + CW / 2 - 0.25, top, top + 0.7, goldf(), goldf(1.1), CFL);
        if (CLOSE) for (int q = -1; q <= 1; q += 2) {                                   // two gold fins down each outer face
            box(mb, cu + q * 0.45 - 0.06, cu + q * 0.45 + 0.06, sv > 0 ? cv + CW / 2 : cv - CW / 2 - 0.12, sv > 0 ? cv + CW / 2 + 0.12 : cv - CW / 2, C_KB - 3.0, top + 0.3, goldf(1.08), goldf(1.1), CFL);
            box(mb, su > 0 ? cu + CW / 2 : cu - CW / 2 - 0.12, su > 0 ? cu + CW / 2 + 0.12 : cu - CW / 2, cv + q * 0.45 - 0.06, cv + q * 0.45 + 0.06, C_KB - 3.0, top + 0.3, goldf(1.08), goldf(1.1), CFL);
        }
    }
    // ---- the campanile: a stepped plinth, the shaft of gold terra cotta with its corners chamfered, a stack of panels up each
    // face and near the top a round boss of green and gold, a crest of gold; in about 1950 a slender mast on it ----
    {
        const double y0 = C_KB, y1 = y0 + 0.9, y2 = y1 + 0.8, y3 = C_CTOP - 1.9, hw = 2.15, ch = 0.55;
        box(mb, CTU - 3.2, CTU + 3.2, CTV - 3.2, CTV + 3.2, y0, y1, flood(CGRN), goldf(0.9), CFL);
        box(mb, CTU - 2.7, CTU + 2.7, CTV - 2.7, CTV + 2.7, y1, y2, goldf(0.95), goldf(0.9), CFL);
        // the shaft: an octagon of four broad faces and four narrow chamfers, round from the north face's west end
        const double ou[8] = {CTU - hw + ch, CTU + hw - ch, CTU + hw, CTU + hw, CTU + hw - ch, CTU - hw + ch, CTU - hw, CTU - hw};
        const double ov[8] = {CTV - hw, CTV - hw, CTV - hw + ch, CTV + hw - ch, CTV + hw, CTV + hw, CTV + hw - ch, CTV - hw + ch};
        for (int i = 0; i < 8; i++) {
            const int j = (i + 1) % 8;
            const double mu = (ou[i] + ou[j]) / 2 - CTU, mv = (ov[i] + ov[j]) / 2 - CTV;
            const bool broad = i % 2 == 0;
            face(mb, P(ou[i], ov[i], y2), P(ou[j], ov[j], y2), P(ou[j], ov[j], y3), P(ou[i], ov[i], y3), broad ? goldf() : goldf(1.12), H(mu, mv), CFL);
            if (!broad) continue;
            const double du = ou[j] - ou[i], dv = ov[j] - ov[i], L = m_sqrt(du * du + dv * dv), m = L / 2;
            const Wall bw{P(ou[i], ov[i], 0), H(du / L, dv / L), normalize(H(mu, mv)), L};
            rect(mb, bw, m - 0.8, m + 0.8, y2 + 0.8, y3 - 3.6, 0.03, flood(CGRN), CFL);                       // the panels up the middle
            if (CLOSE) for (int r = 0; r < 9; r++) { const double y = y2 + 0.8 + r * (y3 - 4.4 - y2) / 9 + 0.12; rect(mb, bw, m - 0.7, m + 0.7, y, y + 0.75, 0.05, flood(K(0.10, 0.15, 0.13)), CFL); }
            const double by = y3 - 1.9, r1 = 0.78, r0 = 0.55; const int nq = CLOSE ? 12 : 6;       // the round boss: green in a gold ring
            for (int q = 0; q < nq; q++) {
                const double a0 = 2 * PI * q / nq, a1 = 2 * PI * (q + 1) / nq;
                face(mb, bw.W(m + r0 * m_cos(a0), by + r0 * m_sin(a0), 0.06), bw.W(m + r1 * m_cos(a0), by + r1 * m_sin(a0), 0.06),
                     bw.W(m + r1 * m_cos(a1), by + r1 * m_sin(a1), 0.06), bw.W(m + r0 * m_cos(a1), by + r0 * m_sin(a1), 0.06), goldf(1.08), bw.n, CFL);
                tri(mb, bw.W(m, by, 0.07), bw.W(m + r0 * m_cos(a0), by + r0 * m_sin(a0), 0.07), bw.W(m + r0 * m_cos(a1), by + r0 * m_sin(a1), 0.07), flood(K(0.16, 0.26, 0.22)), bw.n, CFL);
            }
        }
        // the crest: two stepped stages of gold, a little ridge of ornament on top
        box(mb, CTU - hw + 0.2, CTU + hw - 0.2, CTV - hw + 0.2, CTV + hw - 0.2, y3, y3 + 0.9, goldf(1.05), goldf(), CFL);
        box(mb, CTU - hw + 0.6, CTU + hw - 0.6, CTV - hw + 0.6, CTV + hw - 0.6, y3 + 0.9, C_CTOP - 0.4, goldf(1.08), goldf(), CFL);
        box(mb, CTU - 0.9, CTU + 0.9, CTV - 0.35, CTV + 0.35, C_CTOP - 0.4, C_CTOP, goldf(1.1), goldf(1.1), CFL);
        // the mast of about 1950 [its purpose not found: a flagstaff or an antenna], a red lamp at its top [assumed]
        box(mb, CTU - 0.17, CTU + 0.17, CTV - 0.17, CTV + 0.17, C_CTOP, C_CTOP + 6.0, CSTEEL, CSTEEL);
        box(mb, CTU - 0.11, CTU + 0.11, CTV - 0.11, CTV + 0.11, C_CTOP + 6.0, C_MAST - 0.3, CSTEEL, CSTEEL);
        box(mb, CTU - 0.16, CTU + 0.16, CTV - 0.16, CTV + 0.16, C_MAST - 0.3, C_MAST, rgb(0.85, 0.08, 0.05, 0.0), rgb(0.85, 0.08, 0.05, 0.0));
    }
}
}   // namespace

void loop_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    if (m.kind == MODEL_PITTSFIELD) pittsfield(mb);
    else carbide(mb);
}
