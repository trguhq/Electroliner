// The navy's recruit training camps at Great Lakes (built 1942 on ground of the Veterans Administration west of the railroads, in use through the
// 1950s), as they stood in 1950: some 200 buildings of a handful of standard patterns, laid out square to the North Shore Line's track.
//  - The plan is the air photograph of 1946: every building's place, length and width was read off it (data/navy_camps.json), the barracks by
//    averaging 73 of them into one picture and matching that against each. The recruit barracks are the navy's standard B-1, an H of two wings
//    31 m long joined by a bar, two storeys, for 225 men (Building the Navy's Bases in World War II, 1947, chapter 11: timber framing, asbestos
//    board siding).
//  - The heights are the shadows on the photograph of 1961 where the same building stood, against the known heights of the others: a drill
//    hall's section fits an arc of 22.8 m radius on walls of 4.7 m, 11 m high, with raking struts outside at every arch, 4.88 m apart; the boiler
//    houses' stacks 31 m, the slimmer ones at their ends about 20 m.
//  - The look is the station's own photographs of 1951 (a recruit barracks, the gate of Camp Moffett and the hall behind it) and the book's (inside
//    a drill hall): walls of big shingles in mixed shades, two windows a storey in a wing's end and a louvre over them, roofs of a little over
//    6 in 12, the doors in the inner corners under a small gable, a chimney on the bar; the hall by the gate with its porch of paired posts.
// Colours, the smaller buildings' heights and use, the doors and windows of all but the barracks and the hall, and the slim stacks' use are ASSUMED.
// Roofs that meet do so along their true valleys, and windows are cut into the walls near by, so that nothing lies on another. After dark some
// windows are lit (an opaque vertex's alpha is a lamp's threshold, gfx.h).
#include "navy_camps.h"
#include "lettering.h"
#include "skyline.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
struct Bld { MeshBuilder* mb; V3 c, p, q; int detail, seed; bool snow; double low; int room = 0; };      // room: 1 its windows look into one room and light together (a drill hall, a mess hall, a shed)         // c: its middle on the ground; p, q: its two axes on the plan
V3 at(const Bld& b, double p, double q, double y) { return b.c + b.p * p + b.q * q + UP * y; }
Col tint(Col c, double k) { return scale(c, k); }

// a flat convex face looking along `want`
void poly(const Bld& b, const V3* v, int n, Col col, V3 want) {
    V3 nn = {0, 0, 0}; for (int i = 1; i + 1 < n; i++) nn = nn + cross(v[i] - v[0], v[i + 1] - v[0]);
    const bool turn = dot(nn, want) < 0; const double l = length(nn); if (l < 1e-9) return;
    nn = nn * ((turn ? -1 : 1) / l); u32 f = 0;
    for (int i = 0; i < n; i++) { const u32 k = b.mb->vert(v[turn ? n - 1 - i : i], nn, col); if (!i) f = k; }
    for (int i = 1; i + 1 < n; i++) b.mb->tri(f, f + (u32)i, f + (u32)i + 1);
}
void face(const Bld& b, V3 p0, V3 p1, V3 p2, V3 p3, Col col, V3 want) { const V3 v[4] = {p0, p1, p2, p3}; poly(b, v, 4, col, want); }
void box(const Bld& b, double p0, double p1, double q0, double q1, double y0, double y1, Col c, Col top) {
    face(b, at(b, p0, q0, y0), at(b, p1, q0, y0), at(b, p1, q0, y1), at(b, p0, q0, y1), tint(c, 0.96), b.q * -1.0); face(b, at(b, p0, q1, y0), at(b, p1, q1, y0), at(b, p1, q1, y1), at(b, p0, q1, y1), c, b.q);
    face(b, at(b, p0, q0, y0), at(b, p0, q1, y0), at(b, p0, q1, y1), at(b, p0, q0, y1), tint(c, 0.97), b.p * -1.0); face(b, at(b, p1, q0, y0), at(b, p1, q1, y0), at(b, p1, q1, y1), at(b, p1, q0, y1), c, b.p);
    face(b, at(b, p0, q0, y1), at(b, p1, q0, y1), at(b, p1, q1, y1), at(b, p0, q1, y1), top, UP);
}

const Col SHINGLE = {208, 200, 183, 255}, BOARDS = {214, 211, 202, 255}, TRIM = {234, 231, 221, 255}, DARK = {74, 72, 68, 255}, FOOT = {146, 143, 136, 255};      // the barracks' siding, the halls', white paint, dark paint, concrete
const Col ASPHALT = {92, 90, 86, 255}, TAR = {56, 54, 52, 255}, GRAVEL = {158, 155, 146, 255}, STEEL = {66, 62, 60, 255};                                       // roofs: shingled, tarred, gravelled; the stacks
Col roofed(const Bld& b, Col c) { return b.snow ? rgb(0.84, 0.86, 0.90) : c; }
Col glass(const Bld& b, int i) { Col c = rgb(0.135, 0.16, 0.18); if (b.room) c.a = room_lamp(b.seed * 3 + 500000, 0.6); else if (hash2(b.seed * 13 + 7, i) < 0.6) c.a = (u8)(25 + 175 * hash2(b.seed * 5 + 1, i)); return c; }

// ---- walls ----
struct Rows { int n; double sill[2], head[2], w; };                      // a wall's rows of windows: from sill to head, w wide
const Rows TWO = {2, {1.30, 4.05}, {2.95, 5.60}, 0.95}, UPPER = {1, {4.05, 0}, {5.60, 0}, 0.95};
int spread(double a0, double a1, double step, double* x) { const int n = (int)m_clamp(m_floor((a1 - a0) / step + 0.5), 1, 47); for (int i = 0; i < n; i++) x[i] = a0 + (a1 - a0) * (i + 0.5) / n; return n; }
// A wall along p (ax 0) or along q (ax 1), at `across` on the other axis, from a0 to a1 and y0 to y1, looking towards out (1 or -1). Its windows, at the
// places x, are cut into it (far off: set before it, two to a pane). foot: it stands on the ground, on a footing down to the lowest of it.
void wall(const Bld& b, int ax, double across, double a0, double a1, int out, double y0, double y1, Col col, const double* x, int nx, const Rows* r, int seed, bool foot, double vary = 0.075) {
    auto P = [&](double u, double y) { return ax ? at(b, across, u, y) : at(b, u, across, y); };
    const V3 w = (ax ? b.p : b.q) * (double)out;
    auto quad = [&](double u0, double u1, double h0, double h1, Col c) { if (u1 - u0 > 1e-4 && h1 - h0 > 1e-4) face(b, P(u0, h0), P(u1, h0), P(u1, h1), P(u0, h1), c, w); };
    auto shade = [&](int i, int j) { return tint(col, 1 - vary + 2 * vary * hash2(b.seed * 31 + seed * 57 + i * 7, j)); };
    if (!b.detail) {
        quad(a0, a1, foot ? b.low - 0.3 : y0, y1, col); if (!r) return;
        for (int i = 0; i < nx; i += 2) for (int j = 0; j < r->n; j++) {
            const bool two = i + 1 < nx; const double c = two ? (x[i] + x[i + 1]) / 2 : x[i], h = two ? r->w : r->w / 2; const V3 o = w * 0.22;
            face(b, P(c - h, r->sill[j]) + o, P(c + h, r->sill[j]) + o, P(c + h, r->head[j]) + o, P(c - h, r->head[j]) + o, glass(b, seed * 97 + i * 5 + j), w);
        }
        return;
    }
    if (foot) quad(a0, a1, b.low - 0.3, y0, FOOT);
    if (!r || !nx) { const int n = (int)m_max(1, m_floor((a1 - a0) / 2.6 + 0.5)); for (int k = 0; k < n; k++) quad(a0 + (a1 - a0) * k / n, a0 + (a1 - a0) * (k + 1) / n, y0, y1, shade(k, 0)); return; }
    double lv[6]; int nl = 0; lv[nl++] = y0; for (int j = 0; j < r->n; j++) lv[nl++] = r->sill[j], lv[nl++] = r->head[j]; lv[nl++] = y1;
    double u = a0;
    for (int i = 0; i <= nx; i++) {
        const double u1 = i < nx ? x[i] - r->w / 2 : a1;                 // the wall up to the next window, then the window's own strip of it
        if (b.detail > 1) for (int j = 0; j + 1 < nl; j++) quad(u, u1, lv[j], lv[j + 1], shade(i * 2, j)); else quad(u, u1, y0, y1, shade(i * 2, 0));
        if (i == nx) break;
        const double u2 = u1 + r->w;
        for (int j = 0; j + 1 < nl; j++) {
            if (!(j & 1)) { quad(u1, u2, lv[j], lv[j + 1], shade(i * 2 + 1, j)); continue; }
            const Col g = glass(b, seed * 97 + i * 5 + j); if (b.detail < 2) { quad(u1, u2, lv[j], lv[j + 1], g); continue; }
            const double t = 0.075, m = (lv[j] + lv[j + 1]) / 2;         // the frame, and the rail where the sashes meet
            quad(u1, u1 + t, lv[j], lv[j + 1], TRIM); quad(u2 - t, u2, lv[j], lv[j + 1], TRIM); quad(u1 + t, u2 - t, lv[j], lv[j] + t, TRIM); quad(u1 + t, u2 - t, m - 0.03, m + 0.03, TRIM); quad(u1 + t, u2 - t, lv[j + 1] - t, lv[j + 1], TRIM);
            quad(u1 + t, u2 - t, lv[j] + t, m - 0.03, g); Col g2 = tint(g, 1.12); g2.a = g.a; quad(u1 + t, u2 - t, m + 0.03, lv[j + 1] - t, g2);
        }
        u = u2;
    }
}
// a door (or a louvre, or a big window) standing a hand's breadth clear of a wall, in a frame
void door(const Bld& b, int ax, double across, double u, int out, double y0, double w, double h, Col leaf, Col frame) {
    if (!b.detail) return;
    const V3 o = (ax ? b.p : b.q) * (double)out, t = ax ? b.q : b.p, c = (ax ? at(b, across, u, y0) : at(b, u, across, y0)) + o * 0.12; const double e = 0.11;
    auto q = [&](double x0, double x1, double h0, double h1, Col cl) { face(b, c + t * x0 + UP * h0, c + t * x1 + UP * h0, c + t * x1 + UP * h1, c + t * x0 + UP * h1, cl, o); };
    q(-w / 2, -w / 2 + e, 0, h, frame); q(w / 2 - e, w / 2, 0, h, frame); q(-w / 2 + e, w / 2 - e, h - e, h, frame); q(-w / 2 + e, w / 2 - e, 0, h - e, leaf);
    for (int s = -1; s <= 1; s += 2) face(b, c + t * (s * w / 2), c + t * (s * w / 2) - o * 0.12, c + t * (s * w / 2) - o * 0.12 + UP * h, c + t * (s * w / 2) + UP * h, frame, t * s);
    face(b, c - t * (w / 2) + UP * h, c + t * (w / 2) + UP * h, c + t * (w / 2) + UP * h - o * 0.12, c - t * (w / 2) + UP * h - o * 0.12, frame, UP);
}
// a door with a step before it under a flat hood on two posts
void entry(const Bld& b, int ax, double across, double u, int out) {
    if (!b.detail) return;
    door(b, ax, across, u, out, 0.35, 1.15, 2.15, tint(DARK, 0.8), TRIM);
    const double d = 1.45, h = 0.95; auto bx = [&](double u0, double u1, double d0, double d1, double y0, double y1, Col c, Col top) { const double a = across + out * d0, e = across + out * d1, lo = m_min(a, e), hi = m_max(a, e); if (ax) box(b, lo, hi, u0, u1, y0, y1, c, top); else box(b, u0, u1, lo, hi, y0, y1, c, top); };
    bx(u - h, u + h, 0.02, d, b.low - 0.2, 0.32, FOOT, tint(FOOT, 1.08)); bx(u - h - 0.1, u + h + 0.1, 0.02, d + 0.1, 2.72, 2.88, TRIM, roofed(b, ASPHALT));
    for (int s = -1; s <= 1; s += 2) bx(u + s * (h - 0.08) - 0.06, u + s * (h - 0.08) + 0.06, d - 0.16, d - 0.04, 0.32, 2.72, TRIM, TRIM);
}

// ---- roofs of two slopes ----
enum { GABLE, JOIN };                                                    // an end: a gable, or running into the slope of a roof across it
struct Notch { double at, half, pitch; };                                // another roof running into this one's slope: where along it, half its width, how steep it is
struct Wing { int ax; double c, a, b, w, eave, pitch, lap; int end[2]; double rake[2], into[2]; const Notch* cut[2]; int ncut[2]; };      // along ax from a to b, c its line and w half its width; cut: on the side of c - w, and of c + w
Wing wing(int ax, double c, double a, double b, double w, double eave, double pitch) { return {ax, c, a, b, w, eave, pitch, 0.35, {GABLE, GABLE}, {0.30, 0.30}, {pitch, pitch}, {nullptr, nullptr}, {0, 0}}; }
void join(Wing& g, int k, double pitch) { g.end[k] = JOIN; g.into[k] = pitch; }
V3 on(const Bld& b, const Wing& g, double along, double across, double y) { return g.ax ? at(b, across, along, y) : at(b, along, across, y); }
void roof(const Bld& b, const Wing& g, Col col, Col edge) {
    // how far along the end k reaches at depth d (from the wall's line up the slope)
    auto end = [&](int k, double d) { return (k ? g.b : g.a) + (k ? 1 : -1) * (g.end[k] == GABLE ? g.rake[k] : g.pitch * d / g.into[k]); };
    const V3 side = g.ax ? b.p : b.q, along = g.ax ? b.q : b.p;
    for (int s = 0; s < 2; s++) {
        const double sg = s ? 1 : -1; auto Q = [&](double x, double d) { return on(b, g, x, g.c + sg * (g.w - d), g.eave + g.pitch * d); };
        for (int k = 0; k <= g.ncut[s]; k++) {                           // the slope from one notch to the next
            const Notch *L = k ? &g.cut[s][k - 1] : nullptr, *R = k < g.ncut[s] ? &g.cut[s][k] : nullptr; V3 v[6]; int n = 0;
            auto foot = [&](const Notch& t) { return t.half + g.pitch * g.lap / t.pitch; }; auto peak = [&](const Notch& t) { return t.half * t.pitch / g.pitch; };
            const V3 e0 = Q(L ? L->at + foot(*L) : end(0, -g.lap), -g.lap), e1 = Q(R ? R->at - foot(*R) : end(1, -g.lap), -g.lap);
            v[n++] = e0; v[n++] = e1;
            if (R) { if (peak(*R) < g.w - 1e-3) v[n++] = Q(R->at, peak(*R)); v[n++] = Q(R->at, g.w); } else v[n++] = Q(end(1, g.w), g.w);
            if (L) { v[n++] = Q(L->at, g.w); if (peak(*L) < g.w - 1e-3) v[n++] = Q(L->at, peak(*L)); } else v[n++] = Q(end(0, g.w), g.w);
            poly(b, v, n, tint(col, s ? 1.03 : 0.98), UP + side * (sg * g.pitch));
            if (b.detail) face(b, e0, e1, e1 - UP * 0.17, e0 - UP * 0.17, edge, side * sg);
        }
        if (b.detail) for (int k = 0; k < 2; k++) if (g.end[k] == GABLE && g.rake[k] > 0) { const V3 r0 = Q(end(k, 0), -g.lap), r1 = Q(end(k, 0), g.w); face(b, r0, r1, r1 - UP * 0.20, r0 - UP * 0.20, edge, along * (k ? 1.0 : -1.0)); }
    }
}
// the wall under a gable, over the eaves' height
void gable(const Bld& b, const Wing& g, int k, Col col, bool louvre) {
    const double e = k ? g.b : g.a, rise = g.pitch * g.w; const V3 want = (g.ax ? b.q : b.p) * (k ? 1.0 : -1.0); const int n = b.detail ? 4 : 1;
    if (n == 1) { const V3 v[3] = {on(b, g, e, g.c - g.w, g.eave), on(b, g, e, g.c + g.w, g.eave), on(b, g, e, g.c, g.eave + rise)}; poly(b, v, 3, col, want); return; }
    for (int i = 0; i < n; i++) {
        const double x0 = -g.w + 2 * g.w * i / n, x1 = x0 + 2 * g.w / n; const V3 v[4] = {on(b, g, e, g.c + x0, g.eave), on(b, g, e, g.c + x1, g.eave), on(b, g, e, g.c + x1, g.eave + rise - g.pitch * m_abs(x1)), on(b, g, e, g.c + x0, g.eave + rise - g.pitch * m_abs(x0))};
        poly(b, v, 4, tint(col, 0.94 + 0.12 * hash2(b.seed * 11 + (int)(e * 3), i)), want);
    }
    if (louvre) door(b, 1 - g.ax, e, g.c, k ? 1 : -1, g.eave + rise * 0.32, m_min(1.3, g.w * 0.5), m_min(0.75, rise * 0.34), tint(DARK, 0.85), DARK);
}

// ---- the barracks, and the dispensaries built like them: two wings along p on the lines +-off, joined by a bar on the line bc ----
void hplan(const Bld& b, double half, double off, double w, double bw, double bc, int front, bool barracks) {
    const double E = 5.85, S = 0.55, F = 0.35, in = off - w; const Col rf = roofed(b, ASPHALT); double x[48]; int n; const Notch nb = {bc, bw, S};
    for (int s = -1; s <= 1; s += 2) {
        Wing g = wing(0, s * off, -half, half, w, E, S); const int side = s < 0 ? 1 : 0; g.cut[side] = &nb; g.ncut[side] = 1; roof(b, g, rf, DARK);
        n = spread(-half, half, 2.55, x); wall(b, 0, s * (off + w), -half, half, s, F, E, SHINGLE, x, n, &TWO, 1 + side, true);
        n = spread(-half, bc - bw, 2.55, x); wall(b, 0, s * in, -half, bc - bw, -s, F, E, SHINGLE, x, n, &TWO, 3 + side, true); n = spread(bc + bw, half, 2.55, x); wall(b, 0, s * in, bc + bw, half, -s, F, E, SHINGLE, x, n, &TWO, 5 + side, true);
        for (int k = 0; k < 2; k++) {
            x[0] = s * off - w * 0.38; x[1] = s * off + w * 0.38; wall(b, 1, k ? half : -half, s * off - w, s * off + w, k ? 1 : -1, F, E, SHINGLE, x, 2, &TWO, 7 + side * 2 + k, true); gable(b, g, k, SHINGLE, true);
        }
        if (barracks) door(b, 1, -half, s * off, -1, F, 1.05, 2.1, tint(DARK, 0.8), TRIM);      // (a walk leads to the south end of each wing)
    }
    // the bar: at each of its ends, against the wings, a bay with the stairs and a door under the window; on the front a small gable over one of them
    const double bay = 3.3, dq = -(in - 1.65); const Notch nd = {dq, 1.6, 0.75}; Wing r = wing(1, bc, -in, in, bw, E, S); join(r, 0, S); join(r, 1, S); const int fs = front < 0 ? 0 : 1; if (b.detail) { r.cut[fs] = &nd; r.ncut[fs] = 1; }
    roof(b, r, rf, DARK);
    if (b.detail) { const double pe = bc + front * bw; Wing d = wing(0, dq, pe, pe, 1.6, E, 0.75); d.lap = 0.35 * S / 0.75; join(d, front < 0 ? 1 : 0, S); roof(b, d, rf, DARK); gable(b, d, front < 0 ? 0 : 1, SHINGLE, true); }
    for (int k = -1; k <= 1; k += 2) {
        n = spread(-in + bay, in - bay, 2.6, x); wall(b, 1, bc + k * bw, -in + bay, in - bay, k, F, E, SHINGLE, x, n, &TWO, 12 + k, true);
        for (int e = -1; e <= 1; e += 2) { x[0] = e * (in - bay / 2); wall(b, 1, bc + k * bw, m_min(e * in, e * (in - bay)), m_max(e * in, e * (in - bay)), k, F, E, SHINGLE, x, 1, &UPPER, 15 + k + e * 3, true); entry(b, 1, bc + k * bw, x[0], k); }
    }
    if (b.detail) { const double t = E + S * bw; box(b, bc - 0.35, bc + 0.35, -7.5, -6.6, t - 0.5, t + 1.5, rgb(0.36, 0.25, 0.21), rgb(0.12, 0.11, 0.11)); }
}
// A mess hall: five gabled wings along q on the lines g[], the middle one beginning short of the others, and the kitchen across them all
void mess(const Bld& b, const double* g, double q0, double q1, double qs, double x0, double x1) {
    const double E = 3.35, S = 0.50, w = 5.75, wx = (x1 - x0) / 2, qc = (x0 + x1) / 2, sx = w * S / wx, F = 0.3; const Col rf = roofed(b, ASPHALT); const Notch nk = {qc, wx, sx}; double x[48]; int n; const Rows R = {1, {1.15, 0}, {2.75, 0}, 1.15};
    for (int i = 0; i < 5; i++) {
        const double q = i == 2 ? qs : q0; Wing v = wing(1, g[i], q, q1, w, E, S); if (i) v.cut[0] = &nk, v.ncut[0] = 1; if (i < 4) v.cut[1] = &nk, v.ncut[1] = 1; roof(b, v, rf, DARK);
        for (int s = 0; s < 2; s++) {
            const double p = g[i] + (s ? w : -w); const int o = s ? 1 : -1;
            if (!v.ncut[s]) { n = spread(q, q1, 2.7, x); wall(b, 1, p, q, q1, o, F, E, SHINGLE, x, n, &R, 20 + i * 4 + s, true); }
            else { n = spread(q, x0, 2.7, x); wall(b, 1, p, q, x0, o, F, E, SHINGLE, x, n, &R, 40 + i * 4 + s, true); n = spread(x1, q1, 2.7, x); wall(b, 1, p, x1, q1, o, F, E, SHINGLE, x, n, &R, 60 + i * 4 + s, true); }
            const double e = s ? q1 : q; x[0] = g[i] - 3.3; x[1] = g[i] + 3.3; wall(b, 0, e, g[i] - w, g[i] + w, o, F, E, SHINGLE, x, 2, &R, 80 + i * 4 + s, true); gable(b, v, s, SHINGLE, true); door(b, 0, e, g[i], o, F, 1.9, 2.2, tint(DARK, 0.8), TRIM);
        }
        if (i == 4) break;
        const double a = g[i] + w, c = g[i + 1] - w; Wing k = wing(0, qc, a, c, wx, E, sx); k.lap = 0.35 * S / sx; join(k, 0, S); join(k, 1, S); roof(b, k, rf, DARK);
        for (int s = 0; s < 2; s++) { wall(b, 0, s ? x1 : x0, a, c, s ? 1 : -1, F, E, SHINGLE, nullptr, 0, nullptr, 100 + i * 2 + s, true); door(b, 0, s ? x1 : x0, (a + c) / 2, s ? 1 : -1, F, 1.8, 2.2, tint(DARK, 0.8), TRIM); }
        if (b.detail) { const double t = E + sx * wx; box(b, (a + c) / 2 - 0.6, (a + c) / 2 + 0.6, qc - 0.6, qc + 0.6, t - 0.4, t + 1.0, tint(GRAVEL, 0.8), tint(GRAVEL, 0.7)); }      // (a ventilator over the kitchen: ASSUMED)
    }
}
// a plain gabled building, its ridge along ax
void simple(const Bld& b, int ax, double half, double w, double eave, double pitch, Col walls, Col rf, bool doors) {
    const Wing g = wing(ax, 0, -half, half, w, eave, pitch); roof(b, g, roofed(b, rf), DARK); double x[48]; int n; const Rows two = TWO, one = {1, {eave * 0.36, 0}, {m_min(eave - 0.45, eave * 0.36 + 1.6), 0}, 1.15}; const Rows* r = eave > 5.5 ? &two : &one;
    for (int s = -1; s <= 1; s += 2) {
        n = spread(-half, half, 2.8, x); wall(b, ax, s * w, -half, half, s, 0.3, eave, walls, x, n, r, 110 + s, true);
        const int m = w > 4 ? 2 : 1; x[0] = m > 1 ? -w * 0.5 : 0; x[1] = w * 0.5; wall(b, 1 - ax, s * half, -w, w, s, 0.3, eave, walls, x, m, r, 113 + s, true); gable(b, g, s > 0, walls, eave > 3);
        if (doors && m > 1) door(b, 1 - ax, s * half, 0, s, 0.3, 1.8, 2.2, tint(DARK, 0.8), TRIM);
    }
}

// ---- the arched halls: along p, half as wide as W, the walls H and the crown C high ----
struct Arc { double R, yc; double y(double x) const { return yc + m_sqrt(m_max(R * R - x * x, 0.0)); } };
Arc arc(double W, double H, double C) { const double R = (W * W + (C - H) * (C - H)) / (2 * (C - H)); return {R, C - R}; }
void shell(const Bld& b, const Arc& a, double x0, double x1, int n, double p0, double p1, double lift, Col col) {      // the roof between x0 and x1 across, its light running smoothly over it
    MeshBuilder& mb = *b.mb; const u32 v = (u32)mb.v.n;
    for (int k = 0; k <= n; k++) { const double x = x0 + (x1 - x0) * k / n; const V3 m = normalize(b.q * x + UP * (a.y(x) - a.yc)); mb.vert(at(b, p0, x, a.y(x) + lift), m, col); mb.vert(at(b, p1, x, a.y(x) + lift), m, col); }
    for (int k = 0; k < n; k++) { const u32 i = v + (u32)k * 2; mb.tri(i, i + 1, i + 2); mb.tri(i + 2, i + 1, i + 3); }
}
void arch_end(const Bld& b, const Arc& a, double W, double p, int out, Col col) { V3 v[24]; int n = 0; const int N = b.detail ? 14 : 8; v[n++] = at(b, p, -W, b.low - 0.3); v[n++] = at(b, p, W, b.low - 0.3); for (int k = 0; k <= N; k++) { const double x = W - 2 * W * k / N; v[n++] = at(b, p, x, a.y(x)); } poly(b, v, n, col, b.p * (double)out); }
void edge_strip(const Bld& b, const Arc& a, double X, double p0, double p1) { for (int s = -1; s <= 1; s += 2) face(b, at(b, p0, s * X, a.y(X)), at(b, p1, s * X, a.y(X)), at(b, p1, s * X, a.y(X) - 0.22), at(b, p0, s * X, a.y(X) - 0.22), DARK, b.q * (double)s); }
// A drill hall: laminated timber arches 4.88 m apart standing on raking struts outside the walls; the crown, 16 m wide, stands a little over the rest with
// windows along both its edges, and is gravelled where the rest is tarred; on the side of the track a long lean-to from l0 to l1, lw deep
void drill(const Bld& b, double L, double W, double l0, double l1, double lw) {
    const double H = 4.7, C = 11.0, K = 8.0, up = 0.9; const Arc a = arc(W, H, C); const Col dark = roofed(b, TAR), pale = roofed(b, GRAVEL); const int m = b.detail ? 5 : 3, bays = (int)(2 * L / 4.88 + 0.5); const double bay = 2 * L / bays, in = L - 12.0; double x[48]; const Rows R = {1, {0.95, 0}, {3.75, 0}, 2.3};
    shell(b, a, -W - 0.4, -K, m, -L - 0.3, L + 0.3, 0, dark); shell(b, a, K, W + 0.4, m, -L - 0.3, L + 0.3, 0, dark);
    for (int s = -1; s <= 1; s += 2) shell(b, a, -K, K, m + 1, s < 0 ? -L - 0.3 : in, s < 0 ? -in : L + 0.3, 0, dark);
    shell(b, a, -K - 0.25, K + 0.25, m + 1, -in - 0.25, in + 0.25, up, pale);
    const double y = a.y(K); const Rows CL = {1, {y + 0.15, 0}, {y + 0.74, 0}, 2.7}; int n = 0; for (int i = 0; i < bays && n < 47; i++) { const double p = -L + bay * (i + 0.5); if (m_abs(p) < in - 1.6) x[n++] = p; }
    for (int s = -1; s <= 1; s += 2) {
        wall(b, 0, s * K, -in, in, s, y - 0.05, a.y(K + 0.25) + up, tint(BOARDS, 0.85), x, n, &CL, 130 + s, false, 0.02);
        for (int k = 0; k < m + 1; k++) { const double u0 = -K + 2 * K * k / (m + 1), u1 = -K + 2 * K * (k + 1) / (m + 1); face(b, at(b, s * in, u0, a.y(u0)), at(b, s * in, u1, a.y(u1)), at(b, s * in, u1, a.y(u1) + up), at(b, s * in, u0, a.y(u0) + up), tint(BOARDS, 0.8), b.p * (double)s); }
        arch_end(b, a, W, s * L, s, BOARDS);
        door(b, 1, s * L, 0, s, 0.2, 4.4, 3.9, tint(DARK, 0.95), TRIM); for (int k = -1; k <= 1; k += 2) for (int i = 0; i < 2; i++) door(b, 1, s * L, k * (6.0 + 4.6 * i), s, 0.95, 2.3, 2.8, glass(b, 700 + s * 9 + k * 3 + i), TRIM);
    }
    double xs[48]; n = 0; for (int i = 0; i < bays && n < 47; i++) xs[n++] = -L + bay * (i + 0.5);
    wall(b, 0, -W, -L, L, -1, 0.3, H, BOARDS, xs, n, &R, 133, true, 0.04);
    int n0 = 0, n1 = 0; double xa[48], xb[48]; for (int i = 0; i < n; i++) if (xs[i] < l0 - 1.4) xa[n0++] = xs[i]; else if (xs[i] > l1 + 1.4) xb[n1++] = xs[i];
    wall(b, 0, W, -L, l0, 1, 0.3, H, BOARDS, xa, n0, &R, 134, true, 0.04); wall(b, 0, W, l0, l1, 1, 2.6, H, BOARDS, nullptr, 0, nullptr, 135, false, 0.04); wall(b, 0, W, l1, L, 1, 0.3, H, BOARDS, xb, n1, &R, 136, true, 0.04);
    { const double q = W + lw; n = spread(l0, l1, 4.0, x); const Rows LR = {1, {1.0, 0}, {2.3, 0}, 1.5}; { Bld rooms = b; rooms.room = 0; wall(rooms, 0, q, l0, l1, 1, 0.3, 2.85, TRIM, x, n, &LR, 137, true, 0.02); }      // the lean-to (rooms of its own, each with its lamp)
      for (int s = -1; s <= 1; s += 2) { const double p = s < 0 ? l0 : l1; const V3 v[4] = {at(b, p, W, b.low - 0.3), at(b, p, q, b.low - 0.3), at(b, p, q, 2.85), at(b, p, W, 3.3)}; poly(b, v, 4, tint(TRIM, 0.95), b.p * (double)s); }
      face(b, at(b, l0 - 0.2, W, 3.3), at(b, l1 + 0.2, W, 3.3), at(b, l1 + 0.2, q + 0.25, 2.83), at(b, l0 - 0.2, q + 0.25, 2.83), pale, UP); }
    if (!b.detail) return;
    edge_strip(b, a, W + 0.4, -L - 0.3, L + 0.3);
    for (int i = 0; i <= bays; i++) for (int s = -1; s <= 1; s += 2) {   // the struts
        const double p = m_clamp(-L + bay * i, -L + 0.2, L - 0.2), t = 0.15; if (s > 0 && p > l0 - 0.5 && p < l1 + 0.5) continue;
        const double f = b.low - 0.2; auto P = [&](double dp, double q, double yy) { return at(b, p + dp, s * q, yy); }; const Col c = tint(BOARDS, 0.72);
        face(b, P(-t, W + 2.4, f), P(t, W + 2.4, f), P(t, W, 4.5), P(-t, W, 4.5), tint(c, 1.08), UP + b.q * (double)s);
        for (int k = -1; k <= 1; k += 2) face(b, P(k * t, W + 2.4, f), P(k * t, W, 4.5), P(k * t, W, 3.8), P(k * t, W + 1.9, f), c, b.p * (double)k);
    }
}
// the long shed with an arched roof beside the track
void arched(const Bld& b, double L, double W) {
    const Arc a = arc(W, 3.4, 6.5); const int m = b.detail ? 10 : 5; double x[48]; const Rows R = {1, {1.3, 0}, {2.7, 0}, 1.8}; shell(b, a, -W - 0.35, W + 0.35, m, -L - 0.3, L + 0.3, 0, roofed(b, TAR)); if (b.detail) edge_strip(b, a, W + 0.35, -L - 0.3, L + 0.3);
    for (int s = -1; s <= 1; s += 2) { const int n = spread(-L, L, 5.2, x); wall(b, 0, s * W, -L, L, s, 0.3, 3.4, SHINGLE, x, n, &R, 140 + s, true); arch_end(b, a, W, s * L, s, tint(SHINGLE, 0.98)); door(b, 1, s * L, 0, s, 0.15, 4.2, 3.6, tint(DARK, 1.1), TRIM); }
}

// ---- the recreation halls: a tall block from the stage behind to the porch before it, a wing of two storeys and a lower pavilion on either side ----
// p along the front, the front's own line at q = f, looking towards fs
void hall(const Bld& b, double f, int fs, const char* name) {
    auto D = [&](double d) { return f - fs * d; };                       // d metres behind the front
    const double E = 7.7, S = 0.48, W = 10.6, back = 57.0, FL = 1.0, sw = 0.34, Eb = 5.0, sb = 0.35; const Col rf = roofed(b, ASPHALT), w = BOARDS; double x[48]; int n;
    const Rows H2 = {2, {2.05, 5.1}, {3.85, 6.9}, 1.25}, LOW = {1, {1.5, 0}, {3.6, 0}, 1.5}, HIGH = {1, {4.8, 0}, {6.4, 0}, 1.4};
    auto lo = [&](double d0, double d1) { return m_min(D(d0), D(d1)); }; auto hi = [&](double d0, double d1) { return m_max(D(d0), D(d1)); };
    const Notch nw = {D(15.1), 8.5, sw}; Wing c = wing(1, 0, lo(0, back), hi(0, back), W, E, S); c.cut[0] = c.cut[1] = &nw; c.ncut[0] = c.ncut[1] = 1; c.rake[fs > 0 ? 1 : 0] = 0.55; roof(b, c, rf, DARK);
    for (int s = -1; s <= 1; s += 2) {
        // the tall block's sides, clear of the wings
        n = spread(lo(23.6, back), hi(23.6, back), 6.0, x); wall(b, 1, s * W, lo(23.6, back), hi(23.6, back), s, FL, E, w, x, n, &HIGH, 150 + s, true, 0.03); wall(b, 1, s * W, lo(0, 6.6), hi(0, 6.6), s, FL, E, w, nullptr, 0, nullptr, 152 + s, true, 0.03);
        // a wing, its end standing over the pavilion's roof
        const double p0 = m_min(s * W, s * 30.2), p1 = m_max(s * W, s * 30.2), r0 = m_min(s * 30.2, s * 50.3), r1 = m_max(s * 30.2, s * 50.3); Wing g = wing(0, D(15.1), p0, p1, 8.5, E, sw); g.lap = 0.35 * S / sw; join(g, s > 0 ? 0 : 1, S); roof(b, g, rf, DARK); gable(b, g, s > 0, w, false);
        wall(b, 1, s * 30.2, lo(6.6, 23.6), hi(6.6, 23.6), s, FL, E, w, nullptr, 0, nullptr, 154 + s, false, 0.03);
        n = spread(p0, p1, 2.5, x); wall(b, 0, D(6.6), p0, p1, fs, FL, E, w, x, n, &H2, 156 + s, true, 0.03); wall(b, 0, D(23.6), p0, p1, -fs, FL, E, w, x, n, &H2, 158 + s, true, 0.03);
        // the pavilion, its gable to the front
        const Notch np = {s * 38.4, 8.0, 0.375}; Wing v = wing(0, D(15.1), r0, r1, 8.5, Eb, sb); v.rake[s > 0 ? 0 : 1] = 0; const int fr = fs > 0 ? 1 : 0; v.cut[fr] = &np; v.ncut[fr] = 1; roof(b, v, rf, DARK); gable(b, v, s > 0, w, true);
        Wing t = wing(1, s * 38.4, lo(0, 6.6), hi(0, 6.6), 8.0, Eb, 0.375); t.lap = 0.35 * sb / 0.375; join(t, fs > 0 ? 0 : 1, sb); roof(b, t, rf, DARK); gable(b, t, fs > 0, w, true);
        n = spread(s * 38.4 - 8.0, s * 38.4 + 8.0, 3.2, x); wall(b, 0, D(0), s * 38.4 - 8.0, s * 38.4 + 8.0, fs, FL, Eb, w, x, n, &LOW, 160 + s, true, 0.03);
        for (int k = -1; k <= 1; k += 2) wall(b, 1, s * 38.4 + k * 8.0, lo(0, 6.6), hi(0, 6.6), k, FL, Eb, w, nullptr, 0, nullptr, 162 + s + k * 2, true, 0.03);
        const double e0 = m_min(s * 46.4, s * 50.3), e1 = m_max(s * 46.4, s * 50.3); wall(b, 0, D(6.6), e0, e1, fs, FL, Eb, w, nullptr, 0, nullptr, 166 + s, true, 0.03); n = spread(r0, r1, 3.3, x); wall(b, 0, D(23.6), r0, r1, -fs, FL, Eb, w, x, n, &LOW, 168 + s, true, 0.03);
        n = spread(lo(6.6, 23.6), hi(6.6, 23.6), 4.2, x); wall(b, 1, s * 50.3, lo(6.6, 23.6), hi(6.6, 23.6), s, FL, Eb, w, x, n, &LOW, 170 + s, true, 0.03);
    }
    wall(b, 0, D(back), -W, W, -fs, FL, E, w, nullptr, 0, nullptr, 172, true, 0.03); gable(b, c, fs > 0 ? 0 : 1, w, true); door(b, 0, D(back), 5.5, -fs, 0.3, 3.0, 3.2, DARK, TRIM);
    // the front: a wall with a window a storey on either side of a porch two storeys high, its roof borne on pairs of square posts, steps up to it all across
    const double pw = 6.4, pd = 3.2; for (int s = -1; s <= 1; s += 2) { x[0] = s * 8.5; wall(b, 0, D(0), m_min(s * pw, s * W), m_max(s * pw, s * W), fs, FL, E, w, x, 1, &H2, 174 + s, true, 0.03); wall(b, 1, s * pw, lo(0, pd), hi(0, pd), -s, FL, 6.7, w, nullptr, 0, nullptr, 176 + s, false, 0.03); }
    { const double q = D(pd); const Rows DR = {1, {5.1, 0}, {6.4, 0}, 1.4}; n = spread(-pw, pw, 2.6, x); wall(b, 0, q, -pw, pw, fs, FL, 6.7, tint(w, 0.8), x, n, &DR, 178, false, 0.02); for (int i = -1; i <= 1; i++) door(b, 0, q, i * 3.6, fs, FL, 2.0, 2.6, tint(DARK, 0.7), TRIM); }
    face(b, at(b, -pw, D(0), 6.7), at(b, pw, D(0), 6.7), at(b, pw, D(pd), 6.7), at(b, -pw, D(pd), 6.7), tint(TRIM, 0.8), UP * -1.0); face(b, at(b, -pw, D(0), 6.7), at(b, pw, D(0), 6.7), at(b, pw, D(0), E), at(b, -pw, D(0), E), tint(DARK, 0.95), b.q * (double)fs);
    gable(b, c, fs > 0 ? 1 : 0, w, false); box(b, -pw - 0.4, pw + 0.4, lo(0, pd), hi(0, pd), b.low - 0.3, FL, FOOT, tint(FOOT, 1.08));
    if (!b.detail) return;
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) { const double p = s * (i ? 5.95 : 2.35) - s * k * 0.85; box(b, p - 0.2, p + 0.2, lo(0.1, 0.5), hi(0.1, 0.5), FL, 6.7, DARK, DARK); }
    for (int i = 0; i < 4; i++) box(b, -pw - 0.4, pw + 0.4, lo(-0.35 * (4 - i), 0), hi(-0.35 * (4 - i), 0), i ? FL * i / 5 : b.low - 0.3, FL * (i + 1) / 5, FOOT, tint(FOOT, 1.1));
    { V3 v[8]; const double y = E + S * W * 0.42; for (int i = 0; i < 8; i++) { const double t = PI / 8 + PI / 4 * i; v[i] = at(b, 0.95 * m_cos(t), D(0) + fs * 0.12, y + 0.95 * m_sin(t)); } poly(b, v, 8, tint(DARK, 0.8), b.q * (double)fs); }      // the louvre in the pediment
    if (name && *name) {                                                 // the camp's name over the posts
        double all = 0; for (const char* c2 = name; *c2; c2++) { double lw; glyph(*c2, lw); all += lw + 2.4; } const double u = 0.56 / 6.0; double ppos = -all * u / 2; const double q = D(0) + fs * 0.10; const V3 out = b.q * (double)fs, rt = cross(UP, out); const double sr = dot(rt, b.p) > 0 ? 1 : -1;
        for (const char* c2 = name; *c2; c2++) {
            double lw; const char* g = glyph(*c2, lw); double px = 0, py = 0; bool pen = false;
            for (; g && *g; g++) { if (*g == ' ') { pen = false; continue; } const double gx = (*g - 'a') * 0.5, gy = (g[1] - 'a') * 0.5; g++;
                if (pen) { const V3 s0 = at(b, sr * (ppos + px * u), q, 6.95 + py * u), s1 = at(b, sr * (ppos + gx * u), q, 6.95 + gy * u), d = normalize(s1 - s0), nn = cross(out, d) * 0.045; face(b, s0 - nn - d * 0.03, s1 - nn + d * 0.03, s1 + nn + d * 0.03, s0 + nn - d * 0.03, TRIM, out); }
                px = gx; py = gy; pen = true; }
            ppos += (lw + 2.4) * u;
        }
    }
}

// ---- the works beside the track ----
void stack(const Bld& b, double p, double q, double r0, double r1, double h, Col col) {      // a steel chimney
    const int N = b.detail ? 12 : 8, R = 4; MeshBuilder& mb = *b.mb; const u32 v = (u32)mb.v.n;
    for (int j = 0; j <= R; j++) for (int k = 0; k <= N; k++) { const double t = 2 * PI * k / N, y = j ? h * j / R : b.low - 0.3, r = r0 + (r1 - r0) * j / R; const V3 o = b.p * m_cos(t) + b.q * m_sin(t); mb.vert(at(b, p, q, y) + o * r, o, tint(col, 1 - 0.03 * j)); }
    for (int j = 0; j < R; j++) for (int k = 0; k < N; k++) { const u32 i = v + (u32)(j * (N + 1) + k); mb.tri(i, i + 1, i + (u32)N + 1); mb.tri(i + 1, i + (u32)N + 2, i + (u32)N + 1); }
    V3 t[12]; for (int k = 0; k < N; k++) t[k] = at(b, p, q, h - 0.05) + (b.p * m_cos(2 * PI * k / N) + b.q * m_sin(2 * PI * k / N)) * r1; poly(b, t, N, rgb(0.07, 0.07, 0.07), UP);
}
void flat(const Bld& b, double L, double W, double H, Col walls, Col top, const Rows* r, double step) {      // a flat roof behind a low edge
    double x[48]; for (int s = -1; s <= 1; s += 2) { int n = r ? spread(-L, L, step, x) : 0; wall(b, 0, s * W, -L, L, s, 0.3, H, walls, x, n, r, 180 + s, true, 0.03); n = r ? spread(-W, W, step, x) : 0; wall(b, 1, s * L, -W, W, s, 0.3, H, walls, x, n, r, 183 + s, true, 0.03); }
    box(b, -L - 0.2, L + 0.2, -W - 0.2, W + 0.2, H, H + 0.22, tint(walls, 0.75), roofed(b, top));
}
// a boiler house: its tall stack standing clear of the west wall with the flue across to it, and a slim one at each end (s: each one's place)
const double STACK[3][3] = {{1.25, 0.95, 31.0}, {0.62, 0.55, 20.0}, {0.62, 0.55, 20.0}};      // (at the foot, at the mouth, how high)
void boiler(const Bld& b, double L, double W, const double* s) {
    const Rows R = {1, {1.4, 0}, {4.9, 0}, 2.3}; const double H = 7.0; flat(b, L, W, H, BOARDS, TAR, &R, 4.4); for (int k = 0; k < 3; k++) stack(b, s[2 * k], s[2 * k + 1], STACK[k][0], STACK[k][1], STACK[k][2], STEEL);
    const double q = s[1] < 0 ? -W : W; if (m_abs(s[1]) > W) box(b, s[0] - 0.7, s[0] + 0.7, m_min(q, s[1]), m_max(q, s[1]), 4.6, 6.1, tint(STEEL, 1.15), tint(STEEL, 1.25));
}
// A storehouse 90 m long: a tarred roof falling almost imperceptibly both ways from a ridge across its middle, hipped to the track, where six doors open on a
// platform under a canopy. cp, cq: the corner cut off it, towards +p and +q
void shed(const Bld& b, double L, double W, double cp, double cq) {
    const double H = 4.9, T = 7.1, hip = 5.6, m = L - cp; const Col rf = roofed(b, TAR); double x[48]; const Rows R = {1, {3.35, 0}, {4.35, 0}, 2.2}; const double qe = W - hip * cp / L; auto Y = [&](double p) { return T - (T - H) * m_abs(p) / L; };
    { const V3 v[4] = {at(b, -L, -W, H), at(b, -L, W, H), at(b, 0, W - hip, T), at(b, 0, -W, T)}; poly(b, v, 4, rf, UP); }
    if (cp > 0) { const V3 v[4] = {at(b, 0, -W, T), at(b, m, -W, Y(m)), at(b, m, qe, Y(m)), at(b, 0, W - hip, T)}, u[4] = {at(b, m, -W, Y(m)), at(b, L, -W, H), at(b, L, W - cq, H), at(b, m, W - cq, Y(m))}, h[4] = {at(b, 0, W - hip, T), at(b, -L, W, H), at(b, m, W, H), at(b, m, qe, Y(m))}; poly(b, v, 4, rf, UP); poly(b, u, 4, rf, UP); poly(b, h, 4, tint(rf, 1.18), UP); }
    else { const V3 v[4] = {at(b, 0, -W, T), at(b, L, -W, H), at(b, L, W, H), at(b, 0, W - hip, T)}, h[3] = {at(b, 0, W - hip, T), at(b, -L, W, H), at(b, L, W, H)}; poly(b, v, 4, rf, UP); poly(b, h, 3, tint(rf, 1.18), UP); }
    int n = spread(-L, m, 7.2, x); wall(b, 0, W, -L, m, 1, 0.3, H, SHINGLE, x, n, &R, 190, true, 0.05); n = spread(-L, L, 7.2, x); wall(b, 0, -W, -L, L, -1, 0.3, H, SHINGLE, x, n, &R, 191, true, 0.05);
    { const V3 v[3] = {at(b, -L, -W, H), at(b, L, -W, H), at(b, 0, -W, T)}; poly(b, v, 3, SHINGLE, b.q * -1.0); }
    n = spread(-W, W, 5.6, x); wall(b, 1, -L, -W, W, -1, 0.3, H, SHINGLE, x, n, &R, 192, true, 0.05); n = spread(-W, W - cq, 5.6, x); wall(b, 1, L, -W, W - cq, 1, 0.3, H, SHINGLE, x, n, &R, 193, true, 0.05);
    if (cp > 0) {      // the cut corner's two walls, up to the roof over them
        const V3 v[4] = {at(b, m, W - cq, b.low - 0.3), at(b, L, W - cq, b.low - 0.3), at(b, L, W - cq, H), at(b, m, W - cq, Y(m))}, u[5] = {at(b, m, W - cq, b.low - 0.3), at(b, m, W, b.low - 0.3), at(b, m, W, H), at(b, m, qe, Y(m)), at(b, m, W - cq, Y(m))}; poly(b, v, 4, tint(SHINGLE, 0.97), b.q); poly(b, u, 5, SHINGLE, b.p);
    }
    for (int i = 0; i < 6; i++) { const double p = -L + 2 * L * (i + 0.5) / 6; if (p < m - 2.5) door(b, 0, W, p, 1, 0.9, 3.6, 2.35, tint(DARK, 1.15), TRIM); door(b, 0, -W, p, -1, 0.2, 3.6, 2.95, tint(DARK, 1.15), TRIM); }
    if (!b.detail) return;
    box(b, -L + 1, m - 1, W + 0.15, W + 2.7, b.low - 0.3, 0.9, FOOT, tint(FOOT, 1.08)); box(b, -L + 1, m - 1, W + 0.02, W + 3.0, 3.30, 3.46, tint(DARK, 1.2), rf);
    for (int i = 0; i < 6; i++) { const double p = L * (i % 3 - 1) * 0.66, q = W * (i < 3 ? -0.28 : 0.42); box(b, p - 0.5, p + 0.5, q - 0.5, q + 0.5, Y(p) - 0.2, Y(p) + 0.8, tint(GRAVEL, 0.7), tint(GRAVEL, 0.6)); }
}
void store(const Bld& b, double L, double W) {                           // a store with a raised middle, windows along it
    const Rows R = {1, {1.6, 0}, {3.4, 0}, 1.9}, M = {1, {5.5, 0}, {6.5, 0}, 1.9}; double x[48]; const double l = L * 0.765, w = 3.7; flat(b, L, W, 4.5, SHINGLE, GRAVEL, &R, 4.5);
    for (int s = -1; s <= 1; s += 2) { const int n = spread(-l, l, 3.2, x); wall(b, 0, s * w, -l, l, s, 4.6, 6.9, SHINGLE, x, n, &M, 200 + s, false, 0.03); wall(b, 1, s * l, -w, w, s, 4.6, 6.9, SHINGLE, nullptr, 0, nullptr, 203 + s, false, 0.03); }
    box(b, -l - 0.25, l + 0.25, -w - 0.25, w + 0.25, 6.9, 7.1, tint(SHINGLE, 0.75), roofed(b, GRAVEL));
}
void vents(const Bld& b, double L, double W) {                           // a gabled building across the line of the track, four ventilators along its ridge
    simple(b, 1, L, W, 5.0, 0.35, SHINGLE, TAR, true); const double t = 5.0 + 0.35 * W;
    for (int i = 0; i < 4; i++) { const double q = L * (0.5 * i - 0.75); box(b, -0.95, 0.95, q - 0.95, q + 0.95, t - 0.5, t + 1.05, tint(BOARDS, 0.62), roofed(b, TAR)); }
}
void ring(const Bld& b, double P, double Q, double t) {                  // four ranges round a court, their roofs mitred at the corners
    const double E = 4.0, S = 0.42, l = 0.35, h = t / 2, top = E + S * h; const Col rf = roofed(b, ASPHALT); double x[48]; const Rows R = {1, {1.2, 0}, {3.1, 0}, 1.3};
    for (int s = -1; s <= 1; s += 2) {
        auto A = [&](double d, double y) { return at(b, -(P - d), s * (Q - d), y); }; auto B = [&](double d, double y) { return at(b, P - d, s * (Q - d), y); }; auto C = [&](double d, double y) { return at(b, s * (P - d), -(Q - d), y); }; auto D = [&](double d, double y) { return at(b, s * (P - d), Q - d, y); };
        face(b, A(-l, E - S * l), B(-l, E - S * l), B(h, top), A(h, top), rf, UP + b.q * (s * S)); face(b, A(t + l, E - S * l), B(t + l, E - S * l), B(h, top), A(h, top), tint(rf, 0.97), UP - b.q * (s * S));
        face(b, C(-l, E - S * l), D(-l, E - S * l), D(h, top), C(h, top), rf, UP + b.p * (s * S)); face(b, C(t + l, E - S * l), D(t + l, E - S * l), D(h, top), C(h, top), tint(rf, 0.97), UP - b.p * (s * S));
        int n = spread(-P, P, 2.9, x); wall(b, 0, s * Q, -P, P, s, 0.3, E, SHINGLE, x, n, &R, 210 + s, true); n = spread(-Q, Q, 2.9, x); wall(b, 1, s * P, -Q, Q, s, 0.3, E, SHINGLE, x, n, &R, 213 + s, true);
        n = spread(-P + t, P - t, 2.9, x); wall(b, 0, s * (Q - t), -P + t, P - t, -s, 0.3, E, SHINGLE, x, n, &R, 216 + s, true); n = spread(-Q + t, Q - t, 2.9, x); wall(b, 1, s * (P - t), -Q + t, Q - t, -s, 0.3, E, SHINGLE, x, n, &R, 219 + s, true);
    }
}
// Camp Moffett's gate: the shelter by the road with its hipped roof and louvred turret, the guard's booth in the middle of the road, the flag before the hall
// (bp, bq: the booth from the shelter; fp, fq: the flagstaff)
void gate(const Bld& b, double L, double W, double bp, double bq, double fp, double fq) {
    const double E = 2.9, S = 0.5; const Col rf = roofed(b, ASPHALT);
    auto hipped = [&](double p, double q, double l, double w, double e, double o, Col c) {      // a hipped roof over a rectangle, longer along p
        const V3 a = at(b, p - l - o, q - w - o, e), d = at(b, p + l + o, q - w - o, e), g = at(b, p + l + o, q + w + o, e), h = at(b, p - l - o, q + w + o, e), r0 = at(b, p - (l - w), q, e + S * (w + o)), r1 = at(b, p + (l - w), q, e + S * (w + o));
        face(b, a, d, r1, r0, c, UP - b.q * S); face(b, h, g, r1, r0, c, UP + b.q * S); { const V3 v[3] = {a, h, r0}; poly(b, v, 3, tint(c, 0.95), UP - b.p * S); } { const V3 v[3] = {d, g, r1}; poly(b, v, 3, tint(c, 0.95), UP + b.p * S); }
        for (int s = -1; s <= 1; s += 2) { face(b, at(b, p - l - o, q + s * (w + o), e), at(b, p + l + o, q + s * (w + o), e), at(b, p + l + o, q + s * (w + o), e - 0.2), at(b, p - l - o, q + s * (w + o), e - 0.2), TRIM, b.q * (double)s); face(b, at(b, p + s * (l + o), q - w - o, e), at(b, p + s * (l + o), q + w + o, e), at(b, p + s * (l + o), q + w + o, e - 0.2), at(b, p + s * (l + o), q - w - o, e - 0.2), TRIM, b.p * (double)s); }
    };
    box(b, -L, L, -W, W, b.low - 0.3, 0.15, FOOT, tint(FOOT, 1.05)); hipped(0, 0, L, W, E, 0.5, rf);
    wall(b, 0, W, -L, L, 1, 0.15, E, BOARDS, nullptr, 0, nullptr, 230, false, 0.03); wall(b, 1, -L, 0, W, -1, 0.15, E, BOARDS, nullptr, 0, nullptr, 231, false, 0.03); wall(b, 1, L, 0, W, 1, 0.15, E, BOARDS, nullptr, 0, nullptr, 232, false, 0.03);
    { const double t = E + S * (W + 0.5); box(b, -0.7, 0.7, -0.7, 0.7, t - 0.5, t + 1.3, tint(BOARDS, 0.7), TRIM); }
    if (!b.detail) return;
    for (int i = -1; i <= 1; i++) box(b, i * (L - 0.15) - 0.11, i * (L - 0.15) + 0.11, -W, -W + 0.22, 0.15, E - 0.2, TRIM, TRIM);
    { const int N = 8; const double r = 1.75; V3 v[8], u[8], o[8], ap = at(b, bp, bq, 3.55); for (int k = 0; k < N; k++) { const double t = 2 * PI * (k + 0.5) / N; const V3 d = b.p * m_cos(t) + b.q * m_sin(t); v[k] = at(b, bp, bq, 0) + d * r; u[k] = v[k] + UP * 2.6; o[k] = at(b, bp, bq, 2.55) + d * (r + 0.5); }
      for (int k = 0; k < N; k++) { const V3 a = v[k], c = v[(k + 1) % N], w = (a + c) * 0.5 - at(b, bp, bq, 0); face(b, a + UP * (b.low - 0.2), c + UP * (b.low - 0.2), c + UP * 1.05, a + UP * 1.05, TRIM, w); face(b, a + UP * 1.05, c + UP * 1.05, c + UP * 2.15, a + UP * 2.15, glass(b, 900 + k), w); face(b, a + UP * 2.15, c + UP * 2.15, c + UP * 2.6, a + UP * 2.6, TRIM, w); const V3 t[3] = {o[k], o[(k + 1) % N], ap}; poly(b, t, 3, rf, UP + w); } }
    { const double h = 15.0, r = 0.09; box(b, fp - r, fp + r, fq - r, fq + r, b.low - 0.3, h, TRIM, TRIM); const V3 d = normalize(b.p * 0.6 + b.q * -0.8), c = at(b, fp, fq, h - 1.75) + d * r, side = cross(d, UP);      // the flag, 48 stars then, 1.6 by 2.7 m
      for (int i = 0; i < 13; i++) { const double y0 = 1.6 * i / 13, y1 = 1.6 * (i + 1) / 13, x0 = i >= 6 ? 1.1 : 0; for (int k = 0; k < 3; k++) { const double a = x0 + (2.7 - x0) * k / 3, e = x0 + (2.7 - x0) * (k + 1) / 3; auto F = [&](double x, double y) { return c + d * x + UP * (y - 0.10 * x) + side * (0.16 * m_sin(x * 2.4)); }; face(b, F(a, y0), F(e, y0), F(e, y1), F(a, y1), i % 2 ? rgb(0.86, 0.85, 0.82) : rgb(0.62, 0.10, 0.13), side); } }
      auto F = [&](double x, double y) { return c + d * x + UP * (y - 0.10 * x) + side * (0.16 * m_sin(x * 2.4)); }; for (int k = 0; k < 2; k++) face(b, F(0.55 * k, 1.6 * 6 / 13), F(0.55 * (k + 1), 1.6 * 6 / 13), F(0.55 * (k + 1), 1.6), F(0.55 * k, 1.6), rgb(0.13, 0.17, 0.33), side); }
}
}   // namespace

int camps_from(double z) { int lo = 0, hi = NCAMPS; while (lo < hi) { const int m = (lo + hi) / 2; if (CAMPS[m].z < z) lo = m + 1; else hi = m; } return lo; }
void camp_axes(int turn, V3& p, V3& q) { const V3 n = {0.0088866, 0, -0.9999605}, e = {0.9999605, 0, 0.0088866}; p = turn ? e : n; q = turn ? n : e; }
void camp_building(MeshBuilder& mb, V3 c, const CampRec& r, int i, double low, int detail, bool snow) {
    Bld b = {&mb, c, {}, {}, detail, i + 1, snow, m_min(low, 0.0)}; camp_axes(r.turn, b.p, b.q); double d[16]; for (int k = 0; k < r.n && k < 16; k++) d[k] = CAMP_DIMS[r.first + k] / 10.0; const double hp = r.hp / 10.0, hq = r.hq / 10.0;
    switch (r.kind) {
    case CAMP_BARRACKS: hplan(b, 15.5, 21.3, 5.03, 5.03, 0, d[0] < 0 ? -1 : 1, true); break;                                         // which side its walk is on
    case CAMP_DISPENSARY: hplan(b, d[0], d[1], d[2], m_min(d[3], d[2]), d[4], d[5] < 0 ? -1 : 1, false); break;                       // the wings' half length, their lines, half width; the bar's half width and line; its front
    case CAMP_MESS: { Bld one = b; one.room = 1; mess(one, d, d[5], d[6], d[7], d[8], d[9]); } break;                                                                 // five lines; from, to, the short one from; the kitchen from, to
    case CAMP_GABLE: simple(b, d[0] > 0 ? 1 : 0, d[0] > 0 ? hq : hp, d[0] > 0 ? hp : hq, d[1], d[2], d[3] > 0 ? BOARDS : SHINGLE, d[3] > 1 ? TAR : ASPHALT, true); break;      // its ridge along q?; eaves, slope; its walls and roof
    case CAMP_DRILL: { Bld one = b; one.room = 1; drill(one, d[0], d[1], d[2], d[3], d[4]); } break;                                                                  // half length, half width; the lean-to from, to, how deep
    case CAMP_HALL: hall(b, d[0], d[1] < 0 ? -1 : 1, d[2] > 0 ? "CAMP MOFFETT" : ""); break;                                          // the front's line and way; its name
    case CAMP_BOILER: boiler(b, hp, hq, d); break;                                                                                   // the three stacks' places
    case CAMP_ARCH: { Bld one = b; one.room = 1; arched(one, hp, hq); } break;
    case CAMP_SHED: shed(b, hp, hq, d[0], d[1]); break;                                                                              // the corner cut off it
    case CAMP_STORE: store(b, hp, hq); break;
    case CAMP_VENTS: vents(b, hq, hp); break;
    case CAMP_RING: ring(b, hp, hq, d[0]); break;                                                                                    // how deep its ranges are
    case CAMP_FLAT: { const Rows R = {1, {1.1, 0}, {2.5, 0}, 1.6}; flat(b, hp, hq, d[0], SHINGLE, d[1] > 0 ? TAR : GRAVEL, d[0] > 2.8 ? &R : nullptr, 4.0); break; }      // height; tarred?
    case CAMP_GATE: gate(b, hp, hq, d[0], d[1], d[2], d[3]); break;
    }
}
// The perimeter fence ran where the photograph of 1946 shows a thin line at an even distance from Buckley Road and the railroad, a beaten path inside it. Its
// kind is ASSUMED, the usual one of the war years: chain link seven feet high on steel posts ten feet apart, three strands of barbed wire on arms leaning outward.
void camp_fence(MeshBuilder& mb, V3 p, V3 q, bool detail) {
    const V3 d = normalize(V3{q.x - p.x, 0, q.z - p.z}), out = {-d.z, 0, d.x}; const double H = 2.13; const Col steel = rgb(0.57, 0.585, 0.58);
    mb.quad(p + UP * 0.05, q + UP * 0.05, q + UP * H, p + UP * H, rgb(0.60, 0.61, 0.60, 0.21), true);
    const V3 arm = out * 0.30 + UP * 0.30; mb.quad(p + UP * H, q + UP * H, q + UP * H + arm, p + UP * H + arm, rgb(0.50, 0.50, 0.49, 0.13), true);
    if (!detail) return;
    mb.quad(p + UP * (H - 0.03), q + UP * (H - 0.03), q + UP * (H + 0.03), p + UP * (H + 0.03), steel);                                                          // the top rail
    const double r = 0.036; const V3 a = d * r, o = out * r, h = UP * (H + 0.05), g = UP * -0.25;                                                               // the post and its arm
    mb.quad(p + a - o + g, p - a - o + g, p - a - o + h, p + a - o + h, scale(steel, 0.92)); mb.quad(p + a + o + g, p + a - o + g, p + a - o + h, p + a + o + h, scale(steel, 0.86));
    mb.quad(p - a + o + g, p + a + o + g, p + a + o + h, p - a + o + h, scale(steel, 0.92)); mb.quad(p - a - o + g, p - a + o + g, p - a + o + h, p - a - o + h, scale(steel, 0.86));
    mb.quad(p - a + h, p + a + h, p + a + UP * H + arm, p - a + UP * H + arm, scale(steel, 0.86));
}
// The camps as one of the landmarks (its name board, its record in data/prominent.json): the buildings themselves are camp_building's, drawn with each stretch of the line.
void navy_camps_model(MeshBuilder&, const SkyTier&, const SkyModel&, V3, bool, double) {}
// The boiler houses' stacks, told to the smoke for the camps as one landmark: they are drawn section by section with the line, and a section tells nothing (0.3.47; the owner, 31 December 2026: "smokestakes at great
// lake navy base not blowing smoke"). c: the building's middle at its ground's level, from the landmark's place
void camp_smoke(V3 c, const CampRec& r) {
    if (r.kind != CAMP_BOILER) return;
    Bld b = {nullptr, c, {}, {}, 0, 0, false, 0}; camp_axes(r.turn, b.p, b.q); const short* d = CAMP_DIMS + r.first;
    for (int k = 0; k < 3; k++) smoke_from(at(b, d[2 * k] / 10.0, d[2 * k + 1] / 10.0, STACK[k][2]), STACK[k][1], SMOKE_POWER);
}
