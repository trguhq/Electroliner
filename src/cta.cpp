// The 4000-series cars and the trains made of them.
//
// Cars: dimensions from the CTA's "Rapid Transit Cars" sheet of 23 May 1951 (48 ft long,
// 8 ft 8 in wide, 12 ft 3.5 in high, truck centres 33 ft 8 in), doors and windows measured
// off its side elevations. Colours as in 1950: brown body, orange through the windows, grey
// roof (described in words by chicago-l.org; the shades here are by eye). No lettering,
// no lettering yet.
//
// Service: the North-South route (Howard to the South Side by the State Street subway) came
// up the incline north of Armitage onto the middle pair of the four tracks. Its stations and
// the "A" and "B" skip-stop pattern of 1 August 1949 are from the CTA employees' guide; the
// intervals between trains and their lengths are ASSUMED (no timetable has been found):
// rush hours 3 minutes and 8 cars, midday 5 and 6, evening 6 and 4 (8 after midnight), night 20 and 2.
#include "cta.h"
#include "line.h"
#include "limits.h"
#include "lettering.h"
#include "train.h"
// (see cta.h) Tracks 5 and 6 are the Evanston line's own, beyond the junction: the driven line's tracks 0 and 1 on that line. 7 and 8 are those of a line that
// leaves the main line short of Howard (the Ravenswood's), which has the main line's own up to there only.
int cta_col(const CtaPathPt& a) { return LINE <= LINE_EVANSTON ? (a.col < 5 ? a.col : LINE == LINE_EVANSTON && a.col < 7 ? a.col - 5 : -1) : a.col < 5 ? (line_on_main(a.s) ? a.col : -1) : a.col - 7; }
// The line whose track a course's point lies on, whichever is driven (a.col -1: none's): what our trains do goes by this, so that they are the same trains seen from every line
static int track_line(const CtaPathPt& a) { return a.col < 5 ? LINE_MAIN : a.col < 7 ? LINE_EVANSTON : LINE_RAVENSWOOD; }

const double CAR_L = 14.63, CAR_W = 2.65, CAR_GAP = 0.55, TRUCK_C = 10.26;
const double FLOOR = 1.02, BELT = 1.92, HEAD = 2.97, EAVE = 3.17, CROWN = 3.74;
const double CRUISE = 17.0, ACCEL = 0.65, BRAKE = 0.85, DWELL = 22.0;

static void bx(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 a = {lo.x, lo.y, lo.z}, b = {hi.x, lo.y, lo.z}, cc = {hi.x, lo.y, hi.z}, d = {lo.x, lo.y, hi.z}, up = {0, hi.y - lo.y, 0};
    mb.quad(a, b, b + up, a + up, c); mb.quad(b, cc, cc + up, b + up, scale(c, 0.85)); mb.quad(cc, d, d + up, cc + up, c); mb.quad(d, a, a + up, d + up, scale(c, 0.85));
    mb.quad(b + up, cc + up, d + up, a + up, c); mb.quad(b, a, d, cc, scale(c, 0.6));
}
// ---------------------------------------------------------------------------------------
// The car. Plan coordinates are (x to the right, z toward the rear); walls are built going
// round the car with the outside on the left hand (right side front to rear, across the
// rear, left side rear to front, across the front), each with its window and door openings
// cut through, glass in them, and the same wall seen from inside in the interior mesh.
// Measured off the CTA sheet's elevations and floor plans (about 16 mm to the pixel):
// 4001-4250 have five windows, a centre door and five windows a side, 4251-4455 thirteen
// windows; both have an end door each side at each end, bowed ends with a train door
// between two windows, longitudinal seats inside each end and transverse seats between.
struct P2x { double x, z; };
struct Opening { double t0, t1, y0, y1; };           // along the wall from its start, and above the rail
struct Paint { Col low, band, top, glass, sash; };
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
    double t = 0;
    for (int k = 0; k < nop; k++) {
        const Opening& w = op[k];
        rect(t, w.t0, BELT, HEAD, pt.band);                               // the pier before it
        rect(w.t0, w.t1, BELT, w.y0, pt.band); rect(w.t0, w.t1, w.y1, HEAD, pt.band);
        if (w.y0 < BELT) rect(w.t0, w.t1, w.y0, BELT, pt.band, false, 0.004);     // (a door's opening reaches lower than the belt: none do here)
        double ym = (w.y0 + w.y1) / 2;
        rect(w.t0, w.t1, ym - 0.02, ym + 0.02, pt.sash, false, -0.02);    // the meeting rail of the sash
        rect(w.t0, w.t0 + 0.03, w.y0, w.y1, pt.sash, false, -0.02); rect(w.t1 - 0.03, w.t1, w.y0, w.y1, pt.sash, false, -0.02);
        if (glass) rect(w.t0, w.t1, w.y0, w.y1, pt.glass, true, -0.03);
        t = w.t1;
    }
    rect(t, len, BELT, HEAD, pt.band);
}
// a wheel: a disc on a cross-wise axle
static void wheel(MeshBuilder& mb, double xc, double y, double z, double r, double ht, Col tyre, Col face) {
    const int N = 12;
    for (int k = 0; k < N; k++) {
        double a0 = 2 * PI * k / N, a1 = 2 * PI * (k + 1) / N;
        V3 p0 = {xc - ht, y + r * m_sin(a0), z + r * m_cos(a0)}, p1 = {xc - ht, y + r * m_sin(a1), z + r * m_cos(a1)}, wd = {2 * ht, 0, 0};
        mb.quad(p0, p1, p1 + wd, p0 + wd, tyre); mb.quad(p1, p0, p0 + wd, p1 + wd, tyre);
        V3 c0 = {xc - ht, y, z};
        mb.quad(c0, p1, p0, c0, face); mb.quad(c0 + wd, p0 + wd, p1 + wd, c0 + wd, face);
    }
}
static int side_openings(int type, Opening* op, double hs, bool rightSide) {
    // z measured from the front end of the body (the CTA sheet's left); t along the side wall, which starts 0.28 m in
    double z[20][4]; int n = 0;
    auto add = [&](double z0, double z1, double y0, double y1) { z[n][0] = z0; z[n][1] = z1; z[n][2] = y0; z[n][3] = y1; n++; };
    const double wy0 = BELT + 0.08, wy1 = HEAD - 0.08, dy0 = BELT + 0.14, dy1 = HEAD - 0.14;
    add(0.42, 1.20, dy0, dy1);
    if (type == 0) {
        for (int k = 0; k < 5; k++) add(1.93 + k * 0.84, 2.63 + k * 0.84, wy0, wy1);
        add(6.83, 7.63, dy0, dy1);
        for (int k = 0; k < 5; k++) add(8.48 + k * 0.84, 9.18 + k * 0.84, wy0, wy1);
    } else for (int k = 0; k < 13; k++) add(2.17 + k * 0.822, 2.85 + k * 0.822, wy0, wy1);
    add(CAR_L - 1.20, CAR_L - 0.42, dy0, dy1);
    double off = CAR_L / 2 - hs;
    for (int k = 0; k < n; k++) {
        int q = rightSide ? k : n - 1 - k;
        double a = z[q][0] - off, b = z[q][1] - off;
        if (!rightSide) { double L = 2 * hs; double a2 = L - b, b2 = L - a; a = a2; b = b2; }
        op[k] = {a, b, z[q][2], z[q][3]};
    }
    return n;
}
static void car_meshes(int type, Mesh& shell, Mesh& inside, MeshBuilder* keep = nullptr) {      // keep: the inside is handed over as it is built, and no mesh is made (cta_inside_builder)
    MeshBuilder mb, in;
    const Col brown = rgb(0.29, 0.19, 0.13), orange = rgb(0.66, 0.34, 0.12), roofc = rgb(0.38, 0.39, 0.40), dark = rgb(0.10, 0.10, 0.11), iron = rgb(0.16, 0.16, 0.17);
    const Paint outside = {brown, orange, brown, rgb(0.55, 0.62, 0.62, 0.30), rgb(0.20, 0.13, 0.09)};
    const Paint lining = {rgb(0.22, 0.30, 0.25), rgb(0.74, 0.70, 0.56), rgb(0.74, 0.70, 0.56), rgb(0, 0, 0, 0), rgb(0.36, 0.30, 0.22)};
    const double h = CAR_L / 2, w = CAR_W / 2, hs = h - 0.28, ex = 0.48, yLow = FLOOR - 0.12;
    P2x ring[9] = {{w, -hs}, {w, hs}, {ex, h}, {-ex, h}, {-w, hs}, {-w, -hs}, {-ex, -h}, {ex, -h}, {w, -hs}};
    Opening op[20];
    for (int s = 0; s < 8; s++) {
        int n = 0;
        double len = m_sqrt((ring[s + 1].x - ring[s].x) * (ring[s + 1].x - ring[s].x) + (ring[s + 1].z - ring[s].z) * (ring[s + 1].z - ring[s].z));
        if (s == 0 || s == 4) n = side_openings(type, op, hs, s == 0);
        else { op[0] = {len * 0.16, len * 0.84, BELT + (s == 2 || s == 6 ? 0.06 : 0.12), HEAD - 0.12}; n = 1; }      // the train door's window, or an end window
        wall(mb, ring[s], ring[s + 1], op, n, yLow, EAVE, outside, 0, false, true);
        wall(in, ring[s], ring[s + 1], op, n, FLOOR, HEAD + 0.14, lining, 0.07, true, false);
    }
    // doors: the leaves show as panels set back a little below their windows
    for (int sd = -1; sd <= 1; sd += 2) {
        double x = sd * (w + 0.006);
        auto leaf = [&](double z0, double z1) {
            Col c = scale(brown, 0.82);
            if (sd > 0) mb.quad(V3{x, yLow + 0.04, z0}, V3{x, yLow + 0.04, z1}, V3{x, BELT + 0.10, z1}, V3{x, BELT + 0.10, z0}, c);
            else mb.quad(V3{x, yLow + 0.04, z1}, V3{x, yLow + 0.04, z0}, V3{x, BELT + 0.10, z0}, V3{x, BELT + 0.10, z1}, c);
        };
        leaf(-h + 0.30, -h + 1.32); leaf(h - 1.32, h - 0.30);
        if (type == 0) leaf(-h + 6.70, -h + 7.76);
        for (int e = -1; e <= 1; e += 2) bx(mb, V3{sd > 0 ? w - 0.02 : -w - 0.26, yLow - 0.28, e > 0 ? h - 1.30 : -h + 0.32}, V3{sd > 0 ? w + 0.26 : -w + 0.02, yLow - 0.22, e > 0 ? h - 0.32 : -h + 1.30}, iron);      // a step under each end door
    }
    // Markings, so that the cars read as the Chicago Transit Authority's: in the brown and orange
    // of 1939-52 "some cars bore the words RAPID TRANSIT on the letter board, others did not", and
    // "the CTA simply added their early red disc herald to the sides of the cars" (chicago-l.org).
    // Which cars had the words, where the disc and the numbers sat, their sizes and colours, and
    // what the disc carried are ASSUMED: RAPID TRANSIT on the newer cars, a red disc ringed in
    // cream with the letters CTA at the middle of each side, the car's number toward each end.
    for (int sd = -1; sd <= 1; sd += 2) {
        double x = sd * (w + 0.014);
        const Col cream = rgb(0.88, 0.80, 0.52), red = rgb(0.74, 0.11, 0.09);
        if (type == 1) lettering(mb, sd, x, "RAPID TRANSIT", 0, HEAD + 0.045, 0.105, 3.2, 0.020, cream);
        const char* number = type == 0 ? "4129" : "4271";
        for (int e = -1; e <= 1; e += 2) lettering(mb, sd, x, number, e * (hs - 3.1), FLOOR + 0.40, 0.17, 1.6, 0.028, cream);
        double zc = type == 0 ? 2.0 : 0.0, yc = FLOOR + 0.50;
        for (int ring = 0; ring < 2; ring++) {
            double r = ring ? 0.25 : 0.29, xr = x + sd * 0.002 * ring; Col c = ring ? red : cream;
            V3 nrm = {(double)sd, 0, 0};
            u32 ctr = mb.vert(V3{xr, yc, zc}, nrm, c);
            for (int k = 0; k <= 20; k++) { double a = 2 * PI * k / 20; mb.vert(V3{xr, yc + r * m_sin(a), zc + r * m_cos(a)}, nrm, c); }
            for (int k = 0; k < 20; k++) mb.tri(ctr, ctr + 1 + (u32)k, ctr + 2 + (u32)k);
        }
        lettering(mb, sd, x + sd * 0.006, "CTA", zc, yc - 0.075, 0.15, 1.5, 0.026, cream);
    }
    // roof: an arch along the body, drawn in and down over the bowed ends
    const double rx[9] = {-1.0, -0.86, -0.62, -0.32, 0, 0.32, 0.62, 0.86, 1.0}, ry[9] = {0, 0.30, 0.46, 0.54, 0.57, 0.54, 0.46, 0.30, 0};
    const double rz[6] = {-h - 0.03, -hs, -hs + 0.9, hs - 0.9, hs, h + 0.03}, rw[6] = {ex + 0.08, w + 0.04, w + 0.04, w + 0.04, w + 0.04, ex + 0.08}, rh[6] = {0.50, 0.86, 1, 1, 0.86, 0.50};
    for (int j = 0; j < 5; j++)
        for (int k = 0; k < 8; k++) {
            V3 a = {rx[k] * rw[j], EAVE + ry[k] * rh[j], rz[j]}, b = {rx[k + 1] * rw[j], EAVE + ry[k + 1] * rh[j], rz[j]};
            V3 c2 = {rx[k + 1] * rw[j + 1], EAVE + ry[k + 1] * rh[j + 1], rz[j + 1]}, d = {rx[k] * rw[j + 1], EAVE + ry[k] * rh[j + 1], rz[j + 1]};
            mb.quad(b, a, d, c2, scale(roofc, 0.9 + 0.1 * ry[k] / 0.57));
        }
    for (int k = 0; k < 8; k++) {                           // the roof's ends, above the train doors
        V3 a0 = {rx[k] * rw[5], EAVE - 0.02, rz[5]}, b0 = {rx[k + 1] * rw[5], EAVE - 0.02, rz[5]}, a1 = {rx[k] * rw[5], EAVE + ry[k] * rh[5], rz[5]}, b1 = {rx[k + 1] * rw[5], EAVE + ry[k + 1] * rh[5], rz[5]};
        mb.quad(b0, a0, a1, b1, scale(roofc, 0.8));
        V3 m = {1, 1, -1}; auto fl = [&](V3 p) { return V3{p.x * m.x, p.y, -p.z}; };
        mb.quad(fl(a0), fl(b0), fl(b1), fl(a1), scale(roofc, 0.8));
    }
    if (type == 0) for (int k = 0; k < 6; k++) bx(mb, V3{-0.22, EAVE + 0.50, -5.2 + k * 2.08 - 0.3}, V3{0.22, EAVE + 0.68, -5.2 + k * 2.08 + 0.3}, scale(roofc, 0.8));      // ventilators
    else {
        bx(mb, V3{-0.30, EAVE + 0.54, -hs + 1.2}, V3{0.30, EAVE + 0.60, hs - 1.2}, rgb(0.30, 0.26, 0.21));                                                                   // roof boards, and at each end
        for (int e = -1; e <= 1; e += 2) {                  // a trolley base and the hook its pole lies on (the poles are drawn on their own)
            bx(mb, V3{-0.16, EAVE + 0.60, e * 2.9 - 0.2}, V3{0.16, EAVE + 0.76, e * 2.9 + 0.2}, iron);
            bx(mb, V3{-0.05, EAVE + 0.60, e * (hs - 0.20) - 0.04}, V3{0.05, EAVE + 0.84, e * (hs - 0.20) + 0.04}, iron);
        }
    }
    for (int e = -1; e <= 1; e += 2) {                      // marker lamps at the roof corners, an anticlimber and coupler below
        for (int sd = -1; sd <= 1; sd += 2) bx(mb, V3{sd * 0.92 - 0.07, EAVE + 0.02, e * (h - 0.16) - 0.07}, V3{sd * 0.92 + 0.07, EAVE + 0.18, e * (h - 0.16) + 0.07}, iron);
        bx(mb, V3{-0.62, yLow - 0.10, e > 0 ? h - 0.04 : -h - 0.14}, V3{0.62, yLow + 0.06, e > 0 ? h + 0.14 : -h + 0.04}, iron);
        bx(mb, V3{-0.11, 0.62, e > 0 ? h : -h - 0.42}, V3{0.11, 0.84, e > 0 ? h + 0.42 : -h}, dark);
    }
    // under the floor: sills, equipment boxes, air reservoirs
    bx(mb, V3{-w + 0.05, yLow - 0.16, -hs}, V3{w - 0.05, yLow, hs}, dark);
    const double eq[5][4] = {{-1.15, -0.45, -2.6, -1.2}, {0.35, 1.15, -2.4, -0.6}, {-1.15, -0.55, 0.2, 1.9}, {0.40, 1.15, 0.6, 2.4}, {-0.35, 0.35, -0.4, 0.6}};
    for (auto& q : eq) bx(mb, V3{q[0], 0.36, q[2]}, V3{q[1], yLow - 0.16, q[3]}, rgb(0.13, 0.13, 0.14));
    // trucks: side frames on journal boxes, four wheels, bolster, motors, and the third-rail shoe beams
    for (int e = -1; e <= 1; e += 2) {
        double zc = e * TRUCK_C / 2;
        for (int sd = -1; sd <= 1; sd += 2) {
            bx(mb, V3{sd * 0.99 - 0.06, 0.50, zc - 1.25}, V3{sd * 0.99 + 0.06, 0.66, zc + 1.25}, iron);
            for (int ax = -1; ax <= 1; ax += 2) {
                wheel(mb, sd * 0.745, 0.43, zc + ax * 0.99, 0.43, 0.065, rgb(0.22, 0.22, 0.23), rgb(0.15, 0.15, 0.16));
                bx(mb, V3{sd * 0.99 - 0.10, 0.32, zc + ax * 0.99 - 0.14}, V3{sd * 0.99 + 0.10, 0.54, zc + ax * 0.99 + 0.14}, dark);
            }
            bx(mb, V3{sd * 1.20 - 0.05, 0.20, zc - 0.80}, V3{sd * 1.20 + 0.05, 0.28, zc + 0.80}, rgb(0.26, 0.20, 0.14));
            bx(mb, V3{sd * 1.26 - 0.07, 0.12, zc - 0.22}, V3{sd * 1.26 + 0.07, 0.20, zc + 0.22}, iron);
        }
        for (int ax = -1; ax <= 1; ax += 2) { bx(mb, V3{-0.72, 0.38, zc + ax * 0.99 - 0.05}, V3{0.72, 0.48, zc + ax * 0.99 + 0.05}, iron); bx(mb, V3{-0.42, 0.20, zc + ax * 0.52 - 0.30}, V3{0.42, 0.70, zc + ax * 0.52 + 0.30}, dark); }
        bx(mb, V3{-1.02, 0.56, zc - 0.16}, V3{1.02, 0.80, zc + 0.16}, dark);
    }
    // ---- inside ----
    const Col floorc = rgb(0.25, 0.20, 0.16), ceilc = rgb(0.78, 0.75, 0.62), enamel = rgb(0.80, 0.80, 0.76), bulb = rgb(0.95, 0.90, 0.72, 0);
    const Col seatc = type == 0 ? rgb(0.66, 0.54, 0.30) : rgb(0.15, 0.30, 0.21), framec = rgb(0.20, 0.22, 0.20);      // rattan in the older cars, green plush in the newer
    double iw = w - 0.07, cy = HEAD + 0.14;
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
    for (int e = -1; e <= 1; e += 2) {                      // the bulkhead between vestibule and saloon, with its doorway, and the motorman's cab in the right-hand corner
        double zb = e * (h - 1.46);
        for (int sd = -1; sd <= 1; sd += 2) bx(in, V3{sd > 0 ? 0.40 : -iw, FLOOR, zb - 0.03}, V3{sd > 0 ? iw : -0.40, cy, zb + 0.03}, lining.band);
        bx(in, V3{-0.40, FLOOR + 1.98, zb - 0.03}, V3{0.40, cy, zb + 0.03}, lining.band);
        double cx = -e * 0.30;                                  // (right-hand as the motorman faces out of that end)
        bx(in, V3{cx < 0 ? -iw : cx, FLOOR, e > 0 ? zb + 0.03 : -h + 0.35}, V3{cx < 0 ? cx : iw, FLOOR + 1.25, e > 0 ? h - 0.35 : zb - 0.03}, lining.low);
        bx(in, V3{(cx < 0 ? -0.75 : 0.55), FLOOR + 0.95, e * (h - 0.55) - 0.10}, V3{(cx < 0 ? -0.55 : 0.75), FLOOR + 1.20, e * (h - 0.55) + 0.10}, dark);      // the controller
    }
    auto seat = [&](double x0, double x1, double z0, double z1, int back) {      // back: -1 at z0, +1 at z1, 2 along the wall at x1
        bx(in, V3{m_min(x0, x1) + 0.04, FLOOR, z0 + 0.05}, V3{m_max(x0, x1) - 0.04, FLOOR + 0.38, z1 - 0.05}, framec);
        bx(in, V3{m_min(x0, x1), FLOOR + 0.38, z0}, V3{m_max(x0, x1), FLOOR + 0.47, z1}, seatc);
        if (back == 2) bx(in, V3{x1 > x0 ? x1 - 0.07 : x1, FLOOR + 0.47, z0}, V3{x1 > x0 ? x1 : x1 + 0.07, FLOOR + 0.92, z1}, scale(seatc, 0.9));
        else bx(in, V3{m_min(x0, x1), FLOOR + 0.47, back < 0 ? z0 : z1 - 0.06}, V3{m_max(x0, x1), FLOOR + 0.93, back < 0 ? z0 + 0.06 : z1}, scale(seatc, 0.9));
    };
    double bench0 = h - 1.55, benchLen = 2.45, row0 = type == 0 ? -h + 4.62 : -h + 4.40, pitch = type == 0 ? 0.82 : 0.83; int rows = type == 0 ? 8 : 9;
    for (int sd = -1; sd <= 1; sd += 2) {
        for (int e = -1; e <= 1; e += 2) {
            double za = e > 0 ? bench0 - benchLen : -bench0, zb2 = e > 0 ? bench0 : -bench0 + benchLen;
            seat(sd * (iw - 0.46), sd * iw, za, zb2, 2);
            double zp = e > 0 ? za : zb2;                        // a stanchion at the bench's inner end, floor to ceiling
            bx(in, V3{sd * (iw - 0.46) - 0.016, FLOOR, zp - 0.016}, V3{sd * (iw - 0.46) + 0.016, cy, zp + 0.016}, enamel);
        }
        for (int r = 0; r < rows; r++) { double z0 = row0 + r * pitch; seat(sd * 0.30, sd * (iw - 0.02), z0, z0 + 0.44, r < rows / 2 ? 1 : -1); }
    }
    for (double z = -hs + 0.6; z < hs - 0.3; z += 1.22) for (int sd = -1; sd <= 1; sd += 2) bx(in, V3{sd * 0.46 - 0.05, cy - 0.11, z - 0.05}, V3{sd * 0.46 + 0.05, cy - 0.01, z + 0.05}, bulb);      // bare bulbs in two rows
    if (keep) { *keep = in; mb.clear(); return; }
    shell = mb.finish(); inside = in.finish();
}
// what shows at a train's ends after dark: two markers at the roof corners (white ahead, red behind)
// (each a soft round glow, as on the Electroliner: bright at the lamp, gone at its edge, turned to the eye and seen from before the lamp: gfx.h, halo)
static Mesh end_glow(bool rear) {
    MeshBuilder mb;
    Col c = rear ? rgb(1.0, 0.10, 0.05) : rgb(1.0, 0.93, 0.70), core = rear ? rgb(1.0, 0.35, 0.25) : rgb(1.0, 0.98, 0.88);
    double z = rear ? CAR_L / 2 + 0.06 : -CAR_L / 2 - 0.06;
    for (int sd = -1; sd <= 1; sd += 2) {
        halo_cored(mb, V3{sd * 0.92, EAVE + 0.10, z}, HALO_BEAM, V3{0, 0, rear ? 1.0 : -1.0}, rear ? 0.34 : 0.42, c, 0.75, 0.10, core, 12);
    }
    return mb.finish();
}

// How much 'L' traffic (Settings, "'L' train traffic"; the owner, 23 December 2026): 0 Low, half the trains (every interval
// doubled); 1 Medium, the intervals as they have been (the default); 2 Realistic, by day a North-South train every three
// minutes, as the one figure found for 1950 has it ("every three minutes" by day on the North-South and the Ravenswood:
// further on), where Medium has five; every course's interval follows by its share, as at Medium. In the evening and the
// night Realistic is denser in the same proportion (3.6 minutes for six in the evening, 4.8 for eight after midnight, 12
// for 20 in the small hours: ASSUMED, no figure found); the rush hours are the same three minutes at both. The North
// Shore's trains are not touched by it: they run to their timetable at every level.
// The Ravenswood keeps its share (1.35: about four minutes by day at Realistic, not the source's three). Measured over a
// Tuesday from 6 a.m. to 7:30 p.m. (tools/shot.cpp, TRAINS=6,19.5 with TRAFFIC and TRAFFIC_RAV; docs/DATA.md): with the
// Ravenswood as often as the North-South the North Shore's trains left the 'L' 26 s late on average and 18 of 95 over a
// minute late, held at Clark junction where the Ravenswood comes in; with its share kept, 16 s and 9 (Medium: 12 s and 7).
static int TRAFFIC = 1;
double CTA_REAL_RAVENSWOOD = 1.35;     // the Ravenswood's interval at Realistic, as a share of the North-South's: as at Medium (the audit can try others: tools/shot.cpp, TRAFFIC_RAV)
void cta_traffic(int level) { TRAFFIC = level < 0 ? 0 : level > 2 ? 2 : level; }
int cta_traffic_level() { return TRAFFIC; }
static double headway_medium(double clock, int weekday, int* cars) {
    double h = clock / 3600; bool work = weekday != 0;
    if (work && ((h >= 7 && h < 9) || (h >= 16.5 && h < 18.5))) { *cars = 8; return 180; }
    // Realistic: outside the rush hours every interval is 0.6 of Medium's. By day that is the three minutes of the one
    // figure found; in the evening and the night it is ASSUMED, in the same proportion (after 0.2.81: at 8 p.m. the two
    // levels were the same six minutes, and the owner found the lines very sparse and no different).
    const double r = TRAFFIC == 2 ? 0.6 : 1.0;
    if (h >= 6 && h < 19.5) { *cars = 6; return 300 * r; }
    if (h >= 19.5) { *cars = 4; return 360 * r; }         // (the evening: every six minutes at Medium; it had been eight, and the lines looked empty at 8 p.m.)
    if (h < 1) { *cars = 4; return 480 * r; }
    *cars = 2; return 1200 * r;
}
static double headway(double clock, int weekday, int* cars) { const double e = headway_medium(clock, weekday, cars); return TRAFFIC == 0 ? 2 * e : e; }
static bool skipStop(double clock, int weekday) { double h = clock / 3600; return weekday != 0 && h >= 6 && h < 19.5; }

V3 cta_headlamp() { return V3{0, EAVE + 0.10, -CAR_L / 2 - 0.06}; }      // (between the two lamps end_glow draws)
// (the bulkhead between the leading vestibule, where the motorman's corner is, and the saloon: car_meshes; the vestibule's two bulbs are the motorman's light, src/sim.cpp, "The cab light")
double cta_inside_builder(int type, MeshBuilder& in) { Mesh none; car_meshes(type, none, none, &in); return -(CAR_L / 2 - 1.46); }
bool cta_pole(int type, int end, V3& base, V3& rest, double& fromMid) {
    if (type == 0) return false;
    const double hs = CAR_L / 2 - 0.28;
    base = V3{0, EAVE + 0.80, end * 2.9}; rest = V3{0, EAVE + 0.86, end * (hs - 0.20)}; fromMid = 2.9;
    return true;
}
void cta_init(Cta& c, const RouteData& rd, const SceneData& sc) {
    c.pole = train_pole_mesh(CTA_POLE_LEN, rgb(0.16, 0.16, 0.16));
    for (int k = 0; k < 2; k++) car_meshes(k, c.car[k], c.inside[k]);
    c.glow[0] = end_glow(false); c.glow[1] = end_glow(true);
    c.on = false; c.nstops = 0;
    c.s0 = 0; c.s1 = ROUTE_HOWARD - 60;
    for (double s = ROUTE_SUBWAY_PORTAL; s < ROUTE_HOWARD; s += 5) if (route_track(rd, s, 0) < TRACK_ABSENT && route_track(rd, s, 1) < TRACK_ABSENT) { c.s0 = s + 40; break; }      // (the middle pair runs on south of the portal to Chicago Avenue: the subway's trains come up at the portal)
    // the route's stations north of the incline, and which trains call (the Ravenswood's own stations are on the outer tracks)
    static const char* const ALL[] = {"Fullerton", "Belmont Avenue", "Wilson Avenue", "Bryn Mawr", "Loyola", "Morse Avenue", "Howard Street"};
    static const char* const A[] = {"Sheridan Road", "Argyle", "Thorndale", "Jarvis"};
    static const char* const B[] = {"Addison", "Lawrence", "Berwyn", "Granville"};
    auto same = [](const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; };
    for (int i = 0; i < sc.nstations && c.nstops < 24; i++) {
        const SceneStation& st = sc.stations[i];
        if ((st.kind != STATION_L && st.kind != STATION_L_STOP) || st.s < c.s0 || st.s > ROUTE_HOWARD) continue;
        int kind = -1;
        for (const char* n : ALL) if (same(n, st.name)) kind = 0;
        for (const char* n : A) if (same(n, st.name)) kind = 1;
        for (const char* n : B) if (same(n, st.name)) kind = 2;
        if (kind < 0) continue;
        c.stops[c.nstops] = st.s; c.stopKind[c.nstops++] = kind;
    }
    if (c.nstops) c.s1 = c.stops[c.nstops - 1];
    c.pcol = -1; c.rolling = false; c.nrt = 0;
    c.limit = nullptr; for (int i = 0; i < CTA_MAX_PATHS; i++) c.plim[i] = nullptr;
    for (int i = 0; i < CTA_MAX_TRAINS; i++) c.trains[i].live = false;
}
static bool calls(const Cta& c, const CtaTrain& t, int stop) { return t.pattern == 0 || c.stopKind[stop] == 0 || c.stopKind[stop] == t.pattern; }
static double stop_of(const Cta& c, const CtaTrain&, int k) { return c.stops[k]; }
// where the front stands at a stop: the middle of the train at the middle of the platform
static double mark(const Cta& c, const CtaTrain& t, int stop) { return stop_of(c, t, stop) + t.dir * (t.cars * (CAR_L + CAR_GAP) / 2); }
static void spawn(Cta& c, int dir, double clock, int weekday) {
    for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        CtaTrain& t = c.trains[i];
        if (t.live) continue;
        int cars; headway(clock, weekday, &cars);
        t.live = true; t.go = t.goN = false; t.why = 0; t.line = 0; t.dir = dir; t.cars = cars; t.v = 0; t.dwell = DWELL;
        t.pattern = skipStop(clock, weekday) ? 1 + (c.count[dir > 0] & 1) : 0;
        c.count[dir > 0]++;
        if (dir > 0) { t.s = c.s0 + t.cars * (CAR_L + CAR_GAP); t.next = 0; t.v = CRUISE * 0.6; t.dwell = 0; }     // up from the subway, already moving
        else { t.next = c.nstops - 1; t.s = mark(c, t, t.next); t.next--; }                                          // standing at Howard Street
        return;
    }
}
// ---- trains on a course over the drawn tracks ----
static double tlen(const CtaTrain& t) { return t.cars * (CAR_L + CAR_GAP); }
static V3 path_at(const CtaPath& P, double d) {
    double f = d / P.step; if (f < 0) f = 0; if (f > P.n - 1.001) f = P.n - 1.001;
    int i = (int)f; double u = f - i; const CtaPathPt& a = P.pt[i]; const CtaPathPt& b = P.pt[i + 1];
    return V3{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u};
}
// where a train is: `back` metres behind its front
static V3 train_at(const Cta& c, const RouteData& rd, const CtaTrain& t, double back) {
    if (t.line) return path_at(CTA_PATHS[t.line - 1], t.s - back);
    double s = t.s - t.dir * back; int col = t.dir > 0 ? 0 : 1;       // northbound on track 3, next to ours; southbound on track 2
    // (After 0.2.63.) By the main line's own data, whatever line is driven: the North-South route is all on the main line. Another
    // line's own data begins at Howard Street's platforms and has the middle pair for its first 100 m only (the Evanston
    // line's, to s = 26,900): the last car of an eight-car train standing at Howard Street, 20 m beyond that, was drawn
    // across on the southbound track, through the North Shore's and the Evanston trains there.
    const RouteData& m = route_howard_dempster;
    Frame f = route_frame(m, s); double o = route_track(m, s, col); if (o >= TRACK_ABSENT) o = route_southbound(m, s);
    (void)c; (void)rd; return f.p + f.r * o;
}
V3 cta_train_point(const Cta& c, const RouteData& rd, int train) { return train_at(c, rd, c.trains[train], 0); }
void cta_player(Cta& c, int col, double front, int dir, double len, double v, V3 at) { c.pcol = col; c.ps = front; c.pdir = dir; c.plen = len; c.pv = v; c.pat = at; }
static double flat(V3 a, V3 b) { double dx = a.x - b.x, dz = a.z - b.z; return m_sqrt(dx * dx + dz * dz); }
// The intervals and lengths on the courses are ASSUMED (the one figure found for 1950 is "every three
// minutes" by day on the North-South and the Ravenswood): the Ravenswood and Lake Street a little
// less often than the North-South, the three Metropolitan routes together more often than either.
// each course's interval as a share of the line's (the North-South's own interval on its South Side courses), by its name
static double path_every(const CtaPath& P) {
    auto same = [](const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; };
    static const char* const NAME[] = {"Ravenswood", "Lake Street", "Metropolitan", "Evanston Express"};
    static const double EVERY[] = {1.35, 1.35, 0.60, 2.2};
    for (int i = 0; i < 4; i++) if (same(NAME[i], P.name)) return i == 0 && TRAFFIC == 2 ? CTA_REAL_RAVENSWOOD : EVERY[i];
    return 1.0;
}
// Rush hours, as the Evanston Express ran: mornings Monday to Saturday 6 to 9, afternoons Monday to Friday 3:30 to 6:30 (Saturdays to 5:50)
static bool rush_hours(double clock, int weekday) {
    double h = clock / 3600;
    if (weekday == 0) return false;
    return (h >= 6 && h < 9) || (h >= 15.5 && h < (weekday == 6 ? 17.83 : 18.5));
}
// The Ravenswood round the Inner Loop. "Rerouted via Inner Loop late evenings and Sundays" from Sunday 15 January 1950
// (the route's history compiled by A. Kristopans, irm-cta.org), over two crossovers worked from Tower 18 (in Wells Street
// at Washington Street, in Lake Street at LaSalle Street), "to save the cost of several agents on the Outer Loop"
// (chicago-l.org, Tower 18). ESTIMATED: "late evenings" as from 9:15 p.m., the hour the same history's "early evenings"
// of the skip-stop service end by the CTA's leaflet of January 1950; and on through the small hours to 5:30 a.m., when
// the day's service began (in 1950 no Ravenswood train came to the Loop between 1:00 and 5:30 a.m.; here they still do).
// Saturdays, and middays and early evenings, went over to the Inner Loop in 1951 and 1952: not in 1950.
bool cta_inner_loop_hours(double clock, int weekday) { double h = clock / 3600; return weekday == 0 || h >= 21.25 || h < 5.5; }
// Where each train is and where it is about to be: points 4 m apart along its length (BODY) and
// along the 220 m of rails in front of it (LOOK), worked out once a step. From them, for each
// pair, how far along train i's own course ahead (330 m of it) lie the first rails that train j
// stands on (SEEB) and the first that j is making for (SEEW); -1 for none.
const int NBODY = 32, NLOOK = 55;
static V3 BODY[CTA_MAX_TRAINS][NBODY], LOOK[CTA_MAX_TRAINS][NLOOK];
static int NB[CTA_MAX_TRAINS];
static bool OPP[CTA_MAX_TRAINS][CTA_MAX_TRAINS];      // train j stands on i's rails ahead facing it
static bool FULL[CTA_MAX_TRAINS];      // surveyed in full (a North-South train only when a train on a course is within 600 m of it)
static float BOX[CTA_MAX_TRAINS][4], SEEB[CTA_MAX_TRAINS][CTA_MAX_TRAINS], SEEW[CTA_MAX_TRAINS][CTA_MAX_TRAINS];
static bool ONXO[CTA_MAX_TRAINS];      // on one of its course's crossovers, or past the place where it would have waited for it: it has the road
static bool WANTXO[CTA_MAX_TRAINS];    // standing short of one of them these ten seconds: the next train making for the same rails lets it go first
static bool OVER[CTA_MAX_TRAINS];      // on its way over a crossing of the North Shore's tracks, past the place where it would have waited for that (Marks::xing): of our own trains it gives way to none that is only coming
static bool YIELDS[CTA_MAX_TRAINS];    // a train on a course that is stopping, or standing, for another train or the player's (as it last moved)
const double XO_HOLD = 12.0;           // a train waits for a crossover this far short of its points
// The player's train at the junction where the line it drives turns off the main line and crosses that one's other tracks on the level (Clark junction, the Ravenswood's way out): points along the part of it that
// is beyond the junction's beginning, and over the 80 m it is running onto (PB). The computer's trains stand clear of them as of one another's; a course on the player's own track goes by the marks (cta_col).
// PHELD: the stretch of the main line's southbound track those points are in the way of, for the North Shore's trains (cta_ahead).
static V3 PB[NBODY + 20]; static int NPB = 0; static double PHELD[2] = {1e30, -1e30};
static void survey_player(const Cta& c, const RouteData& rd) {
    NPB = 0; PHELD[0] = 1e30; PHELD[1] = -1e30;
    if (!line_parted() || c.pcol != 0 || c.rolling || c.plen <= 0) return;
    const double j = line_split(); if (c.ps < j || c.ps - c.plen > j + 400) return;
    auto add = [&](double s) { if (s < j || NPB >= NBODY + 20) return; PB[NPB++] = route_frame(rd, s).p; };
    for (double b = 0; b <= c.plen + 3.9; b += 4) add(c.ps - m_min(b, c.plen));
    if (c.pv > 0.5) for (int e = 1; e <= 20; e++) add(c.ps + 4.0 * e);
    const RouteData& m = line_through();
    for (int k = 0; k < NPB; k++) { double s, lat; route_locate(m, PB[k].x, PB[k].z, s, lat); if (m_abs(lat - route_southbound(m, s)) < 2.6) { PHELD[0] = m_min(PHELD[0], s); PHELD[1] = m_max(PHELD[1], s); } }
}
static void survey(const Cta& c, const RouteData& rd, int i) {
    const CtaTrain& t = c.trains[i]; double len = tlen(t);
    int nb = (int)(len / 4) + 2; if (nb > NBODY) nb = NBODY;
    FULL[i] = true;
    if (!t.line) {
        BODY[i][0] = train_at(c, rd, t, 0); NB[i] = 1; FULL[i] = false;
        for (int j = 0; j < CTA_MAX_TRAINS && !FULL[i]; j++) if (c.trains[j].live && c.trains[j].line && NB[j] && flat(BODY[i][0], BODY[j][0]) < 600) FULL[i] = true;
        if (NPB && flat(BODY[i][0], PB[0]) < 600) FULL[i] = true;
        if (!FULL[i]) return;
    }
    NB[i] = nb;
    float* b = BOX[i]; b[0] = b[2] = 1e30f; b[1] = b[3] = -1e30f;
    auto grow = [&](V3 p) { if (p.x < b[0]) b[0] = (float)p.x; if (p.x > b[1]) b[1] = (float)p.x; if (p.z < b[2]) b[2] = (float)p.z; if (p.z > b[3]) b[3] = (float)p.z; };
    for (int e = 0; e < nb; e++) { BODY[i][e] = train_at(c, rd, t, len * e / (nb - 1)); grow(BODY[i][e]); }
    for (int e = 0; e < NLOOK; e++) { LOOK[i][e] = train_at(c, rd, t, -4.0 * (e + 1)); grow(LOOK[i][e]); }
}
static void sight(const Cta& c, int i, int j) {
    SEEB[i][j] = SEEW[i][j] = -1; OPP[i][j] = false;
    const CtaTrain& t = c.trains[i]; const CtaTrain& o = c.trains[j];
    if (i == j || !t.live || !o.live || !t.line || !FULL[j]) return;
    if (t.line == o.line && m_abs(o.s - t.s) < 600) return;          // one behind the other on the same course: kept apart by the distance between them
    if (flat(BODY[i][0], BODY[j][0]) > 800) return;
    const CtaPath& P = CTA_PATHS[t.line - 1]; const float* b = BOX[j];
    int k0 = (int)(t.s / P.step);
    for (int k = k0; k < k0 + 110 && k < P.n && (SEEB[i][j] < 0 || SEEW[i][j] < 0); k++) {
        const CtaPathPt& a = P.pt[k];
        if (a.x < b[0] - 2.3f || a.x > b[1] + 2.3f || a.z < b[2] - 2.3f || a.z > b[3] + 2.3f) continue;
        if (SEEB[i][j] < 0) for (int e = 0; e < NB[j]; e++) { double dx = a.x - BODY[j][e].x, dz = a.z - BODY[j][e].z; if (dx * dx + dz * dz < 2.3 * 2.3) {
            SEEB[i][j] = (k - k0) * P.step;
            const CtaPathPt& n = P.pt[k + 1 < P.n ? k + 1 : k]; const CtaPathPt& m = P.pt[k + 1 < P.n ? k : k - 1];
            V3 h = BODY[j][0] - BODY[j][NB[j] - 1];
            OPP[i][j] = (n.x - m.x) * h.x + (n.z - m.z) * h.z < 0;
            break; } }
        if (SEEW[i][j] < 0) for (int e = 0; e < NLOOK; e++) { double dx = a.x - LOOK[j][e].x, dz = a.z - LOOK[j][e].z; if (dx * dx + dz * dz < 2.3 * 2.3) { SEEW[i][j] = (k - k0) * P.step; break; } }
    }
}
// ---- the North Shore's own trains (after 0.2.63) ----
// The North Shore's other trains run to their timetable on the line's own two tracks (src/nsl.cpp): northbound on ours,
// southbound on the track beside it and, round the Loop, on the line by Wells and Van Buren Streets. The courses lie on
// those tracks for miles (the Ravenswood and the Evanston Express on both, Tower 12 to Clark junction and to Howard
// Street), come onto them at junctions and cross them (Lake Street at Tower 18, the Metropolitan at Tower 8, the Ravenswood
// at Clark junction, the Evanston trains at Howard Street). Up to 0.2.63 neither family knew of the other.
//
// Which points of each course lie on those two tracks is measured on the ground, once for the line in use: within
// NS_TOL of the track's centre line and at its height. trk: 0 the northbound track, 1 the southbound, -1 neither; at:
// how far along the line (round the Loop the southbound line's own distances, which run on from the track's at each end).
// Each of their trains runs on its own line, whichever is driven (TtTrain::way), and the lines part at Howard Street: there is
// one set of marks for each (MARKS, by the line's number), and what a train of ours holds of the two tracks is known for each.
// The courses' own marks (CtaPathPt.col and .s, which the player's train is still kept clear by) do not serve: they are
// made for the Evanston line, on which the courses were found, so that on the main line the Evanston trains cross our
// track north of Howard Street unmarked (s = 26,971) and stand to turn back on the southbound track with a distance some
// 30 m out; and a crossing at a wide angle is marked only if one of the course's points, 3 m apart, happens to lie
// within 0.7 m of the track.
bool CTA_BLIND = false;
// trk also marks, 2 for the northbound track and 3 for the southbound, the points either side of such a stretch that are
// within NS_WIDE of the track: there a car's corner already stands in the way of a car on the track (two cars 2.65 m wide),
// though the course is not yet on it, or no longer. Tracks side by side are 2.75 m apart and more and are never marked so.
const double NS_TOL = 1.6, NS_WIDE = 2.6;
static int NMARK_GEN = -1;
// From the marks: the places of each course where it crosses one of the two tracks (comes onto it and leaves it again
// within 45 m), from the first point in the track's way to the last, along the course, and where a train waits for the
// crossing (xing: from, to, the waiting place); and on each of the two tracks the stretches of it at which any course
// comes onto it or crosses it, along the line (zone): a train standing in one shuts that junction. reach: how far north they go.
// The waiting place: 35 m short of the crossing, or further back, where the train stands on one track and across no
// switch or crossing of the line's tracks (the last 112 m of the course up to 12 m beyond its front all on one of them, or
// all on none). At Clark junction that is on our own track 12 m short of the switch, not among the North-South tracks,
// where a Ravenswood train held 35 m short of the southbound track and a North-South train each stood in the other's
// way and neither could move (5:36 p.m., and every northbound train behind them for an hour).
const int NXING_MAX = 8, NZONE_MAX = 48;
// Which track a point of a course lies on, for where a train may stand (TRACK, made with the marks): a point of the main line's by its own number, 0 to 4; one of another line's own track by the ground, as long as it still lies on one of
// the main line's or crosses it (a line turns off over a switch, and over the tracks beside it, which its own course does not say), and beyond by its number, 5 and on. -1: none.
static signed char* TRACK[CTA_MAX_PATHS]; static int NTRACK[CTA_MAX_PATHS];
static void tracks_of(int p) {
    const CtaPath& P = CTA_PATHS[p]; const RouteData& rd = line_route_of(LINE_MAIN);
    if (TRACK[p] && NTRACK[p] < P.n) { el_free(TRACK[p]); TRACK[p] = nullptr; } if (!TRACK[p]) { TRACK[p] = (signed char*)el_alloc((usize)P.n); NTRACK[p] = P.n; }
    for (int k = 0; k < P.n; k++) {
        const CtaPathPt& a = P.pt[k]; TRACK[p][k] = a.col; if (a.col < 5 || m_abs(a.s - line_shared(LINE_MAIN, track_line(a))) > 600) continue;
        double s, lat; route_locate(rd, a.x, a.z, s, lat); if (s < 1 || s > route_length(rd) - 1 || m_abs(route_frame(rd, s).p.y - a.y) > 2) continue;
        for (int t = 0; t <= ROUTE_TRACKS; t++) { const double l = t ? route_track(rd, s, t - 1) : 0; if (l < TRACK_ABSENT && m_abs(lat - l) < 0.7) { TRACK[p][k] = (signed char)t; break; } }
    }
}
struct Marks { signed char* trk[CTA_MAX_PATHS]; float* at[CTA_MAX_PATHS]; int n[CTA_MAX_PATHS]; float xing[CTA_MAX_PATHS][NXING_MAX][3]; int nxing[CTA_MAX_PATHS]; float zone[2][NZONE_MAX][2]; int nzone[2]; double reach; };
static Marks MARKS[LINE_COUNT];      // (trk null: no train of theirs runs on that line)
// first: the main line's own measure of each course's points, kept for the lines after it, which are one track with it as far as they go together (line_shared): five numbers a point, the last where along the line it lies
static void marks_of(int line, float** first) {
    Marks& M = MARKS[line]; const RouteData& rd = line_route_of(line); const double same = line ? line_shared(LINE_MAIN, line) - 300 : -1e9;
    static V3 alt[2400]; static float alts[2400]; int na = 0;
    double box[4] = {1e30, -1e30, 1e30, -1e30};
    for (double q = rd.altS0 + 0.5; q < rd.altS1 && na < 2400; q += 1.0) {
        Frame f; if (!route_alt_frame(rd, q, f)) continue;
        alt[na] = f.p; alts[na++] = (float)q;
        box[0] = m_min(box[0], f.p.x); box[1] = m_max(box[1], f.p.x); box[2] = m_min(box[2], f.p.z); box[3] = m_max(box[3], f.p.z);
    }
    const double L = route_length(rd);
    M.reach = 0; M.nzone[0] = M.nzone[1] = 0;
    for (int p = 0; p < CTA_NPATHS && p < CTA_MAX_PATHS; p++) {
        const CtaPath& P = CTA_PATHS[p]; M.nxing[p] = 0;
        if (M.trk[p] && M.n[p] < P.n) { el_free(M.trk[p]); el_free(M.at[p]); M.trk[p] = nullptr; }      // (a course is longer on the line it is the service of)
        if (!M.trk[p]) { M.trk[p] = (signed char*)el_alloc((usize)P.n); M.at[p] = (float*)el_alloc(sizeof(float) * (usize)P.n); M.n[p] = P.n; }
        signed char* T = M.trk[p]; float* S = M.at[p];
        // how far each point is from each of the two tracks (as far as NS_WIDE matters), and where along the line
        const int W = 5; float* D = (float*)el_alloc(sizeof(float) * W * (usize)P.n);
        for (int k = 0; k < P.n; k++) {
            const CtaPathPt& a = P.pt[k]; float* d = D + W * k; if (const float* m = first[p] ? first[p] + W * k : nullptr; m && m[4] < same) { for (int q = 0; q < W; q++) d[q] = m[q]; }
            else {
            d[0] = d[1] = 1e9f; d[2] = d[3] = 0;
            double at = 0, lat = 0; route_locate(rd, a.x, a.z, at, lat); d[4] = (float)at;
            // (no North Shore train runs south of Roosevelt Road; and not a track that passes over or under the line)
            if (at > ROUTE_SOUTH0 && at < L - 1 && m_abs(lat) < 40 && m_abs(a.y - route_frame(rd, at).p.y) < 2.0) {
                d[0] = (float)m_abs(lat); d[2] = (float)at;
                if (!(at > rd.altS0 && at < rd.altS1)) { const double o = route_southbound(rd, at); if (o != 0) { d[1] = (float)m_abs(lat - o); d[3] = (float)at; } }
            }
            if (d[1] > NS_WIDE && na && a.x > box[0] - NS_WIDE && a.x < box[1] + NS_WIDE && a.z > box[2] - NS_WIDE && a.z < box[3] + NS_WIDE) {
                double best = 1e30; int bq = 0;
                for (int q = 0; q < na; q += 8) { const double dx = a.x - alt[q].x, dz = a.z - alt[q].z, e = dx * dx + dz * dz; if (e < best) { best = e; bq = q; } }
                for (int q = bq > 8 ? bq - 8 : 0; q < na && q <= bq + 8; q++) { const double dx = a.x - alt[q].x, dz = a.z - alt[q].z, e = dx * dx + dz * dz; if (e < best) { best = e; bq = q; } }
                if (best < NS_WIDE * NS_WIDE && m_abs(a.y - alt[bq].y) < 2.0) { d[1] = (float)m_sqrt(best); d[3] = alts[bq]; }
            }
            }
            const int trk = d[0] < NS_TOL ? 0 : d[1] < NS_TOL ? 1 : -1;
            T[k] = (signed char)trk; S[k] = trk < 0 ? 0 : d[2 + trk];
            if (trk >= 0 && S[k] > M.reach) M.reach = S[k];
        }
        // each stretch on a track: the points in its way either side of it; a crossing; the junction it makes on the track
        for (int a = 0; a < P.n; a++) {
            const int K = T[a]; if (K != 0 && K != 1) continue;
            int b = a; while (b + 1 < P.n && T[b + 1] == K) b++;
            int fa = a, fb = b;
            while (fa > 0 && T[fa - 1] < 0 && D[W * (fa - 1) + K] < NS_WIDE) { fa--; T[fa] = (signed char)(K + 2); S[fa] = D[W * fa + 2 + K]; }
            while (fb + 1 < P.n && T[fb + 1] < 0 && D[W * (fb + 1) + K] < NS_WIDE) { fb++; T[fb] = (signed char)(K + 2); S[fb] = D[W * fb + 2 + K]; }
            const bool crossing = a > 0 && b < P.n - 1 && b - a <= 15;
            if (crossing && M.nxing[p] < NXING_MAX) {
                int e = (int)((fa * P.step - 35 + 12) / P.step), tries = 0;
                for (; e > 40 && tries < 300; e--, tries++) { const int c0 = TRACK[p][e]; bool same = true; for (int k = e - 37; k < e && same; k++) same = TRACK[p][k] == c0; if (same) break; }
                if (e <= 40 || tries >= 300) e = (int)((fa * P.step - 35 + 12) / P.step);
                float* x = M.xing[p][M.nxing[p]++]; x[0] = fa * P.step; x[1] = fb * P.step; x[2] = (float)(e * P.step - 12);
            }
            if (a > 0) {                                             // (a course that begins on the track comes onto it nowhere)
                float lo = 1e30f, hi = -1e30f;
                for (int k = fa; k <= (crossing ? fb : m_min(b, a + 5)); k++) { if (S[k] < lo) lo = S[k]; if (S[k] > hi) hi = S[k]; }
                int z = 0; for (; z < M.nzone[K]; z++) if (lo < M.zone[K][z][1] + 8 && hi > M.zone[K][z][0] - 8) break;
                if (z < M.nzone[K]) { M.zone[K][z][0] = m_min(M.zone[K][z][0], lo); M.zone[K][z][1] = m_max(M.zone[K][z][1], hi); }
                else if (M.nzone[K] < NZONE_MAX) { M.zone[K][z][0] = lo; M.zone[K][z][1] = hi; M.nzone[K]++; }
            }
            a = fb;
        }
        if (line == LINE_MAIN) first[p] = D; else el_free(D);
    }
}
static void nsl_marks() {
    if (NMARK_GEN == LINE_GEN) return;
    NMARK_GEN = LINE_GEN; float* first[CTA_MAX_PATHS] = {}; for (int p = 0; p < CTA_NPATHS && p < CTA_MAX_PATHS; p++) tracks_of(p);
    for (int w = LINE_MAIN; w < LINE_COUNT; w++) if (line_timetabled(w)) marks_of(w, first);
    for (float* d : first) if (d) el_free(d);
}
double cta_reach(const Cta&, int line) { nsl_marks(); return MARKS[line].trk[0] ? MARKS[line].reach + 300 : 0; }
int cta_mark(int line, int path, int k, double* s) {
    nsl_marks(); const Marks& M = MARKS[line];
    if (path < 0 || path >= CTA_NPATHS || path >= CTA_MAX_PATHS || !M.trk[path] || k < 0 || k >= CTA_PATHS[path].n) return -1;
    if (s) *s = M.at[path][k];
    return M.trk[path][k];
}
int cta_junctions(int line, int track, const float (**list)[2]) { nsl_marks(); *list = MARKS[line].zone[track & 1]; return MARKS[line].nzone[track & 1]; }
int cta_crossings(int line, int path, const float (**list)[3]) { nsl_marks(); *list = MARKS[line].xing[path]; return MARKS[line].nxing[path]; }
// What each train on a course holds of those two tracks, for the North Shore's trains to keep clear of (cta_ahead), worked
// out once a step: the stretch of each that its cars stand on or in the way of; the rails ahead that it is about to run
// back over against the traffic, having changed ends on the track (the Evanston shuttle at Howard Street: OPPS, the far
// end of them); and the place where it is about to come onto the track or cross it without stopping (CLAIM, set as it
// moves: step_path).
struct Held { float lo[2], hi[2], opps[2], claim[2][2]; bool opp[2], claimed[2], was[2]; };      // claim: the stretch of the track it will be on or across first (from, to along the line); was: claimed as it moved the time before
static Held HELD[LINE_COUNT][CTA_MAX_TRAINS];      // (for each line those trains run on: MARKS)
static bool HURRY[CTA_MAX_TRAINS]; static float HURRYV[CTA_MAX_TRAINS];      // making no calls, to keep ahead of a North Shore train coming up behind (at that speed), as it last moved
static void holds(const Cta& c, int w, int j) {
    Held& h = HELD[w][j]; const CtaTrain& t = c.trains[j];
    for (int K = 0; K < 2; K++) { h.lo[K] = 1e30f; h.hi[K] = -1e30f; h.opp[K] = false; }
    if (!t.live || !t.line || !MARKS[w].trk[t.line - 1] || NMARK_GEN != LINE_GEN) return;
    const CtaPath& P = CTA_PATHS[t.line - 1]; const signed char* T = MARKS[w].trk[t.line - 1]; const float* S = MARKS[w].at[t.line - 1];
    const double len = t.cars * (CAR_L + CAR_GAP);
    int ka = (int)((t.s - len) / P.step), kz = (int)(t.s / P.step) + 1, k0 = (int)(t.s / P.step);
    if (ka < 0) ka = 0; if (kz > P.n - 1) kz = P.n - 1; if (k0 > P.n - 1) k0 = P.n - 1;
    for (int k = ka; k <= kz; k++) { if (T[k] < 0) continue; const int K = T[k] & 1; if (S[k] < h.lo[K]) h.lo[K] = S[k]; if (S[k] > h.hi[K]) h.hi[K] = S[k]; }
    if (P.turn <= 0 || t.s < P.turn - 450) return;
    // (a course that turns back: from the train's front on, each run of 15 m and more along a track against its traffic)
    for (int K = 0; K < 2; K++) {
        if (h.hi[K] < h.lo[K]) continue;
        const double way = K ? -1.0 : 1.0; int run = 0;
        for (int k = k0; k < k0 + 300 && k + 1 < P.n; k++) {
            if (T[k] == K && T[k + 1] == K && (S[k + 1] - S[k]) * way < -1.0) {
                if (++run >= 5) { const float far = way > 0 ? m_min(S[k + 1], S[k - 4]) : m_max(S[k + 1], S[k - 4]); if (!h.opp[K] || (far - h.opps[K]) * way < 0) h.opps[K] = far; h.opp[K] = true; }
            } else { if (h.opp[K] && T[k] != K) break; run = 0; }
        }
    }
}
double cta_ahead(const Cta& c, int line, int dir, double s, double len, double v, double look) {
    if (!c.on || CTA_BLIND || NMARK_GEN != LINE_GEN) return 1e9;
    const int K = dir > 0 ? 0 : 1; double room = 1e9; bool rolling = false;      // rolling: what sets the room is a train on the move ahead
    if (K && PHELD[1] >= PHELD[0] && s - PHELD[0] > -2 && s - PHELD[1] < look) room = s - PHELD[1] - 35;      // (the player's train on its way across the southbound track: survey_player)
    for (int j = 0; j < CTA_MAX_TRAINS; j++) {
        const CtaTrain& t = c.trains[j];
        if (!t.live || !t.line) continue;
        const Held& h = HELD[line][j];
        if (h.hi[K] >= h.lo[K]) {
            // its cars on my track: the nearer end of them ahead of my front, unless the whole train is behind it
            const double near = dir > 0 ? h.lo[K] - s : s - h.hi[K], far = dir > 0 ? h.hi[K] - s : s - h.lo[K];
            if (far > -2 && near < look) {
                if (near - 30 < room) { room = near - 30; rolling = t.v > 2.0; }
                // and it is coming back toward me over these rails, or about to: not a yard nearer than the last of them
                if (h.opp[K]) { const double d = (h.opps[K] - s) * dir; if (d > 0 && d - 40 < room) { room = d - 40; rolling = false; } }
            }
        }
        if (h.claimed[K]) { const double a = (h.claim[K][0] - s) * dir, b = (h.claim[K][1] - s) * dir, d = m_min(a, b); if (m_max(a, b) > 0 && d < look && d - 35 < room) { room = d - 35; rolling = false; } }
    }
    // Not to a stand across a junction. If stopping there would leave any of the train in a place where a course comes
    // onto its track or crosses it, it stops 35 m short of that place instead, as at a home signal, and comes on when it
    // can run clear: if it can still stop there at its ordinary braking, and unless it is only following a train that is
    // on the move. (A train stopped just short of the Metropolitan's way in at Tower 8 stands across its way out, 25 m
    // behind: nothing leaves the Inner Loop, the Inner Loop fills, and the train on the way in never clears.)
    if (len > 0 && room < 1e8 && !rolling)
        for (int pass = 0; pass < 4; pass++) {
            const double stop = m_max(room, 0.0); bool moved = false;
            for (int z = 0; z < MARKS[line].nzone[K]; z++) {
                const double a = (MARKS[line].zone[K][z][0] - s) * dir, b = (MARKS[line].zone[K][z][1] - s) * dir, near = m_min(a, b), far = m_max(a, b);
                if (near <= 0 || near - 6 > stop || far + 6 < stop - len || near - 35 >= room || near - 35 < v * v / 2.2 - 1) continue;
                room = m_max(near - 35, 0.0); moved = true;
            }
            if (!moved) break;
        }
    return room;
}
// A train on a course, on the move, that could not stop short of a North Shore train standing with its front at s on
// track K (0 northbound, 1 southbound): within the distance it stops in from the speed it is making, and 25 m, its course
// lies on that track somewhere from 40 m ahead of that front to 45 m behind the rear. (After 0.2.78: a train coming onto
// the track from a course of its own was not counted until it was on the track or had claimed the junction. On the main
// line a Shore Line train comes into being standing at Howard Street at its time; at 7:00 one morning an Evanston Express
// 143 m off at 17 m/s, not yet on the southbound track, ran in under its rear cars and stopped 14 m inside it.)
static bool runs_into(const Cta& c, int line, int j, int K, int dir, double s, double len) {
    const CtaTrain& t = c.trains[j];
    if (!t.live || !t.line || t.v < 0.5 || !MARKS[line].trk[t.line - 1]) return false;
    const CtaPath& P = CTA_PATHS[t.line - 1]; const signed char* T = MARKS[line].trk[t.line - 1]; const float* S = MARKS[line].at[t.line - 1];
    int k0 = (int)(t.s / P.step), k1 = (int)((t.s + t.v * t.v / (2 * BRAKE) + 25) / P.step) + 1;
    if (k0 < 0) k0 = 0; if (k1 > P.n - 1) k1 = P.n - 1;
    for (int k = k0; k <= k1; k++) { if (T[k] < 0 || (T[k] & 1) != K) continue; const double a = (S[k] - s) * dir; if (a > -(len + 45) && a < 40) return true; }
    return false;
}
// Is the track clear for a North Shore train to come out on, its front at s? No car of the CTA's on it from 40 m ahead of
// that to behind where its rear would be by 45 m and the distance the CTA train stops in from the speed it is making; no
// CTA train about to come onto the track there; and none on its way onto it that could not stop (runs_into).
bool cta_free(const Cta& c, int line, int dir, double s, double len) {
    if (!c.on || CTA_BLIND || NMARK_GEN != LINE_GEN) return true;
    const int K = dir > 0 ? 0 : 1;
    for (int j = 0; j < CTA_MAX_TRAINS; j++) {
        const CtaTrain& t = c.trains[j];
        if (!t.live || !t.line) continue;
        const Held& h = HELD[line][j];
        if (h.hi[K] >= h.lo[K]) {
            const double near = dir > 0 ? h.lo[K] - s : s - h.hi[K], far = dir > 0 ? h.hi[K] - s : s - h.lo[K];
            if (far > -(len + 45 + t.v * t.v / (2 * BRAKE)) && near < 40) return false;
        }
        if (h.claimed[K]) { const double a = (h.claim[K][0] - s) * dir, b = (h.claim[K][1] - s) * dir; if (m_max(a, b) > -(len + 20) && m_min(a, b) < 60) return false; }
        if (runs_into(c, line, j, K, dir, s, len)) return false;
    }
    return true;
}
void cta_route_trains(Cta& c, const CtaRoute* list, int n, bool clear) {
    c.nrt = 0;
    if (CTA_BLIND || !c.on) return;
    nsl_marks();
    for (int i = 0; i < n && c.nrt < CTA_MAX_ROUTE; i++) c.rt[c.nrt++] = list[i];
    if (!clear) return;
    // As the run begins: the CTA's line was filled without the North Shore's trains, which stand now where their
    // timetable has them. No CTA train is left on a North Shore train's own track where it stands, within 60 m ahead of
    // it, or so close behind it that it could not stop (45 m and the distance it stops in from its speed).
    for (int j = 0; j < CTA_MAX_TRAINS; j++) {
        CtaTrain& t = c.trains[j];
        if (!t.live || !t.line) continue;
        for (int w = 0; w < LINE_COUNT; w++) { HELD[w][j].claimed[0] = HELD[w][j].claimed[1] = false; holds(c, w, j); }
        for (int i = 0; i < c.nrt && t.live; i++) {
            const CtaRoute& r = c.rt[i]; const int K = r.dir > 0 ? 0 : 1; const Held& h = HELD[r.way][j];
            if (h.hi[K] < h.lo[K]) continue;
            const double near = r.dir > 0 ? h.lo[K] - r.s : r.s - h.hi[K], far = r.dir > 0 ? h.hi[K] - r.s : r.s - h.lo[K];
            if (far > -(r.len + 45 + t.v * t.v / (2 * BRAKE)) && near < 60) t.live = false;
        }
        for (int i = 0; i < c.nrt && t.live; i++) if (runs_into(c, c.rt[i].way, j, c.rt[i].dir > 0 ? 0 : 1, c.rt[i].dir, c.rt[i].s, c.rt[i].len)) t.live = false;      // (nor one on its way onto the track there that could not stop)
    }
}
// ---- speed restrictions (after 0.2.64) ----
// Each course's own table of restrictions, made once for the line in use. At each of its points the lowest of: the line's
// own restriction for 'L' cars, where the point lies on one of a line's own tracks (ZONES and the curve rule of
// src/sim.cpp, which the player's train is shown, and the rows for every train there); the curve rule on the course's own
// line (its direction 30 m back and 30 m on: limit_curve, the same rule); and the rows of RESTRICTIONS that bind this
// course at that place (src/limits.cpp: the other lines' general figures, the junctions, crossovers, drawbridges and
// pockets). PLIM: that figure, m/s. PENV: the most the front of a train may be making at the point if it is to be down
// to every lower figure ahead when it gets there, braking at four fifths of its service rate.
// (Until 0.2.64 a train took the speed the course's generator gave its front, 1.1 m/s2 sideways on the curve under it
// with nothing for a crossover's points, and the line's own restriction where its front was on one of the line's tracks:
// on the Inner track in Wells and Van Buren Streets and on every other line's own track there was no restriction at
// all, and none held for the cars behind the front.)
static float* PLIM[CTA_MAX_PATHS]; static float* PENV[CTA_MAX_PATHS]; static int PLIM_GEN = -1;
static void course_limits(int p) {
    if (PLIM_GEN != LINE_GEN) {
        for (int i = 0; i < CTA_MAX_PATHS; i++) { if (PLIM[i]) el_free(PLIM[i]); if (PENV[i]) el_free(PENV[i]); PLIM[i] = PENV[i] = nullptr; }
        PLIM_GEN = LINE_GEN;
    }
    if (PLIM[p]) return;
    const CtaPath& P = CTA_PATHS[p]; const int n = P.n, W = (int)(30.0 / P.step + 0.5);
    float* L = PLIM[p] = (float*)el_alloc(sizeof(float) * (usize)n); float* E = PENV[p] = (float*)el_alloc(sizeof(float) * (usize)n);
    auto along = [&](int k) { k = k < 1 ? 1 : k > n - 2 ? n - 2 : k; const double dx = P.pt[k + 1].x - P.pt[k - 1].x, dz = P.pt[k + 1].z - P.pt[k - 1].z, l = m_max(m_sqrt(dx * dx + dz * dz), 1e-6); return V3{dx / l, 0, dz / l}; };
    for (int k = 0; k < n; k++) {
        const CtaPathPt& a = P.pt[k]; const CtaPathPt& b = P.pt[k + 1 < n ? k + 1 : k]; const CtaPathPt& z = P.pt[k > 0 ? k - 1 : k];
        const bool own = a.col >= 0; auto there = [&](const CtaPathPt& q) { return q.col == a.col ? q.s : a.s; };
        double l = LIM_NONE;
        if (own) l = limit_line(line_route_of(track_line(a)), a.s, a.col == 4 ? -1 : there(b) >= there(z) ? 1 : -1, LIM_CTA);
        l = m_min(l, limit_place(P.name, a.x, a.z, own));
        if (n > 4) { const V3 t0 = along(k - W), t1 = along(k + W); l = m_min(l, limit_curve(t1.x - t0.x, t1.z - t0.z)); }
        L[k] = (float)l;
    }
    const double b2 = 2 * 0.85 * 0.8 * P.step;                         // (BRAKE, below)
    for (int pass = 0; pass < (P.loop > 0 ? 2 : 1); pass++) {
        // (a circuit's last yards are its first again: what the front may make at its end is what it may make there)
        const int kw = (int)(((n - 1) * P.step - P.loop) / P.step);
        E[n - 1] = pass && kw >= 0 && kw < n - 1 ? (float)m_min((double)L[n - 1], (double)E[kw]) : L[n - 1];
        for (int k = n - 2; k >= 0; k--) E[k] = (float)m_min((double)L[k], m_sqrt((double)E[k + 1] * E[k + 1] + b2));
    }
}
// (for the tools) the restriction at a place along a course, and the lowest under the whole of a train as it stands
double cta_course_limit(const RouteData&, int path, double at) {
    if (path < 0 || path >= CTA_NPATHS || path >= CTA_MAX_PATHS) return LIM_NONE;
    course_limits(path);
    const CtaPath& P = CTA_PATHS[path]; int k = (int)(at / P.step + 0.5);
    return PLIM[path][k < 0 ? 0 : k > P.n - 1 ? P.n - 1 : k];
}
double cta_train_limit(const Cta& c, const RouteData& rd, int train) {
    const CtaTrain& t = c.trains[train]; const double len = t.cars * (CAR_L + CAR_GAP);
    if (!t.line) return limit_line_over(line_parted() ? line_through() : rd, t.s - t.dir * len, t.s, t.dir, LIM_CTA);
    course_limits(t.line - 1);
    const CtaPath& P = CTA_PATHS[t.line - 1]; const float* L = PLIM[t.line - 1]; double best = LIM_NONE;
    int ka = (int)((t.s - len) / P.step) + 1, kz = (int)(t.s / P.step);
    if (ka < 0) ka = 0; if (kz > P.n - 1) kz = P.n - 1;
    for (int k = ka; k <= kz; k++) best = m_min(best, (double)L[k]);
    return best;
}
static void spawn_path(Cta& c, int p, double clock, int weekday, double& again) {
    const CtaPath& P = CTA_PATHS[p];
    int cars; double every = headway(clock, weekday, &cars) * path_every(P);
    // No course sends a train out more often than every five minutes (0.2.29). In the rush the Metropolitan's came every
    // 108 s and the Ravenswood's and Lake Street's every four minutes, all onto the same Loop tracks: they stood nose to
    // tail, took the whole pool of trains, and left none for the North-South line. ASSUMED interval, chosen so they move.
    if (every < 200) every = 200;
    if (const int own = line_course_cars(P.name, rush_hours(clock, weekday))) cars = own;      // (the service of a line that has a record of it, seen from any line)
    cars = cars > P.cars ? P.cars : cars < 2 ? 2 : cars;
    double len = cars * (CAR_L + CAR_GAP);
    again = 20;                                                        // (if it cannot start now)
    if (P.when == 3) { again = 3600; return; }                         // no train starts on it: they are turned onto it at its fork
    if (P.when && (P.when == 1) != rush_hours(clock, weekday)) { again = 60; return; }      // a service of certain hours only
    if (P.loop > 0 && !c.rolling && c.pcol >= 0 && flat(c.pat, path_at(P, 0)) < 550) return;      // a circuit's trains come on where no one is looking
    for (int j = 0; j < CTA_MAX_TRAINS; j++) {                         // nor onto rails that are taken, or about to be
        const CtaTrain& o = c.trains[j];
        if (!o.live) continue;
        if (o.line == p + 1 && o.s - tlen(o) < len + 60) return;
        // a shuttle turns back at the far end of its course: the next sets out once the last has turned
        if (o.line == p + 1 && P.turn > 0 && o.s < P.turn + tlen(o) + 30) return;
        if (P.when && o.line && o.line != p + 1) {                    // a service of other hours still has a train near this course (the last
            const CtaPath& Q = CTA_PATHS[o.line - 1];                 // Evanston Express of the rush, the shuttle when the rush begins): the two
            if (Q.when && Q.when != 3 && Q.when != P.when) {          // are never out together, the shuttle turning back at Howard on the express's track
                const V3 at = path_at(Q, o.s);
                for (int k = 0; k < P.n; k += 100) if (flat(at, path_at(P, k * P.step)) < 5000) { again = 30; return; }
            }
        }
        if (o.line == p + 1 && P.loop > 0 && o.s > P.loop - 60) return;      // (a circuit's last yards are its first again)
        for (int k = 0; k * P.step < len + 120 && k < P.n; k++) {
            const CtaPathPt& a = P.pt[k];
            for (int e = 0; e < NB[j]; e++) { double dx = a.x - BODY[j][e].x, dz = a.z - BODY[j][e].z; if (dx * dx + dz * dz < 2.3 * 2.3) return; }
            if (FULL[j]) for (int e = 0; e < NLOOK / 3; e++) { double dx = a.x - LOOK[j][e].x, dz = a.z - LOOK[j][e].z; if (dx * dx + dz * dz < 2.3 * 2.3) return; }
        }
    }
    // nor where one of the North Shore's trains stands on those first rails, or will be on them before it could stop
    if (!c.rolling && NMARK_GEN == LINE_GEN)
        for (int q = 0; q < c.nrt; q++) {
            const CtaRoute& r = c.rt[q]; const signed char* T = MARKS[r.way].trk[p]; if (!T) continue;
            for (int k = 0; k * P.step < len + 120 && k < P.n; k++) {
                if (T[k] < 0 || (T[k] & 1) != (r.dir > 0 ? 0 : 1)) continue;
                const double d = (MARKS[r.way].at[p][k] - r.s) * r.dir; if (d > -(r.len + 60) && d < r.v * r.v / 1.8 + 90) return;
            }
        }
    for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        CtaTrain& t = c.trains[i];
        if (t.live) continue;
        t.live = true; t.go = t.goN = false; t.why = 0; t.line = p + 1; t.dir = 1; t.cars = cars; t.pattern = 0; t.next = 0; t.dwell = 0; t.held = 0;
        t.s = len + 2; t.v = m_min(CRUISE * 0.6, (double)P.pt[(int)(t.s / P.step)].v);      // already moving, at the far end of the track
        if (!LIMITS_OLD) {                                                 // (and no faster than the restrictions there let its whole length make)
            course_limits(p);
            int kf = (int)(t.s / P.step) + 1; if (kf > P.n - 1) kf = P.n - 1;
            for (int k = 0; k <= kf; k++) t.v = m_min(t.v, (double)PLIM[p][k]);
            t.v = m_min(t.v, (double)PENV[p][kf]);
        }
        again = every;
        return;
    }
}
// The fork of a course with an alternative (the Ravenswood's two ways round the Loop, which are one course up to the
// facing points at Washington Street): the towerman sets the road while the train is coming up to it, from 260 m short of
// the points to where it could still stop short of them. By the hour and the day, as it was (cta_inner_loop_hours): no
// source has a train turned onto the Inner track to let a North Shore train by, and none is here.
static void set_road(Cta& c, int i) {
    CtaTrain& t = c.trains[i]; const CtaPath& P = CTA_PATHS[t.line - 1];
    if (P.fork <= 0 || P.alt < 0 || P.alt >= CTA_NPATHS) return;
    if (t.s < P.fork - 260 || t.s > P.fork - XO_HOLD - 6 - t.v * t.v / (2 * BRAKE)) return;
    if (cta_inner_loop_hours(c.clock, c.weekday) != (P.when == 3)) t.line = P.alt + 1;      // (when 3: the course by the Inner Loop)
}
// One train's move along its course. It stops at the stations, keeps behind whatever is on its
// rails ahead (another course's train, or the player's), waits rather than turn onto or across
// the player's track just ahead of the player, and, running ahead of the player on the player's
// own track, keeps out of the way: no stops, and a little faster than the player, till it turns off.
static void step_path(Cta& c, int i, double dt) {
    CtaTrain& t = c.trains[i]; const CtaPath& P = CTA_PATHS[t.line - 1];
    double len = tlen(t), total = (P.n - 1) * P.step;
    int k0 = (int)(t.s / P.step); if (k0 > P.n - 1) k0 = P.n - 1;
    while (t.next < P.nstops && P.stops[t.next] + len / 2 < t.s - 1) t.next++;
    bool more = t.next < P.nstops; double stopAt = more ? P.stops[t.next] + len / 2 : 0;
    // a shuttle runs to the end of its pocket track and comes back: there the motorman changes ends
    bool turning = P.turn > 0 && t.s <= P.turn + 0.5 && (!more || P.turn < stopAt);
    if (turning) { more = true; stopAt = P.turn; }
    double left = 1e9; bool hurry = false, hurryP = false, blocked = false;
    V3 head = path_at(P, t.s);
    // Where to stand for a conflict `dist` metres ahead on my course: short of the switch that takes me off the track I am
    // on, if there is one before it and I can still stop there (12 m before its points), so that my train does not stand
    // on the crossover with its tail across the track it is leaving; otherwise, as before, 35 m short of the other's rails.
    const double stopIn = t.v * t.v / (2 * BRAKE);     // the least I can stop in
    auto holdAt = [&](double dist) {
        int kc = k0 + (int)(dist / P.step); if (kc > P.n - 1) kc = P.n - 1;
        const signed char* on = NMARK_GEN == LINE_GEN ? TRACK[t.line - 1] : nullptr; const int c0 = on ? on[k0] : -1;
        if (c0 >= 0)
            for (int k = k0 + 1; k <= kc; k++)
                if (on[k] != c0) { double h = (k - k0) * P.step - 12.0; return h < stopIn - 3.0 ? dist - 35 : m_min(h, dist - 35); }
        return dist - 35;
    };
    for (int j = 0; j < CTA_MAX_TRAINS; j++) {
        const CtaTrain& o = c.trains[j];
        if (j == i || !o.live) continue;
        if (o.line == t.line) {
            double gap = (o.s - tlen(o)) - t.s;
            if (P.loop > 0) { while (gap < -P.loop / 2) gap += P.loop; while (gap > P.loop / 2) gap -= P.loop; }
            if (gap > 0 && gap < 500) left = m_min(left, gap - 25);
            if (m_abs(o.s - t.s) < 600) continue;
        }
        double b = SEEB[i][j], w = SEEW[i][j];
        if (b >= 0) {                                                 // it stands on my rails ahead
            if (o.line && SEEB[j][i] >= 0 && i < j) continue;         // (and I on its: one of us must go)
            // One coming toward me on these rails: not a yard nearer than the first rail it is still to
            // pass over, or I should stand in its way. One going my way: up behind it.
            if (OPP[i][j] && w >= 0 && w < b) b = w;
            left = m_min(left, b - 35); blocked = true;
            continue;
        }
        if (w < 0 || t.held > 90 || ONXO[i] || WANTXO[i] || (OVER[i] && !OVER[j])) continue;   // (waiting a minute and a half on a train that never comes: go; and on a crossover, or kept waiting for one, or on a crossing, I have the road)
        // It is making for rails on my course. A North-South train does not wait; one that will
        // find me on its rails does; otherwise the nearer goes first.
        if (!o.line) {
            // A North-South train that will find my train on its own track ahead (it brakes for me: see cta_step) is
            // behind me there: I do not wait for it. (I used to: with my head just onto the middle track from the
            // crossover and a North-South train standing at Belmont behind it, I stopped to give it the road and it
            // could not come on for my train in its way: both stood a minute and a half, and everything behind them.
            // That was the pile-up on the switch at 10.99 mi.)
            bool findsMe = false;
            for (int e = 0; e < 38 && !findsMe; e++) for (int q = 0; q < NB[i] && !findsMe; q++) if (flat(LOOK[j][e], BODY[i][q]) < 2.5) findsMe = true;
            if (findsMe) continue;
            // Nor when I can no longer stop short of its rails: I am on my way across, and it stops clear of my road (cta_step:
            // a North-South train stops for the rails such a train is running onto, as well as for those it stands on).
            // I used to brake all the same and come to a stand in its way with my front just on its track; it stopped 25 m
            // from my front, which at Clark junction, where the Ravenswood crosses the southbound track on a slant 60 m
            // long, is on the rails I had still to pass over: each then stood for the other, and every North-South train
            // behind them. (Seen on a Sunday with the Ravenswood round the Inner Loop: it is there 18 m sooner.)
            if (t.v > 1.0 && w - 35 < stopIn) continue;
        }
        if (o.line) {
            if (SEEB[j][i] >= 0) continue;
            double w2 = SEEW[j][i];
            if (!ONXO[j] && !WANTXO[j] && !(OVER[j] && !OVER[i]) && w2 >= 0 && (w < w2 - 1 || (m_abs(w - w2) <= 1 && i < j))) continue;      // (one on a crossover of its course, or kept waiting for it, goes first, however near I am)
        }
        left = m_min(left, holdAt(w)); blocked = true;
    }
    bool waitP = false, meets = false;
    if (c.pcol >= 0 && !c.rolling) {
        double pr = c.pdir > 0 ? c.ps - c.plen : c.ps, pf = pr + c.plen;                         // what the player's train occupies
        bool onNow = cta_col(P.pt[k0]) == c.pcol;
        // Am I ahead of the player's train on its own track (my head, or any of my train back to its tail)? Then I am not
        // a train that will come onto its track and should wait for it to pass: I am the train in front of it. (Crossing
        // from its track to another, the points of my course on the switch count now as on its track and now as off it;
        // each return to it looked like "coming onto its track", and I stopped there on the switch to let pass a train
        // that was held behind my own tail. That was the standing pile-up at 10.99 mi.)
        bool inFront = false;
        { int kb = (int)((t.s - len) / P.step); if (kb < 0) kb = 0;
          for (int k = kb; k <= k0 && !inFront; k++) inFront = cta_col(P.pt[k]) == c.pcol && (P.pt[k].s - c.ps) * c.pdir > 0; }
        for (int k = k0 + 1; k < k0 + 240 && k < P.n; k++) {
            const CtaPathPt& a = P.pt[k];
            if (cta_col(a) != c.pcol) continue;
            double ahead = (k - k0) * P.step;
            if (a.s > pr - 8 && a.s < pf + 8) { left = m_min(left, ahead - 30); break; }           // it is on my rails ahead
            if (cta_col(P.pt[k - 1]) != c.pcol && ahead < 230) {                                         // I come onto its track here, or cross it
                double toIt = (a.s - c.ps) * c.pdir;                                               // how far its front has to come
                // (As a towerman would for an express: once the player's train is on the move and within a
                // mile, a local waits at the junction and follows it, rather than lead it from station to station.)
                // Not if I am the train in front of it (above). Nor do I wait for ever on a train that is standing:
                // after half a minute the towerman lets me across.
                // (0.2.33) It waits only for a train that will be there within three quarters of a minute at the speed it
                // is making (it had waited for any moving train within a mile: for one coming at the Loop's 15 mph that was
                // four minutes and more, and the trains behind stood in a line from the Wells Street bridge to Chicago
                // Avenue), and never more than 40 s in all.
                if (!inFront && toIt > -(c.plen + 15) && toIt < (c.pv > 1.0 ? m_min(1600.0, 60.0 + c.pv * 45.0) : 350.0)) {
                    meets = true;
                    // (A course with crossovers of its own, the Ravenswood by the Inner Loop coming back to the Outer track at
                    // LaSalle Street: it never goes in front of a moving train on the mere count of seconds, nor of a standing
                    // one that is within 45 m of the switch; once on the crossover it has the road and does not stop there.)
                    if (P.xo[1] > P.xo[0] ? (ONXO[i] || (c.pv < 0.3 && t.held > 30 && toIt > 45)) : ((c.pv < 0.3 && t.held > 30) || t.held > 40)) t.go = true;
                    if (!t.go) { left = m_min(left, holdAt(ahead)); waitP = true; }
                    break;
                }
            }
        }
        if (onNow) {                                                  // ahead of it on its own track, and it is coming up behind
            int kb = (int)((t.s - len) / P.step); if (kb < 0) kb = 0;
            double tail = cta_col(P.pt[kb]) == c.pcol ? P.pt[kb].s : P.pt[k0].s - c.pdir * len;
            double gap = (tail - c.ps) * c.pdir;
            if (gap > 0 && gap < 450 && c.pv > 1.0) hurry = hurryP = true;
        }
    }
    if (!meets) t.go = false;
    if (NPB && flat(head, PB[0]) < 700)                              // its train across my rails, at the junction where its line turns off the main line
        for (int k = k0 + 1; k < k0 + 110 && k < P.n; k++) {
            const CtaPathPt& a = P.pt[k]; if (cta_col(a) == c.pcol) continue;
            bool on = false; for (int q = 0; q < NPB && !on; q++) { const double dx = a.x - PB[q].x, dz = a.z - PB[q].z; on = dx * dx + dz * dz < 2.3 * 2.3; }
            if (on) { left = m_min(left, (k - k0) * P.step - 35); waitP = true; break; }
        }
    // The North Shore's own trains (after 0.2.63), on the footing of the player's. I stop 30 m behind one on my rails ahead. Where
    // my course comes onto the track of one, or crosses it, within 230 m ahead, and its front will be there within three
    // quarters of a minute at the speed it is making (standing: is within 350 m), it has the road and I wait, short of the
    // switch that takes me off my own track or 35 m short of its rails, till its last car is 15 m by. I take the road before
    // it only: when I was on my way onto that track before it came so near (first come, first over); when I can no longer
    // stop clear of its track (it stops for me: cta_ahead); after half a minute's wait on trains that are standing; after
    // 40 s if each can still stop short at its ordinary braking; or on a crossover of my own course, where I have the road
    // already. Ahead of one on its own track and within 450 m of it, I make no calls and keep ahead of it till I turn off.
    // Wherever I am going to come onto one of their two tracks without stopping first, I say so (HELD.claim): a North
    // Shore train stops short of that place.
    bool waitN = false, meetsN = false, hurryN = false; double followN = 1e9, hurryV = 0, enter[LINE_COUNT][2], foulAt[LINE_COUNT][2];
    for (int w = 0; w < LINE_COUNT; w++) for (int K = 0; K < 2; K++) { enter[w][K] = -1; foulAt[w][K] = 0; }
    const int path = t.line - 1; const bool marked = NMARK_GEN == LINE_GEN && !CTA_BLIND;
    if (marked && !c.rolling) {
        for (int w = 0; w < LINE_COUNT; w++) {
        const Marks& M = MARKS[w]; const signed char* NT = M.trk[path]; const float* NS = M.at[path];
        for (int k = k0 + 1; NT && (k - k0) * P.step < 230 && k < P.n; k++) {       // (as far as I look for a train to wait for, below: no further)
            const int K = NT[k]; if ((K != 0 && K != 1) || NT[k - 1] == K || enter[w][K] >= 0) continue;
            int q = k; while (q - 1 > k0 && NT[q - 1] == K + 2) q--;      // (where my front corner is first in that track's way)
            enter[w][K] = (k - k0) * P.step; foulAt[w][K] = (q - k0) * P.step;
            // (the stretch of that track I shall be in the way of first: the whole of a crossing, which a train on the track may
            // come to from either end; at a junction, from where my corner is first in the way to 9 m onto the track)
            int e = k + 3; for (int z = 0; z < M.nxing[path]; z++) { const float* x = M.xing[path][z]; if (k * P.step >= x[0] - 1 && k * P.step <= x[1] + 1) e = (int)(x[1] / P.step + 0.5); }
            float lo = 1e30f, hi = -1e30f;
            for (int j = q; j <= e && j < P.n; j++) { if (NT[j] < 0 || (NT[j] & 1) != K) continue; if (NS[j] < lo) lo = NS[j]; if (NS[j] > hi) hi = NS[j]; }
            HELD[w][i].claim[K][0] = lo; HELD[w][i].claim[K][1] = hi;
        }
        }
        bool near = false, standing = true, canStop = true, past = false, mine = false; double holdN = 1e9, least = 1e9;
        for (int q = 0; q < c.nrt && !near; q++) near = flat(head, c.rt[q].at) < 2000;
        if (near) {
            const int kb = (int)m_max((t.s - len) / P.step, 0.0);
            bool has[LINE_COUNT][2] = {};
            for (int w = 0; w < LINE_COUNT; w++) if (const signed char* NT = MARKS[w].trk[path]) for (int k = kb; k < k0 + 240 && k < P.n; k++) if (NT[k] == 0 || NT[k] == 1) has[w][(int)NT[k]] = true;
            for (int q = 0; q < c.nrt; q++) {
                const CtaRoute& r = c.rt[q]; const int K = r.dir > 0 ? 0 : 1;
                if (!has[r.way][K] || flat(head, r.at) > 2000) continue;
                const Marks& M = MARKS[r.way]; const signed char* NT = M.trk[path]; const float* NS = M.at[path];      // (the two tracks of the line it runs on)
                const double pr = r.dir > 0 ? r.s - r.len : r.s, pf = pr + r.len;
                bool inFront = false;
                for (int k = kb; k <= k0 && !inFront; k++) inFront = NT[k] == K && (NS[k] - r.s) * r.dir > 0;
                for (int k = k0 + 1; k < k0 + 240 && k < P.n; k++) {
                    if (NT[k] != K) continue;
                    const double ahead = (k - k0) * P.step;
                    if (NS[k] > pr - 8 && NS[k] < pf + 8) { followN = m_min(followN, ahead - 30); break; }      // it is on my rails ahead
                    if (NT[k - 1] != K && ahead < 230) {                                                         // I come onto its track here, or cross it
                        const double toIt = (NS[k] - r.s) * r.dir;
                        // (Not while it has a station to call at first, 20 m or more short of the place, or is standing at
                        // one: a train on the Outer track calls at Quincy and Wells before Tower 8, and the Metropolitan's
                        // trains cross meanwhile. When it starts from there it finds my train crossing, or I find it coming.)
                        if (!inFront && toIt > -(r.len + 15) && toIt < (r.v > 1.0 ? m_min(1600.0, 60.0 + r.v * 45.0) : 350.0) && !(r.stop + 20 < toIt)) {
                            // Not if another CTA train stands on its track between it and that place: it is not coming
                            // until that train has gone, and that train and I settle the road between us as any two of
                            // ours do. (Without this: a Metropolitan train on its way out at Tower 8 waited for a North
                            // Shore train standing at Quincy and Wells behind a Ravenswood train, which stood short of
                            // the crossing for the Metropolitan train, the nearer of the two: each of the three waited
                            // on the next for half a minute, 8:21 a.m.)
                            bool shut = false;
                            for (int j = 0; j < CTA_MAX_TRAINS && !shut; j++) {
                                const CtaTrain& o = c.trains[j]; const Held& h = HELD[r.way][j];
                                if (j == i || !o.live || !o.line || o.v > 0.5 || h.hi[K] < h.lo[K]) continue;
                                const double a = (h.lo[K] - r.s) * r.dir, b = (h.hi[K] - r.s) * r.dir;
                                shut = m_min(a, b) > 0 && m_min(a, b) < toIt - 2;
                            }
                            if (shut) continue;
                            int q = k; while (q - 1 > k0 && NT[q - 1] == K + 2) q--;
                            // (where I wait: at a crossing, at its waiting place, and once past that I am in the junction and go through)
                            double hold = holdAt(ahead);
                            for (int z = 0; z < M.nxing[path]; z++) { const float* x = M.xing[path][z]; if (k * P.step >= x[0] - 1 && k * P.step <= x[1] + 1) { hold = x[2] - t.s; if (hold < -0.5) past = true; } }
                            meetsN = true; holdN = m_min(holdN, hold); least = m_min(least, (q - k0) * (double)P.step);
                            if (HELD[r.way][i].was[K]) mine = true;
                            if (r.v >= 0.3) standing = false;
                            if (toIt - 40 < r.v * r.v / 1.8) canStop = false;
                            break;
                        }
                    }
                }
                if (NT[k0] == K) {                                    // ahead of it on its own track, and it is coming up behind
                    const double tail = NT[kb] == K ? NS[kb] : NS[k0] - r.dir * len, gap = (tail - r.s) * r.dir;
                    if (gap > 0 && gap < 450 && r.v > 1.0) { hurry = hurryN = true; hurryV = m_max(hurryV, r.v); }
                }
            }
        }
        // ... or the train close behind me is doing so, and I am in its way on one of those two tracks: I keep ahead of it
        // as it keeps ahead of the North Shore's. (Without this a North Shore train came up behind a Ravenswood train and
        // an Evanston Express held behind a Ravenswood local, three in a line between Armitage and Belmont: the last
        // made no calls, but could not pass the two in front, which made theirs; No. 523 lost three minutes, 8:25 a.m.)
        auto on = [&](int k) { for (const Marks& M : MARKS) if (const signed char* NT = M.trk[path]; NT && (NT[k] == 0 || NT[k] == 1)) return true; return false; };
        if (c.nrt && on(k0))
            for (int j = 0; j < CTA_MAX_TRAINS; j++) {
                const CtaTrain& o = c.trains[j];
                if (j == i || !o.live || !o.line || !HURRY[j]) continue;
                const double back = o.line == t.line ? t.s - len - o.s : SEEB[j][i] >= 0 && !OPP[j][i] ? (double)SEEB[j][i] : -1;
                if (back > 0 && back < 250) { hurry = hurryN = true; hurryV = m_max(hurryV, (double)HURRYV[j]); }
            }
        if (meetsN) {
            // The road is mine already if I was on my way onto that track, with no one to wait for, before this train came
            // into the reckoning (first come, first over: it has seen me coming all the while and brakes in good time). If
            // I then came to a stand short of the junction for something else, it is mine no longer.
            if (t.goN && !mine && !past && t.v < 0.3) t.goN = false;
            if (!t.goN && (ONXO[i] || mine || (t.v > 1.0 && stopIn / 1.3 > least - 3) || (standing && t.held > 30) || (canStop && (t.held > 40 || past)))) t.goN = true;
            if (!t.goN) { left = m_min(left, past ? 0.0 : holdN); waitN = true; }      // (past my waiting place and it cannot stop for me: where I stand)
        }
        left = m_min(left, followN);
    }
    if (!meetsN) t.goN = false;
    // Where my course crosses one of the North Shore's two tracks (Tower 18, Tower 8, Clark junction, Howard Street): I start
    // over the crossing only if nothing found above would stop me before my last car is clear of it; otherwise I wait at
    // its waiting place (Marks::xing), in no one's way. Once past that place I go on over. (As at a crossover of my own course,
    // below.)
    if (marked) for (const Marks& M : MARKS)
        for (int z = 0; M.trk[path] && z < M.nxing[path]; z++) {
            const float* x = M.xing[path][z]; const double hold = x[2] - t.s;
            if (hold > -0.5 && x[0] - t.s < 400 && left < x[1] - t.s + len + 6) { left = m_min(left, t.v < 0.3 && hold < 50 ? 0.0 : hold); blocked = true; }
        }
    // A crossover of my course ahead: I start over it only if nothing found above would stop me before my last car is off
    // it and standing on the next track; otherwise I wait short of its points, on the track I am on, and foul nothing.
    for (int z = 0; z < 2; z++) {
        const double z0 = P.xo[2 * z], z1 = P.xo[2 * z + 1], toPts = z0 - t.s;
        // (Standing within a train's length short of that place, as at the platform of Randolph and Wells: I wait where I am.)
        if (z1 > z0 && toPts > XO_HOLD - 0.5 && toPts < 400 && left < z1 - t.s + len + 6) { left = m_min(left, t.v < 0.3 && toPts - XO_HOLD < 50 ? 0.0 : toPts - XO_HOLD); blocked = true; }
    }
    if (more && !hurry) left = m_min(left, stopAt - t.s);
    double cap = P.pt[k0].v;
    if (LIMITS_OLD) {
        // (As up to 0.2.64, for the tools' before and after.) The posted limits of our line (15 mph round the Loop, 45
        // beyond: src/sim.cpp) held wherever a course runs on one of its tracks, and they braked for a lower one ahead.
        if (c.limit) {
            float*& L = c.plim[t.line - 1];
            if (!L) {
                L = (float*)el_alloc(sizeof(float) * (usize)P.n);
                for (int k = 0; k < P.n; k++) {
                    const CtaPathPt& a = P.pt[k]; const CtaPathPt& b = P.pt[k + 1 < P.n ? k + 1 : k]; const CtaPathPt& z = P.pt[k > 0 ? k - 1 : k];
                    L[k] = cta_col(a) < 0 ? 1e9f : (float)c.limit(a.s, cta_col(a) == 4 ? -1 : (cta_col(b) == cta_col(a) ? b.s : a.s) >= (cta_col(z) == cta_col(a) ? z.s : a.s) ? 1 : -1);
                }
            }
            for (int k = k0; k < k0 + 70 && k < P.n; k++) { double l = L[k]; if (l < 1e8) cap = m_min(cap, m_sqrt(l * l + 2 * BRAKE * 0.8 * (k - k0) * P.step)); }
        }
        if (hurry) cap = m_min(m_max(cap, m_max(hurryV, hurryP ? c.pv : 0.0) + 2.5), 26.0);
    } else {
        // The restrictions (after 0.2.64): the course's own table (course_limits). No more than the lowest figure anywhere
        // under the train, from its last car to where its front will be when this step is done: a restriction binds the
        // whole train, and it is held until the rear is clear. And no more than lets the front be down to each lower
        // figure ahead when it reaches it. Keeping ahead of a faster train behind (hurry) lets it make more than its own
        // 38 mph, as before, but never more than the restriction.
        course_limits(t.line - 1);
        const float* L = PLIM[t.line - 1]; const float* E = PENV[t.line - 1];
        const double f = m_clamp((t.s + t.v * dt) / P.step, 0.0, P.n - 1.001); const int fi = (int)f;
        double lim = E[fi] + (E[fi + 1] - E[fi]) * (f - fi);
        int ka = (int)((t.s - len) / P.step); if (ka < 0) ka = 0;
        for (int k = ka; k <= fi + 1; k++) lim = m_min(lim, (double)L[k]);
        cap = m_min(hurry ? m_min(m_max(CRUISE, m_max(hurryV, hurryP ? c.pv : 0.0) + 2.5), 26.0) : CRUISE, lim);
    }
    double vmax = m_min(cap, m_sqrt(m_max(2 * BRAKE * (left - 0.3), 0.0)));
    if (t.v < vmax) t.v = m_min(vmax, t.v + ACCEL * (hurry ? 1.6 : 1.0) * dt); else t.v = m_max(vmax, t.v - BRAKE * 1.3 * dt);
    t.s += t.v * dt;
    YIELDS[i] = blocked || waitP || waitN;
    if ((blocked || waitP || waitN) && t.v < 0.05) t.held += dt; else if (t.held > 110 || !(blocked || waitP || waitN)) t.held = 0;
    t.why = (blocked ? CTA_FOR_CTA : 0) | (waitP ? CTA_FOR_PLAYER : 0) | (waitN || (followN < 1e8 && followN <= left + 1e-6) ? CTA_FOR_NSL : 0);
    HURRY[i] = hurryN; HURRYV[i] = (float)hurryV;
    // (the rails of the North Shore's that I shall be on before I stop: where nothing above holds me short of them)
    for (int w = 0; w < LINE_COUNT; w++) for (int K = 0; K < 2; K++) HELD[w][i].claimed[K] = enter[w][K] >= 0 && left > foulAt[w][K] - 3;
    if (more && !hurry && stopAt - t.s < 0.5) {
        t.v = 0; t.dwell = DWELL;
        if (turning) { t.s = P.turn + len + 0.6; t.dwell = 45; }      // (what was its rear is its front: the same cars on the same rails, the course now leading back out)
        else t.next++;
    }
    if (P.loop > 0) {
        if (t.s > P.loop + len + 12) {                                // round again, unless it can go unseen
            if (c.rolling || c.pcol < 0 || flat(c.pat, head) > 550) t.live = false;
            else { t.s -= P.loop; t.next = 0; }
        }
    } else if (t.s >= total - 1) t.live = false;                     // off the far end of the drawn track
}
void cta_step(Cta& c, const RouteData& rd, double clock, int weekday, double dt) {
    if (!c.on || c.nstops < 2) return;
    survey_player(c, rd);
    for (int i = 0; i < CTA_MAX_TRAINS; i++) { NB[i] = 0; FULL[i] = false; if (c.trains[i].live && c.trains[i].line) survey(c, rd, i); }
    for (int i = 0; i < CTA_MAX_TRAINS; i++) if (c.trains[i].live && !c.trains[i].line) survey(c, rd, i);
    // Is it time yet? (After 0.2.63.) A time set for after midnight while the clock is still before it is not yet due: it was
    // taken as due at once, so that in the last interval before midnight (six minutes, in the evening) the North-South
    // line started a train at every step, one on top of another at the subway's mouth and at Howard Street, until all 72
    // trains were out: 59 North-South trains standing at midnight where there are 7 at 11:50 p.m.
    auto notYet = [&](double due) { double w = due - clock; if (w < -43200) w += 86400; return w > 0 && w < 43200; };
    for (int d = 0; d < 2; d++) {
        if (notYet(c.due[d])) continue;                                  // (the clock passing midnight counts as due)
        int cars; spawn(c, d ? 1 : -1, clock, weekday);
        c.due[d] = clock + headway(clock, weekday, &cars);
        if (c.due[d] >= 86400) c.due[d] -= 86400;
    }
    for (int p = 0; p < CTA_NPATHS && p < CTA_MAX_PATHS; p++) {
        int d = 2 + p;
        if (notYet(c.due[d])) continue;
        double again; spawn_path(c, p, clock, weekday, again);
        c.due[d] = clock + again;
        if (c.due[d] >= 86400) c.due[d] -= 86400;
    }
    for (int i = 0; i < CTA_MAX_TRAINS; i++) if (c.trains[i].live && !NB[i]) survey(c, rd, i);      // the ones that have just started
    c.clock = clock; c.weekday = weekday;
    for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        const CtaTrain& t = c.trains[i]; ONXO[i] = OVER[i] = false;
        if (!t.live || !t.line) { WANTXO[i] = false; continue; }
        const CtaPath& P = CTA_PATHS[t.line - 1];
        // (It had been the nearer that went first here too. A Ravenswood train on its way over at Clark junction was the nearer, then the slower, and stopped among the middle tracks for an Evanston train that had come
        // up faster; a North-South train then stood short of it on the rails it had still to cross, and those two and all behind them stood for good.)
        if (NMARK_GEN == LINE_GEN && !CTA_BLIND) for (const Marks& M : MARKS) for (int z = 0; M.trk[t.line - 1] && z < M.nxing[t.line - 1]; z++) { const float* x = M.xing[t.line - 1][z]; if (t.s > x[2] + 0.5 && t.s - tlen(t) < x[1] + 4) OVER[i] = true; }
        for (int z = 0; z < 2; z++) if (P.xo[2 * z + 1] > P.xo[2 * z] && t.s > P.xo[2 * z] - XO_HOLD + 0.5 && t.s - tlen(t) < P.xo[2 * z + 1] + 4) ONXO[i] = true;
        // (As a towerman would clear the track it stands on: a train held ten seconds for its crossover, at a stand and done
        // with its station work, is not passed by the next train on the track it is making for. Without this the Ravenswood
        // stood a minute and more at Randolph and Wells on a Sunday, on the Outer track, while Inner Loop trains went by.)
        // (Once given, the road is its own until it is over: it was taken back the moment the train moved off, and the
        // Metropolitan train beside it at Randolph and Wells, bound for the other hand of the scissors, started too.)
        bool want = false;
        for (int z = 0; z < 2; z++) if (P.xo[2 * z + 1] > P.xo[2 * z] && t.dwell <= 0 && P.xo[2 * z] - t.s > XO_HOLD - 0.5 && P.xo[2 * z] - t.s < XO_HOLD + 60 && (WANTXO[i] || (t.v < 0.3 && t.held > 10))) want = true;
        WANTXO[i] = want;
    }
    for (int i = 0; i < CTA_MAX_TRAINS; i++) for (int j = 0; j < CTA_MAX_TRAINS; j++) sight(c, i, j);
    if (!CTA_BLIND) nsl_marks();
    for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        CtaTrain& t = c.trains[i];
        for (auto& W : HELD) for (int K = 0; K < 2; K++) { W[i].was[K] = W[i].claimed[K]; W[i].claimed[K] = false; }      // (a train standing at a station is going nowhere)
        HURRY[i] = false;
        if (!t.live) continue;
        if (t.dwell > 0) { t.dwell -= dt; t.why = 0; continue; }
        if (t.line) { set_road(c, i); step_path(c, i, dt); continue; }
        while (t.next >= 0 && t.next < c.nstops && !calls(c, t, t.next)) t.next += t.dir;
        bool more = t.next >= 0 && t.next < c.nstops;
        double left = more ? (mark(c, t, t.next) - t.s) * t.dir : 1e9;
        for (int j = 0; j < CTA_MAX_TRAINS; j++) {                    // a train of another route crossing these rails just ahead (the Ravenswood at Clark junction)
            const CtaTrain& o = c.trains[j];
            if (!o.live || !o.line) continue;
            if (!FULL[i] || !NB[j] || flat(BODY[i][0], BODY[j][0]) > 260 + tlen(o)) continue;
            for (int e = 0; e < 38; e++) {                            // 150 m of its own track ahead
                V3 a = LOOK[i][e]; bool on = false;
                for (int q = 0; q < NB[j] && !on; q++) if (flat(a, BODY[j][q]) < 2.5) on = true;
                // ... or is running onto, 80 m ahead of it, if it is under way and giving way to no one (see step_path)
                if (!on && o.v > 0.5 && !YIELDS[j]) for (int q = 0; q < 20 && !on; q++) if (flat(a, LOOK[j][q]) < 2.5) on = true;
                if (on) { left = m_min(left, 4.0 * (e + 1) - 25); break; }
            }
        }
        if (NPB && FULL[i]) for (int e = 0; e < 38; e++) { bool on = false; for (int q = 0; q < NPB && !on; q++) on = flat(LOOK[i][e], PB[q]) < 2.5; if (on) { left = m_min(left, 4.0 * (e + 1) - 25); break; } }      // (the player's, crossing them)
        double vmax = m_min(CRUISE, m_sqrt(m_max(2 * BRAKE * (left - 0.3), 0.0)));
        if (LIMITS_OLD) { if (c.limit) for (double d = 0; d <= 160; d += 40) { double l = c.limit(t.s + t.dir * d, t.dir); vmax = m_min(vmax, m_sqrt(l * l + 2 * BRAKE * 0.8 * d)); } }      // (as up to 0.2.64: the line's posted limits where its front is, and at four places ahead)
        else vmax = m_min(vmax, limit_line_cap(line_parted() ? line_through() : rd, t.s, t.cars * (CAR_L + CAR_GAP), t.dir, t.v, LIM_CTA, BRAKE * 0.8, dt));      // the line's restrictions for 'L' cars: under the whole train, and braking for each lower one ahead
        if (t.v < vmax) t.v = m_min(vmax, t.v + ACCEL * dt); else t.v = m_max(vmax, t.v - BRAKE * 1.3 * dt);
        t.s += t.dir * t.v * dt;
        if (more && left < 0.5) { t.v = 0; t.dwell = DWELL; t.next += t.dir; if (t.dir > 0 && t.next >= c.nstops) t.live = false; }     // at Howard the run is over
        if (t.dir < 0 && t.s < c.s0) t.live = false;                                                                                     // down into the subway
    }
    if (!CTA_BLIND) for (int w = 0; w < LINE_COUNT; w++) for (int i = 0; i < CTA_MAX_TRAINS; i++) holds(c, w, i);
}
void cta_reset(Cta& c, const RouteData& rd, double clock, int weekday, bool on) { cta_fill_begin(c, clock, weekday, on); cta_fill(c, rd, weekday, CTA_FILL); }
void cta_fill_begin(Cta& c, double clock, int weekday, bool on) {
    for (int i = 0; i < CTA_MAX_TRAINS; i++) c.trains[i].live = false;
    c.on = on; c.count[0] = c.count[1] = 0; c.nrt = 0; c.fillLeft = 0;
    if (!on) return;
    // Seventy-five minutes of service fills every line, the longest course from end to end: the
    // trains stand spread out as they would with the service running all day.
    double t = clock - CTA_FILL;
    if (t < 0) t += 86400;
    // (0.2.33) The two directions start half an interval apart. Started together (70 s apart), every northbound train of
    // the North-South line was passing a southbound one at the moment the game began, on the hour: six pairs with 2 km
    // of empty track between them.
    { int cars0; c.due[0] = t; c.due[1] = t + 70 + headway(clock, weekday, &cars0) / 2; }
    for (int p = 0; p < CTA_MAX_PATHS; p++) c.due[2 + p] = t + 20 + 37 * p;
    c.fillLeft = CTA_FILL; c.fillClock = t;
}
bool cta_fill(Cta& c, const RouteData& rd, int weekday, int seconds) {
    if (c.fillLeft <= 0) return true;
    c.rolling = true;
    for (; seconds > 0 && c.fillLeft > 0; seconds--, c.fillLeft--) { cta_step(c, rd, c.fillClock, weekday, 1.0); c.fillClock += 1.0; if (c.fillClock >= 86400) c.fillClock -= 86400; }
    c.rolling = false;
    if (c.fillLeft > 0) return false;
    // none where the player's train stands, or just ahead of it or behind it on its own track
    if (c.pcol >= 0) for (int i = 0; i < CTA_MAX_TRAINS; i++) {
        CtaTrain& tr = c.trains[i];
        if (!tr.live || !tr.line) continue;
        const CtaPath& P = CTA_PATHS[tr.line - 1]; double len = tlen(tr);
        for (double b = 0; b <= len; b += len / 4) {
            int k = (int)((tr.s - b) / P.step); if (k < 0) k = 0; if (k > P.n - 1) k = P.n - 1;
            double ahead = (P.pt[k].s - c.ps) * c.pdir;
            if (cta_col(P.pt[k]) == c.pcol && ahead > -(c.plen + 250) && ahead < 700) tr.live = false;
        }
    }
    return true;
}
// Which of the cars there are models of car `car` of a train is (train: the computer's by its number, -1 the player's): the 4000s, pairs of either kind, mixed. The one place that says so: the wooden cars the
// Ravenswood really ran in 1950 (data/ravenswood_1950.json, services.cars), once there is a model of them, come in here, for the trains of a course that is line_own_course and for the player's on that line.
int cta_car_type(int train, int car) { return train < 0 ? (car * 3 + 1) & 1 : (train * 7 + car / 2) % 3 == 0 ? 0 : 1; }
int cta_car_count(const Cta& c, int train) { return c.on && c.trains[train].live ? c.trains[train].cars : 0; }
Placement cta_car_placement(const Cta& c, const RouteData& rd, int train, int car, int* type) {
    const CtaTrain& t = c.trains[train];
    double mid = car * (CAR_L + CAR_GAP) + CAR_L / 2;                             // behind the front
    V3 a = train_at(c, rd, t, mid - TRUCK_C / 2), b = train_at(c, rd, t, mid + TRUCK_C / 2);      // leading and trailing truck
    V3 fwd = normalize(a - b);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = cta_car_type(train, car);
    return p;
}
// Where a car's middle lies along a line and which way it runs there, for its trolley pole: -1 where it is not on one of a
// line's two running tracks (the two the wire hangs over, where there is wire)
int cta_car_route(const Cta& c, int train, int car, double& s, int& dir) {
    const CtaTrain& t = c.trains[train];
    double mid = car * (CAR_L + CAR_GAP) + CAR_L / 2;
    if (!t.line) { s = t.s - t.dir * mid; dir = t.dir; return LINE_MAIN; }
    const CtaPath& P = CTA_PATHS[t.line - 1];
    double f = (t.s - mid) / P.step; if (f < 0) f = 0; if (f > P.n - 2.001) f = P.n - 2.001;
    int i = (int)f; const CtaPathPt& a = P.pt[i]; const CtaPathPt& b = P.pt[i + 1];
    if (a.col < 0 || (a.col > 1 && a.col < 5) || b.col != a.col) return -1;
    s = a.s + (b.s - a.s) * (f - i); dir = b.s >= a.s ? 1 : -1;
    return track_line(a);
}
// Where train `train` is if it is on the driven line's own two tracks beyond where that line leaves the main one (the gates of its crossings and the vehicles in its streets go by it): its front along the line, the way it runs, its speed and length
// (line: another line than the one in use, by its own two tracks' numbers in the courses, cta_col; -1: the line in use)
static bool on_tracks(const Cta& c, int train, int line, double& front, int& dir, double& v, double& len) {
    const CtaTrain& t = c.trains[train]; if (!c.on || !t.live || !t.line) return false;
    const CtaPath& P = CTA_PATHS[t.line - 1]; len = tlen(t); v = t.v; const int own = line == LINE_EVANSTON ? 5 : line == LINE_RAVENSWOOD ? 7 : 0;
    for (int e = 0; e < 2; e++) {      // by its front, or by its rear where the front has left the line
        const double at = e ? t.s - len : t.s; int k = (int)(at / P.step); k = k < 0 ? 0 : k > P.n - 2 ? P.n - 2 : k;
        const CtaPathPt& a = P.pt[k]; const CtaPathPt& b = P.pt[k + 1]; const int col = line < 0 ? cta_col(a) : a.col - own;
        if (col < 0 || col > 1 || (line < 0 ? cta_col(b) : b.col - own) != col || (line < 0 && line_on_main(a.s))) continue;
        dir = b.s >= a.s ? 1 : -1; front = a.s + (b.s - a.s) * (at / P.step - k) + (e ? dir * len : 0.0); return true;
    }
    return false;
}
bool cta_on_line(const Cta& c, int train, double& front, int& dir, double& v, double& len) { return on_tracks(c, train, -1, front, dir, v, len); }
bool cta_on_other(const Cta& c, int train, int line, double& front, int& dir, double& v, double& len) { return on_tracks(c, train, line, front, dir, v, len); }
