// The Edgewater Beach Hotel (1916, 1924) and Nash Motors' main plant at Kenosha as they stood in June 1950 (MODEL_EDGEWATER, MODEL_NASH),
// each a landmark tier of shape "model" ("model" in its record: data/demolished.json, data/prominent_wis.json).
//  - The Edgewater Beach Hotel (Marshall & Fox), the 5300 block of Sheridan Road, 350 m east of the 'L' at Bryn Mawr: the
//    main building of 1916, a forked cross of four wings round the lobby, eight storeys, a cupola over the crossing; Unit
//    No. 2 of 1924 along Berwyn Avenue, its middle sixteen storeys and its centre nineteen under a crown; between them the
//    Passaggio, the East and West Lounges and the shops on Sheridan Road; the Marine Dining Room and its porch facing the
//    lake, the Beach Walk's marble dance floor and band shell on the shore, the walk along the top of the beach with its
//    strings of lights, the pier, the tennis courts in the gardens; and the wide beach and the lake of June 1950, before the
//    fill for Lake Shore Drive (from 1951), laid over today's ground from Hollywood Avenue to the fill at Foster Avenue. From
//    the main floor plan printed for a convention held there in September 1950, the 1924 building's floor plans, the air
//    photograph of 1938-39, photographs of 1924-1950s and colour postcards (docs/DATA.md). Its giant neon sign on the roof
//    went up only in 1956, so it is not here.
//  - Nash Motors' main plant (the Thomas B. Jeffery Company's from 1902), 52nd to 60th Street, the North Shore's double
//    track running through it: east of the tracks the sawtooth assembly building with a block of five storeys at 52nd
//    Street, the wider south-east block cut by the C&NW, the power house and its six stacks by the tracks, the office;
//    west of them the engine test cells of 1942, the shed on 52nd Street with the covered bridge over the tracks, the
//    hall whose roof was lettered KENOSHA, the wartime plant on 30th Avenue, the ranges on 60th Street, the water tower,
//    two tanks, an open yard. From the air photographs of 1937 and 1956, the USGS map of 1958 and the company's
//    photographs of the early 1950s (docs/DATA.md). Buildings 44 and 45 (1952) are not yet there.
// Close to, every window, sawtooth and stack; far off the masses only (a phone keeps every landmark's far mesh). Detail is
// geometry and vertex colour only. After dark rooms and shops light one by one (an opaque vertex's alpha is a lamp's
// threshold, gfx.h), the hotel's crown and cupola are floodlit red and yellow and the Beach Walk's, the walk's and the
// pier's lamps burn. The hotel's beach and lake lie on the ground's own triangles (world_ground), so they follow today's
// ground wherever the line's ground is mapped; where it is not, they are left out.
#include "skyline.h"
#include "lettering.h"
#include "world.h"
#include "line.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every window, tooth and stack; far off: the masses
int SEED = 1;
double WX = 0, WZ = 0, WG = 0;  // where the mesh's origin (the landmark's anchor) stands in the world, and the ground's height there
bool HAVEG = false;             // whether the line's ground is mapped there (the hotel's beach is laid over it)
// the ground's height at (u, v) of the frame over the ground at the anchor (0 where the ground is not mapped)
double gy(double u, double v) {
    if (!HAVEG) return 0;
    const V3 q = C + E * u + S * v;
    return world_ground(line_route(), WX + q.x, WZ + q.z) - WG;
}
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
// a quad lying level at y, corners in the plan
void flat(MeshBuilder& mb, double u0, double v0, double u1, double v1, double u2, double v2, double u3, double v3, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v1, y), P(u2, v2, y), P(u3, v3, y), c, UP);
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
// A window's glass, its lamp's threshold (gfx.h) set by the room behind it: about `share` of them lit after dark
Col glass(int i, int j, double share, Col base = Col{30, 34, 38, 255}) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.05 + 0.85 * t) * 255 : 255);
    return c;
}
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr up);
// far off only the glass, on the unbroken wall (d0: the face stands that far out of the wall's plane)
void window(MeshBuilder& mb, const Wall& w, const Hole& h, double in, int nc, int nr, Col g, Col wallc, Col bar, double b = 0.05, double d0 = 0) {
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
// a round-headed opening (sc +- r, from y0 up to its springing ys and its half-round head) left in a wall's face whose hole the
// caller ran up to ys + r: the spandrels round the head, the reveals and soffit `in` deep, and the fill behind (a dark void or
// glass); far off only the fill on the unbroken face
void arch_in(MeshBuilder& mb, const Wall& w, double sc, double r, double y0, double ys, double in, Col wallc, Col fill, int seg = 6) {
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
void lathe(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, int seg, Col col, double phase = 0) {
    int v0 = mb.v.n, i0 = mb.io.n;
    auto at = [&](int j, int k) { double a = phase + 2 * PI * k / seg; return P(u + rr[j] * m_cos(a), v + rr[j] * m_sin(a), yy[j]); };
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
// the signed area of a plan (u east, v south)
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
            if (cr(a, b, q) * sg <= 1e-9) continue;                                    // a reflex corner: no ear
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
// the plan's centroid (of its corners: for the walls' inside)
P2 mid(const P2* p, int n) { P2 c{0, 0}; for (int i = 0; i < n; i++) { c.u += p[i].u / n; c.v += p[i].v / n; } return c; }
// the outward normal of edge i of a closed plan
P2 out_n(const P2* p, int n, int i) {
    const P2 a = p[i], b = p[(i + 1) % n]; const double du = b.u - a.u, dv = b.v - a.v, l = m_sqrt(du * du + dv * dv);
    P2 q{dv / l, -du / l}; const double sg = area(p, n) > 0 ? 1 : -1;         // (to the right of the edge in u, v: out of a plan of positive area)
    return P2{q.u * sg, q.v * sg};
}
// a closed plan set out by d (mitred)
P2 grow(const P2* p, int n, int i, double d) {
    const P2 a = out_n(p, n, (i + n - 1) % n), b = out_n(p, n, i);
    double mu = a.u + b.u, mv = a.v + b.v, ml = m_sqrt(mu * mu + mv * mv);
    if (ml < 1e-6) return P2{p[i].u + a.u * d, p[i].v + a.v * d};
    mu /= ml; mv /= ml; const double k = d / m_max(0.25, mu * a.u + mv * a.v);
    return P2{p[i].u + mu * k, p[i].v + mv * k};
}
// a band round a closed plan: a profile of points (y up, d out of the wall), its faces swept round with mitred corners
void band(MeshBuilder& mb, const P2* p, int n, const double* py, const double* pd, int np, Col c) {
    for (int j = 0; j + 1 < np; j++) {
        const double dy = py[j + 1] - py[j], dd = pd[j + 1] - pd[j];
        const Col cj = dy > 1e-6 ? (dd > 0.05 ? scale(c, 0.82) : c) : dd > 0 ? scale(c, 0.62) : scale(c, 1.06);     // undersides darker, tops lighter
        for (int i = 0; i < n; i++) {
            const int k = (i + 1) % n;
            const P2 a0 = grow(p, n, i, pd[j]), b0 = grow(p, n, k, pd[j]), a1 = grow(p, n, i, pd[j + 1]), b1 = grow(p, n, k, pd[j + 1]), nn = out_n(p, n, i);
            face(mb, P(a0.u, a0.v, py[j]), P(b0.u, b0.v, py[j]), P(b1.u, b1.v, py[j + 1]), P(a1.u, a1.v, py[j + 1]), cj, H(nn.u, nn.v) * dy + UP * -dd);
        }
    }
}
// a hipped roof over a convex plan: from its eaves (the plan set out by `over`, at y) up to a point `rise` over its centre
void hip(MeshBuilder& mb, const P2* p, int n, double y, double rise, double over, Col c) {
    const P2 m = mid(p, n); const V3 top = P(m.u, m.v, y + rise);
    for (int i = 0; i < n; i++) {
        const int k = (i + 1) % n; const P2 a = grow(p, n, i, over), b = grow(p, n, k, over), nn = out_n(p, n, i);
        tri(mb, P(a.u, a.v, y), P(b.u, b.v, y), top, scale(c, 0.9 + 0.1 * (i % 2)), H(nn.u, nn.v) * rise + UP * over * 2);
        if (CLOSE) face(mb, P(p[i].u, p[i].v, y), P(p[k].u, p[k].v, y), P(b.u, b.v, y), P(a.u, a.v, y), scale(c, 0.55), UP * -1.0);     // the eaves' soffit
    }
}
}   // namespace

// ============================================================================================================================
// The Edgewater Beach Hotel
// ============================================================================================================================
namespace {
// The frame: u east and v south along the street grid (1.2 degrees off the route's), its origin the record's point in the
// garden between the two buildings. Placed from the main floor plan of 1950 (the cross, the lounges, the Passaggio, the Beach
// Walk and the 1924 building in one drawing) scaled by the 1924 building's plans, and set on Berwyn Avenue (OpenStreetMap: its
// centre 46 m south of the point east of Sheridan Road) and Sheridan Road (its centre 55 m west). Heights ESTIMATED: the
// ground storey 4.3 m, the main (lobby) storey to 9.3 m, floors of 3.05 m.
const double EG = 4.3, EM = 9.3, EF = 3.05, E8 = EM + 6 * EF, E16 = EM + 14 * EF, E19 = EM + 17 * EF;     // 27.6, 52.0, 61.15
// "sunrise yellow" stucco (the sources; the colour postcards show it warmer, peach), cream trim, red tile [the shades ESTIMATED]
const Col ES = K(0.93, 0.78, 0.61), ET = K(0.93, 0.89, 0.78), ETILE = K(0.63, 0.30, 0.20), EROOF = K(0.40, 0.38, 0.36), ESASH = K(0.86, 0.84, 0.78),
          EDARK = K(0.18, 0.15, 0.12), ESTONE = K(0.84, 0.81, 0.74), EMARBLE = K(0.86, 0.85, 0.82), EIRON = K(0.15, 0.15, 0.14);
const Col BULB = rgb(0.98, 0.94, 0.80, 0.0), RED_BULB = rgb(0.92, 0.12, 0.08, 0.0);
const Col FLOOD_Y = rgb(0.95, 0.84, 0.52, 150.0 / 255), FLOOD_R = rgb(0.72, 0.17, 0.11, 150.0 / 255),     // the coloured floodlights, on when it is dark: yellow
          FLOOD_RD = rgb(0.52, 0.10, 0.06, 150.0 / 255);                                                   // walls, red tops, red in the openings
int ESEQ = 0;

// What a storey holds along a wall: guest rooms, the main floor's round-headed windows (the public rooms), shops, plain
enum { ST_ROOMS, ST_MAIN, ST_SHOPS, ST_PLAIN };
struct Storey { double y0, y1; int kind; };
// Whether a wall is seen close to, from Sheridan Road or Berwyn Avenue (one facing west or south, to the eighth floor): its
// windows set back in their reveals, with sills. Elsewhere (the lake and garden sides and the upper floors, seen from the beach,
// the 'L' 350 m off or the air) the glass lies flush in the wall.
bool e_rich(const Wall& w, double y) { return y < E8 + 0.5 && (dot(w.n, E) < -0.35 || dot(w.n, S) > 0.35); }
// one wall of a block between two corners: its storeys' windows, a bay to about `bay` metres
void e_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, const Storey* st, int ns, double bay, double share) {
    const double L = s1 - s0; const int id = ESEQ++;
    for (int k = 0; k < ns; k++) {
        const Storey& q = st[k]; const double y0 = k == 0 && q.y0 < 0.1 ? FY : q.y0;
        const int nb = L < 1.6 ? 0 : (int)m_clamp(m_floor(L / bay + 0.5), 1.0, 40.0); const double bw = nb ? L / nb : L;
        Hole h[40]; int nh = 0;
        if (!CLOSE) {                                       // far off: the wall, and bands of glass in lengths of about 12 m (rooms three storeys to a band)
            if (k == 0) rect(mb, w, s0, s1, y0, st[ns - 1].y1, 0, ES);
            if (nb == 0 || L < 6) continue;
            int run = 0; while (k - run - 1 >= 0 && st[k - run - 1].kind == ST_ROOMS) run++;      // rooms below this one
            if (q.kind == ST_ROOMS && run % 3 != 0) continue;
            int top = k; while (q.kind == ST_ROOMS && top + 1 < ns && top < k + 2 && st[top + 1].kind == ST_ROOMS) top++;
            const int np = (int)m_max(1.0, m_floor(L / 12 + 0.5)); const double pl = L / np;
            const double gy0 = q.kind == ST_MAIN ? q.y0 + 0.7 : q.kind == ST_SHOPS ? q.y0 + 0.5 : q.y0 + 0.8, gy1 = q.kind == ST_MAIN ? q.y1 - 0.6 : q.kind == ST_SHOPS ? q.y1 - 1.0 : st[top].y0 + 2.4;
            for (int i = 0; i < np; i++) rect(mb, w, s0 + i * pl + 0.6, s0 + (i + 1) * pl - 0.6, gy0, gy1, 0.06, glass(id * 41 + i, k, q.kind == ST_ROOMS ? share : 0.9));
            continue;
        }
        const bool rich = e_rich(w, q.y0);
        if (q.kind == ST_MAIN) {                           // round-headed windows of the public rooms
            const double r = m_min(0.85, bw * 0.3), ys = q.y1 - 0.55 - r;
            for (int i = 0; i < nb; i++) { const double sc = s0 + (i + 0.5) * bw; h[nh++] = Hole{sc - r, sc + r, q.y0 + 0.7, ys + r}; }
            holed(mb, w, s0, s1, y0, q.y1, h, nh, ES);
            for (int i = 0; i < nb; i++) {
                const double sc = s0 + (i + 0.5) * bw;
                Col g = glass(id * 41 + i, 70 + k, 0.92); g = scale(g, 1.2);
                if (rich) {
                    arch_in(mb, w, sc, r, q.y0 + 0.7, ys, 0.3, ES, g, 4);
                    rect(mb, w, sc - r, sc + r, ys - 0.04, ys + 0.04, -0.28, ESASH);                 // the transom bar
                    rect(mb, w, sc - r - 0.12, sc + r + 0.12, q.y0 + 0.58, q.y0 + 0.7, 0.06, ET);    // the sill
                } else {                                                                           // flush: the glass and its round head, the spandrels
                    spandrels(mb, w, sc, r, ys, ys + r, ES, 4);
                    rect(mb, w, sc - r, sc + r, q.y0 + 0.7, ys, 0, g);
                    for (int j = 0; j < 4; j++) { const double a0 = PI * (1 - j / 4.0), a1 = PI * (1 - (j + 1) / 4.0);
                                                  tri(mb, w.W(sc, ys), w.W(sc + r * m_cos(a0), ys + r * m_sin(a0)), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1)), g, w.n); }
                }
            }
            continue;
        }
        if (q.kind == ST_SHOPS) {                          // plate glass under transoms, a sign band over them
            for (int i = 0; i < nb; i++) { const double sc = s0 + (i + 0.5) * bw, hw = bw * 0.36; h[nh++] = Hole{sc - hw, sc + hw, q.y0 + 0.45, q.y1 - 1.0}; }
            holed(mb, w, s0, s1, y0, q.y1, h, nh, ES);
            for (int i = 0; i < nb; i++) {
                const double hsh = hash2(SEED * 13 + id, i);
                Col g = Col{(u8)(36 + 26 * hsh), (u8)(36 + 24 * hsh), (u8)(34 + 20 * hsh), (u8)(m_clamp(0.02 + 0.3 * hsh, 0, 1) * 255)};      // lit at dusk
                if (rich) window(mb, w, h[i], 0.25, 3, 1, g, ES, EDARK, 0.06); else rect(mb, w, h[i].s0, h[i].s1, h[i].y0, h[i].y1, 0, g);
            }
            rect(mb, w, s0, s1, q.y1 - 0.95, q.y1 - 0.3, 0.05, scale(ET, 0.96));
            continue;
        }
        const double ww = q.kind == ST_PLAIN ? 0.9 : 1.15, wy0 = q.kind == ST_PLAIN ? 1.2 : 0.8, wy1 = q.kind == ST_PLAIN ? 2.6 : 2.45;
        for (int i = 0; i < nb; i++) { const double sc = s0 + (i + 0.5) * bw; h[nh++] = Hole{sc - ww / 2, sc + ww / 2, q.y0 + wy0, q.y0 + wy1}; }
        holed(mb, w, s0, s1, y0, q.y1, h, nh, ES);
        for (int i = 0; i < nh; i++) {
            if (!rich) { rect(mb, w, h[i].s0, h[i].s1, h[i].y0, h[i].y1, 0, glass(id * 41 + i, k, share)); continue; }
            window(mb, w, h[i], 0.18, 1, 1, glass(id * 41 + i, k, share), ES, ESASH, 0.0);
            rect(mb, w, h[i].s0 - 0.08, h[i].s1 + 0.08, h[i].y0 - 0.12, h[i].y0, 0.05, ET);          // the sill
        }
    }
}
// a block of the hotel: walls round a closed plan (clockwise or not) with its storeys, from the ground (or y0) up; its cornice
// with the red tile pent eave, a parapet and a flat roof; `skip` marks walls left blank (hidden against another block)
void e_block(MeshBuilder& mb, const P2* p, int n, const Storey* st, int ns, double bay, double share, unsigned skip = 0, bool eave = true) {
    const P2 in = mid(p, n); const double top = st[ns - 1].y1;
    for (int i = 0; i < n; i++) {
        const P2 a = p[i], b = p[(i + 1) % n];
        Wall w = wall_ab(a, b, in);
        const P2 nn = out_n(p, n, i); w.n = H(nn.u, nn.v);                                          // (outward by the plan's turn)
        if (skip & (1u << i)) { rect(mb, w, 0, w.len, st[0].y0 < 0.1 ? FY : st[0].y0, top, 0, ES); continue; }
        e_wall(mb, w, 0, w.len, st, ns, bay, share);
        if (CLOSE && w.len > 1.0) {                                                                 // the band over the main storey
            for (int k = 0; k < ns; k++) if (st[k].kind == ST_MAIN && k + 1 < ns) block(mb, w, 0, w.len, st[k].y1 - 0.05, st[k].y1 + 0.35, 0, 0.18, ET);
        }
    }
    // the cornice: a cream band, the tile pent eave over it, the parapet behind; the roof
    if (eave) {
        const double py[6] = {top - 0.9, top - 0.9, top - 0.6, top - 0.6, top + 0.05, top + 0.75}, pd[6] = {0, 0.2, 0.2, 1.05, 1.05, 0};
        const double fy[2] = {top - 0.6, top + 0.75}, fd[2] = {1.05, 0};                          // (far off the tile's slope alone)
        if (CLOSE) band(mb, p, n, py, pd, 6, ETILE); else band(mb, p, n, fy, fd, 2, ETILE);
        if (CLOSE) { const double qy[3] = {top - 1.5, top - 1.5, top - 0.9}, qd[3] = {0, 0.12, 0.12}; band(mb, p, n, qy, qd, 3, ET); }
    } else {
        const double py[4] = {top, top, top + 0.9, top + 0.9}, pd[4] = {0, 0.15, 0.15, 0}, fy[2] = {top, top + 0.9}, fd[2] = {0.15, 0.15};
        if (CLOSE) band(mb, p, n, py, pd, 4, ET); else band(mb, p, n, fy, fd, 2, ET);
    }
    lid(mb, p, n, top + (eave ? 0.72 : 0.6), EROOF);
}
// ---- the beach and the lake of June 1950 ----
// Lake Shore Drive was carried north past the hotel on fill from 1951: in June 1950 the hotel still had the wide beach that
// the fill to Foster Avenue (1933) had gathered, and the lake beyond it. The scene's ground is today's, the fill's, so the
// beach and the lake are laid over it here, from Hollywood Avenue to the fill at Foster Avenue and out to today's shore: the
// edge of the land (lawns and trees) and the water's edge as the Cook County air photograph of 1938-39 shows them, u at
// each v [read off the photograph to about 5 m; June 1950's beach ASSUMED the same]
struct Shore { double v, land, water; };
const Shore SHORE[] = {
    {-1060, 0, 22}, {-1000, 0, 27}, {-960, 2, 29}, {-900, 10, 28}, {-840, 13, 25}, {-800, 15, 30}, {-760, 12, 34}, {-720, 17, 37},
    {-680, 15, 39}, {-640, 21, 45}, {-600, 27, 49}, {-560, 37, 58}, {-520, 40, 62}, {-480, 38, 67}, {-440, 37, 69}, {-400, 36, 79},
    {-360, 35, 82}, {-320, 36, 91}, {-300, 38, 100}, {-260, 37, 120}, {-220, 38, 131}, {-180, 41, 151}, {-140, 45, 167},
    {-100, 49, 174}, {-80, 53, 186}, {-60, 55, 192}, {-40, 62, 207}, {-20, 70, 217}, {0, 77, 229}, {20, 90, 241}, {40, 102, 251},
    {60, 115, 255}, {80, 127, 260}, {120, 145, 280}, {160, 165, 305}, {200, 185, 345}, {220, 190, 360}};
const int NSHORE = (int)(sizeof(SHORE) / sizeof(SHORE[0]));
const double SHORE_N = -1060, SHORE_S = 220;            // the stretch laid: Hollywood Avenue to the fill at Foster Avenue
// The fill of 1933 at Foster Avenue (land in 1950, and today): its north edge at v = 137 east of u = 440, its west edge running
// back from there to the south-west; the lake lay north and west of it [the 1938 photograph]
const double FILL_V = 137, FILL_U = 440, FILL_K = 0.64;
void shore_at(double v, double& land, double& water) {
    int i = 0;
    while (i + 2 < NSHORE && SHORE[i + 1].v < v) i++;
    const Shore &a = SHORE[i], &b = SHORE[i + 1]; const double t = m_clamp((v - a.v) / (b.v - a.v), 0, 1);
    land = a.land + (b.land - a.land) * t; water = a.water + (b.water - a.water) * t;
}
const Col SAND = K(0.85, 0.79, 0.64), WET_SAND = K(0.70, 0.64, 0.51), FOAM = K(0.86, 0.88, 0.86), LAKE = rgb(0.17, 0.31, 0.40);   // (the scene's water)
struct WP { double x, z, u, v; };                       // a point of the beach: the world's x and z, the frame's u and v
// the part of a convex polygon where a u + b v + c >= 0
int keep(const WP* p, int n, double a, double b, double c, WP* out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const WP &s = p[i], &e = p[(i + 1) % n]; const double fs = a * s.u + b * s.v + c, fe = a * e.u + b * e.v + c;
        if (fs >= 0) out[m++] = s;
        if ((fs >= 0) != (fe >= 0)) { const double t = fs / (fs - fe); out[m++] = WP{s.x + (e.x - s.x) * t, s.z + (e.z - s.z) * t, s.u + (e.u - s.u) * t, s.v + (e.v - s.v) * t}; }
    }
    return m;
}
// One triangle of the ground (world x, z and its height at three corners): the beach and the lake over it, cut along the edge
// of the land, the wet sand, the water's edge and the foam (each straight across the triangle), `lift` over it
void shore_tri(MeshBuilder& mb, const double* X, const double* Z, const double* Y, double lift) {
    WP p[16], q[16], r[16]; double vmin = 1e9, vmax = -1e9;
    for (int k = 0; k < 3; k++) {
        const double dx = X[k] - (WX + C.x), dz = Z[k] - (WZ + C.z);
        p[k] = WP{X[k], Z[k], dx * E.x + dz * E.z, dx * S.x + dz * S.z};
        vmin = m_min(vmin, p[k].v); vmax = m_max(vmax, p[k].v);
    }
    if (vmax < SHORE_N || vmin > SHORE_S) return;
    int n = keep(p, 3, 0, 1, -SHORE_N, q); n = keep(q, n, 0, -1, SHORE_S, p);
    if (n < 3) return;
    double l0, w0, l1, w1; shore_at(vmin, l0, w0); shore_at(vmax, l1, w1);
    const double dv = m_max(vmax - vmin, 1e-6), kl = (l1 - l0) / dv, kw = (w1 - w0) / dv;
    // the lines u = base + k (v - vmin): f = u - k v - (base - k vmin)
    const double d = (Z[1] - Z[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Z[0] - Z[2]);
    auto height = [&](const WP& w, bool water) {
        const double a = ((Z[1] - Z[2]) * (w.x - X[2]) + (X[2] - X[1]) * (w.z - Z[2])) / d, b = ((Z[2] - Z[0]) * (w.x - X[2]) + (X[0] - X[2]) * (w.z - Z[2])) / d;
        double y = a * Y[0] + b * Y[1] + (1 - a - b) * Y[2];
        if (water) y = m_max(y, LAKE_SURFACE + 0.05);
        return y - WG + lift;
    };
    auto emit = [&](const WP* s, int m, Col c, bool water) {
        if (m < 3) return;
        const u32 i0 = mb.vert(V3{s[0].x - WX, height(s[0], water), s[0].z - WZ}, UP, c);
        for (int i = 1; i < m; i++) mb.vert(V3{s[i].x - WX, height(s[i], water), s[i].z - WZ}, UP, c);
        for (int i = 1; i + 1 < m; i++) mb.tri(i0, i0 + (u32)i, i0 + (u32)i + 1);
    };
    // bands east of the land, each from its west line to the next one's: the dry sand, from 5 m short of the water's edge the wet
    // sand, from the water's edge a line of foam 1.5 m wide, the lake; far off the sand and the lake only
    const int nbands = CLOSE ? 4 : 2;
    const double offC[4] = {0, -5.0, 0, 1.5}, offF[2] = {0, 0};
    const Col colC[4] = {SAND, WET_SAND, FOAM, LAKE}, colF[2] = {SAND, LAKE};
    const double* off = CLOSE ? offC : offF; const Col* col = CLOSE ? colC : colF;
    WP h[16], t[16];
    for (int half = 0; half < 2; half++) {                           // north of the fill's edge, and south of it (where the lake stops at the fill)
        const int nh = half ? keep(p, n, 0, 1, -FILL_V, h) : keep(p, n, 0, -1, FILL_V, h);
        if (nh < 3) continue;
        for (int band = 0; band < nbands; band++) {
            const bool water = band >= nbands - 2 && band > 0;
            const double b0 = band == 0 ? l0 : w0 + off[band], k0 = band == 0 ? kl : kw;
            int m = keep(h, nh, 1, -k0, -(b0 - k0 * vmin), q);           // east of the band's west line
            if (band + 1 < nbands) { const double b1 = w0 + off[band + 1]; m = keep(q, m, -1, kw, b1 - kw * vmin, r); }
            else { for (int i = 0; i < m; i++) r[i] = q[i]; }
            if (half && water) { m = keep(r, m, -1, -FILL_K, FILL_U + FILL_K * FILL_V, t); emit(t, m, col[band], water); }
            else emit(r, m, col[band], water);
        }
    }
}
// The beach and the lake over the ground's own triangles (25 m squares cut on the same diagonal), so that they lie on it
// everywhere; far off over squares four times as large, raised clear of the ground's rises within them
void lake1950(MeshBuilder& mb) {
    if (!HAVEG) return;
    const RouteData& rd = line_route();
    const int st = CLOSE ? 1 : 4;
    double x0 = 1e18, x1 = -1e18, z0 = 1e18, z1 = -1e18;
    const double cu[4] = {-20, 560, 560, -20}, cv[4] = {SHORE_N, SHORE_N, SHORE_S, SHORE_S};
    for (int k = 0; k < 4; k++) { const V3 q = C + E * cu[k] + S * cv[k]; x0 = m_min(x0, WX + q.x); x1 = m_max(x1, WX + q.x); z0 = m_min(z0, WZ + q.z); z1 = m_max(z1, WZ + q.z); }
    const int i0 = (int)m_floor((x0 - rd.gx0) / rd.gstep), i1 = (int)m_floor((x1 - rd.gx0) / rd.gstep) + 1;
    const int j0 = (int)m_floor((z0 - rd.gz0) / rd.gstep), j1 = (int)m_floor((z1 - rd.gz0) / rd.gstep) + 1;
    for (int j = j0 - (j0 % st + st) % st; j < j1; j += st)
        for (int i = i0 - (i0 % st + st) % st; i < i1; i += st) {
            const double xa = rd.gx0 + i * rd.gstep, za = rd.gz0 + j * rd.gstep, sz = st * rd.gstep;
            const double cx[4] = {xa, xa + sz, xa + sz, xa}, cz[4] = {za, za, za + sz, za + sz};
            double cy[4]; bool ok = true, wet[4];
            for (int k = 0; k < 4; k++) {
                if (!world_has_ground(rd, cx[k], cz[k])) { ok = false; break; }
                cy[k] = world_ground(rd, cx[k], cz[k]); wet[k] = cy[k] < LAKE_LEVEL;
            }
            if (!ok) continue;
            // the ground's diagonal runs from the cell's first corner to its third (route.cpp's grid_height)
            const int tri_k[2][3] = {{0, 1, 2}, {0, 2, 3}};
            for (int h = 0; h < 2; h++) {
                const int* t = tri_k[h];
                if (wet[t[0]] && wet[t[1]] && wet[t[2]]) continue;    // the scene's own lake
                const double X[3] = {cx[t[0]], cx[t[1]], cx[t[2]]}, Z[3] = {cz[t[0]], cz[t[1]], cz[t[2]]}, Y[3] = {cy[t[0]], cy[t[1]], cy[t[2]]};
                double lift = 0.2;
                if (st > 1) {                                          // far off: clear of the ground under the large triangle
                    double over = 0;
                    for (int a = 0; a <= st; a++) for (int b = 0; b <= st; b++) {
                        const double fu = (double)a / st, fv = (double)b / st;
                        if ((h == 0) != (fu >= fv)) continue;
                        const double x = xa + a * rd.gstep, z = za + b * rd.gstep;
                        const double plane = h == 0 ? cy[0] + fu * (cy[1] - cy[0]) + fv * (cy[2] - cy[1]) : cy[0] + fv * (cy[3] - cy[0]) + fu * (cy[2] - cy[3]);
                        over = m_max(over, world_ground(rd, x, z) - plane);
                    }
                    lift = 0.4 + over;
                }
                shore_tri(mb, X, Z, Y, lift);
            }
        }
}

// a tower's top storey of arches (a belvedere) on a square plan, centred at (u, v), hw half its width, from y0 to y1; floodlit
// after dark (yellow faces, red openings) as the night postcard shows the hotel's
void belvedere(MeshBuilder& mb, double u, double v, double hw, double y0, double y1, bool lit) {
    for (int k = 0; k < 4; k++) {
        const double a = PI / 2 * k; const P2 d{m_cos(a), m_sin(a)}, t{-m_sin(a), m_cos(a)};
        const P2 o{u + d.u * hw - t.u * hw, v + d.v * hw - t.v * hw};
        const Wall w{P(o.u, o.v, 0), H(t.u, t.v), H(d.u, d.v), 2 * hw};
        const double r = hw * 0.42, ys = y1 - 0.9 - r;
        const Col wc = lit ? FLOOD_Y : ES, fill = lit ? FLOOD_RD : EDARK;
        const Hole h{hw - r, hw + r, y0 + 0.6, ys + r};
        holed(mb, w, 0, 2 * hw, y0, y1, &h, 1, wc);
        arch_in(mb, w, hw, r, y0 + 0.6, ys, 0.6, wc, fill, 6);
        if (CLOSE) block(mb, w, -0.15, 2 * hw + 0.15, y0 + 0.45, y0 + 0.6, 0, 0.3, ET);          // the balustrade's rail
    }
}

void edgewater(MeshBuilder& mb) {
    const double share = 0.58;                                                                     // rooms lit after dark
    // ---- the main building of 1916: the cross ----
    // four wings at 45 degrees from the lobby at XC, 12 m wide, 43 m from the centre to the end, the ends chamfered
    const P2 XC{-1.5, -69.5}; const double XW = 12.0, XL = 43.0, XCH = 3.5, hw = XW / 2;
    const P2 dirs[4] = {{0.70711, -0.70711}, {0.70711, 0.70711}, {-0.70711, 0.70711}, {-0.70711, -0.70711}};     // NE, SE, SW, NW: clockwise
    P2 xp[20]; int nx = 0;
    auto at = [&](int k, double t, double s) { const P2 d = dirs[k], m{d.v, -d.u}; return P2{XC.u + d.u * t + m.u * s, XC.v + d.v * t + m.v * s}; };
    for (int k = 0; k < 4; k++) {
        xp[nx++] = at(k, hw, hw); xp[nx++] = at(k, XL - XCH, hw); xp[nx++] = at(k, XL, hw - XCH); xp[nx++] = at(k, XL, -(hw - XCH)); xp[nx++] = at(k, XL - XCH, -hw);
    }
    {
        const Storey st[8] = {{0, EG, ST_PLAIN}, {EG, EM, ST_MAIN}, {EM, EM + EF, ST_ROOMS}, {EM + EF, EM + 2 * EF, ST_ROOMS}, {EM + 2 * EF, EM + 3 * EF, ST_ROOMS},
                              {EM + 3 * EF, EM + 4 * EF, ST_ROOMS}, {EM + 4 * EF, EM + 5 * EF, ST_ROOMS}, {EM + 5 * EF, E8, ST_ROOMS}};
        e_block(mb, xp, nx, st, 8, 3.1, share);
        // the wings' ends: a pavilion one storey higher under a hipped tile roof [ESTIMATED: the photographs of 1924 and the 1950s]
        for (int k = 0; k < 4; k++) {
            P2 pv[6] = {at(k, XL - 8.5, hw), at(k, XL - XCH, hw), at(k, XL, hw - XCH), at(k, XL, -(hw - XCH)), at(k, XL - XCH, -hw), at(k, XL - 8.5, -hw)};
            const Storey ps[1] = {{E8, E8 + EF + 0.4, ST_ROOMS}};
            const P2 in = mid(pv, 6);
            for (int i = 0; i < 6; i++) {
                Wall w = wall_ab(pv[i], pv[(i + 1) % 6], in); const P2 nn = out_n(pv, 6, i); w.n = H(nn.u, nn.v);
                if (i == 5) { rect(mb, w, 0, w.len, E8, E8 + EF + 0.4, 0, ES); continue; }        // its back, over the roof
                e_wall(mb, w, 0, w.len, ps, 1, 3.1, share);
            }
            const double py[4] = {E8 + EF + 0.4, E8 + EF + 0.4, E8 + EF + 0.75, E8 + EF + 0.75}, pd[4] = {0, 0.25, 0.25, 0};
            if (CLOSE) band(mb, pv, 6, py, pd, 4, ET);
            hip(mb, pv, 6, E8 + EF + 0.75, 2.6, 1.1, ETILE);
        }
        // the cupola over the crossing: a square tower of two storeys, its belvedere of arches, a pyramid of tile, the flag
        const double cw = 4.6, c0 = E8 + 0.4, c1 = c0 + 6.0, c2 = c1 + 4.4;
        {
            P2 cp[4] = {{XC.u - cw, XC.v - cw}, {XC.u + cw, XC.v - cw}, {XC.u + cw, XC.v + cw}, {XC.u - cw, XC.v + cw}};
            const Storey cs[2] = {{c0, c0 + 3.0, ST_ROOMS}, {c0 + 3.0, c1, ST_ROOMS}};
            const P2 in = mid(cp, 4);
            for (int i = 0; i < 4; i++) { Wall w = wall_ab(cp[i], cp[(i + 1) % 4], in); e_wall(mb, w, 0, w.len, cs, 2, 3.0, 0.3); }
            const double py[4] = {c1, c1, c1 + 0.4, c1 + 0.4}, pd[4] = {0, 0.35, 0.35, 0};
            band(mb, cp, 4, py, pd, 4, ET);
            belvedere(mb, XC.u, XC.v, cw - 0.5, c1 + 0.4, c2, true);
            P2 rp[4] = {{XC.u - cw + 0.5, XC.v - cw + 0.5}, {XC.u + cw - 0.5, XC.v - cw + 0.5}, {XC.u + cw - 0.5, XC.v + cw - 0.5}, {XC.u - cw + 0.5, XC.v + cw - 0.5}};
            hip(mb, rp, 4, c2, 3.4, 1.0, ETILE);
            post(mb, XC.u, XC.v, 0.14, c2 + 3.0, c2 + 9.5, K(0.75, 0.75, 0.72));
        }
        // the main entrance in the west angle: a canopy on posts out towards Sheridan Road, and its lamps
        if (CLOSE) {
            const double u0 = XC.u - 8.5 - 12.0, u1 = XC.u - 8.0, v0 = XC.v - 3.0, v1 = XC.v + 3.0, cy = 4.4;
            box(mb, u0, u1, v0, v1, cy, cy + 0.45, scale(ET, 0.95), ETILE);
            face(mb, P(u0, v0, cy), P(u1, v0, cy), P(u1, v1, cy), P(u0, v1, cy), scale(ET, 0.6), UP * -1.0);
            for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) post(mb, u0 + 0.3 + i * 5.5, j ? v1 - 0.3 : v0 + 0.3, 0.22, FY, cy, EIRON);
            for (int i = 0; i < 6; i++) face(mb, P(u0 + 1 + i * 2, XC.v - 0.15, cy - 0.02), P(u0 + 1.3 + i * 2, XC.v - 0.15, cy - 0.02), P(u0 + 1.3 + i * 2, XC.v + 0.15, cy - 0.02), P(u0 + 1 + i * 2, XC.v + 0.15, cy - 0.02), BULB, UP * -1.0);
        }
    }
    // ---- the Marine Dining Room in the angle facing the lake: an octagon of two storeys, its porch round the lake side ----
    {
        const P2 mc{26.0, -69.5}; const double ra = 12.0;
        P2 op[8];
        for (int i = 0; i < 8; i++) { const double a = PI / 8 + PI / 4 * i - PI; op[i] = P2{mc.u + ra / m_cos(PI / 8) * m_cos(a), mc.v + ra / m_cos(PI / 8) * m_sin(a)}; }
        const Storey st[2] = {{0, EG, ST_PLAIN}, {EG, EM + 1.2, ST_MAIN}};
        e_block(mb, op, 8, st, 2, 4.0, 0.9, 0xC1u);                                                 // (its faces towards the wings and the lobby left blank)
        // the porch: an arcade round the three faces towards the lake, a terrace over it with a striped awning [form ESTIMATED]
        if (CLOSE) for (int i = 2; i <= 4; i++) {
            const P2 a = op[i], b = op[(i + 1) % 8]; const P2 nn = out_n(op, 8, i);
            const P2 a2{a.u + nn.u * 3.6, a.v + nn.v * 3.6}, b2{b.u + nn.u * 3.6, b.v + nn.v * 3.6};
            face(mb, P(a.u, a.v, EG), P(b.u, b.v, EG), P(b2.u, b2.v, EG), P(a2.u, a2.v, EG), scale(ESTONE, 0.95), UP);
            face(mb, P(a.u, a.v, EG - 0.3), P(b.u, b.v, EG - 0.3), P(b2.u, b2.v, EG - 0.3), P(a2.u, a2.v, EG - 0.3), scale(ESTONE, 0.6), UP * -1.0);
            Wall w = wall_ab(a2, b2, mc); w.n = H(nn.u, nn.v);
            rect(mb, w, 0, w.len, EG - 0.3, EG, 0, ET);
            for (int k = 0; k <= 2; k++) { const P2 q{a2.u + (b2.u - a2.u) * k / 2 - nn.u * 0.3, a2.v + (b2.v - a2.v) * k / 2 - nn.v * 0.3}; post(mb, q.u, q.v, 0.45, FY, EG - 0.3, ES); }
            block(mb, w, 0, w.len, EG, EG + 0.95, -0.12, 0.0, ESTONE);                                 // the terrace's parapet
            for (int k = 0; k < 4; k++) {                                                          // the awning's stripes
                const double f0 = k / 4.0, f1 = (k + 1) / 4.0;
                const V3 p0 = P(a.u + (b.u - a.u) * f0 + nn.u * 0.0, a.v + (b.v - a.v) * f0, EM - 0.4), p1 = P(a.u + (b.u - a.u) * f1, a.v + (b.v - a.v) * f1, EM - 0.4);
                const V3 q0 = P(a2.u + (b2.u - a2.u) * f0, a2.v + (b2.v - a2.v) * f0, EG + 2.6), q1 = P(a2.u + (b2.u - a2.u) * f1, a2.v + (b2.v - a2.v) * f1, EG + 2.6);
                face(mb, p0, p1, q1, q0, k % 2 ? K(0.88, 0.86, 0.80) : K(0.66, 0.16, 0.13), H(nn.u, nn.v) + UP * 2.0);
            }
        }
    }
    // ---- between the buildings: the shops and reception on Sheridan Road, the West Lounge, the Passaggio, the East Lounge ----
    {
        const Storey two[2] = {{0, EG, ST_SHOPS}, {EG, EM, ST_MAIN}}, lounge[2] = {{0, EG, ST_PLAIN}, {EG, EM + 1.5, ST_MAIN}};
        const P2 sh[4] = {{-43.0, -30.0}, {-30.3, -30.0}, {-30.3, 13.0}, {-43.0, 13.0}};
        e_block(mb, sh, 4, two, 2, 4.2, 0.9, 0x04u, false);
        const P2 wl[4] = {{-30.3, -21.0}, {-6.9, -21.0}, {-6.9, -1.0}, {-30.3, -1.0}};
        e_block(mb, wl, 4, lounge, 2, 3.6, 0.9, 0x0Au, false);
        const P2 pg[4] = {{-6.9, -58.0}, {0.9, -58.0}, {0.9, 13.0}, {-6.9, 13.0}};
        const Storey pst[2] = {{0, EG, ST_PLAIN}, {EG, EM, ST_MAIN}};
        e_block(mb, pg, 4, pst, 2, 4.0, 0.9, 0x04u, false);
        P2 el[16]; int ne = 0;                                                                     // the East Lounge, its apse towards the lake
        el[ne++] = P2{0.9, -21.0}; el[ne++] = P2{25.3, -21.0};
        for (int i = 0; i <= 6; i++) { const double a = -PI / 2 + PI * i / 6; el[ne++] = P2{25.3 + 6.0 * m_cos(a), -11.0 + 6.0 * m_sin(a)}; }
        el[ne++] = P2{25.3, -1.0}; el[ne++] = P2{0.9, -1.0};
        e_block(mb, el, ne, lounge, 2, 3.6, 0.9, 1u << (ne - 1), false);
        // the garden between, over the garage (lawn and walks), and the terraces' balustrades are left to the scene's ground
    }
    // ---- Unit No. 2 (1924) along Berwyn Avenue ----
    {
        const double AW = -37.7, AE = 64.0, AN = 19.94, AS = 35.0, PU0 = 6.3, PU1 = 27.7, PN = 16.6, PS = 38.3, MU0 = -15.1, MU1 = 46.5;
        const double EL = 5.5, EH = 2.75, Q = 0.70711, cut = EH / Q;                               // the forked ends' wings: their length out and half width
        // the outline of floors 3 to 8, clockwise from the north-west wing: the forked ends, the centre bays on both faces
        P2 lo[40]; int nl = 0;
        auto wing = [&](P2 c, double du, double dv) {                                              // a corner's diagonal wing (du, dv: out from the corner);
            const P2 d{du * Q, dv * Q}, m{d.v, -d.u};                                              // going round clockwise its +m side comes first
            lo[nl++] = P2{c.u + d.u * EL + m.u * EH, c.v + d.v * EL + m.v * EH}; lo[nl++] = P2{c.u + d.u * EL - m.u * EH, c.v + d.v * EL - m.v * EH};
        };
        lo[nl++] = P2{AW, AN + cut}; wing(P2{AW, AN}, -1, -1); lo[nl++] = P2{AW + cut, AN};
        lo[nl++] = P2{PU0, AN}; lo[nl++] = P2{PU0, PN}; lo[nl++] = P2{PU1, PN}; lo[nl++] = P2{PU1, AN};
        lo[nl++] = P2{AE - cut, AN}; wing(P2{AE, AN}, 1, -1); lo[nl++] = P2{AE, AN + cut};
        lo[nl++] = P2{AE, AS - cut}; wing(P2{AE, AS}, 1, 1); lo[nl++] = P2{AE - cut, AS};
        lo[nl++] = P2{PU1, AS}; lo[nl++] = P2{PU1, PS}; lo[nl++] = P2{PU0, PS}; lo[nl++] = P2{PU0, AS};
        lo[nl++] = P2{AW + cut, AS}; wing(P2{AW, AS}, -1, 1); lo[nl++] = P2{AW, AS - cut};
        const Storey st[8] = {{0, EG, ST_SHOPS}, {EG, EM, ST_MAIN}, {EM, EM + EF, ST_ROOMS}, {EM + EF, EM + 2 * EF, ST_ROOMS}, {EM + 2 * EF, EM + 3 * EF, ST_ROOMS},
                              {EM + 3 * EF, EM + 4 * EF, ST_ROOMS}, {EM + 4 * EF, EM + 5 * EF, ST_ROOMS}, {EM + 5 * EF, E8, ST_ROOMS}};
        e_block(mb, lo, nl, st, 8, 3.1, share);
        // the ends' wings rise a storey higher under hipped tile roofs [ESTIMATED: the photograph of about 1924]
        const P2 corners[4] = {{AW, AN}, {AE, AN}, {AE, AS}, {AW, AS}}; const double dd[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (int k = 0; k < 4; k++) {
            const P2 d{dd[k][0] * Q, dd[k][1] * Q}, m{d.v, -d.u}, c = corners[k];
            P2 pv[4] = {{c.u + m.u * EH, c.v + m.v * EH}, {c.u + d.u * EL + m.u * EH, c.v + d.v * EL + m.v * EH}, {c.u + d.u * EL - m.u * EH, c.v + d.v * EL - m.v * EH}, {c.u - m.u * EH, c.v - m.v * EH}};
            const Storey ps[1] = {{E8, E8 + EF + 0.4, ST_ROOMS}};
            const P2 in = mid(pv, 4);
            for (int i = 0; i < 4; i++) { Wall w = wall_ab(pv[i], pv[(i + 1) % 4], in); const P2 nn = out_n(pv, 4, i); w.n = H(nn.u, nn.v); if (i == 3) rect(mb, w, 0, w.len, E8, E8 + EF + 0.4, 0, ES); else e_wall(mb, w, 0, w.len, ps, 1, 3.1, share); }
            hip(mb, pv, 4, E8 + EF + 0.75, 2.4, 1.0, ETILE);
            const double py[4] = {E8 + EF + 0.4, E8 + EF + 0.4, E8 + EF + 0.75, E8 + EF + 0.75}, pd[4] = {0, 0.25, 0.25, 0};
            if (CLOSE) band(mb, pv, 4, py, pd, 4, ET);
        }
        // the middle, floors 9 to 16, and the centre bays through them
        P2 mp[12] = {{MU0, AN}, {PU0, AN}, {PU0, PN}, {PU1, PN}, {PU1, AN}, {MU1, AN}, {MU1, AS}, {PU1, AS}, {PU1, PS}, {PU0, PS}, {PU0, AS}, {MU0, AS}};
        Storey ms[8]; for (int k = 0; k < 8; k++) ms[k] = Storey{E8 + k * EF, E8 + (k + 1) * EF, ST_ROOMS};
        ms[0].y0 = E8 + 0.4;
        e_block(mb, mp, 12, ms, 8, 3.1, share);
        // the stair towers over the middle's ends [ESTIMATED]
        for (int e = 0; e < 2; e++) {
            const double u0 = e ? MU1 - 6.0 : MU0 + 1.0, u1 = u0 + 5.0, v0 = 25.0, v1 = 30.0;
            const P2 tp[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            const P2 in = mid(tp, 4);
            for (int i = 0; i < 4; i++) { Wall w = wall_ab(tp[i], tp[(i + 1) % 4], in); const Storey s1[1] = {{E16 + 0.4, E16 + 3.4, ST_PLAIN}}; e_wall(mb, w, 0, w.len, s1, 1, 3.0, 0.2); }
            belvedere(mb, (u0 + u1) / 2, (v0 + v1) / 2, 2.5, E16 + 3.4, E16 + 6.4, false);
            const P2 rp[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            hip(mb, rp, 4, E16 + 6.4, 2.0, 0.8, ETILE);
        }
        // the tower over the centre, floors 17 to 19, and its crown: a setback storey with corner piers, the belvedere, the flag
        const P2 tp[4] = {{PU0, PN}, {PU1, PN}, {PU1, PS}, {PU0, PS}};
        Storey ts[3]; for (int k = 0; k < 3; k++) ts[k] = Storey{E16 + k * EF, E16 + (k + 1) * EF, ST_ROOMS};
        ts[0].y0 = E16 + 0.4;
        e_block(mb, tp, 4, ts, 3, 3.1, share);
        const double cu = (PU0 + PU1) / 2, cv = (PN + PS) / 2, k0 = E19 + 0.4, k1 = k0 + 3.6, k2 = k1 + 4.6;
        {
            const P2 sp[4] = {{cu - 8.0, cv - 8.0}, {cu + 8.0, cv - 8.0}, {cu + 8.0, cv + 8.0}, {cu - 8.0, cv + 8.0}};
            const P2 in = mid(sp, 4);
            for (int i = 0; i < 4; i++) {
                Wall w = wall_ab(sp[i], sp[(i + 1) % 4], in);
                const Hole hs[3] = {{3.0, 5.0, k0 + 0.8, k1 - 0.6}, {7.0, 9.0, k0 + 0.8, k1 - 0.6}, {11.0, 13.0, k0 + 0.8, k1 - 0.6}};
                holed(mb, w, 0, w.len, k0 - 0.4, k1, hs, 3, FLOOD_Y);
                for (int j = 0; j < 3; j++) window(mb, w, hs[j], 0.4, 1, 1, FLOOD_RD, FLOOD_Y, EDARK, 0.0);
                if (CLOSE) { block(mb, w, -0.4, 1.6, k0 - 0.4, k1 + 1.4, 0, 0.4, FLOOD_Y); block(mb, w, 14.4, 16.4, k0 - 0.4, k1 + 1.4, 0, 0.4, FLOOD_Y); }
            }
            const double py[4] = {k1, k1, k1 + 0.45, k1 + 0.45}, pd[4] = {0, 0.4, 0.4, 0};
            band(mb, sp, 4, py, pd, 4, FLOOD_Y);
            lid(mb, sp, 4, k1 + 0.3, EROOF);
            belvedere(mb, cu, cv, 3.4, k1 + 0.45, k2, true);
            const P2 rp[4] = {{cu - 3.4, cv - 3.4}, {cu + 3.4, cv - 3.4}, {cu + 3.4, cv + 3.4}, {cu - 3.4, cv + 3.4}};
            hip(mb, rp, 4, k2, 3.0, 0.9, FLOOD_R);
            post(mb, cu, cv, 0.16, k2 + 2.6, k2 + 10.0, K(0.75, 0.75, 0.72));
        }
        // the main floor's spread: the foyer along the north side, the shops and their terrace along Berwyn and Sheridan Road
        const Storey two[2] = {{0, EG, ST_PLAIN}, {EG, EM, ST_MAIN}}, shops[1] = {{0, EG, ST_SHOPS}};
        const P2 fo[4] = {{-26.0, 13.0}, {55.0, 13.0}, {55.0, AN}, {-26.0, AN}};
        e_block(mb, fo, 4, two, 2, 4.0, 0.9, 0x04u, false);
        const P2 bs[4] = {{AW + cut + 0.5, AS}, {AE - cut - 0.5, AS}, {AE - cut - 0.5, 39.6}, {AW + cut + 0.5, 39.6}};
        e_block(mb, bs, 4, shops, 1, 4.6, 0.9, 0x01u, false);
        const P2 ws[4] = {{-43.0, AN + cut + 0.5}, {AW, AN + cut + 0.5}, {AW, AS - cut - 0.5}, {-43.0, AS - cut - 0.5}};
        e_block(mb, ws, 4, shops, 1, 3.6, 0.9, 0x02u, false);
        if (CLOSE) {                                                                               // the shops' awnings, striped
            for (int e = 0; e < 2; e++) {
                const P2 a = e ? P2{AE - cut - 0.5, 39.6} : P2{-43.0, AS - cut - 0.5}, b = e ? P2{AW + cut + 0.5, 39.6} : P2{-43.0, AN + cut + 0.5};
                const P2 nn = e ? P2{0, 1} : P2{-1, 0}; const double L = m_sqrt((b.u - a.u) * (b.u - a.u) + (b.v - a.v) * (b.v - a.v));
                const int n = (int)(L / 4.6);
                for (int i = 0; i < n; i++) {
                    const double f0 = (i + 0.12) / n, f1 = (i + 0.88) / n;
                    const P2 p0{a.u + (b.u - a.u) * f0, a.v + (b.v - a.v) * f0}, p1{a.u + (b.u - a.u) * f1, a.v + (b.v - a.v) * f1};
                    face(mb, P(p0.u, p0.v, 3.5), P(p1.u, p1.v, 3.5), P(p1.u + nn.u * 1.4, p1.v + nn.v * 1.4, 2.7), P(p0.u + nn.u * 1.4, p0.v + nn.v * 1.4, 2.7), i % 2 ? K(0.30, 0.40, 0.32) : K(0.62, 0.20, 0.15), H(nn.u, nn.v) + UP * 2.0);
                }
            }
        }
    }
    // ---- the Beach Walk: the marble dance floor along the shore, its balustrades and lamps, the band shell at its south end ----
    {
        const P2 c{50.7, -19.3}, d{0.222, 0.975}, m{0.975, -0.222}; const double hl = 28.0, hwid = 7.0;
        auto Q2 = [&](double a, double b) { return P2{c.u + d.u * a + m.u * b, c.v + d.v * a + m.v * b}; };
        const P2 f0 = Q2(-hl, -hwid), f1 = Q2(-hl, hwid), f2 = Q2(hl, hwid), f3 = Q2(hl, -hwid);
        flat(mb, f0.u, f0.v, f1.u, f1.v, f2.u, f2.v, f3.u, f3.v, 0.35, EMARBLE);
        if (CLOSE) for (int e = -1; e <= 1; e += 2) {                                              // the balustrades on its long sides
            const P2 a = Q2(-hl, e * (hwid + 0.3)), b = Q2(hl, e * (hwid + 0.3));
            Wall w = wall_ab(a, b, c);
            block(mb, w, 0, w.len, FY, 1.0, -0.25, 0.0, ESTONE);
            for (int i = 0; i <= 7; i++) {                                                         // lamp standards, their globes
                const double s = w.len * i / 7; const V3 q = w.W(s, 0, -0.12); const double qu = dot(q - C, E), qv = dot(q - C, S);
                post(mb, qu, qv, 0.14, 1.0, 4.2, EIRON);
                box(mb, qu - 0.22, qu + 0.22, qv - 0.22, qv + 0.22, 4.2, 4.6, BULB, BULB);
            }
            for (int i = 0; i < 42; i++) {                                                         // the strings of coloured lights between them
                const double s = w.len * (i + 0.5) / 42; const double sag = 3.6 - 0.35 * m_sin(PI * (i % 6) / 6.0);
                rect(mb, w, s - 0.07, s + 0.07, sag - 0.07, sag + 0.07, 0.05, i % 2 ? RED_BULB : BULB);
            }
        }
        // the band shell: half a dome opening to the floor, its ribs light and dark by turns [size ESTIMATED from the postcard]
        const P2 bc = Q2(hl + 3.0, 0); const double R = 6.5; const int nseg = CLOSE ? 8 : 4, nr = CLOSE ? 5 : 2;
        for (int i = 0; i < nseg; i++) for (int j = 0; j < nr; j++) {
            const double t0 = PI * i / nseg, t1 = PI * (i + 1) / nseg, p0 = PI / 2 * j / nr, p1 = PI / 2 * (j + 1) / nr;
            auto pt = [&](double t, double p) { const double ca = m_cos(t), sa = m_sin(t); const P2 dir{m.u * ca + d.u * sa, m.v * ca + d.v * sa};
                                                 return P(bc.u + dir.u * R * m_cos(p), bc.v + dir.v * R * m_cos(p), 0.35 + R * m_sin(p) * 1.1); };
            const V3 q0 = pt(t0, p0), q1 = pt(t1, p0), q2 = pt(t1, p1), q3 = pt(t0, p1), cen = P(bc.u, bc.v, 0.35);
            const V3 inward = cen - (q0 + q2) * 0.5;
            auto out = [&](V3 q) { return cen + (q - cen) * 1.03; };
            face(mb, q0, q1, q2, q3, scale(K(0.86, 0.72, 0.48), 0.9 + 0.12 * ((i + j) % 2)), inward);     // its inside, towards the floor
            face(mb, out(q0), out(q1), out(q2), out(q3), scale(ES, 0.85), inward * -1.0);                     // its back
        }
        box(mb, bc.u - 4.5, bc.u + 4.5, bc.v - 4.5, bc.v + 1.0, FY, 1.2, ESTONE, EMARBLE);                    // the stage
        for (int e = 0; e < 2; e++) {                                                              // the floor's ends, down to the ground
            const P2 a = e ? f2 : f0, b = e ? f3 : f1;
            face(mb, P(a.u, a.v, FY), P(b.u, b.v, FY), P(b.u, b.v, 0.35), P(a.u, a.v, 0.35), scale(ESTONE, 0.9), H(d.u, d.v) * (e ? 1.0 : -1.0));
        }
    }
    // ---- the tennis courts in the gardens to the north, by the Apartments: six of red clay in two rows, white lines, nets and
    // wire fences [ESTIMATED: the light rectangles on the air photograph of 1938, the colour postcard of the grounds] ----
    for (int r = 0; r < 2; r++) {
        const double v0 = r ? -367.0 : -404.0, v1 = v0 + 34.0, u0 = -21.0, u1 = 31.0;
        double hi = -1e9, lo = 1e9;                                                                // each row laid level, a low terrace where the ground falls
        for (int a = 0; a <= 4; a++) for (int b = 0; b <= 2; b++) { const double g = gy(u0 + (u1 - u0) * a / 4, v0 + (v1 - v0) * b / 2); hi = m_max(hi, g); lo = m_min(lo, g); }
        const double y = hi + 0.08;
        box(mb, u0, u1, v0, v1, lo - 0.6, y, K(0.58, 0.33, 0.23), K(0.66, 0.36, 0.24));
        if (!CLOSE) continue;
        const Col LN = K(0.92, 0.90, 0.86); const double lw = 0.06, ly = y + 0.02;
        auto line = [&](double ua, double va, double ub, double vb) { flat(mb, ua, va, ub, va, ub, vb, ua, vb, ly, LN); };
        for (int i = 0; i < 3; i++) {
            const double cu = u0 + (i + 0.5) * (u1 - u0) / 3, cv = (v0 + v1) / 2;
            for (int e = -1; e <= 1; e += 2) {
                line(cu + e * 5.49 - lw, cv - 11.89, cu + e * 5.49 + lw, cv + 11.89);             // the doubles' side lines
                line(cu + e * 4.115 - lw, cv - 11.89, cu + e * 4.115 + lw, cv + 11.89);           // the singles'
                line(cu - 5.49, cv + e * 11.89 - lw, cu + 5.49, cv + e * 11.89 + lw);             // the base lines
                line(cu - 4.115, cv + e * 6.40 - lw, cu + 4.115, cv + e * 6.40 + lw);             // the service lines
            }
            line(cu - lw, cv - 6.40, cu + lw, cv + 6.40);
            box(mb, cu - 6.4, cu + 6.4, cv - 0.03, cv + 0.03, y, y + 0.95, K(0.20, 0.20, 0.19), K(0.9, 0.9, 0.9));   // the net
            post(mb, cu - 6.4, cv, 0.08, y, y + 1.07, EIRON); post(mb, cu + 6.4, cv, 0.08, y, y + 1.07, EIRON);
        }
        const Col wire = rgb(0.25, 0.26, 0.25, 0.55);                                              // the fence, wire mesh as a dark see-through band
        auto fence = [&](V3 a, V3 b) { const V3 n = normalize(cross(b - a, UP)); u32 i0 = mb.vert(a, n, wire); mb.vert(b, n, wire); mb.vert(b + UP * 3.6, n, wire); mb.vert(a + UP * 3.6, n, wire);
                                         mb.tri(i0, i0 + 1, i0 + 2, true); mb.tri(i0, i0 + 2, i0 + 3, true); };
        const double fu[4] = {u0, u1, u1, u0}, fv[4] = {v0, v0, v1, v1};
        for (int k = 0; k < 4; k++) {
            const int k2 = (k + 1) % 4; fence(P(fu[k], fv[k], y), P(fu[k2], fv[k2], y));
            for (int j = 0; j <= 6; j++) post(mb, fu[k] + (fu[k2] - fu[k]) * j / 6, fv[k] + (fv[k2] - fv[k]) * j / 6, 0.07, y, y + 3.6, EIRON);
        }
    }
    // ---- the walk along the top of the beach, north from the Beach Walk to the courts, and its strings of coloured lights (the
    // night postcard) [its line, posts and width ASSUMED] ----
    if (CLOSE) {
        const int n = 36; const double va = -50.0, vb = -334.0;
        V3 wa[37], wb[37];
        for (int i = 0; i <= n; i++) {
            const double v = va + (vb - va) * i / n; double l, w; shore_at(v, l, w);
            wa[i] = P(l - 4.8, v, gy(l - 4.8, v) + 0.15); wb[i] = P(l - 1.2, v, gy(l - 1.2, v) + 0.15);
        }
        for (int i = 0; i < n; i++) face(mb, wa[i], wb[i], wb[i + 1], wa[i + 1], scale(ESTONE, 0.93), UP);
        V3 top[10]; int nt = 0;
        for (int i = 0; i <= n; i += 4) {                                                          // the posts, every 32 m, on its lake side
            const double v = va + (vb - va) * i / n; double l, w; shore_at(v, l, w);
            const double g = gy(l - 0.9, v);
            post(mb, l - 0.9, v, 0.12, g - 0.3, g + 3.4, EIRON);
            box(mb, l - 1.08, l - 0.72, v - 0.18, v + 0.18, g + 3.4, g + 3.75, BULB, BULB);
            top[nt++] = P(l - 0.9, v, g + 3.3);
        }
        for (int i = 0; i + 1 < nt; i++)                                                           // the strings between them, red and white by turns
            for (int k = 1; k < 8; k++) {
                const double f = k / 8.0; const V3 q = top[i] + (top[i + 1] - top[i]) * f - UP * (1.1 * 4 * f * (1 - f));
                const double qu = dot(q - C, E), qv = dot(q - C, S), qy = q.y - C.y;
                const Col bc = k % 2 ? RED_BULB : BULB;                                            // (two small crossed squares)
                face(mb, P(qu - 0.11, qv, qy - 0.11), P(qu + 0.11, qv, qy - 0.11), P(qu + 0.11, qv, qy + 0.11), P(qu - 0.11, qv, qy + 0.11), bc, S);
                face(mb, P(qu, qv - 0.11, qy - 0.11), P(qu, qv + 0.11, qy - 0.11), P(qu, qv + 0.11, qy + 0.11), P(qu, qv - 0.11, qy + 0.11), bc, E);
            }
    }
    // ---- the pier, out from the beach into the lake, and its lamps [the air photograph of 1938 and the night postcard; ASSUMED
    // still standing in June 1950; its width and height ESTIMATED] ----
    {
        // (its deck kept 1.5 m over the beach and the lake as they are laid here, on today's ground: so it rises with them)
        const P2 a{95.0, -86.0}, b{214.0, -121.5};
        const double du = b.u - a.u, dv = b.v - a.v, L = m_sqrt(du * du + dv * dv); const P2 d{du / L, dv / L}, m{-d.v, d.u};
        const double hw = 1.6; const int ns = CLOSE ? 20 : 4;
        const Col WOOD = K(0.56, 0.51, 0.44), PILE = K(0.36, 0.33, 0.29);
        auto at = [&](double s, double t) { return P2{a.u + d.u * s + m.u * t, a.v + d.v * s + m.v * t}; };
        auto dy = [&](double s) { const P2 q = at(m_clamp(s, 0, L), 0); return gy(q.u, q.v) + 1.7; };
        auto deck = [&](double s0, double s1, double t0, double t1, double y0, double y1) {
            const P2 c0 = at(s0, t0), c1 = at(s1, t0), c2 = at(s1, t1), c3 = at(s0, t1);
            face(mb, P(c0.u, c0.v, y0), P(c1.u, c1.v, y1), P(c2.u, c2.v, y1), P(c3.u, c3.v, y0), WOOD, UP);
            if (CLOSE) { face(mb, P(c0.u, c0.v, y0 - 0.35), P(c1.u, c1.v, y1 - 0.35), P(c1.u, c1.v, y1), P(c0.u, c0.v, y0), scale(WOOD, 0.8), H(-m.u, -m.v));
                         face(mb, P(c3.u, c3.v, y0 - 0.35), P(c2.u, c2.v, y1 - 0.35), P(c2.u, c2.v, y1), P(c3.u, c3.v, y0), scale(WOOD, 0.8), H(m.u, m.v)); }
        };
        for (int i = 0; i < ns; i++) { const double s0 = L * i / ns, s1 = L * (i + 1) / ns; deck(s0, s1, -hw, hw, dy(s0), dy(s1)); }
        deck(L - 2.0, L + 5.0, -4.5, 4.5, dy(L), dy(L));                                           // the platform at its end
        {                                                                                          // the ramp down to the sand
            const P2 c0 = at(-9, -hw), c1 = at(0, -hw), c2 = at(0, hw), c3 = at(-9, hw); const double y0 = gy(c0.u, c0.v) + 0.25;
            face(mb, P(c0.u, c0.v, y0), P(c1.u, c1.v, dy(0)), P(c2.u, c2.v, dy(0)), P(c3.u, c3.v, y0), WOOD, UP);
        }
        if (CLOSE) {
            for (double s = 3; s < L + 4.5; s += 6)                                                // the piles
                for (int e = -1; e <= 1; e += 2) { const P2 q = at(s, e * (s > L - 2 ? 4.1 : hw - 0.3)); post(mb, q.u, q.v, 0.28, gy(q.u, q.v) - 1.0, dy(s) - 0.35, PILE); }
            for (int e = -1; e <= 1; e += 2)                                                       // the rails: posts every 3 m and a top rail
                for (double s = 0; s < L - 2.0; s += 6.0) {
                    const double s1 = m_min(s + 6.0, L - 2.0); const P2 q0 = at(s, e * (hw - 0.05)), q1 = at(s1, e * (hw - 0.05));
                    post(mb, q0.u, q0.v, 0.1, dy(s), dy(s) + 1.0, WOOD);
                    face(mb, P(q0.u, q0.v, dy(s) + 0.9), P(q1.u, q1.v, dy(s1) + 0.9), P(q1.u, q1.v, dy(s1) + 1.04), P(q0.u, q0.v, dy(s) + 1.04), WOOD, H(m.u * e, m.v * e));
                    face(mb, P(q0.u, q0.v, dy(s) + 0.45), P(q1.u, q1.v, dy(s1) + 0.45), P(q1.u, q1.v, dy(s1) + 0.53), P(q0.u, q0.v, dy(s) + 0.53), WOOD, H(m.u * e, m.v * e));
                }
            for (int k = 0; k * 15.0 < L + 3; k++) {                                              // the lamps, by turns on either side
                const double s = k * 15.0 + 2.0; const P2 q = at(s, (k % 2 ? 1 : -1) * (hw - 0.1));
                post(mb, q.u, q.v, 0.1, dy(s), dy(s) + 3.3, EIRON);
                box(mb, q.u - 0.2, q.u + 0.2, q.v - 0.2, q.v + 0.2, dy(s) + 3.3, dy(s) + 3.7, BULB, BULB);
            }
        }
    }
    // ---- the beach and the lake of 1950 ----
    lake1950(mb);
}
}   // namespace

// ============================================================================================================================
// Nash Motors' main plant, Kenosha
// ============================================================================================================================
namespace {
// The frame: u east and v south (the avenues run true north here), its origin the record's point, 7 m west of our track and
// 3 m west of the southbound one, half way between 52nd Street (v = -398) and 60th Street (v = +410). Our track runs at
// u = 7.09 - 0.00154 v; the siding at 51st Street (the route's third track) 8.2 m to its west from v = -320 to +40. The walls
// along the tracks stand back 26 m either side of our track, as the air photograph of 1956 shows them with the Nash sidings
// between (ESTIMATED to about 5 m).
const Col NBRICK = K(0.55, 0.30, 0.22), NBRICK2 = K(0.50, 0.28, 0.21), NCREAM = K(0.82, 0.76, 0.63), NCONC = K(0.78, 0.75, 0.68), NROOF = K(0.25, 0.24, 0.23),
          NSASH = K(0.40, 0.41, 0.40), NSKY = K(0.46, 0.52, 0.55), NSTEEL = K(0.30, 0.31, 0.32), NSILVER = K(0.74, 0.76, 0.76), NDOOR = K(0.24, 0.22, 0.20),
          NCAR = K(0.42, 0.24, 0.17), NBALLAST = K(0.34, 0.32, 0.30), NRAIL = K(0.30, 0.27, 0.24);
const double NW_U = -19.0, NE_U = 33.0;                                                             // the walls along the tracks
int NSEQ = 0;
// factory windows: steel sash of many lights, `share` of them lit at night (the plant worked two shifts)
Col fglass(int i, int j, double share) { return glass(i, j, share, Col{46, 52, 55, 255}); }      // (dark enough to light as a pane, gfx.h)
// a wall the train passes close by (within 70 m of the tracks, which run about u = 5): drawn with its sash bars and piers;
// those farther off have plain panes
bool rich(const Wall& w) { const V3 m = w.W(w.len / 2, 0); return m_abs(dot(m - C, E) - 5.0) < 70.0; }
// a plain pane's mullion and transom, d in front of the wall's plane
void cross_bars(MeshBuilder& mb, const Wall& w, const Hole& h, double d) {
    const double sc = (h.s0 + h.s1) / 2, yc = (h.y0 + h.y1) / 2;
    rect(mb, w, sc - 0.06, sc + 0.06, h.y0, h.y1, d, NSASH); rect(mb, w, h.s0, h.s1, yc - 0.06, yc + 0.06, d, NSASH);
}
// a factory wall from s0 to s1, brick from the foot to `top`: a window to each bay of `bay` metres (y0..y1 over the ground),
// piers between them; every `door`th bay a loading door instead (0: none)
void f_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double top, double bay, double y0, double y1, int door, double share, Col brick, int nc = 4, int nr = 3, bool piers = true) {
    const double L = s1 - s0; const int nb = (int)m_max(1.0, m_floor(L / bay + 0.5)); const double bw = L / nb; const int id = NSEQ++;
    if (!CLOSE) { rect(mb, w, s0, s1, FY, top, 0, brick); return; }
    const bool near = rich(w);
    Hole h[64]; int nh = 0; bool dr[64];
    for (int i = 0; i < nb && nh < 64; i++) {
        const double sc = s0 + (i + 0.5) * bw; const bool isd = door > 0 && i % door == door / 2;
        dr[nh] = isd;
        h[nh++] = isd ? Hole{sc - 1.8, sc + 1.8, 0.0, 4.4} : Hole{sc - bw * 0.36, sc + bw * 0.36, y0, y1};
    }
    holed(mb, w, s0, s1, FY, top, h, nh, brick);
    for (int i = 0; i < nh; i++) {
        if (dr[i]) { window(mb, w, h[i], 0.25, 1, 1, NDOOR, brick, NDOOR, 0.0); if (near) for (int k = 1; k < 6; k++) rect(mb, w, h[i].s0, h[i].s1, k * 0.73 - 0.03, k * 0.73 + 0.03, -0.23, scale(NDOOR, 0.7)); continue; }
        window(mb, w, h[i], 0.2, nc, nr, fglass(id * 37 + i, 3, share), brick, NSASH, near ? 0.05 : 0.0);
        if (!near) cross_bars(mb, w, h[i], -0.18);
        if (near) rect(mb, w, h[i].s0 - 0.06, h[i].s1 + 0.06, h[i].y0 - 0.14, h[i].y0, 0.06, NCONC);    // the sill
    }
    if (piers && near) for (int i = 0; i <= nb; i++) { const double x = s0 + i * bw; block(mb, w, m_max(s0, x - 0.35), m_min(s1, x + 0.35), FY, top - 0.3, 0, 0.22, scale(brick, 1.05), false); }
}
// a sawtooth roof over the rectangle u0..u1 by v0..v1: teeth of `pitch` running east and west, each glazed upright facing
// north (from the eaves at y0 to the ridge at y1) and roofed down to the south; the teeth's gables close its east and west
// walls (gw: which of them to close: 1 west, 2 east)
void sawtooth(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, double pitch, double share, Col brick, int gw = 3) {
    const int n = (int)m_max(1.0, m_floor((v1 - v0) / pitch + 0.5)); const double p = (v1 - v0) / n; const int id = NSEQ++;
    for (int i = 0; i < n; i++) {
        const double a = v0 + i * p, b = a + p;
        // the roof: from the ridge at its north edge down to the eaves at the next tooth
        face(mb, P(u0, a, y1), P(u1, a, y1), P(u1, b, y0), P(u0, b, y0), i % 2 ? NROOF : scale(NROOF, 1.06), UP + S * ((y1 - y0) / p));
        // the glazing, facing north: lit at night as the shops behind it are
        Col g = fglass(id * 53 + i, 7, share);
        if (i == 0) g = scale(brick, 0.95);                                                      // (the first tooth's upright is the north wall's top)
        face(mb, P(u0, a, y0), P(u1, a, y0), P(u1, a, y1), P(u0, a, y1), CLOSE ? g : scale(NSKY, 0.8), S * -1.0);
        if (CLOSE && i > 0) {
            face(mb, P(u0, a - 0.02, y0 + (y1 - y0) * 0.5 - 0.06), P(u1, a - 0.02, y0 + (y1 - y0) * 0.5 - 0.06), P(u1, a - 0.02, y0 + (y1 - y0) * 0.5 + 0.06), P(u0, a - 0.02, y0 + (y1 - y0) * 0.5 + 0.06), NSASH, S * -1.0);
            face(mb, P(u0, a - 0.02, y1 - 0.2), P(u1, a - 0.02, y1 - 0.2), P(u1, a - 0.02, y1), P(u0, a - 0.02, y1), NROOF, S * -1.0);
        }
        // the gables on the end walls
        if (gw & 1) tri(mb, P(u0, a, y0), P(u0, a, y1), P(u0, b, y0), brick, E * -1.0);
        if (gw & 2) tri(mb, P(u1, a, y0), P(u1, a, y1), P(u1, b, y0), brick, E);
    }
}
// a sawtooth shop: brick walls with windows round u0..u1 by v0..v1 up to the eaves, the sawtooth roof over it; `walls` which
// walls to draw (1 north, 2 east, 4 south, 8 west), `door` loading doors on the walls along the tracks
void shop(MeshBuilder& mb, double u0, double u1, double v0, double v1, double ye, double yr, double share, unsigned walls = 15, int doorW = 0, int doorE = 0) {
    const double bay = 7.62, wy0 = 1.8, wy1 = ye - 1.2;
    const P2 in{(u0 + u1) / 2, (v0 + v1) / 2};
    if (walls & 1) { Wall w = wall_ab(P2{u0, v0}, P2{u1, v0}, in); f_wall(mb, w, 0, w.len, ye, bay, wy0, wy1, 0, share, NBRICK); }
    if (walls & 2) { Wall w = wall_ab(P2{u1, v0}, P2{u1, v1}, in); f_wall(mb, w, 0, w.len, ye, bay, wy0, wy1, doorE, share, NBRICK); }
    if (walls & 4) { Wall w = wall_ab(P2{u1, v1}, P2{u0, v1}, in); f_wall(mb, w, 0, w.len, ye, bay, wy0, wy1, 0, share, NBRICK); }
    if (walls & 8) { Wall w = wall_ab(P2{u0, v1}, P2{u0, v0}, in); f_wall(mb, w, 0, w.len, ye, bay, wy0, wy1, doorW, share, NBRICK); }
    if (CLOSE) {                                                                                   // the coping along the eaves
        if (walls & 2) box(mb, u1 - 0.1, u1 + 0.25, v0, v1, ye - 0.05, ye + 0.15, NCONC, NCONC);
        if (walls & 8) box(mb, u0 - 0.25, u0 + 0.1, v0, v1, ye - 0.05, ye + 0.15, NCONC, NCONC);
    }
    sawtooth(mb, u0, u1, v0, v1, ye, yr, CLOSE ? 7.62 : 22.9, share, NBRICK, 3);
}
// a long range with a monitor roof: walls to the eaves ye, a low gabled roof to yr and a glazed monitor along its ridge,
// running east and west from u0 to u1
void ranged(MeshBuilder& mb, double u0, double u1, double v0, double v1, double ye, double yr, double share, unsigned walls) {
    const P2 in{(u0 + u1) / 2, (v0 + v1) / 2}; const double vm = (v0 + v1) / 2, mw = (v1 - v0) * 0.16, ym = yr + 2.6;
    if (walls & 1) { Wall w = wall_ab(P2{u0, v0}, P2{u1, v0}, in); f_wall(mb, w, 0, w.len, ye, 6.1, 1.8, ye - 1.0, 0, share, NBRICK); }
    if (walls & 4) { Wall w = wall_ab(P2{u1, v1}, P2{u0, v1}, in); f_wall(mb, w, 0, w.len, ye, 6.1, 1.8, ye - 1.0, 0, share, NBRICK); }
    for (int e = 0; e < 2; e++) {                                                                  // the gable ends: brick, windows, a door
        if (!(walls & (e ? 2u : 8u))) continue;
        const double u = e ? u1 : u0;
        Wall w = wall_ab(P2{u, e ? v0 : v1}, P2{u, e ? v1 : v0}, in);
        f_wall(mb, w, 0, w.len, ye, 6.0, 1.8, ye - 1.0, 3, share, NBRICK);
        tri(mb, P(u, v0, ye), P(u, v1, ye), P(u, vm, yr), NBRICK, E * (e ? 1.0 : -1.0));
        face(mb, P(u, vm - mw, yr - (yr - ye) * mw / (vm - v0)), P(u, vm + mw, yr - (yr - ye) * mw / (vm - v0)), P(u, vm + mw, ym), P(u, vm - mw, ym), NBRICK, E * (e ? 1.0 : -1.0));
    }
    face(mb, P(u0, v0, ye), P(u1, v0, ye), P(u1, vm, yr), P(u0, vm, yr), NROOF, UP + S * -1.0);
    face(mb, P(u0, vm, yr), P(u1, vm, yr), P(u1, v1, ye), P(u0, v1, ye), scale(NROOF, 0.92), UP + S);
    // the monitor: glazed sides, its own low roof
    const double ys = yr - (yr - ye) * mw / (vm - v0);
    Col g = fglass(NSEQ * 7, 9, share);
    face(mb, P(u0, vm - mw, ys), P(u1, vm - mw, ys), P(u1, vm - mw, ym - 0.4), P(u0, vm - mw, ym - 0.4), CLOSE ? g : NSKY, S * -1.0);
    face(mb, P(u0, vm + mw, ys), P(u1, vm + mw, ys), P(u1, vm + mw, ym - 0.4), P(u0, vm + mw, ym - 0.4), CLOSE ? g : NSKY, S);
    face(mb, P(u0, vm - mw - 0.4, ym - 0.4), P(u1, vm - mw - 0.4, ym - 0.4), P(u1, vm, ym), P(u0, vm, ym), scale(NROOF, 1.08), UP + S * -1.0);
    face(mb, P(u0, vm, ym), P(u1, vm, ym), P(u1, vm + mw + 0.4, ym - 0.4), P(u0, vm + mw + 0.4, ym - 0.4), NROOF, UP + S);
}
// a block of several storeys: walls of windows from storey to storey (a daylight factory), a parapet, a flat roof. `walls`
// (1 north, 2 east, 4 south, 8 west) have windows, the others are blank; those of `high` stand only from highY up (an
// adjoining roof hides the rest)
void storeyed(MeshBuilder& mb, double u0, double u1, double v0, double v1, int ns, double g, double fh, Col wall, double bay, double share, unsigned walls, unsigned high = 0, double highY = 11.0) {
    const P2 in{(u0 + u1) / 2, (v0 + v1) / 2}; const double top = g + (ns - 1) * fh;
    const P2 c[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    for (int i = 0; i < 4; i++) {
        Wall w = wall_ab(c[i], c[(i + 1) % 4], in);
        const double fromY = (high & (1u << i)) ? highY : 0;
        if (!(walls & (1u << i))) { rect(mb, w, 0, w.len, fromY > 0 ? fromY : FY, top + 1.0, 0, wall); continue; }
        if (!CLOSE) {
            rect(mb, w, 0, w.len, fromY > 0 ? fromY : FY, top + 1.0, 0, wall);
            for (int k = 0; k < ns; k++) { const double y = k == 0 ? 1.2 : g + (k - 1) * fh + 1.0; if (y < fromY) continue; rect(mb, w, 1.0, w.len - 1.0, y, y + (k == 0 ? g - 2.0 : fh - 1.6), 0.06, fglass(NSEQ + i, k, share)); }
            continue;
        }
        const int nb = (int)m_max(1.0, m_floor(w.len / bay + 0.5)); const double bw = w.len / nb; const int id = NSEQ++;
        Hole h[160]; int nh = 0;
        for (int k = 0; k < ns; k++) {
            const double y0 = k == 0 ? 1.2 : g + (k - 1) * fh + 1.0, y1 = k == 0 ? g - 0.8 : g + k * fh - 0.6;
            if (y0 < fromY) continue;
            for (int j = 0; j < nb && nh < 160; j++) { const double sc = (j + 0.5) * bw; h[nh++] = Hole{sc - bw * 0.40, sc + bw * 0.40, y0, y1}; }
        }
        holed(mb, w, 0, w.len, fromY > 0 ? fromY : FY, top + 1.0, h, nh, wall);
        const bool near = rich(w);
        for (int j = 0; j < nh; j++) { window(mb, w, h[j], 0.22, 5, 4, fglass(id * 41 + j, j / nb, share), wall, NSASH, near ? 0.045 : 0.0); if (!near) cross_bars(mb, w, h[j], -0.2); }
        if (near) for (int j = 0; j <= nb; j++) block(mb, w, m_max(0.0, j * bw - 0.4), m_min(w.len, j * bw + 0.4), fromY > 0 ? fromY : FY, top + 1.0, 0, 0.18, scale(wall, 1.04), false);
    }
    const double py[4] = {top + 1.0, top + 1.0, top + 1.5, top + 1.5}, pd[4] = {0, 0.25, 0.25, 0};
    band(mb, c, 4, py, pd, 4, scale(wall, 1.05));
    lid(mb, c, 4, top + 0.6, NROOF);
}
// a factory stack of steel, its foot at y0: radius r, to y1; a red lamp on its top [ASSUMED]
void stack(MeshBuilder& mb, double u, double v, double r, double y0, double y1, Col c, bool lamp) {
    const double rr[5] = {r * 1.25, r * 1.05, r, r, r * 1.08}, yy[5] = {y0, y0 + 1.5, y0 + 3.0, y1 - 0.6, y1};
    if (!CLOSE) { const double r2[2] = {r * 1.1, r}, y2[2] = {y0, y1}; lathe(mb, u, v, r2, y2, 2, 5, c); return; }
    lathe(mb, u, v, rr, yy, 5, 10, c);
    if (lamp && CLOSE) box(mb, u - 0.2, u + 0.2, v - 0.2, v + 0.2, y1, y1 + 0.4, rgb(0.90, 0.10, 0.06, 0.0), rgb(0.90, 0.10, 0.06, 0.0));
}
// the "Nash" script, slanted, as on the bridge and the tank: strokes in a box `len` long and `ht` high, centred on o, reading
// along r with u up, seen from n
void nash_script(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, double len, double ht, double th, Col c) {
    // the strokes on a grid 10 long and 4 high, a slant of a quarter: N with its swash, a, s, h
    static const double S1[] = {0.2, 0.3, 0.8, 3.6, 1.0, 3.9, 1.6, 0.6, 2.2, 3.7, 2.6, 3.9, 3.0, 3.4, -1};    // the N
    static const double S2[] = {4.6, 1.8, 3.9, 1.7, 3.6, 0.9, 4.0, 0.5, 4.6, 0.8, 4.8, 1.8, 4.9, 0.6, 5.3, 0.5, -1};     // the a
    static const double S3[] = {6.6, 1.7, 6.0, 1.8, 5.8, 1.4, 6.4, 1.0, 6.5, 0.6, 5.9, 0.4, 5.6, 0.6, -1};     // the s
    static const double S4[] = {7.0, 0.4, 7.4, 3.9, 7.3, 3.9, 7.2, 1.4, 7.9, 1.8, 8.3, 1.6, 8.2, 0.6, 8.6, 0.4, 9.6, 0.5, -1};    // the h, and its tail
    static const double* SS[4] = {S1, S2, S3, S4};
    for (int k = 0; k < 4; k++) {
        const double* s = SS[k];
        for (int i = 0; s[i + 2] >= 0; i += 2) {
            const double ax = (s[i] + s[i + 1] * 0.25 - 5.5) / 10 * len, ay = (s[i + 1] - 2) / 4 * ht, bx = (s[i + 2] + s[i + 3] * 0.25 - 5.5) / 10 * len, by = (s[i + 3] - 2) / 4 * ht;
            const double du = bx - ax, dv = by - ay, l = m_sqrt(du * du + dv * dv); if (l < 1e-6) continue;
            const double hx = -dv / l * th / 2, hy = du / l * th / 2, ex = du / l * th / 2, ey = dv / l * th / 2;
            auto Q = [&](double a, double b) { return o + r * a + u * b; };
            face(mb, Q(ax - ex - hx, ay - ey - hy), Q(bx + ex - hx, by + ey - hy), Q(bx + ex + hx, by + ey + hy), Q(ax - ex + hx, ay - ey + hy), c, n);
        }
    }
}
// a box car on a siding, along v, its middle at (u, v)
void boxcar(MeshBuilder& mb, double u, double v, Col c) {
    box(mb, u - 1.5, u + 1.5, v - 6.4, v + 6.4, 1.15, 4.1, c, scale(c, 0.8));
    box(mb, u - 1.1, u + 1.1, v - 5.8, v + 5.8, 0.25, 1.15, K(0.12, 0.11, 0.10), K(0.12, 0.11, 0.10));
    if (CLOSE) { rect(mb, Wall{P(u - 1.52, v - 1.0, 0), S * -1.0, E * -1.0, 2.0}, -1.0, 1.0, 1.4, 3.8, 0, scale(c, 0.85)); rect(mb, Wall{P(u + 1.52, v - 1.0, 0), S, E, 2.0}, -1.0, 1.0, 1.4, 3.8, 0, scale(c, 0.85)); }
}

void nash(MeshBuilder& mb) {
    const double share = 0.5;
    // ---- east of the tracks ----
    // the five-storey block at 52nd Street, the assembly building's north end: concrete piers, steel sash filling each bay
    // [storeys ESTIMATED from the photographs; the two tanks on its roof from the 1920s illustration, ASSUMED still there]
    storeyed(mb, NE_U, 128.0, -386.0, -331.0, 5, 5.0, 4.2, NCREAM, 6.1, share, 0x0Fu, 0x04u, 11.2);
    for (int e = 0; e < 2; e++) {
        const double tu = 70.0 + e * 32.0, tv = -360.0, ty = 5.0 + 4 * 4.2 + 0.6;
        for (int i = 0; i < 4; i++) post(mb, tu + (i % 2 ? 2.4 : -2.4), tv + (i / 2 ? 2.4 : -2.4), 0.3, ty, ty + 5.0, NSTEEL);
        const double rr[5] = {3.2, 3.2, 3.2, 3.4, 0.0}, yy[5] = {ty + 5.0, ty + 5.4, ty + 9.6, ty + 9.7, ty + 11.0};
        lathe(mb, tu, tv, rr, yy, 5, CLOSE ? 12 : 6, K(0.36, 0.30, 0.25));
        if (CLOSE) for (int k = 0; k < 3; k++) { const double rh[2] = {3.24, 3.24}, yh[2] = {ty + 6.0 + k * 1.3, ty + 6.15 + k * 1.3}; lathe(mb, tu, tv, rh, yh, 2, 12, NSTEEL); }
    }
    // the sawtooth assembly building: 52nd Street to about 56th, its side along the tracks with windows and loading doors, a
    // range of two storeys along 26th Avenue [ESTIMATED: the eaves 7.5 m, the ridges 11 m, teeth of 25 ft]
    shop(mb, NE_U, 118.0, -331.0, 100.0, 7.5, 11.0, share, 0x08u, 5, 0);
    storeyed(mb, 118.0, 128.0, -331.0, 100.0, 2, 4.8, 4.2, NBRICK, 6.1, share, 0x02u);
    // the south-east block, widening to the C&NW's tracks: sawtooth roofs stepped along that line
    shop(mb, NE_U, 220.0, 100.0, 215.0, 7.5, 11.0, share, 0x0Au, 6, 0);
    shop(mb, 66.0, 200.0, 215.0, 262.0, 7.5, 11.0, share, 0x0Au, 0, 0);
    shop(mb, 66.0, 290.0, 262.0, 300.0, 7.5, 11.0, share, 0x0Fu, 0, 0);
    shop(mb, 66.0, 215.0, 300.0, 340.0, 7.5, 11.0, share, 0x06u, 0, 0);
    shop(mb, 66.0, 160.0, 340.0, 380.0, 7.5, 11.0, share, 0x06u, 0, 0);
    shop(mb, 66.0, 120.0, 380.0, 405.0, 7.5, 11.0, share, 0x06u, 0, 0);
    // the office, at the corner of 25th Avenue and 57th Street; the old shops of the Jeffery works beyond 25th Avenue
    storeyed(mb, 200.0, 236.0, 216.0, 240.0, 3, 4.6, 4.0, K(0.42, 0.25, 0.19), 3.0, 0.4, 0x0Fu);
    storeyed(mb, 242.0, 330.0, 215.0, 262.0, 4, 4.6, 4.2, NBRICK, 5.2, share, 0x0Fu);
    // the power house by the tracks at the south end: tall arched windows, a monitor; its six stacks
    {
        const double u0 = 36.0, u1 = 66.0, v0 = 290.0, v1 = 402.0, top = 17.0;
        const P2 in{(u0 + u1) / 2, (v0 + v1) / 2}; const P2 c[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
        for (int i = 0; i < 4; i++) {
            Wall w = wall_ab(c[i], c[(i + 1) % 4], in);
            if (!CLOSE) { rect(mb, w, 0, w.len, FY, top, 0, NBRICK2); continue; }
            const int nb = (int)(w.len / 6.5); const double bw = w.len / nb; Hole h[24]; int nh = 0;
            for (int j = 0; j < nb && nh < 24; j++) { const double sc = (j + 0.5) * bw; h[nh++] = Hole{sc - 1.4, sc + 1.4, 3.0, 12.6}; }
            holed(mb, w, 0, w.len, FY, top, h, nh, NBRICK2);
            for (int j = 0; j < nh; j++) { arch_in(mb, w, (h[j].s0 + h[j].s1) / 2, 1.4, 3.0, 11.2, 0.3, NBRICK2, fglass(900 + i * 30 + j, 2, 0.8), 6); }
            for (int j = 0; j <= nb; j++) block(mb, w, m_max(0.0, j * bw - 0.5), m_min(w.len, j * bw + 0.5), FY, top - 0.4, 0, 0.3, scale(NBRICK2, 1.06), false);
        }
        const double py[4] = {top, top, top + 0.6, top + 0.6}, pd[4] = {0, 0.3, 0.3, 0};
        band(mb, c, 4, py, pd, 4, NCONC);
        lid(mb, c, 4, top + 0.3, NROOF);
        box(mb, u0 + 9.0, u1 - 9.0, v0 + 4.0, v1 - 4.0, top + 0.3, top + 3.0, NSKY, NROOF);            // the monitor
        for (int i = 0; i < 6; i++) stack(mb, 51.0, 302.0 + i * 16.0, 1.25, top + 3.0, 46.0, NSTEEL, i == 0 || i == 5);
    }
    // ---- west of the tracks ----
    // the engine test cells of 1942 at 30th Avenue and 52nd Street: a block of two storeys, the cells behind it, their stacks
    storeyed(mb, -268.0, -196.0, -386.0, -344.0, 2, 4.8, 4.2, NCREAM, 5.0, share, 0x0Fu);
    if (!CLOSE) box(mb, -266.0, -199.5, -338.0, -250.0, FY, 12.0, NCONC, NROOF);
    else for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) {
        const double u0 = -266.0 + c * 17.5, v0 = -338.0 + r * 32.0;
        box(mb, u0, u0 + 14.0, v0, v0 + 24.0, FY, 12.0, NCONC, NROOF);
        if (CLOSE) { Wall w{P(u0, v0, 0), E, S * -1.0, 14.0}; const Hole dh{5.0, 9.0, 0.0, 4.2}; window(mb, w, dh, 0.2, 1, 1, NDOOR, NCONC, NDOOR, 0.0); }
        box(mb, u0 + 5.6, u0 + 8.4, v0 + 10.0, v0 + 13.0, 12.0, 19.5, NSTEEL, scale(NSTEEL, 0.6));
    }
    // the shed on 52nd Street [ASSUMED standing by 1950], the covered bridge from it over the tracks to the assembly building
    {
        storeyed(mb, -184.0, NW_U, -386.0, -268.0, 3, 6.0, 5.0, K(0.74, 0.66, 0.52), 6.1, share, 0x0Fu);
        // the bridge: enclosed in ribbed sheet steel, its floor 11.6 m up (over the line's feeders, which the poles carry at
        // 10.5 m over the rail), on two steel bents clear of the tracks; "Nash" on both faces [the photograph's date
        // uncertain, ca. 1930-1954: ASSUMED there in 1950; its height ESTIMATED]
        const double b0 = -347.6, b1 = -343.4, y0 = 11.6, y1 = 15.0;
        box(mb, NW_U, NE_U, b0, b1, y0, y1, NSILVER, scale(NSILVER, 0.85));
        face(mb, P(NW_U, b0, y0), P(NE_U, b0, y0), P(NE_U, b1, y0), P(NW_U, b1, y0), scale(NSTEEL, 0.9), UP * -1.0);
        if (CLOSE) for (int s = 0; s < 2; s++) {
            const double v = s ? b1 + 0.03 : b0 - 0.03; const V3 nn = S * (s ? 1.0 : -1.0);
            for (double u = NW_U + 0.6; u < NE_U - 0.3; u += 1.2) face(mb, P(u - 0.06, v, y0), P(u + 0.06, v, y0), P(u + 0.06, v, y1), P(u - 0.06, v, y1), scale(NSILVER, 0.8), nn);
            for (int k = 0; k < 2; k++) {
                const double u = k ? 21.0 : -6.0; const V3 rr = s ? E : E * -1.0;                       // (to a reader's right)
                nash_script(mb, P(u, v + (s ? 0.05 : -0.05), (y0 + y1) / 2), rr, UP, nn, 8.0, 2.4, 0.32, K(0.28, 0.12, 0.10));
            }
        }
        for (int k = 0; k < 2; k++) {
            const double u = k ? 27.0 : -9.0;
            post(mb, u, b0 + 0.3, 0.45, FY, y0, NSTEEL); post(mb, u, b1 - 0.3, 0.45, FY, y0, NSTEEL);
            box(mb, u - 0.3, u + 0.3, b0, b1, y0 - 0.6, y0, NSTEEL, NSTEEL);
        }
    }
    // the hall of Building 30-35 (Auto Store and Loading), its roof lettered KENOSHA with an arrow to the north as an air marker
    // in 1937 [ASSUMED still there in 1950]
    {
        const double u0 = -265.0, u1 = -82.0, v0 = -143.0, v1 = -41.0, g = 8.5, top = g + 0.6 + 0.05;     // (the roof's face, storeyed's)
        storeyed(mb, u0, u1, v0, v1, 1, g, 4.0, NBRICK, 7.62, share, 0x0Fu);
        if (CLOSE) {
            const V3 o = P((u0 + u1) / 2 + 8.0, (v0 + v1) / 2, top);
            text3(mb, o, E, S * -1.0, UP, "KENOSHA", 22.0, 2.4, 1.6, K(0.86, 0.82, 0.62));
            const double au = u0 + 16.0, av = (v0 + v1) / 2;                                          // the arrow, pointing north
            face(mb, P(au - 0.9, av + 24.0, top), P(au + 0.9, av + 24.0, top), P(au + 0.9, av - 14.0, top), P(au - 0.9, av - 14.0, top), K(0.86, 0.82, 0.62), UP);
            tri(mb, P(au - 5.0, av - 14.0, top), P(au + 5.0, av - 14.0, top), P(au, av - 26.0, top), K(0.86, 0.82, 0.62), UP);
        }
    }
    // the wartime plant on 30th Avenue (bought by Nash in 1946): sawtooth roofs
    shop(mb, -272.0, -187.0, -36.0, 248.0, 7.5, 11.0, share, 0x0Fu, 0, 6);
    // the ranges along 60th Street: brick, monitor roofs, their gable ends to the tracks
    ranged(mb, -272.0, -70.0, 252.0, 284.0, 9.0, 11.0, share, 0x0Bu);
    ranged(mb, -272.0, -70.0, 288.0, 320.0, 9.0, 11.0, share, 0x0Au);
    ranged(mb, -272.0, -25.0, 324.0, 356.0, 9.0, 11.0, share, 0x0Au);
    ranged(mb, -272.0, NW_U, 360.0, 404.0, 10.0, 12.5, share, 0x0Eu);
    stack(mb, -150.0, 306.0, 1.6, 13.0, 41.0, K(0.42, 0.26, 0.20), true);                          // its boiler's stack [ESTIMATED]
    // a shed by the yard, and the water tower beside it: four legs, the tank with the Nash name towards the tracks
    box(mb, -79.0, -40.0, 196.0, 246.0, FY, 6.5, NBRICK, NROOF);
    {
        const double tu = -91.0, tv = 232.0, ty0 = 33.0, tr = 5.0;
        for (int i = 0; i < 4; i++) {
            const double a = PI / 4 + PI / 2 * i, ca = m_cos(a), sa = m_sin(a);
            const V3 f = P(tu + ca * 7.5, tv + sa * 7.5, FY), t = P(tu + ca * 4.2, tv + sa * 4.2, ty0 + 0.5);
            const V3 sd = normalize(cross(t - f, UP)) * 0.22;
            face(mb, f - sd, f + sd, t + sd, t - sd, NSTEEL, H(ca, sa));
            face(mb, f + sd, f - sd, t - sd, t + sd, NSTEEL, H(-ca, -sa));
        }
        if (CLOSE) for (int k = 1; k <= 3; k++) {                                                 // the struts between the legs
            const double y = ty0 * k / 4, rad = 7.5 - (7.5 - 4.2) * (y - FY) / (ty0 + 0.5 - FY);
            for (int i = 0; i < 4; i++) {
                const double a0 = PI / 4 + PI / 2 * i, a1 = a0 + PI / 2;
                const V3 p0 = P(tu + m_cos(a0) * rad, tv + m_sin(a0) * rad, y), p1 = P(tu + m_cos(a1) * rad, tv + m_sin(a1) * rad, y);
                const V3 nn = normalize(cross(p1 - p0, UP));
                face(mb, p0 - UP * 0.12, p1 - UP * 0.12, p1 + UP * 0.12, p0 + UP * 0.12, NSTEEL, nn);
                face(mb, p0 - UP * 0.12, p1 - UP * 0.12, p1 + UP * 0.12, p0 + UP * 0.12, NSTEEL, nn * -1.0);
            }
        }
        const double rr[7] = {0.0, 2.6, 4.4, tr, tr, tr + 0.15, 0.0}, yy[7] = {ty0 - 2.6, ty0 - 2.0, ty0 - 0.9, ty0, ty0 + 8.0, ty0 + 8.1, ty0 + 10.6};
        lathe(mb, tu, tv, rr, yy, 7, CLOSE ? 16 : 8, NSILVER);
        if (CLOSE) {
            const double br[2] = {tr + 0.9, tr + 0.9}, by[2] = {ty0 - 0.05, ty0 + 0.05};
            lathe(mb, tu, tv, br, by, 2, 16, NSTEEL);                                                // the balcony
            nash_script(mb, P(tu + tr + 0.08, tv, ty0 + 4.0), S * -1.0, UP, E, 7.4, 2.6, 0.34, K(0.18, 0.18, 0.20));    // towards the tracks
            nash_script(mb, P(tu - tr - 0.08, tv, ty0 + 4.0), S * 1.0, UP, E * -1.0, 7.4, 2.6, 0.34, K(0.18, 0.18, 0.20));
            box(mb, tu - 0.2, tu + 0.2, tv - 0.2, tv + 0.2, ty0 + 10.5, ty0 + 11.0, rgb(0.90, 0.10, 0.06, 0.0), rgb(0.90, 0.10, 0.06, 0.0));    // its red lamp [ASSUMED]
        }
    }
    // two tanks by the yard
    for (int k = 0; k < 2; k++) {
        const double tu = k ? -27.0 : -55.0, tv = k ? 292.0 : 277.0;
        const double rr[4] = {6.0, 6.0, 6.0, 0.0}, yy[4] = {FY, 8.5, 8.6, 10.2};
        lathe(mb, tu, tv, rr, yy, 4, CLOSE ? 16 : 8, K(0.80, 0.80, 0.78));
    }
    // ---- the Nash sidings beside the North Shore's tracks, a few box cars on them ----
    {
        const double sid[3] = {-12.0, 18.5, 24.0}; const double v0s[3] = {-330.0, -380.0, -300.0}, v1s[3] = {280.0, 380.0, 180.0};
        for (int k = 0; k < 3; k++) {
            const double u = sid[k], v0 = v0s[k], v1 = v1s[k];
            flat(mb, u - 1.6, v0, u + 1.6, v0, u + 1.6, v1, u - 1.6, v1, 0.06, NBALLAST);
            if (!CLOSE) continue;
            for (int r = -1; r <= 1; r += 2) { const double ur = u + r * 0.72; box(mb, ur - 0.04, ur + 0.04, v0, v1, 0.06, 0.24, NRAIL, scale(NRAIL, 1.4)); }
        }
        const double cars[7][2] = {{18.5, -300.0}, {18.5, -286.0}, {18.5, -150.0}, {24.0, -40.0}, {24.0, -26.0}, {-12.0, 120.0}, {18.5, 240.0}};
        if (CLOSE) for (int i = 0; i < 7; i++) boxcar(mb, cars[i][0], cars[i][1], scale(NCAR, 0.85 + 0.3 * hash2(i, 5)));
    }
}
}   // namespace

void edgewater_nash_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 5;
    WX = t.x - c.x; WZ = t.z - c.z;                         // the anchor (skyline_position: the model's tier), standing on the ground there (sim.cpp)
    HAVEG = world_has_ground(line_route(), WX, WZ); WG = HAVEG ? world_ground(line_route(), WX, WZ) : 0;
    ESEQ = 0; NSEQ = 0;
    if (m.kind == MODEL_EDGEWATER) edgewater(mb);
    else if (m.kind == MODEL_NASH) nash(mb);
}
