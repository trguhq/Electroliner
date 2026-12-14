// Headless checks: route geometry, train dynamics, and an end-to-end drive.
#include <stdio.h>
#include <math.h>
#include "../src/sim.h"
#include "../src/gfx_soft.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d  %s  -- ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void test_route() {
    const RouteData& rd = route_howard_dempster;
    double L = route_length(rd);
    CHECK(L > 10200 && L < 10800, "length %.0f", L);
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
    CHECK(minR > 150, "tightest radius %.0f m at s=%.0f", minR, minRs);
    printf("route: %.0f m, steepest grade %.1f%%, tightest radius %.0f m at s=%.0f\n", L, maxGrade * 100, minR, minRs);
    // the line heads west then north: Dempster is north-west of Howard
    Frame end = route_frame(rd, L);
    CHECK(end.p.x < -6000 && end.p.z < -2000, "end at x=%.0f z=%.0f", end.p.x, end.p.z);
    CHECK(rd.nstops == 3, "stops %d", rd.nstops);      // Howard, Dempster, Harmswoods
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
    Train t = {}; t.s = 6200; t.v = 30; t.lever = -1;
    double s0 = t.s; int n = 0;
    while (t.v > 0 && n++ < 100000) train_step(t, rd, 1.0 / 120);
    double dist = t.s - s0, ideal = 30 * 30 / (2 * BRAKE_SERVICE) / ROT_INERTIA;
    CHECK(dist > ideal * 0.75 && dist < ideal * 1.15, "stop distance %.0f m, expected about %.0f", dist, ideal);
    // released on the 3% ramp out of Howard, the train rolls downhill; held by the brake, it stays
    Train r = {}; r.s = 250; r.lever = 0;
    for (int i = 0; i < 1200; i++) train_step(r, rd, 1.0 / 120);
    CHECK(r.v > 0.5, "should roll down the ramp, v=%.2f grade=%.4f", r.v, r.grade);
    Train h = {}; h.s = 250; h.lever = -1;
    for (int i = 0; i < 1200; i++) train_step(h, rd, 1.0 / 120);
    CHECK(h.v == 0 && h.s == 250, "should hold on the brake");
}

static void test_articulation() {
    const RouteData& rd = route_howard_dempster;
    Train t = {};
    for (t.s = 60; t.s < 7800; t.s += 37) {
        for (int i = 0; i < TRAIN_TRUCKS - 1; i++) {
            Placement a = train_truck_placement(t, rd, i), b = train_truck_placement(t, rd, i + 1);
            double chord = length(a.o - b.o), arc = TRUCK_POS[i + 1] - TRUCK_POS[i];
            CHECK(fabs(chord - arc) < 0.02, "body %d stretched: chord %.3f arc %.3f at s=%.0f", i, chord, arc, t.s);
            Placement p = train_body_placement(t, rd, i);
            CHECK(fabs(dot(p.x, p.y)) < 1e-9 && fabs(dot(p.y, p.z)) < 1e-9 && fabs(length(p.x) - 1) < 1e-9, "body axes");
        }
    }
}

// crossing signals must stand clear of the trains: the mast and the tip of the lowered arm
static void test_crossing_signals() {
    const RouteData& rd = route_howard_dempster; const SceneData& sc = scene_howard_dempster;
    for (int i = 0; i < sc.ncross; i++)
        for (int k = 0; k < 2; k++) {
            double len, s, lat;
            Placement p = signal_place(rd, sc.cross[i], k, len);
            V3 pts[2] = {p.o, p.o + p.x * len};
            for (V3 q : pts) {
                route_locate(rd, q.x, q.z, s, lat);
                CHECK(lat > 2.7 || lat < -(TRACK_SPACING + 2.7), "crossing %d (%s) signal %d is %.1f m from the track centre", i, sc.cross[i].name, k, lat);
                CHECK(lat < 30 && lat > -34, "crossing %d signal %d is far from the track: %.1f", i, k, lat);
            }
        }
}

static void test_drive() {
    sim_init();
    Sim& s = sim_get();
    const RouteData& rd = *s.world.route;
    int base = soft_live_meshes() - s.world.loadedCount - s.world.tilesLoaded;       // train, sky, signals
    double target = route_length(rd) - 6, t = 0, vmax = 0;
    int maxLoaded = 0, frames = 0, crossed = 0;
    const double dt = 1.0 / 30, vline = 31;
    while (t < 900) {
        Train& tr = s.train;
        double left = target - tr.s;
        double vt = fmin(vline, sqrt(fmax(2 * 0.55 * (left - 1.0), 0)));
        tr.lever = left < 0.3 && tr.v < 0.3 ? -1 : fmax(-1, fmin(1, (vt - tr.v) * 0.8));
        if (frames % 30 == 0) sim_frame(dt, 96, 54); else sim_step(dt);     // draw once a second
        t += dt; frames++;
        vmax = fmax(vmax, tr.v);
        if (s.world.loadedCount > maxLoaded) maxLoaded = s.world.loadedCount;
        CHECK(soft_live_meshes() == base + s.world.loadedCount + s.world.tilesLoaded, "mesh leak: %d live, %d sections", soft_live_meshes(), s.world.loadedCount);
        CHECK(tr.v == tr.v && tr.s == tr.s, "NaN");
        // the train must always be standing on loaded ground
        int sec = (int)(tr.s / SECTION_LEN);
        if (sec < s.world.nsections) CHECK(s.world.sections[sec].loaded, "section %d under the train not loaded", sec);
        // every grade crossing must have its gates down by the time the train reaches it
        for (int i = 0; i < s.world.scene->ncross; i++) {
            double cs = s.world.scene->cross[i].s;
            if (tr.s > cs && tr.s - TRAIN_LENGTH < cs) {                         // no car may be on the crossing with the train
                V3 cp = route_frame(rd, cs).p;
                for (int k = 0; k < traffic_count(*s.traffic); k++) { V3 fw, p = traffic_car(*s.traffic, *s.world.scene, k, fw); CHECK(length(p - cp) > 6, "car %d on crossing %d under the train", k, i); }
            }
            if (s.crossings[i].gate > 0.99) {                                    // gates fully down: nothing may be driving over
                V3 cp = route_frame(rd, cs).p;
                for (int k = 0; k < traffic_count(*s.traffic); k++) {
                    V3 fw, p = traffic_car(*s.traffic, *s.world.scene, k, fw);
                    CHECK(length(p - cp) > 9 || traffic_car_speed(*s.traffic, k) < 0.3, "car %d driving through the lowered gates of crossing %d", k, i);
                }
            }
            if (tr.s > cs - 3 && tr.s - TRAIN_LENGTH < cs) { CHECK(s.crossings[i].gate > 0.95, "gate %d only %.2f down as the train crosses", i, s.crossings[i].gate); crossed |= 1 << i; }
            if (tr.s < cs - 1200) CHECK(s.crossings[i].gate == 0 && !s.crossings[i].active, "gate %d down with the train far away", i);
        }
        if (left < 0.5 && tr.v == 0) break;
    }
    int span = (int)((LOAD_AHEAD + LOAD_BEHIND + 2 * KEEP_MARGIN) / SECTION_LEN) + 2;
    CHECK(s.stoppedAt == 3 && s.stopsMade == 1, "stop at Harmswoods not noted: at %d, made %d", s.stoppedAt, s.stopsMade);
    CHECK(fabs(s.train.s - target) < 3, "stopped %.1f m from the mark", s.train.s - target);
    CHECK(t < 600, "took %.0f s", t);
    CHECK(vmax > 28 && vmax < 33, "top speed %.1f", vmax);
    CHECK(maxLoaded <= span, "loaded %d sections, window allows %d", maxLoaded, span);
    CHECK(!s.world.sections[0].loaded, "sections behind the train were not released");
    CHECK(s.world.buildsTotal >= s.world.nsections, "built %d of %d sections", s.world.buildsTotal, s.world.nsections);
    CHECK(s.world.scene->ncross >= 5 && crossed == (1 << s.world.scene->ncross) - 1, "crossings passed: %x of %d", crossed, s.world.scene->ncross);
    for (int i = 0; i < s.world.scene->ncross; i++) if (s.world.scene->cross[i].s < s.train.s - 400) CHECK(s.crossings[i].gate == 0, "gate %d still down behind the train", i);
    CHECK(traffic_count(*s.traffic) > 100, "cars: %d", traffic_count(*s.traffic));
    CHECK(s.world.scene->novers >= 2 && world_over_level(s.world, 2) > route_frame(rd, s.world.scene->overs[2].s).p.y + 5.3, "street bridge clears the track");
    CHECK(soft_triangles_drawn() > 1000, "last frame drew %ld triangles", soft_triangles_drawn());
    printf("drive: Howard to Harmswoods in %.0f s, top speed %.0f mph, at most %d of %d sections loaded, %d built\n",
           t, vmax / 0.44704, maxLoaded, s.world.nsections, s.world.buildsTotal);
}

int main() {
    test_route(); test_dynamics(); test_articulation(); test_crossing_signals(); test_drive();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
