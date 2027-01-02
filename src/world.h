// The world is built in pieces around the train and released behind it: sections of
// track with their surroundings, and coarser tiles of distant ground.
#pragma once
#include "gfx.h"
#include "route.h"
#include "scene.h"
#include "quality.h"

const double SECTION_LEN = 200.0;
const double KEEP_MARGIN = 200.0;    // a section is let go this far beyond where it would be built
// (How far sections are held ahead of the train and behind it, how far the tiles of distant ground go, and every other
// distance at which something is built or drawn, are the render quality's: quality.h. Ultra has what were the constants
// here: 4500 m ahead and 2000 m behind - what the view back from the train, or from above it, still sees - and tiles
// within 7000 m of the train and 1250 m of the track.)
const int TILE_CELLS = 16;
const double STRIP_HALF = 95.0;      // the detailed ground follows the track out to here
const double STRIP_MID = 77.5;       // a column of it midway between the outermost surveyed-or-grid column (60 m) and its edge (after 0.2.82: below)
// The post at the end of a stub track of the 'L': of steel, a red target over it (src/world.cpp, bumper_form's rule). e: the top of the rail at the end, in the mesh's own place; in: level, from the end back along the track; lean: as seen from afar
void world_bumping_post(MeshBuilder& mb, V3 e, V3 in, bool lean);
inline double third_rail_end() { return ROUTE_HOWARD + 4400.0; }   // third rail on the 'L' and out to about East Prairie Road (ASSUMED), overhead wire beyond
const double SIGNAL_POST_H = 3.1, SIGNAL_HEAD_H = 1.0, SIGNAL_HEAD_W = 0.36;     // a street traffic signal's post and its four-way head
const double WIRE_HEIGHT = 6.3;      // ASSUMED contact wire height above the rail
const double TRACK_SPACING = 3.96;   // ASSUMED 13 ft track centres; second track on the left

// The time of year as it shows in the landscape.
enum { LEAF_BARE, LEAF_NEW, LEAF_FULL, LEAF_TURNING };
struct Season { int leaves; bool snow; double green; int day = 0; };     // green: how alive the grass is, 1 in summer
const double LAKE_LEVEL = 176.5;        // m; the lake stands at 175.2 in the elevation data, the lowest land some metres higher
const double LAKE_SURFACE = 175.4;      // where its surface is drawn, and that of every river and harbour joined to it
Col world_water_colour(double h);       // one colour for all water (ice in snow); h in 0..1 varies it a little
Season season_of(int dayOfYear);                            // ASSUMED typical dates for the Chicago area

// In a world the eye roams (World::roam, the free camera): the buildings of a section that a train does not pass closely.
// They are built apart from the section's own mesh, in the plain form they have from a train (Section::wide), band by
// band: first those left of the line, outwards from it, then those right of it. Band b of a side takes the buildings whose
// middles lie from Quality::buildingNear + b * WIDE_BAND to WIDE_BAND further out, the last all beyond. Each band has its run of the
// plain mesh's triangles (first, count; none of them see-through), the box that holds it (lo, hi: in the frame of the
// lamplight's box) and, while the eye is within WIDE_NEAR of that box, the same buildings modelled in full (close), drawn in
// place of its run and let go when the eye is WIDE_KEEP away. (WIDE_NEAR is Ultra's buildingNear less a house's depth: an eye over
// the track itself, where a train's would be, asks for nothing.)
const int WIDE_BANDS = 8;
const double WIDE_BAND = 200.0, WIDE_NEAR = 200.0, WIDE_KEEP = 300.0;
struct WideBand { float lo[3], hi[3]; int first, count; Mesh close; };
struct Section { Mesh mesh, lights, lodNear, lodFar; V3 anchor; bool loaded; V3 lightT, lightLo, lightHi; Mesh wide; WideBand* bands; bool full; Mesh base, lights2, lodNear2, lodFar2; V3 light2Lo, light2Hi; Mesh crops; V3 cropLo, cropHi; };     // lights: pools of lamplight, drawn after dark; lodNear and lodFar:
// the open lattice of steel towers and catenary bridges, drawn while the section is within Quality::lattice of the eye, and the
// same members as plain solid ones, drawn beyond it; lightT, lightLo, lightHi: the box that holds all of its lamplight,
// lying along the track (lightT: the level direction of the line there; the box's corners from the anchor as x along
// that, y up, z across to the right of it), which is drawn while any of the box is within LAMPLIGHT_REACH of the eye
// wide, bands: where the eye roams, the buildings a train does not pass closely and their bands (bands[side * WIDE_BANDS + b],
// side 0 left of the line, 1 right; null where the world is built for a train, or the section has none)
// full: built in full; false: lean, as the render quality has a section far ahead (quality.h).
// base, lights2, lodNear2, lodFar2: where the render quality has lean sections a section is in two parts (src/world.cpp,
// build_section): what both forms share in base, with its lamplight in lights and its lattice in lodNear and lodFar; what
// differs in mesh, its lamplight (the buildings' yard lights: none in a lean section; its box light2Lo, light2Hi) in
// lights2 and its lattice in lodNear2 and lodFar2. At Ultra these four are empty and everything is in the first set.
// The stations of the whole line are one mesh and their lamplight another, each drawn in parts (src/sim.cpp: build_stations
// cuts them with mesh_parts, draw_parts draws them): a part is drawn while any of its box can be in the picture (not behind
// the eye, off a side of the view or beyond its far plane, VIEW_FAR) and lies within the render quality's stationNear of the
// eye. At Ultra that is three times the far plane, beyond its farthest corner in any picture up to five times as wide as it
// is high, so that it leaves out nothing the far plane does not cut off already; brought in, it draws fewer stations. A
// part of the lamplight must also lie within LAMPLIGHT_REACH, where lamplight has faded out. STATION_PART: no part reaches
// further than this across the ground.
const double VIEW_FAR = 16000.0;        // the far plane of the picture's near layer (sim_draw)
const double STATION_PART = 150.0;
const double LAMPLIGHT_REACH = 380.0;      // lamplight on the ground and a lamp's halo have faded out by here (the backends: web/electroliner.js, src/gfx_soft.cpp)
double world_lamplight_from(const Section& s, V3 eye, int which = 0);      // how far the nearest of a section's lamplight can be from the eye (1e30: it has none); which: 0 lights, 1 lights2
extern bool WORLD_SPLIT_TEST, WORLD_NO_BUILD; extern int WORLD_FORCE_FORM;
// (the lattice's distance, Quality::lattice, is 1665 m at Ultra: it was 330 m to 0.2.34, 495 m in 0.2.35, 740 m in 0.2.36, 1110 m before the last change of 0.2.37)
struct Tile { Mesh mesh; V3 anchor; bool loaded, near, bare; unsigned char reach, areas; float off; };      // reach: 0 not yet measured, 1 within reach of the track, 2 farther off: laid only where an area of the far city (far_city.h) has it, a bit in areas for each in FAR_CITY's order (and one more for a mapped water that runs out over the bare land there), as far as that is seen; off: how far its middle lies from the track. bare: none has it, but the C&NW's bank stands on it: laid for the free camera alone, in the far plain's colour
// One tile of the city beyond the line's reach (far_city.h: at the two bends of the 'L', by the lake), the cell that far_ref gives: a mesh of its own, the buildings of its four quarters each a run of the triangles (first, count) with the box
// that holds it (lo, hi: from the anchor), and after them (4 to 7) the streets and trees of the four. Where the eye roams (World::roam) what it has come near of the eight is modelled in full (close) and drawn in place of its run, as
// the sections' bands are, and with the streets their lamps' light (lamps, drawn after dark); from farther off the lamps of the four are lights alone, a run each of glows (gfirst, gcount; after dark, and only where the eye roams).
struct FarPart { Mesh mesh, close[8], lamps[4], glows; V3 anchor; float lo[8][3], hi[8][3]; int first[8], count[8], gfirst[4], gcount[4]; bool loaded; float off; };      // off: how far its middle lies from the track (0: not measured)

// The other lines' railways (line.h, OtherRailway), part by part (RailCell): a run (first, count) of the triangles of one plain mesh of all of them (World::railFar, from railAt), and where the eye is near in its place a mesh of the
// part's own, in full (near). lo, hi: its box, in the world; off: how far it lies from the track of the line in use
struct RailPart { Mesh near; V3 anchor; float lo[3], hi[3]; int first, count; float off; bool built; };

struct World {
    const RouteData* route;
    const SceneData* scene;
    int nsections; Section* sections;
    int ntx, ntz; Tile* tiles;
    int nfar; FarPart* far;         // the city beyond the line's reach, tile by tile (none: 0)
    int loadedCount, tilesLoaded, buildsTotal;
    bool showConfidence;            // colour buildings by their confidence rating
    bool hideUndated;               // leave out buildings with no year on record: today's footprint at a place merely judged to be built up by 1950
    unsigned short hideSrc;         // leave out buildings carrying any of these source tags (scene.h, SRC_*): SRC_INVENTED hides the reconstructions
    Season season;
    int dir;                        // which way the train is running: sections are kept further ahead than behind
    bool roam;                      // the eye goes where it will, away from the line (the free camera): see Section::wide
    // Where the free camera is and how far its look runs along the line there (1: the way it runs north, 0: square to it, -1: back along it). The ground and the city beyond the bends are then wanted about the eye itself, and as
    // much of the line on either side of the place nearest to it, more of it the way it looks. (Until 0.3.48 all of it went by that place on the line: from three kilometres off, what the eye flew at was not asked for until it was over it.)
    V3 roamAt; double along;
    double high;                    // how high over its rails the view beside a train stands (m): over the roofs the city beyond the bends shows from farther along the line
    int nrail; RailPart* rail; Mesh railFar; V3 railAt; bool railMade;      // the other lines' railways (none: 0)
    bool busy;                      // the last world_update had something to build
    int effort;                     // ... and how much of a section it did, in triangles of a building that take as long (world.cpp, STEP_EFFORT)
    struct ShoreLand* shore;        // the land out to the lake (shore_land.h)
};
void world_roam(World& w, bool on);                         // set World::roam; a change drops every section so it is rebuilt
// With World::roam: the buildings near the eye away from the line modelled in full, those it has left let go (at most
// maxBuilds built per call; 0 = no limit). Returns how many it built.
int world_eye(World& w, V3 eye, int maxBuilds);
int world_rails_eye(World& w, V3 eye, int maxBuilds);       // ... and the parts of the other lines' railways near the eye, in the same way; of those that are laid as on that line itself (OtherLine::own) those near a train too
// What is asked of this file and of line.h about the line (its bridges, its platforms, the streets that cross it, its side tracks, its scene and route in the World it hands to f) is answered for the k-th of the other lines
// (line.h, OtherRailway) while f runs. The ground is the line in use's. For a line whose sections are laid so (OtherLine::own), and for what lies beyond that
void world_as_call(const World& w, int k, void (*f)(const World&, void*), void* with);
template <class F> void world_as(const World& w, int k, F f) { world_as_call(w, k, [](const World& v, void* g) { (*(F*)g)(v); }, &f); }
bool world_rail_seen(const World& w, int part);             // is a part so near the track that it is drawn: the free camera has them all, a train what lies as near as the country about it, and more from high over it
void world_set_season(World& w, Season s);                  // rebuilds everything that shows it
void world_init(World& w, const RouteData& rd, const SceneData& sc);
// Load what is needed around distance s. maxBuilds limits work per call (0 = no limit).
bool world_loaded_at(const World& w, double s);       // is the section at s built
bool world_wire_point(const World& w, double s, int dir, V3& p);            // the trolley wire over the track a train running dir uses, at s
int world_supports(double s0, double s1, double* s, int* kind, int max);     // the overhead's supports between s0 and s1 and their kinds (0 poles, 1-3 catenary bridges: 2 on a tower)
bool world_pole_tip(const World& w, V3 base, double sBase, int dir, double L, V3& tip);   // where a trailing pole of length L from base meets the wire
V3 world_signal_corner(const SceneJunction& J, int k);  // corner k (0..3) of a traffic signal's posts (y left 0)
void world_update(World& w, double s, int maxBuilds);
// The next piece of what world_update(w, s, 0) builds all at once: one section, or one tile of the far ground. left: the sections and the tiles still to come; true: none are. count: they are only counted.
bool world_update_piece(World& w, double s, bool count, int left[2]);
void world_reload(World& w);        // drop every section so it is rebuilt
void world_camps_smoke(const RouteData& rd, V3 from);      // the navy's boiler houses' stacks told to the smoke (navy_camps.h, camp_smoke), from the camps' landmark's place
void world_requality(World& w);     // the render quality has changed: drop every section and every tile of far ground
void world_free(World& w);
const int WORLD_PARTS = 14; extern long WORLD_PART_TRIS[WORLD_PARTS]; extern const char* const WORLD_PART_NAMES[WORLD_PARTS]; extern double WORLD_PART_MS[WORLD_PARTS]; extern double (*WORLD_CLOCK)();      // the tools' measure of where the sections' triangles are (src/world.cpp, build_section)
// (the tools' audit of the water, tools/water_audit.py and tools/shot.cpp WATERAUDIT) While WORLD_AUDIT_TRI is set, every
// triangle of the ground (kind 0) and of the water's surface (kind 1) is handed to it as it is built, in the world's own
// coordinates, with its corners' colours. world_audit builds every section's ground and water and every tile of far ground
// within reach of the track once, for that, and keeps none of it.
extern void (*WORLD_AUDIT_TRI)(V3 a, V3 b, V3 c, Col ca, Col cb, Col cc, int kind);
// (the tools' list of the switch stands, tools/shot.cpp SWITCHES) While WORLD_SWITCH_SEEN is set, each stand a section builds is told to it:
// where it stands, its form (switch_stand.h), whether it has the indicator, and the side track's end that makes the switch.
extern void (*WORLD_SWITCH_SEEN)(V3 at, int form, bool indicator, int end);
struct World; void world_switches(World& w, double from, double to);
// (`from` and `to`: only what lies beside this much of the line; the farm land's check, tools/shot.cpp FIELDCHECK, asks for
// a stretch, for word of each mesh as it begins, tiles as well as sections, and for the rows of its crops)
void world_audit(World& w, double from = -1e30, double to = 1e30); void world_audit_about(World& w, double x, double z, double rx, double rz);      // (about: the wide ground's tiles so near a place, alone)
void world_strip_audit(World& w, int k, int sec, int last, void (*street)(const SceneRoad& R, const Vec<V3>& at)); bool world_strip_whole(int k, double x, double z);      // the same of the ground along another line's track (src/world.cpp, strand_get)
extern void (*WORLD_AUDIT_MESH)(int kind, int which); extern void (*WORLD_AUDIT_ROWS)(const MeshBuilder& crops, V3 anchor, bool stands);      // kind: 0 a section, 1 a tile
// (the tests' count of the trees) While WORLD_TREE is set, every tree that is planted is told to it: where, how high, how far its crown goes to either side, and whether it has the far city's plain form. world_plant plants those of
// one section, or after the sections of one tile of the far city, by themselves and keeps none. WORLD_TREES_ANYWHERE: landmarks or no (as it was until 0.3.54).
extern void (*WORLD_TREE)(double x, double z, double H, double reach, bool far); extern bool WORLD_TREES_ANYWHERE;
int world_plantings(const World& w); void world_plant(const World& w, int k);
int world_mesh_count(const World& w);                       // meshes the world holds now, for leak checks
// one high-tension tower of form k (0 the first, 1 the second: src/world.cpp, TowerForm) at the origin, its arms along x:
// its legs and insulators into mb, the tower as drawn near into nb, the plain one into fb (the renderer tool's TOWERFORM)
void world_tower_sample(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, int k);
// the lowest surface of the water bodies at (x, z) or within about r of it (1e30: none there): see src/world.cpp, "Water bodies"
double world_water_near(const RouteData& rd, double x, double z, double r);
bool world_water_island(double x, double z);        // inside a water body's outline, but on an island the elevation data has standing in it
// ground height at any point: the detailed strip near the track, the wide grid elsewhere
double world_crops_off(const World& w, int i, V3 eye);                   // how far the eye is from what is drawn close to only in a section (its crops, the posts and gates of the farms' fences)
bool same_name(const char* a, const char* b);                            // (two names of the tables)
double world_ground(const RouteData& rd, double x, double z);            // the land as surveyed, graded for our tracks: what the streets and the side tracks are laid by
double world_stand(const RouteData& rd, double x, double z);             // the ground as it is drawn there, cut down to the streets, the side tracks and the water: what everything else stands on (north of Howard Street, while the section is held)
double world_far_level(const RouteData& rd, double x, double z);      // the same out in the country beyond the line's reach (far_city.h)
bool world_other_strip(double x, double z);                              // does a place lie in the strip along another line's track, which is that line's own ground, cut down to the streets and the tracks (src/world.cpp, strand_at)
// A cell of the land out to the lake and in the west (shore_land.h) that a stream runs through: that stream's channel cut into it in small pieces (its water is laid by the caller: stream_ribbon). land: the outline of its dry part as it stands, in the order that
// shows its upper side, laid as a fan from the first; side: which side of the cell each of that outline's sides runs along (west, south, east, north; 4: along the lake); corner: the cell's four as they are drawn, the near row and the far one. False: none runs there, and nothing is laid
bool world_stream_cell(MeshBuilder& mb, V3 anchor, const Vertex corner[4], double x0, double z0, double size, const V3* land, const int* side, int n, int skirt, double deep, bool pools = false);      // (pools: the waters with an outline too, with their water, which is not laid here else)
void world_waters_ready();                                  // the scene's waters laid out for the line in use, if they are not yet (streams.cpp asks)
bool world_mapped_water(const RouteData& rd, double x, double z);        // (for the tests) does the place lie in the outline of a mapped water
bool world_wet(const RouteData& rd, double x, double z);                 // does the water, as it is drawn, lie over the ground there (the same land and the same while)
struct World; void world_stand_ready(const World& w, double a, double b);      // make that ground ready from a to b along the line, before its sections are built (the stations' mesh); world_stand_done: let it go again
void world_stand_done(const World& w);
extern bool WORLD_STAND_OLD;                                             // (for the tools: things stood on the land as surveyed, as up to 0.3.0)
extern bool WORLD_BED_OLD;                                               // (for the tools: other railroads' tracks ride over the ground and their banks stand on the land as surveyed, as up to 0.3.13)
// A station's platform beside the track, as src/sim.cpp builds it and as the ground is made to carry it (the bench,
// src/world.cpp): from s0 to s1 along the line, its edge by the track `in` and its back edge `out` metres right of our
// track (negative: left), its top h above the rail; side +1 right of our track, -1 left of the other; high: a wooden
// deck at the cars' floor on posts (the closed local stations), else a low one that lies on the ground.
struct StationPlat { int station, side; double s0, s1, in, out, h; bool high; };
int world_platforms(const StationPlat** list);              // those of the line in use (after world_init)
// The 'L' stations' high platforms: src/sim.cpp tells where each one lies as it builds it (from where to where along the line, and across it, metres right of our track), before the sections about it are built, and what a section puts there
// keeps out of it: the 'L's spacing boards, the stands at the switches, the trees whose crowns would reach over it. The list, and how many there are.
struct HighPlat { double s0, s1, lat0, lat1; }; void world_high_platform(double s0, double s1, double lat0, double lat1); int world_high_platforms(const HighPlat** list);
// ---- The end of a high platform (not yet published) ----
// The 'L''s wooden platforms ended square: the deck's last plank over an edge board, the end of the framing under it, and a
// railing across from side to side (docs/DATA.md). plat_end draws that at one end of a platform, whoever builds the
// platform (src/sim.cpp's island and side platforms, src/ev_stations.cpp's North Shore platforms, the old elevated lines'
// here):
//  - the edge board, 0.24 m deep under the deck's top, and under it the framing's end down to where the platform's sides
//    reach (dropA at corner a, dropB at b, under the deck's top); faces false: the platform has its own (a bare deck);
//  - the railing: a top rail 1.0 m over the deck and a middle rail, from inA in from corner a to inB in from corner b
//    along the end, with a post at each (postA, postB false: a railing along that side has its own post at the corner).
//    It keeps 1.7 m from the centre line of every track whose rails lie from 3.0 m under the platform's own to 2.3 m over
//    them: where a track passes nearer, the railing stops short of it, and there is none where less than 0.9 m would be
//    left. ownTracks false: the platform's builder answers for the tracks of the route itself (their edges 1.55 m off
//    and the rail 0.3 m in from them), and only the southbound Loop line and the side tracks are looked for.
// It also notes the end for the tools' audit (tools/shot.cpp PLATENDS) while PLAT_ENDS_ON is set: plat_ends_probe then
// looks in the mesh just built for what closes each end noted since the last probe (found: 1 a face across the deck's
// end, 2 a face across the framing under it, 4 a railing across it).
enum { PE_ISLAND, PE_SIDE, PE_NSL, PE_OLD, PE_FITTED };      // (the last: a timber platform beside the track north of Howard, src/sim.cpp platform_fitted, which closes its own ends)
struct PlatEndSpec { int kind, station; V3 a, b, out; double dropA, dropB; bool faces; double inA, inB; bool postA, postB, ownTracks; Col wood, railc; };
void plat_end(MeshBuilder& mb, V3 anchor, const RouteData& rd, const PlatEndSpec& e);
struct PlatEnd { int kind, station; V3 a, b; double foot; V3 out; bool rail; V3 ra, rb; int found; };      // ra, rb: the ends of the railing drawn across it (rail: one is drawn)
extern bool PLAT_ENDS_ON;
void plat_end_seen(int kind, int station, V3 a, V3 b, double foot, V3 out, V3 ra, V3 rb);      // an end that its own builder closes: only noted
void plat_ends_probe(const MeshBuilder& mb, V3 anchor);
int plat_ends(const PlatEnd** list);
int plat_ends_triangles(int which);                          // the opaque triangles of the meshes probed: 0 the first (the stations' mesh), 1 the rest together (the old lines' platforms)
void world_old_platform_ends(const World& w);               // notes and probes the ends of the old elevated lines' platforms (every section's)
// the nearest track's centre line to a place, on the level: the route's own tracks, the southbound line round the Loop and
// the side tracks as drawn, those whose rails lie from `below` under y to `above` over it (1e9: none within 15 m)
double world_track_distance(const RouteData& rd, double x, double z, double y, double below, double above, int kinds = 7, int* which = nullptr, double* railY = nullptr);      // kinds: 1 the route's own tracks, 2 the southbound Loop line, 4 the side tracks; which: 0 ours, 1.. the route's others, 9 the southbound Loop line, 10 + a side track's point; railY: its rail there
// the bench cut or filled for a low platform at s on that side: where its edge lies (m right of our track); false: none there
bool world_bench(const RouteData& rd, double s, int side, double& edge);
double world_platform_clear(int span, int end);             // how near the abutment `end` (0 near, 1 far) of the railway bridge `span` a platform comes
// a deep ravine passes under our bank there (src/gen/culverts.cpp, made by tools/build_culverts.py): its place on the track; big: a mapped stream, or a small bridge on the period's
// photographs or chart; its floor's course away from the track, right of it and left of it: from, n points of RAVINE (x, z)
enum { CULVERT_PIPE, CULVERT_ARCH, CULVERT_NONE };                // what carries our track over it: a concrete culvert; a concrete arch: its span, its rise and how far over the water it springs; nothing of ours (a stream that only streets cross)
struct CulvertAt { float x, z; int big, kind; int from[2], n[2]; float span, rise, foot; };
extern const CulvertAt CULVERTS[]; extern const int NCULVERTS; extern const float RAVINE[];
const int CULVERT_NUMBERS = 16;
// (for the tests) their mouths as drawn between s0 and s1, 16 numbers each: 0, 1 the foot of the bank before it, along our track and out from it; 2 its floor's height; 3, 4 the opening's height and width; 5 the way's level over it; 6 1 under a
// road; 7, 8 how far out from the way's middle the wall stands, and the bank's foot; 9 the wall's top, its coping with it; 10 the bank as it was there; 11 the water's level in it (-1e9: none); 12, 13 the way out of it; 14 how far the wings'
// ends stand over the ground there; 15 where the way's bank begins
int world_culverts(const World& w, double s0, double s1, double* out, int cap);
double world_crossing_place(const SceneCrossing& c, V3& way);      // where along the line the street of a gated crossing meets it, as drawn, and its way there
bool world_in_roadway(const SceneData& sc, int sec, double x, double z);      // whether a place in or beside that section lies in the roadway of a street
int world_crossing_spots(double* out, int cap);      // (for the tools) the level crossings: s, street, x, z, the street's way (x, z)
int world_wings(const World& w, double s0, double s1, double* out, int cap);      // (for the tests) the side walls of the railway bridges' abutments, piece by piece
bool world_street_walk(const RouteData& rd, int span, int end, double lat, double& s);      // where, along the line, a path beside that bridge meets the walk of the street below
double world_abutment_at(const RouteData& rd, int span, int end, double lat);      // where along the line that abutment's wall stands, lat metres out from our track
double world_form_level(const RouteData& rd, double s);     // the formation's level under the track at s (the rail's less the ballast)
bool world_walled(const RouteData& rd, double s, int side);      // is the fill held by a retaining wall on that side at s (-1 left, +1 right)? (the 'L' embankment's, and the Evanston line's)
// whether world_ground at (x, z) is measured ground: beside the line, or inside the wide grid's stored columns,
// not the carried-on edge of the grid outside them
bool world_has_ground(const RouteData& rd, double x, double z);
double world_shore(const RouteData& rd, double z, bool* own = nullptr);      // where the lake begins at z for the great sheet out to the horizon (own: the wide grid has the shore there; not: a rough line)
void world_shore_span(double& north, double& south);                           // from where to where (z) it is known
bool world_on_bridge(const RouteData& rd, double x, double z);        // between the two abutments of one of the line's bridges (their faces on the slant where the street below is)
// whether the track at s is laid in a street's paving (Milwaukee, from Harrison Avenue): its surface is up at the rail heads
bool world_track_paved(double s);
int world_frogs(V3 p, double reach, V3* out, int cap);      // the places within `reach` of p (in plan) where one track's rail crosses another's, in the sections that are built: how many, at most cap
// the surface a street runs on: brought up to the rails at grade crossings, and up to a
// level deck where the street bridges the track
double world_road_ground(const World& w, double x, double z, bool crosses = false);      // crosses: the road there goes across our line, not along it (under a bridge of ours it keeps to the ground)
// (diagnostic) a street as drawn: its points with their levels, whether it is a bridge deck, and whether that crosses our own track; false: not drawn
bool world_street_drawn(const World& w, int road, Vec<V3>& pts, bool& bridge, bool& overTrack);
int world_bridge_crosses(const World& w, int road);      // (diagnostic) what lies under a street's bridge: 1 water, 2 another railroad
bool world_street_lane(const RouteData& rd, V3& pos, V3 fwd, double halfWidth, double* weight = nullptr);
bool world_street_on(const RouteData& rd, double x, double z);      // Milwaukee: put a vehicle going along a street the track lies in into its proper lane (false: not on one)
double world_over_level(const World& w, int i);       // deck height of the i-th street over the track
// (for src/sim.cpp: the house of a station in the cutting stands beside the street's bridge) The edge of the i-th street bridge's deck, walks and all, on the
// side towards greater s along our line (side +1) or lesser (-1): a point of it over our own track, at the level of the deck's surface; `along`: the way
// the edge runs, level and of unit length, towards the right of our track. False: no street was found crossing the line there.
bool world_over_edge(const World& w, int i, int side, V3& at, V3& along);
const int CAR_POLICE = 6;      // car_emit's colour for a police car
void car_emit(MeshBuilder& mb, V3 o, V3 fwd, int colour, int form = 0);      // a standing car (traffic.cpp); form: 0 as the moving ones are; the render quality's cars away from the track: 1 its body, glass and a dark skirt only, 2 two boxes
void van_emit(MeshBuilder& mb, V3 o, V3 fwd, int pick, double z);      // a standing delivery van in a paint of the town where it stands (traffic.cpp); pick: any number, which says which; z: where, south of the route's origin
// a parking lot laid on the ground with cars standing in it
int world_lot_on_track(const World& w, int l);      // whether a track on the ground runs through the scene's parking lot l: such a one is not drawn
void lot_emit(MeshBuilder& mb, const World& w, const SceneLot& l, V3 anchor, bool paved = true);      // (not paved: a further row of cars on a lot that is there already)
// one building from its footprint (buildings.cpp)
extern bool (*world_gate_mast)(const World& w, const SceneCrossing& c, int k, V3& at);      // set by the simulation: where mast k (0, 1) of a gated crossing's signals stands (false: not known)
extern bool WORLD_XBUCK_LOG; int world_crossbucks(double* out, int cap);      // (for the tools) the crossbucks set up while the flag is on (six figures each: src/world.cpp)
extern bool WORLD_XT_OLD;      // for the tools: level crossings without the rule for other tracks beside ours, as up to 0.3.17 (vehicles' waiting places, the gates' masts, the crossbucks)
int world_tracks_across(const RouteData& rd, const V3* pts, int n, double level, double* out, int cap);      // the tracks as drawn that a street's line crosses at its own level (six figures each: src/world.cpp)
int world_side_pieces(const RouteData& rd, double x0, double z0, double x1, double z1, double* out, int cap);      // (for the tools) the side tracks as drawn in a box, piece by piece (six figures each)
double world_tracks_clear(const RouteData& rd, const V3* pts, int n, double level);      // how near a line on the ground comes to the middle of a side track as drawn at its level
bool world_side_track_in(double x, double z, double tx, double tz, double hl, double hw);      // a drawn side track within the box about (x, z): hl along (tx, tz), hw across
bool world_side_track_height(const RouteData& rd, double x, double z, double& y);      // (diagnostic) the drawn height of the side track at a place
double world_side_rail_height(const RouteData& rd, int i);      // the height at which point i of the side tracks (BRANCH_RAILS) is drawn: cars standing on a side track stand at it
extern unsigned (*building_party)(const SceneBuilding& b, const float* pts);      // set by the world builder: its edges that lie in a neighbour's wall (scene.h, ScenePartyWall)
extern bool (*building_faces_street)(double x, double z, double nx, double nz, double len);      // set by the world builder: does a wall (its middle, its outward normal, its length) face a street?
extern double (*building_floor)(double x, double z);      // set by the world builder: the level a small building's floor is raised to there (a bridge tender's house: the deck's); far below ground: none
// close: modelled in full (windows, doors, chimney, shops seen into) however far it stands from the track; otherwise only
// where a train passes it closely (building_near_track), and elsewhere plain walls with a lamp or two and bare panes
// on the walls turned to the track
void building_emit(MeshBuilder& mb, const RouteData& rd, const SceneBuilding& b, const float* pts, V3 anchor, bool showConfidence, bool snow, MeshBuilder* lights, bool close = false);
void building_lean(bool on);            // the buildings emitted from now on are a lean section's (quality.h, leanPanes)
void building_sides(bool on);           // and those away from the track have their panes on every wall (far_city.h, sides)
// is the building passed closely by a train (within Quality::buildingNear of our track - 230 m at Ultra - or
// Quality::buildingNearLoop - 150 m - of the southbound line round the Loop)? lat: how far its middle lies to the right of our track
bool building_near_track(const RouteData& rd, const SceneBuilding& b, const float* pts, double* lat = nullptr);
// the plainest form of all, for the city beyond the two bends of the 'L' (far_city.h) where it stands far from the track; from: a place on the line that it is seen from
void building_far(MeshBuilder& mb, const RouteData& rd, const SceneBuilding& b, const float* pts, V3 anchor, V3 from, bool showConfidence, bool snow);
// a pool of lamplight lying on the ground round c (already relative to the mesh's anchor)
void light_pool(MeshBuilder& lt, V3 c, double radius, double strength);
void lamp_halo(MeshBuilder& lt, V3 c, double radius, double strength, int kind = HALO_BARE, V3 axis = V3{0, -1, 0});      // the glow round a lamp after dark (into a lamplight mesh); kind, axis: whether it shines all round or one way (gfx.h, halo)
