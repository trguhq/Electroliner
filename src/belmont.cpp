// The Victoria Theatre (the Vic, 1912) on Sheffield Avenue and the Belmont-Sheffield Trust and Savings Bank Building (1928) at
// Belmont and Sheffield, beside the North Side 'L''s Belmont station, as they stood in June 1950 (MODEL_VIC_THEATRE,
// MODEL_BELMONT_SHEFFIELD; "model" in their records in data/prominent.json).
//  - The Victoria Theatre, 3145 N. Sheffield Avenue (1912; John Eberson or J. E. O. Pridmore: the sources differ), the Vic from
//    1924 and an Essaness neighbourhood movie house again in 1950 (by one account; by another it was closed and let to the
//    Plasterers' Institute, docs/DATA.md): on Sheffield Avenue its front of cream terra cotta "of French
//    renaissance design", and its back, "which immediately abuts the 'L' station, ... got up in imitation of an ancient German
//    castle" (the Tribune, 1912, quoted on Cinema Treasures): the stage house's battlements, corner towers and two corbelled
//    false oriels, between them the stone frame of the board that spoke to the trains, THE VIC THEATRE on its frieze. From the
//    Sanborn map (its plan: the front block, the auditorium, the stage across the back), the drawing of the front, photographs of
//    1922, 1939 and 1957 from the platform, about 1960, 1968, 1977-78, a later one of the front with the old marquee (THSA) and
//    the 2000s (Cinema Treasures), the 1938-39 air photograph, and OpenStreetMap's outline (way 210326354).
//  - The Belmont-Sheffield Trust and Savings Bank Building, 1001 W. Belmont Avenue (1928, John A. Nyden): six storeys, limestone
//    on the first four and buff brick on the top two, the monumental arched entrance on Belmont between Ionic columns, Medusa
//    medallions on the fourth storey's piers, a shallow cornice over the third storey and a deeper one over the fourth, limestone
//    spandrels above, a brick parapet capped by acanthus ornament; U-shaped above the second storey round a light court (the
//    National Register nomination, 1983). The bank had closed in 1932-33; the Montfield Hotel filled the upper floors and shops
//    the street fronts. From the nomination, photographs of the 2000s and 2010s (Wikimedia Commons), the 1938-39 air photograph and
//    OpenStreetMap's outline (way 210326384).
// The heights the sources do not give are estimated from the photographs' proportions (docs/DATA.md says which, and what is
// assumed). Detail is geometry and vertex colour only. After dark the marquee's bulbs, the name over it and its board light at
// dusk, the lobby glows through the doors, the board to the 'L' lights under its lamps, the shops and the arch's lantern light,
// and the rooms one by one (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"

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
// A surface a lamp lights (a normal of length 2, gfx.h), from dusk: face() and tri() give a colour of this alpha the long normal
const u8 LITS_A = 6;
Col lits(Col c) { c.a = LITS_A; return c; }

// a flat face, its normal from its diagonals, turned to look along `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * (col.a == LITS_A ? 2.0 : 1.0);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * (col.a == LITS_A ? 2.0 : 1.0);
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
// a round shaft about the upright through `base`: radius r0 at y0 to r1 at y1, n sides, smooth shaded
void shaft(MeshBuilder& mb, V3 base, double r0, double r1, double y0, double y1, int n, Col c) {
    for (int k = 0; k < n; k++) {
        const double a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n;
        const V3 d0 = H(m_cos(a0), m_sin(a0)), d1 = H(m_cos(a1), m_sin(a1));
        u32 i = mb.vert(base + d0 * r0 + UP * y0, d0, c); mb.vert(base + d1 * r0 + UP * y0, d1, c);
        mb.vert(base + d1 * r1 + UP * y1, d1, c); mb.vert(base + d0 * r1 + UP * y1, d0, c);
        mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
    }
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
// the same wall's plane set out by d (a front standing forward of the one beside it)
Wall shifted(const Wall& w, double d) { return Wall{w.o + w.n * d, w.t, w.n, w.len}; }
// the plane between two points of a wall's plane (s, d): a sign's face, a canopy's end; it faces to the left of its way too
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
    if (!CLOSE || nh == 0) { rect(mb, w, s0, s1, y0, y1, d, col); return; }
    double ys[200]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 200) ys[m++] = y; };      // (rows of windows share their edges)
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
    if (c.a == LAMP_ALWAYS) c.a = 2;                                  // (never a lamp that burns by day)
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
// the reveals of a round-headed opening `in` deep (its jambs from y0 to the springing, the soffit of its head) and the fill
// behind it: a rectangle to the springing and the half disc over it, each of its own colour
void arch_reveal(MeshBuilder& mb, const Wall& w, double sc, double r, double y0, double ys, double in, Col wallc, Col low, Col head, int n = 12) {
    double s_[40], y_[40]; arch_pts(sc, r, ys, n, s_, y_);
    face(mb, w.W(sc - r, y0, -in), w.W(sc + r, y0, -in), w.W(sc + r, ys, -in), w.W(sc - r, ys, -in), low, w.n);
    for (int i = 0; i < n; i++) tri(mb, w.W(sc, ys, -in), w.W(s_[i], y_[i], -in), w.W(s_[i + 1], y_[i + 1], -in), head, w.n);
    if (!CLOSE) return;
    face(mb, w.W(sc - r, y0, 0), w.W(sc - r, ys, 0), w.W(sc - r, ys, -in), w.W(sc - r, y0, -in), scale(wallc, 0.76), w.t);
    face(mb, w.W(sc + r, y0, 0), w.W(sc + r, ys, 0), w.W(sc + r, ys, -in), w.W(sc + r, y0, -in), scale(wallc, 0.76), w.t * -1.0);
    for (int i = 0; i < n; i++) {
        const double am = PI * (1 - (i + 0.5) / n);
        face(mb, w.W(s_[i], y_[i], 0), w.W(s_[i + 1], y_[i + 1], 0), w.W(s_[i + 1], y_[i + 1], -in), w.W(s_[i], y_[i], -in), scale(wallc, 0.60 + 0.08 * m_sin(am)), w.t * -m_cos(am) + UP * -m_sin(am));
    }
}

// ---- runs along a plan ----
struct P2 { double u, v; };
// the outward normal of segment i of a path (plans run clockwise: out is to the left of the way along)
P2 seg_n(const P2* p, int i) { double du = p[i + 1].u - p[i].u, dv = p[i + 1].v - p[i].v, l = m_sqrt(du * du + dv * dv); return P2{dv / l, -du / l}; }
// point i of a path set out by d, mitred at the corners
P2 offset(const P2* p, int n, int i, double d) {
    P2 a = i > 0 ? seg_n(p, i - 1) : seg_n(p, 0), b = i < n - 1 ? seg_n(p, i) : seg_n(p, n - 2);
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
    if (!ends || !CLOSE) return;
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
// a round medallion in the wall's plane about (s, y): a raised ring and a boss (a mask, from the street), d out of the wall
void medallion(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d, Col c) {
    const int n = CLOSE ? 12 : 6;
    for (int i = 0; i < n; i++) {
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        face(mb, w.W(s + r * 0.78 * m_cos(a0), y + r * 0.78 * m_sin(a0), d + 0.06), w.W(s + r * 0.78 * m_cos(a1), y + r * 0.78 * m_sin(a1), d + 0.06),
             w.W(s + r * m_cos(a1), y + r * m_sin(a1), d + 0.06), w.W(s + r * m_cos(a0), y + r * m_sin(a0), d + 0.06), scale(c, 1.04), w.n);
        tri(mb, w.W(s, y, d + 0.03), w.W(s + r * 0.78 * m_cos(a0), y + r * 0.78 * m_sin(a0), d + 0.03), w.W(s + r * 0.78 * m_cos(a1), y + r * 0.78 * m_sin(a1), d + 0.03), scale(c, 0.82), w.n);
        if (CLOSE) face(mb, w.W(s + r * m_cos(a0), y + r * m_sin(a0), d), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d + 0.06),
                        w.W(s + r * m_cos(a0), y + r * m_sin(a0), d + 0.06), scale(c, 0.78), w.t * m_cos((a0 + a1) / 2) + UP * m_sin((a0 + a1) / 2));
    }
    if (CLOSE) block(mb, w, s - r * 0.34, s + r * 0.34, y - r * 0.42, y + r * 0.34, d + 0.03, d + 0.16, scale(c, 1.02), false);     // the mask
}
// a lozenge (a diamond) in the wall's plane about (s, y), hw and hh its half width and half height, d out of it
void lozenge(MeshBuilder& mb, const Wall& w, double s, double y, double hw, double hh, double d, Col c) {
    face(mb, w.W(s, y - hh, d), w.W(s + hw, y, d), w.W(s, y + hh, d), w.W(s - hw, y, d), c, w.n);
}
// a run of bulbs (squares) along a line of the wall's plane from (s0, y0) to (s1, y1), one every `step`
void bulbs(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double step, double r, double d, Col c) {
    if (!CLOSE) return;
    const double l = m_sqrt((s1 - s0) * (s1 - s0) + (y1 - y0) * (y1 - y0)); const int n = (int)(l / step);
    for (int i = 0; i <= n; i++) { const double f = n ? (double)i / n : 0.5, s = s0 + (s1 - s0) * f, y = y0 + (y1 - y0) * f; rect(mb, w, s - r, s + r, y - r, y + r, d, c); }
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

// ---- colours ----
const Col GLASS = K(0.10, 0.12, 0.14), BULB = rgb(0.98, 0.94, 0.80, 0.0), BOARD = rgb(0.92, 0.90, 0.84, 0.0), IRON = K(0.14, 0.14, 0.14),
          BRONZE = K(0.30, 0.25, 0.17), TAR = K(0.24, 0.23, 0.22), INK = K(0.09, 0.08, 0.08);
// a shop's window glass: lit from dusk, and many all night
Col shop_glass(double h) { double f = h * 7.31; f -= m_floor(f); return f < 0.34 ? pane(K(0.12, 0.12, 0.11), 1.0, 0, h) : pane(K(0.16, 0.15, 0.13), 0.02, 0.10, h); }
}   // namespace

// ============================================================================================================================
// The Vic
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap way 210326354, 38.2 by 26.6 m, on the street grid): the front on Sheffield Avenue (west), the back
// against the 'L' (east), 3.35 m from the centre of its west track; the alley along the south side, a passage 2.5 m wide on the
// north to the shops at the corner of Belmont. From the Sanborn map (Volume 9, sheet 65): the front block, three storeys (the
// lobby two storeys high and 20 ft deep, the Tribune 1912), the auditorium, and the stage across the whole width at the back,
// 10.6 m deep. (u east, v south; metres from the plan's centre)
const double VW = -19.1, VE = 19.1, VN = -13.3, VS = 13.3, VF = -13.1, VSG = 8.5;
// Heights [ESTIMATED]: the front's from its photographs scaled by its width: the ground storey's cornice 6.15 m, the capitals
// 13.5 m, the main cornice 14.85 m, the attic's coping 16.6 m; the auditorium's walls the same; the stage house's string course
// 20.4 m, its merlons 22.3 m, the corner towers 23.2 m (the photographs from the 'L')
const double V_G = 6.15, V_SILL = 6.8, V_CAP = 13.5, V_FR = 13.75, V_CO = 14.4, V_COR = 14.85, V_TOP = 16.6;
const double V_STR = 20.4, V_PAR = 21.4, V_MER = 22.3, V_TWR = 23.2, V_TW = 2.2, V_TO = 0.25;    // the towers: their width, how far they stand out
const Col V_TC = K(0.86, 0.82, 0.71), V_TCD = K(0.72, 0.68, 0.58), V_RED = K(0.55, 0.25, 0.18), V_BRICK = K(0.44, 0.29, 0.23),
          V_DARK = K(0.30, 0.21, 0.17), V_STONE = K(0.68, 0.66, 0.61), V_ROOF = K(0.58, 0.57, 0.53), V_GRAN = K(0.36, 0.35, 0.34),
          V_OAK = K(0.27, 0.19, 0.13), V_ORIEL = K(0.40, 0.25, 0.19), V_IRONH = K(0.33, 0.33, 0.32);
const Col V_LOBBY = pane(K(0.24, 0.19, 0.13), 0.0, 0.03, 0.55);      // the lobby behind the doors' glass: lit from dusk
// The front's rhythm, s from its south corner (it is symmetrical): the end pavilions, five bays between paired pilasters, the
// ground storey's five doorways (their spacing a little wider than the bays')
const double V_PAV = 2.6, V_BAY = 4.35, V_DOOR = 4.9, V_AR = 1.1, V_AS = 2.8;
double v_bay(int k) { return 13.3 + (k - 2) * V_BAY; }
double v_door(int k) { return 13.3 + (k - 2) * V_DOOR; }

// battlements along a stretch s0..s1 of a wall's top: the parapet from y0 to y1 and merlons over it to ym, about 1 m wide with
// gaps of about 0.8 m, the stretch beginning and ending with a merlon; the parapet's and the merlons' backs `th` in, and their tops
void battlement(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double ym, double th, Col c) {
    rect(mb, w, s0, s1, y0, y1, 0, c);
    if (CLOSE) {
        face(mb, w.W(s0, y0, -th), w.W(s1, y0, -th), w.W(s1, y1, -th), w.W(s0, y1, -th), scale(c, 0.85), w.n * -1.0);
        face(mb, w.W(s0, y1, 0), w.W(s1, y1, 0), w.W(s1, y1, -th), w.W(s0, y1, -th), scale(c, 1.05), UP);
    }
    const double mw = 1.0, gw = 0.8, len = s1 - s0;
    const int n = (int)m_max(1.0, m_floor((len + gw) / (mw + gw)));
    const double g = n > 1 ? (len - n * mw) / (n - 1) : 0;
    for (int i = 0; i < n; i++) {
        const double a = n > 1 ? s0 + i * (mw + g) : s0 + (len - mw) / 2, b = a + mw;
        block(mb, w, a, b, y1, ym, -th, 0, c, false);
        if (!CLOSE) continue;
        face(mb, w.W(a, y1, -th), w.W(b, y1, -th), w.W(b, ym, -th), w.W(a, ym, -th), scale(c, 0.85), w.n * -1.0);
        block(mb, w, a - 0.04, b + 0.04, ym, ym + 0.1, -th - 0.04, 0.05, scale(V_STONE, 0.95));      // its stone cap
    }
}
// a corbel table: small corbels of brick every `step` along s0..s1 under a band at y, standing out `d`
void corbels(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double d, Col c, double step = 0.55) {
    if (!CLOSE) { rect(mb, w, s0, s1, y - 0.42, y, d * 0.6, scale(c, 0.92)); return; }
    for (double s = s0 + step / 2; s < s1 - 0.1; s += step) { block(mb, w, s - 0.13, s + 0.13, y - 0.42, y - 0.18, 0, d * 0.5, scale(c, 0.95)); block(mb, w, s - 0.13, s + 0.13, y - 0.18, y, 0, d, c); }
}
// a narrow slit of a window (an arrow slit) in a wall's face, its reveals
void slit(MeshBuilder& mb, const Wall& w, double s, double y0, double y1, double d, Col wallc) {
    if (!CLOSE) { rect(mb, w, s - 0.1, s + 0.1, y0, y1, d + 0.03, K(0.07, 0.06, 0.06)); return; }
    const Hole h{s - 0.1, s + 0.1, y0, y1};
    face(mb, w.W(h.s0, y0, d - 0.25), w.W(h.s1, y0, d - 0.25), w.W(h.s1, y1, d - 0.25), w.W(h.s0, y1, d - 0.25), K(0.07, 0.06, 0.06), w.n);
    face(mb, w.W(h.s0, y0, d), w.W(h.s0, y1, d), w.W(h.s0, y1, d - 0.25), w.W(h.s0, y0, d - 0.25), scale(wallc, 0.7), w.t);
    face(mb, w.W(h.s1, y0, d), w.W(h.s1, y1, d), w.W(h.s1, y1, d - 0.25), w.W(h.s1, y0, d - 0.25), scale(wallc, 0.7), w.t * -1.0);
    block(mb, w, s - 0.22, s + 0.22, y0 - 0.12, y0, d, d + 0.06, V_STONE);
}
// a corner tower of the stage house: a square pier standing out of both faces at the corner (u0..u1 by v0..v1), from the ground
// past the battlements, a dark band at the string course, a corbelled course under its top and a merlon at each corner
void v_tower(MeshBuilder& mb, double u0, double u1, double v0, double v1) {
    box(mb, u0, u1, v0, v1, FY, V_TWR, V_BRICK, scale(TAR, 1.1));
    const double m = 0.7;
    for (int i = 0; i < 4; i++) {
        const double a = i % 2 ? u1 - m : u0, b = i / 2 ? v1 - m : v0;
        box(mb, a, a + m, b, b + m, V_TWR, V_TWR + 0.85, V_BRICK, scale(V_BRICK, 1.1));
    }
    box(mb, u0 - 0.05, u1 + 0.05, v0 - 0.05, v1 + 0.05, V_STR, V_STR + 0.3, V_DARK, V_DARK);
    box(mb, u0 - 0.1, u1 + 0.1, v0 - 0.1, v1 + 0.1, V_TWR - 0.55, V_TWR - 0.25, scale(V_BRICK, 1.08), scale(V_BRICK, 1.1));
    const Wall f[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};      // north, east, south, west
    if (!CLOSE) return;
    const V3 out = H((u0 + u1) / 2 - (VSG + VE) / 2, (v0 + v1) / 2);      // (from the stage house's middle)
    for (int k = 0; k < 4; k++) {
        if (dot(f[k].n, out) <= 0) continue;                         // only on its two outer faces
        const double ys[3] = {10.8, 14.6, 18.4};
        for (int j = 0; j < 3; j++) slit(mb, f[k], f[k].len / 2, ys[j], ys[j] + 1.1, 0, V_BRICK);
    }
}

// a pilaster of the front's giant order: rusticated cream terra cotta from the sill course to its capital (volutes and leaves)
void v_pilaster(MeshBuilder& mb, const Wall& w, double s, double hw) {
    if (!CLOSE) { rect(mb, w, s - hw, s + hw, V_SILL, V_CAP, 0.16, V_TC); return; }
    block(mb, w, s - hw, s + hw, V_SILL, V_CAP - 0.62, 0, 0.16, V_TC, false);
    for (double y = V_SILL + 0.6; y < V_CAP - 0.8; y += 0.6) rect(mb, w, s - hw, s + hw, y - 0.025, y + 0.025, 0.165, V_TCD);
    block(mb, w, s - hw - 0.08, s + hw + 0.08, V_CAP - 0.62, V_CAP - 0.52, 0, 0.21, scale(V_TC, 1.02));
    block(mb, w, s - hw - 0.03, s + hw + 0.03, V_CAP - 0.52, V_CAP - 0.13, 0, 0.25, scale(V_TC, 0.95), false);
    for (int e = -1; e <= 1; e += 2) block(mb, w, s + e * (hw + 0.05) - 0.11, s + e * (hw + 0.05) + 0.11, V_CAP - 0.42, V_CAP - 0.14, 0.18, 0.33, scale(V_TC, 1.05), false);
    rect(mb, w, s - hw * 0.5, s + hw * 0.5, V_CAP - 0.45, V_CAP - 0.2, 0.255, scale(V_TC, 1.07));
    for (int k = -1; k <= 1; k++) block(mb, w, s + k * hw * 0.62 - 0.09, s + k * hw * 0.62 + 0.09, V_CAP - 0.52, V_CAP - 0.36, 0.25, 0.31, scale(V_TC, 1.03), false);     // its leaves
    for (int k = -1; k <= 1; k += 2) block(mb, w, s + k * hw * 0.32 - 0.08, s + k * hw * 0.32 + 0.08, V_CAP - 0.38, V_CAP - 0.22, 0.25, 0.3, scale(V_TC, 0.99), false);
    block(mb, w, s - hw - 0.13, s + hw + 0.13, V_CAP - 0.13, V_CAP, 0, 0.3, scale(V_TC, 1.06));
}
// a round-headed doorway of the ground storey: oak doors with glazed panels under a fanlight, set back in the rusticated face;
// the voussoirs and a keystone round the head (the face's hole runs to the crown: the spandrels fill round the head)
void v_doorway(MeshBuilder& mb, const Wall& w, double sc, int k) {
    const double r = V_AR, ys = V_AS, in = 0.55;
    if (!CLOSE) {
        rect(mb, w, sc - r, sc + r, 0, ys, 0.04, V_OAK);
        double hs[7], hy[7]; arch_pts(sc, r, ys, 6, hs, hy);
        for (int i = 0; i < 6; i++) tri(mb, w.W(sc, ys, 0.04), w.W(hs[i], hy[i], 0.04), w.W(hs[i + 1], hy[i + 1], 0.04), V_LOBBY, w.n);
        return;
    }
    arch_spandrels(mb, w, sc, r, ys, sc - r, sc + r, ys + r, 0, V_TC, 10);
    arch_reveal(mb, w, sc, r, 0, ys, in, V_TC, V_OAK, V_LOBBY, 10);
    if (!CLOSE) return;
    const double d = -in + 0.02;
    for (int e = 0; e < 2; e++) {
        const double a = sc - r + 0.12 + e * (r - 0.06), b = a + r - 0.18;
        rect(mb, w, a + 0.1, b - 0.1, 0.95, ys - 0.35, d, pane(K(0.22, 0.17, 0.12), 0.0, 0.04, hash2(k, e)));
    }
    rect(mb, w, sc - 0.03, sc + 0.03, 0, ys, d + 0.01, scale(V_OAK, 0.8));
    rect(mb, w, sc - r, sc + r, ys - 0.12, ys, d + 0.01, BRONZE);
    for (int e = 0; e < 2; e++) { const double a = sc - r + 0.22 + e * (r - 0.06), b = a + r - 0.38; rect(mb, w, a, b, 0.25, 0.75, d + 0.005, scale(V_OAK, 0.82)); }
    for (int e = -1; e <= 1; e += 2) block(mb, w, sc + e * 0.5 - 0.03, sc + e * 0.5 + 0.03, 1.4, 1.75, d, d + 0.06, BRONZE);      // the pulls
    for (int i = 1; i < 4; i++) {
        const double a = PI * i / 4; const V3 p0 = w.W(sc, ys, d + 0.01), p1 = w.W(sc + r * m_cos(a), ys + r * m_sin(a), d + 0.01);
        const V3 sd = normalize(cross(p1 - p0, w.n)) * 0.03; face(mb, p0 - sd, p1 - sd, p1 + sd, p0 + sd, BRONZE, w.n);
    }
    for (int i = 0; i < 9; i++) {                                    // the voussoirs, every other one a little prouder
        const double a0 = PI * (1 - (i + 0.06) / 9.0), a1 = PI * (1 - (i + 0.94) / 9.0), r1 = r + (i % 2 ? 0.45 : 0.52), dd = i % 2 ? 0.06 : 0.09;
        if (i == 4) continue;                                        // (the keystone's place)
        const V3 p0 = w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), dd), p1 = w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), dd);
        const V3 q1 = w.W(sc + r1 * m_cos(a1), ys + r1 * m_sin(a1), dd), q0 = w.W(sc + r1 * m_cos(a0), ys + r1 * m_sin(a0), dd);
        face(mb, p0, p1, q1, q0, scale(V_TC, i % 2 ? 1.0 : 1.05), w.n);
        face(mb, q0, q1, q1 - w.n * dd, q0 - w.n * dd, scale(V_TC, 0.8), w.t * m_cos((a0 + a1) / 2) + UP * m_sin((a0 + a1) / 2));
    }
    block(mb, w, sc - 0.19, sc + 0.19, ys + r - 0.12, ys + r + 0.55, 0, 0.14, scale(V_TC, 1.05));
    block(mb, w, sc - 0.24, sc + 0.24, ys + r + 0.42, ys + r + 0.55, 0, 0.17, scale(V_TC, 1.08));
}

// The front on Sheffield Avenue, cream terra cotta "of French renaissance design" (the Tribune, 1912), as its drawing and the
// photographs show it: a rusticated ground storey with five round-headed doorways; over it, red brick between a giant order of
// paired pilasters, a window under a hood in each of the five bays and a term (a head on a narrow shaft) over it, the end
// pavilions quoined; the entablature, the cornice on dentils, the attic with its row of small windows (filled in since)
void v_front(MeshBuilder& mb) {
    const Wall w = wall(VW, VS, VW, VN);                             // it faces west; s from its south corner
    const double L = w.len;
    // ---- the ground storey ----
    Hole gh[8]; int ng = 0;
    for (int k = 0; k < 5; k++) gh[ng++] = Hole{v_door(k) - V_AR, v_door(k) + V_AR, 0, V_AS + V_AR};
    const Hole pc[2] = {{0.4, 1.75, 0.85, 3.15}, {L - 1.75, L - 0.4, 0.85, 3.15}};      // the poster cases at the ends
    gh[ng++] = pc[0]; gh[ng++] = pc[1];
    holed(mb, w, 0, L, 0.45, V_G - 0.5, gh, ng, V_TC);
    {
        double s = 0;                                                // the granite plinth, broken by the doorways
        for (int k = 0; k < 5; k++) { rect(mb, w, s, v_door(k) - V_AR, FY, 0.45, 0.06, V_GRAN); s = v_door(k) + V_AR; }
        rect(mb, w, s, L, FY, 0.45, 0.06, V_GRAN);
        if (CLOSE) face(mb, w.W(0, 0.45, 0), w.W(L, 0.45, 0), w.W(L, 0.45, 0.06), w.W(0, 0.45, 0.06), scale(V_GRAN, 1.2), UP);
    }
    for (int k = 0; k < 5; k++) v_doorway(mb, w, v_door(k), k);
    for (int i = 0; i < 2; i++) window(mb, w, pc[i], 0.12, 1, 1, rgb(0.60, 0.52, 0.40, 0.1), V_TC, BRONZE, 0.05);
    if (CLOSE) for (double y = 0.97; y < V_G - 0.6; y += 0.52) {      // the rustication's joints, broken by the openings
        double cut[8][2]; int nc = 0;
        for (int k = 0; k < 5; k++) {
            const double R = V_AR + 0.45, hw = y < V_AS ? V_AR : (y - V_AS < R ? m_sqrt(R * R - (y - V_AS) * (y - V_AS)) : -1);
            if (hw > 0) { cut[nc][0] = v_door(k) - hw - 0.04; cut[nc][1] = v_door(k) + hw + 0.04; nc++; }
        }
        for (int i = 0; i < 2; i++) if (y > pc[i].y0 - 0.05 && y < pc[i].y1 + 0.05) { cut[nc][0] = pc[i].s0 - 0.04; cut[nc][1] = pc[i].s1 + 0.04; nc++; }
        for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cut[j][0] < cut[j - 1][0]; j--) { double t0 = cut[j][0], t1 = cut[j][1]; cut[j][0] = cut[j - 1][0]; cut[j][1] = cut[j - 1][1]; cut[j - 1][0] = t0; cut[j - 1][1] = t1; }
        double x = 0;
        for (int i = 0; i <= nc; i++) {
            const double e = i < nc ? cut[i][0] : L;
            if (e - x > 0.1) {
                rect(mb, w, x, e, y - 0.03, y + 0.03, 0.008, V_TCD);
                const int row = (int)((y - 0.97) / 0.52 + 0.5);
                for (double j = 0.65 * (row % 2) + 0.3; j < L; j += 1.3) if (j > x + 0.2 && j < e - 0.2 && y + 0.49 < V_G - 0.55) rect(mb, w, j - 0.025, j + 0.025, y + 0.03, y + 0.49, 0.008, V_TCD);
            }
            if (i < nc) x = m_max(x, cut[i][1]);
        }
    }
    {
        const P2 path[4] = {{VW + 0.5, VS}, {VW, VS}, {VW, VN}, {VW + 0.5, VN}};      // the ground storey's cornice, round the corners
        const double py[6] = {V_G - 0.5, V_G - 0.5, V_G - 0.32, V_G - 0.12, V_G, V_G}, pd[6] = {0, 0.08, 0.14, 0.36, 0.36, 0};
        moulding(mb, path, 4, py, pd, 6, V_TC);
    }
    // ---- the upper storeys ----
    rect(mb, w, 0, L, V_G, V_SILL - 0.25, 0, V_RED);                 // a band of red brick set with cream lozenges, the sill course
    if (CLOSE) for (int k = 0; k < 11; k++) lozenge(mb, w, 1.3 + k * (L - 2.6) / 10, (V_G + V_SILL - 0.25) / 2, 0.22, 0.16, 0.02, V_TC);
    block(mb, w, 0, L, V_SILL - 0.25, V_SILL, 0, 0.12, scale(V_TC, 1.03));
    Hole uh[8]; int nu = 0;
    for (int k = 0; k < 5; k++) uh[nu++] = Hole{v_bay(k) - 0.75, v_bay(k) + 0.75, 6.95, 9.1};
    const double pv[2] = {1.45, L - 1.45};
    for (int i = 0; i < 2; i++) uh[nu++] = Hole{pv[i] - 0.55, pv[i] + 0.55, 7.05, 9.0};
    holed(mb, w, 0, L, V_SILL, V_CAP, uh, nu, V_RED);
    for (int k = 0; k < 5; k++) window(mb, w, uh[k], 0.22, 2, 2, pane(GLASS, 0.15, 0.9, hash2(17, k)), V_TC, K(0.80, 0.78, 0.72), 0.045);
    for (int i = 0; i < 2; i++) window(mb, w, uh[5 + i], 0.2, 2, 2, pane(GLASS, 0.3, 0.8, hash2(19, i)), V_RED, K(0.80, 0.78, 0.72), 0.045);
    v_pilaster(mb, w, V_PAV + 0.35, 0.35); v_pilaster(mb, w, L - V_PAV - 0.35, 0.35);
    for (int k = 0; k < 4; k++) { const double x = (v_bay(k) + v_bay(k + 1)) / 2; v_pilaster(mb, w, x - 0.5, 0.35); v_pilaster(mb, w, x + 0.5, 0.35); }
    if (!CLOSE) for (int k = 0; k < 5; k++) { rect(mb, w, v_bay(k) - 1.1, v_bay(k) + 1.1, 9.6, 9.9, 0.12, V_TC); rect(mb, w, v_bay(k) - 0.2, v_bay(k) + 0.2, 10.25, 13.1, 0.08, V_TC); }
    if (CLOSE) {
        for (int j = 0; ; j++) {                                     // the pavilions' quoins at the corners
            const double y = V_SILL + j * 0.6; if (y > V_CAP - 0.35) break;
            const double wq = j % 2 ? 0.45 : 0.8;
            block(mb, w, 0, wq, y + 0.03, y + 0.57, 0, 0.05, V_TC, false); block(mb, w, L - wq, L, y + 0.03, y + 0.57, 0, 0.05, V_TC, false);
        }
        for (int k = 0; k < 5; k++) {                                // each bay: the window's frame and hood, the term over it
            const double x = v_bay(k);
            block(mb, w, x - 0.92, x - 0.75, 6.95, 9.1, 0, 0.07, V_TC, false); block(mb, w, x + 0.75, x + 0.92, 6.95, 9.1, 0, 0.07, V_TC, false);
            block(mb, w, x - 1.0, x + 1.0, 6.82, 6.95, 0, 0.13, scale(V_TC, 1.04));
            rect(mb, w, x - 0.92, x + 0.92, 9.1, 9.58, 0.02, V_TC);
            for (int e = -1; e <= 1; e += 2) block(mb, w, x + e * 1.0 - 0.1, x + e * 1.0 + 0.1, 9.1, 9.65, 0, 0.27, scale(V_TC, 0.98));
            block(mb, w, x - 1.2, x + 1.2, 9.65, 9.92, 0, 0.38, scale(V_TC, 1.05));
            block(mb, w, x - 0.2, x + 0.2, 11.0, 12.3, 0, 0.1, V_TC, false);
            block(mb, w, x - 0.15, x + 0.15, 10.25, 11.0, 0, 0.1, V_TC, false); block(mb, w, x - 0.22, x + 0.22, 10.15, 10.27, 0, 0.13, scale(V_TC, 1.04));
            block(mb, w, x - 0.29, x + 0.29, 12.95, 13.18, 0.1, 0.3, scale(V_TC, 0.97));
            block(mb, w, x - 0.27, x + 0.27, 12.3, 13.12, 0, 0.26, scale(V_TC, 1.03));
            rect(mb, w, x - 0.15, x + 0.15, 12.42, 12.95, 0.265, V_TCD);
            block(mb, w, x - 0.07, x + 0.07, 12.55, 12.75, 0.265, 0.32, scale(V_TC, 1.06), false);
        }
        for (int i = 0; i < 2; i++) {                                // the pavilions' windows' frames, a roundel over each
            block(mb, w, pv[i] - 0.7, pv[i] + 0.7, 6.9, 7.05, 0, 0.1, V_TC);
            block(mb, w, pv[i] - 0.7, pv[i] + 0.7, 9.0, 9.3, 0, 0.12, V_TC);
            medallion(mb, w, pv[i], 11.6, 0.42, 0.02, V_TC);
        }
    }
    // the entablature: the architrave, the frieze (panels over the bays, roundels over the pavilions), the cornice on dentils
    block(mb, w, 0, L, V_CAP, V_FR, 0, 0.1, scale(V_TC, 1.02));
    rect(mb, w, 0, L, V_FR, V_CO, 0, V_TC);
    if (CLOSE) {
        for (int k = 0; k < 5; k++) {
            block(mb, w, v_bay(k) - 0.95, v_bay(k) + 0.95, V_FR + 0.1, V_CO - 0.1, 0, 0.04, scale(V_TC, 1.03), false); rect(mb, w, v_bay(k) - 0.8, v_bay(k) + 0.8, V_FR + 0.17, V_CO - 0.17, 0.045, V_TCD);
            for (int j = -2; j <= 2; j++) block(mb, w, v_bay(k) + j * 0.3 - 0.1, v_bay(k) + j * 0.3 + 0.1, (V_FR + V_CO) / 2 - (j % 2 ? 0.08 : 0.02), (V_FR + V_CO) / 2 + (j % 2 ? 0.04 : 0.1), 0.045, 0.1, scale(V_TC, 1.04), false);      // its garland
        }
        for (int i = 0; i < 2; i++) medallion(mb, w, pv[i], (V_FR + V_CO) / 2, 0.27, 0.0, V_TC);
        for (double x = 0.25; x < L - 0.1; x += 0.36) block(mb, w, x - 0.09, x + 0.09, V_CO, V_CO + 0.14, 0, 0.16, scale(V_TC, 0.94), true);     // the dentils
        for (double x = 0.45; x < L - 0.2; x += 0.72) block(mb, w, x - 0.08, x + 0.08, V_CO + 0.05, V_CO + 0.19, 0.16, 0.46, scale(V_TC, 1.0), true);     // the modillions
    }
    {
        const P2 path[4] = {{VW + 0.6, VS}, {VW, VS}, {VW, VN}, {VW + 0.6, VN}};
        const double py[7] = {V_CO, V_CO, V_CO + 0.16, V_CO + 0.2, V_COR - 0.08, V_COR, V_COR}, pd[7] = {0, 0.18, 0.18, 0.5, 0.52, 0.52, 0};
        moulding(mb, path, 4, py, pd, 7, scale(V_TC, 1.02));
    }
    // the attic: red brick, a small window to each half bay and to each pavilion, a cream band, the coping
    Hole ah[12]; int na = 0;
    for (int k = 0; k < 5; k++) for (int e = -1; e <= 1; e += 2) ah[na++] = Hole{v_bay(k) + e * 0.62 - 0.37, v_bay(k) + e * 0.62 + 0.37, 15.5, 16.2};
    for (int i = 0; i < 2; i++) ah[na++] = Hole{pv[i] - 0.37, pv[i] + 0.37, 15.5, 16.2};
    holed(mb, w, 0, L, V_COR, V_TOP - 0.15, ah, na, V_RED);
    for (int i = 0; i < na; i++) window(mb, w, ah[i], 0.15, 2, 1, pane(GLASS, 0.45, 0.9, hash2(23, i)), V_RED, K(0.70, 0.68, 0.62), 0.04);
    if (CLOSE) rect(mb, w, 0, L, 15.25, 15.4, 0.02, V_TC);
    block(mb, w, -0.05, L + 0.05, V_TOP - 0.15, V_TOP, -0.4, 0.08, scale(V_TC, 1.04));
    if (CLOSE) face(mb, w.W(0, V_TOP - 0.6, -0.4), w.W(L, V_TOP - 0.6, -0.4), w.W(L, V_TOP - 0.15, -0.4), w.W(0, V_TOP - 0.15, -0.4), scale(V_RED, 0.8), w.n * -1.0);
}

// The canopy of 1912 over the doors (the drawing of the front; still there in a photograph of the 1970s, its ornamental crest along
// its face): a flat roof on rods from the front, bulbs round its edge and in its soffit; and standing on it, as in the photograph of
// 1922 (VICTORIA then), the name in bulbs over a board for the programme [ASSUMED for 1950: THE VIC, and the board's words, those
// of the theatre's board to the 'L' in 1939]. Drawn with THEATRE where the name stood (the name is still in use).
void v_canopy(MeshBuilder& mb) {
    const Wall w = wall(VW, VS, VW, VN); const double L = w.len;
    const double a = 2.9, b = L - 2.9, out = 3.0, y0 = 4.65, y1 = 5.2;
    const Col body = K(0.80, 0.77, 0.68), soffit = K(0.86, 0.84, 0.78);
    const Wall f = wall_on(w, a, out, b, out), e0 = wall_on(w, a, 0, a, out), e1 = wall_on(w, b, out, b, 0);
    const Wall* fs[3] = {&e0, &f, &e1};
    for (int i = 0; i < 3; i++) rect(mb, *fs[i], 0, fs[i]->len, y0, y1, 0, body);
    face(mb, w.W(a, y1, 0), w.W(b, y1, 0), w.W(b, y1, out), w.W(a, y1, out), scale(body, 0.78), UP);
    face(mb, w.W(a, y0, 0), w.W(b, y0, 0), w.W(b, y0, out), w.W(a, y0, out), soffit, UP * -1.0);
    // the name and the board standing on it, over the middle doorway
    const Wall sg = shifted(w, 1.5); const double c = L / 2;
    rect(mb, sg, c - 2.6, c + 2.6, y1, y1 + 1.25, 0, BOARD);
    rect(mb, sg, c - 2.0, c + 2.0, y1 + 1.3, y1 + 2.35, 0, K(0.40, 0.10, 0.08));
    if (!CLOSE) return;
    face(mb, sg.W(c - 2.6, y1, -0.08), sg.W(c + 2.6, y1, -0.08), sg.W(c + 2.6, y1 + 1.25, -0.08), sg.W(c - 2.6, y1 + 1.25, -0.08), K(0.30, 0.29, 0.27), w.n * -1.0);
    face(mb, sg.W(c - 2.0, y1 + 1.3, -0.08), sg.W(c + 2.0, y1 + 1.3, -0.08), sg.W(c + 2.0, y1 + 2.35, -0.08), sg.W(c - 2.0, y1 + 2.35, -0.08), K(0.30, 0.29, 0.27), w.n * -1.0);
    block(mb, sg, c - 2.7, c + 2.7, y1 + 1.25, y1 + 1.32, -0.1, 0.04, BRONZE);
    block(mb, sg, c - 2.1, c + 2.1, y1 + 2.35, y1 + 2.43, -0.1, 0.04, BRONZE);
    for (int e = -1; e <= 1; e += 2) { block(mb, sg, c + e * 2.6 - 0.05, c + e * 2.6 + 0.05, y1, y1 + 1.3, -0.1, 0.04, BRONZE); block(mb, sg, c + e * 2.0 - 0.05, c + e * 2.0 + 0.05, y1 + 1.3, y1 + 2.4, -0.1, 0.04, BRONZE); }
    letters(mb, sg, c, y1 + 1.83, "THEATRE", 0.62, 0.115, 1.5, BULB, 0.03);      // (the house's own name is still in use and is not lettered: docs/DATA.md, "Names and emblems still in use taken off")
    bulbs(mb, sg, c - 1.85, y1 + 1.42, c + 1.85, y1 + 1.42, 0.3, 0.035, 0.03, BULB);
    bulbs(mb, sg, c - 1.85, y1 + 2.24, c + 1.85, y1 + 2.24, 0.3, 0.035, 0.03, BULB);
    letters(mb, sg, c, y1 + 0.86, "TWO FEATURES", 0.4, 0.07, 1.4, INK, 0.02);
    letters(mb, sg, c, y1 + 0.38, "MATINEE DAILY", 0.36, 0.065, 1.4, INK, 0.02);
    // the crest along the face: scrolled lozenges and balls (its ornament, from the photographs)
    for (double s = 0.35; s < f.len - 0.2; s += 0.7) {
        lozenge(mb, f, s, y1 + 0.3, 0.24, 0.3, -0.04, scale(body, 1.06));
        block(mb, f, s + 0.29, s + 0.41, y1, y1 + 0.18, -0.1, -0.02, scale(body, 0.95), false);
        for (int e = -1; e <= 1; e += 2) { const double ss[4] = {s + e * 0.35, s + e * 0.22, s + e * 0.3, s + e * 0.46}, yy[4] = {y1, y1 + 0.12, y1 + 0.27, y1 + 0.16}; for (int i = 1; i < 3; i++) tri(mb, f.W(ss[0], yy[0], -0.05), f.W(ss[i], yy[i], -0.05), f.W(ss[i + 1], yy[i + 1], -0.05), scale(body, 0.97), f.n); }
    }
    for (int e = 0; e < 2; e++) {                                    // a small lamp-domed post at each end of the face
        const double s = e ? f.len - 0.15 : 0.15;
        block(mb, f, s - 0.15, s + 0.15, y1, y1 + 0.45, -0.3, 0.0, scale(body, 0.95));
        const V3 tip = f.W(s, y1 + 0.7, -0.15);
        const V3 q[4] = {f.W(s - 0.1, y1 + 0.45, -0.25), f.W(s + 0.1, y1 + 0.45, -0.25), f.W(s + 0.1, y1 + 0.45, -0.05), f.W(s - 0.1, y1 + 0.45, -0.05)};
        for (int k = 0; k < 4; k++) tri(mb, q[k], q[(k + 1) % 4], tip, BULB, (q[k] + q[(k + 1) % 4]) * 0.5 - f.W(s, y1 + 0.45, -0.15));
    }
    for (double s = a + 0.15; s < b - 0.6; s += 1.5) face(mb, w.W(s + 0.12, y0 - 0.005, 0.25), w.W(s + 1.38, y0 - 0.005, 0.25), w.W(s + 1.38, y0 - 0.005, out - 0.25), w.W(s + 0.12, y0 - 0.005, out - 0.25), scale(soffit, 0.86), UP * -1.0);
    for (int i = 0; i < 3; i++) { block(mb, *fs[i], 0, fs[i]->len, y1 - 0.1, y1, 0, 0.06, scale(body, 1.05), false); block(mb, *fs[i], 0, fs[i]->len, y0, y0 + 0.08, 0, 0.05, scale(body, 0.92), false); }
    for (int k = 0; k < 8; k++) {                                    // globe lamps on short posts along its top
        const double s = 1.3 + k * (f.len - 2.6) / 7; const V3 b0 = f.W(s, 0, -0.35);
        shaft(mb, b0, 0.04, 0.04, y1, y1 + 0.55, 6, IRON);
        const double gr[5] = {0.02, 0.13, 0.17, 0.13, 0.02}, gy[5] = {y1 + 0.5, y1 + 0.56, y1 + 0.7, y1 + 0.84, y1 + 0.9};
        for (int j = 0; j + 1 < 5; j++) shaft(mb, b0, gr[j], gr[j + 1], gy[j], gy[j + 1], 8, BULB);
    }
    // bulbs round the edge and rows of them in the soffit
    for (int i = 0; i < 3; i++) bulbs(mb, *fs[i], 0.15, y0 + 0.12, fs[i]->len - 0.15, y0 + 0.12, 0.4, 0.05, 0.03, BULB);
    for (double dd = 0.5; dd < out - 0.3; dd += 0.6)
        for (double s = a + 0.4; s < b - 0.3; s += 0.6) {
            const V3 p = w.W(s, y0 - 0.02, dd);
            face(mb, p - w.t * 0.07 - w.n * 0.07, p + w.t * 0.07 - w.n * 0.07, p + w.t * 0.07 + w.n * 0.07, p - w.t * 0.07 + w.n * 0.07, BULB, UP * -1.0);
        }
    for (int k = 0; k < 4; k++) {
        const double s = (v_bay(k) + v_bay(k + 1)) / 2; const V3 a0 = w.W(s, y1 - 0.1, out - 0.3), a1 = w.W(s, 8.6, 0.1), m = (a0 + a1) * 0.5;
        strut(mb, a0, a1, 0.035, IRON); strut(mb, m - (a1 - a0) * 0.04, m + (a1 - a0) * 0.04, 0.07, IRON);
        block(mb, w, s - 0.14, s + 0.14, 8.45, 8.8, 0, 0.05, IRON);
    }
}

// One side wall (the south on the alley, the north on the passage): the front's terra cotta turning the corner, then common brick
// with piers along the auditorium, two exits at its foot under iron hoods and the balcony's exit to a fire escape, the front
// block's office windows; the stage house's side to its string course, the loading door on the alley; the battlements between
// its towers; on the north the old painted sign over the shops at the corner ("Photoplays" and "Organ", faint today)
void v_side(MeshBuilder& mb, bool south) {
    const Wall w = south ? wall(VE, VS, VW, VS) : wall(VW, VN, VE, VN);
    auto at = [&](double u) { return south ? VE - u : u - VW; };
    auto lo = [&](double a, double b) { return m_min(at(a), at(b)); };
    auto hi = [&](double a, double b) { return m_max(at(a), at(b)); };
    // the front block and the auditorium
    {
        Hole hs[12]; int nh = 0;
        const double ex[2] = {-9.0, 2.0}, bx = -6.6, fw[2] = {-17.4, -15.0};
        for (int i = 0; i < 2; i++) hs[nh++] = Hole{at(ex[i]) - 0.95, at(ex[i]) + 0.95, 0, 2.7};
        hs[nh++] = Hole{at(bx) - 0.6, at(bx) + 0.6, 7.3, 9.6};
        for (int i = 0; i < 2; i++) for (int r = 0; r < 2; r++) hs[nh++] = Hole{at(fw[i]) - 0.5, at(fw[i]) + 0.5, r ? 10.7 : 7.4, r ? 12.4 : 9.1};
        holed(mb, w, lo(VW + 0.45, VSG), hi(VW + 0.45, VSG), FY, V_TOP, hs, nh, V_BRICK);
        for (int i = 0; i < 3; i++) window(mb, w, hs[i], 0.15, 2, 1, V_OAK, V_BRICK, IRON, 0.05);
        for (int i = 3; i < nh; i++) window(mb, w, hs[i], 0.15, 1, 2, pane(GLASS, 0.3, 0.9, hash2(south ? 31 : 37, i)), V_BRICK, K(0.66, 0.64, 0.58), 0.04);
        if (CLOSE) {
            for (int i = 0; i < 2; i++) block(mb, w, hs[i].s0 - 0.35, hs[i].s1 + 0.35, 2.75, 2.88, 0, 0.9, IRON);
            fire_escape(mb, w, at(bx), 7.3, 2, IRON);
            block(mb, w, lo(VF, VSG), hi(VF, VSG), 6.95, 7.12, 0, 0.07, scale(V_BRICK, 1.12));      // a band at the balcony's floor
            for (int i = 0; i < 2; i++) block(mb, w, hs[i].s0 - 0.12, hs[i].s1 + 0.12, 2.7, 3.0, 0, 0.05, scale(V_BRICK, 1.12));      // the exits' heads
            for (int k = 0; k <= 5; k++) { const double s = at(VF + k * (VSG - VF) / 5); block(mb, w, s - 0.35, s + 0.35, 0.5, V_TOP - 0.45, 0, 0.18, scale(V_BRICK, 1.07), false); }
        }
        if (!CLOSE) {
            for (int k = 0; k <= 5; k++) { const double s = at(VF + k * (VSG - VF) / 5); rect(mb, w, s - 0.35, s + 0.35, 0.5, V_TOP - 0.45, 0.18, scale(V_BRICK, 1.07)); }
            rect(mb, w, at(-6.6) - 1.6, at(-6.6) + 1.6, 0.3, 7.4, 0.6, scale(IRON, 1.4));      // the fire escape
        }
        if (CLOSE) {
            for (int i = 3; i < nh; i++) {
                block(mb, w, hs[i].s0 - 0.08, hs[i].s1 + 0.08, hs[i].y0 - 0.12, hs[i].y0, 0, 0.08, V_STONE);
                const double cx = (hs[i].s0 + hs[i].s1) / 2; double ax[9], ay[9]; arch_pts(cx, 0.62, hs[i].y1 - 0.3, 8, ax, ay);
                for (int k = 0; k < 8; k++) face(mb, w.W(ax[k], m_max(ay[k], hs[i].y1), 0.03), w.W(ax[k + 1], m_max(ay[k + 1], hs[i].y1), 0.03), w.W(ax[k + 1], m_max(ay[k + 1], hs[i].y1) + 0.24, 0.03), w.W(ax[k], m_max(ay[k], hs[i].y1) + 0.24, 0.03), scale(V_BRICK, k % 2 ? 1.12 : 1.05), w.n);
            }
            face(mb, w.W(lo(VW + 0.45, VSG), V_TOP - 0.6, -0.4), w.W(hi(VW + 0.45, VSG), V_TOP - 0.6, -0.4), w.W(hi(VW + 0.45, VSG), V_TOP - 0.3, -0.4), w.W(lo(VW + 0.45, VSG), V_TOP - 0.3, -0.4), scale(V_BRICK, 0.8), w.n * -1.0);
        }
        block(mb, w, lo(VW + 0.45, VSG), hi(VW + 0.45, VSG), V_TOP - 0.3, V_TOP, -0.4, 0.08, V_STONE);
        corbels(mb, w, lo(VW + 0.45, VSG), hi(VW + 0.45, VSG), V_TOP - 0.3, 0.12, V_BRICK, 0.6);
        if (CLOSE) for (int i = 0; i < 3; i++) {
            const double s = at(i == 0 ? VF + 0.6 : i == 1 ? -2.4 : VSG - 0.6);
            block(mb, w, s - 0.07, s + 0.07, 0, V_TOP - 1.0, 0.1, 0.24, K(0.25, 0.25, 0.24), false);
            block(mb, w, s - 0.2, s + 0.2, V_TOP - 1.0, V_TOP - 0.55, 0.05, 0.32, K(0.25, 0.25, 0.24));
        }
        // the front's terra cotta returning round the corner, quoined
        const double q0 = lo(VW, VW + 0.45), q1 = hi(VW, VW + 0.45);
        rect(mb, w, q0, q1, FY, V_TOP, 0, V_TC);
        if (CLOSE) for (int j = 0; ; j++) {
            const double y = V_SILL + j * 0.6; if (y > V_CAP - 0.35) break;
            const double wq = j % 2 ? 0.3 : 0.65;
            if (south) block(mb, w, q1 - wq, q1, y + 0.03, y + 0.57, 0, 0.05, V_TC, false); else block(mb, w, q0, q0 + wq, y + 0.03, y + 0.57, 0, 0.05, V_TC, false);
        }
    }
    // the stage house's side, between its towers to the string course, the battlements over it
    {
        const double t0 = lo(VSG + V_TW, VE - V_TW), t1 = hi(VSG + V_TW, VE - V_TW);
        const Hole dh[1] = {{lo(11.2, 14.8), hi(11.2, 14.8), 0, 4.6}};      // the loading door on the alley
        holed(mb, w, t0, t1, FY, V_STR, dh, south ? 1 : 0, V_BRICK);
        if (south) {
            window(mb, w, dh[0], 0.3, 4, 2, K(0.25, 0.18, 0.13), V_BRICK, scale(V_OAK, 0.7), 0.07);
            if (CLOSE) block(mb, w, dh[0].s0 - 0.3, dh[0].s1 + 0.3, 4.6, 4.95, 0, 0.12, V_STONE);
        } else if (CLOSE) { const double s = at(13.8); block(mb, w, s - 0.35, s + 0.35, 0.5, V_STR, 0, 0.18, scale(V_BRICK, 1.07), false); }
        if (CLOSE) { const double s = at(16.4); block(mb, w, s - 0.3, s + 0.3, 0.5, V_STR, 0, 0.16, scale(V_BRICK, 1.07), false); }
        block(mb, w, t0, t1, V_STR, V_STR + 0.3, 0, 0.08, V_DARK);
        corbels(mb, w, t0, t1, V_STR, 0.14, V_BRICK);
        battlement(mb, w, t0, t1, V_STR + 0.3, V_PAR, V_MER, 0.45, V_BRICK);
        if (!south && CLOSE) {                                       // the old painted sign, faded
            const double s0 = at(10.95), s1 = at(16.65), cx = (s0 + s1) / 2;
            const Col ground = K(0.40, 0.25, 0.20), ink = K(0.56, 0.49, 0.41);
            rect(mb, w, s0, s1, 10.6, 17.6, 0.015, ground);
            letters(mb, w, cx, 16.4, "PHOTO", 1.05, 0.2, 1.5, ink, 0.025);
            letters(mb, w, cx, 14.85, "PLAYS", 1.05, 0.2, 1.5, ink, 0.025);
            letters(mb, w, cx, 12.6, "ORGAN", 0.85, 0.16, 1.5, ink, 0.025);
            rect(mb, w, s0 + 0.3, s1 - 0.3, 13.65, 13.75, 0.025, ink);
        }
    }
}

// The back, to the 'L': the stage house's face between its corner towers, to the battlements; on it the stone frame of the board
// that spoke to the trains, THE VIC THEATRE in raised letters on its frieze (the photograph of about 1960; THEATRE in 1939, and so here), a
// corbelled false oriel either side ("got up in imitation of an ancient German castle"), lamps on goosenecks under it. The board
// as the theatre had it painted in 1939 [ASSUMED still so in 1950: a car dealer's in 1957]; lit after dark by its lamps
void v_back(MeshBuilder& mb) {
    const Wall w = wall(VE, VN, VE, VS);                             // faces east; s from the north corner
    const double L = w.len, sb = 9.3, hb = 4.0;                       // the board's middle (v = -4.0) and half width
    rect(mb, w, V_TW, L - V_TW, FY, V_STR, 0, V_BRICK);
    block(mb, w, V_TW, L - V_TW, V_STR, V_STR + 0.3, 0, 0.08, V_DARK);
    corbels(mb, w, V_TW, L - V_TW, V_STR, 0.14, V_BRICK);
    battlement(mb, w, V_TW, L - V_TW, V_STR + 0.3, V_PAR, V_MER, 0.45, V_BRICK);
    if (CLOSE) for (int i = 0; i < 2; i++) { const double s = i ? 22.6 : 15.6; block(mb, w, s - 0.35, s + 0.35, 0.5, V_STR - 0.45, 0, 0.16, scale(V_BRICK, 1.07), false); }
    const Col paint = lits(K(0.88, 0.87, 0.82)), ink = lits(K(0.13, 0.12, 0.11)), red = lits(K(0.62, 0.14, 0.10));
    rect(mb, w, sb - hb, sb + hb, 10.4, 14.6, 0.16, paint);
    rect(mb, w, sb - hb - 0.3, sb + hb + 0.3, 14.9, 15.9, 0.18, V_STONE);
    if (!CLOSE) {                                                    // far off: the frame's sill and cornice, the oriels as posts
        rect(mb, w, sb - hb - 0.3, sb + hb + 0.3, 10.1, 10.4, 0.3, V_STONE); rect(mb, w, sb - hb - 0.55, sb + hb + 0.55, 15.9, 16.3, 0.36, V_STONE);
        for (int e = -1; e <= 1; e += 2) block(mb, w, sb + e * (hb + 0.75) - 0.3, sb + e * (hb + 0.75) + 0.3, 9.6, 19.0, 0, 0.6, V_ORIEL, false);
        return;
    }
    // the frame: its stones round the board, the frieze and its letters, the cornice
    block(mb, w, sb - hb - 0.3, sb + hb + 0.3, 10.1, 10.4, 0, 0.3, V_STONE);
    block(mb, w, sb - hb - 0.3, sb + hb + 0.3, 14.6, 14.9, 0, 0.18, V_STONE);
    for (int e = -1; e <= 1; e += 2) block(mb, w, sb + e * (hb + 0.15) - 0.15, sb + e * (hb + 0.15) + 0.15, 10.4, 14.6, 0, 0.18, V_STONE, false);
    for (int e = -1; e <= 1; e += 2) face(mb, w.W(sb + e * (hb + 0.3), 14.9, 0), w.W(sb + e * (hb + 0.3), 15.9, 0), w.W(sb + e * (hb + 0.3), 15.9, 0.18), w.W(sb + e * (hb + 0.3), 14.9, 0.18), scale(V_STONE, 0.86), w.t * (double)e);
    letters(mb, w, sb, 15.4, "THEATRE", 0.56, 0.11, 3.2, K(0.30, 0.28, 0.25), 0.22);      // (as the frieze read in 1939, without the house's name)
    for (int e = -1; e <= 1; e += 2) block(mb, w, sb + e * (hb - 0.05) - 0.1, sb + e * (hb - 0.05) + 0.1, 15.32, 15.48, 0.18, 0.22, K(0.30, 0.28, 0.25), false);
    block(mb, w, sb - hb - 0.45, sb + hb + 0.45, 15.9, 16.08, 0, 0.26, scale(V_STONE, 1.03));
    block(mb, w, sb - hb - 0.55, sb + hb + 0.55, 16.08, 16.3, 0, 0.36, scale(V_STONE, 1.06));
    // the board's words
    letters(mb, w, sb, 14.0, "PERFECT SOUND", 0.6, 0.11, 1.4, red, 0.17);
    letters(mb, w, sb, 13.15, "COMFORTABLE SEATS", 0.42, 0.075, 1.4, ink, 0.17);
    letters(mb, w, sb, 12.4, "TWO FEATURES", 0.52, 0.095, 1.4, ink, 0.17);
    letters(mb, w, sb, 11.68, "ON EVERY PROGRAM", 0.36, 0.065, 1.4, ink, 0.17);
    letters(mb, w, sb, 10.95, "MATINEE DAILY", 0.5, 0.09, 1.4, red, 0.17);
    // the false oriels: an octagonal shaft on a stepped corbel, rings, a cap and a spirelet
    for (int e = -1; e <= 1; e += 2) {
        const double s = sb + e * (hb + 0.75);
        block(mb, w, s - 0.14, s + 0.14, 9.2, 9.55, 0, 0.22, V_ORIEL); block(mb, w, s - 0.25, s + 0.25, 9.55, 9.9, 0, 0.42, V_ORIEL);
        block(mb, w, s - 0.33, s + 0.33, 9.9, 10.3, 0, 0.62, scale(V_ORIEL, 1.05));
        const V3 base = w.W(s, 0, 0.34);
        shaft(mb, base, 0.3, 0.3, 10.3, 17.6, 8, V_ORIEL);
        for (int k = 0; k < 3; k++) { const double y = 12.0 + k * 2.4; shaft(mb, base, 0.35, 0.35, y, y + 0.14, 8, scale(V_ORIEL, 1.1)); }
        shaft(mb, base, 0.36, 0.36, 17.6, 17.95, 8, scale(V_ORIEL, 1.08));
        shaft(mb, base, 0.33, 0.0, 17.95, 19.1, 8, scale(V_ORIEL, 0.92));
    }
    // the lamps on goosenecks under the board, turned to it
    for (int k = -1; k <= 1; k++) {
        const double s = sb + k * 2.7;
        const V3 a0 = w.W(s, 10.1, 0.3), a1 = w.W(s, 10.25, 0.62), a2 = w.W(s, 10.5, 0.8);
        strut(mb, a0, a1, 0.025, IRON); strut(mb, a1, a2, 0.025, IRON);
        block(mb, w, s - 0.17, s + 0.17, 10.42, 10.62, 0.62, 0.84, IRON);
        rect(mb, w, s - 0.12, s + 0.12, 10.4, 10.43, 0.66, BULB);
        face(mb, w.W(s - 0.12, 10.415, 0.66), w.W(s + 0.12, 10.415, 0.66), w.W(s + 0.12, 10.415, 0.8), w.W(s - 0.12, 10.415, 0.8), BULB, UP * -1.0);
    }
    // a pier on the blank south half, a small recessed panel in it (the photograph of 1957)
    block(mb, w, 19.15, 19.85, 0.5, V_STR, 0, 0.18, scale(V_BRICK, 1.07), false);
    rect(mb, w, 16.9, 18.1, 11.4, 12.6, -0.08, scale(V_BRICK, 0.82));
    for (int e = -1; e <= 1; e += 2) face(mb, w.W(17.5 + e * 0.6, 11.4, 0), w.W(17.5 + e * 0.6, 12.6, 0), w.W(17.5 + e * 0.6, 12.6, -0.08), w.W(17.5 + e * 0.6, 11.4, -0.08), scale(V_BRICK, 0.7), w.t * -(double)e);
}
// the stage house's west face, over the auditorium's roof, to the battlements
void v_stage_west(MeshBuilder& mb) {
    const Wall w = wall(VSG, VS, VSG, VN);                           // faces west; s from the south
    const double L = w.len;
    rect(mb, w, V_TW, L - V_TW, V_TOP - 0.6, V_STR, 0, V_BRICK);
    block(mb, w, V_TW, L - V_TW, V_STR, V_STR + 0.3, 0, 0.08, V_DARK);
    corbels(mb, w, V_TW, L - V_TW, V_STR, 0.14, V_BRICK);
    battlement(mb, w, V_TW, L - V_TW, V_STR + 0.3, V_PAR, V_MER, 0.45, V_BRICK);
}
// The roofs: the front block's, tar; the auditorium's, light (as the air photograph of 1938-39 shows it), its ventilators; the
// stage house's inside the battlements, its smoke vent, and the house of iron over the 12,000-gallon gravity tank at its
// south-east corner (the Sanborn map)
void v_roofs(MeshBuilder& mb) {
    const double yr = V_TOP - 0.6, ys = V_STR + 0.1;
    face(mb, P(VW + 0.4, VN + 0.4, yr), P(VF, VN + 0.4, yr), P(VF, VS - 0.4, yr), P(VW + 0.4, VS - 0.4, yr), TAR, UP);
    face(mb, P(VF, VN + 0.4, yr), P(VSG, VN + 0.4, yr), P(VSG, VS - 0.4, yr), P(VF, VS - 0.4, yr), V_ROOF, UP);
    face(mb, P(VSG + 0.45, VN + 0.45, ys), P(VE - 0.45, VN + 0.45, ys), P(VE - 0.45, VS - 0.45, ys), P(VSG + 0.45, VS - 0.45, ys), TAR, UP);
    box(mb, 12.2, 16.4, 6.4, 10.6, ys, 24.5, V_IRONH, scale(V_IRONH, 0.9));
    const V3 top = P(14.3, 8.5, 25.3);
    const P2 q[4] = {{12.0, 6.2}, {16.6, 6.2}, {16.6, 10.8}, {12.0, 10.8}};
    for (int k = 0; k < 4; k++) tri(mb, P(q[k].u, q[k].v, 24.5), P(q[(k + 1) % 4].u, q[(k + 1) % 4].v, 24.5), top, scale(V_IRONH, 0.8 + 0.08 * (k % 2)), H((q[k].u + q[(k + 1) % 4].u) / 2 - 14.3, (q[k].v + q[(k + 1) % 4].v) / 2 - 8.5) + UP);
    for (int i = 0; i < 2; i++) {                                    // the auditorium's ventilators
        const double u = i ? 1.5 : -6.0;
        box(mb, u - 0.65, u + 0.65, -0.65, 0.65, yr, yr + 1.3, K(0.45, 0.45, 0.43), K(0.40, 0.40, 0.38));
        box(mb, u - 0.9, u + 0.9, -0.9, 0.9, yr + 1.3, yr + 1.45, K(0.42, 0.42, 0.40), K(0.38, 0.38, 0.36));
    }
    box(mb, 11.5, 16.1, -2.3, 2.3, ys, ys + 0.8, V_BRICK, K(0.20, 0.22, 0.24));     // the smoke vent over the stage: its curb and glass
    if (!CLOSE) return;
    rect(mb, wall(16.4, 6.4, 16.4, 10.6), 1.6, 2.6, ys, ys + 2.1, 0.02, scale(V_IRONH, 0.7));     // the tank house's door; a vent stack
    box(mb, 9.8, 10.2, -10.5, -10.1, ys, ys + 3.2, K(0.30, 0.29, 0.28), K(0.25, 0.25, 0.24));
    shaft(mb, P(17.2, -9.4, 0), 0.34, 0.34, ys, 25.6, 12, K(0.24, 0.23, 0.22)); shaft(mb, P(17.2, -9.4, 0), 0.42, 0.42, 25.6, 25.8, 12, K(0.20, 0.19, 0.18));
}

// (far off the same parts, each in its plainer form: the walls unbroken, the windows panes on them, the ornament left out)
void vic(MeshBuilder& mb) {
    v_front(mb);
    v_canopy(mb);
    v_side(mb, false);
    v_side(mb, true);
    v_back(mb);
    v_stage_west(mb);
    v_tower(mb, VE - V_TW, VE + V_TO, VN - V_TO, VN + V_TW);
    v_tower(mb, VE - V_TW, VE + V_TO, VS - V_TW, VS + V_TO);
    v_tower(mb, VSG - V_TO, VSG + V_TW, VN - V_TO, VN + V_TW);
    v_tower(mb, VSG - V_TO, VSG + V_TW, VS - V_TW, VS + V_TO);
    v_roofs(mb);
}
}   // namespace

// ============================================================================================================================
// The Belmont-Sheffield Trust and Savings Bank Building
// ============================================================================================================================
namespace {
// The plan (OpenStreetMap way 210326384, 37.9 by 29.8 m on the street grid; 125 ft on Belmont and 100 ft on Sheffield, the
// nomination): Belmont on the north, Sheffield on the east, the alley on the west, its wall stepping in 2 m along its south part as
// the outline has it, the lot to the south. U-shaped from the third storey up round the light court in the centre rear, "about
// 1,500 sq ft" (the nomination): 11.6 m wide and 12.5 m deep here [ESTIMATED], its floor the roof over the banking room with the
// skylight. (u east, v south)
const double BW = -18.95, BWS = -16.9, BE = 18.95, BN = -14.9, BS = 14.9, BCW = 5.8, BCN = 2.4;
// Heights [ESTIMATED from the photographs]: the shops to 4.2 m under their sign band to 5.0; the second and third storeys'
// windows; the shallow cornice over the third storey; the fourth storey's windows, its geometric mouldings and the deeper cornice
// (to there limestone, over it buff brick); the fifth and sixth storeys' windows, limestone spandrels between them; a frieze of
// limestone panels, the brick parapet to 24.1 m and its coping, the acanthus over it; the middle pavilion's parapet to 25.6 m
const double B_SH = 4.2, B_SB = 5.0, B_W2 = 5.6, B_W2T = 7.8, B_W3 = 9.0, B_W3T = 11.2, B_C1 = 11.6, B_C1T = 12.0,
             B_W4 = 12.5, B_W4T = 14.6, B_MO = 14.8, B_C2 = 15.1, B_C2T = 15.6, B_W5 = 16.0, B_W5T = 18.0, B_W6 = 19.2, B_W6T = 21.2,
             B_FR = 21.5, B_FRT = 22.6, B_PAR = 24.1, B_CEN = 25.6, B_CT = 8.4, B_ROOF = 23.2;
const double BROW[5][2] = {{B_W2, B_W2T}, {B_W3, B_W3T}, {B_W4, B_W4T}, {B_W5, B_W5T}, {B_W6, B_W6T}};
const Col B_LIME = K(0.74, 0.71, 0.64), B_LIMED = K(0.60, 0.57, 0.51), B_BUFF = K(0.72, 0.62, 0.46), B_COMMON = K(0.58, 0.46, 0.36),
          B_SASH = K(0.21, 0.20, 0.18), B_VERD = K(0.22, 0.40, 0.38), B_GRAN = K(0.33, 0.32, 0.31);
// the Belmont front's bays step forward toward the middle: the pavilion (|u| < 6.65) 0.40 m, the side bays 0.15 m
const double BZ1 = 6.65, BZ2 = 13.1;
double b_zd(double x) { x = m_abs(x); return x <= BZ1 ? 0.40 : x <= BZ2 ? 0.15 : 0.0; }
// the Sheffield front's five bays: the middles of their triple windows (s from the north corner)
const double BSH[5] = {3.675, 9.285, 14.895, 20.505, 26.115};
// the windows' glass, lit one by one after dark: the hotel's rooms from the fourth storey up, and the offices of the second and
// third (most of them dark by evening)
Col room(double h, double y = 99) { return y < B_W4 ? pane(GLASS, 0.5, 1.4, h) : pane(GLASS, 0.12, 0.9, h); }

// a window of the street fronts: sash in its reveal, a limestone sill
void b_window(MeshBuilder& mb, const Wall& w, const Hole& h, Col wallc, int seed) {
    window(mb, w, h, 0.22, 1, 2, room(hash2(seed, (int)(h.s0 * 7) + (int)(h.y0 * 3)), h.y0), wallc, B_SASH, 0.045);
    if (CLOSE) block(mb, w, h.s0 - 0.07, h.s1 + 0.07, h.y0 - 0.1, h.y0, 0, 0.09, scale(B_LIME, 1.03));
}
// the acanthus over the parapet: a leaf standing on the coping every 0.62 m (from the street a row of points)
void acanthus(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double d) {
    if (!CLOSE) return;
    const Col c = scale(B_LIME, 1.02);
    for (double s = s0 + 0.31; s < s1 - 0.1; s += 0.62) {
        const double ss[6] = {s, s - 0.19, s - 0.13, s, s + 0.13, s + 0.19}, yy[6] = {y + 0.16, y, y + 0.3, y + 0.55, y + 0.3, y};
        for (int i = 1; i + 1 < 6; i++) tri(mb, w.W(ss[0], yy[0], d), w.W(ss[i], yy[i], d), w.W(ss[i + 1], yy[i + 1], d), scale(c, i % 2 ? 1.0 : 0.88), w.n);
    }
}
// the bands every street front carries along a run s0..s1 of its wall: the limestone spandrels between the fifth and sixth
// storeys' windows (under each, at `win`), the frieze of panels over the sixth, the parapet's coping at `top` and its acanthus;
// the parapet's back over the roof; the small blocks of the geometric mouldings under the deeper cornice
void b_bands(MeshBuilder& mb, const Wall& w, double s0, double s1, const double* win, int nwin, double top) {
    rect(mb, w, s0, s1, B_FR, B_FRT, 0.02, B_LIME);
    if (CLOSE) {
        for (int i = 0; i < nwin; i++) {
            rect(mb, w, win[i] - 0.62, win[i] + 0.62, B_W5T + 0.05, B_W6 - 0.12, 0.02, B_LIME);
            lozenge(mb, w, win[i], (B_W5T + B_W6) / 2 - 0.03, 0.3, 0.26, 0.04, B_LIMED);
        }
        for (double s = s0 + 0.62; s < s1 - 0.4; s += 1.24) {
            rect(mb, w, s - 0.45, s + 0.45, B_FR + 0.15, B_FRT - 0.15, 0.03, B_LIMED);
            lozenge(mb, w, s, (B_FR + B_FRT) / 2, 0.32, 0.36, 0.045, scale(B_LIME, 1.04));
        }
        for (double s = s0 + 0.2; s < s1 - 0.1; s += 0.36) block(mb, w, s - 0.08, s + 0.08, B_MO - 0.26, B_MO - 0.06, 0, 0.12, scale(B_LIME, 0.96));
        face(mb, w.W(s0, B_ROOF, -0.35), w.W(s1, B_ROOF, -0.35), w.W(s1, top, -0.35), w.W(s0, top, -0.35), scale(B_BUFF, 0.82), w.n * -1.0);
    }
    block(mb, w, s0 - 0.05, s1 + 0.05, top, top + 0.2, -0.4, 0.1, scale(B_LIME, 1.04));
    acanthus(mb, w, s0, s1, top + 0.2, 0.02);
}
// a shop: plate glass in bronze over a granite bulkhead, the door set back at one end, prism-glass transoms, its sign over it on
// the band; on some a canvas awning, rolled out (the caller left the opening s0..s1 by 0..B_SH in the wall)
void b_shop(MeshBuilder& mb, const Wall& w, double s0, double s1, int seed, bool awning, Col wallc) {
    const double in = 0.35, hh = hash2(seed, 3), d = -in;
    const Col SIGNS[5] = {K(0.14, 0.24, 0.17), K(0.52, 0.12, 0.10), K(0.13, 0.14, 0.22), K(0.62, 0.52, 0.30), K(0.84, 0.82, 0.76)};
    const Col sign = SIGNS[(int)(hash2(seed, 9) * 4.99)];
    const bool litsign = hash2(seed, 11) < 0.5;
    rect(mb, w, s0 + 0.1, s1 - 0.1, B_SH + 0.12, B_SB - 0.12, 0.03, litsign ? rgb(sign.r / 255.0 * 0.6 + 0.4, sign.g / 255.0 * 0.6 + 0.35, sign.b / 255.0 * 0.6 + 0.3, 0.05) : sign);
    if (!CLOSE) { rect(mb, w, s0, s1, 0.5, 3.7, 0.04, shop_glass(hh)); return; }
    face(mb, w.W(s0, 0, 0), w.W(s0, B_SH, 0), w.W(s0, B_SH, d), w.W(s0, 0, d), scale(wallc, 0.78), w.t);
    face(mb, w.W(s1, 0, 0), w.W(s1, B_SH, 0), w.W(s1, B_SH, d), w.W(s1, 0, d), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(s0, B_SH, 0), w.W(s1, B_SH, 0), w.W(s1, B_SH, d), w.W(s0, B_SH, d), scale(wallc, 0.6), UP * -1.0);
    const bool doorLeft = hash2(seed, 5) < 0.5; const double da = doorLeft ? s0 : s1 - 1.2, db = doorLeft ? s0 + 1.2 : s1;
    const double ga = doorLeft ? db : s0, gb = doorLeft ? s1 : da;
    rect(mb, w, ga, gb, 0, 0.55, d, B_GRAN);
    rect(mb, w, ga, gb, 0.55, 3.62, d, shop_glass(hh));
    rect(mb, w, s0, s1, 3.7, B_SH - 0.05, d, pane(K(0.18, 0.18, 0.16), 0.05, 0.3, hh));
    rect(mb, w, da + 0.15, db - 0.15, 0, 2.6, d - 0.9, pane(K(0.20, 0.16, 0.12), 0.03, 0.2, hh));      // the door, back in its vestibule
    face(mb, w.W(da + 0.15, 0.02, d), w.W(db - 0.15, 0.02, d), w.W(db - 0.15, 0.02, d - 0.9), w.W(da + 0.15, 0.02, d - 0.9), K(0.40, 0.38, 0.35), UP);
    for (int e = 0; e < 2; e++) { const double x = e ? db - 0.15 : da + 0.15; face(mb, w.W(x, 0, d), w.W(x, 2.6, d), w.W(x, 2.6, d - 0.9), w.W(x, 0, d - 0.9), shop_glass(hh * 0.7 + 0.1), w.t * (e ? -1.0 : 1.0)); }
    rect(mb, w, da + 0.15, db - 0.15, 2.6, 3.62, d, pane(K(0.18, 0.18, 0.16), 0.05, 0.3, hh));
    const Col bar = BRONZE;
    rect(mb, w, s0, s1, 3.62, 3.7, d + 0.02, bar); rect(mb, w, ga, gb, 0.55, 0.62, d + 0.02, bar);
    for (int k = 1; k < 3; k++) { const double x = ga + (gb - ga) * k / 3; rect(mb, w, x - 0.03, x + 0.03, 0.55, 3.62, d + 0.02, bar); }
    for (int k = 1; k < 6; k++) { const double x = s0 + (s1 - s0) * k / 6; rect(mb, w, x - 0.025, x + 0.025, 3.7, B_SH - 0.05, d + 0.02, bar); }
    if (awning) {
        const Col cv = hash2(seed, 13) < 0.5 ? K(0.44, 0.22, 0.15) : K(0.22, 0.34, 0.26);
        face(mb, w.W(s0 + 0.05, B_SH + 0.05, 0.05), w.W(s1 - 0.05, B_SH + 0.05, 0.05), w.W(s1 - 0.05, 3.05, 1.6), w.W(s0 + 0.05, 3.05, 1.6), cv, w.n + UP);
        face(mb, w.W(s0 + 0.05, 3.05, 1.6), w.W(s1 - 0.05, 3.05, 1.6), w.W(s1 - 0.05, 2.8, 1.62), w.W(s0 + 0.05, 2.8, 1.62), scale(cv, 0.9), w.n);
        for (int e = 0; e < 2; e++) { const double x = e ? s1 - 0.05 : s0 + 0.05; tri(mb, w.W(x, B_SH + 0.05, 0.05), w.W(x, 3.05, 1.6), w.W(x, 3.05, 0.05), scale(cv, 0.8), w.t * (e ? 1.0 : -1.0)); }
    }
}

// The arched entrance on Belmont, "reminiscent of the Renaissance work of Alberti": the three-storey arch springing from strong Ionic
// columns on pedestals, an impost over each capital, the archivolt's mouldings and a scrolled keystone, a medallion in each
// spandrel; within, the shallow barrel vault and the screen (the nomination: the doorway painted blue-green, a bronze lantern
// hanging from the vault): the doors, the bank's name carved over them in a stone panel (as it is today), the glazing up into the
// head (the caller left the opening c +- 2.45 from the ground to the crown in the pavilion's face)
void b_arch(MeshBuilder& mb, const Wall& w, double c) {
    const double r = 2.45, ys = 7.35, in = 1.5;
    const Col glazed = pane(K(0.12, 0.13, 0.12), 0.08, 0.1, 0.4);
    if (!CLOSE) { rect(mb, w, c - r, c + r, 0, ys + r * 0.6, 0.04, glazed); return; }
    arch_spandrels(mb, w, c, r, ys, c - r, c + r, ys + r, 0, B_LIME, 16);
    arch_reveal(mb, w, c, r, 0, ys, in, B_LIME, B_VERD, glazed, 16);
    const double d = -in + 0.02;
    // the screen: the doors and their frame, the name panel, the glazing over it to the springing and in the head
    rect(mb, w, c - 1.25, c + 1.25, 0, 3.4, d, pane(K(0.22, 0.20, 0.15), 0.0, 0.05, 0.3));
    rect(mb, w, c - 0.03, c + 0.03, 0, 3.4, d + 0.01, B_VERD);
    for (int e = -1; e <= 1; e += 2) { rect(mb, w, c + e * 0.62 - 0.1, c + e * 0.62 + 0.1, 0, 3.4, d + 0.01, B_VERD); block(mb, w, c + e * 1.4 - 0.15, c + e * 1.4 + 0.15, 0, 3.4, d, d + 0.12, scale(B_VERD, 1.1), false); }
    block(mb, w, c - 1.6, c + 1.6, 3.4, 3.62, d, d + 0.14, scale(B_VERD, 1.1));
    rect(mb, w, c - 1.55, c + 1.55, 3.62, 4.58, d, B_LIME);
    letters(mb, w, c, 4.33, "BELMONT-SHEFFIELD", 0.17, 0.03, 1.4, K(0.24, 0.22, 0.19), d + 0.01);
    letters(mb, w, c, 4.06, "TRUST AND SAVINGS", 0.17, 0.03, 1.4, K(0.24, 0.22, 0.19), d + 0.01);
    letters(mb, w, c, 3.8, "BANK", 0.17, 0.03, 1.4, K(0.24, 0.22, 0.19), d + 0.01);
    block(mb, w, c - 1.7, c + 1.7, 4.58, 4.75, d, d + 0.16, scale(B_LIME, 1.04));
    rect(mb, w, c - r, c + r, 4.75, ys, d - 0.01, glazed);
    for (int k = -1; k <= 1; k += 2) rect(mb, w, c + k * 0.82 - 0.08, c + k * 0.82 + 0.08, 4.75, ys + r * 0.92, d + 0.01, B_VERD);
    rect(mb, w, c - r, c + r, 6.0, 6.12, d + 0.01, B_VERD);
    rect(mb, w, c - r, c + r, ys - 0.06, ys + 0.06, d + 0.01, B_VERD);
    arch_band(mb, w, c, ys, 1.25, 1.37, d + 0.01, B_VERD, 10);
    for (int i = 1; i < 6; i++) { const double a = PI * i / 6; const V3 p0 = w.W(c + 1.3 * m_cos(a), ys + 1.3 * m_sin(a), d + 0.01), p1 = w.W(c + r * m_cos(a), ys + r * m_sin(a), d + 0.01); const V3 sd = normalize(cross(p1 - p0, w.n)) * 0.05; face(mb, p0 - sd, p1 - sd, p1 + sd, p0 + sd, B_VERD, w.n); }
    // the lantern, hanging from the vault's crown on a chain
    {
        const V3 top = w.W(c, ys + r - 0.02, -in / 2), lb = w.W(c, 6.7, -in / 2);
        strut(mb, top, lb, 0.02, IRON);
        const V3 base = w.W(c, 0, -in / 2);
        shaft(mb, base, 0.22, 0.34, 5.55, 5.7, 8, BRONZE);
        shaft(mb, base, 0.3, 0.3, 5.7, 6.4, 8, BULB);
        shaft(mb, base, 0.36, 0.08, 6.4, 6.72, 8, BRONZE);
        shaft(mb, base, 0.04, 0.12, 5.3, 5.55, 6, BRONZE);
    }
    // the Ionic columns on their pedestals, the imposts
    for (int e = -1; e <= 1; e += 2) {
        const double s = c + e * 3.0;
        block(mb, w, s - 0.55, s + 0.55, FY, 1.1, 0, 0.95, B_LIME);
        block(mb, w, s - 0.6, s + 0.6, 0.95, 1.1, 0, 1.0, scale(B_LIME, 1.04));
        const V3 base = w.W(s, 0, 0.48);
        shaft(mb, base, 0.47, 0.44, 1.1, 1.32, 12, scale(B_LIME, 1.03));
        shaft(mb, base, 0.38, 0.33, 1.32, 6.2, 12, B_LIME);
        shaft(mb, base, 0.36, 0.42, 6.2, 6.38, 12, scale(B_LIME, 1.02));
        block(mb, w, s - 0.52, s + 0.52, 6.38, 6.7, 0.06, 0.9, scale(B_LIME, 0.97));
        for (int f = -1; f <= 1; f += 2) block(mb, w, s + f * 0.5 - 0.1, s + f * 0.5 + 0.1, 6.3, 6.66, 0.1, 0.92, scale(B_LIME, 1.06), false);      // the volutes
        block(mb, w, s - 0.55, s + 0.55, 6.7, 6.8, 0, 0.95, scale(B_LIME, 1.05));
        block(mb, w, s - 0.58, s + 0.58, 6.8, ys, 0, 0.95, B_LIME);
        block(mb, w, s - 0.62, s + 0.62, ys - 0.15, ys, 0, 1.0, scale(B_LIME, 1.05));
    }
    // the archivolt's mouldings, the keystone, the medallions in the spandrels
    arch_band(mb, w, c, ys, r, r + 0.25, 0.1, scale(B_LIME, 1.03), 16);
    arch_band(mb, w, c, ys, r + 0.25, r + 0.6, 0.05, B_LIME, 16);
    arch_band(mb, w, c, ys, r + 0.6, r + 0.85, 0.14, scale(B_LIME, 1.04), 16);
    block(mb, w, c - 0.3, c + 0.3, ys + r - 0.15, ys + r + 0.95, 0, 0.3, scale(B_LIME, 1.05));
    block(mb, w, c - 0.42, c + 0.42, ys + r + 0.65, ys + r + 0.95, 0, 0.36, scale(B_LIME, 1.07));
    for (int e = -1; e <= 1; e += 2) medallion(mb, w, c + e * 3.95, ys + 3.1, 0.5, 0.02, B_LIME);
}

// The Belmont front, s from its west end: five bays stepping forward toward the middle one, the end and side bays a triple window
// to each storey and a shop under them, the middle pavilion the arch on its columns and over it a triple window between single
// windows; the shallow cornice, the deeper one, the spandrels, the frieze, the parapet and its acanthus; Medusa medallions on the
// end bays' piers at the fourth storey (the nomination), and on the pavilion's at its top
void b_belmont(MeshBuilder& mb) {
    const Wall w0 = wall(BW, BN, BE, BN); const double c = w0.len / 2;      // faces north
    struct Win { double x, hw; int r0; };
    Win wins[32]; int nw = 0;
    for (int e = -1; e <= 1; e += 2) {
        for (int k = -1; k <= 1; k++) { wins[nw++] = Win{e * 15.3 + k * 1.5, 0.575, 0}; wins[nw++] = Win{e * 9.6 + k * 1.5, 0.575, 0}; }
        wins[nw++] = Win{e * 5.3, 0.5, 0}; wins[nw++] = Win{e * 2.75, 0.5, 2};
    }
    for (int k = -1; k <= 1; k++) wins[nw++] = Win{k * 1.05, 0.4, 2};
    const double zx[6] = {-18.95, -BZ2, -BZ1, BZ1, BZ2, 18.95};
    for (int z = 0; z < 5; z++) {
        const double x0 = zx[z], x1 = zx[z + 1], d = b_zd((x0 + x1) / 2);
        const Wall w = shifted(w0, d); const bool pav = z == 2;
        Hole lo[48], hi[24]; int nl = 0, nh = 0;
        const double sx = z == 0 ? -15.3 : z == 1 ? -9.6 : z == 3 ? 9.6 : 15.3;
        if (!pav) lo[nl++] = Hole{c + sx - 2.15, c + sx + 2.15, 0, B_SH};
        else { lo[nl++] = Hole{c - 2.45, c + 2.45, 0, 7.35 + 2.45}; for (int e = -1; e <= 1; e += 2) lo[nl++] = Hole{c + e * 5.3 - 0.5, c + e * 5.3 + 0.5, 1.0, 3.6}; }
        const int nfix = nl;
        double spw[8]; int ns = 0;                                    // the windows' middles (for the spandrels)
        for (int i = 0; i < nw; i++) {
            if (wins[i].x < x0 || wins[i].x > x1) continue;
            for (int r = wins[i].r0; r < 5; r++) {
                const Hole h{c + wins[i].x - wins[i].hw, c + wins[i].x + wins[i].hw, BROW[r][0], BROW[r][1]};
                if (r < 3) lo[nl++] = h; else hi[nh++] = h;
            }
            if (ns < 8) spw[ns++] = c + wins[i].x;
        }
        const double top = pav ? B_CEN : B_PAR;
        holed(mb, w, c + x0, c + x1, FY, B_C2T, lo, nl, B_LIME);
        holed(mb, w, c + x0, c + x1, B_C2T, top, hi, nh, B_BUFF);
        for (int i = nfix; i < nl; i++) b_window(mb, w, lo[i], B_LIME, 300 + z);
        for (int i = 0; i < nh; i++) b_window(mb, w, hi[i], B_BUFF, 400 + z);
        if (!pav) b_shop(mb, w, lo[0].s0, lo[0].s1, 50 + z, false, B_LIME);
        else {
            b_arch(mb, w, c);
            for (int e = 1; e <= 2; e++) window(mb, w, lo[e], 0.25, 1, 2, pane(K(0.18, 0.17, 0.15), 0.05, 0.2, hash2(61, e)), B_LIME, BRONZE, 0.05);
        }
        b_bands(mb, w, c + x0, c + x1, spw, ns, top);
        // the cornices along this bay (round the corners at the ends: the east one on along Sheffield, below)
        const double cy1[6] = {B_C1, B_C1, B_C1 + 0.15, B_C1T - 0.08, B_C1T, B_C1T}, cd1[6] = {0, 0.06, 0.12, 0.3, 0.3, 0};
        const double cy2[9] = {B_MO, B_MO, B_MO + 0.12, B_MO + 0.12, B_C2, B_C2 + 0.12, B_C2T - 0.1, B_C2T, B_C2T}, cd2[9] = {0, 0.06, 0.06, 0.1, 0.16, 0.22, 0.45, 0.45, 0};
        if (z == 0) { const P2 p[3] = {{BW, BN + 1.0}, {BW, BN}, {x1, BN}}; moulding(mb, p, 3, cy1, cd1, 6, B_LIME); moulding(mb, p, 3, cy2, cd2, 9, B_LIME); }
        else if (z == 4) { const P2 p[4] = {{x0, BN}, {BE, BN}, {BE, BS}, {BE - 1.0, BS}}; moulding(mb, p, 4, cy1, cd1, 6, B_LIME); moulding(mb, p, 4, cy2, cd2, 9, B_LIME); }
        else { const P2 p[2] = {{x0, BN - d}, {x1, BN - d}}; moulding(mb, p, 2, cy1, cd1, 6, B_LIME); moulding(mb, p, 2, cy2, cd2, 9, B_LIME); }
        // the medallions
        if (z == 0 || z == 4) medallion(mb, w, c + (z ? 18.15 : -18.15), (B_W4 + B_W4T) / 2, 0.45, 0.02, scale(B_LIME, 1.02));
        if (z == 1 || z == 3) medallion(mb, w, c + (z == 3 ? 12.45 : -12.45), (B_W4 + B_W4T) / 2, 0.45, 0.02, scale(B_LIME, 1.02));
        if (pav) {
            for (int e = -1; e <= 1; e += 2) medallion(mb, w, c + e * 6.15, 23.2, 0.42, 0.02, scale(B_LIME, 1.02));
            if (CLOSE) { block(mb, w, c - 2.2, c + 2.2, B_PAR - 0.2, B_CEN - 0.35, 0, 0.06, B_LIME, false); relief(mb, w, c, (B_PAR + B_CEN) / 2 - 0.15, 1.6, 0.45, B_LIME, 0.06); }
        }
    }
    // the steps between the bays: the side bays' faces turned to the ends, the pavilion's (and its parapet's) to the side bays
    for (int e = -1; e <= 1; e += 2) {
        const double u2 = e * BZ2, u1 = e * BZ1;
        face(mb, P(u2, BN, FY), P(u2, BN - 0.15, FY), P(u2, BN - 0.15, B_PAR), P(u2, BN, B_PAR), scale(B_LIME, 0.86), E * (double)e);
        face(mb, P(u1, BN - 0.15, FY), P(u1, BN - 0.40, FY), P(u1, BN - 0.40, B_PAR), P(u1, BN - 0.15, B_PAR), scale(B_LIME, 0.86), E * (double)e);
        face(mb, P(u1, BN + 0.35, B_PAR), P(u1, BN - 0.40, B_PAR), P(u1, BN - 0.40, B_CEN), P(u1, BN + 0.35, B_CEN), scale(B_BUFF, 0.86), E * (double)e);
    }
}

// The Sheffield front, s from the north corner: five bays of triple windows between piers with the Medusa medallions at the fourth
// storey (the nomination), shops under four of them and under the south one the hotel's door: a classical doorway of limestone
// (the nomination: "also ornamented with Classical detailing"), HOTEL MONTFIELD over it on the band [ASSUMED: the sign]
void b_sheffield(MeshBuilder& mb) {
    const Wall w = wall(BE, BN, BE, BS); const double L = w.len;       // faces east
    Hole lo[64], hi[32]; int nl = 0, nh = 0;
    for (int k = 0; k < 4; k++) lo[nl++] = Hole{BSH[k] - 2.15, BSH[k] + 2.15, 0, B_SH};
    const double hd = BSH[4];
    lo[nl++] = Hole{hd - 0.85, hd + 0.85, 0, 3.2};
    for (int e = -1; e <= 1; e += 2) lo[nl++] = Hole{hd + e * 1.85 - 0.4, hd + e * 1.85 + 0.4, 1.0, 3.2};
    const int nfix = nl;
    double spw[16]; int ns = 0;
    for (int k = 0; k < 5; k++) for (int j = -1; j <= 1; j++) {
        const double x = BSH[k] + j * 1.5;
        for (int r = 0; r < 5; r++) { const Hole h{x - 0.575, x + 0.575, BROW[r][0], BROW[r][1]}; if (r < 3) lo[nl++] = h; else hi[nh++] = h; }
        spw[ns++] = x;
    }
    holed(mb, w, 0, L, FY, B_C2T, lo, nl, B_LIME);
    holed(mb, w, 0, L, B_C2T, B_PAR, hi, nh, B_BUFF);
    for (int i = nfix; i < nl; i++) b_window(mb, w, lo[i], B_LIME, 500);
    for (int i = 0; i < nh; i++) b_window(mb, w, hi[i], B_BUFF, 600);
    for (int k = 0; k < 4; k++) b_shop(mb, w, lo[k].s0, lo[k].s1, 70 + k, k == 1 || k == 2, B_LIME);
    b_bands(mb, w, 0, L, spw, ns, B_PAR);
    const double pier[6] = {0.8, 6.48, 12.09, 17.7, 23.31, 29.0};
    for (int i = 0; i < 6; i++) medallion(mb, w, pier[i], (B_W4 + B_W4T) / 2, 0.45, 0.02, scale(B_LIME, 1.02));
    // the hotel's doorway
    window(mb, w, lo[4], 0.4, 2, 1, pane(K(0.24, 0.19, 0.13), 0.0, 0.02, 0.5), B_LIME, BRONZE, 0.06);
    for (int e = 5; e <= 6; e++) window(mb, w, lo[e], 0.25, 1, 2, pane(K(0.22, 0.18, 0.13), 0.0, 0.1, hash2(71, e)), B_LIME, BRONZE, 0.05);
    const Col plate = K(0.16, 0.13, 0.11);
    rect(mb, w, hd - 2.15, hd + 2.15, B_SH + 0.1, B_SB - 0.1, 0.03, CLOSE ? plate : rgb(0.62, 0.55, 0.42, 0.0));
    if (CLOSE) {
        for (int e = -1; e <= 1; e += 2) block(mb, w, hd + e * 1.1 - 0.15, hd + e * 1.1 + 0.15, 0, 3.2, 0, 0.15, scale(B_LIME, 1.04), false);
        block(mb, w, hd - 1.35, hd + 1.35, 3.2, 3.7, 0, 0.18, B_LIME);
        block(mb, w, hd - 1.5, hd + 1.5, 3.7, 3.9, 0, 0.42, scale(B_LIME, 1.05));
        relief(mb, w, hd, 3.45, 0.35, 0.2, B_LIME, 0.18);
        letters(mb, w, hd, (B_SH + B_SB) / 2, "HOTEL MONTFIELD", 0.3, 0.06, 1.4, BULB, 0.05);
    }
}

// a plain wall of common brick (the alley's, the back's and the court's): rows of windows from `row0` up at the columns `cols`,
// stone sills, the parapet's coping and its back
void b_plain(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, const double* cols, int nc, int row0, int seed) {
    Hole hs[40]; int nh = 0;
    for (int i = 0; i < nc; i++) for (int r = row0; r < 5 && nh < 40; r++) hs[nh++] = Hole{cols[i] - 0.5, cols[i] + 0.5, BROW[r][0], BROW[r][1]};
    holed(mb, w, s0, s1, y0, B_PAR, hs, nh, B_COMMON);
    for (int i = 0; i < nh; i++) {
        window(mb, w, hs[i], 0.15, 1, 2, room(hash2(seed, i), hs[i].y0), B_COMMON, B_SASH, 0.04);
        if (CLOSE) block(mb, w, hs[i].s0 - 0.05, hs[i].s1 + 0.05, hs[i].y0 - 0.09, hs[i].y0, 0, 0.07, B_LIMED);
    }
    block(mb, w, s0, s1, B_PAR, B_PAR + 0.15, -0.35, 0.06, B_LIMED);
    if (CLOSE) face(mb, w.W(s0, B_ROOF, -0.35), w.W(s1, B_ROOF, -0.35), w.W(s1, B_PAR, -0.35), w.W(s0, B_PAR, -0.35), scale(B_COMMON, 0.8), w.n * -1.0);
}
// The alley's side, the back and the court: common brick and the hotel's windows; the limestone and the cornices turning the
// corners from the street fronts a metre; the back's low middle (the banking room's) under the court
void b_back(MeshBuilder& mb) {
    {
        const Wall w = wall(BW, BCN, BW, BN); const double L = w.len;    // the alley, north of the step: faces west; s from the step
        const double cols[5] = {2.0, 4.8, 7.6, 10.4, 13.2};
        b_plain(mb, w, 0, L - 1.0, FY, cols, 5, 0, 81);
        rect(mb, w, L - 1.0, L, FY, B_C2T, 0, B_LIME); rect(mb, w, L - 1.0, L, B_C2T, B_PAR, 0, B_BUFF);
        block(mb, w, L - 1.0, L, B_PAR, B_PAR + 0.2, -0.4, 0.1, scale(B_LIME, 1.04));
        if (CLOSE) { const Hole dr{6.2, 7.4, 0, 2.6}; rect(mb, w, dr.s0, dr.s1, 0, 2.6, 0.03, scale(B_SASH, 1.2)); }
    }
    {
        const Wall s = wall(BWS, BCN, BW, BCN);                          // the step: faces south
        rect(mb, s, 0, s.len, FY, B_PAR, 0, B_COMMON); block(mb, s, 0, s.len, B_PAR, B_PAR + 0.15, -0.35, 0.06, B_LIMED);
        const Wall w = wall(BWS, BS, BWS, BCN);                          // the alley, south of the step
        const double cols[4] = {2.2, 5.0, 7.8, 10.6};
        b_plain(mb, w, 0, w.len, FY, cols, 4, 0, 82);
    }
    {
        const Wall w = wall(BE, BS, BWS, BS);                            // the back: faces south; s from the east
        const double e1 = BE - BCW, w0 = BE + BCW, L = w.len;            // the court's opening from e1 to w0
        const double ce[4] = {2.4, 5.0, 8.2, 10.8}, cw[4] = {w0 + 2.2, w0 + 4.8, w0 + 7.4, w0 + 10.0};
        rect(mb, w, 0, 1.0, FY, B_C2T, 0, B_LIME); rect(mb, w, 0, 1.0, B_C2T, B_PAR, 0, B_BUFF);
        block(mb, w, 0, 1.0, B_PAR, B_PAR + 0.2, -0.4, 0.1, scale(B_LIME, 1.04));
        b_plain(mb, w, 1.0, e1, FY, ce, 4, 0, 83);
        b_plain(mb, w, w0, L, FY, cw, 4, 0, 84);
        Hole hs[4]; int nh = 0;
        for (int k = 0; k < 3; k++) hs[nh++] = Hole{e1 + 2.2 + k * 3.6 - 0.6, e1 + 2.2 + k * 3.6 + 0.6, B_W2, B_W2T};
        hs[nh++] = Hole{e1 + 5.2, e1 + 6.4, 0, 2.6};
        holed(mb, w, e1, w0, FY, B_CT + 0.6, hs, nh, B_COMMON);
        for (int k = 0; k < 3; k++) window(mb, w, hs[k], 0.15, 1, 2, room(hash2(85, k)), B_COMMON, B_SASH, 0.04);
        window(mb, w, hs[3], 0.15, 1, 1, scale(B_SASH, 1.2), B_COMMON, B_SASH, 0.04);
        block(mb, w, e1, w0, B_CT + 0.6, B_CT + 0.75, -0.35, 0.06, B_LIMED);
    }
    {
        const double c3[4] = {2.0, 4.8, 7.6, 10.4}, c2[4] = {1.8, 4.5, 7.1, 9.8};
        b_plain(mb, wall(BCW, BS, BCW, BCN), 0, BS - BCN, B_CT, c3, 4, 1, 86);        // the east wing's face to the court
        b_plain(mb, wall(BCW, BCN, -BCW, BCN), 0, 2 * BCW, B_CT, c2, 4, 1, 87);       // the north wing's
        b_plain(mb, wall(-BCW, BCN, -BCW, BS), 0, BS - BCN, B_CT, c3, 4, 1, 88);      // the west wing's
    }
}
// the roofs: over the U, the court's floor (the banking room's roof) and its skylight, the elevators' penthouse, the chimney
void b_roofs(MeshBuilder& mb) {
    const double y = B_ROOF;
    face(mb, P(BW + 0.35, BN + 0.35, y), P(BE - 0.35, BN + 0.35, y), P(BE - 0.35, BCN, y), P(BW + 0.35, BCN, y), TAR, UP);
    face(mb, P(BCW, BCN, y), P(BE - 0.35, BCN, y), P(BE - 0.35, BS - 0.35, y), P(BCW, BS - 0.35, y), TAR, UP);
    face(mb, P(BWS + 0.35, BCN, y), P(-BCW, BCN, y), P(-BCW, BS - 0.35, y), P(BWS + 0.35, BS - 0.35, y), TAR, UP);
    face(mb, P(-BCW, BCN, B_CT), P(BCW, BCN, B_CT), P(BCW, BS - 0.35, B_CT), P(-BCW, BS - 0.35, B_CT), scale(TAR, 1.15), UP);
    // the skylight over the banking room: a glazed hip on a curb
    box(mb, -3.3, 3.3, 5.3, 11.9, B_CT, B_CT + 0.45, B_COMMON, B_COMMON);
    const V3 top = P(0, 8.6, B_CT + 1.9); const P2 q[4] = {{-3.2, 5.4}, {3.2, 5.4}, {3.2, 11.8}, {-3.2, 11.8}};
    const Col sky = pane(K(0.17, 0.19, 0.20), 0.05, 0.1, 0.6);
    for (int k = 0; k < 4; k++) tri(mb, P(q[k].u, q[k].v, B_CT + 0.45), P(q[(k + 1) % 4].u, q[(k + 1) % 4].v, B_CT + 0.45), top, sky, H((q[k].u + q[(k + 1) % 4].u) / 2, (q[k].v + q[(k + 1) % 4].v) / 2 - 8.6) + UP * 2.0);
    if (CLOSE) for (int k = 0; k < 4; k++) strut(mb, P(q[k].u, q[k].v, B_CT + 0.45), top, 0.04, B_VERD);
    box(mb, -1.6, 2.4, -6.0, -2.8, y, 26.4, B_COMMON, scale(TAR, 1.1));          // the elevators' penthouse
    box(mb, -5.75, -4.75, BCN, BCN + 1.0, B_CT, 26.2, B_COMMON, K(0.15, 0.14, 0.13));     // the boiler's chimney in the court's corner
}

// (far off the same parts, each in its plainer form: the walls unbroken, the windows panes on them, the ornament left out)
void bank(MeshBuilder& mb) {
    b_belmont(mb);
    b_sheffield(mb);
    b_back(mb);
    b_roofs(mb);
}
}   // namespace

void belmont_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close;
    if (m.kind == MODEL_VIC_THEATRE) vic(mb);
    else if (m.kind == MODEL_BELMONT_SHEFFIELD) bank(mb);
}
