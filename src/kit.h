// The building kit: landmarks drawn from what was measured and counted of them (data/kit/<slug>.json, one file to a building;
// docs/KIT.md says how one is written). tools/build_kit.py works each file out into the tables below (src/gen/kit.cpp), and
// src/kit.cpp, one drawer for all of them, builds the model: the walls of every mass with their storeys, bays and windows where
// they stood, mouldings, piers, bay windows, roofs, and the things on them (tanks, chimneys, signs, clocks, marquees).
// It is drawn at three finenesses (the page takes them by the distance of the eye): far off the masses with a pane to every three
// storeys; near, every window laid on its wall (gfx.h, marks: they blend away before they could flicker); and right beside one,
// windows set into the wall, sashes, sills, brackets, the shop fronts.
#pragma once
#include "skyline.h"
enum { KIT_FAR, KIT_NEAR, KIT_CLOSE };
// a strip of windows up a wall: its middle and width along the wall (cm), how many lights stand side by side in it and the
// mullion between two (cm), and whether it is a Chicago window (a wide pane between two narrow sashes)
struct KitCol { short c, w; u8 lights, mull, chicago; };
struct KitBay { short a, b; u8 win, door; };                      // a bay: from and to along the wall (cm), whether it has a window, whether it is an entrance
enum { KIT_WINDOWS, KIT_SHOPS, KIT_BLANK, KIT_LOUVRE, KIT_GARAGE, KIT_OPEN, KIT_COLUMNS };
enum { KIT_OFFICE, KIT_HOTEL, KIT_FLAT, KIT_LOFT, KIT_SHOP, KIT_STORE, KIT_HALL, KIT_CHURCH, KIT_DARK };      // the glass: when its lamps burn, and its bars
enum { KIT_SQUARE, KIT_ROUND, KIT_SEGMENT, KIT_POINTED };          // a window's head
const u8 KIT_NONE = 255;                                          // no colour of its own
// n storeys of h m from y0 up that look alike. The glass from sill to head over each floor, rec behind the wall's face; the
// whole band out (or back) by `out`. A moulding at its head: how high, how far out, how far its front runs on past the wall's two
// ends (the mitre with the next wall's; cap: 1, 2 an end of its own). Piers standing out on the bay lines. Colours: the building's own.
struct KitBand {
    float y0, h, sill, head, rec, out, courseH, courseOut, e0, e1, pierOut, pierW, back, d;
    unsigned short col, bay; u8 ncol, nbay, n, kind, glass, arch, topArch, pierRound, order, cap, wall, span, pier, course;
};
struct KitFace { float ax, az, bx, bz, y0, y1, ce0, ce1; unsigned short band; u8 nband, wall, cornice, cap, inner; };      // a wall, from its left end to its right as seen from the street
struct KitMass { float y0, y1, deck, cornH, cornOut; unsigned short face, poly, npoly; u8 nface, wall, cornCol, flat; };
struct KitPoly { float p[4][3]; u8 col, kind; };                  // a roof's face (x, z, y; its last two corners the same: a triangle); kind 1 glass, 2 a roof's flat deck, 3 the underside of a block that stands on columns or hangs over
struct KitOriel { unsigned short face; float s, w, out, y0, y1, fy, fh; u8 form, wall, span; };      // a bay window running up a wall; fy, fh: a floor's level and the storeys' height
enum { KT_TANK, KT_STACK, KT_SIGN, KT_CLOCK, KT_MARQUEE, KT_CANOPY, KT_ARCH, KT_PANEL, KT_COLUMNS, KT_PEDIMENT, KT_RAIL, KT_ESCAPE, KT_SPIRE, KT_DOME, KT_LANTERN, KT_URN, KT_FINIAL,
       KT_STATUE, KT_CROSS, KT_FLAGPOLE, KT_BOX, KT_BRIDGE, KT_PLATFORM_CANOPY };
// a thing: on a wall (face, or -1), its measures by kind (tools/build_kit.py, THINGS, has the order), its colours, its words
struct KitThing { u8 kind, col, board, lit, form, n; short face; float v[8]; const char* text; };
struct KitBuilding { unsigned short mass, thing, oriel, pal; u8 nmass, nthing, noriel, flags; };
enum { KIT_STANDIN = 1, KIT_STATION = 2 };      // flags: a stand-in, its silhouette and no more; a station of the line, whose plain house (sim.cpp) is not drawn
extern const KitCol KIT_COL[]; extern const KitBay KIT_BAY[]; extern const KitBand KIT_BAND[]; extern const KitFace KIT_FACE[]; extern const KitMass KIT_MASS[];
extern const KitPoly KIT_POLY[]; extern const KitOriel KIT_ORIEL[]; extern const KitThing KIT_THING[]; extern const KitBuilding KIT_BUILDING[]; extern const u8 KIT_PAL[][3];
extern const int NKIT; extern const char* const KIT_NAMES[];
// building k into the builder: c its plan's origin on its ground, relative to the mesh's anchor; (ex, ez) the way its plan's east
// runs (x east, z south); foot how far its walls go down below its sidewalk
void kit_model(MeshBuilder& mb, int k, V3 c, double ex, double ez, int fine, double foot);
