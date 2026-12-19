// A gas holder (a landmark tier of shape "gasholder"): the column-guided, water-sealed telescoping holders of
// the gas works along the line (Peoples Gas at Willow Street, the Public Service Company's at Oakton and
// McCormick, Milwaukee Gas Light's West Side works, Kenosha's). A ring of steel lattice guide columns, tied by
// girders and crossed ties at each tier, stands round the water tank and the telescoping lifts, which rose and
// fell with the gas stored, the innermost under a shallow domed crown. Painted dark; no windows, for it was not
// a building. ASSUMED: the number of columns and tiers, three lifts, how far up each holder stood.
#include "skyline.h"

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

void gasholder_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot, int seed) {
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
