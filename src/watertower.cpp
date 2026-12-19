// Water towers (a landmark tier of shape "watertower"), the towns' own about 1950. The kinds (the record's "water"):
//  - an elevated steel tank, as the Chicago Bridge & Iron Company and its rivals built them by the hundred from the 1890s
//    to the 1940s: a riveted cylinder under a low conical roof with a ball finial, its bottom a half sphere (or a flatter
//    ellipsoid), a balcony with a railing round its foot, on four or six battered tubular legs tied by struts and crossed
//    rods in panels, a riser pipe down the middle, a ladder up a leg and over the tank; aluminium paint was usual by then;
//  - a masonry standpipe: a round tower of brick or stone round its tank, slit windows up it, a corbelled top under a
//    parapet or a conical roof;
//  - a masonry octagon as at Highland Park (1929-30): dark red-brown brick on a limestone base, walls battered a little, on
//    every face a tall round-arched recess holding a column of small arched louvres, stone roundels by the arches' crowns,
//    a stone belt course, a top stage with an arcade of three small arches to a face, a stone cornice and coping, the door
//    under a stone pediment with a bronze tablet over it (a photograph of 2012; the plan from OpenStreetMap);
//  - a steel standpipe: a broad riveted drum standing on the ground under a low cone, a handrail round the roof's edge;
//  - a campanile (Fort Sheridan, 1889-91, Holabird & Roche);
//  - an Art Deco tower of poured concrete rising from a town hall (the Town of Lake, Milwaukee, 1938-40).
// The sizes are the records' (data/water_towers.json); the details here are the types'.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
// a flat face, its normal from its diagonals (so a corner may be doubled), turned to look along `want`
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
Col C3(const u8* c) { return rgb(c[0] / 255.0, c[1] / 255.0, c[2] / 255.0); }
V3 ring(V3 c, double r, double a, double y) { return c + V3{r * m_cos(a), y, r * m_sin(a)}; }
// a surface of revolution between two circles (r0 at y0, r1 at y1), facing out (or in)
void band(MeshBuilder& mb, V3 c, double r0, double y0, double r1, double y1, int sides, Col col, bool out = true, double shade = 0.10) {
    for (int k = 0; k < sides; k++) {
        double a0 = 2 * PI * k / sides, a1 = 2 * PI * (k + 1) / sides, am = (a0 + a1) / 2;
        V3 p0 = ring(c, r0, a0, y0), p1 = ring(c, r0, a1, y0), p2 = ring(c, r1, a1, y1), p3 = ring(c, r1, a0, y1);
        V3 o = V3{m_cos(am), 0, m_sin(am)} * (out ? 1.0 : -1.0);
        // the normal tilts as the surface does (a cone's or a dome's faces look up or down)
        double dr = r1 - r0, dy = y1 - y0, l = m_sqrt(dr * dr + dy * dy);
        V3 want = l > 1e-9 ? o * (dy / l) + UP * (-dr / l) * (out ? 1.0 : -1.0) : o;
        face(mb, p0, p1, p2, p3, scale(col, 1.0 - shade + shade * m_cos(am - 0.7)), want);
    }
}
// a round bar (a leg, a strut, a rod) from a to b, of radius r, in `sides` faces
void tube(MeshBuilder& mb, V3 a, V3 b, double r, int sides, Col col) {
    V3 d = normalize(b - a), s = normalize(m_abs(d.y) < 0.95 ? cross(d, UP) : cross(d, V3{1, 0, 0})), t = cross(s, d);
    for (int k = 0; k < sides; k++) {
        double a0 = 2 * PI * k / sides, a1 = 2 * PI * (k + 1) / sides, am = (a0 + a1) / 2;
        V3 o0 = s * m_cos(a0) + t * m_sin(a0), o1 = s * m_cos(a1) + t * m_sin(a1), om = s * m_cos(am) + t * m_sin(am);
        face(mb, a + o0 * r, a + o1 * r, b + o1 * r, b + o0 * r, scale(col, 0.88 + 0.12 * m_cos(am - 0.9)), om);
    }
}
// a ball of radius r about p
void ball(MeshBuilder& mb, V3 p, double r, int sides, Col col) {
    for (int k = 0; k < 4; k++) {
        double u0 = (double)k / 4, u1 = (double)(k + 1) / 4;
        band(mb, p, m_max(r * m_sin(u0 * PI), 0.01), -r * m_cos(u0 * PI), m_max(r * m_sin(u1 * PI), 0.01), -r * m_cos(u1 * PI), sides, col);
    }
}
// stroke lettering round a cylinder of radius r about c, centred on the bearing `at`, its middle at height y; no wider
// than `most` of the way round (smaller letters if need be). Strokes are cut into short pieces so they follow the curve.
void curved_text(MeshBuilder& mb, V3 c, double r, double at, double y, const char* s, double height, double th, double gap, Col col, double most) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    if (W > most * 2 * PI * r) { double k = most * 2 * PI * r / W; un *= k; W *= k; height *= k; th *= k; }
    double pen = -W / 2;
    // read from outside: left to right runs anticlockwise seen from above, the bearing falling as one reads (x east, z south)
    auto P = [&](double u, double v) { double a = at - u / r; return c + V3{(r + 0.05) * m_cos(a), y + v, (r + 0.05) * m_sin(a)}; };
    for (const char* p = s; *p; p++) {
        const char* g = glyph(*p, w); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu = pen + (g[0] - 'a') / 2.0 * un, gv = -height / 2 + (g[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    const int n = 1 + (int)(m_abs(gu - pu) / 0.2);
                    for (int q = 0; q < n; q++) {
                        double f0 = (double)q / n, f1 = (double)(q + 1) / n;
                        double u0 = pu + (gu - pu) * f0 - (q == 0 ? eu : 0), v0 = pv + (gv - pv) * f0 - (q == 0 ? ev : 0);
                        double u1 = pu + (gu - pu) * f1 + (q == n - 1 ? eu : 0), v1 = pv + (gv - pv) * f1 + (q == n - 1 ? ev : 0);
                        V3 A = P(u0 - hu, v0 - hv), B = P(u1 - hu, v1 - hv), C = P(u1 + hu, v1 + hv), D = P(u0 + hu, v0 + hv);
                        double am = at - ((u0 + u1) / 2) / r;
                        face(mb, A, B, C, D, col, V3{m_cos(am), 0, m_sin(am)});
                    }
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}

// ---- an elevated steel tank ----
void elevated_tank(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double fy) {
    const double H = t.y1, R = w.tankD / 2;
    const Col paint = C3(w.colour), letter = C3(w.trim);
    const int S = close ? 32 : 14;
    const double cylH = w.tankH, bottom = w.bottom == WT_BOTTOM_HEMI ? R : R * 0.45, roofH = w.roofH;
    const double base = H - roofH - cylH;                                   // the tank's foot: the balcony's level
    const double legTop = base - bottom * 0.12, legR = R * 0.99, legBase = legR + legTop * w.batter;
    const double legW = m_clamp(R * 0.055, 0.22, 0.45), riser = m_clamp(R * 0.09, 0.45, 0.8);
    const int legs = w.legs >= 6 ? 6 : 4;
    // the tank: its bottom, the cylinder in courses of plate, the roof and its finial
    {
        const int B = close ? 7 : 3;
        for (int k = 0; k < B; k++) {
            double u0 = (double)k / B, u1 = (double)(k + 1) / B;
            double r0 = R * m_sin(u0 * PI / 2), r1 = R * m_sin(u1 * PI / 2), y0 = base - bottom * m_cos(u0 * PI / 2), y1 = base - bottom * m_cos(u1 * PI / 2);
            band(mb, c, m_max(r0, 0.05), y0, r1, y1, S, scale(paint, 0.84));
        }
        band(mb, c, R, base, R, base + cylH, S, paint);
        if (close) {                                                           // the plate courses' seams, a hand's breadth proud
            int courses = (int)m_max(2.0, m_floor(cylH / 1.8 + 0.5));
            for (int k = 1; k < courses; k++) { double y = base + cylH * k / courses; band(mb, c, R + 0.025, y - 0.035, R + 0.025, y + 0.035, S, scale(paint, 0.82), true, 0.0); }
        }
        band(mb, c, R, base + cylH, R + 0.14, base + cylH, S, scale(paint, 0.7));                    // the roof's edge angle, under and round
        band(mb, c, R + 0.14, base + cylH, R + 0.14, base + cylH + 0.2, S, scale(paint, 0.9));
        band(mb, c, R + 0.14, base + cylH + 0.2, 0.3, base + cylH + roofH, S, scale(paint, 0.97));
        // the finial: a ball on a short neck; and on a tall tank near an airfield, a red lamp on it
        V3 apex = c + UP * (base + cylH + roofH);
        tube(mb, apex - UP * 0.1, apex + UP * 0.6, 0.13, 6, paint);
        ball(mb, apex + UP * 1.05, close ? 0.45 : 0.6, close ? 10 : 6, paint);
        if (w.lamp) {
            tube(mb, apex + UP * 1.45, apex + UP * 1.75, 0.05, 4, scale(paint, 0.6));
            ball(mb, apex + UP * 2.0, 0.28, 8, Col{214, 28, 20, 0});           // (a red lamp, on from dusk)
        }
        if (close && w.text && *w.text) {                                    // the town's name, twice round the tank
            double ty = base + cylH * 0.5, th = m_min(cylH * 0.24, 1.9);
            for (int k = 0; k < 2; k++) curved_text(mb, c, R, w.front + PI * k, ty, w.text, th, th * 0.14, 1.5, letter, 0.27);
        }
    }
    // the balcony round the tank's foot: a deck and a railing of posts and two rails
    {
        const double bw = 0.9, by = base - 0.1;
        band(mb, c, R, by - 0.2, R + bw, by - 0.2, S, scale(paint, 0.7));          // the deck's underside, and its top
        band(mb, c, R + bw, by, R * 0.98, by, S, scale(paint, 0.8));
        band(mb, c, R + bw, by - 0.2, R + bw, by, S, scale(paint, 0.75));
        if (close) {
            const double rails[2] = {0.55, 1.05};
            for (double rail : rails) band(mb, c, R + bw - 0.03, by + rail - 0.03, R + bw - 0.03, by + rail + 0.03, S, scale(paint, 0.7), true, 0.0);
            for (int k = 0; k < S; k += 2) { double a = 2 * PI * k / S; tube(mb, ring(c, R + bw - 0.03, a, by), ring(c, R + bw - 0.03, a, by + 1.08), 0.03, 4, scale(paint, 0.7)); }
        }
    }
    // the legs, battered out to their footings; struts and crossed rods in panels between them
    V3 top[6], foot[6];
    for (int k = 0; k < legs; k++) {
        double a = w.front + 2 * PI * k / legs + PI / legs;
        top[k] = ring(c, legR, a, legTop); foot[k] = ring(c, legBase, a, 0);
        tube(mb, foot[k] + UP * fy, top[k], close ? legW : legW * 1.4, close ? 8 : 4, paint);
        if (close) {                                                           // a concrete footing
            V3 f = foot[k];
            band(mb, f, legW + 0.55, fy, legW + 0.55, 0.45, 8, rgb(0.66, 0.65, 0.61), true, 0.05);
            band(mb, f, legW + 0.55, 0.45, legW + 0.1, 0.62, 8, rgb(0.66, 0.65, 0.61), true, 0.05);
        }
    }
    const int panels = (int)m_max(2.0, m_floor(legTop / 8.0 + 0.5));
    for (int q = 1; q <= panels; q++) {
        double f0 = (double)(q - 1) / panels, f1 = (double)q / panels;
        for (int k = 0; k < legs; k++) {
            int k2 = (k + 1) % legs;
            V3 a0 = foot[k] + (top[k] - foot[k]) * f0, b0 = foot[k2] + (top[k2] - foot[k2]) * f0;
            V3 a1 = foot[k] + (top[k] - foot[k]) * f1, b1 = foot[k2] + (top[k2] - foot[k2]) * f1;
            if (q < panels) tube(mb, a1, b1, close ? legW * 0.5 : legW * 0.9, close ? 6 : 3, paint);    // the strut at the panel's head
            if (close) { tube(mb, a0, b1, 0.045, 4, scale(paint, 0.85)); tube(mb, b0, a1, 0.045, 4, scale(paint, 0.85)); }
        }
    }
    // the riser: the pipe down the middle from the tank to the ground, with an expansion joint at its head
    tube(mb, c + UP * fy, c + UP * (base - bottom + 0.2), close ? riser : riser * 1.3, close ? 12 : 5, scale(paint, 0.92));
    if (close) {
        band(mb, c, riser + 0.2, base - bottom - 0.7, riser + 0.2, base - bottom + 0.05, 12, scale(paint, 0.8));
        band(mb, c, riser + 0.2, base - bottom + 0.05, riser, base - bottom + 0.15, 12, scale(paint, 0.8));
        band(mb, c, riser, base - bottom - 0.8, riser + 0.2, base - bottom - 0.7, 12, scale(paint, 0.7));
        // the ladder: up a leg's outer face to the balcony, and over the tank's side to the roof
        V3 l0 = foot[0] + UP * 0.3, l1 = top[0];
        V3 along = normalize(l1 - l0), side = normalize(cross(along, UP)) * 0.22, outv = normalize(V3{l0.x - c.x, 0, l0.z - c.z}) * (legW + 0.12);
        for (int s2 = -1; s2 <= 1; s2 += 2) tube(mb, l0 + side * s2 + outv, l1 + side * s2 + outv, 0.025, 4, scale(paint, 0.7));
        double len = length(l1 - l0);
        for (double u = 0.4; u < len; u += 0.9) { V3 p = l0 + along * u + outv; tube(mb, p - side, p + side, 0.018, 3, scale(paint, 0.7)); }
        double a = w.front + PI / legs;
        V3 t0 = ring(c, R + 0.25, a, base), t1 = ring(c, R + 0.25, a, base + cylH + 0.2);
        V3 sd = V3{-m_sin(a), 0, m_cos(a)} * 0.22;
        for (int s2 = -1; s2 <= 1; s2 += 2) tube(mb, t0 + sd * s2, t1 + sd * s2, 0.025, 4, scale(paint, 0.7));
        for (double y = 0.4; y < cylH; y += 0.9) { V3 p = t0 + UP * y; tube(mb, p - sd, p + sd, 0.018, 3, scale(paint, 0.7)); }
    }
}

// ---- a round masonry standpipe ----
void masonry_standpipe(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double fy) {
    const double H = t.y1, r = w.tankD / 2, top = H - w.roofH, plinth = 2.2;
    const Col wall = C3(w.colour), trim = C3(w.trim);
    const int S = close ? 28 : 14;
    band(mb, c, r + 0.45, fy, r + 0.45, plinth, S, scale(wall, 0.92));
    band(mb, c, r + 0.45, plinth, r, plinth + 0.35, S, trim);
    band(mb, c, r, plinth + 0.35, r, top - 1.6, S, wall);
    if (close) {
        int stages = (int)m_max(2.0, m_floor((top - plinth) / 9.0));
        for (int k = 1; k < stages; k++) { double y = plinth + (top - 1.6 - plinth) * k / stages; band(mb, c, r + 0.12, y, r + 0.12, y + 0.35, S, trim); }
        for (int k = 0; k < stages; k++) {                                  // slit windows, staggered round the shaft
            double y0 = plinth + (top - 1.6 - plinth) * (k + 0.35) / stages, y1 = y0 + m_min(3.0, (top - plinth) / stages * 0.4);
            for (int q = 0; q < 4; q++) {
                double a = PI / 2 * q + (k & 1) * PI / 4, hw = 0.32 / r;
                V3 p0 = ring(c, r + 0.06, a - hw, y0), p1 = ring(c, r + 0.06, a + hw, y0);
                face(mb, p0, p1, p1 + UP * (y1 - y0), p0 + UP * (y1 - y0), rgb(0.13, 0.13, 0.14, 0.35), V3{m_cos(a), 0, m_sin(a)});
            }
        }
    }
    // the corbelled top: rings stepping out, then the parapet or the roof
    band(mb, c, r, top - 1.6, r + 0.5, top - 0.9, S, trim);
    band(mb, c, r + 0.5, top - 0.9, r + 0.5, top, S, wall);
    if (w.roof == WT_ROOF_PARAPET) {
        const int merlons = close ? 16 : 0;
        band(mb, c, r + 0.5, top, r + 0.5, top + 0.4, S, trim);
        for (int k = 0; k < merlons; k++) {                                   // battlements
            double a0 = 2 * PI * k / merlons, a1 = a0 + 2 * PI / merlons * 0.55;
            for (int q = 0; q < 3; q++) {
                double b0 = a0 + (a1 - a0) * q / 3, b1 = a0 + (a1 - a0) * (q + 1) / 3, bm = (b0 + b1) / 2;
                face(mb, ring(c, r + 0.5, b0, top + 0.4), ring(c, r + 0.5, b1, top + 0.4), ring(c, r + 0.5, b1, top + 1.3), ring(c, r + 0.5, b0, top + 1.3), wall, V3{m_cos(bm), 0, m_sin(bm)});
                face(mb, ring(c, r + 0.5, b0, top + 1.3), ring(c, r + 0.5, b1, top + 1.3), ring(c, r - 0.1, b1, top + 1.3), ring(c, r - 0.1, b0, top + 1.3), trim, UP);
            }
        }
        band(mb, c, r + 0.4, top + 0.3, 0.3, top + 0.3 + r * 0.15, S, scale(wall, 0.6));      // the roof inside the parapet, low and dark
    } else {
        band(mb, c, r + 0.9, top, 0.12, top + w.roofH, S, C3(w.roofCol));
        if (close) tube(mb, c + UP * (top + w.roofH - 0.2), c + UP * (top + w.roofH + 1.6), 0.06, 6, trim);
    }
}

// ---- a battered masonry octagon (Highland Park) ----
// The wall's face k (0 to 7, the first looking along the bearing a0), its distance from the centre r0 at y0 and r1 at y1;
// u runs across a face to the right as one faces it, y up, `in` into the wall.
struct Oct {
    V3 c; double a0, y0, y1, r0, r1;
    double apo(double y) const { return r0 + (r1 - r0) * (y - y0) / (y1 - y0); }
    double half(double y) const { return apo(y) * 0.41421356; }
    V3 N(int k) const { double a = a0 + k * PI / 4; return V3{m_cos(a), 0, m_sin(a)}; }
    V3 T(int k) const { double a = a0 + k * PI / 4; return V3{m_sin(a), 0, -m_cos(a)}; }
    V3 P(int k, double u, double y, double in = 0) const { return c + N(k) * (apo(y) - in) + T(k) * u + V3{0, y, 0}; }
};
// a plain band of faces all round between y0 and y1 (apothems as the Oct says, plus `out`)
void oct_ring(MeshBuilder& mb, const Oct& o, double y0, double y1, double out, Col col) {
    for (int k = 0; k < 8; k++) {
        Oct q = o; q.r0 += out; q.r1 += out;
        face(mb, q.P(k, -q.half(y0), y0), q.P(k, q.half(y0), y0), q.P(k, q.half(y1), y1), q.P(k, -q.half(y1), y1), scale(col, 0.97 + 0.03 * (k & 1)), o.N(k));
    }
}
// a flat ring all round at height y between apothems ra (inner) and rb (outer), facing up or down
void oct_flat(MeshBuilder& mb, const Oct& o, double y, double ra, double rb, bool upward, Col col) {
    for (int k = 0; k < 8; k++) {
        Oct a = o, b = o; a.r0 = a.r1 = ra; b.r0 = b.r1 = rb;
        face(mb, a.P(k, -a.half(y), y), a.P(k, a.half(y), y), b.P(k, b.half(y), y), b.P(k, -b.half(y), y), col, upward ? UP : UP * -1.0);
    }
}
// an arched window or recess outline on face k: u across, from y0 up to the crown y1, half width hw, `in` into the wall
void arched_shape(MeshBuilder& mb, const Oct& o, int k, double u, double hw, double y0, double y1, double in, Col col, int seg) {
    const double ys = y1 - hw; const V3 N = o.N(k);
    face(mb, o.P(k, u - hw, y0, in), o.P(k, u + hw, y0, in), o.P(k, u + hw, ys, in), o.P(k, u - hw, ys, in), col, N);
    for (int j = 0; j < seg; j++) {
        double t0 = PI * j / seg, t1 = PI * (j + 1) / seg;
        tri(mb, o.P(k, u, ys, in), o.P(k, u + hw * m_cos(t0), ys + hw * m_sin(t0), in), o.P(k, u + hw * m_cos(t1), ys + hw * m_sin(t1), in), col, N);
    }
}
// One face of the octagon between heights ya and yb, with n round-arched recesses in a row (centred uc[i] across the face,
// half width ar, from yr0 up to the crown yc), dr deep, framed by a flush band bw wide (none if 0)
void arcade(MeshBuilder& mb, const Oct& o, int k, double ya, double yb, const double* uc, int n, double ar, double yr0, double yc,
            double dr, double bw, Col wall, Col frame, Col back, int seg) {
    const V3 N = o.N(k), T = o.T(k);
    const double ro = ar + bw, ys = yc - ar, yl = yr0 - bw, yh = yc + bw;
    auto Pt = [&](double u, double y, double in) { return o.P(k, u, y, in); };
    face(mb, Pt(-o.half(ya), ya, 0), Pt(o.half(ya), ya, 0), Pt(o.half(yl), yl, 0), Pt(-o.half(yl), yl, 0), wall, N);     // below the row
    face(mb, Pt(-o.half(yh), yh, 0), Pt(o.half(yh), yh, 0), Pt(o.half(yb), yb, 0), Pt(-o.half(yb), yb, 0), wall, N);     // and above it
    for (int i = 0; i <= n; i++) {                                         // the piers beside and between the arches
        V3 a = i == 0 ? Pt(-o.half(yl), yl, 0) : Pt(uc[i - 1] + ro, yl, 0), d = i == 0 ? Pt(-o.half(yh), yh, 0) : Pt(uc[i - 1] + ro, yh, 0);
        V3 b = i == n ? Pt(o.half(yl), yl, 0) : Pt(uc[i] - ro, yl, 0), e = i == n ? Pt(o.half(yh), yh, 0) : Pt(uc[i] - ro, yh, 0);
        face(mb, a, b, e, d, wall, N);
    }
    for (int i = 0; i < n; i++) {
        const double u = uc[i];
        for (int j = 0; j < seg; j++) {
            double t0 = PI * j / seg, t1 = PI * (j + 1) / seg, tm = (t0 + t1) / 2;
            double c0 = m_cos(t0), s0 = m_sin(t0), c1 = m_cos(t1), s1 = m_sin(t1);
            // the spandrel over the frame, up to the row's top; the frame's arch; the arch's soffit back to the recess
            face(mb, Pt(u + ro * c0, ys + ro * s0, 0), Pt(u + ro * c0, yh, 0), Pt(u + ro * c1, yh, 0), Pt(u + ro * c1, ys + ro * s1, 0), wall, N);
            if (bw > 0) face(mb, Pt(u + ar * c0, ys + ar * s0, 0), Pt(u + ro * c0, ys + ro * s0, 0), Pt(u + ro * c1, ys + ro * s1, 0), Pt(u + ar * c1, ys + ar * s1, 0), frame, N);
            face(mb, Pt(u + ar * c0, ys + ar * s0, 0), Pt(u + ar * c1, ys + ar * s1, 0), Pt(u + ar * c1, ys + ar * s1, dr), Pt(u + ar * c0, ys + ar * s0, dr),
                 scale(wall, 0.82), (T * m_cos(tm) + UP * m_sin(tm)) * -1.0);
        }
        if (bw > 0) {
            face(mb, Pt(u - ro, yl, 0), Pt(u + ro, yl, 0), Pt(u + ro, yr0, 0), Pt(u - ro, yr0, 0), frame, N);
            face(mb, Pt(u - ro, yr0, 0), Pt(u - ar, yr0, 0), Pt(u - ar, ys, 0), Pt(u - ro, ys, 0), frame, N);
            face(mb, Pt(u + ar, yr0, 0), Pt(u + ro, yr0, 0), Pt(u + ro, ys, 0), Pt(u + ar, ys, 0), frame, N);
        }
        face(mb, Pt(u - ar, yr0, 0), Pt(u - ar, ys, 0), Pt(u - ar, ys, dr), Pt(u - ar, yr0, dr), scale(wall, 0.82), T);            // the reveals
        face(mb, Pt(u + ar, yr0, 0), Pt(u + ar, ys, 0), Pt(u + ar, ys, dr), Pt(u + ar, yr0, dr), scale(wall, 0.82), T * -1.0);
        face(mb, Pt(u - ar, yr0, 0), Pt(u + ar, yr0, 0), Pt(u + ar, yr0, dr), Pt(u - ar, yr0, dr), frame, UP);                     // the sill
        arched_shape(mb, o, k, u, ar, yr0, yc, dr, back, seg);                                                                  // the recess's back
    }
}
// a small arched louvre on face k, `in` into the wall: dark, with lighter slats
void louvre(MeshBuilder& mb, const Oct& o, int k, double u, double y0, double in, bool close) {
    const double hw = 0.3, h = 1.75;
    arched_shape(mb, o, k, u, hw, y0, y0 + h, in - 0.03, rgb(0.15, 0.13, 0.12), close ? 6 : 2);
    if (!close) return;
    for (int s = 0; s < 6; s++) {
        double y = y0 + 0.18 + s * 0.21;
        face(mb, o.P(k, u - hw * 0.92, y, in - 0.05), o.P(k, u + hw * 0.92, y, in - 0.05), o.P(k, u + hw * 0.92, y + 0.05, in - 0.05), o.P(k, u - hw * 0.92, y + 0.05, in - 0.05), rgb(0.30, 0.28, 0.26), o.N(k));
    }
}
void octagon_tower(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double fy) {
    const double H = t.y1, A = w.tankD / 2;                    // the apothem at the foot: half the width across the flats
    const Col brick = C3(w.colour), stone = C3(w.trim), dark = scale(C3(w.colour), 0.78);
    const double hb = 0.13 * H;                                 // the limestone base
    const double yb = 0.815 * H, yc = yb - 1.3, yt = H - 1.5;   // the belt course, the great arches' crown, the cornice's foot
    const Oct o{c, w.front, hb + 0.45, H, A - 0.55, A - 1.15};  // the brick shaft, battered
    const int seg = close ? 10 : 3;
    // the base: a plinth, ashlar walls, a cap washing back to the brick
    Oct ob{c, w.front, 0, 1, A, A};
    oct_ring(mb, ob, fy, 0.45, 0.12, scale(stone, 0.93));
    oct_flat(mb, ob, 0.45, A, A + 0.12, true, stone);
    if (close) for (double y = 0.45; y < hb - 0.3; y += 0.62) oct_ring(mb, ob, y, m_min(y + 0.62, hb - 0.3), 0, scale(stone, (int)(y / 0.62) & 1 ? 0.97 : 1.0));
    else oct_ring(mb, ob, 0.45, hb - 0.3, 0, stone);
    oct_ring(mb, ob, hb - 0.3, hb, 0.06, stone);
    oct_flat(mb, ob, hb - 0.3, A, A + 0.06, false, scale(stone, 0.8));
    for (int k = 0; k < 8; k++) {                                           // the wash up to the brick
        Oct a = ob, b = ob; a.r0 = a.r1 = A + 0.06; b.r0 = b.r1 = o.apo(hb + 0.45);
        face(mb, a.P(k, -a.half(hb), hb), a.P(k, a.half(hb), hb), b.P(k, b.half(hb + 0.45), hb + 0.45), b.P(k, -b.half(hb + 0.45), hb + 0.45), stone, o.N(k) + UP);
    }
    // the door on face 0, in a stone frame under a pediment, the bronze tablet over it
    {
        const V3 N = ob.N(0), T = ob.T(0);
        auto Q = [&](double u, double y, double out) { return ob.P(0, u, y, -out); };
        face(mb, Q(-0.8, 0.3, 0.02), Q(0.8, 0.3, 0.02), Q(0.8, 2.75, 0.02), Q(-0.8, 2.75, 0.02), rgb(0.30, 0.27, 0.20), N);
        for (int s = -1; s <= 1; s += 2) {                                  // the frame's jambs
            double u0 = s * 0.8, u1 = s * 1.12;
            face(mb, Q(u0, 0.3, 0.14), Q(u1, 0.3, 0.14), Q(u1, 2.95, 0.14), Q(u0, 2.95, 0.14), stone, N);
            face(mb, Q(u1, 0.3, 0), Q(u1, 2.95, 0), Q(u1, 2.95, 0.14), Q(u1, 0.3, 0.14), scale(stone, 0.85), T * s);
        }
        face(mb, Q(-1.3, 2.95, 0.25), Q(1.3, 2.95, 0.25), Q(1.3, 3.15, 0.25), Q(-1.3, 3.15, 0.25), stone, N);       // the entablature
        face(mb, Q(-1.3, 2.95, 0), Q(1.3, 2.95, 0), Q(1.3, 2.95, 0.25), Q(-1.3, 2.95, 0.25), scale(stone, 0.7), UP * -1.0);
        tri(mb, Q(-1.45, 3.15, 0.28), Q(1.45, 3.15, 0.28), Q(0, 3.85, 0.28), stone, N);                           // the pediment
        face(mb, Q(-1.45, 3.15, 0.28), Q(0, 3.85, 0.28), Q(0, 3.85, 0), Q(-1.45, 3.15, 0), scale(stone, 0.95), UP + T * -0.5);
        face(mb, Q(1.45, 3.15, 0.28), Q(0, 3.85, 0.28), Q(0, 3.85, 0), Q(1.45, 3.15, 0), scale(stone, 0.95), UP + T * 0.5);
        face(mb, Q(-1.45, 3.15, 0), Q(1.45, 3.15, 0), Q(1.45, 3.15, 0.28), Q(-1.45, 3.15, 0.28), scale(stone, 0.7), UP * -1.0);
        face(mb, Q(-1.25, hb - 1.15, 0.05), Q(1.25, hb - 1.15, 0.05), Q(1.25, hb - 0.4, 0.05), Q(-1.25, hb - 0.4, 0.05), rgb(0.29, 0.40, 0.35), N);
    }
    // the shaft: a great arch on every face, the louvres staggered face to face; roundels by the crowns
    const double ar = 1.9, bw = 0.22, yr0 = hb + 1.3, zero = 0;
    for (int k = 0; k < 8; k++) {
        arcade(mb, o, k, o.y0, yb, &zero, 1, ar, yr0, yc, 0.4, bw, brick, stone, dark, seg);
        for (double y = yr0 + ((k & 1) ? 4.6 : 2.4); y + 1.9 < yc - ar; y += 4.6) louvre(mb, o, k, 0, y, 0.4, close);
        if (close) for (int s = -1; s <= 1; s += 2) {
            const double u = s * (o.half(yc) - 0.62), y = yc - 0.15, r = 0.3;
            for (int j = 0; j < 10; j++) {
                double t0 = 2 * PI * j / 10, t1 = 2 * PI * (j + 1) / 10;
                tri(mb, o.P(k, u, y, -0.04), o.P(k, u + r * m_cos(t0), y + r * m_sin(t0), -0.04), o.P(k, u + r * m_cos(t1), y + r * m_sin(t1), -0.04), stone, o.N(k));
            }
        }
    }
    // the belt course, the top stage's arcades, the cornice and the coping; the flat roof inside
    oct_ring(mb, o, yb, yb + 0.55, 0.12, stone);
    { Oct a = o; a.r0 += 0.12; a.r1 += 0.12; for (int k = 0; k < 8; k++) {
        face(mb, o.P(k, -o.half(yb), yb), o.P(k, o.half(yb), yb), a.P(k, a.half(yb), yb), a.P(k, -a.half(yb), yb), scale(stone, 0.7), UP * -1.0);
        face(mb, a.P(k, -a.half(yb + 0.55), yb + 0.55), a.P(k, a.half(yb + 0.55), yb + 0.55), o.P(k, o.half(yb + 0.7), yb + 0.7), o.P(k, -o.half(yb + 0.7), yb + 0.7), stone, UP + o.N(k));
    } }
    const double small[3] = {-1.45, 0, 1.45};
    for (int k = 0; k < 8; k++) {
        arcade(mb, o, k, yb + 0.7, yt, small, 3, 0.45, yb + 1.45, yt - 0.55, 0.2, 0, brick, stone, dark, close ? 6 : 2);
        louvre(mb, o, k, 0, yb + 1.55, 0.2, close);
    }
    Oct co = o; co.r0 += 0.32; co.r1 += 0.32;
    for (int k = 0; k < 8; k++) face(mb, o.P(k, -o.half(yt), yt), o.P(k, o.half(yt), yt), co.P(k, co.half(yt), yt), co.P(k, -co.half(yt), yt), scale(stone, 0.7), UP * -1.0);
    oct_ring(mb, co, yt, H - 0.55, 0, stone);
    oct_ring(mb, o, H - 0.55, H, 0.18, scale(stone, 0.95));
    oct_flat(mb, co, H - 0.55, o.apo(H - 0.55) + 0.18, co.apo(H - 0.55), true, stone);
    oct_flat(mb, o, H, o.apo(H) - 0.3, o.apo(H) + 0.18, true, stone);
    { Oct in = o; in.r0 -= 0.3; in.r1 -= 0.3; for (int k = 0; k < 8; k++)
        face(mb, in.P(k, -in.half(H), H), in.P(k, in.half(H), H), in.P(k, in.half(H - 0.4), H - 0.4), in.P(k, -in.half(H - 0.4), H - 0.4), scale(stone, 0.8), o.N(k) * -1.0); }
    oct_flat(mb, o, H - 0.4, 0, o.apo(H) - 0.3, true, rgb(0.36, 0.35, 0.33));
    if (close) tube(mb, c + UP * (H - 0.4), c + UP * (H + 2.6), 0.05, 4, rgb(0.3, 0.3, 0.3));       // the lightning rod
}

// ---- a steel standpipe on the ground ----
void steel_standpipe(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double fy) {
    const double R = w.tankD / 2, roofH = w.roofH, hs = t.y1 - roofH;
    const Col paint = C3(w.colour), conc = rgb(0.66, 0.65, 0.61);
    const int S = close ? 56 : 20;
    band(mb, c, R + 0.4, fy, R + 0.4, 0.5, S, conc, true, 0.05);                      // the ring footing
    band(mb, c, R + 0.4, 0.5, R * 0.99, 0.5, S, conc, true, 0.05);
    band(mb, c, R, 0.45, R, hs, S, paint);
    if (close) {                                                                       // the courses of plate, thinning upwards
        for (double y = 0.5 + 2.3; y < hs - 0.6; y += 2.3) band(mb, c, R + 0.03, y - 0.035, R + 0.03, y + 0.035, S, scale(paint, 0.82), true, 0.0);
    }
    band(mb, c, R, hs, R + 0.12, hs, S, scale(paint, 0.7));
    band(mb, c, R + 0.12, hs, R + 0.12, hs + 0.22, S, scale(paint, 0.9));
    band(mb, c, R + 0.12, hs + 0.22, 0.9, hs + roofH, S, scale(paint, 0.97));
    band(mb, c, 0.9, hs + roofH, 0.9, hs + roofH + 0.6, 12, paint);                   // the vent at the crown, under its hood
    band(mb, c, 1.25, hs + roofH + 0.6, 0.12, hs + roofH + 1.1, 12, scale(paint, 0.95));
    band(mb, c, 0.9, hs + roofH + 0.6, 1.25, hs + roofH + 0.6, 12, scale(paint, 0.7));
    if (!close) return;
    // the handrail round the roof's edge: posts and two rails
    const double rr = R - 0.25, y0 = hs + 0.22 + (roofH - 0.22) * 0.25 / (R + 0.12 - 0.9);
    const double rails[2] = {0.55, 1.05};
    for (double rl : rails) band(mb, c, rr, y0 + rl - 0.03, rr, y0 + rl + 0.03, S, scale(paint, 0.7), true, 0.0);
    for (int k = 0; k < S; k += 2) { double a = 2 * PI * k / S; tube(mb, ring(c, rr, a, y0 - 0.05), ring(c, rr, a, y0 + 1.08), 0.03, 4, scale(paint, 0.7)); }
    // the ladder up the side, with hoops round it from 3 m up
    const double a = w.front + PI / 2; const V3 o = V3{m_cos(a), 0, m_sin(a)}, sd = V3{-m_sin(a), 0, m_cos(a)} * 0.23;
    V3 l0 = c + o * (R + 0.22) + UP * 0.5, l1 = c + o * (R + 0.22) + UP * (hs + 1.1);
    for (int s2 = -1; s2 <= 1; s2 += 2) tube(mb, l0 + sd * s2, l1 + sd * s2, 0.025, 4, scale(paint, 0.7));
    for (double y = 0.4; y < hs + 0.6 - 0.5; y += 0.9) { V3 p = l0 + UP * y; tube(mb, p - sd, p + sd, 0.018, 3, scale(paint, 0.7)); }
    for (double y = 3.0; y < hs; y += 1.5) {
        V3 p = l0 + UP * y;
        for (int j = 0; j < 6; j++) {
            double t0 = PI * j / 6, t1 = PI * (j + 1) / 6;
            tube(mb, p + o * (0.35 * m_sin(t0)) + sd * (m_cos(t0) / 0.23 * 0.35), p + o * (0.35 * m_sin(t1)) + sd * (m_cos(t1) / 0.23 * 0.35), 0.02, 3, scale(paint, 0.7));
        }
    }
}

// ---- a campanile (Fort Sheridan) ----
// A square shaft of cream brick with a round turret at each corner, a road arch through its foot, a line of narrow stair
// windows up the middle of each face; the turrets end under stone caps below a belvedere, its corners cut where they
// stood, with three round-arched windows to a face under a frieze of little brick arches and a copper cornice: the
// tower as it was left in 1949, 58 ft lower than built (a photograph of 2020)
void campanile(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double fy) {
    const double H = t.y1, hw = w.tankD / 2;                      // tankD: the width across the shaft, turrets and all
    const double rt = hw * 0.235, hc = hw - rt;                    // the turrets' radius; they stand on the corners of the core
    const double yt = H - 7.2, yk = H - 1.25;                      // the turrets' caps, the cornice's foot
    const Col brick = C3(w.colour), stone = C3(w.trim), copper = C3(w.roofCol), dark = rgb(0.12, 0.13, 0.15);
    const int S = close ? 16 : 8, seg = close ? 8 : 3;
    const V3 ax = V3{m_cos(w.front), 0, m_sin(w.front)}, az = V3{-m_sin(w.front), 0, m_cos(w.front)};
    // the four faces of the core between the turrets, each with its frame: n out, r along it to the right as one faces it
    for (int f = 0; f < 4; f++) {
        const double a = f * PI / 2;
        const V3 n = ax * m_cos(a) + az * m_sin(a), r = ax * m_sin(a) - az * m_cos(a);
        auto F = [&](double u, double y, double out) { return c + n * (hc + out) + r * u + UP * y; };
        face(mb, F(-hc, fy, 0.15), F(hc, fy, 0.15), F(hc, 1.1, 0.15), F(-hc, 1.1, 0.15), scale(stone, 0.92), n);      // the plinth
        face(mb, F(-hc, 1.1, 0.15), F(hc, 1.1, 0.15), F(hc, 1.1, 0), F(-hc, 1.1, 0), stone, UP);
        face(mb, F(-hc, 1.1, 0), F(hc, 1.1, 0), F(hc, yt, 0), F(-hc, yt, 0), brick, n);                                 // the wall
        if (f == 0 || f == 2) {                                                     // the road arch, through from face to face
            const double ah = m_min(2.3, hc - 0.9), y1 = 6.2, ys = y1 - ah;
            face(mb, F(-ah, 0, 0.03), F(ah, 0, 0.03), F(ah, ys, 0.03), F(-ah, ys, 0.03), dark, n);
            for (int j = 0; j < seg * 2; j++) {
                double t0 = PI * j / (seg * 2), t1 = PI * (j + 1) / (seg * 2);
                tri(mb, F(0, ys, 0.03), F(ah * m_cos(t0), ys + ah * m_sin(t0), 0.03), F(ah * m_cos(t1), ys + ah * m_sin(t1), 0.03), dark, n);
                face(mb, F((ah) * m_cos(t0), ys + ah * m_sin(t0), 0.05), F((ah + 0.45) * m_cos(t0), ys + (ah + 0.45) * m_sin(t0), 0.05),
                     F((ah + 0.45) * m_cos(t1), ys + (ah + 0.45) * m_sin(t1), 0.05), F(ah * m_cos(t1), ys + ah * m_sin(t1), 0.05), stone, n);   // its voussoirs
            }
        }
        for (double y = 9.0; y + 1.9 < yt - 1.0; y += 5.4)                          // the stair's windows up the middle
            face(mb, F(-0.28, y, 0.03), F(0.28, y, 0.03), F(0.28, y + 1.9, 0.03), F(-0.28, y + 1.9, 0.03), dark, n);
        // the belvedere's face: three round-arched windows over a stone sill, under a frieze of little arches
        const double hm = hc - rt * 0.9, yw0 = yt + 0.9, yw1 = yk - 1.45;
        face(mb, F(-hm, yt, 0), F(hm, yt, 0), F(hm, yk, 0), F(-hm, yk, 0), brick, n);
        face(mb, F(-hm, yt + 0.55, 0.08), F(hm, yt + 0.55, 0.08), F(hm, yw0, 0.08), F(-hm, yw0, 0.08), stone, n);
        face(mb, F(-hm, yw0, 0.08), F(hm, yw0, 0.08), F(hm, yw0, 0), F(-hm, yw0, 0), stone, UP);
        const double wh = m_min(0.5, hm / 3.6);
        for (int i = -1; i <= 1; i++) {
            const double u = i * hm * 0.62, ys = yw1 - wh;
            face(mb, F(u - wh, yw0, 0.03), F(u + wh, yw0, 0.03), F(u + wh, ys, 0.03), F(u - wh, ys, 0.03), dark, n);
            for (int j = 0; j < seg; j++) {
                double t0 = PI * j / seg, t1 = PI * (j + 1) / seg;
                tri(mb, F(u, ys, 0.03), F(u + wh * m_cos(t0), ys + wh * m_sin(t0), 0.03), F(u + wh * m_cos(t1), ys + wh * m_sin(t1), 0.03), dark, n);
            }
        }
        face(mb, F(-hm, yk - 0.75, 0.1), F(hm, yk - 0.75, 0.1), F(hm, yk, 0.1), F(-hm, yk, 0.1), scale(brick, 1.05), n);     // the frieze
        face(mb, F(-hm, yk - 0.75, 0.1), F(hm, yk - 0.75, 0.1), F(hm, yk - 0.75, 0), F(-hm, yk - 0.75, 0), scale(brick, 0.7), UP * -1.0);
        if (close) for (int j = 0; j < 9; j++) {                                    // its little arches, in shadow
            const double u = -hm + (j + 0.5) * 2 * hm / 9, rr = hm / 9 * 0.62, yy = yk - 0.62;
            for (int q = 0; q < 4; q++) {
                double t0 = PI * q / 4, t1 = PI * (q + 1) / 4;
                tri(mb, F(u, yy, 0.12), F(u + rr * m_cos(t0), yy + rr * m_sin(t0), 0.12), F(u + rr * m_cos(t1), yy + rr * m_sin(t1), 0.12), scale(brick, 0.62), n);
            }
        }
        // the cut corner, where the turret stood, and the copper cornice flaring out over everything
        const double a2 = a + PI / 4; const V3 n2 = ax * m_cos(a2) + az * m_sin(a2);
        const V3 q0 = c + n * hc + r * hm, q1 = c + n * hm + r * hc;          // (the corner's two ends, from this face to the next)
        face(mb, q0 + UP * yt, q1 + UP * yt, q1 + UP * yk, q0 + UP * yk, scale(brick, 0.95), n2);
        face(mb, F(-hm, yk, 0), F(hm, yk, 0), F(hm, yk + 0.55, 0.55), F(-hm, yk + 0.55, 0.55), scale(copper, 0.85), n * 0.5 - UP);
        face(mb, F(-hm - 0.23, yk + 0.55, 0.55), F(hm + 0.23, yk + 0.55, 0.55), F(hm + 0.23, H, 0.55), F(-hm - 0.23, H, 0.55), copper, n);
        const V3 e0 = q0 + n * 0.55 + r * 0.23, e1 = q1 + n2 * 0.55;       // the cornice round the cut corner
        face(mb, q0 + UP * yk, q1 + UP * yk, (q1 + n2 * 0.55) + UP * (yk + 0.55), e0 + UP * (yk + 0.55), scale(copper, 0.85), n2 * 0.5 - UP);
        face(mb, e0 + UP * (yk + 0.55), (q1 + n2 * 0.55 - r * 0.0) + UP * (yk + 0.55), e1 + UP * H, e0 + UP * H, copper, n2);
        face(mb, F(-hm - 0.23, H, 0.55), F(hm + 0.23, H, 0.55), F(hm, H, -hm), F(-hm, H, -hm), scale(copper, 0.8), UP);       // the roof, low
    }
    // the turrets: round, the height of the shaft, under stone caps
    for (int k = 0; k < 4; k++) {
        const double a = k * PI / 2 + PI / 4;
        const V3 q = c + (ax * m_cos(a) + az * m_sin(a)) * (hc * 1.41421356);
        band(mb, q, rt + 0.15, fy, rt + 0.15, 1.1, S, scale(stone, 0.92));
        band(mb, q, rt + 0.15, 1.1, rt, 1.1, S, stone);
        band(mb, q, rt, 1.1, rt, yt - 0.55, S, brick);
        band(mb, q, rt, yt - 0.55, rt + 0.1, yt - 0.45, S, stone);
        band(mb, q, rt + 0.1, yt - 0.45, rt + 0.1, yt + 0.1, S, stone);
        band(mb, q, rt + 0.1, yt + 0.1, rt * 0.45, yt + 0.75, S, scale(stone, 0.95));
        band(mb, q, rt * 0.45, yt + 0.75, 0.05, yt + 0.95, S, scale(stone, 0.95));
    }
}
}

// ---- an Art Deco tower over a town hall (the Town of Lake, Milwaukee, 1938-40) ----
// An octagonal shaft of unpainted poured concrete round the steel frame of a million-gallon tank, nine storeys to a
// shallow metal dome. High on every face a tall window of steel sash, gridded (one in the middle of the front and back,
// a pair on each side, one on each face between), a deep horizontal slot over it, fine grooves running up from it to the
// coping and down from it towards the foot; lower down, a storey or two of windows looking out over the offices' roofs.
// The town's offices round its foot: a two-storey block in the middle, one-storey wings beside it along the street, and
// before it all an entrance pavilion rising higher, its door under a tall window. (The Wisconsin Historical Society's
// record HI109581 and its photographs of the 1940s to the 2010s; the sizes from their proportions, the plan from
// OpenStreetMap and the 1951 air photograph.)
namespace {
struct Hole { double u0, u1, y0, y1; };
// a wall in a plane, at(u, y) its point u along it and y up, from ua to ub and ya to yb, with holes left in it (holes do
// not overlap one another), facing n
template <class At> void holed_wall(MeshBuilder& mb, At at, double ua, double ub, double ya, double yb, const Hole* h, int nh, Col col, V3 n) {
    double ys[64]; int m = 0;
    ys[m++] = ya; ys[m++] = yb;
    for (int i = 0; i < nh && m < 62; i++) {
        if (h[i].y0 > ya && h[i].y0 < yb) ys[m++] = h[i].y0;
        if (h[i].y1 > ya && h[i].y1 < yb) ys[m++] = h[i].y1;
    }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    for (int i = 0; i + 1 < m; i++) {
        const double y0 = ys[i], y1 = ys[i + 1], ym = (y0 + y1) / 2;
        if (y1 - y0 < 1e-6) continue;
        double iv[32][2]; int k = 0;
        for (int j = 0; j < nh && k < 32; j++) if (h[j].y0 <= ym && h[j].y1 >= ym) { iv[k][0] = h[j].u0; iv[k][1] = h[j].u1; k++; }
        for (int a = 1; a < k; a++) for (int b = a; b > 0 && iv[b][0] < iv[b - 1][0]; b--) {
            double t0 = iv[b][0], t1 = iv[b][1]; iv[b][0] = iv[b - 1][0]; iv[b][1] = iv[b - 1][1]; iv[b - 1][0] = t0; iv[b - 1][1] = t1;
        }
        double u = ua;
        for (int j = 0; j < k; j++) {
            if (iv[j][0] > u + 1e-6) face(mb, at(u, y0), at(iv[j][0], y0), at(iv[j][0], y1), at(u, y1), col, n);
            u = m_max(u, iv[j][1]);
        }
        if (ub > u + 1e-6) face(mb, at(u, y0), at(ub, y0), at(ub, y1), at(u, y1), col, n);
    }
}
// a window in such a hole, its glass sunk `in` behind the wall's face: the reveals round it, the glass, and the sash's
// bars (nc lights across, nr up); far off (close false) only the glass, laid on the unbroken wall
template <class At> void sunk_window(MeshBuilder& mb, At at, V3 n, V3 along, const Hole& w, double in, int nc, int nr, Col glass, Col wall, Col bar, bool close, double b = 0.045) {
    if (!close) { face(mb, at(w.u0, w.y0) + n * 0.03, at(w.u1, w.y0) + n * 0.03, at(w.u1, w.y1) + n * 0.03, at(w.u0, w.y1) + n * 0.03, glass, n); return; }
    auto Q = [&](double u, double y, double d) { return at(u, y) - n * d; };
    face(mb, Q(w.u0, w.y0, in), Q(w.u1, w.y0, in), Q(w.u1, w.y1, in), Q(w.u0, w.y1, in), glass, n);
    face(mb, Q(w.u0, w.y0, 0), Q(w.u0, w.y1, 0), Q(w.u0, w.y1, in), Q(w.u0, w.y0, in), scale(wall, 0.8), along);
    face(mb, Q(w.u1, w.y0, 0), Q(w.u1, w.y1, 0), Q(w.u1, w.y1, in), Q(w.u1, w.y0, in), scale(wall, 0.8), along * -1.0);
    face(mb, Q(w.u0, w.y1, 0), Q(w.u1, w.y1, 0), Q(w.u1, w.y1, in), Q(w.u0, w.y1, in), scale(wall, 0.62), UP * -1.0);
    face(mb, Q(w.u0, w.y0, 0), Q(w.u1, w.y0, 0), Q(w.u1, w.y0, in), Q(w.u0, w.y0, in), scale(wall, 1.03), UP);
    const double d = in - 0.02;
    face(mb, Q(w.u0, w.y0, d), Q(w.u0 + b, w.y0, d), Q(w.u0 + b, w.y1, d), Q(w.u0, w.y1, d), bar, n);          // the frame round it
    face(mb, Q(w.u1 - b, w.y0, d), Q(w.u1, w.y0, d), Q(w.u1, w.y1, d), Q(w.u1 - b, w.y1, d), bar, n);
    face(mb, Q(w.u0, w.y0, d), Q(w.u1, w.y0, d), Q(w.u1, w.y0 + b, d), Q(w.u0, w.y0 + b, d), bar, n);
    face(mb, Q(w.u0, w.y1 - b, d), Q(w.u1, w.y1 - b, d), Q(w.u1, w.y1, d), Q(w.u0, w.y1, d), bar, n);
    for (int i = 1; i < nc; i++) {
        const double x = w.u0 + (w.u1 - w.u0) * i / nc;
        face(mb, Q(x - b, w.y0, d), Q(x + b, w.y0, d), Q(x + b, w.y1, d), Q(x - b, w.y1, d), bar, n);
    }
    for (int j = 1; j < nr; j++) {
        const double y = w.y0 + (w.y1 - w.y0) * j / nr;
        face(mb, Q(w.u0, y - b, d), Q(w.u1, y - b, d), Q(w.u1, y + b, d), Q(w.u0, y + b, d), bar, n);
    }
}
// a box from s0 to s1 deep and u0 to u1 along, fy to h high, in the frame P(s, u, y): its four walls and its roof
template <class Pf> void box(MeshBuilder& mb, Pf P, V3 F, V3 T, double s0, double s1, double u0, double u1, double fy, double h, Col col) {
    face(mb, P(s1, u0, fy), P(s1, u1, fy), P(s1, u1, h), P(s1, u0, h), col, F);
    face(mb, P(s0, u0, fy), P(s0, u1, fy), P(s0, u1, h), P(s0, u0, h), scale(col, 0.95), F * -1.0);
    face(mb, P(s0, u0, fy), P(s1, u0, fy), P(s1, u0, h), P(s0, u0, h), scale(col, 0.97), T * -1.0);
    face(mb, P(s0, u1, fy), P(s1, u1, fy), P(s1, u1, h), P(s0, u1, h), scale(col, 0.97), T);
    face(mb, P(s0, u0, h), P(s1, u0, h), P(s1, u1, h), P(s0, u1, h), scale(col, 0.6), UP);
}
// a coping round a flat roof's edge: a band a little proud of the walls, from h - 0.35 to h + 0.1
template <class Pf> void coping(MeshBuilder& mb, Pf P, V3 F, V3 T, double s0, double s1, double u0, double u1, double h, Col col) {
    const double e = 0.1, y0 = h - 0.35, y1 = h + 0.1;
    face(mb, P(s1 + e, u0 - e, y0), P(s1 + e, u1 + e, y0), P(s1 + e, u1 + e, y1), P(s1 + e, u0 - e, y1), scale(col, 1.03), F);
    face(mb, P(s0 - e, u0 - e, y0), P(s0 - e, u1 + e, y0), P(s0 - e, u1 + e, y1), P(s0 - e, u0 - e, y1), col, F * -1.0);
    face(mb, P(s0 - e, u0 - e, y0), P(s1 + e, u0 - e, y0), P(s1 + e, u0 - e, y1), P(s0 - e, u0 - e, y1), col, T * -1.0);
    face(mb, P(s0 - e, u1 + e, y0), P(s1 + e, u1 + e, y0), P(s1 + e, u1 + e, y1), P(s0 - e, u1 + e, y1), col, T);
    face(mb, P(s0 - e, u0 - e, y1), P(s1 + e, u0 - e, y1), P(s1 + e, u1 + e, y1), P(s0 - e, u1 + e, y1), scale(col, 0.9), UP);
    face(mb, P(s0 - e, u0 - e, y0), P(s1 + e, u0 - e, y0), P(s1 + e, u1 + e, y0), P(s0 - e, u1 + e, y0), scale(col, 0.6), UP * -1.0);
}
}
void deco_tower(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double fy) {
    const double H = w.tankH > 0 ? w.tankH : t.y1 - 3.5, A = w.tankD / 2, rise = w.roofH > 0 ? w.roofH : 3.5;
    const Col wall = C3(w.colour), frame = C3(w.trim), dome = C3(w.roofCol), glass = rgb(0.13, 0.16, 0.20), groove = scale(C3(w.colour), 0.84);
    const V3 F{m_cos(w.front), 0, m_sin(w.front)}, T{m_sin(w.front), 0, -m_cos(w.front)};
    const V3 ct = c;                                             // the tower in the middle of the offices
    const Oct o{ct, w.front, 0, H, A, A};
    const double hf = o.half(0);
    // the shaft's windows, face by face (k 0 the front, 4 the back, 2 and 6 the sides, odd k the faces between)
    const double yg0 = 0.66 * H, yg1 = yg0 + 5.6, ysl = yg1 + 2.8;          // the tall windows, and the slot over them
    const double lo[2][2] = {{10.0, 11.3}, {13.1, 14.5}};                    // the two lower rows
    for (int k = 0; k < 8; k++) {
        Hole h[8]; int nc[8], nr[8], n = 0;
        double gu[2]; int ng = 0;                                            // the tall windows' middles
        if (k & 1) {
            h[n] = Hole{-1.2, 1.2, yg0 - 0.3, yg1 + 0.3}; nc[n] = 2; nr[n] = 4; n++; gu[ng++] = 0;
            for (int r = 0; r < 2; r++) { h[n] = Hole{-0.7, 0.7, lo[r][0], lo[r][1]}; nc[n] = 2; nr[n] = 1; n++; }
        } else if (k == 2 || k == 6) {
            for (int s = -1; s <= 1; s += 2) {
                h[n] = Hole{s * 2.0 - 1.1, s * 2.0 + 1.1, yg0, yg1}; nc[n] = 2; nr[n] = 3; n++; gu[ng++] = s * 2.0;
                for (int r = 0; r < 2; r++) { h[n] = Hole{s * 2.0 - 1.1, s * 2.0 + 1.1, lo[r][0], lo[r][1]}; nc[n] = 3; nr[n] = 1; n++; }
            }
        } else {
            h[n] = Hole{-1.5, 1.5, yg0, yg1}; nc[n] = 2; nr[n] = 3; n++; gu[ng++] = 0;
            for (int r = 0; r < 2; r++) { h[n] = Hole{-1.45, 1.45, lo[r][0], lo[r][1]}; nc[n] = 3; nr[n] = 1; n++; }
        }
        auto at = [&](double u, double y) { return o.P(k, u, y); };
        const Col wk = scale(wall, 0.97 + 0.03 * (k & 1));
        if (close) holed_wall(mb, at, -hf, hf, fy, H, h, n, wk, o.N(k));
        else face(mb, at(-hf, fy), at(hf, fy), at(hf, H), at(-hf, H), wk, o.N(k));
        for (int i = 0; i < n; i++) sunk_window(mb, at, o.N(k), o.T(k), h[i], 0.3, nc[i], nr[i], glass, wk, frame, close, 0.1);
        // the slot over each tall window, and (close to) the grooves: up from the slot to the coping, down from the window
        // towards the lower rows, and one near each corner from the offices' roof to the coping
        for (int g = 0; g < ng; g++) {
            const double hw = (k & 1) ? 1.5 : (k == 2 || k == 6) ? 1.4 : 1.8, u = gu[g];
            face(mb, o.P(k, u - hw, ysl, -0.03), o.P(k, u + hw, ysl, -0.03), o.P(k, u + hw, ysl + 0.38, -0.03), o.P(k, u - hw, ysl + 0.38, -0.03), scale(glass, 1.3), o.N(k));
            if (!close) continue;
            face(mb, o.P(k, u - 0.07, ysl + 0.9, -0.03), o.P(k, u + 0.07, ysl + 0.9, -0.03), o.P(k, u + 0.07, H - 0.9, -0.03), o.P(k, u - 0.07, H - 0.9, -0.03), groove, o.N(k));
            face(mb, o.P(k, u - 0.07, 15.3, -0.03), o.P(k, u + 0.07, 15.3, -0.03), o.P(k, u + 0.07, yg0 - 0.9, -0.03), o.P(k, u - 0.07, yg0 - 0.9, -0.03), groove, o.N(k));
        }
        if (close) for (int s = -1; s <= 1; s += 2) {
            const double u = s * (hf - 0.5);
            face(mb, o.P(k, u - 0.08, 9.9, -0.03), o.P(k, u + 0.08, 9.9, -0.03), o.P(k, u + 0.08, H - 0.9, -0.03), o.P(k, u - 0.08, H - 0.9, -0.03), groove, o.N(k));
        }
    }
    // the coping, a little proud, the roof inside it, and the dome: a shallow cap of a sphere, the metal of the tank's roof
    oct_ring(mb, o, H - 0.55, H, 0.12, scale(wall, 1.03));
    oct_flat(mb, o, H - 0.55, A, A + 0.12, false, scale(wall, 0.7));
    oct_flat(mb, o, H, A * 0.93, A + 0.12, true, scale(wall, 0.92));
    {
        // the dome springs from a low drum a little inside the coping (it shows over the parapet from the street)
        const double Rd = A * 0.88, Hd = H + 0.6, Rs = (Rd * Rd + rise * rise) / (2 * rise), y0 = Hd + rise - Rs;
        const int n = close ? 8 : 3, S = close ? 32 : 12;
        auto hy = [&](double r) { return y0 + m_sqrt(m_max(0.0, Rs * Rs - r * r)); };     // the cap's height at radius r
        band(mb, ct, A * 0.93, H, Rd + 0.15, H, S, scale(wall, 0.8));
        band(mb, ct, Rd + 0.15, H - 0.2, Rd + 0.15, Hd, S, scale(wall, 0.95));
        band(mb, ct, Rd + 0.15, Hd, Rd, Hd, S, scale(wall, 0.9));
        for (int j = 0; j < n; j++) {
            const double r0 = Rd * (1 - (double)j / n), r1 = Rd * (1 - (double)(j + 1) / n);
            band(mb, ct, r0, hy(r0), r1, hy(r1), S, dome);
        }
    }
    // the offices, in the frame P(s, u, y): s east, out to 6th Street, u north along it. As OpenStreetMap draws the
    // building, a square 40.5 m each way with a notch in the middle of each side: a one-storey wing at each corner, a
    // two-storey block round the tower's foot between them (its walls the notches' backs), and in the notch on the street
    // side the entrance pavilion, higher, set back 2.2 m from the wings' fronts
    auto P = [&](double s, double u, double y) { return c + F * s + T * u + V3{0, y, 0}; };
    const double WI = 5.2, WO = 20.2, HW = 5.6;                  // the wings' inner and outer edges, their height
    const double BW = -12.8, BE = 10.7, BU = 12.75, HC = 9.5;    // the middle block: its west and east walls, its sides
    const double PF = 18.0, PU = 5.25, HP = 12.2;                // the pavilion: its front, its half width, its height
    const double y1a = 1.25, y1b = 3.25, y2a = 6.2, y2b = 7.8;   // the windows of the ground floor and of the upper one
    // a wall facing n (F or T, either way), with windows of three lights (or a door, when a hole starts at the ground)
    auto wall_at = [&](bool alongU, double fixed, double sgn, double a0, double a1, double h, const Hole* hs, int nh, Col col) {
        const V3 n = (alongU ? F : T) * sgn, along = alongU ? T : F;
        auto at = [&](double a, double y) { return alongU ? P(fixed, a, y) : P(a, fixed, y); };
        if (close) holed_wall(mb, at, a0, a1, fy, h, hs, nh, col, n); else face(mb, at(a0, fy), at(a1, fy), at(a1, h), at(a0, h), col, n);
        for (int i = 0; i < nh; i++) {
            if (hs[i].y0 < 0.6) sunk_window(mb, at, n, along, hs[i], 0.35, 2, 1, rgb(0.22, 0.18, 0.13), col, scale(frame, 0.7), close, 0.05);
            else sunk_window(mb, at, n, along, hs[i], 0.22, 3, 2, glass, col, frame, close, 0.05);
        }
    };
    auto roof = [&](double s0, double s1, double u0, double u1, double h) {
        face(mb, P(s0, u0, h), P(s1, u0, h), P(s1, u1, h), P(s0, u1, h), scale(wall, 0.6), UP);
        if (close) coping(mb, P, F, T, s0, s1, u0, u1, h, wall);
    };
    // the wings: three windows along each outer face, one looking into each notch beside it
    for (int ss = -1; ss <= 1; ss += 2) for (int su = -1; su <= 1; su += 2) {
        const double s0 = ss < 0 ? -WO : WI, s1 = ss < 0 ? -WI : WO, u0 = su < 0 ? -WO : WI, u1 = su < 0 ? -WI : WO;
        Hole hu[3], hs[3];
        for (int j = 0; j < 3; j++) {
            const double a = WI + 2.6 + 4.6 * j;
            hu[j] = Hole{su * a - 1.1, su * a + 1.1, y1a, y1b}; hs[j] = Hole{ss * a - 1.1, ss * a + 1.1, y1a, y1b};
        }
        wall_at(true, ss * WO, ss, u0, u1, HW, hu, 3, ss > 0 ? wall : scale(wall, 0.95));          // the outer end, east or west
        wall_at(false, su * WO, su, s0, s1, HW, hs, 3, scale(wall, 0.97));                          // the outer side, north or south
        const Hole nu{su * 16.5 - 1.1, su * 16.5 + 1.1, y1a, y1b}, ns{ss * 16.5 - 1.1, ss * 16.5 + 1.1, y1a, y1b};
        wall_at(true, ss * WI, -ss, u0, u1, HW, &nu, 1, scale(wall, 0.95));                         // into the north or south notch
        if (ss < 0) wall_at(false, su * WI, -su, s0, s1, HW, &ns, 1, scale(wall, 0.97));             // into the west notch
        else wall_at(false, su * WI, -su, s0, s1, HW, nullptr, 0, scale(wall, 0.97));                // beside the pavilion
        roof(s0, s1, u0, u1, HW);
    }
    // the middle block: its upper storey over the wings' roofs, both storeys and a side door where it backs a notch
    {
        Hole he[2] = {{-9.0 - 1.1, -9.0 + 1.1, y2a, y2b}, {9.0 - 1.1, 9.0 + 1.1, y2a, y2b}};
        wall_at(true, BE, 1, -BU, BU, HC, he, 2, wall);
        Hole hw[7] = {{-9.0 - 1.1, -9.0 + 1.1, y2a, y2b}, {9.0 - 1.1, 9.0 + 1.1, y2a, y2b}, {-3.0 - 1.1, -3.0 + 1.1, y2a, y2b}, {3.0 - 1.1, 3.0 + 1.1, y2a, y2b},
                      {-3.0 - 1.1, -3.0 + 1.1, y1a, y1b}, {3.0 - 1.1, 3.0 + 1.1, y1a, y1b}, {-0.8, 0.8, 0.0, 2.5}};
        wall_at(true, BW, -1, -BU, BU, HC, hw, 7, scale(wall, 0.95));
        for (int su = -1; su <= 1; su += 2) {
            Hole hn[7] = {{-9.0 - 1.1, -9.0 + 1.1, y2a, y2b}, {9.0 - 1.1, 9.0 + 1.1, y2a, y2b}, {-3.0 - 1.1, -3.0 + 1.1, y2a, y2b}, {3.0 - 1.1, 3.0 + 1.1, y2a, y2b},
                          {-3.0 - 1.1, -3.0 + 1.1, y1a, y1b}, {3.0 - 1.1, 3.0 + 1.1, y1a, y1b}, {-0.8, 0.8, 0.0, 2.5}};
            wall_at(false, su * BU, su, BW, BE, HC, hn, 7, scale(wall, 0.97));
        }
        roof(BW, BE, -BU, BU, HC);
    }
    // the entrance pavilion: a bay recessed between plain piers holding the doors, a dark panel over them and a tall
    // window above, a slot high up; its outer parts a step behind its middle; three steps up to the doors
    {
        const double PM = 3.4, PB = 1.65, rec = 0.5;            // the middle's half width, the bay's, the bay's depth
        const Hole bay{-PB, PB, fy, 7.6}, slot{-0.18, 0.18, 9.3, 10.9};
        const Hole mid[2] = {bay, slot};
        auto atF = [&](double u, double y) { return P(PF, u, y); };
        if (close) holed_wall(mb, atF, -PM, PM, fy, HP, mid, 2, wall, F); else face(mb, atF(-PM, fy), atF(PM, fy), atF(PM, HP), atF(-PM, HP), wall, F);
        sunk_window(mb, atF, F, T, slot, 0.3, 1, 1, glass, wall, frame, close);
        for (int sg = -1; sg <= 1; sg += 2) {
            const double u0 = sg < 0 ? -PU : PM, u1 = sg < 0 ? -PM : PU;
            face(mb, P(PF - 0.3, u0, fy), P(PF - 0.3, u1, fy), P(PF - 0.3, u1, HP), P(PF - 0.3, u0, HP), scale(wall, 0.97), F);
            face(mb, P(PF - 0.3, sg * PM, fy), P(PF, sg * PM, fy), P(PF, sg * PM, HP), P(PF - 0.3, sg * PM, HP), scale(wall, 0.85), T * (double)sg);
            face(mb, P(BE, sg * PU, fy), P(PF - 0.3, sg * PU, fy), P(PF - 0.3, sg * PU, HP), P(BE, sg * PU, HP), scale(wall, 0.93), T * (double)sg);
        }
        roof(BE, PF, -PU, PU, HP);
        if (!close) {
            face(mb, P(PF + 0.03, -1.0, 0.5), P(PF + 0.03, 1.0, 0.5), P(PF + 0.03, 1.0, 7.2), P(PF + 0.03, -1.0, 7.2), glass, F);
        } else {
            // the bay: its back wall with the doors, the panel and the window; its sides and its head
            const double sb = PF - rec;
            auto atB = [&](double u, double y) { return P(sb, u, y); };
            const Hole door{-1.0, 1.0, 0.5, 2.5}, panel{-1.0, 1.0, 2.7, 4.1}, tall{-1.0, 1.0, 5.0, 7.2};
            const Hole bh[3] = {door, panel, tall};
            holed_wall(mb, atB, -PB, PB, fy, 7.6, bh, 3, scale(wall, 0.92), F);
            sunk_window(mb, atB, F, T, door, 0.15, 2, 1, rgb(0.24, 0.20, 0.14), scale(wall, 0.92), scale(frame, 0.75), close, 0.06);
            sunk_window(mb, atB, F, T, panel, 0.1, 1, 1, rgb(0.17, 0.16, 0.15), scale(wall, 0.92), frame, close, 0.05);
            sunk_window(mb, atB, F, T, tall, 0.15, 3, 2, glass, scale(wall, 0.92), frame, close, 0.07);
            for (int sg = -1; sg <= 1; sg += 2)
                face(mb, P(sb, sg * PB, fy), P(PF, sg * PB, fy), P(PF, sg * PB, 7.6), P(sb, sg * PB, 7.6), scale(wall, 0.8), T * (double)-sg);
            face(mb, P(sb, -PB, 7.6), P(PF, -PB, 7.6), P(PF, PB, 7.6), P(sb, PB, 7.6), scale(wall, 0.62), UP * -1.0);
            face(mb, P(sb, -PB, 0.5), P(PF, -PB, 0.5), P(PF, PB, 0.5), P(sb, PB, 0.5), scale(wall, 0.9), UP);       // its floor, the top step's level
            for (int i = 0; i < 5; i++) {                                                                     // scallops over the doors
                const double u = -1.0 + 0.4 * i + 0.2, r = 0.19, y = 2.52;
                for (int q = 0; q < 6; q++) {
                    const double a0 = PI * q / 6, a1 = PI * (q + 1) / 6;
                    tri(mb, P(sb + 0.03, u, y), P(sb + 0.03, u + r * m_cos(a0), y + r * m_sin(a0)), P(sb + 0.03, u + r * m_cos(a1), y + r * m_sin(a1)), scale(wall, 1.07), F);
                }
            }
            for (int i = 0; i < 3; i++) {                                                                     // the steps
                const double s1 = PF + 0.38 * (3 - i), y = 0.5 * (i + 1) / 3;
                box(mb, P, F, T, PF - 0.1, s1, -1.9, 1.9, fy, y, scale(wall, 0.88 + 0.03 * i));
            }
            for (int sg = -1; sg <= 1; sg += 2) {                                                             // their cheek walls, and lamps
                box(mb, P, F, T, PF - 0.1, PF + 1.3, sg < 0 ? -2.3 : 1.9, sg < 0 ? -1.9 : 2.3, fy, 1.0, scale(wall, 0.96));
                box(mb, P, F, T, PF, PF + 0.22, sg * 2.2 - 0.13, sg * 2.2 + 0.13, 2.1, 2.55, rgb(0.20, 0.19, 0.17));
                face(mb, P(PF + 0.23, sg * 2.2 - 0.09, 2.17), P(PF + 0.23, sg * 2.2 + 0.09, 2.17), P(PF + 0.23, sg * 2.2 + 0.09, 2.48), P(PF + 0.23, sg * 2.2 - 0.09, 2.48), rgb(0.86, 0.83, 0.70), F);
            }
        }
    }
}

void watertower_model(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double foot) {
    const double fy = -m_max(foot, 0.3);
    switch (w.style) {
        case WT_STANDPIPE: masonry_standpipe(mb, t, w, c, close, fy); break;
        case WT_OCTAGON: octagon_tower(mb, t, w, c, close, fy); break;
        case WT_STEELPIPE: steel_standpipe(mb, t, w, c, close, fy); break;
        case WT_CAMPANILE: campanile(mb, t, w, c, close, fy); break;
        case WT_DECO: deco_tower(mb, t, w, c, close, fy); break;
        default: elevated_tank(mb, t, w, c, close, fy); break;
    }
}
