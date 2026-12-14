#include "route.h"

double route_length(const RouteData& rd) { return (rd.n - 1) * rd.step; }

static V3 pt(const RouteData& rd, int i) {
    // beyond the ends, continue straight
    if (i < 0) { V3 a = pt(rd, 0), b = pt(rd, 1); return a + (a - b) * (double)(-i); }
    if (i >= rd.n) { V3 a = pt(rd, rd.n - 1), b = pt(rd, rd.n - 2); return a + (a - b) * (double)(i - rd.n + 1); }
    return {rd.pts[i * 3], rd.pts[i * 3 + 1], rd.pts[i * 3 + 2]};
}

Frame route_frame(const RouteData& rd, double s) {
    double f = s / rd.step;
    int i = (int)m_floor(f);
    double u = f - i, u2 = u * u, u3 = u2 * u;
    V3 p0 = pt(rd, i - 1), p1 = pt(rd, i), p2 = pt(rd, i + 1), p3 = pt(rd, i + 2);
    // Catmull-Rom: continuous position and direction through every station
    Frame fr;
    fr.p = (p1 * 2.0 + (p2 - p0) * u + (p0 * 2.0 - p1 * 5.0 + p2 * 4.0 - p3) * u2 +
            (p1 * 3.0 - p0 - p2 * 3.0 + p3) * u3) * 0.5;
    V3 d = ((p2 - p0) + (p0 * 2.0 - p1 * 5.0 + p2 * 4.0 - p3) * (2 * u) +
            (p1 * 3.0 - p0 - p2 * 3.0 + p3) * (3 * u2)) * 0.5;
    fr.t = normalize(d);
    fr.r = normalize(cross(fr.t, V3{0, 1, 0}));
    fr.u = cross(fr.r, fr.t);
    return fr;
}

double route_ground(const RouteData& rd, double s, int k) {
    double f = m_clamp(s / rd.step, 0, rd.n - 1);
    int i = (int)f;
    if (i > rd.n - 2) i = rd.n - 2;
    double u = f - i;
    return rd.ground[i * rd.noffs + k] * (1 - u) + rd.ground[(i + 1) * rd.noffs + k] * u;
}

double route_track(const RouteData& rd, double s, int k) {
    double f = m_clamp(s / rd.step, 0, rd.n - 1);
    int i = (int)f; if (i > rd.n - 2) i = rd.n - 2;
    double a = rd.trk[i * ROUTE_TRACKS + k], b = rd.trk[(i + 1) * ROUTE_TRACKS + k], u = f - i;
    if (a >= TRACK_ABSENT || b >= TRACK_ABSENT) return (u < 0.5 ? a : b);
    return a + (b - a) * u;
}
double route_southbound(const RouteData& rd, double s) {
    double f = m_clamp(s / rd.step, 0, rd.n - 1);
    int i = (int)f; if (i > rd.n - 2) i = rd.n - 2;
    return rd.sb[i] + (rd.sb[i + 1] - rd.sb[i]) * (f - i);
}
bool route_alt_frame(const RouteData& rd, double s, Frame& fr) {
    if (rd.nalt < 4 || s <= rd.altS0 || s >= rd.altS1) return false;
    double f = (s - rd.altS0) / (rd.altS1 - rd.altS0) * (rd.nalt - 1);
    int i = (int)m_floor(f); if (i > rd.nalt - 2) i = rd.nalt - 2;
    double u = f - i, u2 = u * u, u3 = u2 * u;
    auto P = [&](int k) { k = k < 0 ? 0 : k > rd.nalt - 1 ? rd.nalt - 1 : k; return V3{rd.alt[k * 3], rd.alt[k * 3 + 1], rd.alt[k * 3 + 2]}; };
    V3 p0 = P(i - 1), p1 = P(i), p2 = P(i + 1), p3 = P(i + 2);
    fr.p = (p1 * 2.0 + (p2 - p0) * u + (p0 * 2.0 - p1 * 5.0 + p2 * 4.0 - p3) * u2 + (p1 * 3.0 - p0 - p2 * 3.0 + p3) * u3) * 0.5;
    V3 d = ((p2 - p0) + (p0 * 2.0 - p1 * 5.0 + p2 * 4.0 - p3) * (2 * u) + (p1 * 3.0 - p0 - p2 * 3.0 + p3) * (3 * u2)) * 0.5;
    fr.t = normalize(d);
    fr.r = normalize(cross(fr.t, V3{0, 1, 0}));
    fr.u = cross(fr.r, fr.t);
    return true;
}
double route_left(const RouteData& rd, double s) {
    double l = route_southbound(rd, s);
    for (int k = 0; k < ROUTE_TRACKS; k++) { double t = route_track(rd, s, k); if (t < l) l = t; }
    return l;
}
double route_bridge_weight(const RouteData& rd, double s, double margin) {
    double w = 0;
    for (int i = 0; i < rd.nspans; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE) continue;
        double d = s < sp.s0 ? sp.s0 - s : s > sp.s1 ? s - sp.s1 : 0;
        w = m_max(w, margin > 0 ? 1 - d / margin : (d == 0 ? 1 : 0));
    }
    return m_max(w, 0);
}

double grid_height(const RouteData& rd, double x, double z) {
    double fx = m_clamp((x - rd.gx0) / rd.gstep, 0, rd.gnx - 1.001), fz = m_clamp((z - rd.gz0) / rd.gstep, 0, rd.gnz - 1.001);
    int i = (int)fx, j = (int)fz;
    double u = fx - i, v = fz - j;
    double h00 = grid_at(rd, i, j), h10 = grid_at(rd, i + 1, j), h01 = grid_at(rd, i, j + 1), h11 = grid_at(rd, i + 1, j + 1);
    // the same two triangles per cell that the terrain mesh draws
    double h = u >= v ? h00 + u * (h10 - h00) + v * (h11 - h10) : h00 + v * (h01 - h00) + u * (h11 - h01);
    return rd.gbase + h * 0.1;
}

void route_locate(const RouteData& rd, double x, double z, double& s, double& lat) {
    int best = 0; double bd = 1e30;
    for (int i = 0; i < rd.n; i += 4) {
        double dx = rd.pts[i * 3] - x, dz = rd.pts[i * 3 + 2] - z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    int lo = best - 4 < 0 ? 0 : best - 4, hi = best + 4 > rd.n - 1 ? rd.n - 1 : best + 4;
    bd = 1e30;
    for (int i = lo; i < hi; i++) {
        double ax = rd.pts[i * 3], az = rd.pts[i * 3 + 2], ex = rd.pts[i * 3 + 3] - ax, ez = rd.pts[i * 3 + 5] - az;
        double t = ((x - ax) * ex + (z - az) * ez) / (ex * ex + ez * ez);
        if (i > 0 || t > 0) t = t < 0 ? 0 : t;                    // beyond the ends the line runs on straight
        if (i < rd.n - 2 || t < 1) t = t > 1 ? 1 : t;
        double px = ax + ex * t - x, pz = az + ez * t - z, d = px * px + pz * pz;
        if (d < bd) {
            bd = d; s = (i + t) * rd.step;
            double l = m_sqrt(ex * ex + ez * ez);
            lat = ((x - ax) * -ez + (z - az) * ex) / l;           // right of travel is (-ez, ex)
        }
    }
}
