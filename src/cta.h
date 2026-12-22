// Other trains: the Chicago Transit Authority's steel 4000-series cars on the North-South
// route, run by the computer on the middle pair of tracks while the player keeps a schedule.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "train.h"

const int CTA_MAX_TRAINS = 72, CTA_MAX_CARS = 8;
const double CTA_CAR_L = 14.63, CTA_CAR_GAP = 0.55, CTA_TRUCK_C = 10.26;     // a 4000-series car: length over the body, gap between cars, truck centres
struct CtaTrain { bool live, go; int dir, cars, pattern, next, line; double s, v, dwell, held; };      // go: committed to a junction ahead of the player's train (on the switch, or let across)      // pattern: 0 every station, 1 "A" stations, 2 "B"
// line: 0 the North-South route on the middle tracks, s along the route; otherwise a train on course
// line - 1 of CTA_PATHS, s the distance its front has come along that course
// A course over the drawn tracks (tools/build_cta_paths.py): points a fixed step apart, each with
// the speed a train may have there, and where it lies on one of the route's own tracks, the
// distance along the route and which track (0 ours, 1 the one beside it, 2 and 3 the middle
// pair, 4 the southbound line round the Loop; -1 none of them).
struct CtaPathPt { float x, y, z, s, v; signed char col; };
struct CtaPath { const char* name; const CtaPathPt* pt; int n; float step; const float* stops; int nstops, cars; float loop, turn; int when; int alt; float fork; float xo[4]; };     // when: 0 all day, 1 in rush hours only, 2 outside them only, 3 never of itself (trains are turned onto it at a fork)     // turn: where a shuttle's train reverses in its pocket track, along the course (0: nowhere)
//     // stops: the middle of each platform, along the course; loop: a circuit's length (0: not one)
// fork, alt: the facing switch (metres along the course; 0: none) up to which this course and course `alt` are one, point
// for point: a train coming up to it is turned onto either (src/cta.cpp, the Ravenswood's two ways round the Loop).
// xo: the crossovers of the course (two at most; 0, 0: none), each from the points it leaves a track by to where it
// stands on the next: a train does not start over one unless it can run clear of it, and does not stop on one.
extern const CtaPath* CTA_PATHS; extern int CTA_NPATHS;          // the courses: one set, for every line (src/gen/cta_paths.cpp)
// Which of the DRIVEN line's own tracks a course's point lies on (-1: none; then its distance along the line means nothing).
// A point's own number says whose track it is: 0 to 4 the main line's (as above), 5 and 6 the Evanston line's own northbound
// and southbound tracks beyond Howard Street junction, which are tracks 0 and 1 when that line is driven and none on the
// main line.
int cta_col(const CtaPathPt& a);
extern const CtaPath CTA_PATHS_MAIN[]; extern const int CTA_NPATHS_MAIN;
const int CTA_MAX_PATHS = 12;
// The Ravenswood round the Inner Loop: by the hour and the day, as from 15 January 1950 (late evenings and Sundays).
bool cta_inner_loop_hours(double clock, int weekday);
struct Cta {
    Mesh car[2], inside[2];         // 4001-4250 with the centre door, 4251-4455 without: the shell (with its glass) and what is inside
    Mesh glow[2];                   // marker lamps after dark: ahead, behind
    Mesh pole;                      // a trolley pole, drawn on its own so it can go up to the wire
    CtaTrain trains[CTA_MAX_TRAINS];
    double stops[24]; int stopKind[24], nstops;          // along the line; kind 0 all trains, 1 "A", 2 "B"
    double s0, s1;                  // where they come up from the subway, and Howard Street
    double (*limit)(double s, int dir);      // the posted limit for 'L' cars at a place on our line, m/s (set by the sim); and what it gives along each course
    float* plim[CTA_MAX_PATHS];
    double due[2 + CTA_MAX_PATHS];  // when the next train starts: North-South south, north; then each course (seconds by the clock)
    // the player's train, which the others keep clear of: which of the route's tracks it is on (-1: none), its front, direction, length, speed, and where it is
    int pcol, pdir; double ps, plen, pv; V3 pat; bool rolling;
    double clock; int weekday;      // as cta_step was last given them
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
void cta_player(Cta& c, int col, double front, int dir, double len, double v, V3 at);      // before cta_reset and before each cta_step
V3 cta_train_point(const Cta& c, const RouteData& rd, int train);                          // where a train's front is
int cta_car_count(const Cta& c, int train);
Placement cta_car_placement(const Cta& c, const RouteData& rd, int train, int car, int* type);
bool cta_car_route(const Cta& c, int train, int car, double& s, int& dir);
