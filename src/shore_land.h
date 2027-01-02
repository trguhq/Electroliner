// The land between the lines' own ground and Lake Michigan, from 58th Street in Chicago to three miles past Milwaukee's terminal, and the lake's edge where it ran in June 1950 (1 January 2027; the owner: "i want to finish the land
// expansion but only to the shore, to accurate 1950 locations ... take it all the way down to chicago and stitch it in with the one beach resort and other completed land down there"); and on the line's other side, from Howard Street
// on, two miles of it ("can you approx 2 mile of just land to the west as well?"), and in Chicago all of it as far as a mile past Kimball Avenue (2 January 2027: "fill everything until a mile west of kimball"), which goes over into
// the great plain there. It is the land alone, in plain colours, with Chicago's rivers, canals and lagoons ("are you rendering the major bodies of water as you go?"; "do it for the new land, we'll look at doing it to the old-new land after"):
// no street, house or tree stands on it. Its table is made by tools/shore_land.py (src/gen/shore_land.cpp) from the shore (data/shore_1950.json) and the survey's heights: a net of 25 m, numbered from the first corner of the main line's wide grid.
// It is drawn in three grades, each a square mesh of 32 by 32 cells:
//   the fine one, cells of 25 m, by the free camera alone;
//   the middle one, cells of 50 m, in sixteen blocks of 400 m each: within a few kilometres of the eye. A block is left out where the fine one lies, or a tile of the line's own wide ground (whose corners and colours it takes up at its edge);
//   the coarse one, cells of 200 m, in blocks of 1,600 m, all of it held: what lies farther off, our lines' own ground with it, which nothing else has there. Drawn behind everything near, as the far landmarks are, so that a hill hides what lies behind it.
// The water's edge is cut into the cells where the line runs, in every grade.
#pragma once
#include "world.h"
extern const int SHORE_I0, SHORE_J0, SHORE_NI, SHORE_NJ, SHORE_NHEIGHTS, SHORE_NCUTS;
struct ShorePier { int first, n; float width, top; };      // a breakwater or a pier: its middle line (SHORE_PIER_PTS), how wide, how high over the lake
extern const float SHORE_PIER_PTS[]; extern const ShorePier SHORE_PIERS[]; extern const int SHORE_NPIERS;
extern const double SHORE_ENDS[7];                          // where it ends, past Milwaukee (west, x; north, z) and west of the line (how far from the track; how far south, z), and over how many metres it eases into the plain from there; its last row in the south (z), which it eases to; and how far west it goes in Chicago (x)
double shore_past(double x, double z, double away, bool west, bool north);      // how far a place lies past the land that is whole (0: on it): away: from the main line's track; west: on that side of it; north: past its end in Milwaukee
struct ShoreWater { int first, n; float level; }; extern const float SHORE_WATER_PTS[]; extern const ShoreWater SHORE_WATERS[]; extern const int SHORE_NWATERS;      // the waters of the land that no line's scene has: their outlines, how high they stand (0: as the lake)
extern const int SHORE_NPLAIN; extern const float SHORE_PLAIN[][2]; extern const double SHORE_PLAIN_Z, SHORE_PLAIN_STEP;      // the plain west of it: shore_plain
extern const unsigned SHORE_ROWS_AT[]; extern const unsigned short SHORE_RUNS[]; extern const signed char SHORE_HEIGHTS[]; extern const unsigned char SHORE_CUTS[], SHORE_OPEN[];
enum { SHORE_NOT_KNOWN, SHORE_LAND, SHORE_LAKE };
// The shore in the lines' own wide ground (src/world.cpp, wide_node and build_tile): what one of its corners is by the table, at most 13 m from the place (land at y); and a square of 25 m, by its north-western corner, that the
// shore runs through: its corners in the order north-west, south-west, south-east, north-east (dry: land), and where the water's edge cuts the side from each to the next, from 0 to 1 (less than 0: nowhere).
// (Nothing is said of the lakefront from North Avenue to the river's mouth, x from FAR_EAST[0] on: its tiles are laid by the shore that is in its own net: tools/lakefront.py.)
int shore_corner(double x, double z, double& y);
int shore_table(double x, double z, double& y);             // the same by the table alone, by Milwaukee's docks too (streams.h, stream_quay): for line_use, which asks while the waters of the line before are gone and its own are not there yet
struct ShoreCut { bool dry[4], open[4]; double cut[4]; };      // (open: on the open lake, where a beach lies, and not a harbour's or a river's bank)
bool shore_square(double x, double z, ShoreCut& c);
bool shore_near(double x, double z);                        // may the edge of its water pass there: the quick question before those above
bool shore_beach(double x, double z, int n, float* away);      // how far the corners of a net of n by n squares' sides of 25 m, from that place on, lie from the edge of the open lake, in metres (no more than 50 told); false: none of them near it
int shore_land_at(double x, double z, double& y, bool* ours = nullptr);         // what lies at a place by that net, or by the main line's wide grid where it has the ground: land (at y), the lake, or neither is known there (the great plain in the west)
double shore_plain(double z, double* west = nullptr);       // how high the great plain lies west of the land at a row, and where the land ends there (x; 1e9: there is none on that side, and the plain is the low one that goes on to the lake)
double shore_west(const RouteData& rd, double z0, double z1);          // the westernmost of the lake's water between two rows, its harbours and rivers with it: as far as there the great sheet must lie under the land
struct ShoreDraw { const Mesh* mesh; V3 anchor; int first, count; bool far; };       // one run of triangles to draw; far: behind everything near
const int SHORE_DRAWS = 400;
int shore_land_draws(const World& w, V3 eye, double layer, ShoreDraw* out);          // layer: how far what is near reaches (Quality::towerLayer)
// (src/world.cpp calls these) What is wanted about the eye, a piece at a time; how many are still to come. maxBuilds as world_update has it: 0 all at once, less than 0 only counted
int shore_land_build(World& w, V3 here, int maxBuilds, bool piece, bool idle);
void shore_land_drop(World& w);                             // let all of it go (another season, another quality, the end)
int shore_land_meshes(const World& w);
// (what src/world.cpp lends it)
bool world_tile_there(World& w, int ti, int tj);            // is there a tile of the line's wide ground, held at the moment or not
bool world_corner_drawn(const RouteData& rd, int gi, int gj, V3& p);      // a corner of the wide ground as its tiles draw it; false: it lies under the lake
Col world_land_colour(const RouteData& rd, double x, double z, double steep, double over);      // the land's colour out there: the wide ground's own by its edge, going over into the great plain's (over: how high over the lake)
// (a beach on the open lake: the land's colour going over into sand towards the water, where no bluff stands; away: how far from the water, over: how high over it; and the sand at the water itself)
Col world_sandy(Col land, double away, double over);
Col world_wet_sand(Col land, double over);
// (the mapped waters, cut into a lattice of the land as into the lines' own ground: the corners brought down under them; their surface over a triangle of it, as triangles added to out; and those put into a mesh)
bool water_caps(const RouteData& rd, int R, int C, V3* P, const bool* fixed0, const unsigned char* noCell, float* lvl, double shelf = 0);      // (shelf: how high over the water a bank may stand that goes down to it within one cell, so that the water's edge is the outline's; 0: as by our own lines)
const double LAND_SHELF = 12;      // (and in the coarser grades any)
void water_fill(Vec<V3>& out, V3 a, V3 b, V3 c, float la, float lb, float lc, double piece = 5);      // (piece: cut to the outline in pieces so wide, metres)
void water_emit(MeshBuilder& mb, const Vec<V3>& tris, V3 anchor);
