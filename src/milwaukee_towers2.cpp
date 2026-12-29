// Three of Milwaukee's tallest buildings as they stood in June 1950, each a model of its own: the Hotel Schroeder at 5th
// Street and Wisconsin Avenue (MODEL_SCHROEDER), the Milwaukee Gas Light Company's building on East Wisconsin Avenue
// (MODEL_GAS_LIGHT) and the Church of the Gesu on the Marquette University campus (MODEL_GESU).
// docs/DATA.md says what each rests on, and what is ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the building's own grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the street fronts, the ornament; far off: the masses
int SEED = 1;
int SEQ = 0;                    // numbers the faces for the lit rooms' pattern
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)
Col mixc(Col a, Col b, double t) {
    t = m_clamp(t, 0, 1);
    return Col{(u8)(a.r + (b.r - a.r) * t + 0.5), (u8)(a.g + (b.g - a.g) * t + 0.5), (u8)(a.b + (b.b - a.b) * t + 0.5), 255};
}

// a flat face, its normal from its diagonals, turned to look along `want`; nl 2: a surface a lamp lights, 3: stained glass (gfx.h)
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
// the same in a colour that changes with the height (c0 at its foot, c1 at its head)
void rectg(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c0, Col c1) {
    V3 a = w.W(s0, y0, d), b = w.W(s1, y0, d), c = w.W(s1, y1, d), e = w.W(s0, y1, d);
    const bool flip = dot(cross(c - a, e - b), w.n) < 0;
    u32 i = mb.vert(a, w.n, c0); mb.vert(b, w.n, c0); mb.vert(c, w.n, c1); mb.vert(e, w.n, c1);
    if (flip) { mb.tri(i, i + 2, i + 1); mb.tri(i, i + 3, i + 2); } else { mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3); }
}
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true, double nl = 1) {
    rect(mb, w, s0, s1, y0, y1, d1, c, nl);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0, nl);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t, nl);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.04), UP, nl);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0, nl);
}
// a triangle in the wall's plane
void wtri(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double s2, double y2, double d, Col c, double nl = 1) {
    tri(mb, w.W(s0, y0, d), w.W(s1, y1, d), w.W(s2, y2, d), c, w.n, nl);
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
// What lies flat on a wall, d out of it and `up` layers up (gfx.h, marks): its two ends' marks m0 and m1. So marked, a
// window's glass, its bar and its sill are blended away where they get finer than the picture's points, and do not flicker.
void laid(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int up, Col c, int m0, int m1) {
    const V3 n0 = marked(w.n, m0 ? m0 : up), n1 = marked(w.n, m1 ? m1 : up); const double q = d + 0.012 * up;
    V3 a = w.W(s0, y0, q), b = w.W(s1, y0, q), cc = w.W(s1, y1, q), e = w.W(s0, y1, q);
    const bool flip = dot(cross(cc - a, e - b), w.n) < 0;
    u32 i = mb.vert(a, n0, c); mb.vert(b, n1, c); mb.vert(cc, n1, c); mb.vert(e, n0, c);
    if (flip) { mb.tri(i, i + 2, i + 1); mb.tri(i, i + 3, i + 2); } else { mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3); }
}
// a window's pane in a wall of colour wallc, by the kind of its row (WIN_HOUSE, WIN_FLAT ...): g its glass, whose red is its
// shade and whose alpha its lamp's threshold
void pane(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int kind, Col g, Col wallc) {
    const int m = WIN_PANE + 2 * kind, far = w.t.z * w.n.x - w.t.x * w.n.z > 0 ? 1 : 0;
    const int wc = (int)(wallc.r * 31 / 255.0 + 0.5) << 11 | (int)(wallc.g * 63 / 255.0 + 0.5) << 5 | (int)(wallc.b * 31 / 255.0 + 0.5);
    laid(mb, w, s0, s1, y0, y1, d, 2, Col{(u8)m_min(g.r, 62), (u8)(wc >> 8), (u8)(wc & 255), g.a}, m + 1 - far, m + far);
}
// a solid of revolution about the upright through (u, v): rings of n sides, radius r[i] at height y[i]
void lathe(MeshBuilder& mb, double u, double v, const double* y, const double* r, int nr, int n, Col c, double nl = 1, double rot = 0) {
    for (int i = 0; i + 1 < nr; i++)
        for (int k = 0; k < n; k++) {
            const double a0 = rot + 2 * PI * k / n, a1 = rot + 2 * PI * (k + 1) / n, am = (a0 + a1) / 2;
            const V3 p00 = P(u + r[i] * m_cos(a0), v + r[i] * m_sin(a0), y[i]), p01 = P(u + r[i] * m_cos(a1), v + r[i] * m_sin(a1), y[i]);
            const V3 p10 = P(u + r[i + 1] * m_cos(a0), v + r[i + 1] * m_sin(a0), y[i + 1]), p11 = P(u + r[i + 1] * m_cos(a1), v + r[i + 1] * m_sin(a1), y[i + 1]);
            const V3 out = H(m_cos(am), m_sin(am));
            const double sh = 0.86 + 0.14 * (0.5 + 0.5 * m_cos(am - 0.9));
            if (r[i + 1] < 1e-4) tri(mb, p00, p01, p10, scale(c, sh), out + UP * ((r[i] - r[i + 1]) / (y[i + 1] - y[i] + 1e-6)), nl);
            else if (r[i] < 1e-4) tri(mb, p00, p11, p10, scale(c, sh), out, nl);
            else face(mb, p00, p01, p11, p10, scale(c, sh), out + UP * ((r[i] - r[i + 1]) / (y[i + 1] - y[i] + 1e-6)), nl);
        }
    if (r[nr - 1] > 1e-4) for (int k = 0; k < n; k++) {
        const double a0 = rot + 2 * PI * k / n, a1 = rot + 2 * PI * (k + 1) / n;
        tri(mb, P(u, v, y[nr - 1]), P(u + r[nr - 1] * m_cos(a0), v + r[nr - 1] * m_sin(a0), y[nr - 1]), P(u + r[nr - 1] * m_cos(a1), v + r[nr - 1] * m_sin(a1), y[nr - 1]), c, UP, nl);
    }
}
// stroke lettering in a plane, centred on o, reading along r with up along u, seen from the side n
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
// lettering on a wall, centred at (s, y), d out of it, reading the right way to one who faces the wall
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d) {
    text3(mb, w.W(s, y, d), cross(UP, w.n), UP, w.n, str, height, th, gap, c);
}

// ---- glass ----
// an office's (or a hotel room's) window: about `share` of the rooms lit after dark, each from its own time in the evening
// (an opaque vertex's alpha is a lamp's threshold); its glass a little lighter or darker from room to room
Col office(int id, int i, int j, double share) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, 0.82 + 0.36 * t); c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    return c;
}
// a shop's or a lobby's window: lit from dusk, most of them late into the night
Col shopglass(double h) {
    double f = h * 7.31; f -= m_floor(f);
    return f < 0.22 ? A(K(0.12, 0.12, 0.11), 1.0) : A(K(0.17, 0.155, 0.13), 0.02 + 0.10 * h);
}
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk
const Col TAR = K(0.24, 0.235, 0.22);
const Col DARK = K(0.10, 0.10, 0.11);

// ---- storeys of windows in a wall ----
// The floors of a building: F[k] the level of floor k + 1 (F[n - 1] the roof); a window stands from wy0 to wy1 over its floor.
struct Floors { const double* F; int n; double wy0, wy1; };
// Window columns: their centres along the wall's own line (metres of the plan, east or south) and their width.
struct Cols { double c[72]; int n; double w; };
Col (*TONE)(double y) = nullptr;                // the wall's colour at a height (a face of one colour, or graded)
// A stretch of wall from s0 to s1 and from y0 to y1, the plan's coordinate along it a0 at s = 0: its face, and in it a
// window to each storey k0..k1 (floors numbered from 1) of each column of cl that stands clear inside the stretch and
// between y0 and y1. kind 0: each window punched by itself (its reveals, a stone sill, the sashes' meeting rail); kind 1:
// the column a recess `rec` deep that runs up through the storeys between unbroken piers, a spandrel of `spanc` under
// every window. Far off the wall whole and the panes on its face, a pane to every three storeys. The panes, their bars
// and the punched windows' sills carry the windows' marks (gfx.h), a row's kind HOUSE for punched windows and FLAT for strips.
void wins(MeshBuilder& mb, const Wall& w, double a0, double s0, double s1, double y0, double y1, const Cols& cl, const Floors& fl, int k0, int k1,
          int kind, double rec, Col spanc, Col sillc, double share) {
    if (y1 <= y0 + 0.01 || s1 <= s0 + 0.01) return;
    const int id = SEQ++; const double hw = cl.w / 2;
    int ja = -1, jb = -1;
    for (int k = k0; k <= k1 && k < fl.n; k++) if (fl.F[k - 1] + fl.wy0 >= y0 + 0.15 && fl.F[k - 1] + fl.wy1 <= y1 - 0.15) { if (ja < 0) ja = k; jb = k; }
    int ci[72], nc = 0;
    if (ja >= 0) for (int i = 0; i < cl.n; i++) if (cl.c[i] - a0 - hw > s0 + 0.25 && cl.c[i] - a0 + hw < s1 - 0.25) ci[nc++] = i;
    const Col c0 = TONE(y0), c1 = TONE(y1);
    if (nc == 0) { rectg(mb, w, s0, s1, y0, y1, 0, c0, c1); return; }
    if (!CLOSE) {
        rectg(mb, w, s0, s1, y0, y1, 0, c0, c1);
        for (int q = 0; q < nc; q++) {
            const double m = cl.c[ci[q]] - a0;
            for (int k = ja; k <= jb; k += 3) {              // (a pane as large as its three storeys' glass together, so the face keeps its tone)
                const int k2 = k + 2 <= jb ? k + 2 : jb;
                const double g0 = fl.F[k - 1] + fl.wy0, g1 = fl.F[k2 - 1] + fl.wy1, cut = (g1 - g0 - (k2 - k + 1) * (fl.wy1 - fl.wy0)) / 2;
                pane(mb, w, m - hw, m + hw, g0 + cut, g1 - cut, 0, kind == 1 ? WIN_FLAT : WIN_HOUSE, office(id, (int)(cl.c[ci[q]] * 2 + 400), k, share), TONE((g0 + g1) / 2));
            }
        }
        return;
    }
    double s = s0;
    for (int q = 0; q < nc; q++) {                               // the piers between the columns
        const double a = cl.c[ci[q]] - a0 - hw;
        if (a > s + 1e-6) rectg(mb, w, s, a, y0, y1, 0, c0, c1);
        s = cl.c[ci[q]] - a0 + hw;
    }
    if (s1 > s + 1e-6) rectg(mb, w, s, s1, y0, y1, 0, c0, c1);
    const double dr = -rec;
    for (int q = 0; q < nc; q++) {
        const double m = cl.c[ci[q]] - a0, a = m - hw, b = m + hw; const int rid = (int)(cl.c[ci[q]] * 2 + 400);
        const double ya = fl.F[ja - 1] + fl.wy0, yb = fl.F[jb - 1] + fl.wy1;
        rectg(mb, w, a, b, y0, ya, 0, c0, TONE(ya));
        rectg(mb, w, a, b, yb, y1, 0, TONE(yb), c1);
        if (kind == 1) {                                         // the recess's cheeks and its head
            const Col cm = scale(TONE((ya + yb) / 2), 0.78);
            face(mb, w.W(a, ya, 0), w.W(a, yb, 0), w.W(a, yb, dr), w.W(a, ya, dr), cm, w.t);
            face(mb, w.W(b, ya, 0), w.W(b, yb, 0), w.W(b, yb, dr), w.W(b, ya, dr), cm, w.t * -1.0);
            face(mb, w.W(a, yb, 0), w.W(b, yb, 0), w.W(b, yb, dr), w.W(a, yb, dr), scale(cm, 0.75), UP * -1.0);
            face(mb, w.W(a, ya, 0), w.W(b, ya, 0), w.W(b, ya, dr), w.W(a, ya, dr), sillc, UP);
        }
        for (int k = ja; k <= jb; k++) {
            const double g0 = fl.F[k - 1] + fl.wy0, g1 = fl.F[k - 1] + fl.wy1;
            const Col gl = office(id, rid, k, share);
            pane(mb, w, a, b, g0, g1, dr - (kind == 1 ? 0.07 : 0.024), kind == 1 ? WIN_FLAT : WIN_HOUSE, gl, TONE((g0 + g1) / 2));
            if (kind == 0) {
                const Col cm = scale(TONE((g0 + g1) / 2), 0.78);
                face(mb, w.W(a, g0, 0), w.W(a, g1, 0), w.W(a, g1, dr), w.W(a, g0, dr), cm, w.t);
                face(mb, w.W(b, g0, 0), w.W(b, g1, 0), w.W(b, g1, dr), w.W(b, g0, dr), cm, w.t * -1.0);
                face(mb, w.W(a, g1, 0), w.W(b, g1, 0), w.W(b, g1, dr), w.W(a, g1, dr), scale(cm, 0.75), UP * -1.0);
                face(mb, w.W(a, g0, 0), w.W(b, g0, 0), w.W(b, g0, dr), w.W(a, g0, dr), sillc, UP);
                laid(mb, w, a - 0.06, b + 0.06, g0 - 0.16, g0, 0, 1, TONE(g0), WIN_FRAME, WIN_FRAME);       // the stone sill
            }
            const double ym = (g0 + g1) / 2; laid(mb, w, a, b, ym - 0.035, ym + 0.035, dr - (kind == 1 ? 0.07 : 0.024), 3, gl, kind == 1 ? WIN_BAR : WIN_BAR + 1, kind == 1 ? WIN_BAR : WIN_BAR + 1);   // the sashes' meeting rail
            if (k < jb) {
                const double g2 = fl.F[k] + fl.wy0;
                if (kind == 1) rect(mb, w, a, b, g1, g2, dr, spanc); else rectg(mb, w, a, b, g1, g2, 0, TONE(g1), TONE(g2));
            }
        }
    }
}
// a parapet on a wall's top at y: the face carried up h, its coping a little proud, its back toward the roof
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h, Col c, Col cope, double th = 0.4) {
    rect(mb, w, s0, s1, y, y + h - 0.2, 0, c);
    block(mb, w, s0, s1, y + h - 0.2, y + h, -th, 0.08, cope, CLOSE);
    if (CLOSE) face(mb, w.W(s0, y, -th), w.W(s1, y, -th), w.W(s1, y + h - 0.2, -th), w.W(s0, y + h - 0.2, -th), scale(c, 0.78), w.n * -1.0);
}

// ---- a building as a plan of cells ----
// The plan cut by lines of constant u (ub, nu of them) and of constant v (vb, nv): the roof's height over each cell,
// h[j * (nu - 1) + i] for the cell between ub[i], ub[i + 1] and vb[j], vb[j + 1] (0: open ground). Every cell gets its flat
// roof, and wherever two cells of different heights meet, the wall between them, from the lower roof (or the footings) to
// the higher, is handed to `fn` to be drawn: the wall, the plan's coordinate along it at s = 0, its length, its foot and
// head, which way its line runs (0 along v at u = at, 1 along u at v = at) and which way it faces (-1 or +1 along the other).
struct Plan { const double* ub; int nu; const double* vb; int nv; const double* h; };
typedef void (*WallFn)(MeshBuilder& mb, const Wall& w, double a0, double len, double y0, double y1, int axis, double at, int out);
double cell(const Plan& p, int i, int j) { return i < 0 || j < 0 || i >= p.nu - 1 || j >= p.nv - 1 ? 0.0 : p.h[j * (p.nu - 1) + i]; }
void plan_build(MeshBuilder& mb, const Plan& p, WallFn fn, Col roof) {
    for (int j = 0; j + 1 < p.nv; j++)
        for (int i = 0; i + 1 < p.nu; i++) {                    // the roofs, cells of one height in a row as one
            const double h = cell(p, i, j); if (h <= 0) continue;
            int k = i; while (k + 2 < p.nu && cell(p, k + 1, j) == h) k++;
            flat(mb, p.ub[i], p.vb[j], p.ub[k + 1], p.vb[j + 1], h, roof); i = k;
        }
    for (int i = 0; i < p.nu; i++)
        for (int j = 0; j + 1 < p.nv;) {
            const double hl = cell(p, i - 1, j), hr = cell(p, i, j);
            if (hl == hr) { j++; continue; }
            int k = j + 1; while (k + 1 < p.nv && cell(p, i - 1, k) == hl && cell(p, i, k) == hr) k++;
            const int out = hl < hr ? -1 : 1; const double lo = m_min(hl, hr), hi = m_max(hl, hr);
            fn(mb, wall_out(p.ub[i], p.vb[j], p.ub[i], p.vb[k], out, 0), p.vb[j], p.vb[k] - p.vb[j], lo <= 0 ? FY : lo, hi, 0, p.ub[i], out);
            j = k;
        }
    for (int j = 0; j < p.nv; j++)
        for (int i = 0; i + 1 < p.nu;) {
            const double hl = cell(p, i, j - 1), hr = cell(p, i, j);
            if (hl == hr) { i++; continue; }
            int k = i + 1; while (k + 1 < p.nu && cell(p, k, j - 1) == hl && cell(p, k, j) == hr) k++;
            const int out = hl < hr ? -1 : 1; const double lo = m_min(hl, hr), hi = m_max(hl, hr);
            fn(mb, wall_out(p.ub[i], p.vb[j], p.ub[k], p.vb[j], 0, out), p.ub[i], p.ub[k] - p.ub[i], lo <= 0 ? FY : lo, hi, 1, p.vb[j], out);
            i = k;
        }
}
bool near(double a, double b) { return m_abs(a - b) < 0.02; }
int SQ() { return SEQ++; }
}   // namespace

// ======================= the Milwaukee Gas Light Company's building =======================
namespace {
// The Milwaukee Gas Light Company's building (Eschweiler & Eschweiler, 1929-30; the Wisconsin Gas Building since 1966),
// 626 East Wisconsin Avenue at Van Buren Street: twenty storeys, 250 ft, stepping in from two wings of eight storeys to
// a chamfered tower, on a base of grey stone, its brick graded from dark red at the foot to buff at the top.
//  - The frame: u east along Wisconsin Avenue (the grid east of the river lies 4.2 degrees north of east), v south,
//    centred on the plan (36.1 by 36.3 m: OpenStreetMap's outline, way 51865530).
//  - The masses: every step's plan is OpenStreetMap's building parts (ways 702117636 to 702117661) and every roof's
//    height Milwaukee County's lidar surface model of 2020 over the Wisconsin Avenue sidewalk (188.3 m above the sea):
//    the entrance block in the court 10.0 m, the wings 32.3, then 38.8, 45.3 (48.5 on the north), 58.3, 64.8, the
//    chamfered stage 70.7, the top block's roof 74.7 and its ribbed crown 77.5 m. The same roofs give the storeys: 3.25 m
//    from the ninth floor up, the nineteenth 5.9 m, the twentieth 4.0 m; the stone base 11.7 m and 3.58 m to a storey from
//    the third to the eighth by the photograph of about 1965 [ESTIMATED from it, the camera's place worked out].
//  - The fronts: the photograph of about 1965 from the south (the court, the entrance, MILWAUKEE GAS LIGHT COMPANY cut
//    in the stone over it; the wings' windows single, paired, single; five columns up the tower), photographs of today
//    from the south-east and from above for Van Buren Street's side (single, four threes, single) and the steps. The
//    west side is taken as the east's and the north as the south's without the court [ASSUMED]; windows on the steps'
//    lesser faces are set out by rule [ESTIMATED].
//  - June 1950: no flame. The weather flame and its frame date from 1956, and the two low houses beside it on the top
//    roof (78.4 m by the lidar) are taken to be of its time and left out. A postcard of 1933 has a flagpole there:
//    drawn, without a flag [ASSUMED still there in 1950].
const double G_F[21] = {0, 5.6, 10.8, 14.38, 17.96, 21.54, 25.12, 28.70, 32.28, 35.53, 38.78, 42.03, 45.28, 48.53, 51.78, 55.03, 58.28, 61.53, 64.78, 70.7, 74.7};
const Floors G_FL = {G_F, 21, 0.95, 2.75};
const double G_BASE = 11.7, G_E2 = 10.0, G_N3 = 14.3, G_R8 = 32.28, G_R10 = 38.78, G_R12 = 45.28, G_R13 = 48.53, G_R16 = 58.28, G_R18 = 64.78, G_R19 = 70.7,
             G_R20 = 74.7, G_CROWN = 77.5;
const double G_UB[12] = {-18.0, -14.9, -11.8, -8.9, -6.3, -5.05, 5.05, 6.3, 8.9, 11.8, 14.9, 18.0};
const double G_VB[11] = {-18.1, -16.4, -13.0, -8.0, 1.4, 4.1, 6.6, 10.3, 13.6, 17.5, 18.1};
// the roofs by band: from the middle outwards (0 to 5.05 m from the axis, to 6.3, 8.9, 11.8, 14.9, 18), north to south
const double G_H6[10][6] = {
    {0, G_R8, G_R8, G_R8, G_R8, G_R8},                  // the north front, the middle set back
    {G_N3, G_R13, G_R13, G_R13, G_R8, G_R8},            // the low block in the north recess, the north steps
    {G_R19, G_R19, G_R16, G_R16, G_R10, G_R8},          // the tower's north part between its corner blocks
    {G_R20, G_R20, G_R19, G_R18, G_R10, G_R8},          // the top block
    {G_R19, G_R19, G_R16, G_R16, G_R10, G_R8},
    {G_R18, G_R18, G_R16, G_R16, G_R10, G_R8},          // the tower's south face over the court
    {G_E2, G_R12, G_R12, G_R12, G_R8, G_R8},            // the court: the entrance block between the wings
    {G_E2, G_R10, G_R10, G_R10, G_R8, G_R8},
    {G_E2, G_R8, G_R8, G_R8, G_R8, G_R8},
    {0, G_R8, G_R8, G_R8, G_R8, G_R8}};                 // the wings' fronts, the entrance block's a little behind them
double G_H[10 * 11];
// "red brick ... a marble base, stone trim" (the photographs); "the brick shifting from deep red in the lower courses to
// pink and finally buff at the structure's apex" (Buildings of Wisconsin); all a little sooted in 1950 [shades ESTIMATED]
const Col GSTONE = K(0.46, 0.47, 0.45), GTRIM = K(0.63, 0.58, 0.46), GBRONZE = K(0.17, 0.16, 0.13), GVERD = K(0.20, 0.27, 0.23), GCOPPER = K(0.36, 0.25, 0.17),
          GLOW = K(0.35, 0.185, 0.15), GHIGH = K(0.66, 0.53, 0.37), GFIN = K(0.62, 0.55, 0.38);
Col g_brick(double y) { return mixc(GLOW, GHIGH, (y - G_BASE) / (72.0 - G_BASE)); }
const double G_SHARE = 0.14;            // the share of the offices lit after dark

// window columns from groups: n windows 1.5 m apart about c
void g_group(Cols& cl, double c, int n) { for (int i = 0; i < n; i++) cl.c[cl.n++] = c + (i - (n - 1) / 2.0) * 1.5; }
// the groups of a face: by its place in the plan where the photographs show them, else by rule (pairs about 4.4 m apart)
int g_groups(int axis, double at, double a0, double len, double* gc, int* gn) {
    int n = 0;
    if (axis == 0 && near(m_abs(at), 18.0)) {                           // Van Buren Street's side and the west side
        const double c[6] = {-15.6, -10.1, -3.4, 3.4, 10.1, 15.6}; const int k[6] = {1, 3, 3, 3, 3, 1};
        for (int i = 0; i < 6; i++) if (c[i] > a0 && c[i] < a0 + len) { gc[n] = c[i]; gn[n++] = k[i]; }
        return n;
    }
    if (axis == 1 && near(m_abs(at), 18.1)) {                           // the wings' fronts
        const double c[6] = {-15.3, -11.5, -7.9, 7.9, 11.5, 15.3}; const int k[6] = {1, 2, 1, 1, 2, 1};
        for (int i = 0; i < 6; i++) if (c[i] > a0 && c[i] < a0 + len) { gc[n] = c[i]; gn[n++] = k[i]; }
        return n;
    }
    if (axis == 1 && (near(at, 6.6) || near(at, -13.0)) && a0 > -5.1 && a0 + len < 5.1) {      // the tower's face over the court (and the north face as that)
        for (int i = 0; i < 5; i++) { gc[n] = (i - 2) * 2.05; gn[n++] = 1; }
        return n;
    }
    if (len < 2.3) return 0;
    if (len < 4.7) { gc[0] = a0 + len / 2; gn[0] = len < 3.7 ? 1 : 2; return 1; }
    const int ng = (int)((len - 0.6) / 4.4 + 0.5);
    for (int i = 0; i < ng; i++) { gc[n] = a0 + len * (i + 0.5) / ng; gn[n++] = 2; }
    return n;
}
// the stone band at a step's head: from the top windows' heads to the parapet's top, its zigzag
void g_band(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double below, double above) {
    block(mb, w, s0 - 0.08, s1 + 0.08, y - below, y + above, -0.4, 0.1, GTRIM, CLOSE);
    if (!CLOSE) return;
    face(mb, w.W(s0, y, -0.4), w.W(s1, y, -0.4), w.W(s1, y + above, -0.4), w.W(s0, y + above, -0.4), scale(GTRIM, 0.78), w.n * -1.0);
    const int n = (int)((s1 - s0) / 1.15 + 0.5); if (n < 1) return;
    const double st = (s1 - s0) / n, ya = y - below + 0.2, yb = m_min(y + above - 0.35, ya + 0.95); const Col c = mixc(GTRIM, g_brick(y), 0.55);
    for (int i = 0; i < n; i++) wtri(mb, w, s0 + i * st + 0.1, ya, s0 + (i + 0.5) * st, yb, s0 + (i + 1) * st - 0.1, ya, 0.13, c);
}
void g_wall(MeshBuilder& mb, const Wall& w0, double a0, double len, double y0, double y1, int axis, double at, int out) {
    (void)out;
    // the nineteenth storey's stage over the corner blocks: what of these walls stands behind a chamfer is not drawn (g_chamfer)
    Wall w = w0;
    if (near(y0, G_R16) && near(y1, G_R19)) {
        if (axis == 1) return;
        if (a0 < 0) len = 2.5; else { w.o = w0.W(2.5, 0); a0 += 2.5; len -= 2.5; }
    }
    // the entrance block's front: the portal, its grilles, the company's name
    if (axis == 1 && near(at, 17.5)) {
        rect(mb, w, 0, len, y0, 0.2, 0, scale(GSTONE, 0.9));
        const double m = len / 2, pw = 2.1, ph = 7.3;
        rect(mb, w, 0, m - pw - 1.7, 0.2, y1, 0, GSTONE); rect(mb, w, m + pw + 1.7, len, 0.2, y1, 0, GSTONE);
        rect(mb, w, m - pw - 1.7, m + pw + 1.7, ph, y1, 0, GSTONE);
        opening(mb, w, m - pw - 1.7, m + pw + 1.7, 0.2, ph, 0.7, GSTONE, GBRONZE);
        rect(mb, w, m - pw, m + pw, 0.2, ph - 0.3, -0.68, A(K(0.15, 0.14, 0.12), 0.05));              // the glass behind the grille, the lobby lit
        if (CLOSE) {
            for (int i = 0; i < 7; i++) { const double x = m - pw + 2 * pw * i / 6; rect(mb, w, x - 0.05, x + 0.05, 2.7, ph - 0.3, -0.62, GBRONZE); }
            rect(mb, w, m - pw, m + pw, 2.55, 2.75, -0.6, GBRONZE);
            for (int i = 0; i < 9; i++) {                        // the sunburst over the doors
                const double a0r = PI * i / 9, a1r = PI * (i + 1) / 9;
                wtri(mb, w, m, 2.8, m + 1.5 * m_cos(a0r), 2.8 + 1.5 * m_sin(a0r), m + 1.5 * m_cos(a1r), 2.8 + 1.5 * m_sin(a1r), -0.58, i % 2 ? K(0.62, 0.50, 0.22) : K(0.50, 0.40, 0.18));
            }
            for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 5; i++) {                              // the ribbed bronze panels beside it
                const double x = m + e * (pw + 0.25 + i * 0.3); block(mb, w, x - 0.07, x + 0.07, 0.3, ph - 0.2, -0.7, -0.5, scale(GBRONZE, 1.3), false);
            }
            letters(mb, w, m, 8.75, "MILWAUKEE", 0.5, 0.075, 1.3, K(0.22, 0.22, 0.21), 0.02);
            letters(mb, w, m, 7.95, "GAS LIGHT COMPANY", 0.5, 0.075, 1.3, K(0.22, 0.22, 0.21), 0.02);
            block(mb, w, m - 2.6, m + 2.6, y1 - 0.1, y1 + 0.55, -0.3, 0.12, scale(GSTONE, 1.06), true);
        }
        return;
    }
    double gc[16]; int gn[16]; const int ng = g_groups(axis, at, a0, len, gc, gn);
    Cols cl; cl.n = 0; cl.w = 1.05;
    for (int i = 0; i < ng; i++) g_group(cl, gc[i], gn[i]);
    double yb = y0;
    if (y0 < G_BASE - 0.05) {                                   // the stone base: two storeys of glass under one head, a bronze panel between them
        const double top = m_min(y1, G_BASE); yb = top;
        const bool street = !(axis == 1 && near(at, -16.4)) && y1 > G_BASE + 1 && y0 < 0.4;
        if (y0 < 0.4) rect(mb, w, 0, len, y0, 0.5, 0, scale(GSTONE, 0.9));
        if (!street || ng == 0) rect(mb, w, 0, len, m_max(y0, 0.5), top, 0, GSTONE);
        else {
            double s = 0;
            for (int i = 0; i < ng; i++) {
                const double hw = gn[i] == 1 ? 0.8 : gn[i] == 2 ? 1.75 : 2.45, a = gc[i] - a0 - hw, b = gc[i] - a0 + hw; const int id = SEQ++;
                rect(mb, w, s, a, 0.5, top, 0, GSTONE);
                rect(mb, w, a, b, 0.5, 0.9, 0, GSTONE); rect(mb, w, a, b, 10.1, top, 0, GSTONE);
                opening(mb, w, a, b, 0.9, 10.1, 0.35, GSTONE, GVERD);
                rect(mb, w, a + 0.08, b - 0.08, 1.0, 4.7, -0.33, shopglass(hash2(id, 3)));
                rect(mb, w, a + 0.08, b - 0.08, 6.5, 10.0, -0.33, office(id, i, 2, 0.3));
                if (CLOSE && gn[i] > 1) for (int k = 1; k < gn[i] + 1; k++) { const double x = a + (b - a) * k / (gn[i] + 1); rect(mb, w, x - 0.04, x + 0.04, 1.0, 10.0, -0.3, GBRONZE); }
                s = b;
            }
            rect(mb, w, s, len, 0.5, top, 0, GSTONE);
        }
        if (CLOSE && y1 > G_BASE + 1) block(mb, w, 0, len, G_BASE - 0.25, G_BASE, 0, 0.07, scale(GSTONE, 1.05), false);
        if (y1 <= G_BASE + 0.01) { if (y1 > 1) parapet(mb, w, 0, len, y1, 0.9, GSTONE, scale(GSTONE, 1.05)); return; }
    }
    if (y0 >= G_R19 - 0.1) {                                    // the top block: stepped panels between piers, and the ribbed crown
        TONE = g_brick;
        rectg(mb, w, 0, len, y0, y1 + 0.5, 0, g_brick(y0), g_brick(y1));
        const int n = len > 11 ? 5 : 4; const double st = (len - 1.6) / n;
        for (int i = 0; i < n; i++) {
            const double m = 0.8 + (i + 0.5) * st;
            rect(mb, w, m - 0.5, m + 0.5, y0 + 0.5, y0 + 2.6, 0.06, K(0.13, 0.12, 0.11));
            if (CLOSE) { rect(mb, w, m - 0.32, m + 0.32, y0 + 2.6, y0 + 2.95, 0.06, K(0.13, 0.12, 0.11)); block(mb, w, m - st / 2 - 0.13, m - st / 2 + 0.13, y0, y1 + 0.5, 0, 0.12, GTRIM, false); }
        }
        if (CLOSE) block(mb, w, 0.8 + n * st - 0.13, 0.8 + n * st + 0.13, y0, y1 + 0.5, 0, 0.12, GTRIM, false);
        block(mb, w, -0.1, len + 0.1, y1 + 0.5, y1 + 0.85, -0.3, 0.15, GTRIM, CLOSE);
        rect(mb, w, 0.15, len - 0.15, y1 + 0.85, G_CROWN, -0.05, scale(GFIN, 0.8));
        if (CLOSE) {
            const int nf = (int)(len / 0.55); const double fs = (len - 0.3) / nf;
            for (int i = 0; i < nf; i++) block(mb, w, 0.15 + i * fs + 0.1, 0.15 + (i + 1) * fs - 0.1, y1 + 0.85, G_CROWN, -0.05, 0.14, GFIN, false);
            face(mb, w.W(0.15, y1, -0.3), w.W(len - 0.15, y1, -0.3), w.W(len - 0.15, G_CROWN, -0.3), w.W(0.15, G_CROWN, -0.3), scale(GFIN, 0.7), w.n * -1.0);
            face(mb, w.W(0.15, G_CROWN, -0.3), w.W(len - 0.15, G_CROWN, -0.3), w.W(len - 0.15, G_CROWN, -0.05), w.W(0.15, G_CROWN, -0.05), GFIN, UP);
        }
        return;
    }
    TONE = g_brick;
    const double below = 0.55, above = near(y1, G_R8) ? 1.5 : 1.1;
    wins(mb, w, a0, 0, len, yb, y1 - below, cl, G_FL, 3, 19, 1, 0.3, GCOPPER, GTRIM, G_SHARE);
    g_band(mb, w, 0, len, y1, below, above);
}
// a chamfer of the nineteenth storey's stage over a corner block: the face from (u0, v0) to (u1, v1), its roof behind it
void g_chamfer(MeshBuilder& mb, double u0, double v0, double u1, double v1, double uc, double vc) {
    const Wall w = wall_out(u0, v0, u1, v1, (u0 + u1) / 2 - uc, (v0 + v1) / 2 - vc);
    Cols cl; cl.n = 1; cl.w = 1.05; cl.c[0] = w.len / 2;
    TONE = g_brick;
    wins(mb, w, 0, 0, w.len, G_R16, G_R19 - 0.55, cl, G_FL, 17, 19, 1, 0.3, GCOPPER, GTRIM, G_SHARE);
    g_band(mb, w, 0, w.len, G_R19, 0.55, 1.1);
    tri(mb, P(u0, v0, G_R19), P(u1, v1, G_R19), P(uc, vc, G_R19), TAR, UP);
}
void gas_light(MeshBuilder& mb) {
    for (int j = 0; j < 10; j++) for (int i = 0; i < 11; i++) G_H[j * 11 + i] = G_H6[j][i < 5 ? 5 - i : i - 5];
    const Plan p = {G_UB, 12, G_VB, 11, G_H};
    plan_build(mb, p, g_wall, TAR);
    for (int e = -1; e <= 1; e += 2) {
        g_chamfer(mb, e * 6.3, -10.5, e * 8.9, -8.0, e * 6.3, -8.0);
        g_chamfer(mb, e * 6.3, 3.9, e * 8.9, 1.4, e * 6.3, 1.4);
    }
    // the flagpole on the top roof [ASSUMED]
    const double y[3] = {G_R20, G_CROWN + 9.0, G_CROWN + 9.3}, r[3] = {0.13, 0.06, 0.0};
    lathe(mb, 0, -3.3, y, r, 3, 5, K(0.75, 0.74, 0.70));
}
}   // namespace

// ======================= the Hotel Schroeder =======================
namespace {
// The Hotel Schroeder (Holabird & Roche, 1927-28; the Hilton Milwaukee City Center today), 509 West Wisconsin Avenue at
// 5th Street: twenty-five storeys, 274 ft, on a stone base of five storeys; over it two bars of eighteen storeys, one
// along Wisconsin Avenue and one along the alley to the south, joined by a spine of twenty-four that ends in a tower
// over each bar: an H in plan.
//  - The frame: u east along Wisconsin Avenue (the grid lies 0.36 degrees south of east), v south, centred on the plan
//    of 1928 (48.4 by 60.8 m: OpenStreetMap's building parts, ways 701377790 to 701377799, without the wing of 2000
//    to the west and the low buildings since put up over the alley to the south).
//  - The masses and every roof's height are Milwaukee County's lidar surface model of 2020 over the 5th Street
//    sidewalk (182.5 m above the sea): the base 20.0 m on 5th Street (24.5 m west of the spine), the bars 57.6 m, the
//    spine 76.8 m, the towers 82.9 m and their parapets 83.7 m (the cited 274 ft). The storeys follow from them: 2.89 m
//    from the sixth to the eighteenth, 3.2 m from the nineteenth to the twenty-fourth [ESTIMATED: the storeys counted
//    on the nomination's photograph of the 5th Street front].
//  - The fronts: the National Register nomination's photographs of 2023 (5th Street: three columns of windows to a
//    bar's end, the middle one in a stone strip, ten up the spine; the stone band of the bars' top storey; the spine's
//    top three storeys in stone under a corbel table; three arched windows in each tower's top storey), the library's
//    photographs of 1938, 1959 and 1964. The west side stood against lower buildings in 1950 (the air photographs of
//    1937 and 1956) and is drawn plain; the ground storey's shops and the stone base's windows are set out by rule
//    [ESTIMATED], the marquee on 5th Street as the photograph of 1964 has it [in 1950 ASSUMED]. The south side's base
//    has stone piers and tall windows between them (the photograph of 1962): six, of one room that lights as one
//    [their number, and what room it was, ASSUMED].
//  - June 1950: HOTEL SCHROEDER in two lines on the south tower's top storey, facing south (the photographs of 1938,
//    1959 and 1962; yellow in 1959), lit after dark [its lighting ASSUMED: tube lettering of its kind was]. The same
//    words on that tower's west face are on the photograph of 1959 only, and are left out, as are the television
//    mast on the roof (1953) and the HILTON sign (1995).
const double S_EB = 20.0, S_WB = 24.5, S_LOW = 12.5, S_BAR = 57.6, S_MID = 76.8, S_TOW = 82.9;
const double S_UB[5] = {-24.2, -18.7, -5.1, 11.0, 24.2};
const double S_VB[8] = {-30.4, -25.3, -16.0, -13.1, 13.1, 16.3, 25.3, 30.4};
const double S_H[7 * 4] = {
    S_BAR, S_BAR, S_BAR, S_BAR,
    S_BAR, S_BAR, S_TOW, S_BAR,
    S_WB, S_WB, S_TOW, S_EB,
    S_WB, S_WB, S_MID, S_EB,
    S_WB, S_WB, S_TOW, S_EB,
    S_WB, S_BAR, S_TOW, S_BAR,
    S_LOW, S_BAR, S_BAR, S_BAR};
double S_F[26];                                 // the floors' levels, the roof of the towers last
const Floors S_FL = {S_F, 26, 0.85, 2.45};
// "brick ... carved limestone panels on the corners, spandrels and cornices" (the state's survey); red-brown brick and
// grey-buff limestone in the colour photograph of 1959, sooted [shades ESTIMATED]
const Col SBRICK = K(0.46, 0.26, 0.195), SSTONE = K(0.64, 0.62, 0.55), SSILL = K(0.54, 0.42, 0.35), SMETAL = K(0.15, 0.14, 0.13), SSIGN = rgb(0.96, 0.80, 0.34, 0.30);
Col s_brick(double) { return SBRICK; }
Col s_stone(double) { return SSTONE; }
Col s_plain(double) { return scale(SBRICK, 0.93); }
const double S_SHARE = 0.34;            // the share of the rooms lit after dark

// an arched window in a wall: glass from y0 to the springing ys and a round head over it, on the face
void s_arch(MeshBuilder& mb, const Wall& w, double m, double hw, double y0, double ys, double d, Col c) {
    rect(mb, w, m - hw, m + hw, y0, ys, d, c);
    const int n = CLOSE ? 6 : 3;
    for (int i = 0; i < n; i++) {
        const double a0 = PI * i / n, a1 = PI * (i + 1) / n;
        wtri(mb, w, m, ys, m + hw * m_cos(a0), ys + hw * m_sin(a0), m + hw * m_cos(a1), ys + hw * m_sin(a1), d, c);
    }
}
// the window columns of a face, by its place in the plan
void s_cols(Cols& cl, int axis, double at, double a0, double len) {
    cl.n = 0; cl.w = 1.15;
    if (axis == 1) {
        if (near(at, -30.4) || near(at, -16.0)) for (int i = 0; i < 15; i++) cl.c[cl.n++] = -22.4 + 3.2 * i;
        else if (near(at, 30.4) || near(at, 16.3)) for (int i = 0; i < 13; i++) cl.c[cl.n++] = 2.75 + 3.2 * (i - 6);
        else for (int i = 0; i < 5; i++) cl.c[cl.n++] = 2.95 + 3.2 * (i - 2);
    } else if (near(at, -5.1) || near(at, 11.0)) for (int i = -4; i <= 13; i++) cl.c[cl.n++] = -14.4 + 3.2 * i;
    else if (len > 20) for (int i = 0; i < 10; i++) cl.c[cl.n++] = -14.4 + 3.2 * i;
    else for (int i = -1; i <= 1; i++) cl.c[cl.n++] = a0 + len / 2 + 4.4 * i;
}
void s_wall(MeshBuilder& mb, const Wall& w, double a0, double len, double y0, double y1, int axis, double at, int out) {
    Cols cl; s_cols(cl, axis, at, a0, len);
    const bool west = axis == 0 && out < 0 && at < -18;                 // against the neighbours of 1950: plain
    const bool street = y0 < 0.4 && !west && !(axis == 1 && out > 0);       // (the south side stood on the alley: plain)
    double yb = y0;
    if (y0 < 0.4 && !street && axis == 1 && near(y1, S_BAR)) {          // the south side's base: stone piers, and between them the tall windows of one room
        const int n = 6; const double st = (len - 3.0) / n; const u8 lamp = room_lamp(SEED * 3 + 1, 0.7);
        rect(mb, w, 0, len, y0, 6.5, 0, scale(SSTONE, 0.9));
        double s = 0;
        for (int i = 0; i < n; i++) {
            const double m = 1.5 + (i + 0.5) * st;
            rect(mb, w, s, m - 1.6, 6.5, S_EB - 0.5, 0, SSTONE);
            rect(mb, w, m - 1.6, m + 1.6, 17.6, S_EB - 0.5, 0, SSTONE);
            Col g = K(0.115, 0.13, 0.145); g.a = lamp;
            opening(mb, w, m - 1.6, m + 1.6, 6.5, 17.6, 0.4, SSTONE, g);
            if (CLOSE) { rect(mb, w, m - 0.06, m + 0.06, 6.5, 17.6, -0.36, SSTONE); rect(mb, w, m - 1.6, m + 1.6, 11.9, 12.15, -0.36, SSTONE); }
            s = m + 1.6;
        }
        rect(mb, w, s, len, 6.5, S_EB - 0.5, 0, SSTONE);
        block(mb, w, -0.1, len + 0.1, S_EB - 0.5, S_EB + 0.25, 0, 0.3, scale(SSTONE, 1.05), CLOSE);
        yb = S_EB + 0.25;
    } else if (y0 < 0.4 && !street) {                                   // a plain wall from the ground
        TONE = s_plain; const double top = m_min(y1, S_WB); rect(mb, w, 0, len, y0, top, 0, s_plain(0)); yb = top;
        if (y1 <= S_WB + 0.01) { parapet(mb, w, 0, len, y1, 0.9, s_plain(0), SSTONE); return; }
    }
    if (street) {                                                       // the stone base: shops, four storeys of windows, a cornice
        TONE = s_stone;
        rect(mb, w, 0, len, y0, 0.6, 0, scale(SSTONE, 0.85));
        double s = 0;
        for (int i = 0; i < cl.n; i++) {
            const double m = cl.c[i] - a0; if (m - 1.2 < s + 0.3 || m + 1.2 > len - 0.3) continue;
            rect(mb, w, s, m - 1.1, 0.6, 5.0, 0, SSTONE);
            opening(mb, w, m - 1.1, m + 1.1, 0.6, 4.3, 0.3, SSTONE, shopglass(hash2(SEQ++, (int)(cl.c[i] * 3 + 500))));
            rect(mb, w, m - 1.1, m + 1.1, 4.3, 5.0, 0, SSTONE);
            s = m + 1.1;
        }
        rect(mb, w, s, len, 0.6, 5.0, 0, SSTONE);
        wins(mb, w, a0, 0, len, 5.0, S_EB - 0.5, cl, S_FL, 2, 5, 0, 0.25, SSTONE, scale(SSTONE, 1.06), 0.4);
        block(mb, w, -0.1, len + 0.1, S_EB - 0.5, S_EB + 0.25, 0, 0.3, scale(SSTONE, 1.05), CLOSE);
        if (CLOSE) {
            block(mb, w, 0, len, 5.0, 5.35, 0, 0.12, scale(SSTONE, 1.05), false);
            for (int i = 0; i + 1 < cl.n; i++) {                        // the carved panels between the fifth storey's windows
                const double m = (cl.c[i] + cl.c[i + 1]) / 2 - a0; if (m - 0.7 < 0.3 || m + 0.7 > len - 0.3) continue;
                rect(mb, w, m - 0.6, m + 0.6, S_F[4] + 0.9, S_F[4] + 2.4, 0.04, scale(SSTONE, 0.86));
            }
        }
        yb = S_EB + 0.25;
        if (near(y1, S_EB)) {                                           // the base's own roof: a parapet, and on 5th Street the marquee
            parapet(mb, w, 0, len, S_EB + 0.25, 0.9, SSTONE, scale(SSTONE, 1.05));
            const double m = len / 2;
            block(mb, w, m - 11, m + 11, 4.35, 5.05, 0, 3.4, SMETAL, true);
            if (CLOSE) {
                face(mb, w.W(m - 10.6, 4.33, 0.3), w.W(m + 10.6, 4.33, 0.3), w.W(m + 10.6, 4.33, 3.1), w.W(m - 10.6, 4.33, 3.1), A(K(0.95, 0.88, 0.66), 0.04), UP * -1.0);   // its lamps
                block(mb, w, m - 4.2, m + 4.2, S_EB + 1.15, S_EB + 2.6, -0.5, 0.1, SSTONE, false);          // the raised middle of the parapet
            }
            return;
        }
    }
    if (y1 < S_BAR - 1) { rect(mb, w, 0, len, yb, y1, 0, s_plain(0)); parapet(mb, w, 0, len, y1, 0.8, s_plain(0), SSTONE); return; }
    if (near(y1, S_BAR)) {                              // a bar: brick to the seventeenth storey, the eighteenth in a band of stone
        const double ys = S_F[17] - 0.25;
        if (axis == 0 && !west) {                       // its end: the middle column in a strip of stone
            const double m = len / 2;
            TONE = s_brick; wins(mb, w, a0, 0, m - 1.15, yb, ys, cl, S_FL, 6, 17, 0, 0.22, SBRICK, SSILL, S_SHARE);
            TONE = s_stone; wins(mb, w, a0, m - 1.15, m + 1.15, yb, ys, cl, S_FL, 6, 17, 0, 0.22, SBRICK, scale(SSTONE, 1.06), S_SHARE);
            TONE = s_brick; wins(mb, w, a0, m + 1.15, len, yb, ys, cl, S_FL, 6, 17, 0, 0.22, SBRICK, SSILL, S_SHARE);
        } else { TONE = west ? s_plain : s_brick; wins(mb, w, a0, 0, len, yb, ys, cl, S_FL, 6, 17, 0, 0.22, SBRICK, SSILL, S_SHARE); }
        TONE = s_stone; wins(mb, w, a0, 0, len, ys, y1 - 0.2, cl, S_FL, 18, 18, 0, 0.22, SBRICK, scale(SSTONE, 1.06), S_SHARE);
        block(mb, w, -0.1, len + 0.1, y1 - 0.2, y1 + 1.0, -0.4, 0.22, scale(SSTONE, 1.04), CLOSE);
        if (CLOSE) {
            face(mb, w.W(0, y1, -0.4), w.W(len, y1, -0.4), w.W(len, y1 + 1.0, -0.4), w.W(0, y1 + 1.0, -0.4), scale(SSTONE, 0.8), w.n * -1.0);
            block(mb, w, 0, len, ys - 0.12, ys + 0.2, 0, 0.1, scale(SSTONE, 1.04), false);
            const int n = (int)(len / 1.6); const double st = len / n;                         // the arches of the frieze under the parapet
            for (int i = 0; i < n; i++) s_arch(mb, w, (i + 0.5) * st, st * 0.3, y1 - 0.05, y1 + 0.45, 0.24, scale(SSTONE, 0.72));
        }
        return;
    }
    if (near(y1, S_MID)) {                              // the spine: its top three storeys in stone under a corbel table
        const double ys = S_F[21] - 0.3;
        TONE = s_brick; wins(mb, w, a0, 0, len, yb, ys, cl, S_FL, 6, 21, 0, 0.22, SBRICK, SSILL, S_SHARE);
        TONE = s_stone; wins(mb, w, a0, 0, len, ys, y1 - 0.55, cl, S_FL, 22, 24, 0, 0.22, SBRICK, scale(SSTONE, 1.06), S_SHARE);
        block(mb, w, 0, len, y1 - 0.55, y1 + 1.0, -0.4, 0.3, scale(SSTONE, 1.04), CLOSE);
        if (CLOSE) {
            face(mb, w.W(0, y1, -0.4), w.W(len, y1, -0.4), w.W(len, y1 + 1.0, -0.4), w.W(0, y1 + 1.0, -0.4), scale(SSTONE, 0.8), w.n * -1.0);
            block(mb, w, 0, len, ys - 0.12, ys + 0.2, 0, 0.1, scale(SSTONE, 1.04), false);
            const int n = (int)(len / 1.6); const double st = len / n;                         // the corbels' arches
            for (int i = 0; i < n; i++) s_arch(mb, w, (i + 0.5) * st, st * 0.3, y1 - 0.4, y1 + 0.1, 0.32, scale(SSTONE, 0.72));
        }
        return;
    }
    // a tower: brick, the twenty-fifth storey tall under a stone crown with raised corners
    const double yt = S_MID;
    TONE = s_brick; wins(mb, w, a0, 0, len, yb, m_max(yb, yt), cl, S_FL, 6, 24, 0, 0.22, SBRICK, SSILL, S_SHARE);
    rect(mb, w, 0, len, m_max(yb, yt), y1 - 0.9, 0, SBRICK);
    if (len > 8) {
        const bool sign = axis == 1 && out > 0 && near(at, 25.3);
        const double st = (len - 2.4) / 3;
        if (!sign) for (int i = 0; i < 3; i++) s_arch(mb, w, 1.2 + (i + 0.5) * st, 0.85, yt + 1.3, yt + 3.6, CLOSE ? 0.05 : 0.12, office(SQ(), i, 25, 0.5));
        else {
            letters(mb, w, len / 2, yt + 4.2, "HOTEL", 1.9, 0.32, 1.8, SSIGN, 0.3);
            letters(mb, w, len / 2, yt + 1.8, "SCHROEDER", 1.9, 0.32, 1.0, SSIGN, 0.3);
        }
        if (CLOSE) { block(mb, w, 0, 1.0, yt + 0.4, y1 - 0.9, 0, 0.1, SSTONE, false); block(mb, w, len - 1.0, len, yt + 0.4, y1 - 0.9, 0, 0.1, SSTONE, false); }
    }
    if (yb < yt - 1) block(mb, w, 0, len, yt - 0.1, yt + 0.4, 0, 0.14, scale(SSTONE, 1.04), CLOSE);
    block(mb, w, -0.1, len + 0.1, y1 - 0.9, y1 + 0.8, -0.4, 0.18, scale(SSTONE, 1.04), CLOSE);
    if (CLOSE) face(mb, w.W(0, y1, -0.4), w.W(len, y1, -0.4), w.W(len, y1 + 0.8, -0.4), w.W(0, y1 + 0.8, -0.4), scale(SSTONE, 0.8), w.n * -1.0);
}
void schroeder(MeshBuilder& mb) {
    S_F[0] = 0; S_F[1] = 5.6;
    for (int k = 3; k <= 6; k++) S_F[k - 1] = 5.6 + 3.6 * (k - 2);
    for (int k = 7; k <= 19; k++) S_F[k - 1] = S_EB + (S_BAR - S_EB) * (k - 6) / 13.0;
    for (int k = 20; k <= 25; k++) S_F[k - 1] = S_BAR + (S_MID - S_BAR) * (k - 19) / 6.0;
    S_F[25] = S_TOW;
    const Plan p = {S_UB, 5, S_VB, 8, S_H};
    plan_build(mb, p, s_wall, TAR);
    // the towers' raised corners
    for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 4; k++) {
        const double u = k & 1 ? 11.0 - 0.75 : -5.1 + 0.75, v = e * ((k & 2 ? 25.3 - 0.75 : 13.1 + 0.75));
        box(mb, u - 0.85, u + 0.85, v - 0.85, v + 0.85, S_TOW, S_TOW + 1.7, SSTONE, scale(SSTONE, 1.04));
    }
    // the flagpole on the base's roof over the 5th Street entrance (the photograph of 1964)
    const double y[3] = {S_EB, S_EB + 15.0, S_EB + 15.3}, r[3] = {0.16, 0.07, 0.0};
    lathe(mb, 22.8, 0, y, r, 3, 5, K(0.75, 0.74, 0.70));
}
}   // namespace

// ======================= the Church of the Gesu =======================
namespace {
// The Church of the Gesu (Henry C. Koch, 1893-94; the entrance vestibule by Herman J. Esser, 1902), 1145 West Wisconsin
// Avenue, on the Marquette University campus: French Gothic in rock-faced grey limestone, a nave over low aisles with a
// transept and a round apse, its front to the north between two towers of unequal height, the west one 250 ft.
//  - The frame: u east, v south (the church lies square to the map), centred on the nave's axis half way along the
//    church (the porch's front at v = -30.5, the back of the low rooms round the apse at 30.5).
//  - The masses are Milwaukee County's lidar surface model of 2020 over the Wisconsin Avenue sidewalk (195.5 m above
//    the sea): the nave 17.6 m wide between the clerestory walls, their eaves 20 m, the ridge 33.1 m; the aisles' walls
//    27.2 m apart and 13.5 m high; the transept 39.2 m across and 16.4 m deep, its ridge 32.7 m; the apse 8.8 m in radius;
//    the rooms beside the choir 15 m and the low rooms round the apse 9.7 m; the porch's roof 8.8 m; the west tower 7.6 m
//    square to 42.5 m, a stage 5 m across to 50 m and the spire to 74.9 m (the lidar's last return; the nomination's
//    250 ft, 76.2 m, to the cross's head); the east tower 6.6 m square to 27 m, a stage 5.5 m across to 40 m and the
//    spire to 64.3 m (65.5 m with its cross: the "about 215 ft" of the references); the spirelet over the crossing
//    past 50.6 m. The nomination's figures for the inside (the nave 50 ft wide and 70 ft high) agree.
//  - The fronts: the library's photographs (about 1935 from Wisconsin Avenue, an air view of about 1940, 1974 from the
//    north-east, 1977 from the north-west), the nomination (the rose window 28 ft across, the three gabled portals of
//    the vestibule, the clock and belfry in the west tower, slate spires with gilt crosses, a spire-topped lantern over
//    the crossing, lancets in the towers, aisles and clerestory, great windows in the transepts' ends). The towers'
//    stages are proportioned from the photographs between the lidar's levels; how many bays the aisles have, the
//    windows' sizes, the buttresses and all the ornament are [ESTIMATED]; the low rooms' walls are plain [ASSUMED].
//  - After dark the stained glass glows, lit from inside, as the line's other churches' does; the towers' louvres and
//    the clock's dials are dark [no source for the dials' lighting].
const Col QST = K(0.63, 0.62, 0.575), QTR = K(0.71, 0.70, 0.645), QSL = K(0.27, 0.28, 0.30), QSP = K(0.22, 0.23, 0.25), QLOUV = K(0.15, 0.14, 0.13),
          QOAK = K(0.27, 0.18, 0.12), QGILT = K(0.66, 0.55, 0.30), QLEAD = K(0.27, 0.31, 0.30), QDIAL = K(0.80, 0.78, 0.70);
const double Q_NAVE = 8.8, Q_AISLE = 13.6, Q_EAVE = 20.0, Q_RIDGE = 33.1, Q_AWALL = 13.5, Q_AROOF = 15.3, Q_FRONT = -25.5, Q_TN = -26.9,
             Q_TR0 = 1.5, Q_TR1 = 17.9, Q_TRU = 19.6, Q_TREAVE = 21.0, Q_TRRIDGE = 32.7, Q_APSE = 19.1, Q_APSER = 8.8, Q_APSEH = 20.0;
// stained glass: dark jewel colours by day, glowing in its own colours after dark (a normal of length 3: gfx.h)
Col q_glass(int seed, int i) {
    static const double J[6][3] = {{0.08, 0.13, 0.36}, {0.36, 0.05, 0.07}, {0.07, 0.11, 0.30}, {0.36, 0.26, 0.05}, {0.06, 0.24, 0.12}, {0.21, 0.08, 0.29}};
    const int k = (int)(hash2(seed * 31 + i, i * 17 + seed) * 5.99);
    return K(J[k][0], J[k][1], J[k][2]);
}
// the points of a pointed arch over the opening m - hw to m + hw that springs at ys: 2n + 1 of them, left to right
int q_arch(double m, double hw, double ys, int n, double* x, double* y) {
    for (int i = 0; i <= n; i++) { const double a = PI - (PI / 3) * i / n; x[i] = m + hw + 2 * hw * m_cos(a); y[i] = ys + 2 * hw * m_sin(a); }
    for (int i = 1; i <= n; i++) { x[n + i] = 2 * m - x[n - i]; y[n + i] = y[n - i]; }
    return 2 * n + 1;
}
// A bay of wall from s0 to s1 and y0 to y1 with a pointed opening about m, hw to either side, from `sill` to its springing
// at `spring`, set `in` into the wall. What fills it: 0 stained glass, 1 louvres (a belfry's), 2 a door under a glazed
// head, 3 a blind panel of dressed stone, 4 plain glass with no lamp behind it (a tower's). Far off the wall whole and the filling laid on it.
void q_bay(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double m, double hw, double sill, double spring, double in, Col wallc, int kind, int seed) {
    double x[16], y[16]; const int n = CLOSE ? 3 : 2, np = q_arch(m, hw, spring, n, x, y);
    const double d = CLOSE ? -in : 0.1, nl = kind == 0 ? 3 : 1;
    if (!CLOSE) rect(mb, w, s0, s1, y0, y1, 0, wallc);
    else {
        rect(mb, w, s0, m - hw, y0, y1, 0, wallc); rect(mb, w, m + hw, s1, y0, y1, 0, wallc);
        if (sill > y0 + 1e-6) rect(mb, w, m - hw, m + hw, y0, sill, 0, wallc);
        for (int i = 0; i < n; i++) wtri(mb, w, m - hw, y1, x[i], y[i], x[i + 1], y[i + 1], 0, wallc);
        wtri(mb, w, m - hw, y1, x[n], y[n], m + hw, y1, 0, wallc);
        for (int i = n; i < 2 * n; i++) wtri(mb, w, m + hw, y1, x[i], y[i], x[i + 1], y[i + 1], 0, wallc);
        const Col rv = scale(kind == 3 ? wallc : QTR, 0.8);
        face(mb, w.W(m - hw, sill, 0), w.W(m - hw, spring, 0), w.W(m - hw, spring, d), w.W(m - hw, sill, d), rv, w.t);
        face(mb, w.W(m + hw, sill, 0), w.W(m + hw, spring, 0), w.W(m + hw, spring, d), w.W(m + hw, sill, d), rv, w.t * -1.0);
        face(mb, w.W(m - hw, sill, 0), w.W(m + hw, sill, 0), w.W(m + hw, sill, d), w.W(m - hw, sill, d), scale(QTR, 1.02), UP);
        for (int i = 0; i + 1 < np; i++)
            face(mb, w.W(x[i], y[i], 0), w.W(x[i + 1], y[i + 1], 0), w.W(x[i + 1], y[i + 1], d), w.W(x[i], y[i], d), scale(rv, 0.8), w.t * (m - (x[i] + x[i + 1]) / 2) + UP * -1.0);
    }
    if (kind == 2) {                                            // the doors, and the glass over them
        const double yd = m_min(spring, sill + 3.2);
        rect(mb, w, m - hw, m + hw, sill, yd, d, QOAK);
        if (CLOSE) { rect(mb, w, m - 0.04, m + 0.04, sill, yd, d + 0.03, scale(QOAK, 0.6)); rect(mb, w, m - hw, m + hw, yd, yd + 0.25, d + 0.04, QTR); }
        if (spring > yd + 0.01) rect(mb, w, m - hw, m + hw, yd, spring, d, q_glass(seed, 9), 3);
        for (int i = 0; i + 1 < np; i++) wtri(mb, w, m, spring, x[i], y[i], x[i + 1], y[i + 1], d, q_glass(seed, 9), 3);
        return;
    }
    const Col plain = kind == 1 ? QLOUV : kind == 4 ? K(0.10, 0.11, 0.14) : scale(QTR, 0.93);
    if (kind == 0) {                                            // its lights in small panes of colour, a border down each side
        const int rows = CLOSE ? (int)m_max(1, (spring - sill) / 0.95 + 0.5) : 1, cols = CLOSE ? (hw > 0.75 ? 4 : 3) : 1;
        for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++) {
            const double xa = m - hw + 2 * hw * i / cols, xb = m - hw + 2 * hw * (i + 1) / cols;
            const bool edge = cols > 1 && (i == 0 || i == cols - 1);
            rect(mb, w, xa, xb, sill + (spring - sill) * j / rows, sill + (spring - sill) * (j + 1) / rows, d, q_glass(seed, CLOSE ? (edge ? 40 : j * 5 + i / 2) : 3), nl);
        }
    } else rect(mb, w, m - hw, m + hw, sill, spring, d, plain);
    for (int i = 0; i + 1 < np; i++) wtri(mb, w, m, spring, x[i], y[i], x[i + 1], y[i + 1], d, kind == 0 ? q_glass(seed, 7 + (i & 1)) : plain, nl);
    if (!CLOSE) return;
    if (kind == 0 && hw > 0.75) rect(mb, w, m - 0.07, m + 0.07, sill, spring + hw, d + 0.04, QTR);            // the mullion between two lights
    if (kind == 1) for (double yy = sill + 0.35; yy < spring + hw; yy += 0.7) rect(mb, w, m - hw, m + hw, yy, yy + 0.12, d + 0.05, scale(QLOUV, 1.7));
}
// n such bays side by side
void q_bays(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, int n, double hw, double sill, double spring, double in, Col wallc, int kind, int seed) {
    for (int i = 0; i < n; i++) { const double a = s0 + (s1 - s0) * i / n, b = s0 + (s1 - s0) * (i + 1) / n; q_bay(mb, w, a, b, y0, y1, (a + b) / 2, hw, sill, spring, in, wallc, kind, seed * 13 + i); }
}
// a buttress against a wall at s: wd wide, d0 deep at its foot, stepping in twice to its weathered head at y1
void q_buttress(MeshBuilder& mb, const Wall& w, double s, double wd, double d0, double y0, double y1) {
    const double ya = y0 + (y1 - y0) * 0.45, yb = y0 + (y1 - y0) * 0.8;
    block(mb, w, s - wd / 2, s + wd / 2, y0, ya, 0, d0, QST, false);
    if (!CLOSE) { block(mb, w, s - wd / 2, s + wd / 2, ya, y1, 0, d0 * 0.6, QST, false); return; }
    block(mb, w, s - wd / 2, s + wd / 2, ya, yb, 0, d0 * 0.7, QST, false);
    block(mb, w, s - wd / 2, s + wd / 2, yb, y1 - 0.5, 0, d0 * 0.42, QST, false);
    face(mb, w.W(s - wd / 2, y1 - 0.5, d0 * 0.42), w.W(s + wd / 2, y1 - 0.5, d0 * 0.42), w.W(s + wd / 2, y1, 0), w.W(s - wd / 2, y1, 0), QTR, w.n + UP);
    face(mb, w.W(s - wd / 2, ya, d0), w.W(s + wd / 2, ya, d0), w.W(s + wd / 2, ya + 0.5, d0 * 0.7), w.W(s - wd / 2, ya + 0.5, d0 * 0.7), QTR, w.n + UP);
}
// a pinnacle: a square shaft hw half-wide from y0 to y1 and its spirelet to y2
void q_pin(MeshBuilder& mb, double u, double v, double hw, double y0, double y1, double y2, Col c = QTR) {
    const double yy[3] = {y0, y1, y2}, rr[3] = {hw * 1.41421356, hw * 1.41421356, 0};
    lathe(mb, u, v, yy, rr, 3, 4, c, 1, PI / 4);
}
// a cross on (u, v) from y0, h high, its arms along u
void q_cross(MeshBuilder& mb, double u, double v, double y0, double h) {
    const double t = h * 0.07;
    box(mb, u - t, u + t, v - t, v + t, y0, y0 + h, QGILT, QGILT);
    box(mb, u - h * 0.3, u + h * 0.3, v - t, v + t, y0 + h * 0.62, y0 + h * 0.62 + 2 * t, QGILT, QGILT);
}
// an eight-sided spire about (u, v): D across its flats at y0, to a point at y1; lucarnes on four of its faces
void q_spire(MeshBuilder& mb, double u, double v, double D, double y0, double y1, double cross) {
    const double R = D / 2 / 0.92387953, yy[2] = {y0, y1}, rr[2] = {R, 0.0};
    lathe(mb, u, v, yy, rr, 2, 8, QSP, 1, PI / 8);
    if (CLOSE) for (int k = 0; k < 4; k++) {
        const double a = k * PI / 2, f = 0.22, r = D / 2 * (1 - f), yl = y0 + (y1 - y0) * f; const V3 o = H(m_cos(a), m_sin(a)), t = H(-m_sin(a), m_cos(a)), c = P(u, v, yl) + o * r;
        face(mb, c - t * 0.4 + o * 0.5, c + t * 0.4 + o * 0.5, c + t * 0.4 + o * 0.5 + UP * 1.3, c - t * 0.4 + o * 0.5 + UP * 1.3, QSP, o);
        tri(mb, c - t * 0.4 + o * 0.5 + UP * 1.3, c + t * 0.4 + o * 0.5 + UP * 1.3, c + o * 0.5 + UP * 2.2, QSP, o);
        face(mb, c - t * 0.4 + o * 0.5, c - t * 0.4 + o * 0.5 + UP * 1.3, c - t * 0.4 - o * 0.3 + UP * 1.3, c - t * 0.4 - o * 0.3, scale(QSP, 0.85), t * -1.0);
        face(mb, c + t * 0.4 + o * 0.5, c + t * 0.4 + o * 0.5 + UP * 1.3, c + t * 0.4 - o * 0.3 + UP * 1.3, c + t * 0.4 - o * 0.3, scale(QSP, 0.85), t);
        rect(mb, Wall{c + o * 0.52 - t * 0.2 - UP * 0, t, o, 0.4}, 0, 0.4, 0.25, 1.1, 0, QLOUV);
    }
    const double yb[2] = {y1 - 0.9, y1 + 0.25}, rb[2] = {0.2, 0.1};
    lathe(mb, u, v, yb, rb, 2, 6, QGILT);
    q_cross(mb, u, v, y1 + 0.2, cross);
}
// A tower's square shaft about (uc, vc), hw half-wide: its foot with a lancet, a taller stage with one, a blind arcade,
// then (if `belfry`) a belfry of two louvred lancets to ytop; buttresses at its corners to the arcade's head
void q_shaft(MeshBuilder& mb, double uc, double vc, double hw, double y1, double y2, double y3, double ytop, bool belfry, int seed) {
    for (int k = 0; k < 4; k++) {
        const double ou = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : -1, ov = k == 0 ? -1 : k == 1 ? 0 : k == 2 ? 1 : 0;
        const Wall w = ou == 0 ? wall_out(uc - hw, vc + ov * hw, uc + hw, vc + ov * hw, 0, ov) : wall_out(uc + ou * hw, vc - hw, uc + ou * hw, vc + hw, ou, 0);
        const double L = 2 * hw;
        rect(mb, w, 0, L, FY, 2.2, 0, scale(QST, 0.92));
        q_bay(mb, w, 0, L, 2.2, y1, hw, 0.6, 4.0, 8.6, 0.4, QST, 4, seed + k);
        block(mb, w, -0.1, L + 0.1, y1 - 0.2, y1 + 0.2, 0, 0.15, QTR, CLOSE);
        q_bay(mb, w, 0, L, y1 + 0.2, y2, hw, 0.7, y1 + 2.0, y2 - 3.4, 0.4, QST, 4, seed + k);
        block(mb, w, -0.1, L + 0.1, y2 - 0.2, y2 + 0.2, 0, 0.15, QTR, CLOSE);
        if (CLOSE) q_bays(mb, w, 0.7, L - 0.7, y2 + 0.2, y3 - 0.2, 5, 0.32, y2 + 0.6, y3 - 1.15, 0.2, QST, 3, seed);
        else rect(mb, w, 0.7, L - 0.7, y2 + 0.2, y3 - 0.2, 0, QST);
        rect(mb, w, 0, 0.7, y2 + 0.2, y3 - 0.2, 0, QST); rect(mb, w, L - 0.7, L, y2 + 0.2, y3 - 0.2, 0, QST);
        block(mb, w, -0.1, L + 0.1, y3 - 0.2, y3 + 0.2, 0, 0.18, QTR, CLOSE);
        if (belfry) {
            q_bays(mb, w, 0.9, L - 0.9, y3 + 0.2, ytop - 0.4, 2, 0.8, y3 + 1.6, ytop - 3.4, 0.5, QST, 1, seed);
            rect(mb, w, 0, 0.9, y3 + 0.2, ytop - 0.4, 0, QST); rect(mb, w, L - 0.9, L, y3 + 0.2, ytop - 0.4, 0, QST);
            block(mb, w, -0.15, L + 0.15, ytop - 0.4, ytop + 0.2, 0, 0.25, QTR, CLOSE);
        }
        for (int e = 0; e < 2; e++) q_buttress(mb, w, e ? L - 0.72 : 0.72, 1.1, 0.75, FY, belfry ? y3 + 4.0 : y3 - 0.3);
    }
}
// a gablet on a tower's face over the wall w at y0: wd wide about its middle, hg high, a louvre in it
void q_gablet(MeshBuilder& mb, const Wall& w, double wd, double y0, double hg) {
    const double m = w.len / 2;
    tri(mb, w.W(m - wd / 2, y0, 0.12), w.W(m + wd / 2, y0, 0.12), w.W(m, y0 + hg, 0.12), QTR, w.n);
    face(mb, w.W(m - wd / 2, y0, 0.12), w.W(m, y0 + hg, 0.12), w.W(m, y0 + hg, -1.6), w.W(m - wd / 2, y0, -1.6), QSP, w.t * -1.0 + UP);
    face(mb, w.W(m + wd / 2, y0, 0.12), w.W(m, y0 + hg, 0.12), w.W(m, y0 + hg, -1.6), w.W(m + wd / 2, y0, -1.6), QSP, w.t + UP);
    if (CLOSE) rect(mb, w, m - 0.3, m + 0.3, y0 + 0.3, y0 + hg * 0.45, 0.16, QLOUV);
}
// the rose window in a wall: glass of radius r about (m, yc) set `in` into a square of wall from m - a to m + a
void q_rose(MeshBuilder& mb, const Wall& w, double m, double yc, double r, double a, double in, Col wallc) {
    const int n = CLOSE ? 24 : 12; const double d = CLOSE ? -in : 0.1;
    if (!CLOSE) rect(mb, w, m - a, m + a, yc - a, yc + a, 0, wallc);
    for (int i = 0; i < n; i++) {
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n, c0 = m_cos(a0), s0 = m_sin(a0), c1 = m_cos(a1), s1 = m_sin(a1);
        if (CLOSE) {
            const double cu = c0 + c1 > 0 ? m + a : m - a, cy = s0 + s1 > 0 ? yc + a : yc - a;       // the square's corner in this quarter
            wtri(mb, w, cu, cy, m + r * c0, yc + r * s0, m + r * c1, yc + r * s1, 0, wallc);
            face(mb, w.W(m + r * c0, yc + r * s0, 0), w.W(m + r * c1, yc + r * s1, 0), w.W(m + r * c1, yc + r * s1, d), w.W(m + r * c0, yc + r * s0, d), scale(QTR, 0.75), w.t * -(c0 + c1) + UP * -(s0 + s1));
        }
        wtri(mb, w, m, yc, m + r * 0.3 * c0, yc + r * 0.3 * s0, m + r * 0.3 * c1, yc + r * 0.3 * s1, d, q_glass(5, 1), 3);
        face(mb, w.W(m + r * 0.3 * c0, yc + r * 0.3 * s0, d), w.W(m + r * 0.3 * c1, yc + r * 0.3 * s1, d), w.W(m + r * 0.66 * c1, yc + r * 0.66 * s1, d), w.W(m + r * 0.66 * c0, yc + r * 0.66 * s0, d),
             q_glass(5, 2 + ((i * 12 / n) & 1)), w.n, 3);
        face(mb, w.W(m + r * 0.66 * c0, yc + r * 0.66 * s0, d), w.W(m + r * 0.66 * c1, yc + r * 0.66 * s1, d), w.W(m + r * c1, yc + r * s1, d), w.W(m + r * c0, yc + r * s0, d),
             q_glass(5, 4 + ((i * 12 / n) % 3)), w.n, 3);
    }
    if (!CLOSE) return;
    // (the square's four sides beyond the circle: the wall between each pair of corners and the circle's nearest point)
    wtri(mb, w, m - a, yc - a, m + a, yc - a, m, yc - r, 0, wallc); wtri(mb, w, m + a, yc - a, m + a, yc + a, m + r, yc, 0, wallc);
    wtri(mb, w, m + a, yc + a, m - a, yc + a, m, yc + r, 0, wallc); wtri(mb, w, m - a, yc + a, m - a, yc - a, m - r, yc, 0, wallc);
    for (int i = 0; i < 12; i++) {                              // the tracery: twelve spokes and two rings of stone
        const double t = 2 * PI * i / 12; const V3 dir = w.t * m_cos(t) + UP * m_sin(t), side = w.t * -m_sin(t) + UP * m_cos(t), c = w.W(m, yc, d + 0.06);
        face(mb, c + dir * (r * 0.3) - side * 0.07, c + dir * r - side * 0.07, c + dir * r + side * 0.07, c + dir * (r * 0.3) + side * 0.07, QTR, w.n);
    }
    for (int q = 0; q < 2; q++) for (int i = 0; i < n; i++) {
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n, rr = r * (q ? 0.66 : 0.3);
        face(mb, w.W(m + (rr - 0.08) * m_cos(a0), yc + (rr - 0.08) * m_sin(a0), d + 0.06), w.W(m + (rr - 0.08) * m_cos(a1), yc + (rr - 0.08) * m_sin(a1), d + 0.06),
             w.W(m + (rr + 0.08) * m_cos(a1), yc + (rr + 0.08) * m_sin(a1), d + 0.06), w.W(m + (rr + 0.08) * m_cos(a0), yc + (rr + 0.08) * m_sin(a0), d + 0.06), QTR, w.n);
    }
}
void gesu(MeshBuilder& mb) {
    const double WU = -11.1, WH = 3.8, EU = 10.6, EH = 3.3;             // the towers' middles and half-widths: their inner faces 7.3 m from the axis
    const double WV = Q_TN + WH, EV = Q_TN + EH;
    // ---- the nave: its clerestory walls, its roof, the front between the towers ----
    for (int e = -1; e <= 1; e += 2) {
        const double v0 = e < 0 ? WV + WH : EV + EH;                    // behind this side's tower
        const Wall wc = wall_out(e * Q_NAVE, v0, e * Q_NAVE, Q_TR0, e, 0);
        q_bays(mb, wc, 0, wc.len, Q_AROOF - 0.2, Q_EAVE, 5, 0.75, Q_AROOF + 0.7, Q_EAVE - 2.1, 0.3, QST, 0, 40 + e);
        rect(mb, wall_out(e * Q_NAVE, Q_FRONT, e * Q_NAVE, v0, e, 0), 0, v0 - Q_FRONT, Q_AWALL, Q_EAVE, 0, QST);
        // the aisle: its wall in five bays between buttresses, the lower church's windows under them, its lean-to roof
        const Wall wa = wall_out(e * Q_AISLE, v0, e * Q_AISLE, Q_TR0, e, 0);
        rect(mb, wa, 0, wa.len, FY, 3.2, 0, scale(QST, 0.93));
        q_bays(mb, wa, 0, wa.len, 3.2, Q_AWALL, 5, 0.85, 5.2, 10.4, 0.35, QST, 0, 60 + e);
        for (int i = 0; i <= 5; i++) q_buttress(mb, wa, m_clamp(wa.len * i / 5, 0.5, wa.len - 0.5), 0.9, 0.9, FY, Q_AWALL - 0.6);
        if (CLOSE) for (int i = 0; i < 5; i++) { const double m = wa.len * (i + 0.5) / 5; rect(mb, wa, m - 0.7, m + 0.7, 0.9, 2.3, 0.03, K(0.12, 0.13, 0.14)); }
        face(mb, P(e * Q_AISLE, v0, Q_AWALL), P(e * Q_AISLE, Q_TR0, Q_AWALL), P(e * Q_NAVE, Q_TR0, Q_AROOF), P(e * Q_NAVE, v0, Q_AROOF), QSL, H(e, 0) + UP * 2.0);
        face(mb, P(e * (Q_AISLE + 0.3), v0, Q_AWALL - 0.12), P(e * (Q_AISLE + 0.3), Q_TR0, Q_AWALL - 0.12), P(e * Q_AISLE, Q_TR0, Q_AWALL), P(e * Q_AISLE, v0, Q_AWALL), QSL, H(e, 0) + UP * 2.0);
        // the nave's roof, from the front's gable to the apse
        face(mb, P(e * (Q_NAVE + 0.35), Q_FRONT, Q_EAVE - 0.5), P(e * (Q_NAVE + 0.35), Q_APSE, Q_EAVE - 0.5), P(0, Q_APSE, Q_RIDGE), P(0, Q_FRONT, Q_RIDGE), QSL, H(e, 0) + UP);
        // the choir's wall past the transept
        rect(mb, wall_out(e * Q_NAVE, Q_TR1, e * Q_NAVE, Q_APSE, e, 0), 0, Q_APSE - Q_TR1, 9.0, Q_EAVE, 0, QST);
    }
    {
        const Wall wf = wall_out(-7.3, Q_FRONT, 7.3, Q_FRONT, 0, -1); const double L = wf.len, m = L / 2, ry = 20.3, rr = 4.27, ra = 4.9;
        rect(mb, wf, 0, L, 8.6, 11.0, 0, QST);
        if (CLOSE) q_bays(mb, wf, 0.9, L - 0.9, 11.0, ry - ra, 7, 0.42, 11.6, ry - ra - 1.4, 0.25, QST, 3, 3);       // the gallery of little arches under the rose
        else rect(mb, wf, 0.9, L - 0.9, 11.0, ry - ra, 0, QST);
        rect(mb, wf, 0, 0.9, 11.0, ry - ra, 0, QST); rect(mb, wf, L - 0.9, L, 11.0, ry - ra, 0, QST);
        rect(mb, wf, 0, m - ra, ry - ra, ry + ra, 0, QST); rect(mb, wf, m + ra, L, ry - ra, ry + ra, 0, QST);
        q_rose(mb, wf, m, ry, rr, ra, 0.6, QST);
        // the gable over it, a lancet in its head, a cross on its point
        const double yg = ry + ra, ya = 35.0, he = 26.4;
        rect(mb, wf, 0, L, yg, he, 0, QST);
        tri(mb, wf.W(0, he, 0), wf.W(L, he, 0), wf.W(m, ya, 0), QST, wf.n);
        face(mb, wf.W(0, he, 0), wf.W(m, ya, 0), wf.W(m, ya, -0.6), wf.W(0, he, -0.6), QTR, wf.t * -1.0 + UP);
        face(mb, wf.W(L, he, 0), wf.W(m, ya, 0), wf.W(m, ya, -0.6), wf.W(L, he, -0.6), QTR, wf.t + UP);
        tri(mb, wf.W(0, he, -0.6), wf.W(L, he, -0.6), wf.W(m, ya, -0.6), scale(QST, 0.8), wf.n * -1.0);
        if (CLOSE) { rect(mb, wf, m - 0.45, m + 0.45, 27.6, 30.4, 0.05, QLOUV); wtri(mb, wf, m - 0.45, 30.4, m + 0.45, 30.4, m, 31.2, 0.05, QLOUV); }
        q_cross(mb, 0, Q_FRONT - 0.3, ya, 1.6);
    }
    // ---- the vestibule of 1902: three gabled portals ----
    {
        const double pv = -30.5, ph = 8.8;
        const Wall wp = wall_out(-7.3, pv, 7.3, pv, 0, -1); const double L = wp.len;
        rect(mb, wp, 0, L, FY, 0.9, 0, scale(QTR, 0.9));
        const double a[4] = {0, 4.4, L - 4.4, L};
        for (int i = 0; i < 3; i++) {
            const double m = (a[i] + a[i + 1]) / 2, hw = i == 1 ? 1.9 : 1.35, sp = i == 1 ? 4.6 : 3.9, yg = i == 1 ? 13.2 : 11.2, gw = i == 1 ? 2.9 : 2.1;
            q_bay(mb, wp, a[i], a[i + 1], 0.9, ph, m, hw, 0.9, sp, 0.9, QTR, 2, 70 + i);
            tri(mb, wp.W(m - gw, ph, 0.05), wp.W(m + gw, ph, 0.05), wp.W(m, yg, 0.05), QTR, wp.n);
            tri(mb, wp.W(m - gw, ph, -0.5), wp.W(m + gw, ph, -0.5), wp.W(m, yg, -0.5), scale(QTR, 0.8), wp.n * -1.0);
            face(mb, wp.W(m - gw, ph, 0.05), wp.W(m, yg, 0.05), wp.W(m, yg, -0.5), wp.W(m - gw, ph, -0.5), QTR, wp.t * -1.0 + UP);
            face(mb, wp.W(m + gw, ph, 0.05), wp.W(m, yg, 0.05), wp.W(m, yg, -0.5), wp.W(m + gw, ph, -0.5), QTR, wp.t + UP);
            if (CLOSE) { const double r = i == 1 ? 0.75 : 0.5, yc = ph + (yg - ph) * 0.36;
                for (int k = 0; k < 8; k++) { const double a0 = 2 * PI * k / 8, a1 = 2 * PI * (k + 1) / 8; wtri(mb, wp, m, yc, m + r * m_cos(a0), yc + r * m_sin(a0), m + r * m_cos(a1), yc + r * m_sin(a1), 0.08, q_glass(80 + i, k & 1), 3); } }
        }
        for (int i = 0; i < 4; i++) q_pin(mb, -7.3 + a[i] + (i == 0 ? 0.38 : i == 3 ? -0.38 : 0), pv - 0.25, 0.45, FY, 10.2, 12.6);
        for (int e = -1; e <= 1; e += 2) rect(mb, wall_out(e * 7.3, pv, e * 7.3, Q_TN, e, 0), 0, Q_TN - pv, FY, ph, 0, QTR);
        flat(mb, -7.3, pv, 7.3, Q_FRONT, ph, QLEAD);
        if (CLOSE) for (int k = 0; k < 4; k++) box(mb, -7.9, 7.9, pv - 1.3 - 0.45 * k, pv - 0.4, FY, 0.72 - 0.18 * k, scale(QTR, 0.85), scale(QTR, 0.95));       // the steps
    }
    // ---- the towers ----
    q_shaft(mb, WU, WV, WH, 13.5, 26.5, 29.5, 42.5, true, 11);
    q_shaft(mb, EU, EV, EH, 13.5, 24.4, 27.0, 27.0, false, 12);
    {
        // the west tower over its belfry: the clock's stage, a dial in a gablet on each side, a pinnacle on each corner, the spire
        const double D = 5.0, y0 = 42.7, y1 = 49.6;
        flat(mb, WU - WH, WV - WH, WU + WH, WV + WH, y0, QLEAD);
        const double yy[2] = {y0, y1}, rr[2] = {D / 2 / 0.92387953, D / 2 / 0.92387953};
        lathe(mb, WU, WV, yy, rr, 2, 8, QST, 1, PI / 8);
        for (int k = 0; k < 4; k++) {
            const double a = k * PI / 2, c = m_cos(a), sn = m_sin(a);
            const Wall w = wall_out(WU + c * 2.55 - sn * 2.3, WV + sn * 2.55 + c * 2.3, WU + c * 2.55 + sn * 2.3, WV + sn * 2.55 - c * 2.3, c, sn);
            rect(mb, w, 0, w.len, y0, y0 + 3.6, 0.12, QTR);
            face(mb, w.W(0, y0, 0.12), w.W(0, y0 + 3.6, 0.12), w.W(0, y0 + 3.6, -1.0), w.W(0, y0, -1.0), scale(QTR, 0.85), w.t * -1.0);
            face(mb, w.W(w.len, y0, 0.12), w.W(w.len, y0 + 3.6, 0.12), w.W(w.len, y0 + 3.6, -1.0), w.W(w.len, y0, -1.0), scale(QTR, 0.85), w.t);
            q_gablet(mb, w, w.len, y0 + 3.6, 4.2);
            if (CLOSE) { const double r = 1.25, yc = y0 + 2.0;          // the dial
                for (int i = 0; i < 12; i++) { const double a0 = 2 * PI * i / 12, a1 = 2 * PI * (i + 1) / 12; wtri(mb, w, w.len / 2, yc, w.len / 2 + r * m_cos(a0), yc + r * m_sin(a0), w.len / 2 + r * m_cos(a1), yc + r * m_sin(a1), 0.16, QDIAL); }
                rect(mb, w, w.len / 2 - 0.05, w.len / 2 + 0.05, yc, yc + r * 0.8, 0.19, DARK); rect(mb, w, w.len / 2, w.len / 2 + r * 0.55, yc - 0.05, yc + 0.05, 0.19, DARK); }
            const double pu = (k == 0 || k == 3 ? 1 : -1) * (WH - 0.6), pv = (k < 2 ? 1 : -1) * (WH - 0.6);
            q_pin(mb, WU + pu, WV + pv, 0.6, y0, y0 + 4.6, y0 + 8.4);
        }
        q_spire(mb, WU, WV, D, y1, 75.0, 1.2);
    }
    {
        // the east tower over its shaft: a belfry stage set in, a gablet on each side, pinnacles, the spire
        const double hb = 2.75, y0 = 27.2, y1 = 39.6;
        flat(mb, EU - EH, EV - EH, EU + EH, EV + EH, y0, QLEAD); flat(mb, EU - hb, EV - hb, EU + hb, EV + hb, y1 + 0.2, QLEAD);
        for (int k = 0; k < 4; k++) {
            const double a = k * PI / 2, c = m_cos(a), sn = m_sin(a);
            const Wall w = wall_out(EU + c * hb - sn * hb, EV + sn * hb + c * hb, EU + c * hb + sn * hb, EV + sn * hb - c * hb, c, sn);
            q_bays(mb, w, 0.5, w.len - 0.5, y0, y1, 2, 0.62, y0 + 1.6, y1 - 3.0, 0.45, QST, 1, 13);
            rect(mb, w, 0, 0.5, y0, y1, 0, QST); rect(mb, w, w.len - 0.5, w.len, y0, y1, 0, QST);
            block(mb, w, -0.12, w.len + 0.12, y1 - 0.3, y1 + 0.2, 0, 0.2, QTR, CLOSE);
            q_gablet(mb, w, w.len * 0.8, y1 + 0.2, 2.6);
            const double pu = (k == 0 || k == 3 ? 1 : -1), pv = (k < 2 ? 1 : -1);
            q_pin(mb, EU + pu * (EH - 0.5), EV + pv * (EH - 0.5), 0.5, y0, y0 + 4.2, y0 + 7.4);
            q_pin(mb, EU + pu * (hb - 0.3), EV + pv * (hb - 0.3), 0.36, y1, y1 + 1.8, y1 + 4.2);
        }
        q_spire(mb, EU, EV, 5.0, y1 + 0.2, 64.5, 1.0);
    }
    // ---- the transept: its gabled ends with their great windows, its walls beside the nave, its roof ----
    for (int e = -1; e <= 1; e += 2) {
        const Wall we = wall_out(e * Q_TRU, Q_TR0, e * Q_TRU, Q_TR1, e, 0); const double L = we.len, m = L / 2;
        rect(mb, we, 0, L, FY, 4.0, 0, scale(QST, 0.93));
        q_bay(mb, we, 0, L, 4.0, Q_TREAVE, m, 2.9, 7.6, 14.2, 0.5, QST, 0, 90 + e);
        if (CLOSE) for (int k = -1; k <= 1; k += 2) rect(mb, we, m + k * 0.97 - 0.07, m + k * 0.97 + 0.07, 7.6, 14.2 + 3.0, -0.46, QTR);
        tri(mb, we.W(0, Q_TREAVE, 0), we.W(L, Q_TREAVE, 0), we.W(m, Q_TRRIDGE + 0.5, 0), QST, we.n);
        if (CLOSE) { rect(mb, we, m - 0.4, m + 0.4, 25.0, 27.4, 0.05, QLOUV); wtri(mb, we, m - 0.4, 27.4, m + 0.4, 27.4, m, 28.1, 0.05, QLOUV); }
        for (int k = 0; k < 2; k++) q_buttress(mb, we, k ? L - 0.6 : 0.6, 1.2, 1.0, FY, Q_TREAVE - 1.5);
        q_cross(mb, e * Q_TRU, (Q_TR0 + Q_TR1) / 2, Q_TRRIDGE + 0.5, 1.3);
        const Wall wn = wall_out(e * Q_AISLE, Q_TR0, e * Q_TRU, Q_TR0, 0, -1), ws = wall_out(e * Q_NAVE, Q_TR1, e * Q_TRU, Q_TR1, 0, 1);
        rect(mb, wn, 0, wn.len, FY, 3.2, 0, scale(QST, 0.93));
        q_bay(mb, wn, 0, wn.len, 3.2, Q_TREAVE, wn.len / 2, 0.8, 6.0, 15.0, 0.35, QST, 0, 95 + e);
        rect(mb, wall_out(e * Q_NAVE, Q_TR0, e * Q_AISLE, Q_TR0, 0, -1), 0, Q_AISLE - Q_NAVE, Q_AWALL, Q_TREAVE, 0, QST);
        rect(mb, ws, 0, ws.len, FY, Q_TREAVE, 0, QST);
        for (int k = 0; k < 2; k++) {                           // the roof's two slopes on this arm, from the nave's roof out
            const double ve = k ? Q_TR1 + 0.3 : Q_TR0 - 0.3;
            face(mb, P(0, ve, Q_TREAVE - 0.4), P(e * Q_TRU, ve, Q_TREAVE - 0.4), P(e * Q_TRU, (Q_TR0 + Q_TR1) / 2, Q_TRRIDGE), P(0, (Q_TR0 + Q_TR1) / 2, Q_TRRIDGE), QSL, H(0, k ? 1 : -1) + UP);
        }
    }
    // ---- the apse: seven sides about the choir's end, a window in each, its roof ----
    for (int k = 0; k < 7; k++) {
        const double a0 = PI * k / 7, a1 = PI * (k + 1) / 7, am = (a0 + a1) / 2;
        const double u0 = Q_APSER * m_cos(a0), v0 = Q_APSE + Q_APSER * m_sin(a0), u1 = Q_APSER * m_cos(a1), v1 = Q_APSE + Q_APSER * m_sin(a1);
        const Wall w = wall_out(u0, v0, u1, v1, m_cos(am), m_sin(am));
        rect(mb, w, 0, w.len, 9.0, 11.2, 0, QST);
        q_bay(mb, w, 0, w.len, 11.2, Q_APSEH, w.len / 2, 0.75, 12.0, Q_APSEH - 3.0, 0.3, QST, 0, 100 + k);
        tri(mb, P(u0 * 1.04, Q_APSE + (v0 - Q_APSE) * 1.04, Q_EAVE - 0.5), P(u1 * 1.04, Q_APSE + (v1 - Q_APSE) * 1.04, Q_EAVE - 0.5), P(0, Q_APSE, Q_RIDGE), QSL, H(m_cos(am), m_sin(am)) + UP);
        if (CLOSE) q_buttress(mb, w, 0.02, 0.8, 0.7, 9.0, Q_APSEH - 1.0);
    }
    // ---- the rooms beside the choir and the low rooms round the apse ----
    for (int e = -1; e <= 1; e += 2) {
        const double ua = e * Q_NAVE, ub = e * 19.2;
        face(mb, P(ub, Q_TR1, 15.0), P(ub, 22.7, 15.0), P(ua, 22.7, 15.0), P(ua, Q_TR1, 15.0), QLEAD, UP);
        rect(mb, wall_out(ub, Q_TR1, ub, 22.7, e, 0), 0, 22.7 - Q_TR1, FY, 15.0, 0, QST);
        rect(mb, wall_out(ua, 22.7, ub, 22.7, 0, 1), 0, m_abs(ub - ua), 9.7, 15.0, 0, QST);
        rect(mb, wall_out(ua, Q_APSE, ua, 22.7, -e, 0), 0, 22.7 - Q_APSE, 9.7, 15.0, 0, QST);
        rect(mb, wall_out(ub, 22.7, ub, 30.5, e, 0), 0, 7.8, FY, 9.7, 0, QST);
    }
    rect(mb, wall_out(-19.2, 30.5, 19.2, 30.5, 0, 1), 0, 38.4, FY, 9.7, 0, QST);
    flat(mb, -19.2, 22.7, 19.2, 30.5, 9.7, QLEAD);
    flat(mb, -Q_NAVE, Q_TR1, Q_NAVE, 22.7, 9.7, QLEAD);
    if (CLOSE) {
        const Wall wb = wall_out(-19.2, 30.5, 19.2, 30.5, 0, 1);
        for (int i = 0; i < 8; i++) { const double m = 38.4 * (i + 0.5) / 8; rect(mb, wb, m - 0.6, m + 0.6, 4.6, 7.4, 0.04, K(0.12, 0.13, 0.14)); }
    }
    // ---- the spirelet over the crossing ----
    {
        const double vc = (Q_TR0 + Q_TR1) / 2, yy[4] = {Q_RIDGE - 1.6, Q_RIDGE + 2.2, Q_RIDGE + 4.4, Q_RIDGE + 4.6}, rr[4] = {1.25, 1.1, 1.1, 1.3};
        lathe(mb, 0, vc, yy, rr, 4, 8, QLEAD, 1, PI / 8);
        if (CLOSE) for (int k = 0; k < 8; k++) { const double a = k * PI / 4; const V3 o = H(m_cos(a), m_sin(a)), t = H(-m_sin(a), m_cos(a)), c = P(0, vc, Q_RIDGE + 2.5) + o * 1.03;
            face(mb, c - t * 0.2, c + t * 0.2, c + t * 0.2 + UP * 1.6, c - t * 0.2 + UP * 1.6, QLOUV, o); }
        const double ys[2] = {Q_RIDGE + 4.6, Q_RIDGE + 17.4}, rs[2] = {1.2, 0.0};
        lathe(mb, 0, vc, ys, rs, 2, 8, QLEAD, 1, PI / 8);
        q_cross(mb, 0, vc, Q_RIDGE + 17.2, 1.2);
    }
}
}   // namespace

void milwaukee_towers2_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3; SEQ = 0;
    if (m.kind == MODEL_GAS_LIGHT) gas_light(mb);
    else if (m.kind == MODEL_SCHROEDER) schroeder(mb);
    else if (m.kind == MODEL_GESU) gesu(mb);
}
