// The Tribune Tower (1925) and the Palmolive Building (1929) with the Lindbergh Beacon, on North Michigan Avenue, as they stood
// in June 1950 (MODEL_TRIBUNE, MODEL_PALMOLIVE).
//  - The Tribune Tower (John Mead Howells and Raymond M. Hood, the winning design of the Tribune's competition of 1922; built
//    1923-25), 435 N. Michigan Avenue, north of the river at Hubbard Street: a base of three storeys over the lot, 100 ft on
//    Michigan Avenue and 136 ft back to the printing plant of 1920, its arched entrance three storeys high with a carved stone
//    screen over the doors, Gothic screens framing the fourth floor's windows at the first setback; the shaft over the whole lot
//    to the 21st floor, where its rear part ends and the tower goes on square to the 24th, continuous piers between the windows;
//    over it the screen round the 25th floor's promenade, the octagonal crown set back at the 33rd and 34th floors, the piers at
//    the corners with their flying buttresses ("derived from the south tower of Rouen Cathedral"), 456 ft above Michigan Avenue,
//    and the flagstaff, 110 ft. Indiana limestone in variegated grays. From the Commission on Chicago Landmarks' staff summary
//    (1986), the Tribune's booklet Glimpses of Tribune Tower (1943), the Chicago Tribune of 7 July 1925, 16 December 1928 and
//    25 December 1938 (as quoted by Chicagology), photographs of 1932 (a postcard), 1950, 1952 and 1956 and of 2007 (Wikimedia
//    Commons), and OpenStreetMap's outline (way 150407241).
//  - The Palmolive Building (Holabird & Root, 1927-29), 919 N. Michigan Avenue at the south-east corner of Walton Place: two
//    storeys of shops over the lot, 231 ft on Walton Place; above, an I in plan, a core of seven bays by three rising to the 37th
//    floor between wings at the east and west ends, telescoping with setbacks at the 3rd, 11th, 18th, 22nd, 35th and 37th floors;
//    the bays standing out and set back by turns, the set-back ones dark channels of terra cotta spandrels; the 37th floor's
//    penthouse with its corners cut off, the limestone machinery penthouse, and the 150-ft mast of steel sheathed in aluminium
//    with the Lindbergh Beacon on its platform 602 ft above the street. From the Commission's report (1999, with the rental
//    brochure's plans of 1929), the National Register nomination (2003), the Chicago Tribune of 28 August 1930 and Modern
//    Mechanics of July 1930 (as quoted by Chicagology), photographs of about 1930 and 1956 and since, and OpenStreetMap's
//    outline (way 143756601).
// Night: the windows light one by one; the Tribune's crown lit amber (from December 1928, by concealed lamps); the Palmolive floodlit
// from its roof decks (372 projectors, Architectural Forum, May 1930), at every setback strongest at the deck and fading upward (the
// photographs of about 1930 to 1960), and its mast; the beacon's two beams (lindbergh_beacon, at the end). docs/DATA.md says what is
// ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "floodlight.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the street fronts, the ornament; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)
Col solid(Col c) { c.a = 255; return c; }
// a floodlit surface (flood, src/floodlight.h): once its lamps are on it shows its own colour in their light (a normal of length FL,
// gfx.h); they come on with the skyline's floodlit tops, once it is properly dark (skyline.cpp's threshold)
const double FL = 2;
// Where a band of floodlight is set (lit_band), a floodlit face has at each corner as much of the light as reaches its height. That is said
// by the normal's length (gfx.h, lit_length) and the colour stays the wall's own, so that by day nothing shows of it. DECK_LIGHT: how much
// there is at the lamps themselves. LIT_DARK: the share of it a dark face shows (terra cotta), which would else glow nearly as the stone does
double DECK_LIGHT = 1.0;
const double LIT_DARK = 0.5;
bool dark_face(Col c) { return c.r < 64 && c.g < 64 && c.b < 64; }
V3 lit_normal(V3 n, double nl, double y, Col c) { return n * (nl < 1.5 || !NLZ ? nl : lit_length(DECK_LIGHT * fade(y) * (dark_face(c) ? LIT_DARK : 1.0))); }
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk
// (no maths library here: the arc tangent by Newton's method on the tangent, from a rational first guess)
double m_atan2_approx(double y, double x) {
    const double ax = m_abs(x), ay = m_abs(y);
    if (ax < 1e-300 && ay < 1e-300) return 0;
    const double z = ay <= ax ? ay / ax : ax / ay;
    double a = z / (1 + 0.28086 * z * z);
    for (int i = 0; i < 3; i++) { const double c = m_cos(a); a -= (m_tan(a) - z) * c * c; }
    if (ay > ax) a = PI / 2 - a;
    if (x < 0) a = PI - a;
    return y < 0 ? -a : a;
}
double m_asin_approx(double x) { return m_atan2_approx(x, m_sqrt(m_max(0.0, 1 - x * x))); }

// a flat face, its normal from its diagonals, turned to look along `want`; nl 2: a surface a lamp lights (gfx.h). A tall one in a steep
// band (src/floodlight.h) is cut into lengths, up each of which the light falls by half at most: between its corners it is drawn evenly
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, double nl = 1) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    int m = 1;
    if (nl > 1.5 && NLZ) {
        if (m_abs(b.y - a.y) < m_abs(c.y - b.y)) { const V3 t = a; a = b; b = c; c = d; d = t; }      // (its upright edges: a to b, d to c)
        const double lo = m_min(a.y, b.y) - C.y, hi = m_max(a.y, b.y) - C.y;
        for (int i = 0; i < NLZ; i++) if (LZ[i].steep) while (m < 6 && m_pow(LZ[i].to, (m_min(hi, LZ[i].y1) - m_max(lo, LZ[i].y0)) / (LZ[i].y1 - LZ[i].y0) / m) < 0.45) m++;
    }
    u32 p = mb.vert(a, lit_normal(n, nl, a.y - C.y, col), col), q = mb.vert(d, lit_normal(n, nl, d.y - C.y, col), col);
    for (int k = 1; k <= m; k++) {
        const V3 e = k == m ? b : mix(a, b, (double)k / m), f = k == m ? c : mix(d, c, (double)k / m);
        const u32 r = mb.vert(e, lit_normal(n, nl, e.y - C.y, col), col), t = mb.vert(f, lit_normal(n, nl, f.y - C.y, col), col);
        mb.tri(p, r, t); mb.tri(p, t, q); p = r; q = t;
    }
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want, double nl = 1) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    mb.tri(mb.vert(a, lit_normal(n, nl, a.y - C.y, col), col), mb.vert(b, lit_normal(n, nl, b.y - C.y, col), col), mb.vert(c, lit_normal(n, nl, c.y - C.y, col), col));
}
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top, double nl = 1) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0, nl);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S, nl);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0, nl);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E, nl);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP, nl);
}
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
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside; `topLit`: its top in the light the rest is in
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true, double nl = 1, bool topLit = true) {
    rect(mb, w, s0, s1, y0, y1, d1, c, nl);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0, nl);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t, nl);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), topLit ? scale(c, 1.04) : solid(scale(c, 1.04)), UP, topLit ? nl : 1);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0, nl);
}
// a triangle in the wall's plane (a gable's face), d out of it
void wtri(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double s2, double y2, double d, Col c, double nl = 1) {
    tri(mb, w.W(s0, y0, d), w.W(s1, y1, d), w.W(s2, y2, d), c, w.n, nl);
}
// the side faces of an opening `in` deep, from s0 to s1 and y0 to y1 (its reveals, soffit and sill)
void reveals(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double in, Col c, bool sill = true, double nl = 1) {
    face(mb, w.W(s0, y0, d), w.W(s0, y1, d), w.W(s0, y1, d - in), w.W(s0, y0, d - in), scale(c, 0.78), w.t, nl);
    face(mb, w.W(s1, y0, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s1, y0, d - in), scale(c, 0.78), w.t * -1.0, nl);
    face(mb, w.W(s0, y1, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s0, y1, d - in), scale(c, 0.6), UP * -1.0, nl);
    if (sill) face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y0, d - in), w.W(s0, y0, d - in), scale(c, 1.02), UP, nl);
}
// a pointed arch over s0..s1, springing at ys, its apex at ya: the k + 1 points of its left half (from the springing up to the
// apex), the right half mirrored about the middle (two arcs struck from the springing line)
void arch_pts(double s0, double s1, double ys, double ya, int k, double* ps, double* py) {
    const double hw = (s1 - s0) / 2, rise = ya - ys, r = (hw * hw + rise * rise) / (2 * hw);       // the arc's radius: through both
    for (int i = 0; i <= k; i++) {                                                                   // springing points and the apex
        const double a = m_asin_approx(rise / r) * i / k;
        ps[i] = s0 + r - r * m_cos(a); py[i] = ys + r * m_sin(a);
    }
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

// Window strips between piers: the wall's face (d0 out of the plane) between the strips from s0 to s1; the strips centred at
// c[i], w wide, from y0, n storeys fh high, `rec` deep; in each storey the spandrel from the floor to the sill (wy0) and from the
// head (wy1) up to the next sill, the glass between them a little further in, the double-hung sashes' meeting rail across it;
// `arched`: the top storey's windows round-headed. Only the strips whose centres lie between s0 and s1. Far off the strips lie in
// the face, all glass, a pane to every three storeys, so the lit rooms show as blocks. nl, wallc and span: lit or not (the
// caller's), the glass never.
struct Cols { double c[48]; int n; double w; };
Cols cols_at(const double* c, int n, double w) { Cols r; r.n = n < 48 ? n : 48; r.w = w; for (int i = 0; i < r.n; i++) r.c[i] = c[i]; return r; }
Cols cols_even(double s0, double pitch, int n, double w) { Cols r; r.n = n < 48 ? n : 48; r.w = w; for (int i = 0; i < r.n; i++) r.c[i] = s0 + pitch * (i + 0.5); return r; }
void strips(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int n, double fh, const Cols& cl, double wy0, double wy1,
            double rec, Col wallc, Col span, int id, double share, double d0 = 0, double nl = 1, bool arched = false) {
    if (n <= 0) return;
    const double y1 = y0 + n * fh, hw = cl.w / 2;
    double s = s0;
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw;
        if (a > s + 1e-6) rect(mb, w, s, a, y0, y1, d0, wallc, nl);
        s = cl.c[i] + hw;
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, y0, y1, d0, wallc, nl);
    const double dr = CLOSE ? d0 - rec : d0;
    const Col sash = solid(scale(span, 0.45));
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw, b = cl.c[i] + hw;
        if (!CLOSE) {
            for (int j = 0; j < n; j += 3) { const int k = j + 2 < n ? j + 2 : n - 1; rect(mb, w, a, b, y0 + j * fh, y0 + (k + 1) * fh, dr, office(id, i, j, share)); }
            continue;
        }
        reveals(mb, w, a, b, y0, y1, d0, rec, wallc, true, nl);
        double yb = y0;
        for (int j = 0; j < n; j++) {
            const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
            if (g0 > yb + 1e-6) rect(mb, w, a, b, yb, g0, dr, span, nl);
            const Col gl = office(id, i, j, share);
            if (arched && j == n - 1) {                                     // a round head: the glass's half disc over its square part
                const double r = hw, yc = g1 - r;
                rect(mb, w, a, b, g0, yc, dr - 0.06, gl);
                for (int q = 0; q < 6; q++) {
                    const double t0 = PI * q / 6, t1 = PI * (q + 1) / 6;
                    tri(mb, w.W(cl.c[i], yc, dr - 0.06), w.W(cl.c[i] + r * m_cos(t0), yc + r * m_sin(t0), dr - 0.06), w.W(cl.c[i] + r * m_cos(t1), yc + r * m_sin(t1), dr - 0.06), gl, w.n);
                }
                rect(mb, w, a, b, yc, g1, dr, span, nl);
                rect(mb, w, a, b, (g0 + yc) / 2 - 0.035, (g0 + yc) / 2 + 0.035, dr - 0.09, sash);
            } else {
                rect(mb, w, a, b, g0, g1, dr - 0.06, gl);
                const double ym = (g0 + g1) / 2; rect(mb, w, a, b, ym - 0.035, ym + 0.035, dr - 0.03, sash);
            }
            yb = g1;
        }
        if (y1 > yb + 1e-6) rect(mb, w, a, b, yb, y1, dr, span, nl);
    }
}

// ---- roofs, pinnacles, polygons ----
// a square pinnacle centred at (u, v): its shaft w square from y0 to y1, a pyramid to yt; close to, a little gable each way at
// the pyramid's foot
void pinnacle(MeshBuilder& mb, double u, double v, double w, double y0, double y1, double yt, Col c, double nl = 1) {
    if (y1 > y0 + 0.01) box(mb, u - w / 2, u + w / 2, v - w / 2, v + w / 2, y0, y1, c, c, nl);
    const double h = w / 2 + 0.04;
    const V3 a = P(u - h, v - h, y1), b = P(u + h, v - h, y1), cc = P(u + h, v + h, y1), d = P(u - h, v + h, y1), apex = P(u, v, yt);
    tri(mb, a, b, apex, scale(c, 0.95), S * -1.0, nl); tri(mb, b, cc, apex, c, E, nl); tri(mb, cc, d, apex, scale(c, 0.9), S, nl); tri(mb, d, a, apex, scale(c, 0.86), E * -1.0, nl);
    if (CLOSE && yt - y1 > 0.9) for (int k = 0; k < 4; k++) {
        const double ang = PI / 2 * k; const V3 o = H(m_cos(ang), m_sin(ang)), side = H(-m_sin(ang), m_cos(ang));
        const V3 base = P(u, v, y1) + o * h;
        tri(mb, base - side * h, base + side * h, base + UP * (w * 0.8), c, o, nl);
    }
    if (CLOSE && yt - y1 > 1.2) for (int k = 0; k < 4; k++) {                  // crockets: little leaves up the pyramid's hips
        const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
        const V3 corner = P(u + su * h, v + sv * h, y1), hip = apex - corner, out = normalize(H(su, sv));
        for (int q = 1; q <= 2; q++) {
            const V3 p = corner + hip * (q / 3.0);
            tri(mb, p, p + out * (w * 0.38) + UP * (w * 0.12), p + UP * (w * 0.5), scale(c, 1.04), H(-sv, su), nl);
        }
    }
}
void wall_pinnacle(MeshBuilder& mb, const Wall& w, double s, double d, double wd, double y0, double y1, double yt, Col c, double nl = 1) {
    const V3 p = w.W(s, 0, d) - C; pinnacle(mb, dot(p, E), dot(p, S), wd, y0, y1, yt, c, nl);
}
// a Gothic gable standing up from y0: centred at s, hw half wide, its apex `rise` over y0, a slab th thick behind its face at d0
void gable(MeshBuilder& mb, const Wall& w, double s, double hw, double y0, double rise, double d0, double th, Col c, double nl = 1) {
    const double ya = y0 + rise, db = d0 - th;
    wtri(mb, w, s - hw, y0, s + hw, y0, s, ya, d0, c, nl);
    if (!CLOSE) return;
    tri(mb, w.W(s - hw, y0, db), w.W(s + hw, y0, db), w.W(s, ya, db), scale(c, 0.8), w.n * -1.0, nl);
    face(mb, w.W(s - hw, y0, d0), w.W(s, ya, d0), w.W(s, ya, db), w.W(s - hw, y0, db), scale(c, 1.06), UP * hw + w.t * -rise, nl);
    face(mb, w.W(s + hw, y0, d0), w.W(s, ya, d0), w.W(s, ya, db), w.W(s + hw, y0, db), scale(c, 0.94), UP * hw + w.t * rise, nl);
}
// the corners of a regular polygon of n sides about (u, v), h from its middle to each side's middle, side k facing the angle
// a0 + 2 pi k / n (from the frame's east toward its south); corner k begins side k
void polygon(int n, double u, double v, double h, double a0, double* cu, double* cv) {
    const double r = h / m_cos(PI / n);
    for (int k = 0; k <= n; k++) { const double a = a0 + 2 * PI * (k - 0.5) / n; cu[k] = u + r * m_cos(a); cv[k] = v + r * m_sin(a); }
}
Wall pside(const double* cu, const double* cv, int k, double a) { return wall_out(cu[k], cv[k], cu[k + 1], cv[k + 1], m_cos(a), m_sin(a)); }
// a polygonal prism's sides from y0 to y1 and (if `top`) its top
void prism(MeshBuilder& mb, int n, double u, double v, double h, double a0, double y0, double y1, Col c, bool top, double nl = 1) {
    double cu[17], cv[17]; polygon(n, u, v, h, a0, cu, cv);
    for (int k = 0; k < n; k++) {
        const double a = a0 + 2 * PI * k / n; const Wall w = pside(cu, cv, k, a);
        rect(mb, w, 0, w.len, y0, y1, 0, scale(c, 0.9 + 0.1 * m_cos(a + 2.4)), nl);
        if (top) tri(mb, P(u, v, y1), P(cu[k], cv[k], y1), P(cu[k + 1], cv[k + 1], y1), scale(c, 0.8), UP, nl);
    }
}
}   // namespace

// ============================================================================================================================
// The Tribune Tower
// ============================================================================================================================
namespace {
// The frame: u east along Hubbard Street (the tower's south side in 1950), v south along Michigan Avenue, centred on the lot.
// The base 31.3 m on Michigan Avenue (OpenStreetMap; 100 ft, the landmark summary, and its carved front a little proud of the
// tower) by 41.45 m back to the printing plant (136 ft); above the third floor the tower 100 ft (30.48 m) wide, set in 0.4 m;
// from the 22nd floor up it is square, the lot's west 100 ft.
const double TU = 20.72, TV = 15.64, TQ = 15.24;
const double TX0 = -TU + 0.4, TX1 = TX0 + 2 * TQ, TRE = TU - 0.4;      // the tower's west and east faces, the rear part's east face
const double TCU = (TX0 + TX1) / 2;                                    // the square tower's axis
// Storeys [estimated]: the ground storey 7.0 m (the lobby is about 30 ft high), the 2nd and 3rd 3.8 m: the first setback at
// 14.6 m; office storeys of 3.92 m: the rear part's roof at 81.3 m, the shaft's (the 24th floor's) at 97.0 m (the lidar survey
// of 2022, Illinois State Geological Survey, over Michigan Avenue at 186.8 m: 80.8 to 81.6 and 96.8 to 97.2 m; so the rear part
// ends four storeys under the promenade, a storey lower than the landmark summary's "twenty-first floor"; the model had 86.6
// and 98.6 m); the
// screen round the 25th floor's promenade to 108.0 m; the octagon's galleries at 125.5 and 133.5 m (its setbacks, at the 33rd
// and 34th floors in the landmark summary); the crown's top 139.0 m, 456 ft above Michigan Avenue (Glimpses of Tribune Tower,
// 1943); the flagstaff 110 ft over it (Tribune, 7 July 1925). The crown's parts scaled from the photograph of 1952.
const double T_G = 7.0, T_4 = 14.6, T_FH = 3.924, T_21 = T_4 + 17 * T_FH, T_24 = T_4 + 21 * T_FH;      // (T_21: the rear part's roof)
const double T_SCR = 108.0, T_33 = 125.5, T_34 = 133.5, T_TOP = 139.0, T_FLAG = T_TOP + 33.5;
const double OCT = 7.4, OCA = 4.1;          // the octagon: its half width across its flats, half its sides to the streets (the
                                            // diagonal sides narrower) [estimated from the photograph of 1952]
const double TPIER = 2.85, TPW = 1.35;      // the buttress piers: their middles from the corners along each face, half their width
const bool AMBER = true;                    // the crown lit amber after dark (Tribune, 16 December 1928); see docs/DATA.md
// Indiana limestone "in variegated shades of gray", darkened a little by the city's soot of 1950; the spandrels' panels dark
const Col TSTONE = K(0.655, 0.64, 0.595), TSTONE2 = K(0.70, 0.685, 0.64), TSPAN = K(0.30, 0.30, 0.31), TTAR = K(0.25, 0.25, 0.24);
const Col TBRZ = K(0.25, 0.20, 0.13), TCROWN = K(0.665, 0.61, 0.52);       // (the crown's stone a warm buff in the colour photograph of 1952)
int TSEQ = 0;
const double CNL = AMBER ? FL : 1;
Col crown(double k = 1) { Col c = scale(TCROWN, k); return AMBER ? flood(c) : c; }

// The window columns of a face of the square tower (30.48 m): a corner pier at each end, a narrow strip next to it, the pier that
// rises into a buttress pier of the crown, eight strips between the two [counted on photographs: about ten strips to a face]
const double TMID0 = 4.2;                   // where the eight middle strips begin, from each corner
void t_cols(Cols* edge, Cols* mid) {
    const double L = 2 * TQ, e[2] = {1.95, L - 1.95};
    *edge = cols_at(e, 2, 0.9);
    *mid = cols_even(TMID0, (L - 2 * TMID0) / 8, 8, 1.5);
}
// one face of the shaft, s0..s1 of the square tower's columns plus `rear` strips of the rear part beyond it (the north and south
// faces to the 21st floor), from y0 for n storeys; the last storey round-headed if `top`
void t_face(MeshBuilder& mb, const Wall& w, double y0, int n, bool top, int rear) {
    Cols ce, cm; t_cols(&ce, &cm);
    const double L = 2 * TQ; const int id = TSEQ++; const double sh = 0.34;
    strips(mb, w, 0, TMID0, y0, n, T_FH, ce, 0.9, 3.3, 0.42, TSTONE, TSPAN, id, sh, 0, 1, top);
    strips(mb, w, TMID0, L - TMID0, y0, n, T_FH, cm, 0.9, 3.3, 0.42, TSTONE, TSPAN, id + 300, sh, 0, 1, top);
    strips(mb, w, L - TMID0, L, y0, n, T_FH, ce, 0.9, 3.3, 0.42, TSTONE, TSPAN, id + 600, sh, 0, 1, top);
    if (rear) {
        const double rl = TRE - TX1, c3[3] = {L + 1.9, L + rl / 2, L + rl - 1.9};
        const Cols cr = cols_at(c3, 3, 1.5);
        strips(mb, w, L, L + rl, y0, n, T_FH, cr, 0.9, 3.3, 0.42, TSTONE, TSPAN, id + 900, sh, 0, 1, false);
    }
    if (!CLOSE) return;
    // the continuous piers standing out: the corner piers and the buttress piers broad, a rib on each pier between the strips
    const double y1 = y0 + n * T_FH;
    block(mb, w, 0, 1.1, y0, y1, 0, 0.22, TSTONE2, false);
    block(mb, w, L - 1.1, L, y0, y1, 0, 0.22, TSTONE2, false);
    block(mb, w, TPIER - 0.62, TPIER + 0.62, y0, y1, 0, 0.25, TSTONE2, false);
    block(mb, w, L - TPIER - 0.62, L - TPIER + 0.62, y0, y1, 0, 0.25, TSTONE2, false);
    for (int i = 0; i + 1 < cm.n; i++) { const double x = (cm.c[i] + cm.c[i + 1]) / 2; block(mb, w, x - 0.17, x + 0.17, y0, y1, 0, 0.12, TSTONE2, false); }
    // the spandrels' carved panels (sunk tracery: a panel and a pointed head over it) over the strips, every storey
    const Cols* all[2] = {&ce, &cm};
    for (int c = 0; c < 2; c++) for (int i = 0; i < all[c]->n; i++) for (int j = 0; j < n - 1; j++) {
        const double yb = y0 + j * T_FH + 3.3, x = all[c]->c[i], hw = all[c]->w / 2 - 0.25;
        rect(mb, w, x - hw, x + hw, yb + 0.2, yb + 1.1, -0.39, scale(TSPAN, 1.25));
        wtri(mb, w, x - hw, yb + 1.1, x + hw, yb + 1.1, x, yb + 1.45, -0.39, scale(TSPAN, 1.25));
    }
}

// The base: three storeys over the lot to the first setback, carved limestone. On Michigan Avenue the entrance, a pointed arch
// three storeys high with the stone screen over its two doors (the lobby behind lit from dusk), the windows either side; on the
// north and south fronts windows to every bay; at the head the Gothic screens before the fourth floor's windows.
void t_base_front(MeshBuilder& mb, const Wall& w, int nbay, bool portal) {
    const double L = w.len, cp = 1.6;
    const int id = TSEQ++;
    block(mb, w, 0, L, FY, 0.9, 0, 0.1, scale(TSTONE, 0.92), false);                       // the plinth
    block(mb, w, 0, cp, 0.9, T_4, 0, 0.14, TSTONE2, false);                                // the corner piers
    block(mb, w, L - cp, L, 0.9, T_4, 0, 0.14, TSTONE2, false);
    // the portal: 7.6 m wide, its arch springing at 9.2 m, its apex at 13.3 m, 1.6 m deep [estimated from photographs]
    const double pm = L / 2, p0 = pm - 3.8, p1 = pm + 3.8, ys = 9.2, ya = 13.3, din = 1.6;
    if (portal) { block(mb, w, cp, p0 - 0.9, T_G, T_G + 0.35, 0, 0.12, TSTONE2, true); block(mb, w, p1 + 0.9, L - cp, T_G, T_G + 0.35, 0, 0.12, TSTONE2, true); }
    else block(mb, w, cp, L - cp, T_G, T_G + 0.35, 0, 0.12, TSTONE2, true);                // the band over the ground storey
    block(mb, w, 0, L, T_4 - 0.55, T_4, 0, 0.18, TSTONE2, true);                           // the cornice at the setback
    double sections[2][2]; int ns = 0;
    if (portal) { sections[0][0] = cp; sections[0][1] = p0 - 0.9; sections[1][0] = p1 + 0.9; sections[1][1] = L - cp; ns = 2; }
    else { sections[0][0] = cp; sections[0][1] = L - cp; ns = 1; }
    for (int q = 0; q < ns; q++) {                                                         // the windows, bay by bay
        const double a = sections[q][0], b = sections[q][1];
        const int nb = portal ? 3 : nbay; const double bw = (b - a) / nb;
        if (!CLOSE) {                                                                      // far off: the wall, a pane to each window
            rect(mb, w, a, b, 0.9, T_4 - 0.55, 0, TSTONE);
            for (int k = 0; k < nb; k++) {
                const double m = a + (k + 0.5) * bw, hw = m_min(1.0, bw / 2 - 0.45);
                rect(mb, w, m - hw, m + hw, 1.2, 5.6, 0.03, A(K(0.13, 0.12, 0.10), 0.02 + 0.05 * hash2(id + k, q)));
                rect(mb, w, m - hw, m + hw, 7.9, 13.4, 0.03, office(id + 40 * q, k, 1, 0.4));
            }
            continue;
        }
        double s = a;
        for (int k = 0; k < nb; k++) {
            const double m = a + (k + 0.5) * bw, hw = m_min(1.0, bw / 2 - 0.45);
            // ground storey: tall windows (the lobby's and the offices', lit from dusk); 2nd: square; 3rd: pointed heads
            const double win[3][3] = {{1.2, 5.6, 0}, {7.9, 10.3, 0}, {11.5, 13.4, 1}};
            if (m - hw > s) rect(mb, w, s, m - hw, 0.9, T_4 - 0.55, 0, TSTONE);
            s = m + hw;
            double yb = 0.9;
            for (int f = 0; f < 3; f++) {
                const double g0 = win[f][0], g1 = win[f][1];
                if (g0 > yb) rect(mb, w, m - hw, m + hw, yb, g0, 0, TSTONE);
                const Col gl = f == 0 ? A(K(0.13, 0.12, 0.10), 0.02 + 0.05 * hash2(id + k, q)) : office(id + 40 * q, k, f, 0.4);
                if (win[f][2] > 0 && CLOSE) {                                              // a pointed head
                    const double sp = g1 - 1.0; double ps[4], py[4]; arch_pts(m - hw, m + hw, sp, g1, 3, ps, py);
                    rect(mb, w, m - hw, m + hw, g0, sp, -0.3, gl);
                    for (int i = 0; i < 3; i++) {
                        tri(mb, w.W(m, sp, -0.3), w.W(ps[i], py[i], -0.3), w.W(ps[i + 1], py[i + 1], -0.3), gl, w.n);
                        tri(mb, w.W(m, sp, -0.3), w.W(2 * m - ps[i], py[i], -0.3), w.W(2 * m - ps[i + 1], py[i + 1], -0.3), gl, w.n);
                        face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(m - hw, g1, 0), w.W(m - hw, py[i], 0), TSTONE, w.n);
                        face(mb, w.W(2 * m - ps[i], py[i], 0), w.W(2 * m - ps[i + 1], py[i + 1], 0), w.W(m + hw, g1, 0), w.W(m + hw, py[i], 0), TSTONE, w.n);
                    }
                    reveals(mb, w, m - hw, m + hw, g0, sp, 0, 0.3, TSTONE);
                } else {
                    rect(mb, w, m - hw, m + hw, g0, g1, CLOSE ? -0.3 : 0.02, gl);
                    if (CLOSE) {
                        reveals(mb, w, m - hw, m + hw, g0, g1, 0, 0.3, TSTONE);
                        if (f > 0) rect(mb, w, m - hw, m + hw, (g0 + g1) / 2 - 0.03, (g0 + g1) / 2 + 0.03, -0.27, K(0.14, 0.14, 0.14));
                        block(mb, w, m - hw - 0.18, m + hw + 0.18, g1 + 0.05, g1 + 0.28, 0, 0.13, TSTONE2, true);           // the hood mould
                        block(mb, w, m - hw - 0.18, m - hw - 0.02, g1 - 0.45, g1 + 0.05, 0, 0.13, TSTONE2, true);
                        block(mb, w, m + hw + 0.02, m + hw + 0.18, g1 - 0.45, g1 + 0.05, 0, 0.13, TSTONE2, true);
                    }
                }
                yb = g1;
            }
            if (T_4 - 0.55 > yb) rect(mb, w, m - hw, m + hw, yb, T_4 - 0.55, 0, TSTONE);
        }
        if (b > s) rect(mb, w, s, b, 0.9, T_4 - 0.55, 0, TSTONE);
    }
    if (!portal) return;
    // the jambs: buttresses standing out either side of the portal, pinnacled at the cornice
    for (int e = -1; e <= 1; e += 2) {
        const double x0 = e < 0 ? p0 - 0.9 : p1, x1 = x0 + 0.9;
        block(mb, w, x0, x1, 0.9, T_4 + 1.2, 0, 0.45, TSTONE2, false);
        if (CLOSE) wall_pinnacle(mb, w, (x0 + x1) / 2, 0.2, 0.6, T_4 + 1.2, T_4 + 1.9, T_4 + 3.6, TSTONE2);
    }
    // the wall round the arch: over its apex, and the spandrels between the arch and the rectangle round it
    rect(mb, w, p0, p1, ya, T_4 - 0.55, 0, TSTONE);
    const int NK = CLOSE ? 6 : 3; double ps[7], py[7]; arch_pts(p0, p1, ys, ya, NK, ps, py);
    for (int i = 0; i < NK; i++) {
        face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(ps[i + 1], ya, 0), w.W(ps[i], ya, 0), TSTONE, w.n);
        face(mb, w.W(2 * pm - ps[i], py[i], 0), w.W(2 * pm - ps[i + 1], py[i + 1], 0), w.W(2 * pm - ps[i + 1], ya, 0), w.W(2 * pm - ps[i], ya, 0), TSTONE, w.n);
    }
    // the opening: its back (the doors, the stone screen over them before the lobby's glass), the arch's soffit, the jambs
    const Col lobby = A(K(0.15, 0.135, 0.11), 0.02);
    rect(mb, w, p0, p1, 0, ys, -din, lobby);
    for (int i = 0; i < NK; i++) {
        tri(mb, w.W(pm, ys, -din), w.W(ps[i], py[i], -din), w.W(ps[i + 1], py[i + 1], -din), lobby, w.n);
        tri(mb, w.W(pm, ys, -din), w.W(2 * pm - ps[i], py[i], -din), w.W(2 * pm - ps[i + 1], py[i + 1], -din), lobby, w.n);
    }
    if (!CLOSE) return;
    face(mb, w.W(p0, 0, 0), w.W(p0, ys, 0), w.W(p0, ys, -din), w.W(p0, 0, -din), scale(TSTONE, 0.8), w.t);
    face(mb, w.W(p1, 0, 0), w.W(p1, ys, 0), w.W(p1, ys, -din), w.W(p1, 0, -din), scale(TSTONE, 0.8), w.t * -1.0);
    for (int i = 0; i < NK; i++) {
        face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(ps[i + 1], py[i + 1], -din), w.W(ps[i], py[i], -din), scale(TSTONE, 0.62), UP * -1.0 + w.t, 1);
        face(mb, w.W(2 * pm - ps[i], py[i], 0), w.W(2 * pm - ps[i + 1], py[i + 1], 0), w.W(2 * pm - ps[i + 1], py[i + 1], -din), w.W(2 * pm - ps[i], py[i], -din), scale(TSTONE, 0.62), UP * -1.0 - w.t, 1);
        // the archivolt's mouldings: a band round the arch standing out of the face
        face(mb, w.W(ps[i], py[i], 0.12), w.W(ps[i + 1], py[i + 1], 0.12), w.W(ps[i + 1] - 0.45, py[i + 1] + 0.25, 0.12), w.W(ps[i] - 0.45, py[i] + 0.1, 0.12), TSTONE2, w.n);
        face(mb, w.W(2 * pm - ps[i], py[i], 0.12), w.W(2 * pm - ps[i + 1], py[i + 1], 0.12), w.W(2 * pm - ps[i + 1] + 0.45, py[i + 1] + 0.25, 0.12), w.W(2 * pm - ps[i] + 0.45, py[i] + 0.1, 0.12), TSTONE2, w.n);
    }
    // the two doors (bronze framed, their glass lit) and the pier between them; the screen: mullions and transoms of carved
    // stone from over the doors to the arch, the lobby's light behind
    const double dd = -din + 0.05;
    block(mb, w, pm - 0.35, pm + 0.35, 0, 3.4, -din, -din + 0.3, TSTONE2, false);
    for (int e = -1; e <= 1; e += 2) {
        const double x0 = e < 0 ? p0 + 0.6 : pm + 0.35, x1 = e < 0 ? pm - 0.35 : p1 - 0.6;
        rect(mb, w, x0, x1, 0, 3.0, dd, A(K(0.16, 0.14, 0.11), 0.02));
        rect(mb, w, x0, x1, 3.0, 3.4, dd + 0.02, TBRZ);
        for (int q = 1; q < 3; q++) { const double x = x0 + (x1 - x0) * q / 3; rect(mb, w, x - 0.04, x + 0.04, 0, 3.0, dd + 0.03, TBRZ); }
    }
    for (double x = p0 + 0.55; x < p1 - 0.3; x += 0.62) {
        double top = ys; for (int i = 0; i < NK; i++) { const double a = m_min(ps[i], 2 * pm - ps[i]), b = m_max(ps[i], 2 * pm - ps[i]); if (x > a && x < b) top = py[i]; }
        block(mb, w, x - 0.09, x + 0.09, 3.4, top, -din, -din + 0.35, TSTONE2, false);
    }
    for (double y = 4.4; y < ya - 0.6; y += 1.15) {
        double a = p0, b = p1; for (int i = 0; i < NK; i++) if (py[i] < y) { a = ps[i]; b = 2 * pm - ps[i]; }
        block(mb, w, a + 0.05, b - 0.05, y - 0.08, y + 0.08, -din, -din + 0.3, TSTONE2, true);
    }
}
// the Gothic screens on the setback before the fourth floor's windows: over each strip a gable on slender posts, a pinnacle on
// each pier between (the landmark summary: "Gothic screens frame the windows of the fourth floor where the first setback
// occurs"), at the base's face line, 0.4 m before the tower's
void t_screens4(MeshBuilder& mb, const Wall& w, int rear) {
    if (!CLOSE) return;
    Cols ce, cm; t_cols(&ce, &cm);
    double xs[16]; int n = 0;
    xs[n++] = ce.c[0]; for (int i = 0; i < cm.n; i++) xs[n++] = cm.c[i]; xs[n++] = ce.c[1];
    if (rear) { const double L = 2 * TQ, rl = TRE - TX1; xs[n++] = L + 1.9; xs[n++] = L + rl / 2; xs[n++] = L + rl - 1.9; }
    const double d = 0.3;          // (out of the tower's face: on the base's cornice)
    for (int i = 0; i < n; i++) {
        const double x = xs[i];
        block(mb, w, x - 0.85, x - 0.7, T_4, T_4 + 2.0, d - 0.2, d, TSTONE2, false);
        block(mb, w, x + 0.7, x + 0.85, T_4, T_4 + 2.0, d - 0.2, d, TSTONE2, false);
        gable(mb, w, x, 0.92, T_4 + 2.0, 1.45, d, 0.2, TSTONE2);
        wall_pinnacle(mb, w, x + 1.28, d - 0.25, 0.42, T_4, T_4 + 2.3, T_4 + 3.7, TSTONE2);
    }
}

void t_crown_lit_box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1) { box(mb, u0, u1, v0, v1, y0, y1, crown(0.97), crown(1.03), CNL); }

// the screen round the promenade of the 25th floor, on the square tower's face line: a carved base, tall lancets of open tracery
// between mullions, a band and a cresting of little pinnacles; at each end a cluster of pinnacles. Far off, a band of stone.
void t_screen(MeshBuilder& mb, const Wall& w) {
    const double L = w.len, y0 = T_24, yb = T_24 + 1.1, ys = T_SCR - 2.3, yh = T_SCR - 1.5, yt = T_SCR - 0.6;
    if (!CLOSE) {
        rect(mb, w, 0, L, y0, yt, 0.05, crown(0.95), CNL);
        rect(mb, w, 0, L, y0, yt, -0.55, crown(0.8), CNL);
        face(mb, w.W(0, yt, 0.05), w.W(L, yt, 0.05), w.W(L, yt, -0.55), w.W(0, yt, -0.55), crown(1.05), UP, CNL);
        return;
    }
    block(mb, w, 0, L, y0, yb, -0.55, 0.05, crown(0.95), false, CNL);
    block(mb, w, 0, L, yh, yt, -0.55, 0.05, crown(1.0), true, CNL);
    block(mb, w, -0.05, L + 0.05, yt, yt + 0.3, -0.6, 0.12, crown(1.05), true, CNL);
    const int n = (int)(L / 0.95); const double st = L / n;
    for (int i = 0; i <= n; i++) {                                         // the mullions
        const double x = i * st;
        block(mb, w, x - 0.12, x + 0.12, yb, yh, -0.5, 0.0, crown(0.98), false, CNL);
    }
    for (int i = 0; i < n; i++) {                                          // the lancets' pointed heads, and a transom
        const double a = i * st + 0.12, b = (i + 1) * st - 0.12, m = (a + b) / 2;
        double ps[4], py[4]; arch_pts(a, b, ys, yh - 0.1, 3, ps, py);
        for (int q = 0; q < 3; q++) {
            face(mb, w.W(ps[q], py[q], -0.25), w.W(ps[q + 1], py[q + 1], -0.25), w.W(ps[q + 1], yh, -0.25), w.W(ps[q], yh, -0.25), crown(0.92), w.n, CNL);
            face(mb, w.W(2 * m - ps[q], py[q], -0.25), w.W(2 * m - ps[q + 1], py[q + 1], -0.25), w.W(2 * m - ps[q + 1], yh, -0.25), w.W(2 * m - ps[q], yh, -0.25), crown(0.92), w.n, CNL);
        }
        rect(mb, w, a, b, T_24 + 4.6, T_24 + 4.85, -0.2, crown(0.95), CNL);
        rect(mb, w, m - 0.04, m + 0.04, yb, ys + 0.3, -0.3, crown(0.95), CNL);
        if (i % 2 == 0) wall_pinnacle(mb, w, (i + 0.5) * st, -0.2, 0.26, yt + 0.3, yt + 0.6, yt + 1.6, crown(1.02), CNL);
    }
    for (int e = 0; e < 2; e++) {                                          // the corner clusters
        const double x = e ? L - 0.45 : 0.45;
        wall_pinnacle(mb, w, x, -0.45, 0.9, y0, yt + 1.4, yt + 4.2, crown(1.04), CNL);
    }
}

// the corners of the octagon, a square with its corners cut off: half its width across the flats h, half the length of its sides
// to the streets a (the cut sides shorter); side k facing the angle pi k / 4 (from the frame's east toward its south), corner k
// beginning side k
void octo(double u, double v, double h, double a, double* cu, double* cv) {
    const double pu[9] = {h, h, a, -a, -h, -h, -a, a, h}, pv[9] = {-a, a, h, h, a, -a, -h, -h, -a};
    for (int k = 0; k <= 8; k++) { cu[k] = u + pu[k]; cv[k] = v + pv[k]; }
}
// A buttress pier rising from the shaft's top near a corner, its middle at (pu, pv), 2.7 m square, its outer face a little proud
// of the screen's, to 120.5 m: blind arches round its top stage, a cap, pinnacles; and its flying buttress to the octagon, a
// bridge of stone from the pier's top to the octagon's cut side with a pointed arch open under it [from the photograph of 1952]
void t_pier(MeshBuilder& mb, double pu, double pv) {
    const double hw = TPW, top = 120.5;
    t_crown_lit_box(mb, pu - hw, pu + hw, pv - hw, pv + hw, T_24, top);
    t_crown_lit_box(mb, pu - hw - 0.12, pu + hw + 0.12, pv - hw - 0.12, pv + hw + 0.12, top, top + 0.5);
    if (CLOSE) {
        for (int k = 0; k < 4; k++) {
            const double a = PI / 2 * k; const V3 o = H(m_cos(a), m_sin(a)), sd = H(-m_sin(a), m_cos(a));
            const Wall w{P(pu, pv, 0) + o * hw - sd * hw, sd, o, 2 * hw};
            for (int q = 0; q < 2; q++) {                                      // two blind lancets on each face of the top stage
                const double x0 = 0.35 + q * (hw - 0.1), x1 = x0 + hw - 0.6;
                rect(mb, w, x0, x1, top - 7.0, top - 2.2, 0.02, crown(0.72), CNL);
                wtri(mb, w, x0, top - 2.2, x1, top - 2.2, (x0 + x1) / 2, top - 1.3, 0.02, crown(0.72), CNL);
            }
            rect(mb, w, 0, 2 * hw, T_SCR + 0.4, T_SCR + 0.7, 0.04, crown(1.08), CNL);       // a string course at the screen's head
        }
        for (int k = 0; k < 4; k++) {
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
            pinnacle(mb, pu + su * (hw - 0.2), pv + sv * (hw - 0.2), 0.4, top + 0.5, top + 1.3, top + 2.9, crown(1.05), CNL);
        }
    }
    pinnacle(mb, pu, pv, 1.0, top + 0.5, top + 2.0, top + 4.6, crown(1.06), CNL);
    // the flyer: toward the octagon's middle, from the pier's inner face to the octagon's face
    V3 dir = H(TCU - pu, -pv); const double dl = length(dir); dir = dir * (1.0 / dl);
    const double du = dot(dir, E), dv = dot(dir, S);
    double r = 1e9;
    for (int k = 0; k < 8; k++) {
        const double a = PI / 4 * k, dk = k % 2 ? (OCT + OCA) / 1.41421356 : OCT, c = -(du * m_cos(a) + dv * m_sin(a));
        if (c > 1e-3) r = m_min(r, dk / c);
    }
    const double len = dl - r + 0.3 - hw, th = 0.5;
    const V3 nside = H(-dv, du);
    const Wall fw{P(pu, pv, 0) + dir * hw, dir, nside, len};
    const int NK = CLOSE ? 4 : 2; double ps[5], py[5]; arch_pts(0, len, T_SCR + 0.6, 115.0, NK, ps, py);
    const double yt0 = 117.8, yt1 = 118.6;
    auto ytop = [&](double x) { return yt0 + (yt1 - yt0) * x / len; };
    for (int e = -1; e <= 1; e += 2)
        for (int i = 0; i < NK; i++) {
            const double qa = len - ps[i], qb = len - ps[i + 1];
            face(mb, fw.W(ps[i], py[i], e * th), fw.W(ps[i + 1], py[i + 1], e * th), fw.W(ps[i + 1], ytop(ps[i + 1]), e * th), fw.W(ps[i], ytop(ps[i]), e * th), crown(0.93), nside * (double)e, CNL);
            face(mb, fw.W(qa, py[i], e * th), fw.W(qb, py[i + 1], e * th), fw.W(qb, ytop(qb), e * th), fw.W(qa, ytop(qa), e * th), crown(0.93), nside * (double)e, CNL);
        }
    face(mb, fw.W(0, yt0, -th), fw.W(len, yt1, -th), fw.W(len, yt1, th), fw.W(0, yt0, th), crown(1.05), UP, CNL);
    for (int i = 0; i < NK; i++) {                                             // the arch's soffit
        face(mb, fw.W(ps[i], py[i], -th), fw.W(ps[i + 1], py[i + 1], -th), fw.W(ps[i + 1], py[i + 1], th), fw.W(ps[i], py[i], th), crown(0.7), UP * -1.0, CNL);
        face(mb, fw.W(len - ps[i], py[i], -th), fw.W(len - ps[i + 1], py[i + 1], -th), fw.W(len - ps[i + 1], py[i + 1], th), fw.W(len - ps[i], py[i], th), crown(0.7), UP * -1.0, CNL);
    }
    if (CLOSE) for (int q = 1; q < 4; q++) {                                   // little pinnacles along the bridge's top
        const V3 at = fw.W(len * q / 4, ytop(len * q / 4), 0) - C;
        pinnacle(mb, dot(at, E), dot(at, S), 0.3, ytop(len * q / 4), ytop(len * q / 4) + 0.5, ytop(len * q / 4) + 1.5, crown(1.05), CNL);
    }
}

// The octagonal crown: its main stage from the promenade to the gallery at 125.5 m, its windows by storeys (a bay of two lights up
// the sides to the streets, one light on the cut sides), tall shafts at its corners rising into pinnacles; the gallery's openwork
// parapet; the upper stage set in, a tall arched window to each side, its gallery; the lantern at the top and its crest of
// pinnacles; the flagstaff.
void t_octagon(MeshBuilder& mb) {
    double cu[9], cv[9]; octo(TCU, 0, OCT, OCA, cu, cv);
    const int id = TSEQ++;
    const int nfl = 7; const double fh = (T_33 - T_24) / nfl;
    for (int k = 0; k < 8; k++) {
        const double a = PI / 4 * k; const Wall w = pside(cu, cv, k, a); const double L = w.len;
        const bool main = k % 2 == 0;
        double c1[2]; int nc = 0;
        if (main) { c1[0] = L / 2 - 0.75; c1[1] = L / 2 + 0.75; nc = 2; } else { c1[0] = L / 2; nc = 1; }
        const Cols cl = cols_at(c1, nc, main ? 1.15 : 1.0);
        strips(mb, w, 0, L, T_24, nfl, fh, cl, 0.9, 3.2, 0.35, crown(0.96), crown(0.7), id + k, 0.3, 0, CNL, true);
        if (CLOSE && main) block(mb, w, L / 2 - 0.17, L / 2 + 0.17, T_24, T_33, -0.35, 0.05, crown(1.0), false, CNL);       // the bay's middle mullion
        if (CLOSE) for (int j = 1; j < nfl; j += 2) rect(mb, w, 0.25, L - 0.25, T_24 + j * fh - 0.1, T_24 + j * fh + 0.08, 0.06, crown(1.05), CNL);
        // the gallery at 125.5 m: a band of little arches (openwork) between the corner shafts, a coping
        block(mb, w, -0.1, L + 0.1, T_33 - 0.3, T_33 + 0.2, 0, 0.25, crown(1.04), true, CNL);
        if (CLOSE) {
            const int nq = (int)(L / 0.9); for (int q = 0; q <= nq; q++) { const double x = L * q / nq; block(mb, w, x - 0.1, x + 0.1, T_33 + 0.2, T_33 + 1.4, -0.2, 0.05, crown(1.0), false, CNL); }
            block(mb, w, -0.1, L + 0.1, T_33 + 1.4, T_33 + 1.65, -0.25, 0.1, crown(1.05), true, CNL);
        } else rect(mb, w, 0, L, T_33 + 0.2, T_33 + 1.65, 0.05, crown(1.0), CNL);
    }
    flat(mb, TX0, -TQ, TX1, TQ, T_24, TTAR);                                   // the promenade's paving
    for (int k = 0; k < 8; k++)                                                // the corner shafts and their pinnacles
        pinnacle(mb, cu[k], cv[k], 0.95, T_SCR - 2.0, T_33 + 4.2, T_33 + 7.4, crown(1.06), CNL);
    // the upper stage, set in: a tall arched window on each side, its gallery
    double du[9], dv[9]; octo(TCU, 0, OCT - 1.1, OCA - 0.6, du, dv);
    for (int k = 0; k < 8; k++) {
        const double a = PI / 4 * k; const Wall w = pside(du, dv, k, a); const double L = w.len;
        const double c1[1] = {L / 2}; const Cols cl = cols_at(c1, 1, k % 2 ? 0.9 : 1.6);
        strips(mb, w, 0, L, T_33, 1, T_34 - T_33, cl, 0.9, 6.6, 0.3, crown(0.97), crown(0.72), id + 20 + k, 0.25, 0, CNL, true);
        if (CLOSE && k % 2 == 0) for (int j = 0; j < 3; j++) rect(mb, w, L / 2 - 0.8, L / 2 + 0.8, T_33 + 2.6 + j * 1.6, T_33 + 2.72 + j * 1.6, -0.26, crown(1.0), CNL);
        block(mb, w, -0.1, L + 0.1, T_34 - 0.3, T_34 + 1.2, -0.2, 0.2, crown(1.04), true, CNL);
        face(mb, P(cu[k], cv[k], T_33), P(cu[k + 1], cv[k + 1], T_33), P(du[k + 1], dv[k + 1], T_33), P(du[k], dv[k], T_33), TTAR, UP);   // the gallery's floor
    }
    for (int k = 0; k < 8; k++) pinnacle(mb, du[k], dv[k], 0.6, T_34 + 1.2, T_34 + 1.9, T_34 + 4.0, crown(1.06), CNL);
    // the lantern: the top stage, an arch open on each side, its cornice, the crest of pinnacles at its corners
    double lu[9], lv[9]; octo(TCU, 0, OCT - 2.3, OCA - 1.2, lu, lv);
    const double y0 = T_34, y1 = 137.0, ys = 135.4, ya = 136.5;
    for (int k = 0; k < 8; k++) {
        const double a = PI / 4 * k; const Wall w = pside(lu, lv, k, a); const double L = w.len;
        face(mb, P(du[k], dv[k], T_34), P(du[k + 1], dv[k + 1], T_34), P(lu[k + 1], lv[k + 1], T_34), P(lu[k], lv[k], T_34), TTAR, UP);
        if (CLOSE && L > 2.0) {
            rect(mb, w, 0, 0.6, y0, y1, 0, crown(0.98), CNL); rect(mb, w, L - 0.6, L, y0, y1, 0, crown(0.98), CNL);
            rect(mb, w, 0.6, L - 0.6, y0, y0 + 0.5, 0, crown(0.98), CNL);
            double ps[4], py[4]; arch_pts(0.6, L - 0.6, ys, ya, 3, ps, py);
            rect(mb, w, 0.6, L - 0.6, ya, y1, 0, crown(0.98), CNL);
            for (int q = 0; q < 3; q++) {
                face(mb, w.W(ps[q], py[q], 0), w.W(ps[q + 1], py[q + 1], 0), w.W(ps[q + 1], ya, 0), w.W(ps[q], ya, 0), crown(0.98), w.n, CNL);
                face(mb, w.W(L - ps[q], py[q], 0), w.W(L - ps[q + 1], py[q + 1], 0), w.W(L - ps[q + 1], ya, 0), w.W(L - ps[q], ya, 0), crown(0.98), w.n, CNL);
            }
            rect(mb, w, 0.6, L - 0.6, y0 + 0.5, ys, -0.6, solid(K(0.10, 0.10, 0.11)));
            reveals(mb, w, 0.6, L - 0.6, y0 + 0.5, ys, 0, 0.6, crown(0.9), true, CNL);
        } else rect(mb, w, 0, L, y0, y1, 0, crown(0.98), CNL);
        block(mb, w, -0.15, L + 0.15, y1, y1 + 0.5, -0.3, 0.2, crown(1.05), true, CNL);
    }
    {   // its roof: a low pyramid
        double ru[9], rv[9]; octo(TCU, 0, OCT - 2.6, OCA - 1.4, ru, rv);
        for (int k = 0; k < 8; k++) tri(mb, P(TCU, 0, 138.1), P(ru[k], rv[k], y1 + 0.5), P(ru[k + 1], rv[k + 1], y1 + 0.5), crown(0.85), H(m_cos(PI / 4 * k), m_sin(PI / 4 * k)) + UP, CNL);
    }
    for (int k = 0; k < 8; k++) pinnacle(mb, lu[k], lv[k], 0.5, y1, y1 + 0.6, T_TOP, crown(1.08), CNL);
    // the flagstaff, 110 ft, painted white, its gilt ball [assumed]; no flag after dark
    const double fu = TCU, fv = 0;
    for (int k = 0; k < 6; k++) {
        const double a0b = 2 * PI * k / 6, a1b = 2 * PI * (k + 1) / 6, r0 = 0.24, r1 = 0.07;
        face(mb, P(fu + r0 * m_cos(a0b), fv + r0 * m_sin(a0b), 137.6), P(fu + r0 * m_cos(a1b), fv + r0 * m_sin(a1b), 137.6),
             P(fu + r1 * m_cos(a1b), fv + r1 * m_sin(a1b), T_FLAG - 0.3), P(fu + r1 * m_cos(a0b), fv + r1 * m_sin(a0b), T_FLAG - 0.3), K(0.82, 0.82, 0.80), H(m_cos((a0b + a1b) / 2), m_sin((a0b + a1b) / 2)));
    }
    if (CLOSE) box(mb, fu - 0.14, fu + 0.14, fv - 0.14, fv + 0.14, T_FLAG - 0.3, T_FLAG, K(0.72, 0.58, 0.25), K(0.72, 0.58, 0.25));
}

void tribune(MeshBuilder& mb) {
    TSEQ = 0;
    // ---- the base ----
    const Wall bw = wall_out(-TU, -TV, -TU, TV, -1, 0);         // Michigan Avenue (west), s from the north
    const Wall bn = wall_out(-TU, -TV, TU, -TV, 0, -1);         // the north front, over the court, s from the west
    const Wall bs = wall_out(-TU, TV, TU, TV, 0, 1);            // the south front, on Hubbard Street, s from the west
    const Wall be = wall_out(TU, -TV, TU, TV, 1, 0);            // the east wall, against the plant
    t_base_front(mb, bw, 0, true);
    t_base_front(mb, bn, 11, false);
    t_base_front(mb, bs, 11, false);
    rect(mb, be, 0, be.len, FY, T_4, 0, scale(TSTONE, 0.85));
    flat(mb, -TU, -TV, TU, TV, T_4, TTAR);                       // the setback's ledge (the tower stands on it)
    // ---- the shaft: floors 4 to 21 over the lot, the square tower on to the 24th ----
    const Wall sw = wall_out(TX0, -TQ, TX0, TQ, -1, 0);         // west, s from the north
    const Wall sn = wall_out(TX0, -TQ, TRE, -TQ, 0, -1);        // north, s from the west (the rear part beyond 2 TQ)
    const Wall ss = wall_out(TX0, TQ, TRE, TQ, 0, 1);           // south
    const Wall se = wall_out(TX1, -TQ, TX1, TQ, 1, 0);          // the square tower's east face, over the rear part's roof
    const Wall sr = wall_out(TRE, -TQ, TRE, TQ, 1, 0);          // the rear part's east face
    t_face(mb, sw, T_4, 20, false, 0);       t_face(mb, sw, T_4 + 20 * T_FH, 1, true, 0);
    t_face(mb, sn, T_4, 16, false, 1);       t_face(mb, sn, T_4 + 16 * T_FH, 1, false, 1);
    t_face(mb, ss, T_4, 16, false, 1);       t_face(mb, ss, T_4 + 16 * T_FH, 1, false, 1);
    t_face(mb, sn, T_21, 3, false, 0);       t_face(mb, sn, T_21 + 3 * T_FH, 1, true, 0);
    t_face(mb, ss, T_21, 3, false, 0);       t_face(mb, ss, T_21 + 3 * T_FH, 1, true, 0);
    t_face(mb, se, T_21, 3, false, 0);       t_face(mb, se, T_21 + 3 * T_FH, 1, true, 0);
    t_face(mb, sr, T_4, 18, false, 0);
    t_screens4(mb, sw, 0); t_screens4(mb, sn, 1); t_screens4(mb, ss, 1);
    // the rear part's top: its roof, a parapet with a cresting, tall pinnacles at its outer corners, a gable on its east face
    flat(mb, TX1, -TQ, TRE, TQ, T_21, TTAR);
    {
        const Wall pn = wall_out(TX1, -TQ, TRE, -TQ, 0, -1), ps = wall_out(TX1, TQ, TRE, TQ, 0, 1);
        const Wall* pw[3] = {&pn, &ps, &sr};
        for (int i = 0; i < 3; i++) {
            const Wall& w = *pw[i];
            block(mb, w, 0, w.len, T_21, T_21 + 1.6, -0.4, 0.05, TSTONE, false);
            block(mb, w, -0.05, w.len + 0.05, T_21 + 1.6, T_21 + 1.9, -0.45, 0.12, TSTONE2, true);
            if (CLOSE) for (double x = 1.6; x < w.len - 1.0; x += 2.0) wall_pinnacle(mb, w, x, -0.2, 0.3, T_21 + 1.9, T_21 + 2.2, T_21 + 3.1, TSTONE2);
        }
        gable(mb, sr, sr.len / 2, 2.6, T_21 + 1.6, 3.4, 0.1, 0.5, TSTONE2);
        if (CLOSE) rect(mb, sr, sr.len / 2 - 0.6, sr.len / 2 + 0.6, T_21 + 1.9, T_21 + 3.8, 0.12, K(0.16, 0.16, 0.17));
        pinnacle(mb, TRE - 0.6, -TQ + 0.6, 1.3, T_21, T_21 + 4.2, T_21 + 7.6, TSTONE2);
        pinnacle(mb, TRE - 0.6, TQ - 0.6, 1.3, T_21, T_21 + 4.2, T_21 + 7.6, TSTONE2);
        pinnacle(mb, TX1 + 0.6, -TQ + 0.6, 0.9, T_21, T_21 + 2.8, T_21 + 5.0, TSTONE2);
        pinnacle(mb, TX1 + 0.6, TQ - 0.6, 0.9, T_21, T_21 + 2.8, T_21 + 5.0, TSTONE2);
    }
    // ---- the crown ----
    const Wall cw = wall_out(TX0, -TQ, TX0, TQ, -1, 0), cn = wall_out(TX0, -TQ, TX1, -TQ, 0, -1), cs = wall_out(TX0, TQ, TX1, TQ, 0, 1), ce = wall_out(TX1, -TQ, TX1, TQ, 1, 0);
    t_screen(mb, cw); t_screen(mb, cn); t_screen(mb, cs); t_screen(mb, ce);
    // the eight buttress piers, two to a face near its ends over the shaft's buttress piers, their outer faces 0.25 m proud of the
    // screen's; at each corner the two make an L about the screen's corner
    const double in = TPW - 0.25;
    for (int e = -1; e <= 1; e += 2) {
        t_pier(mb, TX0 + in, e * (TQ - TPIER));                 // on the west face
        t_pier(mb, TX1 - in, e * (TQ - TPIER));                 // on the east face
        t_pier(mb, TCU + e * (TQ - TPIER), -TQ + in);           // on the north face
        t_pier(mb, TCU + e * (TQ - TPIER), TQ - in);            // on the south face
    }
    t_octagon(mb);
}
}   // namespace

// ============================================================================================================================
// The Palmolive Building
// ============================================================================================================================
namespace {
// The frame: u east along Walton Place, v south along Michigan Avenue, centred on the lot (OpenStreetMap's outline, 69.5 by 31.5 m:
// 231 ft on Walton Place). The plan (the National Register nomination and the rental brochure's typical floor plan of 1929): over
// the two storeys of shops, which run out to the lot lines, an I: wings three bays deep at the west and east ends, five bays
// across, and between them the core's middle five bays set back one bay from Walton Place and from the south; a further bay of
// the shops to the east and to the south, its middle three bays on the east carried up to the 17th floor. The core rises to the
// 37th floor, seven bays (its middle five and one of each wing) by three. Bays [scaled from the plan]: the wings' 5.92 m east and
// west, the core's middle bays 5.39 m, 5.53 m north and south. Storeys [estimated]: the two shop storeys 9.0 m, offices 3.62 m:
// the setbacks at the 11th floor (38.0 m), the 18th (63.3 m), the 22nd (77.8 m: 255 ft, under the zoning's 264), the 35th
// (124.8 m) and the 37th (132.1 m); the 37th floor's penthouse to 137.1 m and its parapet; the machinery penthouse to 142.6 m (468
// ft, the building's height in the nomination); the mast to the beacon's platform 602 ft above the street (183.5 m, Tribune,
// 28 August 1930).
const double PU = 34.75, PV = 15.76;
const double BW = 5.92, BC = 5.39, BN = 5.53;
const double W0 = -PU, WI = W0 + 3 * BW, EI = WI + 5 * BC, EO = EI + 3 * BW;
const double N0 = -PV, SWG = N0 + 5 * BN, NC = N0 + BN, SC = SWG - BN;
const double AU = (W0 + EO) / 2, AV = (N0 + SWG) / 2;                  // the tower's axis: the mast stands on it
const double CW0 = WI - BW, CE0 = EI + BW;                              // the core's ends
const double B2 = 9.0, FH = 3.62;
const double F11 = B2 + 8 * FH, F18 = F11 + 7 * FH, F22 = F18 + 4 * FH, F35 = F22 + 13 * FH, F37 = F35 + 2 * FH;
const double R37 = F37 + 5.0, MECH = 142.6, PLAT = 183.5;
const double REC = 0.45;                    // how far a set-back bay lies behind one standing out [estimated]
// Smooth Bedford limestone; the set-back bays' spandrels of dark terra cotta; the shops' cast iron, nickel trim; the mast's aluminium
const Col PSTONE = K(0.76, 0.74, 0.68), PTC = K(0.20, 0.19, 0.18), PIRON = K(0.15, 0.15, 0.16), PNICK = K(0.72, 0.73, 0.74),
          PALU = K(0.80, 0.81, 0.82), PTAR = K(0.25, 0.25, 0.24), PMESH = K(0.34, 0.35, 0.36);
int PSEQ = 0;

// ---- the floodlights ----
// One rule for every wall, from the photographs (docs/DATA.md): the lamps stand on the roof decks, and a wall is lit by the lamps at its own foot and by no
// others. The light is strongest at the deck, falls by the same share in every metre, and begins again at the next setback. A wall with no lamps at its
// foot is dark: so are the wings on all four sides up to the 11th floor, their first deck.
// SPREAD: in so many metres the light falls to 1 / e, that is to a half in 15 m. [Measured on the photographs of about 1930, storey by storey over the decks at the
// 11th and the 22nd floor: 89, 80, 67, 54, 47, 37, 30 per cent of what it is at the deck, and 20 ten storeys up.] SPREAD_RECESS: in the recesses between the wings,
// where the lamps stood farther from the wall, on the shops' roof, it carries higher [ESTIMATED: the south one's wall is still lit at the 21st floor].
const double SPREAD = 21, SPREAD_RECESS = 45;
// What there is at the deck, of the most a floodlit face can show: a little less, so that a lit office is told from the stone round it [by eye]
const double DECK = 0.9;
// The recess on Walton Place is lit as the one on the south is, so that both long sides are lit alike [ASSUMED for 1950: it is dark up to the 18th floor in
// photographs of about 1930 and of 1939, and none of a later year was found]. false: dark, as they have it.
const bool WALTON_RECESS_LIT = true;
void deck_light(double y0, double y1, double spread = SPREAD) { lit_clear(); lit_band(y0, y1, m_exp(-(y1 - y0) / spread), true); DECK_LIGHT = DECK; }

// Bays along a face: their widths and how many windows each has (a pair, or one in a narrower end bay)
struct Bays { double w[12]; int win[12]; int n; };
Bays bays(int n, double w) { Bays b; b.n = n; for (int i = 0; i < n; i++) { b.w[i] = w; b.win[i] = 2; } return b; }
Bays bays_end(int n, double w, double end, bool first, bool last) {
    Bays b = bays(n, w);
    if (first) { b.w[0] = end; b.win[0] = 1; }
    if (last) { b.w[n - 1] = end; b.win[n - 1] = 1; }
    return b;
}
// A face of the office storeys (the nomination): its bays from s = 0, standing out and set back REC by turns (the first
// standing out unless `in0`); a bay standing out framed by continuous piers of limestone, its two windows parted by a
// mullion, its spandrels smooth stone; a bay set back narrowly framed, its spandrels dark terra cotta with a flat pattern of
// papyrus. Storeys from y0, n of FH; `lit`: its stone in the floodlight of the band that is set (deck_light). Far off, each bay a wall with a pane
// of glass to every three storeys. `first`: the rooms of so many storeys at its foot are numbered apart (their number says which are lit and how
// dark their glass is), as they were while those storeys were a face by themselves: so the glass is by day what it was.
void pface(MeshBuilder& mb, const Wall& w, const Bays& b, double y0, int n, bool lit, int first = 0, double share = 0.24, bool in0 = false) {
    if (n <= 0) return;
    const int id = PSEQ++; if (first) PSEQ++;
    auto room = [&](int i, int j) { return first && j >= first ? office(id + 1, i, j - first, share) : office(id, i, j, share); };
    const double y1 = y0 + n * FH, nl = lit ? FL : 1;
    const Col st = lit ? flood(PSTONE) : PSTONE, tc = lit ? flood(PTC) : PTC;
    // the bays standing out are wider than the set-back ones, the dark channels narrow (the photographs) [estimated: 1.2 and 0.8
    // of the mean]: the widths of the bays with two windows made so, their sum kept
    double bwid[12], tot = 0, sumP = 0, sumR = 0;
    for (int k = 0; k < b.n; k++) {
        const bool out = (k % 2 == 0) != in0;
        bwid[k] = b.w[k];
        if (b.win[k] == 2) { tot += b.w[k]; if (out) sumP += b.w[k]; else sumR += b.w[k]; }
    }
    if (sumP > 0 && sumR > 0) {
        const double kR = 0.8, kP = (tot - kR * sumR) / sumP;
        for (int k = 0; k < b.n; k++) if (b.win[k] == 2) bwid[k] *= (k % 2 == 0) != in0 ? kP : kR;
    }
    double s = 0;
    for (int k = 0; k < b.n; k++) {
        const double a = s, e = s + bwid[k]; s = e;
        const bool out = (k % 2 == 0) != in0;
        const double d = out ? 0 : -REC;
        if (k + 1 < b.n)                                                    // the return between this bay and the next
            face(mb, w.W(e, y0, 0), w.W(e, y1, 0), w.W(e, y1, -REC), w.W(e, y0, -REC), scale(st, 0.82), out ? w.t : w.t * -1.0, nl);
        if (!CLOSE) {
            rect(mb, w, a, e, y0, y1, d, st, nl);
            const double m = (a + e) / 2, hp = b.win[k] == 2 ? (out ? 1.62 : 1.72) : 0.68;
            for (int j = 0; j < n; j += 3) {
                const int q = j + 2 < n ? j + 2 : n - 1;
                rect(mb, w, m - hp, m + hp, y0 + j * FH + 0.8, y0 + (q + 1) * FH - 0.5, d + 0.03, room(k, j));
            }
            continue;
        }
        // the windows [estimated from photographs]: in a bay standing out a pair 1.35 m wide parted by a 0.55 m mullion, broad stone
        // either side; in a set-back bay a pair 1.55 m wide, the frame narrow; a single window 1.35 m wide
        const double m = (a + e) / 2, ww = out ? 1.35 : 1.55, mw = out ? 0.55 : 0.35;
        double l[2][2]; int nlts = b.win[k];
        if (nlts == 2) { l[0][0] = m - mw / 2 - ww; l[0][1] = m - mw / 2; l[1][0] = m + mw / 2; l[1][1] = m + mw / 2 + ww; }
        else { l[0][0] = m - 0.675; l[0][1] = m + 0.675; }
        // the frame and the mullion, full height
        rect(mb, w, a, l[0][0], y0, y1, d, st, nl);
        rect(mb, w, l[nlts - 1][1], e, y0, y1, d, st, nl);
        if (nlts == 2) rect(mb, w, l[0][1], l[1][0], y0, y1, d - (out ? 0.04 : 0.0), st, nl);
        const Col sp = out ? scale(st, 0.96) : tc;
        for (int li = 0; li < nlts; li++) {
            const double l0 = l[li][0], l1 = l[li][1], dl = d - 0.22;
            reveals(mb, w, l0, l1, y0, y1, d, 0.22, st, false, nl);
            double yb = y0;
            for (int j = 0; j < n; j++) {
                const double f = y0 + j * FH, g0 = f + 0.85, g1 = f + 3.0;
                rect(mb, w, l0, l1, yb, g0, dl + 0.12, sp, nl);
                if (!out && g0 - yb > 1.0 && !(first && j == first)) {       // the papyrus: stems up the terra cotta, their heads fanning out (none where the face was in two, as it was)
                    for (int r = 0; r < 3; r++) {                            // under a band, standing out a little (the nomination)
                        const double x = l0 + (l1 - l0) * (r + 0.5) / 3, yh = g0 - 0.42;
                        rect(mb, w, x - 0.05, x + 0.05, yb + 0.15, yh, dl + 0.15, scale(tc, 1.55), nl);
                        wtri(mb, w, x, yh - 0.05, x - 0.2, g0 - 0.2, x + 0.2, g0 - 0.2, dl + 0.15, scale(tc, 1.7), nl);
                    }
                    rect(mb, w, l0 + 0.05, l1 - 0.05, g0 - 0.18, g0 - 0.1, dl + 0.15, scale(tc, 1.4), nl);
                }
                rect(mb, w, l0, l1, g0, g1, dl, room(k * 2 + li, j));
                rect(mb, w, l0, l1, (g0 + g1) / 2 - 0.03, (g0 + g1) / 2 + 0.03, dl + 0.03, solid(scale(PIRON, 1.0)));
                yb = g1;
            }
            rect(mb, w, l0, l1, yb, y1, dl + 0.12, sp, nl);
        }
    }
}
// floodlights (the projectors, Architectural Forum, May 1930) on a roof deck at y along a wall rising from it, `out` from the
// wall's face, one to every `pitch` metres, each housing aimed up at the wall; close to only
void projectors(MeshBuilder& mb, const Wall& w, double y, double out, double pitch) {
    if (!CLOSE) return;
    const int n = (int)(w.len / pitch); if (n < 1) return;
    const Col hs = K(0.20, 0.21, 0.20);
    for (int i = 0; i < n; i++) {
        const double x = (i + 0.5) * w.len / n;
        block(mb, w, x - 0.22, x + 0.22, y, y + 0.12, out - 0.25, out + 0.25, scale(hs, 0.8), false);
        block(mb, w, x - 0.18, x + 0.18, y + 0.12, y + 0.55, out - 0.2, out + 0.12, hs, false);
    }
}
// a parapet on a setback's edge: the face carried up h over the roof at y, a coping on it (`lit`: in the light that climbs the face; `topLit`: the coping's top too)
void pparapet(MeshBuilder& mb, const Wall& w, double y, double h, bool lit, bool topLit = true) {
    const double nl = lit ? FL : 1; const Col st = lit ? flood(PSTONE) : PSTONE;
    rect(mb, w, 0, w.len, y, y + h - 0.2, 0, st, nl);
    block(mb, w, -0.05, w.len + 0.05, y + h - 0.2, y + h, -0.35, 0.08, scale(st, 1.04), CLOSE, nl, topLit);
    if (CLOSE) rect(mb, w, 0, w.len, y, y + h - 0.2, -0.35, scale(st, 0.8), nl);
}
// a wing's or the core's block between two setbacks: the four faces given, the roof, the parapets on the faces whose tops are
// exposed
struct Face { Wall w; Bays b; bool in0; };

// The shops' fronts (the nomination: the two-storey storefronts, five bays on Michigan Avenue and eleven on Walton Place,
// parted by fluted cast-iron columns "with illuminated terminations that extend above the second story", the windows' surrounds
// of cast iron with nickel trim, transoms between the two storeys, fluted cast-iron spandrels at the top of the second; the
// main entrance off-centre on Walton Place in the third bay from the east, another in the middle bay of the Michigan front)
void p_shops(MeshBuilder& mb, const Wall& w, int nb, double bw, int door, double tail) {
    const int id = PSEQ++;
    const double L = nb * bw;
    if (!CLOSE) {
        rect(mb, w, 0, L, FY, B2, 0, PIRON);
        for (int k = 0; k < nb; k++) { rect(mb, w, k * bw + 0.4, (k + 1) * bw - 0.4, 0.5, 4.2, 0.03, shopglass(hash2(id + k, 5))); rect(mb, w, k * bw + 0.4, (k + 1) * bw - 0.4, 5.0, 8.2, 0.03, shopglass(hash2(id + k, 9))); }
        if (tail > 0) rect(mb, w, L, L + tail, FY, B2, 0, scale(PSTONE, 0.9));
        return;
    }
    for (int k = 0; k <= nb; k++) {                                         // the columns and their lamps
        const double x = k * bw;
        block(mb, w, x - 0.26, x + 0.26, FY, 9.3, 0, 0.22, PIRON, false);
        for (int f = -1; f <= 1; f += 2) rect(mb, w, x + f * 0.13 - 0.035, x + f * 0.13 + 0.035, 0.3, 9.1, 0.23, scale(PNICK, 0.8));
        block(mb, w, x - 0.2, x + 0.2, 9.3, 9.95, 0.02, 0.4, LAMPW, true);
        block(mb, w, x - 0.28, x + 0.28, 9.95, 10.1, 0, 0.45, PIRON, true);
    }
    for (int k = 0; k < nb; k++) {
        const double a = k * bw + 0.26, b = (k + 1) * bw - 0.26, h = hash2(id * 37 + k, SEED + 11);
        if (k == door) {                                                    // the entrance: doors under a transom, the lobby lit behind
            rect(mb, w, a, b, FY, 0.0, -0.1, PIRON);
            rect(mb, w, a, b, 0, 3.4, -1.2, A(K(0.16, 0.145, 0.12), 0.02));
            reveals(mb, w, a, b, 0, 3.4, 0, 1.2, PNICK, false);
            rect(mb, w, a, b, 3.4, 4.2, -0.05, PIRON);
            rect(mb, w, a + 0.2, b - 0.2, 4.2, 8.2, -0.25, A(K(0.15, 0.14, 0.12), 0.02));
            for (int q = 1; q < 4; q++) { const double x = a + (b - a) * q / 4; rect(mb, w, x - 0.04, x + 0.04, 4.2, 8.2, -0.2, PNICK); }
        } else {
            rect(mb, w, a, b, FY, 0.5, 0, PIRON);                            // the bulkhead
            rect(mb, w, a, b, 0.5, 4.2, -0.2, shopglass(h));                 // the display window
            rect(mb, w, a, b, 4.2, 5.0, -0.05, PIRON);                       // the transom's band
            rect(mb, w, a + 0.1, b - 0.1, 4.35, 4.85, 0.0, scale(shopglass(h), 0.8));
            rect(mb, w, a, b, 5.0, 8.2, -0.2, shopglass(hash2(id * 37 + k, SEED + 23)));
            for (int q = 1; q < 3; q++) { const double x = a + (b - a) * q / 3; rect(mb, w, x - 0.035, x + 0.035, 0.5, 8.2, -0.17, PNICK); }
            rect(mb, w, a, b, 4.15, 4.22, -0.03, PNICK); rect(mb, w, a, b, 4.98, 5.05, -0.03, PNICK);
        }
        rect(mb, w, a, b, 8.2, B2, 0, PIRON);                                // the fluted spandrel at the head of the second storey
        for (int q = 0; q < 8; q++) { const double x = a + (b - a) * (q + 0.5) / 8; rect(mb, w, x - 0.05, x + 0.05, 8.3, B2 - 0.1, 0.03, scale(PIRON, 1.5)); }
    }
    if (tail > 0) rect(mb, w, L, L + tail, FY, B2, 0, scale(PSTONE, 0.9));
}

void palmolive(MeshBuilder& mb) {
    PSEQ = 0;
    // ---- the shops: two storeys over the lot ----
    {
        const Wall wn = wall_out(W0, N0, PU, N0, 0, -1), ww = wall_out(W0, N0, W0, PV, -1, 0);
        const Wall ws = wall_out(W0, PV, PU, PV, 0, 1), we = wall_out(PU, N0, PU, PV, 1, 0);
        p_shops(mb, wn, 11, BW, 8, 2 * PU - 11 * BW);
        p_shops(mb, ww, 5, BN, 2, 2 * PV - 5 * BN);
        rect(mb, ws, 0, ws.len, FY, B2, 0, scale(PSTONE, 0.86));            // against the three-storey building to the south
        rect(mb, we, 0, we.len, FY, B2, 0, scale(PSTONE, 0.86));            // against the Knickerbocker Hotel to the east
        flat(mb, W0, N0, PU, PV, B2, PTAR);
        // the parapets on the shops' roof where it lies open: over the south and east fronts
        pparapet(mb, ws, B2, 0.9, false); pparapet(mb, we, B2, 0.9, false);
        pparapet(mb, wall_out(WI, N0, EI, N0, 0, -1), B2, 0.9, false); pparapet(mb, wall_out(EO, N0, PU, N0, 0, -1), B2, 0.9, false);
        pparapet(mb, wall_out(W0, SWG, W0, PV, -1, 0), B2, 0.9, false);
    }
    // ---- floors 3 to 10: the I; the east bay carried up to the 17th floor ----
    const int nA = 8, nB = 7, nC = 4, nD = 13, nE = 2;
    {
        // the west wing
        const Wall wW = wall_out(W0, N0, W0, SWG, -1, 0), wN = wall_out(W0, N0, WI, N0, 0, -1), wS = wall_out(W0, SWG, WI, SWG, 0, 1);
        const Wall wRn = wall_out(WI, N0, WI, NC, 1, 0), wRs = wall_out(WI, SC, WI, SWG, 1, 0);
        deck_light(B2, F22, SPREAD_RECESS);                                  // (the faces round the two recesses; the wings' others are dark)
        pface(mb, wW, bays(5, BN), B2, nA, false);
        pface(mb, wN, bays(3, BW), B2, nA, false);
        pface(mb, wS, bays(3, BW), B2, nA, false, 3);
        pface(mb, wRn, bays(1, BN), B2, nA, WALTON_RECESS_LIT, 3);
        pface(mb, wRs, bays(1, BN), B2, nA, true, 3);
        // the east wing
        const Wall eE1 = wall_out(EO, N0, EO, NC, 1, 0), eE2 = wall_out(EO, SC, EO, SWG, 1, 0);
        const Wall eN = wall_out(EI, N0, EO, N0, 0, -1), eS = wall_out(EI, SWG, EO, SWG, 0, 1);
        const Wall eRn = wall_out(EI, N0, EI, NC, -1, 0), eRs = wall_out(EI, SC, EI, SWG, -1, 0);
        pface(mb, eE1, bays(1, BN), B2, nA, false, 3);
        pface(mb, eE2, bays(1, BN), B2, nA, false, 3);
        pface(mb, eN, bays(3, BW), B2, nA, false);
        pface(mb, eS, bays(3, BW), B2, nA, false, 3);
        pface(mb, eRn, bays(1, BN), B2, nA, WALTON_RECESS_LIT, 3);
        pface(mb, eRs, bays(1, BN), B2, nA, true, 3);
        // the core's middle five bays, to the 21st floor: set back one bay from Walton Place and from the south
        const Wall cN = wall_out(WI, NC, EI, NC, 0, -1), cS = wall_out(WI, SC, EI, SC, 0, 1);
        pface(mb, cN, bays(5, BC), B2, nA + nB + nC, WALTON_RECESS_LIT, 3);
        pface(mb, cS, bays(5, BC), B2, nA + nB + nC, true, 3);
        projectors(mb, cN, B2, 1.4, 2.7); projectors(mb, cS, B2, 1.4, 2.7); projectors(mb, wS, B2, 1.2, 2.9); projectors(mb, eS, B2, 1.2, 2.9);
        // the east bay over the shops, its middle three bays to the 17th floor
        const Wall pE = wall_out(PU, NC, PU, SC, 1, 0), pN = wall_out(EO, NC, PU, NC, 0, -1), pS = wall_out(EO, SC, PU, SC, 0, 1);
        const Wall pN2 = wall_out(EO - 1.6, NC, EO, NC, 0, -1), pS2 = wall_out(EO - 1.6, SC, EO, SC, 0, 1);
        pface(mb, pE, bays(3, BN), B2, nA + nB, false, 3);
        Bays one = bays(1, PU - EO); one.win[0] = 2;
        pface(mb, pN, one, B2, nA + nB, false); pface(mb, pS, one, B2, nA + nB, false);
        Bays tiny = bays(1, 1.6); tiny.win[0] = 1;
        deck_light(F11, F18 + 0.9);
        pface(mb, pN2, tiny, F11, nB, true); pface(mb, pS2, tiny, F11, nB, true);
        flat(mb, EO - 1.6, NC, PU, SC, F18, PTAR);
        pparapet(mb, pE, F18, 0.9, false); pparapet(mb, wall_out(EO - 1.6, NC, PU, NC, 0, -1), F18, 0.9, false); pparapet(mb, wall_out(EO - 1.6, SC, PU, SC, 0, 1), F18, 0.9, false);
        // the 11th floor's roofs on the wings, and their parapets
        flat(mb, W0, N0, WI, SWG, F11, PTAR); flat(mb, EI, N0, EO, SWG, F11, PTAR);
        pparapet(mb, wW, F11, 0.9, false); pparapet(mb, wN, F11, 0.9, false); pparapet(mb, wS, F11, 0.9, false);
        pparapet(mb, eN, F11, 0.9, false); pparapet(mb, eS, F11, 0.9, false); pparapet(mb, eE1, F11, 0.9, false); pparapet(mb, eE2, F11, 0.9, false);
        if (CLOSE) {         // the carved limestone spandrels of scarabs and papyrus at the 8th and 10th floors, in the wings' set-back bays,
                             // standing out to the face's plane (the nomination)
            const Wall* fw[5] = {&wW, &wN, &wS, &eN, &eS}; const double bw5[5] = {BN, BW, BW, BW, BW}; const int nb5[5] = {5, 3, 3, 3, 3};
            for (int i = 0; i < 5; i++) for (int f = 0; f < 2; f++) {
                const double y = B2 + (f ? 7 : 5) * FH + 0.12;
                for (int k = 1; k < nb5[i]; k += 2) block(mb, *fw[i], k * bw5[i] + 0.05, (k + 1) * bw5[i] - 0.05, y, y + 0.7, -REC, 0.02, K(0.77, 0.75, 0.69), true);
            }
        }
    }
    // ---- floors 11 to 17: the wings set in, their end bays narrower with one window each ----
    {
        const double u0 = W0 + 1.6, u1 = EO - 1.6, v0 = N0 + 1.4, v1 = SWG - 1.4;
        const double endNS = (v1 - v0 - 3 * BN) / 2, endEW = (WI - u0) - 2 * BW;
        const Wall wW = wall_out(u0, v0, u0, v1, -1, 0), wN = wall_out(u0, v0, WI, v0, 0, -1), wS = wall_out(u0, v1, WI, v1, 0, 1);
        const Wall wRn = wall_out(WI, v0, WI, NC, 1, 0), wRs = wall_out(WI, SC, WI, v1, 1, 0);
        const Wall eE1 = wall_out(u1, v0, u1, NC, 1, 0), eE2 = wall_out(u1, SC, u1, v1, 1, 0);
        const Wall eN = wall_out(EI, v0, u1, v0, 0, -1), eS = wall_out(EI, v1, u1, v1, 0, 1);
        const Wall eRn = wall_out(EI, v0, EI, NC, -1, 0), eRs = wall_out(EI, SC, EI, v1, -1, 0);
        const Bays bW = bays_end(5, BN, endNS, true, true), bNw = bays_end(3, BW, endEW, true, false), bNe = bays_end(3, BW, endEW, false, true);
        Bays r1 = bays(1, NC - v0); r1.win[0] = 1;
        Bays e1 = bays(1, NC - v0); e1.win[0] = 1;
        const Face fs[10] = {{wW, bW, false}, {wN, bNw, false}, {wS, bNw, false}, {wRn, r1, false}, {wRs, r1, false},
                             {eE1, e1, false}, {eE2, e1, false}, {eN, bNe, false}, {eS, bNe, false}, {eRn, r1, false}};
        deck_light(F11, F18 + 0.9);
        for (int i = 0; i < 10; i++) { pface(mb, fs[i].w, fs[i].b, F11, nB, true, 3); if (i < 3 || (i > 4 && i < 9)) projectors(mb, fs[i].w, F11, 0.75, 2.9); }
        pface(mb, eRs, r1, F11, nB, true, 3);
        flat(mb, u0, v0, WI, v1, F18, PTAR); flat(mb, EI, v0, u1, v1, F18, PTAR);
        const Wall* top[7] = {&wW, &wN, &wS, &eN, &eS, &eE1, &eE2};
        for (int i = 0; i < 7; i++) pparapet(mb, *top[i], F18, 0.9, true, false);
    }
    // ---- floors 18 to 21: the wings two and a half bays deep and three wide, standing out only a little from the core ----
    {
        const double u0 = WI - 2.5 * BW, u1 = EI + 2.5 * BW, v0 = NC - 0.6, v1 = SC + 0.6;
        const Wall wW = wall_out(u0, v0, u0, v1, -1, 0), wN = wall_out(u0, v0, WI, v0, 0, -1), wS = wall_out(u0, v1, WI, v1, 0, 1);
        const Wall eE = wall_out(u1, v0, u1, v1, 1, 0), eN = wall_out(EI, v0, u1, v0, 0, -1), eS = wall_out(EI, v1, u1, v1, 0, 1);
        const Bays bE = bays(3, (v1 - v0) / 3);
        Bays bNw; bNw.n = 3; bNw.w[0] = WI - u0 - 2 * 5.55; bNw.win[0] = 1; bNw.w[1] = bNw.w[2] = 5.55; bNw.win[1] = bNw.win[2] = 2;
        Bays bNe = bNw; bNe.w[0] = 5.55; bNe.w[2] = bNw.w[0]; bNe.win[0] = 2; bNe.win[2] = 1;
        const Face fs[6] = {{wW, bE, false}, {wN, bNw, false}, {wS, bNw, false}, {eE, bE, false}, {eN, bNe, false}, {eS, bNe, false}};
        deck_light(F18, F22 + 0.9);
        for (int i = 0; i < 6; i++) { pface(mb, fs[i].w, fs[i].b, F18, nC, true, 3); projectors(mb, fs[i].w, F18, 0.8, 2.9); }
        // the small returns where the wings meet the core's faces
        for (int e = 0; e < 2; e++) {
            const double vv = e ? SC : NC, vw = e ? v1 : v0;
            rect(mb, wall_out(WI, vw, WI, vv, 1, 0), 0, 0.6, F18, F22, 0, flood(PSTONE), FL);
            rect(mb, wall_out(EI, vw, EI, vv, -1, 0), 0, 0.6, F18, F22, 0, flood(PSTONE), FL);
        }
        flat(mb, u0, v0, WI, v1, F22, PTAR); flat(mb, EI, v0, u1, v1, F22, PTAR);
        flat(mb, WI, NC, EI, NC + 0.9, F22, PTAR); flat(mb, WI, SC - 0.9, EI, SC, F22, PTAR);
        for (int i = 0; i < 6; i++) pparapet(mb, fs[i].w, F22, 0.9, true);
    }
    // ---- floors 22 to 34: the core, seven bays by three, its middle five set back further [estimated 0.9 m]; floodlit ----
    {
        const double nd = NC + 0.9, sd = SC - 0.9;
        const Wall cW = wall_out(CW0, NC, CW0, SC, -1, 0), cE = wall_out(CE0, NC, CE0, SC, 1, 0);
        const Wall cN1 = wall_out(CW0, NC, WI, NC, 0, -1), cN2 = wall_out(WI, nd, EI, nd, 0, -1), cN3 = wall_out(EI, NC, CE0, NC, 0, -1);
        const Wall cS1 = wall_out(CW0, SC, WI, SC, 0, 1), cS2 = wall_out(WI, sd, EI, sd, 0, 1), cS3 = wall_out(EI, SC, CE0, SC, 0, 1);
        const Bays b3 = bays(3, BN), b1 = bays(1, BW), b5 = bays(5, BC);
        const Face fs[8] = {{cW, b3, false}, {cE, b3, false}, {cN1, b1, false}, {cN2, b5, false}, {cN3, b1, false}, {cS1, b1, false}, {cS2, b5, false}, {cS3, b1, false}};
        deck_light(F22, F35 + 1.0);
        for (int i = 0; i < 8; i++) pface(mb, fs[i].w, fs[i].b, F22, nD, true, 0, 0.2);
        projectors(mb, cW, F22, 2.5, 2.6); projectors(mb, cE, F22, 2.5, 2.6);
        for (int e = 0; e < 2; e++) {                                       // the returns into the deeper middle
            const double vv = e ? SC : NC, vw = e ? sd : nd;
            rect(mb, wall_out(WI, vv, WI, vw, 1, 0), 0, 0.9, F22, F35, 0, flood(PSTONE), FL);
            rect(mb, wall_out(EI, vv, EI, vw, -1, 0), 0, 0.9, F22, F35, 0, flood(PSTONE), FL);
        }
        flat(mb, CW0, NC, CE0, SC, F35, PTAR);
        pparapet(mb, cW, F35, 1.0, true); pparapet(mb, cE, F35, 1.0, true);
        pparapet(mb, cN1, F35, 1.0, true); pparapet(mb, cN3, F35, 1.0, true); pparapet(mb, cS1, F35, 1.0, true); pparapet(mb, cS3, F35, 1.0, true);
        pparapet(mb, cN2, F35, 1.0, true); pparapet(mb, cS2, F35, 1.0, true);
    }
    // ---- floors 35 and 36: the ends drawn in, the bays standing out less ----
    {
        const double u0 = CW0 + 2.4, u1 = CE0 - 2.4, v0 = NC + 0.3, v1 = SC - 0.3, nd = NC + 0.9, sd = SC - 0.9;
        const Wall cW = wall_out(u0, v0, u0, v1, -1, 0), cE = wall_out(u1, v0, u1, v1, 1, 0);
        const Wall cN1 = wall_out(u0, v0, WI, v0, 0, -1), cN2 = wall_out(WI, nd, EI, nd, 0, -1), cN3 = wall_out(EI, v0, u1, v0, 0, -1);
        const Wall cS1 = wall_out(u0, v1, WI, v1, 0, 1), cS2 = wall_out(WI, sd, EI, sd, 0, 1), cS3 = wall_out(EI, v1, u1, v1, 0, 1);
        Bays b1 = bays(1, WI - u0); b1.win[0] = 1;
        const Bays b3 = bays(3, (v1 - v0) / 3), b5 = bays(5, BC);
        const Face fs[8] = {{cW, b3, false}, {cE, b3, false}, {cN1, b1, false}, {cN2, b5, false}, {cN3, b1, false}, {cS1, b1, false}, {cS2, b5, false}, {cS3, b1, false}};
        deck_light(F35, F37 + 1.1);
        for (int i = 0; i < 8; i++) pface(mb, fs[i].w, fs[i].b, F35, nE, true, 0, 0.2);
        projectors(mb, cW, F35, 1.2, 2.4); projectors(mb, cE, F35, 1.2, 2.4);
        for (int e = 0; e < 2; e++) {
            const double vv = e ? v1 : v0, vw = e ? sd : nd;
            rect(mb, wall_out(WI, vv, WI, vw, 1, 0), 0, 0.6, F35, F37, 0, flood(PSTONE), FL);
            rect(mb, wall_out(EI, vv, EI, vw, -1, 0), 0, 0.6, F35, F37, 0, flood(PSTONE), FL);
        }
        flat(mb, u0, v0, u1, v1, F37, PTAR);
        for (int i = 0; i < 8; i++) pparapet(mb, fs[i].w, F37, 1.1, true);
    }
    // ---- the 37th floor: the penthouse, its corners cut off, a simple cornice under a parapet; floodlit up to the cornice, the parapet over it in its shade ----
    {
        deck_light(F37, R37 + 1.2);
        const double hu = 10.5, hv = 6.8, ch = 2.2;
        const double pu[9] = {AU - hu + ch, AU + hu - ch, AU + hu, AU + hu, AU + hu - ch, AU - hu + ch, AU - hu, AU - hu, AU - hu + ch};
        const double pv[9] = {AV - hv, AV - hv, AV - hv + ch, AV + hv - ch, AV + hv, AV + hv, AV + hv - ch, AV - hv + ch, AV - hv};
        for (int k = 0; k < 8; k++) {
            const double mu = (pu[k] + pu[k + 1]) / 2 - AU, mv = (pv[k] + pv[k + 1]) / 2 - AV;
            const Wall w = wall_out(pu[k], pv[k], pu[k + 1], pv[k + 1], mu, mv);
            const double L = w.len; const int nw = k % 2 == 1 ? 1 : L > 12 ? 4 : 2;
            double cs[4]; for (int i = 0; i < nw; i++) cs[i] = L * (i + 0.5) / nw;
            const Cols cl = cols_at(cs, nw, nw == 1 ? 1.2 : 1.9);
            strips(mb, w, 0, L, F37, 1, R37 - F37, cl, 0.5, 3.6, 0.3, flood(PSTONE), flood(scale(PSTONE, 0.95)), 700 + k, 0.35, 0, FL);
            block(mb, w, -0.1, L + 0.1, R37 - 0.6, R37 - 0.2, 0, 0.25, flood(scale(PSTONE, 1.05)), true, FL);
            DECK_LIGHT = 0.3 * DECK;                                       // over the cornice, in its shade
            rect(mb, w, 0, L, R37 - 0.2, R37 + 1.0, 0, flood(PSTONE), FL);
            block(mb, w, -0.05, L + 0.05, R37 + 1.0, R37 + 1.2, -0.3, 0.06, flood(scale(PSTONE, 1.05)), CLOSE, FL);
            DECK_LIGHT = DECK;
        }
        for (int k = 0; k < 8; k++) tri(mb, P(AU, AV, R37), P(pu[k], pv[k], R37), P(pu[k + 1], pv[k + 1], R37), PTAR, UP);
    }
    // ---- the machinery penthouse: limestone, louvred, the mast's base; dark between the lit floor under it and the lit mast (the photographs) ----
    {
        lit_clear();
        const double hu = 5.6, hv = 4.4, ch = 1.2;
        const double pu[9] = {AU - hu + ch, AU + hu - ch, AU + hu, AU + hu, AU + hu - ch, AU - hu + ch, AU - hu, AU - hu, AU - hu + ch};
        const double pv[9] = {AV - hv, AV - hv, AV - hv + ch, AV + hv - ch, AV + hv, AV + hv, AV + hv - ch, AV - hv + ch, AV - hv};
        for (int k = 0; k < 8; k++) {
            const double mu = (pu[k] + pu[k + 1]) / 2 - AU, mv = (pv[k] + pv[k + 1]) / 2 - AV;
            const Wall w = wall_out(pu[k], pv[k], pu[k + 1], pv[k + 1], mu, mv);
            rect(mb, w, 0, w.len, R37, MECH, 0, PSTONE, FL);
            if (CLOSE && k % 2 == 0) for (int i = 0; i < 2; i++) { const double x = w.len * (i + 1) / 3; rect(mb, w, x - 0.7, x + 0.7, R37 + 1.6, MECH - 1.2, 0.03, K(0.30, 0.30, 0.30)); }
            block(mb, w, -0.05, w.len + 0.05, MECH - 0.45, MECH, 0, 0.18, scale(PSTONE, 1.05), true, FL);
        }
        for (int k = 0; k < 8; k++) tri(mb, P(AU, AV, MECH), P(pu[k], pv[k], MECH), P(pu[k + 1], pv[k + 1], MECH), PTAR, UP);
    }
    // ---- the mast: steel sheathed in brushed aluminium, fluted, four fins at its foot, tapering to the beacon's galleries ----
    {
        const double y0 = MECH, y1 = PLAT - 3.4, h0 = 1.65, h1 = 1.15;
        double c0u[9], c0v[9], c1u[9], c1v[9];
        polygon(8, AU, AV, h0, 0, c0u, c0v); polygon(8, AU, AV, h1, 0, c1u, c1v);
        const Col al = flood(PALU);
        for (int k = 0; k < 8; k++) {
            const double a = PI / 4 * k; const V3 out = H(m_cos(a), m_sin(a));
            const V3 A0 = P(c0u[k], c0v[k], y0), B0 = P(c0u[k + 1], c0v[k + 1], y0), A1 = P(c1u[k], c1v[k], y1), B1 = P(c1u[k + 1], c1v[k + 1], y1);
            if (!CLOSE) { face(mb, A0, B0, B1, A1, scale(al, 0.92 + 0.08 * m_cos(a + 2.4)), out, FL); continue; }
            // five strips to a side, the second and fourth flutes sunk a little: the sheathing's strips of brushed aluminium
            for (int q = 0; q < 5; q++) {
                const double t0 = q / 5.0, t1 = (q + 1) / 5.0; const bool fl = q % 2 == 1; const V3 sink = fl ? out * -0.06 : V3{0, 0, 0};
                face(mb, mix(A0, B0, t0) + sink, mix(A0, B0, t1) + sink, mix(A1, B1, t1) + sink, mix(A1, B1, t0) + sink, scale(al, (fl ? 0.84 : 0.97) * (0.92 + 0.08 * m_cos(a + 2.4))), out, FL);
            }
            for (int q = 1; q < 5; q++) {
                const double t = q / 5.0; const V3 a0p = mix(A0, B0, t), a1p = mix(A1, B1, t);
                face(mb, a0p, a1p, a1p + out * -0.06, a0p + out * -0.06, scale(al, 0.75), H(-m_sin(a), m_cos(a)) * (q % 2 == 1 ? 1.0 : -1.0), FL);
            }
        }
        for (int k = 0; k < 4; k++) {                                       // the fins: thin wedges out to the penthouse roof's corners
            const double a = PI / 2 * k + PI / 4; const V3 out = H(m_cos(a), m_sin(a)), sd = H(-m_sin(a), m_cos(a)) * 0.18;
            const V3 f0 = P(AU, AV, y0) + out * (h0 * 1.02), f1 = P(AU, AV, y0) + out * (h0 + 1.7), f2 = P(AU, AV, y0 + 9.5) + out * (h0 * 0.97);
            tri(mb, f0 + sd, f1 + sd, f2 + sd, al, sd, FL); tri(mb, f0 - sd, f1 - sd, f2 - sd, al, sd * -1.0, FL);
            face(mb, f1 - sd, f1 + sd, f2 + sd, f2 - sd, scale(al, 1.05), out + UP * 0.3, FL);
            if (CLOSE) { const V3 f3 = P(AU, AV, y0 + 3.0) + out * (h0 + 0.9); face(mb, f3 - sd * 1.6, f3 + sd * 1.6, f3 + sd * 1.6 + UP * 0.4, f3 - sd * 1.6 + UP * 0.4, scale(al, 0.9), out, FL); }
        }
        // the galleries: the lower one an octagonal cage of mesh, the beacon's platform over it with its railing
        double gu[9], gv[9]; polygon(8, AU, AV, 2.7, 0, gu, gv);
        const Col mesh = solid(PMESH), rail = K(0.62, 0.63, 0.64);
        prism(mb, 8, AU, AV, 2.62, 0, y1 - 0.05, y1, scale(rail, 0.8), true);       // the lower gallery's floor (seen from below)
        for (int k = 0; k < 8; k++) {
            const double a = PI / 4 * k; const Wall w = pside(gu, gv, k, a);
            block(mb, w, 0, w.len, y1 - 0.3, y1, -0.1, 0.05, rail, true);
            block(mb, w, 0, w.len, y1 + 1.05, y1 + 1.15, -0.12, 0.0, rail, false);      // the lower gallery's rail (open, its mesh not drawn)
            block(mb, w, 0, w.len, PLAT - 0.3, PLAT, -0.1, 0.08, rail, true);
            rect(mb, w, 0, w.len, PLAT, PLAT + 1.1, -0.1, mesh);
            block(mb, w, -0.03, w.len + 0.03, PLAT + 1.05, PLAT + 1.15, -0.16, 0.0, rail, false);
            if (CLOSE) for (int q = 0; q < 4; q++) { const double x = w.len * q / 4; block(mb, w, x - 0.05, x + 0.05, y1, PLAT + 1.1, -0.14, -0.04, rail, false); }
        }
        for (int k = 0; k < 8; k++) { tri(mb, P(AU, AV, y1), P(gu[k], gv[k], y1), P(gu[k + 1], gv[k + 1], y1), scale(rail, 0.7), UP * -1.0); tri(mb, P(AU, AV, PLAT), P(gu[k], gv[k], PLAT), P(gu[k + 1], gv[k + 1], PLAT), scale(rail, 0.8), UP); }
        // the beacon's pedestal on the platform (the beacon itself turns: lindbergh_beacon)
        prism(mb, 8, AU, AV, 0.55, 0, PLAT, PLAT + 0.35, K(0.30, 0.31, 0.31), true);
        // the fixed searchlight under the beacon, on the lower gallery's south-west side, aimed at Municipal Airport (bearing 220
        // degrees, a degree up [assumed])
        if (CLOSE) {
            const double az = 220.3 * PI / 180; const V3 d = V3{m_sin(az), 0, -m_cos(az)};
            const V3 du = H(1, 0), dv = H(0, 1);
            const double lu = dot(d, du), lv = dot(d, dv);
            const double cu = AU + lu * 1.9, cv = AV + lv * 1.9, ly = PLAT - 1.4;
            const V3 ax = H(lu, lv), sx = H(-lv, lu);
            for (int k = 0; k < 8; k++) {
                const double t0 = 2 * PI * k / 8, t1 = 2 * PI * (k + 1) / 8, r = 0.48;
                const V3 o0 = sx * (r * m_cos(t0)) + UP * (r * m_sin(t0)), o1 = sx * (r * m_cos(t1)) + UP * (r * m_sin(t1));
                const V3 c0 = P(cu, cv, ly) - ax * 0.6, c1 = P(cu, cv, ly) + ax * 0.6;
                face(mb, c0 + o0, c1 + o0, c1 + o1, c0 + o1, K(0.32, 0.33, 0.33), o0 + o1);
                tri(mb, c1, c1 + o0, c1 + o1, K(0.10, 0.11, 0.12), ax);
                tri(mb, c0, c0 + o0, c0 + o1, K(0.28, 0.29, 0.29), ax * -1.0);
            }
        }
    }
}
}   // namespace

// ============================================================================================================================
// The Lindbergh Beacon (the Palmolive Beacon): a revolving carbon-arc searchlight of two billion candlepower, the gift of Elmer
// Sperry, lit by President Hoover on 28 August 1930; its beam pitched two degrees above the horizon (Modern Mechanics, July 1930)
// and swept round the sky every 30 seconds (the landmark report; the Tribune, 1968); a second beam of 1.1 billion candlepower
// from a 36-inch light under it, fixed on the Municipal Airport (Tribune, 28 August 1930). Dark from March 1942 for the war,
// relit in 1944 with a new light, working until 1981. The beams' light "blue gray" (Tribune, 1930).
// ============================================================================================================================
namespace {
struct Beacon { bool built; int building; V3 e, s; Mesh drum, glare, rot[4], fix[4]; };
Beacon BEAC = {};
const double ROT_EL = 2.0 * PI / 180, FIX_EL = 1.0 * PI / 180;        // the beams' pitch (the fixed beam's [assumed])
const double FIX_AZ = 220.3 * PI / 180;                                // bearing of Municipal Airport from the building
const double ROT_LEN = 13000, FIX_LEN = 9000;                          // how far each beam is drawn, fading out [estimated]
const double PIVOT = PLAT + 1.35;                                      // the beacon's trunnions over the street
const Col BEAM = rgb(0.80, 0.86, 1.0);

// A searchlight's beam: a ribbon along +z from the lamp out to `len`, hw0 half wide at the lamp and spreading at `spread` (the
// half angle's tangent); lindbergh_beacon turns it about its axis to face the eye, so that its width always shows whole. Across
// it the light falls off from the middle to nothing at the edges; along it, as the beam spreads and the haze takes it: the light
// a beam scatters, seen from the side, the brighter the nearer the lamp. Drawn blended and unlit (DRAW_GLOW | DRAW_FAR).
Mesh beam_mesh(double len, double hw0, double spread, double a0) {
    MeshBuilder mb;
    const double R[] = {0, 2, 6, 15, 35, 80, 160, 300, 550, 900, 1400, 2100, 3000, 4200, 5600, 7200, 9000, 11000, 13000};
    const double X[5] = {-1, -0.4, 0, 0.4, 1}, F[5] = {0, 0.62, 1, 0.62, 0};
    int nr = 0; double rr[24];
    for (int i = 0; i < 19 && R[i] < len - 1; i++) rr[nr++] = R[i];
    rr[nr++] = len;
    for (int k = 0; k < nr; k++) {
        const double r = rr[k], hw = hw0 + r * spread, u = r / len;
        const double fade = 1 - (u > 0.7 ? (u - 0.7) / 0.3 : 0);
        const double f = m_pow(1.0 / (1.0 + r / 300.0), 0.62) * m_exp(-r / 10000.0) * fade * fade;
        for (int i = 0; i < 5; i++) { Col c = BEAM; c.a = (u8)(m_clamp(a0 * f * F[i], 0, 1) * 255 + 0.5); mb.vert(V3{X[i] * hw, 0, r}, V3{0, 1, 0}, c); }
    }
    for (int k = 0; k + 1 < nr; k++)
        for (int i = 0; i < 4; i++) {
            const u32 a = (u32)(k * 5 + i), b = a + 1, c = a + 6, d = a + 5;
            mb.tri(a, b, c, true); mb.tri(a, c, d, true);
        }
    return mb.finish();
}
// a lamp's glare: a round face of light of radius 1, bright in the middle and fading to nothing at its edge, turned to the eye
// as it is drawn (gfx.h, halo)
Mesh glare_mesh() {
    MeshBuilder mb;
    const double R[4] = {0, 0.12, 0.38, 1.0}; const Col C[4] = {rgb(0.92, 0.95, 1.0, 1.0), rgb(0.92, 0.95, 1.0, 0.9), rgb(0.92, 0.95, 1.0, 0.38), rgb(0.92, 0.95, 1.0, 0.0)};
    halo(mb, V3{0, 0, 0}, HALO_BARE, V3{0, 1, 0}, 16, 4, R, C);
    return mb.finish();
}
// the beacon's lamp, which turns: the drum (1.9 m across, the beam 60 inches) with its lens at the front (+z), its trunnions on a
// yoke over the turntable; the pivot at the origin, y up
Mesh drum_mesh() {
    MeshBuilder mb;
    const Col body = K(0.50, 0.51, 0.51), lens = K(0.13, 0.14, 0.16), dark = K(0.20, 0.21, 0.21);
    const int N = 14; const double r = 0.95, z0 = -1.0, z1 = 1.1;
    auto ring = [&](double rad, double z, double t) { return V3{rad * m_cos(t), rad * m_sin(t), z}; };
    for (int i = 0; i < N; i++) {
        const double t0 = 2 * PI * i / N, t1 = 2 * PI * (i + 1) / N;
        mb.quad(ring(r, z0, t0), ring(r, z0, t1), ring(r, z1, t1), ring(r, z1, t0), body);
        mb.quad(ring(r * 1.04, z1, t0), ring(r * 1.04, z1, t1), ring(r * 1.04, z1 + 0.12, t1), ring(r * 1.04, z1 + 0.12, t0), dark);
        const u32 c = mb.vert(V3{0, 0, z1 + 0.06}, V3{0, 0, 1}, lens); const u32 a = mb.vert(ring(r, z1 + 0.06, t0), V3{0, 0, 1}, lens), b = mb.vert(ring(r, z1 + 0.06, t1), V3{0, 0, 1}, lens);
        mb.tri(c, a, b);
        mb.quad(ring(r, z0, t1), ring(r, z0, t0), ring(r * 0.45, z0 - 0.45, t0), ring(r * 0.45, z0 - 0.45, t1), scale(body, 0.9));
        const u32 c2 = mb.vert(V3{0, 0, z0 - 0.5}, V3{0, 0, -1}, scale(body, 0.85)); const u32 a2 = mb.vert(ring(r * 0.45, z0 - 0.45, t0), V3{0, 0, -1}, scale(body, 0.85)), b2 = mb.vert(ring(r * 0.45, z0 - 0.45, t1), V3{0, 0, -1}, scale(body, 0.85));
        mb.tri(c2, b2, a2);
    }
    // the yoke's arms from the turntable to the trunnions, and the turntable
    for (int e = -1; e <= 1; e += 2) {
        const double x0 = e * 1.02 - 0.08, x1 = e * 1.02 + 0.08;
        const V3 p[8] = {{x0, -1.05, -0.15}, {x1, -1.05, -0.15}, {x1, -1.05, 0.15}, {x0, -1.05, 0.15}, {x0, 0.1, -0.15}, {x1, 0.1, -0.15}, {x1, 0.1, 0.15}, {x0, 0.1, 0.15}};
        mb.quad(p[0], p[1], p[5], p[4], dark); mb.quad(p[1], p[2], p[6], p[5], dark); mb.quad(p[2], p[3], p[7], p[6], dark); mb.quad(p[3], p[0], p[4], p[7], dark); mb.quad(p[4], p[5], p[6], p[7], dark);
    }
    for (int i = 0; i < N; i++) {
        const double t0 = 2 * PI * i / N, t1 = 2 * PI * (i + 1) / N;
        const V3 a = {1.1 * m_cos(t0), -1.35, 1.1 * m_sin(t0)}, b = {1.1 * m_cos(t1), -1.35, 1.1 * m_sin(t1)};
        mb.quad(a, b, b + V3{0, 0.3, 0}, a + V3{0, 0.3, 0}, dark);
        mb.vert(V3{0, -1.05, 0}, V3{0, 1, 0}, dark);
        const u32 c = (u32)(mb.v.n - 1); const u32 p = mb.vert(a + V3{0, 0.3, 0}, V3{0, 1, 0}, dark), q = mb.vert(b + V3{0, 0.3, 0}, V3{0, 1, 0}, dark);
        mb.tri(c, q, p);
    }
    return mb.finish();
}
void beacon_build(const SkyModel& m) {
    if (BEAC.built) return;
    BEAC.built = true; BEAC.building = m.building;
    BEAC.e = normalize(V3{m.ex, 0, m.ez}); BEAC.s = V3{-BEAC.e.z, 0, BEAC.e.x};
    BEAC.drum = drum_mesh(); BEAC.glare = glare_mesh();
    const double lv[4] = {0.55, 0.70, 0.85, 1.0};
    for (int i = 0; i < 4; i++) {
        BEAC.rot[i] = beam_mesh(ROT_LEN, 0.75, 0.0105, 0.75 * lv[i]);       // the 60-inch beam, spreading a degree and a quarter [estimated]
        BEAC.fix[i] = beam_mesh(FIX_LEN, 0.45, 0.0090, 0.50 * lv[i]);       // the 36-inch beam
    }
}
// a beam's placement: from o along d, turned about its axis to face the eye
BeaconPart beam_part(const Mesh* m, V3 o, V3 d, double len, V3 eye) {
    const double t = m_clamp(dot(eye - o, d), 0, len);
    const V3 e = eye - (o + d * t);
    V3 x = cross(d, e);
    if (length(x) < 1e-6) x = cross(d, UP);
    if (length(x) < 1e-6) x = V3{1, 0, 0};
    x = normalize(x);
    return BeaconPart{m, o, x, cross(d, x), d, true, DRAW_GLOW | DRAW_FAR};
}
// a lamp's glare at o, radius r (the face of radius 1 drawn so much larger; the backends turn it square to the eye)
BeaconPart glare_part(V3 o, double r) {
    return BeaconPart{&BEAC.glare, o, V3{r, 0, 0}, V3{0, r, 0}, V3{0, 0, r}, true, DRAW_GLOW | DRAW_FAR};
}
// how straight at the eye a lamp aimed along d (bearing az, pitch el) shines: 1 straight at it, falling off within a few degrees
// of its bearing, and slowly up and down (from the street, well under the beam, its lens still flashed out as it swept by)
double toward(V3 o, double az, double el, V3 eye) {
    const V3 e = eye - o; const double h = m_sqrt(e.x * e.x + e.z * e.z), dist = length(e);
    if (dist < 1) return 0;
    const double ea = m_atan2_approx(e.x, -e.z), ee = m_atan2_approx(e.y, h);
    double da = ea - az; da -= 2 * PI * m_floor((da + PI) / (2 * PI));
    const double de = ee - el;
    return m_exp(-(da / 0.06) * (da / 0.06)) * m_exp(-(de / 0.35) * (de / 0.35));
}
}   // namespace

int lindbergh_beacon(const V3* skyPos, int nsky, double clock, double lit, double dark, V3 eye, BeaconPart* out) {
    if (!BEAC.built || BEAC.building < 0 || BEAC.building >= nsky) return 0;
    const V3 E2 = BEAC.e, S2 = BEAC.s;
    const V3 piv = skyPos[BEAC.building] + E2 * AU + S2 * AV + UP * PIVOT;
    const double far = length(eye - piv);
    // It burned from dusk to dawn: on with the skyline's floodlit tops, and on through the night once it is fully dark after the
    // lamps of the evening go out. One turn every 30 seconds, clockwise seen from above [the sense assumed]; at rest by day, facing
    // east [assumed].
    const bool on = lit > 0.55 || dark > 0.3;
    double turn = clock / 30.0; turn -= m_floor(turn);
    const double az = on ? 2 * PI * turn : PI / 2;
    const V3 d = V3{m_sin(az) * m_cos(ROT_EL), m_sin(ROT_EL), -m_cos(az) * m_cos(ROT_EL)};
    int n = 0;
    if (far < 3000) {                                                       // the lamp itself, turning with its beam
        V3 x = cross(UP, d); x = normalize(x);
        out[n++] = BeaconPart{&BEAC.drum, piv, x, cross(d, x), d, false, 0};
    }
    if (!on) return n;
    // how strong the beams look: faint in the dusk, full once the night is dark
    const double k = m_clamp(0.45 + 0.55 * dark + 0.4 * m_max(0.0, lit - 0.55), 0.45, 1.0);
    const int lv = (int)m_clamp((k - 0.45) / 0.55 * 3.999, 0, 3);
    const V3 lamp = piv + d * 1.2;
    out[n++] = beam_part(&BEAC.rot[lv], lamp, d, ROT_LEN, eye);
    const V3 fd = V3{m_sin(FIX_AZ) * m_cos(FIX_EL), m_sin(FIX_EL), -m_cos(FIX_AZ) * m_cos(FIX_EL)};
    const V3 fo = skyPos[BEAC.building] + E2 * (AU + dot(fd, E2) * 2.55) + S2 * (AV + dot(fd, S2) * 2.55) + UP * (PLAT - 1.4);
    out[n++] = beam_part(&BEAC.fix[lv], fo, fd, FIX_LEN, eye);
    // the lamps' glare: a bright point at any distance, flashing out as the beam sweeps past the eye
    const double fr = toward(lamp, az, ROT_EL, eye), ff = toward(fo, FIX_AZ, FIX_EL, eye);
    out[n++] = glare_part(lamp, (1.4 + far * 0.0021) * (0.75 + 0.25 * k) * (1 + 8.0 * fr));
    out[n++] = glare_part(fo, (0.8 + far * 0.0013) * (0.75 + 0.25 * k) * (1 + 3.0 * ff));
    return n;
}

void michigan_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    if (m.kind == MODEL_TRIBUNE) tribune(mb);
    else { palmolive(mb); if (close) beacon_build(m); }
}
