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

static void build_terrain(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
    const int NJ = (int)(SECTION_LEN / 10), NC = rd.noffs + 2;
    // lateral columns: ground samples with the formation edges inserted in the middle
    double lat[32]; int src[32];
    int half = rd.noffs / 2, c = 0;
    for (int k = 0; k < half; k++) { lat[c] = rd.offs[k]; src[c++] = k; }
    lat[c] = FORM_L; src[c++] = -1;
    lat[c] = FORM_R; src[c++] = -2;
    for (int k = half; k < rd.noffs; k++) { lat[c] = rd.offs[k]; src[c++] = k; }
    // one extra row each end so normals match across section joins
    V3* P = (V3*)el_alloc(sizeof(V3) * (usize)((NJ + 3) * NC));
    for (int j = -1; j <= NJ + 1; j++) {
        double s = s0 + j * 10.0;
        Frame f = route_frame(rd, s);
        double gl = route_ground(rd, s, half - 1), gr = route_ground(rd, s, half);
        double w = route_bridge_weight(rd, s, 10);
        for (int i = 0; i < NC; i++) {
            V3 p = f.p + f.r * lat[i];
            if (src[i] >= 0) p.y = route_ground(rd, s, src[i]);
            else {
                double t = (lat[i] - rd.offs[half - 1]) / (rd.offs[half] - rd.offs[half - 1]);
                p.y = (f.p.y - FORM_DROP) * (1 - w) + (gl + (gr - gl) * t) * w;
            }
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
            Col col;
            if (src[i] < 0) col = rgb(0.40 + 0.05 * h, 0.37 + 0.05 * h, 0.33 + 0.04 * h);     // cinders
            else {
                double steep = m_clamp((1 - n.y) * 6, 0, 1);
                double g = 0.85 + 0.2 * h + 0.15 * h2;
                col = rgb((0.30 + 0.16 * steep) * g, (0.42 - 0.06 * steep) * g, (0.19 + 0.05 * steep) * g);
            }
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

static void build_section(World& w, int idx) {
    const RouteData& rd = *w.route;
    Section& sec = w.sections[idx];
    double s0 = idx * SECTION_LEN;
    sec.anchor = route_frame(rd, s0).p;
    MeshBuilder mb;
    build_terrain(mb, rd, sec.anchor, s0);
    build_track(mb, rd, sec.anchor, s0, 0, 1);
    build_track(mb, rd, sec.anchor, s0, -TRACK_SPACING, 2);
    sec.mesh = mb.finish();
    sec.loaded = true;
    w.loadedCount++; w.buildsTotal++;
}

void world_init(World& w, const RouteData& rd) {
    w.route = &rd;
    w.nsections = (int)(route_length(rd) / SECTION_LEN) + 1;   // the last one runs past the end
    w.sections = (Section*)el_alloc(sizeof(Section) * (usize)w.nsections);
    memset((void*)w.sections, 0, sizeof(Section) * (usize)w.nsections);
    w.loadedCount = w.buildsTotal = 0;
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
}

void world_free(World& w) {
    for (int i = 0; i < w.nsections; i++)
        if (w.sections[i].loaded) mesh_free(w.sections[i].mesh);
    el_free(w.sections);
    w.sections = nullptr; w.nsections = w.loadedCount = 0;
}
