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
const FreightCar* freight_run_cars(int run, int* n);      // the train of a run, from its front
double freight_run_length(int run);
void freight_run_perf(int run, double* accel, double* top);      // how it gets up speed from a stand, m/s2, and the most it runs at, m/s
bool freight_run_takes(int run, double from, double to);         // it takes the passing track that lies between those places along the line
const char* freight_run_name(int run);
