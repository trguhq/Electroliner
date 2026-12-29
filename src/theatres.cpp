// The Granada Theatre (1926) and the Uptown Theatre (1925) as they stood in June 1950, each modelled in its own right (a landmark
// tier of shape "model"; "model" in its record: MODEL_GRANADA in data/demolished.json, MODEL_UPTOWN_THEATRE in data/prominent.json).
//  - The Granada Theatre (1926, Levy & Klein, Edward E. Eichenbaum designing, for the Marks Brothers; Balaban & Katz's from 1934;
//    demolished 1989-90), 6427-41 N. Sheridan Road, Rogers Park, a little north of Devon Avenue, the North Side 'L' close behind
//    it: from photographs of 1929, about 1943, 1947, about 1950, 1953 (from the 'L'), 1956, January 1957 and 1960 (Cinema
//    Treasures), the Historic American Buildings Survey's of the 1980s, and the 1938-39 air photograph for its plan.
//  - The Uptown Theatre (1925, Rapp & Rapp for Balaban & Katz), 4814-16 N. Broadway, Lawrence Avenue and Magnolia Avenue: from the
//    National Register nomination of 1986 (its dimensions), photographs of 1925, 1942, 1957 and 1958 (Cinema Treasures) and
//    OpenStreetMap's outlines.
// The heights the sources do not give are estimated from the photographs' proportions (docs/DATA.md says which). Detail is
// geometry and vertex colour only. After dark the marquees, the boards and the signs light at dusk, the lobbies glow behind the
// great windows and the shops light, and the offices one by one (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"

// ============================================================================================================================
// The frame and the helpers (as src/uptown.cpp has them)
// ============================================================================================================================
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
// a sign's letters lit on their face only: the same letters `dback` behind them in sheet metal, a little wider, facing back, so
// that from behind (the renderer draws both sides of a face) the sign shows its letters' unlit backs, not the lit faces mirrored
const Col SIGN_BACK = K(0.58, 0.57, 0.53);
void sign_letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col lit, double dback) {
    letters(mb, w, s, y, str, height, th, gap, lit, 0);
    if (CLOSE) text3(mb, w.W(s, y, -dback), w.t * -1.0, UP, w.n * -1.0, str, height, th + 2 * dback, gap, SIGN_BACK);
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
    double s[40], y[40]; arch_pts(sc, r, ys, n, s, y);
    for (int i = 0; i < n / 2; i++) tri(mb, w.W(s0, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    for (int i = n / 2; i < n; i++) tri(mb, w.W(s1, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    tri(mb, w.W(s0, y1, d), w.W(s[n / 2], y[n / 2], d), w.W(s1, y1, d), c, w.n);
    if (s[0] - s0 > 1e-6) face(mb, w.W(s0, ys, d), w.W(s[0], ys, d), w.W(s[0], y1, d), w.W(s0, y1, d), c, w.n);
    if (s1 - s[n] > 1e-6) face(mb, w.W(s[n], ys, d), w.W(s1, ys, d), w.W(s1, y1, d), w.W(s[n], y1, d), c, w.n);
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
    for (int k = 0; k < ntr; k++) rect(mb, w, sc - r, sc + r, tr[k] - b, tr[k] + b, bd, bar);
    rect(mb, w, sc - r, sc + r, ys - b, ys + b, bd, bar);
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
// a boss: a small raised square (a rosette, a mask or a cherub's head from the street)
void boss(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d, Col c) {
    if (!CLOSE) return;
    block(mb, w, s - r, s + r, y - r, y + r, d, d + r * 0.7, c, false);
}
// a twisted (rope) column standing against a wall: drums of `sides` faces whose light and dark faces turn as it rises
void rope(MeshBuilder& mb, V3 base, double r, double y0, double y1, Col c) {
    const int sides = CLOSE ? 6 : 4; const double step = 0.42;
    const int n = (int)m_max(1.0, (y1 - y0) / step);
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
// a pinnacle: a square shaft on a plinth, a pointed cap (a spirelet) over it
void pinnacle(MeshBuilder& mb, V3 at, double s, double h, Col c) {
    const V3 a = E * s, b = S * s;
    auto bx = [&](double k, double y0, double y1) {
        V3 p0 = at - a * k - b * k, p1 = at + a * k - b * k, p2 = at + a * k + b * k, p3 = at - a * k + b * k;
        face(mb, p0 + UP * y0, p1 + UP * y0, p1 + UP * y1, p0 + UP * y1, scale(c, 0.95), S * -1.0);
        face(mb, p1 + UP * y0, p2 + UP * y0, p2 + UP * y1, p1 + UP * y1, c, E);
        face(mb, p2 + UP * y0, p3 + UP * y0, p3 + UP * y1, p2 + UP * y1, scale(c, 0.9), S);
        face(mb, p3 + UP * y0, p0 + UP * y0, p0 + UP * y1, p3 + UP * y1, scale(c, 0.86), E * -1.0);
    };
    bx(1.0, 0, h * 0.18); bx(0.7, h * 0.18, h * 0.55); bx(0.85, h * 0.55, h * 0.62);
    const V3 tip = at + UP * h;
    V3 q[4] = {at - a * 0.7 - b * 0.7 + UP * (h * 0.62), at + a * 0.7 - b * 0.7 + UP * (h * 0.62), at + a * 0.7 + b * 0.7 + UP * (h * 0.62), at - a * 0.7 + b * 0.7 + UP * (h * 0.62)};
    for (int k = 0; k < 4; k++) tri(mb, q[k], q[(k + 1) % 4], tip, scale(c, 0.88 + 0.06 * (k % 2)), (q[k] + q[(k + 1) % 4]) * 0.5 - at);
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
// its outline only: a frame t wide
void lozenge_ring(MeshBuilder& mb, const Wall& w, double s, double y, double hw, double hh, double t, double d, Col c) {
    const double f = m_max(0.0, 1 - t * m_sqrt(hw * hw + hh * hh) / (hw * hh));
    const double os[4] = {0, hw, 0, -hw}, oy[4] = {-hh, 0, hh, 0};
    for (int k = 0; k < 4; k++) {
        const int j = (k + 1) % 4;
        face(mb, w.W(s + os[k], y + oy[k], d), w.W(s + os[j], y + oy[j], d), w.W(s + os[j] * f, y + oy[j] * f, d), w.W(s + os[k] * f, y + oy[k] * f, d), c, w.n);
    }
}
// the raised diamond pattern of brick or terra cotta (a diaper): two families of diagonal strips over the rectangle s0..s1 by
// y0..y1, a diamond a wide by b high (halves), the strips th wide, d out of the wall, broken round the holes
void diaper(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, double phase, double a, double b, double th, double d, Col col) {
    if (!CLOSE) return;
    for (int fam = 0; fam < 2; fam++) {
        const double sl = fam ? -b / a : b / a;                               // y = y0 + sl (s - c)
        const double cmin = s0 - (y1 - y0) / (b / a) - 2 * a, cmax = s1 + (y1 - y0) / (b / a) + 2 * a;
        for (double c = phase + m_floor((cmin - phase) / (2 * a)) * 2 * a; c <= cmax; c += 2 * a) {
            auto ycut = [&](double s) { return y0 + sl * (s - c); };
            const double ya = m_max(y0, m_min(ycut(s0), ycut(s1))), yb = m_min(y1, m_max(ycut(s0), ycut(s1)));
            if (yb - ya < 0.05) continue;
            double cut[48][2]; int nc = 0;
            for (int k = 0; k < nh && nc < 48; k++) {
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
                    face(mb, w.W(p0 - ox, y, d), w.W(p1 - ox, e2, d), w.W(p1 + ox, e2, d), w.W(p0 + ox, y, d), col, w.n);
                }
                if (k < nc) y = m_max(y, cut[k][1]);
                if (y >= yb) break;
            }
        }
    }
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
            for (double x = s - wd / 2; x <= s + wd / 2 + 0.01; x += 0.8) rect(mb, w, x - 0.02, x + 0.02, y, y + 0.95, dep, iron);
        }
        if (k < flights) {
            const double ya = y, yb = y - fh, sa = (k % 2) ? s - wd / 2 + 0.3 : s + wd / 2 - 0.3, sb = (k % 2) ? s + wd / 2 - 0.3 : s - wd / 2 + 0.3;
            face(mb, w.W(sa, ya, dep * 0.2), w.W(sb, yb, dep * 0.2), w.W(sb, yb, dep * 0.8), w.W(sa, ya, dep * 0.8), scale(iron, 1.3), UP);
            face(mb, w.W(sa, ya + 0.9, dep * 0.8), w.W(sb, yb + 0.9, dep * 0.8), w.W(sb, yb + 0.95, dep * 0.8), w.W(sa, ya + 0.95, dep * 0.8), iron, w.n);
        }
    }
}
// a run of bulbs (squares) along a line of the wall's plane from (s0, y0) to (s1, y1), one every `step`
void bulbs(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double step, double r, double d, Col c) {
    if (!CLOSE) return;
    const double l = m_sqrt((s1 - s0) * (s1 - s0) + (y1 - y0) * (y1 - y0)); const int n = (int)(l / step);
    for (int i = 0; i <= n; i++) { const double f = n ? (double)i / n : 0.5, s = s0 + (s1 - s0) * f, y = y0 + (y1 - y0) * f; rect(mb, w, s - r, s + r, y - r, y + r, d, c); }
}

// ---- colours ----
const Col GLASS = K(0.10, 0.12, 0.14), DARKGLASS = K(0.08, 0.09, 0.10), BULB = rgb(0.98, 0.94, 0.80, 0.0), NEONRED = rgb(0.86, 0.10, 0.07, 0.0),
          BOARD = rgb(0.92, 0.90, 0.84, 0.0), IRON = K(0.14, 0.14, 0.14), BRONZE = K(0.30, 0.25, 0.17), TAR = K(0.24, 0.23, 0.22),
          INK = K(0.09, 0.08, 0.08), LIT_SIGN = rgb(0.80, 0.72, 0.55, 0.0), LIT_BOARD = rgb(0.85, 0.80, 0.66, 0.0);
// a shop's window glass: lit from dusk, and many all night
Col shop_glass(double h) { double f = h * 7.31; f -= m_floor(f); return f < 0.34 ? pane(K(0.12, 0.12, 0.11), 1.0, 0, h) : pane(K(0.16, 0.15, 0.13), 0.02, 0.10, h); }
// stained glass (a normal of length 3, gfx.h): jewel-dark by day, glowing in its colours after dark
void gtri(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 n3, Col col) { mb.tri(mb.vert(a, n3, col), mb.vert(b, n3, col), mb.vert(c, n3, col)); }
// a round stained-glass medallion (a rose) in a wall's plane about (s, y), its tracery a ring and spokes
void rose(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d, Col bar) {
    const int n = CLOSE ? 16 : 8; const V3 n3 = w.n * 3.0;
    const Col cols[4] = {K(0.40, 0.08, 0.07), K(0.42, 0.31, 0.08), K(0.09, 0.14, 0.34), K(0.36, 0.30, 0.18)};
    for (int i = 0; i < n; i++) {
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        gtri(mb, w.W(s, y, d), w.W(s + r * 0.45 * m_cos(a0), y + r * 0.45 * m_sin(a0), d), w.W(s + r * 0.45 * m_cos(a1), y + r * 0.45 * m_sin(a1), d), n3, cols[(i / 2) % 2 ? 1 : 0]);
        const V3 p0 = w.W(s + r * 0.45 * m_cos(a0), y + r * 0.45 * m_sin(a0), d), p1 = w.W(s + r * 0.45 * m_cos(a1), y + r * 0.45 * m_sin(a1), d);
        const V3 q0 = w.W(s + r * m_cos(a0), y + r * m_sin(a0), d), q1 = w.W(s + r * m_cos(a1), y + r * m_sin(a1), d);
        u32 k = mb.vert(p0, n3, cols[2 + i % 2]); mb.vert(p1, n3, cols[2 + i % 2]); mb.vert(q1, n3, cols[2 + i % 2]); mb.vert(q0, n3, cols[2 + i % 2]);
        mb.tri(k, k + 1, k + 2); mb.tri(k, k + 2, k + 3);
    }
    if (!CLOSE) return;
    for (int i = 0; i < n; i++) {                                     // the tracery: the rings and the spokes
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        for (int k = 0; k < 2; k++) {
            const double rr = k ? r : r * 0.45, t = 0.05;
            face(mb, w.W(s + (rr - t) * m_cos(a0), y + (rr - t) * m_sin(a0), d + 0.02), w.W(s + (rr - t) * m_cos(a1), y + (rr - t) * m_sin(a1), d + 0.02),
                 w.W(s + (rr + t) * m_cos(a1), y + (rr + t) * m_sin(a1), d + 0.02), w.W(s + (rr + t) * m_cos(a0), y + (rr + t) * m_sin(a0), d + 0.02), bar, w.n);
        }
        const V3 a = w.W(s + r * 0.45 * m_cos(a0), y + r * 0.45 * m_sin(a0), d + 0.02), b = w.W(s + r * m_cos(a0), y + r * m_sin(a0), d + 0.02);
        const V3 sd = normalize(cross(b - a, w.n)) * 0.035;
        face(mb, a - sd, b - sd, b + sd, a + sd, bar, w.n);
    }
}
// lettering round a cylinder (a tank's), each letter on its own tangent plane: centred at bearing a0 (radians, from E toward S),
// on radius r about (u, v), its middle at height y
void ring_text(MeshBuilder& mb, double u, double v, double r, double y, double a0, const char* str, double height, double th, Col c) {
    const double un = height / 6, gap = 1.6; double W = -gap * un, w;
    for (const char* p = str; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    double pen = -W / 2; char one[2] = {0, 0};
    for (const char* p = str; *p; p++) {
        glyph(*p, w); const double mid = pen + w * un / 2, a = a0 - mid / r;      // (reading left to right as seen from outside: against the bearing)
        const V3 n = H(m_cos(a), m_sin(a)), t = cross(n, UP);
        one[0] = *p; text3(mb, P(u, v, y) + n * (r + 0.03), t * -1.0, UP, n, one, height, th, gap, c);
        pen += (w + gap) * un;
    }
}
// a timber water tank on a steel trestle on a roof at height y: the legs braced, the tub bound with hoops, a conical roof;
// lettering on it facing bearing `a0`
void water_tank(MeshBuilder& mb, double u, double v, double y, double legs, double r, double h, double a0, const char* l1, const char* l2, Col tub, Col ink) {
    const double spread = r * 0.85;
    V3 foot[4], head[4];
    for (int k = 0; k < 4; k++) {
        const double a = PI / 4 + k * PI / 2;
        foot[k] = P(u + spread * 1.25 * m_cos(a), v + spread * 1.25 * m_sin(a), y); head[k] = P(u + spread * m_cos(a), v + spread * m_sin(a), y + legs);
        strut(mb, foot[k], head[k], 0.12, IRON);
    }
    if (CLOSE) for (int k = 0; k < 4; k++) {                          // the bracing: a ring and crossed rods in each face
        const int j = (k + 1) % 4;
        for (int l = 1; l <= 2; l++) { const double f = l / 3.0; strut(mb, foot[k] + (head[k] - foot[k]) * f, foot[j] + (head[j] - foot[j]) * f, 0.05, IRON); }
        strut(mb, foot[k], head[j], 0.03, IRON); strut(mb, foot[j], head[k], 0.03, IRON);
    }
    box(mb, u - spread * 1.05, u + spread * 1.05, v - spread * 1.05, v + spread * 1.05, y + legs - 0.3, y + legs, IRON, scale(IRON, 1.2));
    const int n = CLOSE ? 16 : 8; const V3 b0 = P(u, v, y + legs);
    for (int k = 0; k < n; k++) {
        const double a1 = 2 * PI * k / n, a2 = 2 * PI * (k + 1) / n;
        const V3 o0 = H(m_cos(a1), m_sin(a1)), o1 = H(m_cos(a2), m_sin(a2)), om = H(m_cos((a1 + a2) / 2), m_sin((a1 + a2) / 2));
        face(mb, b0 + o0 * r, b0 + o1 * r, b0 + o1 * r + UP * h, b0 + o0 * r + UP * h, scale(tub, 0.9 + 0.12 * m_cos((a1 + a2) / 2 - 0.6)), om);
        if (CLOSE) for (int j = 0; j < 4; j++) { const double yy = 0.35 + j * (h - 0.6) / 3; face(mb, b0 + o0 * (r + 0.03) + UP * yy, b0 + o1 * (r + 0.03) + UP * yy, b0 + o1 * (r + 0.03) + UP * (yy + 0.09), b0 + o0 * (r + 0.03) + UP * (yy + 0.09), IRON, om); }
        tri(mb, b0 + o0 * (r + 0.15) + UP * h, b0 + o1 * (r + 0.15) + UP * h, b0 + UP * (h + r * 0.55), scale(tub, 0.72), om + UP);
        face(mb, b0 + o0 * r + UP * 0.01, b0 + o1 * r + UP * 0.01, b0 + o1 * r * 0.2 + UP * 0.01, b0 + o0 * r * 0.2 + UP * 0.01, scale(tub, 0.5), UP * -1.0);
    }
    if (!CLOSE) return;
    ring_text(mb, u, v, r, y + legs + h * 0.66, a0, l1, h * 0.24, h * 0.035, ink);
    if (l2) ring_text(mb, u, v, r, y + legs + h * 0.33, a0, l2, h * 0.2, h * 0.03, ink);
}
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
    // the soffit's bulbs: rows across the trapezoid
    for (double dd = 0.55; dd < out - 0.3; dd += 0.62) {
        const double sa = a0 + (a - a0) * dd / out + 0.4, sb = b0 + (b - b0) * dd / out - 0.4;
        for (double s = sa; s < sb; s += 0.62) {
            const V3 p = w.W(s, y0 - 0.02, dd);
            face(mb, p - w.t * 0.07 - w.n * 0.07, p + w.t * 0.07 - w.n * 0.07, p + w.t * 0.07 + w.n * 0.07, p - w.t * 0.07 + w.n * 0.07, BULB, UP * -1.0);
        }
    }
    return m;
}
}   // namespace

// ============================================================================================================================
// The Granada Theatre
// ============================================================================================================================
namespace {
// The plan (the 1938-39 air photograph and the lot's lines, which Granada Center of 1991 keeps): the front on Sheridan Road
// (west), the back toward the 'L' (east), its south wall over the open corner lot toward Devon Avenue. Along Sheridan Road the
// frontispiece at the south and the three-storey north wing of shops and offices; behind them the auditorium, its stage at
// the east end under a fly loft. (u east, v south; metres from the plan's centre)
const double GW = -25.2, GE = 25.2, GN = -24.6, GS = 24.6;        // the front, the back, the north wall, the south wall
const double GF = -14.2, GT = 14.9, GV = -2.2;                    // the lobby block's back (the auditorium's west wall); the stage's front; the frontispiece's north end
const double G_WING = 13.3, G_LOBBY = 22.0, G_AUD = 24.5, G_BAND = 18.6, G_EAVE = 23.8, G_RIDGE = 34.0, G_FLY = 29.4, G_HIP = 5.0;       // (the roof shows high over the wall from Devon Avenue, its ridge long: 1950 and 1957)
const double G_SH = 22.3, G_TOP = 26.4;                           // the frontispiece's shoulders and its crest (the finial to 28 m)
const double GM0 = 4.3, GM1 = 7.3, GM_OUT = 4.4;                  // the marquee of 1940
const Col G_TC = K(0.87, 0.83, 0.72), G_TCD = K(0.76, 0.72, 0.62), G_BRICK = K(0.45, 0.28, 0.22), G_BUFF = K(0.82, 0.76, 0.63),
          G_COMMON = K(0.52, 0.39, 0.31), G_ROOF = K(0.30, 0.29, 0.29), G_MAROON = K(0.40, 0.09, 0.08), G_STEEL = K(0.58, 0.58, 0.56),
          G_GRANITE = K(0.38, 0.36, 0.35);
const Col G_LOBBYLIT = pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.55);   // the grand lobby behind the great window: lit from dusk

// the frontispiece on Sheridan Road: cream terra cotta in the Spanish Baroque, the great arched window over the marquee in a
// broad archivolt between twisted columns, an arched window either side between twisted columns too, ornament over all,
// pinnacles along its shoulders and over the middle a crest pierced by three arches, a finial on top
void g_front(MeshBuilder& mb) {
    const Wall w = wall(GW, GS, GW, GV);                             // it faces west; s from its south corner
    const double L = w.len, c = L / 2;
    const double gr = 3.45, gs = 16.05, g0 = 7.6, gR = 4.95;           // the great window: its radius, springing and sill; its archivolt's outer radius
    const double sr = 1.45, ss = 14.95, s0 = 8.6, sR = 1.85;           // the side bays' windows
    const double sb[2] = {4.75, L - 4.75};
    Hole hs[8]; int nh = 0;
    hs[nh++] = Hole{5.0, L - 5.0, 0, 3.75};                            // the doors
    hs[nh++] = Hole{1.9, 3.5, 0.75, 3.25}; hs[nh++] = Hole{L - 3.5, L - 1.9, 0.75, 3.25};     // the poster cases
    hs[nh++] = Hole{c - gR, c + gR, g0, gs + gR};                      // the great window in its archivolt
    for (int i = 0; i < 2; i++) hs[nh++] = Hole{sb[i] - sR, sb[i] + sR, s0, ss + sR};
    holed(mb, w, 0, L, FY, G_SH, hs, nh, G_TC);
    if (!CLOSE) {
        const double tr0[1] = {0};
        arched(mb, w, c, gr, g0, gs, 0, G_LOBBYLIT, G_TC, BRONZE, 1, tr0, 0, 8);
        for (int i = 0; i < 2; i++) arched(mb, w, sb[i], sr, s0, ss, 0, pane(K(0.21, 0.17, 0.12), 0.03, 0.2, hash2(31, i)), G_TC, BRONZE, 1, tr0, 0, 6);
        window(mb, w, hs[0], 1.0, 10, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.4), G_TC, BRONZE, 0.07);
        const double cs[7] = {c, c - 5.6, c - 4.2, c - 1.5, c, c + 1.5, c + 4.2}, cy[7] = {G_SH, G_SH, G_TOP - 2.3, G_TOP - 0.8, G_TOP, G_TOP - 0.8, G_TOP - 2.3};
        fan(mb, w, cs, cy, 7, 0, G_TC); tri(mb, w.W(c + 4.2, G_TOP - 2.3, 0), w.W(c + 5.6, G_SH, 0), w.W(c, G_SH, 0), G_TC, w.n);
        return;
    }
    // the great window: the archivolt and its legs, the wall over it, the glass with its mullions, transoms and the rose
    arch_band(mb, w, c, gs, gr, gR, 0, G_TC, 16);
    rect(mb, w, c - gR, c - gr, g0, gs, 0, G_TC); rect(mb, w, c + gr, c + gR, g0, gs, 0, G_TC);
    arch_spandrels(mb, w, c, gR, gs, c - gR, c + gR, gs + gR, 0, G_TC, 16);
    const double tr[2] = {10.4, 13.2};
    arched(mb, w, c, gr, g0, gs, 0.45, G_LOBBYLIT, G_TC, scale(BRONZE, 1.4), 4, tr, 2, 16);
    rose(mb, w, c, gs + 0.55, 1.25, -0.4, scale(BRONZE, 1.3));
    // the side bays' windows, their bands and the wall over them
    for (int i = 0; i < 2; i++) {
        arch_band(mb, w, sb[i], ss, sr, sR, 0, G_TC, 10);
        rect(mb, w, sb[i] - sR, sb[i] - sr, s0, ss, 0, G_TC); rect(mb, w, sb[i] + sr, sb[i] + sR, s0, ss, 0, G_TC);
        arch_spandrels(mb, w, sb[i], sR, ss, sb[i] - sR, sb[i] + sR, ss + sR, 0, G_TC, 10);
        const double t1[1] = {11.2};
        arched(mb, w, sb[i], sr, s0, ss, 0.3, pane(K(0.21, 0.17, 0.12), 0.03, 0.2, hash2(31, i)), G_TC, scale(BRONZE, 1.4), 2, t1, 1, 10);
    }
    // the doors under the marquee, the poster cases, a granite base
    window(mb, w, hs[0], 1.0, 10, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.4), G_TC, BRONZE, 0.07);
    for (int i = 1; i < 3; i++) window(mb, w, hs[i], 0.12, 1, 1, rgb(0.70, 0.60, 0.46, 0.1), G_TC, BRONZE, 0.05);
    if (CLOSE) {
        rect(mb, w, 0, 5.0, FY, 0.55, 0.08, G_GRANITE); rect(mb, w, L - 5.0, L, FY, 0.55, 0.08, G_GRANITE);
        face(mb, w.W(0, 0.55, 0), w.W(5.0, 0.55, 0), w.W(5.0, 0.55, 0.08), w.W(0, 0.55, 0.08), scale(G_GRANITE, 1.2), UP);
        face(mb, w.W(L - 5.0, 0.55, 0), w.W(L, 0.55, 0), w.W(L, 0.55, 0.08), w.W(L - 5.0, 0.55, 0.08), scale(G_GRANITE, 1.2), UP);
        // the box office in the middle of the doors
        block(mb, w, c - 0.8, c + 0.8, 0, 2.6, -1.0, -0.2, BRONZE);
        rect(mb, w, c - 0.6, c + 0.6, 1.2, 2.2, -0.19, pane(K(0.22, 0.18, 0.12), 0.0, 0.0, 0.3));
    }
    if (!CLOSE) return;
    // ---- the ornament ----
    // the archivolt: its inner and outer mouldings, a band of bosses between, a cartouche over its crown
    arch_band(mb, w, c, gs, gr, gr + 0.25, 0.12, scale(G_TC, 1.03), 16);
    arch_band(mb, w, c, gs, gR - 0.3, gR, 0.15, scale(G_TC, 1.02), 16);
    arch_band(mb, w, c, gs, gr + 0.25, gR - 0.3, 0.05, G_TCD, 16);
    for (int i = 0; i <= 14; i++) { const double a = PI * i / 14, r = (gr + gR) / 2; boss(mb, w, c + r * m_cos(a), gs + r * m_sin(a), 0.22, 0.05, scale(G_TC, i % 2 ? 0.95 : 1.05)); }
    for (double y = g0 + 0.5; y < gs - 0.3; y += 1.1) for (int e = -1; e <= 1; e += 2) relief(mb, w, c + e * (gr + gR) / 2, y, 0.45, 0.42, G_TC, 0.05);
    {
        const double X[] = {0.0, 0.55, 0.95, 0.80, 1.00, 0.85, 0.55, 0.30, 0.0}, Y[] = {0.0, 0.05, 0.25, 0.45, 0.65, 0.85, 0.92, 1.0, 0.94};
        double s_[20], y_[20]; int k = 0; const double y0 = gs + gR - 0.6, hh = 2.1, hw = 0.95;
        s_[k] = c; y_[k] = y0 + hh * 0.45; k++;
        for (int i = 0; i < 9; i++) { s_[k] = c + X[i] * hw; y_[k] = y0 + Y[i] * hh; k++; }
        for (int i = 7; i >= 0; i--) { s_[k] = c - X[i] * hw; y_[k] = y0 + Y[i] * hh; k++; }
        plaque(mb, w, s_, y_, k, 0, 0.28, scale(G_TC, 1.04));
        block(mb, w, c - 0.38, c + 0.38, y0 + 0.55, y0 + 1.45, 0.28, 0.4, G_TCD);           // its shield
    }
    // the twisted columns either side of the great arch, on their pedestals, under capitals and pinnacles
    for (int e = -1; e <= 1; e += 2) {
        const double x = c + e * (gR + 0.42);
        block(mb, w, x - 0.42, x + 0.42, g0 - 0.6, g0, 0, 0.78, G_TC);
        rope(mb, w.W(x, 0, 0.4), 0.32, g0, gs + 1.0, scale(G_TC, 1.02));
        block(mb, w, x - 0.45, x + 0.45, gs + 1.0, gs + 1.6, 0, 0.8, scale(G_TC, 1.04));
        pinnacle(mb, w.W(x, gs + 1.6, 0.4), 0.3, 2.6, G_TC);
    }
    // the side bays: a moulding round each window, twisted columns either side, a sill with a balconette of terra cotta, a
    // shell niche over the window, panels of ornament up to the shoulders
    for (int i = 0; i < 2; i++) {
        const double x = sb[i];
        arch_band(mb, w, x, ss, sr, sr + 0.16, 0.1, scale(G_TC, 1.03), 10);
        for (int e = -1; e <= 1; e += 2) {
            const double xc = x + e * (sR + 0.3);
            block(mb, w, xc - 0.3, xc + 0.3, 7.5, 7.95, 0, 0.6, G_TC);
            rope(mb, w.W(xc, 0, 0.3), 0.22, 7.95, ss + 0.4, G_TC);
            block(mb, w, xc - 0.32, xc + 0.32, ss + 0.4, ss + 0.85, 0, 0.62, scale(G_TC, 1.04));
            finial(mb, w.W(xc, ss + 0.85, 0.3), 0.2, 1.2, G_TC);
        }
        block(mb, w, x - 1.7, x + 1.7, s0 - 0.35, s0, 0, 0.45, scale(G_TC, 1.03));
        for (double xb = x - 1.5; xb <= x + 1.51; xb += 0.375) block(mb, w, xb - 0.07, xb + 0.07, s0, s0 + 0.7, 0.3, 0.42, G_TC, false);
        block(mb, w, x - 1.6, x + 1.6, s0 + 0.7, s0 + 0.82, 0.28, 0.45, G_TC);
        scallop(mb, w, x, ss + sR + 0.15, 1.0, 0, 0.18, scale(G_TC, 1.02));
        relief(mb, w, x, 19.9, 1.15, 0.75, G_TC, 0.02);
        for (int e = -1; e <= 1; e += 2) { relief(mb, w, x + e * 1.35, 17.9, 0.32, 0.5, G_TC, 0.02); boss(mb, w, x + e * 1.35, 21.0, 0.2, 0.04, G_TCD); }
    }
    // the outer piers: panels of ornament one over another; the ground storey's pilasters
    for (int e = 0; e < 2; e++) {
        const double x = e ? L - 0.65 : 0.65;
        for (double y = 5.0; y < G_SH - 1.2; y += 1.55) relief(mb, w, x, y, 0.45, 0.62, G_TC, 0.04);
        block(mb, w, x - 0.6, x + 0.6, 0.55, 4.2, 0, 0.12, scale(G_TC, 1.02), false);
    }
    // the frieze and the cornice along the shoulders, pinnacles over the piers and the columns
    {
        const P2 path[2] = {{GW, GS}, {GW, GV}};
        const double py[9] = {G_SH - 1.3, G_SH - 1.3, G_SH - 0.75, G_SH - 0.75, G_SH - 0.45, G_SH - 0.1, G_SH - 0.1, G_SH, G_SH},
                     pd[9] = {0, 0.1, 0.1, 0.18, 0.3, 0.5, 0.5, 0.15, 0};
        moulding(mb, path, 2, py, pd, 9, G_TC);
        for (double x = 0.3; x < L - 0.2; x += 0.55) rect(mb, w, x - 0.12, x + 0.12, G_SH - 1.2, G_SH - 0.85, 0.105, G_TCD);     // its dentils
        const double pin[6] = {0.65, sb[0] - sR - 0.3, sb[0] + sR + 0.3, sb[1] - sR - 0.3, sb[1] + sR + 0.3, L - 0.65};
        for (int i = 0; i < 6; i++) pinnacle(mb, w.W(pin[i], G_SH, 0.15), 0.26, 2.4, G_TC);
    }
    // the crest over the middle: a wall of terra cotta (its outline a baroque gable) pierced by three round-headed arches, the
    // middle one larger, small pinnacles on its shoulders and the finial on top; seen from behind, its plain back
    {
        const int NP = 11;
        const double X[NP] = {0.0, 0.9, 1.5, 1.9, 2.3, 3.0, 3.6, 4.2, 4.9, 5.3, 5.6},
                     Y[NP] = {G_TOP, G_TOP - 0.3, G_TOP - 0.8, G_TOP - 1.4, G_TOP - 1.4, G_TOP - 1.25, G_TOP - 1.5, G_TOP - 2.3, G_TOP - 2.9, G_TOP - 3.5, G_SH};
        auto top = [&](double x) { x = m_abs(x); for (int i = 0; i + 1 < NP; i++) if (x <= X[i + 1]) return Y[i] + (Y[i + 1] - Y[i]) * (x - X[i]) / (X[i + 1] - X[i]); return G_SH; };
        struct Op { double sc, r, y0, ys; } op[3] = {{c, 0.7, G_SH + 0.6, G_SH + 2.35}, {c - 2.65, 0.42, G_SH + 0.95, G_SH + 1.8}, {c + 2.65, 0.42, G_SH + 0.95, G_SH + 1.8}};
        const double st = 0.35; const int ns = (int)(11.2 / st);
        for (int k = 0; k < ns; k++) {
            const double xa = -5.6 + 11.2 * k / ns, xb = -5.6 + 11.2 * (k + 1) / ns, sa = c + xa, sb2 = c + xb;
            const double ta = top(xa), tb = top(xb);
            // the opening this strip crosses, if any: its foot and its head (the arch) over the strip
            double lo = 1e9, hia = 0, hib = 0;
            for (int o = 0; o < 3; o++) {
                const double xm = (sa + sb2) / 2;
                if (xm > op[o].sc - op[o].r && xm < op[o].sc + op[o].r) {
                    lo = op[o].y0;
                    auto head = [&](double s) { const double dx = m_clamp(s - op[o].sc, -op[o].r, op[o].r); return op[o].ys + m_sqrt(m_max(0.0, op[o].r * op[o].r - dx * dx)); };
                    hia = head(sa); hib = head(sb2);
                }
            }
            for (int side = 0; side < 2; side++) {
                const double d = side ? -0.7 : 0.0; const V3 want = side ? w.n * -1.0 : w.n;
                const Col col = side ? scale(G_TC, 0.85) : G_TC;
                if (lo > 1e8) face(mb, w.W(sa, G_SH, d), w.W(sb2, G_SH, d), w.W(sb2, tb, d), w.W(sa, ta, d), col, want);
                else {
                    face(mb, w.W(sa, G_SH, d), w.W(sb2, G_SH, d), w.W(sb2, lo, d), w.W(sa, lo, d), col, want);
                    face(mb, w.W(sa, hia, d), w.W(sb2, hib, d), w.W(sb2, tb, d), w.W(sa, ta, d), col, want);
                }
            }
            face(mb, w.W(sa, ta, 0), w.W(sb2, tb, 0), w.W(sb2, tb, -0.7), w.W(sa, ta, -0.7), scale(G_TC, 1.05), UP + w.t * (ta - tb));     // its top
            if (lo < 1e8) {                                               // the opening's reveals: its sill and the soffit of its head
                face(mb, w.W(sa, lo, 0), w.W(sb2, lo, 0), w.W(sb2, lo, -0.7), w.W(sa, lo, -0.7), scale(G_TC, 0.95), UP);
                face(mb, w.W(sa, hia, 0), w.W(sb2, hib, 0), w.W(sb2, hib, -0.7), w.W(sa, hia, -0.7), scale(G_TC, 0.6), UP * -1.0);
            }
        }
        for (int o = 0; o < 3; o++) {                                     // the openings' sides
            for (int e = -1; e <= 1; e += 2) { const double x = op[o].sc + e * op[o].r; face(mb, w.W(x, op[o].y0, 0), w.W(x, op[o].ys, 0), w.W(x, op[o].ys, -0.7), w.W(x, op[o].y0, -0.7), scale(G_TC, 0.75), w.t * -(double)e); }
            arch_band(mb, w, op[o].sc, op[o].ys, op[o].r, op[o].r + 0.18, 0.08, scale(G_TC, 1.04), 8);
            for (int e = -1; e <= 1; e += 2) block(mb, w, op[o].sc + e * (op[o].r + 0.09) - 0.09, op[o].sc + e * (op[o].r + 0.09) + 0.09, op[o].y0, op[o].ys, 0, 0.08, scale(G_TC, 1.04), false);
        }
        for (int e = -1; e <= 1; e += 2) {
            pinnacle(mb, w.W(c + e * 5.3, G_SH, -0.1), 0.22, 2.1, G_TC);
            pinnacle(mb, w.W(c + e * 2.65, top(2.65), -0.35), 0.16, 1.1, G_TC);
            scallop(mb, w, c + e * 4.2, G_SH + 0.2, 0.55, 0, 0.1, G_TC);
        }
        finial(mb, w.W(c, G_TOP - 0.1, -0.35), 0.32, 1.7, G_TC);
        scallop(mb, w, c, G_SH + 3.15, 0.5, 0, 0.1, scale(G_TC, 1.03));
    }
    // a field of small bosses on the wall about the side bays' upper panels (the front's ornament, seen from the street)
    for (int i = 0; i < 2; i++) for (double y = 17.2; y < G_SH - 1.6; y += 0.7) for (int e = -1; e <= 1; e += 2) {
        const double x = sb[i] + e * 2.25 + (((int)(y * 10)) % 2 ? 0.18 : -0.18);
        if (x > 0.2 && x < L - 0.2) boss(mb, w, x, y, 0.12, 0.03, G_TCD);
    }
}
// the marquee of 1940 (smaller than the first, the photographs of 1956 and 1960): a trapezoid with GRANADA in lights on its face
// between two attraction boards, boards on its slanting ends, the Balaban & Katz plaque on top, bulbs all round
void g_marquee(MeshBuilder& mb) {
    const Wall w = wall(GW, GS, GW, GV); const double L = w.len;
    const Marquee m = marquee(mb, w, 1.4, 4.6, L - 4.6, L - 1.4, GM_OUT, GM0, GM1, K(0.86, 0.84, 0.78), K(0.88, 0.86, 0.80));
    const double fl = m.front.len, y0 = GM0, y1 = GM1;
    // the face: the name panel in the middle, dark, GRANADA in lights; the boards either side
    rect(mb, m.front, 4.3, fl - 4.3, y0 + 0.35, y1 - 0.3, 0.02, K(0.20, 0.10, 0.09));
    rect(mb, m.front, 0.3, 4.1, y0 + 0.35, y1 - 0.3, 0.02, BOARD); rect(mb, m.front, fl - 4.1, fl - 0.3, y0 + 0.35, y1 - 0.3, 0.02, BOARD);
    rect(mb, m.end0, 0.3, m.end0.len - 0.3, y0 + 0.35, y1 - 0.3, 0.02, BOARD); rect(mb, m.end1, 0.3, m.end1.len - 0.3, y0 + 0.35, y1 - 0.3, 0.02, BOARD);
    if (!CLOSE) return;
    letters(mb, m.front, fl / 2, (y0 + y1) / 2 + 0.05, "GRANADA", 1.45, 0.24, 1.5, BULB, 0.04);
    letters(mb, m.front, fl - 2.2, y1 - 0.85, "AIR COOLED", 0.42, 0.075, 1.4, INK, 0.035);
    letters(mb, m.front, fl - 2.2, y0 + 1.05, "TWO FEATURES", 0.38, 0.07, 1.4, INK, 0.035);
    letters(mb, m.front, 2.2, y1 - 0.85, "BALABAN AND", 0.4, 0.075, 1.4, INK, 0.035);
    letters(mb, m.front, 2.2, y0 + 1.05, "KATZ GRANADA", 0.38, 0.07, 1.4, INK, 0.035);
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? m.end1 : m.end0;
        letters(mb, f, f.len / 2, y1 - 0.85, "STAGE AND", 0.4, 0.075, 1.4, INK, 0.035);
        letters(mb, f, f.len / 2, y0 + 1.05, "SCREEN", 0.42, 0.075, 1.4, INK, 0.035);
    }
    // the plaque on top: BALABAN AND KATZ, and the rods tying the marquee to the front
    block(mb, m.front, fl / 2 - 1.5, fl / 2 + 1.5, y1, y1 + 0.55, -0.3, 0.0, K(0.84, 0.80, 0.70));
    letters(mb, m.front, fl / 2, y1 + 0.28, "BALABAN AND KATZ", 0.26, 0.05, 1.4, K(0.30, 0.18, 0.12), 0.02);
    for (int e = 0; e < 2; e++) { const double s = e ? L - 5.5 : 5.5; strut(mb, w.W(s, y1 - 0.1, GM_OUT - 0.4), w.W(s, y1 + 3.6, 0.05), 0.04, IRON); }
}
// the vertical sign of the photographs of the 1940s and 1950s: GRANADA a letter to a box, white on maroon, each box edged in
// red neon, one over another on a steel frame at the frontispiece's north corner, a little frame on top, braced to the roof
void g_sign(MeshBuilder& mb) {
    const double u0 = GW - 2.95, u1 = GW - 0.55, v0 = -1.7, v1 = -0.8, bh = 3.15, gap = 0.35, ytop = 32.85;
    const char* name[7] = {"G", "R", "A", "N", "A", "D", "A"};
    if (!CLOSE) { box(mb, u0, u1, v0, v1, ytop - 7 * bh - 6 * gap, ytop, LIT_SIGN, scale(G_MAROON, 1.2)); return; }
    box(mb, u1, GW - 0.05, (v0 + v1) / 2 - 0.22, (v0 + v1) / 2 + 0.22, GM1 + 0.3, ytop + 1.8, G_STEEL, G_STEEL);       // the spine against the wall
    for (int i = 0; i < 7; i++) {
        const double y1 = ytop - i * (bh + gap), y0 = y1 - bh;
        box(mb, u0, u1, v0, v1, y0, y1, G_MAROON, scale(G_MAROON, 0.8));
        face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v1, y0), P(u0, v1, y0), scale(G_MAROON, 0.6), UP * -1.0);
        for (int e = 0; e < 2; e++) {
            const Wall f = e ? wall(u1, v1 + 0.01, u0, v1 + 0.01) : wall(u0, v0 - 0.01, u1, v0 - 0.01);       // the south face, the north
            const double l = f.len;
            rect(mb, f, 0.12, 0.22, y0 + 0.12, y1 - 0.12, 0.01, NEONRED); rect(mb, f, l - 0.22, l - 0.12, y0 + 0.12, y1 - 0.12, 0.01, NEONRED);
            rect(mb, f, 0.12, l - 0.12, y0 + 0.12, y0 + 0.22, 0.01, NEONRED); rect(mb, f, 0.12, l - 0.12, y1 - 0.22, y1 - 0.12, 0.01, NEONRED);
            letters(mb, f, l / 2, (y0 + y1) / 2, name[i], 2.15, 0.33, 1.5, BULB, 0.03);
        }
    }
    // the little frame on top, and the braces back over the frontispiece to the roof
    const double yt = ytop + 1.8;
    for (int i = 0; i < 4; i++) { const double u = i % 2 ? u1 - 0.1 : u0 + 0.1, v = i / 2 ? v1 - 0.1 : v0 + 0.1; box(mb, u - 0.05, u + 0.05, v - 0.05, v + 0.05, ytop, yt, G_STEEL, G_STEEL); }
    box(mb, u0, u1, v0, v1, yt - 0.12, yt, G_STEEL, G_STEEL);
    const double vm = (v0 + v1) / 2;
    strut(mb, P(GW - 0.3, vm, yt), P(GW + 5.0, vm, G_LOBBY), 0.1, G_STEEL);
    strut(mb, P(GW - 0.3, vm, yt - 4.5), P(GW + 5.0, vm, G_LOBBY), 0.08, G_STEEL);
    strut(mb, P(GW - 0.3, vm, 26.0), P(GW + 2.5, vm, G_LOBBY), 0.08, G_STEEL);
    strut(mb, P(GW + 5.0, vm, G_LOBBY), P(GW + 5.0, vm, G_LOBBY + 0.4), 0.15, G_STEEL);
}
// the shops along the north wing: cream piers, plate glass, transoms, a sign board over each
void g_shops(MeshBuilder& mb, const Wall& w, double s0, double s1, int n, int seed) {
    const double pw = 0.5, G0 = 0.45, G1 = 2.8, T1 = 3.6, F0 = 3.75, F1 = 4.6;
    const double bw = (s1 - s0) / n;
    rect(mb, w, s0, s1, FY, G0, 0.05, G_GRANITE);
    block(mb, w, s0, s1, F0, F1, 0, 0.1, G_TC);
    for (int i = 0; i <= n; i++) { const double x = s0 + bw * i, a = i == 0 ? x : i == n ? x - pw : x - pw / 2, b = i == 0 ? x + pw : i == n ? x : x + pw / 2; block(mb, w, a, b, G0, F0, -0.3, 0.1, G_TC); }
    const Col SIGNS[4] = {K(0.16, 0.24, 0.18), K(0.50, 0.12, 0.10), K(0.14, 0.15, 0.20), K(0.60, 0.50, 0.30)};
    for (int i = 0; i < n; i++) {
        const double a = s0 + bw * i + (i == 0 ? pw : pw / 2), b = s0 + bw * (i + 1) - (i == n - 1 ? pw : pw / 2), h = hash2(seed * 17 + i, 5);
        rect(mb, w, a, b, G0, G1, -0.3, shop_glass(h));
        rect(mb, w, a, b, G1 + 0.08, T1, -0.3, pane(K(0.12, 0.12, 0.11), 0.1, 0.4, h));
        rect(mb, w, a + 0.1, b - 0.1, F0 + 0.1, F1 - 0.12, 0.11, SIGNS[(i + seed) % 4]);
        if (!CLOSE) continue;
        rect(mb, w, a, b, G1, G1 + 0.08, -0.25, BRONZE);
        face(mb, w.W(a, G0, 0), w.W(b, G0, 0), w.W(b, G0, -0.3), w.W(a, G0, -0.3), scale(G_TC, 1.1), UP);
        face(mb, w.W(a, T1, 0), w.W(b, T1, 0), w.W(b, T1, -0.3), w.W(a, T1, -0.3), scale(G_TC, 0.6), UP * -1.0);
        rect(mb, w, a, b, T1, F0, -0.01, scale(G_TC, 0.9));
        face(mb, w.W(a, F0 - 0.02, 0.0), w.W(b, F0 - 0.02, 0.0), w.W(b, F0 - 0.02, 1.4), w.W(a, F0 - 0.02, 1.4), K(0.42, 0.20, 0.14), UP * -1.0);      // a canvas awning, rolled out
        face(mb, w.W(a, F0 - 0.02, 1.4), w.W(b, F0 - 0.02, 1.4), w.W(b, F0 - 0.4, 1.45), w.W(a, F0 - 0.4, 1.45), scale(K(0.42, 0.20, 0.14), 0.9), w.n);
    }
}
// the north wing: three storeys of shops and offices in cream terra cotta along Sheridan Road, six bays of paired windows
// between pilasters, a cornice and a parapet with urns; the driveway to the back under its north bay
void g_wing(MeshBuilder& mb) {
    const Wall w = wall(GW, GV, GW, GN);                               // its front faces west; s from the frontispiece northward
    const double L = w.len, bw = L / 6, F1 = 4.6, PAR = G_WING;
    Hole hs[24]; int nh = 0;                                           // (six bays, two storeys, two windows to each)
    for (int i = 0; i < 6; i++) {
        const double x = bw * (i + 0.5);
        for (int k = 0; k < 2; k++) for (int e = -1; e <= 1; e += 2) hs[nh++] = Hole{x + e * 0.8 - 0.55, x + e * 0.8 + 0.55, k ? 9.45 : 5.85, k ? 11.75 : 8.15};
    }
    holed(mb, w, 0, L, F1, PAR - 0.45, hs, nh, G_TC);
    for (int i = 0; i < nh; i++) window(mb, w, hs[i], 0.18, 1, 2, pane(GLASS, 0.25, 1.1, hash2(41, i)), G_TC, K(0.84, 0.82, 0.76), 0.045);
    g_shops(mb, w, 0, bw * 5, 5, 3);
    // the driveway under the north bay: its opening, the passage running back through the wing
    {
        const double a = bw * 5 + 0.35, b = L - 0.35, hgt = 4.1;
        rect(mb, w, bw * 5, a, FY, F1, 0, G_TC); rect(mb, w, b, L, FY, F1, 0, G_TC); rect(mb, w, a, b, hgt, F1, 0, G_TC);
        if (CLOSE) {
            const double dep = GF - GW;
            face(mb, w.W(a, 0, 0), w.W(a, hgt, 0), w.W(a, hgt, -dep), w.W(a, 0, -dep), scale(G_COMMON, 0.7), w.t);
            face(mb, w.W(b, 0, 0), w.W(b, hgt, 0), w.W(b, hgt, -dep), w.W(b, 0, -dep), scale(G_COMMON, 0.7), w.t * -1.0);
            face(mb, w.W(a, hgt, 0), w.W(b, hgt, 0), w.W(b, hgt, -dep), w.W(a, hgt, -dep), scale(G_COMMON, 0.45), UP * -1.0);
            face(mb, w.W(a, 0.02, 0), w.W(b, 0.02, 0), w.W(b, 0.02, -dep), w.W(a, 0.02, -dep), K(0.36, 0.35, 0.33), UP);
            block(mb, w, a - 0.2, b + 0.2, hgt, hgt + 0.3, 0, 0.12, scale(G_TC, 1.04));
        }
    }
    if (!CLOSE) { rect(mb, w, 0, L, PAR - 0.45, PAR, 0, G_TC); return; }
    // pilasters between the bays, the spandrels' panels, the cornice and the parapet with urns over the pilasters
    for (int i = 0; i <= 6; i++) {
        const double x = bw * i, a = i == 0 ? x : x - 0.28, b = i == 6 ? x : x + 0.28;
        block(mb, w, a, b, F1, PAR - 1.0, 0, 0.12, scale(G_TC, 1.03), false);
        relief(mb, w, m_clamp(x, 0.35, L - 0.35), PAR - 1.35, 0.3, 0.3, G_TC, 0.12);
    }
    for (int i = 0; i < 6; i++) {
        const double x = bw * (i + 0.5);
        rect(mb, w, x - 1.45, x + 1.45, 8.45, 9.2, 0.03, G_TCD);
        relief(mb, w, x, 8.82, 0.3, 0.28, G_TC, 0.03);
        block(mb, w, x - 1.5, x + 1.5, 5.65, 5.85, 0, 0.1, scale(G_TC, 1.04));
    }
    block(mb, w, 0, L, F1, F1 + 0.35, 0, 0.16, scale(G_TC, 1.05));
    const P2 path[2] = {{GW, GV}, {GW, GN}};
    const double py[7] = {PAR - 1.0, PAR - 1.0, PAR - 0.7, PAR - 0.62, PAR - 0.45, PAR - 0.45, PAR - 0.45}, pd[7] = {0, 0.08, 0.12, 0.45, 0.45, 0.0, 0.0};
    moulding(mb, path, 2, py, pd, 6, G_TC);
    rect(mb, w, 0, L, PAR - 0.45, PAR, 0, G_TC);
    for (int i = 0; i <= 6; i++) finial(mb, w.W(m_clamp(bw * i, 0.25, L - 0.25), PAR, -0.15), 0.18, 0.85, G_TC);
}
// a side or back wall of the auditorium and the stage: red-brown brick between cream pilaster strips over a cream base, a
// cream band at the top with a large lozenge in each bay, a coping; from y = yb (0: from the ground). `lamps`: wall lamps on
// the strips; doors: exits at the foot (s, width)
void g_side(MeshBuilder& mb, const Wall& w, double s0, double s1, int bays, double yb, bool lamps, const double* doors, int nd, int seed) {
    const double top = G_AUD, band = G_BAND, bw = (s1 - s0) / bays, base = 1.6;
    Hole hs[8]; int nh = 0;
    for (int i = 0; i < nd && nh < 8; i++) hs[nh++] = Hole{doors[2 * i] - doors[2 * i + 1] / 2, doors[2 * i] + doors[2 * i + 1] / 2, 0, 2.6};
    if (yb < 0.5) {
        holed(mb, w, s0, s1, FY, base, hs, nh, G_TC);
        holed(mb, w, s0, s1, base, band, hs, nh, G_BRICK);
        for (int i = 0; i < nh; i++) window(mb, w, hs[i], 0.2, 2, 1, K(0.30, 0.22, 0.16), G_TC, IRON, 0.06);
        if (CLOSE) for (int i = 0; i < nh; i++) block(mb, w, hs[i].s0 - 0.4, hs[i].s1 + 0.4, 2.6, 2.75, 0, 0.9, K(0.30, 0.30, 0.29));      // a canopy over each exit
        if (CLOSE) block(mb, w, s0, s1, base - 0.15, base, 0, 0.08, scale(G_TC, 1.05));
    } else if (yb < band) rect(mb, w, s0, s1, yb, band, 0, G_BRICK);
    rect(mb, w, s0, s1, m_max(band, yb), top - 0.7, 0, G_TC);
    // the band's lozenges, a strip under it, the coping
    for (int i = 0; i < bays; i++) {
        const double x = s0 + bw * (i + 0.5), ym = (band + 0.35 + top - 0.7) / 2, hh = (top - 0.7 - band - 0.35) / 2 - 0.25, hw = m_min(bw * 0.42, hh * 1.3);
        if (CLOSE) {
            lozenge_ring(mb, w, x, ym, hw, hh, 0.17, 0.03, scale(G_BRICK, 1.15));
            lozenge(mb, w, x, ym, hw * 0.36, hh * 0.36, 0.03, scale(G_BRICK, 1.15));
            lozenge_ring(mb, w, x, ym, hw * 0.66, hh * 0.66, 0.09, 0.03, scale(G_TC, 0.84));
        } else lozenge(mb, w, x, ym, hw, hh, 0.04, scale(G_BRICK, 1.2));
    }
    if (!CLOSE) { rect(mb, w, s0, s1, top - 0.7, top, 0, scale(G_TC, 1.05)); return; }
    block(mb, w, s0, s1, band, band + 0.35, 0, 0.14, scale(G_TC, 1.04));
    block(mb, w, s0, s1, top - 0.7, top - 0.45, 0, 0.18, scale(G_TC, 1.02));
    block(mb, w, s0, s1, top - 0.2, top, -0.3, 0.12, scale(G_TC, 1.06));
    rect(mb, w, s0, s1, top - 0.45, top - 0.2, 0, G_TC);
    // the pilaster strips (and the lamps on them, lit at dusk along the street side)
    for (int i = 0; i <= bays; i++) {
        const double x = s0 + bw * i, a = i == 0 ? x : x - 0.38, b = i == bays ? x : x + 0.38;
        bool door = false; for (int k = 0; k < nh; k++) if (x > hs[k].s0 - 0.5 && x < hs[k].s1 + 0.5) door = true;
        if (m_max(yb, base) < band) block(mb, w, a, b, door ? 2.8 : m_max(yb, base), band, 0, 0.1, scale(G_TC, 0.97), false);
        if (lamps && i > 0 && i < bays) {
            block(mb, w, x - 0.06, x + 0.06, 6.3, 6.45, 0.1, 0.75, IRON);
            const V3 g = w.W(x, 6.1, 0.72);
            face(mb, g - w.t * 0.13 + UP * -0.15, g + w.t * 0.13 + UP * -0.15, g + w.t * 0.13 + UP * 0.15, g - w.t * 0.13 + UP * 0.15, BULB, w.n);
            face(mb, g - w.n * 0.13 + UP * -0.15, g + w.n * 0.13 + UP * -0.15, g + w.n * 0.13 + UP * 0.15, g - w.n * 0.13 + UP * 0.15, BULB, w.t);
        }
    }
    (void)seed;
}
// the auditorium's hipped roof: slate-dark slopes from the eaves behind the parapets up to a ridge running east and west
void g_roof(MeshBuilder& mb) {
    const double vi = GS - 0.45, u0 = GF + 0.45, u1 = GT, r0 = u0 + G_HIP, r1 = u1 - G_HIP, k = (G_RIDGE - G_EAVE) / vi, kh = (G_RIDGE - G_EAVE) / G_HIP;
    face(mb, P(u0, vi, G_EAVE), P(u1, vi, G_EAVE), P(r1, 0, G_RIDGE), P(r0, 0, G_RIDGE), G_ROOF, UP + S * k);
    face(mb, P(u0, -vi, G_EAVE), P(u1, -vi, G_EAVE), P(r1, 0, G_RIDGE), P(r0, 0, G_RIDGE), scale(G_ROOF, 0.9), UP + S * -k);
    tri(mb, P(u0, -vi, G_EAVE), P(u0, vi, G_EAVE), P(r0, 0, G_RIDGE), scale(G_ROOF, 0.95), UP + E * -kh);
    tri(mb, P(u1, -vi, G_EAVE), P(u1, vi, G_EAVE), P(r1, 0, G_RIDGE), scale(G_ROOF, 0.97), UP + E * kh);
}
// the auditorium and the stage: their walls, the roof, the fly loft over the stage and the water tank on its trestle
void g_body(MeshBuilder& mb) {
    // the south wall, over the open lot toward Devon Avenue: exits at its foot, lamps on its strips
    {
        const Wall w = wall(GE, GS, GF, GS);                             // s from the back (east) westward
        const double doors[6] = {6.5, 2.2, 21.0, 2.4, 33.5, 2.4};
        g_side(mb, w, 0, w.len, 9, 0, true, doors, 3, 1);
        if (CLOSE) { fire_escape(mb, w, 12.0, 10.5, 3, IRON); fire_escape(mb, w, 27.5, 10.5, 3, IRON); }
        const Hole ex[2] = {{11.2, 12.8, 10.5, 12.8}, {26.7, 28.3, 10.5, 12.8}};
        for (int i = 0; i < 2; i++) window(mb, w, ex[i], 0.15, 2, 1, K(0.28, 0.21, 0.16), G_BRICK, IRON, 0.05);
    }
    // the north wall, over the yard behind the north wing's driveway: brick panels under the band, urns on the coping
    {
        const Wall w = wall(GF, GN, GE, GN);                             // s from the west eastward
        const double doors[4] = {5.5, 2.4, 22.0, 3.6};
        g_side(mb, w, 0, w.len, 9, 0, false, doors, 2, 2);
        if (CLOSE) {
            fire_escape(mb, w, 13.0, 10.5, 3, IRON);
            const Hole ex{12.2, 13.8, 10.5, 12.8}; window(mb, w, ex, 0.15, 2, 1, K(0.28, 0.21, 0.16), G_BRICK, IRON, 0.05);
            for (int i = 0; i <= 9; i++) finial(mb, w.W(m_clamp(w.len * i / 9, 0.3, w.len - 0.3), G_AUD, -0.05), 0.24, 1.15, G_TC);
        }
    }
    // the back, close to the 'L': the stage's wall, its big loading door, a stair tower's windows, fire escapes
    {
        const Wall w = wall(GE, GN, GE, GS);                             // s from the north southward
        const double doors[4] = {30.0, 3.4, 7.0, 1.6};
        g_side(mb, w, 0, w.len, 10, 0, false, doors, 2, 3);
        if (CLOSE) {
            Hole wn[6]; int n = 0;
            for (int k = 0; k < 5; k++) wn[n++] = Hole{42.6, 43.6, 3.6 + k * 3.0, 5.0 + k * 3.0};
            for (int k = 0; k < n; k++) window(mb, w, wn[k], 0.15, 1, 2, pane(GLASS, 0.4, 0.8, hash2(7, k)), G_BRICK, IRON, 0.04);
            fire_escape(mb, w, 15.0, 12.5, 4, IRON); fire_escape(mb, w, 36.0, 12.5, 4, IRON);
            const Hole ex[2] = {{14.2, 15.8, 12.5, 14.8}, {35.2, 36.8, 12.5, 14.8}};
            for (int i = 0; i < 2; i++) window(mb, w, ex[i], 0.15, 2, 1, K(0.28, 0.21, 0.16), G_BRICK, IRON, 0.05);
        }
    }
    // the auditorium's west wall where it rises over the north wing and over the lobby block
    {
        const Wall a = wall(GF, GV, GF, GN);                             // over the wing (faces west)
        g_side(mb, a, 0, a.len, 4, G_WING, false, nullptr, 0, 4);
        const Wall b = wall(GF, GS, GF, GV);                             // over the lobby block
        g_side(mb, b, 0, b.len, 5, G_LOBBY, false, nullptr, 0, 5);
    }
    // the lobby block behind the frontispiece: its south face over the open lot (cream brick, a band of lozenges under its
    // coping), its north face over the wing's roof, its roof
    {
        const Wall s = wall(GF, GS, GW, GS);                             // faces south; s from the auditorium westward
        Hole hw[3] = {{3.0, 4.2, 9.0, 11.2}, {6.6, 7.8, 9.0, 11.2}, {4.4, 6.4, 0, 2.6}};
        holed(mb, s, 0, s.len, FY, G_LOBBY - 0.6, hw, 3, G_BUFF);
        for (int i = 0; i < 2; i++) window(mb, s, hw[i], 0.2, 1, 2, pane(DARKGLASS, 0.1, 0.5, hash2(9, i)), G_BUFF, K(0.30, 0.26, 0.2), 0.04);
        window(mb, s, hw[2], 0.25, 2, 1, K(0.30, 0.22, 0.16), G_BUFF, IRON, 0.06);
        rect(mb, s, 0, s.len, G_LOBBY - 0.6, G_LOBBY, 0, scale(G_TC, 1.02));
        if (CLOSE) {
            for (int i = 0; i < 5; i++) { const double x = 1.1 + i * 2.2; lozenge(mb, s, x, 19.6, 0.85, 1.15, 0.03, scale(G_BUFF, 0.8)); lozenge(mb, s, x, 19.6, 0.4, 0.55, 0.05, scale(G_BUFF, 1.08)); }
            block(mb, s, 0, s.len, 18.0, 18.25, 0, 0.1, scale(G_TC, 1.02)); block(mb, s, 0, s.len, 21.0, 21.25, 0, 0.1, scale(G_TC, 1.02));
            block(mb, s, 0, s.len, G_LOBBY - 0.2, G_LOBBY, -0.3, 0.12, scale(G_TC, 1.06));
        }
        const Wall n = wall(GW, GV, GF, GV);                             // faces north, over the wing's roof
        rect(mb, n, 0, n.len, G_WING - 0.45, G_LOBBY, 0, G_BUFF);
        if (CLOSE) block(mb, n, 0, n.len, G_LOBBY - 0.2, G_LOBBY, -0.3, 0.12, scale(G_TC, 1.06));
        face(mb, P(GW + 0.7, GV, G_LOBBY - 0.3), P(GF, GV, G_LOBBY - 0.3), P(GF, GS - 0.3, G_LOBBY - 0.3), P(GW + 0.7, GS - 0.3, G_LOBBY - 0.3), TAR, UP);
        face(mb, P(GW, GN, G_WING - 0.45), P(GF, GN, G_WING - 0.45), P(GF, GV, G_WING - 0.45), P(GW, GV, G_WING - 0.45), TAR, UP);      // the wing's roof
        if (CLOSE) {                                                     // the wing's north wall, over the shops north of it
            const Wall wn = wall(GW, GN, GF, GN);
            Hole h2[6]; int n2 = 0;
            for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) h2[n2++] = Hole{2.0 + i * 3.4, 3.2 + i * 3.4, k ? 9.6 : 6.0, k ? 11.6 : 8.0};
            holed(mb, wn, 0, wn.len, FY, G_WING, h2, n2, G_COMMON);
            for (int i = 0; i < n2; i++) window(mb, wn, h2[i], 0.15, 1, 2, pane(GLASS, 0.3, 1.0, hash2(13, i)), G_COMMON, K(0.7, 0.68, 0.62), 0.04);
            block(mb, wn, 0, wn.len, G_WING - 0.3, G_WING, -0.3, 0.1, scale(G_TC, 1.0));
        } else rect(mb, wall(GW, GN, GF, GN), 0, GF - GW, FY, G_WING, 0, G_COMMON);
    }
    // the roof over the auditorium: hipped, its ridge running east and west high over the parapets; the flat roof over the stage
    {
        g_roof(mb);
        const double vi = GS - 0.45;
        for (int e = -1; e <= 1; e += 2) face(mb, P(GF, e * vi, G_EAVE), P(GE, e * vi, G_EAVE), P(GE, e * GS, G_EAVE), P(GF, e * GS, G_EAVE), TAR, UP);     // the gutters behind the parapets
        face(mb, P(GT, -vi, G_EAVE), P(GE - 0.45, -vi, G_EAVE), P(GE - 0.45, vi, G_EAVE), P(GT, vi, G_EAVE), TAR, UP);
        face(mb, P(GF, -vi, G_EAVE), P(GF + 0.45, -vi, G_EAVE), P(GF + 0.45, vi, G_EAVE), P(GF, vi, G_EAVE), TAR, UP);
        if (CLOSE) for (int i = 0; i < 3; i++) { const double u = GF + 0.45 + G_HIP + 3.0 + i * 6.3; box(mb, u - 0.6, u + 0.6, -0.6, 0.6, G_RIDGE - 0.4, G_RIDGE + 0.9, K(0.42, 0.42, 0.40), K(0.36, 0.36, 0.34)); }    // ventilators on the ridge
    }
    // the fly loft over the stage: plain brick with recessed panels under a cream coping
    {
        const double u0 = GT + 0.5, u1 = GE - 0.8, v0 = -15.5, v1 = 15.5;
        box(mb, u0, u1, v0, v1, G_EAVE, G_FLY, G_BRICK, TAR);
        if (CLOSE) {
            const Wall f[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};
            for (int k = 0; k < 4; k++) {
                const int np = (int)(f[k].len / 4.2);
                for (int i = 0; i < np; i++) { const double a = f[k].len * i / np + 0.5, b = f[k].len * (i + 1) / np - 0.5; rect(mb, f[k], a, b, G_AUD + 0.3, G_FLY - 1.2, 0.02, scale(G_BRICK, 0.88)); }
                block(mb, f[k], 0, f[k].len, G_FLY - 0.35, G_FLY, -0.2, 0.12, scale(G_TC, 1.03));
            }
        }
        water_tank(mb, GE - 4.6, 19.0, G_AUD - 0.6, 6.8, 2.3, 4.3, PI * 0.75, "GRANADA", "THEATRE", K(0.19, 0.19, 0.18), K(0.88, 0.87, 0.82));
    }
}

void granada(MeshBuilder& mb) {
    if (!CLOSE) {
        box(mb, GW, GF, GN, GV, FY, G_WING, G_TC, TAR);
        box(mb, GW + 0.6, GF, GV, GS, FY, G_LOBBY, G_BUFF, TAR);
        box(mb, GF, GE, GN, GS, FY, G_BAND, G_BRICK, TAR);
        box(mb, GF, GE, GN, GS, G_BAND, G_AUD, G_TC, TAR);
        g_roof(mb);
        box(mb, GT + 0.5, GE - 0.8, -15.5, 15.5, G_AUD, G_FLY, G_BRICK, TAR);
        g_front(mb); g_marquee(mb); g_sign(mb);
        water_tank(mb, GE - 4.6, 19.0, G_AUD - 0.6, 6.8, 2.3, 4.3, PI * 0.75, nullptr, nullptr, K(0.19, 0.19, 0.18), K(0.88, 0.87, 0.82));
        return;
    }
    g_front(mb);
    g_marquee(mb);
    g_sign(mb);
    g_wing(mb);
    g_body(mb);
}
}   // namespace

// ============================================================================================================================
// The Uptown Theatre
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap ways 210382282 and 210382283, on the street grid): the Broadway front on the east, the Grande Lobby
// block running west from it to the Lawrence Avenue exit lobby wing, which runs south along the auditorium's east side to
// Lawrence; the auditorium north of the stage, the stage's back wall on Lawrence; Magnolia Avenue on the west, two stair towers
// on the north. (u east, v south; metres from the plan's centre)
const double UW = -44.3, UE = 11.3, UB = 44.3, UN = -25.2, UNB = -32.6, US = 32.6, ULS = -6.8, UST = 1.5, USTN = 17.0;
// heights: the stage's back wall 97 ft and the exit lobby's front 67 ft (NR); the rest [estimated] from the photographs
const double U_STAGE = 29.6, U_AUD = 27.5, U_LW = 20.4, U_GL = 23.5, U_TW = 27.4, U_SH = 25.6, U_TOP = 31.0, U_RUST = 3.35;
const double UM0 = 4.3, UM1 = 7.2, UM_OUT = 5.0;                  // the marquee of 1925
const Col U_TC = K(0.89, 0.86, 0.77), U_TCD = K(0.76, 0.72, 0.62), U_BUFF = K(0.74, 0.64, 0.47), U_DIAP = K(0.62, 0.51, 0.37),
          U_COMMON = K(0.50, 0.38, 0.30), U_GRANITE = K(0.42, 0.42, 0.41), U_STEEL = K(0.30, 0.30, 0.29);
const Col U_LOBBYLIT = pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.62);  // the Grande Lobby behind the great window: lit from dusk

// the front on Broadway, 60 ft wide and 104 ft high (NR), all cream terra cotta: two towers ending in open lanterns, between them
// the great arched window over the marquee in a broad archivolt, its arcade of four columns rising to a pierced entablature three
// fifths of the way up (NR), a diamond lattice on the towers, and over the middle an arched and pinnacled crest
void u_front(MeshBuilder& mb) {
    const Wall w = wall(UB, UN, UB, ULS);                            // it faces east; s from its north corner
    const double L = w.len, c = L / 2, tw = 3.2, tf = 0.35;          // the towers: their width, how far they stand out
    const double gr = 4.6, gs = 19.6, g0 = 8.0, gR = 6.0;            // the great window: radius, springing, sill; the archivolt's outer radius (to U_SH)
    // the middle: the doors either side of the box office, the great window in its archivolt
    Hole hs[4]; int nh = 0;
    hs[nh++] = Hole{tw + 0.2, c - 1.1, 0, 3.7}; hs[nh++] = Hole{c + 1.1, L - tw - 0.2, 0, 3.7};
    hs[nh++] = Hole{c - 0.8, c + 0.8, 0.9, 2.9};
    hs[nh++] = Hole{c - gR, c + gR, g0, U_SH};
    holed(mb, w, tw, L - tw, FY, U_SH, hs, nh, U_TC);
    // the towers: each a little proud of the middle, a window over another in it, a poster case at its foot
    for (int e = 0; e < 2; e++) {
        const double a = e ? L - tw : 0, b = e ? L : tw, x = (a + b) / 2;
        Hole th[5]; int nt = 0;
        th[nt++] = Hole{x - 0.8, x + 0.8, 0.8, 3.3};
        for (int k = 0; k < 3; k++) th[nt++] = Hole{x - 0.45, x + 0.45, 10.0 + k * 5.0, 12.0 + k * 5.0};
        th[nt++] = Hole{x - 0.55, x + 0.55, 24.3, 26.2};
        holed(mb, w, a, b, FY, U_TW, th, nt, U_TC, tf);
        const double inner = e ? a : b;
        face(mb, w.W(inner, FY, 0), w.W(inner, U_TW, 0), w.W(inner, U_TW, tf), w.W(inner, FY, tf), scale(U_TC, 0.86), w.t * (e ? -1.0 : 1.0));
        const double outer = e ? b : a;
        face(mb, w.W(outer, FY, -1.3), w.W(outer, U_TW, -1.3), w.W(outer, U_TW, tf), w.W(outer, FY, tf), scale(U_TC, 0.84), w.t * (e ? 1.0 : -1.0));
        face(mb, w.W(a, U_TW, -1.3), w.W(b, U_TW, -1.3), w.W(b, U_TW, tf), w.W(a, U_TW, tf), scale(U_TC, 1.05), UP);
        face(mb, w.W(a, U_GL - 0.5, -1.3), w.W(b, U_GL - 0.5, -1.3), w.W(b, U_TW, -1.3), w.W(a, U_TW, -1.3), scale(U_TC, 0.8), w.n * -1.0);
        window(mb, w, th[0], 0.12, 1, 1, rgb(0.70, 0.60, 0.46, 0.1), U_TC, BRONZE, 0.05);
        for (int k = 1; k < nt; k++) { Hole hk = th[k]; window(mb, Wall{w.o + w.n * tf, w.t, w.n, w.len}, hk, 0.25, 1, 2, pane(GLASS, 0.3, 0.9, hash2(77 + e, k)), U_TC, K(0.8, 0.78, 0.7), 0.04); }
        if (!CLOSE) continue;
        // the lantern on top: four posts under a little pyramid roof and a finial, pinnacles at the corners
        const V3 m = w.W(x, U_TW, tf - 0.8);
        for (int i = 0; i < 4; i++) { const V3 o = w.t * ((i % 2 ? 1 : -1) * 1.0) + w.n * ((i / 2 ? 1 : -1) * 0.6); strut(mb, m + o, m + o + UP * 1.9, 0.12, U_TC); }
        const V3 q[4] = {m + w.t * -1.2 + w.n * -0.8 + UP * 1.9, m + w.t * 1.2 + w.n * -0.8 + UP * 1.9, m + w.t * 1.2 + w.n * 0.8 + UP * 1.9, m + w.t * -1.2 + w.n * 0.8 + UP * 1.9};
        face(mb, q[0], q[1], q[2], q[3], scale(U_TC, 0.7), UP * -1.0);
        for (int i = 0; i < 4; i++) tri(mb, q[i], q[(i + 1) % 4], m + UP * 3.0, scale(U_TC, 0.92 + 0.06 * (i % 2)), (q[i] + q[(i + 1) % 4]) * 0.5 - m);
        finial(mb, m + UP * 2.95, 0.12, 0.7, U_TC);
        for (int i = 0; i < 2; i++) pinnacle(mb, w.W(i ? b - 0.3 : a + 0.3, U_TW, tf - 0.1), 0.18, 1.5, U_TC);
        // the lattice on its face, and a cornice where the middle's shoulders meet it
        diaper(mb, Wall{w.o + w.n * tf, w.t, w.n, w.len}, a + 0.25, b - 0.25, 4.6, U_TW - 0.6, th, nt, x, 0.4, 0.62, 0.035, 0.02, U_TCD);
        block(mb, w, a, b, U_TW - 0.45, U_TW, tf, tf + 0.2, scale(U_TC, 1.04));
        block(mb, w, a, b, 4.0, 4.4, tf, tf + 0.12, scale(U_TC, 1.03));
    }
    window(mb, w, hs[0], 0.9, 6, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.4), U_TC, BRONZE, 0.07);
    window(mb, w, hs[1], 0.9, 6, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.5), U_TC, BRONZE, 0.07);
    window(mb, w, hs[2], 0.3, 1, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.0, 0.3), U_GRANITE, BRONZE, 0.06);
    const double tr[1] = {17.8};
    if (!CLOSE) {
        arched(mb, w, c, gr, g0, gs, 0, U_LOBBYLIT, U_TC, BRONZE, 1, tr, 0, 8);
        const double cs[6] = {c, tw, c - 3.0, c, c + 3.0, L - tw}, cy[6] = {U_SH, U_SH, U_TOP - 2.6, U_TOP, U_TOP - 2.6, U_SH};
        fan(mb, w, cs, cy, 6, 0, U_TC);
        return;
    }
    // the great window: the archivolt and the wall over it, the glass, the arcade of four columns and its pierced entablature
    arch_band(mb, w, c, gs, gr, gR, 0, U_TC, 16);
    rect(mb, w, c - gR, c - gr, g0, gs, 0, U_TC); rect(mb, w, c + gr, c + gR, g0, gs, 0, U_TC);
    arch_spandrels(mb, w, c, gR, gs, c - gR, c + gR, U_SH, 0, U_TC, 16);
    arched(mb, w, c, gr, g0, gs, 0.6, U_LOBBYLIT, U_TC, scale(BRONZE, 1.4), 5, tr, 1, 16);
    for (int k = 1; k <= 4; k++) {
        const double x = c - gr + 2 * gr * k / 5;
        block(mb, w, x - 0.32, x + 0.32, g0, g0 + 0.5, -0.6, -0.05, U_TC);
        rope(mb, w.W(x, 0, -0.3), 0.22, g0 + 0.5, 17.0, U_TC);
        block(mb, w, x - 0.34, x + 0.34, 17.0, 17.4, -0.6, -0.05, scale(U_TC, 1.04));
    }
    for (int k = 0; k < 10; k++) {                                     // the entablature, pierced: a row of little openings
        const double a = c - gr + 2 * gr * k / 10, b = c - gr + 2 * gr * (k + 1) / 10;
        rect(mb, w, a, b, 17.4, 17.6, -0.1, scale(U_TC, 1.02)); rect(mb, w, a, b, 18.25, 18.5, -0.1, scale(U_TC, 1.02));
        rect(mb, w, a, a + 0.18, 17.6, 18.25, -0.1, U_TC); rect(mb, w, b - 0.18, b, 17.6, 18.25, -0.1, U_TC);
    }
    for (int i = 0; i <= 8; i++) { const double a = PI * i / 8; const V3 p = w.W(c, 18.5, -0.55), q = w.W(c + gr * m_cos(a), gs + gr * m_sin(a) - 0.05, -0.55); const V3 sd = normalize(cross(q - p, w.n)) * 0.05; face(mb, p - sd, q - sd, q + sd, p + sd, scale(BRONZE, 1.4), w.n); }
    // the archivolt's mouldings and bosses, panels of ornament up its legs, a cartouche at its crown
    arch_band(mb, w, c, gs, gr, gr + 0.3, 0.14, scale(U_TC, 1.03), 16);
    arch_band(mb, w, c, gs, gR - 0.3, gR, 0.16, scale(U_TC, 1.03), 16);
    arch_band(mb, w, c, gs, gr + 0.3, gR - 0.3, 0.05, U_TCD, 16);
    for (int i = 0; i <= 12; i++) { const double a = PI * i / 12, r = (gr + gR) / 2; boss(mb, w, c + r * m_cos(a), gs + r * m_sin(a), 0.2, 0.05, scale(U_TC, i % 2 ? 0.95 : 1.05)); }
    for (double y = g0 + 0.6; y < gs - 0.3; y += 1.25) for (int e = -1; e <= 1; e += 2) relief(mb, w, c + e * (gr + gR) / 2, y, 0.42, 0.48, U_TC, 0.05);
    block(mb, w, c - 0.6, c + 0.6, U_SH - 1.6, U_SH, 0, 0.35, scale(U_TC, 1.04));
    // the band over the marquee, the sill, the cornice along the shoulders
    block(mb, w, tw, L - tw, g0 - 0.45, g0, 0, 0.3, scale(U_TC, 1.03));
    rect(mb, w, tw, L - tw, UM1 + 0.1, g0 - 0.45, 0.03, U_TCD);
    {
        const P2 path[2] = {{UB, UN + tw}, {UB, ULS - tw}};
        const double py[6] = {U_SH - 0.6, U_SH - 0.6, U_SH - 0.35, U_SH - 0.1, U_SH, U_SH}, pd[6] = {0, 0.1, 0.2, 0.45, 0.45, 0};
        moulding(mb, path, 2, py, pd, 6, U_TC);
    }
    // the crest over the middle: a wall of terra cotta curving up to the top, pierced by a tall arch (the belfry), its lattice,
    // pinnacles at its shoulders and a finial; behind, its plain back
    {
        const int NP = 9;
        const double X[NP] = {0.0, 0.8, 1.4, 2.2, 3.0, 3.8, 4.6, 5.4, 6.0}, Y[NP] = {U_TOP, U_TOP - 0.2, U_TOP - 0.8, U_TOP - 1.4, U_TOP - 1.6, U_TOP - 2.4, U_TOP - 3.4, U_TOP - 4.4, U_SH};
        auto top = [&](double x) { x = m_abs(x); for (int i = 0; i + 1 < NP; i++) if (x <= X[i + 1]) return Y[i] + (Y[i + 1] - Y[i]) * (x - X[i]) / (X[i + 1] - X[i]); return U_SH; };
        const double osc = c, orr = 1.0, oy0 = U_SH + 1.0, oys = U_SH + 3.0;
        const int ns = 30;
        for (int k = 0; k < ns; k++) {
            const double xa = -6.0 + 12.0 * k / ns, xb = -6.0 + 12.0 * (k + 1) / ns, sa = c + xa, sb2 = c + xb, ta = top(xa), tb = top(xb);
            const double xm = (sa + sb2) / 2; const bool open = xm > osc - orr && xm < osc + orr;
            auto head = [&](double s0) { const double dx = m_clamp(s0 - osc, -orr, orr); return oys + m_sqrt(m_max(0.0, orr * orr - dx * dx)); };
            for (int side = 0; side < 2; side++) {
                const double d = side ? -1.0 : 0.0; const V3 want = side ? w.n * -1.0 : w.n; const Col col = side ? scale(U_TC, 0.84) : U_TC;
                if (!open) face(mb, w.W(sa, U_SH, d), w.W(sb2, U_SH, d), w.W(sb2, tb, d), w.W(sa, ta, d), col, want);
                else { face(mb, w.W(sa, U_SH, d), w.W(sb2, U_SH, d), w.W(sb2, oy0, d), w.W(sa, oy0, d), col, want); face(mb, w.W(sa, head(sa), d), w.W(sb2, head(sb2), d), w.W(sb2, tb, d), w.W(sa, ta, d), col, want); }
            }
            face(mb, w.W(sa, ta, 0), w.W(sb2, tb, 0), w.W(sb2, tb, -1.0), w.W(sa, ta, -1.0), scale(U_TC, 1.05), UP + w.t * (ta - tb));
            if (open) { face(mb, w.W(sa, oy0, 0), w.W(sb2, oy0, 0), w.W(sb2, oy0, -1.0), w.W(sa, oy0, -1.0), scale(U_TC, 0.95), UP); face(mb, w.W(sa, head(sa), 0), w.W(sb2, head(sb2), 0), w.W(sb2, head(sb2), -1.0), w.W(sa, head(sa), -1.0), scale(U_TC, 0.6), UP * -1.0); }
        }
        for (int e = -1; e <= 1; e += 2) { const double x = osc + e * orr; face(mb, w.W(x, oy0, 0), w.W(x, oys, 0), w.W(x, oys, -1.0), w.W(x, oy0, -1.0), scale(U_TC, 0.75), w.t * -(double)e); }
        arch_band(mb, w, osc, oys, orr, orr + 0.25, 0.1, scale(U_TC, 1.04), 8);
        Hole op{osc - orr - 0.3, osc + orr + 0.3, oy0 - 0.3, oys + orr + 0.4};
        diaper(mb, w, c - 2.8, c + 2.8, U_SH + 0.15, U_TOP - 1.7, &op, 1, c, 0.4, 0.62, 0.035, 0.03, U_TCD);      // (within the crest's outline)
        for (int e = -1; e <= 1; e += 2) { pinnacle(mb, w.W(c + e * 5.4, U_SH, -0.3), 0.2, 2.2, U_TC); pinnacle(mb, w.W(c + e * 3.0, top(3.0), -0.5), 0.17, 1.4, U_TC); }
        finial(mb, w.W(c, U_TOP - 0.1, -0.5), 0.3, 1.0, U_TC);
    }
    // the granite base; panels of ornament on the middle's wall either side of the great window
    rect(mb, w, tw, hs[0].s0, FY, 0.6, 0.06, U_GRANITE); rect(mb, w, hs[1].s1, L - tw, FY, 0.6, 0.06, U_GRANITE);
    rect(mb, w, hs[0].s1, hs[1].s0, FY, 0.6, 0.06, U_GRANITE);
}
// the marquee of 1925, still there in 1951 (the photograph of October 1951 under it): boards on its face and its slanting ends,
// bulbs all round, and over its middle a crest with a word in lights under a round medallion (the house's name; here THEATRE)
void u_marquee(MeshBuilder& mb) {
    const Wall w = wall(UB, UN, UB, ULS); const double L = w.len;
    const Marquee m = marquee(mb, w, 0.3, 3.4, L - 3.4, L - 0.3, UM_OUT, UM0, UM1, K(0.80, 0.76, 0.66), K(0.88, 0.86, 0.80));
    const double fl = m.front.len, y0 = UM0, y1 = UM1;
    rect(mb, m.front, 0.3, fl - 0.3, y0 + 0.4, y1 - 0.35, 0.02, BOARD);
    rect(mb, m.end0, 0.3, m.end0.len - 0.3, y0 + 0.4, y1 - 0.35, 0.02, BOARD); rect(mb, m.end1, 0.3, m.end1.len - 0.3, y0 + 0.4, y1 - 0.35, 0.02, BOARD);
    // the crest: a frame over the middle of the face with THEATRE in lights (the house's name stood there), a medallion on it
    const Wall cr = wall_on(w, L / 2 - 3.4, UM_OUT - 0.35, L / 2 + 3.4, UM_OUT - 0.35);
    const double X[] = {0.0, 0.0, 0.25, 0.6, 1.0}, Y[] = {0.0, 1.2, 1.45, 1.55, 1.7};
    double s_[16], y_[16]; int k = 0; const double cl = cr.len;
    s_[k] = cl / 2; y_[k] = y1; k++;
    for (int i = 0; i < 5; i++) { s_[k] = X[i] * cl / 2; y_[k] = y1 + Y[i]; k++; }
    for (int i = 4; i >= 0; i--) { s_[k] = cl - X[i] * cl / 2; y_[k] = y1 + Y[i]; k++; }
    fan(mb, cr, s_, y_, k, 0, K(0.42, 0.14, 0.11));
    if (!CLOSE) return;
    fan(mb, Wall{cr.o + cr.t * cl + cr.n * -0.2, cr.t * -1.0, cr.n * -1.0, cl}, s_, y_, k, 0, K(0.42, 0.14, 0.11));      // (its back)
    letters(mb, cr, cl / 2, y1 + 0.72, "THEATRE", 0.82, 0.14, 1.5, BULB, 0.04);      // (the house's name is not lettered on any of its signs: docs/DATA.md, "Names and emblems still in use taken off")
    bulbs(mb, cr, 0.25, y1 + 0.15, cl - 0.25, y1 + 0.15, 0.4, 0.05, 0.03, BULB);
    for (int i = 0; i < 12; i++) {
        const double a0 = 2 * PI * i / 12, a1 = 2 * PI * (i + 1) / 12, r = 0.55, cy = y1 + 2.0;
        tri(mb, cr.W(cl / 2, cy, 0.02), cr.W(cl / 2 + r * m_cos(a0), cy + r * m_sin(a0), 0.02), cr.W(cl / 2 + r * m_cos(a1), cy + r * m_sin(a1), 0.02), K(0.70, 0.58, 0.32), cr.n);
    }
    letters(mb, m.front, fl / 2, y1 - 0.95, "BALABAN AND KATZ THEATRE", 0.48, 0.08, 1.4, INK, 0.035);
    letters(mb, m.front, fl / 2, y0 + 1.15, "TWO BIG FEATURES", 0.48, 0.08, 1.4, INK, 0.035);
    for (int e = 0; e < 2; e++) {
        const Wall& f = e ? m.end1 : m.end0;
        letters(mb, f, f.len / 2, y1 - 0.95, "AN ACRE", 0.48, 0.08, 1.4, INK, 0.035);
        letters(mb, f, f.len / 2, y0 + 1.15, "OF SEATS", 0.48, 0.08, 1.4, INK, 0.035);
    }
    for (int e = 0; e < 2; e++) { const double s = e ? L - 3.0 : 3.0; strut(mb, w.W(s, y1 - 0.1, UM_OUT - 0.5), w.W(s, y1 + 3.6, 0.4), 0.04, IRON); }
}
// Cut-out letters lit by bulbs, one under another on a steel frame at the front's north corner (never a blade sign:
// historictheatres.org; the photographs of 1925, 1942 and 1957), reading from the north and from the south; the frame braced
// back over the tower to the roof. They spelled the house's name; THEATRE stands here in its place.
void u_vsign(MeshBuilder& mb) {
    const double vc = UN + 0.9, u0 = UB + 0.45, u1 = UB + 3.25, ybot = 10.4, ytop = 33.2;
    if (!CLOSE) { box(mb, u0, u1, vc - 0.15, vc + 0.15, 12.0, 32.4, LIT_SIGN, LIT_SIGN); return; }
    for (int i = 0; i < 2; i++) { const double u = i ? u1 : u0; box(mb, u - 0.08, u + 0.08, vc - 0.08, vc + 0.08, ybot, ytop, U_STEEL, U_STEEL); }
    for (double y = ybot + 0.6; y < ytop; y += 2.2) box(mb, u0, u1, vc - 0.05, vc + 0.05, y, y + 0.1, U_STEEL, U_STEEL);
    box(mb, UB + 0.35, u0, vc - 0.1, vc + 0.1, ybot + 0.4, ybot + 0.6, U_STEEL, U_STEEL);
    const char* name[7] = {"T", "H", "E", "A", "T", "R", "E"};
    for (int i = 0; i < 7; i++) {
        const double y = ytop - 2.0 - i * 2.86;                                                             // (seven letters in the height the six had)
        for (int e = 0; e < 2; e++) {
            const Wall f = e ? wall(u1, vc + 0.08, u0, vc + 0.08) : wall(u0, vc - 0.08, u1, vc - 0.08);      // the south face, the north
            sign_letters(mb, f, f.len / 2, y, name[i], 2.45, 0.40, 1.5, BULB, 0.03);
        }
    }
    strut(mb, P(u1, vc, ytop), P(UB - 5.0, vc, U_GL), 0.1, U_STEEL);
    strut(mb, P(u0, vc, ytop), P(UB - 2.5, vc, U_GL), 0.08, U_STEEL);
    strut(mb, P(u1, vc, ytop - 6.0), P(UB - 5.0, vc, U_GL), 0.07, U_STEEL);
}
// the sign on the Grande Lobby's roof, facing south (the photographs of 1925 and 1942; its frame stood empty by 1958): big letters
// lit by bulbs on a steel frame, braced back across the roof. It read the house's name over THEATRE; here THEATRE alone, along
// the top of the frame where the name stood
void u_roofsign(MeshBuilder& mb) {
    const double v = ULS - 1.5, ua = 15.0, ub = 41.0, y0 = U_GL - 0.5, y1 = 32.6;
    if (!CLOSE) {
        const Wall f = wall(ub, v + 0.2, ua, v + 0.2);
        rect(mb, f, 1.6, f.len - 1.6, 28.4, 32.2, 0, LIT_SIGN);                                             // (the one line of letters)
        return;
    }
    const int np = 10;
    for (int i = 0; i <= np; i++) {
        const double u = ua + (ub - ua) * i / np;
        box(mb, u - 0.07, u + 0.07, v - 0.07, v + 0.07, y0, y1, U_STEEL, U_STEEL);
        strut(mb, P(u, v, y1 - 0.3), P(u, v - 5.5, y0), 0.05, U_STEEL);
    }
    for (int k = 0; k < 4; k++) { const double y = y0 + 1.2 + k * (y1 - y0 - 1.4) / 3; box(mb, ua, ub, v - 0.05, v + 0.05, y, y + 0.1, U_STEEL, U_STEEL); }
    const Wall f = wall(ub, v + 0.15, ua, v + 0.15);                // the letters' face: south
    sign_letters(mb, f, f.len / 2, 30.3, "THEATRE", 3.7, 0.5, 1.5, BULB, 0.04);
}
// a wall of the auditorium or the stage on Lawrence or Magnolia: a smooth rusticated base of terra cotta (11 ft), a band of it set
// with bulbs, buff brick in a diaper over that, a band of terra cotta and the cornice (NR); `hs` the openings in it
void u_side(MeshBuilder& mb, const Wall& w, double s0, double s1, double top, const Hole* hs, int nh, bool lamps, int seed) {
    Hole lo[16], up[24]; int nl = 0, nu = 0;
    for (int i = 0; i < nh; i++) { if (hs[i].y0 < U_RUST && nl < 16) lo[nl++] = hs[i]; else if (nu < 24) up[nu++] = hs[i]; }
    holed(mb, w, s0, s1, FY, U_RUST, lo, nl, U_TC);
    holed(mb, w, s0, s1, U_RUST + 0.5, top - 1.6, up, nu, U_BUFF);
    rect(mb, w, s0, s1, top - 1.6, top - 1.0, 0, U_BUFF);
    for (int i = 0; i < nl; i++) window(mb, w, lo[i], 0.25, 2, 1, K(0.32, 0.24, 0.17), U_TC, IRON, 0.06);
    for (int i = 0; i < nu; i++) window(mb, w, up[i], 0.2, 1, 2, pane(GLASS, 0.35, 1.0, hash2(seed, i)), U_BUFF, K(0.6, 0.58, 0.52), 0.04);
    block(mb, w, s0, s1, U_RUST, U_RUST + 0.5, 0, 0.14, U_TC);
    block(mb, w, s0, s1, top - 1.0, top, 0, 0.3, scale(U_TC, 1.03));
    if (!CLOSE) return;
    if (lamps) bulbs(mb, w, s0 + 0.4, U_RUST + 0.25, s1 - 0.4, U_RUST + 0.25, 0.9, 0.07, 0.15, BULB);
    for (double y = 0.65; y < U_RUST - 0.2; y += 0.68) rect(mb, w, s0, s1, y - 0.03, y + 0.03, 0.01, U_TCD);     // the rustication's joints
    diaper(mb, w, s0 + 0.3, s1 - 0.3, U_RUST + 0.7, top - 1.8, up, nu, s0, 0.9, 1.45, 0.07, 0.02, U_DIAP);
    block(mb, w, s0, s1, 15.0, 15.4, 0, 0.12, U_TC);
    block(mb, w, s0, s1, top - 1.6, top - 1.45, 0, 0.1, U_TC);
}
// the Lawrence Avenue exit lobby's front, 67 ft (NR): terra cotta, five pairs of doors under its own small marquee, and over it the
// two floors of the radio studio's windows in a terra-cotta arch
void u_lawrence(MeshBuilder& mb) {
    const Wall w = wall(UE, US, UST, US); const double L = w.len, c = L / 2, r = 3.6, ys = 13.4, y0 = 6.6;
    Hole hs[2] = {{0.5, L - 0.5, 0, 3.2}, {c - r, c + r, y0, ys + r}};
    holed(mb, w, 0, L, FY, U_LW - 0.8, hs, 2, U_TC);
    window(mb, w, hs[0], 0.6, 10, 1, pane(K(0.22, 0.18, 0.13), 0.0, 0.05, 0.5), U_TC, BRONZE, 0.06);
    const double tr[2] = {9.7, 10.1};
    arched(mb, w, c, r, y0, ys, 0.3, pane(K(0.2, 0.17, 0.13), 0.05, 0.3, 0.4), U_TC, K(0.8, 0.78, 0.7), 4, tr, 2, 12);
    arch_spandrels(mb, w, c, r, ys, c - r, c + r, ys + r, 0, U_TC, 12);
    const Marquee m = marquee(mb, w, 0.7, 1.5, L - 1.5, L - 0.7, 2.6, 3.6, 5.3, K(0.80, 0.76, 0.66), K(0.88, 0.86, 0.80));
    rect(mb, m.front, 0.25, m.front.len - 0.25, 3.9, 5.0, 0.02, BOARD);
    if (!CLOSE) return;
    letters(mb, m.front, m.front.len / 2, 4.45, "THEATRE", 0.7, 0.12, 1.5, INK, 0.035);
    rect(mb, w, c - r, c + r, 9.7, 10.1, -0.25, U_TC);                 // the floor between the studio's two storeys
    arch_band(mb, w, c, ys, r, r + 0.55, 0.12, scale(U_TC, 1.03), 12);
    for (int e = -1; e <= 1; e += 2) block(mb, w, c + e * (r + 0.27) - 0.27, c + e * (r + 0.27) + 0.27, y0, ys, 0, 0.12, scale(U_TC, 1.03));
    block(mb, w, 0, L, U_LW - 0.8, U_LW, 0, 0.35, scale(U_TC, 1.04));
    relief(mb, w, c, ys + r + 0.5, 0.6, 0.5, U_TC, 0.1);
    for (int e = 0; e < 2; e++) finial(mb, w.W(e ? L - 0.4 : 0.4, U_LW, -0.2), 0.2, 1.0, U_TC);
}
// the auditorium, the stage and the lobby wings: their walls, the stair towers, the roofs
void u_body(MeshBuilder& mb) {
    // Lawrence: the stage's back wall, 140.5 ft by 97 ft (NR), its loading doors and the studio's door; the exit lobby's front
    {
        const Wall w = wall(UST, US, UW, US);
        const Hole hs[2] = {{7.5, 12.5, 0, 3.3}, {1.0, 2.2, 0, 2.6}};
        u_side(mb, w, 0, w.len, U_STAGE, hs, 2, true, 1);
        u_lawrence(mb);
    }
    // Magnolia: the stage's wall with the dressing rooms' windows, then the auditorium's, its exits and fire escapes
    {
        const Wall w = wall(UW, US, UW, UN);                             // faces west; s from Lawrence northward
        const double sx = US - USTN;                                     // where the stage ends
        Hole hs[32]; int nh = 0;
        const double row[5] = {5.0, 9.4, 16.2, 20.4, 24.2};             // the dressing rooms' five floors (NR), clear of the band at 15 m
        for (int k = 0; k < 5; k++) for (int i = 0; i < 3; i++) hs[nh++] = Hole{3.0 + i * 4.2, 4.0 + i * 4.2, row[k], row[k] + 1.6};
        const double ex[4] = {22.0, 32.0, 42.0, 52.0};
        for (int i = 0; i < 4; i++) hs[nh++] = Hole{ex[i] - 1.2, ex[i] + 1.2, 0, 2.8};
        hs[nh++] = Hole{29.2, 30.8, 10.5, 12.8}; hs[nh++] = Hole{44.2, 45.8, 16.5, 18.8};
        u_side(mb, w, 0, sx, U_STAGE, hs, 15, false, 2);
        u_side(mb, w, sx, w.len, U_AUD, hs + 15, nh - 15, false, 3);
        if (CLOSE) {
            fire_escape(mb, w, 30.0, 10.5, 3, IRON); fire_escape(mb, w, 45.0, 16.5, 5, IRON);
            block(mb, w, 50.0, 54.0, 2.9, 3.1, 0, 1.6, IRON);            // the cast-iron canopy over the Grand Foyer's exits (NR)
        }
    }
    // the north faces, common brick (NR): the auditorium's with the stair towers, the Grande Lobby block's over 4818-22 N. Broadway
    {
        const Wall n = wall(UW, UN, UST, UN);
        Hole hs[8]; int nh = 0;
        for (int i = 0; i < 4; i++) hs[nh++] = Hole{30.0 + i * 3.2, 31.0 + i * 3.2, 13.0, 14.6};
        for (int i = 0; i < 2; i++) hs[nh++] = Hole{4.0 + i * 3.5, 5.0 + i * 3.5, 12.0, 13.6};
        holed(mb, n, 0, n.len, FY, U_AUD, hs, nh, U_COMMON);
        for (int i = 0; i < nh; i++) window(mb, n, hs[i], 0.15, 1, 2, pane(GLASS, 0.4, 0.8, hash2(21, i)), U_COMMON, K(0.6, 0.58, 0.52), 0.04);
        if (CLOSE) block(mb, n, 0, n.len, U_AUD - 0.35, U_AUD, -0.3, 0.1, scale(U_COMMON, 1.1));
        const Wall n2 = wall(UST, UN, UE, UN);
        rect(mb, n2, 0, n2.len, FY, U_LW, 0, U_COMMON);
        const Wall n3 = wall(UE, UN, UB - 1.3, UN);
        rect(mb, n3, 0, n3.len, FY, U_GL, 0, U_COMMON);
        if (CLOSE) block(mb, n3, 0, n3.len, U_GL - 0.35, U_GL, -0.3, 0.1, scale(U_COMMON, 1.1));
        const double st[2][2] = {{-26.1, -15.5}, {-10.3, -6.5}};
        for (int i = 0; i < 2; i++) {
            box(mb, st[i][0], st[i][1], UNB, UN, FY, 10.0, U_COMMON, TAR);
            if (CLOSE) { const Wall f = wall(st[i][0], UNB, st[i][1], UNB); for (int k = 0; k < 2; k++) { const Hole h{f.len / 2 - 0.5, f.len / 2 + 0.5, 3.0 + k * 3.6, 4.6 + k * 3.6}; window(mb, f, h, 0.12, 1, 2, pane(GLASS, 0.5, 0.6, hash2(i, k)), U_COMMON, K(0.6, 0.58, 0.52), 0.04); } }
        }
    }
    // the Grande Lobby block's south side over the shops on Broadway (the photographs of 1925): a lattice of cream terra cotta
    // above them, plain brick behind them
    {
        const Wall w = wall(UB - 1.3, ULS, UE, ULS);                     // faces south; s from Broadway westward
        rect(mb, w, 0, w.len, FY, 9.4, 0, U_COMMON);
        rect(mb, w, 0, w.len, 9.4, U_GL - 0.9, 0, U_TC);
        block(mb, w, 0, w.len, U_GL - 0.9, U_GL, 0, 0.3, scale(U_TC, 1.03));
        if (CLOSE) { diaper(mb, w, 0.3, w.len - 0.3, 9.7, U_GL - 1.1, nullptr, 0, 0, 0.45, 0.72, 0.04, 0.02, U_TCD); block(mb, w, 0, w.len, 9.4, 9.7, 0, 0.12, scale(U_TC, 1.03)); }
    }
    // the exit lobby wing's east wall over the shops at Broadway and Lawrence, its north end; the Grande Lobby's west wall over it
    {
        const Wall e = wall(UE, ULS, UE, US);
        rect(mb, e, 0, e.len, FY, U_LW, 0, U_BUFF);
        if (CLOSE) block(mb, e, 0, e.len, U_LW - 0.35, U_LW, -0.3, 0.1, scale(U_TC, 1.0));
        const Wall g = wall(UE, ULS, UE, UN);
        rect(mb, g, 0, g.len, U_LW - 0.5, U_GL, 0, U_BUFF);
        // the auditorium's and the stage's east walls over the wing's roof; the stage's north wall over the auditorium's roof
        const Wall a = wall(UST, UN, UST, US);
        rect(mb, a, 0, USTN - UN, U_LW - 0.5, U_AUD, 0, U_BUFF);
        rect(mb, a, USTN - UN, a.len, U_LW - 0.5, U_STAGE, 0, U_BUFF);
        const Wall sn = wall(UW, USTN, UST, USTN);
        rect(mb, sn, 0, sn.len, U_AUD - 0.6, U_STAGE, 0, scale(U_BUFF, 0.95));
        if (CLOSE) { block(mb, sn, 0, sn.len, U_STAGE - 0.35, U_STAGE, -0.3, 0.1, scale(U_TC, 1.0)); block(mb, a, 0, a.len, U_AUD - 0.35, U_AUD, -0.3, 0.1, scale(U_TC, 1.0)); }
    }
    // the roofs: the auditorium's, the stage's, the wing's, the Grande Lobby's; ventilators and a skylight
    face(mb, P(UW + 0.4, UN + 0.4, U_AUD - 0.6), P(UST - 0.3, UN + 0.4, U_AUD - 0.6), P(UST - 0.3, USTN, U_AUD - 0.6), P(UW + 0.4, USTN, U_AUD - 0.6), TAR, UP);
    face(mb, P(UW + 0.4, USTN, U_STAGE - 0.6), P(UST - 0.3, USTN, U_STAGE - 0.6), P(UST - 0.3, US - 0.4, U_STAGE - 0.6), P(UW + 0.4, US - 0.4, U_STAGE - 0.6), TAR, UP);
    face(mb, P(UST, UN + 0.4, U_LW - 0.5), P(UE - 0.3, UN + 0.4, U_LW - 0.5), P(UE - 0.3, US - 0.4, U_LW - 0.5), P(UST, US - 0.4, U_LW - 0.5), TAR, UP);
    face(mb, P(UE, UN + 0.4, U_GL - 0.5), P(UB - 1.3, UN + 0.4, U_GL - 0.5), P(UB - 1.3, ULS - 0.4, U_GL - 0.5), P(UE, ULS - 0.4, U_GL - 0.5), TAR, UP);
    if (CLOSE) {
        for (int i = 0; i < 3; i++) { const double u = -36.0 + i * 14.0; box(mb, u - 1.0, u + 1.0, -6.0, -4.0, U_AUD - 0.6, U_AUD + 1.0, K(0.42, 0.42, 0.40), K(0.36, 0.36, 0.34)); }
        box(mb, -30.0, -12.0, 22.0, 28.0, U_STAGE - 0.6, U_STAGE + 0.9, K(0.50, 0.48, 0.44), K(0.30, 0.32, 0.34));      // the smoke vents over the stage
        box(mb, 20.0, 30.0, -20.0, -12.0, U_GL - 0.5, U_GL + 1.4, K(0.55, 0.55, 0.52), K(0.32, 0.35, 0.38));            // the Grande Lobby's skylight
    }
}

void uptown_theatre(MeshBuilder& mb) {
    if (!CLOSE) {
        box(mb, UW, UST, USTN, US, FY, U_STAGE, U_BUFF, TAR);
        box(mb, UW, UST, UN, USTN, FY, U_AUD, U_BUFF, TAR);
        box(mb, UST, UE, UN, US, FY, U_LW, U_BUFF, TAR);
        box(mb, UE, UB - 1.0, UN, ULS, FY, U_GL, U_TC, TAR);
        box(mb, -26.1, -15.5, UNB, UN, FY, 10.0, U_COMMON, TAR);
        box(mb, -10.3, -6.5, UNB, UN, FY, 10.0, U_COMMON, TAR);
        u_front(mb); u_marquee(mb); u_vsign(mb); u_roofsign(mb);
        return;
    }
    u_front(mb);
    u_marquee(mb);
    u_vsign(mb);
    u_roofsign(mb);
    u_body(mb);
}
}   // namespace

void theatres_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close;
    switch (m.kind) {
        case MODEL_GRANADA: granada(mb); break;
        case MODEL_UPTOWN_THEATRE: uptown_theatre(mb); break;
        default: break;
    }
}
