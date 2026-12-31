// Render quality (Settings; sim_quality, src/sim.h): four levels, Ultra the default, and at Ultra the rendering exactly as
// it was before there was a setting. One table says what each level holds, how far it draws things and in what detail;
// every draw-distance test (src/sim.cpp, sim_draw) and every choice made when a section, a building or a landmark is built
// (src/world.cpp, src/buildings.cpp, src/sim.cpp) reads it through quality(). The table is in src/quality.cpp;
// docs/DATA.md says in words what each level sets and what it costs.
#pragma once
enum { QUALITY_LOW, QUALITY_MEDIUM, QUALITY_HIGH, QUALITY_ULTRA, QUALITY_LEVELS };
const double QUALITY_ALL = 1e9;         // a distance that takes in everything
struct Quality {
    const char* name;
    // ---- What is held about the train (src/world.cpp, world_update). Distances along the line from the train's front (or
    // from the point of the line nearest the free camera), the way it runs and behind it.
    double loadAhead, loadBehind;       // sections of the line: built within this, let go KEEP_MARGIN beyond
    // A section has two forms. In full it is as it always was. Lean (beyond fullAhead or fullBehind) it keeps the ground, the
    // track, the streets and their lamps, the wire, every building and every tree, and leaves out or simplifies what cannot
    // be told at that distance: see the lean* values below. It is built again in full as the train comes within fullAhead.
    double fullAhead, fullBehind;
    double farRadius, farReach;         // the tiles of ground beyond the strip: how far from the train, how far from the track
    double farCity;                     // the city beyond the two bends of the 'L' (far_city.h), and the ground under it: its tiles, as far as this from the train
    // The landmarks' near forms (and the rooms of those seen into): true, all made when the line is set up and held, as
    // before; false, each made as the eye comes within landmarkMake of where its near form is wanted, and let go
    // landmarkDrop beyond it (their far forms are always held).
    bool landmarksHeld; double landmarkMake, landmarkDrop;
    // ---- What is drawn, by its distance from the eye (src/sim.cpp, sim_draw)
    double towerNear;                   // a landmark's near form within this, its far form beyond
    double towerLayer;                  // a landmark beyond this is drawn in the far layer with the sky (thin haze, behind everything near); its far form nearer than this stands in the near layer as its near form does
    double seeNear;                     // a depot's or a church's rooms seen through its windows
    double kitClose;                    // a landmark of the building kit (kit.h) in its finest form, its windows set into its walls: within this of its walls
    double evNear, evFar;               // the Evanston line's station houses: whole and seen into; their distant form
    double lattice;                     // the open lattice of steel towers, catenary bridges and switch towers; plain solid members beyond
    double stationNear;                 // the stations of the whole line, one mesh cut into parts (world.h): a part is drawn within this (Ultra: three times the far plane, which leaves out nothing)
    double gates, signals, boards;      // crossing gates and wigwags; block and siding signals; speed boards
    double trains, trainPoles, trainGlass, trainGlow;      // other trains (the North Shore's, the CTA's, the branches', the yard's cars); their poles; their window glass; their headlights and markers
    double ctaPoles, ctaGlow;           // a CTA train's poles; its marker lamps after dark
    double traffic, trafficGlow, trafficBeacon;            // road vehicles; their lamps after dark; a police car's or fire engine's flashing lamp
    double streetSignals;               // the street signals' lit lamps: sections whose middle is within this
    double smokeReach, smokeShare;      // the smoke of the landmarks' stacks: how far off it is drawn, and how finely (1: the most puffs)
    int smokePuffs;                     // and about how many puffs at the most, the nearest smoke first (the most a view along the line asks for: docs/DATA.md)
    // ---- What is decided when a section is built (src/world.cpp, src/buildings.cpp)
    double buildingNear, buildingNearLoop;      // a building's windows on every wall, its doors, chimney and shops: within this of our track, or of the southbound line round the Loop (beyond: plain walls, bare panes toward the track, a lamp or two)
    double trimNear; int trimLevels;    // of those, the stone surround and sash bar of each window, the band course and the chimney: within this of the track, and on its lowest storeys, this many (beyond and above: the pane alone)
    bool backWindows;                   // false: such a building's wall turned from the track has no windows, only a lamp or two, as a building far from the track has
    double shopNear;                    // shops seen into through their windows, their rooms furnished: within this of the track
    double carNear, carFar;             // a parked car modelled as the moving ones are: within carNear of the track; a plain body with its glass to carFar; two boxes beyond
    double treeNear;                    // a tree with its full crown (two or three lumps, a five-sided trunk; bare, its twigs): within this of the track (beyond: one lump, a plain trunk; bare, its limbs)
    double treeFarShare0, treeFarShare1;        // the street and yard trees beyond 430 m of the track (src/world.cpp, build_trees): the share kept at 430 m, and at 840 m and beyond
    double stoneNear; double stoneShare;        // every grave marker within this of the track; beyond it this share of the plain slabs (the larger monuments all stay)
    // the lean form of a section:
    int leanCars;                       // its parked cars: 1 plain bodies, 2 boxes
    int leanPanes;                      // its buildings near the track: 2 bare panes on every wall but the one turned from the track, 1 on the walls turned to the track only (as buildings far from it have)
    bool leanTies;                      // false: no ties, one strip of their colour under the rails in their place
    double leanStoneShare;              // the share of the plain grave slabs kept
};
extern const Quality QUALITY_TABLE[QUALITY_LEVELS];
const Quality& quality();               // the level in use
int quality_level();
bool quality_set(int level);            // false: no change. What is already built is not made again by this: see sim_quality
