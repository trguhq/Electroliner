// Switch (interlocking) towers: one tower drawn from a row of settings.
//
// Made general from Tower 18's model (src/tower18.cpp), which stays as it is: the same members drawn by the same means, their
// measures and colours taken from the row (switch_tower.h; the rows are tools/build_switch_towers.py's, from the records in
// data/switch_towers*.json, where each tower's sources are named and what is ESTIMATED or ASSUMED is said).
//
// What a row can ask for:
//  - a building of one or two storeys on a rectangle, of wood, sheet metal, brick, concrete or stucco, in its own colours;
//    the operating room above, its windows holes through the walls with clear glass in them (see-through, in the section's
//    own mesh, as Tower 18's and the depots' is), each with its reveals, casing, sashes and meeting rails; the lower storey's
//    windows dark panes (relays and air below: not drawn inside); doors; a bay on the upper floor, canted or square, on
//    brackets; a band between the storeys with a sill course; corner and base boards on a frame building;
//  - a roof hipped, gabled, flat or of one slope, of standing-seam metal or plain, with its eaves, soffit and fascia; an iron
//    stovepipe or a brick stack; canvas awnings; a name board; a lean-to;
//  - an outside stair to the upper floor, straight or with a lower landing and a turn, open or boarded in underneath;
//  - what it stands on: planking on floor beams run to the girders of the 'L' track beside it (with columns of its own
//    where no track stands on the far side), brackets off the side of the structure, a concrete base on the ground, legs
//    over the ground or down to a platform, or a platform's own deck;
//  - the room: an interlocking machine against the wall toward the track (a desk-high case with small levers over a panel
//    of indication lights, or a frame of tall levers), a stool, a desk with the train sheet, a telephone and a lamp, a chair,
//    a stove under the pipe, lamps hung from the ceiling. Every face of the room is a surface its lamps light (a normal of
//    length 2 and the lamps' threshold in its alpha, gfx.h), so that after dark the room shows through the glass in its own
//    lamplight, exactly as Tower 18's does; a lamp or two outside on goosenecks light what stands under them vertex by
//    vertex. A tower not manned after dark keeps its room and stays dark.
//  - far off, a plain form: the masses, the roof, the upper windows as panes that light at dusk.
// ASSUMED for every tower unless its record says otherwise: the room's furniture and its places, the room's colours, the
// steel under a tower on the structure. No figure is drawn (the model has none anywhere).
#include "switch_tower.h"
#include "scene.h"
#include "line.h"
#include "world.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
const u8 LIT = 5;                                            // a tower's lamps: on from dusk (an opaque vertex's alpha is its lamp's threshold)
const double WT = 0.12, FASCIA = 0.16;                       // a wall's thickness; the fascia's depth at the eaves

// colours every tower shares (red, green, blue of 255; the last 255: no lamp)
const Col PLANK = {92, 77, 61, 255}, STEEL = {69, 54, 43, 255}, IRON = {30, 30, 31, 255}, WHITE = {226, 224, 214, 255};
const Col PANE = {26, 33, 38, 255}, TREAD = {84, 71, 56, 255}, CONC = {150, 147, 138, 255}, BRICK = {112, 62, 48, 255};
const Col INWALL = {69, 79, 66, 255}, INCEIL = {133, 128, 107, 255}, INFLOOR = {61, 51, 41, 255}, MACHINE = {22, 22, 24, 255};
const Col WOOD = {92, 66, 43, 255}, PAPER = {214, 208, 190, 255}, BULB = {255, 236, 190, 255}, SHADE = {150, 146, 132, 255};
const Col CLEAR = {87, 107, 117, 77};                        // window glass, lightly tinted (drawn see-through; the depots' and Tower 18's)

struct Ctx {
    MeshBuilder* m;                                          // opaque faces
    MeshBuilder* g;                                          // the glass (null: none)
    V3 o, e, s;                                              // the building's middle at the lower floor's level; its own east; its own south
    bool snow, lit;                                          // the season's snow lies; its lamps burn after dark
    const SwitchTower* w;
    Col body, body2, trim, sash, soffit, roof, seam;
    double XW, XE, ZN, ZS, Y1, YB, YH, YE, YC;               // the plan; the upper floor, sill, window head, eaves, ceiling
    double LW, LE, LN, LS;                                   // the plan of the storeys below (within the other, or the same)
    double gnd;                                              // the ground under it, against the lower floor (a tower on the ground)
    bool over;                                               // the operating storey overhangs what is below it
    bool hang;                                               // a tower "on the ground" where the model has none near its floor (between tracks carried on steel, on a bridge): its base stops short
    bool frame, band;                                        // a frame building (corner boards, mouldings); a band between two storeys
    V3 P(double a, double b, double y) const { return o + e * a + s * b + UP * y; }
    V3 H(double a, double b) const { return e * a + s * b; }
};
Col snowed(const Ctx& t, Col c, double k) {
    if (!t.snow) return c;
    return {(u8)(c.r + (222 - c.r) * k), (u8)(c.g + (227 - c.g) * k), (u8)(c.b + (238 - c.b) * k), c.a};
}
Col bulb(const Ctx& t) { Col c = BULB; if (t.lit) c.a = LIT; return c; }
// A flat face turned to look along `want`. lit: a surface the tower's lamps light from dusk; else it has daylight only.
void face(const Ctx& t, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, bool lit = false) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 x = a; a = d; d = x; x = b; b = c; c = x; n = n * -1.0; }
    lit = lit && t.lit;
    n = normalize(n) * (lit ? 2.0 : 1.0); if (lit) col.a = LIT;
    u32 i = t.m->vert(a, n, col); t.m->vert(b, n, col); t.m->vert(c, n, col); t.m->vert(d, n, col);
    t.m->tri(i, i + 1, i + 2); t.m->tri(i, i + 2, i + 3);
}
void tri(const Ctx& t, V3 a, V3 b, V3 c, Col col, V3 want, bool lit = false) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 x = b; b = c; c = x; n = n * -1.0; }
    lit = lit && t.lit;
    n = normalize(n) * (lit ? 2.0 : 1.0); if (lit) col.a = LIT;
    t.m->tri(t.m->vert(a, n, col), t.m->vert(b, n, col), t.m->vert(c, n, col));
}
void glass(const Ctx& t, V3 a, V3 b, V3 c, V3 d, V3 want) {
    if (!t.g) return;
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 x = a; a = d; d = x; x = b; b = c; c = x; n = n * -1.0; }
    n = normalize(n);
    u32 i = t.g->vert(a, n, CLEAR); t.g->vert(b, n, CLEAR); t.g->vert(c, n, CLEAR); t.g->vert(d, n, CLEAR);
    t.g->tri(i, i + 1, i + 2, true); t.g->tri(i, i + 2, i + 3, true);
}
enum { NO_TOP = 1, NO_BOT = 2, NO_E = 4, NO_W = 8, NO_S = 16, NO_N = 32 };
// a box square to the frame
void bx(const Ctx& t, double a0, double a1, double b0, double b1, double y0, double y1, Col c, bool lit = false, int skip = NO_BOT) {
    if (!(skip & NO_S)) face(t, t.P(a0, b1, y0), t.P(a1, b1, y0), t.P(a1, b1, y1), t.P(a0, b1, y1), c, t.s, lit);
    if (!(skip & NO_N)) face(t, t.P(a0, b0, y0), t.P(a1, b0, y0), t.P(a1, b0, y1), t.P(a0, b0, y1), scale(c, 0.95), t.s * -1.0, lit);
    if (!(skip & NO_E)) face(t, t.P(a1, b0, y0), t.P(a1, b1, y0), t.P(a1, b1, y1), t.P(a1, b0, y1), scale(c, 0.92), t.e, lit);
    if (!(skip & NO_W)) face(t, t.P(a0, b0, y0), t.P(a0, b1, y0), t.P(a0, b1, y1), t.P(a0, b0, y1), scale(c, 0.92), t.e * -1.0, lit);
    if (!(skip & NO_TOP)) face(t, t.P(a0, b0, y1), t.P(a1, b0, y1), t.P(a1, b1, y1), t.P(a0, b1, y1), c, UP, lit);
    if (!(skip & NO_BOT)) face(t, t.P(a0, b0, y0), t.P(a1, b0, y0), t.P(a1, b1, y0), t.P(a0, b1, y0), scale(c, 0.7), UP * -1.0, lit);
}
// a square bar from a to b, r its half width
void bar(const Ctx& t, V3 a, V3 b, double r, Col c, bool lit = false) {
    const V3 d = normalize(b - a);
    const V3 x = normalize(cross(d, m_abs(d.y) > 0.9 ? t.e : UP)), y = cross(x, d);
    const V3 q[4] = {(x + y) * r, (y - x) * r, (x + y) * -r, (x - y) * r};
    for (int k = 0; k < 4; k++) face(t, a + q[k], a + q[(k + 1) % 4], b + q[(k + 1) % 4], b + q[k], scale(c, 0.88 + 0.12 * (k % 2)), q[k] + q[(k + 1) % 4], lit);
}
// an eight-sided shaft about the upright through (a, b): radius r0 at y0 to r1 at y1; a flat top if `cap`
void tube(const Ctx& t, double a, double b, double r0, double r1, double y0, double y1, Col c, bool lit = false, bool cap = true) {
    static const double C8[9] = {1, 0.7071, 0, -0.7071, -1, -0.7071, 0, 0.7071, 1}, S8[9] = {0, 0.7071, 1, 0.7071, 0, -0.7071, -1, -0.7071, 0};
    for (int k = 0; k < 8; k++) {
        const V3 d0 = t.H(C8[k], S8[k]), d1 = t.H(C8[k + 1], S8[k + 1]), c0 = t.P(a, b, y0), c1 = t.P(a, b, y1);
        face(t, c0 + d0 * r0, c0 + d1 * r0, c1 + d1 * r1, c1 + d0 * r1, scale(c, 0.86 + 0.14 * (k % 2)), d0 + d1 + UP * ((r0 - r1) / m_max(y1 - y0, 0.01)), lit);
        if (cap && r1 > 0.004) tri(t, c1, c1 + d0 * r1, c1 + d1 * r1, c, UP, lit);
    }
}

// ---- the four walls' frames: a wall's left end as seen from outside (at the lower floor's level), the way along it, the way
// out of it, its length ----
struct WallF { V3 o, h, n; double len; };
WallF wallf(const Ctx& t, int k) {
    switch (k) {
        case SWT_S: return {t.P(t.XW, t.ZS, 0), t.e, t.s, t.XE - t.XW};
        case SWT_E: return {t.P(t.XE, t.ZS, 0), t.s * -1.0, t.e, t.ZS - t.ZN};
        case SWT_N: return {t.P(t.XE, t.ZN, 0), t.e * -1.0, t.s * -1.0, t.XE - t.XW};
        default: return {t.P(t.XW, t.ZN, 0), t.s, t.e * -1.0, t.ZS - t.ZN};
    }
}
WallF wallf_low(const Ctx& t, int k) {
    switch (k) {
        case SWT_S: return {t.P(t.LW, t.LS, 0), t.e, t.s, t.LE - t.LW};
        case SWT_E: return {t.P(t.LE, t.LS, 0), t.s * -1.0, t.e, t.LS - t.LN};
        case SWT_N: return {t.P(t.LE, t.LN, 0), t.e * -1.0, t.s * -1.0, t.LE - t.LW};
        default: return {t.P(t.LW, t.LN, 0), t.s, t.e * -1.0, t.LS - t.LN};
    }
}
// the bay's four corners in plan, going along its wall
void bay_pts(const Ctx& t, V3* p) {
    const SwitchTower& w = *t.w; const WallF f = wallf(t, w.baySide);
    p[0] = f.o + f.h * w.bayU0; p[1] = f.o + f.h * (w.bayU0 + w.bayCant) + f.n * w.bayDepth;
    p[2] = f.o + f.h * (w.bayU1 - w.bayCant) + f.n * w.bayDepth; p[3] = f.o + f.h * w.bayU1;
}

// ---- walls with their windows cut through ----
// a wall's face over [0, len] by [ya, yb] in the plane at o (at the lower floor's level), along h, looking along n, the holes left out
void holed(const Ctx& t, V3 o, V3 h, V3 n, double len, double ya, double yb, const SwtHole* hs, int nh, Col col, bool lit) {
    double us[24]; int nu = 0;
    us[nu++] = 0; us[nu++] = len;
    for (int i = 0; i < nh && nu < 22; i++) { us[nu++] = m_clamp(hs[i].u0, 0.0, len); us[nu++] = m_clamp(hs[i].u1, 0.0, len); }
    for (int i = 1; i < nu; i++) { double x = us[i]; int j = i - 1; while (j >= 0 && us[j] > x) { us[j + 1] = us[j]; j--; } us[j + 1] = x; }
    auto Q = [&](double u, double y) { return o + h * u + UP * y; };
    for (int i = 0; i + 1 < nu; i++) {
        const double u0 = us[i], u1 = us[i + 1]; if (u1 - u0 < 1e-4) continue;
        const SwtHole* in = nullptr;
        for (int k = 0; k < nh; k++) if (hs[k].u0 <= u0 + 1e-6 && hs[k].u1 >= u1 - 1e-6 && hs[k].y1 > ya && hs[k].y0 < yb) in = &hs[k];
        if (!in) { face(t, Q(u0, ya), Q(u1, ya), Q(u1, yb), Q(u0, yb), col, n, lit); continue; }
        const double lo = m_min((double)in->y0, yb), hi = m_max((double)in->y1, ya);
        if (lo > ya + 1e-4) face(t, Q(u0, ya), Q(u1, ya), Q(u1, lo), Q(u0, lo), col, n, lit);
        if (hi < yb - 1e-4) face(t, Q(u0, hi), Q(u1, hi), Q(u1, yb), Q(u0, yb), col, n, lit);
    }
}
// What stands in a hole of the operating storey: the four faces lining it, the casing round it on the wall's face, the
// sashes with their stiles, rails and meeting rails, the mullions between them, and the glass; a door's panelled lower part.
void glazed(const Ctx& t, V3 o, V3 h, V3 n, const SwtHole& e) {
    auto Q = [&](double u, double y, double out) { return o + h * u + UP * y + n * out; };
    const double a = e.u0, b = e.u1, y0 = e.y0, y1 = e.y1;
    const Col TRIM = t.trim, SASH = t.sash;
    face(t, Q(a, y0, 0), Q(b, y0, 0), Q(b, y0, -WT), Q(a, y0, -WT), TRIM, UP);                 // the reveals
    face(t, Q(a, y1, 0), Q(b, y1, 0), Q(b, y1, -WT), Q(a, y1, -WT), TRIM, UP * -1.0);
    face(t, Q(a, y0, 0), Q(a, y1, 0), Q(a, y1, -WT), Q(a, y0, -WT), TRIM, h);
    face(t, Q(b, y0, 0), Q(b, y1, 0), Q(b, y1, -WT), Q(b, y0, -WT), TRIM, h * -1.0);
    const double cw = 0.075, co = 0.022;                                                     // the casing: boards round the hole, proud of the wall
    face(t, Q(a - cw, y1, co), Q(b + cw, y1, co), Q(b + cw, y1 + cw, co), Q(a - cw, y1 + cw, co), TRIM, n);
    face(t, Q(a - cw, y0, co), Q(a, y0, co), Q(a, y1, co), Q(a - cw, y1, co), TRIM, n);
    face(t, Q(b, y0, co), Q(b + cw, y0, co), Q(b + cw, y1, co), Q(b, y1, co), TRIM, n);
    face(t, Q(a - cw, y1 + cw, 0), Q(b + cw, y1 + cw, 0), Q(b + cw, y1 + cw, co), Q(a - cw, y1 + cw, co), TRIM, UP);
    const bool door = e.solid > y0 + 0.01;
    if (!door && !(t.band && y0 < t.YB + 0.03)) {                                            // its own sill board (a window that does not stand on the sill course)
        face(t, Q(a - cw, y0 - 0.05, 0.05), Q(b + cw, y0 - 0.05, 0.05), Q(b + cw, y0, 0.05), Q(a - cw, y0, 0.05), TRIM, n);
        face(t, Q(a - cw, y0, 0), Q(b + cw, y0, 0), Q(b + cw, y0, 0.05), Q(a - cw, y0, 0.05), TRIM, UP);
        face(t, Q(a - cw, y0 - 0.05, 0), Q(b + cw, y0 - 0.05, 0), Q(b + cw, y0 - 0.05, 0.05), Q(a - cw, y0 - 0.05, 0.05), TRIM, UP * -1.0);
    }
    const double zg = -WT * 0.5, zf = zg + 0.014, mw = 0.07, sw = 0.045;                      // the glass in the wall's middle; the sashes' faces just outside it
    const int nx = e.nx > 1 ? e.nx : 1, ny = e.ny > 1 ? e.ny : 1;
    const double pw = (b - a - mw * (nx - 1)) / nx, g0 = door ? m_min((double)e.solid, y1) : y0;
    if (door) {                                                                              // a door's lower part: stiles, rails and two sunk panels; lamplit inside
        face(t, Q(a, y0, zf), Q(b, y0, zf), Q(b, g0, zf), Q(a, g0, zf), SASH, n);
        for (int k = 0; k < 2; k++) { const double p0 = a + 0.10 + k * (b - a - 0.14) / 2, p1 = p0 + (b - a - 0.14) / 2 - 0.06; face(t, Q(p0, y0 + 0.16, zf + 0.006), Q(p1, y0 + 0.16, zf + 0.006), Q(p1, g0 - 0.10, zf + 0.006), Q(p0, g0 - 0.10, zf + 0.006), scale(SASH, 1.35), n); }
        face(t, Q(a, y0, zg - 0.02), Q(b, y0, zg - 0.02), Q(b, g0, zg - 0.02), Q(a, g0, zg - 0.02), scale(INWALL, 0.8), n * -1.0, true);
        if (g0 > y1 - 0.02) return;
    }
    for (int k = 0; k < nx; k++) {
        const double x0 = a + k * (pw + mw), x1 = x0 + pw;
        glass(t, Q(x0, g0, zg), Q(x1, g0, zg), Q(x1, y1, zg), Q(x0, y1, zg), n);
        face(t, Q(x0, g0, zf), Q(x1, g0, zf), Q(x1, g0 + sw, zf), Q(x0, g0 + sw, zf), SASH, n);
        face(t, Q(x0, y1 - sw, zf), Q(x1, y1 - sw, zf), Q(x1, y1, zf), Q(x0, y1, zf), SASH, n);
        face(t, Q(x0, g0, zf), Q(x0 + sw, g0, zf), Q(x0 + sw, y1, zf), Q(x0, y1, zf), SASH, n);
        face(t, Q(x1 - sw, g0, zf), Q(x1, g0, zf), Q(x1, y1, zf), Q(x1 - sw, y1, zf), SASH, n);
        for (int j = 1; j < ny; j++) { const double ym = g0 + (y1 - g0) * j / ny; face(t, Q(x0, ym - sw * 0.5, zf + 0.004), Q(x1, ym - sw * 0.5, zf + 0.004), Q(x1, ym + sw * 0.5, zf + 0.004), Q(x0, ym + sw * 0.5, zf + 0.004), SASH, n); }
        if (k + 1 < nx) {                                                                    // the mullion between two sashes, through the wall
            face(t, Q(x1, y0, 0.01), Q(x1 + mw, y0, 0.01), Q(x1 + mw, y1, 0.01), Q(x1, y1, 0.01), TRIM, n);
            face(t, Q(x1, y0, -WT), Q(x1 + mw, y0, -WT), Q(x1 + mw, y1, -WT), Q(x1, y1, -WT), INWALL, n * -1.0, true);
            face(t, Q(x1, y0, 0.01), Q(x1, y1, 0.01), Q(x1, y1, -WT), Q(x1, y0, -WT), TRIM, h * -1.0);
            face(t, Q(x1 + mw, y0, 0.01), Q(x1 + mw, y1, 0.01), Q(x1 + mw, y1, -WT), Q(x1 + mw, y0, -WT), TRIM, h);
        }
    }
}
// One length of the operating storey's wall from its floor to the eaves: its outer face, its inner face (the room's,
// lamplit) to the ceiling, and what stands in its holes. The holes are measured along the whole side; this length of it
// begins `off` along the side.
void wall(const Ctx& t, V3 o, V3 h, V3 n, double len, const SwtHole* hs, int nh, double off) {
    SwtHole loc[6]; int nl = 0;
    for (int i = 0; i < nh && nl < 6; i++) {
        if (!hs[i].nx || hs[i].u0 - off < -1e-3 || hs[i].u1 - off > len + 1e-3) continue;
        loc[nl] = hs[i]; loc[nl].u0 -= (float)off; loc[nl].u1 -= (float)off; nl++;
    }
    if (len < 0.02) return;
    holed(t, o, h, n, len, t.Y1, t.YE, loc, nl, t.body2, false);
    holed(t, o - n * WT, h, n * -1.0, len, t.Y1, t.YC, loc, nl, INWALL, true);
    for (int i = 0; i < nl; i++) glazed(t, o, h, n, loc[i]);
}
// a moulding round a closed outline (its corners at the lower floor's level, n of them, going round with the wall on the
// right), `off` proud of the wall, from y0 to y1, mitred at the corners
void moulding(const Ctx& t, const V3* in, int n, double off, double y0, double y1, Col c) {
    V3 ou[16], nr[16];
    for (int k = 0; k < n; k++) nr[k] = normalize(cross(UP, in[(k + 1) % n] - in[k]));
    for (int k = 0; k < n; k++) { const V3 a = nr[(k + n - 1) % n], b = nr[k]; ou[k] = in[k] + (a + b) * (off / (1 + dot(a, b))); }
    for (int k = 0; k < n; k++) {
        const V3 p = in[k], q = in[(k + 1) % n], a = ou[k], b = ou[(k + 1) % n];
        face(t, a + UP * y0, b + UP * y0, b + UP * y1, a + UP * y1, scale(c, m_abs(dot(nr[k], t.e)) > 0.5 ? 0.94 : 1.0), nr[k]);
        face(t, p + UP * y1, q + UP * y1, b + UP * y1, a + UP * y1, scale(c, 1.12), UP);
        face(t, p + UP * y0, q + UP * y0, b + UP * y0, a + UP * y0, scale(c, 0.7), UP * -1.0);
    }
}
// the upper storey's outline, going round by the north, east, south and west walls, round the bay where there is one
int outline(const Ctx& t, V3* out) {
    static const int order[4] = {SWT_N, SWT_E, SWT_S, SWT_W};
    int n = 0;
    for (int q = 0; q < 4; q++) {
        const int k = order[q]; const WallF f = wallf(t, k);
        out[n++] = f.o + f.h * f.len;
        if (t.w->baySide == k) { V3 p[4]; bay_pts(t, p); out[n++] = p[3]; out[n++] = p[2]; out[n++] = p[1]; out[n++] = p[0]; }
    }
    return n;
}

// ---- what it stands on ----
void railing(const Ctx& t, V3 p, V3 q) {
    const int np = (int)(length(q - p) / 1.7) + 1;
    for (int i = 0; i <= np; i++) bar(t, mix(p, q, (double)i / np), mix(p, q, (double)i / np) + UP * 1.05, 0.028, IRON);
    bar(t, p + UP * 1.05, q + UP * 1.05, 0.022, IRON); bar(t, p + UP * 0.55, q + UP * 0.55, 0.018, IRON);
}
void standing(const Ctx& t, const RouteData* rd, V3 anchor) {
    const SwitchTower& w = *t.w;
    const double a0 = w.dk[0], a1 = w.dk[1], b0 = w.dk[2], b1 = w.dk[3], d = -0.07;
    // how far down the ground lies under a point of the plan (the street under the 'L': about 6.4 m under the rails where nothing says)
    auto down = [&](double a, double b) {
        if (!rd) return w.stand == SWT_ON_GROUND ? t.gnd : -6.2 - (double)w.floor;
        const V3 p = t.P(a, b, 0) + anchor;
        return world_ground(*rd, p.x, p.z) - p.y;
    };
    if (w.stand == SWT_ON_GROUND) {                                                            // a concrete base, down into the ground; a basement's windows in it where it stands high
        double lo = 0; for (int k = 0; k < 4; k++) lo = m_min(lo, down(k & 1 ? t.LE : t.LW, k & 2 ? t.LS : t.LN));
        bx(t, t.LW - 0.08, t.LE + 0.08, t.LN - 0.08, t.LS + 0.08, t.hang ? -(double)w.rise - 1.2 : lo - 1.5, 0.02, snowed(t, CONC, 0.2), false, t.hang ? 0 : NO_BOT);      // (well into the ground: the ground as drawn may lie a little under what is measured)
        for (int k = 0; k < 4; k++) {
            const WallF f = wallf_low(t, k); const int n = w.baseWin[k];
            for (int i = 0; i < n; i++) {
                const double c = f.len * (i + 0.5) / n, hw = m_min(0.42, f.len / n * 0.3);
                const V3 a = f.o + f.h * (c - hw) + f.n * 0.085, b = f.o + f.h * (c + hw) + f.n * 0.085;
                face(t, a - UP * 0.75, b - UP * 0.75, b - UP * 0.25, a - UP * 0.25, PANE, f.n);
                face(t, a - UP * 0.80 + f.n * 0.004, b - UP * 0.80 + f.n * 0.004, b - UP * 0.75 + f.n * 0.004, a - UP * 0.75 + f.n * 0.004, scale(CONC, 1.1), f.n);
            }
        }
        return;
    }
    if (a1 - a0 < 0.1 || b1 - b0 < 0.1) return;
    const Col pk = snowed(t, PLANK, 0.4);
    {   // boards, in squares small enough for a lamp's pool to fade across
        const int na = (int)((a1 - a0) / 1.2) + 1, nb = (int)((b1 - b0) / 0.6) + 1;
        for (int j = 0; j < nb; j++) for (int i = 0; i < na; i++) {
            const double x0 = a0 + (a1 - a0) * i / na, x1 = a0 + (a1 - a0) * (i + 1) / na, z0 = b0 + (b1 - b0) * j / nb, z1 = b0 + (b1 - b0) * (j + 1) / nb;
            if (x0 > t.LW && x1 < t.LE && z0 > t.LN && z1 < t.LS) continue;                    // (under the building: not seen)
            face(t, t.P(x0, z0, 0), t.P(x1, z0, 0), t.P(x1, z1, 0), t.P(x0, z1, 0), scale(pk, 0.94 + 0.10 * hash2(j * 7 + 3, i / 2 + 11)), UP);
        }
    }
    bx(t, a0, a1, b0, b1, w.stand == SWT_ON_PLATFORM ? -(double)w.floor - 0.5 : d, 0, scale(PLANK, 0.7), false, NO_TOP | (w.stand == SWT_ON_PLATFORM ? NO_BOT : 0));      // the boards' edges and underside (a platform's face boards, down below the rails as the platforms' are)
    if (w.dk2[1] - w.dk2[0] > 0.1 && w.dk2[3] - w.dk2[2] > 0.1) {                              // the stair's own deck, where the stair runs out beyond the other: boards on two stringers, a post under its far end on the structure
        const double c0 = w.dk2[0], c1 = w.dk2[1], e0 = w.dk2[2], e1 = w.dk2[3]; const bool la = c1 - c0 > e1 - e0;
        const int n = (int)(((la ? c1 - c0 : e1 - e0)) / 0.6) + 1;
        for (int i = 0; i < n; i++) {
            const double u0 = (double)i / n, u1 = (double)(i + 1) / n;
            if (la) face(t, t.P(c0 + (c1 - c0) * u0, e0, 0), t.P(c0 + (c1 - c0) * u1, e0, 0), t.P(c0 + (c1 - c0) * u1, e1, 0), t.P(c0 + (c1 - c0) * u0, e1, 0), scale(pk, 0.94 + 0.10 * hash2(i * 5 + 1, 17)), UP);
            else face(t, t.P(c0, e0 + (e1 - e0) * u0, 0), t.P(c1, e0 + (e1 - e0) * u0, 0), t.P(c1, e0 + (e1 - e0) * u1, 0), t.P(c0, e0 + (e1 - e0) * u1, 0), scale(pk, 0.94 + 0.10 * hash2(i * 5 + 1, 17)), UP);
        }
        bx(t, c0, c1, e0, e1, d, 0, scale(PLANK, 0.7), false, NO_TOP);
        if (w.stand != SWT_ON_PLATFORM) {
            if (la) { bx(t, c0, c1, e0 + 0.05, e0 + 0.21, d - 0.36, d, STEEL, false, 0); bx(t, c0, c1, e1 - 0.21, e1 - 0.05, d - 0.36, d, STEEL, false, 0); }
            else { bx(t, c0 + 0.05, c0 + 0.21, e0, e1, d - 0.36, d, STEEL, false, 0); bx(t, c1 - 0.21, c1 - 0.05, e0, e1, d - 0.36, d, STEEL, false, 0); }
            if (w.stand == SWT_ON_STRUCTURE) {                                                 // (the end further from the building)
                const double ma = (c0 + c1) / 2, mb = (e0 + e1) / 2, fa = la ? (m_abs(c0) > m_abs(c1) ? c0 + 0.2 : c1 - 0.2) : ma, fb = la ? mb : (m_abs(e0) > m_abs(e1) ? e0 + 0.2 : e1 - 0.2);
                bar(t, t.P(fa, fb, down(fa, fb) - 0.3), t.P(fa, fb, d - 0.36), 0.13, STEEL);
                if (la) bx(t, fa - 0.08, fa + 0.08, e0, e1, d - 0.36, d - 0.02, STEEL, false, 0); else bx(t, c0, c1, fb - 0.08, fb + 0.08, d - 0.36, d - 0.02, STEEL, false, 0);
            }
        } else bx(t, c0, c1, e0, e1, -(double)w.floor - 0.5, d, scale(PLANK, 0.7), false, NO_TOP | NO_BOT);
    }
    for (int k = 0; k < 4; k++) {                                                              // railings along the open edges: each runs to the deck's corner where the next edge has one too, else no further than the building's own corner (that edge is open toward a track)
        if (!(w.dkRail & (1 << k))) continue;
        const double in = 0.06; const bool ew = k == SWT_S || k == SWT_N;
        const bool r0 = w.dkRail & (1 << (ew ? SWT_W : SWT_N)), r1 = w.dkRail & (1 << (ew ? SWT_E : SWT_S));
        const double lo = ew ? (r0 ? a0 + in : m_max(a0 + in, t.LW)) : (r0 ? b0 + in : m_max(b0 + in, t.LN)), hi = ew ? (r1 ? a1 - in : m_min(a1 - in, t.LE)) : (r1 ? b1 - in : m_min(b1 - in, t.LS));
        if (hi - lo < 0.4) continue;
        switch (k) {
            case SWT_S: railing(t, t.P(lo, b1 - in, 0), t.P(hi, b1 - in, 0)); break;
            case SWT_E: railing(t, t.P(a1 - in, lo, 0), t.P(a1 - in, hi, 0)); break;
            case SWT_N: railing(t, t.P(lo, b0 + in, 0), t.P(hi, b0 + in, 0)); break;
            default: railing(t, t.P(a0 + in, lo, 0), t.P(a0 + in, hi, 0)); break;
        }
    }
    if (w.stand == SWT_ON_PLATFORM) return;
    if (w.stand == SWT_ON_POSTS || w.stand == SWT_ON_CANOPY) {                                 // legs to the ground, or down to the platform; braced
        double la[2] = {a0 + 0.15, a1 - 0.15}, lb[2] = {b0 + 0.15, b1 - 0.15};
        if (w.stand == SWT_ON_CANOPY) {                                                        // over a platform: a braced frame narrower than the room, to stand on the platform between its edges
            if (w.dkTrack == SWT_N || w.dkTrack == SWT_S) { lb[0] = -0.8; lb[1] = 0.8; la[0] = t.XW + 0.3; la[1] = t.XE - 0.3; }
            else { la[0] = -0.8; la[1] = 0.8; lb[0] = t.ZN + 0.3; lb[1] = t.ZS - 0.3; }
        }
        double foot[4];
        for (int k = 0; k < 4; k++) foot[k] = w.stand == SWT_ON_CANOPY ? m_min(-0.5, 1.15 - (double)w.floor) : down(la[k & 1], lb[k >> 1]) - 0.2;
        for (int k = 0; k < 4; k++) bar(t, t.P(la[k & 1], lb[k >> 1], foot[k]), t.P(la[k & 1], lb[k >> 1], d), 0.09, STEEL);
        bx(t, a0, a1, lb[0] - 0.09, lb[0] + 0.09, d - 0.28, d, STEEL, false, 0); bx(t, a0, a1, lb[1] - 0.09, lb[1] + 0.09, d - 0.28, d, STEEL, false, 0);
        bx(t, la[0] - 0.09, la[0] + 0.09, b0, b1, d - 0.50, d - 0.28, STEEL, false, 0); bx(t, la[1] - 0.09, la[1] + 0.09, b0, b1, d - 0.50, d - 0.28, STEEL, false, 0);
        const double ft = m_max(m_max(foot[0], foot[1]), m_max(foot[2], foot[3]));
        if (ft < -2.2) for (int sd = 0; sd < 4; sd++) {                                        // a cross of rods on each side
            const double pa0 = sd < 2 ? la[0] : la[sd - 2], pa1 = sd < 2 ? la[1] : la[sd - 2], pb0 = sd < 2 ? lb[sd] : lb[0], pb1 = sd < 2 ? lb[sd] : lb[1];
            bar(t, t.P(pa0, pb0, ft + 0.3), t.P(pa1, pb1, d - 0.35), 0.022, STEEL); bar(t, t.P(pa0, pb0, d - 0.35), t.P(pa1, pb1, ft + 0.3), 0.022, STEEL);
        }
        return;
    }
    // On the 'L' structure, or hung off its side (ASSUMED steel): floor beams square to the track, run on beyond the deck to
    // the girder beside the nearest track (and to one on the far side where a track stands there), a stringer under their
    // far ends, and under it columns of the tower's own where nothing else carries it; off the side of the structure,
    // struts from the beams' far ends back down to the girder's foot instead.
    const bool alongA = w.dkTrack == SWT_E || w.dkTrack == SWT_W, pos = w.dkTrack == SWT_E || w.dkTrack == SWT_S;
    const double p0 = alongA ? a0 : b0, p1 = alongA ? a1 : b1, q0 = alongA ? b0 : a0, q1 = alongA ? b1 : a1;      // p: toward the track; q: along it
    const double near = pos ? p1 + w.dkReach : p0 - w.dkReach, farp = pos ? p0 - w.dkReach2 : p1 + w.dkReach2, edge = pos ? p0 : p1;
    auto B = [&](double pa, double pb, double qa, double qb, double ya, double yb) {
        if (alongA) bx(t, m_min(pa, pb), m_max(pa, pb), qa, qb, ya, yb, STEEL, false, 0); else bx(t, qa, qb, m_min(pa, pb), m_max(pa, pb), ya, yb, STEEL, false, 0);
    };
    auto PQ = [&](double p, double q, double y) { return alongA ? t.P(p, q, y) : t.P(q, p, y); };
    const int nb = (int)((q1 - q0 - 0.5) / 2.2) + 2;
    for (int k = 0; k < nb; k++) {
        const double q = q0 + 0.25 + (q1 - q0 - 0.5) * k / (nb - 1);
        B(near, farp, q - 0.08, q + 0.08, d - 0.46, d);
        if (w.stand == SWT_ON_CANTILEVER) bar(t, PQ(edge + (pos ? 0.15 : -0.15), q, d - 0.40), PQ(near, q, d - 2.3), 0.07, STEEL);
    }
    B(edge + (pos ? 0.02 : -0.02), edge + (pos ? 0.22 : -0.22), q0, q1, d - 0.80, d - 0.02);
    if (w.dkCols && w.stand == SWT_ON_STRUCTURE) for (int sd = 0; sd < (w.dkCols > 1 ? 2 : 1); sd++) for (int k = 0; k < 2; k++) {
        const double p = sd ? (pos ? p1 - 0.12 : p0 + 0.12) : edge + (pos ? 0.12 : -0.12), q = k ? q1 - 0.25 : q0 + 0.25;
        const V3 top = PQ(p, q, d - 0.80); const double a = alongA ? p : q, b = alongA ? q : p, ft = down(a, b) - 0.3;
        bar(t, PQ(p, q, ft), top, 0.16, STEEL);
        const double kq = k ? -1 : 1;                                                          // a knee brace along the stringer
        bar(t, PQ(p, q, d - 2.0), PQ(p, q + kq * 1.0, d - 0.85), 0.05, STEEL);
    }
}

// ---- the lower storey ----
// what stands in a hole of the lower storey: a window as a dark pane in its casing (the relay room: not lit), or a door
void blind(const Ctx& t, const WallF& f, const SwtHole& e) {
    auto Q = [&](double u, double y, double out) { return f.o + f.h * u + UP * y + f.n * out; };
    const V3 nw = f.n; const Col TRIM = t.trim;
    const bool door = e.solid > e.y0 + 0.01;
    face(t, Q(e.u0, e.y0, -0.06), Q(e.u1, e.y0, -0.06), Q(e.u1, e.y1, -0.06), Q(e.u0, e.y1, -0.06), door ? t.sash : PANE, nw);
    face(t, Q(e.u0, e.y0, 0), Q(e.u1, e.y0, 0), Q(e.u1, e.y0, -0.06), Q(e.u0, e.y0, -0.06), TRIM, UP);
    face(t, Q(e.u0, e.y1, 0), Q(e.u1, e.y1, 0), Q(e.u1, e.y1, -0.06), Q(e.u0, e.y1, -0.06), TRIM, UP * -1.0);
    face(t, Q(e.u0, e.y0, 0), Q(e.u0, e.y1, 0), Q(e.u0, e.y1, -0.06), Q(e.u0, e.y0, -0.06), TRIM, f.h);
    face(t, Q(e.u1, e.y0, 0), Q(e.u1, e.y1, 0), Q(e.u1, e.y1, -0.06), Q(e.u1, e.y0, -0.06), TRIM, f.h * -1.0);
    const double c = 0.07;
    face(t, Q(e.u0 - c, e.y1, 0.02), Q(e.u1 + c, e.y1, 0.02), Q(e.u1 + c, e.y1 + c, 0.02), Q(e.u0 - c, e.y1 + c, 0.02), TRIM, nw);
    face(t, Q(e.u0 - c, e.y0, 0.02), Q(e.u0, e.y0, 0.02), Q(e.u0, e.y1, 0.02), Q(e.u0 - c, e.y1, 0.02), TRIM, nw);
    face(t, Q(e.u1, e.y0, 0.02), Q(e.u1 + c, e.y0, 0.02), Q(e.u1 + c, e.y1, 0.02), Q(e.u1, e.y1, 0.02), TRIM, nw);
    if (!door) {
        face(t, Q(e.u0 - c, e.y0 - c, 0.02), Q(e.u1 + c, e.y0 - c, 0.02), Q(e.u1 + c, e.y0, 0.02), Q(e.u0 - c, e.y0, 0.02), TRIM, nw);
        const int ny = e.ny > 1 ? e.ny : 1, nx = e.nx > 1 ? e.nx : 1;
        for (int j = 1; j < ny; j++) { const double ym = e.y0 + (e.y1 - e.y0) * j / ny; face(t, Q(e.u0, ym - 0.025, -0.045), Q(e.u1, ym - 0.025, -0.045), Q(e.u1, ym + 0.025, -0.045), Q(e.u0, ym + 0.025, -0.045), t.sash, nw); }
        for (int j = 1; j < nx; j++) { const double um = e.u0 + (e.u1 - e.u0) * j / nx; face(t, Q(um - 0.03, e.y0, -0.04), Q(um + 0.03, e.y0, -0.04), Q(um + 0.03, e.y1, -0.04), Q(um - 0.03, e.y1, -0.04), TRIM, nw); }
        return;
    }
    const double top = m_min((double)e.solid, (double)e.y1), w2 = (e.u1 - e.u0 - 0.14) / 2;      // the door: two sunk panels; glass above them where it has a light
    for (int k = 0; k < 2; k++) { const double p0 = e.u0 + 0.10 + k * w2, p1 = p0 + w2 - 0.06; face(t, Q(p0, e.y0 + 0.16, -0.052), Q(p1, e.y0 + 0.16, -0.052), Q(p1, top - 0.10, -0.052), Q(p0, top - 0.10, -0.052), scale(t.sash, 1.35), nw); }
    if (top < e.y1 - 0.1) face(t, Q(e.u0 + 0.10, top + 0.04, -0.052), Q(e.u1 - 0.10, top + 0.04, -0.052), Q(e.u1 - 0.10, e.y1 - 0.10, -0.052), Q(e.u0 + 0.10, e.y1 - 0.10, -0.052), PANE, nw);
}
void lower_storey(const Ctx& t) {
    const SwitchTower& w = *t.w;
    if (t.Y1 > 0.5) for (int k = 0; k < 4; k++) {
        const WallF f = wallf_low(t, k);
        holed(t, f.o, f.h, f.n, f.len, 0, t.Y1, w.low[k], w.nlow[k], t.body, false);
        for (int i = 0; i < w.nlow[k]; i++) blind(t, f, w.low[k][i]);
    }
    const V3 base[4] = {t.P(t.LW, t.LN, 0), t.P(t.LE, t.LN, 0), t.P(t.LE, t.LS, 0), t.P(t.LW, t.LS, 0)};
    if (t.frame) {                                                                             // corner boards, both storeys; a base board (a door's casing stands proud of it)
        const double cb = 0.13, cp = 0.025;
        for (int lvl = 0; lvl < (t.over ? 2 : 1); lvl++) for (int k = 0; k < 4; k++) {
            const bool lowr = t.over && lvl == 0;
            const double a = k & 1 ? (lowr ? t.LE : t.XE) : (lowr ? t.LW : t.XW), b = k & 2 ? (lowr ? t.LS : t.ZS) : (lowr ? t.LN : t.ZN), sa = k & 1 ? 1 : -1, sb = k & 2 ? 1 : -1;
            bx(t, m_min(a + sa * cp, a - sa * cb), m_max(a + sa * cp, a - sa * cb), m_min(b + sb * cp, b - sb * cb), m_max(b + sb * cp, b - sb * cb), t.over && lvl ? t.Y1 : 0, t.over && !lvl ? t.Y1 : t.YE, t.trim, false, NO_TOP | NO_BOT);
        }
        moulding(t, base, 4, 0.03, 0, 0.22, t.trim);
    } else moulding(t, base, 4, 0.04, 0, 0.30, w.clad == SWT_CLAD_BRICK ? snowed(t, CONC, 0.1) : scale(t.body, 0.86));      // masonry: a plinth
    if (t.over) {                                                                              // the overhanging room's underside, and under it brackets (a frame building) or a plain slab's edge
        face(t, t.P(t.XW, t.ZN, t.Y1 - 0.05), t.P(t.XE, t.ZN, t.Y1 - 0.05), t.P(t.XE, t.ZS, t.Y1 - 0.05), t.P(t.XW, t.ZS, t.Y1 - 0.05), scale(t.body2, 0.78), UP * -1.0);
        if (t.frame) for (int k = 0; k < 4; k++) {
            if (w.lowIn[k] < 0.25) continue;
            const WallF f = wallf_low(t, k); const double d = w.lowIn[k]; const int nb = (int)(f.len / 1.6) + 2;
            for (int q = 0; q < nb; q++) { const V3 b = f.o + f.h * (0.12 + (f.len - 0.24) * q / (nb - 1)); bar(t, b + UP * (t.Y1 - 0.25 - d * 0.9), b + f.n * (d - 0.04) + UP * (t.Y1 - 0.09), 0.045, t.trim); }
        }
    }
    if (w.shedSide >= 0) {                                                                     // against the lower storey: a lean-to, its lid sloping away from the wall; or a room of one storey under a flat corniced roof
        Ctx r = t; const WallF f = wallf_low(t, w.shedSide); r.o = f.o; r.e = f.h; r.s = f.n;
        const double s0 = w.shedU0, s1 = w.shedU1, sd = w.shedDepth, hi = w.shedH, lo = w.shedFlat ? hi : hi - 0.22 * sd / 0.9;
        const Col sh = w.shedFlat ? t.body : scale(t.body, 1.1), lid = snowed(t, scale(t.roof, 0.9), 0.5);
        face(r, r.P(s0, sd, 0), r.P(s1, sd, 0), r.P(s1, sd, lo), r.P(s0, sd, lo), sh, r.s);
        face(r, r.P(s0, 0, 0), r.P(s0, sd, 0), r.P(s0, sd, lo), r.P(s0, 0, hi), scale(sh, 0.9), r.e * -1.0);
        face(r, r.P(s1, 0, 0), r.P(s1, sd, 0), r.P(s1, sd, lo), r.P(s1, 0, hi), scale(sh, 0.9), r.e);
        if (w.shedFlat) {
            bx(r, s0 - 0.10, s1 + 0.10, -0.02, sd + 0.10, hi, hi + 0.14, t.trim, false, 0);     // the cornice, the roof within it
            face(r, r.P(s0 - 0.10, -0.02, hi + 0.142), r.P(s1 + 0.10, -0.02, hi + 0.142), r.P(s1 + 0.10, sd + 0.10, hi + 0.142), r.P(s0 - 0.10, sd + 0.10, hi + 0.142), lid, UP);
            auto pane = [&](V3 o, V3 h, V3 n, double len, int cnt) {                           // its windows: dark panes in a casing
                for (int i = 0; i < cnt; i++) {
                    const double c = len * (i + 0.5) / cnt, hw = m_min(0.45, len / cnt * 0.32), y0 = m_min(0.95, hi * 0.4), y1 = hi - 0.35;
                    const V3 a = o + h * (c - hw) + n * 0.012, b = o + h * (c + hw) + n * 0.012;
                    face(t, a + UP * (y0 - 0.06) - h * 0.06, b + UP * (y0 - 0.06) + h * 0.06, b + UP * (y1 + 0.06) + h * 0.06, a + UP * (y1 + 0.06) - h * 0.06, t.trim, n);
                    face(t, a + UP * y0 + n * 0.006, b + UP * y0 + n * 0.006, b + UP * y1 + n * 0.006, a + UP * y1 + n * 0.006, PANE, n);
                    face(t, a + UP * ((y0 + y1) / 2 - 0.02) + n * 0.010, b + UP * ((y0 + y1) / 2 - 0.02) + n * 0.010, b + UP * ((y0 + y1) / 2 + 0.02) + n * 0.010, a + UP * ((y0 + y1) / 2 + 0.02) + n * 0.010, t.sash, n);
                }
            };
            pane(r.P(s0, 0, 0), r.s, r.e * -1.0, sd, w.shedWin[0]);
            pane(r.P(s0, sd, 0), r.e, r.s, s1 - s0, w.shedWin[1]);
            pane(r.P(s1, sd, 0), r.s * -1.0, r.e, sd, w.shedWin[2]);
        } else {
            face(r, r.P(s0 - 0.05, 0, hi + 0.02), r.P(s1 + 0.05, 0, hi + 0.02), r.P(s1 + 0.05, sd + 0.06, lo + 0.01), r.P(s0 - 0.05, sd + 0.06, lo + 0.01), lid, UP);
            const int nbd = (int)((s1 - s0) / 0.5);
            for (int k = 1; k < nbd; k++) { const double a = s0 + (s1 - s0) * k / nbd; face(r, r.P(a - 0.012, sd + 0.008, 0.02), r.P(a + 0.012, sd + 0.008, 0.02), r.P(a + 0.012, sd + 0.008, lo - 0.02), r.P(a - 0.012, sd + 0.008, lo - 0.02), scale(sh, 0.65), r.s); }
        }
    }
}

// ---- the operating storey: the band, the walls with their windows, the bay on its brackets ----
void upper_storey(const Ctx& t) {
    const SwitchTower& w = *t.w;
    V3 out[12]; const int no = outline(t, out);
    if (t.band && t.frame) {
        moulding(t, out, no, 0.055, t.Y1 - 0.05, t.Y1 + 0.06, t.trim);                         // the band: a moulding at its foot,
        moulding(t, out, no, 0.05, t.YB - 0.15, t.YB - 0.085, t.trim);                         // a bed mould
        moulding(t, out, no, 0.115, t.YB - 0.085, t.YB, t.trim);                               // and the sill course at its top
    } else if (t.band) moulding(t, out, no, 0.06, t.YB - 0.11, t.YB, w.clad == SWT_CLAD_BRICK ? snowed(t, CONC, 0.1) : scale(t.body2, 0.9));      // masonry: a stone sill course
    if (t.frame) moulding(t, out, no, 0.02, t.YE - 0.13, t.YE, t.trim);                        // a board under the eaves
    for (int k = 0; k < 4; k++) {
        const WallF f = wallf(t, k);
        if (w.baySide != k) { wall(t, f.o, f.h, f.n, f.len, w.up[k], w.nup[k], 0); continue; }
        wall(t, f.o, f.h, f.n, w.bayU0, w.up[k], w.nup[k], 0);
        wall(t, f.o + f.h * w.bayU1, f.h, f.n, f.len - w.bayU1, w.up[k], w.nup[k], w.bayU1);
        V3 p[4]; bay_pts(t, p);
        const double c = w.bayCant, d = w.bayDepth, cl = m_sqrt(c * c + d * d);
        wall(t, p[0], normalize(f.h * c + f.n * d), normalize(f.n * c - f.h * d), cl, &w.bayEnd, 1, 0);
        wall(t, p[1], f.h, f.n, w.bayU1 - w.bayU0 - 2 * c, &w.bayFront, 1, 0);
        wall(t, p[2], normalize(f.h * c - f.n * d), normalize(f.n * c + f.h * d), cl, &w.bayEnd, 1, 0);
        if (t.Y1 > 0.5) {                                                                      // the bay's underside, and the brackets that carry it
            const V3 dn = UP * (t.Y1 - 0.05);
            face(t, p[0] + dn, p[1] + dn, p[2] + dn, p[3] + dn, scale(t.body2, 0.8), UP * -1.0);
            const double fl = w.bayU1 - w.bayU0 - 2 * c;
            for (int q = 0; q < 3; q++) {
                const V3 b = p[1] + f.h * (0.1 + (fl - 0.2) * q / 2) - f.n * d;
                bar(t, b - f.n * 0.02 + UP * (t.Y1 - 0.62), b + f.n * (d + 0.06) + UP * (t.Y1 - 0.08), 0.045, t.trim); bar(t, b - f.n * 0.02 + UP * (t.Y1 - 0.10), b + f.n * (d + 0.06) + UP * (t.Y1 - 0.10), 0.04, t.trim);
            }
        }
        if (d > w.overhang - 0.12) {                                                           // a bay standing out beyond the eaves: a flat of its own over it
            const V3 up = UP * (t.YE + 0.05), ex = f.n * 0.14;
            face(t, p[0] + up, p[1] + up + ex, p[2] + up + ex, p[3] + up, snowed(t, t.roof, 0.75), UP);
            face(t, p[1] + ex + UP * t.YE, p[2] + ex + UP * t.YE, p[2] + up + ex, p[1] + up + ex, t.trim, f.n);
        }
    }
}

// ---- awnings: hung under the eaves over a side's windows, the ends closed, a straight valance; of striped canvas, or plain
// (sheet metal on brackets, a pent roof) ----
void awnings(const Ctx& t) {
    const SwitchTower& w = *t.w;
    for (int i = 0; i < 4; i++) {
        if (w.awnSide[i] < 0 || w.awnU1[i] - w.awnU0[i] < 0.3) continue;
        Ctx r = t; const WallF f = wallf(t, w.awnSide[i]); r.o = f.o; r.e = f.h; r.s = f.n;
        const double u0 = w.awnU0[i], u1 = w.awnU1[i], v0 = w.awnOut[i] + 0.02, v1 = v0 + 0.70, yt = m_min(t.YE - 0.08, t.YH + 0.22), yb = yt - (w.awnPlain ? 0.36 : 0.58), e = w.awnPlain ? 0.0 : 0.12;
        const Col cv = snowed(t, w.awnc, 0.45), vc = scale(w.awnc, 0.85);
        const int ns = w.awnPlain ? 1 : (int)((u1 - u0) / 0.16) + 1;
        for (int k = 0; k < ns; k++) {                                                         // the slope, stripe by stripe
            const double a = (double)k / ns, b = (double)(k + 1) / ns;
            face(r, r.P(u0 + e + (u1 - u0 - 2 * e) * a, v0, yt), r.P(u0 + e + (u1 - u0 - 2 * e) * b, v0, yt), r.P(u0 + (u1 - u0) * b, v1, yb), r.P(u0 + (u1 - u0) * a, v1, yb), w.awnPlain ? cv : scale(cv, k & 1 ? 0.84 : 1.04), UP);
        }
        tri(r, r.P(u0 + e, v0, yt), r.P(u0, v0, yb), r.P(u0, v1, yb), scale(cv, 0.9), r.e * -1.0);
        tri(r, r.P(u1 - e, v0, yt), r.P(u1, v0, yb), r.P(u1, v1, yb), scale(cv, 0.9), r.e);
        face(r, r.P(u0, v1, yb), r.P(u1, v1, yb), r.P(u1, v1, yb - (w.awnPlain ? 0.05 : 0.11)), r.P(u0, v1, yb - (w.awnPlain ? 0.05 : 0.11)), vc, r.s);
        bar(r, r.P(u0, v0, yb - 0.02), r.P(u0, v1, yb), 0.012, IRON); bar(r, r.P(u1, v0, yb - 0.02), r.P(u1, v1, yb), 0.012, IRON);
    }
}

// ---- the roof ----
// its height over a point of the plan
double roof_y(const Ctx& t, double a, double b) {
    const SwitchTower& w = *t.w; const double ov = w.overhang, yg = t.YE + FASCIA;
    const double ea0 = t.XW - ov, ea1 = t.XE + ov, eb0 = t.ZN - ov, eb1 = t.ZS + ov;
    if (w.roof == SWT_ROOF_HIP) return yg + m_max(0.0, m_min(m_min(a - ea0, ea1 - a), m_min(b - eb0, eb1 - b))) * w.pitch;
    if (w.roof == SWT_ROOF_GABLE) return yg + m_max(0.0, w.ridgeE ? m_min(b - eb0, eb1 - b) : m_min(a - ea0, ea1 - a)) * w.pitch;
    if (w.roof == SWT_ROOF_SHED) return yg + (w.fall == SWT_S ? eb1 - b : w.fall == SWT_N ? b - eb0 : w.fall == SWT_E ? ea1 - a : a - ea0) * w.pitch;
    return yg + 0.10;
}
void roof(const Ctx& t) {
    const SwitchTower& w = *t.w; const double ov = w.overhang, yg = t.YE + FASCIA;
    const double ea0 = t.XW - ov, ea1 = t.XE + ov, eb0 = t.ZN - ov, eb1 = t.ZS + ov;
    const Col rf = snowed(t, t.roof, 0.75), sm = snowed(t, t.seam, 0.75);
    face(t, t.P(ea0, eb0, t.YE), t.P(ea1, eb0, t.YE), t.P(ea1, eb1, t.YE), t.P(ea0, eb1, t.YE), t.soffit, UP * -1.0);      // the eaves' boarded underside
    bx(t, ea0, ea1, eb0, eb1, t.YE, t.YE + 0.07, t.trim, false, NO_TOP | NO_BOT);                                        // the fascia, in two steps
    bx(t, ea0 - 0.03, ea1 + 0.03, eb0 - 0.03, eb1 + 0.03, t.YE + 0.07, yg, scale(t.trim, 0.92), false, NO_TOP);
    const double g = 0.03;
    auto seam = [&](V3 a, V3 b) { const V3 n = normalize(cross(b - a, cross(UP, b - a))) * 0.03, x = normalize(cross(UP, b - a)) * 0.018; face(t, a - x + n, a + x + n, b + x + n, b - x + n, sm, UP); };
    if (w.roof == SWT_ROOF_FLAT) {                                                             // a flat deck with a low kerb round it
        face(t, t.P(ea0 - g, eb0 - g, yg + 0.10), t.P(ea1 + g, eb0 - g, yg + 0.10), t.P(ea1 + g, eb1 + g, yg + 0.10), t.P(ea0 - g, eb1 + g, yg + 0.10), rf, UP);
        bx(t, ea0 - g, ea1 + g, eb0 - g, eb1 + g, yg, yg + 0.10, scale(t.trim, 0.9), false, NO_TOP | NO_BOT);
        return;
    }
    if (w.roof == SWT_ROOF_SHED) {                                                             // one slope
        const V3 c[4] = {t.P(ea0 - g, eb0 - g, roof_y(t, ea0, eb0)), t.P(ea1 + g, eb0 - g, roof_y(t, ea1, eb0)), t.P(ea1 + g, eb1 + g, roof_y(t, ea1, eb1)), t.P(ea0 - g, eb1 + g, roof_y(t, ea0, eb1))};
        face(t, c[0], c[1], c[2], c[3], rf, UP);
        for (int k = 0; k < 4; k++) { const V3 a = c[k], b = c[(k + 1) % 4]; if (a.y - t.o.y - yg > 0.02 || b.y - t.o.y - yg > 0.02) face(t, V3{a.x, t.o.y + yg, a.z}, V3{b.x, t.o.y + yg, b.z}, b, a, t.body2, cross(b - a, UP)); }
        if (w.seams) {
            const bool ns = w.fall == SWT_S || w.fall == SWT_N; const int n = (int)(((ns ? ea1 - ea0 : eb1 - eb0)) / 0.45);
            for (int i = 1; i < n; i++) { const double q = (ns ? ea0 : eb0) + (ns ? ea1 - ea0 : eb1 - eb0) * i / n; if (ns) seam(t.P(q, eb0, roof_y(t, q, eb0)), t.P(q, eb1, roof_y(t, q, eb1))); else seam(t.P(ea0, q, roof_y(t, ea0, q)), t.P(ea1, q, roof_y(t, ea1, q))); }
        }
        return;
    }
    // hipped or gabled: p across the ridge, q along it
    const bool re = w.roof == SWT_ROOF_GABLE ? w.ridgeE != 0 : (ea1 - ea0 > eb1 - eb0);
    auto R = [&](double p, double q, double y) { return re ? t.P(q, p, y) : t.P(p, q, y); };
    const double p0 = (re ? eb0 : ea0) - g, p1 = (re ? eb1 : ea1) + g, q0 = (re ? ea0 : eb0) - g, q1 = (re ? ea1 : eb1) + g, hw = (p1 - p0) / 2, pm = (p0 + p1) / 2, yr = yg + hw * w.pitch;
    const V3 E0 = R(p0, q0, yg), E1 = R(p1, q0, yg), E2 = R(p1, q1, yg), E3 = R(p0, q1, yg);
    if (w.roof == SWT_ROOF_GABLE) {
        const V3 A = R(pm, q0, yr), B = R(pm, q1, yr);
        face(t, E0, E3, B, A, rf, UP); face(t, E1, E2, B, A, rf, UP);
        const double w0 = q0 + ov + g, w1 = q1 - ov - g;                                       // the gables, on the end walls' own planes, over a pent at the eaves' level
        tri(t, R(p0, w0, yg), R(p1, w0, yg), R(pm, w0, yr), t.body2, (R(0, q0, 0) - R(0, q1, 0))); tri(t, R(p0, w1, yg), R(p1, w1, yg), R(pm, w1, yr), t.body2, (R(0, q1, 0) - R(0, q0, 0)));
        face(t, R(p0, q0, yg), R(p1, q0, yg), R(p1, w0, yg), R(p0, w0, yg), scale(t.trim, 1.1), UP); face(t, R(p0, q1, yg), R(p1, q1, yg), R(p1, w1, yg), R(p0, w1, yg), scale(t.trim, 1.1), UP);
        bar(t, E0, A, 0.04, t.trim); bar(t, E1, A, 0.04, t.trim); bar(t, E3, B, 0.04, t.trim); bar(t, E2, B, 0.04, t.trim);      // the verge boards
        if (w.seams) {
            const int n = (int)((q1 - q0) / 0.45);
            for (int i = 1; i < n; i++) { const double q = q0 + (q1 - q0) * i / n; seam(R(p0, q, yg), R(pm, q, yr)); seam(R(p1, q, yg), R(pm, q, yr)); }
            bar(t, A, B, 0.035, sm);
        }
        return;
    }
    const V3 A = R(pm, q0 + hw, yr), B = R(pm, q1 - hw, yr);
    tri(t, E0, E1, A, rf, UP); tri(t, E2, E3, B, rf, UP); face(t, E1, E2, B, A, rf, UP); face(t, E3, E0, A, B, rf, UP);
    if (w.seams) {                                                                             // standing seams about 0.45 m apart up each slope; the ridge and hips capped
        const int n = (int)((q1 - q0) / 0.45), m = (int)((p1 - p0) / 0.45);
        for (int i = 1; i < n; i++) {
            const double q = q0 + (q1 - q0) * i / n, dm = m_min(hw, m_min(q - q0, q1 - q));
            seam(R(p0, q, yg), R(p0 + dm, q, yg + dm * w.pitch)); seam(R(p1, q, yg), R(p1 - dm, q, yg + dm * w.pitch));
        }
        for (int i = 1; i < m; i++) {
            const double p = p0 + (p1 - p0) * i / m, dm = m_min(p - p0, p1 - p);
            seam(R(p, q0, yg), R(p, q0 + dm, yg + dm * w.pitch)); seam(R(p, q1, yg), R(p, q1 - dm, yg + dm * w.pitch));
        }
        if (q1 - q0 - 2 * hw > 0.05) bar(t, A, B, 0.035, sm);
        bar(t, E0, A, 0.03, sm); bar(t, E1, A, 0.03, sm); bar(t, E2, B, 0.03, sm); bar(t, E3, B, 0.03, sm);
    }
}
void chimney(const Ctx& t) {
    const SwitchTower& w = *t.w; if (!w.chimney) return;
    const double a = w.chA, b = w.chB, py = roof_y(t, a, b);
    if (w.chimney == 1) {                                                                      // an iron stovepipe with its cap
        tube(t, a, b, 0.15, 0.11, py - 0.10, py + 0.10, IRON, false, false); tube(t, a, b, 0.085, 0.085, py, py + 1.10, IRON, false, false);
        tube(t, a, b, 0.19, 0.19, py + 1.10, py + 1.12, IRON, false, false); tube(t, a, b, 0.19, 0.03, py + 1.12, py + 1.24, IRON, false, false);
    } else {                                                                                   // a brick stack with a stone cap
        const double top = m_max(py + 0.9, t.YE + FASCIA + 0.9);
        bx(t, a - 0.24, a + 0.24, b - 0.24, b + 0.24, t.YE, top, BRICK, false, NO_TOP | NO_BOT); bx(t, a - 0.29, a + 0.29, b - 0.29, b + 0.29, top, top + 0.09, snowed(t, CONC, 0.5), false, 0);
    }
}

// ---- the stair outside: a landing at the door, a flight down, and (where it turns) a lower landing and the last steps ----
void stair(const Ctx& t0) {
    const SwitchTower& w = *t0.w; if (!w.stair) return;
    Ctx t = t0; t.o = t0.P(w.stA, w.stB, 0); t.e = t0.H(w.stFa, w.stFb); t.s = t0.H(-w.stFb, w.stFa);      // a: the way down from the flight's head; b: across it
    const double Y1 = w.stTop, foot = w.stand == SWT_ON_GROUND ? m_min(t.gnd, Y1 - 0.18) : 0, hw = 0.45, YL = w.stTurn ? m_min(foot + 0.95, Y1 - 0.4) : foot;
    const bool stone = !t.frame && w.stand == SWT_ON_GROUND;                                     // a masonry tower on the ground: concrete steps
    const Col tr = stone ? snowed(t, CONC, 0.4) : snowed(t, TREAD, 0.4), st = stone ? scale(CONC, 0.85) : t.body;
    const int n1 = (int)((Y1 - YL) / 0.205) + 1, n2 = 5;
    const double rise1 = (Y1 - YL) / n1, go1 = w.stTurn ? 0.20 : 0.23, run = go1 * (n1 - 1), rise2 = (YL - foot) / n2, go2 = 0.21;
    bx(t, -w.stLand, 0, -hw, hw, Y1 - 0.06, Y1, tr, false, 0);                                 // the landing at the door
    for (int k = 0; k < n1 - 1; k++) {                                                         // treads, each with its riser
        const double a0 = go1 * k, y = Y1 - rise1 * (k + 1);
        bx(t, a0, a0 + go1 + 0.02, -hw + 0.03, hw - 0.03, y - 0.04, y, tr, false, NO_N | NO_S);
        face(t, t.P(a0, -hw + 0.03, y), t.P(a0, hw - 0.03, y), t.P(a0, hw - 0.03, y + rise1 - 0.04), t.P(a0, -hw + 0.03, y + rise1 - 0.04), scale(st, 0.9), t.e);
    }
    for (int side = 0; side < 2; side++) {                                                     // the strings
        const double b = side ? hw : -hw, sg = side ? 1 : -1;
        const V3 a0 = t.P(0, b, Y1), a1 = t.P(run, b, YL);
        face(t, a0 + UP * 0.05, a1 + UP * 0.05, a1 - UP * 0.30, a0 - UP * 0.30, st, t.s * sg);
    }
    const double tn = w.stTurn;
    if (w.stTurn) {
        bx(t, run, run + 0.95, -hw, hw, YL - 0.06, YL, tr, false, 0);                          // the lower landing, on posts
        const double la0 = run + 0.05, la1 = run + 0.90;
        for (int k = 0; k < n2 - 1; k++) {
            const double b0 = tn * (hw + go2 * k), b1 = tn * (hw + go2 * (k + 1) + 0.02), y = YL - rise2 * (k + 1);
            bx(t, la0, la1, m_min(b0, b1), m_max(b0, b1), y - 0.04, y, tr, false, NO_E | NO_W);
            face(t, t.P(la0, b0, y), t.P(la1, b0, y), t.P(la1, b0, y + rise2 - 0.04), t.P(la0, b0, y + rise2 - 0.04), scale(st, 0.9), t.s * tn);
        }
        const double bf = tn * (hw + go2 * (n2 - 1));
        for (int side = 0; side < 2; side++) { const double a = side ? la1 : la0; face(t, t.P(a, tn * hw, YL + 0.03), t.P(a, bf, foot + rise2 + 0.03), t.P(a, bf, foot), t.P(a, tn * hw, YL - 0.30), st, t.e * (side ? 1.0 : -1.0)); }
        for (int k = 0; k < 4; k++) bar(t, t.P(k & 1 ? run + 0.90 : run + 0.05, k & 2 ? hw - 0.05 : -hw + 0.05, foot), t.P(k & 1 ? run + 0.90 : run + 0.05, k & 2 ? hw - 0.05 : -hw + 0.05, YL - 0.06), 0.045, st);
    }
    if (Y1 - foot > 0.5) for (int side = 0; side < 2; side++) bar(t, t.P(-0.06, side ? hw - 0.05 : -hw + 0.05, foot), t.P(-0.06, side ? hw - 0.05 : -hw + 0.05, Y1 - 0.06), 0.05, st);      // posts under the landing's outer end
    if (stone && Y1 - foot > 0.3) bx(t, -w.stLand, 0, -hw, hw, foot, Y1 - 0.06, st, false, NO_TOP | NO_BOT);      // (concrete steps: the landing a block)
    if (w.stair == 2 || stone) for (int side = 0; side < 2; side++) {                                   // boarded in under the landing and the flight: upright boards, on both sides
        const double b = side ? hw - 0.01 : -hw + 0.01; const int nb = (int)((run + w.stLand) / 0.28) + 1;
        auto top = [&](double a) { return a <= 0 ? Y1 - 0.06 : Y1 - 0.30 - a * (Y1 - YL) / m_max(run, 0.01); };
        for (int k = 0; k < nb; k++) {
            const double a0 = -w.stLand + (run + w.stLand) * k / nb, a1 = -w.stLand + (run + w.stLand) * (k + 1) / nb;
            if (top(a1) < foot + 0.05) break;
            face(t, t.P(a0, b, foot), t.P(a1, b, foot), t.P(a1, b, top(a1)), t.P(a0, b, top(a0)), scale(t.body, 0.86 + 0.16 * hash2(k, side + 3)), t.s * (side ? 1.0 : -1.0));
        }
    }
    // pipe rails: a top rail and a middle one on posts; none across the door
    const double hr = 0.92;
    auto rail = [&](V3 p, V3 q) { bar(t, p + UP * hr, q + UP * hr, 0.02, IRON); bar(t, p + UP * hr * 0.5, q + UP * hr * 0.5, 0.016, IRON); };
    auto post = [&](V3 p) { bar(t, p, p + UP * hr, 0.024, IRON); };
    for (int side = 0; side < 2; side++) {
        const double b = side ? hw - 0.02 : -hw + 0.02; const bool wallside = w.stWall == (side ? 1 : -1);
        const V3 p0 = t.P(-w.stLand + 0.03, b, Y1), p1 = t.P(0, b, Y1), p2 = t.P(run, b, YL);
        if (!wallside) { rail(p0, p1); post(p0); }
        rail(p1, p2); post(p1); post(p2); post(mix(p1, p2, 0.5));
        if (w.stTurn && (side ? tn < 0 : tn > 0)) { const V3 p3 = t.P(run + 0.92, b, YL); rail(p2, p3); post(p3); }
    }
    if (w.stWall) rail(t.P(-w.stLand + 0.03, -hw + 0.02, Y1), t.P(-w.stLand + 0.03, hw - 0.02, Y1));      // the landing's back end, where the door is in the wall beside it
    if (w.stTurn) {
        const double bf = tn * (hw + go2 * (n2 - 1));
        const V3 e0 = t.P(run + 0.92, -tn * (hw - 0.02), YL), e1 = t.P(run + 0.92, tn * hw, YL), e2 = t.P(run + 0.92, bf, foot);
        rail(e0, e1); rail(e1, e2); post(e1); post(e2); post(e0);
        const V3 w1 = t.P(run + 0.03, tn * hw, YL), w2 = t.P(run + 0.03, bf, foot);
        rail(w1, w2); post(w1); post(w2);
    }
}

// ---- a lamp outside: a gooseneck from the wall, a reflector, the bulb ----
void outside_lamp(const Ctx& t, double a, double b, double y, double r, double h, double arm0a, double arm0b) {
    const double ya = y + h + 0.22;
    bar(t, t.P(arm0a, arm0b, ya), t.P(a, b, ya), 0.016, IRON); bar(t, t.P(a, b, ya), t.P(a, b, y + h), 0.016, IRON);
    tube(t, a, b, r, 0.04, y, y + h, scale(t.body, 1.3), false, false);                         // the reflector's back,
    tube(t, a, b, r - 0.012, 0.03, y - 0.004, y + h - 0.012, SHADE, true, false);              // its white inside, in the bulb's light
    tube(t, a, b, 0.035, 0.03, y - 0.05, y + 0.05, bulb(t), false, true); tri(t, t.P(a - 0.035, b, y - 0.05), t.P(a + 0.035, b - 0.03, y - 0.05), t.P(a + 0.035, b + 0.03, y - 0.05), bulb(t), UP * -1.0);
}
// A lamp under its reflector lights what stands near it and a pool on what lies under it: every vertex of m from v0 on
// that is turned toward the lamp and stands within `near` of it, or lies face up well below it within `pool` of the point
// under it, becomes a lamplit surface (a normal of length 2 and the lamp's threshold in its alpha, gfx.h). A face only
// partly within reach fades across to its vertices that are not, so the light dies away over a face's width and nothing
// is lit whole.
void lamplight(MeshBuilder& m, int v0, V3 lamp, double near, double pool) {
    for (int i = v0; i < m.v.n; i++) {
        Vertex& x = m.v[i];
        if (x.c[3] != 255) continue;                                                           // a lamp, or lit already
        const V3 p = {x.p[0], x.p[1], x.p[2]}, n = {x.n[0], x.n[1], x.n[2]}, d = lamp - p;
        if (d.y < 0.03 || dot(n, d) < 0.03) continue;
        if (dot(d, d) > near * near && !(n.y > 0.9 && d.y > 1.6 && d.x * d.x + d.z * d.z < pool * pool)) continue;
        x.n[0] *= 2; x.n[1] *= 2; x.n[2] *= 2; x.c[3] = LIT;
    }
}

// ---- the room ----
// An interlocking machine of the desk-high kind (as a Union Switch & Signal Model 14): a black case against a wall, its
// levers in a row along the top of the side the towerman stands at, over a sloped panel of indication lights. In the
// wall's own frame: a along the wall, b into the room, the case from a0 to a1.
void machine_desk(const Ctx& t, double a0, double a1, int levers) {
    const double dp = 0.62, hi = t.Y1 + 1.05, bf = dp;
    bx(t, a0, a1, 0, dp, t.Y1, hi, MACHINE, true);
    const V3 F = t.s;
    const V3 q0 = t.P(a0 + 0.06, bf + 0.012, hi - 0.34), q1 = t.P(a1 - 0.06, bf + 0.012, hi - 0.34), q2 = t.P(a1 - 0.06, bf + 0.085, hi - 0.10), q3 = t.P(a0 + 0.06, bf + 0.085, hi - 0.10);
    face(t, q0, q1, q2, q3, scale(MACHINE, 1.5), F, true);
    static const Col LAMPS[4] = {{226, 46, 34, 255}, {240, 186, 70, 255}, {236, 232, 214, 255}, {70, 200, 110, 255}};
    const int nl = levers + 2;
    const V3 pn = normalize(cross(q1 - q0, q3 - q0)), po = pn * (dot(pn, F) > 0 ? 0.006 : -0.006);
    for (int r = 0; r < 2; r++) for (int k = 0; k < nl; k++) {                                  // the lights: red, amber, white, green (they burn day and night in a manned tower)
        if (hash2(k * 3 + levers, r + 7) < 0.35) continue;                                      // not every light burns
        const V3 c = mix(mix(q0, q1, (k + 0.5) / nl), mix(q3, q2, (k + 0.5) / nl), 0.3 + 0.4 * r) + po;
        const V3 du = normalize(q1 - q0) * 0.016, dv = normalize(q3 - q0) * 0.016;
        Col lc = LAMPS[(int)(hash2(k, r + levers) * 3.99)]; if (t.lit) lc.a = LAMP_ALWAYS;
        face(t, c - du - dv, c + du - dv, c + du + dv, c - du + dv, lc, F);
    }
    for (int k = 0; k < levers; k++) {                                                         // the levers: red a signal, red with a yellow grip a signal and trip, black a switch
        const double a = a0 + 0.14 + (a1 - a0 - 0.28) * k / m_max(1.0, levers - 1.0); const int kind = (k * 5 + levers) % 4;
        const Col lc = kind == 1 || kind == 2 ? Col{20, 20, 21, 255} : Col{176, 36, 28, 255};
        const V3 p = t.P(a, bf - 0.07, hi), q = p + UP * 0.13 + F * 0.06;
        bar(t, p, q, 0.011, lc, true);
        if (kind == 3) bar(t, mix(p, q, 0.62), q, 0.013, Col{226, 190, 60, 255}, true);
    }
}
// A frame of tall levers (a mechanical machine, the levers worked by hand): a low iron frame against the wall, the levers
// standing from it and leaning to the wall, each with its catch handle; red a signal, black a switch, blue a lock, white spare.
void machine_frame(const Ctx& t, double a0, double a1, int levers) {
    bx(t, a0, a1, 0.10, 0.52, t.Y1, t.Y1 + 0.16, MACHINE, true);
    bx(t, a0 + 0.04, a1 - 0.04, 0.20, 0.42, t.Y1 + 0.16, t.Y1 + 0.30, scale(MACHINE, 1.4), true);
    static const Col KIND[4] = {{176, 36, 28, 255}, {24, 24, 26, 255}, {36, 64, 130, 255}, {214, 210, 196, 255}};
    for (int k = 0; k < levers; k++) {
        const double a = a0 + 0.10 + (a1 - a0 - 0.20) * k / m_max(1.0, levers - 1.0);
        const int kind = hash2(k, levers) < 0.42 ? 0 : hash2(k, levers) < 0.80 ? 1 : hash2(k, levers) < 0.92 ? 2 : 3;
        const bool over = hash2(k * 7 + 1, levers + 3) < 0.25;                                  // a lever pulled over: it leans into the room
        const V3 p = t.P(a, 0.31, t.Y1 + 0.28), q = t.P(a, over ? 0.62 : 0.22, t.Y1 + 1.36);
        bar(t, p, q, 0.014, KIND[kind], true);
        bar(t, mix(p, q, 0.84), q + UP * 0.03, 0.019, Col{150, 150, 146, 255}, true);           // the bright handle
    }
}
// A control panel (the towers of 1943): a black steel cabinet against the wall, the track diagram in white on its face with
// its indication lights, miniature levers in a row on a shelf under the diagram.
void machine_panel(const Ctx& t, double a0, double a1) {
    const double dp = 0.50, hi = t.Y1 + 1.30, L = a1 - a0 - 0.2, y0 = t.Y1 + 0.66, H = 0.54;
    bx(t, a0, a1, 0, dp, t.Y1, hi, MACHINE, true);
    const V3 F = t.s, d0 = t.P(a0 + 0.1, dp + 0.012, y0), U = t.e * L, V = UP * H;
    auto line = [&](double u0, double v0, double u1, double v1) { const V3 p = d0 + U * u0 + V * v0, q = d0 + U * u1 + V * v1; const V3 x = normalize(cross(q - p, F)) * 0.009; face(t, p - x, q - x, q + x, p + x, PAPER, F, true); };
    line(0.03, 0.56, 0.97, 0.56); line(0.03, 0.40, 0.97, 0.40); line(0.30, 0.40, 0.40, 0.56); line(0.56, 0.56, 0.66, 0.40);
    line(0.20, 0.22, 0.80, 0.22); line(0.20, 0.22, 0.12, 0.40); line(0.80, 0.22, 0.88, 0.40); line(0.50, 0.74, 0.92, 0.74); line(0.50, 0.74, 0.44, 0.56);
    static const Col LAMPS[3] = {{226, 46, 34, 255}, {240, 186, 70, 255}, {70, 200, 110, 255}};
    for (int k = 0; k < 14; k++) {                                                             // lights along the diagram's tracks
        if (hash2(k * 5 + 2, 9) < 0.3) continue;
        const V3 c = d0 + U * (0.06 + 0.88 * hash2(k, 31)) + V * (k % 3 == 0 ? 0.56 : k % 3 == 1 ? 0.40 : 0.22) + F * 0.004;
        Col lc = LAMPS[k % 3]; if (t.lit) lc.a = LAMP_ALWAYS;
        face(t, c - t.e * 0.013 - UP * 0.013, c + t.e * 0.013 - UP * 0.013, c + t.e * 0.013 + UP * 0.013, c - t.e * 0.013 + UP * 0.013, lc, F);
    }
    bx(t, a0 + 0.05, a1 - 0.05, dp, dp + 0.15, t.Y1 + 0.52, t.Y1 + 0.56, scale(MACHINE, 1.5), true, 0);      // the shelf, and the levers on it
    const int n = (int)((a1 - a0 - 0.3) / 0.11);
    for (int k = 0; k < n; k++) { const double a = a0 + 0.15 + (a1 - a0 - 0.3) * k / m_max(1.0, n - 1.0); bar(t, t.P(a, dp + 0.08, t.Y1 + 0.56), t.P(a, dp + 0.10, t.Y1 + 0.63), 0.008, k % 3 ? Col{24, 24, 26, 255} : Col{176, 36, 28, 255}, true); }
}
void stool(const Ctx& t, double a, double b) {
    tube(t, a, b, 0.16, 0.16, t.Y1 + 0.60, t.Y1 + 0.64, WOOD, true, true);
    for (int k = 0; k < 4; k++) { const double da = k & 1 ? 0.13 : -0.13, db = k & 2 ? 0.13 : -0.13; bar(t, t.P(a + da * 1.25, b + db * 1.25, t.Y1), t.P(a + da * 0.8, b + db * 0.8, t.Y1 + 0.60), 0.016, scale(WOOD, 0.8), true); }
}
// a lamp hung from the ceiling: a cord, a shallow shade of opal glass, the bulb
void hung_lamp(const Ctx& t, double a, double b) {
    const double y = t.YC - 0.52;
    bar(t, t.P(a, b, t.YC), t.P(a, b, y + 0.09), 0.008, IRON, true);
    tube(t, a, b, 0.17, 0.03, y, y + 0.09, SHADE, true, false);
    tube(t, a, b, 0.032, 0.028, y - 0.045, y + 0.05, bulb(t), false, true); tri(t, t.P(a - 0.032, b, y - 0.045), t.P(a + 0.032, b - 0.028, y - 0.045), t.P(a + 0.032, b + 0.028, y - 0.045), bulb(t), UP * -1.0);
}
// a wall's frame for what stands against it inside: a along the wall (as from outside), b into the room from its inner face
Ctx inside(const Ctx& t, int k) { Ctx r = t; const WallF f = wallf(t, k); r.o = f.o - f.n * WT; r.e = f.h; r.s = f.n * -1.0; return r; }
void room(const Ctx& t) {
    const SwitchTower& w = *t.w; const double Y1 = t.Y1;
    // floor and ceiling, the bay's with them
    face(t, t.P(t.XW, t.ZN, Y1), t.P(t.XE, t.ZN, Y1), t.P(t.XE, t.ZS, Y1), t.P(t.XW, t.ZS, Y1), INFLOOR, UP, true);
    V3 bp[4]; if (w.baySide >= 0) { bay_pts(t, bp); face(t, bp[0] + UP * Y1, bp[1] + UP * Y1, bp[2] + UP * Y1, bp[3] + UP * Y1, INFLOOR, UP, true); }
    // the ceiling in squares, each corner in the lamps' light or not as it is near one of them: brightest over the lamps,
    // dying away toward the corners
    auto near = [&](V3 p) { for (int k = 0; k < w.nlamps; k++) { const V3 d = p - t.P(w.lampA[k], w.lampB[k], t.YC); if (d.x * d.x + d.z * d.z < 1.45 * 1.45) return true; } return false; };
    auto cell = [&](const V3* q) {
        u32 v[4];
        for (int k = 0; k < 4; k++) { const bool on = t.lit && near(q[k]); Col c = INCEIL; if (on) c.a = LIT; v[k] = t.m->vert(q[k], UP * (on ? -2.0 : -1.0), c); }
        t.m->tri(v[0], v[1], v[2]); t.m->tri(v[0], v[2], v[3]);
    };
    { const int na = (int)((t.XE - t.XW) / 0.42) + 1, nb = (int)((t.ZS - t.ZN) / 0.42) + 1;
      for (int j = 0; j < nb; j++) for (int i = 0; i < na; i++) {
          const double a0 = t.XW + (t.XE - t.XW) * i / na, a1 = t.XW + (t.XE - t.XW) * (i + 1) / na, b0 = t.ZN + (t.ZS - t.ZN) * j / nb, b1 = t.ZN + (t.ZS - t.ZN) * (j + 1) / nb;
          const V3 q[4] = {t.P(a0, b0, t.YC), t.P(a1, b0, t.YC), t.P(a1, b1, t.YC), t.P(a0, b1, t.YC)}; cell(q);
      }
      if (w.baySide >= 0) { const V3 q[4] = {bp[0] + UP * t.YC, bp[1] + UP * t.YC, bp[2] + UP * t.YC, bp[3] + UP * t.YC}; cell(q); } }
    if (w.machSide >= 0 && w.levers > 0) {                                                     // the machine, and the towerman's stool before it
        const Ctx r = inside(t, w.machSide);
        if (w.machine == SWT_MACHINE_FRAME) machine_frame(r, w.machU0, w.machU1, w.levers);
        else if (w.machine == SWT_MACHINE_PANEL) { machine_panel(r, w.machU0, w.machU1); stool(r, (w.machU0 + w.machU1) / 2, 1.20); }
        else { machine_desk(r, w.machU0, w.machU1, w.levers); stool(r, (w.machU0 + w.machU1) / 2, 1.12); }
    }
    if (w.deskSide >= 0) {                                                                     // a desk: the train sheet, a telephone, a gooseneck lamp; a chair at it
        const Ctx r = inside(t, w.deskSide);
        const double u0 = w.deskU0, u1 = u0 + 1.24, dp = 0.64, dt = Y1 + 0.76;
        bx(r, u0, u1, 0, dp, dt - 0.04, dt, WOOD, true, 0);
        bx(r, u0 + 0.03, u0 + 0.40, 0.02, dp - 0.04, Y1, dt - 0.04, scale(WOOD, 0.85), true, NO_TOP | NO_BOT); bx(r, u1 - 0.40, u1 - 0.03, 0.02, dp - 0.04, Y1, dt - 0.04, scale(WOOD, 0.85), true, NO_TOP | NO_BOT);
        face(r, r.P(u0 + 0.42, 0.14, dt + 0.004), r.P(u0 + 0.96, 0.14, dt + 0.004), r.P(u0 + 0.96, 0.54, dt + 0.004), r.P(u0 + 0.42, 0.54, dt + 0.004), PAPER, UP, true);
        bx(r, u0 + 0.08, u0 + 0.30, 0.08, 0.26, dt, dt + 0.07, IRON, true); bar(r, r.P(u0 + 0.07, 0.17, dt + 0.11), r.P(u0 + 0.31, 0.17, dt + 0.11), 0.022, IRON, true);
        { const double la = u1 - 0.14, lb = 0.12;
          tube(r, la, lb, 0.07, 0.06, dt, dt + 0.025, IRON, true, true); bar(r, r.P(la, lb, dt + 0.02), r.P(la, lb, dt + 0.34), 0.010, IRON, true); bar(r, r.P(la, lb, dt + 0.34), r.P(la - 0.20, lb + 0.22, dt + 0.40), 0.010, IRON, true);
          const V3 hd = r.P(la - 0.22, lb + 0.24, dt + 0.30);
          tube(r, la - 0.22, lb + 0.24, 0.09, 0.03, dt + 0.30, dt + 0.41, Col{36, 62, 44, 255}, true, false);
          tri(r, hd + r.H(-0.03, 0), hd + r.H(0.03, -0.026), hd + r.H(0.03, 0.026), bulb(t), UP * -1.0); tube(r, la - 0.22, lb + 0.24, 0.03, 0.026, dt + 0.30, dt + 0.37, bulb(t), false, false); }
        { const double ca = u0 + 0.62, cb = dp + 0.40;                                         // the chair
          bx(r, ca - 0.20, ca + 0.20, cb - 0.20, cb + 0.20, Y1 + 0.42, Y1 + 0.46, WOOD, true, 0); bx(r, ca - 0.20, ca + 0.20, cb + 0.165, cb + 0.20, Y1 + 0.46, Y1 + 0.90, WOOD, true);
          for (int k = 0; k < 4; k++) bar(r, r.P(ca + (k & 1 ? 0.17 : -0.17), cb + (k & 2 ? 0.17 : -0.17), Y1), r.P(ca + (k & 1 ? 0.17 : -0.17), cb + (k & 2 ? 0.17 : -0.17), Y1 + 0.42), 0.018, scale(WOOD, 0.8), true); }
    }
    if (w.chimney) {                                                                           // the stove under its pipe, on an iron plate
        const double sa = w.chA, sb = w.chB;
        tube(t, sa, sb, 0.17, 0.20, Y1 + 0.12, Y1 + 0.30, IRON, true, false); tube(t, sa, sb, 0.20, 0.25, Y1 + 0.30, Y1 + 0.52, IRON, true, false);
        tube(t, sa, sb, 0.25, 0.19, Y1 + 0.52, Y1 + 0.78, IRON, true, false); tube(t, sa, sb, 0.19, 0.15, Y1 + 0.78, Y1 + 0.92, IRON, true, true);
        for (int k = 0; k < 3; k++) bar(t, t.P(sa + 0.16 * m_cos(k * 2.094), sb + 0.16 * m_sin(k * 2.094), Y1), t.P(sa + 0.13 * m_cos(k * 2.094), sb + 0.13 * m_sin(k * 2.094), Y1 + 0.14), 0.02, IRON, true);
        tube(t, sa, sb, 0.065, 0.065, Y1 + 0.92, t.YC, scale(IRON, 1.25), true, false);
        bx(t, sa - 0.34, sa + 0.34, sb - 0.34, sb + 0.34, Y1, Y1 + 0.012, Col{92, 94, 96, 255}, true);
    }
    for (int k = 0; k < w.nlamps; k++) hung_lamp(t, w.lampA[k], w.lampB[k]);
}

// ---- a name board on a wall: black letters on a white board ----
void name_board(const Ctx& t) {
    const SwitchTower& w = *t.w; if (!w.sign || !w.sign[0] || w.signSide < 0) return;
    const WallF f = wallf(t, w.signSide);
    const double hgt = 0.20, gap = 1.1, un = hgt / 6, th = 0.032; double W = -gap * un, gw;
    for (const char* p = w.sign; *p; p++) { glyph(*p, gw); W += (gw + gap) * un; }
    const V3 o = f.o + f.h * (w.signU - W / 2) + UP * w.signY + f.n * 0.05;
    const V3 b0 = o - f.h * 0.12 - UP * 0.08 - f.n * 0.012, b1 = o + f.h * (W + 0.12) - UP * 0.08 - f.n * 0.012;
    face(t, b0, b1, b1 + UP * (hgt + 0.16), b0 + UP * (hgt + 0.16), WHITE, f.n);
    double pen = 0;
    for (const char* p = w.sign; *p; p++) {
        const char* gl = glyph(*p, gw); bool have = false; double pu = 0, pv = 0;
        for (; *gl; gl += (*gl == ' ' ? 1 : 2)) {
            if (*gl == ' ') { have = false; continue; }
            const double gu = pen + (gl[0] - 'a') / 2.0 * un, gv = (gl[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto Q = [&](double a, double b) { return o + f.h * a + UP * b; };
                    face(t, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), IRON, f.n);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (gw + gap) * un;
    }
}

// ---- the plain form, for far off: the masses, the roof, the operating storey's windows as panes that light at dusk ----
void far_form(const Ctx& t, const RouteData* rd, V3 anchor) {
    const SwitchTower& w = *t.w;
    if (w.stand == SWT_ON_GROUND) bx(t, t.LW - 0.08, t.LE + 0.08, t.LN - 0.08, t.LS + 0.08, t.hang ? -(double)w.rise - 1.2 : t.gnd - 1.5, 0, CONC, false, NO_TOP | NO_BOT);
    else {
        bx(t, w.dk[0], w.dk[1], w.dk[2], w.dk[3], w.stand == SWT_ON_PLATFORM ? -(double)w.floor - 0.5 : -0.5, 0, PLANK, false, 0);
        if (w.dk2[1] - w.dk2[0] > 0.1 && w.dk2[3] - w.dk2[2] > 0.1) bx(t, w.dk2[0], w.dk2[1], w.dk2[2], w.dk2[3], -0.4, 0, PLANK, false, 0);
        if (w.stand == SWT_ON_POSTS || (w.stand == SWT_ON_STRUCTURE && w.dkCols)) {            // its legs
            double lo = -6.2 - (double)w.floor;
            if (rd) { const V3 p = t.P(0, 0, 0) + anchor; lo = world_ground(*rd, p.x, p.z) - p.y; }
            for (int k = 0; k < 4; k++) { const double a = k & 1 ? w.dk[1] - 0.2 : w.dk[0] + 0.2, b = k & 2 ? w.dk[3] - 0.2 : w.dk[2] + 0.2; bx(t, a - 0.12, a + 0.12, b - 0.12, b + 0.12, lo, -0.5, STEEL, false, NO_TOP | NO_BOT); }
        }
    }
    if (t.over) { bx(t, t.LW, t.LE, t.LN, t.LS, 0, t.Y1, t.body, false, NO_TOP | NO_BOT); bx(t, t.XW, t.XE, t.ZN, t.ZS, t.Y1, t.YE, t.body2, false, NO_TOP); }
    else if (t.Y1 > 0.5) { bx(t, t.XW, t.XE, t.ZN, t.ZS, 0, t.Y1, t.body, false, NO_TOP | NO_BOT); bx(t, t.XW, t.XE, t.ZN, t.ZS, t.Y1, t.YE, t.body2, false, NO_TOP | NO_BOT); }
    else bx(t, t.XW, t.XE, t.ZN, t.ZS, 0, t.YE, t.body2, false, NO_TOP | NO_BOT);
    if (w.shedSide >= 0 && w.shedFlat) { Ctx r = t; const WallF f = wallf_low(t, w.shedSide); r.o = f.o; r.e = f.h; r.s = f.n; bx(r, w.shedU0, w.shedU1, 0, w.shedDepth, 0, w.shedH, t.body, false, NO_BOT | NO_N); }
    Col pane = PANE; if (t.lit) pane.a = LIT;
    auto panes = [&](const WallF& f, const SwtHole* hs, int nh, double off, double len) {
        for (int i = 0; i < nh; i++) {
            const SwtHole& e = hs[i]; if (!e.nx || e.solid > e.y0 + 0.01 || e.u0 - off < -1e-3 || e.u1 - off > len + 1e-3) continue;
            const V3 a = f.o + f.h * (e.u0 - off) + f.n * 0.02, b = f.o + f.h * (e.u1 - off) + f.n * 0.02;
            face(t, a + UP * e.y0, b + UP * e.y0, b + UP * e.y1, a + UP * e.y1, pane, f.n);
        }
    };
    for (int k = 0; k < 4; k++) {
        const WallF f = wallf(t, k);
        if (w.baySide != k) { panes(f, w.up[k], w.nup[k], 0, f.len); continue; }
        panes(f, w.up[k], w.nup[k], 0, w.bayU0);
        WallF f2 = f; f2.o = f.o + f.h * w.bayU1; panes(f2, w.up[k], w.nup[k], w.bayU1, f.len - w.bayU1);
        V3 p[4]; bay_pts(t, p); const V3 lo = UP * t.Y1, hi = UP * t.YE;
        face(t, p[0] + lo, p[1] + lo, p[1] + hi, p[0] + hi, t.body2, f.n - f.h); face(t, p[1] + lo, p[2] + lo, p[2] + hi, p[1] + hi, t.body2, f.n); face(t, p[2] + lo, p[3] + lo, p[3] + hi, p[2] + hi, t.body2, f.n + f.h);
        face(t, p[0] + lo, p[1] + lo, p[2] + lo, p[3] + lo, t.body2, UP * -1.0);
        WallF fb = f; fb.o = p[1]; panes(fb, &w.bayFront, 1, 0, w.bayU1 - w.bayU0 - 2 * w.bayCant);
    }
    // the roof, without its seams
    const double ov = w.overhang, ea0 = t.XW - ov, ea1 = t.XE + ov, eb0 = t.ZN - ov, eb1 = t.ZS + ov, yg = t.YE + 0.1;
    const Col rf = snowed(t, t.roof, 0.75);
    face(t, t.P(ea0, eb0, t.YE), t.P(ea1, eb0, t.YE), t.P(ea1, eb1, t.YE), t.P(ea0, eb1, t.YE), t.soffit, UP * -1.0);
    if (w.roof == SWT_ROOF_FLAT || w.roof == SWT_ROOF_SHED) {
        const V3 c[4] = {t.P(ea0, eb0, roof_y(t, ea0, eb0)), t.P(ea1, eb0, roof_y(t, ea1, eb0)), t.P(ea1, eb1, roof_y(t, ea1, eb1)), t.P(ea0, eb1, roof_y(t, ea0, eb1))};
        face(t, c[0], c[1], c[2], c[3], rf, UP);
        for (int k = 0; k < 4; k++) { const V3 a = c[k], b = c[(k + 1) % 4]; face(t, V3{a.x, t.o.y + t.YE, a.z}, V3{b.x, t.o.y + t.YE, b.z}, b, a, t.body2, cross(b - a, UP)); }
    } else {
        const bool re = w.roof == SWT_ROOF_GABLE ? w.ridgeE != 0 : (ea1 - ea0 > eb1 - eb0);
        auto R = [&](double p, double q, double y) { return re ? t.P(q, p, y) : t.P(p, q, y); };
        const double p0 = re ? eb0 : ea0, p1 = re ? eb1 : ea1, q0 = re ? ea0 : eb0, q1 = re ? ea1 : eb1, hw = (p1 - p0) / 2, pm = (p0 + p1) / 2, yr = yg + hw * w.pitch, in = w.roof == SWT_ROOF_GABLE ? 0 : hw;
        const V3 E0 = R(p0, q0, yg), E1 = R(p1, q0, yg), E2 = R(p1, q1, yg), E3 = R(p0, q1, yg), A = R(pm, q0 + in, yr), B = R(pm, q1 - in, yr);
        tri(t, E0, E1, A, w.roof == SWT_ROOF_GABLE ? t.body2 : rf, w.roof == SWT_ROOF_GABLE ? R(0, q0, 0) - R(0, q1, 0) : UP); tri(t, E2, E3, B, w.roof == SWT_ROOF_GABLE ? t.body2 : rf, w.roof == SWT_ROOF_GABLE ? R(0, q1, 0) - R(0, q0, 0) : UP);
        face(t, E1, E2, B, A, rf, UP); face(t, E3, E0, A, B, rf, UP);
    }
    if (w.stair) {                                                                             // the stair as a ramp, the landing as a block
        Ctx r = t; r.o = t.P(w.stA, w.stB, 0); r.e = t.H(w.stFa, w.stFb); r.s = t.H(-w.stFb, w.stFa);
        const double top = w.stTop, foot = w.stand == SWT_ON_GROUND ? m_min(t.gnd, top - 0.18) : 0, run = (top - foot) * 1.1;
        face(r, r.P(0, -0.45, top), r.P(0, 0.45, top), r.P(run, 0.45, foot), r.P(run, -0.45, foot), TREAD, UP);
        bx(r, -w.stLand, 0, -0.45, 0.45, top - 0.3, top, t.body, false, 0);
    }
}
}       // namespace

void switch_tower_emit(MeshBuilder& own, MeshBuilder& near, MeshBuilder& far, const RouteData* rd, const SwitchTower& w, V3 anchor, bool snow) {
    Ctx t;
    t.w = &w; t.snow = snow; t.lit = w.lit != 0;
    t.e = normalize(V3{w.ex, 0, w.ez}); t.s = V3{-t.e.z, 0, t.e.x};
    t.XW = -w.we / 2; t.XE = w.we / 2; t.ZN = -w.ws / 2; t.ZS = w.ws / 2;
    t.LW = t.XW + w.lowIn[SWT_W]; t.LE = t.XE - w.lowIn[SWT_E]; t.LN = t.ZN + w.lowIn[SWT_N]; t.LS = t.ZS - w.lowIn[SWT_S];
    t.over = w.lowIn[0] > 0.01 || w.lowIn[1] > 0.01 || w.lowIn[2] > 0.01 || w.lowIn[3] > 0.01;
    double base = w.rail + (w.floor == SWT_ON_THE_GROUND ? 0.0 : (double)w.floor); t.gnd = -m_max(0.3, (double)w.rise); t.hang = false;
    if (w.stand == SWT_ON_GROUND && rd) {                                                      // on the ground: its floor as given against the rails, but never sunk into the highest ground under its corners
        double hi = world_ground(*rd, w.x, w.z), lo = hi;
        for (int k = 0; k < 4; k++) { const V3 c = t.e * (k & 1 ? t.LE : t.LW) + t.s * (k & 2 ? t.LS : t.LN); const double g = world_ground(*rd, w.x + c.x, w.z + c.z); hi = m_max(hi, g); lo = m_min(lo, g); }
        base = w.floor == SWT_ON_THE_GROUND ? hi + 0.3 : m_max(base, hi + 0.15);
        t.gnd = lo - base;
        if (w.stair) { const V3 c = t.e * (w.stA + w.stFa * 1.6) + t.s * (w.stB + w.stFb * 1.6); t.gnd = world_ground(*rd, w.x + c.x, w.z + c.z) - base; }
        if (hi - base < -(w.rise + 2.0)) { t.hang = true; t.gnd = -(double)w.rise; }
    }
    t.o = V3{w.x, base, w.z} - anchor;
    t.Y1 = w.y1; t.YB = w.yb; t.YH = w.yh; t.YE = w.ye; t.YC = w.ye - 0.08;
    t.frame = w.clad == SWT_CLAD_WOOD || w.clad == SWT_CLAD_METAL; t.band = w.y1 > 0.5;
    t.body = w.body; t.body2 = w.body2; t.trim = w.trim; t.sash = w.sash; t.roof = w.roofc;
    t.soffit = scale(w.trim, 0.95); t.seam = Col{(u8)m_min(255.0, w.roofc.r + 20.0), (u8)m_min(255.0, w.roofc.g + 20.0), (u8)m_min(255.0, w.roofc.b + 20.0), 255};
    t.m = &far; t.g = nullptr; far_form(t, rd, anchor);
    t.m = &near; t.g = &own;
    const int v0 = near.v.n;
    standing(t, rd, anchor); lower_storey(t); upper_storey(t); awnings(t); roof(t); chimney(t); stair(t); name_board(t);
    for (int k = 0; k < w.nout; k++) outside_lamp(t, w.outA[k], w.outB[k], w.outY[k], k ? 0.15 : 0.20, k ? 0.13 : 0.11, w.armA[k], w.armB[k]);
    if (t.lit) for (int k = 0; k < w.nout; k++) lamplight(near, v0, t.P(w.outA[k], w.outB[k], w.outY[k] - 0.04), 1.2, 0.9);
    room(t);
}

// The section that draws a tower: given for the main line and the Evanston line; on another line the main line's as far as it is that, and beyond where it leaves it the one the tower stands beside.
static int tower_section(const RouteData& rd, int i) {
    if (LINE <= LINE_EVANSTON) return SWITCH_TOWERS[i].sec[LINE];
    static short sec[64]; static int gen = -1;
    if (gen != LINE_GEN) {
        gen = LINE_GEN;
        for (int k = 0; k < NSWITCH_TOWERS && k < 64; k++) {
            const SwitchTower& w = SWITCH_TOWERS[k]; double s, lat; route_locate(rd, w.x, w.z, s, lat);
            sec[k] = w.sec[0] >= 0 && line_on_main((w.sec[0] + 0.5) * SECTION_LEN) ? w.sec[0] : !line_on_main(s) && m_abs(lat) < 300 ? (short)(s / SECTION_LEN) : (short)-1000;
        }
    }
    return i < 64 ? sec[i] : -1000;
}
void switch_towers_build(MeshBuilder& own, MeshBuilder& near, MeshBuilder& far, const RouteData& rd, int section, V3 anchor, bool snow) {
    for (int i = 0; i < NSWITCH_TOWERS; i++) {
        const SwitchTower& w = SWITCH_TOWERS[i];
        if (tower_section(rd, i) != section) continue;
        switch_tower_emit(own, near, far, &rd, w, anchor, snow);
    }
}
