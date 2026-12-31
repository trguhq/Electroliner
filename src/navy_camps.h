// The navy's recruit training camps at Great Lakes, Illinois, west of the line from 41.1 to 42.6 miles, as they stood in 1950 (src/gen/navy_camps.cpp,
// made by tools/navy_camps.py from data/navy_camps.json). Drawn section by section with the scene's buildings (world.cpp), each on its own ground.
#pragma once
#include "gfx.h"
enum { CAMP_BARRACKS, CAMP_MESS, CAMP_DISPENSARY, CAMP_GABLE, CAMP_DRILL, CAMP_HALL, CAMP_BOILER, CAMP_ARCH, CAMP_SHED, CAMP_STORE, CAMP_VENTS, CAMP_RING, CAMP_FLAT, CAMP_GATE };      // tools/navy_camps.py: the same order
struct CampRec { float x, z; short hp, hq; unsigned char kind, turn, n; int first; };        // its middle; half its length along p and q (tenths of a metre); turn 0: p runs north along the track and q east towards it, 1: p east and q north; its n measures from CAMP_DIMS[first]
extern const CampRec CAMPS[]; extern const int NCAMPS;
extern const short CAMP_DIMS[];                                          // tenths of a metre from its middle, by kind: see each in navy_camps.cpp
extern const float CAMP_TREES[][3]; extern const int NCAMP_TREES;         // the camps' trees off the photograph, from the north down: their places and the reach of their crowns
extern const float CAMP_FENCE[][4]; extern const int NCAMP_FENCE;         // the fence round them, straight piece by piece (x, z to x, z), the camp on the left of the way from the one end to the other
int camps_from(double z);                                                // the first of them (from the north down) that lies at z or beyond
void camp_axes(int turn, V3& p, V3& q);
// at: its middle at the level of the ground its floor is laid to; low: the lowest ground under it, below that (negative);
// detail: 0 far off, 1 in full, 2 in full with its window frames (those next to the track)
void camp_building(MeshBuilder& mb, V3 at, const CampRec& r, int i, double low, int detail, bool snow);
void camp_smoke(V3 c, const CampRec& r);                                  // a boiler house's stacks told to the smoke (smoke.h, while its notes are taken)
void camp_fence(MeshBuilder& mb, V3 p, V3 q, bool detail);               // a bay of the fence, from the ground at p to the ground at q, with the post at p
