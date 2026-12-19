// The Bryn Mawr Apartment Hotel (1927-28) and the Belle Shore Apartment Hotel (1928-29) as they stood in June 1950 (MODEL_BRYN_MAWR,
// MODEL_BELLE_SHORE): the pair that face each other across Bryn Mawr Avenue a block east of the 'L''s Bryn Mawr station, where the
// North Shore's trains passed on the embankment, the Belle Shore's Winthrop front 70 m east of the tracks and the Bryn Mawr's
// alley front 120 m.
//  - The Bryn Mawr Apartment Hotel (Levy & Klein, 1927-28), 5550 N. Kenmore Avenue and 1033-1051 W. Bryn Mawr: twelve storeys of
//    buff brick and white terra cotta in a "Late Gothic Revival" (the National Register nomination of 1994): nine shops along
//    the avenue under "a prominent cornice", "soaring buttressed piers", recessed spandrels of patterned brick, Gothic niches
//    and shields, a "crenellated roof-top"; the lobby on Kenmore.
//  - The Belle Shore Apartment Hotel (Koenigsberg & Weisfeld, 1928-29), 1062 W. Bryn Mawr, at Winthrop: eight storeys of cream
//    brick with "green, cream, gold and black terra cotta", shops under "an Egyptian style frieze", figures and papyrus ornament,
//    BELLE SHORE APT HOTEL along the parapet over Winthrop (the Curt Teich postcard of 1942).
// Plans from OpenStreetMap (ways 210391950 and 210390940); the heights from the views from the 'L' platform (storeys of about
// 3 m against the fronts' widths); docs/DATA.md says what is ESTIMATED and what is ASSUMED. Detail is geometry and vertex
// colour only. After dark the rooms light one by one (an opaque vertex's alpha is a lamp's threshold, gfx.h), the shops at
// dusk, and the hotels' signs in their lamps.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, pattern and ornament; far off: the masses and rows of windows
int SEED = 1;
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
// a quad lying level, its corners in the plan
void flat(MeshBuilder& mb, double u0, double v0, double u1, double v1, double u2, double v2, double u3, double v3, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v1, y), P(u2, v2, y), P(u3, v3, y), c, UP);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building).
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
// the wall from (u0, v0) to (u1, v1), facing `out` (a direction in the plan: which side is outside)
Wall wall_out(double u0, double v0, double u1, double v1, double ou, double ov) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    V3 t = H(du / l, dv / l), n = H(dv / l, -du / l);
    if (dot(n, H(ou, ov)) < 0) n = n * -1.0;
    return Wall{P(u0, v0, 0), t, n, l};
}
// the same plane d out, seen from behind (its back face)
Wall back_of(const Wall& w, double d) { return Wall{w.o + w.n * d, w.t, w.n * -1.0, w.len}; }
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
    if (!CLOSE || nh == 0) { rect(mb, w, s0, s1, y0, y1, d, col); return; }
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
// A room's window glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark, each at its
// own time, a little brighter or dimmer
Col room(int i, int j, double share) {
    const double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(Col{29, 33, 38, 255}, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.04 + 0.86 * t) * 255 : 255);
    return c;
}
// a shop's window glass: lit from dusk, and a few dark
Col shop_glass(double h) { double f = h * 7.31; f -= m_floor(f); Col c = K(0.14, 0.14, 0.13); c.a = (u8)(f < 0.25 ? 255 : (0.02 + 0.10 * f) * 255); return c; }
// glass lit once night passes `on` (0 at dusk)
Col pane(Col c, double on) { c.a = (u8)(m_clamp(on, 0, 1) * 255); return c; }
// a sash window in a hole, its glass `in` behind the face (the face d0 out of the wall's plane): the reveals and the sill, the
// sashes' frame and meeting rail, the upper sash's muntins (k lights across); far off only the glass on the wall
void sash(MeshBuilder& mb, const Wall& w, const Hole& h, double in, Col g, Col wc, Col fr, int k, double d0 = 0) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, d0 + 0.03, g); return; }
    const double di = d0 - in;
    face(mb, w.W(h.s0, h.y0, di), w.W(h.s1, h.y0, di), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), g, w.n);
    face(mb, w.W(h.s0, h.y0, d0), w.W(h.s0, h.y1, d0), w.W(h.s0, h.y1, di), w.W(h.s0, h.y0, di), scale(wc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, d0), w.W(h.s1, h.y1, d0), w.W(h.s1, h.y1, di), w.W(h.s1, h.y0, di), scale(wc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y1, d0), w.W(h.s1, h.y1, d0), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), scale(wc, 0.58), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, d0 + 0.04), w.W(h.s1, h.y0, d0 + 0.04), w.W(h.s1, h.y0, di), w.W(h.s0, h.y0, di), scale(wc, 1.06), UP);
    const double dd = di + 0.015, ym = h.y0 + (h.y1 - h.y0) * 0.52, b = 0.045;
    rect(mb, w, h.s0, h.s0 + b, h.y0, h.y1, dd, fr); rect(mb, w, h.s1 - b, h.s1, h.y0, h.y1, dd, fr);
    rect(mb, w, h.s0 + b, h.s1 - b, h.y1 - b, h.y1, dd, fr); rect(mb, w, h.s0 + b, h.s1 - b, h.y0, h.y0 + b, dd, fr);
    rect(mb, w, h.s0 + b, h.s1 - b, ym - 0.035, ym + 0.035, dd, fr);
    for (int i = 1; i < k; i++) { const double x = h.s0 + (h.s1 - h.s0) * i / k; rect(mb, w, x - 0.02, x + 0.02, ym, h.y1 - b, dd, fr); }
}
// a window of a back wall: the glass a little proud of the brick and a sill under it (no reveals)
void back_window(MeshBuilder& mb, const Wall& w, const Hole& h, Col g, Col sill) {
    rect(mb, w, h.s0, h.s1, h.y0, h.y1, 0.025, g);
    if (CLOSE) rect(mb, w, h.s0 - 0.06, h.s1 + 0.06, h.y0 - 0.12, h.y0, 0.03, sill);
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
// how wide a line of lettering comes out at a height
double text_width(const char* s, double height, double gap) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    return W;
}
// lettering on a wall, centred at (s, y), d out of it, reading the right way from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d) {
    text3(mb, w.W(s, y, d), cross(UP, w.n), UP, w.n, str, height, th, gap, c);
}
// a strip of width th in the wall's plane from (s0, y0) to (s1, y1), d out of it
void strip(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double th, double d, Col c) {
    const double ds = s1 - s0, dy = y1 - y0, l = m_sqrt(ds * ds + dy * dy), ns = -dy / l * th / 2, ny = ds / l * th / 2;
    face(mb, w.W(s0 + ns, y0 + ny, d), w.W(s1 + ns, y1 + ny, d), w.W(s1 - ns, y1 - ny, d), w.W(s0 - ns, y0 - ny, d), c, w.n);
}
// a fan of triangles in the wall's plane from (s, y): a half disc (or a whole one) of radius r, d out of the wall
void disc(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d, Col c, int n, bool half) {
    for (int i = 0; i < n; i++) {
        const double a0 = (half ? PI : 2 * PI) * i / n, a1 = (half ? PI : 2 * PI) * (i + 1) / n;
        tri(mb, w.W(s, y, d), w.W(s + r * m_cos(a0), y + r * m_sin(a0), d), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d), c, w.n);
    }
}
// a band round an arch from radius r0 to r1, d out of the wall
void arch_band(MeshBuilder& mb, const Wall& w, double sc, double ys, double r0, double r1, double d, Col c, int n = 12) {
    for (int i = 0; i < n; i++) {
        double a0 = PI * (1 - (double)i / n), a1 = PI * (1 - (double)(i + 1) / n);
        face(mb, w.W(sc + r0 * m_cos(a0), ys + r0 * m_sin(a0), d), w.W(sc + r0 * m_cos(a1), ys + r0 * m_sin(a1), d),
             w.W(sc + r1 * m_cos(a1), ys + r1 * m_sin(a1), d), w.W(sc + r1 * m_cos(a0), ys + r1 * m_sin(a0), d), scale(c, 0.97 + 0.06 * (i % 2)), w.n);
    }
}
// the wall face round a round-headed opening, between its arch and the rectangle s0..s1 by ys..y1 about it
void arch_spandrels(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double s0, double s1, double y1, double d, Col c, int n = 12) {
    double s[32], y[32];
    for (int i = 0; i <= n; i++) { double a = PI * (1 - (double)i / n); s[i] = sc + r * m_cos(a); y[i] = ys + r * m_sin(a); }
    for (int i = 0; i < n / 2; i++) tri(mb, w.W(s0, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    for (int i = n / 2; i < n; i++) tri(mb, w.W(s1, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    tri(mb, w.W(s0, y1, d), w.W(s[n / 2], y[n / 2], d), w.W(s1, y1, d), c, w.n);
    if (s[0] > s0 + 1e-6) face(mb, w.W(s0, ys, d), w.W(s[0], ys, d), w.W(s[0], y1, d), w.W(s0, y1, d), c, w.n);
    if (s1 > s[n] + 1e-6) face(mb, w.W(s[n], ys, d), w.W(s1, ys, d), w.W(s1, y1, d), w.W(s[n], y1, d), c, w.n);
}
// a round arch's soffit through a wall from d0 to d1
void arch_soffit(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double d0, double d1, Col c, int n = 10) {
    for (int i = 0; i < n; i++) {
        const double a0 = PI * (1 - (double)i / n), a1 = PI * (1 - (double)(i + 1) / n), am = (a0 + a1) / 2;
        face(mb, w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), d0), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), d0), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), d1),
             w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), d1), scale(c, 0.6 + 0.12 * m_sin(am)), w.t * -m_cos(am) + UP * -m_sin(am));
    }
}
// a square post on the wall's face (its middle d out of the plane), hw its half width, from y0 to y1, and a pyramid over it to y2
void pinnacle(MeshBuilder& mb, const Wall& w, double s, double d, double hw, double y0, double y1, double y2, Col c) {
    const V3 o = w.W(s, 0, d), a = w.t * hw, b = w.n * hw;
    auto Q = [&](double ka, double kb, double y) { return o + a * ka + b * kb + UP * y; };
    face(mb, Q(-1, 1, y0), Q(1, 1, y0), Q(1, 1, y1), Q(-1, 1, y1), c, w.n);
    face(mb, Q(-1, -1, y0), Q(1, -1, y0), Q(1, -1, y1), Q(-1, -1, y1), scale(c, 0.8), w.n * -1.0);
    face(mb, Q(-1, -1, y0), Q(-1, 1, y0), Q(-1, 1, y1), Q(-1, -1, y1), scale(c, 0.88), w.t * -1.0);
    face(mb, Q(1, -1, y0), Q(1, 1, y0), Q(1, 1, y1), Q(1, -1, y1), scale(c, 0.92), w.t);
    if (y2 <= y1) { face(mb, Q(-1, -1, y1), Q(1, -1, y1), Q(1, 1, y1), Q(-1, 1, y1), scale(c, 1.04), UP); return; }
    const V3 tp = o + UP * y2;
    tri(mb, Q(-1, 1, y1), Q(1, 1, y1), tp, c, w.n + UP); tri(mb, Q(1, -1, y1), Q(-1, -1, y1), tp, scale(c, 0.8), w.n * -1.0 + UP);
    tri(mb, Q(-1, -1, y1), Q(-1, 1, y1), tp, scale(c, 0.88), w.t * -1.0 + UP); tri(mb, Q(1, 1, y1), Q(1, -1, y1), tp, scale(c, 0.95), w.t + UP);
}
// a solid of revolution about (u, v): radii rr at heights yy (a dome, a cap), smooth shaded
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

// ---- runs along a plan ----
struct P2 { double u, v; };
// the outward normal of segment i of a path (paths run clockwise as a map shows them: out is to the left of the way along)
P2 seg_n(const P2* p, int i) { double du = p[i + 1].u - p[i].u, dv = p[i + 1].v - p[i].v, l = m_sqrt(du * du + dv * dv); return P2{dv / l, -du / l}; }
// point i of a path set out by d, mitred at the corners
P2 offset(const P2* p, int n, int i, double d) {
    P2 a = i > 0 ? seg_n(p, i - 1) : seg_n(p, 0), b = i < n - 1 ? seg_n(p, i) : seg_n(p, n - 2);
    double mu = a.u + b.u, mv = a.v + b.v, ml = m_sqrt(mu * mu + mv * mv);
    if (ml < 1e-6) return P2{p[i].u + a.u * d, p[i].v + a.v * d};
    mu /= ml; mv /= ml; double k = d / m_max(0.2, mu * a.u + mv * a.v);
    return P2{p[i].u + mu * k, p[i].v + mv * k};
}
// a moulding along an open path: a profile of points (y up, d out) from its foot on the wall to its top back on the wall, swept
// along the path with mitred corners, its ends closed
void moulding(MeshBuilder& mb, const P2* p, int n, const double* py, const double* pd, int np, Col c) {
    for (int j = 0; j + 1 < np; j++) {
        const double dy = py[j + 1] - py[j], dd = pd[j + 1] - pd[j];
        const Col cj = dy > 1e-6 ? (dd > 0.05 ? scale(c, 0.80) : c) : dd > 0 ? scale(c, 0.62) : scale(c, 1.06);     // undersides darker, tops lighter
        for (int i = 0; i + 1 < n; i++) {
            P2 a0 = offset(p, n, i, pd[j]), b0 = offset(p, n, i + 1, pd[j]), a1 = offset(p, n, i, pd[j + 1]), b1 = offset(p, n, i + 1, pd[j + 1]);
            P2 nn = seg_n(p, i);
            face(mb, P(a0.u, a0.v, py[j]), P(b0.u, b0.v, py[j]), P(b1.u, b1.v, py[j + 1]), P(a1.u, a1.v, py[j + 1]), cj, H(nn.u, nn.v) * dy + UP * -dd);
        }
    }
    for (int e = 0; e < 2; e++) {                                   // the ends: the profile's section
        const int i = e ? n - 1 : 0, k = e ? n - 2 : 0;
        const double tu = p[k + 1].u - p[k].u, tv = p[k + 1].v - p[k].v, tl = m_sqrt(tu * tu + tv * tv);
        const V3 want = H(tu / tl, tv / tl) * (e ? 1.0 : -1.0);
        const double ym = (py[0] + py[np - 1]) / 2;
        for (int j = 0; j + 1 < np; j++) {
            P2 a = offset(p, n, i, pd[j]), b = offset(p, n, i, pd[j + 1]);
            tri(mb, P(p[i].u, p[i].v, ym), P(a.u, a.v, py[j]), P(b.u, b.v, py[j + 1]), scale(c, 0.85), want);
        }
    }
}
// a blade sign standing out of a wall at `at` (on the wall's face), reaching along `dir`: a board from y0 to y1 with one letter
// over another down both faces (`down`, upright letters of height lh, in lamps), and at its foot a wider panel with `foot`
// across it (and `foot2` over that, if given)
void blade(MeshBuilder& mb, V3 at, V3 dir, double reach, double y0, double y1, const char* down, const char* foot2, const char* foot,
           double lh, Col field, Col edge, Col lamp) {
    const V3 side = normalize(cross(dir, UP)), mid = at + dir * (0.3 + reach / 2);
    const double th = 0.14, hw = reach / 2, fy = y0 + (foot2 ? 1.2 : 0.7), fw = hw + 0.22;
    auto Q = [&](double a, double b, double y) { return mid + dir * a + side * b + UP * y; };
    for (int sg = -1; sg <= 1; sg += 2) {
        const V3 n = side * (double)sg;
        face(mb, Q(-hw, sg * th, fy), Q(hw, sg * th, fy), Q(hw, sg * th, y1), Q(-hw, sg * th, y1), field, n);              // the board's face
        face(mb, Q(-fw, sg * th, y0), Q(fw, sg * th, y0), Q(fw, sg * th, fy), Q(-fw, sg * th, fy), field, n);              // the foot's panel
        face(mb, Q(-hw, sg * (th + 0.01), y1 - 0.1), Q(hw, sg * (th + 0.01), y1 - 0.1), Q(hw, sg * (th + 0.01), y1), Q(-hw, sg * (th + 0.01), y1), edge, n);
        face(mb, Q(-fw, sg * (th + 0.01), y0), Q(fw, sg * (th + 0.01), y0), Q(fw, sg * (th + 0.01), y0 + 0.08), Q(-fw, sg * (th + 0.01), y0 + 0.08), edge, n);
        if (!CLOSE) continue;
        const V3 r = cross(UP, n); int nl = 0;
        for (const char* p = down; *p; p++) nl++;
        const double top = y1 - 0.25, step = (top - fy - 0.15) / (nl > 0 ? nl : 1);
        for (int i = 0; i < nl; i++) {
            if (down[i] == ' ') continue;
            char ch[2] = {down[i], 0};
            text3(mb, Q(0, sg * (th + 0.02), top - step * (i + 0.5)), r, UP, n, ch, lh, lh * 0.16, 1.4, lamp);
        }
        const double fh = m_min(0.36, 0.36 * fw * 1.7 / text_width(foot, 0.36, 1.4));          // (the words kept within the panel)
        if (foot2) text3(mb, Q(0, sg * (th + 0.02), y0 + 0.82), r, UP, n, foot2, m_min(0.3, fh), 0.05, 1.4, lamp);
        text3(mb, Q(0, sg * (th + 0.02), y0 + 0.36), r, UP, n, foot, fh, fh / 6, 1.4, lamp);
    }
    face(mb, Q(-hw, -th, y1), Q(hw, -th, y1), Q(hw, th, y1), Q(-hw, th, y1), edge, UP);                                       // its top, its edges
    face(mb, Q(hw, -th, fy), Q(hw, th, fy), Q(hw, th, y1), Q(hw, -th, y1), edge, dir);
    face(mb, Q(fw, -th, y0), Q(fw, th, y0), Q(fw, th, fy), Q(fw, -th, fy), edge, dir);
    face(mb, Q(-fw, -th, y0), Q(fw, -th, y0), Q(fw, th, y0), Q(-fw, th, y0), edge, UP * -1.0);
    for (int k = 0; k < 2; k++) {                                                                                             // the brackets to the wall
        const double y = k ? y1 - 0.4 : fy + 0.3;
        face(mb, at + UP * y, at + dir * 0.32 + UP * y, at + dir * 0.32 + UP * (y + 0.05), at + UP * (y + 0.05), K(0.12, 0.12, 0.12), side);
    }
}
// lamps
const Col BULB = rgb(0.98, 0.94, 0.80, 0.0), NEONRED = rgb(0.86, 0.10, 0.07, 0.0);
}   // namespace

// ============================================================================================================================
// The Bryn Mawr Apartment Hotel
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap way 210391950) in the frame, u east along the street grid (1.5 degrees north of the frame's east), v
// south, from the outline's middle: a U, the front block 45.1 m along Bryn Mawr Avenue (north) and 13.6 m deep, the wings
// running back along Kenmore Avenue (east, 13.5 m wide) and the alley (west, 11.4 m wide, its alley side stepping in 2.9 m
// 16.1 m back from the avenue) round a court open to the south.
const double BU0 = -22.55, BU1 = 22.55, BN = -14.88, BC = -1.29, BSW = 14.95, BSE = 15.17;   // the fronts; the court's north side; the wings' ends
const double BWS = 1.25, BWU = -19.63, BWI = -8.22, BEI = 9.06;                       // the alley side's step and its line beyond; the court's sides
// Heights [estimated]: the shops and their cornice to 5.3 m; eleven storeys of 2.99 m over them, the roof at 38.2 m; the street
// fronts' parapet to its coping at 39.8 m, the back walls' to 38.8 m
const double BB = 5.3, BFL = 2.99, BROOF = BB + 11 * BFL, BPAR = 39.5, BCOP = 39.8, BREAR = 38.8;
double bfl(int k) { return BB + (k - 2) * BFL; }                       // the floor of storey k (2 to 12)
double bsill(int k) { return bfl(k) + (k == 2 ? 0.95 : 0.85); }
double bhead(int k) { return bfl(k) + 2.45; }
const Col BBRICK = K(0.76, 0.69, 0.54), BTC = K(0.86, 0.85, 0.80), BCOMMON = K(0.47, 0.41, 0.36), BSASH = K(0.80, 0.78, 0.72),
          BTAR = K(0.27, 0.26, 0.25), BGRANITE = K(0.24, 0.24, 0.25), BBRONZE = K(0.28, 0.23, 0.16);
// The fronts' bays: a corner bay at each corner of the street fronts, edged in white quoins; bays of paired (or on Kenmore triple)
// windows recessed between the piers, their spandrels patterned in brick; bays of single windows; on Kenmore the entrance's bay
// (two windows between three piers with niches) and a plain end bay
enum { B_CORNER, B_SINGLE, B_PAIR, B_TRIPLE, B_ENTRY, B_END, B_PLAIN };
struct Bay { int kind; double w; };
const double RD = 0.22;                                                // how far the bays of paired and triple windows are recessed
const Bay B_NORTH[15] = {{B_CORNER, 3.65}, {B_PAIR, 3.3}, {B_SINGLE, 2.45}, {B_PAIR, 3.3}, {B_SINGLE, 2.45}, {B_PAIR, 3.3}, {B_SINGLE, 2.45}, {B_PAIR, 3.3},
                         {B_SINGLE, 2.45}, {B_PAIR, 3.3}, {B_SINGLE, 2.45}, {B_PAIR, 3.3}, {B_SINGLE, 2.45}, {B_PAIR, 3.3}, {B_CORNER, 3.65}};    // 45.1 m, west to east
const Bay B_KENMORE[9] = {{B_CORNER, 3.65}, {B_SINGLE, 2.45}, {B_TRIPLE, 4.2}, {B_SINGLE, 2.45}, {B_ENTRY, 5.4}, {B_SINGLE, 2.45}, {B_TRIPLE, 4.2},
                          {B_SINGLE, 2.45}, {B_END, 2.8}};                                                                                 // 30.05 m, north to south
const Bay B_ALLEY[7] = {{B_CORNER, 3.6}, {B_SINGLE, 2.0}, {B_PAIR, 3.0}, {B_SINGLE, 1.8}, {B_SINGLE, 1.8}, {B_PAIR, 3.0}, {B_PLAIN, 0.93}};  // 16.13 m, north to south

// patterns in the brick of a recessed spandrel: an X between a band over and under it; a diamond
void xpanel(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    strip(mb, w, s0 + 0.05, y0 + 0.06, s1 - 0.05, y1 - 0.06, 0.1, d, c); strip(mb, w, s0 + 0.05, y1 - 0.06, s1 - 0.05, y0 + 0.06, 0.1, d, c);
    rect(mb, w, s0, s1, y1 - 0.07, y1, d, c); rect(mb, w, s0, s1, y0, y0 + 0.07, d, c);
}
void diamond(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    const double sc = (s0 + s1) / 2, yc = (y0 + y1) / 2;
    strip(mb, w, sc, y0, s1, yc, 0.1, d, c); strip(mb, w, s1, yc, sc, y1, 0.1, d, c); strip(mb, w, sc, y1, s0, yc, 0.1, d, c); strip(mb, w, s0, yc, sc, y0, 0.1, d, c);
    rect(mb, w, sc - 0.07, sc + 0.07, yc - 0.07, yc + 0.07, d, c);
}
// a strip of white terra-cotta quoins up the wall at s, its blocks long and short by turns (`side`: -1 or +1 to let them reach
// to that side only, at a corner)
void quoins(MeshBuilder& mb, const Wall& w, double s, double y0, double y1, int side) {
    block(mb, w, s - 0.15, s + 0.15, y0, y1, 0, 0.05, BTC, false);
    if (!CLOSE) return;
    int i = 0;
    for (double y = y0 + 0.06; y + 0.3 < y1; y += 0.6, i++) {
        const double hw = i % 2 ? 0.36 : 0.25;
        rect(mb, w, side > 0 ? s - 0.15 : s - hw, side < 0 ? s + 0.15 : s + hw, y, y + 0.3, 0.055, BTC);
    }
}
// a shield of white terra cotta in a panel, under a window of the second storey
void shield(MeshBuilder& mb, const Wall& w, double s, double y, double d) {
    block(mb, w, s - 0.44, s + 0.44, y - 0.21, y + 0.21, d, d + 0.05, BTC, false);
    if (!CLOSE) return;
    rect(mb, w, s - 0.15, s + 0.15, y - 0.02, y + 0.17, d + 0.07, scale(BTC, 0.9));
    tri(mb, w.W(s - 0.15, y - 0.02, d + 0.07), w.W(s + 0.15, y - 0.02, d + 0.07), w.W(s, y - 0.19, d + 0.07), scale(BTC, 0.9), w.n);
}
// a Gothic niche of white terra cotta on a pier: a corbel, a shadowed recess between two shafts, a lintel, a gable with a blind
// trefoil, a finial; y0 its foot, h its height
void niche(MeshBuilder& mb, const Wall& w, double s, double y0, double h) {
    const double hw = 0.3, d = 0.16, yc = y0 + h * 0.62, yg = y0 + h * 0.9;
    block(mb, w, s - hw - 0.04, s + hw + 0.04, y0, y0 + 0.3, 0, d + 0.05, BTC);
    if (!CLOSE) return;
    rect(mb, w, s - hw + 0.07, s + hw - 0.07, y0 + 0.3, yc, 0.01, scale(BTC, 0.5));
    block(mb, w, s - hw, s - hw + 0.07, y0 + 0.3, yc, 0, d, BTC, false); block(mb, w, s + hw - 0.07, s + hw, y0 + 0.3, yc, 0, d, BTC, false);
    block(mb, w, s - hw - 0.03, s + hw + 0.03, yc, yc + 0.12, 0, d + 0.03, BTC);
    const V3 l = w.W(s - hw - 0.03, yc + 0.12, d + 0.03), r = w.W(s + hw + 0.03, yc + 0.12, d + 0.03), t = w.W(s, yg, d + 0.03);
    tri(mb, l, r, t, BTC, w.n);
    face(mb, l, t, w.W(s, yg, 0), w.W(s - hw - 0.03, yc + 0.12, 0), scale(BTC, 1.05), w.n + UP - w.t);
    face(mb, t, r, w.W(s + hw + 0.03, yc + 0.12, 0), w.W(s, yg, 0), scale(BTC, 0.95), w.n + UP + w.t);
    tri(mb, w.W(s - 0.12, yc + 0.22, d + 0.035), w.W(s + 0.12, yc + 0.22, d + 0.035), w.W(s, yc + 0.48, d + 0.035), scale(BTC, 0.62), w.n);
    block(mb, w, s - 0.05, s + 0.05, yg, y0 + h, 0, 0.1, BTC, false);
}
// the crown over a recessed bay: a raised panel of white terra cotta standing out of the parapet, its middle a step higher, n blind
// lancets in it
void gable(MeshBuilder& mb, const Wall& w, double s0, double s1, int n) {
    const double y0 = BROOF + 0.1, y1 = 40.7, y2 = 41.15, m0 = s0 + (s1 - s0) * 0.28, m1 = s1 - (s1 - s0) * 0.28;
    block(mb, w, s0, s1, y0, y1, -0.15, 0.16, BTC, false);
    block(mb, w, m0, m1, y1, y2, -0.15, 0.16, BTC, false);
    block(mb, w, s0 - 0.05, s1 + 0.05, y1 - 0.1, y1, 0.16, 0.22, scale(BTC, 1.03), true);
    block(mb, w, m0 - 0.05, m1 + 0.05, y2 - 0.1, y2, 0.16, 0.22, scale(BTC, 1.03), true);
    if (!CLOSE) return;
    for (int i = 0; i < n; i++) {
        const double c = s0 + (s1 - s0) * (i + 0.5) / n, hw = m_min(0.2, (s1 - s0) / n * 0.28);
        rect(mb, w, c - hw, c + hw, 38.75, 40.05, 0.165, scale(BTC, 0.56));
        tri(mb, w.W(c - hw, 40.05, 0.165), w.W(c + hw, 40.05, 0.165), w.W(c, 40.38, 0.165), scale(BTC, 0.56), w.n);
    }
}
// a corner bay's crown: the parapet carried up as a low tower with merlons
void battlement(MeshBuilder& mb, const Wall& w, double s0, double s1) {
    block(mb, w, s0, s1, BPAR - 0.2, 40.55, -0.2, 0.08, BTC, false);
    const int n = 3;
    for (int i = 0; i < n; i++) {
        const double c = s0 + (s1 - s0) * (i + 0.5) / n, hw = (s1 - s0) / n * 0.3;
        block(mb, w, c - hw, c + hw, 40.55, 41.2, -0.2, 0.08, BTC, false);
    }
}
// One front of the front block (the two street fronts, and the alley side of the front block): its bays from s = 0 along the
// wall, from the shops' cornice to the parapet: each storey's windows, the recessed bays' patterned spandrels, the corner bays'
// quoins, diamonds and battlements, and on the street fronts the second storey's shields, the niches on the piers and the
// crown's panels and pinnacles
void b_bays(MeshBuilder& mb, const Wall& w, const Bay* bays, int nb, int seed, bool street) {
    double a = 0;
    for (int i = 0; i < nb; i++) {
        const Bay& b = bays[i]; const double c = a + b.w / 2, e = a + b.w;
        const bool rec = b.kind == B_PAIR || b.kind == B_TRIPLE;
        const double d = rec ? -RD : 0;
        double xs[3]; int nx = 0; double ww = 0.98;
        if (b.kind == B_PAIR) { xs[nx++] = c - 0.62; xs[nx++] = c + 0.62; }
        else if (b.kind == B_TRIPLE) { ww = 0.92; xs[nx++] = c - 1.1; xs[nx++] = c; xs[nx++] = c + 1.1; }
        else if (b.kind == B_ENTRY) { xs[nx++] = c - 1.3; xs[nx++] = c + 1.3; }
        else if (b.kind != B_PLAIN) xs[nx++] = c;
        Hole hs[36]; int nh = 0;
        for (int k = 2; k <= 12; k++) for (int j = 0; j < nx; j++) hs[nh++] = Hole{xs[j] - ww / 2, xs[j] + ww / 2, bsill(k), bhead(k)};
        const double ytop = rec ? BROOF : BPAR;
        holed(mb, w, a, e, BB, ytop, hs, nh, BBRICK, d);
        for (int q = 0; q < nh; q++) sash(mb, w, hs[q], 0.12, room(seed * 37 + i * 5 + q % nx, q / nx, 0.6), BBRICK, BSASH, 2, d);
        if (rec) {
            rect(mb, w, a, e, BROOF, BPAR, 0, BBRICK);                                            // the parapet over it, in the front's plane
            if (CLOSE) {
                face(mb, w.W(a, BB, 0), w.W(a, BROOF, 0), w.W(a, BROOF, d), w.W(a, BB, d), scale(BBRICK, 0.8), w.t);
                face(mb, w.W(e, BB, 0), w.W(e, BROOF, 0), w.W(e, BROOF, d), w.W(e, BB, d), scale(BBRICK, 0.8), w.t * -1.0);
                face(mb, w.W(a, BROOF, 0), w.W(e, BROOF, 0), w.W(e, BROOF, d), w.W(a, BROOF, d), scale(BBRICK, 0.6), UP * -1.0);
            }
        }
        if (CLOSE && (rec || b.kind == B_ENTRY || b.kind == B_CORNER))                            // the spandrels' patterns, third storey up
            for (int k = 3; k <= 12; k++) for (int j = 0; j < nx; j++) {
                const double s0 = xs[j] - ww / 2 + 0.03, s1 = xs[j] + ww / 2 - 0.03, y0 = bhead(k - 1) + 0.14, y1 = bsill(k) - 0.14;
                if (b.kind == B_CORNER) diamond(mb, w, s0, s1, y0, y1, d + 0.025, scale(BBRICK, 0.82));
                else xpanel(mb, w, s0, s1, y0, y1, d + 0.025, scale(BBRICK, 0.82));
            }
        if (b.kind == B_CORNER) {                                                                // quoins at its edges, the one at the corner reaching inward only
            quoins(mb, w, a + 0.16, BB, BCOP - 0.02, i == 0 ? 1 : 0); quoins(mb, w, e - 0.16, BB, BCOP - 0.02, i == nb - 1 ? -1 : 0);
            battlement(mb, w, a, e);
        }
        if (street) {
            for (int j = 0; j < nx; j++) shield(mb, w, xs[j], bsill(2) - 0.42, d);              // under the second storey's windows
            const bool lc = i > 0 && bays[i - 1].kind == B_CORNER, rc = i + 1 < nb && bays[i + 1].kind == B_CORNER;
            if (rec) {
                if (!lc) niche(mb, w, a - 0.42, bsill(2) - 0.35, 3.5);                           // the niches on the piers either side
                if (!rc) niche(mb, w, e + 0.42, bsill(2) - 0.35, 3.5);
                gable(mb, w, a + 0.1, e - 0.1, nx == 3 ? 4 : 3);
                pinnacle(mb, w, a, 0.06, 0.2, BCOP - 0.05, 40.9, 41.7, BTC); pinnacle(mb, w, e, 0.06, 0.2, BCOP - 0.05, 40.9, 41.7, BTC);
            }
            if (b.kind == B_ENTRY) for (int q = -1; q <= 1; q++) {
                niche(mb, w, c + q * 2.62, bsill(2) - 0.35, 3.5); niche(mb, w, c + q * 2.62, bfl(11) + 0.5, 3.5);
            }
        }
        a = e;
    }
}
// the shops along a street front from s0 to s1 in n bays: white terra-cotta piers on a granite base, plate glass and transoms in
// bronze, a band for the sign; the bay `door` (or -1) the hotel's entrance instead
void b_shops(MeshBuilder& mb, const Wall& w, double s0, double s1, int n, int seed, int door) {
    const double pw = 0.6, bw = (s1 - s0) / n, top = 4.45;
    for (int i = 0; i <= n; i++) {
        const double x = s0 + bw * i, a = i == 0 ? x : x - pw / 2, b = i == n ? x : x + pw / 2;
        block(mb, w, a, b, FY, top, 0, 0.06, BTC, false);
        if (CLOSE) block(mb, w, a - 0.03, b + 0.03, FY, 0.45, 0.06, 0.1, BGRANITE, false);
    }
    for (int i = 0; i < n; i++) {
        const double a = s0 + bw * i + (i == 0 ? pw : pw / 2), b = s0 + bw * (i + 1) - (i == n - 1 ? pw : pw / 2), hh = hash2(seed * 13 + i, 71);
        if (i == door) {
            // the entrance: a recess with bronze doors, a transom over them, the canopy over the walk [assumed]
            const double in = 1.1, cc = (a + b) / 2;
            rect(mb, w, a, b, FY, 0.0, 0.0, BGRANITE);
            face(mb, w.W(a, 0, 0), w.W(a, 3.3, 0), w.W(a, 3.3, -in), w.W(a, 0, -in), scale(BTC, 0.8), w.t);
            face(mb, w.W(b, 0, 0), w.W(b, 3.3, 0), w.W(b, 3.3, -in), w.W(b, 0, -in), scale(BTC, 0.8), w.t * -1.0);
            face(mb, w.W(a, 3.3, 0), w.W(b, 3.3, 0), w.W(b, 3.3, -in), w.W(a, 3.3, -in), scale(BTC, 0.6), UP * -1.0);
            rect(mb, w, a, b, 0, 2.6, -in, pane(K(0.22, 0.17, 0.11), hh));
            rect(mb, w, a, b, 2.6, 3.3, -in, pane(K(0.14, 0.13, 0.11), hh * 0.5));
            rect(mb, w, a, b, 3.3, top, 0.0, BTC);
            if (CLOSE) {
                for (int k = 0; k <= 4; k++) { const double x = a + (b - a) * k / 4; rect(mb, w, x - 0.05, x + 0.05, 0, 2.6, -in + 0.02, BBRONZE); }
                rect(mb, w, a, b, 2.55, 2.68, -in + 0.02, BBRONZE);
                // the canopy: a flat roof hung from rods, its fascia of bronze, lamps under its edge
                const double ca = cc - 1.9, cb = cc + 1.9, cy = 3.55, out = 3.0;
                face(mb, w.W(ca, cy, 0), w.W(cb, cy, 0), w.W(cb, cy, out), w.W(ca, cy, out), K(0.20, 0.19, 0.18), UP);
                face(mb, w.W(ca, cy - 0.02, 0), w.W(cb, cy - 0.02, 0), w.W(cb, cy - 0.02, out), w.W(ca, cy - 0.02, out), K(0.55, 0.53, 0.48), UP * -1.0);
                block(mb, w, ca, cb, cy - 0.45, cy + 0.15, out - 0.12, out, BBRONZE);
                face(mb, w.W(ca, cy - 0.45, 0.1), w.W(ca, cy - 0.45, out), w.W(ca, cy + 0.15, out), w.W(ca, cy + 0.15, 0.1), BBRONZE, w.t * -1.0);
                face(mb, w.W(cb, cy - 0.45, 0.1), w.W(cb, cy - 0.45, out), w.W(cb, cy + 0.15, out), w.W(cb, cy + 0.15, 0.1), BBRONZE, w.t);
                for (int k = 0; k <= 5; k++) rect(mb, w, ca + 0.3 + k * 0.66, ca + 0.42 + k * 0.66, cy - 0.5, cy - 0.47, out + 0.005, BULB);
                for (int e2 = -1; e2 <= 1; e2 += 2) strip(mb, Wall{w.W(cc + e2 * 1.6, 0, 0), w.n, w.t * (double)e2, 0}, 0.05, 5.0, out - 0.1, cy + 0.15, 0.05, 0, K(0.15, 0.15, 0.15));
            }
            continue;
        }
        rect(mb, w, a, b, FY, 0.5, -0.06, BGRANITE);                                                // the base under the glass
        rect(mb, w, a, b, 0.5, 3.0, -0.25, shop_glass(hh));                                          // plate glass, set back
        rect(mb, w, a, b, 3.1, 3.75, -0.25, pane(K(0.13, 0.13, 0.12), 0.6 * hh));                   // the transom
        rect(mb, w, a, b, 3.85, top, -0.03, K(0.16, 0.17, 0.16));                                   // the sign band
        if (!CLOSE) continue;
        face(mb, w.W(a, 0.5, -0.06), w.W(b, 0.5, -0.06), w.W(b, 0.5, -0.25), w.W(a, 0.5, -0.25), scale(BGRANITE, 1.3), UP);
        rect(mb, w, a, b, 3.0, 3.1, -0.23, BBRONZE); rect(mb, w, a, b, 3.75, 3.85, -0.2, BBRONZE);
        face(mb, w.W(a, 3.85, 0), w.W(b, 3.85, 0), w.W(b, 3.85, -0.25), w.W(a, 3.85, -0.25), scale(BTC, 0.55), UP * -1.0);
        const int nm = (int)((b - a) / 1.6);
        for (int k = 1; k <= nm; k++) { const double x = a + (b - a) * k / (nm + 1); rect(mb, w, x - 0.04, x + 0.04, 0.5, 3.75, -0.23, BBRONZE); }
    }
}
// a back wall of common brick from s0 to s1, up to `top`: rows of plain windows at the s positions given, a band of lighter brick
// at every storey's sills
void b_back(MeshBuilder& mb, const Wall& w, double s0, double s1, double top, const double* cols, int nc, int seed) {
    rect(mb, w, s0, s1, FY, top, 0, BCOMMON);
    for (int k = 2; k <= 12; k++) {
        if (CLOSE) rect(mb, w, s0, s1, bsill(k) - 0.14, bsill(k) - 0.02, 0.015, K(0.66, 0.62, 0.56));
        for (int j = 0; j < nc; j++) back_window(mb, w, Hole{cols[j] - 0.5, cols[j] + 0.5, bsill(k), bhead(k)}, room(seed * 31 + j, k, 0.5), K(0.70, 0.66, 0.6));
    }
    for (int j = 0; j < nc; j++) back_window(mb, w, Hole{cols[j] - 0.5, cols[j] + 0.5, 1.2, 3.2}, room(seed * 31 + j, 1, 0.3), K(0.70, 0.66, 0.6));
    block(mb, w, s0, s1, top - 0.25, top, 0, 0.08, scale(BTC, 0.9), false);                       // the coping
}
// the screen over the middle of the Kenmore front: a wall of white terra cotta standing up from the parapet with five tall arched
// openings through it, its ends carried up as piers under domed caps
void b_screen(MeshBuilder& mb, const Wall& w, double s0, double s1) {
    const double y0 = BPAR, y1 = 42.25, th = 0.3, r = 0.38, ys = 41.3, yb = 40.0;
    const int n = 5; Hole h[n]; double cs[n];
    for (int i = 0; i < n; i++) { cs[i] = s0 + 0.9 + (s1 - s0 - 1.8) * (i + 0.5) / n; h[i] = Hole{cs[i] - r, cs[i] + r, yb, ys + r}; }
    if (!CLOSE) { block(mb, w, s0, s1, y0, y1, -th, 0.02, BTC, false); return; }
    const Wall wb = back_of(w, -th);
    for (int side = 0; side < 2; side++) {
        const Wall& ww = side ? wb : w; const Col cc = side ? scale(BTC, 0.85) : BTC; const double dd = side ? 0.0 : 0.02;
        holed(mb, ww, s0, s1, y0, y1, h, n, cc, dd);
        for (int i = 0; i < n; i++) arch_spandrels(mb, ww, cs[i], r, ys, cs[i] - r, cs[i] + r, ys + r, dd, cc, 8);
    }
    for (int i = 0; i < n; i++) {
        face(mb, w.W(cs[i] - r, yb, 0.02), w.W(cs[i] - r, ys, 0.02), w.W(cs[i] - r, ys, -th), w.W(cs[i] - r, yb, -th), scale(BTC, 0.75), w.t);
        face(mb, w.W(cs[i] + r, yb, 0.02), w.W(cs[i] + r, ys, 0.02), w.W(cs[i] + r, ys, -th), w.W(cs[i] + r, yb, -th), scale(BTC, 0.75), w.t * -1.0);
        face(mb, w.W(cs[i] - r, yb, 0.02), w.W(cs[i] + r, yb, 0.02), w.W(cs[i] + r, yb, -th), w.W(cs[i] - r, yb, -th), scale(BTC, 1.02), UP);
        arch_soffit(mb, w, cs[i], r, ys, 0.02, -th, BTC, 8);
    }
    block(mb, w, s0 - 0.05, s1 + 0.05, y1, y1 + 0.18, -th - 0.05, 0.1, scale(BTC, 1.03));            // its coping
    for (int e2 = 0; e2 < 2; e2++) {                                                                   // the end piers and their domes
        const double sc = e2 ? s1 - 0.35 : s0 + 0.35;
        pinnacle(mb, w, sc, -th / 2, 0.42, y0, 43.0, 43.0, BTC);
        const V3 o = w.W(sc, 0, -th / 2); const double ou = dot(o - C, E), ov = dot(o - C, S);
        const double rr[6] = {0.5, 0.48, 0.42, 0.3, 0.12, 0.0}, yy[6] = {43.0, 43.15, 43.35, 43.55, 43.72, 43.78};
        lathe(mb, ou, ov, rr, yy, 6, 8, BTC);
    }
}
// the roofs over the U and the penthouses
void b_roofs(MeshBuilder& mb) {
    flat(mb, BU0, BN, BU1, BN, BU1, BC, BU0, BC, BREAR, BTAR);                    // the front block
    flat(mb, BWU, BC, BWI, BC, BWI, BSW, BWU, BSW, BREAR, BTAR);                  // the west wing
    flat(mb, BU0, BC, BWU, BC, BWU, BWS, BU0, BWS, BREAR, BTAR);                  // (its alley side's step)
    flat(mb, BEI, BC, BU1, BC, BU1, BSE, BEI, BSE, BREAR, BTAR);                  // the east wing
    box(mb, BWU, BWU + 5.7, BSW - 5.75, BSW, BREAR, 42.0, BCOMMON, BTAR);         // over the west wing's end, seen from the 'L'
    box(mb, 13.0, 19.0, -4.0, 1.5, BREAR, 41.6, BCOMMON, BTAR);                   // the elevators' penthouse behind the screen
}

void bryn_mawr(MeshBuilder& mb) {
    const Wall wN = wall_out(BU0, BN, BU1, BN, 0, -1);                  // Bryn Mawr Avenue: s from the alley east
    const Wall wK = wall_out(BU1, BN, BU1, BSE, 1, 0);                  // Kenmore Avenue: s from Bryn Mawr south
    const Wall wA = wall_out(BU0, BN, BU0, BWS, -1, 0);                 // the alley side of the front block: s from Bryn Mawr south
    const Wall wAW = wall_out(BWU, BWS, BWU, BSW, -1, 0);               // the west wing's alley side, beyond the step
    const Wall wStep = wall_out(BU0, BWS, BWU, BWS, 0, 1);              // the step, facing south
    const Wall wWS = wall_out(BWU, BSW, BWI, BSW, 0, 1);                // the west wing's south end
    const Wall wWI = wall_out(BWI, BC, BWI, BSW, 1, 0);                 // the court: the west wing's side, the front block's back, the east wing's side
    const Wall wCN = wall_out(BWI, BC, BEI, BC, 0, 1);
    const Wall wEI = wall_out(BEI, BC, BEI, BSE, -1, 0);
    const Wall wES = wall_out(BEI, BSE, BU1, BSE, 0, 1);                // the east wing's south end
    if (!CLOSE) {
        // far off: the walls, the white ground storey and crown, each bay's windows as rows two storeys high, the roofs
        const Wall fronts[3] = {wN, wK, wA};
        const Bay* fb[3] = {B_NORTH, B_KENMORE, B_ALLEY}; const int fn[3] = {15, 9, 7};
        for (int f = 0; f < 3; f++) {
            const Wall& w = fronts[f];
            rect(mb, w, 0, w.len, FY, BPAR, 0, BBRICK);
            rect(mb, w, 0, w.len, FY, BB, 0.03, f < 2 ? BTC : BBRICK);
            rect(mb, w, 0, w.len, BPAR - 0.3, BCOP, 0.03, BTC);
            double a = 0;
            for (int i = 0; i < fn[f]; i++) {
                const Bay& b = fb[f][i]; const double hw = b.kind == B_TRIPLE ? 1.6 : b.kind == B_PAIR || b.kind == B_ENTRY ? 1.15 : 0.5;
                if (b.kind != B_PLAIN) for (int k = 2; k <= 12; k += 2) rect(mb, w, a + b.w / 2 - hw, a + b.w / 2 + hw, bsill(k), bhead(k < 12 ? k + 1 : k), 0.05, room(f * 97 + i, k, 0.6));
                if (f < 2 && (b.kind == B_PAIR || b.kind == B_TRIPLE)) rect(mb, w, a + 0.1, a + b.w - 0.1, BCOP, 40.8, 0.05, BTC);
                a += b.w;
            }
        }
        const Wall backs[7] = {wAW, wStep, wWS, wWI, wCN, wEI, wES};
        for (int f = 0; f < 7; f++) {
            const Wall& w = backs[f];
            rect(mb, w, 0, w.len, FY, BREAR, 0, BCOMMON);
            if (w.len > 3) for (int k = 2; k <= 12; k += 2) rect(mb, w, 0.8, w.len - 0.8, bsill(k), bhead(k) - 0.6, 0.05, room(500 + f, k, 0.5));
        }
        b_roofs(mb);
        rect(mb, wK, 10.3, 20.6, BCOP, 42.4, 0.05, BTC);
        return;
    }
    // ---- the street fronts and the alley side of the front block ----
    b_bays(mb, wN, B_NORTH, 15, 1, true);
    b_bays(mb, wK, B_KENMORE, 9, 2, true);
    b_bays(mb, wA, B_ALLEY, 7, 3, false);
    // the white pilasters flanking the alley side's middle bay, and its raised parapet [estimated from the view from the 'L']
    block(mb, wA, 5.35, 5.6, BB, BCOP + 0.9, 0, 0.06, BTC, false); block(mb, wA, 8.6, 8.85, BB, BCOP + 0.9, 0, 0.06, BTC, false);
    block(mb, wA, 4.3, 13.4, BPAR, 40.75, -0.2, 0.04, BBRICK, false);
    block(mb, wA, 4.2, 13.5, 40.75, 40.95, -0.25, 0.1, BTC);
    // ---- the ground storey: the shops along Bryn Mawr Avenue and Kenmore, the entrance under the Kenmore front's middle bay;
    // the alley side's base ----
    b_shops(mb, wN, 0, wN.len, 9, 11, -1);
    b_shops(mb, wK, 0, 12.75, 2, 12, -1);
    b_shops(mb, wK, 12.75, 18.15, 1, 13, 0);
    b_shops(mb, wK, 18.15, 25.6, 1, 14, -1);
    {
        Hole hk[2] = {{26.3, 27.4, 1.1, 3.3}, {28.3, 29.4, 1.1, 3.3}};                                // the south end of the Kenmore front
        holed(mb, wK, 25.6, wK.len, FY, BB, hk, 2, BTC);
        for (int j = 0; j < 2; j++) sash(mb, wK, hk[j], 0.15, room(900 + j, 1, 0.4), BTC, BSASH, 2);
        Hole ha[3] = {{0.7, 3.0, 0.6, 3.3}, {6.5, 7.5, 1.8, 3.4}, {11.0, 12.6, 0.0, 2.5}};          // the alley side: the corner shop's side window, a window, a door
        holed(mb, wA, 0, wA.len, FY, BB, ha, 3, BTC);
        rect(mb, wA, ha[0].s0, ha[0].s1, ha[0].y0, ha[0].y1, -0.2, shop_glass(0.37));
        sash(mb, wA, ha[1], 0.15, room(910, 1, 0.3), BTC, BSASH, 2);
        rect(mb, wA, ha[2].s0, ha[2].s1, ha[2].y0, ha[2].y1, -0.15, K(0.30, 0.24, 0.18));
    }
    {
        // the cornice over the shops, round the street fronts and the alley corner: its band, a row of rosettes, the corona
        const P2 path[4] = {{BU0, BN + 3.6}, {BU0, BN}, {BU1, BN}, {BU1, BSE}};
        const double py[8] = {4.45, 4.45, 4.62, 4.62, 4.98, 5.12, 5.3, 5.3}, pd[8] = {0, 0.08, 0.08, 0.16, 0.16, 0.52, 0.52, 0};
        moulding(mb, path, 4, py, pd, 8, BTC);
        for (int f = 0; f < 3; f++) {
            const Wall& w = f == 0 ? wN : f == 1 ? wK : wA; const double l = f == 2 ? 3.6 : w.len;
            for (double x = 0.35; x < l - 0.2; x += 0.75) rect(mb, w, x - 0.11, x + 0.11, 4.69, 4.91, 0.165, scale(BTC, 0.78));
        }
        // the coping along the street fronts' parapet
        const P2 cp[4] = {{BU0, BWS}, {BU0, BN}, {BU1, BN}, {BU1, BSE}};
        const double cy[5] = {BPAR, BPAR, BCOP - 0.08, BCOP, BCOP}, cd[5] = {0, 0.1, 0.14, 0.14, 0};
        moulding(mb, cp, 4, cy, cd, 5, BTC);
    }
    // ---- the screen over the Kenmore front's middle; the vertical sign at the corner of Kenmore (the postcard) [assumed lit] ----
    b_screen(mb, wK, 3.65 + 2.45 + 4.2, 3.65 + 2.45 + 4.2 + 2.45 + 5.4 + 2.45);
    blade(mb, wN.W(wN.len - 0.55, 0, 0.06), wN.n, 1.0, 6.5, 14.0, "BRYN MAWR", nullptr, "HOTEL", 0.6, K(0.09, 0.10, 0.17), K(0.55, 0.52, 0.45), BULB);
    // ---- the back: the west wing's alley side and the step, the court, the wings' south ends, in common brick ----
    {
        const double c1[5] = {1.3, 3.8, 6.3, 9.6, 12.2}; b_back(mb, wAW, 0, wAW.len, BREAR, c1, 5, 21);
        const double c2[1] = {1.45}; b_back(mb, wStep, 0, wStep.len, BREAR, c2, 1, 22);
        const double c3[4] = {1.6, 4.4, 7.2, 9.9}; b_back(mb, wWS, 0, wWS.len, BREAR, c3, 4, 23);
        const double c4[5] = {1.6, 4.6, 7.8, 10.9, 14.2}; b_back(mb, wWI, 0, wWI.len, BREAR, c4, 5, 24);
        const double c5[5] = {1.7, 5.0, 8.6, 12.2, 15.6}; b_back(mb, wCN, 0, wCN.len, BREAR, c5, 5, 25);
        const double c6[5] = {1.6, 4.6, 7.8, 10.9, 14.6}; b_back(mb, wEI, 0, wEI.len, BREAR, c6, 5, 26);
        const double c7[4] = {1.6, 4.9, 8.4, 11.8}; b_back(mb, wES, 0, wES.len, BREAR, c7, 4, 27);
    }
    // ---- the roofs and the penthouses ----
    b_roofs(mb);
    {
        const Wall wp = wall_out(BWU, BSW - 5.75, BWU, BSW, -1, 0);
        back_window(mb, wp, Hole{2.3, 3.3, 39.3, 41.0}, room(950, 1, 0.3), K(0.7, 0.66, 0.6));
        block(mb, wp, -0.05, wp.len + 0.05, 41.8, 42.0, 0, 0.08, scale(BTC, 0.9));
    }
    box(mb, -2.0, 0.5, -10.0, -7.5, BREAR, 40.4, K(0.36, 0.33, 0.31), BTAR);                       // a skylight's box over the stairs
}
}   // namespace

// ============================================================================================================================
// The Belle Shore Apartment Hotel
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap way 210390940) in the frame, u east along the street grid (1.3 degrees north of the frame's east), v
// south, from the outline's middle: 44.7 m along Bryn Mawr Avenue (south) by 20.2 m along Winthrop Avenue (west), the alley on
// the east, a shallow light court in the north wall.
const double LU0 = -22.33, LU1 = 22.40, LN = -10.12, LSV = 10.06;
// Heights [estimated]: the shops to 4.9 m under the frieze; the second storey to 8.3 m, both in green terra cotta; storeys of 2.95
// m in cream brick to the green stringcourse at 23.05 m; the eighth storey over it; a green band at 26.1 m, the frieze, the
// coping at 27.7 m
const double LG = 4.9, L2 = 8.3, LFL = 2.95, LSC = L2 + 5 * LFL, L8 = LSC + 0.22, LBAND = 26.1, LFR0 = 26.35, LFR1 = 27.35, LCOP = 27.7, LROOF = 26.2;
double lfl(int k) { return k == 2 ? LG : k == 8 ? L8 : L2 + (k - 3) * LFL; }
double lsill(int k) { return k == 2 ? LG + 0.75 : lfl(k) + 0.72; }
double lhead(int k) { return k == 2 ? L2 - 0.72 : k == 8 ? LBAND - 0.5 : lfl(k) + 2.22; }
const Col LBRICK = K(0.80, 0.75, 0.59), LBRICK2 = K(0.71, 0.66, 0.52), LGREEN = K(0.30, 0.56, 0.42), LGREEN2 = K(0.38, 0.63, 0.48), LGREEN3 = K(0.26, 0.50, 0.37),
          LCREAM = K(0.82, 0.80, 0.64), LGOLD = K(0.74, 0.56, 0.32), LGOLD2 = K(0.86, 0.71, 0.40), LBLACK = K(0.06, 0.06, 0.06), LSALMON = K(0.76, 0.45, 0.36),
          LRED = K(0.55, 0.19, 0.13), LBLUE = K(0.45, 0.66, 0.74), LSASH = K(0.80, 0.78, 0.70), LTAR = K(0.27, 0.26, 0.25), LWOOD = K(0.40, 0.25, 0.15);
// The fronts' columns of windows, s from Winthrop's north end (Winthrop) and from Winthrop (Bryn Mawr). Frames: bands of green terra
// cotta round three windows (Winthrop) or two (Bryn Mawr) a storey, from the second storey's top to the stringcourse, the one
// with a crest carried on up through the eighth storey. Singles: one window a storey under a green hood, figures beside it in the
// second storey. Flutes: groups of vertical ribs in the brick.
struct Frame { double c, w; int n; bool crest; };
const Frame LW_FRAMES[3] = {{2.04, 2.95, 3, false}, {6.1, 2.95, 3, false}, {9.9, 2.95, 3, true}};
const double LW_SINGLES[2] = {13.8, 17.8}; const double LW_FLUTES[3][2] = {{12.25, 13.05}, {15.0, 16.7}, {18.85, 19.65}};
const double LS_SINGLE = 2.0; const double LS_FLUTES[2][2] = {{0.55, 1.25}, {2.75, 3.55}};
const int LS_NFRAMES = 14;
Frame ls_frame(int i) {                                                                // Bryn Mawr's frames, west to east: three, the crest, ten
    if (i < 3) return Frame{4.3 + 2.9 * i + 1.175, 2.35, 2, false};
    if (i == 3) return Frame{13.8, 1.6, 1, true};
    return Frame{15.15 + 2.9 * (i - 4) + 1.175, 2.35, 2, false};
}
// the windows' centres within a frame, and their width
int frame_windows(const Frame& f, double* xs, double& ww) {
    if (f.n == 3) { ww = 0.68; xs[0] = f.c - 0.83; xs[1] = f.c; xs[2] = f.c + 0.83; return 3; }
    if (f.n == 2) { ww = 0.8; xs[0] = f.c - 0.475; xs[1] = f.c + 0.475; return 2; }
    ww = 0.86; xs[0] = f.c; return 1;
}
// a frame's green terra cotta: its sides, the fluted spandrels under and over each window from the third storey to the seventh
// (to the eighth if it has a crest), a little gold ornament in each, the crest at the stringcourse or a gold drop under it
void l_frame(MeshBuilder& mb, const Wall& w, const Frame& f) {
    const double a = f.c - f.w / 2, b = f.c + f.w / 2, y1 = f.crest ? LBAND : LSC, sw = 0.3;
    block(mb, w, a, a + sw, L2, y1, 0, 0.07, LGREEN, false); block(mb, w, b - sw, b, L2, y1, 0, 0.07, LGREEN, false);
    if (!CLOSE) { rect(mb, w, a + sw, b - sw, L2, y1, 0.02, scale(LGREEN, 0.9)); return; }
    const int top = f.crest ? 8 : 7;
    for (int k = 3; k <= top + 1; k++) {
        const double y0 = k == 3 ? L2 : lhead(k - 1), yt = k == top + 1 ? y1 : lsill(k);
        if (yt - y0 < 0.1) continue;
        rect(mb, w, a + sw, b - sw, y0, yt, 0.03, LGREEN2);
        if (yt - y0 > 0.4) {
            for (double x = a + sw + 0.12; x < b - sw - 0.08; x += 0.16) rect(mb, w, x - 0.025, x + 0.025, y0 + 0.06, yt - 0.06, 0.035, scale(LGREEN2, 0.86));
            rect(mb, w, f.c - 0.14, f.c + 0.14, (y0 + yt) / 2 - 0.1, (y0 + yt) / 2 + 0.1, 0.045, LGOLD2);
        }
    }
    if (f.crest) {
        block(mb, w, a - 0.1, b + 0.1, LSC - 0.5, LSC + 0.35, 0, 0.16, LGREEN);
        rect(mb, w, f.c - 0.4, f.c + 0.4, LSC - 0.4, LSC + 0.25, 0.165, LGOLD);
    } else block(mb, w, f.c - 0.22, f.c + 0.22, LSC - 0.45, LSC - 0.05, 0.07, 0.14, LGOLD2);
}
// a single window's green hood: a lintel with a bundle of papyrus in the middle and a scroll at each end
void l_hood(MeshBuilder& mb, const Wall& w, double c, double y) {
    block(mb, w, c - 0.62, c + 0.62, y, y + 0.3, 0, 0.12, LGREEN);
    if (!CLOSE) return;
    block(mb, w, c - 0.12, c + 0.12, y - 0.05, y + 0.38, 0.12, 0.18, LGREEN2);
    for (int e2 = -1; e2 <= 1; e2 += 2) block(mb, w, c + e2 * 0.62 - 0.1, c + e2 * 0.62 + 0.1, y - 0.08, y + 0.34, 0.12, 0.17, LGREEN2);
}
// a figure in a panel of green terra cotta beside a window of the second storey: a woman with her arms raised holding a drape, a
// vase of roses either side of her
void l_figure(MeshBuilder& mb, const Wall& w, double c, double y0, double y1) {
    block(mb, w, c - 0.3, c + 0.3, y0, y1, 0, 0.06, LGREEN, false);
    if (!CLOSE) return;
    const double h = y1 - y0, d = 0.09;
    rect(mb, w, c - 0.08, c + 0.08, y0 + 0.08, y0 + h * 0.78, d, LGREEN2);
    rect(mb, w, c - 0.06, c + 0.06, y0 + h * 0.8, y0 + h * 0.9, d, LGREEN2);
    strip(mb, w, c - 0.08, y0 + h * 0.74, c - 0.22, y0 + h * 0.95, 0.05, d, LGREEN2); strip(mb, w, c + 0.08, y0 + h * 0.74, c + 0.22, y0 + h * 0.95, 0.05, d, LGREEN2);
    strip(mb, w, c - 0.22, y0 + h * 0.95, c - 0.2, y0 + h * 0.4, 0.04, d - 0.01, LGREEN3); strip(mb, w, c + 0.22, y0 + h * 0.95, c + 0.2, y0 + h * 0.4, 0.04, d - 0.01, LGREEN3);
    for (int e2 = -1; e2 <= 1; e2 += 2) {
        rect(mb, w, c + e2 * 0.21 - 0.06, c + e2 * 0.21 + 0.06, y0 + 0.06, y0 + h * 0.22, d, LGREEN2);
        disc(mb, w, c + e2 * 0.21, y0 + h * 0.36, 0.07, d, LGREEN2, 6, false);
    }
}
// mottled ashlar of green terra cotta (and a few cream blocks) over the wall from s0 to s1, y0 to y1, clear of the holes
void ashlar(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, int seed) {
    if (!CLOSE) return;
    int row = 0;
    for (double y = y0; y < y1 - 0.05; y += 0.46, row++) {
        const double yt = m_min(y + 0.46, y1) - 0.02;
        for (double x = s0 - (row % 2) * 0.46; x < s1; x += 0.92) {
            const double a = m_max(x, s0) + 0.02, b = m_min(x + 0.92, s1) - 0.02;
            if (b - a < 0.12) continue;
            bool clear = true;
            for (int k = 0; k < nh && clear; k++) if (b > h[k].s0 - 0.04 && a < h[k].s1 + 0.04 && yt > h[k].y0 - 0.04 && y < h[k].y1 + 0.04) clear = false;
            if (!clear) continue;
            const double r = hash2(seed * 71 + row, (int)(x * 10) + 991);
            const Col c = r < 0.5 ? LGREEN : r < 0.76 ? LGREEN2 : r < 0.9 ? LGREEN3 : LCREAM;
            rect(mb, w, a, b, y + 0.02, yt, 0.012, c);
        }
    }
}
// the Egyptian frieze over the shops from s0 to s1: a band of gold terra cotta under a black fillet, fans of lotus with tasselled
// pendants between them
void l_frieze(MeshBuilder& mb, const Wall& w, double s0, double s1) {
    block(mb, w, s0, s1, 4.1, 4.9, 0, 0.1, LGOLD);
    block(mb, w, s0, s1, 4.76, 4.9, 0.1, 0.13, LBLACK);
    if (!CLOSE) return;
    for (double x = s0 + 0.5; x < s1 - 0.3; x += 1.0) {
        const double fs[7] = {x, x - 0.32, x - 0.3, x - 0.12, x + 0.12, x + 0.3, x + 0.32}, fy[7] = {4.18, 4.55, 4.7, 4.72, 4.72, 4.7, 4.55};
        for (int i = 1; i < 6; i++) tri(mb, w.W(fs[0], fy[0], 0.105), w.W(fs[i], fy[i], 0.105), w.W(fs[i + 1], fy[i + 1], 0.105), i % 2 ? LGOLD2 : scale(LGOLD, 0.82), w.n);
        if (x + 0.7 < s1) for (int k = -1; k <= 1; k++) rect(mb, w, x + 0.5 + k * 0.14 - 0.035, x + 0.5 + k * 0.14 + 0.035, 4.35, 4.66, 0.105, scale(LGOLD, 0.8));
    }
}
// a cartouche over a pier, breaking the frieze: green, gold and red, winged
void l_cartouche(MeshBuilder& mb, const Wall& w, double c) {
    block(mb, w, c - 0.3, c + 0.3, 4.05, 5.0, 0, 0.16, LGREEN);
    if (!CLOSE) return;
    tri(mb, w.W(c - 0.22, 4.95, 0.165), w.W(c + 0.22, 4.95, 0.165), w.W(c, 4.35, 0.165), LGOLD2, w.n);
    tri(mb, w.W(c - 0.1, 4.8, 0.17), w.W(c + 0.1, 4.8, 0.17), w.W(c, 4.45, 0.17), LRED, w.n);
    for (int e2 = -1; e2 <= 1; e2 += 2) tri(mb, w.W(c, 4.6, 0.165), w.W(c + e2 * 0.42, 4.85, 0.165), w.W(c + e2 * 0.36, 4.62, 0.165), LBLACK, w.n);
}
// a roundel of the frieze: a ring of green terra cotta, a cream fan in it
void l_roundel(MeshBuilder& mb, const Wall& w, double c, double y) {
    disc(mb, w, c, y, 0.34, 0.05, LGREEN, 10, false);
    if (!CLOSE) return;
    disc(mb, w, c, y, 0.26, 0.055, LGREEN2, 10, false);
    for (int i = 0; i < 7; i++) {
        const double a0 = PI * (0.08 + 0.84 * i / 7), a1 = PI * (0.08 + 0.84 * (i + 0.7) / 7);
        tri(mb, w.W(c, y - 0.08, 0.06), w.W(c + 0.22 * m_cos(a0), y - 0.08 + 0.26 * m_sin(a0), 0.06), w.W(c + 0.22 * m_cos(a1), y - 0.08 + 0.26 * m_sin(a1), 0.06), LCREAM, w.n);
    }
}
// the winged panel of the frieze near the corner: green, its gold wings spread from a disc, spirals under them; ribbed panels
// either side of it
void l_wings(MeshBuilder& mb, const Wall& w, double c) {
    block(mb, w, c - 0.95, c + 0.95, LFR0 + 0.08, LFR1 - 0.08, 0, 0.06, LGREEN);
    for (int e2 = -1; e2 <= 1; e2 += 2) block(mb, w, c + e2 * 1.35 - 0.2, c + e2 * 1.35 + 0.2, LFR0 + 0.08, LFR1 - 0.08, 0, 0.06, LGREEN);
    if (!CLOSE) return;
    const double y = (LFR0 + LFR1) / 2;
    for (int e2 = -1; e2 <= 1; e2 += 2) {
        tri(mb, w.W(c, y - 0.05, 0.07), w.W(c + e2 * 0.85, y + 0.22, 0.07), w.W(c + e2 * 0.75, y + 0.02, 0.07), LGOLD2, w.n);
        tri(mb, w.W(c, y - 0.1, 0.07), w.W(c + e2 * 0.7, y - 0.05, 0.07), w.W(c + e2 * 0.6, y - 0.22, 0.07), LGOLD, w.n);
        disc(mb, w, c + e2 * 0.55, y - 0.18, 0.12, 0.068, LGREEN3, 6, false);
        for (int k = 0; k < 3; k++) rect(mb, w, c + e2 * 1.35 - 0.12 + k * 0.1, c + e2 * 1.35 - 0.08 + k * 0.1, LFR0 + 0.15, LFR1 - 0.15, 0.065, LGREEN3);
    }
    disc(mb, w, c, y, 0.12, 0.075, LGOLD2, 8, false);
}
// the entrance at 1062: a round arch in rings of green, black and salmon terra cotta, the doors of wood and glass under a band of
// blue with gold wings, a sunburst of gold and red rays round the number over them
void l_entrance(MeshBuilder& mb, const Wall& w, double c) {
    const double r = 1.2, ys = 3.0, in = 0.55, ro = 1.78;
    const Hole h = {c - r, c + r, 0, ys + r};
    holed(mb, w, c - 1.85, c + 1.85, FY, LG, &h, 1, LGREEN);
    arch_band(mb, w, c, ys, r, r + 0.28, 0.05, LGREEN2, 10); arch_band(mb, w, c, ys, r + 0.28, r + 0.42, 0.05, LBLACK, 10); arch_band(mb, w, c, ys, r + 0.42, ro, 0.05, LSALMON, 10);
    for (int e2 = -1; e2 <= 1; e2 += 2) {                                              // the rings' jambs down to the ground
        const double x0 = c + e2 * r, x1 = c + e2 * (r + 0.28), x2 = c + e2 * (r + 0.42), x3 = c + e2 * ro;
        rect(mb, w, m_min(x0, x1), m_max(x0, x1), 0.4, ys, 0.05, LGREEN2); rect(mb, w, m_min(x1, x2), m_max(x1, x2), 0.4, ys, 0.05, LBLACK);
        rect(mb, w, m_min(x2, x3), m_max(x2, x3), 0.4, ys, 0.05, LSALMON); rect(mb, w, m_min(x0, x3), m_max(x0, x3), FY, 0.4, 0.05, LBLACK);
        face(mb, w.W(x0, 0, 0.05), w.W(x0, ys, 0.05), w.W(x0, ys, -in), w.W(x0, 0, -in), scale(LGREEN, 0.8), w.t * -(double)e2);
    }
    arch_soffit(mb, w, c, r, ys, 0.05, -in, LGREEN, 10);
    rect(mb, w, c - r, c + r, 0, 2.55, -in, pane(K(0.20, 0.13, 0.08), 0.15));          // the doors, lit from the lobby
    rect(mb, w, c - r, c + r, 2.55, ys, -in, LBLUE);
    for (int i = 0; i < 16; i++) {                                                      // the sunburst
        const double a0 = PI * i / 16, a1 = PI * (i + 1) / 16;
        tri(mb, w.W(c, ys, -in + 0.01), w.W(c + r * m_cos(a0), ys + r * m_sin(a0), -in + 0.01), w.W(c + r * m_cos(a1), ys + r * m_sin(a1), -in + 0.01), i % 2 ? LRED : LGOLD2, w.n);
    }
    if (!CLOSE) return;
    for (int k = 0; k <= 4; k++) { const double x = c - r + 2 * r * k / 4; rect(mb, w, x - 0.07, x + 0.07, 0, 2.55, -in + 0.02, LWOOD); }
    for (int k = 1; k <= 3; k++) rect(mb, w, c - r, c + r, 2.55 * k / 4 - 0.05, 2.55 * k / 4 + 0.05, -in + 0.02, LWOOD);
    for (int e2 = -1; e2 <= 1; e2 += 2) tri(mb, w.W(c + e2 * 0.75, 2.72, -in + 0.02), w.W(c + e2 * 0.45, 2.9, -in + 0.02), w.W(c + e2 * 1.05, 2.9, -in + 0.02), LGOLD2, w.n);
    disc(mb, w, c, ys, 0.45, -in + 0.02, LCREAM, 8, true);
    text3(mb, w.W(c, ys + 0.2, -in + 0.03), cross(UP, w.n), UP, w.n, "1062", 0.2, 0.04, 1.4, K(0.1, 0.12, 0.2));
}
// the shops along a front in bays (their edges given in pairs): black bases, plate glass and transoms in dark frames; awnings of green
// and cream stripes over the bays marked
void l_shops(MeshBuilder& mb, const Wall& w, const double* edges, int n, int seed, unsigned awn) {
    for (int i = 0; i < n; i++) {
        const double a = edges[2 * i], b = edges[2 * i + 1], hh = hash2(seed * 13 + i, 77);
        rect(mb, w, a, b, FY, 0.45, -0.08, LBLACK);
        rect(mb, w, a, b, 0.45, 3.1, -0.22, shop_glass(hh));
        rect(mb, w, a, b, 3.2, 3.8, -0.22, pane(K(0.13, 0.13, 0.12), 0.6 * hh));
        rect(mb, w, a, b, 3.8, 4.1, -0.05, K(0.12, 0.10, 0.08));
        if (!CLOSE) continue;
        face(mb, w.W(a, 0.45, -0.08), w.W(b, 0.45, -0.08), w.W(b, 0.45, -0.22), w.W(a, 0.45, -0.22), K(0.12, 0.12, 0.12), UP);
        rect(mb, w, a, b, 3.1, 3.2, -0.2, K(0.12, 0.10, 0.08));
        const int nm = (int)((b - a) / 1.5);
        for (int k = 1; k <= nm; k++) { const double x = a + (b - a) * k / (nm + 1); rect(mb, w, x - 0.035, x + 0.035, 0.45, 3.8, -0.2, K(0.12, 0.10, 0.08)); }
        face(mb, w.W(a, 4.1, 0), w.W(b, 4.1, 0), w.W(b, 4.1, -0.22), w.W(a, 4.1, -0.22), scale(LGOLD, 0.5), UP * -1.0);
        if (awn >> i & 1) {                                                              // a striped awning, let down (the postcard of 1942)
            const double out = 1.7, y0 = 3.95, y1 = 2.75;
            const int ns = (int)((b - a) / 0.32);
            for (int k = 0; k < ns; k++) {
                const double x0 = a + 0.05 + (b - a - 0.1) * k / ns, x1 = a + 0.05 + (b - a - 0.1) * (k + 1) / ns;
                const Col sc = k % 2 ? K(0.80, 0.78, 0.62) : K(0.20, 0.42, 0.28);
                face(mb, w.W(x0, y0, 0.05), w.W(x1, y0, 0.05), w.W(x1, y1, out), w.W(x0, y1, out), sc, w.n + UP);
                face(mb, w.W(x0, y1, out), w.W(x1, y1, out), w.W(x1, y1 - 0.3, out), w.W(x0, y1 - 0.3, out), scale(sc, 0.9), w.n);
            }
        }
    }
}
// far off: the walls, the green base, the frames, the windows as rows two storeys high, the frieze and coping, the roof
void belle_far(MeshBuilder& mb, const Wall& wW, const Wall& wS, const Wall& wE, const Wall& wNn) {
    const Wall ws[4] = {wW, wS, wE, wNn};
    for (int f = 0; f < 4; f++) {
        const Wall& w = ws[f];
        rect(mb, w, 0, w.len, FY, LCOP, 0, f < 2 ? LBRICK : LBRICK2);
        rect(mb, w, 0, w.len, LCOP - 0.35, LCOP, 0.03, LGREEN);
        if (f >= 2) { for (int k = 3; k <= 7; k += 2) rect(mb, w, 0.8, w.len - 0.8, lsill(k), lhead(k + 1), 0.04, room(700 + f, k, 0.5)); continue; }
        rect(mb, w, 0, w.len, FY, L2, 0.03, LGREEN);
        rect(mb, w, 0, w.len, LBAND, LFR1, 0.03, LCREAM);
        const int nf = f ? LS_NFRAMES : 3;
        for (int i = 0; i < nf; i++) {
            const Frame fr = f ? ls_frame(i) : LW_FRAMES[i];
            rect(mb, w, fr.c - fr.w / 2, fr.c + fr.w / 2, L2, fr.crest ? LBAND : LSC, 0.04, LGREEN);
            for (int k = 3; k <= 7; k += 2) rect(mb, w, fr.c - fr.w / 2 + 0.3, fr.c + fr.w / 2 - 0.3, lsill(k), lhead(k + 1), 0.06, room(f * 50 + i, k, 0.6));
        }
        const int ns = f ? 1 : 2;
        for (int i = 0; i < ns; i++) { const double c = f ? LS_SINGLE : LW_SINGLES[i]; for (int k = 3; k <= 7; k += 2) rect(mb, w, c - 0.43, c + 0.43, lsill(k), lhead(k + 1), 0.05, room(f * 50 + 30 + i, k, 0.6)); }
    }
    flat(mb, LU0, LN, LU1, LN, LU1, LSV, LU0, LSV, LROOF, LTAR);
    box(mb, -12.5, -5.5, -3.0, 2.5, LROOF, 30.4, LBRICK2, LTAR);
}

void belle_shore(MeshBuilder& mb) {
    const Wall wW = wall_out(LU0, LN, LU0, LSV, -1, 0);                 // Winthrop: s from the north end
    const Wall wS = wall_out(LU0, LSV, LU1, LSV, 0, 1);                 // Bryn Mawr Avenue: s from Winthrop
    const Wall wE = wall_out(LU1, LSV, LU1, LN, 1, 0);                  // the alley: s from Bryn Mawr
    if (!CLOSE) { belle_far(mb, wW, wS, wE, wall_out(LU0, LN, LU1, LN, 0, -1)); return; }
    const P2 NP[8] = {{LU0, LN}, {-6.53, LN}, {-6.53, -6.51}, {9.83, -6.51}, {9.83, -8.17}, {14.37, -8.17}, {14.37, LN}, {LU1, LN}};
    const double NO[7][2] = {{0, -1}, {1, 0}, {0, -1}, {-1, 0}, {0, -1}, {-1, 0}, {0, -1}};      // which way each of the north side's walls faces
    // ---- the back: the north side (the light court) and the alley side, cream brick of a plainer kind ----
    for (int i = 0; i < 7; i++) {
        const Wall w = wall_out(NP[i].u, NP[i].v, NP[i + 1].u, NP[i + 1].v, NO[i][0], NO[i][1]);
        rect(mb, w, 0, w.len, FY, LCOP - 0.3, 0, LBRICK2);
        block(mb, w, -0.02, w.len + 0.02, LCOP - 0.3, LCOP, 0, 0.1, LGREEN, false);
        const int nc = (int)(w.len / 2.9);
        for (int j = 0; j < nc; j++) {
            const double x = w.len * (j + 0.5) / nc;
            for (int k = 2; k <= 8; k++) back_window(mb, w, Hole{x - 0.45, x + 0.45, lsill(k), lhead(k)}, room(300 + i * 17 + j, k, 0.6), LCREAM);
        }
    }
    {
        rect(mb, wE, 0, wE.len, FY, LCOP - 0.3, 0, LBRICK2);
        block(mb, wE, -0.02, wE.len + 0.02, LCOP - 0.3, LCOP, 0, 0.1, LGREEN, false);
        const double cs[5] = {2.4, 6.0, 10.1, 14.2, 17.8};
        for (int j = 0; j < 5; j++) for (int k = 2; k <= 8; k++) back_window(mb, wE, Hole{cs[j] - 0.45, cs[j] + 0.45, lsill(k), lhead(k)}, room(400 + j, k, 0.6), LCREAM);
    }
    // ---- the two fronts over the green base: cream brick, the frames, the singles, the flutes, the stringcourse, the frieze ----
    for (int f = 0; f < 2; f++) {
        const Wall& w = f ? wS : wW;
        const int nf = f ? LS_NFRAMES : 3, ns = f ? 1 : 2, nfl = f ? 2 : 3;
        Hole hs[200]; int nh = 0;
        for (int i = 0; i < nf; i++) {
            const Frame fr = f ? ls_frame(i) : LW_FRAMES[i];
            double xs[3], ww; const int nx = frame_windows(fr, xs, ww);
            for (int k = 3; k <= 8; k++) for (int j = 0; j < nx; j++) hs[nh++] = Hole{xs[j] - ww / 2, xs[j] + ww / 2, lsill(k), lhead(k)};
        }
        for (int i = 0; i < ns; i++) { const double c = f ? LS_SINGLE : LW_SINGLES[i]; for (int k = 3; k <= 8; k++) hs[nh++] = Hole{c - 0.43, c + 0.43, lsill(k), lhead(k)}; }
        holed(mb, w, 0, w.len, L2, LBAND, hs, nh, LBRICK);
        for (int q = 0; q < nh; q++) sash(mb, w, hs[q], 0.12, room(f * 1000 + q, (int)(hs[q].y0 * 3), 0.62), LBRICK, LSASH, hs[q].s1 - hs[q].s0 > 0.75 ? 3 : 2);
        for (int i = 0; i < nf; i++) l_frame(mb, w, f ? ls_frame(i) : LW_FRAMES[i]);
        for (int i = 0; i < ns; i++) {
            const double c = f ? LS_SINGLE : LW_SINGLES[i];
            for (int k = 3; k <= 7; k++) { l_hood(mb, w, c, lhead(k) + 0.03); block(mb, w, c - 0.5, c + 0.5, lsill(k) - 0.12, lsill(k), 0, 0.08, LGREEN); }
            // the eighth storey's window framed in green
            block(mb, w, c - 0.6, c - 0.43, lsill(8) - 0.15, lhead(8) + 0.2, 0, 0.06, LGREEN, false); block(mb, w, c + 0.43, c + 0.6, lsill(8) - 0.15, lhead(8) + 0.2, 0, 0.06, LGREEN, false);
            block(mb, w, c - 0.6, c + 0.6, lhead(8), lhead(8) + 0.32, 0, 0.08, LGREEN); block(mb, w, c - 0.6, c + 0.6, lsill(8) - 0.15, lsill(8), 0, 0.08, LGREEN);
        }
        for (int i = 0; i < nfl; i++) {
            const double a = f ? LS_FLUTES[i][0] : LW_FLUTES[i][0], b = f ? LS_FLUTES[i][1] : LW_FLUTES[i][1];
            for (double x = a; x <= b + 0.01; x += 0.27) rect(mb, w, x - 0.04, x + 0.04, L2 + 0.4, LSC - 0.3, 0.025, scale(LBRICK, 0.86));
        }
        block(mb, w, -0.05, w.len + 0.05, LSC, L8, 0, 0.12, LGREEN);
        for (double x = 0.6; x < w.len - 0.3; x += 1.45) block(mb, w, x - 0.07, x + 0.07, LSC - 0.38, LSC, 0, 0.1, LGREEN2, true);
        block(mb, w, -0.05, w.len + 0.05, LBAND, LFR0, 0, 0.08, LGREEN);
        rect(mb, w, 0, w.len, LFR0, LFR1, 0.0, LCREAM);
        block(mb, w, -0.12, w.len + 0.12, LFR1, LCOP, 0, 0.18, LGREEN);
        for (double x = 0.2; x < w.len - 0.1; x += 0.3) rect(mb, w, x - 0.035, x + 0.035, LFR0 + 0.1, LFR1 - 0.1, 0.01, scale(LCREAM, 0.82));
        const double yr = (LFR0 + LFR1) / 2;
        if (f) { for (int i = 0; i < nf; i++) l_roundel(mb, w, ls_frame(i).c, yr); l_wings(mb, w, LS_SINGLE); }
        else { for (int i = 0; i < 3; i++) l_roundel(mb, w, LW_FRAMES[i].c, yr); l_roundel(mb, w, LW_SINGLES[0], yr); l_wings(mb, w, LW_SINGLES[1]); }
    }
    // ---- Winthrop's green base: the second storey; on the ground a door and a window to the hotel at the north end, two shops ----
    {
        Hole h2[12]; int n2 = 0;
        for (int i = 0; i < 3; i++) { double xs[3], ww; const int nx = frame_windows(LW_FRAMES[i], xs, ww); for (int j = 0; j < nx; j++) h2[n2++] = Hole{xs[j] - ww / 2, xs[j] + ww / 2, lsill(2), lhead(2)}; }
        for (int i = 0; i < 2; i++) h2[n2++] = Hole{LW_SINGLES[i] - 0.43, LW_SINGLES[i] + 0.43, lsill(2), lhead(2)};
        holed(mb, wW, 0, wW.len, LG, L2, h2, n2, LGREEN);
        for (int q = 0; q < n2; q++) sash(mb, wW, h2[q], 0.14, room(2000 + q, 2, 0.6), LGREEN, LSASH, 2);
        Hole ha[24]; int na = 0; for (int q = 0; q < n2; q++) ha[na++] = h2[q];
        for (int i = 0; i < 2; i++) {
            const double c = LW_SINGLES[i];
            l_hood(mb, wW, c, lhead(2) + 0.05); l_figure(mb, wW, c - 0.8, lsill(2) - 0.1, lhead(2) + 0.1); l_figure(mb, wW, c + 0.8, lsill(2) - 0.1, lhead(2) + 0.1);
            ha[na++] = Hole{c - 1.12, c - 0.48, lsill(2) - 0.12, lhead(2) + 0.12}; ha[na++] = Hole{c + 0.48, c + 1.12, lsill(2) - 0.12, lhead(2) + 0.12};
            ha[na++] = Hole{c - 0.75, c + 0.75, lhead(2), lhead(2) + 0.45};
        }
        ashlar(mb, wW, 0, wW.len, LG, L2 - 0.15, ha, na, 5);
        block(mb, wW, -0.03, wW.len + 0.03, L2 - 0.15, L2, 0, 0.08, LGREEN);
        const Hole hd[2] = {{1.1, 2.5, 0.0, 2.9}, {3.4, 8.1, 0.8, 3.4}};
        holed(mb, wW, 0, 8.7, FY, 4.1, hd, 2, LGREEN);
        rect(mb, wW, hd[0].s0, hd[0].s1, hd[0].y0, hd[0].y1, -0.3, pane(K(0.20, 0.13, 0.08), 0.2));
        rect(mb, wW, hd[1].s0, hd[1].s1, hd[1].y0, hd[1].y1, -0.2, shop_glass(0.71));
        ashlar(mb, wW, 0, 8.7, 0.45, 4.1, hd, 2, 6);
        rect(mb, wW, 0, 8.7, FY, 0.45, 0.03, LBLACK);
        const double ew[4] = {9.3, 14.1, 14.7, 19.7};
        l_shops(mb, wW, ew, 2, 7, 0);
        const double piers[3][2] = {{8.7, 9.3}, {14.1, 14.7}, {19.7, wW.len}};
        for (int i = 0; i < 3; i++) {
            block(mb, wW, piers[i][0], piers[i][1], FY, 4.1, 0, 0.06, LGREEN, false);
            block(mb, wW, piers[i][0] - 0.02, piers[i][1] + 0.02, FY, 0.45, 0.06, 0.09, LBLACK, false);
            if (i < 2) l_cartouche(mb, wW, (piers[i][0] + piers[i][1]) / 2);
        }
        l_frieze(mb, wW, 0, wW.len);
    }
    // ---- Bryn Mawr Avenue's green base: the second storey; six shops and the entrance at 1062 ----
    {
        Hole h2[40]; int n2 = 0;
        for (int i = 0; i < LS_NFRAMES; i++) { double xs[3], ww; const int nx = frame_windows(ls_frame(i), xs, ww); for (int j = 0; j < nx; j++) h2[n2++] = Hole{xs[j] - ww / 2, xs[j] + ww / 2, lsill(2), lhead(2)}; }
        h2[n2++] = Hole{LS_SINGLE - 0.43, LS_SINGLE + 0.43, lsill(2), lhead(2)};
        holed(mb, wS, 0, wS.len, LG, L2, h2, n2, LGREEN);
        for (int q = 0; q < n2; q++) sash(mb, wS, h2[q], 0.14, room(3000 + q, 2, 0.6), LGREEN, LSASH, 2);
        Hole ha[48]; int na = 0; for (int q = 0; q < n2; q++) ha[na++] = h2[q];
        {
            const double c = LS_SINGLE;
            l_hood(mb, wS, c, lhead(2) + 0.05); l_figure(mb, wS, c - 0.8, lsill(2) - 0.1, lhead(2) + 0.1); l_figure(mb, wS, c + 0.8, lsill(2) - 0.1, lhead(2) + 0.1);
            ha[na++] = Hole{c - 1.12, c - 0.48, lsill(2) - 0.12, lhead(2) + 0.12}; ha[na++] = Hole{c + 0.48, c + 1.12, lsill(2) - 0.12, lhead(2) + 0.12};
            ha[na++] = Hole{c - 0.75, c + 0.75, lhead(2), lhead(2) + 0.45};
            const double cc = ls_frame(3).c;
            l_hood(mb, wS, cc, lhead(2) + 0.05); ha[na++] = Hole{cc - 0.75, cc + 0.75, lhead(2), lhead(2) + 0.45};
        }
        ashlar(mb, wS, 0, wS.len, LG, L2 - 0.15, ha, na, 8);
        block(mb, wS, -0.03, wS.len + 0.03, L2 - 0.15, L2, 0, 0.08, LGREEN);
        const double ec = 18.9;                                                          // the entrance's middle [estimated: 1062 lies west of the front's middle]
        const double es[12] = {0.6, 6.2, 6.8, 12.2, 12.8, 16.45, 21.35, 26.7, 27.3, 32.7, 33.3, 44.1};
        l_shops(mb, wS, es, 6, 9, (1u << 4) | (1u << 5));
        const double piers[7][2] = {{0, 0.6}, {6.2, 6.8}, {12.2, 12.8}, {16.45, 17.05}, {20.75, 21.35}, {26.7, 27.3}, {32.7, 33.3}};
        for (int i = 0; i < 7; i++) {
            block(mb, wS, piers[i][0], piers[i][1], FY, 4.1, 0, 0.06, LGREEN, false);
            block(mb, wS, piers[i][0] - 0.02, piers[i][1] + 0.02, FY, 0.45, 0.06, 0.09, LBLACK, false);
            if (i > 0 && i != 3 && i != 4) l_cartouche(mb, wS, (piers[i][0] + piers[i][1]) / 2);
        }
        block(mb, wS, 44.1, wS.len, FY, 4.1, 0, 0.06, LGREEN, false);
        l_entrance(mb, wS, ec);
        l_frieze(mb, wS, 0, ec - 1.9); l_frieze(mb, wS, ec + 1.9, wS.len);
    }
    // ---- the signs: BELLE SHORE APT HOTEL along the parapet over Winthrop, facing the 'L', and the corner's vertical sign
    // (the postcard of 1942) [assumed still up in 1950, and lit] ----
    letters(mb, wW, wW.len / 2, (LFR0 + LFR1) / 2, "BELLE SHORE APT HOTEL", 0.8, 0.13, 1.4, NEONRED, 0.25);
    for (double x = 2.0; x < wW.len - 1.5; x += 4.0) block(mb, wW, x - 0.04, x + 0.04, LFR0 + 0.05, LFR1 - 0.05, 0.0, 0.24, K(0.15, 0.15, 0.15), false);
    blade(mb, wS.W(0.45, 0, 0.06), wS.n, 0.95, 7.6, 12.6, "BELLE SHORE", "APT.", "HOTEL", 0.26, K(0.08, 0.22, 0.15), K(0.62, 0.58, 0.40), BULB);
    // ---- the roof inside the parapet, the elevators' penthouse ----
    flat(mb, LU0, LN, -6.53, LN, -6.53, LSV, LU0, LSV, LROOF, LTAR);
    flat(mb, -6.53, -6.51, 9.83, -6.51, 9.83, LSV, -6.53, LSV, LROOF, LTAR);
    flat(mb, 9.83, -8.17, 14.37, -8.17, 14.37, LSV, 9.83, LSV, LROOF, LTAR);
    flat(mb, 14.37, LN, LU1, LN, LU1, LSV, 14.37, LSV, LROOF, LTAR);
    box(mb, -12.5, -5.5, -3.0, 2.5, LROOF, 30.4, LBRICK2, LTAR);
    const Wall wp = wall_out(-12.5, 2.5, -5.5, 2.5, 0, 1);
    block(mb, wp, -0.05, wp.len + 0.05, 30.1, 30.4, 0, 0.08, LGREEN);
    rect(mb, wp, 2.8, 3.8, LROOF, LROOF + 2.1, 0.03, K(0.25, 0.22, 0.18));
}
}   // namespace

void bryn_mawr_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    if (m.kind == MODEL_BRYN_MAWR) bryn_mawr(mb); else belle_shore(mb);
}
