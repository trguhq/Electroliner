// The Evanston line's station buildings as they stood in June 1950 (docs/DATA.md, "The Evanston line's stations").
// The Ravenswood line's are drawn by the same routines, from their record (L_STATIONS; further down, "The stations that come from
// a record").
//
// Sources: the stations' pages and photographs on chicago-l.org (Graham Garfield; the CTA's own photographs of opening
// day, 1 July 1931, at South Boulevard; of Central's booths, 1958; of Davis, Foster and Noyes, 1957-59; of Linden, 1917,
// 1974, 1985, 1993); OpenStreetMap's outlines and platforms; the 1938-39 air photograph of Cook County (ISGS). Every size
// not on a plan (none was found) is ESTIMATED from the photographs, and what no photograph shows is ASSUMED.
//
// The station houses stand on their own ground, each in a frame of its own: u along the line (the way its distances grow,
// north), v to the right of it (east), y up from the house's floor. The platforms' fixtures follow the track.
#include "ev_stations.h"
#include "lettering.h"
#include "line.h"

namespace {
V3 C, A, N;                          // the frame: origin (relative to the mesh's anchor), along the line, to its right
const V3 UP = {0, 1, 0};
bool NEAR = true, SNOW = false, SHUT = false;      // close to (every detail), or the masses only; snow on the roofs; a closed station: no window lights at dusk
V3 P(double u, double v, double y) { return C + A * u + N * v + UP * y; }

void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a see-through face (window glass), drawn blended
void bface(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2, true); mb.tri(i, i + 2, i + 3, true);
}
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col side, Col top, bool lid = true) {
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), side, N);
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(side, 0.93), N * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), scale(side, 0.97), A);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(side, 0.95), A * -1.0);
    if (lid) face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
}
// a beam from a to b (world points relative to the anchor), w wide and h deep, its sides upright
void beam(MeshBuilder& mb, V3 a, V3 b, double w, double h, Col col) {
    V3 d = b - a; d.y = 0; V3 s = normalize(cross(UP, d)) * (w / 2); if (length(d) < 1e-6) s = V3{w / 2, 0, 0};
    V3 t = {0, h / 2, 0};
    face(mb, a - s - t, b - s - t, b - s + t, a - s + t, col, s * -1.0); face(mb, a + s - t, b + s - t, b + s + t, a + s + t, col, s);
    face(mb, a - s + t, b - s + t, b + s + t, a + s + t, scale(col, 1.1), UP); face(mb, a - s - t, b - s - t, b + s - t, a + s - t, scale(col, 0.7), UP * -1.0);
}
// a square member w thick from a to b (any direction; world points relative to the anchor)
void strut(MeshBuilder& mb, V3 a, V3 b, double w, Col col) {
    V3 d = normalize(b - a); V3 sx = m_abs(d.y) > 0.9 ? V3{1, 0, 0} : normalize(cross(d, UP)); V3 ty = normalize(cross(sx, d));
    sx = sx * (w / 2); ty = ty * (w / 2);
    face(mb, a - sx - ty, b - sx - ty, b - sx + ty, a - sx + ty, col, sx * -1.0);
    face(mb, a + sx - ty, b + sx - ty, b + sx + ty, a + sx + ty, col, sx);
    face(mb, a - sx + ty, b - sx + ty, b + sx + ty, a + sx + ty, scale(col, 1.08), ty);
    face(mb, a - sx - ty, b - sx - ty, b + sx - ty, a + sx - ty, scale(col, 0.8), ty * -1.0);
}
// an upright prism about (u, v): `sides` faces, radius r0 at the foot and r1 at the head; fluted (every other face darker)
void prism(MeshBuilder& mb, double u, double v, double r0, double r1, int sides, double y0, double y1, Col col, bool flutes = false, bool cap = true) {
    for (int k = 0; k < sides; k++) {
        double t0 = 2 * PI * k / sides, t1 = 2 * PI * (k + 1) / sides, tm = (t0 + t1) / 2;
        V3 a = P(u + r0 * m_cos(t0), v + r0 * m_sin(t0), y0), b = P(u + r0 * m_cos(t1), v + r0 * m_sin(t1), y0);
        V3 c = P(u + r1 * m_cos(t1), v + r1 * m_sin(t1), y1), d = P(u + r1 * m_cos(t0), v + r1 * m_sin(t0), y1);
        double sh = 0.88 + 0.12 * m_cos(tm - 0.9); if (flutes && (k & 1)) sh *= 0.86;
        face(mb, a, b, c, d, scale(col, sh), A * m_cos(tm) + N * m_sin(tm));
    }
    if (cap) for (int k = 0; k < sides; k++) {
        double t0 = 2 * PI * k / sides, t1 = 2 * PI * (k + 1) / sides;
        tri(mb, P(u, v, y1), P(u + r1 * m_cos(t0), v + r1 * m_sin(t0), y1), P(u + r1 * m_cos(t1), v + r1 * m_sin(t1), y1), scale(col, 0.9), UP);
    }
}
// a ball (a lamp's globe) at c (relative to the anchor), smooth
void ball(MeshBuilder& mb, V3 c, double r, Col col, int seg = 8) {
    int v0 = mb.v.n, i0 = mb.io.n;
    for (int j = 0; j < 4; j++)
        for (int k = 0; k < seg; k++) {
            double a0 = PI * j / 4, a1 = PI * (j + 1) / 4, b0 = 2 * PI * k / seg, b1 = 2 * PI * (k + 1) / seg;
            auto Q = [&](double a, double b) { return c + V3{r * m_sin(a) * m_cos(b), -r * m_cos(a), r * m_sin(a) * m_sin(b)}; };
            face(mb, Q(a0, b0), Q(a0, b1), Q(a1, b1), Q(a1, b0), col, Q((a0 + a1) / 2, (b0 + b1) / 2) - c);
        }
    mb.smooth(v0, i0);
}
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side cross(r, u) points to
void text(MeshBuilder& mb, V3 o, V3 r, V3 u, const char* s, double height, double th, double gap, Col c) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    double pen = -W / 2; const V3 n = cross(r, u);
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
double text_width(const char* s, double height, double gap) { double un = height / 6, W = -gap * un, w; for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; } return W; }

// ---- walls ----
// A wall's plane: o its foot at a = 0, along h (left to right as one sees it from outside), facing n; d is depth into it
struct Wall { V3 o, h, n; double len; V3 W(double a, double y, double d = 0) const { return o + h * a + UP * y - n * d; } };
// the wall along the plan from (u0, v0) to (u1, v1), seen from outside with (u0, v0) on the left
Wall wall_of(double u0, double v0, double u1, double v1) {
    V3 p = P(u0, v0, 0), q = P(u1, v1, 0); V3 d = q - p; double l = length(d); V3 h = d * (1 / l);
    return Wall{p, h, cross(h, UP), l};
}
void wq(MeshBuilder& mb, const Wall& w, double a0, double y0, double a1, double y1, Col col, double d = 0) {
    face(mb, w.W(a0, y0, d), w.W(a1, y0, d), w.W(a1, y1, d), w.W(a0, y1, d), col, w.n);
}
// a block standing on the wall's face: a0..a1 along it, y0..y1, from depth d0 to d1 (negative: proud of the face)
void wblock(MeshBuilder& mb, const Wall& w, double a0, double a1, double y0, double y1, double d0, double d1, Col col, bool lid = true) {
    face(mb, w.W(a0, y0, d0), w.W(a1, y0, d0), w.W(a1, y1, d0), w.W(a0, y1, d0), col, w.n);
    face(mb, w.W(a0, y0, d0), w.W(a0, y0, d1), w.W(a0, y1, d1), w.W(a0, y1, d0), scale(col, 0.9), w.h * -1.0);
    face(mb, w.W(a1, y0, d0), w.W(a1, y0, d1), w.W(a1, y1, d1), w.W(a1, y1, d0), scale(col, 0.9), w.h);
    if (lid) face(mb, w.W(a0, y1, d0), w.W(a1, y1, d0), w.W(a1, y1, d1), w.W(a0, y1, d1), scale(col, 1.06), UP);
    face(mb, w.W(a0, y0, d0), w.W(a1, y0, d0), w.W(a1, y0, d1), w.W(a0, y0, d1), scale(col, 0.75), UP * -1.0);
}
struct Hole { double a0, a1, y0, y1; };
// the wall's face from a0 to a1 and y0 to y1 with rectangular holes left open (they do not overlap)
void holed(MeshBuilder& mb, const Wall& w, double ua, double ub, double ya, double yb, const Hole* h, int nh, Col col, double d = 0) {
    double ys[64]; int m = 0; ys[m++] = ya; ys[m++] = yb;
    for (int i = 0; i < nh && m < 62; i++) { if (h[i].y0 > ya && h[i].y0 < yb) ys[m++] = h[i].y0; if (h[i].y1 > ya && h[i].y1 < yb) ys[m++] = h[i].y1; }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    for (int i = 0; i + 1 < m; i++) {
        const double y0 = ys[i], y1 = ys[i + 1], ym = (y0 + y1) / 2;
        if (y1 - y0 < 1e-4) continue;
        double iv[32][2]; int k = 0;
        for (int j = 0; j < nh && k < 32; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].a1 > ua && h[j].a0 < ub) { iv[k][0] = h[j].a0; iv[k][1] = h[j].a1; k++; }
        for (int a = 1; a < k; a++) for (int b = a; b > 0 && iv[b][0] < iv[b - 1][0]; b--) { double t0 = iv[b][0], t1 = iv[b][1]; iv[b][0] = iv[b - 1][0]; iv[b][1] = iv[b - 1][1]; iv[b - 1][0] = t0; iv[b - 1][1] = t1; }
        double u = ua;
        for (int j = 0; j < k; j++) { if (iv[j][0] > u + 1e-4) wq(mb, w, u, y0, m_min(iv[j][0], ub), y1, col, d); u = m_max(u, iv[j][1]); }
        if (ub > u + 1e-4) wq(mb, w, u, y0, ub, y1, col, d);
    }
}
// the four faces lining a hole through a wall tk thick
void reveals(MeshBuilder& mb, const Wall& w, const Hole& e, double tk, Col side, Col sill) {
    face(mb, w.W(e.a0, e.y0, 0), w.W(e.a1, e.y0, 0), w.W(e.a1, e.y0, tk), w.W(e.a0, e.y0, tk), sill, UP);
    face(mb, w.W(e.a0, e.y1, 0), w.W(e.a1, e.y1, 0), w.W(e.a1, e.y1, tk), w.W(e.a0, e.y1, tk), side, UP * -1.0);
    face(mb, w.W(e.a0, e.y0, 0), w.W(e.a0, e.y1, 0), w.W(e.a0, e.y1, tk), w.W(e.a0, e.y0, tk), side, w.h);
    face(mb, w.W(e.a1, e.y0, 0), w.W(e.a1, e.y1, 0), w.W(e.a1, e.y1, tk), w.W(e.a1, e.y0, tk), side, w.h * -1.0);
}
// Glass in a hole: `cols` by `rows` lights between bars `bar` wide in the colour `fr`, set `back` into the wall. See-through
// (blended, the rooms behind drawn) when `see`; otherwise a pane dark by day that lights at dusk (its alpha the lamp's
// threshold: `lit` 0 lights first, 1 never)
const Col CLEAR = rgb(0.34, 0.42, 0.46, 0.30);
void glazing(MeshBuilder& mb, const Wall& w, const Hole& e, int cols, int rows, double bar, Col fr, double back, bool see, double lit) {
    if (see) bface(mb, w.W(e.a0, e.y0, back), w.W(e.a1, e.y0, back), w.W(e.a1, e.y1, back), w.W(e.a0, e.y1, back), CLEAR, w.n);
    else wq(mb, w, e.a0, e.y0, e.a1, e.y1, rgb(0.12, 0.14, 0.16, SHUT ? 1.0 : lit), back);
    if (!NEAR) return;
    const double d = back - 0.02;
    for (int k = 1; k < cols; k++) { double a = e.a0 + (e.a1 - e.a0) * k / cols; wq(mb, w, a - bar / 2, e.y0, a + bar / 2, e.y1, fr, d); }
    for (int k = 1; k < rows; k++) { double y = e.y0 + (e.y1 - e.y0) * k / rows; wq(mb, w, e.a0, y - bar / 2, e.a1, y + bar / 2, fr, d); }
    wq(mb, w, e.a0, e.y0, e.a1, e.y0 + bar, fr, d); wq(mb, w, e.a0, e.y1 - bar, e.a1, e.y1, fr, d);
    wq(mb, w, e.a0, e.y0, e.a0 + bar, e.y1, fr, d); wq(mb, w, e.a1 - bar, e.y0, e.a1, e.y1, fr, d);
}
// a lamp's white globe on an arm out from a wall at (a, y), the globe `out` from the face; and its glow
void wall_globe(MeshBuilder& mb, MeshBuilder* lights, V3 lightOff, const Wall& w, double a, double y, double out, double r, Col arm) {
    V3 g = w.W(a, y, -out);
    if (NEAR) {
        wblock(mb, w, a - 0.04, a + 0.04, y + r * 0.9, y + r * 0.9 + 0.06, -out, 0.0, arm);                 // the arm
        wblock(mb, w, a - 0.09, a + 0.09, y + r * 0.9 - 0.05, y + r * 0.9 + 0.1, -0.12, 0.0, arm);          // its rose on the wall
        ball(mb, g, r, rgb(0.95, 0.93, 0.84, 0.0));
    } else {
        face(mb, g - w.h * r + UP * -r, g + w.h * r + UP * -r, g + w.h * r + UP * r, g - w.h * r + UP * r, rgb(0.95, 0.93, 0.84, 0.0), w.n);
    }
    if (lights) lamp_halo(*lights, g + lightOff, 1.3, 0.55);      // (a bare globe: all round)
}

// ---- colours ----
Col roofc(Col c) { return SNOW ? rgb(0.86, 0.88, 0.92) : c; }
const Col GRANITE = rgb(0.14, 0.14, 0.15), BRASS = rgb(0.60, 0.48, 0.25), DOORWOOD = rgb(0.30, 0.20, 0.13), TAR = rgb(0.22, 0.22, 0.22),
          STEEL31 = rgb(0.20, 0.27, 0.22), PLASTER = rgb(0.86, 0.84, 0.76), WAINSCOT = rgb(0.36, 0.27, 0.19), TERRAZZO = rgb(0.78, 0.76, 0.70),
          TERRAZZO_DK = rgb(0.40, 0.36, 0.32), OAK = rgb(0.42, 0.30, 0.19), OAK_DK = rgb(0.30, 0.21, 0.14), IRON = rgb(0.18, 0.19, 0.19),
          LAMP_IN = rgb(0.97, 0.95, 0.86, 0.0), LETTER_DK = rgb(0.14, 0.14, 0.15), BOARD_BG = rgb(0.10, 0.11, 0.10), BOARD_FG = rgb(0.93, 0.92, 0.86);

// ---- inside: the furniture of a station's fare-control hall ----
// a white globe hanging on a stem from the ceiling at yc, its bottom at yb
void pendant(MeshBuilder& in, double u, double v, double yc, double yb) {
    const double r = 0.22;
    box(in, u - 0.012, u + 0.012, v - 0.012, v + 0.012, yb + 2 * r - 0.02, yc, IRON, IRON);
    box(in, u - 0.08, u + 0.08, v - 0.08, v + 0.08, yb + 2 * r - 0.06, yb + 2 * r + 0.03, BRASS, BRASS);
    ball(in, P(u, v, yb + r), r, LAMP_IN, 8);
}
// the ticket agent's booth: a wooden box with a panelled base, glazed above behind a grille, a cornice; its window towards
// -u (sd -1) or +u (sd +1)
void agent_booth(MeshBuilder& in, double u, double v, double wu, double wv, double fl, bool sign, int sd = -1) {
    const double u0 = u - wu / 2, u1 = u + wu / 2, v0 = v - wv / 2, v1 = v + wv / 2, uw = sd < 0 ? u0 : u1;
    box(in, u0, u1, v0, v1, fl, fl + 0.15, rgb(0.20, 0.17, 0.15), rgb(0.20, 0.17, 0.15));              // a dark marble plinth
    box(in, u0 + 0.02, u1 - 0.02, v0 + 0.02, v1 - 0.02, fl + 0.15, fl + 1.1, OAK, OAK);
    box(in, u0 - 0.03, u1 + 0.03, v0 - 0.03, v1 + 0.03, fl + 1.1, fl + 1.16, OAK_DK, OAK_DK);           // the counter's ledge
    for (int k = 0; k < 4; k++) {                                                                      // the corner posts
        double cu = k & 1 ? u1 - 0.05 : u0 + 0.05, cv = k & 2 ? v1 - 0.05 : v0 + 0.05;
        box(in, cu - 0.05, cu + 0.05, cv - 0.05, cv + 0.05, fl + 1.16, fl + 2.2, OAK_DK, OAK_DK);
    }
    box(in, u0 + 0.04, u1 - 0.04, v0 + 0.04, v1 - 0.04, fl + 1.16, fl + 2.15, rgb(0.30, 0.33, 0.33), rgb(0.30, 0.33, 0.33));      // the glass and its grille, dark
    for (int k = 1; k < 8; k++) { double vv = v0 + (v1 - v0) * k / 8; box(in, uw - 0.01, uw + 0.01, vv - 0.012, vv + 0.012, fl + 1.2, fl + 2.1, BRASS, BRASS); }
    box(in, u0 - 0.06, u1 + 0.06, v0 - 0.06, v1 + 0.06, fl + 2.2, fl + 2.38, OAK_DK, OAK_DK);           // the cornice
    if (sign) {
        const double us = uw + sd * 0.065;
        face(in, P(us, v0 + 0.1, fl + 2.22), P(us, v1 - 0.1, fl + 2.22), P(us, v1 - 0.1, fl + 2.36), P(us, v0 + 0.1, fl + 2.36), BOARD_BG, A * sd);
        text(in, P(us + sd * 0.005, v, fl + 2.29), N * (double)(-sd), UP, "FARE TO CITY", 0.09, 0.016, 1.5, BOARD_FG);
    }
}
// a pipe railing from (u0, v0) to (u1, v1), 1 m high, on posts
void railing(MeshBuilder& mb, double u0, double v0, double u1, double v1, double fl, Col col) {
    V3 a = P(u0, v0, fl + 1.0), b = P(u1, v1, fl + 1.0); beam(mb, a, b, 0.05, 0.05, col); beam(mb, P(u0, v0, fl + 0.5), P(u1, v1, fl + 0.5), 0.04, 0.04, col);
    double l = length(b - a); int n = m_max(1.0, m_floor(l / 1.5));
    for (int k = 0; k <= n; k++) { double t = (double)k / n, u = u0 + (u1 - u0) * t, v = v0 + (v1 - v0) * t; box(mb, u - 0.025, u + 0.025, v - 0.025, v + 0.025, fl, fl + 1.02, col, col); }
}

// ---- the 1931 platforms: canopies, stair enclosures, the North Shore's side platform ----
// Context of the station being drawn: the route, the station's place, what is drawn into and where it is placed
struct Ctx { const World* w; const RouteData* rd; double s; V3 anchor; MeshBuilder* mb; MeshBuilder* lights; };
const double PH = 1.15;              // the platforms' height above the rail (sim.cpp's)
// the two running tracks at s: ours (0) and the one to the left
void tracks_at(const RouteData& rd, double s, double& a, double& b) {
    a = 0; b = route_left(rd, s);
    for (int k = 0; k < ROUTE_TRACKS; k++) { double t = route_track(rd, s, k); if (t < TRACK_ABSENT && t < 0 && t > b) b = t; }
}
V3 at_track(const Ctx& c, double s, double lat, double y) { Frame f = route_frame(*c.rd, s); return f.p + f.r * lat - c.anchor + V3{0, y, 0}; }
// A station lamp hung under a canopy on a rod, at s and lat, the platform h above the rail; its glow and pool of light
void hung_lamp(const Ctx& c, double s, double lat, double top, double rod) {
    MeshBuilder& mb = *c.mb;
    V3 o = at_track(c, s, lat, PH);
    strut(mb, o + V3{0, top + 0.08, 0}, o + V3{0, rod, 0}, 0.03, IRON);
    V3 l = o + V3{0, top - 0.06, 0};
    face(mb, l + V3{-0.2, 0.08, -0.2}, l + V3{0.2, 0.08, -0.2}, l + V3{0.2, 0.08, 0.2}, l + V3{-0.2, 0.08, 0.2}, rgb(0.18, 0.24, 0.20), UP);       // its enamel shade
    for (int k = 0; k < 4; k++) { double a0 = PI / 2 * k, a1 = a0 + PI / 2; V3 p0 = l + V3{0.2 * m_cos(a0), 0.08, 0.2 * m_sin(a0)}, p1 = l + V3{0.2 * m_cos(a1), 0.08, 0.2 * m_sin(a1)};
        V3 q0 = l + V3{0.28 * m_cos(a0), -0.05, 0.28 * m_sin(a0)}, q1 = l + V3{0.28 * m_cos(a1), -0.05, 0.28 * m_sin(a1)};
        face(mb, p0, p1, q1, q0, rgb(0.18, 0.24, 0.20), V3{m_cos(a0 + PI / 4), 0.5, m_sin(a0 + PI / 4)}); }
    ball(mb, l + V3{0, -0.02, 0}, 0.08, rgb(0.98, 0.92, 0.75, 0.0), 6);
    lamp_halo(*c.lights, l, 0.6, 0.5, HALO_SHADE);      // (under its enamel shade)
    V3 g = at_track(c, s, lat, PH + 0.05); Frame f = route_frame(*c.rd, s);
    V3 n = {0, 1, 0}; u32 v = c.lights->vert(g, n, rgb(1.0, 0.84, 0.52, 0.30));
    for (int k = 0; k <= 14; k++) { double a = 2 * PI * k / 14; c.lights->vert(g + f.t * (m_cos(a) * 5.5) + f.r * (m_sin(a) * 1.6), n, rgb(1.0, 0.84, 0.52, 0)); }
    for (int k = 0; k < 14; k++) c.lights->tri(v, v + 2 + (u32)k, v + 1 + (u32)k, true);
}
// The island platform's canopy of 1931 (South Boulevard, Foster, Noyes, Central; chicago-l.org): "metal columns down the
// center line which split into gently-curving gull wing-shaped roof supports, supporting a wooden canopy roof" (the
// construction photograph of 1931 at South Boulevard; Central and Noyes as they stand). The roof falls to a valley over the
// columns. Columns 20 ft apart, the roof 3.0 m over the deck in the valley and 3.4 m at its edges: ESTIMATED.
void canopy31(const Ctx& c, double s0, double s1) {
    MeshBuilder& mb = *c.mb;
    const Col top = roofc(rgb(0.24, 0.26, 0.25)), under = rgb(0.47, 0.42, 0.34), fascia = rgb(0.22, 0.28, 0.23);
    const double yV = PH + 3.0, yE = PH + 3.4, th = 0.12;
    auto half = [&](double s, double& m, double& w) { double a, b; tracks_at(*c.rd, s, a, b); m = (a + b) / 2; w = m_min((a - b) / 2 - 1.0, 2.6); };
    for (double s = s0; s < s1 - 0.05; s += 3) {
        double sa = s, sb = m_min(s + 3, s1), ma, wa, mb2, wb; half(sa, ma, wa); half(sb, mb2, wb);
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 va = at_track(c, sa, ma, yV), ea = at_track(c, sa, ma + sd * wa, yE), vb = at_track(c, sb, mb2, yV), eb = at_track(c, sb, mb2 + sd * wb, yE);
            face(mb, va, ea, eb, vb, top, UP);
            face(mb, va - UP * th, ea - UP * th, eb - UP * th, vb - UP * th, under, UP * -1.0);
            face(mb, ea - UP * (th + 0.18), eb - UP * (th + 0.18), eb + UP * 0.04, ea + UP * 0.04, fascia, (ea - va) * 1.0);      // the fascia at the eave
            if (NEAR && SNOW) {}
        }
    }
    for (int e = 0; e < 2; e++) {                                                   // the ends, closed
        double s = e ? s1 : s0, m, w; half(s, m, w);
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 v0 = at_track(c, s, m, yV - th), v1 = at_track(c, s, m, yV), e0 = at_track(c, s, m + sd * w, yE - th - 0.18), e1 = at_track(c, s, m + sd * w, yE + 0.04);
            Frame f = route_frame(*c.rd, s);
            face(mb, v0, e0, e1, v1, fascia, f.t * (e ? 1.0 : -1.0));
        }
    }
    // the columns and their curved arms; a purlin along the valley and under each eave
    const double sp = 6.1;
    int n = (int)((s1 - s0 - 1.0) / sp); double off = (s1 - s0 - n * sp) / 2;
    for (int k = 0; k <= n; k++) {
        double s = s0 + off + k * sp, m, w; half(s, m, w);
        Frame f = route_frame(*c.rd, s);
        V3 base = at_track(c, s, m, PH), ft = normalize(V3{f.t.x, 0, f.t.z}), fr = normalize(V3{f.r.x, 0, f.r.z});
        const double yS = PH + 2.45;                                               // where the arms spring from the column
        // the column: a steel H, drawn as a square shaft with flanges
        face(mb, base + fr * -0.11 + ft * -0.09, base + fr * 0.11 + ft * -0.09, base + fr * 0.11 + ft * -0.09 + UP * (yV - th - PH), base + fr * -0.11 + ft * -0.09 + UP * (yV - th - PH), STEEL31, ft * -1.0);
        face(mb, base + fr * -0.11 + ft * 0.09, base + fr * 0.11 + ft * 0.09, base + fr * 0.11 + ft * 0.09 + UP * (yV - th - PH), base + fr * -0.11 + ft * 0.09 + UP * (yV - th - PH), STEEL31, ft);
        face(mb, base + fr * -0.11 + ft * -0.09, base + fr * -0.11 + ft * 0.09, base + fr * -0.11 + ft * 0.09 + UP * (yV - th - PH), base + fr * -0.11 + ft * -0.09 + UP * (yV - th - PH), scale(STEEL31, 0.85), fr * -1.0);
        face(mb, base + fr * 0.11 + ft * -0.09, base + fr * 0.11 + ft * 0.09, base + fr * 0.11 + ft * 0.09 + UP * (yV - th - PH), base + fr * 0.11 + ft * -0.09 + UP * (yV - th - PH), scale(STEEL31, 0.85), fr);
        face(mb, base + fr * -0.2 + ft * -0.2, base + fr * 0.2 + ft * -0.2, base + fr * 0.2 + ft * 0.2, base + fr * -0.2 + ft * 0.2, scale(STEEL31, 0.9), UP);      // its foot plate
        // the arms: from the column's head curving up and out to the eaves, as a quarter ellipse
        for (int sd = -1; sd <= 1; sd += 2) {
            const int S = NEAR ? 6 : 2;
            for (int q = 0; q < S; q++) {
                double t0 = PI / 2 * q / S, t1 = PI / 2 * (q + 1) / S;
                auto pt = [&](double t) {
                    double x = (w - 0.1) * (1 - m_cos(t)), y = yS + (yE - th - yS - 0.02) * m_sin(t);
                    return base + fr * (sd * (x + 0.06)) + UP * (y - PH);
                };
                V3 a = pt(t0), b = pt(t1), dd = normalize(b - a), nrm = normalize(cross(dd, ft)) * 0.09;
                face(mb, a - nrm - ft * 0.05, b - nrm - ft * 0.05, b + nrm - ft * 0.05, a + nrm - ft * 0.05, STEEL31, ft * -1.0);
                face(mb, a - nrm + ft * 0.05, b - nrm + ft * 0.05, b + nrm + ft * 0.05, a + nrm + ft * 0.05, STEEL31, ft);
                face(mb, a + nrm - ft * 0.05, b + nrm - ft * 0.05, b + nrm + ft * 0.05, a + nrm + ft * 0.05, scale(STEEL31, 0.8), nrm);
                face(mb, a - nrm - ft * 0.05, b - nrm - ft * 0.05, b - nrm + ft * 0.05, a - nrm + ft * 0.05, scale(STEEL31, 1.1), nrm * -1.0);
            }
            // a straight tie from the column to the arm's middle, under the roof (the photographs show a second, lighter member)
            if (NEAR) beam(mb, base + UP * (yS + 0.55 - PH), base + fr * (sd * (w * 0.55)) + UP * (yV + (yE - yV) * 0.5 - th - 0.12 - PH), 0.05, 0.08, STEEL31);
        }
    }
    if (NEAR) for (double s = s0; s < s1 - 0.05; s += 6) {                            // purlins
        double sa = s, sb = m_min(s + 6, s1), ma, wa, mbb, wb; half(sa, ma, wa); half(sb, mbb, wb);
        beam(mb, at_track(c, sa, ma, yV - th - 0.1), at_track(c, sb, mbb, yV - th - 0.1), 0.16, 0.2, STEEL31);
        for (int sd = -1; sd <= 1; sd += 2) beam(mb, at_track(c, sa, ma + sd * (wa - 0.15), yE - th - 0.12), at_track(c, sb, mbb + sd * (wb - 0.15), yE - th - 0.12), 0.12, 0.16, STEEL31);
    }
}
// A stair enclosure on an island platform: a wooden house over the stairwell, its door (towards `facing`: +1 the way s grows)
// with the stairs going down behind it; windows in its upper half. 1.9 m wide, `len` long: ESTIMATED.
void stair_house(const Ctx& c, double sA, double len, int facing) {
    MeshBuilder& mb = *c.mb;
    double a, b; tracks_at(*c.rd, sA, a, b);
    const double m = (a + b) / 2, hw = m_min(0.95, (a - b) / 2 - 1.55 - 0.45), Y = PH + 2.55;
    Frame f = route_frame(*c.rd, sA + len / 2);
    C = at_track(c, sA + len / 2, m, PH); A = normalize(V3{f.t.x, 0, f.t.z}); N = normalize(V3{f.r.x, 0, f.r.z});
    const Col wood = rgb(0.30, 0.36, 0.30), trim = rgb(0.80, 0.77, 0.66), roof = roofc(rgb(0.25, 0.25, 0.24));
    const double L = len / 2;
    Wall ws[4] = {wall_of(-L, hw, L, hw), wall_of(L, -hw, -L, -hw), wall_of(L, hw, L, -hw), wall_of(-L, -hw, -L, hw)};      // right side, left side, the +u end, the -u end
    for (int k = 0; k < 4; k++) {
        const Wall& W = ws[k];
        bool door = (k == 2 && facing > 0) || (k == 3 && facing < 0);
        Hole hs[4]; int nh = 0;
        if (door) hs[nh++] = Hole{W.len / 2 - 0.55, W.len / 2 + 0.55, 0.0, 2.1};
        if (NEAR && k < 2) for (int j = 0; j < 3 && nh < 4; j++) { double a0 = 0.5 + j * (W.len - 1.0) / 3, a1 = a0 + (W.len - 1.0) / 3 - 0.3; hs[nh++] = Hole{a0, a1, 1.35, 2.2}; }
        holed(mb, W, 0, W.len, 0, Y, hs, nh, wood);
        for (int j = 0; j < nh; j++) {
            const Hole& e = hs[j];
            if (e.y0 < 0.5) {                                                                   // the doors, swinging, a pair
                wq(mb, W, e.a0, 0, e.a1, e.y1, rgb(0.24, 0.20, 0.15), 0.06);
                if (NEAR) { Hole g1 = {e.a0 + 0.08, (e.a0 + e.a1) / 2 - 0.04, 1.1, 1.95}, g2 = {(e.a0 + e.a1) / 2 + 0.04, e.a1 - 0.08, 1.1, 1.95};
                    glazing(mb, W, g1, 1, 2, 0.04, trim, 0.05, false, 0.2); glazing(mb, W, g2, 1, 2, 0.04, trim, 0.05, false, 0.2); }
                wq(mb, W, e.a0 - 0.08, e.y1, e.a1 + 0.08, e.y1 + 0.1, trim, -0.02);
            } else glazing(mb, W, e, 2, 2, 0.05, trim, 0.04, false, 0.35);
        }
        wq(mb, W, 0, 0, W.len, 0.12, scale(wood, 0.7), -0.01);
    }
    box(mb, -L - 0.12, L + 0.12, -hw - 0.12, hw + 0.12, Y, Y + 0.14, trim, roof);
    if (NEAR) {                                                                                  // a lamp over the door
        Wall W = facing > 0 ? ws[2] : ws[3];
        wall_globe(mb, c.lights, V3{0, 0, 0}, W, W.len / 2, 2.25, 0.25, 0.11, IRON);
    }
}
// The North Shore Line's side platform west of the southbound track (Foster, Noyes, Central): "the supports lined the back of
// the platform and simply arched out over the platform" (chicago-l.org); a wooden windbreak along its back with windows in
// its upper part (Noyes, 1957); the deck of planks; lamps under the canopy. 3.0 m wide: ESTIMATED.
// bare: the roof and its supports alone, over a platform of sim.cpp's on the side sd (-1 beyond the left track, 1 beyond ours), its
// roof arched by `bow` and a latticed girder along its columns: the Ravenswood's canopies of 1907, "a gently curved roof with
// latticed support columns and framing" (chicago-l.org).
void nsl_platform(const Ctx& c, double s0, double s1, double c0, double c1, int sd = -1, bool bare = false, double bow = 0) {
    MeshBuilder& mb = *c.mb;
    const Col deck = SNOW ? rgb(0.80, 0.81, 0.84) : rgb(0.42, 0.33, 0.24), face_c = rgb(0.30, 0.24, 0.18), top = roofc(rgb(0.24, 0.26, 0.25)), under = rgb(0.47, 0.42, 0.34),
              wood = rgb(0.30, 0.36, 0.30), trim = rgb(0.80, 0.77, 0.66);
    auto lat = [&](double s, double d) { double a, b; tracks_at(*c.rd, s, a, b); return sd > 0 ? a + 1.55 + d : b - 1.55 - d; };      // d metres beyond the platform's track edge
    const double W = 3.0;
    for (int e = 0; e < 2 && !bare; e++) {      // (not yet published) its ends, which stood open: the edge board, the framing's end (as deep as each side's face), a railing across from 0.3 m in from the track's edge to the railing along the back (plat_end, src/world.cpp)
        const double se = e ? s1 : s0; const Frame E = route_frame(*c.rd, se);
        const bool cornerPost = e == 0 && NEAR && !(s0 >= c0 - 0.1 && m_min(s0 + 4, s1) <= c1 + 0.1);      // (the pipe railing beyond the roof has its post at the first corner)
        plat_end(mb, c.anchor, *c.rd, PlatEndSpec{PE_NSL, -1, E.p + E.r * lat(se, 0) + UP * PH, E.p + E.r * lat(se, W) + UP * PH, E.t * (e ? 1.0 : -1.0), 0.6, 1.6, true, 0.30, 0.10, true, !cornerPost, false, rgb(0.42, 0.33, 0.24), STEEL31});
    }
    for (double s = s0; s < s1 - 0.05; s += 4) {
        double sb = m_min(s + 4, s1);
        V3 i0 = at_track(c, s, lat(s, 0), PH), o0 = at_track(c, s, lat(s, W), PH), i1 = at_track(c, sb, lat(sb, 0), PH), o1 = at_track(c, sb, lat(sb, W), PH);
        if (bare) {                                                                  // (the arched roof, in five strips from its back to the track; its edge boards)
            V3 r[2][6]; for (int e = 0; e < 2; e++) for (int q = 0; q < 6; q++) { const double t = q / 5.0, se = e ? sb : s; r[e][q] = at_track(c, se, lat(se, W + 0.1 - (W + 0.7) * t), PH + 3.35 - 0.30 * t + bow * 4 * t * (1 - t)); }
            for (int q = 0; q < 5; q++) { face(mb, r[0][q], r[1][q], r[1][q + 1], r[0][q + 1], top, UP); face(mb, r[0][q] - UP * 0.12, r[1][q] - UP * 0.12, r[1][q + 1] - UP * 0.12, r[0][q + 1] - UP * 0.12, under, UP * -1.0); }
            for (int q = 0; q < 6; q += 5) face(mb, r[0][q] - UP * 0.2, r[1][q] - UP * 0.2, r[1][q], r[0][q], rgb(0.22, 0.28, 0.23), q ? i0 - o0 : o0 - i0);
            for (int e = 0; e < 2; e++) if (e ? s >= s1 - 4.05 : s < s0 + 0.05) for (int q = 0; q < 5; q++) face(mb, r[e][q] - UP * 0.2, r[e][q + 1] - UP * 0.2, r[e][q + 1], r[e][q], rgb(0.22, 0.28, 0.23), (i1 - i0) * (e ? 1.0 : -1.0));
            continue;
        }
        face(mb, i0, o0, o1, i1, deck, UP);
        face(mb, i0, i1, i1 - UP * 0.6, i0 - UP * 0.6, face_c, i0 - o0);
        face(mb, o0, o1, o1 - UP * 1.6, o0 - UP * 1.6, face_c, o0 - i0);
        bool roofed = s >= c0 - 0.1 && sb <= c1 + 0.1;
        if (roofed) {                                                                // the roof, falling towards the track
            V3 r0 = at_track(c, s, lat(s, W + 0.1), PH + 3.35), r1 = at_track(c, sb, lat(sb, W + 0.1), PH + 3.35), f0 = at_track(c, s, lat(s, -0.6), PH + 3.05), f1 = at_track(c, sb, lat(sb, -0.6), PH + 3.05);
            face(mb, r0, r1, f1, f0, top, UP); face(mb, r0 - UP * 0.12, r1 - UP * 0.12, f1 - UP * 0.12, f0 - UP * 0.12, under, UP * -1.0);
            face(mb, f0 - UP * 0.3, f1 - UP * 0.3, f1, f0, rgb(0.22, 0.28, 0.23), f0 - r0);
            // the windbreak along the back: boards to 1.3 m, windows over them, up to the roof
            V3 b0 = at_track(c, s, lat(s, W - 0.08), PH), b1 = at_track(c, sb, lat(sb, W - 0.08), PH), in = i0 - o0, inn = normalize(in);
            face(mb, b0, b1, b1 + UP * 1.3, b0 + UP * 1.3, wood, in);
            if (NEAR) { face(mb, b0 + UP * 1.3, b1 + UP * 1.3, b1 + UP * 2.6, b0 + UP * 2.6, rgb(0.16, 0.18, 0.20), in);
                        face(mb, b0 + UP * 2.6, b1 + UP * 2.6, b1 + UP * 3.3, b0 + UP * 3.3, wood, in);
                        for (int q = 0; q < 2; q++) { V3 m0 = b0 + (b1 - b0) * (0.5 * q) + in * 0.02; face(mb, m0 + UP * 1.3, m0 + (b1 - b0) * 0.03 + UP * 1.3, m0 + (b1 - b0) * 0.03 + UP * 2.6, m0 + UP * 2.6, trim, in); } }
            else face(mb, b0 + UP * 1.3, b1 + UP * 1.3, b1 + UP * 3.3, b0 + UP * 3.3, wood, in);
            face(mb, b0 - inn * 0.05, b1 - inn * 0.05, b1 - inn * 0.05 + UP * 3.3, b0 - inn * 0.05 + UP * 3.3, wood, in * -1.0);      // (its outer face, apart from the inner)
        } else if (NEAR) {                                                           // a pipe railing along the back beyond the roof
            V3 b0 = at_track(c, s, lat(s, W - 0.1), PH + 1.0), b1 = at_track(c, sb, lat(sb, W - 0.1), PH + 1.0);
            beam(mb, b0, b1, 0.05, 0.05, STEEL31); beam(mb, b0 - UP * 0.5, b1 - UP * 0.5, 0.04, 0.04, STEEL31);
            strut(mb, b0 - UP * 1.0, b0 + UP * 0.03, 0.05, STEEL31);
        }
    }
    // the supports: a column at the back every 20 ft, arching out under the roof towards the track
    for (double s = c0 + 1.0; s < c1 - 0.5; s += 6.1) {
        V3 base = at_track(c, s, lat(s, W - 0.25), PH), out = normalize(at_track(c, s, lat(s, 0), PH) - base);
        const double reach = W + 0.45, back = W + 0.1 - (W - 0.25);             // (the roof's back edge lies `back` behind the column)
        auto yU = [&](double x) { double t = (x + back) / (W + 0.7); return 3.35 - 0.30 * t - 0.12 + bow * 4 * t * (1 - t); };     // the roof's underside over the platform
        strut(mb, base, base + UP * (yU(0) - 0.05), 0.2, STEEL31);
        const int S = NEAR ? 6 : 2;
        for (int q = 0; q < S; q++) {
            double t0 = PI / 2 * q / S, t1 = PI / 2 * (q + 1) / S;
            auto pt = [&](double t) { double x = reach * (1 - m_cos(t)); return base + out * x + UP * (yU(x) - 0.06 - (1 - m_sin(t)) * 0.75); };
            strut(mb, pt(t0), pt(t1), 0.12, STEEL31);
        }
        if (bare && s + 6.1 < c1 - 0.5) {                                            // the latticed girder on to the next column
            V3 b2 = at_track(c, s + 6.1, lat(s + 6.1, W - 0.25), PH); const double y0 = yU(0) - 0.52, y1 = yU(0) - 0.08;
            beam(mb, base + UP * y0, b2 + UP * y0, 0.07, 0.07, STEEL31);
            for (int q = 0; q < 8 && NEAR; q++) strut(mb, base + (b2 - base) * (q / 8.0) + UP * (q & 1 ? y1 : y0), base + (b2 - base) * ((q + 1) / 8.0) + UP * (q & 1 ? y0 : y1), 0.045, STEEL31);
        }
    }
    for (double s = c0 + 4.0; s < c1 - 2 && !bare; s += 11) hung_lamp(c, s, lat(s, 1.2), 2.7, 3.05);
}
// A station's name on a board hung under the canopy, lettered on both faces, at s and lat, its faces along the track
void name_board(const Ctx& c, double s, double lat, double y, const char* name) {
    MeshBuilder& mb = *c.mb;
    Frame f = route_frame(*c.rd, s); V3 ft = normalize(V3{f.t.x, 0, f.t.z}), fr = normalize(V3{f.r.x, 0, f.r.z});
    const double h = 0.42, w = text_width(name, 0.24, 1.6) + 0.6;
    V3 o = at_track(c, s, lat, y);
    face(mb, o - ft * (w / 2) - UP * h, o + ft * (w / 2) - UP * h, o + ft * (w / 2), o - ft * (w / 2), BOARD_BG, fr);
    face(mb, o - ft * (w / 2) - UP * h - fr * 0.04, o + ft * (w / 2) - UP * h - fr * 0.04, o + ft * (w / 2) - fr * 0.04, o - ft * (w / 2) - fr * 0.04, BOARD_BG, fr * -1.0);
    if (NEAR) {
        text(mb, o - UP * (h / 2) + fr * 0.015, ft, UP, name, 0.24, 0.045, 1.6, BOARD_FG);
        text(mb, o - UP * (h / 2) - fr * 0.055, ft * -1.0, UP, name, 0.24, 0.045, 1.6, BOARD_FG);
    }
    for (int e = -1; e <= 1; e += 2) strut(mb, o + ft * (e * (w / 2 - 0.2)), o + ft * (e * (w / 2 - 0.2)) + UP * 0.5, 0.025, IRON);
}
}

// ======================================================================================================================
// The stations
// ======================================================================================================================
namespace {
// ---- South Boulevard (1931, Arthur U. Gerber) ----
// "The front elevation combines elements of Doric and Beaux-Arts designs, executed in off-white terra cotta. Trademark Gerber
// details include the laurel-framed cartouches, a pair of Greek Revival Doric columns framing the entrance, gloved lights and
// the words "Rapid Transit" above the door in terra cotta." Inside: "smooth stone ... terrazzo flooring and "art marble" and
// plaster walls ... a decorative Prairie School-influenced wooden ticket agent's booth in the middle of the interior and a few
// railings for fare control" (chicago-l.org). The house stands under the tracks north of South Boulevard, its front on the
// street, its sides "brick and glass paneled" (the photographs of 29 May and 1 July 1931, 1985, 2002). Its outline: the
// bridge OpenStreetMap draws over street and house (way 149598124, 50 m); between the embankment's walls.
const double SB_FRONT = -56.0, SB_BACK = -27.0;           // metres from the station's place (the street's north walk; the north abutment)
// One Gerber terra cotta front of 1931: corner piers with laurel-framed cartouches and swags, between them a recessed entrance
// behind two fluted Doric columns in antis, RAPID TRANSIT in the frieze, a cornice. Drawn on the wall W from a = 0 to W.len,
// floor to H. `bays`: the width of each part between the piers (shops either side at Central, side lights at South Blvd)
struct Front { double pier, side, col, door, H, recess; bool shops; Col tc, tc2; };
void gerber_front(MeshBuilder& mb, MeshBuilder* in, MeshBuilder* lights, V3 lightOff, const Wall& W, const Front& F) {
    const double L = W.len, H = F.H, yA = H - 0.95, yF = H - 0.66, yC = H - 0.24;    // the architrave, the frieze, the cornice
    const Col tc = F.tc, tc2 = F.tc2, joint = scale(F.tc, 0.80);
    const double p0 = F.pier, p1 = L - F.pier;                                           // the inner faces of the piers
    // the piers: a dark granite base, the shaft of terra cotta blocks in courses, a capital band, the cartouche
    for (int e = 0; e < 2; e++) {
        double a0 = e ? p1 : 0, a1 = e ? L : p0;
        wblock(mb, W, a0 - (e ? 0 : 0.06), a1 + (e ? 0.06 : 0), -0.6, 0.42, -0.16, 0.3, GRANITE);
        wblock(mb, W, a0, a1, 0.42, yA, -0.12, 0.3, tc, false);
        if (NEAR) {
            for (double y = 0.42 + 0.46; y < yA - 0.1; y += 0.46) wq(mb, W, a0 + 0.01, y - 0.012, a1 - 0.01, y + 0.012, joint, -0.125);      // the courses
            double am = (a0 + a1) / 2;
            wq(mb, W, am - 0.012, 0.42, am + 0.012, yA - 0.05, joint, -0.125);
            // the cartouche over the pier: a blank shield in a scrolled frame, a garland of laurel slung beneath it from its upper
            // corners, and the garland's ends falling as drops either side (the photographs of 29 May 1931 and 2002)
            const double cy = (yA + yF) / 2 + 0.05, rx = m_min(0.36, (a1 - a0) * 0.2), ry = 0.34;
            wblock(mb, W, am - rx - 0.06, am + rx + 0.06, cy - ry * 0.55, cy + ry + 0.06, -0.24, -0.1, scale(tc, 0.97));      // the frame
            wblock(mb, W, am - rx, am + rx, cy - ry * 0.45, cy + ry, -0.28, -0.2, scale(tc, 1.05));                              // the shield
            tri(mb, W.W(am - rx, cy - ry * 0.45, -0.28), W.W(am, cy - ry * 1.05, -0.28), W.W(am + rx, cy - ry * 0.45, -0.28), scale(tc, 1.05), W.n);
            tri(mb, W.W(am - rx - 0.06, cy - ry * 0.55, -0.24), W.W(am, cy - ry * 1.2, -0.24), W.W(am + rx + 0.06, cy - ry * 0.55, -0.24), scale(tc, 0.97), W.n);
            for (int sd = -1; sd <= 1; sd += 2) wblock(mb, W, am + sd * (rx + 0.06) - 0.07, am + sd * (rx + 0.06) + 0.07, cy + ry - 0.1, cy + ry + 0.12, -0.3, -0.1, tc2);   // the scrolls at its head
            const int G = 11; const double gw = rx + 0.42, gd = 0.62;
            for (int k = 0; k <= G; k++) {                                                   // the garland, leaf by leaf, fuller at its middle
                double t = (double)k / G, x = am - gw * m_cos(PI * t), y = cy + ry * 0.6 - gd * m_sin(PI * t), r = 0.05 + 0.05 * m_sin(PI * t);
                wblock(mb, W, x - r - 0.02, x + r + 0.02, y - r, y + r, -0.25, -0.1, scale(tc, 0.92 + 0.06 * (k & 1)));
            }
            for (int sd = -1; sd <= 1; sd += 2)                                              // the drops
                for (int k = 0; k < 4; k++) { double x = am + sd * (gw + 0.06), y = cy + ry * 0.6 - 0.12 - k * 0.15, r = 0.065 - 0.01 * k;
                    wblock(mb, W, x - r, x + r, y - r, y + r, -0.24, -0.1, scale(tc, 0.94)); }
        }
        wblock(mb, W, a0 - 0.04, a1 + 0.04, yA - 0.14, yA, -0.18, 0.3, tc2);                  // the pier's capital band
    }
    // the entablature over the whole front: architrave, frieze, cornice
    wblock(mb, W, 0, L, yA, yF, -0.1, 0.3, tc2);
    wblock(mb, W, 0, L, yF, yC, -0.12, 0.3, tc);
    wblock(mb, W, -0.12, L + 0.12, yC, yC + 0.1, -0.3, 0.3, tc2);
    wblock(mb, W, -0.16, L + 0.16, yC + 0.1, H, -0.38, 0.3, scale(tc2, 1.04));
    if (NEAR) for (double a = 0.15; a < L - 0.1; a += 0.32) wblock(mb, W, a, a + 0.14, yC - 0.06, yC, -0.2, -0.1, tc2);      // dentils
    // the recessed entrance between the piers: its floor, ceiling, side walls; the doors and lights at its back
    const double R = F.recess;
    face(mb, W.W(p0, 0.02, 0), W.W(p1, 0.02, 0), W.W(p1, 0.02, R), W.W(p0, 0.02, R), rgb(0.70, 0.68, 0.63), UP);
    face(mb, W.W(p0, yA, -0.1), W.W(p1, yA, -0.1), W.W(p1, yA, R), W.W(p0, yA, R), scale(tc, 0.9), UP * -1.0);
    face(mb, W.W(p0, 0, 0), W.W(p0, 0, R), W.W(p0, yA, R), W.W(p0, yA, 0), scale(tc, 0.9), W.h);
    face(mb, W.W(p1, 0, 0), W.W(p1, 0, R), W.W(p1, yA, R), W.W(p1, yA, 0), scale(tc, 0.9), W.h * -1.0);
    // the columns at the front, fluted, on square plinths, with a cushion and abacus
    const double cA = p0 + F.side + F.col / 2, cB = p1 - F.side - F.col / 2, cr = F.col / 2;
    const double cs[2] = {cA, cB};
    for (double ca : cs) {
        V3 cc = W.W(ca, 0, 0.1);
        const V3 saveC = C, saveA = A, saveN = N;
        C = cc; A = W.h; N = W.n * -1.0;
        box(mb, -cr - 0.06, cr + 0.06, -cr - 0.06, cr + 0.06, 0, 0.16, scale(tc2, 0.95), tc2);
        prism(mb, 0, 0, cr, cr, NEAR ? 16 : 8, 0.16, 0.26, tc2, false, false);
        prism(mb, 0, 0, cr * 0.94, cr * 0.82, NEAR ? 20 : 8, 0.26, yA - 0.32, tc, NEAR, false);
        prism(mb, 0, 0, cr * 0.84, cr * 1.08, NEAR ? 16 : 8, yA - 0.32, yA - 0.16, tc2, false, false);     // the echinus
        box(mb, -cr * 1.12, cr * 1.12, -cr * 1.12, cr * 1.12, yA - 0.16, yA, tc2, tc2);                   // the abacus
        C = saveC; A = saveA; N = saveN;
    }
    // the doors and glass at the back of the recess: brass-framed glass doors under transoms; at Central, shop windows
    // between the piers and the columns, at South Boulevard a door and a light either side
    auto glass_bay = [&](double a0, double a1, bool doors, int leaves) {
        wq(mb, W, a0, yA - 0.62, a1, yA - 0.56, BRASS, R - 0.03);                       // the transom bar
        Hole tr = {a0 + 0.05, a1 - 0.05, yA - 0.56, yA - 0.08};
        glazing(mb, W, tr, leaves, 1, 0.05, BRASS, R, in != nullptr, 0.05);
        if (doors) {
            double lw = (a1 - a0) / leaves;
            for (int k = 0; k < leaves; k++) {
                double b0 = a0 + k * lw, b1 = b0 + lw;
                Hole g = {b0 + 0.09, b1 - 0.09, 0.32, yA - 0.7};
                glazing(mb, W, g, 1, 1, 0.04, BRASS, R, in != nullptr, 0.05);
                wq(mb, W, b0, 0.0, b1, 0.32, BRASS, R - 0.01);                          // the kick plate
                wq(mb, W, b0, 0.32, b0 + 0.09, yA - 0.62, BRASS, R - 0.01); wq(mb, W, b1 - 0.09, 0.32, b1, yA - 0.62, BRASS, R - 0.01);
                wq(mb, W, b0 + 0.09, yA - 0.7, b1 - 0.09, yA - 0.62, BRASS, R - 0.01);
                if (NEAR) { double hx = k & 1 ? b0 + 0.15 : b1 - 0.15; wq(mb, W, hx - 0.02, 0.9, hx + 0.02, 1.25, rgb(0.85, 0.70, 0.36), R - 0.04); }    // the push bar
            }
        } else {
            wq(mb, W, a0, 0.0, a1, 0.55, GRANITE, R - 0.01);                            // a shop window on its dark base
            Hole g = {a0 + 0.05, a1 - 0.05, 0.55, yA - 0.62};
            glazing(mb, W, g, F.shops ? 2 : 1, 1, 0.05, BRASS, R, in != nullptr, 0.05);
        }
    };
    if (F.shops) {
        glass_bay(p0 + 0.05, cA - cr - 1.05, false, 1); glass_bay(cA - cr - 1.0, cA - cr - 0.05, true, 1);
        glass_bay(cB + cr + 0.05, cB + cr + 1.0, true, 1); glass_bay(cB + cr + 1.05, p1 - 0.05, false, 1);
    } else {
        glass_bay(p0 + 0.05, cA - cr - 0.05, false, 1); glass_bay(cB + cr + 0.05, p1 - 0.05, true, 1);
    }
    glass_bay(cA + cr + 0.05, cB - cr - 0.05, true, 4);
    // the wall over the doors at the back of the recess, up to the soffit
    wq(mb, W, p0, yA - 0.08, p1, yA, scale(tc, 0.9), R);
    // RAPID TRANSIT in the frieze, in dark glazed letters
    if (NEAR) text(mb, W.W((cA + cB) / 2, (yF + yC) / 2 - 0.02, -0.135), W.h, UP, "RAPID TRANSIT", 0.30, 0.055, 1.7, LETTER_DK);
    // the gloved lights: a globe on a bracket on each pier's face, and two hanging in the entrance
    if (lights || NEAR) {
        wall_globe(mb, lights, lightOff, W, F.pier / 2, yA - 1.55, 0.45, 0.18, IRON);
        wall_globe(mb, lights, lightOff, W, L - F.pier / 2, yA - 1.55, 0.45, 0.18, IRON);
        for (double ca : cs) {
            V3 g = W.W(ca + (ca < L / 2 ? 1 : -1) * 1.1, yA - 0.55, R * 0.4);
                    if (NEAR) { strut(mb, g + UP * 0.15, g + UP * 0.55, 0.025, IRON); ball(mb, g, 0.17, rgb(0.95, 0.93, 0.84, 0.0)); }
            if (lights) lamp_halo(*lights, g + lightOff, 1.0, 0.45);
        }
    }
}
// brick side walls with a band of tall windows, a stone sill course and a coping
void brick_side(MeshBuilder& mb, const Wall& W, double H, double a0, double a1, int nWin, double wW, double y0, double y1, Col brick, Col stone, double lit) {
    Hole hs[12]; int nh = 0;
    for (int k = 0; k < nWin && nh < 12; k++) { double am = a0 + (a1 - a0) * (k + 0.5) / nWin; hs[nh++] = Hole{am - wW / 2, am + wW / 2, y0, y1}; }
    holed(mb, W, 0, W.len, -0.6, H, hs, nh, brick);
    for (int k = 0; k < nh; k++) {
        reveals(mb, W, hs[k], 0.18, scale(brick, 0.85), stone);
        glazing(mb, W, hs[k], 3, 2, 0.06, rgb(0.84, 0.83, 0.78), 0.12, false, lit + 0.06 * k);
    }
    if (NEAR) wblock(mb, W, 0, W.len, y0 - 0.14, y0 - 0.02, -0.06, 0.0, stone);        // the sill course
    wblock(mb, W, -0.02, W.len + 0.02, H - 0.25, H, -0.08, 0.0, stone);                    // the coping
    wblock(mb, W, 0, W.len, -0.6, 0.35, -0.04, 0.0, scale(brick, 0.8), false);              // the base
}

// T: another of the kind, from its front at sF along the line to its back at sB (either way), so wide about the tracks' middle and
// so high: Western Avenue's on the Ravenswood, rebuilt in the late 1920s, "of the white terra cotta and brick beaux-arts variety,
// with a grand front entrance with storefronts on Western, designed by company architect Arthur Gerber ... laurel-framed
// cartouches, pairs of Greek-revival Doric columns and the words "Rapid Transit" above the door" (chicago-l.org; no photograph of
// it was found: its parts are Central Street's, shops either side of the entrance)
struct Terra { double sF, sB, half, H; };
void south_blvd(MeshBuilder& mb, MeshBuilder* in, MeshBuilder* lights, V3 lightOff, const Ctx& c, double floorY, const Terra* T = nullptr) {
    const RouteData& rd = *c.rd;
    const double sF = T ? T->sF : c.s + SB_FRONT, sB = T ? T->sB : c.s + SB_BACK, sm = (sF + sB) / 2;
    Frame f = route_frame(rd, sF);
    double vR = 2.7 + 1.25, vL = route_left(rd, sm) - 2.7 - 1.25;                 // the embankment's walls (world.cpp: FORM_R, WALL_OUT)
    if (T) { double a, b; tracks_at(rd, sF, a, b); f.p = f.p + f.r * ((a + b) / 2); vR = T->half; vL = -T->half; }
    // The walls rise to a metre under the rails: the bridge's girders over the house bear on them (its rooms' ceiling is under
    // the girders' bottoms)
    const double H = T ? T->H : route_frame(rd, sm).p.y - 1.0 - floorY, YC = T ? T->H - 0.5 : route_frame(rd, sm).p.y - 2.1 - floorY;
    const double Lh = m_abs(sB - sF);
    // the frame: at the front's middle, on the floor
    C = V3{f.p.x, floorY, f.p.z} - c.anchor; A = normalize(V3{f.t.x, 0, f.t.z}); N = normalize(V3{f.r.x, 0, f.r.z});
    if (sB < sF) { A = A * -1.0; N = N * -1.0; }                                    // (its front looking out along the line)
    const Col tc = rgb(0.86, 0.85, 0.80), tc2 = rgb(0.89, 0.88, 0.83), brick = rgb(0.43, 0.24, 0.18), stone = rgb(0.80, 0.78, 0.72);
    // the front: seen from the street (from -u) the left end is the west (-v)
    Wall front = wall_of(0, vL, 0, vR);
    Front F = {2.0, 1.75, 0.66, 0, H, 1.6, false, tc, tc2};
    if (T) F = Front{1.45, 4.25, 0.62, 0, H, 1.4, true, tc, tc2};                    // (Central Street's parts)
    gerber_front(mb, in, lights, lightOff, front, F);
    // the sides, brick and glass: east (seen from the east the left end is the front), west
    Wall east = wall_of(0, vR, Lh, vR), west = wall_of(Lh, vL, 0, vL);
    brick_side(mb, east, H, 2.5, 18.5, 5, 1.5, 1.05, 2.75, brick, stone, 0.12);
    brick_side(mb, west, H, Lh - 18.5, Lh - 2.5, 5, 1.5, 1.05, 2.75, brick, stone, 0.18);
    // the roof under the deck, and its parapet's top where it shows beyond the girders
    face(mb, P(0, vL, H), P(Lh, vL, H), P(Lh, vR, H), P(0, vR, H), roofc(TAR), UP);
    if (!in || !NEAR) return;
    // ---- inside: the fare control hall (1 July 1931): terrazzo, "art marble" wainscot and plaster, the agent's booth in the
    // middle, railings and gates, globes on stems; the stairs to the platform at its back. ASSUMED: its depth (12 m), the booth's
    // and the railings' places
    MeshBuilder& I = *in;
    const double r0 = F.recess, r1 = 13.5, w0 = vL + 0.3, w1 = vR - 0.3, fl = 0.02, yc = m_min(YC, H - 0.25);
    face(I, P(r0, w0, fl), P(r1, w0, fl), P(r1, w1, fl), P(r0, w1, fl), TERRAZZO, UP);
    for (int k = 0; k < 2; k++) { double v = k ? w1 - 0.5 : w0 + 0.35; face(I, P(r0 + 0.3, v, fl + 0.003), P(r1 - 0.3, v, fl + 0.003), P(r1 - 0.3, v + 0.15, fl + 0.003), P(r0 + 0.3, v + 0.15, fl + 0.003), TERRAZZO_DK, UP); }
    face(I, P(r0, w0, yc), P(r1, w0, yc), P(r1, w1, yc), P(r0, w1, yc), PLASTER, UP * -1.0);
    Wall iw[3] = {wall_of(r1, w1, r0, w1), wall_of(r0, w0, r1, w0), wall_of(r1, w0, r1, w1)};      // seen from inside: east, west, back
    for (int k = 0; k < 3; k++) {
        const Wall& W2 = iw[k];
        wq(I, W2, 0, fl, W2.len, 1.25, WAINSCOT); wq(I, W2, 0, 1.25, W2.len, 1.33, OAK_DK, -0.02); wq(I, W2, 0, 1.33, W2.len, yc, PLASTER);
        if (k < 2) for (int j = 0; j < 4; j++) { double a = 1.6 + j * (W2.len - 3.2) / 3; wq(I, W2, a - 0.7, 1.75, a + 0.7, 2.75, rgb(0.60, 0.66, 0.70), -0.01); }      // the clerestory's light
    }
    // the back wall's doorways to the two stairs, dark
    { for (int e = 0; e < 2; e++) { double v = e ? w1 - 2.2 : w0 + 2.2; face(I, P(r1 - 0.02, v - 0.8, fl), P(r1 - 0.02, v + 0.8, fl), P(r1 - 0.02, v + 0.8, 2.3), P(r1 - 0.02, v - 0.8, 2.3), rgb(0.10, 0.09, 0.08), A * -1.0); } }
    agent_booth(I, (r0 + r1) / 2 + 1.0, (w0 + w1) / 2, 1.7, 1.5, fl, false);
    for (int e = 0; e < 2; e++) {                                                    // the fare-control railings either side of the booth, a gate in each
        double v = (w0 + w1) / 2 + (e ? 1 : -1) * 0.75;
        railing(I, (r0 + r1) / 2 + 1.0, v, (r0 + r1) / 2 + 1.0, e ? w1 - 1.6 : w0 + 1.6, fl, BRASS);
    }
    box(I, r0 + 0.6, r0 + 1.4, w0 + 0.3, w0 + 2.2, fl, fl + 1.3, OAK, OAK);            // a newsstand by the door, its rack of papers
    box(I, r0 + 0.6, r0 + 0.7, w0 + 0.3, w0 + 2.2, fl + 1.3, fl + 1.8, OAK_DK, OAK_DK);
    for (int k = 0; k < 3; k++) for (int j = 0; j < 2; j++) pendant(I, r0 + 2.5 + k * 3.8, w0 + (w1 - w0) * (j + 1) / 3.0, yc, yc - 1.0);
}
// The platforms' fixtures at South Boulevard: the canopy (from the photographs: over most of the island's length, from
// above the viaduct north), the two stair enclosures over the stairs up from the house, the name boards
void south_blvd_platform(const Ctx& c) {
    const double s0 = c.s - 70, s1 = c.s + 14;
    canopy31(c, s0, s1);
    stair_house(c, c.s + SB_FRONT + 6.5, 5.5, -1);
    stair_house(c, c.s + SB_BACK - 8.5, 5.5, 1);
    double a, b; tracks_at(*c.rd, c.s - 10, a, b);
    for (int k = 0; k < 3; k++) { double s = c.s - 52 + k * 26 + 6; double m; tracks_at(*c.rd, s, a, b); m = (a + b) / 2; double w = m_min((a - b) / 2 - 1.0, 2.6);
        name_board(c, s, m + w - 0.35, PH + 3.05, "SOUTH BOULEVARD"); name_board(c, s + 3, m - w + 0.35, PH + 3.05, "SOUTH BOULEVARD"); }
}
}

// ======================================================================================================================
namespace {
// ---- Central Street (1931, Arthur U. Gerber) ----
// "On the street elevation, two retail spaces were provided on either side of the entrance. Inside, these flanked the corridor
// that led to the fare controls, which were located at the back of the building. The station had multiple agent's booths to
// serve the large crowds that often came to watch sporting events at Northwestern University's nearby Dyche Stadium"; "an
// auxiliary exit on the north side of Central Street ... a line of small ticket agent's booths"; "one island between the two
// tracks and an additional side platform to the west of the inbound track" for southbound North Shore trains (chicago-l.org;
// the 1958 photograph of four booths lettered FARE TO CITY). Its outline: OpenStreetMap way 1461906172, its front along the
// street at a slant; the bridge drawn here ends 2 m short of its back.
const double CE_BACK = -60.4, CE_FRONT_W = -29.3, CE_FRONT_E = -35.8, CE_W = -11.9, CE_E = 3.4;      // from the station's place; lat
void central(MeshBuilder& mb, MeshBuilder* in, MeshBuilder* lights, V3 lightOff, const Ctx& c, double floorY) {
    const RouteData& rd = *c.rd;
    const double sB = c.s + CE_BACK, sm = c.s + (CE_BACK + CE_FRONT_E) / 2;
    Frame f = route_frame(rd, sB);
    const double H = route_frame(rd, sm).p.y - 1.0 - floorY, YC = route_frame(rd, sm).p.y - 2.1 - floorY;      // (as South Boulevard's)
    C = V3{f.p.x, floorY, f.p.z} - c.anchor; A = normalize(V3{f.t.x, 0, f.t.z}); N = normalize(V3{f.r.x, 0, f.r.z});
    const double uW = CE_FRONT_W - CE_BACK, uE = CE_FRONT_E - CE_BACK;              // the front's ends, along the line from the back
    const Col tc = rgb(0.83, 0.78, 0.65), tc2 = rgb(0.86, 0.81, 0.69), brick = rgb(0.50, 0.27, 0.20), stone = rgb(0.80, 0.76, 0.66);
    // the front, seen from Central Street (from +u): its left end the east
    Wall front = wall_of(uE, CE_E, uW, CE_W);
    Front F = {1.45, 4.25, 0.62, 0, H, 1.4, true, tc, tc2};
    gerber_front(mb, in, lights, lightOff, front, F);
    // the sides: brick, the shops' windows near the front
    Wall east = wall_of(0, CE_E, uE, CE_E), west = wall_of(uW, CE_W, 0, CE_W);
    brick_side(mb, east, H, uE - 13.0, uE - 2.0, 4, 1.3, 1.05, 2.75, brick, stone, 0.14);
    brick_side(mb, west, H, 2.0, 13.0, 4, 1.3, 1.05, 2.75, brick, stone, 0.2);
    face(mb, P(0, CE_W, H), P(uW, CE_W, H), P(uE, CE_E, H), P(0, CE_E, H), roofc(TAR), UP);
    if (!in || !NEAR) return;
    // ---- inside: the corridor between the shops to the fare controls at the back, its four booths (1958); the shops with
    // their counters. ASSUMED: the shops' depth (9 m), their fittings
    MeshBuilder& I = *in;
    const double fl = 0.02, yc = m_min(YC, H - 0.25);
    auto ufront = [&](double v) { return uW + (v - CE_W) * (uE - uW) / (CE_E - CE_W) - 1.0; };      // just behind the front
    const double cv0 = -4.25 - 2.0, cv1 = -4.25 + 2.0;                               // the corridor's walls (lat), round the entrance
    const double uBk = 4.0, uShop = 9.0;                                             // the fare controls' line; the shops' back walls from the front
    face(I, P(uBk, cv0, fl), P(ufront(cv0), cv0, fl), P(ufront(cv1), cv1, fl), P(uBk, cv1, fl), TERRAZZO, UP);
    face(I, P(uBk, cv0, yc), P(ufront(cv0), cv0, yc), P(ufront(cv1), cv1, yc), P(uBk, cv1, yc), PLASTER, UP * -1.0);
    for (int e = 0; e < 2; e++) {
        double v = e ? cv1 : cv0, u1 = ufront(v);
        Wall cw = e ? wall_of(u1, v, uBk, v) : wall_of(uBk, v, u1, v);
        wq(I, cw, 0, fl, cw.len, 1.1, WAINSCOT); wq(I, cw, 0, 1.1, cw.len, yc, PLASTER);
        if (NEAR) { Hole sh = {1.0, cw.len - 3.5, 0.6, 2.6}; wq(I, cw, sh.a0, sh.y0, sh.a1, sh.y1, rgb(0.55, 0.60, 0.62), -0.01); }      // the shops' windows onto the corridor
    }
    // the fare controls: the hall at the back across the whole width, its four booths in a row, the passage TO TRAINS
    const double hv0 = CE_W + 0.4, hv1 = CE_E - 0.4;
    face(I, P(0.4, hv0, fl), P(uBk, hv0, fl), P(uBk, hv1, fl), P(0.4, hv1, fl), TERRAZZO, UP);
    face(I, P(0.4, hv0, yc), P(uBk, hv0, yc), P(uBk, hv1, yc), P(0.4, hv1, yc), PLASTER, UP * -1.0);
    face(I, P(0.42, hv0, fl), P(0.42, hv1, fl), P(0.42, hv1, yc), P(0.42, hv0, yc), PLASTER, A);
    face(I, P(0.43, -5.5, fl), P(0.43, -3.0, fl), P(0.43, -3.0, 2.3), P(0.43, -5.5, 2.3), rgb(0.10, 0.09, 0.08), A);       // TO TRAINS: the passage to the stairs
    if (NEAR) { face(I, P(0.45, -5.6, 2.35), P(0.45, -2.9, 2.35), P(0.45, -2.9, 2.7), P(0.45, -5.6, 2.7), BOARD_BG, A); text(I, P(0.47, -4.25, 2.52), N * -1.0, UP, "TO TRAINS", 0.18, 0.03, 1.6, BOARD_FG); }
    for (int k = 0; k < 4; k++) agent_booth(I, uBk - 0.9, -10.0 + k * 2.6 + (k > 1 ? 2.6 : 0), 1.4, 1.5, fl, true, 1);
    for (int k = 0; k < 3; k++) pendant(I, uBk + 2.0 + k * 5.0, -4.25, yc, yc - 1.0);
    for (int k = 0; k < 3; k++) pendant(I, 2.0, -9.5 + k * 5.0, yc, yc - 1.0);
    // the shops: a counter, shelves at the back, a lamp
    for (int e = 0; e < 2; e++) {
        double v0 = e ? cv1 + 0.1 : CE_W + 0.4, v1 = e ? CE_E - 0.4 : cv0 - 0.1, vm = (v0 + v1) / 2, uf = ufront(vm);
        face(I, P(uf - uShop, v0, fl), P(uf, v0, fl), P(uf, v1, fl), P(uf - uShop, v1, fl), rgb(0.55, 0.45, 0.33), UP);
        face(I, P(uf - uShop, v0, yc), P(uf, v0, yc), P(uf, v1, yc), P(uf - uShop, v1, yc), PLASTER, UP * -1.0);
        face(I, P(uf - uShop, v0, fl), P(uf - uShop, v1, fl), P(uf - uShop, v1, yc), P(uf - uShop, v0, yc), rgb(0.70, 0.66, 0.56), A);
        box(I, uf - uShop + 0.05, uf - uShop + 0.5, v0 + 0.2, v1 - 0.2, fl, fl + 2.2, OAK_DK, OAK_DK);          // shelves
        for (int q = 1; q < 5; q++) box(I, uf - uShop + 0.5, uf - uShop + 0.52, v0 + 0.2, v1 - 0.2, fl + q * 0.45, fl + q * 0.45 + 0.03, OAK, OAK);
        box(I, uf - uShop + 2.0, uf - uShop + 2.6, v0 + 0.4, v1 - 0.4, fl, fl + 1.0, OAK, OAK);                   // the counter
        pendant(I, uf - uShop / 2, vm, yc, yc - 0.9);
    }
}
// Central's platforms: the island's canopy (OpenStreetMap's roof, way 1461906167: 134 m), its stair enclosures (from the
// house, and at the north end down to the auxiliary exit), the North Shore's side platform west of the southbound track, boards
void central_platform(const Ctx& c) {
    canopy31(c, c.s - 121, c.s + 12.5);
    stair_house(c, c.s - 61.5, 6.0, -1);
    stair_house(c, c.s + 6.5, 5.5, 1);
    nsl_platform(c, c.s - 112, c.s - 14, c.s - 100, c.s - 22);
    for (int k = 0; k < 4; k++) { double s = c.s - 108 + k * 28; double a, b; tracks_at(*c.rd, s, a, b); double m = (a + b) / 2, w = m_min((a - b) / 2 - 1.0, 2.6);
        name_board(c, s, m + w - 0.35, PH + 3.05, "CENTRAL STREET"); name_board(c, s + 3, m - w + 0.35, PH + 3.05, "CENTRAL STREET"); }
}
// The auxiliary exit north of Central Street: a gated opening in the bridge's north abutment, the stairs behind it, and in
// front a row of small booths manned for the crowds of Dyche Stadium. ASSUMED: all of it but the booths' being there (the
// exit stood under the steel north of the street, which the model's bridge does not reach)
void central_exit(MeshBuilder& mb, const Ctx& c, double groundY) {
    const RouteData& rd = *c.rd;
    double sp = -1e9; for (int i = 0; i < rd.nspans; i++) if (rd.spans[i].kind == SPAN_BRIDGE && rd.spans[i].s1 > c.s - 40 && rd.spans[i].s1 < c.s + 5) sp = rd.spans[i].s1;
    if (sp < -1e8) return;
    Frame f = route_frame(rd, sp);
    C = V3{f.p.x, groundY, f.p.z} - c.anchor; A = normalize(V3{f.t.x, 0, f.t.z}); N = normalize(V3{f.r.x, 0, f.r.z});
    const double vm = route_left(rd, sp) / 2;
    // the opening: a dark passage with a wooden gate of bars across it, a lintel
    face(mb, P(-0.02, vm - 1.6, 0), P(-0.02, vm + 1.6, 0), P(-0.02, vm + 1.6, 2.6), P(-0.02, vm - 1.6, 2.6), rgb(0.08, 0.08, 0.07), A * -1.0);
    for (int k = 0; k <= 10; k++) { double v = vm - 1.6 + 3.2 * k / 10; box(mb, -0.12, -0.06, v - 0.03, v + 0.03, 0, 2.3, rgb(0.30, 0.36, 0.30), rgb(0.30, 0.36, 0.30)); }
    box(mb, -0.14, -0.04, vm - 1.65, vm + 1.65, 2.25, 2.35, rgb(0.30, 0.36, 0.30), rgb(0.30, 0.36, 0.30));
    box(mb, -0.2, 0.0, vm - 1.9, vm + 1.9, 2.6, 2.85, rgb(0.62, 0.61, 0.57), rgb(0.62, 0.61, 0.57));
    // the booths: small wooden houses with a window to the street, in a row before the gate
    for (int k = 0; k < 4; k++) {
        double v = vm - 3.75 + k * 2.5, u = -3.2;
        const Col wd = rgb(0.30, 0.36, 0.30), tr = rgb(0.80, 0.77, 0.66);
        box(mb, u - 0.6, u + 0.6, v - 0.6, v + 0.6, 0, 2.2, wd, wd);
        box(mb, u - 0.7, u + 0.7, v - 0.7, v + 0.7, 2.2, 2.35, tr, roofc(rgb(0.25, 0.25, 0.24)));
        if (NEAR) { face(mb, P(u - 0.61, v - 0.4, 1.0), P(u - 0.61, v + 0.4, 1.0), P(u - 0.61, v + 0.4, 1.8), P(u - 0.61, v - 0.4, 1.8), rgb(0.13, 0.15, 0.17, 0.5), A * -1.0);
                    box(mb, u - 0.75, u - 0.6, v - 0.45, v + 0.45, 0.95, 1.0, tr, tr); }
    }
}
}

// ======================================================================================================================
namespace {
// the end of the CTA's track: Linden's bumpers, or the line's end
static double track_end(const RouteData& rd) { const double e = line_cta_end(); return e > 0 ? m_min(e, route_length(rd)) : route_length(rd); }
// ---- Linden Avenue, Wilmette (1913, 1917; Arthur U. Gerber) ----
// "a small, box-shaped Bungaloid/Prairie School structure with stucco walls and exposed half-timbering and heavy angled
// brackets. The brackets featured globed light fixtures ... and support the projecting eaves ... tall, narrow windows in bands
// ... In 1917 ... the low-pitched "wings" were added to each side ... The "wings" originally had flat roofs"; "The rear of the
// station house emptied onto an island platform serving two tracks. The wood-deck platform featured a canopy with wooden
// center posts and angled brackets" (chicago-l.org; photographs of 1917, 1974, 1985, 1993, 2002). Its plan: OpenStreetMap way
// 182569314, the building as it stands (16.6 m long, 11.6 m across the wings). It stands at its own place, at Linden Avenue and
// 4th Street, its front to the corner (north-west) and its rear passage towards where the terminal's platform of 1950 was (not
// modelled: the model's track is today's, of 1993, laid some 70 m east of it, and runs on north as the North Shore's Shore Line).
const double LINDEN_REAR[2] = {-1503.49, -5982.75}, LINDEN_MID[2] = {-1509.43, -5988.69}, LINDEN_AXIS[2] = {-0.7074, -0.7068};      // (the outline's long axis, rear to front)
// The Ravenswood's two houses of the kind are drawn by it too: Kedzie (1907, Gerber; until 1974), "a much larger structure than its
// grade-level neighbors ... The bracketed hipped roof was similar to other bungaloid structures Gerber designed elsewhere on the "L",
// including ... Kimball, and at Linden in Wilmette" (photographs of 20 August 1970), and Kimball's (1907; until 1973), "massive,
// low-pitched, half-timbered gables", a wing on either street (photographs of about 1915 and 1971): plain blocks, without Linden's
// wings and passage, a hood over the door.
struct Bungalow {
    V3 rear, axis;                       // the middle of its back's foot in the mesh, and the way its front looks
    double hb = 3.9, wv = 1.9, uM0 = 3.5, uM1 = 16.6, uW0 = 7.4, uW1 = 13.2, hp = 2.3, HM = 3.7, HW = 3.0, HP = 2.9;      // (Linden's: see its plan below)
    bool plain = false, gable = false, chimney = true; const char* sign = "USE RAPID TRANSIT";
};
void bungalow(MeshBuilder& mb, MeshBuilder* in, MeshBuilder* lights, V3 lightOff, const Bungalow& B) {
    C = B.rear; A = B.axis; N = V3{-A.z, 0, A.x};
    const Col stucco = rgb(0.80, 0.70, 0.50), timber = rgb(0.30, 0.20, 0.13), roof = roofc(rgb(0.36, 0.22, 0.18)), base = rgb(0.58, 0.55, 0.50);
    // the plan (u from the rear passage's end): the passage to the platform 0..3.5 (4.6 wide), the main block 3.5..16.6 (7.8
    // wide), the wings either side of it 7.4..13.2 (1.9 wide each)
    const double hb = B.hb, wv = B.wv, uM0 = B.uM0, uM1 = B.uM1, uW0 = B.uW0, uW1 = B.uW1, hp = B.hp, HM = B.HM, HW = B.HW, HP = B.HP;
    // the base: a concrete water table all round
    box(mb, uM0 - 0.05, uM1 + 0.05, -hb - 0.05, hb + 0.05, -0.6, 0.3, base, base);
    if (!B.plain) {
        box(mb, uW0 - 0.05, uW1 + 0.05, -hb - wv - 0.05, hb + wv + 0.05, -0.6, 0.3, base, base);
        box(mb, 0, uM0, -hp - 0.05, hp + 0.05, -0.6, 0.3, base, base);
    }
    // walls with their openings, and the half-timber over them: a timber band at the window heads, posts at the corners
    struct WallSpec { double u0, v0, u1, v1, H; int kind; };      // kind 0 plain, 1 front (doors), 2 a wing's band of windows, 3 windows, 4 rear door
    const WallSpec four[] = {{uM1, hb, uM1, -hb, HM, 1}, {uM0, hb, uM1, hb, HM, 3}, {uM1, -hb, uM0, -hb, HM, 3}, {uM0, -hb, uM0, hb, HM, 4}};      // (a plain block's: front, sides, back)
    const WallSpec all[] = {
        {uM1, hb, uM1, -hb, HM, 1},                                         // the front (+u), the doors in it
        {uW1, hb, uM1, hb, HM, 3}, {uM1, -hb, uW1, -hb, HM, 3},              // the main block's sides in front of the wings
        {uW0, hb + wv, uW1, hb + wv, HW, 2}, {uW1, -hb - wv, uW0, -hb - wv, HW, 2},      // the wings' outer sides, their bands of windows
        {uW1, hb + wv, uW1, hb, HW, 0}, {uW1, -hb, uW1, -hb - wv, HW, 0},    // the wings' fronts
        {uW0, hb, uW0, hb + wv, HW, 0}, {uW0, -hb - wv, uW0, -hb, HW, 0},    // the wings' backs
        {uM0, hb, uW0, hb, HM, 3}, {uW0, -hb, uM0, -hb, HM, 3},              // the main block's sides behind the wings
        {uM0, -hb, uM0, -hp, HM, 0}, {uM0, hp, uM0, hb, HM, 0},              // the main block's back either side of the passage
        {0, hp, uM0, hp, HP, 0}, {uM0, -hp, 0, -hp, HP, 0}, {0, -hp, 0, hp, HP, 4},      // the passage's sides and its end on the platform
    };
    for (int i = 0; i < (B.plain ? 4 : (int)(sizeof(all) / sizeof(all[0]))); i++) {
        const WallSpec& s = B.plain ? four[i] : all[i];
        Wall W = wall_of(s.u0, s.v0, s.u1, s.v1);
        Hole hs[8]; int nh = 0;
        const double yH = B.plain ? m_min(s.H - 0.75, 2.95) : s.H - 0.75;                                    // the window heads, and the timber band over them
        if (s.kind == 1) {
            hs[nh++] = Hole{W.len / 2 - 0.95, W.len / 2 + 0.95, 0.3, 2.55};                                     // the double doors
            if (W.len > 6) { hs[nh++] = Hole{0.75, 1.95, 1.05, yH}; hs[nh++] = Hole{W.len - 1.95, W.len - 0.75, 1.05, yH}; }      // a window either side
        } else if (s.kind == 2) {
            for (int k = 0; k < 6; k++) { double a = 0.55 + k * (W.len - 1.1) / 6; hs[nh++] = Hole{a + 0.06, a + (W.len - 1.1) / 6 - 0.06, 0.95, yH}; }
        } else if (s.kind == 3 && W.len > 2.6) {
            int n = (int)(W.len / 1.5); for (int k = 0; k < n && nh < 8; k++) { double a = (W.len - n * 1.2) / 2 + k * 1.2; hs[nh++] = Hole{a + 0.15, a + 1.05, 1.0, yH}; }
        } else if (s.kind == 4) hs[nh++] = Hole{W.len / 2 - 0.9, W.len / 2 + 0.9, 0.3, 2.45};
        holed(mb, W, 0, W.len, 0.3, s.H, hs, nh, stucco);
        for (int k = 0; k < nh; k++) {
            const Hole& e = hs[k];
            reveals(mb, W, e, 0.16, scale(stucco, 0.9), timber);
            if (e.y0 < 0.5) {                                             // doors: a pair, each glazed above a panel; transom over them
                double mid = (e.a0 + e.a1) / 2;
                for (int d = 0; d < 2; d++) {
                    double b0 = d ? mid + 0.02 : e.a0, b1 = d ? e.a1 : mid - 0.02;
                    wq(mb, W, b0, e.y0, b1, e.y1, scale(DOORWOOD, 1.1), 0.12);
                    Hole g = {b0 + 0.12, b1 - 0.12, e.y0 + 1.0, e.y1 - 0.15};
                    glazing(mb, W, g, 1, 2, 0.04, timber, 0.1, in != nullptr && NEAR, 0.05);
                }
            } else glazing(mb, W, e, 1, e.y1 - e.y0 > 1.2 ? 3 : 2, 0.045, timber, 0.1, in != nullptr && NEAR && s.kind != 0, 0.08 + 0.1 * hash2(i, k));
        }
        // half-timbering: a band at the window heads, posts at the ends and between the windows of the main block
        wblock(mb, W, -0.02, W.len + 0.02, yH, yH + 0.22, -0.05, 0.0, timber);
        wblock(mb, W, -0.02, W.len + 0.02, s.H - 0.18, s.H, -0.05, 0.0, timber);
        if (NEAR) {
            wblock(mb, W, 0.0, 0.18, 0.3, s.H, -0.05, 0.0, timber); wblock(mb, W, W.len - 0.18, W.len, 0.3, s.H, -0.05, 0.0, timber);
            if (s.H > 3.5) for (double a = 0.9; a < W.len - 0.6; a += 1.6) wblock(mb, W, a - 0.07, a + 0.07, yH + 0.22, s.H - 0.18, -0.05, 0.0, timber);
        }
    }
    // the main roof: hipped, low, its eaves 1.3 m out on heavy angled brackets, over the main block and the passage
    {
        const double ov = 1.3, ye = HM - 0.05, pitch = 0.42, u0 = uM0 - ov, u1 = uM1 + ov, v0 = -hb - ov, v1 = hb + ov, hv = (v1 - v0) / 2, yr = ye + hv * pitch;
        const double q0 = B.gable ? u0 : u0 + hv, q1 = B.gable ? u1 : u1 - hv;
        face(mb, P(u0, v1, ye), P(u1, v1, ye), P(q1, 0, yr), P(q0, 0, yr), roof, N + UP);
        face(mb, P(u0, v0, ye), P(u1, v0, ye), P(q1, 0, yr), P(q0, 0, yr), scale(roof, 0.9), N * -1.0 + UP);
        if (B.gable) {                                                    // its two ends: the wall carried up in stucco between timbers, the edge boards, the boarding under the slopes
            const double yc = ye + ov * pitch - 0.12, ya = yr - 0.12;      // (the boarding's height over the side walls, and at the ridge)
            for (int sd = -1; sd <= 1; sd += 2) face(mb, P(uM0, sd * hb, HM), P(uM1, sd * hb, HM), P(uM1, sd * hb, yc), P(uM0, sd * hb, yc), stucco, N * (double)sd);
            for (int e = 0; e < 2; e++) {
                const double uw = e ? uM1 : uM0, ue = e ? u1 : u0, o = e ? 0.05 : -0.05; const V3 d = A * (e ? 1.0 : -1.0);
                face(mb, P(uw, -hb, HM), P(uw, hb, HM), P(uw, hb, yc), P(uw, -hb, yc), stucco, d); tri(mb, P(uw, -hb, yc), P(uw, hb, yc), P(uw, 0, ya), stucco, d);
                if (NEAR) for (double v = -hb + 1.0; v < hb - 0.6; v += 1.0) { const double yt = ya - m_abs(v) * pitch - 0.02; face(mb, P(uw + o, v - 0.07, HM), P(uw + o, v + 0.07, HM), P(uw + o, v + 0.07, yt), P(uw + o, v - 0.07, yt), timber, d); }
                for (int sd = -1; sd <= 1; sd += 2) face(mb, P(ue, sd * hv, ye - 0.28), P(ue, 0, yr - 0.28), P(ue, 0, yr), P(ue, sd * hv, ye), timber, d);
            }
            for (int sd = -1; sd <= 1; sd += 2) face(mb, P(u0, sd * hv, ye - 0.12), P(u1, sd * hv, ye - 0.12), P(u1, 0, yr - 0.12), P(u0, 0, yr - 0.12), scale(timber, 1.3), UP * -1.0);
        } else {
        tri(mb, P(u1, v0, ye), P(u1, v1, ye), P(q1, 0, yr), scale(roof, 0.95), A + UP);
        tri(mb, P(u0, v0, ye), P(u0, v1, ye), P(q0, 0, yr), scale(roof, 0.85), A * -1.0 + UP);
        }
        const double ft = 0.25;                                           // the fascia and the soffit
        face(mb, P(u0, v1, ye - ft), P(u1, v1, ye - ft), P(u1, v1, ye), P(u0, v1, ye), timber, N);
        face(mb, P(u0, v0, ye - ft), P(u1, v0, ye - ft), P(u1, v0, ye), P(u0, v0, ye), timber, N * -1.0);
        if (!B.gable) {
        face(mb, P(u1, v0, ye - ft), P(u1, v1, ye - ft), P(u1, v1, ye), P(u1, v0, ye), timber, A);
        face(mb, P(u0, v0, ye - ft), P(u0, v1, ye - ft), P(u0, v1, ye), P(u0, v0, ye), timber, A * -1.0);
        face(mb, P(u0, v0, ye - ft), P(u1, v0, ye - ft), P(u1, v1, ye - ft), P(u0, v1, ye - ft), scale(timber, 1.3), UP * -1.0);
        }
        // the brackets: heavy timbers angled up from the walls to the eaves, a globe hung under each at the corners and the door
        auto bracket = [&](double u, double v, V3 out, bool globe) {
            V3 w0 = P(u, v, HM - 1.35), w1 = P(u, v, ye - ft), e = w1 + out * (ov - 0.15);
            V3 side = normalize(cross(out, UP)) * 0.09;
            face(mb, w0 - side, e - side, e + side, w0 + side, timber, out * -1.0 + UP * -1.0);
            tri(mb, w0 - side, w1 - side, e - side, timber, side * -1.0); tri(mb, w0 + side, w1 + side, e + side, timber, side);
            if (globe) {
                V3 g = w0 + (e - w0) * 0.55 - UP * 0.42;
                if (NEAR) { strut(mb, g + UP * 0.12, g + UP * 0.42, 0.03, IRON); ball(mb, g, 0.16, rgb(0.95, 0.93, 0.84, 0.0)); }
                else face(mb, g - side * 1.8 - UP * 0.16, g + side * 1.8 - UP * 0.16, g + side * 1.8 + UP * 0.16, g - side * 1.8 + UP * 0.16, rgb(0.95, 0.93, 0.84, 0.0), out);
                if (lights) lamp_halo(*lights, g + lightOff, 1.2, 0.5);
            }
        };
        bracket(uM1, -hb + 0.3, A, true); bracket(uM1, hb - 0.3, A, true);
        bracket(uM1, -1.35, A, true); bracket(uM1, 1.35, A, true);
        if (NEAR) for (double u = uM0 + 0.8; u < uM1 - 0.5; u += 2.6) { if (!B.plain && u > uW0 - 0.3 && u < uW1 + 0.3) continue; bracket(u, hb, N, false); bracket(u, -hb, N * -1.0, false); }
        bracket(uM0, -hb + 0.3, A * -1.0, false); bracket(uM0, hb - 0.3, A * -1.0, false);
        // the chimney
        if (B.chimney) box(mb, (q0 + q1) / 2 - 0.4, (q0 + q1) / 2 + 0.4, -0.35, 0.35, yr - 0.6, yr + 0.9, rgb(0.50, 0.30, 0.22), rgb(0.40, 0.38, 0.36));
    }
    // the wings' flat roofs (1917; ASSUMED still flat in 1950), with a timber fascia
    for (int sd = -1; sd <= 1 && !B.plain; sd += 2) {
        double va = sd > 0 ? hb : -hb - wv - 0.4, vb = sd > 0 ? hb + wv + 0.4 : -hb;
        box(mb, uW0 - 0.4, uW1 + 0.4, va, vb, HW, HW + 0.22, timber, roofc(rgb(0.30, 0.28, 0.26)));
    }
    // the passage's roof: the platform's canopy runs on over it (linden_platform); a low flat roof here
    if (!B.plain) box(mb, -0.3, uM0, -hp - 0.3, hp + 0.3, HP, HP + 0.18, timber, roofc(rgb(0.30, 0.28, 0.26)));
    // the sign over the doors (USE RAPID TRANSIT, 1985 and 1993; ASSUMED there in 1950, without its later second line)
    if (B.plain) {                                                        // the hood over the door, and the station's name over it
        Wall W = wall_of(uM1, hb, uM1, -hb); const double m = W.len / 2, y0 = 2.62, y1 = 3.1, o = 1.25;
        face(mb, W.W(m - 1.4, y1, 0), W.W(m + 1.4, y1, 0), W.W(m + 1.4, y0, -o), W.W(m - 1.4, y0, -o), roof, W.n + UP); face(mb, W.W(m - 1.4, y1 - 0.1, 0), W.W(m + 1.4, y1 - 0.1, 0), W.W(m + 1.4, y0 - 0.1, -o), W.W(m - 1.4, y0 - 0.1, -o), timber, UP * -1.0);
        face(mb, W.W(m - 1.4, y0 - 0.1, -o), W.W(m + 1.4, y0 - 0.1, -o), W.W(m + 1.4, y0, -o), W.W(m - 1.4, y0, -o), timber, W.n);
        if (B.sign) { const double w2 = text_width(B.sign, 0.3, 1.6) / 2 + 0.2; wblock(mb, W, m - w2, m + w2, 3.2, 3.62, -0.09, 0.0, rgb(0.12, 0.20, 0.35)); if (NEAR) text(mb, W.W(m, 3.41, -0.1), W.h, UP, B.sign, 0.3, 0.05, 1.6, BOARD_FG); }
    } else if (NEAR) {
        Wall W = wall_of(uM1, hb, uM1, -hb);
        wblock(mb, W, W.len / 2 - 1.6, W.len / 2 + 1.6, 2.62, 3.02, -0.09, -0.03, rgb(0.12, 0.20, 0.35));
        text(mb, W.W(W.len / 2, 2.82, -0.1), W.h, UP, B.sign, 0.2, 0.035, 1.6, BOARD_FG);
    }
    if (!in || !NEAR) return;
    // ---- inside: one waiting room under the main roof, the agent's booth by the passage, benches, the potbelly stove ("a
    // potbelly stove for heating into the 1960s"), a newsstand. ASSUMED: the plan and the fittings
    MeshBuilder& I = *in;
    const double fl = 0.32, yc = HM - 0.3;
    face(I, P(uM0 + 0.2, -hb + 0.2, fl), P(uM1 - 0.2, -hb + 0.2, fl), P(uM1 - 0.2, hb - 0.2, fl), P(uM0 + 0.2, hb - 0.2, fl), rgb(0.52, 0.40, 0.28), UP);
    if (!B.plain) {
    face(I, P(uW0, -hb - wv + 0.2, fl), P(uW1, -hb - wv + 0.2, fl), P(uW1, -hb, fl), P(uW0, -hb, fl), rgb(0.52, 0.40, 0.28), UP);
    face(I, P(uW0, hb, fl), P(uW1, hb, fl), P(uW1, hb + wv - 0.2, fl), P(uW0, hb + wv - 0.2, fl), rgb(0.52, 0.40, 0.28), UP);
    }
    face(I, P(uM0 + 0.2, -hb - wv, yc), P(uM1 - 0.2, -hb - wv, yc), P(uM1 - 0.2, hb + wv, yc), P(uM0 + 0.2, hb + wv, yc), rgb(0.84, 0.80, 0.66), UP * -1.0);
    face(I, P(uM0 + 0.22, -hb, fl), P(uM0 + 0.22, hb, fl), P(uM0 + 0.22, hb, yc), P(uM0 + 0.22, -hb, yc), rgb(0.72, 0.62, 0.46), A);
    box(I, uM0 + 0.3, uM0 + 1.8, -hb + 0.4, -hb + 2.2, fl, fl + 2.3, OAK, OAK);                         // the agent's booth
    for (int sd = -1; sd <= 1; sd += 2) {                                               // benches round the wings
        double v = sd * (hb + wv - 0.45);
        box(I, uW0 + 0.3, uW1 - 0.3, v - 0.25, v + 0.25, fl + 0.42, fl + 0.47, OAK, OAK);
        box(I, uW0 + 0.3, uW1 - 0.3, v + sd * 0.2, v + sd * 0.27, fl + 0.47, fl + 0.95, OAK_DK, OAK_DK);
    }
    {   // the stove and its pipe
        const double su = (uM0 + uM1) / 2 - 1.0, sv = -1.5;
        prism(I, su, sv, 0.3, 0.3, 8, fl + 0.12, fl + 1.0, rgb(0.14, 0.14, 0.14));
        box(I, su - 0.06, su + 0.06, sv - 0.06, sv + 0.06, fl + 1.0, yc, rgb(0.12, 0.12, 0.12), rgb(0.12, 0.12, 0.12));
    }
    pendant(I, (uM0 + uM1) / 2, 0, yc, yc - 0.9); pendant(I, uM1 - 2.5, 0, yc, yc - 0.9);
}
// the bumping post at the end of each track of a terminal: as at every stub track's end (world.h)
void bumpers(const Ctx& c) {
    const RouteData& rd = *c.rd; const double e = route_length(rd) - 0.4;
    double a, b; tracks_at(rd, e - 2, a, b); const Frame f = route_frame(rd, e); const V3 in = normalize(V3{-f.t.x, 0, -f.t.z});
    for (int k = 0; k < 2; k++) world_bumping_post(*c.mb, at_track(c, e, k ? b : a, 0), in, !NEAR);
}
// Linden's platform: the island's canopy on wooden centre posts with angled brackets, a low roof (the photographs of 1974),
// from the house south over most of its length. ASSUMED: its length (60 m), its colours (cream posts, a dark roof)
// (h0, h1: a house that stands under it, Rockwell's and Francisco's: no post there)
void linden_canopy(const Ctx& c, double s0, double s1, double h0 = 0, double h1 = 0) {
    MeshBuilder& mb = *c.mb;
    const Col post = rgb(0.80, 0.77, 0.66), top = roofc(rgb(0.26, 0.26, 0.25)), under = rgb(0.74, 0.71, 0.62);
    auto half = [&](double s, double& m, double& w) { double a, b; tracks_at(*c.rd, s, a, b); m = (a + b) / 2; w = m_min((a - b) / 2 - 0.9, 2.8); };
    const double yR = PH + 3.05;
    for (double s = s0; s < s1 - 0.05; s += 4) {
        double sb = m_min(s + 4, s1), ma, wa, mbb, wb; half(s, ma, wa); half(sb, mbb, wb);
        V3 l0 = at_track(c, s, ma - wa, yR - 0.1), r0 = at_track(c, s, ma + wa, yR - 0.1), m0 = at_track(c, s, ma, yR + 0.15);
        V3 l1 = at_track(c, sb, mbb - wb, yR - 0.1), r1 = at_track(c, sb, mbb + wb, yR - 0.1), m1 = at_track(c, sb, mbb, yR + 0.15);
        face(mb, l0, m0, m1, l1, top, UP); face(mb, m0, r0, r1, m1, top, UP);
        face(mb, l0 - UP * 0.1, m0 - UP * 0.1, m1 - UP * 0.1, l1 - UP * 0.1, under, UP * -1.0); face(mb, m0 - UP * 0.1, r0 - UP * 0.1, r1 - UP * 0.1, m1 - UP * 0.1, under, UP * -1.0);
        face(mb, l0 - UP * 0.3, l1 - UP * 0.3, l1, l0, post, l0 - m0); face(mb, r0 - UP * 0.3, r1 - UP * 0.3, r1, r0, post, r0 - m0);
    }
    for (double s = s0 + 1.5; s < s1 - 1; s += 5.5) {
        if (s > h0 - 0.3 && s < h1 + 0.3) continue;
        double m, w; half(s, m, w);
        Frame f = route_frame(*c.rd, s); V3 fr = normalize(V3{f.r.x, 0, f.r.z}), ft = normalize(V3{f.t.x, 0, f.t.z});
        V3 b = at_track(c, s, m, PH);
        face(mb, b - fr * 0.1 - ft * 0.1, b + fr * 0.1 - ft * 0.1, b + fr * 0.1 - ft * 0.1 + UP * 3.0, b - fr * 0.1 - ft * 0.1 + UP * 3.0, post, ft * -1.0);
        face(mb, b - fr * 0.1 + ft * 0.1, b + fr * 0.1 + ft * 0.1, b + fr * 0.1 + ft * 0.1 + UP * 3.0, b - fr * 0.1 + ft * 0.1 + UP * 3.0, post, ft);
        face(mb, b - fr * 0.1 - ft * 0.1, b - fr * 0.1 + ft * 0.1, b - fr * 0.1 + ft * 0.1 + UP * 3.0, b - fr * 0.1 - ft * 0.1 + UP * 3.0, scale(post, 0.85), fr * -1.0);
        face(mb, b + fr * 0.1 - ft * 0.1, b + fr * 0.1 + ft * 0.1, b + fr * 0.1 + ft * 0.1 + UP * 3.0, b + fr * 0.1 - ft * 0.1 + UP * 3.0, scale(post, 0.85), fr);
        // the cross beam over the post and its two angled braces
        beam(mb, b - fr * (w - 0.2) + UP * 2.85, b + fr * (w - 0.2) + UP * 2.85, 0.14, 0.22, post);
        for (int sd = -1; sd <= 1; sd += 2) beam(mb, b + UP * 1.9, b + fr * (sd * 1.35) + UP * 2.78, 0.12, 0.14, post);
    }
}
}

// ======================================================================================================================
namespace {
// ---- Main, Dempster and Davis Streets (1909-10) ----
// "a ground level station house constructed of dark brick. Several elements, such as the style of the brickwork, quoins on the
// corners, hipped roof, formal five bay symmetry, 6/1 double-hung multipaned windows, and multipaned transoms over the doors,
// suggest a Georgian Revival style influence ... The rear of the station house opens onto a small open area which leads to a
// concrete tunnel beneath the tracks, through the embankment. Stairs to the each of the side platforms are on either side of
// the embankment." Davis's "closely resembled the stations at Main and Dempster, but with a flat roof and slightly recessed into
// the embankment" (chicago-l.org; Main and Dempster as they stand, Davis in 1957). Main's and Dempster's places: OpenStreetMap
// ways 156572215 and 199233854 (the houses stand); Davis's (pulled down in 1978) is ESTIMATED where today's stairs come down.
struct Brick { double u0, u1, v0, v1; bool flat; double small = 0; };          // from the station's place along the line; lat (the front at v1, on the street)
// small: the Ravenswood's house of 1907, that high to the top of its parapet (Southport to Damen; Paulina's in a photograph of the
// 1940s or 50s): "approximately 25 feet by 25 feet ... dark red brick ... largely unadorned, except for simple ornamentation around
// the cornice, belt rail, and in the hood over the front entrance, all of which were executed in the same brick" (chicago-l.org): a
// double door between two windows, blocks under the cornice, gooseneck lamps over it, a poster at either corner; no quoins, no name
const Brick MAIN_H = {-22.1, -12.1, 12.7, 19.2, false}, DEMPSTER_H = {-65.6, -55.6, 9.2, 15.5, false}, DAVIS_H = {-36.0, -26.0, 4.0, 11.0, true};
void brick1910(MeshBuilder& mb, MeshBuilder* in, MeshBuilder* lights, V3 lightOff, const Brick& B, const char* name) {
    const bool sm = B.small > 0; const double pp = sm ? 0.30 : 0.6;                               // (pp: how far the wall goes on over the cornice)
    const Col brick = rgb(0.30, 0.18, 0.16), quoin = rgb(0.34, 0.21, 0.18), stone = sm ? rgb(0.35, 0.22, 0.19) : rgb(0.66, 0.63, 0.57), trim = sm ? rgb(0.26, 0.24, 0.20) : rgb(0.86, 0.85, 0.80),
              roof = roofc(rgb(0.40, 0.24, 0.20)), fascia = rgb(0.80, 0.79, 0.74);
    const double L = B.u1 - B.u0, D = B.v1 - B.v0, H = sm ? B.small - pp - 0.12 : B.flat ? 4.0 : 3.6, base = sm ? 0.12 : 0.45;
    // the walls: the front (on the street, +v), the two ends, the back against the open area (or the embankment)
    Wall front = wall_of(B.u0, B.v1, B.u1, B.v1), south = wall_of(B.u0, B.v0, B.u0, B.v1), north = wall_of(B.u1, B.v1, B.u1, B.v0), back = wall_of(B.u1, B.v0, B.u0, B.v0);
    (void)L;
    // the front's five bays: door, window, double door, window, door (doors with multipaned transoms)
    Hole fh[5]; const double bw = front.len / 5;
    for (int k = 0; k < 5; k++) {
        double am = bw * (k + 0.5);
        if (k == 0 || k == 4) fh[k] = Hole{am - 0.5, am + 0.5, base, 2.75};
        else if (k == 2) fh[k] = Hole{am - 0.8, am + 0.8, base, 2.8};
        else fh[k] = Hole{am - 0.55, am + 0.55, 1.05, 2.75};
    }
    Hole sh[2] = {{D / 2 - 0.55, D / 2 + 0.55, 1.05, 2.75}, {0, 0, 0, 0}};
    Hole bh[1] = {{L / 2 - 0.8, L / 2 + 0.8, base, 2.8}};
    if (sm) {                                                                                     // (three bays: a window, the double door, a window)
        const double fl2 = front.len / 2;
        fh[0] = Hole{fl2 - 2.6, fl2 - 1.4, 1.1, 2.35}; fh[1] = Hole{fl2 - 0.8, fl2 + 0.8, base, 2.45}; fh[2] = Hole{fl2 + 1.4, fl2 + 2.6, 1.1, 2.35};
        sh[0].y0 = 1.1; sh[0].y1 = 2.35; bh[0].y1 = 2.45;
    }
    const Wall* ws[4] = {&front, &south, &north, &back}; const Hole* hs[4] = {fh, sh, sh, bh}; const int nh[4] = {sm ? 3 : 5, 1, 1, 1};
    for (int i = 0; i < 4; i++) {
        const Wall& W = *ws[i];
        if (i == 3 && B.flat && !sm) { holed(mb, W, 0, W.len, -0.6, H, nullptr, 0, brick); continue; }    // (Davis: its back in the embankment)
        holed(mb, W, 0, W.len, base, H, hs[i], nh[i], brick);
        wblock(mb, W, -0.03, W.len + 0.03, -0.6, base, -0.05, 0.0, stone);                       // the water table
        for (int k = 0; k < nh[i]; k++) {
            const Hole& e = hs[i][k];
            reveals(mb, W, e, 0.22, scale(brick, 0.85), stone);
            if (e.y0 < 0.6) {                                                    // a door: panelled below, glazed above, a transom over it
                const double yt = e.y1 - 0.45;
                wq(mb, W, e.a0, e.y0, e.a1, yt, DOORWOOD, 0.12);
                if (NEAR) {
                    int leaves = e.a1 - e.a0 > 1.2 ? 2 : 1; double lw = (e.a1 - e.a0) / leaves;
                    for (int q = 0; q < leaves; q++) { Hole g = {e.a0 + q * lw + 0.12, e.a0 + (q + 1) * lw - 0.12, e.y0 + 1.0, yt - 0.12}; glazing(mb, W, g, 1, 2, 0.04, trim, 0.1, in != nullptr, 0.05); }
                    wq(mb, W, e.a0, yt - 0.03, e.a1, yt + 0.03, trim, 0.1);
                }
                Hole tr = {e.a0 + 0.04, e.a1 - 0.04, yt + 0.03, e.y1 - 0.04};
                glazing(mb, W, tr, 4, 2, 0.035, trim, 0.12, false, 0.08);
            } else {                                                              // a 6/1 double-hung window: six lights over one
                Hole up = {e.a0, e.a1, (e.y0 + e.y1) / 2 + 0.1, e.y1}, lo = {e.a0, e.a1, e.y0, (e.y0 + e.y1) / 2 + 0.1};
                glazing(mb, W, up, 3, 2, 0.04, trim, 0.14, false, 0.15 + 0.1 * k);
                glazing(mb, W, lo, 1, 1, 0.04, trim, 0.14, false, 0.15 + 0.1 * k);
                if (NEAR) wblock(mb, W, e.a0 - 0.1, e.a1 + 0.1, e.y0 - 0.1, e.y0, -0.06, 0.05, stone);       // the sill
            }
        }
        if (sm) {                                                                                  // (the belt course under its windows, up to a door)
            const Hole* d = i == 0 ? &fh[1] : i == 3 ? &bh[0] : nullptr;
            wblock(mb, W, -0.02, d ? d->a0 : W.len + 0.02, 0.96, 1.08, -0.04, 0.0, stone, false); if (d) wblock(mb, W, d->a1, W.len + 0.02, 0.96, 1.08, -0.04, 0.0, stone, false);
        }
        if (NEAR && !sm) for (int e = 0; e < 2; e++) for (double y = base; y < H - 0.2; y += 0.55) {      // the quoins, long and short in turn
            bool lng = ((int)((y - base) / 0.55)) % 2 == 0; double a = e ? W.len : 0, w = lng ? 0.55 : 0.32;
            wblock(mb, W, e ? a - w : a, e ? a : a + w, y + 0.02, y + 0.5, -0.03, 0.0, quoin);
        }
    }
    if (B.flat) {        // Davis: a flat roof behind a parapet, a stone cornice; gooseneck lamps over the front
        wblock(mb, front, -0.2, front.len + 0.2, H - 0.35, H - 0.1, -0.3, 0.0, stone);
        wblock(mb, front, -0.1, front.len + 0.1, H - 0.1, H + pp, -0.04, 0.3, brick);
        wblock(mb, front, -0.14, front.len + 0.14, H + pp, H + pp + 0.12, -0.08, 0.34, stone);
        const Wall* ends[2] = {&south, &north};
        for (const Wall* W : ends) { wblock(mb, *W, -0.1, W->len + 0.1, H - 0.35, H - 0.1, -0.3, 0.0, stone); wblock(mb, *W, 0, W->len, H - 0.1, H + pp, -0.04, 0.3, brick); }
        face(mb, P(B.u0, B.v0, H + pp / 2), P(B.u1, B.v0, H + pp / 2), P(B.u1, B.v1, H + pp / 2), P(B.u0, B.v1, H + pp / 2), roofc(TAR), UP);
        if (sm) {                                                                                  // the hood over the door on its two blocks, the blocks under the cornice, the posters
            const double fm = front.len / 2;
            wblock(mb, front, fm - 1.45, fm + 1.45, 2.56, 2.74, -0.22, 0.0, stone);
            for (int e = -1; e <= 1; e += 2) wblock(mb, front, fm + e * 1.18 - 0.14, fm + e * 1.18 + 0.14, 2.3, 2.56, -0.14, 0.0, stone);
            if (NEAR) {
                for (double a = 0.3; a < front.len - 0.2; a += 0.7) wblock(mb, front, a - 0.09, a + 0.09, H - 0.47, H - 0.35, -0.16, 0.0, stone);
                for (int e = 0; e < 2; e++) { const double a = e ? front.len - 0.62 : 0.62; wblock(mb, front, a - 0.4, a + 0.4, 1.12, 2.24, -0.03, 0.0, rgb(0.30, 0.30, 0.28)); wq(mb, front, a - 0.35, 1.17, a + 0.35, 2.19, e ? rgb(0.80, 0.76, 0.62) : rgb(0.84, 0.84, 0.80), -0.035); }
            }
        }
        for (int k = 0; k < (sm ? 3 : 4); k++) {
            double a = sm ? front.len * (0.04 + 0.46 * k) : front.len * (0.12 + 0.253 * k); V3 b0 = front.W(a, H + pp + 0.12, 0.1), tip = front.W(a, H + (sm ? 0.5 : 1.2), -0.75);
            if (NEAR) { strut(mb, b0, b0 + UP * 0.6, 0.05, IRON); strut(mb, b0 + UP * 0.6, tip, 0.05, IRON); }
            V3 sh2 = tip - UP * 0.12;
            face(mb, sh2 + front.h * -0.22 + front.n * -0.22, sh2 + front.h * 0.22 + front.n * -0.22, sh2 + front.h * 0.22 + front.n * 0.22, sh2 + front.h * -0.22 + front.n * 0.22, rgb(0.18, 0.24, 0.20), UP);
            face(mb, sh2 + front.h * -0.1 + front.n * -0.1 - UP * 0.01, sh2 + front.h * 0.1 + front.n * -0.1 - UP * 0.01, sh2 + front.h * 0.1 + front.n * 0.1 - UP * 0.01, sh2 + front.h * -0.1 + front.n * 0.1 - UP * 0.01, rgb(0.98, 0.92, 0.75, 0.0), UP * -1.0);
            if (lights) lamp_halo(*lights, sh2 - UP * 0.1 + lightOff, 1.2, 0.5, HALO_SHADE);      // (under its shade)
        }
    } else {             // Main and Dempster: a hipped roof on deep eaves with a painted fascia
        const double ov = 0.85, ye = H + 0.05, pitch = 0.5, u0 = B.u0 - ov, u1 = B.u1 + ov, v0 = B.v0 - ov, v1 = B.v1 + ov, hv = (v1 - v0) / 2, vm = (v0 + v1) / 2, yr = ye + hv * pitch;
        const double q0 = m_min(u0 + hv, (u0 + u1) / 2), q1 = m_max(u1 - hv, (u0 + u1) / 2);
        face(mb, P(u0, v1, ye), P(u1, v1, ye), P(q1, vm, yr), P(q0, vm, yr), roof, N + UP);
        face(mb, P(u0, v0, ye), P(u1, v0, ye), P(q1, vm, yr), P(q0, vm, yr), scale(roof, 0.9), N * -1.0 + UP);
        tri(mb, P(u1, v0, ye), P(u1, v1, ye), P(q1, vm, yr), scale(roof, 0.95), A + UP);
        tri(mb, P(u0, v0, ye), P(u0, v1, ye), P(q0, vm, yr), scale(roof, 0.85), A * -1.0 + UP);
        const double ft = 0.28;
        face(mb, P(u0, v1, ye - ft), P(u1, v1, ye - ft), P(u1, v1, ye), P(u0, v1, ye), fascia, N);
        face(mb, P(u0, v0, ye - ft), P(u1, v0, ye - ft), P(u1, v0, ye), P(u0, v0, ye), fascia, N * -1.0);
        face(mb, P(u1, v0, ye - ft), P(u1, v1, ye - ft), P(u1, v1, ye), P(u1, v0, ye), fascia, A);
        face(mb, P(u0, v0, ye - ft), P(u0, v1, ye - ft), P(u0, v1, ye), P(u0, v0, ye), fascia, A * -1.0);
        face(mb, P(u0, v0, ye - ft), P(u1, v0, ye - ft), P(u1, v1, ye - ft), P(u0, v1, ye - ft), scale(fascia, 0.8), UP * -1.0);
        for (int k = 0; k < 2; k++) {                                                // two lamps under the eave over the front doors
            double a = k ? front.len - bw / 2 : bw / 2; V3 g = front.W(a, H - 0.2, -0.45);
            face(mb, g - front.h * 0.15 - UP * 0.1, g + front.h * 0.15 - UP * 0.1, g + front.h * 0.15 + UP * 0.1, g - front.h * 0.15 + UP * 0.1, rgb(0.95, 0.92, 0.80, 0.0), front.n);
            if (lights) lamp_halo(*lights, g + lightOff, 1.1, 0.45, HALO_BEAM, front.n);      // (a lit face on the wall: out from it)
        }
    }
    // the name over the middle door
    if (NEAR && name) { wblock(mb, front, front.len / 2 - 1.2, front.len / 2 + 1.2, 2.92, 3.22, -0.06, 0.0, BOARD_BG); text(mb, front.W(front.len / 2, 3.07, -0.065), front.h, UP, name, 0.18, 0.032, 1.6, BOARD_FG); }
    if (!in || !NEAR) return;
    // inside: walls of glazed white tile, the ornamental wooden ticket agent's booth in the middle, corridors at the ends (ASSUMED
    // as a plain room with the booth and a railing either side)
    MeshBuilder& I = *in;
    const double fl = base + 0.01, yc = H - 0.3;
    face(I, P(B.u0 + 0.25, B.v0 + 0.25, fl), P(B.u1 - 0.25, B.v0 + 0.25, fl), P(B.u1 - 0.25, B.v1 - 0.25, fl), P(B.u0 + 0.25, B.v1 - 0.25, fl), TERRAZZO, UP);
    face(I, P(B.u0 + 0.25, B.v0 + 0.25, yc), P(B.u1 - 0.25, B.v0 + 0.25, yc), P(B.u1 - 0.25, B.v1 - 0.25, yc), P(B.u0 + 0.25, B.v1 - 0.25, yc), PLASTER, UP * -1.0);
    Wall iw[3] = {wall_of(B.u0 + 0.25, B.v0 + 0.25, B.u1 - 0.25, B.v0 + 0.25), wall_of(B.u0 + 0.25, B.v1 - 0.25, B.u0 + 0.25, B.v0 + 0.25), wall_of(B.u1 - 0.25, B.v0 + 0.25, B.u1 - 0.25, B.v1 - 0.25)};
    for (Wall& W : iw) { wq(I, W, 0, fl, W.len, yc, rgb(0.88, 0.88, 0.84)); wq(I, W, 0, fl, W.len, fl + 0.25, rgb(0.36, 0.30, 0.25), -0.01); }
    const double um = (B.u0 + B.u1) / 2, vm = (B.v0 + B.v1) / 2;
    box(I, um - 0.8, um + 0.8, vm - 0.7, vm + 0.7, fl, fl + 1.1, OAK, OAK);
    for (int k = 0; k < 4; k++) { double cu = k & 1 ? um + 0.75 : um - 0.75, cv = k & 2 ? vm + 0.65 : vm - 0.65; box(I, cu - 0.05, cu + 0.05, cv - 0.05, cv + 0.05, fl + 1.1, fl + 2.2, OAK_DK, OAK_DK); }
    box(I, um - 0.85, um + 0.85, vm - 0.75, vm + 0.75, fl + 2.2, fl + 2.36, OAK_DK, OAK_DK);
    for (int e = 0; e < 2; e++) railing(I, e ? um + 0.8 : B.u0 + 1.4, vm, e ? B.u1 - 1.4 : um - 0.8, vm, fl, BRASS);
    pendant(I, um, vm + 1.6, yc, yc - 0.8);
}
// A steel stair up the outside of the embankment's wall to a side platform: from the ground at s0 to the platform's level at
// s1, between lat v0 and v1 (in the line's frame), with stringers, treads, a railing either side. ASSUMED: their places and form
// (Davis, 1957: open steel stairs along the wall)
void side_stair(const Ctx& c, double s0, double s1, double v0, double v1) {
    MeshBuilder& mb = *c.mb; const RouteData& rd = *c.rd;
    const Col steel = STEEL31, tread = rgb(0.40, 0.38, 0.34);
    Frame f0 = route_frame(rd, s0), f1 = route_frame(rd, s1);
    V3 g = f0.p + f0.r * ((v0 + v1) / 2); double y0 = world_ground(*c.w->route, g.x, g.z), y1 = f1.p.y + PH;
    const int n = m_max(2.0, m_floor((y1 - y0) / 0.19 + 0.5));
    for (int k = 0; k < n; k++) {
        double t0 = (double)k / n, t1 = (double)(k + 1) / n, s = s0 + (s1 - s0) * t0, sb = s0 + (s1 - s0) * t1;
        double y = y0 + (y1 - y0) * t1;
        V3 a0 = at_track(c, s, v0, 0), a1 = at_track(c, s, v1, 0), b0 = at_track(c, sb, v0, 0), b1 = at_track(c, sb, v1, 0);
        a0.y = a1.y = b0.y = b1.y = y - c.anchor.y;
        face(mb, a0, a1, b1, b0, tread, UP);
        V3 r0 = a0, r1 = a1; r0.y = r1.y = y - (y1 - y0) / n - c.anchor.y;
        face(mb, r0, r1, a1, a0, scale(tread, 0.8), at_track(c, s0, 0, 0) - at_track(c, s1, 0, 0));
    }
    for (int e = 0; e < 2; e++) {                                                  // stringers and railings
        double v = e ? v1 : v0;
        V3 p0 = at_track(c, s0, v, 0), p1 = at_track(c, s1, v, 0); p0.y = y0 - c.anchor.y; p1.y = y1 - c.anchor.y;
        beam(mb, p0 - UP * 0.15, p1 - UP * 0.15, 0.06, 0.3, steel);
        if (!NEAR) continue;
        strut(mb, p0 + UP * 0.95, p1 + UP * 0.95, 0.05, steel);
        for (int k = 0; k <= 6; k++) { V3 q = p0 + (p1 - p0) * (k / 6.0); strut(mb, q, q + UP * 0.97, 0.04, steel); }
    }
    for (int e = 0; e < 2; e++) {                                                  // posts under its upper end
        double s = s0 + (s1 - s0) * (0.45 + 0.5 * e); Frame f = route_frame(rd, s);
        for (int q = 0; q < 2; q++) { V3 p = at_track(c, s, q ? v1 : v0, 0); V3 gq = f.p + f.r * (q ? v1 : v0); p.y = world_ground(*c.w->route, gq.x, gq.z) - c.anchor.y;
            double y = y0 + (y1 - y0) * (0.45 + 0.5 * e) - 0.3 - c.anchor.y; if (y > p.y + 0.5) strut(mb, p, V3{p.x, y, p.z}, 0.12, steel); }
    }
}
// a tunnel's portal in the face of the embankment's wall at s, on side sd (+1 east, -1 west): a dark opening in a concrete frame
void portal(const Ctx& c, double s, int sd) {
    MeshBuilder& mb = *c.mb; const RouteData& rd = *c.rd;
    Frame f = route_frame(rd, s);
    const double lat = sd > 0 ? 2.7 + 1.25 + 0.03 : route_left(rd, s) - 2.7 - 1.25 - 0.03;
    V3 q = f.p + f.r * lat; double y0 = world_ground(*c.w->route, q.x, q.z);
    V3 o = q - c.anchor; o.y = y0 - c.anchor.y; V3 ft = normalize(V3{f.t.x, 0, f.t.z}), out = normalize(V3{f.r.x, 0, f.r.z}) * (double)sd;
    face(mb, o - ft * 1.5 - UP * 0.2, o + ft * 1.5 - UP * 0.2, o + ft * 1.5 + UP * 2.45, o - ft * 1.5 + UP * 2.45, rgb(0.05, 0.05, 0.05), out);
    const Col cc = rgb(0.70, 0.69, 0.65);
    face(mb, o - ft * 1.8 + out * 0.04 + UP * 2.45, o + ft * 1.8 + out * 0.04 + UP * 2.45, o + ft * 1.8 + out * 0.04 + UP * 2.85, o - ft * 1.8 + out * 0.04 + UP * 2.85, cc, out);
    for (int e = -1; e <= 1; e += 2) face(mb, o + ft * (e * 1.5) + out * 0.04, o + ft * (e * 1.8) + out * 0.04, o + ft * (e * 1.8) + out * 0.04 + UP * 2.45, o + ft * (e * 1.5) + out * 0.04 + UP * 2.45, cc, out);
}

// Davis Street: the model's track has a bridge here (from today's map: the passage of the station of 1994 under the tracks);
// in 1950 the embankment of 1910 stood solid, its walls unbroken, the tunnel through it. Its walls drawn across the opening.
void infill(const Ctx& c, double s0, double s1) {
    MeshBuilder& mb = *c.mb; const RouteData& rd = *c.rd;
    const Col conc = rgb(0.60, 0.58, 0.54), cope = rgb(0.70, 0.68, 0.64);
    for (int sd = -1; sd <= 1; sd += 2)
        for (double s = s0; s < s1 - 0.05; s += 5) {
            double sb = m_min(s + 5, s1);
            double la = sd > 0 ? 2.7 + 1.25 : route_left(rd, s) - 2.7 - 1.25, lb = sd > 0 ? 2.7 + 1.25 : route_left(rd, sb) - 2.7 - 1.25;
            V3 a = at_track(c, s, la, 0), b = at_track(c, sb, lb, 0);
            Frame fa = route_frame(rd, s), fb = route_frame(rd, sb);
            double ga = m_min(world_ground(*c.w->route, a.x + c.anchor.x, a.z + c.anchor.z), world_ground(*c.w->route, b.x + c.anchor.x, b.z + c.anchor.z)) - 1.0;
            V3 a0 = a, b0 = b, a1 = a, b1 = b; a0.y = b0.y = ga - c.anchor.y; a1.y = fa.p.y - 0.3 - c.anchor.y; b1.y = fb.p.y - 0.3 - c.anchor.y;
            V3 out = normalize(V3{fa.r.x, 0, fa.r.z}) * (double)sd;
            face(mb, a0, b0, b1, a1, scale(conc, 0.92 + 0.08 * hash2((int)s, sd + 3)), out);
            face(mb, a1 + out * 0.07, b1 + out * 0.07, b1 + out * 0.07 + UP * 0.28, a1 + out * 0.07 + UP * 0.28, cope, out);
            face(mb, a1 + out * 0.07 + UP * 0.28, b1 + out * 0.07 + UP * 0.28, b1 - out * 0.4 + UP * 0.28, a1 - out * 0.4 + UP * 0.28, cope, UP);
        }
}
// ---- Foster and Noyes Streets: the "temporary" houses of 1931 ----
// "Instead, there were "temporary" wooden station houses below the tracks at Noyes and Foster on the present sites of the
// walkways from the street to the stairs up to the platforms ... removed in 1964"; Foster's "a very rudimentary wood-frame
// structure clad in wood panelling, with an enclosed corridor leading from the rear to the stairs up to the platform" (1957);
// Noyes's under the viaduct north of the street (1959). Island platforms of 1931 and the North Shore's side platform, as at
// Central. ESTIMATED from the photographs: the houses' sizes; ASSUMED their colours (dark-stained boards, cream trim)
struct Wood { double u0, u1, v0, v1, cu0, cu1; bool deck = false; };              // the house's front (on the street, -u) to its back, lat; the corridor on to the stairs
// deck: the Ravenswood's small house on the end of a platform between the tracks (Rockwell and Francisco, 1907; photographs of 22
// May 1959 and 7 November 1960): "small wood frame structures ... a window on the left and a door on the right of the front"
// (chicago-l.org), white clapboard with dark trim, the name on a dark board over them, no roof but the platform's canopy that runs over it
const Wood FOSTER_H = {-64.0, -57.0, -5.6, 1.2, -57.0, -50.0}, NOYES_H = {12.0, 19.0, -5.6, 1.2, 0, 0};
void wood1931(MeshBuilder& mb, MeshBuilder* lights, V3 lightOff, const Wood& Wd, const char* name, bool frontSouth) {
    const bool deck = Wd.deck;
    const Col board = deck ? rgb(0.84, 0.83, 0.77) : rgb(0.25, 0.21, 0.17), trim = deck ? rgb(0.24, 0.22, 0.18) : rgb(0.80, 0.77, 0.66), roof = roofc(rgb(0.24, 0.24, 0.23));
    const double H = deck ? 2.95 : 3.0;
    // the house: its front towards the street (the -u end where frontSouth, else the +u end)
    const double ua = Wd.u0, ub = Wd.u1;
    Wall front = frontSouth ? wall_of(ua, Wd.v0, ua, Wd.v1) : wall_of(ub, Wd.v1, ub, Wd.v0);
    Wall e1 = wall_of(ua, Wd.v1, ub, Wd.v1), e2 = wall_of(ub, Wd.v0, ua, Wd.v0), back = frontSouth ? wall_of(ub, Wd.v1, ub, Wd.v0) : wall_of(ua, Wd.v0, ua, Wd.v1);
    Hole fh[2] = {{0.8, 1.85, 0.15, 2.3}, {front.len - 3.0, front.len - 0.8, 1.1, 2.2}};
    if (deck) { fh[0] = Hole{front.len - 1.25, front.len - 0.35, 0.05, 2.1}; fh[1] = Hole{0.35, 1.4, 1.05, 2.0}; }
    holed(mb, front, 0, front.len, -0.3, H, fh, 2, board);
    const Wall* rest[3] = {&e1, &e2, &back}; const Wall* all[4] = {&front, &e1, &e2, &back};
    for (const Wall* W : rest) holed(mb, *W, 0, W->len, -0.3, H, nullptr, 0, board);
    wq(mb, front, fh[0].a0, fh[0].y0, fh[0].a1, fh[0].y1, DOORWOOD, 0.06);
    Hole dg = {fh[0].a0 + 0.12, fh[0].a1 - 0.12, 1.2, deck ? 2.0 : 2.15}; glazing(mb, front, dg, deck ? 3 : 1, deck ? 3 : 2, 0.04, trim, 0.05, false, 0.05);
    glazing(mb, front, fh[1], deck ? 1 : 3, 1, 0.06, trim, 0.06, false, 0.05);
    if (deck) {                                                                  // clapboards; windows along either side, a door at the back; corner boards
        if (NEAR) for (const Wall* W : all) for (double y = 0.2; y < H - 0.1; y += 0.2) {
            if (W != &front || y > 2.12) { wq(mb, *W, 0, y - 0.012, W->len, y + 0.012, scale(board, 0.8), -0.01); continue; }
            const double b0 = y > fh[1].y0 - 0.02 && y < fh[1].y1 + 0.02 ? fh[1].a1 : 0;
            if (b0 > 0) wq(mb, *W, 0, y - 0.012, fh[1].a0, y + 0.012, scale(board, 0.8), -0.01);
            wq(mb, *W, b0, y - 0.012, fh[0].a0, y + 0.012, scale(board, 0.8), -0.01); wq(mb, *W, fh[0].a1, y - 0.012, W->len, y + 0.012, scale(board, 0.8), -0.01);
        }
        const Wall* sides[2] = {&e1, &e2};
        for (const Wall* W : sides) for (double a = 1.4; a < W->len - 1.4; a += 2.6) { const Hole g = {a, a + 0.9, 1.05, 2.0}; wq(mb, *W, g.a0 - 0.09, g.y0 - 0.09, g.a1 + 0.09, g.y1 + 0.09, trim, -0.015); glazing(mb, *W, g, 1, 2, 0.05, trim, -0.03, false, 0.1); }
        wq(mb, back, back.len / 2 - 0.45, 0, back.len / 2 + 0.45, 2.1, DOORWOOD, -0.02);
        for (const Wall* W : all) { wq(mb, *W, 0, 0, 0.1, H, trim, -0.02); wq(mb, *W, W->len - 0.1, 0, W->len, H, trim, -0.02); }
        for (int k = 0; k < 2; k++) { const Hole& e = fh[k]; wq(mb, front, e.a0 - 0.09, e.y1, e.a1 + 0.09, e.y1 + 0.09, trim, -0.02); wq(mb, front, e.a0 - 0.09, e.y0, e.a0, e.y1, trim, -0.02); wq(mb, front, e.a1, e.y0, e.a1 + 0.09, e.y1, trim, -0.02); }
        const double nw = m_min(text_width(name, 0.3, 1.6) + 0.3, front.len - 0.2), am = front.len / 2;
        wblock(mb, front, am - nw / 2, am + nw / 2, 2.27, 2.72, -0.07, 0.0, BOARD_BG);
        if (NEAR) text(mb, front.W(am, 2.495, -0.075), front.h, UP, name, 0.3, 0.05, 1.6, BOARD_FG);
        wall_globe(mb, lights, lightOff, front, am, 2.78, 0.45, 0.09, IRON);
        return;
    }
    if (NEAR) {                                                                  // battens, trim at the corners and eaves
        for (const Wall* W : all)
            for (double a = 0.3; a < W->len - 0.1; a += 0.6) { bool hole = false; for (const Hole& h : fh) if (W == &front && a > h.a0 - 0.05 && a < h.a1 + 0.05) hole = true; if (!hole) wq(mb, *W, a - 0.03, -0.3, a + 0.03, H - 0.25, scale(board, 1.25), -0.02); }
        for (const Wall* W : all) { wq(mb, *W, -0.02, H - 0.25, W->len + 0.02, H, trim, -0.03); wq(mb, *W, -0.02, -0.3, 0.12, H, trim, -0.03); wq(mb, *W, W->len - 0.12, -0.3, W->len + 0.02, H, trim, -0.03); }
    }
    box(mb, ua - 0.3, ub + 0.3, Wd.v0 - 0.3, Wd.v1 + 0.3, H, H + 0.15, trim, roof);
    // the corridor on to the stairs: a lower boarded passage
    if (Wd.cu1 > Wd.cu0) {
        const double cv0 = -4.3, cv1 = -2.3, h2 = 2.6;
        box(mb, Wd.cu0, Wd.cu1, cv0, cv1, -0.3, h2, board, roof);
        box(mb, Wd.cu0, Wd.cu1 + 0.2, cv0 - 0.15, cv1 + 0.15, h2, h2 + 0.12, trim, roof);
    }
    // the name over the door, a lamp beside it; a telephone booth before the house (Foster, 1957; Noyes, 1959)
    const double nw = text_width(name, 0.28, 1.6) + 0.5;
    wblock(mb, front, 1.33 - nw / 2 + 0.5, 1.33 + nw / 2 + 0.5, 2.38, 2.78, -0.08, 0.0, BOARD_BG);
    if (NEAR) text(mb, front.W(1.83, 2.58, -0.085), front.h, UP, name, 0.28, 0.05, 1.6, BOARD_FG);
    wall_globe(mb, lights, lightOff, front, 0.45, 2.35, 0.3, 0.14, IRON);
    {   V3 o = front.W(front.len - 0.2, 0, -1.4); const V3 h = front.h, n = front.n;
        const Col tb = rgb(0.80, 0.78, 0.70);
        face(mb, o, o + h * 0.9, o + h * 0.9 + UP * 2.2, o + UP * 2.2, tb, n);
        face(mb, o - n * 0.9, o - n * 0.9 + h * 0.9, o - n * 0.9 + h * 0.9 + UP * 2.2, o - n * 0.9 + UP * 2.2, tb, n * -1.0);
        face(mb, o, o - n * 0.9, o - n * 0.9 + UP * 2.2, o + UP * 2.2, tb, h * -1.0);
        face(mb, o + h * 0.9, o + h * 0.9 - n * 0.9, o + h * 0.9 - n * 0.9 + UP * 2.2, o + h * 0.9 + UP * 2.2, tb, h);
        face(mb, o + UP * 2.2, o + h * 0.9 + UP * 2.2, o + h * 0.9 - n * 0.9 + UP * 2.2, o - n * 0.9 + UP * 2.2, scale(tb, 0.9), UP);
        if (NEAR) face(mb, o + h * 0.15 + n * 0.01 + UP * 0.6, o + h * 0.75 + n * 0.01 + UP * 0.6, o + h * 0.75 + n * 0.01 + UP * 1.9, o + h * 0.15 + n * 0.01 + UP * 1.9, rgb(0.20, 0.24, 0.26, 0.3), n);
    }
}
// the island of 1931 between [a, b] where the tracks stand apart, as sim.cpp's islands() finds it
void island_extent(const RouteData& rd, double at, double& s0, double& s1) {
    auto gap = [&](double s) { double a, b; tracks_at(rd, s, a, b); return a - b; };
    s0 = at; s1 = at;
    while (s0 > at - 105 && s0 - 5 >= 4 && gap(s0 - 5) > 4.9) s0 -= 5;
    while (s1 < at + 105 && s1 + 5 <= track_end(rd) - 3 && gap(s1 + 5) > 4.9) s1 += 5;
}
void foster_noyes_platform(const Ctx& c, bool foster) {
    double s0, s1; island_extent(*c.rd, c.s, s0, s1);
    const double c0 = m_max(s0 + 1, c.s + (foster ? -84 : -100)), c1 = m_min(s1 - 1, c.s + (foster ? 6 : 7));
    canopy31(c, c0, c1);
    if (foster) stair_house(c, c.s - 61.0, 5.5, 1); else stair_house(c, c.s + 1.0, 5.5, -1);
    nsl_platform(c, m_max(s0, c0 - 6), m_min(s1, c1 + 2), c0 + 4, c1 - 4);
    const char* nm = foster ? "FOSTER STREET" : "NOYES STREET";
    for (int k = 0; k < 3; k++) { double s = c0 + 10 + k * (c1 - c0 - 20) / 2; double a, b; tracks_at(*c.rd, s, a, b); double m = (a + b) / 2, w = m_min((a - b) / 2 - 1.0, 2.6);
        name_board(c, s, m + w - 0.35, PH + 3.05, nm); name_board(c, s + 3, m - w + 0.35, PH + 3.05, nm); }
}
}

// ======================================================================================================================
// The stations that come from a record (L_STATIONS: the Ravenswood's), each by the routines above
// ======================================================================================================================
namespace {
// how far along the line from s a place lies, along our own track (beyond the line's ends, straight on)
double along(const RouteData& rd, double s, LPlace q) {
    double u = 0;
    for (int k = 0; k < 8; k++) { const double t = m_clamp(s + u, 0, route_length(rd)); const Frame f = route_frame(rd, t); u = t - s + (q.x - f.p.x) * f.t.x + (q.z - f.p.z) * f.t.z; }
    return u;
}
// A house of a row as it stands: the middle of its front's foot, the way the front looks, how far along the line that is. One under
// or between the tracks stands about their middle, as they are laid here; Kimball's, beyond their end, where its record has it.
struct LStand { V3 front, d; double s; bool mid; };
LStand l_stand(const RouteData& rd, double at, const LHouse& h) {
    LStand r; r.s = at + along(rd, at, h.front);
    const double t = m_clamp(r.s, 0, route_length(rd)); const Frame f = route_frame(rd, t); const V3 ft = normalize(V3{f.t.x, 0, f.t.z}), fr = normalize(V3{f.r.x, 0, f.r.z});
    double a, b; tracks_at(rd, t, a, b); const double m = (a + b) / 2;
    r.d = h.look == LW_IN ? ft * -1.0 : h.look == LW_OUT ? ft : h.look == LW_RIGHT ? fr : fr * -1.0;
    r.mid = r.s < route_length(rd) && m_abs((h.front.x - f.p.x) * fr.x + (h.front.z - f.p.z) * fr.z - m) < 3.0;
    r.front = r.mid ? f.p + fr * m + r.d * (h.look > LW_OUT ? h.depth / 2.0 : 0.0) : V3{h.front.x, f.p.y, h.front.z};      // (looking across the line: under the middle of the tracks)
    return r;
}
// the street before a house's front
double l_floor(const World& w, const LStand& st, double width) {
    double y = -1e9; const V3 side = cross(UP, st.d);
    for (int k = -1; k <= 1; k++) { const V3 p = st.front + st.d * 1.2 + side * (k * width * 0.4); y = m_max(y, m_max(world_ground(*w.route, p.x, p.z), world_road_ground(w, p.x, p.z))); }
    return y + 0.03;
}
// a ramp of planks between the tracks, from the deck at s0 down to the street at s1, a pipe rail either side
void plank_ramp(const Ctx& c, double s0, double s1) {
    MeshBuilder& mb = *c.mb; double a, b; tracks_at(*c.rd, s0, a, b); const double m = (a + b) / 2, hw = 1.3; const Col wood = SNOW ? rgb(0.80, 0.81, 0.84) : rgb(0.42, 0.33, 0.24);
    const V3 l0 = at_track(c, s0, m - hw, PH), r0 = at_track(c, s0, m + hw, PH); V3 l1 = at_track(c, s1, m - hw, 0), r1 = at_track(c, s1, m + hw, 0);
    auto street = [&](V3 p) { const double x = p.x + c.anchor.x, z = p.z + c.anchor.z; return m_max(world_ground(*c.w->route, x, z), world_road_ground(*c.w, x, z)) + 0.05 - c.anchor.y; };
    l1.y = r1.y = m_max(street(l1), street(r1));
    face(mb, l0, r0, r1, l1, wood, UP);
    for (int e = 0; e < 2; e++) {
        const V3 p0 = e ? r0 : l0, p1 = e ? r1 : l1, out = e ? r0 - l0 : l0 - r0;
        face(mb, p0, p1, p1 - UP * 0.25, V3{p0.x, p1.y - 0.25, p0.z}, scale(wood, 0.7), out);
        strut(mb, p0 + UP * 1.0, p1 + UP * 1.0, 0.05, STEEL31);
        for (int k = 0; k <= 4 && NEAR; k++) { const V3 q = p0 + (p1 - p0) * (k / 4.0); strut(mb, q, q + UP * 1.02, 0.045, STEEL31); }
    }
}
// what a row's station has on its platforms, into the line's station mesh: the canopies, the name boards, the stairs from the
// street or the ramp from it, the bumpers where the line ends
void l_platforms(const Ctx& c, const LStation& q, const EvPlan& p) {
    const RouteData& rd = *c.rd; const double c0 = c.s + p.c0, c1 = c.s + p.c1; double a, b;
    if (q.side) {
        for (int sd = -1; sd <= 1; sd += 2) nsl_platform(c, c0, c1, c0, c1, sd, true, 0.28);
        for (int k = 0; k < 2; k++) for (int sd = -1; sd <= 1; sd += 2) { const double s = c0 + (c1 - c0) * (0.25 + 0.5 * k); tracks_at(rd, s, a, b); name_board(c, s, sd > 0 ? a + 3.0 : b - 3.0, PH + 2.98, q.sign); }
        // "After exiting through the station house's rear doors, passengers walked down an enclosed passageway to access the stairs to the
        // platforms" (chicago-l.org): one up to the back of each, under its canopy. ASSUMED: their exact places
        const LStand h = l_stand(rd, c.s, q.house); const bool across = q.house.look > LW_OUT;
        const double way = across ? (c0 + c1 < 2 * h.s ? -1.0 : 1.0) : q.house.look == LW_IN ? 1.0 : -1.0, sA = h.s + way * (across ? q.house.width / 2 + 1.0 : q.house.depth + 3.0);
        tracks_at(rd, sA, a, b); const Frame f = route_frame(rd, sA); const V3 g = f.p + f.r * ((a + b) / 2); const double sB = sA + way * m_max(3.0, (f.p.y + PH - world_ground(*c.w->route, g.x, g.z)) * 1.56);      // (7 in risers on 11 in treads)
        side_stair(c, sA, sB, a + 4.85, a + 6.25); side_stair(c, sA, sB, b - 4.85, b - 6.25);
    } else {
        const LStand h = l_stand(rd, c.s, q.house); const bool deck = q.house.kind == LH_WOOD;
        const double h0 = deck ? h.s : 0, h1 = deck ? h.s + q.house.depth : 0;
        linden_canopy(c, deck ? h.s - 1.1 : c0, c1, h0, h1);
        for (int k = 0; k < 2; k++) { const double s = c0 + (c1 - c0) * (0.3 + 0.5 * k); tracks_at(rd, s, a, b); const double m = (a + b) / 2, w = m_min((a - b) / 2 - 0.9, 2.8); for (int sd = -1; sd <= 1; sd += 2) name_board(c, s, m + sd * (w - 0.35), PH + 2.72, q.sign); }
        if (deck) plank_ramp(c, c.s + p.p0, c.s + p.p0 - 9.0);
        if (route_length(rd) - c.s - p.p1 < 15 && route_length(rd) > c.s) bumpers(c);
    }
}
// a row's house (one wing of it) into the mesh placed at `at`, on the floor y
void l_house(const Ctx& c, const LStation& q, const LHouse& h, double y, MeshBuilder& mb, MeshBuilder* in, MeshBuilder* lights, V3 lightOff) {
    const RouteData& rd = *c.rd; const LStand st = l_stand(rd, c.s, h); const V3 F = V3{st.front.x, y, st.front.z} - c.anchor;
    // (under the tracks it goes no higher than the girders, which reach two metres under the rails)
    const double back = h.look == LW_IN ? st.s + h.depth : h.look == LW_OUT ? st.s - h.depth : st.s, lid = route_frame(rd, m_clamp((st.s + back) / 2, 0, route_length(rd))).p.y - 2.05 - y, H = m_max(3.0, m_min((double)h.height, lid));
    if (h.kind == LH_STUCCO) {
        Bungalow B; B.rear = F - st.d * (double)h.depth; B.axis = st.d; B.hb = h.width / 2; B.wv = 0; B.hp = 0; B.uM0 = 0; B.uM1 = h.depth; B.uW0 = 3; B.uW1 = h.depth - 3; B.HM = h.height; B.plain = true; B.gable = h.gable; B.chimney = h.depth > 20; B.sign = &h == &q.house ? q.sign : nullptr;
        bungalow(mb, in, lights, lightOff, B); return;
    }
    if (h.kind == LH_WOOD) { C = F; A = st.d * -1.0; N = cross(A, UP); const Wood W = {0, h.depth, -h.width / 2, h.width / 2, 0, 0, true}; wood1931(mb, lights, lightOff, W, q.sign, true); return; }
    if (h.kind == LH_TERRA) { const Terra T = {st.s, back, h.width / 2, H}; south_blvd(mb, in, lights, lightOff, c, y, &T); }
    C = F; N = st.d; A = cross(UP, N);
    if (h.kind == LH_BRICK) { const Brick B = {-h.width / 2, h.width / 2, -h.depth, 0, true, H}; brick1910(mb, in, lights, lightOff, B, nullptr); C = F; N = st.d; A = cross(UP, N); }
    if (h.look > LW_OUT) return;
    // the passage from its back doors to the feet of the two stairs: iron grilles under a low roof
    double a, b; tracks_at(rd, st.s, a, b); const double hs = (a - b) / 2 + 6.3, v = -h.depth;
    const Col grille = rgb(0.24, 0.30, 0.25), lead = roofc(rgb(0.38, 0.39, 0.38));
    box(mb, -1.3, 1.3, v - 1.4, v, 0, 2.5, grille, lead); box(mb, -hs, hs, v - 3.0, v - 1.4, 0, 2.5, grille, lead);
    if (NEAR) for (double u = -hs + 0.3; u < hs; u += 0.3) box(mb, u - 0.03, u + 0.03, v - 3.03, v - 1.37, 0.9, 2.4, rgb(0.13, 0.15, 0.14), grille, false);
}
}

// ======================================================================================================================
namespace {
struct Def { const char* name; int kind; };
const Def DEFS[] = {{"South Boulevard", EV_SOUTH_BLVD}, {"Main Street", EV_MAIN}, {"Dempster Street", EV_DEMPSTER}, {"Davis Street", EV_DAVIS},
                    {"Foster Street", EV_FOSTER}, {"Noyes Street", EV_NOYES}, {"Central Street", EV_CENTRAL}, {"Isabella Street", EV_ISABELLA},
                    {"Linden Avenue", EV_LINDEN}};
bool same(const char* a, const char* b) { if (!a || !b) return false; while (*a && *a == *b) { a++; b++; } return *a == *b; }
bool modelled(int kind) { return kind != EV_ISABELLA; }
}

int ev_station(const char* name, double s, const RouteData* rd) {
    if (LINE == LINE_EVANSTON && !line_on_main(s)) {             // (the line that is asked about: line.h, LineAs)
        for (const Def& d : DEFS) if (same(name, d.name)) return modelled(d.kind) ? d.kind : -1;
        return -1;
    }
    const RouteData& R = rd ? *rd : line_route(); const V3 p = route_frame(R, m_min(s, route_length(R))).p;      // a row of L_STATIONS: the one whose middle is here
    for (int i = 0; i < NL_STATIONS; i++) { const LPlace& q = L_STATIONS[i].at; if (m_abs(q.x - p.x) < 90 && m_abs(q.z - p.z) < 90) return EV_KINDS + i; }
    return -1;
}
bool ev_plan(int kind, double s, EvPlan& p, const RouteData* other) {
    p = EvPlan{false, false, false, 0, 0};
    if (kind >= EV_KINDS && kind < EV_KINDS + NL_STATIONS) {
        const LStation& q = L_STATIONS[kind - EV_KINDS]; const RouteData& rd = other ? *other : line_route();
        p = EvPlan{true, true, true, along(rd, s, q.c0), along(rd, s, q.c1)}; p.p0 = along(rd, s, q.p0); p.p1 = along(rd, s, q.p1); p.side = q.side; p.dark = !q.open;
        if (!q.side) p.way = q.house.look == LW_IN ? -1 : 1;                                            // (an island's house stands at its street end)
        if (q.house.kind == LH_WOOD) p.p0 = along(rd, s, q.house.front) - 2.0;                          // (the platform runs on under the small house to a deck before its door)
        return true;
    }
    switch (kind) {
        case EV_SOUTH_BLVD: p = EvPlan{true, true, true, -70, 14}; return true;
        case EV_CENTRAL: p = EvPlan{true, true, true, -121, 12.5}; return true;
        case EV_LINDEN: p = EvPlan{true, true, true, -62, 30}; return true;
        case EV_FOSTER: p = EvPlan{true, true, true, -84, 6}; return true;
        case EV_NOYES: p = EvPlan{true, true, true, -100, 7}; return true;
        case EV_MAIN: case EV_DEMPSTER: case EV_DAVIS: p = EvPlan{false, false, true, 0, 0}; return true;      // side platforms: their canopies sim.cpp's
    }
    return false;
}
bool ev_no_pier(const SceneData& sc, double s) {
    if (LINE != LINE_EVANSTON || line_on_main(s)) return false;
    for (int i = 0; i < sc.nstations; i++) {
        int k = ev_station(sc.stations[i].name, sc.stations[i].s); double d = s - sc.stations[i].s;
        if (k == EV_SOUTH_BLVD && d > SB_FRONT - 5 && d < SB_BACK + 2) return true;      // (and the one that stood on the walk before its door)
        if (k == EV_CENTRAL && d > CE_BACK - 2 && d < -8) return true;              // (and the street before the house: one span over it)
        if (k == EV_FOSTER && d > FOSTER_H.u0 - 3 && d < FOSTER_H.cu1 + 1) return true;
        if (k == EV_NOYES && d > NOYES_H.u0 - 5 && d < NOYES_H.u1 + 2) return true;
    }
    return false;
}

// The ground each modelled house stands on (with the open area behind a house of 1910), as a box about the line at the station
// (u from, u to, v from, v to): no building of the scene stands there (ev_clears). And at Linden the house's own place at Linden
// Avenue and 4th Street, where the scene has the building as it stands today, a store: the house is drawn at its platform's head.
namespace {
struct Clear { double x, z, ax, az, hu, hv; };
Clear CLEARS[64]; int NCLEARS = -1, CLEAR_GEN = -1;
double HOUSED[24][2]; int NHOUSED = 0;      // (the houses of L_STATIONS that stand under the tracks: from where to where along the line)
// whose: the line in use's stations (-1), or those of the whose-th of the other lines that are laid as on that line itself (line.h, OtherRailway; its country is there as well)
void clears_add(const RouteData& rd, const SceneData& sc, int whose) {
    for (int i = 0; i < sc.nstations && NCLEARS < 60; i++) {
        if (whose >= 0 && (sc.stations[i].s < OTHER_RAIL.of[whose].own || !other_station(whose, sc.stations[i]))) continue;
        const int k = ev_station(sc.stations[i].name, sc.stations[i].s, whose < 0 ? nullptr : &rd); const double st = sc.stations[i].s;
        if (k >= EV_KINDS) {
            const LStation& q = L_STATIONS[k - EV_KINDS];
            const LHouse* hs[2] = {&q.house, &q.wing};
            for (const LHouse* h : hs) {
                if (h->kind == LH_NONE) continue;
                const LStand s = l_stand(rd, st, *h); const V3 m = s.front - s.d * (h->depth / 2.0);
                CLEARS[NCLEARS++] = Clear{m.x, m.z, s.d.x, s.d.z, h->depth / 2.0 + 1.0, h->width / 2.0 + 1.0};
                const double l = h->look > LW_OUT ? h->width / 2.0 : 0, s1 = h->look == LW_IN ? s.s + h->depth : h->look == LW_OUT ? s.s - h->depth : s.s + l, s0 = s.s - l;
                if (s.mid && q.side && NHOUSED < 24) { HOUSED[NHOUSED][0] = m_min(s0, s1) - 0.5; HOUSED[NHOUSED++][1] = m_max(s0, s1) + 0.5; }
            }
            continue;
        }
        double box2[2][4]; int nb = 0;
        auto add = [&](double u0, double u1, double v0, double v1) { box2[nb][0] = u0; box2[nb][1] = u1; box2[nb][2] = v0; box2[nb][3] = v1; nb++; };
        if (k == EV_SOUTH_BLVD) add(SB_FRONT, SB_BACK, -10.5, 4.2);
        if (k == EV_CENTRAL) add(CE_BACK, CE_FRONT_W, CE_W, CE_E);
        if (k == EV_MAIN) add(-23.4, -10.4, 4.0, 19.5);
        if (k == EV_DEMPSTER) add(-67.2, -53.2, 4.0, 15.8);
        if (k == EV_DAVIS) add(DAVIS_H.u0, DAVIS_H.u1, DAVIS_H.v0, DAVIS_H.v1);
        if (k == EV_FOSTER) add(FOSTER_H.u0, FOSTER_H.cu1, FOSTER_H.v0, FOSTER_H.v1);
        if (k == EV_NOYES) add(NOYES_H.u0, NOYES_H.u1, NOYES_H.v0, NOYES_H.v1);
        if (k == EV_LINDEN) CLEARS[NCLEARS++] = Clear{LINDEN_MID[0], LINDEN_MID[1], LINDEN_AXIS[0], LINDEN_AXIS[1], 9.4, 6.9};      // the house's own place
        for (int j = 0; j < nb; j++) {
            const double um = st + (box2[j][0] + box2[j][1]) / 2, vm = (box2[j][2] + box2[j][3]) / 2;
            Frame f = route_frame(rd, m_min(um, route_length(rd))); V3 p = f.p + f.t * (um - m_min(um, route_length(rd))) + f.r * vm;
            CLEARS[NCLEARS++] = Clear{p.x, p.z, f.t.x, f.t.z, (box2[j][1] - box2[j][0]) / 2 + 1.0, (box2[j][3] - box2[j][2]) / 2 + 1.0};
        }
    }
}
void clears_init(const RouteData& rd, const SceneData& sc) {
    const LineAs use(line_used()); NCLEARS = 0; NHOUSED = 0; CLEAR_GEN = LINE_GEN; if (LINE != LINE_MAIN) clears_add(rd, sc, -1);
    for (int k = 0; k < OTHER_RAIL.lines; k++) { const OtherLine& O = OTHER_RAIL.of[k]; if (O.own < O.s1 && O.line != LINE_MAIN) { const LineAs as(O.line); clears_add(*O.rd, *O.sc, k); } }
}
}
bool ev_no_column(const RouteData& rd, const SceneData& sc, double s) {
    if (NCLEARS < 0 || CLEAR_GEN != LINE_GEN) clears_init(line_route(), line_scene());
    (void)rd; (void)sc; for (int i = 0; i < NHOUSED; i++) if (s > HOUSED[i][0] && s < HOUSED[i][1]) return true;
    return false;
}
bool ev_clears(const RouteData& rd, const SceneData& sc, double x, double z) {
    if (NCLEARS < 0 || CLEAR_GEN != LINE_GEN) clears_init(rd, sc);
    for (int i = 0; i < NCLEARS; i++) {
        const Clear& c = CLEARS[i]; double dx = x - c.x, dz = z - c.z, l = m_sqrt(c.ax * c.ax + c.az * c.az), ax = c.ax / l, az = c.az / l;
        double u = dx * ax + dz * az, v = dx * -az + dz * ax;            // (v: to the right of the line, x east and z south)
        if (m_abs(u) < c.hu && m_abs(v) < c.hv) return true;
    }
    return false;
}

int ev_stations_build(const World& w, MeshBuilder& mb, MeshBuilder& lights, V3 anchor, EvBuilt* out, int max, int whose, double after, double upto) {
    const OtherLine* other = whose < 0 ? nullptr : &OTHER_RAIL.of[whose]; const RouteData& rd = other ? *other->rd : *w.route; const SceneData& sc = other ? *other->sc : *w.scene;
    SNOW = w.season.snow;
    int n = 0;
    for (int i = 0; i < sc.nstations && n < max; i++) {
        const SceneStation& st = sc.stations[i]; if (other && (st.s < after || st.s >= upto || !other_station(whose, st))) continue;
        int kind = ev_station(st.name, st.s, other ? other->rd : nullptr);
        if (kind < 0) continue;
        if (kind >= EV_KINDS) {                                                      // a station from its record
            const LStation& q = L_STATIONS[kind - EV_KINDS]; EvPlan p; ev_plan(kind, st.s, p, other ? other->rd : nullptr);
            NEAR = true; const Ctx pc = {&w, &rd, st.s, anchor, &mb, &lights}; l_platforms(pc, q, p);
            EvBuilt& b = out[n]; const LStand h = l_stand(rd, st.s, q.house);
            const double y = q.house.kind == LH_WOOD ? route_frame(rd, h.s).p.y + PH : l_floor(w, h, q.house.width);
            b.at = V3{h.front.x, y, h.front.z}; MeshBuilder nb, fb, ib; SHUT = !q.open;
            for (int pass = 0; pass < 2; pass++) {
                NEAR = pass == 0; MeshBuilder& m = pass ? fb : nb; const Ctx bc = {&w, &rd, st.s, b.at, &m, &lights};
                l_house(bc, q, q.house, y, m, pass ? nullptr : &ib, pass || SHUT ? nullptr : &lights, b.at - anchor);
                if (q.wing.kind != LH_NONE) l_house(bc, q, q.wing, y, m, pass ? nullptr : &ib, pass || SHUT ? nullptr : &lights, b.at - anchor);
            }
            b.nearM = nb.finish(); b.farM = fb.finish(); b.inM = ib.finish(); SHUT = false; n++;
            continue;
        }
        // the platforms' fixtures, into the line's station mesh
        NEAR = true;
        Ctx pc = {&w, &rd, st.s, anchor, &mb, &lights};
        if (kind == EV_SOUTH_BLVD) south_blvd_platform(pc);
        if (kind == EV_CENTRAL) central_platform(pc);
        if (kind == EV_FOSTER || kind == EV_NOYES) foster_noyes_platform(pc, kind == EV_FOSTER);
        const Brick* br = kind == EV_MAIN ? &MAIN_H : kind == EV_DEMPSTER ? &DEMPSTER_H : kind == EV_DAVIS ? &DAVIS_H : nullptr;
        if (br) {                                                                    // the tunnel under the tracks, and the stairs up either side
            const double um = (br->u0 + br->u1) / 2;
            if (kind == EV_DAVIS) for (int q = 0; q < rd.nspans; q++) { const RouteSpan& sp = rd.spans[q]; if (sp.kind == SPAN_BRIDGE && sp.s0 > st.s - 75 && sp.s1 < st.s + 5) infill(pc, sp.s0, sp.s1); }
            portal(pc, st.s + um, 1); portal(pc, st.s + um, -1);
            const double sA = st.s + br->u1 + 1.5, sB = sA + 12.5;
            double a, bb; tracks_at(rd, sA, a, bb); (void)a;
            side_stair(pc, sA, sB, 4.85, 6.25);
            side_stair(pc, st.s + um + 3.0, st.s + um + 3.0 + 12.5, bb - 4.85, bb - 6.25);
        }
        // the building: near (with its rooms), far; each placed at its own origin
        EvBuilt& b = out[n];
        double sAt = st.s, floorY = 0;
        // (a house under the tracks has its floor at the level of the street before it, which may stand above the ground: at Central
        // the street is drawn 0.75 m over the ground under the bridge)
        auto street = [&](double s, double lat) { Frame f = route_frame(rd, s); V3 q = f.p + f.r * lat; return m_max(world_ground(*w.route, q.x, q.z), world_road_ground(w, q.x, q.z)); };
        if (kind == EV_SOUTH_BLVD) { sAt = st.s + SB_FRONT; floorY = 0; for (int k = 0; k < 3; k++) floorY = m_max(floorY, street(sAt - 1.5, -8 + k * 5)); floorY += 0.04; }
        if (kind == EV_CENTRAL) { sAt = st.s + CE_BACK; floorY = 0; for (int k = 0; k < 3; k++) floorY = m_max(floorY, street(st.s + CE_FRONT_E + 2 + k, -10 + k * 6)); floorY += 0.04; }
        Wood wd = kind == EV_FOSTER ? FOSTER_H : NOYES_H;
        if (br) { sAt = st.s + (br->u0 + br->u1) / 2; floorY = 0; for (int k = 0; k < 3; k++) floorY = m_max(floorY, street(st.s + br->u0 + 1 + k * 4, br->v1 + 1.0)); floorY += 0.02; }
        if (kind == EV_FOSTER || kind == EV_NOYES) { sAt = st.s + (wd.u0 + wd.u1) / 2; floorY = -1e9; for (int k = 0; k < 3; k++) floorY = m_max(floorY, street(st.s + wd.u0 + 0.5 + k * 3, -2.0)); floorY += 0.03; }
        if (kind == EV_LINDEN) {
            floorY = -1e9;
            for (int k = -1; k <= 1; k++) floorY = m_max(floorY, world_ground(*w.route, LINDEN_MID[0] + LINDEN_AXIS[0] * 8 * k, LINDEN_MID[1] + LINDEN_AXIS[1] * 8 * k));
            floorY += 0.02;
        }
        Frame fa = route_frame(rd, m_min(sAt, route_length(rd)));
        b.at = kind == EV_LINDEN ? V3{LINDEN_MID[0], floorY, LINDEN_MID[1]} : V3{fa.p.x, floorY, fa.p.z};
        MeshBuilder nb, fb, ib;
        Ctx bc = {&w, &rd, st.s, b.at, &nb, &lights};
        V3 lightOff = b.at - anchor;
        for (int pass = 0; pass < 2; pass++) {
            NEAR = pass == 0;
            MeshBuilder& m = pass == 0 ? nb : fb; MeshBuilder* in = pass == 0 ? &ib : nullptr; MeshBuilder* lt = pass == 0 ? &lights : nullptr;
            bc.mb = &m;
            if (kind == EV_SOUTH_BLVD) south_blvd(m, in, lt, lightOff, bc, floorY);
            if (kind == EV_CENTRAL) { central(m, in, lt, lightOff, bc, floorY); central_exit(m, bc, floorY); }
            if (kind == EV_LINDEN) { Bungalow B; B.rear = V3{LINDEN_REAR[0], floorY, LINDEN_REAR[1]} - bc.anchor; B.axis = V3{LINDEN_AXIS[0], 0, LINDEN_AXIS[1]}; bungalow(m, in, lt, lightOff, B); }
            if (br || kind == EV_FOSTER || kind == EV_NOYES) {
                // the frame: at the station's place along the line, on the house's floor (u and v as in the tables)
                Frame f = route_frame(rd, st.s); C = V3{f.p.x, floorY, f.p.z} - b.at; A = normalize(V3{f.t.x, 0, f.t.z}); N = normalize(V3{f.r.x, 0, f.r.z});
                if (br) brick1910(m, in, lt, lightOff, *br, kind == EV_MAIN ? "MAIN" : kind == EV_DEMPSTER ? "DEMPSTER" : "DAVIS");
                else wood1931(m, lt, lightOff, wd, kind == EV_FOSTER ? "FOSTER" : "NOYES", true);
            }
        }
        b.nearM = nb.finish(); b.farM = fb.finish(); b.inM = ib.finish();
        if (kind == EV_LINDEN) {          // (the bumpers only where the track ends there: the North Shore's line may go on)
            NEAR = true; Ctx lc = {&w, &rd, st.s, anchor, &mb, &lights}; linden_canopy(lc, st.s - 62, track_end(rd) - 3.2);
            if (track_end(rd) >= route_length(rd) - 1) bumpers(lc);
        }
        n++;
    }
    NEAR = true; SNOW = false;
    return n;
}
