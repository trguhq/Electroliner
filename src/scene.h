// What stands beside the track: roads, buildings and grade crossings, generated
// from map data by tools/build_scene.py. Everything is grouped by track section.
#pragma once
#include "base.h"

enum { ROAD_BRIDGE = 1, ROAD_TUNNEL = 2 };
struct SceneRoad { int first, n; float width; unsigned char kind, flags; };      // kind 0 primary .. 3 residential
enum { B_HOUSE, B_FLAT, B_APARTMENT, B_STORE, B_INDUSTRIAL, B_GARAGE, B_CIVIC };
enum { M_MASONRY, M_FRAME, M_STUCCO };
// confidence 1-5: how sure we are this stands for a real building of about 1950
// (5 is kept for buildings modelled by hand from photographs or drawings)
struct SceneBuilding { int first, n; unsigned char type, levels, material, confidence; unsigned short year, seed; };
struct SceneTree { float x, z; unsigned char size, seed; };                     // size: height in half metres
struct SceneCrossing { double s; float ux, uz, width; const char* name; };
struct SceneData {
    int nsec;
    const int* roadSec; const SceneRoad* roads; const float* rpts;         // roadSec[nsec + 1]: first road of each section
    const int* bldSec; const SceneBuilding* blds; const float* bpts;
    const int* treeSec; const SceneTree* trees;
    int ncross; const SceneCrossing* cross;
};
extern const SceneData scene_howard_dempster;
