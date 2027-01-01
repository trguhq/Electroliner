// The Loyola University campus on the lake shore and Mundelein College beside it, as they stood about 1950 (a landmark tier of
// shape "campus", from its record's "campus" particulars): Mundelein College's skyscraper (1930-31), Cudahy Science Hall
// (1910-12), Dumbach Hall (1908-09), the Elizabeth M. Cudahy Memorial Library (1930), the Alumni Gymnasium (1923-24, gone in
// 2011), the Administration Building and Jesuit Residence (1922, gone in 2008) and Mundelein's library in the Wheeler house
// (Piper Hall, 1909). Madonna della Strada Chapel (1938-39) is a church, modelled with the others in src/church.cpp.
//
// Each is built in its own plan's frame: P(a, b, y), a along the building's own east and b its own south, y up from its ground,
// the frame turned as the outline on OpenStreetMap (or on the 1938 air photograph, for the two that are gone) is turned. The
// sizes are those outlines' and the photographs' proportions; docs/DATA.md says which are estimated.
// Close to (the landmarks' near model, within 4.5 km) the windows are cut through the walls, their glass set back behind
// reveals with its sash bars, and the ornament is drawn; farther off the panes lie on unbroken walls. After dark some windows
// light (a dark pane's alpha is its lamp's threshold, gfx.h), more of them where people lived (the Jesuits' rooms, the sisters'
// floors at the top of Mundelein) than in the classrooms.
#include "skyline.h"
#include "lettering.h"
#include "smoke.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, X, Z;                    // the frame: the plan's centre on its ground; the building's own east and south
bool NEAR = true;              // close to
double FY = -2;                // the walls' foot, under the ground (more where the ground falls away)
int SEED = 1;
V3 P(double a, double b, double y) { return C + X * a + Z * b + UP * y; }
Col c3(const u8* c, double k = 1) { return scale(Col{c[0], c[1], c[2], 255}, k); }
double asin_(double y) { y = m_clamp(y, -0.9999, 0.9999); double a = y; for (int k = 0; k < 40; k++) a -= (m_sin(a) - y) / m_cos(a); return a; }

// a flat face, lit on the side `want` looks to
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) n = n * -1.0;
    n = normalize(n);
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the plan, a0..a1 by b0..b1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double a0, double a1, double b0, double b1, double y0, double y1, Col side, Col top, bool lid = true) {
    face(mb, P(a0, b1, y0), P(a1, b1, y0), P(a1, b1, y1), P(a0, b1, y1), side, Z);
    face(mb, P(a0, b0, y0), P(a1, b0, y0), P(a1, b0, y1), P(a0, b0, y1), scale(side, 0.93), Z * -1.0);
    face(mb, P(a1, b0, y0), P(a1, b1, y0), P(a1, b1, y1), P(a1, b0, y1), scale(side, 0.97), X);
    face(mb, P(a0, b0, y0), P(a0, b1, y0), P(a0, b1, y1), P(a0, b0, y1), scale(side, 0.95), X * -1.0);
    if (lid) face(mb, P(a0, b0, y1), P(a1, b0, y1), P(a1, b1, y1), P(a0, b1, y1), top, UP);
}
// an upright prism of `sides` faces about (a, b), radius r to its corners
V3 ringp(double a, double b, double r, int sides, int k, double y, double rot = 0) { double t = rot + 2 * PI * k / sides; return P(a + r * m_cos(t), b + r * m_sin(t), y); }
void prism(MeshBuilder& mb, double a, double b, double r, int sides, double y0, double y1, Col col, double rot = 0, bool cap = true) {
    for (int k = 0; k < sides; k++) {
        V3 p = ringp(a, b, r, sides, k, y0, rot), q = ringp(a, b, r, sides, k + 1, y0, rot); V3 out = (p + q) * 0.5 - P(a, b, y0);
        face(mb, p, q, ringp(a, b, r, sides, k + 1, y1, rot), ringp(a, b, r, sides, k, y1, rot), scale(col, 0.9 + 0.1 * m_cos(2 * PI * (k + 0.5) / sides - 0.8)), out);
    }
    if (cap) for (int k = 0; k < sides; k++) tri(mb, P(a, b, y1), ringp(a, b, r, sides, k, y1, rot), ringp(a, b, r, sides, k + 1, y1, rot), scale(col, 0.85), UP);
}
// a surface of revolution about (a, b): radii and heights from the bottom up, smooth shaded
void lathe(MeshBuilder& mb, double a, double b, const double* rr, const double* yy, int np, int seg, Col col) {
    int v0 = mb.v.n, i0 = mb.io.n;
    for (int j = 0; j + 1 < np; j++)
        for (int k = 0; k < seg; k++) {
            V3 p = ringp(a, b, rr[j], seg, k, yy[j]), q = ringp(a, b, rr[j], seg, k + 1, yy[j]), s = ringp(a, b, rr[j + 1], seg, k + 1, yy[j + 1]), t = ringp(a, b, rr[j + 1], seg, k, yy[j + 1]);
            V3 out = (p + q) * 0.5 - P(a, b, yy[j]);
            if (rr[j + 1] < 0.001) tri(mb, p, q, s, col, out + UP * 0.5); else face(mb, p, q, s, t, col, out + UP * 0.2);
        }
    mb.smooth(v0, i0);
}
// a ball of radius r about p
void ball(MeshBuilder& mb, double a, double b, double y, double r, int seg, Col col) {
    double rr[7], yy[7];
    for (int i = 0; i < 7; i++) { double t = PI * i / 6; rr[i] = r * m_sin(t) + (i == 0 ? 0.001 : 0); yy[i] = y - r * m_cos(t); }
    rr[6] = 0;
    lathe(mb, a, b, rr, yy, 7, seg, col);
}

// a window's glass: dark by day; after dark lit (its lamp's threshold in its alpha) or not, about `share` of them lit
Col glass(int i, int j, double share) {
    double h = hash2(SEED * 977 + i * 13, j * 131 + SEED), t = hash2(i * 31 + SEED * 7, j + 7 * SEED);
    return rgb(0.13 + 0.03 * t, 0.155 + 0.03 * t, 0.18 + 0.03 * t, h < share ? 0.05 + 0.85 * t : 1.0);
}
const Col DOOR = rgb(0.24, 0.17, 0.11), BRONZE = rgb(0.25, 0.22, 0.15), VOID = rgb(0.08, 0.08, 0.08), TAR = rgb(0.24, 0.24, 0.24),
          COPPER = rgb(0.38, 0.57, 0.49), LAMPGLOBE = rgb(0.92, 0.88, 0.74, 0.0);

// ---- walls and their openings ----
// A wall's plane: o its foot at u = 0, along h (left to right as one sees it from outside), facing n; d is depth into it
struct Wall { V3 o, h, n; double len; V3 W(double u, double y, double d = 0) const { return o + h * u + UP * y - n * d; } };
// the wall along the plan from (a0, b0) to (a1, b1), seen from outside with (a0, b0) on the left
Wall wall(double a0, double b0, double a1, double b1) {
    V3 p = P(a0, b0, 0), q = P(a1, b1, 0); V3 d = q - p; double l = length(d); V3 h = d * (1 / l);
    return Wall{p, h, cross(h, UP), l};
}
// the four walls of a box a0..a1 by b0..b1: south, east, north, west, each seen from outside
Wall wS(double a0, double a1, double b1) { return wall(a0, b1, a1, b1); }
Wall wE(double a1, double b0, double b1) { return wall(a1, b1, a1, b0); }
Wall wN(double a0, double a1, double b0) { return wall(a1, b0, a0, b0); }
Wall wW(double a0, double b0, double b1) { return wall(a0, b0, a0, b1); }
void wq(MeshBuilder& mb, const Wall& w, double u0, double y0, double u1, double y1, Col col, double d = 0, bool back = false) {
    V3 n = back ? w.n * -1.0 : w.n;
    u32 i = mb.vert(w.W(u0, y0, d), n, col); mb.vert(w.W(u1, y0, d), n, col); mb.vert(w.W(u1, y1, d), n, col); mb.vert(w.W(u0, y1, d), n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void wt(MeshBuilder& mb, const Wall& w, double u0, double y0, double u1, double y1, double u2, double y2, Col col, double d = 0, bool back = false) {
    V3 n = back ? w.n * -1.0 : w.n;
    mb.tri(mb.vert(w.W(u0, y0, d), n, col), mb.vert(w.W(u1, y1, d), n, col), mb.vert(w.W(u2, y2, d), n, col));
}
struct Hole { double u0, u1, y0, y1; };
// the wall's face from ua to ub and ya to yb with rectangular holes left open (they do not overlap), in bands between the
// holes' sills and heads
void holed(MeshBuilder& mb, const Wall& w, double ua, double ub, double ya, double yb, const Hole* h, int nh, Col col, double d = 0) {
    static double ys[1024]; static double iv[512][2]; int m = 0;
    ys[m++] = ya; ys[m++] = yb;
    for (int i = 0; i < nh && m < 1020; i++) {
        if (h[i].y0 > ya && h[i].y0 < yb) ys[m++] = h[i].y0;
        if (h[i].y1 > ya && h[i].y1 < yb) ys[m++] = h[i].y1;
    }
    for (int i = 1; i < m; i++) for (int j = i; j > 0 && ys[j] < ys[j - 1]; j--) { double t = ys[j]; ys[j] = ys[j - 1]; ys[j - 1] = t; }
    for (int i = 0; i + 1 < m; i++) {
        const double y0 = ys[i], y1 = ys[i + 1], ym = (y0 + y1) / 2;
        if (y1 - y0 < 1e-4) continue;
        int k = 0;
        for (int j = 0; j < nh && k < 512; j++) if (h[j].y0 <= ym && h[j].y1 >= ym && h[j].u1 > ua && h[j].u0 < ub) { iv[k][0] = h[j].u0; iv[k][1] = h[j].u1; k++; }
        for (int a = 1; a < k; a++) for (int b = a; b > 0 && iv[b][0] < iv[b - 1][0]; b--) {
            double t0 = iv[b][0], t1 = iv[b][1]; iv[b][0] = iv[b - 1][0]; iv[b][1] = iv[b - 1][1]; iv[b - 1][0] = t0; iv[b - 1][1] = t1;
        }
        double u = ua;
        for (int j = 0; j < k; j++) {
            if (iv[j][0] > u + 1e-4) wq(mb, w, u, y0, m_min(iv[j][0], ub), y1, col, d);
            u = m_max(u, iv[j][1]);
        }
        if (ub > u + 1e-4) wq(mb, w, u, y0, ub, y1, col, d);
    }
}
// An opening centred at u, w wide, from y0 to y1 (the crown of its head): its head flat, a half circle, a flat segment of a
// circle, or with its corners cut; what fills it (glass with sash bars, a door, a grille over glass, a dark void, a blind panel,
// louvres), in nc lights across and nr up, `in` behind the wall's face
enum { H_FLAT, H_ROUND, H_SEG, H_CHAMFER, H_CIRCLE };
enum { K_WINDOW, K_DOOR, K_GRILLE, K_VOID, K_BLIND, K_LOUVRE };
struct Op { double u, w, y0, y1; int head, kind, nc, nr; Col glass; double in; };
Op win(double u, double w, double y0, double y1, Col g, int nc = 2, int nr = 2, int head = H_FLAT, double in = 0.2) { return Op{u, w, y0, y1, head, K_WINDOW, nc, nr, g, in}; }
double spring_of(const Op& o) { return o.head == H_ROUND ? o.y1 - o.w / 2 : o.head == H_SEG ? o.y1 - o.w * 0.16 : o.head == H_CHAMFER ? o.y1 - o.w * 0.22 : o.y1; }
// the head's outline from the left springing over to the right one
int head_pts(const Op& o, double* pu, double* py) {
    const int n = 8; double hw = o.w / 2, ys = spring_of(o);
    if (o.head == H_ROUND) { for (int i = 0; i <= n; i++) { double t = PI * (1 - (double)i / n); pu[i] = o.u + hw * m_cos(t); py[i] = ys + hw * m_sin(t); } return n + 1; }
    if (o.head == H_SEG) {
        double r = o.y1 - ys, R = (hw * hw + r * r) / (2 * r), cy = o.y1 - R, a0 = asin_(hw / R);
        for (int i = 0; i <= n; i++) { double t = PI / 2 + a0 - 2 * a0 * i / n; pu[i] = o.u + R * m_cos(t); py[i] = cy + R * m_sin(t); }
        return n + 1;
    }
    if (o.head == H_CHAMFER) { double c = o.y1 - ys; pu[0] = o.u - hw; py[0] = ys; pu[1] = o.u - hw + c; py[1] = o.y1; pu[2] = o.u + hw - c; py[2] = o.y1; pu[3] = o.u + hw; py[3] = ys; return 4; }
    pu[0] = o.u - hw; py[0] = o.y1; pu[1] = o.u + hw; py[1] = o.y1; return 2;
}
// a round window in its square hole: the wall's face in the hole's corners, the reveal round it, the glass, spokes of tracery
void round_opening(MeshBuilder& mb, const Wall& w, const Op& o, Col wallc, Col frame) {
    const double r = o.w / 2, yc = (o.y0 + o.y1) / 2; const int K = 24;
    auto at = [&](double t, double d) { return w.W(o.u + r * m_cos(t), yc + r * m_sin(t), d); };
    if (!NEAR) { for (int k = 0; k < 12; k++) tri(mb, w.W(o.u, yc, -0.04), at(2 * PI * k / 12, -0.04), at(2 * PI * (k + 1) / 12, -0.04), o.glass, w.n); return; }
    for (int q = 0; q < 4; q++) {
        const V3 cn = w.W(o.u + (q == 0 || q == 3 ? r : -r), yc + (q < 2 ? r : -r), 0);
        for (int k = q * K / 4; k < (q + 1) * K / 4; k++) tri(mb, cn, at(2 * PI * k / K, 0), at(2 * PI * (k + 1) / K, 0), wallc, w.n);
    }
    for (int k = 0; k < K; k++) {
        const double t0 = 2 * PI * k / K, t1 = 2 * PI * (k + 1) / K, tm = (t0 + t1) / 2;
        face(mb, at(t0, 0), at(t1, 0), at(t1, o.in), at(t0, o.in), scale(wallc, 0.7 + 0.15 * m_sin(tm)), (w.h * -m_cos(tm) + UP * -m_sin(tm)));
        tri(mb, w.W(o.u, yc, o.in), at(t0, o.in), at(t1, o.in), o.glass, w.n);
    }
    for (int k = 0; k < o.nc; k++) {
        const double t = 2 * PI * k / o.nc; V3 d = w.h * m_cos(t) + UP * m_sin(t), sd = w.h * -m_sin(t) + UP * m_cos(t); V3 c = w.W(o.u, yc, o.in - 0.03);
        face(mb, c - sd * 0.06 + d * (r * 0.3), c + sd * 0.06 + d * (r * 0.3), c + sd * 0.06 + d * r, c - sd * 0.06 + d * r, frame, w.n);
    }
    if (o.nc > 0) for (int k = 0; k < 16; k++) {
        const double t0 = 2 * PI * k / 16, t1 = 2 * PI * (k + 1) / 16, rr = r * 0.3; V3 c = w.W(o.u, yc, o.in - 0.03);
        face(mb, c + (w.h * m_cos(t0) + UP * m_sin(t0)) * (rr - 0.06), c + (w.h * m_cos(t1) + UP * m_sin(t1)) * (rr - 0.06), c + (w.h * m_cos(t1) + UP * m_sin(t1)) * (rr + 0.06), c + (w.h * m_cos(t0) + UP * m_sin(t0)) * (rr + 0.06), frame, w.n);
    }
}
// the opening, its rectangle cut from the wall already: the wall's face beside its head, the reveals, what fills it, a sill
void opening(MeshBuilder& mb, const Wall& w, const Op& o, Col wallc, Col frame, Col sill) {
    if (o.head == H_CIRCLE) { round_opening(mb, w, o, wallc, frame); return; }
    const double hw = o.w / 2, ys = spring_of(o), in = o.in;
    double pu[12], py[12]; const int np = head_pts(o, pu, py);
    if (!NEAR) {                     // far off: a pane on the unbroken wall
        if (o.kind == K_BLIND) return;
        wq(mb, w, o.u - hw, o.y0, o.u + hw, (o.y1 + ys) / 2, o.kind == K_WINDOW || o.kind == K_GRILLE ? o.glass : scale(o.glass, 0.8), -0.04);
        return;
    }
    if (o.head != H_FLAT) {          // the spandrels: the wall's face between the head and the rectangle's top corners
        const int mid = np / 2;
        for (int i = 0; i < mid; i++) wt(mb, w, o.u - hw, o.y1, pu[i], py[i], pu[i + 1], py[i + 1], wallc);
        for (int i = mid; i + 1 < np; i++) wt(mb, w, o.u + hw, o.y1, pu[i], py[i], pu[i + 1], py[i + 1], wallc);
    }
    if (o.kind == K_BLIND) {         // a panel sunk a little into the wall
        wq(mb, w, o.u - hw, o.y0, o.u + hw, ys, scale(wallc, 0.92), in);
        for (int i = 0; i + 1 < np && o.head != H_FLAT; i++) wt(mb, w, o.u, ys, pu[i], py[i], pu[i + 1], py[i + 1], scale(wallc, 0.92), in);
    }
    const Col rev = scale(wallc, 0.8);
    face(mb, w.W(o.u - hw, o.y0, 0), w.W(o.u - hw, ys, 0), w.W(o.u - hw, ys, in), w.W(o.u - hw, o.y0, in), rev, w.h);
    face(mb, w.W(o.u + hw, o.y0, 0), w.W(o.u + hw, ys, 0), w.W(o.u + hw, ys, in), w.W(o.u + hw, o.y0, in), rev, w.h * -1.0);
    face(mb, w.W(o.u - hw, o.y0, 0), w.W(o.u + hw, o.y0, 0), w.W(o.u + hw, o.y0, in), w.W(o.u - hw, o.y0, in), scale(wallc, 1.02), UP);
    for (int i = 0; i + 1 < np; i++) {
        V3 inward = UP * -1.0 + w.h * ((o.u - (pu[i] + pu[i + 1]) / 2) * 0.4);
        face(mb, w.W(pu[i], py[i], 0), w.W(pu[i + 1], py[i + 1], 0), w.W(pu[i + 1], py[i + 1], in), w.W(pu[i], py[i], in), scale(wallc, 0.64), inward);
    }
    if (o.kind == K_BLIND) return;
    Col fill = o.kind == K_DOOR ? DOOR : o.kind == K_VOID ? VOID : o.kind == K_LOUVRE ? scale(VOID, 1.4) : o.glass;
    wq(mb, w, o.u - hw, o.y0, o.u + hw, ys, fill, in);
    for (int i = 0; i + 1 < np && o.head != H_FLAT; i++) wt(mb, w, o.u, ys, pu[i], py[i], pu[i + 1], py[i + 1], o.kind == K_DOOR ? o.glass : fill, in);
    const double d = in - 0.025;
    if (o.kind == K_WINDOW || o.kind == K_GRILLE) {
        const double b = o.kind == K_GRILLE ? 0.035 : 0.055;
        wq(mb, w, o.u - hw, o.y0, o.u - hw + b, ys, frame, d); wq(mb, w, o.u + hw - b, o.y0, o.u + hw, ys, frame, d);
        wq(mb, w, o.u - hw, o.y0, o.u + hw, o.y0 + b, frame, d);
        wq(mb, w, o.u - hw, ys - b, o.u + hw, ys + (o.head == H_FLAT ? 0 : b * 0.5), frame, d);
        for (int i = 1; i < o.nc; i++) { double x = o.u - hw + o.w * i / o.nc; wq(mb, w, x - b * 0.6, o.y0, x + b * 0.6, ys, frame, d); }
        for (int j = 1; j < o.nr; j++) { double y = o.y0 + (ys - o.y0) * j / o.nr; wq(mb, w, o.u - hw, y - b * (j * 2 == o.nr ? 0.9 : 0.6), o.u + hw, y + b * (j * 2 == o.nr ? 0.9 : 0.6), frame, d); }
        if (o.head == H_ROUND || o.head == H_SEG) wq(mb, w, o.u - b * 0.6, ys, o.u + b * 0.6, o.y1 - 0.02, frame, d);
        if (o.kind == K_GRILLE) {        // the grille's diamonds over the glass
            const double gh = ys - o.y0, gw = o.w;
            for (int i = 0; i < 2; i++) {
                double y0 = o.y0 + gh * (0.15 + 0.45 * i), y1 = y0 + gh * 0.32, um = o.u, ym = (y0 + y1) / 2, rw = gw * 0.32;
                V3 p0 = w.W(um, y0, d - 0.01), p1 = w.W(um + rw, ym, d - 0.01), p2 = w.W(um, y1, d - 0.01), p3 = w.W(um - rw, ym, d - 0.01);
                V3 q0 = w.W(um, y0 + 0.06, d - 0.01), q1 = w.W(um + rw - 0.06, ym, d - 0.01), q2 = w.W(um, y1 - 0.06, d - 0.01), q3 = w.W(um - rw + 0.06, ym, d - 0.01);
                face(mb, p0, p1, q1, q0, frame, w.n); face(mb, p1, p2, q2, q1, frame, w.n); face(mb, p2, p3, q3, q2, frame, w.n); face(mb, p3, p0, q0, q3, frame, w.n);
            }
        }
    } else if (o.kind == K_DOOR) {
        wq(mb, w, o.u - 0.03, o.y0, o.u + 0.03, ys, scale(DOOR, 0.6), d);
        if (ys - o.y0 > 3.0) wq(mb, w, o.u - hw, o.y0 + 2.4, o.u + hw, o.y0 + 2.5, scale(DOOR, 0.6), d);
    } else if (o.kind == K_LOUVRE) {
        for (double y = o.y0 + 0.3; y < ys - 0.1; y += 0.4) wq(mb, w, o.u - hw, y, o.u + hw, y + 0.08, scale(wallc, 0.55), in * 0.5);
    }
    if (o.kind == K_WINDOW && sill.a) {      // a stone sill under it
        const double sw = hw + 0.12;
        wq(mb, w, o.u - sw, o.y0 - 0.14, o.u + sw, o.y0, sill, -0.09);
        face(mb, w.W(o.u - sw, o.y0, 0), w.W(o.u + sw, o.y0, 0), w.W(o.u + sw, o.y0, -0.09), w.W(o.u - sw, o.y0, -0.09), scale(sill, 1.05), UP);
    }
}
// A wall run from u0 to u1, y0 to y1 with its openings: close to, cut through and filled; far off, panes on an unbroken wall
// (only the openings that lie within the run, along it and up it, are cut and drawn)
void facade(MeshBuilder& mb, const Wall& w, double u0, double u1, double y0, double y1, const Op* ops, int n, Col wallc, Col frame, Col sill) {
    auto in = [&](const Op& o) { return o.u + o.w / 2 > u0 && o.u - o.w / 2 < u1 && o.y0 >= y0 - 0.01 && o.y1 <= y1 + 0.01; };
    if (NEAR) {
        static Hole hs[600]; int nh = 0;
        for (int i = 0; i < n && nh < 600; i++) if (in(ops[i])) hs[nh++] = Hole{ops[i].u - ops[i].w / 2, ops[i].u + ops[i].w / 2, ops[i].y0, ops[i].y1};
        holed(mb, w, u0, u1, y0, y1, hs, nh, wallc);
    } else wq(mb, w, u0, y0, u1, y1, wallc);
    for (int i = 0; i < n; i++) if (in(ops[i])) opening(mb, w, ops[i], wallc, frame, sill);
}

// ---- ornament ----
// a band standing out of the wall (a string course, a cornice, a pier): u0 to u1, y0 to y1, `proud` out of it
void band(MeshBuilder& mb, const Wall& w, double u0, double u1, double y0, double y1, double proud, Col col) {
    wq(mb, w, u0, y0, u1, y1, col, -proud);
    face(mb, w.W(u0, y1, 0), w.W(u1, y1, 0), w.W(u1, y1, -proud), w.W(u0, y1, -proud), scale(col, 1.06), UP);
    face(mb, w.W(u0, y0, 0), w.W(u1, y0, 0), w.W(u1, y0, -proud), w.W(u0, y0, -proud), scale(col, 0.7), UP * -1.0);
    face(mb, w.W(u0, y0, 0), w.W(u0, y1, 0), w.W(u0, y1, -proud), w.W(u0, y0, -proud), scale(col, 0.86), w.h * -1.0);
    face(mb, w.W(u1, y0, 0), w.W(u1, y1, 0), w.W(u1, y1, -proud), w.W(u1, y0, -proud), scale(col, 0.86), w.h);
}
// a band round a box's four walls (a0..a1 by b0..b1)
void ring_band(MeshBuilder& mb, double a0, double a1, double b0, double b1, double y0, double y1, double proud, Col col) {
    band(mb, wS(a0, a1, b1), -proud, a1 - a0 + proud, y0, y1, proud, col);
    band(mb, wE(a1, b0, b1), -proud, b1 - b0 + proud, y0, y1, proud, col);
    band(mb, wN(a0, a1, b0), -proud, a1 - a0 + proud, y0, y1, proud, col);
    band(mb, wW(a0, b0, b1), -proud, b1 - b0 + proud, y0, y1, proud, col);
}
// a stone surround about an arched or flat-headed opening: a band `width` wide round its head and down its sides
void surround(MeshBuilder& mb, const Wall& w, const Op& o, double width, double proud, Col col, bool sides = true) {
    if (!NEAR) return;
    double pu[12], py[12]; const int np = head_pts(o, pu, py); Op o2 = o; o2.w += 2 * width; o2.y1 += width;
    double qu[12], qy[12]; head_pts(o2, qu, qy);
    const double ys = spring_of(o), ys2 = spring_of(o2);
    if (o.head == H_FLAT) { band(mb, w, o.u - o.w / 2 - width, o.u + o.w / 2 + width, o.y1, o.y1 + width, proud, col); }
    else for (int i = 0; i + 1 < np; i++) {
        face(mb, w.W(pu[i], py[i], -proud), w.W(pu[i + 1], py[i + 1], -proud), w.W(qu[i + 1], qy[i + 1] - (ys2 - ys), -proud), w.W(qu[i], qy[i] - (ys2 - ys), -proud), col, w.n);
    }
    if (sides) {
        band(mb, w, o.u - o.w / 2 - width, o.u - o.w / 2, o.y0, ys, proud, col);
        band(mb, w, o.u + o.w / 2, o.u + o.w / 2 + width, o.y0, ys, proud, col);
    }
}
// a small ball (a finial's) about c, in the world's frame
void ball_on(MeshBuilder& mb, V3 c, double r, Col col) {
    const int S = NEAR ? 8 : 5; int v0 = mb.v.n, i0 = mb.io.n;
    auto at = [&](double t, double p) { return c + X * (r * m_sin(t) * m_cos(p)) + Z * (r * m_sin(t) * m_sin(p)) + UP * (-r * m_cos(t)); };
    for (int j = 0; j < 4; j++) for (int k = 0; k < S; k++) {
        double t0 = PI * j / 4, t1 = PI * (j + 1) / 4, p0 = 2 * PI * k / S, p1 = 2 * PI * (k + 1) / S;
        face(mb, at(t0, p0), at(t0, p1), at(t1, p1), at(t1, p0), col, at((t0 + t1) / 2, (p0 + p1) / 2) - c);
    }
    mb.smooth(v0, i0);
}
// the profile of a shaped (Mission) gable, the half from its crest out to its foot: (out from the middle, up), both 0..1
const double GABLE_MISSION[][2] = {{0, 1.0}, {0.12, 0.995}, {0.21, 0.975}, {0.26, 0.94}, {0.27, 0.87}, {0.38, 0.85}, {0.48, 0.78}, {0.55, 0.67},
                                   {0.60, 0.56}, {0.66, 0.50}, {0.76, 0.47}, {0.85, 0.40}, {0.92, 0.28}, {0.97, 0.16}, {1.0, 0.10}, {1.0, 0.0}};
const double GABLE_SCROLL[][2] = {{0, 1.0}, {0.17, 1.0}, {0.2, 0.97}, {0.22, 0.90}, {0.30, 0.89}, {0.40, 0.84}, {0.47, 0.74}, {0.52, 0.62},
                                  {0.58, 0.56}, {0.68, 0.55}, {0.76, 0.50}, {0.83, 0.40}, {0.88, 0.30}, {0.94, 0.24}, {1.0, 0.22}, {1.0, 0.0}};
const double GABLE_ARC[][2] = {{0, 1.0}, {0.2, 0.985}, {0.4, 0.94}, {0.6, 0.86}, {0.8, 0.75}, {0.93, 0.66}, {1.0, 0.62}, {1.0, 0.0}};
const double GABLE_STEP[][2] = {{0, 1.0}, {0.3, 1.0}, {0.3, 0.78}, {0.62, 0.78}, {0.62, 0.52}, {1.0, 0.52}, {1.0, 0.0}};
// A shaped gable standing on the wall w, centred at uc, hw to either side, from yb up to yb + H, T thick: its outline, its
// coping proud along it, a finial on its crest; both its faces (the back is seen over the roof behind it)
void shaped_gable(MeshBuilder& mb, const Wall& w, double uc, double hw, double yb, double H, Col wallc, Col trim, const double (*pr)[2], int npr, double T = 0.5, bool finial = true) {
    double xs[40], hs[40]; int n = 0;
    for (int i = npr - 1; i >= 0; i--) { xs[n] = uc - hw * pr[i][0]; hs[n] = yb + H * pr[i][1]; n++; }
    for (int i = 1; i < npr; i++) { xs[n] = uc + hw * pr[i][0]; hs[n] = yb + H * pr[i][1]; n++; }
    for (int i = 0; i + 1 < n; i++) {
        if (xs[i + 1] - xs[i] < 1e-4) continue;
        V3 p0 = w.W(xs[i], yb, 0), p1 = w.W(xs[i + 1], yb, 0), p2 = w.W(xs[i + 1], hs[i + 1], 0), p3 = w.W(xs[i], hs[i], 0);
        face(mb, p0, p1, p2, p3, wallc, w.n);
        face(mb, w.W(xs[i], yb, T), w.W(xs[i + 1], yb, T), w.W(xs[i + 1], hs[i + 1], T), w.W(xs[i], hs[i], T), scale(wallc, 0.9), w.n * -1.0);
    }
    if (!NEAR) return;
    const double ct = 0.2, cp = 0.1;            // the coping: its height and how far it stands out
    for (int i = 0; i + 1 < n; i++) {
        if (m_abs(xs[i + 1] - xs[i]) < 1e-4 && m_abs(hs[i + 1] - hs[i]) < 1e-4) continue;
        V3 a = w.W(xs[i], hs[i], -cp), b = w.W(xs[i + 1], hs[i + 1], -cp);
        face(mb, a, b, b + UP * ct, a + UP * ct, trim, w.n);
        face(mb, a + UP * ct, b + UP * ct, w.W(xs[i + 1], hs[i + 1] + ct, T + cp), w.W(xs[i], hs[i] + ct, T + cp), scale(trim, 1.05), UP);
        face(mb, w.W(xs[i], hs[i], T + cp), w.W(xs[i + 1], hs[i + 1], T + cp), w.W(xs[i + 1], hs[i + 1] + ct, T + cp), w.W(xs[i], hs[i] + ct, T + cp), scale(trim, 0.9), w.n * -1.0);
    }
    if (finial) {
        V3 c = w.W(uc, yb + H + ct, T / 2);
        face(mb, c + w.h * -0.25 + w.n * 0.25, c + w.h * 0.25 + w.n * 0.25, c + w.h * 0.18 + w.n * 0.18 + UP * 0.7, c + w.h * -0.18 + w.n * 0.18 + UP * 0.7, trim, w.n);
        face(mb, c + w.h * -0.25 - w.n * 0.25, c + w.h * 0.25 - w.n * 0.25, c + w.h * 0.18 - w.n * 0.18 + UP * 0.7, c + w.h * -0.18 - w.n * 0.18 + UP * 0.7, trim, w.n * -1.0);
        face(mb, c + w.h * 0.25 - w.n * 0.25, c + w.h * 0.25 + w.n * 0.25, c + w.h * 0.18 + w.n * 0.18 + UP * 0.7, c + w.h * 0.18 - w.n * 0.18 + UP * 0.7, scale(trim, 0.9), w.h);
        face(mb, c + w.h * -0.25 - w.n * 0.25, c + w.h * -0.25 + w.n * 0.25, c + w.h * -0.18 + w.n * 0.18 + UP * 0.7, c + w.h * -0.18 - w.n * 0.18 + UP * 0.7, scale(trim, 0.9), w.h * -1.0);
        ball_on(mb, c + UP * 0.95, 0.22, trim);
    }
}
// a row of merlons along a wall's top: blocks `bw` wide with gaps between, from y to y + h, T deep
void merlons(MeshBuilder& mb, const Wall& w, double u0, double u1, double y, double h, double bw, double gap, double T, Col col) {
    if (!NEAR) return;
    int n = (int)((u1 - u0 + gap) / (bw + gap)); if (n < 1) return;
    double used = n * bw + (n - 1) * gap, s = u0 + (u1 - u0 - used) / 2;
    for (int i = 0; i < n; i++) {
        double a = s + i * (bw + gap), b = a + bw;
        wq(mb, w, a, y, b, y + h, col);
        face(mb, w.W(a, y + h, 0), w.W(b, y + h, 0), w.W(b, y + h, T), w.W(a, y + h, T), scale(col, 1.05), UP);
        face(mb, w.W(a, y, 0), w.W(a, y + h, 0), w.W(a, y + h, T), w.W(a, y, T), scale(col, 0.85), w.h * -1.0);
        face(mb, w.W(b, y, 0), w.W(b, y + h, 0), w.W(b, y + h, T), w.W(b, y, T), scale(col, 0.85), w.h);
        wq(mb, w, a, y, b, y + h, scale(col, 0.9), T, true);
    }
}
// lettering cut into a wall (or standing just proud of it): a line of capitals centred at uc, its foot at y0
void inscribe(MeshBuilder& mb, const Wall& w, double uc, double y0, const char* text, double height, double th, Col col, double proud = 0.02) {
    if (!NEAR) return;
    const double un = height / 6, gap = 1.6; double W = -gap * un, gw;
    for (const char* p = text; *p; p++) { glyph(*p, gw); W += (gw + gap) * un; }
    double pen = uc - W / 2;
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, gw); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = pen + (g[0] - 'a') / 2.0 * un, gv = y0 + (g[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    face(mb, w.W(pu - eu - hu, pv - ev - hv, -proud), w.W(gu + eu - hu, gv + ev - hv, -proud), w.W(gu + eu + hu, gv + ev + hv, -proud), w.W(pu - eu + hu, pv - ev + hv, -proud), col, w.n);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (gw + gap) * un;
    }
}
// a lamp by a door: a dark bracket and a glass globe that lights at dusk
void wall_lamp(MeshBuilder& mb, const Wall& w, double u, double y) {
    if (!NEAR) return;
    V3 c = w.W(u, y, -0.32);
    face(mb, w.W(u - 0.05, y - 0.35, -0.01), w.W(u + 0.05, y - 0.35, -0.01), w.W(u + 0.05, y - 0.35, -0.32), w.W(u - 0.05, y - 0.35, -0.32), BRONZE, UP);
    face(mb, c + w.h * -0.15 + UP * -0.2, c + w.h * 0.15 + UP * -0.2, c + w.h * 0.15 + UP * 0.25, c + w.h * -0.15 + UP * 0.25, LAMPGLOBE, w.n);
    face(mb, c + w.n * -0.15 + UP * -0.2, c + w.n * 0.15 + UP * -0.2, c + w.n * 0.15 + UP * 0.25, c + w.n * -0.15 + UP * 0.25, LAMPGLOBE, w.h);
}

// ---- roofs ----
// rows of tiles: thin darker strips across a slope from its eaves (e0 to e1) up to its top (t0 to t1), standing off it along n
void courses(MeshBuilder& mb, V3 e0, V3 e1, V3 t0, V3 t1, V3 n, Col col, int rows) {
    if (!NEAR || rows < 1) return;
    for (int k = 1; k <= rows; k++) {
        double f = (double)k / (rows + 1), g = f + 0.18 / (rows + 1);
        V3 a = e0 + (t0 - e0) * f + n * 0.03, b = e1 + (t1 - e1) * f + n * 0.03, c = e1 + (t1 - e1) * g + n * 0.03, d = e0 + (t0 - e0) * g + n * 0.03;
        face(mb, a, b, c, d, col, n);
    }
}
// A hipped roof over a0..a1 by b0..b1 from its eaves at y, rising by `rise` (its ridge along the longer side), its eaves `over`
// out past the walls with a fascia (a gutter) round them and a soffit under them
void hip(MeshBuilder& mb, double a0, double a1, double b0, double b1, double y, double rise, double over, Col tile, Col gutter, double tileRow = 0.9) {
    const double ac = (a0 + a1) / 2, bc = (b0 + b1) / 2, ha = (a1 - a0) / 2, hb = (b1 - b0) / 2;
    const bool alongA = ha >= hb; const double hs = alongA ? hb : ha, slope = rise / hs, ye = y - over * slope;
    const double A0 = a0 - over, A1 = a1 + over, B0 = b0 - over, B1 = b1 + over;
    V3 r0 = alongA ? P(a0 + hs, bc, y + rise) : P(ac, b0 + hs, y + rise), r1 = alongA ? P(a1 - hs, bc, y + rise) : P(ac, b1 - hs, y + rise);
    V3 c00 = P(A0, B0, ye), c10 = P(A1, B0, ye), c11 = P(A1, B1, ye), c01 = P(A0, B1, ye);
    const int rows = (int)(rise / m_max(0.2, slope) / tileRow + 0.5);
    const Col cs = tile, cn = scale(tile, 0.88), ce = scale(tile, 0.95), cw = scale(tile, 0.92), row = scale(tile, 0.78);
    V3 nS = normalize(Z * slope + UP), nN = normalize(Z * -slope + UP), nE = normalize(X * slope + UP), nW = normalize(X * -slope + UP);
    if (alongA) {
        face(mb, c01, c11, r1, r0, cs, nS); courses(mb, c01, c11, r0, r1, nS, row, rows);
        face(mb, c10, c00, r0, r1, cn, nN); courses(mb, c10, c00, r1, r0, nN, row, rows);
        tri(mb, c11, c10, r1, ce, nE); courses(mb, c11, c10, r1, r1, nE, row, rows);
        tri(mb, c00, c01, r0, cw, nW); courses(mb, c00, c01, r0, r0, nW, row, rows);
    } else {
        face(mb, c11, c10, r0, r1, ce, nE); courses(mb, c11, c10, r1, r0, nE, row, rows);
        face(mb, c00, c01, r1, r0, cw, nW); courses(mb, c00, c01, r0, r1, nW, row, rows);
        tri(mb, c01, c11, r1, cs, nS); courses(mb, c01, c11, r1, r1, nS, row, rows);
        tri(mb, c10, c00, r0, cn, nN); courses(mb, c10, c00, r0, r0, nN, row, rows);
    }
    if (over > 0.05) {          // the fascia and the soffit
        const double fh = 0.22;
        face(mb, c01, c11, c11 + UP * -fh, c01 + UP * -fh, gutter, Z); face(mb, c10, c00, c00 + UP * -fh, c10 + UP * -fh, scale(gutter, 0.9), Z * -1.0);
        face(mb, c11, c10, c10 + UP * -fh, c11 + UP * -fh, scale(gutter, 0.95), X); face(mb, c00, c01, c01 + UP * -fh, c00 + UP * -fh, scale(gutter, 0.93), X * -1.0);
        const Col so = scale(tile, 0.5);
        face(mb, P(a0, b1, ye - fh), P(a1, b1, ye - fh), c11 + UP * -fh, c01 + UP * -fh, so, UP * -1.0);
        face(mb, P(a1, b0, ye - fh), P(a0, b0, ye - fh), c00 + UP * -fh, c10 + UP * -fh, so, UP * -1.0);
        face(mb, P(a1, b1, ye - fh), P(a1, b0, ye - fh), c10 + UP * -fh, c11 + UP * -fh, so, UP * -1.0);
        face(mb, P(a0, b0, ye - fh), P(a0, b1, ye - fh), c01 + UP * -fh, c00 + UP * -fh, so, UP * -1.0);
        if (NEAR) {             // the ridge and hips capped
            face(mb, r0 + UP * 0.12 + Z * 0.12, r1 + UP * 0.12 + Z * 0.12, r1 + UP * 0.12 - Z * 0.12, r0 + UP * 0.12 - Z * 0.12, scale(tile, 0.82), UP);
        }
    }
}
// A gabled roof over a0..a1 by b0..b1, its ridge along a (or along b), from its eaves at y rising by `rise`, the eaves `over` out
// and the verges `verge` out past the gable ends; the gable ends' triangles of wall (unless parapets stand there)
void gabled(MeshBuilder& mb, double a0, double a1, double b0, double b1, double y, double rise, double over, double verge, bool alongA, Col tile, Col wallc, Col gutter, bool ends = true) {
    if (alongA) {
        const double bc = (b0 + b1) / 2, hb = (b1 - b0) / 2, slope = rise / hb, ye = y - over * slope;
        V3 e0 = P(a0 - verge, b1 + over, ye), e1 = P(a1 + verge, b1 + over, ye), r0 = P(a0 - verge, bc, y + rise), r1 = P(a1 + verge, bc, y + rise);
        V3 f0 = P(a0 - verge, b0 - over, ye), f1 = P(a1 + verge, b0 - over, ye);
        V3 nS = normalize(Z * slope + UP), nN = normalize(Z * -slope + UP);
        face(mb, e0, e1, r1, r0, tile, nS); courses(mb, e0, e1, r0, r1, nS, scale(tile, 0.78), (int)(rise / slope / 0.9));
        face(mb, f1, f0, r0, r1, scale(tile, 0.88), nN); courses(mb, f1, f0, r1, r0, nN, scale(tile, 0.7), (int)(rise / slope / 0.9));
        if (over > 0.05) { face(mb, e0, e1, e1 + UP * -0.2, e0 + UP * -0.2, gutter, Z); face(mb, f1, f0, f0 + UP * -0.2, f1 + UP * -0.2, gutter, Z * -1.0); }
        if (ends) { tri(mb, P(a0, b0, y), P(a0, b1, y), P(a0, bc, y + rise), scale(wallc, 0.95), X * -1.0); tri(mb, P(a1, b0, y), P(a1, b1, y), P(a1, bc, y + rise), wallc, X); }
    } else {
        const double ac = (a0 + a1) / 2, ha = (a1 - a0) / 2, slope = rise / ha, ye = y - over * slope;
        V3 e0 = P(a1 + over, b0 - verge, ye), e1 = P(a1 + over, b1 + verge, ye), r0 = P(ac, b0 - verge, y + rise), r1 = P(ac, b1 + verge, y + rise);
        V3 f0 = P(a0 - over, b0 - verge, ye), f1 = P(a0 - over, b1 + verge, ye);
        V3 nE = normalize(X * slope + UP), nW = normalize(X * -slope + UP);
        face(mb, e1, e0, r0, r1, tile, nE); courses(mb, e1, e0, r1, r0, nE, scale(tile, 0.78), (int)(rise / slope / 0.9));
        face(mb, f0, f1, r1, r0, scale(tile, 0.88), nW); courses(mb, f0, f1, r0, r1, nW, scale(tile, 0.7), (int)(rise / slope / 0.9));
        if (over > 0.05) { face(mb, e1, e0, e0 + UP * -0.2, e1 + UP * -0.2, gutter, X); face(mb, f0, f1, f1 + UP * -0.2, f0 + UP * -0.2, gutter, X * -1.0); }
        if (ends) { tri(mb, P(a0, b0, y), P(a1, b0, y), P(ac, b0, y + rise), scale(wallc, 0.93), Z * -1.0); tri(mb, P(a0, b1, y), P(a1, b1, y), P(ac, b1, y + rise), wallc, Z); }
    }
}
// a parapet's inside along a wall, from the roof's deck at y up h, T thick, and its cap
void parapet(MeshBuilder& mb, const Wall& w, double u0, double u1, double y, double h, double T, Col wallc, Col cap) {
    wq(mb, w, u0, y, u1, y + h, scale(wallc, 0.84), T, true);
    face(mb, w.W(u0, y + h, NEAR ? -0.07 : 0), w.W(u1, y + h, NEAR ? -0.07 : 0), w.W(u1, y + h, T), w.W(u0, y + h, T), cap, UP);
}
// a deck: a flat roof's top between four corners of the plan
void deck(MeshBuilder& mb, double a0, double a1, double b0, double b1, double y) { face(mb, P(a0, b0, y), P(a1, b0, y), P(a1, b1, y), P(a0, b1, y), TAR, UP); }

// ---- Mundelein College (1930-31; Nairne W. Fisher, with Joseph W. McCarthy) ----
// Fourteen storeys of grey Indiana limestone, 198 ft to the top of a metal hip roof, stepping back above the seventh and the
// tenth floors; the middle of the south front sunk between its flanks and rising highest, slender piers running up it between
// pairs of windows; the archangels Jophiel and Uriel on fluted columns either side of the doors; a notched parapet round the
// top; behind, a wing of four storeys (the gymnasium and pool to the north-west, the auditorium to the north-east) with an
// exercise deck on its roof, the west door in a notch under a rounded canopy, the east door through a loggia.
// (The Commission on Chicago Landmarks' report, 2006; photographs of the 1930s and of today.)
// One of the archangels: a fluted column rising into a robed figure, wings spread behind it and a halo; Jophiel lifts a torch
// and holds the world, Uriel points up and holds a book. `side` is the side the raised arm is on (+1: towards +a)
void angel(MeshBuilder& mb, double a, double b, double side, bool torch, Col stone) {
    const Col S = scale(stone, 1.04); const int F = NEAR ? 16 : 8;
    box(mb, a - 0.85, a + 0.85, b - 0.85, b + 0.85, FY, 0.45, scale(stone, 0.95), S);
    for (int k = 0; k < F; k++) {             // the fluted column
        V3 p = ringp(a, b, 0.64, F, k, 0.45), q = ringp(a, b, 0.64, F, k + 1, 0.45); V3 out = (p + q) * 0.5 - P(a, b, 0.45);
        face(mb, p, q, ringp(a, b, 0.64, F, k + 1, 4.3), ringp(a, b, 0.64, F, k, 4.3), scale(S, k & 1 ? 0.88 : 1.0), out);
    }
    const double rr[] = {0.64, 0.7, 0.64, 0.54, 0.6, 0.62, 0.28, 0.0}, yy[] = {4.3, 5.4, 6.7, 7.6, 8.05, 8.3, 8.5, 8.55};
    lathe(mb, a, b, rr, yy, 8, F, S);
    ball(mb, a, b + 0.05, 8.92, 0.31, F, S);
    if (!NEAR) return;
    // the halo behind the head, and the wings behind the shoulders (towards the wall, -b)
    for (int k = 0; k < 12; k++) {
        double t0 = 2 * PI * k / 12, t1 = 2 * PI * (k + 1) / 12;
        tri(mb, P(a, b - 0.32, 8.95), P(a + 0.6 * m_cos(t0), b - 0.32, 8.95 + 0.6 * m_sin(t0)), P(a + 0.6 * m_cos(t1), b - 0.32, 8.95 + 0.6 * m_sin(t1)), scale(S, 0.95), Z);
    }
    for (int sd = -1; sd <= 1; sd += 2) {
        face(mb, P(a + sd * 0.3, b - 0.45, 6.2), P(a + sd * 1.05, b - 0.5, 7.0), P(a + sd * 1.15, b - 0.5, 9.9), P(a + sd * 0.35, b - 0.45, 8.6), scale(S, 0.92), Z);
        for (int f = 0; f < 4; f++) {          // the feathers' edges
            double t = 0.2 + 0.2 * f;
            face(mb, P(a + sd * (0.3 + 0.75 * t), b - 0.42, 6.2 + 0.8 * t), P(a + sd * (0.3 + 0.75 * t + 0.06), b - 0.42, 6.2 + 0.8 * t),
                 P(a + sd * (0.35 + 0.8 * t + 0.06), b - 0.42, 8.6 + 1.3 * t), P(a + sd * (0.35 + 0.8 * t), b - 0.42, 8.6 + 1.3 * t), scale(S, 0.8), Z);
        }
    }
    // the raised arm, and what it holds up; the other hand's book or globe
    const double ax = a + side * 0.48;
    face(mb, P(ax - 0.11, b + 0.12, 8.1), P(ax + 0.11, b + 0.12, 8.1), P(ax + side * 0.12 + 0.09, b + 0.12, 10.1), P(ax + side * 0.12 - 0.09, b + 0.12, 10.1), S, Z);
    face(mb, P(ax - 0.11, b - 0.1, 8.1), P(ax - 0.11, b + 0.12, 8.1), P(ax + side * 0.12 - 0.09, b + 0.12, 10.1), P(ax + side * 0.12 - 0.09, b - 0.1, 10.1), scale(S, 0.9), X * -1.0);
    face(mb, P(ax + 0.11, b - 0.1, 8.1), P(ax + 0.11, b + 0.12, 8.1), P(ax + side * 0.12 + 0.09, b + 0.12, 10.1), P(ax + side * 0.12 + 0.09, b - 0.1, 10.1), scale(S, 0.9), X);
    if (torch) {
        const double tx = ax + side * 0.12, rr2[] = {0.09, 0.14, 0.2, 0.12, 0.0}, yy2[] = {10.0, 10.25, 10.5, 10.85, 11.15};
        lathe(mb, tx, b + 0.01, rr2, yy2, 5, 8, S);
        ball(mb, a - side * 0.5, b + 0.42, 7.35, 0.3, 10, S);                    // the world
    } else box(mb, a - side * 0.72, a - side * 0.18, b + 0.25, b + 0.42, 6.9, 7.75, scale(S, 0.96), S);     // the book
}
void mundelein(MeshBuilder& mb, const SkyCampus& s) {
    const Col ST = c3(s.wall), TR = c3(s.trim), ROOF = c3(s.roof), SASH = rgb(0.25, 0.40, 0.31), SILL = scale(ST, 1.05);
    const double GF = 5.2, FH = 3.75;
    auto fy = [&](int k) { return k <= 1 ? 0.0 : GF + (k - 2) * FH; };       // the floor of storey k (the ground floor is 1)
    const double A0 = -26.2, A1 = 26.6, B1 = 31.2, B0 = 12.0;               // the slab of seven storeys along Sheridan Road
    const double A20 = -16.5, A21 = 16.9, B20 = 15.5;                        // the tenth floor's
    const double A30 = -10.2, A31 = 10.6, B30 = 18.5;                        // the fourteenth's
    const double RA0 = -6.3, RA1 = 6.7, RB = 30.3;                          // the sunk middle of the front
    const double Y1 = fy(8), Y2 = fy(11), Y3 = fy(15), P1 = Y1 + 1.3, P2 = Y2 + 1.25, P3 = Y3 + 1.3, PM = P3 + 0.7;
    const double WB0 = -31.2, WH = 15.6, WP = WH + 1.0, NA = -22.0, NB = -0.5;     // the wing behind; the west door's notch
    static Op ops[800]; int n = 0;
    // a column of windows, one or a pair, on storeys kA to kB (the sisters lived on the ninth to the fourteenth)
    auto col = [&](double u, bool pair, int kA, int kB, int salt) {
        for (int k = kA; k <= kB && n < 790; k++) {
            const double y0 = fy(k) + 0.95, y1 = fy(k) + 3.0, share = k >= 9 ? 0.55 : 0.2;
            if (pair) for (int j = 0; j < 2; j++) ops[n++] = win(u + (j ? 0.62 : -0.62), 1.02, y0, y1, glass(salt + k * 7, (int)(u * 10) + j, share), 1, 2, H_FLAT, 0.24);
            else ops[n++] = win(u, 1.12, y0, y1, glass(salt + k * 7, (int)(u * 10), share), 1, 2, H_FLAT, 0.24);
        }
    };
    auto grille = [&](double u, int salt) { ops[n++] = Op{u, 1.6, 0.9, 4.3, H_FLAT, K_GRILLE, 2, 3, glass(salt, (int)(u * 10), 0.2), 0.25}; };
    // ---- the front, to the south ----
    {
        const Wall w = wS(A0, A1, B1); n = 0; auto U = [&](double a) { return a - A0; };
        const double wing[3] = {-24.58, -21.35, -18.12}, wing2[3] = {18.52, 21.75, 24.98}, mid[2] = {-14.93, -11.78}, mid2[2] = {12.18, 15.33};
        for (int i = 0; i < 3; i++) { col(U(wing[i]), false, 2, 7, 11); col(U(wing2[i]), false, 2, 7, 13); }
        for (int i = 0; i < 2; i++) { col(U(mid[i]), false, 2, 10, 17); col(U(mid2[i]), false, 2, 10, 19); }
        col(U(-8.25), false, 2, 14, 23); col(U(8.65), false, 2, 14, 29);
        const double gw[6] = {-23.8, -18.9, -13.35, 13.75, 19.3, 24.2};
        for (int i = 0; i < 6; i++) grille(U(gw[i]), 31);
        facade(mb, w, U(A0), U(A20), FY, P1, ops, n, ST, SASH, SILL);
        facade(mb, w, U(A20), U(A30), FY, P2, ops, n, ST, SASH, SILL);
        facade(mb, w, U(A30), U(RA0), FY, P3, ops, n, ST, SASH, SILL);
        facade(mb, w, U(RA1), U(A31), FY, P3, ops, n, ST, SASH, SILL);
        facade(mb, w, U(A31), U(A21), FY, P2, ops, n, ST, SASH, SILL);
        facade(mb, w, U(A21), U(A1), FY, P1, ops, n, ST, SASH, SILL);
        if (NEAR) {
            band(mb, w, U(A0), U(RA0), GF - 0.75, GF - 0.1, 0.12, TR);                 // the carved frieze over the ground floor
            band(mb, w, U(RA1), U(A1), GF - 0.75, GF - 0.1, 0.12, TR);
            for (double a = A0 + 0.4; a < A1 - 0.3; a += 0.8) if (a < RA0 - 0.3 || a > RA1 + 0.3)
                wt(mb, w, U(a), GF - 0.72, U(a + 0.4), GF - 0.13, U(a + 0.8), GF - 0.72, scale(TR, 0.82), -0.125);
            band(mb, w, U(A0), U(A20), P1 - 0.9, P1 - 0.45, 0.08, TR); band(mb, w, U(A21), U(A1), P1 - 0.9, P1 - 0.45, 0.08, TR);
            band(mb, w, U(A20), U(A30), P2 - 0.9, P2 - 0.45, 0.08, TR); band(mb, w, U(A31), U(A21), P2 - 0.9, P2 - 0.45, 0.08, TR);
            wall_lamp(mb, w, U(RA0) - 2.6, 3.2); wall_lamp(mb, w, U(RA1) + 2.6, 3.2);
        }
    }
    // the sunk middle: three pairs of windows a storey between four piers, the three doors with grilles over them, a cross
    // carved at the top (the one Uriel points to)
    {
        const Wall w = wS(RA0, RA1, RB); n = 0; auto U = [&](double a) { return a - RA0; };
        const double pr[3] = {-4.13, 0.2, 4.53};
        for (int i = 0; i < 3; i++) col(U(pr[i]), true, 2, 14, 37 + i);
        for (int i = 0; i < 3; i++) {
            ops[n++] = Op{U(pr[i]), 2.3, 0.35, 3.15, H_FLAT, K_DOOR, 2, 1, BRONZE, 0.45};
            ops[n++] = Op{U(pr[i]), 2.3, 3.35, 4.75, H_FLAT, K_GRILLE, 3, 2, glass(41, i, 0.6), 0.45};
        }
        facade(mb, w, 0, RA1 - RA0, FY, PM, ops, n, ST, SASH, SILL);
        const Wall l = wall(RA0, B1, RA0, RB), r = wall(RA1, RB, RA1, B1);
        wq(mb, l, 0, FY, B1 - RB, PM, scale(ST, 0.9)); wq(mb, r, 0, FY, B1 - RB, PM, scale(ST, 0.9));
        face(mb, P(RA0, RB, PM), P(RA1, RB, PM), P(RA1, B1, PM), P(RA0, B1, PM), scale(TR, 1.02), UP);
        if (NEAR) {
            const double piers[4] = {RA0 + 0.25, RA0 + 13.0 / 3, RA0 + 26.0 / 3, RA1 - 0.25};
            for (int i = 0; i < 4; i++) band(mb, w, U(piers[i]) - 0.24, U(piers[i]) + 0.24, GF, PM, 0.42, ST);
            for (int i = 0; i < 3; i++) for (int k = 2; k < 14; k++)          // the spandrels between the storeys' windows
                wq(mb, w, U(pr[i]) - 1.2, fy(k) + 3.12, U(pr[i]) + 1.2, fy(k + 1) + 0.83, scale(TR, 0.94), -0.02);
            band(mb, w, U(0.2) - 0.22, U(0.2) + 0.22, PM - 3.2, PM - 0.4, 0.12, TR);         // the cross
            band(mb, w, U(0.2) - 0.95, U(0.2) + 0.95, PM - 1.55, PM - 1.15, 0.12, TR);
            band(mb, w, 0.2, RA1 - RA0 - 0.2, 4.95, 5.25, 0.3, TR);                         // the lintel over the doors
        }
        angel(mb, RA0 - 1.05, B1 + 0.85, 1, true, ST);             // Jophiel, to the west
        angel(mb, RA1 + 1.05, B1 + 0.85, -1, false, ST);           // Uriel, to the east
    }
    // ---- the slab's ends and its back over the wing ----
    {
        n = 0; Wall w = wE(A1, B0, B1);
        for (int i = 0; i < 5; i++) col(1.9 + 3.84 * i, false, 2, 7, 50);
        grille(3.0, 51); grille(7.2, 51);
        ops[n++] = Op{12.6, 3.0, 0.4, 5.0, H_CHAMFER, K_VOID, 1, 1, VOID, 2.6};      // the loggia before the east door
        ops[n++] = Op{16.8, 3.0, 0.4, 5.0, H_CHAMFER, K_VOID, 1, 1, VOID, 2.6};
        facade(mb, w, 0, B1 - B0, FY, P1, ops, n, ST, SASH, SILL);
        if (NEAR) { band(mb, w, 0, B1 - B0, GF - 0.75, GF - 0.1, 0.12, TR); band(mb, w, 0, B1 - B0, P1 - 0.9, P1 - 0.45, 0.08, TR); }
        n = 0; w = wW(A0, B0, B1);
        for (int i = 0; i < 5; i++) col(1.9 + 3.84 * i, false, 2, 7, 53);
        grille(5.0, 54); grille(14.0, 54);
        facade(mb, w, 0, B1 - B0, FY, P1, ops, n, ST, SASH, SILL);
        if (NEAR) { band(mb, w, 0, B1 - B0, GF - 0.75, GF - 0.1, 0.12, TR); band(mb, w, 0, B1 - B0, P1 - 0.9, P1 - 0.45, 0.08, TR); }
        n = 0; w = wN(A0, A1, B0);                                   // (u = A1 - a)
        for (int i = 0; i < 13; i++) col(2.0 + 4.06 * i, false, 5, 7, 57);
        col(A1 - (A0 + NA) / 2, false, 1, 4, 58);
        facade(mb, w, 0, A1 - NA, WH, P1, ops, n, ST, SASH, SILL);
        facade(mb, w, A1 - NA, A1 - A0, FY, P1, ops, n, ST, SASH, SILL);
    }
    // ---- the setbacks: the tenth floor's and the fourteenth's sides, their parapets and the roofs ----
    {
        n = 0; Wall w = wE(A21, B20, B1);
        for (int i = 0; i < 4; i++) col(2.0 + 3.9 * i, false, 8, 10, 60);
        facade(mb, w, 0, B1 - B20, Y1, P2, ops, n, ST, SASH, SILL);
        n = 0; w = wW(A20, B20, B1);
        for (int i = 0; i < 4; i++) col(2.0 + 3.9 * i, false, 8, 10, 61);
        facade(mb, w, 0, B1 - B20, Y1, P2, ops, n, ST, SASH, SILL);
        n = 0; w = wN(A20, A21, B20);
        for (int i = 0; i < 9; i++) col(1.9 + 3.7 * i, false, 8, 10, 62);
        facade(mb, w, 0, A21 - A20, Y1, P2, ops, n, ST, SASH, SILL);
        n = 0; w = wE(A31, B30, B1);
        for (int i = 0; i < 3; i++) col(2.1 + 4.25 * i, false, 11, 14, 63);
        facade(mb, w, 0, B1 - B30, Y2, P3, ops, n, ST, SASH, SILL);
        n = 0; w = wW(A30, B30, B1);
        for (int i = 0; i < 3; i++) col(2.1 + 4.25 * i, false, 11, 14, 64);
        facade(mb, w, 0, B1 - B30, Y2, P3, ops, n, ST, SASH, SILL);
        n = 0; w = wN(A30, A31, B30);
        for (int i = 0; i < 5; i++) col(2.1 + 4.15 * i, false, 11, 14, 65);
        facade(mb, w, 0, A31 - A30, Y2, P3, ops, n, ST, SASH, SILL);
        if (NEAR) {
            band(mb, wE(A21, B20, B1), 0, B1 - B20, P2 - 0.9, P2 - 0.45, 0.08, TR); band(mb, wW(A20, B20, B1), 0, B1 - B20, P2 - 0.9, P2 - 0.45, 0.08, TR);
            band(mb, wN(A20, A21, B20), 0, A21 - A20, P2 - 0.9, P2 - 0.45, 0.08, TR); band(mb, wN(A0, A1, B0), 0, A1 - A0, P1 - 0.9, P1 - 0.45, 0.08, TR);
        }
        // the roofs: the decks and the parapets' insides
        deck(mb, A0, A1, B0, B1, Y1); deck(mb, A20, A21, B20, B1, Y2); deck(mb, A30, A31, B30, B1, Y3);
        const double T = 0.35;
        parapet(mb, wS(A0, A20, B1), 0, A20 - A0, Y1, P1 - Y1, T, ST, TR); parapet(mb, wS(A21, A1, B1), 0, A1 - A21, Y1, P1 - Y1, T, ST, TR);
        parapet(mb, wE(A1, B0, B1), 0, B1 - B0, Y1, P1 - Y1, T, ST, TR); parapet(mb, wW(A0, B0, B1), 0, B1 - B0, Y1, P1 - Y1, T, ST, TR);
        parapet(mb, wN(A0, A1, B0), 0, A1 - A0, Y1, P1 - Y1, T, ST, TR);
        parapet(mb, wS(A20, A30, B1), 0, A30 - A20, Y2, P2 - Y2, T, ST, TR); parapet(mb, wS(A31, A21, B1), 0, A21 - A31, Y2, P2 - Y2, T, ST, TR);
        parapet(mb, wE(A21, B20, B1), 0, B1 - B20, Y2, P2 - Y2, T, ST, TR); parapet(mb, wW(A20, B20, B1), 0, B1 - B20, Y2, P2 - Y2, T, ST, TR);
        parapet(mb, wN(A20, A21, B20), 0, A21 - A20, Y2, P2 - Y2, T, ST, TR);
        parapet(mb, wE(A31, B30, B1), 0, B1 - B30, Y3, P3 - Y3, T, ST, TR); parapet(mb, wW(A30, B30, B1), 0, B1 - B30, Y3, P3 - Y3, T, ST, TR);
        parapet(mb, wN(A30, A31, B30), 0, A31 - A30, Y3, P3 - Y3, T, ST, TR);
        parapet(mb, wS(A30, RA0, B1), 0, RA0 - A30, Y3, P3 - Y3, T, ST, TR); parapet(mb, wS(RA1, A31, B1), 0, A31 - RA1, Y3, P3 - Y3, T, ST, TR);
        // the notched parapet round the top
        merlons(mb, wE(A31, B30, B1), 0, B1 - B30, P3, 0.7, 0.55, 0.62, T, ST); merlons(mb, wW(A30, B30, B1), 0, B1 - B30, P3, 0.7, 0.55, 0.62, T, ST);
        merlons(mb, wN(A30, A31, B30), 0, A31 - A30, P3, 0.7, 0.55, 0.62, T, ST);
        merlons(mb, wS(A30, RA0, B1), 0, RA0 - A30, P3, 0.7, 0.55, 0.62, T, ST); merlons(mb, wS(RA1, A31, B1), 0, A31 - RA1, P3, 0.7, 0.55, 0.62, T, ST);
        // the metal hip roof over the top, and a chimney
        hip(mb, A30 + 0.6, A31 - 0.6, B30 + 0.6, B1 - 0.6, Y3 + 0.75, 60.4 - (Y3 + 0.75), 0, ROOF, ROOF, 0.6);
        box(mb, -7.6, -6.4, 21.4, 22.6, Y3, 59.6, scale(ST, 0.9), TAR); smoke_from(P(-7.0, 22.0, 59.6), 0.50, SMOKE_BOILER);
    }
    // ---- the wing behind: the gymnasium and the pool, the auditorium, the deck over them; the west door in its notch ----
    {
        n = 0; Wall w = wW(A0, WB0, NB);                          // (u = b - WB0)
        for (int i = 0; i < 6; i++) {
            const double u = 2.6 + 5.1 * i;
            ops[n++] = win(u, 1.9, 6.6, 13.6, glass(70, i, 0.25), 3, 4, H_FLAT, 0.25);
            ops[n++] = win(u, 1.4, 1.4, 4.0, glass(71, i, 0.12), 2, 2, H_FLAT, 0.22);
        }
        facade(mb, w, 0, NB - WB0, FY, WP, ops, n, ST, SASH, SILL);
        if (NEAR) band(mb, w, 0, NB - WB0, GF - 0.75, GF - 0.1, 0.12, TR);
        n = 0; w = wS(A0, NA, NB);
        ops[n++] = win(2.1, 1.3, 6.6, 13.6, glass(72, 0, 0.2), 2, 4, H_FLAT, 0.25);
        facade(mb, w, 0, NA - A0, FY, WP, ops, n, ST, SASH, SILL);
        n = 0; w = wW(NA, NB, B0);                                 // the notch's back, with the west door
        ops[n++] = Op{6.2, 2.4, 0.3, 3.3, H_FLAT, K_DOOR, 2, 1, BRONZE, 0.3};
        ops[n++] = Op{6.2, 2.4, 3.5, 4.6, H_FLAT, K_GRILLE, 3, 1, glass(73, 0, 0.6), 0.3};
        for (int k = 2; k <= 4; k++) for (int i = 0; i < 3; i++) ops[n++] = win(2.2 + 4.0 * i, 1.12, fy(k) + 0.95, fy(k) + 3.0, glass(74 + k, i, 0.2), 1, 2, H_FLAT, 0.24);
        facade(mb, w, 0, B0 - NB, FY, WP, ops, n, ST, SASH, SILL);
        if (NEAR) {                                                 // the canopy, its corners rounded, and lamps
            const double cu0 = 3.6, cu1 = 8.8, cy = 4.85, cd = 2.4; const int K = 6;
            V3 pts[2 * K + 2]; int np = 0;
            for (int i = 0; i <= K; i++) { double t = PI / 2 * i / K; pts[np++] = w.W(cu0 + 0.9 - 0.9 * m_cos(t), cy, -(cd - 0.9 + 0.9 * m_sin(t))); }
            for (int i = K; i >= 0; i--) { double t = PI / 2 * i / K; pts[np++] = w.W(cu1 - 0.9 + 0.9 * m_cos(t), cy, -(cd - 0.9 + 0.9 * m_sin(t))); }
            V3 c0 = w.W(cu0, cy, 0), c1 = w.W(cu1, cy, 0);
            for (int i = 0; i + 1 < np; i++) {
                tri(mb, (c0 + c1) * 0.5, pts[i], pts[i + 1], scale(ST, 1.05), UP);
                face(mb, pts[i], pts[i + 1], pts[i + 1] + UP * 0.35, pts[i] + UP * 0.35, scale(TR, 0.95), pts[i] - (c0 + c1) * 0.5);
            }
            tri(mb, (c0 + c1) * 0.5, c0, pts[0], scale(ST, 1.05), UP); tri(mb, (c0 + c1) * 0.5, pts[np - 1], c1, scale(ST, 1.05), UP);
            for (int sd = 0; sd < 2; sd++) {                         // the lamps shaped like set-back skyscrapers
                const double u = sd ? 9.6 : 2.8;
                face(mb, w.W(u - 0.18, 2.0, -0.2), w.W(u + 0.18, 2.0, -0.2), w.W(u + 0.12, 2.9, -0.2), w.W(u - 0.12, 2.9, -0.2), LAMPGLOBE, w.n);
                face(mb, w.W(u - 0.1, 2.9, -0.2), w.W(u + 0.1, 2.9, -0.2), w.W(u + 0.05, 3.3, -0.2), w.W(u - 0.05, 3.3, -0.2), BRONZE, w.n);
            }
        }
        n = 0; w = wN(A0, A1, WB0);                                // (u = A1 - a)
        for (int i = 0; i < 11; i++) {
            const double u = 2.6 + 4.75 * i;
            ops[n++] = win(u, 1.3, 1.4, 4.0, glass(80, i, 0.12), 2, 2, H_FLAT, 0.22);
            for (int k = 0; k < 3; k++) ops[n++] = win(u, 1.12, 6.2 + 3.4 * k, 8.2 + 3.4 * k, glass(81 + k, i, 0.15), 1, 2, H_FLAT, 0.22);
        }
        facade(mb, w, 0, A1 - A0, FY, WP, ops, n, ST, SASH, SILL);
        n = 0; w = wE(A1, WB0, B0);                                // the auditorium (u = B0 - b)
        for (int i = 0; i < 5; i++) {
            const double u = 6.0 + 7.4 * i;
            ops[n++] = win(u, 1.8, 6.0, 13.4, glass(85, i, 0.1), 2, 5, H_FLAT, 0.25);
            ops[n++] = win(u, 1.3, 1.4, 4.0, glass(86, i, 0.1), 2, 2, H_FLAT, 0.22);
        }
        facade(mb, w, 0, B0 - WB0, FY, WP, ops, n, ST, SASH, SILL);
        if (NEAR) { band(mb, w, 0, B0 - WB0, GF - 0.75, GF - 0.1, 0.12, TR); band(mb, wN(A0, A1, WB0), 0, A1 - A0, GF - 0.75, GF - 0.1, 0.12, TR); }
        deck(mb, A0, A1, WB0, NB, WH); deck(mb, NA, A1, NB, B0, WH);
        const double T = 0.35;
        parapet(mb, wW(A0, WB0, NB), 0, NB - WB0, WH, WP - WH, T, ST, TR); parapet(mb, wN(A0, A1, WB0), 0, A1 - A0, WH, WP - WH, T, ST, TR);
        parapet(mb, wE(A1, WB0, B0), 0, B0 - WB0, WH, WP - WH, T, ST, TR); parapet(mb, wS(A0, NA, NB), 0, NA - A0, WH, WP - WH, T, ST, TR);
        parapet(mb, wW(NA, NB, B0), 0, B0 - NB, WH, WP - WH, T, ST, TR);
    }
}

// ---- Cudahy Science Hall (1910-12; Paul V. Hyland) ----
// Three storeys of dark red-brown brick on a basement of rusticated grey stone, trimmed with buff stone, under red tile roofs:
// a long middle block, wings across its ends with shaped (Mission) gables east and west, a pavilion with a stepped parapet in
// the middle of the back; in the middle of the front, over the round-arched door, the observatory tower: a square stage over
// the roofs with three arched windows a face under curved parapets, a round drum and a copper dome (the telescope was never
// installed). (Loyola's archives; photographs of today, the dome green copper as before its recent renewal.)
void cudahy_science(MeshBuilder& mb, const SkyCampus& s) {
    const Col BR = c3(s.wall), TR = c3(s.trim), TILE = c3(s.roof), BASE = rgb(0.67, 0.65, 0.60), SASH = rgb(0.14, 0.16, 0.14), DOME = rgb(0.45, 0.64, 0.56);
    const double YB = 2.6, FH = 4.3, YC = YB + 3 * FH, RIDGE = YC + 5.2;   // the basement's top, the storeys, the cornice, the ridges
    const double MA0 = -8.5, MA1 = 11.3, MB0 = -13.5, MB1 = 12.8;         // the middle block
    const double SA0 = -13.2, SB0 = 12.8, SB1 = 22.2;                     // the south wing (to MA1)
    const double NA0 = -13.0, NB0 = -22.2, NB1 = -13.5;                   // the north wing
    const double PA = -9.8, PB0 = -7.9, PB1 = 7.0;                        // the pavilion at the back
    const double TA0 = 3.1, TA1 = 13.2, TB0 = -5.4, TB1 = 4.7, TY = 22.6; // the tower, its square stage's top
    static Op ops[300]; int n = 0;
    // the storeys' windows: k 0 to 2 over the basement, flat-headed, and small ones in the basement
    auto storey = [&](double u, double w, int k, int salt) { const double y0 = YB + k * FH + 0.95; ops[n++] = win(u, w, y0, y0 + 2.55, glass(salt + k, (int)(u * 10), 0.18), 2, 2, H_FLAT, 0.2); };
    auto base_win = [&](double u, int salt) { ops[n++] = win(u, 1.0, 0.6, 1.8, glass(salt, (int)(u * 10), 0.05), 2, 1, H_FLAT, 0.25); };
    // a wall: the basement in stone, the storeys in brick; its windows at the columns given, on storeys kA..kB
    auto walls = [&](const Wall& w, double u0, double u1, const double* us, int nu, int kA, int kB, double top, int salt, bool baseWins) {
        n = 0;
        for (int i = 0; i < nu; i++) { for (int k = kA; k <= kB; k++) storey(us[i], 1.15, k, salt); if (baseWins) base_win(us[i], salt + 9); }
        facade(mb, w, u0, u1, FY, YB, ops, n, BASE, SASH, Col{0, 0, 0, 0});
        facade(mb, w, u0, u1, YB, top, ops, n, BR, SASH, TR);
        if (NEAR) {
            band(mb, w, u0, u1, YB - 0.3, YB + 0.05, 0.12, TR);                          // the water table
            for (int k = 1; k <= 2; k++) band(mb, w, u0, u1, YB + k * FH + 0.78, YB + k * FH + 0.95, 0.07, TR);     // the sill courses
            for (double y = 0.35; y < YB - 0.4; y += 0.55) wq(mb, w, u0, y, u1, y + 0.05, scale(BASE, 0.78), -0.005);     // rustication
            for (int i = 0; i < nu; i++) for (int k = kA; k <= kB; k++) {                 // stone lintels
                const double y1 = YB + k * FH + 3.5; band(mb, w, us[i] - 0.75, us[i] + 0.75, y1, y1 + 0.28, 0.05, TR);
            }
        }
    };
    const double e3[3] = {1.4, 4.05, 6.7}, two[2] = {2.1, 6.9}, four[4] = {2.2, 5.7, 9.2, 12.7}, six[6] = {2.0, 6.1, 10.2, 14.3, 18.4, 22.5}, one[1] = {2.35};
    // ---- the middle block ----
    walls(wE(MA1, TB1, MB1), 0, MB1 - TB1, e3, 3, 0, 2, YC, 101, true);
    walls(wE(MA1, MB0, TB0), 0, TB0 - MB0, e3, 3, 0, 2, YC, 103, true);
    walls(wW(MA0, MB0, PB0), 0, PB0 - MB0, two, 2, 0, 2, YC, 105, true);
    walls(wW(MA0, PB1, MB1), 0, MB1 - PB1, two, 2, 0, 2, YC, 107, true);
    // the pavilion at the back: four windows a storey, its stepped parapet over the cornice
    walls(wW(PA, PB0, PB1), 0, PB1 - PB0, four, 4, 0, 2, YC, 109, true);
    walls(wS(PA, MA0, PB1), 0, MA0 - PA, nullptr, 0, 0, 0, YC, 111, false);
    walls(wN(PA, MA0, PB0), 0, MA0 - PA, nullptr, 0, 0, 0, YC, 112, false);
    shaped_gable(mb, wW(PA, PB0, PB1), (PB1 - PB0) / 2, (PB1 - PB0) / 2 - 1.2, YC, 4.0, BR, TR, GABLE_STEP, 7, 0.5, false);
    // ---- the wings across the ends: shaped gables east and west, six windows a storey along their ends ----
    for (int sw = 0; sw < 2; sw++) {
        const double a0 = sw ? NA0 : SA0, b0 = sw ? NB0 : SB0, b1 = sw ? NB1 : SB1, wd = b1 - b0;
        walls(wE(MA1, b0, b1), 0, wd, two, 2, 0, 1, YB + 2 * FH, 120 + sw * 10, true);
        walls(wW(a0, b0, b1), 0, wd, two, 2, 0, 1, YB + 2 * FH, 122 + sw * 10, true);
        if (sw == 0) walls(wS(a0, MA1, b1), 0, MA1 - a0, six, 6, 0, 2, YC, 124, true);
        else walls(wN(a0, MA1, b0), 0, MA1 - a0, six, 6, 0, 2, YC, 134, true);
        if (sw == 0) walls(wN(a0, MA0, b0), 0, MA0 - a0, one, 1, 0, 2, YC, 126, true);       // the bit facing the courtyard at the back
        else walls(wS(a0, MA0, b1), 0, MA0 - a0, one, 1, 0, 2, YC, 136, true);
        // the top storey of each gable end: a pair of round-arched windows under a relieving arch
        for (int e = 0; e < 2; e++) {
            const Wall w = e ? wW(a0, b0, b1) : wE(MA1, b0, b1); n = 0;
            const double y0 = YB + 2 * FH + 0.95;
            ops[n++] = win(wd / 2 - 0.85, 1.25, y0, y0 + 2.9, glass(140 + sw * 2 + e, 0, 0.15), 1, 2, H_ROUND, 0.2);
            ops[n++] = win(wd / 2 + 0.85, 1.25, y0, y0 + 2.9, glass(140 + sw * 2 + e, 1, 0.15), 1, 2, H_ROUND, 0.2);
            facade(mb, w, 0, wd, YB + 2 * FH, YC, ops, n, BR, SASH, TR);
            if (NEAR) {
                Op big = win(wd / 2, 3.4, y0 - 0.1, y0 + 3.55, Col{0, 0, 0, 255}, 1, 1, H_ROUND);
                surround(mb, w, big, 0.3, 0.06, TR, false);
                for (int i = 0; i < 2; i++) surround(mb, w, ops[i], 0.18, 0.04, TR, false);
                band(mb, w, 0, wd, YB + 2 * FH + 0.78, YB + 2 * FH + 0.95, 0.07, TR);
                band(mb, w, 0, wd, YC - 0.35, YC, 0.25, TR);
            }
            shaped_gable(mb, w, wd / 2, wd / 2 + 0.25, YC, 7.2, BR, TR, GABLE_MISSION, 16);
            if (NEAR) {                                            // a small round window in the gable
                const V3 c = w.W(wd / 2, YC + 3.0, -0.02);
                for (int k = 0; k < 12; k++) {
                    double t0 = 2 * PI * k / 12, t1 = 2 * PI * (k + 1) / 12;
                    tri(mb, c, c + w.h * (0.55 * m_cos(t0)) + UP * (0.55 * m_sin(t0)), c + w.h * (0.55 * m_cos(t1)) + UP * (0.55 * m_sin(t1)), glass(150 + sw, e, 0.0), w.n);
                    face(mb, c + w.h * (0.55 * m_cos(t0)) + UP * (0.55 * m_sin(t0)) - w.n * 0.01, c + w.h * (0.55 * m_cos(t1)) + UP * (0.55 * m_sin(t1)) - w.n * 0.01,
                         c + w.h * (0.8 * m_cos(t1)) + UP * (0.8 * m_sin(t1)) - w.n * 0.03, c + w.h * (0.8 * m_cos(t0)) + UP * (0.8 * m_sin(t0)) - w.n * 0.03, TR, w.n);
                }
            }
        }
        gabled(mb, a0, MA1, b0, b1, YC, RIDGE - YC, 0.5, 0, true, TILE, BR, COPPER, false);
    }
    // the cornice round the middle block and the wings' long sides
    if (NEAR) {
        band(mb, wE(MA1, MB0, MB1), 0, MB1 - MB0, YC - 0.35, YC, 0.25, TR); band(mb, wW(MA0, MB0, PB0), 0, PB0 - MB0, YC - 0.35, YC, 0.25, TR);
        band(mb, wW(MA0, PB1, MB1), 0, MB1 - PB1, YC - 0.35, YC, 0.25, TR); band(mb, wW(PA, PB0, PB1), 0, PB1 - PB0, YC - 0.35, YC, 0.25, TR);
        band(mb, wS(SA0, MA1, SB1), 0, MA1 - SA0, YC - 0.35, YC, 0.25, TR); band(mb, wN(NA0, MA1, NB0), 0, MA1 - NA0, YC - 0.35, YC, 0.25, TR);
    }
    // the middle block's roof, running into the wings' roofs; the pavilion's, into it
    gabled(mb, MA0, MA1, (NB0 + NB1) / 2, (SB0 + SB1) / 2, YC, RIDGE - YC, 0.6, 0, false, TILE, BR, COPPER, false);
    gabled(mb, PA, MA0 + (MA1 - MA0) / 2 * 0.7, PB0, PB1, YC, (RIDGE - YC) * 0.62, 0.3, 0, true, TILE, BR, COPPER, false);
    // ---- the tower ----
    {
        // the front: the round-arched door in rusticated stone, pairs of windows over it, the top stage's three arched windows
        Wall w = wE(TA1, TB0, TB1); n = 0; const double tw = TB1 - TB0, hc = tw / 2;
        const Op door = Op{hc, 3.6, 0.0, 6.4, H_ROUND, K_DOOR, 2, 1, scale(BRONZE, 0.9), 0.7};
        ops[n++] = door;
        for (int k = 1; k <= 2; k++) for (int j = -1; j <= 1; j += 2) ops[n++] = win(hc + j * 0.75, 1.15, YB + k * FH + 0.95, YB + k * FH + 3.5, glass(160 + k, j + 1, 0.2), 2, 2, H_FLAT, 0.2);
        for (int j = 0; j < 3; j++) ops[n++] = Op{hc + (j - 1) * 2.55, 1.35, 17.2, 21.3, H_ROUND, K_LOUVRE, 1, 1, VOID, 0.3};
        facade(mb, w, 0, tw, FY, YB, ops, n, BASE, SASH, TR);
        facade(mb, w, 0, tw, YB, TY, ops, n, BR, SASH, TR);
        if (NEAR) {
            surround(mb, w, door, 0.75, 0.12, BASE);
            band(mb, w, 0, tw, YB - 0.3, YB + 0.05, 0.12, TR);
            for (int j = 0; j < 3; j++) surround(mb, w, ops[n - 3 + j], 0.22, 0.06, TR);
            band(mb, w, 0, tw, 16.6, 16.95, 0.1, TR); band(mb, w, 0, tw, YC - 0.35, YC, 0.25, TR);
            box(mb, TA1 - 0.02, TA1 + 0.06, TB0 + 0.15, TB0 + 1.65, 0.35, 1.25, scale(TR, 1.03), TR);       // the cornerstone
            inscribe(mb, w, tw - 0.9, 0.85, "SCIENTIAE", 0.13, 0.025, scale(TR, 0.6), 0.07);
            inscribe(mb, w, tw - 0.9, 0.55, "ET RELIGIONI", 0.13, 0.025, scale(TR, 0.6), 0.07);
        }
        // its sides and back: brick over the roofs, the top stage's arched windows
        const Wall ws[3] = {wS(TA0, TA1, TB1), wN(TA0, TA1, TB0), wW(TA0, TB0, TB1)};
        for (int f = 0; f < 3; f++) {
            n = 0; const double L = f < 2 ? TA1 - TA0 : tw, c = L / 2;
            for (int j = 0; j < 3; j++) ops[n++] = Op{c + (j - 1) * 2.55, 1.35, 17.2, 21.3, H_ROUND, K_LOUVRE, 1, 1, VOID, 0.3};
            if (f < 2) {                                           // below the roof only the part standing out of the front
                facade(mb, ws[f], f == 0 ? MA1 - TA0 : 0, f == 0 ? L : TA1 - MA1, FY, YC, nullptr, 0, BR, SASH, TR);
                facade(mb, ws[f], 0, L, YC, TY, ops, n, BR, SASH, TR);
            } else facade(mb, ws[f], 0, L, YC + 1.5, TY, ops, n, BR, SASH, TR);
            if (NEAR) { for (int j = 0; j < 3; j++) surround(mb, ws[f], ops[j], 0.22, 0.06, TR); band(mb, ws[f], 0, L, 16.6, 16.95, 0.1, TR); }
        }
        // the curved parapets over the four faces, piers at the corners
        const Wall wall4[4] = {w, ws[0], ws[1], ws[2]};
        for (int f = 0; f < 4; f++) {
            const double L = f == 1 || f == 2 ? TA1 - TA0 : tw;
            shaped_gable(mb, wall4[f], L / 2, L / 2 - 0.7, TY, 2.3, BR, TR, GABLE_ARC, 8, 0.45, false);
            if (NEAR) { band(mb, wall4[f], 0.7, L - 0.7, TY - 0.3, TY + 0.05, 0.1, TR); inscribe(mb, wall4[f], L / 2, TY + 0.55, "V", 0.7, 0.1, TR, 0.03); }
        }
        for (int k = 0; k < 4; k++) {
            const double pa = k & 1 ? TA1 - 0.55 : TA0 + 0.55, pb = k & 2 ? TB1 - 0.55 : TB0 + 0.55;
            box(mb, pa - 0.55, pa + 0.55, pb - 0.55, pb + 0.55, YC, TY + 1.1, BR, TR);
            box(mb, pa - 0.65, pa + 0.65, pb - 0.65, pb + 0.65, TY + 1.1, TY + 1.35, TR, TR);
        }
        deck(mb, TA0, TA1, TB0, TB1, TY - 0.2);
        // the drum, its windows and stone band, the dome and its ribs, the finial
        const double ac = (TA0 + TA1) / 2, bc = (TB0 + TB1) / 2, R = 3.7, YD = TY + 2.7, RD = 3.95, HD = 4.4;
        const int S = NEAR ? 24 : 12;
        prism(mb, ac, bc, R, S, TY - 0.2, YD, BR, 0, false);
        if (NEAR) for (int k = 0; k < 8; k++) {
            const double t = 2 * PI * (k + 0.5) / 8; V3 o = P(ac + (R + 0.02) * m_cos(t), bc + (R + 0.02) * m_sin(t), 0); V3 sd = X * -m_sin(t) + Z * m_cos(t);
            face(mb, o + sd * -0.35 + UP * (TY + 0.7), o + sd * 0.35 + UP * (TY + 0.7), o + sd * 0.35 + UP * (TY + 1.7), o + sd * -0.35 + UP * (TY + 1.7), glass(170, k, 0.0), X * m_cos(t) + Z * m_sin(t));
        }
        prism(mb, ac, bc, R + 0.22, S, YD - 0.35, YD, TR, 0, false);
        prism(mb, ac, bc, RD + 0.15, S, YD, YD + 0.25, scale(DOME, 0.85), 0, false);
        double rr[10], yy[10];
        for (int i = 0; i <= 8; i++) { double t = PI / 2 * i / 8; rr[i] = RD * m_cos(t); yy[i] = YD + 0.25 + HD * m_sin(t); }
        rr[8] = 0.0;
        lathe(mb, ac, bc, rr, yy, 9, NEAR ? 24 : 12, DOME);
        if (NEAR) for (int k = 0; k < 12; k++) {                    // the dome's ribs
            const double t = 2 * PI * k / 12; V3 dir = X * m_cos(t) + Z * m_sin(t), sd = X * -m_sin(t) + Z * m_cos(t);
            for (int i = 0; i < 7; i++) {
                V3 p0 = P(ac, bc, yy[i]) + dir * (rr[i] + 0.06), p1 = P(ac, bc, yy[i + 1]) + dir * (rr[i + 1] + 0.06);
                face(mb, p0 - sd * 0.09, p0 + sd * 0.09, p1 + sd * 0.09, p1 - sd * 0.09, scale(DOME, 1.12), dir + UP * 0.4);
            }
        }
        box(mb, ac - 0.3, ac + 0.3, bc - 0.3, bc + 0.3, yy[8] - 0.1, yy[8] + 0.6, scale(DOME, 0.9), DOME);
        ball(mb, ac, bc, yy[8] + 0.85, 0.24, 8, scale(DOME, 0.95));
    }
}

// a round window: its glass, a stone ring round it and (close to) its tracery's spokes; c its centre on the wall's face
void oculus(MeshBuilder& mb, const Wall& w, double u, double y, double r, Col g, Col stone, double ring, int spokes) {
    const int K = NEAR ? 20 : 10; const V3 c = w.W(u, y, 0.15);
    for (int k = 0; k < K; k++) {
        const double t0 = 2 * PI * k / K, t1 = 2 * PI * (k + 1) / K;
        tri(mb, c, c + w.h * (r * m_cos(t0)) + UP * (r * m_sin(t0)), c + w.h * (r * m_cos(t1)) + UP * (r * m_sin(t1)), g, w.n);
        if (!NEAR) continue;
        const V3 o = w.W(u, y, -0.05);
        face(mb, o + w.h * (r * m_cos(t0)) + UP * (r * m_sin(t0)), o + w.h * (r * m_cos(t1)) + UP * (r * m_sin(t1)),
             o + w.h * ((r + ring) * m_cos(t1)) + UP * ((r + ring) * m_sin(t1)), o + w.h * ((r + ring) * m_cos(t0)) + UP * ((r + ring) * m_sin(t0)), stone, w.n);
        face(mb, w.W(u, y, 0) + w.h * (r * m_cos(t0)) + UP * (r * m_sin(t0)), w.W(u, y, 0) + w.h * (r * m_cos(t1)) + UP * (r * m_sin(t1)),
             c + w.h * (r * m_cos(t1)) + UP * (r * m_sin(t1)), c + w.h * (r * m_cos(t0)) + UP * (r * m_sin(t0)), scale(stone, 0.75), w.n * -1.0);
    }
    if (NEAR) for (int k = 0; k < spokes; k++) {
        const double t = 2 * PI * k / spokes; V3 d = w.h * m_cos(t) + UP * m_sin(t), sd = w.h * -m_sin(t) + UP * m_cos(t);
        face(mb, c - w.n * 0.03 - sd * 0.05, c - w.n * 0.03 + sd * 0.05, c - w.n * 0.03 + sd * 0.05 + d * r, c - w.n * 0.03 - sd * 0.05 + d * r, stone, w.n);
    }
}
// a panel of herringbone brick in a hole sunk 0.1 into the wall (a blind opening): rows of short slanting strips over its ground
void herringbone(MeshBuilder& mb, const Wall& w, double u0, double u1, double y0, double y1, Col brick) {
    if (!NEAR) return;
    for (double y = y0 + 0.15; y < y1 - 0.35; y += 0.5)
        for (double u = u0 + 0.12; u < u1 - 0.35; u += 0.42) {
            const double s = ((int)((y - y0) / 0.5)) & 1 ? 1 : -1;
            face(mb, w.W(u, y, 0.08), w.W(u + 0.07, y, 0.08), w.W(u + 0.07 + s * 0.2 + 0.2, y + 0.3, 0.08), w.W(u + s * 0.2 + 0.2, y + 0.3, 0.08), scale(brick, 1.15), w.n);
        }
}
// rustication: the joints of a stone basement, darker lines along it
void rusticate(MeshBuilder& mb, const Wall& w, double u0, double u1, double y0, double y1, Col stone) {
    if (!NEAR) return;
    for (double y = y0 + 0.5; y < y1 - 0.2; y += 0.55) wq(mb, w, u0, y, u1, y + 0.05, scale(stone, 0.76), -0.006);
}

// ---- Dumbach Hall: Loyola Academy (1908-09) ----
// The first building on the campus, the Jesuits' high school until 1957: three storeys of red-brown brick on a rusticated stone
// basement, trimmed with buff stone, in the Mission style: red tile roofs on wide eaves, shaped gables over its south pavilion and
// two in the middle of its front on Kenmore Avenue, round-arched pairs of windows under relieving arches in the top storey, a
// squarer north pavilion under a hipped roof with deep eaves, porches with tiled roofs at both ends. (Loyola's archives and
// photographs of today; the plan is OpenStreetMap's.)
void dumbach(MeshBuilder& mb, const SkyCampus& s) {
    const Col BR = c3(s.wall), TR = c3(s.trim), TILE = c3(s.roof), BASE = rgb(0.78, 0.76, 0.70), SASH = rgb(0.86, 0.84, 0.78);
    const double YB = 2.4, FH = 4.1, YC = YB + 3 * FH;
    const double NA0 = -12.1, NA1 = 12.3, NB0 = -20.8, NB1 = -9.0;       // the north pavilion
    const double MA0 = -11.3, MA1 = 9.8, MB1 = 8.3;                      // the middle (b from NB1 to MB1)
    const double SA0 = -12.3, SA1 = 11.2, SB1 = 19.3;                    // the south pavilion (b from MB1 to SB1)
    static Op ops[200]; int n = 0;
    // a wall in stone and brick, pairs of windows at the columns given, the top storey's arched (pairs under a relieving arch)
    auto walls = [&](const Wall& w, double u0, double u1, const double* us, int nu, double top, int salt, bool arched) {
        n = 0;
        for (int i = 0; i < nu; i++) {
            for (int k = 0; k < 3; k++) {
                const double y0 = YB + k * FH + 0.9, h = k == 2 && arched ? 2.85 : 2.5;
                if (y0 + h > top) continue;
                for (int j = -1; j <= 1; j += 2) ops[n++] = win(us[i] + j * 0.68, 1.05, y0, y0 + h, glass(salt + k, i * 2 + (j > 0), 0.12), 1, 2, k == 2 && arched ? H_ROUND : H_FLAT, 0.2);
            }
            for (int j = -1; j <= 1; j += 2) ops[n++] = win(us[i] + j * 0.68, 1.0, 0.7, 1.8, glass(salt + 7, i * 2 + (j > 0), 0.05), 2, 1, H_FLAT, 0.22);
        }
        facade(mb, w, u0, u1, FY, YB, ops, n, BASE, SASH, Col{0, 0, 0, 0});
        facade(mb, w, u0, u1, YB, top, ops, n, BR, SASH, TR);
        if (!NEAR) return;
        rusticate(mb, w, u0, u1, FY, YB, BASE);
        band(mb, w, u0, u1, YB - 0.25, YB + 0.05, 0.1, TR);
        for (int k = 1; k <= 2; k++) if (YB + k * FH + 0.9 < top) band(mb, w, u0, u1, YB + k * FH + 0.72, YB + k * FH + 0.9, 0.06, TR);
        for (int i = 0; i < nu; i++) for (int k = 0; k < 3; k++) {
            const double y0 = YB + k * FH + 0.9;
            if (y0 + 2.5 > top) continue;
            if (k == 2 && arched) {
                const Op big = win(us[i], 3.1, y0 - 0.05, y0 + 3.45, Col{0, 0, 0, 255}, 1, 1, H_ROUND);
                surround(mb, w, big, 0.26, 0.06, TR, false);
            } else band(mb, w, us[i] - 1.35, us[i] + 1.35, y0 + 2.5, y0 + 2.8, 0.05, TR);
        }
    };
    const double two[2] = {3.0, 8.8}, four[4] = {2.4, 6.6, 10.8, 15.0}, five[5] = {2.7, 7.4, 12.2, 17.0, 21.7};
    // ---- the north pavilion: a squarer block under a hipped roof on deep eaves ----
    walls(wE(NA1, NB0, NB1), 0, NB1 - NB0, two, 2, YC + 0.5, 200, true);
    walls(wN(NA0, NA1, NB0), 0, NA1 - NA0, five, 5, YC + 0.5, 203, true);
    walls(wW(NA0, NB0, NB1), 0, NB1 - NB0, two, 2, YC + 0.5, 206, true);
    walls(wS(MA1, NA1, NB1), 0, NA1 - MA1, nullptr, 0, YC + 0.5, 209, false);
    walls(wS(NA0, MA0, NB1), 0, MA0 - NA0, nullptr, 0, YC + 0.5, 209, false);
    hip(mb, NA0, NA1, NB0, NB1, YC + 0.5, 4.2, 1.15, TILE, COPPER);
    // ---- the middle: two shaped gables on its front, its roof along it ----
    walls(wE(MA1, NB1, MB1), 0, MB1 - NB1, four, 4, YC, 212, false);
    walls(wW(MA0, NB1, MB1), 0, MB1 - NB1, four, 4, YC, 215, false);
    gabled(mb, MA0, MA1, NB1 - 2.0, MB1 + 2.0, YC, 4.6, 0.8, 0, false, TILE, BR, COPPER, false);
    {
        const Wall w = wE(MA1, NB1, MB1); const double gs[2] = {4.5, 12.9}, ghw[2] = {3.1, 2.4};
        for (int g = 0; g < 2; g++) {                                 // the gables rise from the front wall over the eaves
            n = 0; ops[n++] = win(gs[g], 1.2, YC + 0.7, YC + 2.9, glass(218, g, 0.1), 1, 2, H_ROUND, 0.2);
            const double hw = ghw[g], H = g ? 4.2 : 5.6;
            shaped_gable(mb, w, gs[g], hw, YC, H, BR, TR, GABLE_SCROLL, 16, 0.45);
            if (NEAR) { opening(mb, w, ops[0], BR, SASH, TR); oculus(mb, w, gs[g], YC + H * 0.72, 0.42, glass(219, g, 0.0), TR, 0.16, 0); }
            gabled(mb, MA1 - 5.5, MA1 - 0.2, MB1 - gs[g] - hw + 0.35, MB1 - gs[g] + hw - 0.35, YC + H * 0.3, H * 0.42, 0.25, 0, true, TILE, BR, COPPER, false);     // its roof back into the main one
        }
    }
    // ---- the south pavilion: its gables east and west ----
    walls(wS(SA0, SA1, SB1), 0, SA1 - SA0, five, 5, YC, 221, true);
    walls(wN(MA1, SA1, MB1), 0, SA1 - MA1, nullptr, 0, YC, 224, false);
    walls(wN(SA0, MA0, MB1), 0, MA0 - SA0, nullptr, 0, YC, 224, false);
    for (int e = 0; e < 2; e++) {
        const Wall w = e ? wW(SA0, MB1, SB1) : wE(SA1, MB1, SB1);
        walls(w, 0, SB1 - MB1, two, 2, YC, 226 + e, true);
        shaped_gable(mb, w, (SB1 - MB1) / 2, (SB1 - MB1) / 2 + 0.2, YC, 6.6, BR, TR, GABLE_SCROLL, 16);
        if (NEAR) { oculus(mb, w, (SB1 - MB1) / 2, YC + 3.0, 0.55, glass(229, e, 0.0), TR, 0.2, 4); band(mb, w, 0, SB1 - MB1, YC - 0.3, YC, 0.2, TR); }
    }
    gabled(mb, SA0, SA1, MB1, SB1, YC, 4.6, 0.8, 0, true, TILE, BR, COPPER, false);
    if (NEAR) {
        band(mb, wE(MA1, NB1, MB1), 0, MB1 - NB1, YC - 0.3, YC, 0.2, TR); band(mb, wW(MA0, NB1, MB1), 0, MB1 - NB1, YC - 0.3, YC, 0.2, TR);
        band(mb, wS(SA0, SA1, SB1), 0, SA1 - SA0, YC - 0.3, YC, 0.2, TR);
    }
    // ---- the porches at the ends: a door under a tiled hipped roof ----
    for (int e = 0; e < 2; e++) {
        const double a0 = e ? -3.1 : -6.7, a1 = e ? 3.0 : 2.6, b0 = e ? SB1 : -23.3, b1 = e ? 23.3 : NB0, H = 4.2;
        box(mb, a0, a1, b0, b1, FY, H, BR, TILE, false);
        hip(mb, a0, a1, b0, b1, H, 1.6, 0.5, TILE, COPPER);
        const Wall w = e ? wS(a0, a1, b1) : wN(a0, a1, b0); n = 0;
        ops[n++] = Op{(a1 - a0) / 2, 2.0, 0.9, 3.5, H_ROUND, K_DOOR, 2, 1, glass(230, e, 0.5), 0.35};
        facade(mb, w, 0, a1 - a0, FY, H, ops, n, BR, SASH, TR);
        if (NEAR) {
            surround(mb, w, ops[0], 0.3, 0.08, TR); wall_lamp(mb, w, (a1 - a0) / 2 - 1.6, 2.8);
            for (int i = 0; i < 3; i++) {                                // its steps
                const double c = (a0 + a1) / 2, d0 = 0.4 * i, d1 = 0.4 * (i + 1);
                box(mb, c - 1.6, c + 1.6, e ? b1 + d0 : b0 - d1, e ? b1 + d1 : b0 - d0, FY, 0.9 - 0.3 * i, BASE, scale(BASE, 1.05));
            }
        }
    }
}

// ---- The Elizabeth M. Cudahy Memorial Library (1930; Andrew N. Rebori) ----
// A reading room 101 ft long, 44 ft wide and 40 ft high (Loyola's archives) of buff-grey Mankato stone facing south over a one-storey
// podium: tall round-arched windows of leaded glass between fluted pilasters, a great round window over the door, the disciplines'
// names in Latin round the frieze, a hip roof of red-brown tile on a copper cornice; the door of green bronze under a broken
// pediment between panels of rose marble; at the room's west end a square tower inscribed A.M.D.G., a sundial, an open belfry of
// round arches between corner piers and a stepped pyramid. The wing west of the tower, the stack wing behind and the periodical
// room at the east end (towards the lake) are ESTIMATED: the addition that wrapped round the building in 1969 hides them.
void library(MeshBuilder& mb, const SkyCampus& s) {
    const Col ST = c3(s.wall), TR = c3(s.trim), TILE = c3(s.roof), SASH = rgb(0.20, 0.24, 0.21), MARBLE = rgb(0.74, 0.60, 0.56);
    const double YP = 5.0, YC = 13.8;                                    // the podium's top; the reading room's cornice
    const double RA0 = -10.5, RA1 = 21.5, RB0 = 8.5, RB1 = 24.5, PB1 = 27.8;   // the reading room; the podium's front
    const double TA0 = -17.6, TA1 = -10.5, TB0 = 19.6, TB1 = 26.7;       // the tower
    static Op ops[120]; int n = 0;
    const double bay = (RA1 - RA0) / 7;
    // ---- the reading room: its long walls, south and north ----
    for (int f = 0; f < 2; f++) {
        const Wall w = f ? wN(RA0, RA1, RB0) : wS(RA0, RA1, RB1); n = 0;
        for (int i = 0; i < 7; i++) {
            const double u = f ? (RA1 - RA0) - (i + 0.5) * bay : (i + 0.5) * bay;
            if (i == 0 && f == 0) { ops[n++] = Op{u, 3.5, 8.25, 11.75, H_CIRCLE, K_WINDOW, 8, 1, glass(305, 0, 0.6), 0.35}; continue; }      // the round window over the door
            ops[n++] = Op{u, 2.15, YP + 0.7, 11.95, H_ROUND, K_WINDOW, 3, 6, glass(300 + f, i, 0.6), 0.32};
        }
        facade(mb, w, 0, RA1 - RA0, f ? FY : YP - 0.1, YC, ops, n, ST, SASH, Col{0, 0, 0, 0});
        if (!NEAR) continue;
        for (int i = 1; i < 7; i++) {                                     // fluted pilasters between the bays
            const double u = i * bay;
            band(mb, w, u - 0.45, u + 0.45, YP, 12.25, 0.12, scale(ST, 1.03));
            for (int k = 0; k < 4; k++) wq(mb, w, u - 0.33 + 0.22 * k, YP + 0.4, u - 0.27 + 0.22 * k, 11.8, scale(ST, 0.82), -0.125);
        }
        for (int i = 0; i < n; i++) if (ops[i].head == H_ROUND) surround(mb, w, ops[i], 0.18, 0.05, TR, false);
        if (f == 0) {                                                    // the round window's stone ring
            const V3 c = w.W(0.5 * bay, 10.0, -0.06); const int K = 24;
            for (int k = 0; k < K; k++) {
                const double t0 = 2 * PI * k / K, t1 = 2 * PI * (k + 1) / K;
                face(mb, c + (w.h * m_cos(t0) + UP * m_sin(t0)) * 1.75, c + (w.h * m_cos(t1) + UP * m_sin(t1)) * 1.75, c + (w.h * m_cos(t1) + UP * m_sin(t1)) * 2.2, c + (w.h * m_cos(t0) + UP * m_sin(t0)) * 2.2, TR, w.n);
            }
        }
        band(mb, w, -0.3, RA1 - RA0 + 0.3, 12.25, 13.45, 0.05, TR);       // the frieze, and its cornice
        band(mb, w, -0.4, RA1 - RA0 + 0.4, 13.45, YC, 0.32, TR);
        if (f == 0) {
            const char* words[4] = {"PHILOSOPHIA", "RELIGIO", "LITTERAE", "SCIENTIA"};
            for (int i = 0; i < 4; i++) inscribe(mb, w, (1.75 + 1.75 * i) * bay * 0.92, 12.55, words[i], 0.62, 0.07, scale(TR, 0.62), 0.07);
        }
    }
    {   // its ends: the west against the tower, the east against the periodical room
        const Wall we = wW(RA0, RB0, TB0); wq(mb, we, 0, FY, TB0 - RB0, YC, scale(ST, 0.95));
        const Wall ee = wE(RA1, RB0, RB1); wq(mb, ee, 0, 11.0, RB1 - RB0, YC, ST);
        if (NEAR) { band(mb, ee, -0.4, RB1 - RB0 + 0.4, 12.25, 13.45, 0.05, TR); band(mb, ee, -0.4, RB1 - RB0 + 0.4, 13.45, YC, 0.32, TR); band(mb, wW(RA0, RB0, RB1), -0.4, RB1 - RB0 + 0.4, 13.45, YC, 0.32, TR); }
    }
    hip(mb, RA0, RA1, RB0, RB1, YC + 0.1, 3.6, 0.35, TILE, COPPER, 0.7);
    // ---- the podium before it, from the tower to the east end: small square windows, a carved band, the deck ----
    {
        const Wall w = wS(TA0, RA1, PB1); n = 0;
        for (double u = 1.3; u < RA1 - TA0 - 0.8; u += 2.3) {
            const double a = TA0 + u;
            if (a > -10.9 && a < -5.5) continue;                          // (the portal)
            ops[n++] = win(u, 1.25, 1.5, 3.2, glass(310, (int)u, 0.25), 2, 2, H_FLAT, 0.22);
        }
        facade(mb, w, 0, RA1 - TA0, FY, YP, ops, n, ST, SASH, Col{0, 0, 0, 0});
        wq(mb, wE(RA1, RB1, PB1), 0, FY, PB1 - RB1, YP, ST);
        wq(mb, wW(TA0, TB1, PB1), 0, FY, PB1 - TB1, YP, ST);
        deck(mb, TA0, RA1, TB1, PB1, YP - 0.1); deck(mb, RA0, RA1, RB1, TB1, YP - 0.1);
        if (NEAR) {
            band(mb, w, -0.1, RA1 - TA0 + 0.1, YP - 0.65, YP - 0.1, 0.1, TR);
            band(mb, w, -0.15, RA1 - TA0 + 0.15, YP - 0.1, YP + 0.35, 0.18, TR);
            for (double u = 0.3; u < RA1 - TA0 - 0.3; u += 0.6) wt(mb, w, u, YP - 0.62, u + 0.3, YP - 0.15, u + 0.6, YP - 0.62, scale(TR, 0.8), -0.105);
            band(mb, w, -0.1, RA1 - TA0 + 0.1, FY, 0.45, 0.08, scale(ST, 0.9));
        }
    }
    // ---- the portal: the bronze door between panels of rose marble, a broken pediment ----
    {
        const double pa0 = RA0 + 0.5 * bay - 2.7, pa1 = RA0 + 0.5 * bay + 2.7, pb1 = 29.4;
        face(mb, P(pa0, PB1 - 0.5, FY), P(pa0, pb1, FY), P(pa0, pb1, 7.2), P(pa0, PB1 - 0.5, 7.2), scale(ST, 0.95), X * -1.0);
        face(mb, P(pa1, PB1 - 0.5, FY), P(pa1, pb1, FY), P(pa1, pb1, 7.2), P(pa1, PB1 - 0.5, 7.2), scale(ST, 0.97), X);
        face(mb, P(pa0, PB1 - 0.5, 7.2), P(pa1, PB1 - 0.5, 7.2), P(pa1, pb1, 7.2), P(pa0, pb1, 7.2), TR, UP);
        const Wall w = wS(pa0, pa1, pb1); n = 0;
        ops[n++] = Op{2.7, 2.0, 0.3, 4.9, H_ROUND, K_DOOR, 2, 1, rgb(0.24, 0.40, 0.36), 0.45};
        facade(mb, w, 0, pa1 - pa0, FY, 7.2, ops, n, scale(ST, 1.02), SASH, TR);
        if (NEAR) {
            wq(mb, w, 0.5, 0.3, 1.55, 5.0, MARBLE, -0.04); wq(mb, w, 3.85, 0.3, 4.9, 5.0, MARBLE, -0.04);
            surround(mb, w, ops[0], 0.32, 0.08, TR);
            for (int k = 0; k < 7; k++) {                                // the sunburst in the door's head
                const double t = PI * (k + 0.5) / 7; V3 c = w.W(2.7, 3.9, 0.4);
                face(mb, c - w.h * 0.03, c + w.h * 0.03, c + (w.h * m_cos(t) + UP * m_sin(t)) * 0.95 + w.h * 0.03, c + (w.h * m_cos(t) + UP * m_sin(t)) * 0.95 - w.h * 0.03, rgb(0.42, 0.58, 0.50), w.n);
            }
            for (int sd = -1; sd <= 1; sd += 2) {                        // the pediment's halves rising to either side of the middle
                const V3 o = w.W(2.7 + sd * 0.55, 7.2, -0.1), f = w.W(2.7 + sd * 2.75, 7.2, -0.1);
                face(mb, o, f, f + UP * 0.35, o + UP * 1.25, TR, w.n);
                face(mb, o + UP * 1.25, f + UP * 0.35, f + UP * 0.35 + w.n * -0.6, o + UP * 1.25 + w.n * -0.6, scale(TR, 1.05), UP);
            }
            box(mb, RA0 + 0.5 * bay - 0.35, RA0 + 0.5 * bay + 0.35, pb1 - 0.3, pb1 + 0.2, 7.2, 8.4, TR, TR);      // the cartouche
            ball_on(mb, P(RA0 + 0.5 * bay, pb1 - 0.05, 8.75), 0.32, TR);
            for (int sd = -1; sd <= 1; sd += 2) {                        // the torchères either side of the steps
                const double a = RA0 + 0.5 * bay + sd * 3.4;
                box(mb, a - 0.2, a + 0.2, pb1 + 0.6, pb1 + 1.0, FY, 2.2, MARBLE, MARBLE);
                face(mb, P(a - 0.25, pb1 + 0.8, 2.25), P(a + 0.25, pb1 + 0.8, 2.25), P(a + 0.2, pb1 + 0.8, 2.75), P(a - 0.2, pb1 + 0.8, 2.75), LAMPGLOBE, Z);
            }
            for (int i = 0; i < 3; i++) box(mb, pa0 - 0.4 + 0.3 * i, pa1 + 0.4 - 0.3 * i, pb1, pb1 + 1.2 - 0.4 * i, FY, 0.15 * (i + 1), scale(ST, 0.97), ST);
        }
    }
    // ---- the tower: a shaft with stepped corner buttresses, A.M.D.G., the sundial stage, the belfry, the stepped pyramid ----
    {
        const double ac = (TA0 + TA1) / 2, bc = (TB0 + TB1) / 2, hw = (TA1 - TA0) / 2;
        const Wall faces[4] = {wS(TA0, TA1, TB1), wE(TA1, TB0, TB1), wN(TA0, TA1, TB0), wW(TA0, TB0, TB1)};
        for (int f = 0; f < 4; f++) {
            n = 0;
            if (f == 0) {
                for (int i = 0; i < 5; i++) ops[n++] = win(hw * 2 * (0.3 + 0.1 * i), 0.24, 10.9, 11.8, glass(320, i, 0.2), 1, 1, H_FLAT, 0.25);
                ops[n++] = win(hw, 0.45, 7.6, 8.9, glass(321, 0, 0.2), 1, 1, H_ROUND, 0.25);
                ops[n++] = win(hw, 0.22, 5.2, 6.2, glass(322, 0, 0.1), 1, 1, H_FLAT, 0.25);
            }
            facade(mb, faces[f], 0, 2 * hw, f == 0 ? YP : FY, YC, ops, n, ST, SASH, Col{0, 0, 0, 0});
            if (!NEAR) continue;
            band(mb, faces[f], -0.2, 2 * hw + 0.2, 12.4, 13.3, 0.06, TR);
            if (f == 0) inscribe(mb, faces[f], hw, 12.55, "A.M.D.G.", 0.55, 0.08, scale(TR, 0.62), 0.07);
            for (int k = 0; k < 2; k++) {                                // the buttresses' fluting up the corners
                const double u = k ? 2 * hw - 0.55 : 0.55;
                band(mb, faces[f], u - 0.5, u + 0.5, f == 0 ? YP : FY, YC - 0.3, 0.22, scale(ST, 1.03));
                for (int j = 0; j < 3; j++) wq(mb, faces[f], u - 0.3 + 0.25 * j, (f == 0 ? YP : FY) + 0.5, u - 0.24 + 0.25 * j, YC - 0.8, scale(ST, 0.8), -0.225);
            }
        }
        // the sundial stage
        const double h2 = hw - 0.45;
        box(mb, ac - h2, ac + h2, bc - h2, bc + h2, YC, 17.0, ST, TR);
        if (NEAR) {
            const Wall w = wS(ac - h2, ac + h2, bc + h2);
            wq(mb, w, h2 - 0.85, 14.6, h2 + 0.85, 16.3, rgb(0.42, 0.56, 0.48), -0.04);         // the dial, its gnomon
            face(mb, w.W(h2 - 0.03, 15.4, -0.05), w.W(h2 + 0.03, 15.4, -0.05), w.W(h2 + 0.03, 16.2, -0.6), w.W(h2 - 0.03, 16.2, -0.6), BRONZE, w.h);
            for (int k = 0; k < 6; k++) wq(mb, w, h2 - 0.75 + 0.3 * k, 14.7, h2 - 0.7 + 0.3 * k, 14.95, rgb(0.72, 0.62, 0.30), -0.05);
            ring_band(mb, ac - h2, ac + h2, bc - h2, bc + h2, 16.6, 17.0, 0.15, TR);
        }
        // the belfry: a round-arched opening on each face between piers at the corners, a cornice
        const double h3 = h2 - 0.2;
        for (int f = 0; f < 4; f++) {
            const Wall w = f == 0 ? wS(ac - h3, ac + h3, bc + h3) : f == 1 ? wE(ac + h3, bc - h3, bc + h3) : f == 2 ? wN(ac - h3, ac + h3, bc - h3) : wW(ac - h3, bc - h3, bc + h3);
            n = 0; ops[n++] = Op{h3, 1.35, 17.6, 21.4, H_ROUND, K_VOID, 1, 1, VOID, 2 * h3 - 0.6};
            facade(mb, w, 0, 2 * h3, 17.0, 22.2, ops, n, ST, SASH, TR);
            if (NEAR) { surround(mb, w, ops[0], 0.2, 0.06, TR); band(mb, w, -0.1, 2 * h3 + 0.1, 21.8, 22.2, 0.14, TR); }
        }
        for (int k = 0; k < 4; k++) {
            const double pa = ac + (k & 1 ? h3 - 0.35 : -h3 + 0.35), pb = bc + (k & 2 ? h3 - 0.35 : -h3 + 0.35);
            box(mb, pa - 0.55, pa + 0.55, pb - 0.55, pb + 0.55, 17.0, 22.9, scale(ST, 1.02), TR);
            box(mb, pa - 0.42, pa + 0.42, pb - 0.42, pb + 0.42, 22.9, 23.4, scale(ST, 1.02), TR);
        }
        for (int k = 0; k < 7; k++) {                                      // the stepped pyramid
            const double r = h3 * (1 - k / 7.5), y = 22.2 + 0.34 * k;
            box(mb, ac - r, ac + r, bc - r, bc + r, y, y + 0.34, scale(ST, 1.0 + 0.01 * k), TR);
        }
        box(mb, ac - 0.25, ac + 0.25, bc - 0.25, bc + 0.25, 24.58, 25.2, TR, TR);
    }
    // ---- ESTIMATED: the wing west of the tower, the stack wing behind, the periodical room towards the lake ----
    {
        const double wa0 = -29.5, wb0 = 8.0, wb1 = 28.0, WH = 10.6;
        Wall w = wS(wa0, TA0, wb1); n = 0;
        for (int i = 0; i < 3; i++) ops[n++] = win(2.0 + 3.95 * i, 1.8, 1.4, 8.6, glass(330, i, 0.3), 3, 5, H_FLAT, 0.28);
        facade(mb, w, 0, TA0 - wa0, FY, WH, ops, n, ST, SASH, TR);
        n = 0; w = wW(wa0, wb0, wb1);
        for (int i = 0; i < 4; i++) ops[n++] = win(2.5 + 5.0 * i, 1.6, 1.4, 8.6, glass(331, i, 0.2), 3, 5, H_FLAT, 0.28);
        facade(mb, w, 0, wb1 - wb0, FY, WH, ops, n, ST, SASH, TR);
        wq(mb, wN(wa0, TA0, wb0), 0, FY, TA0 - wa0, WH, scale(ST, 0.92));
        wq(mb, wE(TA0, wb0, TB0), 0, FY, TB0 - wb0, WH, scale(ST, 0.95));
        wq(mb, wE(TA0, TB1, wb1), 0, FY, wb1 - TB1, WH, scale(ST, 0.95));
        deck(mb, wa0, TA0, wb0, wb1, WH - 0.6);
        parapet(mb, wS(wa0, TA0, wb1), 0, TA0 - wa0, WH - 0.6, 0.6, 0.3, ST, TR); parapet(mb, wW(wa0, wb0, wb1), 0, wb1 - wb0, WH - 0.6, 0.6, 0.3, ST, TR);
        parapet(mb, wN(wa0, TA0, wb0), 0, TA0 - wa0, WH - 0.6, 0.6, 0.3, ST, TR);
        if (NEAR) { band(mb, wS(wa0, TA0, wb1), -0.1, TA0 - wa0, WH - 0.5, WH, 0.15, TR); band(mb, wW(wa0, wb0, wb1), -0.1, wb1 - wb0 + 0.1, WH - 0.5, WH, 0.15, TR); }
        // the stack wing: storeys of narrow windows
        const double sa0 = -3.0, sa1 = 17.0, sb0 = -6.0, SH = 13.0;
        const Wall sw[3] = {wN(sa0, sa1, sb0), wE(sa1, sb0, RB0), wW(sa0, sb0, RB0)};
        for (int f = 0; f < 3; f++) {
            n = 0; const double L = f == 0 ? sa1 - sa0 : RB0 - sb0;
            for (double u = 1.2; u < L - 0.8; u += 1.45) for (int k = 0; k < 5; k++) ops[n++] = win(u, 0.62, 1.2 + 2.35 * k, 2.85 + 2.35 * k, glass(340 + f * 5 + k, (int)(u * 3), 0.05), 1, 2, H_FLAT, 0.18);
            facade(mb, sw[f], 0, L, FY, SH, ops, n, scale(ST, 0.97), SASH, Col{0, 0, 0, 0});
            if (NEAR) band(mb, sw[f], -0.1, L + 0.1, SH - 0.45, SH, 0.15, TR);
        }
        deck(mb, sa0, sa1, sb0, RB0, SH - 0.5);
        parapet(mb, sw[0], 0, sa1 - sa0, SH - 0.5, 0.5, 0.3, ST, TR); parapet(mb, sw[1], 0, RB0 - sb0, SH - 0.5, 0.5, 0.3, ST, TR); parapet(mb, sw[2], 0, RB0 - sb0, SH - 0.5, 0.5, 0.3, ST, TR);
        // the periodical room at the east end, its tall windows towards the lake
        const double ea1 = 32.2, eb0 = RB0, eb1 = PB1, EH = 11.0;
        n = 0; w = wE(ea1, eb0, eb1);
        for (int i = 0; i < 4; i++) ops[n++] = Op{2.6 + 4.7 * i, 2.0, 1.6, 8.8, H_ROUND, K_WINDOW, 3, 5, glass(350, i, 0.4), 0.3};
        facade(mb, w, 0, eb1 - eb0, FY, EH, ops, n, ST, SASH, TR);
        n = 0; w = wS(RA1, ea1, eb1);
        for (int i = 0; i < 2; i++) ops[n++] = Op{2.7 + 5.3 * i, 2.0, 1.6, 8.8, H_ROUND, K_WINDOW, 3, 5, glass(351, i, 0.4), 0.3};
        facade(mb, w, 0, ea1 - RA1, FY, EH, ops, n, ST, SASH, TR);
        wq(mb, wN(RA1, ea1, eb0), 0, FY, ea1 - RA1, EH, scale(ST, 0.92));
        deck(mb, RA1, ea1, eb0, eb1, EH - 0.6);
        parapet(mb, wE(ea1, eb0, eb1), 0, eb1 - eb0, EH - 0.6, 0.6, 0.3, ST, TR); parapet(mb, wS(RA1, ea1, eb1), 0, ea1 - RA1, EH - 0.6, 0.6, 0.3, ST, TR);
        parapet(mb, wN(RA1, ea1, eb0), 0, ea1 - RA1, EH - 0.6, 0.6, 0.3, ST, TR);
        if (NEAR) {
            for (int i = 0; i < 4; i++) surround(mb, wE(ea1, eb0, eb1), Op{2.6 + 4.7 * i, 2.0, 1.6, 8.8, H_ROUND, K_WINDOW, 1, 1, Col{0, 0, 0, 255}, 0.3}, 0.18, 0.05, TR, false);
            band(mb, wE(ea1, eb0, eb1), -0.15, eb1 - eb0 + 0.15, EH - 1.4, EH - 0.5, 0.06, TR); band(mb, wS(RA1, ea1, eb1), -0.15, ea1 - RA1 + 0.15, EH - 1.4, EH - 0.5, 0.06, TR);
            band(mb, wE(ea1, eb0, eb1), -0.2, eb1 - eb0 + 0.2, EH - 0.5, EH, 0.25, TR); band(mb, wS(RA1, ea1, eb1), -0.2, ea1 - RA1 + 0.2, EH - 0.5, EH, 0.25, TR);
        }
    }
}
// ---- The Alumni Gymnasium (1923-24; Paul V. Hyland; gone in 2011) ----
// A hall 81 m long beside the 'L' (the 1938-39 air photograph), of dark red-brown brick on a stone base, under a low gabled roof:
// along its sides bays of four tall round-arched windows over a row of low ones between brick piers, a pavilion with a shaped gable
// and a side door, panels of herringbone brick by the front; at the north end a pavilion; at the south-south-east end the front
// block of three storeys, its shaped parapets, the doors in a frontispiece of cream terra cotta under a pediment with a shield and
// urns, a great round-arched double window over it. (The architect's rendering of 1923 and a photograph of 1963, Loyola's archives;
// the heights ESTIMATED from them.)
void gym(MeshBuilder& mb, const SkyCampus& s) {
    const Col BR = c3(s.wall), TC = c3(s.trim), RF = c3(s.roof), BASE = rgb(0.72, 0.70, 0.64), SASH = rgb(0.17, 0.17, 0.15);
    const double HA = 14.5, HB0 = -33.0, HB1 = 24.5, HY = 13.5;         // the hall: half its width, its ends, its eaves
    const double NA = 15.0, NB0 = -40.5, NY = 16.5;                     // the north pavilion
    const double FA = 15.5, FB1 = 40.5, FT = 16.0;                      // the front block
    const double DB0 = -1.0, DB1 = 9.0, DA = 15.3, DY = 15.0;           // the side door's pavilions
    static Op ops[160]; int n = 0;
    // ---- the hall's sides ----
    for (int sd = -1; sd <= 1; sd += 2) {
        const Wall w = sd > 0 ? wE(HA, HB0, HB1) : wW(-HA, HB0, HB1);
        auto U = [&](double b) { return sd > 0 ? HB1 - b : b - HB0; };
        auto seg = [&](double b0, double b1, double y0, double y1, Col c) { facade(mb, w, m_min(U(b0), U(b1)), m_max(U(b0), U(b1)), y0, y1, ops, n, c, SASH, TC); };
        n = 0;
        for (int bay = 0; bay < 3; bay++) {
            const double bm = HB0 + (bay + 0.5) * (DB0 - HB0) / 3;
            for (int j = 0; j < 4; j++) {
                const double b = bm + (j - 1.5) * 2.3;
                ops[n++] = Op{U(b), 1.5, 5.9, 12.3, H_ROUND, K_WINDOW, 2, 5, glass(400 + bay, j + sd * 10, 0.45), 0.3};
                ops[n++] = win(U(b), 1.2, 1.7, 3.7, glass(410 + bay, j + sd * 10, 0.12), 2, 2, H_FLAT, 0.22);
            }
        }
        for (int bay = 0; bay < 2; bay++) {
            for (int j = -1; j <= 1; j += 2) ops[n++] = win(U(DB1 + (bay + 0.5) * (HB1 - DB1) / 2 + j * 1.5), 1.2, 1.7, 3.7, glass(420 + bay, j + sd * 10, 0.12), 2, 2, H_FLAT, 0.22);
            ops[n++] = Op{U(DB1 + (bay + 0.5) * (HB1 - DB1) / 2), (HB1 - DB1) / 2 - 1.8, 5.6, 12.4, H_FLAT, K_BLIND, 1, 1, Col{0, 0, 0, 255}, 0.1};
        }
        seg(HB0, DB0, FY, 1.2, BASE); seg(HB0, DB0, 1.2, HY, BR);
        seg(DB1, HB1, FY, 1.2, BASE); seg(DB1, HB1, 1.2, HY, BR);
        if (NEAR) {
            const double piers[7] = {HB0, HB0 + (DB0 - HB0) / 3, HB0 + 2 * (DB0 - HB0) / 3, DB0, DB1, (DB1 + HB1) / 2, HB1};
            for (int i = 0; i < 7; i++) {
                const double u = U(piers[i]), u0 = i == 0 || i == 6 ? (sd > 0) == (i == 0) ? u - 1.0 : u : u - 0.5, u1 = u0 + (i == 0 || i == 6 ? 1.0 : 1.0);
                band(mb, w, u0, u1, 1.2, HY + 0.5, 0.35, BR); band(mb, w, u0 - 0.08, u1 + 0.08, HY + 0.5, HY + 0.85, 0.45, TC);
            }
            for (int bay = 0; bay < 2; bay++) {
                const double b0 = DB1 + bay * (HB1 - DB1) / 2 + 0.9, b1 = DB1 + (bay + 1) * (HB1 - DB1) / 2 - 0.9;
                herringbone(mb, w, m_min(U(b0), U(b1)) + 0.05, m_max(U(b0), U(b1)) - 0.05, 5.65, 12.35, BR);
            }
            band(mb, w, m_min(U(HB0), U(DB0)), m_max(U(HB0), U(DB0)), 1.0, 1.25, 0.1, TC); band(mb, w, m_min(U(DB1), U(HB1)), m_max(U(DB1), U(HB1)), 1.0, 1.25, 0.1, TC);
            band(mb, w, m_min(U(HB0), U(HB1)), m_max(U(HB0), U(HB1)), HY - 0.35, HY, 0.2, TC);
        }
        // the side door's pavilion: the door under a round-arched window, a shaped gable
        const Wall wp = sd > 0 ? wE(DA, DB0, DB1) : wW(-DA, DB0, DB1); const double L = DB1 - DB0;
        n = 0;
        ops[n++] = Op{L / 2, 2.4, 1.2, 4.0, H_FLAT, K_DOOR, 2, 1, BRONZE, 0.35};
        ops[n++] = Op{L / 2, 3.0, 5.6, 12.6, H_ROUND, K_WINDOW, 3, 6, glass(430, sd + 1, 0.4), 0.3};
        facade(mb, wp, 0, L, FY, 1.2, ops, n, BASE, SASH, TC); facade(mb, wp, 0, L, 1.2, DY, ops, n, BR, SASH, TC);
        shaped_gable(mb, wp, L / 2, L / 2 - 0.6, DY, 2.6, BR, TC, GABLE_MISSION, 16, 0.5);
        if (NEAR) { surround(mb, wp, ops[1], 0.3, 0.06, TC, false); band(mb, wp, -0.1, L + 0.1, DY - 0.4, DY, 0.15, TC); surround(mb, wp, ops[0], 0.35, 0.1, TC); }
        wq(mb, sd > 0 ? wS(HA, DA, DB1) : wS(-DA, -HA, DB1), 0, FY, DA - HA, DY, BR); wq(mb, sd > 0 ? wN(HA, DA, DB0) : wN(-DA, -HA, DB0), 0, FY, DA - HA, DY, BR);
        deck(mb, sd > 0 ? HA - 1.0 : -DA, sd > 0 ? DA : -HA + 1.0, DB0, DB1, DY - 0.3);
    }
    gabled(mb, -HA, HA, HB0, HB1, HY, 2.6, 0.45, 0, false, RF, BR, scale(RF, 0.8), false);
    // ---- the north pavilion ----
    {
        Wall w = wN(-NA, NA, NB0); n = 0;
        for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) ops[n++] = win(NA - 7.5 + j * 7.5 + 7.5 - 7.5 + (j - 1) * 0.0, 1.3, 1.7 + 4.4 * k, 3.9 + 4.4 * k, glass(440 + k, j, 0.15), 2, 2, H_FLAT, 0.22);
        facade(mb, w, 0, 2 * NA, FY, 1.2, ops, n, BASE, SASH, TC); facade(mb, w, 0, 2 * NA, 1.2, NY, ops, n, BR, SASH, TC);
        shaped_gable(mb, w, NA, 6.0, NY, 3.2, BR, TC, GABLE_MISSION, 16, 0.45);
        if (NEAR) { band(mb, w, -0.1, 2 * NA + 0.1, NY - 0.45, NY, 0.15, TC); band(mb, w, -0.1, 2 * NA + 0.1, 1.0, 1.25, 0.1, TC); oculus(mb, w, NA, NY + 1.3, 0.55, glass(445, 0, 0.0), TC, 0.18, 4); }
        for (int sd = -1; sd <= 1; sd += 2) {
            w = sd > 0 ? wE(NA, NB0, HB0) : wW(-NA, NB0, HB0); n = 0;
            for (int k = 0; k < 3; k++) ops[n++] = win(3.75, 1.3, 1.7 + 4.4 * k, 3.9 + 4.4 * k, glass(446 + k, sd + 1, 0.15), 2, 2, H_FLAT, 0.22);
            facade(mb, w, 0, HB0 - NB0, FY, 1.2, ops, n, BASE, SASH, TC); facade(mb, w, 0, HB0 - NB0, 1.2, NY, ops, n, BR, SASH, TC);
            if (NEAR) band(mb, w, -0.1, HB0 - NB0 + 0.1, NY - 0.45, NY, 0.15, TC);
        }
        wq(mb, wS(-NA, NA, HB0), 0, HY, 2 * NA, NY, BR);
        deck(mb, -NA, NA, NB0, HB0, NY - 0.6);
        parapet(mb, wN(-NA, NA, NB0), 0, 2 * NA, NY - 0.6, 0.6, 0.3, BR, TC); parapet(mb, wE(NA, NB0, HB0), 0, HB0 - NB0, NY - 0.6, 0.6, 0.3, BR, TC);
        parapet(mb, wW(-NA, NB0, HB0), 0, HB0 - NB0, NY - 0.6, 0.6, 0.3, BR, TC);
    }
    // ---- the front block ----
    {
        const Wall w = wS(-FA, FA, FB1); n = 0; const double c = FA;
        for (int sd = -1; sd <= 1; sd += 2) for (int j = 0; j < 2; j++) {
            const double u = c + sd * (6.9 + j * 4.6);
            for (int k = 0; k < 2; k++) for (int q = -1; q <= 1; q += 2) ops[n++] = win(u + q * 0.65, 1.05, 1.8 + 4.0 * k, 4.2 + 4.0 * k, glass(450 + k, (int)u * 2 + q, 0.2), 1, 2, H_FLAT, 0.22);
        }
        for (int q = -1; q <= 1; q += 2) {
            ops[n++] = Op{c + q * 1.6, 1.45, 0.45, 3.1, H_FLAT, K_DOOR, 2, 1, BRONZE, 0.35};
            ops[n++] = win(c + q * 1.6, 1.3, 4.0, 6.4, glass(452, q + 1, 0.25), 2, 2, H_FLAT, 0.22);
            ops[n++] = Op{c + q * 1.17, 2.05, 9.6, 14.7, H_ROUND, K_WINDOW, 2, 5, glass(453, q + 1, 0.35), 0.3};
        }
        for (int sd = -1; sd <= 1; sd += 2) ops[n++] = Op{c + sd * 9.25, 8.4, 9.0, 14.6, H_FLAT, K_BLIND, 1, 1, Col{0, 0, 0, 255}, 0.1};    // the herringbone panels
        facade(mb, w, 0, 2 * FA, FY, 0.45, ops, n, BASE, SASH, TC);
        facade(mb, w, 0, c - 4.0, 0.45, FT, ops, n, BR, SASH, TC); facade(mb, w, c + 4.0, 2 * FA, 0.45, FT, ops, n, BR, SASH, TC);
        facade(mb, w, c - 4.0, c + 4.0, 0.45, FT + 0.5, ops, n, BR, SASH, TC);
        for (int sd = -1; sd <= 1; sd += 2) shaped_gable(mb, w, c + sd * 9.6, 5.0, FT, 1.5, BR, TC, GABLE_SCROLL, 16, 0.45, false);
        shaped_gable(mb, w, c, 4.0, FT + 0.5, 3.0, BR, TC, GABLE_MISSION, 16, 0.5);
        if (NEAR) {
            for (int sd = -1; sd <= 1; sd += 2) herringbone(mb, w, c + sd * 9.25 - 4.2, c + sd * 9.25 + 4.2, 9.0, 14.6, BR);
            band(mb, w, 0.9, c - 4.6, 0.45, 1.2, 0.06, BASE); band(mb, w, c + 4.6, 2 * FA - 0.9, 0.45, 1.2, 0.06, BASE);
            band(mb, w, -0.3, 1.0, 1.2, FT + 1.2, 0.3, BR); band(mb, w, 2 * FA - 1.0, 2 * FA + 0.3, 1.2, FT + 1.2, 0.3, BR);
            band(mb, w, c - 4.6, c - 3.8, 1.2, FT + 0.9, 0.3, BR); band(mb, w, c + 3.8, c + 4.6, 1.2, FT + 0.9, 0.3, BR);
            band(mb, w, -0.3, 2 * FA + 0.3, 1.0, 1.25, 0.1, TC); band(mb, w, -0.3, 2 * FA + 0.3, FT - 0.5, FT, 0.15, TC);
            // the frontispiece: pilasters, the entablature, the pediment with its shield, urns
            const double pu[4] = {c - 3.35, c - 0.3, c + 0.3, c + 3.35};
            for (int i = 0; i < 4; i++) band(mb, w, pu[i] - 0.28, pu[i] + 0.28, 0.3, 7.0, 0.22, TC);
            band(mb, w, c - 3.8, c + 3.8, 7.0, 7.85, 0.32, TC);
            face(mb, w.W(c - 3.7, 7.85, -0.3), w.W(c + 3.7, 7.85, -0.3), w.W(c, 9.2, -0.3), w.W(c, 9.2, -0.3), TC, w.n);
            face(mb, w.W(c - 3.7, 7.85, -0.3), w.W(c, 9.2, -0.3), w.W(c, 9.2, 0), w.W(c - 3.7, 7.85, 0), scale(TC, 1.05), UP + w.h * -0.3);
            face(mb, w.W(c + 3.7, 7.85, -0.3), w.W(c, 9.2, -0.3), w.W(c, 9.2, 0), w.W(c + 3.7, 7.85, 0), scale(TC, 1.05), UP + w.h * 0.3);
            band(mb, w, c - 0.55, c + 0.55, 7.9, 9.3, 0.42, scale(TC, 0.95));
            for (int sd = -1; sd <= 1; sd += 2) { box(mb, sd * 3.6 - 0.18, sd * 3.6 + 0.18, FB1 + 0.05, FB1 + 0.4, 7.85, 8.25, TC, TC); ball_on(mb, P(sd * 3.6, FB1 + 0.22, 8.55), 0.26, TC); }
            band(mb, w, c - 0.12, c + 0.12, 9.6, 14.7, 0.08, TC);
            surround(mb, w, Op{c, 4.6, 9.55, 15.0, H_ROUND, K_WINDOW, 1, 1, Col{0, 0, 0, 255}, 0.3}, 0.4, 0.12, TC, true);
            band(mb, w, c - 0.4, c + 0.4, 15.0, 15.9, 0.2, TC);                 // the keystone's cartouche
            for (int q = -1; q <= 1; q += 2) wall_lamp(mb, w, c + q * 3.9, 3.0);
            for (int i = 0; i < 3; i++) box(mb, -3.6 + 0.3 * i, 3.6 - 0.3 * i, FB1, FB1 + 1.2 - 0.4 * i, FY, 0.15 * (i + 1), BASE, scale(BASE, 1.05));
        }
        for (int sd = -1; sd <= 1; sd += 2) {
            const Wall ws = sd > 0 ? wE(FA, HB1, FB1) : wW(-FA, HB1, FB1); n = 0;
            for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) ops[n++] = win(2.6 + 5.4 * j, 1.2, 1.8 + 4.3 * k, 4.2 + 4.3 * k, glass(460 + k, j + sd * 5, 0.2), 2, 2, H_FLAT, 0.22);
            facade(mb, ws, 0, FB1 - HB1, FY, 1.2, ops, n, BASE, SASH, TC); facade(mb, ws, 0, FB1 - HB1, 1.2, FT, ops, n, BR, SASH, TC);
            if (NEAR) { band(mb, ws, -0.3, FB1 - HB1 + 0.3, FT - 0.5, FT, 0.15, TC); band(mb, ws, -0.3, FB1 - HB1 + 0.3, 1.0, 1.25, 0.1, TC); }
        }
        wq(mb, wN(-FA, FA, HB1), 0, FY, 2 * FA, FT, scale(BR, 0.95));
        deck(mb, -FA, FA, HB1, FB1, FT - 0.6);
        parapet(mb, wE(FA, HB1, FB1), 0, FB1 - HB1, FT - 0.6, 0.6, 0.3, BR, TC); parapet(mb, wW(-FA, HB1, FB1), 0, FB1 - HB1, FT - 0.6, 0.6, 0.3, BR, TC);
        parapet(mb, wN(-FA, FA, HB1), 0, 2 * FA, FT - 0.6, 0.6, 0.3, BR, TC); parapet(mb, wS(-FA, FA, FB1), 0, 2 * FA, FT - 0.6, 0.6, 0.3, BR, TC);
    }
}

// ---- The Administration Building and Jesuit Residence (1922; Paul V. Hyland; gone in 2008) ----
// The building with which the university moved to the lake shore: a range of dark red brick and cream terra cotta facing the lake,
// a raised basement and four storeys of paired windows, a pavilion at each end and one in the middle under shaped Spanish gables
// with crosses, the door in the middle up a double stair under a frontispiece and balconies; wings back to the west at its ends;
// the administration, classrooms, the first library and the Jesuits' rooms. (The architect's rendering of 1922 and a photograph
// of about 1930, Loyola's archives; its range measured on the 1938-39 air photograph; the wings' depth and the heights ESTIMATED.)
void jesuit_residence(MeshBuilder& mb, const SkyCampus& s) {
    const Col BR = c3(s.wall), TC = c3(s.trim), BASE = rgb(0.76, 0.74, 0.68), SASH = rgb(0.84, 0.82, 0.76);
    const double YB = 1.9, FH = 3.75, YC = YB + 4 * FH, PT = YC + 0.9;
    const double A0 = -8.0, A1 = 8.0, PA = 8.6, B0 = -29.0, B1 = 29.0, WA = -17.0, WB = 16.0, EB = 19.0, CB = 2.6;
    static Op ops[260]; int n = 0;
    // a run of wall with storeys of windows at the columns given (pairs or singles); `rooms`: how many are lit after dark
    auto run = [&](const Wall& w, double u0, double u1, const double* us, int nu, bool pairs, int salt, double rooms) {
        n = 0;
        for (int i = 0; i < nu; i++) {
            for (int k = 0; k < 4; k++) {
                const double y0 = YB + k * FH + 0.85;
                if (pairs) for (int j = -1; j <= 1; j += 2) ops[n++] = win(us[i] + j * 0.62, 1.0, y0, y0 + 2.3, glass(salt + k, i * 2 + (j > 0), rooms), 1, 2, H_FLAT, 0.2);
                else ops[n++] = win(us[i], 1.15, y0, y0 + 2.3, glass(salt + k, i, rooms), 1, 2, H_FLAT, 0.2);
            }
            ops[n++] = win(us[i], pairs ? 2.2 : 1.1, 0.35, 1.45, glass(salt + 9, i, 0.08), 2, 1, H_FLAT, 0.22);
        }
        facade(mb, w, u0, u1, FY, YB, ops, n, BASE, SASH, Col{0, 0, 0, 0});
        facade(mb, w, u0, u1, YB, PT, ops, n, BR, SASH, TC);
        if (!NEAR) return;
        rusticate(mb, w, u0, u1, FY, YB, BASE);
        band(mb, w, u0, u1, YB - 0.2, YB + 0.1, 0.1, TC);
        band(mb, w, u0, u1, YB + FH - 0.25, YB + FH + 0.05, 0.06, TC);
        band(mb, w, u0, u1, YC - 0.45, YC, 0.18, TC); band(mb, w, u0, u1, PT - 0.25, PT, 0.12, TC);
        for (int i = 0; i < nu; i++) for (int k = 0; k < 4; k++) {
            const double y1 = YB + k * FH + 3.15, hw = pairs ? 1.4 : 0.75;
            band(mb, w, us[i] - hw, us[i] + hw, y1, y1 + 0.22, 0.04, TC);
        }
    };
    // ---- the front to the lake: the end pavilions, the runs between, the middle pavilion and its stair ----
    {
        const double p3[3] = {1.6, 5.0, 8.4}, four[4] = {2.2, 6.3, 10.2, 14.2};
        for (int e = 0; e < 2; e++) {
            const double b0 = e ? EB : B0, b1 = e ? B1 : -EB;
            const Wall w = wE(PA, b0, b1);
            run(w, 0, b1 - b0, p3, 3, false, 500 + e * 10, 0.45);
            shaped_gable(mb, w, (b1 - b0) / 2, (b1 - b0) / 2 - 0.3, PT, 5.4, BR, TC, GABLE_SCROLL, 16, 0.45, false);
            if (NEAR) {
                for (int sd = -1; sd <= 1; sd += 2) band(mb, w, (b1 - b0) / 2 + sd * 1.05 - 0.3, (b1 - b0) / 2 + sd * 1.05 + 0.3, YB, YC, 0.1, scale(TC, 0.97));     // the stone frame up the middle
                for (int k = 0; k < 4; k++) band(mb, w, (b1 - b0) / 2 - 0.75, (b1 - b0) / 2 + 0.75, YB + k * FH + 3.15, YB + k * FH + (k < 3 ? FH + 0.85 : 3.6), 0.06, scale(TC, 0.95));
                for (int k = 1; k < 4; k++) box(mb, PA, PA + 0.8, (b0 + b1) / 2 - 1.1, (b0 + b1) / 2 + 1.1, YB + k * FH + 0.6, YB + k * FH + 0.85, TC, TC);
                const V3 cr = w.W((b1 - b0) / 2, PT + 5.4 + 0.2, 0.2);                                   // the cross
                face(mb, cr + w.h * -0.1, cr + w.h * 0.1, cr + w.h * 0.1 + UP * 1.6, cr + w.h * -0.1 + UP * 1.6, TC, w.n);
                face(mb, cr + w.h * -0.5 + UP * 1.0, cr + w.h * 0.5 + UP * 1.0, cr + w.h * 0.5 + UP * 1.2, cr + w.h * -0.5 + UP * 1.2, TC, w.n);
                Op niche = Op{(b1 - b0) / 2, 1.1, PT + 1.2, PT + 3.6, H_ROUND, K_BLIND, 1, 1, Col{0, 0, 0, 255}, 0.3};
                opening(mb, w, niche, BR, SASH, TC); surround(mb, w, niche, 0.2, 0.05, TC);
            }
            wq(mb, e ? wN(A1, PA, EB) : wS(A1, PA, -EB), 0, PA - A1, FY, PT, scale(BR, 0.92));
            const Wall wr = wE(A1, e ? CB : -EB, e ? EB : -CB);
            run(wr, 0, EB - CB, four, 4, true, 520 + e * 10, 0.45);
        }
        const Wall w = wE(PA, -CB, CB); n = 0;
        ops[n++] = Op{CB, 1.8, YB, YB + 2.9, H_ROUND, K_DOOR, 2, 1, glass(540, 0, 0.6), 0.4};
        for (int k = 1; k < 4; k++) for (int j = -1; j <= 1; j += 2) ops[n++] = win(CB + j * 0.62, 1.0, YB + k * FH + 0.85, YB + k * FH + 3.15, glass(541 + k, j + 1, 0.5), 1, 2, H_FLAT, 0.2);
        facade(mb, w, 0, 2 * CB, FY, YB, ops, n, BASE, SASH, TC); facade(mb, w, 0, 2 * CB, YB, PT, ops, n, BR, SASH, TC);
        shaped_gable(mb, w, CB, CB - 0.2, PT, 3.4, BR, TC, GABLE_MISSION, 16, 0.45);
        wq(mb, wN(A1, PA, -CB), 0, PA - A1, FY, PT, scale(BR, 0.92)); wq(mb, wS(A1, PA, CB), 0, PA - A1, FY, PT, scale(BR, 0.92));
        if (NEAR) {
            band(mb, w, CB - 2.0, CB - 0.9, YB, YB + 2 * FH + 0.4, 0.15, TC); band(mb, w, CB + 0.9, CB + 2.0, YB, YB + 2 * FH + 0.4, 0.15, TC);     // the frontispiece
            band(mb, w, CB - 0.9, CB + 0.9, YB + 3.3, YB + FH + 0.85, 0.15, TC); band(mb, w, CB - 0.9, CB + 0.9, YB + FH + 3.15, YB + 2 * FH + 0.4, 0.15, TC);
            surround(mb, w, ops[0], 0.3, 0.2, scale(TC, 1.04));
            band(mb, w, CB - 2.3, CB + 2.3, YB + 2 * FH + 0.4, YB + 2 * FH + 0.9, 0.3, TC);
            box(mb, PA, PA + 1.1, -1.9, 1.9, YB + 2 * FH + 0.4, YB + 2 * FH + 0.6, TC, TC);             // the balcony and its rail
            for (int i = 0; i < 9; i++) box(mb, PA + 0.95, PA + 1.05, -1.8 + 0.45 * i - 0.04, -1.8 + 0.45 * i + 0.04, YB + 2 * FH + 0.6, YB + 2 * FH + 1.5, TC, TC);
            box(mb, PA + 0.9, PA + 1.1, -1.9, 1.9, YB + 2 * FH + 1.45, YB + 2 * FH + 1.6, TC, TC);
            rusticate(mb, w, 0, 2 * CB, FY, YB, BASE);
            for (int i = 0; i < 7; i++) {                                // the double stair up to the door
                const double y = YB * (i + 1) / 7.0;
                for (int sd = -1; sd <= 1; sd += 2) box(mb, PA + 0.4, PA + 2.6, sd * (CB + 4.2 - 0.45 * i) - 0.45, sd * (CB + 4.2 - 0.45 * i) + 0.45, FY, y, scale(BASE, 0.95 + 0.01 * i), BASE);
            }
            box(mb, PA, PA + 2.6, -CB - 1.2, CB + 1.2, FY, YB, BASE, scale(BASE, 1.05));
            for (int sd = -1; sd <= 1; sd += 2) box(mb, PA + 2.45, PA + 2.6, sd * (CB + 4.6) - 1.7 - (sd > 0 ? 0 : 0), sd * (CB + 4.6) + 1.7, YB, YB + 0.9, BASE, BASE);
            wall_lamp(mb, w, CB - 1.5, YB + 2.6); wall_lamp(mb, w, CB + 1.5, YB + 2.6);
        }
    }
    // ---- the ends, the back between the wings, the wings' faces ----
    {
        const double e8[8] = {1.6, 4.6, 7.6, 10.6, 13.6, 16.6, 19.6, 22.6}, b8[8] = {2.0, 6.0, 10.0, 14.0, 18.0, 22.0, 26.0, 30.0}, w3[3] = {2.2, 6.5, 10.8}, w2[2] = {2.3, 6.7};
        run(wS(WA, PA, B1), 0, PA - WA, e8, 8, false, 550, 0.45);
        run(wN(WA, PA, B0), 0, PA - WA, e8, 8, false, 560, 0.45);
        run(wW(A0, -WB, WB), 0, 2 * WB, b8, 8, false, 570, 0.4);
        run(wW(WA, B0, -WB), 0, B1 - WB, w3, 3, false, 580, 0.45); run(wW(WA, WB, B1), 0, B1 - WB, w3, 3, false, 590, 0.45);
        run(wS(WA, A0, -WB), 0, A0 - WA, w2, 2, false, 600, 0.4); run(wN(WA, A0, WB), 0, A0 - WA, w2, 2, false, 610, 0.4);
        deck(mb, WA, A1, B0, -WB, YC); deck(mb, A0, A1, -WB, WB, YC); deck(mb, WA, A1, WB, B1, YC); deck(mb, A1, PA, B0, B1, YC);
        const double T = 0.35, h = PT - YC;
        parapet(mb, wS(WA, PA, B1), 0, PA - WA, YC, h, T, BR, TC); parapet(mb, wN(WA, PA, B0), 0, PA - WA, YC, h, T, BR, TC);
        parapet(mb, wW(A0, -WB, WB), 0, 2 * WB, YC, h, T, BR, TC); parapet(mb, wW(WA, B0, -WB), 0, B1 - WB, YC, h, T, BR, TC); parapet(mb, wW(WA, WB, B1), 0, B1 - WB, YC, h, T, BR, TC);
        parapet(mb, wS(WA, A0, -WB), 0, A0 - WA, YC, h, T, BR, TC); parapet(mb, wN(WA, A0, WB), 0, A0 - WA, YC, h, T, BR, TC);
        parapet(mb, wE(PA, B0, B1), 0, B1 - B0, YC, h, T, BR, TC);
        box(mb, -3.0, -1.2, -6.0, -4.2, YC, PT + 2.4, scale(BR, 0.9), TAR); box(mb, -3.0, -1.2, 4.2, 6.0, YC, PT + 2.4, scale(BR, 0.9), TAR);
    }
}

// ---- Mundelein College's library: the Wheeler house (1909; William Carbys Zimmerman), Piper Hall today ----
// A Prairie box of rough-faced white marble, two storeys and an attic under a low hipped roof of green glazed tile on wide eaves,
// tall marble chimneys, the door under a portico of two columns on a terrace with a stone balustrade facing Sheridan Road; a
// service wing behind, a bay towards the lake. Mundelein College's library from 1934. (Photographs of today; the plan OpenStreetMap's.)
void piper(MeshBuilder& mb, const SkyCampus& s) {
    const Col MB = c3(s.wall), TR = c3(s.trim), TILE = c3(s.roof), SASH = rgb(0.17, 0.28, 0.21), SOFFIT = rgb(0.30, 0.42, 0.34);
    const double A0 = -10.5, A1 = 12.9, B0 = -7.5, B1 = 12.5, YF = 1.0, YM = 5.2, YE = 9.3;
    static Op ops[80]; int n = 0;
    auto coursed = [&](const Wall& w, double u0, double u1, double y0, double y1) {     // the marble's coursing, rough and uneven
        if (!NEAR) return;
        for (double y = y0 + 0.45; y < y1 - 0.2; y += 0.5 + 0.1 * hash2((int)(y * 10), SEED)) wq(mb, w, u0, y, u1, y + 0.035, scale(MB, 0.94), -0.005);
    };
    auto storeys = [&](const Wall& w, double L, const double* lower, int nl, const double* upper, int nu, int salt) {
        n = 0;
        for (int i = 0; i < nl; i++) ops[n++] = win(lower[i], 1.3, YF + 0.7, YF + 3.2, glass(salt, i, 0.55), 2, 2, H_FLAT, 0.25);
        for (int i = 0; i < nu; i++) ops[n++] = win(upper[i], 1.15, YM + 0.75, YM + 2.85, glass(salt + 1, i, 0.3), 2, 2, H_FLAT, 0.25);
        facade(mb, w, 0, L, FY, YE, ops, n, MB, SASH, TR);
        coursed(w, 0, L, FY, YE);
        if (NEAR) { band(mb, w, -0.1, L + 0.1, FY, YF, 0.08, scale(MB, 0.94)); band(mb, w, -0.1, L + 0.1, YM - 0.1, YM + 0.15, 0.05, TR); }
    };
    const double sl[4] = {3.0, 13.6, 17.3, 21.0}, su[5] = {2.8, 6.4, 13.6, 17.3, 21.0}, el[4] = {3.0, 7.5, 12.0, 16.5}, eu[4] = {3.0, 7.5, 12.0, 16.5}, wl[2] = {3.0, 17.0}, wu[3] = {3.0, 10.0, 17.0}, nl[2] = {14.0, 20.5};
    storeys(wS(A0, A1, B1), A1 - A0, sl, 4, su, 5, 700);
    {   // the middle of the front: the door and a triple window over it
        const Wall w = wS(A0, A1, B1); n = 0;
        ops[n++] = Op{8.5, 1.6, YF, YF + 2.6, H_FLAT, K_DOOR, 2, 1, BRONZE, 0.3};
        ops[n++] = win(10.2, 3.3, YM + 0.75, YM + 2.85, glass(702, 0, 0.3), 3, 2, H_FLAT, 0.25);
        if (NEAR) for (int i = 0; i < 2; i++) { opening(mb, w, ops[i], MB, SASH, TR); }
    }
    storeys(wE(A1, B0, B1), B1 - B0, el, 4, eu, 4, 710);
    storeys(wW(A0, B0, B1), B1 - B0, wl, 2, wu, 3, 720);
    storeys(wN(A0, A1, B0), A1 - A0, nl, 2, nl, 2, 730);
    hip(mb, A0, A1, B0, B1, YE, 4.0, 1.55, TILE, SOFFIT, 0.5);
    // the service wing behind, the bay to the west, the sun room towards the lake
    box(mb, -9.4, -1.1, -16.4, B0, FY, 7.6, MB, TILE, false);
    hip(mb, -9.4, -1.1, -16.4, B0 + 0.5, 7.6, 2.6, 1.1, TILE, SOFFIT, 0.5);
    {
        const Wall w = wN(-9.4, -1.1, -16.4); n = 0;
        for (int i = 0; i < 3; i++) { ops[n++] = win(1.6 + 2.55 * i, 1.0, 1.4, 3.4, glass(740, i, 0.3), 2, 2, H_FLAT, 0.2); ops[n++] = win(1.6 + 2.55 * i, 1.0, 4.6, 6.4, glass(741, i, 0.2), 2, 2, H_FLAT, 0.2); }
        facade(mb, w, 0, 8.3, FY, 7.6, ops, n, MB, SASH, TR); coursed(w, 0, 8.3, FY, 7.6);
    }
    box(mb, -12.9, A0, -1.8, 4.5, FY, 4.6, MB, TAR);
    if (NEAR) box(mb, -13.05, A0, -1.95, 4.65, 4.6, 5.0, TR, TR);
    {
        const Wall w = wW(-12.9, -1.8, 4.5); n = 0;
        for (int i = 0; i < 3; i++) ops[n++] = win(1.2 + 1.95 * i, 1.4, YF + 0.6, YF + 3.0, glass(745, i, 0.5), 2, 2, H_FLAT, 0.2);
        facade(mb, w, 0, 6.3, FY, 4.6, ops, n, MB, SASH, TR);
    }
    box(mb, 4.2, 9.8, -11.8, B0, FY, 4.4, MB, TAR, true);
    {
        const Wall w = wN(4.2, 9.8, -11.8); n = 0;
        for (int i = 0; i < 3; i++) ops[n++] = win(1.0 + 1.8 * i, 1.4, YF + 0.5, YF + 3.0, glass(746, i, 0.5), 2, 2, H_FLAT, 0.2);
        facade(mb, w, 0, 5.6, FY, 4.4, ops, n, MB, SASH, TR);
        if (NEAR) for (int i = 0; i < 12; i++) box(mb, 4.3 + i * 0.47, 4.4 + i * 0.47, -11.75, -11.65, 4.4, 5.1, TR, TR);
        if (NEAR) box(mb, 4.2, 9.8, -11.8, -11.6, 5.05, 5.2, TR, TR);
    }
    // the terrace before the front, its balustrade, the steps, the portico of two columns under a little tiled roof
    box(mb, -9.3, 5.2, B1, 16.0, FY, YF - 0.05, scale(MB, 0.95), rgb(0.70, 0.68, 0.62));
    if (NEAR) {
        for (double a = -9.1; a < 5.1; a += 0.42) if (a < -4.8 || a > 0.9) box(mb, a - 0.07, a + 0.07, 15.75, 15.9, YF, YF + 0.75, TR, TR);
        box(mb, -9.3, -4.6, 15.65, 16.0, YF + 0.75, YF + 0.9, TR, TR); box(mb, 1.0, 5.2, 15.65, 16.0, YF + 0.75, YF + 0.9, TR, TR);
        for (int i = 0; i < 3; i++) box(mb, -4.5, 0.8, 16.0 + 0.35 * i, 16.35 + 0.35 * i, FY, YF - 0.33 * (i + 1) + 0.33, scale(MB, 0.95), rgb(0.70, 0.68, 0.62));
    }
    for (int k = 0; k < 2; k++) {
        const double a = k ? -0.1 : -3.9; const double rr[] = {0.24, 0.21}, yy[] = {YF, 4.4};
        lathe(mb, a, 15.4, rr, yy, 2, NEAR ? 12 : 6, scale(MB, 1.03));
        box(mb, a - 0.3, a + 0.3, 15.1, 15.7, 4.4, 4.6, TR, TR);
    }
    hip(mb, -4.6, 0.6, B1, 15.9, 4.7, 0.9, 0.35, TILE, SOFFIT, 0.5);
    // the chimneys, and dormers in the roof
    const double ch[3][2] = {{-7.0, -4.0}, {9.0, -2.5}, {-5.0, 9.0}};
    for (int i = 0; i < 3; i++) {
        box(mb, ch[i][0] - 0.7, ch[i][0] + 0.7, ch[i][1] - 0.45, ch[i][1] + 0.45, YE, 15.6, MB, TAR); if (i == 0) smoke_from(P(ch[i][0], ch[i][1], 15.6), 0.45, SMOKE_HOUSE);      // (one of the three in use)
        if (NEAR) box(mb, ch[i][0] - 0.82, ch[i][0] + 0.82, ch[i][1] - 0.57, ch[i][1] + 0.57, 15.2, 15.5, TR, TR);
    }
    if (NEAR) {
        box(mb, 0.2, 2.4, 9.6, 11.4, YE + 0.8, YE + 2.0, MB, TAR, false);
        hip(mb, 0.2, 2.4, 9.6, 11.6, YE + 2.0, 0.6, 0.3, TILE, SOFFIT, 0.5);
        face(mb, P(0.5, 11.42, YE + 1.0), P(2.1, 11.42, YE + 1.0), P(2.1, 11.42, YE + 1.8), P(0.5, 11.42, YE + 1.8), glass(750, 0, 0.2), Z);
    }
}

void stub(MeshBuilder& mb, const SkyTier& t, const SkyCampus& s) { box(mb, -t.ew / 4, t.ew / 4, -t.ns / 4, t.ns / 4, FY, t.y1, c3(s.wall), c3(s.roof)); }
}   // namespace

const SkyCampus* skyline_campus(int b) { for (int i = 0; i < NSKYLINE_CAMPUS; i++) if (SKYLINE_CAMPUS[i].building == b) return &SKYLINE_CAMPUS[i]; return nullptr; }
void campus_model(MeshBuilder& mb, const SkyTier& t, const SkyCampus& s, V3 c, bool close, double foot) {
    const double r = s.rot * PI / 180;
    C = c; X = V3{m_cos(r), 0, m_sin(r)}; Z = V3{-m_sin(r), 0, m_cos(r)};
    NEAR = close; FY = -m_max(foot, 0.5); SEED = s.building * 7 + 3;
    switch (s.style) {
        case CAMPUS_MUNDELEIN: mundelein(mb, s); break;
        case CAMPUS_CUDAHY_SCIENCE: cudahy_science(mb, s); break;
        case CAMPUS_DUMBACH: dumbach(mb, s); break;
        case CAMPUS_LIBRARY: library(mb, s); break;
        case CAMPUS_GYM: gym(mb, s); break;
        case CAMPUS_JESUIT_RESIDENCE: jesuit_residence(mb, s); break;
        case CAMPUS_PIPER: piper(mb, s); break;
        default: stub(mb, t, s); break;
    }
}
