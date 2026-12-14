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
static double strip_col_height(const RouteData& rd, const Frame& f, double s, double lat, int src) {
    if (src == COL_GRID) { V3 p = f.p + f.r * lat; return grid_height(rd, p.x, p.z) + 0.12; }
    if (src >= 0) return route_ground(rd, s, src);
    int half = rd.noffs / 2;
    double gl = route_ground(rd, s, half - 1), gr = route_ground(rd, s, half), w = route_bridge_weight(rd, s, 10);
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

static Col grass(double h, double h2, double steep) {
    double g = 0.85 + 0.2 * h + 0.15 * h2;
    return rgb((0.30 + 0.16 * steep) * g, (0.42 - 0.06 * steep) * g, (0.19 + 0.05 * steep) * g);
}

static void build_terrain(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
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
                                                                  : grass(h, h2, m_clamp((1 - n.y) * 6, 0, 1));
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
// Ground under a road: at a grade crossing the road is brought up to the rails.
static double road_ground(const World& w, double x, double z) {
    const RouteData& rd = *w.route;
    double g = world_ground(rd, x, z);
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
    return g;
}
static void ribbon(MeshBuilder& mb, const V3* p, int n, double off, double width, double lift, Col c, V3 anchor, double fascia) {
    u32 prev = 0;
    for (int i = 0; i < n; i++) {
        V3 d = p[i < n - 1 ? i + 1 : i] - p[i > 0 ? i - 1 : i]; d.y = 0;
        V3 r = normalize(cross(d, V3{0, 1, 0}));
        V3 l = p[i] + r * (off - width / 2), rr = p[i] + r * (off + width / 2);
        l.y += lift; rr.y += lift;
        u32 a = mb.vert(l - anchor, V3{0, 1, 0}, c); mb.vert(rr - anchor, V3{0, 1, 0}, c);
        if (i) { mb.tri(prev, a, a + 1); mb.tri(prev, a + 1, prev + 1); }
        prev = a;
        if (fascia > 0 && i) {                          // bridge sides and underside
            V3 q = p[i - 1], dq = p[i] - q;
            V3 l0 = q + r * (off - width / 2), r0 = q + r * (off + width / 2), l1 = l0 + dq, r1 = r0 + dq;
            V3 up = {0, 1.0, 0}, dn = {0, -fascia, 0};
            Col cc = rgb(0.52, 0.51, 0.48);
            mb.quad(l0 + dn - anchor, l1 + dn - anchor, l1 + up - anchor, l0 + up - anchor, cc);
            mb.quad(r1 + dn - anchor, r0 + dn - anchor, r0 + up - anchor, r1 + up - anchor, cc);
            mb.quad(l0 + dn - anchor, r0 + dn - anchor, r1 + dn - anchor, l1 + dn - anchor, scale(cc, 0.6));
        }
    }
}
static void build_roads(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene;
    if (idx >= sc.nsec) return;
    Vec<V3> pts;
    for (int r = sc.roadSec[idx]; r < sc.roadSec[idx + 1]; r++) {
        const SceneRoad& road = sc.roads[r];
        const float* q = sc.rpts + road.first * 2;
        pts.n = 0;
        for (int i = 0; i + 1 < road.n; i++) {
            double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3];
            double len = m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
            int n = (int)(len / 5) + 1;
            for (int k = i ? 1 : 0; k <= n; k++) pts.push(V3{ax + (bx - ax) * k / n, 0, az + (bz - az) * k / n});
        }
        if (pts.n < 2) continue;
        bool bridge = road.flags & ROAD_BRIDGE;
        if (bridge) {                                   // a level deck between the ground at its two ends
            double h0 = world_ground(*w.route, pts[0].x, pts[0].z), h1 = world_ground(*w.route, pts[pts.n - 1].x, pts[pts.n - 1].z);
            for (int i = 0; i < pts.n; i++) pts[i].y = h0 + (h1 - h0) * i / (pts.n - 1);
        } else
            for (int i = 0; i < pts.n; i++) pts[i].y = road_ground(w, pts[i].x, pts[i].z);
        double h = hash2(r, 5);
        Col c = road.kind <= 1 ? rgb(0.47 + 0.04 * h, 0.46 + 0.04 * h, 0.44 + 0.04 * h) : rgb(0.36 + 0.05 * h, 0.36 + 0.05 * h, 0.36 + 0.05 * h);
        ribbon(mb, pts.d, pts.n, 0, road.width, road.kind <= 1 ? 0.15 : 0.13, c, anchor, bridge ? 0.9 : 0);
        if (!bridge)                                    // sidewalks
            for (int side = -1; side <= 1; side += 2) {
                Vec<V3> sw;
                for (int i = 0; i < pts.n; i++) {
                    V3 d = pts[i < pts.n - 1 ? i + 1 : i] - pts[i > 0 ? i - 1 : i]; d.y = 0;
                    V3 p = pts[i] + normalize(cross(d, V3{0, 1, 0})) * (side * (road.width / 2 + 1.7));
                    p.y = road_ground(w, p.x, p.z);
                    sw.push(p);
                }
                ribbon(mb, sw.d, sw.n, 0, 1.5, 0.11, rgb(0.62, 0.61, 0.58), anchor, 0);
                sw.release();
            }
    }
    pts.release();
}

static void build_section(World& w, int idx) {
    const RouteData& rd = *w.route;
    Section& sec = w.sections[idx];
    double s0 = idx * SECTION_LEN;
    sec.anchor = route_frame(rd, s0).p;
    MeshBuilder mb;
    build_terrain(mb, rd, sec.anchor, s0);
    build_track(mb, rd, sec.anchor, s0, 0, 1);
    build_track(mb, rd, sec.anchor, s0, -TRACK_SPACING, 2);
    build_roads(mb, w, idx, sec.anchor);
    const SceneData& sc = *w.scene;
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
            mb.vert(V3{x - t.anchor.x, H(gi, gj), z - t.anchor.z}, n, grass(hash2(gi, gj), hash2(gi / 3, gj / 3 + 9), m_clamp((1 - n.y) * 6, 0, 1)));
            bool nr = false;
            if (t.near) { double s, lat; route_locate(rd, x, z, s, lat); nr = s >= 40 && s <= end - 40 && m_abs(lat) < 55; }      // the strip stops at the ends of the line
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
