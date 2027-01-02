#include "route.h"
#include "shore1950.h"
#include "far_city.h"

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
const float* route_aside = nullptr;
double route_passing_lat(const RouteData& rd, double s, const float* row) {
    const double a = row[0], b = row[1]; const int side = row[2] > 0 ? 1 : -1, ends = (int)row[3];
    const double main = side > 0 ? 0.0 : route_southbound(rd, s);
    if (s <= a || s >= b) return main;
    double e = 1;
    if (ends & 1) { double u = m_clamp((s - a) / row[PASS_TURN], 0, 1); e *= u * u * (3 - 2 * u); }
    if (ends & 2) { double u = m_clamp((b - s) / row[PASS_TURN], 0, 1); e *= u * u * (3 - 2 * u); }
    return main + side * row[PASS_OFF] * e;
}
bool route_wrong = false;
double route_player_northbound(const RouteData& rd, double s) {
    if (route_wrong) return route_southbound(rd, s);      // (northward on the southbound track)
    if (route_pocket == 2 && s < ROOSEVELT_POCKET[1]) return route_pocket_lat(rd, s, 0);
    return route_aside && route_aside[2] > 0 ? route_passing_lat(rd, s, route_aside) : 0;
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
    if (route_wrong) return 0;                             // (southward on the northbound track: ours)
    if (route_turned && s > ROUTE_STREET0 + TERMINAL_XO_A) return route_terminal_xo(rd, s);
    if (route_pocket == 1 && s < ROOSEVELT_POCKET[1]) return route_pocket_lat(rd, s, route_southbound(rd, s));
    if (route_aside && route_aside[2] < 0) return route_passing_lat(rd, s, route_aside);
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

// ---- a street's subway through railway banks (route.h: SUBWAY_BOX) ----
// The ground here stands at 185 to 186.5 m, the railways on it at grade, and the street passes under them in a subway 5 m
// deep: under the North Western, under the interchange's lead and under our own line. The elevation data has its floor
// (180.1 to 180.9 m), but only at the nodes that happen to fall in it.
// The street's middle line as the scene has it (Skokie Boulevard, from north-west to south-east: under the North Western at
// 154 m along this line, under the lead at 199 m, and on towards our own bridge), and its floor: level from SUBWAY_A1 on
// to the south-east, where it meets the floor the data has beside our line; rising 1 in 20 to the north-west until the
// ground as it lies is lower. The floor's level is 4.3 m under the lower bridge's girders, which hang 2.0 m below its
// rails (186.48 m): ASSUMED clearance, as under the line's own bridges.
// A node is brought down (never raised) where one of the six triangles of ground that meet at it comes within
// SUBWAY_HALF of the line, the roadway's half width and its walks: so the whole of the street lies on dug ground, and the
// banks are cut no further back than the grid's 25 m compels. Nodes within SUBWAY_KEEP of our own line are left as they
// are: from there in the ground is the track's own strip, surveyed, and cut to the street where the street lies low.
const double SUBWAY_BOX[4] = {-6200.0, -495.0, -5940.0, -75.0};
static const double SUBWAY_LINE[][2] = {{-6139.2, -134.7}, {-6136.0, -152.4}, {-6131.2, -170.3}, {-6122.7, -196.2}, {-6114.1, -216.7}, {-6104.9, -235.0},
                                        {-6050.9, -324.8}, {-6032.9, -354.4}, {-6022.8, -371.5}, {-6014.7, -388.0}, {-6004.9, -412.4}, {-5996.2, -439.7}};
const int SUBWAY_N = 12;
const double SUBWAY_FLOOR = 180.10, SUBWAY_A1 = 132.0, SUBWAY_BRIDGES = 226.0, SUBWAY_GRADE = 0.05, SUBWAY_HALF = 11.0, SUBWAY_KEEP = 80.0;
// the nearest point of the line to (x, z): how far off, and how far along the line it is (-1 beyond either end)
static double subway_near(double x, double z, double& along) {
    double best = 1e18, at = 0, run = 0; along = -1;
    for (int k = 0; k + 1 < SUBWAY_N; k++) {
        const double ax = SUBWAY_LINE[k][0], az = SUBWAY_LINE[k][1], dx = SUBWAY_LINE[k + 1][0] - ax, dz = SUBWAY_LINE[k + 1][1] - az, L = m_sqrt(dx * dx + dz * dz);
        const double u = m_clamp(((x - ax) * dx + (z - az) * dz) / (L * L), 0, 1), ex = ax + dx * u - x, ez = az + dz * u - z, d = ex * ex + ez * ez;
        if (d < best) { best = d; at = run + u * L; along = (k == 0 && u <= 0) || (k == SUBWAY_N - 2 && u >= 1) ? -1 : at; }
        run += L;
    }
    return m_sqrt(best);
}
static double subway_level(double along) { return SUBWAY_FLOOR + SUBWAY_GRADE * m_max(0.0, SUBWAY_A1 - along); }
double subway_street(double x, double z) {
    if (x < SUBWAY_BOX[0] || z < SUBWAY_BOX[1] || x > SUBWAY_BOX[2] || z > SUBWAY_BOX[3]) return 1e9;
    double along; const double d = subway_near(x, z, along);
    return along >= SUBWAY_A1 && along <= SUBWAY_BRIDGES ? d : 1e9;
}
// how near the segment a-b comes to the segment c-d
static double seg_seg(double ax, double az, double bx, double bz, double cx, double cz, double dx, double dz) {
    auto pt = [](double px, double pz, double ax, double az, double bx, double bz) {
        const double ux = bx - ax, uz = bz - az, l2 = ux * ux + uz * uz, t = l2 > 1e-12 ? m_clamp(((px - ax) * ux + (pz - az) * uz) / l2, 0, 1) : 0;
        const double ex = ax + ux * t - px, ez = az + uz * t - pz; return ex * ex + ez * ez;
    };
    const double d1 = (bx - ax) * (cz - az) - (bz - az) * (cx - ax), d2 = (bx - ax) * (dz - az) - (bz - az) * (dx - ax);
    const double d3 = (dx - cx) * (az - cz) - (dz - cz) * (ax - cx), d4 = (dx - cx) * (bz - cz) - (dz - cz) * (bx - cx);
    if (((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0))) return 0;
    return m_sqrt(m_min(m_min(pt(ax, az, cx, cz, dx, dz), pt(bx, bz, cx, cz, dx, dz)), m_min(pt(cx, cz, ax, az, bx, bz), pt(dx, dz, ax, az, bx, bz))));
}
// does the triangle of ground (three nodes) come within SUBWAY_HALF of the street's line?
static bool subway_touches(const double* T) {
    for (int k = 0; k + 1 < SUBWAY_N; k++) {
        const double* a = SUBWAY_LINE[k]; const double* b = SUBWAY_LINE[k + 1];
        for (int e = 0; e < 3; e++) if (seg_seg(T[e * 2], T[e * 2 + 1], T[(e + 1) % 3 * 2], T[(e + 1) % 3 * 2 + 1], a[0], a[1], b[0], b[1]) < SUBWAY_HALF) return true;
        // (the line's point inside the triangle: its edges all further off than the half width, in a triangle 25 m across, cannot be)
    }
    return false;
}
int subway_node(const RouteData& rd, double x, double z, int stored) {
    // (asked for every node of every query of the ground there: each node's answer is worked out once for every line that is asked of, the line in use and those whose own strips are seen from it)
    struct Caps { const RouteData* rd; int gen, I0, J0, NI, NJ; short* cap; }; static Caps KEPT[4]; static int next = 0;      // cap: the level a node is held down to, decimetres above gbase (32767: left alone)
    Caps* K = KEPT; while (K < KEPT + 4 && (K->rd != &rd || K->gen != LINE_GEN)) K++;
    if (K == KEPT + 4) { K = KEPT + next; next = (next + 1) & 3; K->rd = nullptr; }
    int &I0 = K->I0, &J0 = K->J0, &NI = K->NI, &NJ = K->NJ; short*& CAP = K->cap;
    if (K->rd != &rd) {
        K->rd = &rd; K->gen = LINE_GEN;
        I0 = (int)m_floor((SUBWAY_BOX[0] - rd.gx0) / rd.gstep); J0 = (int)m_floor((SUBWAY_BOX[1] - rd.gz0) / rd.gstep);
        NI = (int)m_floor((SUBWAY_BOX[2] - rd.gx0) / rd.gstep) - I0 + 2; NJ = (int)m_floor((SUBWAY_BOX[3] - rd.gz0) / rd.gstep) - J0 + 2;
        if (!CAP) CAP = (short*)el_alloc(sizeof(short) * 64 * 64);
        if (NI > 64) NI = 64;
        if (NJ > 64) NJ = 64;
        const double g = rd.gstep;
        for (int j = 0; j < NJ; j++)
            for (int i = 0; i < NI; i++) {
                const double nx = rd.gx0 + (I0 + i) * g, nz = rd.gz0 + (J0 + j) * g;
                short& c = CAP[j * 64 + i]; c = 32767;
                double along; subway_near(nx, nz, along);
                if (along < 0) continue;
                double s, lat; route_locate(rd, nx, nz, s, lat);
                if (s >= 0 && s <= route_length(rd) && m_abs(lat) < SUBWAY_KEEP) continue;
                // the six triangles that meet at a node (each cell is cut from its low corner to its high one, as grid_height has it)
                const double T[6][6] = {{nx, nz, nx + g, nz, nx + g, nz + g}, {nx, nz, nx + g, nz + g, nx, nz + g}, {nx, nz, nx, nz + g, nx - g, nz},
                                        {nx, nz, nx - g, nz, nx - g, nz - g}, {nx, nz, nx - g, nz - g, nx, nz - g}, {nx, nz, nx, nz - g, nx + g, nz}};
                bool touch = false;
                for (int t = 0; t < 6 && !touch; t++) touch = subway_touches(T[t]);
                if (touch) c = (short)m_floor((subway_level(along) - rd.gbase) * 10 + 0.5);
            }
    }
    const int i = (int)m_floor((x - rd.gx0) / rd.gstep + 0.5) - I0, j = (int)m_floor((z - rd.gz0) / rd.gstep + 0.5) - J0;
    if (i < 0 || j < 0 || i >= NI || j >= NJ) return stored;
    const int c = CAP[j * 64 + i];
    return c < stored ? c : stored;
}

// ---- the Chicago & North Western's bank by Ravenswood Avenue and the streets dug under it (cnw_bank.h) ----
// A node by the bank is the land at its foot: level across from the one side to the other within BANK_IN of the middle line, and by BANK_OUT the net's own again (over the river it is that all the way). And about a street
// under it a node goes down with the street, never up: whole within BANK_SIDE of the houses' line, so that every triangle the street lies on goes down with it, and as it was BANK_EASE farther on.
const double BANK_BOX[4] = {-330.0, 60.0, 720.0, 11780.0};
const double BANK_IN = 24.0, BANK_OUT = 44.0, BANK_SIDE = 16.0, BANK_EASE = 26.0;
// the nearest place of a bank's middle line: how far off (a square), which side of it (eastward), and the land there
struct BankNear { double d2, lat, land; bool wet; };
static BankNear bank_near(int bank, double x, double z) {
    BankNear o = {1e18, 0, 0, false}; const int first = CNW_BANKS[bank][0], end = first + CNW_BANKS[bank][1];
    for (int i = first; i + 1 < end;) {
        const BankAt& a = CNW_BANK[i]; const BankAt& b = CNW_BANK[i + 1]; const double ax = x - a.x, az = z - a.z, far = ax * ax + az * az;
        if (far > 240.0 * 240.0) { i += (int)((m_sqrt(far) - 200.0) / BANK_STEP); continue; }      // (on by as many places as it lies off)
        const double dx = b.x - a.x, dz = b.z - a.z, u = m_clamp((ax * dx + az * dz) / (dx * dx + dz * dz), 0, 1), ex = ax - dx * u, ez = az - dz * u, d = ex * ex + ez * ez; i++;
        if (d >= o.d2) continue;
        o.d2 = d; o.wet = a.west == BANK_WET || a.east == BANK_WET || b.west == BANK_WET || b.east == BANK_WET; o.lat = ex * dz - ez * dx >= 0 ? m_sqrt(d) : -m_sqrt(d);
        const double w = a.west + (b.west - a.west) * u, e = a.east + (b.east - a.east) * u; o.land = BANK_BASE + 0.01 * (w + (e - w) * m_clamp((o.lat + BANK_IN) / (2 * BANK_IN), 0, 1));
    }
    return o;
}
double bank_off(double x, double z) {
    double best = 1e18; if (x < BANK_BOX[0] || z < BANK_BOX[1] || x > BANK_BOX[2] || z > BANK_BOX[3]) return 1e9;
    for (int k = 0; k < NCNW_BANKS; k++) best = m_min(best, bank_near(k, x, z).d2);
    return m_sqrt(best);
}
BankOver bank_over(const RouteData& rd, double first, double bay) {
    const double TRACKS = 4.5, CLEAR = 6.7;                      // off the middle line: over one of the tracks; a column 2.6 m and more from the middle of the outermost
    auto off = [&](double s, double lat) { const Frame f = route_frame(rd, s); const V3 p = f.p + f.r * lat; return bank_off(p.x, p.z); };
    auto stands = [&](double s) { return off(s, 1.7) > CLEAR && off(s, route_southbound(rd, s) - 1.7) > CLEAR; };
    for (int i = 0; i < rd.nspans; i++) {
        const RouteSpan& sp = rd.spans[i]; if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 < 150) continue;      // (a long steel structure on bents)
        for (double s = sp.s0; s < sp.s1; s += 4) {
            if (off(s, 0) > TRACKS) continue;
            double a = first + bay * m_floor((s - first) / bay), b = a + bay; while (a > sp.s0 && !stands(a)) a -= bay; while (b < sp.s1 && !stands(b)) b += bay;
            return BankOver{a, b};
        }
    }
    return BankOver{0, 0};
}
static double bank_level(double x, double z, double h) {
    auto ease = [](double u) { u = m_clamp(u, 0, 1); return u * u * (3 - 2 * u); };
    for (int k = 0; k < NCNW_BANKS; k++) { const BankNear n = bank_near(k, x, z); if (!n.wet && n.d2 < BANK_OUT * BANK_OUT) h += (n.land - h) * (1 - ease((m_abs(n.lat) - BANK_IN) / (BANK_OUT - BANK_IN))); }
    for (int i = 0; i < NCNW_DIPS; i++) {
        const BankDip& s = CNW_DIPS[i]; if (s.z - z > 130) break; if (z - s.z > 130 || h <= s.floor) continue;
        const double a = (x - s.x) * s.ux + (z - s.z) * s.uz, b = m_abs((x - s.x) * s.uz - (z - s.z) * s.ux); const unsigned char* o = s.out + (a < 0 ? 0 : 2);
        h += (s.floor - h) * (1 - ease((m_abs(a) - o[0]) / (o[1] - o[0]))) * (1 - ease((b - s.half - BANK_SIDE) / BANK_EASE));
    }
    return h;
}
int bank_node(const RouteData& rd, double x, double z, int stored) {
    // (asked for the four corners of every query of the ground there: a node's answer is kept, by the node and what the net has there)
    struct Kept { float x, z, base; int stored, out; }; static Kept K[2048]; const int ix = (int)m_floor(x + 0.5), iz = (int)m_floor(z + 0.5); Kept& k = K[((unsigned)(ix / 5) * 73u + (unsigned)(iz / 5) * 199u) & 2047u];
    if (k.x == (float)x && k.z == (float)z && k.stored == stored && k.base == (float)rd.gbase && k.out) return k.out - 100000;
    const double h = rd.gbase + stored * 0.1, y = bank_level(x, z, h); const int out = y == h ? stored : (int)m_floor((y - rd.gbase) * 10 + 0.5);
    k = Kept{(float)x, (float)z, (float)rd.gbase, stored, out + 100000}; return out;
}

const FarCity* FAR_CITY[NFAR_CITY] = {&FAR_RAVENSWOOD, &FAR_BENDS, &LAKEFRONT};      // (the first before the second: its net has the other's levels where the two lie over one another, but for Riverview's)
bool far_ground_at(double x, double z, double& level, bool over) {
    for (const FarCity* c : FAR_CITY) {
        if (!c || c->ground.nx < 2 || (over && !c->ground.over)) continue;
        const FarGround& G = c->ground; double fx = (x - G.x0) / G.step; const double fz = (z - G.z0) / G.step; if (G.over && fx > G.nx - 1) fx = G.nx - 1;
        if (fx < 0 || fz < 0 || fx > G.nx - 1 || fz > G.nz - 1) continue;
        const int i = fx > G.nx - 1.001 ? G.nx - 2 : (int)fx, j = fz > G.nz - 1.001 ? G.nz - 2 : (int)fz; const double u = fx - i, v = fz - j; const short* q = G.level + j * G.nx + i;
        if (G.over && !(q[0] && q[1] && q[G.nx] && q[G.nx + 1])) { const short n = q[(u >= 0.5) + (v >= 0.5) * G.nx]; if (!n || !over) continue; level = n * 0.1; return true; }      // (at the net's rim: a node's own level, or the route's)
        level = ((q[0] * (1 - u) + q[1] * u) * (1 - v) + (q[G.nx] * (1 - u) + q[G.nx + 1] * u) * v) * 0.1;
        return true;
    }
    return false;
}
int far_ground_node(const RouteData& rd, double x, double z, int stored, bool over) { double y; return far_ground_at(x, z, y, over) ? (int)m_floor((y - rd.gbase) * 10 + 0.5) : stored; }
bool far_ground_own(double x, double z) { double y; return x >= FAR_EAST[0] && z >= FAR_EAST[1] && z <= FAR_EAST[2] && far_ground_at(x, z, y, true); }
int far_cover(double x, double z) {
    for (const FarCity* c : FAR_CITY) {
        if (!c || !c->ground.cover) continue;
        const FarGround& G = c->ground; const int i = (int)m_floor((x - G.x0) / G.step + 0.5), j = (int)m_floor((z - G.z0) / G.step + 0.5);
        // (past the net's rim the plain's colour goes on where the rim has it: the outermost tiles of the Ravenswood's ground reach over it, and until 0.3.56 two strips of them stood out in grass green)
        if (i < 0 || j < 0 || i >= G.nx || j >= G.nz) { const int a = i < 0 ? 0 : i >= G.nx ? G.nx - 1 : i, b = j < 0 ? 0 : j >= G.nz ? G.nz - 1 : j; if (m_max(m_abs(a - i), m_abs(b - j)) * G.step < 600 && G.cover[b * G.nx + a] == FAR_PLAIN_LAND) return FAR_PLAIN_LAND; continue; }
        if (!G.cover[j * G.nx + i]) continue;
        bool in = false; for (int a = 0, b = G.ntown - 1; a < G.ntown; b = a++) { const float *p = G.town + a * 2, *q = G.town + b * 2; if ((p[1] > z) != (q[1] > z) && x < p[0] + (z - p[1]) * (q[0] - p[0]) / (q[1] - p[1])) in = !in; }
        return in ? 0 : G.cover[j * G.nx + i];
    }
    return 0;
}

double far_town_off(double x, double z) {
    double d2 = 1e18;
    for (const FarCity* c : FAR_CITY) for (int n = c ? c->ground.ntown : 0, a = 0, b = n - 1; a < n; b = a++) {
        const float *p = c->ground.town + b * 2, *q = c->ground.town + a * 2; const double ex = q[0] - p[0], ez = q[1] - p[1], l2 = ex * ex + ez * ez, u = l2 > 0 ? m_clamp(((x - p[0]) * ex + (z - p[1]) * ez) / l2, 0, 1) : 0, dx = p[0] + ex * u - x, dz = p[1] + ez * u - z; d2 = m_min(d2, dx * dx + dz * dz);
    }
    return d2 < 1e17 ? m_sqrt(d2) : 1e9;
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

const double STRIDE_LONG = 1.02;      // (route.h)
void route_locate(const RouteData& rd, double x, double z, double& s, double& lat) {
    // The nearest of every fourth point, and then of the pieces of the line beside it. Asked millions of times as the world is built, of a line 30,000 points long. Two ways to it (2 January 2027):
    //   - in strides along the line: where a point lies D off, none within D - d of it along the line can lie nearer than d, and all those are stepped over. d is at first how far the last answer lies from here, which was mostly asked near by.
    //   - where the place is asked among many (the second time in a 48 m cell of ground) what may be the answer anywhere in the cell is kept with it: of every fourth point those that lie no farther from the cell's middle than the nearest of them
    //     does and twice the cell's half-diagonal, 34 m, more: a few runs along the line, 20 to 30 points near the track.
    // And the last place asked of each route is remembered, since one asks for its height, its colour and what grows there in turn. (Until 0.3.58 a cell kept every 64th point that could lie near, and every fourth point 160 m round each of
    // them was asked: 130 places a question, and a thousand inside the Loop, where the line comes round on itself.)
    const int NR = 4, NRUN = 6, TAB = 16384; const double CELL = 48.0, HD = 34.0;
    struct Cell { int cx, cz; short n, of; int a[NRUN], b[NRUN]; };      // of: which route it was asked of (the line in use's, or that of another line that is seen from it: each keeps its cells while the other is asked); n: the runs; 0: asked once, none worked out yet; -1: too many to keep: in strides; -2: of no place yet
    static Cell tab[TAB]; static const RouteData* tabFor[NR]; static int tabs = 0, tabGen = -1; static struct { bool has; int i; double x, z, s, lat; } last[NR];
    int of = 0; while (of < tabs && tabFor[of] != &rd) of++;
    if (tabGen != LINE_GEN || (of == tabs && tabs == NR)) { for (int i = 0; i < TAB; i++) tab[i].n = -2; tabs = of = 0; tabGen = LINE_GEN; }
    if (of == tabs) { last[tabs].has = false; last[tabs].i = 0; tabFor[tabs++] = &rd; }
    if (last[of].has && last[of].x == x && last[of].z == z) { s = last[of].s; lat = last[of].lat; return; }
    auto stride = [&](double D, double d) { const double k = (D - d) / (rd.step * STRIDE_LONG); return k > 4 ? (int)k & ~3 : 4; };
    int cx = (int)m_floor(x / CELL), cz = (int)m_floor(z / CELL); int best = last[of].i; double bd = 1e30; auto ask = [&](int i) { const double ex = rd.pts[i * 3] - x, ez = rd.pts[i * 3 + 2] - z, d = ex * ex + ez * ez; if (d < bd) { bd = d; best = i; } return d; };
    Cell& ce = tab[((unsigned)(cx * 73856093) ^ (unsigned)(cz * 19349663) ^ (unsigned)(of * 5923)) & (TAB - 1)]; const bool again = ce.n != -2 && ce.cx == cx && ce.cz == cz && ce.of == of;
    if (again && ce.n == 0) {
        const double mx = (cx + 0.5) * CELL, mz = (cz + 0.5) * CELL; auto off = [&](int i) { const double dx = rd.pts[i * 3] - mx, dz = rd.pts[i * 3 + 2] - mz; return m_sqrt(dx * dx + dz * dz); }; double near = off(best);
        for (int i = 0; i < rd.n;) { const double D = off(i); near = m_min(near, D); i += stride(D, near); }
        near += 2 * HD; int at = -99;
        for (int i = 0; i < rd.n;) {
            const double D = off(i); if (D > near) { i += stride(D, near); continue; }
            if (i != at + 4) { if (ce.n == NRUN) { ce.n = -1; break; } ce.a[ce.n++] = i; }
            ce.b[ce.n - 1] = at = i; i += 4;
        }
    } else if (!again) { ce.cx = cx; ce.cz = cz; ce.of = (short)of; ce.n = 0; }
    if (again && ce.n > 0) for (int k = 0; k < ce.n; k++) for (int i = ce.a[k]; i <= ce.b[k]; i += 4) ask(i);
    else { double near = m_sqrt(ask(best)); bd = 1e30; for (int i = 0; i < rd.n;) { const double D = m_sqrt(ask(i)); near = m_min(near, D); i += stride(D, near); } }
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
    last[of] = {true, best, x, z, s, lat};
}
double track_off(const TrackPart& T, double x, double z, double& s) {
    const double* p = T.rd->pts + T.first * 3; double best = 1e30; int at = 0;
    for (int i = 0; i < T.n; i += 8) { const double dx = p[i * 3] - x, dz = p[i * 3 + 2] - z, d = dx * dx + dz * dz; if (d < best) { best = d; at = i; } }
    s = T.s0 + at * T.rd->step; return m_sqrt(best);
}
