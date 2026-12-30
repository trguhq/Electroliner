// The Sanitary District of Chicago's North Side Sewage Treatment Works (Howard Street and McCormick Boulevard, Niles Center;
// in service 3 October 1928; today the O'Brien Water Reclamation Plant), as it stood in June 1950 (MODEL_SEWAGE_WORKS; "model"
// in its record, data/prominent.json). The Skokie Valley line runs along the works' north side: the round tanks lie 22 to
// 27 m from the nearest track, the Pump and Blower House 330 m. The record stands at that house; the rest is laid out from it.
//  - The plan is the Cook County air photograph of 1938-39 (Illinois State Geological Survey), measured tank by tank: three
//    batteries, each a field of aeration channels 128 by 130 m, an operating gallery across its north end, and ten square
//    final settling tanks beyond that in two rows of five; twelve round tanks in a row along the north edge; south of the
//    batteries the works' buildings.
//  - The buildings' outlines and heights are the 2022 lidar surface (ISGS) and today's map where the 1938 photograph shows the
//    same building: the Pump and Blower House at the south-east (92 by 56 m, 17 m walls, towers at its corners, two monitors
//    on its roof; turned 11.4 degrees off the grid), the Grit Building west of it (45 by 47 m with a skylight), the Service
//    Building north of that with its water tower (39.5 m), and the long building with the middle tower on the works'
//    axis. The boilers' brick chimney lettered SANITARY DISTRICT, gone today, is placed from the 1938-39 photograph.
//  - Their look is the District's photographs of 1927-28 (the Pump and Blower House from the south-east on 6 September 1928;
//    the Grit Building's front; the Service Building, its tower and chimney; the towered building; the settling tanks and
//    an operating gallery): dark brick, pale terra-cotta trim, stepped crests on the piers, battlemented towers.
// What each building was called, the chimney's height, the tanks' depths and much of the detail are ESTIMATED or ASSUMED:
// docs/DATA.md says which. Detail is geometry and vertex colour only. After dark the Pump and Blower House's windows are lit
// (its machines ran round the clock) and a few elsewhere (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame in use: its origin on the ground, its own east and south
V3 C0;                          // the Pump and Blower House's middle on its ground (the record's point)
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
// a window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark
Col glass(int i, int j, double share, Col base = Col{30, 34, 38, 255}) {
    double h = hash2(977 + i * 13, j * 131 + 5), t = hash2(i * 31 + 7, j + 7);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.06 + 0.8 * t) * 255 : 255);
    return c;
}
// the frame of one part of the works: its origin (metres east and south of the Pump and Blower House's middle, and how far
// its ground lies above that house's: the ground model's own heights, the works' buildings standing on a slight rise) and how
// far its own east lies north of the map's (degrees)
void frame(double dx, double dz, double deg, double up) {
    const double a = deg * PI / 180;
    C = C0 + V3{dx, up, dz}; E = V3{m_cos(a), 0, -m_sin(a)}; S = V3{-E.z, 0, E.x};
}
// ---- colours [ESTIMATED from today's colour photographs; the photographs of 1927-28 are black and white] ----
const Col BRICK = K(0.42, 0.25, 0.20), BRICK_D = K(0.36, 0.22, 0.18), TC = K(0.80, 0.77, 0.68), STONE = K(0.70, 0.68, 0.61),
          SASH = K(0.17, 0.19, 0.18), GRAVEL = K(0.38, 0.37, 0.35), ROOFM = K(0.30, 0.33, 0.33),
          CONC = K(0.62, 0.61, 0.56), CONC_D = K(0.52, 0.51, 0.47), IRON = K(0.16, 0.16, 0.15),
          WATER = K(0.17, 0.22, 0.20), LIQUOR = K(0.40, 0.37, 0.29), FOAM = K(0.55, 0.52, 0.43);

// A wall of the works' kind: brick piers to bays about `bay` wide, a stone plinth, in each bay a pair of steel-sashed lights
// in tiers (their sills and heads in ty[]), a terra-cotta crest on each pier's head at the parapet `top`; `merlon`: a
// battlemented top (the towers). Far off: the wall, its windows as plain panes, a pale line for the trim.
void works_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double top, const double* ty, int nt, double bay, bool merlon, int id, double share) {
    const double L = s1 - s0; if (L < 0.5) return;
    const int nb = (int)m_max(1.0, m_floor(L / bay + 0.5)); const double bw = L / nb, pw = 0.9;
    Hole h[64]; int nh = 0;
    if (L > 3.2) for (int b = 0; b < nb; b++) for (int k = 0; k < nt && nh < 64; k++) if (ty[2 * k] > y0 + 0.2) h[nh++] = Hole{s0 + b * bw + pw / 2 + 0.25, s0 + (b + 1) * bw - pw / 2 - 0.25, ty[2 * k], ty[2 * k + 1]};
    holed(mb, w, s0, s1, y0 < 0.5 ? FY : y0, top, h, nh, BRICK);
    for (int i = 0; i < nh; i++) {
        window(mb, w, h[i], 0.2, bw > 3.6 ? 4 : 2, (int)m_max(2.0, (h[i].y1 - h[i].y0) / 0.9), glass(id * 151 + i, 3, share, Col{36, 42, 44, 255}), BRICK, SASH, 0.04);
        if (CLOSE) block(mb, w, h[i].s0 - 0.06, h[i].s1 + 0.06, h[i].y0 - 0.16, h[i].y0, 0, 0.08, STONE);
    }
    if (!CLOSE) { rect(mb, w, s0, s1, top - 0.35, top, 0.05, TC); if (y0 < 0.5) rect(mb, w, s0, s1, 0, 1.1, 0.05, STONE); return; }
    if (y0 < 0.5) block(mb, w, s0, s1, FY, 1.1, 0, 0.12, STONE, false);
    for (int b = 0; b <= nb; b++) {
        const double c = s0 + b * bw, a = m_max(s0, c - pw / 2), e = m_min(s1, c + pw / 2);
        block(mb, w, a, e, y0 < 0.5 ? 1.1 : y0, top - 0.2, 0, 0.22, BRICK_D, false);
        if (b > 0 && b < nb) {                                    // the stepped crest on the pier's head
            block(mb, w, c - 0.75, c + 0.75, top - 1.9, top - 1.0, 0.22, 0.3, TC); block(mb, w, c - 0.42, c + 0.42, top - 2.5, top - 1.9, 0.22, 0.3, TC);
            block(mb, w, c - 0.42, c + 0.42, top - 1.0, top + 0.25, 0.0, 0.3, TC);
        }
    }
    block(mb, w, s0, s1, top - 0.2, top, -0.4, 0.1, TC);                           // the coping
    face(mb, w.W(s0, top - 1.2, -0.4), w.W(s1, top - 1.2, -0.4), w.W(s1, top, -0.4), w.W(s0, top, -0.4), scale(BRICK, 0.8), w.n * -1.0);
    if (merlon) for (int q = 0; q * 1.9 + 0.2 < L - 0.9; q++) {
        const double c = s0 + 0.2 + q * 1.9; block(mb, w, c, c + 1.0, top, top + 0.9, -0.4, 0.06, BRICK, false); block(mb, w, c - 0.05, c + 1.05, top + 0.9, top + 1.1, -0.45, 0.12, TC);
    }
}
// a block of the works: walls of the works' kind all round the rectangle u0..u1 by v0..v1, a flat roof; `sides`: which
// walls (1 north, 2 east, 4 south, 8 west) have windows; the others stand blind against a neighbour
void works_block(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double top, const double* ty, int nt, double bay, bool merlon, unsigned sides, double share) {
    const int id = SEQ++;
    const Wall ws[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};
    for (int i = 0; i < 4; i++) works_wall(mb, ws[i], 0, ws[i].len, y0, top, ty, (sides >> i) & 1 ? nt : 0, bay, merlon, id * 4 + i, share);
    lid(mb, u0 + 0.4, u1 - 0.4, v0 + 0.4, v1 - 0.4, top - 1.2, GRAVEL);
    if (merlon && CLOSE) for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {       // the angle piers of a tower, their caps
        const double cu = a ? u1 : u0, cv = b ? v1 : v0;
        box(mb, cu - 0.75, cu + 0.75, cv - 0.75, cv + 0.75, y0 < 0.5 ? FY : y0, top + 0.6, BRICK_D, TC);
        box(mb, cu - 0.5, cu + 0.5, cv - 0.5, cv + 0.5, top + 0.6, top + 2.0, TC, TC);
    }
}
// a monitor on a roof: a long lantern with glazed sides and a low ridged roof, u0..u1 by v0..v1, from y0 to its eaves ye and ridge yr
void monitor(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double ye, double yr, int id) {
    const bool along_u = u1 - u0 > v1 - v0;
    const Wall ws[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};
    for (int i = 0; i < 4; i++) {
        const Wall& w = ws[i]; const bool lng = (i % 2 == 0) == along_u;
        rect(mb, w, 0, w.len, y0, ye, 0, ROOFM);
        if (lng) rect(mb, w, 0.6, w.len - 0.6, y0 + 0.5, ye - 0.3, 0.03, glass(id, i, 0.5, Col{44, 52, 54, 255}));
        else tri(mb, w.W(0, ye), w.W(w.len, ye), w.W(w.len / 2, yr), ROOFM, w.n);
    }
    if (along_u) { const double vm = (v0 + v1) / 2;
        face(mb, P(u0, v0, ye), P(u1, v0, ye), P(u1, vm, yr), P(u0, vm, yr), scale(ROOFM, 1.1), UP + S * -0.5); face(mb, P(u0, v1, ye), P(u1, v1, ye), P(u1, vm, yr), P(u0, vm, yr), scale(ROOFM, 0.9), UP + S * 0.5);
    } else { const double um = (u0 + u1) / 2;
        face(mb, P(u0, v0, ye), P(u0, v1, ye), P(um, v1, yr), P(um, v0, yr), scale(ROOFM, 0.9), UP + E * -0.5); face(mb, P(u1, v0, ye), P(u1, v1, ye), P(um, v1, yr), P(um, v0, yr), scale(ROOFM, 1.1), UP + E * 0.5); }
}
// a word down a wall or a chimney, one letter under another (stroke lettering, lettering.h): the top letter's foot at y, on the
// plane through o with tangent t, each letter `lean` further out than the one above (a chimney's batter)
void word_down(MeshBuilder& mb, V3 o, V3 t, V3 n, const char* word, double height, double pitch, double lean, Col c) {
    for (int k = 0; word[k]; k++) {
        if (word[k] == ' ') continue;
        double w4; const char* g = glyph(word[k], w4); const double u = height / 6; const V3 base = o + UP * (-k * pitch) + n * (k * lean);
        bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = ((g[0] - 'a') / 2.0 - w4 / 2) * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) { du /= l; dv /= l; const double th = height * 0.16, hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto Q = [&](double a, double b) { return base + t * a + UP * b; };
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n); }
            }
            pu = gu; pv = gv; have = true;
        }
    }
}

// ============================================================================================================================
// The Pump and Blower House
// ============================================================================================================================
// Its outline from today's map (OpenStreetMap way 211797349) in its own frame, u along its length (east-south-east), v across
// (south): a body 85 by 44 m, a tower at each corner, a tower block and a projecting range on each long side; the 2022 lidar
// gives the body's roof at 17 m, the corner towers 20 to 21 m, a lower block (10 m) in the south side's recess and the two
// monitors. The photograph of 6 September 1928 shows the east end and the south side's east part: three tiers of windows
// between piers, the towers battlemented, the terra-cotta doorway on the east end beside the south-east tower.
void pump_house(MeshBuilder& mb) {
    const double T3[6] = {2.4, 5.3, 6.5, 11.3, 12.4, 15.2};      // the three tiers of windows [ESTIMATED from the photograph]
    const double T1[2] = {2.2, 7.6};                             // the low block's one tier
    const double YW = 18.2, YT = 20.6, YN = 19.2;                // the body's parapet, the corner towers', the side towers' [lidar: roofs 17, 20-21, 18-19]
    // the body: its two ends between the towers, its north side's west part, its south side behind the low block
    {
        const int id = SEQ++;
        const Wall we = wall(42.4, -16.4, 42.4, 17.7), ww = wall(-42.4, 16.0, -42.4, -13.0), wn = wall(-35.6, -21.0, 11.7, -21.0), ws = wall(11.7, 14.0, -36.2, 14.0);
        works_wall(mb, we, 0, we.len, 0, YW, T3, 3, 4.8, false, id * 7 + 1, 0.55);
        works_wall(mb, ww, 0, ww.len, 0, YW, T3, 3, 4.8, false, id * 7 + 2, 0.55);
        works_wall(mb, wn, 0, wn.len, 0, YW, T3, 3, 4.8, false, id * 7 + 3, 0.55);
        works_wall(mb, ws, 0, ws.len, 9.2, YW, T3, 3, 4.8, false, id * 7 + 4, 0.55);
        lid(mb, -42.0, 42.0, -20.6, 13.6, 17.0, GRAVEL); lid(mb, 11.7, 42.0, 13.6, 24.2, 17.0, GRAVEL); lid(mb, -42.0, -36.0, 13.6, 16.5, 17.0, GRAVEL);
    }
    // the low block in the south side's recess (10 m: the lidar), its front between the south-west tower and the tower block
    {
        const int id = SEQ++; const Wall w = wall(11.7, 22.7, -36.2, 22.7);
        works_wall(mb, w, 0, w.len, 0, 10.4, T1, 1, 5.3, false, id * 7, 0.5);
        lid(mb, -36.2, 11.7, 14.0, 22.3, 9.2, GRAVEL);
    }
    // the four corner towers, the two tower blocks on the long sides, the ranges between them and the east towers
    works_block(mb, 35.6, 46.1, 17.7, 27.8, 0, YT, T3, 3, 5.0, true, 0xF, 0.5);       // south-east
    works_block(mb, 35.5, 46.1, -28.0, -16.4, 0, YT, T3, 3, 5.0, true, 0xF, 0.5);     // north-east
    works_block(mb, -46.1, -35.6, -24.8, -13.0, 0, YT, T3, 3, 5.0, true, 0xF, 0.5);   // north-west
    works_block(mb, -46.1, -36.2, 16.0, 27.5, 0, YT, T3, 3, 5.0, true, 0xF, 0.5);     // south-west
    works_block(mb, 11.7, 23.0, 22.7, 28.0, 0, YN, T3, 3, 5.4, true, 0xE, 0.5);       // the south side's tower block
    works_block(mb, 11.7, 22.8, -27.5, -21.0, 0, YN, T3, 3, 5.4, true, 0xB, 0.5);     // the north side's
    { const int id = SEQ++; const Wall a = wall(35.6, 24.6, 23.0, 24.6), b = wall(22.8, -23.9, 35.5, -23.9);
      works_wall(mb, a, 0, a.len, 0, YW, T3, 3, 4.2, false, id * 7, 0.55); works_wall(mb, b, 0, b.len, 0, YW, T3, 3, 4.2, false, id * 7 + 1, 0.55);
      lid(mb, 22.8, 35.5, -23.5, -20.6, 17.0, GRAVEL); }
    // the doorway on the east end, beside the south-east tower: a porch of pale terra cotta, a pointed arch [drawn round], lanterns
    {
        const Wall w = wall(45.6, 7.6, 45.6, 16.6);
        const Hole hd{w.len / 2 - 1.5, w.len / 2 + 1.5, 0.9, 5.2 + 1.5};
        holed(mb, w, 0, w.len, FY, 9.6, &hd, 1, TC);
        arched(mb, w, w.len / 2, 1.5, 0.9, 5.2, 0.9, Col{34, 30, 26, 255}, TC, SASH, 8);
        rect(mb, wall(42.4, 7.6, 45.6, 7.6), 0, 3.2, FY, 9.6, 0, scale(TC, 0.92)); rect(mb, wall(45.6, 16.6, 42.4, 16.6), 0, 3.2, FY, 9.6, 0, scale(TC, 0.9));
        lid(mb, 42.4, 45.6, 7.6, 16.6, 9.6, TC);
        if (CLOSE) { block(mb, w, 0, 1.1, FY, 10.6, 0, 0.3, TC, false); block(mb, w, w.len - 1.1, w.len, FY, 10.6, 0, 0.3, TC, false); block(mb, w, 2.6, w.len - 2.6, 9.6, 10.9, -0.3, 0.1, TC);
            block(mb, w, w.len / 2 - 2.6, w.len / 2 + 2.6, FY, 0.9, 0.3, 1.6, STONE); }
    }
    // the roof's two monitors (the lidar: ridges at 22 m)
    monitor(mb, -36.0, 9.0, -2.0, 8.0, 17.0, 19.6, 22.0, SEQ++);
    monitor(mb, 18.5, 30.0, -10.0, 16.0, 17.0, 19.6, 22.0, SEQ++);
    if (CLOSE) { const double fr[2] = {0.07, 0.04}, fy[2] = {YT, YT + 9.0}; lathe(mb, 40.8, 22.7, fr, fy, 2, 6, K(0.82, 0.82, 0.78)); }     // the flagpole on the south-east tower (the photograph of 1928)
}

// ============================================================================================================================
// The other buildings
// ============================================================================================================================
// The Grit Building (45 by 47 m, 8.4 m, a skylight over its middle; an annex across its north end): the lidar and the
// photograph of 19 November 1927, its front of tall windows with the influent conduit before it
void grit_building(MeshBuilder& mb) {
    const double T1[2] = {2.4, 6.4};
    works_block(mb, -22.5, 22.5, -23.5, 23.5, 0, 9.6, T1, 1, 5.0, false, 0xE, 0.25);
    works_block(mb, -28.5, 13.5, -38.5, -23.5, 0, 11.4, T1, 1, 5.2, false, 0xB, 0.25);
    box(mb, -5.0, 5.0, -5.5, 5.5, 8.4, 10.6, ROOFM, ROOFM);
    if (CLOSE) { const V3 a = P(0, 0, 12.0);
        tri(mb, P(-5, -5.5, 10.6), P(5, -5.5, 10.6), a, Col{52, 60, 62, 255}, S * -1.0 + UP); tri(mb, P(5, -5.5, 10.6), P(5, 5.5, 10.6), a, Col{58, 66, 68, 255}, E + UP);
        tri(mb, P(5, 5.5, 10.6), P(-5, 5.5, 10.6), a, Col{48, 56, 58, 255}, S + UP); tri(mb, P(-5, 5.5, 10.6), P(-5, -5.5, 10.6), a, Col{46, 54, 56, 255}, E * -1.0 + UP); }
}
// The long building with the tower on the works' axis (89 by 15 m, 10.4 m; its tower 18 by 19.5 m and 21 m: the lidar; the
// photograph of 27 December 1927: two storeys either side of a battlemented tower of three storeys of windows over an arched
// doorway of pale terra cotta, three windows wide, a flagpole on it; a low hipped roof light over the west wing)
// [its name not found]
void tower_building(MeshBuilder& mb) {
    const double T2[4] = {1.6, 4.0, 5.6, 8.2}, T4[6] = {5.6, 8.2, 10.2, 13.2, 14.8, 17.8};
    works_block(mb, -44.5, -9.0, -7.5, 7.5, 0, 11.4, T2, 2, 4.4, false, 0xD, 0.3);
    works_block(mb, 9.0, 44.5, -7.5, 7.5, 0, 11.4, T2, 2, 4.4, false, 0x7, 0.3);
    works_block(mb, -9.0, 9.0, -9.2, 10.3, 0, 21.8, T4, 3, 5.6, true, 0xF, 0.3);
    {   // the hipped roof light over the west wing
        const double a = -42.0, b = -12.0, c = -5.5, d = 5.5, ye = 10.4, yr = 12.2, in = 5.5;
        face(mb, P(a, c, ye), P(b, c, ye), P(b - in, 0, yr), P(a + in, 0, yr), scale(ROOFM, 1.15), UP + S * -0.5);
        face(mb, P(a, d, ye), P(b, d, ye), P(b - in, 0, yr), P(a + in, 0, yr), scale(ROOFM, 0.95), UP + S * 0.5);
        tri(mb, P(a, c, ye), P(a, d, ye), P(a + in, 0, yr), ROOFM, UP + E * -0.5); tri(mb, P(b, c, ye), P(b, d, ye), P(b - in, 0, yr), scale(ROOFM, 1.05), UP + E * 0.5);
    }
    const Wall w = wall(9.0, 10.3, -9.0, 10.3);                  // the doorway in the tower's south face
    if (CLOSE) { block(mb, w, 6.6, 11.4, FY, 5.2, 0.22, 0.5, TC); rect(mb, w, 7.8, 10.2, 0.0, 3.4, 0.52, Col{34, 30, 26, 255}); block(mb, w, 6.2, 11.8, 5.2, 5.7, 0.22, 0.6, TC);
        const double fr[2] = {0.07, 0.04}, fy[2] = {21.8, 31.0}; lathe(mb, 0, 0, fr, fy, 2, 6, K(0.82, 0.82, 0.78)); }
}
// The Service Building ("the boilers for plant heating, the storeroom and all trades shops": the District), from the lidar and
// the photographs of 30 June and 31 August 1927 and 3 February 1928: a block 44 by 32 m of three storeys (14.2 m to its
// parapet) with two monitors on its roof; on its south side the water tower (12 m square, 39.5 m: a steel frame carrying a
// tank of 150,000 gallons within battlemented brick walls, a belt of pale terra cotta two thirds of the way up); an east wing
// and, on the north, the lower boiler house, out of whose roof the boilers' chimney rose: a tapering brick stack with a
// flared head, lettered SANITARY DISTRICT down its length. The chimney is gone today. Its place: where its image and its
// shadow meet on the 1938 photograph, 35 m north and 5 m east of the tower, as the photograph of February 1928 also has
// it. Its height [ESTIMATED, about 175 ft]: on that photograph it stands a third higher than the tower; its shadow on the 1938
// one is over 100 m long (its tip lost at a seam) where the tower's is 82 m.
void service_building(MeshBuilder& mb) {
    const double T3[6] = {1.2, 4.6, 6.0, 8.8, 10.0, 12.4}, T1[2] = {2.0, 6.4}, TB[2] = {1.6, 5.4};
    const double TT[12] = {3.0, 6.4, 8.4, 11.6, 13.8, 18.6, 20.4, 23.6, 29.0, 32.4, 33.6, 36.0};
    works_block(mb, -23.5, 20.5, -16.0, 16.0, 0, 14.2, T3, 3, 5.0, false, 0xF, 0.3);
    works_block(mb, 20.5, 38.5, -34.0, 12.0, 0, 9.4, T1, 1, 4.8, false, 0x7, 0.25);       // the east wing
    works_block(mb, -9.5, 20.5, -36.0, -16.0, 0, 7.8, TB, 1, 5.0, false, 0x9, 0.4);       // the boiler house
    monitor(mb, -15.5, 4.5, -12.0, -6.0, 13.0, 14.6, 15.4, SEQ++); monitor(mb, -15.5, 12.5, 1.0, 7.0, 13.0, 14.6, 15.4, SEQ++);
    works_block(mb, -8.5, 3.5, 8.0, 20.0, 0, 39.6, TT, 6, 3.9, true, 0xF, 0.1);         // the water tower
    if (CLOSE) {
        const Wall ws[4] = {wall(-8.5, 8.0, 3.5, 8.0), wall(3.5, 8.0, 3.5, 20.0), wall(3.5, 20.0, -8.5, 20.0), wall(-8.5, 20.0, -8.5, 8.0)};
        for (int i = 0; i < 4; i++) {                             // its belt of pale trim, crests over it
            block(mb, ws[i], 0, ws[i].len, 25.0, 25.5, 0.22, 0.45, TC); block(mb, ws[i], 0, ws[i].len, 27.6, 28.0, 0.22, 0.4, TC);
            for (int q = 0; q < 4; q++) { const double c = ws[i].len * q / 3; block(mb, ws[i], m_max(0.0, c - 0.6), m_min(ws[i].len, c + 0.6), 25.5, 27.6, 0.22, 0.4, TC); }
        }
        const Wall w = ws[2];                                     // the doorway at its foot
        block(mb, w, w.len / 2 - 2.2, w.len / 2 + 2.2, FY, 5.4, 0.22, 0.5, TC); rect(mb, w, w.len / 2 - 1.1, w.len / 2 + 1.1, 0.0, 3.2, 0.52, Col{34, 30, 26, 255});
    }
    // the chimney
    const double cu = 2.5, cv = -21.0, HC = 53.0, R0 = 2.4, R1 = 1.4, HT = HC - 2.6;
    const double rr[7] = {R0 + 0.1, R0, R1, R1 + 0.12, R1 + 0.12, R1 + 0.3, R1 + 0.3}, yy[7] = {FY, 1.0, HT, HT + 0.1, HT + 1.2, HT + 1.7, HC};
    lathe(mb, cu, cv, rr, yy, 7, CLOSE ? 16 : 8, scale(BRICK, 1.06));
    smoke_from(P(cu, cv, HC), R1, SMOKE_POWER);
    if (CLOSE) {
        const double ct[2] = {R1 + 0.05, R1 + 0.05}, cy[2] = {HC - 0.02, HC}; lathe(mb, cu, cv, ct, cy, 2, 10, Col{18, 17, 16, 255});
        // SANITARY DISTRICT in pale brick, one letter under another over 23 m of its upper half; both photographs of 1927,
        // taken from the south-west, show the letters square on [that they faced south-west, and only that way, ESTIMATED]
        const double y0 = 45.9, pitch = 1.34, slope = (R0 - R1) / (HT - 1.0), r0 = R1 + (HT - y0) * slope, q = 0.7071;
        const V3 n = H(-q, q), t = H(q, q);                       // out to the south-west; the letters' right as read from there
        word_down(mb, P(cu, cv, y0) + n * (r0 + 0.05), t, n, "SANITARY DISTRICT", 1.05, pitch, pitch * slope, TC);
    }
}
// An operating gallery across a battery (128 by 8 m, 6.3 m: the lidar; brick, a row of windows: the photograph of 3 August 1928)
void gallery(MeshBuilder& mb, double uc) {
    const double T1[2] = {1.6, 4.2};
    works_block(mb, uc - 64, uc + 64, -4.0, 4.0, 0, 7.3, T1, 1, 6.4, false, 0xF, 0.15);
}

// ============================================================================================================================
// The tanks
// ============================================================================================================================
// The tanks' walls stand level with the lawns about them and their water 0.6 m below (the 2022 lidar surface: walls 183.6 m,
// water 183.0 m); here both are drawn 0.55 m higher than that, so that the water clears the ground model everywhere under it.
const double YT = 1.15, YW = 0.55, DEEP = 2.5;                  // a tank's walls and its water over its part's ground; how far below the footings its walls go on
// a battery's aeration tanks: a field 128 by 130 m of twenty-four channels the length of it, a wall and its walk between each
// two (the lidar: a wall every 5.33 m), the mixed liquor rolling in them [the line of froth along one side of each channel,
// over its diffusers, ASSUMED]
void aeration(MeshBuilder& mb, double uc) {
    const double u0 = uc - 64, u1 = uc + 64, v0 = 4.0, v1 = 134.0;
    const Wall ws[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};
    for (int i = 0; i < 4; i++) rect(mb, ws[i], 0, ws[i].len, FY - DEEP, YT, 0, i & 1 ? CONC_D : CONC);
    if (!CLOSE) { lid(mb, u0, u1, v0, v1, YT, CONC); lid(mb, u0 + 1.0, u1 - 1.0, v0 + 2.5, v1 - 2.5, YT + 0.03, LIQUOR); return; }
    const int n = 24; const double cw = (u1 - u0) / n, hw = 0.8;
    lid(mb, u0, u1, v0, v0 + 2.5, YT, CONC); lid(mb, u0, u1, v1 - 2.5, v1, YT, CONC);
    for (int k = 0; k <= n; k++) {
        const double c = u0 + k * cw;
        lid(mb, m_max(u0, c - hw), m_min(u1, c + hw), v0 + 2.5, v1 - 2.5, YT, k % 2 ? CONC : scale(CONC, 0.96));
        if (k == n) break;
        const double a = c + hw, b = c + cw - hw;
        lid(mb, a, b, v0 + 2.5, v1 - 2.5, YW, LIQUOR);
        lid(mb, a + 0.2, a + 0.9, v0 + 3.0, v1 - 3.0, YW + 0.02, FOAM);
        face(mb, P(a, v0 + 2.5, YW), P(a, v1 - 2.5, YW), P(a, v1 - 2.5, YT), P(a, v0 + 2.5, YT), CONC_D, E);
        face(mb, P(b, v1 - 2.5, YW), P(b, v0 + 2.5, YW), P(b, v0 + 2.5, YT), P(b, v1 - 2.5, YT), CONC_D, E * -1.0);
    }
    for (int e = 0; e < 2; e++) { const double v = e ? v1 - 2.5 : v0 + 2.5;      // the channels' ends
        face(mb, P(u0, v, YW), P(u1, v, YW), P(u1, v, YT), P(u0, v, YT), CONC_D, S * (e ? -1.0 : 1.0)); }
}
// a battery's ten square final settling tanks in two rows of five (22.4 m square at 24.8 m: the 1938 photograph), each with
// the bridge and the little house of its scraper (the photograph of 3 August 1928)
void final_tanks(MeshBuilder& mb, double uc) {
    const double yt = YT, yw = YW;
    const double u0 = uc - 62.4, u1 = uc + 62.4, v0 = -50.6, v1 = -4.0;
    const Wall ws[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};
    for (int i = 0; i < 4; i++) rect(mb, ws[i], 0, ws[i].len, FY - DEEP, yt, 0, i & 1 ? CONC_D : CONC);
    lid(mb, u0, u1, v0, v1, yt, CONC);
    for (int r = 0; r < 2; r++)
        for (int c = 0; c < 5; c++) {
            const double a = u0 + 1.2 + c * 24.8, b = a + 22.4, p = r ? -26.6 : -49.4, q = p + 21.4;
            lid(mb, a, b, p, q, CLOSE ? yw : yt + 0.03, WATER);
            if (!CLOSE) continue;
            const Wall wi[4] = {wall(a, q, b, q), wall(b, q, b, p), wall(b, p, a, p), wall(a, p, a, q)};      // the tank's own walls, facing in
            for (int i = 0; i < 4; i++) rect(mb, wi[i], 0, wi[i].len, yw, yt, 0, CONC_D);
            const double um = (a + b) / 2, vm = (p + q) / 2;
            box(mb, a, b, vm - 0.5, vm + 0.5, yt + 0.5, yt + 0.7, IRON, CONC_D);                              // the bridge
            for (int e = 0; e < 2; e++) box(mb, e ? b - 0.3 : a, e ? b : a + 0.3, vm - 0.5, vm + 0.5, yt, yt + 0.5, IRON, IRON);
            box(mb, um - 1.3, um + 1.3, vm - 1.1, vm + 1.1, yt + 0.7, yt + 3.0, K(0.55, 0.54, 0.50), ROOFM);   // the drive's house
        }
}
// a round tank (21.3 m across: the 1938 photograph): its wall a little out of the ground, the water, a centre pier and the
// bridge out to it
void round_tank(MeshBuilder& mb, double u, double v, int k) {
    const double R = 10.65, yt = YT, yw = YW; const int n = CLOSE ? 20 : 10;
    const double wr[3] = {R + 0.35, R + 0.35, R}, wy[3] = {FY - DEEP, yt, yt};
    lathe(mb, u, v, wr, wy, 3, n, CONC);
    const V3 c = P(u, v, CLOSE ? yw : yt + 0.03);
    for (int i = 0; i < n; i++) { const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n; tri(mb, c, c + H(R * m_cos(a0), R * m_sin(a0)), c + H(R * m_cos(a1), R * m_sin(a1)), WATER, UP); }
    if (!CLOSE) return;
    const double ir[2] = {R, R}, iy[2] = {yw, yt};
    { int v0 = mb.v.n, i0 = mb.io.n;
      for (int i = 0; i < n; i++) { const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
          face(mb, P(u + ir[0] * m_cos(a0), v + ir[0] * m_sin(a0), iy[0]), P(u + ir[0] * m_cos(a1), v + ir[0] * m_sin(a1), iy[0]), P(u + R * m_cos(a1), v + R * m_sin(a1), iy[1]), P(u + R * m_cos(a0), v + R * m_sin(a0), iy[1]), CONC_D, H(-m_cos((a0 + a1) / 2), -m_sin((a0 + a1) / 2))); }
      mb.smooth(v0, i0); }
    const double a = 0.5 + 1.1 * hash2(k, 7);                    // the bridge, as it happened to stand
    const double pr[2] = {0.9, 0.9}, py[2] = {yw, yt + 0.9}; lathe(mb, u, v, pr, py, 2, 8, CONC);
    bar(mb, P(u, v, yt + 0.75), P(u + (R + 0.2) * m_cos(a), v + (R + 0.2) * m_sin(a), yt + 0.75), 0.7, IRON);
}
// The outbuilding north-east of the Pump and Blower House (6 by 23 m, 4.9 and 6.6 m high: today's map, OpenStreetMap way
// 211797362, and the lidar; a roof of that outline is on the 1938 photograph), in that house's frame [what it was and how it
// looked not found: a plain brick block, ASSUMED]
void outbuilding(MeshBuilder& mb) {
    const double T1[2] = {1.4, 3.6};
    works_block(mb, 27.4, 33.45, -72.25, -60.5, 0, 7.4, T1, 1, 5.9, false, 0xB, 0.1);
    works_block(mb, 27.4, 33.45, -60.5, -49.2, 0, 5.7, T1, 1, 5.6, false, 0xE, 0.1);
}
void build(MeshBuilder& mb) {
    // (each part's place in metres east and south of the Pump and Blower House's middle, its frame turned as its outline lies on
    // the map, its ground's height over that house's from the ground model)
    frame(0, 0, -11.43, 0); pump_house(mb); outbuilding(mb);
    frame(-178.0, -12.6, 0.97, 1.2); grit_building(mb);
    frame(-418.0, -49.6, 0.68, 0.8); tower_building(mb);
    frame(-114.0, -121.1, 1.0, 0.6); service_building(mb);
    frame(-400.5, -234.1, 0.8, 0.2);
    for (int k = -1; k <= 1; k++) { gallery(mb, k * 158.0); aeration(mb, k * 158.0); final_tanks(mb, k * 158.0); }
    const double ru[12] = {-153.5, -128.5, -103.0, -77.5, -23.0, 3.0, 28.5, 54.5, 85.0, 111.0, 135.5, 161.0};
    for (int k = 0; k < 12; k++) round_tank(mb, ru[k], -63.0, k);
}
}   // namespace

void sewage_works_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C0 = c; FY = -m_max(foot, 0.6); CLOSE = close; SEQ = m.building * 11 + 3;
    build(mb);
}
