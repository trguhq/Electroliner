// The simulator: one route, one train, one camera.
#pragma once
#include "world.h"
#include "train.h"

enum { KEY_POWER = 1, KEY_BRAKE = 2, KEY_EMERGENCY = 3, KEY_CAMERA = 4, KEY_RESET = 5, KEY_CONFIDENCE = 6 };
enum { CAM_CAB, CAM_CHASE, CAM_SIDE, CAM_FRONT, CAM_BROAD, CAM_HIGH, CAM_COUNT };
enum { HUD_SPEED, HUD_S, HUD_LENGTH, HUD_GRADE, HUD_LEVER, HUD_ACCEL, HUD_SECTIONS, HUD_CAMERA,
       HUD_NEXT_STOP, HUD_EMERGENCY, HUD_STOPPED_AT, HUD_STOPS_MADE, HUD_COUNT };

// A grade crossing's protection: flashing lights, and gates that come down ahead of the train.
struct Crossing { bool active; double since, gate; };     // gate: 0 raised .. 1 lowered
const int MAX_CROSSINGS = 64;

Placement signal_place(const RouteData& rd, const SceneCrossing& c, int k, double& armLen);
struct Traffic;
Traffic* traffic_create(const World& w);
void traffic_step(Traffic& t, const Crossing* cr, double dt);
int traffic_count(const Traffic& t);
double traffic_car_speed(const Traffic& t, int i);
const Mesh& traffic_mesh(const Traffic& t, int i);
V3 traffic_car(const Traffic& t, const SceneData& sc, int i, V3& fwd);

struct Sim {
    World world;
    Train train;
    TrainMeshes meshes;
    Mesh sky, sigMast, sigArm, sigLamp, stations, blockSignal, blockLamp[3];
    Traffic* traffic;
    Crossing crossings[MAX_CROSSINGS];
    double time;
    int stoppedAt, stopsMade;       // station the train is standing at (index + 1), and good stops so far
    bool wasMoving;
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
