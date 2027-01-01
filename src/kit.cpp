// The building kit's drawer (kit.h).
#include "kit.h"
#include "lettering.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S; int FINE = KIT_NEAR, SEED = 0; const u8 (*PAL)[3] = nullptr; double FOOT = 0;
V3 P(double x, double z, double y) { return C + E * x + S * z + UP * y; }
V3 H(double dx, double dz) { return E * dx + S * dz; }
Col pal(int i) { return Col{PAL[i][0], PAL[i][1], PAL[i][2], 255}; }
Col lamp(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// ---- faces ----
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, double nl = 1) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want, double nl = 1) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
void box(MeshBuilder& mb, double x0, double x1, double z0, double z1, double y0, double y1, Col c, Col top, double nl = 1) {
    face(mb, P(x0, z0, y0), P(x1, z0, y0), P(x1, z0, y1), P(x0, z0, y1), c, S * -1.0, nl);
    face(mb, P(x0, z1, y0), P(x1, z1, y0), P(x1, z1, y1), P(x0, z1, y1), c, S, nl);
    face(mb, P(x0, z0, y0), P(x0, z1, y0), P(x0, z1, y1), P(x0, z0, y1), c, E * -1.0, nl);
    face(mb, P(x1, z0, y0), P(x1, z1, y0), P(x1, z1, y1), P(x1, z0, y1), c, E, nl);
    face(mb, P(x0, z0, y1), P(x1, z0, y1), P(x1, z1, y1), P(x0, z1, y1), top, UP, nl);
}
// an upright frustum of `sides` faces round (x, z): r0 to its corners at y0, r1 at y1 (nothing: a cone); its top closed if asked
void drum(MeshBuilder& mb, double x, double z, double r0, double r1, int sides, double y0, double y1, Col c, bool cap, double turn = 0, Col top = Col{0, 0, 0, 0}) {
    for (int k = 0; k < sides; k++) {
        const double a = turn + 2 * PI * k / sides, b = turn + 2 * PI * (k + 1) / sides;
        const double ax = m_cos(a), az = m_sin(a), bx = m_cos(b), bz = m_sin(b);
        const V3 want = H(ax + bx, az + bz) + UP * (r0 > r1 ? 0.3 : 0.0);
        if (r1 > 0.02) face(mb, P(x + r0 * ax, z + r0 * az, y0), P(x + r0 * bx, z + r0 * bz, y0), P(x + r1 * bx, z + r1 * bz, y1), P(x + r1 * ax, z + r1 * az, y1), c, want);
        else tri(mb, P(x + r0 * ax, z + r0 * az, y0), P(x + r0 * bx, z + r0 * bz, y0), P(x, z, y1), c, want);
        if (cap && r1 > 0.02) tri(mb, P(x, z, y1), P(x + r1 * ax, z + r1 * az, y1), P(x + r1 * bx, z + r1 * bz, y1), top.a ? top : scale(c, 0.8), UP);
    }
}
void bar(MeshBuilder& mb, V3 a, V3 b, double r, Col c) {            // a rod: a flat strip each way across, lit on the side one sees
    const V3 d = normalize(b - a); V3 q = cross(d, UP); if (length(q) < 0.1) q = E; q = normalize(q) * r; const V3 q2 = normalize(cross(d, q)) * r;
    mb.quad(a - q, b - q, b + q, a + q, c, false, true); mb.quad(a - q2, b - q2, b + q2, a + q2, c, false, true);
}

// ---- walls ----
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
Wall wall_of(const KitFace& f) {
    const double du = f.bx - f.ax, dv = f.bz - f.az, l = m_sqrt(du * du + dv * dv);
    return Wall{P(f.ax, f.az, 0), H(du / l, dv / l), H(-dv / l, du / l), l};      // (left to right from the street: the street is on its south for one running east)
}
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c, double nl = 1) {
    if (s1 - s0 < 0.004 || y1 - y0 < 0.004) return;
    const V3 n = w.n * nl; const u32 i = mb.vert(w.W(s0, y0, d), n, c); mb.vert(w.W(s1, y0, d), n, c); mb.vert(w.W(s1, y1, d), n, c); mb.vert(w.W(s0, y1, d), n, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true, double nl = 1) {
    rect(mb, w, s0, s1, y0, y1, d1, c, nl);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), c, w.t * -1.0, nl);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), c, w.t, nl);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), c, UP, nl);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.7), UP * -1.0, nl);
}
// a moulding along the whole of a wall: from d0 to d1 out of it, its front running on by e0 and e1 past the ends at its full depth
// (so that it meets the next wall's in a mitre), closed there where nothing meets it (cap)
void mould(MeshBuilder& mb, const Wall& w, double y0, double y1, double d0, double d1, double e0, double e1, int cap, Col c) {
    const double k = d1 > 0.01 ? 1.0 : 0.0, L = w.len, a0 = -e0 * k, b0 = L + e1 * k, i0 = d1 > 0.01 ? -e0 * d0 / d1 : 0, j0 = d1 > 0.01 ? L + e1 * d0 / d1 : L;
    rect(mb, w, a0, b0, y0, y1, d1, c);
    face(mb, w.W(i0, y1, d0), w.W(j0, y1, d0), w.W(b0, y1, d1), w.W(a0, y1, d1), c, UP);
    face(mb, w.W(i0, y0, d0), w.W(j0, y0, d0), w.W(b0, y0, d1), w.W(a0, y0, d1), scale(c, 0.66), UP * -1.0);
    if (cap & 1) face(mb, w.W(i0, y0, d0), w.W(a0, y0, d1), w.W(a0, y1, d1), w.W(i0, y1, d0), c, w.t * -1.0);
    if (cap & 2) face(mb, w.W(j0, y0, d0), w.W(b0, y0, d1), w.W(b0, y1, d1), w.W(j0, y1, d0), c, w.t);
}
// what is laid flat on a wall, `up` layers up (gfx.h, marks)
void laid(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int up, int m0, int m1, Col c) {
    const double q = d + 0.012 * up; const V3 n0 = marked(w.n, m0), n1 = marked(w.n, m1);
    const u32 i = mb.vert(w.W(s0, y0, q), n0, c); mb.vert(w.W(s1, y0, q), n1, c); mb.vert(w.W(s1, y1, q), n1, c); mb.vert(w.W(s0, y1, q), n0, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}

// ---- glass ----
// Behind a window: how large a share of the rooms is ever lit after dark, each from its own time in the evening; the glass a
// little lighter or darker from room to room. A great hall's windows, on all its walls, are one room (skyline.h, room_lamp; ROOM), and its glass
// glows less than a room's (gfx.h, WIN_HALL).
int ROOM = 0;      // the mass, or the thing, whose windows are being made
Col glass(int kind, int id, int i, int j) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, 0.82 + 0.36 * t);
    if (kind == KIT_HALL) { c = scale(Col{31, 34, 37, 255}, 0.95 + 0.1 * t); c.a = room_lamp(SEED * 31 + ROOM, 0.7); return c; }
    if (kind == KIT_DARK) return c;
    if (kind == KIT_SHOP) { c = Col{42, 39, 33, 255}; c.a = h < 0.2 ? 255 : (u8)((0.02 + 0.10 * t) * 255); return c; }
    const double share = kind == KIT_HOTEL ? 0.52 : kind == KIT_FLAT ? 0.62 : kind == KIT_LOFT ? 0.10 : kind == KIT_STORE ? 0.55 : 0.30;
    c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    return c;
}
// a pane laid on a wall (its red its own shade, a hall's with WIN_HALL added, its green and blue the wall's colour in 5, 6 and 5 bits)
int pane_mark(double wd) { return WIN_PANE + 2 * (wd > 2.7 ? WIN_SHOP : wd > 1.9 ? WIN_WORKS : WIN_FLAT); }
Col pane_col(Col g, Col wallc, bool hall) {
    const int q = (int)(wallc.r * 31 / 255.0 + 0.5) << 11 | (int)(wallc.g * 63 / 255.0 + 0.5) << 5 | (int)(wallc.b * 31 / 255.0 + 0.5);
    return Col{(u8)(g.r + (hall ? WIN_HALL : 0)), (u8)(q >> 8), (u8)(q & 255), g.a};
}
void pane(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col g, Col wallc, bool hall = false) {
    const int m = pane_mark(s1 - s0); laid(mb, w, s0, s1, y0, y1, d, 2, m + 1, m, pane_col(g, wallc, hall));
}
// A great hall's window: steel sash, not a sheet of glass. A mullion between its lights (of four and more, at every second one, where a real sash has its heavy ones)
// and a bar every 1.7 m or so up it; close to, the light ones between them too
void hall_sash(MeshBuilder& mb, const Wall& w, double a, double c, double g0, double g1, double d, int lights, Col g) {
    const bool close = FINE == KIT_CLOSE; const int nv = lights > 1 ? lights : (int)((c - a) / 1.3 + 0.5), nh = (int)((g1 - g0) / 1.7 + 0.5); const Col b = close ? Col{70, 74, 72, 255} : Col{(u8)(g.r + WIN_HALL), 0, 0, g.a};
    auto put = [&](double s0, double s1, double y0, double y1) { if (close) laid(mb, w, s0, s1, y0, y1, d - 0.036, 3, 3, 3, b); else laid(mb, w, s0, s1, y0, y1, d, 3, WIN_BAR, WIN_BAR, b); };
    for (int q = 1; q < nv; q++) { const bool thin = nv > 3 && (q & 1); if (thin && !close) continue; const double x = a + (c - a) * q / nv, h = thin ? 0.025 : 0.07; put(x - h, x + h, g0, g1); }
    for (int q = 1; q < 2 * nh; q++) { const bool thin = q & 1; if (thin && !close) continue; const double y = g0 + (g1 - g0) * q / (2 * nh), h = thin ? 0.025 : 0.06; put(a, c, y - h, y + h); }
}
// how high a window's curved head stands at x (-1 to 1 across it), over its springing, as a share of its rise
double arch_at(int form, double x) { x = m_abs(x); return form == KIT_POINTED ? 1 - m_pow(x < 1e-6 ? 1e-6 : x, 1.7) : m_sqrt(m_max(0, 1 - x * x)); }
double arch_rise(int form, double w, double h) { return m_min(h * 0.9, form == KIT_ROUND ? w / 2 : form == KIT_POINTED ? w * 0.78 : w * 0.17); }
// a window set `rec` into the wall whose face stands at d: its glass (the arched head filled in at the wall's face), its reveals, its sashes' bars
void window(MeshBuilder& mb, const Wall& w, double s0, double s1, double g0, double g1, double d, double rec, int form, Col wallc, Col reveal, Col g, const KitCol* k, int kind, bool sides) {
    const double r = form ? arch_rise(form, s1 - s0, g1 - g0) : 0, ys = g1 - r, in = d - rec, sc = (s0 + s1) / 2, hw = (s1 - s0) / 2;
    const bool hall = kind == KIT_HALL; const V3 gn = hall ? marked(w.n, pane_mark(s1 - s0)) : w.n; const Col gc = hall ? pane_col(g, wallc, true) : g;
    if (hall) pane(mb, w, s0, s1, g0, ys, in - 0.024, g, wallc, true); else rect(mb, w, s0, s1, g0, ys, in, g);
    if (form) {
        const int N = hw > 1.2 ? 8 : 6;
        for (int i = 0; i < N; i++) {
            const double a = -1 + 2.0 * i / N, b = -1 + 2.0 * (i + 1) / N, ya = ys + r * arch_at(form, a), yb = ys + r * arch_at(form, b), sa = sc + a * hw, sb = sc + b * hw;
            const u32 p = mb.vert(w.W(sa, ys, in), gn, gc); mb.vert(w.W(sb, ys, in), gn, gc); mb.vert(w.W(sb, yb + 1e-4, in), gn, gc); mb.vert(w.W(sa, ya + 1e-4, in), gn, gc); mb.tri(p, p + 1, p + 2); mb.tri(p, p + 2, p + 3);
            face(mb, w.W(sa, ya, d), w.W(sb, yb, d), w.W(sb, g1 + 1e-4, d), w.W(sa, g1 + 1e-4, d), wallc, w.n);
            face(mb, w.W(sa, ya, d), w.W(sb, yb, d), w.W(sb, yb, in), w.W(sa, ya, in), scale(reveal, 0.7), UP * -1.0 + w.t * -(a + b) * 0.5);
        }
    } else if (sides) face(mb, w.W(s0, g1, d), w.W(s1, g1, d), w.W(s1, g1, in), w.W(s0, g1, in), scale(reveal, 0.62), UP * -1.0);
    if (sides) {
        face(mb, w.W(s0, g0, d), w.W(s0, ys, d), w.W(s0, ys, in), w.W(s0, g0, in), scale(reveal, 0.84), w.t);
        face(mb, w.W(s1, g0, d), w.W(s1, ys, d), w.W(s1, ys, in), w.W(s1, g0, in), scale(reveal, 0.84), w.t * -1.0);
        face(mb, w.W(s0, g0, d), w.W(s1, g0, d), w.W(s1, g0, in), w.W(s0, g0, in), scale(reveal, 1.04), UP);
    }
    if (kind == KIT_CHURCH || !k) return;
    const double b = in + 0.03; Col sash = Col{(u8)(wallc.r * 0.42), (u8)(wallc.g * 0.42), (u8)(wallc.b * 0.42), 255};
    const int nl = k->lights; const double mu = k->mull / 100.0, lw = nl > 1 ? ((s1 - s0) - (nl - 1) * mu) / nl : s1 - s0;
    if (hall) { hall_sash(mb, w, s0, s1, g0, ys, b, k->lights, g); return; }
    if (kind == KIT_LOFT) {                                         // steel sash: bars both ways
        const int nv = (int)((s1 - s0) / 1.15), nh = (int)((ys - g0) / 0.75); const Col st = Col{70, 74, 72, 255};
        for (int q = 1; q < nv; q++) rect(mb, w, s0 + (s1 - s0) * q / nv - 0.025, s0 + (s1 - s0) * q / nv + 0.025, g0, ys, b, st);
        for (int q = 1; q < nh; q++) rect(mb, w, s0, s1, g0 + (ys - g0) * q / nh - 0.025, g0 + (ys - g0) * q / nh + 0.025, b, st);
        return;
    }
    if (k->chicago) {                                               // a wide pane, a narrow sash either side
        for (int e = -1; e <= 1; e += 2) {
            const double x = sc + e * hw * 0.5; rect(mb, w, x - 0.06, x + 0.06, g0, ys, b + 0.01, scale(reveal, 0.9));
            const double a = e < 0 ? s0 : x + 0.06, c = e < 0 ? x - 0.06 : s1; rect(mb, w, a, c, (g0 + ys) / 2 - 0.035, (g0 + ys) / 2 + 0.035, b, sash);
        }
        return;
    }
    if (nl > 1) for (int q = 1; q < nl; q++) { const double x = s0 + q * (lw + mu) - mu / 2; rect(mb, w, x - mu / 2, x + mu / 2, g0, ys, mu > 0.16 ? d - 0.05 : b + 0.01, mu > 0.16 ? wallc : scale(reveal, 0.9)); }
    rect(mb, w, s0, s1, (g0 + ys) / 2 - 0.035, (g0 + ys) / 2 + 0.035, b, sash);      // the double-hung sashes' meeting rail
}

// ---- a band of storeys ----
int FID = 0;       // numbers the walls, for the lit rooms' pattern
void windows_band(MeshBuilder& mb, const Wall& w, const KitBand& b, Col wallc) {
    const KitCol* k = KIT_COL + b.col; const double y0 = b.y0, y1 = b.y0 + b.n * b.h, d = b.out; const bool strip = b.span != KIT_NONE; const Col span = strip ? pal(b.span) : wallc;
    const int id = FID;
    auto arched = [&](int j) { return b.arch && (!b.topArch || j == b.n - 1); };
    if (FINE < KIT_CLOSE) {                                         // laid on the wall, which is whole behind them; far off a pane to every three storeys
        const bool hall = b.glass == KIT_HALL; const int step = FINE == KIT_FAR && b.n > 2 && !hall ? 3 : 1;
        for (int i = 0; i < b.ncol; i++) {
            const double a = (k[i].c - k[i].w / 2.0) / 100, c = (k[i].c + k[i].w / 2.0) / 100;
            if (strip && FINE == KIT_NEAR) laid(mb, w, a, c, y0, y1, d, 1, 1, 1, span);
            for (int j = 0; j < b.n; j += step) {
                const int q = j + step - 1 < b.n ? j + step - 1 : b.n - 1; double g0 = y0 + j * b.h + b.sill, g1 = y0 + q * b.h + b.head; const Col g = glass(b.glass, id, i, j);
                if (FINE == KIT_FAR && step > 1) { const double cut = (b.h - (b.head - b.sill)) * 0.5; g0 += cut * 0.5; g1 -= cut * 0.5; }
                if (arched(q) && FINE == KIT_NEAR && c - a > 0.7) {
                    const double r = arch_rise(b.arch, c - a, g1 - g0), ys = g1 - r; pane(mb, w, a, c, g0, ys, d, g, wallc, hall); if (hall) hall_sash(mb, w, a, c, g0, ys, d, k[i].lights, g);
                    const int N = c - a > 2.4 ? 6 : 4; const double sc = (a + c) / 2, hw = (c - a) / 2, dd = d + 0.024; const V3 n = marked(w.n, hall ? pane_mark(c - a) : 2);
                    for (int s = 0; s < N; s++) {
                        const double u = -1 + 2.0 * s / N, v = -1 + 2.0 * (s + 1) / N; const Col gc = hall ? pane_col(g, wallc, true) : Col{g.r, (u8)(g.r * 40 / 34), (u8)(g.r * 46 / 34), g.a};
                        const u32 p = mb.vert(w.W(sc + u * hw, ys, dd), n, gc); mb.vert(w.W(sc + v * hw, ys, dd), n, gc); mb.vert(w.W(sc + v * hw, ys + r * arch_at(b.arch, v), dd), n, gc); mb.vert(w.W(sc + u * hw, ys + r * arch_at(b.arch, u), dd), n, gc);
                        mb.tri(p, p + 1, p + 2); mb.tri(p, p + 2, p + 3);
                    }
                    continue;
                }
                if (k[i].lights > 1 && k[i].mull >= 30 && !k[i].chicago && FINE == KIT_NEAR) {
                    const double mu = k[i].mull / 100.0, lw = ((c - a) - (k[i].lights - 1) * mu) / k[i].lights;
                    for (int s = 0; s < k[i].lights; s++) pane(mb, w, a + s * (lw + mu), a + s * (lw + mu) + lw, g0, g1, d, g, wallc, hall);
                } else { pane(mb, w, a, c, g0, g1, d, g, wallc, hall); if (hall && FINE == KIT_NEAR) hall_sash(mb, w, a, c, g0, g1, d, k[i].lights, g); }
            }
        }
        return;
    }
    double s = 0;
    for (int i = 0; i < b.ncol; i++) { const double a = (k[i].c - k[i].w / 2.0) / 100; rect(mb, w, s, a, y0, y1, d, wallc); s = m_max(s, (k[i].c + k[i].w / 2.0) / 100); }
    rect(mb, w, s, w.len, y0, y1, d, wallc);
    for (int i = 0; i < b.ncol; i++) {
        const double a = (k[i].c - k[i].w / 2.0) / 100, c = (k[i].c + k[i].w / 2.0) / 100, in = d - b.rec;
        double yb = y0;                                             // up to here the strip is closed
        for (int j = 0; j < b.n; j++) {
            const double g0 = y0 + j * b.h + b.sill, g1 = y0 + j * b.h + b.head; const bool ar = arched(j);
            rect(mb, w, a, c, yb, g0, strip ? in : d, span);
            window(mb, w, a, c, g0, g1, d, b.rec, ar ? b.arch : 0, wallc, wallc, glass(b.glass, id, i, j), k + i, b.glass, !strip || ar);
            if (!strip) block(mb, w, a - 0.06, c + 0.06, g0 - 0.16, g0, d - 0.02, d + 0.05, scale(wallc, 1.12), false);      // its sill
            yb = g1;
        }
        const bool topar = arched(b.n - 1);
        rect(mb, w, a, c, yb, y1, strip && !topar ? in : d, strip && !topar ? span : wallc);
        if (strip) {
            face(mb, w.W(a, y0, d), w.W(a, y1, d), w.W(a, y1, in), w.W(a, y0, in), scale(wallc, 0.84), w.t);
            face(mb, w.W(c, y0, d), w.W(c, y1, d), w.W(c, y1, in), w.W(c, y0, in), scale(wallc, 0.84), w.t * -1.0);
            face(mb, w.W(a, y1, d), w.W(c, y1, d), w.W(c, y1, in), w.W(a, y1, in), scale(wallc, 0.62), UP * -1.0);
            face(mb, w.W(a, y0, d), w.W(c, y0, d), w.W(c, y0, in), w.W(a, y0, in), scale(wallc, 1.04), UP);
        }
    }
}
// a street front of display windows between piers: a bulkhead, the window set back, a transom over it, the sign band at its head
void shops_band(MeshBuilder& mb, const Wall& w, const KitBand& b, Col wallc) {
    const KitBay* y = KIT_BAY + b.bay; const double d = b.out, top = b.n * b.h + b.y0;
    if (FINE == KIT_FAR) { for (int i = 0; i < b.nbay; i++) if (y[i].win && y[i].b - y[i].a > 80) pane(mb, w, y[i].a / 100.0 + 0.3, y[i].b / 100.0 - 0.3, b.y0 + 0.5, b.y0 + b.head, d, glass(KIT_SHOP, FID, i, 0), wallc); return; }
    static const Col FRAME[] = {{62, 48, 32, 255}, {40, 42, 40, 255}, {74, 72, 66, 255}, {44, 58, 46, 255}};
    const double pw = 0.6;
    if (FINE == KIT_NEAR) {
        for (int i = 0; i < b.nbay; i++) {
            if (!y[i].win) continue;
            const double a = y[i].a / 100.0 + pw / 2, c = y[i].b / 100.0 - pw / 2; if (c - a < 0.5) continue;
            for (int j = 0; j < b.n; j++) {
                const double f = b.y0 + j * b.h;
                if (y[i].door && j == 0) { laid(mb, w, a, c, m_max(f, 0.0), f + b.head, d, 1, 1, 1, Col{26, 26, 28, 255}); continue; }
                pane(mb, w, a, c, f + b.sill, f + b.head, d, glass(b.glass, FID, i, j), wallc);
                laid(mb, w, a, c, f + b.head + 0.06, f + b.h - 0.12, d, 1, 1, 1, FRAME[(int)(hash2(SEED + i, 7) * 3.99)]);
            }
        }
        return;
    }
    double s = 0;
    for (int i = 0; i < b.nbay; i++) {
        const double a = y[i].a / 100.0 + pw / 2, c = y[i].b / 100.0 - pw / 2;
        if (!y[i].win || c - a < 0.5) continue;
        rect(mb, w, s, a, b.y0, top, d, wallc); s = c;
        const Col fr = FRAME[(int)(hash2(SEED + i, 7) * 3.99)]; const double in = d - 0.32;
        for (int j = 0; j < b.n; j++) {
            const double f = b.y0 + j * b.h, hd = f + b.head, ft = j == 0 && b.y0 < 0.5 ? 0.0 : f;
            const bool door = y[i].door && j == 0; const double back = door ? d - 1.5 : in;
            face(mb, w.W(a, ft, d), w.W(a, hd, d), w.W(a, hd, back), w.W(a, ft, back), scale(wallc, 0.82), w.t);
            face(mb, w.W(c, ft, d), w.W(c, hd, d), w.W(c, hd, back), w.W(c, ft, back), scale(wallc, 0.82), w.t * -1.0);
            face(mb, w.W(a, hd, d), w.W(c, hd, d), w.W(c, hd, back), w.W(a, hd, back), scale(wallc, 0.6), UP * -1.0);
            rect(mb, w, a, c, hd, f + b.h, d - 0.02, j == b.n - 1 && b.kind == KIT_SHOPS ? fr : wallc);      // the sign band
            if (door) {                                             // a vestibule, its doors at the back
                rect(mb, w, a, c, ft, hd, back, lamp(Col{40, 36, 30, 255}, 0.03)); face(mb, w.W(a, ft + 0.02, d), w.W(c, ft + 0.02, d), w.W(c, ft + 0.02, back), w.W(a, ft + 0.02, back), Col{96, 92, 84, 255}, UP);
                const int nd = (int)((c - a) / 1.1); for (int q = 0; q <= nd; q++) { const double x = a + (c - a) * q / (nd > 0 ? nd : 1); rect(mb, w, x - 0.05, x + 0.05, ft, hd, back + 0.04, fr); }
                rect(mb, w, a, c, ft + 2.3, ft + 2.5, back + 0.05, fr); continue;
            }
            const Col g = glass(b.glass, FID, i, j); const double tr = hd - f > 3.0 ? hd - 0.75 : hd;
            block(mb, w, a, c, ft, f + b.sill, in, in + 0.10, scale(wallc, 0.7), false);
            rect(mb, w, a, c, f + b.sill, tr, in, g); if (tr < hd) { rect(mb, w, a, c, tr, hd, in, scale(g, 1.12)); block(mb, w, a, c, tr - 0.05, tr + 0.05, in, in + 0.08, fr, false); }
            const int nm = (int)((c - a) / 2.2) + 1; for (int q = 0; q <= nm; q++) { const double x = m_clamp(a + (c - a) * q / nm, a + 0.04, c - 0.04); rect(mb, w, x - 0.035, x + 0.035, f + b.sill, hd, in + 0.03, fr); }
        }
    }
    rect(mb, w, s, w.len, b.y0, top, d, wallc);
}
// garage doors, louvres; an arcade or loggia one looks into; a row of free columns before a wall set back
void doors_band(MeshBuilder& mb, const Wall& w, const KitBand& b) {
    const KitCol* k = KIT_COL + b.col; const bool lou = b.kind == KIT_LOUVRE; const Col c = lou ? Col{58, 58, 54, 255} : Col{74, 64, 52, 255}, ln = scale(c, 0.6);
    for (int i = 0; i < b.ncol; i++) for (int j = 0; j < b.n; j++) {
        const double a = (k[i].c - k[i].w / 2.0) / 100, e = (k[i].c + k[i].w / 2.0) / 100, g0 = m_max(b.y0 + j * b.h + (lou ? b.sill : 0), 0.0), g1 = b.y0 + j * b.h + b.head;
        laid(mb, w, a, e, g0, g1, b.out, 1, 1, 1, c);
        if (FINE < KIT_CLOSE) continue;
        const int n = lou ? (int)((g1 - g0) / 0.4) : 4; for (int q = 1; q < n; q++) { const double y = g0 + (g1 - g0) * q / n; laid(mb, w, a, e, y - 0.03, y + 0.03, b.out, 2, 2, 2, ln); }
    }
}
void foot_of(MeshBuilder& mb, double x0, double x1, double z0, double z1, double y, Col c) { face(mb, P(x0, z0, y), P(x1, z0, y), P(x1, z1, y), P(x0, z1, y), c, UP * -1.0); }      // the underside of what stands free
// a column from its base to what it carries: a plain one (order 0, a post), a round-headed one (1: Doric, Tuscan), 2 Ionic, 3 Corinthian. Its square slab bears against the
// block over it at y1
void column(MeshBuilder& mb, double x, double z, double r, double y0, double y1, int order, Col c) {
    const int n = FINE == KIT_CLOSE ? 10 : 6; const double cap = order == 0 ? 0 : order == 1 ? r * 0.7 : order == 2 ? r * 0.9 : r * 2.1;
    if (order == 1 && FINE == KIT_CLOSE) {
        const double h = r * 1.16, a = r * 0.3;                     // slab, the round moulding under it, a ring round the neck; at the foot a round moulding on a square one
        box(mb, x - h, x + h, z - h, z + h, y1 - a, y1, c, c); foot_of(mb, x - h, x + h, z - h, z + h, y1 - a, scale(c, 0.9));
        drum(mb, x, z, r * 0.88, r * 1.12, n, y1 - r * 0.62, y1 - a, c, false); drum(mb, x, z, r * 0.95, r * 0.95, n, y1 - r * 0.88, y1 - r * 0.76, c, true);
        drum(mb, x, z, r, r * 0.86, n, y0 + r * 0.5, y1 - r * 0.62, c, false);
        drum(mb, x, z, r * 1.2, r * 1.08, n, y0 + r * 0.25, y0 + r * 0.5, c, true); box(mb, x - r * 1.25, x + r * 1.25, z - r * 1.25, z + r * 1.25, y0, y0 + r * 0.25, c, c);
        return;
    }
    drum(mb, x, z, r, r * 0.86, n, y0 + (FINE == KIT_CLOSE ? r * 0.5 : 0), y1 - cap, c, false);
    if (FINE == KIT_CLOSE) box(mb, x - r * 1.25, x + r * 1.25, z - r * 1.25, z + r * 1.25, y0, y0 + r * 0.5, c, c);
    if (order == 3) { drum(mb, x, z, r * 0.86, r * 1.35, FINE == KIT_CLOSE ? 8 : 4, y1 - cap, y1 - r * 0.35, scale(c, 0.96), false); box(mb, x - r * 1.3, x + r * 1.3, z - r * 1.3, z + r * 1.3, y1 - r * 0.35, y1, c, c); }
    else if (order) { box(mb, x - r * 1.3, x + r * 1.3, z - r * 1.1, z + r * 1.1, y1 - cap, y1, c, c); if (FINE == KIT_CLOSE) foot_of(mb, x - r * 1.3, x + r * 1.3, z - r * 1.1, z + r * 1.1, y1 - cap, scale(c, 0.9)); }
}
void uv_of(const Wall& w, double s, double d, double& u, double& v) { const V3 p = w.W(s, 0, d) - C; u = dot(p, E); v = dot(p, S); }
void open_band(MeshBuilder& mb, const Wall& w, const KitBand& b, Col wallc) {
    const double y0 = b.y0, y1 = b.y0 + b.n * b.h, d = b.out, back = d - m_max(b.back, 0.6); const KitCol* k = KIT_COL + b.col;
    if (b.kind == KIT_COLUMNS) {
        rect(mb, w, 0, w.len, y0, y1, back, scale(wallc, 0.86));
        face(mb, w.W(0, y1, d), w.W(w.len, y1, d), w.W(w.len, y1, back), w.W(0, y1, back), scale(wallc, 0.6), UP * -1.0); face(mb, w.W(0, y0 + 0.02, d), w.W(w.len, y0 + 0.02, d), w.W(w.len, y0 + 0.02, back), w.W(0, y0 + 0.02, back), scale(wallc, 0.9), UP);
        for (int e = 0; e < 2; e++) face(mb, w.W(e ? w.len : 0, y0, d), w.W(e ? w.len : 0, y1, d), w.W(e ? w.len : 0, y1, back), w.W(e ? w.len : 0, y0, back), scale(wallc, 0.8), w.t * (e ? -1.0 : 1.0));
        for (int i = 0; i < b.ncol; i++) for (int j = 0; j < b.n; j++) pane(mb, w, (k[i].c - k[i].w / 2.0) / 100, (k[i].c + k[i].w / 2.0) / 100, y0 + j * b.h + b.sill, y0 + j * b.h + b.head, back, glass(b.glass, FID, i, j), scale(wallc, 0.86), b.glass == KIT_HALL);
        const KitBay* q = KIT_BAY + b.bay; const double r = b.d > 0 ? b.d / 2 : m_max(0.25, (y1 - y0) / 18); double last = -9;
        for (int i = 0; i <= b.nbay; i++) {
            double s = i < b.nbay ? q[i].a / 100.0 : q[b.nbay - 1].b / 100.0; s = m_clamp(s, r * 1.3, w.len - r * 1.3); if (s - last < r) continue; last = s;
            double u, v; uv_of(w, s, d - r * 1.3, u, v); column(mb, u, v, r, y0, y1, b.order, pal(b.pier != KIT_NONE ? b.pier : b.wall));
        }
        return;
    }
    double s = 0;
    for (int i = 0; i < b.ncol; i++) {
        const double a = (k[i].c - k[i].w / 2.0) / 100, c = (k[i].c + k[i].w / 2.0) / 100;
        rect(mb, w, s, a, y0, y1, d, wallc); s = c;
        for (int j = 0; j < b.n; j++) {
            const double g0 = j == 0 && b.sill < 0.2 ? m_max(y0, 0.0) : y0 + j * b.h + b.sill, g1 = y0 + j * b.h + b.head;
            rect(mb, w, a, c, j ? y0 + (j - 1) * b.h + b.head : y0, g0, d, wallc);
            window(mb, w, a, c, g0, g1, d, d - back, FINE == KIT_CLOSE || c - a > 1.5 ? b.arch : 0, wallc, wallc, Col{24, 24, 25, 255}, nullptr, KIT_DARK, true);
        }
        rect(mb, w, a, c, y0 + (b.n - 1) * b.h + b.head, y1, d, wallc);
    }
    rect(mb, w, s, w.len, y0, y1, d, wallc);
}
void piers(MeshBuilder& mb, const Wall& w, const KitBand& b, Col c) {
    const KitBay* q = KIT_BAY + b.bay; const double y0 = b.y0 < 0.5 ? -FOOT : b.y0, y1 = b.y0 + b.n * b.h, d = b.out, hw = b.pierW / 2; double last = -9;
    for (int i = 0; i <= b.nbay; i++) {
        const double s = i < b.nbay ? q[i].a / 100.0 : q[b.nbay - 1].b / 100.0; if (s - last < 0.3) continue; last = s;
        const double a = m_max(0, s - hw), e = m_min(w.len, s + hw); if (e - a < 0.05) continue;
        if (FINE == KIT_FAR) continue;
        if (FINE == KIT_NEAR) { laid(mb, w, a, e, y0, y1, d, 3, 3, 3, scale(c, 1.06)); continue; }
        if (b.pierRound) {                                          // a half column
            const double r = m_min(hw, b.pierOut * 1.6), sc = (a + e) / 2; const int N = 5;
            for (int k = 0; k < N; k++) { const double t0 = PI * k / N, t1 = PI * (k + 1) / N, a0 = sc - r * m_cos(t0), a1 = sc - r * m_cos(t1), o0 = d + b.pierOut * m_sin(t0), o1 = d + b.pierOut * m_sin(t1);
                face(mb, w.W(a0, y0, o0), w.W(a1, y0, o1), w.W(a1, y1 - r, o1), w.W(a0, y1 - r, o0), c, w.n * 0.2 + w.n * m_sin((t0 + t1) / 2) - w.t * m_cos((t0 + t1) / 2)); }
            block(mb, w, sc - r * 1.2, sc + r * 1.2, y1 - r, y1, d, d + b.pierOut * 1.2, c); continue;
        }
        block(mb, w, a, e, y0, y1, d, d + b.pierOut, c, b.y0 > 0.5);
    }
}
void band(MeshBuilder& mb, const Wall& w, const KitBand& b) {
    const Col wallc = pal(b.wall);
    // the band's wall is the wall's own where it has nothing cut into it (wall_plain draws it); a band standing out or back closes itself above and below
    if (b.kind == KIT_WINDOWS) windows_band(mb, w, b, wallc);
    else if (b.kind == KIT_SHOPS) shops_band(mb, w, b, wallc);
    else if (b.kind == KIT_OPEN || b.kind == KIT_COLUMNS) { if (FINE != KIT_FAR) open_band(mb, w, b, wallc); }
    else if (b.kind == KIT_LOUVRE || b.kind == KIT_GARAGE) { if (FINE != KIT_FAR) doors_band(mb, w, b); }
    if (b.pierOut > 0 && b.nbay && b.kind != KIT_COLUMNS) piers(mb, w, b, pal(b.pier));
    if (b.courseH > 0 && FINE != KIT_FAR) mould(mb, w, b.y0 + b.n * b.h - b.courseH, b.y0 + b.n * b.h, b.out, b.out + b.courseOut, b.e0, b.e1, b.cap, pal(b.course));
    if (FINE != KIT_FAR && (b.out > 0.05 || b.out < -0.05) && b.kind != KIT_COLUMNS) {
        const double y0 = b.y0, y1 = b.y0 + b.n * b.h, o0 = b.out > 0 ? 0 : b.out, o1 = b.out > 0 ? b.out : 0; const bool out = b.out > 0;
        face(mb, w.W(0, y1, o0), w.W(w.len, y1, o0), w.W(w.len, y1, o1), w.W(0, y1, o1), scale(wallc, out ? 1.0 : 0.62), UP * (out ? 1.0 : -1.0));
        if (y0 > 0.5) face(mb, w.W(0, y0, o0), w.W(w.len, y0, o0), w.W(w.len, y0, o1), w.W(0, y0, o1), scale(wallc, out ? 0.62 : 1.0), UP * (out ? -1.0 : 1.0));
        for (int e = 0; e < 2; e++) face(mb, w.W(e ? w.len : 0, y0, o0), w.W(e ? w.len : 0, y1, o0), w.W(e ? w.len : 0, y1, o1), w.W(e ? w.len : 0, y0, o1), wallc, w.t * ((e == 1) == out ? 1.0 : -1.0));
    }
}
// whether a band draws the wall round its openings itself (it is cut through), or lies on a wall drawn whole behind it
bool cuts(const KitBand& b) {
    if (b.kind == KIT_BLANK || b.kind == KIT_LOUVRE || b.kind == KIT_GARAGE) return false;
    if (b.kind == KIT_OPEN || b.kind == KIT_COLUMNS) return FINE != KIT_FAR;
    return FINE == KIT_CLOSE;
}
void wall(MeshBuilder& mb, const KitFace& f, const KitMass& m) {
    const Wall w = wall_of(f); FID++;
    // the whole wall, in as few pieces as its colours and its openings allow, from its foot in the ground to its head
    double from = f.y0 < 0.5 ? -FOOT : f.y0; Col c = pal(f.wall); double d = 0; bool open = false; double y = from;
    auto flush = [&](double to) { if (!open && to > from + 0.01) rect(mb, w, 0, w.len, from, to, d, c); from = to; };
    for (int i = 0; i < f.nband; i++) {
        const KitBand& b = KIT_BAND[f.band + i]; const double b0 = b.y0 < 0.5 ? -FOOT : b.y0, b1 = m_min(b.y0 + b.n * b.h, f.y1);
        if (b0 > y + 0.02) { const Col wc = pal(f.wall); if (open || !(wc.r == c.r && wc.g == c.g && wc.b == c.b) || d != 0) { flush(y); open = false; c = wc; d = 0; } }
        const Col bc = pal(b.wall); const bool cut = cuts(b);
        if (cut != open || !(bc.r == c.r && bc.g == c.g && bc.b == c.b) || b.out != d) { flush(m_max(b0, y)); open = cut; c = bc; d = b.out; }
        if (cut && b.y0 < 0.5 && FOOT > 0) rect(mb, w, 0, w.len, -FOOT, b.y0, b.out, bc);
        y = b1;
    }
    if (y < f.y1 - 0.02) { const Col wc = pal(f.wall); if (open || !(wc.r == c.r && wc.g == c.g && wc.b == c.b) || d != 0) { flush(y); open = false; c = wc; d = 0; } }
    flush(f.y1);
    for (int i = 0; i < f.nband; i++) band(mb, w, KIT_BAND[f.band + i]);
    if (f.cornice) {
        const double h = m.cornH, o = m.cornOut; const Col cc = pal(m.cornCol);
        if (FINE == KIT_CLOSE && h > 0.7) {
            mould(mb, w, f.y1 - h, f.y1 - h * 0.45, 0, o * 0.45, f.ce0 * 0.45, f.ce1 * 0.45, f.cap, scale(cc, 0.94)); mould(mb, w, f.y1 - h * 0.45, f.y1, 0, o, f.ce0, f.ce1, f.cap, cc);
            if (o > 0.6) { const int n = (int)(w.len / m_max(1.0, o * 1.1)); for (int q = 0; q < n; q++) { const double s = w.len * (q + 0.5) / n; block(mb, w, s - 0.16, s + 0.16, f.y1 - h * 0.78, f.y1 - h * 0.45, o * 0.45, o * 0.88, scale(cc, 0.9)); } }      // its brackets
        } else if (FINE != KIT_FAR || h > 1.2) mould(mb, w, f.y1 - h, f.y1, 0, o, f.ce0, f.ce1, f.cap, cc);
    }
    if (FINE == KIT_CLOSE && m.flat && !f.inner && f.y1 - m.deck > 0.15) {      // the parapet's back and its coping
        const double th = m_min(0.4, w.len * 0.3); const Col pc = pal(f.wall);
        face(mb, w.W(0, m.deck, -th), w.W(w.len, m.deck, -th), w.W(w.len, f.y1, -th), w.W(0, f.y1, -th), scale(pc, 0.8), w.n * -1.0);
        face(mb, w.W(0, f.y1, 0), w.W(w.len, f.y1, 0), w.W(w.len, f.y1, -th), w.W(0, f.y1, -th), scale(pc, 1.1), UP);
    }
}
// a bay window running up a front: canted (three sides), round or square, windows in every storey
void oriel(MeshBuilder& mb, const KitOriel& o) {
    const Wall w = wall_of(KIT_FACE[o.face]); const Col c = pal(o.wall), sp = o.span != KIT_NONE ? pal(o.span) : c; double ps[7], pd[7]; int n = 0;
    auto at = [&](double s, double d) { ps[n] = s; pd[n] = d; n++; };
    if (o.form == 1) for (int k = 0; k <= 5; k++) { const double a = PI * k / 5; at(o.s - o.w / 2 * m_cos(a), o.out * m_sin(a)); }
    else if (o.form == 2) { at(o.s - o.w / 2, 0); at(o.s - o.w / 2, o.out); at(o.s + o.w / 2, o.out); at(o.s + o.w / 2, 0); }
    else { at(o.s - o.w / 2, 0); at(o.s - o.w * 0.28, o.out); at(o.s + o.w * 0.28, o.out); at(o.s + o.w / 2, 0); }
    if (FINE == KIT_FAR) { at(0, 0); n = 0; at(o.s - o.w / 2, 0); at(o.s - o.w * 0.28, o.out); at(o.s + o.w * 0.28, o.out); at(o.s + o.w / 2, 0); }
    const int nf = o.fh > 0.5 ? (int)((o.y1 - o.fy) / o.fh + 0.25) : 0;
    for (int k = 0; k + 1 < n; k++) {
        const V3 a = w.W(ps[k], 0, pd[k]), b = w.W(ps[k + 1], 0, pd[k + 1]); V3 t = b - a; const double L = length(t); if (L < 0.12) continue; t = t * (1 / L);
        const V3 nn = normalize(cross(t, UP)); const Wall q = {a, t, dot(nn, w.n * 1.0 + w.t * (k == 0 ? -0.5 : k + 2 == n ? 0.5 : 0)) < 0 ? nn * -1.0 : nn, L};
        rect(mb, q, 0, L, o.y0, o.y1, 0, c);
        if (L < 0.7) continue;
        const int nw = L > 2.4 ? 2 : 1; const double m = L > 1.4 ? 0.22 : 0.14;
        for (int j = 0; j < nf; j += FINE == KIT_FAR ? 2 : 1) for (int i = 0; i < nw; i++) {
            const double s0 = i * L / nw + m, s1 = (i + 1) * L / nw - m, y = o.fy + j * o.fh; if (y < o.y0 - 0.3) continue;
            if (sp.r != c.r || sp.g != c.g) { if (FINE == KIT_CLOSE) laid(mb, q, s0, s1, y + o.fh * 0.05, y + o.fh * 0.25, 0, 1, 1, 1, sp); }
            pane(mb, q, s0, s1, y + o.fh * 0.27, y + o.fh * (FINE == KIT_FAR ? 1.6 : 0.8), 0, glass(KIT_FLAT, FID * 3 + k, (int)(o.s * 3) + i, j), c);
            if (FINE == KIT_CLOSE) laid(mb, q, s0, s1, y + o.fh * 0.52, y + o.fh * 0.545, 0, 3, WIN_BAR + 1, WIN_BAR + 1, glass(KIT_FLAT, FID * 3 + k, (int)(o.s * 3) + i, j));
        }
    }
    for (int e = 0; e < 2; e++) for (int k = 1; k + 2 < n; k++)      // closed over its head and under its foot
        tri(mb, w.W(ps[0], e ? o.y1 : o.y0, pd[0]), w.W(ps[k], e ? o.y1 : o.y0, pd[k]), w.W(ps[k + 1], e ? o.y1 : o.y0, pd[k + 1]), scale(c, e ? 0.8 : 0.62), UP * (e ? 1.0 : -1.0));
    tri(mb, w.W(ps[0], o.y1, pd[0]), w.W(ps[n - 2], o.y1, pd[n - 2]), w.W(ps[n - 1], o.y1, pd[n - 1]), scale(c, 0.8), UP); tri(mb, w.W(ps[0], o.y0, pd[0]), w.W(ps[n - 2], o.y0, pd[n - 2]), w.W(ps[n - 1], o.y0, pd[n - 1]), scale(c, 0.62), UP * -1.0);
}

// ---- things ----
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side n
void letters(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, const char* s, double height, double th, double gap, Col c) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    double pen = -W / 2;
    for (const char* p = s; *p; p++) {
        const char* g = glyph(*p, w); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = pen + (g[0] - 'a') / 2.0 * un, gv = -height / 2 + (g[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2; auto Q = [&](double a, double b) { return o + r * a + u * b; };
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}
double line_width(const char* s, double height, double gap) { double W = -gap, w; for (const char* p = s; *p; p++) { glyph(*p, w); W += w + gap; } return W * height / 6; }
int count(const char* s) { int n = 0; while (s && s[n]) n++; return n; }

void sign(MeshBuilder& mb, const KitThing& t) {
    const Col c = t.lit ? lamp(pal(t.col), 0.02) : pal(t.col), bd = t.board != KIT_NONE ? pal(t.board) : Col{0, 0, 0, 0}; const double h = t.v[2];
    if (t.form == 2) {                                              // a blade: read downwards, on both its sides, standing out from the wall
        const Wall w = wall_of(KIT_FACE[t.face]); const double s = t.v[0], y0 = t.v[1], y1 = t.v[3], out = t.v[4] > 0 ? t.v[4] : 1.2; const Col bc = bd.a ? bd : Col{44, 34, 32, 255};
        block(mb, w, s - 0.18, s + 0.18, y0, y1, 0.35, 0.35 + out, bc); if (FINE == KIT_FAR) return;
        const int n = count(t.text); if (!n) return; const double step = (y1 - y0) / n, lh = m_min(step * 0.74, out * 0.95);
        for (int e = -1; e <= 1; e += 2) for (int k = 0; k < n; k++) { char q[2] = {t.text[k], 0}; if (q[0] != ' ') letters(mb, w.W(s + e * 0.21, y1 - (k + 0.5) * step, 0.35 + out / 2), w.n * (e > 0 ? -1.0 : 1.0), UP, w.t * (double)e, q, lh, lh * 0.13, 1.5, c); }
        return;
    }
    V3 o, r, n; double y = t.v[1];
    if (t.form == 1 && t.face < 0) { const V3 at = P(t.v[0], t.v[3], 0); n = H(t.v[4], t.v[5]); o = at + UP * (y + h / 2); }      // on a frame over the roof
    else { const Wall w = wall_of(KIT_FACE[t.face]); n = w.n; o = w.W(t.v[0], y + h / 2, t.form == 1 ? -0.8 : 0.10); }
    r = normalize(cross(n * -1.0, UP)); const double W0 = line_width(t.text, h, 2.0), W = t.v[6] > 0.5 ? t.v[6] : W0;      // (as long as it was, where its file says so)
    if (bd.a) { const Wall w = {o - r * (W / 2 + h * 0.4) - UP * (h / 2 + h * 0.25), r, n, W + h * 0.8}; if (FINE == KIT_CLOSE) block(mb, w, 0, w.len, 0, h * 1.5, -0.12, -0.03, bd); else rect(mb, w, 0, w.len, 0, h * 1.5, -0.03, bd); }
    if (FINE == KIT_FAR) { if (h > 1.5) { const Wall w = {o - r * (W / 2) - UP * (h / 2), r, n, W}; rect(mb, w, 0, W, 0, h, 0, scale(c, 0.7)); } return; }
    letters(mb, o, r * (W / m_max(W0, 0.01)), UP, n, t.text, h, h * 0.13, 2.0, c);
    if (t.form == 1) {                                              // the frame: posts, rails and braces behind the letters
        const Col ir = Col{52, 52, 54, 255}; const int np = (int)(W / 3) + 1;
        for (int k = 0; k <= np; k++) { const V3 a = o + r * (-W / 2 + W * k / np) - n * 0.15; bar(mb, a - UP * (h / 2 + 1.2), a + UP * (h / 2), 0.05, ir); if (FINE == KIT_CLOSE) bar(mb, a + UP * (h / 4), a - n * 1.6 - UP * (h / 2 + 1.2), 0.04, ir); }
        for (int k = 0; k < 2; k++) { const V3 a = o - n * 0.15 + UP * (k ? h / 2 : -h / 2 - 0.15); bar(mb, a - r * (W / 2), a + r * (W / 2), 0.05, ir); }
    }
}
void thing(MeshBuilder& mb, const KitThing& t) {
    const Col c = pal(t.col); const float* v = t.v; const bool close = FINE == KIT_CLOSE, far = FINE == KIT_FAR; const int R = close ? 14 : far ? 6 : 9; Wall w = {}; if (t.face >= 0) w = wall_of(KIT_FACE[t.face]);
    // A figure on a roof is put together from a hundred small bodies (the Spirit of Progress on Montgomery Ward's tower): one under a metre is left out far off, and has few sides until one is beside it
    const bool round = t.kind == KT_DOME || t.kind == KT_SPIRE; const double most = round ? m_max(v[4], v[3] - v[2]) : t.kind == KT_BOX ? m_max(m_max(v[2] - v[0], v[3] - v[1]), v[5] - v[4]) : 99; const bool small = !close && round && v[4] < 0.75;
    if (far && most < 1.0) return;
    switch (t.kind) {
    case KT_TANK: {                                                 // x, z, y0, legs, d, h: a wooden tank with its hoops on an iron stand
        const double x = v[0], z = v[1], y = v[2] + v[3], r = v[4] / 2, h = v[5]; const Col ir = Col{54, 52, 52, 255};
        if (v[3] > 0.3) { const int n = far ? 0 : 4; for (int k = 0; k < n; k++) { const double a = PI / 4 + k * PI / 2; bar(mb, P(x + r * 0.8 * m_cos(a), z + r * 0.8 * m_sin(a), v[2] - 0.8), P(x + r * 0.8 * m_cos(a), z + r * 0.8 * m_sin(a), y), 0.09, ir);
            if (close) { const double b = a + PI / 2; bar(mb, P(x + r * 0.8 * m_cos(a), z + r * 0.8 * m_sin(a), v[2]), P(x + r * 0.8 * m_cos(b), z + r * 0.8 * m_sin(b), y), 0.03, ir); } } }
        drum(mb, x, z, r, r * 0.96, R, y, y + h, c, false); drum(mb, x, z, r * 1.04, 0, R, y + h, y + h * 1.0 + r * 0.55, scale(c, 0.72), false);
        if (close) { for (int k = 1; k < 6; k++) drum(mb, x, z, r * 1.012, r * 1.012, R, y + h * k / 6 - 0.04, y + h * k / 6 + 0.04, ir, false); }
        drum(mb, x, z, r, r, R, y - 0.12, y, ir, false);
        // the words painted round it, a letter to its own strip of the staves ('/' between two lines): twice round, so that they are read from both sides
        if (t.text && t.text[0] && !far) {
            char line[3][24]; int nl = 1, m = 0; for (const char* q = t.text; *q && m < 23; q++) { if (*q == '/' && nl < 3) { line[nl - 1][m] = 0; nl++; m = 0; } else line[nl - 1][m++] = *q; } line[nl - 1][m] = 0;
            const double lh0 = v[6] > 0.2 ? v[6] : m_min(1.4, h * 0.5 / nl), a0 = v[7] * PI / 180; const Col lc = t.board != KIT_NONE ? pal(t.board) : Col{226, 224, 214, 255};
            for (int l = 0; l < nl; l++) {
                // a word keeps to the third of the tank that one sees at once: narrower letters first (to six tenths), then smaller ones
                const double fit = m_min(1.0, 2.1 * r / m_max(0.1, line_width(line[l], lh0, 2.0))), squeeze = m_max(fit, 0.6), lh = lh0 * fit / squeeze;
                const double yy = y + h * 0.56 + ((nl - 1) * 0.5 - l) * lh0 * 1.5, half = line_width(line[l], lh, 2.0) * squeeze / 2;
                for (int e = 0; e < 2; e++) { double pen = -half; for (const char* q = line[l]; *q; q++) { const char one[2] = {*q, 0}; const double w = line_width(one, lh, 2.0) * squeeze, g = a0 + e * PI - (pen + w / 2) / r; pen += w + 2.0 * lh / 6 * squeeze; if (*q == ' ') continue;
                    const V3 nn = E * m_cos(g) + S * m_sin(g), rt = normalize(cross(nn * -1.0, UP)); letters(mb, P(x, z, yy) + nn * (r * 1.02 + 0.03), rt * squeeze, UP, nn, one, lh, lh * 0.14, 2.0, lc); } }
            }
        }
        break; }
    case KT_STACK: {                                                // x, z, y0, y1, d0, d1; n: square; form: what comes out of it (smoke.h)
        const double x = v[0], z = v[1]; const Col dk = Col{30, 28, 27, 255};
        smoke_from(P(x, z, v[3]), v[5] * 0.42, t.form);
        if (t.n) { const double a = v[4] / 2, b = v[5] / 2; const Wall q[4] = {{P(x - a, z + a, 0), E, S, 2 * a}, {P(x + a, z - a, 0), E * -1.0, S * -1.0, 2 * a}, {P(x + a, z + a, 0), S * -1.0, E, 2 * a}, {P(x - a, z - a, 0), S, E * -1.0, 2 * a}};
            for (int k = 0; k < 4; k++) face(mb, q[k].W(0, v[2]), q[k].W(2 * a, v[2]), q[k].W(2 * a - (a - b), v[3], b - a), q[k].W(a - b, v[3], b - a), c, q[k].n);
            box(mb, x - b * 1.12, x + b * 1.12, z - b * 1.12, z + b * 1.12, v[3] - b * 0.9, v[3], scale(c, 0.9), dk); }
        else { drum(mb, x, z, v[4] / 2, v[5] / 2, R, v[2], v[3], c, true, 0, dk); if (!far) drum(mb, x, z, v[5] / 2 * 1.12, v[5] / 2 * 1.14, R, v[3] - v[5] * 0.6, v[3] + 0.02, scale(c, 0.9), true, 0, dk); }
        if (t.text && t.text[0] && !far) { const int n = count(t.text); const double lh = m_min((v[3] - v[2]) * 0.6 / n, v[5] * 0.8);
            for (int e = 0; e < 4; e++) { const V3 nn = e == 0 ? E : e == 1 ? S : e == 2 ? E * -1.0 : S * -1.0; for (int k = 0; k < n; k++) { char q[2] = {t.text[k], 0}; const double y = v[3] - (v[3] - v[2]) * 0.12 - (k + 0.5) * lh * 1.25; const double f = (y - v[2]) / (v[3] - v[2]), rr = v[4] / 2 + (v[5] - v[4]) / 2 * f; if (q[0] != ' ') letters(mb, P(x, z, y) + nn * (rr + 0.05), normalize(cross(nn * -1.0, UP)), UP, nn, q, lh, lh * 0.14, 1.5, Col{222, 218, 206, 255}); } } }
        break; }
    case KT_SIGN: sign(mb, t); break;
    case KT_CLOCK: {                                                // s, y, d
        const double r = v[2] / 2; const Col dial = t.lit ? lamp(Col{230, 224, 204, 255}, 0.45) : Col{226, 222, 208, 255}; if (far && r < 1.2) break;
        auto disc = [&](V3 o, V3 n, V3 rt) {
            const int N = close ? 20 : 12;
            for (int k = 0; k < N; k++) { const double a = 2 * PI * k / N, b = 2 * PI * (k + 1) / N; auto Q = [&](double rad, double g, double d) { return o + rt * (rad * m_cos(g)) + UP * (rad * m_sin(g)) + n * d; };
                tri(mb, o + n * 0.05, Q(r * 0.9, a, 0.05), Q(r * 0.9, b, 0.05), dial, n); face(mb, Q(r * 0.88, a, 0.07), Q(r * 0.88, b, 0.07), Q(r, b, 0.07), Q(r, a, 0.07), c, n); face(mb, Q(r, a, 0.07), Q(r, b, 0.07), Q(r, b, -0.1), Q(r, a, -0.1), c, Q(r, (a + b) / 2, 0) - o); }
            if (!far) { const double hh = 10.15 / 12 * 2 * PI, mm = 0.15 * 2 * PI; const V3 dh = rt * m_sin(hh) + UP * m_cos(hh), dm = rt * m_sin(mm) + UP * m_cos(mm); bar(mb, o + n * 0.09, o + n * 0.09 + dh * (r * 0.5), r * 0.05, Col{24, 22, 22, 255}); bar(mb, o + n * 0.09, o + n * 0.09 + dm * (r * 0.78), r * 0.035, Col{24, 22, 22, 255}); }
        };
        if (t.form == 1) {                                          // on a bracket, square to the wall: a dial each way
            const V3 o = w.W(v[0], v[1], r + 0.7); disc(o + w.t * 0.32, w.t, w.n * -1.0); disc(o - w.t * 0.32, w.t * -1.0, w.n); block(mb, w, v[0] - 0.3, v[0] + 0.3, v[1] - r * 1.05, v[1] + r * 1.05, 0.7, 0.7 + 2 * r, c); bar(mb, w.W(v[0], v[1] + r * 1.3, 0), w.W(v[0], v[1] + r * 1.3, r + 0.7), 0.08, c); bar(mb, w.W(v[0], v[1] + r * 1.3, r + 0.7), w.W(v[0], v[1] + r, r + 0.7), 0.08, c);
        } else disc(w.W(v[0], v[1], 0.06), w.n, normalize(cross(w.n * -1.0, UP)));
        break; }
    case KT_MARQUEE: {                                              // s0, s1, y, h, out: over the walk, its edge lettered, its underside lit
        if (far) break;
        block(mb, w, v[0], v[1], v[2], v[2] + v[3], 0.05, v[4], c); const double y = v[2] + v[3] / 2, lh = m_min(v[3] * 0.62, 1.4);
        face(mb, w.W(v[0] + 0.1, v[2] - 0.02, 0.1), w.W(v[1] - 0.1, v[2] - 0.02, 0.1), w.W(v[1] - 0.1, v[2] - 0.02, v[4] - 0.1), w.W(v[0] + 0.1, v[2] - 0.02, v[4] - 0.1), t.lit ? lamp(Col{212, 200, 170, 255}, 0.02) : scale(c, 0.7), UP * -1.0, t.lit ? 2 : 1);
        if (t.text && t.text[0]) { const double W = line_width(t.text, lh, 2.0), k = m_min(1.0, (v[1] - v[0]) * 0.9 / W); const Col lc = t.lit ? lamp(Col{244, 232, 196, 255}, 0.02) : Col{232, 226, 206, 255}; letters(mb, w.W((v[0] + v[1]) / 2, y, v[4] + 0.04), w.t, UP, w.n, t.text, lh * k, lh * k * 0.14, 2.0, lc); }
        if (close) { const double g = 0.10; for (int e = 0; e < 2; e++) { const double yy = e ? v[2] + v[3] - 0.12 : v[2] + 0.12; const int n = (int)((v[1] - v[0]) / 0.45); for (int k = 0; k < n; k++) { const double s = v[0] + (v[1] - v[0]) * (k + 0.5) / n; rect(mb, w, s - g / 2, s + g / 2, yy - g / 2, yy + g / 2, v[4] + 0.03, t.lit ? lamp(Col{250, 240, 208, 255}, 0.02) : Col{200, 196, 180, 255}); } }
            for (int e = 0; e < 2; e++) bar(mb, w.W(v[0] + 0.4 + e * (v[1] - v[0] - 0.8), v[2] + v[3], v[4] - 0.3), w.W(v[0] + 0.4 + e * (v[1] - v[0] - 0.8), v[2] + v[3] + v[4] * 0.6, 0), 0.04, Col{50, 50, 52, 255}); }
        break; }
    case KT_CANOPY: {                                               // s0, s1, y, h, out: a thin entrance canopy hung on rods
        if (far) break;
        block(mb, w, v[0], v[1], v[2], v[2] + m_max(v[3], 0.18), 0.03, v[4], c);
        if (close) for (int e = 0; e < 2; e++) bar(mb, w.W(v[0] + 0.3 + e * (v[1] - v[0] - 0.6), v[2] + 0.1, v[4] - 0.2), w.W(v[0] + 0.3 + e * (v[1] - v[0] - 0.6), v[2] + v[4] * 0.8 + 0.2, 0), 0.03, Col{50, 50, 52, 255});
        break; }
    case KT_ARCH: {                                                 // s, w, y0, y1, deep; form: the head; n: the filling (0 a door, 1 glass, 2 open, 3 dark)
        const double s = v[0], hw = v[1] / 2, y0 = m_max(v[2], v[2] < 0.5 ? 0.0 : v[2]), y1 = v[3], r = t.form ? arch_rise(t.form, v[1], y1 - y0) : 0, ys = y1 - r, d = 0.05; const Col g = t.n == 1 ? glass(KIT_HALL, FID, 1, 1) : t.n == 0 ? Col{52, 38, 28, 255} : Col{22, 22, 24, 255};
        if (far && v[1] < 4) break;
        const int N = t.form ? (close ? 10 : 6) : 0; const double sr = close ? 0.35 : 0.0;
        if (sr > 0) { rect(mb, w, s - hw - sr, s - hw, y0, ys, d + 0.10, c); rect(mb, w, s + hw, s + hw + sr, y0, ys, d + 0.10, c); if (!N) rect(mb, w, s - hw - sr, s + hw + sr, ys, ys + sr, d + 0.10, c);
            face(mb, w.W(s - hw, y0, d + 0.10), w.W(s - hw, ys, d + 0.10), w.W(s - hw, ys, 0.02), w.W(s - hw, y0, 0.02), scale(c, 0.8), w.t); face(mb, w.W(s + hw, y0, d + 0.10), w.W(s + hw, ys, d + 0.10), w.W(s + hw, ys, 0.02), w.W(s + hw, y0, 0.02), scale(c, 0.8), w.t * -1.0); }
        rect(mb, w, s - hw, s + hw, y0, ys, 0.04, g);
        for (int k = 0; k < N; k++) { const double a = -1 + 2.0 * k / N, b = -1 + 2.0 * (k + 1) / N, ya = ys + r * arch_at(t.form, a), yb = ys + r * arch_at(t.form, b);
            face(mb, w.W(s + a * hw, ys, 0.04), w.W(s + b * hw, ys, 0.04), w.W(s + b * hw, yb + 1e-4, 0.04), w.W(s + a * hw, ya + 1e-4, 0.04), g, w.n);
            if (sr > 0) { const double q = (hw + sr) / hw; face(mb, w.W(s + a * hw, ya, d + 0.10), w.W(s + b * hw, yb, d + 0.10), w.W(s + b * hw * q, ys + (yb - ys) * (r + sr) / r, d + 0.10), w.W(s + a * hw * q, ys + (ya - ys) * (r + sr) / r, d + 0.10), c, w.n); } }
        if (close && t.n < 2) { const Col m = t.n ? Col{66, 66, 62, 255} : Col{30, 22, 17, 255}; const int nv = (int)(v[1] / 1.2); for (int q = 1; q < nv; q++) { const double x = -1 + 2.0 * q / nv; rect(mb, w, s + x * hw - 0.04, s + x * hw + 0.04, y0, ys + (N ? r * arch_at(t.form, x) : 0), 0.07, m); } rect(mb, w, s - hw, s + hw, ys - 0.05, ys + 0.05, 0.08, m); if (t.n == 0 && ys - y0 > 3.4) rect(mb, w, s - hw, s + hw, y0 + 2.5, y0 + 2.62, 0.08, m); }
        break; }
    case KT_PANEL: if (!far) { if (v[4] > 0.04) block(mb, w, v[0], v[1], v[2], v[3], 0.0, v[4], c); else laid(mb, w, v[0], v[1], v[2], v[3], 0, 3, 3, 3, c); } break;      // s0, s1, y0, y1, out
    case KT_COLUMNS: for (int k = 0; k < t.n; k++) { if (far) break; const double s = v[0] + (v[1] - v[0]) * (t.n > 1 ? (double)k / (t.n - 1) : 0.5); double x, z; uv_of(w, s, v[5] > 0 ? v[5] : v[4] / 2 + 0.1, x, z); column(mb, x, z, v[4] / 2, m_max(v[2], v[2] < 0.5 ? 0.0 : v[2]), v[3], t.form, c); } break;      // s0, s1, y0, y1, d, out
    case KT_PEDIMENT: {                                             // s0, s1, y, h, out
        const double o = m_max(v[4], 0.15), m = (v[0] + v[1]) / 2; tri(mb, w.W(v[0], v[2], o), w.W(v[1], v[2], o), w.W(m, v[2] + v[3], o), c, w.n); const Col rc = scale(c, 0.9);
        face(mb, w.W(v[0], v[2], o + 0.1), w.W(m, v[2] + v[3], o + 0.1), w.W(m, v[2] + v[3], -0.3), w.W(v[0], v[2], -0.3), rc, UP + w.t * -0.3); face(mb, w.W(v[1], v[2], o + 0.1), w.W(m, v[2] + v[3], o + 0.1), w.W(m, v[2] + v[3], -0.3), w.W(v[1], v[2], -0.3), rc, UP + w.t * 0.3);
        if (o > 0.2) { face(mb, w.W(v[0], v[2], 0), w.W(v[1], v[2], 0), w.W(v[1], v[2], o), w.W(v[0], v[2], o), scale(c, 0.66), UP * -1.0); } break; }
    case KT_RAIL: {                                                 // s0, s1, y, h: a balustrade
        if (far) break;
        const double L = v[1] - v[0]; block(mb, w, v[0], v[1], v[2] + v[3] - 0.18, v[2] + v[3], -0.28, 0.02, c); if (!close) { rect(mb, w, v[0], v[1], v[2], v[2] + v[3] - 0.18, -0.12, scale(c, 0.8)); break; }
        block(mb, w, v[0], v[1], v[2], v[2] + 0.15, -0.28, 0.02, c); const int n = (int)(L / 0.45); for (int k = 0; k < n; k++) { const double s = v[0] + L * (k + 0.5) / n; const bool post = k % 9 == 0; block(mb, w, s - (post ? 0.22 : 0.08), s + (post ? 0.22 : 0.08), v[2] + 0.15, v[2] + v[3] - 0.18, post ? -0.28 : -0.21, post ? 0.02 : -0.05, scale(c, post ? 1.0 : 0.92), false); } break; }
    case KT_ESCAPE: {                                               // s, w, y0, y1, step: balconies and the ladders between them
        if (far) break;
        const double a = v[0] - v[1] / 2, b = v[0] + v[1] / 2, st = v[4] > 1 ? v[4] : 3.6; bool up = true;
        for (double y = v[2]; y < v[3] + 0.1; y += st, up = !up) {
            face(mb, w.W(a, y, 0), w.W(b, y, 0), w.W(b, y, 1.0), w.W(a, y, 1.0), scale(c, 0.9), UP);
            for (int e = 1; e <= (close ? 2 : 1); e++) bar(mb, w.W(a, y + 0.5 * e + (close ? 0 : 0.5), 1.0), w.W(b, y + 0.5 * e + (close ? 0 : 0.5), 1.0), 0.03, c);
            if (close) for (int e = 0; e < 2; e++) { bar(mb, w.W(e ? b : a, y, 1.0), w.W(e ? b : a, y + 1.0, 1.0), 0.03, c); bar(mb, w.W(e ? b : a, y + 1.0, 1.0), w.W(e ? b : a, y + 1.0, 0), 0.03, c); }
            if (y + st < v[3] + 0.1) for (int e = 0; e < (close ? 2 : 1); e++) bar(mb, w.W(up ? a + 0.4 : b - 0.4, y, 0.35 + 0.4 * e), w.W(up ? b - 0.4 : a + 0.4, y + st, 0.35 + 0.4 * e), 0.05, c);
        } break; }
    case KT_SPIRE: { const int n = small && t.n != 4 ? 5 : t.n ? t.n : 8; drum(mb, v[0], v[1], v[4] / 2 * (n == 4 ? 1.41421356 : 1.0), 0, n, v[2], v[3], c, false, n == 4 ? PI / 4 : PI / n); break; }      // x, z, y0, y1, d
    case KT_DOME: { const int n = small ? 6 : t.n > 4 ? (far ? 8 : t.n) : R + 2, L = small ? 2 : far ? 3 : close ? 6 : 4; for (int k = 0; k < L; k++) { const double a = PI / 2 * k / L, b = PI / 2 * (k + 1) / L; drum(mb, v[0], v[1], v[4] / 2 * m_cos(a), k + 1 == L ? 0 : v[4] / 2 * m_cos(b), n, v[2] + (v[3] - v[2]) * m_sin(a), v[2] + (v[3] - v[2]) * m_sin(b), k % 2 && close ? scale(c, 0.97) : c, false); } break; }
    case KT_LANTERN: {                                              // x, z, y0, y1, d; n sides. open: seen through, a column of that thickness at each corner and a pier in place of every third one's neighbour
        const int n = t.n ? t.n : 8; const double r = v[4] / 2 * (n == 4 ? 1.41421356 : 1.0), tu = n == 4 ? PI / 4 : PI / n;
        if (v[5] > 0 && !far) {
            const double p = v[5] / 2, q = r - p;
            for (int k = 0; k < n; k++) {
                const double a = tu + 2 * PI * k / n, x = v[0] + q * m_cos(a), z = v[1] + q * m_sin(a); const bool pier = n >= 8 && k % (n / 4) == 0;
                if (pier) drum(mb, x, z, p * 2.0, p * 2.0, 4, v[2], v[3], c, false, a + PI / 4);
                else { drum(mb, x, z, p, p * 0.86, close ? 8 : 5, v[2], v[3] - p * 2, c, false); drum(mb, x, z, p * 0.9, p * 1.45, close ? 8 : 5, v[3] - p * 2, v[3], c, false); }
            }
            break;
        }
        drum(mb, v[0], v[1], r, r, n, v[2], v[3], c, true, tu); if (!far) { drum(mb, v[0], v[1], r * 1.1, r * 1.1, n, v[3] - 0.25, v[3], c, true, tu); for (int k = 0; k < n; k++) { const double a = tu + 2 * PI * (k + 0.5) / n, ap = r * m_cos(PI / n), hw = r * m_sin(PI / n) * 0.55; const Wall q = {P(v[0] + ap * m_cos(a), v[1] + ap * m_sin(a), 0), H(m_sin(a), -m_cos(a)), H(m_cos(a), m_sin(a)), 1}; laid(mb, q, -hw, hw, v[2] + (v[3] - v[2]) * 0.18, v[3] - (v[3] - v[2]) * 0.2, 0, 1, 1, 1, glass(KIT_DARK, FID, k, 0)); } }
        break; }
    case KT_URN: if (!far) { const double r = v[3] * 0.28; drum(mb, v[0], v[1], r * 0.5, r, close ? 8 : 5, v[2], v[2] + v[3] * 0.55, c, false); drum(mb, v[0], v[1], r, r * 0.2, close ? 8 : 5, v[2] + v[3] * 0.55, v[2] + v[3], c, true); } break;      // x, z, y, h
    case KT_FINIAL: if (!far) drum(mb, v[0], v[1], m_max(0.12, v[3] * 0.10), 0, 5, v[2], v[2] + v[3], c, false); break;
    case KT_STATUE: if (!far) { const double h = v[3]; drum(mb, v[0], v[1], h * 0.17, h * 0.13, 6, v[2], v[2] + h * 0.8, c, true); drum(mb, v[0], v[1], h * 0.05, h * 0.08, 6, v[2] + h * 0.8, v[2] + h * 0.9, c, false); drum(mb, v[0], v[1], h * 0.08, h * 0.02, 6, v[2] + h * 0.9, v[2] + h, c, true); } break;
    case KT_CROSS: if (!far) { const double h = v[3], q = h * 0.05; box(mb, v[0] - q, v[0] + q, v[1] - q, v[1] + q, v[2], v[2] + h, c, c); box(mb, v[0] - h * 0.28, v[0] + h * 0.28, v[1] - q, v[1] + q, v[2] + h * 0.62, v[2] + h * 0.72, c, c); } break;
    case KT_FLAGPOLE: if (!far) { bar(mb, P(v[0], v[1], v[2]), P(v[0], v[1], v[2] + v[3]), 0.09, c); drum(mb, v[0], v[1], 0.2, 0.02, 5, v[2] + v[3], v[2] + v[3] + 0.3, Col{186, 150, 66, 255}, false); } break;
    case KT_BOX: box(mb, v[0], v[2], v[1], v[3], v[4] < 0.5 ? -FOOT : v[4], v[5], c, scale(c, 0.7)); if (close && v[4] > 0.5) foot_of(mb, v[0], v[2], v[1], v[3], v[4] + 0.012, scale(c, 0.8));      // x0, z0, x1, z1, y0, y1; form: a chimney's smoke
        if (t.form) smoke_from(P((v[0] + v[2]) / 2, (v[1] + v[3]) / 2, v[5]), 0.42 * m_sqrt((v[2] - v[0]) * (v[3] - v[1])), t.form);
        break;
    case KT_BRIDGE: {                                               // from x, z to x, z, y0, y1, w: a covered way over a street
        const V3 a = P(v[0], v[1], 0), b = P(v[2], v[3], 0); const double L = length(b - a), hw = v[6] / 2; if (L < 0.5) break; const V3 tt = normalize(b - a), q = normalize(cross(tt, UP));
        for (int e = -1; e <= 1; e += 2) { const Wall s = {(e < 0 ? b : a) + q * (hw * e) - UP * 0.0, e < 0 ? tt * -1.0 : tt, q * (double)e, L}; Wall s2 = s; if (dot(cross(s.t, UP), s.n) < 0) { s2.o = s.o + s.t * L; s2.t = s.t * -1.0; }
            rect(mb, s2, 0, L, v[4], v[5], 0, c); if (!far) { const int n = (int)(L / 2.4) + 1; for (int k = 0; k < n; k++) pane(mb, s2, L * k / n + 0.3, L * (k + 1) / n - 0.3, v[4] + 1.0, v[5] - 0.5, 0, glass(KIT_OFFICE, FID, k, e), c); } }
        face(mb, a + q * hw + UP * v[5], b + q * hw + UP * v[5], b - q * hw + UP * v[5], a - q * hw + UP * v[5], scale(c, 0.7), UP); face(mb, a + q * hw + UP * v[4], b + q * hw + UP * v[4], b - q * hw + UP * v[4], a - q * hw + UP * v[4], scale(c, 0.55), UP * -1.0); break; }
    case KT_PLATFORM_CANOPY: {                                      // x0, z0, x1, z1, y, rise; n posts along it
        const double x0 = v[0], z0 = v[1], x1 = v[2], z1 = v[3], y = v[4], r = m_max(v[5], 0.05); const bool ew = x1 - x0 >= z1 - z0; const double m = ew ? (z0 + z1) / 2 : (x0 + x1) / 2;
        for (int e = 0; e < 2; e++) { const double q = e ? (ew ? z1 : x1) : (ew ? z0 : x0); const V3 a = ew ? P(x0, q, y) : P(q, z0, y), b = ew ? P(x1, q, y) : P(q, z1, y), cc = ew ? P(x1, m, y + r) : P(m, z1, y + r), d = ew ? P(x0, m, y + r) : P(m, z0, y + r);
            face(mb, a, b, cc, d, c, UP); face(mb, a - UP * 0.12, b - UP * 0.12, cc - UP * 0.12, d - UP * 0.12, scale(c, 0.7), UP * -1.0); face(mb, a - UP * 0.12, b - UP * 0.12, b, a, scale(c, 1.1), (ew ? S : E) * (e ? 1.0 : -1.0)); }
        if (!far) for (int k = 0; k < t.n; k++) { const double f = (k + 0.5) / t.n; const V3 p = ew ? P(x0 + (x1 - x0) * f, m, 0) : P(m, z0 + (z1 - z0) * f, 0); bar(mb, p - UP * FOOT, p + UP * (y + r - 0.1), 0.10, scale(c, 0.62)); if (close) for (int e = -1; e <= 1; e += 2) bar(mb, p + UP * (y - 0.9), p + (ew ? S : E) * (e * (ew ? z1 - z0 : x1 - x0) * 0.36) + UP * (y + r * 0.3), 0.06, scale(c, 0.62)); } break; }
    }
}
}      // namespace

void kit_model(MeshBuilder& mb, int k, V3 c, double ex, double ez, int fine, double foot) {
    if (k < 0 || k >= NKIT) return;
    const KitBuilding& B = KIT_BUILDING[k];
    C = c; E = V3{ex, 0, ez}; S = V3{-ez, 0, ex}; FINE = fine; SEED = k * 7 + 3; PAL = KIT_PAL + B.pal; FOOT = foot; FID = 0;
    for (int i = 0; i < B.nmass; i++) {
        const KitMass& m = KIT_MASS[B.mass + i]; ROOM = i;
        for (int f = 0; f < m.nface; f++) wall(mb, KIT_FACE[m.face + f], m);
        for (int q = 0; q < m.npoly; q++) {
            const KitPoly& p = KIT_POLY[m.poly + q]; if (p.kind == 3 && FINE == KIT_FAR) continue; V3 v[4]; for (int j = 0; j < 4; j++) v[j] = P(p.p[j][0], p.p[j][1], p.p[j][2]);
            const Col col = p.kind == 1 ? glass(KIT_LOFT, 900 + i, q, 0) : pal(p.col); const V3 n = p.kind == 3 ? UP * -1.0 : cross(v[1] - v[0], v[2] - v[0]);
            // (which way it looks: up, or, an upright one, out from the mass's middle: the generator gives its corners round that way)
            if (length(v[3] - v[2]) < 1e-3) tri(mb, v[0], v[1], v[2], col, n); else face(mb, v[0], v[1], v[2], v[3], col, n);
        }
    }
    for (int i = 0; i < B.noriel; i++) oriel(mb, KIT_ORIEL[B.oriel + i]);
    for (int i = 0; i < B.nthing; i++) { ROOM = 400 + i; thing(mb, KIT_THING[B.thing + i]); }
}
