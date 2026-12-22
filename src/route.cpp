#include "route.h"
#include "shore1950.h"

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
double route_aside_s0 = 0, route_aside_s1 = 0; bool route_aside_north = false;
double route_aside_x0 = 0, route_aside_x1 = 0;
double route_passing_north(const RouteData& rd, double s, double a, double b, double x0, double x1) {
    if (s <= x0 || s >= x1) return 0;
    double sb = route_southbound(rd, s);
    if (s < x0 + 70) { double u = (s - x0) / 70; return sb * u * u * (3 - 2 * u); }
    if (s > x1 - 70) { double u = (x1 - s) / 70; return sb * u * u * (3 - 2 * u); }
    if (s > a && s < b) { double t = route_track(rd, s, 1); if (t < TRACK_ABSENT) return t; }
    return sb;
}
double route_player_northbound(const RouteData& rd, double s) {
    if (route_pocket == 2 && s < ROOSEVELT_POCKET[1]) return route_pocket_lat(rd, s, 0);
    return route_aside_north && route_aside_s1 > route_aside_s0 ? route_passing_north(rd, s, route_aside_s0, route_aside_s1, route_aside_x0, route_aside_x1) : 0;
}
bool route_turned = false;
int route_pocket = 0;
// between the centre track (south of the switch) and the running track at `running` (north of it)
double route_pocket_lat(const RouteData&, double s, double running) {
    double u = m_clamp((s - ROOSEVELT_POCKET[0]) / m_max(1.0, (double)(ROOSEVELT_POCKET[1] - ROOSEVELT_POCKET[0])), 0, 1); u = u * u * (3 - 2 * u);
    return ROOSEVELT_POCKET[2] + (running - ROOSEVELT_POCKET[2]) * u;
}
double route_terminal_xo(const RouteData& rd, double s) {
    double u = m_clamp((s - (ROUTE_STREET0 + TERMINAL_XO_A)) / (TERMINAL_XO_B - TERMINAL_XO_A), 0, 1);
    return route_southbound(rd, s) * (1 - u * u * (3 - 2 * u));
}
double route_player_southbound(const RouteData& rd, double s) {
    if (route_turned && s > ROUTE_STREET0 + TERMINAL_XO_A) return route_terminal_xo(rd, s);
    if (route_pocket == 1 && s < ROOSEVELT_POCKET[1]) return route_pocket_lat(rd, s, route_southbound(rd, s));
    if (!route_aside_north && s > route_aside_s0 - 2 && s < route_aside_s1 + 2) { double t = route_track(rd, s, 1); if (t < TRACK_ABSENT) return t; }
    return route_southbound(rd, s);
}
double route_southbound(const RouteData& rd, double s) {
    double f = m_clamp(s / rd.step, 0, rd.n - 1);
    int i = (int)f; if (i > rd.n - 2) i = rd.n - 2;
    // (0: a single track, as round our curve at Tower 18. Where the second track ends or begins at once, the nearer station's
    // figure, as route_track gives it: no run sideways from the one to the other over the five metres between.)
    if ((rd.sb[i] == 0) != (rd.sb[i + 1] == 0)) return f - i < 0.5 ? rd.sb[i] : rd.sb[i + 1];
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

// ---- the lake's edge of June 1950, Foster to Hollywood Avenue (src/shore1950.h) ----
// Within its box the wide grid's nodes east of the edge of the land of 1950 are the beach and the lake's bed of 1950: the
// beach from the water's edge (level with the lake's surface as drawn) up to the land behind it, the bed falling away from
// the water's edge to the depth the world lays the lake's bed at elsewhere. Today's fill of 1933 at Foster Avenue stays.
// Beyond the stretch's ends the shore of 1950 goes over into today's within SHORE50_BLEND_N and _S; the fill's edge is a
// bank up from the water (so that the water's edge follows the line of the fill, not the grid's squares).
constexpr double S50_U0 = -20, S50_VA = SHORE50_V0 - SHORE50_BLEND_N, S50_VB = SHORE50_V1 + SHORE50_BLEND_S;
extern const double SHORE50_BOX[4] = {SHORE50_OX + S50_U0 * SHORE50_COS + S50_VA * SHORE50_SIN, SHORE50_OZ - SHORE50_EAST * SHORE50_SIN + S50_VA * SHORE50_COS,
                                      SHORE50_OX + SHORE50_EAST * SHORE50_COS + S50_VB * SHORE50_SIN, SHORE50_OZ - S50_U0 * SHORE50_SIN + S50_VB * SHORE50_COS};
void shore1950_lines(double v, double& land, double& water) {
    int i = 0;
    while (i + 2 < SHORE50_N && SHORE50[i + 1][0] < v) i++;
    const double t = m_clamp((v - SHORE50[i][0]) / (SHORE50[i + 1][0] - SHORE50[i][0]), 0, 1);
    land = SHORE50[i][1] + (SHORE50[i + 1][1] - SHORE50[i][1]) * t; water = SHORE50[i][2] + (SHORE50[i + 1][2] - SHORE50[i][2]) * t;
}
struct Shore50 { double u, v, w, land, water, fill; int zone; };
static bool shore50(double x, double z, Shore50& r) {
    if (x < SHORE50_BOX[0] || z < SHORE50_BOX[1] || x > SHORE50_BOX[2] || z > SHORE50_BOX[3]) return false;
    const double dx = x - SHORE50_OX, dz = z - SHORE50_OZ;
    r.u = dx * SHORE50_COS - dz * SHORE50_SIN; r.v = dx * SHORE50_SIN + dz * SHORE50_COS;
    if (r.u < S50_U0 || r.u > SHORE50_EAST || r.v < S50_VA || r.v > S50_VB) return false;
    const double e = r.v < SHORE50_V0 ? (r.v - S50_VA) / SHORE50_BLEND_N : r.v > SHORE50_V1 ? (S50_VB - r.v) / SHORE50_BLEND_S : 1.0;
    r.w = e * e * (3 - 2 * e);
    shore1950_lines(r.v, r.land, r.water);
    // how far outside the fill of 1933 (negative within it): from its north edge, and from its west edge
    r.fill = m_max(SHORE50_FILL_V - r.v, (SHORE50_FILL_U + SHORE50_FILL_K * SHORE50_FILL_V - r.u - SHORE50_FILL_K * r.v) / m_sqrt(1 + SHORE50_FILL_K * SHORE50_FILL_K));
    r.zone = r.fill < 0 || r.u < r.land ? 1 : r.u < r.water ? 2 : 3;
    return r.w > 0;
}
int shore1950_zone(double x, double z, double* w) {
    Shore50 r;
    if (!shore50(x, z, r)) { if (w) *w = 0; return 0; }
    if (w) *w = r.w;
    return r.zone;
}
// today's ground at (x, z), as stored
static double stored_height(const RouteData& rd, double x, double z) {
    double fx = m_clamp((x - rd.gx0) / rd.gstep, 0, rd.gnx - 1.001), fz = m_clamp((z - rd.gz0) / rd.gstep, 0, rd.gnz - 1.001);
    int i = (int)fx, j = (int)fz;
    auto at = [&](int a, int b) { int k = a - rd.grow0[b]; k = k < 0 ? 0 : k > rd.grown[b] - 1 ? rd.grown[b] - 1 : k; return (double)rd.grid[rd.growoff[b] + k]; };
    double u = fx - i, v = fz - j, h00 = at(i, j), h10 = at(i + 1, j), h01 = at(i, j + 1), h11 = at(i + 1, j + 1);
    return rd.gbase + 0.1 * (u >= v ? h00 + u * (h10 - h00) + v * (h11 - h10) : h00 + v * (h01 - h00) + u * (h11 - h01));
}
int shore1950_node(const RouteData& rd, double x, double z, int stored) {
    Shore50 r;
    if (!shore50(x, z, r)) return stored;
    const double today = rd.gbase + stored * 0.1;
    double y;
    if (r.zone == 1) {
        if (r.fill >= 0 || r.u < r.water) return stored;                                       // the land behind the beach
        y = m_min(today, SHORE50_SURFACE - SHORE50_BANK * r.fill);                              // the fill's bank
    } else if (r.zone == 3) y = m_max(SHORE50_SURFACE - 1.55, SHORE50_SURFACE - m_min(SHORE50_SLOPE * (r.u - r.water), SHORE50_BANK * r.fill));
    else {
        const double lx = SHORE50_OX + r.land * SHORE50_COS + r.v * SHORE50_SIN, lz = SHORE50_OZ - r.land * SHORE50_SIN + r.v * SHORE50_COS;
        const double back = m_max(stored_height(rd, lx, lz) - SHORE50_SURFACE, 0.3), t = (r.water - r.u) / m_max(r.water - r.land, 1.0);
        y = SHORE50_SURFACE + m_min(back, m_max(m_min(m_min(SHORE50_BERM, 0.5 * back), SHORE50_SLOPE * (r.water - r.u)), back * t * t * t));
    }
    y = today + (y - today) * r.w;
    return (int)m_floor((y - rd.gbase) * 10 + 0.5);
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
    // The nearest of every fourth point. Asked millions of times as the world is built, of a
    // line 16,000 points long, so the answer is narrowed in three steps. (1) Of every 64th
    // point, those that could lie next to the nearest: the true nearest is within 160 m along
    // the line of a 64th point that is at most 160 m further off than the nearest 64th point.
    // (2) That short list is kept for each 48 m cell of ground (a query anywhere in the cell
    // adds at most twice the cell's half-diagonal, 34 m, to the bound). (3) Every fourth
    // point round each of the listed ones.
    const int C = 64, NC = 6, TAB = 16384; const double CELL = 48.0, HD = 34.0;
    struct Cell { int cx, cz; short n; int c[NC]; };
    static Cell tab[TAB]; static const RouteData* tabFor = nullptr; static int tabGen = -1;
    if (tabFor != &rd || tabGen != LINE_GEN) { for (int i = 0; i < TAB; i++) tab[i].n = -2; tabFor = &rd; tabGen = LINE_GEN; }
    int cx = (int)m_floor(x / CELL), cz = (int)m_floor(z / CELL);
    Cell& ce = tab[((unsigned)(cx * 73856093) ^ (unsigned)(cz * 19349663)) & (TAB - 1)];
    if (ce.n == -2 || ce.cx != cx || ce.cz != cz) {
        double mx = (cx + 0.5) * CELL, mz = (cz + 0.5) * CELL, bc = 1e30;
        for (int i = 0; i < rd.n; i += C) { double dx = rd.pts[i * 3] - mx, dz = rd.pts[i * 3 + 2] - mz, d = dx * dx + dz * dz; if (d < bc) bc = d; }
        double lim = m_sqrt(bc) + C * rd.step * 0.5 + 2 * HD + 10; lim *= lim;
        ce.cx = cx; ce.cz = cz; ce.n = 0;
        for (int i = 0; i < rd.n; i += C) {
            double dx = rd.pts[i * 3] - mx, dz = rd.pts[i * 3 + 2] - mz;
            if (dx * dx + dz * dz > lim) continue;
            if (ce.n < NC) ce.c[ce.n++] = i; else { ce.n = -1; break; }          // too many to keep: this cell is searched in full each time
        }
    }
    int best = 0; double bd = 1e30;
    auto round_ = [&](int c) {
        int a = c - C < 0 ? 0 : c - C, b = c + C > rd.n - 1 ? rd.n - 1 : c + C;
        for (int i = a - a % 4; i <= b; i += 4) {
            double ex = rd.pts[i * 3] - x, ez = rd.pts[i * 3 + 2] - z, d = ex * ex + ez * ez;
            if (d < bd) { bd = d; best = i; }
        }
    };
    if (ce.n >= 0) for (int k = 0; k < ce.n; k++) round_(ce.c[k]);
    else {
        double bc = 1e30;
        for (int i = 0; i < rd.n; i += C) { double dx = rd.pts[i * 3] - x, dz = rd.pts[i * 3 + 2] - z, d = dx * dx + dz * dz; if (d < bc) bc = d; }
        double lim = m_sqrt(bc) + C * rd.step * 0.5 + 10; lim *= lim;
        for (int c = 0; c < rd.n; c += C) { double dx = rd.pts[c * 3] - x, dz = rd.pts[c * 3 + 2] - z; if (dx * dx + dz * dz <= lim) round_(c); }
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
