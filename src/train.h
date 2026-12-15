// The train: longitudinal dynamics and where its bodies sit on the track.
#pragma once
#include "gfx.h"
#include "route.h"

// PLACEHOLDER Electroliner. Values marked SOURCE come from published figures or the
// CERA drawing; values marked ASSUMED are stand-ins until better data arrives.
const double TRAIN_LENGTH = 47.35;          // SOURCE 155 ft 4 in
const double TRAIN_WIDTH = 2.79;            // SOURCE 9 ft 2 in
const double TRAIN_HEIGHT = 3.84;           // SOURCE 12 ft 7 in
const double TRAIN_MASS = 97070 + 9000;     // SOURCE 214,000 lb empty; ASSUMED 9 t of passengers (136 seats)
const int TRAIN_TRUCKS = 5;                 // SOURCE four articulated bodies on five trucks
// Truck centres behind the front, m, from the coloured side elevation (2.5 cm per
// pixel). The three inner trucks sit under the articulation joints.
const double TRUCK_POS[TRAIN_TRUCKS] = {3.60, 13.50, 23.675, 33.85, 43.75};
const double BALANCE_SPEED = 78 * 0.44704;  // SOURCE CERA: about 78 mph, full load, level tangent track
const double TOP_SPEED = 110 * 0.44704;     // PROVISIONAL
const double BASE_SPEED = 30 * 0.44704;     // ASSUMED
const double COACH_MASS = 51000, COACH_BALANCE = 75 * 0.44704, COACH_BASE = 28 * 0.44704, COACH_ACCEL = 0.60, COACH_TOP = 85 * 0.44704;      // PROVISIONAL
const double CTA_MASS = 38000, CTA_BALANCE = 45 * 0.44704, CTA_BASE = 18 * 0.44704, CTA_ACCEL = 0.67, CTA_BRAKE = 0.90, CTA_TOP = 50 * 0.44704;   // PROVISIONAL
const double ACCEL_MAX = 0.67;              // ASSUMED 1.5 mph/s starting acceleration
const double BRAKE_SERVICE = 0.90;          // ASSUMED 2.0 mph/s full service
const double BRAKE_EMERGENCY = 1.35;        // ASSUMED 3.0 mph/s
const double ROT_INERTIA = 1.08;            // ASSUMED rotating mass allowance

struct Train {
    double s, v;            // nose position along the route (m), speed (m/s) the way it faces
    int dir = 1;            // +1 running up the route (north), -1 down it
    double lever;           // -1 full service brake .. +1 full power
    bool emergency;
    double accel, grade;    // last step, for display
};
// What the train being driven can do. The Electroliner's is the default; a train of steel coaches
// or of CTA cars is set with train_use() (figures and their sources: docs/REFERENCES.md, "Speeds").
enum { TRAIN_ELECTROLINER, TRAIN_COACHES, TRAIN_CTA };
struct TrainSpec {
    double mass;            // kg, loaded
    int axles;
    double front, trail;    // air resistance: the front's shape factor, and how many bodies trail it
    double balance;         // m/s: where full power meets resistance on level tangent track
    double base;            // m/s: full starting effort is held up to here (the last resistance notch), then falls away
    double accel;           // m/s2 starting
    double brake, emergency;// m/s2
    double top;             // m/s: the most it is let run (motors, gearing); downhill it goes no faster
};
const TrainSpec& train_spec();
void train_use(int kind, int cars);
double train_resistance(double v);                  // N, level tangent track
double train_base_speed();                          // m/s: full starting effort is held up to here
double train_tractive(double v, double lever);      // N
void train_step(Train& t, const RouteData& rd, double dt);

// the track under the train, `behind` metres back from its front, facing the way it runs
Frame train_frame(const Train& t, const RouteData& rd, double behind);

struct TrainMeshes { Mesh body[TRAIN_TRUCKS - 1], bodyDown[TRAIN_TRUCKS - 1], interior[TRAIN_TRUCKS - 1], truck, gangway, cab, headGlow, tailGlow, pole; };   // the glows: round the headlight (first body), round the two red markers (last body)     // bodyDown: trolley poles hooked down
const double TRAIN_POLE_LEN = 4.25;    // ASSUMED: from its base to the shoe, about 14 ft
const double TRAIN_POLE_TIP = 6.3;     // height of a raised pole's shoe: the contact wire
// the motorman's eye: metres right of the centre line, above the rail, behind the front
const double CAB_EYE_X = 0.70, CAB_EYE_Y = 2.36, CAB_EYE_D = 1.50;      // the motorman's eye: on his seat beside the door's window (the plan puts the seat 1.4-1.65 m back, 0.5-0.9 m right of centre)
// a passenger's eye in the front seat beside the motorman's cab (left side), and a standing view down the tavern-lounge toward the bar:
// metres right of the centre line, above the rail, behind the front
const double COACH_EYE_X = -0.78, COACH_EYE_Y = 2.44, COACH_EYE_D = 2.08;
const double LOUNGE_EYE_X = 0.20, LOUNGE_EYE_Y = 2.80, LOUNGE_EYE_D = 25.6;
void train_build(TrainMeshes& m);
struct Placement { V3 o, x, y, z; };                // origin and axes; -z is forward
Placement train_body_placement(const Train& t, const RouteData& rd, int i);
Placement train_truck_placement(const Train& t, const RouteData& rd, int i);
Mesh train_pole_mesh(double L, Col c);
bool train_pole(int i, V3& base, V3& rest, double& behind);
