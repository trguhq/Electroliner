// The Mather Tower (75 East Wacker Drive, 1928) and the American Furniture Mart (666 Lake Shore Drive, 1924-26),
// as they stood in June 1950 (MODEL_MATHER, MODEL_FURNITURE_MART).
// docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the street fronts, the ornament; far off: the masses
int SEED = 1;
int SEQ = 0;                    // numbers the faces for the lit rooms' pattern
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// a flat face, its normal from its diagonals, turned to look along `want`; nl 2: a surface a lamp lights (gfx.h)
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
// the point of the frame a wall's point stands over: (u, v)
void uv_of(const Wall& w, double s, double d, double& u, double& v) { const V3 p = w.W(s, 0, d) - C; u = dot(p, E); v = dot(p, S); }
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

// ---- glass ----
// an office's (or a hotel room's) window: about `share` of the rooms lit after dark, each from its own time in the evening
// (an opaque vertex's alpha is a lamp's threshold); its glass a little lighter or darker from room to room
Col office(int id, int i, int j, double share) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, 0.82 + 0.36 * t); c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    return c;
}
// a shop's window: lit from dusk, most of them late into the night
Col shopglass(double h) {
    double f = h * 7.31; f -= m_floor(f);
    return f < 0.22 ? A(K(0.12, 0.12, 0.11), 1.0) : A(K(0.17, 0.155, 0.13), 0.02 + 0.10 * h);
}
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk
const Col REDLAMP = rgb(0.85, 0.08, 0.05, 0.59);       // an obstruction lamp on a mast, on once it is dark
const Col TAR = K(0.24, 0.235, 0.22);

// ---- a face of windows in bays ----
// A stretch of wall from s0 to s1: a margin of plain wall cm wide at either end (with a narrow single window in it on every
// storey if cwin) and between the margins nb bays; in the middle of each bay a recess bw wide, rec deep, that runs up through
// all the storeys between the piers and holds on every storey nw windows side by side and under them the spandrel.
struct Sec { double s0, s1; int nb; double cm; int cwin, nw; double bw; };
// nfl storeys fh high from y0; the windows from wy0 to wy1 over each floor; only what stands over ya is drawn (a face that
// rises behind a lower roof). Far off: the wall whole and a pane to every three storeys of a bay.
void shaft(MeshBuilder& mb, const Wall& w, const Sec& q, double y0, int nfl, double fh, double wy0, double wy1, double rec,
           Col wallc, Col spanc, double share, double ya = -1e9, double d0 = 0) {
    if (nfl <= 0) return;
    const int id = SEQ++;
    const double y1 = y0 + nfl * fh, yb = m_max(y0, ya);
    if (yb >= y1 - 0.01) return;
    int j0 = 0; while (j0 < nfl && y0 + j0 * fh < ya - 0.01) j0++;
    const double bay = q.nb > 0 ? (q.s1 - q.s0 - 2 * q.cm) / q.nb : 0;
    if (!CLOSE) {
        rect(mb, w, q.s0, q.s1, yb, y1, d0, wallc);
        for (int b = 0; b < q.nb; b++) {
            const double m = q.s0 + q.cm + (b + 0.5) * bay;
            for (int j = j0; j < nfl; j += 3) {              // (a pane as large as its three storeys' glass together, so the face keeps its tone)
                const int k = j + 2 < nfl ? j + 2 : nfl - 1;
                const double g0 = y0 + j * fh + wy0, g1 = y0 + k * fh + wy1, cut = (g1 - g0) * 0.2;
                rect(mb, w, m - q.bw * 0.38, m + q.bw * 0.38, g0 + cut, g1 - cut, d0 + 0.12, office(id, b, j, share));
            }
        }
        return;
    }
    // the margins and the piers
    const double cw = 1.0;                                      // a margin's window
    for (int e = 0; e < 2; e++) {
        const double a = e ? q.s1 - q.cm : q.s0, b = e ? q.s1 : q.s0 + q.cm, m = (a + b) / 2;
        if (q.cm < 0.05) continue;
        if (!q.cwin || q.cm < cw + 0.9) { rect(mb, w, a, b, yb, y1, d0, wallc); continue; }
        rect(mb, w, a, m - cw / 2, yb, y1, d0, wallc); rect(mb, w, m + cw / 2, b, yb, y1, d0, wallc);
        double yy = yb;
        for (int j = j0; j < nfl; j++) {
            const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
            rect(mb, w, m - cw / 2, m + cw / 2, yy, g0, d0, wallc);
            rect(mb, w, m - cw / 2, m + cw / 2, g0, g1, d0 - 0.18, office(id, 90 + e, j, share));
            yy = g1;
        }
        rect(mb, w, m - cw / 2, m + cw / 2, yy, y1, d0, wallc);
    }
    for (int b = 0; b <= q.nb; b++) {
        const double a = b == 0 ? q.s0 + q.cm : q.s0 + q.cm + (b - 0.5) * bay + q.bw / 2;
        const double c = b == q.nb ? q.s1 - q.cm : q.s0 + q.cm + (b + 0.5) * bay - q.bw / 2;
        if (c > a + 1e-6) rect(mb, w, a, c, yb, y1, d0, wallc);
    }
    const double dr = d0 - rec, mw = 0.22;                      // the mullion between two windows
    for (int b = 0; b < q.nb; b++) {
        const double m = q.s0 + q.cm + (b + 0.5) * bay, a = m - q.bw / 2, c = m + q.bw / 2;
        face(mb, w.W(a, yb, d0), w.W(a, y1, d0), w.W(a, y1, dr), w.W(a, yb, dr), scale(wallc, 0.80), w.t);
        face(mb, w.W(c, yb, d0), w.W(c, y1, d0), w.W(c, y1, dr), w.W(c, yb, dr), scale(wallc, 0.80), w.t * -1.0);
        face(mb, w.W(a, y1, d0), w.W(c, y1, d0), w.W(c, y1, dr), w.W(a, y1, dr), scale(wallc, 0.6), UP * -1.0);
        double yy = yb;
        for (int j = j0; j < nfl; j++) {
            const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
            if (g0 > yy + 1e-6) rect(mb, w, a, c, yy, g0, dr, spanc);
            if (q.nw >= 2) {
                const double pw = (q.bw - (q.nw - 1) * mw) / q.nw;
                for (int k = 0; k < q.nw; k++) rect(mb, w, a + k * (pw + mw), a + k * (pw + mw) + pw, g0, g1, dr - 0.06, office(id + 7 * k, b, j, share));
                for (int k = 1; k < q.nw; k++) rect(mb, w, a + k * (pw + mw) - mw, a + k * (pw + mw), g0, g1, dr, spanc);
            } else rect(mb, w, a, c, g0, g1, dr - 0.06, office(id, b, j, share));
            const double ym = (g0 + g1) / 2; rect(mb, w, a, c, ym - 0.035, ym + 0.035, dr - 0.04, K(0.13, 0.13, 0.13));
            yy = g1;
        }
        if (y1 > yy + 1e-6) rect(mb, w, a, c, yy, y1, dr, spanc);
    }
}
// windows on a plain wall (a court, a lot line, a rear wall): the face whole from ya to yb, the glass on it in storeys from
// y0, columns `step` apart
void plain(MeshBuilder& mb, const Wall& w, double s0, double s1, double ya, double yb, double y0, int n, double fh, double step, double ww,
           double wy0, double wy1, Col wallc, double share) {
    const int id = SEQ++;
    if (yb <= ya + 0.01 || s1 <= s0 + 0.01) return;
    rect(mb, w, s0, s1, ya, yb, 0, wallc);
    const int nc = (int)((s1 - s0 - 0.6) / step); if (nc < 1) return;
    const double x0 = (s0 + s1) / 2 - (nc - 1) / 2.0 * step; const int st = CLOSE ? 1 : 3;
    for (int i = 0; i < nc; i++)
        for (int j = 0; j < n; j += st) {
            if (y0 + j * fh + wy0 < ya + 0.2) continue;
            const int k = j + st - 1 < n ? j + st - 1 : n - 1;
            if (y0 + k * fh + wy1 > yb - 0.2) continue;
            rect(mb, w, x0 + i * step - ww / 2, x0 + i * step + ww / 2, y0 + j * fh + wy0, y0 + k * fh + wy1, CLOSE ? 0.04 : 0.12, office(id, i, j, share));
        }
}
// Window columns: their centres along a wall and their width.
struct Cols { double c[48]; int n; double w; };
// Storeys of windows punched one by one in a flat wall (brick): the wall's face from s0 to s1, from y0 for n storeys fh
// high, a window in each storey of each column of cl whose centre lies between s0 and s1, from wy0 to wy1 over its floor, set
// rec into the wall (close to: its reveals, its head's soffit, a stone sill, the sashes' meeting rail). Only what stands
// over ya is drawn. Far off the wall whole and the panes on its face, a pane to every three storeys.
void punched(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int n, double fh, const Cols& cl, double wy0, double wy1,
             double rec, Col wallc, Col sillc, double share, double ya = -1e9) {
    if (n <= 0) return;
    const int id = SEQ++;
    const double y1 = y0 + n * fh, hw = cl.w / 2, yb = m_max(y0, ya);
    if (yb >= y1 - 0.01) return;
    int j0 = 0; while (j0 < n && y0 + j0 * fh < ya - 0.01) j0++;
    if (!CLOSE) {
        rect(mb, w, s0, s1, yb, y1, 0, wallc);
        for (int i = 0; i < cl.n; i++) {
            if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
            for (int j = j0; j < n; j += 3) {
                const int k = j + 2 < n ? j + 2 : n - 1;
                const double g0 = y0 + j * fh + wy0, g1 = y0 + k * fh + wy1, cut = (g1 - g0) * 0.2;
                rect(mb, w, cl.c[i] - hw, cl.c[i] + hw, g0 + cut, g1 - cut, 0.12, office(id, i, j, share));
            }
        }
        return;
    }
    double s = s0;
    for (int i = 0; i < cl.n; i++) {                                            // the piers between the columns
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw;
        if (a > s + 1e-6) rect(mb, w, s, a, yb, y1, 0, wallc);
        s = cl.c[i] + hw;
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, yb, y1, 0, wallc);
    const double dr = -rec;
    for (int i = 0; i < cl.n; i++) {
        if (cl.c[i] <= s0 || cl.c[i] >= s1) continue;
        const double a = cl.c[i] - hw, b = cl.c[i] + hw;
        double yy = yb;
        for (int j = j0; j < n; j++) {
            const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
            if (g0 > yy + 1e-6) rect(mb, w, a, b, yy, g0, 0, wallc);
            rect(mb, w, a, b, g0, g1, dr, office(id, i, j, share));
            face(mb, w.W(a, g0, 0), w.W(a, g1, 0), w.W(a, g1, dr), w.W(a, g0, dr), scale(wallc, 0.78), w.t);
            face(mb, w.W(b, g0, 0), w.W(b, g1, 0), w.W(b, g1, dr), w.W(b, g0, dr), scale(wallc, 0.78), w.t * -1.0);
            face(mb, w.W(a, g1, 0), w.W(b, g1, 0), w.W(b, g1, dr), w.W(a, g1, dr), scale(wallc, 0.58), UP * -1.0);
            rect(mb, w, a - 0.06, b + 0.06, g0 - 0.16, g0, 0.05, sillc);                // the sill
            const double ym = (g0 + g1) / 2; rect(mb, w, a, b, ym - 0.035, ym + 0.035, dr + 0.03, K(0.30, 0.29, 0.27));   // the sashes' meeting rail
            yy = g1;
        }
        if (y1 > yy + 1e-6) rect(mb, w, a, b, yy, y1, 0, wallc);
    }
}
// a parapet on a wall's top at y: the face carried up h, its coping a little proud, its back toward the roof
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h, Col c, Col cope, double th = 0.4) {
    rect(mb, w, s0, s1, y, y + h - 0.2, 0, c);
    block(mb, w, s0, s1, y + h - 0.2, y + h, -th, 0.08, cope, CLOSE);
    if (CLOSE) face(mb, w.W(s0, y, -th), w.W(s1, y, -th), w.W(s1, y + h - 0.2, -th), w.W(s0, y + h - 0.2, -th), scale(c, 0.78), w.n * -1.0);
}
}   // namespace

// ======================= the Mather Tower =======================
namespace {
// The Mather Tower (Herbert Hugh Riddle, 1926-28; called the Lincoln Tower by the 1940s), 75 East Wacker Drive: a box of
// twenty-four storeys on a lot of 65 by 100 ft, its narrow front on the drive, and on it an octagonal tower of eighteen
// storeys that steps in four times to an open belvedere, a steep roof and a lantern, 521 ft over the drive.
//  - The frame: u along Wacker Drive (north-east, the street's line there 55.3 degrees north of east), v into the lot
//    (south-east), centred on the lot (20.4 by 30.7 m: OpenStreetMap's outline, way 147399564, and the county's lidar).
//  - The box: its roof 83 m over the drive's sidewalk (lidar 82.4 to 84.1 m; twenty-four storeys), the full height as far
//    back as 26.85 m, then two narrow steps down at the rear (53.2 and 29.1 m: the survey of 2022).
//  - The octagon: its flats parallel to the box's walls (the orthophotograph of 2018), its middle 1.5 m toward the front
//    of the lot's (the surveys of 2008 and 2018). Its stages' widths and levels are measured on the Chicago Architectural
//    Photographing Company's photograph of 1928 (scaled by the front's width and the cited height) and agree with the
//    lidar's widths at 100 to 145 m to within a metre [ESTIMATED: the levels give or take 2 m]. The lidar surveys smear
//    so thin a tower and miss its lantern (their highest point 156.0 m).
//  - The top four storeys (the "cupola") were taken down in 2000 and built again in 2002: what is drawn is the top of the
//    photograph of 1928, which the photographs of 1945 and 1950 show unchanged.
//  - The flanks: plain walls with a column of windows next the front (the photographs of 1928 and 1950, the postcard "The
//    Lincoln Tower"); in 1950 the tower stood clear on both sides, a parking lot between it and the London Guarantee
//    Building and low old buildings to the south-west (the photograph of 1950). The crown of pointed arches and pinnacles
//    runs round the front and both flanks (the photograph of 1950).
const double T_HU = 10.2, T_HV = 15.35;                            // half the lot
const double T_VR = 11.5, T_V1 = 13.4, T_H1 = 53.2, T_H2 = 29.1;   // the full-height box's rear wall; the first rear step's wall; the steps' roofs
const double T_G = 4.7, T_B1 = 8.1, T_B2 = 23.7, T_F4 = 3.9, T_FH = 3.3, T_RF = T_B2 + 18 * T_FH, T_PT = 86.6;
const double T_CV = -1.5;                                          // the octagon's middle
const int T_NS = 5;
const double T_D[T_NS] = {15.3, 14.0, 12.3, 11.0, 8.8};            // the stages across their flats
const double T_Y[T_NS + 1] = {T_RF, 106.5, 127.0, 139.0, 145.8, 153.0};
const double T_D0 = 16.6, T_Y0 = 93.5;                             // the octagon's foot behind the box's crown
const double T_LB = 155.4, T_LT = 157.7, T_TOP = 158.8, T_LD = 2.9;       // the lantern (9.5 ft across); 521 ft
const double TAN8 = 0.41421356, COS8 = 0.92387953;
// "The exterior will be of semi-glazed terra cotta" (Tribune, 18 July 1926); cream (the references); a little sooted by 1950
const Col TTC = K(0.80, 0.77, 0.69), TSP = K(0.69, 0.665, 0.59), TORN = K(0.40, 0.39, 0.35), TDARK = K(0.11, 0.11, 0.11),
          TROOF = K(0.25, 0.28, 0.26), TFLANK = K(0.75, 0.72, 0.64);

// a pinnacle: a square shaft r half-wide from y0 to y1 and a pyramid over it to y2 (far off only the stout ones)
void t_pin(MeshBuilder& mb, double u, double v, double r, double y0, double y1, double y2) {
    if (!CLOSE && r < 0.45) return;
    const double yy[3] = {y0, y1, y2}, rr[3] = {r * 1.41421356, r * 1.41421356, 0};
    lathe(mb, u, v, yy, rr, 3, 4, TTC, 1, PI / 4);
}
// face k (it looks along k * 45 degrees from +u) of an octagon D across its flats about the tower's middle
Wall t_face(double D, int k) {
    const double a = k * PI / 4, R = D / 2 / COS8, a0 = a - PI / 8, a1 = a + PI / 8;
    return wall_out(R * m_cos(a0), T_CV + R * m_sin(a0), R * m_cos(a1), T_CV + R * m_sin(a1), m_cos(a), m_sin(a));
}
// an octagon's level top
void t_cap(MeshBuilder& mb, double D, double y, Col c) {
    const double R = D / 2 / COS8;
    for (int k = 0; k < 8; k++) {
        const double a0 = PI / 8 + k * PI / 4, a1 = a0 + PI / 4;
        tri(mb, P(0, T_CV, y), P(R * m_cos(a0), T_CV + R * m_sin(a0), y), P(R * m_cos(a1), T_CV + R * m_sin(a1), y), c, UP);
    }
}
// A storey of wall from y0 to y1 between s0 and s1 with n openings (a[i] to b[i], from g0 to g1, `in` deep): kind 0 an
// office's glass, 1 a shop's, 2 an open arch (dark)
void t_storey(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const double* a, const double* b, int n,
              double g0, double g1, double in, Col wallc, int kind, double share) {
    const int id = SEQ++;
    if (!CLOSE) {
        rect(mb, w, s0, s1, y0, y1, 0, wallc);
        for (int i = 0; i < n; i++) rect(mb, w, a[i], b[i], g0, g1, 0.1, kind == 0 ? office(id, i, 0, share) : kind == 1 ? shopglass(hash2(id * 17 + i, SEED)) : TDARK);
        return;
    }
    double s = s0;
    for (int i = 0; i < n; i++) {
        if (a[i] > s + 1e-6) rect(mb, w, s, a[i], y0, y1, 0, wallc);
        if (g0 > y0 + 1e-6) rect(mb, w, a[i], b[i], y0, g0, 0, wallc);
        if (y1 > g1 + 1e-6) rect(mb, w, a[i], b[i], g1, y1, 0, wallc);
        opening(mb, w, a[i], b[i], g0, g1, in, wallc, kind == 0 ? office(id, i, 0, share) : kind == 1 ? shopglass(hash2(id * 17 + i, SEED)) : TDARK);
        s = b[i];
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, y0, y1, 0, wallc);
}
// the crown on a wall's top from T_RF to T_PT: between the piers at p[0..np-1] a tall pointed opening to each `step` of
// wall (the top two storeys' height read as an arcade), a pinnacle on every pier
void t_crown(MeshBuilder& mb, const Wall& w, const double* p, int np, double step, double hpin) {
    rect(mb, w, 0, w.len, T_RF - 0.02, T_PT, 0, TTC);
    block(mb, w, -0.1, w.len + 0.1, T_PT - 0.3, T_PT, -0.35, 0.12, TTC, false);
    if (CLOSE) {
        face(mb, w.W(0, T_RF, -0.35), w.W(w.len, T_RF, -0.35), w.W(w.len, T_PT - 0.3, -0.35), w.W(0, T_PT - 0.3, -0.35), scale(TTC, 0.8), w.n * -1.0);
        for (int i = 0; i + 1 < np; i++) {
            const int n = (int)((p[i + 1] - p[i] - 0.8) / step + 0.5);
            for (int k = 0; k < n; k++) {
                const double m = p[i] + 0.4 + (p[i + 1] - p[i] - 0.8) * (k + 0.5) / n, hw = (p[i + 1] - p[i] - 0.8) / n * 0.30;
                rect(mb, w, m - hw, m + hw, T_RF + 0.5, T_PT - 1.3, 0.03, TDARK);
                wtri(mb, w, m - hw, T_PT - 1.3, m + hw, T_PT - 1.3, m, T_PT - 0.6, 0.03, TDARK);
            }
        }
    }
    for (int i = 0; i < np; i++) {
        double u, v; uv_of(w, m_clamp(p[i], 0.45, w.len - 0.45), -0.45, u, v);
        const bool end = i == 0 || i == np - 1;
        t_pin(mb, u, v, end ? 0.55 : 0.42, T_PT - 1.0, T_PT + hpin * (end ? 0.55 : 1.0), T_PT + hpin * (end ? 0.55 : 1.0) + 1.6);
    }
}

void mather(MeshBuilder& mb) {
    const double sh = 0.2;                     // the share of the offices lit after dark
    const Wall wf = wall_out(-T_HU, -T_HV, T_HU, -T_HV, 0, -1);        // Wacker Drive, s from the south-west corner
    const Wall wr = wall_out(-T_HU, T_VR, T_HU, T_VR, 0, 1);           // the rear wall
    const Wall wk[2] = {wall_out(-T_HU, -T_HV, -T_HU, T_VR, -1, 0), wall_out(T_HU, -T_HV, T_HU, T_VR, 1, 0)};      // the flanks, s from the front
    const double L = wf.len, cm = 2.75, bay = (L - 2 * cm) / 3;
    const Sec qf = {0, L, 3, cm, 1, 3, 3.9};
    // ---- the front: three wide bays of three windows between two narrow ones, the piers unbroken to the crown ----
    {
        // the ground storey: a shop's window in each wide bay, the doors in the middle one; a window in each narrow bay
        const double a[5] = {0.8, cm + 0.55, cm + bay + 0.55, cm + 2 * bay + 0.55, L - cm + 0.75}, b[5] = {cm - 0.75, cm + bay - 0.55, cm + 2 * bay - 0.55, L - cm - 0.55, L - 0.8};
        rect(mb, wf, 0, L, FY, 0.5, 0, scale(TTC, 0.9));
        t_storey(mb, wf, 0, L, 0.5, T_G, a, b, 5, 0.5, T_G - 0.9, 0.35, TTC, 1, sh);
        if (CLOSE) {
            rect(mb, wf, a[2] + 0.5, b[2] - 0.5, 0.05, 2.7, -0.3, K(0.16, 0.13, 0.10));                        // the doors
            block(mb, wf, a[2] - 0.2, b[2] + 0.2, T_G - 0.9, T_G - 0.55, 0, 0.5, TORN, true);                  // the entrance's hood
        }
        shaft(mb, wf, qf, T_G, 1, T_B1 - T_G, 0.75, 2.75, 0.3, TTC, TSP, sh);
        block(mb, wf, -0.08, L + 0.08, T_B1 - 0.22, T_B1 + 0.18, 0, 0.22, TTC, CLOSE);
        // the third to the sixth storeys: dark ornamented spandrels in the wide bays, an openwork band over them
        shaft(mb, wf, qf, T_B1, 4, T_F4, 1.25, 3.45, 0.35, TTC, TORN, sh);
        block(mb, wf, cm - 0.3, L - cm + 0.3, T_B2 - 0.15, T_B2 + 0.6, 0, 0.3, TTC, CLOSE);
        // eighteen storeys to the roof
        shaft(mb, wf, qf, T_B2, 18, T_FH, 0.95, 2.8, 0.35, TTC, TSP, sh);
        if (CLOSE) for (int i = 0; i <= 3; i++) {                                                             // the piers stand a little proud
            const double m = cm + i * bay; block(mb, wf, m - 0.3, m + 0.3, T_B1 + 0.2, T_RF, 0, 0.14, TTC, false);
        }
        const double p[6] = {0, cm, cm + bay, cm + 2 * bay, L - cm, L};
        t_crown(mb, wf, p, 6, 1.3, 3.4);
    }
    // ---- the flanks: plain, a column of windows next the front and one toward the rear, the crown along the top ----
    for (int e = 0; e < 2; e++) {
        const Wall& w = wk[e]; const double Lk = w.len;
        Cols cl; cl.n = 2; cl.w = 1.15; cl.c[0] = 2.3; cl.c[1] = Lk - 2.6;
        rect(mb, w, 0, Lk, FY, T_B1, 0, TFLANK);
        punched(mb, w, 0, Lk, T_B1, 4, T_F4, cl, 1.25, 3.45, 0.25, TFLANK, TTC, sh);
        punched(mb, w, 0, Lk, T_B2, 18, T_FH, cl, 0.95, 2.8, 0.25, TFLANK, TTC, sh);
        if (CLOSE) block(mb, w, 0, 0.9, FY, T_RF, 0, 0.14, TTC, false);                                         // the front's corner pier returns
        const double p[7] = {0, Lk * 0.17, Lk * 0.34, Lk * 0.5, Lk * 0.67, Lk * 0.84, Lk};
        t_crown(mb, w, p, 7, 1.3, 2.6);
    }
    // ---- the rear: the wall over the steps, the two steps ----
    plain(mb, wr, 0, L, T_H1, T_RF, T_B2, 18, T_FH, 2.9, 1.15, 0.95, 2.8, TFLANK, sh);
    parapet(mb, wr, 0, L, T_RF, 1.4, TFLANK, TTC);
    box(mb, -T_HU, T_HU, T_VR, T_V1, FY, T_H1, TFLANK, TAR);
    box(mb, -T_HU, T_HU, T_V1, T_HV, FY, T_H2, TFLANK, TAR);
    { const Wall w1 = wall_out(-T_HU, T_HV, T_HU, T_HV, 0, 1); plain(mb, w1, 0, L, T_B1, T_H2 - 0.6, T_B1, 5, T_F4, 2.9, 1.15, 1.25, 3.45, TFLANK, sh); }
    flat(mb, -T_HU, -T_HV, T_HU, T_VR, T_RF, TAR);
    // ---- the octagon ----
    // its foot behind the crown, a stout pinnacle on each corner
    for (int k = 0; k < 8; k++) {
        const Wall w = t_face(T_D0, k); rect(mb, w, 0, w.len, T_RF, T_Y0, 0, TTC);
        const double a = PI / 8 + k * PI / 4, R = T_D0 / 2 / COS8 - 0.5;
        t_pin(mb, R * m_cos(a), T_CV + R * m_sin(a), 0.6, T_RF, T_Y0 + 1.6, T_Y0 + 4.6);
    }
    t_cap(mb, T_D0, T_Y0, TAR);
    for (int i = 0; i < T_NS; i++) {
        const double D = T_D[i], y0 = i == 0 ? T_Y0 - 0.02 : T_Y[i], y1 = T_Y[i + 1], Lf = D * TAN8;
        for (int k = 0; k < 8; k++) {
            const Wall w = t_face(D, k);
            if (i < 3) {                       // storeys of windows between the corner piers: three abreast, then two
                const int nfl = i == 0 ? 4 : i == 1 ? 6 : 3; const double c0 = 0.75;
                const double yb = i == 0 ? T_Y[1] - 4 * T_FH - 0.3 : y0;
                const Sec q = {0, Lf, 1, c0, 0, i < 2 ? 3 : 2, Lf - 2 * c0};
                if (yb > y0) rect(mb, w, 0, Lf, y0, yb, 0, TTC);
                shaft(mb, w, q, yb, nfl, T_FH, 0.85, 2.75, 0.3, TTC, TSP, sh);
                rect(mb, w, 0, Lf, yb + nfl * T_FH - 0.01, y1, 0, TTC);
                if (CLOSE && i == 2) rect(mb, w, c0 + 0.2, Lf - c0 - 0.2, yb + nfl * T_FH + 0.3, y1 - 0.4, 0.03, TSP);      // the carved head under the fourth stage
            } else if (i == 3) {               // two tall windows with traceried heads
                const double a[2] = {0.7, Lf / 2 + 0.2}, b[2] = {Lf / 2 - 0.2, Lf - 0.7};
                t_storey(mb, w, 0, Lf, y0, y1, a, b, 2, y0 + 1.0, y1 - 1.2, 0.3, TTC, 0, sh);
                if (CLOSE) for (int q = 0; q < 2; q++) {
                    rect(mb, w, a[q], b[q], y1 - 2.3, y1 - 2.1, -0.22, TTC);
                    rect(mb, w, (a[q] + b[q]) / 2 - 0.06, (a[q] + b[q]) / 2 + 0.06, y0 + 1.0, y1 - 1.2, -0.22, TTC);
                }
            } else {                           // the belvedere: an open arch in each face
                const double a[1] = {0.75}, b[1] = {Lf - 0.75};
                t_storey(mb, w, 0, Lf, y0, y1, a, b, 1, y0 + 1.3, y1 - 1.5, 0.7, TTC, 2, sh);
                if (CLOSE) { rect(mb, w, Lf / 2 - 0.09, Lf / 2 + 0.09, y0 + 1.3, y1 - 1.5, -0.3, TTC); rect(mb, w, a[0], b[0], y0 + 1.3, y0 + 2.3, -0.3, TTC); }
            }
            block(mb, w, -0.05, Lf + 0.05, y1 - 0.35, y1, 0, 0.16, TTC, CLOSE);
            // the corner's buttress and its finial at the stage's head
            const double a = PI / 8 + k * PI / 4, R = D / 2 / COS8 - 0.15;
            const double up = i == 0 ? 3.2 : i == 4 ? 1.7 : 2.2;
            t_pin(mb, R * m_cos(a), T_CV + R * m_sin(a), i == 0 ? 0.48 : 0.34, y1 - 5.0, y1 + up * 0.45, y1 + up);
        }
        t_cap(mb, D, y1, TAR);
    }
    // the steep roof, the lantern and its cap
    {
        const double y[2] = {T_Y[T_NS], T_LB}, r[2] = {T_D[T_NS - 1] / 2 / COS8 - 0.3, T_LD / 2 / COS8 + 0.15};
        lathe(mb, 0, T_CV, y, r, 2, 8, TROOF, 1, PI / 8);
        const double y2[3] = {T_LB, T_LT, T_TOP}, r2[3] = {T_LD / 2 / COS8, T_LD / 2 / COS8, 0};
        lathe(mb, 0, T_CV, y2, r2, 3, 8, TTC, 1, PI / 8);
        if (CLOSE) for (int k = 0; k < 8; k++) { const Wall w = t_face(T_LD, k); rect(mb, w, 0.28, w.len - 0.28, T_LB + 0.4, T_LT - 0.45, 0.02, TDARK); }
    }
}
}   // namespace

// ======================= the American Furniture Mart =======================
namespace {
// The American Furniture Mart, 666 Lake Shore Drive (680 since 1988): the whole block between Lake Shore Drive, Erie
// Street, Huron Street and McClurg Court. The east part (Henry Raeder with Nimmons and Dunning, 1923-24), sixteen storeys
// of reinforced concrete; the west part (George C. Nimmons & Co. and N. Max Dunning, 1925-26), twenty storeys of steel,
// with the tower in the middle of its McClurg Court front ("The tower will face west on McClurg", Tribune, 8 February
// 1925), 474 ft to the top of the lantern on its blue and gold roof.
//  - The frame: u east along Erie and Huron Streets (the grid turned 0.9 degrees), v south, centred on the block. The
//    walls, the roofs and the tower are the county's lidar survey of 2022 (over the street, 180.5 m above the sea):
//    the west wall 167.7 m from the block's east tip, the north and south walls 65.6 m apart, the east end cut askew by
//    Lake Shore Drive (the Huron Street front 136.5 m long, the Erie Street front 167.7 m; so already on the air
//    photograph of 1938); the east part's roof 64.7 m, the west part's 80.5 m, their joint 25.3 m from the west wall;
//    the tower about 16.6 m square [the photograph of 2010 makes it nearer 18 m: 17.6 m drawn on the front], its eaves
//    120.8 m, the lantern's top 144.8 m (the cited 474 ft is 144.5 m).
//  - The fronts are from the photograph of 1924 (the east part), the architects' view in the Tribune of 8 February 1925,
//    a photograph of 1938 and one of 2010 of the McClurg Court front (Wikimedia Commons): bays of paired windows between
//    piers, a stone base of two storeys, a belt under the top three storeys; on the west front the corners' three top
//    storeys in terra cotta, a Gothic porch at the tower's foot, the tower's belfry of three tall windows to a face, a
//    turret with a spirelet on each corner, the steep roof with a dormer to each face, the lantern and its dome.
const double F_W = -83.85, F_E0 = 52.65, F_E1 = 83.85, F_HV = 32.8, F_J = -58.55;       // west wall; the east end's north and south corners; half the depth; the joint
const double F_B = 9.0, F_FH = 3.979, F_ER = 64.7, F_WF = 3.972, F_WR = 80.5, F_PAR = 1.2;
const double F_TV = 8.8, F_TE = F_W + 16.6;                                              // the tower: half its width on the front, its east face
const double F_TF = 3.9, F_T1 = F_WR + 7 * F_TF, F_T2 = 120.8, F_T3 = 122.3, F_T4 = 137.8, F_T5 = 142.4, F_TOP = 144.8;
// brown brick, the east part's lighter (the photographs of 1924 and 2010) [shades ESTIMATED]; stone and cream terra cotta;
// "blue and gold tower" (Tribune, 1925): the roof's blue and its gilt hips as they are today [in 1950 ASSUMED the same]
const Col FWB = K(0.50, 0.40, 0.30), FEB = K(0.60, 0.51, 0.39), FST = K(0.76, 0.72, 0.63), FTC = K(0.80, 0.76, 0.66),
          FBLUE = K(0.20, 0.36, 0.62), FGOLD = K(0.80, 0.66, 0.25), FDARK = K(0.10, 0.10, 0.10);

// A front of the loft building from s0 to s1: nb bays of paired windows between piers; the stone base of two storeys, n1
// storeys of brick, a belt, three more storeys and the parapet. Only what stands over ya is drawn.
void f_front(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, double cm, int n1, double fh, Col brick, double share, double ya = -1e9) {
    const double bay = (s1 - s0 - 2 * cm) / nb;
    const Sec q = {s0, s1, nb, cm, 0, 2, bay - 1.7};
    const double yb = F_B + n1 * fh, yr = yb + 3 * fh;
    if (ya < F_B) {
        rect(mb, w, s0, s1, FY, 0.6, 0, FST);
        shaft(mb, w, q, 0.6, 2, (F_B - 0.6) / 2, 0.5, 3.5, 0.3, FST, scale(FST, 0.86), share * 2);
        block(mb, w, s0, s1, F_B - 0.25, F_B + 0.2, 0, 0.2, FST, CLOSE);
    }
    shaft(mb, w, q, F_B, n1, fh, 1.0, 3.25, 0.3, brick, scale(brick, 0.9), share, ya);
    if (yb > ya) block(mb, w, s0, s1, yb - 0.25, yb + 0.3, 0, 0.22, FTC, CLOSE);
    shaft(mb, w, q, yb, 3, fh, 1.0, 3.25, 0.3, brick, scale(brick, 0.9), share, ya);
    rect(mb, w, s0, s1, yr - 0.01, yr + F_PAR - 0.25, 0, brick);
    block(mb, w, s0, s1, yr + F_PAR - 0.25, yr + F_PAR, -0.4, 0.15, FTC, CLOSE);
}
// a corner pavilion's top on a front of the west part: the top three storeys' piers and heads in terra cotta, a little gable
void f_pavilion(MeshBuilder& mb, const Wall& w, double s0, double s1) {
    const double yb = F_B + 15 * F_WF, yr = F_WR + F_PAR;
    if (CLOSE) {
        for (int i = 0; i <= 4; i++) { const double s = s0 + (s1 - s0) * i / 4; block(mb, w, s - 0.3, s + 0.3, yb, yr, 0, 0.2, FTC, false); }
        block(mb, w, s0, s1, F_WR - 0.9, yr, 0, 0.18, FTC, false);
    } else rect(mb, w, s0, s1, F_WR - 0.9, yr, 0.1, FTC);
    wtri(mb, w, s0 + 1.0, yr, s1 - 1.0, yr, (s0 + s1) / 2, yr + 2.6, 0.05, FTC);
}

void furniture_mart(MeshBuilder& mb) {
    const double sh = 0.1;                     // the share of the showrooms lit after dark
    const Wall wN = wall_out(F_W, -F_HV, F_E0, -F_HV, 0, -1);          // Huron Street, s from the west
    const Wall wS = wall_out(F_W, F_HV, F_E1, F_HV, 0, 1);             // Erie Street
    const Wall wE = wall_out(F_E0, -F_HV, F_E1, F_HV, 1, -0.4);        // Lake Shore Drive, askew
    const Wall wW = wall_out(F_W, -F_HV, F_W, F_HV, -1, 0);            // McClurg Court, s from the north
    const Wall wJ = wall_out(F_J, -F_HV, F_J, F_HV, 1, 0);             // the west part's east wall over the east part's roof
    const double LJ = F_J - F_W;                                       // the west part's length on the streets
    // ---- the east part: sixteen storeys ----
    f_front(mb, wN, LJ, wN.len, 18, 0.8, 11, F_FH, FEB, sh);
    f_front(mb, wS, LJ, wS.len, 23, 0.8, 11, F_FH, FEB, sh);
    f_front(mb, wE, 0, wE.len, 12, 0.8, 11, F_FH, FEB, sh);
    flat(mb, F_J, -F_HV, F_E0, F_HV, F_ER, TAR);
    tri(mb, P(F_E0, -F_HV, F_ER), P(F_E1, F_HV, F_ER), P(F_E0, F_HV, F_ER), TAR, UP);
    // its roof houses (the lidar survey; the tall one is on the photograph of 1924)
    box(mb, -0.5, 9.5, 2.0, 10.0, F_ER, 86.9, FEB, TAR);
    box(mb, -34.0, -15.5, 2.0, 22.5, F_ER, 69.6, FEB, TAR); box(mb, -3.7, 28.0, -2.8, 2.0, F_ER, 69.2, FEB, TAR); box(mb, 32.3, 46.5, 1.0, 8.5, F_ER, 69.2, FEB, TAR);
    // ---- the west part: twenty storeys ----
    f_front(mb, wN, 0, LJ, 4, 0.8, 15, F_WF, FWB, sh);
    f_front(mb, wS, 0, LJ, 4, 0.8, 15, F_WF, FWB, sh);
    f_front(mb, wJ, 0, wJ.len, 10, 0.8, 15, F_WF, FWB, sh, F_ER);
    // McClurg Court: a pavilion at either corner, two bays, the tower, two bays, a pavilion
    const double a0 = 10.6, a1 = F_HV - F_TV, a2 = F_HV + F_TV, a3 = 2 * F_HV - a0;
    f_front(mb, wW, 0, a0, 2, 0.9, 15, F_WF, FWB, sh); f_front(mb, wW, a0, a1, 2, 0.4, 15, F_WF, FWB, sh);
    f_front(mb, wW, a2, a3, 2, 0.4, 15, F_WF, FWB, sh); f_front(mb, wW, a3, 2 * F_HV, 2, 0.9, 15, F_WF, FWB, sh);
    f_pavilion(mb, wW, 0.3, a0 - 0.3); f_pavilion(mb, wW, a3 + 0.3, 2 * F_HV - 0.3);
    f_pavilion(mb, wN, 0.3, 10.3); f_pavilion(mb, wS, 0.3, 10.3);
    flat(mb, F_W, -F_HV, F_J, F_HV, F_WR, TAR);
    box(mb, F_TE, F_J - 0.4, -20.5, 12.0, F_WR, 85.7, FWB, TAR);                           // the house behind the tower (the lidar survey)
    // ---- the tower ----
    const Wall tW = wall_out(F_W, -F_TV, F_W, F_TV, -1, 0), tE = wall_out(F_TE, -F_TV, F_TE, F_TV, 1, 0);
    const Wall tN = wall_out(F_W, -F_TV, F_TE, -F_TV, 0, -1), tS = wall_out(F_W, F_TV, F_TE, F_TV, 0, 1);
    const Wall* t4[4] = {&tW, &tE, &tN, &tS};
    for (int k = 0; k < 4; k++) {
        const Wall& w = *t4[k]; const double L = w.len, cmt = 1.5, bay = (L - 2 * cmt) / 3;
        const Sec q = {0, L, 3, cmt, 0, 2, bay - 1.5};
        if (k == 0) {                          // the front runs down to the street: the stone base and the porch
            rect(mb, w, 0, L, FY, F_B, 0, FST);
            const double m = L / 2;
            block(mb, w, m - 4.2, m + 4.2, 0, 10.5, 0, 1.2, FST, false);
            wtri(mb, w, m - 4.2, 10.5, m + 4.2, 10.5, m, 13.6, 1.2, FST);
            rect(mb, w, m - 2.4, m + 2.4, 0.2, 6.2, 1.23, A(K(0.16, 0.14, 0.11), 0.05));
            wtri(mb, w, m - 2.4, 6.2, m + 2.4, 6.2, m, 9.0, 1.23, A(K(0.16, 0.14, 0.11), 0.05));
            if (CLOSE) for (int e = -1; e <= 1; e += 2) {
                double u, v; uv_of(w, m + e * 4.6, 0.9, u, v);
                const double y[3] = {0, 12.5, 15.5}, r[3] = {0.55, 0.55, 0}; lathe(mb, u, v, y, r, 3, 4, FST, 1, PI / 4);
            }
            shaft(mb, w, q, F_B, 18, F_WF, 1.0, 3.25, 0.3, FWB, scale(FWB, 0.9), sh);
        }
        shaft(mb, w, q, F_WR, 7, F_TF, 1.0, 3.2, 0.3, FWB, scale(FWB, 0.9), sh, k == 0 ? -1e9 : k == 1 ? 85.7 : F_WR);
        block(mb, w, -0.1, L + 0.1, F_T1 - 0.3, F_T1 + 0.5, 0, 0.3, FTC, CLOSE);
        // the belfry: three tall windows under traceried heads, the cornice
        rect(mb, w, 0, cmt, F_T1 + 0.5, F_T2, 0, FWB); rect(mb, w, L - cmt, L, F_T1 + 0.5, F_T2, 0, FWB);
        rect(mb, w, cmt, L - cmt, F_T1 + 0.5, F_T2, 0, FTC);
        const int id = SEQ++;
        for (int b = 0; b < 3; b++) {
            const double m = cmt + (b + 0.5) * bay, hw = bay / 2 - 0.9;
            rect(mb, w, m - hw, m + hw, F_T1 + 1.6, F_T2 - 4.6, 0.04, office(id, b, k, sh));
            wtri(mb, w, m - hw, F_T2 - 4.6, m + hw, F_T2 - 4.6, m, F_T2 - 1.4, 0.04, FDARK);
            if (CLOSE) { rect(mb, w, m - 0.08, m + 0.08, F_T1 + 1.6, F_T2 - 4.6, 0.07, FTC); rect(mb, w, m - hw, m + hw, F_T1 + 5.6, F_T1 + 5.9, 0.07, FTC); }
        }
        block(mb, w, -0.2, L + 0.2, F_T2, F_T3, 0, 0.35, FTC, CLOSE);
    }
    flat(mb, F_W, -F_TV, F_TE, F_TV, F_T3, TAR);
    // the corners' turrets and spirelets
    for (int e = 0; e < 4; e++) {
        const double u = e & 1 ? F_TE - 0.5 : F_W + 0.5, v = e & 2 ? F_TV - 0.5 : -F_TV + 0.5;
        const double y[4] = {F_T2 - 6.0, F_T3 + 4.2, F_T3 + 4.2, 134.6}, r[4] = {1.25, 1.25, 1.0, 0};
        lathe(mb, u, v, y, r, 4, CLOSE ? 8 : 4, FTC, 1, PI / 8);
    }
    // the steep roof: blue, its hips gilt, a dormer to each face; the lantern and its gilt dome
    {
        const double cu = (F_W + F_TE) / 2, hb = (F_TE - F_W) / 2 - 0.7, hv = F_TV - 0.7, ht = 1.7;
        const V3 b4[4] = {P(cu - hb, -hv, F_T3), P(cu + hb, -hv, F_T3), P(cu + hb, hv, F_T3), P(cu - hb, hv, F_T3)};
        const V3 p4[4] = {P(cu - ht, -ht, F_T4), P(cu + ht, -ht, F_T4), P(cu + ht, ht, F_T4), P(cu - ht, ht, F_T4)};
        const V3 out[4] = {S * -1.0, E, S, E * -1.0};
        for (int k = 0; k < 4; k++) {
            const int j = (k + 1) % 4; const V3 o = out[k], want = o + UP * 0.4;
            const V3 dk = normalize(b4[j] - b4[k]) * 0.45;
            face(mb, b4[k] + dk, b4[j] - dk, p4[j] - dk * 0.6, p4[k] + dk * 0.6, FBLUE, want);
            face(mb, b4[k], b4[k] + dk, p4[k] + dk * 0.6, p4[k], FGOLD, want); face(mb, b4[j] - dk, b4[j], p4[j], p4[j] - dk * 0.6, FGOLD, want);      // the gilt hips
            if (CLOSE) {                       // the dormer
                const V3 m0 = (b4[k] + b4[j]) * 0.5, m1 = (p4[k] + p4[j]) * 0.5, c = m0 + (m1 - m0) * 0.3, r = normalize(b4[j] - b4[k]);
                face(mb, c - r * 0.9 + o * 0.9, c + r * 0.9 + o * 0.9, c + r * 0.9 + o * 0.9 + UP * 3.0, c - r * 0.9 + o * 0.9 + UP * 3.0, FTC, o);
                tri(mb, c - r * 0.9 + o * 0.9 + UP * 3.0, c + r * 0.9 + o * 0.9 + UP * 3.0, c + o * 0.9 + UP * 4.4, FTC, o);
                face(mb, c - r * 0.45 + o * 0.93 + UP * 0.6, c + r * 0.45 + o * 0.93 + UP * 0.6, c + r * 0.45 + o * 0.93 + UP * 2.6, c - r * 0.45 + o * 0.93 + UP * 2.6, FDARK, o);
                face(mb, c - r * 0.9 + o * 0.9, c - r * 0.9 + o * 0.9 + UP * 3.0, c - r * 0.9 - o * 1.2 + UP * 3.0, c - r * 0.9 - o * 1.2, scale(FTC, 0.85), r * -1.0);
                face(mb, c + r * 0.9 + o * 0.9, c + r * 0.9 + o * 0.9 + UP * 3.0, c + r * 0.9 - o * 1.2 + UP * 3.0, c + r * 0.9 - o * 1.2, scale(FTC, 0.85), r);
            }
        }
        const double y[2] = {F_T4, F_T5}, r[2] = {1.7, 1.7};
        lathe(mb, cu, 0, y, r, 2, 8, FTC, 1, PI / 8);
        if (CLOSE) for (int k = 0; k < 8; k++) {
            const double a = k * PI / 4; const V3 o = H(m_cos(a), m_sin(a)), t = H(-m_sin(a), m_cos(a)), c = P(cu, 0, 0) + o * 1.6;
            face(mb, c - t * 0.33 + UP * (F_T4 + 0.8), c + t * 0.33 + UP * (F_T4 + 0.8), c + t * 0.33 + UP * (F_T5 - 0.8), c - t * 0.33 + UP * (F_T5 - 0.8), FDARK, o);
        }
        const double yd[4] = {F_T5, F_T5 + 0.9, F_T5 + 1.8, F_TOP}, rd[4] = {1.75, 1.45, 0.85, 0};
        lathe(mb, cu, 0, yd, rd, 4, 8, FGOLD, 1, PI / 8);
    }
}
}   // namespace

void mather_furniture_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3; SEQ = 0;
    if (m.kind == MODEL_MATHER) mather(mb);
    else furniture_mart(mb);
}
