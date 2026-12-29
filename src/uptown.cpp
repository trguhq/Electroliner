// Uptown's landmarks at Broadway and Lawrence as they stood about 1950, each modelled in its own right (a landmark tier of
// shape "model"; "model" in its record in data/prominent.json). The North Shore's trains ran through on the 'L', past
// Lawrence station: the Aragon Ballroom's west wall a few metres east of the tracks, the bank 40 m west of them, the
// Riviera beyond it across Broadway.
//  - The Aragon Ballroom (1926, Huszagh & Hill; interior John Eberson), 1100-1110 W. Lawrence: from the exterior
//    photograph of about 1935 (Chicago History Museum) and photographs of 2020 (Wikimedia Commons).
//  - The Uptown National Bank building, built 1924 for the Sheridan Trust and Savings Bank (Marshall & Fox, eight
//    storeys), raised to twelve in 1928 (Huszagh & Hill), the Uptown National Bank's from 1937: from photographs of
//    1926 and 1942 (Cinema Treasures), about 1959 from the 'L', and 2025 (Wikimedia Commons).
//  - The Riviera Theatre (1918, Rapp & Rapp for Balaban & Katz) and the Riviera Building, its shops and flats, at Racine
//    and Lawrence: from photographs of 1923, 1925, 1942 and February 1951 (Cinema Treasures) and 2025 (Wikimedia Commons).
// Plans from OpenStreetMap; the heights estimated from the photographs' proportions (docs/DATA.md says which). Detail is
// geometry and vertex colour only. After dark the signs' bulbs and the shop windows light at dusk, the Aragon's art glass
// glows in its colours (stained glass, a normal of length 3), and rooms behind the other windows light one by one (an
// opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, cornice and sign; far off: the masses
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }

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
    double ys[128]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 128) ys[m++] = y; };      // (rows of windows share their edges)
    add(y0); add(y1);
    for (int i = 0; i < nh; i++) {
        if (h[i].y0 > y0 && h[i].y0 < y1) add(h[i].y0);
        if (h[i].y1 > y0 && h[i].y1 < y1) add(h[i].y1);
    }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    for (int i = 0; i + 1 < m; i++) {
        const double ya = ys[i], yb = ys[i + 1], ym = (ya + yb) / 2;
        if (yb - ya < 1e-6) continue;
        double iv[48][2]; int k = 0;
        for (int j = 0; j < nh && k < 48; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].s1 > s0 && h[j].s0 < s1) { iv[k][0] = h[j].s0; iv[k][1] = h[j].s1; k++; }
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
    rect(mb, w, h.s0, h.s1, h.y0, h.y0 + b, d, bar); rect(mb, w, h.s0, h.s1, h.y1 - b, h.y1, d, bar);
    for (int i = 1; i < nc; i++) { double x = h.s0 + (h.s1 - h.s0) * i / nc; rect(mb, w, x - b * 0.6, x + b * 0.6, h.y0, h.y1, d, bar); }
    for (int j = 1; j < nr; j++) { double y = h.y0 + (h.y1 - h.y0) * j / nr; rect(mb, w, h.s0, h.s1, y - b * 0.6, y + b * 0.6, d, bar); }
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
// a flat shape in the wall's plane d out of it: a fan from its first point over the rest (star-shaped from there)
void fan(MeshBuilder& mb, const Wall& w, const double* s, const double* y, int n, double d, Col c) {
    for (int i = 1; i + 1 < n; i++) tri(mb, w.W(s[0], y[0], d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
}
// a round-headed opening's arch in the wall's plane: n + 1 points from the left springing over to the right one
void arch_pts(double sc, double r, double ys, int n, double* s, double* y) {
    for (int i = 0; i <= n; i++) { double a = PI * (1 - (double)i / n); s[i] = sc + r * m_cos(a); y[i] = ys + r * m_sin(a); }
}
// a band round an arch, from radius r0 to r1, d out of the wall (an archivolt)
void arch_band(MeshBuilder& mb, const Wall& w, double sc, double ys, double r0, double r1, double d, Col c, int n = 12) {
    for (int i = 0; i < n; i++) {
        double a0 = PI * (1 - (double)i / n), a1 = PI * (1 - (double)(i + 1) / n);
        face(mb, w.W(sc + r0 * m_cos(a0), ys + r0 * m_sin(a0), d), w.W(sc + r0 * m_cos(a1), ys + r0 * m_sin(a1), d),
             w.W(sc + r1 * m_cos(a1), ys + r1 * m_sin(a1), d), w.W(sc + r1 * m_cos(a0), ys + r1 * m_sin(a0), d), scale(c, 0.97 + 0.06 * (i % 2)), w.n);
    }
}
// the wall face round a round-headed opening, between its arch and the rectangle s0..s1 by ys..y1 about it
void arch_spandrels(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double s0, double s1, double y1, double d, Col c, int n = 12) {
    double s[32], y[32]; arch_pts(sc, r, ys, n, s, y);
    for (int i = 0; i < n / 2; i++) tri(mb, w.W(s0, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    for (int i = n / 2; i < n; i++) tri(mb, w.W(s1, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    tri(mb, w.W(s0, y1, d), w.W(s[n / 2], y[n / 2], d), w.W(s1, y1, d), c, w.n);
    face(mb, w.W(s0, ys, d), w.W(s[0], ys, d), w.W(s[0], y1, d), w.W(s0, y1, d), c, w.n);
    face(mb, w.W(s[n], ys, d), w.W(s1, ys, d), w.W(s1, y1, d), w.W(s[n], y1, d), c, w.n);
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
// a moulding along an open path: a profile of points (y up, d out) from its foot on the wall to its top back on the wall,
// swept along the path with mitred corners, and its ends closed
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
// ---- ornament ----
// a relief panel: a raised square with a sunk field and a boss (a rosette or a mask, from afar)
void relief(MeshBuilder& mb, const Wall& w, double s, double y, double hw, double hh, Col c, double d = 0) {
    if (!CLOSE) return;
    block(mb, w, s - hw, s + hw, y - hh, y + hh, d, d + 0.08, scale(c, 1.03), false);
    rect(mb, w, s - hw * 0.72, s + hw * 0.72, y - hh * 0.72, y + hh * 0.72, d + 0.085, scale(c, 0.80));
    block(mb, w, s - hw * 0.34, s + hw * 0.34, y - hh * 0.34, y + hh * 0.34, d + 0.08, d + 0.16, scale(c, 1.05), false);
}
// a twisted (rope) column standing against a corner: drums of `sides` faces whose light and dark faces turn as it rises
void rope(MeshBuilder& mb, V3 base, double r, double y0, double y1, Col c) {
    const int sides = CLOSE ? 6 : 4; const double step = 0.42;
    const int n = (int)((y1 - y0) / step);
    for (int j = 0; j < n; j++) {
        double ya = y0 + (y1 - y0) * j / n, yb = y0 + (y1 - y0) * (j + 1) / n;
        for (int k = 0; k < sides; k++) {
            double a0 = 2 * PI * k / sides, a1 = 2 * PI * (k + 1) / sides, am = (a0 + a1) / 2;
            V3 o0 = H(m_cos(a0), m_sin(a0)) * r, o1 = H(m_cos(a1), m_sin(a1)) * r;
            Col cc = scale(c, ((k + j) % sides) < sides / 2 ? 1.0 : 0.74);
            face(mb, base + o0 + UP * ya, base + o1 + UP * ya, base + o1 + UP * yb, base + o0 + UP * yb, cc, H(m_cos(am), m_sin(am)));
        }
    }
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

// ---- colours ----
const Col GLASS = K(0.10, 0.12, 0.14), DARKGLASS = K(0.08, 0.09, 0.10), BULB = rgb(0.98, 0.94, 0.80, 0.0), NEONRED = rgb(0.86, 0.10, 0.07, 0.0),
          BOARD = rgb(0.92, 0.90, 0.84, 0.0), IRON = K(0.14, 0.14, 0.14), BRONZE = K(0.30, 0.25, 0.17), TAR = K(0.24, 0.23, 0.22);
// a shop's window glass: lit from dusk, and many all night
Col shop_glass(double h) { double f = h * 7.31; f -= m_floor(f); return f < 0.34 ? pane(K(0.12, 0.12, 0.11), 1.0, 0, h) : pane(K(0.16, 0.15, 0.13), 0.02, 0.10, h); }
}   // namespace

// ============================================================================================================================
// The Aragon Ballroom
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap, 45.6 x 63 m): the Lawrence front on the south, Winthrop on the east, the alley against the 'L' on
// the west. Heights from the photographs, their scale from the pavilions' widths on the plan and the brick's diamonds
// (1.2 m across, 2.1 m high): the shops' band to 4.3 m, the twisted columns' capitals 13.6 m, the walls' tile coping 15 m,
// the corner pavilions' cornices 15.7 m and their crests to about 17.5 m, the vertical sign to 24.7 m.
const double AU = 22.8, AV = 31.5;                           // half the plan, east-west and north-south
const double A_SHOP = 4.3, A_CAP = 13.6, A_FRZ = 14.0, A_CORB = 13.9, A_COPE = 15.0, A_PAV = 15.7;
const Col A_BRICK = K(0.58, 0.36, 0.28), A_DIAPER = K(0.47, 0.28, 0.22), A_COMMON = K(0.50, 0.33, 0.26), A_STUCCO = K(0.82, 0.79, 0.70),
          A_TERRA = K(0.86, 0.81, 0.68), A_DARK = K(0.24, 0.20, 0.16), A_TILE = K(0.60, 0.29, 0.20), A_GREEN = K(0.55, 0.59, 0.42),
          A_LEAD = K(0.11, 0.10, 0.09);
struct Pav { double u0, u1, v0, v1; };
const Pav A_PAVS[3] = {{13.3, AU, AV - 7.5, AV}, {-AU, -15.6, AV - 6.5, AV}, {AU - 6.5, AU, -AV, -AV + 6.5}};      // south-east, south-west, north-east

// ---- art glass ----
// The windows are leaded art glass, small panes mostly amber with cream, rose and a little blue: stained glass to the
// renderer (a normal of length 3, gfx.h), jewel-dark by day and glowing in its colours after dark (dances most nights).
Col art_col(int i, int j) {
    const int k = (i * 3 + j * 5) % 7;
    return k == 0 ? K(0.38, 0.09, 0.08) : k == 3 ? K(0.33, 0.30, 0.21) : k == 5 && (i + j) % 3 == 0 ? K(0.10, 0.14, 0.30) : (i + j) % 2 ? K(0.40, 0.27, 0.06) : K(0.42, 0.31, 0.10);
}
void gface(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, V3 n3, Col col) {
    u32 i = mb.vert(a, n3, col); mb.vert(b, n3, col); mb.vert(c, n3, col); mb.vert(d, n3, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void gtri(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 n3, Col col) { mb.tri(mb.vert(a, n3, col), mb.vert(b, n3, col), mb.vert(c, n3, col)); }
// art glass in a hole: nc by nr panes in lead, `in` behind the wall's face; far off one pane on the wall
void art_window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col wc, bool top = true) {
    const V3 n3 = w.n * 3.0;
    if (!CLOSE) { gface(mb, w.W(h.s0, h.y0, 0.04), w.W(h.s1, h.y0, 0.04), w.W(h.s1, h.y1, 0.04), w.W(h.s0, h.y1, 0.04), n3, K(0.38, 0.26, 0.07)); return; }
    for (int i = 0; i < nc; i++) for (int j = 0; j < nr; j++) {
        const double a = h.s0 + (h.s1 - h.s0) * i / nc, b = h.s0 + (h.s1 - h.s0) * (i + 1) / nc, c = h.y0 + (h.y1 - h.y0) * j / nr, d = h.y0 + (h.y1 - h.y0) * (j + 1) / nr;
        gface(mb, w.W(a, c, -in), w.W(b, c, -in), w.W(b, d, -in), w.W(a, d, -in), n3, art_col(i, j));
    }
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s0, h.y1, 0), w.W(h.s0, h.y1, -in), w.W(h.s0, h.y0, -in), scale(wc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s1, h.y0, -in), scale(wc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s1, h.y0, 0), w.W(h.s1, h.y0, -in), w.W(h.s0, h.y0, -in), scale(wc, 1.02), UP);
    if (top) face(mb, w.W(h.s0, h.y1, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), scale(wc, 0.60), UP * -1.0);
    const double d = -in + 0.015, b = 0.022;
    for (int i = 0; i <= nc; i++) { double x = h.s0 + (h.s1 - h.s0) * i / nc; rect(mb, w, m_max(h.s0, x - b), m_min(h.s1, x + b), h.y0, h.y1, d, A_LEAD); }
    for (int j = 0; j <= nr; j++) { double y = h.y0 + (h.y1 - h.y0) * j / nr; rect(mb, w, h.s0, h.s1, m_max(h.y0, y - b), m_min(h.y1, y + b), d, A_LEAD); }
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

// the raised diamond pattern of the brick: two families of diagonal strips (stepped headers) over the rectangle s0..s1 by
// y0..y1, a cross of headers in the middle of each diamond; broken round the holes
void diaper(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, double phase) {
    if (!CLOSE) return;
    const double a = 0.6, b = 1.05, th = 0.055, d = 0.045;                    // half a diamond's width and height; the strip's half width
    for (int fam = 0; fam < 2; fam++) {
        const double sl = fam ? -b / a : b / a;                               // y = y0 + sl (s - c)
        // lines through (c, y0) for c every 2a, reaching the rectangle
        const double cmin = s0 - (y1 - y0) / (b / a) - 2 * a, cmax = s1 + (y1 - y0) / (b / a) + 2 * a;
        for (double c = phase + m_floor((cmin - phase) / (2 * a)) * 2 * a; c <= cmax; c += 2 * a) {
            // the line's part within the rectangle, as a range of y: where s lies between s0 and s1
            auto ycut = [&](double s) { return y0 + sl * (s - c); };
            const double ya = m_max(y0, m_min(ycut(s0), ycut(s1))), yb = m_min(y1, m_max(ycut(s0), ycut(s1)));
            if (yb - ya < 0.05) continue;
            // the parts of [ya, yb] clear of the holes
            double cut[40][2]; int nc = 0;
            for (int k = 0; k < nh && nc < 40; k++) {
                double yA = ycut(h[k].s0), yB = ycut(h[k].s1);
                double lo = m_max(m_min(yA, yB), h[k].y0), hi = m_min(m_max(yA, yB), h[k].y1);
                if (hi > lo) { cut[nc][0] = lo; cut[nc][1] = hi; nc++; }
            }
            for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cut[j][0] < cut[j - 1][0]; j--) {
                double t0 = cut[j][0], t1 = cut[j][1]; cut[j][0] = cut[j - 1][0]; cut[j][1] = cut[j - 1][1]; cut[j - 1][0] = t0; cut[j - 1][1] = t1;
            }
            double y = ya;
            for (int k = 0; k <= nc; k++) {
                double e = k < nc ? m_max(ya, cut[k][0]) : yb;
                if (e > y + 0.08) {
                    double e2 = m_min(e, yb);
                    double p0 = c + (y - y0) / sl, p1 = c + (e2 - y0) / sl;
                    const double ox = th * m_sqrt(1 + 1 / (sl * sl));          // the strip's half width, measured along s
                    face(mb, w.W(p0 - ox, y, d), w.W(p1 - ox, e2, d), w.W(p1 + ox, e2, d), w.W(p0 + ox, y, d), A_DIAPER, w.n);
                }
                if (k < nc) y = m_max(y, cut[k][1]);
                if (y >= yb) break;
            }
        }
    }
    // the crosses: the lines cross at (phase + a n, y0 + b m) with n + m even; the diamonds' middles are where n + m is odd
    for (int m = 0; y0 + b * m < y1; m++) {
        const double y = y0 + b * m;
        if (y < y0 + 0.25 || y > y1 - 0.25) continue;
        for (int n = (int)m_floor((s0 - phase) / a); phase + a * n < s1; n++) {
            if ((((n + m) % 2) + 2) % 2 == 0) continue;
            const double s = phase + a * n;
            if (s < s0 + 0.3 || s > s1 - 0.3) continue;
            bool clear = true;
            for (int k = 0; k < nh; k++) if (s > h[k].s0 - 0.25 && s < h[k].s1 + 0.25 && y > h[k].y0 - 0.2 && y < h[k].y1 + 0.2) clear = false;
            if (!clear) continue;
            rect(mb, w, s - 0.17, s + 0.17, y - 0.05, y + 0.05, d, A_DIAPER);
            rect(mb, w, s - 0.06, s + 0.06, y - 0.15, y - 0.05, d, A_DIAPER);
            rect(mb, w, s - 0.06, s + 0.06, y + 0.05, y + 0.15, d, A_DIAPER);
        }
    }
}
// a window frame of cream terra cotta from the shops' band up (an aedicula): a tall window of art glass between pilasters
// with a border of green glaze, a band with a mask over it, consoles under a shelf with urns, and over the shelf a
// round-headed window in a ring between scrolls, a shell on top. The brick is cut where it stands (the holes the caller
// leaves: s +- 1.25 from the shops to 9.1 m, s +- 0.75 from there to 11.6 m) and it fills them.
const double AE_LO = 9.1, AE_HI = 11.6;
void aedicula(MeshBuilder& mb, const Wall& w, double s) {
    const double g = 0.725, y0 = A_SHOP + 0.15, y1 = 7.3;                   // the tall window
    const double ur = 0.5, us = 10.85, u0 = 9.3;                             // the upper window: its radius, springing and sill
    const Hole lo{s - g, s + g, y0, y1}, up{s - ur, s + ur, u0, us};
    holed(mb, w, s - 1.25, s + 1.25, A_SHOP, AE_LO, &lo, 1, A_TERRA);
    holed(mb, w, s - 0.75, s + 0.75, AE_LO, us, &up, 1, A_TERRA);
    arch_band(mb, w, s, us, ur, 0.75, 0, A_TERRA, 10);                       // the ring round the upper window's head
    arch_spandrels(mb, w, s, 0.75, us, s - 0.75, s + 0.75, AE_HI, 0, A_BRICK, 10);     // brick again over the ring
    art_window(mb, w, lo, 0.2, 6, 12, A_TERRA);
    art_window(mb, w, up, 0.2, 4, 5, A_TERRA, false);
    {   // the upper window's round head: glass in a fan, its soffit
        const int n = 10; const V3 n3 = w.n * 3.0;
        for (int i = 0; i < n; i++) {
            const double a0 = PI * i / n, a1 = PI * (i + 1) / n;
            const double gd = CLOSE ? -0.2 : 0.04;
            gtri(mb, w.W(s, us, gd), w.W(s + ur * m_cos(a0), us + ur * m_sin(a0), gd), w.W(s + ur * m_cos(a1), us + ur * m_sin(a1), gd), n3, CLOSE ? art_col(i, 7) : K(0.38, 0.26, 0.07));
            if (CLOSE) face(mb, w.W(s + ur * m_cos(a0), us + ur * m_sin(a0), 0), w.W(s + ur * m_cos(a1), us + ur * m_sin(a1), 0), w.W(s + ur * m_cos(a1), us + ur * m_sin(a1), -0.2),
                            w.W(s + ur * m_cos(a0), us + ur * m_sin(a0), -0.2), scale(A_TERRA, 0.66), w.t * -m_cos((a0 + a1) / 2) + UP * -m_sin((a0 + a1) / 2));
        }
    }
    if (!CLOSE) return;
    // the tall window's border of green glaze, the pilasters, the sill
    for (int e = -1; e <= 1; e += 2) {
        const double a = s + e * g, b = s + e * (g + 0.12), p = s + e * (g + 0.52);
        block(mb, w, m_min(a, b), m_max(a, b), y0, y1, 0, 0.05, A_GREEN, false);
        block(mb, w, m_min(b, p), m_max(b, p), A_SHOP, 8.5, 0, 0.1, A_TERRA, false);
        rect(mb, w, m_min(b, p) + 0.08, m_max(b, p) - 0.08, A_SHOP + 0.25, 8.25, 0.125, scale(A_TERRA, 0.88));      // a panel of ornament
        block(mb, w, m_min(s + e * 0.82, s + e * 1.22), m_max(s + e * 0.82, s + e * 1.22), 8.5, AE_LO, 0, 0.3, scale(A_TERRA, 0.95));    // a console with a herm
        block(mb, w, m_min(s + e * 0.9, s + e * 1.14), m_max(s + e * 0.9, s + e * 1.14), 8.62, 8.95, 0.3, 0.4, scale(A_TERRA, 0.9));
        finial(mb, w.W(s + e * 1.45, AE_LO + 0.15, 0.2), 0.11, 0.6, A_TERRA);   // the urns on the shelf
        // the scrolls either side of the upper window: a C-scroll's outline, its eye
        const double X[] = {0.80, 0.80, 1.20, 1.52, 1.58, 1.46, 1.22, 0.98, 0.80}, Y[] = {9.6, AE_LO + 0.15, AE_LO + 0.15, 9.45, 9.85, 10.15, 10.3, 10.28, 10.4};
        double ss[11], yy[11]; ss[0] = s + e * 1.0; yy[0] = 9.75;
        for (int i = 0; i < 9; i++) { ss[i + 1] = s + e * X[i]; yy[i + 1] = Y[i]; }
        ss[10] = ss[1]; yy[10] = yy[1];
        plaque(mb, w, ss, yy, 11, 0, 0.12, A_TERRA);
        block(mb, w, m_min(s + e * 1.18, s + e * 1.42), m_max(s + e * 1.18, s + e * 1.42), 9.72, 9.96, 0.12, 0.17, scale(A_TERRA, 0.85), false);
    }
    block(mb, w, s - 0.95, s + 0.95, A_SHOP, y0, 0, 0.12, scale(A_TERRA, 1.02));   // the sill
    // the band over the tall window: a mask between garlands
    block(mb, w, s - g - 0.12, s + g + 0.12, y1, 7.95, 0, 0.09, A_TERRA, false);
    block(mb, w, s - 0.19, s + 0.19, 7.33, 7.92, 0.09, 0.22, scale(A_TERRA, 0.93));
    for (int e = -1; e <= 1; e += 2) rect(mb, w, m_min(s + e * 0.28, s + e * 0.75), m_max(s + e * 0.28, s + e * 0.75), 7.55, 7.68, 0.095, A_GREEN);
    // the shelf over the consoles
    block(mb, w, s - 1.65, s + 1.65, AE_LO, AE_LO + 0.15, 0, 0.36, scale(A_TERRA, 1.04));
    // the ring's border of green glaze, the shell on top
    arch_band(mb, w, s, us, ur, ur + 0.1, 0.05, A_GREEN, 10);
    scallop(mb, w, s, AE_HI - 0.1, 0.42, 0, 0.1, A_TERRA);
    finial(mb, w.W(s, AE_HI + 0.3, 0.05), 0.07, 0.35, A_TERRA);
}
// a window with an iron balconette under it (the pavilions')
void balconette(MeshBuilder& mb, const Wall& w, double s, double y, double ww) {
    if (!CLOSE) return;
    block(mb, w, s - ww / 2 - 0.25, s + ww / 2 + 0.25, y - 0.12, y, 0, 0.55, scale(A_TERRA, 0.9));
    for (int i = 0; i <= 8; i++) { double x = s - ww / 2 - 0.2 + (ww + 0.4) * i / 8; rect(mb, w, x - 0.02, x + 0.02, y, y + 0.95, 0.53, IRON); }
    rect(mb, w, s - ww / 2 - 0.22, s + ww / 2 + 0.22, y + 0.9, y + 0.98, 0.53, IRON);
    rect(mb, w, s - ww / 2 - 0.22, s + ww / 2 + 0.22, y + 0.35, y + 0.4, 0.53, IRON);
}
// the coat of arms over a pavilion's tall window: a scrolled cartouche of cream terra cotta round a quartered shield of
// blue, gold and red, wings over it, a mask under it
void arms(MeshBuilder& mb, const Wall& w, double s, double y0, double y1) {
    if (!CLOSE) return;
    const double h = y1 - y0, hw = 0.56;
    static const double X[] = {0.0, 0.55, 0.92, 0.78, 0.95, 0.82, 0.58, 0.32, 0.0}, Y[] = {0.0, 0.06, 0.22, 0.42, 0.62, 0.80, 0.88, 1.0, 0.95};
    double ss[20], yy[20]; int k = 0;
    ss[k] = s; yy[k] = y0 + h * 0.45; k++;
    for (int i = 0; i < 9; i++) { ss[k] = s + X[i] * hw; yy[k] = y0 + Y[i] * h; k++; }
    for (int i = 7; i >= 0; i--) { ss[k] = s - X[i] * hw; yy[k] = y0 + Y[i] * h; k++; }
    plaque(mb, w, ss, yy, k, 0, 0.1, A_TERRA);
    const double ya = y0 + 0.3 * h, ym = y0 + 0.52 * h, yb = y0 + 0.74 * h;
    const Col BL = K(0.20, 0.26, 0.46), GO = K(0.78, 0.62, 0.24), RE = K(0.62, 0.16, 0.12);
    rect(mb, w, s - 0.24, s, ym, yb, 0.13, BL); rect(mb, w, s, s + 0.24, ym, yb, 0.13, GO);
    rect(mb, w, s - 0.24, s, ya, ym, 0.13, GO); rect(mb, w, s, s + 0.24, ya, ym, 0.13, RE);
    tri(mb, w.W(s - 0.24, ya, 0.13), w.W(s + 0.24, ya, 0.13), w.W(s, ya - 0.18, 0.13), GO, w.n);
    for (int e = -1; e <= 1; e += 2) tri(mb, w.W(s, yb + 0.02, 0.14), w.W(s + e * 0.46, yb + 0.2, 0.14), w.W(s + e * 0.14, y1 - 0.04, 0.14), scale(A_TERRA, 0.9), w.n);   // the wings
    block(mb, w, s - 0.12, s + 0.12, y0 - 0.08, y0 + 0.2, 0, 0.18, scale(A_TERRA, 0.92));      // the mask
}
// the shops along a front: dark terra-cotta piers and frieze with spiral colonnettes, plate glass, transoms
void shopfront(MeshBuilder& mb, const Wall& w, double s0, double s1, int nshop, int seed) {
    const double pw = 0.55, G0 = 0.5, G1 = 2.75, T0 = 2.85, T1 = 3.55, F0 = 3.6;
    rect(mb, w, s0, s1, FY, G0, 0.06, scale(A_DARK, 0.9));                          // the base under the glass
    block(mb, w, s0, s1, F0, A_SHOP, 0, 0.12, A_DARK);                                 // the frieze over the shops
    if (CLOSE) for (double x = s0 + 0.4; x < s1 - 0.3; x += 0.9) rect(mb, w, x - 0.22, x + 0.22, F0 + 0.16, A_SHOP - 0.16, 0.125, scale(A_TERRA, 0.75));     // its tiles
    const double bw = (s1 - s0) / nshop;
    for (int i = 0; i <= nshop; i++) {
        const double x = s0 + bw * i, a = i == 0 ? x : i == nshop ? x - pw : x - pw / 2, b = i == 0 ? x + pw : i == nshop ? x : x + pw / 2;
        block(mb, w, a, b, G0, F0, -0.3, 0.14, A_DARK);                                // (back to the glass: its sides are the reveals)
        if (CLOSE) rope(mb, w.W((a + b) / 2, 0, 0.2), 0.11, G0 + 0.1, F0 - 0.1, scale(A_TERRA, 0.8));
    }
    for (int i = 0; i < nshop; i++) {
        double a = s0 + bw * i + (i == 0 ? pw : pw / 2), b = s0 + bw * (i + 1) - (i == nshop - 1 ? pw : pw / 2);
        const double h = hash2(seed * 13 + i, 71);
        rect(mb, w, a, b, G0, G1, -0.25, shop_glass(h));                                 // the plate glass, set back
        rect(mb, w, a, b, T0, T1, -0.25, pane(K(0.12, 0.12, 0.11), 0.1, 0.4, h));        // the transom
        if (CLOSE) {
            rect(mb, w, a, b, G1, T0, -0.2, A_DARK);
            face(mb, w.W(a, G0, 0), w.W(b, G0, 0), w.W(b, G0, -0.25), w.W(a, G0, -0.25), scale(A_DARK, 1.2), UP);
            face(mb, w.W(a, T1, 0), w.W(b, T1, 0), w.W(b, T1, -0.25), w.W(a, T1, -0.25), scale(A_DARK, 0.6), UP * -1.0);
            rect(mb, w, a, b, T1, F0, -0.01, A_DARK);
        }
    }
}
// a pavilion's crest over the middle of a street face: a scallop shell rising from a plinth between scrolls, a pine cone
// on top; r the shell's radius
void crest(MeshBuilder& mb, const Wall& w, double s, double r) {
    const double y = A_PAV, d = 0.34, back = 0.0, pl = 0.3;
    block(mb, w, s - r * 1.5, s + r * 1.5, y, y + pl, back, d, A_STUCCO);
    scallop(mb, w, s, y + pl, r, back, d, A_TERRA);
    if (!CLOSE) return;
    scallop(mb, w, s, y + pl, r, back, back, A_TERRA);                       // its back
    for (int e = -1; e <= 1; e += 2) {                                       // the scrolls either side, curling down to the plinth
        const double X[] = {r * 0.95, r * 1.5, r * 1.8, r * 1.65, r * 1.25, r * 0.95}, Y[] = {pl, pl, pl + 0.3, pl + 0.55, pl + 0.6, pl + 0.4};
        double ss[8], yy[8]; ss[0] = s + e * r * 1.3; yy[0] = y + pl + 0.28;
        for (int i = 0; i < 6; i++) { ss[i + 1] = s + e * X[i]; yy[i + 1] = y + Y[i]; }
        ss[7] = ss[1]; yy[7] = yy[1];
        plaque(mb, w, ss, yy, 8, back, d, scale(A_TERRA, 0.95));
        finial(mb, w.W(s + e * r * 1.5, y + pl, d / 2), 0.1, 0.6, A_TERRA);
    }
    finial(mb, w.W(s, y + pl - 0.04 + r, d / 2), 0.15, 0.8, A_TERRA);
}
// a corner pavilion: stucco from the shops' band up between twisted columns, at its corners and either side of the middle
// bay of each street face, on lion heads; a tall window with a balconette in the middle under the coat of arms, a window
// either side and one under it, all of art glass; shells under the capitals, a frieze of herms and green-glazed panels, the
// cornice, urns over the columns and a shell crest over the middle
void pavilion(MeshBuilder& mb, const Pav& pv, int which) {
    const double pr = 0.25;                                               // how far it stands out of the walls
    P2 q[5] = {{pv.u0 - pr, pv.v0 - pr}, {pv.u1 + pr, pv.v0 - pr}, {pv.u1 + pr, pv.v1 + pr}, {pv.u0 - pr, pv.v1 + pr}, {pv.u0 - pr, pv.v0 - pr}};
    bool corner[4] = {false, false, false, false};
    for (int f = 0; f < 4; f++) {
        Wall w = wall(q[f].u, q[f].v, q[f + 1].u, q[f + 1].v);
        const bool south = f == 2, east = f == 1, west = f == 3, north = f == 0;
        // which faces are street fronts: south-east (Lawrence, Winthrop), south-west (Lawrence, and the alley's side), north-east (Winthrop, north)
        const bool street = (which == 0 && (south || east)) || (which == 1 && (south || west)) || (which == 2 && (east || north));
        if (!street) { rect(mb, w, 0, w.len, A_SHOP, A_PAV - 0.75, 0, scale(A_STUCCO, 0.95)); continue; }      // (inside the block, but for its returns)
        corner[f] = corner[(f + 1) % 4] = true;
        const double L = w.len, c = L / 2, b1 = 0.16 * L, sb = (c - b1) / 2;
        const bool wide = L > 8.6;
        Hole hs[4]; int nh = 0;
        hs[nh++] = Hole{c - 0.7, c + 0.7, 8.1, 10.8};                     // the tall window
        hs[nh++] = Hole{c - 0.5, c + 0.5, 4.9, 6.8};                      // the one under it
        hs[nh++] = Hole{sb - 0.45, sb + 0.45, 8.9, 10.6};                 // either side
        hs[nh++] = Hole{L - sb - 0.45, L - sb + 0.45, 8.9, 10.6};
        holed(mb, w, 0, L, A_SHOP, A_FRZ, hs, nh, A_STUCCO);
        rect(mb, w, 0, L, A_FRZ, A_PAV - 0.75, 0, A_STUCCO);
        face(mb, w.W(0, A_SHOP, 0), w.W(L, A_SHOP, 0), w.W(L, A_SHOP, -0.14), w.W(0, A_SHOP, -0.14), scale(A_STUCCO, 0.6), UP * -1.0);     // its soffit over the shops' frieze
        for (int i = 0; i < nh; i++) art_window(mb, w, hs[i], 0.22, i == 0 ? 6 : 4, i == 0 ? 8 : i == 1 ? 7 : 6, A_STUCCO);
        crest(mb, w, c, wide ? 1.05 : 0.85);
        if (!CLOSE) continue;
        // the tall window's frame of green and gold glaze, its balconette, the coat of arms over it
        block(mb, w, c - 0.86, c - 0.7, 8.1, 10.96, 0, 0.07, A_GREEN, false);
        block(mb, w, c + 0.7, c + 0.86, 8.1, 10.96, 0, 0.07, A_GREEN, false);
        block(mb, w, c - 0.86, c + 0.86, 10.8, 10.96, 0, 0.07, A_GREEN, false);
        balconette(mb, w, c, 8.1, 1.4);
        arms(mb, w, c, 11.05, 12.95);
        for (int i = 1; i < nh; i++) block(mb, w, hs[i].s0 - 0.08, hs[i].s1 + 0.08, hs[i].y0 - 0.12, hs[i].y0, 0, 0.08, scale(A_TERRA, 0.95));   // sills
        // the columns either side of the middle bay, on lion heads, under capitals
        for (int e = -1; e <= 1; e += 2) {
            const double x = c + e * b1;
            rope(mb, w.W(x, 0, 0.1), 0.15, A_SHOP + 0.05, A_CAP, A_TERRA);
            block(mb, w, x - 0.19, x + 0.19, A_SHOP - 0.34, A_SHOP + 0.05, 0, 0.32, scale(A_TERRA, 0.78));
            block(mb, w, x - 0.24, x + 0.24, A_CAP, A_FRZ, 0, 0.32, A_TERRA);
            block(mb, w, x - 0.16, x + 0.16, A_FRZ + 0.05, A_PAV - 0.8, 0, 0.2, scale(A_TERRA, 1.02));     // a herm in the frieze over it
            block(mb, w, x - 0.1, x + 0.1, A_PAV - 1.05, A_PAV - 0.8, 0.2, 0.27, scale(A_TERRA, 0.94));
        }
        // shells under the frieze, one to a bay; the frieze's panels of palmettes in green glaze; an architrave
        const double bx[3] = {sb, c, L - sb};
        for (int k = 0; k < 3; k++) {
            scallop(mb, w, bx[k] - 0.0, 13.08, 0.27, 0, 0.06, A_TERRA);
            for (int j = 0; j < 2; j++) { const double x = bx[k] + (j ? 1 : -1) * (k == 1 ? b1 * 0.55 : sb * 0.55); block(mb, w, x - 0.05, x + 0.05, A_CAP + 0.05, A_FRZ, 0, 0.1, A_TERRA); }   // drops
        }
        block(mb, w, 0, L, A_FRZ, A_FRZ + 0.08, 0, 0.12, A_TERRA);
        const double xs[4] = {0, c - b1, c + b1, L};
        for (int k = 0; k < 3; k++) {
            const double a = xs[k] + 0.3, b = xs[k + 1] - 0.3;
            rect(mb, w, a, b, A_FRZ + 0.16, A_PAV - 0.9, 0.04, A_GREEN);
            const int np = (int)((b - a) / 0.72);
            for (int i = 0; i < np; i++) {                                   // palmettes
                const double x = a + (b - a) * (i + 0.5) / np, yb = A_FRZ + 0.24, r = 0.26;
                for (int j = 0; j < 5; j++) { const double a0 = PI * (0.1 + 0.16 * j), a1 = PI * (0.1 + 0.16 * (j + 1)); tri(mb, w.W(x, yb, 0.06), w.W(x + r * m_cos(a0), yb + r * m_sin(a0), 0.06), w.W(x + r * m_cos(a1), yb + r * m_sin(a1), 0.06), scale(A_TERRA, j % 2 ? 0.86 : 1.0), w.n); }
            }
        }
        // urns over the middle bay's columns
        for (int e = -1; e <= 1; e += 2) finial(mb, w.W(c + e * b1, A_PAV, 0.26), 0.16, 1.0, A_TERRA);
    }
    // the corners' columns (where a street face ends), on lion heads, under capitals, an urn over each
    if (CLOSE) for (int k = 0; k < 4; k++) if (corner[k]) {
        const double u = q[k].u, v = q[k].v;
        const V3 at = P(u, v, 0);
        rope(mb, at, 0.19, A_SHOP + 0.05, A_CAP, A_TERRA);
        box(mb, u - 0.24, u + 0.24, v - 0.24, v + 0.24, A_SHOP - 0.34, A_SHOP + 0.05, scale(A_TERRA, 0.78), scale(A_TERRA, 0.8));
        box(mb, u - 0.28, u + 0.28, v - 0.28, v + 0.28, A_CAP, A_FRZ, A_TERRA, A_TERRA);
        finial(mb, P(u, v, A_PAV), 0.19, 1.2, A_TERRA);
    }
    // the cornice round its top, the roof over it
    const double py[8] = {A_PAV - 0.8, A_PAV - 0.8, A_PAV - 0.62, A_PAV - 0.45, A_PAV - 0.25, A_PAV - 0.08, A_PAV, A_PAV},
                 pd[8] = {0, 0.1, 0.16, 0.36, 0.42, 0.48, 0.48, 0};
    moulding(mb, q, 5, py, pd, 8, A_TERRA, false);
    face(mb, P(q[0].u, q[0].v, A_PAV), P(q[1].u, q[1].v, A_PAV), P(q[2].u, q[2].v, A_PAV), P(q[3].u, q[3].v, A_PAV), TAR, UP);
}
// the marquee over the entrance: its board on three faces, bulbs under it and round its edges, the name on a crest
void a_marquee(MeshBuilder& mb, double uc) {
    const double hw = 4.4, out = 4.3, y0 = 3.0, y1 = 4.7, v0 = AV;
    box(mb, uc - hw, uc + hw, v0, v0 + out, y0, y1, A_DARK, scale(A_DARK, 0.8));
    face(mb, P(uc - hw, v0, y0), P(uc + hw, v0, y0), P(uc + hw, v0 + out, y0), P(uc - hw, v0 + out, y0), scale(A_TERRA, 0.7), UP * -1.0);
    // the boards: white, lit, with the attraction in black
    const Wall fr = wall(uc + hw, v0 + out + 0.02, uc - hw, v0 + out + 0.02);         // the front, facing south
    rect(mb, fr, 0.3, 2 * hw - 0.3, y0 + 0.3, y1 - 0.22, 0, BOARD);
    for (int e = -1; e <= 1; e += 2) {
        const Wall en = e < 0 ? wall(uc - hw - 0.02, v0 + out, uc - hw - 0.02, v0) : wall(uc + hw + 0.02, v0, uc + hw + 0.02, v0 + out);
        rect(mb, en, 0.2, out - 0.3, y0 + 0.3, y1 - 0.22, 0, BOARD);
        if (CLOSE) letters(mb, en, out / 2 - 0.05, (y0 + y1) / 2 + 0.04, "DANCING", 0.5, 0.085, 1.4, K(0.08, 0.08, 0.08), 0.02);
    }
    if (CLOSE) {
        letters(mb, fr, hw, y1 - 0.56, "BEST DANCE MUSIC", 0.44, 0.075, 1.4, K(0.08, 0.08, 0.08), 0.02);
        letters(mb, fr, hw, y0 + 0.62, "IN AMERICA", 0.44, 0.075, 1.4, K(0.08, 0.08, 0.08), 0.02);
        // bulbs: round the board's edges and in rows under the soffit
        for (double x = 0.25; x < 2 * hw - 0.2; x += 0.45) { rect(mb, fr, x - 0.06, x + 0.06, y1 - 0.15, y1 - 0.03, 0.03, BULB); rect(mb, fr, x - 0.06, x + 0.06, y0 + 0.05, y0 + 0.17, 0.03, BULB); }
        for (double a = uc - hw + 0.5; a < uc + hw - 0.3; a += 0.7)
            for (double b = v0 + 0.6; b < v0 + out - 0.3; b += 0.7) face(mb, P(a - 0.07, b - 0.07, y0 - 0.02), P(a + 0.07, b - 0.07, y0 - 0.02), P(a + 0.07, b + 0.07, y0 - 0.02), P(a - 0.07, b + 0.07, y0 - 0.02), BULB, UP * -1.0);
    }
    // the crest on its front: a scrolled shield, plain (the ballroom's name stood on it in lights; the name is still in use and is
    // not lettered: docs/DATA.md, "Names and emblems still in use taken off")
    const double X[] = {-1.0, -1.0, -0.8, -0.55, -0.3, 0.0}, Y[] = {0.0, 0.55, 0.75, 0.85, 1.05, 1.15};
    double ss[16], yy[16]; int k = 0; const double cw = 2.6, cy = y1;
    ss[k] = hw; yy[k] = cy; k++;
    for (int i = 0; i < 6; i++) { ss[k] = hw + X[i] * cw; yy[k] = cy + Y[i]; k++; }
    for (int i = 4; i >= 0; i--) { ss[k] = hw - X[i] * cw; yy[k] = cy + Y[i]; k++; }
    const Wall cr = wall(uc + hw, v0 + out - 0.5, uc - hw, v0 + out - 0.5);
    fan(mb, cr, ss, yy, k, 0.06, K(0.55, 0.15, 0.12));
    fan(mb, cr, ss, yy, k, -0.06, K(0.55, 0.15, 0.12));
}
// the vertical sign: a tall blade standing out of the front, a word down both faces in bulbs, a scrolled crown over it (the word
// was the ballroom's name; BALLROOM stands in its place)
const double SIGN_Y0 = 6.1, SIGN_Y1 = 21.2, SIGN_TOP = 24.7;
void a_sign(MeshBuilder& mb, double uc) {
    const double t = 0.32, out0 = AV + 0.1, out1 = AV + 2.9, y0 = SIGN_Y0, y1 = SIGN_Y1;
    const Col FIELD = K(0.14, 0.12, 0.11);
    box(mb, uc - t, uc + t, out0, out1, y0, y1, FIELD, FIELD);
    face(mb, P(uc - t, out0, y0), P(uc + t, out0, y0), P(uc + t, out1, y0), P(uc - t, out1, y0), FIELD, UP * -1.0);
    for (int e = -1; e <= 1; e += 2) {
        const Wall f = e > 0 ? wall(uc + t, out0, uc + t, out1) : wall(uc - t, out1, uc - t, out0);     // the east face, the west
        // the crown: a pointed top with scrolls at its shoulders, and a smaller scroll under the blade
        const double X[] = {0.0, -0.06, 0.04, 0.0, 0.16, 0.34, 0.5}, Y[] = {0.0, 0.5, 0.9, 1.35, 1.75, 2.25, 2.6};
        double ss[16], yy[16]; int k = 0; const double L = out1 - out0;
        ss[k] = L / 2; yy[k] = y1; k++;
        for (int i = 0; i < 7; i++) { ss[k] = X[i] * L; yy[k] = y1 + Y[i]; k++; }
        for (int i = 5; i >= 0; i--) { ss[k] = L - X[i] * L; yy[k] = y1 + Y[i]; k++; }
        fan(mb, f, ss, yy, k, 0, scale(A_TERRA, 0.9));
        const double Xb[] = {0.15, 0.3, 0.5}, Yb[] = {0.0, -0.45, -0.7};
        double sb[8], yb[8]; int kb = 0; sb[kb] = L / 2; yb[kb] = y0; kb++;
        for (int i = 0; i < 3; i++) { sb[kb] = Xb[i] * L; yb[kb] = y0 + Yb[i]; kb++; }
        for (int i = 1; i >= 0; i--) { sb[kb] = L - Xb[i] * L; yb[kb] = y0 + Yb[i]; kb++; }
        fan(mb, f, sb, yb, kb, 0, scale(A_TERRA, 0.85));
        if (!CLOSE) { rect(mb, f, 0.4, L - 0.4, y0 + 0.8, y1 - 0.6, 0.02, rgb(0.85, 0.80, 0.66, 0.0)); continue; }
        // the letters, one under another, reading from the top
        const char* name[8] = {"B", "A", "L", "L", "R", "O", "O", "M"};
        for (int i = 0; i < 8; i++) letters(mb, f, L / 2, y1 - 1.185 - i * 1.826, name[i], 1.42, 0.21, 1.5, BULB, 0.04);      // (eight letters in the height the six had)
        // a border of bulbs and a line of red neon inside it
        for (double y = y0 + 0.3; y < y1 - 0.1; y += 0.5) { rect(mb, f, 0.12, 0.24, y, y + 0.12, 0.03, BULB); rect(mb, f, L - 0.24, L - 0.12, y, y + 0.12, 0.03, BULB); }
        rect(mb, f, 0.42, 0.5, y0 + 0.5, y1 - 0.3, 0.03, NEONRED); rect(mb, f, L - 0.5, L - 0.42, y0 + 0.5, y1 - 0.3, 0.03, NEONRED);
        rect(mb, f, 0.42, L - 0.42, y1 - 0.38, y1 - 0.3, 0.03, NEONRED); rect(mb, f, 0.42, L - 0.42, y0 + 0.5, y0 + 0.58, 0.03, NEONRED);
        for (int i = 0; i < 5; i++) rect(mb, f, L / 2 - 0.08, L / 2 + 0.08, y1 + 0.3 + i * 0.42, y1 + 0.42 + i * 0.42, 0.03, BULB);
    }
    finial(mb, P(uc, out0 + (out1 - out0) * 0.5, y1 + 2.55), 0.14, SIGN_TOP - y1 - 2.55, scale(A_TERRA, 0.9));
    // brackets tying it to the wall
    for (int k = 0; k < 3; k++) { double y = y0 + 1 + k * 6.5; box(mb, uc - 0.06, uc + 0.06, AV, out0 + 0.2, y, y + 0.12, IRON, IRON); }
}
// a steel fire escape down a wall from a door at `top`: landings and flights in zigzag, a railing
void fire_escape(MeshBuilder& mb, const Wall& w, double s, double top, int flights) {
    if (!CLOSE) return;
    const double dep = 1.1, wd = 3.2, fh = top / flights;
    for (int k = 0; k <= flights; k++) {
        const double y = top - k * fh;
        if (k < flights || y > 2.5) {                                     // a landing (none at the ground)
            block(mb, w, s - wd / 2, s + wd / 2, y - 0.08, y, 0, dep, IRON);
            rect(mb, w, s - wd / 2, s + wd / 2, y + 0.9, y + 0.95, dep, IRON);
            for (double x = s - wd / 2; x <= s + wd / 2 + 0.01; x += 0.8) rect(mb, w, x - 0.02, x + 0.02, y, y + 0.95, dep, IRON);
        }
        if (k < flights) {                                                // the flight down to the next landing
            const double ya = y, yb = y - fh, sa = (k % 2) ? s - wd / 2 + 0.3 : s + wd / 2 - 0.3, sb = (k % 2) ? s + wd / 2 - 0.3 : s - wd / 2 + 0.3;
            face(mb, w.W(sa, ya, dep * 0.2), w.W(sb, yb, dep * 0.2), w.W(sb, yb, dep * 0.8), w.W(sa, ya, dep * 0.8), scale(IRON, 1.3), UP);
            face(mb, w.W(sa, ya + 0.9, dep * 0.8), w.W(sb, yb + 0.9, dep * 0.8), w.W(sb, yb + 0.95, dep * 0.8), w.W(sa, ya + 0.95, dep * 0.8), IRON, w.n);
        }
    }
}
// the holes an aedicula stands in, and where the diamonds stop round it
void ae_holes(double s, Hole* cut, int& nc, Hole* skip, int& ns) {
    cut[nc++] = Hole{s - 1.25, s + 1.25, A_SHOP, AE_LO}; cut[nc++] = Hole{s - 0.75, s + 0.75, AE_LO, AE_HI};
    skip[ns++] = Hole{s - 1.75, s + 1.75, A_SHOP, 10.5}; skip[ns++] = Hole{s - 0.85, s + 0.85, 10.5, AE_HI + 0.85};
}

void aragon(MeshBuilder& mb) {
    const double SIGN_U = -4.2;                                          // the entrance, under the sign and the marquee
    if (!CLOSE) {
        box(mb, -AU, AU, -AV, AV, FY, A_COPE, A_BRICK, TAR);
        for (int i = 0; i < 3; i++) box(mb, A_PAVS[i].u0 - 0.25, A_PAVS[i].u1 + 0.25, A_PAVS[i].v0 - 0.25, A_PAVS[i].v1 + 0.25, A_SHOP, A_PAV + 0.9, A_STUCCO, A_STUCCO);
        box(mb, SIGN_U - 0.3, SIGN_U + 0.3, AV, AV + 2.9, SIGN_Y0, SIGN_TOP, rgb(0.80, 0.72, 0.55, 0.0), rgb(0.80, 0.72, 0.55, 0.0));
        box(mb, SIGN_U - 4.4, SIGN_U + 4.4, AV, AV + 4.3, 3.0, 4.7, rgb(0.85, 0.80, 0.66, 0.0), A_DARK);
        return;
    }
    // ---- the Lawrence front (south): from the south-east pavilion to the south-west one ----
    {
        const Wall w = wall(AU, AV, -AU, AV);                             // its way runs west (clockwise round the plan); s from the east corner
        auto S_ = [&](double u) { return AU - u; };                          // s at a u
        const double s0 = S_(A_PAVS[0].u0), s1 = S_(A_PAVS[1].u1);       // the wall between the pavilions
        const double sc = S_(SIGN_U);
        Hole cut[12], skip[12]; int nc = 0, ns = 0;                          // the openings; where the diamonds stop
        const double ae[2] = {S_(SIGN_U - 7.9), S_(SIGN_U + 7.9)};        // the aediculae either side of the entrance
        for (int i = 0; i < 2; i++) ae_holes(ae[i], cut, nc, skip, ns);
        const int n0 = nc;
        const double w1 = S_(SIGN_U + 3.9), w2 = S_(SIGN_U - 3.9), w3 = S_(6.8);
        const Hole small[4] = {{w1 - 0.5, w1 + 0.5, 6.0, 6.45}, {w2 - 0.5, w2 + 0.5, 6.0, 6.45}, {w3 - 0.45, w3 + 0.45, 5.8, 6.6}, {w3 - 0.4, w3 + 0.4, 9.4, 10.6}};
        for (int i = 0; i < 4; i++) { cut[nc++] = small[i]; skip[ns++] = small[i]; }
        skip[ns++] = Hole{sc - 0.5, sc + 0.5, SIGN_Y0 - 0.2, A_CORB};      // the sign's mount
        holed(mb, w, s0, s1, 3.6, A_CORB, cut, nc, A_BRICK);
        diaper(mb, w, s0, s1, A_SHOP + 0.12, A_CORB - 0.15, skip, ns, 0.3);
        for (int i = n0; i < nc; i++) art_window(mb, w, cut[i], 0.2, 3, i == nc - 1 ? 4 : 2, A_BRICK);
        for (int i = 0; i < 2; i++) aedicula(mb, w, ae[i]);
        // the ground floor, under the pavilions too: the entrance under the marquee, shops either side
        shopfront(mb, w, 0, sc - 4.3, 5, 1);
        shopfront(mb, w, sc + 4.3, w.len, 3, 2);
        const Hole door{sc - 3.7, sc + 3.7, 0, 2.9};
        holed(mb, w, sc - 4.3, sc + 4.3, FY, 3.6, &door, 1, A_DARK, 0.02);
        block(mb, w, sc - 4.3, sc + 4.3, 3.6, A_SHOP, 0, 0.12, A_DARK);
        window(mb, w, door, 0.9, 6, 1, pane(K(0.20, 0.17, 0.13), 0.0, 0.03, 0.5), A_DARK, BRONZE, 0.07);
        a_marquee(mb, SIGN_U);
        a_sign(mb, SIGN_U);
    }
    // ---- the Winthrop front (east): from the north-east pavilion south to the south-east one ----
    {
        const Wall w = wall(AU, -AV, AU, AV);                             // its way runs south; s from the north corner
        auto S_ = [&](double v) { return v + AV; };
        const double s0 = S_(A_PAVS[2].v1), s1 = S_(A_PAVS[0].v0);
        Hole cut[12], skip[12]; int nc = 0, ns = 0;
        const double ae[5] = {S_(13.0), S_(-1.5), S_(-8.5), S_(-15.5), S_(-22.0)};
        for (int i = 0; i < 5; i++) ae_holes(ae[i], cut, nc, skip, ns);
        holed(mb, w, s0, s1, 3.6, A_CORB, cut, nc, A_BRICK);
        diaper(mb, w, s0, s1, A_SHOP + 0.12, A_CORB - 0.15, skip, ns, 0.1);
        for (int i = 0; i < 5; i++) aedicula(mb, w, ae[i]);
        shopfront(mb, w, 0, w.len, 13, 3);
    }
    // ---- the west wall, on the alley against the 'L', and the north wall: common brick ----
    {
        const Wall w = wall(-AU, AV, -AU, -AV);                           // its way runs north; s from the south corner
        const double s0 = A_PAVS[1].v1 - A_PAVS[1].v0 + 0.25;
        Hole hs[8]; int nh = 0;
        const double ex[3] = {s0 + 9.0, s0 + 25.0, s0 + 41.0};            // the ballroom's exits, on its floor over the shops
        for (int i = 0; i < 3; i++) hs[nh++] = Hole{ex[i] - 0.8, ex[i] + 0.8, 5.0, 7.3};
        for (int i = 0; i < 4; i++) { double x = s0 + 4.5 + i * 13.5; hs[nh++] = Hole{x - 0.5, x + 0.5, 11.0, 12.2}; }
        holed(mb, w, s0, w.len, FY, A_CORB, hs, nh, A_COMMON);
        for (int i = 0; i < 9; i++) { const double x = s0 + 3.0 + i * 6.3; if (x < w.len - 1.0) block(mb, w, x - 0.45, x + 0.45, 0.6, A_CORB - 0.4, 0, 0.3, scale(A_COMMON, 1.06)); }
        block(mb, w, s0, w.len, A_CORB - 0.9, A_CORB - 0.4, 0, 0.18, scale(A_COMMON, 1.1));
        for (int i = 0; i < 3; i++) window(mb, w, hs[i], 0.15, 2, 1, K(0.24, 0.18, 0.13), A_COMMON, IRON, 0.04);
        for (int i = 3; i < nh; i++) window(mb, w, hs[i], 0.2, 1, 2, pane(DARKGLASS, 0.5, 1.0, hash2(9, i)), A_COMMON, IRON, 0.035);
        for (int i = 0; i < 3; i++) fire_escape(mb, w, ex[i], 5.0, 2);
        const Wall n = wall(-AU, -AV, AU, -AV);                           // the north wall: its way runs east
        Hole hn[4]; int nn = 0;
        for (int i = 0; i < 3; i++) { double x = 8 + i * 13; hn[nn++] = Hole{x - 1.0, x + 1.0, 0, 2.6}; }
        const double nl = n.len - (A_PAVS[2].u1 - A_PAVS[2].u0) - 0.25;
        holed(mb, n, 0, nl, FY, A_CORB, hn, nn, A_COMMON);
        for (int i = 0; i < 6; i++) { const double x = 1.6 + i * 6.4; if (x < nl - 1.0) block(mb, n, x - 0.45, x + 0.45, 0.6, A_CORB - 0.4, 0, 0.3, scale(A_COMMON, 1.06)); }
        block(mb, n, 0, nl, A_CORB - 0.9, A_CORB - 0.4, 0, 0.18, scale(A_COMMON, 1.1));
        for (int i = 0; i < nn; i++) window(mb, n, hn[i], 0.15, 2, 1, K(0.24, 0.18, 0.13), A_COMMON, IRON, 0.05);
    }
    // ---- the walls' top: a band of headers, a table of stepped corbels, the tile coping; the roof inside, a shallow vault ----
    {
        const P2 path[5] = {{-AU, -AV}, {AU, -AV}, {AU, AV}, {-AU, AV}, {-AU, -AV}};
        const double py[8] = {A_CORB, A_CORB, A_CORB + 0.15, A_CORB + 0.15, A_COPE - 0.38, A_COPE - 0.38, A_COPE - 0.22, A_COPE - 0.22},
                     pd[8] = {0, 0.1, 0.1, 0.04, 0.04, 0.24, 0.24, 0};
        moulding(mb, path, 5, py, pd, 8, scale(A_BRICK, 1.05), false);
        const double cy[5] = {A_COPE - 0.22, A_COPE - 0.22, A_COPE - 0.08, A_COPE, A_COPE}, cd[5] = {0, 0.3, 0.3, 0.1, -0.4};
        moulding(mb, path, 5, cy, cd, 5, A_TILE, false);
        // the stepped corbels under the table, along the street fronts
        for (int f = 1; f <= 2; f++) {
            const Wall w = wall(path[f].u, path[f].v, path[f + 1].u, path[f + 1].v);
            for (double x = 0.35; x < w.len - 0.25; x += 0.55) {
                block(mb, w, x - 0.15, x + 0.15, A_CORB + 0.22, A_COPE - 0.38, 0, 0.12, scale(A_BRICK, 0.92), false);
                block(mb, w, x - 0.08, x + 0.08, A_CORB + 0.4, A_COPE - 0.38, 0.12, 0.2, scale(A_BRICK, 0.96));
            }
        }
        // the parapet's inner face and the roof: a low vault from wall to wall, its crown along the building
        const double ri = 0.4, rise = 2.0, ry = A_COPE - 1.6; const int nseg = 8;     // (hidden from the street behind the parapets)
        for (int k = 0; k < nseg; k++) {
            double a0 = -AU + ri + (2 * (AU - ri)) * k / nseg, a1 = -AU + ri + (2 * (AU - ri)) * (k + 1) / nseg;
            auto hy = [&](double u) { double x = u / (AU - ri); return ry + rise * (1 - x * x); };
            face(mb, P(a0, -AV + ri, hy(a0)), P(a1, -AV + ri, hy(a1)), P(a1, AV - ri, hy(a1)), P(a0, AV - ri, hy(a0)), scale(TAR, 1.0 + 0.04 * (k % 2)), UP + E * ((hy(a0) - hy(a1)) / (a1 - a0)));
            for (int e = -1; e <= 1; e += 2) {
                const double v = e * (AV - ri);
                face(mb, P(a0, v, ry), P(a1, v, ry), P(a1, v, hy(a1)), P(a0, v, hy(a0)), A_COMMON, S * -(double)e);
            }
        }
        for (int e = -1; e <= 1; e += 2)
            face(mb, P(-AU, e * AV, ry), P(AU, e * AV, ry), P(AU, e * (AV - ri), ry), P(-AU, e * (AV - ri), ry), TAR, UP);
        face(mb, P(-AU, -AV, ry), P(-AU + ri, -AV, ry), P(-AU + ri, AV, ry), P(-AU, AV, ry), TAR, UP);
        face(mb, P(AU - ri, -AV, ry), P(AU, -AV, ry), P(AU, AV, ry), P(AU - ri, AV, ry), TAR, UP);
    }
    for (int i = 0; i < 3; i++) pavilion(mb, A_PAVS[i], i);
}
}   // namespace

// ============================================================================================================================
// The Uptown National Bank building
// ============================================================================================================================
namespace {
// Heights: the base's three storeys (the banking room's tall windows over bronze spandrels on a granite plinth, the third
// storey, a frieze, the Greek-key band and its cornice), then two orders of four storeys either side of the frieze storey
// of 1924 and the band of its old cornice, the deep crowning cornice of 1928 over the second.
const double B_PL = 1.0, B_G = 4.9, B_LIN = 5.5, B_W2 = 5.9, B_W2T = 9.3, B_SP = 9.95, B_W3T = 12.0, B_KEY = 13.4, B_TOP = 14.6;
const double FL = 3.65, O1 = B_TOP, O1T = O1 + 4 * FL, F8 = O1T, F8T = F8 + 3.95, O2 = F8T + 0.85, O2T = O2 + 4 * FL;
const double CORN0 = O2T, CORN1 = O2T + 1.75, ROOF = CORN1 + 0.3;
const Col B_TC = K(0.87, 0.86, 0.81), B_TC2 = K(0.83, 0.82, 0.77), B_GRAN = K(0.37, 0.39, 0.37), B_BRICK = K(0.70, 0.60, 0.45);
// the plan in the frame: the Lawrence front (north), the corner's quarter round, Broadway's diagonal (west), Clifton (east)
const double RN = -28.7, RE = 22.25;                                         // the north and east fronts
const P2 OC = {-14.18, -20.2}; const double RR = 8.5;                         // the corner's centre and radius
const P2 SB = {-0.66, 28.49}, SE_ = {22.24, 23.64};                          // the lot's south corners, on Broadway and on Clifton
const double A0 = 154.8 * PI / 180, A1 = 1.5 * PI;                           // the quarter round, from Broadway to Lawrence
// where the tower's wings meet the court, and its south wall (2.5 m behind the lot's line)
const P2 TI = {-0.79, -11.7}, TBI = {15.33, 22.54}, TBW = {-1.76, 26.16};
P2 arcp(double a, double r = RR) { return P2{OC.u + r * m_cos(a), OC.v + r * m_sin(a)}; }

// the windows' glass: offices (a few lit at night), the banking room (lit), the shops (lit at dusk)
Col office(double h) { return pane(GLASS, 0.62, 1.3, h); }
// a pilaster of the orders: fluted, an Ionic capital with its volutes
void pilaster(MeshBuilder& mb, const Wall& w, double s, double y0, double y1, double hw) {
    const double pr = 0.22, ch = 0.62;
    block(mb, w, s - hw, s + hw, y0, y1 - ch, 0, pr, B_TC, false);
    if (CLOSE) for (int k = 1; k < 5; k++) { double x = s - hw + 2 * hw * k / 5; rect(mb, w, x - 0.045, x + 0.045, y0 + 0.4, y1 - ch - 0.25, pr + 0.005, scale(B_TC, 0.80)); }
    block(mb, w, s - hw - 0.18, s + hw + 0.18, y1 - ch, y1, 0, pr + 0.14, scale(B_TC, 1.03));
    if (CLOSE) for (int e = -1; e <= 1; e += 2) block(mb, w, s + e * (hw + 0.05) - 0.17, s + e * (hw + 0.05) + 0.17, y1 - ch + 0.05, y1 - 0.2, pr + 0.14, pr + 0.2, scale(B_TC, 0.92), false);
}
// One straight run of the tower's street fronts: its columns of windows, single or paired, its pilasters, the spandrels'
// reliefs, from the base's top to the crowning cornice; `pil` the pilasters' places, `win` the windows' middles
void shaft(MeshBuilder& mb, const Wall& w, double s0, double s1, const double* pil, int np, const double* win, int nw, int seed) {
    const double ww = 1.36, ww8 = 1.2;
    Hole hs[160]; int nh = 0;
    for (int k = 0; k < 4 && nh < 150; k++) for (int i = 0; i < nw; i++) { double y = O1 + k * FL; hs[nh++] = Hole{win[i] - ww / 2, win[i] + ww / 2, y + 0.85, y + 3.05}; }
    for (int i = 0; i < nw && nh < 150; i++) hs[nh++] = Hole{win[i] - ww8 / 2, win[i] + ww8 / 2, F8 + 0.85, F8 + 2.85};
    for (int k = 0; k < 4 && nh < 150; k++) for (int i = 0; i < nw; i++) { double y = O2 + k * FL; hs[nh++] = Hole{win[i] - ww / 2, win[i] + ww / 2, y + 0.85, y + 3.05}; }
    holed(mb, w, s0, s1, B_TOP, CORN0, hs, nh, B_TC);
    for (int i = 0; i < nh; i++) window(mb, w, hs[i], 0.24, 2, 2, office(hash2(seed + i * 7, i % 13)), B_TC, K(0.56, 0.54, 0.50), 0.045);
    if (!CLOSE) return;
    for (int i = 0; i < np; i++) { pilaster(mb, w, pil[i], O1, O1T, 0.68); pilaster(mb, w, pil[i], O2, O2T, 0.68); }
    // the spandrels under the windows within each order, a relief in each; the frieze storey's panels between its windows
    for (int i = 0; i < nw; i++) {
        for (int k = 1; k < 4; k++) { relief(mb, w, win[i], O1 + k * FL + 0.42, 0.5, 0.26, B_TC2); relief(mb, w, win[i], O2 + k * FL + 0.42, 0.5, 0.26, B_TC2); }
        rect(mb, w, win[i] - ww / 2, win[i] + ww / 2, O1 + 0.08, O1 + 0.75, 0.02, B_TC2);
    }
    for (int i = 0; i + 1 < nw; i++) {
        double x = (win[i] + win[i + 1]) / 2;
        if (win[i + 1] - win[i] > 2.4) relief(mb, w, x, F8 + 1.85, 0.48, 0.58, B_TC2, 0.02);
    }
}
// the run of the base along one front: the plinth, the shops' openings, over them the banking room's tall windows and the
// third storey's in one opening with a bronze spandrel between, the rustication; `bc`, `bw` the openings' middles and
// widths (the door at index `door`, down to the walk)
void base_run(MeshBuilder& mb, const Wall& w, double s0, double s1, const double* bc, const double* bw, int nb, int seed, int door = -1) {
    Hole hs[32]; int nh = 0;
    for (int i = 0; i < nb && nh < 30; i++) {
        hs[nh++] = Hole{bc[i] - bw[i] / 2, bc[i] + bw[i] / 2, i == door ? 0.0 : B_PL, B_G};
        hs[nh++] = Hole{bc[i] - bw[i] / 2, bc[i] + bw[i] / 2, B_W2, B_W3T};
    }
    holed(mb, w, s0, s1, B_PL, B_TOP, hs, nh, B_TC);
    // the granite plinth, broken by a door
    {
        double s = s0;
        for (int i = 0; i < nb; i++) if (i == door) { rect(mb, w, s, bc[i] - bw[i] / 2, FY, B_PL, 0.1, B_GRAN); s = bc[i] + bw[i] / 2; }
        rect(mb, w, s, s1, FY, B_PL, 0.1, B_GRAN);
        face(mb, w.W(s0, B_PL, 0), w.W(s1, B_PL, 0), w.W(s1, B_PL, 0.1), w.W(s0, B_PL, 0.1), scale(B_GRAN, 1.2), UP);
    }
    for (int i = 0; i < nb; i++) {
        const double a = bc[i] - bw[i] / 2, b = bc[i] + bw[i] / 2, hh = hash2(seed, i);
        // the shop (or the door): plate glass in bronze, set back
        const bool dr = i == door;
        window(mb, w, hs[2 * i], dr ? 0.8 : 0.3, dr ? 2 : (int)(bw[i] / 1.3) + 1, 1, dr ? pane(K(0.22, 0.17, 0.12), 0.0, 0.05, hh) : shop_glass(hh), B_TC, BRONZE, 0.06);
        block(mb, w, a - 0.12, b + 0.12, B_G, B_LIN, 0, 0.16, BRONZE);
        const Col hall = hash2(seed + 9, i) < 0.5 ? pane(GLASS, 0.06, 0.2, hh) : pane(GLASS, 1.0, 0, hh);        // (night lights in about half the banking room's windows)
        if (!CLOSE) { rect(mb, w, a, b, B_W2, B_W2T, 0.04, hall); rect(mb, w, a, b, B_SP + 0.1, B_W3T, 0.04, office(hh)); continue; }
        // the tall opening: its reveals, the banking room's glass, the bronze spandrel and the third storey's glass over it
        const double in = 0.3, d = -in;
        face(mb, w.W(a, B_W2, 0), w.W(a, B_W3T, 0), w.W(a, B_W3T, d), w.W(a, B_W2, d), scale(B_TC, 0.78), w.t);
        face(mb, w.W(b, B_W2, 0), w.W(b, B_W3T, 0), w.W(b, B_W3T, d), w.W(b, B_W2, d), scale(B_TC, 0.78), w.t * -1.0);
        face(mb, w.W(a, B_W3T, 0), w.W(b, B_W3T, 0), w.W(b, B_W3T, d), w.W(a, B_W3T, d), scale(B_TC, 0.6), UP * -1.0);
        face(mb, w.W(a, B_W2, 0), w.W(b, B_W2, 0), w.W(b, B_W2, d), w.W(a, B_W2, d), scale(B_TC, 1.02), UP);
        rect(mb, w, a, b, B_W2, B_W2T, d, hall);
        rect(mb, w, a, b, B_SP + 0.1, B_W3T, d, office(hash2(seed + 5, i)));
        rect(mb, w, a, b, B_W2T, B_SP + 0.1, d + 0.03, BRONZE);
        for (double x = a + 0.35; x < b - 0.2; x += 0.7) relief(mb, w, x, (B_W2T + B_SP) / 2 + 0.05, 0.22, 0.2, scale(BRONZE, 1.3), d + 0.03);
        const int nc = (int)(bw[i] / 0.75) + 1; const Col bar = scale(BRONZE, 0.9);
        for (int k = 1; k < nc; k++) { const double x = a + (b - a) * k / nc; rect(mb, w, x - 0.035, x + 0.035, B_W2, B_W2T, d + 0.02, bar); }
        for (int k = 1; k < 3; k++) { const double y = B_W2 + (B_W2T - B_W2) * k / 3; rect(mb, w, a, b, y - 0.03, y + 0.03, d + 0.02, bar); }
        if (bw[i] > 3) block(mb, w, bc[i] - 0.25, bc[i] + 0.25, B_SP + 0.1, B_W3T, d, 0, B_TC);
        rect(mb, w, a, b, (B_SP + B_W3T) / 2 + 0.05 - 0.03, (B_SP + B_W3T) / 2 + 0.05 + 0.03, d + 0.02, bar);
    }
    if (!CLOSE) return;
    // the rustication's channels across the piers, between the openings
    for (double y = B_PL + 0.62; y < B_KEY - 0.2; y += 0.62) {
        double iv[32][2]; int k = 0;
        for (int i = 0; i < nh; i++) if (y > hs[i].y0 - 0.05 && y < hs[i].y1 + 0.05) { iv[k][0] = hs[i].s0; iv[k][1] = hs[i].s1; k++; }
        for (int i = 1; i < k; i++) for (int j = i; j > 0 && iv[j][0] < iv[j - 1][0]; j--) { double t0 = iv[j][0], t1 = iv[j][1]; iv[j][0] = iv[j - 1][0]; iv[j][1] = iv[j - 1][1]; iv[j - 1][0] = t0; iv[j - 1][1] = t1; }
        double x = s0;
        for (int i = 0; i <= k; i++) {
            const double e = i < k ? iv[i][0] - 0.05 : s1;
            if (e - x > 0.15) rect(mb, w, x, e, y - 0.035, y + 0.035, 0.01, scale(B_TC, 0.74));
            if (i < k) x = m_max(x, iv[i][1] + 0.05);
        }
    }
}
// the bank's name on its frieze, over the corner and along both fronts
void bank_name(MeshBuilder& mb, const Wall& w, double s, const char* str) {
    if (!CLOSE) return;
    letters(mb, w, s, (B_W3T + B_KEY) / 2 + 0.02, str, 0.82, 0.13, 1.5, K(0.16, 0.14, 0.11), 0.03);
}
// the painted sign on the tower's blank south wall, as the c. 1959 photograph from the 'L' shows it: a dark green field,
// UPTOWN and NATIONAL across its top, BANK down its side, an oval with LOANS
void painted_sign(MeshBuilder& mb, const Wall& w) {
    const double s0 = 0.9, s1 = w.len - 4.0, y0 = 27.0, y1 = 45.5;                // (its column of windows at the west end, beside it)
    const Col GREEN = K(0.12, 0.27, 0.18), WHITE = K(0.86, 0.85, 0.80), CREAM = K(0.86, 0.80, 0.62), RED = K(0.62, 0.12, 0.10);
    rect(mb, w, s0, s1, y0, y1, 0.02, GREEN);
    if (!CLOSE) return;
    const double cx = (s0 + s1) / 2;
    letters(mb, w, cx, y1 - 1.9, "UPTOWN", 2.6, 0.42, 1.3, WHITE, 0.04);
    letters(mb, w, cx + 1.0, y1 - 4.7, "NATIONAL", 1.6, 0.28, 1.3, WHITE, 0.04);
    const char* bank[4] = {"B", "A", "N", "K"};
    for (int i = 0; i < 4; i++) letters(mb, w, s1 - 1.6, y1 - 8.0 - i * 2.9, bank[i], 2.3, 0.4, 1.3, WHITE, 0.04);
    // the oval: cream, LOANS in red across it
    const double oc = cx - 1.6, oy = y0 + 6.6, rx = 4.6, ry = 4.2;
    for (int k = 0; k < 20; k++) {
        double a0 = 2 * PI * k / 20, a1 = 2 * PI * (k + 1) / 20;
        tri(mb, w.W(oc, oy, 0.03), w.W(oc + rx * m_cos(a0), oy + ry * m_sin(a0), 0.03), w.W(oc + rx * m_cos(a1), oy + ry * m_sin(a1), 0.03), CREAM, w.n);
    }
    letters(mb, w, oc, oy + 1.4, "OFFERS", 0.6, 0.1, 1.4, K(0.15, 0.15, 0.14), 0.05);
    letters(mb, w, oc, oy, "LOANS", 1.5, 0.27, 1.3, RED, 0.05);
    letters(mb, w, oc, oy - 1.6, "AUTO PERSONAL HOME", 0.48, 0.08, 1.4, K(0.15, 0.15, 0.14), 0.05);
    rect(mb, w, s0, s1, y0, y0 + 1.1, 0.03, K(0.85, 0.84, 0.80));
    letters(mb, w, cx, y0 + 0.55, "RESOURCES OVER 70 MILLION", 0.55, 0.09, 1.4, GREEN, 0.05);
}

void bank(MeshBuilder& mb) {
    // the plan's points, clockwise from the lot's south corner on Broadway: the Broadway front north, the quarter round, the
    // Lawrence front east, the Clifton front south, the lot's south line back west
    P2 base[40]; int nb = 0;
    base[nb++] = SB;
    const P2 ft = arcp(A0);
    base[nb++] = ft;
    const int NA = 10;                                                    // the quarter round in ten faces
    for (int k = 1; k <= NA; k++) base[nb++] = arcp(A0 + (A1 - A0) * k / NA);
    base[nb++] = P2{RE, RN}; base[nb++] = SE_; base[nb++] = SB;
    // the corner's faces, as walls
    Wall arc[NA];
    for (int k = 0; k < NA; k++) arc[k] = wall(base[1 + k].u, base[1 + k].v, base[2 + k].u, base[2 + k].v);
    const Wall wB = wall(SB.u, SB.v, ft.u, ft.v), wL = wall(base[1 + NA].u, base[1 + NA].v, RE, RN), wC = wall(RE, RN, SE_.u, SE_.v), wS = wall(SE_.u, SE_.v, SB.u, SB.v);
    // Broadway's front: s from the south (its way runs north). From the corner: a plain run of three single windows, four
    // bays of paired windows between pilasters, a plain run of three at the south end (the main door under them)
    const double LB = wB.len;                                             // 49.8
    const double TB = length(P(TBW.u, TBW.v, 0) - P(SB.u, SB.v, 0));       // where the tower's south wall stands back from the lot's corner
    auto fromN = [&](double x) { return LB - x; };                          // s from the corner's end
    if (!CLOSE) {
        // far off: the base and the tower's two wings, with rows of windows
        P2 tw[16]; int nt = 0;
        tw[nt++] = TBW; tw[nt++] = ft;
        for (int k = 1; k <= NA; k++) tw[nt++] = base[1 + k];
        tw[nt++] = P2{RE, RN}; tw[nt++] = P2{RE, TI.v}; tw[nt++] = TI; tw[nt++] = TBI; tw[nt++] = TBW;
        for (int i = 0; i + 1 < nb; i++) { Wall w = wall(base[i].u, base[i].v, base[i + 1].u, base[i + 1].v); rect(mb, w, 0, w.len, FY, B_TOP, 0, B_TC); }
        for (int i = 0; i + 1 < nt; i++) {
            Wall w = wall(tw[i].u, tw[i].v, tw[i + 1].u, tw[i + 1].v);
            const bool back = i >= nt - 4;
            rect(mb, w, 0, w.len, B_TOP, ROOF, 0, back ? B_BRICK : B_TC);
            if (w.len > 4) for (int r = 0; r < 6; r++) {
                const double y = O1 + 0.9 + r * 2 * FL + (r >= 2 ? 0.8 : 0);
                for (double x = 1.0; x < w.len - 1.0; x += 3.2) rect(mb, w, x, x + 1.4, y, y + 2.2, 0.05, office(hash2(i * 31 + r, (int)x)));
            }
        }
        for (int i = 1; i + 1 < nb; i++) tri(mb, P(base[0].u, base[0].v, B_TOP), P(base[i].u, base[i].v, B_TOP), P(base[i + 1].u, base[i + 1].v, B_TOP), TAR, UP);
        for (int i = 0; i + 1 < nt; i++) if (i != nt - 4 && i != nt - 3) tri(mb, P(TI.u, TI.v, ROOF), P(tw[i].u, tw[i].v, ROOF), P(tw[i + 1].u, tw[i + 1].v, ROOF), TAR, UP);
        return;
    }
    // ---- the base ----
    {
        double bc[16], bw[16]; int n = 0;
        const double singles[3] = {1.9, 5.2, 8.5};
        for (int i = 0; i < 3; i++) { bc[n] = fromN(singles[i]); bw[n++] = 1.9; }
        for (int i = 0; i < 4; i++) { bc[n] = fromN(14.35 + 6.4 * i); bw[n++] = 4.2; }
        bc[n] = fromN(39.6); bw[n++] = 1.9; bc[n] = fromN(43.0); bw[n++] = 3.0; bc[n] = fromN(46.6); bw[n++] = 1.9;
        base_run(mb, wB, 0, LB, bc, bw, n, 11, 8);
        // the main door: a bronze surround with a cartouche over it
        const double dc = fromN(43.0);
        block(mb, wB, dc - 1.9, dc + 1.9, B_G, B_LIN + 0.8, 0, 0.25, BRONZE);
        relief(mb, wB, dc, B_LIN + 1.2, 0.6, 0.55, scale(BRONZE, 1.25), 0.1);
        bank_name(mb, wB, fromN(25.0), "UPTOWN NATIONAL BANK");
    }
    {
        double bc[12], bw[12]; int n = 0;
        const double singles[3] = {1.9, 5.2, 8.5};
        for (int i = 0; i < 3; i++) { bc[n] = singles[i]; bw[n++] = 1.9; }
        for (int i = 0; i < 3; i++) { bc[n] = 14.35 + 6.4 * i; bw[n++] = 4.2; }
        bc[n] = 33.7; bw[n++] = 1.9;
        base_run(mb, wL, 0, wL.len, bc, bw, n, 12);
        bank_name(mb, wL, 20.0, "UPTOWN NATIONAL BANK");
    }
    for (int k = 0; k < NA; k++) {                                        // the corner: an opening in every other face
        double bc[1] = {arc[k].len / 2}, bw[1] = {arc[k].len - 0.5};
        bw[0] = arc[k].len - 0.36;                                       // (a single, a pair, a single: as the shaft's windows over them)
        base_run(mb, arc[k], 0, arc[k].len, bc, bw, k == 1 || k == 4 || k == 5 || k == 8 ? 1 : 0, 20 + k);
    }
    {
        // Clifton's front: the base's back, plainer; and the party wall on the south, plain
        double bc[8], bw[8]; int n = 0;
        for (int i = 0; i < 6; i++) { bc[n] = 5.0 + i * 7.8; bw[n++] = i == 2 ? 2.4 : 1.9; }
        base_run(mb, wC, 0, wC.len, bc, bw, n, 13, 2);
        holed(mb, wS, 0, wS.len, FY, B_TOP, nullptr, 0, B_BRICK);
    }
    // the Greek key and the cornice over the base, round all its fronts
    {
        const double py[9] = {B_KEY, B_KEY, B_KEY + 0.62, B_KEY + 0.62, B_TOP - 0.18, B_TOP, B_TOP, B_TOP + 0.5, B_TOP + 0.5}, pd[9] = {0, 0.05, 0.05, 0.2, 0.42, 0.42, 0.1, 0.1, 0};
        moulding(mb, base, nb - 1, py, pd, 9, B_TC);
        // the key's pattern: a fret of small dark bars along the band
        for (int i = 0; i + 1 < nb - 1; i++) {
            Wall w = wall(base[i].u, base[i].v, base[i + 1].u, base[i + 1].v);
            for (double x = 0.15; x < w.len - 0.5; x += 0.62) {
                rect(mb, w, x, x + 0.08, B_KEY + 0.1, B_KEY + 0.52, 0.055, scale(B_TC, 0.62));
                rect(mb, w, x, x + 0.42, B_KEY + 0.44, B_KEY + 0.52, 0.055, scale(B_TC, 0.62));
                rect(mb, w, x + 0.34, x + 0.42, B_KEY + 0.22, B_KEY + 0.44, 0.055, scale(B_TC, 0.62));
                rect(mb, w, x + 0.18, x + 0.42, B_KEY + 0.18, B_KEY + 0.26, 0.055, scale(B_TC, 0.62));
            }
        }
        // the base's roof: over the court, and under the tower
        for (int i = 1; i + 1 < nb - 1; i++) tri(mb, P(base[0].u, base[0].v, B_TOP + 0.5), P(base[i].u, base[i].v, B_TOP + 0.5), P(base[i + 1].u, base[i + 1].v, B_TOP + 0.5), K(0.36, 0.35, 0.33), UP);
    }
    // ---- the tower: its street fronts ----
    const double singles[3] = {1.9, 5.2, 8.5};
    {
        double win[16], pil[8]; int nw = 0, np = 0;
        for (int i = 0; i < 3; i++) win[nw++] = fromN(singles[i]);
        for (int i = 0; i < 5; i++) pil[np++] = fromN(11.15 + 6.4 * i);
        for (int i = 0; i < 4; i++) { double c = fromN(14.35 + 6.4 * i); win[nw++] = c - 1.1; win[nw++] = c + 1.1; }
        const double south[3] = {39.6, 42.6, 45.6};
        for (int i = 0; i < 3; i++) win[nw++] = fromN(south[i]);
        shaft(mb, wB, TB, LB, pil, np, win, nw, 100);
    }
    {
        double win[16], pil[8]; int nw = 0, np = 0;
        for (int i = 0; i < 3; i++) win[nw++] = singles[i];
        for (int i = 0; i < 4; i++) pil[np++] = 11.15 + 6.4 * i;
        for (int i = 0; i < 3; i++) { double c = 14.35 + 6.4 * i; win[nw++] = c - 1.1; win[nw++] = c + 1.1; }
        win[nw++] = 33.7;
        shaft(mb, wL, 0, wL.len, pil, np, win, nw, 200);
    }
    for (int k = 0; k < NA; k++) {                                        // the quarter round: two pilasters of its own, windows between and beside
        double win[1] = {arc[k].len / 2}, pil[1] = {arc[k].len / 2};
        const bool p = k == 3 || k == 6, wi = !p && k != 0 && k != NA - 1;
        shaft(mb, arc[k], 0, arc[k].len, pil, p ? 1 : 0, win, wi ? 1 : 0, 300 + k * 11);
    }
    {
        // the Lawrence wing's east end, on Clifton: three bays of paired windows, its corners plain; a fire escape
        const Wall w = wall(RE, RN, RE, TI.v);
        double win[6] = {3.0, 4.5, 7.75, 9.25, 12.5, 14.0};
        shaft(mb, w, 0, w.len, nullptr, 0, win, 6, 400);
        const Wall& f = w;
        // its fire escape: a landing at every floor from the fourth up, flights between, ending over the base's roof
        for (int k = 0; k < 9; k++) {
            const double y = (k < 4 ? O1 + k * FL : k == 4 ? F8 : O2 + (k - 5) * FL) + 0.85;
            block(mb, f, 6.6, 10.4, y - 0.08, y, 0, 1.0, IRON);
            rect(mb, f, 6.6, 10.4, y + 0.9, y + 0.95, 1.0, IRON);
            if (k < 8) {
                const double yn = (k + 1 < 4 ? O1 + (k + 1) * FL : k + 1 == 4 ? F8 : O2 + (k - 4) * FL) + 0.85;
                const double sa = k % 2 ? 7.0 : 10.0, sb = k % 2 ? 10.0 : 7.0;
                face(mb, f.W(sa, y, 0.2), f.W(sb, yn, 0.2), f.W(sb, yn, 0.8), f.W(sa, y, 0.8), scale(IRON, 1.3), UP);
            }
        }
    }
    // ---- the tower's back: the court's faces and the south wall, tan common brick ----
    {
        const P2 back[4] = {{RE, TI.v}, TI, TBI, TBW};
        for (int i = 0; i < 3; i++) {
            const Wall w = wall(back[i].u, back[i].v, back[i + 1].u, back[i + 1].v);
            const bool south = i == 2;
            Hole hs[120]; int nh = 0;
            if (!south) {
                const int cols = (int)(w.len / 3.3);
                for (int r = 0; r < 9; r++) {
                    const double y = r < 4 ? O1 + r * FL : r == 4 ? F8 : O2 + (r - 5) * FL;
                    for (int c = 0; c < cols && nh < 118; c++) { double x = (c + 0.5) * w.len / cols; hs[nh++] = Hole{x - 0.6, x + 0.6, y + 0.9, y + 2.95}; }
                }
            } else {
                for (int r = 0; r < 9; r++) { const double y = r < 4 ? O1 + r * FL : r == 4 ? F8 : O2 + (r - 5) * FL; hs[nh++] = Hole{w.len - 2.9, w.len - 2.2, y + 1.2, y + 2.4}; }
            }
            holed(mb, w, 0, w.len, B_TOP, ROOF, hs, nh, B_BRICK);
            for (int k = 0; k < nh; k++) window(mb, w, hs[k], 0.12, 1, 2, office(hash2(600 + i * 97, k)), B_BRICK, K(0.25, 0.23, 0.2), 0.04);
            // a stone coping over it
            const double py[4] = {ROOF - 0.35, ROOF - 0.35, ROOF + 0.1, ROOF + 0.1}, pd[4] = {0, 0.08, 0.08, 0};
            const P2 pp[2] = {back[i], back[i + 1]};
            moulding(mb, pp, 2, py, pd, 4, B_TC2);
            if (south) painted_sign(mb, w);
        }
        // the boiler's flue up the court's corner
        const V3 fc = P(TI.u + 1.4, TI.v + 1.8, 0);
        for (int k = 0; k < 6; k++) {
            double a0 = 2 * PI * k / 6, a1 = 2 * PI * (k + 1) / 6;
            face(mb, fc + H(m_cos(a0), m_sin(a0)) * 0.45 + UP * B_TOP, fc + H(m_cos(a1), m_sin(a1)) * 0.45 + UP * B_TOP, fc + H(m_cos(a1), m_sin(a1)) * 0.45 + UP * (ROOF + 2.5), fc + H(m_cos(a0), m_sin(a0)) * 0.45 + UP * (ROOF + 2.5), K(0.30, 0.29, 0.28), H(m_cos((a0 + a1) / 2), m_sin((a0 + a1) / 2)));
        }
    }
    // ---- the crowning cornice: the band of the old one over the frieze storey; the roof, a penthouse, the flagpole ----
    {
        P2 top[16]; int nt = 0;
        top[nt++] = TBW; top[nt++] = ft;
        for (int k = 1; k <= NA; k++) top[nt++] = base[1 + k];
        top[nt++] = P2{RE, RN}; top[nt++] = P2{RE, TI.v};
        // (the old cornice's band, between the orders)
        const double by[8] = {F8T - 0.1, F8T - 0.1, F8T + 0.35, F8T + 0.35, O2 - 0.1, O2, O2, O2 + 0.05}, bd[8] = {0, 0.06, 0.06, 0.18, 0.38, 0.38, 0.06, 0};
        moulding(mb, top, nt, by, bd, 8, B_TC);
        for (int i = 0; i + 1 < nt; i++) {                                // its Greek key
            Wall w = wall(top[i].u, top[i].v, top[i + 1].u, top[i + 1].v);
            for (double x = 0.15; x < w.len - 0.5; x += 0.62) {
                rect(mb, w, x, x + 0.08, F8T - 0.02, F8T + 0.3, 0.065, scale(B_TC, 0.62)); rect(mb, w, x, x + 0.4, F8T + 0.24, F8T + 0.3, 0.065, scale(B_TC, 0.62));
                rect(mb, w, x + 0.32, x + 0.4, F8T + 0.08, F8T + 0.3, 0.065, scale(B_TC, 0.62));
            }
        }
        // the entablature and the deep cornice, its modillions under the corona
        const double cy[12] = {CORN0, CORN0, CORN0 + 0.4, CORN0 + 0.4, CORN0 + 0.95, CORN0 + 1.0, CORN0 + 1.0, CORN1 - 0.3, CORN1, CORN1, ROOF, ROOF},
                     cd[12] = {0, 0.1, 0.1, 0.16, 0.16, 0.3, 1.15, 1.15, 0.9, 0.12, 0.12, 0};
        moulding(mb, top, nt, cy, cd, 12, B_TC);
        for (int i = 0; i + 1 < nt; i++) {
            Wall w = wall(top[i].u, top[i].v, top[i + 1].u, top[i + 1].v);
            for (double x = 0.3; x < w.len - 0.2; x += 0.75) block(mb, w, x - 0.11, x + 0.11, CORN0 + 0.72, CORN0 + 1.0, 0.16, 1.0, scale(B_TC, 0.95));
            for (double x = 0.2; x < w.len - 0.1; x += 0.3) rect(mb, w, x - 0.05, x + 0.05, CORN0 + 0.5, CORN0 + 0.68, 0.17, scale(B_TC, 0.78));
        }
        // the roof, inside the parapet: a fan from the inner corner of the L, which sees all of it and not the court
        P2 r[20]; int nr = 0;
        r[nr++] = TBI;
        for (int i = 0; i < nt; i++) r[nr++] = top[i];
        for (int i = 0; i + 1 < nr; i++) tri(mb, P(TI.u, TI.v, ROOF), P(r[i].u, r[i].v, ROOF), P(r[i + 1].u, r[i + 1].v, ROOF), TAR, UP);
        // the elevators' penthouse at the inner corner of the L, and the flagpole over the corner
        box(mb, TI.u - 7.5, TI.u - 1.0, TI.v - 6.0, TI.v - 0.8, ROOF, ROOF + 3.2, B_BRICK, scale(TAR, 1.1));
        const P2 fp = arcp((A0 + A1) / 2, RR - 1.2);
        box(mb, fp.u - 0.06, fp.u + 0.06, fp.v - 0.06, fp.v + 0.06, ROOF, ROOF + 7.5, K(0.75, 0.74, 0.70), K(0.75, 0.74, 0.70));
    }
}
}   // namespace

// ============================================================================================================================
// The Riviera Theatre and the Riviera Building
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap): the stage house on Lawrence and the auditorium behind it, west; the Riviera Building at the
// corner of Racine, its front bending out where Racine meets Broadway; the entrance pavilion on Racine south of it.
const double RW = -24.9, RNN = -23.0, RS = 22.95, RX = 2.6;                  // the west wall, Lawrence, the south wall, the auditorium's east wall
const double STAGE_V = -11.5, STAGE_H = 22.0, AUD_H = 17.5, AUD_RIDGE = 21.0;
const double PAV_U = 25.1, PAV_V0 = 9.4, PAV_H = 17.2, LOBBY_H = 14.0;
const double OF_G = 4.6, OF_2 = 8.3, OF_3 = 12.0, OF_C = 12.9, OF_P = 13.6;
const Col R_BRICK = K(0.55, 0.30, 0.22), R_COMMON = K(0.45, 0.27, 0.21), R_TC = K(0.88, 0.84, 0.72), R_CORN = K(0.76, 0.72, 0.64), R_ROOF = K(0.28, 0.27, 0.26);
const P2 R_FRONT[5] = {{RX, RNN}, {20.5, RNN}, {20.55, -7.2}, {25.4, 3.1}, {PAV_U, PAV_V0}};       // the Riviera Building's fronts

// the Riviera Building's front on one face: brick piers, Chicago windows on the two upper storeys (a wide pane between two
// sashes), cream bands at the sills and under the cornice, the shops below with their sign boards
void flats_front(MeshBuilder& mb, const Wall& w, int bays, int seed, bool shopsign) {
    const double L = w.len, bw = L / bays, pw = 0.7;
    Hole hs[40]; int nh = 0;
    for (int i = 0; i < bays; i++) {
        const double a = i * bw + pw / 2, b = (i + 1) * bw - pw / 2;
        hs[nh++] = Hole{a, b, 0.5, OF_G - 0.75};
        hs[nh++] = Hole{a + 0.1, b - 0.1, OF_G + 0.75, OF_2 - 0.55};
        hs[nh++] = Hole{a + 0.1, b - 0.1, OF_2 + 0.65, OF_3 - 0.6};
    }
    holed(mb, w, 0, L, FY, OF_C, hs, nh, R_BRICK);
    for (int i = 0; i < nh; i++) {
        const Hole& h = hs[i]; const double hh = hash2(seed, i);
        if (h.y0 < 1) { window(mb, w, h, 0.3, 3, 1, shop_glass(hh), R_BRICK, K(0.22, 0.20, 0.17), 0.05); continue; }
        // a Chicago window: the middle pane twice the sashes' width, the sashes with a meeting rail
        const Col g = pane(GLASS, 0.05, 1.4, hh);
        window(mb, w, h, 0.18, 1, 1, g, R_BRICK, K(0.86, 0.84, 0.78), 0.06);
        if (CLOSE) {
            const double q = (h.s1 - h.s0) / 4;
            rect(mb, w, h.s0 + q - 0.05, h.s0 + q + 0.05, h.y0, h.y1, -0.15, K(0.86, 0.84, 0.78));
            rect(mb, w, h.s1 - q - 0.05, h.s1 - q + 0.05, h.y0, h.y1, -0.15, K(0.86, 0.84, 0.78));
            rect(mb, w, h.s0, h.s0 + q, (h.y0 + h.y1) / 2 - 0.04, (h.y0 + h.y1) / 2 + 0.04, -0.15, K(0.86, 0.84, 0.78));
            rect(mb, w, h.s1 - q, h.s1, (h.y0 + h.y1) / 2 - 0.04, (h.y0 + h.y1) / 2 + 0.04, -0.15, K(0.86, 0.84, 0.78));
        }
    }
    // the sign boards over the shops, the bands, the piers' caps
    for (int i = 0; i < bays; i++) {
        const double a = i * bw + pw / 2, b = (i + 1) * bw - pw / 2;
        block(mb, w, a, b, OF_G - 0.7, OF_G - 0.05, 0, 0.1, i % 3 == 1 ? K(0.62, 0.15, 0.12) : K(0.14, 0.15, 0.17));
        if (CLOSE && shopsign && i == 1) letters(mb, w, (a + b) / 2, OF_G - 0.37, "RESTAURANT", 0.35, 0.07, 1.4, K(0.88, 0.86, 0.76), 0.12);      // (a restaurant's sign, without its name)
    }
    block(mb, w, 0, L, OF_G - 0.05, OF_G + 0.35, 0, 0.12, R_TC);
    block(mb, w, 0, L, OF_2 + 0.25, OF_2 + 0.5, 0, 0.1, R_TC);
    block(mb, w, 0, L, OF_3 - 0.35, OF_3, 0, 0.1, R_TC);
    if (CLOSE) for (int i = 0; i <= bays; i++) { const double x = i * bw; block(mb, w, x - pw / 2 + 0.05, x + pw / 2 - 0.05, OF_3 - 0.9, OF_3 - 0.35, 0, 0.14, R_TC); }
}
// the frontispiece on Racine: brick and cream terra cotta, the great arched window over the marquee in a broad archivolt and
// an arched frame, framed panels either side, cream quoins at its edges, a cornice and over it a parapet curved like a
// segmental pediment with urns at its ends; the entrance under the marquee in cream terra cotta
void frontispiece(MeshBuilder& mb) {
    const Wall w = wall(PAV_U, PAV_V0, PAV_U, RS);                        // its way runs south: it faces east, onto Racine
    const double L = w.len, c = L / 2;
    const double ar = 2.5, as = 12.8, asl = 8.6, av = 3.0, fr0 = 3.5, fr1 = 3.8, ytop = PAV_H - 0.6;   // the window; its archivolt; the frame
    const double ps = 4.7;                                                // the side panels' middles, from c
    const Col lobby = pane(K(0.21, 0.17, 0.12), 0.0, 0.05, 0.9);          // the lobby behind the great window, lit from dusk
    // the ground storey: cream terra cotta round the doors and two poster cases; brick up to the window's sill
    const Hole low[3] = {{c - 4.0, c + 4.0, 0, 3.4}, {c - 5.3 - 0.6, c - 5.3 + 0.6, 0.8, 2.9}, {c + 5.3 - 0.6, c + 5.3 + 0.6, 0.8, 2.9}};
    holed(mb, w, 0, L, FY, OF_G, low, 3, R_TC);
    window(mb, w, low[0], 1.2, 8, 1, pane(K(0.22, 0.18, 0.13), 0.0, 0.03, 0.4), R_TC, BRONZE, 0.06);
    for (int i = 1; i < 3; i++) window(mb, w, low[i], 0.12, 1, 1, rgb(0.70, 0.62, 0.48, 0.1), R_TC, BRONZE, 0.05);
    rect(mb, w, 0, L, OF_G, asl, 0, R_BRICK);
    // over it: the panels and the arch's rectangle left open in the brick
    const Hole up[3] = {{c - ps - 0.55, c - ps + 0.55, 9.5, 13.3}, {c + ps - 0.55, c + ps + 0.55, 9.5, 13.3}, {c - fr1, c + fr1, asl, ytop}};
    holed(mb, w, 0, L, asl, ytop, up, 3, R_BRICK);
    for (int i = 0; i < 2; i++) {
        const Hole& h = up[i];
        window(mb, w, h, 0.2, 1, 3, pane(DARKGLASS, 0.1, 0.4, hash2(41, i)), R_BRICK, R_TC, 0.04);
        if (!CLOSE) continue;
        block(mb, w, h.s0 - 0.26, h.s0, h.y0 - 0.3, h.y1 + 0.3, 0, 0.12, R_TC); block(mb, w, h.s1, h.s1 + 0.26, h.y0 - 0.3, h.y1 + 0.3, 0, 0.12, R_TC);
        block(mb, w, h.s0 - 0.26, h.s1 + 0.26, h.y0 - 0.3, h.y0, 0, 0.12, R_TC); block(mb, w, h.s0 - 0.26, h.s1 + 0.26, h.y1, h.y1 + 0.3, 0, 0.12, R_TC);
        relief(mb, w, (h.s0 + h.s1) / 2, h.y1 + 0.95, 0.42, 0.4, R_TC, 0.0);
    }
    if (!CLOSE) { rect(mb, w, c - fr1, c + fr1, asl, ytop, 0, R_BRICK); rect(mb, w, c - ar, c + ar, asl, as + ar, 0.04, lobby); }
    else {
        // the window: glass in its arch, a fan of bars in its head, mullions and transoms below
        double s_[32], y_[32]; const int n = 12; arch_pts(c, ar, as, n, s_, y_);
        face(mb, w.W(c - ar, asl, -0.3), w.W(c + ar, asl, -0.3), w.W(c + ar, as, -0.3), w.W(c - ar, as, -0.3), lobby, w.n);
        for (int i = 0; i < n; i++) tri(mb, w.W(c, as, -0.3), w.W(s_[i], y_[i], -0.3), w.W(s_[i + 1], y_[i + 1], -0.3), lobby, w.n);
        for (int i = 0; i <= n; i += 2) { V3 a = w.W(c, as, -0.27), b = w.W(s_[i], y_[i], -0.27); V3 sd = normalize(cross(b - a, w.n)) * 0.045; face(mb, a - sd, b - sd, b + sd, a + sd, R_TC, w.n); }
        for (int k = 1; k < 4; k++) rect(mb, w, c - ar + k * ar / 2 - 0.045, c - ar + k * ar / 2 + 0.045, asl, as, -0.27, R_TC);
        rect(mb, w, c - ar, c + ar, as - 0.05, as + 0.05, -0.27, R_TC);
        for (int k = 1; k < 3; k++) rect(mb, w, c - ar, c + ar, asl + k * (as - asl) / 3 - 0.035, asl + k * (as - asl) / 3 + 0.035, -0.27, R_TC);
        face(mb, w.W(c - ar, asl, 0), w.W(c - ar, as, 0), w.W(c - ar, as, -0.3), w.W(c - ar, asl, -0.3), scale(R_TC, 0.8), w.t);
        face(mb, w.W(c + ar, asl, 0), w.W(c + ar, as, 0), w.W(c + ar, as, -0.3), w.W(c + ar, asl, -0.3), scale(R_TC, 0.8), w.t * -1.0);
        for (int i = 0; i < n; i++) face(mb, w.W(s_[i], y_[i], 0), w.W(s_[i + 1], y_[i + 1], 0), w.W(s_[i + 1], y_[i + 1], -0.3), w.W(s_[i], y_[i], -0.3), scale(R_TC, 0.7), UP * -1.0);
        face(mb, w.W(c - ar, asl, 0), w.W(c + ar, asl, 0), w.W(c + ar, asl, -0.3), w.W(c - ar, asl, -0.3), R_TC, UP);
        // the archivolt and its legs; brick between it and the frame; the frame and its legs; brick over the frame
        arch_band(mb, w, c, as, ar, av, 0.12, R_TC);
        for (int e = -1; e <= 1; e += 2) block(mb, w, e < 0 ? c - av : c + ar, e < 0 ? c - ar : c + av, asl, as, 0, 0.12, R_TC, false);
        arch_band(mb, w, c, as, av, fr0, 0, R_BRICK);
        for (int e = -1; e <= 1; e += 2) rect(mb, w, e < 0 ? c - fr0 : c + av, e < 0 ? c - av : c + fr0, asl, as, 0, R_BRICK);
        arch_band(mb, w, c, as, fr0, fr1, 0.1, R_TC);
        for (int e = -1; e <= 1; e += 2) block(mb, w, e < 0 ? c - fr1 : c + fr0, e < 0 ? c - fr0 : c + fr1, asl, as, 0, 0.1, R_TC, false);
        arch_spandrels(mb, w, c, fr1, as, c - fr1, c + fr1, ytop, 0, R_BRICK);
        block(mb, w, c - av - 0.2, c + av + 0.2, asl - 0.35, asl, 0, 0.16, R_TC);                      // the sill
        relief(mb, w, c, as + av - 0.12, 0.32, 0.45, R_TC, 0.12);                                     // the keystone
        // quoins up its edges
        for (int e = 0; e < 2; e++) for (double y = OF_G + 0.3; y < ytop - 0.5; y += 0.9) {
            const double x = e ? L - 0.55 : 0.55, hw = ((int)(y / 0.9)) % 2 ? 0.55 : 0.4;
            block(mb, w, x - hw, x + hw, y, y + 0.72, 0, 0.08, R_TC);
        }
    }
    // the cornice; the curved parapet over it with its cream coping, urns at its ends, a cartouche at its crown
    const P2 fr[2] = {{PAV_U, PAV_V0}, {PAV_U, RS}};
    const double py[9] = {PAV_H - 0.6, PAV_H - 0.6, PAV_H - 0.3, PAV_H - 0.3, PAV_H - 0.1, PAV_H, PAV_H, PAV_H + 0.1, PAV_H + 0.1}, pd[9] = {0, 0.1, 0.12, 0.3, 0.55, 0.55, 0.1, 0.1, 0};
    moulding(mb, fr, 2, py, pd, 9, R_TC);
    const int NP = 16; const double rise = 2.4, hw = L / 2 - 0.9;
    double ss[NP + 6], yy[NP + 6]; int k = 0;
    ss[k] = c; yy[k] = PAV_H + 0.1; k++;
    ss[k] = c - hw; yy[k] = PAV_H + 0.1; k++;
    for (int i = 0; i <= NP; i++) { double x = -1 + 2.0 * i / NP; ss[k] = c + x * hw; yy[k] = PAV_H + 0.5 + rise * (1 - x * x); k++; }
    ss[k] = c + hw; yy[k] = PAV_H + 0.1; k++;
    fan(mb, w, ss, yy, k, 0, R_BRICK);
    if (CLOSE) {
        const Wall back = wall(PAV_U - 0.4, RS, PAV_U - 0.4, PAV_V0);
        double sb[NP + 6]; for (int i = 0; i < k; i++) sb[i] = L - ss[i];
        fan(mb, back, sb, yy, k, 0, scale(R_BRICK, 0.9));
        rect(mb, back, 0, L, LOBBY_H - 0.3, PAV_H + 0.1, 0, scale(R_BRICK, 0.9));
        for (int i = 2; i < 2 + NP; i++) {                                 // its coping, over both faces
            V3 a = w.W(ss[i], yy[i], 0.12), b = w.W(ss[i + 1], yy[i + 1], 0.12), a2 = w.W(ss[i], yy[i], -0.52), b2 = w.W(ss[i + 1], yy[i + 1], -0.52);
            face(mb, a, b, b2, a2, R_TC, UP);
            face(mb, a, b, w.W(ss[i + 1], yy[i + 1] - 0.32, 0.12), w.W(ss[i], yy[i] - 0.32, 0.12), scale(R_TC, 0.95), w.n);
        }
        for (int e = -1; e <= 1; e += 2) {
            block(mb, w, c + e * (hw + 0.45) - 0.45, c + e * (hw + 0.45) + 0.45, PAV_H + 0.1, PAV_H + 0.85, -0.52, 0.12, R_TC);
            finial(mb, w.W(c + e * (hw + 0.45), PAV_H + 0.85, -0.2), 0.25, 1.3, R_TC);
        }
        relief(mb, w, c, PAV_H + 0.5 + rise - 0.45, 0.55, 0.5, R_TC, 0.06);
        // its ends, over the Riviera Building's roof and the lobby's
        for (int e = 0; e < 2; e++) { const double v = e ? RS : PAV_V0; face(mb, P(PAV_U - 0.4, v, OF_P - 0.4), P(PAV_U, v, OF_P - 0.4), P(PAV_U, v, PAV_H), P(PAV_U - 0.4, v, PAV_H), scale(R_BRICK, 0.85), S * (e ? 1.0 : -1.0)); }
    }
}
// the marquee of about 1940 (the 1942 photograph): a box over the walk with boards on its front and ends, lit, a scrolled
// crest along its top with the B&K medallion and a word in lights, bulbs under it (the house's name, which is still in use and
// is not lettered: THEATRE stands in its place)
void r_marquee(MeshBuilder& mb) {
    const double v0 = PAV_V0 + 0.5, v1 = RS - 0.5, out = 5.2, y0 = 4.4, y1 = 7.0, u0 = PAV_U, u1 = PAV_U + out;
    box(mb, u0, u1, v0, v1, y0, y1, K(0.36, 0.20, 0.15), K(0.30, 0.18, 0.14));
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v1, y0), P(u0, v1, y0), R_TC, UP * -1.0);
    const Wall fr = wall(u1 + 0.02, v0, u1 + 0.02, v1);                   // the front, facing east
    const Wall en[2] = {wall(u0, v0 - 0.02, u1, v0 - 0.02), wall(u1, v1 + 0.02, u0, v1 + 0.02)};     // the ends: north, south
    rect(mb, fr, 0.4, fr.len - 0.4, y0 + 0.45, y1 - 0.3, 0, BOARD);
    for (int e = 0; e < 2; e++) rect(mb, en[e], 0.3, out - 0.3, y0 + 0.45, y1 - 0.3, 0, BOARD);
    if (CLOSE) {
        const Col INK = K(0.10, 0.09, 0.09);
        letters(mb, fr, fr.len / 2, y1 - 0.85, "TWO FIRST RUN FEATURES", 0.5, 0.085, 1.4, INK, 0.02);
        letters(mb, fr, fr.len / 2, y0 + 1.15, "B AND K AIR CONDITIONED", 0.42, 0.075, 1.4, INK, 0.02);
        for (int e = 0; e < 2; e++) { letters(mb, en[e], out / 2, y1 - 0.85, "2 BIG", 0.55, 0.09, 1.4, INK, 0.02); letters(mb, en[e], out / 2, y0 + 1.15, "FEATURES", 0.5, 0.085, 1.4, INK, 0.02); }
        for (double x = 0.3; x < fr.len - 0.2; x += 0.42) { rect(mb, fr, x - 0.06, x + 0.06, y0 + 0.12, y0 + 0.24, 0.03, BULB); rect(mb, fr, x - 0.06, x + 0.06, y1 - 0.2, y1 - 0.08, 0.03, BULB); }
        for (double a = u0 + 0.6; a < u1 - 0.3; a += 0.65)
            for (double b = v0 + 0.5; b < v1 - 0.3; b += 0.65) face(mb, P(a - 0.07, b - 0.07, y0 - 0.02), P(a + 0.07, b - 0.07, y0 - 0.02), P(a + 0.07, b + 0.07, y0 - 0.02), P(a - 0.07, b + 0.07, y0 - 0.02), BULB, UP * -1.0);
    }
    // the crest along the front's top and over the ends: scrolls rising to the medallion; THEATRE in bulbs on its face
    const Col CREST = K(0.80, 0.74, 0.58);
    auto crest = [&](const Wall& w, double len, double hgt, bool medal) {
        const int n = 14; double ss[2 * n + 4], yy[2 * n + 4]; int k = 0;
        ss[k] = len / 2; yy[k] = y1; k++;
        for (int i = 0; i <= n; i++) {
            const double x = (double)i / n, wave = 0.25 * m_sin(x * PI * 3) * (1 - x);
            ss[k] = x * len / 2; yy[k] = y1 + hgt * (0.35 + 0.65 * x * x) + wave; k++;
        }
        for (int i = n - 1; i >= 0; i--) { const double x = (double)i / n, wave = 0.25 * m_sin(x * PI * 3) * (1 - x); ss[k] = len - x * len / 2; yy[k] = y1 + hgt * (0.35 + 0.65 * x * x) + wave; k++; }
        fan(mb, w, ss, yy, k, 0.0, CREST);
        fan(mb, w, ss, yy, k, -0.25, scale(CREST, 0.85));
        if (!CLOSE) return;
        rect(mb, w, len * 0.12, len * 0.88, y1 + 0.05, y1 + hgt * 0.72, 0.03, K(0.30, 0.10, 0.09));
        letters(mb, w, len / 2, y1 + hgt * 0.39, "THEATRE", hgt * 0.42, 0.10, 1.4, BULB, 0.06);
        if (medal) for (int i = 0; i < 12; i++) {
            const double a0 = 2 * PI * i / 12, a1 = 2 * PI * (i + 1) / 12, r = 0.48, cy = y1 + hgt * 0.92;
            tri(mb, w.W(len / 2, cy, 0.05), w.W(len / 2 + r * m_cos(a0), cy + r * m_sin(a0), 0.05), w.W(len / 2 + r * m_cos(a1), cy + r * m_sin(a1), 0.05), K(0.62, 0.52, 0.30), w.n);
        }
    };
    crest(wall(u1 - 0.3, v0, u1 - 0.3, v1), v1 - v0, 1.9, true);
    crest(wall(u0, v0 + 0.3, u1, v0 + 0.3), out, 1.3, false);
    crest(wall(u1, v1 - 0.3, u0, v1 - 0.3), out, 1.3, false);
    // the rods holding it to the wall
    for (int e = 0; e < 2; e++) { const double v = e ? v1 - 1.0 : v0 + 1.0; face(mb, P(u0, v, 11.0), P(u1 - 0.3, v, y1), P(u1 - 0.3, v, y1 + 0.08), P(u0, v, 11.08), IRON, S); }
}
// the water tank on the stage house: a wooden tub bound with iron hoops under a conical roof, on a low steel frame
void water_tank(MeshBuilder& mb, double u, double v, double y) {
    const double r = 2.2, h = 4.0, legs = 2.2;
    const Col WOOD = K(0.42, 0.33, 0.25);
    for (int k = 0; k < 4; k++) { const double a = PI / 4 + k * PI / 2; const double uu = u + 1.7 * m_cos(a), vv = v + 1.7 * m_sin(a); box(mb, uu - 0.12, uu + 0.12, vv - 0.12, vv + 0.12, y, y + legs, IRON, IRON); }
    box(mb, u - 2.0, u + 2.0, v - 2.0, v + 2.0, y + legs - 0.25, y + legs, IRON, IRON);
    const int S_ = CLOSE ? 16 : 8;
    for (int k = 0; k < S_; k++) {
        const double a0 = 2 * PI * k / S_, a1 = 2 * PI * (k + 1) / S_;
        const V3 o0 = H(m_cos(a0), m_sin(a0)), o1 = H(m_cos(a1), m_sin(a1)), om = H(m_cos((a0 + a1) / 2), m_sin((a0 + a1) / 2));
        const V3 b0 = P(u, v, y + legs);
        face(mb, b0 + o0 * r, b0 + o1 * r, b0 + o1 * r + UP * h, b0 + o0 * r + UP * h, scale(WOOD, 0.9 + 0.1 * m_cos((a0 + a1) / 2 - 0.6)), om);
        if (CLOSE) for (int j = 0; j < 4; j++) { const double yy = 0.4 + j * 1.05; face(mb, b0 + o0 * (r + 0.03) + UP * yy, b0 + o1 * (r + 0.03) + UP * yy, b0 + o1 * (r + 0.03) + UP * (yy + 0.1), b0 + o0 * (r + 0.03) + UP * (yy + 0.1), IRON, om); }
        tri(mb, b0 + o0 * (r + 0.15) + UP * h, b0 + o1 * (r + 0.15) + UP * h, b0 + UP * (h + 1.1), scale(WOOD, 0.75), om + UP);
    }
}
// a stage house's or auditorium's plain wall: brick with shallow pilaster strips and a corbelled top
void plain_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, int strips, Col c, const Hole* h = nullptr, int nh = 0) {
    holed(mb, w, s0, s1, y0, y1, h, nh, c);
    if (!CLOSE) return;
    for (int i = 0; i < strips; i++) { const double x = s0 + (s1 - s0) * (i + 0.5) / strips; block(mb, w, x - 0.35, x + 0.35, m_max(y0, 1.0), y1 - 1.0, 0, 0.12, scale(c, 1.06), false); }
    block(mb, w, s0, s1, y1 - 1.0, y1 - 0.6, 0, 0.16, scale(c, 1.08));
    block(mb, w, s0, s1, y1 - 0.25, y1, 0, 0.1, R_CORN);
}

void riviera(MeshBuilder& mb) {
    if (!CLOSE) {
        box(mb, RW, RX, RNN, STAGE_V, FY, STAGE_H, R_COMMON, R_ROOF);
        box(mb, RW, RX, STAGE_V, RS, FY, AUD_H, R_COMMON, R_ROOF);
        box(mb, RX, 20.5, RNN, PAV_V0, FY, OF_P, R_BRICK, R_ROOF);
        box(mb, RX, PAV_U, PAV_V0, RS, FY, LOBBY_H, R_BRICK, R_ROOF);
        box(mb, PAV_U - 0.4, PAV_U, PAV_V0, RS, FY, PAV_H + 1.5, R_BRICK, R_TC);
        box(mb, PAV_U, PAV_U + 5.2, PAV_V0 + 0.5, RS - 0.5, 4.4, 8.0, rgb(0.85, 0.80, 0.66, 0.0), R_TC);
        for (int i = 0; i < 4; i++) { const Wall w = wall(R_FRONT[i].u, R_FRONT[i].v, R_FRONT[i + 1].u, R_FRONT[i + 1].v); for (double x = 0.6; x < w.len - 1; x += 2.6) for (int r = 0; r < 2; r++) rect(mb, w, x, x + 1.9, (r ? OF_2 : OF_G) + 0.7, (r ? OF_3 : OF_2) - 0.6, 0.05, pane(GLASS, 0.05, 1.4, hash2(i * 5 + r, (int)x))); }
        water_tank(mb, -1.5, -18.0, STAGE_H);
        return;
    }
    // ---- the stage house on Lawrence: plain brick, a door for the scenery, the billboard of February 1951 ----
    {
        const Wall n = wall(RW, RNN, RX, RNN);                            // its way runs east: it faces Lawrence
        const Hole door{11.0, 13.4, 0, 3.3};
        plain_wall(mb, n, 0, n.len, FY, STAGE_H, 6, R_COMMON, &door, 1);
        window(mb, n, door, 0.2, 2, 1, K(0.32, 0.24, 0.16), R_COMMON, K(0.2, 0.15, 0.1), 0.05);
        // the billboard: posters on a white board in a frame, at the wall's east end
        const double b0 = 14.5, b1 = 27.0;
        block(mb, n, b0, b1, 1.6, 5.4, 0, 0.16, K(0.86, 0.85, 0.80));
        const Col POSTERS[4] = {K(0.30, 0.34, 0.45), K(0.62, 0.48, 0.30), K(0.36, 0.30, 0.42), K(0.55, 0.20, 0.16)};
        for (int i = 0; i < 4; i++) rect(mb, n, b0 + 0.4 + i * 3.05, b0 + 0.4 + i * 3.05 + 2.6, 2.0, 4.8, 0.17, POSTERS[i]);
        letters(mb, n, (b0 + b1) / 2, 5.1, "THEATRE", 0.38, 0.07, 1.4, K(0.15, 0.13, 0.12), 0.17);      // (the board was the theatre across the street's, and named it)
        // its east wall over the Riviera Building's roof; the west wall on the alley; the roof
        const Wall e = wall(RX, RNN, RX, STAGE_V);
        plain_wall(mb, e, 0, e.len, OF_P - 0.4, STAGE_H, 0, R_COMMON);
        const Wall wst = wall(RW, STAGE_V, RW, RNN);
        plain_wall(mb, wst, 0, wst.len, FY, STAGE_H, 3, R_COMMON);
        const Wall sth = wall(RX, STAGE_V, RW, STAGE_V);                 // its south wall, over the auditorium's roof
        rect(mb, sth, 0, sth.len, AUD_H - 0.5, STAGE_H, 0, scale(R_COMMON, 0.95));
        face(mb, P(RW, RNN, STAGE_H), P(RX, RNN, STAGE_H), P(RX, STAGE_V, STAGE_H), P(RW, STAGE_V, STAGE_H), R_ROOF, UP);
        water_tank(mb, -1.5, -18.0, STAGE_H);
    }
    // ---- the auditorium: long brick walls, fire escapes from the balcony on the alley, a gabled roof ----
    {
        const Wall wst = wall(RW, RS, RW, STAGE_V);                       // the west wall: its way runs north
        Hole ex[2] = {{9.0, 10.6, 9.0, 11.4}, {22.0, 23.6, 9.0, 11.4}};
        plain_wall(mb, wst, 0, wst.len, FY, AUD_H, 7, R_COMMON, ex, 2);
        for (int i = 0; i < 2; i++) { window(mb, wst, ex[i], 0.15, 2, 1, K(0.30, 0.22, 0.16), R_COMMON, IRON, 0.05); fire_escape(mb, wst, (ex[i].s0 + ex[i].s1) / 2, 9.0, 3); }
        const Wall sth = wall(RX, RS, RW, RS);                            // the south wall, over the shop next door: its way runs west
        plain_wall(mb, sth, 0, sth.len, FY, AUD_H, 4, R_COMMON);
        const double ru = (RW + RX) / 2;
        tri(mb, P(RW, RS, AUD_H), P(RX, RS, AUD_H), P(ru, RS, AUD_RIDGE), R_COMMON, S);
        const Wall ea = wall(RX, STAGE_V, RX, PAV_V0);                    // its east wall, over the Riviera Building
        rect(mb, ea, 0, ea.len, OF_P - 0.4, AUD_H, 0, R_COMMON);
        const Wall eb = wall(RX, PAV_V0, RX, RS);                         // and over the lobby
        rect(mb, eb, 0, eb.len, LOBBY_H - 0.4, AUD_H, 0, R_COMMON);
        // the roof: two slopes from the eaves to the ridge, running north and south; a ventilator on the ridge
        const double ov = 0.4;
        face(mb, P(RW - ov, STAGE_V, AUD_H - 0.15), P(ru, STAGE_V, AUD_RIDGE), P(ru, RS + ov, AUD_RIDGE), P(RW - ov, RS + ov, AUD_H - 0.15), R_ROOF, UP + E * -0.3);
        face(mb, P(RX + ov, STAGE_V, AUD_H - 0.15), P(ru, STAGE_V, AUD_RIDGE), P(ru, RS + ov, AUD_RIDGE), P(RX + ov, RS + ov, AUD_H - 0.15), scale(R_ROOF, 1.08), UP + E * 0.3);
        box(mb, ru - 0.8, ru + 0.8, 4.0, 5.6, AUD_RIDGE - 0.5, AUD_RIDGE + 1.2, K(0.42, 0.42, 0.40), K(0.35, 0.35, 0.33));
    }
    // ---- the Riviera Building: shops and flats on Lawrence and Racine ----
    {
        const int bays[4] = {4, 4, 3, 1};
        for (int i = 0; i < 4; i++) flats_front(mb, wall(R_FRONT[i].u, R_FRONT[i].v, R_FRONT[i + 1].u, R_FRONT[i + 1].v), bays[i], 50 + i, i == 1);
        // the cornice along its fronts, the parapet over it with small blocks over the piers
        const double py[7] = {OF_3, OF_3, OF_3 + 0.35, OF_3 + 0.35, OF_C - 0.15, OF_C, OF_C}, pd[7] = {0, 0.12, 0.12, 0.2, 0.75, 0.75, 0.0};
        moulding(mb, R_FRONT, 5, py, pd, 7, R_CORN);
        for (int i = 0; i < 4; i++) {
            const Wall w = wall(R_FRONT[i].u, R_FRONT[i].v, R_FRONT[i + 1].u, R_FRONT[i + 1].v);
            for (double x = 0.3; x < w.len - 0.2; x += 0.5) block(mb, w, x - 0.08, x + 0.08, OF_3 + 0.45, OF_C - 0.2, 0.2, 0.62, scale(R_CORN, 0.92), true);
            rect(mb, w, 0, w.len, OF_C, OF_P, 0.0, R_BRICK);
            for (int b = 0; b <= bays[i]; b++) finial(mb, w.W(w.len * b / bays[i], OF_P, -0.15), 0.2, 0.75, R_TC);
        }
        // its back, toward the auditorium's walls and the stage house, and the roof
        face(mb, P(RX, RNN, OF_P - 0.4), P(20.5, RNN, OF_P - 0.4), P(20.55, -7.2, OF_P - 0.4), P(RX, -7.2, OF_P - 0.4), R_ROOF, UP);
        face(mb, P(RX, -7.2, OF_P - 0.4), P(20.55, -7.2, OF_P - 0.4), P(25.4, 3.1, OF_P - 0.4), P(RX, 3.1, OF_P - 0.4), R_ROOF, UP);
        face(mb, P(RX, 3.1, OF_P - 0.4), P(25.4, 3.1, OF_P - 0.4), P(PAV_U, PAV_V0, OF_P - 0.4), P(RX, PAV_V0, OF_P - 0.4), R_ROOF, UP);
        const Wall back = wall(RX, PAV_V0, PAV_U - 0.4, PAV_V0);          // the lobby's north wall over its roof
        rect(mb, back, 0, back.len, OF_P - 0.4, LOBBY_H, 0, R_BRICK);
    }
    // ---- the lobby behind the frontispiece; the frontispiece and the marquee ----
    {
        face(mb, P(RX, PAV_V0, LOBBY_H), P(PAV_U - 0.4, PAV_V0, LOBBY_H), P(PAV_U - 0.4, RS, LOBBY_H), P(RX, RS, LOBBY_H), R_ROOF, UP);
        const Wall sth = wall(PAV_U, RS, RX, RS);                         // its south wall: its way runs west
        plain_wall(mb, sth, 0, sth.len, FY, LOBBY_H, 0, R_COMMON);
        frontispiece(mb);
        r_marquee(mb);
    }
}
}   // namespace

void uptown_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close;
    switch (m.kind) {
        case MODEL_ARAGON: aragon(mb); break;
        case MODEL_BANK: bank(mb); break;
        case MODEL_RIVIERA: riviera(mb); break;
        default: break;
    }
}
