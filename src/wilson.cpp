// The North Side 'L''s Wilson Avenue shops and its yard, and the Sheridan Plaza Hotel at Sheridan Road and Wilson Avenue, as they
// stood in June 1950 (MODEL_WILSON_SHOPS, MODEL_SHERIDAN_PLAZA), each a landmark tier of shape "model" ("model" in its record,
// data/prominent.json).
//  - The Wilson shops (Northwestern Elevated, 1900-01): "a massive four-track, three-story" brick shop "on the elevated level",
//    beside the main line's east track between Montrose Avenue and Sunnyside Avenue, its floor at the 'L''s own level on the
//    steel under it; offices in the three storeys of its south end, whose corner is rounded where the yard's curved lead passes
//    it; a gabled roof with a glazed monitor along its ridge, the long walls of brick piers and tall windows (bricked in and
//    glass-blocked only in 1960), a steel stack. Below and east of it the lower yard: the two-track ramp from Montrose, and at its
//    north end the two platforms of Lower Wilson, closed to passengers on 1 August 1949. The tracks themselves are the world's
//    (data/wilson_yard_1950.json, tools/wilson_yard.py): here the buildings, the platforms, the yard's lamps and the old wooden
//    cars standing on the upper storage tracks. From chicago-l.org's pages on the yard, the station and Montrose and Wilson
//    towers, its photographs of the 1910s to 1967 and Graham Garfield's track map of 1947, and the 1938-39 air photograph.
//  - The Sheridan Plaza Hotel (Walter W. Ahlschlager, 1919-21): twelve storeys of brown face brick over a two-storey base clothed
//    in white terra cotta, the ten floors of rooms "a reverse letter F in plan" (the National Register nomination of 1980): a
//    range along the alley and two wings running south to Wilson Avenue, along Sheridan Road and near the middle of the site,
//    the court between them open to the south over the lobby's barrel roof; slender "towers" of continuous terra-cotta mouldings
//    at the wings' south ends and the north-west corner, urns along the roofs, little balustrades at the eleventh floor, shops
//    on the ground floor, the round-arched windows of the lounge and dining rooms over them; the six-flat that kept the site's
//    south-east corner; the tall SHERIDAN PLAZA sign down the corner over Sheridan and Wilson (a photograph of 1959).
// docs/DATA.md says what is ESTIMATED and what is ASSUMED. Close to, every window, pier and urn; far off the masses only. Detail
// is geometry and vertex colour only. After dark rooms and offices light one by one (an opaque vertex's alpha is a lamp's
// threshold, gfx.h), the shops at dusk, the hotel's sign and the yard's lamps when it is dark.
#include "skyline.h"
#include "lettering.h"
#include "world.h"
#include "line.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid (or the 'L')
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window and ornament; far off: the masses
int SEED = 1;
double WX = 0, WZ = 0, WG = 180.1;   // where the mesh's origin (the landmark's anchor) stands in the world, and the ground's height there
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
// a box standing on a centre (u, v), its length l along the direction (du, dv), width w across, from y0 to y1
void obox(MeshBuilder& mb, double u, double v, double du, double dv, double l, double w, double y0, double y1, Col c, Col top) {
    const V3 a = H(du, dv) * (l / 2), b = H(-dv, du) * (w / 2), o = P(u, v, 0);
    V3 q[4] = {o - a - b, o + a - b, o + a + b, o - a + b};
    for (int k = 0; k < 4; k++) { V3 p0 = q[k], p1 = q[(k + 1) % 4]; face(mb, p0 + UP * y0, p1 + UP * y0, p1 + UP * y1, p0 + UP * y1, scale(c, 0.86 + 0.07 * (k % 2)), (p0 + p1) * 0.5 - o); }
    face(mb, q[0] + UP * y1, q[1] + UP * y1, q[2] + UP * y1, q[3] + UP * y1, top, UP);
}
// a slim upright post of square section w, centred at (u, v), from y0 to y1
void post(MeshBuilder& mb, double u, double v, double w, double y0, double y1, Col c) {
    const double h = w / 2;
    face(mb, P(u - h, v - h, y0), P(u + h, v - h, y0), P(u + h, v - h, y1), P(u - h, v - h, y1), scale(c, 0.92), S * -1.0);
    face(mb, P(u - h, v + h, y0), P(u + h, v + h, y0), P(u + h, v + h, y1), P(u - h, v + h, y1), scale(c, 0.86), S);
    face(mb, P(u - h, v - h, y0), P(u - h, v + h, y0), P(u - h, v + h, y1), P(u - h, v - h, y1), scale(c, 0.80), E * -1.0);
    face(mb, P(u + h, v - h, y0), P(u + h, v + h, y0), P(u + h, v + h, y1), P(u + h, v - h, y1), c, E);
}
// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building).
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
struct P2 { double u, v; };
// the wall from a to b, facing away from the point `in` (inside the building)
Wall wall_ab(P2 a, P2 b, P2 in) {
    double du = b.u - a.u, dv = b.v - a.v, l = m_sqrt(du * du + dv * dv);
    V3 t = H(du / l, dv / l), n = H(dv / l, -du / l);
    if (dot(n, H(a.u + b.u - 2 * in.u, a.v + b.v - 2 * in.v)) < 0) n = n * -1.0;
    return Wall{P(a.u, a.v, 0), t, n, l};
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
        double iv[96][2]; int k = 0;
        for (int j = 0; j < nh && k < 96; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].s1 > s0 && h[j].s0 < s1) { iv[k][0] = h[j].s0; iv[k][1] = h[j].s1; k++; }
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
// A window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark
Col glass(int i, int j, double share, Col base = Col{34, 38, 42, 255}) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.05 + 0.85 * t) * 255 : 255);
    return c;
}
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr up);
// far off only the glass, on the unbroken wall
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col bar, double b = 0.05) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, 0.04, g); return; }
    const double di = -in;
    face(mb, w.W(h.s0, h.y0, di), w.W(h.s1, h.y0, di), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), g, w.n);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s0, h.y1, 0), w.W(h.s0, h.y1, di), w.W(h.s0, h.y0, di), scale(wallc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, di), w.W(h.s1, h.y0, di), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y1, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), scale(wallc, 0.60), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s1, h.y0, 0), w.W(h.s1, h.y0, di), w.W(h.s0, h.y0, di), scale(wallc, 1.02), UP);
    if (b <= 0) return;
    const double d = di + 0.02;
    rect(mb, w, h.s0, h.s0 + b, h.y0, h.y1, d, bar); rect(mb, w, h.s1 - b, h.s1, h.y0, h.y1, d, bar);
    rect(mb, w, h.s0, h.s1, h.y0, h.y0 + b, d, bar); rect(mb, w, h.s0, h.s1, h.y1 - b, h.y1, d, bar);
    for (int i = 1; i < nc; i++) { double x = h.s0 + (h.s1 - h.s0) * i / nc; rect(mb, w, x - b * 0.6, x + b * 0.6, h.y0, h.y1, d, bar); }
    for (int j = 1; j < nr; j++) { double y = h.y0 + (h.y1 - h.y0) * j / nr; rect(mb, w, h.s0, h.s1, y - b * 0.6, y + b * 0.6, d, bar); }
}
// the wall's face round a round head: between the half circle (centre sc, springing ys, radius r) and the rectangle's top y1
void spandrels(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double y1, Col c, int seg = 8, double d = 0) {
    double hs[17], hy[17]; if (seg > 16) seg = 16;
    for (int i = 0; i <= seg; i++) { double a = PI * (1 - (double)i / seg); hs[i] = sc + r * m_cos(a); hy[i] = ys + r * m_sin(a); }
    for (int i = 0; i < seg / 2; i++) tri(mb, w.W(sc - r, y1, d), w.W(hs[i], hy[i], d), w.W(hs[i + 1], hy[i + 1], d), c, w.n);
    for (int i = seg / 2; i < seg; i++) tri(mb, w.W(sc + r, y1, d), w.W(hs[i], hy[i], d), w.W(hs[i + 1], hy[i + 1], d), c, w.n);
    tri(mb, w.W(sc - r, y1, d), w.W(hs[seg / 2], hy[seg / 2], d), w.W(sc + r, y1, d), c, w.n);
}
// a round-headed opening (sc +- r, from y0 up to its springing ys and its half-round head) left in a wall's face whose hole the
// caller ran up to ys + r: the spandrels round the head, the reveals and soffit `in` deep, and the fill behind (glass); far off
// only the fill on the unbroken face
void arch_in(MeshBuilder& mb, const Wall& w, double sc, double r, double y0, double ys, double in, Col wallc, Col fill, int seg = 8) {
    if (!CLOSE) { rect(mb, w, sc - r, sc + r, y0, ys + r * 0.7, 0.04, fill); return; }
    spandrels(mb, w, sc, r, ys, ys + r, wallc, seg);
    double hs[17], hy[17]; if (seg > 16) seg = 16;
    for (int i = 0; i <= seg; i++) { double a = PI * (1 - (double)i / seg); hs[i] = sc + r * m_cos(a); hy[i] = ys + r * m_sin(a); }
    for (int i = 0; i < seg; i++) {
        tri(mb, w.W(sc, ys, -in), w.W(hs[i], hy[i], -in), w.W(hs[i + 1], hy[i + 1], -in), fill, w.n);
        const double am = PI * (1 - (i + 0.5) / seg);
        face(mb, w.W(hs[i], hy[i], 0), w.W(hs[i + 1], hy[i + 1], 0), w.W(hs[i + 1], hy[i + 1], -in), w.W(hs[i], hy[i], -in), scale(wallc, 0.62 + 0.1 * m_sin(am)),
             w.t * -m_cos(am) + UP * -m_sin(am));
    }
    face(mb, w.W(sc - r, y0, -in), w.W(sc + r, y0, -in), w.W(sc + r, ys, -in), w.W(sc - r, ys, -in), fill, w.n);
    face(mb, w.W(sc - r, y0, 0), w.W(sc - r, ys, 0), w.W(sc - r, ys, -in), w.W(sc - r, y0, -in), scale(wallc, 0.76), w.t);
    face(mb, w.W(sc + r, y0, 0), w.W(sc + r, ys, 0), w.W(sc + r, ys, -in), w.W(sc + r, y0, -in), scale(wallc, 0.76), w.t * -1.0);
    face(mb, w.W(sc - r, y0, 0), w.W(sc + r, y0, 0), w.W(sc + r, y0, -in), w.W(sc - r, y0, -in), scale(wallc, 1.02), UP);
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
// ---- plans ----
double area(const P2* p, int n) { double a = 0; for (int i = 0; i < n; i++) { const P2 &q = p[i], &r = p[(i + 1) % n]; a += q.u * r.v - r.u * q.v; } return a / 2; }
// a level face over a simple plan (ear clipping), at height y
void lid(MeshBuilder& mb, const P2* p, int n, double y, Col c) {
    int id[64]; int m = n < 64 ? n : 64; for (int i = 0; i < m; i++) id[i] = i;
    const double sg = area(p, m) > 0 ? 1 : -1;
    auto cr = [&](P2 a, P2 b, P2 q) { return (b.u - a.u) * (q.v - a.v) - (b.v - a.v) * (q.u - a.u); };
    int guard = 0;
    while (m > 3 && guard++ < 400) {
        bool cut = false;
        for (int i = 0; i < m && !cut; i++) {
            const P2 a = p[id[(i + m - 1) % m]], b = p[id[i]], q = p[id[(i + 1) % m]];
            if (cr(a, b, q) * sg <= 1e-9) continue;
            bool inside = false;
            for (int j = 0; j < m && !inside; j++) {
                if (j == i || j == (i + 1) % m || j == (i + m - 1) % m) continue;
                const P2 t = p[id[j]];
                if (cr(a, b, t) * sg > 0 && cr(b, q, t) * sg > 0 && cr(q, a, t) * sg > 0) inside = true;
            }
            if (inside) continue;
            tri(mb, P(a.u, a.v, y), P(b.u, b.v, y), P(q.u, q.v, y), c, UP);
            for (int j = i; j + 1 < m; j++) id[j] = id[j + 1];
            m--; cut = true;
        }
        if (!cut) break;
    }
    if (m == 3) tri(mb, P(p[id[0]].u, p[id[0]].v, y), P(p[id[1]].u, p[id[1]].v, y), P(p[id[2]].u, p[id[2]].v, y), c, UP);
}
P2 out_n(const P2* p, int n, int i) {
    const P2 a = p[i], b = p[(i + 1) % n]; const double du = b.u - a.u, dv = b.v - a.v, l = m_sqrt(du * du + dv * dv);
    P2 q{dv / l, -du / l}; const double sg = area(p, n) > 0 ? 1 : -1;
    return P2{q.u * sg, q.v * sg};
}
P2 grow(const P2* p, int n, int i, double d) {
    const P2 a = out_n(p, n, (i + n - 1) % n), b = out_n(p, n, i);
    double mu = a.u + b.u, mv = a.v + b.v, ml = m_sqrt(mu * mu + mv * mv);
    if (ml < 1e-6) return P2{p[i].u + a.u * d, p[i].v + a.v * d};
    mu /= ml; mv /= ml; const double k = d / m_max(0.25, mu * a.u + mv * a.v);
    return P2{p[i].u + mu * k, p[i].v + mv * k};
}
// a band round a closed plan: a profile of points (y up, d out of the wall), its faces swept round with mitred corners;
// `open`: leave out the edge from the last corner back to the first
void band(MeshBuilder& mb, const P2* p, int n, const double* py, const double* pd, int np, Col c, bool open = false) {
    for (int j = 0; j + 1 < np; j++) {
        const double dy = py[j + 1] - py[j], dd = pd[j + 1] - pd[j];
        const Col cj = dy > 1e-6 ? (dd > 0.05 ? scale(c, 0.82) : c) : dd > 0 ? scale(c, 0.62) : scale(c, 1.06);
        for (int i = 0; i < n - (open ? 1 : 0); i++) {
            const int k = (i + 1) % n;
            const P2 a0 = grow(p, n, i, pd[j]), b0 = grow(p, n, k, pd[j]), a1 = grow(p, n, i, pd[j + 1]), b1 = grow(p, n, k, pd[j + 1]), nn = out_n(p, n, i);
            face(mb, P(a0.u, a0.v, py[j]), P(b0.u, b0.v, py[j]), P(b1.u, b1.v, py[j + 1]), P(a1.u, a1.v, py[j + 1]), cj, H(nn.u, nn.v) * dy + UP * -dd);
        }
    }
}
// an urn on a pedestal, its foot at (u, v, y)
void urn(MeshBuilder& mb, double u, double v, double y, double s, Col c) {
    if (!CLOSE) return;
    box(mb, u - 0.32 * s, u + 0.32 * s, v - 0.32 * s, v + 0.32 * s, y, y + 0.35 * s, c, c);
    const double rr[7] = {0.18 * s, 0.30 * s, 0.38 * s, 0.30 * s, 0.16 * s, 0.22 * s, 0.0}, yy[7] = {y + 0.35 * s, y + 0.55 * s, y + 0.85 * s, y + 1.15 * s, y + 1.3 * s, y + 1.42 * s, y + 1.62 * s};
    lathe(mb, u, v, rr, yy, 7, 8, c);
}
const Col BULB = rgb(0.98, 0.93, 0.78, 0.0);
}   // namespace

// ============================================================================================================================
// The Wilson shops and yard
// ============================================================================================================================
namespace {
// The frame: v runs along the main line (south), u across it (east), its origin the record's point in the middle of the shop's
// plan. Plans are written in the yard's own figures (data/wilson_yard_1950.json's design): u east of our track 4's line at
// s = 20200, d north along it; the model's v is -(d - D0).
const double U0 = 19.8, D0 = 7.0;
V3 Q(double u, double d, double y) { return P(u - U0, D0 - d, y); }
P2 q2(double u, double d) { return P2{u - U0, D0 - d}; }
const double RAIL = 186.37;     // the main line's rails here, and the upper level's: above the sea (route_profile)
const double BED = 180.47;      // the lower yard's rails (tools/wilson_yard.py: the median of the ground under it, plus 0.45)
double DECK = 6.3;              // the upper level's rails over the anchor's ground (set from WG)
// the shop's plan (u, d): its west wall 3.5 to 4.9 m clear of track 4, north to Sunnyside Avenue; its south-east side on a curve
// of 41.5 m about (-6.5, -29.8), 3.5 m inside the ramp's west track
const double SW_U = 5.3, SE_U = 34.3, SN_D = 72.0, SS_D = -58.0, ARC_U = -6.5, ARC_D = -29.8, ARC_R = 41.5;
const double OFF_D = -44.0;     // the office block: from the south end to here
const Col BRICK = K(0.52, 0.31, 0.24), BRICK_D = K(0.44, 0.27, 0.21), STONE = K(0.72, 0.68, 0.60), SASH = K(0.30, 0.31, 0.28), ROOF = K(0.27, 0.26, 0.25),
          ROOF2 = K(0.33, 0.31, 0.29), SKYG = K(0.42, 0.47, 0.50), DARK = K(0.07, 0.07, 0.07), STEEL = K(0.27, 0.21, 0.17), CONC = K(0.62, 0.60, 0.55),
          TIMBER = K(0.40, 0.33, 0.25), AWN = K(0.38, 0.44, 0.33), CARG = K(0.24, 0.30, 0.22), CARR = K(0.20, 0.19, 0.18), CARW = K(0.20, 0.17, 0.12);
int WSEQ = 0;
// where the curved side stands at d (its u)
double arc_u(double d) { const double dd = d - ARC_D; return ARC_U + m_sqrt(m_max(ARC_R * ARC_R - dd * dd, 0.0)); }
// the shop's plan as a polygon (model frame), its curved side in n steps
int shop_plan(P2* p, double d_south, int n) {
    int k = 0;
    p[k++] = q2(SW_U, SN_D); p[k++] = q2(SE_U, SN_D);
    const double d_e = ARC_D - m_sqrt(m_max(ARC_R * ARC_R - (SE_U - ARC_U) * (SE_U - ARC_U), 0.0));      // where the east wall meets the curve
    p[k++] = q2(SE_U, d_e);
    for (int i = 1; i <= n; i++) { const double d = d_e + (d_south - d_e) * i / n; p[k++] = q2(arc_u(d), d); }
    p[k++] = q2(SW_U, d_south);
    return k;
}
// a wall of the shop between two points of its plan (model frame): brick, piers to each bay of about `bay` metres, two tiers
// of factory sash (the lower trackside sash and the upper windows: chicago-l.org, of the 1960 alterations), from the deck to
// the eaves `top`; below the deck the substructure's piers and openings
void shop_wall(MeshBuilder& mb, P2 a, P2 b, P2 in, double top, double bay, int doors = 0, const double* dcs = nullptr) {
    Wall w = wall_ab(a, b, in); const int nb = (int)m_max(1.0, m_floor(w.len / bay + 0.5)); const double bw = w.len / nb; const int id = WSEQ++;
    const double lo0 = DECK + 0.9, lo1 = DECK + 5.0, up0 = DECK + 5.6, up1 = top - 1.0;
    if (!CLOSE) {      // far off: the wall, the two tiers of windows, the dark openings under the deck
        rect(mb, w, 0, w.len, FY, top, 0, BRICK);
        for (int i = 0; i < nb; i++) {
            const double s = (i + 0.5) * bw; bool door = false;
            for (int k = 0; k < doors; k++) if (m_abs(s - dcs[k]) < bw * 0.6) door = true;
            if (door) continue;
            rect(mb, w, s - bw * 0.34, s + bw * 0.34, lo0, lo1, 0.05, glass(id, i, 0.25, K(0.20, 0.22, 0.23)));
            rect(mb, w, s - bw * 0.34, s + bw * 0.34, up0, up1, 0.05, glass(id, i + 50, 0.25, K(0.20, 0.22, 0.23)));
            rect(mb, w, s - bw * 0.30, s + bw * 0.30, 0.0, DECK - 1.2, 0.05, DARK);
        }
        for (int k = 0; k < doors; k++) rect(mb, w, dcs[k] - 2.3, dcs[k] + 2.3, DECK - 0.35, DECK + 5.4, 0.05, K(0.09, 0.08, 0.08));
        return;
    }
    Hole h[96]; int nh = 0; int kind[96];
    for (int i = 0; i < nb && nh < 90; i++) {
        const double s = (i + 0.5) * bw; bool door = false;
        for (int k = 0; k < doors; k++) if (m_abs(s - dcs[k]) < bw * 0.6) door = true;
        if (door) continue;
        h[nh] = Hole{s - bw * 0.34, s + bw * 0.34, lo0, lo1}; kind[nh++] = 0;
        h[nh] = Hole{s - bw * 0.34, s + bw * 0.34, up0, up1}; kind[nh++] = 1;
        // below the deck: an opening into the dark under the shop, a pier between each
        h[nh] = Hole{s - bw * 0.30, s + bw * 0.30, 0.0, DECK - 1.2}; kind[nh++] = 2;
    }
    for (int k = 0; k < doors && nh < 96; k++) { h[nh] = Hole{dcs[k] - 2.3, dcs[k] + 2.3, DECK - 0.35, DECK + 5.4}; kind[nh++] = 3; }
    holed(mb, w, 0, w.len, FY, top, h, nh, BRICK);
    for (int i = 0; i < nh; i++) {
        if (kind[i] == 2) { window(mb, w, h[i], 1.2, 1, 1, DARK, BRICK_D, DARK, 0.0); continue; }
        if (kind[i] == 3) { window(mb, w, h[i], 0.6, 1, 1, K(0.09, 0.08, 0.08), BRICK, DARK, 0.0); continue; }
        window(mb, w, h[i], 0.18, kind[i] ? 3 : 4, kind[i] ? 2 : 4, glass(id * 41 + i, kind[i], 0.25, K(0.25, 0.27, 0.27)), BRICK, SASH, 0.045);
        rect(mb, w, h[i].s0 - 0.06, h[i].s1 + 0.06, h[i].y0 - 0.16, h[i].y0, 0.05, STONE);          // the sill
        block(mb, w, h[i].s0 - 0.14, h[i].s1 + 0.14, h[i].y1, h[i].y1 + 0.34, 0, 0.05, BRICK_D, false);   // a soldier course over it [ASSUMED]
    }
    block(mb, w, 0, w.len, lo1 + 0.12, lo1 + 0.3, 0, 0.07, STONE);       // a stone belt between the two tiers of sash [ASSUMED]
    for (int i = 0; i <= nb; i++) {
        const double s = i * bw;
        block(mb, w, m_max(0.0, s - 0.32), m_min(w.len, s + 0.32), FY, top - 0.45, 0, 0.2, scale(BRICK, 1.05), false);
        block(mb, w, m_max(0.0, s - 0.42), m_min(w.len, s + 0.42), top - 1.0, top - 0.45, 0, 0.3, scale(BRICK, 1.1));          // its corbelled cap
        block(mb, w, m_max(0.0, s - 0.40), m_min(w.len, s + 0.40), DECK - 1.2, DECK - 0.9, 0, 0.28, STONE);                     // a stone impost at the deck
        if (i % 4 == 2 && i < nb) block(mb, w, s + 0.4, s + 0.52, 0.0, top - 0.3, 0.2, 0.32, K(0.22, 0.23, 0.22), false);     // a downpipe
    }
    // the deck's line: a stone band at the floor; the corbelled cornice at the eaves
    block(mb, w, 0, w.len, DECK - 0.35, DECK + 0.05, 0, 0.26, STONE);
    block(mb, w, 0, w.len, top - 0.45, top - 0.2, 0, 0.3, scale(BRICK, 1.1)); block(mb, w, 0, w.len, top - 0.2, top, 0, 0.45, scale(BRICK, 1.15));
}
// a steel stack (a pipe), its foot at y0, to y1
void stack(MeshBuilder& mb, double u, double v, double r, double y0, double y1, Col c) {
    smoke_from(P(u, v, y1), r, SMOKE_WORKS);
    const double rr[5] = {r * 1.2, r * 1.05, r, r, r * 1.1}, yy[5] = {y0, y0 + 1.0, y0 + 2.0, y1 - 0.5, y1};
    if (!CLOSE) { const double r2[2] = {r * 1.1, r}, y2[2] = {y0, y1}; lathe(mb, u, v, r2, y2, 2, 5, c); return; }
    lathe(mb, u, v, rr, yy, 5, 10, c);
}
// an old wooden 'L' car standing on a track, its middle at (u, v) of the model frame, along (du, dv), its rails at y
void wood_car(MeshBuilder& mb, double u, double v, double du, double dv, double y, int k) {
    const double L = 14.0, Wd = 2.62, f = y + 1.0, wl = f + 1.05, wt = f + 2.0, ev = f + 2.55, cl = f + 3.0;
    const Col body = k % 3 == 0 ? CARR : CARG;
    obox(mb, u, v, du, dv, L, Wd, f, ev, body, body);
    obox(mb, u, v, du, dv, L - 1.6, Wd * 0.55, ev, cl, scale(body, 0.8), ROOF);                       // the clerestory
    obox(mb, u, v, du, dv, L + 0.2, Wd + 0.2, ev - 0.06, ev + 0.08, ROOF, ROOF);                      // the roof's eaves
    obox(mb, u, v, du, dv, L - 3.0, 1.9, y + 0.12, f, CARW, CARW);                                     // trucks and underframe
    if (!CLOSE) return;
    const V3 a = H(du, dv), b = H(-dv, du);
    for (int sd = -1; sd <= 1; sd += 2) {
        Wall w{P(u, v, 0) + b * (sd * (Wd / 2 + 0.01)) - a * (L / 2), a, b * (double)sd, L};
        if (sd < 0) { w.o = P(u, v, 0) - b * (Wd / 2 + 0.01) + a * (L / 2); w.t = a * -1.0; }
        for (int i = 0; i < 11; i++) {      // its side windows, dark: the car is stored
            const double s = 1.6 + i * 1.0; rect(mb, w, s, s + 0.72, wl, wt, 0.0, K(0.10, 0.11, 0.11));
        }
    }
}
// a lamp on a post: a bulb under a dish reflector, lit when it is dark
void yard_lamp(MeshBuilder& mb, double u, double v, double y0, double h) {
    post(mb, u, v, 0.16, y0, y0 + h, K(0.20, 0.19, 0.17));
    if (!CLOSE) return;
    box(mb, u - 0.05, u + 0.05, v - 0.05, v + 0.9, y0 + h - 0.1, y0 + h, K(0.20, 0.19, 0.17), K(0.20, 0.19, 0.17));
    const double rr[3] = {0.0, 0.42, 0.40}, yy[3] = {y0 + h + 0.05, y0 + h - 0.05, y0 + h - 0.22};
    lathe(mb, u, v + 0.9, rr, yy, 3, 8, K(0.18, 0.30, 0.22));
    box(mb, u - 0.12, u + 0.12, v + 0.78, v + 1.02, y0 + h - 0.42, y0 + h - 0.2, BULB, BULB);
}
void wilson_shops(MeshBuilder& mb) {
    DECK = RAIL - WG;
    const double TOP = DECK + 9.2, RIDGE = DECK + 11.0, MON = RIDGE + 1.9, RU = (SW_U + SE_U) / 2;      // the shop's eaves and ridge, its monitor's roof
    const P2 in = q2(RU, 10.0);
    // ---- the shop: its west wall along the main line, the north end with the four tracks' doors, the east wall and the curved side ----
    const double OFF_TOP = DECK + 15.0;      // the office storeys' roof
    {
        Wall wn = wall_ab(q2(SW_U, SN_D), q2(SE_U, SN_D), in);
        double dcs[4]; for (int k = 0; k < 4; k++) dcs[k] = (12.0 + 6.0 * k) - SW_U;      // the doors, on the four tracks
        shop_wall(mb, q2(SW_U, SN_D), q2(SE_U, SN_D), in, TOP, 4.0, 4, dcs);
        // its gable: up to the ridge, the monitor's end
        {
            tri(mb, wn.W(0, TOP), wn.W(wn.len, TOP), wn.W(RU - SW_U, RIDGE), BRICK, wn.n);
            face(mb, wn.W(RU - SW_U - 3.0, RIDGE - 0.6), wn.W(RU - SW_U + 3.0, RIDGE - 0.6), wn.W(RU - SW_U + 3.0, MON - 0.3), wn.W(RU - SW_U - 3.0, MON - 0.3), BRICK, wn.n);
        }
        if (CLOSE) for (int k = 0; k < 4; k++) {       // a lintel over each door; inside, a lamp hanging over the track (lit when the shop works)
            block(mb, wn, dcs[k] - 2.6, dcs[k] + 2.6, DECK + 5.4, DECK + 5.9, 0, 0.18, STONE);
            const V3 lp = wn.W(dcs[k], DECK + 5.0, -0.9);
            const V3 q = lp - C; box(mb, dot(q, E) - 0.18, dot(q, E) + 0.18, dot(q, S) - 0.18, dot(q, S) + 0.18, DECK + 4.7, DECK + 4.95, rgb(0.95, 0.9, 0.72, 0.12), rgb(0.95, 0.9, 0.72, 0.12));
        }
    }
    shop_wall(mb, q2(SW_U, OFF_D), q2(SW_U, SN_D), in, TOP, 3.9);                         // west, along the main line
    P2 pl[24]; const int np = shop_plan(pl, OFF_D, 4);
    shop_wall(mb, pl[1], pl[2], in, TOP, 3.9);                                             // east
    for (int i = 2; i + 1 < np - 1; i++) shop_wall(mb, pl[i], pl[i + 1], in, TOP, 3.9);    // the curve, to the office block
    // ---- the roof: a low gable each side of the monitor, from the eaves; over the curve the east slope comes down to it ----
    {
        const double dm0 = OFF_D + 2.0, dm1 = SN_D - 2.0, mw = 3.0;
        const double D_E = ARC_D - m_sqrt(m_max(ARC_R * ARC_R - (SE_U - ARC_U) * (SE_U - ARC_U), 0.0));      // where the east wall meets the curve
        const int nseg = 12;
        for (int i = 0; i < nseg; i++) {
            const double da = OFF_D + (SN_D - OFF_D) * i / nseg, db = OFF_D + (SN_D - OFF_D) * (i + 1) / nseg;
            const double ea = da >= D_E ? SE_U : arc_u(da), eb = db >= D_E ? SE_U : arc_u(db);      // the east wall, or the curve south of it
            face(mb, Q(SW_U - 0.3, da, TOP), Q(SW_U - 0.3, db, TOP), Q(RU, db, RIDGE), Q(RU, da, RIDGE), i % 2 ? ROOF : ROOF2, H(-1, 0) * 0.3 + UP);
            face(mb, Q(RU, da, RIDGE), Q(RU, db, RIDGE), Q(eb + 0.3, db, TOP), Q(ea + 0.3, da, TOP), i % 2 ? ROOF2 : ROOF, H(1, 0) * 0.3 + UP);
        }
        // the monitor along the ridge: glazed upright sides (the shop's daylight), its own low roof
        const int nm = CLOSE ? 14 : 4;
        for (int i = 0; i < nm; i++) {
            const double da = dm0 + (dm1 - dm0) * i / nm, db = dm0 + (dm1 - dm0) * (i + 1) / nm;
            for (int sd = -1; sd <= 1; sd += 2) {
                const Col g = CLOSE ? glass(900 + i, sd, 0.3, SKYG) : SKYG;
                face(mb, Q(RU + sd * mw, da, RIDGE - 0.35), Q(RU + sd * mw, db, RIDGE - 0.35), Q(RU + sd * mw, db, MON - 0.25), Q(RU + sd * mw, da, MON - 0.25), g, H((double)sd, 0));
                face(mb, Q(RU + sd * (mw + 0.35), da, MON - 0.3), Q(RU + sd * (mw + 0.35), db, MON - 0.3), Q(RU, db, MON), Q(RU, da, MON), ROOF, H(sd * 0.3, 0) + UP);
                if (CLOSE) for (int k = 1; k < 4; k++) { const double d = da + (db - da) * k / 4; face(mb, Q(RU + sd * (mw + 0.02), d - 0.05, RIDGE - 0.35), Q(RU + sd * (mw + 0.02), d + 0.05, RIDGE - 0.35), Q(RU + sd * (mw + 0.02), d + 0.05, MON - 0.25), Q(RU + sd * (mw + 0.02), d - 0.05, MON - 0.25), SASH, H((double)sd, 0)); }
            }
        }
        for (int e = 0; e < 2; e++) {      // the monitor's ends
            const double d = e ? dm1 : dm0;
            face(mb, Q(RU - mw, d, RIDGE - 0.4), Q(RU + mw, d, RIDGE - 0.4), Q(RU + mw, d, MON - 0.25), Q(RU - mw, d, MON - 0.25), BRICK_D, H(0, e ? -1.0 : 1.0));
            tri(mb, Q(RU - mw - 0.35, d, MON - 0.3), Q(RU + mw + 0.35, d, MON - 0.3), Q(RU, d, MON), BRICK_D, H(0, e ? -1.0 : 1.0));
        }
        // round ventilators along the monitor's roof, over the pits [ASSUMED: usual on car shops of the time]
        if (CLOSE) for (int k = 0; k < 8; k++) {
            const double d = dm0 + 6.0 + k * (dm1 - dm0 - 12.0) / 7.0; const P2 c = q2(RU, d);
            const double rr[6] = {0.32, 0.32, 0.55, 0.62, 0.45, 0.0}, yy[6] = {MON - 0.1, MON + 0.5, MON + 0.75, MON + 1.05, MON + 1.3, MON + 1.42};
            lathe(mb, c.u, c.v, rr, yy, 6, 8, K(0.36, 0.37, 0.36));
        }
        // small chimneys along the ridge (the shop's stoves: the photographs of the 1910s and 1940s)
        if (CLOSE) for (int k = 0; k < 5; k++) { const double d = OFF_D + 14.0 + k * 22.0; box(mb, RU - 4.6 - U0 - 0.45, RU - 4.6 - U0 + 0.45, D0 - d - 0.45, D0 - d + 0.45, RIDGE - 1.0, RIDGE + 1.6, BRICK_D, K(0.15, 0.14, 0.13)); if (k % 3 == 1) smoke_from(P(RU - 4.6 - U0, D0 - d, RIDGE + 1.6), 0.38, SMOKE_HOUSE); }
    }
    // ---- the office block over the south end: three storeys, the main line's corner rounded ----
    {
        const double rc = 3.2;      // the rounded corner's radius
        P2 ob[16]; int n = 0;
        ob[n++] = q2(SW_U, OFF_D);
        for (int i = 0; i <= 3; i++) { const double d = OFF_D + (SS_D - OFF_D) * i / 3.0; ob[n++] = q2(arc_u(d), d); }      // the curved east side
        ob[n++] = q2(SW_U + rc, SS_D);
        for (int i = 1; i < 4; i++) { const double a = PI / 2 * i / 4; ob[n++] = q2(SW_U + rc - rc * m_sin(a), SS_D + rc - rc * m_cos(a)); }
        ob[n++] = q2(SW_U, SS_D + rc);
        // its walls: brick, windows in pairs on its three floors over the shop floor; the shop's floor at the deck has a door
        const P2 oin = q2(14.0, -51.0);
        for (int i = 0; i < n; i++) {
            const P2 a = ob[i], b = ob[(i + 1) % n]; Wall w = wall_ab(a, b, oin);
            if (w.len < 0.5) continue;
            if (i == 0) continue;                                         // (the side towards the shop: the shop's roof meets it)
            const int nb = w.len < 3.0 ? 0 : (int)m_max(1.0, m_floor(w.len / 3.4 + 0.3)); const double bw = nb ? w.len / nb : w.len; const int id = WSEQ++;
            if (!CLOSE) { rect(mb, w, 0, w.len, FY, OFF_TOP, 0, BRICK); for (int f = 1; f < 4; f++) for (int j = 0; j < nb; j++) rect(mb, w, (j + 0.2) * bw, (j + 0.8) * bw, DECK + 4.6 + (f - 1) * 3.5 + 0.9, DECK + 4.6 + (f - 1) * 3.5 + 2.6, 0.05, glass(id, f * 7 + j, 0.55)); continue; }
            Hole h[48]; int nh = 0;
            for (int j = 0; j < nb && nh < 44; j++) {
                const double s = (j + 0.5) * bw;
                for (int f = 1; f < 4; f++) h[nh++] = Hole{s - bw * 0.32, s + bw * 0.32, DECK + 4.6 + (f - 1) * 3.5 + 0.9, DECK + 4.6 + (f - 1) * 3.5 + 2.7};
                h[nh++] = (i == 4 && j == nb / 2) ? Hole{s - 2.2, s + 2.2, DECK - 0.35, DECK + 4.0} : Hole{s - bw * 0.3, s + bw * 0.3, DECK + 1.0, DECK + 3.6};
                h[nh++] = Hole{s - bw * 0.30, s + bw * 0.30, 0.0, DECK - 1.2};
            }
            holed(mb, w, 0, w.len, FY, OFF_TOP, h, nh, BRICK);
            for (int j = 0; j < nh; j++) {
                if (h[j].y1 <= DECK - 1.0) { window(mb, w, h[j], 1.2, 1, 1, DARK, BRICK_D, DARK, 0.0); continue; }
                if (h[j].s1 - h[j].s0 > 4.0) { window(mb, w, h[j], 0.5, 1, 1, K(0.10, 0.09, 0.08), BRICK, DARK, 0.0); continue; }
                const bool office = h[j].y0 > DECK + 4.0;
                window(mb, w, h[j], 0.2, 2, office ? 2 : 3, glass(id * 53 + j, 3, office ? 0.6 : 0.2, office ? K(0.18, 0.19, 0.20) : K(0.25, 0.27, 0.27)), BRICK, K(0.70, 0.68, 0.62), 0.05);
                rect(mb, w, h[j].s0 - 0.06, h[j].s1 + 0.06, h[j].y0 - 0.16, h[j].y0, 0.05, STONE);
                if (office) {      // a striped awning over the office windows in summer
                    const double y = h[j].y1 + 0.05;
                    face(mb, w.W(h[j].s0 - 0.05, y, 0.02), w.W(h[j].s1 + 0.05, y, 0.02), w.W(h[j].s1 + 0.05, y - 0.7, 0.75), w.W(h[j].s0 - 0.05, y - 0.7, 0.75), AWN, w.n + UP);
                }
            }
            for (int j = 0; j <= nb; j++) { const double s = j * bw; block(mb, w, m_max(0.0, s - 0.3), m_min(w.len, s + 0.3), FY, OFF_TOP - 0.8, 0, 0.16, scale(BRICK, 1.05), false); }
            block(mb, w, 0, w.len, DECK - 0.35, DECK + 0.05, 0, 0.26, STONE);
            block(mb, w, 0, w.len, DECK + 4.45, DECK + 4.65, 0, 0.12, STONE);
        }
        // the cornice and parapet round it, the flat roof
        const double py[6] = {OFF_TOP - 0.8, OFF_TOP - 0.55, OFF_TOP - 0.35, OFF_TOP + 0.6, OFF_TOP + 0.6, OFF_TOP + 0.75}, pd[6] = {0, 0.25, 0.55, 0.55, 0.0, 0.0};
        band(mb, ob, n, py, pd, CLOSE ? 6 : 4, scale(BRICK, 1.08));
        lid(mb, ob, n, OFF_TOP + 0.1, ROOF);
        // the stack over the boiler (a steel pipe beside the office storeys: photographs of the 1910s and 1940s) [its height ESTIMATED]
        const P2 sk = q2(21.5, -42.0); stack(mb, sk.u, sk.v, 0.55, RIDGE - 1.0, DECK + 27.0, K(0.17, 0.16, 0.15));
        if (CLOSE) { const P2 c2 = q2(13.0, -50.0); box(mb, c2.u - 0.6, c2.u + 0.6, c2.v - 0.4, c2.v + 0.4, OFF_TOP, OFF_TOP + 1.8, BRICK_D, K(0.15, 0.14, 0.13)); smoke_from(P(c2.u, c2.v, OFF_TOP + 1.8), 0.40, SMOKE_HOUSE); }
    }
    // the shop's floor between the tracks (the tracks' own decks are the world's), and its underside over the dark below
    {
        P2 fp[24]; const int nf = shop_plan(fp, SS_D, 6);
        lid(mb, fp, nf, DECK - 0.95, K(0.10, 0.10, 0.10));
    }
    // ---- Lower Wilson: its two platforms, closed since 1 August 1949 (plans from the yard's tracks: data/wilson_yard_1950.json) ----
    {
        const double py = BED - WG + 0.95;      // car-floor height over the yard's rails
        const P2 isl[8] = {{-13.42, -179.15}, {-14.12, -197.13}, {-14.82, -215.12}, {-15.52, -233.11}, {-12.53, -233.22}, {-11.82, -215.24}, {-11.12, -197.25}, {-10.42, -179.26}};
        const P2 sid[8] = {{-1.46, -139.59}, {-2.14, -156.9}, {-2.82, -174.22}, {-3.49, -191.54}, {-1.09, -191.64}, {-0.42, -174.32}, {0.26, -157.0}, {0.94, -139.68}};
        for (int k = 0; k < 2; k++) {
            const P2* pp = k ? sid : isl;
            const double sy[3] = {FY, py - 0.06, py}, sdd[3] = {-0.25, -0.25, 0.0};
            band(mb, pp, 8, sy, sdd, 3, k ? CONC : K(0.55, 0.53, 0.49));
            lid(mb, pp, 8, py, k ? K(0.47, 0.42, 0.36) : K(0.45, 0.41, 0.35));
            if (CLOSE) {     // a timber canopy over the middle of each, on posts
                const P2 a = pp[1], b = pp[2], c2 = pp[5], d2 = pp[6];
                const double cu = (a.u + b.u + c2.u + d2.u) / 4, cv = (a.v + b.v + c2.v + d2.v) / 4, du = (b.u - a.u), dv = (b.v - a.v), l = m_sqrt(du * du + dv * dv);
                const double ex = du / l, ev = dv / l, hl = l * 0.4, hw = 1.7;
                obox(mb, cu, cv, ex, ev, l * 0.8, 0.3, py + 2.75, py + 3.0, TIMBER, TIMBER);                              // the ridge beam
                for (int sd = -1; sd <= 1; sd += 2) {                                                                      // the two slopes, falling outwards
                    const V3 a0 = P(cu - ex * hl, cv - ev * hl, py + 3.35), a1 = P(cu + ex * hl, cv + ev * hl, py + 3.35);
                    const V3 off = H(-ev, ex) * (sd * hw), down = UP * -0.55;
                    face(mb, a0, a1, a1 + off + down, a0 + off + down, K(0.30, 0.29, 0.27), UP + off);
                    face(mb, a0 + UP * -0.12, a1 + UP * -0.12, a1 + off + down + UP * -0.12, a0 + off + down + UP * -0.12, K(0.22, 0.19, 0.15), UP * -1.0 - off);
                }
                for (int j = -2; j <= 2; j++) post(mb, cu + ex * j * l * 0.18, cv + ev * j * l * 0.18, 0.18, py, py + 3.0, TIMBER);
                for (int j = -2; j <= 2; j += 2) { const V3 q = P(cu + ex * j * l * 0.18, cv + ev * j * l * 0.18, 0); box(mb, dot(q - C, E) - 0.1, dot(q - C, E) + 0.1, dot(q - C, S) - 0.1, dot(q - C, S) + 0.1, py + 2.45, py + 2.7, K(0.62, 0.62, 0.58), K(0.62, 0.62, 0.58)); }      // its lamps, dark since the station closed [ASSUMED]
            }
        }
    }
    // ---- the yard's lamps ----
    {
        const P2 lp[6] = {{20.2, 67.0}, {24.2, 7.0}, {25.2, -43.0}, {4.2, -98.0}, {1.7, -143.0}, {-5.8, -193.0}};
        for (int k = 0; k < 6; k++) yard_lamp(mb, lp[k].u, lp[k].v, BED - WG - 0.45, 7.5);
    }
    // ---- old wooden cars on the upper storage tracks (out of service: the 1910s-1960s photographs show them there) [ASSUMED which and where] ----
    {
        const double du = 0.0, dv = 1.0;      // along the tracks (the model's v)
        wood_car(mb, 28.3, 21.0, du, dv, DECK, 0); wood_car(mb, 28.3, 5.5, du, dv, DECK, 1);
        wood_car(mb, 32.5, 4.0, du, dv, DECK, 2); wood_car(mb, 32.5, -11.5, du, dv, DECK, 3);
    }
    // ---- a laid-up train of four wooden cars at Lower Wilson's middle track, two more on its west track: the morning's Evanston
    // Express trains laid up here until the evening rush (docs/CTA_ROUTES_1950.md) [ASSUMED which cars, and that they stand there all day] ----
    {
        const double y = BED - WG, du = -0.039, dv = -0.9992;
        const P2 t2[4] = {{-7.45, -144.35}, {-8.02, -158.94}, {-8.59, -173.53}, {-9.16, -188.12}}, t3[2] = {{-16.34, -213.06}, {-16.91, -227.65}};
        for (int k = 0; k < 4; k++) wood_car(mb, t2[k].u, t2[k].v, du, dv, y, 1 + (k == 2));
        for (int k = 0; k < 2; k++) wood_car(mb, t3[k].u, t3[k].v, du, dv, y, 1);
    }
}
}   // namespace

// ============================================================================================================================
// The Sheridan Plaza Hotel
// ============================================================================================================================
namespace {
// The frame: u east and v south along Sheridan Road and Wilson Avenue (1.1 degrees off the map's grid, as the site's outline on
// OpenStreetMap lies), its origin the record's point in the middle of the site. The site 68 by 40.5 m (the nomination's
// "about 225 by 130 feet"): Sheridan Road's front at u = -34, Wilson Avenue's at v = +20.5, the alley at v = -20.
const double HB = 5.4, HT = 10.5, HFL = 3.05, HROOF = HT + 10 * HFL, HPAR = HROOF + 1.3;      // the second floor, the base's top, a floor, the roof, the parapet
double hfl(int k) { return HT + (k - 3) * HFL; }                                               // the floor of storey k (3 to 12)
const double SW0 = -34.0, SW1 = -14.0, SM0 = -1.0, SM1 = 16.0, SE1 = 34.0, SN = -20.0, SS = 20.5, SC = -4.0;   // the wings (u), the site's ends, the alley range's south face
const double F0 = 16.3, F1 = 34.0, FN = -1.5, FS = 17.5;                                       // the six-flat at the south-east corner
const Col HBRICK = K(0.55, 0.40, 0.30), HCOMMON = K(0.50, 0.39, 0.32), TCW = K(0.90, 0.88, 0.82), TCD = K(0.80, 0.78, 0.72), HSASH = K(0.84, 0.82, 0.76),
          HROOFC = K(0.28, 0.27, 0.26), VAULT = K(0.36, 0.45, 0.41), FLATB = K(0.50, 0.29, 0.22), SIGNF = K(0.14, 0.16, 0.15), SHOPG = K(0.16, 0.16, 0.15);
int HSEQ = 0;
Col shop_glass(int i) { double f = hash2(SEED * 31 + i, 17); Col c = scale(SHOPG, 0.9 + 0.2 * f); c.a = (u8)((0.02 + 0.10 * f) * 255); return c; }
// a slender pinnacle (one of the "rockets" on the towers' roof line) standing at (u, v) from y [ASSUMED still there in 1950]
void pinnacle(MeshBuilder& mb, double u, double v, double y, double h, Col c) {
    if (!CLOSE) { const double rr[2] = {0.3, 0.0}, yy[2] = {y, y + h}; lathe(mb, u, v, rr, yy, 2, 4, c); return; }
    box(mb, u - 0.28, u + 0.28, v - 0.28, v + 0.28, y, y + 0.7, c, c);
    const double rr[4] = {0.22, 0.18, 0.08, 0.0}, yy[4] = {y + 0.7, y + 0.5 * h, y + 0.85 * h, y + h};
    lathe(mb, u, v, rr, yy, 4, 6, c);
}
// the rooms' windows in a wall from storey 3 to 12, a bay to about `bay` metres between s0 and s1; `tc`: a terra-cotta "tower"
// (piers between the bays, arched heads on the third floor, rich spandrels at the top); `street`: balustrades at the eleventh
void tower_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double bay, bool tc, bool street, Col brick) {
    const double L = s1 - s0; const int nb = (int)m_max(1.0, m_floor(L / bay + 0.5)); const double bw = L / nb; const int id = HSEQ++;
    const Col wallc = tc ? TCD : brick;
    if (!CLOSE) {      // far off: the wall, a band of glass to each floor, the towers' piers
        rect(mb, w, s0, s1, HT - 0.2, HPAR, 0, brick);
        for (int k = 3; k <= 12; k++) for (int j = 0; j < nb; j++) {      // each window as near by, so that the wall reads the same at the change
            const double sc = s0 + (j + 0.5) * bw, hw = m_min(0.68, bw * 0.3);
            rect(mb, w, sc - hw, sc + hw, hfl(k) + 0.85, hfl(k) + (tc && k == 3 ? 2.35 : 2.75), 0.06, glass(id * 61 + (k - 3) * nb + j, k, 0.55, K(0.20, 0.22, 0.23)));
        }
        if (tc) for (int j = 0; j <= nb; j++) { const double x = s0 + j * bw; rect(mb, w, m_max(s0, x - 0.4), m_min(s1, x + 0.4), HT, HROOF + 0.4, 0.12, TCW); }
        return;
    }
    Hole h[160]; int nh = 0;
    for (int k = 3; k <= 12; k++)
        for (int j = 0; j < nb && nh < 160; j++) {
            const double sc = s0 + (j + 0.5) * bw, hw = m_min(0.68, bw * 0.3);
            h[nh++] = Hole{sc - hw, sc + hw, hfl(k) + 0.85, hfl(k) + (tc && k == 3 ? 2.35 : 2.75)};
        }
    holed(mb, w, s0, s1, HT, HROOF, h, nh, tc ? brick : brick);
    for (int i = 0; i < nh; i++) {
        const int k = 3 + i / nb;
        window(mb, w, h[i], 0.16, 2, 2, glass(id * 61 + i, k, 0.55, K(0.20, 0.22, 0.23)), wallc, HSASH, street || tc ? 0.045 : 0.0);
        rect(mb, w, h[i].s0 - 0.08, h[i].s1 + 0.08, h[i].y0 - 0.16, h[i].y0, 0.06, TCW);                         // the sill
        if (tc && k == 3) {                                                                                       // an arched head over it
            const double sc = (h[i].s0 + h[i].s1) / 2, r = (h[i].s1 - h[i].s0) / 2;
            spandrels(mb, w, sc, r, h[i].y1, h[i].y1 + r, TCW, 6, 0.0);
            double hs[7], hy[7]; for (int q = 0; q <= 6; q++) { const double a = PI * (1 - q / 6.0); hs[q] = sc + r * m_cos(a); hy[q] = h[i].y1 + r * m_sin(a); }
            for (int q = 0; q < 6; q++) tri(mb, w.W(sc, h[i].y1, -0.16), w.W(hs[q], hy[q], -0.16), w.W(hs[q + 1], hy[q + 1], -0.16), glass(id * 61 + i, k, 0.55, K(0.20, 0.22, 0.23)), w.n);
        }
        if (street && k == 11) {                                                                                  // the little balustrade under it
            block(mb, w, h[i].s0 - 0.15, h[i].s1 + 0.15, h[i].y0 - 0.2, h[i].y0 - 0.05, 0, 0.45, TCW);
            for (int q = 0; q < 5; q++) { const double x = h[i].s0 + (h[i].s1 - h[i].s0) * (q + 0.5) / 5; block(mb, w, x - 0.05, x + 0.05, h[i].y0 - 0.05, h[i].y0 + 0.75, 0.3, 0.4, TCW, false); }
            block(mb, w, h[i].s0 - 0.15, h[i].s1 + 0.15, h[i].y0 + 0.75, h[i].y0 + 0.88, 0, 0.45, TCW);
        }
        if (tc && k >= 11) rect(mb, w, h[i].s0, h[i].s1, h[i].y1 + 0.12, hfl(k + 1 <= 12 ? k + 1 : 12) + (k == 12 ? 3.0 : 0.75), 0.04, TCW);      // the spandrels' terra cotta at the top
    }
    if (tc) {
        // the continuous mouldings: piers between the bays and at the ends, standing out; the corners' cartouches and gargoyles
        for (int j = 0; j <= nb; j++) {
            const double x = s0 + j * bw, hw = (j == 0 || j == nb) ? 0.45 : 0.3;
            block(mb, w, m_max(s0, x - hw), m_min(s1, x + hw), HT, HROOF + 0.4, 0, 0.24, TCW, false);
            if (j > 0 && j < nb) block(mb, w, x - 0.12, x + 0.12, HT, HROOF + 0.4, 0.24, 0.34, TCD, false);
        }
        for (int e = 0; e < 2; e++) {
            const double x = e ? s1 - 0.7 : s0 + 0.7;
            block(mb, w, x - 0.6, x + 0.6, HT + 0.4, HT + 2.6, 0.24, 0.6, TCW);                                   // cartouche
            block(mb, w, x - 0.35, x + 0.35, HROOF - 0.8, HROOF + 0.1, 0.24, 1.3, TCD);                           // gargoyle
        }
        block(mb, w, s0, s1, HROOF - 0.15, HROOF + 0.55, 0, 0.35, TCW);                                         // the frieze under the parapet
    } else {
        block(mb, w, s0, s1, hfl(3) + 0.55, hfl(3) + 0.75, 0, 0.1, TCW);                                         // a sill course
        block(mb, w, s0, s1, HROOF - 0.1, HROOF + 0.3, 0, 0.22, scale(brick, 1.08));
    }
}
// the base's street front between s0 and s1 (bays of about `bay` m): white terra cotta, shops under the round-arched windows of
// the lounge and dining rooms; `door`: the main entrance's bay (centre, or -1)
void base_front(MeshBuilder& mb, const Wall& w, double s0, double s1, double bay, double door, bool urns) {
    const double L = s1 - s0; const int nb = (int)m_max(1.0, m_floor(L / bay + 0.5)); const double bw = L / nb; const int id = HSEQ++;
    if (!CLOSE) {
        rect(mb, w, s0, s1, FY, HT + 0.9, 0, TCW);
        rect(mb, w, s0 + 0.4, s1 - 0.4, 0.6, HB - 1.4, 0.05, shop_glass(id));
        for (int j = 0; j < nb; j++) { const double sc = s0 + (j + 0.5) * bw; rect(mb, w, sc - 1.2, sc + 1.2, HB + 0.9, HB + 3.8, 0.05, glass(id, j, 0.7, K(0.22, 0.21, 0.19))); }
        return;
    }
    Hole h[64]; int nh = 0; double cs[24]; int nc = 0;
    for (int j = 0; j < nb && nh < 60; j++) {
        const double sc = s0 + (j + 0.5) * bw;
        const bool isdoor = door > -1e8 && m_abs(sc - door) < bw * 0.5;
        h[nh++] = Hole{sc - bw * 0.40, sc + bw * 0.40, 0.0, HB - 1.2};                                          // a shop front (or the entrance)
        const double r = m_min(1.35, bw * 0.28);
        if (!isdoor && nc < 24) { h[nh++] = Hole{sc - r, sc + r, HB + 0.9, HB + 2.6 + r}; cs[nc++] = sc; }      // the lounge's arched window
    }
    holed(mb, w, s0, s1, FY, HT, h, nh, TCW);
    for (int i = 0, a = 0; i < nh; i++) {
        if (h[i].y0 < 0.1) {
            const double sc = (h[i].s0 + h[i].s1) / 2; const bool isdoor = door > -1e8 && m_abs(sc - door) < bw * 0.5;
            if (isdoor) { window(mb, w, h[i], 0.9, 2, 1, K(0.12, 0.10, 0.08), TCW, K(0.40, 0.33, 0.20), 0.08); continue; }
            Hole g = Hole{h[i].s0, h[i].s1, 0.45, h[i].y1 - 0.9};
            window(mb, w, g, 0.25, 3, 1, shop_glass(id * 7 + i), TCW, K(0.32, 0.30, 0.26), 0.05);
            rect(mb, w, h[i].s0, h[i].s1, 0.0, 0.45, -0.1, K(0.45, 0.42, 0.38));                                    // the shop's stall riser
            rect(mb, w, h[i].s0, h[i].s1, h[i].y1 - 0.9, h[i].y1, -0.12, K(0.14, 0.15, 0.13));                     // the sign band
            face(mb, w.W(h[i].s0, h[i].y1 - 0.95, 0.05), w.W(h[i].s1, h[i].y1 - 0.95, 0.05), w.W(h[i].s1, h[i].y1 - 1.8, 1.4), w.W(h[i].s0, h[i].y1 - 1.8, 1.4),
                 hash2(id, i) < 0.5 ? K(0.30, 0.38, 0.30) : K(0.55, 0.22, 0.18), w.n + UP);                          // an awning
        } else {
            const double sc = cs[a++], r = (h[i].s1 - h[i].s0) / 2;
            arch_in(mb, w, sc, r, h[i].y0, h[i].y1 - r, 0.35, TCW, glass(id * 13 + i, 2, 0.8, K(0.24, 0.22, 0.19)), 8);
            block(mb, w, sc - r - 0.25, sc + r + 0.25, h[i].y0 - 0.25, h[i].y0, 0, 0.12, TCD);
        }
    }
    for (int j = 0; j <= nb; j++) { const double x = s0 + j * bw; block(mb, w, m_max(s0, x - 0.35), m_min(s1, x + 0.35), FY, HT - 0.6, 0, 0.18, scale(TCW, 1.02), false); }
    block(mb, w, s0, s1, HB - 0.35, HB + 0.15, 0, 0.3, TCD);                                                     // the belt over the shops
    block(mb, w, s0, s1, HT - 0.6, HT - 0.2, 0, 0.45, TCW); block(mb, w, s0, s1, HT - 0.2, HT + 0.9, 0, 0.12, TCW);      // the cornice, the parapet
    if (urns) for (int j = 0; j <= nb; j++) { const double x = s0 + j * bw; const V3 p = w.W(x, HT + 0.9, 0.0); const V3 q = p - C; urn(mb, dot(q, E), dot(q, S), HT + 0.9, 1.1, TCW); }
    if (door > -1e8) {        // the main entrance: a frontispiece with canopied niches, topped by a great shield held by chimeras
        block(mb, w, door - 4.0, door + 4.0, FY, HT + 1.8, 0, 0.6, TCW);
        Hole dh = {door - 1.6, door + 1.6, 0.0, 3.8}; window(mb, w, dh, 0.9, 2, 1, K(0.12, 0.10, 0.08), TCW, K(0.40, 0.33, 0.20), 0.08);
        for (int sd = -1; sd <= 1; sd += 2) {
            block(mb, w, door + sd * 2.9 - 0.5, door + sd * 2.9 + 0.5, 1.0, 3.4, 0.6, 0.75, K(0.55, 0.53, 0.48));      // a niche
            block(mb, w, door + sd * 2.9 - 0.7, door + sd * 2.9 + 0.7, 3.4, 3.7, 0.6, 1.1, TCW);                       // its canopy
        }
        block(mb, w, door - 1.3, door + 1.3, HT + 1.8, HT + 4.0, 0.2, 0.55, TCW);                                       // the shield
        block(mb, w, door - 2.3, door - 1.3, HT + 1.8, HT + 3.0, 0.2, 0.5, TCD); block(mb, w, door + 1.3, door + 2.3, HT + 1.8, HT + 3.0, 0.2, 0.5, TCD);
        face(mb, w.W(door - 2.2, 4.3, 0.6), w.W(door + 2.2, 4.3, 0.6), w.W(door + 2.2, 4.0, 2.6), w.W(door - 2.2, 4.0, 2.6), K(0.25, 0.25, 0.24), w.n + UP);      // the marquee
    }
}
// a barrel roof (the lobby's and the banquet room's ceilings expressed as cylindrical roofs) over u0..u1 by v0..v1 from y, its
// axis along v if `alongV`, rising `rise`
void barrel(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, double rise, bool alongV, Col c) {
    const int n = CLOSE ? 10 : 4;
    auto at = [&](int i, double t) {      // i across the span, t along the axis (0..1)
        const double a = PI * i / n, x = 0.5 - 0.5 * m_cos(a), h = y + rise * m_sin(a);
        return alongV ? P(u0 + (u1 - u0) * x, v0 + (v1 - v0) * t, h) : P(u0 + (u1 - u0) * t, v0 + (v1 - v0) * x, h);
    };
    for (int i = 0; i < n; i++) {
        const V3 a = at(i, 0), b = at(i + 1, 0), cc = at(i + 1, 1), d = at(i, 1); V3 mid = (a + cc) * 0.5;
        V3 ax = alongV ? P(0.5 * (u0 + u1), 0.5 * (v0 + v1), y - rise * 2) : P(0.5 * (u0 + u1), 0.5 * (v0 + v1), y - rise * 2);
        face(mb, a, b, cc, d, scale(c, 0.9 + 0.1 * (i % 2)), mid - ax);
        if (CLOSE) for (int e = 0; e < 2; e++) {      // its ends: lunettes of terra cotta
            const V3 base = alongV ? P(0.5 * (u0 + u1), e ? v1 : v0, y) : P(e ? u1 : u0, 0.5 * (v0 + v1), y);
            tri(mb, base, at(i, e), at(i + 1, e), TCW, alongV ? S * (e ? 1.0 : -1.0) : E * (e ? 1.0 : -1.0));
        }
    }
}
// a six-flat's bay window: three faces, from y0 to y1, centred at u on the front v, `out` metres proud
void bay_window(MeshBuilder& mb, double u, double v, double y0, double y1, double out, int id) {
    const double hw = 1.6;
    const P2 q[4] = {{u - hw, v}, {u - hw + 0.6, v + out}, {u + hw - 0.6, v + out}, {u + hw, v}};
    for (int i = 0; i < 3; i++) {
        Wall w = wall_ab(q[i], q[i + 1], P2{u, v - 1.0});
        rect(mb, w, 0, w.len, y0, y1, 0, FLATB);
        if (!CLOSE) continue;
        for (int f = 0; f < 2; f++) {
            const double yy = y0 + 0.9 + f * 3.3; Hole hh = {w.len * 0.18, w.len * 0.82, yy, yy + 1.8};
            window(mb, w, hh, 0.08, 1, 2, glass(id * 5 + i, f, 0.55), FLATB, K(0.85, 0.83, 0.78), 0.04);
        }
    }
    lid(mb, q, 4, y1, K(0.35, 0.33, 0.30));
}
void sheridan_plaza(MeshBuilder& mb) {
    const P2 in{0, 0};
    // ---- the base: two storeys over the site but the six-flat's corner ----
    {
        const P2 bp[6] = {{SW0, SN}, {SE1, SN}, {SE1, FN - 0.3}, {SM1, FN - 0.3}, {SM1, SS}, {SW0, SS}};
        Wall wil = wall_ab(P2{SW0, SS}, P2{SM1, SS}, in);                    // Wilson Avenue's front, west to east
        base_front(mb, wil, 0, wil.len, 5.0, -1e9, true);
        Wall she = wall_ab(P2{SW0, SN}, P2{SW0, SS}, in);                    // Sheridan Road's, north to south, the entrance in its middle
        base_front(mb, she, 0, she.len, 5.0, she.len * 0.5, false);
        Wall aly = wall_ab(P2{SE1, SN}, P2{SW0, SN}, in);                    // the alley: common brick
        rect(mb, aly, 0, aly.len, FY, HT + 0.4, 0, HCOMMON);
        Wall ee = wall_ab(P2{SE1, FN - 0.3}, P2{SE1, SN}, in); rect(mb, ee, 0, ee.len, FY, HT + 0.4, 0, HCOMMON);
        if (CLOSE) for (int j = 0; j < 12; j++) { Hole hh = {2.0 + j * 5.5, 3.2 + j * 5.5, 2.2, 3.6}; if (hh.s1 < aly.len - 1) window(mb, aly, hh, 0.1, 1, 1, glass(1300 + j, 1, 0.3), HCOMMON, HSASH, 0.0); }
        lid(mb, bp, 6, HT + 0.05, HROOFC);
        // the lobby's barrel roof in the court, the banquet room's behind the six-flat
        barrel(mb, SW1 + 0.6, SM0 - 0.6, SC + 0.6, SS - 2.5, HT + 0.05, 2.6, true, VAULT);
        barrel(mb, SM1 + 1.0, SE1 - 1.0, SN + 1.0, FN - 1.3, HT + 0.05, 2.8, false, VAULT);
        if (CLOSE) {      // the court's balustrade over Wilson Avenue
            Wall cb = wall_ab(P2{SW1, SS - 0.4}, P2{SM0, SS - 0.4}, P2{-7.5, 0});
            block(mb, cb, 0, cb.len, HT + 0.9, HT + 1.0, 0, 0.3, TCW);
            for (int q = 0; q < 26; q++) block(mb, cb, 0.3 + q * 0.48, 0.42 + q * 0.48, HT + 0.05, HT + 0.9, 0.05, 0.2, TCW, false);
        }
    }
    // ---- the ten floors of rooms: the alley range, the Sheridan Road wing, the middle wing ----
    {
        const P2 tq[10] = {{SW0, SN}, {SE1, SN}, {SE1, SC}, {SM1, SC}, {SM1, SS}, {SM0, SS}, {SM0, SC}, {SW1, SC}, {SW1, SS}, {SW0, SS}};
        const P2 cin = {-7.5, -12.0};
        // the west front on Sheridan Road: terra-cotta towers at its north end and its south end, the middle of plain brick
        {
            Wall w = wall_ab(P2{SW0, SN}, P2{SW0, SS}, P2{0, 0});
            tower_wall(mb, w, 0, 8.4, 2.8, true, true, HBRICK);
            tower_wall(mb, w, 8.4, 33.0, 3.07, false, true, HBRICK);
            tower_wall(mb, w, 33.0, w.len, 2.5, true, true, HBRICK);
            if (CLOSE) for (int j = 0; j < 9; j++) { const P2 q = {SW0 + 0.2, SN + 8.4 + 1.4 + j * 2.95}; urn(mb, q.u, q.v, HPAR, 1.0, TCW); }      // the urns over its middle
        }
        // the wings' south ends on Wilson Avenue: the towers
        { Wall w = wall_ab(P2{SW0, SS}, P2{SW1, SS}, P2{-24, 0}); tower_wall(mb, w, 0, w.len, 3.33, true, true, HBRICK); }
        { Wall w = wall_ab(P2{SM0, SS}, P2{SM1, SS}, P2{7.5, 0}); tower_wall(mb, w, 0, w.len, 3.4, true, true, HBRICK); }
        // the court's three sides, the middle wing's east side, the range's south face east of it and its east end: plain brick
        { Wall w = wall_ab(P2{SW1, SS}, P2{SW1, SC}, cin); tower_wall(mb, w, 0, w.len, 3.06, false, false, HBRICK); }
        { Wall w = wall_ab(P2{SW1, SC}, P2{SM0, SC}, P2{-7.5, -14}); tower_wall(mb, w, 0, w.len, 3.25, false, false, HBRICK); }
        { Wall w = wall_ab(P2{SM0, SC}, P2{SM0, SS}, cin); tower_wall(mb, w, 0, w.len, 3.06, false, false, HBRICK); }
        { Wall w = wall_ab(P2{SM1, SS}, P2{SM1, SC}, P2{7.5, 0}); tower_wall(mb, w, 0, w.len, 3.06, false, false, HBRICK); }
        { Wall w = wall_ab(P2{SM1, SC}, P2{SE1, SC}, P2{25, -12}); tower_wall(mb, w, 0, w.len, 3.0, false, false, HBRICK); }
        { Wall w = wall_ab(P2{SE1, SC}, P2{SE1, SN}, P2{25, -12}); tower_wall(mb, w, 0, w.len, 3.2, false, false, HCOMMON); }
        // the alley front: common brick, its west end a tower
        {
            Wall w = wall_ab(P2{SE1, SN}, P2{SW0, SN}, P2{0, 0});
            tower_wall(mb, w, 0, w.len - 8.0, 3.06, false, false, HCOMMON);
            tower_wall(mb, w, w.len - 8.0, w.len, 2.66, true, false, HBRICK);
        }
        // the parapet round it all, the flat roof
        const double py2[3] = {HROOF, HPAR, HPAR + 0.18}, pd2[3] = {0.0, 0.0, 0.18};
        band(mb, tq, 10, py2, pd2, CLOSE ? 3 : 2, scale(HBRICK, 1.05));
        lid(mb, tq, 10, HROOF + 0.4, HROOFC);
        // the pinnacles on the towers' roof line [ASSUMED still there in 1950: "originally ... taken down" by 1980]
        for (int j = 0; j < 7; j++) pinnacle(mb, SW0 + 0.6 + j * 3.13, SS - 0.6, HPAR, 3.2, TCW);
        for (int j = 0; j < 6; j++) pinnacle(mb, SM0 + 0.6 + j * 3.16, SS - 0.6, HPAR, 3.2, TCW);
        for (int j = 0; j < 4; j++) pinnacle(mb, SW0 + 0.6, SN + 0.6 + j * 2.6, HPAR, 3.2, TCW);
        // roof houses: the elevators' and the stairs' penthouses [ESTIMATED]
        {
            box(mb, -10.0, -3.0, -17.0, -11.0, HROOF + 0.4, HROOF + 4.2, HCOMMON, HROOFC);
            box(mb, -30.0, -26.0, 4.0, 8.0, HROOF + 0.4, HROOF + 3.4, HCOMMON, HROOFC);
            box(mb, 4.0, 8.0, 4.0, 8.0, HROOF + 0.4, HROOF + 3.4, HCOMMON, HROOFC);
        }
    }
    // ---- the six-flat on the site's south-east corner (sourced: "not razed until much later"; its form ESTIMATED: three storeys,
    // a shop below as in 1959, two bays on Wilson Avenue) ----
    {
        const P2 fp[4] = {{F0, FN}, {F1, FN}, {F1, FS}, {F0, FS}}; const double FT = 11.0;
        Wall fr = wall_ab(P2{F0, FS}, P2{F1, FS}, P2{25, 8}); const int id = HSEQ++;
        if (CLOSE) {
            Hole h[8]; int nh = 0;
            h[nh++] = Hole{1.0, 7.0, 0.5, 3.4};               // the shop
            h[nh++] = Hole{8.0, 9.6, 0.0, 2.6};               // the flats' door
            h[nh++] = Hole{10.6, 16.6, 0.5, 3.4};             // a second shop
            holed(mb, fr, 0, fr.len, FY, FT, h, nh, FLATB);
            window(mb, fr, h[0], 0.2, 3, 1, shop_glass(id), FLATB, K(0.30, 0.27, 0.22), 0.05);
            window(mb, fr, h[1], 0.4, 1, 1, K(0.20, 0.15, 0.10), FLATB, K(0.30, 0.27, 0.22), 0.0);
            window(mb, fr, h[2], 0.2, 3, 1, shop_glass(id + 1), FLATB, K(0.30, 0.27, 0.22), 0.05);
            rect(mb, fr, 0.8, 16.9, 3.5, 4.2, 0.08, K(0.16, 0.20, 0.17));      // the shops' sign band
            bay_window(mb, F0 + 4.3, FS, 4.4, FT - 0.6, 0.9, id * 3);
            bay_window(mb, F1 - 4.3, FS, 4.4, FT - 0.6, 0.9, id * 3 + 1);
        } else rect(mb, fr, 0, fr.len, FY, FT, 0, FLATB);
        for (int s2 = 0; s2 < 2; s2++) {     // its east side on the next lot, its back: windows
            Wall w = s2 ? wall_ab(P2{F1, FN}, P2{F0, FN}, P2{25, 8}) : wall_ab(P2{F1, FS}, P2{F1, FN}, P2{25, 8});
            if (!CLOSE) { rect(mb, w, 0, w.len, FY, FT, 0, FLATB); continue; }
            Hole h[12]; int nh = 0;
            for (int f = 0; f < 3; f++) for (int j = 0; j < 4; j++) h[nh++] = Hole{1.6 + j * w.len / 4.2, 2.8 + j * w.len / 4.2, 1.0 + f * 3.4, 2.7 + f * 3.4};
            holed(mb, w, 0, w.len, FY, FT, h, nh, FLATB);
            for (int i = 0; i < nh; i++) window(mb, w, h[i], 0.12, 1, 2, glass(id * 17 + s2 * 20 + i, i / 4, 0.5), FLATB, K(0.85, 0.83, 0.78), 0.0);
        }
        { Wall w = wall_ab(P2{F0, FN}, P2{F0, FS}, P2{25, 8}); rect(mb, w, 0, w.len, HT, FT, 0, FLATB); }
        const double py[4] = {FT - 0.5, FT - 0.3, FT + 0.6, FT + 0.8}, pd[4] = {0, 0.4, 0.4, 0.0};
        band(mb, fp, 4, py, pd, CLOSE ? 4 : 2, K(0.42, 0.25, 0.19));
        lid(mb, fp, 4, FT + 0.2, HROOFC);
    }
    // ---- the SHERIDAN PLAZA sign down the corner of the Sheridan Road wing over Sheridan and Wilson (the photograph of 1959; its
    // place on the corner, its size and that it stood in 1950 and was lit: ASSUMED) ----
    {
        // a panel on brackets standing off the corner, its face to the south-west, over the crossing of Sheridan and Wilson
        const double y0 = HT + 2.6, y1 = HROOF + 1.6, wd = 1.9, th = 0.45;
        const V3 n = normalize(H(-1, 1)), side = normalize(H(1, 1));                          // its face looks south-west; its width runs south-east
        const V3 c = P(SW0, SS, 0) + n * 1.25;
        auto Pq = [&](double s, double y, double d) { return c + side * s + UP * y + n * d; };
        face(mb, Pq(-wd / 2, y0, th / 2), Pq(wd / 2, y0, th / 2), Pq(wd / 2, y1, th / 2), Pq(-wd / 2, y1, th / 2), SIGNF, n);
        face(mb, Pq(-wd / 2, y0, -th / 2), Pq(wd / 2, y0, -th / 2), Pq(wd / 2, y1, -th / 2), Pq(-wd / 2, y1, -th / 2), scale(SIGNF, 0.8), n * -1.0);
        for (int e = -1; e <= 1; e += 2) face(mb, Pq(e * wd / 2, y0, -th / 2), Pq(e * wd / 2, y0, th / 2), Pq(e * wd / 2, y1, th / 2), Pq(e * wd / 2, y1, -th / 2), scale(SIGNF, 0.85), side * (double)e);
        face(mb, Pq(-wd / 2, y1, -th / 2), Pq(wd / 2, y1, -th / 2), Pq(wd / 2, y1, th / 2), Pq(-wd / 2, y1, th / 2), scale(SIGNF, 0.9), UP);
        if (CLOSE) {
            for (int k = 0; k < 4; k++) { const double y = y0 + 1.0 + k * (y1 - y0 - 2.0) / 3; face(mb, Pq(-0.1, y, -th / 2), Pq(0.1, y, -th / 2), Pq(0.1, y, -1.45), Pq(-0.1, y, -1.45), K(0.2, 0.2, 0.2), UP); }      // its brackets
            const char* word = "SHERIDAN PLAZA"; const int nl = 14; const double pitch = (y1 - y0 - 0.8) / nl;
            for (int i = 0; i < nl; i++) {
                if (word[i] == ' ') continue;
                char one[2] = {word[i], 0};
                text3(mb, c + n * (th / 2 + 0.03) + UP * (y1 - 0.6 - pitch * (i + 0.5)), side, UP, n, one, pitch * 0.76, 0.22, 1.0, BULB);
            }
            // a border of lamps round its face
            for (int k = 0; k < 2; k++) { const double s = k ? wd / 2 - 0.12 : -wd / 2 + 0.12; face(mb, Pq(s - 0.05, y0 + 0.2, th / 2 + 0.02), Pq(s + 0.05, y0 + 0.2, th / 2 + 0.02), Pq(s + 0.05, y1 - 0.2, th / 2 + 0.02), Pq(s - 0.05, y1 - 0.2, th / 2 + 0.02), BULB, n); }
        }
    }
}
}   // namespace

void wilson_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 5;
    WX = t.x - c.x; WZ = t.z - c.z;                         // the anchor (skyline_position: the model's tier), standing on the ground there (sim.cpp)
    WG = world_has_ground(line_route(), WX, WZ) ? world_ground(line_route(), WX, WZ) : 180.1;
    WSEQ = 0;
    if (m.kind == MODEL_WILSON_SHOPS) wilson_shops(mb);
    else if (m.kind == MODEL_SHERIDAN_PLAZA) sheridan_plaza(mb);
}
