// A gas holder (a landmark tier of shape "gasholder"): the column-guided, water-sealed telescoping holders of
// the gas works along the line (Peoples Gas at Willow Street, the Public Service Company's at Oakton and
// McCormick, Milwaukee Gas Light's West Side works, Kenosha's). A ring of steel lattice guide columns, tied by
// girders and crossed ties at each tier, stands round the water tank and the telescoping lifts, which rose and
// fell with the gas stored, the innermost under a shallow domed crown. Painted dark; no windows, for it was not
// a building. ASSUMED: the number of columns and tiers, three lifts, how far up each holder stood.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(b - a, d - a);
    if (dot(n, want) < 0) mb.quad(d, c, b, a, col); else mb.quad(a, b, c, d, col);
}
// an upright ring of radius r from y0 to y1 about c, in `sides` faces facing out
void ring(MeshBuilder& mb, V3 c, double r, double y0, double y1, int sides, Col col) {
    if (y1 <= y0 + 0.01) return;
    for (int k = 0; k < sides; k++) {
        double a0 = 2 * PI * k / sides, a1 = 2 * PI * (k + 1) / sides, am = (a0 + a1) / 2;
        V3 p0 = c + V3{r * m_cos(a0), 0, r * m_sin(a0)}, p1 = c + V3{r * m_cos(a1), 0, r * m_sin(a1)};
        face(mb, p0 + UP * y0, p1 + UP * y0, p1 + UP * y1, p0 + UP * y1, scale(col, 0.90 + 0.10 * m_cos(am - 0.7)), V3{m_cos(am), 0, m_sin(am)});
    }
}
// a flat annulus at height y from r0 out to r1
void annulus(MeshBuilder& mb, V3 c, double r0, double r1, double y, int sides, Col col) {
    for (int k = 0; k < sides; k++) {
        double a0 = 2 * PI * k / sides, a1 = 2 * PI * (k + 1) / sides;
        face(mb, c + V3{r0 * m_cos(a0), y, r0 * m_sin(a0)}, c + V3{r1 * m_cos(a0), y, r1 * m_sin(a0)}, c + V3{r1 * m_cos(a1), y, r1 * m_sin(a1)}, c + V3{r0 * m_cos(a1), y, r0 * m_sin(a1)}, col, UP);
    }
}
// an upright post of square section w, centred on p (on the ground), from y0 to y1
void post(MeshBuilder& mb, V3 p, double w, double y0, double y1, Col col) {
    double h = w / 2; V3 q[4] = {p + V3{-h, 0, -h}, p + V3{h, 0, -h}, p + V3{h, 0, h}, p + V3{-h, 0, h}};
    for (int k = 0; k < 4; k++) {
        V3 a = q[k], b = q[(k + 1) & 3], o = (a + b) * 0.5 - p; o.y = 0;
        face(mb, a + UP * y0, b + UP * y0, b + UP * y1, a + UP * y1, scale(col, k & 1 ? 0.9 : 1.0), o);
    }
    face(mb, q[0] + UP * y1, q[1] + UP * y1, q[2] + UP * y1, q[3] + UP * y1, col, UP);
}
// a thin bar from a to b, w wide, its broad side facing `o`
void bar(MeshBuilder& mb, V3 a, V3 b, double w, V3 o, Col col) {
    V3 d = normalize(b - a), s = normalize(cross(d, o)) * (w / 2);
    face(mb, a - s, b - s, b + s, a + s, col, o);
}
}

// A waterless holder (a tier of shape "gastank"): Peoples Gas's great one on Division Street in Chicago, the Public Service Company's at Oakton and McCormick. A shell of steel plates with as many flat sides as it
// has posts, one at each corner; the piston that held the gas went up and down unseen inside it; over it a shallow domed roof with a ventilator at its middle; walkways round it, and beside it a lift in a lattice
// mast. What is measured of each and what is ASSUMED stands in its record (data/prominent.json, "tank"; src/skyline.h, SkyTank).
static void gastank(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot) {
    static const SkyTank PLAIN = {-1, 24, 0, 0, 6, 2.2f, 0, 0, -1, -1, 0, 0, {205, 207, 202}, {0, 0, 0}, {"", "", "", ""}};
    const SkyTank* own = skyline_tank(t.building); const SkyTank& T = own ? *own : PLAIN; const int N = T.sides; const double D = PI / 180, turn = 2 * PI / N, a0 = T.post * D;
    const double R = m_max(t.ew, t.ns) / 2, rim = t.y1 - T.rise - T.vent, fy = -m_max(foot, 0.3), W = 1.0;      // (W: how far a walkway stands out)
    const Col shell = rgb(t.wall[0] / 255.0, t.wall[1] / 255.0, t.wall[2] / 255.0), steel = scale(shell, 0.70), mast = scale(shell, 1.12), roofc = {T.roof[0], T.roof[1], T.roof[2], 255}, paint = {T.paint[0], T.paint[1], T.paint[2], 255};
    auto at = [&](double az, double r, double y) { return c + V3{r * m_sin(az), y, -r * m_cos(az)}; };
    auto out = [&](double az) { return V3{m_sin(az), 0, -m_cos(az)}; };
    auto dome = [&](double r) { return rim + T.rise * (1 - (r / R) * (r / R)); };
    auto quad = [&](V3 a, V3 b, V3 e, V3 f, Col col, V3 want, int mark = 0) {      // a flat face, on the side of `want`; mark: paint, that lies on another face
        V3 n = normalize(cross(b - a, f - a)); if (dot(n, want) < 0) { const V3 x = b; b = f; f = x; n = n * -1.0; }
        n = marked(n, mark); const u32 v = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(e, n, col); mb.vert(f, n, col); mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
    };
    // the shell: between two walkways its plates in courses, each a shade off the next, as weather and paint leave them
    double level[12]; int nl = 0; level[nl++] = fy; for (int k = 0; k < T.walks && nl < 11; k++) if (T.walk0 + k * T.step < rim - 1) level[nl++] = T.walk0 + k * T.step; level[nl++] = rim;
    for (int k = 0; k < N; k++) {
        const double a = a0 + k * turn, b = a + turn; const V3 o = out(a + turn / 2); const double own1 = 0.975 + 0.05 * hash2(k, 31);
        if (!close) { quad(at(a, R, fy), at(b, R, fy), at(b, R, rim), at(a, R, rim), scale(shell, own1), o); continue; }
        for (int q = 0; q + 1 < nl; q++) for (int j = 0; j < 4; j++) {
            const double y0 = level[q] + (level[q + 1] - level[q]) * j / 4, y1 = level[q] + (level[q + 1] - level[q]) * (j + 1) / 4;
            quad(at(a, R, y0), at(b, R, y0), at(b, R, y1), at(a, R, y1), scale(shell, own1 * (0.985 + 0.03 * hash2(k * 17 + q * 4 + j, 32))), o);
        }
        // the post at the corner, and under the eaves a window in every side, for the light that the piston was tended by
        const V3 p = out(a), s = V3{-p.z, 0, p.x}; const double w = 0.32, r1 = R + 0.42;
        quad(at(a, r1, fy) - s * w, at(a, r1, fy) + s * w, at(a, r1, rim) + s * w, at(a, r1, rim) - s * w, steel, p);
        for (int e = -1; e <= 1; e += 2) quad(at(a, R - 0.1, fy) + s * (w * e), at(a, r1, fy) + s * (w * e), at(a, r1, rim) + s * (w * e), at(a, R - 0.1, rim) + s * (w * e), scale(steel, 0.86), s * (double)e);
        const double am = a + turn / 2, ri = R * m_cos(turn / 2) + 0.05; const V3 sm = V3{-o.z, 0, o.x} * 0.7; quad(at(am, ri, rim - 5.4) - sm, at(am, ri, rim - 5.4) + sm, at(am, ri, rim - 3.5) + sm, at(am, ri, rim - 3.5) - sm, Col{38, 44, 50, 255}, o, 1);
    }
    // the walkways: a deck on brackets, a rail with its posts; the last goes round the eaves
    for (int q = 1; q < nl; q++) {
        const bool eaves = q == nl - 1; const double y = level[q], r1 = R + W; if (!close && !eaves) continue;
        for (int k = 0; k < N; k++) {
            const double a = a0 + k * turn, b = a + turn; const V3 o = out(a + turn / 2);
            quad(at(a, r1, y - 0.28), at(b, r1, y - 0.28), at(b, r1, y), at(a, r1, y), steel, o); quad(at(a, R - 0.1, y), at(b, R - 0.1, y), at(b, r1, y), at(a, r1, y), scale(steel, 1.12), UP); if (!close) continue;
            quad(at(a, R - 0.1, y - 0.28), at(b, R - 0.1, y - 0.28), at(b, r1, y - 0.28), at(a, r1, y - 0.28), scale(steel, 0.75), UP * -1.0);
            for (int j = 1; j <= 2; j++) bar(mb, at(a, r1, y + 0.53 * j), at(b, r1, y + 0.53 * j), 0.07, o, steel);
            for (int j = 0; j < 3; j++) { const V3 x = at(a, r1, 0) + (at(b, r1, 0) - at(a, r1, 0)) * (j / 3.0); bar(mb, x + UP * y, x + UP * (y + 1.08), 0.08, o, steel); }
            const V3 p = out(a), s = V3{-p.z, 0, p.x}; bar(mb, at(a, R + 0.4, y - 1.5), at(a, r1, y - 0.28), 0.16, s, steel); bar(mb, at(a, R + 0.4, y - 1.5), at(a, r1, y - 0.28), 0.16, s * -1.0, steel);
        }
    }
    // the roof, a side of it to each side of the shell; the ventilator, and a hatch over every other side
    const int rings = close ? 7 : 2; const double rv = R * 0.07;
    for (int q = 0; q < rings; q++) for (int k = 0; k < N; k++) {
        const double r0 = R + 0.25 + (rv - R - 0.25) * q / rings, r1 = R + 0.25 + (rv - R - 0.25) * (q + 1) / rings, a = a0 + k * turn, b = a + turn;
        quad(at(a, r0, dome(r0)), at(b, r0, dome(r0)), at(b, r1, dome(r1)), at(a, r1, dome(r1)), scale(roofc, 0.96 + 0.08 * hash2(k, 33)), UP);
    }
    const double vy = dome(rv); const int vs = close ? 12 : 6;
    for (int k = 0; k < vs; k++) {
        const double a = 2 * PI * k / vs, b = 2 * PI * (k + 1) / vs; const V3 o = out((a + b) / 2);
        quad(at(a, rv, vy - 0.4), at(b, rv, vy - 0.4), at(b, rv, vy + T.vent * 0.62), at(a, rv, vy + T.vent * 0.62), steel, o);
        const double re = rv * 1.25, ye = vy + T.vent * 0.60; const V3 tip = c + UP * (vy + T.vent), p = at(a, re, ye), q = at(b, re, ye); V3 n = normalize(cross(q - p, tip - p)); if (n.y < 0) n = n * -1.0;
        const u32 v = mb.vert(p, n, roofc); mb.vert(q, n, roofc); mb.vert(tip, n, roofc); if (dot(cross(q - p, tip - p), n) > 0) mb.tri(v, v + 1, v + 2); else mb.tri(v, v + 2, v + 1);
        if (close) quad(at(a, rv * 0.2, ye - 0.02), at(b, rv * 0.2, ye - 0.02), at(b, re, ye - 0.02), at(a, re, ye - 0.02), scale(steel, 0.7), UP * -1.0);
    }
    if (!close) return;
    auto block = [&](V3 m, V3 u, double hu, double hv, double y0, double y1, Col col, Col top) {      // a box about m (level with the holder's foot): u the way its length lies
        const V3 v = V3{-u.z, 0, u.x}; const V3 q[4] = {m - u * hu - v * hv, m + u * hu - v * hv, m + u * hu + v * hv, m - u * hu + v * hv};
        for (int k = 0; k < 4; k++) { const V3 a = q[k], b = q[(k + 1) & 3]; V3 o = (a + b) * 0.5 - m; o.y = 0; quad(a + UP * y0, b + UP * y0, b + UP * y1, a + UP * y1, scale(col, k & 1 ? 0.93 : 1.0), o); }
        quad(q[0] + UP * y1, q[1] + UP * y1, q[2] + UP * y1, q[3] + UP * y1, top, UP); quad(q[0] + UP * y0, q[1] + UP * y0, q[2] + UP * y0, q[3] + UP * y0, scale(col, 0.7), UP * -1.0);
    };
    for (int k = 0; k < N; k += 2) { const double a = a0 + (k + 0.5) * turn, r = R * 0.6; block(at(a, r, 0), out(a), 0.7, 0.7, dome(r) - 0.6, dome(r) + 0.7, steel, scale(steel, 1.15)); }
    for (int k = 0; k < 5; k++) { const V3 m = k ? at(a0 + k * PI / 2, R + 0.2, 0) : c; const double y = k ? rim + 1.1 : t.y1; block(m, V3{1, 0, 0}, 0.35, 0.35, y - 0.1, y + 0.75, Col{170, 24, 18, 0}, Col{170, 24, 18, 0}); }      // its red lamps, for the airmen
    if (T.lift >= 0) {                                                  // the lift: a car in a lattice mast from the ground to the roof's edge, a landing at every walkway, the winding house on top
        const double A = T.lift * D, r = R + W + 1.45, h = 1.25; const V3 o = out(A), s = V3{-o.z, 0, o.x}, m = at(A, r, 0); const double top = rim + 0.6; const int n = (int)(top / 4.9 + 0.5);
        for (int q = 0; q < 4; q++) block(m + s * (q & 1 ? h : -h) + o * (q & 2 ? h : -h), o, 0.13, 0.13, fy, top, mast, mast);
        for (int k = 0; k < n; k++) for (int q = 0; q < 3; q++) {      // (its three sides away from the shell)
            const V3 f = q == 0 ? o : q == 1 ? s : s * -1.0, u = q == 0 ? s : o, b = m + f * (h + 0.14); const double y0 = top * k / n, y1 = top * (k + 1) / n, z = k & 1 ? 1.0 : -1.0;
            bar(mb, b - u * h + UP * y1, b + u * h + UP * y1, 0.16, f, mast); bar(mb, b - u * (h * z) + UP * y0, b + u * (h * z) + UP * y1, 0.12, f, mast);
        }
        block(m, o, 0.95, 0.95, 0.4, 2.8, scale(shell, 0.9), steel);
        block(m, o, 1.75, 1.6, top, top + 3.0, shell, roofc); block(m - o * 2.4, o, 0.9, 0.8, rim - 0.2, rim + 0.05, steel, scale(steel, 1.12));
    }
    if (T.main >= 0) {                                                  // the gas main, out of the valve house beside it and into the shell
        const double A = T.main * D; const V3 o = out(A), m = at(A, R + 8.5, 0); const Col brick = rgb(0.47, 0.30, 0.24); block(m, o, 2.6, 3.4, fy, 3.9, brick, rgb(0.27, 0.27, 0.28));
        for (int k = 0; k < 10; k++) { const double a = 2 * PI * k / 10, b = 2 * PI * (k + 1) / 10; const V3 s = V3{-o.z, 0, o.x}; auto P = [&](double r, double w) { return at(A, r, 1.5) + (s * m_cos(w) + UP * m_sin(w)) * 0.62; };
            quad(P(R - 0.3, a), P(R - 0.3, b), P(R + 6.2, b), P(R + 6.2, a), steel, s * m_cos((a + b) / 2) + UP * m_sin((a + b) / 2)); }
    }
    if (T.apron > 0) {                                                  // the pavement round its foot, as the ground lies
        const double g0 = skyline_ground_at ? skyline_ground_at(t.x, t.z) : 0; const int n = 2 * N;
        auto G = [&](double a, double r) { V3 p = at(a, r, 0); if (skyline_ground_at) p.y = skyline_ground_at(t.x + r * m_sin(a), t.z - r * m_cos(a)) - g0; p.y += 0.10; return p; };
        for (int k = 0; k < n; k++) { const double a = 2 * PI * k / n, b = 2 * PI * (k + 1) / n; quad(G(a, R - 0.4), G(b, R - 0.4), G(b, R + T.apron), G(a, R + T.apron), rgb(0.62, 0.61, 0.58), UP, 2); }
    }
    if (!T.sign[0][0]) return;
    // The air marker painted on the roof. Every stroke is laid in short pieces a hand's breadth over the dome, whose flat plates lie a little under it. u: the way it reads; v: up the page.
    const V3 u = out(T.signTurn * D), v = V3{u.z, 0, -u.x};
    auto lay = [&](double x, double y) { const double r = m_sqrt(x * x + y * y); return c + u * x + v * y + UP * (dome(r) + 0.05); };
    auto piece = [&](double x0, double y0, double x1, double y1, double w0, double w1) {      // a stroke from one place to another, so wide at either end
        const double l = m_sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)); if (l < 0.01) return; const double dx = (x1 - x0) / l, dy = (y1 - y0) / l; const int n = (int)(l / 2.5) + 1, m = (int)(m_max(w0, w1) / 2.5) + 1;
        for (int k = 0; k < n; k++) for (int j = 0; j < m; j++) {      // (a broad one in lanes side by side: a flat piece eight metres wide would lie under the dome at its middle)
            const double p = l * k / n, q = l * (k + 1) / n, a = w0 + (w1 - w0) * p / l, b = w0 + (w1 - w0) * q / l, e = (double)j / m - 0.5, f = (j + 1.0) / m - 0.5;
            quad(lay(x0 + dx * p - dy * a * e, y0 + dy * p + dx * a * e), lay(x0 + dx * q - dy * b * e, y0 + dy * q + dx * b * e), lay(x0 + dx * q - dy * b * f, y0 + dy * q + dx * b * f), lay(x0 + dx * p - dy * a * f, y0 + dy * p + dx * a * f), paint, UP, 2);
        }
    };
    static const double LINE[4][3] = {{0.57, 0.25, 1.05}, {0.215, 0.27, 1.36}, {-0.465, 0.25, 1.16}, {-0.80, 0.24, 1.12}};      // each line's foot, its letters' height and its length, in the roof's radius: as on the photograph
    for (int q = 0; q < 4; q++) {
        const char* text = T.sign[q]; const double k = LINE[q][1] * R / 6, thick = k * 1.05; double w, sum = 0; int n = 0; for (const char* p = text; *p; p++, n++) { glyph(*p, w); sum += *p == ' ' ? 2.2 : w; } if (!n) continue;
        const double gap = 1.55, len = LINE[q][2] * R / k - 1.05, f = m_clamp((len - gap * (n - 1)) / sum, 0.4, 1.3); double pen = -(sum * f + gap * (n - 1)) / 2;      // (f: how narrow its letters are drawn, to fill the line's length)
        for (const char* p = text; *p; p++) {
            const char* g = glyph(*p, w); if (*p == ' ') w = 2.2; bool have = false; double pu = 0, pv = 0;
            for (; *g; g += (*g == ' ' ? 1 : 2)) {
                if (*g == ' ') { have = false; continue; }
                const double gu = (pen + (g[0] - 'a') / 2.0 * f) * k, gv = LINE[q][0] * R + (g[1] - 'a') / 2.0 * k;
                if (have) { const double l = m_sqrt((gu - pu) * (gu - pu) + (gv - pv) * (gv - pv)) + 1e-9, ex = (gu - pu) / l * thick / 2, ey = (gv - pv) / l * thick / 2; piece(pu - ex, pv - ey, gu + ex, gv + ey, thick, thick); }
                pu = gu; pv = gv; have = true;
            }
            pen += w * f + gap;
        }
    }
    const double x = R * 0.95; piece(-x, 0, -x * 0.70, 0, 0.1, R * 0.145); piece(-x * 0.70, 0, -rv * 1.4, 0, R * 0.145, R * 0.12); piece(rv * 1.4, 0, R * 0.32, 0, R * 0.12, R * 0.20); piece(R * 0.32, 0, R * 0.78, 0, R * 0.20, R * 0.26);      // the arrow: its point, its shaft, and its tail, a swallow's
    for (int e = -1; e <= 1; e += 2) { const V3 a = lay(R * 0.78, 0), b = lay(R * 0.78, e * R * 0.13), d = lay(R * 0.92, e * R * 0.14); quad(a, b, d, a + (d - a) * 0.5, paint, UP, 2); }
}

void gasholder_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot, int seed) {
    if (t.shape == TIER_GASTANK) { gastank(mb, t, c, close, foot); return; }
    const double R = m_max(t.ew, t.ns) / 2, H = t.y1;            // the tank's radius; the frame's top
    const int sides = close ? 32 : 18;
    const int nc = (int)m_clamp(m_floor(2 * PI * R / 11 + 0.5), 10, 20);
    Col steel = rgb(t.wall[0] / 255.0, t.wall[1] / 255.0, t.wall[2] / 255.0);
    Col frame = scale(steel, 0.85), lift = steel, crownc = scale(steel, 1.35), band = scale(steel, 0.70);
    // the water tank, and the three lifts drawn out of it as far as the gas stored lifted them
    const double tankTop = 0.24 * H, maxTop = 0.93 * H, L = (maxTop - tankTop) / 3;
    double fy = -m_max(foot, 0.3);
    ring(mb, c, R, fy, tankTop, sides, scale(steel, 0.95));
    annulus(mb, c, R - 0.5, R, tankTop, sides, band);
    const double full = 0.30 + 0.62 * hash2(seed, 77);                     // the bell's travel, as a share of all three lifts'
    const double e = full * 3 * L;
    double tops[3] = {tankTop + m_max(0.0, e - 2 * L), tankTop + m_max(0.0, e - L), tankTop + e};      // outer lift, middle lift, bell
    double radii[3] = {R - 0.6, R - 1.2, R - 1.8};
    double base = tankTop;
    for (int k = 0; k < 3; k++) {
        if (tops[k] > base + 0.05) {
            ring(mb, c, radii[k], base - 0.3, tops[k], sides, k == 2 ? lift : scale(lift, 0.94 + 0.03 * k));
            ring(mb, c, radii[k] + 0.30, tops[k] - 0.75, tops[k], sides, band);           // the cup at its head, which picks up the next
            if (close) annulus(mb, c, radii[k], radii[k] + 0.30, tops[k], sides, band);
            base = tops[k];
        }
    }
    // the crown: a shallow dome over the bell
    {
        const double rise = 0.055 * 2 * R; const int rings = close ? 4 : 2;
        double y0 = tops[2];
        for (int q = 0; q < rings; q++) {
            double u0 = (double)q / rings, u1 = (double)(q + 1) / rings;
            double ra = radii[2] * m_cos(u0 * PI / 2 * 0.92), rb = radii[2] * m_cos(u1 * PI / 2 * 0.92);
            double ya = y0 + rise * m_sin(u0 * PI / 2), yb = y0 + rise * m_sin(u1 * PI / 2);
            for (int k = 0; k < sides; k++) {
                double a0 = 2 * PI * k / sides, a1 = 2 * PI * (k + 1) / sides, am = (a0 + a1) / 2;
                V3 p0 = c + V3{ra * m_cos(a0), ya, ra * m_sin(a0)}, p1 = c + V3{ra * m_cos(a1), ya, ra * m_sin(a1)};
                V3 p2 = c + V3{rb * m_cos(a1), yb, rb * m_sin(a1)}, p3 = c + V3{rb * m_cos(a0), yb, rb * m_sin(a0)};
                face(mb, p0, p1, p2, p3, scale(crownc, 0.92 + 0.08 * m_cos(am - 0.7)), V3{m_cos(am) * (1 - u0), 1, m_sin(am) * (1 - u0)});
            }
        }
        double rt = radii[2] * m_cos(PI / 2 * 0.92), yt = y0 + rise;
        u32 v = mb.vert(c + V3{0, yt + 0.05, 0}, UP, crownc);
        for (int k = 0; k <= sides; k++) { double a = 2 * PI * k / sides; mb.vert(c + V3{rt * m_cos(a), yt, rt * m_sin(a)}, UP, crownc); }
        for (int k = 0; k < sides; k++) mb.tri(v, v + 2 + (u32)k, v + 1 + (u32)k);
    }
    // the guide frame: columns round the tank, a girder at the head of each tier, crossed ties in each bay
    const double rc = R + 1.1, cw = close ? 1.0 : 1.7;
    const int tiers = H > 45 ? 4 : 3;
    for (int k = 0; k < nc; k++) {
        double a = 2 * PI * (k + 0.5) / nc;
        post(mb, c + V3{rc * m_cos(a), 0, rc * m_sin(a)}, cw, fy, H + 0.6, frame);
    }
    for (int q = 1; q <= tiers; q++) {
        double y = H * q / tiers, gh = q == tiers ? 1.3 : 0.8;
        if (!close && q != tiers) continue;
        for (int k = 0; k < nc; k++) {
            double a0 = 2 * PI * (k + 0.5) / nc, a1 = 2 * PI * (k + 1.5) / nc, am = (a0 + a1) / 2;
            V3 p0 = c + V3{rc * m_cos(a0), 0, rc * m_sin(a0)}, p1 = c + V3{rc * m_cos(a1), 0, rc * m_sin(a1)}, o = {m_cos(am), 0, m_sin(am)};
            face(mb, p0 + UP * (y - gh), p1 + UP * (y - gh), p1 + UP * y, p0 + UP * y, frame, o);
            if (close) {
                double yb = H * (q - 1) / tiers + (q == 1 ? 0 : 0.4), yt = y - gh;
                bar(mb, p0 + UP * yb, p1 + UP * yt, 0.32, o, frame);
                bar(mb, p1 + UP * yb, p0 + UP * yt, 0.32, o, frame);
            }
        }
    }
    if (close) {                                       // guide rollers: the lifts' carriages running on the columns
        for (int k = 0; k < nc; k++) {
            double a = 2 * PI * (k + 0.5) / nc;
            for (int j = 0; j < 3; j++) {
                if (tops[j] <= tankTop + 0.05) continue;
                double r0 = radii[j] + 0.3, r1 = rc - cw / 2;
                V3 p0 = c + V3{r0 * m_cos(a), tops[j] - 0.2, r0 * m_sin(a)}, p1 = c + V3{r1 * m_cos(a), tops[j] - 0.2, r1 * m_sin(a)};
                bar(mb, p0, p1, 0.5, UP, band);
            }
        }
    }
}
