// Landmarks seen from far off: the tall buildings of Chicago's skyline about 1950, each
// as a stack of simple tiers (src/gen/skyline.cpp, made by tools/build_skyline.py from
// data/skyline.json).
#pragma once
#include "gfx.h"
enum { TIER_BOX, TIER_OCTAGON, TIER_CYLINDER, TIER_PYRAMID, TIER_SPIRE, TIER_DOME, TIER_BALLPARK };     // ballpark: Wrigley Field, src/wrigley.cpp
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
Mesh skyline_build(V3 anchor, bool close = false, int building = -1);    // close: the model for when they stand near (every storey's windows, a street front, cornices)
V3 skyline_centre();
bool skyline_ballpark(int building);   // Wrigley Field: a model of its own, on its own ground (sim.cpp sets its level)
void wrigley_model(MeshBuilder& mb, V3 anchor, bool close);     // src/wrigley.cpp; anchor at the park's centre, on its ground
