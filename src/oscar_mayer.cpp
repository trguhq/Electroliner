// Oscar Mayer & Co.'s packing plant on Sedgwick Street as it stood in June 1950 (MODEL_OSCAR_MAYER): 1241-1263 N. Sedgwick, the
// block from Scott Street north toward Goethe Street between Sedgwick Street and the North Side 'L', whose four tracks ran
// past its east walls (the North Shore's trains among them) a block north of the closed Division station.
//  - Where it stood: "Oscar Mayer & Co. (Inc.), 1241-1263 Sedgwick St." (the Bureau of Animal Industry's directories,
//    1929-1938); the Robinson fire-insurance map of 1886 (the building of 1888 at the corner of Sedgwick and Beethoven, later
//    Scott, the Franklin School at Division); the 1938-39 air photograph of Cook County (ISGS).
//  - What stood in 1950: an addition of 1913-14 ("canning, sausage making ... additional cold storage space", The National
//    Provisioner); the expansion of 1957 (the cooler block east of the 'L', the building over the tracks and a new loading dock)
//    came later and is left out.
//  - Its form: the plant from the 'L' about 1943 (The National Provisioner, 8 January 1944), the south front from Division
//    Street in 1980 (C. William Brubaker, UIC), the corner building's Sedgwick front in 1930 and the plant in 1936.
// docs/DATA.md says what is ESTIMATED and what is ASSUMED. Detail is geometry and vertex colour only (no textures). After dark
// rooms light behind the windows one by one (the plant worked a second shift; an opaque vertex's alpha is a lamp's threshold,
// gfx.h), and the gooseneck lamps over the painted name on Sedgwick and the shipping dock's lamps come on at dusk. No sign was lit.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, pier and sign; far off: the masses and their rows of windows
int SEED = 1, SEQ = 0;          // SEQ numbers the faces for the lit rooms' pattern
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
// a flat roof, u0..u1 by v0..v1 at y
void roof(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building).
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
// the wall from (u0, v0) to (u1, v1), facing `out` (a direction in the plan: which side is outside)
Wall wall_out(double u0, double v0, double u1, double v1, double ou, double ov) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    V3 t = H(du / l, dv / l), n = H(dv / l, -du / l);
    if (dot(n, H(ou, ov)) < 0) n = n * -1.0;
    return Wall{P(u0, v0, 0), t, n, l};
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
    double ys[96]; int m = 0;
    auto add = [&](double y) { for (int k = 0; k < m; k++) if (m_abs(ys[k] - y) < 1e-6) return; if (m < 96) ys[m++] = y; };
    add(y0); add(y1);
    for (int i = 0; i < nh; i++) {
        if (h[i].y0 > y0 && h[i].y0 < y1) add(h[i].y0);
        if (h[i].y1 > y0 && h[i].y1 < y1) add(h[i].y1);
    }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    for (int i = 0; i + 1 < m; i++) {
        const double ya = ys[i], yb = ys[i + 1], ym = (ya + yb) / 2;
        if (yb - ya < 1e-6) continue;
        double iv[40][2]; int k = 0;
        for (int j = 0; j < nh && k < 40; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].s1 > s0 && h[j].s0 < s1) { iv[k][0] = h[j].s0; iv[k][1] = h[j].s1; k++; }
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
Col glass(int i, int j, double share, Col base = Col{30, 33, 35, 255}) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.05 + 0.85 * t) * 255 : 255);
    return c;
}
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr up);
// far off only the glass, on the unbroken wall (d0: the face stands that far out of the wall's plane)
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col bar, double b = 0.045, double d0 = 0) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, d0 + 0.04, g); return; }
    const double di = d0 - in;
    face(mb, w.W(h.s0, h.y0, di), w.W(h.s1, h.y0, di), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), g, w.n);
    face(mb, w.W(h.s0, h.y0, d0), w.W(h.s0, h.y1, d0), w.W(h.s0, h.y1, di), w.W(h.s0, h.y0, di), scale(wallc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, d0), w.W(h.s1, h.y1, d0), w.W(h.s1, h.y1, di), w.W(h.s1, h.y0, di), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y1, d0), w.W(h.s1, h.y1, d0), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), scale(wallc, 0.60), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, d0), w.W(h.s1, h.y0, d0), w.W(h.s1, h.y0, di), w.W(h.s0, h.y0, di), scale(wallc, 1.02), UP);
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
// a round-headed window (sc +- r, from y0 up to its springing ys and its half-round head) left in a wall's face whose hole the
// caller ran up to ys + r: the spandrels round the head, the reveals and soffit `in` deep, the glass, a mullion and a transom
// at the springing; far off only the glass on the unbroken face
void arch_window(MeshBuilder& mb, const Wall& w, double sc, double r, double y0, double ys, double in, Col wallc, Col g, Col bar, int seg = 8) {
    if (!CLOSE) { rect(mb, w, sc - r, sc + r, y0, ys + r * 0.7, 0.04, g); return; }
    spandrels(mb, w, sc, r, ys, ys + r, wallc, seg);
    double hs[17], hy[17]; if (seg > 16) seg = 16;
    for (int i = 0; i <= seg; i++) { double a = PI * (1 - (double)i / seg); hs[i] = sc + r * m_cos(a); hy[i] = ys + r * m_sin(a); }
    for (int i = 0; i < seg; i++) {
        tri(mb, w.W(sc, ys, -in), w.W(hs[i], hy[i], -in), w.W(hs[i + 1], hy[i + 1], -in), g, w.n);
        const double am = PI * (1 - (i + 0.5) / seg);
        face(mb, w.W(hs[i], hy[i], 0), w.W(hs[i + 1], hy[i + 1], 0), w.W(hs[i + 1], hy[i + 1], -in), w.W(hs[i], hy[i], -in), scale(wallc, 0.62 + 0.1 * m_sin(am)),
             w.t * -m_cos(am) + UP * -m_sin(am));
    }
    face(mb, w.W(sc - r, y0, -in), w.W(sc + r, y0, -in), w.W(sc + r, ys, -in), w.W(sc - r, ys, -in), g, w.n);
    face(mb, w.W(sc - r, y0, 0), w.W(sc - r, ys, 0), w.W(sc - r, ys, -in), w.W(sc - r, y0, -in), scale(wallc, 0.76), w.t);
    face(mb, w.W(sc + r, y0, 0), w.W(sc + r, ys, 0), w.W(sc + r, ys, -in), w.W(sc + r, y0, -in), scale(wallc, 0.76), w.t * -1.0);
    face(mb, w.W(sc - r, y0, 0), w.W(sc + r, y0, 0), w.W(sc + r, y0, -in), w.W(sc - r, y0, -in), scale(wallc, 1.02), UP);
    rect(mb, w, sc - 0.03, sc + 0.03, y0, ys + r, -in + 0.02, bar);
    rect(mb, w, sc - r, sc + r, ys - 0.03, ys + 0.03, -in + 0.02, bar);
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
// lettering on a wall, centred at (s, y), d out of it, reading left to right as one faces the wall from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d) {
    if (!CLOSE) return;
    text3(mb, w.W(s, y, d), cross(UP, w.n), UP, w.n, str, height, th, gap, c);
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

// ---- colours ----
// Red-brown common brick on the most of it, darker on the older buildings; the main block's concrete frame light grey; the
// corner building's front on Sedgwick buff pressed brick over its dark-painted ground storey (the 1930 photograph); tar roofs
const Col BRICK = K(0.47, 0.29, 0.22), BRICK2 = K(0.43, 0.27, 0.21), OLD = K(0.37, 0.23, 0.18), BUFF = K(0.71, 0.62, 0.48),
          CONC = K(0.66, 0.64, 0.59), STONE = K(0.74, 0.70, 0.62), PAINT = K(0.16, 0.16, 0.15), WHITE = K(0.88, 0.87, 0.82),
          TAR = K(0.21, 0.20, 0.19), COPE = K(0.50, 0.48, 0.45), IRON = K(0.13, 0.13, 0.13), SASH = K(0.25, 0.26, 0.25),
          WSASH = K(0.78, 0.77, 0.72), STEELSASH = K(0.44, 0.46, 0.46), BOX = K(0.17, 0.16, 0.15), SOOT = K(0.15, 0.13, 0.12),
          TIN = K(0.45, 0.46, 0.46), BOARD = K(0.86, 0.85, 0.80), INK = K(0.10, 0.10, 0.11);
const Col BULB = rgb(0.98, 0.94, 0.80, 0.0), DOOR = K(0.20, 0.15, 0.11);

// ---- the plan ----
// Metres from the plan's centre, u east along the street grid and v south: Sedgwick Street's line on the west (u -40.8), the
// 'L''s right of way on the east (u 40.8, a metre clear of the structure), Scott Street's line on the south (v 33), Goethe
// Street's on the north (v -33). Along Scott Street, west to east: the corner building (A), a building of four storeys (B),
// one of five (C), the main block of six storeys (D) and the shipping dock (F) against the 'L'. Behind them the boiler house
// with the chimneys (G), a building of five storeys (H) and the wing of four storeys out to the 'L' (E), both on Goethe
// Street; on Sedgwick north of the corner a building of two storeys (I). The corner on Sedgwick by Goethe (u < -12.8,
// v < -11) held houses, not the plant. Every size ESTIMATED (docs/DATA.md).
const double WU = -40.8, EU = 40.8, SV = 33.0, NV = -33.0;
const double AB = -22.8, BC = -12.8, CD = 10.2, DF = 33.7, EW = 17.2;     // the party walls running north and south
const double AN = 8.0, CN = 6.0, DN = -7.0, IN_ = -11.0;                   // the back walls: A and B, C, D and F, I
const double TW = 26.2, TN = 0.0;                                           // the main block's stair tower: its west and south walls
// heights: each ground storey, the storeys over it, the roof and the parapet's top
const double A_G = 4.6, A_FL = 3.8, A_H = A_G + 2 * A_FL, A_PAR = A_H + 1.0;
const double B_G = 4.2, B_FL = 3.6, B_H = B_G + 3 * B_FL, B_PAR = B_H + 0.6;
const double C_G = 4.4, C_FL = 3.7, C_H = C_G + 4 * C_FL, C_PAR = C_H + 1.1;
const double D_G = 4.3, D_FL = 3.85, D_H = D_G + 5 * D_FL, D_PAR = D_H + 0.9, T_H = 27.6;
const double E_G = 4.2, E_FL = 3.9, E_H = E_G + 3 * E_FL, E_PAR = E_H + 0.7;
const double H_G = 4.2, H_FL = 3.8, H_H = H_G + 4 * H_FL, H_PAR = H_H + 0.8, BOX_H = 28.0;
const double G_H = 9.0, G_PAR = 9.6, I_G = 4.4, I_H = 8.6, I_PAR = 9.2, F_H = 4.6, F_PAR = 5.1;

// the coping along a wall's top at y: a stone or concrete cap over the parapet, both faces
void coping(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, Col c = COPE) {
    if (!CLOSE) return;
    block(mb, w, s0 - 0.05, s1 + 0.05, y, y + 0.14, -0.32, 0.06, c, false);
}
// the base course from the footings to a little over the ground, standing a little out
void plinth(MeshBuilder& mb, const Wall& w, double s0, double s1, Col c, double top = 0.55) {
    if (!CLOSE) { rect(mb, w, s0, s1, FY, top, 0, c); return; }
    block(mb, w, s0, s1, FY, top, 0, 0.06, c, false);
}
// Storeys of windows in a wall from s0 to s1: floors at fl[0] < ... < fl[n] (fl[n] the top of the last storey), nb bays with a
// window ww wide in each from wy0 over its floor to wy1 under the next, sashes of nc by nr lights; the wall's face d out of its
// plane; about `share` of the rooms lit after dark; sills if `sill` is given. Far off: the face and a pane to each window.
void storeys(MeshBuilder& mb, const Wall& w, double s0, double s1, const double* fl, int n, int nb, double ww, double wy0, double wy1, Col c,
             double share, int nc, int nr, double d = 0, Col sill = Col{0, 0, 0, 0}, Col sash = SASH) {
    const int id = SEQ++; const double bw = (s1 - s0) / nb;
    if (!CLOSE) {
        rect(mb, w, s0, s1, fl[0], fl[n], d, c);
        if (s1 - s0 < 9) return;
        for (int j = 0; j < n; j += 2) for (int i = 0; i < nb; i++) {
            const double sc = s0 + (i + 0.5) * bw;
            rect(mb, w, sc - ww / 2, sc + ww / 2, fl[j] + wy0, fl[j + 2 < n ? j + 2 : n] - wy1, d + 0.04, glass(id * 53 + i, j, share));
        }
        return;
    }
    for (int j = 0; j < n; j++) {
        Hole h[40]; int k = 0;
        for (int i = 0; i < nb && k < 40; i++) { const double sc = s0 + (i + 0.5) * bw; h[k++] = Hole{sc - ww / 2, sc + ww / 2, fl[j] + wy0, fl[j + 1] - wy1}; }
        holed(mb, w, s0, s1, fl[j], fl[j + 1], h, k, c, d);
        for (int i = 0; i < k; i++) {
            window(mb, w, h[i], 0.18, nc, nr, glass(id * 53 + i, j, share), c, sash, 0.045, d);
            if (sill.a) block(mb, w, h[i].s0 - 0.08, h[i].s1 + 0.08, h[i].y0 - 0.13, h[i].y0, d, d + 0.08, sill, false);
        }
    }
}
// A face of reinforced concrete frame from s0 to s1, nb bays, over storeys fl[0..n] up to `top`: the columns and the floors'
// beams standing out of brick panels, each panel with `per` windows ww by wh under its beam (small ones on the main block's
// face to the 'L', where the rooms were coolers and curing cellars; wide steel sash on the wing). Far off the face and its panes.
void frame_face(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, const double* fl, int n, double top, double ww, double wh, int per,
                Col panel, double share, int nc, int nr, Col sash) {
    const int id = SEQ++; const double bw = (s1 - s0) / nb, cw = 0.30, bh = 0.30;     // half a column's width, half a beam's depth
    auto win = [&](int j, int i, int q) {
        const double sc = s0 + (i + 0.5) * bw + (per > 1 ? (q - (per - 1) * 0.5) * bw * 0.36 : 0), yh = fl[j + 1] - bh - 0.32;
        return Hole{sc - ww / 2, sc + ww / 2, yh - wh, yh};
    };
    if (!CLOSE) {
        rect(mb, w, s0, s1, fl[0], top, 0, scale(panel, 1.08));
        if (s1 - s0 < 9) return;
        for (int j = 0; j < n; j += 2) for (int i = 0; i < nb; i++) {
            const Hole a = win(j, i, 0), b = win(j + 1 < n ? j + 1 : j, i, per - 1);
            rect(mb, w, a.s0, b.s1, a.y0, b.y1, 0.04, glass(id * 61 + i, j, share));
        }
        return;
    }
    for (int j = 0; j < n; j++) {
        Hole h[48]; int k = 0;
        for (int i = 0; i < nb; i++) for (int q = 0; q < per && k < 48; q++) h[k++] = win(j, i, q);
        holed(mb, w, s0, s1, fl[j] + bh, fl[j + 1] - bh, h, k, panel, -0.1);
        for (int i = 0; i < k; i++) window(mb, w, h[i], 0.12, nc, nr, glass(id * 61 + i, j, share), panel, sash, 0.04, -0.1);
    }
    if (top > fl[n] + bh + 0.05) rect(mb, w, s0, s1, fl[n] + bh, top, -0.1, panel);       // the parapet's panels
    for (int j = 0; j <= n; j++) block(mb, w, s0, s1, fl[j] - bh, fl[j] + bh, -0.1, 0.05, CONC, j > 0);      // the beams
    for (int i = 0; i <= nb; i++) { const double x = s0 + bw * i; block(mb, w, m_max(s0, x - cw), m_min(s1, x + cw), fl[0] - bh, top + 0.12, -0.1, 0.07, scale(CONC, 1.03)); }
}

// ============================================================================================================================
// The buildings on Scott Street
// ============================================================================================================================
// The corner building (A) at Sedgwick and Scott, on the site of the shop of 1888: three storeys. Its front on Sedgwick as in the
// 1930 photograph, the ground storey painted dark and lettered OSCAR / MAYER / & CO. in white (here: MEAT / PACKING / CO.) under four gooseneck lamps, the
// storeys over it of buff brick with two oriels; its side on Scott Street common brick with rows of windows (1980).
void corner_building(MeshBuilder& mb) {
    const Wall wf = wall_out(WU, SV, WU, AN, -1, 0);                          // the front on Sedgwick, s from Scott northward
    const double L = wf.len;                                                  // 25 m
    plinth(mb, wf, 0, L, STONE);
    {   // the ground storey: the painted wall with the name, a door and the windows of the office north of it
        Hole h[4] = {{13.2, 14.6, 0.55, 3.4}, {15.6, 18.4, 0.9, 3.5}, {19.4, 22.2, 0.9, 3.5}, {23.0, 24.2, 0.9, 3.5}};
        holed(mb, wf, 0, L, 0.55, A_G, h, 4, PAINT);
        window(mb, wf, h[0], 0.25, 1, 2, DOOR, PAINT, IRON, 0.05);
        for (int i = 1; i < 4; i++) window(mb, wf, h[i], 0.2, 2, 2, glass(900 + i, 1, 0.45), PAINT, IRON, 0.05);
        // (the firm's name, on three lines, is still in use and is not lettered on the plant: plain words of its trade stand where
        // it stood, here and on the main block and the wing. docs/DATA.md, "Names and emblems still in use taken off")
        letters(mb, wf, 6.3, 3.45, "MEAT", 0.82, 0.16, 1.5, WHITE, 0.03);
        letters(mb, wf, 6.3, 2.35, "PACKING", 0.82, 0.16, 1.5, WHITE, 0.03);
        letters(mb, wf, 6.3, 1.25, "CO.", 0.82, 0.16, 1.5, WHITE, 0.03);
        if (CLOSE) for (int i = 0; i < 4; i++) {                              // the gooseneck lamps over the name
            const double s = 2.4 + i * 2.6;
            block(mb, wf, s - 0.03, s + 0.03, 4.25, 4.31, 0, 0.62, IRON, true);
            block(mb, wf, s - 0.03, s + 0.03, 3.98, 4.31, 0.56, 0.62, IRON, true);
            block(mb, wf, s - 0.17, s + 0.17, 3.86, 3.98, 0.42, 0.76, scale(IRON, 1.4), true);
            face(mb, wf.W(s - 0.12, 3.855, 0.47), wf.W(s + 0.12, 3.855, 0.47), wf.W(s + 0.12, 3.855, 0.71), wf.W(s - 0.12, 3.855, 0.71), BULB, UP * -1.0);
        }
    }
    if (CLOSE) block(mb, wf, -0.1, L, A_G - 0.05, A_G + 0.3, 0, 0.22, scale(STONE, 0.9));      // the band over the ground storey
    else rect(mb, wf, 0, L, A_G, A_G + 0.3, 0, scale(STONE, 0.9));
    {   // the storeys over it: buff brick, the oriels and the windows between them
        const double fl[3] = {A_G + 0.3, A_G + A_FL, A_H};
        const double ox[2] = {4.6, 19.6}, ow = 3.0, od = 0.75;
        Hole h[16]; int k = 0;
        const double wx[5] = {1.4, 9.2, 12.4, 15.6, 23.6};
        for (int j = 0; j < 2; j++) for (int i = 0; i < 5; i++) h[k++] = Hole{wx[i] - 0.55, wx[i] + 0.55, fl[j] + 0.75, fl[j + 1] - 0.55};
        holed(mb, wf, 0, L, fl[0], A_H, h, k, BUFF);
        for (int i = 0; i < k; i++) {
            window(mb, wf, h[i], 0.2, 1, 2, glass(910 + i, 2, 0.15), BUFF, WSASH, 0.05);
            if (CLOSE) block(mb, wf, h[i].s0 - 0.1, h[i].s1 + 0.1, h[i].y1, h[i].y1 + 0.3, 0, 0.1, STONE, true);
        }
        for (int o = 0; o < 2; o++) {                                         // an oriel: three sides of windows over both storeys
            const double s0 = ox[o] - ow / 2, s1 = ox[o] + ow / 2, y0 = fl[0] + 0.35, y1 = A_H - 0.25;
            if (!CLOSE) { rect(mb, wf, s0, s1, y0, y1, od, BUFF); continue; }
            const Wall wo{wf.W(s0, 0, od), wf.t, wf.n, ow};
            const double fy[3] = {y0, fl[1], y1};
            storeys(mb, wo, 0, ow, fy, 2, 1, 1.9, 0.45, 0.35, BUFF, 0.15, 2, 2, 0, Col{0, 0, 0, 0}, WSASH);
            for (int sd = 0; sd < 2; sd++) {
                const Wall ws = sd ? Wall{wf.W(s1, 0, od), wf.n * -1.0, wf.t, od} : Wall{wf.W(s0, 0, 0), wf.n, wf.t * -1.0, od};
                storeys(mb, ws, 0, od, fy, 2, 1, 0.45, 0.45, 0.35, BUFF, 0.15, 1, 2, 0, Col{0, 0, 0, 0}, WSASH);
            }
            block(mb, wf, s0 - 0.1, s1 + 0.1, y0 - 0.3, y0, 0, od + 0.1, scale(STONE, 0.9));       // its corbelled foot
            block(mb, wf, s0 - 0.12, s1 + 0.12, y1, y1 + 0.25, 0, od + 0.14, COPE);             // its cap
        }
    }
    // the pressed-metal cornice and the parapet
    rect(mb, wf, 0, L, A_H, A_PAR, 0, BUFF);
    if (CLOSE) {
        block(mb, wf, -0.1, L, A_H + 0.05, A_H + 0.6, 0, 0.5, scale(COPE, 1.1));
        for (double s = 0.5; s < L - 0.3; s += 1.2) block(mb, wf, s - 0.1, s + 0.1, A_H - 0.25, A_H + 0.05, 0, 0.4, scale(COPE, 0.9), true);     // its brackets
    }
    coping(mb, wf, 0, L, A_PAR - 0.14);
    // the side on Scott Street: common brick, a door at the corner, three storeys of windows; the band and coping
    const Wall ws = wall_out(AB, SV, WU, SV, 0, 1);                           // s from the four-storey building westward
    plinth(mb, ws, 0, ws.len, STONE);
    {
        Hole h[5] = {{15.4, 16.6, 0.55, 3.2}, {1.4, 3.0, 1.0, 3.4}, {4.8, 6.4, 1.0, 3.4}, {8.2, 9.8, 1.0, 3.4}, {11.6, 13.2, 1.0, 3.4}};
        holed(mb, ws, 0, ws.len, 0.55, A_G, h, 5, BRICK);
        window(mb, ws, h[0], 0.25, 1, 2, DOOR, BRICK, IRON, 0.05);
        for (int i = 1; i < 5; i++) window(mb, ws, h[i], 0.2, 2, 2, glass(930 + i, 1, 0.3), BRICK, SASH);
    }
    const double fl[3] = {A_G, A_G + A_FL, A_H};
    storeys(mb, ws, 0, ws.len, fl, 2, 5, 1.1, 0.9, 0.6, BRICK, 0.15, 1, 2, 0, STONE);
    rect(mb, ws, 0, ws.len, A_H, A_PAR, 0, BRICK);
    if (CLOSE) block(mb, ws, 0, ws.len, A_G - 0.05, A_G + 0.25, 0, 0.12, scale(STONE, 0.9));
    coping(mb, ws, 0, ws.len, A_PAR - 0.14);
    // its back over the two-storey building north of it: the top storey's windows
    const Wall wb = wall_out(WU, AN, AB, AN, 0, -1);
    const double fb[2] = {I_PAR, A_H};
    storeys(mb, wb, 0, wb.len, fb, 1, 5, 1.0, 0.8, 0.55, BRICK2, 0.12, 1, 2);
    rect(mb, wb, 0, wb.len, A_H, A_PAR, 0, BRICK2);
    coping(mb, wb, 0, wb.len, A_PAR - 0.14);
    roof(mb, WU, AB, AN, SV, A_H, TAR);
    if (CLOSE) for (int i = 0; i < 3; i++) post(mb, WU + 5 + i * 5.5, 20 + i * 2.5, 0.45, A_H, A_H + 1.2, TIN);     // vents
}

// The building of four storeys (B): common brick, rows of three windows with stone sills, a stone cornice band at the top.
void four_storey(MeshBuilder& mb) {
    const Wall ws = wall_out(BC, SV, AB, SV, 0, 1);
    plinth(mb, ws, 0, ws.len, STONE);
    {
        Hole h[3] = {{1.1, 3.1, 1.0, 3.4}, {4.3, 5.7, 0.55, 3.2}, {6.9, 8.9, 1.0, 3.4}};
        holed(mb, ws, 0, ws.len, 0.55, B_G, h, 3, BRICK);
        window(mb, ws, h[1], 0.25, 1, 2, DOOR, BRICK, IRON, 0.05);
        window(mb, ws, h[0], 0.2, 2, 2, glass(940, 1, 0.35), BRICK, SASH); window(mb, ws, h[2], 0.2, 2, 2, glass(941, 1, 0.35), BRICK, SASH);
    }
    const double fl[4] = {B_G, B_G + B_FL, B_G + 2 * B_FL, B_H};
    storeys(mb, ws, 0, ws.len, fl, 3, 3, 1.15, 0.85, 0.55, BRICK, 0.3, 1, 2, 0, STONE);
    rect(mb, ws, 0, ws.len, B_H, B_PAR, 0, BRICK);
    if (CLOSE) { block(mb, ws, -0.05, ws.len + 0.05, B_H - 0.1, B_H + 0.45, 0, 0.3, STONE); block(mb, ws, 0, ws.len, B_H - 0.35, B_H - 0.1, 0, 0.12, scale(STONE, 0.92)); }
    coping(mb, ws, 0, ws.len, B_PAR - 0.14, STONE);
    const Wall wwst = wall_out(AB, AN, AB, SV, -1, 0);                        // its west wall over the corner building
    rect(mb, wwst, 0, wwst.len, A_PAR - 0.3, B_PAR, 0, BRICK2);
    coping(mb, wwst, 0, wwst.len, B_PAR - 0.14);
    const Wall wb = wall_out(AB, AN, BC, AN, 0, -1);                          // its back over the two-storey building
    const double fb[3] = {I_PAR, B_G + 2 * B_FL, B_H};
    storeys(mb, wb, 0, wb.len, fb, 2, 3, 1.0, 0.6, 0.55, BRICK2, 0.25, 1, 2);
    rect(mb, wb, 0, wb.len, B_H, B_PAR, 0, BRICK2);
    roof(mb, AB, BC, AN, SV, B_H, TAR);
}

// The building of five storeys (C), the oldest standing (ASSUMED the building of 1896): dark brick; the ground storey's wide
// windows, pairs of windows over them, and in the top storey round-arched windows under a corbelled brick cornice with stone
// blocks over the piers (1980); a fire escape down its east bay. A penthouse and a vent pipe on its roof.
void five_storey(MeshBuilder& mb) {
    const Wall ws = wall_out(CD, SV, BC, SV, 0, 1);                           // s from the main block westward (23 m)
    const double L = ws.len, bw = L / 4;
    plinth(mb, ws, 0, L, STONE);
    {   // the ground storey: a door in the east bay, wide windows with transoms in the others
        Hole h[4]; int k = 0;
        h[k++] = Hole{bw * 0.5 - 0.8, bw * 0.5 + 0.8, 0.55, 3.3};
        for (int i = 1; i < 4; i++) h[k++] = Hole{bw * (i + 0.5) - 1.9, bw * (i + 0.5) + 1.9, 0.9, 3.7};
        holed(mb, ws, 0, L, 0.55, C_G, h, k, OLD);
        window(mb, ws, h[0], 0.25, 1, 2, DOOR, OLD, IRON, 0.05);
        for (int i = 1; i < k; i++) window(mb, ws, h[i], 0.2, 3, 3, glass(950 + i, 1, 0.5), OLD, SASH);
    }
    const double fl[5] = {C_G, C_G + C_FL, C_G + 2 * C_FL, C_G + 3 * C_FL, C_H};
    storeys(mb, ws, 0, L, fl, 3, 8, 1.15, 0.85, 0.6, OLD, 0.45, 1, 2, 0, STONE);
    {   // the top storey: three round-arched windows; in the east bay (the fire escape's) a pair of plain ones
        const double y0 = fl[3] + 0.8, r = 1.2, ys = C_H - 0.45 - r;
        Hole h[5]; int k = 0;
        for (int i = 1; i < 4; i++) h[k++] = Hole{bw * (i + 0.5) - r, bw * (i + 0.5) + r, y0, ys + r};
        h[k++] = Hole{bw * 0.5 - 1.5, bw * 0.5 - 0.35, y0, fl[4] - 0.6}; h[k++] = Hole{bw * 0.5 + 0.35, bw * 0.5 + 1.5, y0, fl[4] - 0.6};
        holed(mb, ws, 0, L, fl[3], C_H, h, k, OLD);
        for (int i = 0; i < 3; i++) arch_window(mb, ws, bw * (i + 1.5), r, y0, ys, 0.2, OLD, glass(960 + i, 4, 0.45), SASH);
        window(mb, ws, h[3], 0.18, 1, 2, glass(964, 4, 0.45), OLD, SASH); window(mb, ws, h[4], 0.18, 1, 2, glass(965, 4, 0.45), OLD, SASH);
        if (CLOSE) for (int i = 1; i < 4; i++) {
            const double sc = bw * (i + 0.5);                                 // the arches' brick hoods and stone keystones
            for (int a = 0; a < 7; a++) {
                const double a0 = PI * a / 7, a1 = PI * (a + 1) / 7;
                face(mb, ws.W(sc + (r + 0.02) * m_cos(a0), ys + (r + 0.02) * m_sin(a0), 0.07), ws.W(sc + (r + 0.02) * m_cos(a1), ys + (r + 0.02) * m_sin(a1), 0.07),
                     ws.W(sc + (r + 0.3) * m_cos(a1), ys + (r + 0.3) * m_sin(a1), 0.07), ws.W(sc + (r + 0.3) * m_cos(a0), ys + (r + 0.3) * m_sin(a0), 0.07), scale(OLD, 1.15), ws.n);
            }
            block(mb, ws, sc - 0.16, sc + 0.16, ys + r - 0.05, ys + r + 0.42, 0, 0.12, STONE);
            block(mb, ws, sc - r - 0.1, sc + r + 0.1, y0 - 0.14, y0, 0, 0.09, STONE, false);
        }
    }
    // the corbelled cornice, the stone blocks over the piers and the parapet
    rect(mb, ws, 0, L, C_H, C_PAR, 0, OLD);
    if (CLOSE) {
        block(mb, ws, 0, L, C_H - 0.35, C_H - 0.1, 0, 0.12, scale(OLD, 1.1));
        block(mb, ws, 0, L, C_H - 0.1, C_H + 0.25, 0, 0.26, scale(OLD, 1.12));
        for (double s = 0.3; s < L; s += 0.6) block(mb, ws, s - 0.12, s + 0.12, C_H + 0.25, C_H + 0.55, 0, 0.36, scale(OLD, 1.05), true);
        block(mb, ws, 0, L, C_H + 0.55, C_H + 0.8, 0, 0.45, scale(OLD, 1.15));
        for (int i = 0; i <= 4; i++) { const double x = m_clamp(bw * i, 0.35, L - 0.35); block(mb, ws, x - 0.3, x + 0.3, C_H - 0.2, C_H + 1.0, 0, 0.5, STONE); }
    }
    coping(mb, ws, 0, L, C_PAR - 0.14);
    // the fire escape down the east bay, from the top storey to the second floor
    {
        if (CLOSE) {
            const double s = bw * 0.5, dep = 1.1, wd = 3.4, top = fl[3] + 0.05;
            for (int k = 0; k <= 3; k++) {
                const double y = top - k * C_FL;
                block(mb, ws, s - wd / 2, s + wd / 2, y - 0.08, y, 0, dep, IRON);
                rect(mb, ws, s - wd / 2, s + wd / 2, y + 0.9, y + 0.95, dep, IRON);
                for (double x = s - wd / 2; x <= s + wd / 2 + 0.01; x += 0.68) rect(mb, ws, x - 0.02, x + 0.02, y, y + 0.95, dep, IRON);
                face(mb, ws.W(s - wd / 2, y, 0.05), ws.W(s - wd / 2, y, dep), ws.W(s - wd / 2, y + 0.95, dep), ws.W(s - wd / 2, y + 0.95, 0.05), IRON, ws.t * -1.0);
                face(mb, ws.W(s + wd / 2, y, 0.05), ws.W(s + wd / 2, y, dep), ws.W(s + wd / 2, y + 0.95, dep), ws.W(s + wd / 2, y + 0.95, 0.05), IRON, ws.t);
                if (k < 3) {                                                  // the flight down to the next landing
                    const double ya = y, yb = y - C_FL, sa = (k % 2) ? s - wd / 2 + 0.3 : s + wd / 2 - 0.3, sb = (k % 2) ? s + wd / 2 - 0.3 : s - wd / 2 + 0.3;
                    face(mb, ws.W(sa, ya, dep * 0.2), ws.W(sb, yb, dep * 0.2), ws.W(sb, yb, dep * 0.8), ws.W(sa, ya, dep * 0.8), scale(IRON, 1.3), UP);
                    face(mb, ws.W(sa, ya + 0.9, dep * 0.8), ws.W(sb, yb + 0.9, dep * 0.8), ws.W(sb, yb + 0.95, dep * 0.8), ws.W(sa, ya + 0.95, dep * 0.8), IRON, ws.n);
                } else {                                                      // the drop ladder, drawn up
                    rect(mb, ws, s + 0.9, s + 0.94, y - 3.0, y, dep - 0.05, IRON); rect(mb, ws, s + 1.36, s + 1.4, y - 3.0, y, dep - 0.05, IRON);
                    for (double yy = y - 2.8; yy < y; yy += 0.35) rect(mb, ws, s + 0.9, s + 1.4, yy, yy + 0.03, dep - 0.05, IRON);
                }
            }
        }
    }
    // its west wall over the four-storey building: blank; its back over the boiler house: windows
    const Wall wwst = wall_out(BC, AN, BC, SV, -1, 0);
    rect(mb, wwst, 0, wwst.len, B_PAR - 0.3, C_PAR, 0, OLD);
    coping(mb, wwst, 0, wwst.len, C_PAR - 0.14);
    const Wall wb = wall_out(BC, CN, CD, CN, 0, -1);
    const double fb[4] = {G_PAR, C_G + 2 * C_FL, C_G + 3 * C_FL, C_H};
    storeys(mb, wb, 0, wb.len, fb, 3, 6, 1.1, 0.6, 0.6, OLD, 0.4, 1, 2);
    rect(mb, wb, 0, wb.len, C_H, C_PAR, 0, OLD);
    coping(mb, wb, 0, wb.len, C_PAR - 0.14);
    const Wall wbw = wall_out(BC, AN, BC, CN, -1, 0);                          // the bit of its west wall over the two-storey building
    rect(mb, wbw, 0, wbw.len, I_PAR - 0.3, C_PAR, 0, OLD);
    roof(mb, BC, CD, CN, SV, C_H, TAR);
    if (CLOSE) {
        box(mb, 2.0, 5.6, 11.0, 15.0, C_H, C_H + 3.2, OLD, TAR);                // the elevator's penthouse
        post(mb, -9.0, 20.0, 0.18, C_H, C_H + 5.0, IRON);                       // a vent pipe
    }
}

// The main block (D), the addition of 1913-14 [ESTIMATED date]: six storeys of reinforced concrete. Its face to Scott Street brick
// piers with a window to each bay and OSCAR MAYER & CO. in raised letters (here: MEAT PACKING CO.) across the third floor's head; its face to the 'L'
// the bare concrete frame with brick panels and small windows over the shipping dock, an enclosed chute coming down it from the
// fifth floor to the dock's roof; the stair tower at its north-east corner a storey over the roof; a flagpole at its
// south-west corner (the photograph of about 1943; the flag ASSUMED in 1950).
void main_block(MeshBuilder& mb) {
    const Wall ws = wall_out(DF, SV, CD, SV, 0, 1);                           // the face to Scott Street, s from the dock westward
    const double L = ws.len, bw = L / 5;
    plinth(mb, ws, 0, L, CONC);
    double fl[7]; fl[0] = 0.55; for (int j = 1; j <= 6; j++) fl[j] = D_G + (j - 1) * D_FL;
    {   // the ground storey: windows, and a door in the second bay from the dock
        Hole h[5]; int k = 0;
        for (int i = 0; i < 5; i++) h[k++] = i == 1 ? Hole{bw * 1.5 - 0.9, bw * 1.5 + 0.9, 0.55, 3.4} : Hole{bw * (i + 0.5) - 1.2, bw * (i + 0.5) + 1.2, 1.1, 3.6};
        holed(mb, ws, 0, L, 0.55, D_G, h, k, BRICK);
        for (int i = 0; i < k; i++) window(mb, ws, h[i], 0.2, i == 1 ? 1 : 3, 2, i == 1 ? DOOR : glass(970 + i, 0, 0.5), BRICK, i == 1 ? IRON : SASH);
    }
    storeys(mb, ws, 0, L, fl + 1, 5, 5, 2.3, 1.25, 0.7, BRICK, 0.5, 3, 2, 0, STONE);      // (windows 2.3 by 1.9 m, as in 1943)
    rect(mb, ws, 0, L, D_H, D_PAR, 0, BRICK);
    if (CLOSE) {
        for (int i = 0; i <= 5; i++) {                                        // the piers, a light panel on each at the top (1980)
            const double x = m_clamp(bw * i, 0.45, L - 0.45);
            block(mb, ws, x - 0.45, x + 0.45, 0.55, D_PAR, 0, 0.2, scale(BRICK, 1.06), false);
            block(mb, ws, x - 0.32, x + 0.32, D_H - 0.35, D_H + 0.35, 0.2, 0.26, STONE, true);
        }
        block(mb, ws, -0.05, L + 0.05, D_H - 0.05, D_H + 0.12, 0, 0.24, scale(BRICK, 1.1));
        letters(mb, ws, L / 2, D_G + 2 * D_FL + 0.25, "MEAT PACKING CO.", 0.95, 0.17, 1.6, STONE, 0.24);
    }
    coping(mb, ws, 0, L, D_PAR - 0.14, CONC);
    // the face to the 'L' over the dock's roof: the concrete frame, six bays to the tower's
    const Wall we = wall_out(DF, SV, DF, DN, 1, 0);                          // s from Scott Street northward (40 m)
    const double fe[6] = {D_G, D_G + D_FL, D_G + 2 * D_FL, D_G + 3 * D_FL, D_G + 4 * D_FL, D_H};
    frame_face(mb, we, 0, SV - TN, 5, fe, 5, D_PAR, 0.85, 0.95, 1, BRICK2, 0.45, 1, 2, SASH);
    coping(mb, we, 0, SV - TN, D_PAR - 0.14, CONC);
    {   // the tower's bay of that face: brick, a small window to each landing
        const Wall wt = wall_out(DF, TN, DF, DN, 1, 0);
        const double ft[7] = {F_PAR, D_G + D_FL, D_G + 2 * D_FL, D_G + 3 * D_FL, D_G + 4 * D_FL, D_H, T_H};
        storeys(mb, wt, 0, wt.len, ft, 6, 1, 0.8, 1.3, 1.2, BRICK2, 0.6, 1, 2);
        coping(mb, wt, 0, wt.len, T_H - 0.14);
    }
    // its west face over the five-storey building and the boiler house: small windows
    const Wall wwst = wall_out(CD, CN, CD, SV, -1, 0);
    const double fw1[2] = {C_PAR, D_H};
    storeys(mb, wwst, 0, wwst.len, fw1, 1, 5, 0.9, 0.5, 0.7, BRICK2, 0.4, 1, 2);
    rect(mb, wwst, 0, wwst.len, D_H, D_PAR, 0, BRICK2);
    coping(mb, wwst, 0, wwst.len, D_PAR - 0.14);
    const Wall wwn = wall_out(CD, DN, CD, CN, -1, 0);
    const double fw2[5] = {G_PAR, D_G + 2 * D_FL, D_G + 3 * D_FL, D_G + 4 * D_FL, D_H};
    storeys(mb, wwn, 0, wwn.len, fw2, 4, 2, 0.9, 0.9, 0.7, BRICK2, 0.4, 1, 2);
    rect(mb, wwn, 0, wwn.len, D_H, D_PAR, 0, BRICK2);
    coping(mb, wwn, 0, wwn.len, D_PAR - 0.14);
    // its back: over the four-storey wing the two top storeys' windows, over the five-storey building the top storey's
    const Wall wbe = wall_out(EW, DN, DF, DN, 0, -1);
    const double fb1[3] = {E_PAR, D_G + 4 * D_FL, D_H};
    storeys(mb, wbe, 0, wbe.len, fb1, 2, 4, 1.6, 0.6, 0.7, BRICK2, 0.45, 2, 2);
    rect(mb, wbe, 0, wbe.len, D_H, D_PAR, 0, BRICK2);
    coping(mb, wbe, 0, wbe.len, D_PAR - 0.14);
    const Wall wbw = wall_out(CD, DN, EW, DN, 0, -1);
    const double fb2[2] = {H_PAR, D_H};
    storeys(mb, wbw, 0, wbw.len, fb2, 1, 2, 1.4, 0.5, 0.7, BRICK2, 0.45, 2, 2);
    rect(mb, wbw, 0, wbw.len, D_H, D_PAR, 0, BRICK2);
    coping(mb, wbw, 0, wbw.len, D_PAR - 0.14);
    roof(mb, CD, DF, DN, SV, D_H, TAR);
    // the stair tower over the roof: brick, a window to the stair on each side, a flat roof
    {
        const Wall t1 = wall_out(TW, TN, DF, TN, 0, 1), t2 = wall_out(TW, DN, TW, TN, -1, 0), t3 = wall_out(TW, DN, DF, DN, 0, -1);
        const double ft[2] = {D_H, T_H};
        storeys(mb, t1, 0, t1.len, ft, 1, 2, 0.8, 1.2, 1.1, BRICK2, 0.6, 1, 2);
        storeys(mb, t2, 0, t2.len, ft, 1, 1, 0.8, 1.2, 1.1, BRICK2, 0.6, 1, 2);
        if (!CLOSE) rect(mb, t3, 0, t3.len, D_H, T_H, 0, BRICK2); else storeys(mb, t3, 0, t3.len, ft, 1, 2, 0.8, 1.2, 1.1, BRICK2, 0.6, 1, 2);
        coping(mb, t1, 0, t1.len, T_H - 0.14); coping(mb, t2, 0, t2.len, T_H - 0.14); coping(mb, t3, 0, t3.len, T_H - 0.14);
        roof(mb, TW, DF, DN, TN, T_H - 0.3, TAR);
    }
    if (!CLOSE) return;
    // on the roof: a chimney pot on the south parapet, a round ventilator, and the flagpole at the south-west corner with the flag
    box(mb, 21.6, 22.6, 30.6, 31.6, D_H, D_PAR + 1.5, scale(BRICK, 0.9), SOOT);
    {
        const double rr[5] = {0.5, 0.5, 0.75, 0.2, 0.0}, yy[5] = {D_H, D_H + 1.4, D_H + 1.6, D_H + 2.1, D_H + 2.15};
        lathe(mb, 28.0, 20.0, rr, yy, 5, 8, TIN);
    }
    const double fu = CD + 0.8, fv = SV - 0.8, ftop = D_PAR + 8.5;
    post(mb, fu, fv, 0.14, D_H, ftop, WHITE);
    post(mb, fu, fv, 0.22, ftop, ftop + 0.22, K(0.72, 0.62, 0.30));
    {   // the flag, flying east: thirteen stripes, the canton in the upper corner next to the pole
        const double fw = 3.0, fh = 1.6, y1 = ftop - 0.15;
        const Col RED = K(0.62, 0.12, 0.12), BLUE = K(0.12, 0.16, 0.36);
        for (int k = 0; k < 13; k++) {
            const double ya = y1 - fh * (k + 1) / 13, yb = y1 - fh * k / 13;
            const Col c = k % 2 ? WHITE : RED;
            face(mb, P(fu + 0.08, fv, ya), P(fu + 0.08 + fw, fv, ya), P(fu + 0.08 + fw, fv, yb), P(fu + 0.08, fv, yb), c, S);
        }
        face(mb, P(fu + 0.08, fv + 0.01, y1 - fh * 7 / 13), P(fu + 0.08 + fw * 0.4, fv + 0.01, y1 - fh * 7 / 13), P(fu + 0.08 + fw * 0.4, fv + 0.01, y1), P(fu + 0.08, fv + 0.01, y1), BLUE, S);
    }
}

// The shipping dock (F) between the main block and the 'L': one storey of brick, its loading doors on Scott Street under a
// sloping canopy (its lamps ASSUMED), a box on its roof where the chute comes down.
void dock(MeshBuilder& mb) {
    const Wall ws = wall_out(EU, SV, DF, SV, 0, 1);                           // the face to Scott Street, s from the 'L' westward
    plinth(mb, ws, 0, ws.len, CONC, 0.9);
    {
        Hole h[1] = {{1.6, 5.4, 0.9, 4.0}};
        holed(mb, ws, 0, ws.len, 0.9, F_PAR, h, 1, BRICK);
        window(mb, ws, h[0], 0.3, 1, 6, K(0.24, 0.23, 0.21), BRICK, K(0.18, 0.18, 0.17), 0.05);     // the overhead door, its panels
    }
    coping(mb, ws, 0, ws.len, F_PAR - 0.14, CONC);
    if (CLOSE) {   // the canopy: a sloping roof of sheet iron hung from the wall by rods, its lamps under it
        const double d0 = 0, d1 = 3.0, ya = 4.35, yb = 3.95;
        face(mb, ws.W(0.3, ya, d0), ws.W(ws.len - 0.2, ya, d0), ws.W(ws.len - 0.2, yb, d1), ws.W(0.3, yb, d1), K(0.30, 0.31, 0.31), UP + ws.n * 0.15);
        face(mb, ws.W(0.3, ya - 0.06, d0), ws.W(ws.len - 0.2, ya - 0.06, d0), ws.W(ws.len - 0.2, yb - 0.06, d1), ws.W(0.3, yb - 0.06, d1), K(0.22, 0.22, 0.22), UP * -1.0);
        rect(mb, ws, 0.3, ws.len - 0.2, yb - 0.3, yb, d1, K(0.33, 0.34, 0.34));
        for (int i = 0; i < 3; i++) {
            const double s = 0.6 + i * (ws.len - 1.0) / 2;
            face(mb, ws.W(s, F_PAR - 0.2, 0), ws.W(s + 0.04, F_PAR - 0.2, 0), ws.W(s + 0.04, yb, d1 - 0.1), ws.W(s, yb, d1 - 0.1), IRON, ws.t);
        }
        for (int i = 0; i < 2; i++) { const double s = 2.0 + i * 3.0; face(mb, ws.W(s - 0.15, yb - 0.08, 1.4), ws.W(s + 0.15, yb - 0.08, 1.4), ws.W(s + 0.15, yb - 0.08, 1.7), ws.W(s - 0.15, yb - 0.08, 1.7), BULB, UP * -1.0); }
    }
    // the side to the 'L': brick, a row of small high windows
    const Wall we = wall_out(EU, SV, EU, DN, 1, 0);
    plinth(mb, we, 0, we.len, CONC, 0.9);
    {
        Hole h[8]; int k = 0;
        for (int i = 0; i < 8; i++) h[k++] = Hole{2.5 + i * 5.0 - 0.6, 2.5 + i * 5.0 + 0.6, 2.8, 3.8};
        holed(mb, we, 0, we.len, 0.9, F_PAR, h, k, BRICK);
        for (int i = 0; i < k; i++) window(mb, we, h[i], 0.18, 2, 1, glass(980 + i, 0, 0.5), BRICK, SASH);
    }
    coping(mb, we, 0, we.len, F_PAR - 0.14, CONC);
    roof(mb, DF, EU, DN, SV, F_H, TAR);
    box(mb, DF, DF + 3.8, 3.5, 10.0, F_H, F_H + 2.8, scale(BRICK2, 0.95), TAR);   // the box the chute comes down into
}
// the chute: an enclosed gallery of sheathing painted light, sloping down the main block's face to the 'L' from the fifth floor,
// near its south corner, to the box on the dock's roof; a level hood where it leaves the wall; steel legs under its lower end
void chute(MeshBuilder& mb) {
    const double u0 = DF + 0.15, u1 = DF + 1.75, vt = SV - 4.5, vb = 9.8, yt = D_G + 3 * D_FL + 0.35, yb = F_H + 0.9, th = 1.8;
    const Col SH = K(0.80, 0.79, 0.74);
    auto seg = [&](double va, double ya, double vb2, double yb2) {
        const V3 a0 = P(u0, va, ya), a1 = P(u1, va, ya), b0 = P(u0, vb2, yb2), b1 = P(u1, vb2, yb2);
        face(mb, a0 + UP * th, a1 + UP * th, b1 + UP * th, b0 + UP * th, scale(SH, 1.04), UP);       // its top
        face(mb, a1, b1, b1 + UP * th, a1 + UP * th, SH, E);                                         // its side to the 'L'
        if (CLOSE) face(mb, a0, a1, b1, b0, scale(SH, 0.62), UP * -1.0);                             // its underside
    };
    seg(vt + 2.2, yt, vt, yt);                                                  // the hood
    seg(vt, yt, vb, yb);
    if (!CLOSE) return;
    face(mb, P(u0, vt + 2.2, yt), P(u1, vt + 2.2, yt), P(u1, vt + 2.2, yt + th), P(u0, vt + 2.2, yt + th), scale(SH, 0.9), S);
    for (int k = 1; k < 4; k++) {                                               // battens on its side
        const double f = k / 4.0, v = vt + (vb - vt) * f, y = yt + (yb - yt) * f;
        face(mb, P(u1 + 0.03, v - 0.06, y), P(u1 + 0.03, v + 0.06, y), P(u1 + 0.03, v + 0.06, y + th), P(u1 + 0.03, v - 0.06, y + th), scale(SH, 0.8), E);
    }
    for (int k = 0; k < 2; k++) {                                               // the legs on the dock's roof
        const double f = 0.62 + 0.18 * k, v = vt + (vb - vt) * f, y = yt + (yb - yt) * f;
        post(mb, u1 - 0.15, v, 0.12, F_H, y, IRON); post(mb, u0 + 0.15, v, 0.12, F_H, y, IRON);
    }
}

// ============================================================================================================================
// Behind: the boiler house and its chimneys, the building of five storeys and the wing of four storeys on Goethe Street, the
// building of two storeys on Sedgwick
// ============================================================================================================================
// The wing (E) out to the 'L': four storeys of concrete frame, wide windows of steel sash between piers capped at the parapet;
// on the end of it over the dock the board OSCAR MAYER & CO. (the photograph of about 1943; here: MEAT PACKING CO.)
void wing(MeshBuilder& mb) {
    const double fl[5] = {0.55, E_G, E_G + E_FL, E_G + 2 * E_FL, E_H};
    const Wall we = wall_out(EU, DN, EU, NV, 1, 0);                           // its face to the 'L', s from the dock northward
    plinth(mb, we, 0, we.len, CONC);
    frame_face(mb, we, 0, we.len, 7, fl, 4, E_PAR, 2.5, 2.35, 1, BRICK, 0.5, 3, 3, STEELSASH);
    const Wall wn = wall_out(EU, NV, EW, NV, 0, -1);                          // its face to Goethe Street
    plinth(mb, wn, 0, wn.len, CONC);
    frame_face(mb, wn, 0, wn.len, 6, fl, 4, E_PAR, 2.5, 2.35, 1, BRICK, 0.5, 3, 3, STEELSASH);
    if (CLOSE) for (int f = 0; f < 2; f++) {                                  // the piers' caps
        const Wall& w = f ? wn : we; const int nb = f ? 6 : 7;
        for (int i = 0; i <= nb; i++) { const double x = m_clamp(w.len * i / nb, 0.35, w.len - 0.35); block(mb, w, x - 0.35, x + 0.35, E_PAR, E_PAR + 0.3, -0.12, 0.12, WHITE); }
        coping(mb, w, 0, w.len, E_PAR - 0.14, CONC);
    }
    // its end over the dock's roof: windows, and the board on the third floor
    const Wall ws = wall_out(EU, DN, DF, DN, 0, 1);
    const double f2 = E_G + E_FL, f3 = E_G + 2 * E_FL, b0 = f3 - 2.0, b1 = f3 - 0.5;      // the third storey's floor and head; the board
    if (!CLOSE) { rect(mb, ws, 0, ws.len, F_PAR, E_PAR, 0, BRICK); rect(mb, ws, 0.3, ws.len - 0.3, b0, b1, 0.08, BOARD); }
    else {
        const double fa[2] = {F_PAR, f2}, fc[2] = {f3, E_H};
        frame_face(mb, ws, 0, ws.len, 2, fa, 1, f2, 2.3, 1.6, 1, BRICK, 0.5, 3, 2, STEELSASH);
        frame_face(mb, ws, 0, ws.len, 2, fc, 1, E_PAR, 2.3, 2.3, 1, BRICK, 0.5, 3, 3, STEELSASH);
        rect(mb, ws, 0, ws.len, f2 + 0.3, f3 - 0.3, -0.1, BRICK);
        block(mb, ws, 0.25, ws.len - 0.25, b0, b1, 0, 0.1, BOARD);
        block(mb, ws, 0.18, ws.len - 0.18, b1, b1 + 0.1, 0, 0.14, K(0.30, 0.30, 0.29), true);
        letters(mb, ws, ws.len / 2, (b0 + b1) / 2, "MEAT PACKING CO.", 0.46, 0.09, 1.0, INK, 0.11);     // (5.3 m of letters on the 6.6 m board)
        coping(mb, ws, 0, ws.len, E_PAR - 0.14, CONC);
    }
    roof(mb, EW, EU, NV, DN, E_H, TAR);
    // on its roof behind the main block's stair tower (1943): a storey of brick and over its south end a tall dark box without
    // windows (ASSUMED a tank house), a railing round its top and a ladder up its side
    const double pu0 = 24.0, pu1 = 35.0, pv0 = -30.0, pv1 = -9.5, py = E_H + 4.2, bu0 = 26.0, bu1 = 34.0, bv0 = -21.0, bv1 = -10.0;
    box(mb, pu0, pu1, pv0, pv1, E_H, py, BRICK2, TAR);
    box(mb, bu0, bu1, bv0, bv1, py, BOX_H, BOX, scale(BOX, 1.2));
    if (!CLOSE) return;
    const double us[2] = {bu0, bu1}, vs[2] = {bv0, bv1};
    for (int i = 0; i < 2; i++) {
        face(mb, P(us[0], vs[i], BOX_H + 0.95), P(us[1], vs[i], BOX_H + 0.95), P(us[1], vs[i], BOX_H + 1.0), P(us[0], vs[i], BOX_H + 1.0), IRON, S * (i ? 1.0 : -1.0));
        face(mb, P(us[i], vs[0], BOX_H + 0.95), P(us[i], vs[1], BOX_H + 0.95), P(us[i], vs[1], BOX_H + 1.0), P(us[i], vs[0], BOX_H + 1.0), IRON, E * (i ? 1.0 : -1.0));
    }
    for (double u = bu0; u <= bu1 + 0.01; u += 2.0) { post(mb, u, bv0, 0.05, BOX_H, BOX_H + 1.0, IRON); post(mb, u, bv1, 0.05, BOX_H, BOX_H + 1.0, IRON); }
    for (double v = bv0 + 2.2; v < bv1 - 0.5; v += 2.2) { post(mb, bu0, v, 0.05, BOX_H, BOX_H + 1.0, IRON); post(mb, bu1, v, 0.05, BOX_H, BOX_H + 1.0, IRON); }
    face(mb, P(bu1 + 0.02, -16.3, py), P(bu1 + 0.02, -16.26, py), P(bu1 + 0.02, -16.26, BOX_H + 1.0), P(bu1 + 0.02, -16.3, BOX_H + 1.0), IRON, E);
    face(mb, P(bu1 + 0.02, -15.74, py), P(bu1 + 0.02, -15.7, py), P(bu1 + 0.02, -15.7, BOX_H + 1.0), P(bu1 + 0.02, -15.74, BOX_H + 1.0), IRON, E);
    for (double y = py + 0.3; y < BOX_H + 0.9; y += 0.4) face(mb, P(bu1 + 0.03, -16.3, y), P(bu1 + 0.03, -15.7, y), P(bu1 + 0.03, -15.7, y + 0.04), P(bu1 + 0.03, -16.3, y + 0.04), IRON, E);
    for (int k = 0; k < 3; k++) {                                              // the brick storey's windows to the 'L'
        const Wall w = wall_out(pu1, pv0 + 2 + k * 6.0, pu1, pv0 + 3.2 + k * 6.0, 1, 0);
        rect(mb, w, 0, 1.2, E_H + 1.2, E_H + 3.0, 0.03, glass(990 + k, 6, 0.4));
        rect(mb, w, 0.57, 0.63, E_H + 1.2, E_H + 3.0, 0.05, SASH); rect(mb, w, 0, 1.2, E_H + 2.07, E_H + 2.13, 0.05, SASH);
    }
}

// The building of five storeys (H) on Goethe Street: brick, rows of windows; its east wall over the wing blank (1943); on its
// roof the smokehouses' flues (ASSUMED).
void north_range(MeshBuilder& mb) {
    const double fl[6] = {0.55, H_G, H_G + H_FL, H_G + 2 * H_FL, H_G + 3 * H_FL, H_H};
    const Wall wn = wall_out(EW, NV, BC, NV, 0, -1);                          // its face to Goethe Street, s from the wing westward
    plinth(mb, wn, 0, wn.len, STONE);
    storeys(mb, wn, 0, wn.len, fl, 5, 7, 1.8, 0.85, 0.6, BRICK, 0.45, 2, 2, 0, STONE);
    rect(mb, wn, 0, wn.len, H_H, H_PAR, 0, BRICK);
    if (CLOSE) block(mb, wn, 0, wn.len, H_H - 0.05, H_H + 0.2, 0, 0.15, scale(BRICK, 1.1));
    coping(mb, wn, 0, wn.len, H_PAR - 0.14);
    const Wall ww = wall_out(BC, NV, BC, IN_, -1, 0);                          // its face to the houses on Sedgwick, s from Goethe southward
    plinth(mb, ww, 0, ww.len, STONE);
    storeys(mb, ww, 0, ww.len, fl, 5, 5, 1.6, 0.85, 0.6, BRICK2, 0.4, 2, 2, 0, STONE);
    rect(mb, ww, 0, ww.len, H_H, H_PAR, 0, BRICK2);
    coping(mb, ww, 0, ww.len, H_PAR - 0.14);
    const Wall ww2 = wall_out(BC, IN_, BC, DN, -1, 0);                         // over the two-storey building
    rect(mb, ww2, 0, ww2.len, I_PAR - 0.3, H_PAR, 0, BRICK2);
    const Wall we = wall_out(EW, NV, EW, DN, 1, 0);                            // over the wing
    rect(mb, we, 0, we.len, E_PAR - 0.3, H_PAR, 0, BRICK2);
    coping(mb, we, 0, we.len, H_PAR - 0.14);
    const Wall ws = wall_out(CD, DN, BC, DN, 0, 1);                            // over the boiler house: windows
    const double fs[4] = {G_PAR, H_G + 2 * H_FL, H_G + 3 * H_FL, H_H};
    storeys(mb, ws, 0, ws.len, fs, 3, 6, 1.6, 0.6, 0.6, BRICK2, 0.4, 2, 2);
    rect(mb, ws, 0, ws.len, H_H, H_PAR, 0, BRICK2);
    coping(mb, ws, 0, ws.len, H_PAR - 0.14);
    roof(mb, BC, EW, NV, DN, H_H, TAR);
    if (CLOSE) {
        // the smokehouses' flues: square sheet-iron stacks with caps
        const double fu[6] = {-9.5, -5.0, -0.5, -9.5, -5.0, -0.5}, fv[6] = {-29.0, -29.0, -29.0, -14.0, -14.0, -14.0};
        for (int i = 0; i < 6; i++) {
            box(mb, fu[i] - 0.3, fu[i] + 0.3, fv[i] - 0.3, fv[i] + 0.3, H_H, H_H + 3.0, TIN, SOOT);
            box(mb, fu[i] - 0.45, fu[i] + 0.45, fv[i] - 0.45, fv[i] + 0.45, H_H + 3.2, H_H + 3.3, scale(TIN, 0.8), scale(TIN, 0.9));
            for (int k = 0; k < 4; k++) { const double a = PI / 4 + k * PI / 2; post(mb, fu[i] + 0.38 * m_cos(a), fv[i] + 0.38 * m_sin(a), 0.04, H_H + 3.0, H_H + 3.2, IRON); }
        }
    }
}

// The boiler house (G) between them, two storeys, and its two chimneys of brick: the taller round and tapering, its top sooty
// under an iron band (1936, 1980); the shorter ASSUMED from the photograph of 1936
void boiler_house(MeshBuilder& mb) {
    roof(mb, BC, CD, DN, CN, G_H, TAR);
    const Wall ww = wall_out(BC, DN, BC, CN, -1, 0);                           // the bit over the two-storey building
    rect(mb, ww, 0, ww.len, I_PAR - 0.3, G_PAR, 0, BRICK2);
    if (CLOSE) box(mb, 1.5, 8.5, -5.0, 4.0, G_H, G_H + 1.6, K(0.42, 0.40, 0.36), K(0.36, 0.38, 0.40));       // a monitor over the boilers
    if (!CLOSE) {                                                               // far off: two tapering shafts
        const double r1[2] = {1.6, 1.15}, y1[2] = {G_H - 0.5, 34.0}, r2[2] = {1.1, 0.85}, y2[2] = {G_H - 0.5, 28.5};
        lathe(mb, -2.5, 0.0, r1, y1, 2, 6, BRICK); lathe(mb, -8.5, 2.0, r2, y2, 2, 6, BRICK2);
        return;
    }
    const int sg = 14;
    {
        const double rr[3] = {1.6, 1.12, 1.12}, yy[3] = {G_H - 0.5, 31.0, 33.2};
        lathe(mb, -2.5, 0.0, rr, yy, 3, sg, BRICK);
        const double rs[4] = {1.12, 1.24, 1.18, 0.9}, ys[4] = {33.2, 33.5, 34.0, 34.0};
        lathe(mb, -2.5, 0.0, rs, ys, 4, sg, SOOT);
        const double ri[3] = {0.9, 0.9, 0.0}, yi[3] = {34.0, 32.0, 32.0};
        lathe(mb, -2.5, 0.0, ri, yi, 3, sg, K(0.06, 0.05, 0.05));
    }
    {
        const double rr[3] = {1.1, 0.8, 0.8}, yy[3] = {G_H - 0.5, 26.6, 28.0};
        lathe(mb, -8.5, 2.0, rr, yy, 3, sg, BRICK2);
        const double rs[3] = {0.8, 0.9, 0.65}, ys[3] = {28.0, 28.5, 28.5};
        lathe(mb, -8.5, 2.0, rs, ys, 3, sg, SOOT);
        const double ri[3] = {0.65, 0.65, 0.0}, yi[3] = {28.5, 27.3, 27.3};
        lathe(mb, -8.5, 2.0, ri, yi, 3, sg, K(0.06, 0.05, 0.05));
    }
}

// The building of two storeys (I) on Sedgwick north of the corner [ASSUMED: the one before which the Wienermobile stood in
// 1936]: brick, white-framed windows over a white-painted sill band
void sedgwick_building(MeshBuilder& mb) {
    const Wall wf = wall_out(WU, AN, WU, IN_, -1, 0);                          // its front, s from the corner building northward
    plinth(mb, wf, 0, wf.len, STONE);
    const double fl[3] = {0.55, I_G, I_H};
    storeys(mb, wf, 0, wf.len, fl, 2, 5, 1.6, 0.6, 0.5, BRICK, 0.3, 2, 2, 0, Col{0, 0, 0, 0}, WSASH);
    if (CLOSE) block(mb, wf, 0, wf.len, I_G - 0.05, I_G + 0.3, 0, 0.1, WHITE);
    rect(mb, wf, 0, wf.len, I_H, I_PAR, 0, BRICK);
    coping(mb, wf, 0, wf.len, I_PAR - 0.14);
    const Wall wn = wall_out(BC, IN_, WU, IN_, 0, -1);                         // its side to the houses: a few windows
    plinth(mb, wn, 0, wn.len, STONE);
    storeys(mb, wn, 0, wn.len, fl, 2, 6, 1.2, 0.9, 0.6, BRICK2, 0.25, 1, 2);
    rect(mb, wn, 0, wn.len, I_H, I_PAR, 0, BRICK2);
    coping(mb, wn, 0, wn.len, I_PAR - 0.14);
    roof(mb, WU, BC, IN_, AN, I_H, TAR);
}
}   // namespace

void oscar_mayer_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3; SEQ = 0;
    corner_building(mb);
    four_storey(mb);
    five_storey(mb);
    main_block(mb);
    dock(mb);
    chute(mb);
    wing(mb);
    north_range(mb);
    boiler_house(mb);
    sedgwick_building(mb);
}
