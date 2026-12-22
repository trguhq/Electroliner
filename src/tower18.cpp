// Tower 18, the interlocking tower inside the junction of the Loop 'L' at Lake and Wells Streets, as it stood about 1950
// (built 1900, lengthened northwards later, taken down in 1969 where the eastbound Lake Street track was carried through).
//
// From photographs, the nearest dated clear one Robert Selle's of 22 June 1953 from the Randolph and Wells platform
// (Wien-Criss Archive, thetrolleydodger.com), with the CTA's views of the 1920s or 1930s and of the early 1950s, an undated
// view of the tower in its dark paint with a ladder against it (the ladder's rungs give the scale), a colour slide of the
// 1950s with an Electroliner passing, a close view of about 1960, a square-on view of the west side of 1969, and Peter
// Christy's photographs from inside in 1962 with his notes (chicago-l.org, Tower 18, whose text gives the machines).
//
// What they show, and what is drawn:
//  - a frame building of two storeys, 3.2 m by 5.9 m, long north to south; the operating room above, relays and air below.
//    ESTIMATED: the width from the ladder (rungs a foot apart), the length from the 1969 view, 3.05 m to the upper floor,
//    5.55 m to the eaves.
//  - a hipped roof of standing-seam metal with a flatter skirt at its foot, deep eaves and a moulded gutter; an iron
//    stovepipe by the south end of the ridge, a small vent and a thin tall pipe toward the north end (1950, the early
//    1950s); a deep band between the storeys with a moulding below and a sill course above.
//  - on the south a wide window of two sashes with a pipe rail across it; on the west a window and a canted bay on
//    brackets, its windows set high, under a striped canvas awning with a scalloped edge that runs from over the window
//    to beyond the bay; a wide window on the north (ASSUMED: no view of that side before 1962, when it had one); on the
//    east the door at the head of the stair, and two windows (ESTIMATED).
//  - below, the south wall's two windows boarded over with a panel of horizontal boards (buff in the colour slide), a low
//    lean-to shed and ash cans at its foot; two sash windows on the west.
//  - the stair at the south-east corner: a landing at the door, a steep flight down to the east, a lower landing, a few
//    steps down to the south; pipe rails; boarded in underneath. (About 1960 it was rebuilt to run north along the east wall
//    and the door moved: not what stood in 1950.)
//  - a gooseneck lamp under the eaves at each south corner, a wide dish at the south-west one; a downspout at the
//    south-east corner; a round gong on the band.
//  - in 1950 all of it one very dark colour (near black in the colour slide), the roof grey. The cream and green of about
//    1960, and the green with cream sashes of 1964, came later. ASSUMED: the dark colour's hue, the awning's.
//  - inside: two Union Switch & Signal Model 14 electro-pneumatic machines, of 11 levers for the junction and of 7 for
//    the two crossovers worked from here (the text, from K. Bisset), black desk-high cases with small levers in a row (red
//    a signal, red and yellow a signal and trip, black a switch) over a sloped panel of indication lights (1962); a desk
//    with the train sheet, a gooseneck lamp and a telephone (1962); an iron stove in a corner (the text). ESTIMATED: the
//    smaller machine under the south window ("the seat behind the console" looked south), the larger under the north one,
//    the desk by the east wall. ASSUMED: the second machine already there in June 1950, the track diagram on the larger
//    machine, the stools and chair, the room's colours, two shaded lamps from the ceiling. No figure is drawn (the model has
//    none anywhere). The panel for the two river bridges, hung from the ceiling in 1956, is left out.
//  - it stands on planking between the tracks. ASSUMED: the planking's extent, the steel under it, the railing along its
//    open edges (in life the whole junction was planked between the rails).
//
// Where it stands and how it is turned are tools/tower18.py's (TOWER18, src/gen/junctions.cpp). The building's middle is
// set 0.25 m east and 0.5 m south of that point: it is 1.3 m longer than the stand-in it replaces and has a bay toward the
// Wells Street track, and so stands with its north wall 2.2 m from the westbound Lake Street track's centre line and its
// bay 2.0 m from the Wells Street southbound track's (a train's side is 1.4 m from its track's centre line there, both
// tracks straight). In life it stood closer: a train's roof passed the bay at arm's length (1953).
//
// The look is the project's: flat faces and vertex colour. The upper storey's windows are holes through its walls with
// clear glass in them (drawn see-through, as the depots' and the shops' is), and the room behind is drawn. Every face of
// the room is a surface its lamps light (a normal of length 2 and the lamps' threshold in its alpha, gfx.h), so that after
// dark the room shows through the glass in its own lamplight; the two lamps outside light what stands under them the
// same way, vertex by vertex. The tower was worked round the clock. Nothing floodlights it.
#include "tower18.h"
#include "scene.h"

namespace {
const V3 UP = {0, 1, 0};
const u8 LIT = 5;                                            // the tower's lamps: on from dusk (an opaque vertex's alpha is its lamp's threshold)
const double RAIL_TOP = 0.17;                                // the rails stand this high over the ties' tops (src/world.cpp, RAIL_H)

// colours (red, green, blue of 255; the last 255: no lamp)
const Col BODY = {58, 64, 54, 255}, TRIM = {69, 76, 64, 255}, SASH = {31, 34, 29, 255}, SOFFIT = {66, 72, 62, 255};      // (TRIM: the same paint; a shade lighter here, so that boards and mouldings read where no sun falls)
const Col PANEL = {178, 153, 112, 255}, ROOF = {92, 99, 102, 255}, SEAM = {112, 119, 122, 255}, PLANK = {92, 77, 61, 255};
const Col STEEL = {69, 54, 43, 255}, SHED = {70, 75, 66, 255}, CAN = {158, 163, 166, 255}, AWNING = {107, 115, 92, 255};
const Col IRON = {30, 30, 31, 255}, WHITE = {226, 224, 214, 255}, PANE = {26, 33, 38, 255}, TREAD = {84, 71, 56, 255};
const Col INWALL = {69, 79, 66, 255}, INCEIL = {133, 128, 107, 255}, INFLOOR = {61, 51, 41, 255}, MACHINE = {22, 22, 24, 255};
const Col WOOD = {92, 66, 43, 255}, PAPER = {214, 208, 190, 255}, BULB = {255, 236, 190, LIT}, SHADE = {150, 146, 132, 255};      // (SHADE: a reflector's white enamel, in its bulb's light)
const Col CLEAR = {87, 107, 117, 77};                        // window glass, lightly tinted (drawn see-through; the depots')

// the plan, in metres east (a) and south (b) of the tower's point, and the levels above the planks
const double A0 = 0.25, B0 = 0.50;                           // the building's middle, east and south of the tower's point (see above)
const double XW = A0 - 1.60, XE = A0 + 1.60, ZN = B0 - 2.95, ZS = B0 + 2.95;
const double Y1 = 3.05, YB = 3.83, YH = 5.30, YE = 5.55, YC = 5.47, WT = 0.12;      // upper floor; sill (the band's top); window head; eaves; ceiling; a wall's thickness
const double BAY0 = ZS - 4.85, BAY1 = ZS - 2.00, BAYX = XW - 0.50, CANT = 0.50;      // the bay along the west wall, its front, its canted ends
const double YBS = Y1 + 1.30, YBH = Y1 + 2.23;               // the bay's windows: sill and head
const double EAVE = 0.65;
// the stair's corridor (b), the landings and flights (a)
const double SB0 = ZS - 0.92, SB1 = ZS - 0.02, SA1 = XE + 0.95, SA2 = SA1 + 1.90, SA3 = SA2 + 0.95, YL = 0.95;

struct T18 {
    MeshBuilder* m;                                          // opaque faces
    MeshBuilder* g;                                          // the glass (null: none)
    V3 o, e, s;                                              // the tower's point at the planks' top; east along Lake Street; south
    bool snow;
    V3 P(double a, double b, double y) const { return o + e * a + s * b + UP * y; }
    V3 H(double a, double b) const { return e * a + s * b; }
};
Col snowed(const T18& t, Col c, double k) {
    if (!t.snow) return c;
    return {(u8)(c.r + (222 - c.r) * k), (u8)(c.g + (227 - c.g) * k), (u8)(c.b + (238 - c.b) * k), c.a};
}
// A flat face turned to look along `want`. lit: a surface the tower's lamps light from dusk; else it has daylight only.
void face(const T18& t, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, bool lit = false) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 x = a; a = d; d = x; x = b; b = c; c = x; n = n * -1.0; }
    n = normalize(n) * (lit ? 2.0 : 1.0); if (lit) col.a = LIT;
    u32 i = t.m->vert(a, n, col); t.m->vert(b, n, col); t.m->vert(c, n, col); t.m->vert(d, n, col);
    t.m->tri(i, i + 1, i + 2); t.m->tri(i, i + 2, i + 3);
}
void tri(const T18& t, V3 a, V3 b, V3 c, Col col, V3 want, bool lit = false) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 x = b; b = c; c = x; n = n * -1.0; }
    n = normalize(n) * (lit ? 2.0 : 1.0); if (lit) col.a = LIT;
    t.m->tri(t.m->vert(a, n, col), t.m->vert(b, n, col), t.m->vert(c, n, col));
}
void glass(const T18& t, V3 a, V3 b, V3 c, V3 d, V3 want) {
    if (!t.g) return;
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 x = a; a = d; d = x; x = b; b = c; c = x; n = n * -1.0; }
    n = normalize(n);
    u32 i = t.g->vert(a, n, CLEAR); t.g->vert(b, n, CLEAR); t.g->vert(c, n, CLEAR); t.g->vert(d, n, CLEAR);
    t.g->tri(i, i + 1, i + 2, true); t.g->tri(i, i + 2, i + 3, true);
}
enum { NO_TOP = 1, NO_BOT = 2, NO_E = 4, NO_W = 8, NO_S = 16, NO_N = 32 };
// a box square to the frame
void bx(const T18& t, double a0, double a1, double b0, double b1, double y0, double y1, Col c, bool lit = false, int skip = NO_BOT) {
    if (!(skip & NO_S)) face(t, t.P(a0, b1, y0), t.P(a1, b1, y0), t.P(a1, b1, y1), t.P(a0, b1, y1), c, t.s, lit);
    if (!(skip & NO_N)) face(t, t.P(a0, b0, y0), t.P(a1, b0, y0), t.P(a1, b0, y1), t.P(a0, b0, y1), scale(c, 0.95), t.s * -1.0, lit);
    if (!(skip & NO_E)) face(t, t.P(a1, b0, y0), t.P(a1, b1, y0), t.P(a1, b1, y1), t.P(a1, b0, y1), scale(c, 0.92), t.e, lit);
    if (!(skip & NO_W)) face(t, t.P(a0, b0, y0), t.P(a0, b1, y0), t.P(a0, b1, y1), t.P(a0, b0, y1), scale(c, 0.92), t.e * -1.0, lit);
    if (!(skip & NO_TOP)) face(t, t.P(a0, b0, y1), t.P(a1, b0, y1), t.P(a1, b1, y1), t.P(a0, b1, y1), c, UP, lit);
    if (!(skip & NO_BOT)) face(t, t.P(a0, b0, y0), t.P(a1, b0, y0), t.P(a1, b1, y0), t.P(a0, b1, y0), scale(c, 0.7), UP * -1.0, lit);
}
// a square bar from a to b, r its half width
void bar(const T18& t, V3 a, V3 b, double r, Col c, bool lit = false) {
    const V3 d = normalize(b - a);
    const V3 x = normalize(cross(d, m_abs(d.y) > 0.9 ? t.e : UP)), y = cross(x, d);
    const V3 q[4] = {(x + y) * r, (y - x) * r, (x + y) * -r, (x - y) * r};
    for (int k = 0; k < 4; k++) face(t, a + q[k], a + q[(k + 1) % 4], b + q[(k + 1) % 4], b + q[k], scale(c, 0.88 + 0.12 * (k % 2)), q[k] + q[(k + 1) % 4], lit);
}
// an eight-sided shaft about the upright through (a, b): radius r0 at y0 to r1 at y1; a flat top if `cap`
void tube(const T18& t, double a, double b, double r0, double r1, double y0, double y1, Col c, bool lit = false, bool cap = true) {
    static const double C8[9] = {1, 0.7071, 0, -0.7071, -1, -0.7071, 0, 0.7071, 1}, S8[9] = {0, 0.7071, 1, 0.7071, 0, -0.7071, -1, -0.7071, 0};
    for (int k = 0; k < 8; k++) {
        const V3 d0 = t.H(C8[k], S8[k]), d1 = t.H(C8[k + 1], S8[k + 1]), c0 = t.P(a, b, y0), c1 = t.P(a, b, y1);
        face(t, c0 + d0 * r0, c0 + d1 * r0, c1 + d1 * r1, c1 + d0 * r1, scale(c, 0.86 + 0.14 * (k % 2)), d0 + d1 + UP * ((r0 - r1) / m_max(y1 - y0, 0.01)), lit);
        if (cap && r1 > 0.004) tri(t, c1, c1 + d0 * r1, c1 + d1 * r1, c, UP, lit);
    }
}

// ---- walls with their windows cut through ----
struct Hole { double u0, u1, y0, y1; int nx, ny; double solid; };      // along the wall and up it; nx sashes side by side, each of ny lights; a door's panelled part reaches up to `solid` (0: glass from the bottom)
// a wall's face over [0, len] by [ya, yb] in the plane at o (at the planks' level), along h, looking along n, the holes left out
void holed(const T18& t, V3 o, V3 h, V3 n, double len, double ya, double yb, const Hole* hs, int nh, Col col, bool lit) {
    double us[24]; int nu = 0;
    us[nu++] = 0; us[nu++] = len;
    for (int i = 0; i < nh && nu < 22; i++) { us[nu++] = m_clamp(hs[i].u0, 0.0, len); us[nu++] = m_clamp(hs[i].u1, 0.0, len); }
    for (int i = 1; i < nu; i++) { double x = us[i]; int j = i - 1; while (j >= 0 && us[j] > x) { us[j + 1] = us[j]; j--; } us[j + 1] = x; }
    auto Q = [&](double u, double y) { return o + h * u + UP * y; };
    for (int i = 0; i + 1 < nu; i++) {
        const double u0 = us[i], u1 = us[i + 1]; if (u1 - u0 < 1e-4) continue;
        const Hole* in = nullptr;
        for (int k = 0; k < nh; k++) if (hs[k].u0 <= u0 + 1e-6 && hs[k].u1 >= u1 - 1e-6 && hs[k].y1 > ya && hs[k].y0 < yb) in = &hs[k];
        if (!in) { face(t, Q(u0, ya), Q(u1, ya), Q(u1, yb), Q(u0, yb), col, n, lit); continue; }
        const double lo = m_min(in->y0, yb), hi = m_max(in->y1, ya);
        if (lo > ya + 1e-4) face(t, Q(u0, ya), Q(u1, ya), Q(u1, lo), Q(u0, lo), col, n, lit);
        if (hi < yb - 1e-4) face(t, Q(u0, hi), Q(u1, hi), Q(u1, yb), Q(u0, yb), col, n, lit);
    }
}
// What stands in a hole: the four faces lining it, the casing round it on the wall's face, the sashes with their stiles,
// rails and meeting rails, the mullions between them, and the glass; a door's panelled lower part.
void glazed(const T18& t, V3 o, V3 h, V3 n, const Hole& e, bool sill) {
    auto Q = [&](double u, double y, double out) { return o + h * u + UP * y + n * out; };
    const double a = e.u0, b = e.u1, y0 = e.y0, y1 = e.y1;
    face(t, Q(a, y0, 0), Q(b, y0, 0), Q(b, y0, -WT), Q(a, y0, -WT), TRIM, UP);                 // the reveals
    face(t, Q(a, y1, 0), Q(b, y1, 0), Q(b, y1, -WT), Q(a, y1, -WT), TRIM, UP * -1.0);
    face(t, Q(a, y0, 0), Q(a, y1, 0), Q(a, y1, -WT), Q(a, y0, -WT), TRIM, h);
    face(t, Q(b, y0, 0), Q(b, y1, 0), Q(b, y1, -WT), Q(b, y0, -WT), TRIM, h * -1.0);
    const double cw = 0.075, co = 0.022;                                                     // the casing: boards round the hole, proud of the wall
    face(t, Q(a - cw, y1, co), Q(b + cw, y1, co), Q(b + cw, y1 + cw, co), Q(a - cw, y1 + cw, co), TRIM, n);
    face(t, Q(a - cw, y0, co), Q(a, y0, co), Q(a, y1, co), Q(a - cw, y1, co), TRIM, n);
    face(t, Q(b, y0, co), Q(b + cw, y0, co), Q(b + cw, y1, co), Q(b, y1, co), TRIM, n);
    face(t, Q(a - cw, y1 + cw, 0), Q(b + cw, y1 + cw, 0), Q(b + cw, y1 + cw, co), Q(a - cw, y1 + cw, co), TRIM, UP);
    if (sill) {                                                                              // its own sill board (a window that does not stand on the sill course)
        face(t, Q(a - cw, y0 - 0.05, 0.05), Q(b + cw, y0 - 0.05, 0.05), Q(b + cw, y0, 0.05), Q(a - cw, y0, 0.05), TRIM, n);
        face(t, Q(a - cw, y0, 0), Q(b + cw, y0, 0), Q(b + cw, y0, 0.05), Q(a - cw, y0, 0.05), TRIM, UP);
        face(t, Q(a - cw, y0 - 0.05, 0), Q(b + cw, y0 - 0.05, 0), Q(b + cw, y0 - 0.05, 0.05), Q(a - cw, y0 - 0.05, 0.05), TRIM, UP * -1.0);
    }
    const double zg = -WT * 0.5, zf = zg + 0.014, mw = 0.07, sw = 0.045;                      // the glass in the wall's middle; the sashes' faces just outside it
    const int nx = e.nx > 1 ? e.nx : 1, ny = e.ny > 1 ? e.ny : 1;
    const double pw = (b - a - mw * (nx - 1)) / nx, g0 = e.solid > y0 ? e.solid : y0;
    if (e.solid > y0) {                                                                      // a door's lower part: stiles, rails and two sunk panels; lamplit inside
        face(t, Q(a, y0, zf), Q(b, y0, zf), Q(b, g0, zf), Q(a, g0, zf), SASH, n);
        for (int k = 0; k < 2; k++) { const double p0 = a + 0.10 + k * (b - a - 0.14) / 2, p1 = p0 + (b - a - 0.14) / 2 - 0.06; face(t, Q(p0, y0 + 0.16, zf + 0.006), Q(p1, y0 + 0.16, zf + 0.006), Q(p1, g0 - 0.10, zf + 0.006), Q(p0, g0 - 0.10, zf + 0.006), scale(SASH, 1.35), n); }
        face(t, Q(a, y0, zg - 0.02), Q(b, y0, zg - 0.02), Q(b, g0, zg - 0.02), Q(a, g0, zg - 0.02), scale(INWALL, 0.8), n * -1.0, true);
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
// One wall of the upper storey from the upper floor to the eaves: its outer face, its inner face (the room's, lamplit) to
// the ceiling, and what stands in its holes.
void wall(const T18& t, V3 o, V3 h, V3 n, double len, const Hole* hs, int nh, bool sills = false) {
    holed(t, o, h, n, len, Y1, YE, hs, nh, BODY, false);
    holed(t, o - n * WT, h, n * -1.0, len, Y1, YC, hs, nh, INWALL, true);
    for (int i = 0; i < nh; i++) glazed(t, o, h, n, hs[i], sills);
}
// a moulding round a closed outline (its corners in plan, n of them, going round with the wall on the right), `off` proud
// of the wall, from y0 to y1, mitred at the corners
void moulding(const T18& t, const double (*pl)[2], int n, double off, double y0, double y1, Col c) {
    V3 in[16], ou[16], nr[16];
    for (int k = 0; k < n; k++) { in[k] = t.P(pl[k][0], pl[k][1], 0); }
    for (int k = 0; k < n; k++) nr[k] = normalize(cross(UP, in[(k + 1) % n] - in[k]));
    for (int k = 0; k < n; k++) { const V3 a = nr[(k + n - 1) % n], b = nr[k]; ou[k] = in[k] + (a + b) * (off / (1 + dot(a, b))); }
    for (int k = 0; k < n; k++) {
        const V3 p = in[k], q = in[(k + 1) % n], a = ou[k], b = ou[(k + 1) % n];
        face(t, a + UP * y0, b + UP * y0, b + UP * y1, a + UP * y1, scale(c, m_abs(dot(nr[k], t.e)) > 0.5 ? 0.94 : 1.0), nr[k]);
        face(t, p + UP * y1, q + UP * y1, b + UP * y1, a + UP * y1, scale(c, 1.12), UP);
        face(t, p + UP * y0, q + UP * y0, b + UP * y0, a + UP * y0, scale(c, 0.7), UP * -1.0);
    }
}

// ---- the planking the tower stands on, the steel under it, the railing along its open edges ----
const double PA0 = -2.10, PA1 = 6.40, PB0 = -2.75, PB1 = 5.45, PCA = 5.15, PCB = 4.10;       // its corners; the south-east corner cut off from (PA1, PCB) to (PCA, PB1), clear of the Outer-Loop-around curve
void planking(const T18& t) {
    const Col pk = snowed(t, PLANK, 0.4);
    auto grid = [&](double a0, double a1, double b0, double b1) {                              // boards laid east and west, in squares small enough for a lamp's pool to fade across
        const int na = (int)((a1 - a0) / 1.2) + 1, nb = (int)((b1 - b0) / 0.5) + 1;
        for (int j = 0; j < nb; j++) for (int i = 0; i < na; i++) {
            const double x0 = a0 + (a1 - a0) * i / na, x1 = a0 + (a1 - a0) * (i + 1) / na, z0 = b0 + (b1 - b0) * j / nb, z1 = b0 + (b1 - b0) * (j + 1) / nb;
            face(t, t.P(x0, z0, 0), t.P(x1, z0, 0), t.P(x1, z1, 0), t.P(x0, z1, 0), scale(pk, 0.94 + 0.10 * hash2(j * 7 + 3, i / 2 + 11)), UP);
        }
    };
    grid(PA0, PA1, PB0, PCB); grid(PA0, PCA, PCB, PB1);
    tri(t, t.P(PCA, PCB, 0), t.P(PA1, PCB, 0), t.P(PCA, PB1, 0), pk, UP);
    const Col edge = scale(PLANK, 0.7);
    const double d = -0.07;                                                                    // the boards' thickness: their edges, and their underside
    const double ring[6][2] = {{PA0, PB0}, {PA1, PB0}, {PA1, PCB}, {PCA, PB1}, {PA0, PB1}, {PA0, PB0}};
    for (int k = 0; k < 5; k++) {
        const V3 p = t.P(ring[k][0], ring[k][1], 0), q = t.P(ring[k + 1][0], ring[k + 1][1], 0), h = q - p;
        face(t, p, q, q + UP * d, p + UP * d, edge, cross(UP, h));
    }
    face(t, t.P(PA0, PB0, d), t.P(PA1, PB0, d), t.P(PA1, PCB, d), t.P(PA0, PCB, d), scale(PLANK, 0.5), UP * -1.0);
    face(t, t.P(PA0, PCB, d), t.P(PCA, PCB, d), t.P(PCA, PB1, d), t.P(PA0, PB1, d), scale(PLANK, 0.5), UP * -1.0);
    // ASSUMED steel: floor beams across from the Wells Street track's girder to a stringer along the east edge
    const double bb[5] = {-2.2, -0.2, 1.8, 3.8, 5.25};
    for (int k = 0; k < 5; k++) bx(t, PA0 + 0.05, k < 4 ? PA1 - 0.3 : PCA, bb[k] - 0.08, bb[k] + 0.08, d - 0.46, d, STEEL, false, 0);
    bx(t, PA1 - 0.38, PA1 - 0.18, PB0, PCB, d - 0.80, d, STEEL, false, 0);
    // ASSUMED railing along the open edges: east, the cut corner, south; its ends 2.3 m from the tracks' centre lines
    const double rl[4][2] = {{PA1 - 0.06, PB0 + 0.45}, {PA1 - 0.06, PCB}, {PCA, PB1 - 0.06}, {-1.60, PB1 - 0.06}};
    for (int k = 0; k < 3; k++) {
        const V3 p = t.P(rl[k][0], rl[k][1], 0), q = t.P(rl[k + 1][0], rl[k + 1][1], 0);
        const int np = (int)(length(q - p) / 1.7) + 1;
        for (int i = (k ? 1 : 0); i <= np; i++) bar(t, mix(p, q, (double)i / np), mix(p, q, (double)i / np) + UP * 1.05, 0.028, IRON);
        bar(t, p + UP * 1.05, q + UP * 1.05, 0.022, IRON); bar(t, p + UP * 0.55, q + UP * 0.55, 0.018, IRON);
    }
}

// ---- the lower storey ----
void lower_storey(const T18& t) {
    // the west wall has two sash windows in its south half (1969; 1964): dark panes, not lit (the relay room)
    const V3 ow = t.P(XW, ZN, 0), hw = t.s, nw = t.e * -1.0;
    const Hole wh[2] = {{2.27, 3.33, 1.02, 2.62, 1, 2, 0}, {4.27, 5.27, 1.02, 2.62, 1, 2, 0}};
    holed(t, ow, hw, nw, ZS - ZN, 0, Y1, wh, 2, BODY, false);
    for (int k = 0; k < 2; k++) {
        const Hole& e = wh[k];
        auto Q = [&](double u, double y, double out) { return ow + hw * u + UP * y + nw * out; };
        face(t, Q(e.u0, e.y0, -0.06), Q(e.u1, e.y0, -0.06), Q(e.u1, e.y1, -0.06), Q(e.u0, e.y1, -0.06), PANE, nw);
        face(t, Q(e.u0, e.y0, 0), Q(e.u1, e.y0, 0), Q(e.u1, e.y0, -0.06), Q(e.u0, e.y0, -0.06), TRIM, UP);
        face(t, Q(e.u0, e.y1, 0), Q(e.u1, e.y1, 0), Q(e.u1, e.y1, -0.06), Q(e.u0, e.y1, -0.06), TRIM, UP * -1.0);
        face(t, Q(e.u0, e.y0, 0), Q(e.u0, e.y1, 0), Q(e.u0, e.y1, -0.06), Q(e.u0, e.y0, -0.06), TRIM, hw);
        face(t, Q(e.u1, e.y0, 0), Q(e.u1, e.y1, 0), Q(e.u1, e.y1, -0.06), Q(e.u1, e.y0, -0.06), TRIM, hw * -1.0);
        const double f = 0.07, ym = (e.y0 + e.y1) / 2;
        face(t, Q(e.u0 - f, e.y1, 0.02), Q(e.u1 + f, e.y1, 0.02), Q(e.u1 + f, e.y1 + f, 0.02), Q(e.u0 - f, e.y1 + f, 0.02), TRIM, nw);
        face(t, Q(e.u0 - f, e.y0 - f, 0.02), Q(e.u1 + f, e.y0 - f, 0.02), Q(e.u1 + f, e.y0, 0.02), Q(e.u0 - f, e.y0, 0.02), TRIM, nw);
        face(t, Q(e.u0 - f, e.y0, 0.02), Q(e.u0, e.y0, 0.02), Q(e.u0, e.y1, 0.02), Q(e.u0 - f, e.y1, 0.02), TRIM, nw);
        face(t, Q(e.u1, e.y0, 0.02), Q(e.u1 + f, e.y0, 0.02), Q(e.u1 + f, e.y1, 0.02), Q(e.u1, e.y1, 0.02), TRIM, nw);
        face(t, Q(e.u0, ym - 0.025, -0.045), Q(e.u1, ym - 0.025, -0.045), Q(e.u1, ym + 0.025, -0.045), Q(e.u0, ym + 0.025, -0.045), SASH, nw);
    }
    face(t, t.P(XW, ZS, 0), t.P(XE, ZS, 0), t.P(XE, ZS, Y1), t.P(XW, ZS, Y1), BODY, t.s);
    face(t, t.P(XW, ZN, 0), t.P(XE, ZN, 0), t.P(XE, ZN, Y1), t.P(XW, ZN, Y1), BODY, t.s * -1.0);
    face(t, t.P(XE, ZN, 0), t.P(XE, ZS, 0), t.P(XE, ZS, Y1), t.P(XE, ZN, Y1), BODY, t.e);
    // corner boards, both storeys; a base board
    const double cb = 0.13, cp = 0.025;
    for (int k = 0; k < 4; k++) {
        const double a = k & 1 ? XE : XW, b = k & 2 ? ZS : ZN, sa = k & 1 ? 1 : -1, sb = k & 2 ? 1 : -1;
        bx(t, m_min(a + sa * cp, a - sa * cb), m_max(a + sa * cp, a - sa * cb), m_min(b + sb * cp, b - sb * cb), m_max(b + sb * cp, b - sb * cb), 0, YE, TRIM, false, NO_TOP | NO_BOT);
    }
    const double base[4][2] = {{XW, ZN}, {XE, ZN}, {XE, ZS}, {XW, ZS}};
    moulding(t, base, 4, 0.03, 0, 0.24, TRIM);
    // the south wall: its two windows boarded over with horizontal boards in a frame (1953), buff (the colour slide)
    const double p0 = XW + 0.20, p1 = XE - 0.20, q0 = 0.30, q1 = Y1 - 0.20, zp = ZS + 0.02; const int nbd = 13;
    for (int k = 0; k < nbd; k++) {
        const double y0 = q0 + (q1 - q0) * k / nbd, y1 = q0 + (q1 - q0) * (k + 1) / nbd;
        face(t, t.P(p0, zp, y0), t.P(p1, zp, y0), t.P(p1, zp + 0.012, y1), t.P(p0, zp + 0.012, y1), scale(PANEL, 0.90 + 0.12 * hash2(k, 5)), t.s);      // each board's face tilted a little, as weatherboards lie
    }
    const double fw = 0.08, zf = ZS + 0.04;
    face(t, t.P(p0 - fw, zf, q0 - fw), t.P(p1 + fw, zf, q0 - fw), t.P(p1 + fw, zf, q0), t.P(p0 - fw, zf, q0), TRIM, t.s);
    face(t, t.P(p0 - fw, zf, q1), t.P(p1 + fw, zf, q1), t.P(p1 + fw, zf, q1 + fw), t.P(p0 - fw, zf, q1 + fw), TRIM, t.s);
    face(t, t.P(p0 - fw, zf, q0), t.P(p0, zf, q0), t.P(p0, zf, q1), t.P(p0 - fw, zf, q1), TRIM, t.s);
    face(t, t.P(p1, zf, q0), t.P(p1 + fw, zf, q0), t.P(p1 + fw, zf, q1), t.P(p1, zf, q1), TRIM, t.s);
    face(t, t.P(XE - 0.62, zp + 0.03, 0.92), t.P(XE - 0.34, zp + 0.03, 0.92), t.P(XE - 0.34, zp + 0.03, 1.26), t.P(XE - 0.62, zp + 0.03, 1.26), WHITE, t.s);      // a notice (1953)
    // the lean-to shed against the west half (1953, the dark view, the colour slide), its lid sloping; two ash cans
    const double s0 = XW - 0.42, s1 = XW + 1.50, sd = ZS + 0.92;           // (it stood out some 0.8 m beyond the corner; here 0.4 m, to stand 2.1 m from the track's centre line)
    const Col sh = SHED, lid = snowed(t, scale(SHED, 1.15), 0.5);
    face(t, t.P(s0, sd, 0), t.P(s1, sd, 0), t.P(s1, sd, 1.05), t.P(s0, sd, 1.05), sh, t.s);
    face(t, t.P(s0, ZS, 0), t.P(s0, sd, 0), t.P(s0, sd, 1.05), t.P(s0, ZS, 1.27), scale(sh, 0.9), t.e * -1.0);
    face(t, t.P(s1, ZS, 0), t.P(s1, sd, 0), t.P(s1, sd, 1.05), t.P(s1, ZS, 1.27), scale(sh, 0.9), t.e);
    face(t, t.P(s0 - 0.05, ZS, 1.29), t.P(s1 + 0.05, ZS, 1.29), t.P(s1 + 0.05, sd + 0.06, 1.06), t.P(s0 - 0.05, sd + 0.06, 1.06), lid, UP);
    face(t, t.P(s0, ZS + 0.02, 0), t.P(s0, ZS + 0.02, 1.27), t.P(XW, ZS + 0.02, 1.27), t.P(XW, ZS + 0.02, 0), scale(sh, 0.8), t.s * -1.0);      // its back, where it stands out beyond the corner
    for (int k = 1; k < 4; k++) { const double a = s0 + (s1 - s0) * k / 4; face(t, t.P(a - 0.012, sd + 0.008, 0.02), t.P(a + 0.012, sd + 0.008, 0.02), t.P(a + 0.012, sd + 0.008, 1.03), t.P(a - 0.012, sd + 0.008, 1.03), scale(sh, 0.65), t.s); }
    for (int k = 0; k < 2; k++) {
        const double a = XW + 2.02 + 0.62 * k, b = ZS + 0.36;
        tube(t, a, b, 0.21, 0.24, 0, 0.66, CAN, false, false); tube(t, a, b, 0.255, 0.255, 0.66, 0.70, scale(CAN, 0.9), false, false);
        tube(t, a, b, 0.255, 0.03, 0.70, 0.76, snowed(t, scale(CAN, 1.05), 0.5), false, false);
    }
    // an iron pipe up the west wall to the band (1969)
    bar(t, t.P(XW - 0.05, ZN + 0.72, 0), t.P(XW - 0.05, ZN + 0.72, Y1 - 0.06), 0.028, IRON);
}

// ---- the upper storey: the band, the walls with their windows, the bay on its brackets ----
void upper_storey(const T18& t) {
    // its outline, going round by the north, east and south walls and back up the west wall round the bay
    const double out[8][2] = {{XW, ZN}, {XE, ZN}, {XE, ZS}, {XW, ZS}, {XW, BAY1}, {BAYX, BAY1 - CANT}, {BAYX, BAY0 + CANT}, {XW, BAY0}};
    moulding(t, out, 8, 0.055, Y1 - 0.05, Y1 + 0.06, TRIM);                                    // the band: a moulding at its foot,
    moulding(t, out, 8, 0.05, YB - 0.15, YB - 0.085, TRIM);                                    // a bed mould
    moulding(t, out, 8, 0.115, YB - 0.085, YB, TRIM);                                          // and the sill course at its top
    moulding(t, out, 8, 0.02, YE - 0.13, YE, TRIM);                                            // a board under the eaves
    const Hole south[1] = {{0.25, 2.15, YB, YH, 2, 2, 0}};
    wall(t, t.P(XW, ZS, 0), t.e, t.s, XE - XW, south, 1);
    const Hole east[3] = {{0.12, 0.87, Y1, Y1 + 2.03, 1, 1, Y1 + 1.0}, {2.25, 3.25, YB, YH, 1, 2, 0}, {4.00, 5.00, YB, YH, 1, 2, 0}};
    wall(t, t.P(XE, ZS, 0), t.s * -1.0, t.e, ZS - ZN, east, 3);
    const Hole north[1] = {{0.40, 2.80, YB, YH, 3, 2, 0}};
    wall(t, t.P(XE, ZN, 0), t.e * -1.0, t.s * -1.0, XE - XW, north, 1);
    const Hole westn[1] = {{0.20, 0.85, YB + 0.16, YH, 1, 2, 0}};
    wall(t, t.P(XW, ZN, 0), t.s, t.e * -1.0, BAY0 - ZN, westn, 1, true);
    wall(t, t.P(XW, BAY1, 0), t.s, t.e * -1.0, ZS - BAY1, nullptr, 0);
    const double cl = CANT * 1.41421;
    const Hole cant[1] = {{0.13, cl - 0.13, YBS, YBH, 1, 1, 0}}, front[1] = {{0.09, BAY1 - BAY0 - 2 * CANT - 0.09, YBS, YBH, 2, 1, 0}};
    wall(t, t.P(XW, BAY0, 0), normalize(t.H(-1, 1)), normalize(t.H(-1, -1)), cl, cant, 1, true);
    wall(t, t.P(BAYX, BAY0 + CANT, 0), t.s, t.e * -1.0, BAY1 - BAY0 - 2 * CANT, front, 1, true);
    wall(t, t.P(BAYX, BAY1 - CANT, 0), normalize(t.H(1, 1)), normalize(t.H(-1, 1)), cl, cant, 1, true);
    // the bay's underside, and the brackets that carry it
    const V3 u0 = t.P(XW, BAY0, Y1 - 0.05), u1 = t.P(BAYX, BAY0 + CANT, Y1 - 0.05), u2 = t.P(BAYX, BAY1 - CANT, Y1 - 0.05), u3 = t.P(XW, BAY1, Y1 - 0.05);
    face(t, u0, u1, u2, u3, scale(BODY, 0.8), UP * -1.0);
    for (int k = 0; k < 3; k++) {
        const double b = BAY0 + CANT + 0.1 + (BAY1 - BAY0 - 2 * CANT - 0.2) * k / 2;
        bar(t, t.P(XW - 0.02, b, Y1 - 0.62), t.P(BAYX + 0.06, b, Y1 - 0.08), 0.045, TRIM); bar(t, t.P(XW - 0.02, b, Y1 - 0.10), t.P(BAYX + 0.06, b, Y1 - 0.10), 0.04, TRIM);
    }
    // the gong on the band's south face: a white plate, a dark dome (1953)
    const double ga = XW + 2.02, gy = (Y1 + YB) / 2 - 0.02, gz = ZS + 0.012;
    face(t, t.P(ga - 0.15, gz, gy - 0.15), t.P(ga + 0.15, gz, gy - 0.15), t.P(ga + 0.15, gz, gy + 0.15), t.P(ga - 0.15, gz, gy + 0.15), WHITE, t.s);
    for (int k = 0; k < 8; k++) { const double a0 = k * PI / 4, a1 = (k + 1) * PI / 4; tri(t, t.P(ga, gz + 0.05, gy), t.P(ga + 0.10 * m_cos(a0), gz + 0.012, gy + 0.10 * m_sin(a0)), t.P(ga + 0.10 * m_cos(a1), gz + 0.012, gy + 0.10 * m_sin(a1)), scale(IRON, 1.5), t.s); }
    // the pipe rail across the south window, on two braced brackets (1953)
    const double ry = YB + 0.66, rz = ZS + 0.26, r0 = XW + 0.14, r1 = XE - 0.30;
    bar(t, t.P(r0, rz, ry), t.P(r1, rz, ry), 0.02, IRON);
    bar(t, t.P(r0, ZS, ry), t.P(r0, rz, ry), 0.018, IRON); bar(t, t.P(r1, ZS, ry), t.P(r1, rz, ry), 0.018, IRON);
    bar(t, t.P(r0, ZS, ry - 0.40), t.P(r0, rz, ry), 0.016, IRON); bar(t, t.P(r1 + 0.02, ZS, ry - 0.48), t.P(r1, rz, ry), 0.016, IRON);
    // the downspout at the south-east corner
    bar(t, t.P(XE + 0.30, ZS + 0.42, YE + 0.02), t.P(XE - 0.03, ZS + 0.09, YE - 0.38), 0.04, IRON); bar(t, t.P(XE - 0.03, ZS + 0.09, YE - 0.38), t.P(XE - 0.03, ZS + 0.09, 0.02), 0.04, IRON);
}

// ---- the canvas awning along the west side (1934, 1953, about 1960, 1964; a hard canopy of the same extent by 1969): hung
// under the eaves along the line of the bay's front, from over the north window to 0.75 m beyond the bay's south end, its
// ends closed, a scalloped edge hanging from it; the canvas striped (1953), on an iron frame ----
const double AWN0 = ZN + 0.13, AWN1 = ZS - 1.23, AWNX = BAYX - 0.75, AWNT = YE - 0.10, AWNB = YE - 0.95;      // its ends; its outer edge; top and bottom
void awning(const T18& t) {
    const Col cv = snowed(t, AWNING, 0.45), vc = scale(AWNING, 0.85);
    const double e = 0.25;                                                                     // the ends lean in this far at the top
    const int ns = (int)((AWN1 - AWN0) / 0.14);
    for (int i = 0; i < ns; i++) {                                                             // the slope, stripe by stripe
        const double u0 = (double)i / ns, u1 = (double)(i + 1) / ns;
        const double t0 = AWN0 + e + (AWN1 - AWN0 - 2 * e) * u0, t1 = AWN0 + e + (AWN1 - AWN0 - 2 * e) * u1, b0 = AWN0 + (AWN1 - AWN0) * u0, b1 = AWN0 + (AWN1 - AWN0) * u1;
        face(t, t.P(BAYX - 0.02, t0, AWNT), t.P(BAYX - 0.02, t1, AWNT), t.P(AWNX, b1, AWNB), t.P(AWNX, b0, AWNB), scale(cv, i & 1 ? 0.84 : 1.04), UP);
    }
    for (int side = 0; side < 2; side++) {                                                     // the ends
        const double bt = side ? AWN1 - e : AWN0 + e, bb = side ? AWN1 : AWN0;
        face(t, t.P(BAYX - 0.02, bt, AWNT), t.P(XW, bt, AWNT), t.P(XW, bb, AWNB), t.P(AWNX, bb, AWNB), scale(cv, 0.9), t.s * (side ? 1.0 : -1.0));
    }
    const V3 rim[4] = {t.P(XW, AWN0, AWNB), t.P(AWNX, AWN0, AWNB), t.P(AWNX, AWN1, AWNB), t.P(XW, AWN1, AWNB)};
    for (int k = 0; k < 3; k++) {                                                              // the edge hanging from the rim, scalloped
        const V3 d = rim[k], c = rim[k + 1]; const int n2 = (int)(length(c - d) / 0.17) + 1; const V3 h = (c - d) * (1.0 / n2), n = normalize(cross(c - d, UP));
        face(t, d, c, c - UP * 0.07, d - UP * 0.07, vc, n);
        for (int i = 0; i < n2; i++) {
            const V3 a0 = d + h * i - UP * 0.07, a1 = d + h * (i + 1) - UP * 0.07, m0 = d + h * (i + 0.14) - UP * 0.125, m1 = d + h * (i + 0.86) - UP * 0.125, lo = d + h * (i + 0.5) - UP * 0.15;
            tri(t, a0, a1, m1, vc, n); tri(t, a0, m1, m0, vc, n); tri(t, m0, m1, lo, vc, n);
        }
        bar(t, d, c, 0.012, IRON);
    }
    for (int k = 0; k < 4; k++) {                                                              // the frame's arms, from the bay's front and the wall
        const double b = AWN0 + (AWN1 - AWN0) * k / 3, a = b > BAY0 + CANT - 0.1 && b < BAY1 - CANT + 0.1 ? BAYX : XW;
        bar(t, t.P(a, b, YBS + 0.25), t.P(AWNX, b, AWNB), 0.013, IRON);
    }
}

// ---- the roof ----
void roof(const T18& t) {
    const double ea0 = XW - EAVE, ea1 = XE + EAVE, eb0 = ZN - EAVE, eb1 = ZS + EAVE;         // the eaves
    const double g = 0.05, yg = YE + 0.25;                                                    // the moulded gutter: its lip stands out this much more; its top
    const double k0 = 0.47, yk = yg + 0.22, curb = 0.07;                                      // the skirt: this wide, rising to the break, where the upper roof begins a step higher (1953, 1969)
    const double pitch = 0.49;                                                                // the upper slopes (ESTIMATED: the ridge some 0.85 m above the break)
    const double ba0 = ea0 - g + k0, ba1 = ea1 + g - k0, bb0 = eb0 - g + k0, bb1 = eb1 + g - k0, hw = (ba1 - ba0) / 2, yu = yk + curb, yr = yu + hw * pitch;
    const double rb0 = bb0 + hw, rb1 = bb1 - hw;                                              // the ridge's ends
    const Col rf = snowed(t, ROOF, 0.75), sm = snowed(t, SEAM, 0.75);
    face(t, t.P(ea0, eb0, YE), t.P(ea1, eb0, YE), t.P(ea1, eb1, YE), t.P(ea0, eb1, YE), SOFFIT, UP * -1.0);      // the eaves' boarded underside
    bx(t, ea0, ea1, eb0, eb1, YE, YE + 0.07, TRIM, false, NO_TOP | NO_BOT);                    // the moulded gutter: three steps
    bx(t, ea0 - 0.025, ea1 + 0.025, eb0 - 0.025, eb1 + 0.025, YE + 0.07, YE + 0.16, scale(TRIM, 0.92), false, NO_TOP);
    bx(t, ea0 - g, ea1 + g, eb0 - g, eb1 + g, YE + 0.16, yg, TRIM, false, NO_TOP);
    const V3 E0 = t.P(ea0 - g, eb0 - g, yg), E1 = t.P(ea1 + g, eb0 - g, yg), E2 = t.P(ea1 + g, eb1 + g, yg), E3 = t.P(ea0 - g, eb1 + g, yg);
    const V3 K0 = t.P(ba0, bb0, yk), K1 = t.P(ba1, bb0, yk), K2 = t.P(ba1, bb1, yk), K3 = t.P(ba0, bb1, yk), cu = UP * curb;
    const V3 R0 = t.P((ba0 + ba1) / 2, rb0, yr), R1 = t.P((ba0 + ba1) / 2, rb1, yr);
    face(t, E0, E1, K1, K0, rf, UP); face(t, E1, E2, K2, K1, rf, UP); face(t, E2, E3, K3, K2, rf, UP); face(t, E3, E0, K0, K3, rf, UP);
    face(t, K0, K1, K1 + cu, K0 + cu, scale(rf, 0.8), t.s * -1.0); face(t, K1, K2, K2 + cu, K1 + cu, scale(rf, 0.8), t.e); face(t, K2, K3, K3 + cu, K2 + cu, scale(rf, 0.8), t.s); face(t, K3, K0, K0 + cu, K3 + cu, scale(rf, 0.8), t.e * -1.0);
    tri(t, K0 + cu, K1 + cu, R0, rf, UP); tri(t, K2 + cu, K3 + cu, R1, rf, UP); face(t, K1 + cu, K2 + cu, R1, R0, rf, UP); face(t, K3 + cu, K0 + cu, R0, R1, rf, UP);
    // the standing seams, about 0.45 m apart, up each slope from the gutter to the ridge or the hip; the ridge and hips capped
    auto seam = [&](V3 a, V3 b) { const V3 n = normalize(cross(b - a, cross(UP, b - a))) * 0.03, w = normalize(cross(UP, b - a)) * 0.018; face(t, a - w + n, a + w + n, b + w + n, b - w + n, sm, UP); };
    for (int side = 0; side < 2; side++) {
        const double sg = side ? 1 : -1, ae = side ? ea1 + g : ea0 - g, ab = side ? ba1 : ba0;
        const int n = (int)((bb1 - bb0) / 0.45);
        for (int i = 1; i < n; i++) {
            const double b = bb0 + (bb1 - bb0) * i / n, dm = m_min(hw, m_min(b - bb0, bb1 - b));
            seam(t.P(ab, b, yu), t.P(ab - sg * dm, b, yu + dm * pitch)); seam(t.P(ae, b, yg), t.P(ab, b, yk));
        }
        const double be = side ? eb1 + g : eb0 - g, bk = side ? bb1 : bb0;
        const int m = (int)((ba1 - ba0) / 0.45);
        for (int i = 1; i < m; i++) {
            const double a = ba0 + (ba1 - ba0) * i / m, dm = m_min(a - ba0, ba1 - a);
            seam(t.P(a, bk, yu), t.P(a, bk - sg * dm, yu + dm * pitch)); seam(t.P(a, be, yg), t.P(a, bk, yk));
        }
    }
    bar(t, R0, R1, 0.035, sm); bar(t, K0 + cu, R0, 0.03, sm); bar(t, K1 + cu, R0, 0.03, sm); bar(t, K2 + cu, R1, 0.03, sm); bar(t, K3 + cu, R1, 0.03, sm);
    bar(t, E0, K0, 0.03, sm); bar(t, E1, K1, 0.03, sm); bar(t, E2, K2, 0.03, sm); bar(t, E3, K3, 0.03, sm);
    // the stove's pipe, on the west slope by the south end of the ridge (1953, 1969), and a small vent near the north end
    const double pa = XW + 0.62, pb = B0 + 1.30, py = yu + (pa - ba0) * pitch;
    tube(t, pa, pb, 0.15, 0.11, py - 0.10, py + 0.10, IRON, false, false); tube(t, pa, pb, 0.085, 0.085, py, py + 1.10, IRON, false, false);
    tube(t, pa, pb, 0.19, 0.03, py + 1.12, py + 1.24, IRON, false, false); tube(t, pa, pb, 0.19, 0.19, py + 1.10, py + 1.12, IRON, false, false);
    const double va = XW + 1.05, vb = B0 - 1.85, vy = yu + (va - ba0) * pitch;
    tube(t, va, vb, 0.06, 0.06, vy - 0.05, vy + 0.38, IRON, false, false); tube(t, va, vb, 0.12, 0.02, vy + 0.38, vy + 0.46, IRON, false, false);
    // a thin tall pipe on the east slope near the north end (16 August 1950)
    const double ta = XE - 0.55, tb = ZN + 0.95, ty = yu + (ba1 - ta) * pitch;
    bar(t, t.P(ta, tb, ty - 0.05), t.P(ta, tb, ty + 1.25), 0.03, IRON); tube(t, ta, tb, 0.07, 0.07, ty + 1.25, ty + 1.29, IRON, false, true);
}

// ---- the stair at the south-east corner ----
void stair(const T18& t) {
    const Col tr = snowed(t, TREAD, 0.4), st = BODY;
    const int n1 = 11, n2 = 5;                                                                // risers: the flight east, the steps south
    const double rise1 = (Y1 - YL) / n1, go1 = (SA2 - SA1) / (n1 - 1), rise2 = YL / n2, go2 = 0.21;
    bx(t, XE, SA1, SB0, SB1, Y1 - 0.06, Y1, tr, false, 0);                                    // the landing at the door
    for (int k = 0; k < n1 - 1; k++) {                                                        // treads, each with its riser
        const double a0 = SA1 + go1 * k, y = Y1 - rise1 * (k + 1);
        bx(t, a0, a0 + go1 + 0.02, SB0 + 0.03, SB1 - 0.03, y - 0.04, y, tr, false, NO_N | NO_S);
        face(t, t.P(a0, SB0 + 0.03, y), t.P(a0, SB1 - 0.03, y), t.P(a0, SB1 - 0.03, y + rise1 - 0.04), t.P(a0, SB0 + 0.03, y + rise1 - 0.04), scale(st, 0.9), t.e);
    }
    for (int side = 0; side < 2; side++) {                                                     // the strings
        const double b = side ? SB1 : SB0, w = side ? 1 : -1;
        const V3 a0 = t.P(SA1, b, Y1), a1 = t.P(SA2, b, YL);
        face(t, a0 + UP * 0.05, a1 + UP * 0.05, a1 - UP * 0.30, a0 - UP * 0.30, st, t.s * w);
    }
    bx(t, SA2, SA3, SB0, SB1, YL - 0.06, YL, tr, false, 0);                                   // the lower landing, on posts
    const double la0 = SA2 + 0.05, la1 = SA3 - 0.05;
    for (int k = 0; k < n2 - 1; k++) {
        const double b0 = SB1 + go2 * k, y = YL - rise2 * (k + 1);
        bx(t, la0, la1, b0, b0 + go2 + 0.02, y - 0.04, y, tr, false, NO_E | NO_W);
        face(t, t.P(la0, b0, y), t.P(la1, b0, y), t.P(la1, b0, y + rise2 - 0.04), t.P(la0, b0, y + rise2 - 0.04), scale(st, 0.9), t.s);
    }
    const double bf = SB1 + go2 * (n2 - 1);
    for (int side = 0; side < 2; side++) { const double a = side ? la1 : la0; face(t, t.P(a, SB1, YL + 0.03), t.P(a, bf, rise2 + 0.03), t.P(a, bf, 0), t.P(a, SB1, YL - 0.30), st, t.e * (side ? 1.0 : -1.0)); }
    for (int k = 0; k < 4; k++) bar(t, t.P(k & 1 ? SA3 - 0.05 : SA2 + 0.05, k & 2 ? SB1 - 0.05 : SB0 + 0.05, 0), t.P(k & 1 ? SA3 - 0.05 : SA2 + 0.05, k & 2 ? SB1 - 0.05 : SB0 + 0.05, YL - 0.06), 0.045, st);
    // boarded in under the landing and the flight (1953): upright boards, on both sides
    for (int side = 0; side < 2; side++) {
        const double b = side ? SB1 - 0.01 : SB0 + 0.01; const int nb = 10;
        for (int k = 0; k < nb; k++) {
            const double a0 = XE + (SA2 - XE) * k / nb, a1 = XE + (SA2 - XE) * (k + 1) / nb;
            auto top = [&](double a) { return a <= SA1 ? Y1 - 0.06 : Y1 - 0.30 - (a - SA1) * (Y1 - YL) / (SA2 - SA1); };
            face(t, t.P(a0, b, 0), t.P(a1, b, 0), t.P(a1, b, top(a1)), t.P(a0, b, top(a0)), scale(BODY, 0.86 + 0.16 * hash2(k, side + 3)), t.s * (side ? 1.0 : -1.0));
        }
    }
    // pipe rails: a top rail and a middle one on posts
    const double hr = 0.92;
    auto rail = [&](V3 p, V3 q) { bar(t, p + UP * hr, q + UP * hr, 0.02, IRON); bar(t, p + UP * hr * 0.5, q + UP * hr * 0.5, 0.016, IRON); };
    auto post = [&](V3 p) { bar(t, p, p + UP * hr, 0.024, IRON); };
    for (int side = 0; side < 2; side++) {
        const double b = side ? SB1 - 0.02 : SB0 + 0.02;
        const V3 p0 = t.P(XE + 0.03, b, Y1), p1 = t.P(SA1, b, Y1), p2 = t.P(SA2, b, YL), p3 = t.P(SA3 - 0.03, b, YL);
        rail(p0, p1); rail(p1, p2); post(p1); post(p2); post(mix(p1, p2, 0.5));
        if (!side) { rail(p2, p3); post(p3); }
    }
    const V3 e0 = t.P(SA3 - 0.03, SB0 + 0.02, YL), e1 = t.P(SA3 - 0.03, SB1, YL), e2 = t.P(SA3 - 0.03, bf, 0);
    rail(e0, e1); rail(e1, e2); post(e1); post(e2);
    const V3 w1 = t.P(SA2 + 0.03, SB1, YL), w2 = t.P(SA2 + 0.03, bf, 0);
    rail(w1, w2); post(w1); post(w2);
}

// ---- the two lamps outside, under the eaves at the south corners: a gooseneck, a reflector, the bulb ----
void outside_lamp(const T18& t, double a, double b, double y, double r, double h, double arm0a, double arm0b) {
    bar(t, t.P(arm0a, arm0b, YE - 0.06), t.P(a, b, YE - 0.06), 0.016, IRON); bar(t, t.P(a, b, YE - 0.06), t.P(a, b, y + h), 0.016, IRON);
    tube(t, a, b, r, 0.04, y, y + h, scale(BODY, 1.3), false, false);                           // the reflector's back,
    tube(t, a, b, r - 0.012, 0.03, y - 0.004, y + h - 0.012, SHADE, true, false);              // its white inside, in the bulb's light
    tube(t, a, b, 0.035, 0.03, y - 0.05, y + 0.05, BULB, false, true); tri(t, t.P(a - 0.035, b, y - 0.05), t.P(a + 0.035, b - 0.03, y - 0.05), t.P(a + 0.035, b + 0.03, y - 0.05), BULB, UP * -1.0);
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
// One of the interlocking machines (Union Switch & Signal Model 14, electro-pneumatic): a black case against a wall, its
// levers in a row along the top of the side the towerman stands at (toward `f`, a unit way north or south), over a sloped
// panel of indication lights (1962). diagram: a track diagram stands on its back (ASSUMED).
void machine(const T18& t, double a0, double a1, double bw, double f, int levers, bool diagram) {
    const double dp = 0.62, hi = Y1 + 1.05, b0 = m_min(bw, bw + f * dp), b1 = m_max(bw, bw + f * dp), bf = bw + f * dp;
    bx(t, a0, a1, b0, b1, Y1, hi, MACHINE, true);
    const V3 F = t.s * f;
    // the sloped panel of lights under the levers, and the lights: red, amber, white, green (they burn day and night)
    const V3 q0 = t.P(a0 + 0.06, bf + f * 0.012, hi - 0.34), q1 = t.P(a1 - 0.06, bf + f * 0.012, hi - 0.34), q2 = t.P(a1 - 0.06, bf + f * 0.085, hi - 0.10), q3 = t.P(a0 + 0.06, bf + f * 0.085, hi - 0.10);
    face(t, q0, q1, q2, q3, scale(MACHINE, 1.5), F, true);
    static const Col LAMPS[4] = {{226, 46, 34, LAMP_ALWAYS}, {240, 186, 70, LAMP_ALWAYS}, {236, 232, 214, LAMP_ALWAYS}, {70, 200, 110, LAMP_ALWAYS}};
    const int nl = levers + 2;
    const V3 pn = normalize(cross(q1 - q0, q3 - q0)), po = pn * (dot(pn, F) > 0 ? 0.006 : -0.006);
    for (int r = 0; r < 2; r++) for (int k = 0; k < nl; k++) {
        if (hash2(k * 3 + levers, r + 7) < 0.35) continue;                                      // not every light burns
        const V3 c = mix(mix(q0, q1, (k + 0.5) / nl), mix(q3, q2, (k + 0.5) / nl), 0.3 + 0.4 * r) + po;
        const V3 du = normalize(q1 - q0) * 0.016, dv = normalize(q3 - q0) * 0.016;
        face(t, c - du - dv, c + du - dv, c + du + dv, c - du + dv, LAMPS[(int)(hash2(k, r + levers) * 3.99)], F);
    }
    // the levers: small handles standing from the top's edge; red a signal, red with a yellow grip a signal and trip, black a switch
    for (int k = 0; k < levers; k++) {
        const double a = a0 + 0.14 + (a1 - a0 - 0.28) * k / (levers - 1); const int kind = (k * 5 + levers) % 4;
        const Col lc = kind == 1 || kind == 2 ? Col{20, 20, 21, 255} : Col{176, 36, 28, 255};
        const V3 p = t.P(a, bf - f * 0.07, hi), q = p + UP * 0.13 + F * 0.06;
        bar(t, p, q, 0.011, lc, true);
        if (kind == 3) bar(t, mix(p, q, 0.62), q, 0.013, Col{226, 190, 60, 255}, true);
    }
    if (diagram) {                                                                             // a track diagram on its back, leaning toward the towerman: a black board, the junction's tracks in white
        const V3 d0 = t.P(a0 + 0.05, bw + f * 0.05, hi), d1 = t.P(a1 - 0.05, bw + f * 0.05, hi), d2 = t.P(a1 - 0.05, bw + f * 0.01, hi + 0.36), d3 = t.P(a0 + 0.05, bw + f * 0.01, hi + 0.36);
        face(t, d0, d1, d2, d3, MACHINE, F, true);
        face(t, d0 - F * 0.02, d1 - F * 0.02, d2 - F * 0.02, d3 - F * 0.02, scale(MACHINE, 1.6), F * -1.0, true);      // its back, toward the window
        const double L = a1 - a0 - 0.10, m = L * 0.5;
        const V3 U = (d1 - d0) * (1.0 / L), V = (d3 - d0) * (1.0 / 0.3622), N = F * 0.004 + UP * 0.001;
        auto line = [&](double u0, double v0, double u1, double v1) { const V3 p = d0 + U * u0 + V * v0 + N, q = d0 + U * u1 + V * v1 + N; const V3 w = normalize(cross(q - p, F)) * 0.006; face(t, p - w, q - w, q + w, p + w, PAPER, F, true); };
        line(0.05, 0.22, L - 0.05, 0.22); line(0.05, 0.16, m - 0.02, 0.16); line(m - 0.07, 0.04, m - 0.07, 0.32); line(m - 0.01, 0.04, m - 0.01, 0.16);
        line(m - 0.01, 0.16, m + 0.12, 0.22); line(m - 0.07, 0.22, m - 0.20, 0.16); line(m + 0.20, 0.22, m + 0.06, 0.32); line(m + 0.06, 0.32, m - 0.01, 0.32);
    }
}
void stool(const T18& t, double a, double b) {
    tube(t, a, b, 0.16, 0.16, Y1 + 0.60, Y1 + 0.64, WOOD, true, true);
    for (int k = 0; k < 4; k++) { const double da = k & 1 ? 0.13 : -0.13, db = k & 2 ? 0.13 : -0.13; bar(t, t.P(a + da * 1.25, b + db * 1.25, Y1), t.P(a + da * 0.8, b + db * 0.8, Y1 + 0.60), 0.016, scale(WOOD, 0.8), true); }
}
// a lamp hung from the ceiling: a cord, a shallow shade of opal glass, the bulb
void hung_lamp(const T18& t, double a, double b) {
    const double y = YC - 0.52;
    bar(t, t.P(a, b, YC), t.P(a, b, y + 0.09), 0.008, IRON, true);
    tube(t, a, b, 0.17, 0.03, y, y + 0.09, SHADE, true, false);
    tube(t, a, b, 0.032, 0.028, y - 0.045, y + 0.05, BULB, false, true); tri(t, t.P(a - 0.032, b, y - 0.045), t.P(a + 0.032, b - 0.028, y - 0.045), t.P(a + 0.032, b + 0.028, y - 0.045), BULB, UP * -1.0);
}
void room(const T18& t) {
    // floor and ceiling, the bay's with them
    const V3 f0 = t.P(XW, BAY0, 0), f1 = t.P(BAYX, BAY0 + CANT, 0), f2 = t.P(BAYX, BAY1 - CANT, 0), f3 = t.P(XW, BAY1, 0);
    face(t, t.P(XW, ZN, Y1), t.P(XE, ZN, Y1), t.P(XE, ZS, Y1), t.P(XW, ZS, Y1), INFLOOR, UP, true); face(t, f0 + UP * Y1, f1 + UP * Y1, f2 + UP * Y1, f3 + UP * Y1, INFLOOR, UP, true);
    // the ceiling in squares, each corner in the lamps' light or not as it is near one of them: brightest over the two lamps,
    // dying away toward the corners
    const double in = WT + 0.02, l1a = XW + 1.48, l1b = ZN + 1.15, l2a = XW + 1.05, l2b = ZS - 1.20;
    auto near = [&](double a, double b) { const double d1 = (a - l1a) * (a - l1a) + (b - l1b) * (b - l1b), d2 = (a - l2a) * (a - l2a) + (b - l2b) * (b - l2b); return m_min(d1, d2) < 1.45 * 1.45; };
    auto cell = [&](const double (*q)[2]) {
        u32 v[4];
        for (int k = 0; k < 4; k++) { const bool on = near(q[k][0], q[k][1]); Col c = INCEIL; if (on) c.a = LIT; v[k] = t.m->vert(t.P(q[k][0], q[k][1], YC), UP * (on ? -2.0 : -1.0), c); }
        t.m->tri(v[0], v[1], v[2]); t.m->tri(v[0], v[2], v[3]);
    };
    { const int na = 8, nb = 15;
      for (int j = 0; j < nb; j++) for (int i = 0; i < na; i++) {
          const double a0 = XW + (XE - XW) * i / na, a1 = XW + (XE - XW) * (i + 1) / na, b0 = ZN + (ZS - ZN) * j / nb, b1 = ZN + (ZS - ZN) * (j + 1) / nb;
          const double q[4][2] = {{a0, b0}, {a1, b0}, {a1, b1}, {a0, b1}}; cell(q);
      }
      const double q[4][2] = {{XW, BAY0}, {BAYX, BAY0 + CANT}, {BAYX, BAY1 - CANT}, {XW, BAY1}}; cell(q); }
    machine(t, XW + 0.75, XW + 2.20, ZN + in, 1, 11, true);                                             // the junction's machine, under the north window
    machine(t, XW + 0.45, XW + 1.45, ZS - in, -1, 7, false);                                           // the crossovers' machine, under the south window
    stool(t, XW + 1.50, ZN + in + 1.12); stool(t, XW + 0.98, ZS - in - 1.10);
    // the desk by the east wall under its window: the train sheet, a telephone, a gooseneck lamp (1962)
    const double da0 = XE - in - 0.64, da1 = XE - in, db0 = B0 - 0.42, db1 = B0 + 0.82, dt = Y1 + 0.76;
    bx(t, da0, da1, db0, db1, dt - 0.04, dt, WOOD, true, 0);
    bx(t, da0 + 0.04, da1 - 0.02, db0 + 0.03, db0 + 0.40, Y1, dt - 0.04, scale(WOOD, 0.85), true, NO_TOP | NO_BOT); bx(t, da0 + 0.04, da1 - 0.02, db1 - 0.40, db1 - 0.03, Y1, dt - 0.04, scale(WOOD, 0.85), true, NO_TOP | NO_BOT);
    face(t, t.P(da0 + 0.10, db0 + 0.42, dt + 0.004), t.P(da0 + 0.50, db0 + 0.42, dt + 0.004), t.P(da0 + 0.50, db0 + 0.96, dt + 0.004), t.P(da0 + 0.10, db0 + 0.96, dt + 0.004), PAPER, UP, true);
    bx(t, da1 - 0.26, da1 - 0.08, db0 + 0.08, db0 + 0.30, dt, dt + 0.07, IRON, true); bar(t, t.P(da1 - 0.17, db0 + 0.07, dt + 0.11), t.P(da1 - 0.17, db0 + 0.31, dt + 0.11), 0.022, IRON, true);
    { const double la = da1 - 0.12, lb = db1 - 0.14;
      tube(t, la, lb, 0.07, 0.06, dt, dt + 0.025, IRON, true, true); bar(t, t.P(la, lb, dt + 0.02), t.P(la, lb, dt + 0.34), 0.010, IRON, true); bar(t, t.P(la, lb, dt + 0.34), t.P(la - 0.22, lb - 0.20, dt + 0.40), 0.010, IRON, true);
      const V3 hd = t.P(la - 0.24, lb - 0.22, dt + 0.30);
      tube(t, la - 0.24, lb - 0.22, 0.09, 0.03, dt + 0.30, dt + 0.41, Col{36, 62, 44, 255}, true, false);
      tri(t, hd + t.H(-0.03, 0), hd + t.H(0.03, -0.026), hd + t.H(0.03, 0.026), BULB, UP * -1.0); tube(t, la - 0.24, lb - 0.22, 0.03, 0.026, dt + 0.30, dt + 0.37, BULB, false, false); }
    // a chair at the desk
    { const double ca = da0 - 0.40, cb = B0 + 0.24;
      bx(t, ca - 0.20, ca + 0.20, cb - 0.20, cb + 0.20, Y1 + 0.42, Y1 + 0.46, WOOD, true, 0); bx(t, ca - 0.20, ca - 0.165, cb - 0.20, cb + 0.20, Y1 + 0.46, Y1 + 0.90, WOOD, true);
      for (int k = 0; k < 4; k++) bar(t, t.P(ca + (k & 1 ? 0.17 : -0.17), cb + (k & 2 ? 0.17 : -0.17), Y1), t.P(ca + (k & 1 ? 0.17 : -0.17), cb + (k & 2 ? 0.17 : -0.17), Y1 + 0.42), 0.018, scale(WOOD, 0.8), true); }
    // a calendar and a rack of papers on the east wall (1962)
    { const double w = XE - WT - 0.012;
      face(t, t.P(w, B0 - 0.95, Y1 + 1.42), t.P(w, B0 - 0.62, Y1 + 1.42), t.P(w, B0 - 0.62, Y1 + 1.92), t.P(w, B0 - 0.95, Y1 + 1.92), PAPER, t.e * -1.0, true);
      face(t, t.P(w - 0.004, B0 - 0.95, Y1 + 1.78), t.P(w - 0.004, B0 - 0.62, Y1 + 1.78), t.P(w - 0.004, B0 - 0.62, Y1 + 1.92), t.P(w - 0.004, B0 - 0.95, Y1 + 1.92), Col{150, 44, 40, 255}, t.e * -1.0, true);
      bx(t, w - 0.05, w, B0 + 1.15, B0 + 1.60, Y1 + 1.30, Y1 + 1.62, scale(WOOD, 0.9), true, 0);
      face(t, t.P(w - 0.055, B0 + 1.19, Y1 + 1.36), t.P(w - 0.055, B0 + 1.56, Y1 + 1.36), t.P(w - 0.055, B0 + 1.56, Y1 + 1.58), t.P(w - 0.055, B0 + 1.19, Y1 + 1.58), PAPER, t.e * -1.0, true); }
    // the stove against the west wall south of the bay, its pipe up through the ceiling
    { const double sa = XW + 0.62, sb = B0 + 1.30;
      tube(t, sa, sb, 0.17, 0.20, Y1 + 0.12, Y1 + 0.30, IRON, true, false); tube(t, sa, sb, 0.20, 0.25, Y1 + 0.30, Y1 + 0.52, IRON, true, false);
      tube(t, sa, sb, 0.25, 0.19, Y1 + 0.52, Y1 + 0.78, IRON, true, false); tube(t, sa, sb, 0.19, 0.15, Y1 + 0.78, Y1 + 0.92, IRON, true, true);
      for (int k = 0; k < 3; k++) bar(t, t.P(sa + 0.16 * m_cos(k * 2.094), sb + 0.16 * m_sin(k * 2.094), Y1), t.P(sa + 0.13 * m_cos(k * 2.094), sb + 0.13 * m_sin(k * 2.094), Y1 + 0.14), 0.02, IRON, true);
      tube(t, sa, sb, 0.065, 0.065, Y1 + 0.92, YC, scale(IRON, 1.25), true, false);
      bx(t, sa - 0.34, sa + 0.34, sb - 0.34, sb + 0.34, Y1, Y1 + 0.012, Col{92, 94, 96, 255}, true); }                // the iron plate it stands on
    hung_lamp(t, l1a, l1b); hung_lamp(t, l2a, l2b);
}

// ---- the plain form, for far off: the masses, the roof, the upper storey's windows as panes that light at dusk ----
void far_form(const T18& t) {
    bx(t, PA0, PCA, PB0, PB1, -0.5, 0, PLANK, false, 0);
    bx(t, XW, XE, ZN, ZS, 0, YE, BODY, false, NO_TOP | NO_BOT);
    const V3 b0 = t.P(XW, BAY0, Y1), b1 = t.P(BAYX, BAY0 + CANT, Y1), b2 = t.P(BAYX, BAY1 - CANT, Y1), b3 = t.P(XW, BAY1, Y1), up = UP * (YE - Y1);
    face(t, b0, b1, b1 + up, b0 + up, BODY, t.H(-1, -1)); face(t, b1, b2, b2 + up, b1 + up, BODY, t.e * -1.0); face(t, b2, b3, b3 + up, b2 + up, BODY, t.H(-1, 1)); face(t, b0, b1, b2, b3, BODY, UP * -1.0);
    Col pane = PANE; pane.a = LIT;
    face(t, t.P(XW + 0.25, ZS + 0.02, YB), t.P(XW + 2.15, ZS + 0.02, YB), t.P(XW + 2.15, ZS + 0.02, YH), t.P(XW + 0.25, ZS + 0.02, YH), pane, t.s);
    face(t, t.P(XE - 0.40, ZN - 0.02, YB), t.P(XE - 2.80, ZN - 0.02, YB), t.P(XE - 2.80, ZN - 0.02, YH), t.P(XE - 0.40, ZN - 0.02, YH), pane, t.s * -1.0);
    face(t, t.P(XE + 0.02, ZS - 2.25, YB), t.P(XE + 0.02, ZS - 3.25, YB), t.P(XE + 0.02, ZS - 3.25, YH), t.P(XE + 0.02, ZS - 2.25, YH), pane, t.e);
    face(t, t.P(XE + 0.02, ZS - 4.00, YB), t.P(XE + 0.02, ZS - 5.00, YB), t.P(XE + 0.02, ZS - 5.00, YH), t.P(XE + 0.02, ZS - 4.00, YH), pane, t.e);
    face(t, t.P(BAYX - 0.02, BAY0 + CANT + 0.09, YBS), t.P(BAYX - 0.02, BAY1 - CANT - 0.09, YBS), t.P(BAYX - 0.02, BAY1 - CANT - 0.09, YBH), t.P(BAYX - 0.02, BAY0 + CANT + 0.09, YBH), pane, t.e * -1.0);
    const double ea0 = XW - EAVE, ea1 = XE + EAVE, eb0 = ZN - EAVE, eb1 = ZS + EAVE, yr = YE + 1.38, rb0 = eb0 + (ea1 - ea0) / 2, rb1 = eb1 - (ea1 - ea0) / 2;
    const Col rf = snowed(t, ROOF, 0.75);
    const V3 E0 = t.P(ea0, eb0, YE + 0.1), E1 = t.P(ea1, eb0, YE + 0.1), E2 = t.P(ea1, eb1, YE + 0.1), E3 = t.P(ea0, eb1, YE + 0.1), R0 = t.P(A0, rb0, yr), R1 = t.P(A0, rb1, yr);
    tri(t, E0, E1, R0, rf, UP); tri(t, E2, E3, R1, rf, UP); face(t, E1, E2, R1, R0, rf, UP); face(t, E3, E0, R0, R1, rf, UP);
    face(t, E0, E1, E2, E3, SOFFIT, UP * -1.0);
    face(t, t.P(SA1, SB0, Y1), t.P(SA1, SB1, Y1), t.P(SA2, SB1, YL), t.P(SA2, SB0, YL), TREAD, UP);
    bx(t, XE, SA1, SB0, SB1, 0, Y1, BODY, false, NO_BOT | NO_W); bx(t, SA2, SA3, SB0, SB1, 0, YL, BODY, false, NO_BOT);
}
}       // namespace

void tower18_build(MeshBuilder& own, MeshBuilder& near, MeshBuilder& far, int section, V3 anchor, bool snow) {
    if ((int)TOWER18[5] != section) return;
    T18 t;
    t.e = normalize(V3{TOWER18[3], 0, TOWER18[4]}); t.s = V3{-t.e.z, 0, t.e.x};
    t.o = V3{TOWER18[0], TOWER18[2] - RAIL_TOP, TOWER18[1]} - anchor;                           // at the ties' tops, where the planks' tops lie
    t.snow = snow;
    t.m = &far; t.g = nullptr; far_form(t);
    t.m = &near; t.g = &own;
    const int v0 = near.v.n;
    planking(t); lower_storey(t); upper_storey(t); awning(t); roof(t); stair(t);
    // the lamps under the eaves at the south corners: a wide dish at the south-west one, a deeper shade over the stair (1953)
    const double la[2] = {XW - 0.24, XE + 0.24}, lb[2] = {ZS + 0.34, ZS + 0.34}, ly[2] = {YH - 0.10, YH - 0.22};
    outside_lamp(t, la[0], lb[0], ly[0], 0.27, 0.10, XW, ZS); outside_lamp(t, la[1], lb[1], ly[1], 0.15, 0.13, XE, ZS);
    for (int k = 0; k < 2; k++) lamplight(near, v0, t.P(la[k], lb[k], ly[k] - 0.04), 1.2, k ? 1.1 : 0.6);        // (the stair's lamp throws the wider pool, over the landing)
    room(t);
}
