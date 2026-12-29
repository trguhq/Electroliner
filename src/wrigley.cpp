// Wrigley Field as it stood in 1950 (0.2.39): the double-deck grandstand of 1914 and 1927-28 wrapped round the
// home-plate corner, the bleachers of 1937 along Waveland and Sheffield with the hand-worked scoreboard (its clock is
// of 1941) over centre field, the ivy on the brick outfield wall, the field, and the marquee of 1934 at Clark and
// Addison. No light towers: those came in 1988.
//
// The plan is today's, which is that of 1950 (today's streets fit the 1938 air photograph to a few metres, and the
// grandstand roof and walls on it are those of today): the playing field to its walls, the pitcher's mound and the
// grandstand's roof from OpenStreetMap (ODbL; data/prominent.json has the ways), home plate fitted to them (the foul
// lines clear both corners and the line to second base passes within a metre of the mound). The outfield wall is
// 11.5 ft high, 15 ft in the corners; the scoreboard 27 by 75 ft, its top 60 ft over the street. ASSUMED: the heights
// of the decks and the roof, the rake of the seats, the bleachers' height and their brick backs, the stands' colours
// (cream walls, green seats and steel), the marquee's blue (red only from 1960).
#include "skyline.h"
#include "lettering.h"

namespace {
struct P2 { double x, z; };
V3 A;                                                     // the model's anchor: positions are made relative to it
V3 at(double x, double h, double z) { return V3{x - A.x, h, z - A.z}; }
V3 at(P2 p, double h) { return at(p.x, h, p.z); }
P2 add(P2 a, P2 b) { return P2{a.x + b.x, a.z + b.z}; }
P2 sub(P2 a, P2 b) { return P2{a.x - b.x, a.z - b.z}; }
P2 mul(P2 a, double k) { return P2{a.x * k, a.z * k}; }
double len(P2 a) { return m_sqrt(a.x * a.x + a.z * a.z); }
P2 unit(P2 a) { double l = len(a); return l > 1e-9 ? mul(a, 1 / l) : P2{1, 0}; }
double dot2(P2 a, P2 b) { return a.x * b.x + a.z * b.z; }
P2 lerp(P2 a, P2 b, double t) { return add(a, mul(sub(b, a), t)); }

// ---- the plan (metres east and south of the route's origin) ----
// the playing field to its walls, from the left-field corner round the outfield to the right-field corner...
const P2 OUTF[] = {{1450.4, 7861.0}, {1478.6, 7860.7}, {1480.0, 7861.6}, {1482.6, 7863.4}, {1529.7, 7869.2}, {1534.1, 7870.3},
                   {1538.3, 7872.2}, {1542.3, 7874.3}, {1546.1, 7876.8}, {1549.5, 7879.8}, {1552.5, 7883.2}, {1555.0, 7887.0},
                   {1557.1, 7891.1}, {1558.5, 7895.4}, {1559.4, 7899.8}, {1563.3, 7928.9}, {1564.1, 7930.8}, {1567.0, 7932.3},
                   {1568.7, 7935.1}, {1568.8, 7955.7}};
// ...and the wall in front of the grandstand, from the left-field corner round behind home plate to the right-field corner
const P2 FRONT[] = {{1450.4, 7861.0}, {1451.2, 7923.2}, {1451.0, 7951.4}, {1451.7, 7978.0}, {1454.4, 7981.1}, {1480.1, 7980.6},
                    {1485.4, 7979.9}, {1502.8, 7973.1}, {1539.2, 7959.1}, {1568.8, 7955.7}};
// the grandstand roof: its front edge over the upper deck and its back
const P2 ROOFIN[] = {{1431.7, 7863.5}, {1426.5, 7927.5}, {1426.3, 7949.7}, {1427.1, 7979.4}, {1429.4, 7986.8}, {1432.5, 7993.3},
                     {1435.2, 7997.2}, {1439.5, 8000.3}, {1445.7, 8004.1}, {1450.9, 8005.7}, {1477.8, 8005.5}, {1487.8, 8004.3},
                     {1495.9, 8002.2}, {1562.5, 7976.3}};
const P2 ROOFOUT[] = {{1412.9, 7861.8}, {1408.3, 7931.3}, {1409.4, 7977.6}, {1410.2, 7986.5}, {1412.5, 7994.6}, {1417.0, 8002.7},
                      {1423.0, 8010.0}, {1431.9, 8016.4}, {1441.2, 8021.6}, {1449.7, 8023.1}, {1476.0, 8022.9}, {1489.5, 8022.1},
                      {1496.7, 8020.8}, {1510.6, 8015.4}, {1568.5, 7993.2}};
template <int N> constexpr int count(const P2 (&)[N]) { return N; }
const P2 HP = {1464.6, 7968.3}, MOUND = {1475.1, 7955.0};                // home plate (fitted), the mound's centre (mapped)
const P2 LFPOLE = {1452.0, 7861.5}, RFPOLE = {1567.8, 7956.2};
const double NORTH_LOT = 7855.0, EAST_LOT = 1577.0;                      // the bleachers' backs along Waveland and Sheffield
const P2 CORNER = {1405.9, 8047.5};                                      // Clark and Addison
const double FOOT = -2.5;                                                // walls go down into whatever ground they stand on

// ---- colours ----
const Col STUCCO = rgb(0.85, 0.83, 0.75), STUCCO_D = rgb(0.74, 0.72, 0.65), CONCRETE = rgb(0.64, 0.63, 0.59), SEATS = rgb(0.17, 0.33, 0.22),
          STEEL = rgb(0.17, 0.29, 0.21), ROOF = rgb(0.30, 0.30, 0.29), BRICK = rgb(0.47, 0.27, 0.20), IVY = rgb(0.17, 0.34, 0.16),
          GRASS = rgb(0.27, 0.47, 0.21), INGRASS = rgb(0.29, 0.50, 0.22), DIRT = rgb(0.56, 0.42, 0.30), CHALK = rgb(0.94, 0.94, 0.90),
          BOARD = rgb(0.12, 0.26, 0.18), PLATE = rgb(0.90, 0.89, 0.82), OPENING = rgb(0.20, 0.19, 0.18), MARQUEE = rgb(0.16, 0.30, 0.56);

// a face, its lit side turned towards `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(b - a, d - a);
    if (dot(n, want) < 0) mb.quad(d, c, b, a, col); else mb.quad(a, b, c, d, col);
}
const V3 UP = {0, 1, 0};
// an upright block on a footprint of four corners in order round it, from h0 to h1
void block(MeshBuilder& mb, const P2 (&p)[4], double h0, double h1, Col side, Col top) {
    P2 c = mul(add(add(p[0], p[1]), add(p[2], p[3])), 0.25);
    for (int k = 0; k < 4; k++) {
        P2 a = p[k], b = p[(k + 1) & 3], o = sub(mul(add(a, b), 0.5), c);
        face(mb, at(a, h0), at(b, h0), at(b, h1), at(a, h1), side, V3{o.x, 0, o.z});
    }
    face(mb, at(p[0], h1), at(p[1], h1), at(p[2], h1), at(p[3], h1), top, UP);
}
// a square post of width w at p, from h0 to h1
void post(MeshBuilder& mb, P2 p, double w, double h0, double h1, Col c) {
    double r = w / 2; const P2 q[4] = {{p.x - r, p.z - r}, {p.x + r, p.z - r}, {p.x + r, p.z + r}, {p.x - r, p.z + r}};
    block(mb, q, h0, h1, c, c);
}
// a slab: a rectangle centred on o, spanning r and u (half sizes in the vectors), thick d towards n
void slab(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, Col c) {
    V3 p[8];
    for (int k = 0; k < 8; k++) p[k] = o + r * ((k & 1) ? 1.0 : -1.0) + u * ((k & 2) ? 1.0 : -1.0) + n * ((k & 4) ? 1.0 : -1.0);
    face(mb, p[4], p[5], p[7], p[6], c, n); face(mb, p[0], p[1], p[3], p[2], c, n * -1.0);
    face(mb, p[0], p[1], p[5], p[4], c, u * -1.0); face(mb, p[2], p[3], p[7], p[6], c, u);
    face(mb, p[0], p[2], p[6], p[4], c, r * -1.0); face(mb, p[1], p[3], p[7], p[5], c, r);
}
// stroke lettering in a plane, centred on o, reading along r with u up; seen from the side cross(r, u) points to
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
                    auto P = [&](double a, double b) { return o + r * a + u * b; };
                    face(mb, P(pu - eu - hu, pv - ev - hv), P(gu + eu - hu, gv + ev - hv), P(gu + eu + hu, gv + ev + hv), P(pu - eu + hu, pv - ev + hv), c, n);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}
// a polyline resampled every `step` metres (its corners kept close enough); returns the count
int resample(const P2* p, int n, double step, P2* out, int cap) {
    int k = 0; out[k++] = p[0];
    for (int i = 0; i + 1 < n && k < cap - 1; i++) {
        double l = len(sub(p[i + 1], p[i])); int m = (int)(l / step) + 1;
        for (int j = 1; j <= m && k < cap - 1; j++) out[k++] = lerp(p[i], p[i + 1], (double)j / m);
    }
    return k;
}
// where the ray o + s d (s > 0) first meets the polyline; false if it does not
bool hit(P2 o, P2 d, const P2* p, int n, double& s, double& param) {
    bool found = false; s = 1e9;
    for (int i = 0; i + 1 < n; i++) {
        P2 e = sub(p[i + 1], p[i]); double den = d.x * e.z - d.z * e.x;
        if (m_abs(den) < 1e-9) continue;
        P2 w = sub(p[i], o);
        double sv = (w.x * e.z - w.z * e.x) / den, t = (w.x * d.z - w.z * d.x) / den;
        if (sv > 0.01 && t >= -1e-6 && t <= 1 + 1e-6 && sv < s) { s = sv; param = i + t; found = true; }
    }
    return found;
}
P2 along(const P2* p, int n, double param) { int i = (int)m_clamp(param, 0, n - 1.001); return lerp(p[i], p[i + 1], param - i); }

// ---- the grandstand ----
// Sections across it, square to the roof's front edge, sampled along that edge: each runs from the wall at the field
// (F) back under the roof to its back edge (B), and on to the outer wall of the ramps and concourses behind (L).
// Across a section, at depth d from the field wall: the lower deck rises from the wall at 1.3 m; the upper deck's
// front stands 2 m before the roof's edge at 10-11.6 m and rises to the back; the roof is at 22-22.8 m; behind the
// upper deck the ramps and concourses stand 9 m high out to the outer wall.
struct Sec { P2 F, B, nf; double D, dR, ext; };
const double WALL = 1.3, RAKE_LO = 0.32, US0 = 10.0, UD0 = 11.6, RAKE_UP = 0.38, ROOF0 = 22.0, ROOF1 = 22.8, BACK = 9.0;
P2 sp(const Sec& s, double d) { return add(s.F, mul(s.nf, -d)); }        // the point d into the section from the field wall
double h_lo(double d) { return WALL + RAKE_LO * (d - 0.4); }
double dU(const Sec& s) { return s.dR - 2.0; }
double dE(const Sec& s) { return m_min(dU(s) + 5.0, s.D - 1.0); }            // where the lower deck ends, under the upper deck
double h_up(const Sec& s, double d) { return UD0 + RAKE_UP * (d - dU(s) - 0.3); }
double h_us(const Sec& s, double d) { return US0 + RAKE_UP * (d - dU(s)); }  // the upper deck's underside
double h_rf(const Sec& s, double d) { return ROOF0 + (ROOF1 - ROOF0) * (d - s.dR) / m_max(1.0, s.D - s.dR); }

void grandstand(MeshBuilder& mb, bool close) {
    static P2 R[400]; static Sec S[400];
    const int n = resample(ROOFIN, count(ROOFIN), close ? 3.2 : 9.0, R, 400);
    double lastF = 0;
    int ns = 0;
    for (int i = 0; i < n; i++) {
        P2 t = unit(sub(R[i + 1 < n ? i + 1 : i], R[i > 0 ? i - 1 : 0])), nf = {-t.z, t.x};
        if (dot2(nf, sub(P2{1505, 7915}, R[i])) < 0) nf = mul(nf, -1);            // towards the field
        double sF, pF, sB, pB;
        if (!hit(R[i], nf, FRONT, count(FRONT), sF, pF) || !hit(R[i], mul(nf, -1), ROOFOUT, count(ROOFOUT), sB, pB)) continue;
        if (pF < lastF) pF = lastF;                                                // the sections fan out behind home plate: none may cross
        lastF = pF;
        Sec& s = S[ns++];
        s.F = along(FRONT, count(FRONT), pF); s.nf = nf;
        s.dR = len(sub(R[i], s.F)); s.B = add(R[i], mul(nf, -sB)); s.D = len(sub(s.B, s.F));
        s.ext = s.B.x < 1420 ? 16.0 : 14.0;                                       // out to the lot: Clark side and Addison
        if (s.D < s.dR + 6) s.D = s.dR + 6, s.B = sp(s, s.D);
    }
    for (int i = 0; i + 1 < ns; i++) {
        const Sec &a = S[i], &b = S[i + 1];
        V3 out = {-(a.nf.x + b.nf.x), 0, -(a.nf.z + b.nf.z)};                      // away from the field
        auto Q = [&](double da, double ha, double db, double hb, double da2, double ha2, double db2, double hb2, Col c, V3 want) {
            face(mb, at(sp(a, da), ha), at(sp(b, db), hb), at(sp(b, db2), hb2), at(sp(a, da2), ha2), c, want);
        };
        // the field wall, brick, and its top
        Q(0, FOOT, 0, FOOT, 0, WALL, 0, WALL, BRICK, out * -1.0);
        // the lower deck: rows of green seats on concrete steps (close to), or one slope
        const int KL = close ? 18 : 1;
        for (int k = 0; k < KL; k++) {
            double ta = 0.4 + (dE(a) - 0.4) * k / KL, ta1 = 0.4 + (dE(a) - 0.4) * (k + 1) / KL, tb = 0.4 + (dE(b) - 0.4) * k / KL, tb1 = 0.4 + (dE(b) - 0.4) * (k + 1) / KL;
            if (close) {
                Q(ta, h_lo(ta), tb, h_lo(tb), ta, h_lo(ta1), tb, h_lo(tb1), CONCRETE, out * -1.0);
                Q(ta, h_lo(ta1), tb, h_lo(tb1), ta1, h_lo(ta1), tb1, h_lo(tb1), SEATS, UP);
            } else Q(ta, h_lo(ta), tb, h_lo(tb), ta1, h_lo(ta1), tb1, h_lo(tb1), SEATS, UP);
        }
        Q(0, WALL, 0, WALL, 0.4, WALL, 0.4, WALL, CONCRETE, UP);
        // the back of the lower deck, up to the upper deck's underside
        Q(dE(a), h_lo(dE(a)), dE(b), h_lo(dE(b)), dE(a), h_us(a, dE(a)), dE(b), h_us(b, dE(b)), STUCCO_D, out * -1.0);
        // the upper deck: its front, its underside, its rows
        Q(dU(a), US0, dU(b), US0, dU(a), UD0, dU(b), UD0, STUCCO, out * -1.0);
        Q(dU(a), UD0, dU(b), UD0, dU(a), UD0 + 0.9, dU(b), UD0 + 0.9, STEEL, out * -1.0);           // its rail
        Q(dU(a), US0, dU(b), US0, a.D, h_us(a, a.D), b.D, h_us(b, b.D), STUCCO_D, UP * -1.0);
        const int KU = close ? 14 : 1;
        for (int k = 0; k < KU; k++) {
            double s0a = dU(a) + 0.3, s1a = a.D - 0.6, s0b = dU(b) + 0.3, s1b = b.D - 0.6;
            double ta = s0a + (s1a - s0a) * k / KU, ta1 = s0a + (s1a - s0a) * (k + 1) / KU, tb = s0b + (s1b - s0b) * k / KU, tb1 = s0b + (s1b - s0b) * (k + 1) / KU;
            if (close) {
                Q(ta, h_up(a, ta), tb, h_up(b, tb), ta, h_up(a, ta1), tb, h_up(b, tb1), CONCRETE, out * -1.0);
                Q(ta, h_up(a, ta1), tb, h_up(b, tb1), ta1, h_up(a, ta1), tb1, h_up(b, tb1), SEATS, UP);
            } else Q(ta, h_up(a, ta), tb, h_up(b, tb), ta1, h_up(a, ta1), tb1, h_up(b, tb1), SEATS, UP);
        }
        // the roof: its fascia, top and underside
        Q(a.dR, ROOF0 - 1.2, b.dR, ROOF0 - 1.2, a.dR, ROOF0 + 0.3, b.dR, ROOF0 + 0.3, STEEL, out * -1.0);
        Q(a.dR, ROOF0 + 0.3, b.dR, ROOF0 + 0.3, a.D, ROOF1 + 0.3, b.D, ROOF1 + 0.3, ROOF, UP);
        Q(a.dR, ROOF0 - 0.5, b.dR, ROOF0 - 0.5, a.D, ROOF1 - 0.5, b.D, ROOF1 - 0.5, STUCCO_D, UP * -1.0);
        // the back of the upper deck, and the ramps and concourses out to the street
        Q(a.D, BACK, b.D, BACK, a.D, ROOF1 + 0.3, b.D, ROOF1 + 0.3, STUCCO, out);
        Q(a.D, BACK, b.D, BACK, a.D + a.ext, BACK, b.D + b.ext, BACK, ROOF, UP);
        Q(a.D + a.ext, FOOT, b.D + b.ext, FOOT, a.D + a.ext, BACK, b.D + b.ext, BACK, STUCCO, out);
        if (close) {
            // the outer walls' openings onto the ramps, and the upper wall's windows
            P2 pa = sp(a, a.D + a.ext), pb = sp(b, b.D + b.ext); V3 o = normalize(out) * 0.06;
            for (int r = 0; r < 2; r++) {
                double y0 = r ? 5.2 : 1.0, y1 = r ? 7.6 : 3.8;
                face(mb, at(lerp(pa, pb, 0.18), y0) + o, at(lerp(pa, pb, 0.82), y0) + o, at(lerp(pa, pb, 0.82), y1) + o, at(lerp(pa, pb, 0.18), y1) + o, OPENING, out);
            }
            P2 qa = sp(a, a.D), qb = sp(b, b.D);
            face(mb, at(lerp(qa, qb, 0.2), 14.5) + o, at(lerp(qa, qb, 0.8), 14.5) + o, at(lerp(qa, qb, 0.8), 16.0) + o, at(lerp(qa, qb, 0.2), 16.0) + o, OPENING, out);
            // the steel: the roof's columns standing in the upper deck, and the upper deck's in the lower
            if (i % 3 == 1) {
                double d1 = a.dR + 0.6, d2 = dU(a) + 1.5;
                post(mb, sp(a, d1), 0.32, h_up(a, d1), ROOF0 - 0.5, STEEL);
                post(mb, sp(a, d2), 0.38, h_lo(d2), h_us(a, d2), STEEL);
            }
        }
    }
    // the ends: walls across the section, under the outline of decks and roof
    for (int e = 0; e < 2; e++) {
        const Sec& s = S[e ? ns - 1 : 0];
        P2 t = e ? sub(S[ns - 1].F, S[ns - 2].F) : sub(S[0].F, S[1].F);
        V3 want = {t.x, 0, t.z};
        const double d[] = {0, dU(s), dU(s), s.dR, s.dR, s.D, s.D, s.D + s.ext};
        const double h[] = {WALL, h_lo(dU(s)), UD0 + 0.9, h_up(s, s.dR), ROOF0 + 0.3, ROOF1 + 0.3, BACK, BACK};
        for (int k = 0; k + 1 < 8; k++) {
            if (d[k + 1] - d[k] < 0.01) continue;
            face(mb, at(sp(s, d[k]), FOOT), at(sp(s, d[k + 1]), FOOT), at(sp(s, d[k + 1]), h[k + 1]), at(sp(s, d[k]), h[k]), STUCCO, want);
        }
    }
}

// ---- the bleachers, the ivy and the scoreboard ----
void bleachers(MeshBuilder& mb, bool close) {
    static P2 W[300];
    const int n = resample(OUTF, count(OUTF), close ? 2.6 : 8.0, W, 300);
    static double L[300], top[300], hw[300]; static P2 K[300], r[300];
    double run = 0;
    for (int j = 0; j < n; j++) {
        if (j) run += len(sub(W[j], W[j - 1]));
        r[j] = unit(sub(W[j], HP));
        double s = 1e9;
        if (r[j].z < -1e-6) s = m_min(s, (W[j].z - NORTH_LOT) / -r[j].z);
        if (r[j].x > 1e-6) s = m_min(s, (EAST_LOT - W[j].x) / r[j].x);
        L[j] = m_max(3.0, s); K[j] = add(W[j], mul(r[j], L[j]));
    }
    double total = run; run = 0;
    for (int j = 0; j < n; j++) {
        if (j) run += len(sub(W[j], W[j - 1]));
        double fromEnd = m_min(run, total - run);
        hw[j] = 3.5 + 1.1 * m_clamp((12 - fromEnd) / 4, 0, 1);                    // 11.5 ft, 15 ft in the corners
        top[j] = m_min(10.0, hw[j] + 0.42 * (L[j] - 0.6));
    }
    auto bp = [&](int j, double d) { return add(W[j], mul(r[j], d)); };
    auto seatEnd = [&](int j) { return m_min(L[j], 0.6 + (top[j] - hw[j]) / 0.42); };
    for (int j = 0; j + 1 < n; j++) {
        const int a = j, b = j + 1;
        V3 in = {-(r[a].x + r[b].x), 0, -(r[a].z + r[b].z)}, out = in * -1.0;
        auto Q = [&](double da, double ha, double db, double hb, double da2, double ha2, double db2, double hb2, Col c, V3 want) {
            face(mb, at(bp(a, da), ha), at(bp(b, db), hb), at(bp(b, db2), hb2), at(bp(a, da2), ha2), c, want);
        };
        // the outfield wall: brick under the ivy that covers it (planted in 1937), and its cap
        Col ivy = scale(IVY, 0.86 + 0.24 * hash2(j, 37));
        Q(0, FOOT, 0, FOOT, 0, hw[a], 0, hw[b], ivy, in);
        if (close) Q(-0.04, 0.2, -0.04, 0.2, -0.04, 0.9 + 0.5 * hash2(j, 5), -0.04, 0.9 + 0.5 * hash2(j + 1, 5), scale(IVY, 0.72), in);
        Q(0, hw[a], 0, hw[b], 0.6, hw[a], 0.6, hw[b], CONCRETE, UP);
        // the rows, then a walk along the top, and the back wall onto the street
        const int KB = close ? 12 : 1;
        for (int k = 0; k < KB; k++) {
            double ea = seatEnd(a), eb = seatEnd(b);
            double ta = 0.6 + (ea - 0.6) * k / KB, ta1 = 0.6 + (ea - 0.6) * (k + 1) / KB, tb = 0.6 + (eb - 0.6) * k / KB, tb1 = 0.6 + (eb - 0.6) * (k + 1) / KB;
            auto H = [&](int q, double d) { return hw[q] + (top[q] - hw[q]) * (d - 0.6) / m_max(0.1, seatEnd(q) - 0.6); };
            if (close) {
                Q(ta, H(a, ta), tb, H(b, tb), ta, H(a, ta1), tb, H(b, tb1), CONCRETE, in);
                Q(ta, H(a, ta1), tb, H(b, tb1), ta1, H(a, ta1), tb1, H(b, tb1), scale(CONCRETE, 1.08), UP);
                Q(ta + (ta1 - ta) * 0.15, H(a, ta1) + 0.02, tb + (tb1 - tb) * 0.15, H(b, tb1) + 0.02, ta + (ta1 - ta) * 0.45, H(a, ta1) + 0.02, tb + (tb1 - tb) * 0.45, H(b, tb1) + 0.02, SEATS, UP);
            } else Q(ta, H(a, ta), tb, H(b, tb), ta1, H(a, ta1), tb1, H(b, tb1), CONCRETE, UP);
        }
        Q(seatEnd(a), top[a], seatEnd(b), top[b], L[a], top[a], L[b], top[b], CONCRETE, UP);
        Q(L[a], FOOT, L[b], FOOT, L[a], top[a] + 1.1, L[b], top[b] + 1.1, BRICK, out);
        Q(L[a], top[a] + 1.1, L[b], top[b] + 1.1, L[a] - 0.4, top[a] + 1.1, L[b] - 0.4, top[b] + 1.1, CONCRETE, UP);
        Q(L[a] - 0.4, top[a], L[b] - 0.4, top[b], L[a] - 0.4, top[a] + 1.1, L[b] - 0.4, top[b] + 1.1, BRICK, in);
        if (close && j % 5 == 2) Q(L[a] + 0.05, 0.2, L[b] + 0.05, 0.2, L[a] + 0.05, 3.2, L[b] + 0.05, 3.2, OPENING, out);     // gates onto the street
    }
    // the ends, where the bleachers meet the grandstand
    for (int e = 0; e < 2; e++) {
        int j = e ? n - 1 : 0; P2 t = e ? sub(W[n - 1], W[n - 2]) : sub(W[0], W[1]); V3 want = {t.x, 0, t.z};
        double se = seatEnd(j);
        face(mb, at(bp(j, 0), FOOT), at(bp(j, se), FOOT), at(bp(j, se), top[j]), at(bp(j, 0), hw[j]), BRICK, want);
        face(mb, at(bp(j, se), FOOT), at(bp(j, L[j]), FOOT), at(bp(j, L[j]), top[j] + 1.1), at(bp(j, se), top[j]), BRICK, want);
    }
    // the foul poles, at the corners of the wall
    post(mb, LFPOLE, 0.3, 0, 18.0, CHALK);
    post(mb, RFPOLE, 0.3, 0, 18.0, CHALK);

    // The scoreboard (1937): 75 ft wide and 27 high, its top 60 ft over the street, at the back of the centre-field
    // bleachers and facing home plate; worked by hand from inside. The clock on top came in 1941; above it a mast
    // with a yardarm. Dark green with cream plates for the scores.
    const P2 mast = {1571.7, 7855.4};                                              // today's flagpole (OpenStreetMap)
    P2 f = unit(sub(HP, mast)), rr = {-f.z, f.x};                                  // f towards home plate; rr along the face
    P2 c = add(mast, mul(f, 2.0));
    const double y0 = 10.1, y1 = 18.3, hwid = 11.43;
    V3 F = {f.x, 0, f.z}, Rr = {rr.x, 0, rr.z};
    slab(mb, at(c, (y0 + y1) / 2), Rr * hwid, UP * ((y1 - y0) / 2), F * 1.3, BOARD);
    for (int k = -3; k <= 3; k += 2) post(mb, add(c, mul(rr, k * 3.2)), 0.5, 9.0, y0, STEEL);    // its legs, on the top of the bleachers
    V3 face0 = at(add(c, mul(f, 1.32)), 0);
    if (close) {
        // rows of plates for the innings and the other games' scores, some showing figures
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 28; col++) {
                if (hash2(row * 31 + col, 1937) < 0.42) continue;
                double u = -hwid + 1.0 + col * (2 * hwid - 2.0) / 27.0, v = y0 + 0.9 + row * 1.0;
                V3 p = face0 + Rr * u + UP * v;
                face(mb, p + Rr * -0.28 + UP * -0.34, p + Rr * 0.28 + UP * -0.34, p + Rr * 0.28 + UP * 0.34, p + Rr * -0.28 + UP * 0.34, PLATE, F);
            }
    }
    // the clock, and the mast with its yardarm and pennants
    V3 cc = at(add(c, mul(f, 0.2)), y1 + 1.9);
    slab(mb, cc + UP * -0.3, Rr * 1.9, UP * 1.6, F * 0.6, BOARD);
    {                                                                              // its face
        const V3 p0 = cc + F * 0.62; const u32 c0 = mb.vert(p0, F, PLATE);
        for (int k = 0; k < 12; k++) {
            double a0 = 2 * PI * k / 12, a1 = 2 * PI * (k + 1) / 12;
            u32 i1 = mb.vert(p0 + Rr * (1.35 * m_cos(a0)) + UP * (1.35 * m_sin(a0)), F, PLATE), i2 = mb.vert(p0 + Rr * (1.35 * m_cos(a1)) + UP * (1.35 * m_sin(a1)), F, PLATE);
            mb.tri(c0, i1, i2);
        }
        face(mb, p0 + F * 0.02 + UP * -0.05, p0 + F * 0.02 + UP * 1.0, p0 + F * 0.02 + UP * 1.0 + Rr * 0.12, p0 + F * 0.02 + UP * -0.05 + Rr * 0.12, OPENING, F);   // its hands
        face(mb, p0 + F * 0.02 + UP * -0.05, p0 + F * 0.02 + Rr * 0.75 + UP * 0.2, p0 + F * 0.02 + Rr * 0.75 + UP * 0.32, p0 + F * 0.02 + UP * 0.07, OPENING, F);
    }
    post(mb, mast, 0.3, y1, 36.0, CHALK);
    slab(mb, at(mast, 31.0), Rr * 4.0, UP * 0.1, F * 0.1, CHALK);
    if (close) {
        const Col flags[4] = {rgb(0.15, 0.25, 0.60), rgb(0.85, 0.20, 0.18), rgb(0.92, 0.92, 0.88), rgb(0.15, 0.25, 0.60)};
        for (int k = 0; k < 4; k++) {
            V3 p = at(add(mast, mul(rr, -3.4 + k * 2.26)), 30.9);
            face(mb, p, p + Rr * 0.9, p + Rr * 0.9 + UP * -1.3, p + UP * -1.3, flags[k], F);
        }
        V3 p = at(mast, 36.0);
        face(mb, p + Rr * 0.15, p + Rr * 2.6, p + Rr * 2.6 + UP * -1.6, p + Rr * 0.15 + UP * -1.6, rgb(0.85, 0.20, 0.18), F);    // the flag at the head
    }
}

// ---- the field ----
void field(MeshBuilder& mb, bool close) {
    // grass, as a fan from home plate over the whole field to its walls
    static P2 poly[80]; int np = 0;
    for (int i = 0; i < count(OUTF); i++) poly[np++] = OUTF[i];
    for (int i = count(FRONT) - 2; i >= 1; i--) poly[np++] = FRONT[i];
    const double g = 0.12;
    u32 c0 = mb.vert(at(HP, g), UP, GRASS);
    for (int i = 0; i < np; i++) {
        P2 a = poly[i], b = poly[(i + 1) % np];
        u32 ia = mb.vert(at(a, g), UP, GRASS), ib = mb.vert(at(b, g), UP, GRASS);
        if (cross(at(a, g) - at(HP, g), at(b, g) - at(HP, g)).y > 0) mb.tri(c0, ia, ib); else mb.tri(c0, ib, ia);
    }
    // the infield: the skinned arc 95 ft from the pitcher's plate between the foul lines, the grass inside the base
    // lines, the mound, the circle round home plate, the bases and the chalk lines
    P2 ax = unit(sub(MOUND, HP)), lf = unit(sub(LFPOLE, HP)), rf = unit(sub(RFPOLE, HP));
    P2 rub = add(HP, mul(ax, 18.44));
    auto arcPoint = [&](P2 dir) {                                                   // where a foul line meets the arc
        double b = dot2(sub(HP, rub), dir), c = dot2(sub(HP, rub), sub(HP, rub)) - 28.96 * 28.96;
        return add(HP, mul(dir, -b + m_sqrt(b * b - c)));
    };
    auto fan = [&](P2 centre, const P2* pts, int m, double h, Col col) {
        u32 cc = mb.vert(at(centre, h), UP, col);
        for (int i = 0; i + 1 < m; i++) {
            u32 ia = mb.vert(at(pts[i], h), UP, col), ib = mb.vert(at(pts[i + 1], h), UP, col);
            if (cross(at(pts[i], h) - at(centre, h), at(pts[i + 1], h) - at(centre, h)).y > 0) mb.tri(cc, ia, ib); else mb.tri(cc, ib, ia);
        }
    };
    {
        P2 p3 = arcPoint(lf), p1 = arcPoint(rf); P2 pts[40]; int m = 0;
        pts[m++] = HP; pts[m++] = p3;
        P2 v3 = unit(sub(p3, rub)), v1 = unit(sub(p1, rub));
        for (int k = 1; k < 24; k++) pts[m++] = add(rub, mul(unit(lerp(v3, v1, k / 24.0)), 28.96));
        pts[m++] = p1; pts[m++] = HP;
        fan(rub, pts, m, 0.15, DIRT);
    }
    {
        const double inset = 0.91, base = 27.43;
        P2 b1 = add(HP, mul(rf, base)), b3 = add(HP, mul(lf, base)), b2 = add(HP, mul(ax, base * 1.41421356));
        const P2 q[5] = {add(HP, mul(ax, 4.2)), add(b1, add(mul(lf, inset), mul(rf, -3.0))), add(b2, mul(ax, -3.2)), add(b3, add(mul(rf, inset), mul(lf, -3.0))), add(HP, mul(ax, 4.2))};
        fan(add(HP, mul(ax, base * 0.7)), q, 5, 0.18, INGRASS);
    }
    {
        P2 pts[17]; for (int k = 0; k <= 16; k++) { double a = 2 * PI * k / 16; pts[k] = add(MOUND, P2{2.74 * m_cos(a), 2.74 * m_sin(a)}); }
        fan(MOUND, pts, 17, 0.21, DIRT);
        u32 top = mb.vert(at(MOUND, 0.45), UP, DIRT);                                // a low mound, 10 in high
        for (int k = 0; k < 16; k++) {
            u32 a = mb.vert(at(pts[k], 0.21), UP, DIRT), b = mb.vert(at(pts[k + 1], 0.21), UP, DIRT);
            if (cross(at(pts[k], 0) - at(MOUND, 0), at(pts[k + 1], 0) - at(MOUND, 0)).y > 0) mb.tri(top, a, b); else mb.tri(top, b, a);
        }
        for (int k = 0; k <= 16; k++) { double a = 2 * PI * k / 16; pts[k] = add(HP, P2{3.96 * m_cos(a), 3.96 * m_sin(a)}); }
        fan(HP, pts, 17, 0.21, DIRT);
    }
    // the chalk: foul lines to the poles, the bases and the plate
    auto line = [&](P2 a, P2 b, double w) {
        P2 d = unit(sub(b, a)), nn = {-d.z * w / 2, d.x * w / 2};
        face(mb, at(add(a, nn), 0.23), at(add(b, nn), 0.23), at(sub(b, nn), 0.23), at(sub(a, nn), 0.23), CHALK, UP);
    };
    line(HP, LFPOLE, 0.1); line(HP, RFPOLE, 0.1);
    const double base = 27.43;
    P2 bases[3] = {add(HP, mul(rf, base)), add(HP, mul(ax, base * 1.41421356)), add(HP, mul(lf, base))};
    for (int k = 0; k < 3; k++) post(mb, bases[k], 0.38, 0.15, 0.30, CHALK);
    post(mb, HP, 0.43, 0.15, 0.26, CHALK);
    if (close) line(sub(rub, mul(ax, 0.08)), add(rub, mul(ax, 0.08)), 0.61);       // the pitcher's plate
}

// ---- the marquee (1934) ----
void marquee(MeshBuilder& mb, bool close) {
    const P2 m = {1413.5, 8027.5};
    P2 f = unit(sub(CORNER, m)), rr = {-f.z, f.x};                                   // f towards the corner of Clark and Addison
    V3 F = {f.x, 0, f.z}, Rr = {rr.x, 0, rr.z};
    for (int k = -1; k <= 1; k += 2) post(mb, add(m, mul(rr, k * 3.0)), 0.35, FOOT, 4.4, STEEL);
    // (Not the marquee as it was: the park's name and the club's are still in use, and so is the marquee's own form, the
    // board with a curved top. A plain square board of the same blue over the board for the day's game, in plain words:
    // docs/DATA.md, "Names and emblems still in use taken off".)
    slab(mb, at(m, 6.75), Rr * 4.6, UP * 1.15, F * 0.30, MARQUEE);                     // white on blue
    slab(mb, at(m, 4.95), Rr * 4.6, UP * 0.65, F * 0.30, PLATE);                       // the board for the day's game
    if (!close) return;
    for (int side = -1; side <= 1; side += 2) {
        V3 o = at(m, 0) + F * (0.32 * side), r = Rr * -(double)side;              // reading the right way from either side
        text(mb, o + UP * 6.75, r, UP, "BALL PARK", 0.8, 0.13, 1.5, PLATE);
        text(mb, o + UP * 4.95, r, UP, "BASEBALL TODAY", 0.46, 0.08, 1.6, rgb(0.10, 0.12, 0.16));
    }
}
}

void wrigley_model(MeshBuilder& mb, V3 anchor, bool close) {
    A = anchor;
    grandstand(mb, close);
    bleachers(mb, close);
    field(mb, close);
    marquee(mb, close);
}
