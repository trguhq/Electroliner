// A dairy farm's buildings as they stood about Milwaukee in 1950. The place, length and width of each are the photograph's; the forms are the
// usual ones of the district and ASSUMED: a barn of about 1890 to 1930 with its stable behind a low stone wall with a row of small windows, boarded above it,
// a gambrel roof (or a plain steep one) with a hood over the hay door in one end and ventilators along the ridge, a bank of earth up to the
// threshing floor's doors in one side; a stave silo with a domed cap by it. Walls, windows and doors are laid edge to edge, not one on another.
#include "farm.h"

namespace {
const V3 UP = {0, 1, 0};
struct Frame3 { MeshBuilder* mb; V3 c, e, n; };                           // the building's middle, along its length, and across it
V3 at(const Frame3& f, double l, double w, double y) { return f.c + f.e * l + f.n * w + UP * y; }
void face(const Frame3& f, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {    // a flat face looking along `want` (two corners may be one)
    V3 n = cross(c - a, d - b); if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n); MeshBuilder& mb = *f.mb; const u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.tri(i, i + 1, i + 2);
    if (length(d - a) > 1e-6) { mb.vert(d, n, col); mb.tri(i, i + 2, i + 3); }
}
Col tint(Col c, double k) { return scale(c, k); }
struct Paint { Col wall, trim, roof, stone; };
Paint paint(int seed, bool snow) {
    const double u = hash2(seed, 1), r = hash2(seed, 2); Paint p;
    p.wall = u < 0.58 ? rgb(0.47, 0.17, 0.13) : u < 0.86 ? rgb(0.80, 0.79, 0.74) : rgb(0.50, 0.47, 0.42);      // red, white, or the bare boards weathered
    p.trim = u < 0.58 ? rgb(0.80, 0.78, 0.73) : u < 0.86 ? rgb(0.66, 0.66, 0.62) : rgb(0.56, 0.53, 0.48);
    p.roof = r < 0.45 ? rgb(0.42, 0.39, 0.35) : r < 0.70 ? rgb(0.27, 0.28, 0.27) : r < 0.85 ? rgb(0.27, 0.35, 0.29) : rgb(0.60, 0.61, 0.61);
    p.stone = hash2(seed, 3) < 0.6 ? rgb(0.55, 0.52, 0.46) : rgb(0.62, 0.61, 0.58);
    if (snow) p.roof = rgb(0.84, 0.86, 0.90);
    return p;
}
Col pane(int seed, int k) { Col c = rgb(0.13, 0.15, 0.17); if (hash2(seed * 7 + 5, k) < 0.55) c.a = (u8)(70 + 90 * hash2(seed, k + 40)); return c; }      // (some lit after dark: at the milking)
// a wall from corner to corner, y0 to y1, looking along `out`, in panels each a shade of its own; with `win` a row of windows, wy0 to wy1
void wall(const Frame3& f, V3 a, V3 b, double y0, double y1, Col col, V3 out, double panel, double shade, int seed, bool win = false, double wy0 = 0, double wy1 = 0, double ww = 0.9) {
    const V3 d = b - a; const double l = length(d); const int n = (int)m_max(1, m_floor(l / panel + 0.5)); const V3 t = d * (1 / l), s = d * (1.0 / n);
    for (int k = 0; k < n; k++) {
        const V3 p = a + s * k, q = p + s; const Col c = tint(col, 1 - shade + 2 * shade * hash2(seed + 31, k));
        auto quad = [&](V3 u, V3 v, double h0, double h1, Col cc) { face(f, u + UP * h0, v + UP * h0, v + UP * h1, u + UP * h1, cc, out); };
        if (!win) { quad(p, q, y0, y1, c); continue; }
        const V3 m0 = (p + q) * 0.5 - t * (ww / 2), m1 = m0 + t * ww;      // the wall either side of the window, under it and over it
        quad(p, m0, y0, y1, c); quad(m1, q, y0, y1, c); quad(m0, m1, y0, wy0, c); quad(m0, m1, wy1, y1, c); quad(m0, m1, wy0, wy1, pane(seed, k));
    }
}
// the outline of an end and of the roof over it: across from the middle, and up. n points from one eave over the ridge to the other
struct Outline { double w[7], y[7]; int n; };
Outline outline(double half, double eave, bool gambrel, double rise) {
    Outline o; const double lap = 0.42;
    if (gambrel) { const double by = eave + rise * 0.63, bw = half * 0.57, ey = eave - 0.30, k[5] = {-half - lap, -bw, 0, bw, half + lap}, h[5] = {ey, by, eave + rise, by, ey}; o.n = 5; for (int i = 0; i < 5; i++) o.w[i] = k[i], o.y[i] = h[i]; }
    else { const double ey = eave - rise * lap / half, k[3] = {-half - lap, 0, half + lap}, h[3] = {ey, eave + rise, ey}; o.n = 3; for (int i = 0; i < 3; i++) o.w[i] = k[i], o.y[i] = h[i]; }
    return o;
}
double under(const Outline& o, double w) { for (int i = 0; i + 1 < o.n; i++) if (w <= o.w[i + 1]) return o.y[i] + (o.y[i + 1] - o.y[i]) * (w - o.w[i]) / (o.w[i + 1] - o.w[i]); return o.y[o.n - 1]; }
void roof(const Frame3& f, const Outline& o, double half, double over, Col col, bool close, int seed) {
    const int n = close ? (int)m_max(1, m_floor(half * 2 / 4.5 + 0.5)) : 1;
    for (int i = 0; i + 1 < o.n; i++) {
        const V3 up = normalize(V3{0, 0, 0} + UP * (o.w[i + 1] - o.w[i]) + f.n * (o.y[i] - o.y[i + 1])); const double L = half + over;
        for (int k = 0; k < n; k++) { const double a = -L + 2 * L * k / n, b = -L + 2 * L * (k + 1) / n; face(f, at(f, a, o.w[i], o.y[i]), at(f, b, o.w[i], o.y[i]), at(f, b, o.w[i + 1], o.y[i + 1]), at(f, a, o.w[i + 1], o.y[i + 1]), tint(col, (i * 2 < o.n - 1 ? 0.97 : 1.0) * (0.965 + 0.07 * hash2(seed + 90 + i, k))), up); }
    }
    if (!close) return;
    // its thickness at the eaves and up the ends
    for (int s = -1; s <= 1; s += 2) { const int i = s < 0 ? 0 : o.n - 1; const double L = half + over; face(f, at(f, -L, o.w[i], o.y[i]), at(f, L, o.w[i], o.y[i]), at(f, L, o.w[i], o.y[i] - 0.16), at(f, -L, o.w[i], o.y[i] - 0.16), tint(col, 0.7), f.n * s);
        for (int j = 0; j + 1 < o.n; j++) face(f, at(f, s * L, o.w[j], o.y[j]), at(f, s * L, o.w[j + 1], o.y[j + 1]), at(f, s * L, o.w[j + 1], o.y[j + 1] - 0.18), at(f, s * L, o.w[j], o.y[j] - 0.18), tint(col, 0.75), f.e * s); }
}
// the boarded end over the wall's top y0, under the roof: upright boards, each reaching the roof
void gable(const Frame3& f, const Outline& o, double l, double half, double y0, Col col, int s, bool close, int seed) {
    double cut[24]; int n = 0; const int panels = close ? (int)m_max(4, m_floor(half * 2 / 1.5 + 0.5)) : 1;
    for (int k = 0; k <= panels; k++) cut[n++] = -half + 2 * half * k / panels;
    for (int i = 1; i + 1 < o.n; i++) { int at_ = n++; while (at_ > 0 && cut[at_ - 1] > o.w[i]) { cut[at_] = cut[at_ - 1]; at_--; } cut[at_] = o.w[i]; }
    for (int k = 0; k + 1 < n; k++) if (cut[k + 1] - cut[k] > 1e-3) face(f, at(f, l, cut[k], y0), at(f, l, cut[k + 1], y0), at(f, l, cut[k + 1], under(o, cut[k + 1]) - 0.02), at(f, l, cut[k], under(o, cut[k]) - 0.02), tint(col, 0.955 + 0.09 * hash2(seed + 70, k)), f.e * s);
}
// a sliding or hung door standing a hand's breadth clear of the wall: a frame of the trim's colour round its boards
void door(const Frame3& f, V3 c, V3 t, V3 out, double w, double h, Col boards, Col trim) {
    const V3 o = c + out * 0.10; const double b = 0.16; auto q = [&](double x0, double x1, double y0, double y1, Col cl) { face(f, o + t * x0 + UP * y0, o + t * x1 + UP * y0, o + t * x1 + UP * y1, o + t * x0 + UP * y1, cl, out); };
    q(-w / 2, -w / 2 + b, 0, h, trim); q(w / 2 - b, w / 2, 0, h, trim); q(-w / 2 + b, w / 2 - b, 0, b, trim); q(-w / 2 + b, w / 2 - b, h - b, h, trim); q(-w / 2 + b, w / 2 - b, b, h - b, boards);
    for (int s = -1; s <= 1; s += 2) face(f, o + t * (s * w / 2), o + t * (s * w / 2) - out * 0.10, o + t * (s * w / 2) - out * 0.10 + UP * h, o + t * (s * w / 2) + UP * h, trim, t * s);
    face(f, o - t * (w / 2) + UP * h, o + t * (w / 2) + UP * h, o + t * (w / 2) + UP * h - out * 0.10, o - t * (w / 2) + UP * h - out * 0.10, trim, UP);
}
void barn(const Frame3& f, double L, double W, double low, bool close, const Paint& p, int seed) {
    const double hl = L / 2, hw = W / 2, stable = 2.45, eave = 5.0 + 0.5 * hash2(seed, 5); const bool gambrel = hash2(seed, 6) < 0.78; const double rise = gambrel ? W * 0.43 : W * 0.40; const Outline o = outline(hw, eave, gambrel, rise);
    const V3 A = at(f, -hl, -hw, 0), B = at(f, hl, -hw, 0), C = at(f, hl, hw, 0), D = at(f, -hl, hw, 0); const V3 side[4][3] = {{A, B, f.n * -1.0}, {C, D, f.n}, {B, C, f.e}, {D, A, f.e * -1.0}};
    const int bank = hash2(seed, 7) < 0.5 ? 0 : 1;                       // the side the earth is banked up on
    for (int k = 0; k < 4; k++) {
        wall(f, side[k][0], side[k][1], low - 0.35, stable, p.stone, side[k][2], close ? 2.6 : 1e9, close ? 0.045 : 0, seed + k, close && k != bank, 1.15, 1.85);
        if (k < 2) wall(f, side[k][0], side[k][1], stable, under(o, hw) - 0.02, p.wall, side[k][2], close ? 1.7 : 1e9, close ? 0.045 : 0, seed + 10 + k);
        else gable(f, o, k == 2 ? hl : -hl, hw, stable, p.wall, k == 2 ? 1 : -1, close, seed + k);
    }
    roof(f, o, hl, 0.45, p.roof, close, seed);
    if (!close) return;
    const int s = hash2(seed, 8) < 0.5 ? 1 : -1; const V3 out = f.e * s, t = f.n; const double ridge = o.y[o.n / 2];
    // the end with the hay door high in the gable, under a hood that runs the ridge out over it, and the cattle's door below
    door(f, at(f, s * hl, 0, eave + 0.35), t, out, 2.7, m_min(2.9, ridge - eave - 2.0), tint(p.wall, 0.82), p.trim); door(f, at(f, s * hl, 0, 0.02), t, out, 2.3, 2.2, tint(p.wall, 0.74), p.trim);
    { const double L0 = s * (hl + 0.45), L1 = s * (hl + 2.0), w = m_min(1.5, hw * 0.3), y = under(o, w); const V3 tip = at(f, L1, 0, ridge);
      face(f, at(f, L0, -w, y), at(f, L0, 0, ridge), tip, tip, p.roof, UP - f.n); face(f, at(f, L0, w, y), at(f, L0, 0, ridge), tip, tip, p.roof, UP + f.n); face(f, at(f, L0, -w, y), at(f, L0, w, y), tip, tip, tint(p.wall, 0.6), UP * -1.0 + out * 0.3); }
    // the bank up to the threshing floor, and its pair of doors
    { const V3 n = f.n * (bank ? 1.0 : -1.0); const double x = hl * (0.5 * hash2(seed, 9) - 0.25), w = 2.6, run = 7.5; const Col earth = rgb(0.42, 0.43, 0.24), stone = tint(p.stone, 0.92); auto P = [&](double l, double u, double y) { return f.c + f.e * (x + l) + n * (hw + u) + UP * y; };
      face(f, P(-w, 0, stable), P(w, 0, stable), P(w, 1.4, stable), P(-w, 1.4, stable), tint(earth, 0.95), UP); face(f, P(-w, 1.4, stable), P(w, 1.4, stable), P(w + 1.2, run, low - 0.25), P(-w - 1.2, run, low - 0.25), earth, UP);
      for (int k = -1; k <= 1; k += 2) { face(f, P(k * w, 0, low - 0.35), P(k * w, 1.4, low - 0.35), P(k * w, 1.4, stable), P(k * w, 0, stable), stone, f.e * k); face(f, P(k * w, 1.4, stable), P(k * w, 1.4, low - 0.35), P(k * (w + 1.2), run, low - 0.25), P(k * (w + 1.2), run, low - 0.25), tint(earth, 0.88), f.e * k + UP * 0.4); }
      for (int k = -1; k <= 1; k += 2) door(f, P(k * 1.1, 0, stable + 0.03), f.e, n, 2.15, m_min(3.0, under(o, hw) - stable - 0.25), tint(p.wall, 0.86), p.trim); }
    // ventilators along the ridge
    const int nv = L > 24 ? 3 : L > 18 ? 2 : 1; const Col tin = rgb(0.63, 0.65, 0.66);
    for (int i = 0; i < nv; i++) {
        const V3 c = at(f, L * ((i + 1.0) / (nv + 1) - 0.5), 0, ridge - 0.25);
        for (int k = 0; k < 6; k++) { const double a0 = PI / 3 * k, a1 = a0 + PI / 3; const V3 u = V3{m_cos(a0), 0, m_sin(a0)}, v = V3{m_cos(a1), 0, m_sin(a1)}, m = u + v; face(f, c + u * 0.36, c + v * 0.36, c + v * 0.36 + UP * 1.15, c + u * 0.36 + UP * 1.15, tint(tin, 0.92), m); face(f, c + u * 0.62 + UP * 1.05, c + v * 0.62 + UP * 1.05, c + UP * 1.75, c + UP * 1.75, tin, m + UP); }
    }
}
void shed(const Frame3& f, double L, double W, double low, bool close, const Paint& p, int seed) {
    const double hl = L / 2, hw = W / 2, eave = 2.3 + (W > 7 ? 0.7 : 0.15) + 0.3 * hash2(seed, 15); const Outline o = outline(hw, eave, false, W * (0.27 + 0.10 * hash2(seed, 16))); const Col c = hash2(seed, 17) < 0.25 ? rgb(0.52, 0.49, 0.44) : p.wall;
    const V3 A = at(f, -hl, -hw, 0), B = at(f, hl, -hw, 0), C = at(f, hl, hw, 0), D = at(f, -hl, hw, 0); const V3 side[4][3] = {{A, B, f.n * -1.0}, {C, D, f.n}, {B, C, f.e}, {D, A, f.e * -1.0}};
    for (int k = 0; k < 4; k++) {
        const bool lng = k < 2; const double top = lng ? under(o, hw) - 0.02 : eave - 0.35;
        wall(f, side[k][0], side[k][1], low - 0.3, 0.25, p.stone, side[k][2], 1e9, 0, seed); wall(f, side[k][0], side[k][1], 0.25, top, c, side[k][2], close ? 2.9 : 1e9, close ? 0.04 : 0, seed + 20 + k, close && k == 0, 1.05, 1.75, 0.8);
        if (!lng) gable(f, o, k == 2 ? hl : -hl, hw, top, c, k == 2 ? 1 : -1, close, seed + k);
    }
    roof(f, o, hl, 0.3, p.roof, close, seed + 3);
    if (!close) return;
    const int s = hash2(seed, 18) < 0.5 ? 1 : -1; door(f, at(f, s * hl, 0, 0.27), f.n, f.e * s, m_min(2.8, W * 0.55), m_min(2.3, eave - 0.45), tint(c, 0.8), p.trim);
    if (L > 13) for (int k = 0; k < 2; k++) door(f, at(f, L * (0.28 * k - 0.14), hw, 0.27), f.e, f.n, 2.5, eave - 0.75, tint(c, 0.78), p.trim);
}
void silo(const Frame3& f, double r, double low, bool close, int seed) {
    const double H = 10.0 + 3.2 * hash2(seed, 21); const Col c = hash2(seed, 22) < 0.78 ? rgb(0.65, 0.64, 0.60) : rgb(0.47, 0.29, 0.21), cap = hash2(seed, 23) < 0.6 ? rgb(0.61, 0.63, 0.64) : tint(c, 0.9); const int N = close ? 14 : 8, R = close ? 8 : 1;
    MeshBuilder& mb = *f.mb; auto band = [&](double r0, double y0, double r1, double y1, Col cl) {      // (its light runs smoothly round it)
        const double s = m_sqrt((r1 - r0) * (r1 - r0) + (y1 - y0) * (y1 - y0)), nh = (y1 - y0) / s, nv = (r0 - r1) / s; const u32 v = (u32)mb.v.n;
        for (int k = 0; k <= N; k++) { const double a = 2 * PI * k / N; const V3 o = {m_cos(a), 0, m_sin(a)}; mb.vert(f.c + o * r0 + UP * y0, o * nh + UP * nv, cl); mb.vert(f.c + o * r1 + UP * y1, o * nh + UP * nv, cl); }
        for (int k = 0; k < N; k++) { const u32 i = v + (u32)k * 2; mb.tri(i, i + 1, i + 2); mb.tri(i + 2, i + 1, i + 3); }
    };
    for (int i = 0; i < R; i++) band(r, i ? H * i / R : low - 0.35, r, H * (i + 1) / R, tint(c, 0.96 + 0.08 * hash2(seed + 60, i)));
    band(r + 0.10, H - 0.05, r * 0.80, H + r * 0.55, cap); band(r * 0.80, H + r * 0.55, r * 0.40, H + r * 0.84, tint(cap, 1.03)); band(r * 0.40, H + r * 0.84, 0.02, H + r * 0.92, tint(cap, 1.05));
    if (!close) return;
    const V3 o = f.n, t = f.e; const double w = 0.45, d = 0.62; const Col ch = tint(c, 0.86); auto P = [&](double a, double b, double y) { return f.c + o * (r * 0.97 + b) + t * a + UP * y; };      // the chute down its side
    face(f, P(-w, d, 0.6), P(w, d, 0.6), P(w, d, H - 0.4), P(-w, d, H - 0.4), ch, o); for (int s = -1; s <= 1; s += 2) face(f, P(s * w, 0, 0.6), P(s * w, d, 0.6), P(s * w, d, H - 0.4), P(s * w, 0, H - 0.4), tint(ch, 0.9), t * s); face(f, P(-w, 0, H - 0.2), P(w, 0, H - 0.2), P(w, d, H - 0.4), P(-w, d, H - 0.4), tint(ch, 0.95), UP);
}
// One of the country estates' long houses (a farmhouse is drawn as the scene's other houses are): brick, brick painted white, or stone, two storeys under a steep
// slate roof, its windows in rows one over the other, a chimney at each end and between. ASSUMED, but for its place, length and width.
void manor(const Frame3& f, double L, double W, double low, bool close, int seed, bool snow) {
    const double hl = L / 2, hw = W / 2, u = hash2(seed, 31), eave = 6.3; const Outline o = outline(hw, eave, false, m_min(W * 0.46, 5.4));
    const Col brick = u < 0.40 ? rgb(0.47, 0.27, 0.21) : u < 0.75 ? rgb(0.79, 0.77, 0.71) : rgb(0.60, 0.56, 0.48), trim = rgb(0.84, 0.83, 0.78), slate = snow ? rgb(0.84, 0.86, 0.90) : hash2(seed, 32) < 0.6 ? rgb(0.28, 0.30, 0.33) : rgb(0.37, 0.32, 0.29);
    const V3 A = at(f, -hl, -hw, 0), B = at(f, hl, -hw, 0), C = at(f, hl, hw, 0), D = at(f, -hl, hw, 0); const V3 side[4][3] = {{A, B, f.n * -1.0}, {C, D, f.n}, {B, C, f.e}, {D, A, f.e * -1.0}};
    for (int k = 0; k < 4; k++) {
        const double top = k < 2 ? under(o, hw) - 0.02 : eave - 0.35, panel = close ? 3.1 : 1e9, shade = close ? 0.02 : 0;
        wall(f, side[k][0], side[k][1], low - 0.3, 0.45, tint(brick, 0.75), side[k][2], 1e9, 0, seed); wall(f, side[k][0], side[k][1], 0.45, 3.45, brick, side[k][2], panel, shade, seed + 40 + k, close, 1.25, 2.85, 1.15);
        wall(f, side[k][0], side[k][1], 3.45, top, brick, side[k][2], panel, shade, seed + 50 + k, close, 4.15, 5.55, 1.15);
        if (k >= 2) gable(f, o, k == 2 ? hl : -hl, hw, top, brick, k == 2 ? 1 : -1, false, seed);
    }
    roof(f, o, hl, 0.25, slate, close, seed + 3);
    const double ridge = o.y[1]; const int n = L > 30 ? 4 : L > 22 ? 3 : 2;
    for (int i = 0; i < n; i++) {                                        // the chimneys, through the ridge
        const double c = -(hl - 0.9) + (L - 1.8) * i / (n - 1), a = 0.45, b = 0.8, y0 = ridge - 1.4, y1 = ridge + 1.35; auto P = [&](double s, double t, double y) { return at(f, c + s * a, t * b, y); }; const Col cb = tint(u < 0.75 ? rgb(0.47, 0.27, 0.21) : brick, 0.92);
        for (int s = -1; s <= 1; s += 2) { face(f, P(s, -1, y0), P(s, 1, y0), P(s, 1, y1), P(s, -1, y1), cb, f.e * s); face(f, P(-1, s, y0), P(1, s, y0), P(1, s, y1), P(-1, s, y1), tint(cb, 0.93), f.n * s); }
        face(f, P(-1, -1, y1), P(1, -1, y1), P(1, 1, y1), P(-1, 1, y1), tint(cb, 0.6), UP);
    }
    if (!close) return;
    // the door in the middle of the front, on a step, under a flat hood
    const double s = hash2(seed, 33) < 0.5 ? -1 : 1; const V3 out = f.n * s; door(f, at(f, 0, s * hw, 0.47), f.e, out, 1.5, 2.45, rgb(0.17, 0.23, 0.19), trim);
    auto Q = [&](double x, double w, double y) { return at(f, x, s * (hw + w), y); };
    for (int k = 0; k < 2; k++) { const double x = k ? 1.35 : 1.6, w = k ? 1.1 : 1.3, y0 = k ? 3.05 : low - 0.3, y1 = k ? 3.27 : 0.42; const Col c = k ? trim : rgb(0.58, 0.56, 0.52);
        face(f, Q(-x, w, y0), Q(x, w, y0), Q(x, w, y1), Q(-x, w, y1), c, out); face(f, Q(-x, 0, y1), Q(x, 0, y1), Q(x, w, y1), Q(-x, w, y1), c, UP); face(f, Q(-x, 0, y0), Q(x, 0, y0), Q(x, w, y0), Q(-x, w, y0), tint(c, 0.7), UP * -1.0);
        for (int e = -1; e <= 1; e += 2) face(f, Q(e * x, 0, y0), Q(e * x, w, y0), Q(e * x, w, y1), Q(e * x, 0, y1), tint(c, 0.92), f.e * e); }
}
// A florist's glasshouse, one bay of it: a low wall, glass from it to the gutter and over the roof in panes between white bars. A bay with another on its side has
// their gutter in common. ASSUMED, but for its outline and the way its ridge runs.
void glasshouse(const Frame3& f, double L, double W, double low, bool close, int side) {
    const double hl = L / 2, hw = W / 2, sill = 0.7, eave = 1.95, rise = hw * 0.56, t0 = 0.10 / hw, t1 = 1 - 0.13 / hw; const Col white = rgb(0.86, 0.87, 0.84), stone = rgb(0.60, 0.57, 0.52);
    const int n = close ? (int)m_max(1, m_floor(L / 2.6 + 0.5)) : 1; auto pane = [&](int k) { return tint(rgb(0.67, 0.75, 0.76), 0.93 + 0.14 * hash2(k + 7, (int)(L * 4))); };
    for (int s = -1; s <= 1; s += 2) {
        const V3 up = normalize(UP * hw + f.n * (s * rise)), out = f.n * s; auto R = [&](double l, double t) { return at(f, l, s * hw * (1 - t), eave + rise * t); }; auto S = [&](double l, double y) { return at(f, l, s * hw, y); };
        const bool joined = side & (s < 0 ? 1 : 2);
        for (int k = 0; k < n; k++) {
            const double a = -hl + L * k / n, b = -hl + L * (k + 1) / n, m = close ? a + 0.13 : a; const Col g = pane(k * 2 + (s > 0));
            if (close) { face(f, R(a, t0), R(m, t0), R(m, t1), R(a, t1), white, up); face(f, R(a, 0), R(b, 0), R(b, t0), R(a, t0), white, up); face(f, R(a, t1), R(b, t1), R(b, 1), R(a, 1), white, up); }
            face(f, R(m, close ? t0 : 0), R(b, close ? t0 : 0), R(b, close ? t1 : 1), R(m, close ? t1 : 1), g, up);
            if (joined) { face(f, S(a, eave - 0.6), S(b, eave - 0.6), S(b, eave), S(a, eave), white, out); continue; }      // (the ground is never quite level from bay to bay)
            if (close) face(f, S(a, sill), S(m, sill), S(m, eave), S(a, eave), white, out);
            face(f, S(m, sill), S(b, sill), S(b, eave), S(m, eave), tint(g, 0.94), out); face(f, S(a, low - 0.3), S(b, low - 0.3), S(b, sill), S(a, sill), stone, out);
        }
        const double e = s * hl; const V3 along = f.e * s; auto E = [&](double w, double y) { return at(f, e, w, y); };
        face(f, E(-hw, low - 0.3), E(hw, low - 0.3), E(hw, sill), E(-hw, sill), stone, along); face(f, E(-hw, sill), E(hw, sill), E(hw, eave), E(-hw, eave), tint(pane(91 + s), 0.95), along);
        face(f, E(-hw, eave), E(hw, eave), E(0, eave + rise), E(0, eave + rise), tint(pane(95 + s), 0.98), along);
        if (close) door(f, at(f, e, 0, 0.05), f.n, along, 1.0, 1.85, tint(white, 0.88), white);
    }
}
}

Farm farm_at(int i) { const FarmRec& r = FARMS[i]; const double a = r.way * (PI / 18000); return Farm{r.x, r.z, m_cos(a), m_sin(a), r.len * 0.25, r.wid * 0.25, r.kind, r.seed}; }
int farms_from(double z) { int a = 0, b = NFARMS; while (a < b) { const int m = (a + b) / 2; if (FARMS[m].z < z) a = m + 1; else b = m; } return a; }
void farm_building(MeshBuilder& mb, V3 c, const Farm& r, double low, bool close, bool snow) {
    const Frame3 f = {&mb, c, V3{r.ex, 0, r.ez}, V3{-r.ez, 0, r.ex}}; const Paint p = paint(r.seed, snow); const int seed = r.seed * 251 + (int)m_floor(m_abs(r.x) * 3 + m_abs(r.z)) % 251;
    if (r.kind == FARM_BARN) barn(f, r.len, r.wid, low, close, p, seed); else if (r.kind == FARM_SHED) shed(f, r.len, r.wid, low, close, p, seed); else if (r.kind == FARM_SILO) silo(f, r.wid / 2, low, close, seed); else if (r.kind == FARM_HOUSE) manor(f, r.len, r.wid, low, close, seed, snow); else if (r.kind == FARM_GLASS) glasshouse(f, r.len, r.wid, low, close, r.seed);
}
bool farm_clears(double x, double z, double reach) {
    int a = 0, b = NFARM_WHOLE; while (a < b) { const int m = (a + b) / 2; if (FARM_WHOLE[m][1] < z - 120) a = m + 1; else b = m; }      // (they too lie from the north down; none reaches further than 120 m)
    for (int i = a; i < NFARM_WHOLE && FARM_WHOLE[i][1] < z + 120; i++) { const double dx = x - FARM_WHOLE[i][0], dz = z - FARM_WHOLE[i][1], r = FARM_WHOLE[i][2]; if (dx * dx + dz * dz < r * r) return true; }
    for (int i = farms_from(z - 60); i < NFARMS && FARMS[i].z < z + 60; i++) {
        if (FARMS[i].kind == FARM_TREE || m_abs(x - FARMS[i].x) > 60) continue;
        const Farm f = farm_at(i); const double dx = x - f.x, dz = z - f.z;
        const double u = m_abs(dx * f.ex + dz * f.ez) - f.len / 2, v = m_abs(-dx * f.ez + dz * f.ex) - f.wid / 2; if (m_max(u, v) < reach) return true;
    }
    return false;
}
