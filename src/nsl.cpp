// The North Shore Line's standard steel cars and the trains made of them.
//
// Cars: the Pullman and Standard Steel coaches of 1928-30 (737-776), as they ran in 1950
// after their "Skokie Valley modernization" of 1940-50. From the CERA bulletin's drawings of
// coaches 752-776 (3.5 mm to the foot, read off photographs of the pages, so good to a few
// centimetres at best) and its dimension tables: 55 ft 3 1/4 in over anticlimbers, a body
// of 44 ft 2 1/2 in between platforms of 5 ft 6 3/8 in, 8 ft 8 in over sheathing, side sill
// 3 ft 4 3/4 in and trolley boards 12 ft 7 7/8 in above the rail, truck centres 32 ft 8 in,
// 7 ft wheelbase, 36 in wheels. The body is fifteen bays of about 2 ft 11 in: eleven
// windows, a blank bay (which got a louvred panel when the roof ventilators came off in the
// modernization), and three windows of the smoking room. Two windows of one side are the
// lavatory's, frosted. The ends are three flat faces with a train door between two windows.
// Car 420 (the observation car of 1928, vestibuled and made a 58-seat motor coach in 1943)
// keeps its nine wide parlour windows on 4 ft 7 in centres. The dining cars 418-419 had six
// wide windows and a bank of high kitchen windows; trailers, without poles.
// Paint as in 1950 ("Greenliner", from the bulletin's caption): green sides, letterboards
// and side doors; pearl grey through the side and end windows; bright red end doors,
// vestibule corner posts and three narrow bands the length of the car; grey roof, black
// below. Shades by eye. Lettering in strokes (no textures).
//
// Service: north of Howard Street only. Milwaukee limiteds each hour, calling at Dempster
// Street, Downey's, North Chicago Junction, Edison Court and Zion; Mundelein locals each
// hour calling at every station to Deerpath and leaving the line at South Upton Junction.
// The minutes are those of trains 401 and 701 in the timetable of 5 June 1949; that the
// same minutes repeat every hour from 6 a.m. to midnight is ASSUMED, as are the lengths of
// the trains (limiteds 3 cars, 5 in the rush hours; locals 2). Car 420 ran in suburban
// service: it rides in some of the locals. The dining cars were spares by 1950: one rides
// in a single evening limited, standing in for the tavern-lounge cars 415 and 417, which are
// not modelled. ASSUMED.
#include "nsl.h"
#include "lettering.h"
#include "limits.h"
#include "freight_run.h"
#include "freight_move.h"

const double CAR_L = 16.85, CAR_W = 2.64, CAR_GAP = 0.60, TRUCK_C = 9.96;
const double SILL = 1.035, FLOOR = 1.19, BELT = 2.10, HEAD = 2.86, EAVE = 3.18, RISE = 0.52;
const double PLATFORM = 1.686, BAY = 0.8983;
// (the trains are placed by the timetable: no running constants here)

static void bx(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 a = {lo.x, lo.y, lo.z}, b = {hi.x, lo.y, lo.z}, cc = {hi.x, lo.y, hi.z}, d = {lo.x, lo.y, hi.z}, up = {0, hi.y - lo.y, 0};
    mb.quad(a, b, b + up, a + up, c); mb.quad(b, cc, cc + up, b + up, scale(c, 0.85)); mb.quad(cc, d, d + up, cc + up, c); mb.quad(d, a, a + up, d + up, scale(c, 0.85));
    mb.quad(b + up, cc + up, d + up, a + up, c); mb.quad(b, a, d, cc, scale(c, 0.6));
}
struct P2x { double x, z; };
enum { OP_WINDOW, OP_DOOR, OP_FROSTED };
struct Opening { double t0, t1, y0, y1; int kind; };
struct Paint { Col low, band, top, glass, sash, line; };
// One wall from P to Q with the outside on the left hand, its openings cut through.
static void wall(MeshBuilder& mb, P2x P, P2x Q, const Opening* op, int nop, double yLow, double yTop, const Paint& pt, double inset, bool inner, bool glass) {
    double len = m_sqrt((Q.x - P.x) * (Q.x - P.x) + (Q.z - P.z) * (Q.z - P.z));
    V3 d = {(Q.x - P.x) / len, 0, (Q.z - P.z) / len}, out = {d.z, 0, -d.x};
    V3 o = V3{P.x, 0, P.z} - out * inset;
    auto rect = [&](double t0, double t1, double y0, double y1, Col c, bool blend = false, double off = 0) {
        if (t1 - t0 < 1e-4 || y1 - y0 < 1e-4) return;
        V3 a = o + d * t0 + out * off, b = o + d * t1 + out * off; a.y = b.y = y0; V3 up = {0, y1 - y0, 0};
        if (inner) mb.quad(b, a, a + up, b + up, c, blend); else mb.quad(a, b, b + up, a + up, c, blend);
    };
    rect(0, len, yLow, BELT, pt.low); rect(0, len, HEAD, yTop, pt.top);
    if (!inner) { rect(0, len, BELT - 0.035, BELT, pt.line, false, 0.006); rect(0, len, HEAD, HEAD + 0.035, pt.line, false, 0.006); rect(0, len, yLow + 0.02, yLow + 0.055, pt.line, false, 0.006); }      // the three red bands
    double t = 0;
    for (int k = 0; k < nop; k++) {
        const Opening& w = op[k];
        Col around = w.kind == OP_DOOR && !inner ? pt.low : pt.band;                 // a side door is green through its windows
        rect(t, w.t0, BELT, HEAD, pt.band);
        rect(w.t0, w.t1, BELT, w.y0, around); rect(w.t0, w.t1, w.y1, HEAD, around);
        if (w.kind == OP_DOOR && !inner) {
            rect(w.t0 - 0.13, w.t0, BELT, HEAD, pt.low, false, 0.004); rect(w.t1, w.t1 + 0.13, BELT, HEAD, pt.low, false, 0.004);         // its stiles
            rect(w.t0 - 0.13, w.t0 - 0.11, yLow, HEAD, scale(pt.low, 0.6), false, 0.008); rect(w.t1 + 0.11, w.t1 + 0.13, yLow, HEAD, scale(pt.low, 0.6), false, 0.008);      // the joint round the leaf
            double tm = (w.t0 + w.t1) / 2; rect(tm - 0.04, tm + 0.04, w.y0, w.y1, pt.low, false, -0.01);                                 // two panes
        }
        rect(w.t0, w.t0 + 0.03, w.y0, w.y1, pt.sash, false, -0.02); rect(w.t1 - 0.03, w.t1, w.y0, w.y1, pt.sash, false, -0.02);
        rect(w.t0, w.t1, w.y0, w.y0 + 0.03, pt.sash, false, -0.02); rect(w.t0, w.t1, w.y1 - 0.03, w.y1, pt.sash, false, -0.02);
        if (w.kind == OP_FROSTED) rect(w.t0, w.t1, w.y0, w.y1, inner ? pt.band : rgb(0.78, 0.81, 0.79), false, -0.03);
        else if (glass) rect(w.t0, w.t1, w.y0, w.y1, pt.glass, true, -0.03);
        t = w.t1;
    }
    rect(t, len, BELT, HEAD, pt.band);
}
static void wheel(MeshBuilder& mb, double xc, double y, double z, double r, double ht, Col tyre, Col face) {
    const int N = 12;
    for (int k = 0; k < N; k++) {
        double a0 = 2 * PI * k / N, a1 = 2 * PI * (k + 1) / N;
        V3 p0 = {xc - ht, y + r * m_sin(a0), z + r * m_cos(a0)}, p1 = {xc - ht, y + r * m_sin(a1), z + r * m_cos(a1)}, wd = {2 * ht, 0, 0};
        mb.quad(p0, p1, p1 + wd, p0 + wd, tyre);
        V3 c0 = {xc - ht, y, z};
        mb.quad(c0, p1, p0, c0, face); mb.quad(c0 + wd, p0 + wd, p1 + wd, c0 + wd, face);
    }
}
// Block capitals and figures as strokes on a grid 4 wide and 6 high ('a' = 0 .. 'm' = 6, in halves).
// windows and doors of one side, from the front end of the car; the side wall starts 0.60 m in
static int side_openings(int type, Opening* op, double hs, bool rightSide) {
    double z[24][4]; int kd[24]; int n = 0;
    auto add = [&](double z0, double z1, double y0, double y1, int kind) { z[n][0] = z0; z[n][1] = z1; z[n][2] = y0; z[n][3] = y1; kd[n] = kind; n++; };
    const double wy0 = BELT + 0.04, wy1 = HEAD - 0.04;
    add(0.80, 1.50, wy0 + 0.04, wy1, OP_DOOR);                        // the vestibule door, two panes
    if (type == 0) {
        for (int k = 0; k < 15; k++) {
            if (k == 11) continue;                                    // the blank bay with its louvres
            add(PLATFORM + k * BAY + 0.10, PLATFORM + k * BAY + 0.80, wy0, wy1, rightSide && (k == 9 || k == 10) ? OP_FROSTED : OP_WINDOW);
        }
    } else if (type == 1) for (int k = 0; k < 9; k++) add(PLATFORM + 0.42 + k * 1.397, PLATFORM + 0.42 + k * 1.397 + 1.17, wy0, wy1, OP_WINDOW);
    else {
        for (int k = 0; k < 6; k++) add(PLATFORM + 0.35 + k * 1.473, PLATFORM + 0.35 + k * 1.473 + 1.20, wy0, wy1, OP_WINDOW);
        for (int k = 0; k < 4; k++) add(11.25 + k * 0.80, 11.25 + k * 0.80 + 0.55, wy0 + 0.28, wy1, rightSide ? OP_WINDOW : OP_FROSTED);
    }
    add(CAR_L - 1.50, CAR_L - 0.80, wy0 + 0.04, wy1, OP_DOOR);
    double off = CAR_L / 2 - hs;
    for (int k = 0; k < n; k++) {
        int q = rightSide ? k : n - 1 - k;
        double a = z[q][0] - off, b = z[q][1] - off;
        if (!rightSide) { double L = 2 * hs; double a2 = L - b, b2 = L - a; a = a2; b = b2; }
        op[k] = {a, b, z[q][2], z[q][3], kd[q]};
    }
    return n;
}
static void car_meshes(int type, const char* number, Mesh& shell, Mesh& inside, MeshBuilder* keep = nullptr) {      // keep: the inside is handed over as it is built, and no mesh is made (nsl_inside_builder)
    MeshBuilder mb, in;
    const Col green = rgb(0.17, 0.33, 0.23), grey = rgb(0.72, 0.73, 0.70), red = rgb(0.66, 0.11, 0.09), roofc = rgb(0.37, 0.38, 0.39), dark = rgb(0.09, 0.09, 0.10), iron = rgb(0.15, 0.15, 0.16), gold = rgb(0.86, 0.74, 0.36);
    const Col glassc = rgb(0.55, 0.62, 0.62, 0.30);
    const Paint outside = {green, grey, green, glassc, rgb(0.20, 0.24, 0.21), red};
    const Paint endpaint = {green, grey, green, glassc, rgb(0.20, 0.24, 0.21), red};       // grey through the end windows too
    const Paint doorpaint = {red, red, green, glassc, rgb(0.34, 0.08, 0.07), red};         // the train door is red
    const Paint lining = {rgb(0.42, 0.48, 0.44), rgb(0.74, 0.77, 0.71), rgb(0.74, 0.77, 0.71), rgb(0, 0, 0, 0), rgb(0.55, 0.57, 0.54), rgb(0, 0, 0)};      // the painted finish of the modernization: light, greyed green
    const double h = CAR_L / 2, w = CAR_W / 2, hs = h - 0.60, ex = 0.60;
    // the outline in plan: straight sides, then at each end two faces drawn in to the train door's face
    P2x ring[9] = {{w, -hs}, {w, hs}, {ex, h}, {-ex, h}, {-w, hs}, {-w, -hs}, {-ex, -h}, {ex, -h}, {w, -hs}};
    Opening op[24];
    for (int s = 0; s < 8; s++) {
        int n = 0;
        double len = m_sqrt((ring[s + 1].x - ring[s].x) * (ring[s + 1].x - ring[s].x) + (ring[s + 1].z - ring[s].z) * (ring[s + 1].z - ring[s].z));
        bool sideWall = s == 0 || s == 4, endMid = s == 2 || s == 6;
        if (sideWall) n = side_openings(type, op, hs, s == 0);
        else if (endMid) { op[0] = {len * 0.22, len * 0.78, BELT + 0.10, HEAD - 0.06, OP_WINDOW}; n = 1; }      // the train door's window
        else { op[0] = {len * 0.14, len * 0.86, BELT + 0.04, HEAD - 0.04, OP_WINDOW}; n = 1; }                   // the motorman's window, and its fellow
        wall(mb, ring[s], ring[s + 1], op, n, SILL, EAVE, sideWall ? outside : endMid ? doorpaint : endpaint, 0, false, true);
        wall(in, ring[s], ring[s + 1], op, n, FLOOR, HEAD + 0.20, lining, 0.07, true, false);
        // the vestibule corner posts are red
        V3 c = {ring[s].x, 0, ring[s].z};
        bx(mb, V3{c.x - 0.035, SILL, c.z - 0.035}, V3{c.x + 0.035, EAVE, c.z + 0.035}, s == 0 || s == 4 || s == 1 || s == 5 ? red : scale(red, 0.9));
    }
    for (int sd = -1; sd <= 1; sd += 2) {
        double x = sd * (w + 0.010);
        // the road's name on the letterboard, the number toward each end, the herald at the middle
        lettering(mb, sd, x, "CHICAGO NORTH SHORE & MILWAUKEE RAILROAD", 0, HEAD + 0.095, 0.13, 3.4, 0.022, gold);
        for (int e = -1; e <= 1; e += 2) lettering(mb, sd, x, number, e * (hs - 2.3), SILL + 0.42, 0.20, 1.6, 0.030, gold);
        auto strip = [&](double z0, double z1, double y0, double y1, Col c, double off = 0) {
            double xx = x + sd * off;
            if (sd > 0) mb.quad(V3{xx, y0, z0}, V3{xx, y0, z1}, V3{xx, y1, z1}, V3{xx, y1, z0}, c); else mb.quad(V3{xx, y0, z1}, V3{xx, y0, z0}, V3{xx, y1, z0}, V3{xx, y1, z1}, c);
        };
        strip(-0.50, 0.50, SILL + 0.36, SILL + 0.70, scale(green, 0.55));                                        // the herald plate
        lettering(mb, sd, x + sd * 0.004, "NORTH SHORE", 0, SILL + 0.535, 0.085, 1.4, 0.014, gold);
        lettering(mb, sd, x + sd * 0.004, "LINE", 0, SILL + 0.41, 0.075, 1.4, 0.014, gold);
        if (type == 0) {                                                                                         // the louvred panel in the blank bay (as seen from this side)
            double zb = -h + PLATFORM + 11 * BAY, z0 = sd > 0 ? zb + 0.20 : -(zb + 0.70), z1 = z0 + 0.50;
            strip(z0, z1, BELT + 0.10, BELT + 0.48, scale(grey, 0.45));
            for (int k = 0; k < 5; k++) strip(z0 + 0.02, z1 - 0.02, BELT + 0.13 + k * 0.07, BELT + 0.165 + k * 0.07, scale(grey, 0.8), 0.004);
        }
        // side doors: three steps under each, set into the body
        for (int e = -1; e <= 1; e += 2) {
            double z0 = e > 0 ? h - 1.58 : -h + 0.66, z1 = z0 + 0.92;
            for (int k = 0; k < 3; k++) bx(mb, V3{sd > 0 ? w - 0.34 + k * 0.03 : -w - 0.03 - k * 0.0, 0.425 + k * 0.255 - 0.04, z0}, V3{sd > 0 ? w + 0.03 : -w + 0.34 - k * 0.03, 0.425 + k * 0.255, z1}, iron);
            strip(z0 - 0.02, z1 + 0.02, 0.44, SILL, dark, -0.02);                                                // the step well's shadow
        }
    }
    // the arched roof; over each platform it draws in and down to a hood, which carries a ribbed mat
    const double rx[9] = {-1.0, -0.88, -0.66, -0.35, 0, 0.35, 0.66, 0.88, 1.0}, ry[9] = {0, 0.25, 0.40, 0.49, RISE, 0.49, 0.40, 0.25, 0};
    const double rz[8] = {-h - 0.05, -h + 0.45, -h + 1.25, -h + 2.2, h - 2.2, h - 1.25, h - 0.45, h + 0.05}, rw[8] = {ex + 0.10, w * 0.82, w + 0.04, w + 0.05, w + 0.05, w + 0.04, w * 0.82, ex + 0.10}, rh[8] = {0.16, 0.66, 0.93, 1, 1, 0.93, 0.66, 0.16};
    auto roofpt = [&](int j, int k, double lift) { return V3{rx[k] * rw[j], EAVE + ry[k] * rh[j] + lift, rz[j]}; };
    for (int j = 0; j < 7; j++)
        for (int k = 0; k < 8; k++) mb.quad(roofpt(j, k + 1, 0), roofpt(j, k, 0), roofpt(j + 1, k, 0), roofpt(j + 1, k + 1, 0), scale(roofc, 0.9 + 0.1 * ry[k] / RISE));
    for (int k = 0; k < 8; k++) {                           // closed at the very ends
        V3 a0 = roofpt(7, k, 0), b0 = roofpt(7, k + 1, 0); V3 a1 = a0, b1 = b0; a1.y = b1.y = EAVE - 0.02;
        mb.quad(b1, a1, a0, b0, scale(roofc, 0.8));
        auto fl = [&](V3 p) { return V3{p.x, p.y, -p.z}; };
        mb.quad(fl(a1), fl(b1), fl(b0), fl(a0), scale(roofc, 0.8));
    }
    // under the roof the shell is closed at the eaves, to the car's outline: the hood draws in further than the
    // corners of the body do, and through the gap between them the lit ceiling showed from above
    for (int k = 0; k < 8; k++) {
        V3 o = {0, EAVE - 0.004, 0}, p = {ring[k].x, EAVE - 0.004, ring[k].z}, q = {ring[k + 1].x, EAVE - 0.004, ring[k + 1].z}, n = {0, 1, 0};
        u32 v = mb.vert(o, n, scale(roofc, 0.8)); mb.vert(p, n, scale(roofc, 0.8)); mb.vert(q, n, scale(roofc, 0.8));
        mb.tri(v, v + 1, v + 2);
    }
    for (int e = 0; e < 2; e++)                             // the mats: ribs across the hood
        for (int j = e ? 5 : 0; j < (e ? 7 : 2); j++)
            for (int q = 0; q < 4; q++) {
                double t0 = (q + 0.15) / 4, t1 = (q + 0.55) / 4;
                for (int k = 1; k < 7; k++) {
                    V3 a = roofpt(j, k, 0.035) + (roofpt(j + 1, k, 0.035) - roofpt(j, k, 0.035)) * t0, b = roofpt(j, k + 1, 0.035) + (roofpt(j + 1, k + 1, 0.035) - roofpt(j, k + 1, 0.035)) * t0;
                    V3 c2 = roofpt(j, k + 1, 0.035) + (roofpt(j + 1, k + 1, 0.035) - roofpt(j, k + 1, 0.035)) * t1, d = roofpt(j, k, 0.035) + (roofpt(j + 1, k, 0.035) - roofpt(j, k, 0.035)) * t1;
                    mb.quad(b, a, d, c2, scale(roofc, 0.62));
                }
            }
    // on the roof: the trolley boards down the middle, and a pole from a base 15 ft in from each end
    // (trailers have neither). The rear pole is on the wire; the front one is hooked down toward its end.
    if (type != 2) {
        bx(mb, V3{-0.30, EAVE + RISE - 0.01, -h + 2.4}, V3{0.30, EAVE + RISE + 0.05, h - 2.4}, rgb(0.30, 0.26, 0.21));
        for (int e = -1; e <= 1; e += 2) {
            double zb = e * (h - 4.55);
            bx(mb, V3{-0.20, EAVE + RISE + 0.05, zb - 0.26}, V3{0.20, EAVE + RISE + 0.20, zb + 0.26}, iron);
            V3 a = {0, EAVE + RISE + 0.20, zb}, b = V3{0, EAVE + RISE - 0.05, -h + 0.25};
            V3 s2 = {0.022, 0, 0}, u = {0, 0.022, 0};
            if (e < 0) { mb.quad(a - s2, b - s2, b + s2, a + s2, iron); mb.quad(a - u, a + u, b + u, b - u, iron); }     // the rear pole is drawn on the wire (nsl_pole)
            bx(mb, V3{-0.05, EAVE + 0.10, e * (h - 0.08) - 0.03}, V3{0.05, EAVE + 0.34, e * (h - 0.08) + 0.03}, iron);   // the hook at the end
        }
    }
    for (int e = -1; e <= 1; e += 2) {
        for (int sd = -1; sd <= 1; sd += 2) bx(mb, V3{sd * 1.02 - 0.07, HEAD + 0.02, e * (hs + 0.22) - 0.07}, V3{sd * 1.02 + 0.07, HEAD + 0.20, e * (hs + 0.22) + 0.07}, iron);      // marker lamps on the corner posts
        // the headlight, hung on the train door below its window: a round case
        for (int k = 0; k < 10; k++) {
            double a0 = 2 * PI * k / 10, a1 = 2 * PI * (k + 1) / 10, r = 0.17, zc = e * (h + 0.02), zf = e * (h + 0.22), yc = BELT - 0.24;
            V3 p0 = {r * m_cos(a0), yc + r * m_sin(a0), zc}, p1 = {r * m_cos(a1), yc + r * m_sin(a1), zc}, q0 = p0, q1 = p1, cf = {0, yc, zf}; q0.z = q1.z = zf;
            const Col lens = rgb(0.17, 0.18, 0.20);       // unlit: dark glass over the reflector (the lit one at the head of the train is the glow drawn over it; a pale lens made the rear one look lit too)
            if (e > 0) { mb.quad(p0, p1, q1, q0, rgb(0.20, 0.20, 0.21)); mb.quad(cf, q0, q1, cf, lens); } else { mb.quad(p1, p0, q0, q1, rgb(0.20, 0.20, 0.21)); mb.quad(cf, q1, q0, cf, lens); }
        }
        // the anticlimber: three ribs across the end below the floor, and the coupler under it
        for (int k = 0; k < 3; k++) bx(mb, V3{-1.12 + k * 0.03, SILL - 0.14 + k * 0.075, e > 0 ? h - 0.10 : -h - 0.12 - k * 0.0}, V3{1.12 - k * 0.03, SILL - 0.09 + k * 0.075, e > 0 ? h + 0.12 : -h + 0.10}, iron);
        bx(mb, V3{-0.12, 0.72, e > 0 ? h : -h - 0.52}, V3{0.12, 0.96, e > 0 ? h + 0.52 : -h}, dark);
        bx(mb, V3{-0.80, 0.24, e > 0 ? h - 0.30 : -h + 0.22}, V3{0.80, 0.34, e > 0 ? h - 0.22 : -h + 0.30}, iron);       // the guard ahead of the truck
    }
    // under the floor (black): the sill, then battery and control boxes, a resistor case, air tanks
    bx(mb, V3{-w + 0.05, SILL - 0.18, -hs}, V3{w - 0.05, SILL, hs}, dark);
    const double eq[7][4] = {{-1.18, -0.50, -2.9, -1.3}, {0.40, 1.18, -2.6, -0.9}, {-1.18, -0.55, 0.3, 2.6}, {0.42, 1.18, 0.9, 3.1}, {-0.35, 0.35, -0.6, 0.6}, {-1.18, -0.62, -1.1, -0.1}, {0.45, 1.18, -0.6, 0.5}};
    for (auto& q : eq) bx(mb, V3{q[0], 0.36, q[2]}, V3{q[1], SILL - 0.18, q[3]}, rgb(0.11, 0.11, 0.12));
    for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 6; k++) bx(mb, V3{sd * 1.19 - 0.012, 0.50, 1.0 + k * 0.33}, V3{sd * 1.19 + 0.012, SILL - 0.22, 1.0 + k * 0.33 + 0.24}, rgb(0.20, 0.20, 0.21));      // the resistor grids' ribs
    // trucks: 7 ft wheelbase, 36 in wheels, an equaliser bar over the journal boxes, motors on the axles
    for (int e = -1; e <= 1; e += 2) {
        double zc = e * TRUCK_C / 2;
        for (int sd = -1; sd <= 1; sd += 2) {
            bx(mb, V3{sd * 1.00 - 0.06, 0.60, zc - 1.45}, V3{sd * 1.00 + 0.06, 0.74, zc + 1.45}, iron);
            bx(mb, V3{sd * 1.00 - 0.07, 0.30, zc - 0.50}, V3{sd * 1.00 + 0.07, 0.60, zc + 0.50}, iron);
            bx(mb, V3{sd * 1.04 - 0.03, 0.40, zc - 1.05}, V3{sd * 1.04 + 0.03, 0.47, zc + 1.05}, rgb(0.19, 0.19, 0.20));       // the equaliser
            for (int ax = -1; ax <= 1; ax += 2) {
                wheel(mb, sd * 0.745, 0.457, zc + ax * 1.067, 0.457, 0.065, rgb(0.22, 0.22, 0.23), rgb(0.15, 0.15, 0.16));
                bx(mb, V3{sd * 1.00 - 0.10, 0.35, zc + ax * 1.067 - 0.15}, V3{sd * 1.00 + 0.10, 0.60, zc + ax * 1.067 + 0.15}, dark);
            }
        }
        for (int ax = -1; ax <= 1; ax += 2) { bx(mb, V3{-0.72, 0.40, zc + ax * 1.067 - 0.05}, V3{0.72, 0.51, zc + ax * 1.067 + 0.05}, iron); if (type != 2) bx(mb, V3{-0.44, 0.22, zc + ax * 0.56 - 0.32}, V3{0.44, 0.74, zc + ax * 0.56 + 0.32}, dark); }
        bx(mb, V3{-1.04, 0.62, zc - 0.18}, V3{1.04, 0.88, zc + 0.18}, dark);
    }
    // ---- inside: as modernized, a flat lowered ceiling with two rows of bull's-eye lights, luggage racks, walkover seats ----
    const Col floorc = rgb(0.27, 0.24, 0.21), ceilc = rgb(0.84, 0.84, 0.78), bulb = rgb(0.97, 0.94, 0.80, 0), seatc = rgb(0.20, 0.34, 0.27), framec = rgb(0.30, 0.31, 0.30), cloth = rgb(0.90, 0.89, 0.84), rack = rgb(0.62, 0.63, 0.62);
    double iw = w - 0.07, cy = HEAD + 0.20, zf = -h + PLATFORM, zr = h - PLATFORM;
    // floor and ceiling follow the car's outline in plan, drawn in at the ends as the shell is
    // (as plain rectangles their corners stood out through the shell, lit, at each end)
    {
        const double kx = iw / w, kz = (h - 0.07) / h;
        for (int pass = 0; pass < 2; pass++) {
            double y = pass ? cy : FLOOR; Col c = pass ? ceilc : floorc;
            for (int k = 0; k < 8; k++) {
                V3 a = {ring[k].x * kx, y, ring[k].z * kz}, b = {ring[k + 1].x * kx, y, ring[k + 1].z * kz}, o = {0, y, 0}, n = {0, pass ? -1.0 : 1.0, 0};
                u32 v = in.vert(o, n, c); in.vert(a, n, c); in.vert(b, n, c);
                in.tri(v, v + 1, v + 2);
            }
        }
    }
    bx(in, V3{-0.28, FLOOR, zf + 0.1}, V3{0.28, FLOOR + 0.006, zr - 0.1}, rgb(0.34, 0.30, 0.26));                    // the aisle strip
    for (int sd = -1; sd <= 1; sd += 2) {
        for (double z = zf + 0.7; z < zr - 0.4; z += 1.35) bx(in, V3{sd * 0.52 - 0.09, cy - 0.05, z - 0.09}, V3{sd * 0.52 + 0.09, cy - 0.005, z + 0.09}, bulb);
        bx(in, V3{sd > 0 ? iw - 0.34 : -iw, HEAD + 0.01, zf + 0.2}, V3{sd > 0 ? iw : -iw + 0.34, HEAD + 0.03, zr - 0.2}, rack);
    }
    for (int e = -1; e <= 1; e += 2) {                      // platform bulkheads with their doorways; the motorman's corner
        double zb = e > 0 ? zr : zf;
        for (int sd = -1; sd <= 1; sd += 2) bx(in, V3{sd > 0 ? 0.36 : -iw, FLOOR, zb - 0.03}, V3{sd > 0 ? iw : -0.36, cy, zb + 0.03}, lining.band);
        bx(in, V3{-0.36, FLOOR + 1.98, zb - 0.03}, V3{0.36, cy, zb + 0.03}, lining.band);
        double cx = -e * 0.62;                                  // (right-hand as the motorman faces out of that end)
        bx(in, V3{cx < 0 ? cx - 0.14 : cx, FLOOR + 0.80, e * (h - 0.40) - 0.10}, V3{cx < 0 ? cx : cx + 0.14, FLOOR + 1.12, e * (h - 0.40) + 0.10}, dark);      // the controller
    }
    auto seat = [&](double x0, double x1, double z0, double z1, int back) {
        bx(in, V3{m_min(x0, x1) + 0.05, FLOOR, z0 + 0.06}, V3{m_max(x0, x1) - 0.05, FLOOR + 0.40, z1 - 0.06}, framec);
        bx(in, V3{m_min(x0, x1), FLOOR + 0.40, z0}, V3{m_max(x0, x1), FLOOR + 0.50, z1}, seatc);
        bx(in, V3{m_min(x0, x1), FLOOR + 0.50, back < 0 ? z0 : z1 - 0.08}, V3{m_max(x0, x1), FLOOR + 1.04, back < 0 ? z0 + 0.08 : z1}, scale(seatc, 0.9));
        bx(in, V3{m_min(x0, x1) + 0.02, FLOOR + 0.90, back < 0 ? z0 - 0.004 : z1 - 0.084}, V3{m_max(x0, x1) - 0.02, FLOOR + 1.045, back < 0 ? z0 + 0.084 : z1 + 0.004}, cloth);      // head-rest covers
    };
    if (type == 0) {
        for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 15; k++) {
            if (k == 11 || (sd > 0 && (k == 9 || k == 10))) continue;        // the partition's bay; the lavatory
            double z0 = zf + k * BAY + 0.22; seat(sd * 0.30, sd * (iw - 0.02), z0, z0 + 0.48, 1);
        }
        bx(in, V3{0.30, FLOOR, zf + 9 * BAY + 0.05}, V3{iw, cy, zf + 11 * BAY - 0.05}, lining.band);                 // the lavatory
        double zp = zf + 11.5 * BAY;                                                                                 // the smoking room's partition
        bx(in, V3{-iw, FLOOR, zp - 0.025}, V3{-0.36, cy, zp + 0.025}, lining.band); bx(in, V3{0.36, FLOOR, zp - 0.025}, V3{iw, cy, zp + 0.025}, lining.band); bx(in, V3{-0.36, FLOOR + 1.98, zp - 0.025}, V3{0.36, cy, zp + 0.025}, lining.band);
    } else if (type == 1) {
        for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 14; k++) { double z0 = zf + 0.35 + k * 0.90; seat(sd * 0.30, sd * (iw - 0.02), z0, z0 + 0.48, 1); }      // 58 seats in one room
    } else {
        for (int sd = -1; sd <= 1; sd += 2) for (int r = 0; r < 6; r++) {
            double z0 = zf + 0.35 + r * 1.473;
            bx(in, V3{sd * 0.34, FLOOR + 0.70, z0 + 0.22}, V3{sd * (iw - 0.02), FLOOR + 0.76, z0 + 0.98}, cloth);    // a table laid with a cloth
            bx(in, V3{sd * 0.80 - 0.04, FLOOR, z0 + 0.56}, V3{sd * 0.80 + 0.04, FLOOR + 0.70, z0 + 0.64}, framec);
            for (int q = 0; q < 2; q++) { double zq = q ? z0 + 1.04 : z0 - 0.22; bx(in, V3{sd * 0.36, FLOOR, zq}, V3{sd * (iw - 0.04), FLOOR + 0.45, zq + 0.38}, seatc); bx(in, V3{sd * 0.36, FLOOR + 0.45, q ? zq + 0.32 : zq}, V3{sd * (iw - 0.04), FLOOR + 0.95, q ? zq + 0.38 : zq + 0.06}, scale(seatc, 0.9)); }
        }
        bx(in, V3{-iw, FLOOR, -h + 11.0}, V3{0.20, cy, zr - 0.1}, rgb(0.66, 0.67, 0.66));                            // the kitchen, with a passage past it
    }
    if (keep) { *keep = in; mb.clear(); return; }
    shell = mb.finish(); inside = in.finish();
}
static Mesh end_glow(bool rear) {
    MeshBuilder mb;
    if (!rear) halo_cored(mb, V3{0, BELT - 0.24, -CAR_L / 2 - 0.26}, HALO_BEAM, V3{0, 0, -1}, 1.0, rgb(1.0, 0.94, 0.72), 0.85, 0.26, rgb(1.0, 0.98, 0.88));      // (gfx.h, halo: turned to the eye, seen from before the lamp)
    else for (int sd = -1; sd <= 1; sd += 2) halo_cored(mb, V3{sd * 1.02, HEAD + 0.11, CAR_L / 2 + 0.06}, HALO_BEAM, V3{0, 0, 1}, 0.34, rgb(1.0, 0.10, 0.05), 0.75, 0.10, rgb(1.0, 0.35, 0.25), 12);
    return mb.finish();
}

// ---------------------------------------------------------------------------------------
// The trains run to the public timetable of 5 June 1949 (src/gen/timetable.cpp, from
// data/timetable_1949.json): every train of the folder that runs over this line, over as much
// of its run as lies on it. Where a train is at a given moment follows from the clock alone:
// it leaves each stop at its printed time and reaches the next half a minute before that
// stop's time, getting up speed and braking over the first and last sixth of the way.
// Lengths are ASSUMED: a limited three cars (five in the rush hours), an express three, a
// local two; car 420 and a dining car ride in a few of them.
void nsl_init(Nsl& c) {
    static const char* const NUMBER[NSL_TYPES] = {"741", "752", "758", "770", "420", "418"};
    for (int k = 0; k < NSL_TYPES; k++) car_meshes(k < 4 ? 0 : k - 3, NUMBER[k], c.car[k], c.inside[k]);
    c.glow[0] = end_glow(false); c.glow[1] = end_glow(true);
    c.pole = train_pole_mesh(NSL_POLE_LEN, rgb(0.16, 0.16, 0.16));
    c.on = false; c.playerNo = 0; c.room = nullptr; c.free = nullptr; for (double& r : c.reach) r = 0;
    for (int i = 0; i < NSL_MAX_TRAINS; i++) { c.trains[i].live = false; c.trains[i].freight = 0; }
}
static double len_of(const NslTrain& t) { return t.electro ? TRAIN_LENGTH : t.freight ? freight_run_length(t.freight - 1) : t.cars * (CAR_L + CAR_GAP); }
static double run_profile(double u) {                      // distance run, 0..1, against time, 0..1
    const double a = 1.0 / 6;
    if (u <= 0) return 0;
    if (u >= 1) return 1;
    if (u < a) return u * u / (2 * a * (1 - a));
    if (u > 1 - a) return 1 - (1 - u) * (1 - u) / (2 * a * (1 - a));
    return (u - a / 2) / (1 - a);
}
// A train of ours that comes up behind the player's train going the same way waits until it has
// drawn ahead (as the block signals would make it): its run is held, and it goes on late by as much.
//
// A train the player's is overtaking gets out of its way, as an inferior train cleared for a
// superior one: it stops calling, runs on (at up to 80 mph, which these cars could do) to the next
// passing track ahead, stands there off the main track until the player's train has gone by, and
// takes up its timetable again from that place, late. The passing tracks are those CERA Bulletin
// 107's maps show, on their mapped sides (src/gen/passing.cpp, from tools/cera_tracks.py): east of
// the northbound main but for Six Mile's, so a southbound train south of Six Mile has none to go
// to and runs ahead to the end of its run. A track joined to the main at both ends is run into; one
// joined at its far end only is run past and backed into. The public timetable has no such meeting
// (no train is within 18 minutes ahead of an Electroliner north of Howard): it comes of the
// player's train gaining on its time.
//
// (0.3.0 to 0.3.18.) Driven at the limits without a stop, a southbound Electroliner ran into 27 trains in 38 runs, and from 0.3.0 a
// train it would catch that had no passing track to reach in time was taken off the line out of sight, one in sight ran away
// ahead of it, and none was sent out of a station in front of it.
// (0.3.19; the owner, 29 December 2026: "was there only a scheduled train in the way before because I was racing at full speed the
// whole time? i dont know that we should delete trains if there was supposed to be enough time for them to run their route",
// "Put the trains back".) It was: see the first lines of this note. North of the 'L' now:
//   Every train keeps its run. One the player's train gains on makes for a passing track only if it can stand clear in it in time
//   (`makes`, below); with none to reach it goes on by its timetable, calling where it calls, and the train that runs early comes
//   up behind it by the signals. None is taken off the line for the player's train, and none runs away from it.
//   Only this is kept: none is put, as a run begins or at its station, where the player's train itself stands.
static const int TT_MAX = 512;
// (the trains run, the public timetable's and the freights': made by run_tables, below)
static TtTrain* RUN_TRAINS = nullptr; static TtStop* RUN_STOPS = nullptr; static float* RUN_STAND = nullptr;
static int RUN_N = 0, RUN_PUBLIC = 0, RUN_PUBLIC_STOPS = 0;
static const RouteData& way_of(const TtTrain& T) { return line_route_of(T.way); }      // the track a train of the table runs on, from the start of its line
static float TT_DELAY[TT_MAX]; static double NSL_LAST_CLOCK = -1, PL_FRONT = 0, PL_LEN = 0, PL_V = 0; static int PL_DIR = 0;
static unsigned char TT_MODE[TT_MAX];     // 0 to its timetable; 1 making for a passing track or the end of its run; 2 standing in the passing track; 3 its run over early; 4 backing into a passing track joined at one end
static bool TT_ASIDE[TT_MAX];             // takes the passing track where it comes to one
static double TT_POS[TT_MAX]; static float TT_V[TT_MAX]; static signed char TT_SID[TT_MAX];      // which passing track it is making for (-1: none, the end of its run)
// The CTA's trains (after 0.2.63). On the 'L' a train of ours shares its track with the Ravenswood's and the Evanston Express's
// trains and is crossed by others at the junctions. It asks what is ahead (Nsl.room: 30 m short of a car on its track, 35 m
// short of where a CTA train that is not going to stop comes onto its track or crosses it) and comes down to a stand there
// at 0.9 m/s2, as it would for a signal: its timetable's clock runs slow for it by as much as it is held back (TT_DELAY), it
// goes on late by that, and it comes back up to its timetable's speed at 0.7 m/s2 (TT_HV: the speed it is making while it
// is held back or coming back up; -1: running to its timetable). A train about to come out where a CTA train stands (at
// Howard Street, where some runs begin) comes out when the place is clear (TT_OUT: out on the line as last stepped).
static float TT_HV[TT_MAX]; static bool TT_OUT[TT_MAX]; static bool NSL_PLACING = false;
extern const float PASSING_TRACKS[][PASS_N]; extern const int PASSING_NTRACKS;      // src/gen/passing.cpp: from, to, side, ends joined, distance out, turnout length
// The passing tracks as CERA Bulletin 107's maps give them: each beside one main (side +1: east of the northbound; -1: west of the
// southbound) and used by that main's trains only. One joined to the main at both ends is run into and out of. Most are joined
// at one end, the end their trains pass last, so that no switch faces the traffic: a train runs by, stops clear, backs in, and
// leaves forwards.
static double SIDING[16][2], SIDING_TURN[16]; static int SIDING_SIDE[16], SIDING_ENDS[16]; static int NSIDING = -1;
static int ORD_STAGE = 0, ORD_SID = -1, ORD_NO = 0, ORD_TT = -1, PL_RANK = 3; static bool ORD_SEEN = false;
static int rank_of(int kind) { return kind == 3 ? 3 : kind == 0 ? 2 : kind == 1 ? 1 : kind == 4 ? -1 : 0; }      // Electroliner, limited, express, local; a freight is below them all
int nsl_order(double* dist, int* no) {
    if (dist) *dist = ORD_STAGE == 1 && ORD_SID >= 0 ? m_max(0.0, PL_DIR < 0 ? PL_FRONT - SIDING[ORD_SID][1] : SIDING[ORD_SID][0] - PL_FRONT) : 0;
    if (no) *no = ORD_NO;
    return ORD_STAGE;
}
int nsl_sidings(const double (**list)[2]) { *list = SIDING; return NSIDING < 0 ? 0 : NSIDING; }
int nsl_siding_side(int k) { return k >= 0 && k < NSIDING ? SIDING_SIDE[k] : 0; }
int nsl_siding_ends(int k) { return k >= 0 && k < NSIDING ? SIDING_ENDS[k] : 0; }
double nsl_siding_turn(int k) { return k >= 0 && k < NSIDING ? SIDING_TURN[k] : 60.0; }
double nsl_siding_lat(const RouteData& rd, double s, int side) {
    for (int q = 0; q < NSIDING; q++) if (SIDING_SIDE[q] == side && s > SIDING[q][0] && s < SIDING[q][1]) return route_passing_lat(rd, s, PASSING_TRACKS[q]);
    return TRACK_ABSENT;
}
static double SIDING_BLOCKED[16]; static int NBLOCKED = 0;
// a freight stands on it or is coming to it by its job: which, counted from 1 in the table of trains (as the trains were a
// step ago; FREIGHT_NOW: as they are found this step)
static int SIDING_FREIGHT[16], SIDING_FREIGHT_NOW[16];
void nsl_siding_block(double s) { if (s < 0) { NBLOCKED = 0; return; } for (int i = 0; i < NBLOCKED; i++) if (SIDING_BLOCKED[i] == s) return; if (NBLOCKED < 16) SIDING_BLOCKED[NBLOCKED++] = s; }
bool nsl_siding_held(int k) { return (ORD_STAGE == 1 || ORD_STAGE == 2) && k == ORD_SID; }
// ... or while one of the computer's own trains stands in it, put there to let the player's train by
bool nsl_siding_waiting(const Nsl& c, int k) {
    if (k < 0 || k >= NSIDING) return false;
    for (const NslTrain& t : c.trains) if (t.live && t.clear && t.aside && t.s > SIDING[k][0] - 120 && t.s < SIDING[k][1] + 120) return true;
    return false;
}
void nsl_player(Nsl& c, double front, int dir, double len, double v, bool electroliner, bool freight) {
    PL_FRONT = front; PL_DIR = dir; PL_LEN = len; PL_V = v;
    PL_RANK = freight ? -1 : electroliner ? 3 : 0;         // (a freight: below every passenger train, each of which it clears the main for)
    if (!electroliner && !freight) for (int i = 0; i < TT_NTRAINS; i++) if (TT_TRAINS[i].no == c.playerNo) { PL_RANK = rank_of(TT_TRAINS[i].kind); if (PL_RANK == 3) PL_RANK = 2; break; }
}
static void find_sidings() {
    NSIDING = 0;
    for (int q = 0; q < PASSING_NTRACKS && q < 16; q++) { SIDING[NSIDING][0] = PASSING_TRACKS[q][0]; SIDING[NSIDING][1] = PASSING_TRACKS[q][1]; SIDING_SIDE[NSIDING] = PASSING_TRACKS[q][2] > 0 ? 1 : -1; SIDING_TURN[NSIDING] = PASSING_TRACKS[q][PASS_TURN]; SIDING_ENDS[NSIDING++] = (int)PASSING_TRACKS[q][3]; }
}
// A passing track a train going dir can make for from where its front is: beside its own main, far enough ahead to stop for, long
// enough for it, and short of where its run ends; -1 none. One joined at both ends is run into; one joined at its far end only is
// run past and backed into (not with loops == true: the player's train is only ever ordered into one it can run through). way: the line it is on; they are the main line's.
static int siding_ahead(int way, int dir, double front, double end, double room, double len, bool loops, int self = -1) {
    for (int n = 0; n < NSIDING && way == LINE_MAIN; n++) {
        const int q = dir > 0 ? n : NSIDING - 1 - n;
        if (SIDING_SIDE[q] != dir) continue;
        const double a = SIDING[q][0], b = SIDING[q][1]; const bool loop = SIDING_ENDS[q] == 3;
        { bool blocked = false; for (int i = 0; i < NBLOCKED; i++) if (SIDING_BLOCKED[i] > a && SIDING_BLOCKED[i] < b) blocked = true; if (blocked) continue; }      // freight cars stand on it
        if (SIDING_FREIGHT[q] && SIDING_FREIGHT[q] != self + 1) continue;                                                                                           // a freight train has it, or is about to (another than the one asking)
        if (loop ? false : (loops || SIDING_ENDS[q] != (dir > 0 ? 2 : 1))) continue;       // (joined at its near end only: a switch facing the traffic, never taken so)
        if (b - a < len + SIDING_TURN[q] * (loop ? 2 : 1) + 25) continue;
        const double near = dir > 0 ? a : b, far = dir > 0 ? b : a;
        if ((near - front) * dir < room) continue;
        if ((end - (loop ? far - dir * (SIDING_TURN[q] + 15) : far + dir * (len + 20))) * dir < 0) continue;
        return q;
    }
    return -1;
}
// where the front of a train of the timetable is at a time by its own clock (and whether it is on the move)
static double tt_front(const TtTrain& T, double t, double len, bool* moving) {
    const TtStop* st = RUN_STOPS + T.first;
    double mid = st[0].s; if (moving) *moving = false;
    if (t >= st[T.n - 1].t) mid = st[T.n - 1].s;
    else if (t > st[0].t) {
        int j = 0;
        while (j + 2 < T.n && t >= st[j + 1].t) j++;
        double span = st[j + 1].t - st[j].t, dwell = m_min(30.0, span * 0.25), u = (t - st[j].t) / m_max(span - dwell, 1.0);
        mid = st[j].s + (st[j + 1].s - st[j].s) * run_profile(u); if (moving) *moving = u < 1;
    }
    return mid + T.dir * len / 2;
}
// ---- running to the timetable under the speed restrictions (after 0.2.64) ----
// Until 0.2.64 a train was placed between two stops by the clock alone (tt_front, above): the same speed all the way,
// whatever the track, 28 mph round the Loop's curves and 60 through North Chicago Junction. Now each run from stop to stop
// is worked out against the restrictions of its own track (limit_line, src/limits.cpp: what the player's train is shown
// there, and the rows for every train): the train gets up speed as its cars do (src/train.h, the figures the player's
// trains have: the steel cars 0.80 m/s2 from a stand, an Electroliner 0.60, falling away above the speed full effort is
// held to and to nothing at the balancing speed, 68 to 82 mph by the length of the train and 85), runs at no more than
// the level speed that fills the time its timetable gives it, and brakes at 0.9 m/s2, the rate it already stopped for a
// signal at, so as to be down to each restriction when its front reaches it; it holds the figure until its last car is
// clear. Where the time cannot be kept so it runs as fast as the
// restrictions and its balancing speed allow, arrives late, stands a quarter of a minute (or the time the timetable
// gave, if less) and leaves late by as much (TT_SLIP: how late each stop is left); it makes the time up wherever a later
// run has time in hand. A train's place still follows from the clock alone.
//   TT_SLIP: beside TT_STOPS, seconds; worked out for a train when it is first wanted (TT_FITTED: for how many cars).
//   PROF: the runs trains are making now, each as the speed and the time at places 5 m apart (10 m on a run of over 30 km).
static float* TT_SLIP = nullptr; static const TtStop* TT_SLIP_FOR = nullptr; static unsigned char TT_FITTED[TT_MAX];
static float* TT_LIFT = nullptr;      // beside TT_SLIP: the factor the restrictions are raised by on the run that leaves each stop (below; 1: the posted figures)
struct Prof { int tt, seg, cars; double used; RunProfile rp; };
const int NPROF = 48;
static Prof PROF[NPROF]; static double PROF_USED = 0;
static float* SCRATCH[3]; static int NSCRATCH = 0;
// The trains the computer runs: the public timetable's (TT_TRAINS, TT_NTRAINS of them) and after them the freights
// (src/freight_run.cpp: kind 4; the main line's), which no folder lists. One table of each, made when the line in use
// changes, and the same whichever that is: each train runs on its own line (way_of). RUN_STAND: beside the freights' stops, how long before its leaving time a freight is to be standing at each
// (a passenger train comes to a stand half a minute before its time at most: seg_dwell).
static unsigned RUN_SEED = 0;            // (the freights' cars: a train's length sets where its run begins and ends by its yard)
static void run_tables() {
    static int gen = -1;
    if (RUN_TRAINS && gen == LINE_GEN && RUN_SEED == freight_run_seed_now()) return;
    RUN_SEED = freight_run_seed_now(); gen = LINE_GEN;
    int most = 0; for (int q = 0; q < TT_NTRAINS; q++) if (TT_TRAINS[q].first + TT_TRAINS[q].n > most) most = TT_TRAINS[q].first + TT_TRAINS[q].n;
    const int nf = TT_NTRAINS > 0 ? freight_run_count() : 0, sf = nf ? freight_run_stops() : 0;
    if (RUN_TRAINS) el_free(RUN_TRAINS); if (RUN_STOPS) el_free(RUN_STOPS); if (RUN_STAND) el_free(RUN_STAND);
    RUN_TRAINS = (TtTrain*)el_alloc(sizeof(TtTrain) * (usize)(TT_NTRAINS + nf + 1)); RUN_STOPS = (TtStop*)el_alloc(sizeof(TtStop) * (usize)(most + sf + 1)); RUN_STAND = (float*)el_alloc(sizeof(float) * (usize)(sf + 1));
    for (int q = 0; q < TT_NTRAINS; q++) RUN_TRAINS[q] = TT_TRAINS[q];
    for (int q = 0; q < most; q++) RUN_STOPS[q] = TT_STOPS[q];
    if (nf) freight_run_fill(RUN_TRAINS + TT_NTRAINS, RUN_STOPS + most, RUN_STAND, most);
    RUN_N = TT_NTRAINS + nf; RUN_PUBLIC = TT_NTRAINS; RUN_PUBLIC_STOPS = most;
    TT_SLIP_FOR = nullptr;                                 // (the times worked out for the last table are not this one's)
    for (int i = 0; i < TT_MAX; i++) TT_FITTED[i] = 0;
    for (Prof& q : PROF) { run_free(q.rp); q.used = 0; }
}
static int tt_cars(int i, bool rush) {
    const TtTrain& T = RUN_TRAINS[i];
    if (T.kind == 4) { int n = 0; freight_run_cars(i - RUN_PUBLIC, &n); return n; }
    return T.kind == 0 ? (rush ? 5 : 3) : T.kind == 1 ? 3 : 2;
}
static double tt_len(int i, int cars) { const TtTrain& T = RUN_TRAINS[i]; return T.kind == 3 ? TRAIN_LENGTH : T.kind == 4 ? freight_run_length(i - RUN_PUBLIC) : cars * (CAR_L + CAR_GAP); }
static Perf perf_of(int i, int cars, double& top) {
    const TtTrain& T = RUN_TRAINS[i];
    // (a freight: ASSUMED, src/freight_run.cpp; it brakes at half the rate the cars do)
    if (T.kind == 4) { double a; freight_run_perf(i - RUN_PUBLIC, &a, &top); return Perf{a, 5.4, top + 4.5, 0.5}; }
    const double balance = T.kind == 3 ? BALANCE_SPEED : COACH_BALANCE[cars < 1 ? 0 : cars > 6 ? 5 : cars - 1];
    top = balance - 0.5;                                  // (the level speed it can hold: just under where its effort meets the resistance)
    return Perf{T.kind == 3 ? ACCEL_MAX : COACH_ACCEL, T.kind == 3 ? BASE_SPEED : COACH_BASE, balance, 0.9};
}
static int seg_grid(const TtStop* st, int j, double& ds) {
    const double D = m_abs((double)st[j + 1].s - st[j].s);
    int n = (int)(D / (D > 30000 ? 10.0 : 5.0) + 0.5) + 1; if (n < 2) n = 2;
    ds = m_max(D, 0.5) / (n - 1);
    if (n > NSCRATCH) { for (float*& q : SCRATCH) { if (q) el_free(q); q = (float*)el_alloc(sizeof(float) * (usize)(n + 1024)); } NSCRATCH = n + 1024; }
    return n;
}
// The most the train may make with its middle at each place of a run: the lowest figure anywhere under it, and a place
// further at either end (so that between two places it is never over a figure that begins or ends there).
static void seg_caps(const TtTrain& T, int j, double len, float* cap, int n, double ds) {
    const TtStop* st = RUN_STOPS + T.first; const RouteData& rd = way_of(T);
    for (int k = 0; k < n; k++) { const double mid = st[j].s + T.dir * k * ds; cap[k] = (float)limit_line_over(rd, mid - len / 2 - ds, mid + len / 2 + ds, T.dir, LIM_NSL); }
    run_settle(cap, n, (int)(120 / ds), SCRATCH[1]);      // (a higher figure for under 120 m between two lower ones is not run up to)
}
static double seg_dwell(const TtStop* st, int j) {
    const int q = (int)(st + j + 1 - RUN_STOPS) - RUN_PUBLIC_STOPS;
    if (q >= 0 && RUN_STAND) return RUN_STAND[q];          // a freight: as long as its job has it standing there
    return m_min(30.0, ((double)st[j + 1].t - st[j].t) * 0.25);
}      // how long before its time a train on time is at stop j + 1
// Keeping time through the Loop (the owner's choice, 22 December 2026; limit_time_kept, src/limits.cpp). On a run from
// stop to stop between Roosevelt Road and Chicago Avenue that cannot be made in its time at the restrictions, they are
// raised for that run by the smallest common factor that makes it fit, no figure being taken above the 'L''s general 35
// mph there. The whole-train rule and the braking ahead are as they were: the train still slows for each curve, in
// proportion, and holds it until its last car is clear; it is simply driven harder. A run that fits at the posted
// figures is not touched; one that cannot be made even with every figure at 35 is as late as that leaves it.
static void lift_caps(const float* cap, float* out, int n, double f, double most) {
    for (int k = 0; k < n; k++) out[k] = cap[k] >= most ? cap[k] : (float)m_min(cap[k] * f, most);
}
// least: the least time the run takes at the posted figures; on return, at the factor given back
static double fit_lift(const float* cap, int n, double ds, const Perf& pf, double top, double most, double target, double& least) {
    if (most <= 0 || least <= target + 0.05) return 1;
    double lowest = most; for (int k = 0; k < n; k++) if (cap[k] < lowest) lowest = cap[k];
    double lo = 1, hi = most / m_max(lowest, 0.5);
    if (hi <= 1.0005) return 1;
    lift_caps(cap, SCRATCH[2], n, hi, most);
    double t = run_least(SCRATCH[2], n, ds, pf, top, 0, 0, SCRATCH[1]);
    if (t <= target) for (int it = 0; it < 24 && hi - lo > 0.002; it++) {
        const double mid = (lo + hi) / 2; lift_caps(cap, SCRATCH[2], n, mid, most);
        const double tm = run_least(SCRATCH[2], n, ds, pf, top, 0, 0, SCRATCH[1]);
        if (tm > target) lo = mid; else { hi = mid; t = tm; }
    }
    least = t;
    return hi;
}
static void tt_fit(int i, int cars, double len) {
    const TtTrain& T = RUN_TRAINS[i]; const TtStop* st = RUN_STOPS + T.first;
    if (!TT_SLIP || TT_SLIP_FOR != RUN_STOPS) {
        int most = 0; for (int q = 0; q < RUN_N; q++) if (RUN_TRAINS[q].first + RUN_TRAINS[q].n > most) most = RUN_TRAINS[q].first + RUN_TRAINS[q].n;
        if (TT_SLIP) el_free(TT_SLIP); if (TT_LIFT) el_free(TT_LIFT);
        TT_SLIP = (float*)el_alloc(sizeof(float) * (usize)(most + 1)); TT_LIFT = (float*)el_alloc(sizeof(float) * (usize)(most + 1)); TT_SLIP_FOR = RUN_STOPS;
        for (int q = 0; q <= most; q++) { TT_SLIP[q] = 0; TT_LIFT[q] = 1; }
    }
    double top; const Perf pf = perf_of(i, cars, top);
    float* slip = TT_SLIP + T.first; slip[0] = 0;
    for (int j = 0; j + 1 < T.n; j++) {
        double ds; const int n = seg_grid(st, j, ds);
        seg_caps(T, j, len, SCRATCH[0], n, ds);
        const double dwell = seg_dwell(st, j), leave = st[j].t + slip[j];
        double least = run_least(SCRATCH[0], n, ds, pf, top, 0, 0, SCRATCH[1]);
        TT_LIFT[T.first + j] = (float)fit_lift(SCRATCH[0], n, ds, pf, top, LIMITS_POSTED ? 0.0 : limit_time_kept(st[j].s, st[j + 1].s), st[j + 1].t - dwell - leave, least);
        const double arrive = m_max(leave + least, st[j + 1].t - dwell);
        slip[j + 1] = (float)m_max(arrive + m_min(dwell, 15.0) - st[j + 1].t, 0.0);
    }
    TT_FITTED[i] = (unsigned char)cars;
}
static const RunProfile& tt_run(int i, int j, int cars, double len) {
    Prof* p = nullptr; Prof* old = &PROF[0];
    for (Prof& q : PROF) { if (q.rp.n && q.tt == i && q.seg == j && q.cars == cars) { p = &q; break; } if (q.used < old->used) old = &q; }
    if (!p) {
        p = old; p->tt = i; p->seg = j; p->cars = cars;
        const TtTrain& T = RUN_TRAINS[i]; const TtStop* st = RUN_STOPS + T.first;
        double ds, top; const int n = seg_grid(st, j, ds); const Perf pf = perf_of(i, cars, top);
        seg_caps(T, j, len, SCRATCH[0], n, ds);
        if (TT_LIFT[T.first + j] > 1) lift_caps(SCRATCH[0], SCRATCH[0], n, TT_LIFT[T.first + j], limit_time_kept(st[j].s, st[j + 1].s));      // (a run kept to time: its figures raised by its factor)
        run_make(p->rp, SCRATCH[0], n, ds, pf, top, 0, 0, st[j + 1].t - seg_dwell(st, j) - (st[j].t + TT_SLIP[T.first + j]));
    }
    p->used = ++PROF_USED;
    return p->rp;
}
// Where the front of a train of the timetable is at a time by its own clock; whether it is on the move, the speed it is
// making, and how far it has still to run to its next stand.
static double tt_where(int i, double t, int cars, double len, bool* moving, double* speed, double* toStop, double* lift = nullptr, double* liftMost = nullptr) {
    const TtTrain& T = RUN_TRAINS[i]; const TtStop* st = RUN_STOPS + T.first;
    if (moving) *moving = false; if (speed) *speed = 0; if (toStop) *toStop = 0; if (lift) *lift = 1; if (liftMost) *liftMost = 0;
    if (TT_FITTED[i] != cars || TT_SLIP_FOR != RUN_STOPS) tt_fit(i, cars, len);
    const float* slip = TT_SLIP + T.first;
    double mid = st[0].s;
    if (t > st[0].t && T.n > 1) {
        int j = 0;
        while (j + 2 < T.n && t >= st[j + 1].t + slip[j + 1]) j++;
        const RunProfile& rp = tt_run(i, j, cars, len);
        const double tau = t - (st[j].t + slip[j]);
        if (tau >= rp.total) mid = st[j + 1].s;
        else {
            double v = 0; const double d = run_at(rp, tau, &v);
            mid = st[j].s + T.dir * d;
            if (moving) *moving = true; if (speed) *speed = v; if (toStop) *toStop = m_max(m_abs((double)st[j + 1].s - st[j].s) - d, 0.0);
            if (lift) *lift = TT_LIFT[T.first + j]; if (liftMost) *liftMost = limit_time_kept(st[j].s, st[j + 1].s);
        }
    }
    return mid + T.dir * len / 2;
}
// when, by its own clock, the front of a train of the timetable is at a place on its way
static double tt_when(int i, double front, int cars, double len) {
    const TtTrain& T = RUN_TRAINS[i]; const TtStop* st = RUN_STOPS + T.first;
    if (TT_FITTED[i] != cars || TT_SLIP_FOR != RUN_STOPS) tt_fit(i, cars, len);
    const double mid = front - T.dir * len / 2;
    if ((mid - st[0].s) * T.dir <= 0 || T.n < 2) return st[0].t;
    int j = 0;
    while (j + 2 < T.n && (mid - st[j + 1].s) * T.dir >= 0) j++;
    const double leave = st[j].t + TT_SLIP[T.first + j];
    if ((mid - st[j + 1].s) * T.dir >= 0) return leave + tt_run(i, j, cars, len).total;
    return leave + run_when(tt_run(i, j, cars, len), (mid - st[j].s) * T.dir);
}
// (tools) where the front of train i of the timetable is at a time by its own clock, and the speed it is making: as it runs
// now, or (old) placed by the clock alone as up to 0.2.64
double nsl_timetable_front(int i, double t, int cars, bool old, double* speed) {
    run_tables();
    const TtTrain& T = RUN_TRAINS[i]; const double len = tt_len(i, cars);
    if (!old && i < TT_MAX) return tt_where(i, t, cars, len, nullptr, speed, nullptr);
    if (speed) *speed = (tt_front(T, t + 0.5, len, nullptr) - tt_front(T, t - 0.5, len, nullptr)) * T.dir;
    return tt_front(T, t, len, nullptr);
}
// (tools: nsl.h)
double nsl_run_lift(int i, int j, int cars, double* top) {
    if (top) *top = 0;
    run_tables();
    if (i < 0 || i >= RUN_N || i >= TT_MAX || j < 0 || j + 1 >= RUN_TRAINS[i].n) return 1;
    const TtTrain& T = RUN_TRAINS[i]; const double len = tt_len(i, cars);
    if (TT_FITTED[i] != cars || TT_SLIP_FOR != RUN_STOPS) tt_fit(i, cars, len);
    const RunProfile& rp = tt_run(i, j, cars, len);
    if (top) for (int k = 0; k < rp.n; k++) if (rp.v[k] > *top) *top = rp.v[k];
    return TT_LIFT[T.first + j];
}
void nsl_refit() { for (int i = 0; i < TT_MAX; i++) TT_FITTED[i] = 0; for (Prof& q : PROF) { run_free(q.rp); q.used = 0; } }
// (tools) how late train i of the timetable leaves its stop j for the restrictions alone, by a train of that many cars
double nsl_slip(int i, int j, int cars) {
    run_tables();
    if (i < 0 || i >= RUN_N || i >= TT_MAX || j < 0 || j >= RUN_TRAINS[i].n) return 0;
    const TtTrain& T = RUN_TRAINS[i];
    if (TT_FITTED[i] != cars || TT_SLIP_FOR != RUN_STOPS) tt_fit(i, cars, tt_len(i, cars));
    return TT_SLIP[T.first + j];
}
// The turnouts of a passing track, by a train that takes it (after 0.2.64): the figure of the table (15 mph) from the
// time its front reaches the points until its last car is off them, at either end; and no more on the way to them than
// lets it brake to that at 0.9 m/s2.
static double siding_cap(int q, double front, double len, int dir, double v, double dt) {
    const double fig = limit_named("North Shore", "passing track");
    if (q < 0 || fig >= LIM_NONE) return LIM_NONE;
    double cap = LIM_NONE; const double rear = front - dir * len, lo = m_min(front, rear), hi = m_max(front, rear);
    for (int e = 0; e < 2; e++) {
        if (!(SIDING_ENDS[q] & (e ? 2 : 1))) continue;
        const double a = e ? SIDING[q][1] - SIDING_TURN[q] - 5 : SIDING[q][0] - 5, b = e ? SIDING[q][1] + 5 : SIDING[q][0] + SIDING_TURN[q] + 5;
        if (hi > a && lo < b) { cap = fig; continue; }
        const double d = (dir > 0 ? a - front : front - b) - v * dt;
        if (d >= 0) cap = m_min(cap, m_sqrt(fig * fig + 2 * 0.9 * d));
    }
    return cap;
}
// ---- Freights over the yards' tracks (after 0.2.82; src/freight_move.h) ----
// A freight whose run begins at a yard stands there on its track from two minutes before its move out is to begin; the
// move is so timed that it is standing on the main line 20 seconds before its time. One whose run ends at a yard begins
// its move in 20 seconds after it has come to a stand, and stands in the yard five minutes before it is taken off. It is
// placed by its own clock, as on the main line (fm_at), and that clock is held back (TT_DELAY) while it may not begin:
//   out of the yard: not in front of the player's train (as before); not while any train, the player's or the computer's,
//     is on a stretch of main track the move takes or could come to it before the move is done; not while another move
//     is under way in the same yard, or a train stands on track it has to pass over. Half an hour late, it is annulled.
//   into the yard: the same, but for trains behind it on the track it stands on. Held five minutes, it is taken off where
//     it stands (as every freight was until the yards' tracks were laid): it is not left to block the main line.
// A train that has finished and stands in another's way is taken off to make room. The computer's other trains do not
// look for a freight on a move: the moves' times are fitted to the timetable as the runs are (tools: FREIGHTRUN).
const double YARD_GAP = 20, YARD_BEFORE = 120, YARD_AFTER = 300;
static NslTrain PREV[NSL_MAX_TRAINS];                                // the trains as the last step left them
static int PL_MOVE = 0, PL_LEG = 0; static double PL_ARC = 0, PL_MLEN = 0;
static float MOVE_HELD[TT_MAX]; static int MOVE_WAITS_FOR = 0;       // (the train a move was last refused for)
void nsl_player_move(int move, int leg, double arc, double len) { PL_MOVE = move; PL_LEG = leg; PL_ARC = arc; PL_MLEN = len; }
// (every other train: those placed so far this step, and all as the last step left them)
template <typename F> static bool yard_others(const Nsl& c, int placed, int self, F f) {
    for (int q = 0; q < placed; q++) if (c.trains[q].live && c.trains[q].tt != self && f(c.trains[q])) return true;
    for (const NslTrain& o : PREV) if (o.live && o.tt != self && f(o)) return true;
    return false;
}
// does a train standing or moving on the yards' tracks have any of itself within 3 m of the track under a train on a
// move (and, onward, of what that move has still to pass over)
static bool yard_meets(int move, int k, double arc, double len, bool onward, int oleg, double oarc, double olen) {
    const int n = (int)(olen / 3.0) + 2;
    for (int q = 0; q <= n; q++) if (fm_track_near(move, k, arc, len, onward, fm_point(oleg, oarc - olen * q / n), 3.0)) return true;
    return false;
}
// may a freight be stood in its yard where its move out begins
static bool yard_place_free(const Nsl& c, int placed, int self, int move, double len) {
    double a0, a1; fm_leg_run(move, 0, len, false, &a0, &a1);
    const double room = 40;                                              // (and that much of the track clear at either end of it)
    if (PL_MOVE && yard_meets(move, 0, a0 + room, len + 2 * room, false, PL_LEG - 1, PL_ARC, PL_MLEN)) return false;
    return !yard_others(c, placed, self, [&](const NslTrain& o) {
        if (!o.move || !yard_meets(move, 0, a0 + room, len + 2 * room, false, o.leg - 1, o.arc, len_of(o))) return false;
        if (o.yard == 4 && o.tt >= 0 && o.tt < TT_MAX) TT_MODE[o.tt] = 3;        // (its work done: taken off to make room)
        return true;
    });
}
// may it begin its move (in: into the yard, from where it stands on the main line; dir: the way its run goes)
static bool move_clear(const Nsl& c, int placed, int self, int move, double len, bool in, int dir, double clock, int weekday, bool dst) {
    double a0, a1; fm_leg_run(move, 0, len, in, &a0, &a1);
    int l0 = 0; fm_legs(move, &l0); double here = 0; fm_point(l0, a0, &here);
    const bool mine = self < 0;                                           // asked for the player's own train
    MOVE_WAITS_FOR = 0;
    if (!c.on) return true;
    // the yard: one move at a time, and nothing standing on the track this one takes
    if (PL_MOVE && !mine) {
        double ps = 0; fm_point(PL_LEG - 1, PL_ARC, &ps);
        if (m_abs(ps - here) < 3000 && (PL_V > 0.3 || yard_meets(move, 0, a0, len, true, PL_LEG - 1, PL_ARC, PL_MLEN))) return false;
    }
    if (yard_others(c, placed, self, [&](const NslTrain& o) {
        if (!o.move || m_abs(o.s - here) > 3000) return false;
        if (o.yard == 2 || o.yard == 3) { MOVE_WAITS_FOR = o.no; return true; }
        if (!yard_meets(move, 0, a0, len, true, o.leg - 1, o.arc, len_of(o))) return false;
        if (o.yard == 4 && o.tt >= 0 && o.tt < TT_MAX) TT_MODE[o.tt] = 3;
        MOVE_WAITS_FOR = o.no;
        return true;
    })) return false;
    // The main line: each stretch of either track the move takes, for as long as the move takes it (H: and a minute over).
    // One of the computer's trains that is running to its timetable is asked when it will be there (it is never ahead of
    // its own clock); any other train is taken to come on at the most it could make.
    const double hh = clock / 3600; const bool rush = (hh >= 6.5 && hh < 9) || (hh >= 16 && hh < 18.5);
    for (int tr = 0; tr < 2; tr++) {
        double s0, s1; if (!fm_will_hold(move, 0, a0, len, tr, &s0, &s1)) continue;
        const double H = fm_done_with(move, len, in, tr) + 60;
        // when, from now, the front of train j of the table will come to the stretch (its own clock now tj); 1e9: never, its run ends short of it
        auto due = [&](int j, double tj, int cars, double lj) {
            const TtTrain& J = RUN_TRAINS[j]; const TtStop* sj = RUN_STOPS + J.first; const double edge = J.dir > 0 ? s0 - 30 : s1 + 30;
            if ((sj[J.n - 1].s + J.dir * lj / 2 - edge) * J.dir < 0) return 1e9;
            return tt_when(j, edge, cars, lj) - tj;
        };
        const int d = tr ? -1 : 1; const bool own = in && d == dir;       // (the track it stands on: only what is ahead of it there, and no train behind it is waited for)
        if (own) { if (d > 0) s0 = m_max(s0, here + 5); else s1 = m_min(s1, here - 5); if (s1 <= s0) continue; }
        auto foul = [&](double front, double l, double v, double top, bool ended, int j, double tj, int cars) {
            const double rear = front - d * l, lo = m_min(front, rear), hi = m_max(front, rear);
            if (hi > s0 - 30 && lo < s1 + 30) return true;                // on it
            if (own || ended) return false;
            const double gap = d > 0 ? s0 - hi : lo - s1;                 // coming to it: how far off
            if (gap <= 0) return false;
            if (j >= 0 && j < TT_MAX && TT_MODE[j] == 0 && !LIMITS_OLD) return due(j, tj, cars, l) < H;
            return gap < m_max(v, top) * H;
        };
        if (!mine && !PL_MOVE && LINE == LINE_MAIN && PL_LEN > 0 && PL_DIR == d && foul(PL_FRONT, PL_LEN, PL_V, PL_RANK < 0 ? 16.0 : 38.0, false, -1, 0, 0)) return false;
        if (!mine && PL_MOVE) { const int pk = fm_leg_of(PL_MOVE - 1, PL_LEG - 1); double b0, b1; if (fm_will_hold(PL_MOVE - 1, pk, PL_ARC, PL_MLEN, tr, &b0, &b1) && b1 > s0 - 30 && b0 < s1 + 30) return false; }
        if (yard_others(c, placed, self, [&](const NslTrain& o) {
            MOVE_WAITS_FOR = o.no;
            if (o.move) { double b0, b1; return fm_holds(o.leg - 1, o.arc, len_of(o), tr, 0, &b0, &b1) && b1 > s0 - 30 && b0 < s1 + 30; }
            if (o.dir != d || o.clear || o.way != LINE_MAIN) return false;
            return foul(o.s, len_of(o), m_max(o.v, o.vr), o.freight ? 16.0 : 36.0, o.ended, o.tt, o.clk, o.cars);
        })) return false;
        MOVE_WAITS_FOR = 0;
        // (and a train about to be put on the line there, at the place its run begins)
        if (!own) for (int j = 0; j < RUN_N && j < TT_MAX; j++) {
            const TtTrain& J = RUN_TRAINS[j];
            if (j == self || J.dir != d || J.way != LINE_MAIN || TT_OUT[j] || TT_MODE[j] != 0 || J.no == c.playerNo || (J.season == 1 && !dst) || (J.season == 2 && dst)) continue;
            if (J.kind == 4 && freight_run_move(j - RUN_PUBLIC, false) >= 0) continue;      // (one that comes out of a yard: the yard's rule, above)
            const TtStop* sj = RUN_STOPS + J.first;
            for (int wrap = 0; wrap < 2; wrap++) {
                if (!(J.days >> ((weekday + 7 - wrap) % 7) & 1)) continue;
                const double tj = clock + wrap * 86400.0 - TT_DELAY[j], wait = sj[0].t - tj;          // until it leaves
                if (wait < 0 || wait > H + 100) continue;
                const int cj = tt_cars(j, rush); const double lj = tt_len(j, cj);
                const double front = sj[0].s + d * lj / 2, rear = front - d * lj, lo = m_min(front, rear), hi = m_max(front, rear);
                if (hi > s0 - 30 && lo < s1 + 30) { if (wait < H + 100) { MOVE_WAITS_FOR = J.no; return false; } continue; }      // (it will be stood on the stretch itself)
                const double gap = d > 0 ? s0 - hi : lo - s1;
                if (gap > 0 && (LIMITS_OLD ? gap < 36.0 * m_max(H - wait, 0.0) : due(j, tj, cj, lj) < H)) { MOVE_WAITS_FOR = J.no; return false; }
            }
        }
    }
    return true;
}
bool nsl_move_ok(const Nsl& c, const RouteData&, int move, double len, bool in, int dir, double clock, int weekday, bool dst, int* no) {
    run_tables();
    for (int q = 0; q < NSL_MAX_TRAINS; q++) PREV[q] = c.trains[q];      // (asked between steps: the trains as they are)
    const bool ok = move_clear(c, 0, -1, move, len, in, dir, clock, weekday, dst);
    if (no) *no = ok ? 0 : MOVE_WAITS_FOR;
    return ok;
}
// Where two lines go their own ways (Howard Street) their southbound tracks come together, and the main line's northbound track crosses the other's southbound one. lines_meet: the stretch of line w's track, of its direction d (1 north),
// in which a car stands in the way of one on line o's track of direction od where the two are not one track (a over b: nowhere).
struct Meet { double a, b; };
static const Meet& lines_meet(int w, int o, int d, int od) {
    static Meet M[LINE_COUNT][LINE_COUNT][2][2]; static int gen[LINE_COUNT][LINE_COUNT]; static bool any = false;
    if (!any) { any = true; for (auto& r : gen) for (int& g : r) g = -1; }
    if (gen[w][o] != LINE_GEN) {
        gen[w][o] = LINE_GEN; const RouteData &R = line_route_of(w), &P = line_route_of(o); const double at = line_shared(w, o);
        for (int e = 0; e < 2; e++) for (int oe = 0; oe < 2; oe++) {
            Meet m = {1e18, -1e18};
            for (double q = at; q < at + 600 && q < route_length(R); q += 2) {
                const Frame f = route_frame(R, q); const V3 p = e ? f.p : f.p + f.r * route_southbound(R, q); double t, lat; route_locate(P, p.x, p.z, t, lat);
                const double off = m_abs(lat - (oe ? 0 : route_southbound(P, t))); if (off > 0.3 && off < 3.0 && m_abs(route_frame(P, t).p.y - p.y) < 3) { m.a = m_min(m.a, q); m.b = m_max(m.b, q); }
            }
            M[w][o][e][oe] = m;
        }
    }
    return M[w][o][d][od];
}
// How far train n, making v, may go before it is to stand for a train of another line there, 35 m short of that stretch: a big number if none is on it, or nearer to it than n and coming. The player's train goes first, near or far, if it
// will be there in half a minute. Nor does n come on behind another before that has gone from the platform n is itself to stand at next. Not if n could no longer stop; and two that go north there only part.
static double junction_room(const NslTrain& n, double v) {
    double room = 1e9; const bool north = n.dir > 0;
    auto by = [&](int way, int dir, double front, double len, double speed, bool player) {
        if (way == n.way || (north && dir > 0) || m_abs(n.s - line_shared(n.way, way)) > 1500) return;
        const Meet& m = lines_meet(n.way, way, north, dir > 0); const double mine = north ? m.a - n.s : n.s - m.b; if (m.a > m.b || mine - 35 < v * v / 2.2 - 1) return;
        double from = m.a - 15; if (!north && dir < 0 && n.stop > 0 && n.s - n.stop < from && n.s - n.stop > from - 400) from = n.s - n.stop;
        const double rear = front - dir * len, to = dir > 0 ? m.a - front : front - m.b;      // (the two lines' distances there are one another's to a metre)
        const bool coming = speed > 1 && to > 0 && to < 60 + speed * 30 && (player || to < mine || to - 35 < speed * speed / 2.2);
        if (coming || (m_max(front, rear) > from && m_min(front, rear) < m.b + 15)) room = m_min(room, mine - 35);
    };
    if (PL_LEN > 0 && !PL_MOVE) by(LINE, PL_DIR, PL_FRONT, PL_LEN, PL_V, true);
    for (const NslTrain& o : PREV) if (o.live && !o.move && o.tt != n.tt) by(o.way, o.dir, o.s, len_of(o), o.vr, false);
    return room;
}
void nsl_step(Nsl& c, double clock, int weekday, bool dst) {
    int k = 0;
    run_tables();
    for (int q = 0; q < NSL_MAX_TRAINS; q++) PREV[q] = c.trains[q];
    for (int q = 0; q < 16; q++) { SIDING_FREIGHT[q] = SIDING_FREIGHT_NOW[q]; SIDING_FREIGHT_NOW[q] = 0; }
    double dt = NSL_LAST_CLOCK < 0 ? 0 : clock - NSL_LAST_CLOCK;
    if (dt < 0 || dt > 5) dt = 0;                          // a new run, or midnight
    NSL_LAST_CLOCK = clock;
    if (NSIDING < 0) find_sidings();
    // the player's train in the clear on the passing track it was ordered into: wholly on it, off the main
    bool plClear = ORD_STAGE >= 1 && ORD_SID >= 0 && m_min(PL_FRONT, PL_FRONT - PL_DIR * PL_LEN) > SIDING[ORD_SID][0] + SIDING_TURN[ORD_SID] - 5 && m_max(PL_FRONT, PL_FRONT - PL_DIR * PL_LEN) < SIDING[ORD_SID][1] - SIDING_TURN[ORD_SID] + 5;
    ORD_SEEN = false;
    if (c.on) for (int i = 0; i < RUN_N && k < NSL_MAX_TRAINS; i++) {
        const TtTrain& T = RUN_TRAINS[i]; const RouteData& rd = way_of(T);
        if (T.no == c.playerNo || (T.season == 1 && !dst) || (T.season == 2 && dst)) continue;
        const TtStop* st = RUN_STOPS + T.first;
        int mode = i < TT_MAX ? TT_MODE[i] : 0;
        const bool wasOut = i < TT_MAX && TT_OUT[i];
        if (i < TT_MAX) TT_OUT[i] = false;
        if (mode == 3) continue;
        for (int wrap = 0; wrap < 2; wrap++) {             // (a run begun before midnight is still out after it)
            double t = clock + wrap * 86400.0 - (i < TT_MAX ? TT_DELAY[i] : 0);
            int day = (weekday + 7 - wrap) % 7;
            if (!(T.days >> day & 1)) continue;
            // (After 0.2.63.) A run that begins or ends where the CTA's trains share its track stands there 20 s before its time and
            // after it, not 100 s and 45 s: every train behind it on that track waits as long. (Howard Street, until every train ran
            // on over its own line whichever was driven; none does now.)
            const double reach = c.room ? c.reach[T.way] : 0; const bool mid0 = st[0].s > ROUTE_SOUTH0 + 1500 && st[0].s < reach, mid1 = st[T.n - 1].s > ROUTE_SOUTH0 + 1500 && st[T.n - 1].s < reach;
            double h = clock / 3600; bool rush = (h >= 6.5 && h < 9) || (h >= 16 && h < 18.5);
            const int cars = tt_cars(i, rush);
            const bool timed = !LIMITS_OLD && i < TT_MAX;      // run by the restrictions (after 0.2.64)
            // (a train the restrictions have made late is out until it has reached its last stop: how late is worked out
            // when it is first wanted, and for one whose time is up, for half an hour after)
            // (After 0.2.82.) A freight whose run begins or ends at a yard is out from when it is stood in the yard until
            // it is taken off there: the moves between (mo out, mi in; -1: none) are run by its own clock, below.
            const int fr0 = T.kind == 4 && i < TT_MAX ? i - RUN_PUBLIC : -1;
            const int mo = fr0 >= 0 ? freight_run_move(fr0, false) : -1, mi = fr0 >= 0 ? freight_run_move(fr0, true) : -1;
            const double Dout = mo >= 0 ? fm_duration(mo, freight_run_length(fr0), false) : 0, Din = mi >= 0 ? fm_duration(mi, freight_run_length(fr0), true) : 0;
            const double lead = mo >= 0 ? YARD_GAP + Dout + YARD_BEFORE : (mid0 ? 20 : 100), tail = mi >= 0 ? YARD_GAP + Din + YARD_AFTER : (mid1 ? 20 : 45);
            double endLate = 0;
            if (timed && mode == 0 && t >= st[0].t - m_max(lead, 100.0) && t <= st[T.n - 1].t + 1800 + tail) {
                if (TT_FITTED[i] != cars || TT_SLIP_FOR != RUN_STOPS) tt_fit(i, cars, tt_len(i, cars));
                endLate = TT_SLIP[T.first + T.n - 1];
            }
            if (mode == 0 && (t < st[0].t - lead || t > st[T.n - 1].t + endLate + tail)) continue;
            if (mode != 0 && (clock + wrap * 86400.0 < st[0].t - 100 || clock + wrap * 86400.0 > st[T.n - 1].t + 4 * 3600)) continue;
            NslTrain& n = c.trains[k++];
            n.live = true; n.way = T.way; n.no = T.no; n.dir = T.dir; n.kind = T.kind; n.electro = T.kind == 3; n.freight = T.kind == 4 ? i - RUN_PUBLIC + 1 : 0; n.aside = n.clear = false; n.wait = false; n.tt = i;
            n.move = n.leg = n.yard = 0; n.arc = 0; n.ended = false; n.clk = t;
            n.cars = cars;
            n.lead = T.kind == 0 && T.no % 6 == 1 ? 2 : T.kind == 2 && T.no % 7 == 0 ? 1 : 0;       // a dining car in a few limiteds, car 420 in a few locals
            double len = len_of(n); bool moving = false; double making = 0, toStop = 0, lift = 1, liftMost = 0;
            double front = timed ? tt_where(i, t, cars, len, &moving, &making, &toStop, &lift, &liftMost) : tt_front(T, t, len, &moving);
            n.lift = mode == 0 ? lift : 1; n.liftMost = liftMost;      // (off its timetable, running ahead of the player's train, it keeps the posted figures)
            n.v = moving ? 12 : 0; n.vr = timed ? making : n.v; n.stop = 0;
            if (moving && timed) n.stop = toStop;
            else if (moving) { int j = 0; while (j + 2 < T.n && t >= st[j + 1].t) j++; n.stop = m_max((st[j + 1].s + T.dir * len / 2 - front) * T.dir, 0.0); }      // (the stop it is running to)
            // the speed its timetable has it making now, the way it runs
            const double mine = timed ? making : (tt_front(T, t + 1, len, nullptr) - front) * T.dir;
            n.s = m_clamp(front, len + 2, route_length(rd) - 2);
            if (i >= TT_MAX) break;
            n.ended = mode == 0 && !moving && T.n > 1 && t > st[0].t && m_abs(front - (st[T.n - 1].s + T.dir * len / 2)) < 1.0;
            // The player's train, as far as this one has to do with it: as their lines go over one track, and from 250 m before it comes onto that one from its own line until its rear is 60 m off it again (plDir 0: nothing)
            const double part = line_shared(T.way, LINE); auto with = [&](double front, double len, int dir) { return dir > 0 ? front - len < part + 60 : front < part + 250; };
            const int plDir = with(PL_FRONT, PL_LEN, PL_DIR) && with(n.s, len, T.dir) ? PL_DIR : 0;
            const bool cta = m_min(n.s, n.s - T.dir * len) < reach;      // where the CTA's trains run
            if (cta && mode == 0 && !wasOut && !NSL_PLACING && c.free && !c.free(T.way, T.dir, n.s, len)) {
                // a CTA train stands where it would come out, or close ahead of that, or is coming up behind and could not stop: not yet (and late by as long, once its time has come)
                if (t >= st[0].t) TT_DELAY[i] += (float)dt;
                k--; n.live = false; break;
            }
            const int fr = T.kind == 4 ? i - RUN_PUBLIC : -1;
            // A freight and the player's train. It is not started in front of that train (as its dispatcher would not start it):
            // neither sent out at the beginning of its run nor let out of a passing track it stands in. Where a passing track it
            // can take lies ahead (long enough for it, no cars standing on it) it has only to be sure of getting into that: it
            // waits if the player's train, at a limited's pace (22 m/s, or what it is making if that is more), would be at that
            // track's first switch before the freight was inside. Where none lies ahead before the end of its run it waits if
            // the player's train is near enough to come up with it anywhere on the way. Waiting, it is late by as long; a
            // freight not yet sent out half an hour after its time is annulled for the day.
            auto threatened = [&](double rear, double front) {
                if (plDir != T.dir || PL_LEN <= 0) return false;
                const double gap = (rear - PL_FRONT) * T.dir;                                           // from the player's front to its rear
                if (gap < -(PL_LEN + len + 60)) return false;                                           // (that train has gone by)
                const double end = st[T.n - 1].s + T.dir * len / 2, vp = m_max(PL_V, 22.0);
                double a = 0.2, top = 15.0; freight_run_perf(fr, &a, &top);
                const int q = siding_ahead(T.way, T.dir, front, end, 450, len, false, i);
                if (q >= 0) { const double near = T.dir > 0 ? SIDING[q][0] : SIDING[q][1], far = T.dir > 0 ? SIDING[q][1] : SIDING[q][0]; return gap + (near - front) * T.dir < vp * ((far - front) * T.dir / (0.8 * top) + 60); }
                const double D = m_abs(end - front), vf = m_clamp(D / m_max((double)st[T.n - 1].t - t, 60.0), 1.0, 21.0);
                return gap < m_min(D * (vp - vf) / vf, 60000.0);
            };
            if (fr >= 0 && mode == 0 && (mo >= 0 || mi >= 0)) {       // (after 0.2.82) in its yard, or on its way out of it or into it
                const double tOut = st[0].t - YARD_GAP - Dout, tIn = st[T.n - 1].t + endLate + YARD_GAP;
                int ph = 0;
                if (mo >= 0 && t < st[0].t - YARD_GAP) ph = t < tOut ? 1 : 2;
                else if (mi >= 0 && t > tIn) ph = t < tIn + Din ? 3 : 4;
                // (As a run begins the trains are put where their clocks have them, unasked; but never on the player's own
                // train, which may begin in the same yard: one that would stand where it stands waits its turn, and one that
                // would be part way through a move over the track it stands on, or standing done where it stands, is not run.)
                if (ph && NSL_PLACING && PL_MOVE) {
                    const int mv = ph <= 2 ? mo : mi; int leg = 0; double arc = 0, v = 0;
                    fm_at(mv, len, ph >= 3, ph == 1 ? 0.0 : ph == 2 ? t - tOut : ph == 3 ? t - tIn : Din + 1, &leg, &arc, &v);
                    if (yard_meets(mv, fm_leg_of(mv, leg), arc + 40, len + 80, ph == 2 || ph == 3, PL_LEG - 1, PL_ARC, PL_MLEN)) { if (ph != 1) TT_MODE[i] = 3; k--; n.live = false; break; }
                }
                if (ph == 1 && !wasOut && !NSL_PLACING && !yard_place_free(c, k - 1, i, mo, len)) {      // its place in the yard is taken: not yet
                    if (t + dt >= tOut) TT_DELAY[i] += (float)dt;
                    if (TT_DELAY[i] > 1800) TT_MODE[i] = 3;
                    k--; n.live = false; break;
                }
                if (ph == 1 && !NSL_PLACING && dt > 0 && t + dt >= tOut && (threatened(front - T.dir * len, front) || !move_clear(c, k - 1, i, mo, len, false, T.dir, clock, weekday, dst))) {
                    TT_DELAY[i] += (float)dt;                                                            // its move out is due and it may not begin
                    if (TT_DELAY[i] > 1800) { TT_MODE[i] = 3; k--; n.live = false; break; }
                }
                if (ph == 0 && mi >= 0 && !NSL_PLACING && dt > 0 && t <= tIn && t + dt > tIn && !move_clear(c, k - 1, i, mi, len, true, T.dir, clock, weekday, dst)) {
                    TT_DELAY[i] += (float)dt; MOVE_HELD[i] += (float)dt;                                 // standing on the main at the end of its run, and it may not go in
                    if (MOVE_HELD[i] > 300) { TT_MODE[i] = 3; k--; n.live = false; break; }
                }
                if (ph) {
                    const int mv = ph <= 2 ? mo : mi; int leg = 0; double arc = 0, v = 0, s = 0, h0, h1;
                    fm_at(mv, len, ph >= 3, ph == 1 ? 0.0 : ph == 2 ? t - tOut : ph == 3 ? t - tIn : Din + 1, &leg, &arc, &v);
                    fm_point(leg, arc, &s);
                    n.move = mv + 1; n.leg = leg + 1; n.arc = arc; n.yard = ph; n.s = s; n.v = n.vr = v; n.stop = 0; n.lift = 1; n.ended = false;
                    n.clear = !fm_holds(leg, arc, len, 0, 0, &h0, &h1) && !fm_holds(leg, arc, len, 1, 0, &h0, &h1);      // wholly off both main tracks
                    TT_OUT[i] = true; TT_HV[i] = -1; TT_ASIDE[i] = false;
                    break;
                }
            }
            if (fr >= 0 && mode == 0 && !wasOut && !NSL_PLACING && threatened(n.s - T.dir * len, n.s)) {
                if (t >= st[0].t) TT_DELAY[i] += (float)dt;
                if (TT_DELAY[i] > 1800) TT_MODE[i] = 3;
                k--; n.live = false; break;
            }
            // A passenger train is not sent out from a station into the player's train standing there: it waits, late by as long, until
            // that train has gone (half an hour late, it is not run that day). And as a run begins none is put where the player's train stands
            if (fr < 0 && !cta && mode == 0 && !wasOut && plDir == T.dir && PL_LEN > 0) {
                const double gap = (n.s - T.dir * len - PL_FRONT) * T.dir;
                if (gap > -(PL_LEN + len + 60) && gap < (NSL_PLACING ? 60.0 : 0.0)) {      // (0.3.19: only where that train stands; it was anywhere within sight ahead of it)
                    if (NSL_PLACING) TT_MODE[i] = 3; else if (t >= st[0].t) TT_DELAY[i] += (float)dt;
                    if (TT_DELAY[i] > 1800) TT_MODE[i] = 3;
                    k--; n.live = false; break;
                }
            }
            // Can it stand in passing track q, off the main, before the player's train is within 600 m of that track? By what it can run
            // to it at (a limited's 67 mph; a freight what it makes), and backing in at 11 mph if the track is joined at its far end only
            auto makes = [&](int q, double front) {
                if (q < 0) return false;
                const bool stub = SIDING_ENDS[q] != 3; const double near = T.dir > 0 ? SIDING[q][0] : SIDING[q][1], far = T.dir > 0 ? SIDING[q][1] : SIDING[q][0];
                double a = 0.7, top = 30; if (fr >= 0) freight_run_perf(fr, &a, &top);
                const double run = ((stub ? far + T.dir * (len + 20) : far) - front) * T.dir, mine = run / (0.9 * top) + top / (2 * a) + 20 + (stub ? (len + 60) / 5.0 + 20 : 0);
                return mine < ((near - PL_FRONT) * T.dir - 600) / m_max(PL_V, 30.0);
            };
            TT_OUT[i] = true;
            bool frozen = false;
            if (mode == 0) {
                if (fr >= 0) {
                    // A freight takes the passing tracks its job names (src/freight_run.cpp), to stand there in the clear
                    // while a better train goes by on the main: it is on one from when its front comes to the first switch
                    // until its last car is off the other. It keeps to the main if the player's train has been ordered into
                    // that track or another train stands there.
                    int on = -1;
                    const double lo = m_min(n.s, n.s - T.dir * len), hi = m_max(n.s, n.s - T.dir * len);
                    for (int q = 0; q < NSIDING; q++) if (SIDING_SIDE[q] == T.dir && SIDING_ENDS[q] == 3 && freight_run_takes(fr, SIDING[q][0], SIDING[q][1]) && lo < SIDING[q][1] + 5 && hi > SIDING[q][0] - 5) on = q;
                    if (on >= 0 && !TT_ASIDE[i]) {
                        const double near = T.dir > 0 ? SIDING[on][0] : SIDING[on][1]; bool busy = nsl_siding_held(on);
                        for (int o = 0; o + 1 < k && !busy; o++) { const NslTrain& ot = c.trains[o]; if (ot.live && ot.aside && ot.dir == T.dir && ot.s > SIDING[on][0] - 120 && ot.s < SIDING[on][1] + 120) busy = true; }
                        if (busy || (!NSL_PLACING && (n.s - near) * T.dir > SIDING_TURN[on] * 0.5)) on = -1;      // (and it is taken at its first switch or not at all)
                    }
                    if (on >= 0) TT_ASIDE[i] = true;                                                    // (off one, of its job or taken to let the player's train by, as any train is: below)
                    for (int q = 0; q < NSIDING; q++) if (SIDING_SIDE[q] == T.dir && SIDING_ENDS[q] == 3 && freight_run_takes(fr, SIDING[q][0], SIDING[q][1]) && (q == on || (lo < SIDING[q][1] && hi > SIDING[q][0] - 4000 && T.dir > 0) || (hi > SIDING[q][0] && lo < SIDING[q][1] + 4000 && T.dir < 0))) SIDING_FREIGHT_NOW[q] = i + 1;
                    if (on >= 0 && lo > SIDING[on][0] + SIDING_TURN[on] - 5 && hi < SIDING[on][1] - SIDING_TURN[on] + 5) n.clear = true;      // wholly on it, off the main
                    // (standing there, it is not let out in front of the player's train: above)
                    if (n.clear && !moving) {
                        bool soon = false;
                        tt_where(i, t + dt + 1.0, cars, len, &soon, nullptr, nullptr);
                        if (soon && threatened(n.s - T.dir * len, n.s)) { TT_DELAY[i] += (float)dt; frozen = true; }
                    }
                }
                if (TT_ASIDE[i]) {                                                                      // coming out of a passing track: on it until it is off its end
                    bool on = false;
                    for (int q = 0; q < NSIDING; q++) if (SIDING_SIDE[q] == T.dir && m_min(n.s, n.s - T.dir * len) < SIDING[q][1] + 5 && m_max(n.s, n.s - T.dir * len) > SIDING[q][0] - 5) on = true;
                    if (!on) TT_ASIDE[i] = false;
                }
                if (plDir == T.dir && PL_LEN > 0 && moving && !plClear) {                              // the player's train ahead on our track: wait behind it
                    double gap = (PL_FRONT - T.dir * PL_LEN - n.s) * T.dir;
                    if (gap > -5 && gap < 260) { TT_DELAY[i] += (float)dt; n.v = 0; n.vr = 0; frozen = true; }
                }
                // The player's train is the inferior one, and this train is gaining on it from behind: the
                // player is ordered into the next passing track ahead to let it by.
                if (plDir == T.dir && PL_LEN > 0 && rank_of(T.kind) > PL_RANK) {
                    double gap = (PL_FRONT - T.dir * PL_LEN - n.s) * T.dir;                             // from my front to its rear
                    if (ORD_STAGE == 0 && gap > 0 && gap < 14000 && mine > PL_V + 1.5 && gap / (mine - PL_V) < 600)
                        { int q = siding_ahead(LINE, T.dir, PL_FRONT, T.dir < 0 ? -1e9 : 1e9, 500, PL_LEN, true); if (q >= 0) { ORD_STAGE = 1; ORD_SID = q; ORD_TT = i; ORD_NO = T.no; } }
                    // (After 0.2.81.) A freight the player drives is put into the last passing track it will come to before this
                    // train is upon it. As it nears one (its first switch within 2.5 km), if this train, within 20 km and gaining,
                    // would come up with it inside forty minutes and before it could reach the next passing track beyond, it is
                    // ordered in there, however far off this train still is: north of Northbrook there is no other for 24 miles.
                    if (PL_RANK < 0 && ORD_STAGE == 0 && gap > 0 && gap < 20000 && mine > PL_V + 1.5) {
                        const int q = siding_ahead(LINE, T.dir, PL_FRONT, T.dir < 0 ? -1e9 : 1e9, 500, PL_LEN, true);
                        if (q >= 0 && ((T.dir > 0 ? SIDING[q][0] : SIDING[q][1]) - PL_FRONT) * T.dir < 2500) {
                            const int r = siding_ahead(LINE, T.dir, T.dir > 0 ? SIDING[q][1] : SIDING[q][0], T.dir < 0 ? -1e9 : 1e9, 500, PL_LEN, true);
                            const double toNext = r >= 0 ? ((T.dir > 0 ? SIDING[r][1] : SIDING[r][0]) - PL_FRONT) * T.dir : 1e12;
                            if (gap / (mine - PL_V) < m_min(toNext / m_max(PL_V, 8.0) + 120, 2400.0)) { ORD_STAGE = 1; ORD_SID = q; ORD_TT = i; ORD_NO = T.no; }
                        }
                    }
                    // (and standing there told to go on, it is held for another better train within ten minutes of it)
                    if (PL_RANK < 0 && ORD_STAGE == 3 && plClear && PL_V < 0.5 && ORD_TT != i && gap > 0 && gap < 20000 && mine > 1.5 && gap / mine < 600) { ORD_STAGE = 2; ORD_TT = i; ORD_NO = T.no; }
                    if (ORD_STAGE >= 1 && ORD_TT == i) {
                        ORD_SEEN = true;
                        if (ORD_STAGE < 3 && (n.s - T.dir * len - PL_FRONT) * T.dir > 100) ORD_STAGE = 3;      // its rear is past my front: it has gone by
                    }
                }
                // (a passenger train does not clear the main for a freight the player drives: that freight follows it, by the signals)
                if (plDir == T.dir && PL_LEN > 0 && PL_V > (cta ? 4 : 1) && !TT_ASIDE[i] && !(PL_RANK < 0 && rank_of(T.kind) > PL_RANK)) {      // the player's train coming up behind, and gaining
                    double gap = (n.s - T.dir * len - PL_FRONT) * T.dir;                                // from its front to my rear
                    // (ten minutes before it would be caught, so that it is inside and standing in good time)
                    if (gap > 0 && gap < 14000 && PL_V > mine + 1.5 && gap / (PL_V - mine) < 600) {
                        const int sid = n.electro ? -1 : siding_ahead(T.way, T.dir, n.s, st[T.n - 1].s + T.dir * len / 2, 450, len, false, i);       // the first passing track far enough ahead to stop in, if it comes before the end of my run
                        if (cta || makes(sid, n.s)) {                   // (north of the 'L' with no track it can be clear in in time, it keeps its run: 0.3.19)
                            TT_MODE[i] = 1; TT_POS[i] = n.s; TT_V[i] = (float)mine; mode = 1; TT_SID[i] = (signed char)sid;
                            if (timed) TT_POS[i] -= T.dir * mine * dt;      // (it runs on from where it was a step ago: it had moved this step's distance twice, once by its timetable and once below)
                        }
                    }
                }
                // (After 0.2.64.) Coming out of a passing track it keeps the figure for its turnouts, and it starts from a
                // stand there (TT_HV, set where it is released): the same slowing of its clock as for a CTA train ahead.
                int onSiding = -1;
                if (timed && TT_ASIDE[i]) for (int q = 0; q < NSIDING; q++) if (SIDING_SIDE[q] == T.dir && m_min(n.s, n.s - T.dir * len) < SIDING[q][1] + 5 && m_max(n.s, n.s - T.dir * len) > SIDING[q][0] - 5) onSiding = q;
                const double want = moving ? m_max(mine, 0.0) : 0, speed = TT_HV[i] >= 0 ? (double)TT_HV[i] : want;      // the speed my timetable has me making; and what I am making
                const double road = mode == 0 && !frozen ? junction_room(n, speed) : 1e9;                // (what a train of another line, or the player's, leaves me where the two lines meet)
                if ((cta || onSiding >= 0 || road < 1e8 || (timed && TT_HV[i] >= 0)) && mode == 0 && !frozen) {       // a CTA train on the track ahead, or about to be
                    const double room = m_min(cta ? c.room(T.way, T.dir, n.s, len, speed, 700.0) : 1e9, road), capC = room > 1e8 ? 1e9 : m_sqrt(m_max(2 * 0.9 * room, 0.0));
                    const double cap = onSiding >= 0 ? m_min(capC, siding_cap(onSiding, n.s, len, T.dir, speed, dt)) : capC;
                    float& hv = TT_HV[i];
                    n.vr = want;
                    if (hv >= 0 || want > cap) {
                        double v = m_min(want, cap);
                        if (hv >= 0) v = m_min(v, hv + (fr >= 0 ? 0.25 : 0.7) * dt);
                        if (want > 0.05) TT_DELAY[i] += (float)(dt * (1 - v / want));
                        n.wait = want > capC; n.vr = v;
                        if (v < 0.05 && want > 0.05) n.v = 0;
                        hv = v > want - 1e-3 && cap >= want ? -1.0f : (float)v;
                    }
                } else if (mode == 0 && !frozen) TT_HV[i] = -1;
            }
            if (mode == 1 || mode == 4) {
                double end = st[T.n - 1].s + T.dir * len / 2, dest = end; const int q = TT_SID[i]; const bool siding = q >= 0, stub = siding && SIDING_ENDS[q] != 3;
                if (siding) {
                    const double far = T.dir > 0 ? SIDING[q][1] : SIDING[q][0];
                    // run in and stand short of the far switch; or (joined at the far end only) run by until the rear is clear of the switch, then back in clear of it
                    dest = mode == 4 ? far - T.dir * (SIDING_TURN[q] + 8) : stub ? far + T.dir * (len + 20) : far - T.dir * (SIDING_TURN[q] + 15);
                }
                const int go = mode == 4 ? -T.dir : T.dir;
                double behind = (TT_POS[i] - T.dir * len - PL_FRONT) * T.dir;                         // the player's front behind my rear
                double left = (dest - TT_POS[i]) * go;
                double want = mode == 4 ? 5.0 : behind < 1800 ? m_clamp(PL_V + 3.0, 16.0, 35.8) : cta ? 26.0 : 30.0;      // at a limited's pace, faster only with the player close behind; backing at 11 mph
                if (fr >= 0) { double a, top; freight_run_perf(fr, &a, &top); want = m_min(want, top); }                       // (a freight: no faster than a freight runs)
                if (cta && go == T.dir) { const double room = c.room(T.way, T.dir, TT_POS[i], len, TT_V[i], 700.0); if (room < left) { left = room; n.wait = true; } }      // (and no nearer a CTA train ahead than any other of ours comes)
                double vmax = m_min(want, m_sqrt(m_max(2 * 0.9 * (left - 0.3), 0.0)));
                if (timed) {      // (after 0.2.64) no more than the restrictions let the whole train make, braking for each lower one ahead; and through the turnouts of the passing track it takes
                    if (go == T.dir) vmax = m_min(vmax, limit_line_cap(rd, TT_POS[i], len, T.dir, TT_V[i], LIM_NSL, 0.9, dt));
                    else vmax = m_min(vmax, limit_line_over(rd, TT_POS[i] - T.dir * (len + 40), TT_POS[i], T.dir, LIM_NSL));
                    if (siding && (!stub || mode == 4)) vmax = m_min(vmax, go == T.dir ? siding_cap(q, TT_POS[i], len, T.dir, TT_V[i], dt) : limit_named("North Shore", "passing track"));
                }
                if (TT_V[i] < vmax) TT_V[i] = (float)m_min(vmax, TT_V[i] + (fr >= 0 ? 0.25 : 0.7) * dt); else TT_V[i] = (float)m_max(vmax, TT_V[i] - 1.1 * dt);
                TT_POS[i] += go * TT_V[i] * dt;
                TT_ASIDE[i] = siding && (!stub || mode == 4);
                n.s = TT_POS[i]; n.v = TT_V[i]; n.vr = TT_V[i]; n.stop = 1e9;
                if (left < 1.0 && TT_V[i] < 0.3 && !n.wait) {
                    if (mode == 4) TT_MODE[i] = 2;
                    else if (stub) { TT_MODE[i] = 4; TT_V[i] = 0; }
                    else if (!siding && fr >= 0 && mi >= 0 && timed) {      // (after 0.2.82) at the end of its run, where its yard is: back to its own clock, a moment before its move in
                        TT_MODE[i] = 0; TT_HV[i] = -1;
                        TT_DELAY[i] = (float)(clock + wrap * 86400.0 - (st[T.n - 1].t + TT_SLIP[T.first + T.n - 1] + YARD_GAP - 2));
                    }
                    else { TT_MODE[i] = siding ? 2 : 3; if (!siding) { k--; n.live = false; break; } }
                }
            } else if (mode == 2) {
                n.s = TT_POS[i]; n.v = 0; n.vr = 0; n.clear = true;
                double behind = (TT_POS[i] - (PL_FRONT - T.dir * PL_LEN)) * T.dir;                      // how far the player's rear still has to come to pass my front
                if (plDir != T.dir || PL_LEN <= 0 || behind < -120 || behind > 30000) {                // gone by (or no longer coming): back to the timetable from here
                    double lo = st[0].t, hi = st[T.n - 1].t;
                    if (timed) hi = tt_when(i, TT_POS[i], cars, len);
                    else for (int it = 0; it < 40; it++) { double m = (lo + hi) / 2; if ((tt_front(T, m, len, nullptr) - TT_POS[i]) * T.dir < 0) lo = m; else hi = m; }
                    double late = clock + wrap * 86400.0 - hi;
                    if (late >= 0) { TT_DELAY[i] = (float)late; TT_MODE[i] = 0; if (timed) TT_HV[i] = 0; }      // (ahead of its time, it stands until its time comes round; and it starts from the stand it is at)
                }
            }
            n.aside = TT_ASIDE[i];
            break;
        }
    }
    for (; k < NSL_MAX_TRAINS; k++) c.trains[k].live = false;
    // the order runs its course: in the clear and standing, wait; the other train gone (or gone off the line), proceed; off the far end of the passing track, over
    if (ORD_STAGE >= 1) {
        if (!c.on || PL_DIR == 0 || ORD_SID < 0) ORD_STAGE = 0;
        else {
            if (!ORD_SEEN && ORD_STAGE < 3) ORD_STAGE = 3;
            if (ORD_STAGE == 1 && plClear && PL_V < 0.5) ORD_STAGE = 2;
            if (PL_DIR < 0 ? PL_FRONT + PL_LEN < SIDING[ORD_SID][0] - 5 : PL_FRONT - PL_LEN > SIDING[ORD_SID][1] + 5) ORD_STAGE = 0;      // out at the far switch
        }
    }
    if (ORD_STAGE >= 1) route_aside = PASSING_TRACKS[ORD_SID]; else { route_aside = nullptr; ORD_SID = -1; }
}
void nsl_reset(Nsl& c, double clock, int weekday, bool dst, bool on) {
    c.on = on;
    run_tables();
    for (int i = 0; i < TT_MAX; i++) { TT_DELAY[i] = 0; TT_MODE[i] = 0; TT_ASIDE[i] = false; TT_HV[i] = -1; TT_OUT[i] = false; TT_FITTED[i] = 0; MOVE_HELD[i] = 0; }
    for (NslTrain& t : c.trains) t.live = false;
    for (int q = 0; q < 16; q++) SIDING_FREIGHT[q] = SIDING_FREIGHT_NOW[q] = 0;
    for (Prof& q : PROF) { run_free(q.rp); q.used = 0; }
    ORD_STAGE = 0; ORD_SID = -1; route_aside = nullptr;
    NSIDING = -1;
    NSL_LAST_CLOCK = -1;
    NSL_PLACING = true;                                    // (wherever a CTA train stands: the sim takes those off the line, cta_route_trains)
    nsl_step(c, clock, weekday, dst);                  // every train where the timetable has it at this moment
    NSL_PLACING = false;
}
double nsl_train_limit(const Nsl& c, int train) {
    const NslTrain& t = c.trains[train]; const double len = len_of(t); const RouteData& rd = line_route_of(t.way);
    double l = limit_line_over(rd, t.s - t.dir * len, t.s, t.dir, LIM_NSL);
    if (t.lift > 1 && l < t.liftMost) l = m_min(l * t.lift, t.liftMost);
    return l;
}
double nsl_late(const Nsl& c, int train) { const NslTrain& t = c.trains[train]; return c.on && t.live && t.tt >= 0 && t.tt < TT_MAX ? TT_DELAY[t.tt] : 0; }
static bool on_line(const NslTrain& t, int line) { return m_min(t.s, t.s - t.dir * len_of(t)) < line_shared(t.way, line); }      // is any of it on the track of that line: its own, or as far as the two go together
bool nsl_train(const Nsl& c, int k, double& front, int& dir, double& v, double& len, int line) {
    const NslTrain& t = c.trains[k];
    if (!c.on || !t.live || t.move || !on_line(t, line < 0 ? LINE : line)) return false;         // (one on the yards' tracks is not on the line: nsl_on_move)
    front = t.s; dir = t.dir; v = t.v; len = len_of(t);
    return true;
}
int nsl_car_count(const Nsl& c, int train) { return c.on && c.trains[train].live && !c.trains[train].electro && !c.trains[train].freight ? c.trains[train].cars : 0; }
int nsl_freight(const Nsl& c, int train) { const NslTrain& t = c.trains[train]; if (!c.on || !t.live || !t.freight) return 0; int n = 0; freight_run_cars(t.freight - 1, &n); return n; }
double nsl_length(const Nsl& c, int train) { return len_of(c.trains[train]); }
bool nsl_electroliner(const Nsl& c, int train, double* s, int* dir) {
    const NslTrain& t = c.trains[train];
    if (!c.on || !t.live || !t.electro) return false;
    *s = t.s; *dir = t.dir; return true;
}
// the middle of the track a train is on, at a place along the line
static V3 train_track(const NslTrain& t, double s) {
    const RouteData& rd = line_route_of(t.way); Frame f;
    if (t.dir < 0 && route_alt_frame(rd, s, f)) return f.p;                     // southbound round the Loop: its own line
    f = route_frame(rd, s);
    if (t.aside) for (int q = 0; q < NSIDING; q++) if (SIDING_SIDE[q] == t.dir && s > SIDING[q][0] && s < SIDING[q][1]) return f.p + f.r * route_passing_lat(rd, s, PASSING_TRACKS[q]);      // on the passing track
    return t.dir > 0 ? f.p : f.p + f.r * route_southbound(rd, s);
}
// A vehicle of a freight train (0 the leading one): where it is, which it is (src/freight.h), and where its middle is along
// the line. One that rides B end first is turned end for end.
Placement nsl_freight_car(const Nsl& c, int train, int car, int* kind, int* livery, double* mid) {
    const NslTrain& t = c.trains[train]; int n = 0; const FreightCar& f = freight_run_cars(t.freight - 1, &n)[car];
    if (t.move) {                                          // on the yards' tracks: along its move's line
        const double len = len_of(t);
        *kind = f.kind; *livery = f.livery;
        if (mid) fm_point(t.leg - 1, t.arc - (fm_leg_dir(t.leg - 1) > 0 ? f.mid : len - f.mid), mid);
        return fm_place(t.leg - 1, t.arc, len, f);
    }
    const double m = t.s - t.dir * f.mid;
    const V3 a = train_track(t, m + t.dir * f.truckC / 2), b = train_track(t, m - t.dir * f.truckC / 2);
    const V3 fwd = normalize(a - b) * (f.turned ? -1.0 : 1.0);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *kind = f.kind; *livery = f.livery; if (mid) *mid = m;
    return p;
}
Placement nsl_car_placement(const Nsl& c, int train, int car, int* type) {
    const NslTrain& t = c.trains[train];
    double mid = t.s - t.dir * (car * (CAR_L + CAR_GAP) + CAR_L / 2);
    auto at = [&](double s) { return train_track(t, s); };
    V3 a = at(mid + t.dir * TRUCK_C / 2), b = at(mid - t.dir * TRUCK_C / 2);
    V3 fwd = normalize(a - b);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = (car == 1 && t.lead) ? 3 + t.lead : ((t.no * 5 + car * 3) & 3);      // the odd car rides second; the coaches carry four different numbers
    return p;
}
// A vehicle of a freight train driven by the player (run: whose train it is; car 0 leading), the train's front at frontS.
Placement nsl_place_freight(const RouteData& rd, double frontS, int dir, int run, int car, int* kind, int* livery, double* mid) {
    int n = 0; const FreightCar& f = freight_run_cars(run, &n)[car];
    const double m = frontS - dir * f.mid;
    auto at = [&](double s) {
        Frame fr;
        if (dir < 0 && route_alt_frame(rd, s, fr)) return fr.p;
        fr = route_frame(rd, s);
        return dir > 0 ? fr.p + fr.r * route_player_northbound(rd, s) : fr.p + fr.r * route_player_southbound(rd, s);
    };
    const V3 a = at(m + dir * f.truckC / 2), b = at(m - dir * f.truckC / 2);
    const V3 fwd = normalize(a - b) * (f.turned ? -1.0 : 1.0);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *kind = f.kind; *livery = f.livery; if (mid) *mid = m;
    return p;
}
Placement nsl_place_car(const RouteData& rd, double frontS, int dir, int car, int cars, int* type) {
    double mid = frontS - dir * (car * (CAR_L + CAR_GAP) + CAR_L / 2);
    auto at = [&](double s) {
        Frame f;
        if (dir < 0 && route_alt_frame(rd, s, f)) return f.p;
        f = route_frame(rd, s);
        return dir > 0 ? f.p + f.r * route_player_northbound(rd, s) : f.p + f.r * route_player_southbound(rd, s);
    };
    V3 a = at(mid + dir * TRUCK_C / 2), b = at(mid - dir * TRUCK_C / 2);
    V3 fwd = normalize(a - b);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = cars >= 4 && car == 2 ? 5 : (car * 3 + 1) & 3;                       // a dining car third in a long train; the coaches carry four numbers
    return p;
}
// The raised (rear) pole of a car of this type: its base and resting place in the car's own
// coordinates, and how far its base is behind the car's middle. The dining car has none.
V3 nsl_headlamp() { return V3{0, BELT - 0.24, -CAR_L / 2 - 0.26}; }      // (where end_glow puts the lamp's glow)
// (the bulkhead between the leading platform and the body: the platform's light is the motorman's, src/sim.cpp, "The cab light")
double nsl_inside_builder(int type, MeshBuilder& in) { Mesh none; car_meshes(type < 4 ? 0 : type - 3, "741", none, none, &in); return -CAR_L / 2 + PLATFORM; }
bool nsl_pole(int type, V3& base, V3& rest, double& behindMid) {
    if (type == 5) return false;
    const double h = CAR_L / 2;
    base = V3{0, EAVE + RISE + 0.20, h - 4.55}; rest = V3{0, EAVE + RISE - 0.05, h - 0.25}; behindMid = h - 4.55;
    return true;
}
double nsl_car_mid(const NslTrain& t, int car) { return t.s - t.dir * (car * (CAR_L + CAR_GAP) + CAR_L / 2); }
double nsl_car_mid_at(double frontS, int dir, int car) { return frontS - dir * (car * (CAR_L + CAR_GAP) + CAR_L / 2); }
bool nsl_on_move(const Nsl& c, int k, V3* middle, double* v) {
    const NslTrain& t = c.trains[k];
    if (!c.on || !t.live || !t.move) return false;
    if (middle) *middle = fm_point(t.leg - 1, t.arc - len_of(t) / 2);
    if (v) *v = t.v;
    return true;
}
bool nsl_move_near(const Nsl& c, int k, V3 p, double reach, double seconds) {
    const NslTrain& t = c.trains[k];
    if (!c.on || !t.live || !t.move) return false;
    const double len = len_of(t), ahead = t.yard == 2 || t.yard == 3 ? m_max(t.v * seconds, 30.0) : 0;      // (on its move it will be moving soon if it is not)
    const double a = t.arc - len, b = m_min(t.arc + ahead, m_max(fm_leg_length(t.leg - 1), t.arc));
    const int n = (int)((b - a) / 4.0) + 2;
    for (int q = 0; q <= n; q++) { const V3 w = fm_point(t.leg - 1, a + (b - a) * q / n); const double dx = w.x - p.x, dz = w.z - p.z; if (dx * dx + dz * dz < reach * reach) return true; }
    return false;
}
int nsl_move_holds(const Nsl& c, int k, double seconds, double (*spans)[2]) {
    const NslTrain& t = c.trains[k]; int n = 0;
    if (!c.on || !t.live || !t.move) return 0;
    const double ahead = t.yard == 2 || t.yard == 3 ? m_max(t.v * seconds, 30.0) : 0;
    for (int tr = 0; tr < 2; tr++) if (fm_holds(t.leg - 1, t.arc, len_of(t), tr, ahead, &spans[n][0], &spans[n][1])) n++;
    return n;
}
bool nsl_occupies(const Nsl& c, int line, int dir, double s0, double s1) {
    if (!c.on) return false;
    for (int i = 0; i < NSL_MAX_TRAINS; i++) {
        const NslTrain& t = c.trains[i];
        if (!t.live || !on_line(t, line)) continue;
        if (t.move) {      // a freight on the yards' tracks: what it is on of this track; on its move, all it has still to take of it
            double a, b; const int tr = dir > 0 ? 0 : 1; const double len = len_of(t);
            const bool held = t.yard == 2 || t.yard == 3 ? fm_will_hold(t.move - 1, fm_leg_of(t.move - 1, t.leg - 1), t.arc, len, tr, &a, &b) : fm_holds(t.leg - 1, t.arc, len, tr, 0, &a, &b);
            if (held && b >= s0 && a <= s1) return true;
            continue;
        }
        if (t.dir != dir || t.clear) continue;
        double a = t.s, b = t.s - t.dir * len_of(t);
        if (m_max(a, b) >= s0 && m_min(a, b) <= s1) return true;
    }
    return false;
}
