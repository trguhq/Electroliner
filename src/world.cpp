#include "world.h"

struct ProfPt { double x, y; Col c; };

// Sweep a cross-section along the track. Profile points run left to right across
// the top, so each segment's normal faces up/outward. mode: 0 everywhere,
// 1 skip bridges, 2 bridges only.
static void sweep(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, double s1, double step,
                  double lat, const ProfPt* p, int n, bool blend, double noise, int mode) {
    int steps = (int)((s1 - s0) / step + 0.5);
    for (int k = 0; k + 1 < n; k++) {
        double dx = p[k + 1].x - p[k].x, dy = p[k + 1].y - p[k].y;
        u32 prev = 0; bool havePrev = false;
        for (int j = 0; j <= steps; j++) {
            double s = s0 + j * step;
            Frame f = route_frame(rd, s);
            V3 nrm = normalize(f.r * -dy + f.u * dx);
            int sj = (int)m_floor(s / step + 0.5);
            double k0 = 1 + noise * (hash2(sj, k * 7 + (int)(lat * 10)) - 0.5);
            double k1 = 1 + noise * (hash2(sj, k * 7 + 3 + (int)(lat * 10)) - 0.5);
            u32 a = mb.vert(f.p + f.r * (lat + p[k].x) + f.u * p[k].y - anchor, nrm, scale(p[k].c, k0));
            mb.vert(f.p + f.r * (lat + p[k + 1].x) + f.u * p[k + 1].y - anchor, nrm, scale(p[k + 1].c, k1));
            if (havePrev) {
                bool onBridge = route_bridge_weight(rd, s - step * 0.5, 0) > 0;
                if (mode == 0 || (mode == 1 && !onBridge) || (mode == 2 && onBridge)) {
                    mb.tri(prev, prev + 1, a + 1, blend);
                    mb.tri(prev, a + 1, a, blend);
                }
            }
            prev = a; havePrev = true;
        }
    }
}

const double FORM_L = -TRACK_SPACING - 2.7, FORM_R = 2.7;   // formation edges
const double FORM_DROP = 0.55;                              // top of rail down to formation
const double RAIL_H = 0.17, TIE_H = 0.18;

// The strip of detailed ground that follows the track. Columns across it: the wide
// grid's surface at the outer edges (so the two meet), surveyed offsets inside, and
// the formation under the tracks.
enum { COL_GRID = -3, COL_FORM_R = -2, COL_FORM_L = -1 };
static int strip_cols(const RouteData& rd, double* lat, int* src) {
    int half = rd.noffs / 2, c = 0;
    lat[c] = -STRIP_HALF; src[c++] = COL_GRID; lat[c] = -60; src[c++] = COL_GRID;
    for (int k = 0; k < half; k++) { lat[c] = rd.offs[k]; src[c++] = k; }
    lat[c] = FORM_L; src[c++] = COL_FORM_L; lat[c] = FORM_R; src[c++] = COL_FORM_R;
    for (int k = half; k < rd.noffs; k++) { lat[c] = rd.offs[k]; src[c++] = k; }
    lat[c] = 60; src[c++] = COL_GRID; lat[c] = STRIP_HALF; src[c++] = COL_GRID;
    return c;
}
// 0 on the embankment, rising to 1 over the first metres inside a railway bridge:
// the ground under the track falls away only behind the abutment's face
const double ABUT = 6.0;
static double under_bridge(const RouteData& rd, double s) {
    double w = 0;
    for (int i = 0; i < rd.nspans; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE || s <= sp.s0 || s >= sp.s1) continue;
        w = m_max(w, m_clamp(m_min(s - sp.s0, sp.s1 - s) / ABUT, 0, 1));
    }
    return w;
}
static double strip_col_height(const RouteData& rd, const Frame& f, double s, double lat, int src) {
    if (src == COL_GRID) { V3 p = f.p + f.r * lat; return grid_height(rd, p.x, p.z) + 0.12; }
    if (src >= 0) return route_ground(rd, s, src);
    int half = rd.noffs / 2;
    double gl = route_ground(rd, s, half - 1), gr = route_ground(rd, s, half), w = under_bridge(rd, s);
    double t = (lat - rd.offs[half - 1]) / (rd.offs[half] - rd.offs[half - 1]);
    return (f.p.y - FORM_DROP) * (1 - w) + (gl + (gr - gl) * t) * w;
}
static double strip_height(const RouteData& rd, double s, double lat) {
    double l[32]; int src[32];
    int n = strip_cols(rd, l, src);
    Frame f = route_frame(rd, s);
    for (int i = 0; i + 1 < n; i++)
        if (lat <= l[i + 1] || i == n - 2) {
            double a = strip_col_height(rd, f, s, l[i], src[i]), b = strip_col_height(rd, f, s, l[i + 1], src[i + 1]);
            return a + (b - a) * m_clamp((lat - l[i]) / (l[i + 1] - l[i]), 0, 1);
        }
    return f.p.y;
}
static double strip_end(const RouteData& rd) { return ((int)(route_length(rd) / SECTION_LEN) + 1) * SECTION_LEN; }

double world_ground(const RouteData& rd, double x, double z) {
    double s, lat;
    route_locate(rd, x, z, s, lat);
    if (s >= 0 && s <= strip_end(rd) && m_abs(lat) < STRIP_HALF) return strip_height(rd, s, lat);
    return grid_height(rd, x, z);
}

// lawn in the built-up east, drier open prairie west of the channel
static double prairie(double s) { double t = m_clamp((s - 3300) / 500, 0, 1); return t * t * (3 - 2 * t); }
static Col grass(double h, double h2, double steep, double dry) {
    double g = 0.85 + 0.2 * h + 0.15 * h2;
    dry *= 0.55 + 0.45 * h2;
    return rgb((0.30 + 0.16 * steep + 0.20 * dry) * g, (0.42 - 0.06 * steep + 0.03 * dry) * g, (0.19 + 0.05 * steep + 0.03 * dry) * g);
}

struct RoadCut;
static double cut_ground(const Vec<RoadCut>& cuts, double x, double z, double y);
static void build_terrain(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, const Vec<RoadCut>& cuts) {
    const int NJ = (int)(SECTION_LEN / 10);
    double lat[32]; int src[32];
    const int NC = strip_cols(rd, lat, src);
    // one extra row each end so normals match across section joins
    V3* P = (V3*)el_alloc(sizeof(V3) * (usize)((NJ + 3) * NC));
    for (int j = -1; j <= NJ + 1; j++) {
        double s = s0 + j * 10.0;
        Frame f = route_frame(rd, s);
        for (int i = 0; i < NC; i++) {
            V3 p = f.p + f.r * lat[i];
            p.y = strip_col_height(rd, f, s, lat[i], src[i]);
            // streets are cut into the ground, except under the tracks and where the strip must meet the wide grid
            if (src[i] != COL_FORM_L && src[i] != COL_FORM_R && i != 0 && i != NC - 1) p.y = cut_ground(cuts, p.x, p.z, p.y);
            P[(j + 1) * NC + i] = p;
        }
    }
    u32 base = (u32)mb.v.n;
    for (int j = 0; j <= NJ; j++)
        for (int i = 0; i < NC; i++) {
            V3 p = P[(j + 1) * NC + i];
            V3 ds = P[(j + 2) * NC + i] - P[j * NC + i];
            V3 dl = P[(j + 1) * NC + (i < NC - 1 ? i + 1 : i)] - P[(j + 1) * NC + (i > 0 ? i - 1 : i)];
            V3 n = normalize(cross(dl, ds));
            if (n.y < 0) n = n * -1.0;
            int sj = (int)m_floor(s0 / 10 + 0.5) + j;
            double h = hash2(sj, i), h2 = hash2(sj / 4, i / 2 + 40);
            Col col = src[i] == COL_FORM_L || src[i] == COL_FORM_R ? rgb(0.40 + 0.05 * h, 0.37 + 0.05 * h, 0.33 + 0.04 * h)   // cinders
                                                                  : grass(h, h2, m_clamp((1 - n.y) * 6, 0, 1), prairie(s0 + j * 10.0));
            mb.vert(p - anchor, n, col);
        }
    for (int j = 0; j < NJ; j++)
        for (int i = 0; i < NC - 1; i++) {
            u32 a = base + (u32)(j * NC + i), b = a + 1, d = a + (u32)NC, e = d + 1;
            mb.tri(a, b, e); mb.tri(a, e, d);
        }
    el_free(P);
}

static void build_track(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, double lat, int seed) {
    double s1 = s0 + SECTION_LEN;
    Col bal = rgb(0.50, 0.48, 0.45), balLo = rgb(0.43, 0.41, 0.38);
    double top = -RAIL_H - 0.03;
    ProfPt ballast[] = {{-2.35, -FORM_DROP + 0.01, balLo}, {-1.5, top, bal}, {1.5, top, bal}, {2.35, -FORM_DROP + 0.01, balLo}};
    sweep(mb, rd, anchor, s0, s1, 5, lat, ballast, 4, false, 0.16, 1);
    // soft edges: ballast scattering out over the formation, and the dark stain between the rails
    Col ba = balLo, b0 = balLo; b0.a = 0; ba.a = 200;
    ProfPt featherL[] = {{-3.3, -FORM_DROP + 0.03, b0}, {-2.3, -FORM_DROP + 0.03, ba}};
    ProfPt featherR[] = {{2.3, -FORM_DROP + 0.03, ba}, {3.3, -FORM_DROP + 0.03, b0}};
    sweep(mb, rd, anchor, s0, s1, 5, lat, featherL, 2, true, 0, 1);
    sweep(mb, rd, anchor, s0, s1, 5, lat, featherR, 2, true, 0, 1);
    Col st = rgb(0.16, 0.13, 0.11, 0.45), st0 = st; st0.a = 0;
    ProfPt stain[] = {{-1.1, top + 0.02, st0}, {-0.45, top + 0.02, st}, {0.45, top + 0.02, st}, {1.1, top + 0.02, st0}};
    sweep(mb, rd, anchor, s0, s1, 5, lat, stain, 4, true, 0, 1);
    // bridge deck under this track
    Col steel = rgb(0.20, 0.21, 0.22), steelLo = rgb(0.14, 0.15, 0.16);
    ProfPt deck[] = {{-1.9, -1.9, steelLo}, {-1.9, -RAIL_H - TIE_H, steel}, {1.9, -RAIL_H - TIE_H, steel}, {1.9, -1.9, steelLo}};
    sweep(mb, rd, anchor, s0, s1, 5, lat, deck, 4, false, 0.05, 2);
    // rails
    Col head = rgb(0.62, 0.63, 0.66), web = rgb(0.33, 0.22, 0.16);
    for (int side = -1; side <= 1; side += 2) {
        double x = side * (1.435 / 2 + 0.035);
        ProfPt rail[] = {{x - 0.06, -RAIL_H, web}, {x - 0.035, 0, web}, {x - 0.035, 0, head}, {x + 0.035, 0, head}, {x + 0.035, 0, web}, {x + 0.06, -RAIL_H, web}};
        sweep(mb, rd, anchor, s0, s1, 5, lat, rail, 2, false, 0, 0);
        sweep(mb, rd, anchor, s0, s1, 5, lat, rail + 2, 2, false, 0, 0);
        sweep(mb, rd, anchor, s0, s1, 5, lat, rail + 4, 2, false, 0, 0);
    }
    // ties
    const double pitch = 0.55;
    int i0 = (int)m_floor(s0 / pitch) + 1, i1 = (int)m_floor(s1 / pitch);
    for (int i = i0; i <= i1; i++) {
        Frame f = route_frame(rd, i * pitch);
        double h = hash2(i, seed);
        Col c = rgb(0.25 + 0.08 * h, 0.19 + 0.06 * h, 0.14 + 0.04 * h);
        V3 o = f.p + f.r * lat - anchor + f.u * -RAIL_H;
        V3 l = f.r * 1.3, w = f.t * 0.115, d = f.u * -TIE_H;
        mb.quad(o - l - w, o + l - w, o + l + w, o - l + w, c);
        Col cs = scale(c, 0.8);
        mb.quad(o - l - w + d, o + l - w + d, o + l - w, o - l - w, cs);
        mb.quad(o + l + w + d, o - l + w + d, o - l + w, o + l + w, cs);
    }
}

// ---- roads ----
// Deck level of a street bridge over the track: clear of the trains, and no lower
// than the ground the street comes from on either side.
double world_over_level(const World& w, int i) {
    const RouteData& rd = *w.route;
    const SceneOver& o = w.scene->overs[i];
    V3 c = route_frame(rd, o.s).p;
    double a = grid_height(rd, c.x + o.ux * 60, c.z + o.uz * 60), b = grid_height(rd, c.x - o.ux * 60, c.z - o.uz * 60);
    return m_max(c.y + 5.4, (a + b) / 2 + 0.2);
}
// bring a street's own grade g up to the rails at a grade crossing, and up to the
// deck where it bridges the track
static double road_adjust(const World& w, double x, double z, double g) {
    const RouteData& rd = *w.route;
    for (int i = 0; i < w.scene->ncross; i++) {
        V3 c = route_frame(rd, w.scene->cross[i].s).p;
        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) > 40 * 40) continue;
        double s, lat;
        route_locate(rd, x, z, s, lat);
        double out = lat > FORM_R + 2 ? lat - FORM_R - 2 : lat < FORM_L - 2 ? FORM_L - 2 - lat : 0;
        double k = 1 - m_clamp(out / 16, 0, 1);
        k = k * k * (3 - 2 * k);
        g = g + (route_frame(rd, s).p.y - 0.13 - g) * k;
    }
    for (int i = 0; i < w.scene->novers; i++) {
        V3 c = route_frame(rd, w.scene->overs[i].s).p;
        double d = m_sqrt((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z));
        if (d > 75) continue;
        double k = 1 - m_clamp((d - 26) / 45, 0, 1);
        k = k * k * (3 - 2 * k);
        double deck = world_over_level(w, i);
        if (deck > g) g = g + (deck - g) * k;
    }
    return g;
}
double world_road_ground(const World& w, double x, double z) { return road_adjust(w, x, z, world_ground(*w.route, x, z)); }
static bool near_over(const World& w, double x, double z, double reach) {
    for (int i = 0; i < w.scene->novers; i++) {
        V3 c = route_frame(*w.route, w.scene->overs[i].s).p;
        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) < reach * reach) return true;
    }
    return false;
}
// A strip laid along points p. drop[i] > 0 closes the sides down that far below the
// surface (a bridge's fascia, or the bank of a ramp); parapet adds a wall above.
static void ribbon(MeshBuilder& mb, const V3* p, int n, double width, double lift, Col c, V3 anchor, const double* drop, bool parapet, Col sidec) {
    u32 prev = 0; V3 pl = {}, pr = {};
    for (int i = 0; i < n; i++) {
        V3 d = p[i < n - 1 ? i + 1 : i] - p[i > 0 ? i - 1 : i]; d.y = 0;
        V3 r = normalize(cross(d, V3{0, 1, 0}));
        V3 l = p[i] - r * (width / 2), rr = p[i] + r * (width / 2);
        l.y += lift; rr.y += lift;
        u32 a = mb.vert(l - anchor, V3{0, 1, 0}, c); mb.vert(rr - anchor, V3{0, 1, 0}, c);
        if (i) { mb.tri(prev, a, a + 1); mb.tri(prev, a + 1, prev + 1); }
        if (i && drop && (drop[i] > 0 || drop[i - 1] > 0)) {
            V3 up = {0, parapet ? 1.0 : 0.0, 0}, d0 = {0, -drop[i - 1], 0}, d1 = {0, -drop[i], 0};
            mb.quad(pl + d0 - anchor, l + d1 - anchor, l + up - anchor, pl + up - anchor, sidec);
            mb.quad(rr + d1 - anchor, pr + d0 - anchor, pr + up - anchor, rr + up - anchor, sidec);
            if (parapet) mb.quad(pl + d0 - anchor, pr + d0 - anchor, rr + d1 - anchor, l + d1 - anchor, scale(sidec, 0.6));
            if (m_abs(drop[i] - drop[i - 1]) > 1.0) {       // the depth steps: an abutment's face across the full width
                bool deepHere = drop[i] > drop[i - 1];
                V3 a0 = deepHere ? l : pl, a1 = deepHere ? rr : pr, top = {0, -m_min(drop[i], drop[i - 1]), 0}, bot = {0, -m_max(drop[i], drop[i - 1]), 0};
                mb.quad(a0 + bot - anchor, a1 + bot - anchor, a1 + top - anchor, a0 + top - anchor, scale(sidec, 0.9));
            }
        }
        prev = a; pl = l; pr = rr;
    }
}
const double STREET_ABUT_R = 6.4, STREET_ABUT_L = -TRACK_SPACING - 6.4;     // faces of a street bridge's abutments, clear of the platforms
// A street is graded: its height is the ground's, evened out along its length (the
// ends of each piece are held so pieces meet), then brought to rails or bridge deck.
// Fills pts (and drop: how far the sides must close down below the surface).
static bool road_points(const World& w, const SceneRoad& road, Vec<V3>& pts, Vec<double>& drop, bool& bridge, bool& overTrack) {
    const RouteData& rd = *w.route;
    const float* q = w.scene->rpts + road.first * 2;
    pts.n = 0; drop.n = 0;
    for (int i = 0; i + 1 < road.n; i++) {
        double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3];
        double len = m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
        int n = (int)(len / 5) + 1;
        for (int k = i ? 1 : 0; k <= n; k++) pts.push(V3{ax + (bx - ax) * k / n, 0, az + (bz - az) * k / n});
    }
    if (pts.n < 2) return false;
    V3 mid = pts[pts.n / 2];
    bridge = road.flags & ROAD_BRIDGE; overTrack = near_over(w, mid.x, mid.z, 80);
    for (int i = 0; i < pts.n; i++) pts[i].y = world_ground(rd, pts[i].x, pts[i].z);
    if (road.kind == ROAD_WATER) return true;
    if (bridge && !overTrack) {                         // any other bridge: level between the ground at its ends
        double h0 = pts[0].y, h1 = pts[pts.n - 1].y;
        for (int i = 0; i < pts.n; i++) { pts[i].y = h0 + (h1 - h0) * i / (pts.n - 1); drop.push(0.9); }
        return true;
    }
    for (int pass = 0; pass < 12; pass++) {             // even out the grade; ends stay put
        double prev = pts[0].y;
        for (int i = 1; i + 1 < pts.n; i++) { double cur = pts[i].y; pts[i].y = (prev + 2 * cur + pts[i + 1].y) / 4; prev = cur; }
    }
    for (int i = 0; i < pts.n; i++) {
        double g = world_ground(rd, pts[i].x, pts[i].z), ts, lat;
        // the ground is cut down to the street only near the track; further out the street must not sink below it
        route_locate(rd, pts[i].x, pts[i].z, ts, lat);
        double hold = ts < 0 || ts > strip_end(rd) ? 1 : m_clamp((m_abs(lat) - 40) / 20, 0, 1);
        if (g > pts[i].y) pts[i].y += (g - pts[i].y) * hold;
        pts[i].y = road_adjust(w, pts[i].x, pts[i].z, pts[i].y);
        double above = pts[i].y - g;
        // over the track the deck is open between the abutments and filled solid outside them
        bool open = bridge && overTrack && ts >= 0 && lat < STREET_ABUT_R && lat > STREET_ABUT_L;
        drop.push(open || (bridge && !overTrack) ? 0.9 : above > 0.3 ? above + 0.8 : 0);
    }
    return true;
}
// where the streets run near a section, for cutting the ground down to them
struct RoadCut { float x, z, y, reach; };
static void gather_cuts(const World& w, int idx, Vec<RoadCut>& cuts) {
    const SceneData& sc = *w.scene;
    Vec<V3> pts; Vec<double> drop;
    for (int k = idx - 1; k <= idx + 1; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            const SceneRoad& road = sc.roads[r];
            bool bridge, over;
            if (road.kind == ROAD_WATER || !road_points(w, road, pts, drop, bridge, over) || bridge) continue;
            for (int i = 0; i < pts.n; i++) cuts.push(RoadCut{(float)pts[i].x, (float)pts[i].z, (float)pts[i].y, road.width / 2 + 1.7f + 0.9f});
        }
    }
    pts.release(); drop.release();
}
// lower the ground at p to clear any street passing over or close beside it
static double cut_ground(const Vec<RoadCut>& cuts, double x, double z, double y) {
    for (int i = 0; i < cuts.n; i++) {
        const RoadCut& c = cuts[i];
        double dx = x - c.x, dz = z - c.z, d2 = dx * dx + dz * dz, r = c.reach + 16;
        if (d2 > r * r) continue;
        double d = m_sqrt(d2), k = 1 - m_clamp((d - c.reach - 9) / 7, 0, 1);    // level out to 9 m past the walk, then ease back up
        double target = c.y - 0.25;
        if (target < y) y = y + (target - y) * k;
    }
    return y;
}
static void build_roads(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene;
    if (idx >= sc.nsec) return;
    Vec<V3> pts; Vec<double> drop;
    for (int r = sc.roadSec[idx]; r < sc.roadSec[idx + 1]; r++) {
        const SceneRoad& road = sc.roads[r];
        bool bridge = false, overTrack = false;
        if (!road_points(w, road, pts, drop, bridge, overTrack)) continue;
        if (road.kind == ROAD_WATER) { ribbon(mb, pts.d, pts.n, road.width, 0.06, rgb(0.17, 0.27, 0.29), anchor, nullptr, false, Col{}); continue; }
        double h = hash2(r, 5);
        Col c = road.kind <= 1 ? rgb(0.47 + 0.04 * h, 0.46 + 0.04 * h, 0.44 + 0.04 * h) : rgb(0.36 + 0.05 * h, 0.36 + 0.05 * h, 0.36 + 0.05 * h);
        double full = road.width + (overTrack ? 3.6 : 0);                       // on a bridge and its ramps the walks ride on the same deck
        ribbon(mb, pts.d, pts.n, full, road.kind <= 1 ? 0.15 : 0.13, c, anchor, drop.d, bridge, bridge ? rgb(0.52, 0.51, 0.48) : rgb(0.34, 0.40, 0.22));
        if (!bridge && !overTrack)                      // sidewalks, on the street's own grade
            for (int side = -1; side <= 1; side += 2) {
                Vec<V3> sw;
                for (int i = 0; i < pts.n; i++) {
                    V3 d = pts[i < pts.n - 1 ? i + 1 : i] - pts[i > 0 ? i - 1 : i]; d.y = 0;
                    V3 p = pts[i] + normalize(cross(d, V3{0, 1, 0})) * (side * (road.width / 2 + 1.7));
                    sw.push(p);
                }
                ribbon(mb, sw.d, sw.n, 1.5, 0.16, rgb(0.62, 0.61, 0.58), anchor, drop.d, false, rgb(0.34, 0.40, 0.22));
                sw.release();
            }
    }
    pts.release(); drop.release();
}

// ---- parking lots ----
void lot_emit(MeshBuilder& mb, const World& w, const SceneLot& l, V3 anchor) {
    const RouteData& rd = *w.route;
    V3 u = {l.ux, 0, l.uz}, v = {-l.uz, 0, l.ux}, c = {l.x, 0, l.z};
    int nu = (int)(l.hl * 2 / 6) + 1, nv = (int)(l.hw * 2 / 6) + 1;
    Col gravel = rgb(0.45, 0.44, 0.41);
    u32 base = (u32)mb.v.n;
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) {
            V3 p = c + u * (-l.hl + 2 * l.hl * i / nu) + v * (-l.hw + 2 * l.hw * j / nv);
            p.y = world_ground(rd, p.x, p.z) + 0.10;
            mb.vert(p - anchor, V3{0, 1, 0}, scale(gravel, 0.92 + 0.16 * hash2(i + l.seed, j)));
        }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            u32 a = base + (u32)(j * (nu + 1) + i), b = a + 1, d = a + (u32)(nu + 1), e = d + 1;
            mb.tri(a, e, b); mb.tri(a, d, e);
        }
    // cars nose-in along one long edge, here and there
    int slots = (int)(l.hl * 2 / 2.9), placed = 0;
    for (int k = 0; k < slots && placed < l.ncars; k++) {
        if (hash2(l.seed, k) > (double)(l.ncars - placed) / (slots - k)) continue;
        V3 p = c + u * (-l.hl + 1.6 + k * 2.9) + v * (l.hw - 3.2);
        p.y = world_ground(rd, p.x, p.z) + 0.10;
        car_emit(mb, p - anchor, hash2(l.seed + 9, k) < 0.5 ? v : v * -1.0, (int)(hash2(l.seed + 3, k) * 5.99));
        placed++;
    }
}

// ---- trees ----
// A street elm: a trunk and a crown of faceted lumps, widest toward the top.
static void tree(MeshBuilder& mb, V3 base, double H, int seed) {
    Col bark = rgb(0.27, 0.22, 0.17);
    double tr = 0.16 + H * 0.012, th = H * 0.42;
    for (int k = 0; k < 5; k++) {
        double a0 = 2 * PI * k / 5, a1 = 2 * PI * (k + 1) / 5;
        V3 p0 = base + V3{tr * m_cos(a0), -0.3, tr * m_sin(a0)}, p1 = base + V3{tr * m_cos(a1), -0.3, tr * m_sin(a1)};
        V3 q0 = base + V3{tr * 0.6 * m_cos(a0), th, tr * 0.6 * m_sin(a0)}, q1 = base + V3{tr * 0.6 * m_cos(a1), th, tr * 0.6 * m_sin(a1)};
        mb.quad(p1, p0, q0, q1, scale(bark, 0.8 + 0.4 * hash2(seed, k)));
    }
    // icosahedron lumps
    const double t = 1.618;
    static const double iv[12][3] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    static const int it[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                  {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    int lumps = 2 + (seed & 1);
    double tone = 0.85 + 0.3 * hash2(seed, 77);
    for (int l = 0; l < lumps; l++) {
        double r = H * (0.30 - 0.04 * l), a = 2 * PI * hash2(seed, 20 + l);
        V3 c = base + V3{m_cos(a) * H * 0.13 * l, H * (0.64 + 0.07 * l), m_sin(a) * H * 0.13 * l};
        V3 p[12];
        for (int k = 0; k < 12; k++) {
            double j = 0.75 + 0.5 * hash2(seed + l * 13, k);
            p[k] = c + V3{iv[k][0] * 0.62, iv[k][1] * 0.50, iv[k][2] * 0.62} * (r * j * 0.78);
        }
        for (int k = 0; k < 20; k++) {
            V3 A = p[it[k][0]], B = p[it[k][1]], C = p[it[k][2]], n = normalize(cross(B - A, C - A));
            double sh = tone * (0.80 + 0.35 * hash2(seed + l, k + 40)) * (0.85 + 0.25 * n.y);
            Col col = rgb(0.20 * sh, 0.38 * sh, 0.15 * sh);
            u32 v = mb.vert(A, n, col); mb.vert(B, n, col); mb.vert(C, n, col);
            mb.tri(v, v + 1, v + 2);
        }
    }
}
static void build_trees(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene;
    if (idx >= sc.nsec) return;
    for (int i = sc.treeSec[idx]; i < sc.treeSec[idx + 1]; i++) {
        const SceneTree& t = sc.trees[i];
        tree(mb, V3{t.x, world_ground(*w.route, t.x, t.z), t.z} - anchor, t.size * 0.5, t.seed + i * 7);
    }
}

// ---- railway fixtures ----
static void post(MeshBuilder& mb, V3 base, double h, double w, Col c) {
    V3 a = base + V3{-w, 0, -w}, b = base + V3{w, 0, -w}, cc = base + V3{w, 0, w}, d = base + V3{-w, 0, w}, up = {0, h, 0};
    mb.quad(a, b, b + up, a + up, c); mb.quad(b, cc, cc + up, b + up, scale(c, 0.85)); mb.quad(cc, d, d + up, cc + up, c); mb.quad(d, a, a + up, d + up, scale(c, 0.85));
}
// a wire as two crossed strips, so it shows from any side
static void wire(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    V3 e = normalize(b - a), s = normalize(cross(e, V3{0, 1, 0})) * w, u = V3{0, w, 0};
    mb.quad(a - s, b - s, b + s, a + s, c); mb.quad(a - u, b - u, b + u, a + u, c);
}
static void beam(MeshBuilder& mb, V3 a, V3 b, double h, double w, Col c) {
    V3 e = normalize(b - a), s = normalize(cross(e, V3{0, 1, 0})) * w, u = V3{0, h, 0};
    mb.quad(a - s + u, b - s + u, b + s + u, a + s + u, c); mb.quad(a - s - u, a + s - u, b + s - u, b - s - u, scale(c, 0.6));
    mb.quad(a - s - u, b - s - u, b - s + u, a - s + u, scale(c, 0.85)); mb.quad(b + s - u, a + s - u, a + s + u, b + s + u, scale(c, 0.85));
}
static void build_fixtures(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
    double s1 = s0 + SECTION_LEN;
    Col steel = rgb(0.30, 0.32, 0.33), copper = rgb(0.24, 0.20, 0.16), wood = rgb(0.30, 0.24, 0.18), rust = rgb(0.36, 0.25, 0.19);
    if (s0 < THIRD_RAIL_END) {
        // third rail outside each track (CTA practice: uncovered, beside the running rail)
        for (int k = 0; k < 2; k++) {
            double x = k ? -1.02 : 1.02, lat = k ? -TRACK_SPACING : 0;
            ProfPt tr[] = {{x - 0.045, 0.03, rust}, {x - 0.045, 0.17, rust}, {x - 0.045, 0.17, rgb(0.55, 0.55, 0.57)}, {x + 0.045, 0.17, rgb(0.55, 0.55, 0.57)}, {x + 0.045, 0.17, rust}, {x + 0.045, 0.03, rust}};
            sweep(mb, rd, anchor, s0, s1, 5, lat, tr, 2, false, 0, 0); sweep(mb, rd, anchor, s0, s1, 5, lat, tr + 2, 2, false, 0, 0); sweep(mb, rd, anchor, s0, s1, 5, lat, tr + 4, 2, false, 0, 0);
        }
    } else {
        // overhead: a steel bridge across both tracks every 45 m, messenger and contact wire over each track
        const double span = 45, latR = 3.5, latL = -TRACK_SPACING - 3.5;
        for (int i = (int)m_floor(s0 / span) + 1; i * span <= s1; i++) {
            double s = i * span;
            Frame f = route_frame(rd, s);
            const double posts[2] = {latR, latL}, tracks[2] = {0.0, -TRACK_SPACING};
            for (double lat : posts) {
                V3 b = f.p + f.r * lat - anchor; b.y -= 0.8;
                post(mb, b, WIRE_HEIGHT + 2.2, 0.11, steel);
            }
            beam(mb, f.p + f.r * latL - anchor + V3{0, WIRE_HEIGHT + 1.15, 0}, f.p + f.r * latR - anchor + V3{0, WIRE_HEIGHT + 1.15, 0}, 0.12, 0.08, steel);
            if (s - span < s0 - 1e-6 && s0 > THIRD_RAIL_END) {}                 // wires from the bridge behind belong to this section too
            Frame g = route_frame(rd, s - span);
            if (s - span < THIRD_RAIL_END - 1) continue;
            for (double lat : tracks) {
                const int N = 6; V3 pm = {}, pc = {};
                for (int k = 0; k <= N; k++) {
                    double u = k / (double)N;
                    Frame h = route_frame(rd, s - span + span * u);
                    double sag = 4 * u * (1 - u);
                    V3 m = h.p + h.r * lat - anchor + V3{0, WIRE_HEIGHT + 1.0 - 0.75 * sag, 0}, c = h.p + h.r * lat - anchor + V3{0, WIRE_HEIGHT, 0};
                    if (k) { wire(mb, pm, m, 0.014, copper); wire(mb, pc, c, 0.016, copper); }
                    if (k && k < N) wire(mb, m, c, 0.008, copper);                // hanger
                    pm = m; pc = c;
                }
            }
            (void)g;
        }
    }
    // the pole line along the left of the right of way: two crossarms and their wires.
    // On a bridge the poles are bracketed to the girder.
    const double pspan = 40;
    auto poleAt = [&](double s, V3& base, V3& right) {
        Frame f = route_frame(rd, s);
        bool onBridge = route_bridge_weight(rd, s, 0) > 0;
        double lat = onBridge ? -TRACK_SPACING - 3.0 : -TRACK_SPACING - 9.5;
        base = f.p + f.r * lat; right = f.r;
        base.y = onBridge ? f.p.y - 1.0 : strip_height(rd, s, lat) - 0.5;
        return onBridge ? f.p.y + 8.0 - base.y : 9.0;
    };
    for (int i = (int)m_floor(s0 / pspan) + 1; i * pspan <= s1; i++) {
        V3 a, b, ra, rb;
        double ha = poleAt(i * pspan, a, ra), hb = poleAt((i - 1) * pspan, b, rb);
        post(mb, a - anchor, ha, 0.11, wood);
        for (int arm = 0; arm < 2; arm++) {
            double ya = ha - 0.9 - arm * 0.7, yb = hb - 0.9 - arm * 0.7;
            beam(mb, a - anchor + ra * -1.1 + V3{0, ya, 0}, a - anchor + ra * 1.1 + V3{0, ya, 0}, 0.05, 0.05, wood);
            for (int k = -2; k <= 2; k++) {
                if (!k) continue;
                V3 pa = a + ra * (k * 0.45) + V3{0, ya + 0.12, 0}, pb = b + rb * (k * 0.45) + V3{0, yb + 0.12, 0}, mid = (pa + pb) * 0.5 + V3{0, -0.35, 0};
                wire(mb, pb - anchor, mid - anchor, 0.010, rgb(0.15, 0.15, 0.16)); wire(mb, mid - anchor, pa - anchor, 0.010, rgb(0.15, 0.15, 0.16));
            }
        }
    }
    // railway bridges: plate girders outside and between the tracks, on concrete piers and abutments
    Col girder = rgb(0.16, 0.17, 0.18), conc = rgb(0.58, 0.57, 0.53);
    const double gx[3] = {2.3, -TRACK_SPACING / 2, -TRACK_SPACING - 2.3};
    for (int k = 0; k < 3; k++) {
        double top = k == 1 ? -0.35 : 1.1;
        ProfPt g[] = {{gx[k] - 0.13, -2.0, girder}, {gx[k] - 0.13, top, girder}, {gx[k] - 0.13, top, scale(girder, 1.3)}, {gx[k] + 0.13, top, scale(girder, 1.3)}, {gx[k] + 0.13, top, girder}, {gx[k] + 0.13, -2.0, girder}};
        sweep(mb, rd, anchor, s0, s1, 5, 0, g, 2, false, 0, 2); sweep(mb, rd, anchor, s0, s1, 5, 0, g + 2, 2, false, 0, 2); sweep(mb, rd, anchor, s0, s1, 5, 0, g + 4, 2, false, 0, 2);
    }
    for (int i = 0; i < rd.nspans; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE) continue;
        int n = (int)((sp.s1 - sp.s0) / 24) + 1;
        for (int k = 0; k <= n; k++) {
            bool endp = k == 0 || k == n;
            // abutments fill the first metres inside each end, where the ground falls away; piers between
            double half = endp ? ABUT / 2 + 0.6 : 0.6;
            double s = k == 0 ? sp.s0 + ABUT / 2 : k == n ? sp.s1 - ABUT / 2 : sp.s0 + (sp.s1 - sp.s0) * k / n;
            if (s <= s0 || s > s1) continue;
            Frame f = route_frame(rd, s);
            double y1 = f.p.y - (endp ? 0.5 : 2.0), y0 = m_min(m_min(route_ground(rd, s, rd.noffs / 2 - 1), route_ground(rd, s, rd.noffs / 2)), m_min(strip_height(rd, s, -TRACK_SPACING - 8), strip_height(rd, s, 8))) - 1.5;
            if (y0 > y1 - 0.5) y0 = y1 - 0.5;
            V3 c = f.p - anchor, l = f.r * (-TRACK_SPACING - (endp ? 4.2 : 3.0)), r = f.r * (endp ? 4.2 : 3.0), t = f.t * half;
            V3 q[4] = {c + l - t, c + r - t, c + r + t, c + l + t};
            for (int e = 0; e < 4; e++) {
                V3 a = q[e], b = q[(e + 1) % 4];
                a.y = b.y = y0 - anchor.y; V3 a1 = a, b1 = b; a1.y = b1.y = y1 - anchor.y;
                mb.quad(b, a, a1, b1, scale(conc, e & 1 ? 0.85 : 1.0));
            }
        }
    }
}

static void build_section(World& w, int idx) {
    const RouteData& rd = *w.route;
    Section& sec = w.sections[idx];
    double s0 = idx * SECTION_LEN;
    sec.anchor = route_frame(rd, s0).p;
    MeshBuilder mb;
    Vec<RoadCut> cuts;
    gather_cuts(w, idx, cuts);
    build_terrain(mb, rd, sec.anchor, s0, cuts);
    cuts.release();
    build_track(mb, rd, sec.anchor, s0, 0, 1);
    build_track(mb, rd, sec.anchor, s0, -TRACK_SPACING, 2);
    build_fixtures(mb, rd, sec.anchor, s0);
    build_roads(mb, w, idx, sec.anchor);
    build_trees(mb, w, idx, sec.anchor);
    const SceneData& sc = *w.scene;
    if (idx < sc.nsec) for (int l = sc.lotSec[idx]; l < sc.lotSec[idx + 1]; l++) lot_emit(mb, w, sc.lots[l], sec.anchor);
    if (idx < sc.nsec)
        for (int b = sc.bldSec[idx]; b < sc.bldSec[idx + 1]; b++)
            building_emit(mb, rd, sc.blds[b], sc.bpts + sc.blds[b].first * 2, sec.anchor, w.showConfidence);
    sec.mesh = mb.finish();
    sec.loaded = true;
    w.loadedCount++; w.buildsTotal++;
}

// ---- distant ground ----
static double tile_x(const World& w, int i) { return w.route->gx0 + i * TILE_CELLS * w.route->gstep; }
static double tile_z(const World& w, int j) { return w.route->gz0 + j * TILE_CELLS * w.route->gstep; }
static void build_tile(World& w, int ti, int tj) {
    const RouteData& rd = *w.route;
    Tile& t = w.tiles[tj * w.ntx + ti];
    const int N = TILE_CELLS + 1, i0 = ti * TILE_CELLS, j0 = tj * TILE_CELLS;
    t.anchor = {tile_x(w, ti), rd.gbase, tile_z(w, tj)};
    MeshBuilder mb;
    bool nearTrack[N * N];
    auto H = [&](int i, int j) {
        i = i < 0 ? 0 : i > rd.gnx - 1 ? rd.gnx - 1 : i; j = j < 0 ? 0 : j > rd.gnz - 1 ? rd.gnz - 1 : j;
        return rd.grid[j * rd.gnx + i] * 0.1;
    };
    double end = strip_end(rd);
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            int gi = i0 + i, gj = j0 + j;
            double x = rd.gx0 + gi * rd.gstep, z = rd.gz0 + gj * rd.gstep;
            V3 n = normalize(V3{H(gi - 1, gj) - H(gi + 1, gj), 2 * rd.gstep, H(gi, gj - 1) - H(gi, gj + 1)});
            double s, lat;
            route_locate(rd, x, z, s, lat);
            mb.vert(V3{x - t.anchor.x, H(gi, gj), z - t.anchor.z}, n, grass(hash2(gi, gj), hash2(gi / 3, gj / 3 + 9), m_clamp((1 - n.y) * 6, 0, 1), prairie(s)));
            bool nr = false;
            if (t.near) { nr = s >= 40 && s <= end - 40 && m_abs(lat) < 55; }      // the strip stops at the ends of the line
            nearTrack[j * N + i] = nr;
        }
    for (int j = 0; j < TILE_CELLS; j++)
        for (int i = 0; i < TILE_CELLS; i++) {
            if (i0 + i >= rd.gnx - 1 || j0 + j >= rd.gnz - 1) continue;
            int a = j * N + i, b = a + 1, d = a + N, e = d + 1;
            // the same diagonal as grid_height(); leave out what the track's own strip covers
            if (!nearTrack[a] && !nearTrack[b] && !nearTrack[e]) mb.tri((u32)a, (u32)e, (u32)b);
            if (!nearTrack[a] && !nearTrack[e] && !nearTrack[d]) mb.tri((u32)a, (u32)d, (u32)e);
        }
    t.mesh = mb.finish();
    t.loaded = true;
    w.tilesLoaded++;
}

void world_init(World& w, const RouteData& rd, const SceneData& sc) {
    w.route = &rd; w.scene = &sc;
    w.nsections = (int)(route_length(rd) / SECTION_LEN) + 1;   // the last one runs past the end
    w.sections = (Section*)el_alloc(sizeof(Section) * (usize)w.nsections);
    memset((void*)w.sections, 0, sizeof(Section) * (usize)w.nsections);
    w.ntx = (rd.gnx - 1 + TILE_CELLS - 1) / TILE_CELLS; w.ntz = (rd.gnz - 1 + TILE_CELLS - 1) / TILE_CELLS;
    w.tiles = (Tile*)el_alloc(sizeof(Tile) * (usize)(w.ntx * w.ntz));
    memset((void*)w.tiles, 0, sizeof(Tile) * (usize)(w.ntx * w.ntz));
    w.loadedCount = w.tilesLoaded = w.buildsTotal = 0;
    w.showConfidence = false;
}

void world_update(World& w, double s, int maxBuilds) {
    int builds = 0;
    for (int i = 0; i < w.nsections; i++) {
        double a = i * SECTION_LEN, b = a + SECTION_LEN;
        Section& sec = w.sections[i];
        bool want = b > s - LOAD_BEHIND && a < s + LOAD_AHEAD;
        bool keep = b > s - LOAD_BEHIND - KEEP_MARGIN && a < s + LOAD_AHEAD + KEEP_MARGIN;
        if (sec.loaded && !keep) { mesh_free(sec.mesh); sec.loaded = false; w.loadedCount--; }
        else if (!sec.loaded && want && (maxBuilds == 0 || builds < maxBuilds)) { build_section(w, i); builds++; }
    }
    // distant ground: tiles within reach of the track and within sight of the train
    V3 here = route_frame(*w.route, s).p;
    double size = TILE_CELLS * w.route->gstep;
    builds = 0;
    for (int tj = 0; tj < w.ntz; tj++)
        for (int ti = 0; ti < w.ntx; ti++) {
            Tile& t = w.tiles[tj * w.ntx + ti];
            double cx = tile_x(w, ti) + size / 2, cz = tile_z(w, tj) + size / 2;
            double d = m_sqrt((cx - here.x) * (cx - here.x) + (cz - here.z) * (cz - here.z));
            if (t.loaded && d > FAR_RADIUS + size) { mesh_free(t.mesh); t.loaded = false; w.tilesLoaded--; continue; }
            if (t.loaded || d > FAR_RADIUS || (maxBuilds && builds >= maxBuilds * 2)) continue;
            double ts, lat;
            route_locate(*w.route, cx, cz, ts, lat);
            V3 np = route_frame(*w.route, m_clamp(ts, 0, route_length(*w.route))).p;
            double dt = m_sqrt((cx - np.x) * (cx - np.x) + (cz - np.z) * (cz - np.z));
            if (dt > FAR_REACH + size * 0.71) continue;
            t.near = dt < size * 0.71 + 60;
            build_tile(w, ti, tj); builds++;
        }
}

void world_reload(World& w) {
    for (int i = 0; i < w.nsections; i++)
        if (w.sections[i].loaded) { mesh_free(w.sections[i].mesh); w.sections[i].loaded = false; w.loadedCount--; }
}

void world_free(World& w) {
    world_reload(w);
    for (int i = 0; i < w.ntx * w.ntz; i++)
        if (w.tiles[i].loaded) mesh_free(w.tiles[i].mesh);
    el_free(w.sections); el_free(w.tiles);
    w.sections = nullptr; w.tiles = nullptr; w.nsections = w.loadedCount = w.tilesLoaded = 0;
}
