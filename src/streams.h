// The streams and rivers along the line north of Howard Street that are too narrow for the map to have an outline of them (2 January 2027; the project owner: "i'm more interested in what we've missed along our tracks than in
// the new land"; "Let's add the suggested water"): the Pike River, Kellogg, Bull, Barnes and Pettibone Creeks, the Skokie River and the North Branch above their lagoons, and a few that run into them. Each is a middle line with
// the height of its water and its width at every point (data/streams_1950.json, tools/build_streams.py). It lies in a channel of its own, which is cut into the ground's mesh in small pieces as a railroad's cutting is
// (src/world.cpp, dug_lay): beside the water a strip a little under it, and from there the bank, as steep as earth lies, up to the land, whatever its height; so a brook in a field has a low bank and one in a ravine its slopes.
// The water is a ribbon along the middle line, and runs on under every bank that is laid across it: our track's and a street's (each has a culvert there: mouth_make), another railroad's. The ground that things are set on,
// world_ground, does not know of the channel, as of no water: what stands in it or beside it is carried down by water_drop.
#pragma once
#include "world.h"
struct StreamLine { float x, z, y; int first, n; };         // its first point, and where its steps lie (STREAM_STEPS: from point to point x and z in decimetres, the height of the water in centimetres; the width there in decimetres)
extern const short STREAM_STEPS[][4]; extern const StreamLine STREAM_LINES[]; extern const int NSTREAM_LINES, NSTREAM_STEPS;
struct StreamSeg { float ax, az, ay, ah, bx, bz, by, bh, anx, anz, bnx, bnz; int line; };      // from a to b, downstream; ay: the water's height, ah: half its width; anx, anz: how far its edge lies to the right of the middle there (to the left as far)
const double STREAM_SHELF = 2.2, STREAM_UNDER = 0.15, STREAM_BANK = 0.6, STREAM_REACH = 24.0;      // the strip beside the water, its depth under the surface, the bank's slope; how far from the middle line the channel is asked for
int stream_segs(const StreamSeg** out);                     // all of them, laid out once (and after them the sides of the waters with an outline, below)
// The waters that have an outline of their own and stand over the lake, as a lagoon (src/world.cpp, water_setup): their banks are cut in the same way, from the outline out, and the ground in them lies under the water. Their sides
// lie in the same squares as the streams' pieces, as pieces without a width, line = -1 - the water's number here (and of one between docks anx says what it is: DOCK_WALL, DOCK_OPEN where it goes on into the lake, DOCK_ON into one without walls, DOCK_SHARED into another with them: that one is no bank at all; nor is, of one without walls, a side by which it goes on into another at its level); and a square wholly in one has one of its sides too, so that what is asked of a place there finds it.
// (wall: it lies between dock walls, and the land runs level up to them: Milwaukee's canals. The ground ends at the outline, no bank is cut, and nothing of its bed is laid)
struct StreamPool { const float* q; const float* y; int n; float x0, z0, x1, z1; bool falls; int first; bool wall; int open[3]; };      // (open: those of its sides where it goes on into a water without such walls, or -1) its outline's points, the height of the water at each, its bounds; where its sides begin (set here)
enum { DOCK_WALL, DOCK_OPEN, DOCK_SHARED, DOCK_ON };
// Where the walls end and the water goes on without them (DOCK_ON), at either bank: the corner, the way on along the water (n), the way in over the land along that side's line (r), and the way over the land across the wall (o). The land behind the
// wall stands level up to that line, where the wall turns in, and the other water's bank is cut from there on: cut from the corner out, it fell away behind the wall's last 8 m, and the water showed through the ground there.
struct DockEnd { float x, z, nx, nz, rx, rz, ox, oz; bool on; }; int stream_dock_ends(const DockEnd** out);      // (on: into such a water; else into the lake, or a river the shore's table has)
inline bool stream_behind(const DockEnd& e, double x, double z) { const double dx = x - e.x, dz = z - e.z; return e.on && dx * dx + dz * dz < 900 && dx * e.nx + dz * e.nz < 0; }
const double DOCK_DEEP = 2.2, DOCK_LAP = 0.1;                // how far its bed lies under the surface for what stands in it; how far out from the outline the ground's mesh ends, under the wall's coping (src/world.cpp, dock_walls)
int stream_pools_at(double x, double z, int* pool, double* off);      // those without walls that have a side near a place, at most six: their numbers, and how far it lies from the edge of each, less than 0 in it
double stream_dock(double x, double z, bool* open = nullptr);      // how far a place is from the nearest side of those waters: less than 0 in the water between them; 1e9 where none is near (within 24 m); open: that side is none with a wall
bool stream_quay(double x, double z);                       // on the land by one of those walls: it is the wide grid's own there, whatever the shore's table says; but not past the line where they end and the table's shore goes on
void stream_pools_are(const StreamPool* p, int n, bool (*holds)(int pool, double x, double z), bool (*isle)(int pool, double x, double z)); int stream_pools_got(const StreamPool** p);
const double STREAM_DEEP = 0.75;                             // how much deeper than at its bank the ground lies in one, from 5 m out
inline double stream_bed(double d, double y) { return y - STREAM_UNDER - m_min(STREAM_DEEP, d * 0.15); }      // the ground in one, so far from its outline
inline double stream_isle(double y, double land) { return m_max(y - STREAM_UNDER, land - 0.35); }      // and where an island stands in it
bool stream_in(double x0, double z0, double x1, double z1);      // may one's channel reach into this box
// The pieces that may reach a place (those of its square of 64 m): each(seg)
int stream_cell(double x, double z, const int** list);
inline double stream_foot(const StreamSeg& g, double x, double z, double& y, double& half) {      // how far a place lies from that piece's middle line; the water's height and half its width at the nearest place of it
    const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - x, ez = g.az + dz * u - z;
    y = g.ay + (g.by - g.ay) * u; half = g.ah + (g.bh - g.ah) * u; return m_sqrt(ex * ex + ez * ez);
}
inline double stream_allows(double d, double y, double half) { return m_max(y - STREAM_UNDER, LAKE_SURFACE + 0.04) + m_max(0.0, d - half - STREAM_SHELF) * STREAM_BANK; }      // how high the ground may stand so far from its middle (by the lake never under that one's surface, which lies beneath the land)
// (only: those of these pieces alone, as stream_near gives them for a square of the ground with its middle there, r from there to its corners, whose ground stands no higher than top: none, and nothing of it is cut)
int stream_near(double x, double z, double r, double top, int* list, int room);
double stream_cut(double x, double z, double y, double* most = nullptr, const int* only = nullptr, int n = 0, bool docks = true);      // the ground there: y, the land's, or the channel's where that lies lower (most: how high the channel's slope lets it stand there, whatever the land; 1e9 out of its reach; docks: false for the ground's mesh, which ends at a dock's wall)
// The banks of other railroads' tracks across or beside them, which stand in the channel: 1 in 1.5 from the ballast's foot down (given by src/world.cpp, which knows the tracks; asked for with the channel in stream_cut)
struct StreamBank { float ax, az, ay, bx, bz, by; }; const double STREAM_BANK_RUN = 1.5, STREAM_BANK_REACH = 20.0; void stream_banks_are(const StreamBank* b, int n); int stream_banks_got(const StreamBank** b);
inline double stream_bank(const StreamBank& g, double x, double z) {
    const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - x, ez = g.az + dz * u - z;
    return g.ay + (g.by - g.ay) * u - 0.45 - m_max(0.0, m_sqrt(ex * ex + ez * ez) - 2.4) / STREAM_BANK_RUN;
}
bool stream_at(double x, double z, double reach, double& off, double& level, double& half);      // the nearest water no more than reach away: how far its edge is (less than 0: in it), how high it stands, half its width; false: none
bool stream_wet(double x, double z);                        // is the place in the water of one
struct StreamLand { const V3* p; int n; double height(double x, double z) const; };      // a piece of the land as a fan of triangles from its first point, and how high it stands at a place (in that triangle, or by the nearest one's plane)
// The water of those pieces whose middle lies in the box. over: laid on that land, a little above it, where it is seen from so far that no channel is cut for it
void stream_ribbon(MeshBuilder& mb, double x0, double z0, double x1, double z1, V3 anchor, const StreamLand* over = nullptr);
