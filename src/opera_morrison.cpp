// The Civic Opera Building (20 North Wacker Drive, 1929) and the Morrison Hotel with its tower (Clark and Madison
// Streets, 1925), as they stood in June 1950 (MODEL_CIVIC_OPERA, MODEL_MORRISON).
//  - The Civic Opera Building (Graham, Anderson, Probst & White, 1927-29; the Kemper Insurance Building from the end of
//    1948), the block between Wacker Drive, Madison Street, Washington Street and the river: a slab of twenty-two storeys
//    along Wacker Drive, a wing of the same height at either end running back to the river, the opera house between the
//    wings (the auditorium to the south, the stage house in the middle, the scenery floors and the Civic Theatre to the
//    north) behind a blank wall of limestone on the river, and on the slab a tower of forty-five storeys under a hipped
//    "peak roof", 555 ft over the sidewalk. Its masses and every height are the county's lidar survey of 2022 (Illinois
//    State Geological Survey, IL_Cook_DSM_2022), checked against the photographs of 1929 and of the 1950s (Chicagology), the
//    Chicago Tribune of 16 January 1928, 4 November 1929 and 10 January 1959, the orthophotograph of 2018 and OpenStreetMap's
//    outline (way 124865443). On its roof in 1950 the masts of two television stations (WENR-TV, from September 1948, its
//    aerial 670 ft over the ground; WNBQ, from October 1948, 625 ft: Television Digest's directory of 1949), and over the
//    river front the letters KEMPER INSURANCE (a photograph of between 1948 and 1959; in place by June 1950 ASSUMED).
// docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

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
// a level quad of four corners in the plan (a roof that is not a rectangle)
void flat4(MeshBuilder& mb, double u0, double v0, double u1, double v1, double u2, double v2, double u3, double v3, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v1, y), P(u2, v2, y), P(u3, v3, y), c, UP);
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
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side n
void text3(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, const char* s, double height, double th, double gap, Col c, double nl = 1) {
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
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n, nl);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}
// lettering on a wall, centred at (s, y), d out of it, reading left to right as one faces the wall from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d, double nl = 1) {
    const V3 right = cross(w.n * -1.0, UP);
    text3(mb, w.W(s, y, d), right, UP, w.n, str, height, th, gap, c, nl);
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
// nb bays between margins cm, in each a pair of windows `gap` apart (centre to centre)
Cols cols_pairs(double s0, double s1, int nb, double cm, double gap, double w) {
    Cols r; r.n = 0; r.w = w;
    const double bay = (s1 - s0 - 2 * cm) / nb;
    for (int b = 0; b < nb && r.n < 46; b++) { const double m = s0 + cm + (b + 0.5) * bay; r.c[r.n++] = m - gap / 2; r.c[r.n++] = m + gap / 2; }
    return r;
}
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

// ============================================================================================================================
// The Civic Opera Building
// ============================================================================================================================
namespace {
// The frame: u east, v south along Wacker Drive, centred on OpenStreetMap's outline (63.8 m by 121 m with the colonnade),
// the street grid turned 1.1 degrees. The plan and the heights (over the Wacker Drive sidewalk, 182.7 m above the sea) from
// the lidar survey of 2022:
//  - the fronts on Washington Street (v = -60.3) and Madison Street (+60.3), 120.6 m apart (the Tribune's 400 ft); the wall
//    on Wacker Drive at u = 25.2 and before it the colonnade, 5.6 m deep, 111 m long (the Tribune's 365 ft), its roof 11.3 m;
//    the river wall a broken line, from u = -20.3 at Washington Street to -28.8 a little south of the middle and -31.3 at
//    Madison Street (45.5 m on Washington Street, 56.5 m on Madison Street: the Tribune's 150 and 190 ft);
//  - the wings 20.4 m wide (to |v| = 39.9), their attic's top 88.2 m; the slab between them 19.9 m deep (u from 5.3), its
//    roof 85.2 m (the Tribune's "270 feet"); the tower on it 58.4 m long (|v| < 29.2) to a parapet at 154.5 m, a shoulder at
//    either end 13.4 by 6.7 m to 140.4 m, the middle of its river face standing 1.2 m forward and rising to 165.8 m; over the
//    parapet an attic set back to 160.5 m and the hipped roof, its ridge 40 m long at 168.9 m (555 ft: 169.2 m);
//  - the opera house between the wings: the auditorium's roof 29.5 m, the stage house 54.0 m, the scenery floors north of
//    it 49.0 m, the block along the river south of the stage 47.2 m, a lower bay next to either wing 39.8 m.
const double O_VN = -60.3, O_VS = 60.3, O_UE = 25.2, O_UC = 30.8, O_WV = 39.9, O_SW = 5.3;
const double O_TV = 29.2, O_SHV = 35.9, O_SHU0 = 9.0, O_SHU1 = 22.4, O_PV = 8.5, O_PU = 4.1;
const double O_CV = 55.5, O_CP = 46.5;                    // the colonnade's ends, and where its end pavilions begin
double o_river(double v) { return v < 5 ? -20.3 - 8.5 * (v + 60.3) / 65.3 : -28.8 - 2.5 * (v - 5) / 55.3; }
// Storeys [ESTIMATED from the photograph of 6 September 1929, sixteen rows of windows between the base and the wings' top
// arcade]: the base of three storeys to 14.6 m; the fourth storey between two belts, to 18.3 m; fifteen storeys of 3.66 m to
// 73.2 m; the top three in tall openings between the piers to 84.4 m; the slab's roof 85.2 m, the wings' attic 88.2 m. The
// tower's storeys 3.647 m: fifteen to the shoulders' roofs, three in tall arched openings (to 150.85 m) and one with round
// windows under the parapet (154.5 m).
const double O_B1 = 14.6, O_B2 = 18.3, O_FH = 3.66, O_A0 = O_B2 + 15 * O_FH, O_A1 = 84.4, O_RF = 85.2, O_WT = 88.2;
const double O_TFH = 3.647, O_T15 = O_RF + 15 * O_TFH, O_SH = 140.4, O_T18 = O_RF + 18 * O_TFH, O_TP = 154.5, O_AT = 160.5, O_RG = 168.9;
const double O_AU0 = 8.0, O_AU1 = 22.9, O_AV = 26.2, O_RU = 15.45, O_RV = 20.2;       // the attic under the roof, and the ridge
const double O_COL = 11.3;                                                             // the colonnade's roof
const double O_AUD = 29.5, O_RIV = 47.2, O_FLY = 54.0, O_NB = 49.0, O_NOTCH = 39.8, O_LOWN = 33.0;
const double O_WY0 = 0.85, O_WY1 = 2.75;                  // a window: its sill and head over the floor
// Indiana limestone, gray with the soot of twenty years (the colour photograph of 1968); the rear walls over the opera house's
// roofs buff brick [ASSUMED]; the peak roof gray (the orthophotograph of 2018; its covering not found), its gutters copper
const Col OL = K(0.60, 0.575, 0.53), OL_L = K(0.655, 0.63, 0.585), OL_D = K(0.50, 0.48, 0.445), OBRICK = K(0.60, 0.545, 0.46),
          OMETAL = K(0.20, 0.19, 0.17), OROOF = K(0.31, 0.31, 0.32), OCOPPER = K(0.36, 0.50, 0.44), OSTEEL = K(0.34, 0.35, 0.36);
// The letters KEMPER INSURANCE over the river front, as the photograph published with the Tribune's article of 10 January
// 1959 shows them (taken after the television masts went up in 1948): KEMPER standing on a frame along the roof's west
// eaves, INSURANCE on the wall under the parapet. Lumbermens Mutual Casualty, of the Kemper group, bought the building on 30
// November 1948 and renamed it; when the sign went up is not found [in place by June 1950: ASSUMED]. Not lit here after dark:
// no source for its lighting.
// NOT DRAWN since 29 December 2026 (the owner's rule: no name that is still someone's today; docs/DATA.md, "Names and emblems
// still in use taken off"): the frame goes with the letters, so nothing stands empty on the roof.
const bool O_KEMPER_SIGN = false;

// the wings' top on a face: three storeys' windows in one tall opening to each bay between the piers, a balcony's band at
// their sills, a lintel over them, and the attic: the piers carried up as finials, a darker panel between them
void o_arcade(MeshBuilder& mb, const Wall& w, const Sec& q, double share) {
    const int id = SEQ++;
    const double bay = q.nb > 0 ? (q.s1 - q.s0 - 2 * q.cm) / q.nb : 0, rec = 0.75, ow = q.bw + 0.25;
    block(mb, w, q.s0, q.s1, O_A0 - 0.35, O_A0 + 0.25, 0, 0.3, OL_L, CLOSE);                 // the band at the arcade's foot
    // the margins: plain, a small window on each storey
    for (int e = 0; e < 2; e++) {
        const double a = e ? q.s1 - q.cm : q.s0, b = e ? q.s1 : q.s0 + q.cm;
        if (q.cm < 0.05) continue;
        rect(mb, w, a, b, O_A0 + 0.25, O_A1, 0, OL);
        if (q.cwin && q.cm > 1.8) for (int j = 0; j < 3; j += CLOSE ? 1 : 3) {
            const int k = CLOSE ? j : 2;
            rect(mb, w, (a + b) / 2 - 0.5, (a + b) / 2 + 0.5, O_A0 + j * O_FH + O_WY0, O_A0 + k * O_FH + O_WY1, 0.04, office(id, 80 + e, j, share));
        }
    }
    for (int b = 0; b <= q.nb; b++) {                                                       // the piers
        const double a = b == 0 ? q.s0 + q.cm : q.s0 + q.cm + (b - 0.5) * bay + ow / 2;
        const double c = b == q.nb ? q.s1 - q.cm : q.s0 + q.cm + (b + 0.5) * bay - ow / 2;
        if (c > a + 1e-6) rect(mb, w, a, c, O_A0 + 0.25, O_A1, 0, OL);
    }
    for (int b = 0; b < q.nb; b++) {
        const double m = q.s0 + q.cm + (b + 0.5) * bay, a = m - ow / 2, c = m + ow / 2;
        if (!CLOSE) { rect(mb, w, a, c, O_A0 + 0.25, O_A1 - 0.5, -rec, office(id, b, 0, share)); rect(mb, w, a, c, O_A1 - 0.5, O_A1, 0, OL); continue; }
        face(mb, w.W(a, O_A0 + 0.25, 0), w.W(a, O_A1 - 0.5, 0), w.W(a, O_A1 - 0.5, -rec), w.W(a, O_A0 + 0.25, -rec), scale(OL, 0.74), w.t);
        face(mb, w.W(c, O_A0 + 0.25, 0), w.W(c, O_A1 - 0.5, 0), w.W(c, O_A1 - 0.5, -rec), w.W(c, O_A0 + 0.25, -rec), scale(OL, 0.74), w.t * -1.0);
        face(mb, w.W(a, O_A1 - 0.5, 0), w.W(c, O_A1 - 0.5, 0), w.W(c, O_A1 - 0.5, -rec), w.W(a, O_A1 - 0.5, -rec), scale(OL, 0.55), UP * -1.0);
        rect(mb, w, a, c, O_A1 - 0.5, O_A1, 0, OL);
        for (int j = 0; j < 3; j++) {                                                       // the three storeys' glass, metal spandrels between
            const double f0 = O_A0 + 0.25 + j * (O_A1 - 0.75 - O_A0) / 3, f1 = O_A0 + 0.25 + (j + 1) * (O_A1 - 0.75 - O_A0) / 3;
            rect(mb, w, a, c, f0, f0 + 0.75, -rec, OMETAL);
            rect(mb, w, a, m - 0.09, f0 + 0.75, f1, -rec - 0.04, office(id, b, j, share)); rect(mb, w, m + 0.09, c, f0 + 0.75, f1, -rec - 0.04, office(id + 5, b, j, share));
            rect(mb, w, m - 0.09, m + 0.09, f0 + 0.75, f1, -rec, OMETAL);
        }
    }
}
// the attic over a wing's arcade: the wall to the band's top, a darker panel over each bay between the piers' heads, and the
// finials the piers end in
void o_attic(MeshBuilder& mb, const Wall& w, const Sec& q) {
    const double bay = q.nb > 0 ? (q.s1 - q.s0 - 2 * q.cm) / q.nb : 0, ow = q.bw + 0.25;
    rect(mb, w, q.s0, q.s1, O_A1, O_WT - 0.25, 0, OL);
    block(mb, w, q.s0, q.s1, O_WT - 0.25, O_WT, -0.45, 0.06, OL_L, CLOSE);
    if (CLOSE) face(mb, w.W(q.s0, O_RF + 0.3, -0.45), w.W(q.s1, O_RF + 0.3, -0.45), w.W(q.s1, O_WT - 0.25, -0.45), w.W(q.s0, O_WT - 0.25, -0.45), scale(OL, 0.75), w.n * -1.0);
    for (int b = 0; b < q.nb; b++) {
        const double m = q.s0 + q.cm + (b + 0.5) * bay;
        rect(mb, w, m - ow / 2 + 0.15, m + ow / 2 - 0.15, O_A1 + 0.55, O_WT - 0.55, 0.02, OL_D);
    }
    if (!CLOSE) return;
    for (int b = 0; b <= q.nb; b++) {                                                       // the finials
        const double s = q.s0 + q.cm + b * bay;
        if (s < q.s0 + 0.4 || s > q.s1 - 0.4) continue;
        block(mb, w, s - 0.45, s + 0.45, O_A1 + 0.3, O_WT + 0.7, 0, 0.16, OL_L, false);
        block(mb, w, s - 0.28, s + 0.28, O_WT + 0.7, O_WT + 1.25, -0.2, 0.12, OL_L, false);
    }
}
// the base of a street front off Wacker Drive: three storeys of limestone to the balconies' band at 14.6 m: in each bay a
// tall opening under a pediment (bronze grilles before the glass), over it a wreath; the fourth storey over the band between
// carved panels, to the belt at 18.3 m
void o_base(MeshBuilder& mb, const Wall& w, const Sec& q, int door, double share) {
    const int id = SEQ++;
    const double bay = q.nb > 0 ? (q.s1 - q.s0 - 2 * q.cm) / q.nb : 0, hw = m_min(1.55, q.bw / 2 + 0.25);
    const Col dark = scale(OL, 0.80);
    if (!CLOSE) {
        rect(mb, w, q.s0, q.s1, FY, O_B2, 0, OL);
        for (int b = 0; b < q.nb; b++) {
            const double m = q.s0 + q.cm + (b + 0.5) * bay;
            rect(mb, w, m - hw, m + hw, 0.9, 8.6, 0.1, A(K(0.14, 0.13, 0.115), b == door ? 0.03 : 1.0));
            rect(mb, w, m - q.bw / 2, m + q.bw / 2, O_B1 + O_WY0, O_B1 + O_WY1, 0.1, office(id, b, 3, share));
        }
        return;
    }
    // the wall between and over the openings
    double s = q.s0;
    for (int b = 0; b < q.nb; b++) {
        const double m = q.s0 + q.cm + (b + 0.5) * bay;
        rect(mb, w, s, m - hw, FY, O_B1, 0, OL); s = m + hw;
        rect(mb, w, m - hw, m + hw, 8.6, O_B1, 0, OL);
        if (b == door) {                                                                    // an entrance: bronze doors, a lit transom
            opening(mb, w, m - hw, m + hw, FY, 8.6, 0.9, OL, A(K(0.15, 0.135, 0.11), 0.03));
            block(mb, w, m - hw, m + hw, 2.7, 3.0, -0.9, -0.6, OMETAL, true);
            for (int k = -1; k <= 1; k++) rect(mb, w, m + k * hw * 0.62 - 0.04, m + k * hw * 0.62 + 0.04, 0, 2.7, -0.86, OMETAL);
        } else {
            rect(mb, w, m - hw, m + hw, FY, 1.0, 0, OL);
            opening(mb, w, m - hw, m + hw, 1.0, 8.6, 0.5, OL, A(K(0.13, 0.125, 0.115), 1.0));
            for (int k = -2; k <= 2; k++) rect(mb, w, m + k * hw * 0.38 - 0.035, m + k * hw * 0.38 + 0.035, 1.0, 8.6, -0.44, OMETAL);     // the grille
            for (int k = 1; k < 5; k++) rect(mb, w, m - hw, m + hw, 1.0 + k * 1.52 - 0.035, 1.0 + k * 1.52 + 0.035, -0.44, OMETAL);
        }
        block(mb, w, m - hw - 0.3, m + hw + 0.3, 8.6, 8.95, 0, 0.3, OL_L, true);              // the lintel and the pediment
        wtri(mb, w, m - hw - 0.3, 8.95, m + hw + 0.3, 8.95, m, 10.0, 0.3, OL_L);
        wtri(mb, w, m - hw - 0.05, 8.95, m + hw + 0.05, 8.95, m, 9.75, 0.32, dark);
        for (int k = 0; k < 8; k++) {                                                       // the wreath over it
            const double a0 = 2 * PI * k / 8, a1 = 2 * PI * (k + 1) / 8, r0 = 0.55, r1 = 0.8;
            face(mb, w.W(m + r0 * m_cos(a0), 12.0 + r0 * m_sin(a0), 0.06), w.W(m + r1 * m_cos(a0), 12.0 + r1 * m_sin(a0), 0.06),
                 w.W(m + r1 * m_cos(a1), 12.0 + r1 * m_sin(a1), 0.06), w.W(m + r0 * m_cos(a1), 12.0 + r0 * m_sin(a1), 0.06), OL_L, w.n);
        }
    }
    rect(mb, w, s, q.s1, FY, O_B1, 0, OL);
    // the band of the balconies, the fourth storey between carved panels, the belt
    block(mb, w, q.s0, q.s1, O_B1 - 0.5, O_B1, 0, 0.22, OL_L, true);
    for (int b = 0; b < q.nb; b++) {
        const double m = q.s0 + q.cm + (b + 0.5) * bay;
        block(mb, w, m - q.bw / 2 - 0.35, m + q.bw / 2 + 0.35, O_B1 - 0.5, O_B1 + 0.75, 0.22, 0.6, OL_L, true);
    }
    double x = q.s0;
    for (int b = 0; b < q.nb; b++) {
        const double m = q.s0 + q.cm + (b + 0.5) * bay, a = m - q.bw / 2, c = m + q.bw / 2;
        rect(mb, w, x, a, O_B1, O_B2, 0, dark); x = c;
        rect(mb, w, a, c, O_B1, O_B1 + O_WY0, 0, dark); rect(mb, w, a, c, O_B1 + O_WY1, O_B2, 0, dark);
        opening(mb, w, a, m - 0.1, O_B1 + O_WY0, O_B1 + O_WY1, 0.25, dark, office(id, b, 3, share));
        opening(mb, w, m + 0.1, c, O_B1 + O_WY0, O_B1 + O_WY1, 0.25, dark, office(id + 3, b, 3, share));
        rect(mb, w, m - 0.1, m + 0.1, O_B1 + O_WY0, O_B1 + O_WY1, 0, dark);
    }
    rect(mb, w, x, q.s1, O_B1, O_B2, 0, dark);
    block(mb, w, q.s0, q.s1, O_B2 - 0.3, O_B2 + 0.15, 0, 0.2, OL_L, true);
}
// a whole face of a wing: the base, the shaft, the arcade and the attic
void o_wing_face(MeshBuilder& mb, const Wall& w, const Sec& q, int door, double share) {
    o_base(mb, w, q, door, share);
    shaft(mb, w, q, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), share);
    o_arcade(mb, w, q, share);
    o_attic(mb, w, q);
}
// a television mast on the roof: a steel pole on a braced foot, the aerial's bays on its upper part (a superturnstile's
// "bat wings"), a red lamp on its top
void o_mast(MeshBuilder& mb, double u, double v, double y0, double ya, double yt, int nbay) {
    const double r = CLOSE ? 0.22 : 0.35;
    box(mb, u - 0.9, u + 0.9, v - 0.9, v + 0.9, y0 - 1.2, y0 + 0.5, OSTEEL, OSTEEL);
    const double ys[3] = {y0 + 0.5, ya, yt}, rs[3] = {r, r * 0.7, r * 0.45};
    lathe(mb, u, v, ys, rs, 3, CLOSE ? 6 : 4, OSTEEL);
    const double h = (yt - ya) / nbay;
    for (int b = 0; b < nbay; b++)
        for (int k = 0; k < 2; k++) {                                                       // a pair of wings each way
            const V3 d = k ? H(1, 0) : H(0, 1), c = P(u, v, ya + (b + 0.5) * h);
            const double wl = 0.42 * h, hh = 0.36 * h;
            face(mb, c - d * wl - UP * hh * 0.35, c - UP * hh, c + UP * hh, c - d * wl + UP * hh * 0.35, OSTEEL, k ? H(0, 1) : H(1, 0));
            face(mb, c + d * wl - UP * hh * 0.35, c - UP * hh, c + UP * hh, c + d * wl + UP * hh * 0.35, OSTEEL, k ? H(0, 1) : H(1, 0));
            face(mb, c - d * wl - UP * hh * 0.35, c - UP * hh, c + UP * hh, c - d * wl + UP * hh * 0.35, OSTEEL, k ? H(0, -1) : H(-1, 0));
            face(mb, c + d * wl - UP * hh * 0.35, c - UP * hh, c + UP * hh, c + d * wl + UP * hh * 0.35, OSTEEL, k ? H(0, -1) : H(-1, 0));
        }
    box(mb, u - 0.2, u + 0.2, v - 0.2, v + 0.2, yt, yt + 0.4, REDLAMP, REDLAMP);
}

void civic_opera(MeshBuilder& mb) {
    SEQ = 0;
    const double sh = 0.2;                     // the share of the offices lit after dark
    const double L = O_VS - O_VN;
    // ---- the Wacker Drive front (east), s from Washington Street ----
    const Wall we = wall_out(O_UE, O_VN, O_UE, O_VS, 1, 0);
    const double sW = -O_WV - O_VN;            // a wing's width along the front
    const Sec qe[3] = {{0, sW, 5, 0.9, 0, 2, 2.5}, {sW, L - sW, 15, 0, 0, 2, 3.0}, {L - sW, L, 5, 0.9, 0, 2, 2.5}};
    // the base behind the colonnade: an opening to each of its bays, the lobbies lit; beyond its ends the corners' stone
    {
        const int id = SEQ++;
        const double c0 = -O_CV - O_VN, c1 = L - c0, nb = 20, bw = (c1 - c0) / nb;         // (the colonnade's eighteen bays and its two pavilions)
        rect(mb, we, 0, c0, FY, O_B1, 0, OL); rect(mb, we, c1, L, FY, O_B1, 0, OL);
        rect(mb, we, c0, c1, 9.2, O_B1, 0, OL);
        for (int b = 0; b <= nb; b++) rect(mb, we, c0 + b * bw - (b ? 0.8 : 0), c0 + b * bw + (b < nb ? 0.8 : 0), FY, 9.2, 0, OL);
        for (int b = 0; b < nb; b++) {
            const double a = c0 + b * bw + 0.8, c = c0 + (b + 1) * bw - 0.8;
            const bool door = b == 0 || b == 1 || b == nb - 1 || b == nb - 2 || b == nb / 2 - 1 || b == nb / 2;    // the opera's, the theatre's and the offices' entrances
            const Col g = A(K(0.16, 0.145, 0.115), door ? 0.02 : 0.03 + 0.1 * hash2(id, b));
            opening(mb, we, a, c, 0, 9.2, 0.6, OL, g);
            if (!CLOSE) continue;
            rect(mb, we, a, c, FY, 0, -0.6, OL);
            block(mb, we, a, c, 3.0, 3.3, -0.6, -0.4, OMETAL, true);                        // the bronze frames
            for (int k = 1; k < 4; k++) rect(mb, we, a + (c - a) * k / 4 - 0.04, a + (c - a) * k / 4 + 0.04, 0, 9.2, -0.55, OMETAL);
            rect(mb, we, a, c, 6.1, 6.2, -0.55, OMETAL);
        }
    }
    // the fourth storey over the colonnade's roof, between the belts
    {
        const int id = SEQ++;
        const Col dark = scale(OL, 0.80);
        rect(mb, we, 0, L, O_B1, O_B2, 0, dark);
        block(mb, we, 0, L, O_B1 - 0.5, O_B1, 0, 0.22, OL_L, CLOSE);
        block(mb, we, 0, L, O_B2 - 0.3, O_B2 + 0.15, 0, 0.2, OL_L, CLOSE);
        for (int k = 0; k < 3; k++) {
            const Sec& q = qe[k]; const double bay = (q.s1 - q.s0 - 2 * q.cm) / q.nb;
            for (int b = 0; b < q.nb; b++) {
                const double m = q.s0 + q.cm + (b + 0.5) * bay;
                rect(mb, we, m - q.bw / 2, m - 0.1, O_B1 + O_WY0, O_B1 + O_WY1, CLOSE ? 0.03 : 0.1, office(id, b + 20 * k, 3, sh));
                rect(mb, we, m + 0.1, m + q.bw / 2, O_B1 + O_WY0, O_B1 + O_WY1, CLOSE ? 0.03 : 0.1, office(id + 3, b + 20 * k, 3, sh));
            }
        }
    }
    // the shaft: the wings' ends in five bays, the slab in fifteen; under the tower the fifth to the ninth storeys' spandrels
    // of dark metal, eleven tall strips with a carved head (the photograph of 2015)
    shaft(mb, we, qe[0], O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
    shaft(mb, we, qe[2], O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
    {
        const double bay = (L - 2 * sW) / 15;
        const Sec side0 = {sW, sW + 2 * bay, 2, 0, 0, 2, 3.0}, side1 = {L - sW - 2 * bay, L - sW, 2, 0, 0, 2, 3.0}, mid = {sW + 2 * bay, L - sW - 2 * bay, 11, 0, 0, 2, 3.0};
        shaft(mb, we, side0, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
        shaft(mb, we, side1, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
        shaft(mb, we, mid, O_B2, 5, O_FH, O_WY0, O_WY1, 0.45, OL, OMETAL, sh);
        shaft(mb, we, mid, O_B2 + 5 * O_FH, 10, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
        if (CLOSE) for (int b = 0; b < 11; b++) {
            const double m = mid.s0 + (b + 0.5) * bay;
            block(mb, we, m - 1.7, m + 1.7, O_B2 + 5 * O_FH - 0.1, O_B2 + 5 * O_FH + 0.5, 0, 0.18, OL_L, true);
            wtri(mb, we, m - 1.2, O_B2 + 5 * O_FH + 0.5, m + 1.2, O_B2 + 5 * O_FH + 0.5, m, O_B2 + 5 * O_FH + 1.05, 0.1, OL_L);
        }
        // the slab's top between a wing and the tower: its three storeys in the arcade's openings, a parapet
        o_arcade(mb, we, side0, sh); o_arcade(mb, we, side1, sh);
        parapet(mb, we, sW, sW + 2 * bay, O_A1, O_RF + 1.1 - O_A1, OL, OL_L); parapet(mb, we, L - sW - 2 * bay, L - sW, O_A1, O_RF + 1.1 - O_A1, OL, OL_L);
        // the tower's face over the slab's roof line
        shaft(mb, we, mid, O_A0, 3, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
        rect(mb, we, mid.s0, mid.s1, O_A0 + 3 * O_FH, O_RF, 0, OL);
    }
    o_arcade(mb, we, qe[0], sh); o_arcade(mb, we, qe[2], sh);
    o_attic(mb, we, qe[0]); o_attic(mb, we, qe[2]);
    // ---- the colonnade on Wacker Drive ----
    {
        const Wall wc = wall_out(O_UC, -O_CV, O_UC, O_CV, 1, 0);                             // its outer face, s from the north
        const double Lc = 2 * O_CV, pv = O_CV - O_CP, nb = 18, bw = (Lc - 2 * pv) / nb, top = O_COL - 0.9;
        const Col stone = OL_L;
        // the floor (the sidewalk under it) and the roof
        flat(mb, O_UE, -O_CV, O_UC, O_CV, O_COL, TAR);
        if (CLOSE) flat(mb, O_UE, -O_CV, O_UC, O_CV, 0.12, scale(OL, 0.85));
        if (CLOSE) face(mb, P(O_UE, -O_CV, 8.6), P(O_UC, -O_CV, 8.6), P(O_UC, O_CV, 8.6), P(O_UE, O_CV, 8.6), scale(OL, 0.7), UP * -1.0);   // the ceiling
        // the entablature and the balustrade, along the front and across the two ends
        const Wall ends[2] = {wall_out(O_UE, -O_CV, O_UC, -O_CV, 0, -1), wall_out(O_UE, O_CV, O_UC, O_CV, 0, 1)};
        block(mb, wc, 0, Lc, 8.6, top, -0.9, 0, stone, true);
        block(mb, wc, -0.25, Lc + 0.25, top - 0.45, top, 0, 0.3, scale(stone, 1.04), true);
        block(mb, wc, 0, Lc, top, O_COL + 0.15, -0.3, 0, stone, false);
        for (int e = 0; e < 2; e++) {
            block(mb, ends[e], 0, O_UC - O_UE, 8.6, top, -0.9, 0, stone, true);
            block(mb, ends[e], 0, O_UC - O_UE + 0.25, top - 0.45, top, 0, 0.3, scale(stone, 1.04), true);
            block(mb, ends[e], 0, O_UC - O_UE, top, O_COL + 0.15, -0.3, 0, stone, false);
        }
        if (CLOSE) for (double x = pv + 0.45; x < Lc - pv; x += 0.9) block(mb, wc, x - 0.14, x + 0.14, top - 0.8, top - 0.45, 0, 0.22, stone, true);   // the modillions
        // the columns between the bays: fluted shafts on square bases, carved capitals
        for (int b = 0; b <= nb; b++) {
            const double s = pv + b * bw;
            double cu, cv; uv_of(wc, s, -0.75, cu, cv);
            if (!CLOSE) { if (b % 2 == 0) rect(mb, wc, s - 0.55, s + 0.55, 0, 8.6, -0.2, stone); continue; }
            box(mb, cu - 0.7, cu + 0.7, cv - 0.7, cv + 0.7, FY, 0.9, stone, stone);
            const double ys[2] = {0.9, 7.7}, rs[2] = {0.58, 0.5};
            lathe(mb, cu, cv, ys, rs, 2, 10, stone);
            box(mb, cu - 0.72, cu + 0.72, cv - 0.72, cv + 0.72, 7.7, 8.6, scale(stone, 1.05), stone);
        }
        // a lantern hung in each bay ("fifty-five massive lanterns and lamps ... along the 365 feet of the colonnade", 1929)
        if (!CLOSE) rect(mb, wc, pv, Lc - pv, 5.9, 6.4, -2.8, LAMPW);                          // (far off: their light as one line)
        for (int b = 0; CLOSE && b < nb; b++) {
            double cu, cv; uv_of(wc, pv + (b + 0.5) * bw, -2.8, cu, cv);
            box(mb, cu - 0.22, cu + 0.22, cv - 0.22, cv + 0.22, 5.6, 6.7, LAMPW, LAMPW);
            if (CLOSE) { box(mb, cu - 0.03, cu + 0.03, cv - 0.03, cv + 0.03, 6.7, 8.6, OMETAL, OMETAL); box(mb, cu - 0.28, cu + 0.28, cv - 0.28, cv + 0.28, 6.7, 6.85, OMETAL, OMETAL); }
        }
        // the pavilion at either end: piers and two columns, the opening between them, a segmental pediment with its carving
        // (Henry Hering's), the opera house's name on the south one and the theatre's on the north
        for (int e = 0; e < 2; e++) {
            const double a = e ? Lc - pv : 0, c = e ? Lc : pv, m = (a + c) / 2;
            block(mb, wc, a, a + 1.5, FY, 8.6, -1.5, 0.12, stone, false); block(mb, wc, c - 1.5, c, FY, 8.6, -1.5, 0.12, stone, false);
            block(mb, wc, a, c, 8.6, top + 0.6, -0.9, 0.12, stone, true);
            block(mb, wc, a - 0.3, c + 0.3, top + 0.6, top + 1.0, 0, 0.45, scale(stone, 1.04), true);
            const int n = CLOSE ? 10 : 4; const double hw = (c - a) / 2 + 0.3, rise = 2.5;
            for (int k = 0; k < n; k++) {                                                   // the pediment's curve
                const double f0 = -1 + 2.0 * k / n, f1 = -1 + 2.0 * (k + 1) / n;
                const double y0 = top + 1.0 + rise * (1 - f0 * f0), y1 = top + 1.0 + rise * (1 - f1 * f1);
                face(mb, wc.W(m + f0 * hw, top + 1.0, 0.25), wc.W(m + f1 * hw, top + 1.0, 0.25), wc.W(m + f1 * hw, y1, 0.25), wc.W(m + f0 * hw, y0, 0.25), scale(stone, 0.97), wc.n);
                face(mb, wc.W(m + f0 * hw, y0, 0.45), wc.W(m + f1 * hw, y1, 0.45), wc.W(m + f1 * hw, y1, -1.2), wc.W(m + f0 * hw, y0, -1.2), scale(stone, 1.03), UP);
                if (CLOSE) face(mb, wc.W(m + f0 * hw, y0 - 0.3, 0.45), wc.W(m + f1 * hw, y1 - 0.3, 0.45), wc.W(m + f1 * hw, y1, 0.45), wc.W(m + f0 * hw, y0, 0.45), scale(stone, 1.06), wc.n);
            }
            if (CLOSE) {
                block(mb, wc, m - 1.0, m + 1.0, top + 1.2, top + 3.2, 0.25, 0.55, scale(stone, 1.05), false);      // the cartouche and its figures
                block(mb, wc, m - 3.0, m - 1.1, top + 1.15, top + 2.2, 0.25, 0.5, stone, false); block(mb, wc, m + 1.1, m + 3.0, top + 1.15, top + 2.2, 0.25, 0.5, stone, false);
                letters(mb, wc, m, top + 0.15, e ? "THE CIVIC OPERA HOUSE" : "THE CIVIC THEATRE", 0.42, 0.07, 1.5, scale(OL, 0.55), 0.14);
                for (int k = -1; k <= 1; k += 2) {                                          // the two columns in the opening
                    double cu, cv; uv_of(wc, m + k * ((c - a) / 2 - 2.4), -0.75, cu, cv);
                    box(mb, cu - 0.7, cu + 0.7, cv - 0.7, cv + 0.7, FY, 0.9, stone, stone);
                    const double ys[2] = {0.9, 7.7}, rs[2] = {0.58, 0.5};
                    lathe(mb, cu, cv, ys, rs, 2, 10, stone);
                    box(mb, cu - 0.72, cu + 0.72, cv - 0.72, cv + 0.72, 7.7, 8.6, scale(stone, 1.05), stone);
                }
            }
        }
    }
    // ---- the wings' other faces ----
    const double rwN = o_river(O_VN), rwS = o_river(O_VS), rwNi = o_river(-O_WV), rwSi = o_river(O_WV);
    const Wall wn = wall_out(rwN, O_VN, O_UE, O_VN, 0, -1);            // Washington Street, s from the river
    const Wall ws = wall_out(rwS, O_VS, O_UE, O_VS, 0, 1);             // Madison Street, s from the river
    const Wall wnw = wall_out(rwN, O_VN, rwNi, -O_WV, -1, 0);          // the north wing's end on the river, s from Washington Street
    const Wall wsw = wall_out(rwSi, O_WV, rwS, O_VS, -1, 0);           // the south wing's end on the river, s from the opera house
    o_wing_face(mb, wn, Sec{0, wn.len, 7, 4.95, 1, 2, 2.5}, 3, sh);
    o_wing_face(mb, ws, Sec{0, ws.len, 9, 5.35, 1, 2, 2.5}, 4, sh);
    o_wing_face(mb, wnw, Sec{0, wnw.len, 2, 3.0, 1, 3, 4.2}, -1, sh);        // (two wide bays of three windows: the photographs of 1929 and the 1950s)
    o_wing_face(mb, wsw, Sec{0, wsw.len, 2, 3.0, 1, 3, 4.2}, -1, sh);
    // their inner faces over the opera house's roofs (the low bays next to them, 39.8 m and less), and the attics
    {
        const Wall wni = wall_out(rwNi, -O_WV, O_SW, -O_WV, 0, 1), wsi = wall_out(rwSi, O_WV, O_SW, O_WV, 0, -1);
        const Sec qn = {0, wni.len, 5, 1.2, 0, 2, 2.5}, qs = {0, wsi.len, 6, 1.6, 0, 2, 2.5};
        shaft(mb, wni, qn, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh, O_LOWN - 4);
        shaft(mb, wsi, qs, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh, O_AUD);
        o_arcade(mb, wni, qn, sh); o_arcade(mb, wsi, qs, sh); o_attic(mb, wni, qn); o_attic(mb, wsi, qs);
        // the slab's river face between a wing and the tower's shoulder, and the wing's attic's return over the slab's roof
        const Wall an = wall_out(O_SW, -O_WV, O_UE, -O_WV, 0, 1), as = wall_out(O_SW, O_WV, O_UE, O_WV, 0, -1);
        rect(mb, an, 0, an.len, O_RF, O_WT, 0, OL); rect(mb, as, 0, as.len, O_RF, O_WT, 0, OL);
    }
    // the wings' roofs (the river ends askew) and the slab's between the wings and the tower
    flat4(mb, rwN, O_VN, O_UE, O_VN, O_UE, -O_WV, rwNi, -O_WV, O_WT - 0.3, TAR);
    flat4(mb, rwSi, O_WV, O_UE, O_WV, O_UE, O_VS, rwS, O_VS, O_WT - 0.3, TAR);
    flat(mb, O_SW, -O_WV, O_UE, -O_TV, O_RF, TAR); flat(mb, O_SW, O_TV, O_UE, O_WV, O_RF, TAR);
    if (CLOSE) for (int e = 0; e < 2; e++) {                           // a penthouse and a flagpole on each wing
        const double v0 = e ? O_WV + 6 : O_VN + 6;
        box(mb, 12.0, 18.5, v0, v0 + 6.5, O_WT - 0.3, O_WT + 2.2, OBRICK, TAR);
        const double pu = o_river(e ? O_VS - 3 : O_VN + 3) + 3.2, pvv = e ? O_VS - 3 : O_VN + 3;
        box(mb, pu - 0.09, pu + 0.09, pvv - 0.09, pvv + 0.09, O_WT - 0.3, O_WT + 11, OSTEEL, OSTEEL);
    }
    // ---- the slab's and the tower's river face (west), s from the north: over the opera house's roofs ----
    const Wall ww = wall_out(O_SW, -O_WV, O_SW, O_WV, -1, 0);
    {
        const double a0 = O_WV - O_TV;                                  // where the tower's face begins along this wall
        // the slab beside the tower: two bays each side, their top in the arcade's openings
        const Sec s0 = {0, a0, 2, 0, 0, 2, 2.6}, s1 = {2 * O_WV - a0, 2 * O_WV, 2, 0, 0, 2, 2.6};
        shaft(mb, ww, s0, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh, O_LOWN);
        shaft(mb, ww, s1, O_B2, 15, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh, O_AUD);
        o_arcade(mb, ww, s0, sh); o_arcade(mb, ww, s1, sh);
        parapet(mb, ww, 0, a0, O_A1, O_RF + 1.1 - O_A1, OL, OL_L); parapet(mb, ww, 2 * O_WV - a0, 2 * O_WV, O_A1, O_RF + 1.1 - O_A1, OL, OL_L);
    }
    // ---- the tower ----
    // Its long faces (the photograph of the river face, 1929): a flank of three bays at either end, 16.7 m, a narrow strip,
    // and the middle 18.8 m; on the river the middle stands forward and rises past the parapet to an arched head. The top
    // four storeys: three in tall arched openings over the flanks' bays, a round window over each in the storey under the
    // parapet. The Wacker Drive face the same without the middle's projection [its middle ASSUMED: eleven even bays, the
    // photograph of 2015 shows the flanks' tall openings].
    {
        const double TL = 2 * O_TV, a0 = O_WV - O_TV;
        // one long face: its sections along `w` (flank: one whose top is the tall arched openings); on the river side the
        // slab's storeys under the tower too, over the opera house's roofs
        auto longface = [&](const Wall& w, const Sec* all, const bool* flank, int nsec, bool river, double ya) {
            const int id = SEQ++;
            for (int k = 0; k < nsec; k++) {
                const Sec& q = all[k];
                if (q.nb == 0) continue;
                if (river) {
                    shaft(mb, w, q, O_B2, 18, O_FH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh, ya);              // the slab's storeys under the tower
                    rect(mb, w, q.s0, q.s1, O_B2 + 18 * O_FH, O_RF, 0, OL);
                }
                shaft(mb, w, q, O_RF, flank[k] ? 15 : 19, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
                if (!flank[k]) continue;
                // the flanks' top: three storeys in a tall arched opening to each bay, a round window over it
                const double bay = (q.s1 - q.s0 - 2 * q.cm) / q.nb, ow = 3.0, rec = 0.8, ys = O_T18 - 1.5;
                rect(mb, w, q.s0, q.s0 + q.cm + (bay - ow) / 2, O_T15, O_TP, 0, OL);
                for (int b = 0; b < q.nb; b++) {
                    const double m = q.s0 + q.cm + (b + 0.5) * bay, a = m - ow / 2, c = m + ow / 2;
                    rect(mb, w, c, b + 1 < q.nb ? m + bay - ow / 2 : q.s1, O_T15, O_TP, 0, OL);
                    rect(mb, w, a, c, O_T15, O_T15 + 0.7, 0, OL_L);
                    rect(mb, w, a, c, O_T18, O_TP, 0, OL);
                    wtri(mb, w, a, ys, a, O_T18, m, O_T18, 0, OL); wtri(mb, w, c, ys, m, O_T18, c, O_T18, 0, OL);      // the arch's spandrels
                    rect(mb, w, a, c, O_T15 + 0.7, O_T18, -rec, office(id, b + 10 * k, 0, sh * 0.6));
                    if (CLOSE) {
                        face(mb, w.W(a, O_T15 + 0.7, 0), w.W(a, ys, 0), w.W(a, ys, -rec), w.W(a, O_T15 + 0.7, -rec), scale(OL, 0.74), w.t);
                        face(mb, w.W(c, O_T15 + 0.7, 0), w.W(c, ys, 0), w.W(c, ys, -rec), w.W(c, O_T15 + 0.7, -rec), scale(OL, 0.74), w.t * -1.0);
                        for (int j = 1; j < 3; j++) rect(mb, w, a, c, O_T15 + 0.7 + j * 3.4 - 0.35, O_T15 + 0.7 + j * 3.4 + 0.35, -rec + 0.04, OMETAL);
                        rect(mb, w, m - 0.09, m + 0.09, O_T15 + 0.7, O_T18, -rec + 0.04, OMETAL);
                        for (int i = 0; i < 8; i++) {                    // the round window, its carved ring
                            const double b0 = 2 * PI * i / 8, b1 = 2 * PI * (i + 1) / 8, r0 = 0.7, r1 = 1.05, yc = (O_T18 + O_TP) / 2 - 0.1;
                            tri(mb, w.W(m, yc, 0.03), w.W(m + r0 * m_cos(b0), yc + r0 * m_sin(b0), 0.03), w.W(m + r0 * m_cos(b1), yc + r0 * m_sin(b1), 0.03), office(id, b + 10 * k, 5, sh * 0.5), w.n);
                            face(mb, w.W(m + r0 * m_cos(b0), yc + r0 * m_sin(b0), 0.08), w.W(m + r1 * m_cos(b0), yc + r1 * m_sin(b0), 0.08),
                                 w.W(m + r1 * m_cos(b1), yc + r1 * m_sin(b1), 0.08), w.W(m + r0 * m_cos(b1), yc + r0 * m_sin(b1), 0.08), OL_L, w.n);
                        }
                    } else rect(mb, w, m - 0.7, m + 0.7, O_T18 + 1.0, O_TP - 1.2, 0.08, office(id, b + 10 * k, 5, sh * 0.5));
                }
            }
            // the parapet: the piers' heads as finials, a coping
            const double t0 = all[0].s0, t1 = all[nsec - 1].s1;
            block(mb, w, t0, t1, O_TP - 0.3, O_TP + 1.0, -0.4, 0.08, OL_L, CLOSE);
            if (CLOSE) for (int k = 0; k < nsec; k++) {
                const Sec& q = all[k]; if (!flank[k] || q.nb == 0) continue;
                const double bay = (q.s1 - q.s0 - 2 * q.cm) / q.nb;
                for (int b = 0; b <= q.nb; b++) block(mb, w, q.s0 + q.cm + b * bay - 0.4, q.s0 + q.cm + b * bay + 0.4, O_TP - 2.2, O_TP + 2.0, 0, 0.16, OL_L, false);
            }
        };
        {
            // Wacker Drive: eleven even bays over the slab's, the three at either end the flanks
            const double t0 = -O_TV - O_VN, bay = TL / 11;
            const Sec se[3] = {{t0, t0 + 3 * bay, 3, 0, 0, 2, 3.0}, {t0 + 3 * bay, t0 + 8 * bay, 5, 0, 0, 2, 3.0}, {t0 + 8 * bay, t0 + TL, 3, 0, 0, 2, 3.0}};
            const bool fe[3] = {true, false, true};
            longface(we, se, fe, 3, false, 0);
            // the river: a flank of three bays, a strip of single windows, the middle (below), the same again
            const double fl = 16.7, st = O_TV - O_PV - fl;
            const Sec sr[5] = {{a0, a0 + fl, 3, 0.75, 0, 2, 2.7}, {a0 + fl, a0 + fl + st, 1, 0, 0, 1, 1.25}, {a0 + fl + st, a0 + TL - fl - st, 0, 0, 0, 0, 0},
                               {a0 + TL - fl - st, a0 + TL - fl, 1, 0, 0, 1, 1.25}, {a0 + TL - fl, a0 + TL, 3, 0.75, 0, 2, 2.7}};
            const bool fr[5] = {true, false, false, false, true};
            longface(ww, sr, fr, 5, true, O_AUD);
        }
        // the middle of the river face: standing forward, three tall lights between piers running up to an arched head
        {
            const Wall wp = wall_out(O_PU, -O_PV, O_PU, O_PV, -1, 0);
            const double PL = 2 * O_PV, top = 163.6;
            const Sec side0 = {0, 5.2, 1, 0.9, 0, 2, 2.7}, side1 = {PL - 5.2, PL, 1, 0.9, 0, 2, 2.7};
            const int nfl = (int)((O_TP - O_FLY) / O_TFH);
            const double y0 = O_TP - nfl * O_TFH;
            rect(mb, wp, 0, PL, O_FLY, y0, 0, OL);
            shaft(mb, wp, side0, y0, nfl, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            shaft(mb, wp, side1, y0, nfl, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            // the three lights: a recess the whole height, the glass in strips with metal spandrels
            const int id = SEQ++;
            rect(mb, wp, 5.2, 5.9, y0, top, 0, OL); rect(mb, wp, PL - 5.9, PL - 5.2, y0, top, 0, OL);
            for (int k = 0; k < 3; k++) {
                const double a = 5.9 + k * (PL - 11.8) / 3 + 0.25, c = 5.9 + (k + 1) * (PL - 11.8) / 3 - 0.25;
                rect(mb, wp, a - 0.25, a, y0, top - 3, 0, OL_L); rect(mb, wp, c, c + 0.25, y0, top - 3, 0, OL_L);
                rect(mb, wp, a, c, y0, top - 3, -0.6, OMETAL);
                for (int j = 0; j < nfl + 1; j += CLOSE ? 1 : 3) {
                    const int kk = CLOSE ? j : (j + 2 < nfl ? j + 2 : nfl);
                    rect(mb, wp, a, c, y0 + j * O_TFH + O_WY0, m_min(y0 + kk * O_TFH + O_WY1, top - 3.2), -0.56, office(id, k, j, sh));
                }
            }
            rect(mb, wp, 5.9, PL - 5.9, top - 3, top, 0, OL);
            rect(mb, wp, 0, 5.2, O_TP, top, 0, OL); rect(mb, wp, PL - 5.2, PL, O_TP, top, 0, OL);
            // its returns to the tower's face, and the arched head over it
            const Wall r0 = wall_out(O_PU, -O_PV, O_SW, -O_PV, 0, -1), r1 = wall_out(O_PU, O_PV, O_SW, O_PV, 0, 1);
            rect(mb, r0, 0, r0.len, O_FLY, top, 0, OL); rect(mb, r1, 0, r1.len, O_FLY, top, 0, OL);
            const int n = CLOSE ? 8 : 4;
            for (int k = 0; k < n; k++) {
                const double f0 = -1 + 2.0 * k / n, f1 = -1 + 2.0 * (k + 1) / n, hw = O_PV, rise = 2.2;
                const double ya = top + rise * (1 - f0 * f0), yb = top + rise * (1 - f1 * f1);
                face(mb, wp.W(O_PV + f0 * hw, top, 0), wp.W(O_PV + f1 * hw, top, 0), wp.W(O_PV + f1 * hw, yb, 0), wp.W(O_PV + f0 * hw, ya, 0), OL_L, wp.n);
                face(mb, wp.W(O_PV + f0 * hw, ya, 0), wp.W(O_PV + f1 * hw, yb, 0), wp.W(O_PV + f1 * hw, yb, -(O_AU0 + 2.5 - O_PU)), wp.W(O_PV + f0 * hw, ya, -(O_AU0 + 2.5 - O_PU)), OROOF, UP);
            }
            if (CLOSE) block(mb, wp, O_PV - 1.3, O_PV + 1.3, top + 0.2, top + 2.0, 0, 0.3, OL_L, false);           // the carved cartouche in the head
        }
        // the tower's ends over the slab's roof: beside and over the shoulders
        const Wall tn = wall_out(O_SW, -O_TV, O_UE, -O_TV, 0, -1), ts = wall_out(O_SW, O_TV, O_UE, O_TV, 0, 1);       // s from the river side
        for (int e = 0; e < 2; e++) {
            const Wall& w = e ? ts : tn; const double a = O_SHU0 - O_SW, c = O_SHU1 - O_SW, Lw = w.len;
            shaft(mb, w, Sec{0, a, 1, 0, 0, 1, 1.2}, O_RF, 15, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            shaft(mb, w, Sec{c, Lw, 1, 0, 0, 1, 1.1}, O_RF, 15, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            // the top over the shoulder: three tall arched openings and their round windows, as the flanks'
            const int id = SEQ++;
            rect(mb, w, 0, Lw, O_T15, O_T15 + 0.7, 0, OL_L);
            const double ow = 3.0, ys = O_T18 - 1.5, rec = 0.8;
            double x = 0;
            for (int b = 0; b < 3; b++) {
                const double m = Lw * (b + 0.5) / 3, p = m - ow / 2, q = m + ow / 2;
                rect(mb, w, x, p, O_T15 + 0.7, O_TP, 0, OL); x = q;
                rect(mb, w, p, q, O_T18, O_TP, 0, OL);
                wtri(mb, w, p, ys, p, O_T18, m, O_T18, 0, OL); wtri(mb, w, q, ys, m, O_T18, q, O_T18, 0, OL);
                rect(mb, w, p, q, O_T15 + 0.7, O_T18, -rec, office(id, b, 0, sh * 0.6));
                if (CLOSE) {
                    face(mb, w.W(p, O_T15 + 0.7, 0), w.W(p, ys, 0), w.W(p, ys, -rec), w.W(p, O_T15 + 0.7, -rec), scale(OL, 0.74), w.t);
                    face(mb, w.W(q, O_T15 + 0.7, 0), w.W(q, ys, 0), w.W(q, ys, -rec), w.W(q, O_T15 + 0.7, -rec), scale(OL, 0.74), w.t * -1.0);
                    for (int j = 1; j < 3; j++) rect(mb, w, p, q, O_T15 + 0.7 + j * 3.4 - 0.35, O_T15 + 0.7 + j * 3.4 + 0.35, -rec + 0.04, OMETAL);
                }
                rect(mb, w, m - 0.7, m + 0.7, O_T18 + 1.0, O_TP - 1.2, 0.06, office(id, b, 5, sh * 0.5));
            }
            rect(mb, w, x, Lw, O_T15 + 0.7, O_TP, 0, OL);
            block(mb, w, 0, Lw, O_TP - 0.3, O_TP + 1.0, -0.4, 0.08, OL_L, CLOSE);
            if (CLOSE) for (int b = 0; b <= 3; b++) block(mb, w, m_max(0, Lw * b / 3 - 0.4), m_min(Lw, Lw * b / 3 + 0.4), O_TP - 2.2, O_TP + 2.0, 0, 0.16, OL_L, false);
            // the shoulder: its three faces and its roof, a stepped parapet with finials
            const double sv = e ? 1 : -1, v0 = sv * O_TV, v1 = sv * O_SHV;
            const Wall so = wall_out(O_SHU0, v1, O_SHU1, v1, 0, sv), sa = wall_out(O_SHU0, v0, O_SHU0, v1, -1, 0), sb = wall_out(O_SHU1, v0, O_SHU1, v1, 1, 0);
            shaft(mb, so, Sec{0, so.len, 2, 1.3, 1, 2, 2.6}, O_RF, 15, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            shaft(mb, sa, Sec{0, sa.len, 1, 0.9, 0, 2, 2.6}, O_RF, 15, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            shaft(mb, sb, Sec{0, sb.len, 1, 0.9, 0, 2, 2.6}, O_RF, 15, O_TFH, O_WY0, O_WY1, 0.3, OL, scale(OL, 0.9), sh);
            const Wall* s3[3] = {&so, &sa, &sb};
            for (int k = 0; k < 3; k++) {
                parapet(mb, *s3[k], 0, s3[k]->len, O_T15, O_SH + 1.0 - O_T15, OL, OL_L);
                if (CLOSE) { block(mb, *s3[k], 0, 0.9, O_T15 - 1.5, O_SH + 2.2, 0, 0.16, OL_L, false); block(mb, *s3[k], s3[k]->len - 0.9, s3[k]->len, O_T15 - 1.5, O_SH + 2.2, 0, 0.16, OL_L, false); }
            }
            flat(mb, O_SHU0, m_min(v0, v1), O_SHU1, m_max(v0, v1), O_SH, TAR);
        }
        // ---- the crown: the ledge behind the parapet, the attic set back, the hipped roof, the copper gutters ----
        flat(mb, O_SW, -O_TV, O_UE, O_TV, O_TP, TAR);
        const Wall at[4] = {wall_out(O_AU1, -O_AV, O_AU1, O_AV, 1, 0), wall_out(O_AU0, -O_AV, O_AU0, O_AV, -1, 0), wall_out(O_AU0, -O_AV, O_AU1, -O_AV, 0, -1), wall_out(O_AU0, O_AV, O_AU1, O_AV, 0, 1)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = at[k];
            plain(mb, w, 0, w.len, O_TP, O_AT, O_TP, 1, O_AT - O_TP, k < 2 ? 4.4 : 3.6, 1.3, 1.6, 4.2, OL, sh * 0.5);
            block(mb, w, -0.3, w.len + 0.3, O_AT - 0.35, O_AT + 0.1, 0, 0.35, OCOPPER, CLOSE);
        }
        {
            const V3 a = P(O_AU0 - 0.3, -O_AV - 0.3, O_AT), b = P(O_AU1 + 0.3, -O_AV - 0.3, O_AT), c = P(O_AU1 + 0.3, O_AV + 0.3, O_AT), d = P(O_AU0 - 0.3, O_AV + 0.3, O_AT);
            const V3 r0 = P(O_RU, -O_RV, O_RG), r1 = P(O_RU, O_RV, O_RG);
            const int n = CLOSE ? 10 : 1;
            for (int i = 0; i < n; i++) {
                const double f0 = (double)i / n, f1 = (double)(i + 1) / n, shd = n > 1 ? (i % 2 ? 1.03 : 0.97) : 1.0;
                face(mb, mix(b, c, f0), mix(b, c, f1), mix(r0, r1, f1), mix(r0, r1, f0), scale(OROOF, 1.0 * shd), E + UP * 0.5);
                face(mb, mix(a, d, f0), mix(a, d, f1), mix(r0, r1, f1), mix(r0, r1, f0), scale(OROOF, 0.9 * shd), E * -1.0 + UP * 0.5);
            }
            tri(mb, a, b, r0, scale(OROOF, 0.96), S * -1.0 + UP * 0.5); tri(mb, d, c, r1, scale(OROOF, 0.93), S + UP * 0.5);
            if (CLOSE) { box(mb, O_RU - 1.4, O_RU + 1.4, -13.5, -10.0, O_RG - 2.0, O_RG + 0.9, OBRICK, TAR); box(mb, O_RU - 1.4, O_RU + 1.4, 9.0, 12.5, O_RG - 2.0, O_RG + 0.9, OBRICK, TAR); }   // two penthouses on the ridge (the orthophotograph)
        }
        // the two television masts on the ridge: WENR-TV's (channel 7, 670 ft) at the south end, WNBQ's (channel 5, 625 ft)
        // toward the north [which stood at which end, and their forms, ESTIMATED from the photograph of the 1950s]
        o_mast(mb, O_RU, O_RV - 1.5, O_RG, 198.6, 209.8, 6);
        o_mast(mb, O_RU, -O_RV + 6.5, O_RG, 183.5, 197.5, 3);
        // KEMPER on its frame along the river side's eaves, INSURANCE on the wall under the parapet
        if (O_KEMPER_SIGN) {
            const Wall sg = wall_out(O_PU - 0.4, O_AV, O_PU - 0.4, -O_AV, -1, 0);
            const Col white = K(0.92, 0.91, 0.87);
            letters(mb, sg, O_AV + 0.5, O_TP + 5.6, "KEMPER", 6.2, 1.1, 2.3, white, 0.2);
            if (CLOSE) for (double x = O_AV - 18; x <= O_AV + 19; x += 6.0) block(mb, sg, x - 0.08, x + 0.08, O_TP - 1.0, O_TP + 8.8, 0, 0.1, OSTEEL, false);
            if (CLOSE) for (int r = 0; r < 3; r++) block(mb, sg, O_AV - 18.5, O_AV + 19.5, O_TP + 2.4 + r * 3.1, O_TP + 2.55 + r * 3.1, 0, 0.12, OSTEEL, false);
            const Wall wl = wall_out(O_SW, O_TV, O_SW, -O_TV, -1, 0);
            letters(mb, wl, O_TV + 0.5, O_T18 + 0.6, "INSURANCE", 3.9, 0.72, 2.5, white, 1.7);
        }
    }
    // ---- the opera house between the wings ----
    {
        const double vN0 = -O_WV, vN1 = -33.5, vP0 = -O_PV, vP1 = O_PV + 0.5, vS1 = 33.9, vS2 = O_WV;
        // the blocks behind the river wall (their roofs; their walls where they stand over a lower roof)
        auto roof4 = [&](double v0, double v1, double ue, double y) { flat4(mb, o_river(v0), v0, ue, v0, ue, v1, o_river(v1), v1, y, TAR); };
        roof4(vN0, vN1, O_SW, O_LOWN); roof4(vN1, vP0, O_SW, O_NB); roof4(vP0, vP1, O_SW, O_FLY);
        roof4(vP1, vS1, -15.9, O_RIV); roof4(vS1, vS2, -15.9, O_NOTCH);
        flat(mb, -15.9, vP1, O_SW, vS2, O_AUD, TAR);
        box(mb, o_river(vN0) + 0.4, -16.5, vN0, vN1, O_LOWN, O_NOTCH, OBRICK, TAR);       // the low bay by the north wing, on the river
        const Wall xs[6] = {
            wall_out(o_river(vN1), vN1, O_SW, vN1, 0, -1),                                  // the scenery floors' north wall over the low roof
            wall_out(o_river(vP0), vP0, O_SW, vP0, 0, -1),                                  // the stage house's north wall
            wall_out(o_river(vP1), vP1, O_SW, vP1, 0, 1),                                   // its south wall, over the auditorium and the river block
            wall_out(-15.9, vP1, -15.9, vS1, 1, 0),                                         // the river block's east wall, over the auditorium
            wall_out(-15.9, vS1, -15.9, vS2, 1, 0),
            wall_out(o_river(vS1), vS1, -15.9, vS1, 0, 1)};
        const double ya[6] = {O_LOWN, O_NB, O_AUD, O_AUD, O_AUD, O_NOTCH}, yb[6] = {O_NB, O_FLY, O_FLY, O_RIV, O_NOTCH, O_RIV};
        for (int k = 0; k < 6; k++) plain(mb, xs[k], 0, xs[k].len, ya[k], yb[k] + 0.8, 0, k == 1 || k == 2 ? 0 : 14, 3.9, 4.6, 1.3, 1.0, 2.9, OBRICK, k == 3 ? 0.08 : 0.0);      // (the stage house's own walls blank)
        if (CLOSE) { box(mb, -9.0, -1.0, 14.0, 24.0, O_AUD, O_AUD + 1.6, OBRICK, TAR); box(mb, -22.0, -12.0, -5.0, 3.0, O_FLY, O_FLY + 2.2, OBRICK, TAR); }   // roof houses
        // the river wall: limestone, blank to the balconies' band, then the tall windows of five storeys between piers; the
        // stage house's front in the middle, taller, an arched window over a balcony on carved brackets, a curved head
        struct Part { double v0, v1, top; int kind; };                  // kind 0: a low bay by a wing, 1: a wall of five strips, 2: the middle
        const Part parts[5] = {{vN0, vN1, O_NOTCH, 0}, {vN1, vP0, O_NB, 1}, {vP0, vP1 - 0.5, O_FLY, 2}, {vP1 - 0.5, vS1, O_NB, 1}, {vS1, vS2, O_NOTCH, 0}};
        const double BAL = 25.5, WH = 45.4;
        for (int k = 0; k < 5; k++) {
            const Part& p = parts[k];
            const Wall w = wall_out(o_river(p.v0), p.v0, o_river(p.v1), p.v1, -1, 0);
            const int id = SEQ++; const double Lw = w.len;
            rect(mb, w, 0, Lw, FY, 2.2, 0, scale(OL, 0.9));                                // the dock's storey
            if (CLOSE) for (double x = 1.6; x < Lw - 1.0; x += 3.3) rect(mb, w, x - 0.8, x + 0.8, FY + 0.4, 1.2, 0.03, K(0.12, 0.12, 0.115));
            block(mb, w, 0, Lw, 2.2, 2.7, 0, 0.2, OL_L, CLOSE);
            if (p.kind == 0) {                                          // a column of windows up the bay, a parapet
                rect(mb, w, 0, Lw, 2.7, p.top + 1.2, 0, OL);
                for (int j = 0; j < 9; j += CLOSE ? 1 : 3) rect(mb, w, Lw / 2 - 1.3, Lw / 2 + 1.3, 5.0 + j * 3.8 + 0.9, 5.0 + (CLOSE ? j : j + 2) * 3.8 + 2.9, 0.05, office(id, 0, j, 0.1));
                block(mb, w, 0, Lw, p.top + 0.9, p.top + 1.2, -0.4, 0.08, OL_L, CLOSE);
                continue;
            }
            const double top = p.kind == 2 ? p.top + 0.6 : p.top + 1.8;
            if (p.kind == 1) {
                const int ns = 5; const double m0 = 1.6, bw = (Lw - 2 * m0) / ns, ow = 2.3;
                rect(mb, w, 0, Lw, 2.7, BAL, 0, OL);
                rect(mb, w, 0, Lw, WH, top, 0, OL);
                block(mb, w, 0, Lw, top - 0.3, top, -0.4, 0.08, OL_L, CLOSE);
                double x = 0;
                for (int b = 0; b < ns; b++) {
                    const double m = m0 + (b + 0.5) * bw, a = m - ow / 2, c = m + ow / 2;
                    rect(mb, w, x, a, BAL, WH, 0, OL); x = c;
                    rect(mb, w, a, c, BAL, WH, -0.7, OMETAL);
                    for (int j = 0; j < 5; j += CLOSE ? 1 : 5) rect(mb, w, a + 0.12, c - 0.12, BAL + 0.9 + j * 3.9, BAL + (CLOSE ? j : 4) * 3.9 + 3.4, -0.66, office(id, b, j, 0.08));
                    if (!CLOSE) continue;
                    face(mb, w.W(a, BAL, 0), w.W(a, WH, 0), w.W(a, WH, -0.7), w.W(a, BAL, -0.7), scale(OL, 0.74), w.t);
                    face(mb, w.W(c, BAL, 0), w.W(c, WH, 0), w.W(c, WH, -0.7), w.W(c, BAL, -0.7), scale(OL, 0.74), w.t * -1.0);
                    rect(mb, w, m - 0.07, m + 0.07, BAL, WH, -0.62, OMETAL);
                    block(mb, w, a - 0.3, c + 0.3, BAL - 0.9, BAL + 0.25, 0, 0.55, OL_L, true);                     // the balcony under it
                    for (int i = 0; i < 8; i++) {                                                               // the round grille under the balcony
                        const double b0 = 2 * PI * i / 8, b1 = 2 * PI * (i + 1) / 8, r = 0.85, yc = BAL - 2.6;
                        tri(mb, w.W(m, yc, 0.03), w.W(m + r * m_cos(b0), yc + r * m_sin(b0), 0.03), w.W(m + r * m_cos(b1), yc + r * m_sin(b1), 0.03), K(0.16, 0.155, 0.15), w.n);
                    }
                    block(mb, w, m - 0.35, m + 0.35, WH, top + 0.9, 0, 0.14, OL_L, false);                          // a finial over each strip
                }
                rect(mb, w, x, Lw, BAL, WH, 0, OL);
                continue;
            }
            // the middle: the stage house's front
            const double m = Lw / 2, ow = 5.4, y0 = BAL + 2.0, ysp = top - 4.2;
            rect(mb, w, 0, m - ow / 2, 2.7, top, 0, OL); rect(mb, w, m + ow / 2, Lw, 2.7, top, 0, OL);
            rect(mb, w, m - ow / 2, m + ow / 2, 2.7, y0, 0, OL); rect(mb, w, m - ow / 2, m + ow / 2, ysp + 2.7, top, 0, OL);
            rect(mb, w, m - ow / 2, m + ow / 2, y0, ysp + 2.7, -0.8, OMETAL);
            for (int q = 0; q < 3; q++) rect(mb, w, m - ow / 2 + 0.15 + q * ow / 3, m - ow / 2 - 0.15 + (q + 1) * ow / 3, y0 + 0.5, ysp + 2.2, -0.76, office(id, q, 0, 0.05));
            if (CLOSE) {
                face(mb, w.W(m - ow / 2, y0, 0), w.W(m - ow / 2, ysp + 2.7, 0), w.W(m - ow / 2, ysp + 2.7, -0.8), w.W(m - ow / 2, y0, -0.8), scale(OL, 0.74), w.t);
                face(mb, w.W(m + ow / 2, y0, 0), w.W(m + ow / 2, ysp + 2.7, 0), w.W(m + ow / 2, ysp + 2.7, -0.8), w.W(m + ow / 2, y0, -0.8), scale(OL, 0.74), w.t * -1.0);
                for (int j = 1; j < 6; j++) rect(mb, w, m - ow / 2, m + ow / 2, y0 + j * 3.9 - 0.3, y0 + j * 3.9 + 0.3, -0.72, scale(OMETAL, 1.3));
                block(mb, w, m - ow / 2 - 1.2, m + ow / 2 + 1.2, y0 - 1.6, y0 + 0.3, 0, 1.3, OL_L, true);           // the balcony on its brackets
                block(mb, w, m - ow / 2 - 0.6, m - ow / 2 + 0.2, y0 - 3.4, y0 - 1.6, 0, 0.9, OL_L, true); block(mb, w, m + ow / 2 - 0.2, m + ow / 2 + 0.6, y0 - 3.4, y0 - 1.6, 0, 0.9, OL_L, true);
                for (int i = 0; i < 8; i++) {
                    const double b0 = 2 * PI * i / 8, b1 = 2 * PI * (i + 1) / 8, r = 1.1, yc = y0 - 4.9;
                    tri(mb, w.W(m, yc, 0.03), w.W(m + r * m_cos(b0), yc + r * m_sin(b0), 0.03), w.W(m + r * m_cos(b1), yc + r * m_sin(b1), 0.03), K(0.16, 0.155, 0.15), w.n);
                }
                letters(mb, w, m, 15.5, "CIVIC OPERA BVILDING", 1.0, 0.13, 2.2, scale(OL, 0.82), 0.02);            // carved in the wall (photographs of today)
            }
            const int n = CLOSE ? 8 : 4;                                 // the curved head over the middle
            for (int i = 0; i < n; i++) {
                const double f0 = -1 + 2.0 * i / n, f1 = -1 + 2.0 * (i + 1) / n, hw = ow / 2 + 1.6, rise = 2.4;
                face(mb, w.W(m + f0 * hw, top, 0.1), w.W(m + f1 * hw, top, 0.1), w.W(m + f1 * hw, top + rise * (1 - f1 * f1), 0.1), w.W(m + f0 * hw, top + rise * (1 - f0 * f0), 0.1), OL_L, w.n);
                face(mb, w.W(m + f0 * hw, top + rise * (1 - f0 * f0), 0.1), w.W(m + f1 * hw, top + rise * (1 - f1 * f1), 0.1), w.W(m + f1 * hw, top + rise * (1 - f1 * f1), -1.2), w.W(m + f0 * hw, top + rise * (1 - f0 * f0), -1.2), scale(OL_L, 1.04), UP);
            }
            block(mb, w, 0, Lw, top - 0.3, top, -0.4, 0.08, OL_L, CLOSE);
        }
    }
}
}   // namespace

// ============================================================================================================================
// The Morrison Hotel
// ============================================================================================================================
namespace {
// The Morrison Hotel (Marshall & Fox, 1913-18; the tower section Holabird & Roche, 1925; a fourth section 1930-31; razed
// 1965), the south-east corner of Clark and Madison Streets. Nothing of it stands, so nothing here is measured on the
// building: the plan is the Chicago Tribune's map of the hotel's four sections (12 January 1940; drawn to scale: its first
// section's "67 1/2 by 190 foot plot" fits it both ways), laid on the street lines of OpenStreetMap; the rest is from the
// photographs of 1925 and of about 1960 (Chicagology), postcards of about 1930, 1941 and 1950, and the county's air
// photograph of 1938 (in which the tall buildings lean, the tower across the roofs south of it).
//  - The frame: u east along Madison Street, v south along Clark Street, centred on the plan (67.9 m on Madison Street by
//    64.8 m on Clark Street), the street grid turned 1.15 degrees.
//  - The sections: 2, the corner (1916-18), 28.5 m on Madison Street by 29.9 m on Clark Street; 3, the tower section (1925),
//    28.5 by 34.9 m, south of it on Clark Street; 1 (1913-15), 20.6 m wide on Madison Street and 57.9 m deep to the alley, with
//    the hotel's entrance; 4 (1930-31), 18.8 m wide, the Hotel Chicagoan from 1937 to 1953 and so in 1950 another house in
//    the same walls. All of 21 storeys under one cornice (the photograph of about 1960: ten bays of paired windows along
//    Madison Street).
//  - The tower over the Clark Street front of section 3, its west face the front's: about 21 m east and west by 27.2 m
//    [ESTIMATED from the two photographs, give or take 3 m], its north face on the line between sections 2 and 3; 46 storeys,
//    526 ft (160.3 m: the height cited, "unconfirmed" in the references); its corners notched for the top storeys, a top
//    stage set in, a penthouse, two flagpoles.
// Storeys [ESTIMATED from the photograph of about 1960]: the ground storey 6 m, the storey of the arched windows to
// 14.5 m, a storey between white bands to 19 m, fourteen of 3.1 m to 62.4 m, a storey between bands to 65.6 m, three more
// to 74.9 m, the cornice 77 m. The tower: twenty-two storeys of 3.1 m to the band at 143.1 m, the top stage to 155.5 m,
// the penthouse to 160.3 m.
const double M_HU = 33.95, M_HV = 32.4;                            // half the plan
const double M_U12 = -5.45, M_AL = 25.5;                           // the line between sections 2 and 3 and section 1 (u); the alley (v)
// (sections 2 and 3 meet at v = -2.5, sections 1 and 4 at u = 15.15: under one front, not drawn apart)
const double M_BAR = -14.4, M_W1 = 3.55, M_W4 = 24.95;             // the front bar's rear wall; the court between section 1's and section 4's wings
const double M_TU = -12.95, M_TV0 = -3.4, M_TV1 = 23.8;            // the tower: its east face, its north and south faces
const double M_G = 6.0, M_AR = 14.5, M_B = 19.0, M_FH = 3.1, M_S1 = M_B + 14 * M_FH, M_S2 = 65.6, M_S3 = M_S2 + 3 * M_FH, M_MR = 77.0;
const double M_T0 = M_S3, M_TB = M_T0 + 22 * M_FH, M_NOTCH = M_TB - 5 * M_FH, M_TS = 155.5, M_PH = 160.3;
const double M_WY0 = 0.8, M_WY1 = 2.55;
// "The first two floors will be of white Vermont granite. The nineteen stories remaining will be of red brick and white terra
// cotta" (Inter Ocean, 10 April 1913); all dark with soot by 1950 (the photograph of about 1960)
const Col MBRICK = K(0.38, 0.225, 0.175), MTERRA = K(0.62, 0.59, 0.53), MSTONE = K(0.50, 0.48, 0.44), MCOMMON = K(0.44, 0.33, 0.26),
          MMETAL = K(0.18, 0.17, 0.16), MSIGN = K(0.13, 0.36, 0.33), MSIGNL = K(0.93, 0.82, 0.36);
// The blade sign at the corner of Clark and Madison Streets, MORRISON down it: a postcard of about 1950 shows it, blue-green
// with yellow letters [in June 1950 ASSUMED; drawn unlit, no source for its lighting]. The roof sign HOTEL MORRISON of 1925
// is on no picture after the 1930s and the tall sign on the tower's north face is on the photograph of about 1960 only
// [after 1950, perhaps the renovation of 1952: ASSUMED], so neither is drawn.
const bool M_CORNER_SIGN = true;

// a street front of the main block: the base (the shops, the tall arched windows of the second storey in rusticated
// stone, a storey between two white bands), fourteen storeys of paired windows in the brick, a storey between bands,
// three more and the cornice; `canopy`: the bay (from s = 0) whose two bays carry the entrance's canopy, or -1
void m_front(MeshBuilder& mb, const Wall& w, int nb, double cm, int canopy, double share) {
    const int id = SEQ++;
    const double L = w.len, bay = (L - 2 * cm) / nb;
    const Cols cl = cols_pairs(0, L, nb, cm, 2.0, 1.15);
    // the ground storey: shop fronts between stone piers
    if (!CLOSE) {
        rect(mb, w, 0, L, FY, M_B, 0, MSTONE);
        for (int b = 0; b < nb; b++) {
            const double m = cm + (b + 0.5) * bay;
            rect(mb, w, m - bay / 2 + 0.6, m + bay / 2 - 0.6, 0.6, M_G - 1.2, 0.1, shopglass(hash2(id * 37 + b, SEED + 11)));
            rect(mb, w, m - 1.6, m + 1.6, M_G + 1.6, M_AR - 1.2, 0.1, office(id, b, 1, 0.5));
        }
    } else {
        double s = 0;
        for (int b = 0; b < nb; b++) {
            const double m = cm + (b + 0.5) * bay, a = m - bay / 2 + 0.6, c = m + bay / 2 - 0.6;
            rect(mb, w, s, a, FY, M_G, 0, MSTONE); s = c;
            rect(mb, w, a, c, FY, 0.5, -0.25, scale(MSTONE, 0.7));
            const double h = hash2(id * 37 + b, SEED + 11);
            opening(mb, w, a, c, 0.5, M_G - 1.2, 0.3, MSTONE, shopglass(h));
            rect(mb, w, a, c, M_G - 1.2, M_G, 0, scale(MMETAL, 1.4));                   // the sign band over the shop
            for (int q = 1; q < 3; q++) rect(mb, w, a + (c - a) * q / 3 - 0.035, a + (c - a) * q / 3 + 0.035, 0.5, M_G - 1.2, -0.27, MMETAL);
        }
        rect(mb, w, s, L, FY, M_G, 0, MSTONE);
        block(mb, w, 0, L, M_G - 0.1, M_G + 0.3, 0, 0.2, MTERRA, true);
        // the second storey: a tall round-arched window to each bay, the stone in courses
        s = 0;
        for (int b = 0; b < nb; b++) {
            const double m = cm + (b + 0.5) * bay, r = 1.75, ys = M_AR - 1.2 - r, y0 = M_G + 1.3;
            rect(mb, w, s, m - r, M_G + 0.3, M_AR, 0, MSTONE); s = m + r;
            rect(mb, w, m - r, m + r, M_G + 0.3, y0, 0, MSTONE);
            rect(mb, w, m - r, m + r, M_AR - 1.2, M_AR, 0, MSTONE);
            const Col g = office(id, b, 1, 0.5);
            rect(mb, w, m - r, m + r, y0, ys, -0.35, g);
            const int n = 6;
            for (int k = 0; k < n; k++) {                                               // the arch: the glass and the stone over it
                const double a0 = PI * k / n, a1 = PI * (k + 1) / n;
                const double x0 = m - r * m_cos(a0), x1 = m - r * m_cos(a1), h0 = ys + r * m_sin(a0), h1 = ys + r * m_sin(a1);
                face(mb, w.W(x0, ys, -0.35), w.W(x1, ys, -0.35), w.W(x1, h1, -0.35), w.W(x0, h0, -0.35), g, w.n);
                face(mb, w.W(x0, h0, 0), w.W(x1, h1, 0), w.W(x1, M_AR - 1.2, 0), w.W(x0, M_AR - 1.2, 0), MSTONE, w.n);
            }
            face(mb, w.W(m - r, y0, 0), w.W(m - r, ys, 0), w.W(m - r, ys, -0.35), w.W(m - r, y0, -0.35), scale(MSTONE, 0.75), w.t);
            face(mb, w.W(m + r, y0, 0), w.W(m + r, ys, 0), w.W(m + r, ys, -0.35), w.W(m + r, y0, -0.35), scale(MSTONE, 0.75), w.t * -1.0);
            rect(mb, w, m - 0.05, m + 0.05, y0, ys + r, -0.3, MMETAL); rect(mb, w, m - r, m + r, ys - 0.06, ys + 0.06, -0.3, MMETAL);
            block(mb, w, m - r - 0.25, m + r + 0.25, y0 - 0.35, y0, 0, 0.25, MTERRA, true);   // its sill
        }
        rect(mb, w, s, L, M_G + 0.3, M_AR, 0, MSTONE);
        for (double y = M_G + 1.0; y < M_AR - 0.3; y += 0.75) for (int b = 0; b <= nb; b++) {      // the courses' joints on the piers
            const double a = b == 0 ? 0 : cm + (b - 0.5) * bay + 1.75, c = b == nb ? L : cm + (b + 0.5) * bay - 1.75;
            rect(mb, w, a, c, y - 0.035, y + 0.035, 0.012, scale(MSTONE, 0.72));
        }
    }
    // the third storey between two white bands
    block(mb, w, -0.1, L + 0.1, M_AR, M_AR + 0.7, 0, 0.3, MTERRA, CLOSE);
    punched(mb, w, 0, L, M_AR + 0.7, 1, M_B - 0.6 - M_AR - 0.7, cl, 0.55, 2.4, 0.25, MTERRA, MTERRA, share);
    block(mb, w, -0.1, L + 0.1, M_B - 0.6, M_B, 0, 0.35, MTERRA, CLOSE);
    // the shaft, the storey between bands, the top three and the cornice
    punched(mb, w, 0, L, M_B, 14, M_FH, cl, M_WY0, M_WY1, 0.25, MBRICK, MTERRA, share);
    block(mb, w, -0.1, L + 0.1, M_S1, M_S1 + 0.45, 0, 0.25, MTERRA, CLOSE);
    punched(mb, w, 0, L, M_S1 + 0.45, 1, M_S2 - 0.45 - M_S1 - 0.45, cl, 0.4, 2.1, 0.25, MTERRA, MTERRA, share);
    block(mb, w, -0.1, L + 0.1, M_S2 - 0.45, M_S2, 0, 0.3, MTERRA, CLOSE);
    punched(mb, w, 0, L, M_S2, 3, M_FH, cl, M_WY0, M_WY1, 0.25, MBRICK, MTERRA, share);
    rect(mb, w, 0, L, M_S3, M_MR - 1.1, 0, MTERRA);                                       // the frieze
    if (CLOSE) for (int b = 0; b < nb * 2; b++) rect(mb, w, cm + (b + 0.5) * bay / 2 - 0.3, cm + (b + 0.5) * bay / 2 + 0.3, M_S3 + 0.35, M_S3 + 0.95, 0.02, scale(MTERRA, 0.7));
    block(mb, w, -0.6, L + 0.6, M_MR - 1.1, M_MR - 0.5, 0, 0.9, MTERRA, true);
    block(mb, w, -0.8, L + 0.8, M_MR - 0.5, M_MR, 0, 1.15, scale(MTERRA, 1.05), false);
    // the entrance's canopy: over the walk on chains, lamps under it [its form ASSUMED: every picture shows a canopy here]
    if (canopy >= 0) {
        const double a = cm + canopy * bay + 0.4, c = cm + (canopy + 2) * bay - 0.4;
        block(mb, w, a, c, 4.3, 5.0, 0, 4.2, MMETAL, true);
        rect(mb, w, a, c, 4.3, 5.0, 4.22, scale(MMETAL, 1.5));
        if (CLOSE) {
            letters(mb, w, (a + c) / 2, 4.65, "MORRISON HOTEL", 0.42, 0.075, 1.5, MTERRA, 4.24);
            for (double x = a + 0.8; x < c - 0.4; x += 1.6) { double cu, cv; uv_of(w, x, 2.2, cu, cv); box(mb, cu - 0.12, cu + 0.12, cv - 0.12, cv + 0.12, 4.12, 4.3, LAMPW, LAMPW); }
            opening(mb, w, (a + c) / 2 - 2.4, (a + c) / 2 + 2.4, 0, 3.6, 0.9, MSTONE, A(K(0.16, 0.145, 0.115), 0.02), 0.31);
        } else rect(mb, w, a + 0.5, c - 0.5, 4.1, 4.28, 2.2, LAMPW);
    }
}
// a rear or lot-line wall of the main block: common brick, single windows where rooms look out
void m_rear(MeshBuilder& mb, const Wall& w, double ya, double step, double share) {
    plain(mb, w, 0, w.len, ya > 0 ? ya : FY, M_MR - 0.6, M_B, 18, M_FH, step, 1.1, M_WY0, M_WY1, MCOMMON, share);
    block(mb, w, 0, w.len, M_MR - 0.6, M_MR - 0.2, -0.3, 0.06, MTERRA, CLOSE);
}

void morrison(MeshBuilder& mb) {
    SEQ = 0;
    const double sh = 0.42;                    // the share of the rooms lit after dark
    // ---- the main block of 21 storeys ----
    const Wall wn = wall_out(-M_HU, -M_HV, M_HU, -M_HV, 0, -1);         // Madison Street (north), s from Clark Street
    const Wall wc = wall_out(-M_HU, -M_HV, -M_HU, M_HV, -1, 0);         // Clark Street (west), s from Madison Street
    m_front(mb, wn, 10, 0, 4, sh);
    m_front(mb, wc, 9, 1.8, 4, sh);
    // the walls on the lot lines and the alley, and the court between the wings of sections 1 and 4
    const Wall ws3 = wall_out(-M_HU, M_HV, M_U12, M_HV, 0, 1), we3 = wall_out(M_U12, M_AL, M_U12, M_HV, 1, 0);       // section 3's south wall and its return
    const Wall wa1 = wall_out(M_U12, M_AL, M_W1, M_AL, 0, 1), wa4 = wall_out(M_W4, M_AL, M_HU, M_AL, 0, 1);          // the wings' ends on the alley
    const Wall we = wall_out(M_HU, -M_HV, M_HU, M_AL, 1, 0);                                                         // the east wall, over the Hartford Building
    const Wall c1 = wall_out(M_W1, M_BAR, M_W1, M_AL, 1, 0), c4 = wall_out(M_W4, M_BAR, M_W4, M_AL, -1, 0), cb = wall_out(M_W1, M_BAR, M_W4, M_BAR, 0, 1);
    m_rear(mb, ws3, 0, 4.4, sh * 0.5); m_rear(mb, we3, 0, 3.4, sh * 0.5); m_rear(mb, wa1, 0, 3.4, sh * 0.7); m_rear(mb, wa4, 0, 3.4, sh * 0.7);
    m_rear(mb, c1, 12.0, 3.4, sh * 0.7); m_rear(mb, c4, 12.0, 3.4, sh * 0.7); m_rear(mb, cb, 12.0, 3.4, sh * 0.7);
    // the east wall: blank against the Hartford Building's fourteen storeys, a few windows over it
    rect(mb, we, 0, we.len, FY, 56.0, 0, MCOMMON);
    plain(mb, we, 0, we.len, 56.0, M_MR - 0.6, M_B, 18, M_FH, 6.8, 1.1, M_WY0, M_WY1, MCOMMON, sh * 0.5);
    block(mb, we, 0, we.len, M_MR - 0.6, M_MR - 0.2, -0.3, 0.06, MTERRA, CLOSE);
    // the court's floor: the low roof over the lobby and the dining rooms, a skylight in it (bright on the air photograph of 1938)
    flat(mb, M_W1, M_BAR, M_W4, M_AL, 12.0, TAR);
    { const Wall wal = wall_out(M_W1, M_AL, M_W4, M_AL, 0, 1); rect(mb, wal, 0, wal.len, FY, 12.6, 0, MCOMMON); }
    if (CLOSE) box(mb, M_W1 + 4, M_W4 - 4, M_BAR + 14, M_AL - 5, 12.0, 13.6, K(0.46, 0.50, 0.52), K(0.62, 0.66, 0.68));
    // the roofs: sections 2 and 3 about the tower, the front bar, the two wings
    const double RY = M_MR - 0.9;
    flat(mb, -M_HU, -M_HV, M_U12, M_TV0, RY, TAR); flat(mb, M_TU, M_TV0, M_U12, M_TV1, RY, TAR); flat(mb, -M_HU, M_TV1, M_U12, M_HV, RY, TAR);
    flat(mb, M_U12, -M_HV, M_HU, M_BAR, RY, TAR); flat(mb, M_U12, M_BAR, M_W1, M_AL, RY, TAR); flat(mb, M_W4, M_BAR, M_HU, M_AL, RY, TAR);
    if (CLOSE) {                               // the roof houses (the photograph of about 1960)
        box(mb, -22.0, -12.0, -22.0, -14.0, RY, RY + 3.4, MCOMMON, TAR); box(mb, 2.0, 14.0, -24.0, -17.0, RY, RY + 3.8, MCOMMON, TAR);
        box(mb, 26.0, 32.0, -26.0, -18.0, RY, RY + 3.2, MCOMMON, TAR); box(mb, -3.5, 1.5, 4.0, 12.0, RY, RY + 4.5, MCOMMON, TAR);
    }
    // ---- the tower ----
    const Wall tw = wall_out(-M_HU, M_TV0, -M_HU, M_TV1, -1, 0);        // Clark Street (west), s from the north
    const Wall te = wall_out(M_TU, M_TV0, M_TU, M_TV1, 1, 0);           // east
    const Wall tn = wall_out(-M_HU, M_TV0, M_TU, M_TV0, 0, -1);         // north, s from Clark Street
    const Wall ts = wall_out(-M_HU, M_TV1, M_TU, M_TV1, 0, 1);          // south
    const Wall* t4[4] = {&tw, &te, &tn, &ts};
    const double NC = 2.2;                     // the corners' notch
    for (int k = 0; k < 4; k++) {
        const Wall& w = *t4[k]; const double L = w.len; const int nb = k < 2 ? 4 : 3;
        const Cols cl = cols_pairs(0, L, nb, k < 2 ? 0 : 1.0, 2.0, 1.15);
        // the brick piers that run up between the bays (the photographs show the tower's faces ribbed)
        punched(mb, w, 0, L, M_T0, 17, M_FH, cl, M_WY0, M_WY1, 0.25, MBRICK, MTERRA, sh);
        punched(mb, w, NC, L - NC, M_NOTCH, 5, M_FH, cl, M_WY0, M_WY1, 0.25, MBRICK, MTERRA, sh);
        if (k == 0) rect(mb, w, 0, L, M_S3, M_T0 + 0.01, 0, MBRICK);
        if (CLOSE) for (int b = 0; b <= nb; b++) {
            const double sb = (k < 2 ? 0 : 1.0) + b * (L - (k < 2 ? 0 : 2.0)) / nb;
            const double a = m_max(sb - 0.45, b == 0 ? NC * 0 : 0), c = m_min(sb + 0.45, L);
            block(mb, w, a, c, M_T0 + 0.6, b == 0 || b == nb ? M_NOTCH : M_TB, 0, 0.18, scale(MBRICK, 1.08), false);
        }
        // the notch's returns and its little roof, a terra cotta cap
        for (int e = 0; e < 2; e++) {
            const double s0 = e ? L - NC : NC;
            face(mb, w.W(s0, M_NOTCH, 0), w.W(s0, M_TB, 0), w.W(s0, M_TB, -NC), w.W(s0, M_NOTCH, -NC), scale(MBRICK, 0.85), e ? w.t : w.t * -1.0);
            block(mb, w, e ? L - NC : 0, e ? L : NC, M_NOTCH - 0.5, M_NOTCH + 0.5, -NC, 0.12, MTERRA, false);
        }
        // the band at the shaft's head
        block(mb, w, NC - 0.2, L - NC + 0.2, M_TB - 0.4, M_TB + 0.5, 0, 0.3, MTERRA, CLOSE);
    }
    flat(mb, -M_HU, M_TV0, M_TU, M_TV1, M_TB, TAR);
    // the top stage, set in: tall windows (the ballroom and the club under the roof), terra cotta piers, a parapet with blocks
    {
        const double in = 1.2, u0 = -M_HU + in, u1 = M_TU - in, v0 = M_TV0 + in, v1 = M_TV1 - in;
        const Wall s4[4] = {wall_out(u0, v0, u0, v1, -1, 0), wall_out(u1, v0, u1, v1, 1, 0), wall_out(u0, v0, u1, v0, 0, -1), wall_out(u0, v1, u1, v1, 0, 1)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = s4[k]; const double L = w.len; const int nb = k < 2 ? 4 : 3; const int id = SEQ++;
            const double cm = 2.0, bay = (L - 2 * cm) / nb;
            rect(mb, w, 0, cm, M_TB, M_TS, 0, MBRICK); rect(mb, w, L - cm, L, M_TB, M_TS, 0, MBRICK);
            rect(mb, w, cm, L - cm, M_TB, M_TB + 1.6, 0, MBRICK); rect(mb, w, cm, L - cm, M_TS - 2.0, M_TS, 0, MTERRA);
            for (int b = 0; b < nb; b++) {
                const double m = cm + (b + 0.5) * bay, hw = bay / 2 - 0.55;
                rect(mb, w, m - bay / 2, m - hw, M_TB + 1.6, M_TS - 2.0, 0, MTERRA); rect(mb, w, m + hw, m + bay / 2, M_TB + 1.6, M_TS - 2.0, 0, MTERRA);
                rect(mb, w, m - hw, m + hw, M_TB + 1.6, M_TS - 2.0, -0.4, office(id, b, 0, 0.6));
                if (CLOSE) {
                    rect(mb, w, m - hw, m + hw, M_TB + 5.2, M_TB + 5.9, -0.36, MMETAL);
                    for (int q = 1; q < 3; q++) rect(mb, w, m - hw + 2 * hw * q / 3 - 0.05, m - hw + 2 * hw * q / 3 + 0.05, M_TB + 1.6, M_TS - 2.0, -0.36, MMETAL);
                }
            }
            block(mb, w, -0.15, L + 0.15, M_TS - 0.5, M_TS + 0.9, -0.4, 0.2, MTERRA, CLOSE);
            if (CLOSE) { block(mb, w, 0, 1.4, M_TS + 0.9, M_TS + 2.2, -0.4, 0.2, MTERRA, false); block(mb, w, L - 1.4, L, M_TS + 0.9, M_TS + 2.2, -0.4, 0.2, MTERRA, false); }
        }
        flat(mb, u0, v0, u1, v1, M_TS, TAR);
        // the penthouse over the lifts, and the two flagpoles the photograph of about 1960 shows
        const double pu = (u0 + u1) / 2, pv = (v0 + v1) / 2;
        box(mb, pu - 6.0, pu + 6.0, pv - 7.0, pv + 7.0, M_TS, M_PH, MBRICK, TAR);
        for (int e = -1; e <= 1; e += 2) {
            const double r = CLOSE ? 0.11 : 0.22;
            box(mb, pu - r, pu + r, pv + e * 4.0 - r, pv + e * 4.0 + r, M_PH, M_PH + 14.0, K(0.6, 0.6, 0.58), K(0.6, 0.6, 0.58));
        }
    }
    // ---- the blade sign at the corner of Clark and Madison Streets ----
    if (M_CORNER_SIGN) {
        const V3 o = normalize(H(-1, -1)), sd = normalize(H(1, -1));         // out along the corner's diagonal; the blade's thickness
        const V3 base = P(-M_HU, -M_HV, 21.5) + o * 0.3;
        const double wd = 1.7, ht = 15.5, th = 0.3;
        face(mb, base + sd * th, base + o * wd + sd * th, base + o * wd + sd * th + UP * ht, base + sd * th + UP * ht, MSIGN, sd);
        face(mb, base - sd * th, base + o * wd - sd * th, base + o * wd - sd * th + UP * ht, base - sd * th + UP * ht, MSIGN, sd * -1.0);
        face(mb, base + o * wd - sd * th, base + o * wd + sd * th, base + o * wd + sd * th + UP * ht, base + o * wd - sd * th + UP * ht, scale(MSIGN, 0.8), o);
        face(mb, base - sd * th + UP * ht, base + sd * th + UP * ht, base + o * wd + sd * th + UP * ht, base + o * wd - sd * th + UP * ht, scale(MSIGN, 1.1), UP);
        if (CLOSE) {
            const char* name = "MORRISON";
            for (int i = 0; i < 8; i++) {
                const char one[2] = {name[i], 0};
                const V3 c = base + o * (wd / 2) + UP * (ht - 1.3 - i * 1.84);
                text3(mb, c + sd * (th + 0.02), o, UP, sd, one, 1.3, 0.22, 0, MSIGNL);
                text3(mb, c - sd * (th + 0.02), o * -1.0, UP, sd * -1.0, one, 1.3, 0.22, 0, MSIGNL);
            }
        } else for (int e = -1; e <= 1; e += 2) face(mb, base + o * 0.5 + sd * (e * (th + 0.03)) + UP * 0.8, base + o * 1.2 + sd * (e * (th + 0.03)) + UP * 0.8,
                                                      base + o * 1.2 + sd * (e * (th + 0.03)) + UP * (ht - 0.8), base + o * 0.5 + sd * (e * (th + 0.03)) + UP * (ht - 0.8), scale(MSIGNL, 0.8), sd * (double)e);
    }
}
}   // namespace

void opera_morrison_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3; SEQ = 0;
    if (m.kind == MODEL_CIVIC_OPERA) civic_opera(mb);
    else morrison(mb);
}
