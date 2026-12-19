// The landmark churches modelled in full (a landmark tier of shape "church"): the seven that stand nearest the line, each from
// its particulars in data/churches.json (by tools/build_skyline.py into src/gen/skyline.cpp). One builder makes them all: a body
// (a hall under one roof, or a nave over lower aisles), an apse, a transept, towers with their belfries and tops (a spire, an
// onion, a crown of pinnacles, a cap, a tiled roof, a cupola), a dome on a drum, a portico of columns, an annex; walls of brick
// or stone with pilasters or buttresses, windows of stained glass, a rose window, portals, clock faces, crosses.
// Stained glass is marked by a normal of length 3 (gfx.h): by day it is dark and jewel-coloured, after dark it glows in its own
// colours, lit from inside. Close to (`in`), the glass is drawn blended and the inside is built behind it: floor, walls and
// vaults, columns or arcades, pews either side of a centre aisle, a sanctuary with its high altar (a Gothic reredos, a Baroque
// retable, a baldachin), the communion rail, an organ gallery, and hanging lamps that light at dusk.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, A, N;                                    // the frame: the body's centre on its ground; along the axis towards the front; across, to the right
V3 P(double u, double v, double y) { return C + A * u + N * v + UP * y; }
Col c3(const u8* c, double k = 1) { return scale(Col{c[0], c[1], c[2], 255}, k); }
const Col GILT = rgb(0.66, 0.55, 0.30), IRON = rgb(0.16, 0.16, 0.17), DARK = rgb(0.10, 0.10, 0.11), DOOR = rgb(0.30, 0.20, 0.13),
          LOUVRE = rgb(0.17, 0.16, 0.15), CLOCK = rgb(0.90, 0.88, 0.80, 0.45), MARBLE = rgb(0.90, 0.88, 0.84), OAK = rgb(0.30, 0.20, 0.13),
          RUG = rgb(0.46, 0.10, 0.10), BULB = rgb(0.96, 0.92, 0.80, 0.0), REDLAMP = rgb(0.85, 0.08, 0.05, 0.0), PIPE = rgb(0.72, 0.72, 0.70);
int LOD = 1;                                   // 0 far off (masses), 1 close to (detail, the glass opaque), 2 close to with the inside

void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, bool blend = false) {
    V3 n = cross(b - a, d - a);
    if (dot(n, want) < 0) mb.quad(d, c, b, a, col, blend); else mb.quad(a, b, c, d, col, blend);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want, bool blend = false) {
    V3 n = normalize(cross(b - a, c - a));
    if (dot(n, want) < 0) { n = n * -1.0; V3 t = b; b = c; c = t; }
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col), blend);
}
// a box in the frame (no bottom), u0..u1 along the axis, v0..v1 across
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col side, Col top) {
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), side, A * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), side, A);
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(side, 0.94), N * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(side, 0.94), N);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
}
// an upright prism of `sides` faces round (u, v), radius r to its corners, turned by rot
V3 ring(double u, double v, double r, int sides, int k, double y, double rot = 0) {
    double a = rot + 2 * PI * k / sides; return P(u + r * m_cos(a), v + r * m_sin(a), y);
}
void prism(MeshBuilder& mb, double u, double v, double r, int sides, double y0, double y1, Col col, double rot = 0, bool cap = true) {
    for (int k = 0; k < sides; k++) {
        V3 a = ring(u, v, r, sides, k, y0, rot), b = ring(u, v, r, sides, k + 1, y0, rot);
        V3 mid = (a + b) * 0.5 - P(u, v, y0); mid.y = 0;
        face(mb, a, b, ring(u, v, r, sides, k + 1, y1, rot), ring(u, v, r, sides, k, y1, rot), scale(col, 0.9 + 0.1 * hash2(k, sides)), mid);
    }
    if (cap) for (int k = 0; k < sides; k++) tri(mb, P(u, v, y1), ring(u, v, r, sides, k, y1, rot), ring(u, v, r, sides, k + 1, y1, rot), scale(col, 0.85), UP);
}
// a pyramid or spire: from radius r at y0 to a point at y1
void spire(MeshBuilder& mb, double u, double v, double r, int sides, double y0, double y1, Col col, double rot = 0) {
    for (int k = 0; k < sides; k++) {
        V3 a = ring(u, v, r, sides, k, y0, rot), b = ring(u, v, r, sides, k + 1, y0, rot);
        V3 mid = (a + b) * 0.5 - P(u, v, y0); mid.y = r * 0.3;
        tri(mb, a, b, P(u, v, y1), scale(col, 0.88 + 0.12 * hash2(k, 7)), mid);
    }
}
// a surface of revolution round (u, v): radii and heights of its profile, from the bottom up; smooth shaded
void lathe(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, int seg, Col col) {
    int v0 = mb.v.n, i0 = mb.io.n;
    for (int j = 0; j + 1 < np; j++)
        for (int k = 0; k < seg; k++) {
            V3 a = ring(u, v, rr[j], seg, k, yy[j]), b = ring(u, v, rr[j], seg, k + 1, yy[j]), c = ring(u, v, rr[j + 1], seg, k + 1, yy[j + 1]), d = ring(u, v, rr[j + 1], seg, k, yy[j + 1]);
            V3 out = (a + b) * 0.5 - P(u, v, yy[j]); out.y = 0;
            if (rr[j + 1] < 0.001) tri(mb, a, b, c, col, out + UP * 0.5); else face(mb, a, b, c, d, col, out + UP * 0.2);
        }
    mb.smooth(v0, i0);
}
// a cross on top, facing the front
void cross_at(MeshBuilder& mb, double u, double v, double y, double h) {
    double t = m_max(0.09, h * 0.07);
    box(mb, u - t, u + t, v - t, v + t, y, y + h, GILT, GILT);
    box(mb, u - t, u + t, v - h * 0.3, v + h * 0.3, y + h * 0.62, y + h * 0.62 + 2 * t, GILT, GILT);
}

// ---- openings in a wall ----
// A wall's plane: o its foot at x = 0 (heights from the frame's ground), along h, facing n. An opening: centred at x, w wide, its
// sill at ys and its arch springing at yk; a rose window is a circle centred at (x, yk), w across; a door is an arched opening
// that is filled with a door, not glass.
enum { OP_POINTED, OP_ROUND, OP_ROSE, OP_DOOR_ROUND, OP_DOOR_POINTED, OP_FLAT, OP_DOOR_FLAT };       // flat: a square head (the deco chapel's)
struct Op { double x, w, ys, yk; int kind, lights, seed; };
bool roundish(const Op& e) { return e.kind == OP_ROUND || e.kind == OP_DOOR_ROUND; }
double top_of(const Op& e) { return e.kind == OP_ROSE ? e.yk + e.w / 2 : e.kind >= OP_FLAT ? e.yk : roundish(e) ? e.yk + e.w / 2 : e.yk + e.w * 0.866; }
double foot_of(const Op& e) { return e.kind == OP_ROSE ? e.yk - e.w / 2 : e.ys; }
const int AK = 8;                                // segments of an arch
// the arch from the left springing point over to the right one (AK + 1 points)
int arch(const Op& e, double* px, double* py) {
    double hw = e.w / 2; int n = 0;
    if (e.kind >= OP_FLAT) { px[0] = e.x - hw; py[0] = e.yk; px[1] = e.x + hw; py[1] = e.yk; return 2; }
    if (roundish(e)) { for (int i = 0; i <= AK; i++) { double t = PI * (1 - (double)i / AK); px[n] = e.x + hw * m_cos(t); py[n] = e.yk + hw * m_sin(t); n++; } return n; }
    for (int i = 0; i <= AK / 2; i++) { double t = PI - (PI / 3) * i / (AK / 2); px[n] = e.x + hw + e.w * m_cos(t); py[n] = e.yk + e.w * m_sin(t); n++; }      // (an equilateral arch)
    for (int i = AK / 2 - 1; i >= 0; i--) { double t = PI - (PI / 3) * i / (AK / 2); px[n] = e.x - hw - e.w * m_cos(t); py[n] = e.yk + e.w * m_sin(t); n++; }
    return n;
}
const int RK = 24;                                // segments round a rose window
struct Wall { V3 o, h, n; V3 W(double x, double y, double d = 0) const { return o + h * x + UP * y - n * d; } };
// The wall's face from x0 to x1 and y0 to y1 with the openings cut out of it. Openings whose widths overlap make one column
// and stand one over another (a portal under a rose window).
void holed(MeshBuilder& mb, const Wall& wl, double x0, double x1, double y0, double y1, const Op* ops, int nops, Col col, double d = 0) {
    auto q = [&](double xa, double xb, double ya, double yb) { if (xb - xa > 0.005 && yb - ya > 0.005) face(mb, wl.W(xa, ya, d), wl.W(xb, ya, d), wl.W(xb, yb, d), wl.W(xa, yb, d), col, wl.n); };
    int used[64] = {0}; double cur = x0;
    for (;;) {
        int k = -1;
        for (int i = 0; i < nops && i < 64; i++) if (!used[i] && (k < 0 || ops[i].x - ops[i].w / 2 < ops[k].x - ops[k].w / 2)) k = i;
        if (k < 0) break;
        double cx0 = ops[k].x - ops[k].w / 2, cx1 = ops[k].x + ops[k].w / 2;
        int col_[16], nc = 0; bool grew = true;
        while (grew) {
            grew = false;
            for (int i = 0; i < nops && i < 64; i++)
                if (!used[i] && ops[i].x - ops[i].w / 2 < cx1 - 0.01 && ops[i].x + ops[i].w / 2 > cx0 + 0.01 && nc < 16) {
                    used[i] = 1; col_[nc++] = i; cx0 = m_min(cx0, ops[i].x - ops[i].w / 2); cx1 = m_max(cx1, ops[i].x + ops[i].w / 2); grew = true;
                }
        }
        for (int a = 0; a < nc; a++) for (int b = a + 1; b < nc; b++) if (foot_of(ops[col_[b]]) < foot_of(ops[col_[a]])) { int t = col_[a]; col_[a] = col_[b]; col_[b] = t; }
        q(cur, cx0, y0, y1);
        double yc = y0;
        for (int a = 0; a < nc; a++) {
            const Op& e = ops[col_[a]]; double hw = e.w / 2, bt = foot_of(e), tp = top_of(e);
            q(cx0, cx1, yc, bt);
            q(cx0, e.x - hw, bt, tp); q(e.x + hw, cx1, bt, tp);
            if (e.kind == OP_ROSE) {
                for (int qd = 0; qd < 4; qd++) {
                    double sx = qd == 0 || qd == 3 ? 1 : -1, sy = qd < 2 ? 1 : -1;
                    V3 corner = wl.W(e.x + sx * hw, e.yk + sy * hw, d);
                    for (int i = qd * RK / 4; i < (qd + 1) * RK / 4; i++) {
                        double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK;
                        tri(mb, corner, wl.W(e.x + hw * m_cos(t0), e.yk + hw * m_sin(t0), d), wl.W(e.x + hw * m_cos(t1), e.yk + hw * m_sin(t1), d), col, wl.n);
                    }
                }
            } else {
                double px[AK + 2], py[AK + 2]; int np = arch(e, px, py), mid = np / 2;
                for (int i = 0; i < mid; i++) tri(mb, wl.W(e.x - hw, tp, d), wl.W(px[i], py[i], d), wl.W(px[i + 1], py[i + 1], d), col, wl.n);
                for (int i = mid; i < np - 1; i++) tri(mb, wl.W(e.x + hw, tp, d), wl.W(px[i], py[i], d), wl.W(px[i + 1], py[i + 1], d), col, wl.n);
            }
            yc = tp;
        }
        q(cx0, cx1, yc, y1);
        cur = cx1;
    }
    q(cur, x1, y0, y1);
}
// the lining of an opening through the wall, from d0 to d1 behind its face
void reveal(MeshBuilder& mb, const Wall& wl, const Op& e, double d0, double d1, Col col) {
    double hw = e.w / 2;
    if (e.kind == OP_ROSE) {
        for (int i = 0; i < RK; i++) {
            double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK, tm = (t0 + t1) / 2;
            face(mb, wl.W(e.x + hw * m_cos(t0), e.yk + hw * m_sin(t0), d0), wl.W(e.x + hw * m_cos(t1), e.yk + hw * m_sin(t1), d0),
                 wl.W(e.x + hw * m_cos(t1), e.yk + hw * m_sin(t1), d1), wl.W(e.x + hw * m_cos(t0), e.yk + hw * m_sin(t0), d1), col, wl.h * -m_cos(tm) + UP * -m_sin(tm));
        }
        return;
    }
    face(mb, wl.W(e.x - hw, e.ys, d0), wl.W(e.x - hw, e.yk, d0), wl.W(e.x - hw, e.yk, d1), wl.W(e.x - hw, e.ys, d1), col, wl.h);
    face(mb, wl.W(e.x + hw, e.ys, d0), wl.W(e.x + hw, e.yk, d0), wl.W(e.x + hw, e.yk, d1), wl.W(e.x + hw, e.ys, d1), col, wl.h * -1.0);
    face(mb, wl.W(e.x - hw, e.ys, d0), wl.W(e.x + hw, e.ys, d0), wl.W(e.x + hw, e.ys, d1), wl.W(e.x - hw, e.ys, d1), scale(col, 1.06), UP);
    double px[AK + 2], py[AK + 2]; int np = arch(e, px, py);
    for (int i = 0; i + 1 < np; i++) {
        V3 in = wl.h * (e.x - (px[i] + px[i + 1]) / 2) + UP * (e.yk - (py[i] + py[i + 1]) / 2);
        if (e.kind >= OP_FLAT) in = UP * -1.0;          // (a square head's soffit)
        face(mb, wl.W(px[i], py[i], d0), wl.W(px[i + 1], py[i + 1], d0), wl.W(px[i + 1], py[i + 1], d1), wl.W(px[i], py[i], d1), scale(col, 0.92), in);
    }
}
// stained glass: dark jewel colours by day (gfx.h: a normal of length 3 glows in its own colour after dark)
Col glass_col(int pal, double h, double alpha) {
    static const double J[7][3] = {{0.08, 0.13, 0.36}, {0.36, 0.05, 0.07}, {0.36, 0.26, 0.05}, {0.06, 0.24, 0.12}, {0.21, 0.08, 0.29}, {0.27, 0.27, 0.24}, {0.38, 0.20, 0.05}};
    static const double Wt[3][7] = {{0.42, 0.26, 0.08, 0.07, 0.09, 0.05, 0.03}, {0.24, 0.16, 0.15, 0.10, 0.08, 0.19, 0.08}, {0.10, 0.04, 0.16, 0.14, 0.03, 0.30, 0.23}};
    int k = 0; double acc = 0;
    for (k = 0; k < 6; k++) { acc += Wt[pal][k]; if (h < acc) break; }
    return rgb(J[k][0], J[k][1], J[k][2], alpha);
}
void gtri(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 n3, Col col, bool blend) {
    mb.tri(mb.vert(a, n3, col), mb.vert(b, n3, col), mb.vert(c, n3, col), blend);
}
void gquad(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, V3 n3, Col col, bool blend) {
    u32 i = mb.vert(a, n3, col); mb.vert(b, n3, col); mb.vert(c, n3, col); mb.vert(d, n3, col);
    mb.tri(i, i + 1, i + 2, blend); mb.tri(i, i + 2, i + 3, blend);
}
// The glass in an opening, d behind the wall's face, in cells of colour between its lights' mullions; a rose window in rings
void glazing(MeshBuilder& mb, const Wall& wl, const Op& e, double d, bool blend, int pal, Col stone) {
    const double al = blend ? 0.62 : 1.0; const V3 n3 = wl.n * 3.0; double hw = e.w / 2;
    auto G = [&](int i, int j) { return glass_col(pal, hash2(e.seed * 31 + i, j * 17 + e.seed), al); };
    if (e.kind == OP_ROSE) {
        const double rr[4] = {0, 0.28, 0.62, 1.0};
        for (int ring_ = 0; ring_ < 3; ring_++) {
            int segs = ring_ == 0 ? 8 : RK;
            for (int i = 0; i < segs; i++) {
                double t0 = 2 * PI * i / segs, t1 = 2 * PI * (i + 1) / segs; double r0 = hw * rr[ring_] * 0.98, r1 = hw * rr[ring_ + 1] * 0.98;
                Col c = G(ring_ * 7 + (ring_ == 2 ? i % 2 : i % 3), ring_);
                if (ring_ == 0) gtri(mb, wl.W(e.x, e.yk, d), wl.W(e.x + r1 * m_cos(t0), e.yk + r1 * m_sin(t0), d), wl.W(e.x + r1 * m_cos(t1), e.yk + r1 * m_sin(t1), d), n3, c, blend);
                else gquad(mb, wl.W(e.x + r0 * m_cos(t0), e.yk + r0 * m_sin(t0), d), wl.W(e.x + r0 * m_cos(t1), e.yk + r0 * m_sin(t1), d),
                           wl.W(e.x + r1 * m_cos(t1), e.yk + r1 * m_sin(t1), d), wl.W(e.x + r1 * m_cos(t0), e.yk + r1 * m_sin(t0), d), n3, c, blend);
            }
        }
        if (LOD >= 1) {        // the tracery: a ring and spokes of stone in front of the glass
            for (int i = 0; i < RK; i += 2) {
                double t = 2 * PI * i / RK; V3 dir = wl.h * m_cos(t) + UP * m_sin(t), side = wl.h * -m_sin(t) + UP * m_cos(t);
                V3 a = wl.W(e.x, e.yk, d - 0.06) + dir * (hw * 0.28), b = wl.W(e.x, e.yk, d - 0.06) + dir * (hw * 0.98);
                face(mb, a - side * 0.07, b - side * 0.07, b + side * 0.07, a + side * 0.07, stone, wl.n);
            }
            for (int ring_ = 1; ring_ < 3; ring_++)
                for (int i = 0; i < RK; i++) {
                    double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK, r = hw * (ring_ == 1 ? 0.28 : 0.62);
                    face(mb, wl.W(e.x + (r - 0.1) * m_cos(t0), e.yk + (r - 0.1) * m_sin(t0), d - 0.06), wl.W(e.x + (r - 0.1) * m_cos(t1), e.yk + (r - 0.1) * m_sin(t1), d - 0.06),
                         wl.W(e.x + (r + 0.1) * m_cos(t1), e.yk + (r + 0.1) * m_sin(t1), d - 0.06), wl.W(e.x + (r + 0.1) * m_cos(t0), e.yk + (r + 0.1) * m_sin(t0), d - 0.06), stone, wl.n);
                }
        }
        return;
    }
    // Each light as a window of the period: a border, a ground, and in its middle a standing figure under a canopy; in small
    // pieces close to (leaded), larger ones farther off
    int L = e.lights < 1 ? 1 : e.lights;
    const double cellW = LOD == 2 ? 0.42 : 0.9, cellH = LOD == 2 ? 0.55 : 1.2;
    int cols = (int)m_max(1, (e.w / L) / cellW + 0.5), rows = (int)m_max(1, (e.yk - e.ys) / cellH + 0.5);
    // the window's colours: its border, its ground, the figure's robe, mantle and the canopy over it
    auto pick = [&](int k) { return glass_col(pal, hash2(e.seed * 131 + k, 77), al); };
    Col border = glass_col(pal == 2 ? 2 : 0, hash2(e.seed, 3) * 0.68, al), ground = pal == 0 ? glass_col(0, 0.1, al) : glass_col(pal, 0.62 + 0.3 * hash2(e.seed, 5), al);
    Col robe = glass_col(0, 0.45 + 0.2 * hash2(e.seed, 7), al), mantle = pick(2), canopy = glass_col(1, 0.4, al), face_ = rgb(0.34, 0.28, 0.22, al);
    for (int i = 0; i < L; i++)
        for (int c = 0; c < cols; c++)
            for (int j = 0; j < rows; j++) {
                double xa = e.x - hw + e.w * (i * cols + c) / (L * cols), xb = e.x - hw + e.w * (i * cols + c + 1) / (L * cols);
                double ya = e.ys + (e.yk - e.ys) * j / rows, yb = e.ys + (e.yk - e.ys) * (j + 1) / rows;
                double fx = (c + 0.5) / cols, fy = (j + 0.5) / rows;          // within the light, 0..1
                Col col = ground;
                if (c == 0 || c == cols - 1 || j == 0) col = border;
                else if (fy > 0.2 && fy < 0.78 && m_abs(fx - 0.5) < 0.34) col = fy > 0.68 ? face_ : (fy > 0.42 && m_abs(fx - 0.5) > 0.16) ? mantle : robe;
                else if (fy >= 0.78 && fy < 0.95 && m_abs(fx - 0.5) < 0.42) col = canopy;
                else if (pal != 0 && hash2(e.seed * 7 + i * 31 + c, j) < 0.18) col = pick(10 + j % 3);
                gquad(mb, wl.W(xa, ya, d), wl.W(xb, ya, d), wl.W(xb, yb, d), wl.W(xa, yb, d), n3, col, blend);
            }
    double px[AK + 2], py[AK + 2]; int np = arch(e, px, py);
    for (int i = 0; i + 1 < np; i++) gtri(mb, wl.W(e.x, e.yk, d), wl.W(px[i], py[i], d), wl.W(px[i + 1], py[i + 1], d), n3, i % 2 ? border : canopy, blend);
    if (LOD == 2) {           // the leading, close to: dark lines over the glass
        for (int k = 1; k < L * cols; k++) {
            double x = e.x - hw + e.w * k / (L * cols);
            face(mb, wl.W(x - 0.018, e.ys, d - 0.01), wl.W(x + 0.018, e.ys, d - 0.01), wl.W(x + 0.018, e.yk, d - 0.01), wl.W(x - 0.018, e.yk, d - 0.01), DARK, wl.n);
        }
        for (int j = 1; j <= rows; j++) {
            double y = e.ys + (e.yk - e.ys) * j / rows;
            face(mb, wl.W(e.x - hw, y - 0.018, d - 0.01), wl.W(e.x + hw, y - 0.018, d - 0.01), wl.W(e.x + hw, y + 0.018, d - 0.01), wl.W(e.x - hw, y + 0.018, d - 0.01), DARK, wl.n);
        }
    }
    if (LOD >= 1) {           // mullions between the lights, up into the head; a transom bar across where the arch springs
        for (int i = 1; i < L; i++) {
            double x = e.x - hw + e.w * i / L, yt = e.yk + (top_of(e) - e.yk) * (L == 2 ? 0.55 : 0.4);
            face(mb, wl.W(x - 0.08, e.ys, d - 0.05), wl.W(x + 0.08, e.ys, d - 0.05), wl.W(x + 0.08, yt, d - 0.05), wl.W(x - 0.08, yt, d - 0.05), stone, wl.n);
        }
        face(mb, wl.W(e.x - hw, e.yk - 0.07, d - 0.04), wl.W(e.x + hw, e.yk - 0.07, d - 0.04), wl.W(e.x + hw, e.yk + 0.07, d - 0.04), wl.W(e.x - hw, e.yk + 0.07, d - 0.04), stone, wl.n);
    }
}
// a door in a portal: panels of wood set back in it, and the arch's head filled with stone
void door(MeshBuilder& mb, const Wall& wl, const Op& e, double d, Col stone) {
    double hw = e.w / 2;
    face(mb, wl.W(e.x - hw, e.ys, d), wl.W(e.x + hw, e.ys, d), wl.W(e.x + hw, e.yk, d), wl.W(e.x - hw, e.yk, d), DOOR, wl.n);
    double px[AK + 2], py[AK + 2]; int np = arch(e, px, py);
    for (int i = 0; i + 1 < np; i++) tri(mb, wl.W(e.x, e.yk, d), wl.W(px[i], py[i], d), wl.W(px[i + 1], py[i + 1], d), scale(stone, 0.9), wl.n);
    if (LOD >= 1) face(mb, wl.W(e.x - 0.05, e.ys, d - 0.03), wl.W(e.x + 0.05, e.ys, d - 0.03), wl.W(e.x + 0.05, e.yk, d - 0.03), wl.W(e.x - 0.05, e.yk, d - 0.03), DARK, wl.n);
}
// archivolts: bands of stone round an arched opening on the wall's face
void archivolt(MeshBuilder& mb, const Wall& wl, const Op& e, double width, double proud, Col stone) {
    if (e.kind == OP_ROSE) {
        for (int i = 0; i < RK; i++) {
            double t0 = 2 * PI * i / RK, t1 = 2 * PI * (i + 1) / RK, r0 = e.w / 2, r1 = e.w / 2 + width;
            face(mb, wl.W(e.x + r0 * m_cos(t0), e.yk + r0 * m_sin(t0), -proud), wl.W(e.x + r0 * m_cos(t1), e.yk + r0 * m_sin(t1), -proud),
                 wl.W(e.x + r1 * m_cos(t1), e.yk + r1 * m_sin(t1), -proud), wl.W(e.x + r1 * m_cos(t0), e.yk + r1 * m_sin(t0), -proud), stone, wl.n);
        }
        return;
    }
    Op o2 = e; o2.w = e.w + 2 * width; double px[AK + 2], py[AK + 2], qx[AK + 2], qy[AK + 2];
    int np = arch(e, px, py); arch(o2, qx, qy);
    for (int i = 0; i + 1 < np; i++)
        face(mb, wl.W(px[i], py[i], -proud), wl.W(px[i + 1], py[i + 1], -proud), wl.W(qx[i + 1], qy[i + 1], -proud), wl.W(qx[i], qy[i], -proud), stone, wl.n);
    double hw = e.w / 2;
    face(mb, wl.W(e.x - hw - width, e.ys, -proud), wl.W(e.x - hw, e.ys, -proud), wl.W(e.x - hw, e.yk, -proud), wl.W(e.x - hw - width, e.yk, -proud), stone, wl.n);
    face(mb, wl.W(e.x + hw, e.ys, -proud), wl.W(e.x + hw + width, e.ys, -proud), wl.W(e.x + hw + width, e.yk, -proud), wl.W(e.x + hw, e.yk, -proud), stone, wl.n);
}

// ---- a wall with its openings, outside and in ----
struct Ctx {
    const SkyChurchModel* s; MeshBuilder* mb; MeshBuilder* in; Col wall, trim, roof, top, inWall;
    double T, foot; int pal;
    Op front[12], rear[4]; int nFront, nRear; Wall wFront, wRear;       // the end walls' openings (x across the whole width), for the inside
};
const double GLASS_D = 0.38;                     // the glass, behind the wall's face
// One wall run: its outside face with the openings cut and filled (glass, doors), and close to with the inside its inner face
// T behind, lined through; the inner face up to yi (the inside's springing); `solid`: no inner face (a screen above the roofs)
void wall_run(Ctx& x, const Wall& wl, double len, double y0, double y1, Op* ops, int nops, double yi, bool inner = true) {
    MeshBuilder& mb = *x.mb;
    if (LOD == 0) { face(mb, wl.W(0, y0), wl.W(len, y0), wl.W(len, y1), wl.W(0, y1), x.wall, wl.n); return; }
    holed(mb, wl, 0, len, y0, y1, ops, nops, x.wall);
    for (int i = 0; i < nops; i++) {
        const Op& e = ops[i]; bool isDoor = e.kind == OP_DOOR_ROUND || e.kind == OP_DOOR_POINTED;
        if (e.lights < 0) continue;
        reveal(mb, wl, e, 0, isDoor ? 0.55 : GLASS_D, scale(x.trim, 0.92));
        archivolt(mb, wl, e, isDoor ? 0.55 : 0.28, isDoor ? 0.12 : 0.06, x.trim);
        if (isDoor) door(mb, wl, e, 0.55, x.trim);
        else glazing(mb, wl, e, GLASS_D, LOD == 2, x.pal, x.trim);
        if (!isDoor && e.kind != OP_ROSE) {      // a stone sill
            double hw = e.w / 2 + 0.15;
            face(mb, wl.W(e.x - hw, e.ys - 0.18, -0.16), wl.W(e.x + hw, e.ys - 0.18, -0.16), wl.W(e.x + hw, e.ys, -0.16), wl.W(e.x - hw, e.ys, -0.16), x.trim, wl.n);
            face(mb, wl.W(e.x - hw, e.ys, -0.16), wl.W(e.x + hw, e.ys, -0.16), wl.W(e.x + hw, e.ys, 0), wl.W(e.x - hw, e.ys, 0), scale(x.trim, 1.05), UP);
        }
    }
    if (LOD == 2 && inner && x.in) {
        Wall wi = {wl.o - wl.n * x.T, wl.h, wl.n * -1.0};
        // (the inner wall's openings are the same, seen from inside: x runs the same way along the wall)
        Op io[64]; int ni = 0;
        for (int i = 0; i < nops && ni < 64; i++) if (top_of(ops[i]) <= yi + 0.01) io[ni++] = ops[i];
        holed(*x.in, wi, 0, len, 0, yi, io, ni, x.inWall);
        for (int i = 0; i < ni; i++) {
            const Op& e = io[i]; bool isDoor = e.kind == OP_DOOR_ROUND || e.kind == OP_DOOR_POINTED;
            Wall wo = wl; reveal(*x.in, wo, e, isDoor ? 0.55 : GLASS_D, x.T, scale(x.inWall, 0.9));
            if (isDoor) door(*x.in, wi, e, x.T - 0.55 - 0.01 < 0 ? 0 : 0.0, x.inWall);
        }
    }
}

// ---- the parts ----
// the windows of one side wall run from u0 to u1: the bays' windows that fall in it, clear of the transept, towers and annex
int side_windows(const SkyChurchModel& s, double u0, double u1, double side, double ys, double h, double w, Op* out, int seed, bool clerestory) {
    const double uF = s.L / 2, uB = -s.L / 2;
    double mF = 3.0, mB = 2.5;
    for (int t = 0; t < s.ntw; t++) if (s.tu[t] > uF - s.tw - 1) mF = m_max(mF, uF - (s.tu[t] - s.tw / 2) + 1.0);
    double pitch = (uF - mF - (uB + mB)) / (s.bays > 0 ? s.bays : 1); int n = 0;
    for (int i = 0; i < s.bays && n < 32; i++) {
        double u = uB + mB + pitch * (i + 0.5);
        if (u - w / 2 < u0 + 0.4 || u + w / 2 > u1 - 0.4) continue;
        if (s.trD > 0 && m_abs(u - s.trU) < s.trD / 2 + w / 2 + 0.5) continue;
        bool hit = false;
        for (int t = 0; t < s.ntw; t++)
            if (m_abs(u - s.tu[t]) < s.tw / 2 + w / 2 + 0.3 && s.tv[t] * side > 0 && m_abs(s.tv[t]) + s.tw / 2 > (clerestory ? s.naveW / 2 : s.W / 2) - 0.5) hit = true;
        if (!clerestory && s.annex[4] > 0 && side * (s.annex[2] + s.annex[3]) > 0 && u > s.annex[0] - w && u < s.annex[1] + w && s.annex[4] > ys) hit = true;
        if (hit) continue;
        double yk = s.round ? ys + h - w / 2 : ys + h - w * 0.866;
        out[n++] = Op{u, w, ys, yk, s.round ? OP_ROUND : OP_POINTED, s.lights, seed + i};
    }
    return n;
}
// buttresses (Gothic) or pilasters (the others) at the bays' edges along a side wall, and a cornice under the eaves
void side_dressing(Ctx& x, double u0, double u1, double side, double vwall, double y1, bool gothic) {
    const SkyChurchModel& s = *x.s; MeshBuilder& mb = *x.mb;
    if (LOD == 0) return;
    const double uF = s.L / 2, uB = -s.L / 2; double mF = 3.0, mB = 2.5;
    for (int t = 0; t < s.ntw; t++) if (s.tu[t] > uF - s.tw - 1) mF = m_max(mF, uF - (s.tu[t] - s.tw / 2) + 1.0);
    double pitch = (uF - mF - (uB + mB)) / (s.bays > 0 ? s.bays : 1);
    for (int i = 0; i <= s.bays; i++) {
        double u = uB + mB + pitch * i;
        if (u < u0 + 0.3 || u > u1 - 0.3) continue;
        if (s.trD > 0 && m_abs(u - s.trU) < s.trD / 2 + 0.3) continue;
        if (gothic) {
            double d = 0.95, w = 0.45, yt = y1 * 0.82;
            box(mb, u - w, u + w, side > 0 ? vwall : vwall - d, side > 0 ? vwall + d : vwall, -x.foot, yt, x.wall, x.trim);
            // its sloping weathering, and on the larger churches a pinnacle
            face(mb, P(u - w, vwall + side * d, yt), P(u + w, vwall + side * d, yt), P(u + w, vwall, yt + 1.4), P(u - w, vwall, yt + 1.4), x.trim, UP + N * side);
            if (s.clere > 0) spire(mb, u, vwall + side * d * 0.5, 0.42, 4, y1 + 0.2, y1 + 2.6, x.trim, PI / 4);
        } else box(mb, u - 0.4, u + 0.4, side > 0 ? vwall : vwall - 0.2, side > 0 ? vwall + 0.2 : vwall, -x.foot, y1 - 0.6, scale(x.wall, 1.04), x.wall);
    }
    // the cornice, and a plinth
    box(mb, u0, u1, side > 0 ? vwall : vwall - 0.45, side > 0 ? vwall + 0.45 : vwall, y1 - 0.6, y1, x.trim, x.trim);
    box(mb, u0, u1, side > 0 ? vwall : vwall - 0.15, side > 0 ? vwall + 0.15 : vwall, -x.foot, 1.0, scale(x.trim, 0.9), x.trim);
}
// a gabled roof along the axis over v -hw..hw from y (the eaves) up by rise, from u0 to u1
void roof_u(Ctx& x, double u0, double u1, double hw, double y, double rise, double over = 0.5) {
    MeshBuilder& mb = *x.mb; double e = over;
    face(mb, P(u0 - e, -hw - e, y - e * rise / hw), P(u1 + e, -hw - e, y - e * rise / hw), P(u1 + e, 0, y + rise), P(u0 - e, 0, y + rise), x.roof, UP - N * (rise / hw));
    face(mb, P(u0 - e, hw + e, y - e * rise / hw), P(u1 + e, hw + e, y - e * rise / hw), P(u1 + e, 0, y + rise), P(u0 - e, 0, y + rise), scale(x.roof, 0.92), UP + N * (rise / hw));
}
// the same across the axis (a transept's): over u c-hd..c+hd, from v0 to v1
void roof_v(Ctx& x, double c, double hd, double v0, double v1, double y, double rise, double over = 0.5) {
    MeshBuilder& mb = *x.mb; double e = over;
    face(mb, P(c - hd - e, v0 - e, y - e * rise / hd), P(c - hd - e, v1 + e, y - e * rise / hd), P(c, v1 + e, y + rise), P(c, v0 - e, y + rise), x.roof, UP - A * (rise / hd));
    face(mb, P(c + hd + e, v0 - e, y - e * rise / hd), P(c + hd + e, v1 + e, y - e * rise / hd), P(c, v1 + e, y + rise), P(c, v0 - e, y + rise), scale(x.roof, 0.92), UP + A * (rise / hd));
}
// a clock face on a tower's side: a white dial (lit after dark), its rim and its hands at ten past ten
void clock_face(MeshBuilder& mb, V3 at, V3 h, V3 n, double r) {
    const int K = 16; V3 o = at + n * 0.12;
    for (int k = 0; k < K; k++) {
        double a0 = 2 * PI * k / K, a1 = 2 * PI * (k + 1) / K;
        tri(mb, o, o + h * (r * m_cos(a0)) + UP * (r * m_sin(a0)), o + h * (r * m_cos(a1)) + UP * (r * m_sin(a1)), CLOCK, n);
        V3 p0 = o + n * 0.02 + h * (r * m_cos(a0)) + UP * (r * m_sin(a0)), p1 = o + n * 0.02 + h * (r * m_cos(a1)) + UP * (r * m_sin(a1));
        face(mb, p0, p1, p1 + (p1 - o - n * 0.02) * 0.12, p0 + (p0 - o - n * 0.02) * 0.12, DARK, n);
    }
    V3 c = o + n * 0.04; double hl[2] = {0.55, 0.8}, ang[2] = {PI / 2 - 2 * PI * (10 + 10 / 60.0) / 12, PI / 2 - 2 * PI * 10 / 60.0};
    for (int k = 0; k < 2; k++) {
        V3 dir = h * m_cos(ang[k]) + UP * m_sin(ang[k]), side = h * -m_sin(ang[k]) + UP * m_cos(ang[k]);
        face(mb, c - side * 0.06, c + side * 0.06, c + side * 0.06 + dir * (r * hl[k]), c - side * 0.06 + dir * (r * hl[k]), DARK, n);
    }
}
// a louvred belfry opening on a tower's face: an arched dark opening with slats, framed in stone
void louvre(MeshBuilder& mb, const Wall& wl, double x, double w, double ys, double yk, bool round, Col stone) {
    Op e = {x, w, ys, yk, round ? OP_ROUND : OP_POINTED, 1, 0};
    double px[AK + 2], py[AK + 2]; int np = arch(e, px, py);
    face(mb, wl.W(x - w / 2, ys, -0.04), wl.W(x + w / 2, ys, -0.04), wl.W(x + w / 2, yk, -0.04), wl.W(x - w / 2, yk, -0.04), LOUVRE, wl.n);
    for (int i = 0; i + 1 < np; i++) tri(mb, wl.W(x, yk, -0.04), wl.W(px[i], py[i], -0.04), wl.W(px[i + 1], py[i + 1], -0.04), LOUVRE, wl.n);
    if (LOD >= 1) {
        for (double y = ys + 0.5; y < yk; y += 0.55) face(mb, wl.W(x - w / 2, y, -0.07), wl.W(x + w / 2, y, -0.07), wl.W(x + w / 2, y + 0.09, -0.07), wl.W(x - w / 2, y + 0.09, -0.07), scale(LOUVRE, 1.6), wl.n);
        archivolt(mb, wl, e, 0.25, 0.08, stone);
    }
}
// a tower at (u, v): its square shaft with string courses, a door at its foot on the front, its belfry, clocks, an octagon, its top
void tower(Ctx& x, double u, double v, int idx) {
    const SkyChurchModel& s = *x.s; MeshBuilder& mb = *x.mb;
    const double w = s.tw, hw = w / 2, y0 = -x.foot, tH = s.tH; const bool round = s.style != CH_GOTHIC;
    const bool clockOnOct = s.topKind == CH_ONION;
    // the shaft
    struct Side { V3 n, h; double ou, ov; } sides[4] = {{A, N, u + hw, v - hw}, {A * -1.0, N * -1.0, u - hw, v + hw}, {N, A * -1.0, u + hw, v + hw}, {N * -1.0, A, u - hw, v - hw}};
    for (int k = 0; k < 4; k++) {
        Wall wl = {P(sides[k].ou, sides[k].ov, 0), sides[k].h, sides[k].n};
        face(mb, wl.W(0, y0), wl.W(w, y0), wl.W(w, tH), wl.W(0, tH), scale(x.wall, k < 2 ? 1.0 : 0.95), wl.n);
        if (LOD == 0) continue;
        bool front = k == 0 && u + hw > s.L / 2 - 0.6;
        if (front) {
            Op d = {hw, m_min(3.0, w * 0.42), 0, m_min(3.0, w * 0.42) * 1.3 + 0.2, round ? OP_DOOR_ROUND : OP_DOOR_POINTED, 1, 0};
            face(mb, wl.W(d.x - d.w / 2 - 0.6, 0, -0.02), wl.W(d.x + d.w / 2 + 0.6, 0, -0.02), wl.W(d.x + d.w / 2 + 0.6, top_of(d) + 0.6, -0.02), wl.W(d.x - d.w / 2 - 0.6, top_of(d) + 0.6, -0.02), scale(x.trim, 0.95), wl.n);
            door(mb, wl, d, -0.03, x.trim); archivolt(mb, wl, d, 0.45, 0.12, x.trim);
        }
        // windows up the shaft: tall slits, or a window over the door
        double ybel = s.bel > 0 ? tH - s.bel : tH;
        if (front && ybel - 3 > 9) { double ww = m_min(2.4, w * 0.36); Op e = {hw, ww, 8.5, round ? m_min(ybel - 3, 8.5 + ww * 3) - ww / 2 : m_min(ybel - 3, 8.5 + ww * 3) - ww * 0.87, round ? OP_ROUND : OP_POINTED, 2, idx * 7 + k};
            if (e.yk > e.ys + 1) { glazing(mb, wl, e, -0.03, false, x.pal, x.trim); archivolt(mb, wl, e, 0.3, 0.06, x.trim); } }
        else if (ybel > 14) for (int j = 0; j < 2; j++) louvre(mb, wl, w * (0.32 + 0.36 * j), 0.45, ybel * 0.35, ybel * 0.62, round, x.trim);
        // the belfry: openings in the shaft's top
        if (s.bel > 0) {
            int nop = w > 7 ? 2 : 1;
            for (int j = 0; j < nop; j++) louvre(mb, wl, w * (nop == 1 ? 0.5 : 0.3 + 0.4 * j), m_min(w * 0.3, 1.6), ybel + 0.8, tH - 1.2 - (round ? w * 0.15 : w * 0.26), round, x.trim);
        }
        if (s.clock && !clockOnOct) clock_face(mb, wl.W(hw, ybel - w * 0.2 - 0.6), wl.h, wl.n, w * 0.18);
    }
    // corner pilasters or buttresses, and the cornice
    if (LOD >= 1) {
        for (int k = 0; k < 4; k++) {        // a strip at each corner, standing out p from both faces
            double su = k & 1 ? 1 : -1, sv = k & 2 ? 1 : -1, b = s.style == CH_GOTHIC ? 0.9 : 0.6, p = s.style == CH_GOTHIC ? 0.35 : 0.18;
            double cu = u + su * hw, cv = v + sv * hw;
            box(mb, su > 0 ? cu - b : cu - p, su > 0 ? cu + p : cu + b, sv > 0 ? cv - b : cv - p, sv > 0 ? cv + p : cv + b, y0, tH - 0.5, scale(x.wall, 1.05), x.wall);
        }
        double ybel = s.bel > 0 ? tH - s.bel : tH;
        for (double y = 6; y < ybel - 1; y += 9.5) box(mb, u - hw - 0.12, u + hw + 0.12, v - hw - 0.12, v + hw + 0.12, y, y + 0.35, x.trim, x.trim);
    }
    box(mb, u - hw - 0.35, u + hw + 0.35, v - hw - 0.35, v + hw + 0.35, tH - 0.6, tH + 0.2, x.trim, x.trim);
    if (LOD == 2 && x.in) for (int k = 0; k < 4; k++) {      // its faces inside the church, as the inside's walls
        // Only the stretch of each face within the body's walls, and only up to the roof less its depth: the roof falls away
        // from the ridge either side, and a face carried higher stood out above the slope beside the tower (lit as a room
        // after dark). The main roof from the walls' top at rhw out to the ridge; a basilica's aisles under their lean-tos.
        const V3 o = P(sides[k].ou, sides[k].ov, 0), hh = sides[k].h;
        const double u0 = dot(o - C, A), v0 = dot(o - C, N), du = dot(hh, A), dv = dot(hh, N);       // the foot from (u0, v0), (du, dv) a metre
        const bool bas = s.clere > 0; const double bhw = s.W / 2, byTop = bas ? s.eave + s.clere : s.eave, brhw = bas ? s.naveW / 2 : bhw;
        const double bAisle = bas ? (bhw - s.naveW / 2) * 0.45 : 0, ytop = m_min((bas ? s.eave : s.eave + s.rise) + 1.0, tH);
        double sa = 0, sb = w;
        auto clip = [&](double p0, double dp, double lim) {
            if (m_abs(dp) < 1e-9) { if (m_abs(p0) > lim) sb = -1; return; }
            double t0 = (-lim - p0) / dp, t1 = (lim - p0) / dp; if (t0 > t1) { const double q = t0; t0 = t1; t1 = q; }
            sa = m_max(sa, t0); sb = m_min(sb, t1);
        };
        clip(u0, du, s.L / 2 - x.T - 0.05); clip(v0, dv, bhw - x.T - 0.05);
        if (sb - sa < 0.3) continue;
        auto top = [&](double sv) {
            const double vv = m_abs(v0 + dv * sv);
            const double yr = vv <= brhw ? byTop + s.rise * (1 - vv / brhw) : s.eave + bAisle * (bhw - vv) / m_max(bhw - brhw, 0.1);
            return m_max(0.6, m_min(ytop, yr - 0.35));
        };
        double br[6]; int nb = 0; br[nb++] = sa;
        auto at = [&](double vt) { if (m_abs(dv) < 1e-9) return; const double sv = (vt - v0) / dv; if (sv > sa + 0.01 && sv < sb - 0.01) br[nb++] = sv; };
        at(0); at(brhw); at(-brhw); br[nb++] = sb;
        for (int i = 1; i < nb; i++) for (int j = i; j > 0 && br[j] < br[j - 1]; j--) { const double q = br[j]; br[j] = br[j - 1]; br[j - 1] = q; }
        Wall wl = {o + sides[k].n * 0.04, hh, sides[k].n};
        for (int i = 0; i + 1 < nb; i++) face(*x.in, wl.W(br[i], 0.05), wl.W(br[i + 1], 0.05), wl.W(br[i + 1], top(br[i + 1])), wl.W(br[i], top(br[i])), x.inWall, wl.n);
    }
    double yT = tH + 0.2, r = hw;
    // the octagon: a belfry of eight faces, openings on each, clocks on four
    if (s.oct > 0) {
        double ro = hw * 0.98 / m_cos(PI / 8), rot = PI / 8;
        prism(mb, u, v, ro, 8, yT, yT + s.oct, x.wall, rot, false);
        if (LOD >= 1) for (int k = 0; k < 8; k++) {
            V3 a = ring(u, v, ro, 8, k, 0, rot), b = ring(u, v, ro, 8, k + 1, 0, rot); V3 out = normalize(cross(b - a, UP)); if (dot(out, (a + b) * 0.5 - P(u, v, 0)) < 0) out = out * -1.0;
            Wall wl = {a, normalize(b - a), out}; double fw = length(b - a);
            bool clockHere = s.clock && clockOnOct && (k % 2 == 0);
            if (clockHere) {
                louvre(mb, wl, fw / 2, fw * 0.42, yT + 0.6, yT + s.oct * 0.45, round, x.trim);
                clock_face(mb, wl.W(fw / 2, yT + s.oct * 0.74), wl.h, wl.n, fw * 0.36);
            } else louvre(mb, wl, fw / 2, fw * 0.46, yT + 0.8, yT + s.oct - 1.0 - fw * 0.3, round, x.trim);
            if (s.style != CH_CLASSICAL && s.topKind == CH_SPIRE) {        // a gablet over each face
                V3 g0 = wl.W(0, yT + s.oct, -0.05), g1 = wl.W(fw, yT + s.oct, -0.05), g2 = wl.W(fw / 2, yT + s.oct + fw * 0.8, -0.05);
                tri(mb, g0, g1, g2, x.wall, wl.n);
            }
        }
        prism(mb, u, v, ro + 0.3, 8, yT + s.oct - 0.5, yT + s.oct + 0.1, x.trim, rot);
        yT += s.oct + 0.1; r = ro;
    }
    const double H = s.topH;
    switch (s.topKind) {
    case CH_SPIRE: {
        if (s.oct <= 0 && LOD >= 1) for (int k = 0; k < 4; k++)          // pinnacles at the shaft's corners
            spire(mb, u + (k & 1 ? hw - 0.4 : -hw + 0.4), v + (k & 2 ? hw - 0.4 : -hw + 0.4), 0.42, 4, yT, yT + 3.2, x.trim, PI / 4);
        double rs = s.oct > 0 ? r * 0.95 : hw * 0.92;
        spire(mb, u, v, rs, 8, yT, yT + H - 1.8, x.top, PI / 8);
        if (LOD >= 1) for (int k = 0; k < 4; k++) {          // lucarnes on the spire's foot
            double a = PI / 2 * k; V3 o = P(u + rs * 0.62 * m_cos(a), v + rs * 0.62 * m_sin(a), yT + H * 0.12); V3 out = A * m_cos(a) + N * m_sin(a), along = A * -m_sin(a) + N * m_cos(a);
            face(mb, o - along * 0.5, o + along * 0.5, o + along * 0.5 + UP * 1.4, o - along * 0.5 + UP * 1.4, x.wall, out);
            tri(mb, o - along * 0.6 + UP * 1.4, o + along * 0.6 + UP * 1.4, o + UP * 2.3, x.top, out + UP * 0.3);
        }
        cross_at(mb, u, v, yT + H - 1.9, 1.9);
        break;
    }
    case CH_ONION: {
        // a short drum, the bulb, a lantern, a little dome, a spike and the cross: the bulb about half the top's height
        double hb = H * 0.52, y = yT;
        const double rr[] = {r * 0.86, r * 0.88, r * 1.02, r * 1.06, r * 0.98, r * 0.70, r * 0.36, r * 0.20, r * 0.20};
        const double yy[] = {y, y + hb * 0.06, y + hb * 0.22, y + hb * 0.36, y + hb * 0.52, y + hb * 0.72, y + hb * 0.88, y + hb * 0.97, y + hb};
        lathe(mb, u, v, rr, yy, 9, LOD == 0 ? 8 : 16, x.top);
        y += hb; double rl = r * 0.3, hl = H * 0.18;
        prism(mb, u, v, rl, 8, y, y + hl, x.wall, PI / 8, false);
        if (LOD >= 1) for (int k = 0; k < 8; k += 2) {
            V3 a = ring(u, v, rl + 0.02, 8, k, 0, PI / 8), b = ring(u, v, rl + 0.02, 8, k + 1, 0, PI / 8); V3 out = (a + b) * 0.5 - P(u, v, 0); out.y = 0; out = normalize(out);
            face(mb, a + UP * (y + hl * 0.2), b + UP * (y + hl * 0.2), b + UP * (y + hl * 0.8), a + UP * (y + hl * 0.8), LOUVRE, out);
        }
        y += hl;
        const double r2[] = {rl * 1.15, rl * 1.1, rl * 0.7, 0.05}, y2[] = {y, y + H * 0.04, y + H * 0.1, y + H * 0.15};
        lathe(mb, u, v, r2, y2, 4, 8, x.top);
        cross_at(mb, u, v, y + H * 0.15, H * 0.15);
        break;
    }
    case CH_CAP: {        // an attic with small openings, a low pyramid and a finial
        double ha = H * 0.42, wa = w * 0.9;
        box(mb, u - wa / 2, u + wa / 2, v - wa / 2, v + wa / 2, yT, yT + ha, x.wall, x.wall);
        if (LOD >= 1) for (int k = 0; k < 4; k++) {
            Wall wl = {P(sides[k].ou + (sides[k].ou > u ? -(w - wa) / 2 : (w - wa) / 2), sides[k].ov + (sides[k].ov > v ? -(w - wa) / 2 : (w - wa) / 2), 0), sides[k].h, sides[k].n};
            for (int j = 0; j < 3; j++) louvre(mb, wl, wa * (0.2 + 0.3 * j), 0.6, yT + ha * 0.25, yT + ha * 0.62, true, x.trim);
        }
        box(mb, u - wa / 2 - 0.3, u + wa / 2 + 0.3, v - wa / 2 - 0.3, v + wa / 2 + 0.3, yT + ha - 0.4, yT + ha, x.trim, x.trim);
        spire(mb, u, v, wa * 0.62, 4, yT + ha, yT + H - 1.2, x.top, PI / 4);
        cross_at(mb, u, v, yT + H - 1.3, 1.3);
        break;
    }
    case CH_CROWN: {      // an openwork parapet with pinnacles at the corners and between, and a low roof behind it
        double hp = 1.6;
        if (LOD >= 1) for (int k = 0; k < 4; k++) {
            Wall wl = {P(sides[k].ou, sides[k].ov, 0), sides[k].h, sides[k].n};
            for (int j = 0; j < 5; j++) {
                double a = w * j / 5 + 0.15, b = w * (j + 1) / 5 - 0.15;
                face(mb, wl.W(a, yT, -0.1), wl.W(b, yT, -0.1), wl.W(b, yT + hp, -0.1), wl.W(a, yT + hp, -0.1), x.trim, wl.n);
            }
        }
        box(mb, u - hw - 0.1, u + hw + 0.1, v - hw - 0.1, v + hw + 0.1, yT + hp, yT + hp + 0.3, x.trim, x.trim);
        spire(mb, u, v, hw * 0.9, 4, yT, yT + 2.2, x.roof, PI / 4);
        for (int k = 0; k < 4; k++) {
            double pu = u + (k & 1 ? hw - 0.1 : -hw + 0.1), pv = v + (k & 2 ? hw - 0.1 : -hw + 0.1);
            box(mb, pu - 0.45, pu + 0.45, pv - 0.45, pv + 0.45, yT, yT + hp + 0.9, x.wall, x.wall);
            spire(mb, pu, pv, 0.62, 4, yT + hp + 0.9, yT + H + 1.4, x.trim, PI / 4);
            if (LOD >= 1) {      // smaller pinnacles between, at the middle of each side
                double mu = u + (k == 0 ? hw - 0.1 : k == 1 ? -hw + 0.1 : 0), mv = v + (k == 2 ? hw - 0.1 : k == 3 ? -hw + 0.1 : 0);
                spire(mb, mu, mv, 0.36, 4, yT + hp, yT + H * 0.75, x.trim, PI / 4);
            }
        }
        break;
    }
    case CH_TILE: {       // a low pyramid of tiles on wide eaves, a small cross
        spire(mb, u, v, hw * 1.55, 4, yT, yT + H - 1.0, x.top, PI / 4);
        cross_at(mb, u, v, yT + H - 1.1, 1.1);
        break;
    }
    case CH_CUPOLA: {     // a balustrade, a small dome and a lantern with its cross
        if (LOD >= 1) for (int k = 0; k < 4; k++) {
            Wall wl = {P(sides[k].ou, sides[k].ov, 0), sides[k].h, sides[k].n};
            face(mb, wl.W(0, yT, -0.2), wl.W(w, yT, -0.2), wl.W(w, yT + 1.1, -0.2), wl.W(0, yT + 1.1, -0.2), x.trim, wl.n);
        }
        double rd = hw * 0.72, hd = H * 0.5;
        prism(mb, u, v, rd * 1.05, 8, yT, yT + 1.2, x.wall, PI / 8, false);
        const double rr[] = {rd, rd * 0.92, rd * 0.7, rd * 0.38, 0.05}, yy[] = {yT + 1.2, yT + 1.2 + hd * 0.35, yT + 1.2 + hd * 0.7, yT + 1.2 + hd * 0.92, yT + 1.2 + hd};
        lathe(mb, u, v, rr, yy, 5, LOD == 0 ? 8 : 12, x.top);
        cross_at(mb, u, v, yT + 1.2 + hd, H - 1.2 - hd);
        break;
    }
    default: spire(mb, u, v, hw * 1.1, 4, yT, yT + H, x.top, PI / 4); break;
    }
}
// the dome on its drum over the crossing at u: windows and paired pilasters round the drum, ribs on the dome, a lantern
void dome(Ctx& x, double u, double y0) {
    const SkyChurchModel& s = *x.s; MeshBuilder& mb = *x.mb;
    const double R = s.domeR, yd = y0 + s.drumH; const int SEG = 16;
    prism(mb, u, 0, R, SEG, y0, yd, x.wall, 0, false);
    if (LOD >= 1) for (int k = 0; k < SEG; k++) {
        V3 a = ring(u, 0, R, SEG, k, 0), b = ring(u, 0, R, SEG, k + 1, 0); V3 out = (a + b) * 0.5 - P(u, 0, 0); out.y = 0; out = normalize(out);
        Wall wl = {a, normalize(b - a), out}; double fw = length(b - a);
        if (k % 2 == 0) {
            Op e = {fw / 2, fw * 0.5, y0 + s.drumH * 0.25, y0 + s.drumH * 0.72 - fw * 0.25, OP_ROUND, 1, 300 + k};
            glazing(mb, wl, e, -0.02, false, x.pal, x.trim); archivolt(mb, wl, e, 0.35, 0.08, x.trim);
        } else for (int j = 0; j < 2; j++) {
            double xc = fw * (0.3 + 0.4 * j);
            V3 p0 = wl.W(xc - 0.3, y0 + 0.5, -0.55), p1 = wl.W(xc + 0.3, y0 + 0.5, -0.55);
            face(mb, p0, p1, p1 + UP * (s.drumH - 2.2), p0 + UP * (s.drumH - 2.2), scale(x.trim, 1.02), out);
        }
    }
    prism(mb, u, 0, R + 0.7, SEG, yd - 1.4, yd, x.trim, 0, false);
    prism(mb, u, 0, R * 0.97, SEG, yd, yd + 1.2, x.wall, 0, false);
    // the dome: a little raised over a hemisphere
    const int NP = 8; double rr[NP + 1], yy[NP + 1];
    for (int i = 0; i <= NP; i++) { double t = PI / 2 * i / NP; rr[i] = R * 0.95 * m_cos(t) + (i == NP ? 0.0 : 0.0); yy[i] = yd + 1.2 + s.domeH * m_sin(t); }
    rr[NP] = R * 0.15;
    lathe(mb, u, 0, rr, yy, NP + 1, LOD == 0 ? 12 : 24, x.top);
    if (LOD >= 1) for (int k = 0; k < 16; k++) {      // ribs
        double a = 2 * PI * (k + 0.5) / 16;
        for (int i = 0; i < NP; i++) {
            V3 d0 = A * m_cos(a) + N * m_sin(a), sd = A * -m_sin(a) + N * m_cos(a);
            V3 p0 = P(u, 0, yy[i]) + d0 * (rr[i] + 0.12), p1 = P(u, 0, yy[i + 1]) + d0 * (rr[i + 1] + 0.12);
            face(mb, p0 - sd * 0.28, p0 + sd * 0.28, p1 + sd * 0.28, p1 - sd * 0.28, scale(x.top, 1.12), d0 + UP * 0.3);
        }
    }
    // the lantern
    double yl = yy[NP], rl = R * 0.17, hl = s.lantH * 0.45;
    prism(mb, u, 0, rl, 8, yl, yl + hl, x.wall, PI / 8, false);
    if (LOD >= 1) for (int k = 0; k < 8; k++) {
        V3 a = ring(u, 0, rl + 0.02, 8, k, 0, PI / 8), b = ring(u, 0, rl + 0.02, 8, k + 1, 0, PI / 8); V3 out = (a + b) * 0.5 - P(u, 0, 0); out.y = 0; out = normalize(out);
        Wall wl = {a, normalize(b - a), out}; louvre(mb, wl, length(b - a) / 2, length(b - a) * 0.5, yl + hl * 0.2, yl + hl * 0.62, true, x.trim);
    }
    const double r2[] = {rl * 1.2, rl * 1.1, rl * 0.7, 0.05}, y2[] = {yl + hl, yl + hl + 0.6, yl + hl + s.lantH * 0.18, yl + hl + s.lantH * 0.26};
    lathe(mb, u, 0, r2, y2, 4, 8, x.top);
    cross_at(mb, u, 0, yl + hl + s.lantH * 0.26, s.lantH - hl - s.lantH * 0.26);
}
// a portico before the front: steps, columns, the entablature and the pediment
void portico(Ctx& x) {
    const SkyChurchModel& s = *x.s; MeshBuilder& mb = *x.mb;
    const int n = s.portico; const double uF = s.L / 2, d = s.porD, cr = m_max(0.55, s.colH / 18);
    double gapW = s.ntw == 2 && s.tu[0] > uF - s.tw - 1 ? m_abs(s.tv[0]) * 2 - s.tw - 1.0 : s.W - 2.0;
    double sp = m_min(4.6, gapW / (n - 1 + 1.2)), half = sp * (n - 1) / 2 + cr + 0.6;
    double ys = 1.2, yc = ys + s.colH, ye = yc + 2.2, rise = (half + 0.4) * 0.26;
    for (int i = 0; i < 3; i++) box(mb, uF, uF + d + 1.8 - i * 0.6, -half - 0.6 + i * 0.3, half + 0.6 - i * 0.3, -x.foot, 0.4 * (i + 1), scale(x.trim, 0.95), x.trim);
    for (int i = 0; i < n; i++) {
        double v = -sp * (n - 1) / 2 + sp * i, u = uF + d - cr - 0.3;
        box(mb, u - cr * 1.2, u + cr * 1.2, v - cr * 1.2, v + cr * 1.2, ys, ys + 0.6, x.trim, x.trim);
        double rr[] = {cr, cr * 0.88}, yy[] = {ys + 0.6, yc - 1.0};
        lathe(mb, u, v, rr, yy, 2, LOD == 0 ? 6 : 12, x.trim);
        box(mb, u - cr * 1.25, u + cr * 1.25, v - cr * 1.25, v + cr * 1.25, yc - 1.0, yc, scale(x.trim, 1.05), x.trim);
        if (LOD >= 1) {      // pilasters answering them on the wall behind
            box(mb, uF, uF + 0.35, v - cr, v + cr, ys, yc, scale(x.wall, 1.05), x.wall);
        }
    }
    box(mb, uF, uF + d, -half, half, yc, ye, x.trim, x.trim);
    // the pediment: its tympanum front and back, and its roof
    tri(mb, P(uF + d, -half, ye), P(uF + d, half, ye), P(uF + d, 0, ye + rise), x.trim, A);
    tri(mb, P(uF, -half, ye), P(uF, half, ye), P(uF, 0, ye + rise), x.trim, A * -1.0);
    face(mb, P(uF - 0.2, -half - 0.4, ye - 0.1), P(uF + d + 0.4, -half - 0.4, ye - 0.1), P(uF + d + 0.4, 0, ye + rise + 0.2), P(uF - 0.2, 0, ye + rise + 0.2), x.roof, UP - N);
    face(mb, P(uF - 0.2, half + 0.4, ye - 0.1), P(uF + d + 0.4, half + 0.4, ye - 0.1), P(uF + d + 0.4, 0, ye + rise + 0.2), P(uF - 0.2, 0, ye + rise + 0.2), scale(x.roof, 0.92), UP + N);
    face(mb, P(uF, -half, yc), P(uF + d, -half, yc), P(uF + d, half, yc), P(uF, half, yc), scale(x.trim, 0.8), UP * -1.0);       // its ceiling
    if (LOD >= 1) cross_at(mb, uF + d - 0.3, 0, ye + rise, 2.2);
}

// ---- the inside ----
void pew(MeshBuilder& in, double u, double v0, double v1) {
    // seat and back, facing the altar (towards -A)
    face(in, P(u, v0, 0.45), P(u, v1, 0.45), P(u - 0.45, v1, 0.45), P(u - 0.45, v0, 0.45), OAK, UP);
    face(in, P(u - 0.45, v0, 0.05), P(u - 0.45, v1, 0.05), P(u - 0.45, v1, 0.45), P(u - 0.45, v0, 0.45), scale(OAK, 0.85), A * -1.0);
    face(in, P(u, v0, 0.05), P(u, v1, 0.05), P(u + 0.06, v1, 0.95), P(u + 0.06, v0, 0.95), scale(OAK, 0.9), A * -1.0);
    face(in, P(u, v0, 0.05), P(u, v1, 0.05), P(u + 0.06, v1, 0.95), P(u + 0.06, v0, 0.95), scale(OAK, 0.8), A);
}
// a hanging lamp: a ring of lights on a rod from the vault
void lamp(MeshBuilder& in, double u, double v, double y, double ytop, double r) {
    face(in, P(u - 0.03, v, y), P(u + 0.03, v, y), P(u + 0.03, v, ytop), P(u - 0.03, v, ytop), IRON, N);
    prism(in, u, v, r, 8, y - 0.12, y, IRON, 0, false);
    for (int k = 0; k < 8; k++) { V3 p = ring(u, v, r, 8, k, y + 0.02);
        face(in, p - A * 0.09, p + A * 0.09, p + A * 0.09 + UP * 0.22, p - A * 0.09 + UP * 0.22, BULB, N);
        face(in, p - N * 0.09, p + N * 0.09, p + N * 0.09 + UP * 0.22, p - N * 0.09 + UP * 0.22, BULB, A); }
    face(in, P(u - 0.14, v - 0.14, y - 0.3), P(u + 0.14, v - 0.14, y - 0.3), P(u + 0.14, v + 0.14, y - 0.3), P(u - 0.14, v + 0.14, y - 0.3), BULB, UP * -1.0);
}
// a vault along the axis over v -cw..cw, springing at ys, from u0 to u1: round or pointed, with transverse ribs at the bays
void vault(MeshBuilder& in, double u0, double u1, double cw, double ys, double rise, bool pointed, Col ceil, Col rib, double pitch) {
    const int K = 10; double vv[K + 1], yv[K + 1];
    for (int i = 0; i <= K; i++) {
        double t = (double)i / K;            // 0 at -cw .. 1 at +cw
        if (pointed) { double s = t < 0.5 ? t * 2 : (1 - t) * 2; double a = s * PI / 3; vv[i] = (t < 0.5 ? -1 : 1) * (cw - 2 * cw * (1 - m_cos(a))); yv[i] = ys + rise * m_sin(a) / m_sin(PI / 3); }
        else { double a = PI * (1 - t); vv[i] = cw * m_cos(a); yv[i] = ys + rise * m_sin(a); }
    }
    for (int i = 0; i < K; i++) face(in, P(u0, vv[i], yv[i]), P(u0, vv[i + 1], yv[i + 1]), P(u1, vv[i + 1], yv[i + 1]), P(u1, vv[i], yv[i]), scale(ceil, 0.9 + 0.1 * m_abs(m_sin(PI * i / K))), UP * -1.0 - N * (vv[i] + vv[i + 1]) * 0.05);
    if (pitch > 0) for (double u = u0 + pitch; u < u1 - 0.5; u += pitch)
        for (int i = 0; i < K; i++) face(in, P(u - 0.18, vv[i], yv[i] - 0.08), P(u - 0.18, vv[i + 1], yv[i + 1] - 0.08), P(u + 0.18, vv[i + 1], yv[i + 1] - 0.08), P(u + 0.18, vv[i], yv[i] - 0.08), rib, UP * -1.0);
}
// the vault's height over the springing ys at v from the axis (the same curve vault() draws)
double vault_y(double v, double cw, double ys, double rv, bool pointed) {
    double a = m_abs(v); if (a >= cw) return ys;
    if (pointed) { double c = (cw + a) / (2 * cw); return ys + rv * m_sqrt(m_max(0.0, 1 - c * c)) / 0.8660254; }
    return ys + rv * m_sqrt(m_max(0.0, 1 - (a / cw) * (a / cw)));
}
// An end wall's inside: bands up to the aisles' ceilings and to the vault's springing, a column up round any opening that
// rises higher (a rose window), and over the nave the lunette from the springing up to the vault, all under the roof
void end_inside(Ctx& x, const Wall& wo, double len, const Op* ops, int n, double ya, double ysp, double cw, double rv, bool pointed, bool basil, double nw) {
    MeshBuilder& in = *x.in; const Wall wi = {wo.o - wo.n * x.T, wo.h, wo.n * -1.0};
    double c = len / 2, xa = c, xb = c, yHigh = ysp;
    for (int i = 0; i < n; i++) if (top_of(ops[i]) > ysp - 0.05) { xa = m_min(xa, ops[i].x - ops[i].w / 2 - 0.4); xb = m_max(xb, ops[i].x + ops[i].w / 2 + 0.4); yHigh = m_max(yHigh, top_of(ops[i]) + 0.35); }
    const double n0 = basil ? c - nw : 0, n1 = basil ? c + nw : len;
    struct Band { double x0, x1, top; } b[6]; int nb = 0;
    if (basil) b[nb++] = {0, n0, ya};
    if (xb > xa) { b[nb++] = {n0, xa, ysp}; b[nb++] = {xa, xb, yHigh}; b[nb++] = {xb, n1, ysp}; } else b[nb++] = {n0, n1, ysp};
    if (basil) b[nb++] = {n1, len, ya};
    for (int k = 0; k < nb; k++) {
        if (b[k].x1 - b[k].x0 < 0.01) continue;
        Op sel[12]; int ns = 0;
        for (int i = 0; i < n && ns < 12; i++) if (ops[i].x >= b[k].x0 && ops[i].x <= b[k].x1 && top_of(ops[i]) <= b[k].top + 0.01) sel[ns++] = ops[i];
        holed(in, wi, b[k].x0, b[k].x1, 0.05, b[k].top, sel, ns, x.inWall);
        for (int i = 0; i < ns; i++) {
            const Op& e = sel[i]; bool isDoor = (e.kind == OP_DOOR_ROUND || e.kind == OP_DOOR_POINTED) && e.lights >= 0;
            reveal(in, wo, e, e.lights < 0 ? 0 : isDoor ? 0.55 : GLASS_D, x.T, scale(x.inWall, 0.9));
            if (isDoor) door(in, wi, e, 0, x.inWall);
        }
    }
    const int K = 24; double xs[K + 3]; int nx = 0;
    for (int i = 0; i <= K; i++) xs[nx++] = c - cw + 2 * cw * i / K;
    if (xb > xa) { if (xa > c - cw && xa < c + cw) xs[nx++] = xa; if (xb > c - cw && xb < c + cw) xs[nx++] = xb; }
    for (int i = 0; i < nx; i++) for (int j = i + 1; j < nx; j++) if (xs[j] < xs[i]) { double t = xs[i]; xs[i] = xs[j]; xs[j] = t; }
    for (int j = 0; j + 1 < nx; j++) {
        double x0 = xs[j], x1 = xs[j + 1]; if (x1 - x0 < 0.005) continue;
        double bot = (xb > xa && x0 >= xa - 0.001 && x1 <= xb + 0.001) ? yHigh : ysp;
        double t0 = vault_y(x0 - c, cw, ysp, rv, pointed), t1 = vault_y(x1 - c, cw, ysp, rv, pointed);
        if (m_max(t0, t1) <= bot + 0.01) continue;
        face(in, wi.W(x0, bot), wi.W(x1, bot), wi.W(x1, m_max(t1, bot)), wi.W(x0, m_max(t0, bot)), x.inWall, wi.n);
    }
}
// the altar: a Gothic reredos of pinnacled tiers, a Baroque retable of columns and a broken pediment, or a baldachin on columns
void altar(MeshBuilder& in, int kind, double u, double y, double wmax, double hmax) {
    box(in, u - 0.5, u + 0.5, -1.6, 1.6, y, y + 1.0, MARBLE, MARBLE);                       // the table
    for (int k = -2; k <= 2; k++) if (k) { double v = k * 0.4; face(in, P(u - 0.2, v - 0.03, y + 1.0), P(u - 0.2, v + 0.03, y + 1.0), P(u - 0.2, v + 0.03, y + 1.45), P(u - 0.2, v - 0.03, y + 1.45), BULB, A); }
    if (kind == 0) {
        double w = m_min(wmax, 6.0), h = m_min(hmax, 11.0);
        box(in, u - 1.4, u - 0.6, -w / 2, w / 2, y, y + h * 0.45, MARBLE, MARBLE);
        for (int k = -1; k <= 1; k++) {
            double v = k * w * 0.34, hh = k ? h * 0.72 : h;
            box(in, u - 1.3, u - 0.7, v - w * 0.13, v + w * 0.13, y + h * 0.45, y + hh * 0.8, MARBLE, MARBLE);
            spire(in, u - 1.0, v, w * 0.16, 4, y + hh * 0.8, y + hh, GILT, PI / 4);
            face(in, P(u - 0.68, v - w * 0.08, y + h * 0.5), P(u - 0.68, v + w * 0.08, y + h * 0.5), P(u - 0.68, v + w * 0.08, y + hh * 0.75), P(u - 0.68, v - w * 0.08, y + hh * 0.75), GILT, A);
        }
    } else if (kind == 1) {
        double w = m_min(wmax, 8.0), h = m_min(hmax, 12.0);
        box(in, u - 1.6, u - 0.6, -w / 2, w / 2, y, y + h * 0.3, MARBLE, MARBLE);
        for (int k = 0; k < 4; k++) {
            double v = -w * 0.42 + w * 0.28 * k;
            double rr[] = {0.32, 0.28}, yy[] = {y + h * 0.3, y + h * 0.75};
            lathe(in, u - 1.0, v, rr, yy, 2, 8, k == 1 || k == 2 ? GILT : MARBLE);
        }
        box(in, u - 1.5, u - 0.6, -w / 2, w / 2, y + h * 0.75, y + h * 0.85, GILT, GILT);
        face(in, P(u - 1.55, -w * 0.25, y + h * 0.3), P(u - 1.55, w * 0.25, y + h * 0.3), P(u - 1.55, w * 0.25, y + h * 0.75), P(u - 1.55, -w * 0.25, y + h * 0.75), rgb(0.55, 0.46, 0.36), A);
        tri(in, P(u - 1.0, -w * 0.4, y + h * 0.85), P(u - 1.0, -w * 0.1, y + h * 0.85), P(u - 1.0, -w * 0.1, y + h), GILT, A);
        tri(in, P(u - 1.0, w * 0.4, y + h * 0.85), P(u - 1.0, w * 0.1, y + h * 0.85), P(u - 1.0, w * 0.1, y + h), GILT, A);
    } else {
        double w = 5.0, h = m_min(hmax, 11.0);
        for (int k = 0; k < 4; k++) {
            double cu = u + (k & 1 ? 1.6 : -2.4), cv = k & 2 ? w / 2 : -w / 2;
            double rr[] = {0.3, 0.26}, yy[] = {y, y + h * 0.62};
            lathe(in, cu, cv, rr, yy, 2, 8, rgb(0.45, 0.30, 0.22));
        }
        box(in, u - 2.8, u + 2.0, -w / 2 - 0.4, w / 2 + 0.4, y + h * 0.62, y + h * 0.72, GILT, GILT);
        spire(in, u - 0.4, 0, w * 0.55, 4, y + h * 0.72, y + h, GILT, PI / 4);
        box(in, u - 2.0, u - 1.2, -w * 0.4, w * 0.4, y, y + h * 0.35, MARBLE, MARBLE);
    }
}
// The inside: floors, inner walls (their openings and linings come with the walls), vaults, columns, pews, the sanctuary and
// altar, the communion rail, lamps, an organ gallery
void interior(Ctx& x, double uB, double uF, double hw, double yi) {
    const SkyChurchModel& s = *x.s; MeshBuilder& in = *x.in;
    const double T = x.T, uBi = uB + T, uFi = uF - T, hwi = hw - T;
    const Col floor = c3(s.floor), ceil = c3(s.ceil), rib = s.altar == 0 && s.style == CH_GOTHIC ? scale(c3(s.inWall), 0.85) : GILT;
    face(in, P(uBi, -hwi, 0.05), P(uFi, -hwi, 0.05), P(uFi, hwi, 0.05), P(uBi, hwi, 0.05), floor, UP);
    face(in, P(uBi + 4.5, -0.8, 0.07), P(uFi - 1.0, -0.8, 0.07), P(uFi - 1.0, 0.8, 0.07), P(uBi + 4.5, 0.8, 0.07), RUG, UP);
    // the sanctuary: a raised floor at the far end with a step
    double us = s.apseR > 0 ? uBi + 1.5 : uBi + 6.5;
    box(in, uBi, us, -hwi, hwi, 0.05, 0.75, scale(MARBLE, 0.9), scale(floor, 1.1));
    box(in, us, us + 0.5, -hwi * 0.6, hwi * 0.6, 0.05, 0.4, scale(MARBLE, 0.9), scale(floor, 1.1));
    // the communion rail
    box(in, us + 0.9, us + 1.2, -hwi * 0.9, -0.7, 0.05, 0.85, MARBLE, MARBLE);
    box(in, us + 0.9, us + 1.2, 0.7, hwi * 0.9, 0.05, 0.85, MARBLE, MARBLE);
    // the vault, and the walls' faces above the springing at either end
    const bool pointed = s.style == CH_GOTHIC || (s.interior == CH_HALL && s.style != CH_CLASSICAL);
    double cw = s.interior == CH_BASILICA ? s.naveW / 2 - T : hwi;
    double ysp = yi, rise = m_min(cw * (pointed ? 0.95 : 0.6), s.rise * 0.85);
    if (s.interior == CH_BASILICA) {
        // the arcades: walls on either side of the nave, arched openings into the aisles below and the clerestory's windows above
        double ya = s.eave - 0.8, yclere = s.eave + s.clere;
        double runs[2][2] = {{uBi, uFi}, {0, 0}}; int nr = 1;
        if (s.trD > 0) { runs[0][1] = s.trU - s.trD / 2; runs[1][0] = s.trU + s.trD / 2; runs[1][1] = uFi; nr = 2; }
        for (int side = -1; side <= 1; side += 2)
            for (int r = 0; r < nr; r++) {
                double u0 = runs[r][0], u1 = runs[r][1]; if (u1 - u0 < 0.5) continue;
                double vw = side * (s.naveW / 2 - T);
                Wall wl = side > 0 ? Wall{P(u0, vw, 0), A, N * -1.0} : Wall{P(u0, vw, 0), A, N};
                Op ops[48]; int no = 0;
                const double uFm = uF - 3.0, uBm = uB + 2.5; double pitch = (uFm - uBm) / (s.bays > 0 ? s.bays : 1);
                for (int i = 0; i < s.bays && no < 40; i++) {
                    double u = uBm + pitch * (i + 0.5), w = pitch - 1.1;
                    if (u - w / 2 < u0 + 0.5 || u + w / 2 > u1 - 0.5) continue;
                    ops[no++] = Op{u - u0, w, 0.05, ya - (pointed ? w * 0.866 : w / 2) - 0.6, pointed ? OP_DOOR_POINTED : OP_DOOR_ROUND, 1, 0};
                    double ww = s.winW, top = yclere - 1.2, bt = s.eave + (hw - s.naveW / 2) * 0.45 + 0.8;
                    if (top - bt > ww) ops[no++] = Op{u - u0, ww, bt, top - (pointed ? ww * 0.866 : ww / 2), pointed ? OP_POINTED : OP_ROUND, 2, 500 + i};
                }
                holed(in, wl, 0, u1 - u0, 0.05, yclere - 0.4, ops, no, x.inWall);
                for (int i = 0; i < no; i++) if (ops[i].kind >= OP_DOOR_ROUND) reveal(in, wl, ops[i], -0.45, 0.45, scale(x.inWall, 0.92));
                // the aisle's ceiling
                face(in, P(u0, side * hwi, ya), P(u1, side * hwi, ya), P(u1, vw, ya), P(u0, vw, ya), scale(ceil, 0.95), UP * -1.0);
            }
        ysp = yclere - 0.4;
    }
    {   // the vault stays under the roof: the roof's slope falls from the ridge to the walls' tops over rhw
        const double yR = s.clere > 0 ? s.eave + s.clere : s.eave, rhw = s.clere > 0 ? s.naveW / 2 : hw;
        for (int it = 0; it < 60; it++) {
            bool ok = true;
            for (int i = 0; i <= 24; i++) { double v = cw * i / 24; if (vault_y(v, cw, ysp, rise, pointed) > yR + s.rise * (1 - v / rhw) - 0.35) ok = false; }
            if (ok) break;
            rise *= 0.95;
        }
    }
    const double vpitch = (uF - uB - 5.5) / (s.bays > 0 ? s.bays : 1);
    if (s.domeR > 0) {
        // under a dome the vault stops either side of the crossing, its ends closed over arches, and the crossing has a ceiling of
        // its own at the springing, painted as the dome's inside (its drum stands above, out of sight)
        const double c0 = s.domeU - cw, c1 = s.domeU + cw;
        vault(in, uBi, c0, cw, ysp, rise, pointed, ceil, rib, vpitch); vault(in, c1, uFi, cw, ysp, rise, pointed, ceil, rib, vpitch);
        for (int e = 0; e < 2; e++) {
            double u = e ? c1 : c0; const int K = 16;
            for (int i = 0; i < K; i++) {
                double v0 = -cw + 2 * cw * i / K, v1 = -cw + 2 * cw * (i + 1) / K;
                tri(in, P(u, 0, ysp), P(u, v0, vault_y(v0, cw, ysp, rise, pointed)), P(u, v1, vault_y(v1, cw, ysp, rise, pointed)), x.inWall, A * (e ? 1.0 : -1.0));
            }
        }
        // the crossing's ceiling: rings of blue and gold round a sky, and the square's corners
        const int K = 24; const Col SKYC = rgb(0.42, 0.55, 0.72), DEEP = rgb(0.22, 0.30, 0.52);
        const double rr[5] = {0, cw * 0.32, cw * 0.62, cw * 0.82, cw * 0.98};
        for (int ring_ = 0; ring_ < 4; ring_++) {
            Col cc = ring_ == 0 ? SKYC : ring_ == 1 ? DEEP : ring_ == 2 ? GILT : DEEP;
            for (int k = 0; k < K; k++) {
                double a0 = 2 * PI * k / K, a1 = 2 * PI * (k + 1) / K; Col c2 = ring_ == 1 && k % 2 ? GILT : cc;
                V3 p00 = P(s.domeU + rr[ring_] * m_cos(a0), rr[ring_] * m_sin(a0), ysp), p01 = P(s.domeU + rr[ring_] * m_cos(a1), rr[ring_] * m_sin(a1), ysp);
                V3 p10 = P(s.domeU + rr[ring_ + 1] * m_cos(a0), rr[ring_ + 1] * m_sin(a0), ysp), p11 = P(s.domeU + rr[ring_ + 1] * m_cos(a1), rr[ring_ + 1] * m_sin(a1), ysp);
                if (ring_ == 0) tri(in, p00, p10, p11, c2, UP * -1.0); else face(in, p00, p01, p11, p10, c2, UP * -1.0);
            }
        }
        for (int q = 0; q < 4; q++)          // the pendentives' corners, between the round and the square
            for (int k = q * K / 4; k < (q + 1) * K / 4; k++) {
                double a0 = 2 * PI * k / K, a1 = 2 * PI * (k + 1) / K, su = q == 0 || q == 3 ? 1 : -1, sv = q < 2 ? 1 : -1;
                tri(in, P(s.domeU + su * cw, sv * cw, ysp), P(s.domeU + rr[4] * m_cos(a0), rr[4] * m_sin(a0), ysp), P(s.domeU + rr[4] * m_cos(a1), rr[4] * m_sin(a1), ysp), scale(ceil, 0.9), UP * -1.0);
            }
    } else vault(in, uBi, uFi, cw, ysp, rise, pointed, ceil, rib, vpitch);
    // the end walls' insides
    {
        const bool basil = s.interior == CH_BASILICA; const double ya = s.eave - 0.8, nw = s.naveW / 2 - T;
        end_inside(x, x.wFront, 2 * hw, x.front, x.nFront, ya, ysp, cw, rise, pointed, basil, nw);
        end_inside(x, x.wRear, 2 * hw, x.rear, x.nRear, ya, ysp, cw, rise, pointed, basil, nw);
    }
    if (s.interior != CH_BASILICA) {
        // the walls' faces between the windows' tops and the vault (already the inner wall reaches yi = the springing)
    }
    // columns: two rows (a hall church), or four at the crossing
    if (s.interior == CH_HALL) {
        const double uFm = uF - 3.0, uBm = uB + 2.5; double pitch = (uFm - uBm) / (s.bays > 0 ? s.bays : 1);
        for (int i = 1; i < s.bays; i++) for (int side = -1; side <= 1; side += 2) {
            double u = uBm + pitch * i, v = side * s.naveW / 2, cr = s.style == CH_CLASSICAL ? 0.5 : 0.38;
            double rr[] = {cr, cr * 0.92}, yy[] = {0.6, ysp - 0.8};
            box(in, u - cr * 1.3, u + cr * 1.3, v - cr * 1.3, v + cr * 1.3, 0.05, 0.6, scale(MARBLE, 0.85), MARBLE);
            lathe(in, u, v, rr, yy, 2, 8, scale(c3(s.inWall), 1.04));
            box(in, u - cr * 1.4, u + cr * 1.4, v - cr * 1.4, v + cr * 1.4, ysp - 0.8, ysp - 0.2, GILT, GILT);
        }
    } else if (s.interior == CH_OPEN && s.trD > 0) {
        for (int k = 0; k < 4; k++) {
            double u = s.trU + (k & 1 ? 1 : -1) * (s.trD / 2 - 0.2), v = (k & 2 ? 1 : -1) * (hwi - 1.4);
            double rr[] = {0.75, 0.68}, yy[] = {0.6, ysp - 0.8};
            lathe(in, u, v, rr, yy, 2, 10, MARBLE);
            box(in, u - 1.0, u + 1.0, v - 1.0, v + 1.0, ysp - 0.8, ysp - 0.1, GILT, GILT);
        }
    }
    // pews either side of a centre aisle, from the back to the rail
    double pv = s.interior == CH_BASILICA ? s.naveW / 2 - T - 0.3 : s.interior == CH_HALL ? s.naveW / 2 - 0.6 : hwi - 1.3;
    for (double u = uFi - 5.0; u > us + 3.0; u -= 1.0) {
        if (s.trD > 0 && m_abs(u - s.trU) < s.trD / 2) continue;
        pew(in, u, -pv, -0.85); pew(in, u, 0.85, pv);
        if (s.interior != CH_OPEN && hwi - pv > 2.5) { pew(in, u, -hwi + 0.6, -pv - 1.0); pew(in, u, pv + 1.0, hwi - 0.6); }
    }
    // the high altar, and the sanctuary lamp
    double ua = s.apseR > 0 ? uB - s.apseR * 0.55 : uBi + 2.2;
    altar(in, s.altar, ua, 0.75, m_min(cw * 1.4, 8.0), (s.apseR > 0 ? s.apseH : ysp) - 1.5);
    box(in, ua + 2.6, ua + 2.75, -0.08, 0.08, 3.2, 3.35, REDLAMP, REDLAMP);
    // lamps down the nave
    double pitch = (uF - uB - 5.5) / (s.bays > 0 ? s.bays : 1);
    for (int i = 0; i < s.bays; i++) {
        double u = uB + 2.5 + pitch * (i + 0.5);
        if (u < us + 2 || u > uFi - 2) continue;
        lamp(in, u, 0, ysp * 0.55, ysp + rise * 0.9, 0.9);
        if (s.interior == CH_HALL) { lamp(in, u, -(s.naveW / 2 + (hwi - s.naveW / 2) / 2), ysp * 0.55, ysp + rise * 0.5, 0.6); lamp(in, u, s.naveW / 2 + (hwi - s.naveW / 2) / 2, ysp * 0.55, ysp + rise * 0.5, 0.6); }
    }
    // the organ gallery over the doors, its pipes against the front wall
    double ug = uFi - 4.5, yg = 5.2;
    box(in, ug, uFi, -hwi, hwi, yg, yg + 0.5, scale(OAK, 1.1), scale(OAK, 1.2));
    face(in, P(ug, -hwi, yg + 0.5), P(ug, hwi, yg + 0.5), P(ug, hwi, yg + 1.5), P(ug, -hwi, yg + 1.5), scale(OAK, 0.9), A * -1.0);
    for (int k = -7; k <= 7; k++) {
        double v = k * 0.55, h = 2.5 + 3.0 * (1 - m_abs(k) / 8.0);
        face(in, P(uFi - 0.8, v - 0.18, yg + 1.5), P(uFi - 0.8, v + 0.18, yg + 1.5), P(uFi - 0.8, v + 0.18, yg + 1.5 + h), P(uFi - 0.8, v - 0.18, yg + 1.5 + h), PIPE, A * -1.0);
    }
}

// ---- a chapel of the 1930s (CH_DECO: Madonna della Strada, 1939) ----
// Along its axis from the back: a screen wall with piers at its ends (its outer face at uB, DSCR deep with them); the apse,
// apseR deep, of NRIB arches telescoping out from the screen to the nave (the outermost one's crown at apseH, the nave's
// ridge), stone ribs with glass block between them; the nave, naveW wide and eave + clere high, with fluted pilasters, tall
// round-arched windows, a frieze of names, a parapet and a low tiled roof; the front block, frontD deep and facH high, its rose
// window deep in a round recess ringed with lettering and the Evangelists' symbols, over a portal of pink granite, a bellcote
// on top, steps before it. Round it all a podium eave high and W wide, wider behind under the apse and the screen and running
// on podBack past the screen (the last DTER of that a lower terrace with a zig-zag edge); the bell tower on the flank, tD deep.
const double DSCR = 1.9, DTER = 3.3, DSILL = 0.45, DT = 0.5, DTF = 2.0;    // the screen's depth, the terrace's; the portal's sill; the walls' thickness (the front's)
const int NRIB = 8;
const Col GBLOCK = rgb(0.22, 0.23, 0.21), GRANITE = rgb(0.62, 0.45, 0.42), BRONZE = rgb(0.34, 0.27, 0.17), PANE = rgb(0.12, 0.14, 0.16, 0.45);
struct Rib { double u0, u1, hw, ys, yc; };
// rib k of the apse (0 the outermost, against the nave): outside (its stone) or inside (its arch), from u0 to u1, half hw wide,
// springing at ys, its crown at yc
Rib deco_rib(const SkyChurchModel& s, int k, double uA1, bool inside) {
    const double d = s.apseR / NRIB, f = (double)k / (NRIB - 1), hn = s.naveW / 2;
    if (inside) { const double hw = hn - DT - 0.45 * (k + 1), yc = s.apseH - 1.4 - 0.3 * k; return Rib{uA1 - (k + 1) * d, uA1 - k * d, hw, yc - 0.45 * hw, yc}; }
    const double hw = hn - 0.5 * k, yc = s.apseH + (s.rearH - 1.2 - s.apseH) * f;
    return Rib{uA1 - (k + 1) * d, uA1 - k * d, hw, yc - 0.4 * hw, yc};
}
// a point of a rib's outline at u: 0 its foot at -hw (at y0), 1 .. K + 1 over its arch, K + 2 its foot at +hw
V3 rib_pt(const Rib& r, int i, int K, double y0, double u) {
    if (i <= 0) return P(u, -r.hw, y0);
    if (i >= K + 2) return P(u, r.hw, y0);
    const double t = PI * (1 - (double)(i - 1) / K);
    return P(u, r.hw * m_cos(t), r.ys + (r.yc - r.ys) * m_sin(t));
}
// a block on a wall's face: x0..x1 along it, y0..y1 up, standing out of it by out
void wbox(MeshBuilder& mb, const Wall& w, double x0, double x1, double y0, double y1, double out, Col col) {
    const double d = -out;
    face(mb, w.W(x0, y0, d), w.W(x1, y0, d), w.W(x1, y1, d), w.W(x0, y1, d), col, w.n);
    face(mb, w.W(x0, y1, 0), w.W(x1, y1, 0), w.W(x1, y1, d), w.W(x0, y1, d), scale(col, 1.05), UP);
    if (LOD == 0) return;
    face(mb, w.W(x0, y0, 0), w.W(x1, y0, 0), w.W(x1, y0, d), w.W(x0, y0, d), scale(col, 0.8), UP * -1.0);
    face(mb, w.W(x0, y0, 0), w.W(x0, y1, 0), w.W(x0, y1, d), w.W(x0, y0, d), scale(col, 0.92), w.h * -1.0);
    face(mb, w.W(x1, y0, 0), w.W(x1, y1, 0), w.W(x1, y1, d), w.W(x1, y0, d), scale(col, 0.92), w.h);
}
// fluting: n raised strips across x0..x1, from y0 to y1
void flutes(MeshBuilder& mb, const Wall& w, double x0, double x1, double y0, double y1, int n, Col col) {
    if (LOD == 0) return;
    const double p = (x1 - x0) / n;
    for (int i = 0; i < n; i++) wbox(mb, w, x0 + p * (i + 0.25), x0 + p * (i + 0.75), y0, y1, 0.07, scale(col, 1.04));
}
// one stroke of lettering on a wall, from (xa, ya) to (xb, yb), th thick
void stroke(MeshBuilder& mb, const Wall& w, double xa, double ya, double xb, double yb, double th, double out, Col col) {
    double du = xb - xa, dv = yb - ya, l = m_sqrt(du * du + dv * dv); if (l < 1e-6) return;
    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
    face(mb, w.W(xa - eu - hu, ya - ev - hv, -out), w.W(xb + eu - hu, yb + ev - hv, -out), w.W(xb + eu + hu, yb + ev + hv, -out), w.W(xa - eu + hu, ya - ev + hv, -out), col, w.n);
}
// lettering cut in the stone, its strokes dark and just proud of the face: in a line centred at xc with its foot at y0, or
// (r > 0) round an arc about (xc, y0) of that radius, centred at its top and reading over it
void deco_text(MeshBuilder& mb, const Wall& w, double xc, double y0, double r, const char* text, double height, double th, Col col, double out = 0.02) {
    if (LOD == 0) return;
    const double un = height / 6, gap = 1.6; double wid = -gap * un, gw;
    for (const char* p = text; *p; p++) { glyph(*p, gw); wid += (gw + gap) * un; }
    double pen = -wid / 2;
    auto at = [&](double gx, double gy, double& ox, double& oy) {
        if (r <= 0) { ox = xc + gx; oy = y0 + gy; return; }
        const double a = PI / 2 - gx / r; ox = xc + (r + gy) * m_cos(a); oy = y0 + (r + gy) * m_sin(a);
    };
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, gw); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu, gv; at(pen + (g[0] - 'a') / 2.0 * un, (g[1] - 'a') / 2.0 * un, gu, gv);
            if (have) stroke(mb, w, pu, pv, gu, gv, th, out, col);
            pu = gu; pv = gv; have = true;
        }
        pen += (gw + gap) * un;
    }
}
// glass block in a wall's opening x0..x1, y0..y1, d behind its face: grey by day in a grid of joints, softly lit from inside after dark
void glass_block(MeshBuilder& mb, const Wall& w, double x0, double x1, double y0, double y1, double d) {
    const V3 n3 = w.n * 3.0;
    gquad(mb, w.W(x0, y0, d), w.W(x1, y0, d), w.W(x1, y1, d), w.W(x0, y1, d), n3, GBLOCK, false);
    if (LOD == 0) return;
    for (double y = y0 + 0.3; y < y1 - 0.05; y += 0.3)
        face(mb, w.W(x0, y - 0.02, d - 0.01), w.W(x1, y - 0.02, d - 0.01), w.W(x1, y + 0.02, d - 0.01), w.W(x0, y + 0.02, d - 0.01), rgb(0.40, 0.40, 0.38), w.n);
}
// a hipped cap of tiles over u0..u1, v0..v1 from y, h high
void hipcap(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, double h, Col col) {
    const double r = m_min(u1 - u0, v1 - v0) / 2; const double uc0 = u0 + r, uc1 = u1 - r, vc0 = v0 + r, vc1 = v1 - r;
    face(mb, P(u0, v0, y), P(u1, v0, y), P(uc1, vc0, y + h), P(uc0, vc0, y + h), col, UP - N);
    face(mb, P(u0, v1, y), P(u1, v1, y), P(uc1, vc1, y + h), P(uc0, vc1, y + h), scale(col, 0.9), UP + N);
    face(mb, P(u0, v0, y), P(u0, v1, y), P(uc0, vc1, y + h), P(uc0, vc0, y + h), scale(col, 0.95), UP - A);
    face(mb, P(u1, v0, y), P(u1, v1, y), P(uc1, vc1, y + h), P(uc1, vc0, y + h), scale(col, 0.85), UP + A);
}
// an Evangelist's symbol: a square block with a figure in relief (the winged man, the lion, the ox, the eagle, in outline)
void evangelist(MeshBuilder& mb, const Wall& w, double xc, double yc, int k, Col stone) {
    const double s = 0.6;
    wbox(mb, w, xc - s, xc + s, yc - s, yc + s, 0.32, stone);
    if (LOD == 0) return;
    const Col deep = scale(stone, 0.72); const double o = 0.34;
    // a body and a head, and the wings up behind it, cut in outline
    stroke(mb, w, xc - 0.3, yc - 0.42, xc + 0.3, yc - 0.42, 0.08, o, deep);
    stroke(mb, w, xc - 0.3, yc - 0.42, xc - 0.12, yc + 0.1, 0.08, o, deep);
    stroke(mb, w, xc + 0.3, yc - 0.42, xc + 0.12, yc + 0.1, 0.08, o, deep);
    const double hx = k == 1 ? 0.18 : k == 2 ? -0.18 : 0;          // (the lion's head and the ox's turned)
    stroke(mb, w, xc + hx - 0.12, yc + 0.18, xc + hx + 0.12, yc + 0.18, 0.2, o, deep);
    stroke(mb, w, xc - 0.12, yc + 0.1, xc - 0.48, yc + 0.48, 0.07, o, deep);
    stroke(mb, w, xc + 0.12, yc + 0.1, xc + 0.48, yc + 0.48, 0.07, o, deep);
    stroke(mb, w, xc - 0.48, yc + 0.48, xc - 0.36, yc - 0.1, 0.07, o, deep);
    stroke(mb, w, xc + 0.48, yc + 0.48, xc + 0.36, yc - 0.1, 0.07, o, deep);
}
// a small window in a wall: its pane set back in a plain reveal, lit after dark (an opening cut by holed)
void small_window(MeshBuilder& mb, const Wall& w, const Op& e, Col stone) {
    reveal(mb, w, e, 0, 0.22, scale(stone, 0.9));
    const double hw = e.w / 2;
    face(mb, w.W(e.x - hw, e.ys, 0.22), w.W(e.x + hw, e.ys, 0.22), w.W(e.x + hw, e.yk, 0.22), w.W(e.x - hw, e.yk, 0.22), PANE, w.n);
    if (LOD >= 1 && e.yk - e.ys > 1.2) face(mb, w.W(e.x - hw, (e.ys + e.yk) / 2 - 0.03, 0.2), w.W(e.x + hw, (e.ys + e.yk) / 2 - 0.03, 0.2), w.W(e.x + hw, (e.ys + e.yk) / 2 + 0.03, 0.2), w.W(e.x - hw, (e.ys + e.yk) / 2 + 0.03, 0.2), scale(stone, 0.6), w.n);
}
// a band of low relief along a wall: a coping strip and under it a row of little square blocks
void relief_band(MeshBuilder& mb, const Wall& w, double x0, double x1, double y, Col stone) {
    wbox(mb, w, x0, x1, y - 0.18, y, 0.16, stone);
    if (LOD == 0) return;
    for (double x = x0 + 0.35; x < x1 - 0.2; x += 0.7) face(mb, w.W(x - 0.12, y - 0.5, -0.07), w.W(x + 0.12, y - 0.5, -0.07), w.W(x + 0.12, y - 0.26, -0.07), w.W(x - 0.12, y - 0.26, -0.07), scale(stone, 1.03), w.n);
}

// the inside, close to (seen through the windows): the floor, the nave's walls over arcades into low aisles, a panel of a
// Station of the Cross under each window, the pilasters, a barrel vault with ribs; the apse's telescoping arches and glass
// block, the painting over the altar (Steinfels's Coronation of the Virgin, 1947), the altar; pews, lamps, the organ gallery
void deco_inside(Ctx& x, const Wall* wo, const Op* const* ops, const int* nops, double Pw, double uW0, double uRd) {
    const SkyChurchModel& s = *x.s; MeshBuilder& in = *x.in;
    const double uF = s.L / 2, uB = -s.L / 2, hp = s.W / 2, hn = s.naveW / 2, yC = s.eave + s.clere, uA0 = uB + DSCR, uA1 = uA0 + s.apseR;
    const double hi = hn - DT, uFi = uF - DTF, ysp = yC - 2.0, rv = s.apseH - 1.2 - ysp, uFB = uF - s.frontD;
    const Col IW = x.inWall, CE = c3(s.ceil), FL = c3(s.floor);
    const double yS = 0.65;                                     // the sanctuary's floor
    // floors: the nave's, the aisles', the sanctuary raised in the apse with its steps, a carpet up the middle
    face(in, P(uA1, -hi, 0.05), P(uFi, -hi, 0.05), P(uFi, hi, 0.05), P(uA1, hi, 0.05), FL, UP);
    for (int sd = -1; sd <= 1; sd += 2) face(in, P(uA1 + 0.4, sd * hn, 0.05), P(uFB, sd * hn, 0.05), P(uFB, sd * (hp - 0.6), 0.05), P(uA1 + 0.4, sd * (hp - 0.6), 0.05), scale(FL, 0.9), UP);
    box(in, uA0, uA1 + 0.9, -hi, hi, 0.05, yS, scale(MARBLE, 0.9), scale(FL, 1.12));
    box(in, uA1 + 0.9, uA1 + 1.4, -hi * 0.7, hi * 0.7, 0.05, yS / 2, scale(MARBLE, 0.9), scale(FL, 1.12));
    face(in, P(uA1 + 3.0, -0.8, 0.07), P(uFi - 1.0, -0.8, 0.07), P(uFi - 1.0, 0.8, 0.07), P(uA1 + 3.0, 0.8, 0.07), RUG, UP);
    // the communion rail
    box(in, uA1 + 1.7, uA1 + 2.0, -hi * 0.92, -0.8, 0.05, 0.85, MARBLE, MARBLE);
    box(in, uA1 + 1.7, uA1 + 2.0, 0.8, hi * 0.92, 0.05, 0.85, MARBLE, MARBLE);
    // the nave's walls inside: arcades into the aisles, the windows over them (lined through the wall), the Stations
    for (int side = 0; side < 2; side++) {
        const Wall& w = wo[side]; const Wall wi = {w.o - w.n * DT, w.h, w.n * -1.0};
        Op o2[24]; int n2 = 0;
        for (int i = 0; i < nops[side] && n2 < 20; i++) {
            const Op& e = ops[side][i];
            if (top_of(e) > ysp) continue;
            o2[n2++] = e;
            reveal(in, w, e, e.kind == OP_ROSE ? GLASS_D : GLASS_D, DT, scale(IW, 0.92));
        }
        const double len = uFB - uA1;
        for (int i = 0; i < s.bays && n2 < 24; i++) {
            const double xc = uW0 + Pw * i - uA1, xm = side == 0 ? xc : len - xc;
            o2[n2++] = Op{xm, Pw - 1.2, 0.05, 2.9, OP_DOOR_FLAT, 1, 0};
            reveal(in, wi, o2[n2 - 1], 0, DT, scale(IW, 0.9));
            // the Station: a gilt frame round a painted panel
            face(in, wi.W(xm - 0.85, 3.05, -0.03), wi.W(xm + 0.85, 3.05, -0.03), wi.W(xm + 0.85, 3.85, -0.03), wi.W(xm - 0.85, 3.85, -0.03), GILT, wi.n);
            face(in, wi.W(xm - 0.72, 3.13, -0.05), wi.W(xm + 0.72, 3.13, -0.05), wi.W(xm + 0.72, 3.77, -0.05), wi.W(xm - 0.72, 3.77, -0.05), rgb(0.42, 0.36, 0.30), wi.n);
        }
        {   // the door to the side entrance, under the roundel
            const double xm = side == 0 ? uRd - uA1 : len - (uRd - uA1);
            o2[n2++] = Op{xm, 1.8, 0.05, 2.8, OP_DOOR_FLAT, 1, 0};
            reveal(in, wi, o2[n2 - 1], 0, DT, scale(IW, 0.9));
        }
        holed(in, wi, 0, len, 0.05, ysp, o2, n2, IW);
        // the aisle behind: its ceiling and its outer wall
        const double sd = side == 0 ? 1.0 : -1.0;
        face(in, P(uA1 + 0.4, sd * hn, 3.3), P(uFB, sd * hn, 3.3), P(uFB, sd * (hp - 0.6), 3.3), P(uA1 + 0.4, sd * (hp - 0.6), 3.3), scale(CE, 0.9), UP * -1.0);
        face(in, P(uA1 + 0.4, sd * (hp - 0.6), 0.05), P(uFB, sd * (hp - 0.6), 0.05), P(uFB, sd * (hp - 0.6), 3.3), P(uA1 + 0.4, sd * (hp - 0.6), 3.3), scale(IW, 0.85), N * -sd);
    }
    // pilasters between the bays, up to the vault, their capitals gilt; the vault's ribs over them
    for (int i = 0; i <= s.bays; i++) {
        const double u = uW0 + Pw * (i - 0.5);
        if (u < uA1 + 0.3 || u > uFB - 0.3) continue;
        for (int sd = -1; sd <= 1; sd += 2) {
            box(in, u - 0.38, u + 0.38, sd > 0 ? hi - 0.28 : -hi, sd > 0 ? hi : -hi + 0.28, 0.05, ysp - 0.35, scale(IW, 1.04), IW);
            box(in, u - 0.48, u + 0.48, sd > 0 ? hi - 0.38 : -hi, sd > 0 ? hi : -hi + 0.38, ysp - 0.35, ysp, GILT, GILT);
        }
    }
    vault(in, uA1, uFi, hi, ysp, rv, false, CE, GILT, 0);
    for (int i = 0; i <= s.bays; i++) {
        const double u = uW0 + Pw * (i - 0.5); if (u < uA1 + 0.3 || u > uFB - 0.3) continue;
        const int K = 12;
        for (int j = 0; j < K; j++) {
            const double a0 = PI * j / K, a1 = PI * (j + 1) / K;
            face(in, P(u - 0.25, hi * m_cos(a0), ysp + rv * m_sin(a0) - 0.12), P(u + 0.25, hi * m_cos(a0), ysp + rv * m_sin(a0) - 0.12),
                 P(u + 0.25, hi * m_cos(a1), ysp + rv * m_sin(a1) - 0.12), P(u - 0.25, hi * m_cos(a1), ysp + rv * m_sin(a1) - 0.12), scale(CE, 0.93), UP * -1.0);
        }
    }
    // the nave's west end: its wall round the opening of the apse, up into the vault
    {
        const Rib r0 = deco_rib(s, 0, uA1, true); const int K = 12;
        for (int j = 0; j < K; j++) {
            const double a0 = PI * j / K, a1 = PI * (j + 1) / K;
            V3 o0 = P(uA1, hi * m_cos(a0), ysp + rv * m_sin(a0)), o1 = P(uA1, hi * m_cos(a1), ysp + rv * m_sin(a1));
            V3 i0 = P(uA1, r0.hw * m_cos(a0), r0.ys + (r0.yc - r0.ys) * m_sin(a0)), i1 = P(uA1, r0.hw * m_cos(a1), r0.ys + (r0.yc - r0.ys) * m_sin(a1));
            face(in, o0, o1, i1, i0, IW, A);
        }
        for (int sd = -1; sd <= 1; sd += 2) face(in, P(uA1, sd * hi, 0.05), P(uA1, sd * r0.hw, 0.05), P(uA1, sd * r0.hw, r0.ys), P(uA1, sd * hi, ysp), IW, A);
    }
    // the apse: each arch's soffit and sides, and the steps between them glass block, glowing at dusk
    for (int k = 0; k < NRIB; k++) {
        const Rib r = deco_rib(s, k, uA1, true); const int K = 12;
        for (int i = 1; i <= K; i++) {
            V3 a = rib_pt(r, i, K, yS, r.u0), b = rib_pt(r, i + 1, K, yS, r.u0), c = rib_pt(r, i + 1, K, yS, r.u1), d = rib_pt(r, i, K, yS, r.u1);
            V3 mid = (a + b) * 0.5 - P(r.u0, 0, r.ys); mid.y *= -1;
            face(in, a, b, c, d, k % 2 ? CE : scale(CE, 0.96), UP * -1.0 - N * dot(mid, N) * 0.2);
        }
        for (int sd = -1; sd <= 1; sd += 2) face(in, P(r.u0, sd * r.hw, yS), P(r.u1, sd * r.hw, yS), P(r.u1, sd * r.hw, r.ys), P(r.u0, sd * r.hw, r.ys), scale(IW, 0.97), N * -sd);
        if (k > 0) {                                           // the step down from the arch before, facing the nave
            const Rib q = deco_rib(s, k - 1, uA1, true);
            for (int i = 0; i <= K + 1; i++) {
                V3 a = rib_pt(q, i, K, yS, r.u1), b = rib_pt(q, i + 1, K, yS, r.u1), c = rib_pt(r, i + 1, K, yS, r.u1), d = rib_pt(r, i, K, yS, r.u1);
                face(in, a, b, c, d, i == 0 || i == K + 1 ? IW : rgb(0.90, 0.92, 0.86), A);
            }
        }
    }
    // the west wall within the last arch: the painting, gold-grounded, Christ crowning the Virgin among the saints of the Society
    // and angels, the glass block's strips of light either side of it; marble below
    {
        const Rib r = deco_rib(s, NRIB - 1, uA1, true); const double u = uA0 + 0.02;
        const Wall ww = {P(u, r.hw, 0), N * -1.0, A}; const double W2 = 2 * r.hw, c = r.hw;
        const int K = 12;
        face(in, ww.W(0, yS), ww.W(W2, yS), ww.W(W2, 2.6), ww.W(0, 2.6), MARBLE, A);
        face(in, ww.W(0, 2.6), ww.W(W2, 2.6), ww.W(W2, r.ys), ww.W(0, r.ys), rgb(0.66, 0.54, 0.28), A);
        for (int i = 1; i <= K; i++) {                         // the lunette under the arch
            V3 a = rib_pt(r, i, K, 0, u), b = rib_pt(r, i + 1, K, 0, u);
            tri(in, P(u, 0, r.ys), a, b, rgb(0.66, 0.54, 0.28), A);
        }
        const double gl = 0.02;
        auto panel = [&](double x0, double x1, double ya, double yb, Col col) { face(in, ww.W(x0, ya, -gl), ww.W(x1, ya, -gl), ww.W(x1, yb, -gl), ww.W(x0, yb, -gl), col, A); };
        panel(c - 0.55, c + 0.55, 3.0, 7.2, rgb(0.20, 0.30, 0.55));          // the Virgin, in blue
        panel(c - 0.32, c + 0.32, 7.2, 7.8, rgb(0.80, 0.72, 0.60));          // her face and veil
        panel(c - 1.3, c + 1.3, 8.3, 8.6, GILT);                               // the crown held over her
        panel(c - 0.9, c - 0.3, 7.9, 10.2, rgb(0.70, 0.14, 0.12));             // Christ and the Father either side, red and white
        panel(c + 0.3, c + 0.9, 7.9, 10.2, rgb(0.86, 0.84, 0.78));
        for (int k = 0; k < 4; k++) {                                          // ranks of saints, black-robed Jesuits among them
            const double xa = k < 2 ? 0.35 + k * 0.75 : W2 - 1.1 - (k - 2) * 0.75;
            for (int j = 0; j < 3; j++) panel(xa, xa + 0.5, 3.0 + j * 1.35, 3.0 + j * 1.35 + 1.0, j == 1 ? rgb(0.12, 0.11, 0.12) : j == 0 ? rgb(0.52, 0.18, 0.14) : rgb(0.30, 0.38, 0.52));
        }
        for (int sd = -1; sd <= 1; sd += 2) for (int j = 0; j < 3; j++) {      // the strips of light (the glass block in the screen)
            const double xs = c + sd * (1.7 + 0.55 * j);
            face(in, ww.W(xs - 0.13, 4.7, -0.03), ww.W(xs + 0.13, 4.7, -0.03), ww.W(xs + 0.13, 11.2 - 0.7 * j - 0.3, -0.03), ww.W(xs - 0.13, 11.2 - 0.7 * j - 0.3, -0.03), rgb(0.95, 0.94, 0.86), A);
        }
    }
    // the altar: a marble table on steps, the tabernacle, candlesticks, a crucifix over it; the sanctuary lamp
    {
        const double ua = uA0 + 2.2;
        box(in, ua - 1.2, ua + 0.9, -2.6, 2.6, yS, yS + 0.35, MARBLE, scale(MARBLE, 1.05));
        box(in, ua - 0.5, ua + 0.5, -1.7, 1.7, yS + 0.35, yS + 1.35, MARBLE, MARBLE);
        box(in, ua - 0.4, ua + 0.1, -0.35, 0.35, yS + 1.35, yS + 2.05, GILT, GILT);
        for (int k = -3; k <= 3; k++) if (k) { const double v = k * 0.42; box(in, ua - 0.3, ua - 0.22, v - 0.03, v + 0.03, yS + 1.35, yS + 1.9 + 0.08 * (3 - m_abs(k)), GILT, BULB); }
        box(in, ua - 0.35, ua - 0.25, -0.05, 0.05, yS + 2.05, yS + 3.6, GILT, GILT);
        box(in, ua - 0.35, ua - 0.25, -0.45, 0.45, yS + 3.05, yS + 3.15, GILT, GILT);
        box(in, ua + 2.4, ua + 2.55, -0.08, 0.08, 3.4, 3.55, REDLAMP, REDLAMP);
    }
    // pews either side of the middle aisle, the front pew short of the rail
    const double pv = hi - 0.5;
    for (double u = uFB - 1.0; u > uA1 + 3.4; u -= 1.0) {
        face(in, P(u, -pv, 0.45), P(u, -0.85, 0.45), P(u - 0.45, -0.85, 0.45), P(u - 0.45, -pv, 0.45), OAK, UP);
        face(in, P(u, 0.85, 0.45), P(u, pv, 0.45), P(u - 0.45, pv, 0.45), P(u - 0.45, 0.85, 0.45), OAK, UP);
        for (int sd = -1; sd <= 1; sd += 2) {
            const double va = sd < 0 ? -pv : 0.85, vb = sd < 0 ? -0.85 : pv;
            face(in, P(u, va, 0.05), P(u, vb, 0.05), P(u + 0.06, vb, 0.95), P(u + 0.06, va, 0.95), scale(OAK, 0.85), A * -1.0);
            face(in, P(u - 0.45, va, 0.05), P(u - 0.45, vb, 0.05), P(u - 0.45, vb, 0.45), P(u - 0.45, va, 0.45), scale(OAK, 0.8), A * -1.0);
        }
    }
    // lamps hanging down the nave
    for (int i = 0; i < s.bays; i++) lamp(in, uW0 + Pw * i, 0, ysp - 2.8, ysp + rv * 0.95, 0.8);
    // the front wall inside: the rose window and the doors, the organ gallery over them with its pipes
    {
        const Wall wf = {P(uF, hp, 0), N * -1.0, A}; const Wall wfi = {P(uFi, hi, 0), N * -1.0, A * -1.0};
        const Op rose = {hi, 2 * s.roseR, 0, s.roseY, OP_ROSE, 1, 77}, portal = {hi, 2.6, DSILL, 5.6, OP_DOOR_FLAT, 1, 0};
        const double cw = s.roseR + 0.3, ym = s.roseY - s.roseR - 0.3, yt = ysp + rv + 0.3;
        holed(in, wfi, hi - cw, hi + cw, 0.05, ym, &portal, 1, IW);
        holed(in, wfi, hi - cw, hi + cw, ym, yt, &rose, 1, IW);
        for (int sd = -1; sd <= 1; sd += 2)                   // either side of them, up to the vault
            for (int j = 0; j < 8; j++) {
                const double xa = sd < 0 ? hi - cw - (hi - cw) * j / 8 : hi + cw + (hi - cw) * j / 8, xb = sd < 0 ? hi - cw - (hi - cw) * (j + 1) / 8 : hi + cw + (hi - cw) * (j + 1) / 8;
                face(in, wfi.W(xa, 0.05), wfi.W(xb, 0.05), wfi.W(xb, vault_y(xb - hi, hi, ysp, rv, false)), wfi.W(xa, vault_y(xa - hi, hi, ysp, rv, false)), IW, wfi.n);
            }
        Op rw = rose; rw.x = hp; reveal(in, wf, rw, DTF - 0.4, DTF, scale(IW, 0.92));
        Op pw = portal; pw.x = hp; reveal(in, wf, pw, 0.6, DTF, scale(IW, 0.9));
        face(in, wfi.W(hi - 1.3, DSILL), wfi.W(hi + 1.3, DSILL), wfi.W(hi + 1.3, 5.6), wfi.W(hi - 1.3, 5.6), scale(OAK, 0.9), wfi.n);
        for (int sd = -1; sd <= 1; sd += 2) {                 // the front block's walls inside, the aisles' ends
            face(in, P(uFB, sd * hi, 0.05), P(uFi, sd * hi, 0.05), P(uFi, sd * hi, ysp), P(uFB, sd * hi, ysp), scale(IW, 0.95), N * -sd);
            face(in, P(uFB, sd * hn, 0.05), P(uFB, sd * (hp - 0.6), 0.05), P(uFB, sd * (hp - 0.6), 3.3), P(uFB, sd * hn, 3.3), scale(IW, 0.9), A * -1.0);
            face(in, P(uA1 + 0.4, sd * hn, 0.05), P(uA1 + 0.4, sd * (hp - 0.6), 0.05), P(uA1 + 0.4, sd * (hp - 0.6), 3.3), P(uA1 + 0.4, sd * hn, 3.3), scale(IW, 0.9), A);
        }
        const double ug = uFi - 3.6, yg = 6.2;
        box(in, ug, uFi, -hi, hi, yg, yg + 0.4, scale(OAK, 1.1), scale(OAK, 1.2));
        face(in, P(ug, -hi, yg + 0.4), P(ug, hi, yg + 0.4), P(ug, hi, yg + 1.4), P(ug, -hi, yg + 1.4), scale(OAK, 0.9), A * -1.0);
        for (int sd = -1; sd <= 1; sd += 2)
            for (int k = 0; k < 7; k++) {
                const double v = sd * (s.roseR + 0.9 + k * 0.42), h = 3.6 - k * 0.32;
                face(in, P(uFi - 0.6, v - 0.15, yg + 1.4), P(uFi - 0.6, v + 0.15, yg + 1.4), P(uFi - 0.6, v + 0.15, yg + 1.4 + h), P(uFi - 0.6, v - 0.15, yg + 1.4 + h), PIPE, A * -1.0);
            }
    }
}

void deco_chapel(Ctx& x) {
    const SkyChurchModel& s = *x.s; MeshBuilder& mb = *x.mb;
    const Col WL = x.wall, TR = x.trim, RF = x.roof;
    const double uF = s.L / 2, uB = -s.L / 2, hp = s.W / 2, hn = s.naveW / 2, y0 = -x.foot;
    const double yP = s.eave, yC = s.eave + s.clere, yR = yC + s.rise;                     // the podium's roof, the nave's walls' top, its ridge
    const double uA0 = uB + DSCR, uA1 = uA0 + s.apseR;                                      // the apse, between the screen and the nave
    const double uFB = uF - s.frontD, uFM = uFB + 1.6;                                      // the front block: its pylons, its main mass
    const double uM0 = uA1 + 0.4, hr = hp + 2.2;                                            // the podium: its wider part behind this
    const double uR0 = uB - (s.podBack - DTER), uT0 = uB - s.podBack;                       // its back, the terrace's
    const double hsc = hn - 0.5 * (NRIB - 1) - 0.45, hpi = hsc + 1.2;                       // the screen: its panel, its piers
    // the nave's bays: the windows, a wider bay at the front with a roundel over the side door
    const double Pw = (uFB - uA1) / (s.bays - 1 + 2.31), uW0 = uA1 + 0.61 * Pw, uRd = uW0 + Pw * (s.bays - 1) + 1.06 * Pw;
    const bool near = LOD >= 1;

    // ---- the podium: round the nave and the front, wider behind with rounded corners and bastions, the terrace beyond ----
    {
        // its faces along the sides, the windows and doors in them
        for (int side = 0; side < 2; side++) {
            const double sd = side == 0 ? 1.0 : -1.0;
            // (each wall runs so that its x reads left to right from outside)
            const Wall wm = side == 0 ? Wall{P(uM0, hp, 0), A, N} : Wall{P(uFB, -hp, 0), A * -1.0, N * -1.0};
            const double lm = uFB - uM0;
            auto xm = [&](double u) { return side == 0 ? u - uM0 : uFB - u; };
            Op ops[16]; int n = 0;
            for (int i = 0; i < s.bays; i++) { const double u = uW0 + Pw * i; if (u > uM0 + 5.4) ops[n++] = Op{xm(u), 0.55, 1.9, 3.0, OP_FLAT, 1, 0}; }
            ops[n++] = Op{xm(uRd), 1.8, 0, 2.8, OP_DOOR_FLAT, 1, 0};
            if (near) {
                holed(mb, wm, 0, lm, y0, yP, ops, n, WL);
                for (int i = 0; i < n; i++) {
                    if (ops[i].kind == OP_DOOR_FLAT) { reveal(mb, wm, ops[i], 0, 0.4, GRANITE); door(mb, wm, ops[i], 0.4, TR); wbox(mb, wm, ops[i].x - 1.4, ops[i].x + 1.4, 2.8, 3.1, 0.6, TR); }
                    else small_window(mb, wm, ops[i], TR);
                }
                relief_band(mb, wm, 0, lm, yP + 0.1, TR);
                wbox(mb, wm, 0, lm, -x.foot, 0.6, 0.12, scale(TR, 0.92));
            } else face(mb, wm.W(0, y0), wm.W(lm, y0), wm.W(lm, yP), wm.W(0, yP), WL, wm.n);
            // the parapet's top and the roof inside it, out to the nave's wall
            face(mb, P(uM0, sd * hn, yP), P(uFB, sd * hn, yP), P(uFB, sd * hp, yP), P(uM0, sd * hp, yP), scale(TR, 0.86), UP);
            // the podium behind: its side face, the step back to the narrower podium, the bastion at the step
            const double ur1 = uR0 + 2.6;
            const Wall wr = side == 0 ? Wall{P(ur1, hr, 0), A, N} : Wall{P(uM0, -hr, 0), A * -1.0, N * -1.0};
            const double lr = uM0 - ur1;
            auto xr = [&](double u) { return side == 0 ? u - ur1 : uM0 - u; };
            Op o2[8]; int n2 = 0;
            o2[n2++] = Op{xr(uR0 + 3.6), 1.6, 0, 2.7, OP_DOOR_FLAT, 1, 0};
            o2[n2++] = Op{xr(uR0 + 5.6), 0.8, 0, 2.5, OP_ROSE, 1, 0};
            o2[n2++] = Op{xr(uR0 + 7.6), 0.8, 0, 2.5, OP_ROSE, 1, 0};
            for (int j = 0; j < 3; j++) o2[n2++] = Op{xr(uM0 - 2.0 + (j - 1) * 0.75), 0.5, 0.9, 3.1, OP_FLAT, 1, 0};
            if (near) {
                holed(mb, wr, 0, lr, y0, yP, o2, n2, WL);
                for (int i = 0; i < n2; i++) {
                    if (o2[i].kind == OP_DOOR_FLAT) { reveal(mb, wr, o2[i], 0, 0.35, TR); door(mb, wr, o2[i], 0.35, TR); }
                    else if (o2[i].kind == OP_ROSE) { reveal(mb, wr, o2[i], 0, 0.2, TR); glazing(mb, wr, o2[i], 0.2, false, x.pal, TR); }
                    else small_window(mb, wr, o2[i], TR);
                }
                relief_band(mb, wr, 0, lr, yP + 0.1, TR);
            } else face(mb, wr.W(0, y0), wr.W(lr, y0), wr.W(lr, yP), wr.W(0, yP), WL, wr.n);
            face(mb, P(uM0, sd * hp, y0), P(uM0, sd * hr, y0), P(uM0, sd * hr, yP + 0.1), P(uM0, sd * hp, yP + 0.1), scale(WL, 0.95), A);
            face(mb, P(uR0 + 2.6, sd * (hr - 2.6), yP), P(uM0, sd * (hr - 2.6), yP), P(uM0, sd * hr, yP), P(uR0 + 2.6, sd * hr, yP), scale(TR, 0.86), UP);
            // the bastion: half a drum standing out of the podium's side where it narrows
            const int K = near ? 10 : 5; const double bu = uM0 + 2.6, br = 2.4, bo = 1.4;
            for (int i = 0; i < K; i++) {
                const double a0 = PI * i / K, a1 = PI * (i + 1) / K;
                V3 p0 = P(bu + br * m_cos(a0), sd * (hp + bo * m_sin(a0)), 0), p1 = P(bu + br * m_cos(a1), sd * (hp + bo * m_sin(a1)), 0);
                V3 out = A * (m_cos((a0 + a1) / 2) / br) + N * (sd * m_sin((a0 + a1) / 2) / bo);
                face(mb, p0 + UP * y0, p1 + UP * y0, p1 + UP * (yP + 0.35), p0 + UP * (yP + 0.35), i % 2 ? WL : scale(WL, 0.97), out);
                tri(mb, P(bu, sd * hp, yP + 0.35), p0 + UP * (yP + 0.35), p1 + UP * (yP + 0.35), scale(TR, 0.9), UP);
                if (near && i % 3 == 1) {                       // a slit window in it
                    V3 m0 = (p0 + p1) * 0.5;
                    face(mb, m0 + out * 0.01 + UP * 1.2 - (p1 - p0) * 0.12, m0 + out * 0.01 + UP * 1.2 + (p1 - p0) * 0.12, m0 + out * 0.01 + UP * 2.9 + (p1 - p0) * 0.12, m0 + out * 0.01 + UP * 2.9 - (p1 - p0) * 0.12, PANE, out);
                }
            }
            // the rounded corner at the back
            const int KC = near ? 6 : 3; const double cu = uR0 + 2.6, cv = sd * (hr - 2.6);
            for (int i = 0; i < KC; i++) {
                const double a0 = PI / 2 + PI / 2 * i / KC, a1 = PI / 2 + PI / 2 * (i + 1) / KC;
                V3 p0 = P(cu + 2.6 * m_cos(a0), cv + sd * 2.6 * m_sin(a0), 0), p1 = P(cu + 2.6 * m_cos(a1), cv + sd * 2.6 * m_sin(a1), 0);
                V3 out = A * m_cos((a0 + a1) / 2) + N * (sd * m_sin((a0 + a1) / 2));
                face(mb, p0 + UP * y0, p1 + UP * y0, p1 + UP * yP, p0 + UP * yP, scale(WL, 0.97), out);
                tri(mb, P(cu, cv, yP), p0 + UP * yP, p1 + UP * yP, scale(TR, 0.86), UP);
                if (near) {
                    V3 q0 = p0 + out * 0.15, q1 = p1 + out * 0.15;
                    face(mb, q0 + UP * (yP - 0.08), q1 + UP * (yP - 0.08), q1 + UP * (yP + 0.25), q0 + UP * (yP + 0.25), TR, out);
                }
            }
        }
        // the main podium's front ends at the front block; its back face, under the screen, with a row of small windows
        {
            const Wall wb = {P(uR0, hr - 2.6, 0), N * -1.0, A * -1.0}; const double lb = 2 * (hr - 2.6);
            Op ops[16]; int n = 0;
            for (double xv = 1.0; xv < lb - 0.8 && n < 14; xv += 1.75) ops[n++] = Op{xv, 0.6, 2.75, 3.35, OP_FLAT, 1, 0};
            if (near) { holed(mb, wb, 0, lb, y0, yP, ops, n, WL); for (int i = 0; i < n; i++) small_window(mb, wb, ops[i], TR); relief_band(mb, wb, 0, lb, yP + 0.1, TR); }
            else face(mb, wb.W(0, y0), wb.W(lb, y0), wb.W(lb, yP), wb.W(0, yP), WL, wb.n);
            // its roof round the screen and the apse (not under the apse: that is open inside down to the sanctuary's floor)
            const Col rc = scale(TR, 0.86); const double hm = hr - 2.6;
            face(mb, P(uR0, -hm, yP), P(uB, -hm, yP), P(uB, hm, yP), P(uR0, hm, yP), rc, UP);
            for (int sd = -1; sd <= 1; sd += 2) {
                face(mb, P(uB, sd * hpi, yP), P(uA0, sd * hpi, yP), P(uA0, sd * hm, yP), P(uB, sd * hm, yP), rc, UP);
                for (int k = 0; k < NRIB; k++) { const Rib r = deco_rib(s, k, uA1, false); face(mb, P(r.u0, sd * r.hw, yP), P(r.u1, sd * r.hw, yP), P(r.u1, sd * hm, yP), P(r.u0, sd * hm, yP), rc, UP); }
                face(mb, P(uA1, sd * hn, yP), P(uM0, sd * hn, yP), P(uM0, sd * hm, yP), P(uA1, sd * hm, yP), rc, UP);
            }
        }
        // the terrace: lower, its west edge in a zig-zag of four teeth, a small window in each
        {
            const double yT = 2.4, ht = hp - 0.5, ut = uT0, ur = uT0 + 1.8;              // (the teeth's tips and the recesses between)
            const int NT = 4; double vv[4 * NT + 2], uu[4 * NT + 2]; int np = 0;
            uu[np] = ur; vv[np++] = -ht;
            for (int k = 0; k < NT; k++) {
                const double vc = -ht + (2 * ht) * (k + 0.5) / NT;
                uu[np] = ur; vv[np++] = vc - 1.85; uu[np] = ut; vv[np++] = vc - 0.95; uu[np] = ut; vv[np++] = vc + 0.95; uu[np] = ur; vv[np++] = vc + 1.85;
            }
            uu[np] = ur; vv[np++] = ht;
            for (int i = 0; i + 1 < np; i++) {
                V3 a = P(uu[i], vv[i], 0), b = P(uu[i + 1], vv[i + 1], 0);
                if (length(b - a) < 0.01) continue;
                V3 out = cross(b - a, UP); if (dot(out, A * -1.0) < 0) out = out * -1.0;
                face(mb, a + UP * y0, b + UP * y0, b + UP * yT, a + UP * yT, i % 4 == 2 ? WL : scale(WL, 0.94), out);
                face(mb, a + UP * yT, b + UP * yT, P(uR0, vv[i + 1], yT), P(uR0, vv[i], yT), scale(TR, 0.86), UP);
                if (near) {
                    V3 o = out * (0.14 / length(out));
                    face(mb, a + o + UP * (yT - 0.2), b + o + UP * (yT - 0.2), b + o + UP * (yT + 0.2), a + o + UP * (yT + 0.2), TR, out);
                    if (i % 4 == 2) {                          // the window in the tooth's tip
                        V3 m0 = (a + b) * 0.5 + o * 0.1; V3 al = normalize(b - a);
                        face(mb, m0 - al * 0.3 + UP * 0.9, m0 + al * 0.3 + UP * 0.9, m0 + al * 0.3 + UP * 1.8, m0 - al * 0.3 + UP * 1.8, PANE, out);
                    }
                }
            }
            for (int sd = -1; sd <= 1; sd += 2) face(mb, P(ur, sd * ht, y0), P(uR0, sd * ht, y0), P(uR0, sd * ht, yT), P(ur, sd * ht, yT), scale(WL, 0.92), N * sd);
        }
    }

    // ---- the nave: its walls with pilasters and windows, the frieze of names, the parapet, the roof ----
    Wall wN[2]; const Op* opp[2]; int nop[2]; Op opsN[2][16];
    for (int side = 0; side < 2; side++) {
        const double sd = side == 0 ? 1.0 : -1.0, len = uFB - uA1;
        const Wall w = side == 0 ? Wall{P(uA1, hn, 0), A, N} : Wall{P(uFB, -hn, 0), A * -1.0, N * -1.0};
        auto xw = [&](double u) { return side == 0 ? u - uA1 : uFB - u; };
        Op* ops = opsN[side]; int n = 0;
        const double ww = s.winW, yk = s.sill + s.winH - ww / 2;
        for (int i = 0; i < s.bays; i++) ops[n++] = Op{xw(uW0 + Pw * i), ww, s.sill, yk, OP_ROUND, 1, 300 + side * 20 + i};
        ops[n++] = Op{xw(uRd), 1.0, 5.4, 6.4, OP_FLAT, 3, 360 + side};
        ops[n++] = Op{xw(uRd), 1.9, 0, 8.6, OP_ROSE, 1, 370 + side};
        wN[side] = w; opp[side] = ops; nop[side] = n;
        if (!near) { face(mb, w.W(0, yP), w.W(len, yP), w.W(len, yC), w.W(0, yC), WL, w.n); continue; }
        holed(mb, w, 0, len, yP, yC, ops, n, WL);
        for (int i = 0; i < n; i++) {
            const Op& e = ops[i];
            reveal(mb, w, e, 0, GLASS_D, scale(TR, 0.9));
            glazing(mb, w, e, GLASS_D, LOD == 2, x.pal, TR);
            archivolt(mb, w, e, e.kind == OP_ROSE ? 0.3 : 0.16, 0.05, TR);
            if (e.kind == OP_ROUND) wbox(mb, w, e.x - ww / 2 - 0.2, e.x + ww / 2 + 0.2, e.ys - 0.22, e.ys, 0.14, TR);
        }
        // pilasters at the bays' edges, fluted, with stepped capitals; a pier at the corner by the apse
        for (int i = 1; i <= s.bays; i++) {
            const double xp = xw(uW0 + Pw * (i - 0.5));
            wbox(mb, w, xp - 0.45, xp + 0.45, yP, yC - 1.75, 0.22, scale(WL, 1.03));
            Wall wf = w; wf.o = w.o - w.n * 0.22;
            flutes(mb, wf, xp - 0.36, xp + 0.36, yP + 0.4, yC - 2.1, 4, WL);
            wbox(mb, w, xp - 0.55, xp + 0.55, yC - 2.05, yC - 1.75, 0.3, TR);
        }
        {
            const double xa = side == 0 ? 0 : len - 1.0;
            wbox(mb, w, xa, xa + 1.0, yP, yC, 0.3, scale(WL, 1.03));
        }
        // the frieze, the names of the Society's saints and missioners on it over the windows; the cornice and the parapet
        wbox(mb, w, 0, len, yC - 1.75, yC - 0.55, 0.08, scale(WL, 1.02));
        static const char* const NAMES[2][8] = {{"KOSTKA", "GONZAGA", "BERCHMANS", "BORGIA", "CANISIUS", "FABER", "XAVIER", "LOYOLA"},
                                               {"MARQUETTE", "JOGUES", "BREBEUF", "CLAVER", "REGIS", "BELLARMINE", "CAMPION", "DAMEN"}};
        for (int i = 0; i <= s.bays && i < 8; i++) {
            const double u = i < s.bays ? uW0 + Pw * i : uRd;
            deco_text(mb, w, xw(u), yC - 1.4, 0, NAMES[side][i], 0.5, 0.07, scale(WL, 0.74), 0.1);
        }
        wbox(mb, w, 0, len, yC - 0.55, yC - 0.2, 0.32, TR);
        wbox(mb, w, 0, len, yC - 0.2, yC, 0.14, scale(TR, 0.97));
        if (near) for (double xd = 0.3; xd < len - 0.2; xd += 0.6) face(mb, w.W(xd - 0.1, yC - 0.72, -0.2), w.W(xd + 0.1, yC - 0.72, -0.2), w.W(xd + 0.1, yC - 0.55, -0.2), w.W(xd - 0.1, yC - 0.55, -0.2), scale(TR, 0.97), w.n);   // dentils
        (void)sd;
    }
    // the roof: low, of red tiles, behind the parapets, from the apse's first arch to the front block
    {
        const double ue0 = uA1 - 0.2, ue1 = uFM, e = 0.1, ye = yC - 0.25;
        for (int sd = -1; sd <= 1; sd += 2) {
            face(mb, P(ue0, sd * (hn - e), ye), P(ue1, sd * (hn - e), ye), P(ue1, 0, yR), P(ue0, 0, yR), sd > 0 ? scale(RF, 0.92) : RF, UP + N * (sd * s.rise / hn));
            if (near) for (int j = 1; j < 9; j++) {          // the courses of tiles
                const double f = j / 9.0, v = sd * (hn - e) * (1 - f), y = ye + (yR - ye) * f;
                face(mb, P(ue0, v, y + 0.02), P(ue1, v, y + 0.02), P(ue1, v - sd * 0.07, y + 0.05), P(ue0, v - sd * 0.07, y + 0.05), scale(RF, 0.78), UP + N * sd);
            }
        }
        box(mb, ue0, ue1, -0.15, 0.15, yR - 0.1, yR + 0.12, scale(RF, 0.85), scale(RF, 0.85));
    }

    // ---- the apse: the telescoping arches, stone, stepping down to the screen; glass block between them ----
    {
        const int K = near ? 14 : 6;
        for (int k = 0; k < NRIB; k++) {
            const Rib r = deco_rib(s, k, uA1, false);
            for (int i = 1; i <= K; i++) {
                const double tm = PI * (1 - (i - 0.5) / K);
                V3 a = rib_pt(r, i, K, yP, r.u0), b = rib_pt(r, i + 1, K, yP, r.u0), c = rib_pt(r, i + 1, K, yP, r.u1), d = rib_pt(r, i, K, yP, r.u1);
                face(mb, a, b, c, d, (i + k) % 2 ? WL : scale(WL, 0.97), N * (m_cos(tm) * (r.yc - r.ys)) + UP * (m_sin(tm) * r.hw));
            }
            for (int sd = -1; sd <= 1; sd += 2) face(mb, P(r.u0, sd * r.hw, yP), P(r.u1, sd * r.hw, yP), P(r.u1, sd * r.hw, r.ys), P(r.u0, sd * r.hw, r.ys), scale(WL, 0.95), N * sd);
            if (k + 1 < NRIB) {                               // the step down to the next: stone with a band of glass block along it
                const Rib q = deco_rib(s, k + 1, uA1, false);
                for (int i = 0; i <= K + 1; i++) {
                    V3 a = rib_pt(r, i, K, yP, r.u0), b = rib_pt(r, i + 1, K, yP, r.u0), c = rib_pt(q, i + 1, K, yP, r.u0), d = rib_pt(q, i, K, yP, r.u0);
                    if (!near) { face(mb, a, b, c, d, scale(WL, 0.9), A * -1.0); continue; }
                    V3 a1 = a + (d - a) * 0.36, b1 = b + (c - b) * 0.36, a2 = a + (d - a) * 0.64, b2 = b + (c - b) * 0.64;
                    face(mb, a, b, b1, a1, scale(WL, 0.9), A * -1.0); face(mb, a2, b2, c, d, scale(WL, 0.9), A * -1.0);
                    gquad(mb, a1, b1, b2, a2, A * -3.0, i % 2 ? GBLOCK : scale(GBLOCK, 0.9), false);
                }
            }
            if (k == 0) for (int i = 1; i <= K; i++)           // its face towards the nave, over the nave's roof
                tri(mb, P(r.u1, 0, yC - 0.3), rib_pt(r, i, K, yP, r.u1), rib_pt(r, i + 1, K, yP, r.u1), WL, A);
        }
        const Rib r0 = deco_rib(s, 0, uA1, false);
        box(mb, r0.u1 - 1.3, r0.u1 - 0.2, -0.55, 0.55, r0.yc - 0.4, r0.yc + 1.1, WL, TR);       // the block on its crown
        box(mb, r0.u1 - 1.4, r0.u1 - 0.1, -0.65, 0.65, r0.yc + 1.1, r0.yc + 1.3, TR, TR);
    }

    // ---- the screen: the rear wall with its raised cross and strips of glass block, fluted piers at its ends ----
    {
        const double ut = uB + 0.3;                                  // the panel's face, behind the piers'
        const Wall ws = {P(ut, hsc, 0), N * -1.0, A * -1.0};         // (seen from the back, x runs from its south end)
        const double lw = 2 * hsc, c = hsc;
        Op ops[6]; int n = 0;
        for (int sd = -1; sd <= 1; sd += 2) for (int j = 0; j < 3; j++) ops[n++] = Op{c + sd * (1.7 + 0.55 * j), 0.28, yP + 0.6, 11.2 - 0.7 * j, OP_FLAT, 1, 0};
        if (near) {
            holed(mb, ws, 0, lw, yP, s.rearH, ops, n, WL);
            for (int i = 0; i < n; i++) { reveal(mb, ws, ops[i], 0, 0.16, scale(WL, 0.9)); glass_block(mb, ws, ops[i].x - 0.14, ops[i].x + 0.14, ops[i].ys, ops[i].yk, 0.16); }
            // the cross, standing out, a ring behind its head
            box(mb, uB, ut, -0.32, 0.32, yP + 0.6, 11.9, TR, TR);
            box(mb, uB, ut, -1.25, 1.25, 10.0, 10.62, TR, TR);
            for (int i = 0; i < 24; i++) {
                const double a0 = 2 * PI * i / 24, a1 = 2 * PI * (i + 1) / 24, r0 = 1.45, r1 = 1.62, yc = 10.31;
                face(mb, ws.W(c + r0 * m_cos(a0), yc + r0 * m_sin(a0), -0.12), ws.W(c + r0 * m_cos(a1), yc + r0 * m_sin(a1), -0.12), ws.W(c + r1 * m_cos(a1), yc + r1 * m_sin(a1), -0.12), ws.W(c + r1 * m_cos(a0), yc + r1 * m_sin(a0), -0.12), TR, ws.n);
            }
            // the incised lines down its edges and a band of fine relief under its coping
            for (int sd = -1; sd <= 1; sd += 2) for (int j = 0; j < 3; j++) { const double xv = c + sd * (hsc - 0.25 - 0.18 * j); face(mb, ws.W(xv - 0.03, yP + 0.4, -0.01), ws.W(xv + 0.03, yP + 0.4, -0.01), ws.W(xv + 0.03, s.rearH - 0.7, -0.01), ws.W(xv - 0.03, s.rearH - 0.7, -0.01), scale(WL, 0.7), ws.n); }
            for (double xv = 0.4; xv < lw - 0.3; xv += 0.5) wbox(mb, ws, xv - 0.14, xv + 0.14, s.rearH - 0.75, s.rearH - 0.5, 0.05, scale(WL, 1.04));
        } else face(mb, ws.W(0, yP), ws.W(lw, yP), ws.W(lw, s.rearH), ws.W(0, s.rearH), WL, ws.n);
        box(mb, ut - 0.1, uA0, -hsc - 0.05, hsc + 0.05, s.rearH - 0.4, s.rearH, TR, TR);         // its coping (the wall's top and back)
        face(mb, P(uA0, -hsc, yP), P(uA0, hsc, yP), P(uA0, hsc, s.rearH - 0.4), P(uA0, -hsc, s.rearH - 0.4), scale(WL, 0.94), A);
        // the piers: fluted on their backs, stepped tops, little hipped caps of tile
        for (int sd = -1; sd <= 1; sd += 2) {
            const double v0 = sd > 0 ? hsc : -hpi, v1 = sd > 0 ? hpi : -hsc, yt = s.rearH - 0.6;
            box(mb, uB, uA0, v0, v1, yP, yt, WL, TR);
            if (near) {
                const Wall wp = {P(uB, v1, 0), N * -1.0, A * -1.0};
                flutes(mb, wp, 0.15, v1 - v0 - 0.15, yP + 0.5, yt - 0.8, 5, WL);
                box(mb, uB - 0.12, uA0 + 0.12, v0 - 0.12, v1 + 0.12, yt - 0.5, yt - 0.25, TR, TR);
            }
            hipcap(mb, uB - 0.15, uA0 + 0.15, v0 - 0.15, v1 + 0.15, yt, 0.55, scale(RF, 1.05));
        }
    }

    // ---- the front block: the rose window in its recess, the portal, the bellcote; the pylons by the nave ----
    {
        const double fH = s.facH, RR = s.roseR + 1.0, yR0 = s.roseY;
        const Wall wf = {P(uF, hp, 0), N * -1.0, A}; const double c = hp, lf = 2 * hp;
        const Op portal = {c, 2.6, DSILL, 5.6, OP_DOOR_FLAT, 1, 0}, rec = {c, 2 * RR, 0, yR0, OP_ROSE, 1, 0}, rose = {c, 2 * s.roseR, 0, yR0, OP_ROSE, 1, 77};
        Op ops[2] = {portal, rec};
        if (near) {
            holed(mb, wf, 0, lf, y0, fH, ops, 2, WL);
            // the recess: its round sides, its back with the rose window, the ring round it lettered, the Evangelists
            reveal(mb, wf, rec, 0, 1.4, scale(WL, 0.95));
            for (int i = 0; i < RK; i++) {
                const double a0 = 2 * PI * i / RK, a1 = 2 * PI * (i + 1) / RK;
                face(mb, wf.W(c + s.roseR * m_cos(a0), yR0 + s.roseR * m_sin(a0), 1.4), wf.W(c + s.roseR * m_cos(a1), yR0 + s.roseR * m_sin(a1), 1.4),
                     wf.W(c + RR * m_cos(a1), yR0 + RR * m_sin(a1), 1.4), wf.W(c + RR * m_cos(a0), yR0 + RR * m_sin(a0), 1.4), scale(WL, 0.9), wf.n);
            }
            reveal(mb, wf, rose, 1.4, 1.75, scale(TR, 0.9));
            glazing(mb, wf, rose, 1.75, LOD == 2, x.pal, TR);
            for (int i = 0; i < 8; i++) {                    // the muntins: bold curving spokes of stone
                const double a = 2 * PI * (i + 0.5) / 8; const double ca = m_cos(a), sa = m_sin(a);
                face(mb, wf.W(c + ca * 0.75 - sa * 0.11, yR0 + sa * 0.75 + ca * 0.11, 1.6), wf.W(c + ca * 0.75 + sa * 0.11, yR0 + sa * 0.75 - ca * 0.11, 1.6),
                     wf.W(c + ca * s.roseR + sa * 0.11, yR0 + sa * s.roseR - ca * 0.11, 1.6), wf.W(c + ca * s.roseR - sa * 0.11, yR0 + sa * s.roseR + ca * 0.11, 1.6), TR, wf.n);
            }
            archivolt(mb, wf, rec, 0.85, 0.14, TR);
            deco_text(mb, wf, c, yR0, RR + 0.24, "MADONNA DELLA STRADA", 0.3, 0.055, scale(TR, 0.6), 0.16);
            for (int k = 0; k < 4; k++) {
                const double a = (k == 0 ? 28 : k == 1 ? 152 : k == 2 ? 208 : 332) * PI / 180;
                evangelist(mb, wf, c + (RR + 0.42) * m_cos(a), yR0 + (RR + 0.42) * m_sin(a), k, TR);
            }
            // the portal: a frame of pink granite, bronze doors in a grid, a stepped canopy over them, fluting either side
            reveal(mb, wf, portal, 0, 0.6, GRANITE);
            face(mb, wf.W(c - 1.3, DSILL, 0.6), wf.W(c + 1.3, DSILL, 0.6), wf.W(c + 1.3, 5.6, 0.6), wf.W(c - 1.3, 5.6, 0.6), BRONZE, wf.n);
            for (int j = 1; j < 6; j++) face(mb, wf.W(c - 1.3, DSILL + j * 0.86 - 0.03, 0.58), wf.W(c + 1.3, DSILL + j * 0.86 - 0.03, 0.58), wf.W(c + 1.3, DSILL + j * 0.86 + 0.03, 0.58), wf.W(c - 1.3, DSILL + j * 0.86 + 0.03, 0.58), scale(BRONZE, 0.6), wf.n);
            for (int j = -2; j <= 2; j++) face(mb, wf.W(c + j * 0.52 - 0.03, DSILL, 0.58), wf.W(c + j * 0.52 + 0.03, DSILL, 0.58), wf.W(c + j * 0.52 + 0.03, 5.6, 0.58), wf.W(c + j * 0.52 - 0.03, 5.6, 0.58), scale(BRONZE, 0.6), wf.n);
            wbox(mb, wf, c - 2.0, c - 1.3, 0, 6.2, 0.22, GRANITE); wbox(mb, wf, c + 1.3, c + 2.0, 0, 6.2, 0.22, GRANITE);
            wbox(mb, wf, c - 2.0, c + 2.0, 5.6, 6.2, 0.22, GRANITE);
            wbox(mb, wf, c - 2.5, c + 2.5, 6.2, 6.5, 0.9, TR); wbox(mb, wf, c - 2.1, c + 2.1, 6.5, 6.8, 0.6, TR);
            for (int sd = -1; sd <= 1; sd += 2) { flutes(mb, wf, c + sd * 2.6 - 0.45, c + sd * 2.6 + 0.45, 0.5, 6.1, 3, WL); flutes(mb, wf, c + sd * 3.75 - 0.55, c + sd * 3.75 + 0.55, 0.5, 6.9, 4, WL); }
            // diamonds up either side of the ring
            for (int sd = -1; sd <= 1; sd += 2) for (int j = 0; j < 5; j++) {
                const double xc = c + sd * (RR + 1.9), yc = 8.0 + j * 1.45;
                V3 a = wf.W(xc, yc - 0.42, -0.07), b = wf.W(xc + 0.28, yc, -0.07), d = wf.W(xc, yc + 0.42, -0.07), e = wf.W(xc - 0.28, yc, -0.07);
                face(mb, a, b, d, e, scale(TR, 1.03), wf.n);
            }
            // the corners: piers standing out, fluted; the parapet and its band
            for (int sd = 0; sd < 2; sd++) { const double xa = sd == 0 ? 0 : lf - 1.1; wbox(mb, wf, xa, xa + 1.1, y0, fH + 0.35, 0.3, scale(WL, 1.03)); Wall wp = wf; wp.o = wf.o - wf.n * 0.3; flutes(mb, wp, xa + 0.15, xa + 0.95, 0.6, fH - 0.4, 3, WL); }
            relief_band(mb, wf, 1.1, lf - 1.1, fH, TR);
            wbox(mb, wf, 0, lf, -x.foot, 0.6, 0.15, scale(TR, 0.92));
        } else face(mb, wf.W(0, y0), wf.W(lf, y0), wf.W(lf, fH), wf.W(0, fH), WL, wf.n);
        // its sides and back over the nave's roof, its top; slit windows in the sides
        for (int sd = -1; sd <= 1; sd += 2) {
            face(mb, P(uFB, sd * hp, y0), P(uFM, sd * hp, y0), P(uFM, sd * hp, yP), P(uFB, sd * hp, yP), WL, N * sd);
            face(mb, P(uFM, sd * hp, y0), P(uF, sd * hp, y0), P(uF, sd * hp, fH), P(uFM, sd * hp, fH), scale(WL, 0.95), N * sd);
            if (near) {
                const Wall wsd = sd > 0 ? Wall{P(uFM, hp, 0), A, N} : Wall{P(uF, -hp, 0), A * -1.0, N * -1.0};
                const double xs = uF - 2.3 - uFM, xx = sd > 0 ? xs : (uF - uFM) - xs;
                face(mb, wsd.W(xx - 0.22, 7.2, -0.01), wsd.W(xx + 0.22, 7.2, -0.01), wsd.W(xx + 0.22, 12.4, -0.01), wsd.W(xx - 0.22, 12.4, -0.01), PANE, wsd.n);
                relief_band(mb, wsd, 0, uF - uFM, fH, TR);
            }
        }
        face(mb, P(uFM, -hp, yC - 0.3), P(uFM, hp, yC - 0.3), P(uFM, hp, fH), P(uFM, -hp, fH), scale(WL, 0.92), A * -1.0);
        face(mb, P(uFM, -hp, fH), P(uF, -hp, fH), P(uF, hp, fH), P(uFM, hp, fH), scale(TR, 0.85), UP);
        // the pylons either side of the nave's end, fluted, lower
        for (int sd = -1; sd <= 1; sd += 2) {
            const double v0 = sd > 0 ? hn - 0.3 : -hp, v1 = sd > 0 ? hp : -hn + 0.3, yt = fH - 1.8;
            box(mb, uFB, uFM, v0, v1, yP, yt, WL, TR);
            if (near) {
                const Wall wp = {P(uFB, v1, 0), N * -1.0, A * -1.0};
                flutes(mb, wp, 0.2, v1 - v0 - 0.2, yP + 0.6, yt - 0.6, 5, WL);
                const Wall wq = sd > 0 ? Wall{P(uFB, hp, 0), A, N} : Wall{P(uFM, -hp, 0), A * -1.0, N * -1.0};
                flutes(mb, wq, 0.2, uFM - uFB - 0.2, yP + 0.6, yt - 0.6, 3, WL);
                box(mb, uFB - 0.1, uFM, v0 - (sd < 0 ? 0.1 : 0), v1 + (sd > 0 ? 0.1 : 0), yt - 0.3, yt, TR, TR);
            }
        }
        // the bellcote on top (no bell hung in it until 2014): an arched opening through, a stepped cap
        {
            const double bu0 = uF - 2.6, bu1 = uF - 0.9, bh = 2.4;
            box(mb, bu0, bu1, -1.45, 1.45, fH, fH + bh, WL, TR);
            box(mb, bu0 - 0.15, bu1 + 0.15, -1.6, 1.6, fH + bh, fH + bh + 0.25, TR, TR);
            box(mb, bu0 + 0.2, bu1 - 0.2, -1.0, 1.0, fH + bh + 0.25, fH + bh + 0.55, TR, TR);
            if (near) for (int e = 0; e < 2; e++) {
                const Wall wb = e == 0 ? Wall{P(bu1, 1.45, 0), N * -1.0, A} : Wall{P(bu0, -1.45, 0), N, A * -1.0};
                const Op ob = {1.45, 1.1, fH + 0.4, fH + 1.45, OP_ROUND, 1, 0};
                double px[AK + 2], py[AK + 2]; const int np = arch(ob, px, py);
                face(mb, wb.W(0.9, fH + 0.4, -0.01), wb.W(2.0, fH + 0.4, -0.01), wb.W(2.0, fH + 1.45, -0.01), wb.W(0.9, fH + 1.45, -0.01), DARK, wb.n);
                for (int i = 0; i + 1 < np; i++) tri(mb, wb.W(1.45, fH + 1.45, -0.01), wb.W(px[i], py[i], -0.01), wb.W(px[i + 1], py[i + 1], -0.01), DARK, wb.n);
            }
        }
        // steps up to the portal: a landing as wide as the doors' frame and its fluting, and flights before it
        box(mb, uF, uF + 1.9, -7.2, 7.2, y0, DSILL, scale(TR, 0.95), TR);
        for (int j = 0; j < 3; j++) box(mb, uF + 1.9, uF + 3.4 - j * 0.5, -3.75, 3.75, y0, DSILL * (j + 1) / 3, scale(TR, 0.95), TR);
    }

    // ---- the bell tower: its shaft fluted east and west, chevrons north and south pierced near the top, a stone cross ----
    if (s.ntw > 0) {
        const double tu = s.tu[0], tv = s.tv[0], hu = s.tw / 2, hv = s.tD / 2, H = s.tH, yS = H * 0.68;
        const double vo = tv < 0 ? 0.8 : -0.8;                       // the upper stage stands back on the outer side
        const double v0 = tv - hv, v1 = tv + hv, w0 = v0 + (vo > 0 ? vo : 0), w1 = v1 + (vo < 0 ? vo : 0);
        box(mb, tu - hu, tu + hu, v0, v1, y0, yS, WL, TR);
        box(mb, tu - hu, tu + hu, w0, w1, yS, H, WL, TR);
        if (near) {
            for (int e = 0; e < 2; e++) {                     // the fluted faces, east and west
                const double ue = e == 0 ? tu + hu : tu - hu;
                const Wall wl = e == 0 ? Wall{P(ue, v1, 0), N * -1.0, A} : Wall{P(ue, v0, 0), N, A * -1.0};
                const double xa = e == 0 ? v1 - w1 : w0 - v0, xb = e == 0 ? v1 - w0 : w1 - v0;
                flutes(mb, wl, 0.2, 2 * hv - 0.2, 0.8, yS - 0.3, 10, WL);
                flutes(mb, wl, xa + 0.2, xb - 0.2, yS + 0.3, H - 0.9, 8, WL);
            }
            for (int e = 0; e < 2; e++) {                     // the plain faces, north and south: a slit window, the chevrons
                const double ve = e == 0 ? w1 : w0;
                const Wall wl = e == 0 ? Wall{P(tu - hu, ve, 0), A, N} : Wall{P(tu + hu, ve, 0), A * -1.0, N * -1.0};
                const double c = hu;
                face(mb, wl.W(c - 0.13, yS + 0.7, -0.01), wl.W(c + 0.13, yS + 0.7, -0.01), wl.W(c + 0.13, H - 6.3, -0.01), wl.W(c - 0.13, H - 6.3, -0.01), PANE, wl.n);
                for (int col = -1; col <= 1; col++) for (int j = 0; j < 5; j++) {
                    const double xc = c + col * 0.95, yc = H - 5.6 + j * 0.92;
                    stroke(mb, wl, xc - 0.32, yc, xc, yc + 0.34, 0.16, 0.01, DARK);
                    stroke(mb, wl, xc, yc + 0.34, xc + 0.32, yc, 0.16, 0.01, DARK);
                }
                box(mb, tu - hu - 0.1, tu + hu + 0.1, (e == 0 ? ve : ve - 0.1), (e == 0 ? ve + 0.1 : ve), yS - 0.35, yS, TR, TR);
            }
        }
        // its top: two steps in, a plinth, the cross
        box(mb, tu - hu - 0.15, tu + hu + 0.15, w0 - 0.15, w1 + 0.15, H - 0.3, H + 0.15, TR, TR);
        box(mb, tu - hu + 0.35, tu + hu - 0.35, w0 + 0.35, w1 - 0.35, H + 0.15, H + 0.6, TR, TR);
        box(mb, tu - hu + 0.8, tu + hu - 0.8, w0 + 0.8, w1 - 0.8, H + 0.6, H + 0.95, TR, TR);
        const double vc = (w0 + w1) / 2, ch = s.topH - 1.55;
        box(mb, tu - 0.45, tu + 0.45, vc - 0.45, vc + 0.45, H + 0.95, H + 1.55, TR, TR);
        box(mb, tu - 0.18, tu + 0.18, vc - 0.18, vc + 0.18, H + 1.55, H + 1.55 + ch, TR, TR);
        box(mb, tu - 0.18, tu + 0.18, vc - 0.85, vc + 0.85, H + 1.55 + ch * 0.62, H + 1.55 + ch * 0.62 + 0.36, TR, TR);
    }

    if (x.in && LOD == 2) deco_inside(x, wN, opp, nop, Pw, uW0, uRd);
}
}   // namespace

void church_model(MeshBuilder& mb, const SkyTier& t, const SkyChurchModel& s, V3 c, bool close, double foot, MeshBuilder* in) {
    (void)t;
    C = c; A = normalize(V3{s.fx, 0, s.fz}); N = cross(A, UP);
    LOD = !close ? 0 : in ? 2 : 1;
    Ctx x = {&s, &mb, in, c3(s.wall), c3(s.trim), c3(s.roof), c3(s.top), c3(s.inWall), 0.8, foot, s.glass, {}, {}, 0, 0, {}, {}};
    if (s.style == CH_DECO) { deco_chapel(x); return; }                          // (a chapel of the 1930s: a model of its own)
    const double uF = s.L / 2, uB = -s.L / 2, hw = s.W / 2, y0 = -foot;
    const bool basil = s.clere > 0, gothic = s.style == CH_GOTHIC;
    const double yTop = basil ? s.eave + s.clere : s.eave;                          // the nave's walls
    const double rhw = basil ? s.naveW / 2 : hw;                                    // the main roof's half width
    const double aisleRise = basil ? (hw - s.naveW / 2) * 0.45 : 0;
    const double yi = (basil ? s.eave : yTop) - 0.6;                                // the inside's walls reach (to the vault or the aisles' ceilings)
    // ---- the side walls, in runs either side of the transept ----
    for (int side = -1; side <= 1; side += 2) {
        double runs[2][2] = {{uB, uF}, {0, 0}}; int nr = 1;
        if (s.trD > 0) { runs[0][1] = s.trU - s.trD / 2; runs[1][0] = s.trU + s.trD / 2; runs[1][1] = uF; nr = 2; }
        for (int r = 0; r < nr; r++) {
            double u0 = runs[r][0], u1 = runs[r][1]; if (u1 - u0 < 0.5) continue;
            // the outer wall (an aisle's in a basilica)
            Wall wl = side > 0 ? Wall{P(u0, hw, 0), A, N} : Wall{P(u0, -hw, 0), A, N * -1.0};
            Op ops[32]; int n = side_windows(s, u0, u1, side, s.sill, s.winH, s.winW, ops, 100 * (side + 2) + r * 40, false);
            for (int i = 0; i < n; i++) ops[i].x -= u0;
            wall_run(x, wl, u1 - u0, y0, s.eave, ops, n, yi);
            side_dressing(x, u0, u1, side, side * hw, s.eave, gothic);
            if (LOD == 2 && x.in && nr == 2) {        // the wall's end through its thickness, where it opens into the transept
                double ue = r == 0 ? u1 : u0;
                face(*x.in, P(ue, side * hw, 0.05), P(ue, side * (hw - x.T), 0.05), P(ue, side * (hw - x.T), yi), P(ue, side * hw, yi), scale(x.inWall, 0.92), A * (r == 0 ? 1.0 : -1.0));
            }
            if (basil) {      // the clerestory over the aisle's roof, and the aisle's roof
                Wall wc = side > 0 ? Wall{P(u0, s.naveW / 2, 0), A, N} : Wall{P(u0, -s.naveW / 2, 0), A, N * -1.0};
                double bt = s.eave + aisleRise + 0.8, top = yTop - 1.2, ww = s.winW;
                Op oc[32]; int nc = 0;
                if (top - bt > ww) {
                    nc = side_windows(s, u0, u1, side, bt, top - bt, ww, oc, 700 + 100 * (side + 2) + r * 40, true);
                    for (int i = 0; i < nc; i++) oc[i].x -= u0;
                }
                wall_run(x, wc, u1 - u0, s.eave + aisleRise - 0.3, yTop, oc, nc, 0, false);
                if (LOD >= 1) box(mb, u0, u1, side > 0 ? s.naveW / 2 : -s.naveW / 2 - 0.4, side > 0 ? s.naveW / 2 + 0.4 : -s.naveW / 2, yTop - 0.5, yTop, x.trim, x.trim);
                face(mb, P(u0 - 0.3, side * (hw + 0.5), s.eave - 0.25), P(u1 + 0.3, side * (hw + 0.5), s.eave - 0.25), P(u1 + 0.3, side * s.naveW / 2, s.eave + aisleRise), P(u0 - 0.3, side * s.naveW / 2, s.eave + aisleRise), scale(x.roof, 0.96), UP + N * side);
                if (gothic && LOD >= 1) for (int i = 0; i < n; i++) {     // flying buttresses from the aisle's buttresses to the clerestory
                    double ub = u0 + ops[i].x + (ops[i].x > 0 ? -ops[i].w / 2 - 1.2 : 0) * 0 + ((uF - uB - 5.5) / (s.bays > 0 ? s.bays : 1)) * 0.5;
                    if (ub < u0 + 0.5 || ub > u1 - 0.5) continue;
                    V3 a = P(ub, side * (hw + 0.5), s.eave + 1.0), b = P(ub, side * s.naveW / 2, yTop - 3.0);
                    face(mb, a - A * 0.3, a + A * 0.3, b + A * 0.3, b - A * 0.3, x.wall, UP + N * side);
                }
            }
        }
    }
    // ---- the front ----
    {
        bool ctower = false;
        for (int k = 0; k < s.ntw; k++) if (s.tu[k] > uF - s.tw && m_abs(s.tv[k]) < 1.0) ctower = true;
        double fw = rhw;
        Op ops[12]; int n = 0;
        // portals: the centre one (on the tower instead where a tower stands there), and two at the sides
        const bool rd = s.style != CH_GOTHIC;
        double pw = m_min(4.0, fw * 0.32);
        if (!ctower && s.portico == 0) ops[n++] = Op{hw, pw, 0, pw * 2.0 + 0.4 - (rd ? pw / 2 : pw * 0.866), rd ? OP_DOOR_ROUND : OP_DOOR_POINTED, 1, 0};
        if (s.portico > 0) ops[n++] = Op{hw, 3.0, 0, 5.5, OP_DOOR_ROUND, 1, 0};
        if (s.portals >= 3) for (int k = -1; k <= 1; k += 2) {
            double xv = hw + k * m_min(hw * 0.62, fw * 0.62 + 1.0);
            bool underTower = false; for (int t2 = 0; t2 < s.ntw; t2++) if (s.tu[t2] > uF - s.tw && m_abs((hw - xv) - s.tv[t2]) < s.tw / 2 + 1.2) underTower = true;
            if (underTower) continue;
            ops[n++] = Op{xv, 2.4, 0, 4.4, rd ? OP_DOOR_ROUND : OP_DOOR_POINTED, 1, 0};
            if (s.portico == 0 && s.eave > 12) { double ww = 2.6, ys = 7.5, top = m_min(s.eave - 1.5, ys + 7.5); ops[n++] = Op{xv, ww, ys, top - (rd ? ww / 2 : ww * 0.866), rd ? OP_ROUND : OP_POINTED, 2, 40 + k}; }
        }
        if (s.roseR > 0 && !ctower) ops[n++] = Op{hw, s.roseR * 2, 0, s.roseY, OP_ROSE, 1, 77};
        else if (!ctower && s.portico == 0 && s.facH > 9) { double ww = m_min(3.4, fw * 0.3), ys = pw * 2.0 + 2.2, top = m_min(s.facH - 1.5, ys + 8); if (top - ys > ww) ops[n++] = Op{hw, ww, ys, top - (rd ? ww / 2 : ww * 0.866), rd ? OP_ROUND : OP_POINTED, 3, 78}; }
        double yf = m_max(s.facH, yTop);
        // the wall: the centre (the nave's front) up to yf, the sides (the aisles' fronts, a hall's corners) to the eaves
        Op oc[12], osd[12]; int nc = 0, ns = 0;
        for (int i = 0; i < n; i++) { if (m_abs(ops[i].x - hw) < fw) oc[nc++] = ops[i]; else osd[ns++] = ops[i]; }
        for (int i = 0; i < nc; i++) oc[i].x -= hw - fw;
        Wall wcen = {P(uF, fw, 0), N * -1.0, A};
        wall_run(x, wcen, 2 * fw, y0, yf, oc, nc, 0, false);
        for (int i = 0; i < n && i < 12; i++) x.front[i] = ops[i];
        x.nFront = n < 12 ? n : 12; x.wFront = Wall{P(uF, hw, 0), N * -1.0, A};
        if (hw - fw > 0.1) {
            Op ol[6], orr[6]; int nl = 0, nrr = 0;
            for (int i = 0; i < ns; i++) { if (osd[i].x < hw) ol[nl++] = osd[i]; else { orr[nrr] = osd[i]; orr[nrr].x -= hw + fw; nrr++; } }
            Wall wlft = {P(uF, hw, 0), N * -1.0, A}, wrt = {P(uF, -fw, 0), N * -1.0, A};
            wall_run(x, wlft, hw - fw, y0, s.eave, ol, nl, 0, false); wall_run(x, wrt, hw - fw, y0, s.eave, orr, nrr, 0, false);
            for (int sd = -1; sd <= 1; sd += 2) tri(mb, P(uF, sd * hw, s.eave), P(uF, sd * fw, s.eave), P(uF, sd * fw, s.eave + aisleRise), x.wall, A);
        }
        // the gable over the front, its coping, a cross on its apex
        double ga = yf + (s.facH > yTop ? s.gable : s.rise);
        tri(mb, P(uF, -fw, yf), P(uF, fw, yf), P(uF, 0, ga), x.wall, A);
        if (LOD >= 1) {
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 a = P(uF + 0.25, sd * (fw + 0.3), yf - 0.2), b = P(uF + 0.25, 0, ga + 0.3);
                face(mb, a, b, b + UP * 0.45, a + UP * 0.45, x.trim, A); face(mb, a - A * 0.6, b - A * 0.6, b, a, x.trim, UP + N * sd);
            }
            if (!ctower) cross_at(mb, uF, 0, ga + 0.3, 2.6);
            if (gothic) for (int sd = -1; sd <= 1; sd += 2) {      // buttresses with pinnacles at the front's corners
                double vb = sd * (fw - 0.5);
                box(mb, uF - 0.5, uF + 1.0, vb - 0.5, vb + 0.5, y0, yf + 1.0, x.wall, x.trim);
                spire(mb, uF + 0.25, vb, 0.6, 4, yf + 1.0, yf + 4.5, x.trim, PI / 4);
            }
            box(mb, uF, uF + 0.4, -hw, hw, -x.foot, 1.0, scale(x.trim, 0.9), x.trim);
            if (s.facH > yTop + 0.5) box(mb, uF - 0.3, uF + 0.35, -fw - 0.2, fw + 0.2, s.facH - 0.6, s.facH, x.trim, x.trim);
            if (s.topKind == CH_ONION && !ctower) {       // a little bellcote on the gable's apex
                prism(mb, uF - 0.6, 0, 0.8, 8, ga, ga + 1.6, x.wall, PI / 8, false);
                double rr[] = {0.9, 0.8, 0.4, 0.05}, yy[] = {ga + 1.6, ga + 2.1, ga + 2.6, ga + 2.9};
                lathe(mb, uF - 0.6, 0, rr, yy, 4, 8, x.top);
            }
        }
        if (s.portico > 0) portico(x);
    }
    // ---- the back: a wall with the apse's arch (the apse closes it), or a rose window ----
    {
        Wall wl = {P(uB, -hw, 0), N, A * -1.0};
        Op ops[4]; int n = 0;
        const double ynave = basil ? yTop - 0.4 : yi;          // the inside's springing over the nave
        if (s.apseR > 0 && LOD == 2) ops[n++] = Op{hw, s.apseR * 2 - 1.6, 0.05, m_min(s.apseH - 0.8, ynave) - (gothic ? (s.apseR * 2 - 1.6) * 0.866 : s.apseR - 0.8) - 0.3, gothic ? OP_DOOR_POINTED : OP_DOOR_ROUND, -1, 0};
        if (s.rearR > 0) ops[n++] = Op{hw, s.rearR * 2, 0, s.rearY, OP_ROSE, 1, 88};
        // (the apse's arch is an opening, not a door: nothing fills it)
        if (LOD == 2 && s.apseR > 0) {
            holed(mb, wl, 0, 2 * hw, y0, yTop, ops, n, x.wall);
            for (int i = 0; i < n; i++) if (ops[i].kind == OP_ROSE) { reveal(mb, wl, ops[i], 0, GLASS_D, x.trim); glazing(mb, wl, ops[i], GLASS_D, true, x.pal, x.trim); archivolt(mb, wl, ops[i], 0.35, 0.08, x.trim); }
        } else wall_run(x, wl, 2 * hw, y0, yTop, ops, n, 0, false);
        for (int i = 0; i < n && i < 4; i++) x.rear[i] = ops[i];
        x.nRear = n < 4 ? n : 4; x.wRear = wl;
        tri(mb, P(uB, -rhw, yTop), P(uB, rhw, yTop), P(uB, 0, yTop + s.rise), x.wall, A * -1.0);
        if (basil) for (int sd = -1; sd <= 1; sd += 2) tri(mb, P(uB, sd * hw, s.eave), P(uB, sd * s.naveW / 2, s.eave), P(uB, sd * s.naveW / 2, s.eave + aisleRise), x.wall, A * -1.0);
    }
    // ---- the roofs ----
    roof_u(x, uB, uF, rhw, yTop, s.rise);
    // ---- the apse: half a polygon of five faces, a window in each, its roof a half cone ----
    if (s.apseR > 0) {
        const int K = 5; const double R = s.apseR, H = s.apseH;
        V3 pts[K + 1];
        for (int i = 0; i <= K; i++) { double f = PI * i / K; pts[i] = P(uB - R * m_sin(f), R * m_cos(f), 0); }
        for (int i = 0; i < K; i++) {
            V3 a = pts[i], b = pts[i + 1]; V3 out = (a + b) * 0.5 - P(uB, 0, 0); out.y = 0; out = normalize(out);
            Wall wl = {a, normalize(b - a), out}; double fw = length(b - a);
            Op e = {fw / 2, m_min(fw * 0.42, s.winW), s.sill + 0.5, m_min(H - 2.0, s.sill + 0.5 + s.winH) - (s.round ? m_min(fw * 0.42, s.winW) / 2 : m_min(fw * 0.42, s.winW) * 0.866), s.round ? OP_ROUND : OP_POINTED, s.lights, 900 + i};
            wall_run(x, wl, fw, y0, H, &e, 1, H - 0.6);
        }
        for (int i = 0; i < K; i++) {
            V3 a = pts[i] + UP * H, b = pts[i + 1] + UP * H; V3 out = (a + b) * 0.5 - P(uB, 0, H); out.y = 0;
            tri(mb, a + normalize(out) * 0.4, b + normalize(out) * 0.4, P(uB, 0, H + R * 0.75), i % 2 ? x.roof : scale(x.roof, 0.95), normalize(out) + UP);
        }
        if (x.in && LOD == 2) {      // inside: its floor raised with the sanctuary, a half dome over it
            MeshBuilder& in2 = *x.in;
            for (int i = 0; i < K; i++) tri(in2, P(uB, 0, 0.75), pts[i] + UP * 0.75 + (P(uB, 0, 0) - pts[i]) * (x.T / R), pts[i + 1] + UP * 0.75 + (P(uB, 0, 0) - pts[i + 1]) * (x.T / R), c3(s.floor), UP);
            for (int i = 0; i < K; i++)
                for (int j = 0; j < 4; j++) {
                    double a0 = PI / 2 * j / 4, a1 = PI / 2 * (j + 1) / 4, rr = R - x.T;
                    V3 d0 = normalize(pts[i] - P(uB, 0, 0)), d1 = normalize(pts[i + 1] - P(uB, 0, 0));
                    V3 p00 = P(uB, 0, H - 0.6) + d0 * (rr * m_cos(a0)) + UP * (rr * m_sin(a0)), p01 = P(uB, 0, H - 0.6) + d1 * (rr * m_cos(a0)) + UP * (rr * m_sin(a0));
                    V3 p10 = P(uB, 0, H - 0.6) + d0 * (rr * m_cos(a1)) + UP * (rr * m_sin(a1)), p11 = P(uB, 0, H - 0.6) + d1 * (rr * m_cos(a1)) + UP * (rr * m_sin(a1));
                    face(in2, p00, p01, p11, p10, j % 2 ? c3(s.ceil) : scale(c3(s.ceil), 0.93), (d0 + d1) * -0.5 - UP * 0.3);
                }
        }
    }
    // ---- the transept: its arms' walls, a great window in each end, the roof across ----
    if (s.trD > 0) {
        const double hd = s.trD / 2, hs = s.trSpan / 2;
        for (int side = -1; side <= 1; side += 2) {
            // the end wall
            Wall we = side > 0 ? Wall{P(s.trU + hd, hs, 0), A * -1.0, N} : Wall{P(s.trU - hd, -hs, 0), A, N * -1.0};
            double ww = m_min(s.trD * 0.36, 5.0), ys = s.sill, top = yTop - 1.5;
            Op e = {hd, ww, ys, top - (s.round ? ww / 2 : ww * 0.866), s.round ? OP_ROUND : OP_POINTED, 3, 950 + side};
            wall_run(x, we, s.trD, y0, yTop, &e, 1, yi);
            tri(mb, P(s.trU - hd, side * hs, yTop), P(s.trU + hd, side * hs, yTop), P(s.trU, side * hs, yTop + s.rise * hd / rhw), x.wall, N * side);
            // the arm's side walls
            for (int e2 = -1; e2 <= 1; e2 += 2) {
                double u = s.trU + e2 * hd;
                Wall ws = e2 > 0 ? (side > 0 ? Wall{P(u, hw, 0), N, A} : Wall{P(u, -hs, 0), N, A}) : (side > 0 ? Wall{P(u, hw, 0), N, A * -1.0} : Wall{P(u, -hs, 0), N, A * -1.0});
                double len = hs - hw; Op o2 = {len / 2, m_min(len * 0.3, s.winW * 1.2), s.sill, s.sill + s.winH - (s.round ? s.winW * 0.6 : s.winW * 1.04), s.round ? OP_ROUND : OP_POINTED, 2, 960 + side * 3 + e2};
                wall_run(x, ws, len, y0, yTop, &o2, len > o2.w + 1.5 ? 1 : 0, yi);
                if (LOD >= 1) box(mb, e2 > 0 ? u : u - 0.45, e2 > 0 ? u + 0.45 : u, side > 0 ? hw : -hs, side > 0 ? hs : -hw, yTop - 0.6, yTop, x.trim, x.trim);
            }
            if (x.in && LOD == 2) {
                MeshBuilder& in2 = *x.in; double T = x.T, v0 = side > 0 ? hw - T : -hs + T, v1 = side > 0 ? hs - T : -hw + T;
                face(in2, P(s.trU - hd + T, v0, 0.05), P(s.trU + hd - T, v0, 0.05), P(s.trU + hd - T, v1, 0.05), P(s.trU - hd + T, v1, 0.05), c3(s.floor), UP);
                // its ceiling, reaching in over the aisles where they cross it as far as the nave's vault
                double vin = s.interior == CH_BASILICA ? s.naveW / 2 - T : hw - T, c0 = side > 0 ? vin : -hs + T, c1 = side > 0 ? hs - T : -vin;
                face(in2, P(s.trU - hd + T, c0, yi), P(s.trU + hd - T, c0, yi), P(s.trU + hd - T, c1, yi), P(s.trU - hd + T, c1, yi), c3(s.ceil), UP * -1.0);
            }
        }
        // its roof over the arms, running into the nave's roof in valleys (from the eaves' corners up to where its ridge meets
        // the nave's slope), so that nothing of it crosses the nave inside
        const double riseT = m_min(s.rise * hd / rhw, s.rise * 0.95), vmeet = rhw * (1 - riseT / s.rise), e = 0.5;
        for (int side = -1; side <= 1; side += 2)
            for (int su = -1; su <= 1; su += 2) {
                double ue = s.trU + su * (hd + e), ye = yTop - e * riseT / hd;
                V3 a0 = P(ue, side * (hs + e), ye), a1 = P(ue, side * rhw, ye), r1 = P(s.trU, side * vmeet, yTop + riseT), r0 = P(s.trU, side * (hs + e), yTop + riseT);
                face(mb, a0, a1, r1, r0, su > 0 ? scale(x.roof, 0.92) : x.roof, UP + A * (su * riseT / hd));
            }
    }
    // ---- an annex ----
    if (s.annex[4] > 0) {
        double u0 = s.annex[0], u1 = s.annex[1], v0 = s.annex[2], v1 = s.annex[3], h = s.annex[4];
        box(mb, u0, u1, v0, v1, y0, h, scale(x.wall, 0.96), x.roof);
        double hv = (v1 - v0) / 2, vc = (v0 + v1) / 2;
        face(mb, P(u0 - 0.3, v0 - 0.3, h), P(u1 + 0.3, v0 - 0.3, h), P(u1 + 0.3, vc, h + hv * 0.6), P(u0 - 0.3, vc, h + hv * 0.6), x.roof, UP - N);
        face(mb, P(u0 - 0.3, v1 + 0.3, h), P(u1 + 0.3, v1 + 0.3, h), P(u1 + 0.3, vc, h + hv * 0.6), P(u0 - 0.3, vc, h + hv * 0.6), scale(x.roof, 0.92), UP + N);
        tri(mb, P(u0, v0, h), P(u0, v1, h), P(u0, vc, h + hv * 0.6), scale(x.wall, 0.96), A * -1.0); tri(mb, P(u1, v0, h), P(u1, v1, h), P(u1, vc, h + hv * 0.6), scale(x.wall, 0.96), A);
        if (LOD >= 1) for (double u = u0 + 2.0; u < u1 - 1.5; u += 3.2)
            for (int r = 0; r < 2; r++) {
                double ya = 2.5 + r * h * 0.45, yb = ya + h * 0.26; double vo = v0 + v1 > 0 ? v1 + 0.05 : v0 - 0.05;
                face(mb, P(u - 0.6, vo, ya), P(u + 0.6, vo, ya), P(u + 0.6, vo, yb), P(u - 0.6, vo, yb), rgb(0.12, 0.14, 0.16, 0.35 + 0.4 * hash2((int)u, r)), N * (v0 + v1 > 0 ? 1.0 : -1.0));
            }
    }
    // ---- towers and the dome ----
    for (int k = 0; k < s.ntw && k < 2; k++) tower(x, s.tu[k], s.tv[k], k);
    if (s.domeR > 0) dome(x, s.domeU, yTop);
    // ---- the inside ----
    if (x.in && LOD == 2) interior(x, uB, uF, hw, yi);
}
