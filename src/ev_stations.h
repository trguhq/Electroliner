// The Evanston line's station buildings as they stood in June 1950 (src/ev_stations.cpp; docs/DATA.md, "The Evanston
// line's stations"): Arthur Gerber's terra cotta station houses of 1931 at South Boulevard and Central Street under the
// tracks, his stucco and half-timber terminal of 1913 at Linden Avenue, the dark brick houses of 1909-10 at Main, Dempster
// and Davis Streets in front of the embankment, the "temporary" wooden houses of 1931 under the viaducts at Foster and
// Noyes Streets, and the frame house on Isabella Street's southbound platform; with the 1931 platform canopies, the
// North Shore Line's own side platforms, the stairs and their enclosures.
// The Ravenswood line's stations are drawn by the same routines, from their record (LStation, below).
#pragma once
#include "world.h"

const int EV_MAX = 40;
enum { EV_SOUTH_BLVD, EV_MAIN, EV_DEMPSTER, EV_DAVIS, EV_FOSTER, EV_NOYES, EV_CENTRAL, EV_ISABELLA, EV_LINDEN, EV_KINDS };
// One station's building, drawn by distance: whole close to, as its masses beyond; its rooms seen through its glass
struct EvBuilt { V3 at; Mesh nearM, farM, inM; };
// A station as its record has it (data/ravenswood_1950.json; src/gen/l_stations.cpp, by tools/l_stations.py). Its places are in the
// world's metres: `at` the middle of its platforms, p0 and p1 their ends, c0 and c1 their canopy's (0 the end nearer the Loop).
// side: a platform outside each track, else one between them. A house: the middle of its front's foot, the way the front looks
// (along the line, or across it as an outbound train has it), how wide its front is, how deep and how high it is; gable: its roof's.
// wing: the house's other wing (Kimball).
struct LPlace { float x, z; };
enum { LH_NONE, LH_BRICK, LH_TERRA, LH_WOOD, LH_STUCCO };
enum { LW_IN, LW_OUT, LW_RIGHT, LW_LEFT };
struct LHouse { int kind = LH_NONE; LPlace front = {0, 0}; int look = 0; float width = 0, depth = 0, height = 0; bool gable = false; };
struct LStation { const char* sign; bool open, side; LPlace at, p0, p1, c0, c1; LHouse house, wing; };
extern const LStation L_STATIONS[]; extern const int NL_STATIONS;
// Which station of the line in use is modelled here: one of the Evanston line's by its name in the scene's list and its place (on
// the line's own part only), or EV_KINDS + a row of L_STATIONS by its place alone; -1 if none
// (rd: the route s goes by, where it is not the line in use's: another line whose stations are seen from here, line.h, OtherRailway)
int ev_station(const char* name, double s, const RouteData* rd = nullptr);
// What sim.cpp's stand-in platforms keep for a modelled station: its own canopy, stairs and house stand in place of theirs.
// c0, c1: the canopy's ends (metres from the station's place; lamps are hung under it there). p0, p1: the platforms' own ends (both
// 0: where sim.cpp finds them); side: a platform outside each track, however far apart they stand; way: the end by which one
// comes onto an island from the street (-1 the first, 1 the last, 0 neither); dark: closed, no lamp on it
struct EvPlan { bool ownCanopy, ownStairs, ownHouse; double c0, c1, p0 = 0, p1 = 0; bool side = false, dark = false; int way = 0; };
bool ev_plan(int kind, double s, EvPlan& p, const RouteData* rd = nullptr);
// Build what is modelled for the stations of the line in use: the fixtures on the platforms into `mb` and the glow of
// their lamps into `lights` (both placed at `anchor`), and each station's building into `out` (placed at out[i].at);
// returns how many buildings
// (other: the stations of that line instead of the line in use's, on the ground as it lies here)
struct OtherRailway;
int ev_stations_build(const World& w, MeshBuilder& mb, MeshBuilder& lights, V3 anchor, EvBuilt* out, int max, int whose = -1, double after = -1e30, double upto = 1e30);
// The bridges (world.cpp): no pier at s, where a station house stands under the deck and carries it
bool ev_no_pier(const SceneData& sc, double s);
// The steel structure (world.cpp): no column of a bent at s, where a house of L_STATIONS stands under it
bool ev_no_column(const RouteData& rd, const SceneData& sc, double s);
// The scene's buildings (world.cpp): none stands where a modelled house does (until the scene is made again without them)
bool ev_clears(const RouteData& rd, const SceneData& sc, double x, double z);
