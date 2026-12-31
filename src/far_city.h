// The city that stands beyond the reach the buildings have beside the line (520 m), where a train looks far out over it. It goes by areas, each with a table of its own and its own place on the line that it is seen from:
//   FAR_BENDS  the two bends of the 'L' at North Avenue and at Halsted Street (8.1 to 9.1 mi): what a train there looks straight out over (tools/view_ground.py has the ground, tools/far_city.py writes the table with
//              the scene; the owner, 31 December 2026: "fill in into the distance a bit so they dont see off the edge of the buildings heading north");
//   LAKEFRONT  between the 'L' and the lake, from North Avenue to the river's mouth (6.1 to 8.2 mi to the right, and straight ahead on the way east at North Avenue): the tall buildings and the shore of 1950
//              (data/lakefront_1950.json; tools/lakefront.py writes the table, without the scene; the owner, the same day: "start with the tall ones and include the lakefront in that area").
//   FAR_RAVENSWOOD  along the CTA's Ravenswood 'L' (tools/view_ground.py has the ground, the project owner's of the same day; tools/far_city.py writes the table with the scene): what of it lies farther than 650 m from that
//              line's own track, most of it between Belmont Avenue and the city beyond the bends (nearer it is in that line's scene), and the ground under all of it and on to Riverview Park, with the river.
//   the last   the city about another line, where the two run a kilometre or two apart (the main line and the Ravenswood): no table of its own, but those rows of that line's scene that are seen from here
//              (tools/line_views.py), put in order when the line is chosen (src/line.cpp, other_city).
// It belongs to no section of the line. It goes by the tiles of the wide ground (world.h: 400 m square), and src/world.cpp builds a tile's as the train comes near. The same for every line: they run as one there.
#pragma once
#include "scene.h"
// a tile of it: which one (column and row of World::tiles); its buildings, the first of them and how many stand in each quarter (north-west, north-east, south-west, south-east); its streets; its trees
struct FarCell { int ti, tj, bld, nb[4], road, nroad, tree, ntree; };
const int FAR_RAILROAD = 6;          // (SceneRoad::kind, among its streets: the ground of a railroad)
const int FAR_QUAY = 7;              // (and: a sea wall, a pier, a breakwater: concrete, `width` across, level on top, `flags` decimetres over the lake, its sides down into the water)
const int FAR_DECK = 8;              // (and: a roadway raised over the ground, on walls down to it, or with flags 1 on a bridge, with flags 2 without parapets, with flags 4 with a height for each of its points in place of that pair; after its points a pair of numbers more, how high it lies over the lake at its two ends, metres)
// The ground there on a square net from (x0, z0). level: decimetres above the datum, where the route's wide grid has none of its own; 0 leaves what the grid has. over: the net's level holds also where the grid has a
// value (which east of the shore is only its row's last one carried on), and its last column's goes on eastward without end: the lake. cover, a byte to a node (null: none): what lies on it: 0 what the ground along the
// line there has, 1 to 100 how much of it in a hundred is a city's ground, paved, built on and trodden, and FAR_SAND, FAR_LAWN, FAR_PLAIN_LAND (the great plain's own colour, which goes on beyond the last tile: no edge shows).
enum { FAR_SAND = 101, FAR_LAWN = 102, FAR_PLAIN_LAND = 103 };
// town: an outline, x and z by turns, ntown of them: inside it a city's ground whatever cover says, which goes by nodes a hundred metres apart.
struct FarGround { double x0, z0, step; int nx, nz; const short* level; const unsigned char* cover; bool over; const float* town = nullptr; int ntown = 0; };
// seen: the place on the line that it is seen from, the middle of the stretch, and about: how far off that a train may be for it to be held and drawn (beyond, the houses about the line hide it); plain: its buildings
// more than FAR_PLAIN from the track have the plainest form (building_far); sides: they have their windows' panes on every wall, not only on those turned to the track: a train sees them from well to either side, and whoever flies there from the lake
// bix, rix, tix: its buildings, streets and trees are these rows of the tables, in this order (none given: the tables' own order). off: a train has only those of its tiles whose middle lies no farther than this from
// its own track; the free camera has them all
struct FarCity { int ncells; const FarCell* cells; const SceneBuilding* blds; const float* bpts; const SceneRoad* roads; const float* rpts; const SceneTree* trees; FarGround ground; double seen, about; bool plain, sides; const int *bix = nullptr, *rix = nullptr, *tix = nullptr; double off = 1e9; };
inline const SceneBuilding& far_bld(const FarCity& F, int i) { return F.blds[F.bix ? F.bix[i] : i]; }
inline const SceneRoad& far_road(const FarCity& F, int i) { return F.roads[F.rix ? F.rix[i] : i]; }
inline const SceneTree& far_tree_at(const FarCity& F, int i) { return F.trees[F.tix ? F.tix[i] : i]; }
extern const FarCity FAR_RAVENSWOOD, FAR_BENDS, LAKEFRONT;      // src/gen/far_ravenswood.cpp, src/gen/far_city.cpp, src/gen/lakefront.cpp
const int NFAR_CITY = 4; extern const FarCity* FAR_CITY[NFAR_CITY];      // the areas (null: left out)
const int FAR_OTHER = NFAR_CITY - 1;                                    // the last of them: another line's
inline int far_cells() { int n = 0; for (const FarCity* c : FAR_CITY) n += c ? c->ncells : 0; return n; }
// the i-th tile of all of them (World::far has them in that order), and whose it is
struct FarRef { const FarCity* city; const FarCell* cell; };
inline FarRef far_ref(int i) { for (const FarCity* c : FAR_CITY) { if (!c) continue; if (i < c->ncells) return FarRef{c, c->cells + i}; i -= c->ncells; } return FarRef{nullptr, nullptr}; }
// the ground's level at a place there, metres above the datum (false: not on such a net, or the net leaves it to the route's grid); over: asked for a place that the route's grid has a value for
bool far_ground_at(double x, double z, double& level, bool over = false);
extern const double FAR_EAST[3], FAR_PARK[4];         // route.h
int far_cover(double x, double z);      // what lies on the ground at the nearest node (0: nothing said)
