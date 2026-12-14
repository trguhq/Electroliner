#include "skyline.h"

V3 skyline_centre() {
    V3 c = {0, SKYLINE_GROUND, 0};
    for (int i = 0; i < NSKYLINE; i++) { c.x += SKYLINE[i].x / NSKYLINE; c.z += SKYLINE[i].z / NSKYLINE; }
    return c;
}
// Each tier is drawn plain, with rows of windows on the larger faces: dark by day, and
// after dark some of them lit (an opaque vertex's alpha is a lamp's threshold: see gfx.h).
Mesh skyline_build(V3 anchor) {
    MeshBuilder mb;
    for (int i = 0; i < NSKYLINE; i++) {
        const SkyTier& t = SKYLINE[i];
        Col wall = {t.wall[0], t.wall[1], t.wall[2], (u8)(t.lit ? 0 : 255)};
        V3 c = V3{t.x, SKYLINE_GROUND, t.z} - anchor;
        double hx = t.ew / 2, hz = t.ns / 2;
        int sides = t.shape == TIER_BOX || t.shape == TIER_PYRAMID || t.shape == TIER_SPIRE ? 4 : t.shape == TIER_OCTAGON ? 8 : 12;
        bool taper = t.shape == TIER_PYRAMID || t.shape == TIER_SPIRE, dome = t.shape == TIER_DOME;
        auto ring = [&](int k, double y, double f) {
            double a = 2 * PI * (k + 0.5) / sides, r = sides == 4 ? 1.41421356 : 1.0 / m_cos(PI / sides);
            return c + V3{hx * f * r * m_cos(a), y, hz * f * r * m_sin(a)};
        };
        int levels = dome ? 5 : 1;
        for (int l = 0; l < levels; l++) {
            double u0 = (double)l / levels, u1 = (double)(l + 1) / levels;
            double y0 = t.y0 + (t.y1 - t.y0) * (dome ? m_sin(u0 * PI / 2) : u0), y1 = t.y0 + (t.y1 - t.y0) * (dome ? m_sin(u1 * PI / 2) : u1);
            double f0 = dome ? m_cos(u0 * PI / 2) : 1, f1 = dome ? m_cos(u1 * PI / 2) : taper ? 0.02 : 1;
            for (int k = 0; k < sides; k++) {
                V3 a = ring(k, y0, f0), b = ring(k + 1, y0, f0), b1 = ring(k + 1, y1, f1), a1 = ring(k, y1, f1);
                V3 n = normalize(cross(b - a, a1 - a));
                V3 mid = (a + b) * 0.5 - c; mid.y = 0;
                if (dot(n, mid) < 0) { mb.quad(b, a, a1, b1, scale(wall, 0.86 + 0.14 * hash2(i, k))); n = n * -1.0; }
                else mb.quad(a, b, b1, a1, scale(wall, 0.86 + 0.14 * hash2(i, k)));
                // windows: two storeys to a row, on plain upright faces wide and tall enough to show them
                double w = length(b - a), h = t.y1 - t.y0;
                if (taper || dome || t.lit || w < 9 || h < 9) continue;
                V3 along = (b - a) * (1 / w);
                int cols = (int)(w / 4.6), rows = (int)(h / 7.6);
                double cw = w / cols;
                for (int r = 0; r < rows; r++)
                    for (int q = 0; q < cols; q++) {
                        double hsh = hash2(i * 131 + k * 17 + r, q * 7 + t.building);
                        Col pane = {(u8)(t.wall[0] * 0.42), (u8)(t.wall[1] * 0.45), (u8)(t.wall[2] * 0.50), (u8)(m_clamp(0.10 + 1.6 * hsh, 0, 1) * 255)};
                        V3 p = a + along * (q * cw + cw * 0.22) + n * 0.25; p.y = c.y + t.y0 + r * 7.6 + 1.6;
                        V3 e = along * (cw * 0.56), up = {0, 5.4, 0};
                        mb.quad(p, p + e, p + e + up, p + up, pane);
                    }
            }
        }
        if (!taper && !dome) {                                                    // the roof
            u32 v = mb.vert(c + V3{0, t.y1, 0}, V3{0, 1, 0}, scale(wall, 0.7));
            for (int k = 0; k <= sides; k++) mb.vert(ring(k, t.y1, 1), V3{0, 1, 0}, scale(wall, 0.7));
            for (int k = 0; k < sides; k++) mb.tri(v, v + 2 + (u32)k, v + 1 + (u32)k);
        }
    }
    return mb.finish();
}
