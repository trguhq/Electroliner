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

const double CAR_L = 16.85, CAR_W = 2.64, CAR_GAP = 0.60, TRUCK_C = 9.96;
const double SILL = 1.035, FLOOR = 1.19, BELT = 2.10, HEAD = 2.86, EAVE = 3.18, RISE = 0.52;
const double PLATFORM = 1.686, BAY = 0.8983;
const double ACCEL = 0.55, BRAKE = 0.80, DWELL = 30.0;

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
static const char* glyph(char c, double& w) {
    w = 4;
    switch (c) {
        case 'A': return "aaaiemiiia agig";
        case 'C': return "ikgmcmakaccagaic";
        case 'D': return "aaamgmikicgaaa";
        case 'E': return "imamaaia aggg";
        case 'G': return "ikgmcmakaccagaicigeg";
        case 'H': return "aaam iaim agig";
        case 'I': w = 0; return "aaam";
        case 'K': return "aaam agim agia";
        case 'L': return "amaaia";
        case 'M': return "aaamegimia";
        case 'N': return "aaamiaim";
        case 'O': case '0': return "cagaicikgmcmakacca";
        case 'R': return "aaamgmikiiggag egia";
        case 'S': return "ikgmcmakaicgggieicgacaac";
        case 'T': return "amim emea";
        case 'U': return "amaccagaicim";
        case 'W': return "amcaeggaim";
        case '&': return "iacickemgkgiaeaccaeaie";
        case '1': w = 2; return "ckemea";
        case '2': return "akcmgmikiiaaia";
        case '3': return "akcmgmikiiggeg ggieicgacaac";
        case '4': return "gagmaeie";
        case '5': return "imamagggieicgacaac";
        case '6': return "ikgmcmakaccagaicieggag";
        case '7': return "amimca";
        case '8': return "cgaiakcmgmikiiggcgaeaccagaiciegg";
        case '9': return "accagaicikgmcmakaicgig";
    }
    w = 3; return "";
}
// a line of lettering on the car's side (sd +1 right, -1 left), centred on zc, reading the right way from outside
static void lettering(MeshBuilder& mb, int sd, double x, const char* text, double zc, double y0, double height, double gap, double th, Col c) {
    double u = height / 6, W = -gap * u, w;
    for (const char* p = text; *p; p++) { glyph(*p, w); W += (w + gap) * u; }
    double pen = -W / 2;
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, w);
        bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu = pen + (g[0] - 'a') / 2.0 * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto P = [&](double a, double b) { return V3{x, y0 + b, zc - sd * a}; };
                    V3 A = P(pu - eu - hu, pv - ev - hv), B = P(gu + eu - hu, gv + ev - hv), C = P(gu + eu + hu, gv + ev + hv), D = P(pu - eu + hu, pv - ev + hv);
                    if (sd > 0) mb.quad(A, B, C, D, c); else mb.quad(D, C, B, A, c);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * u;
    }
}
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
static void car_meshes(int type, const char* number, Mesh& shell, Mesh& inside) {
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
            V3 a = {0, EAVE + RISE + 0.20, zb}, b = e > 0 ? V3{0, EAVE + 2.25, zb + 4.1} : V3{0, EAVE + RISE - 0.05, -h + 0.25};
            V3 s2 = {0.022, 0, 0}, u = {0, 0.022, 0};
            mb.quad(a - s2, b - s2, b + s2, a + s2, iron); mb.quad(a - u, a + u, b + u, b - u, iron);
            if (e > 0) bx(mb, b + V3{-0.04, -0.03, -0.10}, b + V3{0.04, 0.05, 0.10}, rgb(0.50, 0.36, 0.20));      // the shoe on the wire
            bx(mb, V3{-0.05, EAVE + 0.10, e * (h - 0.08) - 0.03}, V3{0.05, EAVE + 0.34, e * (h - 0.08) + 0.03}, iron);   // the hook at the end
        }
    }
    for (int e = -1; e <= 1; e += 2) {
        for (int sd = -1; sd <= 1; sd += 2) bx(mb, V3{sd * 1.02 - 0.07, HEAD + 0.02, e * (hs + 0.22) - 0.07}, V3{sd * 1.02 + 0.07, HEAD + 0.20, e * (hs + 0.22) + 0.07}, iron);      // marker lamps on the corner posts
        // the headlight, hung on the train door below its window: a round case
        for (int k = 0; k < 10; k++) {
            double a0 = 2 * PI * k / 10, a1 = 2 * PI * (k + 1) / 10, r = 0.17, zc = e * (h + 0.02), zf = e * (h + 0.22), yc = BELT - 0.24;
            V3 p0 = {r * m_cos(a0), yc + r * m_sin(a0), zc}, p1 = {r * m_cos(a1), yc + r * m_sin(a1), zc}, q0 = p0, q1 = p1, cf = {0, yc, zf}; q0.z = q1.z = zf;
            if (e > 0) { mb.quad(p0, p1, q1, q0, rgb(0.20, 0.20, 0.21)); mb.quad(cf, q0, q1, cf, rgb(0.86, 0.86, 0.80)); } else { mb.quad(p1, p0, q0, q1, rgb(0.20, 0.20, 0.21)); mb.quad(cf, q1, q0, cf, rgb(0.86, 0.86, 0.80)); }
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
    in.quad(V3{iw, FLOOR, -h}, V3{iw, FLOOR, h}, V3{-iw, FLOOR, h}, V3{-iw, FLOOR, -h}, floorc);
    in.quad(V3{iw, cy, -h}, V3{-iw, cy, -h}, V3{-iw, cy, h}, V3{iw, cy, h}, ceilc);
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
    shell = mb.finish(); inside = in.finish();
}
static void halo(MeshBuilder& mb, V3 c, double r, Col col, double strength) {
    V3 n = {0, 0, c.z < 0 ? -1.0 : 1.0};
    Col in = col, out = col; in.a = (u8)(strength * 255); out.a = 0;
    u32 v = mb.vert(c, n, in);
    for (int k = 0; k <= 16; k++) { double a = 2 * PI * k / 16; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
    for (int k = 0; k < 16; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
}
static Mesh end_glow(bool rear) {
    MeshBuilder mb;
    if (!rear) { halo(mb, V3{0, BELT - 0.24, -CAR_L / 2 - 0.26}, 1.0, rgb(1.0, 0.94, 0.72), 0.85); halo(mb, V3{0, BELT - 0.24, -CAR_L / 2 - 0.27}, 0.26, rgb(1.0, 0.98, 0.88), 1.0); }
    else for (int sd = -1; sd <= 1; sd += 2) { halo(mb, V3{sd * 1.02, HEAD + 0.11, CAR_L / 2 + 0.06}, 0.34, rgb(1.0, 0.10, 0.05), 0.75); halo(mb, V3{sd * 1.02, HEAD + 0.11, CAR_L / 2 + 0.07}, 0.10, rgb(1.0, 0.35, 0.25), 1.0); }
    return mb.finish();
}

// ---------------------------------------------------------------------------------------
void nsl_init(Nsl& c, const RouteData& rd, const SceneData& sc) {
    static const char* const NUMBER[NSL_TYPES] = {"741", "752", "758", "770", "420", "418"};
    for (int k = 0; k < NSL_TYPES; k++) car_meshes(k < 4 ? 0 : k - 3, NUMBER[k], c.car[k], c.inside[k]);
    c.glow[0] = end_glow(false); c.glow[1] = end_glow(true);
    c.on = false; c.nstops[0] = c.nstops[1] = 0;
    c.s0 = ROUTE_HOWARD - 85; c.s1 = route_length(rd) - 30; c.sJct = c.s1;
    static const char* const LIMITED[] = {"Dempster Street", "Downey's", "North Chicago Junction", "Edison Court", "Zion", "Kenosha", "Racine",
                                          "Harrison Street, Milwaukee", "Mitchell Street", "Greenfield Avenue", "National Avenue", "6th and Michigan Streets, Milwaukee"};
    static const char* const LOCAL[] = {"Dempster Street", "Harmswoods", "Glenayre", "Northfield", "Northbrook", "Woodridge", "Briergate", "Highmoor", "Sheridan Elms", "Deerpath"};
    auto same = [](const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; };
    for (int i = 0; i < sc.nstations; i++) {
        const SceneStation& st = sc.stations[i];
        if (st.s < ROUTE_HOWARD + 200) continue;
        bool inStreet = st.kind == STATION_STREET || st.kind == STATION_TERMINAL;       // a car stop or the terminal: placed by where the front of a train stands
        for (const char* n : LIMITED) if (same(n, st.name) && c.nstops[0] < 24) c.stops[0][c.nstops[0]++] = st.s - (inStreet ? 30 : 45);
        for (const char* n : LOCAL) if (same(n, st.name) && c.nstops[1] < 24) c.stops[1][c.nstops[1]++] = st.s - 45;
        if (same("Deerpath", st.name)) c.sJct = st.s + 2900;         // South Upton Junction, about 1.8 miles on
    }
    if (c.sJct > c.s1) c.sJct = c.s1;
    for (int i = 0; i < NSL_MAX_TRAINS; i++) c.trains[i].live = false;
    for (int k = 0; k < 6; k++) c.lastSlot[k] = -1;
}
static double cruise(const NslTrain& t) { return t.kind == 0 ? 31.0 : 26.0; }                    // 70 and 58 mph
static double len_of(const NslTrain& t) { return t.cars * (CAR_L + CAR_GAP); }
static double mark(const Nsl& c, const NslTrain& t, int stop) { return c.stops[t.kind][stop] + t.dir * len_of(t) / 2; }
static void spawn(Nsl& c, int kind, int dir, double clock, int slot) {
    for (int i = 0; i < NSL_MAX_TRAINS; i++) {
        NslTrain& t = c.trains[i];
        if (t.live) continue;
        double h = clock / 3600; bool rush = (h >= 6.5 && h < 9) || (h >= 16 && h < 18.5);
        t.live = true; t.kind = kind; t.dir = dir; t.cars = kind == 0 ? (rush ? 5 : 3) : 2; t.v = 0; t.dwell = 0;
        t.lead = kind == 1 ? (slot % 3 == 0 ? 1 : 0) : (dir > 0 && (int)h == 17 ? 2 : 0);      // car 420 in one local in three; a dining car in the limited of 5:58 p.m.
        double end = kind == 0 ? c.s1 : c.sJct;
        if (dir > 0) { t.s = c.s0 + len_of(t); t.next = 0; t.dwell = 20; }       // standing at Howard Street, about to leave
        else if (kind == 0) { t.s = end - len_of(t) - 4; t.next = c.nstops[kind] - 2; t.dwell = 20; }      // standing in the Milwaukee terminal, about to leave
        else { t.s = end; t.next = c.nstops[kind] - 1; t.v = cruise(t) * 0.8; }  // coming in off the Mundelein branch, already moving
        return;
    }
}
void nsl_step(Nsl& c, const RouteData&, double clock, double dt, double playerS, int playerDir) {
    if (!c.on) return;
    // each hour: a limited leaves Howard at :58 and a local at :41; southbound they reach the line's end at :10 and :25
    static const int MINUTE[4] = {58, 41, 10, 25};
    double h = clock / 3600; int hour = (int)h, minute = (int)(clock / 60) % 60;
    if (h >= 5.9 && h < 24) for (int k = 0; k < 4; k++) {
        int slot = hour * 4 + k;
        if (minute == MINUTE[k] && c.lastSlot[k] != slot) { c.lastSlot[k] = slot; spawn(c, k & 1, k < 2 ? 1 : -1, clock, hour + k); }
    }
    // in the rush hours a second limited each way, half an hour from the first (the timetable's extra trains; their exact minutes are not modelled)
    bool rush = (h >= 6.4 && h < 9.1) || (h >= 15.9 && h < 18.6);
    if (rush) for (int k = 0; k < 2; k++) {
        int slot = hour * 2 + k;
        if (minute == (k ? 40 : 28) && c.lastSlot[4 + k] != slot) { c.lastSlot[4 + k] = slot; spawn(c, 0, k ? -1 : 1, clock, hour + 7 + k); }
    }
    for (int i = 0; i < NSL_MAX_TRAINS; i++) {
        NslTrain& t = c.trains[i];
        if (!t.live) continue;
        if (t.dwell > 0) { t.dwell -= dt; continue; }
        int n = c.nstops[t.kind];
        if (t.dir > 0 && t.kind == 0 && t.next >= n) { t.live = false; continue; }      // a limited that has stood its time in the Milwaukee terminal: gone (to the yard, say)
        bool more = t.next >= 0 && t.next < n;
        double end = t.dir > 0 ? (t.kind == 0 ? c.s1 : c.sJct) : c.s0 + len_of(t);
        double left = more ? (mark(c, t, t.next) - t.s) * t.dir : (end - t.s) * t.dir + (t.dir > 0 ? 400 : 0);      // (northbound they run off the end at speed)
        // keep clear of the player's train where it is on the same track ahead
        if (playerDir == t.dir) { double gap = (playerS - TRAIN_LENGTH * (t.dir > 0 ? 1 : -1) - t.s) * t.dir; if (gap > -50) left = m_min(left, gap - 120); }
        // and of the train of this kind or the other ahead on the same track
        for (int j = 0; j < NSL_MAX_TRAINS; j++) {
            const NslTrain& o = c.trains[j];
            if (j == i || !o.live || o.dir != t.dir) continue;
            double gap = (o.s - o.dir * len_of(o) - t.s) * t.dir;
            if (gap > 0) left = m_min(left, gap - 150);
        }
        double vc = t.s > ROUTE_STREET0 - 150 ? 9.0 : cruise(t);                      // 20 mph in the streets of Milwaukee
        double vmax = m_min(vc, m_sqrt(m_max(2 * BRAKE * (left - 0.3), 0.0)));
        if (t.v < vmax) t.v = m_min(vmax, t.v + ACCEL * dt); else t.v = m_max(vmax, t.v - BRAKE * 1.3 * dt);
        t.s += t.dir * t.v * dt;
        if (more && (mark(c, t, t.next) - t.s) * t.dir < 0.5) { t.v = 0; t.dwell = DWELL; t.next += t.dir; }
        if (t.dir > 0 && t.s > (t.kind == 0 ? c.s1 : c.sJct)) t.live = false;                 // off the end of the line built, or away to Mundelein
        if (t.dir < 0 && !(t.next >= 0) && t.s <= c.s0 + len_of(t) + 0.6) { if (t.v < 0.01 && t.dwell <= 0) t.dwell = -1; if (t.s <= c.s0 + len_of(t) + 0.6 && t.v < 0.05) t.live = false; }      // arrived at Howard Street: (it goes on down the 'L', not modelled)
    }
}
void nsl_reset(Nsl& c, const RouteData& rd, double clock, bool on) {
    for (int i = 0; i < NSL_MAX_TRAINS; i++) c.trains[i].live = false;
    for (int k = 0; k < 6; k++) c.lastSlot[k] = -1;
    c.on = on;
    if (!on) return;
    double t = clock - 4200;                              // seventy minutes of service puts every train where it would be
    if (t < 0) t += 86400;
    for (int k = 0; k < 4200; k++) { nsl_step(c, rd, t, 1.0, -1e9, 0); t += 1.0; if (t >= 86400) t -= 86400; }
}
int nsl_car_count(const Nsl& c, int train) { return c.on && c.trains[train].live ? c.trains[train].cars : 0; }
Placement nsl_car_placement(const Nsl& c, const RouteData& rd, int train, int car, int* type) {
    const NslTrain& t = c.trains[train];
    double mid = t.s - t.dir * (car * (CAR_L + CAR_GAP) + CAR_L / 2);
    auto at = [&](double s) { Frame f = route_frame(rd, s); return t.dir > 0 ? f.p : f.p + f.r * route_southbound(rd, s); };
    V3 a = at(mid + t.dir * TRUCK_C / 2), b = at(mid - t.dir * TRUCK_C / 2);
    V3 fwd = normalize(a - b);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = (car == 1 && t.lead) ? 3 + t.lead : ((train * 5 + car * 3) & 3);      // the odd car rides second; the coaches carry four different numbers
    return p;
}
bool nsl_occupies(const Nsl& c, int dir, double s0, double s1) {
    if (!c.on) return false;
    for (int i = 0; i < NSL_MAX_TRAINS; i++) {
        const NslTrain& t = c.trains[i];
        if (!t.live || t.dir != dir) continue;
        double a = t.s, b = t.s - t.dir * len_of(t);
        if (m_max(a, b) >= s0 && m_min(a, b) <= s1) return true;
    }
    return false;
}
