// The Wirt Dexter Building (630 South Wabash Avenue, Adler & Sullivan, 1887) and the Isabella Building (21 East Van Buren
// Street, Jenney & Mundie, 1893), as they stood in June 1950 (MODEL_WIRT_DEXTER, MODEL_ISABELLA; "model" in their records,
// data/demolished.json). Both are gone: the Wirt Dexter burned on 24 October 2006, the Isabella was cut down in 1974 and
// razed in 2004.
//
// The Wirt Dexter Building: a six-storey loft of red pressed brick on a base of rock-faced Bedford limestone, built for the
// furniture makers R. Deimel & Brothers, 20.3 m on Wabash Avenue and 50 m deep to the alley in which the South Side 'L'
// runs: our trains pass its rear wall 3.5 m from the northbound track's centre.
//  - The Wabash front: four stone piers and a stone lintel course at the ground storey, an exposed iron plate girder on stone
//    corbels over the middle opening; above, two flanking bays of brick, two windows wide, their lintels flat arches of
//    brick, and between them the middle bay set back, three windows wide between slender cast-iron piers with iron lintels and
//    brick spandrels; the sixth storey the plain one that replaced Sullivan's colonnaded attic after a fire before 1934.
//  - The alley wall: seven bays of windows nearly from floor to ceiling between six perforated cast-iron members standing
//    outside the wall for nearly its whole height, iron sills and lintels carrying the brick spandrels; a fire escape; at the
//    north end the brick shaft of the freight elevator, a storey higher than the roof, stone quoins up its corner, and on it
//    the steel stand of the house tank.
//  - The side walls: common brick, the north one with a few small windows over the lower neighbour.
// From the Commission on Chicago Landmarks' preliminary summary of information (September 1991: the text, the Inland
// Architect's rendering of November 1887, the photographs of the front and of the alley elevation in 1991), the plan in
// Chicago's Famous Buildings (first edition), photographs of 1998 (C. L. Thurman, University of Northern Iowa) and of the
// rear and the fire in 2006 (Lynn Becker), the 1938-39 air photograph and today's lot lines (OpenStreetMap). Heights are
// ESTIMATED from the photographs' proportions; docs/DATA.md says what is ESTIMATED and what is ASSUMED.
//
// Detail is geometry and vertex colour only. After dark some windows light one by one (an opaque vertex's alpha is a lamp's
// threshold, gfx.h), the shop windows at dusk; nothing is floodlit.
#include "skyline.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, pier and bar; far off: the masses and the rows of windows
int SEQ = 0;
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
// a level face over the rectangle u0..u1 by v0..v1 at y
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
}
// a bar of square section w between two points (its four long faces)
void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    const V3 d = normalize(b - a);
    V3 p = cross(d, m_abs(d.y) > 0.9 ? V3{1, 0, 0} : UP); p = normalize(p) * (w / 2);
    const V3 q = normalize(cross(d, p)) * (w / 2);
    face(mb, a + p + q, b + p + q, b + p - q, a + p - q, c, p);
    face(mb, a - p + q, b - p + q, b - p - q, a - p - q, scale(c, 0.8), p * -1.0);
    face(mb, a + p + q, b + p + q, b - p + q, a - p + q, scale(c, 0.9), q);
    face(mb, a + p - q, b + p - q, b - p - q, a - p - q, scale(c, 0.7), q * -1.0);
}
// a surface of revolution about the upright through (u, v): radii and heights from the bottom up, seg sides, smooth shaded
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

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building). Plans run
// clockwise as a map shows them (north up), so a wall from (u0, v0) to (u1, v1) faces to the left of its way.
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
Wall wall(double u0, double v0, double u1, double v1) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    return Wall{P(u0, v0, 0), H(du / l, dv / l), H(dv / l, -du / l), l};
}
Wall set_back(const Wall& w, double d) { Wall r = w; r.o = w.o + w.n * -d; return r; }      // the same wall, d behind its face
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
// the wall's face from s0 to s1 and y0 to y1 with rectangular holes left in it (holes do not overlap one another); far off
// the face whole
void holed(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, Col col, double d = 0) {
    if (!CLOSE || nh == 0) { rect(mb, w, s0, s1, y0, y1, d, col); return; }
    double ys[200]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 200) ys[m++] = y; };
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
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr up);
// far off only the glass, on the unbroken wall
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col barc, double b = 0.05) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, 0.04, g); return; }
    face(mb, w.W(h.s0, h.y0, -in), w.W(h.s1, h.y0, -in), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), g, w.n);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s0, h.y1, 0), w.W(h.s0, h.y1, -in), w.W(h.s0, h.y0, -in), scale(wallc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s1, h.y0, -in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y1, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), scale(wallc, 0.60), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s1, h.y0, 0), w.W(h.s1, h.y0, -in), w.W(h.s0, h.y0, -in), scale(wallc, 1.02), UP);
    if (b <= 0) return;
    const double d = -in + 0.02;
    rect(mb, w, h.s0, h.s0 + b, h.y0, h.y1, d, barc); rect(mb, w, h.s1 - b, h.s1, h.y0, h.y1, d, barc);
    rect(mb, w, h.s0, h.s1, h.y0, h.y0 + b, d, barc); rect(mb, w, h.s0, h.s1, h.y1 - b, h.y1, d, barc);
    for (int i = 1; i < nc; i++) { double x = h.s0 + (h.s1 - h.s0) * i / nc; rect(mb, w, x - b * 0.6, x + b * 0.6, h.y0, h.y1, d, barc); }
    for (int j = 1; j < nr; j++) { double y = h.y0 + (h.y1 - h.y0) * j / nr; rect(mb, w, h.s0, h.s1, y - b * 0.6, y + b * 0.6, d, barc); }
}
// a round-headed opening's arch in the wall's plane: n + 1 points from the left springing over to the right one
void arch_pts(double sc, double r, double ys, int n, double* s, double* y) {
    for (int i = 0; i <= n; i++) { double a = PI * (1 - (double)i / n); s[i] = sc + r * m_cos(a); y[i] = ys + r * m_sin(a); }
}
// the wall face round a round-headed opening, between its arch and the rectangle s0..s1 by ys..y1 about it
void arch_spandrels(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double s0, double s1, double y1, double d, Col c, int n = 8) {
    double s[40], y[40]; arch_pts(sc, r, ys, n, s, y);
    for (int i = 0; i < n / 2; i++) tri(mb, w.W(s0, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    for (int i = n / 2; i < n; i++) tri(mb, w.W(s1, y1, d), w.W(s[i], y[i], d), w.W(s[i + 1], y[i + 1], d), c, w.n);
    tri(mb, w.W(s0, y1, d), w.W(s[n / 2], y[n / 2], d), w.W(s1, y1, d), c, w.n);
}
// glass in a round-headed opening (sc +- r from its sill y0 up to its springing ys, a half circle over that) `in` behind the
// wall's face, with the wall's face about its head up to the crown; far off the glass on the wall
void arched(MeshBuilder& mb, const Wall& w, double sc, double r, double y0, double ys, double in, Col g, Col wallc, Col barc, int nseg = 8) {
    const double d = CLOSE ? -in : 0.04;
    double s_[40], y_[40]; arch_pts(sc, r, ys, nseg, s_, y_);
    face(mb, w.W(sc - r, y0, d), w.W(sc + r, y0, d), w.W(sc + r, ys, d), w.W(sc - r, ys, d), g, w.n);
    for (int i = 0; i < nseg; i++) tri(mb, w.W(sc, ys, d), w.W(s_[i], y_[i], d), w.W(s_[i + 1], y_[i + 1], d), g, w.n);
    if (!CLOSE) return;
    arch_spandrels(mb, w, sc, r, ys, sc - r, sc + r, ys + r, 0, wallc, nseg);
    face(mb, w.W(sc - r, y0, 0), w.W(sc - r, ys, 0), w.W(sc - r, ys, d), w.W(sc - r, y0, d), scale(wallc, 0.78), w.t);
    face(mb, w.W(sc + r, y0, 0), w.W(sc + r, ys, 0), w.W(sc + r, ys, d), w.W(sc + r, y0, d), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(sc - r, y0, 0), w.W(sc + r, y0, 0), w.W(sc + r, y0, d), w.W(sc - r, y0, d), scale(wallc, 1.02), UP);
    for (int i = 0; i < nseg; i++) {
        const double am = PI * (1 - (i + 0.5) / nseg);
        face(mb, w.W(s_[i], y_[i], 0), w.W(s_[i + 1], y_[i + 1], 0), w.W(s_[i + 1], y_[i + 1], d), w.W(s_[i], y_[i], d), scale(wallc, 0.66), w.t * -m_cos(am) + UP * -m_sin(am));
    }
    rect(mb, w, sc - r, sc + r, ys - 0.04, ys + 0.04, d + 0.02, barc);
}
// a band along a flat (segmental) arch from s0 to s1, springing at ys and rising `rise` at its crown, th deep, d out of the wall
void seg_band(MeshBuilder& mb, const Wall& w, double s0, double s1, double ys, double rise, double th, double d, Col c, int n = 8) {
    for (int i = 0; i < n; i++) {
        const double t0 = (double)i / n, t1 = (double)(i + 1) / n;
        const double ya = ys + rise * 4 * t0 * (1 - t0), yb = ys + rise * 4 * t1 * (1 - t1);
        face(mb, w.W(s0 + (s1 - s0) * t0, ya, d), w.W(s0 + (s1 - s0) * t1, yb, d), w.W(s0 + (s1 - s0) * t1, yb + th, d), w.W(s0 + (s1 - s0) * t0, ya + th, d), c, w.n);
    }
}
// a parapet's inner face and coping along a wall from s0 to s1: from the roof at yr to its top at yt, th thick
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double yr, double yt, double th, Col wallc, Col cope) {
    face(mb, w.W(s0, yr, -th), w.W(s1, yr, -th), w.W(s1, yt, -th), w.W(s0, yt, -th), scale(wallc, 0.8), w.n * -1.0);
    face(mb, w.W(s0, yt, -th - 0.04), w.W(s1, yt, -th - 0.04), w.W(s1, yt, 0.06), w.W(s0, yt, 0.06), cope, UP);
    if (CLOSE) rect(mb, w, s0, s1, yt - 0.12, yt, 0.06, cope);
}
// a window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark
Col glass(int i, int j, double share, Col base = Col{30, 34, 38, 255}) {
    double h = hash2(977 + i * 13, j * 131 + 5), t = hash2(i * 31 + 7, j + 7);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.06 + 0.8 * t) * 255 : 255);
    return c;
}
// an iron fire escape on a wall from s0 to s1: a balcony at each of the levels ys[0..n-1], standing `out` from the wall, with
// its railing, and a stair from each to the next; far off left out
void fire_escape(MeshBuilder& mb, const Wall& w, double s0, double s1, const double* ys, int n, double out, Col iron) {
    if (!CLOSE) return;
    for (int k = 0; k < n; k++) {
        const double y = ys[k];
        block(mb, w, s0, s1, y - 0.05, y, 0, out, scale(iron, 1.25));                                   // the grating
        rect(mb, w, s0, s1, y + 0.98, y + 1.03, out, iron); rect(mb, w, s0, s1, y + 0.5, y + 0.54, out, iron);      // the rails
        for (int e = 0; e < 2; e++) {
            const double se = e ? s1 : s0;
            face(mb, w.W(se, y + 0.98, 0), w.W(se, y + 0.98, out), w.W(se, y + 1.03, out), w.W(se, y + 1.03, 0), iron, w.t * (e ? 1.0 : -1.0));
            face(mb, w.W(se, y + 0.5, 0), w.W(se, y + 0.5, out), w.W(se, y + 0.54, out), w.W(se, y + 0.54, 0), iron, w.t * (e ? 1.0 : -1.0));
        }
        const int nb = (int)((s1 - s0) / 0.55);
        for (int q = 0; q <= nb; q++) { const double sq = s0 + (s1 - s0) * q / nb; rect(mb, w, sq - 0.012, sq + 0.012, y, y + 1.0, out, iron); }
        if (k + 1 < n) {                                         // the stair up to the next balcony, along the wall
            const double sa = s0 + 0.35, sb = s1 - 0.95, ya = y, yb = ys[k + 1];
            for (int e = 0; e < 2; e++) {                        // its two strings, and the treads between them as one slope
                const double d = e ? out - 0.1 : out - 0.62;
                face(mb, w.W(sa, ya, d), w.W(sb, yb, d), w.W(sb, yb + 0.16, d), w.W(sa, ya + 0.16, d), iron, w.n * (e ? 1.0 : -1.0));
            }
            face(mb, w.W(sa, ya + 0.08, out - 0.62), w.W(sb, yb + 0.08, out - 0.62), w.W(sb, yb + 0.08, out - 0.1), w.W(sa, ya + 0.08, out - 0.1), scale(iron, 1.3), UP);
            face(mb, w.W(sa, ya + 0.08, out - 0.62), w.W(sb, yb + 0.08, out - 0.62), w.W(sb, yb + 0.08, out - 0.1), w.W(sa, ya + 0.08, out - 0.1), scale(iron, 0.7), UP * -1.0);
            face(mb, w.W(sa, ya + 0.95, out - 0.1), w.W(sb, yb + 0.95, out - 0.1), w.W(sb, yb + 1.0, out - 0.1), w.W(sa, ya + 1.0, out - 0.1), iron, w.n);
        }
    }
}

// ============================================================================================================================
// The Wirt Dexter Building
// ============================================================================================================================
namespace dx {
// ---- the plan (u east, v south along the lot's lines, metres from the plan's centre) ----
// 50.0 m from the alley's east line to Wabash Avenue's west line (today's outlines of the lots either side, OpenStreetMap) and
// 20.3 m wide [ESTIMATED: the plan in Chicago's Famous Buildings is four bays by ten of iron columns, 2.48 times as long as
// wide; the roof on the 1938 air photograph 20 by 51 m]
const double UW = -25.0, UE = 25.0, VN = -10.15, VS = 10.15;
const double TU = UW + 5.2, TV = VN + 3.64;            // the elevator shaft at the north-west corner (the plan's enclosure)
// heights [ESTIMATED from the photographs of 1991 and 2006: the stone base about a fifth of the front's height, the sixth
// floor's sill course at three quarters]
const double F2 = 5.3, FH = 3.85, F6 = F2 + 4 * FH, RF = 24.6, PARF = 25.6, PARR = 25.3, TWR = 29.6;
double fl(int k) { return F2 + (k - 2) * FH; }         // the k-th storey's floor
// ---- colours [the shades ESTIMATED from the colour photographs of 1998 and 2006; the soot of 1950 ASSUMED] ----
const Col BRICK = K(0.43, 0.20, 0.16),     // red pressed brick, the Wabash front
          COMMON = K(0.49, 0.37, 0.29),    // common brick, sooted: the side and alley walls
          SPAN = K(0.38, 0.27, 0.21),      // the alley wall's spandrels, darker
          LIME = K(0.60, 0.56, 0.47),      // buff Bedford limestone
          LIME_D = K(0.52, 0.48, 0.41),
          IRON = K(0.15, 0.14, 0.13),      // cast iron, painted dark
          SASH = K(0.21, 0.20, 0.18),      // wooden sash, painted dark [ASSUMED]
          GRAVEL = K(0.36, 0.35, 0.33), COPE = K(0.47, 0.45, 0.41), TANK = K(0.36, 0.27, 0.19), GALV = K(0.50, 0.51, 0.50);

// The Wabash front (faces east; s runs south from the north corner): corner pier, a bay of two windows, an inner pier, the
// middle bay of three, and the same again.
void front(MeshBuilder& mb) {
    const Wall w = wall(UE, VN, UE, VS); const int id = SEQ++;
    const double L = w.len, A0 = 0.95, A1 = 5.05, B0 = 6.0, B1 = 14.3, C0 = L - A1, C1 = L - A0;
    // ---- the base: four piers of rock-faced stone, the lintel course over the side openings, the plate girder over the middle ----
    const double pier[4][2] = {{0, A0}, {A1, B0}, {B1, C0}, {C1, L}};
    for (int k = 0; k < 4; k++) {
        rect(mb, w, pier[k][0], pier[k][1], FY, 4.35, 0, LIME_D);
        if (!CLOSE) continue;
        for (int c = 0; c < 5; c++)                               // the rock-faced courses, standing out by turns
            block(mb, w, pier[k][0] + 0.03, pier[k][1] - 0.03, 0.12 + c * 0.84, 0.12 + c * 0.84 + 0.78, 0, 0.07 + 0.05 * ((c + k) % 2), scale(LIME, 0.93 + 0.1 * hash2(c, k + id)), false);
    }
    rect(mb, w, 0, B0, 4.35, F2, 0, LIME); rect(mb, w, B1, L, 4.35, F2, 0, LIME);
    rect(mb, w, B0, B1, 4.5, F2 - 0.12, 0.02, IRON);                                // the built-up plate girder
    rect(mb, w, B0, B1, F2 - 0.12, F2, 0, LIME);
    if (CLOSE) {
        block(mb, w, 0, L, F2 - 0.2, F2, 0, 0.14, LIME);                            // the course at the base's head
        for (int e = 0; e < 2; e++) {                                               // the cut-stone corbels under the girder's ends
            const double sc = e ? B1 : B0, dir = e ? -1.0 : 1.0;
            block(mb, w, m_min(sc, sc + dir * 0.55), m_max(sc, sc + dir * 0.55), 3.95, 4.5, 0, 0.16, LIME);
            block(mb, w, m_min(sc, sc + dir * 0.3), m_max(sc, sc + dir * 0.3), 3.5, 3.95, 0, 0.1, LIME);
        }
        for (double sr = B0 + 0.45; sr < B1 - 0.2; sr += 0.62) block(mb, w, sr - 0.04, sr + 0.04, 4.6, F2 - 0.22, 0.02, 0.05, IRON, false);    // its stiffeners
    }
    // the shop fronts [ASSUMED as plain plate glass over a bulkhead with a transom; their tenants of 1950 not known], lit at dusk
    const Wall wi = set_back(w, 0.3);
    for (int e = 0; e < 2; e++) {
        const double s0 = e ? C0 : A1 - (A1 - A0), s1 = e ? C1 : A1;
        rect(mb, wi, s0, s1, FY, 0.65, 0, scale(SASH, 0.9));
        const Col g = glass(id * 7 + e, 0, 0.7, Col{44, 46, 44, 255});
        rect(mb, wi, s0, s1, 0.65, 4.35, 0, g);
        if (CLOSE) {
            rect(mb, wi, s0, s1, 3.2, 3.3, 0.02, SASH); rect(mb, wi, (s0 + s1) / 2 - 0.04, (s0 + s1) / 2 + 0.04, 0.65, 4.35, 0.02, SASH);
            face(mb, w.W(s0, 4.35, 0), w.W(s1, 4.35, 0), wi.W(s1, 4.35), wi.W(s0, 4.35), scale(LIME, 0.6), UP * -1.0);
        }
    }
    {   // the middle opening: display windows either side of the doors, set back
        const Wall wm = set_back(w, 0.55); const double m = (B0 + B1) / 2;
        rect(mb, wm, B0, B1, FY, 0.65, 0, scale(SASH, 0.9));
        rect(mb, wm, B0, m - 1.3, 0.65, 4.5, 0, glass(id * 7 + 2, 0, 0.7, Col{44, 46, 44, 255}));
        rect(mb, wm, m + 1.3, B1, 0.65, 4.5, 0, glass(id * 7 + 3, 0, 0.7, Col{44, 46, 44, 255}));
        rect(mb, wm, m - 1.3, m + 1.3, 0.0, 2.6, 0, Col{30, 24, 20, 255});          // the doors
        rect(mb, wm, m - 1.3, m + 1.3, 2.6, 4.5, 0, glass(id * 7 + 4, 0, 0.7, Col{44, 46, 44, 255}));
        if (CLOSE) {
            rect(mb, wm, B0, B1, 3.2, 3.3, 0.02, SASH); rect(mb, wm, m - 1.34, m - 1.26, 0, 4.5, 0.02, SASH); rect(mb, wm, m + 1.26, m + 1.34, 0, 4.5, 0.02, SASH);
            rect(mb, wm, m - 0.03, m + 0.03, 0, 2.6, 0.02, SASH); rect(mb, wm, m - 1.3, m + 1.3, 2.55, 2.65, 0.02, SASH);
            face(mb, w.W(B0, 4.5, 0), w.W(B1, 4.5, 0), wm.W(B1, 4.5), wm.W(B0, 4.5), scale(IRON, 1.2), UP * -1.0);
            for (int e = 0; e < 2; e++) { const double sc = e ? B1 : B0; face(mb, w.W(sc, FY, 0), wm.W(sc, FY), wm.W(sc, 4.5), w.W(sc, 4.5, 0), scale(LIME_D, 0.8), w.t * (e ? -1.0 : 1.0)); }
            face(mb, w.W(B0, 0.02, 0), w.W(B1, 0.02, 0), wm.W(B1, 0.02), wm.W(B0, 0.02), K(0.42, 0.41, 0.38), UP);
        }
    }
    // ---- the second to fifth storeys ----
    // the flanking bays: brick flush from corner to inner pier, two windows to a storey, a stone sill, a flat arch of gauged brick
    Hole hs[32]; int nh = 0;
    const double wc[2] = {1.98, 4.02}, ww = 0.72;                 // the two windows' centres in a flanking bay, their half width
    for (int side = 0; side < 2; side++)
        for (int k = 2; k <= 6; k++)
            for (int q = 0; q < 2; q++) {
                const double c = side ? L - wc[q] : wc[q];
                hs[nh++] = k < 6 ? Hole{c - ww, c + ww, fl(k) + 0.85, fl(k) + 3.3} : Hole{c - ww, c + ww, F6 + 0.85, F6 + 3.0};
            }
    holed(mb, w, 0, B0, F2, PARF, hs, nh, BRICK); holed(mb, w, B1, L, F2, PARF, hs, nh, BRICK);
    for (int i = 0; i < nh; i++) {
        window(mb, w, hs[i], 0.22, 1, 2, glass(id * 97 + i, 1, 0.22), BRICK, SASH, 0.05);
        if (!CLOSE) continue;
        block(mb, w, hs[i].s0 - 0.08, hs[i].s1 + 0.08, hs[i].y0 - 0.16, hs[i].y0, 0, 0.08, LIME);
        if (hs[i].y0 < F6)                                         // the flat arch, splayed
            face(mb, w.W(hs[i].s0, hs[i].y1, 0.015), w.W(hs[i].s1, hs[i].y1, 0.015), w.W(hs[i].s1 + 0.16, hs[i].y1 + 0.42, 0.015), w.W(hs[i].s0 - 0.16, hs[i].y1 + 0.42, 0.015), scale(BRICK, 1.14), w.n);
        else block(mb, w, hs[i].s0 - 0.1, hs[i].s1 + 0.1, hs[i].y1, hs[i].y1 + 0.28, 0, 0.04, LIME_D);     // the sixth storey's stone lintels
    }
    // the middle bay, set back between the inner piers: three windows to a storey between cast-iron piers, iron lintels,
    // brick spandrels
    const double SB = 0.4; const Wall wm = set_back(w, SB);
    const double jw = 0.14, mw = 0.26, gw = (B1 - B0 - 2 * jw - 2 * mw) / 3;       // jambs, mullions, a window's width
    Hole hm[16]; int nm = 0;
    for (int k = 2; k <= 5; k++)
        for (int q = 0; q < 3; q++) { const double s0 = B0 + jw + q * (gw + mw); hm[nm++] = Hole{s0, s0 + gw, fl(k) + 0.8, fl(k) + 3.42}; }
    holed(mb, wm, B0, B1, F2, F6 + 0.55, hm, nm, BRICK);
    for (int i = 0; i < nm; i++) window(mb, wm, hm[i], 0.14, 2, 2, glass(id * 97 + 40 + i, 2, 0.22), IRON, SASH, 0.05);
    for (int e = 0; e < 2; e++) {                                  // the reveals of the flanking masonry
        const double sc = e ? B1 : B0;
        face(mb, w.W(sc, F2, 0), wm.W(sc, F2), wm.W(sc, F6 + 0.55), w.W(sc, F6 + 0.55, 0), scale(BRICK, 0.8), w.t * (e ? -1.0 : 1.0));
    }
    face(mb, w.W(B0, F2, 0), w.W(B1, F2, 0), wm.W(B1, F2), wm.W(B0, F2), LIME, UP);
    face(mb, w.W(B0, F6 + 0.55, 0), w.W(B1, F6 + 0.55, 0), wm.W(B1, F6 + 0.55), wm.W(B0, F6 + 0.55), scale(LIME, 0.6), UP * -1.0);
    for (int q = 0; q < 4; q++) {                                  // the iron piers: the two jambs and the two mullions
        const double s0 = q == 0 ? B0 : q == 3 ? B1 - jw : B0 + jw + q * gw + (q - 1) * mw, s1 = s0 + (q == 0 || q == 3 ? jw : mw);
        if (CLOSE) block(mb, wm, s0, s1, F2, F6 + 0.3, 0, 0.1, IRON, false); else rect(mb, wm, s0, s1, F2, F6 + 0.3, 0.05, IRON);
    }
    for (int k = 2; k <= 5; k++) {                                 // the iron lintels and sills
        if (CLOSE) { block(mb, wm, B0, B1, fl(k) + 3.42, fl(k) + 3.64, 0, 0.06, IRON); block(mb, wm, B0, B1, fl(k) + 0.68, fl(k) + 0.8, 0, 0.08, IRON); }
        else rect(mb, wm, B0, B1, fl(k) + 3.42, fl(k) + 3.64, 0.05, IRON);
    }
    // ---- the sixth storey: the plain replacement of the colonnaded attic: a sill course, three wide windows in the middle ----
    Hole h6[3];
    for (int q = 0; q < 3; q++) { const double s0 = B0 + 0.35 + q * (gw + mw + 0.02); h6[q] = Hole{s0, s0 + gw - 0.3, F6 + 0.85, F6 + 3.0}; }
    holed(mb, w, B0, B1, F6 + 0.55, PARF, h6, 3, BRICK);
    for (int q = 0; q < 3; q++) {
        window(mb, w, h6[q], 0.22, 2, 2, glass(id * 97 + 70 + q, 3, 0.22), BRICK, SASH, 0.05);
        if (CLOSE) block(mb, w, h6[q].s0 - 0.1, h6[q].s1 + 0.1, h6[q].y1, h6[q].y1 + 0.28, 0, 0.04, LIME_D);
    }
    if (CLOSE) { block(mb, w, 0, L, F6 + 0.55, F6 + 0.85, 0, 0.12, LIME); block(mb, w, -0.05, L + 0.05, PARF - 0.18, PARF, -0.38, 0.08, COPE); }
    else { rect(mb, w, 0, L, F6 + 0.55, F6 + 0.85, 0.06, LIME); rect(mb, w, 0, L, PARF - 0.18, PARF, 0.05, COPE); }
    parapet(mb, w, 0.3, L - 0.3, RF, PARF, 0.34, BRICK, COPE);
    // the fire escape down the south flanking bay [on the photographs of 1991 to 2006; ASSUMED there in 1950]
    const double fy[5] = {fl(2) + 0.6, fl(3) + 0.6, fl(4) + 0.6, fl(5) + 0.6, fl(6) + 0.62};
    fire_escape(mb, w, C0 + 0.1, C1 - 0.05, fy, 5, 0.95, IRON);
}

// one of the alley wall's perforated cast-iron members: a web square to the wall, pierced by a row of oval openings, and a
// flange on its outer edge; far off a plain fin
void member(MeshBuilder& mb, const Wall& w, double s, double y0, double y1) {
    const double D = 0.40, FW = 0.12, T = 0.016;
    if (CLOSE) block(mb, w, s - FW, s + FW, y0, y1, D - 0.035, D, scale(IRON, 1.5), false);
    else rect(mb, w, s - FW, s + FW, y0, y1, D, scale(IRON, 1.5));
    const double pitch = 0.56, hh = 0.19, hw = 0.105, cut = 0.07, dm = (D - 0.035) / 2;
    const int n = (int)((y1 - y0 - 0.15) / pitch); const double lead = (y1 - y0 - n * pitch) / 2;
    for (int e = -1; e <= 1; e += 2) {
        const V3 want = w.t * (double)e; const double so = s + e * T; const Col c = scale(IRON, e > 0 ? 1.35 : 1.0);
        auto q = [&](double d, double y) { return w.W(so, y, d); };
        if (!CLOSE) { face(mb, q(0, y0), q(D - 0.035, y0), q(D - 0.035, y1), q(0, y1), c, want); continue; }
        face(mb, q(0, y0), q(dm - hw, y0), q(dm - hw, y1), q(0, y1), c, want);
        face(mb, q(dm + hw, y0), q(D - 0.035, y0), q(D - 0.035, y1), q(dm + hw, y1), c, want);
        double ya = y0;
        for (int i = 0; i < n; i++) {
            const double yc = y0 + lead + (i + 0.5) * pitch;
            face(mb, q(dm - hw, ya), q(dm + hw, ya), q(dm + hw, yc - hh), q(dm - hw, yc - hh), c, want);
            for (int a = -1; a <= 1; a += 2)
                for (int b = -1; b <= 1; b += 2)
                    tri(mb, q(dm + a * hw, yc + b * hh), q(dm + a * (hw - cut), yc + b * hh), q(dm + a * hw, yc + b * (hh - cut * 1.7)), c, want);
            ya = yc + hh;
        }
        face(mb, q(dm - hw, ya), q(dm + hw, ya), q(dm + hw, y1), q(dm - hw, y1), c, want);
    }
}
// The alley wall (faces west; s runs north from the south corner): a brick pier, seven bays between the iron members, the
// elevator shaft. The windows as built, nearly from floor to ceiling (they were made smaller in the late 1980s).
void rear(MeshBuilder& mb) {
    const Wall w = wall(UW, VS, UW, VN); const int id = SEQ++;
    const double P0 = 0.70, BAY = 2.28, T0 = P0 + 7 * BAY, L = w.len;
    Hole h[48]; int nh = 0;
    for (int k = 2; k <= 6; k++)
        for (int b = 0; b < 7; b++) h[nh++] = Hole{P0 + b * BAY + 0.16, P0 + (b + 1) * BAY - 0.16, fl(k) + 0.72, fl(k) + (k < 6 ? 3.42 : 3.1)};
    const int nup = nh;
    // the ground storey on the alley [ASSUMED: windows, and wagon doors in two of the bays; it stood behind the 'L' structure]
    for (int b = 0; b < 7; b++) h[nh++] = b == 2 || b == 5 ? Hole{P0 + b * BAY + 0.2, P0 + (b + 1) * BAY - 0.2, 0.0, 3.5} : Hole{P0 + b * BAY + 0.35, P0 + (b + 1) * BAY - 0.35, 1.3, 4.0};
    holed(mb, w, 0, T0, FY, PARR, h, nh, COMMON);
    for (int i = 0; i < nh; i++) {
        const bool door = i >= nup && h[i].y0 < 0.1;
        if (door) window(mb, w, h[i], 0.3, 2, 1, Col{34, 28, 24, 255}, COMMON, scale(SASH, 0.8), 0.06);
        else window(mb, w, h[i], 0.2, 2, i < nup ? 3 : 2, glass(id * 97 + i, 4, 0.2), COMMON, SASH, 0.045);
    }
    for (int k = 2; k <= 6; k++) {
        const double ys = fl(k) + 0.72, yh = fl(k) + (k < 6 ? 3.42 : 3.1), yn = k < 6 ? fl(k + 1) + 0.72 : RF + 0.05;
        if (CLOSE) {
            block(mb, w, P0, T0, yh + 0.2, yn - 0.12, 0, 0.05, SPAN, false);       // the spandrel, on
            block(mb, w, P0, T0, yh, yh + 0.2, 0, 0.09, IRON);                      // the iron lintel
            block(mb, w, P0, T0, ys - 0.12, ys, 0, 0.1, IRON);                      // and the iron sill
        } else { rect(mb, w, P0, T0, yh, yn - 0.12, 0.05, SPAN); }
    }
    if (CLOSE) {
        rect(mb, w, P0, T0, 4.3, F2 + 0.6, 0.03, SPAN);
        for (double c = 0.2; c < T0; c += 0.5) block(mb, w, c - 0.11, c + 0.11, PARR - 0.75, PARR - 0.45, 0, 0.1, scale(COMMON, 0.9));      // the corbel table
        block(mb, w, 0, T0, PARR - 0.45, PARR - 0.12, 0, 0.13, scale(COMMON, 0.95));
        block(mb, w, -0.05, T0, PARR - 0.12, PARR, -0.36, 0.16, COPE);
    } else rect(mb, w, 0, T0, PARR - 0.75, PARR, 0.1, scale(COMMON, 0.93));
    // the six members, each on a plain iron column through the ground storey [the columns ASSUMED]
    for (int m = 1; m <= 6; m++) {
        const double s = P0 + m * BAY;
        member(mb, w, s, F2 + 0.1, RF - 0.1);
        if (CLOSE) block(mb, w, s - 0.15, s + 0.15, FY, F2 + 0.1, 0, 0.3, IRON, false); else rect(mb, w, s - 0.15, s + 0.15, 0, F2 + 0.1, 0.3, IRON);
    }
    parapet(mb, w, 0.3, T0, RF, PARR, 0.32, COMMON, COPE);
    // the fire escape over the two bays next to the shaft [on the photographs of 1991 and 2006; ASSUMED there in 1950]
    const double fy[5] = {fl(2) + 0.5, fl(3) + 0.5, fl(4) + 0.5, fl(5) + 0.5, fl(6) + 0.5};
    fire_escape(mb, w, P0 + 5 * BAY + 0.2, T0 - 0.25, fy, 5, 0.8, IRON);
    // ---- the elevator shaft: brick, blind to the alley, a storey higher than the roof; quoins up its southern corner ----
    rect(mb, w, T0, L, FY, TWR, 0, scale(COMMON, 0.92));
    const Wall ws = wall(TU, TV, UW, TV), we = wall(TU, VN, TU, TV);     // its south and east faces over the roof
    rect(mb, ws, 0, ws.len, RF, TWR, 0, scale(COMMON, 0.9)); rect(mb, we, 0, we.len, RF, TWR, 0, COMMON);
    lid(mb, UW + 0.3, TU - 0.3, VN + 0.3, TV - 0.3, TWR - 0.35, GRAVEL);
    const Wall wn = wall(UW, VN, TU, VN);
    parapet(mb, w, T0 + 0.3, L - 0.3, TWR - 0.35, TWR, 0.3, COMMON, COPE); parapet(mb, ws, 0.3, ws.len - 0.3, TWR - 0.35, TWR, 0.3, COMMON, COPE);
    parapet(mb, we, 0.3, we.len - 0.3, TWR - 0.35, TWR, 0.3, COMMON, COPE); parapet(mb, wn, 0.3, wn.len - 0.3, TWR - 0.35, TWR, 0.3, COMMON, COPE);
    if (CLOSE) {
        block(mb, w, T0 - 0.06, T0 + 0.5, F2 + 1.4, TWR - 0.3, 0, 0.12, scale(LIME_D, 0.72), true);          // the quoins: a strip, its blocks by turns
        for (int q = 0; q * 0.62 + F2 + 1.4 < TWR - 0.9; q += 2) rect(mb, w, T0 - 0.06, T0 + 0.5, F2 + 1.4 + q * 0.62, F2 + 1.4 + (q + 1) * 0.62, 0.125, scale(LIME_D, 0.85));
    } else rect(mb, w, T0 - 0.06, T0 + 0.5, F2 + 1.4, TWR - 0.3, 0.1, scale(LIME_D, 0.78));
    // ---- the house tank on its steel stand over the shaft [the stand on the photographs of 1991 and 2006, by then empty; the
    // tank, its size and that it stood in 1950 ASSUMED] ----
    const double cu = (UW + TU) / 2, cv = (VN + TV) / 2, hs = 1.45, y0 = TWR - 0.35, y1 = 35.4;
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) bar(mb, P(cu + a * hs, cv + b * hs, y0), P(cu + a * hs * 0.9, cv + b * hs * 0.9, y1), CLOSE ? 0.14 : 0.22, IRON);
    if (CLOSE) {
        for (int t = 0; t < 2; t++) {
            const double ya = y0 + (y1 - y0) * t / 2, yb = y0 + (y1 - y0) * (t + 1) / 2, ra = hs * (1 - 0.1 * t / 2), rb = hs * (1 - 0.1 * (t + 1) / 2);
            for (int sd = 0; sd < 4; sd++) {
                const double ax = sd == 0 ? -1 : sd == 1 ? 1 : sd == 2 ? 1 : -1, az = sd == 0 ? -1 : sd == 1 ? -1 : sd == 2 ? 1 : 1;
                const double bx = sd == 0 ? 1 : sd == 1 ? 1 : sd == 2 ? -1 : -1, bz = sd == 0 ? -1 : sd == 1 ? 1 : sd == 2 ? 1 : -1;
                bar(mb, P(cu + ax * ra, cv + az * ra, ya), P(cu + bx * rb, cv + bz * rb, yb), 0.06, IRON);
                bar(mb, P(cu + bx * ra, cv + bz * ra, ya), P(cu + ax * rb, cv + az * rb, yb), 0.06, IRON);
                bar(mb, P(cu + ax * rb, cv + az * rb, yb), P(cu + bx * rb, cv + bz * rb, yb), 0.09, IRON);
            }
        }
    }
    box(mb, cu - 1.75, cu + 1.75, cv - 1.75, cv + 1.75, y1, y1 + 0.22, IRON, scale(TANK, 0.8));
    const double tr[5] = {1.62, 1.62, 1.72, 0.12, 0.0}, ty[5] = {y1 + 0.22, y1 + 4.0, y1 + 4.05, y1 + 5.0, y1 + 5.15};
    lathe(mb, cu, cv, tr, ty, 5, CLOSE ? 14 : 8, TANK);
    if (CLOSE) for (int q = 0; q < 5; q++) {                      // its hoops
        const double hy = y1 + 0.5 + q * 0.8, hr[2] = {1.64, 1.64}, hh2[2] = {hy, hy + 0.06};
        lathe(mb, cu, cv, hr, hh2, 2, 14, scale(IRON, 1.6));
    }
}
// The north wall (faces north; s runs east from the alley): common brick over the lower neighbour, a few small windows
// [their places ASSUMED: the photographs of 1991 show some]; the south wall the same, blind
void sides(MeshBuilder& mb) {
    const int id = SEQ++;
    const Wall wn = wall(UW, VN, UE, VN), ws = wall(UE, VS, UW, VS);
    Hole h[16]; int nh = 0;
    const double at[3] = {9.0, 23.5, 38.0};
    for (int q = 0; q < 3; q++) for (int k = 4; k <= 6; k++) h[nh++] = Hole{at[q] - 0.5, at[q] + 0.5, fl(k) + 1.1, fl(k) + 2.7};
    rect(mb, wn, 0, TU - UW, FY, TWR, 0, scale(COMMON, 0.95));
    holed(mb, wn, TU - UW, wn.len, FY, PARR, h, nh, COMMON);
    for (int i = 0; i < nh; i++) window(mb, wn, h[i], 0.2, 1, 2, glass(id * 97 + i, 5, 0.15), COMMON, SASH, 0.045);
    rect(mb, ws, 0, ws.len, FY, PARR, 0, scale(COMMON, 0.97));
    // the front's brick turns the corners for a pier's width; the stone base with it
    for (int e = 0; e < 2; e++) {
        const Wall& w = e ? ws : wn; const double s0 = e ? 0.0 : w.len - 0.95, s1 = e ? 0.95 : w.len;
        rect(mb, w, s0, s1, F2, PARF, 0.01, BRICK); rect(mb, w, s0, s1, FY, F2, 0.01, LIME_D);
        rect(mb, w, e ? 0.95 : TU - UW, e ? w.len : w.len - 0.95, PARR - 0.12, PARR, 0.04, COPE);
    }
    parapet(mb, wn, TU - UW, wn.len - 0.3, RF, PARR, 0.32, COMMON, COPE); parapet(mb, ws, 0.3, ws.len - 0.3, RF, PARR, 0.32, COMMON, COPE);
}
// The roof: tar and gravel; two skylights and, along the south wall, the bulkheads over the stair and the plumbing stack
// (the 1938 air photograph's four dark marks; their forms ASSUMED); a chimney by the alley (the photograph of 1991)
void roof(MeshBuilder& mb) {
    lid(mb, UW + 0.3, UE - 0.3, VN + 0.3, VS - 0.3, RF, GRAVEL);
    const Col SKY = Col{52, 58, 60, 255};
    for (int q = 0; q < 2; q++) {
        const double u = q ? 7.5 : -8.0, v = -4.2;
        box(mb, u - 1.6, u + 1.6, v - 1.1, v + 1.1, RF, RF + 0.45, GALV, SKY);
        if (CLOSE) { tri(mb, P(u - 1.6, v - 1.1, RF + 0.45), P(u - 1.6, v + 1.1, RF + 0.45), P(u - 0.9, v, RF + 1.0), SKY, E * -1.0 + UP); tri(mb, P(u + 1.6, v - 1.1, RF + 0.45), P(u + 1.6, v + 1.1, RF + 0.45), P(u + 0.9, v, RF + 1.0), SKY, E + UP);
            face(mb, P(u - 1.6, v - 1.1, RF + 0.45), P(u + 1.6, v - 1.1, RF + 0.45), P(u + 0.9, v, RF + 1.0), P(u - 0.9, v, RF + 1.0), SKY, S * -1.0 + UP);
            face(mb, P(u - 1.6, v + 1.1, RF + 0.45), P(u + 1.6, v + 1.1, RF + 0.45), P(u + 0.9, v, RF + 1.0), P(u - 0.9, v, RF + 1.0), scale(SKY, 0.85), S + UP); }
    }
    box(mb, 7.0, 12.6, VS - 3.3, VS - 0.32, RF, RF + 2.7, COMMON, GRAVEL);         // the stair's bulkhead
    box(mb, -9.5, -6.0, VS - 3.0, VS - 0.32, RF, RF + 2.2, COMMON, GRAVEL);        // over the stack of closets
    box(mb, UW + 0.5, UW + 1.5, 2.6, 3.6, RF, PARR + 2.3, scale(COMMON, 0.85), Col{20, 18, 17, 255}); smoke_from(P(UW + 1.0, 3.1, PARR + 2.3), 0.42, SMOKE_HOUSE);     // the chimney
}
void build(MeshBuilder& mb) { front(mb); rear(mb); sides(mb); roof(mb); }
}   // namespace dx
// ============================================================================================================================
// The Isabella Building
// ============================================================================================================================
namespace isa {
// ---- the plan (u east, v south, metres from the plan's centre) ----
// 46 ft on Van Buren Street by 78 ft deep along the alley (Rand McNally's Bird's-Eye Views and Guide to Chicago, 1893; the
// Sanborn map of 1906 draws it so): the alley and the Second Leiter Building to the west, a gap of 16 ft and the two-storey
// building on the Wabash Avenue corner to the east.
const double UW = -7.0, UE = 7.0, VN = -11.9, VS = 11.9;
// heights: 125 ft to the eaves and 155 ft to the peak (the Sanborn map); the storeys between [ESTIMATED from the photograph of
// 1893]: a base of two storeys, six plain ones, the two arcaded ones under the cornice, the eleventh in the roof
const double G1 = 5.2, B2 = 9.3, FH = 3.55, F9 = B2 + 6 * FH, F10 = F9 + 3.7, CORN = 37.3, EAVE = 38.1;
const double RIN = 3.3, RT = EAVE + 5.9, PEAK = 47.2, RL = (VS - VN) / 2 - (UE - UW) / 2;     // the steep slopes' run and top; the ridge's half length
double fl(int k) { return B2 + (k - 3) * FH; }         // the k-th storey's floor (3 to 9)
// ---- colours [ESTIMATED: light buff terra cotta and brick on the photographs of 1893 and 1897, "buff-colored terra cotta"
// dug up in 2021; the soot of 1950 ASSUMED; the ornament of the top storeys and the roof's metal as weathered copper ASSUMED
// from "copper prominent in its exterior" (Rand McNally)] ----
const Col BUFF = K(0.56, 0.52, 0.44),      // the street fronts' terra cotta and brick, sooted
          BUFF_L = K(0.62, 0.58, 0.49),    // the piers
          SPAN = K(0.52, 0.48, 0.41),      // the spandrels
          COMMON = K(0.47, 0.37, 0.30),    // common brick: the alley and rear walls
          COPPER = K(0.31, 0.38, 0.33),    // weathered copper: the top storeys' ornament, the upper roof, the dormers
          SLATE = K(0.22, 0.23, 0.25),
          STONE = K(0.55, 0.53, 0.48),     // the base
          SASH = K(0.20, 0.19, 0.17), IRON = K(0.14, 0.13, 0.12);

// A face of piers and bays. Bays from s = 0: a corner pier cp wide, then the bays (bw[i] wide, nl[i] lights) with piers ip
// wide between them, and a corner pier. `rich`: a street front (the arcaded ninth and tenth storeys, the ornament, the
// fire escape's bay fe); plain: the alley and rear walls in common brick, square-headed throughout [ASSUMED]. `base`: the
// first two storeys drawn here (the Van Buren front draws its own).
void bays(MeshBuilder& mb, const Wall& w, const double* bw, const int* nl, int nb, double cp, double ip, bool rich, bool base, int fe) {
    const int id = SEQ++; const double L = w.len;
    const Col wallc = rich ? SPAN : COMMON, pierc = rich ? BUFF_L : scale(COMMON, 1.05);
    double b0[8]; { double s = cp; for (int i = 0; i < nb; i++) { b0[i] = s; s += bw[i] + ip; } }
    Hole h[160]; int nh = 0; int kind[160];        // kind 0: square, 1: the ninth storey's round-headed lights, 2: the tenth's
    for (int i = 0; i < nb; i++) {
        const double lw = (bw[i] - 0.24 - (nl[i] - 1) * 0.28) / nl[i];
        for (int q = 0; q < nl[i]; q++) {
            const double s0 = b0[i] + 0.12 + q * (lw + 0.28);
            for (int k = base ? 2 : 3; k <= 8; k++) { kind[nh] = 0; h[nh++] = k == 2 ? Hole{s0, s0 + lw, G1 + 0.95, G1 + 3.2} : Hole{s0, s0 + lw, fl(k) + 0.9, fl(k) + 3.0}; }
            if (rich) { kind[nh] = 1; h[nh++] = Hole{s0, s0 + lw, F9 + 0.9, F9 + 2.2 + lw / 2}; }
            else { kind[nh] = 0; h[nh++] = Hole{s0, s0 + lw, F9 + 0.9, F9 + 3.0}; kind[nh] = 0; h[nh++] = Hole{s0, s0 + lw, F10 + 0.8, F10 + 2.5}; }
        }
        if (rich) {                                               // the tenth storey: narrow round-headed openings, a pair to a bay (three in a wide one)
            const int n10 = nl[i] >= 3 ? 3 : 2; const double ow = 1.0, gap = (bw[i] - n10 * ow) / (n10 + 1);
            for (int q = 0; q < n10; q++) { const double s0 = b0[i] + gap + q * (ow + gap); kind[nh] = 2; h[nh++] = Hole{s0, s0 + ow, F10 + 0.85, F10 + 1.95 + ow / 2}; }
        }
        if (base && i % 2 == 0) { kind[nh] = 0; h[nh++] = Hole{b0[i] + 0.3, b0[i] + bw[i] - 0.3, 1.1, 4.0}; }     // the ground storey [ASSUMED]
    }
    holed(mb, w, 0, L, base ? FY : B2, CORN, h, nh, wallc);
    for (int i = 0; i < nh; i++) {
        const Col g = glass(id * 211 + i, 1, 0.24);
        if (kind[i] == 0) window(mb, w, h[i], 0.2, 1, 2, g, wallc, SASH, rich ? 0.05 : 0.0);
        else { const double r = (h[i].s1 - h[i].s0) / 2; arched(mb, w, (h[i].s0 + h[i].s1) / 2, r, h[i].y0, h[i].y1 - r, 0.2, g, wallc, SASH, 6); }
        if (CLOSE && rich && kind[i] == 0) block(mb, w, h[i].s0 - 0.06, h[i].s1 + 0.06, h[i].y0 - 0.14, h[i].y0, 0, 0.07, BUFF_L);
    }
    // the piers, corner to cornice; their caps at the ninth storey's springing
    for (int i = 0; i <= nb; i++) {
        const double s0 = i == 0 ? 0 : b0[i - 1] + bw[i - 1], s1 = i == nb ? L : b0[i];
        if (CLOSE) block(mb, w, s0, s1, base ? FY : B2, CORN, 0, 0.2, pierc, false); else rect(mb, w, s0, s1, base ? 0 : B2, CORN, 0.12, pierc);
        if (CLOSE && rich) { block(mb, w, s0 - 0.08, s1 + 0.08, F9 + 0.35, F9 + 0.75, 0, 0.3, BUFF_L); block(mb, w, s0 - 0.06, s1 + 0.06, F9 + 2.2, F9 + 3.45, 0.2, 0.27, COPPER, false); }
    }
    if (rich) {
        for (int i = 0; i < nb; i++) {                           // each bay: the flat arch over the ninth storey's lights, the ornament about it
            const double s0 = b0[i], s1 = b0[i] + bw[i];
            if (CLOSE) {
                seg_band(mb, w, s0, s1, F9 + 2.75, 0.55, 0.22, 0.09, BUFF_L);
                rect(mb, w, s0, s1, F10 + 0.05, F10 + 0.7, 0.03, COPPER);           // the panel under the tenth storey's openings
                rect(mb, w, s0, s1, F10 + 2.6, CORN - 0.3, 0.03, COPPER);
                for (double c = s0 + 0.3; c < s1 - 0.1; c += 0.45) block(mb, w, c - 0.07, c + 0.07, F10 + 0.1, F10 + 0.65, 0.03, 0.08, scale(COPPER, 1.25), false);
            } else { rect(mb, w, s0, s1, F10 + 0.05, F10 + 0.7, 0.05, COPPER); rect(mb, w, s0, s1, F10 + 2.6, CORN - 0.3, 0.05, COPPER); }
        }
        if (CLOSE) block(mb, w, 0, L, F9 - 0.1, F9 + 0.3, 0, 0.26, BUFF_L);         // the string under the ninth storey
    } else if (CLOSE) block(mb, w, 0, L, F9 - 0.1, F9 + 0.2, 0, 0.24, pierc);
    // the cornice: a table of corbels and the shelf they carry (all round the building)
    if (CLOSE) {
        for (double c = 0.25; c < L; c += 0.6) block(mb, w, c - 0.13, c + 0.13, CORN - 0.3, CORN + 0.3, 0, 0.36, rich ? COPPER : pierc, true);
        block(mb, w, -0.5, L + 0.5, CORN + 0.3, EAVE, 0, 0.5, rich ? scale(COPPER, 1.15) : pierc);
    } else rect(mb, w, -0.4, L + 0.4, CORN - 0.3, EAVE, 0.4, rich ? COPPER : pierc);
    if (base && CLOSE) { block(mb, w, 0, L, B2 - 0.35, B2, 0, 0.3, pierc); block(mb, w, 0, L, G1 - 0.2, G1 + 0.2, 0, 0.26, pierc); }
    if (fe >= 0) {                                               // the fire escape down the middle bay (the photograph of 1893)
        const double fy[8] = {fl(3) + 0.75, fl(4) + 0.75, fl(5) + 0.75, fl(6) + 0.75, fl(7) + 0.75, fl(8) + 0.75, F9 + 0.75, F10 + 0.72};
        fire_escape(mb, w, b0[fe] + bw[fe] * 0.45, b0[fe] + bw[fe] + 0.2, fy, 8, 0.85, IRON);
    }
}
// The Van Buren Street front's base: banded stone piers; in the middle the round-arched doorway, a small window over it,
// shop windows either side; on the second storey stone columns with carved capitals between the windows; the base's cornice
void base_front(MeshBuilder& mb, const Wall& w, const double* bw, double cp, double ip) {
    const int id = SEQ++; const double L = w.len;
    double b0[3]; { double s = cp; for (int i = 0; i < 3; i++) { b0[i] = s; s += bw[i] + ip; } }
    Hole h[12]; int nh = 0;
    for (int i = 0; i < 3; i += 2) { h[nh++] = Hole{b0[i] + 0.15, b0[i] + bw[i] - 0.15, 0.7, 4.3}; }       // the shop windows
    const double mc = b0[1] + bw[1] / 2, dr = 0.75;
    h[nh++] = Hole{mc - dr, mc + dr, 0.0, 2.5 + dr};                                                        // the doorway, round-headed
    h[nh++] = Hole{mc - 0.6, mc + 0.6, 3.75, 4.55};
    for (int i = 0; i < 3; i++) {                                                                           // the second storey: 2, 1, 2
        const int n = i == 1 ? 1 : 2; const double lw = (bw[i] - 0.3 - (n - 1) * 0.45) / n;
        for (int q = 0; q < n; q++) { const double s0 = b0[i] + 0.15 + q * (lw + 0.45); h[nh++] = Hole{s0, s0 + lw, G1 + 0.9, G1 + 3.3}; }
    }
    holed(mb, w, 0, L, FY, B2, h, nh, STONE);
    for (int i = 0; i < nh; i++) {
        if (i < 2) { window(mb, w, h[i], 0.3, 2, 2, glass(id * 13 + i, 0, 0.7, Col{44, 46, 44, 255}), STONE, SASH, 0.06); if (CLOSE) rect(mb, w, h[i].s0, h[i].s1, 0.7, 1.2, -0.27, scale(SASH, 0.9)); }
        else if (i == 2) arched(mb, w, mc, dr, 0.0, 2.5, 0.45, Col{34, 28, 24, 255}, STONE, SASH, 8);
        else window(mb, w, h[i], 0.2, i == 3 ? 2 : 1, i == 3 ? 1 : 2, glass(id * 13 + i, 0, 0.3), STONE, SASH, 0.05);
    }
    if (!CLOSE) { rect(mb, w, -0.2, L + 0.2, B2 - 0.4, B2, 0.3, BUFF_L); return; }
    for (int i = 0; i <= 3; i++) {                               // the piers' bands; the second storey's columns
        const double s0 = i == 0 ? 0 : b0[i - 1] + bw[i - 1], s1 = i == 3 ? L : b0[i];
        for (int c = 0; c < 6; c++) block(mb, w, s0, s1, 0.1 + c * 0.82, 0.1 + c * 0.82 + 0.7, 0, 0.08, scale(STONE, 1.08), false);
        block(mb, w, s0 + 0.05, s1 - 0.05, G1 + 0.4, B2 - 0.95, 0, 0.12, scale(STONE, 1.1), false);
        block(mb, w, s0 - 0.05, s1 + 0.05, B2 - 0.95, B2 - 0.45, 0, 0.2, BUFF_L);                          // the capital
    }
    for (int i = 0; i < 3; i += 2) { const double sm = b0[i] + bw[i] / 2; block(mb, w, sm - 0.16, sm + 0.16, G1 + 0.4, B2 - 0.95, 0, 0.14, scale(STONE, 1.1), false); block(mb, w, sm - 0.24, sm + 0.24, B2 - 0.95, B2 - 0.5, 0, 0.22, BUFF_L); }
    block(mb, w, 0, L, G1 - 0.25, G1 + 0.3, 0, 0.16, scale(STONE, 1.06));
    block(mb, w, -0.25, L + 0.25, B2 - 0.45, B2, 0, 0.4, BUFF_L);
}
// a dormer on the steep roof over a wall, its middle at s: a pair of windows in a front standing just behind the cornice,
// cheeks back to the slope, a hipped roof of its own
void dormer(MeshBuilder& mb, const Wall& w, double s, double hw, int id) {
    const double k = RIN / (RT - EAVE);                           // the slope's run for each metre of rise
    const double f = 0.35, y0 = EAVE + 0.5, y1 = EAVE + 3.4, ya = y1 + 2.0;
    auto pt = [&](double ds, double y, double in) { return w.W(s + ds, y, -in); };
    face(mb, pt(-hw, y0, f), pt(hw, y0, f), pt(hw, y1, f), pt(-hw, y1, f), scale(BUFF, 0.92), w.n);
    rect(mb, w, s - hw + 0.25, s - 0.08, y0 + 0.55, y1 - 0.3, -f + 0.03, glass(id, 9, 0.2)); rect(mb, w, s + 0.08, s + hw - 0.25, y0 + 0.55, y1 - 0.3, -f + 0.03, glass(id + 1, 9, 0.2));
    for (int e = -1; e <= 1; e += 2) {                            // the cheeks
        face(mb, pt(e * hw, y0, f), pt(e * hw, y1, f), pt(e * hw, y1, (y1 - EAVE) * k), pt(e * hw, y0, m_max(f, (y0 - EAVE) * k)), scale(SLATE, 1.15), w.t * (double)e);
    }
    const V3 apex = pt(0, ya, f + 0.9), back = pt(0, ya, (ya - EAVE) * k);
    tri(mb, pt(-hw - 0.15, y1, f - 0.2), pt(hw + 0.15, y1, f - 0.2), apex, SLATE, w.n + UP);
    for (int e = -1; e <= 1; e += 2)
        face(mb, pt(e * (hw + 0.15), y1, f - 0.2), apex, back, pt(e * (hw + 0.15), y1, (y1 - EAVE) * k), scale(SLATE, e > 0 ? 1.1 : 0.9), w.t * (double)e + UP);
}
void build(MeshBuilder& mb) {
    const Wall wn = wall(UW, VN, UE, VN), we = wall(UE, VN, UE, VS), ws = wall(UE, VS, UW, VS), ww = wall(UW, VS, UW, VN);
    // the Van Buren Street front: three bays, a pair of windows, one, and a pair
    const double nbw[3] = {4.55, 2.5, 4.55}; const int nnl[3] = {2, 1, 2};
    base_front(mb, wn, nbw, 0.8, 0.4);
    bays(mb, wn, nbw, nnl, 3, 0.8, 0.4, true, false, -1);
    // the east side over the two-storey corner building: five bays, 2, 2, 3, 2, 2; the west side on the alley and the rear the
    // same in common brick [ASSUMED]
    const double ebw[5] = {3.4, 3.4, 5.6, 3.4, 3.4}; const int enl[5] = {2, 2, 3, 2, 2};
    bays(mb, we, ebw, enl, 5, 0.9, 0.7, true, true, 2);
    bays(mb, ww, ebw, enl, 5, 0.9, 0.7, false, true, -1);
    const double sbw[3] = {3.9, 3.9, 3.9}; const int snl[3] = {2, 2, 2};
    bays(mb, ws, sbw, snl, 3, 0.75, 0.4, false, true, -1);
    // ---- the roof: four steep slopes of slate from the cornice to a low hipped top of sheet metal, its ridge along the building ----
    const Wall* wl[4] = {&wn, &we, &ws, &ww}; const double ov = 0.5;
    for (int i = 0; i < 4; i++) {
        const Wall& w = *wl[i];
        face(mb, w.W(-ov, EAVE, ov), w.W(w.len + ov, EAVE, ov), w.W(w.len - RIN, RT, -RIN), w.W(RIN, RT, -RIN), scale(SLATE, i == 1 ? 1.1 : i == 3 ? 0.9 : 1.0), w.n + UP * 0.6);
        if (CLOSE) face(mb, w.W(-ov, EAVE, ov), w.W(w.len + ov, EAVE, ov), w.W(w.len + ov, EAVE, 0), w.W(-ov, EAVE, 0), scale(COPPER, 0.6), UP * -1.0);
    }
    const double a = RIN;
    face(mb, P(UE - a, VN + a, RT), P(UE - a, VS - a, RT), P(0, RL, PEAK), P(0, -RL, PEAK), COPPER, E + UP);
    face(mb, P(UW + a, VN + a, RT), P(UW + a, VS - a, RT), P(0, RL, PEAK), P(0, -RL, PEAK), scale(COPPER, 0.85), E * -1.0 + UP);
    tri(mb, P(UW + a, VN + a, RT), P(UE - a, VN + a, RT), P(0, -RL, PEAK), scale(COPPER, 0.92), S * -1.0 + UP);
    tri(mb, P(UW + a, VS - a, RT), P(UE - a, VS - a, RT), P(0, RL, PEAK), scale(COPPER, 0.95), S + UP);
    if (CLOSE) {                                                  // the roll where the slopes change, the ridge
        for (int i = 0; i < 4; i++) { const Wall& w = *wl[i]; block(mb, w, RIN - 0.1, w.len - RIN + 0.1, RT - 0.12, RT + 0.12, -RIN, -RIN + 0.12, scale(COPPER, 1.2)); }
        bar(mb, P(0, -RL, PEAK + 0.05), P(0, RL, PEAK + 0.05), 0.2, scale(COPPER, 1.25));
    }
    // the dormers: two on each long slope, one on the Van Buren slope (the photographs of 1893 and 1897); one on the rear [ASSUMED]
    dormer(mb, we, we.len / 2 - 5.5, 1.55, 31); dormer(mb, we, we.len / 2 + 5.5, 1.55, 33);
    dormer(mb, ww, ww.len / 2 - 5.5, 1.55, 35); dormer(mb, ww, ww.len / 2 + 5.5, 1.55, 37);
    dormer(mb, wn, wn.len / 2, 1.55, 39); dormer(mb, ws, ws.len / 2, 1.55, 41);
    // the boiler's flue up the east slope (the photograph of 1893)
    const double fr[3] = {0.3, 0.3, 0.42}, fy[3] = {EAVE + 2.6, PEAK + 0.2, PEAK + 0.7};
    lathe(mb, UE - 2.2, 4.6, fr, fy, 3, CLOSE ? 8 : 5, IRON); smoke_from(P(UE - 2.2, 4.6, PEAK + 0.7), 0.35, SMOKE_BOILER);
}
}   // namespace isa
}   // namespace

void dexter_isabella_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEQ = m.building * 11 + 3;
    if (m.kind == MODEL_WIRT_DEXTER) dx::build(mb); else isa::build(mb);
}
