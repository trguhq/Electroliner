// The Wrigley Building (1921-24) and the Jewelers Building (1927; the Pure Oil Building in 1950) by the river, as they stood in June
// 1950 (MODEL_WRIGLEY, MODEL_JEWELERS).
//  - The Wrigley Building (Graham, Anderson, Probst & White, Charles G. Beersman designing), 400-410 N. Michigan Avenue at the north-
//    west corner of the river: the south building of 1921 on its trapezoidal lot (135 ft on the bridge plaza, 75 ft on the river, 88 ft
//    on Rush Street, 155 ft on North Water Street, narrowing to a prow of five feet at its north-east point; the Chicago Tribune of 4
//    April 1920), sixteen storeys to 210 ft and the clock tower after the Giralda of Seville, 188 ft more: a setback section at the
//    17th to 19th floors, the shaft to the 23rd, the four clock faces of 19 ft 7 in, the stages over them, the ring colonnade and the
//    cupola with its searchlight lantern, and the silvered spike of 32 ft; the north annex of 1924 across North Water Street, sixteen
//    storeys over the block to Hubbard Street with a pavilion on its Michigan Avenue front; between them the enclosed walkway at the
//    third floor facing the bridge plaza (by 1924) and the one at the fourteenth floor (1931). Glazed terra cotta in six shades of
//    white, from a muted gray-white at the foot to a blue-white at the top. From the Commission on Chicago Landmarks' report (2012),
//    the National Register's Michigan-Wacker Historic District (1978), the tower's elevation drawing, photographs of 1921 to 2023
//    (the report; Wikimedia Commons, among them one from the tower in 1950 showing the reflectors on the annex's roof), postcards of
//    the 1920s to 1960s, the Chicago Tribune of 30 August 1931 (the 14th-floor bridge; as quoted on elibaum.com, 2024), and
//    OpenStreetMap's outlines (relation 17460539; ways 1271821350 and 68831071; the tower's part, way 686197567; the walkways, ways
//    1271821349 and 1271821351).
//    Night: "the Wrigley Building has been one of the brightest night sight in Chicago since 1921", dark only in the war and twice in
//    the 1970s (the report): every face but those over North Water Street floodlit white, the tower's the brightest, the clock faces
//    lit from behind, the cupola's lantern (the beacon) lit; the offices' windows one by one.
//  - The Jewelers Building (Giaver & Dinkelberg, Thielbar & Fugard supervising, 1925-27), 35 E. Wacker Drive at the south-west corner
//    of Wabash Avenue, the Pure Oil Company's from 1928 to 1962: a main block of 23 storeys over the whole lot, gray limestone on its
//    ground storey and tan terra cotta over it, the three arches over the entrance on Wacker Drive, the shaft of seven pairs of
//    windows between massive corner piers, the green spandrels of the 20th to 22nd floors, the cornice and balustrade, the four
//    domed temples on its corners (screens round the water tanks), the tower of 18 storeys more: its rusticated base, the shaft with
//    hexagonal corner piers, the round belvedere between four corner piers and the dome, 523 ft over the street; the Elgin clock at
//    the third floor on the Wabash corner. From the Commission's report (1992; with the architects' elevation of 22 May 1925 and the
//    second floor plan of 1925), the Chicago Tribune of 16 April 1924, 4 July 1926 and 3 November 1929 (Chicagology), photographs of
//    1927 to 1944 (the report, Chicagology, C. W. Cushman's of 1944) and OpenStreetMap's outline (way 124865488).
//    Night: the tower floodlit, its belvedere and dome the brightest (the Tribune's colour photograph of 1929: "the lighted peaks of
//    ... the Pure Oil building"; a photograph of about 1935; a postcard of about 1930), the restaurant's arched windows of the
//    belvedere lit, a PURE OIL sign on the roof facing the river (the old record's note; its form and place ASSUMED); in 1950 the
//    floodlighting ASSUMED by the skyline's rule (lit if it ever was: FLOODLIT below).
// Detail is geometry and vertex colour only. Close to, every storey's windows, the piers, bands, cornices, balustrades and finials;
// far off the masses, window strips three storeys to a pane, the lit tops. docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows and the ornament; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)
// Floodlit: a surface a lamp lights (a normal of length 2, gfx.h), on with the skyline's floodlit tops once it is properly dark (a
// lamp's threshold of 150, src/skyline.cpp). face() and tri() give a colour of that alpha the long normal.
const u8 FLOOD_A = 150;
Col FL(Col c) { c.a = FLOOD_A; return c; }
Col FLIF(Col c, bool lit) { if (lit) c.a = FLOOD_A; return c; }

// a flat face, its normal from its diagonals, turned to look along `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * (col.a == FLOOD_A ? 2.0 : 1.0);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// the same with a colour to each corner (the Wrigley Building's terra cotta, lighter as it rises)
void face4(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col ca, Col cb, Col cc, Col cd, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; Col q = ca; ca = cd; cd = q; q = cb; cb = cc; cc = q; n = n * -1.0; }
    n = normalize(n) * (ca.a == FLOOD_A ? 2.0 : 1.0);
    u32 i = mb.vert(a, n, ca); mb.vert(b, n, cb); mb.vert(c, n, cc); mb.vert(d, n, cd);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * (col.a == FLOOD_A ? 2.0 : 1.0);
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
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n);
}
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true) {
    rect(mb, w, s0, s1, y0, y1, d1, c);
    if (!CLOSE && d1 - d0 < 0.5) return;
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.04), UP);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0);
}
// a triangle in the wall's plane (a gable's or a pediment's face), d out of it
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
// a round-headed opening: jambs to the springing ys, the head a half circle to ys + hw; the glass at the back, the reveals round it
// (the wall's face over the head's haunches is the caller's: a rectangle with the arch's spandrels filled)
void arch_open(MeshBuilder& mb, const Wall& w, double s, double hw, double y0, double ys, double in, Col wallc, Col fill, double d = 0) {
    const int n = CLOSE ? 8 : 4;
    rect(mb, w, s - hw, s + hw, y0, ys, d - in, fill);
    for (int i = 0; i < n; i++) {
        const double a0 = PI * i / n, a1 = PI * (i + 1) / n;
        const double x0 = s + hw * m_cos(a0), z0 = ys + hw * m_sin(a0), x1 = s + hw * m_cos(a1), z1 = ys + hw * m_sin(a1);
        tri(mb, w.W(s, ys, d - in), w.W(x0, z0, d - in), w.W(x1, z1, d - in), fill, w.n);
        // the spandrels: the wall's face from the arch up to the head's square
        const double c0 = i < n / 2 ? s + hw : s - hw;
        if (i < n / 2) face(mb, w.W(x0, z0, d), w.W(x1, z1, d), w.W(x1, ys + hw, d), w.W(c0, ys + hw, d), wallc, w.n);
        else face(mb, w.W(x0, z0, d), w.W(x1, z1, d), w.W(c0, ys + hw, d), w.W(x0, ys + hw, d), wallc, w.n);
        if (CLOSE) face(mb, w.W(x0, z0, d), w.W(x1, z1, d), w.W(x1, z1, d - in), w.W(x0, z0, d - in), scale(wallc, 0.62), UP * -1.0 + w.t * -m_cos((a0 + a1) / 2));
    }
    if (!CLOSE) return;
    face(mb, w.W(s - hw, y0, d), w.W(s - hw, ys, d), w.W(s - hw, ys, d - in), w.W(s - hw, y0, d - in), scale(wallc, 0.78), w.t);
    face(mb, w.W(s + hw, y0, d), w.W(s + hw, ys, d), w.W(s + hw, ys, d - in), w.W(s + hw, y0, d - in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(s - hw, y0, d), w.W(s + hw, y0, d), w.W(s + hw, y0, d - in), w.W(s - hw, y0, d - in), scale(wallc, 1.02), UP);
}
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side n
void text3(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, const char* s, double height, double th, double gap, Col c) {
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
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}

// ---- glass and lamps ----
// an office's window: about `share` of the rooms lit after dark, each from its own time in the evening (an opaque vertex's alpha is a
// lamp's threshold); its glass a little lighter or darker from room to room. (Never the floodlit surfaces' threshold.)
Col office(int id, int i, int j, double share) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, 0.82 + 0.36 * t); c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    if (c.a == FLOOD_A) c.a = FLOOD_A + 1;
    return c;
}
// a shop's window: lit from dusk, most of them late into the evening
Col shopglass(double h) {
    double f = h * 7.31; f -= m_floor(f);
    return f < 0.22 ? A(K(0.12, 0.12, 0.11), 1.0) : A(K(0.17, 0.155, 0.13), 0.02 + 0.10 * h);
}
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk
const Col DARKG = K(0.10, 0.11, 0.12);                  // glass with nothing lit behind it

// ---- round things ----
// a ring of n quads round (u, v) from radius r0 at y0 to r1 at y1 (a drum, a cone's frustum), normals out (smooth if `smoothn`)
void ring(MeshBuilder& mb, double u, double v, double r0, double y0, double r1, double y1, int n, Col c, double a0 = 0, bool smoothn = true) {
    for (int k = 0; k < n; k++) {
        const double b0 = a0 + 2 * PI * k / n, b1 = a0 + 2 * PI * (k + 1) / n;
        const V3 d0 = H(m_cos(b0), m_sin(b0)), d1 = H(m_cos(b1), m_sin(b1));
        const V3 p0 = P(u, v, y0) + d0 * r0, p1 = P(u, v, y0) + d1 * r0, q1 = P(u, v, y1) + d1 * r1, q0 = P(u, v, y1) + d0 * r1;
        if (!smoothn) { face(mb, p0, p1, q1, q0, scale(c, 0.9 + 0.1 * m_cos(b0 + 0.7)), d0 + d1); continue; }
        const double slope = (r0 - r1) / m_max(m_abs(y1 - y0), 1e-6), nl = c.a == FLOOD_A ? 2.0 : 1.0;
        const V3 n0 = normalize(d0 + UP * slope) * nl, n1 = normalize(d1 + UP * slope) * nl;
        u32 i = mb.vert(p0, n0, c); mb.vert(p1, n1, c); mb.vert(q1, n1, c); mb.vert(q0, n0, c);
        mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
    }
}
// a disc lying level at y, radius r (a drum's top or a soffit underneath, by `up`)
void disc(MeshBuilder& mb, double u, double v, double r, double y, int n, Col c, bool up = true, double a0 = 0) {
    for (int k = 0; k < n; k++) {
        const double b0 = a0 + 2 * PI * k / n, b1 = a0 + 2 * PI * (k + 1) / n;
        tri(mb, P(u, v, y), P(u, v, y) + H(m_cos(b0), m_sin(b0)) * r, P(u, v, y) + H(m_cos(b1), m_sin(b1)) * r, c, up ? UP : UP * -1.0);
    }
}
// a dome over (u, v): its springing at y0, radius r, rise h (a half ellipsoid), nr rings of n quads, smooth; `cap`: the top's radius
// left open (for a lantern's foot)
void dome(MeshBuilder& mb, double u, double v, double r, double y0, double h, int n, int nr, Col c, double cap = 0) {
    const double t1 = cap > 0 ? m_sqrt(m_max(0.0, 1 - (cap / r) * (cap / r))) : 1.0;     // (the sine of the top ring's angle)
    double prevR = r, prevY = y0;
    for (int j = 1; j <= nr; j++) {
        const double a = (PI / 2) * j / nr; double sn = m_sin(a) * t1, cs = m_sqrt(m_max(0.0, 1 - sn * sn));
        if (j == nr && cap <= 0) { cs = 0; sn = 1; }
        const double rr = r * cs, yy = y0 + h * sn;
        ring(mb, u, v, prevR, prevY, rr, yy, n, scale(c, 0.92 + 0.10 * j / nr));
        prevR = rr; prevY = yy;
    }
}
// a column: an n-sided shaft of radius r from y0 to y1, a square base and capital block
void column(MeshBuilder& mb, double u, double v, double r, double y0, double y1, Col c) {
    const int n = CLOSE ? 8 : 4;
    ring(mb, u, v, r, y0 + (CLOSE ? r * 1.2 : 0), r * 0.92, y1 - (CLOSE ? r * 1.2 : 0), n, c, PI / n);
    if (!CLOSE) return;
    box(mb, u - r * 1.35, u + r * 1.35, v - r * 1.35, v + r * 1.35, y0, y0 + r * 1.2, scale(c, 0.95), c);
    box(mb, u - r * 1.4, u + r * 1.4, v - r * 1.4, v + r * 1.4, y1 - r * 1.2, y1, scale(c, 1.02), c);
}
// a finial: a pedestal block w square, and over it an urn (a swelling octagon) and a knob: about 2.2 w tall in all
void urn(MeshBuilder& mb, double u, double v, double y, double w, Col c) {
    const double hw = w / 2;
    box(mb, u - hw, u + hw, v - hw, v + hw, y, y + w * 0.7, scale(c, 0.96), c);
    if (!CLOSE) { ring(mb, u, v, hw * 0.8, y + w * 0.7, hw * 0.2, y + w * 2.0, 4, c, PI / 4, false); return; }
    ring(mb, u, v, hw * 0.45, y + w * 0.7, hw * 0.85, y + w * 1.15, 5, c);
    ring(mb, u, v, hw * 0.85, y + w * 1.15, hw * 0.12, y + w * 2.2, 5, scale(c, 1.04));
}
// the same standing on a wall's top: at s along it, d out of its face
void wall_urn(MeshBuilder& mb, const Wall& w, double s, double d, double y, double wd, Col c) {
    const V3 p = w.W(s, 0, d) - C; urn(mb, dot(p, E), dot(p, S), y, wd, c);
}
// a balustrade along a wall's top at y: a plinth, the balusters (close to; far off a pierced band), the rail; d out of the face
void balustrade(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h, double d, Col c, double th = 0.35) {
    block(mb, w, s0, s1, y, y + 0.22, d - th, d + 0.04, scale(c, 0.97), false);
    block(mb, w, s0, s1, y + h - 0.18, y + h, d - th - 0.04, d + 0.06, c, true);
    if (!CLOSE) { rect(mb, w, s0, s1, y + 0.22, y + h - 0.18, d - th * 0.5, scale(c, 0.8)); return; }
    rect(mb, w, s0, s1, y + 0.22, y + h - 0.18, d - th, scale(c, 0.55));             // the shadow behind the balusters
    const int n = (int)((s1 - s0) / 0.36);
    for (int i = 0; i < n; i++) {                                                       // the balusters: their fronts
        const double x = s0 + (i + 0.5) * (s1 - s0) / n;
        rect(mb, w, x - 0.08, x + 0.08, y + 0.22, y + h - 0.18, d - th * 0.35, scale(c, 0.94));
    }
}

// ============================================================================================================================
// The Wrigley Building
// ============================================================================================================================
// The frame: u east, v south along the street grid (turned 1.75 degrees, Rush Street's and Hubbard Street's line), about the middle of
// the two buildings' outlines on OpenStreetMap. Storeys [ESTIMATED from photographs, to the sourced 210 ft of the main block]: the
// ground storey 5.9 m, the second 4.3 m, the third 4.0 m (the base), thirteen of 3.83 m to the main cornice at 64.0 m; the tower's
// stages from its elevation drawing, scaled to its clock faces of 19 ft 7 in: the clocks' middle at 93.0 m, the cupola's top 121.3 m
// (398 ft over the bridge plaza), the spike's tip 131.0 m.
const double W_G1 = 5.9, W_G2 = 10.2, W_BASE = 14.2, W_FH = 3.83, W_TOP = 64.0, W_SC = W_BASE + 11 * W_FH;     // (W_SC: the string course under the 15th floor)
const double W_COR = W_TOP + 0.95, W_PAR = W_COR + 1.7;        // the cornice's top, the parapet's
// the south building's outline (the plan's points, from OpenStreetMap): the prow's two ends, the north face's west end, the river
// face's ends, the front's south end
struct P2 { double u, v; };
const P2 WS_PROWN = {11.89, 3.72}, WS_PROWE = {12.66, 4.68}, WS_NW = {-34.28, 13.26}, WS_SW = {-34.25, 40.46}, WS_SE = {-11.28, 37.95};
// the annex's: the north-west and north-east corners on Hubbard Street, the chamfer's south end, the south-east and south-west corners
// on North Water Street
const P2 WN_NW = {-34.31, -40.46}, WN_NE = {33.41, -40.43}, WN_NEC = {34.31, -38.39}, WN_SE = {24.79, -15.61}, WN_SW = {-34.28, -3.46};
// the tower: its middle, square 12.2 m on the front's middle, turned with the front (f along it towards the prow, n out of it)
const double WT_U = -3.97, WT_V = 17.57, WT_HW = 6.1;
// the tower's stages [ESTIMATED from the elevation drawing]: the setback section to WT_SET (its pavilions' crests to WT_CREST), the
// shaft to WT_CLK0, the clock stage to WT_CLK1 (the dials' middle WT_DIAL), the cornice, the balustrade, the arched stage, the attic,
// the rotunda's podium, the ring colonnade, its crown, the cupola, the spike
const double WT_SET = 74.0, WT_CREST = 77.6, WT_CLK0 = 89.6, WT_DIAL = 93.0, WT_CLK1 = 96.4, WT_BAL = 97.6, WT_ARC0 = 99.4, WT_ARC1 = 104.6,
             WT_ATT1 = 109.8, WT_POD1 = 111.9, WT_COL1 = 116.5, WT_CRN1 = 119.3, WT_CUP1 = 121.3, WT_TIP = 131.0;
const double W_SHARE = 0.24;        // of the offices lit in the evening
int WSEQ = 0;                       // numbers the faces for the lit rooms' pattern
bool WLIT = true;                   // the face being built is floodlit (all but the two over North Water Street)
// The terra cotta's six shades of white, lighter as it rises (the report: from a muted light gray at the foot to a blue-white at
// the top), at heights of 0, 14, 30, 46, 64, 97 m; between them it shades smoothly [ESTIMATED shades; the building was washed].
Col wtc(double y, double k = 1) {
    static const double ys[6] = {0, 14.2, 30, 46, 64, 97};
    static const double cs[6][3] = {{0.800, 0.798, 0.780}, {0.835, 0.834, 0.822}, {0.862, 0.863, 0.856}, {0.885, 0.888, 0.884}, {0.905, 0.910, 0.912}, {0.925, 0.932, 0.945}};
    int i = 0; while (i < 4 && y > ys[i + 1]) i++;
    const double f = m_clamp((y - ys[i]) / (ys[i + 1] - ys[i]), 0, 1);
    Col c = K((cs[i][0] + (cs[i + 1][0] - cs[i][0]) * f) * k, (cs[i][1] + (cs[i + 1][1] - cs[i][1]) * f) * k, (cs[i][2] + (cs[i + 1][2] - cs[i][2]) * f) * k);
    return FLIF(c, WLIT);
}
const Col W_BRONZE = K(0.24, 0.20, 0.14), W_TAR = K(0.25, 0.25, 0.24), W_SASH = K(0.14, 0.15, 0.15), W_DIALC = rgb(0.92, 0.90, 0.84, 0.10),
          W_SPIKE = K(0.70, 0.72, 0.75);
// terra cotta in the wall's plane from s0 to s1 and y0 to y1, d out of it, shaded by height (k a shade darker or lighter)
void trect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double k = 1) {
    const Col c0 = wtc(y0, k), c1 = wtc(y1, k);
    face4(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c0, c0, c1, c1, w.n);
}
// a block of it standing out of the wall from d0 to d1
void tblock(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, double k = 1, bool under = true) {
    trect(mb, w, s0, s1, y0, y1, d1, k);
    if (!CLOSE && d1 - d0 < 0.5) return;
    const Col a0 = wtc(y0, k * 0.86), a1 = wtc(y1, k * 0.86);
    face4(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), a0, a0, a1, a1, w.t * -1.0);
    face4(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), a0, a0, a1, a1, w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), wtc(y1, k * 1.04), UP);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), wtc(y0, k * 0.66), UP * -1.0);
}
// a window in the shaft, s0..s1 by y0..y1, `in` behind the face d: the reveals, the glass, the meeting rail of its sashes
void wwin(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double in, Col glass) {
    rect(mb, w, s0, s1, y0, y1, d - in, glass);
    if (!CLOSE) return;
    const Col r0 = wtc(y0, 0.80), r1 = wtc(y1, 0.80);
    face4(mb, w.W(s0, y0, d), w.W(s0, y1, d), w.W(s0, y1, d - in), w.W(s0, y0, d - in), r0, r1, r1, r0, w.t);
    face4(mb, w.W(s1, y0, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s1, y0, d - in), r0, r1, r1, r0, w.t * -1.0);
    face(mb, w.W(s0, y1, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s0, y1, d - in), wtc(y1, 0.6), UP * -1.0);     // (the sill's top: hardly seen from below)
    const double ym = (y0 + y1) / 2;
    rect(mb, w, s0, s1, ym - 0.035, ym + 0.035, d - in + 0.03, W_SASH);
}

// Far off, a face is its wall, the shop windows, a pane of glass to every three storeys of a bay (lit or dark after dusk as a block of
// rooms), the cornice and the parapet's band
void w_face_far(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, bool shops, int low, int skip0, int skip1, bool parapet) {
    const int id = WSEQ++;
    const double bw = (s1 - s0) / nb, PW = 0.95;
    trect(mb, w, s0, s1, FY, W_COR - 0.95, 0);
    for (int b = 0; b < nb; b++) {
        if (b >= skip0 && b <= skip1) continue;
        const double a = s0 + b * bw + PW / 2 + 0.15, c = s0 + (b + 1) * bw - PW / 2 - 0.15;
        if (low > 0) rect(mb, w, a, c, -4.4 * low + 0.9, -0.9, 0.05, office(id + 50, b, 0, 0.3));
        rect(mb, w, a, c, 0.55, shops ? 5.3 : 4.6, 0.05, shops ? shopglass(hash2(id * 37 + b, SEED + 11)) : office(id, b, 0, 0.3));
        rect(mb, w, a, c, W_G1 + 0.8, W_BASE - 1.0, 0.05, office(id, b, 1, W_SHARE * 1.3));
        for (int j = 0; j < 5; j++) {
            const int f0 = 3 * j, f1 = m_min(12, 3 * j + 2);
            rect(mb, w, a, c, W_BASE + f0 * W_FH + 0.95, W_BASE + f1 * W_FH + 3.05, 0.05, office(id, b, j + 2, W_SHARE * 1.4));
        }
    }
    tblock(mb, w, s0, s1, W_COR - 0.95, W_COR, 0, 1.0, 1.04);
    if (parapet) trect(mb, w, s0, s1, W_COR, W_PAR, -0.2, 1.0);
}
// One face of either building from s0 to s1 in nb bays between piers (a pair of windows to a bay on the annex, one on the south
// building), from the ground to the parapet: the base of three storeys (the shop windows, the mezzanine's windows, the ornamented
// band, the third storey, the base's cornice), the shaft's storeys with their spandrel panels, the string course under the 15th floor,
// the frieze and the main cornice, the parapet with a pedestal and an urn over each pier. `shops`: the ground storey's shop windows
// (otherwise windows of offices); `skip0..skip1`: bays left for the caller (an entrance, the tower's front). `top`: the storey the
// shaft's windows stop under (the main cornice's, or lower where a tower or a walkway takes the face over). `low`: storeys below the
// bridge plaza's level where the ground falls away (to the river, to Rush Street's lower level), a window to each bay.
void w_face(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, bool pair, bool shops, int low = 0, int skip0 = -1, int skip1 = -1, bool parapet = true) {
    if (!CLOSE) { w_face_far(mb, w, s0, s1, nb, shops, low, skip0, skip1, parapet); return; }
    const int id = WSEQ++;
    const double bw = (s1 - s0) / nb, PW = 0.95, PD = 0.22, WIN = 0.24;       // the bay, the pier's width and how far it stands out, the windows' depth
    // the piers: full height, the bays' faces between them a little back
    for (int b = 0; b <= nb; b++) {
        const double x = s0 + b * bw, a = b == 0 ? x : x - PW / 2, c = b == nb ? x : x + PW / 2;
        if (b > 0 && b < nb && (b - 1 >= skip0 && b <= skip1)) continue;
        tblock(mb, w, a, c, FY, W_COR - 0.95, 0, PD, 1.0, false);
    }
    for (int b = 0; b < nb; b++) {
        if (b >= skip0 && b <= skip1) continue;
        const double a = s0 + b * bw + PW / 2, c = s0 + (b + 1) * bw - PW / 2, m = (a + c) / 2;
        // the storeys below the plaza's level, where the ground falls away under them
        const double yl = low > 0 ? -4.4 * low : FY;
        if (low > 0) {
            if (FY < yl) trect(mb, w, a, c, FY, yl, 0, 0.94);
            for (int k = 0; k < low; k++) {
                const double y0 = yl + 4.4 * k;
                trect(mb, w, a, c, y0, y0 + 0.9, 0, 0.94);
                wwin(mb, w, a + 0.25, c - 0.25, y0 + 0.9, y0 + 3.5, 0, WIN, office(id + 50, b, k, 0.25));
                trect(mb, w, a, c, y0 + 3.5, y0 + 4.4, 0, 0.94);
            }
        }
        // the ground storey
        if (shops) {
            const double h = hash2(id * 37 + b, SEED + 11);
            tblock(mb, w, a, c, low > 0 ? 0 : FY, 0.55, -0.05, 0.02, 0.92, false);                // the bulkhead
            if (CLOSE) opening(mb, w, a, c, 0.55, 4.3, 0.35, wtc(2, 1), shopglass(h));
            else rect(mb, w, a, c, 0.55, 4.3, 0.04, shopglass(h));
            rect(mb, w, a, c, 4.3, 4.45, -0.3, W_BRONZE);
            rect(mb, w, a, c, 4.45, 5.35, -0.33, scale(shopglass(h), 0.85));                      // the transom
            trect(mb, w, a, c, 5.35, W_G1 + 0.25, 0, 0.96);
            if (CLOSE) for (int q = 1; q < 3; q++) { const double x = a + (c - a) * q / 3; rect(mb, w, x - 0.04, x + 0.04, 0.55, 4.3, -0.31, W_BRONZE); }
        } else {
            trect(mb, w, a, c, low > 0 ? 0 : FY, 1.2, 0);
            if (CLOSE) wwin(mb, w, a + 0.2, c - 0.2, 1.2, 4.6, 0, WIN, office(id, b, 0, 0.3)); else rect(mb, w, a + 0.2, c - 0.2, 1.2, 4.6, 0.04, office(id, b, 0, 0.3));
            trect(mb, w, a, c, 4.6, W_G1 + 0.25, 0);
        }
        // the mezzanine's window, the ornamented band, the third storey's window, the base's cornice
        trect(mb, w, a, c, W_G1 + 0.25, W_G1 + 0.8, 0);
        wwin(mb, w, a + 0.15, c - 0.15, W_G1 + 0.8, W_G2 - 1.0, 0, WIN, office(id, b, 1, 0.3));
        trect(mb, w, a, c, W_G2 - 1.0, W_G2 + 0.6, 0);
        wwin(mb, w, a + 0.3, c - 0.3, W_G2 + 0.6, W_BASE - 1.0, 0, WIN, office(id, b, 2, W_SHARE));
        trect(mb, w, a, c, W_BASE - 1.0, W_BASE, 0);
        if (CLOSE) {                                  // the band's carving: a cartouche in the middle of the bay, scrolls either side
            tblock(mb, w, m - 0.45, m + 0.45, W_G2 - 0.85, W_G2 + 0.45, 0, 0.12, 1.06, false);
            tblock(mb, w, a + 0.1, m - 0.6, W_G2 - 0.55, W_G2 + 0.15, 0, 0.06, 1.03, false);
            tblock(mb, w, m + 0.6, c - 0.1, W_G2 - 0.55, W_G2 + 0.15, 0, 0.06, 1.03, false);
        }
        // the shaft: storeys 4 to 16, the string course between the 14th and the 15th
        for (int f = 0; f < 13; f++) {
            const double y = W_BASE + f * W_FH, g0 = y + 0.95, g1 = y + 3.05;
            trect(mb, w, a, c, y, g0, 0);                                                          // the spandrel under the window(s)
            trect(mb, w, m - (c - a) * 0.3, m + (c - a) * 0.3, y + 0.25, y + 0.75, 0.015, 0.9);                       // its panel
            if (pair) {
                const double mw = 0.26, ww = (c - a - mw) / 2 - 0.12;
                wwin(mb, w, a + 0.12, a + 0.12 + ww, g0, g1, 0, WIN, office(id, b * 2, f + 3, W_SHARE));
                wwin(mb, w, c - 0.12 - ww, c - 0.12, g0, g1, 0, WIN, office(id, b * 2 + 1, f + 3, W_SHARE));
                trect(mb, w, a, a + 0.12, g0, g1, 0); trect(mb, w, c - 0.12, c, g0, g1, 0); trect(mb, w, a + 0.12 + ww, c - 0.12 - ww, g0, g1, 0.04);
            } else {
                const double ww = m_min(1.55, c - a - 0.5);
                wwin(mb, w, m - ww / 2, m + ww / 2, g0, g1, 0, WIN, office(id, b, f + 3, W_SHARE));
                trect(mb, w, a, m - ww / 2, g0, g1, 0); trect(mb, w, m + ww / 2, c, g0, g1, 0);
            }
            trect(mb, w, a, c, g1, y + W_FH, 0);
        }
        trect(mb, w, a, c, W_TOP - 0.2, W_COR - 0.95, 0);
    }
    // the base's cornice, the string course, the frieze under the main cornice, the main cornice
    tblock(mb, w, s0, s1, W_BASE - 0.55, W_BASE + 0.1, 0, 0.5, 1.04);
    tblock(mb, w, s0, s1, W_SC - 0.15, W_SC + 0.2, 0, PD + 0.16, 1.03);
    tblock(mb, w, s0, s1, W_TOP - 0.6, W_TOP - 0.1, 0, PD + 0.1, 1.02, false);
    tblock(mb, w, s0, s1, W_COR - 0.95, W_COR, 0, 1.0, 1.04);
    if (CLOSE) {                                      // the cornice's modillions and the ornament between the 15th and 16th floors' windows
        for (double x = s0 + 0.6; x < s1 - 0.2; x += 1.5) tblock(mb, w, x - 0.12, x + 0.12, W_COR - 1.25, W_COR - 0.95, PD, 0.85, 0.9, false);
        for (int b = 0; b < nb; b++) {
            if (b >= skip0 && b <= skip1) continue;
            const double m = s0 + (b + 0.5) * bw, y = W_BASE + 12 * W_FH + 0.2;
            tblock(mb, w, m - 0.55, m + 0.55, y, y + 0.6, 0, 0.1, 1.05, false);
        }
    }
    if (!parapet) return;
    // the parapet: a pedestal over each pier with an urn on it, a balustrade between
    for (int b = 0; b <= nb; b++) {
        const double x = s0 + b * bw, a = b == 0 ? x : x - 0.45, c = b == nb ? x : x + 0.45;
        if (b > 0 && b < nb && (b - 1 >= skip0 && b <= skip1)) continue;
        tblock(mb, w, a, c, W_COR, W_PAR + 0.35, -0.5, 0.15, 1.02, false);
        if (CLOSE || b % 2 == 0) wall_urn(mb, w, (a + c) / 2, -0.17, W_PAR + 0.35, 0.62, wtc(W_PAR, 1.05));
    }
    for (int b = 0; b < nb; b++) {
        if (b >= skip0 && b <= skip1) continue;
        const double a = s0 + b * bw + 0.45, c = s0 + (b + 1) * bw - 0.45;
        Wall ww = w; (void)ww;
        balustrade(mb, w, a, c, W_COR, W_PAR - W_COR, 0.0, wtc(W_PAR, 1.0));
    }
}
// the roof over a polygon at y (a fan from its first point: the outlines here are convex)
void w_roof(MeshBuilder& mb, const P2* p, int n, double y, Col c) {
    for (int i = 1; i + 1 < n; i++) tri(mb, P(p[0].u, p[0].v, y), P(p[i].u, p[i].v, y), P(p[i + 1].u, p[i + 1].v, y), c, UP);
}
// the tower's frame: a point at f along the front (from the tower's middle, towards the prow) and n out of it
P2 wt(double f, double n) {
    const double fu = 0.5874, fv = -0.8093, nu = 0.8093, nv = 0.5874;
    return P2{WT_U + f * fu + n * nu, WT_V + f * fv + n * nv};
}
// one of the tower's four faces, k = 0 the front (south-east), 1 the north-east, 2 the back, 3 the south-west: its wall, half wide hw
Wall wt_wall(int k, double hw) {
    const double ff[4][4] = {{-1, 1, 1, 1}, {1, 1, 1, -1}, {1, -1, -1, -1}, {-1, -1, -1, 1}};     // corners (f, n) of each face
    const P2 a = wt(ff[k][0] * hw, ff[k][1] * hw), b = wt(ff[k][2] * hw, ff[k][3] * hw);
    const P2 o = wt(0, 0);
    return wall_out(a.u, a.v, b.u, b.v, (a.u + b.u) / 2 - o.u, (a.v + b.v) / 2 - o.v);
}
// a clock face in a wall: the dial lit from behind after dark, its rim, twelve marks, the hands at ten past ten
void w_clock(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d) {
    const int n = CLOSE ? 24 : 10;
    for (int k = 0; k < n; k++) {
        const double a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n;
        tri(mb, w.W(s, y, d), w.W(s + r * m_cos(a0), y + r * m_sin(a0), d), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d), W_DIALC, w.n);
        if (CLOSE) face(mb, w.W(s + r * m_cos(a0), y + r * m_sin(a0), d + 0.02), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d + 0.02),
                        w.W(s + r * 1.08 * m_cos(a1), y + r * 1.08 * m_sin(a1), d + 0.02), w.W(s + r * 1.08 * m_cos(a0), y + r * 1.08 * m_sin(a0), d + 0.02), K(0.16, 0.15, 0.13), w.n);
    }
    const Col dk = K(0.08, 0.08, 0.08);
    if (CLOSE) for (int k = 0; k < 12; k++) {          // the hour marks (Roman numerals at this distance: bars)
        const double a = 2 * PI * k / 12, c = m_cos(a), sn = m_sin(a), r0 = r * 0.74, r1 = r * 0.92, hw = k % 3 == 0 ? 0.13 : 0.07;
        face(mb, w.W(s + r0 * c - sn * hw, y + r0 * sn + c * hw, d + 0.03), w.W(s + r1 * c - sn * hw, y + r1 * sn + c * hw, d + 0.03),
             w.W(s + r1 * c + sn * hw, y + r1 * sn - c * hw, d + 0.03), w.W(s + r0 * c + sn * hw, y + r0 * sn - c * hw, d + 0.03), dk, w.n);
    }
    const double ang[2] = {PI / 2 - 2 * PI * (10 + 10 / 60.0) / 12, PI / 2 - 2 * PI * 10 / 60.0}, hl[2] = {0.58, 0.86}, hw2[2] = {0.13, 0.08};
    for (int k = 0; k < 2; k++) {
        const double c = m_cos(ang[k]), sn = m_sin(ang[k]), L = r * hl[k], q = hw2[k];
        face(mb, w.W(s - c * 0.3 - sn * q, y - sn * 0.3 + c * q, d + 0.05), w.W(s + c * L - sn * q, y + sn * L + c * q, d + 0.05),
             w.W(s + c * L + sn * q, y + sn * L - c * q, d + 0.05), w.W(s - c * 0.3 + sn * q, y - sn * 0.3 - c * q, d + 0.05), dk, w.n);
    }
}

void w_tower(MeshBuilder& mb) {
    const double hw = WT_HW;
    // ---- the setback section (17th to 19th floors): the tower's foot widened by a pavilion either side, its parapet; the
    // pavilions' crests with a finial ----
    {
        WLIT = true;
        const double ext = 3.7, back = 0.6;              // the pavilions: 3.7 m out from the tower's sides, their fronts 0.6 m behind its front
        for (int e = -1; e <= 1; e += 2) {
            const double f0 = e * hw, f1 = e * (hw + ext);
            const P2 a = wt(f0, hw - back), b = wt(f1, hw - back), c = wt(f1, -hw), d = wt(f0, -hw);
            const P2 o = wt((f0 + f1) / 2, -back / 2);
            const Wall fr = wall_out(a.u, a.v, b.u, b.v, a.u - o.u + b.u - o.u, a.v - o.v + b.v - o.v);
            const Wall sd = wall_out(b.u, b.v, c.u, c.v, b.u - o.u + c.u - o.u, b.v - o.v + c.v - o.v);
            const Wall bk = wall_out(c.u, c.v, d.u, d.v, c.u - o.u + d.u - o.u, c.v - o.v + d.v - o.v);
            const Wall* ws[3] = {&fr, &sd, &bk};
            for (int k = 0; k < 3; k++) {
                const Wall& w = *ws[k]; const double L = w.len;
                trect(mb, w, 0, L, W_TOP - 0.5, WT_SET, 0);
                const int nwin = k == 1 ? 2 : 1;
                for (int i = 0; i < nwin; i++) {
                    const double x = L * (i + 0.5) / nwin;
                    if (!CLOSE) { rect(mb, w, x - 0.65, x + 0.65, W_TOP + 1.6, W_TOP + 7.8, 0.05, office(400 + k + 3 * (e + 1), i, 0, W_SHARE * 1.4)); continue; }
                    for (int f = 0; f < 2; f++) wwin(mb, w, x - 0.65, x + 0.65, W_TOP + 1.6 + f * 3.9, W_TOP + 3.9 + f * 3.9, 0.02, 0.22, office(400 + k + 3 * (e + 1), i, f, W_SHARE));
                }
                tblock(mb, w, -0.2, L + 0.2, WT_SET - 0.5, WT_SET, 0, 0.45, 1.04);
                if (CLOSE) { tblock(mb, w, 0, 0.5, W_TOP, WT_SET - 0.5, 0, 0.15, 1.05, false); tblock(mb, w, L - 0.5, L, W_TOP, WT_SET - 0.5, 0, 0.15, 1.05, false); }
                // the crest: a broken pediment over the face, scrolls at its ends, a finial on its middle
                const double m = L / 2;
                tblock(mb, w, m - 1.2, m + 1.2, WT_SET, WT_SET + 1.6, -0.2, 0.15, 1.06, false);
                wtri(mb, w, m - 1.4, WT_SET + 1.6, m + 1.4, WT_SET + 1.6, m, WT_CREST - 0.6, 0.15, wtc(WT_CREST, 1.06));
                if (CLOSE) wtri(mb, w, m - 1.4, WT_SET + 1.6, m + 1.4, WT_SET + 1.6, m, WT_CREST - 0.6, -0.2, wtc(WT_CREST, 0.9));
                if (CLOSE) wall_urn(mb, w, m, -0.05, WT_CREST - 1.2, 0.55, wtc(WT_CREST, 1.08));
                if (CLOSE) { wall_urn(mb, w, 0.25, -0.25, WT_SET, 0.5, wtc(WT_SET, 1.05)); wall_urn(mb, w, L - 0.25, -0.25, WT_SET, 0.5, wtc(WT_SET, 1.05)); }
            }
            face(mb, P(a.u, a.v, WT_SET), P(b.u, b.v, WT_SET), P(c.u, c.v, WT_SET), P(d.u, d.v, WT_SET), W_TAR, UP);
        }
    }
    // ---- the shaft from the main roof to the clocks: broad corner piers with sunk panels, three windows to a storey between them
    // (on the front its storeys run down through the main block: w_south) ----
    for (int k = 0; k < 4; k++) {
        WLIT = true;
        const Wall w = wt_wall(k, hw); const double L = w.len, cp = 2.35, y0 = k == 0 ? W_TOP - 0.3 : W_TOP - 0.3;
        const int id = 300 + k;
        tblock(mb, w, 0, cp, y0, WT_CLK1, 0, 0.12, 1.0, false);
        tblock(mb, w, L - cp, L, y0, WT_CLK1, 0, 0.12, 1.0, false);
        if (CLOSE) for (int e = 0; e < 2; e++) {                                    // the piers' sunk panels
            const double x0 = e ? L - cp + 0.45 : 0.45, x1 = e ? L - 0.45 : cp - 0.45;
            tblock(mb, w, x0, x1, y0 + 1.0, WT_CLK0 - 0.8, 0.04, 0.12, 0.9, false);
        }
        const double bw = (L - 2 * cp) / 3;
        for (int b = 0; b < 3; b++) {
            const double a = cp + b * bw, c = a + bw, m = (a + c) / 2;
            double y = y0;
            if (!CLOSE) {                                                       // far off: the bay's wall, two panes of three storeys
                trect(mb, w, a, c, y0, WT_CLK0, 0);
                for (int j = 0; j < 2; j++) rect(mb, w, m - 0.62, m + 0.62, W_TOP + 3 * j * W_FH + 0.95, W_TOP + (3 * j + 2) * W_FH + 3.0, 0.05, office(id, b, j, W_SHARE * 1.4));
                continue;
            }
            for (int f = 0; f < 7; f++) {
                const double fl = W_TOP + f * W_FH, g0 = fl + 0.95, g1 = fl + 3.0;
                if (g1 > WT_CLK0 - 0.2) break;
                trect(mb, w, a, c, y, g0, 0);
                wwin(mb, w, m - 0.62, m + 0.62, g0, g1, 0, 0.24, office(id, b, f, W_SHARE));
                trect(mb, w, a, m - 0.62, g0, g1, 0); trect(mb, w, m + 0.62, c, g0, g1, 0);
                y = g1;
            }
            trect(mb, w, a, c, y, WT_CLK0, 0);
        }
        // the clock stage: the square frame, its carved spandrels, the dial
        tblock(mb, w, cp, L - cp, WT_CLK0 - 0.5, WT_CLK0, 0, 0.3, 1.05);
        trect(mb, w, cp, L - cp, WT_CLK0, WT_CLK1, 0, 1.0);
        tblock(mb, w, L / 2 - 3.35, L / 2 + 3.35, WT_DIAL - 3.35, WT_DIAL + 3.35, 0, 0.12, 1.04, false);
        if (CLOSE) for (int q = 0; q < 4; q++) {                                    // the spandrels' scrolls in the frame's corners
            const double sx = L / 2 + (q % 2 ? 2.55 : -2.55), sy = WT_DIAL + (q / 2 ? 2.55 : -2.55);
            tblock(mb, w, sx - 0.55, sx + 0.55, sy - 0.55, sy + 0.55, 0.12, 0.26, 1.08, false);
        }
        w_clock(mb, w, L / 2, WT_DIAL, 2.985, 0.14);
        // the cornice over the clocks, the balustrade on it with a pinnacle at each corner
        tblock(mb, w, -0.55, L + 0.55, WT_CLK1, WT_CLK1 + 0.5, 0, 0.55, 1.05);
        tblock(mb, w, -0.55, L + 0.55, WT_CLK1 + 0.5, WT_BAL, 0, 0.7, 1.06);
        balustrade(mb, w, 0.5, L - 0.5, WT_BAL, 1.5, 0.45, wtc(WT_BAL, 1.04));
    }
    for (int q = 0; q < 4; q++) {                                                   // the corner pinnacles over the clocks
        const P2 c = wt((q % 2 ? 1 : -1) * (hw + 0.15), (q / 2 ? 1 : -1) * (hw + 0.15));
        urn(mb, c.u, c.v, WT_BAL, 0.95, wtc(WT_BAL + 1, 1.07));
    }
    face(mb, P(wt(-hw, hw).u, wt(-hw, hw).v, WT_BAL), P(wt(hw, hw).u, wt(hw, hw).v, WT_BAL), P(wt(hw, -hw).u, wt(hw, -hw).v, WT_BAL), P(wt(-hw, -hw).u, wt(-hw, -hw).v, WT_BAL), W_TAR, UP);
    // ---- the arched stage: set in, three tall windows to a face between pilasters, a pinnacle on each corner pier ----
    {
        const double h2 = 5.6;
        for (int k = 0; k < 4; k++) {
            const Wall w = wt_wall(k, h2); const double L = w.len;
            trect(mb, w, 0, L, WT_BAL - 0.2, WT_ARC0 + 0.3, 0);
            for (int i = 0; i < 3; i++) {
                const double x = L / 2 + (i - 1) * 2.9;
                arch_open(mb, w, x, 0.7, WT_ARC0 + 0.3, WT_ARC1 - 1.4, 0.3, wtc(WT_ARC1), office(320 + k, i, 0, 0.35));
                trect(mb, w, x - 0.7, x + 0.7, WT_ARC1 - 0.7, WT_ARC1, 0);
                if (CLOSE) tblock(mb, w, x - 0.95, x + 0.95, WT_ARC1 - 0.75, WT_ARC1 - 0.45, 0, 0.18, 1.06);       // the head's hood
            }
            for (int i = 0; i < 4; i++) {
                const double x = i == 0 ? 0 : i == 3 ? L : L / 2 + (i - 1.5) * 2.9;
                const double a = m_max(0.0, x - (i == 0 || i == 3 ? 0 : 0.75)), c = m_min(L, x + (i == 0 || i == 3 ? 0 : 0.75));
                if (i == 0) trect(mb, w, 0, L / 2 - 2.9 - 0.7, WT_ARC0 + 0.3, WT_ARC1, 0);
                else if (i == 3) trect(mb, w, L / 2 + 2.9 + 0.7, L, WT_ARC0 + 0.3, WT_ARC1, 0);
                else { trect(mb, w, a, c, WT_ARC0 + 0.3, WT_ARC1, 0); if (CLOSE) tblock(mb, w, x - 0.3, x + 0.3, WT_ARC0 + 0.3, WT_ARC1, 0, 0.15, 1.05, false); }
            }
            tblock(mb, w, -0.4, L + 0.4, WT_ARC1, WT_ARC1 + 0.8, 0, 0.6, 1.06);
        }
        for (int q = 0; q < 4; q++) {
            const P2 c = wt((q % 2 ? 1 : -1) * (h2 - 0.35), (q / 2 ? 1 : -1) * (h2 - 0.35));
            box(mb, c.u - 0.4, c.u + 0.4, c.v - 0.4, c.v + 0.4, WT_ARC1 + 0.8, WT_ARC1 + 2.2, wtc(WT_ARC1 + 1, 1.02), wtc(WT_ARC1 + 2, 1.05));
            if (CLOSE) urn(mb, c.u, c.v, WT_ARC1 + 2.2, 0.7, wtc(WT_ARC1 + 3, 1.07));
        }
    }
    // ---- the attic: set in again, a pedimented aedicule with a window on each face, volutes at the corners ----
    {
        const double h3 = 4.9, y0 = WT_ARC1 + 0.8;
        for (int k = 0; k < 4; k++) {
            const Wall w = wt_wall(k, h3); const double L = w.len, m = L / 2;
            trect(mb, w, 0, m - 1.2, y0, WT_ATT1, 0); trect(mb, w, m + 1.2, L, y0, WT_ATT1, 0);
            wwin(mb, w, m - 0.6, m + 0.6, y0 + 0.6, y0 + 3.0, 0, 0.25, office(330 + k, 0, 0, 0.3));
            trect(mb, w, m - 1.2, m - 0.6, y0, y0 + 3.0, 0); trect(mb, w, m + 0.6, m + 1.2, y0, y0 + 3.0, 0); trect(mb, w, m - 1.2, m + 1.2, y0, y0 + 0.6, 0);
            trect(mb, w, m - 1.2, m + 1.2, y0 + 3.0, WT_ATT1, 0);
            tblock(mb, w, m - 1.4, m + 1.4, y0, y0 + 3.6, 0, 0.3, 1.05, false);
            if (CLOSE) { rect(mb, w, m - 0.6, m + 0.6, y0 + 0.6, y0 + 3.0, 0.31, office(330 + k, 0, 0, 0.3)); }
            wtri(mb, w, m - 1.6, y0 + 3.6, m + 1.6, y0 + 3.6, m, y0 + 4.7, 0.3, wtc(y0 + 4, 1.06));
            tblock(mb, w, -0.3, L + 0.3, WT_ATT1 - 0.4, WT_ATT1, 0, 0.4, 1.05);
        }
        for (int q = 0; q < 4; q++) {                       // the corner volutes (a scroll leaning on the corner) and their urns
            const double sf = q % 2 ? 1 : -1, sn = q / 2 ? 1 : -1;
            const P2 c = wt(sf * (h3 + 0.2), sn * (h3 + 0.2));
            box(mb, c.u - 0.55, c.u + 0.55, c.v - 0.55, c.v + 0.55, y0, y0 + 2.6, wtc(y0 + 1, 1.04), wtc(y0 + 3, 1.06));
            urn(mb, c.u, c.v, y0 + 2.6, 0.8, wtc(y0 + 4, 1.08));
        }
        face(mb, P(wt(-h3, h3).u, wt(-h3, h3).v, WT_ATT1), P(wt(h3, h3).u, wt(h3, h3).v, WT_ATT1), P(wt(h3, -h3).u, wt(h3, -h3).v, WT_ATT1), P(wt(-h3, -h3).u, wt(-h3, -h3).v, WT_ATT1), wtc(WT_ATT1, 0.8), UP);
    }
    // ---- the rotunda: an octagonal podium with an urn at each corner, the ring colonnade round the core of the searchlight's
    // lantern (lit after dark), the entablature and its crown of urns, the stepped cap, the glazed cupola (the beacon), the spike ----
    {
        const P2 o = wt(0, 0); const double a8 = 0.6281 - PI / 8;          // (an octagon turned with the tower: its faces square to the front, whose normal lies 0.6281 rad from the frame's east)
        ring(mb, o.u, o.v, 3.9, WT_ATT1, 3.9, WT_POD1 - 0.4, 8, wtc(WT_ATT1 + 1, 1.0), a8, false);
        ring(mb, o.u, o.v, 4.15, WT_POD1 - 0.4, 4.15, WT_POD1, 8, wtc(WT_POD1, 1.05), a8, false);
        disc(mb, o.u, o.v, 4.15, WT_POD1, 8, wtc(WT_POD1, 0.85), true, a8);
        if (CLOSE) for (int k = 0; k < 8; k++) { const double a = a8 + 2 * PI * k / 8; urn(mb, o.u + 3.7 * m_cos(a), o.v + 3.7 * m_sin(a), WT_POD1, 0.5, wtc(WT_POD1 + 1, 1.08)); }
        const int nc = CLOSE ? 12 : 6; const double rc = 2.8;
        for (int k = 0; k < nc; k++) { const double a = 2 * PI * (k + 0.5) / nc; column(mb, o.u + rc * m_cos(a), o.v + rc * m_sin(a), 0.24, WT_POD1, WT_COL1, wtc(WT_COL1, 1.06)); }
        ring(mb, o.u, o.v, 1.85, WT_POD1, 1.85, WT_COL1, CLOSE ? 16 : 8, A(K(0.80, 0.78, 0.70), 0.05));     // the lantern's glass in the colonnade
        ring(mb, o.u, o.v, 3.15, WT_COL1, 3.2, WT_COL1 + 0.9, CLOSE ? 24 : 12, wtc(WT_COL1 + 1, 1.05));      // the entablature
        disc(mb, o.u, o.v, 3.15, WT_COL1, CLOSE ? 24 : 12, wtc(WT_COL1, 0.7), false);
        disc(mb, o.u, o.v, 3.2, WT_COL1 + 0.9, CLOSE ? 24 : 12, wtc(WT_COL1 + 1, 0.9), true);
        if (CLOSE) for (int k = 0; k < 12; k++) { const double a = 2 * PI * (k + 0.5) / 12; urn(mb, o.u + 2.9 * m_cos(a), o.v + 2.9 * m_sin(a), WT_COL1 + 0.9, 0.38, wtc(WT_CRN1, 1.08)); }
        ring(mb, o.u, o.v, 2.3, WT_COL1 + 0.9, 2.0, WT_CRN1 - 0.6, CLOSE ? 16 : 8, wtc(WT_CRN1, 1.04));
        ring(mb, o.u, o.v, 2.0, WT_CRN1 - 0.6, 1.5, WT_CRN1, CLOSE ? 16 : 8, wtc(WT_CRN1, 1.06));
        disc(mb, o.u, o.v, 1.5, WT_CRN1, CLOSE ? 16 : 8, wtc(WT_CRN1, 0.9), true);
        // the cupola: a lantern of glass 9 ft across between ribs, lit after dark (the revolving beacon of the report), its dome
        ring(mb, o.u, o.v, 1.37, WT_CRN1, 1.37, WT_CUP1 - 0.6, CLOSE ? 16 : 8, A(K(0.86, 0.84, 0.74), 0.04));
        if (CLOSE) for (int k = 0; k < 8; k++) { const double a = 2 * PI * k / 8; box(mb, o.u + 1.4 * m_cos(a) - 0.09, o.u + 1.4 * m_cos(a) + 0.09, o.v + 1.4 * m_sin(a) - 0.09, o.v + 1.4 * m_sin(a) + 0.09, WT_CRN1, WT_CUP1 - 0.6, wtc(WT_CUP1, 1.05), wtc(WT_CUP1, 1.05)); }
        ring(mb, o.u, o.v, 1.55, WT_CUP1 - 0.6, 1.55, WT_CUP1 - 0.3, CLOSE ? 16 : 8, wtc(WT_CUP1, 1.06));
        dome(mb, o.u, o.v, 1.5, WT_CUP1 - 0.3, 1.3, CLOSE ? 16 : 8, CLOSE ? 4 : 2, wtc(WT_CUP1 + 1, 1.08), 0.3);
        // the spike, silvered
        ring(mb, o.u, o.v, 0.34, WT_CUP1 + 0.9, 0.05, WT_TIP, CLOSE ? 8 : 4, FL(W_SPIKE));
        if (CLOSE) { ring(mb, o.u, o.v, 0.42, WT_CUP1 + 0.9, 0.42, WT_CUP1 + 1.5, 8, FL(W_SPIKE)); ring(mb, o.u, o.v, 0.3, WT_CUP1 + 3.5, 0.3, WT_CUP1 + 3.9, 8, FL(W_SPIKE)); }
    }
}

// the south building (1921): the front on the bridge plaza with the tower's foot and the vaulted entrance, the river front, Rush
// Street, the face over North Water Street (unlit after dark), the prow; the main roof
void w_south(MeshBuilder& mb) {
    const P2 a = WS_SE, b = WS_PROWE;
    const Wall front = wall_out(a.u, a.v, b.u, b.v, 0.8115, 0.5839);
    const double sT0 = 14.68, sT1 = 26.94;                 // the tower's front along it
    WLIT = true;
    w_face(mb, front, 0, sT0, 4, false, true);
    w_face(mb, front, sT1, front.len, 4, false, true);
    // the tower's front in the main block: its corner piers, three windows to a storey, the vaulted entrance at its foot
    {
        const Wall w = wall_out(wt(-WT_HW, WT_HW).u, wt(-WT_HW, WT_HW).v, wt(WT_HW, WT_HW).u, wt(WT_HW, WT_HW).v, 0.8093, 0.5874);
        const double L = w.len, cp = 2.35, bw = (L - 2 * cp) / 3, m = L / 2;
        tblock(mb, w, 0, cp, FY, W_TOP, 0, 0.25, 1.0, false);
        tblock(mb, w, L - cp, L, FY, W_TOP, 0, 0.25, 1.0, false);
        if (CLOSE) for (int e = 0; e < 2; e++) { const double x0 = e ? L - cp + 0.45 : 0.45, x1 = e ? L - 0.45 : cp - 0.45; tblock(mb, w, x0, x1, W_BASE + 1, W_TOP - 1, 0.17, 0.25, 0.9, false); }
        // the entrance: a round-headed opening two storeys high framed by twisted columns, the doors and a clock in its glass
        const double eh = 2.55, es = W_G2 - 0.4 - eh;
        trect(mb, w, cp, m - eh - 0.6, FY, W_BASE, 0); trect(mb, w, m + eh + 0.6, L - cp, FY, W_BASE, 0);
        trect(mb, w, m - eh - 0.6, m - eh, FY, es, 0); trect(mb, w, m + eh, m + eh + 0.6, FY, es, 0);
        arch_open(mb, w, m, eh, 0, es, 0.7, wtc(6), A(K(0.15, 0.14, 0.11), 0.02));
        trect(mb, w, m - eh - 0.6, m - eh, es, es + eh, 0); trect(mb, w, m + eh, m + eh + 0.6, es, es + eh, 0);
        trect(mb, w, m - eh - 0.6, m + eh + 0.6, es + eh, W_BASE, 0);
        if (CLOSE) {
            for (int e = -1; e <= 1; e += 2) {          // the twisted columns: a stack of turned drums, a capital
                const double x = m + e * (eh + 0.3);
                for (int q = 0; q < 6; q++) tblock(mb, w, x - 0.32 + 0.05 * (q % 2), x + 0.32 - 0.05 * (q % 2), 0.4 + q * (es - 0.4) / 6, 0.4 + (q + 1) * (es - 0.4) / 6, 0, 0.42 - 0.06 * (q % 2), 1.05, false);
                tblock(mb, w, x - 0.45, x + 0.45, es, es + 0.6, 0, 0.5, 1.08);
            }
            tblock(mb, w, m - eh - 0.5, m + eh + 0.5, es + eh + 0.2, es + eh + 0.9, 0, 0.35, 1.06);    // the archivolt's crown
            rect(mb, w, m - 1.9, m + 1.9, 0, 3.1, -0.62, W_BRONZE);                                       // the bronze doors' frame
            for (int q = 0; q < 3; q++) rect(mb, w, m - 1.7 + q * 1.2, m - 0.7 + q * 1.2, 0.1, 2.8, -0.6, A(K(0.16, 0.14, 0.11), 0.02));
            w_clock(mb, w, m, es - 0.6, 0.55, -0.6);
        }
        const double ys[2] = {W_G1 + 0.8, W_G2 + 0.6};
        for (int b2 = 0; b2 < 3; b2++) {               // the windows over the entrance's head and up the shaft
            const double a2 = cp + b2 * bw, c2 = a2 + bw, m2 = (a2 + c2) / 2;
            double y = W_BASE;
            (void)ys;
            if (!CLOSE) {
                trect(mb, w, a2, c2, W_BASE, W_TOP - 0.3, 0);
                for (int j = 0; j < 5; j++) { const int f0 = 3 * j, f1 = j == 4 ? 12 : 3 * j + 2; rect(mb, w, m2 - 0.62, m2 + 0.62, W_BASE + f0 * W_FH + 0.95, W_BASE + f1 * W_FH + 3.05, 0.05, office(310, b2, j, W_SHARE * 1.4)); }
                continue;
            }
            for (int f = 0; f < 13; f++) {
                const double fl = W_BASE + f * W_FH, g0 = fl + 0.95, g1 = fl + 3.05;
                trect(mb, w, a2, c2, y, g0, 0);
                wwin(mb, w, m2 - 0.62, m2 + 0.62, g0, g1, 0, 0.24, office(310, b2, f, W_SHARE));
                trect(mb, w, a2, m2 - 0.62, g0, g1, 0); trect(mb, w, m2 + 0.62, c2, g0, g1, 0);
                y = g1;
            }
            trect(mb, w, a2, c2, y, W_TOP - 0.3, 0);
        }
        tblock(mb, w, cp - 0.3, L - cp + 0.3, W_BASE - 0.55, W_BASE + 0.1, 0, 0.55, 1.04);
        tblock(mb, w, -0.2, L + 0.2, W_SC - 0.15, W_SC + 0.2, 0, 0.42, 1.03);
        tblock(mb, w, -0.2, L + 0.2, W_TOP - 0.5, W_TOP + 0.2, 0, 0.6, 1.04);
    }
    const Wall river = wall_out(WS_SE.u, WS_SE.v, WS_SW.u, WS_SW.v, 0.1, 1);
    w_face(mb, river, 0, river.len, 6, false, true, 2);
    const Wall rush = wall_out(WS_SW.u, WS_SW.v, WS_NW.u, WS_NW.v, -1, 0);
    w_face(mb, rush, 0, rush.len, 7, false, false, 1);
    WLIT = false;                                           // over North Water Street: no floodlight
    const Wall north = wall_out(WS_NW.u, WS_NW.v, WS_PROWN.u, WS_PROWN.v, 0.2, -1);
    w_face(mb, north, 0, north.len, 12, false, false);
    WLIT = true;
    const Wall prow = wall_out(WS_PROWN.u, WS_PROWN.v, WS_PROWE.u, WS_PROWE.v, 1, -0.8);
    trect(mb, prow, 0, prow.len, FY, W_COR, 0);
    tblock(mb, prow, 0, prow.len, W_COR - 0.95, W_COR, 0, 0.9, 1.04);
    const P2 roof[5] = {WS_PROWE, WS_PROWN, WS_NW, WS_SW, WS_SE};
    w_roof(mb, roof, 5, W_COR - 0.05, W_TAR);
}
// the north annex (1924): its front on Michigan Avenue in line with the south building's, Hubbard Street, Rush Street, the face over
// North Water Street (unlit after dark); the roof; the pavilion over the middle of its front
void w_annex(MeshBuilder& mb) {
    WLIT = true;
    const Wall east = wall_out(WN_SE.u, WN_SE.v, WN_NEC.u, WN_NEC.v, 0.92, 0.39);
    w_face(mb, east, 0, east.len, 5, true, true);
    const Wall cham = wall_out(WN_NEC.u, WN_NEC.v, WN_NE.u, WN_NE.v, 1, -1);
    trect(mb, cham, 0, cham.len, FY, W_COR, 0); tblock(mb, cham, 0, cham.len, W_COR - 0.95, W_COR, 0, 0.9, 1.04);
    const Wall hub = wall_out(WN_NE.u, WN_NE.v, WN_NW.u, WN_NW.v, 0, -1);
    w_face(mb, hub, 0, hub.len, 13, true, true);
    const Wall rush = wall_out(WN_NW.u, WN_NW.v, WN_SW.u, WN_SW.v, -1, 0);
    w_face(mb, rush, 0, rush.len, 7, true, false, 1);
    WLIT = false;
    const Wall south = wall_out(WN_SW.u, WN_SW.v, WN_SE.u, WN_SE.v, -0.2, 1);
    w_face(mb, south, 0, south.len, 12, true, false);
    WLIT = true;
    const P2 roof[5] = {WN_SE, WN_NEC, WN_NE, WN_NW, WN_SW};
    w_roof(mb, roof, 5, W_COR - 0.05, W_TAR);
    // ---- the pavilion: two tall storeys over the front's middle three bays, a cornice, a crested gable to the front and the back,
    // a pitched roof, a pinnacle ----
    const double L = east.len, m = L / 2, pw = 5.2, pd = 7.0, y0 = W_COR - 0.2, y1 = 76.6, yg = 82.6, yt = 86.4;
    const V3 in = east.n * -1.0;
    const Wall pf = east;                                                           // its front, in the face's plane
    double u0, v0, u1, v1;
    { const V3 p = pf.W(m - pw, 0) - C; u0 = dot(p, E); v0 = dot(p, S); }
    { const V3 p = pf.W(m + pw, 0) - C; u1 = dot(p, E); v1 = dot(p, S); }
    const V3 bo = in * pd;
    const double bu = dot(bo, E), bv = dot(bo, S);
    const Wall pb = wall_out(u1 + bu, v1 + bv, u0 + bu, v0 + bv, -dot(east.n, E), -dot(east.n, S));      // its back
    const Wall ps0 = wall_out(u0 + bu, v0 + bv, u0, v0, -dot(east.t, E), -dot(east.t, S));               // its sides
    const Wall ps1 = wall_out(u1, v1, u1 + bu, v1 + bv, dot(east.t, E), dot(east.t, S));
    const Wall* pw4[4] = {&pf, &pb, &ps0, &ps1};
    for (int k = 0; k < 4; k++) {
        const Wall& w = *pw4[k]; const double s0 = k == 0 ? m - pw : 0, s1 = k == 0 ? m + pw : w.len, l = s1 - s0;
        const int nwin = k < 2 ? 3 : 2;
        for (int i = 0; i < nwin; i++) {                    // two storeys: a window under, a round-headed one over, a panel between
            const double x = s0 + l * (i + 0.5) / nwin;
            wwin(mb, w, x - 0.75, x + 0.75, y0 + 1.2, y0 + 4.6, 0, 0.3, office(500 + k, i, 0, 0.3));
            trect(mb, w, x - 0.75, x + 0.75, y0 + 4.6, y0 + 5.6, 0, 0.96);
            arch_open(mb, w, x, 0.75, y0 + 5.6, y1 - 2.2, 0.3, wtc(y1), office(500 + k, i, 1, 0.3));
        }
        if (CLOSE) tblock(mb, w, s0, s1, y0 + 4.85, y0 + 5.25, 0, 0.25, 1.04);
        trect(mb, w, s0, s1, y0, y0 + 1.2, 0);
        for (int i = 0; i <= nwin; i++) {
            const double xa = i == 0 ? s0 : s0 + l * (i - 0.5) / nwin + 0.75, xb = i == nwin ? s1 : s0 + l * (i + 0.5) / nwin - 0.75;
            trect(mb, w, xa, xb, y0 + 1.2, y1 - 2.2 + 0.75, 0);
            if (CLOSE && i > 0 && i < nwin) tblock(mb, w, (xa + xb) / 2 - 0.25, (xa + xb) / 2 + 0.25, y0 + 1.2, y1 - 1.0, 0, 0.18, 1.05, false);
        }
        for (int i = 0; i < nwin; i++) { const double x = s0 + l * (i + 0.5) / nwin; trect(mb, w, x - 0.75, x + 0.75, y1 - 2.2 + 0.75, y1 - 0.6, 0); }
        trect(mb, w, s0, s1, y1 - 0.6, y1, 0);
        tblock(mb, w, s0 - 0.3, s1 + 0.3, y1, y1 + 0.7, 0, 0.55, 1.05);
        if (CLOSE) { tblock(mb, w, s0, s0 + 0.7, y0, y1, 0, 0.2, 1.04, false); tblock(mb, w, s1 - 0.7, s1, y0, y1, 0, 0.2, 1.04, false); }
        if (k < 2) {                                    // the crested gable: a steep pediment with scrolls, urns at its feet
            wtri(mb, w, s0 + 0.2, y1 + 0.7, s1 - 0.2, y1 + 0.7, (s0 + s1) / 2, yg, 0.1, wtc(yg, 1.06));
            if (CLOSE) {
                wtri(mb, w, s0 + 1.2, y1 + 1.2, s1 - 1.2, y1 + 1.2, (s0 + s1) / 2, yg - 1.4, 0.25, wtc(yg, 0.92));
                wall_urn(mb, w, s0 + 0.5, -0.1, y1 + 0.7, 0.75, wtc(yg, 1.08)); wall_urn(mb, w, s1 - 0.5, -0.1, y1 + 0.7, 0.75, wtc(yg, 1.08));
                wwin(mb, w, (s0 + s1) / 2 - 0.55, (s0 + s1) / 2 + 0.55, y1 + 1.6, y1 + 3.4, 0.25, 0.2, office(510 + k, 0, 0, 0.2));
            }
        }
    }
    // the pitched roof between the gables, and the pinnacle on its ridge's middle
    {
        const V3 f0 = pf.W(m - pw + 0.2, y1 + 0.7, 0.1), f1 = pf.W(m + pw - 0.2, y1 + 0.7, 0.1), fr = pf.W(m, yg, 0.1);
        const V3 b0 = f0 + in * (pd + 0.2), b1 = f1 + in * (pd + 0.2), br = fr + in * (pd + 0.2);
        face(mb, f0, b0, br, fr, wtc(yg, 0.82), UP + east.t * -1.0);
        face(mb, f1, b1, br, fr, wtc(yg, 0.78), UP + east.t);
        const V3 mid = (fr + br) * 0.5 - C;
        const double mu = dot(mid, E), mv = dot(mid, S), my = dot(mid, UP);
        box(mb, mu - 0.45, mu + 0.45, mv - 0.45, mv + 0.45, my - 1.0, my + 0.6, wtc(yt, 1.05), wtc(yt, 1.08));
        ring(mb, mu, mv, 0.35, my + 0.6, 0.05, yt, CLOSE ? 6 : 4, wtc(yt, 1.08));
    }
}
// the walkways: at the third floor facing the bridge plaza (by 1924) on an arcade over the way into North Water Street's well, and
// the enclosed bridge at the fourteenth floor (1931)
void w_bridges(MeshBuilder& mb) {
    WLIT = true;
    {
        const P2 a = {11.6, 4.0}, b = {24.6, -15.5};
        const Wall w = wall_out(a.u, a.v, b.u, b.v, 0.83, 0.56); const double L = w.len, dp = 3.6;
        // the arcade: three round arches on piers, the walkway's storey over them, its cornice and balustrade
        const double pw = 1.3, ah = (L - 4 * pw) / 3 / 2, ys = 6.4;
        for (int i = 0; i < 3; i++) {
            const double x = pw + ah + i * (2 * ah + pw);
            arch_open(mb, w, x, ah, 0, ys, dp, wtc(4), K(0.18, 0.18, 0.18));
        }
        for (int i = 0; i <= 3; i++) { const double x = i * (2 * ah + pw); tblock(mb, w, x, x + pw, FY, ys + ah, 0, 0.2, 1.0, false); }
        trect(mb, w, 0, L, ys + ah, W_G2, 0);
        for (int i = 0; i < 6; i++) { const double x = L * (i + 0.5) / 6; wwin(mb, w, x - 0.8, x + 0.8, W_G2 + 0.6, W_BASE - 1.0, 0, 0.22, office(600, i, 0, 0.4)); }
        for (int i = 0; i <= 6; i++) { const double xa = i == 0 ? 0 : L * (i - 0.5) / 6 + 0.8, xb = i == 6 ? L : L * (i + 0.5) / 6 - 0.8; trect(mb, w, xa, xb, W_G2, W_BASE, 0); }
        for (int i = 0; i < 6; i++) { const double x = L * (i + 0.5) / 6; trect(mb, w, x - 0.8, x + 0.8, W_G2, W_G2 + 0.6, 0); trect(mb, w, x - 0.8, x + 0.8, W_BASE - 1.0, W_BASE, 0); }
        tblock(mb, w, 0, L, W_BASE - 0.55, W_BASE + 0.1, 0, 0.5, 1.04);
        balustrade(mb, w, 0, L, W_BASE + 0.1, 1.2, 0.0, wtc(W_BASE + 1, 1.03));
        // its back over the well and its soffit (unlit after dark)
        WLIT = false;
        const Wall bk = Wall{w.o + w.n * -dp, w.t, w.n * -1.0, L};
        trect(mb, bk, 0, L, ys + ah, W_BASE, 0);
        for (int i = 0; i < 6; i++) { const double x = L * (i + 0.5) / 6; rect(mb, bk, L - x - 0.8, L - x + 0.8, W_G2 + 0.6, W_BASE - 1.0, 0.02, office(601, i, 0, 0.4)); }
        face(mb, w.W(0, W_BASE + 0.1, -dp), w.W(L, W_BASE + 0.1, -dp), w.W(L, W_BASE + 0.1, 0), w.W(0, W_BASE + 0.1, 0), W_TAR, UP);
        WLIT = true;
    }
    {
        // the fourteenth floor's bridge: a closed box on the 14th storey from the annex to the south building, a window to every
        // 2.4 m each side, a cornice; its corners on OpenStreetMap (way 1271821349)
        WLIT = false;
        const P2 n0 = {-7.4, -9.6}, n1 = {-4.9, -10.1}, s0 = {-8.9, 8.1}, s1 = {-6.4, 7.6};
        const double y0 = W_BASE + 10 * W_FH - 0.3, y1 = W_BASE + 11 * W_FH + 0.2;
        const Wall wa = wall_out(n0.u, n0.v, s0.u, s0.v, -1, 0), wb = wall_out(s1.u, s1.v, n1.u, n1.v, 1, 0);
        const Wall* ws[2] = {&wa, &wb};
        for (int k = 0; k < 2; k++) {
            const Wall& w = *ws[k]; const double L = w.len; const int n = 6;
            trect(mb, w, 0, L, y0, y0 + 1.0, 0); trect(mb, w, 0, L, y1 - 0.7, y1, 0);
            for (int i = 0; i < n; i++) {
                const double x = L * (i + 0.5) / n;
                wwin(mb, w, x - 0.6, x + 0.6, y0 + 1.0, y1 - 0.7, 0, 0.15, office(610 + k, i, 0, 0.35));
                const double xa = i == 0 ? 0 : L * (i - 0.5) / n + 0.6;
                trect(mb, w, xa, x - 0.6, y0 + 1.0, y1 - 0.7, 0);
            }
            trect(mb, w, L * (n - 0.5) / n + 0.6, L, y0 + 1.0, y1 - 0.7, 0);
            tblock(mb, w, -0.1, L + 0.1, y1 - 0.25, y1 + 0.15, 0, 0.3, 1.04);
        }
        face(mb, P(n0.u, n0.v, y0), P(n1.u, n1.v, y0), P(s1.u, s1.v, y0), P(s0.u, s0.v, y0), wtc(y0, 0.6), UP * -1.0);
        face(mb, P(n0.u, n0.v, y1), P(n1.u, n1.v, y1), P(s1.u, s1.v, y1), P(s0.u, s0.v, y1), W_TAR, UP);
        WLIT = true;
    }
}
void wrigley(MeshBuilder& mb) {
    WSEQ = 0;
    w_south(mb);
    w_annex(mb);
    w_bridges(mb);
    w_tower(mb);
    // The floodlights on the annex's roof that lit the tower (the photograph from the tower, 1950): banks of reflectors on stands
    if (CLOSE) for (int k = 0; k < 3; k++) {
        const double u = -6.0 + k * 4.5, v = -30.0 + k * 1.5;
        box(mb, u - 1.2, u + 1.2, v - 0.3, v + 0.3, W_COR, W_COR + 0.6, K(0.22, 0.22, 0.21), K(0.25, 0.25, 0.24));
        for (int q = 0; q < 4; q++) box(mb, u - 1.0 + q * 0.65, u - 0.55 + q * 0.65, v - 0.35, v + 0.1, W_COR + 0.6, W_COR + 1.1, K(0.30, 0.30, 0.29), A(K(0.9, 0.86, 0.72), 0.55));
    }
}
}   // namespace

// ============================================================================================================================
// The Jewelers Building
// ============================================================================================================================
namespace {
void jewelers(MeshBuilder& mb);
}

void river_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    if (m.kind == MODEL_WRIGLEY) wrigley(mb);
    else jewelers(mb);
}

namespace {
// The frame: u east along Wacker Drive, v south along Wabash Avenue, about the middle of the outline on OpenStreetMap (50.75 by
// 43.96 m; 162 by 140 ft in the Tribune of 1924). Heights from the architects' elevation of 22 May 1925, scaled to its 523 ft: the
// 2nd floor 4.81 m, the 5th 15.57, the 6th 19.11, storeys of 3.425 m to the 19th at 63.63, the 20th 67.10, the 23rd 77.36, the 24th
// (the main block's roof) 80.90; the 25th 85.43, the 26th 89.33, the 36th 123.3, the 40th 137.1, the dome's top 159.4 m.
const double JU = 25.375, JV = 21.98;
const double J_2 = 4.81, J_5 = 15.57, J_6 = 19.11, J_FH = 3.425, J_19 = 63.63, J_20 = 67.10, J_23 = 77.36, J_24 = 80.90;
const double J_COR = J_24 + 1.0, J_BAL = J_COR + 1.5;          // the main cornice's top, the balustrade's
const double J_25 = 85.43, J_26 = 89.33, J_36 = 123.3, J_SC = 126.3, J_ATT = 129.2, J_BALT = 130.6, J_DR0 = 133.0, J_DR1 = 144.0,
             J_DRC = 145.4, J_DOME = 147.6, J_DTOP = 157.6, J_TOP = 159.4;
// the tower's plan: its base (the 24th and 25th floors) 28.7 m square, the shaft 21.9, the belvedere's drum 8.5 m round between four
// corner piers [ESTIMATED from the 1925 elevation and photographs]
const double JB = 14.35, JT = 10.95, JDR = 8.5;
// the corner temples: centred 3.9 m in from both faces, their base 6.1 m square, the colonnade's 4.6 m
const double JK_U = JU - 3.9, JK_V = JV - 3.9;
// Floodlit after dark (the Tribune's photograph of 1929, a photograph of about 1935): the tower from its base up, the belvedere and
// the dome the brightest. 1950 not verified: lit by the skyline's rule (FLOODLIT). The sign (SIGN): ASSUMED in form and place,
// and NOT DRAWN since 29 December 2026, letters and frame (the owner's rule: no name that is still someone's today;
// docs/DATA.md, "Names and emblems still in use taken off").
const bool FLOODLIT = true, SIGN = false;
const Col J_TC = K(0.635, 0.57, 0.47), J_TCL = K(0.675, 0.61, 0.51), J_LIME = K(0.58, 0.57, 0.54), J_GREEN = K(0.19, 0.29, 0.24),
          J_DOMEC = K(0.50, 0.47, 0.42), J_TAR = K(0.24, 0.23, 0.22), J_BRONZE = K(0.23, 0.19, 0.13), J_SASH = K(0.13, 0.13, 0.13),
          J_STEEL = K(0.20, 0.20, 0.21), J_BULB = rgb(0.98, 0.94, 0.80, 0.03), J_SIGNBACK = K(0.30, 0.30, 0.31);
const double J_SHARE = 0.22;
int JSEQ = 0;
bool JLIT = false;                  // the part being built is floodlit
Col jc(Col c, double k = 1) { return FLIF(scale(c, k), JLIT && FLOODLIT); }
// a window, s0..s1 by y0..y1 `in` behind the face d: the glass, its reveals, the sashes' meeting rail
void jwin(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double in, Col glass, Col wallc) {
    rect(mb, w, s0, s1, y0, y1, d - in, glass);
    if (!CLOSE) return;
    face(mb, w.W(s0, y0, d), w.W(s0, y1, d), w.W(s0, y1, d - in), w.W(s0, y0, d - in), scale(wallc, 0.8), w.t);
    face(mb, w.W(s1, y0, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s1, y0, d - in), scale(wallc, 0.8), w.t * -1.0);
    face(mb, w.W(s0, y1, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s0, y1, d - in), scale(wallc, 0.6), UP * -1.0);
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y0, d - in), w.W(s0, y0, d - in), scale(wallc, 1.02), UP);
    rect(mb, w, s0, s1, (y0 + y1) / 2 - 0.035, (y0 + y1) / 2 + 0.035, d - in + 0.03, J_SASH);
}
// banded rustication on a pier from y0 to y1: a dark groove every `step` (close to only)
void bands(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double step, Col c) {
    if (!CLOSE) return;
    for (double y = y0 + step; y < y1 - 0.1; y += step) rect(mb, w, s0, s1, y - 0.05, y + 0.05, d + 0.015, scale(c, 0.84));
}

// Far off a face of the main block is its wall, the ground storey's glass, a pane to every three storeys of a window column (a bay's
// pair as one), the green band, the cornice and the balustrade's band
void j_face_far(MeshBuilder& mb, const Wall& w, int nb, bool shops) {
    const int id = JSEQ++;
    const double L = w.len, cw = 6.37, bw = (L - 2 * cw) / nb;
    const Col tc = jc(J_TC), tcl = jc(J_TCL);
    rect(mb, w, 0, L, FY, J_2, 0, J_LIME);
    rect(mb, w, 0, L, J_2, J_24 - 0.2, 0, tc);
    for (int b = -1; b <= nb; b++) {
        const bool corner = b < 0 || b == nb;
        const double m = b < 0 ? cw * 0.48 : b == nb ? L - cw * 0.48 : cw + (b + 0.5) * bw, hw = corner ? 0.62 : 1.5;
        rect(mb, w, m - hw, m + hw, 0.6, J_2 - 0.6, 0.05, shops || corner ? shopglass(hash2(id * 41 + b + 3, SEED + 5)) : office(id, b + 1, 0, 0.3));
        rect(mb, w, m - hw, m + hw, J_2 + 0.8, J_5 - 0.6, 0.05, office(id, b + 1, 1, 0.3));
        for (int j = 0; j < 6; j++) {
            const int f0 = 6 + 3 * j, f1 = f0 + 2;
            auto fy = [](int fl) { return fl <= 19 ? J_6 + (fl - 6) * J_FH : fl <= 22 ? J_20 + (fl - 20) * J_FH : J_23; };
            rect(mb, w, m - hw, m + hw, fy(f0) + 0.85, fy(f1) + 2.95, 0.05, office(id, b + 1, j + 2, J_SHARE * 1.4));
        }
    }
    rect(mb, w, 0, L, J_20 + J_FH - 0.5, J_20 + J_FH + 0.85, 0.07, J_GREEN);
    block(mb, w, -0.2, L + 0.2, J_6 - 0.8, J_6, 0, 0.75, tcl);
    block(mb, w, -0.4, L + 0.4, J_24 - 0.2, J_COR, 0, 1.15, tcl);
    rect(mb, w, 6.1, L - 6.1, J_COR, J_BAL, 0.0, scale(tcl, 0.85));
}
// One face of the main block from s = 0 to L: the corner elements (cw wide, a column of single windows in each, quoined), nb bays of
// paired windows between; the ground storey of limestone (the shops; on Wacker Drive the entrance in the middle three bays), the
// base's three storeys in their framed openings (on the entrance's bays three arched windows), the fifth floor's frieze of tondi and
// its cornice, the shaft (6th to 18th floors; the 18th's windows round-headed), the 19th between string courses, the 20th to 22nd
// with green spandrels (coats of arms on the 21st's piers), the 23rd between the cornice's brackets, the main cornice, the balustrade.
void j_face(MeshBuilder& mb, const Wall& w, int nb, bool entrance, bool shops) {
    if (!CLOSE) { j_face_far(mb, w, nb, shops); return; }
    const int id = JSEQ++;
    const double L = w.len, cw = 6.37, bw = (L - 2 * cw) / nb, PD = 0.25, in = 0.26;
    const Col tc = jc(J_TC), tcl = jc(J_TCL);
    // the window columns: the corner elements' single windows, the bays' pairs
    double xs[24]; double ww[24]; int nx = 0;
    xs[nx] = cw * 0.48; ww[nx++] = 1.25;
    for (int b = 0; b < nb; b++) { const double m = cw + (b + 0.5) * bw; xs[nx] = m - 0.86; ww[nx++] = 1.3; xs[nx] = m + 0.86; ww[nx++] = 1.3; }
    xs[nx] = L - cw * 0.48; ww[nx++] = 1.25;
    // ---- the ground storey: limestone, rusticated; the shops' windows in the bays, the entrance's doors ----
    {
        const Col ls = J_LIME;
        rect(mb, w, 0, L, FY, 0.6, 0, scale(ls, 0.92));
        for (int b = -1; b <= nb; b++) {
            const double a = b < 0 ? 0 : b == nb ? L - cw : cw + b * bw, c = b < 0 ? cw : b == nb ? L : cw + (b + 1) * bw;
            const double g0 = a + (b < 0 || b == nb ? 1.6 : 0.8), g1 = c - (b < 0 || b == nb ? 1.6 : 0.8);
            const bool door = entrance && b >= nb / 2 - 1 && b <= nb / 2 + 1;
            rect(mb, w, a, g0, 0.6, J_2, 0, ls); rect(mb, w, g1, c, 0.6, J_2, 0, ls);
            rect(mb, w, g0, g1, J_2 - 0.6, J_2, 0, ls);
            if (door) {
                opening(mb, w, g0, g1, 0.6, J_2 - 0.6, 0.6, ls, A(K(0.15, 0.135, 0.11), 0.02));
                if (CLOSE) for (int q = 1; q < 3; q++) { const double x = g0 + (g1 - g0) * q / 3; rect(mb, w, x - 0.06, x + 0.06, 0.6, J_2 - 0.6, -0.55, J_BRONZE); }
            } else if (shops || b < 0 || b == nb) {
                if (CLOSE) opening(mb, w, g0, g1, 0.6, J_2 - 0.6, 0.3, ls, shopglass(hash2(id * 41 + b + 3, SEED + 5)));
                else rect(mb, w, g0, g1, 0.6, J_2 - 0.6, 0.04, shopglass(hash2(id * 41 + b + 3, SEED + 5)));
            } else rect(mb, w, g0, g1, 0.6, J_2 - 0.6, 0, scale(ls, 0.95));
            bands(mb, w, a, g0, 0.6, J_2, 0, 0.6, ls); bands(mb, w, g1, c, 0.6, J_2, 0, 0.6, ls);
        }
        block(mb, w, 0, L, J_2 - 0.25, J_2 + 0.1, 0, 0.3, scale(ls, 1.04));
    }
    // ---- the base: storeys 2 to 4. Each bay a framed opening with its three storeys' windows; the corner elements solid but for a
    // window to a storey; over the entrance three arched windows two storeys high ----
    for (int b = -1; b <= nb; b++) {
        const bool corner = b < 0 || b == nb;
        const double a = b < 0 ? 0 : b == nb ? L - cw : cw + b * bw, c = b < 0 ? cw : b == nb ? L : cw + (b + 1) * bw, m = (a + c) / 2;
        const bool door = entrance && !corner && b >= nb / 2 - 1 && b <= nb / 2 + 1;
        if (corner) {
            rect(mb, w, a, c, J_2 + 0.1, J_5, 0, tc);
            const double x = b < 0 ? xs[0] : xs[nx - 1];
            for (int f = 0; f < 3; f++) jwin(mb, w, x - 0.62, x + 0.62, J_2 + 0.9 + f * 3.6, J_2 + 2.9 + f * 3.6, 0.02, in, office(id, b + 1, f, 0.3), tc);
            bands(mb, w, a, c, J_2 + 0.1, J_5, 0.02, 0.86, tc);
            continue;
        }
        const double fa = a + 0.55, fc = c - 0.55;                 // the frame
        rect(mb, w, a, fa, J_2 + 0.1, J_5, 0, tc); rect(mb, w, fc, c, J_2 + 0.1, J_5, 0, tc);
        if (CLOSE) { block(mb, w, fa - 0.18, fa, J_2 + 0.1, J_5 - 0.4, 0, 0.12, tcl, false); block(mb, w, fc, fc + 0.18, J_2 + 0.1, J_5 - 0.4, 0, 0.12, tcl, false); }
        if (door) {                                                 // an arched window two storeys high, the 4th floor's window over it
            const double hw = (fc - fa) / 2 - 0.3, ys = J_2 + 6.2 - hw;
            rect(mb, w, fa, fc, J_2 + 0.1, J_2 + 0.9, 0, tc);
            arch_open(mb, w, m, hw, J_2 + 0.9, ys, 0.45, tc, office(id, b + 30, 1, 0.5), 0);
            rect(mb, w, fa, m - hw, J_2 + 0.9, ys + hw, 0, tc); rect(mb, w, m + hw, fc, J_2 + 0.9, ys + hw, 0, tc);
            rect(mb, w, fa, fc, ys + hw, J_5 - 3.2, 0, tc);
            if (CLOSE) { block(mb, w, m - 0.55, m + 0.55, ys + hw - 0.1, ys + hw + 1.0, 0, 0.16, tcl, false); }      // the coat of arms in the spandrel
            jwin(mb, w, fa + 0.3, fc - 0.3, J_5 - 3.2, J_5 - 0.6, 0, in, office(id, b + 30, 2, J_SHARE), tc);
            rect(mb, w, fa, fc, J_5 - 0.6, J_5, 0, tc);
            continue;
        }
        double y = J_2 + 0.1;
        for (int f = 0; f < 3; f++) {
            const double g0 = J_2 + 0.8 + f * 3.62, g1 = g0 + 2.55;
            rect(mb, w, fa, fc, y, g0, 0, scale(tc, 0.96));
            jwin(mb, w, fa + 0.1, fc - 0.1, g0, g1, 0, in, office(id, b + 10, f, 0.3), tc);
            if (CLOSE) rect(mb, w, m - 0.06, m + 0.06, g0, g1, -in + 0.04, J_SASH);
            y = g1;
        }
        rect(mb, w, fa, fc, y, J_5, 0, scale(tc, 0.96));
    }
    // ---- the 5th floor: the frieze of tondi and its cornice ----
    rect(mb, w, 0, L, J_5, J_6 - 0.8, 0, tc);
    for (int i = 0; i < nx; i++) jwin(mb, w, xs[i] - 0.55, xs[i] + 0.55, J_5 + 0.6, J_6 - 1.2, 0.02, 0.2, office(id, i, 3, J_SHARE), tc);
    if (CLOSE) for (int b = 0; b <= nb; b++) {                      // the tondi between the bays
        const double x = cw + b * bw, y = J_5 + 1.6, r = 0.55;
        for (int q = 0; q < 8; q++) { const double a0 = 2 * PI * q / 8, a1 = 2 * PI * (q + 1) / 8; tri(mb, w.W(x, y, 0.1), w.W(x + r * m_cos(a0), y + r * m_sin(a0), 0.1), w.W(x + r * m_cos(a1), y + r * m_sin(a1), 0.1), tcl, w.n); }
    }
    block(mb, w, -0.2, L + 0.2, J_6 - 0.8, J_6, 0, 0.75, tcl);
    // ---- the shaft and the upper storeys: the piers between the window columns, the spandrels, the windows ----
    double prev = 0;
    for (int i = 0; i <= nx; i++) {                                 // the piers (the corner elements' and those between the pairs: rusticated)
        const double a = prev, c = i < nx ? xs[i] - ww[i] / 2 : L;
        if (c - a > 0.05) {
            const bool cornerp = i == 0 || i == nx;
            rect(mb, w, a, c, J_6, J_24, 0, tc);
            if (!cornerp && c - a > 0.5) { block(mb, w, a + 0.12, c - 0.12, J_6, J_19 - 0.3, 0, PD * 0.6, tc, false); bands(mb, w, a + 0.12, c - 0.12, J_6, J_19 - 0.3, PD * 0.6, J_FH / 2, tc); }
            if (cornerp) bands(mb, w, a, c, J_6, J_24 - 1.0, 0.0, 1.14, tc);
        }
        if (i < nx) prev = xs[i] + ww[i] / 2;
    }
    for (int i = 0; i < nx; i++) {
        const double a = xs[i] - ww[i] / 2, c = xs[i] + ww[i] / 2;
        double y = J_6;
        for (int f = 0; f < 18; f++) {                                // storeys 6 to 23
            const int fl = 6 + f;
            const double y0 = fl <= 19 ? J_6 + f * J_FH : fl <= 22 ? J_20 + (fl - 20) * J_FH : J_23;
            const double g0 = y0 + 0.85, g1 = y0 + 2.95;
            const bool green = fl == 21 || fl == 22;              // (the spandrels between the 20th, 21st and 22nd floors)
            if (g0 > y + 0.01) rect(mb, w, a, c, y, g0, -0.06, green ? J_GREEN : scale(tc, 0.97));
            if (fl == 18) {                                         // round-headed
                arch_open(mb, w, xs[i], ww[i] / 2, g0, g1 - ww[i] / 2, in, tc, office(id, i, f + 4, J_SHARE), -0.06);
            } else jwin(mb, w, a, c, g0, g1, -0.06, in, office(id, i, f + 4, J_SHARE), tc);
            y = g1;
        }
        rect(mb, w, a, c, y, J_24, -0.06, scale(tc, 0.97));
    }
    // the bands: the 19th floor's string courses, the 23rd's brackets, the main cornice and its dentils, the balustrade
    block(mb, w, -0.1, L + 0.1, J_19 - 0.35, J_19 + 0.05, 0, 0.45, tcl);
    block(mb, w, -0.1, L + 0.1, J_20 - 0.35, J_20 + 0.05, 0, 0.45, tcl);
    if (CLOSE) {
        for (int b = 0; b <= nb; b++) {                             // the coats of arms on the 21st floor's piers
            const double x = cw + b * bw, y = J_20 + J_FH + 1.6;
            block(mb, w, x - 0.42, x + 0.42, y - 0.6, y + 0.6, PD * 0.6, PD * 0.6 + 0.16, scale(tc, 1.08), true);
        }
        for (int i = 0; i <= nx; i++) {                             // the brackets of the 23rd floor
            const double x = i == 0 ? 0.3 : i == nx ? L - 0.3 : (xs[i - 1] + ww[i - 1] / 2 + xs[i] - ww[i] / 2) / 2;
            block(mb, w, x - 0.22, x + 0.22, J_23 + 0.3, J_24 - 0.2, 0, 0.55, tcl, true);
        }
    }
    block(mb, w, -0.4, L + 0.4, J_24 - 0.2, J_COR, 0, 1.15, tcl);
    if (CLOSE) for (double x = 0.3; x < L - 0.2; x += 0.9) block(mb, w, x - 0.1, x + 0.1, J_24 - 0.45, J_24 - 0.2, 0.2, 0.9, scale(tc, 0.9), false);
    // the balustrade, a pedestal over every bay's pier (the temples stand on the corners)
    balustrade(mb, w, 6.1, L - 6.1, J_COR, J_BAL - J_COR, 0.3, tcl);
    for (int b = 0; b <= nb; b++) { const double x = cw + b * bw; block(mb, w, x - 0.4, x + 0.4, J_COR, J_BAL + 0.3, 0, 0.45, tcl, false); }
}
// a corner temple: a square base, an open colonnade (rusticated corner piers, two columns to a face) round its water tank, the
// entablature, an attic with an oval light on each face, a dome and a finial (the Tribune of 4 July 1926; the 1925 elevation)
void j_temple(MeshBuilder& mb, double u, double v) {
    const Col tc = jc(J_TC), tcl = jc(J_TCL);
    const double b = 3.05, cl = 2.3, y0 = J_24 - 0.2, y1 = 85.9, y2 = 90.9, y3 = 92.2, y4 = 94.2, y5 = 97.4, yt = 98.9;
    if (!CLOSE) {                                     // far off: its base, the colonnade's dark box, the entablature and attic, the dome
        box(mb, u - b, u + b, v - b, v + b, y0, y1, tc, tc);
        box(mb, u - cl - 0.5, u + cl + 0.5, v - cl - 0.5, v + cl + 0.5, y1, y2, scale(tc, 0.62), tc);
        box(mb, u - b, u + b, v - b, v + b, y2, y4, tcl, tcl);
        dome(mb, u, v, b - 0.55, y4, y5 - y4, 6, 2, jc(J_DOMEC));
        return;
    }
    box(mb, u - b, u + b, v - b, v + b, y0, y1, tc, scale(tc, 0.8));
    box(mb, u - b - 0.15, u + b + 0.15, v - b - 0.15, v + b + 0.15, y1 - 0.4, y1, tcl, tcl);
    for (int q = 0; q < 4; q++) {                                    // the corner piers
        const double su = q % 2 ? 1 : -1, sv = q / 2 ? 1 : -1;
        box(mb, u + su * cl - 0.55, u + su * cl + 0.55, v + sv * cl - 0.55, v + sv * cl + 0.55, y1, y2, tc, tc);
    }
    if (CLOSE) for (int k = 0; k < 4; k++) for (int i = -1; i <= 1; i += 2) {      // the columns
        const double t = i * 0.75; double cu, cv;
        if (k == 0) { cu = u + t; cv = v - cl; } else if (k == 1) { cu = u + cl; cv = v + t; } else if (k == 2) { cu = u + t; cv = v + cl; } else { cu = u - cl; cv = v + t; }
        column(mb, cu, cv, 0.2, y1, y2, tcl);
    }
    ring(mb, u, v, 1.6, y1, 1.6, y2, CLOSE ? 10 : 6, K(0.16, 0.16, 0.15));        // the tank behind the columns
    box(mb, u - b, u + b, v - b, v + b, y2, y3, tcl, tcl);                          // the entablature
    box(mb, u - b - 0.3, u + b + 0.3, v - b - 0.3, v + b + 0.3, y3 - 0.4, y3, tcl, tcl);
    box(mb, u - b + 0.4, u + b - 0.4, v - b + 0.4, v + b - 0.4, y3, y4, tc, tc);   // the attic
    if (CLOSE) {
        for (int k = 0; k < 4; k++) {                                              // its oval lights
            const double du = k == 1 ? 1 : k == 3 ? -1 : 0, dv = k == 0 ? -1 : k == 2 ? 1 : 0, r = b - 0.38;
            const Wall w = wall_out(u + du * r - dv * 0.6, v + dv * r + du * 0.6, u + du * r + dv * 0.6, v + dv * r - du * 0.6, du, dv);
            rect(mb, w, 0.25, 0.95, y3 + 0.5, y4 - 0.4, 0.03, K(0.12, 0.12, 0.12));
        }
        for (int q = 0; q < 4; q++) { const double su = q % 2 ? 1 : -1, sv = q / 2 ? 1 : -1; urn(mb, u + su * (b - 0.2), v + sv * (b - 0.2), y3, 0.6, tcl); }
    }
    dome(mb, u, v, b - 0.55, y4, y5 - y4, CLOSE ? 12 : 6, CLOSE ? 4 : 2, jc(J_DOMEC), 0.3);
    ring(mb, u, v, 0.3, y5 - 0.1, 0.05, yt, 6, tcl);
}
// one of the tower's faces, k = 0 north, 1 east, 2 south, 3 west, a square half `h` wide
Wall j_twall(int k, double h) {
    if (k == 0) return wall_out(-h, -h, h, -h, 0, -1);
    if (k == 1) return wall_out(h, -h, h, h, 1, 0);
    if (k == 2) return wall_out(h, h, -h, h, 0, 1);
    return wall_out(-h, h, -h, -h, -1, 0);
}
void j_tower(MeshBuilder& mb) {
    JLIT = false;                                     // (the base below the floodlights on the 26th floor's promenade: dark)
    Col tc = jc(J_TC), tcl = jc(J_TCL);
    // ---- the base (24th and 25th floors): banded rustication, a row of small windows, the dentil cornice, the balustrade round the
    // 26th floor's promenade with urns at its corners ----
    for (int k = 0; k < 4; k++) {
        const Wall w = j_twall(k, JB); const double L = w.len;
        rect(mb, w, 0, L, J_24 - 0.3, J_26 - 0.8, 0, tc);
        bands(mb, w, 0, L, J_24, J_26 - 0.8, 0, 0.62, tc);
        if (CLOSE) for (int i = 0; i < 10; i++) { const double x = L * (i + 0.5) / 10; jwin(mb, w, x - 0.5, x + 0.5, J_25 + 0.5, J_25 + 1.9, 0.02, 0.2, office(700 + k, i, 0, 0.3), tc); }
        block(mb, w, -0.2, L + 0.2, J_26 - 0.8, J_26, 0, 0.6, tcl);
        if (CLOSE) for (double x = 0.3; x < L - 0.2; x += 0.5) block(mb, w, x - 0.07, x + 0.07, J_26 - 1.0, J_26 - 0.8, 0.1, 0.5, scale(tc, 0.9), true);
        balustrade(mb, w, 0.6, L - 0.6, J_26, 1.2, -0.1, tcl);
    }
    for (int q = 0; q < 4; q++) { const double su = q % 2 ? 1 : -1, sv = q / 2 ? 1 : -1; box(mb, su * (JB - 0.5) - 0.5, su * (JB - 0.5) + 0.5, sv * (JB - 0.5) - 0.5, sv * (JB - 0.5) + 0.5, J_26, J_26 + 1.4, tcl, tcl); urn(mb, su * (JB - 0.5), sv * (JB - 0.5), J_26 + 1.4, 0.8, tcl); }
    face(mb, P(-JB, -JB, J_26), P(JB, -JB, J_26), P(JB, JB, J_26), P(-JB, JB, J_26), J_TAR, UP);
    JLIT = true; tc = jc(J_TC); tcl = jc(J_TCL);
    // ---- the shaft (26th to 35th floors): the hexagonal corner piers in banded rustication, three pairs of windows to a face, the
    // 35th's round-headed; the 36th's band of round windows, the great cornice ----
    for (int k = 0; k < 4; k++) {
        const Wall w = j_twall(k, JT); const double L = w.len, cp = 2.9, in = 0.28;
        // the corner piers: their faces on this wall and the chamfer (a half of the hexagon's sides)
        block(mb, w, 0.55, cp, J_26 - 0.2, J_SC - 1.4, 0, 0.3, tc, false); block(mb, w, L - cp, L - 0.55, J_26 - 0.2, J_SC - 1.4, 0, 0.3, tc, false);
        bands(mb, w, 0.55, cp, J_26, J_SC - 1.4, 0.3, 0.85, tc); bands(mb, w, L - cp, L - 0.55, J_26, J_SC - 1.4, 0.3, 0.85, tc);
        face(mb, w.W(0, J_26 - 0.2, -0.25), w.W(0.55, J_26 - 0.2, 0.3), w.W(0.55, J_SC - 1.4, 0.3), w.W(0, J_SC - 1.4, -0.25), scale(tc, 0.92), w.n + w.t * -1.0);
        face(mb, w.W(L, J_26 - 0.2, -0.25), w.W(L - 0.55, J_26 - 0.2, 0.3), w.W(L - 0.55, J_SC - 1.4, 0.3), w.W(L, J_SC - 1.4, -0.25), scale(tc, 0.92), w.n + w.t);
        double xs[6]; const double bw = (L - 2 * cp) / 3;
        for (int b = 0; b < 3; b++) { const double m = cp + (b + 0.5) * bw; xs[2 * b] = m - 0.95; xs[2 * b + 1] = m + 0.95; }
        double prev = cp;
        for (int i = 0; i <= 6; i++) {
            const double a = prev, c = i < 6 ? xs[i] - 0.65 : L - cp;
            if (c - a > 0.05) { rect(mb, w, a, c, J_26 - 0.2, J_36, 0, tc); if (i > 0 && i < 6 && c - a > 1.0) { block(mb, w, a + 0.1, c - 0.1, J_26, J_36 - 0.6, 0, 0.18, tc, false); bands(mb, w, a + 0.1, c - 0.1, J_26, J_36 - 0.6, 0.18, 0.85, tc); } }
            if (i < 6) prev = xs[i] + 0.65;
        }
        for (int i = 0; i < 6; i++) {
            double y = J_26 - 0.2;
            if (!CLOSE) {
                rect(mb, w, xs[i] - 0.65, xs[i] + 0.65, J_26 - 0.2, J_36, -0.05, scale(tc, 0.96));
                for (int j = 0; j < 3; j++) { const double h = (J_36 - J_26) / 10; rect(mb, w, xs[i] - 0.65, xs[i] + 0.65, J_26 + 3 * j * h + 0.85, J_26 + (j == 2 ? 9 : 3 * j + 2) * h + 2.95, 0.02, office(720 + k, i, j, J_SHARE * 1.4)); }
                continue;
            }
            for (int f = 0; f < 10; f++) {
                const double y0 = J_26 + f * (J_36 - J_26) / 10, g0 = y0 + 0.85, g1 = y0 + 2.95;
                rect(mb, w, xs[i] - 0.65, xs[i] + 0.65, y, g0, -0.05, scale(tc, 0.96));
                if (f == 9) arch_open(mb, w, xs[i], 0.65, g0, g1 - 0.65, in, tc, office(720 + k, i, f, J_SHARE), -0.05);
                else jwin(mb, w, xs[i] - 0.65, xs[i] + 0.65, g0, g1, -0.05, in, office(720 + k, i, f, J_SHARE), tc);
                y = g1;
            }
            rect(mb, w, xs[i] - 0.65, xs[i] + 0.65, y, J_36, -0.05, scale(tc, 0.96));
        }
        // the 36th floor: a band of round windows between the corner piers, the cornice on its corbels
        rect(mb, w, 0.55, L - 0.55, J_36, J_SC - 1.4, 0, tc);
        const int no = CLOSE ? 10 : 0;
        for (int i = 0; i < no; i++) {
            const double x = cp + (L - 2 * cp) * (i + 0.5) / no, y = J_36 + 1.1, r = 0.55;
            for (int q = 0; q < 8; q++) { const double a0 = 2 * PI * q / 8, a1 = 2 * PI * (q + 1) / 8; tri(mb, w.W(x, y, 0.02), w.W(x + r * m_cos(a0), y + r * m_sin(a0), 0.02), w.W(x + r * m_cos(a1), y + r * m_sin(a1), 0.02), office(740 + k, i, 0, 0.25), w.n); }
        }
        block(mb, w, -0.6, L + 0.6, J_SC - 1.4, J_SC, 0, 1.05, tcl);
        if (CLOSE) for (double x = 0.0; x < L; x += 0.7) block(mb, w, x - 0.12, x + 0.12, J_SC - 1.9, J_SC - 1.4, 0.3, 0.95, scale(tc, 0.9), true);
        // ---- the attic (37th floor): relief panels between corner blocks; the balustrade with urns on its corners ----
        rect(mb, w, 0.4, L - 0.4, J_SC, J_ATT, 0, tc);
        if (CLOSE) for (int i = 0; i < 6; i++) { const double x = L * (i + 0.5) / 6; block(mb, w, x - 1.2, x + 1.2, J_SC + 0.6, J_ATT - 0.6, 0, 0.12, tcl, false); }
        block(mb, w, -0.1, 2.4, J_SC, J_ATT + 0.4, 0, 0.3, tcl, false); block(mb, w, L - 2.4, L + 0.1, J_SC, J_ATT + 0.4, 0, 0.3, tcl, false);
        block(mb, w, 0, L, J_ATT - 0.4, J_ATT, 0, 0.5, tcl);
        balustrade(mb, w, 2.4, L - 2.4, J_ATT, J_BALT - J_ATT, 0.2, tcl);
    }
    face(mb, P(-JT, -JT, J_ATT), P(JT, -JT, J_ATT), P(JT, JT, J_ATT), P(-JT, JT, J_ATT), J_TAR, UP);
    // ---- the belvedere: the drum (a band of round lights, twelve tall arched windows between pairs of columns, the restaurant's,
    // lit after dark), its cornice and attic with urns; four corner piers round it with urns on top ----
    {
        const int na = 12, seg = CLOSE ? 48 : 24;
        ring(mb, 0, 0, JDR, J_ATT, JDR, J_DR0, seg, tc, 0);
        // the arched windows: each in its own plane tangent to the drum
        for (int i = 0; i < na; i++) {
            const double a = 2 * PI * (i + 0.5) / na, cu = JDR * m_cos(a), cv = JDR * m_sin(a), tu = -m_sin(a), tv = m_cos(a);
            const double half = PI * JDR / na;                                     // half a bay's width along the drum
            const Wall w = wall_out(cu - tu * half, cv - tv * half, cu + tu * half, cv + tv * half, m_cos(a), m_sin(a));
            const double L = w.len, m = L / 2, hw = 0.85;
            arch_open(mb, w, m, hw, J_DR0 + 0.5, J_DR1 - 1.6 - hw, 0.35, tc, A(K(0.16, 0.15, 0.12), 0.18 + 0.4 * hash2(i, 3)));
            rect(mb, w, 0, m - hw, J_DR0, J_DR1, 0, tc); rect(mb, w, m + hw, L, J_DR0, J_DR1, 0, tc);
            rect(mb, w, m - hw, m + hw, J_DR0, J_DR0 + 0.5, 0, tc); rect(mb, w, m - hw, m + hw, J_DR1 - 1.6, J_DR1, 0, tc);
            if (CLOSE) column(mb, cu - tu * (half - 0.35) + m_cos(a) * 0.45, cv - tv * (half - 0.35) + m_sin(a) * 0.45, 0.28, J_DR0, J_DR1, tcl);
            if (CLOSE) column(mb, cu - tu * (half - 1.05) + m_cos(a) * 0.45, cv - tv * (half - 1.05) + m_sin(a) * 0.45, 0.24, J_DR0, J_DR1, tcl);
        }
        ring(mb, 0, 0, JDR + 0.9, J_DR1, JDR + 0.9, J_DRC, seg, tcl, 0);        // the entablature
        disc(mb, 0, 0, JDR + 0.9, J_DR1, seg, scale(tc, 0.7), false);
        ring(mb, 0, 0, JDR + 0.2, J_DRC, JDR + 0.2, J_DOME, seg, tc, 0);         // the attic
        disc(mb, 0, 0, JDR + 0.9, J_DRC, seg, scale(tc, 0.85), true);
        if (CLOSE) for (int i = 0; i < 12; i++) { const double a = 2 * PI * i / 12; urn(mb, (JDR + 0.55) * m_cos(a), (JDR + 0.55) * m_sin(a), J_DRC, 0.6, tcl); }
        for (int q = 0; q < 4; q++) {                                              // the corner piers
            const double su = q % 2 ? 1 : -1, sv = q / 2 ? 1 : -1, cu = su * 8.95, cv = sv * 8.95, h = 1.75;
            box(mb, cu - h, cu + h, cv - h, cv + h, J_ATT, J_DRC, tc, tcl);
            if (CLOSE) for (int k = 0; k < 4; k++) {                               // their sunk panels
                const Wall w = k == 0 ? wall_out(cu - h, cv - h, cu + h, cv - h, 0, -1) : k == 1 ? wall_out(cu + h, cv - h, cu + h, cv + h, 1, 0) : k == 2 ? wall_out(cu + h, cv + h, cu - h, cv + h, 0, 1) : wall_out(cu - h, cv + h, cu - h, cv - h, -1, 0);
                block(mb, w, 0.4, w.len - 0.4, J_DR0, J_DR1 - 0.5, -0.1, 0.0, scale(tc, 0.85), false);
            }
            box(mb, cu - h - 0.2, cu + h + 0.2, cv - h - 0.2, cv + h + 0.2, J_DRC - 0.5, J_DRC + 0.2, tcl, tcl);
            box(mb, cu - h + 0.4, cu + h - 0.4, cv - h + 0.4, cv + h - 0.4, J_DRC + 0.2, J_DRC + 1.0, tc, tcl);
            urn(mb, cu, cv, J_DRC + 1.0, 1.25, tcl);
        }
    }
    // ---- the dome: ribbed, a ring of little dormer windows (the 41st floor) at its foot, the oculus' ring and its cap on top ----
    {
        const double r = 7.3, h = J_DTOP - J_DOME;
        disc(mb, 0, 0, JDR + 0.2, J_DOME, CLOSE ? 48 : 24, jc(J_TCL, 0.85), true);                  // the attic's top round the dome's foot
        dome(mb, 0, 0, r, J_DOME, h, CLOSE ? 32 : 16, CLOSE ? 7 : 3, jc(J_DOMEC), 1.3);
        if (CLOSE) for (int i = 0; i < 16; i++) {                                // the ribs
            const double a = 2 * PI * i / 16;
            for (int j = 0; j < 6; j++) {
                const double t0 = (PI / 2) * j / 6 * 0.86, t1 = (PI / 2) * (j + 1) / 6 * 0.86;
                const V3 d = H(m_cos(a), m_sin(a)), sd = H(-m_sin(a), m_cos(a));
                const V3 p0 = P(0, 0, J_DOME + h * m_sin(t0)) + d * (r * m_cos(t0) + 0.15), p1 = P(0, 0, J_DOME + h * m_sin(t1)) + d * (r * m_cos(t1) + 0.15);
                face(mb, p0 - sd * 0.18, p0 + sd * 0.18, p1 + sd * 0.18, p1 - sd * 0.18, jc(J_DOMEC, 1.18), d * m_cos(t0) + UP * m_sin(t0));
            }
        }
        if (CLOSE) for (int i = 0; i < 8; i++) {                                  // the dormers
            const double a = 2 * PI * (i + 0.5) / 8, cu = (r - 0.2) * m_cos(a), cv = (r - 0.2) * m_sin(a), tu = -m_sin(a), tv = m_cos(a);
            const Wall w = wall_out(cu - tu * 0.7, cv - tv * 0.7, cu + tu * 0.7, cv + tv * 0.7, m_cos(a), m_sin(a));
            rect(mb, w, 0, 1.4, J_DOME, J_DOME + 1.7, 0.2, tc);
            rect(mb, w, 0.35, 1.05, J_DOME + 0.35, J_DOME + 1.35, 0.22, office(760, i, 0, 0.3));
            wtri(mb, w, -0.1, J_DOME + 1.7, 1.5, J_DOME + 1.7, 0.7, J_DOME + 2.4, 0.2, tcl);
        }
        ring(mb, 0, 0, 1.3, J_DTOP - 0.05, 1.3, J_DTOP + 0.8, CLOSE ? 12 : 6, tcl);
        ring(mb, 0, 0, 1.45, J_DTOP + 0.8, 0.9, J_TOP - 0.3, CLOSE ? 12 : 6, tcl);
        disc(mb, 0, 0, 0.9, J_TOP - 0.3, CLOSE ? 12 : 6, scale(J_TCL, 0.5), true);
    }
    JLIT = false;
}
// The PURE OIL sign [ASSUMED: the old record's note only; no photograph of it found]: letters of 4 m on a steel frame on the main
// block's roof behind the balustrade on Wacker Drive, facing the river, lit after dark (bulbs); their backs plain sheet metal.
void j_sign(MeshBuilder& mb) {
    const double v = -JV + 1.8, y0 = J_24, yl = 87.3, h = 4.0, L = 26.0;
    for (int i = 0; i <= 10; i++) {                                    // the frame: posts, rails, braces
        if (!CLOSE && i % 5) continue;
        const double u = -L / 2 + L * i / 10;
        box(mb, u - 0.09, u + 0.09, v + 0.25, v + 0.43, y0, yl + h / 2 + 0.4, J_STEEL, J_STEEL);
        if (CLOSE) { const V3 a = P(u, v + 0.34, yl + 0.5), b = P(u, v + 2.6, y0); face(mb, a + E * -0.06, a + E * 0.06, b + E * 0.06, b + E * -0.06, J_STEEL, S); }
    }
    for (int r = 0; r < 3; r++) { if (!CLOSE && r == 1) continue; const double y = yl - h / 2 - 0.2 + r * (h / 2 + 0.3); box(mb, -L / 2, L / 2, v + 0.27, v + 0.41, y - 0.08, y + 0.08, J_STEEL, J_STEEL); }
    const V3 o = P(0, v, yl);
    text3(mb, o, E * -1.0, UP, S * -1.0, "PURE OIL", h, 0.55, 1.15, J_BULB);           // (read from the north: to one's right is west)
    if (CLOSE) text3(mb, o + S * 0.12, E * -1.0, UP, S, "PURE OIL", h, 0.65, 1.15, J_SIGNBACK);
}
// the Elgin clock on the Wabash Avenue corner at the third floor: a box with a dial to each street, TIME under each, a canopy and a
// figure on it, a lantern of glass under it (the report's photograph)
void j_clock(MeshBuilder& mb) {
    const double cu = JU + 0.9, cv = -JV - 0.9, y0 = 7.6, y1 = 11.0, h = 1.15;
    box(mb, cu - h, cu + h, cv - h, cv + h, y0, y1, J_BRONZE, J_BRONZE);
    ring(mb, cu, cv, h * 1.1, y1, 0.3, y1 + 0.9, 8, J_BRONZE, PI / 8, false);
    ring(mb, cu, cv, h * 0.8, y0 - 0.9, h, y0, 8, A(K(0.6, 0.5, 0.3), 0.04), PI / 8, false);
    box(mb, cu - 0.2, cu + 0.2, cv - 0.2, cv + 0.2, y1 + 0.8, y1 + 2.0, J_BRONZE, J_BRONZE);
    const Wall wn = wall_out(cu - h, cv - h, cu + h, cv - h, 0, -1), we = wall_out(cu + h, cv - h, cu + h, cv + h, 1, 0);
    const Wall* ws[2] = {&wn, &we};
    for (int k = 0; k < 2; k++) {
        const Wall& w = *ws[k];
        const int n = CLOSE ? 16 : 8; const double s = w.len / 2, y = (y0 + y1) / 2 + 0.25, r = 0.9;
        for (int q = 0; q < n; q++) { const double a0 = 2 * PI * q / n, a1 = 2 * PI * (q + 1) / n; tri(mb, w.W(s, y, 0.04), w.W(s + r * m_cos(a0), y + r * m_sin(a0), 0.04), w.W(s + r * m_cos(a1), y + r * m_sin(a1), 0.04), rgb(0.92, 0.9, 0.84, 0.08), w.n); }
        if (CLOSE) {
            rect(mb, w, s - 0.04, s + 0.04, y, y + 0.55, 0.06, K(0.06, 0.06, 0.06));
            rect(mb, w, s, s + 0.45, y - 0.04, y + 0.04, 0.06, K(0.06, 0.06, 0.06));
            text3(mb, w.W(s, y0 + 0.32, 0.05), cross(w.n * -1.0, UP), UP, w.n, "TIME", 0.3, 0.05, 1.2, K(0.85, 0.82, 0.7));
        }
    }
}
void jewelers(MeshBuilder& mb) {
    JSEQ = 0; JLIT = false;
    const Wall wn = wall_out(-JU, -JV, JU, -JV, 0, -1);        // Wacker Drive (north), s from Holden Court
    const Wall we = wall_out(JU, -JV, JU, JV, 1, 0);           // Wabash Avenue (east), s from Wacker Drive
    const Wall ws = wall_out(JU, JV, -JU, JV, 0, 1);           // Haddock Place (south), s from Wabash Avenue
    const Wall ww = wall_out(-JU, JV, -JU, -JV, -1, 0);        // Holden Court (west), s from Haddock Place
    j_face(mb, wn, 7, true, true);
    j_face(mb, we, 6, false, true);
    j_face(mb, ws, 7, false, false);
    j_face(mb, ww, 6, false, false);
    face(mb, P(-JU, -JV, J_COR - 0.05), P(JU, -JV, J_COR - 0.05), P(JU, JV, J_COR - 0.05), P(-JU, JV, J_COR - 0.05), J_TAR, UP);
    for (int q = 0; q < 4; q++) j_temple(mb, (q % 2 ? 1 : -1) * JK_U, (q / 2 ? 1 : -1) * JK_V);
    j_tower(mb);
    if (SIGN) j_sign(mb);
    if (CLOSE) j_clock(mb);
}
}
