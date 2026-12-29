// The Broadway Armory (built in 1916 as the Chicago Arena ice rink, Carpenter & Weldon architects) at 5917 N. Broadway, as it
// stood in June 1950 (MODEL_BROADWAY_ARMORY; "model" in its record, data/prominent.json): the Illinois National Guard's armory
// on the east side of Broadway south of Thorndale Avenue, its back to the 'L' embankment, the south end of Thorndale's platform
// opposite its north end.
//  - The head-house on Broadway: the entrance pavilion of cream stone, a round arch of glass over the doors under an
//    entablature, an attic and a crest with a little dome, two flagpoles behind it; the north block (its rooms over the rink's
//    north end) with a bay of red brick beside the pavilion; south of it the two-storey range of red brick along Broadway, its
//    upper windows round-headed, a stone belt course, and a crenellated parapet.
//  - The drill hall (the rink of 300 by 115 ft): brick walls on piers, a strip of clerestory windows over the range's lean-to
//    roof, tall windows over the aisle along its east side, and a long low-pitched roof on steel trusses, their lines showing on
//    the roofing as the air photograph of 1938 shows them.
//  - On the 'L' side: the aisle, a one-storey annex, a shed and a walled yard, between the hall and the alley at the foot of the
//    embankment.
// From the photographs of 1917 and 1920 (Chicago History Museum), 1938 (the roller rink's) and 1985-2011, the Chicago Park
// District's history, the 1938-39 air photograph, today's orthophotograph and the City's footprint (OpenStreetMap way 192993421).
// Heights are ESTIMATED from the photographs' proportions; docs/DATA.md says what is ESTIMATED and what is ASSUMED. Detail is
// geometry and vertex colour only. After dark a few rooms light one by one (an opaque vertex's alpha is a lamp's threshold,
// gfx.h), the lobby behind the great arch and the lanterns beside it at dusk; nothing is floodlit.
#include "skyline.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, merlon and pier; far off: the masses and the rows of windows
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
// a slim upright post of square section w, centred at (u, v), from y0 to y1
void post(MeshBuilder& mb, double u, double v, double w, double y0, double y1, Col c) {
    const double h = w / 2;
    face(mb, P(u - h, v - h, y0), P(u + h, v - h, y0), P(u + h, v - h, y1), P(u - h, v - h, y1), scale(c, 0.92), S * -1.0);
    face(mb, P(u - h, v + h, y0), P(u + h, v + h, y0), P(u + h, v + h, y1), P(u - h, v + h, y1), scale(c, 0.86), S);
    face(mb, P(u - h, v - h, y0), P(u - h, v + h, y0), P(u - h, v + h, y1), P(u - h, v - h, y1), scale(c, 0.80), E * -1.0);
    face(mb, P(u + h, v - h, y0), P(u + h, v + h, y0), P(u + h, v + h, y1), P(u + h, v - h, y1), c, E);
}
// a level face over the rectangle u0..u1 by v0..v1 at y
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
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
    double ys[160]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 160) ys[m++] = y; };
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
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col bar, double b = 0.05) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, 0.04, g); return; }
    face(mb, w.W(h.s0, h.y0, -in), w.W(h.s1, h.y0, -in), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), g, w.n);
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
}
// glass in a round-headed opening (sc +- r from its sill y0 up to its springing ys, a half circle over that) `in` behind the
// wall's face: the reveals and the soffit of the head, `nc` lights across, transoms at tr[], the springing's bar; far off the
// glass on the wall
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

// a round boss on a wall at (s, y), radius r, standing d out of it: its face and its rim
void boss(MeshBuilder& mb, const Wall& w, double s, double y, double r, double d, Col c, int n = 10) {
    for (int i = 0; i < n; i++) {
        const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        tri(mb, w.W(s, y, d), w.W(s + r * m_cos(a0), y + r * m_sin(a0), d), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d), c, w.n);
        face(mb, w.W(s + r * m_cos(a0), y + r * m_sin(a0), 0), w.W(s + r * m_cos(a1), y + r * m_sin(a1), 0), w.W(s + r * m_cos(a1), y + r * m_sin(a1), d),
             w.W(s + r * m_cos(a0), y + r * m_sin(a0), d), scale(c, 0.8), w.t * m_cos((a0 + a1) / 2) + UP * m_sin((a0 + a1) / 2));
    }
}

// ---- the plan (u east, v south along Broadway's grid, metres from the record's point) ----
// From the City's footprint (OpenStreetMap way 192993421), today's orthophotograph and the air photograph of 1938: the range's
// front on Broadway, the hall's walls, the north block's and the aisle's, the annex's along the alley.
const double UW = -35.2, UPF = -35.8, UPB = -33.0;     // the range's front on Broadway; the entrance pavilion's face and back
const double UH0 = -29.8, UH1 = 9.0, UHM = (UH0 + UH1) / 2;     // the hall's west and east walls, its ridge
const double UNB = 10.6, UA = 15.4, UX = 35.0;         // the north block's east wall; the aisle's; the annex's and yard's on the alley
const double VN = -54.9, VNB = -40.7, VS = 54.9;       // the north block's north wall and its south side (the hall's north wall); the hall's south wall
const double VP0 = -50.6, VP1 = -39.6;                 // the pavilion
const double VRS = 52.35;                              // the range's south end
const double VA0 = -24.6, VA1 = 51.8;                  // the aisle's ends (the annex's north wall in line with its north end)
const double BAY = (VS - VNB) / 16;                    // the hall's bays: sixteen of 5.98 m (the trusses' lines on the 1938 photograph)
// heights [ESTIMATED]
const double YBELT = 4.6, YCOR = 9.3, YPAR = 10.3;     // the range: its belt course, the cornice band under the parapet, the parapet
const double YNB = 11.2, YNBP = 11.5;                  // the north block's roof and parapet
const double YPV = 11.6;                               // the pavilion's top
const double YRF0 = 9.5, YRF1 = 11.6;                  // the range's lean-to roof, at its front and against the hall
const double YE = 13.6, YR = 17.6;                     // the hall's eaves and ridge
const double YA = 7.0, YAR = 8.0;                      // the aisle's walls, its roof against the hall
const double YX = 4.9, YB = 4.1;                       // the annex's roof; the shed's
double vk(int k) { return VNB + k * BAY; }             // the hall's k-th truss line
double roof_y(double u) { return u < UHM ? YE + (YR - YE) * (u - UH0) / (UHM - UH0) : YE + (YR - YE) * (UH1 - u) / (UH1 - UHM); }
double lean_y(double u) { return YRF0 + (YRF1 - YRF0) * (u - (UW + 0.25)) / (UH0 - (UW + 0.25)); }     // the range's roof

// ---- colours [the shades ESTIMATED from the photographs; soot of 1950 ASSUMED] ----
const Col BRICK = K(0.50, 0.27, 0.21),     // the red brick of the Broadway fronts
          COMMON = K(0.45, 0.32, 0.25),    // the browner brick of the north block's north face, the hall and the annexes
          STONE = K(0.79, 0.75, 0.64),     // the pavilion's cream stone, the belt courses and copings
          STONE_L = K(0.84, 0.80, 0.69),
          GRANITE = K(0.52, 0.51, 0.49),
          ROOF = K(0.25, 0.24, 0.23),      // the hall's and aisle's roofing: dark on the 1938 photograph
          ROOF_RIB = K(0.31, 0.30, 0.28),
          GRAVEL = K(0.53, 0.51, 0.47),    // the range's, the north block's and the annexes' roofs: light on the 1938 photograph
          SASH = K(0.80, 0.78, 0.71),      // painted wooden sash on Broadway
          STEEL = K(0.27, 0.28, 0.27),     // steel sash in the hall and the annexes
          DOOR = K(0.27, 0.19, 0.13), IRON = K(0.16, 0.16, 0.15), GOLD = K(0.70, 0.58, 0.30);
const Col LAMP = rgb(0.98, 0.91, 0.72, 0.0);  // a lantern: lit at dusk
int SEQ = 0;
// a window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark
Col glass(int i, int j, double share, Col base = Col{30, 34, 38, 255}) {
    double h = hash2(977 + i * 13, j * 131 + 5), t = hash2(i * 31 + 7, j + 7);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.06 + 0.8 * t) * 255 : 255);
    return c;
}
Col hall_glass(int i, int j, double share) { return glass(i, j, share, Col{40, 45, 47, 255}); }      // (steel sash, much glass: a paler pane)
// the drill hall is one room, 300 ft by 115: its windows light together (skyline.h, room_lamp; lit every night, ASSUMED: it was in use of an evening)
Col rink_glass(int i, int j) { Col c = hall_glass(i, j, 0); c.a = room_lamp(977001, 1.0); return c; }

// ============================================================================================================================
// The head-house: the range along Broadway, the entrance pavilion, the north block
// ============================================================================================================================
// The range's front: fifteen bays from the pavilion to its south end [counted on the photographs of 1920, 2001 and 2009: 14 to
// 16 seen], each a round-headed window upstairs and a window or (every fourth) a door below; a stone plinth, the belt course
// under the upper windows' sills, the cornice band, the parapet and its merlons, two to a bay
void range(MeshBuilder& mb) {
    const Wall w = wall(UW, VRS, UW, VP1);                       // faces west; s runs north from the range's south end
    const double L = w.len; const int nb = 15; const double bw = L / nb; const int id = SEQ++;
    const double r = 0.75, y0u = 5.6, ysu = 7.65;                // the upper windows: sill, springing [ESTIMATED]
    Hole h[40]; int nh = 0; bool door[16];
    for (int j = 0; j < nb; j++) {
        const double sc = L - (j + 0.5) * bw;                    // (the bays counted from the pavilion)
        door[j] = j % 4 == 3;
        h[nh++] = Hole{sc - r, sc + r, y0u, ysu + r};
        h[nh++] = door[j] ? Hole{sc - 0.9, sc + 0.9, 0.0, 3.0} : Hole{sc - 0.8, sc + 0.8, 1.1, 3.5};
    }
    holed(mb, w, 0, L, FY, YPAR, h, nh, BRICK);
    const double tr[1] = {6.3};
    for (int j = 0; j < nb; j++) {
        const double sc = L - (j + 0.5) * bw;
        arched(mb, w, sc, r, y0u, ysu, 0.22, glass(id * 40 + j, 2, 0.30), BRICK, SASH, 2, tr, 1, 8);
        if (CLOSE) {
            arch_spandrels(mb, w, sc, r, ysu, sc - r, sc + r, ysu + r, 0, BRICK, 8);
            arch_band(mb, w, sc, ysu, r, r + 0.24, 0.04, scale(BRICK, 0.9), 8);                // the arch's header course
            block(mb, w, sc - 0.13, sc + 0.13, ysu + r - 0.05, ysu + r + 0.32, 0, 0.08, STONE);  // its keystone
            block(mb, w, sc - r - 0.12, sc + r + 0.12, y0u - 0.16, y0u, 0, 0.1, STONE);        // the sill
        }
        const Hole& lo = h[j * 2 + 1];
        if (door[j]) {                                           // a door: two leaves, a transom; a stone surround [ASSUMED]
            window(mb, w, lo, 0.3, 2, 1, glass(id * 40 + j, 1, 0.5, Col{36, 30, 26, 255}), BRICK, DOOR, 0.07);
            if (CLOSE) {
                rect(mb, w, lo.s0, lo.s1, 0.0, 1.1, -0.27, DOOR);                               // the leaves' lower panels
                rect(mb, w, lo.s0, lo.s1, 2.3, 2.4, -0.27, DOOR);                               // the transom bar
                block(mb, w, lo.s0 - 0.3, lo.s0, 0.0, 3.0, 0, 0.1, STONE); block(mb, w, lo.s1, lo.s1 + 0.3, 0.0, 3.0, 0, 0.1, STONE);
                block(mb, w, lo.s0 - 0.38, lo.s1 + 0.38, 3.0, 3.45, 0, 0.14, STONE);
            }
        } else {
            window(mb, w, lo, 0.2, 2, 2, glass(id * 40 + j, 1, 0.30), BRICK, SASH, 0.045);
            if (CLOSE) {
                block(mb, w, lo.s0 - 0.1, lo.s1 + 0.1, lo.y0 - 0.15, lo.y0, 0, 0.1, STONE);    // the sill and the lintel
                block(mb, w, lo.s0 - 0.12, lo.s1 + 0.12, lo.y1, lo.y1 + 0.3, 0, 0.06, STONE);
            }
        }
    }
    if (!CLOSE) {                                                // far off: the merlons' faces and tops, the cornice band
        rect(mb, w, 0, L, YCOR, YCOR + 0.3, 0.12, STONE); rect(mb, w, 0, L, YBELT, YBELT + 0.3, 0.1, STONE);
        for (int j = 0; j < nb; j++)
            for (int e = -1; e <= 1; e += 2) {
                const double m = L - (j + 0.5) * bw + e * bw / 4;
                rect(mb, w, m - 0.55, m + 0.55, YPAR, YPAR + 0.7, 0, BRICK);
            }
        return;
    }
    // the plinth, broken by the doors; the belt course; the corbels under the cornice band [ASSUMED from the band's shadow on the
    // photographs]; the cornice band; the coping; the merlons
    for (double c = 0.35; c < L - 0.3; c += 0.6) block(mb, w, c - 0.13, c + 0.13, YCOR - 0.28, YCOR, 0, 0.11, scale(BRICK, 0.94));
    double s = 0;
    for (int j = nb - 1; j >= 0; j--) {
        if (!door[j]) continue;
        const Hole& lo = h[j * 2 + 1];
        if (lo.s0 - 0.3 > s) block(mb, w, s, lo.s0 - 0.3, FY, 0.6, 0, 0.08, GRANITE, false);
        s = lo.s1 + 0.3;
    }
    block(mb, w, s, L - 0.02, FY, 0.6, 0, 0.08, GRANITE, false);
    block(mb, w, 0, L - 0.02, YBELT, YBELT + 0.3, 0, 0.12, STONE);
    block(mb, w, 0, L - 0.02, YCOR, YCOR + 0.3, 0, 0.18, STONE);
    block(mb, w, 0, L - 0.02, YPAR, YPAR + 0.15, -0.35, 0.08, STONE);
    for (int j = 0; j < nb; j++)
        for (int e = -1; e <= 1; e += 2) {
            const double m = L - (j + 0.5) * bw + e * bw / 4;
            block(mb, w, m - 0.55, m + 0.55, YPAR + 0.15, YPAR + 0.7, -0.32, 0.0, BRICK, false);
            block(mb, w, m - 0.62, m + 0.62, YPAR + 0.7, YPAR + 0.82, -0.38, 0.06, STONE);
        }
}
// the range's south end, its lean-to roof
void range_back(MeshBuilder& mb) {
    // the south end (it faces the gap before the next building south): plain brick to the parapet and up the roof's rake
    const Wall w = wall(UH0, VRS, UW, VRS);                     // faces south; s runs west from the hall's wall
    const double L = w.len, sr = UH0 - (UW + 0.25);             // (s of the roof's front edge: 0.25 m behind the front)
    rect(mb, w, 0, L, FY, YPAR, 0, BRICK);
    tri(mb, w.W(0, YPAR), w.W(sr * (YRF1 + 0.3 - YPAR) / (YRF1 + 0.3 - YRF0 - 0.3), YPAR), w.W(0, YRF1 + 0.3), BRICK, w.n);
    if (CLOSE) {
        block(mb, w, 0.02, L, YBELT, YBELT + 0.3, 0, 0.12, STONE); block(mb, w, 0.02, L, YCOR, YCOR + 0.3, 0, 0.18, STONE);     // (short of the hall's wall)
        const Hole hh[2] = {{1.6, 3.2, 1.1, 3.5}, {1.7, 3.1, 5.6, 8.1}};
        for (int k = 0; k < 2; k++) {
            window(mb, w, hh[k], 0.2, 2, 2, glass(700 + k, 3, 0.2), BRICK, SASH, 0.045);
            block(mb, w, hh[k].s0 - 0.1, hh[k].s1 + 0.1, hh[k].y0 - 0.15, hh[k].y0, 0.02, 0.1, STONE);
        }
    }
    // the lean-to roof over the range, from behind the front's parapet up to the hall's wall: tarred gravel, light on the 1938
    // photograph; its north end against the north block
    face(mb, P(UW + 0.25, VNB, YRF0), P(UW + 0.25, VRS, YRF0), P(UH0, VRS, YRF1), P(UH0, VNB, YRF1), GRAVEL, UP + E * -((YRF1 - YRF0) / (UH0 - UW - 0.25)));
}
// The entrance pavilion: cream stone, two broad piers either side of a round arch filled with glass over the doors, an impost band,
// an entablature over the arch, an attic and its cap; on top a crest (a pedestal, an aedicule with a niche, a little dome and a
// finial) and the two flagpoles behind it; lanterns on the piers [their places from the photographs of 1920 and 2009; ASSUMED
// as they stood in 1950]
void pavilion(MeshBuilder& mb) {
    const Wall w = wall(UPF, VP1, UPF, VP0);                     // faces west; s runs north from its south edge
    const double L = w.len, sc = L / 2, r = 2.7, ys = 5.1, vc = (VP0 + VP1) / 2, uc = UPF + 1.45;
    const Hole hole{sc - r, sc + r, 0.0, ys + r};
    holed(mb, w, 0, L, FY, 11.3, &hole, 1, STONE);
    // the opening: a screen of glass and doors 0.6 m in, the fanlight over its transoms; the lobby lit behind it at dusk
    const Col lobby = Col{44, 40, 33, (u8)(0.04 * 255)};
    const double tr[2] = {2.7, 4.4};
    arched(mb, w, sc, r, 0.0, ys, 0.6, lobby, STONE, SASH, 6, tr, 2, 14);     // (its bars painted light, as the photograph of 1920 shows them)
    if (CLOSE) {
        arch_spandrels(mb, w, sc, r, ys, sc - r, sc + r, ys + r, 0, STONE, 14);
        for (int k = 1; k <= 5; k++) {                           // the fanlight's radiating bars and its inner ring
            const double a = PI * k / 6, ca = m_cos(a), sa = m_sin(a);
            const V3 p0 = w.W(sc + 0.9 * ca, ys + 0.9 * sa, -0.56), p1 = w.W(sc + r * ca, ys + r * sa, -0.56), o = (w.t * -sa + UP * ca) * 0.05;
            face(mb, p0 - o, p1 - o, p1 + o, p0 + o, SASH, w.n);
        }
        for (int i = 0; i < 8; i++) {
            const double a0 = PI * i / 8, a1 = PI * (i + 1) / 8;
            face(mb, w.W(sc + 0.84 * m_cos(a0), ys + 0.84 * m_sin(a0), -0.56), w.W(sc + 0.84 * m_cos(a1), ys + 0.84 * m_sin(a1), -0.56),
                 w.W(sc + 0.96 * m_cos(a1), ys + 0.96 * m_sin(a1), -0.56), w.W(sc + 0.96 * m_cos(a0), ys + 0.96 * m_sin(a0), -0.56), SASH, w.n);
        }
        for (int k = 0; k < 6; k++) rect(mb, w, sc - r + 0.9 * k + 0.08, sc - r + 0.9 * (k + 1) - 0.08, 0.0, 0.9, -0.56, DOOR);     // the doors' kick panels
        // the archivolt and its keystone, the impost band, the plinth, the entablature, the attic's panel and cap
        arch_band(mb, w, sc, ys, r, r + 0.55, 0.12, STONE_L, 14);
        for (int i = 0; i < 14; i++) {                           // (the archivolt's outer edge)
            const double a0 = PI * (1 - (double)i / 14), a1 = PI * (1 - (double)(i + 1) / 14), rr = r + 0.55;
            face(mb, w.W(sc + rr * m_cos(a0), ys + rr * m_sin(a0), 0), w.W(sc + rr * m_cos(a1), ys + rr * m_sin(a1), 0),
                 w.W(sc + rr * m_cos(a1), ys + rr * m_sin(a1), 0.12), w.W(sc + rr * m_cos(a0), ys + rr * m_sin(a0), 0.12), scale(STONE_L, 0.85),
                 w.t * m_cos((a0 + a1) / 2) + UP * m_sin((a0 + a1) / 2));
        }
        block(mb, w, sc - 0.36, sc + 0.36, ys + r - 0.15, ys + r + 0.75, 0, 0.22, STONE_L);
        for (int e = -1; e <= 1; e += 2) boss(mb, w, sc + e * (r + 1.35), 7.55, 0.42, 0.1, STONE_L);     // the roundels in the spandrels
        block(mb, w, 0, sc - r - 0.55, YBELT, ys, 0, 0.15, STONE_L); block(mb, w, sc + r + 0.55, L, YBELT, ys, 0, 0.15, STONE_L);
        block(mb, w, 0, sc - r, FY, 0.7, 0, 0.1, GRANITE, false); block(mb, w, sc + r, L, FY, 0.7, 0, 0.1, GRANITE, false);
        block(mb, w, -0.05, L + 0.05, 8.6, 9.2, 0, 0.2, STONE);
        block(mb, w, -0.2, L + 0.2, 9.2, 9.55, 0, 0.45, STONE_L);
        block(mb, w, 2.1, L - 2.1, 9.95, 10.95, 0, 0.06, STONE_L);
        for (int e = 0; e < 2; e++) {                            // the piers' edges, a step proud of the face
            const double a = e ? L - 0.55 : 0.0;
            block(mb, w, a, a + 0.55, 0.7, 8.6, 0, 0.08, STONE_L, false);
        }
        // the lanterns on brackets on the piers [ASSUMED]
        for (int e = -1; e <= 1; e += 2) {
            const double s = sc + e * (r + 1.3);
            block(mb, w, s - 0.05, s + 0.05, 3.55, 3.65, 0, 0.45, IRON);
            const V3 c0 = w.W(s, 3.25, 0.45); const double hw = 0.17;
            face(mb, c0 + w.t * -hw + w.n * hw, c0 + w.t * hw + w.n * hw, c0 + w.t * hw + w.n * hw + UP * 0.5, c0 + w.t * -hw + w.n * hw + UP * 0.5, LAMP, w.n);
            face(mb, c0 + w.t * -hw - w.n * hw, c0 + w.t * -hw + w.n * hw, c0 + w.t * -hw + w.n * hw + UP * 0.5, c0 + w.t * -hw - w.n * hw + UP * 0.5, LAMP, w.t * -1.0);
            face(mb, c0 + w.t * hw - w.n * hw, c0 + w.t * hw + w.n * hw, c0 + w.t * hw + w.n * hw + UP * 0.5, c0 + w.t * hw - w.n * hw + UP * 0.5, LAMP, w.t);
            face(mb, c0 + w.t * -0.22 - w.n * 0.22 + UP * 0.5, c0 + w.t * 0.22 - w.n * 0.22 + UP * 0.5, c0 + w.t * 0.22 + w.n * 0.22 + UP * 0.5, c0 + w.t * -0.22 + w.n * 0.22 + UP * 0.5, IRON, UP);
            face(mb, c0 + w.t * -hw - w.n * hw, c0 + w.t * hw - w.n * hw, c0 + w.t * hw + w.n * hw, c0 + w.t * -hw + w.n * hw, IRON, UP * -1.0);
        }
    }
    // the attic's cap
    if (CLOSE) block(mb, w, -0.15, L + 0.15, 11.3, 11.62, -0.25, 0.15, STONE_L);
    else {
        rect(mb, w, 0, L, 11.3, YPV, 0, STONE_L);
        arch_band(mb, w, sc, ys, r, r + 0.55, 0.12, STONE_L, 8);
        rect(mb, w, -0.2, L + 0.2, 8.6, 9.55, 0.2, STONE_L);
    }
    // the returns either side, back to the range's front and the north block's; over the roofs, back to the pavilion's rear
    const Wall wn = wall(UPF, VP0, UPB, VP0), ws = wall(UPB, VP1, UPF, VP1);    // its north side (faces north; s east), its south side (s west)
    const double ret = UW - UPF;                                 // (how far it stands out of the fronts)
    rect(mb, wn, 0, ret, FY, 11.3, 0, STONE);
    rect(mb, wn, ret, wn.len, YNB - 0.1, YPV, 0, STONE);
    rect(mb, ws, ws.len - ret, ws.len, FY, 11.3, 0, STONE);
    rect(mb, ws, 0, ws.len - ret, YRF0 - 0.2, YPV, 0, STONE);
    rect(mb, wall(UPB, VP0, UPB, VP1), 0, VP1 - VP0, YRF0 - 0.2, YPV, 0, scale(STONE, 0.95));     // its back (faces east)
    face(mb, P(UPF + 0.25, VP0, YPV - 0.03), P(UPB, VP0, YPV - 0.03), P(UPB, VP1, YPV - 0.03), P(UPF + 0.25, VP1, YPV - 0.03), GRAVEL, UP);
    // the crest
    box(mb, uc - 1.3, uc + 1.3, vc - 1.3, vc + 1.3, YPV - 0.05, 12.45, STONE, STONE_L);
    box(mb, uc - 0.95, uc + 0.95, vc - 0.95, vc + 0.95, 12.45, 13.95, STONE, STONE);
    box(mb, uc - 1.08, uc + 1.08, vc - 1.08, vc + 1.08, 13.95, 14.15, STONE_L, STONE_L);
    if (CLOSE) for (int e = -1; e <= 1; e += 2) {                // scrolls either side of the pedestal, down to the attic's cap
        const double va = vc + e * 1.3, vb = vc + e * 2.6;
        for (int f = 0; f < 2; f++) {
            const double u = f ? uc + 0.9 : uc - 0.9;
            tri(mb, P(u, va, YPV - 0.03), P(u, va, 12.3), P(u, vb, YPV - 0.03), STONE, E * (f ? 1.0 : -1.0));
        }
        face(mb, P(uc - 0.9, va, 12.3), P(uc + 0.9, va, 12.3), P(uc + 0.9, vb, YPV - 0.03), P(uc - 0.9, vb, YPV - 0.03), STONE_L, UP + S * (0.5 * e));
    }
    const double dr[5] = {0.9, 0.86, 0.72, 0.45, 0.0}, dy[5] = {14.15, 14.4, 14.72, 14.98, 15.12};
    lathe(mb, uc, vc, dr, dy, 5, CLOSE ? 12 : 6, STONE_L);
    if (CLOSE) {
        const Wall wc = wall(uc - 0.95, vc + 0.95, uc - 0.95, vc - 0.95);
        rect(mb, wc, 0.55, 1.35, 12.75, 13.55, 0.02, K(0.22, 0.21, 0.19));                        // the niche
        post(mb, uc, vc, 0.14, 15.1, 15.55, STONE_L);
        const double br[4] = {0.0, 0.17, 0.17, 0.0}, by[4] = {15.5, 15.6, 15.75, 15.85};
        lathe(mb, uc, vc, br, by, 4, 8, GOLD);
        for (int e = -1; e <= 1; e += 2) {                       // the flagpoles
            post(mb, uc + 0.8, vc + e * 3.9, 0.11, YPV - 0.05, 18.2, K(0.82, 0.82, 0.78));
            const double fr[3] = {0.0, 0.1, 0.0}, fy[3] = {18.15, 18.27, 18.4};
            lathe(mb, uc + 0.8, vc + e * 3.9, fr, fy, 3, 6, GOLD);
        }
    }
}
// The north block over the rink's north end (its rooms: the balcony dining rooms of 1917): to Broadway the bay of red brick
// north of the pavilion; its north face of browner brick over the lot by Thorndale Avenue, and its east face on the alley,
// with windows on two floors [ASSUMED: the photographs show the north face's brick, not its windows clearly]; a stone coping, a
// flat roof
void north_block(MeshBuilder& mb) {
    const int id = SEQ++;
    {   // the bay beside the pavilion
        const Wall w = wall(UW, VP0, UW, VN);
        const Hole h[2] = {{1.45, 2.85, 1.3, 3.5}, {1.5, 2.8, 5.9, 8.5}};
        holed(mb, w, 0, w.len, FY, YNBP, h, 2, BRICK);
        for (int k = 0; k < 2; k++) {
            window(mb, w, h[k], 0.2, 2, 2, glass(id * 50 + k, 1, 0.35), BRICK, SASH, 0.045);
            if (CLOSE) block(mb, w, h[k].s0 - 0.1, h[k].s1 + 0.1, h[k].y0 - 0.15, h[k].y0, 0, 0.1, STONE);
        }
        if (CLOSE) {
            block(mb, w, 0.02, w.len, YBELT, YBELT + 0.3, 0, 0.12, STONE);                    // (short of the pavilion's side)
            block(mb, w, 0.02, w.len, FY, 0.6, 0, 0.08, GRANITE, false);
            block(mb, w, 0.02, w.len - 0.4, YNBP, YNBP + 0.15, -0.4, 0.1, STONE);
        }
    }
    {   // the north face
        const Wall w = wall(UW, VN, UNB, VN);
        const double L = w.len;
        const double up[6] = {4.0, 10.5, 17.0, 28.8, 35.3, 41.8}, lo[4] = {4.0, 10.5, 35.3, 41.8};
        Hole h[12]; int nh = 0;
        for (double s : up) h[nh++] = Hole{s - 0.8, s + 0.8, 5.9, 8.6};
        for (double s : lo) h[nh++] = Hole{s - 0.8, s + 0.8, 1.3, 3.6};
        h[nh++] = Hole{L / 2 - 1.0, L / 2 + 1.0, 0.0, 3.1};    // a door on the lot [ASSUMED]
        holed(mb, w, 0, L, FY, YNBP, h, nh, COMMON);
        for (int k = 0; k < nh; k++) {
            const bool dr = k == nh - 1;
            window(mb, w, h[k], dr ? 0.3 : 0.2, 2, dr ? 1 : 2, dr ? Col{34, 28, 24, 255} : glass(id * 50 + 5 + k, 2, 0.3), COMMON, dr ? DOOR : SASH, 0.045);
            if (CLOSE && !dr) block(mb, w, h[k].s0 - 0.1, h[k].s1 + 0.1, h[k].y0 - 0.15, h[k].y0, 0, 0.1, STONE);
        }
        if (CLOSE) {
            block(mb, w, -0.1, L + 0.1, YNBP, YNBP + 0.15, -0.4, 0.1, STONE);
            block(mb, w, 0, L, FY, 0.6, 0, 0.06, scale(COMMON, 0.85), false);
            block(mb, w, h[nh - 1].s0 - 0.2, h[nh - 1].s1 + 0.2, 3.1, 3.4, 0, 0.12, STONE);
        }
    }
    {   // the east face, on the alley
        const Wall w = wall(UNB, VN, UNB, VNB);
        const Hole h[6] = {{2.2, 3.8, 5.9, 8.6}, {6.3, 7.9, 5.9, 8.6}, {10.4, 12.0, 5.9, 8.6}, {2.2, 3.8, 1.3, 3.6}, {10.4, 12.0, 1.3, 3.6}, {6.2, 8.0, 0.0, 3.0}};
        holed(mb, w, 0, w.len, FY, YNBP, h, 6, COMMON);
        for (int k = 0; k < 6; k++) window(mb, w, h[k], k == 5 ? 0.3 : 0.2, 2, k == 5 ? 1 : 2, k == 5 ? Col{34, 28, 24, 255} : glass(id * 50 + 30 + k, 3, 0.25), COMMON, k == 5 ? DOOR : SASH, 0.045);
        if (CLOSE) block(mb, w, 0.4, w.len - 0.3, YNBP, YNBP + 0.15, -0.4, 0.1, STONE);
    }
    {   // the south side: the strip east of the hall's wall; the sliver over the range's roof behind the pavilion
        const Wall w = wall(UNB, VNB, UH1, VNB);
        rect(mb, w, 0, w.len, FY, YNBP, 0, COMMON);
        if (CLOSE) block(mb, w, 0, w.len, YNBP, YNBP + 0.15, -0.3, 0.1, STONE);
        const Wall b = wall(UH0, VNB, UPB, VNB);                  // faces south
        tri(mb, b.W(b.len, lean_y(UPB) - 0.05), b.W(b.len, YNBP), b.W(0.0, YNBP), COMMON, b.n);
    }
    face(mb, P(UW + 0.3, VN + 0.3, YNB), P(UNB - 0.3, VN + 0.3, YNB), P(UNB - 0.3, VNB, YNB), P(UW + 0.3, VNB, YNB), GRAVEL, UP);
    if (!CLOSE) face(mb, P(UW, VN, YNBP + 0.15), P(UNB, VN, YNBP + 0.15), P(UNB, VN + 0.3, YNBP + 0.15), P(UW, VN + 0.3, YNBP + 0.15), STONE, UP);
}

// ============================================================================================================================
// The drill hall
// ============================================================================================================================
// A pier on a long wall at s (0.9 m wide, 0.35 m proud), from y0 up past the eaves, its stone cap
void pier(MeshBuilder& mb, const Wall& w, double s, double y0, double s0 = -1e9, double s1 = 1e9) {
    const double a = m_max(s - 0.45, s0), b = m_min(s + 0.45, s1);
    block(mb, w, a, b, y0, YE + 0.6, 0, 0.35, COMMON, false);
    block(mb, w, a - 0.06, b + 0.06, YE + 0.6, YE + 0.75, -0.1, 0.42, STONE);
}
// the hall's long walls. West: over the range's lean-to a strip of clerestory windows, two to a bay [the 1917 photograph's top
// row of windows]; south of the range the full wall in the gap. East: where the aisle stands, tall windows over its roof [the
// 1938 photograph's bright windows on the rink's east side]; north of it windows below too. Piers at the trusses' lines.
void hall_walls(MeshBuilder& mb) {
    const int id = SEQ++;
    {   // west: s runs north from the south end
        const Wall w = wall(UH0, VS, UH0, VNB);
        const double sR = VS - VRS;                              // (where the range ends)
        Hole h[40]; int nh = 0;
        for (int k = 0; k < 16; k++) {
            const double b0 = VS - vk(k + 1);                    // (the bay's south edge in s)
            for (int e = 0; e < 2; e++) {
                const double c = b0 + (e ? 4.26 : 1.72);
                if (c - 0.95 < sR + 0.2) continue;
                h[nh++] = Hole{c - 0.95, c + 0.95, YRF1 + 0.3, YE - 0.45};
            }
        }
        holed(mb, w, sR, w.len, YRF1, YE, h, nh, COMMON);
        rect(mb, w, 0, sR, FY, YE, 0, COMMON);
        for (int k = 0; k < nh; k++) window(mb, w, h[k], 0.18, 3, 2, rink_glass(id * 90 + k, 1), COMMON, STEEL, 0.04);
        if (CLOSE) {
            block(mb, w, 0.02, w.len - 0.02, YE - 0.15, YE + 0.1, -0.2, 0.12, STONE);
            for (int k = 1; k < 16; k++) pier(mb, w, VS - vk(k), YRF1);
            pier(mb, w, 0.45, FY);
        } else {
            for (int k = 1; k < 16; k++) rect(mb, w, VS - vk(k) - 0.45, VS - vk(k) + 0.45, YRF1, YE + 0.6, 0.35, COMMON);
            rect(mb, w, 0, w.len, YE - 0.15, YE + 0.1, 0.12, STONE);
        }
    }
    {   // east: s runs south from the north block
        const Wall w = wall(UH1, VNB, UH1, VS);
        const double a0 = VA0 - VNB, a1 = VA1 - VNB;             // the aisle along it
        Hole h[48]; int nh = 0;
        for (int k = 0; k < 16; k++) {
            const double c = vk(k) - VNB + BAY / 2;
            h[nh++] = Hole{c - 1.8, c + 1.8, YAR + 0.65, YE - 0.6};
            if (c + 2.0 < a0) h[nh++] = Hole{c - 1.5, c + 1.5, 1.8, 5.6};
        }
        holed(mb, w, 0, a0, FY, YE, h, nh, COMMON);
        holed(mb, w, a0, a1, YAR, YE, h, nh, COMMON);
        holed(mb, w, a1, w.len, FY, YE, h, nh, COMMON);
        for (int k = 0; k < nh; k++)
            window(mb, w, h[k], 0.2, h[k].y0 > YAR ? 6 : 4, h[k].y0 > YAR ? 5 : 3, rink_glass(id * 90 + 40 + k, 2), COMMON, STEEL, 0.04);
        if (CLOSE) {
            block(mb, w, 0.02, w.len - 0.02, YE - 0.15, YE + 0.1, -0.2, 0.12, STONE);
            block(mb, w, 0.02, w.len - 0.02, YAR + 0.35, YAR + 0.55, 0, 0.08, STONE);         // the string course under the clerestory
            for (int k = 0; k < nh; k++) if (h[k].y0 > YAR) block(mb, w, h[k].s0 - 0.15, h[k].s1 + 0.15, h[k].y1, h[k].y1 + 0.3, 0, 0.07, STONE);
            for (int k = 1; k < 16; k++) { const double s = vk(k) - VNB; pier(mb, w, s, s > a0 && s < a1 ? YAR : FY); }
            pier(mb, w, 0.47, FY, 0.02); pier(mb, w, w.len - 0.45, FY);                     // (the first short of the north block's side)
            // downspouts from the gutter behind the eaves, beside every other pier, down to the aisle's roof [ASSUMED]
            for (int k = 2; k < 16; k += 2) {
                const double s = vk(k) - VNB + 0.75, y0 = s > a0 && s < a1 ? YAR : FY;
                block(mb, w, s - 0.2, s + 0.2, YE - 0.5, YE - 0.1, 0, 0.32, IRON);             // the hopper
                block(mb, w, s - 0.07, s + 0.07, y0, YE - 0.5, 0.08, 0.22, IRON, false);
            }
        } else {
            for (int k = 1; k < 16; k++) { const double s = vk(k) - VNB; rect(mb, w, s - 0.45, s + 0.45, s > a0 && s < a1 ? YAR : 0.0, YE + 0.6, 0.35, COMMON); }
            rect(mb, w, 0, w.len, YE - 0.15, YE + 0.1, 0.12, STONE);
        }
    }
}
// a gable end: the wall from y0 to the eaves with a strip of windows under them, the gable over it to the ridge and a parapet
// 0.4 m over the roof with a stone coping on its rakes; `n` windows across (pairs at the ends of the 1938 photograph's hall)
void gable(MeshBuilder& mb, const Wall& w, double y0, int n, int id) {
    const double L = w.len, top = YE + 0.4, apex = YR + 0.4;
    Hole h[16]; int nh = 0;
    for (int k = 0; k < n && nh < 16; k++) { const double c = L * (k + 0.5) / n; h[nh++] = Hole{c - 0.8, c + 0.8, YE - 1.75, YE - 0.5}; }
    holed(mb, w, 0, L, y0, YE, h, nh, COMMON);
    for (int k = 0; k < nh; k++) window(mb, w, h[k], 0.18, 3, 2, rink_glass(id * 20 + k, 4), COMMON, STEEL, 0.04);
    face(mb, w.W(0, YE), w.W(L, YE), w.W(L, top), w.W(0, top), COMMON, w.n);
    tri(mb, w.W(0, top), w.W(L, top), w.W(L / 2, apex), COMMON, w.n);
    if (!CLOSE) {                                                // far off: the rakes' coping and the eaves' band
        for (int e = 0; e < 2; e++) { const double sa = e ? L : 0; face(mb, w.W(sa, top, 0.05), w.W(L / 2, apex, 0.05), w.W(L / 2, apex + 0.25, 0.05), w.W(sa, top + 0.25, 0.05), STONE, w.n); }
        rect(mb, w, 0, L, YE - 0.15, YE + 0.1, 0.12, STONE);
        return;
    }
    block(mb, w, 0, L, YE - 0.15, YE + 0.1, 0, 0.12, STONE);
    for (int e = 0; e < 2; e++) {                                // the coping on each rake: its top, outer and inner faces
        const double sa = e ? L : 0, sb = L / 2;
        const V3 a0 = w.W(sa, top, 0.12), b0 = w.W(sb, apex, 0.12), a1 = w.W(sa, top, -0.35), b1 = w.W(sb, apex, -0.35), up = UP * 0.2;
        face(mb, a0 + up, b0 + up, b1 + up, a1 + up, STONE_L, UP);
        face(mb, a0, b0, b0 + up, a0 + up, STONE, w.n);
        face(mb, a1, b1, b1 + up, a1 + up, scale(STONE, 0.9), w.n * -1.0);
    }
    block(mb, w, -0.35, 0.55, y0 < 0 ? FY : y0, top + 0.2, 0, 0.35, COMMON, false);         // the corner piers
    block(mb, w, L - 0.55, L + 0.35, y0 < 0 ? FY : y0, top + 0.2, 0, 0.35, COMMON, false);
}
// the roof: two low slopes of tarred felt on the trusses, their lines standing up as ribs (the dark roof's stripes on the 1938
// air photograph, sixteen bays) [the ribs' form ASSUMED], a ridge roll
void hall_roof(MeshBuilder& mb) {
    face(mb, P(UH0, VNB, YE + 0.02), P(UH0, VS, YE + 0.02), P(UHM, VS, YR), P(UHM, VNB, YR), ROOF, UP + E * -((YR - YE) / (UHM - UH0)));
    face(mb, P(UHM, VNB, YR), P(UHM, VS, YR), P(UH1, VS, YE + 0.02), P(UH1, VNB, YE + 0.02), scale(ROOF, 0.94), UP + E * ((YR - YE) / (UH1 - UHM)));
    const double hw = CLOSE ? 0.2 : 0.35, rh = 0.18;
    for (int k = 1; k < 16; k++) {
        const double v = vk(k);
        for (int e = 0; e < 2; e++) {
            const double ua = e ? UH1 - 0.3 : UH0 + 0.3, ub = UHM;
            const V3 nn = e ? UP + E * ((YR - YE) / (UH1 - UHM)) : UP + E * -((YR - YE) / (UHM - UH0));
            face(mb, P(ua, v - hw, roof_y(ua) + rh), P(ua, v + hw, roof_y(ua) + rh), P(ub, v + hw, YR + rh), P(ub, v - hw, YR + rh), ROOF_RIB, nn);
            if (!CLOSE) continue;
            face(mb, P(ua, v - hw, roof_y(ua)), P(ub, v - hw, YR), P(ub, v - hw, YR + rh), P(ua, v - hw, roof_y(ua) + rh), scale(ROOF_RIB, 0.8), S * -1.0);
            face(mb, P(ua, v + hw, roof_y(ua)), P(ub, v + hw, YR), P(ub, v + hw, YR + rh), P(ua, v + hw, roof_y(ua) + rh), scale(ROOF_RIB, 0.8), S);
        }
    }
    if (CLOSE) {
        face(mb, P(UHM - 0.25, VNB, YR - 0.05), P(UHM - 0.25, VS, YR - 0.05), P(UHM, VS, YR + 0.24), P(UHM, VNB, YR + 0.24), ROOF_RIB, UP + E * -1.0);
        face(mb, P(UHM, VNB, YR + 0.24), P(UHM, VS, YR + 0.24), P(UHM + 0.25, VS, YR - 0.05), P(UHM + 0.25, VNB, YR - 0.05), scale(ROOF_RIB, 0.94), UP + E);
    }
    // ventilators on the ridge, one to every third bay [ASSUMED: a hall of its size was ventilated so; the roof of 1985 has two
    // boxes of its own]: galvanized iron, a drum and a hood
    const Col GALV = K(0.62, 0.63, 0.62);
    for (int k = 2; k < 16; k += 3) {
        const double v = vk(k) - BAY / 2;
        if (!CLOSE) { box(mb, UHM - 0.5, UHM + 0.5, v - 0.5, v + 0.5, YR - 0.2, YR + 1.3, GALV, GALV); continue; }
        const double rr[6] = {0.42, 0.42, 0.42, 0.75, 0.6, 0.0}, yy[6] = {YR - 0.3, YR + 0.2, YR + 0.95, YR + 1.1, YR + 1.35, YR + 1.55};
        lathe(mb, UHM, v, rr, yy, 6, 10, GALV);
    }
}
void hall(MeshBuilder& mb) {
    hall_walls(mb);
    gable(mb, wall(UH0, VNB, UH1, VNB), YNB, 8, SEQ++);           // the north end over the north block (faces north)
    gable(mb, wall(UH1, VS, UH0, VS), FY, 8, SEQ++);              // the south end (faces south; the next building hid its foot)
    hall_roof(mb);
}

// ============================================================================================================================
// The 'L' side: the aisle along the hall, the annex, the shed, the yard's wall
// ============================================================================================================================
// a one-storey block of common brick on the alley side, u0..u1 by v0..v1, its walls to y with a coping, a flat roof; `walls`
// (1 north, 2 east, 4 south, 8 west) drawn, each with its openings (s from the wall's start, clockwise)
struct Opening { int wall; double s0, s1, y0, y1; bool door; };
void low_block(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, unsigned walls, const Opening* op, int nop, double share) {
    const int id = SEQ++;
    const Wall ws[4] = {wall(u0, v0, u1, v0), wall(u1, v0, u1, v1), wall(u1, v1, u0, v1), wall(u0, v1, u0, v0)};
    for (int i = 0; i < 4; i++) {
        if (!(walls & (1u << i))) continue;
        const Wall& w = ws[i];
        Hole h[16]; bool dr[16]; int nh = 0;
        for (int k = 0; k < nop && nh < 16; k++) if (op[k].wall == i) { dr[nh] = op[k].door; h[nh++] = Hole{op[k].s0, op[k].s1, op[k].y0, op[k].y1}; }
        holed(mb, w, 0, w.len, FY, y + 0.4, h, nh, COMMON);
        for (int k = 0; k < nh; k++) {
            if (dr[k]) {
                window(mb, w, h[k], 0.25, 1, 1, Col{38, 32, 27, 255}, COMMON, DOOR, 0.0);
                if (CLOSE) for (int q = 1; q < 6; q++) { const double yy = h[k].y0 + (h[k].y1 - h[k].y0) * q / 6; rect(mb, w, h[k].s0, h[k].s1, yy - 0.03, yy + 0.03, -0.23, scale(DOOR, 0.7)); }
            } else {
                window(mb, w, h[k], 0.2, 4, 3, hall_glass(id * 30 + k, i, share), COMMON, STEEL, 0.04);
                if (CLOSE) block(mb, w, h[k].s0 - 0.08, h[k].s1 + 0.08, h[k].y0 - 0.14, h[k].y0, 0, 0.08, STONE);
            }
        }
        if (CLOSE) block(mb, w, i == 0 || i == 2 ? -0.1 : 0.4, w.len + (i == 0 || i == 2 ? 0.1 : -0.4), y + 0.4, y + 0.55, -0.4, 0.1, STONE);
        else rect(mb, w, 0, w.len, y + 0.4, y + 0.55, 0.1, STONE);
    }
    lid(mb, u0, u1, v0, v1, y, GRAVEL);
}
// The aisle along the hall's east side [its roof dark with the hall's on the 1938 photograph; its walls ASSUMED]: a lean-to,
// windows in its east wall to the yard and, over the annex's roof, a row of small ones
void aisle(MeshBuilder& mb) {
    const int id = SEQ++;
    const double XA1 = vk(8);                                   // (the annex's south wall)
    {
        const Wall w = wall(UA, VA0, UA, VA1);                   // faces east; s runs south
        Hole h[20]; int nh = 0;
        for (int k = 3; k < 15; k++) {
            const double c = vk(k) - VA0 + BAY / 2;
            if (vk(k) + BAY / 2 < XA1) h[nh++] = Hole{c - 0.9, c + 0.9, YX + 0.75, YA - 0.45};
            else h[nh++] = Hole{c - 1.2, c + 1.2, 1.5, 5.4};
        }
        holed(mb, w, 0, XA1 - VA0, YX, YA + 0.4, h, nh, COMMON);
        holed(mb, w, XA1 - VA0, w.len, FY, YA + 0.4, h, nh, COMMON);
        for (int k = 0; k < nh; k++) {
            window(mb, w, h[k], 0.2, 4, 3, hall_glass(id * 30 + k, 1, 0.12), COMMON, STEEL, 0.04);
            if (CLOSE && h[k].y0 < YX) block(mb, w, h[k].s0 - 0.08, h[k].s1 + 0.08, h[k].y0 - 0.14, h[k].y0, 0, 0.08, STONE);
        }
        if (CLOSE) {
            block(mb, w, 0.4, w.len - 0.4, YA + 0.4, YA + 0.55, -0.4, 0.1, STONE);
            for (int k = 4; k < 15; k += 2) {                    // downspouts between the windows [ASSUMED]
                const double s2 = vk(k) - VA0, y0 = vk(k) < XA1 ? YX : FY;
                block(mb, w, s2 - 0.18, s2 + 0.18, YA - 0.25, YA + 0.1, 0, 0.3, IRON);
                block(mb, w, s2 - 0.07, s2 + 0.07, y0, YA - 0.25, 0.08, 0.22, IRON, false);
            }
        }
    }
    {   // its north end on the alley (a door), its south end on the yard
        const Wall wn = wall(UH1, VA0, UA, VA0), ws = wall(UA, VA1, UH1, VA1);
        const Hole hn{2.2, 4.2, 0.0, 3.0}, hs{2.4, 4.0, 1.5, 4.2};
        for (int e = 0; e < 2; e++) {
            const Wall& w = e ? ws : wn; const Hole& h = e ? hs : hn;
            holed(mb, w, 0, w.len, FY, YA + 0.4, &h, 1, COMMON);
            tri(mb, w.W(e ? w.len : 0, YA + 0.4), w.W(e ? 0 : w.len, YA + 0.4), w.W(e ? w.len : 0, YAR + 0.3), COMMON, w.n);
            window(mb, w, h, 0.25, e ? 4 : 1, e ? 3 : 1, e ? hall_glass(id * 30 + 25, 2, 0.1) : Col{38, 32, 27, 255}, COMMON, e ? STEEL : DOOR, e ? 0.04 : 0.0);
            if (CLOSE) block(mb, w, -0.1, w.len + 0.1, YA + 0.4, YA + 0.55, -0.4, 0.1, STONE);
        }
    }
    face(mb, P(UH1, VA0, YAR), P(UH1, VA1, YAR), P(UA - 0.3, VA1, YA), P(UA - 0.3, VA0, YA), ROOF, UP + E * ((YAR - YA) / (UA - UH1)));
}
void annexes(MeshBuilder& mb) {
    const double XA1 = vk(8);
    // the annex on the alley [on the 1938 air photograph and today: one storey, its height and openings ASSUMED]: a garage door
    // on the alley's turn to the north, windows on the alley and the yard
    const Opening oa[10] = {{0, 3.0, 6.6, 0.0, 3.9, true}, {0, 10.0, 11.8, 1.4, 3.6, false}, {0, 14.4, 16.2, 1.4, 3.6, false},
                            {1, 3.5, 5.5, 1.4, 3.6, false}, {1, 9.5, 11.5, 1.4, 3.6, false}, {1, 15.5, 17.5, 1.4, 3.6, false}, {1, 21.5, 23.5, 1.4, 3.6, false}, {1, 27.5, 29.5, 1.4, 3.6, false},
                            {2, 3.5, 5.3, 1.4, 3.6, false}, {2, 12.0, 14.0, 0.0, 3.0, true}};
    low_block(mb, UA, UX, VA0, XA1, YX, 0x7u, oa, 10, 0.1);
    // the shed by the yard's south end [a light roof on the 1938 photograph; its form ASSUMED]
    const double b0 = vk(12), b1 = vk(15) - 2.4, bu = 21.0;
    const Opening ob[6] = {{0, 4.0, 7.6, 0.0, 3.4, true}, {1, 3.0, 4.8, 1.3, 3.2, false}, {1, 7.5, 9.3, 1.3, 3.2, false}, {1, 12.0, 13.8, 1.3, 3.2, false},
                           {2, 5.0, 6.8, 1.3, 3.2, false}, {3, 6.0, 7.6, 0.0, 2.8, true}};
    low_block(mb, bu, UX, b0, b1, YB, 0xFu, ob, 6, 0.0);
    // the yard's wall on the alley, a gate in it, and on the south boundary [ASSUMED]
    const double yw = 2.2;
    auto run = [&](double ua, double va, double ub, double vb) {
        const Wall w = wall(ua, va, ub, vb);
        if (!CLOSE) { rect(mb, w, 0, w.len, FY, yw, 0, COMMON); return; }
        block(mb, w, 0, w.len, FY, yw, -0.3, 0.0, COMMON, false);
        block(mb, w, -0.05, w.len + 0.05, yw, yw + 0.12, -0.34, 0.04, STONE);
    };
    run(UX, XA1, UX, XA1 + 9.0); run(UX, XA1 + 13.5, UX, b0);    // (the gate between)
    run(UX, b1, UX, VS); run(UX, VS, UH1 + 0.4, VS);
    if (!CLOSE) return;
    for (int e = 0; e < 2; e++) box(mb, UX - 0.5, UX + 0.05, XA1 + (e ? 13.1 : 9.0), XA1 + (e ? 13.5 : 9.4), FY, yw + 0.5, COMMON, STONE);
    for (int k = 0; k < 2; k++) {                                // the gate's two leaves, standing open into the yard
        const double vh = XA1 + (k ? 13.1 : 9.4), dir = k ? -1.0 : 1.0;
        face(mb, P(UX - 0.2, vh, 0.15), P(UX - 0.2 - 2.0, vh + dir * 0.6, 0.15), P(UX - 0.2 - 2.0, vh + dir * 0.6, 2.0), P(UX - 0.2, vh, 2.0), scale(DOOR, 1.2), E);
    }
}
}   // namespace

void armory_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEQ = m.building * 11 + 3;
    north_block(mb);
    pavilion(mb);
    range(mb);
    range_back(mb);
    hall(mb);
    aisle(mb);
    annexes(mb);
}
