// The North Shore Line's Harrison Street shops and yard in Milwaukee, south of Harrison Avenue where the line curves off the
// Kinnickinnic River into South 5th Street, as they stood in June 1950 (MODEL_HARRISON_SHOPS, "model" in its record in
// data/prominent_wis.json). Built in 1908 by the Chicago & Milwaukee Electric Railway (its stone letterboard over the shop
// door read "Chicago and Milwaukee Electric Railway 1908"); razed about 1968.
//  - East of the main line: the car shop (CERA's "car barn", four tracks through its west end), a red brick hall with
//    pilasters and round-headed windows, a flat parapet all round and a low roof with skylights and ventilators along its
//    ridge; against its north side the substation hall (round-headed windows, the substation track's braced door in its
//    west end) and lower rooms east of it; the store house south of the storage tracks; and north of the yard, on Klondike
//    Street, a long one-storey building of light walls with cars standing about it (its use not found).
//  - West of the main line at Harrison Avenue: a two-storey frame building of dark painted clapboard by the tracks and a long
//    freight shed south of it, where the Merchandise Despatch tracks lay (CERA track map 26).
// Plans from the Milwaukee County air photograph of 1951 (shadows give the heights: the sun stood about 28 degrees up in the
// east); the look from photographs of 1947-1953 on The Trolley Dodger and Don's Depot. Heights, colours and every detail not
// in those photographs ESTIMATED; see docs/DATA.md. The yard's tracks, their wire and spans are the world's (tools/
// harrison_yard.py, src/world.cpp); this file adds the buildings and, close to, a switch stand at each of the yard's switches.
// Detail is geometry and vertex colour only. After dark the shop's windows and doors glow from lamps inside (an opaque
// vertex's alpha is a lamp's threshold, gfx.h) and each switch stand shows its lamp.
#include "skyline.h"
#include "lettering.h"
#include "world.h"
#include "line.h"
#include "scene.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the record's point (the shop's middle) on its ground; east and south
double FY = -3;                 // the footings' depth
bool CLOSE = true;
int SEED = 1, SEQ = 0;
double WX = 0, WZ = 0, WG = 0;  // where the anchor stands in the world, and the ground's height there
bool HAVEG = false;
double FL = 0.6;                // the shop's floor (and the yard's rails there) over the ground at the anchor
double gy(double u, double v) {
    if (!HAVEG) return 0;
    const V3 q = C + E * u + S * v;
    return world_ground(line_route(), WX + q.x, WZ + q.z) - WG;
}
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b, double a = 1) { return rgb(r, g, b, a); }

// colours [ESTIMATED: red-brown common brick of the period photographs, Bedford-like stone trim, tarred roofs]
const Col BRICK = K(0.50, 0.27, 0.20), BRICK2 = K(0.45, 0.24, 0.18), STONE = K(0.74, 0.70, 0.62), CONC = K(0.62, 0.60, 0.56),
          ROOF = K(0.22, 0.21, 0.20), TAR = K(0.17, 0.16, 0.15), SASH = K(0.30, 0.29, 0.26), DOOR = K(0.27, 0.22, 0.16),
          DARK = K(0.10, 0.09, 0.08), INSIDE = K(0.21, 0.19, 0.17), FLOOR = K(0.30, 0.29, 0.27), LINTEL = K(0.20, 0.20, 0.21),
          CREAM = K(0.82, 0.79, 0.70), CLAP = K(0.27, 0.32, 0.29), TRIM = K(0.86, 0.85, 0.80), SHED = K(0.33, 0.30, 0.25);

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
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and (if top) its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top, bool lid = true) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E);
    if (lid) face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
}

// ---- walls ----
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
// the wall from (u0, v0) to (u1, v1) facing `out` (a unit vector in the frame's plan)
Wall wall(double u0, double v0, double u1, double v1, V3 out) {
    const double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    return Wall{P(u0, v0, 0), H(du / l, dv / l), out, l};
}
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n);
}
// a block standing out of the wall from d0 to d1: its front, ends and top (and underside if `under`)
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = false) {
    rect(mb, w, s0, s1, y0, y1, d1, c);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.05), UP);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0);
}
struct Hole { double s0, s1, y0, y1; };
// the wall's face from s0 to s1 and y0 to y1 with rectangular holes left in it
void holed(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, Col col, double d = 0) {
    if (nh == 0) { rect(mb, w, s0, s1, y0, y1, d, col); return; }
    double ys[96]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 96) ys[m++] = y; };
    add(y0); add(y1);
    for (int i = 0; i < nh; i++) { if (h[i].y0 > y0 && h[i].y0 < y1) add(h[i].y0); if (h[i].y1 > y0 && h[i].y1 < y1) add(h[i].y1); }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    for (int i = 0; i + 1 < m; i++) {
        const double ya = ys[i], yb = ys[i + 1], ym = (ya + yb) / 2;
        if (yb - ya < 1e-6) continue;
        double iv[48][2]; int k = 0;
        for (int j = 0; j < nh && k < 48; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].s1 > s0 && h[j].s0 < s1) { iv[k][0] = h[j].s0; iv[k][1] = h[j].s1; k++; }
        for (int a = 1; a < k; a++) for (int b = a; b > 0 && iv[b][0] < iv[b - 1][0]; b--) {
            double t0 = iv[b][0], t1 = iv[b][1]; iv[b][0] = iv[b - 1][0]; iv[b][1] = iv[b - 1][1]; iv[b - 1][0] = t0; iv[b - 1][1] = t1;
        }
        double s = s0;
        for (int j = 0; j < k; j++) { if (iv[j][0] > s + 1e-6) rect(mb, w, s, iv[j][0], ya, yb, d, col); s = m_max(s, iv[j][1]); }
        if (s1 > s + 1e-6) rect(mb, w, s, s1, ya, yb, d, col);
    }
}
// a window's glass: about `share` of them lit after dark (an opaque vertex's alpha is its lamp's threshold, gfx.h)
Col glass(int i, int j, double share, Col base = Col{38, 42, 44, 255}) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.05 + 0.80 * t) * 255 : 255);
    return c;
}
// glass `in` behind the face in a hole, with its reveals, and sash bars (nc lights across, nr up)
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col bar, double b = 0.05, bool pane = true, bool head = true) {
    if (pane) face(mb, w.W(h.s0, h.y0, -in), w.W(h.s1, h.y0, -in), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), g, w.n);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s0, h.y1, 0), w.W(h.s0, h.y1, -in), w.W(h.s0, h.y0, -in), scale(wallc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s1, h.y0, -in), scale(wallc, 0.78), w.t * -1.0);
    if (head) face(mb, w.W(h.s0, h.y1, 0), w.W(h.s1, h.y1, 0), w.W(h.s1, h.y1, -in), w.W(h.s0, h.y1, -in), scale(wallc, 0.60), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, 0), w.W(h.s1, h.y0, 0), w.W(h.s1, h.y0, -in), w.W(h.s0, h.y0, -in), scale(wallc, 1.02), UP);
    if (b <= 0) return;
    const double d = -in + 0.02;
    for (int i = 1; i < nc; i++) { double x = h.s0 + (h.s1 - h.s0) * i / nc; rect(mb, w, x - b * 0.6, x + b * 0.6, h.y0, h.y1, d, bar); }
    for (int j = 1; j < nr; j++) { double y = h.y0 + (h.y1 - h.y0) * j / nr; rect(mb, w, h.s0, h.s1, y - b * 0.6, y + b * 0.6, d, bar); }
}
// a round-headed window: the hole was cut to its springing ys; here the half-round head (centre sc, radius r) above it in the
// wall's face, its glass and reveals, a stone keystone and the glazing bars
void arch_head(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double in, Col wallc, Col g, int seg = 6) {
    double hs[13], hy[13]; if (seg > 12) seg = 12;
    for (int i = 0; i <= seg; i++) { double a = PI * (1 - (double)i / seg); hs[i] = sc + r * m_cos(a); hy[i] = ys + r * m_sin(a); }
    const double y1 = ys + r;
    for (int i = 0; i < seg / 2; i++) tri(mb, w.W(sc - r, y1, 0), w.W(hs[i], hy[i], 0), w.W(hs[i + 1], hy[i + 1], 0), wallc, w.n);
    for (int i = seg / 2; i < seg; i++) tri(mb, w.W(sc + r, y1, 0), w.W(hs[i], hy[i], 0), w.W(hs[i + 1], hy[i + 1], 0), wallc, w.n);
    tri(mb, w.W(sc - r, y1, 0), w.W(hs[seg / 2], hy[seg / 2], 0), w.W(sc + r, y1, 0), wallc, w.n);
    for (int i = 0; i < seg; i++) {
        tri(mb, w.W(sc, ys, -in), w.W(hs[i], hy[i], -in), w.W(hs[i + 1], hy[i + 1], -in), g, w.n);
        const double am = PI * (1 - (i + 0.5) / seg);
        face(mb, w.W(hs[i], hy[i], 0), w.W(hs[i + 1], hy[i + 1], 0), w.W(hs[i + 1], hy[i + 1], -in), w.W(hs[i], hy[i], -in), scale(wallc, 0.62 + 0.1 * m_sin(am)), w.t * -m_cos(am) + UP * -m_sin(am));
    }
    // the brick arch ring and its stone keystone, standing a little proud
    for (int i = 0; i < seg; i++) {
        const double a0 = PI * (1 - (double)i / seg), a1 = PI * (1 - (double)(i + 1) / seg), r2 = r + 0.32;
        face(mb, w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), 0.05), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), 0.05), w.W(sc + r2 * m_cos(a1), ys + r2 * m_sin(a1), 0.05), w.W(sc + r2 * m_cos(a0), ys + r2 * m_sin(a0), 0.05), scale(wallc, 1.08), w.n);
    }
    block(mb, w, sc - 0.2, sc + 0.2, y1 - 0.1, y1 + 0.42, 0, 0.09, STONE);
    rect(mb, w, sc - 0.03, sc + 0.03, ys, y1 - 0.02, -in + 0.02, SASH);
    for (int i = 1; i < 4; i++) { const double a = PI * i / 4; face(mb, w.W(sc, ys, -in + 0.02), w.W(sc + r * m_cos(a), ys + r * m_sin(a), -in + 0.02), w.W(sc + r * m_cos(a) + 0.04, ys + r * m_sin(a), -in + 0.02), w.W(sc + 0.04, ys, -in + 0.02), SASH, w.n); }
}
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side n
void text3(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, const char* s, double height, double th, double gap, Col c) {
    double un = height / 6, Wd = -gap * un, wd;
    for (const char* p = s; *p; p++) { glyph(*p, wd); Wd += (wd + gap) * un; }
    double pen = -Wd / 2;
    for (const char* p = s; *p; p++) {
        const char* g = glyph(*p, wd); bool have = false; double pu = 0, pv = 0;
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
        pen += (wd + gap) * un;
    }
}

// a gooseneck lamp on a wall at s, its arm's root at y: the arm, an enamelled shade and its bulb (lit after dark)
void gooseneck(MeshBuilder& mb, const Wall& w, double s, double y) {
    const Col iron = K(0.16, 0.17, 0.16), shade = K(0.22, 0.30, 0.24);
    block(mb, w, s - 0.04, s + 0.04, y, y + 0.55, 0, 0.08, iron);
    block(mb, w, s - 0.04, s + 0.04, y + 0.47, y + 0.55, 0.08, 0.75, iron);
    block(mb, w, s - 0.24, s + 0.24, y + 0.30, y + 0.47, 0.55, 1.03, shade, true);
    block(mb, w, s - 0.09, s + 0.09, y + 0.20, y + 0.30, 0.70, 0.88, K(0.98, 0.90, 0.66, 0.0), true);
}
// a pair of wheels on their axle, lying on the ground at (u, v) along u [the material yard's: ESTIMATED]
void wheelset(MeshBuilder& mb, double u, double v, double y) {
    const Col steel = K(0.26, 0.22, 0.19);
    for (int sd = -1; sd <= 1; sd += 2) {
        const int n = 10; const double r = 0.46, w2 = 0.07, vv = v + sd * 0.78;
        for (int k = 0; k < n; k++) {
            const double a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n;
            const V3 p0 = P(u + r * m_cos(a0), vv - w2, y + r + r * m_sin(a0)), p1 = P(u + r * m_cos(a1), vv - w2, y + r + r * m_sin(a1));
            const V3 q0 = P(u + r * m_cos(a0), vv + w2, y + r + r * m_sin(a0)), q1 = P(u + r * m_cos(a1), vv + w2, y + r + r * m_sin(a1));
            face(mb, p0, p1, q1, q0, steel, E * m_cos((a0 + a1) / 2) + UP * m_sin((a0 + a1) / 2));
            tri(mb, P(u, vv - w2, y + r), p0, p1, scale(steel, 0.85), S * -1.0);
            tri(mb, P(u, vv + w2, y + r), q0, q1, scale(steel, 0.85), S);
        }
    }
    box(mb, u - 0.08, u + 0.08, v - 0.85, v + 0.85, y + 0.38, y + 0.54, steel, steel);
}
// a steel coach of the North Shore standing on a track inside the shop, from u0 to u1 along v: its body, arched roof, the
// windows down each side, the end doors and the trucks; its trolley poles down along the roof [its form simplified; the dark
// green of the older cars, ASSUMED for the ones there]
void coach(MeshBuilder& mb, double u0, double u1, double v, double y, int id) {
    const Col green = K(0.19, 0.25, 0.21), roof = K(0.22, 0.21, 0.20), dark = K(0.07, 0.07, 0.07), gold = K(0.55, 0.45, 0.25);
    box(mb, u0, u1, v - 1.45, v + 1.45, y + 1.15, y + 3.55, green, green);
    const double rv[4] = {-1.45, -0.8, 0.8, 1.45}, ry[4] = {3.55, 3.95, 3.95, 3.55};
    for (int k = 0; k < 3; k++) face(mb, P(u0, v + rv[k], y + ry[k]), P(u1, v + rv[k], y + ry[k]), P(u1, v + rv[k + 1], y + ry[k + 1]), P(u0, v + rv[k + 1], y + ry[k + 1]), scale(roof, 1.0 + 0.05 * k), UP + S * (k == 0 ? -0.6 : k == 2 ? 0.6 : 0.0));
    for (int e = 0; e < 2; e++) {
        const double u = e ? u1 : u0, ue = e ? u1 + 0.01 : u0 - 0.01; const V3 out = E * (e ? 1.0 : -1.0);
        for (int k = 0; k < 3; k++) tri(mb, P(u, v, y + 3.55), P(u, v + rv[k], y + ry[k]), P(u, v + rv[k + 1], y + ry[k + 1]), green, out);
        face(mb, P(ue, v - 0.45, y + 1.2), P(ue, v + 0.45, y + 1.2), P(ue, v + 0.45, y + 3.25), P(ue, v - 0.45, y + 3.25), dark, out);      // the end door
        for (int sd = -1; sd <= 1; sd += 2) face(mb, P(ue, v + sd * 1.05 - 0.3, y + 2.3), P(ue, v + sd * 1.05 + 0.3, y + 2.3), P(ue, v + sd * 1.05 + 0.3, y + 3.1), P(ue, v + sd * 1.05 - 0.3, y + 3.1), glass(400 + id * 4 + e * 2 + sd, 3, 0.0, K(0.12, 0.14, 0.15)), out);
        box(mb, e ? u1 : u0 - 0.35, e ? u1 + 0.35 : u0, v - 0.2, v + 0.2, y + 3.25, y + 3.5, gold, gold);                 // the headlight
    }
    const int n = (int)m_max(1.0, m_floor((u1 - u0 - 4.4) / 1.5)); const double bw = (u1 - u0 - 4.4) / n;
    for (int sd = -1; sd <= 1; sd += 2) {
        for (int k = 0; k < n; k++) { const double a = u0 + 2.2 + k * bw + 0.18, b = a + bw - 0.36; face(mb, P(a, v + sd * 1.46, y + 2.25), P(b, v + sd * 1.46, y + 2.25), P(b, v + sd * 1.46, y + 3.1), P(a, v + sd * 1.46, y + 3.1), glass(300 + id * 64 + (sd + 1) * 16 + k, 3, 0.0, K(0.12, 0.14, 0.15)), S * sd); }
        for (int e = 0; e < 2; e++) { const double a = e ? u1 - 1.9 : u0 + 0.6; face(mb, P(a, v + sd * 1.46, y + 1.3), P(a + 1.3, v + sd * 1.46, y + 1.3), P(a + 1.3, v + sd * 1.46, y + 3.2), P(a, v + sd * 1.46, y + 3.2), dark, S * sd); }      // the side doors
        face(mb, P(u0 + 2.2, v + sd * 1.465, y + 3.2), P(u1 - 2.2, v + sd * 1.465, y + 3.2), P(u1 - 2.2, v + sd * 1.465, y + 3.27), P(u0 + 2.2, v + sd * 1.465, y + 3.27), gold, S * sd);      // the gold stripe
        box(mb, (sd < 0 ? u0 + 1.5 : u1 - 3.9), (sd < 0 ? u0 + 3.9 : u1 - 1.5), v - 1.2, v + 1.2, y + 0.15, y + 1.15, dark, dark);      // the trucks
    }
    for (int e = 0; e < 2; e++) { const double a = e ? u1 - 1.0 : u0 + 1.0, b = e ? u0 + 6.0 : u1 - 6.0; box(mb, m_min(a, b), m_max(a, b), v - 0.04, v + 0.04, y + 4.0, y + 4.08, dark, dark); }      // the trolley poles, down
}

// ---- the brick buildings' walls ----
// A brick wall of `bays` bays from s0 to s1 between pilasters, a round-headed window in each (sill at y0, springing at ys);
// a stone sill course, a corbelled band under the coping at `top`. Bays listed in `skip` are left blank (a bit each).
void arched_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double base, double top, int bays, double y0, double ys, double share, Col brick, unsigned long long skip = 0) {
    const double bw = (s1 - s0) / bays, r = m_min(1.4, bw * 0.29);
    if (!CLOSE) {
        rect(mb, w, s0, s1, FY, top, 0, brick);
        for (int i = 0; i < bays; i++) if (!((skip >> i) & 1)) {
            const double sc = s0 + (i + 0.5) * bw; const Col g = glass(SEQ * 31 + i, 2, share);
            rect(mb, w, sc - r, sc + r, base + y0, base + ys, 0.05, g);
            tri(mb, w.W(sc - r, base + ys, 0.05), w.W(sc + r, base + ys, 0.05), w.W(sc, base + ys + r, 0.05), g, w.n);
            tri(mb, w.W(sc - r, base + ys, 0.05), w.W(sc, base + ys + r, 0.05), w.W(sc - r * 0.7, base + ys + r * 0.7, 0.05), g, w.n);
            tri(mb, w.W(sc + r, base + ys, 0.05), w.W(sc + r * 0.7, base + ys + r * 0.7, 0.05), w.W(sc, base + ys + r, 0.05), g, w.n);
        }
        for (int i = 0; i <= bays; i++) { const double x = s0 + i * bw; block(mb, w, m_max(s0, x - 0.32), m_min(s1, x + 0.32), FY, top - 0.55, 0, 0.16, scale(brick, 1.05)); }
        block(mb, w, s0, s1, top - 0.95, top - 0.55, 0, 0.18, scale(brick, 1.08));
        SEQ++;
        return;
    }
    const int id = SEQ++;
    Hole h[64]; int nh = 0;
    for (int i = 0; i < bays && nh < 64; i++) if (!((skip >> i) & 1)) { const double sc = s0 + (i + 0.5) * bw; h[nh++] = Hole{sc - r, sc + r, base + y0, base + ys + r}; }
    holed(mb, w, s0, s1, FY, base + ys + r, h, nh, brick);
    rect(mb, w, s0, s1, base + ys + r, top, 0, brick);
    for (int i = 0; i < nh; i++) {
        const double sc = (h[i].s0 + h[i].s1) / 2; const Col g = glass(id * 41 + i, 1, share);
        window(mb, w, Hole{h[i].s0, h[i].s1, h[i].y0, base + ys}, 0.3, 4, 3, g, brick, SASH, 0.045, true, false);
        arch_head(mb, w, sc, r, base + ys, 0.3, brick, g, 10);
        block(mb, w, h[i].s0 - 0.12, h[i].s1 + 0.12, base + y0 - 0.16, base + y0, 0, 0.1, STONE);      // the sill
    }
    for (int i = 0; i <= bays; i++) { const double x = s0 + i * bw; block(mb, w, m_max(s0, x - 0.32), m_min(s1, x + 0.32), FY, top - 0.55, 0, 0.16, scale(brick, 1.05)); }
    block(mb, w, s0, s1, base + 0.9, base + 1.2, 0, 0.12, STONE);                                   // the water table
    for (int i = 0; i <= bays; i++) { const double x = s0 + i * bw; block(mb, w, m_max(s0, x - 0.42), m_min(s1, x + 0.42), FY, base + 1.25, 0, 0.21, scale(brick, 0.92)); }      // the piers' plinths
    block(mb, w, s0, s1, top - 0.95, top - 0.55, 0, 0.18, scale(brick, 1.08), true);               // the corbelled band
    for (double x = s0 + 0.35; x < s1 - 0.2; x += 0.46) block(mb, w, x - 0.11, x + 0.11, top - 1.17, top - 0.95, 0, 0.12, scale(brick, 1.03), true);     // and the dentils under it
    for (int i = 1; i < bays; i += 3) {                                                              // downspouts at the piers, from the roof's gutter
        const double x = s0 + i * bw + 0.5;
        block(mb, w, x - 0.07, x + 0.07, FY + 0.6, top - 0.6, 0.18, 0.32, K(0.24, 0.24, 0.23));
        block(mb, w, x - 0.12, x + 0.12, FY + 0.6, FY + 0.95, 0.18, 0.55, K(0.24, 0.24, 0.23));
    }
}
// the coping along the parapet's top round a rectangle
void coping(MeshBuilder& mb, double u0, double u1, double v0, double v1, double top) {
    box(mb, u0 - 0.18, u1 + 0.18, v0 - 0.18, v0 + 0.25, top, top + 0.16, STONE, STONE);
    box(mb, u0 - 0.18, u1 + 0.18, v1 - 0.25, v1 + 0.18, top, top + 0.16, STONE, STONE);
    box(mb, u0 - 0.18, u0 + 0.25, v0, v1, top, top + 0.16, STONE, STONE);
    box(mb, u1 - 0.25, u1 + 0.18, v0, v1, top, top + 0.16, STONE, STONE);
}
// a level face over the rectangle at y
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) { face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP); }

// ---- the car shop ----
// u -38.5..38.5 east and west, v -10.75..10.75 (the four tracks run through its west end at v = 7.45, 2.5, -2.45, -7.05: the
// yard's, src/gen/branches.cpp); walls to the parapet's top 8.4 m over the floor (the 1951 shadow, 15.8 m long, with the sun
// at 28 degrees), a low roof behind them.
const double SU0 = -38.5, SU1 = 38.5, SV0 = -10.75, SV1 = 10.75, STOP = 8.4;
const double TRK[4] = {7.45, 2.5, -2.45, -7.05}, DOOR_W = 2.05, DOOR_H = 6.7;
void car_shop(MeshBuilder& mb, double share) {
    const double b = FL, top = FL + STOP;
    // the south wall along the storage tracks: fifteen bays; the north wall west of the substation: five
    arched_wall(mb, wall(SU1, SV1, SU0, SV1, S), 0, SU1 - SU0, b, top, 15, 1.5, 5.0, share, BRICK);
    arched_wall(mb, wall(SU0, SV0, -13.5, SV0, S * -1.0), 0, -13.5 - SU0, b, top, 5, 1.5, 5.0, share, BRICK);
    if (CLOSE) rect(mb, wall(34.0, SV0, SU1, SV0, S * -1.0), 0, SU1 - 34.0, FY, top, 0, BRICK);
    // the east end: four bays, the middle two a door [ASSUMED]
    arched_wall(mb, wall(SU1, SV0, SU1, SV1, E), 0, SV1 - SV0, b, top, 4, 1.5, 5.0, share, BRICK);
    // the west end: the four track doors, open; the letterboard over them
    Wall w = wall(SU0, SV1, SU0, SV0, E * -1.0);          // (s runs north, from v = 10.75 to -10.75)
    Hole h[4];
    for (int k = 0; k < 4; k++) { const double sc = SV1 - TRK[k]; h[k] = Hole{sc - DOOR_W, sc + DOOR_W, b, b + DOOR_H}; }
    if (!CLOSE) {
        rect(mb, w, 0, w.len, FY, top, 0, BRICK);
        for (int k = 0; k < 4; k++) rect(mb, w, h[k].s0, h[k].s1, b, b + DOOR_H, 0.05, K(0.08, 0.07, 0.06, 0.35));
        block(mb, w, 2.0, w.len - 2.0, b + DOOR_H + 0.55, b + DOOR_H + 1.33, 0, 0.14, STONE);                 // the letterboard
    } else {
        holed(mb, w, 0, w.len, FY, top, h, 4, BRICK);
        for (int k = 0; k < 4; k++) {
            // the opening's reveals 0.5 m deep, the steel lintel, the dark shop beyond (its lamps light it after dark)
            window(mb, w, h[k], 0.5, 1, 1, DARK, BRICK, SASH, 0.0, false);
            block(mb, w, h[k].s0 - 0.25, h[k].s1 + 0.25, b + DOOR_H, b + DOOR_H + 0.42, 0, 0.07, LINTEL);
            // the door leaves, folded back inside against the reveals: tall panelled doors glazed above (photographs, 1949-52)
            for (int sd = 0; sd < 2; sd++) {
                const double s = sd ? h[k].s1 - 0.08 : h[k].s0 + 0.08;
                face(mb, w.W(s, b, -0.5), w.W(s, b + DOOR_H - 0.1, -0.5), w.W(s, b + DOOR_H - 0.1, -2.5), w.W(s, b, -2.5), DOOR, w.t * (sd ? -1.0 : 1.0));
                face(mb, w.W(s + (sd ? -0.01 : 0.01), b + 3.6, -0.7), w.W(s + (sd ? -0.01 : 0.01), b + 6.2, -0.7), w.W(s + (sd ? -0.01 : 0.01), b + 6.2, -2.3), w.W(s + (sd ? -0.01 : 0.01), b + 3.6, -2.3), glass(70 + k * 2 + sd, 5, 0.9), w.t * (sd ? -1.0 : 1.0));
            }
        }
        for (int i = 0; i < 5; i++) {                                                     // the piers' stone caps and the bases
            const double s = i == 0 ? 0 : i == 4 ? w.len : (h[i - 1].s1 + h[i].s0) / 2;
            block(mb, w, m_max(0.0, s - 0.55), m_min(w.len, s + 0.55), FY, b + 0.5, 0, 0.12, STONE);
        }
        // the letterboard: a stone panel over the middle doors, lettered as the original was
        const double ls0 = 2.0, ls1 = w.len - 2.0, ly0 = b + DOOR_H + 0.55, ly1 = ly0 + 0.78;
        block(mb, w, ls0, ls1, ly0, ly1, 0, 0.14, STONE, true);
        const V3 o = w.W((ls0 + ls1) / 2, (ly0 + ly1) / 2, 0.16);
        text3(mb, o, cross(w.n * -1.0, UP), UP, w.n, "CHICAGO AND MILWAUKEE ELECTRIC RAILWAY 1908", 0.40, 0.055, 1.6, K(0.28, 0.26, 0.23));
        block(mb, w, 0, w.len, top - 0.95, top - 0.55, 0, 0.18, scale(BRICK, 1.08), true);
        for (double x = 0.35; x < w.len - 0.2; x += 0.46) block(mb, w, x - 0.11, x + 0.11, top - 1.17, top - 0.95, 0, 0.12, scale(BRICK, 1.03), true);
        for (int k = 0; k < 5; k++) { const double sx = k == 0 ? 0.6 : k == 4 ? w.len - 0.6 : (h[k - 1].s1 + h[k].s0) / 2; gooseneck(mb, w, sx, b + 4.6); }
        Wall wsouth = wall(SU1, SV1, SU0, SV1, S);
        for (int i = 1; i < 15; i += 3) gooseneck(mb, wsouth, i * (SU1 - SU0) / 15.0, b + 4.4);
    }
    coping(mb, SU0, SU1, SV0, SV1, top);
    // the roof: low slopes from 7.6 m at the side walls to 8.25 m along the middle, tarred; five skylights along the ridge and
    // a ventilator between each (the light and dark marks down its middle on the 1951 photograph)
    const double ye = FL + 7.6, yr = FL + 8.25;
    face(mb, P(SU0, SV0, ye), P(SU1, SV0, ye), P(SU1, 0, yr), P(SU0, 0, yr), TAR, UP + S * -0.3);
    face(mb, P(SU0, 0, yr), P(SU1, 0, yr), P(SU1, SV1, ye), P(SU0, SV1, ye), scale(TAR, 1.08), UP + S * 0.3);
    rect(mb, wall(SU0, SV1, SU1, SV1, S * -1.0), 0, SU1 - SU0, ye, top, 0.35, scale(BRICK, 0.8));         // (the parapets' backs)
    rect(mb, wall(SU0, SV0, SU1, SV0, S), 0, SU1 - SU0, ye, top, 0.35, scale(BRICK, 0.8));
    const double sky[5][2] = {{-31, -24}, {-17, -9}, {-2, 6}, {12, 20}, {26.5, 32}}, vent[5] = {-33.5, -19, -4.5, 9.5, 24};
    for (int k = 0; k < 5; k++) {
        const double u0 = sky[k][0], u1 = sky[k][1];
        if (!CLOSE) { box(mb, u0, u1, -1.3, 1.3, yr - 0.1, yr + 0.55, SASH, K(0.55, 0.60, 0.62)); continue; }
        box(mb, u0, u1, -1.3, 1.3, yr - 0.25, yr + 0.35, SASH, SASH, false);
        face(mb, P(u0, -1.3, yr + 0.35), P(u1, -1.3, yr + 0.35), P(u1, 0, yr + 0.95), P(u0, 0, yr + 0.95), glass(90 + k, 1, 0.8, K(0.50, 0.56, 0.58)), UP + S * -0.4);
        face(mb, P(u0, 0, yr + 0.95), P(u1, 0, yr + 0.95), P(u1, 1.3, yr + 0.35), P(u0, 1.3, yr + 0.35), glass(95 + k, 1, 0.8, K(0.53, 0.58, 0.60)), UP + S * 0.4);
        tri(mb, P(u0, -1.3, yr + 0.35), P(u0, 1.3, yr + 0.35), P(u0, 0, yr + 0.95), SASH, E * -1.0);
        tri(mb, P(u1, -1.3, yr + 0.35), P(u1, 1.3, yr + 0.35), P(u1, 0, yr + 0.95), SASH, E);
        for (int j = 1; j < 6; j++) { const double u = u0 + (u1 - u0) * j / 6; face(mb, P(u - 0.04, -1.3, yr + 0.37), P(u + 0.04, -1.3, yr + 0.37), P(u + 0.04, 0, yr + 0.97), P(u - 0.04, 0, yr + 0.97), SASH, UP + S * -0.4); face(mb, P(u - 0.04, 0, yr + 0.97), P(u + 0.04, 0, yr + 0.97), P(u + 0.04, 1.3, yr + 0.37), P(u - 0.04, 1.3, yr + 0.37), SASH, UP + S * 0.4); }
    }
    for (int k = 0; k < 5; k++) {                                                         // the ventilators: a drum and its cap
        const double u = vent[k];
        if (!CLOSE) { box(mb, u - 0.55, u + 0.55, -0.55, 0.55, yr - 0.1, yr + 1.25, K(0.34, 0.34, 0.33), K(0.33, 0.33, 0.33)); continue; }
        box(mb, u - 0.45, u + 0.45, -0.45, 0.45, yr - 0.1, yr + 1.0, K(0.36, 0.36, 0.35), K(0.36, 0.36, 0.35), false);
        box(mb, u - 0.65, u + 0.65, -0.65, 0.65, yr + 1.0, yr + 1.25, K(0.30, 0.30, 0.30), K(0.33, 0.33, 0.33));
    }
    if (!CLOSE) return;
    // inside, seen through the doors: the floor at the rails, the walls' inner faces, the roof's underside, a row of lamps over
    // each track (lit after dark, alpha 0), and the pits between the rails left out [the inside ASSUMED]
    const double iu0 = SU0 + 0.5, iu1 = SU1 - 0.5, iv0 = SV0 + 0.5, iv1 = SV1 - 0.5;
    face(mb, P(iu0, iv0, b - 0.02), P(iu1, iv0, b - 0.02), P(iu1, iv1, b - 0.02), P(iu0, iv1, b - 0.02), FLOOR, UP);
    face(mb, P(iu0, iv0, b), P(iu1, iv0, b), P(iu1, iv0, ye), P(iu0, iv0, ye), INSIDE, S);
    face(mb, P(iu0, iv1, b), P(iu1, iv1, b), P(iu1, iv1, ye), P(iu0, iv1, ye), INSIDE, S * -1.0);
    face(mb, P(iu1, iv0, b), P(iu1, iv1, b), P(iu1, iv1, ye), P(iu1, iv0, ye), scale(INSIDE, 0.9), E * -1.0);
    face(mb, P(iu0, iv0, ye - 0.3), P(iu1, iv0, ye - 0.3), P(iu1, 0, yr - 0.3), P(iu0, 0, yr - 0.3), scale(INSIDE, 0.8), UP * -1.0);
    face(mb, P(iu0, 0, yr - 0.3), P(iu1, 0, yr - 0.3), P(iu1, iv1, ye - 0.3), P(iu0, iv1, ye - 0.3), scale(INSIDE, 0.8), UP * -1.0);
    for (int k = 0; k < 4; k++) {
        for (double u = iu0 + 6; u < iu1 - 3; u += 12) box(mb, u - 0.25, u + 0.25, TRK[k] + 1.6, TRK[k] + 2.1, ye - 0.9, ye - 0.75, K(0.98, 0.92, 0.74, 0.0), K(0.98, 0.92, 0.74, 0.0));
        face(mb, P(iu0 + 4, TRK[k] - 0.62, b - 0.005), P(iu1 - 2, TRK[k] - 0.62, b - 0.005), P(iu1 - 2, TRK[k] + 0.62, b - 0.005), P(iu0 + 4, TRK[k] + 0.62, b - 0.005), K(0.05, 0.05, 0.05), UP);      // the pit between the rails
    }
    coach(mb, -31.0, -13.5, TRK[1], b, 0);
    coach(mb, -24.0, -6.5, TRK[3], b, 1);
    for (int k = 0; k < 6; k++) box(mb, -20.0 + k * 9.0, -17.6 + k * 9.0, iv0 + 0.05, iv0 + 0.8, b, b + 0.95, K(0.30, 0.24, 0.18), K(0.36, 0.30, 0.22));      // workbenches along the north wall
    // the trusses across under the roof, every 6.4 m [ASSUMED]
    for (double u = iu0 + 3.2; u < iu1; u += 6.4) {
        box(mb, u - 0.12, u + 0.12, iv0, iv1, ye - 1.1, ye - 0.9, K(0.18, 0.18, 0.18), K(0.18, 0.18, 0.18));
        face(mb, P(u, iv0, ye - 0.9), P(u, 0, yr - 0.35), P(u + 0.01, 0, yr - 0.35), P(u + 0.01, iv0, ye - 0.9), K(0.18, 0.18, 0.18), E);
        face(mb, P(u, 0, yr - 0.35), P(u, iv1, ye - 0.9), P(u + 0.01, iv1, ye - 0.9), P(u + 0.01, 0, yr - 0.35), K(0.18, 0.18, 0.18), E);
    }
}

// ---- the substation and the rooms east of it, against the shop's north wall ----
// u -13.5..34, v -27.25..-10.75: the substation hall from u -13.5 to 12, 8.8 m (its 1951 shadow, 16.5 m); the rooms east of it
// 6.6 m [ESTIMATED]. The hall's west end (Birney cars at the shops, 1948): a round-headed window and the substation track's
// door, its leaves braced with crossed timbers.
void substation(MeshBuilder& mb, double share) {
    const double b = FL, top = FL + 8.8, tl = FL + 6.6, v0 = -27.25, v1 = SV0;
    // west end
    Wall w = wall(-13.5, v1, -13.5, v0, E * -1.0);      // (s runs north)
    const double dc = v1 - (-17.75);                     // the substation track
    if (!CLOSE) {
        rect(mb, w, 0, w.len, FY, top, 0, BRICK);
        rect(mb, w, dc - 1.9, dc + 1.9, b, b + 5.2, 0.05, DOOR);
        rect(mb, w, 11.0, 13.8, b + 1.6, b + 7.0, 0.05, glass(120, 1, share));
    } else {
        Hole h[2] = {{dc - 1.9, dc + 1.9, b, b + 5.2}, {11.0, 13.8, b + 1.6, b + 7.0}};
        holed(mb, w, 0, w.len, FY, b + 7.0, h, 2, BRICK);
        rect(mb, w, 0, w.len, b + 7.0, top, 0, BRICK);
        window(mb, w, h[0], 0.12, 1, 1, DOOR, BRICK, DOOR, 0.0);
        for (int sd = 0; sd < 2; sd++) {                 // the door's two leaves: battens, and crossed braces
            const double s0 = sd ? dc : h[0].s0, s1 = sd ? h[0].s1 : dc;
            rect(mb, w, s0 + 0.02, s1 - 0.02, b, b + 5.2, -0.1, scale(DOOR, 1.08));
            for (int k = 0; k < 2; k++) {
                const double ya = b + 0.2 + k * 2.5, yb = ya + 2.4;
                face(mb, w.W(s0 + 0.15, ya, -0.07), w.W(s0 + 0.4, ya, -0.07), w.W(s1 - 0.15, yb, -0.07), w.W(s1 - 0.4, yb, -0.07), scale(DOOR, 0.8), w.n);
                face(mb, w.W(s1 - 0.4, ya, -0.07), w.W(s1 - 0.15, ya, -0.07), w.W(s0 + 0.4, yb, -0.07), w.W(s0 + 0.15, yb, -0.07), scale(DOOR, 0.8), w.n);
            }
        }
        block(mb, w, h[0].s0 - 0.2, h[0].s1 + 0.2, b + 5.2, b + 5.55, 0, 0.07, LINTEL);
        gooseneck(mb, w, dc, b + 5.7);                                                   // a lamp over the door [ASSUMED]
        const Col g = glass(120, 1, share);
        window(mb, w, Hole{11.0, 13.8, b + 1.6, b + 5.6}, 0.3, 4, 4, g, BRICK, SASH, 0.045, true, false);
        arch_head(mb, w, 12.4, 1.4, b + 5.6, 0.3, BRICK, g, 10);
        block(mb, w, 10.85, 13.95, b + 1.44, b + 1.6, 0, 0.1, STONE);
        for (int i = 0; i < 3; i++) { const double x = i == 0 ? 0.3 : i == 1 ? 8.6 : w.len - 0.3; block(mb, w, x - 0.32, x + 0.32, FY, top - 0.55, 0, 0.16, scale(BRICK, 1.05)); }
        block(mb, w, 0, w.len, top - 1.4, top - 0.55, 0, 0.12, scale(BRICK, 1.06), true);     // the recessed frieze's frame
        rect(mb, w, 0.7, w.len - 0.7, top - 1.3, top - 0.65, 0.05, scale(BRICK, 0.92));
    }
    // north wall of the hall and of the rooms
    arched_wall(mb, wall(-13.5, v0, 12.0, v0, S * -1.0), 0, 25.5, b, top, 5, 1.6, 5.4, share, BRICK);
    {
        Wall wn = wall(12.0, v0, 34.0, v0, S * -1.0);
        if (!CLOSE) {
            rect(mb, wn, 0, wn.len, FY, tl, 0, BRICK2);
            for (int i = 0; i < 6; i++) if (i != 2) { const double sc = 1.8 + i * 3.7; rect(mb, wn, sc - 0.7, sc + 0.7, b + 1.2, b + 3.4, 0.05, glass(130 + i, 1, share)); }
        } else {
            Hole h[8]; int nh = 0;
            for (int i = 0; i < 6; i++) { const double sc = 1.8 + i * 3.7; h[nh++] = i == 2 ? Hole{sc - 0.6, sc + 0.6, b, b + 2.3} : Hole{sc - 0.7, sc + 0.7, b + 1.2, b + 3.4}; }
            holed(mb, wn, 0, wn.len, FY, tl, h, nh, BRICK2);
            for (int i = 0; i < nh; i++) window(mb, wn, h[i], 0.2, i == 2 ? 1 : 2, i == 2 ? 1 : 2, i == 2 ? DOOR : glass(130 + i, 1, share), BRICK2, SASH, i == 2 ? 0 : 0.04);
            block(mb, wn, 0, wn.len, tl - 0.5, tl - 0.25, 0, 0.12, scale(BRICK2, 1.08), true);
        }
    }
    // east end of the rooms
    {
        Wall we = wall(34.0, v0, 34.0, v1, E);
        if (!CLOSE) rect(mb, we, 0, we.len, FY, tl, 0, BRICK2);
        else {
            Hole h[3] = {{2.5, 3.9, b + 1.2, b + 3.4}, {7.0, 8.4, b + 1.2, b + 3.4}, {11.5, 12.9, b + 1.2, b + 3.4}};
            holed(mb, we, 0, we.len, FY, tl, h, 3, BRICK2);
            for (int i = 0; i < 3; i++) window(mb, we, h[i], 0.2, 2, 2, glass(140 + i, 1, share), BRICK2, SASH, 0.04);
        }
    }
    // the hall's east wall above the rooms' roof
    if (CLOSE) rect(mb, wall(12.0, v0, 12.0, v1, E), 0, v1 - v0, tl, top, 0, BRICK);
    coping(mb, -13.5, 12.0, v0, v1, top);
    box(mb, 12.0, 34.0, v0 - 0.15, v1, tl, tl + 0.14, STONE, STONE, false);
    lid(mb, -13.3, 11.8, v0 + 0.2, v1, top - 0.6, TAR);
    lid(mb, 12.0, 34.0, v0, v1, tl - 0.15, TAR);
    {                                                                               // a chimney, and the hall's roof ventilator
        box(mb, 27.0, 28.4, -24.0, -22.6, tl - 0.2, tl + 2.6, BRICK2, K(0.12, 0.12, 0.12));
        box(mb, -1.0, 0.2, -19.6, -18.4, top - 0.7, top + 0.9, K(0.36, 0.36, 0.35), K(0.33, 0.33, 0.33));
    }
}

// ---- the store house, south of the storage tracks ----
// u -30.5..0, v 48.25..63.25; eaves 4.4 m, ridge 6.7 m (its 1951 shadow, 12.5 m) running east and west; light painted walls,
// a tarred roof; three loading doors to the store house track [walls, doors and colours ESTIMATED: the gabled light building
// in Don Ross's photograph of the yard, 1948]
void store_house(MeshBuilder& mb, double share, double fl) {
    const double u0 = -30.5, u1 = 0.0, v0 = 48.25, v1 = 63.25, ye = fl + 4.4, yr = fl + 6.7, vm = (v0 + v1) / 2;
    const Col wl = K(0.70, 0.68, 0.62);
    Wall wn = wall(u0, v0, u1, v0, S * -1.0), ws = wall(u1, v1, u0, v1, S);
    if (!CLOSE) {
        rect(mb, wn, 0, wn.len, FY, ye, 0, wl); rect(mb, ws, 0, ws.len, FY, ye, 0, wl);
        for (int i = 0; i < 3; i++) { const double sc = 5.0 + i * 10.25; rect(mb, wn, sc - 1.4, sc + 1.4, fl + 1.0, fl + 3.6, 0.05, DOOR); }
        for (int i = 0; i < 4; i++) { const double sc = 3.8 + i * 7.6; rect(mb, ws, sc - 0.6, sc + 0.6, fl + 1.6, fl + 3.4, 0.05, glass(160 + i, 1, share)); }
    }
    else {
        Hole h[6]; int nh = 0;
        for (int i = 0; i < 3; i++) { const double sc = 5.0 + i * 10.25; h[nh++] = Hole{sc - 1.4, sc + 1.4, fl + 1.0, fl + 3.6}; }
        for (int i = 0; i < 3; i++) { const double sc = 10.1 + i * 10.25; if (sc < wn.len - 1) h[nh++] = Hole{sc - 0.6, sc + 0.6, fl + 2.0, fl + 3.4}; }
        holed(mb, wn, 0, wn.len, FY, ye, h, nh, wl);
        for (int i = 0; i < nh; i++) window(mb, wn, h[i], 0.12, i < 3 ? 1 : 2, i < 3 ? 1 : 2, i < 3 ? DOOR : glass(150 + i, 1, share), wl, SASH, i < 3 ? 0 : 0.04);
        for (int i = 0; i < 3; i++) box(mb, u0 + 5.0 + i * 10.25 - 1.7, u0 + 5.0 + i * 10.25 + 1.7, v0 - 1.4, v0, FY, fl + 1.0, CONC, scale(CONC, 1.05));      // the dock at each door
        for (int i = 0; i < 3; i++) gooseneck(mb, wn, 5.0 + i * 10.25, fl + 3.65);                                  // and a lamp over it [ASSUMED]
        Hole hs[4]; for (int i = 0; i < 4; i++) { const double sc = 3.8 + i * 7.6; hs[i] = Hole{sc - 0.6, sc + 0.6, fl + 1.6, fl + 3.4}; }
        holed(mb, ws, 0, ws.len, FY, ye, hs, 4, wl);
        for (int i = 0; i < 4; i++) window(mb, ws, hs[i], 0.12, 2, 2, glass(160 + i, 1, share), wl, SASH, 0.04);
    }
    for (int e = 0; e < 2; e++) {                                                       // the gable ends
        const double u = e ? u1 : u0;
        Wall w = wall(u, e ? v0 : v1, u, e ? v1 : v0, E * (e ? 1.0 : -1.0));
        rect(mb, w, 0, w.len, FY, ye, 0, wl);
        tri(mb, P(u, v0, ye), P(u, v1, ye), P(u, vm, yr), wl, E * (e ? 1.0 : -1.0));
        if (CLOSE) { Hole hh{w.len / 2 - 1.5, w.len / 2 + 1.5, fl + 0.3, fl + 3.4}; window(mb, w, hh, 0.1, 1, 1, DOOR, wl, DOOR, 0); }
    }
    face(mb, P(u0 - 0.3, v0 - 0.5, ye - 0.2), P(u1 + 0.3, v0 - 0.5, ye - 0.2), P(u1 + 0.3, vm, yr), P(u0 - 0.3, vm, yr), ROOF, UP + S * -1.0);
    face(mb, P(u0 - 0.3, vm, yr), P(u1 + 0.3, vm, yr), P(u1 + 0.3, v1 + 0.5, ye - 0.2), P(u0 - 0.3, v1 + 0.5, ye - 0.2), scale(ROOF, 0.9), UP + S);
    box(mb, -8.0, -6.8, 55.0, 56.2, yr - 1.2, yr + 1.0, BRICK2, K(0.12, 0.12, 0.12));                    // the stove's chimney
    if (!CLOSE) return;
    // the trim: corner boards, the fascia and gutter along each eave and their downspouts, the ridge's cap, a louvre in each gable
    const Col tr = K(0.80, 0.79, 0.74), gut = K(0.36, 0.36, 0.34);
    for (int e = 0; e < 2; e++) for (int f = 0; f < 2; f++) box(mb, (e ? u1 - 0.12 : u0 - 0.04), (e ? u1 + 0.04 : u0 + 0.12), (f ? v1 - 0.12 : v0 - 0.04), (f ? v1 + 0.04 : v0 + 0.12), FY, ye, tr, tr, false);
    for (int f = 0; f < 2; f++) {
        const double vv = f ? v1 + 0.42 : v0 - 0.58;
        box(mb, u0 - 0.3, u1 + 0.3, vv, vv + 0.16, ye - 0.42, ye - 0.16, tr, tr);
        box(mb, u0 - 0.3, u1 + 0.3, f ? vv + 0.16 : vv - 0.14, f ? vv + 0.30 : vv, ye - 0.40, ye - 0.26, gut, gut);
        for (int k = 0; k < 2; k++) { const double u = k ? u1 - 0.6 : u0 + 0.6; box(mb, u - 0.06, u + 0.06, (f ? v1 + 0.06 : v0 - 0.18), (f ? v1 + 0.18 : v0 - 0.06), FY + 0.5, ye - 0.3, gut, gut); }
    }
    box(mb, u0 - 0.3, u1 + 0.3, vm - 0.14, vm + 0.14, yr - 0.02, yr + 0.12, scale(ROOF, 0.8), scale(ROOF, 0.8));
    for (int e = 0; e < 2; e++) {
        const double u = e ? u1 + 0.05 : u0 - 0.05; const V3 out = E * (e ? 1.0 : -1.0);
        face(mb, P(u, vm - 0.6, ye + 0.6), P(u, vm + 0.6, ye + 0.6), P(u, vm + 0.6, ye + 1.5), P(u, vm - 0.6, ye + 1.5), K(0.25, 0.24, 0.22), out);
        for (int k = 1; k < 5; k++) face(mb, P(u + (e ? 0.02 : -0.02), vm - 0.6, ye + 0.6 + 0.18 * k), P(u + (e ? 0.02 : -0.02), vm + 0.6, ye + 0.6 + 0.18 * k), P(u + (e ? 0.02 : -0.02), vm + 0.6, ye + 0.66 + 0.18 * k), P(u + (e ? 0.02 : -0.02), vm - 0.6, ye + 0.66 + 0.18 * k), tr, out);
    }
}

// ---- the building north of the yard, on Klondike Street ----
// u -53.5..-4, v -72.25..-56.75; one storey, 5.3 m (its 1951 shadow, 10 m); light walls, steel sash, a flat roof [its use not
// found; walls and windows ESTIMATED, as the long light building with tall windows behind the Electroliner at Harrison Street]
void north_building(MeshBuilder& mb, double share) {
    const double u0 = -53.5, u1 = -4.0, v0 = -72.25, v1 = -56.75;
    const double g = m_min(m_min(gy(u0, v0), gy(u1, v0)), m_min(gy(u0, v1), gy(u1, v1))), gt = m_max(m_max(gy(u0, v0), gy(u1, v0)), m_max(gy(u0, v1), gy(u1, v1)));
    const double b = gt + 0.15, top = b + 5.3;
    const V3 outs[4] = {S * -1.0, E, S, E * -1.0};
    const double cu[5] = {u0, u1, u1, u0, u0}, cv[5] = {v0, v0, v1, v1, v0};
    for (int i = 0; i < 4; i++) {
        Wall w = wall(cu[i], cv[i], cu[i + 1], cv[i + 1], outs[i]);
        if (!CLOSE) {
            rect(mb, w, 0, w.len, g - 0.5, top, 0, CREAM);
            const int nf = (int)m_max(1.0, m_floor(w.len / 4.2));
            for (int k = 0; k < nf; k++) { const double sc = (k + 0.5) * w.len / nf; rect(mb, w, sc - 1.4, sc + 1.4, b + 1.2, b + 4.0, 0.05, glass(170 + i * 13 + k, 1, share, K(0.20, 0.23, 0.25))); }
            block(mb, w, 0, w.len, top - 0.45, top, 0, 0.1, scale(CREAM, 1.05));
            continue;
        }
        const int nb = (int)m_max(1.0, m_floor(w.len / 4.2)); const double bw = w.len / nb;
        Hole h[16]; int nh = 0;
        for (int k = 0; k < nb && nh < 16; k++) {
            const double sc = (k + 0.5) * bw;
            if ((i == 2 && (k == 2 || k == nb - 3)) || (i == 3 && k == nb / 2)) h[nh++] = Hole{sc - 1.4, sc + 1.4, b, b + 3.4};      // doors
            else h[nh++] = Hole{sc - bw * 0.36, sc + bw * 0.36, b + 1.2, b + 4.0};
        }
        holed(mb, w, 0, w.len, g - 0.6, top, h, nh, CREAM);
        for (int k = 0; k < nh; k++) {
            const bool door = h[k].y0 < b + 0.1;
            window(mb, w, h[k], 0.15, door ? 1 : 4, door ? 1 : 3, door ? K(0.30, 0.31, 0.30) : glass(180 + i * 17 + k, 1, share, K(0.24, 0.27, 0.28)), CREAM, SASH, door ? 0 : 0.04);
            if (door) { gooseneck(mb, w, (h[k].s0 + h[k].s1) / 2, b + 3.55); block(mb, w, h[k].s0 - 0.3, h[k].s1 + 0.3, g - 0.3, b, 0, 0.9, CONC); }      // its lamp [ASSUMED] and step
        }
        block(mb, w, 0, w.len, top - 0.45, top, 0, 0.1, scale(CREAM, 1.05));
        block(mb, w, 0, w.len, g - 0.6, b + 0.6, 0, 0.06, K(0.55, 0.53, 0.50));
    }
    lid(mb, u0, u1, v0, v1, top - 0.35, TAR);
    if (!CLOSE) return;
    coping(mb, u0, u1, v0, v1, top);
    const Col gut = K(0.36, 0.36, 0.34);
    for (double u = u0 + 6.0; u < u1 - 3; u += 12.0)                                             // downspouts on the long walls
        for (int f = 0; f < 2; f++) box(mb, u - 0.07, u + 0.07, f ? v1 : v0 - 0.14, f ? v1 + 0.14 : v0, g - 0.2, top - 0.2, gut, gut);
}

// ---- west of the main line at Harrison Avenue: the frame building and the freight shed ----
// u -93.6..-86.4: the frame building v -111.75..-95.75, two storeys (eaves 6.4 m) under a hipped roof; the shed on to
// v -64.75, its dock 1.0 m high under a roof on posts 3.8 m over the ground (its 1951 shadow, about 7 m). Dark clapboard, white
// trim (the colour postcard of the Electroliner at Harrison Street; photographs of 1947-49) [places and sizes ESTIMATED]
void west_buildings(MeshBuilder& mb, double share) {
    const double u0 = -93.6, u1 = -86.4, v0 = -111.75, v1 = -95.75, vs = -64.75;
    const double g = m_max(m_max(gy(u0, v0), gy(u1, v0)), m_max(gy(u0, v1), gy(u1, v1))), gl = m_min(m_min(gy(u0, v0), gy(u1, v0)), m_min(gy(u0, v1), gy(u1, v1)));
    const double b = g + 0.3, ye = b + 6.4;
    const V3 outs[4] = {S * -1.0, E, S, E * -1.0};
    const double cu[5] = {u0, u1, u1, u0, u0}, cv[5] = {v0, v0, v1, v1, v0};
    for (int i = 0; i < 4; i++) {
        Wall w = wall(cu[i], cv[i], cu[i + 1], cv[i + 1], outs[i]);
        rect(mb, w, 0, w.len, gl - 0.5, b, 0.02, K(0.50, 0.48, 0.45));                     // the foundation
        if (!CLOSE) {
            rect(mb, w, 0, w.len, b, ye, 0, CLAP);
            const int nf = (int)m_max(1.0, m_floor(w.len / 2.3));
            for (int f = 0; f < 2; f++) for (int k = 0; k < nf; k++) { const double sc = (k + 0.5) * w.len / nf; rect(mb, w, sc - 0.48, sc + 0.48, b + 0.9 + f * 3.1, b + 2.5 + f * 3.1, 0.05, glass(200 + i * 29 + f * 7 + k, 1, share)); }
            continue;
        }
        const int nb = (int)m_max(1.0, m_floor(w.len / 2.3)); const double bw = w.len / nb;
        Hole h[24]; int nh = 0;
        for (int f = 0; f < 2; f++)
            for (int k = 0; k < nb && nh < 24; k++) {
                const double sc = (k + 0.5) * bw;
                if (f == 0 && ((i == 1 && k == nb / 2) || (i == 2 && k == 1))) h[nh++] = Hole{sc - 0.55, sc + 0.55, b, b + 2.3};
                else h[nh++] = Hole{sc - 0.48, sc + 0.48, b + 0.9 + f * 3.1, b + 2.5 + f * 3.1};
            }
        holed(mb, w, 0, w.len, b, ye, h, nh, CLAP);
        for (int k = 0; k < nh; k++) {
            const bool door = h[k].y0 < b + 0.1;
            window(mb, w, h[k], 0.1, door ? 1 : 2, door ? 1 : 2, door ? K(0.32, 0.24, 0.16) : glass(210 + i * 31 + k, 1, share), CLAP, TRIM, door ? 0 : 0.035);
            block(mb, w, h[k].s0 - 0.12, h[k].s1 + 0.12, h[k].y1, h[k].y1 + 0.12, 0, 0.05, TRIM);      // the white casings
            block(mb, w, h[k].s0 - 0.12, h[k].s0, h[k].y0, h[k].y1, 0, 0.05, TRIM);
            block(mb, w, h[k].s1, h[k].s1 + 0.12, h[k].y0, h[k].y1, 0, 0.05, TRIM);
        }
        for (int c = 0; c < 2; c++) block(mb, w, c ? w.len - 0.15 : 0, c ? w.len : 0.15, b, ye, 0, 0.05, TRIM);      // corner boards
        block(mb, w, 0, w.len, b + 3.05, b + 3.2, 0, 0.04, scale(CLAP, 1.15));                                          // the belt course
    }
    // the hipped roof: eaves out 0.5 m, its ridge along the building
    {
        const double ox = 0.5, r = 2.1, um = (u0 + u1) / 2;
        const V3 a = P(u0 - ox, v0 - ox, ye), bb = P(u1 + ox, v0 - ox, ye), c = P(u1 + ox, v1 + ox, ye), d = P(u0 - ox, v1 + ox, ye);
        const V3 r0 = P(um, v0 + 3.6, ye + r), r1 = P(um, v1 - 3.6, ye + r);
        face(mb, d, a, r0, r1, ROOF, E * -1.0 + UP); face(mb, bb, c, r1, r0, scale(ROOF, 0.9), E + UP);
        tri(mb, a, bb, r0, scale(ROOF, 0.95), S * -1.0 + UP); tri(mb, c, d, r1, scale(ROOF, 0.85), S + UP);
        if (CLOSE) lid(mb, u0 - ox, u1 + ox, v0 - ox, v1 + ox, ye - 0.01, scale(ROOF, 0.5));
        box(mb, um - 0.5, um + 0.5, -104.5, -103.5, ye + 1.0, ye + 3.2, BRICK2, K(0.12, 0.12, 0.12));      // the chimney
    }
    // the freight shed: a dock, a roof on posts, the west wall boarded
    const double gs = m_min(m_min(gy(u0, v1), gy(u1, v1)), m_min(gy(u0, vs), gy(u1, vs))), dock = m_max(gs, g - 0.3) + 1.0, ys = dock + 2.8;
    box(mb, u0, u1, v1, vs, gs - 0.5, dock, K(0.46, 0.44, 0.41), K(0.42, 0.38, 0.32));
    face(mb, P(u0 - 0.6, v1, ys), P(u1 + 0.6, v1, ys + 0.5), P(u1 + 0.6, vs, ys + 0.5), P(u0 - 0.6, vs, ys), ROOF, UP + E * -0.2);
    if (CLOSE) face(mb, P(u0 - 0.6, v1, ys - 0.02), P(u1 + 0.6, v1, ys + 0.48), P(u1 + 0.6, vs, ys + 0.48), P(u0 - 0.6, vs, ys - 0.02), scale(SHED, 0.6), UP * -1.0);
    rect(mb, wall(u0, vs, u0, v1, E * -1.0), 0, vs - v1, dock, ys, 0, SHED);
    if (CLOSE) {
        rect(mb, wall(u0, v1, u1, v1, S * -1.0), 0, u1 - u0, dock, ys, 0, SHED);
        for (double v = v1 + 3.4; v < vs - 0.5; v += 3.45) { box(mb, u1 - 0.3, u1 - 0.1, v - 0.1, v + 0.1, dock, ys + 0.45, SHED, SHED, false); }
        box(mb, u0 + 0.1, u0 + 0.3, vs - 0.3, vs - 0.1, dock, ys, SHED, SHED, false);
    }
    for (int k = 0; k < 6; k++) { const double v = v1 + 4.0 + k * 4.8; box(mb, u0 + 1.0, u0 + 2.4, v, v + 1.0, dock, dock + 1.1 + 0.3 * hash2(k, 3), K(0.42, 0.36, 0.28), K(0.48, 0.42, 0.33)); }      // freight on the dock
}

// ---- switch stands ----
// at the points of every switch in the yard (each of its tracks' first point lies on the track it leaves): a ground throw on
// its long head-block timbers beside the points, the side away from where the track goes, with its target and its lamp (lit
// after dark) [the stands' form from photographs of the yard's ladder, 1948-1950s; their places follow the tracks]
void switch_stands(MeshBuilder& mb) {
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (!(p.kind & 262144) || p.next < 0 || (i > 0 && BRANCH_RAILS[i - 1].next == i)) continue;      // the first point of a yard track
        int k = i, st = 0;
        while (st < 2 && BRANCH_RAILS[k].next >= 0) { k = BRANCH_RAILS[k].next; st++; }
        const SceneRail& q = BRANCH_RAILS[p.next]; const SceneRail& r = BRANCH_RAILS[k];
        V3 t = normalize(V3{q.x - p.x, 0, q.z - p.z}); const V3 side = cross(t, UP);
        const double bend = dot(V3{r.x - p.x, 0, r.z - p.z}, side);                  // which way the track draws off
        const V3 at = V3{p.x, p.y, p.z} + t * 1.6 + side * (bend > 0 ? -2.3 : 2.3);
        const V3 o = V3{at.x - WX, at.y - WG, at.z - WZ};
        const V3 sd = side * (bend > 0 ? -1.0 : 1.0);
        auto bx = [&](V3 c, double hx, double hz, double y0, double y1, Col col) {
            const V3 ax = t * hx, az = sd * hz;
            const V3 a = c + ax * -1.0 + az * -1.0, b2 = c + ax + az * -1.0, c2 = c + ax + az, d = c + ax * -1.0 + az;
            const V3 lo = {0, y0, 0}, hi = {0, y1, 0};
            face(mb, a + lo, b2 + lo, b2 + hi, a + hi, col, az * -1.0); face(mb, d + lo, c2 + lo, c2 + hi, d + hi, col, az);
            face(mb, a + lo, d + lo, d + hi, a + hi, scale(col, 0.85), ax * -1.0); face(mb, b2 + lo, c2 + lo, c2 + hi, b2 + hi, scale(col, 0.85), ax);
            face(mb, a + hi, b2 + hi, c2 + hi, d + hi, scale(col, 1.1), UP);
        };
        bx(o + sd * -0.9, 0.18, 1.9, -0.32, -0.12, K(0.24, 0.19, 0.14));                     // the head-block timbers
        bx(o + t * 0.6 + sd * -0.9, 0.18, 1.9, -0.32, -0.12, K(0.24, 0.19, 0.14));
        bx(o, 0.22, 0.22, -0.12, 0.25, K(0.16, 0.16, 0.17));                                  // the stand
        bx(o, 0.03, 0.03, 0.25, 1.05, K(0.16, 0.16, 0.17));                                   // its spindle
        bx(o + V3{0, 0, 0}, 0.02, 0.24, 0.80, 1.00, K(0.62, 0.10, 0.08));                    // the target, red across the track
        bx(o + t * 0.02, 0.24, 0.02, 0.80, 1.00, K(0.15, 0.40, 0.20));                       // ... and green along it
        bx(o, 0.07, 0.07, 1.05, 1.22, K(0.95, 0.85, 0.55, 0.0));                             // its lamp
        bx(o + sd * 0.35, 0.03, 0.35, 0.18, 0.24, K(0.16, 0.16, 0.17));                      // the throw lever, down
    }
}
// the yard rails' height near (x, z) over the anchor's ground (none within reach: `def`)
double rails_at(double x0, double x1, double z0, double z1, double def, bool lowest = false) {
    double sy = 0, lo = 1e9; int n = 0;
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (!(p.kind & 262144) || p.x < x0 || p.x > x1 || p.z < z0 || p.z > z1) continue;
        sy += p.y; lo = m_min(lo, (double)p.y); n++;
    }
    return n ? (lowest ? lo : sy / n) - WG : def;
}
// the material yard west of the store house: stacked ties, a rack of rails, wheel sets [ESTIMATED: the 1951 photograph shows
// piles of material there]
void material_yard(MeshBuilder& mb, double y) {
    const Col tie = K(0.30, 0.23, 0.16), rail = K(0.33, 0.26, 0.21);
    for (int k = 0; k < 4; k++) {
        const double u = -43.0 + k * 3.1, v = 50.5 + (k % 2) * 0.4, h = 0.9 + 0.35 * hash2(k, 11);
        box(mb, u, u + 2.6, v, v + 2.4, y, y + h, tie, scale(tie, 1.1));
        if (CLOSE) for (int j = 1; j < 5; j++) box(mb, u - 0.02, u + 2.62, v - 0.02, v + 2.42, y + h * j / 5 - 0.02, y + h * j / 5, scale(tie, 0.7), scale(tie, 0.7), false);
    }
    box(mb, -42.5, -31.5, 57.2, 57.5, y, y + 0.6, rail, rail);                          // the rack's sills
    box(mb, -42.5, -31.5, 59.3, 59.6, y, y + 0.6, rail, rail);
    if (CLOSE) for (int j = 0; j < 7; j++) box(mb, -43.0, -31.0, 56.9 + j * 0.42, 57.05 + j * 0.42, y + 0.6, y + 0.78, scale(rail, 1.1), scale(rail, 1.2));
    if (CLOSE) for (int k = 0; k < 7; k++) wheelset(mb, -44.0 + k * 1.3, 45.6 + 0.3 * (k % 2), y);
}
}   // namespace

void harrison_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.6); CLOSE = close; SEED = m.building * 7 + 3; SEQ = 0;
    WX = t.x - c.x; WZ = t.z - c.z;
    HAVEG = world_has_ground(line_route(), WX, WZ); WG = HAVEG ? world_ground(line_route(), WX, WZ) : 0;
    // the shop's floor at its tracks' rails, and the store house's at the store house track's (the yard is one plane, sloping
    // down towards the river: tools/harrison_yard.py)
    const V3 o = C + V3{WX, 0, WZ};
    FL = rails_at(o.x - 40, o.x + 38, o.z - 10.5, o.z + 10.5, 0.6, true);
    const double fls = rails_at(o.x - 32, o.x + 2, o.z + 40, o.z + 48, FL - 0.5);
    const double share = 0.55;
    car_shop(mb, share);
    substation(mb, share);
    store_house(mb, share * 0.5, fls + 0.05);
    material_yard(mb, fls - 0.5);
    north_building(mb, share * 0.6);
    west_buildings(mb, share * 0.6);
    if (close) switch_stands(mb);
}
