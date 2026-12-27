// The farm land along the line about 1950 (src/gen/fields.cpp, traced from the period air photographs by tools/trace_fields.py).
// There is one ground, not a field laid on another: each triangle of the ground, of the far tiles and of the strip beside the
// track alike, is cut along the edges of the fields that pass through it, and each piece drawn in the colour of the field it
// lies in (field_tri). A field's colour goes by the field and the place alone, so the tiles and the strip, which overlap
// (world.cpp), show the same. Beside the track the crops stand on that ground in rows, each piece of a row on the triangle it
// grows from (field_rows): it has its section by that, and no two sections have the same.
#pragma once
#include "gfx.h"

enum { CROP_PASTURE, CROP_HAY, CROP_OATS, CROP_CORN, CROP_VEG, CROP_WOODS, CROP_YARD, CROP_STREET, CROP_SLAB, CROPS };      // tools/trace_fields.py: the same order
struct FieldRec { unsigned char crop, way; signed char turn; };         // way 1: its rows run about north and south, 0 east and west; turn: how far off that, twentieths of a degree. The first is no field
struct FieldEdge { short x0, z0, x1, z1; unsigned short l, r; };         // a piece of a boundary, tenths of a metre from FIELD_FROM of its 256, and the fields on its left and right (0 none); above l's 14th bit the row of trees along it (1 loose, 2 close)
struct FieldRow { int from, every, n; const unsigned char* wide; };      // the railroad's own land: how far it reaches left and right of our track, eighths of a metre, every so many metres along it

void fields_season(int day, bool snow, double green);                    // the day of the year the crops stand at (0: early July), and how green the grass is on it (world.h, Season)
bool fields_in(double x0, double z0, double x1, double z1);              // could any field lie in this box?
int field_at(double x, double z);                                        // the field a place lies in, 0 none
int field_crop(int f);
Col field_land(int f, double x, double z);                               // the colour of a field's ground at a place in it
Col fields_far();                                                        // the country's colour on the day from far off: all the fields and woods together
bool field_box(int f, double& x0, double& z0, double& x1, double& z1);
bool field_tree_row(int k, double& x0, double& z0, double& x1, double& z1, int& thick);      // the k-th boundary with a row of trees along it (false: no more)
double field_edge_near(double x, double z, double most);                 // how far off the nearest boundary is, up to `most`
double fields_railroad(double s, int side);                              // how far the railroad's own land reaches on that side of our track there (0: not known)

// The farm fences on the boundaries (src/gen/fences.cpp, made by tools/field_fences.py): a mark to each edge, 0 for none: 1 a fence on it, 2 and 4 the post at its start and at its end is
// this edge's to set (edges that meet share one), 8 and 16 a corner's stout one, 32 and 64 the fence goes on from there to the railroad's own; and the openings in them
struct FenceGap { int edge; unsigned short a, b; };                      // tenths of a metre along the edge; b's top bit: a farm gate hangs in it
struct RailFence { int side, s0, s1; };                                  // a stretch of the railroad's own fence, on the edge of its land left (-1) or right of our track, tenths of a metre along the line
extern const RailFence RAIL_FENCE[]; extern const int NRAIL_FENCE;
struct FenceRun { double x0, z0, x1, z1; int end0, end1; bool gate; };   // a stretch of fence; what stands at its ends: 0 nothing of its own, 1 a post, 2 a stout one, and 4 more where it goes on to the railroad's fence
bool fences_fit();                                                       // were they made for these very fields? (tests/test_main.cpp; if not: tools/field_fences.py)
int fences_in(double x0, double z0, double x1, double z1, int* out, int most);      // the edges with a fence on them in this box
int fence_runs(int edge, FenceRun* out, int most);                       // what stands along one, in order

// A mesh's ground as it is laid: which of its vertices have been made again in a field's colour.
struct FieldMesh { MeshBuilder* mb; V3 anchor; struct Again { int field; u32 v; int next; }; Vec<int> head; Vec<Again> list; void release() { head.release(); list.release(); } };
// Lay one triangle of the ground (three vertices of the mesh, wound as they come, and where they lie in the world). Gives the
// field it lies in, 0 if in none, -1 if it lies in more than one or partly in one
int field_tri(FieldMesh& m, const u32 ix[3], const V3 P[3]);

// A triangle of the strip with a field on it; N: the ground's own light at its corners; out: how far each corner is from the track; brk: which of its sides the ground breaks off at (1, 2, 4)
struct RowTri { V3 P[3], N[3]; float out[3]; int field, brk; };
void field_stand(MeshBuilder& mb, V3 anchor, const RowTri& t);           // oats and hay: one level cover
void field_rows(MeshBuilder& mb, V3 anchor, const RowTri& t);            // corn and the like in rows, shocks, and the swells on a stand

// what the cutting met with that it could not cut (tests, tools/shot.cpp): triangles left whole, faces of two labels, faces not cut up cleanly
struct FieldFaults { long cut, whole, odd, labels, ears; double areaIn, areaOut; };
extern FieldFaults FIELD_FAULTS;
extern bool FIELDS_OFF;                                                  // (the tools: the ground as it is without them)
