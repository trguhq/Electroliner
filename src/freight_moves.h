// The freight trains' movements between a standing place in a yard and the main line (data/freight_moves_1950.json,
// tools/build_freight_moves.py, which writes src/gen/freight_moves.cpp). A move is one or more legs; a leg is run in one
// direction, and where the train reverses the next leg begins at the point where the last one ended, so the two overlap by
// the train's length. A leg begins with the train standing wholly on it (its trailing end on the leg's first point) and
// ends with its leading end on the leg's last point; every leg is long enough at both ends for a train of 300 m.
#pragma once

// A point of the track's centre line at the top of the rail (world metres); s: metres along the main line of the point of
// OUR line nearest it; on: 0 off both main tracks, 1 on the northbound main, 2 on the southbound main.
struct FreightMovePt { float x, y, z, s; unsigned char on; };
// Points in the order the train's LEADING end passes them; dir +1 locomotive leading, -1 backing (caboose leading).
struct FreightLeg { int first, n; signed char dir; };
struct FreightMove { const char* name; int firstLeg, nlegs; float length; };      // length: of all its legs together, m

extern const FreightMovePt FREIGHT_MOVE_PTS[];
extern const FreightLeg FREIGHT_LEGS[];
extern const FreightMove FREIGHT_MOVES[];
extern const int FREIGHT_NMOVE_PTS, FREIGHT_NLEGS, FREIGHT_NMOVES;
