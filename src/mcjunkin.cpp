// The McJunkin Building (4520-4570 North Broadway at Wilson Avenue, Marshall & Fox, 1923; completed 1924), as it stood in
// June 1950 (MODEL_MCJUNKIN; "model" in its record, data/prominent.json): a three-storey block of shops and offices faced in
// white terra cotta, 465 ft long on Broadway's diagonal and curved round the corner into Wilson Avenue, its back of common
// brick to the Lower Wilson yard and the 'L', 31 m from our track.
//  - The plan: today's outline (the City's footprint, OpenStreetMap way 210382058) and the 2022 lidar surface (Illinois State
//    Geological Survey): the Broadway front straight for 137.5 m; a corner curved on a radius of 7.3 m; 10.5 m on Wilson
//    Avenue; 18.3 m deep for its southern two thirds, the rear wall then closing on the front to 14 m at the Wilson end; a
//    one-storey annex in a notch at the back near the south end.
//  - The Broadway front (the lidar's parapet, the National Register nomination's photograph and text): plain runs of windows
//    between projecting bays of rusticated terra cotta: a narrow one at each end, the two narrow ones that held the entrances
//    to Lower Wilson's platforms, and two wide ones, each a pair of pedimented bays about three windows between two-storey Ionic
//    pilasters, as the corner is between its two columns. A belt over the shops, an entablature with a dentilled cornice, a
//    panelled parapet raised over the projecting bays, segmental pediments with cartouches.
//  - The corner's parapet carried the name McJUNKIN (a photograph of 1955; the letters were gone by 2003).
// Heights from the lidar (the roof 12.9 m, the parapet 13.9 m, 14.3 to 14.7 m over the projecting bays) and the photographs'
// proportions; docs/DATA.md says what is ESTIMATED and what is ASSUMED. Detail is geometry and vertex colour only. After dark
// the shop windows light at dusk and some offices one by one (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "skyline.h"
#include "lettering.h"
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
// a window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark
Col glass(int i, int j, double share, Col base = Col{30, 34, 38, 255}) {
    double h = hash2(977 + i * 13, j * 131 + 5), t = hash2(i * 31 + 7, j + 7);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.06 + 0.8 * t) * 255 : 255);
    return c;
}
// ---- the plan (u out to Broadway, v along it to the south-south-east; metres from the plan's centre) ----
const double UF = 12.54;                               // the Broadway front
const double VN = -63.26, VS = 74.22;                  // the straight front's north end (where the corner's curve leaves it) and its south end
const double OU = 5.26, OV = -63.26, RC = 7.28;        // the corner's curve: its centre and radius
const double A1 = -1.1467;                             // the angle at which the curve meets the Wilson Avenue front (65.7 degrees back from Broadway's)
const double WU = -1.32, WV = -74.21;                  // the Wilson Avenue front's west end
const double CWU = OU + 2.995, CWV = OV - 6.635;       // where the curve leaves the Wilson Avenue front
// the rear wall from the Wilson Avenue end southward (the outline's corners)
const double RU[6] = {WU, -2.55, 0.13, -2.57, -5.98, -5.8}, RV[6] = {WV, -65.50, -59.48, -40.41, -15.37, VS};
// heights
const double YSH = 3.4, YSG = 4.3, YB = 4.9;           // the shop windows' heads, the sign band's, the belt course's top
const double Y2 = 5.55, Y3 = 9.0, WH = 2.2;            // the second and third storeys' sills, a window's height
const double YA = 11.5, YF = 11.85, YC = 12.35, YCT = 12.8;      // architrave, frieze, cornice and its top
const double YP = 13.9, YPB = 14.3, YPC = 14.65, YPED = 15.3;    // the parapet; over a narrow bay; over a wide one and the corner; a pediment's crown
const double RF = 12.9, YPR = 13.25;                   // the roof, the rear parapet
// ---- colours [ESTIMATED: white glazed terra cotta, greyed by the soot of 1950 (the photograph of 1955); buff common brick
// behind (a view over the yard, 1967)] ----
const Col TC = K(0.78, 0.76, 0.69), TC_L = K(0.84, 0.82, 0.75), TC_D = K(0.66, 0.64, 0.58), JOINT = K(0.50, 0.49, 0.45),
          COMMON = K(0.60, 0.51, 0.40), SASH = K(0.16, 0.17, 0.16), SHOPF = K(0.20, 0.21, 0.20), BULK = K(0.30, 0.31, 0.30),
          GRAVEL = K(0.40, 0.39, 0.37), COPE = K(0.62, 0.60, 0.55), IRON = K(0.14, 0.14, 0.13);
const Col SHOPG = Col{44, 46, 44, 255};

// a shop front in the wall between s0 and s1: plate glass over a bulkhead, a transom of small lights, lit at dusk [the shops'
// fronts of 1950 ASSUMED plain: today's are altered]
void shop(MeshBuilder& mb, const Wall& w, double s0, double s1, int id) {
    const Wall wi = set_back(w, 0.25);
    rect(mb, wi, s0, s1, FY, 0.5, 0, BULK);
    rect(mb, wi, s0, s1, 0.5, YSH, 0, glass(id, 0, 0.75, SHOPG));
    rect(mb, wi, s0, s1, YSH, YSG, 0, glass(id, 1, 0.75, Col{56, 58, 54, 255}));
    if (!CLOSE) return;
    rect(mb, wi, s0, s1, YSH - 0.06, YSH + 0.06, 0.02, SHOPF);
    for (int e = 0; e < 2; e++) { const double sc = e ? s1 : s0; face(mb, w.W(sc, FY, 0), wi.W(sc, FY), wi.W(sc, YSG), w.W(sc, YSG, 0), scale(TC, 0.8), w.t * (e ? -1.0 : 1.0)); }
    face(mb, w.W(s0, YSG, 0), w.W(s1, YSG, 0), wi.W(s1, YSG), wi.W(s0, YSG), scale(TC, 0.6), UP * -1.0);
    const double m = (s0 + s1) / 2;
    if (s1 - s0 > 3.5) { rect(mb, wi, m - 0.55, m + 0.55, 0.0, 2.3, -0.5, Col{30, 26, 22, 255}); rect(mb, wi, m - 0.6, m - 0.55, 0.5, YSH, 0.02, SHOPF); rect(mb, wi, m + 0.55, m + 0.6, 0.5, YSH, 0.02, SHOPF); }
    for (double c = s0 + 0.6; c < s1 - 0.3; c += 0.6) rect(mb, wi, c - 0.02, c + 0.02, YSH, YSG, 0.02, SHOPF);
}
// the two upper storeys' windows from s0 to s1, n of them evenly spaced: the holes, then the sashes and sills
int upper_holes(Hole* h, double s0, double s1, int n, double ww) {
    int k = 0;
    for (int i = 0; i < n; i++) { const double c = s0 + (s1 - s0) * (i + 0.5) / n; h[k++] = Hole{c - ww / 2, c + ww / 2, Y2, Y2 + WH}; h[k++] = Hole{c - ww / 2, c + ww / 2, Y3, Y3 + WH}; }
    return k;
}
void upper_glass(MeshBuilder& mb, const Wall& w, const Hole* h, int n, int id, Col wallc) {
    for (int i = 0; i < n; i++) {
        window(mb, w, h[i], 0.22, 1, 2, glass(id * 53 + i, 2, 0.24), wallc, SASH, 0.05);
        if (CLOSE) block(mb, w, h[i].s0 - 0.08, h[i].s1 + 0.08, h[i].y0 - 0.14, h[i].y0, 0, 0.08, TC_L);
    }
}
// the entablature and the parapet along a wall from s0 to s1, the wall's face d out; the parapet's top at yp
void entablature(MeshBuilder& mb, const Wall& w, double s0, double s1, double d, double yp, bool ends) {
    rect(mb, w, s0, s1, YA, YF, d + 0.04, TC_L);
    rect(mb, w, s0, s1, YF, YC, d, TC);
    if (CLOSE) {
        block(mb, w, s0 - (ends ? 0.3 : 0), s1 + (ends ? 0.3 : 0), YC + 0.2, YCT, d, d + 0.5, TC_L);          // the cornice's shelf
        rect(mb, w, s0, s1, YC, YC + 0.2, d + 0.16, TC_D);                                                    // the bed the dentils stand on
        for (double c = s0 + 0.15; c < s1 - 0.1; c += 0.42) rect(mb, w, c - 0.1, c + 0.1, YC + 0.02, YC + 0.2, d + 0.3, TC_L);
        face(mb, w.W(s0, YC + 0.2, d + 0.16), w.W(s1, YC + 0.2, d + 0.16), w.W(s1, YC + 0.2, d + 0.5), w.W(s0, YC + 0.2, d + 0.5), scale(TC, 0.62), UP * -1.0);
    } else rect(mb, w, s0, s1, YC, YCT, d + 0.4, TC_L);
    rect(mb, w, s0, s1, YCT, yp, d, TC);                                                                      // the parapet
    if (CLOSE) {
        for (double c = s0 + 0.5; c + 1.9 < s1; c += 2.6) rect(mb, w, c, c + 1.9, YCT + 0.3, YP - 0.3, d + 0.02, TC_D);      // its sunk panels
        block(mb, w, s0, s1, yp - 0.14, yp, d - 0.36, d + 0.08, COPE);
        face(mb, w.W(s0, RF, d - 0.36), w.W(s1, RF, d - 0.36), w.W(s1, yp, d - 0.36), w.W(s0, yp, d - 0.36), scale(COMMON, 0.85), w.n * -1.0);
    } else face(mb, w.W(s0, yp, d - 0.36), w.W(s1, yp, d - 0.36), w.W(s1, yp, d + 0.06), w.W(s0, yp, d + 0.06), COPE, UP);
}
// a segmental pediment over a projecting bay, a cartouche in it (the corner's, the wide bays')
void pediment(MeshBuilder& mb, const Wall& w, double s0, double s1, double d, double y0) {
    const double m = (s0 + s1) / 2, hw = (s1 - s0) / 2 - 0.15; const int n = CLOSE ? 8 : 4;
    for (int i = 0; i < n; i++) {
        const double t0 = -1 + 2.0 * i / n, t1 = -1 + 2.0 * (i + 1) / n, ya = y0 + (YPED - y0) * (1 - t0 * t0), yb = y0 + (YPED - y0) * (1 - t1 * t1);
        face(mb, w.W(m + t0 * hw, y0 - 0.05, d + 0.06), w.W(m + t1 * hw, y0 - 0.05, d + 0.06), w.W(m + t1 * hw, yb, d + 0.06), w.W(m + t0 * hw, ya, d + 0.06), TC, w.n);
        if (CLOSE) {
            face(mb, w.W(m + t0 * hw, ya, d + 0.2), w.W(m + t1 * hw, yb, d + 0.2), w.W(m + t1 * hw, yb + 0.16, d + 0.2), w.W(m + t0 * hw, ya + 0.16, d + 0.2), TC_L, w.n);
            face(mb, w.W(m + t0 * hw, ya + 0.16, d - 0.3), w.W(m + t1 * hw, yb + 0.16, d - 0.3), w.W(m + t1 * hw, yb + 0.16, d + 0.2), w.W(m + t0 * hw, ya + 0.16, d + 0.2), TC_L, UP);
        }
        face(mb, w.W(m + t0 * hw, y0 - 0.05, d - 0.3), w.W(m + t1 * hw, y0 - 0.05, d - 0.3), w.W(m + t1 * hw, yb, d - 0.3), w.W(m + t0 * hw, ya, d - 0.3), scale(COMMON, 0.85), w.n * -1.0);
    }
    if (!CLOSE) return;
    const V3 c = w.W(m, y0 + (YPED - y0) * 0.38, d + 0.2); const double r = 0.42;                     // the cartouche: a boss
    for (int i = 0; i < 8; i++) {
        const double a0 = 2 * PI * i / 8, a1 = 2 * PI * (i + 1) / 8;
        tri(mb, c, c + w.t * (r * 0.8 * m_cos(a0)) + UP * (r * m_sin(a0)), c + w.t * (r * 0.8 * m_cos(a1)) + UP * (r * m_sin(a1)), TC_L, w.n);
    }
}
// a projecting bay of rusticated terra cotta, s0 to s1, standing PJ out of the front: a window to each upper storey; under it
// a shop front or (`door`) the round-arched entrance to Lower Wilson, with a balcony to the window over it; its parapet to yp
const double PJ = 0.25;
void rusticated(MeshBuilder& mb, const Wall& w0, double s0, double s1, int id, bool door, double yp, bool ped) {
    const Wall w = set_back(w0, -PJ); const double m = (s0 + s1) / 2;
    Hole h[4]; int nh = upper_holes(h, s0, s1, 1, 1.35);
    if (door) h[nh++] = Hole{m - 1.25, m + 1.25, 0.0, 2.6 + 1.25}; else h[nh++] = Hole{s0 + 0.55, s1 - 0.55, FY, YSG};
    holed(mb, w, s0, s1, FY, YA, h, nh, TC);
    upper_glass(mb, w, h, nh - 1, id, TC);
    if (door) {
        arched(mb, w, m, 1.25, 0.0, 2.6, 0.5, Col{30, 27, 24, 255}, TC, SASH, 8);
        if (CLOSE) { seg_band(mb, w, m - 1.6, m + 1.6, 3.95, 0.45, 0.2, 0.12, TC_L); block(mb, w, m - 1.1, m + 1.1, Y2 - 0.95, Y2 - 0.14, 0, 0.45, TC_L); }      // its hood; the balcony
    } else shop(mb, w, s0 + 0.55, s1 - 0.55, id * 7 + 1);
    for (int e = 0; e < 2; e++) { const double sc = e ? s1 : s0; face(mb, w0.W(sc, FY, 0), w.W(sc, FY), w.W(sc, yp), w0.W(sc, yp, 0), scale(TC, 0.85), w0.t * (e ? 1.0 : -1.0)); }
    if (CLOSE) {
        for (double y = YB + 0.55; y < YA - 0.2; y += 0.55) {                                         // the joints of the rustication, either side of the windows
            rect(mb, w, s0, m - 0.75, y - 0.03, y + 0.03, 0.01, JOINT); rect(mb, w, m + 0.75, s1, y - 0.03, y + 0.03, 0.01, JOINT);
        }
        block(mb, w, s0, s1, YSG, YB, 0, 0.1, TC_L);
    } else rect(mb, w, s0, s1, YSG, YB, 0.06, TC_L);
    entablature(mb, w0, s0, s1, PJ, yp, false);
    if (ped) pediment(mb, w0, s0, s1, PJ, yp);
}
// a plain run of the front from s0 to s1: n windows to each upper storey, pilaster strips between them, shop fronts below
void plain(MeshBuilder& mb, const Wall& w, double s0, double s1, int n, int id) {
    Hole h[40]; int nh = upper_holes(h, s0, s1, n, 1.35);
    const int nu = nh, nsh = (n + 1) / 2; const double sw = (s1 - s0) / nsh;
    for (int i = 0; i < nsh; i++) h[nh++] = Hole{s0 + i * sw + 0.3, s0 + (i + 1) * sw - 0.3, FY, YSG};
    holed(mb, w, s0, s1, FY, YA, h, nh, TC);
    upper_glass(mb, w, h, nu, id, TC);
    for (int i = 0; i < nsh; i++) shop(mb, w, h[nu + i].s0, h[nu + i].s1, id * 7 + 2 + i);
    if (CLOSE) {
        block(mb, w, s0, s1, YSG, YB, 0, 0.1, TC_L);
        for (int i = 0; i <= n; i++) {                                                               // the strips between the windows, a drop of ornament at their heads
            const double c = s0 + (s1 - s0) * i / n; if (c - 0.2 < s0 || c + 0.2 > s1) continue;
            block(mb, w, c - 0.2, c + 0.2, YB, YA, 0, 0.06, TC_L, false);
            block(mb, w, c - 0.16, c + 0.16, Y3 + 1.2, YA - 0.1, 0.06, 0.12, TC_D, true);
        }
        for (int i = 0; i < n; i++) { const double c = s0 + (s1 - s0) * (i + 0.5) / n; rect(mb, w, c - 0.6, c + 0.6, Y2 + WH + 0.3, Y3 - 0.35, 0.02, TC_D); }      // the spandrels' panels
    } else rect(mb, w, s0, s1, YSG, YB, 0.06, TC_L);
    entablature(mb, w, s0, s1, 0, YP, false);
}
// a flat two-storey Ionic pilaster at s (or, `round`, an engaged column)
void pilaster(MeshBuilder& mb, const Wall& w, double s, bool round) {
    if (!CLOSE) { rect(mb, w, s - 0.32, s + 0.32, YB, YA, 0.2, TC_L); return; }
    if (round) {
        const V3 c = w.W(s, 0, 0.12); const double rr[6] = {0.42, 0.36, 0.33, 0.33, 0.46, 0.46}, yy[6] = {YB, YB + 0.3, YB + 0.5, YA - 0.45, YA - 0.3, YA};
        lathe(mb, dot(c - C, E), dot(c - C, S), rr, yy, 6, 10, TC_L);
    } else {
        block(mb, w, s - 0.3, s + 0.3, YB + 0.3, YA - 0.4, 0, 0.18, TC_L, false);
        block(mb, w, s - 0.38, s + 0.38, YB, YB + 0.3, 0, 0.24, TC_L); block(mb, w, s - 0.42, s + 0.42, YA - 0.4, YA, 0, 0.26, TC_L);
    }
}
// a wide projecting bay: a pedimented rusticated bay at each end, three windows between two pilasters in the middle
void wide_bay(MeshBuilder& mb, const Wall& w0, double s0, double s1, int id) {
    const double e = 2.9, a = s0 + e, b = s1 - e;
    rusticated(mb, w0, s0, a, id, false, YPC, true); rusticated(mb, w0, b, s1, id + 1, false, YPC, true);
    const Wall w = set_back(w0, -PJ);
    Hole h[8]; int nh = upper_holes(h, a, b, 3, 1.5); const int nu = nh;
    h[nh++] = Hole{a + 0.3, b - 0.3, FY, YSG};
    holed(mb, w, a, b, FY, YA, h, nh, TC);
    upper_glass(mb, w, h, nu, id + 2, TC); shop(mb, w, a + 0.3, b - 0.3, id * 7 + 5);
    if (CLOSE) { block(mb, w, a, b, YSG, YB, 0, 0.1, TC_L); for (int i = 0; i < 3; i++) { const double c = a + (b - a) * (i + 0.5) / 3; rect(mb, w, c - 0.65, c + 0.65, Y2 + WH + 0.3, Y3 - 0.35, 0.02, TC_D); } }
    else rect(mb, w, a, b, YSG, YB, 0.06, TC_L);
    pilaster(mb, w, a + (b - a) / 3, false); pilaster(mb, w, a + (b - a) * 2 / 3, false);
    entablature(mb, w0, a, b, PJ, YPC, false);
}
// one letter standing on a wall's face (stroke lettering, lettering.h): its foot's middle at o, running along t
void letter(MeshBuilder& mb, V3 o, V3 t, V3 n, char ch, double height, double th, Col c) {
    double w4; const char* g = glyph(ch, w4); const double u = height / 6;
    bool have = false; double pu = 0, pv = 0;
    for (; *g; g += (*g == ' ' ? 1 : 2)) {
        if (*g == ' ') { have = false; continue; }
        const double gu = ((g[0] - 'a') / 2.0 - w4 / 2) * u, gv = (g[1] - 'a') / 2.0 * u;
        if (have) {
            double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
            if (l > 1e-6) {
                du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                auto Q = [&](double a, double b) { return o + t * a + UP * b; };
                face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n);
            }
        }
        pu = gu; pv = gv; have = true;
    }
}

// The corner: three facets round the curve, a window to each storey in each, an engaged Ionic column at the two joints; the
// entablature and the parapet swept round the true curve, the name on the parapet
V3 arc(double a, double r, double y) { return P(OU + r * m_cos(a), OV + r * m_sin(a), y); }
void corner(MeshBuilder& mb, int id) {
    for (int j = 0; j < 3; j++) {
        const double a0 = A1 * (1 - j / 3.0), a1 = A1 * (1 - (j + 1) / 3.0);
        const Wall w = wall(OU + RC * m_cos(a0), OV + RC * m_sin(a0), OU + RC * m_cos(a1), OV + RC * m_sin(a1));
        Hole h[3]; int nh = upper_holes(h, 0, w.len, 1, 1.6); h[nh++] = Hole{0.25, w.len - 0.25, FY, YSG};
        holed(mb, w, 0, w.len, FY, YA, h, nh, TC);
        upper_glass(mb, w, h, 2, id + j, TC); shop(mb, w, 0.25, w.len - 0.25, id * 7 + j);
        if (CLOSE) { block(mb, w, 0, w.len, YSG, YB, 0, 0.1, TC_L); rect(mb, w, w.len / 2 - 0.7, w.len / 2 + 0.7, Y2 + WH + 0.3, Y3 - 0.35, 0.02, TC_D); }
        else rect(mb, w, 0, w.len, YSG, YB, 0.06, TC_L);
        if (j > 0) pilaster(mb, w, 0.0, true);
    }
    const int n = CLOSE ? 12 : 6;
    for (int i = 0; i < n; i++) {
        const double a0 = A1 * (1 - (double)i / n), a1 = A1 * (1 - (double)(i + 1) / n), am = (a0 + a1) / 2;
        const V3 out = H(m_cos(am), m_sin(am));
        face(mb, arc(a0, RC + 0.04, YA), arc(a1, RC + 0.04, YA), arc(a1, RC + 0.04, YC), arc(a0, RC + 0.04, YC), i % 2 ? TC : TC_L, out);
        face(mb, arc(a0, RC + 0.5, YC + 0.2), arc(a1, RC + 0.5, YC + 0.2), arc(a1, RC + 0.5, YCT), arc(a0, RC + 0.5, YCT), TC_L, out);
        face(mb, arc(a0, RC, YCT), arc(a1, RC, YCT), arc(a1, RC + 0.5, YCT), arc(a0, RC + 0.5, YCT), TC_L, UP);
        face(mb, arc(a0, RC, YC + 0.2), arc(a1, RC, YC + 0.2), arc(a1, RC + 0.5, YC + 0.2), arc(a0, RC + 0.5, YC + 0.2), scale(TC, 0.62), UP * -1.0);
        face(mb, arc(a0, RC, YCT), arc(a1, RC, YCT), arc(a1, RC, YPC), arc(a0, RC, YPC), TC, out);                       // the parapet's panel
        face(mb, arc(a0, RC - 0.36, RF), arc(a1, RC - 0.36, RF), arc(a1, RC - 0.36, YPC), arc(a0, RC - 0.36, YPC), scale(COMMON, 0.85), out * -1.0);
        face(mb, arc(a0, RC - 0.4, YPC), arc(a1, RC - 0.4, YPC), arc(a1, RC + 0.08, YPC), arc(a0, RC + 0.08, YPC), COPE, UP);
        if (CLOSE) face(mb, arc(a0, RC + 0.08, YPC - 0.14), arc(a1, RC + 0.08, YPC - 0.14), arc(a1, RC + 0.08, YPC), arc(a0, RC + 0.08, YPC), COPE, out);
    }
    if (CLOSE) {                                                 // McJUNKIN, as the photograph of 1955 has it: a small raised c
        const char* word = "MCJUNKIN"; const double pitch = 0.6, r = RC + 0.03;
        for (int k = 0; k < 8; k++) {
            const double a = A1 / 2 - (k - 3.5) * pitch / r;                  // (read from the Broadway side round to Wilson Avenue)
            const V3 t = H(m_sin(a), -m_cos(a)), nn = H(m_cos(a), m_sin(a));
            const bool small = k == 1;
            letter(mb, arc(a, r, YCT + 0.55 + (small ? 0.2 : 0)), t, nn, word[k], small ? 0.36 : 0.56, 0.07, K(0.16, 0.15, 0.14));
        }
        const double fr[2] = {0.07, 0.04}, fy[2] = {RF, 24.5};       // the flagpole over the corner (the photographs of 1955 and 2003)
        lathe(mb, OU + 2.2, OV - 2.2, fr, fy, 2, 6, K(0.80, 0.80, 0.77));
    }
}
// the rear walls of common brick: a window to each bay of the two upper storeys, doors and windows below [their places
// ASSUMED; the back is not on any photograph found but a distant one of 1967]
void rear(MeshBuilder& mb, int id) {
    for (int k = 5; k > 0; k--) {
        const Wall w = wall(RU[k], RV[k], RU[k - 1], RV[k - 1]);
        const int nb = (int)(w.len / 3.3);
        if (nb < 1) { rect(mb, w, 0, w.len, FY, YPR, 0, COMMON); continue; }
        Hole h[120]; int nh = 0; const double bw = w.len / nb;
        for (int i = 0; i < nb; i++) {
            const double c = (i + 0.5) * bw;
            h[nh++] = Hole{c - 0.6, c + 0.6, Y2 - 0.1, Y2 + 1.9}; h[nh++] = Hole{c - 0.6, c + 0.6, Y3 - 0.1, Y3 + 1.9};
            if (i % 3 == 1) h[nh++] = Hole{c - 0.55, c + 0.55, 0.0, 2.3}; else if (i % 3 == 0) h[nh++] = Hole{c - 0.6, c + 0.6, 1.4, 3.0};
        }
        holed(mb, w, 0, w.len, FY, YPR, h, nh, COMMON);
        for (int i = 0; i < nh; i++) {
            const bool door = h[i].y0 < 0.1;
            window(mb, w, h[i], door ? 0.25 : 0.18, 1, door ? 1 : 2, door ? Col{38, 32, 27, 255} : glass(id * 131 + k * 300 + i, 5, 0.2), COMMON, SASH, door ? 0.0 : 0.045);
        }
        if (CLOSE) block(mb, w, 0, w.len, YPR - 0.12, YPR, -0.3, 0.06, COPE); else rect(mb, w, 0, w.len, YPR - 0.12, YPR, 0.05, COPE);
        face(mb, w.W(0, RF, -0.3), w.W(w.len, RF, -0.3), w.W(w.len, YPR, -0.3), w.W(0, YPR, -0.3), scale(COMMON, 0.8), w.n * -1.0);
    }
    // the south end, against the next building on Broadway: blind
    const Wall ws = wall(UF, VS, RU[5], VS);
    rect(mb, ws, 0, ws.len, FY, YP, 0, COMMON);
    if (CLOSE) block(mb, ws, 0, ws.len, YP - 0.12, YP, -0.3, 0.06, COPE);
    // the one-storey annex in the notch behind (the outline and the lidar; a small roof on the 1938 air photograph)
    box(mb, -12.5, RU[5], 53.0, 60.8, FY, 3.8, COMMON, GRAVEL);
}
void roof(MeshBuilder& mb) {
    // tar and gravel: strips between the rear wall and the front, a fan about the corner
    for (int k = 2; k < 5; k++) face(mb, P(RU[k], RV[k], RF), P(UF - 0.3, RV[k], RF), P(UF - 0.3, RV[k + 1], RF), P(RU[k + 1], RV[k + 1], RF), GRAVEL, UP);
    const V3 c = P(5.0, -64.5, RF);
    V3 rim[24]; int n = 0;
    rim[n++] = P(RU[2], RV[2], RF); rim[n++] = P(RU[1], RV[1], RF); rim[n++] = P(WU, WV, RF);
    for (int i = 0; i <= 6; i++) rim[n++] = arc(A1 * (1 - i / 6.0), RC - 0.3, RF);
    rim[n++] = P(UF - 0.3, RV[2], RF);
    for (int i = 0; i + 1 < n; i++) tri(mb, c, rim[i], rim[i + 1], GRAVEL, UP);
    tri(mb, c, rim[n - 1], rim[0], GRAVEL, UP);
    // the chimney (the lidar's one tall point on the roof, 18 m; a stack's long shadow on the 1938 air photograph)
    box(mb, 0.7, 1.9, -6.2, -5.0, RF, 18.0, scale(COMMON, 0.9), Col{22, 20, 19, 255}); smoke_from(P(1.3, -5.6, 18.0), 0.50, SMOKE_BOILER);
    if (CLOSE) for (int k = 0; k < 4; k++) box(mb, 2.0 + (k % 2) * 4.0, 3.6 + (k % 2) * 4.0, -45.0 + k * 31.0, -43.0 + k * 31.0, RF, RF + 0.9, K(0.50, 0.50, 0.49), K(0.36, 0.37, 0.38));     // skylights [ASSUMED]
}
void build(MeshBuilder& mb, int id) {
    // Wilson Avenue: the end bay, two windows, the pedimented bay beside the corner
    const Wall ww = wall(WU, WV, CWU, CWV);
    const double L1 = ww.len;
    rusticated(mb, ww, 0, 2.6, id + 1, false, YPB, false);
    plain(mb, ww, 2.6, L1 - 2.9, 2, id + 2);
    rusticated(mb, ww, L1 - 2.9, L1, id + 3, false, YPC, true);
    corner(mb, id + 5);
    // Broadway, from the corner south (the lidar's parapet gives the bays' places and widths)
    const Wall wb = wall(UF, VN, UF, VS);
    rusticated(mb, wb, 0, 3.7, id + 10, false, YPC, true);
    plain(mb, wb, 3.7, 19.4, 6, id + 11);
    rusticated(mb, wb, 19.4, 24.4, id + 12, true, YPB, false);       // the north entrance to Lower Wilson
    plain(mb, wb, 24.4, 45.4, 8, id + 13);
    wide_bay(mb, wb, 45.4, 59.5, id + 14);
    plain(mb, wb, 59.5, 79.9, 8, id + 18);
    rusticated(mb, wb, 79.9, 84.9, id + 19, true, YPB, false);       // the south entrance
    plain(mb, wb, 84.9, 104.9, 8, id + 20);
    wide_bay(mb, wb, 104.9, 119.5, id + 21);
    plain(mb, wb, 119.5, 134.4, 6, id + 25);
    rusticated(mb, wb, 134.4, wb.len, id + 26, false, YPB, false);
    rear(mb, id + 30);
    roof(mb);
}
}   // namespace

void mcjunkin_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEQ = m.building * 11 + 3;
    build(mb, m.building * 17);
}
