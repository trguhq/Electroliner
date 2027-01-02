// The Chicago & North Western's freight trains, run by the computer on the C&NW's own tracks beside and across ours
// (src/cnw.cpp): EMD F7s of 1949-50 ahead of the cars of src/freight.h and one of the road's wooden way cars.
//
// The tracks are side tracks like any other (src/gen/branches.cpp), and the table does not say whose a track is: the
// courses the trains follow are worked out from it by tools/build_cnw_paths.py (src/gen/cnw_paths.cpp), each from one
// edge of the map to another, as runs of the table's own points. So the trains stand on the rails as they are drawn,
// wherever the tracks are laid; the courses are made anew whenever the side tracks are.
#pragma once
#include "gfx.h"
#include "route.h"
#include "train.h"
#include "freight_run.h"

// ---- the generated table ----
struct CnwRun { int from, to; };          // a run of BRANCH_RAILS' points, both taken; counting down where from is the greater
// A course: its runs; its line (0 the New Line, 1 the Skokie branch and the New Line beyond Valley, 2 the old main line
// by the lake); whether it runs out of Chicago; the course the other way; whether the two are one track; its length; and
// its first point, by which a table made for other tracks is known and left alone.
struct CnwCourse { int first, n; unsigned char line, out; short twin; unsigned char single; float len, x0, z0; };
// Track two courses have in common: from a0 to a1 along course c and from b0 to b1 along course d; same: they run it
// the same way. Two trains are not on it at once, but for one well behind another that goes the same way.
struct CnwZone { short c; float a0, a1; short d; float b0, b1; unsigned char same; };
extern const int CNW_RAILS_N;
extern const CnwRun CNW_RUNS[]; extern const CnwCourse CNW_COURSES[]; extern const int CNW_NCOURSES;
extern const CnwZone CNW_ZONES[]; extern const int CNW_NZONES;

// ---- the trains ----
const int CNW_MAX_TRAINS = 20, CNW_MAX_CARS = 128, CNW_MAX_COURSES = 32;
// s: its front, metres along its course (its rear end is off the map while s is less than its length, its front while s
// is more than the course's); v: m/s; top: the speed it makes; trip: which of the day's trains it is; held: standing or
// slowing for a train on our line where the two railroads cross on the level, or for one of its own road's
// first, shown: the vehicles of it that are on the map; wait: how long it has stood for one of its own road's trains
// made: a number of its own, which no other train has had (what is kept for a train is known by it)
struct CnwTrain { bool live, held; short course, first, shown; int trip, n, made; double s, v, top, len, wait; FreightCar cars[CNW_MAX_CARS]; };
// only: (the tools) no train comes on by the clock; only those put on with cnw_place run
struct Cnw { CnwTrain trains[CNW_MAX_TRAINS]; bool on, only; double lastClock; int day; };
const int CNW_LEG0 = 64;      // a course c is told to the streets' traffic as the leg CNW_LEG0 + c of a yard move (src/traffic.cpp)
// A train on our own line, for the places where the C&NW crosses it on the level: its front (metres along the line), the
// way it runs, its speed and its length. The C&NW's train waits for every one of them.
struct CnwOther { double s; int dir; double v, len; };
void cnw_reset(Cnw& c);
// day: the day of the year (a train's cars are drawn afresh each day; its times are the same every day)
void cnw_step(Cnw& c, double clock, int day, const CnwOther* others, int nothers);
int cnw_cars(const Cnw& c, int train);                    // how many vehicles of train k are on the map (0: none, or no such train)
// Vehicle i of those (0 the first of them on the map): where it stands, what it is, and (out) which vehicle of its train.
Placement cnw_car(const Cnw& c, int train, int i, int* kind, int* livery, int* which = nullptr);
bool cnw_ends(const Cnw& c, int train, V3* front, V3* rear);      // the two ends of what is on the map of train k
// ---- for the streets and the gates ----
// Where a line in plan from (ax, az) to (bx, bz), a piece of a street, crosses the track of a course: the course, how far
// along it, how far along the piece (0 to 1), the rail's height there, and how nearly the two run the same way (0 square
// across, 1 along). Returns how many (up to max). As fm_crossings (src/freight_move.h).
int cnw_crossings(double ax, double az, double bx, double bz, int* course, double* arc, double* along, double* y, double* cosine, int max);
void cnw_street(int course, double arc);                  // (src/traffic.cpp tells where a street with traffic crosses: the trains whistle for those)
// What each train holds of its course, and will within `seconds`: course, from, to (metres along it). Returns how many.
int cnw_holds(const Cnw& c, double seconds, int* course, double* from, double* to, int max);
// Where the courses pass within `reach` of p in plan and within 2 m of its height (a level crossing of our own line that
// the C&NW's track runs through beside ours): the course and how far along it, for each. Returns how many (up to max).
int cnw_passes(V3 p, double reach, int* course, double* arc, int max);
// Is a train on that place of that course, or will its front be within `seconds`?
bool cnw_on(const Cnw& c, int course, double arc, double seconds);
bool cnw_whistling(const Cnw& c, int train);              // sounding its horn for a street: two longs, a short and a long
// ---- for the tools ----
int cnw_courses();                                        // the courses in use (0: the table was made for other tracks)
double cnw_course_length(int course);
V3 cnw_course_point(int course, double arc);
int cnw_trips(); int cnw_unplaced();                      // the day's trains; and how many of them the plan found no room for (none, or there are more than a length of single track can take)
// trip i: its course, when its front comes onto the map (seconds after midnight), the speed it makes, and its vehicles on day `day`
int cnw_trip(int i, int day, int* course, double* enter, double* top, FreightCar* cars, int max, double* len);
// (tools) put train `slot` on a course with its front at arc, making `top`, as trip `trip` of the day: for pictures
void cnw_place(Cnw& c, int slot, int trip, int day, double arc);
int cnw_diamonds(int course, double* arc, double* s, int max);      // where a course crosses our line on the level
