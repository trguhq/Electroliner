// Other North Shore Line trains: the standard steel cars of 1928-30 (coaches 737-776, car
// 420, a dining car), and the other Electroliners, run by the computer to the public timetable
// on the Electroliner's own two tracks while the player keeps a schedule.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "train.h"
#include "line.h"

const int NSL_MAX_TRAINS = 40, NSL_MAX_CARS = 6, NSL_TYPES = 6;      // 0-3 coaches (four numbers), 4 car 420, 5 a dining car
// the timetable: where the middle of a train stands at each stop of a run and when it leaves (seconds after midnight, going on past 86400)
struct TtStop { float s; int t; };
struct TtTrain { short no; unsigned char kind, days, season; signed char dir; int first, n; unsigned char way = 0; };     // way: the line it runs on (line.h), from whose start its stops are measured. kind 0 limited, 1 express, 2 local, 3 Electroliner (4: a freight, of no public timetable: src/freight_run.cpp); days: bit 0 Sunday .. bit 6 Saturday; season 1 daylight time only, 2 standard time only
extern const TtStop* TT_STOPS; extern const TtTrain* TT_TRAINS; extern int TT_NTRAINS;      // one, whichever line is in use (src/line.cpp, one_timetable)
extern const TtStop TT_STOPS_MAIN[]; extern const TtTrain TT_TRAINS_MAIN[]; extern const int TT_NTRAINS_MAIN;
struct NslTrain { bool live, electro; int way, dir, cars, kind, lead, no; double s, v; bool aside, clear; bool wait; int tt; double vr, stop; double lift, liftMost; int freight; int move, leg, yard; double arc; bool ended; double clk; };      // way: the line it runs on (TtTrain::way), whichever is driven: s is along that line, and it is placed on that line's track. move, leg, yard, arc: a freight on the yards' tracks (below); ended: standing at the last place of its run. lift: the factor the restrictions are raised by on the run it is making, to keep its time (1: none; src/limits.h, TimeKept), and liftMost the figure none is raised above, m/s      // s: its front; aside: on the passing track wherever there is one beside it; clear: standing in one, off the main track      // wait: slowed or standing for a train of the CTA's; tt: which run of the timetable; vr: the speed it is making along the track (v is 12 or 0: moving or not); stop: how far ahead its front will next stand by its timetable (0: it is standing; a big number: not known)
struct Nsl {
    Mesh car[NSL_TYPES], inside[NSL_TYPES];
    Mesh pole;                       // a trolley pole, raised by the simulation onto the wire
    Mesh glow[2];                    // headlight ahead, markers behind
    NslTrain trains[NSL_MAX_TRAINS];
    int playerNo;                    // the timetable train the player is driving: not run by the computer as well
    bool on;
    // The CTA's trains on the track ahead (set by the sim: cta_ahead, src/cta.h): how far a train on the line's own track,
    // its front at s and running dir, may still go before it must be at a stand for one of them (with its length and
    // speed given, not across a junction of theirs); a big number if none is in its way within `look` metres. Asked only
    // south of `reach`, as far as the CTA's trains come on its line (way: which that is). Null: no one asks.
    double (*room)(int way, int dir, double s, double len, double v, double look); double reach[LINE_COUNT];
    bool (*free)(int way, int dir, double s, double len);       // may a train come out on its track with its front at s (cta_free)
};
double nsl_late(const Nsl& c, int train);                // how late train `train` is running by its timetable, seconds: for what it has been held by (the player's train, a CTA train, a passing track)
double nsl_timetable_front(int i, double t, int cars, bool old, double* speed);      // (tools) where the front of train i of the timetable is at a time by its own clock and the speed it is making: as it runs now, or (old) as up to 0.2.64
double nsl_slip(int i, int j, int cars);
// (tools) The run of train i of the timetable from its stop j, with that many cars: the factor its restrictions are raised by
// to keep its time (1: none) and the most it makes on the run, m/s. The lowest figure under the whole of a train as it
// stands, as its run has it (raised by that factor where it is), m/s. nsl_refit: every train's times worked out afresh
// (after LIMITS_POSTED or LIMITS_FREE is changed).
double nsl_run_lift(int i, int j, int cars, double* top);
double nsl_train_limit(const Nsl& c, int train);
void nsl_refit();      // (tools) how late train i of the timetable leaves its stop j for the speed restrictions alone, with that many cars
void nsl_init(Nsl& c);
void nsl_reset(Nsl& c, double clock, int weekday, bool dst, bool on);
void nsl_step(Nsl& c, double clock, int weekday, bool dst);
// the player's train, which the others keep behind: front, direction, length (0: none to keep clear of)
void nsl_player(Nsl& c, double front, int dir, double len, double v = 0, bool electroliner = true, bool freight = false);      // freight: the player drives a freight train, the lowest class
// An order to the player's train, when it is the inferior one and a better train is coming up
// behind: stage 1 take the passing track ahead (dist: metres to its switch), 2 in the clear there:
// wait, 3 the other train has gone by: proceed; 0 none. no: the train to be let by.
int nsl_order(double* dist, int* no);
// the passing tracks (from, to along the line), and whether the signal at the leaving end of one is at stop
int nsl_sidings(const double (**list)[2]);
int nsl_siding_side(int k);                          // +1 east of the northbound main, -1 west of the southbound
int nsl_siding_ends(int k);                          // the ends joined to the main: 1 south, 2 north, 3 both
double nsl_siding_turn(int k);                       // the length over which it draws out from the main at a joined end
double nsl_siding_lat(const RouteData& rd, double s, int side);      // where a passing track of that side lies at s, metres right of our track; TRACK_ABSENT if none
bool nsl_siding_held(int k);
void nsl_siding_block(double s);                      // the passing track about s has cars standing on it: no computer-run train is put into it (s < 0: none has)
bool nsl_siding_waiting(const Nsl& c, int k);       // a computer-run train stands in passing track k, waiting for the player's to go by
int nsl_car_count(const Nsl& c, int train);              // 0 for an Electroliner, which the simulator draws itself, and for a freight
// A freight train (kind 4: src/freight_run.cpp; NslTrain.freight is its run, counted from 1): how many vehicles it has (0:
// not a freight), and each of them, from the front: where it is, its kind and paint (src/freight.h), and its middle along the line.
int nsl_freight(const Nsl& c, int train);
Placement nsl_freight_car(const Nsl& c, int train, int car, int* kind, int* livery, double* mid);
// A freight on the yards' tracks (after 0.2.82: src/freight_move.h), between where it stands in its yard and the main line.
// NslTrain.move is its move, counted from 1 (0: on the main line, as every other train is); .leg the leg of FREIGHT_LEGS
// it is on, counted from 1; .arc how far along that leg its leading end is; .yard 1 standing in the yard before its run,
// 2 on its way out, 3 on its way in, 4 standing in the yard after. nsl_train does not give such a train (its s is only
// the place along the line abreast of its leading end). What is asked of it instead:
bool nsl_on_move(const Nsl& c, int k, V3* middle, double* v);      // is train k on a move; the middle of it, and the speed it is making
// is any of it within `reach` of p in plan, or (on the move) will its leading end be within `seconds`
bool nsl_move_near(const Nsl& c, int k, V3 p, double reach, double seconds);
// what it is on of the main line's two tracks, and will be within `seconds`: up to two stretches (from, to along the line)
int nsl_move_holds(const Nsl& c, int k, double seconds, double (*spans)[2]);
// The player's freight on a move (move and leg counted from 1 as above; move 0: it is on the main line), its leading end
// at arc and its length: the computer's freights wait for it in the yard as they do for one another.
void nsl_player_move(int move, int leg, double arc, double len);
// May the player's freight begin a move (as the computer's own are asked: no train on a stretch of main track the move
// takes, or due there before the move is done with it; the yard's track free)? no: a train it is to wait for, if one is known.
bool nsl_move_ok(const Nsl& c, const RouteData& rd, int move, double len, bool in, int dir, double clock, int weekday, bool dst, int* no);
double nsl_length(const Nsl& c, int train);
bool nsl_electroliner(const Nsl& c, int train, double* frontS, int* dir);
Placement nsl_car_placement(const Nsl& c, int train, int car, int* type);
// is there one of these trains on line `line`'s track of direction dir with any part between s0 and s1?
bool nsl_occupies(const Nsl& c, int line, int dir, double s0, double s1);
// a train of these cars driven by the player: car `car` (0 leading) of one whose front is at frontS, and which of the car meshes it is
const double NSL_CAR_L = 16.85, NSL_CAR_GAP = 0.60, NSL_TRUCK_C = 9.96;
Placement nsl_place_car(const RouteData& rd, double frontS, int dir, int car, int cars, int* type);
// a freight train driven by the player: vehicle `car` (0 leading) of the train of freight run `run` (src/freight_run.h), its front at frontS
Placement nsl_place_freight(const RouteData& rd, double frontS, int dir, int run, int car, int* kind, int* livery, double* mid);
const double NSL_POLE_LEN = 4.38;    // ASSUMED, from the drawings' roof plan
bool nsl_pole(int type, V3& base, V3& rest, double& behindMid);
V3 nsl_headlamp();                      // a leading car's headlight, in the car's own coordinates (its light goes out along -z)
// The inside of a car of type `type` as it is built, not yet a mesh (the simulator cuts the motorman's end off it for the cab
// light: src/sim.cpp): added to `in`, which is to be empty. Returns where the bulkhead behind the leading platform stands, in
// the car's own coordinates (z; the car's front is at -z).
double nsl_inside_builder(int type, MeshBuilder& in);
double nsl_car_mid(const NslTrain& t, int car);
double nsl_car_mid_at(double frontS, int dir, int car);
bool nsl_train(const Nsl& c, int k, double& front, int& dir, double& v, double& len, int line = -1);     // where train k is on the track of a line (-1: the one in use), if it is out and any of it is there
