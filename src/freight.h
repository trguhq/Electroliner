// Freight cars of about 1950, as they stood in the North Shore Line's yards and on its sidings and rode in its freight
// trains (src/freight.cpp). Each kind in several roads' paint, each in four forms by the distance it is seen from.
#pragma once
#include "gfx.h"

// (the last is not a car: the North Shore's freight locomotive 459, kept with the cars so that it stands and is drawn as they are)
enum { FR_BOX, FR_AUTO, FR_REEFER, FR_HOPPER, FR_GONDOLA, FR_TANK, FR_FLAT, FR_CABOOSE, FR_LOCO_459, FR_KINDS };
// close: everything, with the small stencilling; near: the car in full with its reporting marks and herald; mid: its
// main shapes; far: a block of its colour on two trucks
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
