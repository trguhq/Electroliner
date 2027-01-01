// Speed restrictions on every track that carries a service, and the running of a computer-run train that keeps them
// (after 0.2.64).
//
// The player's train is shown the restrictions of the line's own running tracks (ZONES, SPOTS and the curve rule in
// src/sim.cpp). The trains the computer runs keep those wherever they are on the line's own tracks, and besides them the
// rows of RESTRICTIONS below: the other lines' general figures, the junctions, crossovers and crossings their courses
// pass through, the drawbridges, the pockets and stub terminals where they turn. A restriction binds the whole train:
// a train brakes ahead at its service rate so as to be at or under the figure when its front reaches the place, and
// holds it until its last car is clear.
#pragma once
#include "route.h"

enum { LIM_NSL = 0, LIM_CTA = 1 };         // whose figure on the line's own tracks: a North Shore train's, or 'L' cars'
const double LIM_NONE = 1e9;
const double MPH = 0.44704;
extern bool LIMITS_FREE;                   // tools: the line's own tracks taken as free of every restriction (what a timetable asks of the cars alone)
extern bool LIMITS_OLD;                    // tools: the computer-run trains run as up to 0.2.64, slowing only as they then did (the audit's "before")

// (src/sim.cpp) What the player's train of that class is shown on the line's own running track at s, running dir: m/s.
double sim_line_limit(double s, int dir, int cls);
double sim_line_limit(const RouteData& rd, double s, int dir, int cls);      // ... on the track of the line that is asked about (line.h, LineAs): the one driven, or another

// One restriction: whose trains it binds, where, the figure, and on what authority.
//   line: a part of the name of the service or course it binds ("Lake Street", "Ravenswood", "Shore Line"...), or "*"
//     for every computer-run train that passes.
//   The place is a box on the map (its south-west and north-east corners, degrees). A box of zeros: the whole of that
//     line's own track, its general figure.
//   own: it holds on the driven line's own running tracks too. Otherwise only where the train is off them: there the
//     line's own table (src/sim.cpp) is the rule, and the player's train is shown the same.
struct Restriction { const char* line; const char* place; double lat0, lon0, lat1, lon1; float mph; bool own; const char* source; };
extern const Restriction RESTRICTIONS[]; extern const int NRESTRICTIONS;

// The runs on which a North Shore train of the timetable keeps its time though it cannot at the restrictions (the
// owner's choice, 22 December 2026): from stop to stop, both stops between a and b (metres beyond Howard Street). There
// the restrictions are raised for that run by the smallest common factor that lets it be made in its time, no figure
// being taken above `mph` (src/nsl.cpp). Every other train keeps the restrictions as they stand, and so do these trains
// everywhere else; the player's train is shown what it was.
struct TimeKept { double a, b; float mph; const char* why; };
extern const TimeKept TIME_KEPT[]; extern const int NTIME_KEPT;
double limit_time_kept(double s0, double s1);      // the most any figure is raised to on a run between stops at s0 and s1, m/s; 0 if it is not such a run
extern bool LIMITS_POSTED;                 // tools: those trains held to the posted figures there too (the fit's "before")

// The curve rule, the one the player's train is shown (src/sim.cpp): from the track's direction 30 m back and 30 m on
// (unit vectors; their difference in plan), what gives about 1.3 m/s2 sideways, in steps of 5 mph, never under 10, and
// nothing for a curve good for more than 55 mph. m/s, or LIM_NONE.
double limit_curve(double dx, double dz);
// The rows of the table that bind a train of `line` at a place in the world: m/s, or LIM_NONE. own: the place is on one
// of the driven line's own running tracks.
double limit_place(const char* line, double x, double z, bool own);
// A general figure by its line and place names (a row with no box): m/s, or LIM_NONE if there is no such row.
double limit_named(const char* line, const char* place);
// The line's own running track of direction dir at s, for a computer-run train of that class: what the player's train
// is shown there, and every row for all trains ("*") that holds on the line's own tracks. m/s. Kept by the 5 m.
double limit_line(const RouteData& rd, double s, int dir, int cls);
double limit_line_over(const RouteData& rd, double a, double b, int dir, int cls);       // the lowest between two places
// What a driver is shown on that track with the train's front at `front`, `len` long, running dir, its own top speed `top`: the figure in force
// under the whole train (LIM_NONE: none), and the nearest lower one ahead within 2 km (0: none) with the distance to where it begins.
void limit_line_ahead(const RouteData& rd, double front, double len, int dir, int cls, double top, double& now, double& next, double& dist);
// What a train on that track may make now: its front at `front`, `len` long, running dir at v. The lowest figure under
// the whole train, and for each lower one ahead no more than lets it brake to it at `brake` by the time its front is there.
double limit_line_cap(const RouteData& rd, double front, double len, int dir, double v, int cls, double brake, double dt);

// How a train gets up speed: `accel` from a stand to `base`, falling away from there as the motors' effort does (about as
// the square of the speed, src/train.cpp) to nothing at `balance`; and its service braking.
struct Perf { double accel, base, balance, brake; };
double perf_accel(const Perf& p, double v);
// A run from a stand to a stand (or past either end at speed: v0, v1 >= LIM_NONE) over n places ds apart, cap[k] the most
// the train may make with its reference point at place k (the whole train reckoned in). It gets up speed as `pf` has
// it, runs at no more than a level speed chosen to fill `target` seconds (never above `top`; if the time cannot be
// kept, at `top` and late), and brakes at pf.brake for every lower figure ahead and for the stop. v[k], t[k]: its speed
// and the time at each place.
struct RunProfile { int n; double ds, total; float* v; float* t; };
void run_settle(float* cap, int n, int w, float* scratch);      // a rise in cap that lasts under w places is left out (the lower figure held between two restrictions close together)
double run_least(const float* cap, int n, double ds, const Perf& pf, double top, double v0, double v1, float* scratch);      // the least time the run can take
void run_make(RunProfile& rp, const float* cap, int n, double ds, const Perf& pf, double top, double v0, double v1, double target);
void run_free(RunProfile& rp);
double run_at(const RunProfile& rp, double tau, double* speed);      // how far it has run after tau seconds
double run_when(const RunProfile& rp, double dist);                  // when it is that far along
