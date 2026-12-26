// Farm buildings (src/gen/farms.cpp, made by tools/farmsteads.py from what the air photograph of 1951 shows): dairy barns, sheds and silos.
// The farmhouses are drawn as the scene's other houses are (buildings.cpp), the trees as its other trees (world.cpp).
#pragma once
#include "gfx.h"
enum { FARM_BARN, FARM_SHED, FARM_HOUSE, FARM_SILO, FARM_TREE };         // tools/farmsteads.py: the same order
struct FarmRec { float x, z, ex, ez, len, wid; unsigned char kind, seed; };      // its middle, the way its length lies, length (a tree: its height) and width; seed: the farm's
extern const FarmRec FARMS[]; extern const int NFARMS;
extern const float FARM_WHOLE[][3]; extern const int NFARM_WHOLE;        // farms whose buildings are all here (middle and reach)
// at: its middle at the level of its floor; low: the lowest ground under it, below that (negative)
void farm_building(MeshBuilder& mb, V3 at, const FarmRec& f, double low, bool close, bool snow);
// does one of the scene's buildings stand where one of these does, or within a farm that is here whole?
bool farm_clears(double x, double z, double reach);
