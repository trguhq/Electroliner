// The Howard Theatre (1917) and the Norshore Theatre (1926) on Howard Street, beside the 'L''s Howard terminal, as they stood in
// June 1950 (MODEL_HOWARD_THEATRE, MODEL_NORSHORE), each modelled in its own right (a landmark tier of shape "model"; "model" in
// its record in data/prominent.json). Both stood on the south (Chicago) side of Howard Street, their fronts facing north.
//  - The Howard Theatre (1917, Henry L. Newhouse; Balaban & Katz's soon after), 1621 W. Howard St., in the Howard Theatre
//    Building (1615-47), which runs from the 'L''s embankment east to Marshfield Avenue: a three-storey block of shops and flats
//    in red-brown brick and white terra cotta, its middle raised over the entrance in a great arch with HOWARD THEATRE in its
//    band between two towers carrying domed lanterns; the auditorium behind, between the embankment and Marshfield, its axis
//    along the 'L', the stage and its fly tower at the south-east end, a tall chimney. The front block survives (OpenStreetMap
//    way 209957494, its outline here); the auditorium was razed in 1999. From photographs of the 1920s (a postcard of the
//    front, 1927, December 1929), the 1940s (from the 'L' platform), about 1950 (the domes over the 'L' from the west), the mid
//    1950s, 1962, the 1960s (the back from the tracks) and 2017 (Cinema Treasures, theatre 989), and the 1938-39 air photograph
//    for the auditorium's plan.
//  - The Norshore Theatre (1926, Rapp & Rapp for Lubliner & Trinz, run by Balaban & Katz; 3,017 seats; closed 1957, razed
//    December 1960), 1749 W. Howard St., between the Howard Bowl (west) and the North Shore National Bank (east, at
//    Hermitage Avenue): a white terra-cotta pavilion with a great arched window between two piers, the west one carrying the
//    tall vertical NORSHORE sign, the east one a little copper-domed cupola; three-storey wings of shops and offices either
//    side in buff brick and cream terra cotta; the auditorium of brown brick behind, the stage house at its south end. From
//    photographs of 1925 (the rendering), 1926, about 1930 (at night), about 1950 (in colour), 1955, the mid 1950s and 1960, the
//    1962 air photograph of the site cleared, and the 1938-39 air photograph for its plan (Cinema Treasures, theatre 964).
// What the sources do not give (the heights, most dimensions, the marquees' lettering in June 1950) is estimated from the
// photographs' proportions; docs/DATA.md says which. Detail is geometry and vertex colour only. After dark the marquees, their
// boards and the vertical signs light at dusk, the Norshore's pavilion is floodlit, the Howard's lanterns are outlined in
// bulbs, the lobbies glow behind the glass and the shops light, the flats and offices one by one (an opaque vertex's alpha is a
// lamp's threshold, gfx.h).
#include "skyline.h"

// asin and acos by Newton's method on m_sin: the web build has no maths library, and a builtin call becomes an import the
// page cannot give (it would not start)
static double asin_n(double y) { y = m_clamp(y, -0.9999, 0.9999); double a = y; for (int k = 0; k < 40; k++) a -= (m_sin(a) - y) / m_cos(a); return a; }
static double acos_n(double x) { return 1.5707963267948966 - asin_n(x); }
#include "lettering.h"
#include "smoke.h"

// ============================================================================================================================
// The frame and the helpers (as src/theatres.cpp has them)
// ============================================================================================================================
namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, cornice and sign; far off: the masses
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col flood(Col c) { c.a = 150; return c; }              // a face lit by floodlights after dark (gfx.h): a light colour at threshold 150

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
// a slim square beam from a to b, r its half width
void strut(MeshBuilder& mb, V3 a, V3 b, double r, Col c) {
    const V3 d = normalize(b - a);
    const V3 x = normalize(cross(d, m_abs(d.y) > 0.9 ? E : UP)), y = cross(x, d);
    const V3 o[4] = {(x + y) * r, (y - x) * r, (x + y) * -r, (x - y) * r};
    for (int k = 0; k < 4; k++) face(mb, a + o[k], a + o[(k + 1) % 4], b + o[(k + 1) % 4], b + o[k], scale(c, 0.85 + 0.15 * (k % 2)), o[k] + o[(k + 1) % 4]);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building).
// Plans run clockwise as a map shows them (north up), so a wall from (u0, v0) to (u1, v1) faces to the left of its way.
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
Wall wall(double u0, double v0, double u1, double v1) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    return Wall{P(u0, v0, 0), H(du / l, dv / l), H(dv / l, -du / l), l};
}
// the same between two points of a wall's plane (s, d): a sign's face, a marquee's end; it faces to the left of its way too
Wall wall_on(const Wall& w, double s0, double d0, double s1, double d1) {
    const V3 a = w.W(s0, 0, d0), b = w.W(s1, 0, d1), t = normalize(b - a);
    return Wall{a, t, cross(UP, t), length(b - a)};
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
struct Hole { double s0, s1, y0, y1; };
// the wall's face from s0 to s1 and y0 to y1 with rectangular holes left in it (holes do not overlap one another)
void holed(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, Col col, double d = 0) {
    if (!CLOSE) { rect(mb, w, s0, s1, y0, y1, d, col); return; }
    double ys[160]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 160) ys[m++] = y; };      // (rows of windows share their edges)
    add(y0); add(y1);
    for (int i = 0; i < nh; i++) {
        if (h[i].y0 > y0 && h[i].y0 < y1) add(h[i].y0);
        if (h[i].y1 > y0 && h[i].y1 < y1) add(h[i].y1);
    }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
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
            if (iv[j][0] > s + 1e-6) rect(mb, w, s, iv[j][0], ya, yb, d, col);
            s = m_max(s, iv[j][1]);
        }
        if (s1 > s + 1e-6) rect(mb, w, s, s1, ya, yb, d, col);
    }
}
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr
// up); far off only the glass, on the unbroken wall
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col glass, Col wallc, Col bar, double b = 0.05) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, 0.04, glass); return; }
    face(mb, w.W(h.s0, h.y0, -in), w.W(h.s1, h.y0, -in), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), glass, w.n);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s0, h.y1, 0), w.W(h.s0, h.y1, -in), w.W(h.s0, h.y0, -in), scale(wallc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s1, h.y0, -in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y1, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), scale(wallc, 0.60), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s1, h.y0, 0), w.W(h.s1, h.y0, -in), w.W(h.s0, h.y0, -in), scale(wallc, 1.02), UP);
    if (b <= 0) return;
    const double d = -in + 0.02;
    rect(mb, w, h.s0, h.s0 + b, h.y0, h.y1, d, bar); rect(mb, w, h.s1 - b, h.s1, h.y0, h.y1, d, bar);
    rect(mb, w, h.s0 + b, h.s1 - b, h.y0, h.y0 + b, d, bar); rect(mb, w, h.s0 + b, h.s1 - b, h.y1 - b, h.y1, d, bar);
    for (int i = 1; i < nc; i++) { double x = h.s0 + (h.s1 - h.s0) * i / nc; rect(mb, w, x - b * 0.6, x + b * 0.6, h.y0 + b, h.y1 - b, d + 0.005, bar); }
    for (int j = 1; j < nr; j++) { double y = h.y0 + (h.y1 - h.y0) * j / nr; rect(mb, w, h.s0 + b, h.s1 - b, y - b * 0.6, y + b * 0.6, d + 0.01, bar); }
}
// A window's glass, its lamp's threshold (gfx.h) set by the room behind it: `on` the earliest it may light (0 at dusk),
// `spread` how far the rooms differ; its shade varies a little from room to room, as a lit room's brightness does
Col pane(Col c, double on, double spread, double h) {
    c.a = (u8)(m_clamp(on + spread * h, 0, 1) * 255);
    double f = h * 9.73; f -= m_floor(f);
    double v = 0.65 + 0.7 * f;
    c.r = (u8)m_clamp(c.r * v, 0, 62); c.g = (u8)m_clamp(c.g * v, 0, 62); c.b = (u8)m_clamp(c.b * v, 0, 62);
    return c;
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
// lettering on a wall, centred at (s, y), d out of it; it reads the right way from outside (along -t: plans run clockwise)
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d) {
    text3(mb, w.W(s, y, d), w.t * -1.0, UP, w.n, str, height, th, gap, c);
}
// lettering round an arc of a wall's plane about (sc, yc), radius r, centred on the angle a (radians from the wall's +t, toward
// up), reading the right way from outside: from the larger s round to the smaller
void arc_letters(MeshBuilder& mb, const Wall& w, double sc, double yc, double r, double a, const char* str, double height, double th, double gap, Col c, double d) {
    const double un = height / 6; double W = -gap * un, wd;
    for (const char* p = str; *p; p++) { glyph(*p, wd); W += (wd + gap) * un; }
    double pen = -W / 2; char one[2] = {0, 0};
    for (const char* p = str; *p; p++) {
        glyph(*p, wd); const double mid = pen + wd * un / 2, ang = a + mid / r;
        const V3 o = w.W(sc + r * m_cos(ang), yc + r * m_sin(ang), d);
        const V3 right = w.t * -m_sin(ang) + UP * m_cos(ang), up = w.t * m_cos(ang) + UP * m_sin(ang);
        one[0] = *p; text3(mb, o, right, up, w.n, one, height, th, gap, c);
        pen += (wd + gap) * un;
    }
}
// a flat shape in the wall's plane d out of it: a fan from its first point over the rest (star-shaped from there)
void fan(MeshBuilder& mb, const Wall& w, const double* s, const double* y, int n, double d, Col c) {
    for (int i = 1; i + 1 < n; i++) tri(mb, w.W(s[0], y[0], d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
}
// a round-headed opening's arch in the wall's plane: n + 1 points from the left springing over to the right one
void arch_pts(double sc, double r, double ys, int n, double* s, double* y) {
    for (int i = 0; i <= n; i++) { double a = PI * (1 - (double)i / n); s[i] = sc + r * m_cos(a); y[i] = ys + r * m_sin(a); }
}
// a band round an arch, from radius r0 to r1, d out of the wall (an archivolt), between the angles a0 and a1 (radians)
void arch_band(MeshBuilder& mb, const Wall& w, double sc, double ys, double r0, double r1, double d, Col c, int n = 12, double a0 = 0, double a1 = PI) {
    for (int i = 0; i < n; i++) {
        double b0 = a1 - (a1 - a0) * i / n, b1 = a1 - (a1 - a0) * (i + 1) / n;
        face(mb, w.W(sc + r0 * m_cos(b0), ys + r0 * m_sin(b0), d), w.W(sc + r0 * m_cos(b1), ys + r0 * m_sin(b1), d),
             w.W(sc + r1 * m_cos(b1), ys + r1 * m_sin(b1), d), w.W(sc + r1 * m_cos(b0), ys + r1 * m_sin(b0), d), scale(c, 0.97 + 0.06 * (i % 2)), w.n);
    }
}
// the wall face round a round-headed opening, between its arch and the rectangle s0..s1 by ys..y1 about it: a fan from each of the
// rectangle's top corners over its side's foot and the arch up to the crown (they meet along the line from the crown), and the
// triangle between the corners and the crown when the rectangle stands higher than the arch
void arch_spandrels(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double s0, double s1, double y1, double d, Col c, int n = 12) {
    double s[40], y[40]; arch_pts(sc, r, ys, n, s, y);
    if (s[0] - s0 > 1e-6) tri(mb, w.W(s0, y1, d), w.W(s0, ys, d), w.W(s[0], y[0], d), c, w.n);
    for (int i = 0; i < n / 2; i++) tri(mb, w.W(s0, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    for (int i = n / 2; i < n; i++) tri(mb, w.W(s1, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    if (s1 - s[n] > 1e-6) tri(mb, w.W(s1, y1, d), w.W(s[n], y[n], d), w.W(s1, ys, d), c, w.n);
    if (y1 > ys + r + 1e-6) tri(mb, w.W(s0, y1, d), w.W(s[n / 2], y[n / 2], d), w.W(s1, y1, d), c, w.n);
}
// glass in a round-headed opening (sc +- r from its sill y0 up to its springing ys, a half circle over that) `in` behind the
// wall's face: the reveals and the soffit of the head, `nc` lights across, transoms at tr[], the springing's bar
void arched(MeshBuilder& mb, const Wall& w, double sc, double r, double y0, double ys, double in, Col glass, Col wallc, Col bar,
            int nc, const double* tr, int ntr, int nseg = 12) {
    const double d = CLOSE ? -in : 0.04;
    double s_[40], y_[40]; arch_pts(sc, r, ys, nseg, s_, y_);
    face(mb, w.W(sc - r, y0, d), w.W(sc + r, y0, d), w.W(sc + r, ys, d), w.W(sc - r, ys, d), glass, w.n);
    for (int i = 0; i < nseg; i++) tri(mb, w.W(sc, ys, d), w.W(s_[i], y_[i], d), w.W(s_[i + 1], y_[i + 1], d), glass, w.n);
    if (!CLOSE) return;
    face(mb, w.W(sc - r, y0, 0), w.W(sc - r, ys, 0), w.W(sc - r, ys, d), w.W(sc - r, y0, d), scale(wallc, 0.78), w.t);
    face(mb, w.W(sc + r, y0, 0), w.W(sc + r, ys, 0), w.W(sc + r, ys, d), w.W(sc + r, y0, d), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(sc - r, y0, 0), w.W(sc + r, y0, 0), w.W(sc + r, y0, d), w.W(sc - r, y0, d), scale(wallc, 1.02), UP);
    for (int i = 0; i < nseg; i++) {
        const double am = PI * (1 - (i + 0.5) / nseg);
        face(mb, w.W(s_[i], y_[i], 0), w.W(s_[i + 1], y_[i + 1], 0), w.W(s_[i + 1], y_[i + 1], d), w.W(s_[i], y_[i], d), scale(wallc, 0.66), w.t * -m_cos(am) + UP * -m_sin(am));
    }
    const double bd = d + 0.03, b = 0.05;
    for (int k = 1; k < nc; k++) {
        const double x = sc - r + 2 * r * k / nc, top = ys + m_sqrt(m_max(0.0, r * r - (x - sc) * (x - sc)));
        rect(mb, w, x - b, x + b, y0, top, bd, bar);
    }
    for (int k = 0; k < ntr; k++) rect(mb, w, sc - r, sc + r, tr[k] - b, tr[k] + b, bd + 0.005, bar);
    rect(mb, w, sc - r, sc + r, ys - b, ys + b, bd + 0.005, bar);
}
// ---- runs along a plan ----
struct P2 { double u, v; };
// the outward normal of segment i of a path (plans run clockwise: out is to the left of the way along)
P2 seg_n(const P2* p, int i) { double du = p[i + 1].u - p[i].u, dv = p[i + 1].v - p[i].v, l = m_sqrt(du * du + dv * dv); return P2{dv / l, -du / l}; }
// point i of a path set out by d, mitred at the corners (a path whose ends meet is mitred there too)
P2 offset(const P2* p, int n, int i, double d) {
    const bool closed = m_abs(p[0].u - p[n - 1].u) + m_abs(p[0].v - p[n - 1].v) < 1e-6;
    P2 a = i > 0 ? seg_n(p, i - 1) : closed ? seg_n(p, n - 2) : seg_n(p, 0), b = i < n - 1 ? seg_n(p, i) : closed ? seg_n(p, 0) : seg_n(p, n - 2);
    double mu = a.u + b.u, mv = a.v + b.v, ml = m_sqrt(mu * mu + mv * mv);
    if (ml < 1e-6) return P2{p[i].u + a.u * d, p[i].v + a.v * d};
    mu /= ml; mv /= ml; double k = d / m_max(0.2, mu * a.u + mv * a.v);
    return P2{p[i].u + mu * k, p[i].v + mv * k};
}
// a moulding along a path: a profile of points (y up, d out) from its foot on the wall to its top back on the wall, swept along
// the path with mitred corners, and its ends closed (an open path's)
void moulding(MeshBuilder& mb, const P2* p, int n, const double* py, const double* pd, int np, Col c, bool ends = true) {
    for (int j = 0; j + 1 < np; j++) {
        const double dy = py[j + 1] - py[j], dd = pd[j + 1] - pd[j];
        const Col cj = dy > 1e-6 ? (dd > 0.05 ? scale(c, 0.80) : c) : dd > 0 ? scale(c, 0.62) : scale(c, 1.06);     // undersides darker, tops lighter
        for (int i = 0; i + 1 < n; i++) {
            P2 a0 = offset(p, n, i, pd[j]), b0 = offset(p, n, i + 1, pd[j]), a1 = offset(p, n, i, pd[j + 1]), b1 = offset(p, n, i + 1, pd[j + 1]);
            P2 nn = seg_n(p, i);
            face(mb, P(a0.u, a0.v, py[j]), P(b0.u, b0.v, py[j]), P(b1.u, b1.v, py[j + 1]), P(a1.u, a1.v, py[j + 1]), cj, H(nn.u, nn.v) * dy + UP * -dd);
        }
    }
    if (!ends) return;
    for (int e = 0; e < 2; e++) {                                   // the ends: the profile's section
        const int i = e ? n - 1 : 0; const int k = e ? n - 2 : 0;
        const double tu = p[k + 1].u - p[k].u, tv = p[k + 1].v - p[k].v, tl = m_sqrt(tu * tu + tv * tv);
        const V3 want = H(tu / tl, tv / tl) * (e ? 1.0 : -1.0);
        double ym = (py[0] + py[np - 1]) / 2;
        for (int j = 0; j + 1 < np; j++) {
            P2 a = offset(p, n, i, pd[j]), b = offset(p, n, i, pd[j + 1]);
            tri(mb, P(p[i].u, p[i].v, ym), P(a.u, a.v, py[j]), P(b.u, b.v, py[j + 1]), scale(c, 0.85), want);
        }
    }
}
// a level face over a simple plan (ear clipping), at height y
double area(const P2* p, int n) { double a = 0; for (int i = 0; i < n; i++) { const P2 &q = p[i], &r = p[(i + 1) % n]; a += q.u * r.v - r.u * q.v; } return a / 2; }
void lid(MeshBuilder& mb, const P2* p, int n, double y, Col c) {
    int id[64]; int m = n < 64 ? n : 64; for (int i = 0; i < m; i++) id[i] = i;
    const double sg = area(p, m) > 0 ? 1 : -1;
    auto cr = [&](P2 a, P2 b, P2 q) { return (b.u - a.u) * (q.v - a.v) - (b.v - a.v) * (q.u - a.u); };
    int guard = 0;
    while (m > 3 && guard++ < 400) {
        bool cut = false;
        for (int i = 0; i < m && !cut; i++) {
            const P2 a = p[id[(i + m - 1) % m]], b = p[id[i]], q = p[id[(i + 1) % m]];
            if (cr(a, b, q) * sg <= 1e-9) continue;                                    // a reflex corner: no ear
            bool inside = false;
            for (int j = 0; j < m && !inside; j++) {
                if (j == i || j == (i + 1) % m || j == (i + m - 1) % m) continue;
                const P2 t = p[id[j]];
                if (cr(a, b, t) * sg > 0 && cr(b, q, t) * sg > 0 && cr(q, a, t) * sg > 0) inside = true;
            }
            if (inside) continue;
            tri(mb, P(a.u, a.v, y), P(b.u, b.v, y), P(q.u, q.v, y), c, UP);
            for (int j = i; j + 1 < m; j++) id[j] = id[j + 1];
            m--; cut = true;
        }
        if (!cut) break;
    }
    if (m == 3) tri(mb, P(p[id[0]].u, p[id[0]].v, y), P(p[id[1]].u, p[id[1]].v, y), P(p[id[2]].u, p[id[2]].v, y), c, UP);
}
// ---- ornament ----
// a relief panel: a raised square with a sunk field and a boss (a rosette or a mask, from afar)
void relief(MeshBuilder& mb, const Wall& w, double s, double y, double hw, double hh, Col c, double d = 0) {
    if (!CLOSE) return;
    block(mb, w, s - hw, s + hw, y - hh, y + hh, d, d + 0.08, scale(c, 1.03), false);
    rect(mb, w, s - hw * 0.72, s + hw * 0.72, y - hh * 0.72, y + hh * 0.72, d + 0.085, scale(c, 0.80));
    block(mb, w, s - hw * 0.34, s + hw * 0.34, y - hh * 0.34, y + hh * 0.34, d + 0.08, d + 0.16, scale(c, 1.05), false);
}
// a boss: a small raised square (a rosette, a mask or a cherub's head from the street)
void boss(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d, Col c) {
    if (!CLOSE) return;
    block(mb, w, s - r, s + r, y - r, y + r, d, d + r * 0.7, c, false);
}
// a small finial: a square shaft on a plinth under a ball (an urn or a pinnacle from the street)
void finial(MeshBuilder& mb, V3 at, double s, double h, Col c) {
    const V3 a = E * s, b = S * s;
    auto bx = [&](double k, double y0, double y1) {
        V3 p0 = at - a * k - b * k, p1 = at + a * k - b * k, p2 = at + a * k + b * k, p3 = at - a * k + b * k;
        face(mb, p0 + UP * y0, p1 + UP * y0, p1 + UP * y1, p0 + UP * y1, scale(c, 0.95), S * -1.0);
        face(mb, p1 + UP * y0, p2 + UP * y0, p2 + UP * y1, p1 + UP * y1, c, E);
        face(mb, p2 + UP * y0, p3 + UP * y0, p3 + UP * y1, p2 + UP * y1, scale(c, 0.9), S);
        face(mb, p3 + UP * y0, p0 + UP * y0, p0 + UP * y1, p3 + UP * y1, scale(c, 0.86), E * -1.0);
        face(mb, p0 + UP * y1, p1 + UP * y1, p2 + UP * y1, p3 + UP * y1, scale(c, 1.05), UP);
    };
    bx(1.0, 0, h * 0.25); bx(0.55, h * 0.25, h * 0.7); bx(0.8, h * 0.7, h * 0.85); bx(0.35, h * 0.85, h);
}
// a flat ornament standing out of the wall: an outline (a fan from its first point) at d, and its edges back to the wall
void plaque(MeshBuilder& mb, const Wall& w, const double* s, const double* y, int n, double d0, double d, Col c) {
    fan(mb, w, s, y, n, d, c);
    if (!CLOSE) return;
    for (int i = 1; i + 1 < n; i++) {
        const double ms = (s[i] + s[i + 1]) / 2 - s[0], my = (y[i] + y[i + 1]) / 2 - y[0];
        face(mb, w.W(s[i], y[i], d0), w.W(s[i + 1], y[i + 1], d0), w.W(s[i + 1], y[i + 1], d), w.W(s[i], y[i], d), scale(c, 0.78), w.t * ms + UP * my);
    }
}
// a scallop shell: ribs fanning from its hinge at (s, y) up to radius r, light and shade by turns, d out of the wall
void scallop(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d0, double d, Col c) {
    const int n = 9;
    double ss[n + 2], yy[n + 2]; ss[0] = s; yy[0] = y;
    for (int i = 0; i <= n; i++) { double a = PI * i / n; ss[i + 1] = s + r * m_cos(a); yy[i + 1] = y + r * m_sin(a); }
    for (int i = 0; i < n; i++) tri(mb, w.W(ss[0], yy[0], d), w.W(ss[i + 1], yy[i + 1], d), w.W(ss[i + 2], yy[i + 2], d), scale(c, i % 2 ? 0.84 : 1.05), w.n);
    if (!CLOSE || m_abs(d - d0) < 1e-6) return;
    for (int i = 1; i <= n; i++) face(mb, w.W(ss[i], yy[i], d0), w.W(ss[i + 1], yy[i + 1], d0), w.W(ss[i + 1], yy[i + 1], d), w.W(ss[i], yy[i], d), scale(c, 0.8), w.t * (ss[i] + ss[i + 1] - 2 * s) + UP * (yy[i] + yy[i + 1] - 2 * y));
}
// a lozenge (a diamond) in the wall's plane about (s, y), hw and hh its half width and half height, d out of it
void lozenge(MeshBuilder& mb, const Wall& w, double s, double y, double hw, double hh, double d, Col c) {
    face(mb, w.W(s, y - hh, d), w.W(s + hw, y, d), w.W(s, y + hh, d), w.W(s - hw, y, d), c, w.n);
}
// a steel fire escape down a wall from a door at `top`: landings and flights in zigzag, a railing
void fire_escape(MeshBuilder& mb, const Wall& w, double s, double top, int flights, Col iron) {
    if (!CLOSE) return;
    const double dep = 1.1, wd = 3.2, fh = top / flights;
    for (int k = 0; k <= flights; k++) {
        const double y = top - k * fh;
        if (k < flights || y > 2.5) {
            block(mb, w, s - wd / 2, s + wd / 2, y - 0.08, y, 0, dep, iron);
            rect(mb, w, s - wd / 2, s + wd / 2, y + 0.9, y + 0.95, dep, iron);
            for (double x = s - wd / 2; x <= s + wd / 2 + 0.01; x += 0.8) rect(mb, w, x - 0.02, x + 0.02, y, y + 0.95, dep + 0.005, iron);
        }
        if (k < flights) {
            const double ya = y, yb = y - fh, sa = (k % 2) ? s - wd / 2 + 0.3 : s + wd / 2 - 0.3, sb = (k % 2) ? s + wd / 2 - 0.3 : s - wd / 2 + 0.3;
            face(mb, w.W(sa, ya, dep * 0.2), w.W(sb, yb, dep * 0.2), w.W(sb, yb, dep * 0.8), w.W(sa, ya, dep * 0.8), scale(iron, 1.3), UP);
            face(mb, w.W(sa, ya + 0.9, dep * 0.8), w.W(sb, yb + 0.9, dep * 0.8), w.W(sb, yb + 0.95, dep * 0.8), w.W(sa, ya + 0.95, dep * 0.8), iron, w.n);
        }
    }
}
// one bulb: a small square at p facing along n
void bulb_at(MeshBuilder& mb, V3 p, V3 n, double r, Col c = rgb(0.98, 0.94, 0.80, 0.0)) {
    const V3 a = normalize(cross(n, m_abs(n.y) > 0.9 ? E : UP)) * r, b = normalize(cross(a, n)) * r;
    face(mb, p - a - b, p + a - b, p + a + b, p - a + b, c, n);
}
// bulbs in a ceiling at height y over the wall's s0..s1, from d0 to d1 (a vestibule's under the marquee)
void ceiling_bulbs(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double d0, double d1, double step) {
    if (!CLOSE) return;
    for (double dd = d0 + step * 0.5; dd < d1 - step * 0.3; dd += step)
        for (double s = s0 + step * 0.5; s < s1 - step * 0.3; s += step) bulb_at(mb, w.W(s, y - 0.02, dd), UP * -1.0, 0.06);
}
// a run of bulbs (squares) along a line of the wall's plane from (s0, y0) to (s1, y1), one every `step`
void bulbs(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double step, double r, double d, Col c) {
    if (!CLOSE) return;
    const double l = m_sqrt((s1 - s0) * (s1 - s0) + (y1 - y0) * (y1 - y0)); const int n = (int)(l / step);
    for (int i = 0; i <= n; i++) { const double f = n ? (double)i / n : 0.5, s = s0 + (s1 - s0) * f, y = y0 + (y1 - y0) * f; rect(mb, w, s - r, s + r, y - r, y + r, d, c); }
}
// dentils under a cornice: small blocks every `step` along the wall from s0 to s1, from y0 to y1, d out
void dentils(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double step, Col c) {
    if (!CLOSE) return;
    for (double s = s0 + step * 0.5; s < s1 - step * 0.4; s += step) block(mb, w, s - step * 0.27, s + step * 0.27, y0, y1, 0, d, c);
}
// ---- colours ----
const Col GLASS = K(0.10, 0.12, 0.14), BULB = rgb(0.98, 0.94, 0.80, 0.0), NEON_RED = rgb(0.86, 0.10, 0.07, 0.0),
          BOARD = rgb(0.92, 0.90, 0.84, 0.0), IRON = K(0.14, 0.14, 0.14), BRONZE = K(0.30, 0.25, 0.17), TAR = K(0.24, 0.23, 0.22),
          INK = K(0.09, 0.08, 0.08), COPPER = K(0.36, 0.56, 0.47), GRAVEL = K(0.33, 0.32, 0.30);
const Col LOBBY = pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.55);       // a lobby behind glass: lit from dusk
// a shop's window glass: lit from dusk, and many all night
Col shop_glass(double h) { double f = h * 7.31; f -= m_floor(f); return f < 0.34 ? pane(K(0.12, 0.12, 0.11), 1.0, 0, h) : pane(K(0.16, 0.15, 0.13), 0.02, 0.10, h); }
// A marquee standing out of a front `w`: its face along the front from s = a to s = b, `out` from the wall, its ends slanting
// back to the wall at s = a0 and b0 (a trapezoid seen from above), y0 to y1; its soffit full of bulbs, a row of bulbs along the
// top and foot of each face. The faces are returned for the boards and lettering.
struct Marquee { Wall front, end0, end1; double y0, y1; };
Marquee marquee(MeshBuilder& mb, const Wall& w, double a0, double a, double b, double b0, double out, double y0, double y1, Col body, Col soffit) {
    Marquee m{wall_on(w, a, out, b, out), wall_on(w, a0, 0, a, out), wall_on(w, b, out, b0, 0), y0, y1};
    const Wall* f[3] = {&m.end0, &m.front, &m.end1};
    for (int i = 0; i < 3; i++) rect(mb, *f[i], 0, f[i]->len, y0, y1, 0, body);
    face(mb, w.W(a0, y1, 0), w.W(b0, y1, 0), w.W(b, y1, out), w.W(a, y1, out), scale(body, 0.8), UP);
    face(mb, w.W(a0, y0, 0), w.W(b0, y0, 0), w.W(b, y0, out), w.W(a, y0, out), soffit, UP * -1.0);
    if (!CLOSE) return m;
    for (int i = 0; i < 3; i++) { bulbs(mb, *f[i], 0.2, y1 - 0.14, f[i]->len - 0.2, y1 - 0.14, 0.38, 0.055, 0.03, BULB); bulbs(mb, *f[i], 0.2, y0 + 0.14, f[i]->len - 0.2, y0 + 0.14, 0.38, 0.055, 0.03, BULB); }
    for (double dd = 0.55; dd < out - 0.3; dd += 0.62) {                // the soffit's bulbs: rows across the trapezoid
        const double sa = a0 + (a - a0) * dd / out + 0.4, sb = b0 + (b - b0) * dd / out - 0.4;
        for (double s = sa; s < sb; s += 0.62) {
            const V3 p = w.W(s, y0 - 0.02, dd);
            face(mb, p - w.t * 0.07 - w.n * 0.07, p + w.t * 0.07 - w.n * 0.07, p + w.t * 0.07 + w.n * 0.07, p - w.t * 0.07 + w.n * 0.07, BULB, UP * -1.0);
        }
    }
    return m;
}
// a body of turning (a dome, a drum, a lantern): a profile of radii and heights turned about (u, v) in `seg` faces
void lathe(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, int seg, Col col, double phase = 0) {
    for (int j = 0; j + 1 < np; j++)
        for (int k = 0; k < seg; k++) {
            const double a0 = 2 * PI * (k + phase) / seg, a1 = 2 * PI * (k + 1 + phase) / seg, am = (a0 + a1) / 2;
            const V3 p00 = P(u + rr[j] * m_cos(a0), v + rr[j] * m_sin(a0), yy[j]), p01 = P(u + rr[j] * m_cos(a1), v + rr[j] * m_sin(a1), yy[j]);
            const V3 p10 = P(u + rr[j + 1] * m_cos(a0), v + rr[j + 1] * m_sin(a0), yy[j + 1]), p11 = P(u + rr[j + 1] * m_cos(a1), v + rr[j + 1] * m_sin(a1), yy[j + 1]);
            const V3 out = H(m_cos(am), m_sin(am)) * (yy[j + 1] - yy[j]) + UP * (rr[j] - rr[j + 1]);
            const Col c = scale(col, 0.84 + 0.16 * (0.5 + 0.5 * m_cos(am - 0.9)));
            if (rr[j + 1] < 1e-4) tri(mb, p00, p01, p10, c, out);
            else if (rr[j] < 1e-4) tri(mb, p00, p11, p10, c, out);
            else face(mb, p00, p01, p11, p10, c, out);
        }
}
// a shop front in a wall from s0 to s1: its west pier (and its east one, the last of a run), plate glass, a transom, a sign board
// over it; the bulkhead under the glass
void shopfront(MeshBuilder& mb, const Wall& w, double s0, double s1, double glassTop, double transTop, double headTop, Col pier, Col sign, double h, bool last = true) {
    const double g1 = last ? s1 - 0.3 : s1;                                                // where the glass ends: the east pier, or the next shop's
    rect(mb, w, s0, s1, FY, 0.5, 0.03, scale(pier, 0.86));                                  // the bulkhead
    rect(mb, w, s0 + 0.3, g1, 0.5, glassTop, -0.25, shop_glass(h));                        // the plate glass, set in
    rect(mb, w, s0 + 0.3, g1, glassTop + 0.06, transTop, -0.25, pane(K(0.12, 0.12, 0.11), 0.1, 0.4, h));
    rect(mb, w, s0 + 0.1, s1 - 0.1, transTop + 0.1, headTop - 0.12, 0.06, sign);           // the sign board
    if (!CLOSE) return;
    block(mb, w, s0, s0 + 0.3, 0.5, transTop, -0.25, 0.04, pier, false); if (last) block(mb, w, s1 - 0.3, s1, 0.5, transTop, -0.25, 0.04, pier, false);
    rect(mb, w, s0 + 0.3, g1, glassTop, glassTop + 0.06, -0.2, BRONZE);
    face(mb, w.W(s0 + 0.3, 0.5, 0), w.W(g1, 0.5, 0), w.W(g1, 0.5, -0.25), w.W(s0 + 0.3, 0.5, -0.25), scale(pier, 1.05), UP);
    face(mb, w.W(s0 + 0.3, transTop, 0), w.W(g1, transTop, 0), w.W(g1, transTop, -0.25), w.W(s0 + 0.3, transTop, -0.25), scale(pier, 0.6), UP * -1.0);
    rect(mb, w, s0, s1, transTop, transTop + 0.1, 0.0, scale(pier, 0.92));
    rect(mb, w, s0, s0 + 0.1, transTop + 0.1, headTop - 0.12, 0.0, scale(pier, 0.92)); rect(mb, w, s1 - 0.1, s1, transTop + 0.1, headTop - 0.12, 0.0, scale(pier, 0.92));
    rect(mb, w, s0, s1, headTop - 0.12, headTop, 0.0, scale(pier, 0.92));
}
// a shop's name on its sign board (s0..s1 of wall w, the board from y0 to y1), light letters on a dark board and dark on a light
// one, lit after dark (ASSUMED: the names but a few the photographs show); an awning rolled up under the board on some
void shop_name(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const char* name, Col board, bool awning, Col canvas) {
    if (!CLOSE) return;
    if (name && *name) {
        int n = 0; for (const char* q = name; *q; q++) n++;
        const double hgt = m_min(0.44, m_min((y1 - y0) * 0.62, (s1 - s0 - 0.4) / (n * 0.86)));
        const bool dark = board.r + board.g + board.b < 300;
        letters(mb, w, (s0 + s1) / 2, (y0 + y1) / 2, name, hgt, hgt * 0.17, 1.4, dark ? rgb(0.95, 0.90, 0.72, 0.03) : K(0.12, 0.10, 0.09), 0.09);
    }
    if (awning) {                                                             // the awning's roller and its valance, rolled up against the front
        block(mb, w, s0 + 0.15, s1 - 0.15, y0 - 0.32, y0 - 0.06, 0.0, 0.22, canvas);
        for (double x = s0 + 0.35; x < s1 - 0.3; x += 0.5) rect(mb, w, x, x + 0.22, y0 - 0.32, y0 - 0.06, 0.225, scale(canvas, 1.4));
    }
}
// an exit door at the foot of a wall (s centre, w wide), a canopy over it and a lamp lit after dark
void exit_door(MeshBuilder& mb, const Wall& w, double s, double wd, Col wallc) {
    const Hole h{s - wd / 2, s + wd / 2, 0, 2.5};
    window(mb, w, h, 0.18, 2, 1, K(0.26, 0.22, 0.18), wallc, IRON, 0.05);
    if (!CLOSE) return;
    block(mb, w, s - wd / 2 - 0.35, s + wd / 2 + 0.35, 2.62, 2.75, 0, 0.9, K(0.30, 0.30, 0.29));
    block(mb, w, s - 0.12, s + 0.12, 2.95, 3.2, 0, 0.18, rgb(0.96, 0.86, 0.62, 0.02), false);
}
// a billboard on its frame against a wall: a light poster with blocks of colour on it (no legible text: ASSUMED)
void billboard(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, int seed) {
    const Col frame = K(0.20, 0.24, 0.20);
    rect(mb, w, s0 - 0.15, s1 + 0.15, y0 - 0.15, y1 + 0.15, 0.14, frame);
    rect(mb, w, s0, s1, y0, y1, 0.18, K(0.86, 0.84, 0.78));
    if (!CLOSE) return;
    const Col ink[5] = {K(0.62, 0.14, 0.10), K(0.14, 0.22, 0.44), K(0.86, 0.66, 0.16), K(0.16, 0.36, 0.20), K(0.20, 0.18, 0.16)};
    const double L = s1 - s0, Hh = y1 - y0;
    for (int k = 0; k < 3; k++) {
        const double h = hash2(seed, k), a = s0 + L * (0.06 + 0.3 * k + 0.05 * h), b = a + L * (0.18 + 0.1 * hash2(seed + 7, k));
        const double c0 = y0 + Hh * (0.12 + 0.5 * hash2(seed + 3, k)), c1 = m_min(y1 - Hh * 0.08, c0 + Hh * (0.25 + 0.3 * h));
        rect(mb, w, a, m_min(b, s1 - 0.2), c0, c1, 0.21 + 0.012 * k, ink[(seed + k) % 5]);
    }
    for (double s = s0 + 0.6; s < s1; s += 2.4) strut(mb, w.W(s, y0 - 0.15, 0.14), w.W(s, 0.2, 0.75), 0.04, frame);
}
// a stack of back porches of the flats upstairs (the Chicago kind, wooden, painted grey: ASSUMED), from s to s + wd along a wall,
// `dep` out from it: posts, a deck at each floor, railings, a stair from each deck down to the one below
void back_porch(MeshBuilder& mb, const Wall& w, double s, double wd, double dep, const double* fl, int nf) {
    if (!CLOSE) return;
    const Col wood = K(0.58, 0.56, 0.50), dark = K(0.40, 0.39, 0.36);
    for (int k = 0; k < 4; k++) { const double ps = k % 2 ? s + wd - 0.08 : s + 0.08, pd = k / 2 ? dep - 0.08 : 0.08; strut(mb, w.W(ps, 0, pd), w.W(ps, fl[nf - 1] + 1.0, pd), 0.07, wood); }
    for (int i = 0; i < nf; i++) {
        const double y = fl[i];
        block(mb, w, s, s + wd, y - 0.15, y, 0.0, dep, wood);
        rect(mb, w, s, s + wd, y + 0.95, y + 1.05, dep + 0.01, wood);                                    // the rail and the balusters
        for (double x = s + 0.15; x < s + wd - 0.1; x += 0.25) rect(mb, w, x, x + 0.05, y, y + 0.95, dep + 0.015, dark);
        const Wall side = wall_on(w, s + wd + 0.005, dep, s + wd + 0.005, 0.0);
        rect(mb, side, 0.0, dep, y + 0.95, y + 1.05, 0.0, wood);
        if (i == 0) continue;                                                                             // the stair from this deck down to the one below
        const double y0 = fl[i - 1], a = s + 0.3, b = s + wd * 0.55;
        face(mb, w.W(b, y, dep * 0.25), w.W(a, y0, dep * 0.25), w.W(a, y0, dep * 0.75), w.W(b, y, dep * 0.75), scale(wood, 1.1), UP);
    }
}
}   // namespace

// ============================================================================================================================
// The Howard Theatre
// ============================================================================================================================
namespace {
// The plan (u east along Howard Street, v south; metres from the plan's centre): the front block of OpenStreetMap way
// 209957494 from the 'L''s embankment (its south-west corner cut back where the embankment's wall stands) to Marshfield
// Avenue, its middle (the theatre's front, 1621) between two towers; the auditorium behind, between the embankment and
// Marshfield, and the fly tower over the stage at its south-east end (the 1938-39 air photograph: the shadow of the fly
// tower's north wall across the auditorium's roof).
const double HW = -38.9, HE = 38.0, HF = -37.0, HR = -18.3;          // the block's west and east ends, its front and its back
const double HCW = -29.9, HCV = -28.0;                                // the cut corner by the embankment: from (HW, HCV) to (HCW, HR)
const double HT0 = -8.5, HT1 = -5.1, HT2 = 3.9, HT3 = 7.3;            // the towers: the west one HT0..HT1, the east HT2..HT3; the arch between
const double HPF = -37.35, HTF = -37.6, HPR = -13.65;                 // the arch's face, the towers' face; the back of the lobby block
const double H_SHOP = 4.6, H_WALL = 12.3, H_FRIEZE = 12.9, H_CORN = 13.25, H_PAR = 13.75, H_ROOF = 13.0;
const double H_TOWER = 14.8, H_SPRING = 9.3, H_ARCH_R = 3.7, H_CREST_R = 6.75;
const double H_AUD = 15.8, H_FLY = 21.8, H_CHIMNEY = 34.0;
const double HM0 = 4.3, HM1 = 6.3, HM_OUT = 2.0;                      // the marquee (to the kerb)
const Col H_BRICK = K(0.47, 0.22, 0.17), H_TC = K(0.90, 0.88, 0.82), H_TCD = K(0.78, 0.75, 0.68), H_COMMON = K(0.48, 0.36, 0.29),
          H_AUDB = K(0.52, 0.40, 0.33), H_SIGN = K(0.10, 0.13, 0.11), H_DOME = K(0.88, 0.86, 0.80), H_MARQ = K(0.82, 0.80, 0.74);
// the auditorium's plan: its north wall behind the east wing, Marshfield's building line, the fly tower's corner, the wall along
// the embankment, and its corner round the back of the lobby block (clockwise)
const P2 H_AUD_P[8] = {{7.6, -17.5}, {37.8, -17.5}, {37.8, 10.8}, {37.8, 26.6}, {32.0, 36.6}, {20.2, 18.9}, {-0.5, -12.1}, {7.6, -12.1}};
const int HA_B = 1, HA_H = 2, HA_C = 3, HA_D = 4, HA_G = 5;            // (indices: the fly tower is H, C, D, G)

// a window of the flats or offices upstairs, its terra-cotta surround; `orn` a cartouche over it
void h_window(MeshBuilder& mb, const Wall& w, const Hole& h, int seed, int orn) {
    window(mb, w, h, 0.2, 2, 2, pane(GLASS, 0.25, 1.05, hash2(seed, 3)), H_BRICK, K(0.86, 0.84, 0.78), 0.045);
    if (!CLOSE) return;
    const double s0 = h.s0, s1 = h.s1;
    block(mb, w, s0 - 0.28, s1 + 0.28, h.y0 - 0.22, h.y0 - 0.06, 0, 0.12, scale(H_TC, 1.03));      // the sill
    block(mb, w, s0 - 0.18, s0, h.y0 - 0.06, h.y1, 0, 0.06, H_TC, false); block(mb, w, s1, s1 + 0.18, h.y0 - 0.06, h.y1, 0, 0.06, H_TC, false);
    block(mb, w, s0 - 0.18, s1 + 0.18, h.y1, h.y1 + 0.18, 0, 0.06, H_TC, false);
    if (orn == 1) {                                                                                   // a cartouche over the window
        const double c = (s0 + s1) / 2;
        block(mb, w, s0 - 0.25, s1 + 0.25, h.y1 + 0.18, h.y1 + 0.3, 0, 0.1, scale(H_TC, 1.03), false);
        const double X[] = {0.0, 0.42, 0.55, 0.38, 0.16, 0.0}, Y[] = {0.0, 0.05, 0.3, 0.52, 0.62, 0.66};
        double s_[16], y_[16]; int k = 0; s_[k] = c; y_[k] = h.y1 + 0.55; k++;
        for (int i = 0; i < 6; i++) { s_[k] = c + X[i]; y_[k] = h.y1 + 0.3 + Y[i]; k++; }
        for (int i = 4; i >= 0; i--) { s_[k] = c - X[i]; y_[k] = h.y1 + 0.3 + Y[i]; k++; }
        plaque(mb, w, s_, y_, k, 0.0, 0.14, H_TC);
        boss(mb, w, c, h.y1 + 0.58, 0.11, 0.14, H_TCD);
    } else if (orn == 2) block(mb, w, (s0 + s1) / 2 - 0.16, (s0 + s1) / 2 + 0.16, h.y1 - 0.05, h.y1 + 0.3, 0.06, 0.16, scale(H_TC, 1.04), false);     // a keystone
}
// quoins: white terra-cotta blocks up a corner of brick, long and short by turns (`dir` +1 they reach toward +s from s, -1 back)
void h_quoins(MeshBuilder& mb, const Wall& w, double s, int dir, double y0, double y1, double d) {
    if (!CLOSE) return;
    int i = 0;
    for (double y = y0; y + 0.5 < y1 + 1e-6; y += 0.6, i++) {
        const double len = i % 2 ? 0.48 : 0.78, a = dir > 0 ? s : s - len, b = dir > 0 ? s + len : s;
        block(mb, w, a, b, y + 0.04, y + 0.56, d, d + 0.05, i % 2 ? H_TC : scale(H_TC, 0.97), false);
    }
}
// the frieze, the cornice and the parapet with its coping along a run of the front (a path of the plan), its urns
void h_cornice(MeshBuilder& mb, const P2* path, int n, bool urns) {
    const double py[8] = {H_FRIEZE, H_FRIEZE, H_FRIEZE + 0.12, H_FRIEZE + 0.12, H_CORN - 0.06, H_CORN, H_CORN, H_CORN}, pd[8] = {0, 0.08, 0.12, 0.2, 0.42, 0.42, 0.0, 0.0};
    moulding(mb, path, n, py, pd, 7, H_TC);
    const double cy[4] = {H_PAR - 0.12, H_PAR - 0.12, H_PAR, H_PAR}, cd[4] = {0, 0.06, 0.06, -0.35};      // the parapet's coping
    moulding(mb, path, n, cy, cd, 4, scale(H_TC, 1.04));
    for (int i = 0; i + 1 < n; i++) {
        const Wall w = wall(path[i].u, path[i].v, path[i + 1].u, path[i + 1].v);
        rect(mb, w, 0, w.len, H_WALL, H_FRIEZE, 0, H_TC);                                   // the frieze
        rect(mb, w, 0, w.len, H_CORN, H_PAR - 0.12, 0, H_TC);                               // the parapet
        if (!CLOSE) continue;
        for (double s = 0.6; s < w.len - 0.4; s += 0.95) boss(mb, w, s, (H_WALL + H_FRIEZE) / 2, 0.13, 0.0, H_TCD);
        dentils(mb, w, 0.15, w.len - 0.15, H_FRIEZE - 0.16, H_FRIEZE - 0.02, 0.1, 0.3, scale(H_TC, 1.02));
        if (urns) for (double s = 1.9; s < w.len - 1.0; s += 7.6) finial(mb, w.W(s, H_PAR, -0.15), 0.17, 0.85, H_TC);
    }
}
// a wing's front on Howard Street from s0 to s1 of wall w: shop fronts under a white band, two storeys of flats with a window
// to each bay in a terra-cotta surround, the frieze; nb bays; at a free corner (qa, qb) a pier of brick and quoins, at the
// other end (against a tower) its blocks stop 3 cm short of the tower's side
void h_wing(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, int seed, bool qa, bool qb, const char* const* names) {
    const double bw = (s1 - s0) / nb, k0 = qa ? s0 + 0.6 : s0 + 0.03, k1 = qb ? s1 - 0.6 : s1 - 0.03, kw = (k1 - k0) / nb;
    const Col signs[5] = {K(0.14, 0.22, 0.16), K(0.48, 0.12, 0.10), K(0.13, 0.14, 0.20), K(0.62, 0.52, 0.30), K(0.18, 0.16, 0.14)};
    for (int i = 0; i < nb; i++) {
        const double a = k0 + kw * i, b = a + kw; const Col sg = signs[(i + seed) % 5];
        shopfront(mb, w, a, b, 3.0, 3.6, H_SHOP, H_TC, sg, hash2(seed * 13 + i, 5), i == nb - 1);
        shop_name(mb, w, a + 0.1, b - 0.1, 3.7, H_SHOP - 0.12, names ? names[i] : nullptr, sg, (i + seed) % 3 == 1, (i + seed) % 2 ? K(0.20, 0.32, 0.22) : K(0.46, 0.16, 0.12));
    }
    if (qa) rect(mb, w, s0, k0, FY, H_SHOP, 0, H_BRICK);
    if (qb) rect(mb, w, k1, s1, FY, H_SHOP, 0, H_BRICK);
    block(mb, w, qa ? s0 : k0, qb ? s1 : k1, H_SHOP, H_SHOP + 0.35, 0, 0.12, scale(H_TC, 1.03));
    Hole hs[40]; int nh = 0;
    for (int i = 0; i < nb && nh < 38; i++) {
        const double c = s0 + bw * (i + 0.5);
        hs[nh++] = Hole{c - 0.75, c + 0.75, 5.5, 7.7}; hs[nh++] = Hole{c - 0.75, c + 0.75, 8.9, 11.0};
    }
    holed(mb, w, s0, s1, H_SHOP + 0.35, H_WALL, hs, nh, H_BRICK);
    for (int i = 0; i < nh; i++) h_window(mb, w, hs[i], seed * 31 + i, hs[i].y0 < 6 ? ((i / 2 + seed) % 3 == 0 ? 1 : 2) : 0);
    if (qa) h_quoins(mb, w, s0, 1, H_SHOP + 0.35, H_WALL, 0);
    if (qb) h_quoins(mb, w, s1, -1, H_SHOP + 0.35, H_WALL, 0);
}
// a plain wall of common brick with a window to each bay on the two upper storeys (the backs and the sides)
void h_plain(MeshBuilder& mb, const Wall& w, double s0, double s1, double top, int nb, Col brick, int seed, bool ground) {
    Hole hs[40]; int nh = 0; const double bw = (s1 - s0) / m_max(1.0, (double)nb);
    for (int i = 0; i < nb && nh < 36; i++) {
        const double c = s0 + bw * (i + 0.5);
        hs[nh++] = Hole{c - 0.6, c + 0.6, 5.6, 7.5}; hs[nh++] = Hole{c - 0.6, c + 0.6, 9.0, 10.9};
        if (ground && i % 2 == 0) hs[nh++] = Hole{c - 0.55, c + 0.55, 0.0, 2.3};
    }
    holed(mb, w, s0, s1, FY, top, hs, nh, brick);
    for (int i = 0; i < nh; i++) {
        if (hs[i].y0 < 1) window(mb, w, hs[i], 0.15, 1, 1, K(0.22, 0.19, 0.16), brick, IRON, 0.04);
        else window(mb, w, hs[i], 0.15, 1, 2, pane(GLASS, 0.35, 1.0, hash2(seed, i)), brick, K(0.7, 0.68, 0.62), 0.04);
    }
    if (CLOSE) block(mb, w, s0, s1, top - 0.25, top, 0, 0.08, scale(brick, 1.12));
}
// the front block: the wings on Howard Street, the corner on Marshfield Avenue, the end and the cut corner by the embankment,
// the backs, the roofs
void h_block(MeshBuilder& mb) {
    // the west wing's front and the east wing's, the east wing round the corner onto Marshfield Avenue
    const Wall ww = wall(HW, HF, HT0, HF), we = wall(HT3, HF, HE, HF), wm = wall(HE, HF, HE, HR);
    // the shops' names: a bakery, a hosiery shop and a food shop on the east wing as the photograph of the 1940s from the 'L' shows
    // them; the rest ASSUMED
    const char* wn[8] = {"CLEANERS", "SHOES", "DRUGS", "LUNCH", "JEWELER", "RECORDS", "CANDIES", "FLORIST"};
    const char* en[8] = {"BAKERY", "HOSIERY", "FOOD SHOP", "BEAUTY SHOP", "HARDWARE", "RADIO", "TAILOR", "DELICATESSEN"};
    h_wing(mb, ww, 0, ww.len, 8, 1, true, false, wn);
    h_wing(mb, we, 0, we.len, 8, 2, false, true, en);
    {                                                                   // Marshfield Avenue: a shop at the corner, the flats' windows over the rest
        const double L = wm.len, bw = L / 5;
        rect(mb, wm, 0, 0.6, FY, H_SHOP, 0, H_BRICK);
        shopfront(mb, wm, 0.6, bw, 3.0, 3.6, H_SHOP, H_TC, K(0.48, 0.12, 0.10), 0.71);
        shop_name(mb, wm, 0.7, bw - 0.1, 3.7, H_SHOP - 0.12, "SODA", K(0.48, 0.12, 0.10), false, K(0, 0, 0));
        Hole hs[16]; int nh = 0;
        hs[nh++] = Hole{bw + 1.2, bw + 2.4, 0, 2.6};                    // the flats' entrance
        holed(mb, wm, bw, L, FY, H_SHOP, hs, nh, H_BRICK);
        window(mb, wm, hs[0], 0.3, 2, 1, K(0.26, 0.22, 0.18), H_BRICK, BRONZE, 0.05);
        block(mb, wm, 0, L, H_SHOP, H_SHOP + 0.35, 0, 0.12, scale(H_TC, 1.03));
        nh = 0;
        for (int i = 0; i < 5; i++) { const double c = bw * (i + 0.5); hs[nh++] = Hole{c - 0.7, c + 0.7, 5.5, 7.7}; hs[nh++] = Hole{c - 0.7, c + 0.7, 8.9, 11.0}; }
        holed(mb, wm, 0, L, H_SHOP + 0.35, H_WALL, hs, nh, H_BRICK);
        for (int i = 0; i < nh; i++) h_window(mb, wm, hs[i], 77 + i, hs[i].y0 < 6 ? (i == 4 ? 1 : 2) : 0);
        h_quoins(mb, wm, 0, 1, H_SHOP + 0.35, H_WALL, 0);
    }
    // the cornice along the fronts (round the corner onto Marshfield) and the end by the embankment
    { const P2 p[3] = {{HT3 + 0.03, HF}, {HE, HF}, {HE, HR - 0.03}}; h_cornice(mb, p, 3, true); }
    { const P2 p[3] = {{HW, HCV}, {HW, HF}, {HT0 - 0.03, HF}}; h_cornice(mb, p, 3, true); }
    // the end by the embankment and the cut corner: brick, a window to each storey; the back of the west wing, seen from the 'L'
    {
        const Wall a = wall(HW, HCV, HW, HF);                           // faces west
        h_plain(mb, a, 0, a.len, H_WALL, 2, H_BRICK, 11, false);
        const Wall b = wall(HCW, HR, HW, HCV);                          // the cut corner, faces south-west
        h_plain(mb, b, 0, b.len, H_PAR, 3, H_COMMON, 12, true);
        const Wall r = wall(HT0, HR, HCW, HR);                          // the west wing's back, faces south
        h_plain(mb, r, 0, r.len, H_PAR, 6, H_COMMON, 13, true);
        const double pf[3] = {4.6, 8.2, 11.8};
        back_porch(mb, r, 2.0, 4.2, 2.6, pf, 3); back_porch(mb, r, r.len - 6.2, 4.2, 2.6, pf, 3);
        if (CLOSE) fire_escape(mb, r, r.len * 0.5, 9.0, 3, IRON);
        const Wall q = wall(HE, HR, HT3, HR);                           // the east wing's back, behind the auditorium
        rect(mb, q, 0, q.len, FY, H_PAR, 0, H_COMMON);
    }
    // the roofs: the wings', and the lobby block's behind the theatre's front
    const P2 rw[5] = {{HW, HF}, {HT0, HF}, {HT0, HR}, {HCW, HR}, {HW, HCV}};
    lid(mb, rw, 5, H_ROOF, TAR);
    const P2 re[4] = {{HT3, HF}, {HE, HF}, {HE, HR}, {HT3, HR}};
    lid(mb, re, 4, H_ROOF, TAR);
    const P2 rp[4] = {{HT0, HPF}, {HT3, HPF}, {HT3, HPR}, {HT0, HPR}};
    lid(mb, rp, 4, H_ROOF + 0.05, scale(TAR, 1.05));
    // the lobby block's sides and back behind the wings (common brick), its parapet
    {
        const Wall a = wall(HT3, HR, HT3, HPR), b = wall(HT3, HPR, HT0, HPR), c = wall(HT0, HPR, HT0, HR);
        rect(mb, a, 0, a.len, FY, H_ROOF + 0.5, 0, H_COMMON); rect(mb, c, 0, c.len, FY, H_ROOF + 0.5, 0, H_COMMON);
        holed(mb, b, 0, b.len, FY, H_ROOF + 0.5, nullptr, 0, H_COMMON);
        if (CLOSE) { const Hole h{b.len / 2 - 1.0, b.len / 2 + 1.0, 0, 2.6}; window(mb, b, h, 0.15, 2, 1, K(0.26, 0.22, 0.18), H_COMMON, IRON, 0.05); }
    }
    if (!CLOSE) return;
    // chimneys and roof hatches on the wings' roofs
    for (int i = 0; i < 4; i++) {
        const double u = i < 2 ? HW + 8 + i * 12 : HT3 + 6 + (i - 2) * 14;
        box(mb, u - 0.5, u + 0.5, HR - 3.0, HR - 2.2, H_ROOF, H_ROOF + 1.6, K(0.45, 0.30, 0.25), K(0.2, 0.2, 0.2)); if (i == 2) smoke_from(P(u, HR - 2.6, H_ROOF + 1.6), 0.38, SMOKE_BOILER);      // (the flats': their hot water in summer too)
        box(mb, u + 2.0, u + 3.0, HF + 6.0, HF + 7.0, H_ROOF, H_ROOF + 0.6, K(0.40, 0.40, 0.38), K(0.30, 0.30, 0.30));
    }
}
// the theatre's front between the wings: two towers of brick with white quoins, their lanterns; between them the great arch, its
// band of white terra cotta, the tympanum of brick with its triple window and the eagle over it, the crest over the arch with
// HOWARD THEATRE round its band; the entrance under the marquee
void h_front(MeshBuilder& mb) {
    // the towers' faces, a little proud of the wings
    for (int e = 0; e < 2; e++) {
        const double a = e ? HT2 : HT0, b = e ? HT3 : HT1;
        const Wall w = wall(a, HTF, b, HTF); const double L = w.len, c = L / 2;
        Hole hs[4]; int nh = 0;
        hs[nh++] = Hole{c - 0.8, c + 0.8, 0.4, 3.8};                     // a shop window at the foot
        hs[nh++] = Hole{c - 0.5, c + 0.5, 5.7, 7.6}; hs[nh++] = Hole{c - 0.5, c + 0.5, 9.0, 10.8};
        holed(mb, w, 0, L, FY, H_TOWER, hs, nh, H_BRICK);
        window(mb, w, hs[0], 0.25, 1, 1, shop_glass(0.37 + e * 0.2), H_TC, BRONZE, 0.05);
        for (int k = 1; k < nh; k++) h_window(mb, w, hs[k], 140 + e * 7 + k, 0);
        // the sides where the tower stands proud of the wing and of the arch, and up its shaft over the roofs
        const Wall so = e ? wall(b, HTF, b, HF) : wall(a, HF, a, HTF);                     // the outer side: west of the west tower, east of the east
        rect(mb, so, 0, so.len, FY, H_ROOF, 0, H_BRICK);
        const Wall si = e ? wall(a, HPF, a, HTF) : wall(b, HTF, b, HPF);                   // the inner side, by the arch
        rect(mb, si, 0, si.len, FY, H_ROOF, 0, H_BRICK);
        const double vb = HTF + 3.4;                                                         // the shaft over the roofs, 3.4 m deep
        const Wall s1 = wall(a, vb, a, HTF), s2 = wall(b, HTF, b, vb), s3 = wall(b, vb, a, vb);
        rect(mb, s1, 0, s1.len, H_ROOF, H_TOWER, 0, H_BRICK); rect(mb, s2, 0, s2.len, H_ROOF, H_TOWER, 0, H_BRICK);
        rect(mb, s3, 0, s3.len, H_ROOF, H_TOWER, 0, H_BRICK);
        face(mb, P(a, HTF, H_TOWER), P(b, HTF, H_TOWER), P(b, vb, H_TOWER), P(a, vb, H_TOWER), TAR, UP);
        if (!CLOSE) continue;
        h_quoins(mb, w, 0, 1, H_SHOP, H_TOWER - 0.6, 0); h_quoins(mb, w, L, -1, H_SHOP, H_TOWER - 0.6, 0);
        block(mb, w, -0.05, L + 0.05, H_SHOP, H_SHOP + 0.35, 0, 0.12, scale(H_TC, 1.03));
        // the diamond of white dots under the cartouche, the cartouche (a lion's head in a shield), the tower's cornice
        for (int k = 0; k < 5; k++) { const double ds = (k == 0 || k == 4) ? 0 : (k == 2 ? 0 : (k == 1 ? -0.32 : 0.32)), dy = k == 0 ? 0.42 : k == 4 ? -0.42 : 0; boss(mb, w, c + ds, 11.9 + dy, 0.08, 0.0, H_TC); }
        relief(mb, w, c, 13.55, 0.55, 0.62, H_TC, 0.0);
        const P2 cp[2] = {{a, HTF}, {b, HTF}};
        const double py[6] = {H_TOWER - 0.45, H_TOWER - 0.45, H_TOWER - 0.3, H_TOWER - 0.1, H_TOWER, H_TOWER}, pd[6] = {0, 0.1, 0.18, 0.38, 0.38, 0};
        moulding(mb, cp, 2, py, pd, 6, H_TC);
    }
    // the arch's face: the entrance under the marquee, the jambs, the spandrels to the band, the crest over it
    const Wall w = wall(HT1, HPF, HT2, HPF); const double L = w.len, sc = L / 2, r = H_ARCH_R, ys = H_SPRING;
    const double yb = ys + r;                                                    // the arch's crown (inside)
    {
        Hole hs[1] = {{0.7, L - 0.7, 0, 3.9}};
        holed(mb, w, 0, L, FY, H_SHOP, hs, 1, H_TC);
        window(mb, w, hs[0], 1.4, 8, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.42), H_TC, BRONZE, 0.07);
        ceiling_bulbs(mb, w, 0.7, L - 0.7, 3.9, -1.4, 0.0, 0.45);
        const Hole jh[1] = {{sc - r, sc + r, H_SHOP, ys + 0.001}};
        holed(mb, w, 0, L, H_SHOP, ys, jh, 1, H_BRICK);
        arch_spandrels(mb, w, sc, r, ys, 0, L, yb, 0, H_BRICK, CLOSE ? 16 : 6);
        if (CLOSE) {                                                             // the box office in the middle of the doors
            block(mb, w, sc - 0.75, sc + 0.75, 0, 2.6, -1.4, -0.6, BRONZE, false);
            rect(mb, w, sc - 0.55, sc + 0.55, 1.2, 2.2, -0.59, pane(K(0.22, 0.18, 0.12), 0.0, 0.0, 0.3));
            for (int k = 0; k < 2; k++) {                                        // poster frames either side of the doors
                const double s = k ? L - 0.35 : 0.35;
                rect(mb, w, s - 0.3, s + 0.3, 0.8, 3.2, 0.03, BRONZE); rect(mb, w, s - 0.24, s + 0.24, 0.86, 3.14, 0.04, rgb(0.72, 0.62, 0.48, 0.1));
            }
        }
    }
    // the tympanum, set in: brick, the triple window with its columns, the eagle over it; the reveals round it
    {
        const double in = 0.5, d = -in;
        const double ws0 = sc - 1.75, ws1 = sc + 1.75, wy0 = 7.2, wy1 = 10.3;
        if (CLOSE) {
            const Hole th[1] = {{ws0, ws1, wy0, ys + 0.001}};
            holed(mb, w, sc - r, sc + r, H_SHOP, ys, th, 1, H_BRICK, d);
            const double hw = m_sqrt(r * r - (wy1 - ys) * (wy1 - ys));            // the chord at the window's head
            rect(mb, w, sc - hw, ws0, ys, wy1, d, H_BRICK); rect(mb, w, ws1, sc + hw, ys, wy1, d, H_BRICK);
            tri(mb, w.W(sc - r, ys, d), w.W(sc - hw, ys, d), w.W(sc - hw, wy1, d), H_BRICK, w.n);       // the slivers by the arch
            tri(mb, w.W(sc + hw, ys, d), w.W(sc + r, ys, d), w.W(sc + hw, wy1, d), H_BRICK, w.n);
            // the curved field over the chord: a fan from the window's head over the arch
            const int n = 14; double s_[20], y_[20]; int k = 0;
            s_[k] = sc; y_[k] = wy1; k++;
            const double hi = asin_n((wy1 - ys) / r), lo = PI - hi;
            for (int i = 0; i <= n; i++) { const double a = lo - (lo - hi) * i / n; s_[k] = sc + r * m_cos(a); y_[k] = ys + r * m_sin(a); k++; }
            fan(mb, w, s_, y_, k, d, H_BRICK);
            // the window: three lights between columns, a sill and a cornice over it, the eagle on top
            const Hole wh{ws0, ws1, wy0, wy1};
            const Wall wi = Wall{w.o + w.n * d, w.t, w.n, w.len};
            window(mb, wi, wh, 0.25, 3, 1, pane(GLASS, 0.15, 0.6, 0.61), H_BRICK, K(0.86, 0.84, 0.78), 0.05);
            for (int k2 = 0; k2 < 4; k2++) { const double x = ws0 + (ws1 - ws0) * k2 / 3; block(mb, wi, x - 0.12, x + 0.12, wy0, wy1 - 0.02, 0, 0.18, H_TC, false); }
            block(mb, wi, ws0 - 0.3, ws1 + 0.3, wy0 - 0.3, wy0, 0, 0.25, scale(H_TC, 1.03));
            block(mb, wi, ws0 - 0.35, ws1 + 0.35, wy1, wy1 + 0.3, 0, 0.28, scale(H_TC, 1.04));
            const double X[] = {0.0, 0.9, 1.05, 0.7, 0.5, 0.3, 0.0}, Y[] = {0.0, 0.25, 0.75, 0.9, 1.25, 1.5, 1.4};
            double es[20], ey[20]; int m = 0; es[m] = sc; ey[m] = wy1 + 0.6; m++;
            for (int i = 0; i < 7; i++) { es[m] = sc + X[i]; ey[m] = wy1 + 0.3 + Y[i]; m++; }
            for (int i = 5; i >= 0; i--) { es[m] = sc - X[i]; ey[m] = wy1 + 0.3 + Y[i]; m++; }
            plaque(mb, wi, es, ey, m, 0.0, 0.3, H_TC);
            // the reveals: the jambs and the arch's soffit
            face(mb, w.W(sc - r, H_SHOP, 0), w.W(sc - r, ys, 0), w.W(sc - r, ys, d), w.W(sc - r, H_SHOP, d), scale(H_BRICK, 0.8), w.t);
            face(mb, w.W(sc + r, H_SHOP, 0), w.W(sc + r, ys, 0), w.W(sc + r, ys, d), w.W(sc + r, H_SHOP, d), scale(H_BRICK, 0.8), w.t * -1.0);
            double s2[40], y2[40]; arch_pts(sc, r, ys, 16, s2, y2);
            for (int i = 0; i < 16; i++) {
                const double am = PI * (1 - (i + 0.5) / 16);
                face(mb, w.W(s2[i], y2[i], 0), w.W(s2[i + 1], y2[i + 1], 0), w.W(s2[i + 1], y2[i + 1], d), w.W(s2[i], y2[i], d), scale(H_BRICK, 0.66), w.t * -m_cos(am) + UP * -m_sin(am));
            }
            face(mb, w.W(sc - r, H_SHOP, 0), w.W(sc + r, H_SHOP, 0), w.W(sc + r, H_SHOP, d), w.W(sc - r, H_SHOP, d), scale(H_TC, 0.9), UP);
        } else {
            double s_[20], y_[20]; arch_pts(sc, r, ys, 6, s_, y_);
            rect(mb, w, sc - r, sc + r, H_SHOP, ys, 0.02, scale(H_BRICK, 0.8));
            for (int i = 0; i < 6; i++) tri(mb, w.W(sc, ys, 0.02), w.W(s_[i], y_[i], 0.02), w.W(s_[i + 1], y_[i + 1], 0.02), scale(H_BRICK, 0.8), w.n);
            rect(mb, w, sc - 1.75, sc + 1.75, 7.2, 10.3, 0.04, pane(GLASS, 0.15, 0.6, 0.61));
        }
    }
    // the crest over the arch: the wall up to a segment of a circle, its back, its top, a finial
    {
        const double R = H_CREST_R; const int ns = CLOSE ? 18 : 6;
        auto top = [&](double s) { const double ds = s - sc; return ys + m_sqrt(m_max(0.0, R * R - ds * ds)); };
        for (int k = 0; k < ns; k++) {
            const double sa = L * k / ns, sb = L * (k + 1) / ns, ta = top(sa), tb = top(sb);
            face(mb, w.W(sa, yb, 0), w.W(sb, yb, 0), w.W(sb, tb, 0), w.W(sa, ta, 0), H_BRICK, w.n);
            if (!CLOSE) continue;
            face(mb, w.W(sa, H_ROOF, -0.6), w.W(sb, H_ROOF, -0.6), w.W(sb, tb, -0.6), w.W(sa, ta, -0.6), scale(H_BRICK, 0.85), w.n * -1.0);
            face(mb, w.W(sa, ta, 0.14), w.W(sb, tb, 0.14), w.W(sb, tb, -0.6), w.W(sa, ta, -0.6), scale(H_TC, 1.05), UP + w.t * (ta - tb));
        }
        if (CLOSE) {
            // the bands: the latticed band round the arch, down its jambs; the band with the name; the coping along the crest
            arch_band(mb, w, sc, ys, r, r + 0.65, 0.07, H_TC, 16);
            rect(mb, w, sc - r - 0.65, sc - r, H_SHOP + 0.35, ys, 0.07, H_TC); rect(mb, w, sc + r, sc + r + 0.65, H_SHOP + 0.35, ys, 0.07, H_TC);
            for (int i = 0; i < 16; i++) {                                         // the lattice: small dark lozenges in the band
                const double a = PI * (i + 0.5) / 16, rr = r + 0.325;
                lozenge(mb, w, sc + rr * m_cos(a), ys + rr * m_sin(a), 0.14, 0.2, 0.09, H_TCD);
            }
            for (double y = H_SHOP + 0.7; y < ys - 0.1; y += 0.55) for (int e = -1; e <= 1; e += 2) lozenge(mb, w, sc + e * (r + 0.325), y, 0.14, 0.2, 0.09, H_TCD);
            const double r0 = 5.55, r1 = 6.4, a0 = acos_n((sc - 0.05) / r1) + 0.01;
            arch_band(mb, w, sc, ys, r0, r1, 0.07, H_TC, 14, a0, PI - a0);
            arc_letters(mb, w, sc, ys, (r0 + r1) / 2, PI / 2, "HOWARD THEATRE", 0.52, 0.08, 1.5, H_TCD, 0.1);
            const double c0 = acos_n((sc - 0.05) / (R + 0.14));
            arch_band(mb, w, sc, ys, R - 0.22, R + 0.0, 0.14, scale(H_TC, 1.04), 18, c0, PI - c0);
            finial(mb, w.W(sc, ys + R - 0.05, -0.3), 0.27, 1.3, H_TC);
            boss(mb, w, sc, ys + R - 0.6, 0.18, 0.1, H_TC);
        }
    }
}
// the domed lanterns on the towers (white terra cotta, their ribs outlined in bulbs after dark as in December 1929: ASSUMED in 1950)
void h_domes(MeshBuilder& mb) {
    for (int e = 0; e < 2; e++) {
        const double u = e ? (HT2 + HT3) / 2 : (HT0 + HT1) / 2, v = HTF + 1.7;
        const int seg = CLOSE ? 20 : 8;
        box(mb, u - 1.8, u + 1.8, v - 1.8, v + 1.8, H_TOWER, H_TOWER + 0.4, H_TC, scale(H_TC, 1.05));
        const double dr[2] = {1.75, 1.75}, dy[2] = {H_TOWER + 0.4, H_TOWER + 2.8};
        lathe(mb, u, v, dr, dy, 2, 8, H_DOME, 0.5);
        const double cr[4] = {1.75, 2.0, 2.0, 1.85}, cy[4] = {H_TOWER + 2.8, H_TOWER + 2.95, H_TOWER + 3.1, H_TOWER + 3.15};
        lathe(mb, u, v, cr, cy, 4, 8, scale(H_DOME, 1.03), 0.5);
        const double mr[7] = {1.85, 1.8, 1.65, 1.38, 1.02, 0.62, 0.45}, my[7] = {H_TOWER + 3.15, H_TOWER + 3.55, H_TOWER + 4.0, H_TOWER + 4.4, H_TOWER + 4.75, H_TOWER + 4.98, H_TOWER + 5.02};
        lathe(mb, u, v, mr, my, 7, seg, H_DOME);
        const double lr[5] = {0.42, 0.42, 0.55, 0.3, 0.0}, ly[5] = {H_TOWER + 5.02, H_TOWER + 5.75, H_TOWER + 5.85, H_TOWER + 6.15, H_TOWER + 6.5};
        lathe(mb, u, v, lr, ly, 5, 8, scale(H_DOME, 0.97), 0.5);
        if (!CLOSE) continue;
        finial(mb, P(u, v, H_TOWER + 6.45), 0.08, 0.8, H_TC);
        // the drum's arched openings, dark, one to each face
        for (int k = 0; k < 8; k++) {
            const double a0 = 2 * PI * (k + 0.5) / 8, a1 = 2 * PI * (k + 1.5) / 8;
            const V3 p0 = P(u + 1.77 * m_cos(a0), v + 1.77 * m_sin(a0), 0), p1 = P(u + 1.77 * m_cos(a1), v + 1.77 * m_sin(a1), 0);
            const Wall f = Wall{p0, normalize(p1 - p0), H(m_cos((a0 + a1) / 2), m_sin((a0 + a1) / 2)), length(p1 - p0)};
            const double c = f.len / 2, hw = 0.38, y0 = H_TOWER + 0.75, ysp = H_TOWER + 2.15;
            rect(mb, f, c - hw, c + hw, y0, ysp, 0.0, K(0.14, 0.13, 0.12));
            double s_[10], y_[10]; arch_pts(c, hw, ysp, 6, s_, y_);
            for (int i = 0; i < 6; i++) tri(mb, f.W(c, ysp, 0.0), f.W(s_[i], y_[i], 0.0), f.W(s_[i + 1], y_[i + 1], 0.0), K(0.14, 0.13, 0.12), f.n);
            bulbs(mb, f, 0.1, H_TOWER + 2.9, f.len - 0.1, H_TOWER + 2.9, 0.35, 0.05, 0.27, BULB);
        }
        for (int k = 0; k < 8; k++) {                                        // the ribs' bulbs, up the dome's profile
            const double a = 2 * PI * k / 8;
            for (int j = 0; j < 6; j++) {
                const double rr = (mr[j] + mr[j + 1]) / 2, yy = (my[j] + my[j + 1]) / 2;
                const V3 out = normalize(H(m_cos(a), m_sin(a)) * (my[j + 1] - my[j]) + UP * (mr[j] - mr[j + 1]));
                bulb_at(mb, P(u + rr * m_cos(a), v + rr * m_sin(a), yy) + out * 0.06, out, 0.06);
            }
        }
    }
}
// the vertical sign of the 1940s and 1950s (the photographs from the 'L' of the 1940s and the mid 1950s, and of 1962): HOWARD a
// letter over another on a dark blade standing out from the front at the arch's west side, the letters in bulbs, its edges too
void h_vsign(MeshBuilder& mb) {
    const double u0 = HT1 + 0.17, u1 = HT1 + 0.73, v0 = HPF - 0.1, v1 = HPF - 2.25, y0 = 6.7, y1 = 20.9;      // (its crown ends at the kerb)
    if (!CLOSE) { box(mb, u0, u1, v1, v0, y0, y1, rgb(0.80, 0.72, 0.55, 0.0), H_SIGN); return; }
    const Wall fw = wall(u0, v0, u0, v1), fe = wall(u1, v1, u1, v0), ff = wall(u0, v1, u1, v1);      // west face, east face, the front edge
    rect(mb, fw, 0, fw.len, y0, y1, 0, H_SIGN); rect(mb, fe, 0, fe.len, y0, y1, 0, H_SIGN); rect(mb, ff, 0, ff.len, y0, y1, 0, scale(H_SIGN, 1.3));
    face(mb, P(u0, v1, y1), P(u1, v1, y1), P(u1, v0, y1), P(u0, v0, y1), scale(H_SIGN, 1.2), UP);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v0, y0), P(u0, v0, y0), scale(H_SIGN, 0.7), UP * -1.0);
    const char* name[6] = {"H", "O", "W", "A", "R", "D"};
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? fe : fw; const double L = f.len;
        for (int i = 0; i < 6; i++) letters(mb, f, L / 2, y1 - 1.25 - i * 2.35, name[i], 1.75, 0.27, 1.5, BULB, 0.04);
        // the white rim and its bulbs, and the lattice's lozenges between the letters
        rect(mb, f, 0.05, 0.17, y0 + 0.1, y1 - 0.1, 0.02, H_TC); rect(mb, f, L - 0.17, L - 0.05, y0 + 0.1, y1 - 0.1, 0.02, H_TC);
        rect(mb, f, 0.17, L - 0.17, y0 + 0.1, y0 + 0.22, 0.02, H_TC); rect(mb, f, 0.17, L - 0.17, y1 - 0.22, y1 - 0.1, 0.02, H_TC);
        bulbs(mb, f, 0.11, y0 + 0.3, 0.11, y1 - 0.3, 0.42, 0.045, 0.05, BULB);
        bulbs(mb, f, L - 0.11, y0 + 0.3, L - 0.11, y1 - 0.3, 0.42, 0.045, 0.05, BULB);
        for (int i = 0; i < 5; i++) lozenge(mb, f, L / 2, y1 - 2.43 - i * 2.35, 0.32, 0.18, 0.03, scale(H_TC, 0.9));
    }
    bulbs(mb, ff, ff.len / 2, y0 + 0.3, ff.len / 2, y1 - 0.3, 0.42, 0.05, 0.03, BULB);
    // the crown on top, the brackets back to the front
    box(mb, u0 - 0.12, u1 + 0.12, v1 - 0.12, v0, y1, y1 + 0.35, H_TC, scale(H_TC, 1.04));
    finial(mb, P((u0 + u1) / 2, (v0 + v1) / 2, y1 + 0.35), 0.16, 0.9, H_TC);
    const double um = (u0 + u1) / 2;
    strut(mb, P(um, v1 + 0.3, y1 - 0.5), P(um, HPF + 0.3, 14.3), 0.05, IRON);
    strut(mb, P(um, v1 + 0.3, y0 + 0.6), P(um, HPF, y0 - 0.2), 0.05, IRON);
}
// the marquee (as the photographs of the mid 1950s and 1962 show it; ASSUMED the same in June 1950): a box standing out over the
// pavement, HOWARD in lights on a dark panel in the middle of its face between two boards, boards on its ends, bulbs all round
void h_marquee(MeshBuilder& mb) {
    const Wall w = wall(HT0 + 0.9, HTF, HT3 - 0.9, HTF);
    const Marquee m = marquee(mb, w, 0.25, 0.95, w.len - 0.95, w.len - 0.25, HM_OUT, HM0, HM1, H_MARQ, K(0.88, 0.86, 0.80));
    const double fl = m.front.len, y0 = HM0, y1 = HM1;
    rect(mb, m.front, 0.3, 3.65, y0 + 0.3, y1 - 0.28, 0.02, BOARD); rect(mb, m.front, fl - 3.65, fl - 0.3, y0 + 0.3, y1 - 0.28, 0.02, BOARD);
    rect(mb, m.front, 3.85, fl - 3.85, y0 + 0.25, y1 - 0.22, 0.02, K(0.24, 0.09, 0.07));
    rect(mb, m.end0, 0.2, m.end0.len - 0.2, y0 + 0.3, y1 - 0.28, 0.02, BOARD); rect(mb, m.end1, 0.2, m.end1.len - 0.2, y0 + 0.3, y1 - 0.28, 0.02, BOARD);
    if (!CLOSE) return;
    letters(mb, m.front, fl / 2, (y0 + y1) / 2, "HOWARD", 0.78, 0.14, 1.5, BULB, 0.04);
    bulbs(mb, m.front, 4.0, y0 + 0.36, fl - 4.0, y0 + 0.36, 0.36, 0.045, 0.03, NEON_RED); bulbs(mb, m.front, 4.0, y1 - 0.33, fl - 4.0, y1 - 0.33, 0.36, 0.045, 0.03, NEON_RED);
    // the boards (front: the bargain matinees of the photographs of the mid 1950s; ends: ASSUMED)
    letters(mb, m.front, fl - 1.98, y1 - 0.72, "BARGAIN", 0.36, 0.065, 1.4, INK, 0.035);
    letters(mb, m.front, fl - 1.98, y0 + 0.72, "MATINEES", 0.34, 0.065, 1.4, INK, 0.035);
    letters(mb, m.front, 1.98, y1 - 0.72, "DAILY TO 6", 0.32, 0.06, 1.4, INK, 0.035);
    letters(mb, m.front, 1.98, y0 + 0.72, "SAT. TO 5", 0.32, 0.06, 1.4, INK, 0.035);
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? m.end1 : m.end0;
        letters(mb, f, f.len / 2, y1 - 0.72, "AIR", 0.38, 0.07, 1.4, INK, 0.035);
        letters(mb, f, f.len / 2, y0 + 0.72, "COOLED", 0.36, 0.07, 1.4, INK, 0.035);
    }
    for (int e = 0; e < 2; e++) { const double s = e ? w.len - 1.6 : 1.6; strut(mb, w.W(s, y1 - 0.1, HM_OUT - 0.4), w.W(s, y1 + 2.6, 0.05), 0.035, IRON); }
}
// the auditorium and the stage: walls of common brick, the fly tower over the stage, billboards on the wall toward the 'L' (the
// photograph of the 1960s from the tracks: ASSUMED there in 1950), exits and fire escapes on Marshfield's side, the chimney
void h_aud(MeshBuilder& mb) {
    const P2* p = H_AUD_P; const int n = 8;
    for (int i = 0; i < n; i++) {
        const int k = (i + 1) % n;
        const bool fly = i == HA_H || i == HA_C || i == HA_D;             // H to C, C to D, D to G: the fly tower's walls, full height
        const Wall w = wall(p[i].u, p[i].v, p[k].u, p[k].v); const double top = fly ? H_FLY : H_AUD;
        Hole hs[12]; int nh = 0;
        if (i == HA_B) { hs[nh++] = Hole{8.0, 10.2, 0, 2.5}; hs[nh++] = Hole{19.5, 21.7, 0, 2.5}; for (int j = 0; j < 4; j++) hs[nh++] = Hole{4.0 + j * 6.5, 4.9 + j * 6.5, 11.0, 12.4}; }
        if (i == HA_H) { hs[nh++] = Hole{5.5, 9.5, 0, 4.6}; hs[nh++] = Hole{12.0, 13.0, 0, 2.3}; for (int j = 0; j < 3; j++) hs[nh++] = Hole{2.0 + j * 4.5, 3.0 + j * 4.5, 6.0, 7.4}; }
        if (i == HA_C) { for (int j = 0; j < 2; j++) { hs[nh++] = Hole{3.0 + j * 4.0, 4.0 + j * 4.0, 4.0, 5.4}; hs[nh++] = Hole{3.0 + j * 4.0, 4.0 + j * 4.0, 8.0, 9.4}; } }
        if (i == HA_G) { hs[nh++] = Hole{3.0, 5.2, 0, 2.5}; hs[nh++] = Hole{31.0, 33.2, 0, 2.5}; }
        holed(mb, w, 0, w.len, FY, top, hs, nh, H_AUDB);
        for (int j = 0; j < nh; j++) {
            if (hs[j].y0 < 0.5 && hs[j].y1 < 2.6) exit_door(mb, w, (hs[j].s0 + hs[j].s1) / 2, hs[j].s1 - hs[j].s0, H_AUDB);
            else if (hs[j].y0 < 0.5) window(mb, w, hs[j], 0.2, 3, 1, K(0.28, 0.24, 0.20), H_AUDB, IRON, 0.06);
            else window(mb, w, hs[j], 0.15, 1, 2, pane(GLASS, 0.45, 0.8, hash2(91, i * 7 + j)), H_AUDB, K(0.6, 0.58, 0.52), 0.04);
        }
        if (!CLOSE) continue;
        if (i == HA_B) { fire_escape(mb, w, 9.1, 8.2, 3, IRON); fire_escape(mb, w, 20.6, 8.2, 3, IRON); }
        if (i == HA_G) for (int j = 0; j < 3; j++) billboard(mb, w, 6.0 + j * 9.0, 13.5 + j * 9.0, 6.0, 9.4, 3 + j);
        if (fly) {
            const int nl = (int)(w.len / 5.0);
            for (int j = 0; j < nl; j++) { const double x = w.len * (j + 0.5) / nl; rect(mb, w, x - 0.6, x + 0.6, H_FLY - 2.6, H_FLY - 1.3, 0.02, K(0.20, 0.19, 0.18)); for (int q = 1; q < 4; q++) rect(mb, w, x - 0.6, x + 0.6, H_FLY - 2.6 + q * 0.33 - 0.03, H_FLY - 2.6 + q * 0.33, 0.03, scale(H_AUDB, 0.8)); }
            block(mb, w, 0.05, w.len - 0.05, H_AUD - 0.4, H_AUD - 0.15, 0.0, 0.07, scale(H_AUDB, 1.1), false);
        }
        // a band of stone at the sill of the upper windows, pilaster strips
        if (i < 6) block(mb, w, 0, w.len, 0.0, 0.9, 0, 0.06, scale(H_AUDB, 0.85), false);     // (not in the corner behind the lobby block)
        const int np = (int)(w.len / 6.5);
        for (int j = 1; j < np; j++) { const double x = w.len * j / np; bool clear = true; for (int q = 0; q < nh; q++) if (x > hs[q].s0 - 0.6 && x < hs[q].s1 + 0.6) clear = false; if (clear) block(mb, w, x - 0.3, x + 0.3, 0.9, top - 0.6, 0, 0.1, scale(H_AUDB, 0.94), false); }
    }
    // the fly tower's face over the auditorium's roof, the copings, the roofs
    const Wall fn = wall(p[HA_G].u, p[HA_G].v, p[HA_H].u, p[HA_H].v);
    rect(mb, fn, 0, fn.len, H_AUD - 0.4, H_FLY, 0, H_AUDB);
    {
        const double py[4] = {H_AUD - 0.3, H_AUD - 0.3, H_AUD, H_AUD}, pd[4] = {0, 0.1, 0.1, 0};
        const P2 a[6] = {p[HA_G], p[6], p[7], p[0], p[1], p[HA_H]};
        moulding(mb, a, 6, py, pd, 4, scale(H_AUDB, 1.15));
        const double qy[4] = {H_FLY - 0.3, H_FLY - 0.3, H_FLY, H_FLY};
        const P2 c[5] = {p[HA_G], p[HA_H], p[HA_C], p[HA_D], p[HA_G]};
        moulding(mb, c, 5, qy, pd, 4, scale(H_AUDB, 1.15), false);
    }
    const P2 ra[6] = {p[0], p[1], p[2], p[HA_G], p[6], p[7]};
    lid(mb, ra, 6, H_AUD - 0.4, TAR);
    const P2 rf[4] = {p[HA_G], p[HA_H], p[HA_C], p[HA_D]};
    lid(mb, rf, 4, H_FLY - 0.4, scale(TAR, 1.08));
    // the chimney over the boiler room under the stage; ventilators on the auditorium's roof
    box(mb, 33.0, 35.0, 25.5, 27.5, H_FLY - 0.4, H_CHIMNEY, K(0.42, 0.30, 0.25), K(0.10, 0.10, 0.10)); smoke_from(P(34.0, 26.5, H_CHIMNEY), 0.84, SMOKE_BOILER);
    if (!CLOSE) return;
    box(mb, 32.8, 35.2, 25.3, 27.7, H_CHIMNEY - 0.9, H_CHIMNEY - 0.5, K(0.46, 0.33, 0.27), K(0.40, 0.30, 0.25));
    for (int i = 0; i < 3; i++) { const double u = 16.0 + i * 7.0, v = -9.0 + i * 5.0; box(mb, u - 0.8, u + 0.8, v - 0.8, v + 0.8, H_AUD - 0.4, H_AUD + 0.9, K(0.42, 0.42, 0.40), K(0.36, 0.36, 0.34)); }
    box(mb, 24.0, 30.0, -12.0, -8.0, H_AUD - 0.4, H_AUD + 0.5, K(0.55, 0.55, 0.52), K(0.32, 0.35, 0.38));      // a skylight over the foyer
}
void howard(MeshBuilder& mb) {
    h_block(mb);
    h_front(mb);
    h_domes(mb);
    h_vsign(mb);
    h_marquee(mb);
    h_aud(mb);
}
}   // namespace


// ============================================================================================================================
// The Norshore Theatre
// ============================================================================================================================
namespace {
// The plan (u east along Howard Street, v south; metres from the plan's centre): the pavilion at 1749 between the wings on Howard
// Street, the west wing (the Ship's) against the Howard Bowl and the east wing against the North Shore National Bank; the
// auditorium behind the pavilion and the wings, the stage house at its south end (the 1938-39 air photograph, 5 m west as
// registered against today's: the dark roof between the Howard Bowl's light one and the bank's)
const double NW = -46.8, NE = 46.2, NF = -39.55, NR = -21.55;        // the wings' west and east ends, their front and back
const double NP0 = -5.8, NP1 = 9.2, NPF = -40.0;                     // the pavilion: its sides and its face
const double NPW0 = -5.0, NPW1 = -2.4, NPE0 = 5.8, NPE1 = 8.4, NPD = 2.6;   // the piers over its shoulders: west and east, their depth
const double NA0 = -18.7, NA1 = 23.3, NAN = -21.0, NAS = 26.5;       // the auditorium: its west and east walls, north and south
const double NS0 = -16.3, NS1 = 21.8, NSS = 39.5;                    // the stage house: its west and east walls, its back
const double N_SHOP = 5.2, N_WALL = 12.2, N_FRIEZE = 12.9, N_CORN = 13.3, N_ROOF = 13.0, N_CREST = 13.9;
const double N_BODY = 16.0, N_SHOULDER = 16.5, N_PIER = 27.5, N_SILL = 8.2, N_SPRING = 16.0, N_WIN_R = 3.2;
const double N_AUD = 21.3, N_EAVE = 21.0, N_RIDGE = 25.4, N_STAGE = 26.0;
const double NM0 = 4.6, NM1 = 7.1, NM_OUT = 3.5;                      // the marquee
const double NSG0 = -4.35, NSG1 = -3.05, NSG_OUT = 3.0, NSG_Y0 = 8.6, NSG_Y1 = 31.0;     // the vertical sign: its sides, how far out, foot and top
const Col N_TC = K(0.92, 0.90, 0.84), N_TCD = K(0.80, 0.77, 0.69), N_BUFF = K(0.80, 0.73, 0.60), N_COMMON = K(0.50, 0.37, 0.28),
          N_AUDB = K(0.47, 0.34, 0.26), N_ROOFC = K(0.31, 0.30, 0.30), N_SIGN = K(0.24, 0.20, 0.16), N_MARQ = K(0.80, 0.77, 0.70);
// the pavilion's face floodlit after dark (ASSUMED: the bulbs that outlined it in 1926-30 not shown in the photographs of the 1950s)
Col N_TCF() { return flood(N_TC); }

// a window upstairs in the wings: a cream surround, a keystone over the second storey's
void n_window(MeshBuilder& mb, const Wall& w, const Hole& h, int seed, bool key) {
    window(mb, w, h, 0.2, 2, 2, pane(GLASS, 0.25, 1.05, hash2(seed, 5)), N_BUFF, K(0.86, 0.84, 0.78), 0.045);
    if (!CLOSE) return;
    block(mb, w, h.s0 - 0.25, h.s1 + 0.25, h.y0 - 0.2, h.y0 - 0.06, 0, 0.11, scale(N_TC, 1.03));       // the sill, the jambs, the head
    block(mb, w, h.s0 - 0.16, h.s0, h.y0 - 0.06, h.y1, 0, 0.05, N_TC, false); block(mb, w, h.s1, h.s1 + 0.16, h.y0 - 0.06, h.y1, 0, 0.05, N_TC, false);
    block(mb, w, h.s0 - 0.16, h.s1 + 0.16, h.y1, h.y1 + 0.16, 0, 0.05, N_TC, false);
    if (key) block(mb, w, (h.s0 + h.s1) / 2 - 0.17, (h.s0 + h.s1) / 2 + 0.17, h.y1 - 0.04, h.y1 + 0.34, 0.05, 0.14, scale(N_TC, 1.04), false);
}
// the frieze, the cornice and the cresting along a run of the wings' fronts (a path of the plan)
void n_cornice(MeshBuilder& mb, const P2* path, int n) {
    const double py[8] = {N_FRIEZE, N_FRIEZE, N_FRIEZE + 0.1, N_FRIEZE + 0.1, N_CORN - 0.06, N_CORN, N_CORN, N_CORN}, pd[8] = {0, 0.1, 0.14, 0.22, 0.42, 0.42, 0.0, 0.0};
    moulding(mb, path, n, py, pd, 7, N_TC);
    for (int i = 0; i + 1 < n; i++) {
        const Wall w = wall(path[i].u, path[i].v, path[i + 1].u, path[i + 1].v);
        rect(mb, w, 0, w.len, N_WALL, N_FRIEZE, 0, N_TC);
        rect(mb, w, 0, w.len, N_CORN, N_CORN + 0.18, 0, N_TC);                              // the parapet behind the cresting
        if (!CLOSE) continue;
        dentils(mb, w, 0.15, w.len - 0.15, N_FRIEZE - 0.17, N_FRIEZE - 0.02, 0.1, 0.3, scale(N_TC, 1.02));
        for (double s = 0.45; s < w.len - 0.3; s += 0.9) {                                    // the frieze's medallions, the cresting's anthemia
            boss(mb, w, s, (N_WALL + N_FRIEZE) / 2, 0.12, 0.0, N_TCD);
            const double ss[6] = {s, s - 0.2, s - 0.12, s, s + 0.12, s + 0.2}, yy[6] = {N_CORN + 0.18, N_CORN + 0.18, N_CREST - 0.15, N_CREST, N_CREST - 0.15, N_CORN + 0.18};
            fan(mb, w, ss, yy, 6, 0.02, scale(N_TC, 1.02));
        }
    }
}
// a wing's front on Howard Street: shop fronts under a cream band, two storeys of offices and flats with a window to each bay; at
// a free corner (fa, fb) a pier of brick, at the other end (against the pavilion) its blocks stop 3 cm short of the pavilion's side
void n_wing(MeshBuilder& mb, const Wall& w, int nb, int seed, const char* const* signs, bool fa, bool fb) {
    const double L = w.len, bw = L / nb, k0 = fa ? 0.6 : 0.03, k1 = fb ? L - 0.6 : L - 0.03, kw = (k1 - k0) / nb;
    const Col sc[6] = {K(0.15, 0.22, 0.17), K(0.50, 0.13, 0.10), K(0.14, 0.15, 0.22), K(0.64, 0.54, 0.32), K(0.20, 0.17, 0.15), K(0.12, 0.30, 0.34)};
    for (int i = 0; i < nb; i++) {
        const double a = k0 + kw * i, b = a + kw; const Col sg = sc[(i + seed) % 6];
        shopfront(mb, w, a, b, 3.4, 4.2, N_SHOP, N_TC, sg, hash2(seed * 17 + i, 9), i == nb - 1);
        shop_name(mb, w, a + 0.1, b - 0.1, 4.3, N_SHOP - 0.12, signs ? signs[i] : nullptr, sg, (i + seed) % 3 == 2, (i + seed) % 2 ? K(0.18, 0.30, 0.24) : K(0.50, 0.18, 0.12));
    }
    if (fa) rect(mb, w, 0, k0, FY, N_SHOP, 0, N_BUFF);
    if (fb) rect(mb, w, k1, L, FY, N_SHOP, 0, N_BUFF);
    block(mb, w, fa ? 0 : k0, fb ? L : k1, N_SHOP, N_SHOP + 0.35, 0, 0.12, scale(N_TC, 1.03));
    Hole hs[48]; int nh = 0;
    for (int i = 0; i < nb && nh < 46; i++) { const double c = bw * (i + 0.5); hs[nh++] = Hole{c - 0.72, c + 0.72, 6.1, 8.3}; hs[nh++] = Hole{c - 0.72, c + 0.72, 9.4, 11.5}; }
    holed(mb, w, 0, L, N_SHOP + 0.35, N_WALL, hs, nh, N_BUFF);
    for (int i = 0; i < nh; i++) n_window(mb, w, hs[i], seed * 37 + i, hs[i].y0 < 7);
    for (int i = 0; i <= nb; i++) {                                                        // pilaster strips between the bays upstairs
        if ((i == 0 && !fa) || (i == nb && !fb)) continue;                                  // (none against the pavilion's side)
        const double x = bw * i, a = i == 0 ? x : x - 0.22, b = i == nb ? x : x + 0.22;
        block(mb, w, a, b, N_SHOP + 0.35, N_WALL, 0, 0.07, scale(N_TC, 0.98), false);
    }
}
// a plain wall of common brick (a wing's back or end, the auditorium's and the stage's sides): its windows, a coping
void n_plain(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double top, const Hole* hs, int nh, Col brick, int seed) {
    holed(mb, w, s0, s1, y0, top, hs, nh, brick);
    for (int j = 0; j < nh; j++) {
        if (hs[j].y0 < 0.5 && hs[j].y1 < 2.7) exit_door(mb, w, (hs[j].s0 + hs[j].s1) / 2, hs[j].s1 - hs[j].s0, brick);
        else if (hs[j].y0 < 0.5) window(mb, w, hs[j], 0.25, 3, 1, K(0.28, 0.24, 0.20), brick, IRON, 0.06);
        else window(mb, w, hs[j], 0.15, 1, 2, pane(GLASS, 0.35, 1.0, hash2(seed, j)), brick, K(0.7, 0.68, 0.62), 0.04);
    }
    if (CLOSE) block(mb, w, s0, s1, top - 0.25, top, 0, 0.08, scale(brick, 1.12));
}
// the wings: their fronts, the ends, the backs, the roofs
void n_wings(MeshBuilder& mb) {
    const Wall ww = wall(NW, NF, NP0, NF), we = wall(NP1, NF, NE, NF);
    // the shop signs of the photograph of about 1950: the Ship Restaurant at the west wing's west end, a liquor store by the theatre
    // (the rest ASSUMED)
    const char* wsign[12] = {"SHIP", "RESTAURANT", "COCKTAILS", "CIGARS", "SHOES", "GIFTS", "DRUGS", "CAMERAS", "BOOKS", "CANDY", "FLOWERS", "LIQUORS"};
    const char* esign[11] = {"RECORDS", "LUNCH", "HATS", "DRESSES", "JEWELRY", "OPTICIAN", "BAKERY", "TOYS", "CLEANERS", "SHOES", "MUSIC"};
    n_wing(mb, ww, 12, 1, wsign, true, false);
    n_wing(mb, we, 11, 2, esign, false, true);
    { const P2 p[2] = {{NW, NF}, {NP0 - 0.03, NF}}; n_cornice(mb, p, 2); }
    { const P2 p[2] = {{NP1 + 0.03, NF}, {NE, NF}}; n_cornice(mb, p, 2); }
    // the west wing's end over the Howard Bowl's front (a party wall of brown common brick, the photograph of about 1950), the east
    // wing's end by the bank, the backs (their middle hidden behind the auditorium)
    {
        const Wall a = wall(NW, NR, NW, NF);
        n_plain(mb, a, 0, a.len, FY, N_CREST - 0.2, nullptr, 0, N_COMMON, 21);
        const Wall b = wall(NE, NF, NE, NR);
        Hole hb[4]; int nb = 0;
        for (int k = 0; k < 2; k++) { hb[nb++] = Hole{6.0 + k * 6.0, 7.3 + k * 6.0, 6.1, 8.3}; hb[nb++] = Hole{6.0 + k * 6.0, 7.3 + k * 6.0, 9.4, 11.5}; }
        n_plain(mb, b, 0, b.len, FY, N_CREST - 0.2, hb, nb, N_COMMON, 22);
        const Wall rw = wall(NA0 - 0.02, NR, NW, NR), rm0 = wall(NP0, NR, NA0 - 0.02, NR), rm1 = wall(NA1, NR, NP1, NR), re = wall(NE, NR, NA1, NR);
        Hole hw[24]; int nw = 0;
        for (int k = 0; k < 7; k++) { const double c = 2.2 + k * 3.8; hw[nw++] = Hole{c - 0.6, c + 0.6, 6.2, 8.1}; hw[nw++] = Hole{c - 0.6, c + 0.6, 9.5, 11.3}; if (k % 3 == 1) hw[nw++] = Hole{c - 0.55, c + 0.55, 0, 2.4}; }
        n_plain(mb, rw, 0, rw.len, FY, N_ROOF + 0.6, hw, nw, N_COMMON, 23);
        n_plain(mb, re, 0, re.len, FY, N_ROOF + 0.6, hw, m_min(nw, 16), N_COMMON, 24);
        rect(mb, rm0, 0, rm0.len, FY, N_ROOF + 0.6, 0, N_COMMON); rect(mb, rm1, 0, rm1.len, FY, N_ROOF + 0.6, 0, N_COMMON);
        if (CLOSE) { fire_escape(mb, rw, 13.5, 9.5, 3, IRON); fire_escape(mb, re, 9.0, 9.5, 3, IRON); }
    }
    // the roofs: the wings', with their chimneys and hatches
    face(mb, P(NW, NF, N_ROOF), P(NP0, NF, N_ROOF), P(NP0, NR, N_ROOF), P(NW, NR, N_ROOF), TAR, UP);
    face(mb, P(NP1, NF, N_ROOF), P(NE, NF, N_ROOF), P(NE, NR, N_ROOF), P(NP1, NR, N_ROOF), TAR, UP);
    if (!CLOSE) return;
    for (int i = 0; i < 6; i++) {
        const double u = i < 3 ? NW + 6 + i * 12 : NP1 + 6 + (i - 3) * 12;
        box(mb, u - 0.5, u + 0.5, NR - 2.6, NR - 1.8, N_ROOF, N_ROOF + 1.7, K(0.50, 0.38, 0.30), K(0.2, 0.2, 0.2)); if (i % 3 == 1) smoke_from(P(u, NR - 2.2, N_ROOF + 1.7), 0.38, i == 1 ? SMOKE_BOILER : SMOKE_HOUSE);      // (one heats the flats' water, in summer too)
        box(mb, u + 2.0, u + 3.0, NF + 7.0, NF + 8.0, N_ROOF, N_ROOF + 0.6, K(0.40, 0.40, 0.38), K(0.30, 0.30, 0.30));
    }
}
// the pavilion: white terra cotta, the great arched window over the marquee between its shoulders, BALABAN & KATZ on the band over
// the window's arch, the crest over it; the two piers rising from the shoulders, the west one carrying the vertical sign, the east
// one ending in a little copper-domed cupola (the photographs of 1926, about 1950 and 1960)
void n_pavilion(MeshBuilder& mb) {
    const Col tc = N_TCF();
    const Wall w = wall(NP0, NPF, NP1, NPF); const double L = w.len;      // s from the west side
    const double sc = (NPW1 + NPE0) / 2 - NP0, r = N_WIN_R, ys = N_SPRING; // the window's middle; its radius, springing
    const double z0 = NPW1 - NP0, z1 = NPE0 - NP0;                         // the arch's zone between the piers
    // the face to the shoulders: the doors under the marquee, the window's opening
    {
        Hole hs[2] = {{1.0, L - 1.0, 0, 3.6}, {sc - r, sc + r, N_SILL, ys + 0.001}};
        holed(mb, w, 0, L, FY, N_BODY, hs, 2, tc);
        window(mb, w, hs[0], 1.6, 10, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.47), N_TC, BRONZE, 0.07);
        ceiling_bulbs(mb, w, 1.0, L - 1.0, 3.6, -1.6, 0.0, 0.45);
        rect(mb, w, 0, z0, N_BODY, N_SHOULDER, 0, tc); rect(mb, w, z1, L, N_BODY, N_SHOULDER, 0, tc);
        const double tr[2] = {10.6, 13.0};
        arched(mb, w, sc, r, N_SILL, ys, 0.6, LOBBY, N_TC, scale(BRONZE, 1.4), 5, tr, 2, CLOSE ? 16 : 6);
        arch_spandrels(mb, w, sc, r, ys, z0, z1, ys + r, 0, tc, CLOSE ? 16 : 6);
        if (CLOSE) {
            block(mb, w, sc - 0.8, sc + 0.8, 0, 2.6, -1.6, -0.8, BRONZE, false);           // the box office
            rect(mb, w, sc - 0.6, sc + 0.6, 1.2, 2.2, -0.79, pane(K(0.22, 0.18, 0.12), 0.0, 0.0, 0.3));
            rect(mb, w, 0.0, L, FY, 0.5, 0.05, K(0.40, 0.38, 0.37));                     // a granite base
            for (int k = 0; k < 2; k++) {                                                   // poster cases by the doors
                const double s = k ? L - 0.5 : 0.5;
                rect(mb, w, s - 0.4, s + 0.4, 0.8, 3.3, 0.03, BRONZE); rect(mb, w, s - 0.33, s + 0.33, 0.87, 3.23, 0.04, rgb(0.72, 0.62, 0.48, 0.1));
            }
        }
    }
    // the crest over the window: the wall up to a curved top, its back, its top, a finial; the band with BALABAN & KATZ
    {
        const double y1 = ys + r, cw = (z1 - z0) / 2, cm = (z0 + z1) / 2;
        auto top = [&](double s) { const double x = (s - cm) / cw; return 21.0 + 2.5 * (1 - x * x); };
        const int ns = CLOSE ? 16 : 4;
        for (int k = 0; k < ns; k++) {
            const double sa = z0 + (z1 - z0) * k / ns, sb = z0 + (z1 - z0) * (k + 1) / ns, ta = top(sa), tb = top(sb);
            face(mb, w.W(sa, y1, 0), w.W(sb, y1, 0), w.W(sb, tb, 0), w.W(sa, ta, 0), tc, w.n);
            if (!CLOSE) continue;
            face(mb, w.W(sa, N_BODY, -0.8), w.W(sb, N_BODY, -0.8), w.W(sb, tb, -0.8), w.W(sa, ta, -0.8), scale(N_TC, 0.85), w.n * -1.0);
            face(mb, w.W(sa, ta, 0.12), w.W(sb, tb, 0.12), w.W(sb, tb, -0.8), w.W(sa, ta, -0.8), scale(N_TC, 1.05), UP + w.t * (ta - tb));
            face(mb, w.W(sa, ta - 0.2, 0.12), w.W(sb, tb - 0.2, 0.12), w.W(sb, tb, 0.12), w.W(sa, ta, 0.12), scale(tc, 1.04), w.n);
        }
        if (CLOSE) {
            const double r0 = r + 0.3, r1 = r + 1.25, a0 = acos_n((cw - 0.1) / r1);
            arch_band(mb, w, sc, ys, r, r + 0.22, 0.1, scale(tc, 1.03), 16);
            for (int i = 1; i < 16; i++) { const double a = PI * i / 16, rr = r + 0.11; boss(mb, w, sc + rr * m_cos(a), ys + rr * m_sin(a), 0.07, 0.1, scale(tc, 0.95)); }
            arch_band(mb, w, sc, ys, r0, r1, 0.06, tc, 16, a0, PI - a0);
            arc_letters(mb, w, sc, ys, (r0 + r1) / 2, PI / 2, "BALABAN & KATZ", 0.5, 0.08, 1.4, K(0.36, 0.24, 0.14), 0.1);
            finial(mb, w.W(cm, 23.45, -0.4), 0.32, 1.6, tc);
            {                                                                       // the shield in the crest, under the finial
                const double X[] = {0.0, 0.62, 0.7, 0.55, 0.3, 0.0}, Y[] = {0.0, 0.35, 1.0, 1.45, 1.7, 1.78};
                double s_[16], y_[16]; int k = 0; s_[k] = cm; y_[k] = 21.7; k++;
                for (int i = 0; i < 6; i++) { s_[k] = cm + X[i]; y_[k] = 20.85 + Y[i]; k++; }
                for (int i = 4; i >= 0; i--) { s_[k] = cm - X[i]; y_[k] = 20.85 + Y[i]; k++; }
                plaque(mb, w, s_, y_, k, 0.12, 0.3, scale(tc, 1.03));
            }
            for (int e = -1; e <= 1; e += 2) {
                const double s = cm + e * cw * 0.62;
                finial(mb, w.W(s, top(s) - 0.05, -0.4), 0.2, 0.9, tc);
            }
            // the shoulders' scrolls and ornament up the face beside the window
            for (int e = 0; e < 2; e++) {
                const double s = e ? L - 0.4 : 0.4;
                for (double y = 8.6; y < N_BODY - 0.8; y += 1.3) block(mb, w, s - 0.3, s + 0.3, y, y + 0.9, 0, 0.1, scale(tc, 1.02), false);
                const double ss[7] = {s, s - 0.34, s - 0.34, s - 0.1, s + 0.26, s + 0.34, s + 0.34}, yy[7] = {N_SHOULDER + 0.5, N_SHOULDER, N_SHOULDER + 0.6, N_SHOULDER + 1.1, N_SHOULDER + 1.25, N_SHOULDER + 0.9, N_SHOULDER};
                plaque(mb, w, ss, yy, 7, 0.0, 0.25, tc);
            }
            block(mb, w, 0, L, 7.4, 7.75, 0, 0.18, scale(tc, 1.03));                       // a band over the marquee
            for (int e = 0; e < 2; e++) relief(mb, w, e ? z1 - 0.3 : z0 + 0.3, 12.0, 0.25, 0.6, tc, 0.0);
        }
    }
    // the body behind the face: its sides over the wings' roofs, its roof
    {
        const Wall a = wall(NP0, NR, NP0, NPF), b = wall(NP1, NPF, NP1, NR), c = wall(NP1, NR, NP0, NR);
        rect(mb, a, 0, a.len, N_ROOF, N_BODY + 0.4, 0, N_TC); rect(mb, b, 0, b.len, N_ROOF, N_BODY + 0.4, 0, N_TC);
        rect(mb, c, 0, c.len, FY, N_BODY + 0.4, 0, N_COMMON);
        const Wall ra = wall(NP0, NF, NP0, NPF), rb = wall(NP1, NPF, NP1, NF);
        rect(mb, ra, 0, ra.len, FY, N_ROOF, 0, scale(tc, 0.92)); rect(mb, rb, 0, rb.len, FY, N_ROOF, 0, scale(tc, 0.92));
        face(mb, P(NP0, NPF, N_BODY), P(NP1, NPF, N_BODY), P(NP1, NR, N_BODY), P(NP0, NR, N_BODY), TAR, UP);
    }
    // the piers from the shoulders up, their tall panels; the east one's cupola, the west one's top under the sign's crown
    for (int e = 0; e < 2; e++) {
        const double a = e ? NPE0 : NPW0, b = e ? NPE1 : NPW1, vb = NPF + NPD;
        const Wall f = wall(a, NPF, b, NPF), s1 = wall(a, vb, a, NPF), s2 = wall(b, NPF, b, vb), s3 = wall(b, vb, a, vb);
        rect(mb, f, 0, f.len, N_SHOULDER, N_PIER, 0, tc);
        rect(mb, s1, 0, s1.len, N_BODY, N_PIER, 0, scale(tc, 0.96)); rect(mb, s2, 0, s2.len, N_BODY, N_PIER, 0, scale(tc, 0.96));
        rect(mb, s3, 0, s3.len, N_BODY, N_PIER, 0, scale(N_TC, 0.9));
        face(mb, P(a, NPF, N_PIER), P(b, NPF, N_PIER), P(b, vb, N_PIER), P(a, vb, N_PIER), scale(N_TC, 1.05), UP);
        if (e == 1) {                                                         // the cupola: four posts, a copper dome, a finial
            const double um = (a + b) / 2, vm = (NPF + vb) / 2, hw = 0.95;
            for (int k = 0; k < 4; k++) { const double pu = um + (k % 2 ? hw : -hw), pv = vm + (k / 2 ? hw : -hw); box(mb, pu - 0.17, pu + 0.17, pv - 0.17, pv + 0.17, N_PIER, N_PIER + 1.8, N_TC, N_TC); }
            box(mb, um - hw - 0.25, um + hw + 0.25, vm - hw - 0.25, vm + hw + 0.25, N_PIER + 1.8, N_PIER + 2.15, N_TC, scale(N_TC, 1.04));
            const double dr[6] = {1.05, 1.0, 0.82, 0.55, 0.22, 0.0}, dy[6] = {N_PIER + 2.15, N_PIER + 2.45, N_PIER + 2.8, N_PIER + 3.1, N_PIER + 3.3, N_PIER + 3.35};
            lathe(mb, um, vm, dr, dy, 6, CLOSE ? 12 : 8, COPPER);
            finial(mb, P(um, vm, N_PIER + 3.3), 0.12, 1.0, COPPER);
            if (CLOSE) box(mb, um - 0.4, um + 0.4, vm - 0.4, vm + 0.4, N_PIER, N_PIER + 0.15, scale(N_TC, 0.95), scale(N_TC, 0.95));
        }
        if (!CLOSE) continue;
        const double c = f.len / 2;
        rect(mb, f, c - 0.35, c + 0.35, 18.0, 25.6, 0.02, K(0.22, 0.20, 0.18));                        // a tall slit of a window
        rect(mb, s1, s1.len / 2 - 0.3, s1.len / 2 + 0.3, 18.0, 25.6, 0.02, K(0.22, 0.20, 0.18));
        rect(mb, s2, s2.len / 2 - 0.3, s2.len / 2 + 0.3, 18.0, 25.6, 0.02, K(0.22, 0.20, 0.18));
        for (int k = 0; k < 2; k++) block(mb, f, k ? f.len - 0.35 : 0.0, k ? f.len : 0.35, N_SHOULDER, N_PIER - 0.8, 0, 0.12, scale(tc, 1.03), false);
        for (int k = 0; k < 2; k++) { const double x = k ? c + 0.62 : c - 0.62; block(mb, f, x - 0.07, x + 0.07, 17.6, 25.9, 0, 0.06, scale(tc, 1.02), false); }
        relief(mb, f, c, 26.35, 0.5, 0.32, tc, 0.0);
        relief(mb, f, c, 17.1, 0.45, 0.28, tc, 0.0);
        const P2 cp[5] = {{a, vb}, {a, NPF}, {b, NPF}, {b, vb}, {a, vb}};
        const double py[6] = {N_PIER - 0.7, N_PIER - 0.7, N_PIER - 0.5, N_PIER - 0.15, N_PIER, N_PIER}, pd[6] = {0, 0.1, 0.18, 0.4, 0.4, 0};
        moulding(mb, cp, 5, py, pd, 6, N_TC, false);
    }
}
// the vertical sign on the west pier: a blade three metres out, NORSHORE a letter over another on both its sides in bulbs, a row
// of bulbs up its front edge, its crown with a copper finial (the photographs of about 1950 and 1960; the 1926 sign was on the
// east pier, and both bore one about 1930)
void n_vsign(MeshBuilder& mb) {
    const double u0 = NSG0, u1 = NSG1, v0 = NPF - 0.05, v1 = NPF - NSG_OUT, y0 = NSG_Y0, y1 = NSG_Y1;
    if (!CLOSE) { box(mb, u0, u1, v1, v0, y0, y1, rgb(0.80, 0.72, 0.55, 0.0), N_SIGN); box(mb, u0 - 0.2, u1 + 0.2, v1 - 0.2, v0, y1, y1 + 2.0, N_TC, COPPER); return; }
    const Wall fw = wall(u0, v0, u0, v1), fe = wall(u1, v1, u1, v0), ff = wall(u0, v1, u1, v1);
    rect(mb, fw, 0, fw.len, y0, y1, 0, N_SIGN); rect(mb, fe, 0, fe.len, y0, y1, 0, N_SIGN); rect(mb, ff, 0, ff.len, y0, y1, 0, N_TC);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v0, y0), P(u0, v0, y0), scale(N_TC, 0.7), UP * -1.0);
    const char* name[8] = {"N", "O", "R", "S", "H", "O", "R", "E"};
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? fe : fw; const double L = f.len;
        for (int i = 0; i < 8; i++) {
            const double y = y1 - 1.45 - i * 2.65;
            letters(mb, f, L / 2, y, name[i], 2.05, 0.3, 1.5, BULB, 0.05);
            // each letter's own panel, edged in cream, as in the photograph of 1960
            rect(mb, f, 0.25, L - 0.25, y - 1.22, y - 1.12, 0.02, N_TC);
        }
        rect(mb, f, 0.06, 0.2, y0 + 0.1, y1 - 0.1, 0.02, N_TC); rect(mb, f, L - 0.2, L - 0.06, y0 + 0.1, y1 - 0.1, 0.02, N_TC);
        bulbs(mb, f, 0.13, y0 + 0.4, 0.13, y1 - 0.3, 0.45, 0.045, 0.04, BULB);
    }
    for (int k = 0; k < 2; k++) bulbs(mb, ff, k ? ff.len - 0.35 : 0.35, y0 + 0.4, k ? ff.len - 0.35 : 0.35, y1 - 0.3, 0.45, 0.05, 0.03, BULB);
    // the crown: a cornice, a scrolled cap of terra cotta, the copper urn on top
    box(mb, u0 - 0.2, u1 + 0.2, v1 - 0.2, v0, y1, y1 + 0.45, N_TC, scale(N_TC, 1.04));
    box(mb, u0 - 0.05, u1 + 0.05, v1 + 0.1, v0, y1 + 0.45, y1 + 1.6, N_TC, scale(N_TC, 1.04));
    const Wall cw = wall(u0 - 0.06, v1 + 0.1, u0 - 0.06, v0), ce = wall(u1 + 0.06, v0, u1 + 0.06, v1 + 0.1);
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? ce : cw;
        scallop(mb, f, f.len / 2, y1 + 0.5, 0.95, 0.0, 0.08, N_TC);
    }
    const double um = (u0 + u1) / 2, vm = (v0 + v1) / 2;
    const double ur[7] = {0.0, 0.45, 0.55, 0.42, 0.3, 0.12, 0.0}, uy[7] = {y1 + 1.6, y1 + 1.62, y1 + 1.95, y1 + 2.3, y1 + 2.45, y1 + 2.8, y1 + 3.3};
    lathe(mb, um, vm, ur, uy, 7, 10, COPPER);
    strut(mb, P(um, v1 + 0.3, y0 + 0.5), P(um, NPF, y0 - 0.6), 0.05, IRON);
}
// the marquee (the photographs of about 1950 and 1960): a long box over the pavement from the pavilion's west side to the east
// wing, its face a board for the bill (west) and NORSHORE in lights on a dark panel (east), boards on its ends, BALABAN & KATZ
// on a plate on top, bulbs all round
void n_marquee(MeshBuilder& mb) {
    const Wall w = wall(NP0 - 0.8, NF, NP1 + 4.4, NF);
    const Marquee m = marquee(mb, w, 0.2, 1.0, w.len - 1.0, w.len - 0.2, NM_OUT, NM0, NM1, N_MARQ, K(0.88, 0.86, 0.80));
    const double fl = m.front.len, y0 = NM0, y1 = NM1, split = fl * 0.47;
    // (the front reads from the west end at fl back to 0: the board on the west part, the name on the east)
    rect(mb, m.front, split + 0.15, fl - 0.3, y0 + 0.32, y1 - 0.3, 0.02, BOARD);
    rect(mb, m.front, 0.3, split - 0.15, y0 + 0.25, y1 - 0.22, 0.02, K(0.28, 0.08, 0.07));
    rect(mb, m.end0, 0.2, m.end0.len - 0.2, y0 + 0.32, y1 - 0.3, 0.02, BOARD); rect(mb, m.end1, 0.2, m.end1.len - 0.2, y0 + 0.32, y1 - 0.3, 0.02, BOARD);
    if (!CLOSE) return;
    letters(mb, m.front, split / 2, (y0 + y1) / 2, "NORSHORE", 1.15, 0.2, 1.5, BULB, 0.04);
    bulbs(mb, m.front, 0.45, y0 + 0.4, split - 0.3, y0 + 0.4, 0.4, 0.05, 0.03, NEON_RED);
    bulbs(mb, m.front, 0.45, y1 - 0.37, split - 0.3, y1 - 0.37, 0.4, 0.05, 0.03, NEON_RED);
    // the bill (ASSUMED: June 1950's is not known), the slogan of the photograph of about 1950 on the ends
    const double bc = (split + fl) / 2;
    letters(mb, m.front, bc, y1 - 0.75, "TWO BIG HITS", 0.42, 0.075, 1.4, INK, 0.035);
    letters(mb, m.front, bc, (y0 + y1) / 2, "COOL COMFORT", 0.4, 0.075, 1.4, INK, 0.035);
    letters(mb, m.front, bc, y0 + 0.75, "AIR CONDITIONED", 0.38, 0.07, 1.4, INK, 0.035);
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? m.end1 : m.end0;
        letters(mb, f, f.len / 2, y1 - 0.75, "RELAX REFRESH", 0.3, 0.06, 1.3, INK, 0.035);
        letters(mb, f, f.len / 2, (y0 + y1) / 2, "ENJOY MODERN", 0.3, 0.06, 1.3, INK, 0.035);
        letters(mb, f, f.len / 2, y0 + 0.75, "COOL COMFORT", 0.3, 0.06, 1.3, INK, 0.035);
    }
    // the plate on top, the rods to the front
    block(mb, m.front, bc - 2.0, bc + 2.0, y1, y1 + 0.5, -0.35, 0.0, K(0.84, 0.80, 0.70), false);
    letters(mb, m.front, bc, y1 + 0.25, "BALABAN & KATZ", 0.3, 0.055, 1.4, K(0.36, 0.20, 0.12), 0.02);
    for (int e = 0; e < 3; e++) { const double s = 2.0 + e * (w.len - 4.0) / 2; strut(mb, w.W(s, y1 - 0.1, NM_OUT - 0.5), w.W(s, y1 + 3.4, -0.45), 0.04, IRON); }
}
// the auditorium and the stage house: brown common brick, exits and fire escapes on their sides, the auditorium's low hipped roof
void n_body(MeshBuilder& mb) {
    // the auditorium's walls: north (over the wings' roofs), west (toward the Howard Bowl), east (toward the bank's yard), the ends of its
    // south wall either side of the stage house
    {
        const Wall n = wall(NA0, NAN, NA1, NAN);
        n_plain(mb, n, 0, n.len, FY, N_AUD, nullptr, 0, N_AUDB, 31);
        const Wall wv = wall(NA0, NAS, NA0, NAN), ev = wall(NA1, NAN, NA1, NAS);
        Hole hw[8]; int nw = 0;
        hw[nw++] = Hole{8.0, 10.4, 0, 2.6}; hw[nw++] = Hole{24.0, 26.4, 0, 2.6}; hw[nw++] = Hole{38.0, 40.4, 0, 2.6};
        hw[nw++] = Hole{15.0, 16.4, 9.2, 11.6}; hw[nw++] = Hole{31.0, 32.4, 9.2, 11.6};
        n_plain(mb, wv, 0, wv.len, FY, N_AUD, hw, nw, N_AUDB, 32);
        n_plain(mb, ev, 0, ev.len, FY, N_AUD, hw, nw, N_AUDB, 33);
        for (int e = 0; e < 2; e++) {
            const Wall& f = e ? ev : wv;
            for (int j = 1; j < 8; j++) { const double x = f.len * j / 8; bool clear = true; for (int q = 0; q < nw; q++) if (x > hw[q].s0 - 0.7 && x < hw[q].s1 + 0.7) clear = false; if (clear) block(mb, f, x - 0.35, x + 0.35, 1.0, N_AUD - 0.7, 0, 0.12, scale(N_AUDB, 0.93), false); }
            if (CLOSE) block(mb, f, 0, f.len, 0.0, 1.0, 0, 0.07, scale(N_AUDB, 0.82), false);
        }
        if (CLOSE) { fire_escape(mb, wv, 15.7, 9.2, 3, IRON); fire_escape(mb, wv, 31.7, 9.2, 3, IRON); fire_escape(mb, ev, 15.7, 9.2, 3, IRON); fire_escape(mb, ev, 31.7, 9.2, 3, IRON); }
        const Wall s0 = wall(NS0 - 0.02, NAS, NA0, NAS), s1 = wall(NA1, NAS, NS1 + 0.02, NAS);
        rect(mb, s0, 0, s0.len, FY, N_AUD, 0, N_AUDB); rect(mb, s1, 0, s1.len, FY, N_AUD, 0, N_AUDB);
    }
    // the hipped roof: its eaves inside the parapets (gutters between), its ridge north and south; the gutters, ventilators
    {
        const double u0 = NA0 + 0.3, u1 = NA1 - 0.3, v0 = NAN + 0.3, v1 = NAS, hw = (u1 - u0) / 2, um = (u0 + u1) / 2;
        const double r0 = v0 + hw, r1 = v1 - hw, k = (N_RIDGE - N_EAVE) / hw;
        face(mb, P(u0, v0, N_EAVE), P(u0, v1, N_EAVE), P(um, r1, N_RIDGE), P(um, r0, N_RIDGE), N_ROOFC, UP + E * -k);
        face(mb, P(u1, v0, N_EAVE), P(u1, v1, N_EAVE), P(um, r1, N_RIDGE), P(um, r0, N_RIDGE), scale(N_ROOFC, 0.92), UP + E * k);
        tri(mb, P(u0, v0, N_EAVE), P(u1, v0, N_EAVE), P(um, r0, N_RIDGE), scale(N_ROOFC, 0.96), UP + S * -k);
        tri(mb, P(u0, v1, N_EAVE), P(u1, v1, N_EAVE), P(um, r1, N_RIDGE), scale(N_ROOFC, 0.88), UP + S * k);
        face(mb, P(NA0, NAN, N_EAVE), P(NA1, NAN, N_EAVE), P(NA1, v0, N_EAVE), P(NA0, v0, N_EAVE), TAR, UP);
        face(mb, P(NA0, v0, N_EAVE), P(u0, v0, N_EAVE), P(u0, NAS, N_EAVE), P(NA0, NAS, N_EAVE), TAR, UP);
        face(mb, P(u1, v0, N_EAVE), P(NA1, v0, N_EAVE), P(NA1, NAS, N_EAVE), P(u1, NAS, N_EAVE), TAR, UP);
        if (CLOSE) for (int i = 0; i < 2; i++) { const double v = r0 + (r1 - r0) * (0.25 + 0.5 * i); box(mb, um - 0.7, um + 0.7, v - 0.7, v + 0.7, N_RIDGE - 0.3, N_RIDGE + 1.0, K(0.44, 0.44, 0.42), K(0.36, 0.36, 0.34)); }
    }
    // the stage house: its walls, the loading door at its back, the dressing rooms' windows, its flat roof and smoke vents
    {
        const Wall n = wall(NS0, NAS, NS1, NAS), e = wall(NS1, NAS, NS1, NSS), s = wall(NS1, NSS, NS0, NSS), wv = wall(NS0, NSS, NS0, NAS);
        rect(mb, n, 0, n.len, N_EAVE - 0.4, N_STAGE, 0, N_AUDB);
        Hole he[6]; int ne = 0; for (int k = 0; k < 3; k++) { he[ne++] = Hole{2.5 + k * 3.8, 3.5 + k * 3.8, 4.0, 5.5}; he[ne++] = Hole{2.5 + k * 3.8, 3.5 + k * 3.8, 8.0, 9.5}; }
        n_plain(mb, e, 0, e.len, FY, N_STAGE, he, ne, N_AUDB, 41);
        n_plain(mb, wv, 0, wv.len, FY, N_STAGE, he, ne, N_AUDB, 42);
        const Hole hs[2] = {{8.0, 12.5, 0, 5.0}, {26.0, 27.2, 0, 2.5}};
        n_plain(mb, s, 0, s.len, FY, N_STAGE, hs, 2, N_AUDB, 43);
        face(mb, P(NS0, NAS, N_STAGE - 0.4), P(NS1, NAS, N_STAGE - 0.4), P(NS1, NSS, N_STAGE - 0.4), P(NS0, NSS, N_STAGE - 0.4), TAR, UP);
        if (CLOSE) {
            box(mb, NS0 + 6.0, NS1 - 6.0, NAS + 4.0, NSS - 4.0, N_STAGE - 0.4, N_STAGE + 0.8, K(0.50, 0.48, 0.44), K(0.30, 0.32, 0.34));
            box(mb, NS1 - 3.0, NS1 - 1.4, NSS - 3.0, NSS - 1.4, N_STAGE - 0.4, N_STAGE + 2.2, K(0.46, 0.33, 0.27), K(0.12, 0.12, 0.12));
        }
    }
}
void norshore(MeshBuilder& mb) {
    n_wings(mb);
    n_pavilion(mb);
    n_vsign(mb);
    n_marquee(mb);
    n_body(mb);
}
}   // namespace

void howard_theatres_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close;
    switch (m.kind) {
        case MODEL_HOWARD_THEATRE: howard(mb); break;
        case MODEL_NORSHORE: norshore(mb); break;
        default: break;
    }
}
