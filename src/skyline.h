// Landmarks seen from far off: the tall buildings of Chicago's skyline about 1950, each
// as a stack of simple tiers (src/gen/skyline.cpp, made by tools/build_skyline.py from
// data/skyline.json).
#pragma once
#include "gfx.h"
enum { TIER_BOX, TIER_OCTAGON, TIER_CYLINDER, TIER_PYRAMID, TIER_SPIRE, TIER_DOME, TIER_BALLPARK, TIER_DEPOT, TIER_TERMINAL, TIER_GASHOLDER };     // ballpark: Wrigley Field, src/wrigley.cpp; depot: a North Shore Line station building, src/depot.cpp; terminal: its Milwaukee head house, the same; gasholder: src/gasholder.cpp
struct SkyTier {
    float x, z;             // centre: metres east and south of the route's origin
    float y0, y1;           // above the ground
    float ew, ns;           // plan size east-west and north-south (for a pyramid or spire, at its base)
    int shape, building;
    u8 wall[3];
    u8 lit;                 // 1: floodlit or a beacon after dark
};
extern const SkyTier SKYLINE[];
extern const int NSKYLINE;
extern const unsigned short SKYLINE_SRC[];    // per building: what it rests on, the scene's SRC_* tags (scene.h)
extern const int NSKYLINE_SRC;
const double SKYLINE_GROUND = 180.6;    // m; the level of the Loop's streets
const int SKYLINE_MAX = 256;
int skyline_count();                 // buildings
V3 skyline_position(int building);   // where one stands, at street level
Mesh skyline_build(V3 anchor, bool close = false, int building = -1, double sink = 0, V3 toTrack = V3{0, 0, 0});    // toTrack: for a depot, from its centre to the near platform's outer edge    // close: the model for when they stand near (every storey's windows, a street front, cornices)
V3 skyline_centre();
bool skyline_ballpark(int building);   // Wrigley Field: a model of its own, on its own ground (sim.cpp sets its level)
void wrigley_model(MeshBuilder& mb, V3 anchor, bool close);     // src/wrigley.cpp; anchor at the park's centre, on its ground
// A depot's particulars: which way its veranda faces (a unit vector, x east and z south), how deep it is, its roof's colour, its name board
struct SkyDepot { int building, fx, fz; float veranda; u8 roof[3]; const char* board; };
extern const SkyDepot SKYLINE_DEPOT[];
extern const int NSKYLINE_DEPOT;
const SkyDepot* skyline_depot(int building);                 // null if it is not a depot
bool skyline_depot_near(double x, double z, double r);       // a depot stands within r of (x, z): that station has a building of its own
// src/depot.cpp: c the tier's centre on its ground (relative to the mesh's anchor); foot how far its plinth goes down
void depot_model(MeshBuilder& mb, const SkyTier& t, const SkyDepot& d, V3 c, bool close, V3 toTrack, double foot);
// src/gasholder.cpp: a column-guided telescoping gas holder, c its centre on its ground; seed says how far up its lifts stand
void gasholder_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot, int seed);
// src/depot.cpp: the Milwaukee terminal's head house, c its centre on its ground
void terminal_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot);
