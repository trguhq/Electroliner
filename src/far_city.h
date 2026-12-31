// The city beyond the two bends of the 'L' at North Avenue and at Halsted Street (8.1 to 9.1 mi): what a train there looks straight out over, past the reach that buildings have beside the line
// everywhere else (tools/view_ground.py has the ground, tools/far_city.py writes the table; the owner, 31 December 2026: "fill in into the distance a bit so they dont see off the edge of the
// buildings heading north"). It belongs to no section of the line. It goes by the tiles of the wide ground (world.h: 400 m square), and src/world.cpp builds a tile's as the train comes near.
// The same for every line: they run as one there.
#pragma once
#include "scene.h"
// a tile of it: which one (column and row of World::tiles); its buildings, the first of them and how many stand in each quarter (north-west, north-east, south-west, south-east); its streets; its trees
struct FarCell { int ti, tj, bld, nb[4], road, nroad, tree, ntree; };
const int FAR_RAILROAD = 6;          // (SceneRoad::kind, among its streets: the ground of a railroad)
// the level of the ground there, which the route's wide grid does not hold: a square net from (x0, z0), decimetres above the datum
struct FarGround { double x0, z0, step; int nx, nz; const short* level; };
struct FarCity { int ncells; const FarCell* cells; const SceneBuilding* blds; const float* bpts; const SceneRoad* roads; const float* rpts; const SceneTree* trees; FarGround ground; };
extern const FarCity* FAR_CITY;      // src/gen/far_city.cpp (null: there is none)
// the ground's level at a place there, metres above the datum (false: not on that net)
bool far_ground_at(double x, double z, double& level);
