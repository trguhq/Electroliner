// The world is built in sections along the track and released behind the train.
#pragma once
#include "gfx.h"
#include "route.h"

const double SECTION_LEN = 200.0;
const double LOAD_AHEAD = 3000.0, LOAD_BEHIND = 500.0, KEEP_MARGIN = 200.0;
const double TRACK_SPACING = 3.96;   // ASSUMED 13 ft track centres; second track on the left

struct Section { Mesh mesh; V3 anchor; bool loaded; };
struct World {
    const RouteData* route;
    int nsections;
    Section* sections;
    int loadedCount, buildsTotal;
};
void world_init(World& w, const RouteData& rd);
// Load what is needed around distance s. maxBuilds limits work per call (0 = no limit).
void world_update(World& w, double s, int maxBuilds);
void world_free(World& w);
