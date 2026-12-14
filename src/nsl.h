// Other North Shore Line trains: the standard steel cars of 1928-30 (coaches 737-776, car
// 420, a dining car), run by the computer north of Howard Street on the Electroliner's own
// two tracks while the player keeps a schedule.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "train.h"

const int NSL_MAX_TRAINS = 24, NSL_MAX_CARS = 6, NSL_TYPES = 6;      // 0-3 coaches (four numbers), 4 car 420, 5 a dining car
struct NslTrain { bool live; int dir, cars, kind, next, lead; double s, v, dwell; };      // kind 0 a Milwaukee limited, 1 a Mundelein local
struct Nsl {
    Mesh car[NSL_TYPES], inside[NSL_TYPES];
    Mesh glow[2];                    // headlight ahead, markers behind
    NslTrain trains[NSL_MAX_TRAINS];
    double stops[2][24]; int nstops[2];      // where each kind of train calls, south to north
    double s0, s1, sJct;             // Howard Street, the end of the line built, South Upton Junction (where the Mundelein trains leave)
    int lastSlot[6];
    bool on;
};
void nsl_init(Nsl& c, const RouteData& rd, const SceneData& sc);
void nsl_reset(Nsl& c, const RouteData& rd, double clock, bool on);
// playerS/playerDir: the player's train (its front, and which way it runs): the others keep clear of it on its own track
void nsl_step(Nsl& c, const RouteData& rd, double clock, double dt, double playerS, int playerDir);
int nsl_car_count(const Nsl& c, int train);
Placement nsl_car_placement(const Nsl& c, const RouteData& rd, int train, int car, int* type);
// is there one of these trains on the track of direction dir with any part between s0 and s1?
bool nsl_occupies(const Nsl& c, int dir, double s0, double s1);
