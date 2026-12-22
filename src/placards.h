// Names for the picture: the landmarks, the parks and cemeteries, the waters and the switch towers named on the boards Settings can show
// (src/gen/placards.cpp, made by tools/build_placards.py). x east and z south, metres from the route's origin; top: its
// height above the ground (a park's or a water's board: how high it stands; a switch tower's: the level of the board's
// foot in the world, 2 m over its roof). kind: the bit of sim_placards' mask that shows it (2 a landmark, 4 a park or
// cemetery, 8 a water, 16 a switch tower); reach: from how far it is seen, m (0: by its height).
#pragma once
struct Placard { const char* name; float x, z, top; short kind, reach; };
extern const Placard PLACARDS[];
extern const int NPLACARDS;
