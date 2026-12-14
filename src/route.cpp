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
