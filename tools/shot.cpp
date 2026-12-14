// Render views of the running simulator to PNG files with the software backend.
// usage: shot <outdir>
#include <stdio.h>
#include "../src/sim.h"
#include "../src/gfx_soft.h"
#include "png.h"

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : "build/shots";
    const int W = 1280, H = 720;
    sim_init();
    Sim& s = sim_get();
    struct Shot { const char* name; double at; int cam; double v; } shots[] = {
        {"01_howard_cab", 60, CAM_CAB, 0},          {"02_evanston_cut_cab", 1200, CAM_CAB, 20},
        {"03_evanston_high", 1900, CAM_HIGH, 25},   {"04_channel_bridge_high", 3150, CAM_HIGH, 25},
        {"05_crawford_crossing_cab", 4540, CAM_CAB, 20}, {"06_kostner_high", 5300, CAM_HIGH, 20},
        {"07_oakton_cab", 6200, CAM_CAB, 20},       {"08_dempster_cab", 7650, CAM_CAB, 8},
        {"09_dempster_high", 7800, CAM_HIGH, 0}, {"16_church_street_cab", 8800, CAM_CAB, 20}, {"17_golf_road_high", 9500, CAM_HIGH, 20}, {"18_harmswoods_high", 10440, CAM_HIGH, 0}, {"19_harmswoods_cab", 10330, CAM_CAB, 8}, {"10_evanston_street_side", 1650, CAM_SIDE, 15}, {"12_ridge_bridge_cab", 930, CAM_CAB, 12}, {"13_ridge_high", 1150, CAM_HIGH, 12}, {"14_channel_bridge_high", 2850, CAM_HIGH, 15}, {"15_crawford_stopped_cars", 4640, CAM_HIGH, 10}, {"11_skokie_wire_chase", 5600, CAM_CHASE, 25},
    };
    for (const Shot& sh : shots) {
        s.train.s = sh.at; s.train.v = sh.v; s.camera = sh.cam;
        world_update(s.world, s.train.s, 0);
        s.train.s = sh.at - sh.v * 20; s.train.lever = 0;
        for (int k = 0; k < 400 && s.train.s < sh.at; k++) sim_step(0.05);   // run up to the spot so the crossing gates are as they would be
        world_update(s.world, s.train.s, 0);
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, sh.name);
        if (!png_write(path, soft_pixels(), W, H)) { fprintf(stderr, "cannot write %s\n", path); return 1; }
        printf("%s  (%ld triangles, %d sections)\n", path, soft_triangles_drawn(), s.world.loadedCount);
    }
    // the train on level straight track, for comparison with the drawings
    struct View { const char* name; double camS, camR, camH, lookS, lookH; } views[] = {
        {"t1_side_front_car", 6.8, -11.5, 2.2, 6.8, 2.2},  {"t2_side_car2", 18.6, -9.5, 2.2, 18.6, 2.2},
        {"t3_side_car3", 28.8, -9.5, 2.2, 28.8, 2.2},      {"t4_side_rear_car", 40.5, -11.5, 2.2, 40.5, 2.2},
        {"t5_nose_side", 1.6, -5.2, 2.1, 1.6, 2.1},        {"t6_nose_quarter", -5.0, -4.2, 2.2, 3.0, 2.0},
        {"t7_nose_front", -7.5, -0.6, 2.0, 0.0, 2.0},      {"t8_nose_high", -4.0, 3.6, 4.6, 2.0, 2.4},
        {"t9_whole", 23.7, -31.0, 2.4, 23.7, 2.2},         {"t10_right_side_front", 6.8, 11.5, 2.2, 6.8, 2.2},
    };
    s.train.s = 5200; s.train.v = 0; s.camCustom = true;
    world_update(s.world, s.train.s, 0);
    for (const View& v : views) {
        s.camS = v.camS; s.camR = v.camR; s.camH = v.camH; s.lookS = v.lookS; s.lookH = v.lookH;
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, v.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
        printf("%s\n", path);
    }
    // road underpasses and overbridges, seen from beside the line
    struct Spot { const char* name; double at, camS, camR, camH; } spots[] = {
        {"u1_dodge_right", 2229, -70, 55, 22}, {"u2_dodge_left", 2229, -70, -60, 22}, {"u3_2620_right", 2620, -70, 55, 22},
        {"u4_2620_left", 2620, -70, -60, 22}, {"u5_mccormick_right", 3090, -90, 70, 28}, {"u6_6119_right", 6119, -70, 55, 22},
        {"u7_6119_left", 6119, -70, -60, 22}, {"u8_ridge_left", 1020, -60, -45, 16}, {"u9_asbury_right", 1450, -60, 45, 16},
        {"u10_ridge_under", 1020, 42, 0.8, 2.4}, {"u13_dempster_lot", 7800, 120, 110, 45}, {"u11_dodge_low", 2229, 55, 32, 1.0}, {"u12_asbury_under", 1450, 42, -2, 2.6},
    };
    for (const Spot& sp : spots) {
        s.train.s = sp.at + 300; s.train.v = 0;
        world_update(s.world, sp.at, 0);
        s.camS = sp.camS + 300; s.camR = sp.camR; s.camH = sp.camH; s.lookS = 300; s.lookH = 0;
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, sp.name);
        if (!png_write(path, soft_pixels(), W, H)) return 1;
    }
    return 0;
}
