// North Shore trains off the main line: the Shore Line locals between Lake Bluff, North Chicago
// Junction and the Tenth Street terminal, the Mundelein trains from where they leave the main line
// at South Upton, and the Lake Bluff - Mundelein car. Each follows a course over the drawn tracks
// (tools/nsl_branches.py) by the clock alone.
#pragma once
#include "gfx.h"
#include "route.h"
#include "train.h"
struct BranchPt { float x, y, z; };
struct BranchStop { const char* name; float at, arrive, leave; };      // metres along the course; seconds after the train is at the course's start (a nameless one is the map's edge, passed at speed)
struct BranchCourse { const char* name; const BranchPt* pt; int n; float step; const BranchStop* stops; int nstops; };
struct BranchRun { short no; signed char course; unsigned char cars, days, season; int t0; };     // t0: clock seconds when it is at the course's start
extern const BranchCourse BRANCH_COURSES[]; extern const int BRANCH_NCOURSES;
extern const BranchRun BRANCH_RUNS[]; extern const int BRANCH_NRUNS;
const int BRANCH_MAX_TRAINS = 12;
const double BRANCH_ACCEL = 0.55, BRANCH_BRAKE = 0.7;       // m/s2, as data/nsl_branches_1950.json has them
struct BranchTrain { bool live; int run; double s, v, held; };         // s: its front, metres along its course; held: seconds it has stood for the player's train
struct Branches { BranchTrain trains[BRANCH_MAX_TRAINS]; int n; bool on; double lastClock; };
void branch_step(Branches& b, double clock, int weekday, bool dst, V3 playerFront, V3 playerRear);
Placement branch_car_placement(const Branches& b, int train, int car, int* type);      // car 0 leads; type: which of the standard steel cars
int branch_car_count(const Branches& b, int train);
V3 branch_train_point(const Branches& b, int train);                    // the middle of the train
