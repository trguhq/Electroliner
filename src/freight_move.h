// A freight train on the yards' tracks: out of its yard onto the main line before its run and off the main into its yard
// after it, over the moves laid for it (src/freight_moves.h, src/gen/freight_moves.cpp). After 0.2.82.
//
// A train on a move is placed by the leg it is on and how far its LEADING end has come along that leg from the leg's
// first point (the locomotive, or the caboose where a leg is backed over). A move is run at yard speed (10 mph: ASSUMED),
// with a stand where it reverses. The computer's freights run their moves by the clock (src/nsl.cpp); a freight the
// player drives runs them under the player's hand (src/sim.cpp).
#pragma once
#include "freight_run.h"
#include "freight_moves.h"

const double FM_SPEED = 4.47;            // 10 mph, on yard and interchange track and through their switches (ASSUMED)
const double FM_REVERSE_STAND = 40.0;    // standing between two legs while the switch is thrown and the train reversed, s (ASSUMED)

// The move by which a train leaves (in false) or enters (in true) the yard at a place of the freight jobs (the index of
// src/freight_run.cpp's POINTS), running dir along the line; -1 if there is none: it begins or ends on the main track.
int fm_for(int point, int dir, bool in);
int fm_legs(int move, int* first);                       // how many legs, and the first of them
int fm_leg_dir(int leg);                                 // +1 locomotive leading, -1 backed over
double fm_leg_length(int leg);
// The point of a leg `arc` metres along it (carried on straight beyond either end): the top of the rail there. s: the
// place along our line abreast of it; on: 0 off both main tracks, 1 on the northbound, 2 on the southbound.
V3 fm_point(int leg, double arc, double* s = nullptr, int* on = nullptr);
// A vehicle of a train of length len whose leading end is `arc` along the leg.
Placement fm_place(int leg, double arc, double len, const FreightCar& f);
// Where the leading end of a train of that length begins and ends on a leg of a move it runs (out of the yard, or into
// it): its rear on the leg's first point and its front on the last, but for a few metres kept clear of the end of a yard
// track and of the place on the main line the run begins or ends at.
void fm_leg_run(int move, int k, double len, bool in, double* a0, double* a1);
// The whole move by the clock: how long it takes, and where the train is t seconds after it begins (before: standing at
// the beginning; after: standing at the end). Returns false if the move has no legs.
double fm_duration(int move, double len, bool in);
bool fm_at(int move, double len, bool in, double t, int* leg, double* arc, double* v);
// The front of the train on the main line as the move ends (an outward one) or begins (an inward one), metres along the
// line; the stop of its run is there.
double fm_main_front(int move, double len, bool in, int dir);
// What a train on a leg holds of a main track (track 0 the northbound, 1 the southbound), and what its leading end will
// be on within `ahead` metres more of this leg: from s0 to s1 along the line.
bool fm_holds(int leg, double arc, double len, int track, double ahead, double* s0, double* s1);
// The same for all that is still to come of a move from where the train is (leg k of it, its leading end at arc).
bool fm_will_hold(int move, int k, double arc, double len, int track, double* s0, double* s1);
// Is p (in plan) within `reach` of the centre line of the track under a train on leg k of a move, its leading end at arc;
// or (onward) of any of the track the move has still to take it over?
bool fm_track_near(int move, int k, double arc, double len, bool onward, V3 p, double reach);
int fm_leg_of(int move, int leg);       // which leg of its move a leg of FREIGHT_LEGS is (0 the first)
// How long after a move begins (run by the clock, as fm_at has it) the train is off the last of a main track it takes;
// the whole move's time if it ends standing on that track; 0 if it never takes it.
double fm_done_with(int move, double len, bool in, int track);
// A move that reverses (its leg k is not its last): how far along leg k the leading end of a train of that length has to
// be before the train is clear of the switch the next leg takes, and may be stood and reversed. A train standing with its
// leading end at arc on leg k is, on the next leg, at fm_reversed(...).
double fm_reverse_from(int move, int k, double len);
double fm_reversed(int move, int k, double arc, double len);
// Where a line in plan from (ax, az) to (bx, bz), a piece of a street, crosses the track of any leg off the main line:
// the leg (of FREIGHT_LEGS), how far along it, how far along the piece (0 to 1), the rail's height there, and how nearly
// the two run the same way (0 square across, 1 along). Returns how many (up to max).
int fm_crossings(double ax, double az, double bx, double bz, int* leg, double* arc, double* along, double* y, double* cosine, int max);
// How far the leading end has still to go to the end of the move, from arc on its leg k (each later leg run in full).
double fm_remaining(int move, int k, double arc, double len, bool in);
