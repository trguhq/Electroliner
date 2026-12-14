// Other trains: the Chicago Transit Authority's steel 4000-series cars on the North-South
// route, run by the computer on the middle pair of tracks while the player keeps a schedule.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "train.h"

const int CTA_MAX_TRAINS = 72, CTA_MAX_CARS = 8;
const double CTA_CAR_L = 14.63, CTA_CAR_GAP = 0.55, CTA_TRUCK_C = 10.26;     // a 4000-series car: length over the body, gap between cars, truck centres
struct CtaTrain { bool live; int dir, cars, pattern, next, line; double s, v, dwell; };      // pattern: 0 every station, 1 "A" stations, 2 "B"
// line: 0 the North-South route on the middle tracks; 1 a Ravenswood train on the track beside ours, Belmont down to Tower 18;
// 2 a train on the inner Loop track beside ours, Tower 12 round to Tower 18 (both Loop tracks ran the same way)
struct Cta {
    Mesh car[2], inside[2];         // 4001-4250 with the centre door, 4251-4455 without: the shell (with its glass) and what is inside
    Mesh glow[2];                   // marker lamps after dark: ahead, behind
    Mesh pole;                      // a trolley pole, drawn on its own so it can go up to the wire
    CtaTrain trains[CTA_MAX_TRAINS];
    double stops[24]; int stopKind[24], nstops;          // along the line; kind 0 all trains, 1 "A", 2 "B"
    double s0, s1;                  // where they come up from the subway, and Howard Street
    double due[4];                  // when the next train starts: North-South south, north; Ravenswood; inner Loop (seconds by the clock)
    double stops1[16], stops2[10]; int nstops1, nstops2;      // where the Ravenswood and the inner Loop trains call
    double loop0, loop1;            // Tower 12 and Tower 18 along our line
    int count[2];
    bool on;
};
// The 4251-4455s carried a trolley pole at each end for the Evanston and Niles Center lines' overhead:
// its base on the roof and where it lies on its hook (end -1 ahead, +1 behind, in the car's own
// coordinates), and how far the base is from the car's middle. None on the 4001-4250s (type 0).
const double CTA_POLE_LEN = 4.2;     // ASSUMED
bool cta_pole(int type, int end, V3& base, V3& rest, double& fromMid);
void cta_init(Cta& c, const RouteData& rd, const SceneData& sc);
void cta_reset(Cta& c, const RouteData& rd, double clock, int weekday, bool on);     // weekday 0 Sunday; fills the line as it would stand at that hour
void cta_step(Cta& c, const RouteData& rd, double clock, int weekday, double dt);
int cta_car_count(const Cta& c, int train);
Placement cta_car_placement(const Cta& c, const RouteData& rd, int train, int car, int* type);
