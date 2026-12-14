// Other trains: the Chicago Transit Authority's steel 4000-series cars on the North-South
// route, run by the computer on the middle pair of tracks while the player keeps a schedule.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "train.h"

const int CTA_MAX_TRAINS = 48, CTA_MAX_CARS = 8;
struct CtaTrain { bool live; int dir, cars, pattern, next; double s, v, dwell; };      // pattern: 0 every station, 1 "A" stations, 2 "B"
struct Cta {
    Mesh car[2], inside[2];         // 4001-4250 with the centre door, 4251-4455 without: the shell (with its glass) and what is inside
    Mesh glow[2];                   // marker lamps after dark: ahead, behind
    CtaTrain trains[CTA_MAX_TRAINS];
    double stops[24]; int stopKind[24], nstops;          // along the line; kind 0 all trains, 1 "A", 2 "B"
    double s0, s1;                  // where they come up from the subway, and Howard Street
    double due[2];                  // when the next train starts, each way (seconds by the clock)
    int count[2];
    bool on;
};
void cta_init(Cta& c, const RouteData& rd, const SceneData& sc);
void cta_reset(Cta& c, const RouteData& rd, double clock, int weekday, bool on);     // weekday 0 Sunday; fills the line as it would stand at that hour
void cta_step(Cta& c, const RouteData& rd, double clock, int weekday, double dt);
int cta_car_count(const Cta& c, int train);
Placement cta_car_placement(const Cta& c, const RouteData& rd, int train, int car, int* type);
