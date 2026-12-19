// The Evanston line's station buildings as they stood in June 1950 (src/ev_stations.cpp; docs/DATA.md, "The Evanston
// line's stations"): Arthur Gerber's terra cotta station houses of 1931 at South Boulevard and Central Street under the
// tracks, his stucco and half-timber terminal of 1913 at Linden Avenue, the dark brick houses of 1909-10 at Main, Dempster
// and Davis Streets in front of the embankment, the "temporary" wooden houses of 1931 under the viaducts at Foster and
// Noyes Streets, and the frame house on Isabella Street's southbound platform; with the 1931 platform canopies, the
// North Shore Line's own side platforms, the stairs and their enclosures.
#pragma once
#include "world.h"

const int EV_MAX = 12;
enum { EV_SOUTH_BLVD, EV_MAIN, EV_DEMPSTER, EV_DAVIS, EV_FOSTER, EV_NOYES, EV_CENTRAL, EV_ISABELLA, EV_LINDEN, EV_KINDS };
// One station's building, drawn by distance: whole close to, as its masses beyond; its rooms seen through its glass
struct EvBuilt { V3 at; Mesh nearM, farM, inM; };
// Which station of the line in use is modelled here (by its name in the scene's list and its place: on a line's own part
// only); -1 if none
int ev_station(const char* name, double s);
// What sim.cpp's stand-in platforms keep for a modelled station: its own canopy, stairs and house stand in place of theirs.
// c0, c1: the island canopy's ends (metres from the station's place; lamps are hung under it there)
struct EvPlan { bool ownCanopy, ownStairs, ownHouse; double c0, c1; };
bool ev_plan(int kind, EvPlan& p);
// Build what is modelled for the stations of the line in use: the fixtures on the platforms into `mb` and the glow of
// their lamps into `lights` (both placed at `anchor`), and each station's building into `out` (placed at out[i].at);
// returns how many buildings
int ev_stations_build(const World& w, MeshBuilder& mb, MeshBuilder& lights, V3 anchor, EvBuilt* out, int max);
// The bridges (world.cpp): no pier at s, where a station house stands under the deck and carries it
bool ev_no_pier(const SceneData& sc, double s);
// The scene's buildings (world.cpp): none stands where a modelled house does (until the scene is made again without them)
bool ev_clears(const RouteData& rd, const SceneData& sc, double x, double z);
