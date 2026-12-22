// Switch (interlocking) towers along the lines: one tower drawn from a row of settings (src/switch_tower.cpp), and the rows
// themselves (src/gen/switch_towers.cpp, made by tools/build_switch_towers.py from data/switch_towers*.json).
//
// Tower 18 (Lake and Wells Streets) is not one of them: it keeps its own model (src/tower18.cpp), from which this one was
// made general.
#pragma once
#include "gfx.h"
#include "route.h"

// An opening in a wall: along the wall from its left end as seen from outside (u0 to u1) and up it, above the lower floor
// (y0 to y1); nx sashes side by side, each of ny lights one above the other; a door's panelled part reaches up to `solid`
// (0: glass from the bottom; at or above y1: a door with no glass).
struct SwtHole { float u0, u1, y0, y1; unsigned char nx, ny; float solid; };
// The four sides, in the order the walls are gone round. A tower's own east is the way nearest east along or square to the
// track beside it, and its sides are named by the compass from that: its "north" wall is the one that looks most nearly north.
enum { SWT_S, SWT_E, SWT_N, SWT_W };
// What it stands on: the 'L' structure's steel, its floor at track level (planking, floor beams to the track's girders);
// hung off the side of the structure on brackets; the ground; a platform's canopy (on legs down to the platform); its own
// legs over the ground; a station platform or its end (its floor the platform's deck).
enum { SWT_ON_STRUCTURE, SWT_ON_CANTILEVER, SWT_ON_GROUND, SWT_ON_CANOPY, SWT_ON_POSTS, SWT_ON_PLATFORM };
enum { SWT_ROOF_HIP, SWT_ROOF_GABLE, SWT_ROOF_FLAT, SWT_ROOF_SHED };
enum { SWT_CLAD_WOOD, SWT_CLAD_METAL, SWT_CLAD_BRICK, SWT_CLAD_CONCRETE, SWT_CLAD_STUCCO };
enum { SWT_MACHINE_DESK, SWT_MACHINE_FRAME, SWT_MACHINE_PANEL };      // a desk-high case with small levers in a row (electro-pneumatic, electric); a frame of tall levers (mechanical); a cabinet with the track diagram on its face and miniature levers on the diagram (the panels of 1943)
const float SWT_ON_THE_GROUND = -1000.0f;      // a tower on the ground whose record gives no floor level: 0.3 m over the highest ground under it

struct SwitchTower {
    const char* name;
    float x, z, rail;                    // the building's middle in the world; top of rail beside it
    float ex, ez;                        // its own east (a unit way); its south is (-ez, ex)
    short sec[2];                        // the section that draws it on each line (scene.h, RAIL_NOSEC: none)
    unsigned char stand;                 // what it stands on (SWT_ON_*)
    float floor;                         // the lower floor against the top of rail (on the ground: no lower than 0.15 m over the highest ground under it; SWT_ON_THE_GROUND: none given)
    float rise;                          // on the ground: how far its record has the ground under the lower floor (the concrete base's height); where the model's ground lies far lower (a tower between tracks the model carries on steel) the base and the steps go down no further than this
    float we, ws;                        // its plan (the operating storey's), along its own east and its own south
    float lowIn[4];                      // how far the storeys below stand in from it on each side (a room that overhangs its shaft)
    float y1, yb, yh, ye;                // above the lower floor: the upper floor (0: one storey), the upper windows' sill and head, the eaves
    unsigned char roof, ridgeE, seams;   // SWT_ROOF_*; the ridge along its own east (else along its south); standing seams drawn
    unsigned char fall;                  // a shed roof falls toward this side
    float pitch, overhang;               // rise for each metre of run; the eaves' overhang
    unsigned char clad;                  // SWT_CLAD_*
    Col body, body2, trim, sash, roofc;  // the walls below; the operating storey's walls; the woodwork; the sashes; the roof
    SwtHole up[4][6]; unsigned char nup[4];        // the operating storey's openings, side by side: windows, and the door at a stair's head
    SwtHole low[4][3]; unsigned char nlow[4];      // the lower storey's: windows (dark panes) and doors
    signed char baySide;                 // a bay on the upper storey of this side (-1: none), from bayU0 to bayU1 along its wall,
    float bayU0, bayU1, bayDepth, bayCant;         // this deep, its ends canted over this length (0: square)
    SwtHole bayFront, bayEnd;            // the openings in its front and in each end (nx 0: none)
    unsigned char stair;                 // an outside stair: 0 none, 1 open under, 2 boarded in under
    float stTop;                         // the level its head stands at, above the lower floor: the upper floor's, or 0 (steps up to a lower floor raised over the ground)
    float stA, stB, stFa, stFb, stLand;  // the head of its flight (in the tower's frame), the way it comes down, the landing's length behind the head
    signed char stTurn;                  // 0 one flight; +1 or -1: a lower landing and the last steps turned to one side of the way down or the other
    signed char stWall;                  // 0 the door's wall stands behind the landing; +1 or -1: beside it, on that side of the way down (the flight runs along the wall)
    unsigned char chimney; float chA, chB;         // 0 none, 1 an iron stovepipe through the roof, 2 a brick stack; where (the stove stands under it)
    signed char awnSide[4]; float awnU0[4], awnU1[4], awnOut[4];      // awnings over windows (-1: none): side, from, to, how far out the wall they start (a bay's depth)
    Col awnc; unsigned char awnPlain;    // their colour; plain (sheet metal, a pent roof) and not striped canvas
    const char* sign; signed char signSide; float signU, signY;       // a name board (null: none): its middle along the wall, its height
    float dk[4], dk2[4];                 // the deck round it at the lower floor's level: a from, to; b from, to; and a second under a stair that runs out beyond it (no width: none)
    unsigned char dkRail;                // a railing along the sides of the deck whose bit is set
    signed char dkTrack; float dkReach, dkReach2;  // the side the nearest track is on; how far beyond the deck its beams run to that track's girder, and to one on the far side (0: none)
    unsigned char dkCols;                // columns down to the ground under its far edge (1) or under both (2)
    unsigned char lit;                   // manned after dark: the room's lamps burn
    unsigned char machine, levers; signed char machSide; float machU0, machU1;     // SWT_MACHINE_*; against this wall, from, to (along it)
    signed char deskSide; float deskU0;  // a desk against this wall (-1: none) from here
    unsigned char nlamps; float lampA[2], lampB[2];                   // lamps hung from the ceiling
    unsigned char nout; float outA[2], outB[2], outY[2], armA[2], armB[2];        // lamps outside on goosenecks: where the bulb hangs, where the arm leaves the wall
    signed char shedSide; float shedU0, shedU1, shedDepth, shedH;     // a lean-to against the lower storey (-1: none)
    unsigned char shedFlat, shedWin[3];  // not a lean-to but a room of one storey with a flat corniced roof; its windows (dark panes): in its left end, its front, its right end
    unsigned char baseWin[4];            // windows in the concrete base of a tower on the ground (a basement half out of it), side by side
};
extern const SwitchTower SWITCH_TOWERS[]; extern const int NSWITCH_TOWERS;

// Built with the section of the line each stands in (src/world.cpp, beside tower18_build): the whole tower, its room and
// what it stands on into `near` (drawn while the section is within the render quality's lattice distance of the eye), a plain form into `far`, and the
// windows' glass into `own` (the section's own mesh, whose see-through faces are drawn with the scene's other glass).
// anchor: the section's origin. snow: the season's snow lies.
void switch_towers_build(MeshBuilder& own, MeshBuilder& near, MeshBuilder& far, const RouteData& rd, int section, V3 anchor, bool snow);
// one tower at the origin of its own frame, for counting and for looking at one by itself
void switch_tower_emit(MeshBuilder& own, MeshBuilder& near, MeshBuilder& far, const RouteData* rd, const SwitchTower& w, V3 anchor, bool snow);
