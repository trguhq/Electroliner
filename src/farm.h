// Farm buildings (src/gen/farms.cpp, made by tools/farmsteads.py from what the period air photographs show): dairy barns, sheds and silos.
// The farmhouses are drawn as the scene's other houses are (buildings.cpp), but for the country estates' (17.5 m long and more: farm_building has them);
// the trees as its other trees (world.cpp).
#pragma once
#include "gfx.h"
enum { FARM_BARN, FARM_SHED, FARM_HOUSE, FARM_SILO, FARM_TREE, FARM_GLASS };         // tools/farmsteads.py: the same order (GLASS: one bay of a florist's glasshouses)
struct FarmRec { float x, z; short way; unsigned char len, wid, kind, seed; };     // as kept, from the north down: its middle, the way its length lies (hundredths of a degree from east towards south), length (a tree: its height) and width in quarters of a metre; seed: the farm's
struct Farm { double x, z, ex, ez, len, wid; int kind, seed; };                    // the same as used: metres, and the way as a direction
extern const FarmRec FARMS[]; extern const int NFARMS;
Farm farm_at(int i);
int farms_from(double z);                                                // the first of them that lies at z or beyond
extern const float FARM_WHOLE[][3]; extern const int NFARM_WHOLE;        // farms whose buildings are all here (middle and reach)
// One bay of a florist's glasshouses as it stands among the others of its range. Where another bay stands beside it or goes on from its end the two share a
// line, halfway between what the record gives each: so there is neither gap nor overlap between them, and each finds by itself where it needs a wall.
struct GlassBay {
    double l0, l1, w0, w1;             // its ends and its sides: metres from its middle along it and across it
    double on[2][4][2]; int non[2];    // the stretches of its left and its right side that another bay stands on, in order along it ...
    bool mine[2][4];                   // ... and whether the gutter they share there is this one's to carry (the first in the table has it)
    bool end[2];                       // its ends that another bay goes on from
    double h[4];                       // the level it stands at, at its corners (l0 w0, l1 w0, l1 w1, l0 w1): its floor and its roof follow it, so that a range runs on from bay to bay
    double foot;                       // how far down its walls go to be in the ground all round it (negative)
};
struct RouteData;
GlassBay glass_bay(const RouteData& rd, int i);
bool glass_holds(double x, double z, double in);                  // is this place inside a glasshouse, more than `in` metres from its walls?
void farm_glasshouse(MeshBuilder& mb, V3 at, const Farm& f, const GlassBay& b, bool close);      // at: its middle, at the level the heights h are counted from
// at: its middle at the level of its floor; low: the lowest ground under it, below that (negative)
void farm_building(MeshBuilder& mb, V3 at, const Farm& f, double low, bool close, bool snow);
// does one of the scene's buildings stand where one of these does, or within a farm that is here whole?
bool farm_clears(double x, double z, double reach);
