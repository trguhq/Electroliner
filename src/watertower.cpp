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
//  - a campanile (Fort Sheridan, 1889-91, Holabird & Roche).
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
    auto P = [&](double x, double y, double z) { return c + ax * x + UP * y + az * z; };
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

void watertower_model(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double foot) {
    const double fy = -m_max(foot, 0.3);
    switch (w.style) {
        case WT_STANDPIPE: masonry_standpipe(mb, t, w, c, close, fy); break;
        case WT_OCTAGON: octagon_tower(mb, t, w, c, close, fy); break;
        case WT_STEELPIPE: steel_standpipe(mb, t, w, c, close, fy); break;
        case WT_CAMPANILE: campanile(mb, t, w, c, close, fy); break;
        default: elevated_tank(mb, t, w, c, close, fy); break;
    }
}
