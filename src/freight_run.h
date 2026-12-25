// The North Shore Line's freight trains as the computer runs them (src/freight_run.cpp): their jobs' times, which the
// trains of the public timetable are run with (src/nsl.cpp), and each train as it is made up for this run of the simulator.
#pragma once
#include "nsl.h"

// A vehicle of a freight train: its kind and paint (src/freight.h), whether it rides B end first, how far its middle is
// behind the front of the train, and the distance between its truck centres.
struct FreightCar { unsigned char kind, livery, turned; float mid, truckC; };
const int FREIGHT_RUN_MAX_CARS = 44;

int freight_run_count();                 // the runs of the freight timetable
int freight_run_stops();                 // all their stops together
// The runs written out as trains of the timetable (kind 4; `first` counted on from firstStop) and their stops; beside each
// stop, how long before its leaving time the train is to be standing there, seconds.
void freight_run_fill(TtTrain* trains, TtStop* stops, float* stand, int firstStop);
void freight_run_seed(unsigned seed);    // which cars each train has this time (the standing cars' seed: sim_freight_seed)
unsigned freight_run_seed_now();
// The move over the yard's tracks a run begins with (in false: out of its yard onto the main line) or ends with (in true),
// in FREIGHT_MOVES (src/freight_move.h); -1 where it has none (Zion, Kenosha: it begins or ends on the main track).
int freight_run_move(int run, bool in);
const FreightCar* freight_run_cars(int run, int* n);      // the train of a run, from its front
double freight_run_length(int run);
void freight_run_perf(int run, double* accel, double* top);      // how it gets up speed from a stand, m/s2, and the most it runs at, m/s
bool freight_run_takes(int run, double from, double to);         // it takes the passing track that lies between those places along the line
const char* freight_run_name(int run);

// ---- a freight driven by the player (src/sim.cpp) ----
// The whole train's mass, kg, and its locomotives' share of it (ASSUMED weights: src/freight_run.cpp).
double freight_run_mass(int run, double* locos);
// The places a freight is put on the line and taken off, and where the Racine turn stands at Kenosha: by name, and
// where the FRONT of the player's train stands there, metres along the line (the same place whichever way it runs). In
// order along the line. They join the stations in the list of places a freight's run may begin and end.
int freight_points();
double freight_point_s(int i);
const char* freight_point_name(int i);
// A run as the player drives it: its stops in order (the stands in passing tracks left out: those are taken on the
// dispatcher's order when a better train is close behind), each the point it is at and the time, seconds after midnight
// (when it leaves; for the last, when it is due: in its yard, where its run ends in one). Returns how many.
int freight_run_calls(int run, int* point, int* time, int max);
int freight_run_no(int run);
int freight_run_dir(int run);
int freight_run_days(int run);

