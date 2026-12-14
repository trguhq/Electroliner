// The simulator: one route, one train, one camera.
#pragma once
#include "world.h"
#include "train.h"

enum { KEY_POWER = 1, KEY_BRAKE = 2, KEY_EMERGENCY = 3, KEY_CAMERA = 4, KEY_RESET = 5 };
enum { CAM_CAB, CAM_CHASE, CAM_SIDE, CAM_FRONT, CAM_BROAD, CAM_HIGH, CAM_COUNT };
enum { HUD_SPEED, HUD_S, HUD_LENGTH, HUD_GRADE, HUD_LEVER, HUD_ACCEL, HUD_SECTIONS, HUD_CAMERA,
       HUD_NEXT_STOP, HUD_EMERGENCY, HUD_COUNT };

struct Sim {
    World world;
    Train train;
    TrainMeshes meshes;
    Mesh sky;
    int camera;
    bool keyPower, keyBrake;
    bool camCustom;                 // tools: eye and target given along the train, to the right of it, and above the rail
    double camS, camR, camH, lookS, lookH;
    float hud[HUD_COUNT];
};
extern "C" {
void sim_init();
void sim_key(int key, int down);
void sim_frame(double dt, int w, int h);
const float* sim_hud();
}
Sim& sim_get();
void sim_step(double dt);          // advance without drawing
void sim_draw(int w, int h);
