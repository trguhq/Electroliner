// The landmarks seen from the Evanston 'L' (Howard Street to Linden Avenue, Wilmette) as they stood in June 1950, each
// modelled in its own right (a landmark tier of shape "model"; "model" in its record in data/prominent.json, its kind from
// MODEL_DYCHE on):
//  - Dyche Stadium (1926-27, James Gamble Rogers with Gavin Hadden, engineer), Northwestern University's football stadium at
//    Central Street and Ashland Avenue, 460 m west of the 'L' between Central and Isabella: from the Historic Illinois Building
//    Survey's record (HIBS CK-2024-2, 2024: its dimensions, its history, its historic photographs of about 1927 to 1975), the
//    plans, elevations and section in The American Architect of 5 January 1928, and the 1938-39 air photograph.
//  - The Baha'i House of Worship (Louis Bourgeois; superstructure 1931, its concrete ornament by John J. Earley's studio,
//    the exterior finished in January 1943), by Sheridan Road at Linden Avenue: from the Baha'i archives' photographs of
//    1943-1953 (bahai.media), Shaw, Metz & Dolio's section of 1945 and OpenStreetMap's plan.
//  - The gate of Calvary Cemetery on Chicago Avenue (James J. Egan), and across the street the Calvary station house of 1909,
//    boarded since the station closed in 1931 (chicago-l.org).
//  - The Hotel Orrington (1923), downtown Evanston.
// Detail is geometry and vertex colour only (no textures). docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every arch, row and window; far off: the masses
int SEED = 1;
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
// a slim upright post (a flagpole, a column) of square section w, centred at (u, v), from y0 to y1
void post(MeshBuilder& mb, double u, double v, double w, double y0, double y1, Col c) {
    const double h = w / 2;
    face(mb, P(u - h, v - h, y0), P(u + h, v - h, y0), P(u + h, v - h, y1), P(u - h, v - h, y1), scale(c, 0.92), S * -1.0);
    face(mb, P(u - h, v + h, y0), P(u + h, v + h, y0), P(u + h, v + h, y1), P(u - h, v + h, y1), scale(c, 0.86), S);
    face(mb, P(u - h, v - h, y0), P(u - h, v + h, y0), P(u - h, v + h, y1), P(u - h, v - h, y1), scale(c, 0.80), E * -1.0);
    face(mb, P(u + h, v - h, y0), P(u + h, v + h, y0), P(u + h, v + h, y1), P(u + h, v - h, y1), c, E);
}
// a quad lying on the ground (or on any level), corners in the plan
void flat(MeshBuilder& mb, double u0, double v0, double u1, double v1, double u2, double v2, double u3, double v3, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v1, y), P(u2, v2, y), P(u3, v3, y), c, UP);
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
struct P2 { double u, v; };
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
Col glass(int i, int j, double share, Col base = Col{30, 34, 38, 255}) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    Col c = scale(base, 0.85 + 0.3 * t); c.a = (u8)(h < share ? (0.05 + 0.85 * t) * 255 : 255);
    return c;
}
// glass `in` behind the wall's face in a hole: the reveals round it, the glass, its frame and bars (nc lights across, nr up);
// far off only the glass, on the unbroken wall
// (d0: the face stands that far out of the wall's plane)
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
// lettering on a wall, centred at (s, y), d out of it, reading left to right as seen from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d) {
    V3 r = cross(UP, w.n);          // to the right as one faces the wall from outside
    text3(mb, w.W(s, y, d), r, UP, w.n, str, height, th, gap, c);      // (it was drawn towards the left until 29 December 2026: the stadium's board read backwards)
}
// a surface of revolution about the upright through (u, v): radii and heights from the bottom up, seg sides, smooth shaded;
// `phase` turns its seams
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
}   // namespace

// ============================================================================================================================
// Dyche Stadium
// ============================================================================================================================
namespace {
// The frame: u east along the street grid (0.9 degrees off true east), v south, its origin the middle of the field (the
// 50-yard line, midway between the grandstands), y up from the ground there. Plans from the 1938-39 air photograph, checked
// against the outline of the old stadium on OpenStreetMap; sizes and heights from HIBS's record (feet given there).
//  - The west grandstand (1926-27): a crescent, double-decked, 702 ft long, 181 ft wide and 82 ft high at the centre line;
//    its exterior wall an arc of 17 bays (a round-arched arcade below a stringcourse, a square opening to each bay above),
//    the north and south ramp towers at its ends (97 ft high, 73 by 37.5 ft, eight storeys); the press box on the top of the
//    upper deck at the centre.
//  - The east grandstand: a crescent, one deck, 368 ft long at its outer wall, 142 ft wide at the centre line and 48 ft
//    high, an arcade of 13 bays.
//  - The steel grandstands of 1949 (Pittsburgh-Des Moines Steel Co.): the horseshoe round the south end, and the seats
//    north of the east grandstand (ASSUMED there by June 1950: HIBS takes them for the same work).
//  - The field: the gridiron inside the cinder running track (an oval of eight lanes), the straightaway run on along the
//    west side into the open north end. No lights: only temporary ones, in 1943 and 1944.
// Today's ground (the map's) is the field as lowered in 1997, "approximately 5 feet": the ground of 1950 lies GRADE above it.
const double GRADE = 1.65;
const double WO_C = 34.6, WO_R = 126.1, WO_V = 74.5;        // the west stand's outer wall: an arc centred on the axis at u = 34.6, to v = +-74.5
const double WF_U = -37.5, WF_K = 0.000904;                 // its front at the track: u = WF_U - WF_K v^2
const double W_END = 67.7;                                  // its seats end at v = +-67.7 (the end walls, from the towers' inner corners)
const double W_STRING = 12.6;                               // the stringcourse over the arcade: the top of the lower deck outside
const double EO_C = -28.2, EO_R = 110.7, EO_V = 53.8;       // the east stand's outer wall: an arc to v = +-53.8 (13 bays)
const double EF_U = 38.8, EF_K = 0.0009;                    // its front: u = EF_U + EF_K v^2
const double E_END = 66.0;                                  // its front's ends
const double E_STRING = 10.2;                               // the east wall's stringcourse
const double TR_A = 38.5, TR_W = 8.5, TR_C = 25.5;          // the running track: outer half width, its width; the ends' centres at v = +-25.5
const double T_L = 22.25, T_W = 11.43, T_H = 29.57;         // a ramp tower: 73 by 37.5 ft, 97 ft high
const Col CONC = K(0.82, 0.80, 0.75), CONC_D = K(0.68, 0.66, 0.62), RISER = K(0.56, 0.54, 0.50), TREAD = K(0.72, 0.71, 0.67),
          VOIDC = K(0.07, 0.07, 0.07), INSIDE = K(0.11, 0.11, 0.10), SOFFIT = K(0.45, 0.44, 0.41), CINDER = K(0.44, 0.33, 0.28),
          TURF = K(0.27, 0.46, 0.20), TURF2 = K(0.25, 0.43, 0.19), APRON = K(0.33, 0.44, 0.23), CHALK = K(0.92, 0.92, 0.88),
          STEEL = K(0.40, 0.42, 0.40), STEELSEAT = K(0.60, 0.61, 0.58), POLE = K(0.24, 0.24, 0.23), ROOFC = K(0.36, 0.35, 0.33),
          FRAME = K(0.20, 0.20, 0.19), BOARD = K(0.16, 0.24, 0.40);
double gy(double y) { return GRADE + y; }                   // a height over the ground of 1950
double asin_(double s) { double a = s; for (int k = 0; k < 40; k++) a -= (m_sin(a) - s) / m_cos(a); return a; }
double wo_u(double v) { return WO_C - m_sqrt(WO_R * WO_R - v * v); }
double wf_u(double v) { return WF_U - WF_K * v * v; }
double eo_u(double v) { return EO_C + m_sqrt(EO_R * EO_R - v * v); }
double ef_u(double v) { return EF_U + EF_K * v * v; }
// The west stand's heights (ESTIMATED from the photographs, scaled to HIBS's 82 ft at the centre): the rows of each deck rise
// at an even rake from its front, so where the curving outer wall cuts them short the stand is lower ("skyline curves").
double w_depth(double v) { return wf_u(v) - wo_u(v); }                // front to outer wall: 54 m at the centre line
double w_top(double v) { return 7.0 + w_depth(v) / 3.0; }             // the outer wall's top: the upper deck's last row (25 m)
double w_fas_d(double v) { return 0.41 * w_depth(v); }                // the upper deck's fascia, so far in from the outer wall
double w_fas_y(double v) { return w_top(v) - 0.5 * w_fas_d(v); }      // its top (the upper deck rakes at 1 in 2)
const double W_RAKE = 0.25, W_FRONT = 1.2, W_CONC = 4.5, E_RAKE = 0.307;    // the lower deck's rake from its front wall at 1.2 m; the concourse's depth
// the east stand's outer edge: the arcade's arc, and beyond its ends the end walls slanting in to the front's ends
double e_back(double v) {
    double a = m_abs(v);
    if (a <= EO_V) return eo_u(v);
    const double f = m_clamp((a - EO_V) / (E_END - EO_V), 0, 1);
    return eo_u(EO_V) + (ef_u(E_END) - eo_u(EO_V)) * f;
}
double e_top(double v) { return W_FRONT + E_RAKE * (e_back(v) - ef_u(v)); }   // 14.6 m (48 ft) at the centre line

// ---- decks of stepped rows ----
// Rows rise from a front edge at height y0 at an even rake: a row d metres in from the front stands at y0 + rake d. The deck runs
// along v from va to vb in nseg pieces; dir -1: the rows rise towards -u (the west stand), +1 towards +u; front(v) and back(v)
// the u of its front and of its last row's back; rows `row` deep: concrete treads and risers shadowed by the benches.
template <class F, class B> void deck(MeshBuilder& mb, F front, B back, double y0, double rake, double va, double vb, int nseg, int dir,
                                      double row, Col tread, Col riser) {
    for (int j = 0; j < nseg; j++) {
        const double v0 = va + (vb - va) * j / nseg, v1 = va + (vb - va) * (j + 1) / nseg;
        const double f0 = front(v0), f1 = front(v1), D0 = dir * (back(v0) - f0), D1 = dir * (back(v1) - f1);
        if (D0 <= 0.2 || D1 <= 0.2) continue;
        if (!CLOSE) {
            face(mb, P(f0, v0, gy(y0)), P(f1, v1, gy(y0)), P(f1 + dir * D1, v1, gy(y0 + rake * D1)), P(f0 + dir * D0, v0, gy(y0 + rake * D0)), tread, UP + E * (-dir * rake));
            continue;
        }
        const double Dm = m_min(D0, D1); int n = (int)(Dm / row); if (n < 1) n = 1;
        for (int k = 0; k < n; k++) {
            const double da = k * row, e0 = k == n - 1 ? D0 : (k + 1) * row, e1 = k == n - 1 ? D1 : (k + 1) * row;
            const double ya = gy(y0 + rake * da), yk = gy(y0 + rake * m_min((k + 1) * row, Dm));
            const double a0 = f0 + dir * da, a1 = f1 + dir * da, b0 = f0 + dir * e0, b1 = f1 + dir * e1;
            face(mb, P(a0, v0, ya), P(a1, v1, ya), P(a1, v1, yk), P(a0, v0, yk), riser, E * (-dir));
            face(mb, P(a0, v0, yk), P(a1, v1, yk), P(b1, v1, yk), P(b0, v0, yk), (k & 1) ? tread : scale(tread, 0.96), UP);
        }
    }
}
// the same round a centre (cu, cv): rows from radius r0 out to r1 (rising outward), from angle a0 to a1 (radians, from +u towards +v)
void deck_round(MeshBuilder& mb, double cu, double cv, double r0, double r1, double a0, double a1, int nseg, double y0, double rake, double row, Col tread, Col riser) {
    auto Q = [&](double r, double a, double y) { return P(cu + r * m_cos(a), cv + r * m_sin(a), gy(y)); };
    for (int j = 0; j < nseg; j++) {
        const double t0 = a0 + (a1 - a0) * j / nseg, t1 = a0 + (a1 - a0) * (j + 1) / nseg; const V3 in = H(-m_cos((t0 + t1) / 2), -m_sin((t0 + t1) / 2));
        if (!CLOSE) { face(mb, Q(r0, t0, y0), Q(r0, t1, y0), Q(r1, t1, y0 + rake * (r1 - r0)), Q(r1, t0, y0 + rake * (r1 - r0)), tread, UP + in * rake); continue; }
        const int n = (int)((r1 - r0) / row);
        for (int k = 0; k < n; k++) {
            const double ra = r0 + k * row, rb = k == n - 1 ? r1 : ra + row, ya = y0 + rake * (ra - r0), yk = y0 + rake * (rb - r0);
            face(mb, Q(ra, t0, ya), Q(ra, t1, ya), Q(ra, t1, yk), Q(ra, t0, yk), riser, in);
            face(mb, Q(ra, t0, yk), Q(ra, t1, yk), Q(rb, t1, yk), Q(rb, t0, yk), (k & 1) ? tread : scale(tread, 0.96), UP);
        }
    }
}
// a vomitory: the dark mouth of a passage up into a deck, w along the rows and l down the rake, at its centre (u, v) on the slope
void vomitory(MeshBuilder& mb, double u, double v, double y, double w, double l, int dir, double rake, double row) {
    if (!CLOSE) return;
    const double h = rake * row + 0.03, du = l / 2, dv = w / 2;
    face(mb, P(u - du, v - dv, gy(y + h - dir * rake * du)), P(u + du, v - dv, gy(y + h + dir * rake * du)), P(u + du, v + dv, gy(y + h + dir * rake * du)),
         P(u - du, v + dv, gy(y + h - dir * rake * du)), VOIDC, UP);
    // its side walls, a little proud of the rows
    for (int s = -1; s <= 1; s += 2)
        face(mb, P(u - du, v + s * dv, gy(y + h - dir * rake * du)), P(u + du, v + s * dv, gy(y + h + dir * rake * du)), P(u + du, v + s * dv, gy(y + h + dir * rake * du + 0.45)),
             P(u - du, v + s * dv, gy(y + h - dir * rake * du + 0.45)), CONC_D, S * (double)s);
}

// ---- the outer arcades ----
// One bay of an arcade wall: w its plane (its foot on the ground of today's map at y = 0 of the frame), L long; a round-headed
// opening `span` wide springing at ys; the stringcourse at yst; above it the wall to ytop0 at its start and ytop1 at its end,
// with a square opening in the middle (sq wide; none if 0); the concourse behind, `deep` in, its ceiling at ystc.
void arcade_bay(MeshBuilder& mb, const Wall& w, double span, double ys, double yst, double ytop0, double ytop1, double sq, double deep) {
    const double L = w.len, sc = L / 2, r = span / 2, T = 0.9;
    const double yt = m_min(ytop0, ytop1);
    if (!CLOSE) {
        rect(mb, w, 0, L, FY, gy(yt), 0, CONC);
        face(mb, w.W(0, gy(yt), 0), w.W(L, gy(yt), 0), w.W(L, gy(ytop1), 0), w.W(0, gy(ytop0), 0), CONC, w.n);
        rect(mb, w, sc - r, sc + r, gy(0), gy(ys + r * 0.6), 0.05, VOIDC);
        return;
    }
    // the arcade: the wall cut by the opening up to its springing, the spandrels round its head, the head's soffit
    const Hole hl{sc - r, sc + r, gy(0), gy(ys)};
    holed(mb, w, 0, L, FY, gy(yst), &hl, 1, CONC);
    double hs[13], hy[13]; const int seg = 12;
    for (int i = 0; i <= seg; i++) { double a = PI * (1 - (double)i / seg); hs[i] = sc + r * m_cos(a); hy[i] = gy(ys) + r * m_sin(a); }
    // (the band between the springing and the stringcourse was drawn whole by holed(); the head is cut back into it as a dark
    // lining: the soffit and, through the head, the concourse's dark)
    for (int i = 0; i < seg; i++) {
        const double am = PI * (1 - (i + 0.5) / seg);
        face(mb, w.W(hs[i], hy[i], 0.01), w.W(hs[i + 1], hy[i + 1], 0.01), w.W(hs[i + 1], hy[i + 1], -T), w.W(hs[i], hy[i], -T), scale(CONC, 0.62 + 0.12 * m_sin(am)),
             w.t * -m_cos(am) + UP * -m_sin(am));
        tri(mb, w.W(sc, gy(ys), 0.012), w.W(hs[i], hy[i], 0.012), w.W(hs[i + 1], hy[i + 1], 0.012), VOIDC, w.n);
    }
    face(mb, w.W(sc - r, gy(0), 0), w.W(sc - r, gy(ys), 0), w.W(sc - r, gy(ys), -T), w.W(sc - r, gy(0), -T), scale(CONC, 0.74), w.t);
    face(mb, w.W(sc + r, gy(0), 0), w.W(sc + r, gy(ys), 0), w.W(sc + r, gy(ys), -T), w.W(sc + r, gy(0), -T), scale(CONC, 0.74), w.t * -1.0);
    // the concourse behind: its floor, its inner wall and its ceiling, all in shadow
    face(mb, w.W(sc - r, gy(0.02), -T), w.W(sc + r, gy(0.02), -T), w.W(sc + r + 0.6, gy(0.02), -deep), w.W(sc - r - 0.6, gy(0.02), -deep), INSIDE, UP);
    face(mb, w.W(sc - r - 0.6, gy(0), -deep), w.W(sc + r + 0.6, gy(0), -deep), w.W(sc + r + 0.6, gy(ys + r), -deep), w.W(sc - r - 0.6, gy(ys + r), -deep), VOIDC, w.n);
    face(mb, w.W(sc - r, gy(ys), -T), w.W(sc + r, gy(ys), -T), w.W(sc + r + 0.6, gy(ys + r), -deep), w.W(sc - r - 0.6, gy(ys + r), -deep), VOIDC, UP * -1.0);
    face(mb, w.W(sc - r, gy(0), -T), w.W(sc - r, gy(ys), -T), w.W(sc - r - 0.6, gy(ys + r), -deep), w.W(sc - r - 0.6, gy(0), -deep), scale(INSIDE, 0.7), w.t);
    face(mb, w.W(sc + r, gy(0), -T), w.W(sc + r, gy(ys), -T), w.W(sc + r + 0.6, gy(ys + r), -deep), w.W(sc + r + 0.6, gy(0), -deep), scale(INSIDE, 0.7), w.t * -1.0);
    // the stringcourse and, above, the upper wall to its sloping top with its opening; the coping
    block(mb, w, -0.02, L + 0.02, gy(yst), gy(yst + 0.45), 0, 0.28, scale(CONC, 1.03));
    if (sq > 0) {
        const double yc = (yst + 0.45 + yt) / 2; const Hole q{sc - sq / 2, sc + sq / 2, gy(yc - sq / 2), gy(yc + sq / 2)};
        holed(mb, w, 0, L, gy(yst + 0.45), gy(yt), &q, 1, CONC);
        window(mb, w, q, 0.6, 1, 1, VOIDC, CONC, FRAME, 0);
    } else rect(mb, w, 0, L, gy(yst + 0.45), gy(yt), 0, CONC);
    if (m_abs(ytop1 - ytop0) > 0.01) {
        if (ytop1 > ytop0) tri(mb, w.W(0, gy(yt), 0), w.W(L, gy(yt), 0), w.W(L, gy(ytop1), 0), CONC, w.n);
        else tri(mb, w.W(0, gy(yt), 0), w.W(L, gy(yt), 0), w.W(0, gy(ytop0), 0), CONC, w.n);
    }
    face(mb, w.W(-0.02, gy(ytop0), 0.12), w.W(L + 0.02, gy(ytop1), 0.12), w.W(L + 0.02, gy(ytop1 + 0.35), 0.12), w.W(-0.02, gy(ytop0 + 0.35), 0.12), scale(CONC, 1.02), w.n);
    face(mb, w.W(-0.02, gy(ytop0 + 0.35), 0.12), w.W(L + 0.02, gy(ytop1 + 0.35), 0.12), w.W(L + 0.02, gy(ytop1 + 0.35), -0.5), w.W(-0.02, gy(ytop0 + 0.35), -0.5), scale(CONC, 1.06), UP);
    face(mb, w.W(-0.02, gy(ytop0 + 0.35), -0.5), w.W(L + 0.02, gy(ytop1 + 0.35), -0.5), w.W(L + 0.02, gy(ytop1 - 1.0), -0.5), w.W(-0.02, gy(ytop0 - 1.0), -0.5), CONC_D, w.n * -1.0);
}
// ---- the ramp towers ----
// A tower on its plan: A its outer corner at the arcade's end, t along its 73 ft side (away from the stand), n square to it
// (towards the field); eight storeys, the stringcourse over the third continuing the arcade's. Its long faces in four bays,
// the end bays standing out and up to stepped parapets with a shield each, the middle two bays a storey lower, an arcade of
// six small round arches on a dentilled cornice above them; on the outer face a two-storey arched opening over the third
// storey; regular windows on every face, the eighth storey's on the short faces round-headed.
const double TF[9] = {0, 4.4, 8.5, 12.6, 15.9, 19.2, 22.5, 25.8, 29.0};      // the storeys' floors (ESTIMATED)
// the tower at the arcade's north (e -1) or south (+1) end: its outer corner on the wall's last point, along the wall's tangent
// there (away from the stand), and square to it towards the field
void tower_frame(int e, P2& A, P2& t, P2& n) {
    const double vt = e * WO_V, root = m_sqrt(WO_R * WO_R - vt * vt), l = m_sqrt(WO_V * WO_V / (root * root) + 1);
    A = P2{wo_u(vt), vt}; t = P2{WO_V / root / l, e / l};
    n = P2{-t.v, t.u}; if (n.u < 0) { n.u = -n.u; n.v = -n.v; }
}
void tower(MeshBuilder& mb, P2 A, P2 t, P2 n, int which) {
    auto Q = [&](double a, double b) { return P2{A.u + t.u * a + n.u * b, A.v + t.v * a + n.v * b}; };
    const double EB = T_L / 4, PR = 0.45, TOPC = 25.8, TOPE = 28.4, TOPA = 27.6, PAR = T_H;
    // the four walls: outer long (b = 0), inner long (b = T_W), near end (a = 0), far end (a = T_L), each seen from outside
    P2 c0 = Q(0, 0), c1 = Q(T_L, 0), c2 = Q(T_L, T_W), c3 = Q(0, T_W);
    const Wall wo = wall_out(c0.u, c0.v, c1.u, c1.v, -n.u, -n.v), wi = wall_out(c3.u, c3.v, c2.u, c2.v, n.u, n.v);
    const Wall we = wall_out(c1.u, c1.v, c2.u, c2.v, t.u, t.v), ws = wall_out(c0.u, c0.v, c3.u, c3.v, -t.u, -t.v);
    SEED = 900 + which;
    if (!CLOSE) {
        const Wall* ww[4] = {&wo, &wi, &we, &ws};
        for (int k = 0; k < 4; k++) rect(mb, *ww[k], 0, ww[k]->len, FY, gy(TOPC), 0, CONC);
        for (int k = 0; k < 2; k++) { rect(mb, *ww[k], 0, EB, gy(TOPC), gy(TOPE), 0, CONC); rect(mb, *ww[k], T_L - EB, T_L, gy(TOPC), gy(TOPE), 0, CONC); }
        rect(mb, we, 0, T_W, gy(TOPC), gy(TOPE), 0, CONC); rect(mb, ws, 0, T_W, gy(TOPC), gy(TOPE), 0, CONC);
        P2 m0 = Q(0, 0), m1 = Q(T_L, 0), m2 = Q(T_L, T_W), m3 = Q(0, T_W);
        flat(mb, m0.u, m0.v, m1.u, m1.v, m2.u, m2.v, m3.u, m3.v, gy(TOPC), ROOFC);
        return;
    }
    // the long faces: windows in every bay and storey, the middle bays lower, the big arch on the outer face
    for (int side = 0; side < 2; side++) {
        const Wall& w = side == 0 ? wo : wi;
        // (the outer face runs from c0 to c1 as it is drawn, the inner from c3 to c2: s along t in both)
        Hole h[64]; int nh = 0;
        for (int b = 1; b < 3; b++) for (int k = 0; k < 7; k++) {
            if (side == 1 && k < 3) continue;                                  // (the inner face's lower storeys stand against the seats)
            const double sc = (b + 0.5) * EB;
            if (side == 0 && (b == 1 || b == 2) && (k == 3 || k == 4)) continue;   // the big arch
            h[nh++] = Hole{sc - 0.55, sc + 0.55, gy(TF[k] + (k == 0 ? 1.4 : 0.9)), gy(TF[k] + (k == 0 ? 3.4 : 2.6))};
        }
        if (side == 0) h[nh++] = Hole{T_L / 2 - 1.8, T_L / 2 + 1.8, gy(TF[3] + 0.5), gy(TF[5] - 1.6)};
        holed(mb, w, EB, T_L - EB, FY, gy(TOPC), h, nh, CONC);
        // the end bays stand out PR, up to the top of the eighth storey
        Hole he[32]; int ne = 0;
        for (int e = 0; e < 2; e++) for (int k = 0; k < 8; k++) {
            if (side == 1 && k < 3) continue;
            const double sc = e == 0 ? EB / 2 : T_L - EB / 2;
            he[ne++] = Hole{sc - 0.55, sc + 0.55, gy(TF[k] + (k == 0 ? 1.4 : 0.9)), gy(TF[k] + (k == 0 ? 3.4 : k == 7 ? 2.4 : 2.6))};
        }
        for (int e = 0; e < 2; e++) {
            const double s0 = e == 0 ? 0 : T_L - EB, s1 = e == 0 ? EB : T_L;
            Hole hh[8]; int nn = 0; for (int q = 0; q < ne; q++) if (he[q].s0 >= s0 && he[q].s1 <= s1) hh[nn++] = he[q];
            holed(mb, w, s0, s1, FY, gy(TOPE), hh, nn, CONC, PR);
            face(mb, w.W(s0, FY, 0), w.W(s0, FY, PR), w.W(s0, gy(TOPE), PR), w.W(s0, gy(TOPE), 0), scale(CONC, 0.86), w.t * -1.0);
            face(mb, w.W(s1, FY, 0), w.W(s1, FY, PR), w.W(s1, gy(TOPE), PR), w.W(s1, gy(TOPE), 0), scale(CONC, 0.86), w.t);
            for (int q = 0; q < nn; q++) window(mb, w, hh[q], 0.25, 2, 2, glass(q + e * 9 + side * 31, which, 0.04), CONC, FRAME, 0.04, PR);
            // the stepped parapet over the end bay, a shield on its face
            block(mb, w, s0, s1, gy(TOPE), gy(TOPE + 0.25), PR - 0.1, PR + 0.12, scale(CONC, 1.03));
            block(mb, w, s0 + 0.9, s1 - 0.9, gy(TOPE + 0.25), gy(PAR - 0.1), PR - 0.25, PR, CONC);
            block(mb, w, s0 + 1.9, s1 - 1.9, gy(PAR - 0.1), gy(PAR + 0.25), PR - 0.25, PR, CONC);
            {   // the shield: a flat plate with a pointed foot, a cross band
                const double sc = (s0 + s1) / 2, y0 = gy(TOPE + 0.3), y1 = gy(PAR + 0.12), hw = 0.5;
                face(mb, w.W(sc - hw, y1, PR + 0.08), w.W(sc + hw, y1, PR + 0.08), w.W(sc + hw, y0 + 0.45, PR + 0.08), w.W(sc - hw, y0 + 0.45, PR + 0.08), scale(CONC, 1.06), w.n);
                tri(mb, w.W(sc - hw, y0 + 0.45, PR + 0.08), w.W(sc + hw, y0 + 0.45, PR + 0.08), w.W(sc, y0, PR + 0.08), scale(CONC, 1.06), w.n);
                rect(mb, w, sc - hw, sc + hw, (y0 + y1) / 2 + 0.05, (y0 + y1) / 2 + 0.2, PR + 0.1, scale(CONC, 0.9));
            }
        }
        for (int q = 0; q < nh; q++) {
            if (h[q].s1 - h[q].s0 > 2) continue;
            window(mb, w, h[q], 0.25, 2, 2, glass(q + side * 57, which, 0.04), CONC, FRAME, 0.04);
        }
        if (side == 0) {   // the two-storey arched opening: a round head in the wall above its rectangle, dark behind
            const double sc = T_L / 2, r = 1.8, ys = gy(TF[5] - 1.6);
            window(mb, w, Hole{sc - r, sc + r, gy(TF[3] + 0.5), ys}, 0.5, 3, 4, glass(5, which, 0.0), CONC, FRAME, 0.06);
            double hs[11], hy[11];
            for (int i = 0; i <= 10; i++) { double a = PI * (1 - i / 10.0); hs[i] = sc + r * m_cos(a); hy[i] = ys + r * m_sin(a); }
            for (int i = 0; i < 10; i++) {
                tri(mb, w.W(sc, ys, 0.015), w.W(hs[i], hy[i], 0.015), w.W(hs[i + 1], hy[i + 1], 0.015), glass(6, which, 0.0), w.n);
                const double am = PI * (1 - (i + 0.5) / 10);       // a band of moulding round the head
                face(mb, w.W(sc + (r + 0.35) * m_cos(PI * (1 - i / 10.0)), ys + (r + 0.35) * m_sin(PI * (1 - i / 10.0)), 0.12), w.W(sc + (r + 0.35) * m_cos(PI * (1 - (i + 1) / 10.0)), ys + (r + 0.35) * m_sin(PI * (1 - (i + 1) / 10.0)), 0.12),
                     w.W(hs[i + 1], hy[i + 1], 0.12), w.W(hs[i], hy[i], 0.12), scale(CONC, 1.04 + 0.02 * m_sin(am)), w.n);
            }
            // (the wall face round the head is whole: holed() cut only to the springing)
        }
        // the stringcourse over the third storey, and the dentilled cornice and the arcade of six arches over the middle bays
        block(mb, w, -0.05, T_L + 0.05, gy(TF[3]), gy(TF[3] + 0.45), 0, PR + 0.28, scale(CONC, 1.03));
        block(mb, w, EB, T_L - EB, gy(TOPC - 0.35), gy(TOPC), 0, 0.35, scale(CONC, 1.04));
        for (int d = 0; d < 22; d++) { const double x = EB + (T_L - 2 * EB) * (d + 0.5) / 22; block(mb, w, x - 0.11, x + 0.11, gy(TOPC - 0.62), gy(TOPC - 0.35), 0, 0.22, CONC, true); }
        {
            const double a0 = EB, a1 = T_L - EB, aw = (a1 - a0) / 6, r = aw * 0.32, ys = gy(TOPA - 0.9);
            Hole ah[6]; for (int k = 0; k < 6; k++) ah[k] = Hole{a0 + aw * (k + 0.5) - r, a0 + aw * (k + 0.5) + r, gy(TOPC + 0.25), ys};
            holed(mb, w, a0, a1, gy(TOPC), gy(TOPA), ah, 6, CONC);
            for (int k = 0; k < 6; k++) {
                const double sc = a0 + aw * (k + 0.5);
                window(mb, w, ah[k], 0.5, 1, 1, VOIDC, CONC, FRAME, 0);
                double hs[9], hy[9]; for (int i = 0; i <= 8; i++) { double a = PI * (1 - i / 8.0); hs[i] = sc + r * m_cos(a); hy[i] = ys + r * m_sin(a); }
                for (int i = 0; i < 8; i++) tri(mb, w.W(sc, ys, 0.012), w.W(hs[i], hy[i], 0.012), w.W(hs[i + 1], hy[i + 1], 0.012), VOIDC, w.n);
            }
            block(mb, w, a0, a1, gy(TOPA), gy(TOPA + 0.3), -0.1, 0.25, scale(CONC, 1.03));
        }
    }
    // the short faces: two bays of windows, the eighth storey's round-headed
    for (int side = 0; side < 2; side++) {
        const Wall& w = side == 0 ? ws : we;
        Hole h[20]; int nh = 0;
        for (int b = 0; b < 2; b++) for (int k = 0; k < 8; k++) {
            const double sc = (b + 0.5) * T_W / 2 + (b == 0 ? 0.6 : -0.6);
            if (side == 0 && k < 3) continue;                                  // (the near end stands against the arcade's last bay)
            h[nh++] = Hole{sc - 0.55, sc + 0.55, gy(TF[k] + (k == 0 ? 1.4 : 0.9)), gy(TF[k] + (k == 7 ? 2.2 : 2.6))};
        }
        holed(mb, w, -PR, T_W + PR, FY, gy(TOPE), h, nh, CONC);
        for (int q = 0; q < nh; q++) window(mb, w, h[q], 0.25, 2, 2, glass(q + side * 77 + 300, which, 0.04), CONC, FRAME, 0.04);
        block(mb, w, -PR - 0.28, T_W + PR + 0.28, gy(TF[3]), gy(TF[3] + 0.45), 0, 0.28, scale(CONC, 1.03));
        block(mb, w, -PR - 0.12, T_W + PR + 0.12, gy(TOPE), gy(TOPE + 0.25), -0.1, 0.12, scale(CONC, 1.03));
    }
    // the roofs: the end bays' behind their parapets, the middle's lower behind its arcade
    P2 r0 = Q(0, -PR), r1 = Q(EB, -PR), r2 = Q(EB, T_W + PR), r3 = Q(0, T_W + PR);
    flat(mb, r0.u, r0.v, r1.u, r1.v, r2.u, r2.v, r3.u, r3.v, gy(TOPE), ROOFC);
    r0 = Q(T_L - EB, -PR); r1 = Q(T_L, -PR); r2 = Q(T_L, T_W + PR); r3 = Q(T_L - EB, T_W + PR);
    flat(mb, r0.u, r0.v, r1.u, r1.v, r2.u, r2.v, r3.u, r3.v, gy(TOPE), ROOFC);
    r0 = Q(EB, 0); r1 = Q(T_L - EB, 0); r2 = Q(T_L - EB, T_W); r3 = Q(EB, T_W);
    flat(mb, r0.u, r0.v, r1.u, r1.v, r2.u, r2.v, r3.u, r3.v, gy(TOPC), ROOFC);
    // the end bays' inner walls over the middle roof
    for (int e = 0; e < 2; e++) {
        const double a = e == 0 ? EB : T_L - EB; P2 p0 = Q(a, 0), p1 = Q(a, T_W);
        const Wall w = wall_out(p0.u, p0.v, p1.u, p1.v, e == 0 ? t.u : -t.u, e == 0 ? t.v : -t.v);
        rect(mb, w, -PR, T_W + PR, gy(TOPC), gy(TOPE), 0, CONC_D);
    }
    // the flagpoles on the end bays
    for (int e = 0; e < 2; e++) { P2 f = Q(e == 0 ? EB * 0.5 : T_L - EB * 0.5, T_W * 0.5); post(mb, f.u, f.v, 0.14, gy(PAR), gy(PAR + 8.5), POLE); }
}

// ---- the press box (1927, modernised 1947) on the top of the west stand's upper deck at the centre ----
void press_box(MeshBuilder& mb) {
    const int n = 8; const double va = -21, vb = 21, D = 6.2;
    for (int j = 0; j < n; j++) {
        const double v0 = va + (vb - va) * j / n, v1 = va + (vb - va) * (j + 1) / n;
        const double o0 = wo_u(v0) + 0.6, o1 = wo_u(v1) + 0.6, i0 = o0 + D, i1 = o1 + D;
        const double yf = gy(w_top(0) - 2.6), yr = gy(w_top(0) + 3.4);
        const Wall front = wall_out(i0, v0, i1, v1, 1, 0), back = wall_out(o0, v0, o1, v1, -1, 0);
        if (!CLOSE) { rect(mb, front, 0, front.len, yf, yr, 0, K(0.30, 0.32, 0.34)); rect(mb, back, 0, back.len, yf, yr, 0, CONC); flat(mb, o0, v0, i0, v0, i1, v1, o1, v1, yr, ROOFC); continue; }
        // the front all glass between slim mullions, a sill band, a parapet over it
        rect(mb, front, 0, front.len, yf, yf + 1.0, 0, CONC);
        for (int m = 0; m < 4; m++) {
            const double s0 = front.len * m / 4, s1 = front.len * (m + 1) / 4;
            window(mb, front, Hole{s0 + 0.05, s1 - 0.05, yf + 1.0, yr - 1.1}, 0.08, 2, 2, glass(j * 4 + m, 777, 0.0, Col{40, 46, 52, 255}), CONC, FRAME, 0.05);
            rect(mb, front, s0 - 0.04, s0 + 0.06, yf + 1.0, yr - 1.1, 0.02, FRAME);
        }
        rect(mb, front, 0, front.len, yr - 1.1, yr, 0, CONC);
        rect(mb, back, 0, back.len, yf - 1.0, yr, 0, CONC);
        for (int m = 0; m < 2; m++) { const double s0 = back.len * (m + 0.3) / 2, s1 = back.len * (m + 0.7) / 2; window(mb, back, Hole{s0, s1, yr - 2.6, yr - 1.4}, 0.15, 2, 1, glass(j * 2 + m, 778, 0.0), CONC, FRAME, 0.04); }
        flat(mb, o0, v0, i0, v0, i1, v1, o1, v1, yr, ROOFC);
        face(mb, P(o0, v0, yf), P(i0, v0, yf), P(i1, v1, yf), P(o1, v1, yf), SOFFIT, UP * -1.0);
        if (j == 0 || j == n - 1) {        // the ends, glazed
            const double v = j == 0 ? v0 : v1, o = j == 0 ? o0 : o1, i = j == 0 ? i0 : i1;
            const Wall we = wall_out(o, v, i, v, 0, j == 0 ? -1 : 1);
            rect(mb, we, 0, we.len, yf, yf + 1.0, 0, CONC); rect(mb, we, 0, we.len, yr - 1.1, yr, 0, CONC);
            window(mb, we, Hole{0.1, we.len - 0.1, yf + 1.0, yr - 1.1}, 0.08, 3, 2, glass(90 + j, 779, 0.0, Col{40, 46, 52, 255}), CONC, FRAME, 0.05);
        }
        // a rail round the roof
        face(mb, P(i0, v0, yr), P(i1, v1, yr), P(i1, v1, yr + 1.0), P(i0, v0, yr + 1.0), FRAME, E);
    }
}

// ---- the 1949 steel stands: rows of steel deck on inclined girders and posts, open beneath ----
// a straight one, its rows along v from va to vb rising towards +u from its front at fu to its back at bu
void steel_stand(MeshBuilder& mb, double va, double vb, double fu, double bu, double y0, double rake, int nseg) {
    deck(mb, [&](double) { return fu; }, [&](double) { return bu; }, y0, rake, va, vb, nseg, 1, 0.85, STEELSEAT, STEEL);
    const double ytop = y0 + rake * (bu - fu);
    face(mb, P(fu, va, FY), P(fu, vb, FY), P(fu, vb, gy(y0)), P(fu, va, gy(y0)), STEEL, E * -1.0);            // the front's plate
    if (!CLOSE) {
        face(mb, P(bu, va, FY), P(bu, vb, FY), P(bu, vb, gy(ytop)), P(bu, va, gy(ytop)), STEEL, E);
        return;
    }
    const int nl = (int)((vb - va) / 5.5) + 1;
    for (int l = 0; l <= nl; l++) {
        const double v = va + (vb - va) * l / nl;
        // the inclined girder under the rows, and its posts
        face(mb, P(fu, v, gy(y0) - 0.6), P(bu, v, gy(ytop) - 0.6), P(bu, v, gy(ytop) - 0.05), P(fu, v, gy(y0) - 0.05), STEEL, S);
        face(mb, P(fu, v, gy(y0) - 0.6), P(bu, v, gy(ytop) - 0.6), P(bu, v, gy(ytop) - 0.05), P(fu, v, gy(y0) - 0.05), scale(STEEL, 0.8), S * -1.0);
        for (double u = fu + 4.0; u < bu + 0.1; u += 6.0) post(mb, u, v, 0.28, FY, gy(y0 + rake * (u - fu)) - 0.6, STEEL);
        post(mb, bu - 0.15, v, 0.3, FY, gy(ytop + 1.1), STEEL);
    }
    // the rail along the back, the back's bracing as a light grid
    face(mb, P(bu, va, gy(ytop + 1.0)), P(bu, vb, gy(ytop + 1.0)), P(bu, vb, gy(ytop + 1.12)), P(bu, va, gy(ytop + 1.12)), STEEL, E);
    face(mb, P(bu, va, gy(ytop - 0.8)), P(bu, vb, gy(ytop - 0.8)), P(bu, vb, gy(ytop - 0.05)), P(bu, va, gy(ytop - 0.05)), STEEL, E);
    // the ends, open framing
    for (int e = 0; e < 2; e++) {
        const double v = e == 0 ? va : vb;
        face(mb, P(fu, v, gy(y0)), P(bu, v, gy(ytop)), P(bu, v, gy(ytop + 1.1)), P(fu, v, gy(y0 + 1.1)), STEEL, S * (e == 0 ? -1.0 : 1.0));
    }
}
// the horseshoe round the south end: rows round the track's end from radius r0 to r1, angles a0 to a1
void steel_round(MeshBuilder& mb, double r0, double r1, double a0, double a1, double y0, double rake) {
    const int nseg = 20;
    deck_round(mb, 0, TR_C, r0, r1, a0, a1, nseg, y0, rake, 0.85, STEELSEAT, STEEL);
    const double ytop = y0 + rake * (r1 - r0);
    auto Q = [&](double r, double a, double y) { return P(r * m_cos(a), TR_C + r * m_sin(a), y); };
    for (int j = 0; j < nseg; j++) {
        const double t0 = a0 + (a1 - a0) * j / nseg, t1 = a0 + (a1 - a0) * (j + 1) / nseg; const V3 out = H(m_cos((t0 + t1) / 2), m_sin((t0 + t1) / 2));
        face(mb, Q(r0, t0, FY), Q(r0, t1, FY), Q(r0, t1, gy(y0)), Q(r0, t0, gy(y0)), STEEL, out * -1.0);
        if (!CLOSE) { face(mb, Q(r1, t0, FY), Q(r1, t1, FY), Q(r1, t1, gy(ytop)), Q(r1, t0, gy(ytop)), STEEL, out); continue; }
        face(mb, Q(r1, t0, gy(ytop + 1.0)), Q(r1, t1, gy(ytop + 1.0)), Q(r1, t1, gy(ytop + 1.12)), Q(r1, t0, gy(ytop + 1.12)), STEEL, out);
        face(mb, Q(r1, t0, gy(ytop - 0.8)), Q(r1, t1, gy(ytop - 0.8)), Q(r1, t1, gy(ytop - 0.05)), Q(r1, t0, gy(ytop - 0.05)), STEEL, out);
    }
    if (!CLOSE) return;
    for (int l = 0; l <= 14; l++) {
        const double a = a0 + (a1 - a0) * l / 14; const V3 side = H(-m_sin(a), m_cos(a));
        face(mb, Q(r0, a, gy(y0) - 0.6), Q(r1, a, gy(ytop) - 0.6), Q(r1, a, gy(ytop) - 0.05), Q(r0, a, gy(y0) - 0.05), STEEL, side);
        face(mb, Q(r0, a, gy(y0) - 0.6), Q(r1, a, gy(ytop) - 0.6), Q(r1, a, gy(ytop) - 0.05), Q(r0, a, gy(y0) - 0.05), scale(STEEL, 0.8), side * -1.0);
        for (double r = r0 + 4.0; r < r1 + 0.1; r += 6.0) post(mb, r * m_cos(a), TR_C + r * m_sin(a), 0.28, FY, gy(y0 + rake * (r - r0)) - 0.6, STEEL);
        post(mb, (r1 - 0.15) * m_cos(a), TR_C + (r1 - 0.15) * m_sin(a), 0.3, FY, gy(ytop + 1.1), STEEL);
    }
    for (int e = 0; e < 2; e++) {
        const double a = e == 0 ? a0 : a1; const V3 side = H(-m_sin(a), m_cos(a)) * (e == 0 ? -1.0 : 1.0);
        face(mb, Q(r0, a, gy(y0)), Q(r1, a, gy(ytop)), Q(r1, a, gy(ytop + 1.1)), Q(r0, a, gy(y0 + 1.1)), STEEL, side);
    }
}

// ---- the field ----
// the track's outer edge at angle a round the field's middle, as an oval: straight sides at |u| = ra, half-round ends
P2 oval(double ra, double a) {
    // a point on the oval of half width ra (the straights' half length TR_C) seen at angle a from the middle
    const double c = m_cos(a), s = m_sin(a);
    // the straight: |u| = ra while |v| <= TR_C
    if (m_abs(c) > 1e-6) { const double v = s * ra / m_abs(c); if (m_abs(v) <= TR_C) return P2{c > 0 ? ra : -ra, v}; }
    // the end's half circle round (0, +-TR_C): solve |p - e| = ra along the ray
    const double ev = s > 0 ? TR_C : -TR_C, b = -2 * s * ev, cc = ev * ev - ra * ra, t = (-b + m_sqrt(b * b - 4 * cc)) / 2;
    return P2{c * t, s * t};
}
// (the field lies FL over the stands' ground: the ground round the stadium rises a little to the north)
const double FL = 0.15;
void field(MeshBuilder& mb) {
    const int N = 72;
    // the ground of 1950 over the lowered field of today's map: a level sheet of grass with its edges skirted down
    {
        const double u0 = -42.0, u1 = 43.0, v0 = -101, v1 = 72;
        flat(mb, u0, v0, u1, v0, u1, v1, u0, v1, gy(FL + 0.02), APRON);
        const double eu[4] = {u0, u1, u1, u0}, ev[4] = {v0, v0, v1, v1};
        for (int k = 0; k < 4; k++) {
            const int q = (k + 1) % 4; const double mu = (eu[k] + eu[q]) / 2, mv = (ev[k] + ev[q]) / 2;
            face(mb, P(eu[k], ev[k], FY), P(eu[q], ev[q], FY), P(eu[q], ev[q], gy(FL + 0.02)), P(eu[k], ev[k], gy(FL + 0.02)), APRON, H(mu, mv));
        }
    }
    // the cinder oval and the straightaway, the turf inside
    for (int k = 0; k < N; k++) {
        const double a0 = 2 * PI * k / N, a1 = 2 * PI * (k + 1) / N;
        P2 o0 = oval(TR_A, a0), o1 = oval(TR_A, a1), i0 = oval(TR_A - TR_W, a0), i1 = oval(TR_A - TR_W, a1);
        flat(mb, i0.u, i0.v, i1.u, i1.v, o1.u, o1.v, o0.u, o0.v, gy(FL + 0.05), CINDER);
        tri(mb, P(0, 0, gy(FL + 0.06)), P(i0.u, i0.v, gy(FL + 0.06)), P(i1.u, i1.v, gy(FL + 0.06)), TURF, UP);
    }
    flat(mb, -TR_A, -100, -TR_A + TR_W, -100, -TR_A + TR_W, -TR_C, -TR_A, -TR_C, gy(FL + 0.045), CINDER);
    if (!CLOSE) return;
    // the gridiron: sidelines, goal lines, end lines, a line every five yards, the end zones' turf a shade darker
    const double hw = 24.38, gl = 45.72, el = 54.86, lw = 0.11;
    for (int e = -1; e <= 1; e += 2) flat(mb, -hw, e * gl, hw, e * gl, hw, e * el, -hw, e * el, gy(FL + 0.065), TURF2);
    for (int s = -1; s <= 1; s += 2) flat(mb, s * hw - lw, -el, s * hw + lw, -el, s * hw + lw, el, s * hw - lw, el, gy(FL + 0.07), CHALK);
    for (int e = -1; e <= 1; e += 2) flat(mb, -hw, e * el - lw, hw, e * el - lw, hw, e * el + lw, -hw, e * el + lw, gy(FL + 0.07), CHALK);
    for (int k = -10; k <= 10; k++) { const double v = k * 4.572; flat(mb, -hw, v - lw * 0.8, hw, v - lw * 0.8, hw, v + lw * 0.8, -hw, v + lw * 0.8, gy(FL + 0.07), CHALK); }
    // the goal posts on the end lines (as from 1927): two uprights 23 ft 4 in apart over a crossbar 10 ft up
    for (int e = -1; e <= 1; e += 2) {
        const double v = e * (el + 0.3);
        post(mb, 0, v, 0.2, gy(FL), gy(FL + 3.05), CHALK);
        face(mb, P(-3.56, v - 0.08, gy(FL + 3.0)), P(3.56, v - 0.08, gy(FL + 3.0)), P(3.56, v - 0.08, gy(FL + 3.15)), P(-3.56, v - 0.08, gy(FL + 3.15)), CHALK, S * -1.0 * e);
        face(mb, P(-3.56, v - 0.08, gy(FL + 3.15)), P(3.56, v - 0.08, gy(FL + 3.15)), P(3.56, v + 0.08, gy(FL + 3.15)), P(-3.56, v + 0.08, gy(FL + 3.15)), CHALK, UP);
        for (int s = -1; s <= 1; s += 2) post(mb, s * 3.56, v, 0.14, gy(FL + 3.0), gy(FL + 9.0), CHALK);
    }
    // the low wall along the foot of each stand, between the track and the front rows
}

void dyche(MeshBuilder& mb) {
    field(mb);
    // ---- the west grandstand ----
    {
        // the outer arcade: 17 bays from the north tower to the south one
        const double a_max = asin_(WO_V / WO_R);
        const int NB = 17;
        for (int b = 0; b < NB; b++) {
            const double a0 = -a_max + 2 * a_max * b / NB, a1 = -a_max + 2 * a_max * (b + 1) / NB;
            const double u0 = WO_C - WO_R * m_cos(a0), v0 = WO_R * m_sin(a0), u1 = WO_C - WO_R * m_cos(a1), v1 = WO_R * m_sin(a1);
            const Wall w = wall_out(u0, v0, u1, v1, -1, 0);
            arcade_bay(mb, w, w.len * 0.64, 7.6, W_STRING, w_top(v0), w_top(v1), 2.1, W_CONC);
            if (CLOSE) post(mb, u0 + 0.2, v0, 0.14, gy(w_top(v0) + 0.35), gy(w_top(v0) + 9.0), POLE);     // a flagpole over each pier
        }
        // the lower deck from the track to the concourse, and the upper deck from its fascia to the outer wall's top
        auto front = [&](double v) { return wf_u(v); };
        auto lowback = [&](double v) { return wo_u(v) + W_CONC; };
        deck(mb, front, lowback, W_FRONT, W_RAKE, -W_END, W_END, 40, -1, 1.0, TREAD, RISER);
        auto ufront = [&](double v) { return wo_u(v) + w_fas_d(v); };
        auto uback = [&](double v) { return wo_u(v) + 0.1; };
        // (the upper deck's rows rise at 1 in 2 from its fascia: its front height varies along the stand, so it is laid row by row)
        {
            const int nseg = 40;
            for (int j = 0; j < nseg; j++) {
                const double v0 = -W_END + 2 * W_END * j / nseg, v1 = -W_END + 2 * W_END * (j + 1) / nseg;
                const double f0 = ufront(v0), f1 = ufront(v1), b0 = uback(v0), b1 = uback(v1), y0 = w_fas_y(v0), y1 = w_fas_y(v1);
                const double D0 = f0 - b0, D1 = f1 - b1;
                if (!CLOSE) { face(mb, P(f0, v0, gy(y0)), P(f1, v1, gy(y1)), P(b1, v1, gy(y1 + 0.5 * D1)), P(b0, v0, gy(y0 + 0.5 * D0)), TREAD, UP + E); }
                else {
                    const int n = (int)(m_min(D0, D1) / 0.9);
                    for (int k = 0; k < n; k++) {
                        const double ga = (double)k / n, gb = (double)(k + 1) / n;
                        const double ua0 = f0 - D0 * ga, ua1 = f1 - D1 * ga, ub0 = f0 - D0 * gb, ub1 = f1 - D1 * gb;
                        const double ya0 = y0 + 0.5 * D0 * ga, ya1 = y1 + 0.5 * D1 * ga, yb0 = y0 + 0.5 * D0 * gb, yb1 = y1 + 0.5 * D1 * gb;
                        face(mb, P(ua0, v0, gy(ya0)), P(ua1, v1, gy(ya1)), P(ua1, v1, gy(yb1)), P(ua0, v0, gy(yb0)), RISER, E);
                        face(mb, P(ua0, v0, gy(yb0)), P(ua1, v1, gy(yb1)), P(ub1, v1, gy(yb1)), P(ub0, v0, gy(yb0)), (k & 1) ? TREAD : scale(TREAD, 0.96), UP);
                    }
                }
                // the fascia, its face to the field, and the soffit under the deck back to the outer concourse
                face(mb, P(f0 + 0.15, v0, gy(y0 - 1.25)), P(f1 + 0.15, v1, gy(y1 - 1.25)), P(f1 + 0.15, v1, gy(y1 + 0.15)), P(f0 + 0.15, v0, gy(y0 + 0.15)), CONC, E);
                face(mb, P(f0 + 0.15, v0, gy(y0 + 0.15)), P(f1 + 0.15, v1, gy(y1 + 0.15)), P(f1, v1, gy(y1 + 0.15)), P(f0, v0, gy(y0 + 0.15)), CONC, UP);
                face(mb, P(f0 + 0.15, v0, gy(y0 - 1.25)), P(f1 + 0.15, v1, gy(y1 - 1.25)), P(b1 + W_CONC, v1, gy(y1 - 1.25 + 0.5 * (D1 - W_CONC))), P(b0 + W_CONC, v0, gy(y0 - 1.25 + 0.5 * (D0 - W_CONC))), SOFFIT, UP * -1.0 + E * 0.3);
            }
        }
        // the lower deck's vomitories: two rows, one to each bay
        for (int b = 0; b < 17; b++) {
            const double v = -W_END + 2 * W_END * (b + 0.5) / 17; if (m_abs(v) > W_END - 3) continue;
            for (int r = 0; r < 2; r++) { const double d = r == 0 ? 11.5 : 22.5; vomitory(mb, wf_u(v) - d, v, W_FRONT + W_RAKE * d, 2.6, 3.0, -1, W_RAKE, 1.0); }
        }
        // the front wall at the track
        for (int j = 0; j < 20; j++) {
            const double v0 = -W_END + 2 * W_END * j / 20, v1 = -W_END + 2 * W_END * (j + 1) / 20;
            face(mb, P(wf_u(v0), v0, FY), P(wf_u(v1), v1, FY), P(wf_u(v1), v1, gy(W_FRONT + 0.25)), P(wf_u(v0), v0, gy(W_FRONT + 0.25)), CONC_D, E);
        }
        // the end walls, following the decks up to the outer wall
        for (int e = -1; e <= 1; e += 2) {
            const double v = e * W_END, D = w_depth(v), df = D - w_fas_d(v), uf = wf_u(v);
            const Wall w = wall_out(uf, v, wo_u(v), v, 0, e);
            const double y0 = W_FRONT + 1.0, y1 = W_FRONT + W_RAKE * df + 1.0, y2 = w_fas_y(v) + 0.9, y3 = w_top(v) + 0.9;
            face(mb, w.W(0, FY, 0), w.W(df, FY, 0), w.W(df, gy(y1), 0), w.W(0, gy(y0), 0), CONC, w.n);
            face(mb, w.W(df, FY, 0), w.W(D, FY, 0), w.W(D, gy(y3), 0), w.W(df, gy(y2), 0), CONC, w.n);
            face(mb, w.W(0, gy(y0), 0), w.W(df, gy(y1), 0), w.W(df, gy(y1), -0.35), w.W(0, gy(y0), -0.35), scale(CONC, 1.05), UP);
            face(mb, w.W(df, gy(y2), 0), w.W(D, gy(y3), 0), w.W(D, gy(y3), -0.35), w.W(df, gy(y2), -0.35), scale(CONC, 1.05), UP);
            face(mb, w.W(0, gy(W_FRONT), -0.35), w.W(df, gy(W_FRONT + W_RAKE * df), -0.35), w.W(df, gy(y1), -0.35), w.W(0, gy(y0), -0.35), CONC_D, w.n * -1.0);
            face(mb, w.W(df, gy(w_fas_y(v)), -0.35), w.W(D, gy(w_top(v)), -0.35), w.W(D, gy(y3), -0.35), w.W(df, gy(y2), -0.35), CONC_D, w.n * -1.0);
            // the corner behind it to the tower, roofed at the wall's height
            P2 A, t, n; tower_frame(e, A, t, n);
            flat(mb, wo_u(v), v, A.u, A.v, A.u + n.u * T_W, A.v + n.v * T_W, A.u + n.u * T_W, v, gy(w_top(v) + 0.2), ROOFC);
        }
        press_box(mb);
        // the ramp towers at the ends of the arcade, along its last tangent
        for (int e = -1; e <= 1; e += 2) { P2 A, t, n; tower_frame(e, A, t, n); tower(mb, A, t, n, e > 0 ? 1 : 0); }
    }
    // ---- the east grandstand ----
    {
        const double a_max = asin_(EO_V / EO_R);
        const int NB = 13;
        for (int b = 0; b < NB; b++) {
            const double a0 = -a_max + 2 * a_max * b / NB, a1 = -a_max + 2 * a_max * (b + 1) / NB;
            const double u0 = EO_C + EO_R * m_cos(a0), v0 = EO_R * m_sin(a0), u1 = EO_C + EO_R * m_cos(a1), v1 = EO_R * m_sin(a1);
            const Wall w = wall_out(u0, v0, u1, v1, 1, 0);
            arcade_bay(mb, w, w.len * 0.66, 5.9, E_STRING, e_top(v0) + 0.6, e_top(v1) + 0.6, 0, W_CONC);
        }
        deck(mb, [&](double v) { return ef_u(v); }, [&](double v) { return e_back(v); }, W_FRONT, E_RAKE, -E_END, E_END, 40, 1, 1.0, TREAD, RISER);
        for (int b = 0; b < 13; b++) {
            const double v = -EO_V + 2 * EO_V * (b + 0.5) / 13;
            for (int r = 0; r < 3; r++) { const double d = 9.0 + r * 11.0; if (ef_u(v) + d > e_back(v) - 3) continue; vomitory(mb, ef_u(v) + d, v, W_FRONT + E_RAKE * d, 2.4, 3.0, 1, E_RAKE, 1.0); }
        }
        for (int j = 0; j < 20; j++) {
            const double v0 = -E_END + 2 * E_END * j / 20, v1 = -E_END + 2 * E_END * (j + 1) / 20;
            face(mb, P(ef_u(v0), v0, FY), P(ef_u(v1), v1, FY), P(ef_u(v1), v1, gy(W_FRONT + 0.25)), P(ef_u(v0), v0, gy(W_FRONT + 0.25)), CONC_D, E * -1.0);
        }
        // the end walls slanting from the arcade's ends to the front's
        for (int e = -1; e <= 1; e += 2) {
            const double va = e * EO_V, vb = e * E_END, ua = eo_u(va), ub = ef_u(vb);
            const Wall w = wall_out(ua, va, ub, vb, 0.5, e);
            const double ya = e_top(va) + 0.6, yb = W_FRONT + 0.6;
            face(mb, w.W(0, FY, 0), w.W(w.len, FY, 0), w.W(w.len, gy(yb), 0), w.W(0, gy(ya), 0), CONC, w.n);
            face(mb, w.W(0, gy(ya), 0), w.W(w.len, gy(yb), 0), w.W(w.len, gy(yb), -0.4), w.W(0, gy(ya), -0.4), scale(CONC, 1.05), UP);
        }
    }
    // ---- the steel stands of 1949 ----
    steel_round(mb, 41.0, 64.0, 50 * PI / 180, 125 * PI / 180, 1.2, 0.42);
    steel_stand(mb, 66.5, 88.0, 45.0, 73.0, 1.2, 0.35, 10);
    steel_stand(mb, -101.0, -66.5, 44.5, 72.5, 1.2, 0.35, 14);
    if (CLOSE) {   // the board on the back of the horseshoe, to Central Street (ASSUMED there in 1950: a photograph of about 1953)
        const double ytop = 1.2 + 0.42 * 23.0, v = TR_C + 64.3;
        const Wall w = wall_out(-15, v, 15, v, 0, 1);
        rect(mb, w, 0, 30, gy(ytop + 1.2), gy(ytop + 4.4), 0, BOARD);
        rect(mb, w, 0, 30, gy(ytop + 1.2), gy(ytop + 4.4), -0.06, BOARD);
        letters(mb, w, 15, gy(ytop + 2.8), "DYCHE STADIUM", 1.3, 0.19, 1.6, CHALK, 0.04);      // (the university's name stood over it: still in use, not lettered. docs/DATA.md, "Names and emblems still in use taken off")
        for (int k = 0; k < 4; k++) post(mb, -14 + k * 9.33, v - 0.2, 0.2, gy(ytop), gy(ytop + 4.4), STEEL);
    }
}
}   // namespace

// ============================================================================================================================
// The Baha'i House of Worship, Wilmette
// ============================================================================================================================
namespace {
// Louis Bourgeois's temple: nine-sided, every surface cast in John J. Earley's white concrete (Portland cement with white and
// clear quartz) in lace-like ornament. From the ground up: the platform and its eighteen steps round the whole building; the
// main storey, its nine faces each a great round arch filled with tracery over doors and windows, a 45 ft pylon before each
// corner with a flaring cap; the gallery storey set back, a great traceried window in each face under a scalloped cornice,
// its own nine pylons with swelling feet; the clerestory drum with its ring of small round-headed windows; the dome, nine
// ribs meeting at the top over lacework. Plans from OpenStreetMap (the main storey's outline, way 369160462; the dome's, way
// 1285270362; the steps to the nine doors); heights from Shaw, Metz & Dolio's section of 1945 scaled by the interior's 138 ft
// (floor to the dome's ceiling, cited) and the photographs of 1943-1953 (bahai.media). In June 1950 the exterior was done
// (January 1943), the interior unfinished (scaffolding, December 1950) and the gardens not yet made (1951-53): lawn round it.
// After dark the crown of the dome and the clerestory's windows lit (a photograph of the winter of 1949-50).
const double TB = 0.5;                                     // the foot of the steps over the ground at the centre (the ground falls to the west)
const double FLR = TB + 3.6;                               // the main floor: eighteen steps of 0.2 m
const double M_AP = 19.8, M_TOP = FLR + 10.4;              // the main storey: its faces' apothem; its cornice
const double G_AP = 16.5, G_TOP = FLR + 25.4;              // the gallery storey
const double D_R = 15.1, D_TOP = FLR + 31.0;               // the clerestory drum: radius; its top, the dome's springing
const double ST_IN = 23.8, ST_OUT = 31.5;                  // the steps: from the platform's edge out to their foot
const double PH = -5.0 * PI / 180;                         // the face of the first door from the frame's east (the doors face -5 + 40k degrees)
const Col WH = K(0.90, 0.89, 0.86), WH2 = K(0.82, 0.81, 0.78), LACE = K(0.62, 0.62, 0.60), TGLASS = K(0.16, 0.18, 0.21),
          STEP = K(0.86, 0.85, 0.82), DOORC = K(0.30, 0.26, 0.20);
V3 R(double r, double a, double y) { return P(r * m_cos(a), r * m_sin(a), y); }
double face_ang(int k) { return PH + 2 * PI * k / 9; }     // the middle of face k (a door); the corners at +- 20 degrees
// the face k of a nine-sided storey of apothem ap, seen from outside: s from its left corner to its right
Wall nine_face(int k, double ap) {
    const double a = face_ang(k), h = PI / 9, rc = ap / m_cos(h);
    const double a0 = a - h, a1 = a + h;
    return wall_out(rc * m_cos(a0), rc * m_sin(a0), rc * m_cos(a1), rc * m_sin(a1), m_cos(a), m_sin(a));
}
// lacework: a grid of small dark openings over a rectangle of a wall, d out of it
void lace(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, double cell, Col c) {
    if (!CLOSE) return;
    const int nc = (int)((s1 - s0) / cell), nr = (int)((y1 - y0) / cell); if (nc < 1 || nr < 1) return;
    const double cw = (s1 - s0) / nc, ch = (y1 - y0) / nr;
    for (int i = 0; i < nc; i++) for (int j = 0; j < nr; j++) {
        const double sc = s0 + cw * (i + 0.5), yc = y0 + ch * (j + 0.5), a = cw * 0.28, b = ch * 0.36;
        face(mb, w.W(sc, yc - b, d), w.W(sc + a, yc, d), w.W(sc, yc + b, d), w.W(sc - a, yc, d), c, w.n);
    }
}
// a traceried window: dark glass in a frame, mullions and transoms, `in` behind the face
void tracery(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double in, int nc, int nr, Col g) {
    window(mb, w, Hole{s0, s1, y0, y1}, in, nc, nr, g, WH, WH2, 0.09);
}
// a round head over a traceried opening: the glass as a fan and radial bars, the arch's band round it standing proud
void round_head(MeshBuilder& mb, const Wall& w, double sc, double r, double ys, double in, Col g, double band, int spokes) {
    const int n = 14;
    for (int i = 0; i < n; i++) {
        const double a0 = PI * (1 - (double)i / n), a1 = PI * (1 - (double)(i + 1) / n), am = (a0 + a1) / 2;
        tri(mb, w.W(sc, ys, -in), w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), -in), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), -in), g, w.n);
        if (CLOSE) face(mb, w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), 0), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), 0), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), -in),
                        w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), -in), scale(WH, 0.72), w.t * -m_cos(am) + UP * -m_sin(am));
        face(mb, w.W(sc + r * m_cos(a0), ys + r * m_sin(a0), 0.1), w.W(sc + r * m_cos(a1), ys + r * m_sin(a1), 0.1), w.W(sc + (r + band) * m_cos(a1), ys + (r + band) * m_sin(a1), 0.1),
             w.W(sc + (r + band) * m_cos(a0), ys + (r + band) * m_sin(a0), 0.1), (i & 1) ? WH : scale(WH, 0.94), w.n);
    }
    if (!CLOSE) return;
    for (int k = 1; k < spokes; k++) {
        const double a = PI * (1 - (double)k / spokes);
        face(mb, w.W(sc + 0.05 * m_sin(a), ys - 0.05 * m_cos(a), -in + 0.03), w.W(sc - 0.05 * m_sin(a), ys + 0.05 * m_cos(a), -in + 0.03),
             w.W(sc + r * m_cos(a) - 0.05 * m_sin(a), ys + r * m_sin(a) + 0.05 * m_cos(a), -in + 0.03), w.W(sc + r * m_cos(a) + 0.05 * m_sin(a), ys + r * m_sin(a) - 0.05 * m_cos(a), -in + 0.03), WH2, w.n);
    }
    // the spandrels' lace either side of the head
    lace(mb, w, sc - r - band, sc - r * 0.55, ys + r * 0.45, ys + r + band, 0.11, 0.5, LACE);
    lace(mb, w, sc + r * 0.55, sc + r + band, ys + r * 0.45, ys + r + band, 0.11, 0.5, LACE);
}
// a pylon: a lathed shaft about (u, v) through the radii and heights given, its faces banded with lace
void pylon(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, double phase) {
    const int seg = CLOSE ? 8 : 4;
    lathe(mb, u, v, rr, yy, np, seg, WH, phase);
    if (!CLOSE) return;
    // bands of lace up the shaft: dark diamonds on each of its faces
    for (int j = 0; j + 1 < np; j++) {
        if (yy[j + 1] - yy[j] < 2.0) continue;
        for (int k = 0; k < seg; k++) {
            const double a0 = phase + 2 * PI * k / seg, a1 = phase + 2 * PI * (k + 1) / seg, am = (a0 + a1) / 2;
            const int nb = (int)((yy[j + 1] - yy[j]) / 0.9);
            for (int b = 0; b < nb; b++) {
                const double f0 = (b + 0.2) / nb, f1 = (b + 0.8) / nb, ya = yy[j] + (yy[j + 1] - yy[j]) * f0, yb = yy[j] + (yy[j + 1] - yy[j]) * f1;
                const double ra = rr[j] + (rr[j + 1] - rr[j]) * f0 + 0.02, rb = rr[j] + (rr[j + 1] - rr[j]) * f1 + 0.02, rm = (ra + rb) / 2, w2 = 0.32 * rm * (a1 - a0);
                const V3 cm = P(u + rm * m_cos(am), v + rm * m_sin(am), (ya + yb) / 2), tt = H(-m_sin(am), m_cos(am)), up = P(u + rb * m_cos(am), v + rb * m_sin(am), yb) - P(u + ra * m_cos(am), v + ra * m_sin(am), ya);
                face(mb, cm - up * 0.5, cm + tt * w2, cm + up * 0.5, cm - tt * w2, LACE, H(m_cos(am), m_sin(am)));
            }
        }
    }
}
void bahai(MeshBuilder& mb) {
    // ---- the platform and its eighteen steps, round the whole building ----
    {
        const int N = CLOSE ? 72 : 27, NS = CLOSE ? 18 : 1;
        for (int k = 0; k < N; k++) {
            const double a0 = 2 * PI * k / N, a1 = 2 * PI * (k + 1) / N; const V3 out = H(m_cos((a0 + a1) / 2), m_sin((a0 + a1) / 2));
            face(mb, R(ST_OUT, a0, FY), R(ST_OUT, a1, FY), R(ST_OUT, a1, TB), R(ST_OUT, a0, TB), WH2, out);       // the foot, down into the ground
            for (int j = 0; j < NS; j++) {
                const double r0 = ST_OUT - (ST_OUT - ST_IN) * j / NS, r1 = ST_OUT - (ST_OUT - ST_IN) * (j + 1) / NS;
                const double y0 = TB + (FLR - TB) * j / NS, y1 = TB + (FLR - TB) * (j + 1) / NS;
                if (NS == 1) { face(mb, R(r0, a0, y0), R(r0, a1, y0), R(r1, a1, y1), R(r1, a0, y1), STEP, UP + out); continue; }
                face(mb, R(r0, a0, y0), R(r0, a1, y0), R(r0, a1, y1), R(r0, a0, y1), scale(STEP, 0.74), out);
                face(mb, R(r0, a0, y1), R(r0, a1, y1), R(r1, a1, y1), R(r1, a0, y1), STEP, UP);
            }
            tri(mb, R(0, 0, FLR), R(ST_IN, a0, FLR), R(ST_IN, a1, FLR), STEP, UP);
        }
    }
    // ---- the main storey: nine faces, each a great round arch of tracery; the cornice ----
    for (int k = 0; k < 9; k++) {
        const Wall w = nine_face(k, M_AP); const double L = w.len, sc = L / 2;
        const double ar = 5.5, ys = FLR + 2.9, in = 1.1;                  // the arch: its radius and springing; the tracery set back in it
        const Hole hl{sc - ar, sc + ar, FLR, ys + ar};
        holed(mb, w, 0, L, FY, M_TOP - 0.4, &hl, 1, WH);
        spandrels(mb, w, sc, ar, ys, ys + ar, WH, 14);
        const Col g = glass(12, k, 0.0, Col{40, 44, 50, 255});
        if (!CLOSE) { round_head(mb, w, sc, ar, ys, 0.05, g, 0.5, 1); rect(mb, w, sc - ar, sc + ar, FLR, ys, 0.04, g); }
        else {
            // the arch filled with tracery set back in it: glass between mullions and transoms, five round-headed openings below
            // (the doors in the middle three), the head's glass in a fan of bars
            window(mb, w, Hole{sc - ar, sc + ar, FLR, ys}, in, 10, 3, g, WH, WH2, 0.08);
            round_head(mb, w, sc, ar, ys, in, g, 0.55, 9);
            const Wall wi = Wall{w.o + w.n * (-in + 0.04), w.t, w.n, L};
            const double ow = 2.0 * ar / 5;
            for (int q = 0; q < 5; q++) {
                const double s0 = sc - ar + ow * q + 0.25, s1 = s0 + ow - 0.5, ry = FLR + 2.7, rr = (s1 - s0) / 2;
                if (q >= 1 && q <= 3) rect(mb, wi, s0, s1, FLR, ry, 0.01, DOORC);
                // the opening's frame: its posts and its round head, white
                rect(mb, wi, s0 - 0.1, s0, FLR, ry, 0.02, WH); rect(mb, wi, s1, s1 + 0.1, FLR, ry, 0.02, WH);
                for (int i = 0; i < 8; i++) {
                    const double a0 = PI * (1 - i / 8.0), a1 = PI * (1 - (i + 1) / 8.0), sm = (s0 + s1) / 2;
                    face(mb, wi.W(sm + rr * m_cos(a0), ry + rr * m_sin(a0), 0.02), wi.W(sm + rr * m_cos(a1), ry + rr * m_sin(a1), 0.02),
                         wi.W(sm + (rr + 0.1) * m_cos(a1), ry + (rr + 0.1) * m_sin(a1), 0.02), wi.W(sm + (rr + 0.1) * m_cos(a0), ry + (rr + 0.1) * m_sin(a0), 0.02), WH, wi.n);
                }
            }
            rect(mb, wi, sc - ar, sc + ar, FLR + 4.1, FLR + 4.35, 0.03, WH);              // the transom over the lower register
            // the reveal of the arch down its sides
            face(mb, w.W(sc - ar, FLR, 0), w.W(sc - ar, ys, 0), w.W(sc - ar, ys, -in), w.W(sc - ar, FLR, -in), scale(WH, 0.78), w.t);
            face(mb, w.W(sc + ar, FLR, 0), w.W(sc + ar, ys, 0), w.W(sc + ar, ys, -in), w.W(sc + ar, FLR, -in), scale(WH, 0.78), w.t * -1.0);
            // lace on the wall over the arch, the frieze and the cornice
            lace(mb, w, 0.6, L - 0.6, ys + ar + 0.9, M_TOP - 1.2, 0.05, 0.55, LACE);
        }
        block(mb, w, -0.3, L + 0.3, M_TOP - 0.8, M_TOP, 0, 0.55, WH);
        if (CLOSE) for (int q = 0; q < 14; q++) { const double x = L * (q + 0.5) / 14; block(mb, w, x - 0.18, x + 0.18, M_TOP - 1.25, M_TOP - 0.8, 0, 0.3, WH2, true); }
        // the terrace over the main storey, out to its cornice
        const double a = face_ang(k), h = PI / 9, rc0 = (M_AP + 0.55) / m_cos(h), rc1 = (G_AP - 0.2) / m_cos(h);
        face(mb, R(rc0, a - h, M_TOP), R(rc0, a + h, M_TOP), R(rc1, a + h, M_TOP), R(rc1, a - h, M_TOP), scale(WH, 0.92), UP);
        // a low parapet along the cornice
        if (CLOSE) block(mb, w, -0.2, L + 0.2, M_TOP, M_TOP + 0.7, 0.25, 0.5, WH);
    }
    // ---- the main storey's pylons: 45 ft from the floor, a flaring cap ----
    for (int k = 0; k < 9; k++) {
        const double a = face_ang(k) + PI / 9, rc = 22.4;
        const double rr[8] = {1.55, 1.25, 1.05, 0.95, 1.05, 1.55, 1.55, 1.15}, yy[8] = {FLR, FLR + 2.2, FLR + 6, FLR + 12.6, FLR + 12.9, FLR + 13.4, FLR + 13.75, FLR + 14.0};
        pylon(mb, rc * m_cos(a), rc * m_sin(a), rr, yy, 8, a + PI / 8);
    }
    // ---- the gallery storey ----
    for (int k = 0; k < 9; k++) {
        const Wall w = nine_face(k, G_AP); const double L = w.len, sc = L / 2;
        const double ww = 4.5, ys = FLR + 18.2, wy0 = FLR + 11.6;          // the great window: half width, springing, sill
        const Hole hl{sc - ww, sc + ww, wy0, ys + ww};
        holed(mb, w, 0, L, M_TOP - 0.5, G_TOP - 0.9, &hl, 1, WH);
        spandrels(mb, w, sc, ww, ys, ys + ww, WH, 14);
        tracery(mb, w, sc - ww, sc + ww, wy0, ys, 0.6, 8, 3, glass(20, k, 0.0, Col{40, 44, 50, 255}));
        round_head(mb, w, sc, ww, ys, 0.6, glass(21, k, 0.0, Col{40, 44, 50, 255}), 0.5, 8);
        if (CLOSE) {
            lace(mb, w, 0.5, sc - ww - 0.6, wy0, ys + 1.0, 0.05, 0.55, LACE);
            lace(mb, w, sc + ww + 0.6, L - 0.5, wy0, ys + 1.0, 0.05, 0.55, LACE);
        }
        // the scalloped cornice: a band rising in an arc over the window, its edge in steps
        block(mb, w, -0.2, L + 0.2, G_TOP - 0.9, G_TOP, 0, 0.45, WH);
        if (CLOSE) for (int q = 0; q < 12; q++) { const double x0 = L * q / 12, x1 = L * (q + 1) / 12, f = m_sin(PI * (q + 0.5) / 12); block(mb, w, x0, x1, G_TOP, G_TOP + 0.25 + 0.55 * f, 0, 0.35, WH); }
        const double a = face_ang(k), h = PI / 9, rc0 = (G_AP + 0.45) / m_cos(h);
        face(mb, R(rc0, a - h, G_TOP), R(rc0, a + h, G_TOP), R(D_R, a + h, G_TOP), R(D_R, a - h, G_TOP), scale(WH, 0.92), UP);
    }
    // ---- the gallery's pylons, swelling at their feet ----
    for (int k = 0; k < 9; k++) {
        const double a = face_ang(k) + PI / 9, rc = 18.0;
        const double rr[10] = {2.4, 1.8, 1.35, 1.05, 0.9, 0.85, 0.95, 1.35, 1.35, 1.0}, yy[10] = {M_TOP, M_TOP + 0.7, M_TOP + 1.8, M_TOP + 3.4, M_TOP + 5.5, G_TOP + 1.0, G_TOP + 1.3, G_TOP + 1.8, G_TOP + 2.1, G_TOP + 2.35};
        pylon(mb, rc * m_cos(a), rc * m_sin(a), rr, yy, 10, a + PI / 8);
    }
    // ---- the clerestory drum: a ring of small round-headed windows, lit after dark ----
    {
        const int N = 36;
        for (int k = 0; k < N; k++) {
            const double a0 = PH + PI / 9 + 2 * PI * k / N, a1 = PH + PI / 9 + 2 * PI * (k + 1) / N;
            const Wall w = wall_out(D_R * m_cos(a0), D_R * m_sin(a0), D_R * m_cos(a1), D_R * m_sin(a1), m_cos((a0 + a1) / 2), m_sin((a0 + a1) / 2));
            const double L = w.len, sc = L / 2, hw = 0.55, wy0 = G_TOP + 1.0, ys = G_TOP + 3.3;
            if (k % 4 == 0) { rect(mb, w, 0, L, G_TOP, D_TOP, 0, WH); block(mb, w, sc - 0.5, sc + 0.5, G_TOP, D_TOP, 0, 0.5, WH); continue; }      // (the ribs' feet)
            const Hole hl{sc - hw, sc + hw, wy0, ys};
            holed(mb, w, 0, L, G_TOP, D_TOP, &hl, 1, WH);
            Col g = rgb(0.18, 0.17, 0.14, 0.25 + 0.3 * hash2(k, 91));        // lit from within at dusk (work going on inside, ASSUMED)
            window(mb, w, hl, 0.4, 1, 2, g, WH, WH2, 0.05);
            if (CLOSE) {
                double hs[9], hy[9]; for (int i = 0; i <= 8; i++) { double q = PI * (1 - i / 8.0); hs[i] = sc + hw * m_cos(q); hy[i] = ys + hw * m_sin(q); }
                for (int i = 0; i < 8; i++) tri(mb, w.W(sc, ys, 0.012), w.W(hs[i], hy[i], 0.012), w.W(hs[i + 1], hy[i + 1], 0.012), g, w.n);
            }
        }
        // the cornice at the dome's foot
        for (int k = 0; k < 36; k++) {
            const double a0 = 2 * PI * k / 36, a1 = 2 * PI * (k + 1) / 36; const V3 out = H(m_cos((a0 + a1) / 2), m_sin((a0 + a1) / 2));
            face(mb, R(D_R + 0.4, a0, D_TOP - 0.5), R(D_R + 0.4, a1, D_TOP - 0.5), R(D_R + 0.4, a1, D_TOP), R(D_R + 0.4, a0, D_TOP), WH, out);
            face(mb, R(D_R, a0, D_TOP - 0.5), R(D_R, a1, D_TOP - 0.5), R(D_R + 0.4, a1, D_TOP - 0.5), R(D_R + 0.4, a0, D_TOP - 0.5), scale(WH, 0.7), UP * -1.0);
            face(mb, R(D_R + 0.4, a0, D_TOP), R(D_R + 0.4, a1, D_TOP), R(14.7, a1, D_TOP), R(14.7, a0, D_TOP), WH, UP);
        }
    }
    // ---- the dome: a pointed profile (the section of 1945) of lacework between nine ribs meeting at the top ----
    {
        const int NP = 9;
        const double rr[NP] = {14.7, 14.6, 14.4, 13.5, 12.0, 10.0, 7.0, 3.5, 0.0}, hh[NP] = {0, 1.5, 2.9, 7.6, 10.5, 12.8, 15.8, 18.2, 19.5};
        double yy[NP]; for (int j = 0; j < NP; j++) yy[j] = D_TOP + hh[j];
        auto at = [&](double a, double t, double dr) {      // the dome's surface at angle a and height fraction t (0..NP-1), dr out of it
            int j = (int)t; if (j >= NP - 1) j = NP - 2; const double f = t - j;
            const double r = rr[j] + (rr[j + 1] - rr[j]) * f, y = yy[j] + (yy[j + 1] - yy[j]) * f;
            const double sl = m_sqrt((rr[j + 1] - rr[j]) * (rr[j + 1] - rr[j]) + (yy[j + 1] - yy[j]) * (yy[j + 1] - yy[j]));
            const double nr = (yy[j + 1] - yy[j]) / sl, ny = -(rr[j + 1] - rr[j]) / sl;     // the outward normal in the profile's plane
            return P((r + dr * nr) * m_cos(a), (r + dr * nr) * m_sin(a), y + dr * ny);
        };
        // the shell: smooth, the crown (its top part) lit from within after dark
        const int seg = CLOSE ? 54 : 18;
        int v0 = mb.v.n, i0 = mb.io.n;
        for (int j = 0; j + 1 < NP; j++)
            for (int k = 0; k < seg; k++) {
                const double a0 = 2 * PI * k / seg, a1 = 2 * PI * (k + 1) / seg;
                const Col cc = j >= NP - 3 ? rgb(0.95, 0.94, 0.88, 0.0) : WH;
                const V3 p = at(a0, j, 0), q = at(a1, j, 0), s2 = at(a1, j + 1, 0), t = at(a0, j + 1, 0);
                if (j == NP - 2) tri(mb, p, q, s2, cc, (p + q) * 0.5 - P(0, 0, yy[j]) + UP * 6.0); else face(mb, p, q, s2, t, cc, (p + q) * 0.5 - P(0, 0, yy[j]) + UP * 2.0);
            }
        mb.smooth(v0, i0);
        if (CLOSE) {   // the lacework between the ribs: rows of small dark openings, smaller towards the top
            for (int sct = 0; sct < 9; sct++) {
                const double a0 = PH + PI / 9 + 2 * PI * sct / 9, a1 = a0 + 2 * PI / 9;
                for (int j = 0; j < 22; j++) {
                    const double t0 = 0.25 + (NP - 3.4) * j / 22.0, t1 = 0.25 + (NP - 3.4) * (j + 0.62) / 22.0;
                    const int nc = 9 - j / 4;
                    for (int i = 0; i < nc; i++) {
                        const double b0 = a0 + (a1 - a0) * (0.12 + 0.76 * (i + 0.15) / nc), b1 = a0 + (a1 - a0) * (0.12 + 0.76 * (i + 0.85) / nc), bm = (b0 + b1) / 2;
                        face(mb, at(bm, t0, 0.04), at(b1, (t0 + t1) / 2, 0.04), at(bm, t1, 0.04), at(b0, (t0 + t1) / 2, 0.04), LACE, at(bm, (t0 + t1) / 2, 1) - at(bm, (t0 + t1) / 2, 0));
                    }
                }
            }
        }
        // the nine ribs, standing out of the shell up to where they meet
        for (int sct = 0; sct < 9; sct++) {
            const double a = PH + PI / 9 + 2 * PI * sct / 9, hw = 0.55 / 14.7;
            const int nseg = CLOSE ? 16 : 6;
            for (int j = 0; j < nseg; j++) {
                // (the rib keeps its width in metres as the dome narrows: its half angle grows towards the top)
                const double t0 = (NP - 1.0) * j / nseg, t1 = (NP - 1.0) * (j + 1) / nseg, dr = 0.7;
                auto rad = [&](double t) { int q = (int)t; if (q >= NP - 1) q = NP - 2; return m_max(rr[q] + (rr[q + 1] - rr[q]) * (t - q), 0.9); };
                const double h0 = m_min(hw * 14.7 / rad(t0), 0.07), h1 = m_min(hw * 14.7 / rad(t1), 0.07);
                face(mb, at(a - h0, t0, dr), at(a + h0, t0, dr), at(a + h1, t1, dr), at(a - h1, t1, dr), WH, at(a, (t0 + t1) / 2, 1) - at(a, (t0 + t1) / 2, 0));
                for (int e = -1; e <= 1; e += 2) face(mb, at(a + e * h0, t0, 0), at(a + e * h1, t1, 0), at(a + e * h1, t1, dr), at(a + e * h0, t0, dr), scale(WH, 0.85), H(-m_sin(a), m_cos(a)) * (double)e);
            }
        }
        // the finial where the ribs meet
        post(mb, 0, 0, 0.35, yy[NP - 1] - 0.3, yy[NP - 1] + 1.4, WH);
    }
}
}   // namespace

// ============================================================================================================================
// The gate of Calvary Cemetery and the boarded Calvary station house across Chicago Avenue from it
// ============================================================================================================================
namespace {
// The gate (James J. Egan): Joliet or Lemont limestone, Gothic. The carriage arch in the middle, pointed, under a steep gable
// with a sculptured panel, a bellcote over its apex with a little spire and a cross; square buttresses either side rising to
// gabled pinnacles; a lower wing either side with a pointed arch for those on foot under a gabled roof, its small gable to
// the street with a quatrefoil; pinnacled piers at the ends; iron gates in the arches. Photographs of 2018 (raddoc1947.com);
// its place the gate on OpenStreetMap (node 9401023597), opposite Hull Terrace. The frame: u into the cemetery (east), v along
// Chicago Avenue (south), the street front at u = -1.6.
const Col LIME = K(0.80, 0.75, 0.63), LIME2 = K(0.72, 0.67, 0.56), IRONC = K(0.10, 0.11, 0.10), SLATE = K(0.66, 0.62, 0.53);
// a pointed (Gothic) arch's outline: points from the left springing over the apex to the right springing
int pointed(double sc, double hw, double ys, double rise, double* s, double* y) {
    // two arcs of radius R, each centred on the springing line under the other's springing side
    const int n = 12; const double R = (hw * hw + rise * rise) / (2 * hw), cx = sc - hw + R, pa = PI / 2 - asin_((hw - R) / R);
    for (int i = 0; i <= n / 2; i++) {
        const double ph = PI - (PI - pa) * i / (n / 2), ls = cx + R * m_cos(ph), ly = ys + R * m_sin(ph);
        s[i] = ls; y[i] = ly; s[n - i] = 2 * sc - ls; y[n - i] = ly;
    }
    return n + 1;
}
// a pointed opening through a slab (both faces of the wall w, `deep` thick): the wall round it from s0..s1 by y0..y1, the reveals
void pointed_opening(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double sc, double hw, double ys, double rise, double deep, Col wc, Col gate) {
    double ps[13], py[13]; const int n = pointed(sc, hw, ys, rise, ps, py);
    for (int side = 0; side < 2; side++) {
        const double d = side == 0 ? 0 : -deep; const V3 nn = side == 0 ? w.n : w.n * -1.0;
        const double ya = ys + rise;                                     // the apex: the hole is cut to it, the head's spandrels filled
        const Hole hl{sc - hw, sc + hw, y0, ya};
        holed(mb, w, s0, s1, y0, y1, &hl, 1, wc, d);
        for (int i = 0; i < n / 2; i++) tri(mb, w.W(sc - hw, ya, d), w.W(ps[i], py[i], d), w.W(ps[i + 1], py[i + 1], d), wc, nn);
        for (int i = n / 2; i + 1 < n; i++) tri(mb, w.W(sc + hw, ya, d), w.W(ps[i], py[i], d), w.W(ps[i + 1], py[i + 1], d), wc, nn);
    }
    if (!CLOSE) return;
    for (int i = 0; i + 1 < n; i++) face(mb, w.W(ps[i], py[i], 0), w.W(ps[i + 1], py[i + 1], 0), w.W(ps[i + 1], py[i + 1], -deep), w.W(ps[i], py[i], -deep), scale(wc, 0.7), UP * -1.0);
    face(mb, w.W(sc - hw, y0, 0), w.W(sc - hw, ys, 0), w.W(sc - hw, ys, -deep), w.W(sc - hw, y0, -deep), scale(wc, 0.8), w.t);
    face(mb, w.W(sc + hw, y0, 0), w.W(sc + hw, ys, 0), w.W(sc + hw, ys, -deep), w.W(sc + hw, y0, -deep), scale(wc, 0.8), w.t * -1.0);
    // the iron gate in the opening, halfway through: bars and rails
    const double gd = -deep / 2, gh = m_min(ys - y0, 2.4);
    for (double x = sc - hw + 0.12; x < sc + hw - 0.05; x += 0.16) rect(mb, w, x - 0.02, x + 0.02, y0, y0 + gh, gd, gate);
    for (int r = 0; r < 3; r++) { const double y = y0 + 0.15 + (gh - 0.3) * r / 2; rect(mb, w, sc - hw, sc + hw, y - 0.04, y + 0.04, gd, gate); }
}
// a square pinnacle: a shaft w square from y0 to y1, a little gable each way and a pyramidal spirelet to yt
void pinnacle(MeshBuilder& mb, double u, double v, double w, double y0, double y1, double yt, Col c) {
    box(mb, u - w / 2, u + w / 2, v - w / 2, v + w / 2, y0, y1, c, c);
    const double h = w / 2 + 0.06;
    const V3 a = P(u - h, v - h, y1), b = P(u + h, v - h, y1), cc = P(u + h, v + h, y1), d = P(u - h, v + h, y1), apex = P(u, v, yt);
    tri(mb, a, b, apex, scale(c, 0.95), S * -1.0); tri(mb, b, cc, apex, c, E); tri(mb, cc, d, apex, scale(c, 0.9), S); tri(mb, d, a, apex, scale(c, 0.86), E * -1.0);
    if (CLOSE) for (int k = 0; k < 4; k++) {        // the little gables at the spirelet's foot
        const double ang = PI / 2 * k; const V3 o = H(m_cos(ang), m_sin(ang)), side = H(-m_sin(ang), m_cos(ang));
        const V3 base = P(u, v, y1) + o * h;
        tri(mb, base - side * h, base + side * h, base + UP * (w * 0.7), c, o);
    }
}
void calvary_gate(MeshBuilder& mb) {
    const double F = -1.6, Bk = 1.6, D = Bk - F;           // the street front and the back (the cemetery side)
    // the middle: the carriage arch through a block from v = -3.6 to 3.6, its gable over it
    {
        const Wall w = wall_out(F, 3.6, F, -3.6, -1, 0);    // the street front, s from v = 3.6 (south) to -3.6
        const double L = w.len, sc = L / 2, hw = 2.5, ys = 4.3, rise = 3.6, top = 8.6;
        pointed_opening(mb, w, 0, L, FY, top, sc, hw, ys, rise, D, LIME, IRONC);
        // the gable: its two faces, the copings, the sculptured panel in its middle
        for (int side = 0; side < 2; side++) {
            const double d = side == 0 ? 0 : -D; const V3 nn = side == 0 ? w.n : w.n * -1.0;
            tri(mb, w.W(-0.6, top, d), w.W(L + 0.6, top, d), w.W(sc, 12.2, d), LIME, nn);
            if (CLOSE) {
                face(mb, w.W(sc - 0.9, 9.0, d + (side == 0 ? 0.02 : -0.02)), w.W(sc + 0.9, 9.0, d + (side == 0 ? 0.02 : -0.02)), w.W(sc + 0.9, 10.6, d + (side == 0 ? 0.02 : -0.02)), w.W(sc - 0.9, 10.6, d + (side == 0 ? 0.02 : -0.02)), LIME2, nn);
                tri(mb, w.W(sc - 0.9, 10.6, d + (side == 0 ? 0.02 : -0.02)), w.W(sc + 0.9, 10.6, d + (side == 0 ? 0.02 : -0.02)), w.W(sc, 11.4, d + (side == 0 ? 0.02 : -0.02)), LIME2, nn);
            }
        }
        // the gable's roof (its two slopes) between the faces
        face(mb, w.W(-0.7, top - 0.05, 0.15), w.W(sc, 12.3, 0.15), w.W(sc, 12.3, -D - 0.15), w.W(-0.7, top - 0.05, -D - 0.15), SLATE, UP + w.t * -1.0);
        face(mb, w.W(L + 0.7, top - 0.05, 0.15), w.W(sc, 12.3, 0.15), w.W(sc, 12.3, -D - 0.15), w.W(L + 0.7, top - 0.05, -D - 0.15), scale(SLATE, 0.9), UP + w.t);
        // the inscription's band round the arch on the street side: a moulding standing proud
        if (CLOSE) { double ps[13], py[13]; const int n = pointed(sc, hw + 0.45, ys, rise + 0.55, ps, py);
            double qs[13], qy[13]; pointed(sc, hw, ys, rise, qs, qy);
            for (int i = 0; i + 1 < n; i++) face(mb, w.W(qs[i], qy[i], 0.12), w.W(qs[i + 1], qy[i + 1], 0.12), w.W(ps[i + 1], py[i + 1], 0.12), w.W(ps[i], py[i], 0.12), (i & 1) ? LIME : scale(LIME, 0.95), w.n);
            // clustered shafts at the springing
            for (int e = -1; e <= 1; e += 2) block(mb, w, sc + e * hw - 0.25, sc + e * hw + 0.25, 0, ys, 0, 0.22, LIME2);
        }
        // the bellcote over the apex: a square shaft with a pointed opening, a gabled top, a spire and a cross
        const V3 o = w.W(sc, 0, -D / 2); const double cu = dot(o - C, E), cv = dot(o - C, S);
        box(mb, cu - 0.85, cu + 0.85, cv - 0.85, cv + 0.85, 10.8, 14.4, LIME, LIME);
        if (CLOSE) {
            const Wall wb = wall_out(cu - 0.86, cv + 0.6, cu - 0.86, cv - 0.6, -1, 0), wb2 = wall_out(cu + 0.86, cv - 0.6, cu + 0.86, cv + 0.6, 1, 0);
            rect(mb, wb, 0.3, 0.9, 12.0, 13.6, 0.0, VOIDC); rect(mb, wb2, 0.3, 0.9, 12.0, 13.6, 0.0, VOIDC);
        }
        pinnacle(mb, cu, cv, 1.75, 14.4, 14.45, 16.6, LIME);
        post(mb, cu, cv, 0.14, 16.4, 17.6, LIME2);
        box(mb, cu - 0.07, cu + 0.07, cv - 0.45, cv + 0.45, 17.05, 17.25, LIME2, LIME2);
        // the inner (cemetery) face of the arch's block: plain, with its own arch (drawn above with the slab's back)
    }
    // the buttresses either side of the gable, with gabled pinnacles
    for (int e = -1; e <= 1; e += 2) {
        const double v = e * 4.25;
        box(mb, F - 0.35, Bk + 0.35, v - 0.65, v + 0.65, FY, 9.2, LIME, LIME);
        pinnacle(mb, (F + Bk) / 2 - 0.0, v, 1.1, 9.2, 9.9, 12.4, LIME);
        if (CLOSE) { box(mb, F - 0.45, F - 0.35, v - 0.65, v + 0.65, 6.0, 6.25, LIME2, LIME2); box(mb, F - 0.45, F - 0.35, v - 0.65, v + 0.65, 3.0, 3.25, LIME2, LIME2); }
    }
    // the wings, each with a pointed arch for those on foot, a gabled roof and its little gable to the street
    for (int e = -1; e <= 1; e += 2) {
        const double va = e * 4.9, vb = e * 8.7, F2 = F + 0.25, B2 = Bk - 0.25, D2 = B2 - F2;
        const Wall w = e > 0 ? wall_out(F2, vb, F2, va, -1, 0) : wall_out(F2, va, F2, vb, -1, 0);
        const double L = w.len, sc = L / 2, hw = 0.95, ys = 2.6, rise = 1.7, top = 5.8;
        pointed_opening(mb, w, 0, L, FY, top, sc, hw, ys, rise, D2, LIME, IRONC);
        block(mb, w, -0.05, L + 0.05, top, top + 0.3, 0, 0.18, LIME2);
        // its roof: a ridge along u, gabled to the street and to the cemetery
        const double vm = (va + vb) / 2, hv = m_abs(vb - va) / 2;
        face(mb, P(F2 - 0.15, vm - hv, top + 0.3), P(B2 + 0.15, vm - hv, top + 0.3), P(B2 + 0.15, vm, top + 1.9), P(F2 - 0.15, vm, top + 1.9), SLATE, UP + S * -1.0);
        face(mb, P(F2 - 0.15, vm + hv, top + 0.3), P(B2 + 0.15, vm + hv, top + 0.3), P(B2 + 0.15, vm, top + 1.9), P(F2 - 0.15, vm, top + 1.9), scale(SLATE, 0.9), UP + S);
        for (int g = 0; g < 2; g++) {
            const double u = g == 0 ? F2 : B2; const V3 nn = E * (g == 0 ? -1.0 : 1.0);
            tri(mb, P(u, vm - hv, top + 0.3), P(u, vm + hv, top + 0.3), P(u, vm, top + 1.8), LIME, nn);
            if (CLOSE && g == 0) {     // the quatrefoil in the little gable
                for (int k = 0; k < 4; k++) { const double a = PI / 2 * k; const double dv = 0.22 * m_cos(a), dy = 0.22 * m_sin(a); face(mb, P(u - 0.02, vm + dv - 0.16, top + 0.95 + dy - 0.16), P(u - 0.02, vm + dv + 0.16, top + 0.95 + dy - 0.16), P(u - 0.02, vm + dv + 0.16, top + 0.95 + dy + 0.16), P(u - 0.02, vm + dv - 0.16, top + 0.95 + dy + 0.16), VOIDC, nn); }
            }
        }
        // the wing's ends
        const Wall we = wall_out(B2, vb, F2, vb, 0, e);
        rect(mb, we, 0, D2, FY, top, 0, LIME);
        // the pinnacled pier at its outer end
        pinnacle(mb, (F + Bk) / 2, e * 9.25, 1.0, FY, 7.0, 8.9, LIME);
    }
}

// The station house (1909): dark brick with limestone quoins at its corners, a symmetrical front of three bays (a door with a
// transom between two double-hung windows of six lights over one), a stone cornice and parapet, a flat roof; set into the
// embankment's face with only its front and a few feet of its sides standing out. Closed in 1931, its platforms taken away in
// the 1930s, boarded up until it came down in 1995 (chicago-l.org). The frame: u square to the track towards Chicago Avenue
// (east), v along it (south); the front at u = 0.8, the house running back into the fill.
const Col DBRICK = K(0.31, 0.20, 0.17), QUOIN = K(0.70, 0.66, 0.57), PLY = K(0.47, 0.41, 0.33);
void calvary_station(MeshBuilder& mb) {
    const double Fu = 0.8, Bu = -2.0, hv = 5.25, top = 4.4, par = 5.0;
    const Wall w = wall_out(Fu, hv, Fu, -hv, 1, 0);          // the front, s from its south end
    const double L = w.len;
    // the openings: two windows and the door between, boarded
    const Hole h[3] = {{1.3, 2.7, 1.0, 3.1}, {4.25, 6.25, 0.15, 3.35}, {7.8, 9.2, 1.0, 3.1}};
    holed(mb, w, 0, L, FY, top, h, 3, DBRICK);
    for (int k = 0; k < 3; k++) {
        window(mb, w, h[k], 0.12, 1, 1, PLY, DBRICK, PLY, 0);
        if (!CLOSE) continue;
        rect(mb, w, h[k].s0 - 0.12, h[k].s1 + 0.12, h[k].y1, h[k].y1 + 0.28, 0.05, QUOIN);          // a stone lintel
        if (k != 1) rect(mb, w, h[k].s0 - 0.1, h[k].s1 + 0.1, h[k].y0 - 0.16, h[k].y0, 0.07, QUOIN);  // a sill
        // the boards' joints
        for (int j = 1; j < 3; j++) { const double x = h[k].s0 + (h[k].s1 - h[k].s0) * j / 3; rect(mb, w, x - 0.015, x + 0.015, h[k].y0, h[k].y1, -0.11, scale(PLY, 0.7)); }
        if (k == 1) rect(mb, w, h[k].s0, h[k].s1, 2.55, 2.62, -0.11, scale(PLY, 0.7));                 // (the transom's line)
    }
    // the quoins up the corners, the cornice and the parapet
    for (int e = 0; e < 2; e++) {
        const double s0 = e == 0 ? 0 : L - 0.6;
        for (int q = 0; q < 8; q++) { const double y0 = 0.1 + q * 0.53, ww = (q & 1) ? 0.45 : 0.62; rect(mb, w, e == 0 ? s0 : L - ww, e == 0 ? s0 + ww : L, y0, y0 + 0.45, 0.03, QUOIN); }
    }
    block(mb, w, -0.15, L + 0.15, top - 0.35, top, 0, 0.3, QUOIN);
    rect(mb, w, -0.05, L + 0.05, top, par, 0.05, DBRICK);
    block(mb, w, -0.1, L + 0.1, par, par + 0.15, 0, 0.18, QUOIN);
    rect(mb, w, 0.0, L, 3.55, 3.75, 0.04, QUOIN);                                       // the band where the name was
    // the sides standing out of the fill, and the flat roof
    for (int e = -1; e <= 1; e += 2) {
        const Wall ws = wall_out(Fu, e * hv, Bu, e * hv, 0, e);
        rect(mb, ws, 0, ws.len, FY, par, 0, DBRICK);
        for (int q = 0; q < 8; q++) { const double y0 = 0.1 + q * 0.53, ww = (q & 1) ? 0.45 : 0.62; rect(mb, ws, 0, ww, y0, y0 + 0.45, 0.03, QUOIN); }
    }
    flat(mb, Bu, -hv, Fu, -hv, Fu, hv, Bu, hv, par - 0.3, ROOFC);
    face(mb, P(Bu, -hv, par), P(Bu, hv, par), P(Bu, hv, FY), P(Bu, -hv, FY), DBRICK, E * -1.0);
}
}   // namespace

// ============================================================================================================================
// The Hotel Orrington
// ============================================================================================================================
namespace {
// The Hotel Orrington (Victor C. Carlson, 1923; 300 rooms, and in 1924 an addition of eight storeys and 98 rooms), on the west
// side of Orrington Avenue from Church Street to Clark Street, two blocks east of the 'L' at Davis Street: a long range of dark
// red-brown brick on a limestone ground storey of round-headed windows, ten storeys, along the slant of Orrington Avenue; a stone
// cornice and a balustrade with urns at its corners; in the middle of the front a pavilion of five bays standing a little out,
// its top two storeys and an attic over the cornice in light terra cotta, the attic's round-headed windows under a hipped roof
// and a cupola with a flagpole (the hotel's booklet of 1924; the cupola lit at night in its photograph of the Christmas lights).
// The plan is OpenStreetMap's (way 42706486): a wedge, 15 m wide on Church Street and 47 m on Clark Street. The front range runs
// the length of Orrington Avenue; the addition of 1924 [assumed] the wing along Clark Street, eight storeys; between them and the
// alley a block of two storeys (the dining rooms) [assumed], its roof a light court for the rooms behind.
// The frame: u east, v south, centred on the wedge's box.
const Col OBRICK = K(0.37, 0.23, 0.18), OSTONE = K(0.80, 0.76, 0.67), OTERRA = K(0.86, 0.82, 0.72), OSASH = K(0.80, 0.78, 0.72),
          OROOF = K(0.34, 0.33, 0.33), OCANVAS = K(0.30, 0.34, 0.28), OCOPPER = K(0.40, 0.52, 0.45);
const double O_BASE = 5.6, O_FL = 3.05;                                  // the ground storey; the floors over it [estimated]
const double O_ROOF = O_BASE + 9 * O_FL, O_PAR = O_ROOF + 1.1;           // ten storeys: the roof at 33 m, the balustrade's rail
const double O_WING = O_BASE + 7 * O_FL, O_LOW = 8.4;                    // the wing of 1924, eight storeys; the dining rooms
const double O_ATT = O_ROOF + 4.4;                                       // the pavilion's attic
const P2 O_SW = {-24.3, 46.8}, O_SE = {-8.9, 47.0}, O_NE = {24.5, -46.9}, O_NW = {-22.6, -47.3};
const P2 O_IN = {9.1, -47.1};                                            // the front range's back wall meets Clark Street
const P2 O_WS = {-22.85, -33.2}, O_WE = {4.16, -33.2};                   // the wing's south side (to the light court)
int OSEQ = 0;                                                            // numbers the walls for the lit rooms' pattern

// storeys of windows in a wall from s0 to s1: n storeys of fh from the floor y0, a window to each bay of about `bay` metres, ww
// wide, from wy0 to wy1 over its floor; the wall's face d out of its plane; stone sills
void storeys(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int n, double fh, double bay, double ww, double wy0, double wy1, Col c, double share, double d = 0) {
    const int nb = (int)m_clamp(m_floor((s1 - s0) / bay + 0.5), 1.0, 40.0); const double bw = (s1 - s0) / nb;
    const int id = OSEQ++;
    for (int j = 0; j < n; j++) {
        const double f = y0 + j * fh;
        Hole h[40];
        for (int i = 0; i < nb; i++) { const double sc = s0 + (i + 0.5) * bw; h[i] = Hole{sc - ww / 2, sc + ww / 2, f + wy0, f + wy1}; }
        holed(mb, w, s0, s1, f, f + fh, h, nb, c, d);
        for (int i = 0; i < nb; i++) {
            window(mb, w, h[i], 0.16, 1, 2, glass(id * 41 + i, j, share), c, OSASH, 0.05, d);
            if (CLOSE) rect(mb, w, h[i].s0 - 0.07, h[i].s1 + 0.07, h[i].y0 - 0.12, h[i].y0, d + 0.05, OSTONE);
        }
    }
}
// the ground storey's stone face from s0 to s1 with round-headed windows, `pitch` apart (the shops and the lobby, lit after
// dark); the cornice over it
void o_base(MeshBuilder& mb, const Wall& w, double s0, double s1, double pitch, double r = 1.2) {
    const int na = (int)m_clamp(m_floor((s1 - s0) / pitch + 0.5), 1.0, 30.0); const double bw = (s1 - s0) / na;
    const double y0 = 0.5, ys = O_BASE - 1.1 - r;
    Hole h[30];
    for (int i = 0; i < na; i++) { const double sc = s0 + (i + 0.5) * bw; h[i] = Hole{sc - r, sc + r, y0, ys + r}; }
    holed(mb, w, s0, s1, FY, O_BASE, h, na, OSTONE);
    const int id = OSEQ++;
    for (int i = 0; i < na; i++) {
        const double sc = s0 + (i + 0.5) * bw;
        Col g = glass(id * 41 + i, 77, 0.95); g = scale(g, 1.25); g.a = (u8)m_min(g.a, 60.0);
        arch_in(mb, w, sc, r, y0, ys, 0.35, OSTONE, g);
        if (!CLOSE) continue;
        rect(mb, w, sc - 0.22, sc + 0.22, ys + r - 0.15, ys + r + 0.35, 0.06, scale(OSTONE, 1.05));          // the keystone
        rect(mb, w, sc - r, sc + r, ys - 0.06, ys + 0.02, -0.33, OSASH);                                      // the transom bar
        rect(mb, w, sc - 0.03, sc + 0.03, y0, ys, -0.33, OSASH);                                                // the mullion
    }
    block(mb, w, s0 - 0.1, s1 + 0.1, O_BASE - 0.45, O_BASE, 0, 0.35, OSTONE);
}
// the stone cornice under the roof's edge and the balustrade over it, as seen from the street: plinth, the balusters (one
// shadowed band), the rail, and a pedestal every 3 m or so
void o_crown(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, Col c = OSTONE) {
    block(mb, w, s0 - 0.5, s1 + 0.5, y - 0.6, y, 0, 0.55, c);
    if (CLOSE) block(mb, w, s0 - 0.3, s1 + 0.3, y - 1.0, y - 0.6, 0, 0.2, c);
    block(mb, w, s0 - 0.4, s1 + 0.4, y, y + 0.2, 0.0, 0.3, c, false);
    rect(mb, w, s0 - 0.35, s1 + 0.35, y + 0.2, y + 0.95, 0.15, scale(c, 0.66));
    block(mb, w, s0 - 0.4, s1 + 0.4, y + 0.95, y + 1.1, 0.0, 0.32, c);
    if (!CLOSE) return;
    const int n = (int)m_max(1.0, m_floor((s1 - s0) / 3.0));
    for (int k = 0; k <= n; k++) { const double s = s0 + (s1 - s0) * k / n; block(mb, w, s - 0.22, s + 0.22, y + 0.2, y + 0.95, 0.15, 0.32, c, false); }
}
// an urn on a pedestal over a corner of the balustrade
void urn(MeshBuilder& mb, double u, double v, double y) {
    box(mb, u - 0.35, u + 0.35, v - 0.35, v + 0.35, y - 1.1, y + 0.15, OSTONE, OSTONE);
    static const double rr[8] = {0.22, 0.16, 0.30, 0.36, 0.30, 0.14, 0.10, 0.0}, yy[8] = {0, 0.15, 0.35, 0.6, 0.85, 0.95, 1.1, 1.2};
    double y2[8]; for (int i = 0; i < 8; i++) y2[i] = y + 0.15 + yy[i];
    lathe(mb, u, v, rr, y2, 8, CLOSE ? 8 : 4, OSTONE);
}
void orrington(MeshBuilder& mb) {
    // ---- the front range along Orrington Avenue ----
    const Wall wf = wall_out(O_SE.u, O_SE.v, O_NE.u, O_NE.v, 1, 0);                  // the front, s from Church Street
    const double L = wf.len, sm = L / 2, sp0 = sm - 8.2, sp1 = sm + 8.2, DP = 0.5;    // the pavilion: five bays, 0.5 m out
    const double DB = -14.6;                                                         // the back wall (its plane, from the front)
    o_base(mb, wf, 0, L, 6.4);
    storeys(mb, wf, 0, sp0, O_BASE, 9, O_FL, 3.2, 1.1, 0.85, 2.6, OBRICK, 0.55);
    storeys(mb, wf, sp1, L, O_BASE, 9, O_FL, 3.2, 1.1, 0.85, 2.6, OBRICK, 0.55);
    o_crown(mb, wf, 0, sp0, O_ROOF); o_crown(mb, wf, sp1, L, O_ROOF);
    // the pavilion: brick to the seventh floor, then terra cotta; the attic over the cornice; its sides and back over the roof
    storeys(mb, wf, sp0, sp1, O_BASE, 7, O_FL, 3.2, 1.1, 0.85, 2.6, OBRICK, 0.55, DP);
    storeys(mb, wf, sp0, sp1, O_BASE + 7 * O_FL, 2, O_FL, 3.2, 1.1, 0.85, 2.6, OTERRA, 0.55, DP);
    for (int e = 0; e < 2; e++) {
        const double s = e == 0 ? sp0 : sp1; const V3 nn = wf.t * (e == 0 ? -1.0 : 1.0);
        face(mb, wf.W(s, O_BASE, 0), wf.W(s, O_BASE, DP), wf.W(s, O_ROOF, DP), wf.W(s, O_ROOF, 0), scale(OBRICK, 0.85), nn);
        // the attic's sides, across the range's depth over its roof
        face(mb, wf.W(s, O_ROOF, DB), wf.W(s, O_ROOF, DP), wf.W(s, O_ATT, DP), wf.W(s, O_ATT, DB), scale(OTERRA, 0.9), nn);
    }
    block(mb, wf, sp0 - 0.1, sp1 + 0.1, O_ROOF - 0.6, O_ROOF, DP, DP + 0.5, OTERRA);
    {   // the attic's front and back: round-headed windows
        for (int side = 0; side < 2; side++) {
            const double d = side == 0 ? DP : DB;
            const Wall wa = side == 0 ? wf : Wall{wf.W(L, 0, DB), wf.t * -1.0, wf.n * -1.0, L};
            const double a0 = side == 0 ? sp0 : L - sp1, a1 = side == 0 ? sp1 : L - sp0, dd = side == 0 ? d : 0;
            Hole h[5]; const double r = 0.7, ys = O_ROOF + 2.4;
            for (int i = 0; i < 5; i++) { const double sc = a0 + (a1 - a0) * (i + 0.5) / 5; h[i] = Hole{sc - r, sc + r, O_ROOF + 0.9, ys + r}; }
            holed(mb, wa, a0, a1, O_ROOF, O_ATT, h, 5, OTERRA, dd);
            for (int i = 0; i < 5; i++) {
                const double sc = a0 + (a1 - a0) * (i + 0.5) / 5;
                const Wall wd{wa.o + wa.n * dd, wa.t, wa.n, wa.len};
                arch_in(mb, wd, sc, r, O_ROOF + 0.9, ys, 0.25, OTERRA, glass(900 + side * 5 + i, 3, 0.4));
            }
            if (side == 0) block(mb, wa, a0 - 0.4, a1 + 0.4, O_ATT - 0.45, O_ATT, dd, dd + 0.45, OTERRA);
        }
    }
    {   // the hipped roof over the attic and the cupola on its top
        const double ra = sp0 - 0.4, rb = sp1 + 0.4, da = DB - 0.4, db = DP + 0.45, ytop = O_ATT + 3.4;
        const double sc = sm, dc = (DB + DP) / 2;
        const V3 a = wf.W(ra, O_ATT, db), b = wf.W(rb, O_ATT, db), c2 = wf.W(rb, O_ATT, da), d2 = wf.W(ra, O_ATT, da);
        const V3 pa = wf.W(sc - 1.2, ytop, dc + 1.2), pb = wf.W(sc + 1.2, ytop, dc + 1.2), pc = wf.W(sc + 1.2, ytop, dc - 1.2), pd = wf.W(sc - 1.2, ytop, dc - 1.2);
        face(mb, a, b, pb, pa, OROOF, wf.n + UP); face(mb, b, c2, pc, pb, scale(OROOF, 0.92), wf.t + UP);
        face(mb, c2, d2, pd, pc, scale(OROOF, 0.85), wf.n * -1.0 + UP); face(mb, d2, a, pa, pd, scale(OROOF, 0.9), wf.t * -1.0 + UP);
        face(mb, pa, pb, pc, pd, OROOF, UP);
        // the cupola: a square lantern, an arched opening to each side (lit after dark), a cornice, a little dome, the flagpole
        const double cb = ytop - 0.6, ct = ytop + 3.6, hw = 1.75;
        for (int k = 0; k < 4; k++) {
            const double ang = PI / 2 * k; const V3 tt = wf.t * m_cos(ang) + wf.n * m_sin(ang), nn = wf.n * m_cos(ang) - wf.t * m_sin(ang);
            const Wall wc{wf.W(sc, 0, dc) + nn * hw - tt * hw, tt, nn, 2 * hw};
            const Hole hl{hw - 0.65, hw + 0.65, cb + 0.9, ct - 1.3 + 0.65};
            holed(mb, wc, 0, 2 * hw, cb, ct, &hl, 1, OTERRA);
            arch_in(mb, wc, hw, 0.65, cb + 0.9, ct - 1.3, 0.5, OTERRA, rgb(0.13, 0.12, 0.10, 0.0));
            block(mb, wc, -0.2, 2 * hw + 0.2, ct - 0.35, ct, 0, 0.25, OTERRA);
            if (CLOSE) { block(mb, wc, -0.05, 0.3, cb, ct - 0.35, 0, 0.12, OTERRA); block(mb, wc, 2 * hw - 0.3, 2 * hw + 0.05, cb, ct - 0.35, 0, 0.12, OTERRA); }
        }
        const V3 o = wf.W(sc, 0, dc);
        static const double rr[7] = {1.9, 1.85, 1.65, 1.25, 0.7, 0.2, 0.0}, yy[7] = {0, 0.35, 0.8, 1.25, 1.6, 1.8, 1.85};
        double y2[7]; for (int i = 0; i < 7; i++) y2[i] = ct + yy[i];
        const double ou = dot(o - C, E), ov = dot(o - C, S);
        lathe(mb, ou, ov, rr, y2, 7, CLOSE ? 12 : 6, OCOPPER);
        post(mb, ou, ov, 0.12, ct + 1.8, ct + 8.0, K(0.75, 0.75, 0.72));
    }
    // the canopy over the hotel's door in the middle of the front
    if (CLOSE) {
        const V3 a = wf.W(sm - 1.8, 3.6, 0.36), b = wf.W(sm + 1.8, 3.6, 0.36), c2 = wf.W(sm + 1.8, 3.3, 4.2), d2 = wf.W(sm - 1.8, 3.3, 4.2);
        face(mb, a, b, c2, d2, OCANVAS, UP); face(mb, d2, c2, b, a, scale(OCANVAS, 0.6), UP * -1.0);
        face(mb, wf.W(sm - 1.8, 3.0, 4.2), wf.W(sm + 1.8, 3.0, 4.2), wf.W(sm + 1.8, 3.3, 4.2), wf.W(sm - 1.8, 3.3, 4.2), scale(OCANVAS, 1.1), wf.n);
        for (int e = -1; e <= 1; e += 2) {
            const V3 pp = wf.W(sm + e * 1.7, 0, 4.1); const double pu = dot(pp - C, E), pv = dot(pp - C, S);
            post(mb, pu, pv, 0.08, FY, 3.3, K(0.2, 0.2, 0.19));
        }
    }
    // the south end on Church Street and the north end on Clark Street
    const Wall ws = wall_out(O_SW.u, O_SW.v, O_SE.u, O_SE.v, 0, 1);
    o_base(mb, ws, 0, ws.len, 5.1);
    storeys(mb, ws, 0, ws.len, O_BASE, 9, O_FL, 3.1, 1.1, 0.85, 2.6, OBRICK, 0.55);
    o_crown(mb, ws, 0, ws.len, O_ROOF);
    const Wall wn = wall_out(O_IN.u, O_IN.v, O_NE.u, O_NE.v, 0, -1);
    o_base(mb, wn, 0, wn.len, 7.7);
    storeys(mb, wn, 0, wn.len, O_BASE, 9, O_FL, 3.1, 1.1, 0.85, 2.6, OBRICK, 0.55);
    o_crown(mb, wn, 0, wn.len, O_ROOF);
    // the back wall to the light court, over the dining rooms; over the wing at its north end
    const Wall wb = wall_out(O_SW.u, O_SW.v, O_IN.u, O_IN.v, -1, 0);
    const double sw0 = wb.len * (O_WE.v - O_SW.v) / (O_IN.v - O_SW.v);              // where the wing meets it
    rect(mb, wb, 0, sw0, FY, O_BASE + O_FL, 0, OBRICK);
    storeys(mb, wb, 0, sw0, O_BASE + O_FL, 8, O_FL, 3.2, 1.1, 0.85, 2.6, OBRICK, 0.5);
    rect(mb, wb, sw0, wb.len, FY, O_BASE + 8 * O_FL, 0, OBRICK);
    storeys(mb, wb, sw0, wb.len, O_BASE + 8 * O_FL, 1, O_FL, 3.2, 1.1, 0.85, 2.6, OBRICK, 0.5);
    block(mb, wb, -0.2, wb.len + 0.2, O_ROOF - 0.5, O_ROOF + 0.6, 0, 0.3, OSTONE);
    flat(mb, O_SW.u, O_SW.v, O_SE.u, O_SE.v, O_NE.u, O_NE.v, O_IN.u, O_IN.v, O_ROOF - 0.05, OROOF);
    urn(mb, O_SE.u + 0.3, O_SE.v - 0.4, O_PAR); urn(mb, O_SW.u + 0.5, O_SW.v - 0.4, O_PAR);
    urn(mb, O_NE.u - 0.2, O_NE.v + 0.5, O_PAR); urn(mb, O_IN.u + 0.4, O_IN.v + 0.5, O_PAR);
    // ---- the wing on Clark Street (1924) [assumed]: eight storeys ----
    const Wall wcn = wall_out(O_NW.u, O_NW.v, O_IN.u, O_IN.v, 0, -1);
    o_base(mb, wcn, 0, wcn.len, 7.9);
    storeys(mb, wcn, 0, wcn.len, O_BASE, 7, O_FL, 3.2, 1.1, 0.85, 2.6, OBRICK, 0.5);
    o_crown(mb, wcn, 0, wcn.len, O_WING);
    const Wall wcw = wall_out(O_WS.u, O_WS.v, O_NW.u, O_NW.v, -1, 0);               // to the alley
    rect(mb, wcw, 0, wcw.len, FY, O_BASE, 0, OBRICK);
    storeys(mb, wcw, 0, wcw.len, O_BASE, 7, O_FL, 3.4, 1.1, 0.85, 2.6, OBRICK, 0.5);
    block(mb, wcw, -0.2, wcw.len + 0.2, O_WING - 0.5, O_WING + 0.6, 0, 0.3, OSTONE);
    const Wall wcs = wall_out(O_WE.u, O_WE.v, O_WS.u, O_WS.v, 0, 1);                // to the light court
    rect(mb, wcs, 0, wcs.len, O_LOW - 0.2, O_BASE + O_FL, 0, OBRICK);
    storeys(mb, wcs, 0, wcs.len, O_BASE + O_FL, 6, O_FL, 3.3, 1.1, 0.85, 2.6, OBRICK, 0.5);
    block(mb, wcs, -0.2, wcs.len + 0.2, O_WING - 0.5, O_WING + 0.6, 0, 0.3, OSTONE);
    flat(mb, O_NW.u, O_NW.v, O_IN.u, O_IN.v, O_WE.u, O_WE.v, O_WS.u, O_WS.v, O_WING - 0.05, OROOF);
    // ---- the dining rooms: two storeys between the front range and the alley ----
    const Wall wl = wall_out(O_SW.u, O_SW.v, O_WS.u, O_WS.v, -1, 0);
    storeys(mb, wl, 0, wl.len, 0.0, 1, 4.6, 5.0, 2.0, 1.0, 3.8, OBRICK, 0.6);
    storeys(mb, wl, 0, wl.len, 4.6, 1, O_LOW - 4.6, 3.4, 1.2, 0.9, 2.9, OBRICK, 0.5);
    rect(mb, wl, 0, wl.len, FY, 0.0, 0, OBRICK);
    block(mb, wl, -0.1, wl.len + 0.1, O_LOW, O_LOW + 0.6, -0.3, 0.1, OSTONE);
    {
        const V3 a = P(O_SW.u, O_SW.v, O_LOW), b = P(O_WE.u, O_WE.v, O_LOW), c2 = P(O_WS.u, O_WS.v, O_LOW);
        tri(mb, a, b, c2, OROOF, UP);
    }
}
}   // namespace

void evanston_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    switch (m.kind) {
        case MODEL_DYCHE: dyche(mb); break;
        case MODEL_BAHAI: bahai(mb); break;
        case MODEL_CALVARY_GATE: calvary_gate(mb); break;
        case MODEL_CALVARY_STATION: calvary_station(mb); break;
        case MODEL_ORRINGTON: orrington(mb); break;
        default: box(mb, -t.ew / 4, t.ew / 4, -t.ns / 4, t.ns / 4, FY, t.y1, CONC, CONC); break;
    }
}
