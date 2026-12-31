// What stands beside the track: roads, buildings and grade crossings, generated
// from map data by tools/build_scene.py. Everything is grouped by track section.
#pragma once
#include "base.h"

enum { ROAD_BRIDGE = 1, ROAD_TUNNEL = 2, ROAD_WITH_TRACK = 4, ROAD_BRICK = 8, ROAD_NO_WALKS = 16 };     // 4: the street the track lies in (Milwaukee): not drawn as a road, kept for its traffic; 8: paved in brick; 16: no sidewalks (tools/road_walks.py: nothing is built along it)
enum { ROAD_WATER = 4, ROAD_PATH = 5, ROAD_TRACK = 6 };       // 6: a cinder running track;       // 5: a gravel drive or walk in a cemetery or a park;       // kind 0 primary .. 3 residential; 4 is a watercourse, drawn the same way
// Grounds traced from period photographs (data/loyola_grounds_1950.json, tools/build_scene.py; src/world.cpp grounds_feature):
// 7 a concrete walk, 8 an asphalt drive (width: their width); 9 paving, its points taken three at a time as triangles cut to
// the wide grid's own, width the lift above the ground in cm, flags the surface (0 concrete, 1 a tennis court, 2 white line
// paint, 3 a beach's sand, on the ground as the tiles draw it); 10 bleachers: their front line (two points), width their
// depth, flags their rows; 11 a floodlight pole: its foot and the point it is turned to, width its height; 12 a fence along
// the points, width its height, flags 1 a wire fence, 2 a tennis net; 13 a seawall along the points, the lake on the side
// cross(up, the way they run). None of them carries traffic.
enum { ROAD_WALK = 7, ROAD_DRIVE = 8, ROAD_PAVED = 9, ROAD_BLEACHERS = 10, ROAD_POLE = 11, ROAD_FENCE = 12, ROAD_SEAWALL = 13 };
struct SceneRoad { int first, n; float width; unsigned char kind, flags; };
enum { B_HOUSE, B_FLAT, B_APARTMENT, B_STORE, B_INDUSTRIAL, B_GARAGE, B_CIVIC };
enum { M_MASONRY, M_FRAME, M_STUCCO };
// confidence 1-5: how sure we are this stands for a real building of about 1950
// (5 is kept for buildings modelled by hand from photographs or drawings)
// src: what the building rests on, as tags that do not exclude one another (tools/sources.py has
// the same values and says what each means). Low byte: why we take it that a building stood here
// about 1950. High byte: what its outline and look rest on. SRC_INVENTED marks a reconstruction.
enum { SRC_RECORD = 0x0001, SRC_DISTRICT = 0x0002, SRC_AIR = 0x0004, SRC_MAP = 0x0008, SRC_WRITTEN = 0x0010, SRC_ASSUMED = 0x0020,
       SRC_OUTLINE_TODAY = 0x0100, SRC_RECORD_TYPE = 0x0200, SRC_OUTLINE_AIR = 0x0400, SRC_PHOTOS = 0x0800, SRC_DRAWINGS = 0x1000, SRC_DESCRIBED = 0x2000, SRC_INVENTED = 0x8000 };
struct SceneBuilding { int first, n; unsigned char type, levels, material, confidence; unsigned short year, seed, src; };
// A flat-roofed building's walls that lie in a neighbour's as high or higher (tools/neighbours.py): the building by its first point, its edges as bits. Its parapet steps in along them (src/buildings.cpp, PARTY_IN)
struct ScenePartyWall { int first; unsigned edges; };
struct SceneTree { float x, z; unsigned char size, seed; };                     // size: height in half metres
enum { STATION_CUT, STATION_GRADE, STATION_MAIN, STATION_STOP, STATION_L, STATION_L_STOP, STATION_ALT_STOP, STATION_LOCAL, STATION_HALT, STATION_STREET, STATION_TERMINAL, STATION_CLOSED };   // CLOSED: an 'L' station shut, its platforms still standing: drawn, and no train's stop; HALT: low platforms and a shelter (the Wisconsin locals); STREET: a car stop in the street; TERMINAL: the Milwaukee terminal;   // LOCAL: an open local station the Electroliners ran past;   // ALT_STOP: on the southbound line round the Loop (s is its place along that line);   // the last two: an 'L' station on the four-track main line, run past or called at;   // the last two are open: s is where the front of a train stands   // local stations closed 3/27/48: platforms in the cut below a street bridge, or beside a crossing
struct SceneOver { double s; float ux, uz; };            // a street carried over our track on a bridge
// A station as the period air photographs have it (data/stations_1950.json, tools/stations_1950.py, tools/build_scene.py; 29 December
// 2026). A stretch of the line: from a to b along it (b > a: there is one); d: how far its side towards the track stands from the
// middle of the nearer track, w: how deep it is behind that (both zero: as its kind draws it).
struct StationSpan { double a = 0, b = 0; float d = 0, w = 0; };
// s: where the front of a northbound train stands (an 'L' station: the near end of its platform). The fields after the name are
// zero for a station placed by its kind's rule (src/world.cpp plats_init, src/sim.cpp build_stations), and the generated rows leave
// them out. With a record (east or west has a stretch): its platforms are those two and no others, each from where to where the
// photograph has it: east of the tracks the northbound trains', west of them the southbound trains'; south: where the front of a
// southbound train stands; house: the station house, on the side `side` (+1 east of the tracks, -1 west; the stand-in house
// stands on that side where no house is given); shelter: an open-fronted shed at the back of the platform on the side
// `shelterSide`; canopy: a roof on posts over the platform on the house's side; lot: a lot of cars on the house's side.
// form: STATION_STAGGERED the two platforms lie either side of the street, each before it for its trains; STATION_TWO_ROOFS
// the house's stretch is two buildings end to end; STATION_LOT_SEEN the lot is on the photograph (not the stand-in every
// wayside station has): it lies there whatever the fields' table has on that ground.
enum { STATION_STAGGERED = 1, STATION_TWO_ROOFS = 2, STATION_LOT_SEEN = 4 };
struct SceneStation { double s; int kind; const char* name;
                      double south = 0; StationSpan east = {}, west = {}, house = {}, shelter = {}, canopy = {}, lot = {}; int side = 0, shelterSide = 0, form = 0; };
inline bool station_recorded(const SceneStation& st) { return st.east.b > st.east.a || st.west.b > st.west.a; }
// where the front of a southbound train stands at a station north of Howard Street: 40 m short of the northbound train's place,
// or where its record has it (a short platform, or the southbound one of a staggered pair)
inline double station_south(const SceneStation& st) { return st.south > 0 ? st.south : st.s - 40; }
// a signal of the line north of Howard Street, each for one direction (CERA Bulletin 107's track maps, data/cera107_track.json): dir +1 governs
// northbound trains and stands on the right of their track, -1 southbound; kind: an automatic block signal (one three-light head, a number
// plate), an interlocking home or absolute signal (two heads), a manual-block signal at a tower (two heads), an approach signal to an
// interlocking (one head)
enum { SIGNAL_AUTOMATIC, SIGNAL_HOME, SIGNAL_MANUAL, SIGNAL_APPROACH };
struct SceneSignal { double s; int number; int dir, kind; };
// a street that carries traffic: points are x, z, bridge flag; kind 0 primary .. 2 tertiary; density 0-255:
// how built up it is (buildings within 120 m, eight to the unit per 100 m of street)
struct ScenePath { int first, n; unsigned char kind, density; };
// a street intersection: centre, the main street's direction (a) and the cross street's (b), their half
// widths; ctrl 0 none, 1 stop signs (on approaches along a if stopA, along b if stopB), 2 a traffic signal
struct SceneJunction { float x, z, ax, az, bx, bz, aw, bw; unsigned char ctrl, stopA, stopB; };
// where a traffic path meets a signal or a stop sign: d along the path; axis 0 (a) or 1 (b); kind 1 stop, 2 signal
struct SceneTCtl { int path; float d; int junction; unsigned char axis, kind; };
// a parking lot: centre, direction of its long side, half length and half width, cars standing in it
struct SceneLot { float x, z, ux, uz, hl, hw; unsigned char ncars, seed, police; };      // (police: so many of the cars are the police's)
// a level crossing of our line: s along it, the street's direction and width; prot what guards it: 0 automatic gates with
// flashers, 1 an automatic wigwag, 2 automatic flashers and no gates (tools/cera_tracks.py, from CERA Bulletin 107's maps), 3 gates
// worked by hand by a gateman (the Ravenswood's): as 0, but nothing flashes
struct SceneCrossing { double s; float ux, uz, width; const char* name; int prot; };
// a tower of a high-tension line beside the track; next: the tower its wires run on to (-1: none); flags: 1 it carries a
// catenary bridge (the power company's line on the Skokie Valley strip, beside the east track), 2 its place is ASSUMED,
// 4 not a tower but a take-off gantry in a substation, where a line's conductors come down (tools/power_yards.py)
struct SceneTower { float x, z; int next, sec, flags; };
// one of the railway's substations: a brick converter house and a fenced transformer yard, centred at x, z; ux, uz the
// line's direction there; side +1 to the right of our track, -1 to the left; flags 2 its place is ASSUMED
struct SceneSub { float x, z, ux, uz; int sec, side, flags; const char* name; };
// one of the power company's substations: a fenced switchyard, its outline n points (x, z) in ypts from first; the
// rectangle that best fits it centred at x, z, its long side along ux, uz, hl by hw half lengths (0.2.44)
struct SceneYard { float x, z, ux, uz, hl, hw; int sec, flags, first, n; };
// open land with its own look: a cemetery (kind 0) or a park (1), as a polygon of n points (x, z) from first, and its bounds
struct SceneArea { int first, n, kind; float x0, z0, x1, z1; };     // (kind 2: a pond, 3 a schoolyard, 4 a playing field; where they overlap the first in the list holds)
// a grave marker: 0 a headstone, 1 an obelisk, 2 a pillar, 3 a small mausoleum; h in twentieths of a metre, rot in 256ths of a turn
struct SceneStone { float x, z; unsigned char type, h, rot; };
// a triangle of a water body's flat surface (or of the apron outside its outline); area: its SceneArea
struct SceneWaterTri { float x0, z0, x1, z1, x2, z2; int area; };
// Other tracks that joined or crossed the route (tools/build_branches.py): a point of one, with its
// rail height, the point it runs on to (-1 at the end) and the section it is built with.
// kind: 1 on the steel 'L' structure, 2 a bent stands here, 4 a yard track lying on the ground as it is.
struct SceneRail { float x, z, y; int next, sec, kind; };
extern const SceneRail* BRANCH_RAILS; extern int NBRANCH_RAILS;      // every line's side tracks, in one list (src/gen/branches.cpp)
// The section that draws a point on the line in use: its own .sec on the main line, BRANCH_SEC's on another line
// (src/line.cpp). RAIL_NOSEC: on this line it is no side track (out of its reach, or the line's own track beyond the
// junction, which the other line sees as a side track). A track is on a line's list from end to end or not at all.
extern const short* BRANCH_SEC;
const int RAIL_NOSEC = -1000;
inline int rail_sec(int i) { return BRANCH_SEC ? BRANCH_SEC[i] : BRANCH_RAILS[i].sec; }
inline bool rail_here(int i) { return rail_sec(i) != RAIL_NOSEC; }
// What carries a junction of the 'L' and lies between its tracks (tools/tower18.py, src/gen/junctions.cpp; the same on
// every line). A bent: its two columns, how far the cross girder runs on beyond each, the rails' height there, which of
// the columns stand (1 the first, 2 the second), and the section it is built with. A piece of floor: a triangle, the
// rails' height, its kind (0 the deck's steel, 1 planking). Along the route, where a junction's bents carry our own
// track and the route sets none of its own (from, to). And Tower 18 itself: x, z, the rails' height, the way east along
// Lake Street (x, z), its section.
struct JunctionBent { float px, pz, qx, qz, oa, ob, y; int cols, sec; };
struct JunctionFloor { float x0, z0, x1, z1, x2, z2, y; int kind, sec; };
extern const JunctionBent JUNCTION_BENTS[]; extern const int NJUNCTION_BENTS;
extern const JunctionFloor JUNCTION_FLOORS[]; extern const int NJUNCTION_FLOORS;
extern const float JUNCTION_ZONES[][2]; extern const int NJUNCTION_ZONES;
extern const float TOWER18[6]; extern const float TOWER8[6];
// A cross-span wire of the North Shore's Harrison Street yard in Milwaukee (tools/harrison_yard.py, in src/gen/branches.cpp):
// from (ax, az) to (bx, bz), the section that draws it, and ends: bit 0 end A is an eyebolt in a building's wall (else a
// wooden pole), bit 1 the same for end B. Every track of the yard (flag 262144) that it crosses hangs its wire from it.
struct YardSpan { float ax, az, bx, bz; int sec, ends; };
extern const YardSpan HARRISON_SPANS[]; extern const int NHARRISON_SPANS;
// A car standing in that yard (src/sim.cpp draws it): its truck centres, the east one first, at the top of its rails; which of
// the North Shore's standard steel cars it is.
struct YardCar { float ax, ay, az, bx, by, bz; int type; };
extern const YardCar HARRISON_CARS[]; extern const int NHARRISON_CARS;
// A platform of one of the old elevated lines (tools/old_l.py): the ends of its middle line, rail height there, half its
// width, the section that draws it, and flags: 1 a canopy, 2 or 4 a railing along its left or right edge, 8 on posts, 16 a stair
struct ScenePlat { float ax, az, bx, bz, y, half; int sec, flags; };
extern const ScenePlat OLD_PLATS[]; extern const int NOLD_PLATS;
extern const ScenePlat* NSL_PLATS; extern int NNSL_PLATS;      // the North Shore's branch stations (tools/nsl_branches.py): flag 32 a low platform, 64 a station building behind it
extern const float NSL_THIRD_TRACK[2];
extern const float OUTER_PAIR[3];
extern const float SUBWAY_PORTAL[7];      // the subway's portal at 13th Street (tools/old_l.py)
extern const float SPLIT_BENTS[2];
extern const float ROOSEVELT_POCKET[5];   // Roosevelt Road's centre track (tools/old_l.py): switches from, to; distance from ours; the track from, to      // Chicago Avenue to Armitage: where the outer (local) tracks stand outside ours, and how far
struct SceneData {
    int nsec;
    const int* roadSec; const SceneRoad* roads; const float* rpts;         // roadSec[nsec + 1]: first road of each section
    const int* bldSec; const SceneBuilding* blds; const float* bpts;
    const int* treeSec; const SceneTree* trees;
    int ncross; const SceneCrossing* cross;
    int nstations; const SceneStation* stations;
    int nsignals; const SceneSignal* signals;
    int npaths; const ScenePath* paths; const float* ppts;
    int novers; const SceneOver* overs;
    const int* lotSec; const SceneLot* lots;
    int ntowers; const SceneTower* towers;
    int nareas; const SceneArea* areas; const float* apts;
    const int* stoneSec; const SceneStone* stones;
    const int* wtriSec; const SceneWaterTri* wtris;                       // wtriSec[nsec + 1]
    int njunctions; const SceneJunction* junctions; const int* junctionSec;
    int ntctls; const SceneTCtl* tctls;
    int nsubs; const SceneSub* subs;
    int nyards; const SceneYard* yards; const float* ypts;
    int nparty; const ScenePartyWall* party;                             // (in the order of the buildings)
};
extern const SceneData scene_howard_dempster;
