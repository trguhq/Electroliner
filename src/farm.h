// Farm buildings (src/gen/farms.cpp, made by tools/farmsteads.py from what the period air photographs show): dairy barns, sheds and silos.
// The farmhouses are drawn as the scene's other houses are (buildings.cpp), but for the country estates' (17.5 m long and more: farm_building has them);
// the trees as its other trees (world.cpp).
#pragma once
#include "gfx.h"
enum { FARM_BARN, FARM_SHED, FARM_HOUSE, FARM_SILO, FARM_TREE, FARM_GLASS };         // tools/farmsteads.py: the same order (GLASS: one bay of a florist's glasshouses; its seed says which of its sides has another bay on it, 1 left, 2 right)
struct FarmRec { float x, z; short way; unsigned char len, wid, kind, seed; };     // as kept, from the north down: its middle, the way its length lies (hundredths of a degree from east towards south), length (a tree: its height) and width in quarters of a metre; seed: the farm's
struct Farm { double x, z, ex, ez, len, wid; int kind, seed; };                    // the same as used: metres, and the way as a direction
extern const FarmRec FARMS[]; extern const int NFARMS;
Farm farm_at(int i);
int farms_from(double z);                                                // the first of them that lies at z or beyond
extern const float FARM_WHOLE[][3]; extern const int NFARM_WHOLE;        // farms whose buildings are all here (middle and reach)
// at: its middle at the level of its floor; low: the lowest ground under it, below that (negative)
void farm_building(MeshBuilder& mb, V3 at, const Farm& f, double low, bool close, bool snow);
// does one of the scene's buildings stand where one of these does, or within a farm that is here whole?
bool farm_clears(double x, double z, double reach);
