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
        {"01_howard_cab", 60, CAM_CAB, 0},      {"02_cut_chase", 700, CAM_CHASE, 20},
        {"03_channel_bridge_side", 3100, CAM_SIDE, 25}, {"04_channel_bridge_high", 3150, CAM_HIGH, 25},
        {"05_skokie_cab", 5200, CAM_CAB, 30}, {"07_train_side", 5000, CAM_SIDE, 0}, {"08_train_behind", 5000, CAM_CHASE, 0}, {"09_train_front", 5000, CAM_FRONT, 0},   {"06_dempster_side", 7700, CAM_SIDE, 5},
    };
    for (const Shot& sh : shots) {
        s.train.s = sh.at; s.train.v = sh.v; s.camera = sh.cam;
        world_update(s.world, s.train.s, 0);
        sim_draw(W, H);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.png", dir, sh.name);
        if (!png_write(path, soft_pixels(), W, H)) { fprintf(stderr, "cannot write %s\n", path); return 1; }
        printf("%s  (%ld triangles, %d sections)\n", path, soft_triangles_drawn(), s.world.loadedCount);
    }
    return 0;
}
