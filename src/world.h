// The world is built in pieces around the train and released behind it: sections of
// track with their surroundings, and coarser tiles of distant ground.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"

const double SECTION_LEN = 200.0;
const double LOAD_AHEAD = 4500.0, LOAD_BEHIND = 600.0, KEEP_MARGIN = 200.0;
const double FAR_RADIUS = 7000.0, FAR_REACH = 1250.0;   // distant ground: how far ahead, and how far from the track
const int TILE_CELLS = 16;
const double STRIP_HALF = 95.0;      // the detailed ground follows the track out to here
const double THIRD_RAIL_END = 4400.0; // ASSUMED: third rail from Howard to about East Prairie Road, overhead wire beyond
const double WIRE_HEIGHT = 6.3;      // ASSUMED contact wire height above the rail
const double TRACK_SPACING = 3.96;   // ASSUMED 13 ft track centres; second track on the left

struct Section { Mesh mesh; V3 anchor; bool loaded; };
struct Tile { Mesh mesh; V3 anchor; bool loaded, near; };
struct World {
    const RouteData* route;
    const SceneData* scene;
    int nsections; Section* sections;
    int ntx, ntz; Tile* tiles;
    int loadedCount, tilesLoaded, buildsTotal;
    bool showConfidence;            // colour buildings by their confidence rating
};
void world_init(World& w, const RouteData& rd, const SceneData& sc);
// Load what is needed around distance s. maxBuilds limits work per call (0 = no limit).
void world_update(World& w, double s, int maxBuilds);
void world_reload(World& w);        // drop every section so it is rebuilt
void world_free(World& w);
// ground height at any point: the detailed strip near the track, the wide grid elsewhere
double world_ground(const RouteData& rd, double x, double z);
// one building from its footprint (buildings.cpp)
void building_emit(MeshBuilder& mb, const RouteData& rd, const SceneBuilding& b, const float* pts, V3 anchor, bool showConfidence);
