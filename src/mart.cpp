// The Merchandise Mart (1930) and the Auditorium Building (1889) as they stood in June 1950 (MODEL_MART, MODEL_AUDITORIUM),
// each modelled in its own right (a landmark tier of shape "model"; "model" in its record):
//  - The Merchandise Mart (Graham, Anderson, Probst & White, Alfred P. Shaw; opened 5 May 1930), Wells Street to Orleans
//    Street, the river to Kinzie Street; the North Shore's trains ran past its east wall on the 'L' over Wells Street, at
//    its second floor. From Wikipedia's account of the building, the Curt Teich postcards of 1941 by day and by night
//    (Newberry Library) and OpenStreetMap's outline (way 28293211).
//  - The Auditorium Building (Adler & Sullivan, 1887-89; Roosevelt College's since 1946-47), Congress Street from Michigan
//    Avenue to Wabash Avenue, its Wabash front 13 m east of the 'L': from the National Register nominations (1969, 1975),
//    Industrial Chicago (1891), the Historic American Buildings Survey (IL-1007: the east elevation by photogrammetry, 1965,
//    with its heights; the plans and sections of 1963; the photographs of July 1963) and OpenStreetMap's outline (way
//    124873917). Before the arcade of 1952 its Congress front stood closed on the street line.
// Detail is geometry and vertex colour only. Close to, every storey's windows, the piers, belts and cornices; far off the
// masses, banded, with a few lit windows. docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, pier and cornice; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
struct P2 { double u, v; };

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
// a flat plan (star-shaped about its points' mean) at height y: a fan from the middle, facing up (or down)
void poly(MeshBuilder& mb, const P2* p, int n, double y, Col c, bool up = true) {
    double cu = 0, cv = 0; for (int i = 0; i < n; i++) { cu += p[i].u / n; cv += p[i].v / n; }
    for (int i = 0; i < n; i++) { const P2 a = p[i], b = p[(i + 1) % n]; tri(mb, P(cu, cv, y), P(a.u, a.v, y), P(b.u, b.v, y), c, UP * (up ? 1.0 : -1.0)); }
}
// a hipped roof over a convex plan rising from its eaves at y0 (`over` out past the walls) to an apex at y1 over the middle
void pyramid(MeshBuilder& mb, const P2* p, int n, double y0, double y1, double over, Col c) {
    double cu = 0, cv = 0; for (int i = 0; i < n; i++) { cu += p[i].u / n; cv += p[i].v / n; }
    P2 q[16];
    for (int i = 0; i < n && i < 16; i++) { double du = p[i].u - cu, dv = p[i].v - cv, l = m_sqrt(du * du + dv * dv); q[i] = P2{p[i].u + du / l * over, p[i].v + dv / l * over}; }
    const V3 apex = P(cu, cv, y1);
    for (int i = 0; i < n; i++) {
        const P2 a = q[i], b = q[(i + 1) % n]; const V3 out = H((a.u + b.u) / 2 - cu, (a.v + b.v) / 2 - cv);
        tri(mb, P(a.u, a.v, y0), P(b.u, b.v, y0), apex, scale(c, 0.9 + 0.1 * (i % 2)), out + UP * 1.2);
        if (CLOSE) face(mb, P(a.u, a.v, y0), P(b.u, b.v, y0), P(p[(i + 1) % n].u, p[(i + 1) % n].v, y0), P(p[i].u, p[i].v, y0), scale(c, 0.55), UP * -1.0);
    }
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
// A window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark, one by one
Col glass(int i, int j, double share, Col base = Col{28, 32, 36, 255}) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.05 + 0.85 * t) * 255 : 255);
    return c;
}
// a shop's window: lit from dusk, many of them all evening
Col shop(int i, int j) { const double h = hash2(SEED * 31 + i, j * 17 + 5); Col c = scale(Col{34, 33, 30, 255}, 0.9 + 0.3 * h); c.a = (u8)((h < 0.7 ? 0.02 + 0.1 * h : 1.0) * 255); return c; }
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr
// up); far off only the glass, on the unbroken wall (d0: the face stands that far out of the wall's plane)
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col bar, double b = 0.05, double d0 = 0) {
    if (!CLOSE) { rect(mb, w, h.s0, h.s1, h.y0, h.y1, d0 + 0.04, g); return; }
    const double di = d0 - in;
    face(mb, w.W(h.s0, h.y0, di), w.W(h.s1, h.y0, di), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), g, w.n);
    face(mb, w.W(h.s0, h.y0, d0), w.W(h.s0, h.y1, d0), w.W(h.s0, h.y1, di), w.W(h.s0, h.y0, di), scale(wallc, 0.78), w.t);
    face(mb, w.W(h.s1, h.y0, d0), w.W(h.s1, h.y1, d0), w.W(h.s1, h.y1, di), w.W(h.s1, h.y0, di), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(h.s0, h.y1, d0), w.W(h.s1, h.y1, d0), w.W(h.s1, h.y1, di), w.W(h.s0, h.y1, di), scale(wallc, 0.60), UP * -1.0);
    face(mb, w.W(h.s0, h.y0, d0), w.W(h.s1, h.y0, d0), w.W(h.s1, h.y0, di), w.W(h.s0, h.y0, di), scale(wallc, 1.02), UP);
    if (b <= 0) return;
    const double d = di + 0.03;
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
// caller ran up to ys + r: the face's spandrels round the head, the reveals and soffit `in` deep, and what lies behind it (a dark
// void, or glass); far off only the fill on the unbroken face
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
// a band round an arch's head, from radius r0 to r1, d out of the wall (an archivolt)
void arch_band(MeshBuilder& mb, const Wall& w, double sc, double ys, double r0, double r1, double d, Col c, int n = 8) {
    for (int i = 0; i < n; i++) {
        double a0 = PI * (1 - (double)i / n), a1 = PI * (1 - (double)(i + 1) / n);
        face(mb, w.W(sc + r0 * m_cos(a0), ys + r0 * m_sin(a0), d), w.W(sc + r0 * m_cos(a1), ys + r0 * m_sin(a1), d),
             w.W(sc + r1 * m_cos(a1), ys + r1 * m_sin(a1), d), w.W(sc + r1 * m_cos(a0), ys + r1 * m_sin(a0), d), scale(c, 0.97 + 0.06 * (i % 2)), w.n);
    }
}
// glass filling a half round (centre sc, springing ys, radius r) d out of the wall's plane
void half_disc(MeshBuilder& mb, const Wall& w, double sc, double ys, double r, double d, Col c, int n = 8) {
    for (int i = 0; i < n; i++) {
        double a0 = PI * (1 - (double)i / n), a1 = PI * (1 - (double)(i + 1) / n);
        tri(mb, w.W(sc, ys, d), w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), d), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), d), c, w.n);
    }
}

// ---- bands round a plan ----
// a band (a belt course, a cornice) round a closed plan of n points from y0 to y1, standing `out` beyond its walls (mitred at
// the corners): its face, its top and its underside; the runs flagged in `skip` are left out (their ends closed)
void band(MeshBuilder& mb, const P2* p, int n, const bool* skip, double y0, double y1, double out, Col c, bool under = true) {
    P2 q[40];
    for (int i = 0; i < n && i < 40; i++) {
        const P2 a = p[(i + n - 1) % n], b = p[i], d = p[(i + 1) % n];
        double t0u = b.u - a.u, t0v = b.v - a.v, l0 = m_sqrt(t0u * t0u + t0v * t0v), t1u = d.u - b.u, t1v = d.v - b.v, l1 = m_sqrt(t1u * t1u + t1v * t1v);
        // outward normals of the two runs (the plan runs clockwise on the map: out is to the left of the way, (tv, -tu))
        double n0u = t0v / l0, n0v = -t0u / l0, n1u = t1v / l1, n1v = -t1u / l1;
        double mu = n0u + n1u, mv = n0v + n1v, ml = m_sqrt(mu * mu + mv * mv);
        if (ml < 1e-6) { q[i] = P2{b.u + n1u * out, b.v + n1v * out}; continue; }
        mu /= ml; mv /= ml; const double k = out / m_max(0.35, mu * n1u + mv * n1v);
        q[i] = P2{b.u + mu * k, b.v + mv * k};
    }
    for (int i = 0; i < n; i++) {
        if (skip && skip[i]) continue;
        const int j = (i + 1) % n; const P2 a = p[i], b = p[j], qa = q[i], qb = q[j];
        const V3 nn = H(qa.u - a.u + qb.u - b.u, qa.v - a.v + qb.v - b.v);
        face(mb, P(qa.u, qa.v, y0), P(qb.u, qb.v, y0), P(qb.u, qb.v, y1), P(qa.u, qa.v, y1), c, nn);
        face(mb, P(a.u, a.v, y1), P(b.u, b.v, y1), P(qb.u, qb.v, y1), P(qa.u, qa.v, y1), scale(c, 1.05), UP);
        if (under && CLOSE) face(mb, P(a.u, a.v, y0), P(b.u, b.v, y0), P(qb.u, qb.v, y0), P(qa.u, qa.v, y0), scale(c, 0.62), UP * -1.0);
        if (skip && skip[(i + n - 1) % n]) face(mb, P(a.u, a.v, y0), P(qa.u, qa.v, y0), P(qa.u, qa.v, y1), P(a.u, a.v, y1), scale(c, 0.85), H(b.u - a.u, b.v - a.v) * -1.0);
        if (skip && skip[j]) face(mb, P(b.u, b.v, y0), P(qb.u, qb.v, y0), P(qb.u, qb.v, y1), P(b.u, b.v, y1), scale(c, 0.85), H(b.u - a.u, b.v - a.v));
    }
}
// the inner face of a parapet round a closed plan, `in` within its walls, from y0 to y1, and its coping over it out to `out`
void parapet_in(MeshBuilder& mb, const P2* p, int n, double y0, double y1, double in, double out, Col c) {
    for (int i = 0; i < n; i++) {
        const P2 a = p[i], b = p[(i + 1) % n];
        double tu = b.u - a.u, tv = b.v - a.v, l = m_sqrt(tu * tu + tv * tv); if (l < 0.05) continue;
        const double nu = tv / l, nv = -tu / l;            // out
        face(mb, P(a.u - nu * in, a.v - nv * in, y0), P(b.u - nu * in, b.v - nv * in, y0), P(b.u - nu * in, b.v - nv * in, y1), P(a.u - nu * in, a.v - nv * in, y1), scale(c, 0.8), H(-nu, -nv));
        face(mb, P(a.u - nu * in, a.v - nv * in, y1), P(b.u - nu * in, b.v - nv * in, y1), P(b.u + nu * out, b.v + nv * out, y1), P(a.u + nu * out, a.v + nv * out, y1), scale(c, 1.06), UP);
    }
}
}   // namespace

// ============================================================================================================================
// The Merchandise Mart
// ============================================================================================================================
namespace {
// Buff Indiana limestone over a plinth of dark granite; display windows framed in bronze; the pavilions' and the tower's
// hipped roofs green (the postcards of 1941: ASSUMED copper).
const Col M_STONE = K(0.79, 0.76, 0.67), M_PIER = K(0.82, 0.79, 0.70), M_SPAN = K(0.70, 0.67, 0.59), M_GRAN = K(0.30, 0.30, 0.29),
          M_BRONZE = K(0.31, 0.25, 0.16), M_ROOF = K(0.38, 0.49, 0.41), M_TAR = K(0.27, 0.26, 0.25), M_TERRA = K(0.72, 0.56, 0.38),
          M_FEATHER = K(0.55, 0.30, 0.20), M_SASH = K(0.22, 0.22, 0.21), M_BRICK = K(0.62, 0.55, 0.47);
// The storeys: the ground floor's display windows and the second floor (at the 'L' platform's level) under a belt; twelve
// storeys of the shaft; the upper band (a storey, a belt, two storeys of tall openings, a belt, the attic storey) under the
// parapet; the tower's shaft runs on from the base to its crown, two storeys over that, under a hipped roof. The heights
// are the lidar survey's of 2022 (Illinois State Geological Survey, Cook County surface model) over the street at Wells and
// Kinzie Streets (184.9 m): the main roof 73.1 m (18 storeys of 3.6 m; the model had 79 m, from the postcards' proportions),
// the pavilions' roofs 77 to 80.6 m, the tower's eaves 97 to 98 m and its roof's apex 107.4 m (the cited 340 ft, 103.6 m, lies
// between: from which level it was taken is not known). [ESTIMATED: the storeys' division within those heights]
const double MB_PL = 0.6, MG1 = 6.6, MG2 = 11.0, MBELT = 11.8, MFL = 3.62;
const int MNSH = 12;
const double MSH1 = MBELT + MNSH * MFL;                                       // 55.2: the shaft's top
const double MU0 = MSH1 + 0.8, MU1 = MU0 + 3.6, MU2 = MU1 + 0.6, MU3 = MU2 + 7.2, MU4 = MU3 + 0.6, MU5 = MU4 + 3.6, MTOP = MU5 + 1.8;   // 56.0 .. 73.4
const double MT_CR = 89.8, MT_TOP = 97.6, MT_PAR = 98.5, MT_APEX = 107.4;      // the tower: its crown's belt, its roof's eaves and apex
const double PR = 0.42, GIN = 0.22, PW = 0.95;               // the piers: how far they stand out of the spandrels, the glass behind
                                                             // them; their width
const double M_SHARE = 0.22;                                 // of the windows lit in the evening
int MSEQ = 0;

// The plan (OpenStreetMap's outline on the street grid, metres east and south of the record's place), clockwise as the map
// shows it from the north-west pavilion: Kinzie Street's front (v = -49.2), Wells Street's (u = 110.7), the river front
// (v = 49.1, the entrance bay under the tower 1.35 m out, the south-east pavilion 1.2 m), the Orleans front a diagonal bent
// at v = 16; chamfered corners at the north-east, south-east and north-west. Each run is a ribbon front (MR), a corner
// pavilion's face (MV), the tower's front (MT) or a short return (MJ).
enum { MR, MV, MT, MJ };
const int MN = 26;
const P2 M_PTS[MN] = {
    {-104.4, -49.2}, {-95.6, -49.2}, {96.9, -49.2}, {105.7, -49.2}, {110.7, -44.2}, {110.7, -35.4}, {110.7, 36.3}, {110.7, 45.1},
    {105.5, 50.3}, {96.7, 50.3}, {96.7, 49.1}, {30.7, 49.1}, {30.7, 50.45}, {8.6, 50.45}, {8.6, 49.1}, {-55.4, 49.1}, {-55.4, 49.55},
    {-64.2, 49.55}, {-68.46, 41.85}, {-79.45, 21.99}, {-82.6, 16.3}, {-85.55, 10.51}, {-108.89, -35.3}, {-109.6, -36.7}, {-109.7, -44.05}, {-104.4, -49.2}};
const int M_KIND[MN] = {MV, MR, MV, MV, MV, MR, MV, MV, MV, MJ, MR, MJ, MT, MJ, MR, MJ, MV, MV, MR, MV, MV, MR, MV, MV, MV, MV};
// (the last point repeats the first: the plan is closed by the run from the 25th point)
const int MNP = MN - 1;
// the corner pavilions over the roof: their plans (the outer faces on the outline), and whether a southern one (taller)
struct Pav { P2 p[6]; int n; bool south; };
const Pav M_PAVS[5] = {
    {{{96.7, 50.3}, {105.5, 50.3}, {110.7, 45.1}, {110.7, 36.3}, {96.7, 36.3}}, 5, true},                         // south-east
    {{{96.9, -49.2}, {105.7, -49.2}, {110.7, -44.2}, {110.7, -35.4}, {96.9, -35.4}}, 5, false},                   // north-east
    {{{-104.4, -49.2}, {-95.6, -49.2}, {-95.6, -35.3}, {-108.89, -35.3}, {-109.6, -36.7}, {-109.7, -44.05}}, 6, false},   // north-west
    {{{-55.4, 49.55}, {-55.4, 36.04}, {-57.96, 36.04}, {-68.46, 41.85}, {-64.2, 49.55}}, 5, true},                // south-west
    {{{-79.45, 21.99}, {-68.89, 16.29}, {-74.99, 4.81}, {-85.55, 10.51}, {-82.6, 16.3}}, 5, true}};               // on the Orleans front's bend
// the tower: its south face on the outline (the entrance bay); 22 m wide and about 43 m deep: the lidar survey has its roof
// from u = 8.8 to 32.2 and from v = 6.8 to 46.8, the hipped roof's apex at v = 29 (the model had it square, 22 m deep)
const double MTW = 8.6, MTE = 30.7, MTS = 50.45, MTN = 7.0;

Wall m_wall(int i) { const P2 a = M_PTS[i], b = M_PTS[i + 1]; return wall_out(a.u, a.v, b.u, b.v, b.v - a.v, -(b.u - a.u)); }
// Floodlit after dark, by the skyline's rule (a tower the research says was floodlit at some time is lit, 1950 not verified):
// the record's note, from Wikipedia, "the central and corner towers, along with the columns between each window on the
// setbacks, bathed nightly in an upwardly focused white light" (the postcard of 1941 by night shows the upper band, the
// pavilions and the tower so). Those faces come on as the skyline's floodlit tops do, once it is properly dark (a lamp's
// threshold of 150: src/skyline.cpp, gfx.h); the windows in them keep their own.
Col FL(Col c) { c.a = 150; return c; }

// between two piers (s from a to b), from y0 to y1: the glass of each opening (ys[2k] to ys[2k + 1]) GIN behind the spandrels'
// face, the spandrels between them PR behind the piers' fronts, the sills and heads; a sash bar up the middle of each window
void m_column(MeshBuilder& mb, const Wall& w, double a, double b, double y0, double y1, const double* ys, int n, int id, double share, Col span, bool bar = true) {
    const double ds = -PR, dg = -PR - GIN;
    double y = y0;
    for (int k = 0; k < n; k++) {
        const double g0 = ys[2 * k], g1 = ys[2 * k + 1];
        if (g0 > y + 1e-6) rect(mb, w, a, b, y, g0, ds, span);
        rect(mb, w, a, b, g0, g1, dg, glass(id, k, share));
        face(mb, w.W(a, g0, ds), w.W(b, g0, ds), w.W(b, g0, dg), w.W(a, g0, dg), scale(span, 1.08), UP);
        face(mb, w.W(a, g1, ds), w.W(b, g1, ds), w.W(b, g1, dg), w.W(a, g1, dg), scale(span, 0.62), UP * -1.0);
        if (bar && CLOSE) rect(mb, w, (a + b) / 2 - 0.05, (a + b) / 2 + 0.05, g0, g1, dg + 0.03, M_SASH);
        y = g1;
    }
    if (y1 > y + 1e-6) rect(mb, w, a, b, y, y1, ds, span);
}
// the piers of a front from s0 to s1 in nb bays, from y0 to y1 (the end ones half as wide: the next run's wall meets them)
void m_piers(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, double y0, double y1, Col c) {
    const double bw = (s1 - s0) / nb;
    for (int i = 0; i <= nb; i++) {
        const double s = s0 + i * bw, a = i == 0 ? s : s - PW / 2, b = i == nb ? s : s + PW / 2;
        block(mb, w, a, b, y0, y1, -PR - GIN, 0, c, false);
    }
}
// the base of a run in nb bays: the granite plinth, the ground floor's display windows framed in bronze between the piers,
// the second floor's windows (lit from dusk: the shops and showrooms), up to the belt
void m_base(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, int id, double ptop = MG2) {
    const double bw = (s1 - s0) / nb;
    block(mb, w, s0, s1, FY, MB_PL, -PR, 0.06, M_GRAN, false);
    if (!CLOSE) { rect(mb, w, s0, s1, MB_PL, MG2, 0, scale(M_STONE, 0.72)); return; }
    m_piers(mb, w, s0, s1, nb, MB_PL, ptop, M_PIER);
    for (int i = 0; i < nb; i++) {
        const double a = s0 + i * bw + (i == 0 ? PW / 2 : PW / 2), b = s0 + (i + 1) * bw - PW / 2;
        const double dg = -PR - GIN - 0.1;
        rect(mb, w, a, b, MB_PL, MB_PL + 0.35, -PR, M_BRONZE);                                    // the bronze sill
        face(mb, w.W(a, MB_PL + 0.35, -PR), w.W(b, MB_PL + 0.35, -PR), w.W(b, MB_PL + 0.35, dg), w.W(a, MB_PL + 0.35, dg), scale(M_BRONZE, 1.2), UP);
        rect(mb, w, a, b, MB_PL + 0.35, 4.75, dg, shop(id, i));                                   // the display window
        rect(mb, w, a, b, 4.75, 5.45, dg + 0.04, M_BRONZE);                                       // its transom of bronze
        rect(mb, w, a + 0.06, b - 0.06, 4.85, 5.35, dg + 0.06, shop(id + 7, i));
        rect(mb, w, (a + b) / 2 - 0.06, (a + b) / 2 + 0.06, MB_PL + 0.35, 4.75, dg + 0.03, M_BRONZE);
        face(mb, w.W(a, 5.45, -PR), w.W(b, 5.45, -PR), w.W(b, 5.45, dg), w.W(a, 5.45, dg), scale(M_STONE, 0.6), UP * -1.0);
        rect(mb, w, a, b, 5.45, MG1 + 0.55, -PR, M_SPAN);
        const double ys[2] = {MG1 + 0.55, MG2 - 0.4};
        m_column(mb, w, a, b, MG1 + 0.55, MG2, ys, 1, id * 3 + i * 7 + 1, 0.3, M_SPAN);
    }
}
// a ribbon front from s0 to s1: its piers and, between them, the shaft's storeys from y0 (nfl of them), up to y1
void m_shaft(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, double y0, int nfl, double y1, int id, bool bars = false, bool piers = true, bool lit = false) {
    const double bw = (s1 - s0) / nb;
    if (!CLOSE) {
        rect(mb, w, s0, s1, y0, y1, 0, lit ? FL(scale(M_STONE, 0.80)) : scale(M_STONE, 0.80));
        for (int i = 1; i < nb; i += 6) for (int k = 1; k + 3 < nfl; k += 5)
            rect(mb, w, s0 + (i + 1.2) * bw, s0 + (i + 1.8) * bw, y0 + (k + 1.2) * MFL, y0 + (k + 1.8) * MFL, 0.05, glass(id * 5 + i, k, M_SHARE * 1.6));
        return;
    }
    if (piers) m_piers(mb, w, s0, s1, nb, y0, y1, lit ? FL(M_PIER) : M_PIER);
    double ys[2 * 24]; const int n = nfl < 24 ? nfl : 24;
    for (int k = 0; k < n; k++) { ys[2 * k] = y0 + k * MFL + 0.85; ys[2 * k + 1] = y0 + k * MFL + 3.35; }
    for (int i = 0; i < nb; i++) m_column(mb, w, s0 + i * bw + PW / 2, s0 + (i + 1) * bw - PW / 2, y0, y1, ys, n, id * 101 + i, M_SHARE, lit ? FL(M_SPAN) : M_SPAN, bars);
}
// the upper band of a ribbon front: a storey, the two storeys of tall openings, the attic storey, between the piers
void m_upper(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb, int id) {
    const double bw = (s1 - s0) / nb;
    if (!CLOSE) { rect(mb, w, s0, s1, MU0, MU5, 0, FL(M_STONE)); rect(mb, w, s0, s1, MU2 + 0.4, MU3 - 0.4, 0.05, scale(M_STONE, 0.55)); return; }
    m_piers(mb, w, s0, s1, nb, MU0, MU5, FL(M_PIER));
    const double y15[2] = {MU0 + 0.7, MU1 - 0.35}, y1617[4] = {MU2 + 0.35, MU2 + 3.55, MU2 + 4.25, MU3 - 0.45}, y18[2] = {MU4 + 0.55, MU5 - 0.5};
    for (int i = 0; i < nb; i++) {
        const double a = s0 + i * bw + PW / 2, b = s0 + (i + 1) * bw - PW / 2;
        m_column(mb, w, a, b, MU0, MU1, y15, 1, id * 103 + i, M_SHARE, FL(M_STONE));
        m_column(mb, w, a, b, MU1, MU2, y15, 0, 0, 0, FL(M_STONE));                                    // (behind the belt)
        m_column(mb, w, a, b, MU2, MU3, y1617, 2, id * 107 + i, M_SHARE, FL(scale(M_SPAN, 0.8)), false);
        rect(mb, w, a + 0.15, b - 0.15, MU2 + 3.6, MU2 + 4.2, -PR + 0.03, scale(M_BRONZE, 1.4));    // a panel between the storeys
        m_column(mb, w, a, b, MU3, MU4, y15, 0, 0, 0, FL(M_STONE));                                    // (behind the belt)
        m_column(mb, w, a, b, MU4, MU5, y18, 1, id * 109 + i, M_SHARE, FL(M_STONE));
    }
}
// the parapet of a run over the attic: its face, small square openings over each bay, and the cornice under it
void m_parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, int nb) {
    rect(mb, w, s0, s1, MU5, MTOP, 0, FL(M_STONE));
    if (!CLOSE || nb <= 0) return;
    const double bw = (s1 - s0) / nb;
    for (int i = 0; i < nb; i++) { const double s = s0 + (i + 0.5) * bw; rect(mb, w, s - 0.22, s + 0.22, MU5 + 0.75, MU5 + 1.2, 0.02, scale(M_STONE, 0.45)); }
}
// a corner pavilion's face on the outline: plain stone from the base's belt to the parapet, ncol columns of windows in it
void m_plain(MeshBuilder& mb, const Wall& w, double s0, double s1, int ncol, int id) {
    if (!CLOSE) { rect(mb, w, s0, s1, MBELT, MU0, 0, M_STONE); rect(mb, w, s0, s1, MU0, MTOP, 0, FL(M_STONE)); return; }
    double ws[4]; for (int c = 0; c < ncol && c < 4; c++) ws[c] = s0 + (s1 - s0) * (c + 0.5) / ncol;
    const double hw = 0.62;
    Hole h[96]; int nh = 0;
    for (int k = 0; k < MNSH; k++) for (int c = 0; c < ncol; c++) h[nh++] = Hole{ws[c] - hw, ws[c] + hw, MBELT + k * MFL + 0.85, MBELT + k * MFL + 3.35};
    const double up[8] = {MU0 + 0.7, MU1 - 0.35, MU2 + 0.35, MU2 + 3.55, MU2 + 4.25, MU3 - 0.45, MU4 + 0.55, MU5 - 0.5};
    for (int k = 0; k < 4; k++) for (int c = 0; c < ncol; c++) h[nh++] = Hole{ws[c] - hw, ws[c] + hw, up[2 * k], up[2 * k + 1]};
    holed(mb, w, s0, s1, MBELT, MU0, h, nh, M_STONE);
    holed(mb, w, s0, s1, MU0, MU5, h, nh, FL(M_STONE));
    for (int i = 0; i < nh; i++) window(mb, w, h[i], 0.28, 1, 1, glass(id * 211 + i, i / 7, M_SHARE), h[i].y0 > MU0 ? FL(M_STONE) : M_STONE, M_SASH, 0.05);
    rect(mb, w, s0, s1, MU5, MTOP, 0, FL(M_STONE));
}
// The main entrance in the middle of the river front, at the tower's foot: a deep portal two storeys high, its glass screen over
// bronze doors, between raised panels with the Mart's medallions (Wikipedia: "Deeply recessed portals occur between raised
// panels, and are adorned with medallions featuring the interlocked initials of the Merchandise Mart")
void m_portal(MeshBuilder& mb, const Wall& w, double s0, double s1) {
    const double sc = (s0 + s1) / 2, hw = 3.6, ph = 10.2, in = 1.6;
    block(mb, w, s0, s1, FY, MB_PL, -0.3, 0.06, M_GRAN, false);
    const Hole hp{sc - hw, sc + hw, MB_PL, ph};
    holed(mb, w, s0, s1, MB_PL, MBELT, &hp, 1, M_STONE);
    if (!CLOSE) { rect(mb, w, sc - hw, sc + hw, MB_PL, ph, 0.04, rgb(0.20, 0.18, 0.15, 0.0)); return; }
    const double di = -in;
    face(mb, w.W(sc - hw, MB_PL, 0), w.W(sc - hw, ph, 0), w.W(sc - hw, ph, di), w.W(sc - hw, MB_PL, di), scale(M_STONE, 0.8), w.t);
    face(mb, w.W(sc + hw, MB_PL, 0), w.W(sc + hw, ph, 0), w.W(sc + hw, ph, di), w.W(sc + hw, MB_PL, di), scale(M_STONE, 0.8), w.t * -1.0);
    face(mb, w.W(sc - hw, ph, 0), w.W(sc + hw, ph, 0), w.W(sc + hw, ph, di), w.W(sc - hw, ph, di), scale(M_STONE, 0.55), UP * -1.0);
    face(mb, w.W(sc - hw, MB_PL, 0), w.W(sc + hw, MB_PL, 0), w.W(sc + hw, MB_PL, di), w.W(sc - hw, MB_PL, di), scale(M_GRAN, 1.3), UP);
    // the glass screen (the lobby's light behind it after dark) in bronze, over the doors
    rect(mb, w, sc - hw, sc + hw, MB_PL, ph, di, rgb(0.22, 0.20, 0.16, 0.0));
    for (int k = 1; k < 6; k++) { const double s = sc - hw + 2 * hw * k / 6; rect(mb, w, s - 0.07, s + 0.07, MB_PL, ph, di + 0.04, M_BRONZE); }
    for (int k = 1; k < 5; k++) { const double y = 3.4 + (ph - 3.4) * k / 5; rect(mb, w, sc - hw, sc + hw, y - 0.06, y + 0.06, di + 0.04, M_BRONZE); }
    rect(mb, w, sc - hw, sc + hw, 3.3, 3.55, di + 0.05, M_BRONZE);
    for (int k = 0; k < 4; k++) { const double s = sc - hw + 0.4 + (2 * hw - 0.8) * (k + 0.5) / 4; rect(mb, w, s - 0.7, s + 0.7, MB_PL, 3.3, di + 0.06, scale(M_BRONZE, 1.15)); }
    // the raised panels either side, a round medallion in each
    for (int e = -1; e <= 1; e += 2) {
        const double pc = sc + e * (hw + 2.6);
        block(mb, w, pc - 1.4, pc + 1.4, MB_PL + 0.6, MBELT - 0.9, 0, 0.18, scale(M_STONE, 1.03), false);
        const double my = 7.6, r = 0.7;
        for (int k = 0; k < 10; k++) {
            const double a0 = 2 * PI * k / 10, a1 = 2 * PI * (k + 1) / 10;
            tri(mb, w.W(pc, my, 0.26), w.W(pc + r * m_cos(a0), my + r * m_sin(a0), 0.26), w.W(pc + r * m_cos(a1), my + r * m_sin(a1), 0.26), scale(M_BRONZE, 1.5), w.n);
        }
        rect(mb, w, pc - 0.3, pc + 0.3, my - 0.08, my + 0.08, 0.27, scale(M_STONE, 0.6));
    }
}
// One of the fifty-six terra-cotta heads of Indian chiefs round the tower's crown (Wikipedia: "Three and a half feet wide by
// seven feet tall"; removed 1961): a face under a war bonnet, its feathers fanned out, in relief on the frieze
void m_chief(MeshBuilder& mb, const Wall& w, double s, double y0) {
    const double fw = 0.5, fy = y0 + 0.2;
    block(mb, w, s - 0.32, s + 0.32, y0, y0 + 0.55, 0, 0.22, FL(scale(M_TERRA, 0.9)), false);       // the shoulders
    block(mb, w, s - fw / 2, s + fw / 2, fy + 0.35, fy + 1.15, 0, 0.30, FL(M_TERRA), false);         // the face
    rect(mb, w, s - 0.17, s + 0.17, fy + 0.78, fy + 0.86, 0.31, FL(scale(M_TERRA, 0.55)));           // brows
    const int nf = 7; const double R = 0.62, cy = fy + 1.05;
    for (int k = 0; k < nf; k++) {
        const double a0 = PI * (0.08 + 0.84 * k / nf), a1 = PI * (0.08 + 0.84 * (k + 1) / nf);
        tri(mb, w.W(s, cy, 0.2), w.W(s + R * m_cos(a0), cy + R * m_sin(a0) * 1.25, 0.2), w.W(s + R * m_cos(a1), cy + R * m_sin(a1) * 1.25, 0.2), k % 2 ? FL(M_FEATHER) : FL(scale(M_TERRA, 1.08)), w.n);
    }
}

void mart(MeshBuilder& mb) {
    MSEQ = 0;
    // ---- the fronts round the plan ----
    for (int i = 0; i < MNP; i++) {
        const Wall w = m_wall(i); const int kind = M_KIND[i]; const double L = w.len;
        if (kind == MJ) {                                     // a short return at a jog: plain stone the height of the base, belts over it
            rect(mb, w, 0, L, FY, MTOP, 0, M_STONE);
            continue;
        }
        if (kind == MT) {                                     // the tower's front: the portal; the shaft from the base's belt to the crown
            m_portal(mb, w, 0, L);
            continue;
        }
        const int nb = (int)m_max(1.0, m_floor(L / 3.0 + 0.5)), id = 17 + i * 13;
        m_base(mb, w, 0, L, kind == MV ? (int)m_max(2.0, m_floor(L / 3.0 + 0.5)) : nb, id, kind == MR ? MSH1 : MG2);
        if (CLOSE) { rect(mb, w, 0, L, MG2, MBELT, -0.05, M_STONE); rect(mb, w, 0, L, MSH1, MU0, -0.05, M_STONE); }     // (behind the belts)
        if (kind == MR) {
            m_shaft(mb, w, 0, L, nb, MBELT, MNSH, MSH1, id, i == 5 || i == 10 || i == 14, false);      // (sash bars on Wells Street and the river)
            m_upper(mb, w, 0, L, nb, id);
            m_parapet(mb, w, 0, L, nb);
        } else {
            m_plain(mb, w, 0, L, L > 8 ? 2 : 1, id);
            m_parapet(mb, w, 0, L, 0);
        }
    }
    // ---- belts and cornices round the plan (the tower's front runs on through them) ----
    bool skipT[MN] = {false};
    for (int i = 0; i < MNP; i++) skipT[i] = M_KIND[i] == MT;
    band(mb, M_PTS, MNP, nullptr, MG2, MBELT, 0.28, M_STONE);                          // the base's belt
    if (CLOSE) {
        band(mb, M_PTS, MNP, skipT, MSH1, MU0, 0.22, M_STONE);
        band(mb, M_PTS, MNP, skipT, MU1, MU2, 0.18, FL(M_STONE));
        band(mb, M_PTS, MNP, skipT, MU3, MU4, 0.18, FL(M_STONE));
        band(mb, M_PTS, MNP, skipT, MTOP - 0.25, MTOP, 0.12, FL(scale(M_STONE, 1.04)));     // the coping
        parapet_in(mb, M_PTS, MNP, MU5 - 0.4, MTOP, 0.45, 0.12, M_STONE);
    }
    band(mb, M_PTS, MNP, skipT, MU5, MU5 + 0.55, 0.5, FL(M_STONE));                     // the cornice under the parapet
    poly(mb, M_PTS, MNP, MU5 - 0.4, M_TAR);
    // a long penthouse over the middle of the roof [ASSUMED: a raised roof there casts a long shadow on the air photograph of
    // 1938, and one shows over the roof beside the tower on the postcards], and the elevators' penthouses
    box(mb, -46, 58, 4, 13, MU5 - 0.5, MU5 + 5.0, M_BRICK, M_TAR);
    box(mb, -20, -8, -30, -22, MU5 - 0.5, MU5 + 4.0, M_BRICK, M_TAR);
    box(mb, 40, 52, -30, -22, MU5 - 0.5, MU5 + 4.0, M_BRICK, M_TAR);
    // ---- the corner pavilions over the roof: a storey, a cornice, a low hipped roof (the lidar survey: their roofs from 77.4
    // to 80.6 m at the north-west, south-east and south-west alike, 4 to 7.5 m over the main roof; the model had two storeys
    // and roofs to 90 and 93 m) ----
    for (int k = 0; k < 5; k++) {
        const Pav& pv = M_PAVS[k]; const double top = MTOP + 3.8, rise = 3.4;
        for (int i = 0; i < pv.n; i++) {
            const P2 a = pv.p[i], b = pv.p[(i + 1) % pv.n];
            double cu = 0, cv = 0; for (int j = 0; j < pv.n; j++) { cu += pv.p[j].u / pv.n; cv += pv.p[j].v / pv.n; }
            const double mu = (a.u + b.u) / 2 - cu, mv = (a.v + b.v) / 2 - cv;
            const Wall w = wall_out(a.u, a.v, b.u, b.v, mu, mv);
            if (w.len < 0.5) continue;
            const double y0 = MU5 - 0.4;
            const int nw = w.len > 7.5 ? 2 : 1;
            Hole h[8]; int nh = 0;
            for (int c = 0; c < nw; c++) { const double s = w.len * (c + 0.5) / nw; h[nh++] = Hole{s - 0.55, s + 0.55, MTOP + 0.6, MTOP + 2.8}; }
            holed(mb, w, 0, w.len, y0, top, h, nh, FL(M_STONE));
            if (CLOSE) for (int j = 0; j < nh; j++) window(mb, w, h[j], 0.25, 1, 1, glass(800 + k * 31 + i * 5 + j, j, 0.3), FL(M_STONE), M_SASH, 0.04);
            if (CLOSE) block(mb, w, -0.3, w.len + 0.3, top - 0.6, top, 0, 0.45, FL(M_STONE));
        }
        pyramid(mb, pv.p, pv.n, top, top + rise, 0.55, M_ROOF);
    }
    // ---- the tower over the roof: its sides and back from the roof, its front on from the shaft; the crown and its chiefs ----
    {
        const P2 T[4] = {{MTW, MTN}, {MTE, MTN}, {MTE, MTS}, {MTW, MTS}};
        for (int i = 0; i < 4; i++) {
            const P2 a = T[i], b = T[(i + 1) % 4];
            const Wall w = wall_out(a.u, a.v, b.u, b.v, (a.u + b.u) / 2 - (MTW + MTE) / 2, (a.v + b.v) / 2 - (MTN + MTS) / 2);
            const bool front = i == 2, deep = i == 1 || i == 3;                       // (the east and west faces are the long ones)
            const int nb = deep ? 16 : 8, id = 600 + i * 7;
            if (front) {                                                              // from the base's belt up the whole front: lit from the setback
                m_shaft(mb, w, 0, w.len, nb, MBELT, MNSH, MSH1, id, true);
                m_shaft(mb, w, 0, w.len, nb, MSH1, 21 - MNSH, MT_CR, id + 3, true, true, true);
            } else {
                const double y0 = MU5 - 0.4, f0 = MBELT + 17 * MFL;                  // the storeys over the roof: 73.3 on
                rect(mb, w, 0, w.len, y0, f0, -PR, FL(M_STONE));
                m_shaft(mb, w, 0, w.len, nb, f0, 4, MT_CR, id, false, true, true);
                if (CLOSE) m_piers(mb, w, 0, w.len, nb, y0, f0, FL(M_PIER));
            }
            // the crown: a belt, a storey of windows, the frieze of the chiefs' heads, the parapet
            const double cs = 1.6;                                                     // the crown stands back from the corners
            if (CLOSE) block(mb, w, -0.4, w.len + 0.4, MT_CR, MT_CR + 0.7, 0, 0.35, FL(M_STONE));
            else rect(mb, w, 0, w.len, MT_CR, MT_CR + 0.7, 0.2, FL(M_STONE));
            const Wall wc{w.W(0, 0, -0.6), w.t, w.n, w.len};
            Hole h[16]; int nh = 0; const int ncw = deep ? 13 : 7, nch = deep ? 18 : 10;      // (the 56 chiefs: ten to a short face, eighteen to a long one)
            for (int j = 0; j < ncw; j++) { const double s = cs + (w.len - 2 * cs) * (j + 0.5) / ncw; h[nh++] = Hole{s - 0.6, s + 0.6, MT_CR + 1.3, MT_CR + 3.4}; }
            holed(mb, wc, cs, w.len - cs, MT_CR + 0.7, MT_TOP, h, nh, FL(M_STONE));
            if (CLOSE) for (int j = 0; j < nh; j++) window(mb, wc, h[j], 0.3, 1, 1, glass(700 + i * 11 + j, j, 0.35), FL(M_STONE), M_SASH, 0.05);
            if (CLOSE) {
                block(mb, wc, cs, w.len - cs, MT_CR + 4.0, MT_CR + 4.35, 0, 0.2, FL(M_STONE));
                for (int j = 0; j < nch; j++) m_chief(mb, wc, cs + 0.3 + (w.len - 2 * cs - 0.6) * (j + 0.5) / nch, MT_CR + 4.5);
                block(mb, wc, cs - 0.2, w.len - cs + 0.2, MT_TOP - 0.2, MT_PAR, 0, 0.4, FL(M_STONE));
            } else rect(mb, wc, cs, w.len - cs, MT_TOP - 0.2, MT_PAR, 0.3, FL(M_STONE));
            // the chamfer at the corner after this face, from the crown's belt up
            const P2 c0 = {b.u + (a.u - b.u) / w.len * cs, b.v + (a.v - b.v) / w.len * cs};
            const P2 nxt = T[(i + 2) % 4]; const double l2 = m_sqrt((nxt.u - b.u) * (nxt.u - b.u) + (nxt.v - b.v) * (nxt.v - b.v));
            const P2 c1 = {b.u + (nxt.u - b.u) / l2 * cs, b.v + (nxt.v - b.v) / l2 * cs};
            const V3 out = H((c0.u + c1.u) / 2 - (MTW + MTE) / 2, (c0.v + c1.v) / 2 - (MTN + MTS) / 2);
            face(mb, P(c0.u, c0.v, MT_CR + 0.7) + w.n * -0.6, P(c1.u, c1.v, MT_CR + 0.7) + w.n * -0.6 * 0, P(c1.u, c1.v, MT_PAR), P(c0.u, c0.v, MT_PAR), FL(scale(M_STONE, 0.92)), out);
            // the corner below the crown: the tower's edge from the roof to the crown's belt
            if (CLOSE && !front) block(mb, w, -0.6, 0.6, MU5 - 0.4, MT_CR, 0, 0.25, FL(M_PIER), false);
        }
        // the crown's roof: a hipped roof of eight sides over the chamfered plan [ASSUMED copper, as the pavilions']
        const double cs = 1.6, in = 0.6;
        const P2 R[8] = {{MTW + in + cs, MTN + in}, {MTE - in - cs, MTN + in}, {MTE - in, MTN + in + cs}, {MTE - in, MTS - in - cs},
                         {MTE - in - cs, MTS - in}, {MTW + in + cs, MTS - in}, {MTW + in, MTS - in - cs}, {MTW + in, MTN + in + cs}};
        poly(mb, R, 8, MT_TOP, M_TAR);
        pyramid(mb, R, 8, MT_PAR, MT_APEX, 0.45, M_ROOF);
        // the front's corner piers, the portal's frame of the tower's base up past the roof
        if (CLOSE) {
            const Wall wf = m_wall(12);
            block(mb, wf, -0.2, 1.4, MB_PL, MSH1, 0, 0.3, M_PIER, false); block(mb, wf, -0.2, 1.4, MSH1, MT_CR, 0, 0.3, FL(M_PIER), false);
            block(mb, wf, wf.len - 1.4, wf.len + 0.2, MB_PL, MSH1, 0, 0.3, M_PIER, false); block(mb, wf, wf.len - 1.4, wf.len + 0.2, MSH1, MT_CR, 0, 0.3, FL(M_PIER), false);
        }
    }
}
}   // namespace

// ============================================================================================================================
// The Auditorium Building
// ============================================================================================================================
namespace {
// Rock-faced dark grey granite on the first two storeys, a lighter granite on the third, buff Bedford limestone above (the
// limestone darkened by 1950's soot [ASSUMED]); the windows' frames dark.
const Col A_GRAN = K(0.36, 0.35, 0.34), A_GRAN3 = K(0.52, 0.51, 0.48), A_LIME = K(0.66, 0.62, 0.53), A_LIME2 = K(0.60, 0.56, 0.48),
          A_DARK = K(0.33, 0.31, 0.28), A_FRAME = K(0.15, 0.16, 0.15), A_BRICK = K(0.52, 0.41, 0.33), A_TAR = K(0.25, 0.24, 0.23),
          A_SKY = K(0.30, 0.33, 0.33), A_COL = K(0.42, 0.40, 0.39);
// The heights from HABS's photogrammetric east elevation (June 1965): the second storey at 20.25 ft, the third at 39.29 ft,
// the base's cornice at 52.37 ft; the arcade's head [ESTIMATED 30.5 m]; the eighth and ninth storeys to 127.2 ft; the
// cornice 141.15 to 143.95 ft; the tower's cornice at 222.76 ft and its top at 238.29 ft.
const double A_G1 = 6.17, A_G2 = 11.98, A_G3 = 15.96, A_AR = 30.5, A_CAP = 38.77, A_COR = 43.02, A_TOP = 43.88;
const double A_TCOR = 67.9, A_TTOP = 72.63;
const double A_IN = 0.42;                // how deep the arcade's openings are
const double A_SHARE = 0.5;              // of the windows lit in the evening: Roosevelt College's evening classes
// The plan (OpenStreetMap's outline on the grid, metres east and south of the record's place): Wabash Avenue's front at
// u = -55.2, Michigan Avenue's at 54.1 (its middle six bays, the hotel's entrance, 1.7 m out at the ground), Congress
// Street's at v = 27.9; behind, the line of the north walls (v = -20.4; the hotel's at -28.85, east of u = 2.8). The tower on
// the Congress front, 70 by 41 ft (Industrial Chicago, which has it "in the center" of that front; it is not: the lidar
// survey of 2022 (Illinois State Geological Survey) has its roof from u = -36.2 to -15.5, over the theatre's entrance a third
// of the way along from Wabash Avenue, and the stage house east of the middle).
const double AW = -55.2, AE = 54.1, AS = 27.9, AN = -20.4, ANH = -28.85, ANX = 2.8, AE2 = 47.7, ANE = -23.9;
const double ATW = -36.6, ATE = -15.25, ATN = AS - 12.5;

// one bay of the fourth to the seventh storeys: an arch over the bay, two windows to a storey within it, the seventh's under the
// half round (its "wide mullions"), dark spandrels between the storeys, an archivolt round the head
void a_arcade(MeshBuilder& mb, const Wall& w, double sc, double ow, int id) {
    const double r = ow / 2, y0 = A_G3 + 0.4, ys = A_AR - 0.45 - r;
    arch_in(mb, w, sc, r, y0, ys, A_IN, A_LIME, A_DARK, 10);
    const double fl = (ys + r * 0.3 - y0) / 4, d = -A_IN + 0.03;
    if (!CLOSE) {
        for (int f = 1; f < 3; f++) rect(mb, w, sc - r + 0.2, sc - 0.2, y0 + f * fl + 0.55, y0 + (f + 1) * fl - 0.25, 0.06, glass(id * 4 + f, f, A_SHARE));
        return;
    }
    for (int f = 0; f < 4; f++) {
        const double g0 = y0 + f * fl + 0.55, g1 = f == 3 ? ys : y0 + (f + 1) * fl - 0.25;
        for (int e = 0; e < 2; e++) {
            const double a = e ? sc + 0.14 : sc - r + 0.12, b = e ? sc + r - 0.12 : sc - 0.14;
            rect(mb, w, a, b, g0, g1, d, glass(id * 4 + f, e, A_SHARE));
        }
    }
    if (!CLOSE) return;
    half_disc(mb, w, sc, ys, r - 0.12, d, glass(id * 4 + 3, 2, A_SHARE), 10);
    rect(mb, w, sc - 0.14, sc + 0.14, y0, ys + r - 0.1, d + 0.02, A_LIME2);                         // the mullion up the middle
    for (int e = -1; e <= 1; e += 2) {                                                              // the head's wide mullions
        const double a = PI / 2 + e * 0.62;
        face(mb, w.W(sc + e * 0.12, ys, d + 0.02), w.W(sc + e * 0.30, ys, d + 0.02), w.W(sc + (r - 0.1) * m_cos(a) + e * 0.1, ys + (r - 0.1) * m_sin(a), d + 0.02),
             w.W(sc + (r - 0.1) * m_cos(a) - e * 0.05, ys + (r - 0.1) * m_sin(a), d + 0.02), A_LIME2, w.n);
    }
    for (int f = 1; f < 4; f++) rect(mb, w, sc - r, sc + r, y0 + f * fl - 0.25, y0 + f * fl + 0.55, d + 0.01, scale(A_DARK, 1.1));
    arch_band(mb, w, sc, ys, r, r + 0.32, 0.05, A_LIME2, 10);
}
// one bay of the eighth and ninth storeys: two arches, each two storeys high
void a_double(MeshBuilder& mb, const Wall& w, double sc, double bw, int id) {
    const double r = m_min(0.8, bw * 0.16), y0 = A_AR + 0.75, ys = A_CAP - 0.55 - r;
    if (!CLOSE) { rect(mb, w, sc - bw * 0.36, sc + bw * 0.36, y0, ys + r * 0.7, 0.04, glass(id * 2, 8, A_SHARE)); return; }
    for (int e = -1; e <= 1; e += 2) {
        const double c = sc + e * bw * 0.235;
        arch_in(mb, w, c, r, y0, ys, 0.32, A_LIME, A_DARK, 8);
        rect(mb, w, c - r + 0.06, c + r - 0.06, y0 + 0.2, (y0 + ys) / 2 - 0.35, -0.29, glass(id * 2 + (e > 0), 8, A_SHARE));
        rect(mb, w, c - r + 0.06, c + r - 0.06, (y0 + ys) / 2 + 0.35, ys, -0.29, glass(id * 2 + (e > 0), 9, A_SHARE));
        if (CLOSE) half_disc(mb, w, c, ys, r - 0.06, -0.29, glass(id * 2 + (e > 0), 9, A_SHARE), 8);
    }
}
// one bay of the tenth storey: a window of three lights between colonnettes (Industrial Chicago: the first storey's columns and
// lintels repeated "on a lighter scale, in the last story")
void a_tenth(MeshBuilder& mb, const Wall& w, double sc, double bw, int id) {
    const double hw = bw * 0.36, y0 = A_CAP + 0.75, y1 = A_COR - 0.75;
    if (!CLOSE) { rect(mb, w, sc - hw, sc + hw, y0, y1, 0.04, glass(id, 10, A_SHARE)); return; }
    for (int k = 0; k < 3; k++) {
        const double a = sc - hw + 2 * hw * k / 3 + (k ? 0.12 : 0), b = sc - hw + 2 * hw * (k + 1) / 3 - (k < 2 ? 0.12 : 0);
        rect(mb, w, a, b, y0, y1, -0.3, glass(id, 10 + k, A_SHARE));
    }
    if (!CLOSE) return;
    face(mb, w.W(sc - hw, y0, 0), w.W(sc - hw, y1, 0), w.W(sc - hw, y1, -0.3), w.W(sc - hw, y0, -0.3), scale(A_LIME, 0.78), w.t);
    face(mb, w.W(sc + hw, y0, 0), w.W(sc + hw, y1, 0), w.W(sc + hw, y1, -0.3), w.W(sc + hw, y0, -0.3), scale(A_LIME, 0.78), w.t * -1.0);
    face(mb, w.W(sc - hw, y1, 0), w.W(sc + hw, y1, 0), w.W(sc + hw, y1, -0.3), w.W(sc - hw, y1, -0.3), scale(A_LIME, 0.6), UP * -1.0);
    face(mb, w.W(sc - hw, y0, 0), w.W(sc + hw, y0, 0), w.W(sc + hw, y0, -0.3), w.W(sc - hw, y0, -0.3), scale(A_LIME, 1.04), UP);
    for (int k = 1; k < 3; k++) { const double x = sc - hw + 2 * hw * k / 3; block(mb, w, x - 0.13, x + 0.13, y0, y1, -0.3, -0.02, A_LIME2, false); }
}
// the base's rock-faced coursing: shallow channels across the granite between the openings
void a_courses(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const Hole* h, int nh, Col c) {
    if (!CLOSE) return;
    for (double y = y0 + 0.62; y < y1 - 0.2; y += 0.62) {
        double iv[64][2]; int k = 0;
        for (int i = 0; i < nh && k < 64; i++) if (y > h[i].y0 - 0.05 && y < h[i].y1 + 0.05) { iv[k][0] = h[i].s0; iv[k][1] = h[i].s1; k++; }
        for (int i = 1; i < k; i++) for (int j = i; j > 0 && iv[j][0] < iv[j - 1][0]; j--) { double t0 = iv[j][0], t1 = iv[j][1]; iv[j][0] = iv[j - 1][0]; iv[j][1] = iv[j - 1][1]; iv[j - 1][0] = t0; iv[j - 1][1] = t1; }
        double x = s0;
        for (int i = 0; i <= k; i++) {
            const double e = i < k ? iv[i][0] - 0.06 : s1;
            if (e - x > 0.2) rect(mb, w, x, e, y - 0.035, y + 0.035, 0.012, scale(c, 0.72));
            if (i < k) x = m_max(x, iv[i][1] + 0.06);
        }
    }
}
// Ground-storey treatments: shop fronts (Wabash Avenue, and Congress Street's fronts before the arcade of 1952: the National
// Register: "This cut out shops, a bar and some of the theater lobby"); the hotel's entrance (Michigan Avenue)
enum { AG_SHOPS, AG_CLOSED, AG_HOTEL };
// One street front from s = 0 to its length: nb bays of width bw from s = sb (a corner pier before them), the base, the arcade,
// the eighth and ninth storeys, the tenth, the cornice. `gk`: the ground storey; `door`: a bay whose ground storey is a doorway
void a_front(MeshBuilder& mb, const Wall& w, double sb, int nb, double bw, int gk, int door, int id, bool corner0 = true, bool corner1 = true) {
    const double L = w.len;
    // ---- the base: the ground storey and the second in dark granite, the third in lighter granite, the base's cornice ----
    Hole hg[24]; int ng = 0; Hole h2[48]; int n2 = 0; Hole h3[48]; int n3 = 0;
    for (int i = 0; i < nb && ng < 24; i++) {
        const double sc = sb + (i + 0.5) * bw;
        if (gk == AG_HOTEL && i >= 2 && i <= 7) continue;                     // the porch and its loggia (below)
        const double hw = i == door ? 1.25 : bw * 0.34;
        hg[ng++] = Hole{sc - hw, sc + hw, i == door ? 0.0 : 0.75, A_G1 - 1.05};
        for (int e = -1; e <= 1; e += 2) {
            h2[n2++] = Hole{sc + e * bw * 0.2 - 0.62, sc + e * bw * 0.2 + 0.62, A_G1 + 0.85, A_G2 - 1.0};
            h3[n3++] = Hole{sc + e * bw * 0.2 - 0.6, sc + e * bw * 0.2 + 0.6, A_G2 + 0.65, A_G3 - 0.8};
        }
    }
    if (gk == AG_HOTEL) for (int i = 2; i <= 7; i++) {                         // over the porch only the third storey's windows
        const double sc = sb + (i + 0.5) * bw;
        for (int e = -1; e <= 1; e += 2) h3[n3++] = Hole{sc + e * bw * 0.2 - 0.6, sc + e * bw * 0.2 + 0.6, A_G2 + 0.65, A_G3 - 0.8};
    }
    holed(mb, w, 0, L, FY, A_G1, hg, ng, A_GRAN);
    if (gk == AG_HOTEL) {                                                      // (the porch's own wall stands in front, below)
        Hole hp{sb + 2 * bw, sb + 8 * bw, A_G1, A_G2};
        Hole hh[48]; int nn = 0; hh[nn++] = hp; for (int i = 0; i < n2; i++) hh[nn++] = h2[i];
        holed(mb, w, 0, L, A_G1, A_G2, hh, nn, A_GRAN);
    } else holed(mb, w, 0, L, A_G1, A_G2, h2, n2, A_GRAN);
    holed(mb, w, 0, L, A_G2, A_G3, h3, n3, A_GRAN3);
    for (int i = 0; i < ng; i++) {
        const bool dr = hg[i].y0 < 0.1;
        window(mb, w, hg[i], dr ? 0.9 : 0.45, dr ? 2 : 3, 1, dr ? rgb(0.20, 0.17, 0.13, 0.0) : gk == AG_SHOPS || gk == AG_CLOSED ? shop(id, i) : glass(id, i, 0.6), A_GRAN, A_FRAME, 0.07);
        if (CLOSE) block(mb, w, hg[i].s0 - 0.25, hg[i].s1 + 0.25, hg[i].y1, hg[i].y1 + 0.75, 0, 0.12, scale(A_GRAN, 1.12), false);     // the lintel
        if (CLOSE && !dr) rect(mb, w, hg[i].s0, hg[i].s1, hg[i].y1 - 0.75, hg[i].y1 - 0.68, -0.4, A_FRAME);                            // the transom bar
    }
    if (CLOSE) for (int i = 0; i < n2; i++) window(mb, w, h2[i], 0.4, 2, 1, glass(id * 3 + 1, i, A_SHARE), A_GRAN, A_FRAME, 0.05);
    if (CLOSE) for (int i = 0; i < n3; i++) window(mb, w, h3[i], 0.35, 2, 1, glass(id * 3 + 2, i, A_SHARE), A_GRAN3, A_FRAME, 0.05);
    a_courses(mb, w, 0, L, 0.0, A_G2, hg, ng, A_GRAN);
    if (CLOSE) {
        Hole hb[48]; int nbh = 0; for (int i = 0; i < n2; i++) hb[nbh++] = h2[i];
        a_courses(mb, w, 0, L, A_G1, A_G2, hb, nbh, A_GRAN);
        a_courses(mb, w, 0, L, A_G2, A_G3, h3, n3, A_GRAN3);
        block(mb, w, -0.05, L + 0.05, A_G1 - 0.3, A_G1, 0, 0.18, A_GRAN);
        block(mb, w, -0.05, L + 0.05, A_G2 - 0.25, A_G2, 0, 0.14, A_GRAN3);
    }
    block(mb, w, corner0 ? -0.35 : 0, corner1 ? L + 0.35 : L, A_G3, A_G3 + 0.45, 0, 0.35, A_LIME);              // the base's cornice
    // ---- the upper storeys: limestone, holes for the arcade, the eighth and ninth storeys' arches, the tenth's windows ----
    Hole hu[96]; int nu = 0;
    for (int i = 0; i < nb; i++) {
        const double sc = sb + (i + 0.5) * bw, ow = bw - 1.35, r = ow / 2, ys = A_AR - 0.45 - r;
        hu[nu++] = Hole{sc - r, sc + r, A_G3 + 0.4, ys + r};
        const double r2 = m_min(0.8, bw * 0.16), ys2 = A_CAP - 0.55 - r2;
        for (int e = -1; e <= 1; e += 2) hu[nu++] = Hole{sc + e * bw * 0.235 - r2, sc + e * bw * 0.235 + r2, A_AR + 0.75, ys2 + r2};
        hu[nu++] = Hole{sc - bw * 0.36, sc + bw * 0.36, A_CAP + 0.75, A_COR - 0.75};
    }
    holed(mb, w, 0, L, A_G3 + 0.45, A_COR, hu, nu, A_LIME);
    for (int i = 0; i < nb; i++) {
        const double sc = sb + (i + 0.5) * bw;
        a_arcade(mb, w, sc, bw - 1.35, id * 50 + i);
        a_double(mb, w, sc, bw, id * 60 + i);
        a_tenth(mb, w, sc, bw, id * 70 + i);
        if (CLOSE && i > 0) block(mb, w, sb + i * bw - 0.42, sb + i * bw + 0.42, A_G3 + 0.45, A_AR - 0.45, 0, 0.16, A_LIME2, false);   // the arcade's pilasters
    }
    if (CLOSE) {
        block(mb, w, -0.1, L + 0.1, A_AR - 0.45, A_AR + 0.2, 0, 0.22, A_LIME2);                       // the arcade's belt
        block(mb, w, -0.1, L + 0.1, A_CAP - 0.35, A_CAP + 0.25, 0, 0.18, A_LIME2);                    // the sill course of the tenth
    }
    // ---- the cornice ----
    block(mb, w, corner0 ? -0.9 : 0, corner1 ? L + 0.9 : L, A_COR, A_TOP, 0, 0.9, A_LIME);
    if (CLOSE) block(mb, w, -0.4, L + 0.4, A_COR - 0.5, A_COR, 0, 0.35, A_LIME2);
    rect(mb, w, 0, L, A_TOP, A_TOP + 0.6, 0, A_LIME);                                                  // the parapet over it
}
// the Michigan Avenue porch: the hotel's entrance by three arches, the loggia over them between monolithic columns (glazed by
// 1950 [ASSUMED]), the balcony on its roof ("The grand balcony on the east front": Industrial Chicago)
void a_porch(MeshBuilder& mb, const Wall& w, double s0, double s1, double dp) {
    const Wall wp{w.W(0, 0, dp), w.t, w.n, w.len};
    const double L = s1 - s0;
    // the porch's sides
    for (int e = 0; e < 2; e++) {
        const double s = e ? s1 : s0; const V3 nn = w.t * (e ? 1.0 : -1.0);
        face(mb, w.W(s, FY, 0), w.W(s, FY, dp), w.W(s, A_G2, dp), w.W(s, A_G2, 0), scale(A_GRAN, 0.85), nn);
    }
    // the ground storey: three arches, the college's doors in them (lit after dark)
    Hole ha[3]; double ac[3];
    for (int k = 0; k < 3; k++) { ac[k] = s0 + L * (k + 0.5) / 3; ha[k] = Hole{ac[k] - 3.4, ac[k] + 3.4, 0.0, 2.6 + 3.4}; }
    holed(mb, wp, s0, s1, FY, A_G1, ha, 3, A_GRAN);
    for (int k = 0; k < 3; k++) {
        arch_in(mb, wp, ac[k], 3.4, 0.0, 2.6, 1.2, A_GRAN, rgb(0.24, 0.21, 0.16, 0.0), 10);
        if (CLOSE) {
            arch_band(mb, wp, ac[k], 2.6, 3.4, 4.1, 0.08, scale(A_GRAN, 1.1), 10);
            for (int j = 0; j < 3; j++) { const double s = ac[k] - 2.4 + 2.4 * j; rect(mb, wp, s - 0.75, s + 0.75, 0.0, 2.8, -1.15, scale(A_FRAME, 1.4)); }
        }
    }
    a_courses(mb, wp, s0, s1, 0.0, A_G1, ha, 3, A_GRAN);
    // the loggia: six openings between square end piers and monolithic columns, under a lintel
    if (CLOSE) block(mb, wp, s0, s1, A_G1 - 0.35, A_G1 + 0.3, -dp, 0.15, A_GRAN);
    const double y0 = A_G1 + 0.3, y1 = A_G2 - 1.1;
    for (int k = 0; k < 6; k++) {
        const double a = s0 + L * k / 6 + (k == 0 ? 1.1 : 0.32), b = s0 + L * (k + 1) / 6 - (k == 5 ? 1.1 : 0.32);
        rect(mb, wp, a, b, y0, y1, -1.0, glass(5000 + k, 2, 0.7));
        if (CLOSE) { rect(mb, wp, a, b, y0 + (y1 - y0) * 0.72 - 0.05, y0 + (y1 - y0) * 0.72 + 0.05, -0.97, A_FRAME); for (int j = 1; j < 3; j++) { const double x = a + (b - a) * j / 3; rect(mb, wp, x - 0.04, x + 0.04, y0, y1, -0.97, A_FRAME); } }
    }
    if (CLOSE) {
        block(mb, wp, s0, s0 + 1.1, y0, y1, -1.0, 0, A_GRAN, false); block(mb, wp, s1 - 1.1, s1, y0, y1, -1.0, 0, A_GRAN, false);
        for (int k = 1; k < 6; k++) { const double s = s0 + L * k / 6; block(mb, wp, s - 0.32, s + 0.32, y0, y1, -0.75, -0.11, A_COL, false); }
        face(mb, wp.W(s0, y1, 0), wp.W(s1, y1, 0), wp.W(s1, y1, -1.0), wp.W(s0, y1, -1.0), scale(A_GRAN, 0.6), UP * -1.0);
    } else rect(mb, wp, s0, s1, y0, y1, 0.02, scale(A_GRAN, 0.6));
    rect(mb, wp, s0, s1, y1, A_G2, 0, A_GRAN);
    if (CLOSE) block(mb, wp, s0 - 0.1, s1 + 0.1, A_G2 - 0.3, A_G2, 0, 0.25, A_GRAN3);
    // its roof, the balcony: the floor, a balustrade along its edge
    face(mb, w.W(s0, A_G2, 0), w.W(s1, A_G2, 0), w.W(s1, A_G2, dp), w.W(s0, A_G2, dp), scale(A_GRAN3, 0.9), UP);
    if (CLOSE) {
        block(mb, wp, s0, s1, A_G2, A_G2 + 0.2, -0.3, 0, A_GRAN3, false);
        rect(mb, wp, s0, s1, A_G2 + 0.2, A_G2 + 0.85, -0.15, scale(A_GRAN3, 0.55));
        block(mb, wp, s0, s1, A_G2 + 0.85, A_G2 + 1.0, -0.32, 0.02, A_GRAN3, false);
        for (int k = 0; k <= 6; k++) { const double s = s0 + L * k / 6; block(mb, wp, m_max(s0, s - 0.3), m_min(s1, s + 0.3), A_G2, A_G2 + 1.1, -0.34, 0.04, A_GRAN3, false); }
    }
}
// The tower's face on Congress Street under the cornice: the three arches into the theatre, two storeys high (closed since
// 1941: dark), the entresol over them ("the peculiar entresol over the Congress street entrance": Industrial Chicago), and the
// tower's storeys over that in bays of its own [ESTIMATED: the arcade's order, four bays]
void a_tower_base(MeshBuilder& mb, const Wall& w, double s0, double s1, int id) {
    const double L = s1 - s0, ys = A_G1 + 2.4;
    Hole ha[3]; double ac[3]; const double r = L / 3 / 2 - 0.65;
    for (int k = 0; k < 3; k++) { ac[k] = s0 + L * (k + 0.5) / 3; ha[k] = Hole{ac[k] - r, ac[k] + r, 0.0, ys + r}; }
    holed(mb, w, s0, s1, FY, A_G2, ha, 3, A_GRAN);
    for (int k = 0; k < 3; k++) {
        arch_in(mb, w, ac[k], r, 0.0, ys, 1.4, A_GRAN, K(0.10, 0.10, 0.10), 10);
        if (CLOSE) {
            arch_band(mb, w, ac[k], ys, r, r + 0.75, 0.1, scale(A_GRAN, 1.12), 10);
            rect(mb, w, ac[k] - r, ac[k] + r, 3.2, 3.4, -1.35, A_FRAME);
            for (int j = 1; j < 4; j++) { const double s = ac[k] - r + 2 * r * j / 4; rect(mb, w, s - 0.05, s + 0.05, 0.0, ys + r * 0.9, -1.35, A_FRAME); }
        }
    }
    a_courses(mb, w, s0, s1, 0.0, A_G2, ha, 3, A_GRAN);
    // the entresol: a row of small windows in the dark granite
    Hole he[8]; int ne = 0;
    for (int k = 0; k < 8; k++) { const double s = s0 + L * (k + 0.5) / 8; he[ne++] = Hole{s - 0.7, s + 0.7, A_G2 + 0.7, A_G3 - 0.9}; }
    holed(mb, w, s0, s1, A_G2, A_G3, he, ne, A_GRAN);
    if (CLOSE) for (int k = 0; k < ne; k++) window(mb, w, he[k], 0.35, 2, 1, glass(id + 3, k, 0.15), A_GRAN, A_FRAME, 0.05);
    block(mb, w, s0 - 0.35, s1 + 0.35, A_G3, A_G3 + 0.45, 0, 0.35, A_LIME);
}
// the tower over the roof: on each face its arches (three on the long faces, one on the short), a belt, the attic colonnade (a
// loggia: "the tower, with its attic colonnade, more Egyptian than Doric": Industrial Chicago), the cornice on corbels, the
// parapet; and the small windowless penthouse on its roof (Wikipedia)
void a_tower(MeshBuilder& mb) {
    const P2 T[4] = {{ATW, ATN}, {ATE, ATN}, {ATE, AS}, {ATW, AS}};
    const double ya = 45.6, ysp = 56.6, yb1 = 59.4, yb2 = 60.2, yl0 = 60.9, yl1 = 66.6;
    for (int i = 0; i < 4; i++) {
        const P2 a = T[i], b = T[(i + 1) % 4];
        const Wall w = wall_out(a.u, a.v, b.u, b.v, (a.u + b.u) / 2 - (ATW + ATE) / 2, (a.v + b.v) / 2 - (ATN + AS) / 2);
        const double L = w.len; const bool longf = L > 15; const int na = longf ? 3 : 1;
        const double ow = longf ? 4.4 : 5.0, r = ow / 2;
        Hole h[3]; double ac[3];
        for (int k = 0; k < na; k++) { ac[k] = L * (k + 0.5) / na; h[k] = Hole{ac[k] - r, ac[k] + r, ya, ysp + r}; }
        const double base = i == 2 ? A_TOP + 0.6 : (i == 0 ? A_TOP - 8.0 : A_TOP - 0.5);      // (the back over the theatre's roof)
        holed(mb, w, 0, L, base, yb1, h, na, A_LIME);
        for (int k = 0; k < na; k++) {
            arch_in(mb, w, ac[k], r, ya, ysp, 0.5, A_LIME, A_DARK, 10);
            if (CLOSE) for (int f = 0; f < 3; f++) {
                const double g0 = ya + 0.5 + f * 3.7, g1 = f == 2 ? ysp : g0 + 2.6;
                for (int e = 0; e < 2; e++) rect(mb, w, e ? ac[k] + 0.12 : ac[k] - r + 0.12, e ? ac[k] + r - 0.12 : ac[k] - 0.12, g0, g1, -0.47, glass(9000 + i * 31 + k * 7 + f, e, 0.45));
            }
            if (CLOSE) {
                half_disc(mb, w, ac[k], ysp, r - 0.12, -0.47, glass(9100 + i * 31 + k, 3, 0.45), 10);
                arch_band(mb, w, ac[k], ysp, r, r + 0.35, 0.05, A_LIME2, 10);
                rect(mb, w, ac[k] - 0.12, ac[k] + 0.12, ya, ysp + r - 0.1, -0.45, A_LIME2);
            }
        }
        if (CLOSE) {
            block(mb, w, -0.4, 1.3, base, yb1, 0, 0.3, A_LIME, false); block(mb, w, L - 1.3, L + 0.4, base, yb1, 0, 0.3, A_LIME, false);   // the corner piers
            block(mb, w, -0.45, L + 0.45, yb1, yb2, 0, 0.4, A_LIME2);
        } else rect(mb, w, 0, L, yb1, yb2, 0.2, A_LIME2);
        // the loggia: columns before a dark gallery
        const int no = longf ? 7 : 4; const double pw = longf ? 0.75 : 0.8, ew = longf ? 1.0 : 1.2;
        rect(mb, w, 0, L, yb2, yl0, 0, A_LIME);
        const Hole hl{ew, L - ew, yl0, yl1};
        holed(mb, w, 0, L, yl0, yl1, &hl, 1, A_LIME);
        if (CLOSE) {
            rect(mb, w, ew, L - ew, yl0, yl1, -1.5, K(0.12, 0.11, 0.10));
            face(mb, w.W(ew, yl1, 0), w.W(L - ew, yl1, 0), w.W(L - ew, yl1, -1.5), w.W(ew, yl1, -1.5), scale(A_LIME, 0.5), UP * -1.0);
            face(mb, w.W(ew, yl0, 0), w.W(L - ew, yl0, 0), w.W(L - ew, yl0, -1.5), w.W(ew, yl0, -1.5), scale(A_LIME, 0.9), UP);
            for (int e = 0; e < 2; e++) { const double s = e ? L - ew : ew; face(mb, w.W(s, yl0, 0), w.W(s, yl1, 0), w.W(s, yl1, -1.5), w.W(s, yl0, -1.5), scale(A_LIME, 0.75), w.t * (e ? -1.0 : 1.0)); }
            for (int k = 1; k < no; k++) {
                const double s = ew + (L - 2 * ew) * k / no;
                block(mb, w, s - pw / 2, s + pw / 2, yl0, yl1 - 0.7, -0.9, -0.1, A_LIME2, false);
                block(mb, w, s - pw / 2 - 0.12, s + pw / 2 + 0.12, yl1 - 0.7, yl1, -0.95, -0.05, A_LIME, false);       // its capital
            }
        } else rect(mb, w, ew, L - ew, yl0, yl1, 0.03, K(0.14, 0.13, 0.12));
        // the lintel, a band of small windows, the corbelled cornice, the parapet
        Hole hs[12]; int nsw = 0;
        for (int k = 0; k < (longf ? 9 : 5); k++) { const double s = 1.2 + (L - 2.4) * (k + 0.5) / (longf ? 9 : 5); hs[nsw++] = Hole{s - 0.45, s + 0.45, yl1 + 0.75, A_TCOR - 0.35}; }
        holed(mb, w, 0, L, yl1, A_TCOR, hs, nsw, A_LIME);
        if (CLOSE) for (int k = 0; k < nsw; k++) window(mb, w, hs[k], 0.25, 1, 1, glass(9300 + i * 13 + k, 1, 0.3), A_LIME, A_FRAME, 0.04);
        if (CLOSE) {
            for (int k = 0; k <= (int)(L / 0.9); k++) { const double s = 0.2 + (L - 0.4) * k / (int)(L / 0.9); block(mb, w, s - 0.16, s + 0.16, A_TCOR, A_TCOR + 0.9, 0, 0.55, A_LIME2); }
            block(mb, w, -1.0, L + 1.0, A_TCOR + 0.9, A_TCOR + 1.9, 0, 1.0, A_LIME);
        } else rect(mb, w, 0, L, A_TCOR, A_TCOR + 1.9, 0.5, A_LIME);
        rect(mb, w, 0, L, A_TCOR + 1.9, A_TTOP, 0, A_LIME);
        if (CLOSE) block(mb, w, -0.1, L + 0.1, A_TTOP - 0.25, A_TTOP, 0, 0.18, A_LIME2);
    }
    box(mb, ATW, ATE, ATN, AS, A_TTOP - 0.9, A_TTOP - 0.89, A_TAR, A_TAR);
    // the penthouse [ASSUMED size]; the lantern of 1889 is not drawn: gone by 1963-65 (HABS: "Observation tower reconstructed from
    // photographs"), when it went not found
    box(mb, (ATW + ATE) / 2 - 4.2, (ATW + ATE) / 2 + 4.2, (ATN + AS) / 2 - 2.6, (ATN + AS) / 2 + 2.6, A_TTOP - 0.9, A_TTOP + 2.9, A_LIME, scale(A_LIME, 0.9));
}

void auditorium(MeshBuilder& mb) {
    // ---- Wabash Avenue: ten bays, the offices' doorway in the fifth (from the south), shops in the rest ----
    {
        const Wall w = wall_out(AW, AS, AW, AN, -1, 0);
        const double bw = w.len / 10;
        a_front(mb, w, 0, 10, bw, AG_SHOPS, 4, 11);
    }
    // ---- Congress Street: fourteen bays east of the tower (the hotel) and four west of it, of the Wabash front's width
    // [ESTIMATED: the bays' number], closed fronts on the street line (shops, a bar, the theatre's lobby: before the arcade
    // of 1952) ----
    {
        const Wall w = wall_out(AE, AS, AW, AS, 0, 1);                       // from Michigan Avenue west
        const double sT0 = AE - ATE, sT1 = AE - ATW;
        a_front(mb, Wall{w.o, w.t, w.n, sT0}, 0, 14, sT0 / 14, AG_CLOSED, -1, 12, true, false);
        const Wall ww{w.W(sT1, 0), w.t, w.n, w.len - sT1};
        a_front(mb, ww, 0, 4, ww.len / 4, AG_CLOSED, -1, 13, false, true);
        // the tower's face under the cornice
        const Wall wt{w.W(sT0, 0), w.t, w.n, sT1 - sT0};
        a_tower_base(mb, wt, 0, wt.len, 14);
        Hole hu[24]; int nu = 0; const double tbw = wt.len / 4;
        for (int i = 0; i < 4; i++) {
            const double sc = (i + 0.5) * tbw, ow = tbw - 1.35, r = ow / 2, ys = A_AR - 0.45 - r;
            hu[nu++] = Hole{sc - r, sc + r, A_G3 + 0.4, ys + r};
            const double r2 = m_min(0.8, tbw * 0.16), ys2 = A_CAP - 0.55 - r2;
            for (int e = -1; e <= 1; e += 2) hu[nu++] = Hole{sc + e * tbw * 0.235 - r2, sc + e * tbw * 0.235 + r2, A_AR + 0.75, ys2 + r2};
            hu[nu++] = Hole{sc - tbw * 0.36, sc + tbw * 0.36, A_CAP + 0.75, A_COR - 0.75};
        }
        holed(mb, wt, 0, wt.len, A_G3 + 0.45, A_COR, hu, nu, A_LIME);
        for (int i = 0; i < 4; i++) { const double sc = (i + 0.5) * tbw; a_arcade(mb, wt, sc, tbw - 1.35, 1400 + i); a_double(mb, wt, sc, tbw, 1500 + i); a_tenth(mb, wt, sc, tbw, 1600 + i); }
        if (CLOSE) {
            block(mb, wt, -0.6, 0.9, A_G3 + 0.45, A_COR, 0, 0.35, A_LIME, false); block(mb, wt, wt.len - 0.9, wt.len + 0.6, A_G3 + 0.45, A_COR, 0, 0.35, A_LIME, false);
            block(mb, wt, -0.1, wt.len + 0.1, A_AR - 0.45, A_AR + 0.2, 0, 0.22, A_LIME2);
        }
        block(mb, wt, -0.9, wt.len + 0.9, A_COR, A_TOP, 0, 0.9, A_LIME);                  // the main cornice, a course across the tower
    }
    // ---- Michigan Avenue: a corner pier at the south, ten bays; the porch over the middle six ----
    {
        const Wall w = wall_out(AE, ANE, AE, AS, 1, 0);                      // from the north
        const double bw = (w.len - 1.83) / 10;
        a_front(mb, w, 0, 10, bw, AG_HOTEL, -1, 15);
        a_porch(mb, w, 2 * bw, 8 * bw, 1.7);
        // the north end, set back: a narrow front of single windows, its own doorway (HABS 1965)
        const Wall wn = wall_out(AE2, ANH, AE2, ANE, 1, 0);
        a_front(mb, wn, 0, 1, wn.len, AG_SHOPS, 0, 16);
        const Wall wj = wall_out(AE2, ANE, AE, ANE, 0, -1);
        rect(mb, wj, 0, wj.len, FY, A_TOP + 0.6, 0, A_LIME);
    }
    // ---- the north walls: common brick, plain over the neighbours, rows of windows higher up [ASSUMED] ----
    {
        const P2 nw[4] = {{AE2, ANH}, {ANX, ANH}, {ANX, AN}, {AW, AN}};
        for (int i = 0; i < 3; i++) {
            const Wall w = wall_out(nw[i].u, nw[i].v, nw[i + 1].u, nw[i + 1].v, i == 1 ? 1 : 0, i == 1 ? 0 : -1);
            Hole h[64]; int nh = 0;
            const int nc = (int)(w.len / 4.2);
            for (int f = 0; f < 4 && nc > 0; f++) for (int c = 0; c < nc && nh < 64; c++) { const double s = w.len * (c + 0.5) / nc, y = A_CAP - f * 3.6; h[nh++] = Hole{s - 0.6, s + 0.6, y - 2.6, y - 0.4}; }
            holed(mb, w, 0, w.len, FY, A_TOP + 0.6, h, nh, A_BRICK);
            if (CLOSE) for (int k = 0; k < nh; k++) window(mb, w, h[k], 0.2, 1, 2, glass(7000 + i * 97 + k, k, A_SHARE * 0.7), A_BRICK, A_FRAME, 0.04);
        }
    }
    // ---- the roofs: the ranges round the theatre at the main roof; the theatre's lower roof, the stage house, the banquet hall
    // over the theatre (1890), the theatre's skylight; the six skylights over the hotel's dining room on Congress Street (HABS
    // 1963) [the theatre's roofs ESTIMATED from HABS's longitudinal section] ----
    {
        const double yr = A_TOP + 0.2, yt = 35.5;
        // the ranges' roofs: along Wabash, Congress, Michigan and the north walls, 14 m deep (the hotel's north part 12 m)
        const double rw = AW + 14, rs = AS - 14, re = AE - 15, rn = AN + 10, rnh = ANH + 12;
        P2 r1[4] = {{AW, AN}, {rw, AN}, {rw, AS}, {AW, AS}}; poly(mb, r1, 4, yr, A_TAR);
        P2 r2[4] = {{rw, rs}, {AE, rs}, {AE, AS}, {rw, AS}}; poly(mb, r2, 4, yr, A_TAR);
        P2 r3[4] = {{re, ANE}, {AE, ANE}, {AE, rs}, {re, rs}}; poly(mb, r3, 4, yr, A_TAR);
        P2 r4[4] = {{rw, AN}, {ANX, AN}, {ANX, rn}, {rw, rn}}; poly(mb, r4, 4, yr, A_TAR);
        P2 r5[4] = {{ANX, ANH}, {AE2, ANH}, {AE2, rnh}, {ANX, rnh}}; poly(mb, r5, 4, yr, A_TAR);
        P2 r6[4] = {{AE2, ANH}, {AE2, ANE}, {re, ANE}, {re, rnh}}; poly(mb, r6, 4, yr, A_TAR);
        // the inner walls of the ranges, brick, down to the theatre's roof, a row of windows in them
        const double tn = rn, tnh = rnh;
        const P2 in[6] = {{rw, tn}, {ANX, tn}, {ANX, tnh}, {re, tnh}, {re, rs}, {rw, rs}};
        for (int i = 0; i < 6; i++) {
            const P2 a = in[i], b = in[(i + 1) % 6];
            const Wall w = wall_out(a.u, a.v, b.u, b.v, (rw + re) / 2 - (a.u + b.u) / 2, (tn + rs) / 2 - (a.v + b.v) / 2);
            Hole h[24]; int nh = 0; const int nc = (int)(w.len / 3.6);
            for (int c = 0; c < nc && nh < 24; c++) { const double s = w.len * (c + 0.5) / nc; h[nh++] = Hole{s - 0.55, s + 0.55, yt + 2.0, yt + 4.1}; }
            holed(mb, w, 0, w.len, yt, yr, h, nh, A_BRICK);
            if (CLOSE) for (int k = 0; k < nh; k++) window(mb, w, h[k], 0.15, 1, 1, glass(7500 + i * 31 + k, 2, 0.3), A_BRICK, A_FRAME, 0);
        }
        P2 th[6] = {{rw, tn}, {ANX, tn}, {ANX, tnh}, {re, tnh}, {re, rs}, {rw, rs}}; poly(mb, th, 6, yt, scale(A_TAR, 1.1));
        // (the lidar survey of 2022: the stage house a block 45.2 m high from u = 12.8 to the Michigan range, the house's
        // roofs west of it at 31.6 to 35.3 m)
        box(mb, 12.8, re, tnh, rs, yt, 45.2, A_BRICK, A_TAR);                                            // the stage house
        box(mb, rw + 30, 12.3, tn + 3, rs - 3, yt, yt + 1.6, A_BRICK, A_TAR);                            // the banquet hall
        box(mb, rw + 3, rw + 25, tn + 6, rs - 5, yt, yt + 2.2, scale(A_BRICK, 0.9), A_SKY);              // the theatre's skylight
        // the dining room's skylights: six hipped lights along the Congress range, at its east end
        for (int k = 0; k < 6; k++) {
            const double u0 = 13.0 + k * 6.6, u1 = u0 + 4.8, v0 = rs + 3.2, v1 = AS - 2.6;
            box(mb, u0, u1, v0, v1, yr, yr + 1.3, A_LIME2, A_SKY);
            const P2 sk[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            pyramid(mb, sk, 4, yr + 1.3, yr + 3.4, 0.15, A_SKY);
        }
    }
    a_tower(mb);
}
}   // namespace

void mart_auditorium_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    switch (m.kind) {
        case MODEL_MART: mart(mb); break;
        case MODEL_AUDITORIUM: auditorium(mb); break;
        default: break;
    }
}
