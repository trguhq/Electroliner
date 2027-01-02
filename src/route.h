// A route: the track centre line at even stations, with ground heights either side.
// x = east, y = up (metres above datum), z = south. Distances along the track are "s".
#pragma once
#include "base.h"
#include "cnw_bank.h"

enum { SPAN_BRIDGE, SPAN_UNDERPASS };
struct RouteSpan { double s0, s1; int kind; };
struct RouteStop { const char* name; double s; };
struct RouteData {
    const char* name;
    double lat0, lon0;      // geographic position of the local origin
    double step;            // station spacing, m
    int n;                  // stations
    const double* pts;      // n * (x, y, z); y is top of rail
    int noffs;
    const float* offs;      // lateral offsets, m, + = right of travel
    const float* ground;    // n * noffs ground heights
    int nspans; const RouteSpan* spans;
    int nstops; const RouteStop* stops;
    // the wide ground: heights on a square grid, decimetres above gbase
    // Each row holds only the columns near the line: row j has grown[j] values from column
    // grow0[j], starting at grid[growoff[j]] (none, perhaps, in another line's than the main
    // one: what the main line holds is in no other's, tools/one_ground.py). Outside them the
    // ground is another line's, if one holds it, and else the row's end value carries on.
    double gx0, gz0, gstep; int gnx, gnz; double gbase; const short* grid; const int* growoff; const short* grow0; const short* grown;
    // Other tracks beside ours, as lateral offsets (negative: to the left), three per
    // station, TRACK_ABSENT where there is none: the second track of the Skokie Valley
    // line; tracks 3, 2 and 1 of the four-track 'L' south of Howard Street.
    const float* trk;
    const float* sb;        // the lateral offset of the line southbound trains take
    // Round the Loop southbound trains go another way (Wells and Van Buren Streets): for
    // altS0 < s < altS1 they are on this line instead, nalt points (x, y, z) evenly spaced.
    int nalt; double altS0, altS1; const float* alt;
};
const double TRACK_ABSENT = 900.0;
const int ROUTE_TRACKS = 3;
double route_track(const RouteData& rd, double s, int k);     // >= TRACK_ABSENT if there is none there
double route_southbound(const RouteData& rd, double s);
// A passing track beside one of the main tracks (src/gen/passing.cpp; laid as a side track from CERA Bulletin 107's maps by
// tools/cera_tracks.py). A row of the list: from, to along the line; the side (+1 east of the northbound main, -1 west of the
// southbound); the ends joined to the main (1 the south, 2 the north, 3 both); how far outside its main it lies; the length
// over which it draws out to that from a joined end. The trains ride it exactly as the tool lays its rails.
enum { PASS_A, PASS_B, PASS_SIDE, PASS_ENDS, PASS_OFF, PASS_TURN, PASS_N };
double route_passing_lat(const RouteData& rd, double s, const float* row);      // metres right of our track; its main's own line outside from..to
extern const float* route_aside;       // the passing track the player's train is ordered into (src/nsl.cpp sets it), or null
double route_player_southbound(const RouteData& rd, double s);
// Milwaukee: the crossover between the two tracks on the north end of the 6th Street viaduct (the
// "Express Station Crossover" of CERA Bulletin 107's map 27), in metres beyond ROUTE_STREET0. A
// train that has changed ends at the terminal comes back down the track it went up and crosses
// here to the southbound track (route_turned, set where the train changes ends).
const double TERMINAL_XO_A = 4030, TERMINAL_XO_B = 4100;
const double TERMINAL_PLATFORM_A = 4338;      // m beyond ROUTE_STREET0: where the Milwaukee terminal's platforms begin, clear of Clybourn Street's north walk
extern bool route_turned;
// The player's train on the track of the other direction: after a change of ends out on the line it stands where it stood
// and runs that track the other way (0.3.25; until then it was at once on the track beside). Set and cleared by the
// simulator where the ends are changed (src/sim.cpp, change_ends); never within the Loop, where the two ways are two lines.
extern bool route_wrong;
// At Roosevelt Road a train is turned on the centre track: 1 while it runs south into it from the southbound
// track, 2 while it comes north out of it to our northbound track (set by the sim's turning routine).
extern int route_pocket;
extern const float ROOSEVELT_POCKET[5];      // (tools/old_l.py: switches from, to; the centre track's distance from ours; the track from, to)
double route_pocket_lat(const RouteData& rd, double s, double running);
double route_terminal_xo(const RouteData& rd, double s);      // the crossover's own line: metres right of our track
double route_player_northbound(const RouteData& rd, double s);
double route_left(const RouteData& rd, double s);              // the leftmost track
// Distance along the route of the old zero of the Skokie Valley line at Howard Street:
// places known by their distance from there are written ROUTE_HOWARD + distance.
extern const double ROUTE_HOWARD;
extern const double ROUTE_SUBWAY_PORTAL; // where the State Street subway's tracks come up onto the middle pair, north of Armitage
extern const double ROUTE_STREET0;       // Milwaukee: from here to the end the track lies in the street (Harrison Avenue)
extern const double ROUTE_STATE_LINE;    // the Illinois-Wisconsin line
extern const double ROUTE_SOUTH0;        // where the line began before the South Side 'L' was added behind Roosevelt Road (650 m south of that station): distances once measured from the start are measured from here
struct Frame { V3 p, t, r, u; };    // position, tangent, right, up

double route_length(const RouteData& rd);
Frame route_frame(const RouteData& rd, double s);
bool route_alt_frame(const RouteData& rd, double s, Frame& f);     // the southbound line round the Loop at s, facing the way s grows; false outside it
double route_ground(const RouteData& rd, double s, int k);
// 1 on a bridge, falling to 0 over `margin` metres beyond its ends
double route_bridge_weight(const RouteData& rd, double s, double margin);

// The lake's edge of June 1950 where the fill for Lake Shore Drive has moved it since, Foster to Hollywood Avenue
// (src/shore1950.h): within this box of the world (x0, z0, x1, z1) the wide grid's nodes are the beach and the lake's bed of
// 1950 in place of today's fill.
extern const double SHORE50_BOX[4];
int shore1950_node(const RouteData& rd, double x, double z, int stored);      // a node there, decimetres above gbase
// What the shore of 1950 makes of (x, z): 0 nothing (or not there), 1 the land behind it (today's), 2 its beach, 3 its lake;
// *w how fully (1 along the stretch, falling to 0 beyond its ends)
int shore1950_zone(double x, double z, double* w = nullptr);
// the edge of the land and the water's edge at v of the shore's frame (src/shore1950.h), as u
void shore1950_lines(double v, double& land, double& water);
// A street's subway through railway banks, which the wide grid cannot show: its nodes stand 25 m apart and catch the tops of
// the banks either side of the gap the street runs through, so the banks crossed the street as humps and the street rode
// over them, up under the bridges. One place (0.2.83): Skokie Boulevard under the Chicago & North Western and under the
// lead of the Oakton interchange, 20.5 mi, from 300 m west of our line to the edge of our own track's ground. Within this
// box of the world (x0, z0, x1, z1) the nodes about the street's middle line are brought down to the subway's floor
// (src/route.cpp).
extern const double SUBWAY_BOX[4];
int subway_node(const RouteData& rd, double x, double z, int stored);         // a node there, decimetres above gbase
// How far (x, z) lies from the street's middle line where it passes under the two bridges west of our line (and between
// them); 1e9 anywhere else. For what stands on a track above it: no leg of a bridge in the roadway.
double subway_street(double x, double z);
// A node west of the columns a row holds, in the city beyond the two bends at North Avenue and Halsted Street (src/far_city.h): its own level there, decimetres above gbase, in place of the row's end
// value carried on (which where the row ended in the river had the river's level a kilometre wide). East of FAR_EAST between Oak Street and the river the rows hold nothing but such a value as well: the shore and the lake
// of 1950 in its place (over).
int far_ground_node(const RouteData& rd, double x, double z, int stored, bool over = false);
extern const double FAR_EAST[3];      // x from, z from and to
extern const double FAR_PARK[4];      // x and z from, x and z to: about Riverview Park that net's level holds for every line, whatever the line's own grid has there: the park brings its own ground, which stands 0.7 m over it (src/riverview.cpp)
bool far_ground_own(double x, double z);      // a node whose level is that net's: it is the lake where it lies under the lake's surface as drawn, and land, a beach, from there up
// The ground is held once for all lines (tools/one_ground.py): the height at a corner that this line's own rows do not hold and another line's do, decimetres above this one's gbase (false: none holds it). src/line.cpp
bool ground_elsewhere(const RouteData& rd, double x, double z, int& h);
// one node of the wide grid (decimetres above gbase): this line's own, or another line's, or the nearest that is stored in the row
inline int grid_at(const RouteData& rd, int i, int j) {
    const double x = rd.gx0 + i * rd.gstep, z = rd.gz0 + j * rd.gstep;
    j = j < 0 ? 0 : j > rd.gnz - 1 ? rd.gnz - 1 : j;
    int k = i - rd.grow0[j]; const bool west = k < 0, out = west || k > rd.grown[j] - 1; k = west ? 0 : out ? rd.grown[j] - 1 : k;
    int h = rd.grid[rd.growoff[j] + k]; const bool park = x >= FAR_PARK[0] && z >= FAR_PARK[1] && x <= FAR_PARK[2] && z <= FAR_PARK[3];
    if (out && !park && ground_elsewhere(rd, x, z, h)) {} else if (west || park) h = far_ground_node(rd, x, z, h); else if (x >= FAR_EAST[0] && z >= FAR_EAST[1] && z <= FAR_EAST[2]) h = far_ground_node(rd, x, z, h, true);
    if (x >= BANK_BOX[0] && z >= BANK_BOX[1] && x <= BANK_BOX[2] && z <= BANK_BOX[3]) return bank_node(rd, x, z, h);
    if (x >= SUBWAY_BOX[0] && z >= SUBWAY_BOX[1] && x <= SUBWAY_BOX[2] && z <= SUBWAY_BOX[3]) return subway_node(rd, x, z, h);
    if (x < SHORE50_BOX[0] || z < SHORE50_BOX[1] || x > SHORE50_BOX[2] || z > SHORE50_BOX[3]) return h;
    return shore1950_node(rd, x, z, h);
}
// ground height from the wide grid at world (x, z)
double grid_height(const RouteData& rd, double x, double z);
// nearest point of the track to (x, z): distance along it and offset to the right
void route_locate(const RouteData& rd, double x, double z, double& s, double& lat);
extern const double STRIDE_LONG;      // (two points of a track lie at most so many of its steps apart: what route_locate steps over goes by it)
// A length of a line's track: n stations of rd from the first-th on, that one at s0 along the line. track_off: the nearest place of it to (x, z), how far along the line and how far off (every 40 m of it is looked at)
struct TrackPart { const RouteData* rd; double s0; int first, n; };
double track_off(const TrackPart& T, double x, double z, double& s);

extern const RouteData route_howard_dempster;
extern int LINE_GEN;                // counts the lines put to use (src/line.cpp): what is worked out once for a route is worked out again for each
