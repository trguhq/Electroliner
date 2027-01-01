// Other trains: the Chicago Transit Authority's steel 4000-series cars on the North-South
// route, run by the computer on the middle pair of tracks while the player keeps a schedule.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "train.h"

const int CTA_MAX_TRAINS = 72, CTA_MAX_CARS = 8;
const double CTA_CAR_L = 14.63, CTA_CAR_GAP = 0.55, CTA_TRUCK_C = 10.26;     // a 4000-series car: length over the body, gap between cars, truck centres
struct CtaTrain { bool live, go, goN; int dir, cars, pattern, next, line, why; double s, v, dwell, held; };      // go: committed to a junction ahead of the player's train (on the switch, or let across); goN: the same ahead of a North Shore train      // pattern: 0 every station, 1 "A" stations, 2 "B"      // why: what it is stopping or standing for, as it last moved (CTA_FOR_...)
enum { CTA_FOR_CTA = 1, CTA_FOR_PLAYER = 2, CTA_FOR_NSL = 4 };
// line: 0 the North-South route on the middle tracks, s along the route; otherwise a train on course
// line - 1 of CTA_PATHS, s the distance its front has come along that course
// A course over the drawn tracks (tools/build_cta_paths.py): points a fixed step apart, each with
// the speed the generator gave a train there (by the curve under it; after 0.2.64 a train only starts
// at it, and keeps the restrictions of src/limits.h), and where it lies on one of the route's own tracks, the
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
// main line; 7 and 8 those of a line whose own service the course is (LineData::course), put on when that line is chosen (src/line.cpp, join_courses).
int cta_col(const CtaPathPt& a);
extern const CtaPath CTA_PATHS_MAIN[]; extern const int CTA_NPATHS_MAIN;
const int CTA_MAX_PATHS = 12;
void cta_traffic(int level);            // how much 'L' traffic: 0 Low, 1 Medium (the default), 2 Realistic (src/cta.cpp, headway)
int cta_traffic_level();
extern double CTA_REAL_RAVENSWOOD;
// A train of another family's on one of its line's own two tracks: one of the North Shore's, run by the computer to its
// timetable (src/nsl.cpp). Which way it runs says which track: northbound on ours, southbound on the track beside it and
// round the Loop on the line by Wells and Van Buren Streets. Its front, length and speed along the line, how far ahead
// its front will next stand at a station (0: it is standing at one; a big number: not known), and where its front is in
// the world.
struct CtaRoute { int way, dir; double s, len, v, stop; V3 at; };      // way: the line it runs on (TtTrain::way, nsl.h), along which s is measured
const int CTA_MAX_ROUTE = 16;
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
    float* plim[CTA_MAX_PATHS];              // (both as up to 0.2.64, for the tools' before and after: the trains now keep each course's own table, src/cta.cpp, course_limits)
    double due[2 + CTA_MAX_PATHS];  // when the next train starts: North-South south, north; then each course (seconds by the clock)
    // the player's train, which the others keep clear of: which of the route's tracks it is on (-1: none), its front, direction, length, speed, and where it is
    int pcol, pdir; double ps, plen, pv; V3 pat; bool rolling;
    int fillLeft; double fillClock;       // (cta_fill) the seconds of the service still to run through, and the time it has come to
    CtaRoute rt[CTA_MAX_ROUTE]; int nrt;     // the North Shore's trains on the tracks the courses use, as cta_route_trains last gave them
    double clock; int weekday;      // as cta_step was last given them
    int count[2];
    bool on;
};
// The 4251-4455s carried a trolley pole at each end for the Evanston and Niles Center lines' overhead:
// its base on the roof and where it lies on its hook (end -1 ahead, +1 behind, in the car's own
// coordinates), and how far the base is from the car's middle. None on the 4001-4250s (type 0).
const double CTA_POLE_LEN = 4.2;     // ASSUMED
bool cta_pole(int type, int end, V3& base, V3& rest, double& fromMid);
V3 cta_headlamp();                      // midway between a leading car's two lamps, in the car's own coordinates (their light goes out along -z)
// The inside of a car of type `type` as it is built, not yet a mesh (the simulator cuts the motorman's end off it for the cab
// light: src/sim.cpp): added to `in`, which is to be empty. Returns where the bulkhead behind the leading vestibule stands, in
// the car's own coordinates (z; the car's front is at -z).
double cta_inside_builder(int type, MeshBuilder& in);
void cta_init(Cta& c, const RouteData& rd, const SceneData& sc);
void cta_reset(Cta& c, const RouteData& rd, double clock, int weekday, bool on);     // weekday 0 Sunday; fills the line as it would stand at that hour
// The same in parts: begun, and then so many seconds more of the service that fills it (CTA_FILL in all), until it says true. Nothing else may be asked of the trains in between.
const int CTA_FILL = 4500; void cta_fill_begin(Cta& c, double clock, int weekday, bool on); bool cta_fill(Cta& c, const RouteData& rd, int weekday, int seconds);
void cta_step(Cta& c, const RouteData& rd, double clock, int weekday, double dt);
void cta_player(Cta& c, int col, double front, int dir, double len, double v, V3 at);      // before cta_reset and before each cta_step
// The North Shore's own trains, which the CTA's keep clear of as they do of the player's (before each cta_step; after
// cta_reset once, with clear set, to take off the line whatever the filling of it left standing in their way).
void cta_route_trains(Cta& c, const CtaRoute* list, int n, bool clear = false);
// What a North Shore train asks: how far its front (at s on its track, running dir, on line `line`) may still go before it must be at a
// stand for one of the CTA's trains: 30 m short of a car on its track ahead, 35 m short of the place where a train that is
// not going to stop comes onto its track or crosses it, 40 m short of the rails a train ahead is about to run back over
// toward it; and, with its length and speed given, no nearer than 35 m short of any junction it would otherwise be left
// standing across. A big number if nothing is in the way within `look` metres; nothing or less: stop now.
double cta_ahead(const Cta& c, int line, int dir, double s, double len, double v, double look);
bool cta_free(const Cta& c, int line, int dir, double s, double len);      // may a North Shore train come out on its track with its front at s: no CTA car where it would stand, close ahead, or behind it and too near to stop
double cta_reach(const Cta& c, int line);      // how far north along a line the courses lie on, or cross, its two tracks (and no further south than Roosevelt Road)
// (tools) How point k of a course is marked for the North Shore's two tracks (-1 neither, 0 on the northbound, 1 on the
// southbound, 2 and 3 in the way of a car on the one or the other) and where along the line; the places on a track where
// courses come onto it or cross it (from, to along the line); a course's crossings of the two tracks (from, to along it,
// and where its trains wait for the crossing).
int cta_mark(int line, int path, int k, double* s);
int cta_junctions(int line, int track, const float (**list)[2]);
int cta_crossings(int line, int path, const float (**list)[3]);
// (tools) The restriction at a place along a course, as its table has it (src/cta.cpp, course_limits), and the lowest
// under the whole of a train as it stands: m/s (LIM_NONE, src/limits.h: none).
double cta_course_limit(const RouteData& rd, int path, double at);
double cta_train_limit(const Cta& c, const RouteData& rd, int train);
extern bool CTA_BLIND;                 // tools: the two families take no notice of one another, as up to 0.2.63
V3 cta_train_point(const Cta& c, const RouteData& rd, int train);                          // where a train's front is
int cta_car_count(const Cta& c, int train);
int cta_car_type(int train, int car);
bool cta_on_line(const Cta& c, int train, double& front, int& dir, double& v, double& len);
bool cta_on_other(const Cta& c, int train, int line, double& front, int& dir, double& v, double& len);      // the same on the two tracks of another line that is seen from the one driven (line.h, OTHER_RAIL): how far along that line
Placement cta_car_placement(const Cta& c, const RouteData& rd, int train, int car, int* type);
int cta_car_route(const Cta& c, int train, int car, double& s, int& dir);      // the line whose running track a car's middle is on (-1: none), where along it and which way it runs there
