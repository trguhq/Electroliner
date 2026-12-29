// Freight cars of about 1950, as they stood in the North Shore Line's yards and on its sidings and rode in its freight
// trains (src/freight.cpp). Each kind in several roads' paint, each in four forms by the distance it is seen from.
#pragma once
#include "gfx.h"

// (the last four are not cars: the North Shore's freight locomotives, kept with the cars so that they stand and are drawn as
// they are: 459 and 458 from the Oregon Electric, the trolley-battery pair 455 and 456, and the steeple cabs 452-454 and 457)
// (and three of the Chicago & North Western's, which run in its own trains on its own tracks, src/cnw.h: the F7A and F7B diesels
// of 1949-50, whose paints are the numbers of their sets, and one of the road's wooden way cars)
enum { FR_BOX, FR_AUTO, FR_REEFER, FR_HOPPER, FR_GONDOLA, FR_TANK, FR_FLAT, FR_CABOOSE, FR_LOCO_459, FR_LOCO_458, FR_LOCO_455, FR_LOCO_PUP, FR_F7A, FR_F7B, FR_CNW_CABOOSE, FR_KINDS };
// close: everything, with the small stencilling; near: the car in full with its number (and, of the few roads that are
// gone with nobody holding their names, its owner's initials); mid: its main shapes; far: a block of its colour on two trucks
enum { FR_CLOSE, FR_NEAR, FR_MID, FR_FAR, FR_LODS };
const int FR_MAX_LIVERIES = 12;

const char* freight_kind_name(int kind);
double freight_length(int kind);                 // over the couplers' pulling faces, m
double freight_truck_centres(int kind);
int freight_liveries(int kind);
const char* freight_livery_name(int kind, int livery);
// The car about its middle: x to its right, y up from the top of the rail, -z the way its A end faces (the hand brake is
// on the B end, at +z).
void freight_build(MeshBuilder& mb, int kind, int livery, int lod);
// What is seen through the windows of a caboose or a locomotive's cab (drawn as a coach's inside is); nothing for the
// other kinds, which freight_seen_into() says are not seen into.
void freight_build_inside(MeshBuilder& mb, int kind, int livery);
bool freight_seen_into(int kind);
bool freight_is_loco(int kind);                  // a locomotive (the others are cars and cabooses)
// A locomotive as it runs in a train: the pole it is running on left out, for the simulator to draw raised to the wire.
// freight_pole: that pole's base and the hook it rests on in the locomotive's own coordinates, and how far the base is
// behind the locomotive's middle (false: the kind has none). freight_headlamp: the headlight of its leading (A) end.
// freight_build_glow: what its lamps show after dark (a locomotive's headlight ahead, a caboose's red markers behind);
// false for a kind that carries none.
void freight_build_working(MeshBuilder& mb, int kind, int livery, int lod);
bool freight_pole(int kind, V3& base, V3& rest, double& behindMid);
bool freight_headlamp(int kind, V3& lamp);
bool freight_build_glow(MeshBuilder& mb, int kind);
// where the eye is at the right-hand front window of a locomotive's cab, or at the caboose's cupola window (false: the kind has neither)
bool freight_cab_eye(int kind, V3& eye);
