// A North Shore Line depot (a landmark tier of shape "depot"): the 1922 station at Kenosha, as the
// Wisconsin Historical Society's survey (AHI 9656) describes it: "The one-story red brick building has
// a low-pitched hipped roof, originally covered with green Spanish tiles", with wide-overhanging eaves,
// "exposed rafter tails, and triangular knee braces"; "Four large, unfluted columns of cast concrete
// support the broad front veranda." "Resembling a Craftsman bungalow", it was one of several standard
// plans the railway's architect (probably Arthur U. Gerber) drew for its depots.
// ASSUMED: its size and plan, the doors and windows, a bay for the agent on the track side, the
// chimney, the name boards, the paving out to the platform; which end the veranda faced (the record's).
#include "skyline.h"
#include "lettering.h"

namespace {
// The building's frame: c its centre on its ground (relative to the mesh's anchor), a along it towards
// the veranda end, n across it towards the track; u, v, y are metres along a, along n and up.
V3 C, A, N;
const V3 UP = {0, 1, 0};
V3 P(double u, double y, double v) { return C + A * u + UP * y + N * v; }
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(b - a, d - a);
    if (dot(n, want) < 0) mb.quad(d, c, b, a, col); else mb.quad(a, b, c, d, col);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = normalize(cross(b - a, c - a));
    if (dot(n, want) < 0) { n = n * -1.0; V3 t = b; b = c; c = t; }
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the building's frame (no bottom)
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col side, Col top) {
    face(mb, P(u0, y0, v0), P(u0, y0, v1), P(u0, y1, v1), P(u0, y1, v0), side, A * -1.0);
    face(mb, P(u1, y0, v0), P(u1, y0, v1), P(u1, y1, v1), P(u1, y1, v0), side, A);
    face(mb, P(u0, y0, v0), P(u1, y0, v0), P(u1, y1, v0), P(u0, y1, v0), scale(side, 0.92), N * -1.0);
    face(mb, P(u0, y0, v1), P(u1, y0, v1), P(u1, y1, v1), P(u0, y1, v1), scale(side, 0.92), N);
    face(mb, P(u0, y1, v0), P(u1, y1, v0), P(u1, y1, v1), P(u0, y1, v1), top, UP);
}
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side cross(r, u) points to
void text(MeshBuilder& mb, V3 o, V3 r, V3 u, const char* s, double height, double th, double gap, Col c) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    double pen = -W / 2; const V3 n = cross(r, u);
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

const Col BRICK = rgb(0.55, 0.26, 0.19), TRIM = rgb(0.84, 0.79, 0.66), CONC = rgb(0.69, 0.67, 0.61), WOOD = rgb(0.40, 0.31, 0.22),
          RAFTER = rgb(0.30, 0.23, 0.17), DOOR = rgb(0.24, 0.20, 0.15), BOARD = rgb(0.12, 0.25, 0.17), LETTER = rgb(0.94, 0.91, 0.80);
const Col GLASS = rgb(0.15, 0.19, 0.23, 0.10);            // a waiting room's windows: lit from dusk (gfx.h)

// A window or door on a wall: w wide from y0 to y1, centred at `at` on the wall's face, `h` along the wall,
// `o` out of it. Lights: panes side by side; a door has a panel below its glass.
void opening(MeshBuilder& mb, V3 at, V3 h, V3 o, double w, double y0, double y1, int lights, bool door, Col FR = TRIM) {      // FR: the frames' colour
    auto Q = [&](double x, double y, double out) { return at + h * x + UP * y + o * out; };
    const double f = 0.10;
    face(mb, Q(-w / 2 - f, y0 - (door ? 0 : f), 0.03), Q(w / 2 + f, y0 - (door ? 0 : f), 0.03), Q(w / 2 + f, y1 + f, 0.03), Q(-w / 2 - f, y1 + f, 0.03), FR, o);
    if (!door) face(mb, Q(-w / 2 - f * 1.6, y0 - f - 0.08, 0.07), Q(w / 2 + f * 1.6, y0 - f - 0.08, 0.07), Q(w / 2 + f * 1.6, y0 - f, 0.07), Q(-w / 2 - f * 1.6, y0 - f, 0.07), FR, o);   // the sill
    double g0 = door ? y0 + (y1 - y0) * 0.45 : y0;
    if (door) face(mb, Q(-w / 2, y0, 0.05), Q(w / 2, y0, 0.05), Q(w / 2, g0, 0.05), Q(-w / 2, g0, 0.05), DOOR, o);
    double pw = (w - 0.08 * (lights - 1)) / lights;
    for (int k = 0; k < lights; k++) {
        double x0 = -w / 2 + k * (pw + 0.08);
        face(mb, Q(x0, g0, 0.05), Q(x0 + pw, g0, 0.05), Q(x0 + pw, y1, 0.05), Q(x0, y1, 0.05), GLASS, o);
        if (!door) {                                      // the meeting rail, and the upper sash's muntins (three lights over one)
            double ym = y0 + (y1 - y0) * 0.58;
            face(mb, Q(x0, ym - 0.04, 0.07), Q(x0 + pw, ym - 0.04, 0.07), Q(x0 + pw, ym + 0.04, 0.07), Q(x0, ym + 0.04, 0.07), FR, o);
            for (int m = 1; m < 3; m++) { double xm = x0 + pw * m / 3; face(mb, Q(xm - 0.025, ym, 0.07), Q(xm + 0.025, ym, 0.07), Q(xm + 0.025, y1, 0.07), Q(xm - 0.025, y1, 0.07), FR, o); }
        }
    }
}
}

void depot_model(MeshBuilder& mb, const SkyTier& t, const SkyDepot& d, V3 c, bool close, V3 toTrack, double foot) {
    // the frame: along the longer side; towards the veranda; across towards the track
    bool alongZ = t.ns >= t.ew;
    double L = alongZ ? t.ns : t.ew, W = alongZ ? t.ew : t.ns, V = d.veranda;
    A = alongZ ? V3{0, 0, 1} : V3{1, 0, 0};
    if (A.x * d.fx + A.z * d.fz < 0) A = A * -1.0;
    N = V3{-A.z, 0, A.x};
    double reach = length(V3{toTrack.x, 0, toTrack.z});
    if (reach > 1e-6 && dot(N, toTrack) < 0) N = N * -1.0;
    C = c;
    const double EAVE = 4.1, K = 0.40, O = 1.5, BASE = 0.55;     // wall top, roof pitch (rise over run), overhang, floor level
    double uR = -L / 2, uF = L / 2 - V, uV = L / 2;                 // rear wall, front wall, the veranda's front
    double hw = W / 2;
    Col tile = rgb(d.roof[0] / 255.0, d.roof[1] / 255.0, d.roof[2] / 255.0), brick = rgb(t.wall[0] / 255.0, t.wall[1] / 255.0, t.wall[2] / 255.0);
    if (t.wall[0] == 0 && t.wall[1] == 0 && t.wall[2] == 0) brick = BRICK;

    // the plinth and the veranda floor, down into whatever ground the building stands on
    double fy = -m_max(foot, 0.3);
    box(mb, uR - 0.08, uV + 0.1, -hw - 0.08, hw + 0.08, fy, BASE, CONC, CONC);
    // the walls
    face(mb, P(uR, BASE, -hw), P(uR, BASE, hw), P(uR, EAVE, hw), P(uR, EAVE, -hw), brick, A * -1.0);
    face(mb, P(uF, BASE, -hw), P(uF, BASE, hw), P(uF, EAVE, hw), P(uF, EAVE, -hw), brick, A);
    face(mb, P(uR, BASE, -hw), P(uF, BASE, -hw), P(uF, EAVE, -hw), P(uR, EAVE, -hw), scale(brick, 0.93), N * -1.0);
    face(mb, P(uR, BASE, hw), P(uF, BASE, hw), P(uF, EAVE, hw), P(uR, EAVE, hw), scale(brick, 0.93), N);

    // the roof: hipped over the whole, the veranda too, its eaves O beyond the walls
    double r0 = uR - O, r1 = uV + O, s = hw + O, ye = EAVE - O * K, yr = ye + s * K, q0 = r0 + s, q1 = r1 - s;
    Col tile2 = scale(tile, 0.90), tile3 = scale(tile, 0.80);
    face(mb, P(r0, ye, s), P(r1, ye, s), P(q1, yr, 0), P(q0, yr, 0), tile, N + UP);
    face(mb, P(r0, ye, -s), P(r1, ye, -s), P(q1, yr, 0), P(q0, yr, 0), tile2, N * -1.0 + UP);
    tri(mb, P(r1, ye, -s), P(r1, ye, s), P(q1, yr, 0), tile2, A + UP);
    tri(mb, P(r0, ye, -s), P(r0, ye, s), P(q0, yr, 0), tile3, A * -1.0 + UP);
    // the fascia and, under the eaves, the roof's boards on its rafters
    const double FT = 0.22;
    auto fascia = [&](double ua, double va, double ub, double vb, V3 o) { face(mb, P(ua, ye - FT, va), P(ub, ye - FT, vb), P(ub, ye, vb), P(ua, ye, va), WOOD, o); };
    fascia(r0, s, r1, s, N); fascia(r0, -s, r1, -s, N * -1.0); fascia(r1, -s, r1, s, A); fascia(r0, -s, r0, s, A * -1.0);
    if (!close) return;

    double ys = ye - FT, yw = EAVE - FT;                              // the underside at the eave's edge and at the wall
    face(mb, P(r0, ys, s), P(r1, ys, s), P(uV, yw, hw), P(uR, yw, hw), WOOD, UP * -1.0 + N);
    face(mb, P(r0, ys, -s), P(r1, ys, -s), P(uV, yw, -hw), P(uR, yw, -hw), WOOD, UP * -1.0 - N);
    face(mb, P(r1, ys, -s), P(r1, ys, s), P(uV, yw, hw), P(uV, yw, -hw), WOOD, UP * -1.0 + A);
    face(mb, P(r0, ys, -s), P(r0, ys, s), P(uR, yw, hw), P(uR, yw, -hw), WOOD, UP * -1.0 - A);
    // the green Spanish tile: its barrels run down the slope, ridge and hips capped
    const double TS = 0.55, TW = 0.13, TH = 0.035;
    for (double u = r0 + TS / 2; u < r1; u += TS)
        for (int sd = -1; sd <= 1; sd += 2) {
            double vt = u < q0 ? q0 - u : u > q1 ? u - q1 : 0;     // where it meets a hip, or the ridge
            if (vt >= s - 0.05) continue;
            auto Y = [&](double v) { return ye + (s - v) * K + TH; };
            face(mb, P(u - TW / 2, Y(s), sd * s), P(u + TW / 2, Y(s), sd * s), P(u + TW / 2, Y(vt), sd * vt), P(u - TW / 2, Y(vt), sd * vt), tile3, N * sd + UP);
        }
    for (double v = -s + TS / 2; v < s; v += TS)
        for (int e = 0; e < 2; e++) {
            double ue = e ? r1 : r0, ut = e ? q1 + m_abs(v) : q0 - m_abs(v), dir = e ? 1 : -1;
            auto Y = [&](double u) { return ye + (dir > 0 ? r1 - u : u - r0) * K + TH; };
            if (m_abs(ue - ut) < 0.05) continue;
            face(mb, P(ue, Y(ue), v - TW / 2), P(ue, Y(ue), v + TW / 2), P(ut, Y(ut), v + TW / 2), P(ut, Y(ut), v - TW / 2), tile3, A * dir + UP);
        }
    auto cap = [&](V3 a, V3 b) {                                      // a cap of round tiles along a ridge or a hip
        V3 dv = b - a, side = normalize(cross(dv, UP)) * 0.16, up = {0, 0.12, 0};
        face(mb, a + side, b + side, b + up, a + up, tile3, side + UP); face(mb, a - side, b - side, b + up, a + up, tile3, UP - side);
    };
    cap(P(q0, yr, 0), P(q1, yr, 0));
    cap(P(r0, ye, s), P(q0, yr, 0)); cap(P(r0, ye, -s), P(q0, yr, 0)); cap(P(r1, ye, s), P(q1, yr, 0)); cap(P(r1, ye, -s), P(q1, yr, 0));
    // exposed rafter tails under the eaves, every 0.6 m; triangular knee braces on the walls
    auto rafter = [&](double ua, double va, double ub, double vb, V3 o) {      // from the wall line out to the eave's edge
        face(mb, P(ua, yw, va), P(ub, ys, vb), P(ub, ys - 0.17, vb), P(ua, yw - 0.17, va), RAFTER, o);
    };
    for (double u = uR + 0.3; u < uV; u += 0.6) { rafter(u, hw, u, s, A); rafter(u, -hw, u, -s, A); }
    for (double v = -hw + 0.3; v < hw; v += 0.6) { rafter(uV, v, r1, v, N); rafter(uR, v, r0, v, N); }
    auto brace = [&](double u, double v, V3 out, V3 o) {               // from the wall at 3.0 m out under the eave
        V3 w0 = P(u, 3.0, v), w1 = P(u, yw - 0.17, v), e = P(u, yw - 0.17 - 1.1 * K, v) + out * 1.1;
        tri(mb, w0, w1, e, RAFTER, o);
    };
    for (double u = uR + 1.2; u < uF - 0.5; u += 3.4) { brace(u, hw, N, A); brace(u, -hw, N * -1.0, A); }
    brace(uR, -hw + 1.5, A * -1.0, N); brace(uR, hw - 1.5, A * -1.0, N);

    // a band of buff stone at the sills, all round
    auto band = [&](double y0, double y1) {
        face(mb, P(uR - 0.03, y0, hw + 0.03), P(uF + 0.03, y0, hw + 0.03), P(uF + 0.03, y1, hw + 0.03), P(uR - 0.03, y1, hw + 0.03), TRIM, N);
        face(mb, P(uR - 0.03, y0, -hw - 0.03), P(uF + 0.03, y0, -hw - 0.03), P(uF + 0.03, y1, -hw - 0.03), P(uR - 0.03, y1, -hw - 0.03), TRIM, N * -1.0);
        face(mb, P(uR - 0.03, y0, -hw - 0.03), P(uR - 0.03, y0, hw + 0.03), P(uR - 0.03, y1, hw + 0.03), P(uR - 0.03, y1, -hw - 0.03), TRIM, A * -1.0);
        face(mb, P(uF + 0.03, y0, -hw - 0.03), P(uF + 0.03, y0, hw + 0.03), P(uF + 0.03, y1, hw + 0.03), P(uF + 0.03, y1, -hw - 0.03), TRIM, A);
    };
    band(1.02, 1.16);

    // Openings. The track side: a door near each end of the waiting room, pairs of windows, and in the middle
    // the agent's bay, from which he saw the line both ways. The street side: pairs of windows. The front,
    // under the veranda: double doors between two pairs of windows. The rear: a baggage door and a window.
    double len = uF - uR, mid = uR + len * 0.5;
    auto onSide = [&](double u, double sd) { return P(u, 0, sd * hw); };
    double wins[4] = {uR + len * 0.10, uR + len * 0.36, uR + len * 0.64, uR + len * 0.90}, doors[2] = {uR + len * 0.22, uR + len * 0.78};
    for (double u : wins) opening(mb, onSide(u, 1), A, N, 1.75, 1.2, 2.95, 2, false);
    for (double u : doors) opening(mb, onSide(u, 1), A, N, 1.6, BASE, 3.05, 2, true);
    for (int k = 0; k < 5; k++) opening(mb, onSide(uR + len * (0.1 + 0.2 * k), -1), A, N * -1.0, 1.75, 1.2, 2.95, 2, false);
    opening(mb, P(uF, 0, 0), N, A, 1.9, BASE, 3.05, 2, true);
    opening(mb, P(uF, 0, -hw * 0.6), N, A, 1.6, 1.2, 2.95, 2, false); opening(mb, P(uF, 0, hw * 0.6), N, A, 1.6, 1.2, 2.95, 2, false);
    opening(mb, P(uR, 0, hw * 0.45), N, A * -1.0, 2.2, BASE, 2.85, 1, true); opening(mb, P(uR, 0, -hw * 0.5), N, A * -1.0, 1.6, 1.2, 2.95, 2, false);
    // the agent's bay: three faces of brick on the plinth, a window in each, under the eave
    {
        const double bd = 0.95, bw = 1.5, bh = 3.45;
        double ua = mid - 1.7, ub = mid + 1.7;
        V3 p0 = P(ua, 0, hw), p1 = P(mid - bw / 2, 0, hw + bd), p2 = P(mid + bw / 2, 0, hw + bd), p3 = P(ub, 0, hw);
        V3 fs[3][2] = {{p0, p1}, {p1, p2}, {p2, p3}};
        for (auto& f : fs) {
            V3 a = f[0], b = f[1], o = normalize(cross(b - a, UP)) * -1.0; if (dot(o, N) < 0) o = o * -1.0;
            face(mb, a + UP * fy, b + UP * fy, b + UP * BASE, a + UP * BASE, CONC, o);
            face(mb, a + UP * BASE, b + UP * BASE, b + UP * bh, a + UP * bh, brick, o);
            V3 m = (a + b) * 0.5, h = normalize(b - a); double w = length(b - a);
            opening(mb, m, h, o, w - 0.45, 1.2, 2.95, w > 1.3 ? 2 : 1, false);
        }
        face(mb, p0 + UP * bh, p1 + UP * bh, p2 + UP * bh, p3 + UP * bh, WOOD, UP);
        face(mb, p0 + UP * (bh - 0.25), p1 + UP * (bh - 0.25), p1 + UP * bh, p0 + UP * bh, WOOD, N);
    }
    // name boards on the track side, hung from the eave over the window pairs either side of the bay (above
    // the windows the deep eave hides a board from the platform): dark green letters on cream
    for (int k = 1; k <= 2; k++) {
        double u = wins[k] + (k == 1 ? -0.35 : 0.35);
        const double bwid = 3.6, bv = s - 0.35, by0 = 2.70, by1 = ys - 0.20;
        V3 o = P(u, (by0 + by1) / 2, bv);
        face(mb, o - A * (bwid / 2) - UP * ((by1 - by0) / 2), o + A * (bwid / 2) - UP * ((by1 - by0) / 2), o + A * (bwid / 2) + UP * ((by1 - by0) / 2), o - A * (bwid / 2) + UP * ((by1 - by0) / 2), LETTER, N);
        face(mb, o - A * (bwid / 2) - UP * ((by1 - by0) / 2) - N * 0.04, o + A * (bwid / 2) - UP * ((by1 - by0) / 2) - N * 0.04, o + A * (bwid / 2) + UP * ((by1 - by0) / 2) - N * 0.04, o - A * (bwid / 2) + UP * ((by1 - by0) / 2) - N * 0.04, BOARD, N * -1.0);
        for (int e = -1; e <= 1; e += 2) {                                     // its two hangers
            V3 h0 = o + A * (e * (bwid / 2 - 0.3)) + UP * ((by1 - by0) / 2), h1 = P(u + e * (bwid / 2 - 0.3), ys - 0.05, bv);
            face(mb, h0 - A * 0.025, h0 + A * 0.025, h1 + A * 0.025, h1 - A * 0.025, RAFTER, N);
        }
        V3 r = cross(UP, N);                                          // left to right for one facing the wall from the track
        text(mb, o + N * 0.03, r, UP, d.board ? d.board : "", 0.36, 0.07, 1.6, BOARD);
    }

    // the veranda: its floor is the plinth's; steps down at its front; four round columns of cast
    // concrete on square bases, with square caps, carrying a beam under the eave; a ceiling and a lamp
    for (int k = 0; k < 3; k++) box(mb, uV + 0.1 + k * 0.32, uV + 0.42 + k * 0.32, -2.2, 2.2, fy, BASE - (k + 1) * BASE / 4, CONC, CONC);
    const int SIDES = 10; const double cr = 0.28, cu = uV - 0.45;
    for (int k = 0; k < 4; k++) {
        double cv = -hw + 0.65 + k * (2 * hw - 1.3) / 3;
        box(mb, cu - 0.36, cu + 0.36, cv - 0.36, cv + 0.36, BASE, BASE + 0.30, CONC, CONC);
        for (int q = 0; q < SIDES; q++) {
            double a0 = 2 * PI * q / SIDES, a1 = 2 * PI * (q + 1) / SIDES;
            V3 e0 = P(cu + cr * m_cos(a0), 0, cv + cr * m_sin(a0)), e1 = P(cu + cr * m_cos(a1), 0, cv + cr * m_sin(a1));
            V3 o = A * m_cos((a0 + a1) / 2) + N * m_sin((a0 + a1) / 2);
            face(mb, e0 + UP * (BASE + 0.3), e1 + UP * (BASE + 0.3), e1 + UP * 3.62, e0 + UP * 3.62, scale(CONC, 0.92 + 0.08 * m_cos((a0 + a1) / 2 - 0.6)), o);
        }
        box(mb, cu - 0.39, cu + 0.39, cv - 0.39, cv + 0.39, 3.62, 3.84, CONC, CONC);
    }
    box(mb, cu - 0.32, cu + 0.32, -hw - 0.05, hw + 0.05, 3.84, yw, TRIM, TRIM);
    box(mb, uF, cu, -hw - 0.05, -hw + 0.25, 3.84, yw, TRIM, TRIM); box(mb, uF, cu, hw - 0.25, hw + 0.05, 3.84, yw, TRIM, TRIM);
    face(mb, P(uF, yw - 0.01, -hw), P(uV, yw - 0.01, -hw), P(uV, yw - 0.01, hw), P(uF, yw - 0.01, hw), WOOD, UP * -1.0);
    {
        Col lamp = rgb(0.90, 0.86, 0.70, 0.0);                       // on from dusk
        double lu = (uF + cu) / 2; face(mb, P(lu - 0.18, yw - 0.45, -0.18), P(lu + 0.18, yw - 0.45, -0.18), P(lu + 0.18, yw - 0.45, 0.18), P(lu - 0.18, yw - 0.45, 0.18), lamp, UP * -1.0);
        face(mb, P(lu - 0.02, yw - 0.45, 0), P(lu + 0.02, yw - 0.45, 0), P(lu + 0.02, yw, 0), P(lu - 0.02, yw, 0), RAFTER, N);
    }
    // the chimney, through the roof on the street side of the ridge
    double cu2 = uR + len * 0.32, cv2 = -hw * 0.45;
    box(mb, cu2 - 0.45, cu2 + 0.45, cv2 - 0.35, cv2 + 0.35, EAVE - 0.6, yr + 1.0, brick, CONC);
    box(mb, cu2 - 0.53, cu2 + 0.53, cv2 - 0.43, cv2 + 0.43, yr + 1.0, yr + 1.15, CONC, CONC);
    // paving between the building and the platform
    if (reach > hw + 0.6) {
        double v1 = reach + 0.3;
        face(mb, P(uR - 1.0, 0.10, hw), P(uV + 1.0, 0.10, hw), P(uV + 1.0, 0.10, v1), P(uR - 1.0, 0.10, v1), CONC, UP);
        face(mb, P(uR - 1.0, -0.4, v1), P(uV + 1.0, -0.4, v1), P(uV + 1.0, 0.10, v1), P(uR - 1.0, 0.10, v1), scale(CONC, 0.85), N);
    }
}

// The railway's Milwaukee terminal of 1920, by Arthur Gerber (a landmark tier of shape "terminal"): "A one story brick
// terminal" (Street Guide to Old Milwaukee) on the corner of 6th and Michigan, the stub tracks running up to its back.
// As photographs of about 1951 to 1962 show it: very dark brown brick with light grey trim at the base, round the windows
// and at the cornice and coping; square piers rising above the parapet with stepped grey caps, a fluted grey pendant on
// each face and globe lamps under the caps; dark green window frames; a flat canopy over the Michigan Street walk on posts
// at the kerb; the entrance at the corner under a broad flat canopy lettered NORTH SHORE LINE; a long 6th Street front of
// large windows between piers; a higher roof edged in red tile behind the parapet; and on the corner of the roof, on guy
// wires, NORTH / SHORE / LINE in three lines of red neon on a dark green panel. Michigan Street is to the north, 6th Street
// to the west, the platforms to the south. ASSUMED: the heights, the bays, the back wall, the raised roof's form.
void terminal_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot) {
    A = V3{1, 0, 0}; N = V3{0, 0, 1}; C = c;                              // u east, v south
    const double hx = t.ew / 2, hz = t.ns / 2, PAR = 7.4, CORN0 = 6.15, CORN1 = 6.6, PIER = 8.7, ROOF = 7.0;
    Col brick = rgb(t.wall[0] / 255.0, t.wall[1] / 255.0, t.wall[2] / 255.0);
    const Col GREY = rgb(0.64, 0.64, 0.61), GREEN = rgb(0.15, 0.27, 0.19), TILE = rgb(0.58, 0.26, 0.18), TAR = rgb(0.24, 0.24, 0.24);
    const Col NEON = rgb(0.95, 0.12, 0.10, 0.0), GLOBE = rgb(0.93, 0.91, 0.84, 0.0);
    double fy = -m_max(foot, 0.3);
    // the walls, the roof inside the parapet, the raised middle with its band of high windows and its red tile roof
    box(mb, -hx, hx, -hz, hz, fy, PAR, brick, TAR);
    face(mb, P(-hx + 0.3, ROOF + 0.02, -hz + 0.3), P(hx - 0.3, ROOF + 0.02, -hz + 0.3), P(hx - 0.3, ROOF + 0.02, hz - 0.3), P(-hx + 0.3, ROOF + 0.02, hz - 0.3), TAR, UP);
    const double mx = hx - 5.0, mz = hz - 5.0, MTOP = 9.4, ov = 0.6, ridge = 11.6;
    box(mb, -mx, mx, -mz, mz, ROOF, MTOP, scale(brick, 1.06), TAR);
    {
        double ex = mx + ov, ez = mz + ov, rz = ez - ex > 0 ? ez - ex : 0.0, rx = ex - ez > 0 ? ex - ez : 0.0;
        face(mb, P(-ex, MTOP - 0.2, -ez), P(ex, MTOP - 0.2, -ez), P(rx, ridge, -rz), P(-rx, ridge, -rz), TILE, N * -1.0 + UP);
        face(mb, P(-ex, MTOP - 0.2, ez), P(ex, MTOP - 0.2, ez), P(rx, ridge, rz), P(-rx, ridge, rz), scale(TILE, 0.9), N + UP);
        tri(mb, P(-ex, MTOP - 0.2, -ez), P(-ex, MTOP - 0.2, ez), P(-rx, ridge, rz), scale(TILE, 0.85), A * -1.0 + UP);
        tri(mb, P(ex, MTOP - 0.2, -ez), P(ex, MTOP - 0.2, ez), P(rx, ridge, rz), scale(TILE, 0.95), A + UP);
    }
    // the coping, and on the two street fronts the cornice band
    box(mb, -hx - 0.12, hx + 0.12, -hz - 0.12, -hz + 0.35, PAR - 0.22, PAR + 0.05, GREY, GREY);
    box(mb, -hx - 0.12, hx + 0.12, hz - 0.35, hz + 0.12, PAR - 0.22, PAR + 0.05, GREY, GREY);
    box(mb, -hx - 0.12, -hx + 0.35, -hz, hz, PAR - 0.22, PAR + 0.05, GREY, GREY);
    box(mb, hx - 0.35, hx + 0.12, -hz, hz, PAR - 0.22, PAR + 0.05, GREY, GREY);
    // the north and west fronts: piers between large windows; a grey base course
    const int bays = 7;
    for (int side = 0; side < 2; side++) {                                // 0 north (Michigan Street), 1 west (6th Street)
        V3 o = side ? A * -1.0 : N * -1.0, along = side ? N : A;
        auto W = [&](double a, double y, double out) { return side ? P(-hx - out, y, a) : P(a, y, -hz - out); };
        double len = side ? 2 * hz : 2 * hx, a0 = side ? -hz : -hx;
        face(mb, W(a0 - 0.12, 0, 0.12), W(a0 + len + 0.12, 0, 0.12), W(a0 + len + 0.12, 0.95, 0.12), W(a0 - 0.12, 0.95, 0.12), GREY, o);
        face(mb, W(a0, CORN0, 0.10), W(a0 + len, CORN0, 0.10), W(a0 + len, CORN1, 0.10), W(a0, CORN1, 0.10), GREY, o);
        if (!close) continue;
        for (int k = 0; k <= bays; k++) {
            double a = a0 + len * k / bays;
            V3 pc = W(a, 0, 0.30);
            const double pw = 0.55;
            // the pier, its stepped cap, the fluted pendant on its face, the globe lamp under the cap
            face(mb, pc - along * pw + UP * 0.95, pc + along * pw + UP * 0.95, pc + along * pw + UP * PIER, pc - along * pw + UP * PIER, scale(brick, 1.08), o);
            face(mb, pc - along * pw - o * 0.30 + UP * PAR, pc - along * pw + UP * PAR, pc - along * pw + UP * PIER, pc - along * pw - o * 0.30 + UP * PIER, brick, along * -1.0);
            face(mb, pc + along * pw - o * 0.30 + UP * PAR, pc + along * pw + UP * PAR, pc + along * pw + UP * PIER, pc + along * pw - o * 0.30 + UP * PIER, brick, along);
            face(mb, pc - along * pw - o * 0.6 + UP * PIER, pc + along * pw - o * 0.6 + UP * PIER, pc + along * pw + UP * PIER, pc - along * pw + UP * PIER, brick, UP);
            for (int st = 0; st < 2; st++) {
                double e = st ? 0.10 : 0.22, y0 = PIER + st * 0.32, y1 = y0 + (st ? 0.28 : 0.32), w2 = pw + e;
                V3 b0 = pc + o * e;
                face(mb, b0 - along * w2 + UP * y0, b0 + along * w2 + UP * y0, b0 + along * w2 + UP * y1, b0 - along * w2 + UP * y1, GREY, o);
                face(mb, b0 - along * w2 + UP * y1, b0 + along * w2 + UP * y1, pc + along * w2 - o * 0.7 + UP * y1, pc - along * w2 - o * 0.7 + UP * y1, GREY, UP);
                face(mb, b0 - along * w2 + UP * y0, b0 - along * w2 + UP * y1, pc - along * w2 - o * 0.7 + UP * y1, pc - along * w2 - o * 0.7 + UP * y0, GREY, along * -1.0);
                face(mb, b0 + along * w2 + UP * y0, b0 + along * w2 + UP * y1, pc + along * w2 - o * 0.7 + UP * y1, pc + along * w2 - o * 0.7 + UP * y0, GREY, along);
            }
            V3 pd = pc + o * 0.03;
            face(mb, pd - along * 0.32 + UP * 6.9, pd + along * 0.32 + UP * 6.9, pd + along * 0.32 + UP * (PIER - 0.05), pd - along * 0.32 + UP * (PIER - 0.05), GREY, o);
            for (int f = -1; f <= 1; f++) {                                   // its flutes
                V3 fl = pd + along * (f * 0.16) + o * 0.02;
                face(mb, fl - along * 0.03 + UP * 7.05, fl + along * 0.03 + UP * 7.05, fl + along * 0.03 + UP * (PIER - 0.2), fl - along * 0.03 + UP * (PIER - 0.2), scale(GREY, 0.62), o);
            }
            V3 gl = pc + o * 0.55 + UP * 8.25;
            face(mb, gl - along * 0.2 - UP * 0.2, gl + along * 0.2 - UP * 0.2, gl + along * 0.2 + UP * 0.2, gl - along * 0.2 + UP * 0.2, GLOBE, o);
            face(mb, gl - o * 0.2 - UP * 0.2, gl + o * 0.2 - UP * 0.2, gl + o * 0.2 + UP * 0.2, gl - o * 0.2 + UP * 0.2, GLOBE, along);
            face(mb, pc + UP * 8.25 - along * 0.03, pc + UP * 8.25 + along * 0.03, gl + along * 0.03, gl - along * 0.03, GREEN, UP);
            if (k == bays) continue;
            // the bay's window: tall, of many lights in dark green frames; at the corner bay of Michigan Street, the doors
            double am = a + len / bays / 2;
            bool doorBay = side == 0 && k == 0;
            if (doorBay) opening(mb, W(am, 0, 0), along, o, 2.6, 0.95, 3.6, 2, true, GREEN);
            else opening(mb, W(am, 0, 0), along, o, len / bays - 1.9, 1.25, 5.4, 4, false, GREEN);
            if (doorBay) opening(mb, W(am, 0, 0), along, o, 2.6, 4.0, 5.4, 3, false, GREEN);
        }
    }
    if (!close) {
        // seen from afar, the sign on the corner of the roof still reads as a panel
        V3 sc = P(-hx + 4.5, 0, -hz + 4.5), r = normalize(V3{-1, 0, 1});
        face(mb, sc - r * 3.8 + UP * 8.2, sc + r * 3.8 + UP * 8.2, sc + r * 3.8 + UP * 13.6, sc - r * 3.8 + UP * 13.6, GREEN, V3{-1, 0, -1});
        return;
    }
    // the canopy over the Michigan Street walk, on posts at the kerb, and its return over the corner on 6th Street;
    // over the corner entrance its edge is lettered NORTH SHORE LINE
    {
        const double cy = 3.85, ct = 0.35, out = 4.2;
        box(mb, -hx - 0.3, hx - 2.0, -hz - out, -hz, cy, cy + ct, GREEN, scale(GREEN, 0.8));
        box(mb, -hx - out, -hx, -hz - out, -hz + 2 * hz / bays + 0.5, cy, cy + ct, GREEN, scale(GREEN, 0.8));
        for (double u = -hx + 2.0; u < hx - 2.5; u += 6.2) box(mb, u - 0.08, u + 0.08, -hz - out + 0.15, -hz - out + 0.31, 0, cy, GREEN, GREEN);
        box(mb, -hx - out + 0.15, -hx - out + 0.31, -hz - out + 0.15, -hz - out + 0.31, 0, cy, GREEN, GREEN);
        face(mb, P(-hx - 0.3, cy - 0.02, -hz - out - 0.01), P(hx - 2.0, cy - 0.02, -hz - out - 0.01), P(hx - 2.0, cy - 0.02, -hz), P(-hx - 0.3, cy - 0.02, -hz), scale(TRIM, 0.85), UP * -1.0);
        text(mb, P(-hx + 5.5, cy + ct / 2, -hz - out - 0.04), A * -1.0, UP, "NORTH SHORE LINE", 0.26, 0.05, 1.5, TRIM);      // read from Michigan Street
        text(mb, P(-hx - out - 0.04, cy + ct / 2, -hz + hz / bays), N, UP, "NORTH SHORE LINE", 0.26, 0.05, 1.5, TRIM);         // and from 6th Street
    }
    // the back, onto the platforms: a doorway where each platform meets it, a band of small-paned windows
    {
        V3 o = N;
        const double doorsAt[2] = {-hx + 6.8, -hx + 2.2};
        for (double u : doorsAt) opening(mb, P(u, 0, hz), A, o, 2.4, 1.25, 3.9, 2, true, GREEN);
        for (double u = -hx + 10.5; u < hx - 2.0; u += 3.4) opening(mb, P(u, 0, hz), A, o, 2.4, 3.6, 5.2, 4, false, GREEN);
        face(mb, P(-hx - 0.1, 0, hz + 0.1), P(hx + 0.1, 0, hz + 0.1), P(hx + 0.1, 0.95, hz + 0.1), P(-hx - 0.1, 0.95, hz + 0.1), GREY, o);
    }
    // the east side, onto the freight house's yard: a few windows
    for (double v = -hz + 4; v < hz - 3; v += 6) opening(mb, P(hx, 0, v), N, A, 2.2, 1.6, 4.6, 3, false, GREEN);
    // the high windows of the raised middle
    for (int s4 = 0; s4 < 4; s4++) {
        V3 o = s4 == 0 ? N * -1.0 : s4 == 1 ? N : s4 == 2 ? A * -1.0 : A, along = s4 < 2 ? A : N;
        double ext = s4 < 2 ? mx : mz;
        for (double a = -ext + 2.0; a < ext - 1.0; a += 3.0) {
            V3 at = s4 < 2 ? P(a, 0, s4 == 0 ? -mz : mz) : P(s4 == 2 ? -mx : mx, 0, a);
            opening(mb, at, along, o, 2.0, ROOF + 0.55, MTOP - 0.45, 3, false, GREEN);
        }
    }
    // the sign on the corner of the roof: three lines of red neon on a dark green panel with scrolled lower corners,
    // on two posts, held by guy wires; lettered on both faces
    {
        V3 sc = P(-hx + 4.5, 0, -hz + 4.5), r = normalize(V3{-1, 0, 1}), n = normalize(V3{-1, 0, -1});
        const double y0 = 8.2, y1 = 13.6, hw2 = 3.8;
        face(mb, sc - r * hw2 + UP * (y0 + 0.6), sc + r * hw2 + UP * (y0 + 0.6), sc + r * hw2 + UP * y1, sc - r * hw2 + UP * y1, GREEN, n);
        face(mb, sc - r * (hw2 - 0.7) + UP * y0, sc + r * (hw2 - 0.7) + UP * y0, sc + r * (hw2 - 0.7) + UP * (y0 + 0.6), sc - r * (hw2 - 0.7) + UP * (y0 + 0.6), GREEN, n);
        for (int e = -1; e <= 1; e += 2) {                                   // the scrolls: quarter rounds at the lower corners
            V3 q = sc + r * (e * (hw2 - 0.7)) + UP * (y0 + 0.6);
            for (int k = 0; k < 4; k++) {
                double a0 = PI / 2 * k / 4, a1 = PI / 2 * (k + 1) / 4;
                V3 p0 = q + r * (e * 0.7 * m_sin(a0)) - UP * (0.6 * m_cos(a0)), p1 = q + r * (e * 0.7 * m_sin(a1)) - UP * (0.6 * m_cos(a1));
                tri(mb, q, p0, p1, GREEN, n);
            }
            V3 pp = sc + r * (e * (hw2 - 1.2));
            face(mb, pp - r * 0.12 + UP * ROOF, pp + r * 0.12 + UP * ROOF, pp + r * 0.12 + UP * (y0 + 0.3), pp - r * 0.12 + UP * (y0 + 0.3), RAFTER, n);
            V3 g0 = sc + r * (e * hw2) + UP * (y1 - 0.2), g1 = sc + r * (e * (hw2 + 2.5)) + n * 2.0 + UP * ROOF, g2 = sc + r * (e * (hw2 + 2.5)) - n * 2.0 + UP * ROOF;
            face(mb, g0 - UP * 0.02, g1 - UP * 0.02, g1 + UP * 0.02, g0 + UP * 0.02, RAFTER, n);
            face(mb, g0 - UP * 0.02, g2 - UP * 0.02, g2 + UP * 0.02, g0 + UP * 0.02, RAFTER, n);
        }
        const char* lines[3] = {"NORTH", "SHORE", "LINE"};
        for (int k = 0; k < 3; k++) {
            double y = y1 - 0.95 - k * 1.55;
            text(mb, sc + n * 0.06 + UP * y, r, UP, lines[k], 1.1, 0.16, 1.5, NEON);
            text(mb, sc - n * 0.06 + UP * y, r * -1.0, UP, lines[k], 1.1, 0.16, 1.5, NEON);
        }
    }
}
