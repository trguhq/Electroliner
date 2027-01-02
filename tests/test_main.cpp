// Headless checks: route geometry, train dynamics, and an end-to-end drive.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../src/far_city.h"
#include "../src/sim.h"
#include "../src/line.h"
#include "../src/cta.h"
#include "../src/limits.h"
#include "../src/fields.h"
#include "../src/kit.h"
#include "../src/smoke.h"
#include "../src/navy_camps.h"
#include "../src/snow.h"
#include "../src/shore_land.h"
#include "../src/streams.h"
#include "../src/quality.h"
#include <time.h>
#include "../src/gfx_soft.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s  -- ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)
// A test that sets the simulator up afresh lets the last one go first: its stretch of world and its landmarks' forms, some 600 MB
// here, where the renderer keeps every mesh whole (the page sets the simulator up once a visit). Until 0.3.39 nothing was let go,
// and the quick check held 12 GB before its end.
static void set_up_afresh() {
    static bool any = false;
    if (any) {
        Sim& s = sim_get(); world_free(s.world);
        for (int b = 0; b < s.nsky; b++) { mesh_free(s.skyFar[b]); mesh_free(s.skyNear[b]); mesh_free(s.skySee[b]); mesh_free(s.skyIn[b]); mesh_free(s.skyClose[b]); s.skyHave[b] = false; }
        for (auto& q : s.skyMoving) { for (int k = 0; k < q.n; k++) mesh_free(q.m[k]); q.n = 0; }
    }
    any = true; sim_init();
}
#define sim_init() set_up_afresh()

// The nearest place of a line, which is found in strides along it and from what is kept for each piece of ground (route_locate), is the one a search of every fourth point of it finds, near the track and far out, asked once or again
static void test_locate() {
    int off = 0, places = 0; double longest = 0, at[2] = {0, 0};
    for (int id = 0; id < LINE_COUNT; id++) {
        // (a line's own points are there once it is in use)
        line_use(id); const RouteData& rd = line_route(); u32 seed = 7 + (u32)id; auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / (double)(1 << 24); };
        for (int i = 0; i + 1 < rd.n; i++) longest = fmax(longest, hypot(rd.pts[i * 3 + 3] - rd.pts[i * 3], rd.pts[i * 3 + 5] - rd.pts[i * 3 + 2]) / rd.step);
        for (int i = 0; i < 4000; i++) {
            const int k = (int)(rnd() * (rd.n - 1)); const double far = i % 3 ? 120 : i % 2 ? 1500 : 9000, x = rd.pts[k * 3] + (rnd() * 2 - 1) * far, z = rd.pts[k * 3 + 2] + (rnd() * 2 - 1) * far; int best = 0; double bd = 1e30;
            for (int j = 0; j < rd.n; j += 4) { const double dx = rd.pts[j * 3] - x, dz = rd.pts[j * 3 + 2] - z; if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; best = j; } }
            double s, lat, s2, lat2, far2; route_locate(rd, x, z, s, lat); route_locate(rd, x + 3, z, s2, far2); route_locate(rd, x, z, s2, lat2); places++;      // (the third time from what is kept)
            if (fabs(s / rd.step - best) > 4.001 && s > -0.5 * rd.step * 4 && best < rd.n - 5) { off++; at[0] = x; at[1] = z; } else if (s != s2 || lat != lat2) { off++; at[0] = x; at[1] = z; }
        }
    }
    CHECK(!off, "%d places of %d have another nearest place of the line than a search of all of it finds, one at (%.0f, %.0f)", off, places, at[0], at[1]);
    CHECK(longest < STRIDE_LONG, "two points of a line lie %.4f of its step apart: route_locate steps over ground by %.2f", longest, STRIDE_LONG);
    line_use(LINE_MAIN);
    printf("the nearest place of a line: as a whole search finds it at %d places\n", places);
}
static void test_route() {
    const RouteData& rd = route_howard_dempster;
    double L = route_length(rd);
    CHECK(L > 150100 && L < 151200 && ROUTE_HOWARD > 26700 && ROUTE_HOWARD < 27100, "length %.0f, Howard at %.0f", L, ROUTE_HOWARD);
    double maxGrade = 0, maxStep = 0, minR = 1e9, minRs = 0;
    Frame prev = route_frame(rd, 0);
    for (double s = 1; s <= L; s += 1) {
        Frame f = route_frame(rd, s);
        double d = length(f.p - prev.p);
        maxStep = fmax(maxStep, fabs(d - 1));
        maxGrade = fmax(maxGrade, fabs(f.t.y));
        double turn = acos(fmin(1, dot(f.t, prev.t)));
        if (turn > 1e-9 && 1 / turn < minR) { minR = 1 / turn; minRs = s; }
        CHECK(fabs(dot(f.r, f.t)) < 1e-9 && fabs(length(f.u) - 1) < 1e-9, "frame not orthonormal at %.0f", s);
        prev = f;
    }
    CHECK(maxStep < 0.01, "arc length error %.4f m per metre", maxStep);
    CHECK(maxGrade < 0.045, "steepest grade %.4f", maxGrade);
    CHECK(minR > 20, "tightest radius %.0f m at s=%.0f", minR, minRs);        // the curve off Lake Street at Tower 18 is that sharp (90 ft)
    printf("route: %.0f m, steepest grade %.1f%%, tightest radius %.0f m at s=%.0f\n", L, maxGrade * 100, minR, minRs);
    // the line heads west then north: Dempster is north-west of Howard
    Frame end = route_frame(rd, L);
    CHECK(end.p.x < -6000 && end.p.z < -2000, "end at x=%.0f z=%.0f", end.p.x, end.p.z);
    CHECK(rd.nstops == 22, "stops %d", rd.nstops);      // Roosevelt Road and seven more to Chicago Avenue, then Belmont, Wilson, Howard, Dempster, North Chicago Junction, Edison Court, Zion, the state line
    // south of Howard: four tracks in order from ours leftward, never closer than 2.6 m except through the
    // switch by which a middle track begins or ends (there it leaves, or joins, the track beside it over
    // 60 m, so the two run together); north of it one other track
    for (double s = 20; s < ROUTE_HOWARD - 120; s += 5) {
        double prev = 0, c = route_track(rd, s, 2);                 // (the middle pair is missing south of the subway portal)
        bool sw = false;
        for (int k = 0; k < 2; k++) if (route_track(rd, s, k) < TRACK_ABSENT && (route_track(rd, s - 65, k) >= TRACK_ABSENT || route_track(rd, s + 65, k) >= TRACK_ABSENT)) sw = true;
        for (int k = 0; k < 3; k++) { double v = route_track(rd, s, k); if (v >= TRACK_ABSENT) continue; CHECK(v < prev - (sw ? -0.01 : 2.6) && v > -32, "tracks at %.0f: track %d at %.1f after %.1f", s, k, v, prev); prev = v; }
        // (Round our own curve at Tower 18 there is no second track: the Inner track of Lake Street ends short of it and the
        // southbound track of Wells Street begins beyond it. Southbound trains are on the Loop line there, route_alt_frame.)
        Frame fa; const bool single = c >= TRACK_ABSENT && route_southbound(rd, s) == 0 && route_alt_frame(rd, s, fa);
        if (single) { CHECK(s > 10250 && s < 10360, "a single track at %.0f", s); continue; }
        CHECK(c < TRACK_ABSENT && route_southbound(rd, s) == c, "southbound line at %.0f: %.1f", s, c);
    }
    // north of Howard: double track and no more of the route's own (the passing tracks are side tracks, laid from CERA Bulletin 107's maps)
    for (double s = ROUTE_HOWARD + 200; s < L; s += 50) {
        CHECK(route_track(rd, s, 0) == (float)-TRACK_SPACING && route_track(rd, s, 1) >= TRACK_ABSENT && route_track(rd, s, 2) >= TRACK_ABSENT, "double track at %.0f", s);
        CHECK(fabs(route_left(rd, s) + TRACK_SPACING) < 1e-5, "leftmost track at %.0f", s);
    }
    // the passing tracks' list: each beside one main, joined to it at one end or both, and where a train rides on it: on its main at a
    // joined end, at its own distance outside it between (4.27 m, or 11 m beyond the power company's towers), never a jump in a metre
    {
        extern const float PASSING_TRACKS[][PASS_N]; extern const int PASSING_NTRACKS;
        CHECK(PASSING_NTRACKS >= 6 && PASSING_NTRACKS <= 16, "passing tracks: %d", PASSING_NTRACKS);
        int loops = 0;
        for (int q = 0; q < PASSING_NTRACKS; q++) {
            const float* r = PASSING_TRACKS[q]; const int side = r[2] > 0 ? 1 : -1, ends = (int)r[3];
            CHECK(r[0] > ROUTE_HOWARD + 300 && r[1] < L - 300 && r[1] - r[0] >= 120 && (r[2] == 1 || r[2] == -1) && ends >= 1 && ends <= 3, "passing track %d: %.0f to %.0f, side %.0f, ends %d", q, r[0], r[1], r[2], ends);
            if (q) CHECK(r[0] > PASSING_TRACKS[q - 1][1], "passing track %d overlaps the one before", q);
            if (ends == 3) loops++;
            double prev = 0; bool first = true;
            for (double s = r[0] + 0.5; s < r[1]; s += 1.0) {
                const double main = side > 0 ? 0.0 : route_southbound(rd, s), out = (route_passing_lat(rd, s, r) - main) * side;
                CHECK(out >= -1e-9 && out <= r[PASS_OFF] + 1e-9, "passing track %d at %.0f: %.2f m outside its main", q, s, out);
                if (!first) CHECK(fabs(out - prev) < 0.17, "passing track %d at %.0f: a step of %.2f m", q, s, out - prev);
                prev = out; first = false;
            }
            const double mid = (r[0] + r[1]) / 2, mm = side > 0 ? 0.0 : route_southbound(rd, mid);
            CHECK(r[PASS_OFF] >= 4.2 && r[PASS_OFF] <= 12 && r[PASS_TURN] >= 50 && r[1] - r[0] > 2 * r[PASS_TURN] + 20 - (ends != 3) * r[PASS_TURN], "passing track %d: %.2f m out, turnout %.0f m", q, r[PASS_OFF], r[PASS_TURN]);
            CHECK(fabs((route_passing_lat(rd, mid, r) - mm) * side - r[PASS_OFF]) < 1e-5, "passing track %d: not at its full distance in the middle", q);
            if (ends & 1) CHECK(fabs(route_passing_lat(rd, r[0] + 0.5, r) - (side > 0 ? 0.0 : route_southbound(rd, r[0] + 0.5))) < 0.01, "passing track %d: its south end is not on the main", q);
            if (ends & 2) CHECK(fabs(route_passing_lat(rd, r[1] - 0.5, r) - (side > 0 ? 0.0 : route_southbound(rd, r[1] - 0.5))) < 0.01, "passing track %d: its north end is not on the main", q);
        }
        CHECK(loops >= 2, "passing tracks joined at both ends: %d", loops);
    }
    // Milwaukee: a train that has changed ends at the terminal goes back down the track it came up and crosses to the southbound track on the viaduct
    {
        double xa = ROUTE_STREET0 + TERMINAL_XO_A, xb = ROUTE_STREET0 + TERMINAL_XO_B, prev = 0;
        route_turned = true;
        CHECK(route_player_southbound(rd, xb + 1) == 0 && route_player_southbound(rd, L - 10) == 0, "turned train north of the crossover: %.2f", route_player_southbound(rd, xb + 1));
        CHECK(fabs(route_player_southbound(rd, xa - 1) - route_southbound(rd, xa - 1)) < 1e-9, "turned train south of the crossover: %.2f", route_player_southbound(rd, xa - 1));
        for (double s = xb; s >= xa; s -= 1) {
            double v = route_player_southbound(rd, s);
            CHECK(v <= prev + 1e-9 && prev - v < 0.2, "crossover at %.0f: %.3f after %.3f", s, v, prev);
            prev = v;
        }
        CHECK(xb < L - 100 && xa > ROUTE_STREET0 + 3355, "crossover on the viaduct: %.0f to %.0f", xa, xb);
        route_turned = false;
        CHECK(fabs(route_player_southbound(rd, xb + 1) - route_southbound(rd, xb + 1)) < 1e-9, "a train not turned keeps the southbound track");
    }
    for (double s = 5; s < L - 5; s += 5) {
        Frame fa;       // (where the second track ends or begins at once at Tower 18 no train follows `sb`: southbound trains are on the Loop line)
        if ((route_southbound(rd, s) == 0) != (route_southbound(rd, s + 5) == 0) && route_alt_frame(rd, s, fa) && route_alt_frame(rd, s + 5, fa)) continue;
        CHECK(fabs(route_southbound(rd, s + 5) - route_southbound(rd, s)) < 1.5, "southbound line jumps at %.0f: %.2f m in 5 m", s, route_southbound(rd, s + 5) - route_southbound(rd, s));   // it swings out quickly into Wilson
    }
}

static void test_dynamics() {
    // balancing speed: tractive effort meets resistance at the published figure
    double v = BALANCE_SPEED;
    CHECK(fabs(train_tractive(v, 1) - train_resistance(v)) < 1, "balance");
    double vb = train_base_speed(), peak = train_tractive(vb, 1) * vb;
    CHECK(peak > 500e3 && peak < 1500e3, "peak power %.0f kW", peak / 1e3);
    printf("train: balancing speed %.0f mph gives base speed %.0f mph, peak %.0f kW at the rail; resistance at balance %.1f kN\n",
           v / 0.44704, vb / 0.44704, peak / 1e3, train_resistance(v) / 1e3);
    // a full service stop from 30 m/s on the level section near s=6300
    const RouteData& rd = route_howard_dempster;
    Train t = {}; t.s = ROUTE_HOWARD + 6200; t.v = 30; t.lever = -1;
    double s0 = t.s; int n = 0;
    while (t.v > 0 && n++ < 100000) train_step(t, rd, 1.0 / 120);
    double dist = t.s - s0, ideal = 30 * 30 / (2 * BRAKE_SERVICE) / ROT_INERTIA;
    CHECK(dist > ideal * 0.75 && dist < ideal * 1.15, "stop distance %.0f m, expected about %.0f", dist, ideal);
    // released on the 3% ramp out of Howard, the train rolls downhill; held by the brake, it stays
    Train r = {}; r.s = ROUTE_HOWARD + 250; r.lever = 0;
    for (int i = 0; i < 1200; i++) train_step(r, rd, 1.0 / 120);
    CHECK(r.v > 0.5, "should roll down the ramp, v=%.2f grade=%.4f", r.v, r.grade);
    Train h = {}; h.s = ROUTE_HOWARD + 250; h.lever = -1;
    for (int i = 0; i < 1200; i++) train_step(h, rd, 1.0 / 120);
    CHECK(h.v == 0 && h.s == ROUTE_HOWARD + 250, "should hold on the brake");
}

static void test_articulation() {
    const RouteData& rd = route_howard_dempster;
    Train t = {};
    for (t.s = 60; t.s < route_length(rd) - 20; t.s += 37) {
        for (int i = 0; i < TRAIN_TRUCKS - 1; i++) {
            Placement a = train_truck_placement(t, rd, i), b = train_truck_placement(t, rd, i + 1);
            double chord = length(a.o - b.o), arc = TRUCK_POS[i + 1] - TRUCK_POS[i];
            CHECK(fabs(chord - arc) < 0.085, "body %d stretched: chord %.3f arc %.3f at s=%.0f", i, chord, arc, t.s);
            Placement p = train_body_placement(t, rd, i);
            CHECK(fabs(dot(p.x, p.y)) < 1e-9 && fabs(dot(p.y, p.z)) < 1e-9 && fabs(length(p.x) - 1) < 1e-9, "body axes");
        }
    }
}

// crossing signals must stand clear of the trains, the mast and the tip of the lowered arm; and the mast beside the street, not in it
static void test_crossing_signals() {
    sim_init(); const World& w = sim_get().world; const RouteData& rd = *w.route; const SceneData& sc = *w.scene;      // (they stand by where the street, as drawn, crosses: the world works that out)
    int in = 0, foul = 0; double at = 0, fat = 0;
    for (int i = 0; i < sc.ncross; i++)
        for (int k = 0; k < 2; k++) {
            double len, s, lat;
            Placement p = signal_place(rd, sc.cross[i], k, len);
            V3 pts[2] = {p.o, p.o + p.x * len};
            if (world_tracks_clear(rd, pts, 2, 1.5) < 2.8) { foul++; fat = sc.cross[i].s; }      // (a track beside ours: a siding, a yard's, another railroad's)
            for (V3 q : pts) {
                route_locate(rd, q.x, q.z, s, lat);
                CHECK(lat > 2.7 || lat < -(TRACK_SPACING + 2.7), "crossing %d (%s) signal %d is %.1f m from the track centre", i, sc.cross[i].name, k, lat);
                CHECK(lat < 30 && lat > -34, "crossing %d signal %d is far from the track: %.1f", i, k, lat);
            }
            bool stands = true;
            for (int r = 0; r < sc.roadSec[sc.nsec]; r++) {
                const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL))) continue;
                for (const float *q = sc.rpts + road.first * 2, *e = q + (road.n - 1) * 2; q < e; q += 2) {
                    const double dx = q[2] - q[0], dz = q[3] - q[1], l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? fmax(0, fmin(1, ((p.o.x - q[0]) * dx + (p.o.z - q[1]) * dz) / l2)) : 0;
                    const double d = hypot(q[0] + dx * u - p.o.x, q[1] + dz * u - p.o.z); if (d > road.width / 2 + 0.2) continue;
                    if (stands) { in++; at = sc.cross[i].s; } stands = false;
                    if (getenv("GATES")) printf("  %.3f mi %s: mast %d %.2f m from the middle of a street %.1f m wide (kind %d)\n", sc.cross[i].s / 1609.344, sc.cross[i].name, k, d, road.width, road.kind);
                }
            }
        }
    CHECK(sc.ncross > 60 && !in, "%d crossings with signals, %d masts in a roadway (the last at %.2f mi)", sc.ncross, in, at / 1609.344);
    // (one is known and left: the west mast at Glen Rock Avenue, 45.43 mi, where no place within 10 m further out is clear of both yard tracks and of the street that comes in beyond them)
    CHECK(foul <= 1, "%d masts or lowered arms within 2.8 m of the middle of a track beside ours (the last at %.2f mi)", foul, fat / 1609.344);
}

static void test_drive() {
    sim_init();
    Sim& s = sim_get();
    const RouteData& rd = *s.world.route;
    int base = soft_live_meshes() - sim_mesh_count();       // train, sky, signals
    double target = route_length(rd) - 6, t = 0, vmax = 0;
    int maxLoaded = 0, frames = 0, crossed = 0; static bool met[MAX_CROSSINGS];
    const double dt = 1.0 / 30, vline = 31;
    while (t < 1400) {
        Train& tr = s.train;
        double left = target - tr.s;
        double vt = fmin(vline, sqrt(fmax(2 * 0.55 * (left - 1.0), 0)));
        tr.lever = left < 0.3 && tr.v < 0.3 ? -1 : fmax(-1, fmin(1, (vt - tr.v) * 0.8));
        if (frames % 30 == 0) sim_frame(dt, 96, 54); else sim_step(dt);     // draw once a second
        t += dt; frames++;
        vmax = fmax(vmax, tr.v);
        if (s.world.loadedCount > maxLoaded) maxLoaded = s.world.loadedCount;
        CHECK(soft_live_meshes() == base + sim_mesh_count(), "mesh leak: %d live, %d sections", soft_live_meshes(), s.world.loadedCount);
        CHECK(tr.v == tr.v && tr.s == tr.s, "NaN");
        // the train must always be standing on loaded ground
        int sec = (int)(tr.s / SECTION_LEN);
        if (sec < s.world.nsections) CHECK(s.world.sections[sec].loaded, "section %d under the train not loaded", sec);
        // every grade crossing must have its gates down by the time the train reaches it
        for (int i = 0; i < s.world.scene->ncross; i++) {
            double cs = s.world.scene->cross[i].s;
            if (tr.s > cs && tr.s - TRAIN_LENGTH < cs) {                         // no car may be on the crossing with the train
                V3 cp = route_frame(rd, cs).p;
                for (int k = 0; k < traffic_count(*s.traffic); k++) { if (!traffic_active(*s.traffic, k)) continue; V3 fw, p = traffic_car(*s.traffic, *s.world.scene, k, fw); CHECK(length(p - cp) > 6, "car %d on crossing %d under the train", k, i); }
            }
            if (s.crossings[i].gate > 0.99) {                                    // gates fully down: nothing may be driving over
                // Over means past an arm, onto the tracks' side of it. (A vehicle draws up with its front 1.5 m short of the arm
                // across its lane, wherever that stands (0.2.22): where an arm stands close to the tracks, as at West Dempster
                // Street, a car still braking to its stand there is within 9 m of the crossing's middle. The test had been a
                // 9 m circle, and failed it.)
                V3 cp = route_frame(rd, cs).p; double alen; Placement arm[2];
                for (int a = 0; a < 2; a++) arm[a] = signal_place(rd, s.world.scene->cross[i], a, alen);
                auto between = [&](V3 q) {                                       // on the tracks' side of both arms
                    for (int a = 0; a < 2; a++) {
                        const V3 o = arm[a].o, x = arm[a].x;
                        double sq = x.x * (q.z - o.z) - x.z * (q.x - o.x), sc = x.x * (cp.z - o.z) - x.z * (cp.x - o.x);
                        if (sq * sc <= 0) return false;
                    }
                    return true;
                };
                for (int k = 0; k < traffic_count(*s.traffic); k++) {
                    V3 fw, p = traffic_car(*s.traffic, *s.world.scene, k, fw);
                    if (!traffic_active(*s.traffic, k)) continue;      // (a slot with no vehicle out at this hour rides along unseen, and is not a vehicle)
                    CHECK(length(p - cp) > 25 || !between(p) || traffic_car_speed(*s.traffic, k) < 0.3, "car %d driving through the lowered gates of crossing %d", k, i);
                }
            }
            if (tr.s > cs - 3 && tr.s - TRAIN_LENGTH < cs) { CHECK(s.crossings[i].gate > 0.95, "gate %d only %.2f down as the train crosses", i, s.crossings[i].gate); if (i < MAX_CROSSINGS && !met[i]) { met[i] = true; crossed++; } }
            if (tr.s < cs - 1200) CHECK(s.crossings[i].gate == 0 && !s.crossings[i].active, "gate %d down with the train far away", i);
        }
        if (left < 0.5 && tr.v == 0) break;
    }
    int span = (int)((quality().loadAhead + quality().loadBehind + 2 * KEEP_MARGIN) / SECTION_LEN) + 2;
    CHECK(s.stoppedAt == 27 && s.stopsMade == 1, "stop at Milwaukee not noted: at %d, made %d", s.stoppedAt, s.stopsMade);
    CHECK(fabs(s.train.s - target) < 3, "stopped %.1f m from the mark", s.train.s - target);
    CHECK(t < 1900, "took %.0f s", t);
    CHECK(vmax > 28 && vmax < 33, "top speed %.1f", vmax);
    CHECK(maxLoaded <= span, "loaded %d sections, window allows %d", maxLoaded, span);
    CHECK(!s.world.sections[0].loaded, "sections behind the train were not released");
    CHECK(s.world.buildsTotal >= s.world.nsections, "built %d of %d sections", s.world.buildsTotal, s.world.nsections);
    CHECK(s.world.scene->ncross >= 5 && crossed == (s.world.scene->ncross < MAX_CROSSINGS ? s.world.scene->ncross : MAX_CROSSINGS), "crossings passed: %d of %d", crossed, s.world.scene->ncross);
    for (int i = 0; i < s.world.scene->ncross; i++) if (s.world.scene->cross[i].s < s.train.s - 400) CHECK(s.crossings[i].gate == 0, "gate %d still down behind the train", i);
    CHECK(traffic_count(*s.traffic) > 100, "cars: %d", traffic_count(*s.traffic));
    CHECK(s.world.scene->novers >= 2 && world_over_level(s.world, 2) > route_frame(rd, s.world.scene->overs[2].s).p.y + 5.3, "street bridge clears the track");
    CHECK(soft_triangles_drawn() > 1000, "last frame drew %ld triangles", soft_triangles_drawn());
    printf("drive: Roosevelt Road to Milwaukee in %.0f s, top speed %.0f mph, at most %d of %d sections loaded, %d built\n",
           t, vmax / 0.44704, maxLoaded, s.world.nsections, s.world.buildsTotal);
}

// the sun, the lamps and the seasons
static void test_light() {
    V3 a = sun_direction(1950, 157, 9 * 3600, 1), noonJune = sun_direction(1950, 172, 13 * 3600, 1), noonDec = sun_direction(1950, 355, 12 * 3600, 0);
    CHECK(a.y > 0.55 && a.y < 0.70 && a.x > 0.5, "9 a.m. on 6 June: sun %.2f up, %.2f east", a.y, a.x);      // about 39 degrees up in the east
    CHECK(noonJune.y > 0.93 && noonDec.y > 0.38 && noonDec.y < 0.45 && noonDec.z > 0.8, "noon sun: June %.2f, December %.2f", noonJune.y, noonDec.y);
    CHECK(sun_direction(1950, 157, 0, 1).y < -0.3 && sun_direction(1950, 157, 20.4 * 3600, 1).y < 0.02 && sun_direction(1950, 157, 20.4 * 3600, 1).y > -0.06, "midnight and sunset");
    CHECK(season_of(20).snow && season_of(20).leaves == LEAF_BARE && !season_of(157).snow && season_of(157).leaves == LEAF_FULL && season_of(290).leaves == LEAF_TURNING, "seasons");
    // the moon against two eclipses of 1950: new at the solar eclipse of 12 September (03:38 UT), full at the lunar eclipse of 26 September (04:17 UT)
    double fNew, fFull, fQ;
    moon_direction(1950, 254, 22.63 * 3600, 1, &fNew); V3 mf = moon_direction(1950, 268, 23.28 * 3600, 1, &fFull); moon_direction(1950, 261, 23 * 3600, 1, &fQ);
    CHECK(fNew < 0.002 && fFull > 0.998 && fQ > 0.35 && fQ < 0.65, "moon: %.4f lit at the solar eclipse, %.4f at the lunar eclipse, %.2f between", fNew, fFull, fQ);
    V3 se = sun_direction(1950, 268, 23.28 * 3600, 1);
    CHECK(mf.y > 0.5 && length(mf + se) < 0.04, "full moon stands opposite the sun, high near midnight: %.2f up, %.3f off", mf.y, length(mf + se));
    CHECK(fabs(sun_direction(1950, 79, 12.2 * 3600, 0).y - cos(42.03 * 3.14159265 / 180)) < 0.02, "equinox noon sun");
    // the planets against the oppositions of 1950: Saturn 7 March, Mars 23 March, Jupiter 26 August; and Venus, never far from the sun
    double mg;
    V3 sat = planet_direction(4, 1950, 66, 0, 0, &mg), mar = planet_direction(2, 1950, 82, 0, 0, &mg), jup = planet_direction(3, 1950, 238, 0, 1, &mg);
    CHECK(dot(sat, sun_direction(1950, 66, 0, 0)) < -0.992 && dot(mar, sun_direction(1950, 82, 0, 0)) < -0.992 && dot(jup, sun_direction(1950, 238, 0, 1)) < -0.992,
          "oppositions: Saturn %.3f, Mars %.3f, Jupiter %.3f", dot(sat, sun_direction(1950, 66, 0, 0)), dot(mar, sun_direction(1950, 82, 0, 0)), dot(jup, sun_direction(1950, 238, 0, 1)));
    CHECK(mg < -2.0 && mg > -3.2, "Jupiter at opposition: magnitude %.1f", mg);
    for (int d = 10; d < 360; d += 25) { V3 v = planet_direction(1, 1950, d, 12 * 3600, 0, &mg); CHECK(dot(v, sun_direction(1950, d, 12 * 3600, 0)) > 0.66 && mg < -3.0, "Venus on day %d: %.2f, magnitude %.1f", d, dot(v, sun_direction(1950, d, 12 * 3600, 0)), mg); }
    Sim& s = sim_get();
    sim_configure(0, 2, 1950, 157, 9 * 3600, 1);
    CHECK(s.light[13] == 0 && s.night == 0 && s.light[0] > 0.7, "morning: lamps %.2f, night %.2f, sun %.2f", s.light[13], s.night, s.light[0]);
    sim_configure(0, 2, 1950, 157, 22 * 3600, 1);
    CHECK(s.light[13] > 0.5 && s.night > 0.8 && s.light[0] < 0.1 && s.light[3] < 0.06, "10 p.m.: lamps %.2f, night %.2f", s.light[13], s.night);
    sim_frame(0.03, 96, 54);
    sim_configure(0, 2, 1950, 157, 3 * 3600, 1);
    CHECK(s.light[13] > 0.05 && s.light[13] < 0.12, "3 a.m.: few lamps, %.2f", s.light[13]);
    int before = soft_live_meshes() - sim_mesh_count();
    sim_configure(0, 2, 1950, 20, 13 * 3600, 0);                                       // winter: everything rebuilt, nothing leaked
    sim_frame(0.03, 96, 54);
    CHECK(s.world.season.snow && soft_live_meshes() - sim_mesh_count() == before, "winter rebuild leaked meshes");
    // the sky is drawn anew once a second and no oftener, at dusk as at any hour, and what it was drawn with is let go
    sim_configure(0, 2, 1950, 157, 20.6 * 3600, 1); { const int had = soft_live_meshes() - sim_mesh_count(); double old = 0, at = s.skyD; int drawn = 0;
        for (int k = 0; k < 150; k++) { sim_step(1.0 / 30); drawn += s.skyD != at; at = s.skyD; old = m_max(old, (sky_days(1950, s.dayOfYear, s.clock, 1) - s.skyD) * 86400); }
        CHECK(drawn >= 5 && drawn <= 6 && old < 1.05, "in five seconds of dusk the sky is drawn %d times, at the longest %.2f s apart", drawn, old); CHECK(soft_live_meshes() - sim_mesh_count() == had, "redrawing the sky leaves meshes behind"); }
    // no star or planet is darker than the sky about it, at whatever hour: one that is only coming out at dusk was a black spot on it (the owner, 31 December 2026)
    { int stars = 0, dark = 0; for (double hour = 19.5; hour < 23.2; hour += 0.15) {
        sim_configure(0, 2, 1950, 157, hour * 3600, 1); const int id = s.sky.id, n = soft_mesh_corners(id); static float dome[3000][6]; int nd = 0;
        for (int i = 0; i < n && nd < 3000; i++) { float p[3]; int c[3]; soft_mesh_corner(id, i, p); if (length(V3{p[0], p[1], p[2]}) < 49.9) continue; soft_mesh_colour(id, i, c); for (int k = 0; k < 3; k++) { dome[nd][k] = p[k] / 50; dome[nd][3 + k] = (float)c[k]; } nd++; }
        for (int i = 0; i < n; i += 3) {
            float p[3]; int c[3]; soft_mesh_corner(id, i, p); const V3 d = V3{p[0], p[1], p[2]}; const double r = length(d); if (r < 48.4 || r > 49.5) continue;
            soft_mesh_colour(id, i, c); double least = 1e9; for (int k = 0; k < nd; k++) if (dot(V3{dome[k][0], dome[k][1], dome[k][2]}, d * (1 / r)) > 0.96) least = fmin(least, dome[k][3] + dome[k][4] + dome[k][5]);
            stars++; dark += c[0] + c[1] + c[2] < least - 3;
        } }
        CHECK(stars > 200 && !dark, "%d of %d stars' faces are darker than the sky about them between half past seven and eleven", dark, stars); }
    // in it every planet is where it stands at that second, on its own course: after a turn of the stars each is somewhat off its old place among them
    double strayed = 0; for (int k = 0; k < 5; k++) { double mag; const double off = length(planet_direction(k, 1950, 157, 0, 1, &mag) - planet_direction(k, 1950, 157, 86164.0905, 1, &mag)); strayed += off; CHECK(off < 0.045, "planet %d has gone %.4f of a radian in a day", k, off); }
    CHECK(strayed > 0.01, "the planets stand still among the stars (%.5f)", strayed);
}

// back the other way on the other track: Milwaukee to Dempster Street
static void test_southbound() {
    Sim& s = sim_get();
    const RouteData& rd = *s.world.route;
    sim_configure(17, 16, 1950, 157, 9 * 3600, 1);
    Train& tr = s.train;
    CHECK(tr.dir == -1 && s.stoppedAt == 27, "southbound start: dir %d at %d", tr.dir, s.stoppedAt);
    double start = tr.s, target = 0, t = 0;
    for (int i = 0; i < s.world.scene->nstations; i++) if (s.world.scene->stations[i].kind == STATION_MAIN) target = station_south(s.world.scene->stations[i]);      // (where the front of a southbound train stands: 40 m short of the northbound one's place, or as the station's record has it)
    int base = soft_live_meshes() - sim_mesh_count(), crossed = 0;
    while (t < 400) {
        double left = tr.s - target, vt = fmin(27, sqrt(fmax(2 * 0.55 * (left - 1.0), 0)));
        tr.lever = left < 0.3 && tr.v < 0.3 ? -1 : fmax(-1, fmin(1, (vt - tr.v) * 0.8));
        if ((int)(t * 30) % 30 == 0) sim_frame(1.0 / 30, 96, 54); else sim_step(1.0 / 30);
        t += 1.0 / 30;
        CHECK(soft_live_meshes() == base + sim_mesh_count(), "mesh leak southbound");
        double q, lat;
        V3 nose = train_frame(tr, rd, 0).p;
        route_locate(rd, nose.x, nose.z, q, lat);
        CHECK(fabs(lat + TRACK_SPACING) < 0.05 && fabs(route_southbound(rd, q) + TRACK_SPACING) < 1e-5, "southbound train is %.2f m from the route line, not on the second track", lat);
        CHECK(s.world.sections[(int)(tr.s / SECTION_LEN)].loaded, "section under the southbound train not loaded");
        for (int i = 0; i < s.world.scene->ncross; i++) {
            double cs = s.world.scene->cross[i].s;
            if (tr.s < cs + 3 && tr.s + TRAIN_LENGTH > cs) { CHECK(s.crossings[i].gate > 0.95, "southbound: gate %d only %.2f down", i, s.crossings[i].gate); crossed++; }
        }
        if (left < 0.5 && tr.v == 0) break;
    }
    CHECK(tr.s < start - 2000 && fabs(tr.s - target) < 3, "southbound run ended %.0f m from the mark", tr.s - target);
    CHECK(s.stoppedAt == 17 && crossed > 0, "arrival at Dempster Street not noted: at %d (crossings met %d)", s.stoppedAt, crossed);
    printf("southbound: Milwaukee to Dempster Street in %.0f s\n", t);
}

// down the 'L' on track 1: Howard Street to Wilson Avenue
static void test_city_southbound() {
    Sim& s = sim_get();
    const RouteData& rd = *s.world.route;
    sim_configure(15, 13, 1950, 157, 21 * 3600, 1);                               // Howard to Belmont, after dark, for the lamps
    Train& tr = s.train;
    double target = 0, t = 0, start = tr.s; int nth = 0;
    for (int i = 0; i < s.world.scene->nstations; i++) if (s.world.scene->stations[i].kind == STATION_L_STOP && ++nth == 9) { target = s.world.scene->stations[i].s + 12 - 40; break; }      // the ninth 'L' stop: Belmont
    CHECK(tr.dir == -1 && s.stoppedAt == 16 && fabs(start - ROUTE_HOWARD) < 150, "start at Howard: dir %d at %d, s=%.0f", tr.dir, s.stoppedAt, start);
    int base = soft_live_meshes() - sim_mesh_count(), maxLoaded = 0;
    while (t < 1000) {
        // not too fast for the sharp curves at Sheridan Road: the train has no speed limits of its own yet
        double left = tr.s - target, vt = fmin(tr.s < ROUTE_HOWARD - 7280 ? 12 : 27, sqrt(fmax(2 * 0.55 * (left - 1.0), 0)));
        tr.lever = left < 0.3 && tr.v < 0.3 ? -1 : fmax(-1, fmin(1, (vt - tr.v) * 0.8));
        if ((int)(t * 30) % 60 == 0) sim_frame(1.0 / 30, 96, 54); else sim_step(1.0 / 30);
        t += 1.0 / 30;
        CHECK(soft_live_meshes() == base + sim_mesh_count(), "mesh leak in the city");
        double q, lat;
        V3 nose = train_frame(tr, rd, 0).p;
        route_locate(rd, nose.x, nose.z, q, lat);
        CHECK(fabs(lat - route_southbound(rd, q)) < 0.15, "at %.0f the southbound train is %.2f m from our line, its track is at %.2f", q, lat, route_southbound(rd, q));
        CHECK(s.world.sections[(int)(tr.s / SECTION_LEN)].loaded, "section under the train not loaded");
        if (s.world.loadedCount > maxLoaded) maxLoaded = s.world.loadedCount;
        if (left < 0.5 && tr.v == 0) break;
    }
    CHECK(fabs(tr.s - target) < 3 && s.stoppedAt == 14, "arrival at Belmont Avenue: %.0f m from the mark, at %d", tr.s - target, s.stoppedAt);
    printf("city southbound: Howard to Belmont in %.0f s, at most %d sections loaded\n", t, maxLoaded);
}

// The speed restriction shown to the player stands still (src/limits.cpp, limit_line_ahead): over the whole line both ways no figure comes up for
// less than a second and a half, a restriction ahead keeps its place on the ground, and the figure in force is never above what the track
// bears under the train. (Until 0.2.97 it was looked for every 20 m from the moving train, and went on and off, or between two figures.)
static void test_restrictions_shown() {
    sim_init(); const RouteData& rd = *sim_get().world.route; const double L = route_length(rd);
    const struct { double len; int cls; } TRAINS[3] = {{17, LIM_NSL}, {47, LIM_NSL}, {118, LIM_CTA}};
    for (const auto& tr : TRAINS) for (int dir = 1; dir >= -1; dir -= 2) {
        double t = 0, since = -10, place = 0, briefest = 1e9, at = 0; int shown = -1, changes = 0, brief = 0, moved = 0, high = 0;
        for (double x = dir > 0 ? 100 : L - 100; x > 60 && x < L - 60;) {
            double now, next, dist; limit_line_ahead(rd, x, tr.len, dir, tr.cls, LIM_NONE, now, next, dist);
            const int k = next > 0 ? 1000 + (int)(next / MPH + 0.5) : now < 1e8 ? (int)(now / MPH + 0.5) : 0;
            if (k != shown) { changes++; if (t - since < briefest) { briefest = t - since; at = x; } if (t - since < 1.5) brief++; since = t; }
            else if (next > 0 && fabs(x + dir * dist - place) > 5.5) moved++;
            shown = k; place = x + dir * dist; if (now > limit_line_over(rd, x - dir * tr.len, x, dir, tr.cls) + 0.01) high++;
            const double v = fmin(now < 1e8 ? now : 35.0, 35.0); x += dir * v * 0.1; t += 0.1;
        }
        CHECK(brief == 0, "a %.0f m train going %s: %d figures shown for under 1.5 s, the briefest %.1f s at %.2f mi", tr.len, dir > 0 ? "north" : "south", brief, briefest, at / 1609.344);
        CHECK(changes < 100, "a %.0f m train going %s: %d changes of the restriction shown", tr.len, dir > 0 ? "north" : "south", changes);
        CHECK(moved == 0, "a %.0f m train going %s: a restriction ahead changed its place %d times", tr.len, dir > 0 ? "north" : "south", moved);
        CHECK(high == 0, "a %.0f m train going %s: the figure in force was above the track's %d times", tr.len, dir > 0 ? "north" : "south", high);
    }
}

// The farm fences (src/gen/fences.cpp): made for the fields as they now are, and none of them on or by our tracks but where one comes up to the railroad's own
static void test_fences() {
    CHECK(fences_fit(), "the farm fences were made for other fields than these: run tools/field_fences.py");
    static int e[80000]; const int n = fences_in(-1e7, -1e7, 1e7, 1e7, e, 80000); int runs = 0, gates = 0, by = 0; double metres = 0;
    for (int i = 0; i < n; i++) {
        FenceRun R[32]; const int m = fence_runs(e[i], R, 32); CHECK(m < 32, "fence %d is broken more often than it is drawn", e[i]);
        for (int k = 0; k < m; k++) {
            const double l = hypot(R[k].x1 - R[k].x0, R[k].z1 - R[k].z0); runs++; gates += R[k].gate; if (!R[k].gate) metres += l;
            double s, lat; route_locate(route_howard_dempster, (R[k].x0 + R[k].x1) / 2, (R[k].z0 + R[k].z1) / 2, s, lat); by += lat > -(TRACK_SPACING + 8) && lat < 8;
        }
    }
    CHECK(n > 1000 && gates > 100, "hardly a fence: %d edges, %d gates", n, gates); CHECK(!by, "%d stretches of farm fence by our tracks", by);
    printf("farm fences: %d stretches, %.0f km, %d gates\n", runs, metres / 1000, gates);
}
// What stands about the line stands where it can (the owner's spots of 27 December 2026; all of it north of Howard Street). The traffic of every street that crosses our tracks at their level waits for our
// trains, clear of them; the ground and the water that things are stood by (world_stand, world_wet) are those that are drawn; no wood is ringed by a fence of its own; a works has windows in its top storey.
extern const FieldEdge FIELD_EDGES[]; extern const int NFIELD_EDGES;
static struct { double x, z, land, water; } SPOTS[24000]; static int nspots, spot_at[4097];      // places looked at, in the order of their bins: the highest land and water drawn over each
static int spot_bin(double x, double z) { return (int)(((unsigned)(int)floor(x / 32) * 73856093u ^ (unsigned)(int)floor(z / 32) * 19349663u) & 4095u); }
static void spot_tri(V3 a, V3 b, V3 c, Col, Col, Col, int kind) {
    if (kind > 1) return;
    const double den = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z); if (fabs(den) < 1e-9) return;
    const double x0 = fmin(a.x, fmin(b.x, c.x)), x1 = fmax(a.x, fmax(b.x, c.x)), z0 = fmin(a.z, fmin(b.z, c.z)), z1 = fmax(a.z, fmax(b.z, c.z));
    for (int i = (int)floor(x0 / 32); i <= (int)floor(x1 / 32); i++) for (int j = (int)floor(z0 / 32); j <= (int)floor(z1 / 32); j++) for (int h = spot_bin(i * 32 + 1, j * 32 + 1), k = spot_at[h]; k < spot_at[h + 1]; k++) {
        auto& q = SPOTS[k]; if ((int)floor(q.x / 32) != i || (int)floor(q.z / 32) != j) continue;
        const double u = ((b.z - c.z) * (q.x - c.x) + (c.x - b.x) * (q.z - c.z)) / den, v = ((c.z - a.z) * (q.x - c.x) + (a.x - c.x) * (q.z - c.z)) / den; if (u < -1e-6 || v < -1e-6 || u + v > 1 + 1e-6) continue;
        double& y = kind ? q.water : q.land; y = fmax(y, u * a.y + v * b.y + (1 - u - v) * c.y);
    }
}
static int spot_order(const void* a, const void* b) { const double *p = (const double*)a, *q = (const double*)b; return spot_bin(p[0], p[1]) - spot_bin(q[0], q[1]); }
static void test_standing() {
    sim_init(); Sim& s = sim_get(); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
    static double o[10 * 4000]; const int n = traffic_tool_waits(s.world, *s.traffic, o, 4000); int ways = 0, none = 0, on = 0; double at = 0;
    for (int i = 0; i < n; i++) { const double* q = o + i * 10; if (q[3] > ROUTE_STREET0) continue; ways++; if (q[4] == 0) { none++; at = q[3]; } else if (q[6] < 0 || q[7] < 2.2) { on++; at = q[3]; } }
    CHECK(ways > 120, "only %d ways of streets over our tracks", ways); CHECK(!none && !on, "streets over our tracks: %d ways wait for nothing, %d with a vehicle on the tracks (the last at %.2f mi)", none, on, at / 1609.344);
    // ... nor on a track beside ours (another railroad's, a siding, a yard's), nor among the tracks of one crossing: where such a track is of one crossing with ours (src/traffic.cpp, "other tracks
    // beside ours") the first vehicle stands outside every one of them
    int beside = 0, onSide = 0, among = 0;
    for (int i = 0; i < n; i++) {
        const double* q = o + i * 10; if (q[3] > ROUTE_STREET0 || q[4] == 0) continue;
        static double tr[6 * 48]; const int nt = traffic_tool_tracks(s.world, *s.traffic, (int)q[0], q[2], tr, 48); bool has = false, in = false;
        for (int k = 0; k < nt; k++) if (tr[k * 6 + 5] > 0 && tr[k * 6 + 3] >= 10) { has = true; if (tr[k * 6] * q[1] < -q[6]) in = true; }
        if (!has) continue;
        beside++; if (traffic_tool_clear(s.world, *s.traffic, (int)q[0], (int)q[1], q[2], q[6], 14) < 2.2) { onSide++; at = q[3]; } else if (in) { among++; at = q[3]; }
    }
    CHECK((beside > 20 || sim_line_in_use() != LINE_MAIN) && !onSide && !among, "streets over our tracks with another track of the same crossing: %d ways, %d with a waiting vehicle on that track, %d with one among the tracks (the last at %.2f mi)", beside, onSide, among, at / 1609.344);

    // the ground at Horlicks Road, in its cutting, 25 m to each side; the Waukegan River's ravine; a shore of the Skokie lagoons and the lake's north of Loyola, over the wide ground's tiles (l0, l1: metres right of the track; more: the stretch whose tiles are wanted)
    const struct { double s0, s1, l0, l1, more; const char* what; } LAND[] = {{117000, 117400, -25, 25, 0, "Horlicks Road"}, {74000, 74400, -190, 190, 0, "the Waukegan River"}, {45900, 46200, 560, 900, 900, "the Skokie lagoons"}, {24440, 24640, 340, 700, 700, "the lake's shore"}};
    for (const auto& L : LAND) {
        nspots = 0; const double gap = L.l1 > 100 ? 4 : 2.5; for (double q = L.s0 + 2; q < L.s1 && nspots < 24000; q += gap) for (double l = L.l0; l <= L.l1; l += gap) { if (fabs(l) < 5) continue; const Frame f = route_frame(rd, q); const V3 p = f.p + f.r * l; SPOTS[nspots++] = {p.x, p.z, -1e9, -1e9}; }
        qsort(SPOTS, nspots, sizeof SPOTS[0], spot_order); for (int h = 0, k = 0; h <= 4096; h++) { while (k < nspots && spot_bin(SPOTS[k].x, SPOTS[k].z) < h) k++; spot_at[h] = k; }
        WORLD_AUDIT_TRI = spot_tri; world_audit(s.world, L.s0 - L.more, L.s1 + L.more); WORLD_AUDIT_TRI = nullptr; world_stand_ready(s.world, L.s0, L.s1); int seen = 0, off = 0, water = 0, wrong = 0; double most = 0;
        for (int k = 0; k < nspots; k++) {
            const auto& q = SPOTS[k]; if (q.land < -1e8) continue;
            double away, level, half; const bool bank = stream_at(q.x, q.z, 14, away, level, half);      // (the slopes of a stream's channel, laid in pieces of 2.5 m: their edges fall between the pieces' corners)
            const double d = fabs(world_stand(rd, q.x, q.z) - q.land); seen++; off += d > (bank ? 0.4 : 0.1); most = fmax(most, d); const bool wet = q.water > q.land - 0.02; water += wet; wrong += wet != world_wet(rd, q.x, q.z);
        }
        CHECK(seen > nspots / 3 && off * 100 < seen, "%s: the ground things are stood on is not the ground drawn at %d places of %d (%.2f m at most)", L.what, off, seen, most);
        CHECK(wrong * 100 < seen && (L.l1 < 100 || water > 50), "%s: %d places of %d in the drawn water, %d told wrongly", L.what, water, seen, wrong);
        printf("%s: %d places, %d off the drawn ground, %d in the water, %d told wrongly\n", L.what, seen, off, water, wrong);
    }

    // the side walls of the bridges' abutments: each piece joins on to the concrete across the tracks and holds a bank (until 0.3.1 pieces of wall lay in Oak Creek, 82.57 mi, and beside it)
    static double g[6 * 2000]; const int walls = world_wings(s.world, 0, route_length(rd), g, 2000); int alone = 0, idle = 0; double where = 0;
    for (int i = 0; i < walls; i++) { const double* q = g + i * 6; if (!q[5]) { alone++; where = q[0]; } if (fmax(q[3], q[4]) < 0.9 && q[2] - q[1] > 0.5) { idle++; where = q[0]; } }
    CHECK(walls > 60 && !alone && !idle, "side walls of bridges: %d pieces, %d hanging alone, %d with no bank to hold (the last at %.2f mi)", walls, alone, idle, where / 1609.344);

    // the woods: the pieces that touch are one, and of none is more than two thirds of the edge fenced
    static int stand[65536]; static double round_[65536], fenced[65536]; static int e[80000]; for (int i = 0; i < 65536; i++) { stand[i] = i; round_[i] = fenced[i] = 0; }
    auto root = [&](int f) { while (stand[f] != f) f = stand[f] = stand[stand[f]]; return f; }; auto wood = [](int f) { return f && field_crop(f) == CROP_WOODS; };
    for (int i = 0; i < NFIELD_EDGES; i++) { const int l = FIELD_EDGES[i].l & 16383, r = FIELD_EDGES[i].r & 16383; if (wood(l) && wood(r)) stand[root(l)] = root(r); }
    for (int pass = 0; pass < 2; pass++) {
        const int m = pass ? fences_in(-1e7, -1e7, 1e7, 1e7, e, 80000) : NFIELD_EDGES;
        for (int k = 0; k < m; k++) { const FieldEdge& q = FIELD_EDGES[pass ? e[k] : k]; const int l = q.l & 16383, r = q.r & 16383; if (wood(l) != wood(r)) (pass ? fenced : round_)[root(wood(l) ? l : r)] += hypot(q.x1 - q.x0, q.z1 - q.z0) / 10.0; }
    }
    int woods = 0, ringed = 0; for (int i = 0; i < 65536; i++) if (round_[i] > 0) { woods++; ringed += fenced[i] > round_[i] * 0.67; }
    CHECK(woods > 300 && !ringed, "%d of %d woods are fenced round", ringed, woods);

    // the works by the line: how high up the walls their windows go
    int works = 0, blank = 0; for (int i = 0; i < sc.bldSec[sc.nsec]; i++) {
        const SceneBuilding& b = sc.blds[i]; if (b.type != B_INDUSTRIAL || b.levels < 2 || b.n < 3) continue; const float* q = sc.bpts + b.first * 2; double ss, ll; route_locate(rd, q[0], q[1], ss, ll); if (fabs(ll) > 60) continue;
        static MeshBuilder mb; mb.clear(); building_emit(mb, rd, b, q, route_frame(rd, ss).p, false, false, nullptr, true); double lo = 1e9, hi = -1e9, pane = -1e9;
        for (int k = 0; k < mb.v.n; k++) { const Vertex& v = mb.v[k]; lo = fmin(lo, v.p[1]); hi = fmax(hi, v.p[1]); if (mark_of(sqrt(v.n[0] * v.n[0] + v.n[1] * v.n[1] + v.n[2] * v.n[2])) >= WIN_PANE) pane = fmax(pane, v.p[1]); }
        mb.clear(); if (pane < -1e8) continue; works++; blank += hi - pane > 4.5; if (hi - pane > 4.5) printf("works at %.3f mi %+.0f m, %d storeys: foot %.1f, highest pane %.1f, top %.1f\n", ss / 1609.344, ll, b.levels, lo, pane, hi);
    }
    CHECK(works > 5 && !blank, "works by the line: %d, their top storey without windows %d", works, blank);
    printf("streets over our tracks: %d ways; bridges' side walls: %d pieces; woods: %d, ringed %d; works by the line: %d, blank above %d\n", ways, walls, woods, ringed, works, blank);
}
// What is out of the picture is not drawn (draw_run, src/sim.cpp): the same views with everything drawn that is loaded must be the same to the pixel, and at half the triangles or so.
static void test_only_what_is_seen() {
    extern bool SIM_DRAW_ALL; const int W = 200, H = 112; static unsigned char all[200 * 112 * 4]; sim_init(); Sim& s = sim_get(); int views = 0, differ = 0; double sent[2] = {0, 0};
    const struct { double mile, hour; int south; } AT[] = {{92.4, 13, 1}, {86.74, 21.5, 1}}; const struct { int camera; double yaw, pitch; } LOOK[] = {{CAM_CAB, 0, 0}, {CAM_CAB, 1.3, -0.3}, {CAM_SIDE, 2.6, 0.2}, {CAM_COACH, -1.5, 0}};
    for (const auto& a : AT) {
        sim_configure(a.south ? 27 : 0, a.south ? 0 : 27, 1950, 157, a.hour * 3600, 1); s.train.s = a.mile * 1609.344; s.train.dir = a.south ? -1 : 1; s.train.v = 0; world_update(s.world, s.train.s, 0); sim_step(0.02);
        for (const auto& l : LOOK) {
            s.camera = l.camera; s.lookYaw = l.yaw; s.lookPitch = l.pitch; SIM_DRAW_ALL = true; sim_draw(W, H); memcpy(all, soft_pixels(), sizeof all); sent[0] += soft_triangles_sent(); SIM_DRAW_ALL = false; sim_draw(W, H); sent[1] += soft_triangles_sent();
            views++; int off = 0; for (int i = 0; i < W * H * 4; i++) off += all[i] != soft_pixels()[i]; differ += off != 0;
        }
    }
    s.camera = CAM_CAB; s.lookYaw = s.lookPitch = 0;
    CHECK(!differ, "%d of %d views lack something that is in the picture", differ, views); CHECK(sent[1] < 0.7 * sent[0], "what is out of the picture is drawn: %.2f M triangles a view of %.2f M loaded", sent[1] / views / 1e6, sent[0] / views / 1e6);
    printf("what is seen: %d views the same, %.2f M triangles of %.2f M loaded drawn for each\n", views - differ, sent[1] / views / 1e6, sent[0] / views / 1e6);
}
// The simulator set up, and a run, by pieces, as the page's loading screen has it done (0.3.5): the share done only grows and reaches 1, no one piece is much of it, no run is set up that was not asked for, and what stands at the
// end is what stands when it is all done at once. At the lowest quality, to be quicker
static void test_by_pieces() {
    static unsigned char pic[160 * 90 * 4]; int held[3] = {0, 0, 0}, sections = 0; sim_quality(0);
    for (int way = 0; way < 2; way++) {
        const bool pieces = way == 0; int n[2] = {0, 0}; double jump = 0; bool back = false;
        auto run = [&](int k) { if (!pieces) return; double last = 0; for (double d = 0; d < 1; n[k]++) { d = sim_piece(); back |= d < last; if (k && d - last > jump) jump = d - last; last = d; } };
        sim_by_pieces(pieces); sim_init(); run(0); Sim& s = sim_get(); if (pieces) CHECK(s.world.loadedCount == 0 && !s.stations.id, "a run nobody asked for was set up: %d sections", s.world.loadedCount);
        sim_other_trains(true); sim_configure(27, 0, 1950, 200, 9 * 3600, 1); run(1); sim_by_pieces(false); sim_draw(160, 90);
        const int got[3] = {sim_mesh_count(), s.world.loadedCount, s.world.tilesLoaded};
        if (pieces) {
            CHECK(!back && n[0] > 100 && n[1] > 100, "by pieces: the share done went back, or few pieces: %d and %d", n[0], n[1]); CHECK(jump < 0.08, "by pieces: one piece was %.0f%% of a run's setting-up", jump * 100);
            for (int i = 0; i < 160 * 90 * 4; i++) pic[i] = soft_pixels()[i]; for (int i = 0; i < 3; i++) held[i] = got[i]; sections = got[1];
        } else {
            int off = 0; for (int i = 0; i < 160 * 90 * 4; i++) off += pic[i] != soft_pixels()[i];
            CHECK(got[0] == held[0] && got[1] == held[1] && got[2] == held[2] && !off, "by pieces and at once: meshes %d %d, sections %d %d, tiles %d %d, %d bytes of the picture", held[0], got[0], held[1], got[1], held[2], got[2], off);
        }
    }
    sim_other_trains(false); sim_quality(3); printf("set up by pieces as at once: %d sections\n", sections);
}
// The ground as it is laid at a few places: the highest of its triangles over each (test_culverts)
static struct { double x, z, y, want; int what; } LAID[1000]; static int nlaid = 0;      // (what: 0 in a culvert's notch, whose floor lies at `want`; 1 behind its wall, where the bank stood so high; 2 over a stream's water, whose level that is)
static void laid_tri(V3 a, V3 b, V3 c, Col, Col, Col, int kind) {
    if (kind) return;
    const double den = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z), x0 = fmin(a.x, fmin(b.x, c.x)), x1 = fmax(a.x, fmax(b.x, c.x)), z0 = fmin(a.z, fmin(b.z, c.z)), z1 = fmax(a.z, fmax(b.z, c.z)); if (fabs(den) < 1e-9) return;
    for (int k = 0; k < nlaid; k++) {
        auto& q = LAID[k]; if (q.x < x0 || q.x > x1 || q.z < z0 || q.z > z1) continue;
        const double u = ((b.z - c.z) * (q.x - c.x) + (c.x - b.x) * (q.z - c.z)) / den, v = ((c.z - a.z) * (q.x - c.x) + (a.x - c.x) * (q.z - c.z)) / den; if (u < -1e-6 || v < -1e-6 || u + v > 1 + 1e-6) continue;
        q.y = fmax(q.y, u * a.y + v * b.y + (1 - u - v) * c.y);
    }
}
// The deep ravines that pass under the line (data/culverts_1950.json), and the streams: each has a mouth on both sides of the tracks. Since 0.3.58 (the owner, 2 January 2027: they "extrude the land/embankment out instead of cut into it") its
// concrete stands in a notch cut into the bank: the wall as far in as the bank is as high as it is, clear of the rails and no higher than the way over it; its floor at the foot of the bank on the ground as it is drawn (or under the water there);
// in the notch the ground is gone down to the floor, behind the wall it lies as it did; and no wing stands out over the ground at its end. Where a stream passes under us the mouth stands on its middle line, its opening is at least as wide as the
// water, and no earth lies over that from the wall to a few metres beyond the bank's foot (the owner, 2 January 2027: "the water does not run to the hole in the culvert"); a stream that runs on in a pipe has a mouth on its one side. Until 0.3.3 a ditch ended at the bank (Wilson Park Creek, 88.38 mi); from 0.3.4 to 0.3.6 every shallow one
// had a culvert too, and a street that came to such a ravine went down into it: it crosses level now, with a culvert of its own. And no crop stands in one.
static void test_culverts() {
    sim_init(); World& w = sim_get().world; const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const int N = CULVERT_NUMBERS; static double o[CULVERT_NUMBERS * 200]; int mouths = 0, less = 0, lifted = 0, high = 0, near = 0, shallow = 0, streets = 0, sag = 0, bare = 0, crops = 0, proud = 0, filled = 0, dug = 0, covered = 0, narrow = 0, water = 0; double where = 0;
    for (int c = 0; c < NCULVERTS; c++) {
        const CulvertAt& C = CULVERTS[c]; if (C.kind == CULVERT_NONE) continue; double s, lat; route_locate(rd, C.x, C.z, s, lat); CHECK(fabs(lat) < 3, "culvert %d lies %.1f m from our track", c, lat);
        const double s0 = floor(s / 200) * 200; const int n = world_culverts(w, s0, s0 + 200, o, 200); int side[2] = {0, 0}; double off, level, half; const Frame mid = route_frame(rd, s); bool stream = false; for (double a = -30; a <= 30 && !stream; a += 1) stream = stream_at(mid.p.x + mid.t.x * a, mid.p.z + mid.t.z * a, 4, off, level, half);
        nlaid = 0;
        auto lay = [&](double x, double z, double want, int what) { if (nlaid < 1000) LAID[nlaid++] = {x, z, -1e9, want, what}; };
        for (int i = 0; i < n; i++) {
            const double* q = o + i * N; if (fabs(q[0] - s) > 27 && q[6] == 0) continue; const Frame f = route_frame(rd, q[0]); const V3 p = f.p + f.r * q[1], out = {q[12], 0, q[13]}; const double g = world_stand(rd, p.x, p.z); const bool wet = q[11] > -1e8; mouths++;
            if (wet ? q[2] > q[11] - 0.1 : fabs(q[2] - g) > 0.06) { lifted++; where = q[0]; printf("a culvert's floor at %.3f mi: %.2f, the ground %.2f, the water %.2f\n", q[0] / 1609.344, q[2], g, q[11]); }
            if (q[9] > q[5] + 0.15) { high++; where = q[0]; printf("a culvert's wall at %.3f mi: %.2f over the way\n", q[0] / 1609.344, q[9] - q[5]); }
            if (q[9] < q[10] - 0.05 || q[9] > q[10] + 0.75 || q[14] > (wet ? 1.0 : 0.5) || q[7] > q[8] - 0.3) { proud++; where = q[0]; printf("a culvert at %.3f mi: its wall %.2f over the bank, its wings' ends %.2f over the ground, %.1f m in from the bank's foot\n", q[0] / 1609.344, q[9] - q[10], q[14], q[8] - q[7]); }
            for (int k = 0; k < 2; k++) { const V3 at = p - out * ((q[8] - q[7]) * (k ? 0.75 : 0.35)); lay(at.x, at.z, q[2], 0); }
            if (const V3 at = p - out * (q[8] - q[7] + 1.2); q[6] == 0) lay(at.x, at.z, world_stand(rd, at.x, at.z), 1);      // (in our own bank)
            if (double o1, l1, h1; stream_at(p.x, p.z, 12, o1, l1, h1)) {
                const V3 along = {-out.z, 0, out.x}; double a = 0, wide = 6; if (q[4] < 2 * h1) { narrow++; where = q[0]; }
                for (double d = q[7] + 0.15; d < q[8] + 3.5; d += 0.4, wide = 0.6) {
                    const V3 m = p - out * (q[8] - d); double most = 1e9, l = 0, h = 0; for (double b = a - wide, to = a + wide; b <= to; b += 0.1) if (stream_at(m.x + along.x * b, m.z + along.z * b, 12, o1, l1, h1) && o1 < most) { most = o1; a = b; l = l1; h = h1; }
                    for (int e = -1; e <= 1 && most < 0; e++) { const V3 at = m + along * (a + e * (h - 0.1)); lay(at.x, at.z, l, 2); }
                }
            }
            if (q[6] > 0) continue;
            side[q[1] > 0]++; if (q[7] < q[15] + 0.3 || (q[1] > 0 ? q[1] < 3.8 : q[1] > route_left(rd, q[0]) - 3.8)) { near++; where = q[0]; }
        }
        WORLD_AUDIT_TRI = laid_tri; world_audit(w, s0, s0 + 199); WORLD_AUDIT_TRI = nullptr;
        for (int k = 0; k < nlaid; k++) {
            const auto& q = LAID[k]; if (q.y < -1e8) continue; const double over = q.y - q.want; if (q.what == 2) { water++; if (over > -0.02) { covered++; where = s; } continue; }
            if (q.what ? fabs(over) > (stream ? 0.35 : 0.05) : over > 0.35) { filled++; where = s; printf("the ground about a culvert at %.3f mi: %s %.2f\n", s / 1609.344, q.what ? "behind its wall it is out by" : "in its notch it stands over the floor by", over); } else dug++;      // (a stream's channel is laid in pieces up to 2.5 m wide)
        }
        for (int k = 0; k < 2; k++) {                            // (a stream that runs on in a pipe on one side: no mouth there)
            bool runs = !stream; for (double out = 12; out <= 20 && !runs; out += 2) for (double a = -20; a <= 20 && !runs; a += 1) { const V3 at = mid.p + mid.r * (k ? out : -out) + mid.t * a; runs = stream_at(at.x, at.z, 0, off, level, half); }
            if (runs && !side[k]) { less++; where = s; printf("the culvert at %.3f mi has no mouth on the %s side\n", s / 1609.344, k ? "right" : "left"); }
        }
        for (int sd = 0; sd < 2; sd++) {
            // how deep it lies 12 to 45 m out, below the lower of the two shoulders 8 to 44 m to its sides
            const float* e = RAVINE + C.from[sd] * 2; double deep = 0; int at = 0;
            for (int i = 0; i + 1 < C.n[sd]; i++) {
                const double dx = e[i * 2 + 2] - e[i * 2], dz = e[i * 2 + 3] - e[i * 2 + 1], L = sqrt(dx * dx + dz * dz);
                for (double a = 0; a < L; a += 5) {
                    const double x = e[i * 2] + dx * a / L, z = e[i * 2 + 1] + dz * a / L; double s1, l1; route_locate(rd, x, z, s1, l1); const int f = field_at(x, z);
                    if (f && field_crop(f) != CROP_WOODS && !(i + 2 == C.n[sd] && a > L - 10)) { crops++; where = s1; }      // (its last metres apart: the fields close again where it ends)
                    if (fabs(l1) < 12 || fabs(l1) > 45) continue; double low = 1e9, up[2] = {-1e9, -1e9};
                    for (double v = -44; v <= 44; v += 2) { const double g = world_ground(rd, x - dz * v / L, z + dx * v / L); if (fabs(v) <= 6) low = fmin(low, g); if (fabs(v) >= 8) up[v > 0] = fmax(up[v > 0], g); }
                    deep += fmin(up[0], up[1]) - low; at++;
                }
                // the streets that cross it: level, and with a mouth on each side
                for (int r = 0; r < sc.roadSec[sc.nsec]; r++) {
                    const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK))) continue; const float* q = sc.rpts + road.first * 2;
                    for (int k = 0; k + 1 < road.n; k++) {
                        const double ux = q[k * 2 + 2] - q[k * 2], uz = q[k * 2 + 3] - q[k * 2 + 1], det = ux * dz - uz * dx, W = sqrt(ux * ux + uz * uz); if (fabs(det) < 1e-6) continue;
                        const double t = ((e[i * 2] - q[k * 2]) * dz - (e[i * 2 + 1] - q[k * 2 + 1]) * dx) / det, u = ((e[i * 2] - q[k * 2]) * uz - (e[i * 2 + 1] - q[k * 2 + 1]) * ux) / det; if (t < 0 || t >= 1 || u < 0 || u >= 1) continue;
                        const double x = q[k * 2] + ux * t, z = q[k * 2 + 1] + uz * t; double rim[2] = {-1e9, -1e9}, low = world_ground(rd, x, z); for (double v = 2; v <= 40; v += 2) for (int d = 0; d < 2; d++) rim[d] = fmax(rim[d], world_ground(rd, x + ux / W * (d ? v : -v), z + uz / W * (d ? v : -v)));
                        if (fmin(rim[0], rim[1]) - low < 1.5) continue;      // (no more than a dip there)
                        streets++; const double y = world_road_ground(w, x, z, true); if (y < fmin(rim[0], rim[1]) - 0.6) { sag++; where = s; printf("a street sinks into the ravine at %.2f mi: %.2f, its rims %.2f and %.2f\n", s / 1609.344, y, rim[0], rim[1]); }
                        double rs, rl; route_locate(rd, x, z, rs, rl); const double a0 = floor(rs / 200) * 200; const int m = world_culverts(w, a0, a0 + 200, o, 200); int two = 0; for (int j = 0; j < m; j++) if (o[j * N + 6] > 0 && fabs(o[j * N] - rs) < 32 && fabs(o[j * N + 1] - rl) < 32) two++; if (two < 2) { bare++; where = rs; }
                    }
                }
            }
            if (at && deep / at < 2.0 && !stream) { shallow++; where = s; }      // (a stream passes under us however low its banks are)
        }
    }
    CHECK(NCULVERTS > 0 && !less && !lifted && !high && !near && !shallow && !sag && !bare && !crops && !proud && !filled && dug > mouths && !covered && !narrow && water > 500, "%d culverts: %d without a mouth on a side, %d mouths off the ground, %d walls higher than the way, %d standing out of their bank, %d places with earth in a notch or none behind it, %d by the rails, %d at a shallow ditch; %d places of %d with earth over a stream's water, %d openings narrower than it; streets over a ravine: %d sink into it, %d without a culvert; %d places with a crop in one (the last at %.2f mi)", NCULVERTS, less, lifted, high, proud, filled, near, shallow, covered, water, narrow, sag, bare, crops, where / 1609.344);
    printf("culverts: %d, with %d mouths; the water looked at in %d places; streets over a deep ravine: %d\n", NCULVERTS, mouths, water, streets);
}
// A bridge tender's house: a small one of the map's by a street's bridge. It stands over the water, with its floor above the deck and its walls down in the river (tender_floor, src/world.cpp): the only building that may.
static bool tenders_house(const SceneData& sc, const SceneBuilding& B) {
    const float* q = sc.bpts + B.first * 2; double x = 0, z = 0, area = 0; for (int k = 0; k < B.n; k++) { const int j = (k + 1) % B.n; x += q[k * 2] / B.n; z += q[k * 2 + 1] / B.n; area += (double)q[k * 2] * q[j * 2 + 1] - (double)q[j * 2] * q[k * 2 + 1]; }
    if (B.levels > 2 || fabs(area) / 2 > 60) return false;
    for (int i = 0; i < sc.roadSec[sc.nsec]; i++) {
        const SceneRoad& r = sc.roads[i]; if (!(r.flags & ROAD_BRIDGE)) continue; const float* p = sc.rpts + r.first * 2;
        for (int k = 0; k + 1 < r.n; k++) { const double dx = p[k * 2 + 2] - p[k * 2], dz = p[k * 2 + 3] - p[k * 2 + 1], u = fmax(0, fmin(1, ((x - p[k * 2]) * dx + (z - p[k * 2 + 1]) * dz) / fmax(dx * dx + dz * dz, 1e-9))); if (hypot(p[k * 2] + dx * u - x, p[k * 2 + 1] + dz * u - z) < 24) return true; }
    }
    return false;
}
// The streams that lie in channels of their own (src/streams.h, data/streams_1950.json; 2 January 2027): none runs uphill; the ground as it is drawn lies under the water everywhere but at the banks laid across it, our track's,
// another railroad's or a street's; each ends in another water, in the lake or where the land ends, and not in the open; no building stands in one. And none of the lakes that were dug since 1950 is drawn.
static void test_streams() {
    sim_init(); const World& w = sim_get().world; const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const StreamSeg* g; const int n = stream_segs(&g), *l; int up = 0, dry = 0, loose = 0, built = 0, places = 0, open = 0; double at[2] = {0, 0}, miles = 0;
    auto near_way = [&](double x, double z) {                    // is a bank laid across about there
        for (int i = 0; i < NBRANCH_RAILS; i++) if (!(BRANCH_RAILS[i].kind & 1) && hypot(BRANCH_RAILS[i].x - x, BRANCH_RAILS[i].z - z) < 24) return true;
        for (int r = 0; r < sc.roadSec[sc.nsec]; r++) { const SceneRoad& R = sc.roads[r]; if (R.kind > 3) continue; const float* q = sc.rpts + R.first * 2; for (int k = 0; k + 1 < R.n; k++, q += 2) { const double dx = q[2] - q[0], dz = q[3] - q[1], u = fmin(1, fmax(0, ((x - q[0]) * dx + (z - q[1]) * dz) / fmax(dx * dx + dz * dz, 1e-9))); if (hypot(q[0] + dx * u - x, q[1] + dz * u - z) < R.width / 2 + 16) return true; } }
        return false;
    };
    for (int i = 0; i < n; i++) {
        const StreamSeg& e = g[i]; miles += hypot(e.bx - e.ax, e.bz - e.az) / 1609.344; if (e.by > e.ay + 0.011) { up++; at[0] = e.ax; at[1] = e.az; }
        double s, lat; const double x = (e.ax + e.bx) / 2, z = (e.az + e.bz) / 2; route_locate(rd, x, z, s, lat); if (fabs(lat) < 22) continue; if (fabs(lat) < 120) world_stand_ready(w, s - 20, s + 20);
        for (int k = -1; k <= 1; k++) {
            const double L = hypot(e.bx - e.ax, e.bz - e.az), h = (e.ah + e.bh) / 2 * 0.8 * k, px = x - (e.bz - e.az) / L * h, pz = z + (e.bx - e.ax) / L * h, y = (e.ay + e.by) / 2; double lv = 0, off, half; if (!stream_at(px, pz, 0, off, lv, half)) continue;
            places++; if (world_stand(rd, px, pz) > fmin(lv, y) - 0.03 && !near_way(px, pz)) { dry++; at[0] = px; at[1] = pz; }
        }
    }
    for (int i = 0; i < n; i++) if (i + 1 == n || g[i + 1].line != g[i].line) {
        const double x = g[i].bx, z = g[i].bz; bool in = false; for (int dz = -2; dz <= 2 && !in; dz++) for (int dx = -2; dx <= 2 && !in; dx++) { double y; const double px = x + dx * 15, pz = z + dz * 15; in = world_mapped_water(rd, px, pz) || shore_land_at(px, pz, y) != SHORE_LAND; const int m = stream_cell(px, pz, &l); double w0, h0; for (int k = 0; k < m && !in; k++) in = g[l[k]].line != g[i].line && stream_foot(g[l[k]], px, pz, w0, h0) < h0 + 2; }
        if (double s0, l0; !in) { route_locate(rd, x, z, s0, l0); in = fabs(l0) < 6; }      // (into a pipe under our own track: PIPED, tools/build_streams.py)
        in = in || near_way(x, z);                               // (or under a street: the last one we have there)
        if (!in && g[i].by > LAKE_SURFACE + 1.0) { double s, lat; route_locate(rd, x, z, s, lat); if (fabs(lat) < 3000) { loose++; at[0] = x; at[1] = z; } else open++; }
    }
    for (int b = 0; b < sc.bldSec[sc.nsec]; b++) { const SceneBuilding& B = sc.blds[b]; const float* q = sc.bpts + B.first * 2; double x = 0, z = 0; for (int k = 0; k < B.n; k++) { x += q[k * 2] / B.n; z += q[k * 2 + 1] / B.n; } if (stream_wet(x, z) && !tenders_house(sc, B)) { built++; at[0] = x; at[1] = z; } }
    CHECK(n > 5000 && !up && !dry && !loose && !built, "streams: %d pieces; %d run uphill, %d places of %d under the ground, %d ends in the open, %d buildings in one (the last at %.0f, %.0f)", n, up, dry, places, loose, built, at[0], at[1]);
    printf("streams: %.0f miles, %d places looked at\n", miles, places);
}
// The docks of Milwaukee's rivers and canals and of the Chicago River downtown (DOCKS, src/world.cpp; 2 January 2027; the project owner: "major jaggies under bridge in milwaukee"; "Chicago docks first"): between their walls the water lies without
// a hole and no ground stands over it; the land beside them stands clear of it, as high as what is set on it takes it to be; and no track goes over that water but on a bridge. The strip beside our own track and the wide ground alike, about the
// viaduct in Milwaukee and the crossing at Wells Street in Chicago; and where the walls end and the river goes on without them, no hole, and no ground in the opening.
static void test_docks() {
    WORLD_NO_BUILD = true; sim_init(); WORLD_NO_BUILD = false; Sim& s = sim_get(); const RouteData& rd = *s.world.route; int over = 0, bare = 0; double at[2] = {0, 0};
    for (int i = 0; i < NBRANCH_RAILS; i++) { const SceneRail& r = BRANCH_RAILS[i]; if (stream_dock(r.x, r.z) >= -0.5) continue; over++; if (!(r.kind & 1)) { bare++; at[0] = r.x; at[1] = r.z; } }
    CHECK(over > 30 && !bare, "tracks over the water between docks: %d points, %d without a bridge (the last at %.0f, %.0f)", over, bare, at[0], at[1]);
    double wells, lat; route_locate(rd, 3290, 14672, wells, lat); const struct { const char* name; double s0, s1, l0, l1; } PLACES[] = {{"Milwaukee", 149300, 150300, -650, 450}, {"Chicago", wells - 400, wells + 400, -650, 650}};
    for (const auto& P : PLACES) {
        int hole = 0, dry = 0, low = 0, off = 0, wet = 0, land = 0; double most = 0;
        nspots = 0; for (double q = P.s0 + 2; q < P.s1 && nspots < 24000; q += 7.1) for (double l = P.l0; l <= P.l1; l += 7.1) { const Frame f = route_frame(rd, q); const V3 p = f.p + f.r * l; SPOTS[nspots++] = {p.x, p.z, -1e9, -1e9}; }
        qsort(SPOTS, nspots, sizeof SPOTS[0], spot_order); for (int h = 0, k = 0; h <= 4096; h++) { while (k < nspots && spot_bin(SPOTS[k].x, SPOTS[k].z) < h) k++; spot_at[h] = k; }
        WORLD_AUDIT_TRI = spot_tri; world_audit(s.world, P.s0 - 700, P.s1 + 700); WORLD_AUDIT_TRI = nullptr; world_stand_ready(s.world, P.s0, P.s1);
        for (int k = 0; k < nspots; k++) {
            const auto& q = SPOTS[k]; const double d = stream_dock(q.x, q.z);
            if (d < -1.5) { wet++; if (q.water < LAKE_SURFACE) { hole++; at[0] = q.x; at[1] = q.z; } if (q.land > q.water) { dry++; at[0] = q.x; at[1] = q.z; } }
            else if (d > 1 && d < 20) { land++; if (q.land < LAKE_SURFACE + 0.7 || q.water > q.land) { low++; at[0] = q.x; at[1] = q.z; } const double e = fabs(world_stand(rd, q.x, q.z) - q.land); most = fmax(most, e); if (e > 0.2) { off++; at[0] = q.x; at[1] = q.z; } }
        }
        CHECK(wet > 1500 && land > 1000 && !hole && !dry && !low && off * 100 < land, "the docks of %s: %d places in the water, %d without any, %d with ground over it; %d beside it, %d as low as the water, %d where things stand otherwise (%.2f m at most; the last at %.0f, %.0f)", P.name, wet, hole, dry, land, low, off, most, at[0], at[1]);
        printf("the docks of %s: %d places in the water, %d on the land beside it\n", P.name, wet, land);
    }
    // (and every one of those waters to its last corner, the wide ground's tiles alone, 100 m and more from our track: in the Milwaukee River pieces of land stood by the shore of 1950, off the walls, out of reach of the above)
    const StreamPool* W; const int nw = stream_pools_got(&W); int far = 0, gaps = 0, lumps = 0;
    for (int n = 0; n < nw; n++) if (W[n].wall) {
        nspots = 0; for (double x = W[n].x0; x < W[n].x1; x += 8.3) for (double z = W[n].z0; z < W[n].z1 && nspots < 24000; z += 8.3) { double q, l; if (stream_dock(x, z) > -1.5) continue; route_locate(rd, x, z, q, l); if (fabs(l) > 100) SPOTS[nspots++] = {x, z, -1e9, -1e9}; }
        qsort(SPOTS, nspots, sizeof SPOTS[0], spot_order); for (int h = 0, i = 0; h <= 4096; h++) { while (i < nspots && spot_bin(SPOTS[i].x, SPOTS[i].z) < h) i++; spot_at[h] = i; }
        WORLD_AUDIT_TRI = spot_tri; world_audit_about(s.world, (W[n].x0 + W[n].x1) / 2, (W[n].z0 + W[n].z1) / 2, (W[n].x1 - W[n].x0) / 2, (W[n].z1 - W[n].z0) / 2); WORLD_AUDIT_TRI = nullptr;
        for (int i = 0; i < nspots; i++) { const auto& q = SPOTS[i]; far++; if (q.water < LAKE_SURFACE) { gaps++; at[0] = q.x; at[1] = q.z; } if (q.land > q.water) { lumps++; at[0] = q.x; at[1] = q.z; } }
    }
    CHECK(far > 12000 && !gaps && !lumps, "the docks out to their ends: %d places in the water, %d without any, %d with ground over it (the last at %.0f, %.0f)", far, gaps, lumps, at[0], at[1]);
    printf("the docks out to their ends: %d places in the water\n", far);
    // (the openings: every half metre across each, 12 m to either side; the wide ground's tiles alone, far from any track)
    const DockEnd* e; const int n = stream_dock_ends(&e); int ends = 0, open = 0, hole = 0, dry = 0;
    for (int k = 0; k + 1 < n; k += 2) {
        if (!e[k].on) continue; ends += 2;
        const V3 a = {e[k].x, 0, e[k].z}, b = {e[k + 1].x, 0, e[k + 1].z}, t = normalize(b - a), on = {e[k].nx, 0, e[k].nz}; nspots = 0;
        for (double u = 1.3; u < length(b - a) - 1.3 && nspots < 24000; u += 0.5) for (double v = -12; v <= 12; v += 0.5) { const V3 p = a + t * u + on * v; SPOTS[nspots++] = {p.x, p.z, -1e9, -1e9}; }
        qsort(SPOTS, nspots, sizeof SPOTS[0], spot_order); for (int h = 0, i = 0; h <= 4096; h++) { while (i < nspots && spot_bin(SPOTS[i].x, SPOTS[i].z) < h) i++; spot_at[h] = i; }
        WORLD_AUDIT_TRI = spot_tri; world_audit_about(s.world, (a.x + b.x) / 2, (a.z + b.z) / 2, 120, 120); WORLD_AUDIT_TRI = nullptr;
        for (int i = 0; i < nspots; i++) { double away, level, half; const auto& q = SPOTS[i]; if (!stream_at(q.x, q.z, 0, away, level, half) || away > -1) continue; open++; if (q.water < LAKE_SURFACE) { hole++; at[0] = q.x; at[1] = q.z; } if (q.land > q.water) { dry++; at[0] = q.x; at[1] = q.z; } }
    }
    CHECK(ends == 6 && open > 5000 && !hole && !dry, "where the docks' walls end: %d ends, %d places in the water, %d without any, %d with ground over it (the last at %.0f, %.0f)", ends, open, hole, dry, at[0], at[1]);
    printf("where the docks' walls end: %d places in the water of %d openings; %d points of track over the water between docks\n", open, ends / 2, over);
}
// Road vehicles that cross under the 6th Street viaduct in Milwaukee (93.0 to 93.6 mi) stay on the ground. Until 0.3.3 a street there took the viaduct's deck for its own level, and its
// traffic climbed 9 m into the air and drove across our bridge.
static void test_under_the_viaduct() {
    WORLD_NO_BUILD = true; sim_init(); Sim& s = sim_get(); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; double most = 0, where = 0; int seen = 0;
    sim_configure(27, 0, 1950, 157, 15 * 3600, 1); s.train.s = 150200; s.train.v = 0; s.train.lever = -1;
    for (int k = 0; k < 240; k++) {
        sim_step(0.25); s.train.s = 150200; s.train.v = 0;
        for (int i = 0; i < traffic_count(*s.traffic); i++) {
            if (!traffic_active(*s.traffic, i)) continue; V3 fw; const V3 p = traffic_car(*s.traffic, sc, i, fw); double q, lat; if (fabs(p.x - route_frame(rd, 150200).p.x) > 500 || fabs(p.z - route_frame(rd, 150200).p.z) > 500) continue;
            route_locate(rd, p.x, p.z, q, lat); if (q < 149600 || q > 150560 || fabs(lat) > 60) continue; const V3 t = route_frame(rd, q).t; if (fabs(fw.x * t.x + fw.z * t.z) > 0.8) continue;
            const double up = p.y - world_ground(rd, p.x, p.z); seen++; if (up > most) { most = up; where = q; }
        }
    }
    CHECK(seen > 50 && most < 1.5, "under the 6th Street viaduct: a vehicle %.1f m over the ground at %.2f mi (%d sightings)", most, where / 1609.344, seen);
    printf("vehicles across the 6th Street viaduct's line: %d sightings, %.1f m over the ground at most\n", seen, most); WORLD_NO_BUILD = false;
}
// The computer's trains ahead of the player's Electroliner on its own track keep their runs (src/nsl.cpp; the owner, 29 December 2026: "it's fine
// if a flat out run catches up but a timetable run doesn't"). Kept to its timetable (its front where the timetable has it, between each stop and
// the next, from Milwaukee to Howard Street) a southbound Electroliner comes upon no train within 60 m: Nos. 800 and 804. And at the limits,
// braking for nobody, the trains ahead are still there to be come upon: four quarter-hour runs that ended in one before 0.3.0 (from 0.3.0 to
// 0.3.19 they were taken off the line for the player's train, and none was met).
static void test_out_of_the_way() {
    WORLD_NO_BUILD = true; sim_init(); sim_other_trains(true); Sim& s = sim_get(); const RouteData& rd = *s.world.route; int ahead = 0, kept = 0, flat = 0;
    auto watch = [&](double front, double& nearest, int& who) {
        for (int k = 0; k < NSL_MAX_TRAINS; k++) {
            double f, fv, len; int d; if (!nsl_train(s.nsl, k, f, d, fv, len) || d > 0 || s.nsl.trains[k].clear || s.nsl.trains[k].aside) continue;
            const double before = front - (f + len), behind = f - (front + TRAIN_LENGTH), gap = fmax(before, behind);      // from my front to its rear; from its front to my rear
            if (before > 0 && before < 3500) ahead++;
            if ((gap < 0 || before > 0) && gap < nearest) { nearest = gap; who = s.nsl.trains[k].no; }
        }
    };
    const int TIMED[] = {800, 804};
    for (int no : TIMED) {
        const TtTrain* T = nullptr; for (int i = 0; i < TT_NTRAINS; i++) if (TT_TRAINS[i].no == no && TT_TRAINS[i].dir < 0) T = &TT_TRAINS[i];
        CHECK(T != nullptr, "No. %d is not in the timetable", no); if (!T) continue;
        const TtStop* st = TT_STOPS + T->first; sim_player_train(no); sim_configure(26, 0, 1950, 157, st[0].t, 1); double nearest = 1e9; int who = 0, leg = 0; double front = st[0].s;
        for (double t = st[0].t; front > ROUTE_HOWARD + 400 && leg + 1 < T->n; t += 1.0) {
            while (leg + 2 < T->n && t >= st[leg + 1].t) leg++;
            const double u = fmin(fmax((t - st[leg].t) / fmax(st[leg + 1].t - st[leg].t, 1), 0.0), 1.0), was = front; front = st[leg].s + (st[leg + 1].s - st[leg].s) * u;
            sim_step(1.0); s.train.s = front; s.train.v = front - was; s.train.dir = -1; watch(front, nearest, who);
            if (u >= 1 && leg + 2 >= T->n) break;
        }
        CHECK(nearest > 60, "No. %d kept to its timetable: No. %d on its own track, %.0f m away at the nearest", no, who, nearest); kept += nearest < 60;
        CHECK(front < ROUTE_HOWARD + 3000, "No. %d by its timetable reached only mile %.1f", no, front / 1609.344);
    }
    sim_player_train(0);
    const struct { double mile, hour; } RUNS[] = {{56, 16.475}, {36, 7.28}, {36, 11.285}, {36, 12.29}};      // (southbound: only one passing track on the whole way)
    for (const auto& run : RUNS) {
        sim_configure(26, 0, 1950, 157, run.hour * 3600, 1); s.train.s = run.mile * 1609.344; s.train.dir = -1; s.train.v = 0; double nearest = 1e9; int who = 0;
        for (double t = 0; t < 960 && s.train.s > ROUTE_HOWARD + 400; t += 0.5) {
            const double v = fmin(fmin(sim_limit_at(s.train.s, -1), 40) * 0.95, t * 0.6), front = s.train.s - v * 0.5; sim_step(0.5); s.train.s = front; s.train.v = -v; s.train.dir = -1; watch(front, nearest, who);
        }
        flat += nearest < 60;
        CHECK(s.train.s < (run.mile - 14) * 1609.344, "southbound from mile %.0f: reached only mile %.1f", run.mile, s.train.s / 1609.344);
    }
    CHECK(flat >= 1, "at the limits no train was come upon in %d runs: are trains taken off the line for the player's again?", (int)(sizeof RUNS / sizeof *RUNS));
    printf("trains on the player's track: kept to the timetable %d runs, %d met; at the limits %d runs, %d met; one in sight ahead for %.0f s\n", (int)(sizeof TIMED / sizeof *TIMED), kept, (int)(sizeof RUNS / sizeof *RUNS), flat, ahead * 0.5);
    WORLD_NO_BUILD = false; (void)rd;
}
// A short run for the quick check: out of the first station and a kilometre up the line,
// drawing as it goes, with the same watch on meshes and loaded ground as the full drive.
static void test_short_run() {
    sim_init();
    Sim& s = sim_get();
    int base = soft_live_meshes() - sim_mesh_count();
    double start = s.train.s;
    for (int f = 0; f < 2400 && s.train.s < start + 1000; f++) {
        s.train.lever = s.train.v < 18 ? 1 : 0;
        if (f % 30 == 0) sim_frame(1.0 / 30, 96, 54); else sim_step(1.0 / 30);
        CHECK(soft_live_meshes() == base + sim_mesh_count(), "mesh leak");
        CHECK(s.world.sections[(int)(s.train.s / SECTION_LEN)].loaded, "section under the train not loaded");
        CHECK(s.train.v == s.train.v && s.train.s == s.train.s, "NaN");
    }
    CHECK(s.train.s > start + 900 && soft_triangles_drawn() > 1000, "short run reached %.0f m, drew %ld triangles", s.train.s - start, soft_triangles_drawn());
    printf("short run: %.0f m\n", s.train.s - start);
}

// A CTA train round the Loop: down Wells, along Van Buren, round the curve at Tower 12 and up
// Wabash. Its cars must stay one car's length apart all the way, it must turn northward, and it
// must not stop at Roosevelt Road's end of North Shore service.
static void test_cta_loop() {
    sim_init();
    Sim& s = sim_get();
    sim_consist_cta(4); sim_configure(0, 3, 1950, 157, 8 * 3600, 1);
    const RouteData& rd = *s.world.route;
    s.train.s = 10600; s.train.dir = -1; s.loopTurned = false;
    double worst = 0; bool turned = false;
    for (int q = 0; q < 6000; q++) {
        s.train.v = 8; s.train.lever = 0; sim_step(0.1);
        for (int c = 0; c + 1 < 4; c++) {
            int ta, tb; Placement A = cta_player_car(rd, c, &ta), B = cta_player_car(rd, c + 1, &tb);
            worst = m_max(worst, m_abs(length(A.o - B.o) - (CTA_CAR_L + CTA_CAR_GAP)));
        }
        if (s.train.dir > 0) turned = true;
        if (turned && s.train.s > 10100) break;
    }
    CHECK(turned && s.train.s > 10100, "CTA train round the Loop: turned %d, reached %.0f", turned, s.train.s);
    CHECK(worst < 2.0, "CTA train round the Loop: car spacing off by %.2f m", worst);
    sim_consist_cta(0);
    printf("CTA train round the Loop: car spacing within %.2f m\n", worst);
}

// One segment, driven in full between two stops (by their index along the line), either way:
// `test segment FROM TO`. The same watch as the long drive, without driving the rest.
// Roosevelt Road: a North Shore train at the end of its run south is turned on the centre track by the
// computer when its motorman changes ends: south over the switch into the centre track, a pause, the
// other cab, and north over the other switch to the northbound platform, where it is the player's
// again. The train moves along the rails all the way: no car ever steps sideways.
// What is heard: the driven train's own state, and a crossing's bell with the Doppler shift of going by it
static void test_sound() {
    sim_init();
    Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(0, 1, 1950, 157, 9 * 3600, 1);
    const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene;
    double xs = sc.cross[0].s;
    s.train.s = xs - 500; s.train.dir = 1; s.train.v = 22; s.train.lever = 0.6; s.camera = CAM_CAB;
    double up = 0, down = 0, nearest = 1e9, sideAt = 0; int heardFor = 0, ahead = 0, behind = 0, notUnit = 0; bool wrong = false;
    for (int i = 0; i < 900; i++) {
        s.train.lever = 0.6; sim_step(0.05);
        Frame f = train_frame(s.train, rd, 2.0);
        sound_update(s, f.p + V3{0, 2.5, 0}, f.r, V3{0, 1, 0}, 0.05);
        const float* h = sim_sound();
        // (the power is the motors' load: their current on the point the lever has the controller on, and the brake the brake cylinder's: src/control.h)
        const Control& ct = s.ctl; const double load = ct.point <= 0 ? 0 : ct.point == control_points(ct.kind) && m_abs(s.train.v) >= train_base_speed() ? 1 : m_clamp(ct.amps, 0, 1);
        if (m_abs(h[SND_SPEED] - m_abs(s.train.v)) > 0.01 || (i > 200 && (ct.point != 11 || h[SND_POWER] <= 0)) || m_abs(h[SND_POWER] - load) > 0.01 || m_abs(h[SND_BRAKE] - m_clamp(ct.cyl, 0, 1)) > 0.01 || h[SND_INSIDE] != 1) wrong = true;
        for (int k = 0; k < (int)h[SND_N]; k++) {
            const float* q = h + SND_HEAD + k * SND_W;
            if ((int)q[0] != 1000 || (int)q[1] != SND_CROSSING) continue;
            if (q[2] < nearest) sideAt = q[3];
            heardFor++; nearest = m_min(nearest, (double)q[2]);
            if (m_abs(q[3] * q[3] + q[7] * q[7] + q[8] * q[8] - 1) > 0.02) notUnit++;
            if (s.train.s < xs - 60) { up = m_max(up, (double)q[4]); if (q[8] < -0.7) ahead++; }
            if (s.train.s > xs + 60 && down == 0) down = q[4];
            if (s.train.s > xs + 20 && q[8] > 0.7) behind++;
        }
        if (s.train.s > xs + 200) break;
    }
    CHECK(!wrong, "the driven train's speed, power and brake are reported as they are");
    CHECK(heardFor > 100 && nearest < 12, "the crossing's bell is heard on the way to it and past it: %d frames, nearest %.0f m", heardFor, nearest);
    CHECK(up > 1.04 && up < 1.12 && down > 0.88 && down < 0.96, "its pitch is raised coming up to it and lowered going away (%.3f, %.3f at %.0f m/s)", up, down, m_abs(s.train.v));
    CHECK(ahead > 20 && behind > 5 && sideAt > 0.5 && notUnit == 0, "it is heard ahead coming up to it, from the right going by and behind going away (%d frames ahead, %d behind, %.2f to the right at the nearest, %d off a unit vector)", ahead, behind, sideAt, notUnit);
    // (the bell rings while its key is held, as the horn sounds, and a touch of the key rings it 0.45 s: from 0.3.23; the key turned it on and off before)
    sim_key(KEY_HORN, 1); sim_key(KEY_BELL, 1);
    sound_update(s, train_frame(s.train, rd, 2.0).p, V3{1, 0, 0}, V3{0, 1, 0}, 0.05);
    CHECK(sim_sound()[SND_HORN] == 1 && sim_sound()[SND_BELL] == 1, "the horn sounds and the bell rings while their keys are held");
    sim_key(KEY_HORN, 0); sim_key(KEY_BELL, 0); sim_step(0.2);
    sound_update(s, train_frame(s.train, rd, 2.0).p, V3{1, 0, 0}, V3{0, 1, 0}, 0.05);
    const bool rungOn = sim_sound()[SND_BELL] == 1 && sim_sound()[SND_HORN] == 0;
    sim_step(0.2); sim_step(0.2);
    sound_update(s, train_frame(s.train, rd, 2.0).p, V3{1, 0, 0}, V3{0, 1, 0}, 0.05);
    CHECK(rungOn && sim_sound()[SND_HORN] == 0 && sim_sound()[SND_BELL] == 0, "the horn stops with its key, the bell 0.45 s after a touch of its key");
    CHECK(sim_cab_state() == 2, "the Electroliner's cab as a run begins: the gauges' lamps lit, the cab light out, the fan still, the SIGNAL button out (%d)", sim_cab_state());
    // over a crossover (24.24 mi) each axle knocks once, on the one frog in its way; on the plain track beyond none does; and the
    // Loop's corner, not the switch, is a curve for the wheels to squeal on
    s.train.s = 24.2 * 1609.344; s.train.v = 12; world_update(s.world, s.train.s, 0);
    int knocks = 0, late = 0; double at0 = 0, at1 = 0, curve = 0, corner = 0;
    for (int i = 0; i < 900; i++) {
        s.train.v = 12; sim_step(1.0 / 60);
        sound_update(s, train_frame(s.train, rd, 2.0).p + V3{0, 2.5, 0}, V3{1, 0, 0}, V3{0, 1, 0}, 1.0 / 60);
        const float* h = sim_sound(); const int n = (int)h[SND_KNOCKS]; curve = m_max(curve, (double)h[SND_CURVE]);
        for (int k = 0; k < n; k++) { const float* q = h + SND_KNOCKS + 1 + 3 * k; const double t = i / 60.0 + q[1]; if (q[0] != 0 || q[1] < 0 || q[1] > 1.0 / 60 + 1e-6) late++; if (!knocks++) at0 = t; at1 = t; }
    }
    CHECK(knocks == 2 * TRAIN_TRUCKS && late == 0 && m_abs((at1 - at0) * 12 - (TRUCK_POS[TRAIN_TRUCKS - 1] - TRUCK_POS[0] + 2)) < 0.1, "over a switch each of the train's axles knocks once: %d knocks, the last %.1f m of train after the first", knocks, (at1 - at0) * 12);
    s.train.s = 6.0 * 1609.344; s.train.v = 5;
    for (int i = 0; i < 300; i++) { s.train.v = 5; sim_step(1.0 / 60); sound_update(s, train_frame(s.train, rd, 2.0).p + V3{0, 2.5, 0}, V3{1, 0, 0}, V3{0, 1, 0}, 1.0 / 60); corner = m_max(corner, (double)sim_sound()[SND_CURVE]); }
    CHECK(curve < 0.01 && corner > 0.7, "the wheels are told to squeal on the Loop's corner (%.2f), not straight over a switch (%.2f)", corner, curve);
    // the motors, each where it is: the Electroliner's four motor trucks (the middle one has none), a steel train's cars but its
    // dining car, every 'L' car, a freight's locomotive alone; none at a stand
    auto places = [&](double v, double* first, double* last) {
        s.train.s = 26.0 * 1609.344; s.train.v = v; sound_update(s, train_frame(s.train, rd, 2.0).p + V3{0, 2.5, 0}, V3{1, 0, 0}, V3{0, 1, 0}, 1.0 / 60);
        const float* h = sim_sound(); const int n = (int)h[SND_MOTORS]; *first = *last = 0; bool order = true;
        for (int k = 0; k < n; k++) { const float* q = h + SND_MOTORS + 1 + SND_MOTOR_W * k; if (q[0] != 0 || q[4] != 1 || q[5] <= 0) order = false; if (k && q[2] < q[2 - SND_MOTOR_W]) order = false; if (!k) *first = q[2]; *last = q[2]; }
        return order ? n : -n;
    };
    double a0, a1; const int stand = places(0, &a0, &a1), electro = places(20, &a0, &a1); const double nearest4 = a0, farthest4 = a1;
    sim_consist(4); int type, diners = 0; for (int i = 0; i < 4; i++) { nsl_place_car(rd, s.train.s, 1, i, 4, &type); diners += type == 5; } const int coaches = places(20, &a0, &a1);
    sim_consist_cta(6); const int cars = places(15, &a0, &a1); sim_consist_freight(0); const int loco = places(10, &a0, &a1); const double pull = sim_sound()[SND_MOTORS + 6];
    CHECK(stand == 0 && electro == TRAIN_TRUCKS - 1 && nearest4 < 4 && farthest4 > 38, "from the cab the Electroliner's four motor trucks are heard, the first %.1f m off, the last %.1f (%d places; %d at a stand)", nearest4, farthest4, electro, stand);
    CHECK(coaches == 4 - diners && cars == 6 && loco == 1 && pull > 1, "a steel train's motor cars (%d of 4, %d a dining car), every 'L' car (%d of 6), and a freight's locomotive alone (%d)", coaches, diners, cars, loco);
    // another train going by: each of its cars, from its nearest part
    sim_consist(0); sim_other_trains(true); sim_configure(8, 1, 1950, 157, 17 * 3600, 1); int own = -1, told = 0, want = 0; double d = 0;
    for (int i = 0; i < 1200 && own < 0; i++) { sim_step(0.05); for (int k = 0; k < CTA_MAX_TRAINS; k++) if (s.cta.trains[k].live && m_abs(s.cta.trains[k].v) > 3 && cta_car_count(s.cta, k) > 3) { own = k; break; } }
    if (own >= 0) {
        want = cta_car_count(s.cta, own); const V3 ear = cta_car_placement(s.cta, rd, own, want / 2, &type).o + V3{0, 6, 0}; sound_update(s, ear, V3{1, 0, 0}, V3{0, 1, 0}, 0.05); const float* h = sim_sound();
        for (int k = 0; k < (int)h[SND_MOTORS]; k++) told += h[SND_MOTORS + 1 + SND_MOTOR_W * k] == 300 + own;
        for (int k = 0; k < (int)h[SND_N]; k++) if (h[SND_HEAD + k * SND_W] == 300 + own) d = h[SND_HEAD + k * SND_W + 2];
    }
    CHECK(own >= 0 && told == want && d > 0 && d < 7, "an 'L' train going by is heard from the car abreast (%.1f m off), its motors from every car (%d of %d)", d, told, want);
    sim_other_trains(false);
}
// Struts, posts, bars and wires are lit on the side one sees, whichever way their corners run round (gfx.h, LIT_SEEN)
static void test_lit_seen() {
    MeshBuilder m[3]; world_tower_sample(m[0], m[1], m[2], 0); int all = 0, bad = 0;
    for (MeshBuilder& b : m) for (int i = 0; i < b.v.n; i++) { const float* n = b.v[i].n; const double l = m_sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); all++; if (!lit_seen(l) || mark_of(l)) bad++; }
    CHECK(all > 1000 && bad == 0, "every strut and wire of a high-tension tower is lit on the side one sees (%d of %d points are not)", bad, all);
}
// The flying camera (src/sim.cpp): it begins in its home behind the cab, going round the driver, never from the cab's own view, and is moved by the camera keys; going round, it always looks at the driver's place; flying free, it keeps
// its place beside the moving train, round curves too, above the ground and within its reach. While it is flown the train keeps its lever and answers to none of its own keys; afterwards it is driven from there, and the view is one
// more in the camera key's round. Begun again it is where it was left.
// The free camera has traffic where it can fly to: on the streets of the city about another line and on the far city's own main streets, none where no street is drawn, none that jumps where one list of streets runs on into
// another; and a train's streets are what they were when it is put away (the owner, 31 December 2026: "theres no car traffic in free caemra mode out along the new part"). The same from every line over the others' country: Evanston
// and the city along the Ravenswood from the main line, Skokie from Evanston's.
static void test_traffic_beyond(int line) {
    static const double PLACES[][3] = {{0, -3000, 6200}, {0, -900, 6000}, {0, -300, 7000}, {0, 700, 11000}, {0, -900, -3100}, {0, -1300, -5200}, {1, -6300, -1500}, {1, -3000, 6200}, {2, 0, -300}}; static V3 was[400000]; static bool had[400000]; double st[18];
    sim_line(line); sim_init(); Sim& s = sim_get(); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const bool built = WORLD_NO_BUILD; WORLD_NO_BUILD = true; const int before = traffic_count(*s.traffic);
    for (const auto& place : PLACES) {
        if (place[0] != line) continue;
        const double* at = place + 1;
        double ss, lat; route_locate(rd, at[0], at[1], ss, lat); sim_free_camera(ss, 1950, 157, 16 * 3600, 1); s.freeEye = V3{at[0], 210, at[1]}; const Traffic& t = *s.traffic; const int n = traffic_count(t); CHECK(n < 400000 && traffic_beyond(t), "%d places for vehicles", n);
        traffic_about(*s.traffic, s.freeEye); int out = 0, lost = 0, jumps = 0; for (int i = 0; i < n; i++) had[i] = false;
        for (int f = 0; f < 300; f++) {
            traffic_step(*s.traffic, s.crossings, nullptr, 0, 16 * 3600 + f / 30.0, ss, 1 / 30.0);
            for (int i = 0; i < n; i++) {
                if (!traffic_active(t, i) || !traffic_car_near(t, i, s.freeEye, 900)) { had[i] = false; continue; }
                V3 fw; const V3 p = traffic_car(t, sc, i, fw); if (hypot(p.x - at[0], p.z - at[1]) > 900) { had[i] = false; continue; }
                traffic_car_state(t, i, 0, st); if (had[i] && hypot(p.x - was[i].x, p.z - was[i].z) > 1.2 && st[1] > 5 && st[1] < st[3] - 5) jumps++;
                was[i] = p; had[i] = true; if (f) continue;
                out++; double d2 = 1e18; auto road = [&](const SceneRoad& R, const float* q) { if (R.kind > 3 || R.n < 2) return; for (int k = 0; k + 1 < R.n; k++, q += 2) { const double x = q[2] - q[0], z = q[3] - q[1], l2 = x * x + z * z, u = l2 > 1e-9 ? m_clamp(((p.x - q[0]) * x + (p.z - q[1]) * z) / l2, 0, 1) : 0, a = q[0] + x * u - p.x, b = q[1] + z * u - p.z; d2 = m_min(d2, a * a + b * b); } };
                for (int r = 0; r < sc.roadSec[sc.nsec] && d2 > 36; r++) if (fabs(sc.rpts[sc.roads[r].first * 2] - p.x) < 1500) road(sc.roads[r], sc.rpts + sc.roads[r].first * 2);
                for (const FarCity* F : FAR_CITY) for (int c = 0; F && c < F->ncells && d2 > 36; c++) for (int r = F->cells[c].road; r < F->cells[c].road + F->cells[c].nroad; r++) { const SceneRoad& R = far_road(*F, r); road(R, F->rpts + R.first * 2); }
                lost += d2 > 100;
            }
        }
        CHECK(out > 40 && !lost && !jumps, "line %d: about (%.0f, %.0f) the free camera has %d vehicles within 900 m, %d of them on no street, %d that jump", line, at[0], at[1], out, lost, jumps);
    }
    sim_free_camera_off(); CHECK(!traffic_beyond(*s.traffic) && traffic_count(*s.traffic) == before, "with the free camera put away there are %d places for vehicles, %d before it", traffic_count(*s.traffic), before);
    WORLD_NO_BUILD = built; sim_line(LINE_MAIN);
}
// Every train that can be driven, on every line that has it, from every view: each is drawn, with the other trains about, by day and after dark, and in every view the train itself is there (the two trains of 4000s brought the program
// down in 0.3.57 as soon as they were looked at from outside, from a slip in how their trolley poles were asked for: no check had looked at them from there)
static void test_views() {
    struct Case { const char* name; int line, coach, cta, from, to; }; static const Case CASES[] = {{"the Evanston Express", LINE_EVANSTON, 0, 4, 0, 1}, {"the Ravenswood's 4000s", LINE_RAVENSWOOD, 0, 6, 0, 1}, {"the Electroliner", LINE_MAIN, 0, 0, 0, 20}, {"the 700s", LINE_MAIN, 3, 0, 20, 8}, {"a freight", LINE_MAIN, -1, 0, 20, 26}};
    int drawn = 0, on = -1; const int level = quality_level(); sim_quality(0);      // (the least of the world about them: it is the trains that are looked at)
    for (const Case& c : CASES) {
        if (c.line != on) { sim_line(c.line); sim_init(); on = c.line; }
        Sim& s = sim_get(); sim_other_trains(true); sim_player_train(0); sim_consist_cta(c.cta); sim_consist(c.coach > 0 ? c.coach : 0); sim_consist_freight(c.coach < 0 ? 0 : -1);
        for (int way = 0; way < 2; way++) {      // (from the line's one end by day, and from its other after dark)
            const int last = line_route().nstops - 1, a = c.line == LINE_MAIN ? way ? c.to : c.from : way ? 0 : last, b = c.line == LINE_MAIN ? way ? c.from : c.to : way ? last : 0;
            sim_configure(a, b, 1950, 157, (way ? 21.5 : 11.0) * 3600, 1); sim_reset_camera(); const int first = s.camera; int seen = 0;
            for (int v = 0; v <= CAM_COUNT; v++) {
                sim_frame(1.0 / 30, 96, 54); drawn++; seen |= 1 << s.camera; CHECK(soft_triangles_drawn() > 1000, "%s, view %d: %ld triangles", c.name, s.camera, soft_triangles_drawn());
                sim_key(KEY_CAMERA, 1); sim_key(KEY_CAMERA, 0);
            }
            CHECK(seen == (1 << CAM_COUNT) - 1 && s.train.v == s.train.v, "%s: of its %d views the camera key gave %x, beginning with %d", c.name, CAM_COUNT, seen, first);
            sim_key(KEY_FLY, 1); sim_key(KEY_FLY, 0); sim_frame(1.0 / 30, 96, 54);
        }
    }
    sim_consist_cta(0); sim_consist(0); sim_consist_freight(-1); sim_quality(level); sim_line(LINE_MAIN); sim_init(); printf("every train from every view: %d pictures\n", drawn);
}
// The land out to the lake, the lake's edge of 1950, the two miles of land in the west and Chicago's to a mile past Kimball Avenue, with its rivers (src/shore_land.h): places known to have been land then, or water; no house of any line in the lake; the land level with the line's own ground
// where the two meet, and the lake at its foot; its western end a little under the plain that begins there; what it takes to draw and to make, at six places and two qualities; and all of it let go again
static void test_shore() {
    const struct { const char* name; double x, z; int is; } PLACES[] = {
        {"the Baha'i temple", -878, -6081, SHORE_LAND}, {"Grosse Point lighthouse", -207, -4914, SHORE_LAND}, {"Wind Point", -7100, -84565, SHORE_LAND}, {"Jones Island", -18760, -111001, SHORE_LAND}, {"the Great Lakes training station", -13459, -32138, SHORE_LAND},
        {"the shore at Zion", -11100, -47244, SHORE_LAND}, {"Montrose Point", 3150, 6349, SHORE_LAND}, {"the lake off Evanston", 4600, -3370, SHORE_LAKE}, {"Milwaukee's bay", -17200, -113300, SHORE_LAKE}, {"Northwestern University's fill of 1964", 190, -3959, SHORE_LAKE},
        {"Milwaukee's island of 1991", -18222, -112722, SHORE_LAKE}, {"Winthrop Harbor's marina of 1989", -10436, -52520, SHORE_LAKE}, {"Juneau Park's lagoon", -18150, -114150, SHORE_LAKE}, {"Wilmette Harbor", -820, -6350, SHORE_LAKE}, {"a slip by the Kinnickinnic", -19250, -111060, SHORE_LAKE},
        {"the Adler Planetarium", 5517, 17027, SHORE_LAND}, {"Meigs Field", 5420, 18100, SHORE_LAND}, {"Burnham Harbor", 5130, 17550, SHORE_LAKE}, {"31st Street's harbor of 2012", 5790, 20350, SHORE_LAKE}, {"the lake off Northerly Island", 6300, 17800, SHORE_LAKE}, {"the Point at 55th Street", 8090, 24850, SHORE_LAND},
        {"two miles west of Zion", -17450, -47901, SHORE_LAND}, {"two miles west of Oak Creek", -23350, -100846, SHORE_LAND}, {"the plain three miles west of Kenosha", -18900, -61884, SHORE_NOT_KNOWN},
        {"Kimball Avenue at Touhy", -3313, 862, SHORE_LAND}, {"a mile west of Kimball at Lawrence", -4900, 5704, SHORE_LAND}, {"Garfield Park", -3500, 15700, SHORE_LAND}, {"a mile west of Kimball at 55th Street", -4900, 24100, SHORE_LAND}, {"the Loop", 3900, 15000, SHORE_LAND},
        {"the plain in Cicero", -7200, 17000, SHORE_NOT_KNOWN}, {"the plain in Skokie, past the corner", -9600, 3500, SHORE_NOT_KNOWN}, {"the lake off Oak Street", 4700, 12800, SHORE_LAKE}, {"Lake Shore Drive at Oak Street", 4150, 13050, SHORE_LAND}};
    for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) {
        sim_line(line); sim_init(); const SceneData& sc = *sim_get().world.scene; int wet = 0; double y = 0, at[2] = {0, 0};
        for (int i = 0; i < sc.bldSec[sc.nsec]; i++) { const SceneBuilding& b = sc.blds[i]; const float* q = sc.bpts + b.first * 2; bool all = b.n > 0; for (int k = 0; k < b.n && all; k++) all = shore_corner(q[k * 2], q[k * 2 + 1], y) == SHORE_LAKE; if (all && !tenders_house(sc, b)) { wet++; at[0] = q[0]; at[1] = q[1]; } }
        CHECK(!wet, "line %d: %d houses stand in the lake, the last at (%.0f, %.0f)", line, wet, at[0], at[1]);
    }
    Sim& s = sim_get(); World& w = s.world; const RouteData& rd = *w.route; double y = 0;
    for (const auto& p : PLACES) { const int k = shore_land_at(p.x, p.z, y); CHECK(k == p.is, "%s is %s", p.name, k == SHORE_LAND ? "land" : k == SHORE_LAKE ? "in the lake" : "not told"); }
    // along the eastern edge of the line's own ground, corner by corner, and along the western one from Howard Street on
    int met = 0, off = 0; double step = 0; V3 where = {};
    for (int side = 0; side < 2; side++) {
        met = off = 0;
        for (int tj = 0; tj < w.ntz; tj++) {
            int ti = side ? 0 : w.ntx - 1; while (ti >= 0 && ti < w.ntx && !world_tile_there(w, ti, tj)) ti += side ? 1 : -1;
            for (int q = 0; q < TILE_CELLS && ti >= 0 && ti < w.ntx; q++) {
                V3 p; if (!world_corner_drawn(rd, (ti + !side) * TILE_CELLS, tj * TILE_CELLS + q, p) || p.z > 25250) continue;
                const int k = shore_land_at(p.x + (side ? -0.01 : 0.01), p.z + 0.01, y); if (k != SHORE_LAND) { double e; off += shore_corner(p.x, p.z, e) == SHORE_NOT_KNOWN && k == SHORE_NOT_KNOWN; continue; }
                met++; if (m_abs(y - p.y) > step) { step = m_abs(y - p.y); where = p; }
            }
        }
        CHECK(met > (side ? 4500 : 2500) && !off && step < 0.05, "where the land %s meets the line's own ground: %d corners, %d without land beyond, a step of up to %.2f m, at (%.0f, %.0f)", side ? "in the west" : "out to the lake", met, off, step, where.x, where.z);
    }
    int ends = 0; double over = 1e9, under = -1e9; for (double z = -117000; z < 25000; z += 100) { double west; const double plain = shore_plain(z, &west); if (west > 1e8) continue; ends++; for (double x = west + 350; x < west + 550; x += 50) { const int k = shore_land_at(x, z, y); if (k != SHORE_LAND) { ends = -100000; continue; } over = m_min(over, plain - y); under = m_max(under, plain - y); } ends -= shore_land_at(west - 400, z, y) != SHORE_NOT_KNOWN ? 100000 : 0; }
    CHECK(ends > 1350 && over > 0.05 && under < 0.6, "where the land ends in the west it lies %.2f to %.2f m under the plain (%d rows)", over, under, ends);
    const double EYES[][2] = {{5200, 17500}, {-17900, -112600}, {-9800, -78900}, {-900, -6900}, {3900, 8800}, {-16000, -47900}, {-21500, -104000}, {-2000, 20400}, {-1800, 8600}}; const int level = quality_level(), held = world_mesh_count(w); double worst = 0, most = 0; int parts = 0, runs = 0; static ShoreDraw D[SHORE_DRAWS];
    for (int q = 0; q < 2; q++) {
        sim_quality(q ? level : 0); w.roam = true;
        for (const auto& e : EYES) {
            const V3 eye = {e[0], 300, e[1]}; for (int left = 1; left;) { const clock_t t = clock(); left = shore_land_build(w, eye, 1, true, true); worst = m_max(worst, (clock() - t) * 1000.0 / CLOCKS_PER_SEC); }
            const int n = shore_land_draws(w, eye, quality().towerLayer, D); double tris = 0; for (int i = 0; i < n; i++) tris += D[i].count / 3.0; most = m_max(most, tris); runs = runs > n ? runs : n; parts = parts > shore_land_meshes(w) ? parts : shore_land_meshes(w);
            CHECK(n > 10 && n < SHORE_DRAWS * 3 / 4 && tris > 5000 && tris < 260000, "the land about (%.0f, %.0f): %d runs of it drawn, %.0f triangles", e[0], e[1], n, tris);
        }
        shore_land_drop(w); w.roam = false;
    }
    // the waters of the land in the west: each has its surface there, at its own level, in all three grades, and the land's corners in it lie under that (WATERS: a place in the middle of it, how high it stands)
    const struct { const char* name; double x, z, y; } WATERS[] = {{"the Sanitary Canal at Kedzie Avenue", -2700, 20940, LAKE_SURFACE + 0.08}, {"Humboldt Park's lagoon", -2150, 12560, 0}, {"Douglas Park's lagoon", -2200, 17560, 0}, {"the North Branch at Belmont Avenue", -1828, 8417, LAKE_SURFACE + 0.08}};
    w.roam = true;
    for (const auto& p : WATERS) {
        for (int left = 1; left;) left = shore_land_build(w, V3{p.x, 200, p.z}, 1, true, true);
        const double level = world_water_near(rd, p.x, p.z, 5); CHECK(level < 1e9 && (p.y == 0 || fabs(level - p.y) < 0.02), "%s stands at %.2f m", p.name, level);
    }
    shore_land_drop(w); w.roam = false;
    CHECK(world_mesh_count(w) <= held, "%d meshes before the land was made, %d after it was let go", held, world_mesh_count(w)); CHECK(worst < 60, "a piece of it took %.0f ms to make", worst);
    printf("the shore: %d corners met, a step of %.2f m at most; up to %d pieces held, %d runs and %.0f thousand triangles drawn, a piece made in %.1f ms at most\n", met, step, parts, runs, most / 1000, worst);
}
// The ground is one for all lines and held once (tools/one_ground.py, src/route.h): no corner of the 25 m net is in two of the lines' files, and every line's world has the same height at a place wherever one of them has the ground,
// but for the strip along a track, which the line in use lays out finer, and the cuttings of tracks that only one of them draws. (The owner, 1 January 2027: "there's supposed to be only one copy of any terrain right?")
static void test_one_ground() {
    extern const RouteData route_evanston, route_ravenswood; const RouteData* G[3] = {&route_howard_dempster, &route_evanston, &route_ravenswood}; int twice = 0, held[3] = {0, 0, 0};
    auto has = [&](const RouteData& g, double x, double z) { const int i = (int)floor((x - g.gx0) / g.gstep + 0.5), j = (int)floor((z - g.gz0) / g.gstep + 0.5); return j >= 0 && j < g.gnz && i >= g.grow0[j] && i < g.grow0[j] + g.grown[j]; };
    for (int k = 1; k < 3; k++) for (int j = 0; j < G[k]->gnz; j++) for (int i = G[k]->grow0[j]; i < G[k]->grow0[j] + G[k]->grown[j]; i++) { held[k]++; for (int q = 0; q < k; q++) twice += has(*G[q], G[k]->gx0 + i * G[k]->gstep, G[k]->gz0 + j * G[k]->gstep); }
    CHECK(!twice && held[1] > 50000 && held[2] > 20000, "%d corners are held by two lines (Evanston's file has %d, the Ravenswood's %d)", twice, held[1], held[2]);
    const int NX = 380, NZ = 760; static float h[3][380 * 760]; static bool own[3][380 * 760], by[380 * 760];      // every 25 m from (-5500, -9000) on
    for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) {
        sim_line(line); sim_init(); World& w = sim_get().world; const RouteData& rd = *w.route;
        for (int j = 0; j < NZ; j++) for (int i = 0; i < NX; i++) { const double x = -5491 + i * 25, z = -8994 + j * 25; double s, l; h[line][j * NX + i] = (float)world_ground(rd, x, z); own[line][j * NX + i] = world_tile_there(w, (int)floor((x - rd.gx0) / 400), (int)floor((z - rd.gz0) / 400)); route_locate(rd, x, z, s, l); if (line == LINE_COUNT - 1) by[j * NX + i] = false; by[j * NX + i] = by[j * NX + i] || fabs(l) < 110; }
    }
    for (int a = 0; a < 3; a++) for (int b = a + 1; b < 3; b++) {
        int n = 0, off = 0; double most = 0; for (int i = 0; i < NX * NZ; i++) { if (by[i] || !(has(*G[a], -5491 + i % NX * 25, -8994 + i / NX * 25) || has(*G[b], -5491 + i % NX * 25, -8994 + i / NX * 25)) || !(own[a][i] || own[b][i])) continue; n++; const double d = fabs(h[a][i] - h[b][i]); off += d > 0.1; most = most > d ? most : d; }
        CHECK(n > 40000 && off * 100 < n, "the ground of lines %d and %d: %d of %d places more than 0.1 m apart, the most %.1f m", a, b, off, n, most); printf("the ground of lines %d and %d: %d of %d places more than 0.1 m apart\n", a, b, off, n);
    }
}
// The world is one, whichever line is driven (src/far_city.h, FAR_OTHER; src/line.cpp, other_city; tools/line_views.py): every house, street and tree of each line's own scene stands in the world of the others as well, as far out as
// its rows were taken for them, and none of them twice. (Beside a line's own track its own scene says what stands there: 840 m to either side of the main line's, 520 m in the city, 650 m of another's.) (The owner, 1 January 2027: "the different lines should share all the terrain together not multiple copies"; "i mean everything about it should be shared right?")
static void test_one_country() {
    extern const SceneData scene_evanston, scene_ravenswood; const SceneData* SC[LINE_COUNT] = {&scene_howard_dempster, &scene_evanston, &scene_ravenswood}; static const char* const WHAT[3] = {"houses", "streets", "trees"};
    struct At { float x, z; int of, next; }; const int SIZE = 1 << 18; static Vec<At> A; static Vec<int> head; for (int i = head.n; i < SIZE; i++) head.push(-1);
    auto middle = [](const SceneData& s, int k, int i, double& x, double& z) {      // of a house (0), a street (1), a tree (2)
        x = z = 0; if (k == 2) { x = s.trees[i].x; z = s.trees[i].z; return; }
        const int n = k ? s.roads[i].n : s.blds[i].n; const float* q = k ? s.rpts + s.roads[i].first * 2 : s.bpts + s.blds[i].first * 2; for (int p = 0; p < n; p++) { x += q[p * 2] / n; z += q[p * 2 + 1] / n; }
    };
    auto rows = [](const SceneData& s, int k) { return (k == 0 ? s.bldSec : k == 1 ? s.roadSec : s.treeSec)[s.nsec]; }; auto slot = [](int i, int j) { return (i * 73856093 ^ j * 19349663) & (SIZE - 1); };
    for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) {
        sim_line(line); sim_init(); const RouteData& rd = line_route(); const SceneData& here = line_scene();
        for (int k = 0; k < 3; k++) {
            A.n = 0; for (int i = 0; i < SIZE; i++) head[i] = -1;
            auto put = [&](const SceneData& s, int i, int of) { double x, z; middle(s, k, i, x, z); const float fx = (float)x, fz = (float)z; int& h = head[slot((int)floorf(fx), (int)floorf(fz))]; A.push(At{fx, fz, of, h}); h = A.n - 1; };
            auto count = [&](double x, double z, int but) { int n = 0; for (int i = -1; i < 2; i++) for (int j = -1; j < 2; j++) { const int ci = (int)floor(x) + i, cj = (int)floor(z) + j; for (int a = head[slot(ci, cj)]; a >= 0; a = A[a].next) n += A[a].of != but && (int)floor(A[a].x) == ci && (int)floor(A[a].z) == cj && fabs(A[a].x - x) < 0.3 && fabs(A[a].z - z) < 0.3; } return n; };
            for (int i = 0; i < rows(here, k); i++) put(here, i, 0);
            for (int a = 0; a < NFAR_CITY; a++) if (const FarCity* F = FAR_CITY[a]) if (F->scene) for (int c = 0; c < F->ncells; c++) { const FarCell& C = F->cells[c]; const int n = k == 0 ? C.nb[0] + C.nb[1] + C.nb[2] + C.nb[3] : k == 1 ? C.nroad : C.ntree, first = k == 0 ? C.bld : k == 1 ? C.road : C.tree; for (int i = first; i < first + n; i++) put(*F->scene, (k == 0 ? F->bix : k == 1 ? F->rix : F->tix)[i], a); }
            int twice = 0; for (int a = 0; a < A.n; a++) twice += count(A[a].x, A[a].z, A[a].of) > 0;
            for (int o = 0; o < LINE_COUNT; o++) if (o != line) {
                int n = 0, lost = 0; double x, z, s, lat;
                for (int i = 0; i < rows(*SC[o], k); i++) {
                    if (k == 1 && (SC[o]->roads[i].kind == 4 || (SC[o]->roads[i].flags & 6))) continue;      // (no street: a channel; one that the track lies in or that runs in a tunnel)
                    middle(*SC[o], k, i, x, z); if (track_off(line_track(o ? LINE_MAIN : line), x, z, s) < (o ? z > 53 ? 520 : 840 : 650)) continue;
                    route_locate(rd, x, z, s, lat); const V3 p = route_frame(rd, m_clamp(s, 0, route_length(rd))).p; if (hypot(x - p.x, z - p.z) > 11500) continue;
                    n++; lost += !count(x, z, -1);
                }
                // (one in a hundred or two is there as another scene or a table of the far city has it: a street cut in other lengths, a house in another outline)
                CHECK(n > 900 && lost * (k == 1 ? 50 : 200) < n, "from line %d, of %d %s of line %d's own scene %d are not there", line, n, WHAT[k], o, lost); printf("from line %d: %d %s of line %d's, %d of them not there\n", line, n, WHAT[k], o, lost);
            }
            CHECK(!twice, "from line %d, %d %s stand in two scenes at one place", line, twice, WHAT[k]);
        }
    }
}
static void test_flying() {
    sim_init(); Sim& s = sim_get(); sim_configure(0, 27, 1950, 157, 10 * 3600, 1); const RouteData& rd = *s.world.route; Train& t = s.train; const bool built = WORLD_NO_BUILD; WORLD_NO_BUILD = true;
    auto run = [&](double sec, double v) { for (double q = 0; q < sec; q += 1.0 / 60) { if (v >= 0) t.v = v; sim_step(1.0 / 60); } };
    auto tap = [&](int k) { sim_key(k, 1); sim_key(k, 0); }; auto hold = [&](int k, double sec, double v) { sim_key(k, 1); run(sec, v); sim_key(k, 0); run(1.2, v); };
    auto by_train = [&]() { const Placement b = train_body_placement(t, rd, 3); const V3 d = s.flyEye - b.o; return V3{dot(d, b.x), dot(d, b.y), dot(d, b.z)}; };      // from its last car, in that car's axes
    auto cab = [&]() { const Placement b = train_body_placement(t, rd, 0); return b.o + b.x * CAB_EYE_X + b.y * CAB_EYE_Y + b.z * (CAB_EYE_D - (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5); }; auto away = [&]() { return length(cab() - s.flyEye); };
    t.s = 40600; t.lever = 0; sim_key(KEY_POWER, 1); run(0.8, 28); tap(KEY_FLY); CHECK(!sim_flying() && s.camera == CAM_CAB, "the flying camera is offered in the cab"); tap(KEY_CAMERA); run(0.05, 28); const double lever = t.lever; tap(KEY_FLY);
    CHECK(sim_flying() == 2 && s.camera == CAM_FLY && !s.keyPower && lever > 0.2, "the flying camera does not begin going round the driver (%d), or the power key is still down (lever %.2f)", sim_flying(), lever);
    const int TRAINS[] = {KEY_POWER, KEY_BRAKE, KEY_HORN, KEY_EMERGENCY, KEY_CAMERA, KEY_ENDS, KEY_BELL}, AWAY[] = {KEY_CAM_LEFT, KEY_CAM_DOWN, KEY_CAM_BACK, KEY_CAM_UP};
    for (int k : TRAINS) { sim_key(k, 1); run(0.3, 28); }
    CHECK(t.lever == lever && !t.emergency && !s.keyHorn && !s.bell && s.camera == CAM_FLY && t.dir == 1, "while the camera is flown a driving key did something: lever %.2f from %.2f", t.lever, lever);
    double past = 0, spread = 0; auto aim = [&]() { past = m_max(past, acos(m_min(1.0, dot(normalize(cab() - s.flyEye), s.flyLook))) * 180 / PI); }; const double d0 = away();
    for (int q = 0; q < 60; q++) { run(1, 28); aim(); spread = m_max(spread, m_abs(away() - d0)); }
    auto way = [&]() { const Frame f = train_frame(t, rd, 0); const V3 d = s.flyEye - cab(); return atan2(dot(d, f.r), -dot(d, f.t)); };
    const double w0 = way(); hold(KEY_CAM_RIGHT, 1, 28); const double w = way() - w0; aim(); const double d1 = away(), h1 = s.flyEye.y; hold(KEY_CAM_UP, 1, 28); aim(); const double h2 = s.flyEye.y, d2 = away(); hold(KEY_CAM_FWD, 1, 28); aim(); const double d3 = away();
    CHECK(d0 > 30 && d0 < 45 && past < 0.1 && spread < 0.1, "round the driver it is %.0f m from him, looks up to %.1f degrees past, and its distance goes %.1f m up or down by itself", d0, past, spread);
    CHECK(w > 0.45 && w < 0.75 && m_abs(d1 - d0) < 2.5 && h2 > h1 + 5 && m_abs(d2 - d0) < 2.5 && d3 < d2 * 0.6, "round the driver: %.2f of a radian to the right, %.1f m higher, from %.0f to %.0f m away", w, h2 - h1, d2, d3);
    const double w1 = way(); sim_look(0.3, 0); run(0.1, 28); const double wl = way() - w1; CHECK(m_abs(wl + 0.3) < 0.06, "the free look turns it %.2f round the driver, not 0.3 to the left", wl); sim_look(0, 0); sim_key(KEY_CAM_DOWN, 1); run(8, 28); sim_key(KEY_CAM_DOWN, 0);
    const double hg = s.flyEye.y - world_ground(rd, s.flyEye.x, s.flyEye.z); CHECK(hg > 0.45, "round the driver it came to %.2f m above the ground", hg); tap(KEY_RESET); run(0.1, 28); CHECK(sim_flying() == 2 && m_abs(away() - d0) < 1.5, "home, it is %.1f m from the driver, not %.1f", away(), d0);
    const V3 e1 = s.flyEye - cab(); tap(KEY_ORBIT); CHECK(sim_flying() == 1 && length(s.flyEye - cab() - e1) < 0.6, "flying free, the camera jumped %.2f m", length(s.flyEye - cab() - e1)); run(0.1, 28);
    const V3 at = by_train(); double off = 0; for (int q = 0; q < 200; q++) { run(1, 28); off = m_max(off, length(by_train() - at)); }
    CHECK(off < 0.8, "the flying camera strays up to %.2f m beside a moving train", off);
    hold(KEY_CAM_LEFT, 2, 28); const V3 l = by_train(); hold(KEY_CAM_UP, 3, 28); const V3 u = by_train(); hold(KEY_CAM_BACK, 2, 28); const V3 f = by_train();
    CHECK(l.x < at.x - 10 && l.x > at.x - 45 && u.y > l.y + 10 && f.z > u.z + 12, "the keys move it %.1f to the left, %.1f up, %.1f back", at.x - l.x, u.y - l.y, f.z - u.z);
    sim_key(KEY_CAM_FAST, 1); double low = 1e9, far = 0;
    for (int k : AWAY) { sim_key(k, 1); for (int q = 0; q < 60 * 12; q++) { run(1.0 / 60, 28); low = m_min(low, s.flyEye.y - m_max(world_ground(rd, s.flyEye.x, s.flyEye.z), LAKE_SURFACE)); double d = 1e9; for (int c = 0; c < 4; c++) { const V3 q2 = s.flyEye - train_body_placement(t, rd, c).o; d = m_min(d, m_sqrt(q2.x * q2.x + q2.z * q2.z)); } far = m_max(far, d); } sim_key(k, 0); }
    sim_key(KEY_CAM_FAST, 0); CHECK(low > 0.45 && far > 200 && far < 310, "the flying camera came to %.2f m above the ground, and %.0f m from the train", low, far);
    tap(KEY_AIM); { const V3 to = normalize(cab() - s.flyEye); CHECK(dot(to, s.flyLook) > 0.998, "told to look at the driver's place, it looks %.1f degrees past it", acos(dot(to, s.flyLook)) * 180 / PI); }
    const double was = t.s; tap(KEY_RESET); run(0.1, 28); CHECK(sim_flying() == 2 && m_abs(away() - d0) < 1.5 && m_abs(t.s - was) < 5 && s.lookYaw == 0, "home from far off: %.1f m from the driver; the train %.0f m on", away(), t.s - was);
    tap(KEY_ORBIT); run(0.1, 28); const V3 look = s.flyLook; s.lookYaw = 0.5; tap(KEY_FLY); run(0.1, 28); const V3 left = by_train(); CHECK(!sim_flying() && s.camera == CAM_FLY && s.lookYaw == 0.5 && length(left - at) < 1.0, "flown no longer, the view did not stay");
    sim_key(KEY_BRAKE, 1); run(0.5, 28); sim_key(KEY_BRAKE, 0); CHECK(t.lever < lever - 0.2, "the brake does nothing after the camera was flown: lever %.2f", t.lever);
    tap(KEY_FLY); CHECK(sim_flying() == 1 && s.lookYaw == 0 && m_abs(dot(s.flyLook, look) - m_cos(0.5) * (look.x * look.x + look.z * look.z) - look.y * look.y) < 0.02, "flown again, it does not look where it looked"); tap(KEY_FLY);
    tap(KEY_CAMERA); CHECK(s.camera == CAM_CAB, "the camera key after the flown view gives view %d", s.camera); for (int k = 0; k < CAM_LOUNGE; k++) tap(KEY_CAMERA);
    CHECK(s.camera == CAM_LOUNGE, "view %d", s.camera); tap(KEY_FLY); run(0.1, 28); CHECK(sim_flying() == 1 && length(by_train() - left) < 1.0, "begun again it is not where it was left, but %.1f m from there", length(by_train() - left)); tap(KEY_FLY);
    tap(KEY_CAMERA); for (int k = 0; k < CAM_COUNT; k++) tap(KEY_CAMERA); CHECK(s.camera == CAM_FLY, "the flown view is not the last of the camera key's round, but view %d", s.camera);
    sim_reset_camera(); CHECK(!sim_flying() && s.camera == CAM_CAB, "a new run does not begin in the cab"); WORLD_NO_BUILD = built;
    printf("flying camera: round the driver up to %.1f degrees past him; free, strays %.2f m beside a train at 28 m/s for 200 s; %.2f m above the ground at the least, %.0f m from the train at most\n", past, off, low, far);
}
// The North Shore's other lines: each course lies on rails that are drawn, at their height, without steps or kinks; and
// the trains keep to them by the clock
static void test_branches() {
    sim_init();
    Sim& s = sim_get();
    const RouteData& rd = *s.world.route;
    CHECK(BRANCH_NCOURSES == 6 && BRANCH_NRUNS > 60, "courses %d, runs %d", BRANCH_NCOURSES, BRANCH_NRUNS);
    for (int c = 0; c < BRANCH_NCOURSES; c++) {
        const BranchCourse& C = BRANCH_COURSES[c];
        double worstStep = 0, worstGrade = 0, worstTurn = 0, worstOff = 0; int off = 0, none = 0, checked = 0;
        for (int i = 0; i + 1 < C.n; i++) {
            V3 a = {C.pt[i].x, C.pt[i].y, C.pt[i].z}, b = {C.pt[i + 1].x, C.pt[i + 1].y, C.pt[i + 1].z};
            double h = m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
            worstStep = m_max(worstStep, m_abs(h - C.step)); worstGrade = m_max(worstGrade, m_abs(b.y - a.y) / C.step);
            if (i > 0) { V3 p = {C.pt[i - 1].x, 0, C.pt[i - 1].z}; V3 u = normalize(V3{a.x - p.x, 0, a.z - p.z}), w = normalize(V3{b.x - a.x, 0, b.z - a.z}); worstTurn = m_max(worstTurn, length(cross(u, w))); }
            if (i % 6) continue;
            double qs, lat; route_locate(rd, a.x, a.z, qs, lat);
            double y; bool side = world_side_track_height(rd, a.x, a.z, y);
            bool ours = m_abs(lat) < 0.6 || m_abs(lat - route_southbound(rd, qs)) < 0.6;
            if (ours && !side) y = route_frame(rd, qs).p.y;
            checked++;
            if (!ours && !side) { none++; continue; }
            if (m_abs(y - a.y) > 0.3) { off++; worstOff = m_max(worstOff, m_abs(y - a.y)); }
        }
        CHECK(worstStep < 0.6 && worstTurn < 0.16, "%s: points %.2f m off their spacing at worst, sharpest turn %.3f between points (a 60 m curve is 0.083; a switch of 1 in 8, 0.125)", C.name, worstStep, worstTurn);
        CHECK(worstGrade < 0.045, "%s: steepest %.1f%%", C.name, worstGrade * 100);
        CHECK(none <= checked / 100 && off <= checked / 50, "%s: of %d places checked %d lie on no drawn track and %d are off the rails' height (worst %.2f m)", C.name, checked, none, off, worstOff);
        const BranchStop& last = C.stops[C.nstops - 1];
        CHECK(C.nstops >= 3 && last.arrive > 150 && last.arrive < 1200, "%s: %d stops, %0.f s from end to end", C.name, C.nstops, last.arrive);
    }
    // a weekday morning: the 7.15 Shore Line local from North Chicago Junction (train 513) is out, and nothing jumps as the clock runs
    Branches b = {}; b.on = true; b.lastClock = -1;
    V3 far = {1e7, 0, 1e7};
    double jump = 0; int most = 0; bool sawShore = false, sawMundelein = false, sawCar = false; double carGap = 0;
    double prev[BRANCH_MAX_TRAINS]; int prun[BRANCH_MAX_TRAINS]; for (int k = 0; k < BRANCH_MAX_TRAINS; k++) prun[k] = -1;
    for (double clock = 6.5 * 3600; clock < 8.5 * 3600; clock += 1.0) {
        branch_step(b, clock, 2, true, far, far);
        most = b.n > most ? b.n : most;
        for (int k = 0; k < BRANCH_MAX_TRAINS; k++) {
            const BranchTrain& t = b.trains[k];
            if (!t.live) { prun[k] = -1; continue; }
            int course = BRANCH_RUNS[t.run].course;
            if (course <= 1) sawShore = true; if (course == 2 || course == 3) sawMundelein = true; if (course >= 4) sawCar = true;
            if (prun[k] == t.run) jump = m_max(jump, m_abs(t.s - prev[k]));
            prev[k] = t.s; prun[k] = t.run;
            if (branch_car_count(b, k) == 2) { int ty; Placement p0 = branch_car_placement(b, k, 0, &ty), p1 = branch_car_placement(b, k, 1, &ty); carGap = m_max(carGap, m_abs(length(p0.o - p1.o) - (NSL_CAR_L + NSL_CAR_GAP))); }
        }
    }
    CHECK(sawShore && sawMundelein && sawCar && most >= 2 && most <= BRANCH_MAX_TRAINS, "between 6.30 and 8.30 on a weekday: Shore Line trains %d, Mundelein trains %d, the Lake Bluff car %d; most out at once %d", sawShore, sawMundelein, sawCar, most);
    CHECK(jump < 24 && carGap < 0.8, "no train moves more than %.1f m in a second; cars keep their spacing within %.2f m", jump, carGap);
    printf("branch trains: most out at once %d, fastest %.1f m/s\n", most, jump);
}
// Changing ends out on the line (0.3.24, and on the same track from 0.3.25): at a stand with the brake applied the motorman is in
// the other cab at once and the train stands where it stood, on the same track, facing the other way (route_wrong, which the
// page is told of); changed again, it is as it was. With the brake off, or moving, nothing happens. On the other direction's
// track it goes no nearer the Loop than 80 m.
// The controller and the brake valve (src/control.h): the lever on them gets each train away as it always did; by hand each
// point is taken and each position of the valve; a point taken too soon opens the breaker.
// The last southbound signal before the 'L' at Howard Street answers for the railroad's own track only: a North Shore train
// far down the 'L' does not hold it at red; one between it and Howard Street does.
// The gauge HUD (Settings): off unless switched on, and the Electroliner's only; the page is told when it is in the picture.
static void test_gauge_hud() {
    sim_init(); Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(3, 0, 1950, 157, 9 * 3600, 1); sim_step(0.05);
    CHECK(s.hud[HUD_GAUGES] == 0, "the gauge HUD is off until it is switched on");
    sim_gauge_hud(true); sim_step(0.05);
    V3 c, r, u, n; train_cab_board(c, r, u, n); const V3 a = train_hud_gauge(0), b = train_hud_gauge(1), d = train_hud_gauge(2), e = train_hud_gauge(3);
    CHECK(s.hud[HUD_GAUGES] == 1 && s.meshes.gaugeBoard.id != 0 && s.meshes.gaugeBoard.nOpaque > 0, "switched on, the Electroliner's gauge board is in the picture");
    CHECK(m_abs(dot(r, u)) < 1e-9 && m_abs(dot(cross(r, u), n) - 1) < 1e-9, "the cab's board's frame is square, and the view along its own normal");
    CHECK(s.meshes.hudDials.id != 0 && s.meshes.hudNeedle[0].id != 0 && m_abs(b.x - e.x) < 1e-9 && m_abs(d.x + e.x) < 1e-9 && m_abs(d.y - e.y) < 1e-9 && m_abs(a.x - d.x) < 1e-9 && b.y > 0.05 && e.y < -0.05 && b.x > 0.05,
          "the HUD's own board has its four gauges on an even square about its middle (the speedometer's pivot at %.3f, %.3f)", b.x, b.y);
    { V3 gc, gr, gu; double rad; train_cab_gauge(0, gc, gr, gu, rad); CHECK(length(gc - a) > 0.5, "and the cab's own gauges are where they were (the HUD's board leaves their pivots alone)"); }
    s.camera = CAM_CHASE; sim_step(0.05); sim_key(KEY_FLY, true); sim_key(KEY_FLY, false); sim_step(0.05); CHECK(sim_flying() && s.hud[HUD_GAUGES] == 1, "in the middle it stays while the camera is flown");
    sim_gauge_hud(true, 0.345, 0, true); sim_step(0.05); CHECK(s.hud[HUD_GAUGES] == -1, "closed by its x it says so, for the page's bar that brings it back"); sim_gauge_hud(true); sim_step(0.05); CHECK(s.hud[HUD_GAUGES] == 1, "and it comes back");
    sim_gauge_hud(true, 0.399, 0.036); sim_step(0.05); CHECK(s.hud[HUD_GAUGES] == 0, "at the upper left, a phone's, it is out of the way of the flying camera's buttons");
    sim_key(KEY_FLY, true); sim_key(KEY_FLY, false); sim_step(0.05); CHECK(!sim_flying() && s.hud[HUD_GAUGES] == 1, "and back when the flying is over"); sim_gauge_hud(true, 0.345, 0); s.camera = CAM_CAB;
    sim_consist(4); sim_configure(3, 0, 1950, 157, 9 * 3600, 1); sim_step(0.05);
    CHECK(s.hud[HUD_GAUGES] == 0, "a train of coaches has no gauge HUD");
    sim_gauge_hud(true, 0.345, 0, true); sim_step(0.05); CHECK(s.hud[HUD_GAUGES] == 0, "nor, closed, a bar to bring one back");
    sim_gauge_hud(false); sim_consist(0);
}
// The main reservoir (0.3.31): brake applications draw it down, the governor cuts the compressor in at 85 lb and out at 100,
// the cab's gauge follows it and the sound is told when the compressor runs.
static void test_reservoir() {
    sim_init(); Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(3, 0, 1950, 157, 9 * 3600, 1); sim_step(0.05);
    CHECK(s.air > 92 && s.air <= 93 && !s.pumpOn && s.snd[SND_PUMP] == 0, "a run begins with the reservoir at 93 lb and the compressor still (%.1f)", s.air);
    CabHand h0[8], h1[8]; train_cab_hands(0, 0, 1, s.air, h0);
    const double before = s.air; int applied = 0;
    for (int k = 0; k < 4 && !s.pumpOn; k++) {      // brake off, then full on: each application draws on the reservoir
        s.train.lever = 0; s.train.v = 0; for (int i = 0; i < 100; i++) sim_step(0.05);
        s.train.lever = -1; for (int i = 0; i < 100; i++) sim_step(0.05); applied++;
    }
    CHECK(s.pumpOn && applied == 2 && s.air < before - 6, "two full applications bring it under 85 lb and the compressor in (%d applications, %.1f lb)", applied, s.air);
    sim_frame(0.05, 320, 180); CHECK(s.snd[SND_PUMP] == 1, "and the sound is told the compressor runs");
    train_cab_hands(0, 0, 1, s.air, h1); CHECK(h1[2].a < h0[2].a - 0.05 && h1[0].a == h0[0].a, "the main reservoir gauge's hand has come down with it");
    double top = 0; int steps = 0; for (; steps < 2400 && s.pumpOn; steps++) { sim_step(0.05); if (s.air > top) top = s.air; }
    CHECK(!s.pumpOn && top > 100 && top < 100.2 && steps * 0.05 > 25 && steps * 0.05 < 60, "the governor cuts it out at 100 lb, %.0f s on (%.1f lb)", steps * 0.05, top);
    const double held = s.air; for (int i = 0; i < 1200; i++) sim_step(0.05);
    CHECK(s.air < held - 2 && s.air > held - 4 && !s.pumpOn, "standing a minute with the brake on it leaks 3 lb (%.1f)", held - s.air);
}
// The owner, 31 December 2026: "the l track ends mid air heading toward riverside park". No track on its steel ends in mid air in Chicago and Evanston, on whatever line one is: neither a side track of the line's nor one of another line's railway
// that is seen from it (line.h, OTHER_RAIL: the Evanston line's too, as far as Wilmette). Each goes on into another at its height, or has its post, but for those that are known, by name: the old lines that the tables have only so far, and the ends of terminals. And the computer's trains that
// run on over that railway lie on its rails as they are drawn.
// No house stands in a track of the 'L': each as it is drawn, walls and roof, with every raised track beside it, the line's own, the other line's and the old lines' (at Clark Junction a gable that filled the corner its house has not lay across the Ravenswood's
// outer track; the owner, 31 December 2026). As wide as a car is: 1.4 m to either side of the track's middle, from the rails to 4 m over them.
static void check_houses_off_track(int line) {
    const Sim& s = sim_get(); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; struct At { float x, y, z; int next; }; static At at[120000]; static int head[65536]; int n = 0; const double C = 8, HALF = 1.4;
    for (int& h : head) h = -1;
    auto cell = [&](double x, double z) { return (int)(((unsigned)(int)floor(x / C) * 73856093u ^ (unsigned)(int)floor(z / C) * 19349663u) & 65535u); };
    auto put = [&](double x, double y, double z) { if (n >= 120000 || y - world_ground(rd, x, z) < 3) return; const int c = cell(x, z); at[n] = At{(float)x, (float)y, (float)z, head[c]}; head[c] = n++; };
    for (double q = 0; q < route_length(rd) && q < ROUTE_HOWARD + 8000; q += 2) { const Frame f = route_frame(rd, q); put(f.p.x, f.p.y, f.p.z); for (int k = 0; k < ROUTE_TRACKS; k++) { const double l = route_track(rd, q, k); if (l < TRACK_ABSENT) { const V3 p = f.p + f.r * l; put(p.x, p.y, p.z); } } }
    for (int which = 0; which < 2; which++) {
        const SceneRail* L = which ? OTHER_RAIL.rails : BRANCH_RAILS; const int m = which ? OTHER_RAIL.n : NBRANCH_RAILS;
        for (int i = 0; i < m; i++) { if (L[i].next != i + 1 || !(which || rail_here(i)) || L[i].z < -3500 || L[i].x < -6000) continue; const SceneRail &a = L[i], &b = L[i + 1]; const int k = (int)(hypot(b.x - a.x, b.z - a.z) / 2) + 1; for (int j = 0; j < k; j++) { const double u = (double)j / k; put(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u); } }
    }
    int near_ = 0, in = 0; const int nb = sc.bldSec[sc.nsec]; MeshBuilder mb;
    for (int b = 0; b < nb; b++) {
        const SceneBuilding& B = sc.blds[b]; const float* q = sc.bpts + B.first * 2; double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (int k = 0; k < B.n; k++) { x0 = fmin(x0, q[k * 2]); x1 = fmax(x1, q[k * 2]); z0 = fmin(z0, q[k * 2 + 1]); z1 = fmax(z1, q[k * 2 + 1]); }
        if (z0 < -3500 || x0 < -6000) continue; static int by[4096]; int nby = 0;
        for (double cx = floor((x0 - HALF) / C); cx <= floor((x1 + HALF) / C); cx++) for (double cz = floor((z0 - HALF) / C); cz <= floor((z1 + HALF) / C); cz++) for (int i = head[cell((cx + 0.5) * C, (cz + 0.5) * C)]; i >= 0; i = at[i].next) if (nby < 4096 && at[i].x > x0 - HALF && at[i].x < x1 + HALF && at[i].z > z0 - HALF && at[i].z < z1 + HALF) by[nby++] = i;
        if (!nby) continue;
        near_++; const At& o = at[by[0]]; mb.clear(); building_emit(mb, rd, B, q, V3{o.x, 0, o.z}, false, false, nullptr, false); bool hit = false; double hx = 0, hz = 0;
        for (int t = 0; t + 2 < mb.io.n && !hit; t += 3) {
            V3 v[3]; for (int k = 0; k < 3; k++) { const float* w = mb.v[(int)mb.io[t + k]].p; v[k] = V3{w[0] + o.x, w[1], w[2] + o.z}; }
            for (int e = 0; e < 3 && !hit; e++) for (int i = 0; i < nby && !hit; i++) {      // each of its edges against each place of a track
                const At& g = at[by[i]]; const V3 a = v[e], d = v[(e + 1) % 3] - a; const double l2 = d.x * d.x + d.z * d.z, u = l2 > 1e-9 ? fmax(0, fmin(1, ((g.x - a.x) * d.x + (g.z - a.z) * d.z) / l2)) : 0, y = a.y + d.y * u;
                if (hypot(a.x + d.x * u - g.x, a.z + d.z * u - g.z) < HALF && y > g.y + 0.2 && y < g.y + 4) { hit = true; hx = g.x; hz = g.z; }
            }
        }
        in += hit; CHECK(!hit, "line %d: building %d stands in a raised track at (%.0f, %.0f)", line, b, hx, hz);
    }
    mb.v.release(); mb.io.release(); mb.ib.release(); CHECK(near_ > 10, "line %d: only %d buildings beside a raised track", line, near_); printf("line %d: %d buildings with a raised track in their box, %d in it (%d places of track)\n", line, near_, in, n);
}
// Other railroads' tracks out in the wide ground north of Howard Street (tools/rail_beds.py; src/world.cpp, track_cut): each is drawn at its own even grade and not over the land it runs through, and the cuttings made for that lie clear of
// the farms' fields and under the streets' bridges.
static void check_rail_beds() {
    const Sim& s = sim_get(); const RouteData& rd = *s.world.route; const SceneData& sc = *s.world.scene; const int DUG = 134217728, NOT = 1 | 4 | 1024 | 2048 | 4096 | 8192 | 16384 | 262144 | 524288 | 1048576 | 16777216;
    int n = 0, dug = 0, fields = 0, streets = 0, bridges = 0, under = 0, flush = 0; double most = 0; struct At { float x, z, y; int next; }; static At at[16384]; static int head[4096]; int m = 0; const double C = 12; for (int& h : head) h = -1;
    auto cell = [&](double x, double z) { return (int)(((unsigned)(int)floor(x / C) * 73856093u ^ (unsigned)(int)floor(z / C) * 19349663u) & 4095u); };
    for (int i = 0; i + 1 < NBRANCH_RAILS; i++) {
        const SceneRail &p = BRANCH_RAILS[i], &q = BRANCH_RAILS[i + 1]; if (p.z > 0 || !rail_here(i)) continue; double ss, l; route_locate(rd, p.x, p.z, ss, l);
        if (!(p.kind & NOT) && fabs(l) > 95) { const double up = world_side_rail_height(rd, i) - p.y; n++; most = fmax(most, up); CHECK(up < 0.5, "a track at (%.0f, %.0f) is drawn %.1f m over its grade: the ground stands over it", p.x, p.z, up); }
        if (!(p.kind & (1 | 8192 | 33554432)) && fabs(l) > 112 && world_ground(rd, p.x, p.z) > world_side_rail_height(rd, i) + 0.3) under++;
        if (!(p.kind & DUG)) continue;
        dug++; if (m < 16384) { const int c = cell(p.x, p.z); at[m] = At{p.x, p.z, p.y, head[c]}; head[c] = m++; }
        if (p.next != i + 1) continue;
        const double tx = q.x - p.x, tz = q.z - p.z, d = hypot(tx, tz); if (d < 0.1) continue;
        for (int o = -24; o <= 24; o += 3) { const double x = p.x - tz / d * o, z = p.z + tx / d * o, y = world_ground(rd, x, z); if (field_at(x, z) && grid_height(rd, x, z) - y > 0.1 && (fabs(l) > 120 || fabs(y - (p.y - 0.45 + fmax(0, abs(o) - 5) / 1.5)) < 0.08)) {      // (in the strip beside our line the ground is not the wide grid's: there only what lies on the cutting's own side)
            fields++; CHECK(false, "the cutting at (%.0f, %.0f) runs through a field %d m from the track", p.x, p.z, o); } }
    }
    for (int r = 0; r < sc.roadSec[sc.nsec]; r++) {
        const SceneRoad& R = sc.roads[r]; if (R.kind > 3) continue; const float* q = sc.rpts + R.first * 2;
        for (int i = 0; i + 1 < R.n; i++) { const double dx = q[i * 2 + 2] - q[i * 2], dz = q[i * 2 + 3] - q[i * 2 + 1]; const int k = (int)(hypot(dx, dz) / 3) + 1; if (q[i * 2 + 1] > 0) continue;
            for (int j = 0; j < k; j++) { const double x = q[i * 2] + dx * j / k, z = q[i * 2 + 1] + dz * j / k; bool hit = false;
                for (int a = -1; a <= 1 && !hit; a++) for (int b = -1; b <= 1 && !hit; b++) for (int e = head[cell(x + a * C, z + b * C)]; e >= 0; e = at[e].next) if (hypot(at[e].x - x, at[e].z - z) < 5) { hit = true; streets++; const double y = world_road_ground(s.world, x, z) - at[e].y; bridges += R.flags & 1; if (!(R.flags & 1) && hypot(at[e].x - x, at[e].z - z) < 2) { flush++; CHECK(y < -0.12, "a street at (%.0f, %.0f) lies %.2f m over the rails it crosses", x, z, y + 0.15); } CHECK((R.flags & 1) || y < 0.6, "a street at (%.0f, %.0f) lies %.1f m over a track in a cutting and has no bridge", x, z, y); break; }
            } }
    }
    CHECK(n > 10000 && dug > 4000, "other railroads' tracks: %d places, %d in a cutting", n, dug); CHECK(under < 60, "%d places of a track, a yard's too, lie 0.3 m and more under the ground", under); printf("other railroads' beds: %d places, drawn at most %.2f m over their grade; %d in a cutting, %d of them in a field, %d places of a street over one, %d of them on its bridge, %d right on the rails; %d places under the ground\n", n, most, dug, fields, streets, bridges, flush, under);
}
// The ground as it is drawn, the strip's own triangles and the wide ground's, lies over no rail of a side track north of Howard Street (the owner, 1 January 2027: "near northfield the ground cuts through the c&nw track": for 75 m, and the
// Shore Line by North Chicago Junction for 200 m). Every piece of side track on the ground is looked at each 1.5 m, at both rails and between them.
namespace over_rails {
struct Face { float p[9]; int next; }; static Vec<Face> FACE; static Vec<int> HEAD; static const int SIZE = 1 << 17; static const double C = 16; static Vec<int> KEY;      // the cells of 16 m that have a rail in them, and the triangles over each
static int cell(int i, int j, bool make) {
    const int key = (i + 20000) * 40000 + j + 20000; unsigned h = (unsigned)key * 2654435761u >> 15;
    for (;; h = (h + 1) & (SIZE - 1)) { if (KEY[(int)h] == key) return (int)h; if (KEY[(int)h] == -1) { if (!make) return -1; KEY[(int)h] = key; return (int)h; } }
}
static void face(V3 a, V3 b, V3 c, Col, Col, Col, int kind) {
    if (kind) return; const double x0 = fmin(a.x, fmin(b.x, c.x)), x1 = fmax(a.x, fmax(b.x, c.x)), z0 = fmin(a.z, fmin(b.z, c.z)), z1 = fmax(a.z, fmax(b.z, c.z));
    for (int j = (int)floor(z0 / C); j <= (int)floor(z1 / C); j++) for (int i = (int)floor(x0 / C); i <= (int)floor(x1 / C); i++) { const int k = cell(i, j, false); if (k < 0) continue; FACE.push(Face{{(float)a.x, (float)a.y, (float)a.z, (float)b.x, (float)b.y, (float)b.z, (float)c.x, (float)c.y, (float)c.z}, HEAD[k]}); HEAD[k] = FACE.n - 1; }
}
static double top(double x, double z) {
    const int k = cell((int)floor(x / C), (int)floor(z / C), false); double y = -1e9; if (k < 0) return y;
    for (int f = HEAD[k]; f >= 0; f = FACE[f].next) {
        const float* p = FACE[f].p; const double d = (double)(p[3] - p[0]) * (p[8] - p[2]) - (double)(p[6] - p[0]) * (p[5] - p[2]); if (fabs(d) < 1e-9) continue;
        const double u = ((x - p[0]) * (p[8] - p[2]) - (p[6] - p[0]) * (z - p[2])) / d, v = ((p[3] - p[0]) * (z - p[2]) - (x - p[0]) * (p[5] - p[2])) / d; if (u >= -1e-4 && v >= -1e-4 && u + v <= 1.0001) y = fmax(y, p[1] + u * (p[4] - p[1]) + v * (p[7] - p[1]));
    }
    return y;
}
}
static void check_over_rails() {
    Sim& s = sim_get(); const RouteData& rd = *s.world.route; using namespace over_rails; const int OFF = 1 | 8192; int n = 0, over = 0, near_ = 0; double most = 0, mx = 0, mz = 0;
    for (int k = 0; k < SIZE; k++) { KEY.push(-1); HEAD.push(-1); }
    auto each = [&](auto&& f) { for (int i = 0; i < NBRANCH_RAILS; i++) { const SceneRail& p = BRANCH_RAILS[i]; if (p.next < 0 || p.z > 0 || !rail_here(i) || (p.kind & OFF)) continue; const SceneRail& q = BRANCH_RAILS[p.next]; const double L = hypot(q.x - p.x, q.z - p.z); if (L > 0.3) f(i, p, q, L); } };
    each([&](int, const SceneRail& p, const SceneRail& q, double L) { const int k = (int)(L / 6) + 1; for (int j = 0; j <= k; j++) { const double x = p.x + (q.x - p.x) * j / k, z = p.z + (q.z - p.z) * j / k; for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) cell((int)floor((x + a) / C), (int)floor((z + b) / C), true); } });
    WORLD_AUDIT_TRI = face; world_audit(s.world, ROUTE_HOWARD, route_length(rd)); WORLD_AUDIT_TRI = nullptr;
    each([&](int i, const SceneRail& p, const SceneRail& q, double L) {
        const double ya = world_side_rail_height(rd, i), yb = world_side_rail_height(rd, p.next); const int k = (int)ceil(L / 1.5);
        for (int j = 0; j < k; j++) {
            const double t = (j + 0.5) / k, x = p.x + (q.x - p.x) * t, z = p.z + (q.z - p.z) * t, y = ya + (yb - ya) * t; double up = -9; for (int o = -1; o <= 1; o++) up = fmax(up, top(x - (q.z - p.z) / L * o * 0.72, z + (q.x - p.x) / L * o * 0.72) - y);
            n++; if (up <= 0) continue; over++; double ss, l; route_locate(rd, x, z, ss, l); near_ += fabs(l) < 80; if (up > most) { most = up; mx = x; mz = z; } CHECK(fabs(l) >= 80, "the ground lies %.2f m over a track's rails at (%.0f, %.0f), %.0f m from our line, %.2f mi", up, x, z, l, ss / 1609.344);
        }
    });
    CHECK(n > 100000 && over < 60, "%d places of %d where the ground lies over a side track's rails", over, n); printf("the ground over side tracks' rails, north of Howard Street: %d places of %d, none of them (%d) within 80 m of our line; the most %.2f m at (%.0f, %.0f)\n", over, n, near_, most, mx, mz);
    KEY.release(); HEAD.release(); FACE.release();
}
// No parking lot that is drawn has a railroad's track on the ground running through it (src/world.cpp, lot_on_track).
static void check_lots(int line) {
    const Sim& s = sim_get(); const SceneData& sc = *s.world.scene; const int n = sc.lotSec[sc.nsec]; int off = 0, bad = 0; double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9;
    for (int l = 0; l < n; l++) { off += world_lot_on_track(s.world, l); x0 = fmin(x0, sc.lots[l].x); x1 = fmax(x1, sc.lots[l].x); z0 = fmin(z0, sc.lots[l].z); z1 = fmax(z1, sc.lots[l].z); }
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i]; if ((p.kind & (1 | 8192)) || !rail_here(i) || p.x < x0 - 60 || p.x > x1 + 60 || p.z < z0 - 60 || p.z > z1 + 60) continue;
        for (int l = 0; l < n; l++) { const SceneLot& L = sc.lots[l]; const double dx = p.x - L.x, dz = p.z - L.z; if (fabs(dx) + fabs(dz) > 400 || fabs(dx * L.ux + dz * L.uz) > L.hl || fabs(dz * L.ux - dx * L.uz) > L.hw || world_lot_on_track(s.world, l)) continue; bad++; CHECK(false, "line %d: a parking lot at (%.0f, %.0f) lies on a track", line, L.x, L.z); }
    }
    CHECK(n > 10 && off < n / 5, "line %d: %d of %d parking lots left out", line, off, n); printf("line %d: %d parking lots, %d left out for a track through them, %d drawn on one\n", line, n, off, bad);
}
// No tree of the world stands in a landmark, on any line: every one that is planted (the scene's, the fields' woods and rows, the farms', the navy camps', the far city's: src/world.cpp, plant) against what of each landmark's
// far form lies overhead there, triangle by triangle; and none has its crown in a wall. Then the same with the landmarks left out of it, as it was until 0.3.54, to see that this finds them. (The owner, 1 January 2027: "trees inside
// portland cement association": sixteen had come up through its roofs, of a wood that stood there before it was built.)
struct Planted { float x, z, reach; }; static Planted* PLANTED; static int NPLANTED, PLANTED_ROOM;
static void check_planted(int line) {
    const Sim& s = sim_get(); const World& w = s.world; int all[2], in[2] = {0, 0}, crowns = 0;
    WORLD_TREE = [](double x, double z, double, double reach, bool) { if (NPLANTED == PLANTED_ROOM) { PLANTED_ROOM = PLANTED_ROOM ? PLANTED_ROOM * 2 : 400000; PLANTED = (Planted*)realloc(PLANTED, sizeof(Planted) * (size_t)PLANTED_ROOM); } PLANTED[NPLANTED++] = {(float)x, (float)z, (float)reach}; };
    for (int pass = 0; pass < 2; pass++) {
        WORLD_TREES_ANYWHERE = pass; NPLANTED = 0; for (int k = 0; k < world_plantings(w); k++) world_plant(w, k);
        all[pass] = NPLANTED; if (!pass) for (int i = 0; i < NPLANTED; i++) crowns += skyline_room(PLANTED[i].x, PLANTED[i].z, PLANTED[i].reach) < PLANTED[i].reach - 0.01;
        for (int b = 0; b < s.nsky; b++) {
            const int nc = soft_mesh_corners(s.skyFar[b].id); const V3 c = s.skyPos[b]; double R = 0; if (nc < 3) continue;
            static float over[60000][6]; int no = 0; for (int i = 0; i + 2 < nc && no < 60000; i += 3) {
                float p[3][3]; for (int k = 0; k < 3; k++) soft_mesh_corner(s.skyFar[b].id, i + k, p[k]); if (fmin(p[0][1], fmin(p[1][1], p[2][1])) < 2.2) continue;
                for (int k = 0; k < 3; k++) { over[no][k * 2] = p[k][0]; over[no][k * 2 + 1] = p[k][2]; R = fmax(R, hypot(p[k][0], p[k][2])); } if (fabs((p[1][0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[1][2] - p[0][2]) * (p[2][0] - p[0][0])) > 0.1) no++;
            }
            for (int i = 0; i < NPLANTED; i++) {
                const double x = PLANTED[i].x - c.x, z = PLANTED[i].z - c.z; if (fabs(x) > R || fabs(z) > R) continue;
                for (int t = 0; t < no; t++) { int pos = 0, neg = 0; for (int k = 0; k < 3; k++) { const float *a = over[t] + k * 2, *e = over[t] + (k + 1) % 3 * 2; const double d = (e[0] - a[0]) * (z - a[1]) - (e[1] - a[1]) * (x - a[0]); pos += d > 0; neg += d < 0; }
                    if (pos && neg) continue; in[pass]++; CHECK(pass, "line %d: a tree stands in landmark %d at (%.1f, %.1f)", line, b, PLANTED[i].x, PLANTED[i].z); break; }
            }
        }
    }
    WORLD_TREES_ANYWHERE = false; WORLD_TREE = nullptr; CHECK(all[0] > 20000 && all[0] > all[1] - 400, "line %d: %d trees of %d stand", line, all[0], all[1]); CHECK(!crowns, "line %d: %d trees have their crowns in a landmark's wall", line, crowns);
    CHECK(in[1] >= 10, "line %d: with no landmark asked about %d trees would stand in them", line, in[1]); printf("line %d: %d trees, %d of them in a landmark (%d of %d with the landmarks not asked about)\n", line, all[0], in[0], in[1], all[1]);
}
// One world, whichever line is driven (the owner, 1 January 2027: "i mean everything about it should be shared right?"): from each line every other line's railway is there as that line itself has it, as far as it is seen (line.h, OtherLine).
//   Its own tracks: every one that it has in its own world, at the place and the height it has there to a few centimetres; no end of one but at another track or where its data ends. And nowhere under the ground of the line in use, they or
//   the side tracks beside them.
//   Its trains: the same ones at the same places by the clock from the main line as from the Evanston line; the Evanston's run to Linden Avenue and from there, and the North Shore's on past Howard Street on both lines.
//   Its level crossings: their gates are down whenever a train is on one, and up between trains.
//   The ground about its track, as far out as its own strip reaches: as it is drawn there, it has the height that it has in that line's own world; and no street that is drawn there lies under it (Chicago Avenue by the Evanston line's embankment lay half
//   under the lawn, seen from the North Shore's line: until 0.3.57), but where that line's own world has the same: the corner of a bank beside a bridge.
struct GroundTri { float a[3], b[3], c[3]; int next; }; struct GroundSet { GroundTri* t; int n, head[1 << 16]; }; static GroundSet GOWN[LINE_COUNT], GNOW, *GROUND_TO = nullptr; const double GCELL = 20.0; const int MGTRI = 4000000;
static int ground_slot(int i, int j) { return (int)(((unsigned)i * 73856093u ^ (unsigned)j * 19349663u) & 0xffff); }
static void ground_tri(V3 a, V3 b, V3 c, Col, Col, Col, int kind) {
    if (kind) return; GroundSet& G = *GROUND_TO; const V3 p[3] = {a, b, c}; double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30}; for (const V3& q : p) { lo[0] = fmin(lo[0], q.x); lo[1] = fmin(lo[1], q.z); hi[0] = fmax(hi[0], q.x); hi[1] = fmax(hi[1], q.z); }
    for (int j = (int)floor(lo[1] / GCELL); j <= (int)floor(hi[1] / GCELL); j++) for (int i = (int)floor(lo[0] / GCELL); i <= (int)floor(hi[0] / GCELL); i++) {
        if (G.n >= MGTRI) return; GroundTri& t = G.t[G.n]; for (int k = 0; k < 3; k++) { float* q = k == 0 ? t.a : k == 1 ? t.b : t.c; q[0] = (float)p[k].x; q[1] = (float)p[k].y; q[2] = (float)p[k].z; } int& h = G.head[ground_slot(i, j)]; t.next = h; h = G.n++;
    }
}
static void ground_begin(GroundSet& G) { if (!G.t) G.t = (GroundTri*)malloc(sizeof(GroundTri) * MGTRI); G.n = 0; for (int& h : G.head) h = -1; GROUND_TO = &G; WORLD_AUDIT_TRI = ground_tri; }
static double ground_drawn(const GroundSet& G, double x, double z) {      // the highest of the ground's triangles over a place
    double y = -1e9; for (int k = G.head[ground_slot((int)floor(x / GCELL), (int)floor(z / GCELL))]; k >= 0; k = G.t[k].next) {
        const float *A = G.t[k].a, *B = G.t[k].b, *C = G.t[k].c; const double d = (double)(B[2] - C[2]) * (A[0] - C[0]) + (double)(C[0] - B[0]) * (A[2] - C[2]); if (fabs(d) < 1e-6) continue;
        const double u = ((B[2] - C[2]) * (x - C[0]) + (C[0] - B[0]) * (z - C[2])) / d, v = ((C[2] - A[2]) * (x - C[0]) + (A[0] - C[0]) * (z - C[2])) / d; if (u >= -1e-6 && v >= -1e-6 && u + v <= 1 + 1e-6) y = fmax(y, u * A[1] + v * B[1] + (1 - u - v) * C[1]);
    }
    return y;
}
static struct { int k, sec, looked, under, holes, own; double most; V3 at; } STRIP;
static void strip_street(const SceneRoad& R, const Vec<V3>& P) {
    const OtherLine& O = OTHER_RAIL.of[STRIP.k];
    for (int i = 0; i + 1 < P.n; i++) for (int h = 0; h < 2; h++) for (int e = -2; e <= 2; e++) {
        V3 d = P[i + 1] - P[i]; d.y = 0; d = normalize(d); const V3 r = {-d.z, 0, d.x}, q = P[i] + (P[i + 1] - P[i]) * (h * 0.5) + r * (R.width / 2 * e / 2.0); double s, l; route_locate(*O.rd, q.x, q.z, s, l);
        if (fabs(l) > 90 || s < STRIP.sec * SECTION_LEN || s >= (STRIP.sec + 1) * SECTION_LEN || s > O.s1 || !world_strip_whole(STRIP.k, q.x, q.z)) continue;
        bool crossing = false; for (int c = 0; c < O.ncross && !crossing; c++) crossing = fabs(O.cross[c].s - s) < O.cross[c].width / 2 + 12 && fabs(l) < 14; if (crossing) continue;      // (over the rails it is laid as a piece of its own)
        const double g = ground_drawn(GNOW, q.x, q.z), over = g - (q.y + (R.kind <= 1 ? 0.15 : 0.13)); STRIP.looked++; if (g < -1e8) { STRIP.holes++; if (getenv("STRIPS")) printf("  hole at (%.1f, %.1f), %.0f of line %d, %.1f off\n", q.x, q.z, s, O.line, l); continue; }
        if (over <= 0.05) continue; const double own = ground_drawn(GOWN[O.line], q.x, q.z); if (own > g - 0.1) { STRIP.own++; continue; }
        STRIP.under++; if (getenv("STRIPS")) printf("  under by %.2f at (%.1f, %.1f), %.0f of line %d, %.1f off; kind %d width %.1f street %.2f, own ground %.2f\n", over, q.x, q.z, s, O.line, l, R.kind, R.width, q.y, own); if (over > STRIP.most) { STRIP.most = over; STRIP.at = q; }
    }
}
static void check_strips(Sim& s, int line) {
    for (int k = 0; k < OTHER_RAIL.lines; k++) {
        const OtherLine& O = OTHER_RAIL.of[k]; STRIP = {k, 0, 0, 0, 0, 0, 0, V3{0, 0, 0}}; ground_begin(GNOW); const int a = (int)(O.s0 / SECTION_LEN), b = (int)((O.s1 - 1) / SECTION_LEN); int places = 0, off = 0, far = 0; double sum = 0, most = 0; V3 at = {0, 0, 0};
        for (int sec = a; sec <= b; sec++) {
            STRIP.sec = sec; world_strip_audit(s.world, k, sec, a, strip_street);
            for (double q = sec * SECTION_LEN + 5; q < (sec + 1) * SECTION_LEN && q < O.s1; q += 10) for (int e = 0; e < 15; e++) {
                static const int AT[15] = {-90, -70, -50, -32, -20, -11, -7, 0, 7, 11, 20, 32, 50, 70, 90}; const int l = AT[e]; const Frame f = route_frame(*O.rd, q); const V3 p = f.p + f.r * (double)l; double s1, l1; route_locate(*O.rd, p.x, p.z, s1, l1); if (fabs(s1 - q) > 1 || !world_strip_whole(k, p.x, p.z)) continue;
                const double g = ground_drawn(GNOW, p.x, p.z), own = ground_drawn(GOWN[O.line], p.x, p.z), d = fabs(g - own); if (own < -1e8 || world_wet(*s.world.route, p.x, p.z)) continue; places++; if (g < -1e8) { STRIP.holes++; continue; } sum += d * d; off += d > 0.15; far += d > 0.5; if (d > most) { most = d; at = p; }
                if (d > 0.3 && getenv("STRIPS")) printf("  off by %.2f at (%.1f, %.1f), %.0f of line %d, %d off\n", g - own, p.x, p.z, q, O.line, l);
            }
        }
        int tracks = 0, buried = 0, there = 0;
        for (int j = 0; j < OTHER_RAIL.n; j++) {                 // (the tracks in it, its own and those beside it: none under the ground that is drawn, but where that line's own world has it over them as well)
            const SceneRail& p = OTHER_RAIL.rails[j]; double s1, l1; route_locate(*O.rd, p.x, p.z, s1, l1); if ((p.kind & 8192) || fabs(l1) > 90 || s1 < O.s0 || s1 > O.s1 || !world_strip_whole(k, p.x, p.z)) continue;
            const double g = ground_drawn(GNOW, p.x, p.z), own = ground_drawn(GOWN[O.line], p.x, p.z); tracks++; if (g < p.y - 0.17) continue; if (own > p.y - 0.17) { there++; continue; } buried++;
            if (getenv("STRIPS")) printf("  buried by %.2f (own %.2f) at (%.0f, %.0f), %.0f of line %d, %.0f off, kind %d\n", g - p.y + 0.17, own - p.y + 0.17, p.x, p.z, s1, O.line, l1, p.kind);
        }
        printf("line %d: line %d's strip: %d places of tracks, %d under the ground, %d there as well\n", line, O.line, tracks, buried, there);
        CHECK(GNOW.n < MGTRI && GOWN[O.line].n < MGTRI, "line %d: room for the ground (%d, %d)", line, GNOW.n, GOWN[O.line].n); CHECK(!STRIP.holes, "line %d: no ground at %d places in line %d's strip", line, STRIP.holes, O.line);
        CHECK(!STRIP.under, "line %d: in line %d's strip %d of %d places of the streets lie under the ground that is drawn, the worst %.2f m at (%.0f, %.0f)", line, O.line, STRIP.under, STRIP.looked, STRIP.most, STRIP.at.x, STRIP.at.z); CHECK(STRIP.looked > 2000, "line %d: %d places of streets in line %d's strip", line, STRIP.looked, O.line);
        CHECK(buried == 0, "line %d: %d places of tracks in line %d's strip lie under the ground", line, buried, O.line); CHECK(places > 5000 && off * 25 < places && far * 250 < places, "line %d: the ground in line %d's strip is not at the height it has in that line's own world: at %d of %d places more than 15 cm off, at %d more than 50, the most %.2f m at (%.0f, %.0f)", line, O.line, off, places, far, most, at.x, at.z);
        printf("line %d: the ground about line %d's track: %.3f m (rms) off what it is in its own world, %d of %d places more than 15 cm, the most %.2f; %d places of the streets, %d under it (and %d there too)\n", line, O.line, sqrt(sum / fmax(places, 1)), off, places, most, STRIP.looked, STRIP.under, STRIP.own);
    }
    WORLD_AUDIT_TRI = nullptr;
}
static void test_other_lines() {
    const int STEP = 20, MOST = 9000; struct Ref { V3 p; double s; }; static Ref ref[LINE_COUNT][MOST]; int nref[LINE_COUNT] = {}; const int OWN[LINE_COUNT] = {524288, 1048576, 0}, ALONE = 256;
    for (int id = 0; id < LINE_COUNT; id++) {                          // each line's own tracks past where they run clear of the others', in its own world
        line_use(id); const RouteData& rd = line_route(); CHECK(&line_route_of(id) == &rd, "line %d: its own route", id);
        for (double q = ROUTE_HOWARD + 300; id != LINE_RAVENSWOOD && q < route_length(rd) - 1 && q < ROUTE_HOWARD + 20000; q += STEP) { const Frame f = route_frame(rd, q); for (int t = 0; t <= ROUTE_TRACKS; t++) { const double l = t ? route_track(rd, q, t - 1) : 0; if (l < TRACK_ABSENT && nref[id] < MOST) ref[id][nref[id]++] = {f.p + f.r * l, q}; } }
    }
    for (int id = 0; id < LINE_COUNT; id++) {                          // (and the ground about them)
        WORLD_NO_BUILD = true; sim_line(id); sim_init(); ground_begin(GOWN[id]); double a = 1e18, b = 0; for (int line = 0; line < LINE_COUNT; line++) { if (line == id) continue; line_use(line); for (int k = 0; k < OTHER_RAIL.lines; k++) if (OTHER_RAIL.of[k].line == id) { a = fmin(a, OTHER_RAIL.of[k].s0); b = fmax(b, OTHER_RAIL.of[k].s1); } }
        sim_line(id); sim_init(); world_audit(sim_get().world, a, b); WORLD_AUDIT_TRI = nullptr; WORLD_NO_BUILD = false;
    }
    struct Train { int kind, no; V3 p; }; static Train at[LINE_COUNT][NSL_MAX_TRAINS + CTA_MAX_TRAINS]; int nat[LINE_COUNT] = {};
    for (int line = 0; line < LINE_COUNT; line++) {
        WORLD_NO_BUILD = true; sim_line(line); sim_init(); Sim& s = sim_get(); const RouteData& rd = *s.world.route; const OtherRailway& O = OTHER_RAIL; CHECK(O.lines == LINE_COUNT - 1, "line %d sees %d others", line, O.lines);
        int places = 0, ends = 0, under = 0; double offMost = 0, upMost = 0;
        for (int k = 0; k < O.lines; k++) {
            const OtherLine& L = O.of[k]; if (L.own >= L.s1) continue; CHECK(L.line != LINE_EVANSTON || L.s1 > route_length(*L.rd) - 2, "line %d: the Evanston line is there to its end (%.0f of %.0f)", line, L.s1, route_length(*L.rd)); CHECK(L.line != LINE_MAIN || L.s1 > ROUTE_HOWARD + 9000, "line %d: the main line is there as far as %.0f", line, L.s1);
            for (int i = 0; i < nref[L.line]; i++) {
                const Ref& r = ref[L.line][i]; if (r.s < L.own + 1 || r.s > L.s1 - 1) continue; double best = 1e9, up = 9;
                for (int j = 0; j < O.n; j++) { const SceneRail& a = O.rails[j]; if (a.next != j + 1 || !(a.kind & OWN[L.line]) || fabs(a.x - r.p.x) > 20 || fabs(a.z - r.p.z) > 20) continue; const SceneRail& b = O.rails[j + 1]; const double dx = b.x - a.x, dz = b.z - a.z, u = fmax(0, fmin(1, ((r.p.x - a.x) * dx + (r.p.z - a.z) * dz) / fmax(dx * dx + dz * dz, 1e-9))), d = hypot(a.x + dx * u - r.p.x, a.z + dz * u - r.p.z); if (d < best) { best = d; up = fabs(a.y + (b.y - a.y) * u - r.p.y); } }
                places++; offMost = fmax(offMost, best); upMost = fmax(upMost, up); CHECK(best < 0.15 && up < 0.15, "line %d: line %d's track at %.0f of it is not where it has it: %.2f m off, %.2f m over or under", line, L.line, r.s, best, up);
            }
        }
        for (int j = 0; j < O.n; j++) {
            const SceneRail& a = O.rails[j]; const bool own = a.kind & (OWN[0] | OWN[1]), on = a.next == j + 1, before = j && O.rails[j - 1].next == j;
            bool strip = false; for (int k = 0; k < O.lines && !strip; k++) { double q, l; route_locate(*O.of[k].rd, a.x, a.z, q, l); strip = fabs(l) < 90 && q > O.of[k].s0 && q < O.of[k].s1 && world_strip_whole(k, a.x, a.z); }      // (the ground as it is drawn there: check_strips)
            if (!strip && !(a.kind & (8192 | 4096 | 33554432)) && (own || ((a.kind >> 3) & 15) == 15) && world_ground(rd, a.x, a.z) > a.y - 0.17) { under++; CHECK(false, "line %d: the ground lies %.2f m over the ties of another line's %s at (%.0f, %.0f)", line, world_ground(rd, a.x, a.z) - a.y + 0.17, own ? "track" : "side track", a.x, a.z); }      // (the ties' tops lie 0.17 m under the rails'; not in tunnel or an open cut, nor on a bridge of the C&NW's bank)
            if (!own) continue;
            if (on == before || (a.kind & ALONE)) continue;
            ends++; double best = 1e9; const V3 p = {a.x, a.y, a.z};
            auto near_ = [&](const SceneRail& c, const SceneRail& b) { const double dx = b.x - c.x, dz = b.z - c.z, u = fmax(0, fmin(1, ((p.x - c.x) * dx + (p.z - c.z) * dz) / fmax(dx * dx + dz * dz, 1e-9))); if (fabs(c.y + (b.y - c.y) * u - p.y) < 0.6) best = fmin(best, hypot(c.x + dx * u - p.x, c.z + dz * u - p.z)); };
            for (int i = 0; i + 1 < O.n; i++) if (O.rails[i].next == i + 1 && i != j && i + 1 != j && fabs(O.rails[i].x - p.x) < 30 && fabs(O.rails[i].z - p.z) < 30) near_(O.rails[i], O.rails[i + 1]);
            for (int i = 0; i + 1 < NBRANCH_RAILS; i++) if (BRANCH_RAILS[i].next == i + 1 && rail_here(i) && !rail_given(i) && fabs(BRANCH_RAILS[i].x - p.x) < 30 && fabs(BRANCH_RAILS[i].z - p.z) < 30) near_(BRANCH_RAILS[i], BRANCH_RAILS[i + 1]);
            bool edge = false; for (int k = 0; k < O.lines; k++) { const V3 e = route_frame(*O.of[k].rd, O.of[k].s1).p; edge = edge || hypot(e.x - p.x, e.z - p.z) < 30; }
            { double q, l; route_locate(rd, p.x, p.z, q, l); if (q > 0 && q < route_length(rd) && fabs(l) < 30 && fabs(route_frame(rd, q).p.y - p.y) < 0.6) for (int t = 0; t <= ROUTE_TRACKS; t++) { const double w = t ? route_track(rd, q, t - 1) : 0; if (w < TRACK_ABSENT) best = fmin(best, fabs(l - w)); } }
            CHECK(edge || best < 1.0, "line %d: another line's own track ends at (%.0f, %.0f), the next one %.1f m off", line, p.x, p.z, best > 1e8 ? -1.0 : best);
        }
        check_strips(s, line); if (getenv("STRIPS")) { WORLD_NO_BUILD = false; continue; }
        // half an hour of its trains
        sim_other_trains(true); sim_player_train(0); sim_free_camera(route_length(rd) - 400, 1950, 157, 10 * 3600.0, 1); static int downs[MAX_CROSSINGS], ups[MAX_CROSSINGS]; for (int i = 0; i < MAX_CROSSINGS; i++) downs[i] = ups[i] = 0;
        bool to = false, from = false; double nsl[LINE_COUNT] = {}; int late = 0; const V3 linden = route_frame(line_route_of(LINE_EVANSTON), 33206).p;
        for (int q = 0; q < 1800; q++) {
            sim_step(1.0);
            for (int i = 0; i < CTA_MAX_TRAINS; i++) { double f, v, l; int d; if (!cta_on_other(s.cta, i, LINE_EVANSTON, f, d, v, l)) continue; if (hypot(route_frame(line_route_of(LINE_EVANSTON), f).p.x - linden.x, route_frame(line_route_of(LINE_EVANSTON), f).p.z - linden.z) < 120) (d > 0 ? to : from) = true; }
            for (int i = 0; i < NSL_MAX_TRAINS; i++) { double f, v, l; int d; const int way = s.nsl.trains[i].way; if (nsl_train(s.nsl, i, f, d, v, l, way) && f > nsl[way] && f < ROUTE_HOWARD + 10000) nsl[way] = f; }
            OtherCross C; for (int j = 0; sim_other_crossing(j, C); j++) {
                const double g = s.crossings[C.index].gate; if (g < 0.02) ups[C.index]++; if (q < 60) continue; bool on = false; double f, v, l; int d;
                for (int k = 0; k < O.lines && !on; k++) { double x, lat; route_locate(*O.of[k].rd, C.at.x, C.at.z, x, lat); if (fabs(lat) > 12 || x < O.of[k].s0) continue;      // (on which line it is)
                    for (int i = 0; i < CTA_MAX_TRAINS && !on; i++) on = cta_on_other(s.cta, i, O.of[k].line, f, d, v, l) && (f - x) * d > 2 && (f - d * l - x) * d < -2;
                    for (int i = 0; i < NSL_MAX_TRAINS && !on; i++) on = nsl_train(s.nsl, i, f, d, v, l, O.of[k].line) && (f - x) * d > 2 && (f - d * l - x) * d < -2; }
                if (on) { downs[C.index]++; if (g < 0.5) { late++; if (getenv("GATES")) printf("  line %d: crossing %d at (%.0f, %.0f) gate %.2f, second %d, train f %.0f x %.0f v %.1f l %.0f\n", line, C.index, C.at.x, C.at.z, g, q, f, 0.0, v, l); } }
            }
        }
        CHECK((to && from) || line == LINE_EVANSTON, "line %d: a CTA train came to Linden Avenue (%d) and one left it (%d) in half an hour", line, to, from); CHECK(nsl[LINE_MAIN] > ROUTE_HOWARD + 6000 && nsl[LINE_EVANSTON] > ROUTE_HOWARD + 6000, "line %d: the North Shore's trains run on past Howard Street on both lines (to %.0f and %.0f)", line, nsl[0], nsl[1]);
        int crossings = 0, used = 0, up = 0; OtherCross C; for (int j = 0; sim_other_crossing(j, C); j++) { crossings++; used += downs[C.index] > 0; up += ups[C.index] > 0; }
        CHECK(crossings > 8 && used > crossings / 3 && up == crossings && late == 0, "line %d: %d level crossings of other lines, a train on %d of them, %d with their gates up at some time; gates not down for a train %d times", line, crossings, used, up, late);
        for (int i = 0; i < NSL_MAX_TRAINS; i++) { double f, v, l; int d; const int way = s.nsl.trains[i].way; if (nsl_train(s.nsl, i, f, d, v, l, way)) at[line][nat[line]++] = {-1, s.nsl.trains[i].no, route_frame(line_route_of(way), f).p}; }
        for (int i = 0; i < CTA_MAX_TRAINS; i++) if (s.cta.trains[i].live) at[line][nat[line]++] = {s.cta.trains[i].line, 0, cta_train_point(s.cta, line_through(), i)};
        printf("line %d: the other lines' own tracks: %d places, at most %.3f m off and %.3f m over or under what they are on their own line; %d ends, %d under the ground; %d level crossings, a train on %d of them in half an hour; %d trains out\n", line, places, offMost, upMost, ends, under, crossings, used, nat[line]);
        CHECK(places > 300 || line == LINE_RAVENSWOOD, "line %d: %d places looked at", line, places); WORLD_NO_BUILD = false;
    }
    int same = 0; for (int i = 0; i < nat[0]; i++) for (int j = 0; j < nat[1]; j++) if (at[0][i].kind == at[1][j].kind && at[0][i].no == at[1][j].no && length(at[0][i].p - at[1][j].p) < 2) { same++; break; }
    CHECK(nat[0] == nat[1] && same == nat[0], "the trains are the same from the main line and from the Evanston line: %d of %d and %d", same, nat[0], nat[1]); printf("the trains from the main line and from the Evanston line after half an hour: %d and %d, %d of them the same at the same place\n", nat[0], nat[1], same);
    sim_line(LINE_MAIN);
}
static void check_track_ends(int line) {
    static const struct { const char* what; double x, z, r; } KNOWN[] = {
        {"the Metropolitan 'L' west of the Loop", 2344, 15790, 25}, {"the Lake Street 'L'", 1951, 14887, 25}, {"the branch at 40th Street", 2508, 21994, 25}, {"the North Western's terminal, at its train shed", 2737, 15190, 40}, {"North Water terminal", 3495, 14570, 25},
        {"a stub on the deck by Fullerton Avenue", 1721, 11404, 15}};
    const OtherRailway& O = OTHER_RAIL; const RouteData& rd = line_route(); const double len = route_length(rd); CHECK(O.lines == LINE_COUNT - 1 && O.n > 1000 && O.ncells > 20, "line %d: the other lines' railways are there (%d, %d points)", line, O.lines, O.n);
    struct Seg { float ax, ay, az, bx, by, bz; int id; }; static Seg seg[200000]; int n = 0, id = 0, known = 0;
    auto in = [](double x, double z) { return x > -6000 && x < 5000 && z > -8500; }; auto add = [&](V3 a, V3 b) { if (n < 200000 && in(a.x, a.z)) seg[n++] = Seg{(float)a.x, (float)a.y, (float)a.z, (float)b.x, (float)b.y, (float)b.z, id}; };
    for (int k = -1; k < ROUTE_TRACKS; k++) { id++; for (double s = 5; s < len && s < ROUTE_HOWARD + 8000; s += 5) { const double a = k < 0 ? 0 : route_track(rd, s - 5, k), b = k < 0 ? 0 : route_track(rd, s, k); if (a >= TRACK_ABSENT || b >= TRACK_ABSENT) continue; const Frame f = route_frame(rd, s - 5), g = route_frame(rd, s); add(f.p + f.r * a, g.p + g.r * b); } }
    { Frame f, g; id++; for (double s = rd.altS0 + 1; s + 5 < rd.altS1; s += 5) if (route_alt_frame(rd, s, f) && route_alt_frame(rd, s + 5, g)) add(f.p, g.p); }
    struct End { V3 p; int id; }; static End end[8000]; int ne = 0;
    for (int which = 0; which < 2; which++) {
        const SceneRail* L = which ? O.rails : BRANCH_RAILS; const int m = which ? O.n : NBRANCH_RAILS; auto here = [&](int i) { return (which || (rail_here(i) && !rail_given(i))) && !(L[i].kind & 8192); }; auto at = [&](int i) { V3 p = {L[i].x, L[i].y, L[i].z}; if (!which && i) rail_cut(i - 1, p); return p; };      // (rail_given: laid with another line's sections, and so in its list)
        for (int i = 0; i < m; i++) {
            const bool on = L[i].next == i + 1 && here(i), before = i && L[i - 1].next == i && here(i - 1); if (!before) id++; if (on) add(at(i), at(i + 1));
            if (on == before || !(L[i].kind & 1) || (L[i].kind & 128) || !in(L[i].x, L[i].z) || ne >= 8000) continue;
            if (L[i].y - world_ground(rd, L[i].x, L[i].z) > 2) end[ne++] = End{at(i), id};
        }
    }
    auto off = [&](V3 p, int but, double* y) {      // how far the nearest other track lies from a place, at about its height
        double best = 1e9; for (int k = 0; k < n; k++) { const Seg& s = seg[k]; if (s.id == but || fabs(s.ax - p.x) > 20 || fabs(s.az - p.z) > 20) continue; const double dx = s.bx - s.ax, dz = s.bz - s.az, u = fmax(0, fmin(1, ((p.x - s.ax) * dx + (p.z - s.az) * dz) / fmax(dx * dx + dz * dz, 1e-9))), h = s.ay + (s.by - s.ay) * u, d = hypot(s.ax + dx * u - p.x, s.az + dz * u - p.z); if (fabs(h - p.y) < 1.5 && d < best) { best = d; if (y) *y = h; } }
        return best;
    };
    for (int i = 0; i < ne; i++) {
        bool is = false; for (auto& k : KNOWN) is = is || hypot(end[i].p.x - k.x, end[i].p.z - k.z) < k.r; if (is) { known++; continue; }
        const double d = off(end[i].p, end[i].id, nullptr); CHECK(d <= 1.5, "line %d: a track on its steel ends in mid air at (%.0f, %.0f), the next one %.1f m off", line, end[i].p.x, end[i].p.z, d > 1e8 ? -1.0 : d);
    }
    int seen = 0; for (int p = 0; p < CTA_NPATHS; p++) for (int k = 0; k < CTA_PATHS[p].n; k += 40) {
        const CtaPathPt& q = CTA_PATHS[p].pt[k]; const int whose = q.col < 5 ? LINE_MAIN : q.col < 7 ? LINE_EVANSTON : LINE_RAVENSWOOD; if (whose == LINE_MAIN || whose == line) continue; double y = q.y; const double d = off(V3{q.x, q.y, q.z}, -1, &y); seen++;
        CHECK(d < 0.4 && fabs(y - q.y) < 0.6, "line %d: the %s's course at (%.0f, %.0f) lies %.2f m from the rails, %.2f m over them", line, CTA_PATHS[p].name, q.x, q.z, d, q.y - y);
    }
    CHECK(seen > 100, "line %d: the computer's trains run on over that railway (%d places)", line, seen); CHECK(ne > 50, "line %d: ends on their steel looked at (%d, %d of them known)", line, ne, known);
}
// The landmarks seen from far off (the owner, 30 December 2026: "ideally a landmark in the distance should be placed at its true elevation, and only
// visible as far as some part of it would be above the horizon"): what the earth's curve hides; every one on its own ground, on every line, off the
// map as on it; and from a cab none is drawn whose top is below the horizon, each let down more the farther off, none by a jump where the near layer begins.
static void test_far_landmarks() {
    CHECK(skyline_hidden(5000, 3) == 0 && skyline_hidden(6600, 3) == 0, "nothing is hidden this side of the eye's horizon");
    const double tops[4] = {8, 25, 60, 184}, eyes[2] = {3, 9}, places[4] = {31.0, 45.68, 60.7, 85.0};
    for (double h : tops) for (double e : eyes) {
        const double d = 3856 * (sqrt(e) + sqrt(h));      // the old rule of thumb, with the light's bending: 3.86 km for the square root of a metre
        CHECK(fabs(skyline_hidden(d, e) - h) < 0.02 * h, "%.0f m of it hidden at %.1f km from an eye %.0f m up (%.1f)", h, d / 1000, e, skyline_hidden(d, e));
    }
    for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) {      // (the main line last: it is the one the rest is tried on)
        sim_line(line); sim_init(); const Sim& s = sim_get(); int off = 0, onLand = 0;      // (taken hold of after it is set up: until 0.3.40 this looked at the one before it, the main line's, both times)
        CHECK(NSKYLINE_LEVEL == s.nsky, "a ground height on record for each landmark (%d of %d)", NSKYLINE_LEVEL, s.nsky);
        for (int b = 0; b < s.nsky; b++) {
            const V3 p = s.skyPos[b]; double y; const bool out = !world_has_ground(*s.world.route, p.x, p.z), shore = out && !SKYLINE_LEVEL[b].over && shore_land_at(p.x, p.z, y) == SHORE_LAND, own = out && !shore; off += own; onLand += shore;
            if (shore) CHECK(p.y - y > -0.3 && p.y - y < (skyline_church_model(b) ? 1.5 : 0.3), "line %d: landmark %d stands at %.2f, the land out to the lake is at %.2f there", line, b, p.y, y);      // (a church seen into: on the highest ground under it)
            if (!(shore && (p.x < SHORE_ENDS[0] || p.z < SHORE_ENDS[1]))) CHECK(fabs(p.y - SKYLINE_LEVEL[b].ground) < (own || SKYLINE_LEVEL[b].over ? 0.01 : 4.0), "line %d: landmark %d stands at %.1f, the survey has %.1f there", line, b, p.y, SKYLINE_LEVEL[b].ground);
        }
        CHECK(off + onLand >= 3, "line %d: some stand beyond its map (%d), or on the land out to the lake (%d)", line, off, onLand);
        check_track_ends(line); check_houses_off_track(line); check_lots(line); check_planted(line); if (line == LINE_MAIN) { check_rail_beds(); check_over_rails(); }
    }
    const Sim& s = sim_get(); const RouteData& rd = *s.world.route;
    for (double mi : places) for (int lamps = 0; lamps < 2; lamps++) {
        const V3 eye = route_frame(rd, mi * 1609.344).p + V3{0, 2.6, 0}; const double eh = sim_eye_height(eye); int shown = 0, gone = 0;
        CHECK(eh >= 2 && eh < 25, "%.2f mi: the cab's eye is %.1f m over the country", mi, eh);
        for (int b = 0; b < s.nsky; b++) {
            const double d = hypot(s.skyPos[b].x - eye.x, s.skyPos[b].z - eye.z), top = s.skyFar[b].hi[1], hid = skyline_hidden(d, eh); double down = -1;
            const bool on = sim_landmark_far(b, eye, eh, lamps != 0, &down); shown += on;
            if (on) { CHECK(d >= 4500 && fabs(down - hid) < 0.01 && down < top, "%.2f mi: landmark %d, %.1f km off and %.0f m high, is drawn %.1f m down", mi, b, d / 1000, top, down); }
            else if (d >= 4500 && d < SKYLINE_REACH) { gone++; CHECK(hid >= top, "%.2f mi: landmark %d, %.1f km off and %.0f m high, is left out with %.1f m hidden", mi, b, d / 1000, top, hid); }
            if (d < 5400) CHECK(hid == 0, "%.2f mi: landmark %d, %.1f km off, is let down %.2f m", mi, b, d / 1000, hid);
        }
        CHECK(shown > 0, "%.2f mi: some landmarks show from afar (%d, and %d below the horizon)", mi, shown, gone);
    }
}
// The buildings of the kit (data/kit, docs/KIT.md): each is built in its three forms, more of it the nearer one is, all of it about its own plan; it is
// light enough for what it is drawn at; and nothing of the scene stands in one, neither a building nor a street (tools/build_scene.py, WALLS).
// Snow on the landmarks' roofs (src/snow.h): which faces are marked for it, on a small building made up for this
static void test_snow() {
    static MeshBuilder mb; const Col red = {120, 50, 40, 255}, water = {40, 70, 110, 255}, tile = {40, 84, 66, 255};
    auto mark = [&](int v) { const float* n = mb.v[v].n; return (int)floor(sqrt((double)n[0] * n[0] + (double)n[1] * n[1] + (double)n[2] * n[2]) * 127 / 4 + 0.5) - 32 - SNOW_MARK; };
    auto flat = [&](double x0, double x1, double z0, double z1, double y, Col c) { const int v = mb.v.n; mb.quad(V3{x0, y, z1}, V3{x1, y, z1}, V3{x1, y, z0}, V3{x0, y, z0}, c); return v; };
    mb.clear();
    const int roof = flat(0, 20, 0, 20, 10, red), wall = mb.v.n; mb.quad(V3{0, 0, 20}, V3{20, 0, 20}, V3{20, 10, 20}, V3{0, 10, 20}, red);
    const int sill = flat(0, 20, 20, 20.12, 5, red), rib = flat(4, 4.3, 0, 20, 10.18, red), pond = flat(30, 60, 0, 30, 0.4, water), top = flat(100, 120, 0, 20, 160, red), lamp = flat(130, 140, 0, 10, 5, Col{250, 230, 180, 90});
    const int slope = mb.v.n; mb.quad(V3{200, 10, 20}, V3{240, 10, 20}, V3{240, 20, 0}, V3{200, 20, 0}, tile);      // a long roof as steep as a house's
    const int spire = mb.v.n; mb.quad(V3{300, 10, 5}, V3{310, 10, 5}, V3{310, 30, 0}, V3{300, 30, 0}, red);
    const int porch = flat(210, 230, 2, 12, 1, red);                                                                // under it
    snow_marks(mb);
    CHECK(mark(roof) == 4, "snow lies whole on a flat roof (%d quarters)", mark(roof)); CHECK(mark(slope) == 4, "and on a sloping one, which does not cover itself, green tiles or not (%d)", mark(slope));
    CHECK(mark(rib) == 4, "a rib on a roof is as white as the roof (%d)", mark(rib));
    CHECK(mark(wall) < 1 && mark(sill) < 1 && mark(spire) < 1, "none on a wall, a sill or a spire (%d, %d, %d)", mark(wall), mark(sill), mark(spire));
    CHECK(mark(pond) < 1 && mark(lamp) < 1 && mark(porch) < 1, "none on water, on lamplit glass or under a roof (%d, %d, %d)", mark(pond), mark(lamp), mark(porch));
    CHECK(mark(top) <= 1, "hardly any on a skyscraper's top (%d)", mark(top)); mb.clear();
}
// The smoke of the landmarks' stacks (src/smoke.h): the winds, and that the puffs drift off downwind, evenly, and are gone when they should be
static void test_smoke() {
    double most = 0, least = 99; for (int d = 0; d < 365; d++) for (int h = 0; h < 24; h += 3) { const Wind w = smoke_wind(d % 2, 1950, d, h * 3600.0); most = m_max(most, w.speed); least = m_min(least, w.speed); if (fabs(length(w.to) - 1) > 1e-6) most = 1e9; }
    CHECK(least > 1.5 && most < 12, "the wind blows %.1f to %.1f m/s through the year", least, most);
    const Wind jan = smoke_wind(0, 1950, 14, 43200), jul = smoke_wind(0, 1950, 195, 43200); CHECK(jan.to.x > 0.5 && jul.to.z < -0.3, "from the west in January, from the south-west in July (%.0f and %.0f degrees)", jan.from, jul.from);
    int kinds[SMOKE_KINDS] = {}, best = -1; double tall = 0; const int ns = smoke_stacks();
    for (int i = 0; i < ns; i++) { int of, kind; V3 m; double r; if (!smoke_stack(i, &of, &m, &r, &kind)) continue; kinds[kind]++; if (kind == SMOKE_WORKS && m.y > tall) { tall = m.y; best = i; } }
    printf("  smoke: %d chimneys (%d works', %d power and boiler houses', %d smokehouses', %d roundhouse jacks, %d other boilers', %d stoves' and fireplaces')\n", ns, kinds[SMOKE_WORKS], kinds[SMOKE_POWER], kinds[SMOKE_FLUE], kinds[SMOKE_JACK], kinds[SMOKE_BOILER], kinds[SMOKE_HOUSE]);
    CHECK(kinds[SMOKE_WORKS] >= 10 && kinds[SMOKE_POWER] >= 5 && kinds[SMOKE_BOILER] >= 20 && kinds[SMOKE_HOUSE] >= 20 && ns <= SMOKE_RUNS * 3 / 4, "the works and the power houses smoke, and the other buildings' chimneys; there is room for more (%d of %d)", ns, SMOKE_RUNS);
    int school = -1;
    {   // whose: St. Edward's has a boiler house's chimney; the Allerton's hidden in its lantern is none to the eye, and Marywood's tower is an observatory: its one chimney is a flue on the wall, and there, where people live and eat, a fire burns in summer too
        int edward = -1, kitchens = 0; bool wrong = false; auto is = [](const char* q, const char* name) { while (*q && *q == *name) { q++; name++; } return *q == *name; };
        for (int i = 0; i < ns; i++) { int of, kind; V3 m; if (!smoke_stack(i, &of, &m, nullptr, &kind) || !skyline_model(of) || skyline_model(of)->kind < MODEL_KIT) continue;
            const char* name = KIT_NAMES[skyline_model(of)->kind - MODEL_KIT]; if (is(name, "st_edward_racine")) edward = i; const bool wood = is(name, "marywood_academy"); wrong = wrong || is(name, "allerton_hotel") || (wood && m.y > 24); if (kind == SMOKE_BOILER && (wood || is(name, "taylor_orphan_asylum"))) kitchens++; }
        CHECK(edward >= 0 && !wrong, "St. Edward's chimney smokes, and no lantern or tower does"); school = edward;
        CHECK(kitchens == 3, "one chimney at Marywood Academy and two at the large children's home in Racine smoke all the year, for the kitchen and the hot water (%d)", kitchens);
    }
    {   // the navy's camps at Great Lakes, drawn section by section with the line: their boiler houses' stacks smoke too, from the tops of the stacks as they are drawn
        int nb = 0, ns2 = 0; double off = 0; for (int i = 0; i < NCAMPS; i++) nb += CAMPS[i].kind == CAMP_BOILER;
        for (int i = 0; i < ns; i++) { int of, kind; V3 m; double r; if (!smoke_stack(i, &of, &m, &r, &kind) || !skyline_model(of) || skyline_model(of)->kind != MODEL_NAVY_CAMPS) continue; ns2++;
            const V3 at = sim_get().skyPos[of] + m; const double up = at.y - world_ground(*sim_get().world.route, at.x, at.z); off = m_max(off, m_min(m_abs(up - 31), m_abs(up - 20))); }
        CHECK(nb >= 3 && ns2 == 3 * nb && off < 2.5, "the navy's boiler houses smoke: %d stacks of %d houses, their tops no more than %.1f m from where they are drawn", ns2, nb, off);
    }
    if (best < 0) return;
    int of, kind; V3 mouth; double r; smoke_stack(best, &of, &mouth, &r, &kind);
    static V3 place[SKYLINE_MAX]; for (int i = 0; i < SKYLINE_MAX; i++) place[i] = V3{1e6 + i * 1e4, 0, 0}; place[of] = V3{0, 0, 0};
    const int ROOM = 1500; static GpuVertex row[ROOM * SMOKE_PUFF_V]; const float light[9] = {1, 1, 1, 0.4f, 0.4f, 0.4f, 0.2f, 0.2f, 0.2f};
    auto middle = [&](double t, double reach, int hour, V3* c, double* far) {
        SmokeFrame f; f.wind = smoke_wind(0, 1950, 14, hour * 3600.0); const V3 side = {-f.wind.to.z, 0, f.wind.to.x}; f.eye = side * 900.0 + V3{0, mouth.y, 0}; f.b = side; f.u = V3{0, 1, 0}; f.r = cross(f.u, f.b); f.tanW = 2; f.tanH = 1.2;
        f.light = light; f.lightDir = V3{0, 1, 0}; f.time = t; f.day = 14; f.weekday = 3; f.clock = hour * 3600.0; f.reach = reach; f.share = 1; f.most = 1 << 20;
        const int n = smoke_fill(f, place, SKYLINE_MAX, row, ROOM, nullptr, nullptr); const GpuVertex* out = row + (ROOM - n) * SMOKE_PUFF_V; V3 m = {0, 0, 0}; *far = 0;
        for (int i = 0; i < n * SMOKE_PUFF_V; i++) { const V3 p = V3{out[i].p[0], out[i].p[1], out[i].p[2]} + f.eye - mouth; m = m + p * (1.0 / (n * SMOKE_PUFF_V)); *far = m_max(*far, length(p)); }
        *c = m; return n;
    };
    V3 a, b, c; double fa, fb; const Wind w = smoke_wind(0, 1950, 14, 36000); const int n = middle(1000, 4000, 10, &a, &fa), n2 = middle(1000 + 1.0 / 60, 4000, 10, &b, &fb);
    CHECK(n > 10 && n < ROOM && dot(a, w.to) > 20 && fabs(dot(a, V3{-w.to.z, 0, w.to.x})) < 0.5 * dot(a, w.to) && a.y > 0, "a works' plume of %d puffs lies downwind of its stack and over it (%.0f m along the wind, %.0f up)", n, dot(a, w.to), a.y);
    CHECK(fa < 1500 && abs(n2 - n) <= 1 && length(b - a) < 0.6, "it keeps within bounds (%.0f m) and goes on evenly from one frame to the next (%.2f m, %d puffs and %d)", fa, length(b - a), n, n2);
    CHECK(middle(1000, 500, 10, &c, &fb) == 0, "none is made for a stack out of reach");
    // any other building's chimney: lighter than a works', most of it in the cold, and seen from nearer; a small one's fire is out in summer
    auto plume = [&](int i, int day, double away, double* dense) {
        int o, k; V3 m; double rr; smoke_stack(i, &o, &m, &rr, &k); for (int q = 0; q < SKYLINE_MAX; q++) place[q] = V3{1e6 + q * 1e4, 0, 0}; place[o] = V3{0, 0, 0};
        SmokeFrame f; f.wind = smoke_wind(0, 1950, day, 36000); const V3 side = {-f.wind.to.z, 0, f.wind.to.x}; f.eye = side * away + V3{0, m.y, 0}; f.b = side; f.u = V3{0, 1, 0}; f.r = cross(f.u, f.b); f.tanW = 2; f.tanH = 1.2;
        f.light = light; f.lightDir = V3{0, 1, 0}; f.time = 1000; f.day = day; f.weekday = 3; f.clock = 36000; f.reach = 4000; f.share = 1; f.most = 1 << 20;
        const int np = smoke_fill(f, place, SKYLINE_MAX, row, ROOM, nullptr, nullptr); *dense = 0; for (int q = 0; q < np; q++) *dense = m_max(*dense, row[(ROOM - np + q) * SMOKE_PUFF_V].c[3] / 255.0);
        return np;
    };
    int house = -1; double widest = 0; for (int i = 0; i < ns; i++) { double rr; int k; smoke_stack(i, nullptr, nullptr, &rr, &k); if (k == SMOKE_HOUSE && rr > widest) { widest = rr; house = i; } }
    if (house < 0 || school < 0) return;
    double dw, dj, du, dh, dd; const int nw = plume(best, 15, 300, &dw), nj = plume(school, 15, 300, &dj), nu = plume(school, 182, 300, &du), nh = plume(house, 15, 300, &dh);
    CHECK(nj > 5 && nu > 5 && nw > 5 && dj < 0.85 * dw && du < 0.8 * dj && du > 0.08, "St. Edward's smoke is lighter than a works' (%.2f at the densest, %.2f) and lighter yet on the first of July (%.2f); %d, %d and %d puffs", dj, dw, du, nj, nw, nu);
    int out = 0; for (int d = 150; d <= 258; d += 6) out += plume(house, d, 300, &dd) == 0;
    CHECK(nh > 5 && dh < dj && plume(house, 182, 300, &dd) == 0 && out == 19 && plume(house, 110, 300, &dd) > 0 && plume(house, 295, 300, &dd) > 0, "a small chimney smokes in the heating season (%d puffs on 15 January, %.2f at the densest) and not in summer (%d of 19 days without)", nh, dh, out);
    CHECK(plume(school, 15, 2600, &dd) == 0 && plume(best, 15, 2600, &dd) > 0, "it is seen from nearer than a works'");
}
static void test_kit() {
    static MeshBuilder mb; long sum[3] = {0, 0, 0}; int plain = 0;
    for (int k = 0; k < NKIT; k++) {
        int n[3]; double lo[3][3], hi[3][3]; bool good = true;
        for (int f = 0; f < 3; f++) {
            mb.clear(); kit_model(mb, k, V3{0, 0, 0}, 1, 0, f, 0.5); n[f] = (mb.io.n + mb.ib.n) / 3; sum[f] += n[f];
            for (int j = 0; j < 3; j++) { lo[f][j] = 1e9; hi[f][j] = -1e9; }
            for (int i = 0; i < mb.v.n; i++) for (int j = 0; j < 3; j++) { const double q = mb.v[i].p[j]; if (!(q > -500 && q < 500)) good = false; lo[f][j] = m_min(lo[f][j], q); hi[f][j] = m_max(hi[f][j], q); }
        }
        CHECK(good, "%s: every corner of it is a number, and near it", KIT_NAMES[k]);
        CHECK(n[0] >= 10 && n[0] <= 3000 && n[1] <= 7000 && n[2] >= n[1] && n[2] <= 60000, "%s: %d triangles far, %d near, %d close to", KIT_NAMES[k], n[0], n[1], n[2]);
        for (int f = 0; f < 2; f++) CHECK(fabs(lo[f][0] - lo[2][0]) < 8 && fabs(hi[f][0] - hi[2][0]) < 8 && fabs(lo[f][2] - lo[2][2]) < 8 && fabs(hi[f][2] - hi[2][2]) < 8 && hi[f][1] < hi[2][1] + 1 && hi[f][1] > hi[2][1] * 0.6,
            "%s: its form %d is as large as the one close to (%.1f m high, %.1f)", KIT_NAMES[k], f, hi[f][1], hi[2][1]);
    }
    printf("  the kit: %d buildings, %ld triangles far, %ld near, %ld close to\n", NKIT, sum[0], sum[1], sum[2]);
    // the scene's buildings and streets against their ground plans
    const Sim& s = sim_get(); const SceneData& sc = *s.world.scene; int in[SKYLINE_MAX] = {}, street[SKYLINE_MAX] = {};
    for (int b = 0; b < sc.bldSec[sc.nsec]; b++) {
        const SceneBuilding& bl = sc.blds[b]; double cx = 0, cz = 0; for (int q = 0; q < bl.n; q++) { cx += sc.bpts[(bl.first + q) * 2] / bl.n; cz += sc.bpts[(bl.first + q) * 2 + 1] / bl.n; }
        const int k = skyline_in_kit(cx, cz); if (k >= 0) in[k]++;
    }
    for (int r = 0; r < sc.roadSec[sc.nsec]; r++) for (int q = 0; q < sc.roads[r].n && sc.roads[r].kind <= 3 && !(sc.roads[r].flags & (ROAD_BRIDGE | ROAD_TUNNEL)); q++) {
        const int k = skyline_in_kit(sc.rpts[(sc.roads[r].first + q) * 2], sc.rpts[(sc.roads[r].first + q) * 2 + 1]); if (k >= 0) street[k]++;
    }
    // and what else of the scene may not lie in one: trees, car lots, power towers, graves, the streets' traffic, and the tracks (a river may: a wall that stood in the water)
    enum { TREE, LOT, TOWER, GRAVE, TRAFFIC, TRACK, SORTS }; static const char* const SORT[SORTS] = {"tree", "car lot", "power tower", "grave", "piece of a street's traffic", "track"}; static int lie[SKYLINE_MAX][SORTS]; for (auto& q : lie) for (int& n : q) n = 0;
    auto put = [&](int sort, double x, double z, double over = 0) { const int k = skyline_in_kit(x, z, over); if (k >= 0) lie[k][sort]++; };
    for (int i = 0; i < sc.treeSec[sc.nsec]; i++) put(TREE, sc.trees[i].x, sc.trees[i].z);
    for (int i = 0; i < sc.lotSec[sc.nsec]; i++) { const SceneLot& l = sc.lots[i]; for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) put(LOT, l.x + l.ux * l.hl * a - l.uz * l.hw * b, l.z + l.uz * l.hl * a + l.ux * l.hw * b); }
    for (int i = 0; i < sc.ntowers; i++) put(TOWER, sc.towers[i].x, sc.towers[i].z);
    for (int i = 0; i < sc.stoneSec[sc.nsec]; i++) put(GRAVE, sc.stones[i].x, sc.stones[i].z);
    for (int i = 0; i < sc.npaths; i++) for (int q = 0; q < sc.paths[i].n; q++) if (sc.ppts[(sc.paths[i].first + q) * 3 + 2] == 0) put(TRAFFIC, sc.ppts[(sc.paths[i].first + q) * 3], sc.ppts[(sc.paths[i].first + q) * 3 + 1]);
    for (int i = 0; i < NBRANCH_RAILS; i++) if (!(BRANCH_RAILS[i].kind & 8192)) put(TRACK, BRANCH_RAILS[i].x, BRANCH_RAILS[i].z, BRANCH_RAILS[i].kind & 1 ? 4.6 : 0);      // (a station's back rooms stand under the 'L')
    for (double at = 0; at < route_length(*s.world.route); at += 5) { const Frame f = route_frame(*s.world.route, at); const double under = at < ROUTE_HOWARD ? 4.6 : 0; put(TRACK, f.p.x, f.p.z, under); const V3 w = f.p + f.r * route_southbound(*s.world.route, at); put(TRACK, w.x, w.z, under); }
    for (int i = 0; i < NSKYLINE_MODEL; i++) {
        const SkyModel& md = SKYLINE_MODEL[i]; if (md.kind < MODEL_KIT) continue;
        const char* name = KIT_NAMES[md.kind - MODEL_KIT];
        for (int k = 0; k < SORTS; k++) CHECK(lie[md.building][k] == 0, "%s: a %s in it (%d points)", name, SORT[k], lie[md.building][k]);
        CHECK(in[md.building] == 0, "%s: no building of the scene stands in it (%d)", name, in[md.building]); CHECK(street[md.building] <= 1, "%s: no street runs through it (%d points)", name, street[md.building]); plain++;
    }
    CHECK(plain == NKIT, "every building of the kit is a landmark (%d of %d)", plain, NKIT);
}
// No landmark stands in a train's way: each as it is drawn near, corner by corner, against the room a car takes on every track, our two, the southbound one
// round the Loop and every side track. (Until 0.3.41 only the buildings of the kit were kept clear: the rooms behind St. Joseph's apse stood in the 'L's outer track.)
// What of a triangle lies beside a stretch of track, between two heights over its rails: how near the track's middle it comes (1e9: none of it there)
static double beside(const V3* tri, V3 at, V3 t, double half, double y0, double y1) {
    double q[12][3], w[12][3]; int n = 3; const V3 r = {-t.z, 0, t.x};
    for (int i = 0; i < 3; i++) { const V3 d = tri[i] - at; q[i][0] = d.x * t.x + d.z * t.z; q[i][1] = d.y; q[i][2] = d.x * r.x + d.z * r.z; }
    const double lim[4][3] = {{0, 1, -half}, {0, -1, -half}, {1, 1, y0}, {1, -1, -y1}};      // axis, side, limit: kept where side * value >= limit
    for (int c = 0; c < 4 && n; c++) {
        const int ax = (int)lim[c][0]; const double sg = lim[c][1], L = lim[c][2]; int m = 0;
        for (int i = 0; i < n; i++) {
            const double* a = q[i]; const double* b = q[(i + 1) % n]; const double da = sg * a[ax] - L, db = sg * b[ax] - L;
            if (da >= 0) { for (int k = 0; k < 3; k++) w[m][k] = a[k]; m++; }
            if ((da >= 0) != (db >= 0)) { const double f = da / (da - db); for (int k = 0; k < 3; k++) w[m][k] = a[k] + (b[k] - a[k]) * f; m++; }
        }
        n = m; for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) q[i][k] = w[i][k];
    }
    double lo = 1e9, hi = -1e9; for (int i = 0; i < n; i++) { lo = fmin(lo, q[i][2]); hi = fmax(hi, q[i][2]); }
    return !n ? 1e9 : lo <= 0 && hi >= 0 ? 0 : fmin(fabs(lo), fabs(hi));
}
static void test_clear_of_tracks() {
    const Sim& s = sim_get(); const RouteData& rd = *s.world.route; struct At { V3 p, t; int steel; }; static At* A = nullptr; static int room = 0; int n = 0;
    auto put = [&](V3 p, V3 t, int steel) { if (n == room) { room = room ? room * 2 : 200000; A = (At*)realloc(A, sizeof(At) * (size_t)room); } const double l = sqrt(t.x * t.x + t.z * t.z); if (l > 1e-6) A[n++] = {p, V3{t.x / l, 0, t.z / l}, steel}; };
    for (double at = 0; at < route_length(rd); at += 2) {
        const Frame f = route_frame(rd, at); const int l = at < ROUTE_HOWARD; Frame a; put(f.p, f.t, l); const double w = route_southbound(rd, at); if (w != 0) put(f.p + f.r * w, f.t, l); if (route_alt_frame(rd, at, a)) put(a.p, a.t, l);
    }
    // (a works' own spur may end in it: the last 130 m of a track that ends by itself, joined to no other)
    static bool spur[200000]; static int before[200000]; const int nr = NBRANCH_RAILS; CHECK(nr < 200000, "side-track points: %d", nr);
    for (int i = 0; i < nr; i++) { spur[i] = false; before[i] = -1; } for (int i = 0; i < nr; i++) if (BRANCH_RAILS[i].next >= 0) before[BRANCH_RAILS[i].next] = i;
    for (int i = 0; i < nr; i++) if (before[i] < 0 || BRANCH_RAILS[i].next < 0) {
        const SceneRail& e = BRANCH_RAILS[i]; bool joined = false;
        for (int j = 0; j < nr && !joined; j++) { const double dx = BRANCH_RAILS[j].x - e.x, dz = BRANCH_RAILS[j].z - e.z; joined = j != i && dx > -1.5 && dx < 1.5 && dz > -1.5 && dz < 1.5 && j != e.next && j != before[i]; }
        double run = 0; for (int j = i; !joined && j >= 0 && run < 130;) { spur[j] = true; const int k = before[i] < 0 ? BRANCH_RAILS[j].next : before[j]; if (k >= 0) run += hypot(BRANCH_RAILS[k].x - BRANCH_RAILS[j].x, BRANCH_RAILS[k].z - BRANCH_RAILS[j].z); j = k; }
    }
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& a = BRANCH_RAILS[i]; if (a.next < 0 || (a.kind & 8192) || spur[i]) continue; const SceneRail& b = BRANCH_RAILS[a.next]; const double ya = world_side_rail_height(rd, i), yb = world_side_rail_height(rd, a.next), l = hypot(b.x - a.x, b.z - a.z);
        const int m = l > 2 ? (int)(l / 2) + 1 : 1; for (int k = 0; k < m; k++) { const double f = (double)k / m; put(V3{a.x + (b.x - a.x) * f, ya + (yb - ya) * f, a.z + (b.z - a.z) * f}, V3{b.x - a.x, 0, b.z - a.z}, a.kind & 1); }
    }
    // the train sheds of LaSalle Street and Dearborn Stations, and the shops at Wilson Avenue, Skokie and Harrison Street: the tracks run into them
    const struct { double x, z; } RUN_IN[] = {{3412, 15894}, {3668, 16508}, {1366, 6306}, {-3957, -689}, {-20107, -108508}};
    int in = 0;
    for (int b = 0; b < s.nsky; b++) {
        const Mesh& M = s.skyNear[b]; const int nc = soft_mesh_corners(M.id); const V3 c = s.skyPos[b]; if (!nc) continue; double R = 0; static V3 tri[3];
        for (int i = 0; i < nc; i++) { float p[3]; soft_mesh_corner(M.id, i, p); R = fmax(R, hypot(p[0], p[2])); }
        static int near[20000]; int nn = 0; for (int i = 0; i < n && nn < 20000; i++) if (hypot(A[i].p.x - c.x, A[i].p.z - c.z) < R + 4) near[nn++] = i;
        double least[2] = {1e9, 1e9}; int where[2] = {-1, -1};
        for (int i = 0; i + 2 < nc && nn; i += 3) {
            double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9, y0 = 1e9, y1 = -1e9;
            for (int k = 0; k < 3; k++) { float p[3]; soft_mesh_corner(M.id, i + k, p); tri[k] = c + V3{p[0], p[1], p[2]}; x0 = fmin(x0, tri[k].x); x1 = fmax(x1, tri[k].x); z0 = fmin(z0, tri[k].z); z1 = fmax(z1, tri[k].z); y0 = fmin(y0, tri[k].y); y1 = fmax(y1, tri[k].y); }
            for (int j = 0; j < nn; j++) {
                const At& a = A[near[j]]; if (a.p.x < x0 - 4 || a.p.x > x1 + 4 || a.p.z < z0 - 4 || a.p.z > z1 + 4 || a.p.y + 4.2 < y0 || a.p.y - 1.6 > y1) continue;
                const double d = beside(tri, a.p, a.t, 1.1, 0.4, 4.0), e = a.steel ? beside(tri, a.p, a.t, 1.1, -1.5, 4.0) : 1e9; if (d < least[0]) { least[0] = d; where[0] = near[j]; } if (e < least[1]) { least[1] = e; where[1] = near[j]; }
            }
        }
        if (least[0] < 3 || least[1] < 3) { double q = 0, lat = 0; route_locate(rd, c.x, c.z, q, lat); if (getenv("CLEAR")) printf("  landmark %d at %.2f mi, %.0f m off: its walls %.2f m from a track's middle, %.2f m counting the 'L' structure's depth (%.1f, %.1f)\n", b, q / 1609.344, lat, least[0], least[1], A[where[least[0] < 3 ? 0 : 1]].p.x, A[where[least[0] < 3 ? 0 : 1]].p.z); }
        bool own = false; for (const auto& q : RUN_IN) own = own || hypot(q.x - c.x, q.z - c.z) < 60;
        if (own) continue;
        in += least[0] < 1.7;
        CHECK(least[0] >= 1.7, "landmark %d stands in the way of the trains on a track: %.2f m from its middle", b, least[0]);
    }
    printf("  the landmarks clear of the tracks: %d of %d in the way of a train, by %d places along them\n", in, s.nsky, n);
}
// The free camera flown in from far off (world.h, World::roam): the city beyond the two bends and the ground under it are there before it comes near, and so is the line where it makes for it, though the place on the line that is
// nearest to it lies miles from there. (The owner, 31 December 2026, coming back from Riverview: "the new land/buildings didnt draw until i was over top of it")
static void test_camera_from_afar() {
    if (!far_cells()) return;
    Sim& s = sim_get(); const RouteData& rd = *s.world.route; const double size = TILE_CELLS * rd.gstep, pace = 480;
    static const struct { const char* what; double x0, z0, x1, z1, lineX, lineZ; } FLIGHTS[] = {{"from Riverview to the bends", -1495, 8650, 2130, 12039, 1681, 8865}, {"from Skokie to Evanston", -5900, -900, -900, -3100, -5900, -900}};      // (and where on the line it was left from)
    for (const auto& F : FLIGHTS) {
        const V3 from = {F.x0, 330, F.z0}, way = V3{F.x1, 330, F.z1} - from; const double L = length(way); const V3 u = way * (1 / L);
        double at, lat; route_locate(rd, F.lineX, F.lineZ, at, lat); sim_free_camera(at, 1950, 157, 10 * 3600, 1); CHECK(s.freeCam && s.world.roam, "the free camera is not out");
        int late = 0, looked = 0, held = 0;
        for (double d = 0; d <= L; d += pace / 60) {      // (as fast as it goes, sixty pictures a second)
            s.freeEye = from + u * d; s.freeVel = V3{0, 0, 0}; s.freeFwd = u; s.lookYaw = 0; sim_step(1 / 60.0); const V3 e = s.freeEye;
            for (int i = 0; i < s.world.nfar; i++) {
                const FarCell& C = *far_ref(i).cell; const V3 q = {rd.gx0 + (C.ti + 0.5) * size - e.x, 0, rd.gz0 + (C.tj + 0.5) * size - e.z}; if (length(q) > 2500 || dot(q, u) < 0) continue;
                looked++; late += !(s.world.far[i].loaded || far_bare(C)) || !s.world.tiles[C.tj * s.world.ntx + C.ti].loaded;
            }
        }
        for (int i = 0; i < s.world.nfar; i++) held += s.world.far[i].loaded;
        printf("  the free camera %s: %d of %d tiles within 2.5 km ahead not there in time, %d held at the end\n", F.what, late, looked, held); CHECK(looked > 1000 && late == 0, "%s: %d of %d tiles late", F.what, late, looked);
        sim_free_camera_off();
    }
    sim_configure(0, 3, 1950, 157, 10 * 3600, 1);
}
// A landmark's moving parts (skyline.h): nothing jumps from one tenth of a second to the next, nothing moves out of season or in the night, and none asks for a mesh it has not or for more room than there is.
// And a landmark whose near form begins nearer than the others' (skyline_nearer) has none made for a train on the line, at the highest quality either.
static void test_moving_parts() {
    Sim& s = sim_get(); int movers = 0, steps = 0; double most = 0;
    for (int b = 0; b < s.nsky; b++) {
        const int meshes = skyline_moving(b); if (!meshes) continue;
        movers++; static SkyPart was[SKY_PARTS], now[SKY_PARTS]; const V3 eye = {40, 20, 40}; bool moved = false;
        for (int part = 0; part < 3; part++) {      // the opening, an afternoon, the last half hour before midnight
            const double from = part == 0 ? 8.95 * 3600 : part == 1 ? 14 * 3600 : 23.5 * 3600; int nw = 0;
            for (int k = 0; k < 6000; k++, steps++) {
                const double t = from + k * 0.1; const int n = skyline_moving_at(b, 180, t, eye, now); CHECK(n > 0 && n <= SKY_PARTS, "landmark %d draws %d moving parts", b, n);
                int cn[SKY_MESHES] = {0}, cw[SKY_MESHES] = {0}; for (int i = 0; i < n; i++) if (now[i].mesh >= 0 && now[i].mesh < meshes) cn[now[i].mesh]++; else CHECK(false, "landmark %d asks for mesh %d of %d", b, now[i].mesh, meshes);
                for (int i = 0; i < nw; i++) cw[was[i].mesh]++;
                if (k) for (int i = 0; i < n; i++) {
                    if (now[i].size >= 3 || cn[now[i].mesh] != cw[now[i].mesh]) continue;      // (a canopy is another mesh as it opens; and what has just come into being has no place before)
                    double best = 1e9; for (int j = 0; j < nw; j++) if (was[j].mesh == now[i].mesh) best = m_min(best, length(was[j].o - now[i].o));
                    most = m_max(most, best); moved = moved || best > 0.05; CHECK(best < 0.8, "a moving part of landmark %d jumps %.2f m in a tenth of a second at %.1f s", b, best, t);
                }
                for (int i = 0; i < n; i++) was[i] = now[i]; nw = n;
            }
        }
        CHECK(moved, "nothing of landmark %d moves in the afternoon", b);
        const int REST[2][2] = {{20, 13}, {180, 4}};      // January at one o'clock; June at four in the morning
        for (int q = 0; q < 2; q++) {
            const double t = REST[q][1] * 3600.0; const int n = skyline_moving_at(b, REST[q][0], t, eye, was), m = skyline_moving_at(b, REST[q][0], t + 37.3, eye, now); CHECK(n == m, "landmark %d changes at rest", b);
            for (int i = 0; i < n && i < m; i++) CHECK(length(was[i].o - now[i].o) < 1e-6, "a part of landmark %d moves on day %d at %d o'clock", b, REST[q][0], REST[q][1]);
        }
    }
    sim_configure(0, 3, 1950, 157, 10 * 3600, 1); int nearer = 0; const double AT[3] = {14000, 17450, 18300};
    for (int q = 0; q < 3; q++) { s.train.s = AT[q]; for (int k = 0; k < 3; k++) sim_frame(0.03, 320, 180); for (int b = 0; b < s.nsky; b++) if (skyline_nearer(b) > 0) { nearer++; CHECK(!s.skyHave[b] && s.skyFar[b].nOpaque > 0, "landmark %d has its near form made for a train at %.0f m", b, AT[q]); } }
    CHECK(movers && nearer, "no landmark moves, or none has a near form of its own distance"); printf("  moving parts: %d landmarks, %d steps, at most %.2f m in a tenth of a second\n", movers, steps, most);
}
// The Electroliner's two handles pulled about in the cab's picture (sim_press, sim_drag, sim_release)
static void test_handles_in_hand() {
    Sim& s = sim_get(); sim_configure(0, 3, 1950, 157, 10 * 3600, 1); s.camera = CAM_CAB; sim_look(0, -0.45); sim_advanced(false); sim_frame(0.03, 640, 360);
    double x, y; CHECK(!sim_handle_at(5, 0, x, y), "handles in the hand: nothing to hold without the advanced controls\n"); int seen = 0; for (int j = 0; j < 360; j += 4) for (int i = 0; i < 640; i += 4) if (sim_over(i, j, 3) >= 5) seen++; CHECK(seen == 0, "handles in the hand: nothing under the pointer without the advanced controls\n");      // (nothing to take hold of but with the advanced controls)
    sim_advanced(true); sim_frame(0.03, 640, 360);
    const int most = control_spec(s.ctl.kind).handle; CHECK(s.ctl.kind == CTL_ELECTROLINER && most == 18, "handles in the hand: the Electroliner\n");
    // the controller's arm: every place of its travel comes under the pointer in turn, up and back
    CHECK(sim_handle_at(5, 0, x, y), "handles in the hand: the arm in the picture\n"); CHECK(sim_over(x, y, 0) == 5, "handles in the hand: the arm under the pointer\n"); CHECK(sim_press(x, y, 0) == 5, "handles in the hand: taken hold of\n"); CHECK(sim_press(x, y, 0) == 0, "handles in the hand: held already\n");
    int last = 0; bool even = true;
    for (int i = 0; i <= 90; i++) { double ax, ay; CHECK(sim_handle_at(5, i / 90.0, ax, ay), "handles in the hand: a place of its travel in the picture\n"); sim_drag(5, ax, ay); even = even && s.ctl.handle >= last && s.ctl.handle <= last + 1 && m_abs(s.ctl.handle - i / 5.0) <= 0.61; last = s.ctl.handle; }
    CHECK(even && s.ctl.handle == most, "handles in the hand: every point in turn\n");
    sim_drag(5, -4000, y); CHECK(s.ctl.handle == most, "handles in the hand: past the last place\n"); sim_drag(5, 4000, y); CHECK(s.ctl.handle == 0, "handles in the hand: past off\n");      // (past either end it stands at that end)
    // thrown round at a stand the line breaker opens; back at off it is closed again
    double ex, ey; sim_handle_at(5, 1, ex, ey); sim_drag(5, ex, ey); CHECK(s.ctl.handle == most, "handles in the hand: thrown round\n"); for (int i = 0; i < 20; i++) sim_frame(1.0 / 30, 640, 360);
    CHECK(s.ctl.tripped && s.ctl.point == 0 && s.ctl.handle == most, "handles in the hand: the breaker opens\n");
    sim_drag(5, x, y); for (int i = 0; i < 3; i++) sim_frame(1.0 / 30, 640, 360); CHECK(!s.ctl.tripped && s.ctl.handle == 0, "handles in the hand: back at off the breaker closes\n");
    // a point at a time it does not
    sim_handle_at(5, 1.0 / most, ex, ey); sim_drag(5, ex, ey); for (int i = 0; i < 20; i++) sim_frame(1.0 / 30, 640, 360); CHECK(!s.ctl.tripped && s.ctl.point == 1, "handles in the hand: one point holds\n");
    sim_drag(5, x, y); sim_release(5); sim_drag(5, ex, ey); CHECK(s.ctl.handle == 0, "handles in the hand: let go it stays\n");      // (let go, it stays)
    // the brake valve's handle, by its arm: stepless, from release to emergency; both handles in two hands
    double bx, by; CHECK(sim_handle_at(6, control_valve_share(s.ctl), bx, by), "handles in the hand: the valve handle in the picture\n"); CHECK(sim_press(bx, by, 0) == 6, "handles in the hand: the valve handle taken hold of\n");
    double was = HSC_RELEASE - 1; even = true;
    for (int i = 0; i <= 110; i++) { double ax, ay; sim_handle_at(6, i / 120.0, ax, ay); sim_drag(6, ax, ay); even = even && s.ctl.place > was && m_abs(s.ctl.place - (HSC_RELEASE + i / 10.0)) < 0.05; was = s.ctl.place; }
    CHECK(even && !s.train.emergency, "handles in the hand: the valve handle stepless, no emergency short of its end\n");
    sim_handle_at(6, 0.1, ex, ey); sim_drag(6, ex, ey); sim_handle_at(5, 0, x, y); CHECK(sim_press(x, y, 0) == 5, "handles in the hand: the other hand on the arm\n"); sim_handle_at(5, 1.0 / most, ex, ey); sim_drag(5, ex, ey); CHECK(s.ctl.handle == 1, "handles in the hand: the arm by itself\n"); sim_handle_at(6, 0, ex, ey); sim_drag(6, ex, ey); CHECK(s.ctl.place == HSC_RELEASE && s.ctl.handle == 1, "handles in the hand: the valve by itself\n"); sim_drag(5, x, y); sim_release(5);
    sim_handle_at(6, 1, ex, ey); sim_drag(6, ex, ey); sim_frame(1.0 / 30, 640, 360); CHECK(s.ctl.place == HSC_EMERGENCY && s.ctl.step == HSC_EMERGENCY && s.ctl.pipe < 1, "handles in the hand: emergency at the end\n");
    // a key takes it out of the hand
    sim_handle_at(6, 0.5, ex, ey); sim_drag(6, ex, ey); sim_key(KEY_BRAKE_RELEASE, 1); sim_frame(0.1, 640, 360); sim_frame(0.1, 640, 360); sim_key(KEY_BRAKE_RELEASE, 0); was = s.ctl.place; sim_handle_at(6, 1, ex, ey); sim_drag(6, ex, ey); CHECK(s.ctl.place == was, "handles in the hand: the key has it\n");
    // from outside there is nothing to hold
    s.camera = CAM_CHASE; sim_frame(0.03, 640, 360); CHECK(!sim_handle_at(6, 0.5, ex, ey) && sim_press(bx, by, 20) == 0, "handles in the hand: nothing to hold from outside\n");
    s.camera = CAM_CAB; sim_advanced(false); sim_look(0, 0);
}
static void test_last_signal() {
    sim_init(); Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(3, 0, 1950, 157, 9 * 3600, 1);
    const SceneData& sc = *s.world.scene; int last = -1;
    for (int i = 0; i < sc.nsignals; i++) if (sc.signals[i].dir < 0 && sc.signals[i].s > ROUTE_HOWARD && (last < 0 || sc.signals[i].s < sc.signals[last].s)) last = i;
    CHECK(last >= 0, "there is a southbound signal north of Howard Street");
    if (last < 0) return;
    const double at = sc.signals[last].s;
    s.train.s = at + 600; s.train.dir = -1; s.train.v = 0; world_update(s.world, s.train.s, 0); sim_step(0.05);
    for (NslTrain& o : s.nsl.trains) o.live = false;
    CHECK(sim_block_aspect(last) == 0, "the last southbound signal (%.2f mi) is green with the line clear (%d)", at / 1609.344, sim_block_aspect(last));
    const bool was = s.nsl.on; s.nsl.on = true;
    NslTrain& o = s.nsl.trains[0]; o = NslTrain{}; o.live = true; o.dir = -1; o.s = ROUTE_HOWARD - 9000; o.v = 0; o.cars = 4;
    CHECK(sim_block_aspect(last) == 0, "a North Shore train nine kilometres down the 'L' does not hold it at red (%d)", sim_block_aspect(last));
    o.s = (at + ROUTE_HOWARD) / 2;
    CHECK(sim_block_aspect(last) == 2, "one between it and Howard Street does (%d)", sim_block_aspect(last));
    o.live = false; s.nsl.on = was;
}
// The Electroliner's field shunts (the owner, 30 December 2026: "the shunt isn't in unless the user has selected it from the
// existing start menu selector"): they are no point of the controller; connected, they come in by themselves on the last
// notch at speed; and they are connected only by sim_field_shunts, the start menu's box.
static void test_field_shunts() {
    double pull[2][2];      // [shunts connected][on the last notch]: the pull at 80 mph
    for (int sh = 0; sh < 2; sh++) for (int top = 0; top < 2; top++) {
        train_use(TRAIN_ELECTROLINER, 0, sh != 0); Control c; control_use(c, CTL_ELECTROLINER); c.advanced = true; bool em = false;
        for (int i = 0; i < 12; i++) { control_valve(c, -1, em); control_valve_let_go(c); }
        for (int i = 0; i < (top ? 18 : 17); i++) { control_notch(c, 1); control_notch_let_go(c); control_step(c, 80 * 0.44704, 0, em, 0.5); }
        for (int i = 0; i < 20; i++) control_step(c, 80 * 0.44704, 0, em, 0.1);
        CHECK(c.point == (top ? 18 : 17) && !c.tripped && control_points(CTL_ELECTROLINER) == 18 && control_circuit(CTL_ELECTROLINER, 18) == CTL_PARALLEL, "the Electroliner's controller has 18 points with or without the shunts, the last full parallel (on %d)", c.point);
        pull[sh][top] = c.effort;
    }
    CHECK(pull[0][1] > 0 && pull[1][1] > 1.2 * pull[0][1], "with the shunts connected the last notch pulls more at 80 mph (%.0f N against %.0f)", pull[1][1], pull[0][1]);
    CHECK(pull[1][0] == pull[0][0] && pull[0][0] > 0, "and no other notch is changed (%.0f N against %.0f on the seventeenth)", pull[1][0], pull[0][0]);
    sim_init(); Sim& s = sim_get(); sim_other_trains(false); sim_consist(0); sim_configure(3, 0, 1950, 157, 9 * 3600, 1);
    s.train.s = 60000; s.train.dir = 1; s.train.v = 0; world_update(s.world, s.train.s, 0); sim_step(0.05);
    CHECK(!s.fieldShunts && train_spec().shunted == 0 && m_abs(train_spec().balance - BALANCE_SPEED) < 1e-9, "a run begins without the field shunts (balancing speed %.0f mph)", train_spec().balance / 0.44704);
    sim_field_shunts(true); sim_step(0.05);
    CHECK(train_spec().shunted == SHUNT_BALANCE, "the start menu's box connects them (%.0f mph)", train_spec().shunted / 0.44704);
    sim_field_shunts(false); sim_step(0.05);
    CHECK(train_spec().shunted == 0, "and takes them out again");
    train_use(TRAIN_ELECTROLINER, 0);
}
static void test_controls() {
    const char* names[CTL_KINDS] = {"the Electroliner", "four steel coaches", "six 4000-series cars", "459", "458", "455", "453"};
    for (int k = 0; k < CTL_KINDS; k++) {
        if (k == CTL_ELECTROLINER) train_use(TRAIN_ELECTROLINER, 0); else if (k == CTL_COACH) train_use(TRAIN_COACHES, 4); else if (k == CTL_CTA) train_use(TRAIN_CTA, 6);
        else { const double locos = k == CTL_453 ? 45000 : k == CTL_455 ? 59000 : 91000; train_use_freight(locos, locos + (k == CTL_458 ? 1500000 : 400000), 20); }
        const double vb = train_base_speed(), m = train_inertia_mass(), goal = 0.9 * train_spec().balance; const int P = control_points(k);
        double told = 0, tnew = 0, most = 0, load = 0; bool em = false;
        { double v = 0; for (; v < goal && told < 3000; told += 1.0 / 120) v += (train_tractive(v, 1) - train_resistance(v)) / m / 120; }
        { Control c; control_use(c, k); double v = 0; for (; v < goal && tnew < 3000; tnew += 1.0 / 120) { control_step(c, v, 1, em, 1.0 / 120); most = m_max(most, c.amps); load = m_max(load, control_load(c)); v = m_max(0.0, v + (c.effort - train_resistance(v)) / m / 120); }
          CHECK(c.point == P && control_running(k, P), "%s: the lever at full brings the controller to its last point (%d of %d)", names[k], c.point, P); }
        CHECK(m_abs(tnew - told) < 0.02 * told + 0.5, "%s: with the lever on the controller it reaches nine tenths of its balancing speed in %.1f s (as it always did: %.1f)", names[k], tnew, told);
        CHECK(most < 1.75, "%s: the lever never takes a point at more than the breaker bears (%.2f of the notching current)", names[k], most);
        CHECK(load < 0.1, "%s: points taken as the current allows leave the readout's figure white (%.2f of the way from the usual to what opens the breaker; yellow is from 0.1)", names[k], load);
        // by hand, at a stand
        Control c; control_use(c, k); c.advanced = true; em = false;
        const CtlSpec& cs = control_spec(k);
        control_step(c, 0, 0, em, 0.1);
        CHECK(c.cyl > 0.99 && c.decel > 0.99 * train_spec().brake && c.effort == 0, "%s: a run begins with the brake on and the controller off", names[k]);
        if (cs.brake == BRAKE_LAP) {
            control_valve(c, -1, em); CHECK(c.valve == BV_LAP, "%s: the valve goes from service to lap", names[k]);
            const double held = c.cyl; for (int i = 0; i < 600; i++) control_step(c, 0, 0, em, 1.0 / 60); CHECK(c.cyl == held, "%s: lap holds the brake as it is", names[k]);
            control_valve(c, -1, em); for (int i = 0; i < 1200; i++) control_step(c, 0, 0, em, 1.0 / 60); CHECK(c.valve == BV_RELEASE && c.cyl == 0, "%s: release lets the brake off (%.2f)", names[k], c.cyl);
            control_valve(c, 1, em); control_valve(c, 1, em); for (int i = 0; i < 30; i++) control_step(c, 0, 0, em, 1.0 / 60); CHECK(c.valve == BV_SERVICE && c.cyl > 0.05 && c.cyl < 0.9, "%s: service fills the cylinder by degrees (%.2f after half a second)", names[k], c.cyl);
            control_valve(c, 1, em); CHECK(c.valve == BV_EMERGENCY && em, "%s: the valve's last position is the emergency brake", names[k]);
            em = false; control_valve(c, -1, em); control_valve(c, -1, em); control_valve(c, -1, em); for (int i = 0; i < 1200; i++) control_step(c, 0, 0, em, 1.0 / 60);
        } else {
            // The valve's five positions (CERA Bulletin 107): release and running, self-lapping service, automatic lap, automatic
            // service, emergency. The handle's travel is one line: it moves while the key is held, and a touch is a whole place.
            auto touch = [&](int d) { control_valve(c, d, em); control_valve_let_go(c); };      // (a touch of the key)
            auto run = [&](double sec) { for (int i = 0, n = (int)(sec * 60 + 0.5); i < n; i++) control_step(c, 0, 0, em, 1.0 / 60); };
            for (int i = 0; i < 4; i++) touch(-1); run(10);
            CHECK(c.step == BRAKE_STEPS - 4 && m_abs(c.cyl - 0.5) < 1e-6, "%s: the handle half back is half the brake (%.2f)", names[k], c.cyl);
            CHECK(c.pipe == 1, "%s: the straight air brakes and the brake pipe stays charged (%.3f)", names[k], c.pipe);
            for (int i = 0; i < 4; i++) touch(-1); run(10);
            CHECK(c.place == 0 && c.cyl == 0, "%s: four touches more and the handle is at the beginning of the zone, the brake off (%.2f)", names[k], c.place);
            touch(-1); CHECK(c.place == HSC_RELEASE, "%s: one more and it is at release and running (%.2f)", names[k], c.place);
            touch(-1); CHECK(c.place == HSC_RELEASE, "%s: where it stops (%.2f)", names[k], c.place);
            touch(1); run(10);
            CHECK(c.place == 0 && c.cyl == 0, "%s: a touch from release and running brings it to the beginning of the zone: no brake yet (place %.2f, cylinder %.2f)", names[k], c.place, c.cyl);
            touch(-1); control_valve(c, 1, em); run(0.25);
            CHECK(m_abs(c.place) < 1e-6 && c.cyl < 1e-6, "%s: held from release and running, the first of its travel gives no brake (place %.3f, cylinder %.3f)", names[k], c.place, c.cyl);
            run(0.5);
            CHECK(m_abs(c.place - 2) < 1e-6 && c.cyl > 0.05, "%s: then it moves gradually through the zone and the brake comes on (%.3f of eight after half a second more, cylinder %.2f)", names[k], c.place, c.cyl);
            run(10);
            CHECK(c.place == HSC_EMERGENCY && c.step == HSC_EMERGENCY && em && c.pipe == 0 && c.cyl > 0.999, "%s: held on, it goes through full service, automatic lap and automatic service to emergency, the end of its travel (place %.2f, pipe %.3f)", names[k], c.place, c.pipe);
            control_valve_let_go(c); em = false; for (int i = 0; i < 3; i++) touch(-1);
            CHECK(c.place == BRAKE_STEPS, "%s: three touches back from emergency is full service (%.2f)", names[k], c.place);
            run(10);
            CHECK(c.place == BRAKE_STEPS && c.pipe == 1 && c.cyl > 0.999, "%s: back at full service the pipe is charged again and the straight air holds the brake (pipe %.3f, cylinder %.2f)", names[k], c.pipe, c.cyl);
            control_valve(c, -1, em); run(0.5); control_valve_let_go(c);
            CHECK(m_abs(c.place - 6) < 1e-6, "%s: held back half a second it comes a quarter of the zone back and stays there (%.3f)", names[k], c.place);
            run(10);
            CHECK(m_abs(c.cyl - 0.75) < 1e-6, "%s: and the brake is what the handle's place makes it (%.3f)", names[k], c.cyl);
            control_valve(c, -1, em); run(0.3); control_valve_let_go(c); run(10);
            CHECK(m_abs(c.place - 4.8) < 1e-6 && m_abs(c.cyl - 0.6) < 1e-6, "%s: any place between, not only the eighths (place %.3f, cylinder %.3f)", names[k], c.place, c.cyl);
            touch(1); CHECK(c.place == 5, "%s: a touch from between two places goes to the next whole one (%.3f)", names[k], c.place);
            for (int i = 0; i < 3; i++) touch(1);
            CHECK(c.step == BRAKE_STEPS && c.place == BRAKE_STEPS && !em, "%s: touches bring it to full service (%.2f)", names[k], c.place);
            run(10); touch(1); run(10);
            CHECK(c.step == HSC_LAP && !em && c.cyl > 0.999 && c.pipe == 1, "%s: one touch past full service is automatic lap: the straight air stays on, the brake pipe is not touched (place %.2f, cylinder %.2f, pipe %.3f)", names[k], c.place, c.cyl, c.pipe);
            touch(1); run(1);
            CHECK(c.step == HSC_SERVICE && !em && c.pipe < 0.95 && c.pipe > PIPE_SERVICE && c.cyl > 0.999, "%s: automatic service draws the brake pipe down by degrees (pipe %.3f after a second)", names[k], c.pipe);
            touch(-1); const double lapped = c.pipe; run(5);
            CHECK(c.step == HSC_LAP && c.pipe == lapped, "%s: back in automatic lap the pipe holds where it is (%.3f)", names[k], c.pipe);
            touch(1); run(5);
            CHECK(m_abs(c.pipe - PIPE_SERVICE) < 1e-9 && c.cyl > 0.999, "%s: automatic service again, to a full service reduction (pipe %.3f)", names[k], c.pipe);
            touch(1); run(0.1); CHECK(c.step == HSC_EMERGENCY && em, "%s: a touch on from automatic service is the emergency brake", names[k]);
            touch(1); run(2);
            CHECK(c.step == HSC_EMERGENCY && c.pipe == 0 && c.cyl > 0.999, "%s: which empties the brake pipe (pipe %.3f)", names[k], c.pipe);
            em = false; for (int i = 0; i < 14; i++) touch(-1);
            run(3);
            CHECK(c.place == HSC_RELEASE && c.cyl > 0.999 && c.pipe > 0.3 && c.pipe < 0.6, "%s: in release and running the brake stays on while the empty pipe is charged again (cylinder %.2f, pipe %.3f after three seconds)", names[k], c.cyl, c.pipe);
            run(20);
            CHECK(c.pipe == 1, "%s: and lets off as it fills (pipe %.3f)", names[k], c.pipe);
        }
        CHECK(c.cyl == 0 && !em, "%s: the brake is off again (%.2f)", names[k], c.cyl);
        control_notch(c, 1); control_notch_let_go(c); for (int i = 0; i < 60; i++) control_step(c, 0, 0, em, 1.0 / 60);
        CHECK(c.handle == 1 && c.point == 1 && c.effort > 0.2 * train_start_effort() && c.effort < 0.8 * train_start_effort() && !c.tripped, "%s: the first point is a gentle pull (%.2f of the full starting pull)", names[k], c.effort / train_start_effort());
        for (int i = 0; i < cs.handle; i++) control_notch(c, 1); control_notch_let_go(c);
        CHECK(c.handle == cs.handle, "%s: the handle stops at its last place (%d of %d)", names[k], c.handle, cs.handle);
        for (int i = 0; i < 600; i++) control_step(c, 0, 0, em, 1.0 / 60);
        if (cs.handle >= P) CHECK(c.tripped && c.effort == 0 && c.point == 0, "%s: thrown to the last point at a stand, the breaker opens (point %d, current %.2f)", names[k], c.point, c.amps);
        else CHECK(!c.tripped && c.point > 1 && c.point < P && c.amps < 1.75, "%s: its equipment takes the points itself, by the current, and waits at a stand (point %d of %d, current %.2f)", names[k], c.point, P, c.amps);
        for (int i = 0; i < cs.handle; i++) control_notch(c, -1); control_notch_let_go(c); control_step(c, 0, 0, em, 1.0 / 60);
        CHECK(c.handle == 0 && !c.tripped && c.point == 0, "%s: the controller at off closes the breaker", names[k]);
        // (the key held: a place at once, then a place every quarter of a second; let go, the handle stays)
        control_notch(c, 1); for (int i = 0; i < 6; i++) control_step(c, 30, 0, em, 0.05); const int touched = c.handle;
        for (int i = 0; i < 8; i++) control_step(c, 30, 0, em, 0.05);
        const int held = c.handle; control_notch_let_go(c); for (int i = 0; i < 40; i++) control_step(c, 30, 0, em, 0.05);
        CHECK(touched == (cs.handle > 1 ? 2 : 1) && held == (cs.handle < 3 ? cs.handle : 3) && c.handle == held, "%s: the controller's key held, the handle goes on a place every quarter of a second and stays where it is let go (%d, then %d, then %d of %d)", names[k], touched, held, c.handle, cs.handle);
        for (int i = 0; i < cs.handle; i++) { control_notch(c, -1); control_notch_let_go(c); } control_step(c, 0, 0, em, 1.0 / 60);
        CHECK(control_circuit(k, 1) == CTL_SERIES && control_circuit(k, P) == (cs.tap ? CTL_FIELD_TAP : CTL_PARALLEL) && !control_running(k, 1), "%s: the first point is in series with resistance, the last %s", names[k], cs.tap ? "the field tap" : "full parallel");
    }
    CHECK(control_running_places(CTL_ELECTROLINER) == (1 << 10 | 1 << 18) && control_running_places(CTL_COACH) == (1 << 5 | 1 << 10 | 1 << 11) && control_running_places(CTL_CTA) == (1 << 2 | 1 << 3),
          "the places that may be run on: the Electroliner's 10th and 18th, the coaches' 5th, 10th and 11th, the 4000s' series and parallel");
    CHECK(control_points(CTL_ELECTROLINER) == 18 && control_points(CTL_COACH) == 11 && control_points(CTL_CTA) == 12, "the Electroliner's controller has 18 points, the coaches' 11, the 4000s' group 12 steps (%d, %d, %d)", control_points(CTL_ELECTROLINER), control_points(CTL_COACH), control_points(CTL_CTA));
    // in the simulator: the keys, the display's figures, and the lever as it was when the switch is off
    sim_init(); Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(3, 0, 1950, 157, 9 * 3600, 1);
    s.train.s = 60000; s.train.dir = 1; s.train.v = 0; world_update(s.world, s.train.s, 0); sim_step(0.05);
    sim_advanced(true); sim_step(0.05);
    CHECK(s.hud[HUD_CTL_ADVANCED] == 1 && s.hud[HUD_CTL_POINTS] == 18 && s.hud[HUD_CTL_POINT] == 0 && s.hud[HUD_BRAKE_KIND] == BRAKE_SELF && s.hud[HUD_BRAKE_POS] == BRAKE_STEPS && s.hud[HUD_BRAKE_CYL] > 0.99, "advanced controls on at a stand: controller off, brake on (point %g of %g, valve %g, cylinder %.2f)", s.hud[HUD_CTL_POINT], s.hud[HUD_CTL_POINTS], s.hud[HUD_BRAKE_POS], s.hud[HUD_BRAKE_CYL]);
    sim_key(KEY_POWER, 1); sim_key(KEY_POWER, 0); for (int i = 0; i < 40; i++) sim_step(0.05);
    CHECK(s.hud[HUD_CTL_POINT] == 1 && s.train.v == 0, "a point taken against the brake: the train stands (point %g, %.2f m/s)", s.hud[HUD_CTL_POINT], s.train.v);
    for (int i = 0; i < BRAKE_STEPS; i++) { sim_key(KEY_BRAKE_RELEASE, 1); sim_key(KEY_BRAKE_RELEASE, 0); }
    for (int i = 0; i < 200; i++) { if (i % 40 == 10 && s.hud[HUD_CTL_POINT] < 5) { sim_key(KEY_POWER, 1); sim_key(KEY_POWER, 0); } sim_step(0.05); }
    CHECK(s.train.v > 1 && s.hud[HUD_CTL_POINT] >= 4 && s.hud[HUD_CTL_CIRCUIT] == CTL_SERIES && s.hud[HUD_BRAKE_CYL] == 0 && s.hud[HUD_CTL_TRIPPED] == 0 && s.train.lever > 0, "brake off and four points taken: it moves (%.1f m/s on point %g)", s.train.v, s.hud[HUD_CTL_POINT]);
    CHECK(s.hud[HUD_CTL_AMPS] > 100 && s.hud[HUD_CTL_AMPS] < 500 && s.hud[HUD_CTL_LOAD] < 0.95, "the readout has the ammeter's figure and how near it is to the breaker's point (%.0f A, %.2f)", s.hud[HUD_CTL_AMPS], s.hud[HUD_CTL_LOAD]);
    {   // points taken far too fast: the figure climbs through yellow and orange-red until the breaker opens, and is nothing then
        double top = 0, amps = 0; bool open = false, yellow = false;
        for (int i = 0; i < 60 && !open; i++) { sim_key(KEY_POWER, 1); sim_key(KEY_POWER, 0); for (int q = 0; q < 6 && !open; q++) { sim_step(0.05); open = s.hud[HUD_CTL_TRIPPED] > 0; if (!open) { yellow = yellow || (s.hud[HUD_CTL_LOAD] >= 0.1 && s.hud[HUD_CTL_LOAD] < 0.55); top = m_max(top, s.hud[HUD_CTL_LOAD]); amps = m_max(amps, s.hud[HUD_CTL_AMPS]); } } }
        CHECK(open && yellow && top > 0.55 && top <= 1 && amps > 420 && s.hud[HUD_CTL_AMPS] == 0 && s.hud[HUD_CTL_LOAD] == 0, "the points run up: through yellow (%d) and orange-red (%.2f, %.0f A), then the breaker opens and the ammeter falls to %.0f", yellow, top, amps, s.hud[HUD_CTL_AMPS]);
    }
    for (int i = 0; i < 18; i++) { sim_key(KEY_BRAKE, 1); sim_key(KEY_BRAKE, 0); }
    for (int i = 0; i < BRAKE_STEPS; i++) { sim_key(KEY_BRAKE_APPLY, 1); sim_key(KEY_BRAKE_APPLY, 0); }
    for (int i = 0; i < 600 && s.train.v > 0; i++) sim_step(0.05);
    CHECK(s.train.v == 0 && s.hud[HUD_CTL_POINT] == 0 && s.hud[HUD_BRAKE_CYL] > 0.99 && s.train.lever < -0.99, "controller off and full service: it stops (%.1f m/s, cylinder %.2f)", s.train.v, s.hud[HUD_BRAKE_CYL]);
    sim_advanced(false); sim_step(0.05);
    sim_key(KEY_POWER, 1); for (int i = 0; i < 400; i++) sim_step(0.05); sim_key(KEY_POWER, 0);
    CHECK(s.hud[HUD_CTL_ADVANCED] == 0 && s.train.v > 5 && s.train.lever > 0.99 && s.hud[HUD_CTL_POINT] >= 8, "switched off, the lever works the controller as before (%.1f m/s, lever %.2f, point %g)", s.train.v, s.train.lever, s.hud[HUD_CTL_POINT]);
    sim_key(KEY_BRAKE, 1); for (int i = 0; i < 1200 && s.train.v > 0; i++) sim_step(0.05); sim_key(KEY_BRAKE, 0);
    CHECK(s.train.v == 0 && s.train.lever < -0.99, "and the lever's brake stops it (%.1f m/s)", s.train.v);
}
static void test_change_ends() {
    sim_init();
    Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(3, 0, 1950, 157, 9 * 3600, 1);
    const RouteData& rd = *s.world.route;
    s.train.s = 60000; s.train.dir = -1; s.train.v = 0; s.train.lever = 0; world_update(s.world, s.train.s, 0); sim_step(0.05); s.train.v = 0;
    const double front = s.train.s, len = TRAIN_LENGTH;
    const V3 pa = train_frame(s.train, rd, 0).p, pb = train_frame(s.train, rd, len).p;
    sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0);
    CHECK(s.train.dir < 0 && !s.turn && !route_wrong, "with the brake off the ends are not changed (dir %d, stage %d)", s.train.dir, s.turn);
    s.train.lever = -1; s.train.v = 3; sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0);
    CHECK(s.train.dir < 0 && !s.turn && !route_wrong, "nor while the train moves (dir %d, stage %d)", s.train.dir, s.turn);
    s.train.v = 0; sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0);
    V3 a = train_frame(s.train, rd, 0).p, b = train_frame(s.train, rd, len).p;
    CHECK(s.train.dir > 0 && !s.turn && m_abs(s.train.s - (front + len)) < 0.01, "at a stand with the brake on the other cab is the front at once: dir %d, stage %d, front at %.1f (the rear was at %.1f)", s.train.dir, s.turn, s.train.s, front + len);
    CHECK(route_wrong && length(a - pb) < 0.05 && length(b - pa) < 0.05, "and the train stands where it stood, on the same track (its ends %.2f and %.2f m from where they were; the other track is %.1f m off)", length(a - pb), length(b - pa), m_abs(route_southbound(rd, front)));
    CHECK(s.train.lever == -1 && sim_cab_state() == 2, "in the other cab the brake is on, the gauges lit and the cab light out (lever %.1f, state %d)", s.train.lever, sim_cab_state());
    sim_step(0.05); s.train.v = 0;
    CHECK(sim_hud()[HUD_WRONG] == 1, "the page is told the train faces against its track");
    // it runs that track: after a hundred metres still on the line of the track it stood on
    s.train.s += 100; const V3 on = train_frame(s.train, rd, 0).p; Frame fr = route_frame(rd, s.train.s);
    const double lat = dot(on - fr.p, fr.r);
    CHECK(m_abs(lat - route_southbound(rd, s.train.s)) < 0.05, "a hundred metres on it is on the southbound track still (%.2f m from our track, that track %.2f)", lat, route_southbound(rd, s.train.s));
    s.train.s -= 100;
    s.train.lever = -1; s.train.v = 0; sim_key(KEY_ENDS, 1); sim_key(KEY_ENDS, 0);
    a = train_frame(s.train, rd, 0).p; b = train_frame(s.train, rd, len).p;
    CHECK(!route_wrong && s.train.dir < 0 && length(a - pa) < 0.05 && length(b - pb) < 0.05, "changed again, it is as it was (dir %d, ends %.2f and %.2f m off)", s.train.dir, length(a - pa), length(b - pb));
    // toward the Loop on the other direction's track: held 80 m short of where the two ways part
    if (rd.nalt >= 4) {
        s.train.s = rd.altS1 + 400; s.train.dir = -1; s.train.v = 0; s.train.lever = -1; world_update(s.world, s.train.s, 0); route_wrong = true;
        for (int i = 0; i < 2400 && !(s.train.v == 0 && i > 200); i++) { s.train.lever = 0.6; sim_step(0.05); }
        CHECK(m_abs(s.train.s - (rd.altS1 + 80)) < 1.0 && s.train.v == 0, "on the other track southward it is held short of the Loop: at %.1f, the two lines part at %.1f", s.train.s, rd.altS1);
        route_wrong = false;
    }
}
static void test_roosevelt_turn() {
    sim_init();
    Sim& s = sim_get();
    sim_other_trains(false); sim_consist(0); sim_configure(1, 0, 1950, 157, 9 * 3600, 1);
    const RouteData& rd = *s.world.route;
    CHECK(ROOSEVELT_POCKET[1] > ROOSEVELT_POCKET[0] + 30 && s.southEnd > ROOSEVELT_POCKET[1], "the centre track's switches lie south of where the train stands: %.0f to %.0f, train at %.0f", ROOSEVELT_POCKET[0], ROOSEVELT_POCKET[1], s.southEnd);
    s.train.s = s.southEnd; s.train.dir = -1; s.train.v = 0; s.train.lever = -1; sim_step(0.05);
    sim_key(KEY_ENDS, 1);
    CHECK(s.turn == 1 && s.train.dir < 0, "changing ends at Roosevelt Road starts the turn: stage %d", s.turn);
    double jump = 0, far = 1e9, time = 0, vmax = 0; int flips = 0, dir = s.train.dir;
    V3 pa = train_frame(s.train, rd, 0).p, pb = train_frame(s.train, rd, TRAIN_LENGTH).p;
    while (s.turn && time < 600) {
        sim_key(KEY_POWER, 1);                       // (the player's keys do nothing while the computer has the train)
        sim_step(0.05); time += 0.05;
        V3 a = train_frame(s.train, rd, 0).p, b = train_frame(s.train, rd, TRAIN_LENGTH).p;
        if (s.train.dir != dir) { dir = s.train.dir; flips++; }
        // the two ends of the train, whichever is called the front: neither moves further than the train ran
        double same = m_max(length(a - pa), length(b - pb)), swapped = m_max(length(a - pb), length(b - pa));
        jump = m_max(jump, m_min(same, swapped) - s.train.v * 0.05);
        pa = a; pb = b; far = m_min(far, s.train.s); vmax = m_max(vmax, s.train.v);
    }
    sim_key(KEY_POWER, 0);
    double sc, lat; V3 f = train_frame(s.train, rd, 0).p; route_locate(rd, f.x, f.z, sc, lat);
    CHECK(!s.turn && flips == 1 && s.train.dir > 0 && s.train.v == 0, "turned and at a stand: stage %d, %d changes of end, dir %d, %.2f m/s", s.turn, flips, s.train.dir, s.train.v);
    CHECK(time < 300, "the turn takes %.0f s", time);
    CHECK(m_abs(lat) < 0.05 && sc > s.southEnd + 40 && sc < s.southEnd + 110, "it ends at the northbound platform on our track: s %.0f, %.2f m off", sc, lat);
    CHECK(far < ROOSEVELT_POCKET[0] - TRAIN_LENGTH && far > ROOSEVELT_POCKET[3], "it ran clear of the switch into the centre track: to %.0f", far);
    CHECK(jump < 0.08, "no car steps sideways: %.3f m", jump);
    CHECK(vmax < 8 && vmax > 3, "at yard speed: %.1f m/s", vmax);
    sim_other_trains(true);
}
static void test_segment(int from, int to) {
    sim_init();
    Sim& s = sim_get();
    const RouteData& rd = *s.world.route;
    const bool coaches = getenv("COACHES") != nullptr;                      // COACHES=n: a train of n steel coaches (it stops at the halts too)
    if (coaches) sim_consist(atoi(getenv("COACHES")));
    const int cta = getenv("CTA") ? atoi(getenv("CTA")) : 0;                // CTA=n: a train of n of the CTA's cars, whose stops are the 'L' stations and which keeps to the speed limits (LINE=2 CTA=4: the Ravenswood)
    if (cta) sim_consist_cta(cta);
    sim_configure(from, to, 1950, 157, 9 * 3600, 1);
    Train& tr = s.train;
    double start = tr.s, t = 0, vmax = 0;
    double marks[MAX_STOPS], souths[MAX_STOPS]; const char* names[MAX_STOPS]; int nm = 0;
    for (int i = 0; i < s.world.scene->nstations && nm < MAX_STOPS; i++) {
        const SceneStation& st = s.world.scene->stations[i]; const int k = st.kind; names[nm] = st.name; souths[nm] = st.south;      // (a station with a record: where the front of a southbound train stands, src/scene.h)
        if (k == STATION_MAIN || k == STATION_STOP || k == STATION_STREET || k == STATION_TERMINAL) marks[nm++] = st.s;
        else if ((coaches || cta) && (k == STATION_LOCAL || k == STATION_HALT)) marks[nm++] = st.s;
        else if (k == STATION_L_STOP || k == STATION_ALT_STOP || (cta && k == STATION_L)) marks[nm++] = st.s + 12;
    }
    CHECK(from >= 0 && to >= 0 && from < nm && to < nm && from != to, "stations %d to %d of %d", from, to, nm);
    double target = tr.dir < 0 ? (souths[to] > 0 ? souths[to] : marks[to] - 40) : marks[to]; const double len = cta ? s.ctaCars * (CTA_CAR_L + CTA_CAR_GAP) : TRAIN_LENGTH;
    if (cta) { double m[MAX_STOPS]; const int n = sim_marks(m, MAX_STOPS); CHECK(n == nm && fabs(m[to] - target) < 0.1, "stop %d of %d is at %.0f, not at %.0f", to, n, m[to], target); }
    int base = soft_live_meshes() - sim_mesh_count();
    while (t < 1500) {
        double left = (target - tr.s) * tr.dir, vt = fmin(27, sqrt(fmax(2 * 0.55 * (left - 1.0), 0)));
        if (cta) { vt = fmin(vt, sqrt(fmax(2 * 0.35 * (left - 1.0), 0))); const double lim = s.hud[HUD_LIMIT], next = s.hud[HUD_LIMIT_NEXT], off = s.hud[HUD_LIMIT_DIST]; if (lim > 0) vt = fmin(vt, lim - 0.3); if (next > 0) vt = fmin(vt, sqrt(next * next + 2 * 0.55 * fmax(off - 5, 0)) - 0.3); }
        tr.lever = left < 0.3 && tr.v < 0.3 ? -1 : fmax(-1, fmin(1, (vt - tr.v) * 0.8));
        if ((int)(t * 30) % 30 == 0) sim_frame(1.0 / 30, 96, 54); else sim_step(1.0 / 30);
        t += 1.0 / 30; vmax = fmax(vmax, tr.v);
        CHECK(soft_live_meshes() == base + sim_mesh_count(), "mesh leak");
        CHECK(tr.v == tr.v && tr.s == tr.s, "NaN");
        CHECK(s.world.sections[(int)(tr.s / SECTION_LEN)].loaded, "section under the train not loaded at %.0f", tr.s);
        double q, lat; V3 nose = train_frame(tr, rd, 0).p;
        route_locate(rd, nose.x, nose.z, q, lat);
        { Frame af; if (!(tr.dir < 0 && route_alt_frame(rd, tr.s, af))) CHECK(fabs(lat - (tr.dir < 0 ? route_southbound(rd, q) : 0)) < 0.15, "at %.0f the train is %.2f m from our line", q, lat); }      // (round the Loop the southbound train is on its own line)
        // over every street it bridges the rails stand well clear of the road: wherever the train's own track is on the
        // bridge, between its abutments (they lie on the slant where the street does, so at a bridge's end one track is on
        // the span while the one beside it is still on the bank); and there, on the bank, the ground is the track's own bed.
        // (The Ravenswood's structure comes down to the ground on its ramp: there only where a street passes under it)
        if ((int)(t * 30) % 15 == 0 && world_on_bridge(rd, nose.x, nose.z))
            CHECK(route_frame(rd, tr.s).p.y - world_road_ground(s.world, nose.x, nose.z) > 4.6 || (tr.s > ROUTE_HOWARD && line_on_main(tr.s)) || (cta && line_parted() && !world_in_roadway(*s.world.scene, (int)(tr.s / SECTION_LEN), nose.x, nose.z)), "at %.0f the rails are only %.1f m over the ground under the bridge", tr.s, route_frame(rd, tr.s).p.y - world_road_ground(s.world, nose.x, nose.z));
        else if ((int)(t * 30) % 15 == 0 && route_bridge_weight(rd, tr.s, 0) > 0)
            CHECK(route_frame(rd, tr.s).p.y - world_ground(rd, nose.x, nose.z) < 1.0, "at %.0f, beside a bridge's end, the ground is %.1f m under the rails where the track is on the bank", tr.s, route_frame(rd, tr.s).p.y - world_ground(rd, nose.x, nose.z));
        for (int i = 0; i < s.world.scene->ncross; i++) {
            double cs = s.world.scene->cross[i].s, lo = tr.dir > 0 ? tr.s - len : tr.s, hi = lo + len;
            if (cs > lo + 3 && cs < hi - 3) CHECK(s.crossings[i].gate > 0.95, "gate %d only %.2f down as the train crosses", i, s.crossings[i].gate);
        }
        if (left < 0.5 && tr.v == 0) break;
    }
    CHECK(fabs(tr.s - target) < 3 && s.stoppedAt == to + 1 && s.stopsMade == 1, "arrival: %.0f m from the mark, at stop %d, stops made %d", tr.s - target, s.stoppedAt, s.stopsMade);
    printf("segment %d to %d, %s (%.2f mi) to %s (%.2f mi): %.0f m in %.0f s, top speed %.0f mph\n", from, to, names[from], marks[from] / 1609.344, names[to], marks[to] / 1609.344, fabs(tr.s - start), t, vmax / 0.44704);
}

// Block signals and another train on our track: red at the signal behind it, yellow at the one before that
static void test_signals_behind_train() {
    sim_init();
    Sim& s = sim_get();
    const SceneData& sc = *s.world.scene;
    // each direction has its own signals: take a northbound one near the middle, the northbound one before it and the second beyond it
    int k = sc.nsignals / 2;
    while (k < sc.nsignals && sc.signals[k].dir != 1) k++;
    int kb = k - 1; while (kb >= 0 && sc.signals[kb].dir != 1) kb--;
    int kn = k, more = 2; while (more && ++kn < sc.nsignals) if (sc.signals[kn].dir == 1) more--;
    CHECK(sc.nsignals > 20 && kb >= 0 && kn < sc.nsignals, "signals %d (northbound %d, %d, %d)", sc.nsignals, kb, k, kn);
    int nn = 0, ns = 0; for (int i = 0; i < sc.nsignals; i++) { if (sc.signals[i].dir == 1) nn++; else if (sc.signals[i].dir == -1) ns++; if (i) CHECK(sc.signals[i].s >= sc.signals[i - 1].s, "signal %d out of order", i); }
    CHECK(nn > 20 && ns > 20 && nn + ns == sc.nsignals, "signals: %d northbound, %d southbound of %d", nn, ns, sc.nsignals);
    s.nsl.on = true;
    for (int i = 0; i < NSL_MAX_TRAINS; i++) s.nsl.trains[i].live = false;
    NslTrain& nt = s.nsl.trains[0];
    nt = NslTrain{};
    nt.live = true; nt.dir = 1; nt.kind = 0; nt.cars = 3; nt.lead = 0; nt.v = 0; nt.electro = false; nt.no = 0;
    nt.s = sc.signals[k].s + 100;                                    // standing in the block beyond signal k
    s.train.dir = 1; s.train.s = sc.signals[kb].s - 600;             // the player two blocks back
    CHECK(sim_block_aspect(k) == 2, "signal %d behind a train shows %d, not red", k, sim_block_aspect(k));
    CHECK(sim_block_aspect(kb) == 1, "signal %d, one further back, shows %d, not yellow", kb, sim_block_aspect(kb));
    CHECK(sim_block_aspect(kn) == 0, "signal %d beyond the train shows %d", kn, sim_block_aspect(kn));
    // the southbound signals beside them answer to southbound trains only
    for (int i = kb; i <= kn; i++) if (sc.signals[i].dir == -1) CHECK(sim_block_aspect(i) == 0, "southbound signal %d shows %d for a northbound train", i, sim_block_aspect(i));
    printf("signals: %d (%d northbound, %d southbound); behind a train at s=%.0f: %d (%.0f) red, %d (%.0f) yellow\n", sc.nsignals, nn, ns, nt.s, k, sc.signals[k].s, kb, sc.signals[kb].s);
    s.nsl.on = false; nt.live = false;
}
// `test perf`: how long the longest frame of building each 200 m section of the world takes (the hitch a player
// feels when one is built during a run), and how big it is. Native times: the browser is slower.
#include <time.h>
static void perf_sections() {
    sim_init();
    Sim& s = sim_get();
    const RouteData& rd = route_howard_dempster;
    int n = s.world.nsections; double worst = 0, total = 0; int over = 0;
    struct Row { double ms; int idx, tris; } top[12] = {};
    for (int i = 0; i < n; i++) {
        double at = (i + 0.5) * SECTION_LEN;
        if (at > route_length(rd)) break;
        world_update(s.world, at, 0);                       // everything around is there...
        Section& sec = s.world.sections[i];
        if (sec.loaded) { mesh_free(sec.mesh); mesh_free(sec.lights); sec.loaded = false; s.world.loadedCount--; }
        double ms = 0;                                      // ...and this one is built alone, a stage a call as in a run: its longest call
        for (int k = 0; k < 400 && !sec.loaded; k++) { clock_t c0 = clock(); world_update(s.world, at, 1); ms = m_max(ms, (clock() - c0) * 1000.0 / CLOCKS_PER_SEC); }
        total += ms; if (ms > worst) worst = ms; if (ms > 25) over++;
        int tris = sec.mesh.nOpaque / 3 + sec.mesh.nBlend / 3;
        for (int k = 0; k < 12; k++) if (ms > top[k].ms) { for (int j = 11; j > k; j--) top[j] = top[j - 1]; top[k] = {ms, i, tris}; break; }
    }
    printf("sections: %d, mean %.1f ms, worst %.1f ms, %d over 25 ms\n", n, total / n, worst, over);
    for (int k = 0; k < 12; k++) printf("  section %3d (s = %5.0f m): %6.1f ms, %d triangles\n", top[k].idx, top[k].idx * SECTION_LEN, top[k].ms, top[k].tris);
}
int main(int argc, char** argv) {
    { extern bool WORLD_NO_XING; if (getenv("NO_XING")) WORLD_NO_XING = true; }
    if (getenv("QUALITY")) sim_quality(atoi(getenv("QUALITY")));      // (QUALITY=0..3: the render quality, Low to Ultra; Ultra without it)
    if (getenv("LINE")) sim_line(atoi(getenv("LINE")));      // (LINE=1: the Evanston line, src/line.h)      // (for comparing section build times with the streets as before 0.2.17)
    // `test quick`: everything but the long drives (a minute or so). The full run drives the
    // whole line both ways and is for changes to the track, the scene data or the streaming.
    if (argc > 1 && argv[1][0] == 'p') { perf_sections(); return 0; }
    if (argc > 1 && argv[1][0] == 'c') { sim_init(); test_controls(); test_handles_in_hand(); printf("%d checks, %d failed (controls)\n", checks, fails); return fails ? 1 : 0; }      // `test controls`: the train's two handles only, in a few seconds
    if (argc > 1 && argv[1][0] == 'd') { sim_init(); test_light(); printf("%d checks, %d failed (the light and the sky)\n", checks, fails); return fails ? 1 : 0; }      // `test dusk`
    if (argc > 1 && argv[1][0] == 't') { for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) { sim_line(line); sim_init(); check_planted(line); } printf("%d checks, %d failed (trees)\n", checks, fails); return fails ? 1 : 0; }      // `test trees`: no tree in a landmark
    if (argc > 1 && argv[1][0] == 'o') { test_one_ground(); test_one_country(); printf("%d checks, %d failed (one ground)\n", checks, fails); return fails ? 1 : 0; }      // `test one`: the ground and all that stands on it are one for all lines
    if (argc > 1 && argv[1][0] == 'b') { for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) test_traffic_beyond(line); sim_init(); test_camera_from_afar(); printf("%d checks, %d failed (beyond the line)\n", checks, fails); return fails ? 1 : 0; }      // `test beyond`: the free camera over the other lines' country
    if (argc > 1 && argv[1][0] == 'r') { test_other_lines(); printf("%d checks, %d failed (the other lines' railways)\n", checks, fails); return fails ? 1 : 0; }      // `test railways`: each line sees every other's railway, as that line has it
    if (argc > 1 && argv[1][0] == 'v') { test_views(); printf("%d checks, %d failed (the views)\n", checks, fails); return fails ? 1 : 0; }      // `test views`: every train from every view
    if (argc > 1 && argv[1][0] == 'w') { test_docks(); test_streams(); test_shore(); printf("%d checks, %d failed (the waters)\n", checks, fails); return fails ? 1 : 0; }      // `test water`: the docks, the streams, and the land out to the lake with its edge
    if (argc > 1 && argv[1][0] == 'l') { sim_init(); test_clear_of_tracks(); printf("%d checks, %d failed (landmarks and tracks)\n", checks, fails); return fails ? 1 : 0; }      // `test l`
    if (argc > 1 && argv[1][0] == 'e') { for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) { sim_line(line); sim_init(); check_track_ends(line); check_houses_off_track(line); check_lots(line); check_planted(line); if (line == LINE_MAIN) { check_rail_beds(); check_over_rails(); } } printf("%d checks, %d failed (the ends of the tracks)\n", checks, fails); return fails ? 1 : 0; }      // `test ends`
    if (argc > 1 && argv[1][0] == 'k') { sim_init(); test_snow(); test_smoke(); test_kit(); test_clear_of_tracks(); test_moving_parts(); test_camera_from_afar(); printf("%d checks, %d failed (kit)\n", checks, fails); return fails ? 1 : 0; }      // `test kit`: the buildings of the kit only
    if (argc > 3) {                                   // test segment FROM TO
        test_segment(atoi(argv[2]), atoi(argv[3])); test_segment(atoi(argv[3]), atoi(argv[2]));
        printf("%d checks, %d failed (segment)\n", checks, fails);
        return fails ? 1 : 0;
    }
    const int half = argc > 2 && argv[1][0] == 'h' ? atoi(argv[2]) : 0;      // `test half 1` and `test half 2`: the full run in two, to be run side by side
    if (argc > 1 && !half) {
        test_route(); test_locate(); test_fences(); test_standing(); test_by_pieces(); test_views(); test_culverts(); test_streams(); test_docks(); test_under_the_viaduct(); test_only_what_is_seen(); test_flying(); for (int line = LINE_COUNT - 1; line >= LINE_MAIN; line--) test_traffic_beyond(line); test_shore(); test_one_ground(); test_one_country(); test_restrictions_shown(); test_dynamics(); test_articulation(); test_crossing_signals(); test_signals_behind_train(); test_roosevelt_turn(); test_change_ends(); test_controls(); test_handles_in_hand(); test_field_shunts(); test_far_landmarks(); test_snow(); test_smoke(); test_kit(); test_moving_parts(); test_camera_from_afar(); test_clear_of_tracks(); test_last_signal(); test_gauge_hud(); test_reservoir(); test_sound(); test_lit_seen(); test_branches(); test_short_run(); test_cta_loop(); test_light(); test_out_of_the_way();
        printf("%d checks, %d failed (quick)\n", checks, fails);
        return fails ? 1 : 0;
    }

    if (half != 2) { test_route(); test_restrictions_shown(); test_dynamics(); test_articulation(); test_crossing_signals(); test_drive(); test_light(); }
    if (half == 2) sim_init();                       // (in the whole run the drive north has done it)
    if (half != 1) { test_southbound(); test_city_southbound(); }
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
